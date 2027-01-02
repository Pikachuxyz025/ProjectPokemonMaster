#include "ActorComponents/PokemonIntentSequenceComponent.h"
#include "ActorComponents/PokemonNavigationComponent.h"
#include "ActorComponents/PokemonCommandComponent.h"
#include "ActorComponents/PokemonFieldPresenceComponent.h"
#include "Characters/Pokemon_Parent.h"
#include "Characters/TrainerCharacter.h"
#include "HAL/IConsoleManager.h"
#include "AbilitySystem/Abilities/PokemonDamageGameplayAbilities.h"
#include "DataAssets/PokemonMoveDataAsset.h"
#include "Intent/PokemonNavigateToLocationAction.h"
#include "Intent/PokemonAttackExecutionAction.h"
#include "Intent/PokemonCombatApproachAction.h"

namespace
{
	TAutoConsoleVariable<int32> CVarPokemonIntentDebug(TEXT("pokemon.Intent.Debug"), 0,
		TEXT("Log Pokemon intent/action lifecycle events."), ECVF_Cheat);

	FPokemonAttackExecutionPlan ResolveAttackExecutionPlan(const UPokemonMoveDataAsset* Move, const FPokemonCommandTarget& Target, FName& OutReason)
	{
		FPokemonAttackExecutionPlan Plan;
		OutReason = NAME_None;

		if (!IsValid(Move) || !Move->Ability)
		{
			OutReason = TEXT("MoveUnavailable");
			return Plan;
		}

		const UPokemonDamageGameplayAbilities* MoveCDO = Cast<UPokemonDamageGameplayAbilities>(Move->Ability->GetDefaultObject());

		if (!MoveCDO)
		{
			OutReason = TEXT("DamageAbilityUnavailable");
			return Plan;
		}

		Plan.MotionPolicy = MoveCDO->ExecutionMotionPolicy;
		Plan.AirborneExecutionProfile = MoveCDO->ResolveAirborneExecutionProfileForPlanning();

		switch (Plan.MotionPolicy)
		{
		case EPokemonExecutionMotionPolicy::StationaryOnly:

			Plan.ResolvedMotion = EPokemonResolvedExecutionMotion::Stationary;
			OutReason = TEXT("PolicyRequiresStationary");

			break;

		case EPokemonExecutionMotionPolicy::MomentumRequired:

			Plan.ResolvedMotion = EPokemonResolvedExecutionMotion::Momentum;
			OutReason = TEXT("PolicyRequiresMomentum");
			break;

		case EPokemonExecutionMotionPolicy::MomentumAllowed:
			switch (Target.TargetType)
			{
			case EPokemonCommandTargetType::Interactable:
			case EPokemonCommandTargetType::Environment:
				
				Plan.ResolvedMotion = EPokemonResolvedExecutionMotion::Stationary;
				OutReason = TEXT("StaticTargetPrefersStationary");

				break;
			default:
				
				Plan.ResolvedMotion = EPokemonResolvedExecutionMotion::Unresolved;
				OutReason = TEXT("ContextRequired");

				break;
			}
			break;
		}
		return Plan;
	}
}

UPokemonIntentSequenceComponent::UPokemonIntentSequenceComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

bool UPokemonIntentSequenceComponent::IsHeldMoveCommand(FGuid CommandId) const
{
	return HasHeldMove()
		&& HeldMoveIntentId == CurrentSequence.IntentId
		&& IsRunningAttackExecutionForCommand(CommandId)
		&& Command.IsValid()
		&& Command->IsSequencedCommand(CommandId)
		&& CanInstallHeldMove(
			HeldMoveIntentId,
			Command->GetActiveMove());
}

bool UPokemonIntentSequenceComponent::IsRunningAttackExecutionForCommand(FGuid CommandId) const
{
	if (!CommandId.IsValid() || CurrentSequence.State != EPokemonIntentSequenceState::Running 
		|| CurrentSequence.Type != EPokemonIntentType::Attack || CurrentSequence.AttackCommandId != CommandId
		|| !CurrentSequence.Actions.IsValidIndex(CurrentSequence.ActiveActionIndex))
	{
		return false;
	}

	const FPokemonIntentActionRecord& Action = CurrentSequence.Actions[CurrentSequence.ActiveActionIndex];
	
	return Action.Spec.Type == EPokemonIntentActionType::AttackExecution
		&& Action.State == EPokemonIntentActionState::Running
		&& Action.ExecutorRequestId == CommandId;
}

void UPokemonIntentSequenceComponent::BeginPlay()
{
	Super::BeginPlay();
	Navigation = GetOwner()->FindComponentByClass<UPokemonNavigationComponent>();
	Command = GetOwner()->FindComponentByClass<UPokemonCommandComponent>();
}

void UPokemonIntentSequenceComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	bEndingPlay = true;
	RevokeHeldMove(TEXT("OwnerEndPlay"));
	RevokeHeldDefense(TEXT("OwnerEndPlay"));
	CancelIntent(CurrentSequence.IntentId, TEXT("OwnerEndPlay"));
	UnbindExecutor();
	Super::EndPlay(EndPlayReason);
}

FGuid UPokemonIntentSequenceComponent::SubmitMoveToIntent(const FVector& Destination, bool bAllowSpecialTraversal)
{
	FPokemonIntentActionSpec Spec;
	Spec.Destination = Destination;
	Spec.bAllowSpecialTraversal = bAllowSpecialTraversal;
	return SubmitSequence({ Spec });
}

bool UPokemonIntentSequenceComponent::HasEligibleHeldMoveOwner() const
{
	const APokemon_Parent* Pokemon = Cast<APokemon_Parent>(GetOwner());

	const ATrainerCharacter* Trainer = HeldMoveTrainer.Get();

	if (bEndingPlay
		|| bInterruptingMoves
		|| !IsValid(Pokemon)
		|| !IsValid(Trainer)
		|| !Pokemon->HasAuthority()
		|| Pokemon->IsActorBeingDestroyed()
		|| Trainer->IsActorBeingDestroyed()
		|| Trainer->GetCurrentPokemon() != Pokemon
		|| !Pokemon->IsOwnedByTrainer(Trainer)
		|| Pokemon->IsIncapacitated()
		|| Pokemon->GetIsDodging())
	{
		return false;
	}

	const auto* Presence = Pokemon->GetFieldPresenceComponent();

	return !Presence || !Presence->IsPreparedForFieldRemoval();
}

bool UPokemonIntentSequenceComponent::CanInstallHeldMove(FGuid IntentId,const UPokemonMoveDataAsset* Move) const
{
	if (!IntentId.IsValid()
		|| HeldMoveIntentId != IntentId
		|| !HasEligibleHeldMoveOwner()
		|| HeldDefense.IsHeld()
		|| HeldDefenseSustainedToken.IsValid()
		|| !Command.IsValid()
		|| !UPokemonCommandComponent::IsSupportedHeldMove(Move))
	{
		return false;
	}

	FName Reason;

	return Command->ResolveMoveAtIndex(HeldMoveIndex, Reason) == Move;
}

void UPokemonIntentSequenceComponent::OpenHeldAim(UPokemonDamageGameplayAbilities* Ability, FGuid CommandId)
{
	if (!IsValid(Ability) || HeldAimCommandId.IsValid() || !IsHeldMoveCommand(CommandId)
		|| !Command->OwnsActiveSequencedAbility(Ability, CommandId)
		|| Ability->HeldRunId != CommandId || Ability->CommittedHeldCommandId != CommandId
		|| !Ability->ActiveHeldBeam.bEnabled || !Ability->ActiveHeldBeam.bAllowTrainerAim)
	{
		return;
	}
	HeldAimCommandId = CommandId;
	HeldAimAbility = Ability;
	HeldMoveTrainer->ClientHeldAimWindow(HeldMoveIndex, HeldMoveActivation, CommandId, true);
}

FPokemonHeldAim* UPokemonIntentSequenceComponent::FindHeldAim(const ATrainerCharacter* Trainer,
	int32 MoveIndex, int64 Activation, FGuid CommandId) const
{
	auto* Ability = HeldAimAbility.Get();
	if (!Ability || HeldMoveTrainer.Get() != Trainer || HeldMoveIndex != MoveIndex
		|| HeldMoveActivation != Activation || HeldAimCommandId != CommandId
		|| Ability->HeldRunId != CommandId || Ability->bRetiringHeldMove
		|| !IsHeldMoveCommand(CommandId) || !Command->OwnsActiveSequencedAbility(Ability, CommandId))
	{
		return nullptr;
	}
	return &Ability->HeldAim;
}

void UPokemonIntentSequenceComponent::ForgetHeldMove(FGuid IntentId)
{
	if (!IntentId.IsValid() || HeldMoveIntentId != IntentId)
	{
		return;
	}

	if (HeldAimCommandId.IsValid())
	{
		const FGuid ClosingId = HeldAimCommandId;
		HeldAimCommandId.Invalidate();
		HeldAimAbility.Reset();
		if (ATrainerCharacter* Trainer = HeldMoveTrainer.Get())
		{
			Trainer->ClientHeldAimWindow(HeldMoveIndex, HeldMoveActivation, ClosingId, false);
		}
	}

	HeldMoveIntentId.Invalidate();
	HeldMoveTrainer.Reset();
	HeldMoveIndex = INDEX_NONE;
	HeldMoveActivation = 0;
}

FGuid UPokemonIntentSequenceComponent::SubmitAttackSequence(int32 MoveIndex, const FPokemonCommandTarget& CommandTarget, FGuid HeldIntentId)
{
	if (!Command.IsValid())
	{
		return FGuid();
	}

	FName Reason;

	UPokemonMoveDataAsset* Move = Command->ResolveMoveAtIndex(MoveIndex, Reason);

	const UPokemonDamageGameplayAbilities* MoveCDO = Move && Move->Ability ?
		Cast<UPokemonDamageGameplayAbilities>(Move->Ability->GetDefaultObject()) :
		nullptr;

	const bool bHeldMove = HeldIntentId.IsValid();

	if (!MoveCDO || (bHeldMove && !CanInstallHeldMove(HeldIntentId, Move)))
	{
		return FGuid();
	}

	FName ExecutionPlanReason;
	const FPokemonAttackExecutionPlan ExecutionPlan = ResolveAttackExecutionPlan(
		Move,
		CommandTarget,
		ExecutionPlanReason);

	FPokemonIntentActionSpec ApproachSpec;

	ApproachSpec.Type = EPokemonIntentActionType::CombatApproach;

	ApproachSpec.AttackMove = Move;
	ApproachSpec.ExecutionPlan = ExecutionPlan;
	ApproachSpec.CommandTarget = CommandTarget;

	FPokemonIntentActionSpec ExecutionSpec;

	ExecutionSpec.Type = EPokemonIntentActionType::AttackExecution;

	ExecutionSpec.AttackMove = Move;
	ExecutionSpec.ExecutionPlan = ExecutionPlan;
	ExecutionSpec.CommandTarget = CommandTarget;

	UE_LOG(LogTemp, Display, TEXT(
		"[AttackExecutionPlan] "
		"Move=%s | "
		"TargetType=%s | "
		"MotionPolicy=%s | "
		"ResolvedMotion=%s | "
		"AirborneTiming=%s | "
		"ExecutionLeadTime=%.3f | "
		"LeadTimeSource=%s | "
		"Reason=%s"
	),
		*GetNameSafe(Move),
		*StaticEnum<EPokemonCommandTargetType>()->GetNameStringByValue(static_cast<int64>(CommandTarget.TargetType)),
		*StaticEnum<EPokemonExecutionMotionPolicy>()->GetNameStringByValue(static_cast<int64>(ExecutionPlan.MotionPolicy)),
		*StaticEnum<EPokemonResolvedExecutionMotion>()->GetNameStringByValue(static_cast<int64>(ExecutionPlan.ResolvedMotion)),
		*StaticEnum<EPokemonAirborneExecutionTiming>()->GetNameStringByValue(static_cast<int64>(ExecutionPlan.AirborneExecutionProfile.Timing)),
		ExecutionPlan.AirborneExecutionProfile.ExecutionLeadTime,
		MoveCDO->bUseFallbackMoveTimingForExecutionLeadTime ? TEXT("MoveTiming.Anticipation") : TEXT("AirborneProfile"),
		*ExecutionPlanReason.ToString()
	);

	if (bHeldMove && !UPokemonCommandComponent::IsSupportedSequencedMove(Move))
	{
		// The held projectile owns an execution action only. Its ability owns any authored motion.
		return SubmitSequence({ ExecutionSpec }, EPokemonIntentType::Attack, HeldIntentId);
	}

	return SubmitSequence({ ApproachSpec,ExecutionSpec }, EPokemonIntentType::Attack, HeldIntentId);
}

FGuid UPokemonIntentSequenceComponent::SubmitAttackIntent(int32 MoveIndex, const FPokemonCommandTarget& CommandTarget)
{
	return SubmitAttackSequence(MoveIndex, CommandTarget, FGuid());
}

FGuid UPokemonIntentSequenceComponent::SubmitSequence(const TArray<FPokemonIntentActionSpec>& Specs, EPokemonIntentType Type,FGuid HeldIntentId)
{
	const bool bHeldMove = HeldIntentId.IsValid();
	const APokemon_Parent* Pokemon = Cast<APokemon_Parent>(GetOwner());

	if (bEndingPlay || !Pokemon || !Pokemon->HasAuthority() || !Pokemon->CanAct() || Specs.IsEmpty()
		|| (Command.IsValid() && Command->IsSequencedExecutionEnding()))
	{
		return FGuid();
	}

	for (const FPokemonIntentActionSpec& Spec : Specs)
	{
		if (Spec.Type == EPokemonIntentActionType::NavigateToLocation)
		{
			if (Spec.Destination.ContainsNaN())
			{
				return FGuid();
			}
		}

		FGuid ReplaceableCommandId;

		if (CurrentSequence.State == EPokemonIntentSequenceState::Running && CurrentSequence.Type == EPokemonIntentType::Attack)
		{
			ReplaceableCommandId = CurrentSequence.AttackCommandId;
		}

		if (Spec.Type == EPokemonIntentActionType::AttackExecution || Spec.Type == EPokemonIntentActionType::CombatApproach)
		{
			const FName Rejection = Command.IsValid() ?
				Command->ValidateSequencedCommand(Spec.AttackMove, Spec.CommandTarget, ReplaceableCommandId, bHeldMove) :
				FName(TEXT("CommandComponentUnavailable"));
			
			if (!Rejection.IsNone())
			{
				UE_LOG(LogTemp, Display, TEXT("[PokemonIntent] Attack rejected Reason=%s"), *Rejection.ToString());
				return FGuid();
			}
		}
	}

	if (CurrentSequence.State == EPokemonIntentSequenceState::Running)
	{
		const uint64 ExpectedMutation = IntentMutationSerial + 1;
		CancelIntent(CurrentSequence.IntentId, TEXT("ParentReplaced"));
		if (IntentMutationSerial != ExpectedMutation || bEndingPlay
			|| (Command.IsValid() && Command->IsSequencedExecutionEnding()))
		{
			return FGuid(); // A synchronous terminal listener submitted a newer intent.
		}
	}

	// CancelIntent and its observers may have released this press, changed ownership,
	// changed the slot, or submitted a replacement intent.
	if (bHeldMove && (!CanInstallHeldMove(HeldIntentId, Specs[0].AttackMove) || !Pokemon->CanAct()))
	{
		return FGuid();
	}

	++IntentMutationSerial;
	CurrentSequence = FPokemonIntentSequence();
	CurrentSequence.IntentId = bHeldMove ? HeldIntentId : FGuid::NewGuid();
	CurrentSequence.Type = Type;
	CurrentSequence.State = EPokemonIntentSequenceState::Running;
	CurrentSequence.ActiveActionIndex = 0;

	for (const FPokemonIntentActionSpec& Spec : Specs)
	{
		FPokemonIntentActionRecord& Action = CurrentSequence.Actions.AddDefaulted_GetRef();
		Action.ActionId = FGuid::NewGuid();
		Action.Spec = Spec;
	}

	const FGuid SubmittedIntentId = CurrentSequence.IntentId;

	if (Type == EPokemonIntentType::Attack)
	{
		const FPokemonIntentActionSpec* ExecutionSpec = Specs.FindByPredicate(
			[](const FPokemonIntentActionSpec& Spec)
			{
				return Spec.Type == EPokemonIntentActionType::AttackExecution;
			}
		);

		if (!ExecutionSpec)
		{
			ApplyActionResult(EPokemonIntentActionState::Failed, TEXT("AttackExecutionActionMissing"),
				TEXT("ActivationFailed"));

			return bHeldMove ? FGuid() : SubmittedIntentId;
		}
		 
		const FPokemonTrainerCommandSubmission Submission = FPokemonAttackExecutionAction::Reserve(Command.Get(),
			*ExecutionSpec, SubmittedIntentId, bHeldMove);

		// A release or replacement may have run before this call return.
		if (CurrentSequence.IntentId != SubmittedIntentId
			|| CurrentSequence.State != EPokemonIntentSequenceState::Running
			|| (bHeldMove && !CanInstallHeldMove(HeldIntentId, ExecutionSpec->AttackMove)))
		{
			if (Submission.IsAccepted())
			{
				FPokemonAttackExecutionAction::Cancel(Command.Get(), Submission.CommandId, TEXT("ReservationRetired"));
			}
			CancelIntent(SubmittedIntentId, TEXT("ReservationRetired"));
			return FGuid();
		}

		if (!Submission.IsAccepted())
		{
			ApplyActionResult(EPokemonIntentActionState::Failed, Submission.Reason, TEXT("ActivationFailed"));
			return bHeldMove ? FGuid() : SubmittedIntentId;
		}

		CurrentSequence.AttackCommandId = Submission.CommandId;

		if (bHeldMove)
		{
			UE_LOG(LogTemp, Verbose, TEXT("[MoveInput] Reserved Pokemon=%s Slot=%d Activation=%lld Intent=%s Command=%s"),
				*GetNameSafe(GetOwner()), HeldMoveIndex, HeldMoveActivation,
				*SubmittedIntentId.ToString(), *Submission.CommandId.ToString());
		}
	}

	LogEvent(TEXT("Parent"));
	StartActiveAction();

	return SubmittedIntentId;
}

bool UPokemonIntentSequenceComponent::CancelIntent(FGuid OwnedIntentId, FName Reason)
{
	if (!GetOwner()->HasAuthority() || !OwnedIntentId.IsValid() || OwnedIntentId != CurrentSequence.IntentId
		|| CurrentSequence.State != EPokemonIntentSequenceState::Running)
	{
		return false;
	}

	++IntentMutationSerial;

    // Snapshot and retire before teardown can call observers that install another intent.
	UnbindExecutor();
	Reason = Reason.IsNone() ? FName(TEXT("IntentCancelled")) : Reason;
	FPokemonIntentActionRecord& Action = CurrentSequence.Actions[CurrentSequence.ActiveActionIndex];

	Action.State = EPokemonIntentActionState::Interrupted;
	Action.Outcome = Action.Spec.Type == EPokemonIntentActionType::AttackExecution ? FName(TEXT("Interrupted")) : NAME_None;
	Action.Reason = Reason;

	CurrentSequence.State = EPokemonIntentSequenceState::Interrupted;
	CurrentSequence.Reason = Reason;
	CurrentSequence.Outcome = Action.Outcome;

	const FPokemonIntentSequence ResolvedSequence = CurrentSequence;
	const FGuid OwnedRequestId = Action.ExecutorRequestId;
	const EPokemonIntentActionType Type = Action.Spec.Type;

	ForgetHeldMove(OwnedIntentId);
	LogEvent(TEXT("ActionResult"));
	LogEvent(TEXT("Interrupted"));
	RevokeHeldDefense(Reason);
	CancelExecutor(Type, OwnedRequestId, Reason);

	// During approach, or before the execution action has adapted its executor,
	// cancellation must also retire the original parent-scoped reservation.
	if (ResolvedSequence.Type == EPokemonIntentType::Attack &&
		ResolvedSequence.AttackCommandId.IsValid() &&
		(Type != EPokemonIntentActionType::AttackExecution || OwnedRequestId != ResolvedSequence.AttackCommandId))
	{
		FPokemonAttackExecutionAction::Cancel(Command.Get(), ResolvedSequence.AttackCommandId, Reason);
	}

	OnIntentResolved.Broadcast(ResolvedSequence);
	return true;
}

bool UPokemonIntentSequenceComponent::SubmitHeldMove(ATrainerCharacter* Trainer, int32 MoveIndex, int64 Activation, const FPokemonCommandTarget& Target)
{
	if (!GetOwner()
		|| !GetOwner()->HasAuthority()
		|| bInterruptingMoves
		|| HasHeldMove()
		|| !IsValid(Trainer)
		|| Activation <= 0
		|| MoveIndex < 0
		|| bEndingPlay
		|| !Command.IsValid()
		|| HeldDefense.IsHeld()
		|| HeldDefenseSustainedToken.IsValid())
	{
		return false;
	}

	const FGuid IntentId = FGuid::NewGuid();

	HeldMoveIntentId = IntentId;
	HeldMoveTrainer = Trainer;
	HeldMoveIndex = MoveIndex;
	HeldMoveActivation = Activation;

	const FGuid Submitted = SubmitAttackSequence(MoveIndex, Target, IntentId);

	if (!Submitted.IsValid())
	{
		ForgetHeldMove(IntentId);
		return false;
	}

	return true;
}

void UPokemonIntentSequenceComponent::ReleaseHeldMove(ATrainerCharacter* Trainer, int32 MoveIndex, int64 Activation, FName Reason)
{
	if (IsValid(Trainer)
		&& HeldMoveTrainer.Get() == Trainer
		&& HeldMoveIndex == MoveIndex
		&& HeldMoveActivation == Activation)
	{
		RevokeHeldMove(Reason, Trainer);
	}
}

void UPokemonIntentSequenceComponent::RevokeHeldMove(FName Reason, const ATrainerCharacter* ExpectedTrainer)
{
	if (!GetOwner()
		|| !GetOwner()->HasAuthority()
		|| !HasHeldMove()
		|| (ExpectedTrainer && HeldMoveTrainer.Get() != ExpectedTrainer))
	{
		return;
	}

	const FGuid IntentId = HeldMoveIntentId;
	const FGuid CommandId = CurrentSequence.IntentId == IntentId ? CurrentSequence.AttackCommandId : FGuid();
	const int32 Slot = HeldMoveIndex;
	const int64 Activation = HeldMoveActivation;
	ForgetHeldMove(IntentId);

	UE_LOG(LogTemp,Verbose,TEXT("[RevokeHeldMove | MoveInput] Revoked Pokemon=%s Slot=%d Activation=%lld Intent=%s Command=%s Reason=%s"),
		*GetNameSafe(GetOwner()), Slot, Activation, *IntentId.ToString(), *CommandId.ToString(), *Reason.ToString());

	CancelIntent(IntentId, Reason);
}

void UPokemonIntentSequenceComponent::StartActiveAction()
{
	switch (CurrentSequence.Actions[CurrentSequence.ActiveActionIndex].Spec.Type)
	{
	case EPokemonIntentActionType::NavigateToLocation:
		StartNavigateAction();
		break;
	case EPokemonIntentActionType::CombatApproach:
		StartCombatApproachAction();
		break;
	case EPokemonIntentActionType::AttackExecution:
		StartAttackAction();
		break;
	}
}

void UPokemonIntentSequenceComponent::StartCombatApproachAction()
{
	check(CurrentSequence.State == EPokemonIntentSequenceState::Running);
	check(CurrentSequence.Actions.IsValidIndex(CurrentSequence.ActiveActionIndex));

	const FGuid IntentId = CurrentSequence.IntentId;

	const FGuid ActionId = CurrentSequence.Actions[CurrentSequence.ActiveActionIndex].ActionId;

	const FPokemonIntentActionSpec Spec = CurrentSequence.Actions[CurrentSequence.ActiveActionIndex].Spec;

	UnbindExecutor();

	if (UPokemonNavigationComponent* Nav = Navigation.Get())
	{
		NavigationResultHandle = Nav->OnNavigationResolved.AddWeakLambda(this,
			[this, IntentId, ActionId](FGuid RequestId, EPokemonNavigationResolution Result, FName Reason)
			{
				HandleNavigationResolved(IntentId,
					ActionId,
					EPokemonIntentActionType::CombatApproach,
					RequestId, Result, Reason);
			});
	}

	if (HeldMoveIntentId == IntentId && Command.IsValid())
	{
		// While navigation runs, the reserved command can also end independently.
		const FGuid ReservedId = CurrentSequence.AttackCommandId;
		CommandResultHandle = Command->OnTrainerCommandResolved.AddWeakLambda(this,
			[this, IntentId, ReservedId](FGuid ResolvedId, EPokemonAttackExecutionOutcome, FName Reason)
			{
				if (ResolvedId == ReservedId && HeldMoveIntentId == IntentId
					&& CurrentSequence.IntentId == IntentId && CurrentSequence.AttackCommandId == ReservedId)
				{
					RevokeHeldMove(Reason.IsNone() ? FName(TEXT("AttackReservationRetired")) : Reason);
				}
			});
	}

	APokemon_Parent* Pokemon = Cast<APokemon_Parent>(GetOwner());

	const FPokemonNavigationSubmission Submission = FPokemonCombatApproachAction::Start(Pokemon, Navigation.Get(), Spec, CurrentSequence.AttackCommandId);

	//
	// Starting navigation can synchronously retire
	// another executor whose listener replaces us.
	//
	if (CurrentSequence.IntentId != IntentId || CurrentSequence.State != EPokemonIntentSequenceState::Running
		|| !CurrentSequence.Actions.IsValidIndex(CurrentSequence.ActiveActionIndex)
		|| CurrentSequence.Actions[CurrentSequence.ActiveActionIndex].ActionId != ActionId)
	{
		FPokemonCombatApproachAction::Cancel(Navigation.Get(), Submission.RequestId, TEXT("ParentReplaced"));
		return;
	}

	FPokemonIntentActionRecord& Action = CurrentSequence.Actions[CurrentSequence.ActiveActionIndex];

	if (!Submission.IsAccepted())
	{
		UnbindExecutor();
		FPokemonAttackExecutionAction::Cancel(Command.Get(), CurrentSequence.AttackCommandId, Submission.Reason);
		if (CurrentSequence.IntentId == IntentId && CurrentSequence.State == EPokemonIntentSequenceState::Running
			&& CurrentSequence.Actions.IsValidIndex(CurrentSequence.ActiveActionIndex)
			&& CurrentSequence.Actions[CurrentSequence.ActiveActionIndex].ActionId == ActionId)
		{
			ApplyActionResult(EPokemonIntentActionState::Failed, Submission.Reason);
		}
		return;
	}

	Action.ExecutorRequestId = Submission.RequestId;

	Action.State = EPokemonIntentActionState::Running;

	LogEvent(TEXT("ActionStart"));
}

void UPokemonIntentSequenceComponent::CancelExecutor(EPokemonIntentActionType Type, FGuid RequestId, FName Reason)
{
	switch (Type)
	{
	case EPokemonIntentActionType::NavigateToLocation:
		FPokemonNavigateToLocationAction::Cancel(Navigation.Get(), RequestId, Reason); 
		break;
	case EPokemonIntentActionType::AttackExecution:
		FPokemonAttackExecutionAction::Cancel(Command.Get(), RequestId, Reason);
		break;
	case EPokemonIntentActionType::CombatApproach:
		FPokemonCombatApproachAction::Cancel(Navigation.Get(), RequestId, Reason);
		break;
	}
}

void UPokemonIntentSequenceComponent::StartAttackAction()
{
	const FGuid IntentId = CurrentSequence.IntentId;

	FPokemonIntentActionRecord& Action = CurrentSequence.Actions[CurrentSequence.ActiveActionIndex];

	const FGuid ActionId = Action.ActionId;

	const FGuid CommandId = CurrentSequence.AttackCommandId;

	UnbindExecutor();

	if (HeldMoveIntentId == IntentId && !CanInstallHeldMove(IntentId, Action.Spec.AttackMove))
	{
		RevokeHeldMove(TEXT("HeldMoveNoLongerEligible"));
		return;
	}

	if (!Command.IsValid() || !CommandId.IsValid() || !Command->IsSequencedCommand(CommandId))
	{
		ApplyActionResult(EPokemonIntentActionState::Failed, TEXT("AttackCommandReservationLost"), TEXT("ActivationFailed"));
		return;
	}

	CommandResultHandle = Command->OnTrainerCommandResolved.AddWeakLambda(this,
		[this, IntentId, ActionId](FGuid ResolvedCommandId, EPokemonAttackExecutionOutcome Outcome, FName Reason)
		{
			HandleCommandResolved(IntentId, ActionId, ResolvedCommandId, Outcome, Reason);
		});

	Action.ExecutorRequestId = CommandId;

	Action.State = EPokemonIntentActionState::Running;

	LogEvent(TEXT("ActionStart"));

	// Adopt BEFORE activation: native/Blueprint GAS can synchronously finish here.
	FPokemonAttackExecutionAction::Execute(Command.Get(), CommandId);
}

void UPokemonIntentSequenceComponent::StartNavigateAction()
{
	check(CurrentSequence.State == EPokemonIntentSequenceState::Running);
	check(CurrentSequence.Actions.IsValidIndex(CurrentSequence.ActiveActionIndex));

	const FGuid IntentId = CurrentSequence.IntentId;
	const FGuid ActionId = CurrentSequence.Actions[CurrentSequence.ActiveActionIndex].ActionId;
	const FPokemonIntentActionSpec Spec = CurrentSequence.Actions[CurrentSequence.ActiveActionIndex].Spec;

	UnbindExecutor();

	if (UPokemonNavigationComponent* Nav = Navigation.Get())
	{
		NavigationResultHandle = Nav->OnNavigationResolved.AddWeakLambda(this,
			[this, IntentId, ActionId](FGuid RequestId, EPokemonNavigationResolution Result, FName Reason)
			{
				HandleNavigationResolved(IntentId, ActionId, EPokemonIntentActionType::NavigateToLocation, RequestId, Result, Reason);
			});
	}

	const FPokemonNavigationSubmission Submission = FPokemonNavigateToLocationAction::Start(Navigation.Get(), Spec);

	if (CurrentSequence.IntentId != IntentId || CurrentSequence.State != EPokemonIntentSequenceState::Running
		|| !CurrentSequence.Actions.IsValidIndex(CurrentSequence.ActiveActionIndex)
		|| CurrentSequence.Actions[CurrentSequence.ActiveActionIndex].ActionId != ActionId)
	{
		// Submission may retire an external request whose listener replaces this intent.
		FPokemonNavigateToLocationAction::Cancel(Navigation.Get(), Submission.RequestId, TEXT("ParentReplaced"));
		return;
	}

	FPokemonIntentActionRecord& Action = CurrentSequence.Actions[CurrentSequence.ActiveActionIndex];

	if (!Submission.IsAccepted())
	{
		// A rejected submission is terminal without an executor; a retained partial path is accepted.
		ApplyActionResult(EPokemonIntentActionState::Failed, Submission.Reason);
		return;
	}

	Action.ExecutorRequestId = Submission.RequestId;
	Action.State = EPokemonIntentActionState::Running;
	LogEvent(TEXT("ActionStart"));
}

void UPokemonIntentSequenceComponent::HandleNavigationResolved(FGuid ExpectedIntentId, FGuid ExpectedActionId, EPokemonIntentActionType ExpectedType,
	FGuid RequestId, EPokemonNavigationResolution Result, FName Reason)
{
	if (!OwnsRunningAction(ExpectedIntentId, ExpectedActionId, RequestId, ExpectedType))
	{
		return;
	}

	if (Result != EPokemonNavigationResolution::Succeeded && ExpectedType == EPokemonIntentActionType::CombatApproach)
	{
		// Detach the reservation observation before our own cancellation. An extenal
		// command listener may submit another intent synchronously.
		UnbindExecutor();
		FPokemonAttackExecutionAction::Cancel(Command.Get(), CurrentSequence.AttackCommandId, Reason);
		if (!OwnsRunningAction(ExpectedIntentId, ExpectedActionId, RequestId, ExpectedType))
		{
			return;
		}
	}

	switch (Result)
	{
	case EPokemonNavigationResolution::Succeeded:
		ApplyActionResult(EPokemonIntentActionState::Succeeded, Reason);
		break;
	case EPokemonNavigationResolution::Failed:
		ApplyActionResult(EPokemonIntentActionState::Failed, Reason);
		break;
	case EPokemonNavigationResolution::Interrupted:
		ApplyActionResult(EPokemonIntentActionState::Interrupted, Reason);
		break;
	}

}

bool UPokemonIntentSequenceComponent::OwnsRunningAction(FGuid IntentId, FGuid ActionId, FGuid ExecutorId, EPokemonIntentActionType Type) const
{
	if (CurrentSequence.State != EPokemonIntentSequenceState::Running || CurrentSequence.IntentId != IntentId
		|| !CurrentSequence.Actions.IsValidIndex(CurrentSequence.ActiveActionIndex)) return false;
	const auto& Action = CurrentSequence.Actions[CurrentSequence.ActiveActionIndex];
	return Action.ActionId == ActionId && Action.Spec.Type == Type && Action.State == EPokemonIntentActionState::Running
		&& ExecutorId.IsValid() && Action.ExecutorRequestId == ExecutorId;
}

void UPokemonIntentSequenceComponent::HandleCommandResolved(FGuid ExpectedIntentId, FGuid ExpectedActionId,
	FGuid CommandId, EPokemonAttackExecutionOutcome Outcome, FName Reason)
{
	if (!OwnsRunningAction(ExpectedIntentId, ExpectedActionId, CommandId, EPokemonIntentActionType::AttackExecution)) return;

	switch (Outcome)
	{
	case EPokemonAttackExecutionOutcome::Completed:
	case EPokemonAttackExecutionOutcome::Connected:
	case EPokemonAttackExecutionOutcome::Missed:
		ApplyActionResult(EPokemonIntentActionState::Succeeded, Reason, PokemonAttackOutcomeName(Outcome));
		break;
	case EPokemonAttackExecutionOutcome::Interrupted:
		ApplyActionResult(EPokemonIntentActionState::Interrupted, Reason, PokemonAttackOutcomeName(Outcome));
		break;
	case EPokemonAttackExecutionOutcome::ActivationFailed:
		ApplyActionResult(EPokemonIntentActionState::Failed, Reason, PokemonAttackOutcomeName(Outcome));
		break;
	case EPokemonAttackExecutionOutcome::None:
		break;
	}
}

void UPokemonIntentSequenceComponent::ApplyActionResult(EPokemonIntentActionState Result, FName Reason, FName Outcome)
{
	// Defense release can execute observers. The result belongs to this original action only.
	const FGuid IntentId = CurrentSequence.IntentId;
	const FGuid ActionId = CurrentSequence.Actions[CurrentSequence.ActiveActionIndex].ActionId;

	RevokeHeldDefense(Reason.IsNone() ? FName(TEXT("ActionResolved")) : Reason);

	if (CurrentSequence.IntentId != IntentId || CurrentSequence.State != EPokemonIntentSequenceState::Running
		|| !CurrentSequence.Actions.IsValidIndex(CurrentSequence.ActiveActionIndex)
		|| CurrentSequence.Actions[CurrentSequence.ActiveActionIndex].ActionId != ActionId)
	{
		return;
	}

	UnbindExecutor();
	FPokemonIntentActionRecord& Action = CurrentSequence.Actions[CurrentSequence.ActiveActionIndex];
	Action.State = Result;
	Action.Reason = Reason;
	Action.Outcome = Outcome;
	CurrentSequence.Outcome = Outcome;
	LogEvent(TEXT("ActionResult"));
	if (Result == EPokemonIntentActionState::Succeeded)
	{
		++CurrentSequence.ActiveActionIndex;
		if (CurrentSequence.Actions.IsValidIndex(CurrentSequence.ActiveActionIndex))
		{
			LogEvent(TEXT("Advance"));
			StartActiveAction();
		}
		else
		{
			FinishSequence(EPokemonIntentSequenceState::Succeeded, Reason);
		}
	}
	else
	{
		FinishSequence(Result == EPokemonIntentActionState::Failed
			? EPokemonIntentSequenceState::Failed : EPokemonIntentSequenceState::Interrupted, Reason);
	}
}

void UPokemonIntentSequenceComponent::FinishSequence(EPokemonIntentSequenceState Result, FName Reason)
{
	++IntentMutationSerial;
	ForgetHeldMove(CurrentSequence.IntentId);
	CurrentSequence.State = Result;
	CurrentSequence.Reason = Reason;
	LogEvent(Result == EPokemonIntentSequenceState::Succeeded ? TEXT("Complete")
		: Result == EPokemonIntentSequenceState::Failed ? TEXT("Failed") : TEXT("Interrupted"));
	const FPokemonIntentSequence ResolvedSequence = CurrentSequence;
	OnIntentResolved.Broadcast(ResolvedSequence);
}

void UPokemonIntentSequenceComponent::UnbindExecutor()
{
	if (UPokemonNavigationComponent* Nav = Navigation.Get())
	{
		Nav->OnNavigationResolved.Remove(NavigationResultHandle);
	}
	NavigationResultHandle.Reset();
	if (Command.IsValid()) Command->OnTrainerCommandResolved.Remove(CommandResultHandle);
	CommandResultHandle.Reset();
}

void UPokemonIntentSequenceComponent::LogEvent(const TCHAR* Event) const
{
	if (CVarPokemonIntentDebug.GetValueOnGameThread() == 0 || CurrentSequence.Actions.IsEmpty()) return;
	const int32 Index = FMath::Min(CurrentSequence.ActiveActionIndex, CurrentSequence.Actions.Num() - 1);
	const FPokemonIntentActionRecord& Action = CurrentSequence.Actions[Index];
	UE_LOG(LogTemp, Log, TEXT("[PokemonIntent] %s IntentId=%s | ActionId=%s | ActionIndex=%d | ActionType=%s | MotionPolicy=%s | ResolvedMotion=%s | AirborneTiming=%s | ExecutionLeadTime=%.3f | ActionState=%s | ExecutorRequestId=%s | AttackCommandId=%s | SequenceState=%s | Reason=%s | Type=%s | Outcome=%s"),
		Event, *CurrentSequence.IntentId.ToString(), *Action.ActionId.ToString(), Index,
		*StaticEnum<EPokemonIntentActionType>()->GetNameStringByValue(static_cast<int64>(Action.Spec.Type)),
		*StaticEnum<EPokemonExecutionMotionPolicy>()->GetNameStringByValue(static_cast<int64>(Action.Spec.ExecutionPlan.MotionPolicy)),
		*StaticEnum<EPokemonResolvedExecutionMotion>()->GetNameStringByValue(static_cast<int64>(Action.Spec.ExecutionPlan.ResolvedMotion)),
		*StaticEnum<EPokemonAirborneExecutionTiming>()->GetNameStringByValue(static_cast<int64>(Action.Spec.ExecutionPlan.AirborneExecutionProfile.Timing)),
		Action.Spec.ExecutionPlan.AirborneExecutionProfile.ExecutionLeadTime,
		*StaticEnum<EPokemonIntentActionState>()->GetNameStringByValue(static_cast<int64>(Action.State)),
		*Action.ExecutorRequestId.ToString(),
		*CurrentSequence.AttackCommandId.ToString(),
		*StaticEnum<EPokemonIntentSequenceState>()->GetNameStringByValue(static_cast<int64>(CurrentSequence.State)),
		*Action.Reason.ToString(), *StaticEnum<EPokemonIntentType>()->GetNameStringByValue(static_cast<int64>(CurrentSequence.Type)),
		*Action.Outcome.ToString());
}

FScopedPokemonMoveInterruption::FScopedPokemonMoveInterruption(AActor* Owner, FName Reason)
{
	if (!IsValid(Owner) || !Owner->HasAuthority())
	{
		return;
	}

	if (UPokemonIntentSequenceComponent* Component = Owner->FindComponentByClass<UPokemonIntentSequenceComponent>())
	{
		Intent = Component;
		bPreviouslyInterrupting = Component->bInterruptingMoves;
		Component->bInterruptingMoves = true;
		Component->RevokeHeldMove(Reason);
	}
}

FScopedPokemonMoveInterruption::~FScopedPokemonMoveInterruption()
{
	// A callback can enter a second stop or destroy the owner.
	if (UPokemonIntentSequenceComponent* Component = Intent.Get())
	{
		Component->bInterruptingMoves = bPreviouslyInterrupting;
	}
}
