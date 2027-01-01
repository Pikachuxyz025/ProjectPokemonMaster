


#include "AbilitySystem/PokemonHeldBeamDamage.h"
#include "AbilitySystem/ExecCalc/ExecCalc_Damage.h"

UPokemonHeldBeamDamage::UPokemonHeldBeamDamage(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	DurationPolicy = EGameplayEffectDurationType::Instant;
	Executions.AddDefaulted_GetRef().CalculationClass = UExecCalc_Damage::StaticClass();
}
