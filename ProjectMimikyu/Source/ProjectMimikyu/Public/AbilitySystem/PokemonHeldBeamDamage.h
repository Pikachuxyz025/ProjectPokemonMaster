

#pragma once

#include "CoreMinimal.h"
#include "GameplayEffect.h"
#include "PokemonHeldBeamDamage.generated.h"

UCLASS()
class PROJECTMIMIKYU_API UPokemonHeldBeamDamage : public UGameplayEffect
{
	GENERATED_BODY()

public:
	UPokemonHeldBeamDamage(const FObjectInitializer& ObjectInitializer);
};
