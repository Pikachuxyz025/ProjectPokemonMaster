// Fill out your copyright notice in the Description page of Project Settings.
using namespace UP;
#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "GameplayTags/PokemonGameplayTags.h"
#include "MovesetComponent.generated.h"

class UPokemonMoveDataAsset;
class UPokemonDataAsset;
struct FPokemonMovesetList;
class UPokemonGameplayAbilities;

USTRUCT(BlueprintType)
struct FPokemonMoveRuntimeState
{
	GENERATED_BODY()

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly)
	TObjectPtr<UPokemonMoveDataAsset> MoveData = nullptr;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly)
	FGameplayTag InputTag = FGameplayTag();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly)
	int32 CurrentPowerPoints = 0;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly)
	int32 MaxPowerPoints = 0;


	
	 // Server world time at which a depleted move finishes recharging. Zero means no active recharge.
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly)
	float RechargeEndServerTime = 0.f;

	bool HasPowerPoints() const
	{
		return CurrentPowerPoints > 0;
	}

	bool IsDepleted() const
	{
		return CurrentPowerPoints <= 0;
	}
};

UCLASS( ClassGroup=(Custom), meta=(BlueprintSpawnableComponent) )
class PROJECTMIMIKYU_API UMovesetComponent : public UActorComponent
{
	GENERATED_BODY()

public:	
	UMovesetComponent();

public:	

	UPROPERTY(VisibleAnywhere)
	TArray< UPokemonMoveDataAsset*> CurrentPokemonMoves;

	UPROPERTY(Replicated, VisibleAnywhere, BlueprintReadOnly, Category = "Pokemon|Moves")
	TArray<FPokemonMoveRuntimeState> MoveRuntimeStates;

	void SetupMoveset(TArray< UPokemonMoveDataAsset*> NewMoveset);

	void SpawnWithDataMoveSet(int32 CurrentPokemonLevel, UPokemonDataAsset* PokemonMoveList);

	UFUNCTION(BlueprintCallable, Category = "Pokemon|Resources")
	bool CanUseMove(const UPokemonMoveDataAsset* MoveData) const;

	UFUNCTION(BlueprintCallable, Category = "Pokemon|Resources")
	bool ConsumePowerPoint(const UPokemonMoveDataAsset* MoveData);

	const FPokemonMoveRuntimeState* FindRuntimeState(const UPokemonMoveDataAsset* MoveData) const;
	FPokemonMoveRuntimeState* FindRuntimeState(const UPokemonMoveDataAsset* MoveData);

protected:
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

private:
	void InitializeMoveRuntimeStates();

	bool bRebuildingMoveset = false;

	void ReplaceMoveset(TArray< UPokemonMoveDataAsset*> NewMoveset,bool bAssignSlotTags);

	void StartPowerPointRecharge(FPokemonMoveRuntimeState& RuntimeState);

	void CompletePowerPointRecharge(FGameplayTag InputTag);

	float GetServerWorldTimeSeconds() const;
};	
