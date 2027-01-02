#pragma once

#include "CoreMinimal.h"
#include "PokemonHeldBeamSettings.generated.h"

class UNiagaraSystem;

USTRUCT(BlueprintType)
struct PROJECTMIMIKYU_API FPokemonHeldBeamSettings
{
	GENERATED_BODY()

	// Replace the Blueprint pulse hook with a native continuous Special Attack.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Beam")
	bool bEnabled = false;

	// While Focus Aim is held and unlocked, allow steering this beam in place.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Beam", meta = (EditCondition = "bEnabled"))
	bool bAllowTrainerAim = false;

	// Base move power per second of paid contact, before stats and type.
	UPROPERTY(EditDefaultsOnly,BlueprintReadOnly,Category="Beam",
		meta=(EditCondition="bEnabled",ClampMin="0.01",ClampMax="10000.0"))
	float PowerPerSecond = 20.f;

	// World units from the projectile socket or actor center.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Beam",
		meta = (EditCondition = "bEnabled", ClampMin = "1.0", ClampMax = "10000.0"))
	float Range = 1200.f;

	// Seconds of Recovering when the sustained stsamina pool empties.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Beam",
		meta = (EditCondition = "bEnabled", ClampMin = "0.0", ClampMax = "60.0"))
	float ExhaustionRecovery = 0.6f;
	
	// Optional looping effect with the world Position inputs User.BeamStart and User.BeamEnd.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Beam",meta = (EditCondition = "bEnabled"))
	TObjectPtr<UNiagaraSystem> System = nullptr;


	bool IsConfigured() const
	{
		return FMath::IsFinite(PowerPerSecond) && PowerPerSecond >= 0.01f && PowerPerSecond <= 10000.f
			&& FMath::IsFinite(Range) && Range >= 1.f && Range <= 100000.f
			&& FMath::IsFinite(ExhaustionRecovery) && ExhaustionRecovery >= 0.f && ExhaustionRecovery <= 60.f;
	}
};