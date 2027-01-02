// Fill out your copyright notice in the Description page of Project Settings.
#pragma once

#include "CoreMinimal.h"
#include "AbilitySystem/Abilities/PokemonGameplayAbilities.h"
#include "AbilitySystem/PokemonAbilityTypes.h"
#include "Characters/CharacterTypes.h"
#include "Combat/PokemonImpactTypes.h"
#include "Combat/PokemonExecutionTypes.h"
#include "Combat/PokemonHeldMoveClock.h"
#include "Combat/PokemonHeldAim.h"
#include "Combat/PokemonHeldBeamSettings.h"
#include "Combat/PokemonHeldExposure.h"
#include "GameplayTags/PokemonGameplayTags.h"
#include "Combat/PokemonMeleeContact.h"
#include "PokemonDamageGameplayAbilities.generated.h"

class UAT_TickTask;
class UPokemonMoveDataAsset;
class UPokemonStaminaComponent;
class APokemonHeldBeamVisual;

UCLASS()
class PROJECTMIMIKYU_API UPokemonDamageGameplayAbilities : public UPokemonGameplayAbilities
{
	GENERATED_BODY()
	
public:
	UFUNCTION(BlueprintCallable, BlueprintPure)
	FDamageEffectParams MakeDamageEffectParamsFromClassDefaults(AActor* TargetActor = nullptr) const;

	virtual void EndAbility(
		const FGameplayAbilitySpecHandle Handle,
		const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo,
		bool bReplicateEndAbility,
		bool bWasCancelled
	) override;

	UPROPERTY(EditAnywhere, meta = (Categories = "PokemonMoves.MoveType"))
	FGameplayTag MoveTypeTag;

	UPROPERTY(EditAnywhere, meta = (Categories = "PokemonMoves.MoveAction"))
	FGameplayTag MoveActionTag;

	UPROPERTY(VisibleAnywhere)
	mutable FGameplayTag CooldownTag;

	UPROPERTY(EditAnywhere, meta = (Categories = "Damage.Response"))
	FGameplayTag DamageResponseTag;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Damage")
	float Damage;

	UPROPERTY(EditDefaultsOnly, Category = "Damage")
	float CooldownTime = 3.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Damage")
	float IdealRange = 50.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Combat|Execution")
	EPokemonExecutionMotionPolicy ExecutionMotionPolicy = EPokemonExecutionMotionPolicy::StationaryOnly;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Combat|Execution|Airborne")
	FPokemonAirborneExecutionProfile AirborneExecutionProfile;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Combat|Execution|Airborne|Timing")
	bool bUseFallbackMoveTimingForExecutionLeadTime = false;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Combat|Recovery|Airborne")
	bool bCanRecoverMidair = false;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Combat|Recovery|Airborne")
	float PrototypeOrientationWindowDelay = 0.20f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Combat|Recovery|Airborne",meta = (ClampMin = "0.0"))
	float PrototypeAirborneRecoveryDuration = 0.65f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Combat|Recovery|Airborne", meta = (ClampMin = "0.0"))
	float PrototypeYawTurnSpeed = 540.f;

	UFUNCTION(BlueprintCallable,BlueprintAuthorityOnly,Category = "Combat|Recovery|Airborne")
	bool BeginAirborneWhiffRecovery();

	UFUNCTION(BlueprintCallable,BlueprintAuthorityOnly,Category = "Combat|Recovery|Airborne")
	bool ConfirmAirborneMissAtActiveWindowEnd();

	UFUNCTION(BlueprintImplementableEvent, BlueprintCallable, Category = "Combat|Recovery|Airborne")
	void OnAirborneWhiffConfirmed(bool bMayEnterAirborneRecovery, bool bGroundFound, float EstimatedTimeToLand);
	/**
	 * Resolves the time between AttackExecution activation and the
	 * move's primary execution event.
	 *
	 * Animation-less/provisional moves may source this from
	 * MoveTimingSequence.AnticipationDuration.
	 *
	 * Authored moves may instead use the explicit value stored in
	 * AirborneExecutionProfile.ExecutionLeadTime until animation-event
	 * timing becomes the authoritative source.
	 */
	UFUNCTION(BlueprintPure, Category = "Combat|Execution|Airborne|Timing")
	float GetPrimaryExecutionLeadTimeForPlanning() const;

	/**
     * Returns the authored airborne profile with execution-time values
     * resolved for the current move implementation.
     *
     * The returned value is suitable for copying into an attack-intent
     * execution snapshot. It does not mutate the ability CDO.
     */
	FPokemonAirborneExecutionProfile ResolveAirborneExecutionProfileForPlanning() const;

	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Combat|Presentation")
	void ApplyAuthoritativeMeleeContact(AActor* TargetActor, FGuid ExpectedCommandId);

	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Combat|Presentation")
	void FinalizeAuthoritativeMeleeContactEvaluation(FGuid ExpectedCommandId);

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Damage")
	float SpeedMultiplier = 1.f;

	/* Debuffs */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Damage")
	float DebuffChance = 20.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Damage")
	float DebuffDamage = 5.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Damage")
	float DebuffFrequency = 1.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Damage")
	float DebuffDuration = 5.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Damage")
	float DeathImpulseMagnitude = 1000.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Damage")
	float KnockbackForceMagnitude = 1000.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Combat|Impact|Application")
	float AppliedImpulseScale = 1.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Combat|Impact")
	float ImpactForce = 50.f;

	UFUNCTION(BlueprintCallable, Category = "Combat|Impact")
	FDamageEffectParams ResolveImpactAndModifyDamageParams(AActor* TargetActor, FDamageEffectParams DamageEffectParams,FPokemonImpactResolution& OutImpactResolution);

	UPROPERTY(EditDefaultsOnly,BlueprintReadOnly, Category = "Damage")
	float KnockbackChance = 0.f;

	UPROPERTY(EditAnywhere)
	EElementalType MoveElementalType = EElementalType::EET_None;

	UPROPERTY(EditDefaultsOnly)
	TArray<FPokemonInputInfo> UpgradeList;

	UFUNCTION(BlueprintCallable)
	TArray<EDirectionPoint> GetKeySequenceFromTag(const FGameplayTag& AbilityTag, bool bLogNotFound = false) const;

	UFUNCTION(BlueprintCallable)
	bool CommitPokemonMove();

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Combat|Melee")
	FPokemonMeleeContactSettings MeleeContact;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Combat|Melee|Approach")
	FPokemonMeleeApproachProfile MeleeApproachProfile;

	UPROPERTY(Transient)
	TObjectPtr<UAT_TickTask> AirborneRecoveryTickTask = nullptr;

	float RecoveryElapsedTime = 0.f;

	UFUNCTION()
	void TickAirborneWhiffRecovery(float DeltaTime);

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Combat|Melee|Approach", meta = (ClampMin = "0.0"))
	float ApproachTimeout = 3.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Combat|Melee|Approach")
	bool bFaceTargetDuringApproach = true;

protected:

	// One synchronous, authority-only emission. Return false to stop on failure.
	UFUNCTION(BlueprintNativeEvent, BlueprintAuthorityOnly, Category = "Combat|Held")
	bool EmitHeldPulse(FGuid CommandId, int32 PulseIndex, FVector TargetLocation);
	virtual bool EmitHeldPulse_Implementation(FGuid CommandId, int32 PulseIndex, FVector TargetLocation);

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly)
	TSubclassOf<UGameplayEffect> DamageEffectClass;

	virtual void ApplyCost(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo) const override;
	virtual void ApplyCooldown(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo)const override;
	virtual bool CanActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayTagContainer* SourceTags = nullptr, const FGameplayTagContainer* TargetTags = nullptr, OUT FGameplayTagContainer* OptionalRelevantTags = nullptr) const override;
	virtual bool CheckCost(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, OUT FGameplayTagContainer* OptionalRelevantTags = nullptr) const override;
	virtual bool HasPendingPresentationGameplayRecovery() const override;
private:

	void StopAirborneWhiffRecovery(bool bKeepLandingIntent = false);
	void FinishAirborneWhiffRecovery(FName Reason);
	void AbortAirborneWhiffRecovery(FName Reason);
	void FailAuthoritativeContactEvaluation(FGuid ExpectedCommandId, FName Reason);
private:

	FGameplayTag GetCooldownTag() const;

	FGuid CommittedHeldCommandId;

	bool CommitRepeatingMove(FGuid Id, UPokemonMoveDataAsset* Move);
	bool ResolveHeldAim(FVector& Location) const;
	bool PayHeldTime(double Now);
	void TickHeldMove(FGuid Id);
	void RetireHeldMove(FGuid Id);
	void StopHeldMove(FGuid Id, FName Reason, bool bFailed);

	FGuid HeldAttemptId;
	FGuid HeldRunId;
	FGuid HeldSpendToken;
	TWeakObjectPtr<UPokemonStaminaComponent> HeldStamina;
	FTimerHandle HeldMoveTimer;
	FPokemonHeldMoveClock HeldClock;
	bool bRetiringHeldMove = false;
	
	// The input lease closes before the release tail. Keep the point with this run.
	friend class UPokemonIntentSequenceComponent;
	FPokemonHeldAim HeldAim;

	bool SampleHeldBeam(FGuid Id, bool bReleaseTail);
	void ClearHeldBeam();
	void ApplyHeldExhaustion(FGuid Id);

	UPROPERTY(Transient)
	FPokemonHeldBeamSettings ActiveHeldBeam;

	TWeakObjectPtr<APokemonHeldBeamVisual> HeldBeamVisual;
	TWeakObjectPtr<APokemon_Parent> PreviousBeamTarget;
	FPokemonHeldExposure HeldExposure;
	bool bExhaustionApplied = false;

	FGuid LastReportedWhiffCommandId;
	FGuid RecoveryCommandId;

	TWeakObjectPtr<APokemon_Parent> RecoveryPokemon;

	float LockedRecoveryYaw = 0.f;

	bool bAirborneRecoveryActive = false;
	bool bLastWhiffRecoverable = false;
	bool bOrientationUnlocked = false;

	bool bSavedControllerYaw = false;
	bool bSavedOrientToMovement = false;
	bool bSavedControllerDesiredRotation = false;

};
