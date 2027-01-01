// Fill out your copyright notice in the Description page of Project Settings.
using namespace UP;
#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "GameplayTagContainer.h"
#include "Characters/CharacterTypes.h"
#include "Combat/PokemonHeldBeamSettings.h"
#include "PokemonMoveDataAsset.generated.h"

class UPokemonGameplayAbilities;
class UGameplayAbility; 

UCLASS()
class PROJECTMIMIKYU_API UPokemonMoveDataAsset : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FText MoveName;

	UPROPERTY(EditAnywhere)
	FText MoveDescription;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, meta = (Categories = "Abilities"))
	FGameplayTag AbilityTag = FGameplayTag();

	UPROPERTY(BlueprintReadOnly)
	FGameplayTag StatusTag = FGameplayTag();

	UPROPERTY(BlueprintReadOnly)
	FGameplayTag InputTag = FGameplayTag();

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly)
	FGameplayTag AbilityType = FGameplayTag();

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly)
	TObjectPtr <const UTexture2D> Icon = nullptr;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly)
	TSubclassOf<UPokemonGameplayAbilities> Ability;

#pragma region Resources

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Resources|Power Points", meta = (ClampMin = "1", UIMin = "1"))
	int32 BaseMaxPowerPoints = 3;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Resources|Power Points", meta = (ClampMin = "0.0", UIMin = "0.0"))
	float PowerPointRechargeDuration = 8.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Resources|Stamina", meta = (ClampMin = "0.0", UIMin = "0.0"))
	float BaseStaminaCost = 10.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Resources|Stamina", meta = (ClampMin = "0.0", UIMin = "0.0"))
	float SustainedStaminaCostPerSecond = 0.f;

	// This move supports held execution.
	UPROPERTY(EditDefaultsOnly,BlueprintReadOnly,Category="Command|Input")
	bool bSupportsHeldCommand = false;

	// The command route and the decision to repeat are separate opt-ins.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Command|Sustain")
	bool bRepeatWhileHeld = false;

	// Minimum seconds between emissions. A late frame never fires a backlog.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Command|Sustain",
		meta = (EditCondition = "bRepeatWhileHeld", ClampMin = "0.05"))
	float HeldPulseInterval = 0.25f;

	// Exclusive end time measured from commit, in server game seconds.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Command|Sustain",
		meta = (EditCondition = "bRepeatWhileHeld", ClampMin = "0.05", ClampMax = "60.0"))
	float HeldMaxDuration = 0.f;

	UPROPERTY(EditDefaultsOnly,BlueprintReadOnly,Category= "Command|Sustain",
		meta = (EditCondition = "bRepeatWhileHeld"))
	FPokemonHeldBeamSettings HeldBeam;

	// Describtive bool to determine if the move can be held down to sustain the move, or if it is a one time use move.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "ConsumedStamina")
	bool bCanBeHeld = false;

#pragma endregion

};
