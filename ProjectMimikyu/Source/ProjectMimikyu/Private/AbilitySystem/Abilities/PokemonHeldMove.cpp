#include "AbilitySystem/Abilities/PokemonDamageGameplayAbilities.h"

#include "ActorComponents/MovesetComponent.h"
#include "ActorComponents/PokemonCommandComponent.h"
#include "ActorComponents/PokemonStaminaComponent.h"
#include "ActorComponents/PokemonIntentSequenceComponent.h"
#include "Characters/Pokemon_Parent.h"
#include "DataAssets/PokemonMoveDataAsset.h"
#include "Engine/World.h"
#include "TimerManager.h"

bool UPokemonDamageGameplayAbilities::ResolveHeldAim(FVector& Location) const
{
	const APokemon_Parent* Pokemon = GetAvatarPokemon();
	const auto* Command = IsValid(Pokemon) ? Pokemon->GetCommandComponent() : nullptr;
	if (!IsValid(Command) || !Pokemon->HasAuthority()) 
	{
		return false;
	}

	const auto* Intent = Pokemon->GetIntentSequenceComponent();
	if (!IsValid(Intent))
	{
		return false;
	}
	const auto& Sequence = Intent->GetCurrentSequence();
	if (Sequence.AttackCommandId != GetSequencedCommandId()
		|| !Sequence.Actions.IsValidIndex(Sequence.ActiveActionIndex))
	{
		return false;
	}

	// The command component's target can be overwritten by other combat code.
	// Compare the installed input, never the moving point's resolved world pose.
	const auto& Original = Sequence.Actions[Sequence.ActiveActionIndex].Spec.CommandTarget;
	const auto& Target = Command->GetCommandTarget();

	if (Target.TargetType != Original.TargetType || Target.TargetActor.Get() != Original.TargetActor.Get()
		|| Target.TargetPointTag != Original.TargetPointTag || Target.TargetLocation != Original.TargetLocation)
	{
		return false;
	}

	if (Target.IsCombatTarget())
	{
		const auto* Other = Cast<APokemon_Parent>(Target.TargetActor.Get());
		if (!IsValid(Other) || !Other->CanBeCombatTargeted())
		{
			return false;
		}
	}
	
	if (Target.TargetType == EPokemonCommandTargetType::Interactable && !Target.HasTargetActor())
	{
		return false;
	}

	// Preserve the installed target. World points need no live actor.
	return Command->ResolveCurrentCommandTargetLocation(Location) && !Location.ContainsNaN();
}

bool UPokemonDamageGameplayAbilities::CommitRepeatingMove(FGuid Id, UPokemonMoveDataAsset* Move)
{
	HeldAttemptId = Id; // A recursive commit is unpaid until both writes and cooldown return.
	APokemon_Parent* Pokemon = GetAvatarPokemon();
	auto* Stamina = IsValid(Pokemon) ? Pokemon->GetStaminaComponent() : nullptr;
	auto* Moves = IsValid(Pokemon) ? Pokemon->GetMovesetComponent() : nullptr;
	UWorld* World = IsValid(Pokemon) ? Pokemon->GetWorld() : nullptr;
	const float BaseCost = Move->BaseStaminaCost;
	FVector Aim;

	if (!World || !IsValid(Stamina) || !IsValid(Moves) || !Move->bSupportsHeldCommand
		|| !MoveActionTag.MatchesTagExact(FPokemonGameplayTags::Get().PokemonMoves_MoveAction_Projectile)
		|| (Move->HeldBeam.bEnabled && (!Move->HeldBeam.IsConfigured()
			|| !MoveTypeTag.MatchesTagExact(FPokemonGameplayTags::Get().PokemonMoves_MoveType_Special)))
		|| !FMath::IsFinite(BaseCost) || BaseCost < 0.f
		|| !FMath::IsFinite(Stamina->GetStamina()) || Stamina->GetStamina() <= BaseCost + KINDA_SMALL_NUMBER
		|| !HeldClock.Configure(World->GetTimeSeconds(), Move->HeldPulseInterval,
			Move->HeldMaxDuration, Move->SustainedStaminaCostPerSecond)
		|| !ResolveHeldAim(Aim))
	{
		StopHeldMove(Id, TEXT("HeldStartRejected"), true);
		return false;
	}

	const FGuid Token = Stamina->BeginSustainedSpending(this);
	if (!Token.IsValid())
	{
		StopHeldMove(Id, TEXT("HeldStaminaBusy"), true);
		return false;
	}

	HeldStamina = Stamina;
	HeldSpendToken = Token;
	HeldRunId = Id;
	ActiveHeldBeam = Move->HeldBeam;
	HeldAim = FPokemonHeldAim();
	HeldExposure = FPokemonHeldExposure();
	PreviousBeamTarget.Reset();
	bExhaustionApplied = false;

	// Apply cost has no return value. For the opt-in path use the same two
	// writers directly and stop at the first failure. Neither is a pulse cost.
	// Hold the GAS list lock through the cooldown so a listener ending the 
	// ability during the stamina write cannot redirect it to a new activation.
	IncrementListLock();
	const bool bPaid = Moves->ConsumePowerPoint(Move) && Stamina->TrySpendStamina(BaseCost);
	if (bPaid)
	{
		ApplyCooldown(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo);
	}
	DecrementListLock();

	if (HeldRunId != Id || GetSequencedCommandId() != Id || !IsActive())
	{
		return false;
	}
	if(!bPaid)
	{
		StopHeldMove(Id, TEXT("HeldPaymentFailed"), true);
		return false;
	}

	CommittedHeldCommandId = Id;
	TickHeldMove(Id); // The first pulse is synchronous and belongs to this one commit.
	if (HeldRunId == Id && ActiveHeldBeam.bEnabled && ActiveHeldBeam.bAllowTrainerAim
		&& IsTrainerHoldingThisMove())
	{
		Pokemon->GetIntentSequenceComponent()->OpenHeldAim(this, Id);
	}
	return HeldRunId == Id && IsTrainerHoldingThisMove();
}

bool UPokemonDamageGameplayAbilities::PayHeldTime(double Now)
{
	auto* Stamina = HeldStamina.Get();
	if(!Stamina||!Stamina->IsSustainedSpending(HeldSpendToken))
	{
		return false;
	}

	const float Available = Stamina->GetStamina();
	// A valid empty pool must reach TakeDebit so it can latch exhaustion.
	// Both getters also return zero when the attribute set is missing.
	if (!FMath::IsFinite(Available) || Available < 0.f
		|| (Available == 0.f && Stamina->GetMaxStamina() <= 0.f))
	{
		return false;
	}
	const float Cost = HeldClock.TakeDebit(Now, Available);
	return Cost == 0.f || Stamina->TrySpendStamina(Cost);
}

void UPokemonDamageGameplayAbilities::TickHeldMove(FGuid Id)
{
	if (!Id.IsValid() || HeldRunId != Id || CommittedHeldCommandId != Id
		|| GetSequencedCommandId() != Id || bRetiringHeldMove)
	{
		return;
	}

	UWorld* World = GetWorld();
	FVector Aim;
	if (!World || !IsTrainerHoldingThisMove() || !ResolveHeldAim(Aim))
	{
		StopHeldMove(Id, TEXT("HeldAuthorizationOrTargetLost"), true);
		return;
	}
	
	const double Now = World->GetTimeSeconds();
	const bool bPaid = PayHeldTime(Now);
	// Attribute listeners can release, interrupt or even start another move.
	if (HeldRunId != Id || GetSequencedCommandId() != Id)
	{
		return;
	}
	auto* Stamina=HeldStamina.Get();
	if (!bPaid || !Stamina || !Stamina->IsSustainedSpending(HeldSpendToken)
		||!IsTrainerHoldingThisMove()||!FMath::IsFinite(Stamina->GetStamina()))
	{
		StopHeldMove(Id, TEXT("HeldStaminaLost"), true);
		return;
	}
	// Credit only elapsed, paid contact. The terminal smaple belongs to
	// this run even when duration precludes another pulse.
	if (ActiveHeldBeam.bEnabled)
	{
		const bool bSampled = SampleHeldBeam(Id, false);
		if (HeldRunId != Id || GetSequencedCommandId() != Id)
		{
			return;
		}
		Stamina = HeldStamina.Get();
		if (!bSampled || !IsTrainerHoldingThisMove() || !Stamina
			|| !Stamina->IsSustainedSpending(HeldSpendToken))
		{
			StopHeldMove(Id, TEXT("HeldBeamLost"), true);
			return;
		}
	}

	const bool bEmpty = HeldClock.bExhausted || Stamina->GetStamina() <= KINDA_SMALL_NUMBER;
	if (bEmpty || HeldClock.Expired(Now))
	{
		if (bEmpty && ActiveHeldBeam.bEnabled)
		{
			ApplyHeldExhaustion(Id);
			// State listeners can retire or replace the command synchronously.
			if (HeldRunId != Id || GetSequencedCommandId() != Id)
			{
				return;
			}
		}
		StopHeldMove(Id, bEmpty ?
			FName(TEXT("Exhausted")) : FName(TEXT("Duration")), false);
		return;
	}

	const int32 Index = HeldClock.TakePulse(Now);
	if (Index != INDEX_NONE)
	{
		// A beam keeps diagnostic pulse cadence without firing a second effect.
		if (!ActiveHeldBeam.bEnabled&&(!ResolveHeldAim(Aim) || !EmitHeldPulse(Id, Index, Aim)))
		{
			if (HeldRunId == Id) StopHeldMove(Id, TEXT("HeldEmissionFailed"), true);
			return;
		}
		if (HeldRunId != Id || GetSequencedCommandId() != Id)
		{
			return;
		}
		UE_LOG(LogTemp, Display, TEXT("[HeldPulse] Command=%s Index=%d Elapsed=%.3f"),
			*Id.ToString(), Index, Now - HeldClock.StartedAt);
	}

	if (HeldRunId != Id || GetSequencedCommandId() != Id)
	{
		return;
	}
	if (!IsTrainerHoldingThisMove() || !HeldStamina.IsValid()
		|| !HeldStamina->IsSustainedSpending(HeldSpendToken))
	{
		StopHeldMove(Id, TEXT("HeldOwnershipLost"), true);
		return;
	}

	// This wake-up samples the clock. It never defines the stamina rate.
	const double UntilPulse = HeldClock.NextPulse - (Now - HeldClock.StartedAt);
	const double UntilEnd = HeldClock.Duration - (Now - HeldClock.StartedAt);
	const float Delay = static_cast<float>(FMath::Clamp(FMath::Min(UntilPulse, UntilEnd), 0.001, 0.05));
	World->GetTimerManager().SetTimer(HeldMoveTimer,
		FTimerDelegate::CreateUObject(this, &UPokemonDamageGameplayAbilities::TickHeldMove, Id), Delay, false);
}

void UPokemonDamageGameplayAbilities::StopHeldMove(FGuid Id, FName Reason, bool bFailed)
{
	if (HeldAttemptId != Id || GetSequencedCommandId() != Id || !IsActive())
	{
		return;
	}
	UE_LOG(LogTemp,Display,TEXT("[HeldPulse] Stop Command=%s Reason=%s"),
		*Id.ToString(), *Reason.ToString());
	if(bFailed)
	{
		RecordSequencedActivationFailure(Reason);
	}
	EndSequencedExecution(Id, false);
}

void UPokemonDamageGameplayAbilities::RetireHeldMove(FGuid Id)
{
	if(Id!=HeldRunId||!Id.IsValid())
	{
		return;
	}
	TGuardValue<bool> Guard(bRetiringHeldMove, true);
	HeldRunId.Invalidate();

	// Never emit a pulse here. Only an identified input end may finish
    // a previously established beam contact. Interruptions settle cost alone.
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(HeldMoveTimer);
		if (CommittedHeldCommandId == Id)
		{
			if (!PayHeldTime(World->GetTimeSeconds()))
			{
				UE_LOG(LogTemp, Display, TEXT("[HeldPulse] Final settlement unavailable Command=%s"), *Id.ToString());
			}
			else if (ActiveHeldBeam.bEnabled && SampleHeldBeam(Id, true) && HeldClock.bExhausted)
			{
				ApplyHeldExhaustion(Id);
			}
		}
	}

	ClearHeldBeam();

	auto* Stamina = HeldStamina.Get();
	const FGuid Token = HeldSpendToken;
	HeldSpendToken.Invalidate();
	HeldStamina.Reset();
	if (Stamina) Stamina->EndSustainedSpending(Token);
}

bool UPokemonDamageGameplayAbilities::EmitHeldPulse_Implementation(FGuid CommandId, int32 PulseIndex, FVector TargetLocation)
{
	// Fail closed. An opt-in move must supply its own synchronous emission.
	return false;
}