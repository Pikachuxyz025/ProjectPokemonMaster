// Fill out your copyright notice in the Description page of Project Settings.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "Characters/CharacterTypes.h"
#include "GameplayEffectTypes.h"
#include "Interfaces/DamageInterface.h"
#include "Interfaces/PokemonCombatInterface.h"
#include "Interfaces/TargetableInterface.h"
#include "AbilitySystemInterface.h"
#include "ActorComponents/TargetingType.h"
#include "GameplayTags/PokemonGameplayTags.h"
#include"Navigation/PokemonTraversalTypes.h"
#include "GameplayTagContainer.h"
#include "Command/PokemonCommandTypes.h"
#include "Pokemon_Parent.generated.h"


DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnAttackEnd);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnDodgeEnd);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnCharging);

class UGameplayEffect;
class UPokemonGameplayAbilities;
class UPokemonStatInfoDataAsset;
class UAbilitySystemComponent;
class UPokemonIncapacitationComponent;
class UAttributeSet;
class UDataTable;
class UPokemonDataAsset;
class UBoxComponent;
class UPokemonMoveDataAsset;
struct FPokemonTypeInfo;
class UBehaviorTree;
class APokemonAIController;
struct FPropertyChangedEvent;
class UPokemonNavigationComponent;
class UPokemonPresentationComponent;
class UPokemonJumpExecutionComponent;
class UPokemonCommandComponent;
class UPokemonIntentSequenceComponent;
class UPokemonOwnershipComponent;
class UPokemonFieldPresenceComponent;
class UMovesetComponent;
class UPokemonCombatSocketComponent;
class UPokemonImpactResolverComponent;
class UPokemonCombatStateComponent;
class UPokemonLandingOrientationComponent;
class UPokemonAirborneRecoveryTelemetryComponent;
class UPokemonHitStopComponent;
class UPokemonStaminaComponent;
class UTargetableComponent;

UCLASS()
class PROJECTMIMIKYU_API APokemon_Parent : public ACharacter, public IDamageInterface, public IAbilitySystemInterface, public IPokemonCombatInterface, public ITargetableInterface
{
	GENERATED_BODY()

public:

	APokemon_Parent();

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pokemon|Traversal")
	FPokemonTraversalCapabilities TraversalCapabilities;

	const FPokemonTraversalCapabilities& GetTraversalCapabilities() const { return TraversalCapabilities; }

	// Current effective Speed conversion, excluding an attack's movement multiplier.
	float GetNaturalTraversalMovementSpeed();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Pokemon|Traversal")
	TObjectPtr<UPokemonJumpExecutionComponent> JumpExecutionComponent;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UPokemonPresentationComponent> PresentationComponent;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UPokemonAirborneRecoveryTelemetryComponent> AirborneRecoveryTelemetryComponent;

	EMovementSpeed TraversalMovementSpeedMode = EMovementSpeed::EMS_Running;

#pragma region Event Calls
	UPROPERTY(BlueprintReadOnly, BlueprintAssignable)
	FOnAttackEnd OnAttackEnd;
	UPROPERTY(BlueprintAssignable)
	FOnCharging OnCharging;
	UPROPERTY(BlueprintAssignable)
	FOnDodgeEnd OnDodgeEnd;
#pragma endregion

	FPokemonGameplayTags GameplayTags = FPokemonGameplayTags::Get();

#if WITH_EDITOR
	virtual void PostEditChangeProperty(FPropertyChangedEvent& Event) override;
#endif

	void AddNewPokemonAbility(TSubclassOf<UPokemonGameplayAbilities> NewAbility, FGameplayTag AbilityInputTag);
protected:

#pragma region Virtual Overrides
virtual void BeginPlay() override;
virtual void PossessedBy(AController* NewController) override;
virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
virtual void ReinitializeDefaultAttributes() override;
#pragma endregion

#pragma region IPokemonCombatInterface
virtual int32 GetPokemonLevel() override;
virtual float GetNatureMultiplier(const FGameplayTag& StatTagToBeModified) override;
virtual AActor* GetAvatar_Implementation() override;
virtual AActor* GetCombatTarget_Implementation() override;
virtual int32 GetELB(int32 BaseStat, const FGameplayTag& StatTag) override;
virtual int32 GetELBValue(const FGameplayTag& StatTag) override;
virtual FVector GetCombatSocketLocation_Implementation(const FGameplayTag& MontageTag) override;
virtual float GetTypeMatchup(EElementalType AttackingType) override;
virtual FPokemonTypeInfo GetPokemonElementalTypes() override;
virtual UPokemonMoveDataAsset* GetPokemonActiveMove() override;
virtual int32 GetBaseStatFromTag(const FGameplayTag& StatTag) override;
virtual void Fainted(const FVector& DeathImpulse) override;
virtual void DisengageFromCombat() override;
virtual void AdjustXP(int32 NewXP) override;
virtual void AdjustLevel(int32 NewLevel) override;
virtual int32 GetXPBaseReward() override;
virtual int32 GetExperienceNeededAtLevel(int32 Level) override;
virtual int32 GetExperienceAtLevel(int32 Level) override;
virtual void UpdatePokemonInfoInParty_Implementation() override;
#pragma endregion

#pragma region ITargetableInterface
virtual bool IsTargetable_Implementation() const override;
virtual bool CanBeLockOnTargeted_Implementation(EAimContext AimContext) const override;
virtual bool CanBeFreeAimTargeted_Implementation(EAimContext AimContext) const override;
virtual bool IsFaintedForTargeting_Implementation() const override;
virtual bool IsTargetObscured_Implementation() const override;
virtual bool IsTargetHidden_Implementation() const override;
virtual FVector GetTargetAimPoint_Implementation() const override;
virtual FVector GetLockOnFocusPoint_Implementation() const override;
virtual FName GetTargetingSocketName_Implementation() const override;
virtual bool IsHostileToActor_Implementation(const AActor* RequestingActor) const override;
virtual bool IsCatchableTarget_Implementation() const override;
virtual float GetTargetPriorityScore_Implementation() const override;
#pragma endregion

UFUNCTION(BlueprintCallable)
virtual	void AttackEnded();

	void AddPokemonAbilities();
	void SetupPokemonUIInfo();
	void UpdatePokemonUIInfo();
	void InitializeDefaultAttributes();
	void InitializeAttributesFromStartupData();
	void InitAbilityActorInfo();

	UFUNCTION()
	void OnRep_StartupPokemonInfo();

	UPROPERTY(Replicated)
	bool bSpawnedFromPartyStartup = false;

	UPROPERTY(ReplicatedUsing = OnRep_StartupPokemonInfo)
	FPokemonInfo StartupPokemonInfo;

	UPROPERTY()
	bool bHasStartupPokemonInfo = false;


	UPROPERTY(VisibleAnywhere)
	TObjectPtr<APokemonAIController> PokemonController;

	UPROPERTY(EditDefaultsOnly)
	TObjectPtr<UBehaviorTree> AIBehaviorTree;

	FPokemonUIInfo PokemonUIInfo;
	FPokemonInfo PokemonInfo;

#pragma region Attributes Setup
	UPROPERTY()
	TObjectPtr<UAbilitySystemComponent> AbilitySystemComponent;

	UPROPERTY()
	TObjectPtr<UAttributeSet> AttributeSet;

	UPROPERTY()
	TObjectPtr<UPokemonAbilitySystemComponent> PokemonASC;

	UPROPERTY()
	TObjectPtr<UPokemonBaseAttributeSet> PokemonAS;

	UPROPERTY(BlueprintReadOnly, EditAnywhere, Category = "Attributes")
	TSubclassOf<UGameplayEffect> DefaultStatAttributes;
// needed an ex
	UPROPERTY(BlueprintReadOnly, EditAnywhere, Category = "Attributes")
	TSubclassOf<UGameplayEffect> DependentStatAttributes;

	UPROPERTY(BlueprintReadOnly, EditAnywhere, Category = "Attributes")
	TSubclassOf<UGameplayEffect> StaminaRecoveryEffect;

	FActiveGameplayEffectHandle ApplyEffectToSelf(TSubclassOf<UGameplayEffect> GameplayEffectClass, float Level);

	UPROPERTY(EditAnywhere, Category = "Abilities")
	TArray<TSubclassOf<UGameplayAbility>> StartupPassiveAbilities;

	UPROPERTY(EditAnywhere, Category = "Abilities|Mobility")
	TSubclassOf<UPokemonGameplayAbilities> DodgeAbility;

	UPROPERTY()
	 FActiveGameplayEffectHandle CurrentStatHandle;
	 UPROPERTY()
	 FActiveGameplayEffectHandle CurrentDependentStatHandle;
#pragma endregion

public:

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Pokemon|Movement",meta = (Categories ="Movement.Mode"))
	FGameplayTag NavigationMovementMode;

	UFUNCTION(BlueprintCallable, Category = "Pokemon|Ownership")
	void SetIsCaught(bool bNewIsCaught);

	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Pokemon|Ownership")
	bool GetIsCaught() const;

	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Pokemon|Ownership")
	AActor* GetCurrentTrainer() const;

	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Pokemon|Ownership")
	EPokemonStatus GetPokemonStatus() const;

	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Pokemon|Ownership")
	bool IsOwnedByTrainer(const AActor* TrainerActor) const;

	UFUNCTION(BlueprintCallable, Category = "Pokemon|Presentation")
	void ReinitializePresentation();

	UFUNCTION(BlueprintCallable, BlueprintPure)
	bool HasTrainer() const;

	void BindTrainerTargetDelegate(AActor* TrainerActor);
	void UnbindTrainerTargetDelegate(AActor* TrainerActor);

	FPokemonCommandTarget BuildCommandTargetFromAimData(const FAimData& AimData);
	void SetCommandTargetFromAimData(const FAimData& AimData);

	UFUNCTION(BlueprintCallable, Category = "Pokemon|Command")
	bool ResolveCurrrentCommandTargetLocation(FVector& OutTargetLocation) const;

#pragma region Server-Authoritative Gameplay
	UFUNCTION()
	void PrepareForFieldRemoval();

	void ClearTrainerBindings();
	#pragma endregion

#pragma region Fainted Chain Entry Points

	UFUNCTION(BlueprintCallable)
	void ApplyPokemonKnockback(const FVector& KnockbackVelocity, bool bCanCauseFaint, bool bForceRagdoll = false);

	UFUNCTION(BlueprintCallable)
	void EnterCollapsedFaint();

	UFUNCTION(BlueprintCallable)
	void BeginManualReturnAfterFaint();

	UFUNCTION(BlueprintCallable)
	bool IsPokemonProne() const;

	UFUNCTION(BlueprintPure, Category = "Pokemon|State")
	bool IsFainted() const;

	UFUNCTION(BlueprintPure, Category = "Pokemon|State")
	bool IsIncapacitated() const;

	UFUNCTION(BlueprintPure, Category = "Pokemon|State")
	bool CanAct() const;

	UFUNCTION(BlueprintPure, Category = "Pokemon|State")
	bool CanBeCombatTargeted() const;

	UFUNCTION(BlueprintCallable)
	bool IsPokemonFaintedProne() const;

	// Debug functions to test the different stages of the fainted chain
	UFUNCTION(BlueprintCallable, Category = "Debug|Faint")
	void Debug_TestCollapseFaint();

	UFUNCTION(BlueprintCallable, Category = "Debug|Faint")
	void Debug_TestHeavyFaint();

	UFUNCTION(BlueprintCallable, Category = "Debug|Faint")
	void Debug_TestManualReturn();

	UFUNCTION(BlueprintCallable, Category = "Debug|Faint")
	void Debug_ResetDeadFlag();

	UFUNCTION(BlueprintCallable)
	void InteractWithFaintedPokemon(AActor* InteractingActor);

	UFUNCTION(BlueprintCallable)
	bool CanInteractWhileFainted() const;
#pragma endregion


	void HandleDefeatedBy(AActor* DefeatingActor,const FVector& DeathImpulse);
	void AwardDefeatXPTo(AActor* DefeatingActor);

	void Return();
	void Dissolve();

	UFUNCTION(BlueprintImplementableEvent)
	void StartDissolveTimeline(UMaterialInstanceDynamic* DynamicMaterialInstance);

	UFUNCTION(BlueprintImplementableEvent)
	void StartWeaponDissolveTimeline(UMaterialInstanceDynamic* DynamicMaterialInstance);

	void SetupPokemonOnSpawn(UPokemonDataAsset* ResetAsset);

	// Dynamic instance that we can change at runtime
	UPROPERTY(VisibleAnywhere, Category = "Elim")
	TObjectPtr<UMaterialInstanceDynamic> DynamicDissolveMaterialInstance;

	// Material instance set on the Blueprint, used with the dynamic material instance
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Elim")
	TObjectPtr<UMaterialInstance> ReturnMaterialInstance;

	void ClearActiveCommandState();

	void Dodge(const FGameplayTag DodgeDirectionTag, const FVector& ReferenceForward);

	UFUNCTION(BlueprintCallable)
	void EndDodge();

	UPROPERTY(EditAnywhere)
	UPokemonDataAsset* PokemonDataAsset;

	UFUNCTION(BlueprintCallable)
	void SetMovementSpeed(EMovementSpeed NewMovementSpeed, float MoveMultiplier = 1.f);

	UPROPERTY(EditDefaultsOnly, meta = (Categories = "SpawnPoint"))
	FGameplayTag SpawnPointTag;

	void CombatReady(AActor* Target);

	void SetPokemonStartup(const FPokemonInfo SetupInfo);

	UFUNCTION(BlueprintCallable,Category = "Pokemon|Command")
	void SetCommandTarget(const FPokemonCommandTarget& NewCommandTarget);

	UFUNCTION(BlueprintCallable, Category = "Pokemon|Command")
	void ClearCommandTarget();

	UFUNCTION(BlueprintCallable, Category = "Pokemon|Command")
	const FPokemonCommandTarget& GetCommandTarget() const;

	FPokemonCommandTarget BuildCommandTargetFromHit(const FHitResult& Hit);

	void SetCommandTargetFromHit(const FHitResult& Hit);

	void UseTravelFacing();
	void UseTargetFacing();
protected:

#pragma region Damage Component
	float NatureModifier(ENatureType CurrentNature, const FGameplayTag& StatTagToBeModified);

	int32 CalculateEffortLevelBase(int32 BaseStat, int32 AsCurrentLevel, const FGameplayTag& StatTag);

	float TypeChartDamageMultiplier(EElementalType DamageElementType, const FPokemonTypeInfo& PokemonTypes);

	UPROPERTY()
	TMap<int32, int32> MultiplierMap =
	{
		{ 0, 0 },
		{ 1, 2 },
		{ 2, 3 },
		{ 3, 4 },
		{ 4, 7 },
		{ 5, 8 },
		{ 6, 9 },
		{ 7, 14 },
		{ 8, 15 },
		{ 9, 16 },
		{ 10, 25 }
	};

	UPROPERTY(EditDefaultsOnly)
	TMap<FGameplayTag, int32> EffortLevelBaseMap =
	{
		{FPokemonGameplayTags::Get().Attributes_Stats_Attack, 0},
		{FPokemonGameplayTags::Get().Attributes_Stats_Defense, 0},
		{FPokemonGameplayTags::Get().Attributes_Stats_MaxHP, 0},
		{FPokemonGameplayTags::Get().Attributes_Stats_SpecialAttack, 0},
		{FPokemonGameplayTags::Get().Attributes_Stats_SpecialDefense, 0},
		{FPokemonGameplayTags::Get().Attributes_Stats_Speed, 0}
	};

	UPROPERTY()
	TMap<EElementalType, FName> TypeResponse =
	{
		{EElementalType::EET_Bug,"Bug" },
		{EElementalType::EET_Dark,"Dark" },
		{EElementalType::EET_Dragon,"Dragon" },
		{EElementalType::EET_Electric,"Electric" },
		{EElementalType::EET_Fairy,"Fairy" },
		{EElementalType::EET_Fighting,"Fighting" },
		{EElementalType::EET_Fire,"Fire" },
		{EElementalType::EET_Flying,"Flying" },
		{EElementalType::EET_Ghost,"Ghost" },
		{EElementalType::EET_Grass,"Grass" },
		{EElementalType::EET_Ground,"Ground" },
		{EElementalType::EET_Ice,"Ice" },
		{EElementalType::EET_Normal,"Normal" },
		{EElementalType::EET_Poison,"Poison" },
		{EElementalType::EET_Psychic,"Psychic" },
		{EElementalType::EET_Rock,"Rock" },
		{EElementalType::EET_Water,"Water" },
		{EElementalType::EET_Steel,"Steel" }
	};

	bool bIsDead = false;

	UPROPERTY(EditAnywhere)
	TObjectPtr<UDataTable> TypeChartDataTable;

	float GetRunningSpeed();
	float GetWalkingSpeed();
	float GetEngagedSpeed(float MoveMultiplier = 1.f);
#pragma endregion

#pragma region Stats

	UFUNCTION()
	void GetReadyForCombat(const FHitResult& CombatHitResult);

	UPROPERTY(EditAnywhere, Category = "Stats")
	EGenderType Gender = EGenderType::EGT_None;

	UPROPERTY(EditAnywhere, Category = "Stats")
	ENatureType Nature = ENatureType::ENT_None;

	UPROPERTY(EditAnywhere, Category = "Stats", meta = (ClampMin = "1", ClampMax = "100"))
	int32 CurrentLevel = 1;

	UPROPERTY(VisibleAnywhere, Category = "Stats")
	int32 CurrentXP = 0; 
#pragma endregion

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UPokemonIncapacitationComponent> IncapacitationComponent;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UPokemonCommandComponent> CommandComponent;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UPokemonIntentSequenceComponent> IntentSequenceComponent;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UPokemonOwnershipComponent> OwnershipComponent;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UPokemonFieldPresenceComponent> FieldPresenceComponent;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UPokemonCombatSocketComponent> CombatSocketComponent;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UPokemonImpactResolverComponent> ImpactResolverComponent;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UPokemonCombatStateComponent> CombatStateComponent;
	
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UPokemonHitStopComponent> HitStopComponent;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components",meta=(AllowPrivateAccess="true"))
	TObjectPtr<UPokemonStaminaComponent> StaminaComponent;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Pokemon|Targeting")
	TObjectPtr<UTargetableComponent> TargetComponent;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UPokemonNavigationComponent> NavigationComponent;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UPokemonLandingOrientationComponent> LandingOrientationComponent;

	UPROPERTY(VisibleDefaultsOnly, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UMovesetComponent> MovesetComponent;

	FPokemonInfo SetupPokemonInfo();

	TArray<AActor*>IgnoreActors;

	UPROPERTY(EditAnywhere, Category = "Combat")
	float WalkingSpeed = 300.f;

	UPROPERTY(EditAnywhere, Category = "Combat")
	float RunningSpeed = 600.f;

	UFUNCTION(BlueprintCallable)
	void SelectRandomMove();

public:

	UFUNCTION(BlueprintPure, Category = "Pokemon|Stamina")
	UPokemonStaminaComponent* GetStaminaComponent() const { return StaminaComponent; }

	UFUNCTION(BlueprintPure, Category = "Pokemon|Targeting")
	UTargetableComponent* GetTargetComponent() const { return TargetComponent; }

	UFUNCTION(BlueprintPure, Category = "Pokemon|CombatSocket")
	UPokemonCombatSocketComponent* GetCombatSocketComponent() const { return CombatSocketComponent; }

	UFUNCTION(BlueprintPure, Category = "Pokemon|Command")
	UPokemonCommandComponent* GetCommandComponent() const { return CommandComponent; }

	UFUNCTION(BlueprintPure, Category = "Pokemon|Navigation")
	bool UsesGroundCrowdNavigation() const;

	const FGameplayTag& GetNavigationMovementMode() const { return NavigationMovementMode; }

	FPokemonInfo GetPokemonInfo();

	UFUNCTION(BlueprintCallable)
	void SetIsDodging(bool Dodging);

	FORCEINLINE UBehaviorTree* GetBehaviorTree() { return AIBehaviorTree; }

	UFUNCTION(BlueprintCallable, BlueprintPure)
	FORCEINLINE FPokemonUIInfo GetPokemonUIInfo(bool bNeedsSetup);

	UFUNCTION(BlueprintCallable)
	APokemonAIController* GetPokemonController();

	bool GetIsCommandActive() const;
	bool GetIsDodging() const;
	bool GetIsUsingMove() const;

	ENatureType GetNature() { return Nature; }

	UFUNCTION(BlueprintCallable)
	UAbilitySystemComponent* GetAbilitySystemComponent() const override;
	UFUNCTION(BlueprintCallable)
	UAttributeSet* GetAttributeSet() const { return AttributeSet; }

	UFUNCTION(BlueprintPure,Category = "Field Presence")
	UPokemonFieldPresenceComponent* GetFieldPresenceComponent() const { return FieldPresenceComponent; }

	UFUNCTION(BlueprintCallable,BlueprintPure)
	UPokemonAbilitySystemComponent* GetPokemonASC();

	UFUNCTION(BlueprintCallable, BlueprintPure)
	UPokemonBaseAttributeSet* GetPokemonAS();

	UFUNCTION(BlueprintPure, Category = "Combat|Hit Stop")
	UPokemonHitStopComponent* GetHitStopComponent() const	{		return HitStopComponent;	}

	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Pokemon|Navigation")
	UPokemonNavigationComponent* GetNavigationComponent() const { return NavigationComponent; }

	UFUNCTION(BlueprintPure, Category = "Pokemon|Intent")
	UPokemonIntentSequenceComponent* GetIntentSequenceComponent() const { return IntentSequenceComponent; }

	UFUNCTION(BlueprintPure, Category = "Pokemon|Moveset")
	UMovesetComponent* GetMovesetComponent() const { return MovesetComponent; }

	UFUNCTION(BlueprintPure,Category = "Combat|Impact")
	UPokemonImpactResolverComponent* GetImpactResolverComponent() const { return ImpactResolverComponent; }

	UFUNCTION(BlueprintPure, Category = "Combat|State")
	UPokemonCombatStateComponent* GetCombatStateComponent() const { return CombatStateComponent; }

	UFUNCTION(BlueprintPure, Category = "Pokemon|JumpExecution")
	UPokemonJumpExecutionComponent* GetJumpExecutionComponent() const { return JumpExecutionComponent; }

	UFUNCTION(BlueprintPure, Category = "Pokemon|LandingOrientation")
	UPokemonLandingOrientationComponent* GetLandingOrientationComponent() const { return LandingOrientationComponent; }

	UFUNCTION(BlueprintCallable,BlueprintPure)
	FVector GetDodgeDirection() const;

	void SetPokemonTrainer(AActor* NewTrainer);
	void CallCommand(int32 MoveIndex);
	// needed for change
};
