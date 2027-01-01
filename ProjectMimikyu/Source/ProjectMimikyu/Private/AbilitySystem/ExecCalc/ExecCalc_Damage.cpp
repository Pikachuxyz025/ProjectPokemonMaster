// Fill out your copyright notice in the Description page of Project Settings.


#include "AbilitySystem/ExecCalc/ExecCalc_Damage.h"
#include <Interfaces/PokemonCombatInterface.h>
#include "DataAssets/PokemonMoveDataAsset.h"
#include "AbilitySystem/PokemonAbilitySystemLibrary.h"
#include "AbilitySystem/PokemonBaseAttributeSet.h"
#include "AbilitySystem/PokemonHeldBeamDamage.h"
#include "AbilitySystemComponent.h"
#include "GameFramework/Actor.h"
#include "GameplayTags/PokemonGameplayTags.h"
struct PokemonDamageStatics
{
	DECLARE_ATTRIBUTE_CAPTUREDEF(Defense); // Creates an FProperty and a FGameplayEffectAttributeCatureDefinition for us
	DECLARE_ATTRIBUTE_CAPTUREDEF(SpecialDefense);
	DECLARE_ATTRIBUTE_CAPTUREDEF(Attack);
	DECLARE_ATTRIBUTE_CAPTUREDEF(SpecialAttack);

	PokemonDamageStatics()
	{
		DEFINE_ATTRIBUTE_CAPTUREDEF(UPokemonBaseAttributeSet, Defense, Target, false);
		DEFINE_ATTRIBUTE_CAPTUREDEF(UPokemonBaseAttributeSet, SpecialDefense, Target, false);
		DEFINE_ATTRIBUTE_CAPTUREDEF(UPokemonBaseAttributeSet, Attack, Source, false);
		DEFINE_ATTRIBUTE_CAPTUREDEF(UPokemonBaseAttributeSet, SpecialAttack, Source, false);
	}
};
static const PokemonDamageStatics& DamageStatics()
{
	static PokemonDamageStatics DStatics;
	return DStatics;
}

UExecCalc_Damage::UExecCalc_Damage()
{
	RelevantAttributesToCapture.Add(DamageStatics().AttackDef);
	RelevantAttributesToCapture.Add(DamageStatics().SpecialAttackDef);
	RelevantAttributesToCapture.Add(DamageStatics().SpecialDefenseDef);
	RelevantAttributesToCapture.Add(DamageStatics().DefenseDef);
}



void UExecCalc_Damage::Execute_Implementation(const FGameplayEffectCustomExecutionParameters& ExecutionParams, FGameplayEffectCustomExecutionOutput& OutExecutionOutput) const
{
#pragma region Boiler Plate: Source/Target
	FPokemonGameplayTags GameplayTags = FPokemonGameplayTags::Get();

	const UAbilitySystemComponent* SourceASC = ExecutionParams.GetSourceAbilitySystemComponent();
	const UAbilitySystemComponent* TargetASC = ExecutionParams.GetTargetAbilitySystemComponent();

	AActor* SourceAvatar = SourceASC ? SourceASC->GetAvatarActor() : nullptr;
	AActor* TargetAvatar = TargetASC ? TargetASC->GetAvatarActor() : nullptr;

	TScriptInterface<IPokemonCombatInterface> SourceCombatInterface = SourceAvatar;
	//TScriptInterface<IPokemonCombatInterface> TargetCombatInterface = TargetAvatar;

	const FGameplayEffectSpec& Spec = ExecutionParams.GetOwningSpec();
	FGameplayEffectContextHandle EffectContextHandle = Spec.GetContext();

	const FGameplayTagContainer* SourceTags = Spec.CapturedSourceTags.GetAggregatedTags();
	const FGameplayTagContainer* TargetTags = Spec.CapturedTargetTags.GetAggregatedTags();

	FAggregatorEvaluateParameters EvaluationParameters;
	EvaluationParameters.SourceTags = SourceTags;
	EvaluationParameters.TargetTags = TargetTags;
#pragma endregion

	const bool bBeam = Spec.Def && Spec.Def->IsA<UPokemonHeldBeamDamage>();
	if (bBeam && (!IsValid(SourceAvatar) || !SourceAvatar->HasAuthority()
		|| !SourceCombatInterface || !IsValid(TargetAvatar) || !EffectContextHandle.IsValid()))
	{
		return;
	}
	 

	
	float Type = UPokemonAbilitySystemLibrary::GetSavedTypeMatchup(EffectContextHandle);
	FGameplayTag MoveType = UPokemonAbilitySystemLibrary::GetDamageType(EffectContextHandle);

	if(bBeam&&!MoveType.MatchesTagExact(GameplayTags.PokemonMoves_MoveType_Special))
	{
		return;
	}

	float BaseDamage = Spec.GetSetByCallerMagnitude(MoveType, false);
	float SelectedDefenseStat = 0;
	float SelectedAttackStat = 0;


	if(MoveType.MatchesTagExact(GameplayTags.PokemonMoves_MoveType_Physical))
	{
		ExecutionParams.AttemptCalculateCapturedAttributeMagnitude(DamageStatics().DefenseDef, EvaluationParameters, SelectedDefenseStat);
		ExecutionParams.AttemptCalculateCapturedAttributeMagnitude(DamageStatics().AttackDef, EvaluationParameters, SelectedAttackStat);
	}
	else if (MoveType.MatchesTagExact(GameplayTags.PokemonMoves_MoveType_Special))
	{
		const bool bDefenseCaptured = ExecutionParams.AttemptCalculateCapturedAttributeMagnitude(DamageStatics().SpecialDefenseDef, EvaluationParameters, SelectedDefenseStat);
		const bool bAttackCaptured = ExecutionParams.AttemptCalculateCapturedAttributeMagnitude(DamageStatics().SpecialAttackDef, EvaluationParameters, SelectedAttackStat);

		if (bBeam && (!bDefenseCaptured || !bAttackCaptured
			|| !FMath::IsFinite(SelectedAttackStat) || !FMath::IsFinite(SelectedDefenseStat)))
		{
			return;
		}
	}
	
	SelectedAttackStat = FMath::Max<float>(SelectedAttackStat, 0.f);
	SelectedDefenseStat = FMath::Max<float>(SelectedDefenseStat, 0.f) + 50.f;

	if (bBeam)
	{
		// BaseDamage already includes paid contact time. Preserve fractions even
		// when the last interval is too short to deal one whole point.
		if (!FMath::IsFinite(BaseDamage) || BaseDamage <= 0.f || !FMath::IsFinite(Type) || Type <= 0.f)
		{
			return;
		}
		const float SliceDamage = (100.f + SelectedAttackStat + 15.f * SourceCombatInterface->GetPokemonLevel())
			* BaseDamage / (5.f * SelectedDefenseStat) * Type;
		if (FMath::IsFinite(SliceDamage) && SliceDamage > 0.f)
		{
			OutExecutionOutput.AddOutputModifier(FGameplayModifierEvaluatedData(
				UPokemonBaseAttributeSet::GetIncomingDamageAttribute(), EGameplayModOp::Additive, SliceDamage));
		}
		return;
	}

	float Random = FMath::RandRange(85.f, 100.f) / 100.f;
	int32 DamageSent = ((100.f + SelectedAttackStat + (15.f * SourceCombatInterface->GetPokemonLevel())) * BaseDamage);
	int32 FinalDamage = (((float)DamageSent / (float)SelectedDefenseStat) / 5.f) * Random * Type;

	const FGameplayModifierEvaluatedData EvaluatedData(UPokemonBaseAttributeSet::GetIncomingDamageAttribute(), EGameplayModOp::Additive, FinalDamage);
	OutExecutionOutput.AddOutputModifier(EvaluatedData);
}
