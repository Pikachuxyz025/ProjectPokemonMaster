#include "AbilitySystem/Abilities/PokemonDamageGameplayAbilities.h"

#include "AbilitySystem/PokemonAbilitySystemLibrary.h"
#include "AbilitySystem/PokemonBaseAttributeSet.h"
#include "AbilitySystem/PokemonHeldBeamDamage.h"
#include "AbilitySystemComponent.h"
#include "ActorComponents/PokemonCombatSocketComponent.h"
#include "ActorComponents/PokemonCombatStateComponent.h"
#include "ActorComponents/PokemonCommandComponent.h"
#include "ActorComponents/PokemonFieldPresenceComponent.h"
#include "ActorComponents/PokemonIntentSequenceComponent.h"
#include "ActorComponents/PokemonStaminaComponent.h"
#include "Characters/Pokemon_Parent.h"
#include "CollisionQueryParams.h"
#include "DrawDebugHelpers.h"
#include "Combat/PokemonHeldBeamVisual.h"
#include "Components/SkeletalMeshComponent.h"
#include "DataAssets/PokemonDataAsset.h"
#include "Engine/World.h"
#include "GameplayTags/PokemonCombatGameplayTags.h"
#include "Interfaces/PokemonCombatInterface.h"
#include "NiagaraSystem.h"


namespace PokemonHeldBeam
{
	static bool IsOnField(const APokemon_Parent* Pokemon)
	{
		if (!IsValid(Pokemon) || !Pokemon->HasAuthority() || Pokemon->IsActorBeingDestroyed()
			|| Pokemon->IsFainted())
		{
			return false;
		}
		const auto* Field = Pokemon->GetFieldPresenceComponent();
		return IsValid(Field) && !Field->IsPreparedForFieldRemoval();
	}

	static APokemon_Parent* EligibleTarget(AActor* HitActor, APokemon_Parent* Source)
	{
		auto* Other = Cast<APokemon_Parent>(HitActor);
		// First body blocks even when it cannot take damage. Keep co-op safe.
		if (Other == Source || !IsOnField(Other) || Other->GetPokemonStatus() != EPokemonStatus::EPS_Wild
			|| Other->HasTrainer() || Other->GetIsCaught() || !Other->CanBeCombatTargeted()
			|| !IsValid(Other->PokemonDataAsset))
		{
			return nullptr;
		}

		const auto* ASC = Other->GetAbilitySystemComponent();
		return IsValid(ASC) && ASC->GetAvatarActor() == Other
			&& ASC->GetNumericAttribute(UPokemonBaseAttributeSet::GetHealthAttribute()) > 0.f
			? Other : nullptr;
	}

	// The project's Pawn profile ignores Visibility. Trace both, keeping the
	// nearer hit. A wall tied with a  different actor wins conservatively.
	static AActor* Trace(UWorld& World, const FCollisionQueryParams& Query, const FVector& Start, FVector& End)
	{
		if (Start.Equals(End))
		{
			return nullptr;
		}
		FHitResult Body, Block;
		const bool bBody = World.LineTraceSingleByObjectType(Body, Start, End, FCollisionObjectQueryParams(ECC_Pawn), Query);
		const bool bBlock = World.LineTraceSingleByChannel(Block, Start, End, ECC_Visibility, Query);
		if (!bBody && !bBlock)
		{
			return nullptr;
		}
		const FHitResult& First = (bBlock &&(!bBody || Block.Time <= Body.Time)) ? Block : Body;
		End = First.bStartPenetrating ? Start : First.ImpactPoint;
		return First.GetActor();
	}

	static FVector Origin(APokemon_Parent* Source, UWorld& World, const FCollisionQueryParams& Query)
	{
		const FVector Center = Source->GetActorLocation();
		auto* Sockets = Source->GetCombatSocketComponent();
		auto* Mesh = Source->GetMesh();
		if (!IsValid(Sockets) || !IsValid(Mesh))
		{
			return Center;
		}

		const FName Socket = Sockets->GetSocketNameFromTag(FPokemonGameplayTags::Get().CombatSocket_Projectile);
		if (Socket.IsNone() || !Mesh->DoesSocketExist(Socket))
		{
			return Center;
		}

		const FVector Muzzle = Mesh->GetSocketLocation(Socket);
		if (Muzzle.ContainsNaN())
		{
			return Center;
		}

		// Animation must never place the origin through an intervening wall or pawn.
		FVector Checked = Muzzle;
		const bool bObstructed = Trace(World, Query, Center, Checked) != nullptr || !Checked.Equals(Muzzle);
		return bObstructed ? Center : Muzzle;
	}
}


bool UPokemonDamageGameplayAbilities::SampleHeldBeam(FGuid Id, bool bReleaseTail)
{
	APokemon_Parent* Source = GetAvatarPokemon();
	UWorld* World = GetWorld();
	if (!World || !PokemonHeldBeam::IsOnField(Source) || Source->IsIncapacitated() || Source->GetIsDodging()
		|| GetSequencedCommandId() != Id
		|| !HeldStamina.IsValid() || !HeldStamina->IsSustainedSpending(HeldSpendToken))
	{
		return false;
	}

	auto* SourceASC = Source->GetAbilitySystemComponent();
	auto* Command = Source->GetCommandComponent();
	auto* Intent = Source->GetIntentSequenceComponent();
	if (!IsValid(SourceASC) || SourceASC->GetAvatarActor() != Source
		|| !IsValid(Command) || !Command->IsSequencedCommand(Id)
		|| !IsValid(Intent) || Intent->IsInterruptingMoves())
	{
		return false;
	}

	if (bReleaseTail)
	{
		// Release already forgot its lease. Only the retiring command's own
		// InputEnded can settle the last interval. Do not re-open the hold.
		const auto& Sequence = Intent->GetCurrentSequence();
		if (!bRetiringHeldMove || !Source->HasTrainer() || Sequence.AttackCommandId != Id
			|| Sequence.State != EPokemonIntentSequenceState::Interrupted
			|| Sequence.Reason != FName(TEXT("InputEnded")))
		{
			return false;
		}
	}
	else if (HeldRunId != Id || !IsTrainerHoldingThisMove())
	{
		return false;
	}

	FVector Aim;
	if (!ResolveHeldAim(Aim))
	{
		return false;
	}
	const auto& Target = Command->GetCommandTarget();
	if (Target.IsCombatTarget() && !Target.TargetPointTag.IsValid())
	{ // A plain actor lock follows the same actor. Environment picks remain fixed.
		if (!IsValid(Target.TargetActor.Get()))
		{
			return false;
		}
		Aim = Target.TargetActor->GetActorLocation();
	}
	// ResolveHeldAim still checks the immutable command and target. A fresh point
	// temporarily overrides only this sample, including an authorized release tail.
	[[maybe_unused]] const bool bFocused = ActiveHeldBeam.bAllowTrainerAim && HeldAim.TryOverride(
		World->GetTimeSeconds(), Aim);

	const FCollisionQueryParams Query(SCENE_QUERY_STAT(PokemonHeldBeam), false, Source);
	const FVector Start = PokemonHeldBeam::Origin(Source, *World, Query);
	if (Start.ContainsNaN() || Aim.ContainsNaN())
	{
		return false;
	}
	FVector End = Start + (Aim - Start).GetClampedToMaxSize(ActiveHeldBeam.Range);
	AActor* HitActor = PokemonHeldBeam::Trace(*World, Query, Start, End);
	auto* Other = PokemonHeldBeam::EligibleTarget(HitActor, Source);

	if (FPokemonHeldAim::DebugLevel() >= 2)
	{
		UE_LOG(LogTemp, Display,
			TEXT("[HeldAim] Beam Command=%s Mode=%s Origin=%s Aim=%s Range=%.1f End=%s First=%s Eligible=%s Tail=%d"),
			*Id.ToString(), bFocused ? TEXT("Focus") : TEXT("Original"),
			*Start.ToString(), *Aim.ToString(), ActiveHeldBeam.Range, *End.ToString(),
			*GetNameSafe(HitActor), *GetNameSafe(Other), bReleaseTail);
#if ENABLE_DRAW_DEBUG && !UE_BUILD_SHIPPING
		if (!World->IsNetMode(NM_DedicatedServer))
		{
			DrawDebugLine(World, Start, End, Other ? FColor::Green : FColor::Red, false, 0.075f, 0, 1.f);
			DrawDebugPoint(World, Aim, 9.f, FColor::Yellow, false, 0.075f);
		}
#endif
	}

	const double Paid = FMath::Clamp(HeldClock.Accounted / HeldClock.Rate, 0.0, HeldClock.Duration);
	const double Slice = HeldExposure.TakeSlice(Paid, Other && PreviousBeamTarget.Get() == Other);
	PreviousBeamTarget = Other;

	// Nothing after this point may spend the same interval again. Attribute
	// listeners can synchronously release, recall, defeat or replace an actor.
	const float Power = ActiveHeldBeam.PowerPerSecond * static_cast<float>(Slice);
	UE_LOG(LogTemp, Display, TEXT("[HeldBeam] Command=%s Paid=%.5f HitActor=%s Eligible=%s Slice=%.5f Power=%.5f Tail=%d"),
		*Id.ToString(), Paid, *GetNameSafe(HitActor), *GetNameSafe(Other), Slice, Power, bReleaseTail);

	if (Other && Power > 0.f)
	{
		auto* Receiver = Cast<IPokemonCombatInterface>(Other);
		if (!Receiver)
		{
			return false;
		}
		const float Type = MoveElementalType == EElementalType::EET_None
			? 1.f : Receiver->GetTypeMatchup(MoveElementalType);
		if (!FMath::IsFinite(Type) || Type < 0.f)
		{
			return false;
		}
		if (Type > 0.f)
		{
			FGameplayEffectContextHandle Context = SourceASC->MakeEffectContext();
			if (!Context.IsValid() || Context.Get()->GetScriptStruct() != FPokemonGameplayEffectContext::StaticStruct())
			{
				UE_LOG(LogTemp, Error, TEXT("[HeldBeam] Missing Pokemon effect context"));
				return false;
			}
			Context.AddSourceObject(Source);
			const FGameplayTag Special = FPokemonGameplayTags::Get().PokemonMoves_MoveType_Special;
			UPokemonAbilitySystemLibrary::SetDamageType(Context, Special);
			UPokemonAbilitySystemLibrary::SetTypeMultiplier(Context, Type);
			FGameplayEffectSpecHandle Spec = SourceASC->MakeOutgoingSpec(
				UPokemonHeldBeamDamage::StaticClass(), GetAbilityLevel(), Context);
			if (!Spec.IsValid())
			{
				return false;
			}
			Spec.Data->SetSetByCallerMagnitude(Special, Power);
			Other->GetAbilitySystemComponent()->ApplyGameplayEffectSpecToSelf(*Spec.Data.Get());
		}
	}

	if (bReleaseTail || HeldRunId != Id || GetSequencedCommandId() != Id
		|| !PokemonHeldBeam::IsOnField(Source) || !IsTrainerHoldingThisMove())
	{
		return true;
	}

	// The visual never participates in hit detection or resource ownership.
	auto* Visual = HeldBeamVisual.Get();
	if (!Visual)
	{
		FActorSpawnParameters Params;
		Params.Owner = Source;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		Visual = World->SpawnActor<APokemonHeldBeamVisual>(Start, FRotator::ZeroRotator, Params);
		if (!IsValid(Visual))
		{
			return true;
		}
		if (HeldRunId != Id || GetSequencedCommandId() != Id || !IsTrainerHoldingThisMove())
		{
			Visual->Destroy();
			return true;
		}
		HeldBeamVisual = Visual;
		UE_LOG(LogTemp, Display, TEXT("[HeldBeam] VisualStart Command=%s Actor=%s"),
			*Id.ToString(), *GetNameSafe(Visual));
		Visual->SetLifeSpan(static_cast<float>(HeldClock.Duration) + 1.f);
	}
	Visual->SetBeamFrame(Start, End, ActiveHeldBeam.System.Get());
	return true;
}

void UPokemonDamageGameplayAbilities::ApplyHeldExhaustion(FGuid Id)
{
	APokemon_Parent* Pokemon = GetAvatarPokemon();
	if (bExhaustionApplied || ActiveHeldBeam.ExhaustionRecovery <= 0.f
		|| GetSequencedCommandId() != Id || !PokemonHeldBeam::IsOnField(Pokemon))
	{
		return;
	}
	auto* State = Pokemon->GetCombatStateComponent();
	if (!IsValid(State))
	{
		return;
	}
	bExhaustionApplied = true;
	UE_LOG(LogTemp, Display, TEXT("[HeldBeam] Exhaustion Command=%s Recovery=%.3f"),
		*Id.ToString(), ActiveHeldBeam.ExhaustionRecovery);
	State->SetCombatState(FPokemonCombatGameplayTags::Get().Combat_State_Recovering,
		ActiveHeldBeam.ExhaustionRecovery, ECombatStateApplyPolicy::ExtendIfLonger);
}

void UPokemonDamageGameplayAbilities::ClearHeldBeam()
{
	auto* Visual = HeldBeamVisual.Get();
	HeldBeamVisual.Reset();
	PreviousBeamTarget.Reset();
	HeldExposure = FPokemonHeldExposure();
	ActiveHeldBeam = FPokemonHeldBeamSettings();
	HeldAim = FPokemonHeldAim();
	if (IsValid(Visual))
	{
		UE_LOG(LogTemp, Display, TEXT("[HeldBeam] VisualStop Command=%s Actor=%s"),
			*GetSequencedCommandId().ToString(), *GetNameSafe(Visual));
		Visual->Destroy();
	}
}