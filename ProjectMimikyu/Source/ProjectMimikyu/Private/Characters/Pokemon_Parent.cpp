// Fill out your copyright notice in the Description page of Project Settings.

#include "Characters/Pokemon_Parent.h"
#include "BrainComponent.h"
#include "Components/CapsuleComponent.h"
#include "Characters/TrainerCharacter.h"
#include "DataAssets/PokemonDataAsset.h"
#include "DataAssets/PokemonMoveDataAsset.h"
#include "DataAssets/PokemonPresentationProfile.h"
#include "AIControllers/PokemonAIController.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Interfaces/PlayerInterface.h"

#include "ActorComponents/MovesetComponent.h"
#include "ActorComponents/PokemonNavigationComponent.h"
#include "ActorComponents/PokemonJumpExecutionComponent.h"
#include "ActorComponents/PokemonCommandComponent.h"
#include "ActorComponents/PokemonIntentSequenceComponent.h"
#include "ActorComponents/PokemonOwnershipComponent.h"
#include "ActorComponents/PokemonFieldPresenceComponent.h"
#include "ActorComponents/PokemonCombatSocketComponent.h"
#include "ActorComponents/PokemonCombatStateComponent.h"
#include "ActorComponents/PokemonHitStopComponent.h"
#include "ActorComponents/PokemonStaminaComponent.h"
#include "ActorComponents/PokemonPresentationComponent.h"
#include "ActorComponents/TargetableComponent.h"
#include "ActorComponents/PokemonLandingOrientationComponent.h"
#include "ActorComponents/PokemonAirborneRecoveryTelemetryComponent.h"

#include "AbilitySystemComponent.h"
#include "AbilitySystem/PokemonAbilitySystemComponent.h"
#include "AbilitySystem/PokemonAbilitySystemLibrary.h"
#include "AbilitySystem/PokemonBaseAttributeSet.h"
#include "AbilitySystem/Abilities/PokemonGameplayAbilities.h"
#include "AbilitySystem/Abilities/PokemonDodgeGameplayAbility.h"
#include "Debugging/PokemonDebugLibrary.h"
#include "GameplayTags/PokemonDebugTags.h"
#include "GameplayTags/PokemonAITags.h"
#include "ActorComponents/PokemonIncapacitationComponent.h"
#include "ActorComponents/PokemonImpactResolverComponent.h"
#include "ProjectMimikyu/ProjectMimikyu.h"
#include <AbilitySystemBlueprintLibrary.h>


APokemon_Parent::APokemon_Parent()
{
	PrimaryActorTick.bCanEverTick = true;
	if (PokemonDataAsset && PokemonDataAsset->Model)
	{
		GetMesh()->SetSkeletalMeshAsset(PokemonDataAsset->Model);
	}

	MovesetComponent = CreateDefaultSubobject<UMovesetComponent>(TEXT("Moveset Component"));
	IncapacitationComponent = CreateDefaultSubobject<UPokemonIncapacitationComponent>(TEXT("Incapacitation Component"));
	AbilitySystemComponent = CreateDefaultSubobject<UPokemonAbilitySystemComponent>("Ability System Component");
	NavigationComponent = CreateDefaultSubobject<UPokemonNavigationComponent>(TEXT("Navigation Component"));
	JumpExecutionComponent = CreateDefaultSubobject<UPokemonJumpExecutionComponent>(TEXT("Jump Execution Component"));
	CommandComponent = CreateDefaultSubobject<UPokemonCommandComponent>(TEXT("Command Component"));
	IntentSequenceComponent = CreateDefaultSubobject<UPokemonIntentSequenceComponent>(TEXT("Intent Sequence Component"));
	OwnershipComponent = CreateDefaultSubobject<UPokemonOwnershipComponent>(TEXT("Ownership Component"));
	AttributeSet = CreateDefaultSubobject<UPokemonBaseAttributeSet>("Attribute Set");
	FieldPresenceComponent = CreateDefaultSubobject<UPokemonFieldPresenceComponent>("Field Presence Component");
	CombatSocketComponent = CreateDefaultSubobject<UPokemonCombatSocketComponent>("Combat Socket Component");
	ImpactResolverComponent = CreateDefaultSubobject<UPokemonImpactResolverComponent>("Impact Resolver Component");
	CombatStateComponent = CreateDefaultSubobject<UPokemonCombatStateComponent>("Combat State Component");
	HitStopComponent = CreateDefaultSubobject<UPokemonHitStopComponent>("Hit Stop Component");
	StaminaComponent = CreateDefaultSubobject<UPokemonStaminaComponent>("Stamina Component");
	TargetComponent = CreateDefaultSubobject<UTargetableComponent>("Target Component");
	LandingOrientationComponent = CreateDefaultSubobject<UPokemonLandingOrientationComponent>("Landing Orientation Component");
	PresentationComponent = CreateDefaultSubobject<UPokemonPresentationComponent>("Presentation Component");
	AirborneRecoveryTelemetryComponent = CreateDefaultSubobject<UPokemonAirborneRecoveryTelemetryComponent>("Airborne Recovery Telemetry Component");


	AbilitySystemComponent->SetIsReplicated(true);
	AbilitySystemComponent->SetReplicationMode(EGameplayEffectReplicationMode::Minimal);
	DodgeAbility = UPokemonDodgeGameplayAbility::StaticClass();

	GetMesh()->SetCollisionResponseToChannel(ECC_Melee, ECollisionResponse::ECR_Overlap);
	GetMesh()->SetCollisionResponseToChannel(ECC_Camera, ECollisionResponse::ECR_Ignore);
	GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Camera, ECollisionResponse::ECR_Ignore);

	if (UCapsuleComponent* CapsuleComp = GetCapsuleComponent())
	{
		CapsuleComp->CanCharacterStepUpOn = ECB_No;
	}

	bUseControllerRotationPitch = false;
	bUseControllerRotationRoll = false;
	bUseControllerRotationYaw = false;

	if (UCharacterMovementComponent* MoveComp = GetCharacterMovement())
	{
		// Default Pokemon locomotion:
		// face the direction the Pokemon is actually moving.
		MoveComp->bOrientRotationToMovement = true;
		MoveComp->bUseControllerDesiredRotation = false;

		MoveComp->RotationRate = FRotator(0.f, 540.f, 0.f);
	}
}

#if WITH_EDITOR
void APokemon_Parent::PostEditChangeProperty(FPropertyChangedEvent& Event)
{
	Super::PostEditChangeProperty(Event);
	FName PropertyName = Event.Property ? Event.Property->GetFName() : NAME_None;
	if (PropertyName == GET_MEMBER_NAME_CHECKED(APokemon_Parent, PokemonDataAsset))
	{
		if (PokemonDataAsset && PokemonDataAsset->Model)
		{
			GetMesh()->SetSkeletalMeshAsset(PokemonDataAsset->Model);
		}
	}
}
#endif
// Called when the game starts or when spawned
void APokemon_Parent::BeginPlay()
{
	Super::BeginPlay();

	UE_LOG(LogTemp, Warning,
		TEXT("BeginPlay entered on %s | bSpawnedFromPartyStartup=%d | SpawnPointTag=%s | Level=%d | XP=%d"),
		*GetName(),
		bSpawnedFromPartyStartup ? 1 : 0,
		*SpawnPointTag.ToString(),
		CurrentLevel,
		CurrentXP);

	if (UCapsuleComponent* Capsule = GetCapsuleComponent())
	{
		UE_LOG(LogTemp, Warning, TEXT(
			"[PokemonCollision] %s | Profile=%s | Enabled=%d | "
			"ObjectType=%d | ResponseToPawn=%d"
		),
			*GetName(),
			*Capsule->GetCollisionProfileName().ToString(),
			static_cast<int32>(Capsule->GetCollisionEnabled()),
			static_cast<int32>(Capsule->GetCollisionObjectType()),
			static_cast<int32>(
				Capsule->GetCollisionResponseToChannel(ECC_Pawn))
		);
	}

	if (!bSpawnedFromPartyStartup)
	{
		UE_LOG(LogTemp, Warning,
			TEXT("BeginPlay XP init on %s | SpawnPointTag=%s | CurrentLevel=%d | CurrentXP(before)=%d"),
			*GetName(),
			*SpawnPointTag.ToString(),
			CurrentLevel,
			CurrentXP);

		MovesetComponent->SpawnWithDataMoveSet(CurrentLevel, PokemonDataAsset);
		CurrentXP = UPokemonAbilitySystemLibrary::GetPokemonXPAtLevel(this, CurrentLevel, PokemonDataAsset->XpStyle);
		UE_LOG(LogTemp, Warning, TEXT("Changed CurrentXP on %s. XP %f"), *GetName(), (float)CurrentXP);
	}

	AddPokemonAbilities();
	InitAbilityActorInfo();
	GetPokemonUIInfo(true);
	ReinitializePresentation();
}

void APokemon_Parent::AddPokemonAbilities()
{
	if (!HasAuthority())
	{
		return;
	}

	UPokemonAbilitySystemComponent* PASC = GetPokemonASC();

	if (!PASC)
	{
		return;
	}

	// Standard move-slot abilities
	PASC->AddCharacterAbilities(MovesetComponent->CurrentPokemonMoves);

	// Universal Pokemon mobility ability
	if (DodgeAbility)
	{
		PASC->AddSingleAbility(DodgeAbility, GameplayTags.InputTag_Dodge);
	}

	// Passive Event Check should currently only be
	// active for Pokemon owned by a trainer.
	if (HasTrainer())
	{
		PASC->AddCharacterPassiveAbilities(StartupPassiveAbilities);
	}

	UPokemonDebugLibrary::SetCategoryEnabled(this, PokemonDebugTags::Ability, true);
}

void APokemon_Parent::AddNewPokemonAbility(TSubclassOf<UPokemonGameplayAbilities> NewAbility, FGameplayTag AbilityInputTag)
{
	if (HasAuthority())
	{
		GetPokemonASC()->AddSingleAbility(NewAbility, AbilityInputTag);
	}
}

void APokemon_Parent::SetupPokemonUIInfo()
{
	PokemonUIInfo.PokemonLevel = CurrentLevel;
	PokemonUIInfo.PokemonName = PokemonDataAsset->Name;
	PokemonUIInfo.PokemonSpriteImage = PokemonDataAsset->SpriteImage;

	PokemonUIInfo.PokemonHPPercent = GetPokemonAS()->GetHealth() / GetPokemonAS()->GetMaxHealth();//DamageSystem->GetHealthPercent();
}

void APokemon_Parent::UpdatePokemonUIInfo()
{
	PokemonUIInfo.PokemonHPPercent = GetPokemonAS()->GetHealth() / GetPokemonAS()->GetMaxHealth();//DamageSystem->GetHealthPercent();
}

bool APokemon_Parent::UsesGroundCrowdNavigation() const
{
	// Treat unconfigured Pokemon as ground agents for backwards compatibility.
	if (!NavigationMovementMode.IsValid())
	{
		return true;
	}
	return NavigationMovementMode.MatchesTagExact(PokemonAITags::Movement_Ground);
}

FPokemonInfo APokemon_Parent::GetPokemonInfo()
{
	PokemonInfo = SetupPokemonInfo();
	return PokemonInfo;
}

void APokemon_Parent::SetPokemonStartup(const FPokemonInfo SetupInfo)
{
	StartupPokemonInfo = SetupInfo;
	bHasStartupPokemonInfo = true;
	bSpawnedFromPartyStartup = true;

	Gender = SetupInfo.Gender;
	Nature = SetupInfo.Nature;
	EffortLevelBaseMap = SetupInfo.GetStoredEffortLevelBaseValuesMap();
	CurrentLevel = SetupInfo.GetStoredAttributeValue(GameplayTags.Attributes_Stats_Level);
	CurrentXP = SetupInfo.GetStoredAttributeValue(GameplayTags.Attributes_Stats_XP);
	MovesetComponent->SetupMoveset(SetupInfo.CurrentPokemonMoves);
	SpawnPointTag = GameplayTags.SpawnPoint_ComeOnOut;
}

#pragma region Pokemon Command Component

void APokemon_Parent::SetCommandTarget(const FPokemonCommandTarget& NewCommandTarget)
{
	if (CommandComponent)
	{
		CommandComponent->SetCommandTarget(NewCommandTarget);
	}
}

void APokemon_Parent::ClearCommandTarget()
{
	if (CommandComponent)
	{
		CommandComponent->ClearCommandTarget();
	}
}

const FPokemonCommandTarget& APokemon_Parent::GetCommandTarget() const
{
	check(CommandComponent);
	return CommandComponent->GetCommandTarget();
}

FPokemonCommandTarget APokemon_Parent::BuildCommandTargetFromHit(const FHitResult& Hit)
{
	if (CommandComponent)
	{
		return CommandComponent->BuildCommandTargetFromHit(Hit);
	}
	return FPokemonCommandTarget();
}

void APokemon_Parent::SetCommandTargetFromHit(const FHitResult& Hit)
{
	if (CommandComponent)
	{
		CommandComponent->SetCommandTargetFromHit(Hit);
	}
}

void APokemon_Parent::UseTravelFacing()
{
	bUseControllerRotationYaw =false;

	if (UCharacterMovementComponent* MoveComp = GetCharacterMovement())
	{
		MoveComp->bOrientRotationToMovement = true;
		MoveComp->bUseControllerDesiredRotation = false;
	}
}

void APokemon_Parent::UseTargetFacing()
{ 
	bUseControllerRotationYaw = false;

	if (UCharacterMovementComponent* MoveComp = GetCharacterMovement())
	{
		MoveComp->bOrientRotationToMovement = false;
		MoveComp->bUseControllerDesiredRotation = true;
	}
}

void APokemon_Parent::AttackEnded()
{
	if (CommandComponent)
	{
		CommandComponent->AttackEnded();
	}
}

void APokemon_Parent::CallCommand(int32 MoveIndex)
{
	if (!CanAct())
	{
		UE_LOG(LogTemp, Display,
			TEXT("CallCommand rejected: Pokemon cannot act. Pokemon=%s MoveIndex=%d"),
			*GetNameSafe(this),
			MoveIndex);

		return;
	}

	UE_LOG(LogTemp, Display, TEXT("CallCommand: Pokemon=%s MoveIndex=%d"), *GetNameSafe(this), MoveIndex);

	if (CommandComponent)
	{
		CommandComponent->TryCallCommand(MoveIndex);
	}
}

void APokemon_Parent::SetIsDodging(bool Dodging)
{
	if (CommandComponent)
	{
		CommandComponent->SetIsDodging(Dodging);
	}
}

bool APokemon_Parent::GetIsCommandActive() const
{
	return CommandComponent && CommandComponent->IsCommandActive();
}

bool APokemon_Parent::GetIsDodging() const
{
	return CommandComponent && CommandComponent->IsDodging();
}

bool APokemon_Parent::GetIsUsingMove() const
{
	return CommandComponent && CommandComponent->IsUsingMove();
}

FVector APokemon_Parent::GetDodgeDirection() const
{
	return CommandComponent ? CommandComponent->GetDodgeDirection() : FVector::ZeroVector;
}

void APokemon_Parent::ClearActiveCommandState()
{
	if (CommandComponent)
	{
		CommandComponent->ClearActiveMove();
	}
}

void APokemon_Parent::Dodge(const FGameplayTag DodgeDirectionTag, const FVector& ReferenceForward)
{
	if (CommandComponent)
	{
		CommandComponent->Dodge(DodgeDirectionTag, ReferenceForward);
	}
}

void APokemon_Parent::EndDodge()
{
	if (CommandComponent)
	{
		CommandComponent->EndDodge();
	}
}

void APokemon_Parent::SelectRandomMove()
{
	if (CommandComponent)
	{
		CommandComponent->SelectRandomMove();
	}
}

UPokemonMoveDataAsset* APokemon_Parent::GetPokemonActiveMove()
{
	return CommandComponent ? CommandComponent->GetActiveMove() : nullptr;
}
#pragma endregion

FPokemonInfo APokemon_Parent::SetupPokemonInfo()
{
	FPokemonInfo NewInfo;
	NewInfo.CurrentPokemonMoves = MovesetComponent->CurrentPokemonMoves;
	NewInfo.CurrentUiInfo = GetPokemonUIInfo(true);
	NewInfo.SetStoredEffortValuesFromMap(EffortLevelBaseMap);
	NewInfo.SetStoredAttributeValuesFromMap(GetPokemonAS()->GetAttributeTagValues());
	NewInfo.Nature = Nature;
	NewInfo.Gender = Gender;
	NewInfo.StoredPokemonDataAsset = PokemonDataAsset;
	return NewInfo;
}

FPokemonUIInfo APokemon_Parent::GetPokemonUIInfo(bool bNeedsSetup)
{
	if (bNeedsSetup)
	{
		PokemonUIInfo.PokemonLevel = CurrentLevel;
		PokemonUIInfo.PokemonName = PokemonDataAsset->Name;
		PokemonUIInfo.PokemonSpriteImage = PokemonDataAsset->SpriteImage;
	}
	PokemonUIInfo.PokemonHPPercent = GetPokemonAS()->GetHealth() / GetPokemonAS()->GetMaxHealth();
	PokemonUIInfo.PokemonPPPercent = GetPokemonAS()->GetPowerPoints() / GetPokemonAS()->GetMaxPowerPoints();
	return PokemonUIInfo;
}

APokemonAIController* APokemon_Parent::GetPokemonController()
{
	PokemonController = Cast<APokemonAIController>(Controller);
	return PokemonController;
}

void APokemon_Parent::PossessedBy(AController* NewController)
{
	Super::PossessedBy(NewController);
	PokemonController = Cast<APokemonAIController>(NewController);
	if (PokemonController)
	{
		PokemonController->SetTree(AIBehaviorTree, this);
	}
}

void APokemon_Parent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
}

UAbilitySystemComponent* APokemon_Parent::GetAbilitySystemComponent() const
{
	return  AbilitySystemComponent;
}

FActiveGameplayEffectHandle APokemon_Parent::ApplyEffectToSelf(TSubclassOf<UGameplayEffect> GameplayEffectClass, float Level)
{
	check(IsValid(GetAbilitySystemComponent()));
	check(GameplayEffectClass);
	FGameplayEffectContextHandle EffectContext = GetAbilitySystemComponent()->MakeEffectContext();
	EffectContext.AddSourceObject(this);
	const FGameplayEffectSpecHandle SpecsHandle = GetAbilitySystemComponent()->MakeOutgoingSpec(GameplayEffectClass, Level, EffectContext);

	if (GameplayEffectClass == DefaultStatAttributes && SpecsHandle.IsValid())
	{
		SpecsHandle.Data->SetSetByCallerMagnitude(GameplayTags.Attributes_Stats_Level, (float)CurrentLevel);
		SpecsHandle.Data->SetSetByCallerMagnitude(GameplayTags.Attributes_Stats_XP, (float)CurrentXP);
	}
	FActiveGameplayEffectHandle ActiveEffectHandle = GetAbilitySystemComponent()->ApplyGameplayEffectSpecToTarget(*SpecsHandle.Data.Get(), GetAbilitySystemComponent());
	return ActiveEffectHandle;
}

void APokemon_Parent::InitializeDefaultAttributes()
{
	CurrentStatHandle = ApplyEffectToSelf(DefaultStatAttributes, 1.f);
	CurrentDependentStatHandle = ApplyEffectToSelf(DependentStatAttributes, 1.f);
}

void APokemon_Parent::InitializeAttributesFromStartupData()
{
	if (!bHasStartupPokemonInfo)
	{
		UE_LOG(LogTemp, Warning, TEXT("InitializeAttributesFromStartupData failed on %s: no startup info"), *GetName());
		InitializeDefaultAttributes();
		return;
	}

	CurrentLevel = StartupPokemonInfo.GetStoredAttributeValue(GameplayTags.Attributes_Stats_Level);
	CurrentXP = StartupPokemonInfo.GetStoredAttributeValue(GameplayTags.Attributes_Stats_XP);
	EffortLevelBaseMap = StartupPokemonInfo.GetStoredEffortLevelBaseValuesMap();

	// Re-apply the standard attribute effects, but now they use the restored
	// CurrentLevel and CurrentXP that were assigned in SetPokemonStartup().
	InitializeDefaultAttributes();

	UPokemonBaseAttributeSet* PAS = GetPokemonAS();
	if (!PAS)
	{
		UE_LOG(LogTemp, Warning, TEXT("InitializeAttributesFromStartupData failed on %s: no attribute set"), *GetName());
		return;
	}

	const bool bHasStoredStamina =StartupPokemonInfo.HasStoredAttributeValue(	GameplayTags.Attributes_Vital_Stamina	);
	const float StoredStamina =	StartupPokemonInfo.GetStoredAttributeValue(		GameplayTags.Attributes_Vital_Stamina	);

	const float StoredHealth = StartupPokemonInfo.GetStoredAttributeValue(GameplayTags.Attributes_Vital_HP);
	const float StoredMaxHealth = StartupPokemonInfo.GetStoredAttributeValue(GameplayTags.Attributes_Stats_MaxHP);
	const float StoredLevel = StartupPokemonInfo.GetStoredAttributeValue(GameplayTags.Attributes_Stats_Level);
	const float StoredXP = StartupPokemonInfo.GetStoredAttributeValue(GameplayTags.Attributes_Stats_XP);

	// Restore values that should persist from party state.
	// Only set them if they exist in the stored data.
	if (StoredLevel > 0.f)
	{
		PAS->SetCurrentLevel(StoredLevel);
		CurrentLevel = FMath::RoundToInt(StoredLevel);
	}

	if (StoredXP >= 0.f)
	{
		PAS->SetXP(StoredXP);
		CurrentXP = FMath::RoundToInt(StoredXP);
	}

	if (StoredMaxHealth > 0.f)
	{
		PAS->SetMaxHealth(StoredMaxHealth);
	}

	if (bHasStoredStamina)
	{
		PAS->SetStamina(FMath::Clamp(StoredStamina, 0.f, PAS->GetMaxStamina()));
	}
	else
	{
		// First initialization.
		PAS->SetStamina(PAS->GetMaxStamina());
	}

	if (StoredHealth > 0.f)
	{
		PAS->SetHealth(StoredHealth);
	}
	else if (StoredMaxHealth > 0.f)
	{
		PAS->SetHealth(StoredMaxHealth);
	}

	UE_LOG(LogTemp, Warning, TEXT(
		"InitializeAttributesFromStartupData on %s | "
		"Level=%d XP=%d | HP=%.2f/%.2f | "
		"Stamina=%.2f/%.2f"
	),
		*GetName(),
		CurrentLevel,
		CurrentXP,
		PAS->GetHealth(),
		PAS->GetMaxHealth(),
		PAS->GetStamina(),
		PAS->GetMaxStamina()
	);
}

void APokemon_Parent::ReinitializeDefaultAttributes()
{
	AbilitySystemComponent->RemoveActiveGameplayEffect(CurrentStatHandle);
	AbilitySystemComponent->RemoveActiveGameplayEffect(CurrentDependentStatHandle);
	InitializeDefaultAttributes();
}

void APokemon_Parent::InitAbilityActorInfo()
{
	AbilitySystemComponent->InitAbilityActorInfo(this, this);
	Cast<UPokemonAbilitySystemComponent>(AbilitySystemComponent)->AbilityActorInfoSet();

	if (!HasAuthority())
	{
		return;
	}

	if (bSpawnedFromPartyStartup && bHasStartupPokemonInfo)
	{
		InitializeAttributesFromStartupData();
		StaminaComponent->RefreshRegenerationState();
	}
	else
	{
		InitializeDefaultAttributes();
	}
}

void APokemon_Parent::OnRep_StartupPokemonInfo()
{
	bHasStartupPokemonInfo = true;
	bSpawnedFromPartyStartup = true;

	Gender = StartupPokemonInfo.Gender;
	Nature = StartupPokemonInfo.Nature;
	EffortLevelBaseMap = StartupPokemonInfo.GetStoredEffortLevelBaseValuesMap();
	CurrentLevel = StartupPokemonInfo.GetStoredAttributeValue(GameplayTags.Attributes_Stats_Level);
	CurrentXP = StartupPokemonInfo.GetStoredAttributeValue(GameplayTags.Attributes_Stats_XP);
	MovesetComponent->SetupMoveset(StartupPokemonInfo.CurrentPokemonMoves);
	SpawnPointTag = GameplayTags.SpawnPoint_ComeOnOut;
}


void APokemon_Parent::SetIsCaught(bool bNewIsCaught)
{
	if (OwnershipComponent)
	{
		OwnershipComponent->SetIsCaught(bNewIsCaught);
	}
}

bool APokemon_Parent::GetIsCaught() const
{
	return OwnershipComponent && OwnershipComponent->IsCaught();
}

AActor* APokemon_Parent::GetCurrentTrainer() const
{
	return OwnershipComponent ? OwnershipComponent->GetCurrentTrainer() : nullptr;
}

EPokemonStatus APokemon_Parent::GetPokemonStatus() const
{
	return OwnershipComponent ? OwnershipComponent->GetPokemonStatus() : EPokemonStatus::EPS_Wild;
}

bool APokemon_Parent::IsOwnedByTrainer(const AActor* TrainerActor) const
{
	return OwnershipComponent && OwnershipComponent->IsOwnedByTrainer(TrainerActor);
}

void APokemon_Parent::ReinitializePresentation()
{
	if (PresentationComponent)
	{
		PresentationComponent->InitializePresentation(
			PokemonDataAsset ? PokemonDataAsset->PresentationProfile.Get() : nullptr);
	}
}

bool APokemon_Parent::HasTrainer() const
{
	return OwnershipComponent && OwnershipComponent->HasTrainer();
}

void APokemon_Parent::BindTrainerTargetDelegate(AActor* TrainerActor)
{
	if (ATrainerCharacter* Trainer = Cast<ATrainerCharacter>(TrainerActor))
	{
		Trainer->OnTargetRegistered.RemoveDynamic(this, &APokemon_Parent::GetReadyForCombat);
		Trainer->OnTargetRegistered.AddDynamic(this, &APokemon_Parent::GetReadyForCombat);
	}
}

void APokemon_Parent::UnbindTrainerTargetDelegate(AActor* TrainerActor)
{
	if (ATrainerCharacter* Trainer = Cast<ATrainerCharacter>(TrainerActor))
	{
		Trainer->OnTargetRegistered.RemoveDynamic(this, &APokemon_Parent::GetReadyForCombat);
	}
}

FPokemonCommandTarget APokemon_Parent::BuildCommandTargetFromAimData(const FAimData& AimData)
{
	if (CommandComponent)
	{
		return CommandComponent->BuildCommandTargetFromAimData(AimData);
	}
	return FPokemonCommandTarget();
}

void APokemon_Parent::SetCommandTargetFromAimData(const FAimData& AimData)
{
	if (CommandComponent)
	{
		CommandComponent->SetCommandTargetFromAimData(AimData);
	}
}

bool APokemon_Parent::ResolveCurrrentCommandTargetLocation(FVector& OutTargetLocation) const
{
	if (!CommandComponent)
	{
		OutTargetLocation = FVector::ZeroVector;
		return false;
	}

	return CommandComponent->ResolveCurrentCommandTargetLocation(OutTargetLocation);
}

void APokemon_Parent::PrepareForFieldRemoval()
{
	if (FieldPresenceComponent)
	{
		FieldPresenceComponent->PrepareForFieldRemoval();
	}
}

void APokemon_Parent::ClearTrainerBindings()
{
	if (OwnershipComponent)
	{
		OwnershipComponent->ClearTrainerBindings();
	}
}

void APokemon_Parent::ApplyPokemonKnockback(const FVector& KnockbackVelocity, bool bCanCauseFaint, bool bForceRagdoll)
{
	if (IncapacitationComponent)
	{
		IncapacitationComponent->ApplyKnockback(KnockbackVelocity, bCanCauseFaint, bForceRagdoll);
	}
}

void APokemon_Parent::EnterCollapsedFaint()
{
	if (IncapacitationComponent)
	{
		IncapacitationComponent->EnterCollapsedFaint();
	}
}

void APokemon_Parent::BeginManualReturnAfterFaint()
{
	if (IncapacitationComponent)
	{
		IncapacitationComponent->BeginManualReturn();
	}
}

bool APokemon_Parent::IsPokemonProne() const
{
	return IncapacitationComponent && IncapacitationComponent->IsProne();
}

bool APokemon_Parent::IsFainted() const
{
	return IncapacitationComponent ? IncapacitationComponent->IsFainted() : false;
}

bool APokemon_Parent::IsIncapacitated() const
{
	return IncapacitationComponent ? IncapacitationComponent->IsIncapacitated() : false;
}

bool APokemon_Parent::CanAct() const
{
	// Reject callback-driven starts through both the legacy and sequenced routes.
	if (IntentSequenceComponent && IntentSequenceComponent->IsInterruptingMoves())
	{
		return false;
	}

	const bool bCanActFromIncapacitation = IncapacitationComponent
		? IncapacitationComponent->CanAct()
		: true;

	const bool bCanActFromCombatState = CombatStateComponent
		? CombatStateComponent->CanAct()
		: true;

	const bool bCanActFromHitStop = HitStopComponent
		? !HitStopComponent->IsHitStopActive()
		: true;

	return bCanActFromIncapacitation && bCanActFromCombatState && bCanActFromHitStop;
}

bool APokemon_Parent::CanBeCombatTargeted() const
{
	return IncapacitationComponent ? IncapacitationComponent->CanBeCombatTargeted() : false;
}

bool APokemon_Parent::IsPokemonFaintedProne() const
{
	return IncapacitationComponent ? IncapacitationComponent->IsFaintedProne() : false;
}

void APokemon_Parent::Fainted(const FVector& DeathImpulse)
{
	if (bIsDead)
	{
		return;
	}

	bIsDead = true;
	const FGuid PreviousCommand = CommandComponent ? CommandComponent->GetActiveTrainerCommandId() : FGuid();
	const FScopedPokemonMoveInterruption Stop(this, TEXT("OwnerFainted"));

	// Preserve ordinary and legacy faint handling. Never target a callback's replacement.
	if (CommandComponent && CommandComponent->IsSequencedCommand(PreviousCommand))
	{
		CommandComponent->CancelSequencedCommand(PreviousCommand, TEXT("OwnerFainted"));
	}
	else if (CommandComponent && PreviousCommand.IsValid()
		&& CommandComponent->GetActiveTrainerCommandId() == PreviousCommand)
	{
		AttackEnded();
	}

	UE_LOG(LogTemp, Warning, TEXT("%s has fainted."), *GetNameSafe(this));

	if (!DeathImpulse.IsNearlyZero())
	{
		ApplyPokemonKnockback(DeathImpulse, true, true);
		return;
	}

	EnterCollapsedFaint();
}

void APokemon_Parent::Debug_TestCollapseFaint()
{
	UE_LOG(LogTemp, Warning, TEXT("[DEBUG][%s] Debug_TestCollapseFaint called"), *GetNameSafe(this));

	Debug_ResetDeadFlag();
	Fainted(FVector::ZeroVector);
}

void APokemon_Parent::Debug_TestHeavyFaint()
{
	UE_LOG(LogTemp, Warning, TEXT("[DEBUG][%s] Debug_TestHeavyFaint called"), *GetNameSafe(this));

	Debug_ResetDeadFlag();

	const FVector DebugImpulse =
		(GetActorForwardVector() * 1500.f) +
		(FVector::UpVector * 250.f);

	Fainted(DebugImpulse);
}

void APokemon_Parent::Debug_TestManualReturn()
{
	const bool bCanReturn = IncapacitationComponent && IncapacitationComponent->CanBeReturned();

	UE_LOG(LogTemp, Warning, TEXT("[DEBUG][%s] Debug_TestManualReturn called | CanReturn=%s | IsProne=%s | IsFaintedProne=%s"),
		*GetNameSafe(this),
		bCanReturn ? TEXT("true") : TEXT("false"),
		IsPokemonProne() ? TEXT("true") : TEXT("false"),
		IsPokemonFaintedProne() ? TEXT("true") : TEXT("false"));

	BeginManualReturnAfterFaint();
}

void APokemon_Parent::Debug_ResetDeadFlag()
{
	UE_LOG(LogTemp, Warning, TEXT("[DEBUG][%s] Debug_ResetDeadFlag called | Old bIsDead=%s"),
		*GetNameSafe(this),
		bIsDead ? TEXT("true") : TEXT("false"));

	bIsDead = false;
}

void APokemon_Parent::InteractWithFaintedPokemon(AActor* InteractingActor)
{
	UE_LOG(LogTemp, Warning, TEXT("[DEBUG][%s] InteractWithFaintedPokemon called by %s | CanInteract=%s | IsFaintedProne=%s"),
		*GetNameSafe(this),
		*GetNameSafe(InteractingActor),
		CanInteractWhileFainted() ? TEXT("true") : TEXT("false"),
		IsPokemonFaintedProne() ? TEXT("true") : TEXT("false"));

	if (!CanInteractWhileFainted())
	{
		return;
	}

	// Placeholder for future interaction logic:
	// - Trainer-owned care / recovery item
	// - Wild gratitude
	// - Friendship / notoriety hooks
}

bool APokemon_Parent::CanInteractWhileFainted() const
{
	return IsPokemonFaintedProne();
}

void APokemon_Parent::HandleDefeatedBy(AActor* DefeatingActor, const FVector& DeathImpulse)
{
	if (bIsDead)
	{
		return;
	}

	AwardDefeatXPTo(DefeatingActor);

	Fainted(DeathImpulse);

	if (APokemon_Parent* WinningPokemon = Cast<APokemon_Parent>(DefeatingActor))
	{
		WinningPokemon->DisengageFromCombat();
	}
}

void APokemon_Parent::AwardDefeatXPTo(AActor* DefeatingActor)
{
	if (!DefeatingActor)
	{
		return;
	}

	if (!DefeatingActor->Implements<UPokemonCombatInterface>())
	{
		return;
	}

	const FGameplayTag IncomingXPTag = FPokemonGameplayTags::Get().Attributes_Meta_IncomingXP;

	FGameplayEventData Payload;
	Payload.EventTag = IncomingXPTag;
	Payload.EventMagnitude = static_cast<float>(GetXPBaseReward());
	Payload.Instigator = this;
	Payload.Target = DefeatingActor;

	UAbilitySystemBlueprintLibrary::SendGameplayEventToActor(DefeatingActor, IncomingXPTag, Payload);
}

void APokemon_Parent::Return()
{
	if (FieldPresenceComponent)
	{
		FieldPresenceComponent->ReturnToFieldStorage();
	}
}

void APokemon_Parent::Dissolve()
{
	if (IsValid(ReturnMaterialInstance))
	{
		UMaterialInstanceDynamic* DynamicMatInst = UMaterialInstanceDynamic::Create(ReturnMaterialInstance, this);
		GetMesh()->SetMaterial(0, DynamicMatInst);
		StartDissolveTimeline(DynamicMatInst);
	}
}

void APokemon_Parent::SetupPokemonOnSpawn(UPokemonDataAsset* ResetAsset)
{
}


void APokemon_Parent::SetMovementSpeed(EMovementSpeed NewMovementSpeed, float MoveMultiplier)
{
	TraversalMovementSpeedMode = NewMovementSpeed;
	float NewSpeed = 0.0f;
	switch (NewMovementSpeed)
	{
	case EMovementSpeed::EMS_Idle:
		NewSpeed = 0.0f;
		break;
	case EMovementSpeed::EMS_Walking:
		NewSpeed = GetWalkingSpeed();
		break;
	case  EMovementSpeed::EMS_Running:
		NewSpeed = GetRunningSpeed();
		break;
	case EMovementSpeed::EMS_Engaging:
		if (GetPokemonActiveMove())
			NewSpeed = GetEngagedSpeed(MoveMultiplier);
		else
			NewSpeed = GetEngagedSpeed();
		break;
	case EMovementSpeed::EMS_DefaultMax:
		break;
	default:
		break;
	}
	GetCharacterMovement()->MaxWalkSpeed = NewSpeed;
}

float APokemon_Parent::GetNaturalTraversalMovementSpeed()
{
	if (!GetPokemonAS())
	{
		return 0.f;
	}
	float NaturalSpeed = GetRunningSpeed(); // Idle still has a physical forward-jump capability.
	if (TraversalMovementSpeedMode == EMovementSpeed::EMS_Walking)
	{
		NaturalSpeed = GetWalkingSpeed();
	}
	else if (TraversalMovementSpeedMode == EMovementSpeed::EMS_Engaging)
	{
		NaturalSpeed = GetEngagedSpeed(1.f);
	}
	const float CurrentMax = GetCharacterMovement()->MaxWalkSpeed;
	return FMath::Max(0.f, CurrentMax > 0.f ? FMath::Min(CurrentMax, NaturalSpeed) : NaturalSpeed);
}

#pragma region IPokemonCombatInterface

int32 APokemon_Parent::GetPokemonLevel()
{
	return CurrentLevel;
}

float APokemon_Parent::GetNatureMultiplier(const FGameplayTag& StatTagToBeModified)
{
	return NatureModifier(Nature, StatTagToBeModified);
}

AActor* APokemon_Parent::GetAvatar_Implementation()
{
	return this;
}

AActor* APokemon_Parent::GetCombatTarget_Implementation()
{
	APokemonAIController* AIController = GetPokemonController();
	return IsValid(AIController) ? AIController->GetCombatTarget() : nullptr;
}

int32 APokemon_Parent::GetELB(int32 BaseStat, const FGameplayTag& StatTag)
{
	return CalculateEffortLevelBase(BaseStat, CurrentLevel, StatTag);
}

int32 APokemon_Parent::GetELBValue(const FGameplayTag& StatTag)
{
	return EffortLevelBaseMap[StatTag];
}

FVector APokemon_Parent::GetCombatSocketLocation_Implementation(const FGameplayTag& MontageTag)
{
	if (CombatSocketComponent)
	{
		return CombatSocketComponent->GetCombatSocketLocation(MontageTag);
	}
	return FVector::ZeroVector;
}

float APokemon_Parent::GetTypeMatchup(EElementalType AttackingType)
{
	return TypeChartDamageMultiplier(AttackingType, GetPokemonElementalTypes());
}

FPokemonTypeInfo APokemon_Parent::GetPokemonElementalTypes()
{
	FPokemonTypeInfo NewTypeInfo;
	NewTypeInfo.FirstType = PokemonDataAsset->FirstType;
	NewTypeInfo.SecondType = PokemonDataAsset->SecondType;
	return NewTypeInfo;
}


int32 APokemon_Parent::GetBaseStatFromTag(const FGameplayTag& StatTag)
{
	return PokemonDataAsset->GetStatFromTag(StatTag);
}
#pragma endregion

void APokemon_Parent::CombatReady(AActor* Target)
{
	if (!PokemonController)
	{
		PokemonController = GetPokemonController();
	}

	if (!PokemonController)
	{
		UE_LOG(LogTemp, Warning, TEXT("CombatReady failed: PokemonController is null on %s."), *GetNameSafe(this));
		return;
	}

	APokemon_Parent* PokemonTarget = Cast<APokemon_Parent>(Target);

	if (!PokemonTarget || PokemonTarget == this)
	{
		PokemonController->ClearCombatTarget();
		return;
	}

	PokemonController->SetCombatTarget(PokemonTarget);
}

void APokemon_Parent::GetReadyForCombat(const FHitResult& CombatHitResult)
{
	const FPokemonCommandTarget CommandTarget = BuildCommandTargetFromHit(CombatHitResult);
	SetCommandTarget(CommandTarget);

	if (!PokemonController)
	{
		PokemonController = GetPokemonController();
	}

	if (!PokemonController)
	{
		return;
	}

	if (CommandTarget.TargetType == EPokemonCommandTargetType::EnemyPokemon)
	{
		APokemon_Parent* PokemonTarget = Cast<APokemon_Parent>(CommandTarget.TargetActor.Get());

		if (!PokemonTarget || PokemonTarget == this)
		{
			PokemonController->ClearCombatTarget();
			return;
		}

		PokemonController->SetCombatTarget(PokemonTarget);
		ApplyEffectToSelf(StaminaRecoveryEffect, 1.f);

		PokemonTarget->CombatReady(this);
		return;
	}

	PokemonController->ClearCombatTarget();
}

void APokemon_Parent::DisengageFromCombat()
{
	APokemonAIController* AIController = GetPokemonController();
	if (!AIController)
	{
		const FScopedPokemonMoveInterruption Stop(this,TEXT("CombatEnded"));
		return;
	}

	AIController->EndCombat();
}

void APokemon_Parent::AdjustXP(int32 NewXP)
{
	CurrentXP = NewXP;
}

void APokemon_Parent::AdjustLevel(int32 NewLevel)
{
	CurrentLevel = NewLevel;
}

int32 APokemon_Parent::GetXPBaseReward()
{
	return PokemonDataAsset->BaseXPReward;
}

int32 APokemon_Parent::GetExperienceNeededAtLevel(int32 Level)
{
	return UPokemonAbilitySystemLibrary::GetNeededPokemonXPAtLevel(this, Level, PokemonDataAsset->XpStyle);
}

int32 APokemon_Parent::GetExperienceAtLevel(int32 Level)
{
	return UPokemonAbilitySystemLibrary::GetPokemonXPAtLevel(this, Level, PokemonDataAsset->XpStyle);
}

void APokemon_Parent::UpdatePokemonInfoInParty_Implementation()
{
	AActor* Trainer = GetCurrentTrainer();

	if (Trainer && Trainer->Implements<UPlayerInterface>())
	{
		IPlayerInterface::Execute_UpdatePokemonInfoInParty(Trainer, this);
	}
}

bool APokemon_Parent::IsTargetable_Implementation() const
{
	return true;
}

bool APokemon_Parent::CanBeLockOnTargeted_Implementation(EAimContext AimContext) const
{
	if (ITargetableInterface::Execute_IsFaintedForTargeting(this))
	{
		return false;
	}

	switch (AimContext)
	{
	case EAimContext::Combat:
	case EAimContext::Capture:
		return true;
	case EAimContext::Interaction:
	case EAimContext::CommandMove:
	default:
		return false;
	}
}

bool APokemon_Parent::CanBeFreeAimTargeted_Implementation(EAimContext AimContext) const
{
	return CanBeLockOnTargeted_Implementation(AimContext);
}

bool APokemon_Parent::IsFaintedForTargeting_Implementation() const
{
	// Replace with your actual fainted state logic
// e.g. return CurrentPokemonState == EPokemonState::Fainted;
	return false;
}

bool APokemon_Parent::IsTargetObscured_Implementation() const
{
	// Later:
	// - Smokescreen gameplay tag
	// - Double Team gameplay tag
	// - Sand Veil + Sandstorm combo
	return false;
}

bool APokemon_Parent::IsTargetHidden_Implementation() const
{
	// Later:
// - untargetable state
// - underground / vanished state
// - illusion / phase states
	return false;
}

FVector APokemon_Parent::GetTargetAimPoint_Implementation() const
{
	const FName SocketName = GetTargetingSocketName_Implementation();

	if (GetMesh() && SocketName != NAME_None && GetMesh()->DoesSocketExist(SocketName))
	{
		return GetMesh()->GetSocketLocation(SocketName);
	}

	return GetActorLocation() + FVector(0.f, 0.f, 60.f);
}

FVector APokemon_Parent::GetLockOnFocusPoint_Implementation() const
{
	return GetTargetAimPoint_Implementation();
}

FName APokemon_Parent::GetTargetingSocketName_Implementation() const
{
	return TEXT("head");
}

bool APokemon_Parent::IsHostileToActor_Implementation(const AActor* RequestingActor) const
{
	// Replace with your ownership/team comparison
	// Wild pokemon: probably hostile to player in combat context
	// Trainer-owned: compare trainer/team/faction
	return RequestingActor != this;
}

bool APokemon_Parent::IsCatchableTarget_Implementation() const
{
	// Replace with your actual logic:
// wild + not owned + not fainted + maybe special restrictions
	return true;
}

float APokemon_Parent::GetTargetPriorityScore_Implementation() const
{
	return 0.0f;
}

UPokemonAbilitySystemComponent* APokemon_Parent::GetPokemonASC()
{
	if (!PokemonASC)
		PokemonASC = CastChecked<UPokemonAbilitySystemComponent>(AbilitySystemComponent);
	return PokemonASC;
}

UPokemonBaseAttributeSet* APokemon_Parent::GetPokemonAS()
{
	if (!PokemonAS)
		PokemonAS = CastChecked<UPokemonBaseAttributeSet>(AttributeSet);
	return PokemonAS;
}

void APokemon_Parent::SetPokemonTrainer(AActor* NewTrainer)
{
	if (OwnershipComponent)
	{
		OwnershipComponent->SetPokemonTrainer(NewTrainer);
	}
}


#pragma region Damage Component

float APokemon_Parent::NatureModifier(ENatureType CurrentNature, const FGameplayTag& StatTagToBeModified)
{
	float StatModifier = 1;
	switch (CurrentNature)
	{
	case ENatureType::ENT_None:
		break;
	case ENatureType::ENT_Bashful:
		break;
	case ENatureType::ENT_Docile:
		break;
	case ENatureType::ENT_Hardy:
		break;
	case ENatureType::ENT_Quirky:
		break;
	case ENatureType::ENT_Serious:
		break;
	case ENatureType::ENT_Adamant:
		if (StatTagToBeModified.MatchesTagExact(GameplayTags.Attributes_Stats_Attack))
			StatModifier = 1.1f;
		if (StatTagToBeModified.MatchesTagExact(GameplayTags.Attributes_Stats_SpecialAttack))
			StatModifier = 0.9f;
		break;
	case ENatureType::ENT_Modest:
		if (StatTagToBeModified.MatchesTagExact(GameplayTags.Attributes_Stats_SpecialAttack))
			StatModifier = 1.1f;
		if (StatTagToBeModified.MatchesTagExact(GameplayTags.Attributes_Stats_Attack))
			StatModifier = 0.9f;
		break;
	case ENatureType::ENT_Bold:
		if (StatTagToBeModified.MatchesTagExact(GameplayTags.Attributes_Stats_Defense))
			StatModifier = 1.1f;
		if (StatTagToBeModified.MatchesTagExact(GameplayTags.Attributes_Stats_Attack))
			StatModifier = 0.9f;
		break;
	case ENatureType::ENT_Brave:
		if (StatTagToBeModified.MatchesTagExact(GameplayTags.Attributes_Stats_Attack))
			StatModifier = 1.1f;
		if (StatTagToBeModified.MatchesTagExact(GameplayTags.Attributes_Stats_Speed))
			StatModifier = 0.9f;
		break;
	case ENatureType::ENT_Calm:
		if (StatTagToBeModified.MatchesTagExact(GameplayTags.Attributes_Stats_SpecialDefense))
			StatModifier = 1.1f;
		if (StatTagToBeModified.MatchesTagExact(GameplayTags.Attributes_Stats_Attack))
			StatModifier = 0.9f;
		break;
	case ENatureType::ENT_Careful:
		if (StatTagToBeModified.MatchesTagExact(GameplayTags.Attributes_Stats_SpecialDefense))
			StatModifier = 1.1f;
		if (StatTagToBeModified.MatchesTagExact(GameplayTags.Attributes_Stats_SpecialAttack))
			StatModifier = 0.9f;
		break;
	case ENatureType::ENT_Gentle:
		if (StatTagToBeModified.MatchesTagExact(GameplayTags.Attributes_Stats_SpecialDefense))
			StatModifier = 1.1f;
		if (StatTagToBeModified.MatchesTagExact(GameplayTags.Attributes_Stats_Defense))
			StatModifier = 0.9f;
		break;
	case ENatureType::ENT_Hasty:
		if (StatTagToBeModified.MatchesTagExact(GameplayTags.Attributes_Stats_Speed))
			StatModifier = 1.1f;
		if (StatTagToBeModified.MatchesTagExact(GameplayTags.Attributes_Stats_Defense))
			StatModifier = 0.9f;
		break;
	case ENatureType::ENT_Jolly:
		if (StatTagToBeModified.MatchesTagExact(GameplayTags.Attributes_Stats_Speed))
			StatModifier = 1.1f;
		if (StatTagToBeModified.MatchesTagExact(GameplayTags.Attributes_Stats_SpecialAttack))
			StatModifier = 0.9f;
		break;
	case ENatureType::ENT_Lax:
		if (StatTagToBeModified.MatchesTagExact(GameplayTags.Attributes_Stats_Defense))
			StatModifier = 1.1f;
		if (StatTagToBeModified.MatchesTagExact(GameplayTags.Attributes_Stats_SpecialDefense))
			StatModifier = 0.9f;
		break;
	case ENatureType::ENT_Lonely:
		if (StatTagToBeModified.MatchesTagExact(GameplayTags.Attributes_Stats_Attack))
			StatModifier = 1.1f;
		if (StatTagToBeModified.MatchesTagExact(GameplayTags.Attributes_Stats_Defense))
			StatModifier = 0.9f;
		break;
	case ENatureType::ENT_Mild:
		if (StatTagToBeModified.MatchesTagExact(GameplayTags.Attributes_Stats_SpecialAttack))
			StatModifier = 1.1f;
		if (StatTagToBeModified.MatchesTagExact(GameplayTags.Attributes_Stats_Defense))
			StatModifier = 0.9f;
		break;
	case ENatureType::ENT_Naughty:
		if (StatTagToBeModified.MatchesTagExact(GameplayTags.Attributes_Stats_Attack))
			StatModifier = 1.1f;
		if (StatTagToBeModified.MatchesTagExact(GameplayTags.Attributes_Stats_SpecialDefense))
			StatModifier = 0.9f;
		break;
	case ENatureType::ENT_Quiet:
		if (StatTagToBeModified.MatchesTagExact(GameplayTags.Attributes_Stats_SpecialAttack))
			StatModifier = 1.1f;
		if (StatTagToBeModified.MatchesTagExact(GameplayTags.Attributes_Stats_Speed))
			StatModifier = 0.9f;
		break;
	case ENatureType::ENT_Timid:
		if (StatTagToBeModified.MatchesTagExact(GameplayTags.Attributes_Stats_Speed))
			StatModifier = 1.1f;
		if (StatTagToBeModified.MatchesTagExact(GameplayTags.Attributes_Stats_Attack))
			StatModifier = 0.9f;
		break;
	case ENatureType::ENT_Relaxed:
		if (StatTagToBeModified.MatchesTagExact(GameplayTags.Attributes_Stats_Defense))
			StatModifier = 1.1f;
		if (StatTagToBeModified.MatchesTagExact(GameplayTags.Attributes_Stats_Speed))
			StatModifier = 0.9f;
		break;
	case ENatureType::ENT_Sassy:
		if (StatTagToBeModified.MatchesTagExact(GameplayTags.Attributes_Stats_SpecialDefense))
			StatModifier = 1.1f;
		if (StatTagToBeModified.MatchesTagExact(GameplayTags.Attributes_Stats_Speed))
			StatModifier = 0.9f;
		break;
	case ENatureType::ENT_Rash:
		if (StatTagToBeModified.MatchesTagExact(GameplayTags.Attributes_Stats_SpecialAttack))
			StatModifier = 1.1f;
		if (StatTagToBeModified.MatchesTagExact(GameplayTags.Attributes_Stats_SpecialDefense))
			StatModifier = 0.9f;
		break;
	case ENatureType::ENT_Naive:
		if (StatTagToBeModified.MatchesTagExact(GameplayTags.Attributes_Stats_Speed))
			StatModifier = 1.1f;
		if (StatTagToBeModified.MatchesTagExact(GameplayTags.Attributes_Stats_SpecialDefense))
			StatModifier = 0.9f;
		break;
	case ENatureType::ENT_Impish:
		if (StatTagToBeModified.MatchesTagExact(GameplayTags.Attributes_Stats_Defense))
			StatModifier = 1.1f;
		if (StatTagToBeModified.MatchesTagExact(GameplayTags.Attributes_Stats_SpecialAttack))
			StatModifier = 0.9f;
		break;
	default:
		break;
	}
	return StatModifier;
}

int32 APokemon_Parent::CalculateEffortLevelBase(int32 BaseStat, int32 AsCurrentLevel, const FGameplayTag& StatTag)
{
	return FMath::RoundToInt(((FMath::Sqrt(float(BaseStat)) * MultiplierMap[EffortLevelBaseMap[StatTag]]) + AsCurrentLevel) / 2.5f);
}

float APokemon_Parent::TypeChartDamageMultiplier(EElementalType DamageElementType, const FPokemonTypeInfo& PokemonTypes)
{
	if (!TypeChartDataTable)
	{
		UE_LOG(LogTemp, Error,
			TEXT("[APokemon_Parent] TypeChartDamageMultiplier failed: TypeChartDataTable is null on %s."),
			*GetNameSafe(this)
		);

		return 1.f;
	}

	if (!TypeResponse.Contains(PokemonTypes.FirstType))
	{
		UE_LOG(LogTemp, Error,
			TEXT("[APokemon_Parent] TypeChartDamageMultiplier failed: FirstType [%d] not found in TypeResponse map on %s."),
			static_cast<int32>(PokemonTypes.FirstType),
			*GetNameSafe(this)
		);

		return 1.f;
	}

	const FName FirstTypeRowName = TypeResponse[PokemonTypes.FirstType];

	const FTypeChartMatchup* FirstTypeChart =
		TypeChartDataTable->FindRow<FTypeChartMatchup>(
			FirstTypeRowName,
			TEXT("[APokemon_Parent] TypeChartDamageMultiplier FirstType"),
			true
		);

	if (!FirstTypeChart)
	{
		UE_LOG(LogTemp, Error,
			TEXT("[APokemon_Parent] TypeChartDamageMultiplier failed: Missing first type row [%s] in TypeChartDataTable on %s."),
			*FirstTypeRowName.ToString(),
			*GetNameSafe(this)
		);

		return 1.f;
	}

	float X = 1.f;
	float Y = 1.f;

	if (FirstTypeChart->TypeResponse.Contains(DamageElementType))
	{
		X = FirstTypeChart->TypeResponse[DamageElementType];
	}
	else
	{
		UE_LOG(LogTemp, Error,
			TEXT("[APokemon_Parent] TypeChartDamageMultiplier failed: First type row [%s] has no response for attacking type [%d]."),
			*FirstTypeRowName.ToString(),
			static_cast<int32>(DamageElementType)
		);
	}

	if (PokemonTypes.SecondType != EElementalType::EET_None)
	{
		if (!TypeResponse.Contains(PokemonTypes.SecondType))
		{
			UE_LOG(LogTemp, Error,
				TEXT("[APokemon_Parent] TypeChartDamageMultiplier failed: SecondType [%d] not found in TypeResponse map on %s."),
				static_cast<int32>(PokemonTypes.SecondType),
				*GetNameSafe(this)
			);

			return X;
		}

		const FName SecondTypeRowName = TypeResponse[PokemonTypes.SecondType];

		const FTypeChartMatchup* SecondTypeChart =
			TypeChartDataTable->FindRow<FTypeChartMatchup>(
				SecondTypeRowName,
				TEXT("[APokemon_Parent] TypeChartDamageMultiplier SecondType"),
				true
			);

		if (!SecondTypeChart)
		{
			UE_LOG(LogTemp, Error,
				TEXT("[APokemon_Parent] TypeChartDamageMultiplier failed: Missing second type row [%s] in TypeChartDataTable on %s."),
				*SecondTypeRowName.ToString(),
				*GetNameSafe(this)
			);

			return X;
		}

		if (SecondTypeChart->TypeResponse.Contains(DamageElementType))
		{
			Y = SecondTypeChart->TypeResponse[DamageElementType];
		}
		else
		{
			UE_LOG(LogTemp, Error,
				TEXT("[APokemon_Parent] TypeChartDamageMultiplier failed: Second type row [%s] has no response for attacking type [%d]."),
				*SecondTypeRowName.ToString(),
				static_cast<int32>(DamageElementType)
			);
		}
	}

	return X * Y;
}

float APokemon_Parent::GetRunningSpeed()
{
	return GetPokemonAS()->GetSpeed() * 3.5f * .75f;
}

float APokemon_Parent::GetWalkingSpeed()
{
	return GetPokemonAS()->GetSpeed() * 3.5f * .55f;
}

float APokemon_Parent::GetEngagedSpeed(float MoveMultiplier)
{
	return GetPokemonAS()->GetSpeed() * MoveMultiplier * 3.5f;
}
#pragma endregion

