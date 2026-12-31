#include "Tests/PokemonAttackAutomationFixture.h"

#include "Abilities/Tasks/AbilityTask_WaitDelay.h"
#include "ActorComponents/PokemonCommandComponent.h"
#include "ActorComponents/PokemonIntentSequenceComponent.h"
#include "AbilitySystem/PokemonBaseAttributeSet.h"
#include "AbilitySystemComponent.h"
#include "Characters/Pokemon_Parent.h"
#include "Engine/World.h"

void UPokemonAttackAutomationProbe::LegacyEnded() { ++LegacyEnds; }

void UPokemonAttackAutomationProbe::ImpactResolved(FPokemonMoveContactContext Context, FPokemonImpactResolution Resolution)
{
	if (bEndOnImpact && IsValid(Ability)) Ability->Finish();
}

UPokemonAttackAutomationAbility::UPokemonAttackAutomationAbility()
{
	InstancingPolicy = EGameplayAbilityInstancingPolicy::InstancedPerExecution;
	NetExecutionPolicy = EGameplayAbilityNetExecutionPolicy::ServerOnly;
	// CDOs can be constructed before the project's AssetManager registers tags;
	// the fixture refreshes their tags, while runtime instances resolve them here.
	MoveActionTag = FGameplayTag::RequestGameplayTag(TEXT("PokemonMoves.MoveAction.Melee"), false);
	DamageEffectClass = UGameplayEffect::StaticClass();
}

void UPokemonAttackAutomationAbility::ActivateAbility(FGameplayAbilitySpecHandle Handle,
	const FGameplayAbilityActorInfo* ActorInfo, FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	Super::ActivateAbility(Handle, ActorInfo, ActivationInfo, TriggerEventData);

	// A release during activation dispatch may have already ended this instance.
	if(!IsActive())
	{
		return;
	}

	UPokemonAttackAutomationProbe* Probe = ActorInfo->AvatarActor->FindComponentByClass<UPokemonAttackAutomationProbe>();

	if (!Probe) 
	{ 
		Finish(); 
		return;
	}

	++Probe->Activations;
	Probe->Ability = this;
	const auto* Intent = ActorInfo->AvatarActor->FindComponentByClass<UPokemonIntentSequenceComponent>();

	Probe->bOwnedBeforeActivation = Intent && Intent->IsRunningAttackExecutionForCommand(GetSequencedCommandId());
	Probe->Task = UAbilityTask_WaitDelay::WaitDelay(this, 100.f);
	Probe->Task->ReadyForActivation();
	// Simulate the inspected GA_Base OnEndAbility -> AttackEnded callback from
	// inside Super::EndAbility, before GAS has destroyed its tasks.
	OnGameplayAbilityEnded.AddWeakLambda(Probe, [Probe](UGameplayAbility*)
	{
		Probe->GetOwner()->FindComponentByClass<UPokemonCommandComponent>()->AttackEnded();
	});

	if (Probe->Mode == EPokemonAttackTestMode::RejectCommit)
	{
		ActorInfo->AbilitySystemComponent->SetNumericAttributeBase(UPokemonBaseAttributeSet::GetStaminaAttribute(), 0.f);
		Probe->bCommitSucceeded = CommitPokemonMove();
		Finish();
	}
	else if (Probe->Mode == EPokemonAttackTestMode::CommitAndHold) Probe->bCommitSucceeded = CommitPokemonMove();

	else if (Probe->Mode == EPokemonAttackTestMode::SynchronousMiss) Finish();
}

void UPokemonAttackAutomationAbility::Finish(bool bCancelled)
{
	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, bCancelled);
}

FPokemonImpactResolution UPokemonAttackAutomationAbility::Contact(AActor* Target)
{
	FPokemonImpactResolution Result;
	FDamageEffectParams Params;
	Params.SourceAbilitySystemComponent = GetAbilitySystemComponentFromActorInfo();
	Params.TargetAbilitySystemComponent = Cast<APokemon_Parent>(Target)->GetAbilitySystemComponent();
	Params.BaseDamage = 20.f;
	ResolveImpactAndModifyDamageParams(Target, Params, Result);
	return Result;
}

void UPokemonAttackAutomationAbility::WithAbilityScopeLock(TFunctionRef<void()> Callback)
{
	IncrementListLock();
	Callback();
	DecrementListLock();
}

UPokemonRangedAutomationAbility::UPokemonRangedAutomationAbility()
{
	MoveActionTag = FGameplayTag::RequestGameplayTag(TEXT("PokemonMoves.MoveAction.Projectile"), false);
}

bool UPokemonRangedAutomationAbility::EmitHeldPulse_Implementation(FGuid CommandId, int32 PulseIndex, FVector TargetLocation)
{
	auto* Pokemon = GetAvatarPokemon();
	auto* Probe = Pokemon ? Pokemon->FindComponentByClass<UPokemonAttackAutomationProbe>() : nullptr;
	if (!Probe||!Pokemon->GetWorld()) 
	{
		return false;
	}

	// Record attempts outside the ability so the assertions also work after GAS retires it.
	Probe->Pulses.Add(FPokemonPulseObersvation{ CommandId, PulseIndex, TargetLocation, Pokemon->GetWorld()->GetTimeSeconds() });
	return PulseIndex != Probe->RejectPulse;
}