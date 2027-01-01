

#pragma once

#include "CoreMinimal.h"
#include "Engine/NetSerialization.h"
#include "GameFramework/Actor.h"
#include "PokemonHeldBeamVisual.generated.h"

class UNiagaraComponent;
class UNiagaraSystem;

USTRUCT()
struct FPokemonHeldBeamFrame
{
	GENERATED_BODY()

	UPROPERTY()
	FVector_NetQuantize10 Start = FVector_NetQuantize10(FVector::ZeroVector);

	UPROPERTY()
	FVector_NetQuantize10 End = FVector_NetQuantize10(FVector::ZeroVector);

	UPROPERTY()
	TObjectPtr<UNiagaraSystem> System = nullptr;
};

// One cosmetic actor per hold. The authoritative ability owns its lifetime.
UCLASS(Transient,NotBlueprintable)
class PROJECTMIMIKYU_API APokemonHeldBeamVisual : public AActor
{
	GENERATED_BODY()
	
public:	
	APokemonHeldBeamVisual();

	void SetBeamFrame(const FVector& Start, const FVector& End, UNiagaraSystem* System);
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
virtual void Tick(float DeltaTime) override;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	UPROPERTY(ReplicatedUsing = OnRep_BeamFrame)
	FPokemonHeldBeamFrame BeamFrame;

	UPROPERTY()
	TObjectPtr<UNiagaraComponent> Beam;

	UFUNCTION()
	void OnRep_BeamFrame();

	void RefreshVisual();
};
