#if WITH_DEV_AUTOMATION_TESTS

#include "Tests/PokemonAttackAutomationFixture.h"
#include "Tests/PokemonCompositeMoveAutomationFixture.h"
#include "Abilities/Tasks/AbilityTask_WaitDelay.h"
#include "AIController.h"
#include "UObject/StructOnScope.h"
#include "UObject/UnrealType.h"
#include "AbilitySystem/PokemonAbilitySystemComponent.h"
#include "AbilitySystem/PokemonBaseAttributeSet.h"
#include "ActorComponents/MovesetComponent.h"
#include "ActorComponents/PokemonCommandComponent.h"
#include "ActorComponents/PokemonImpactResolverComponent.h"
#include "ActorComponents/PokemonIntentSequenceComponent.h"
#include "ActorComponents/PokemonCombatStateComponent.h"
#include "ActorComponents/PokemonFieldPresenceComponent.h"
#include "ActorComponents/PokemonIncapacitationComponent.h"
#include "ActorComponents/PokemonStaminaComponent.h"
#include "GameplayTags/PokemonCombatGameplayTags.h"
#include "GameplayEffectTypes.h"
#include "AIControllers/PokemonAIController.h"
#include "BehaviorTree/BlackboardComponent.h"
#include "BehaviorTree/BlackboardData.h"
#include "BehaviorTree/Blackboard/BlackboardKeyType_Enum.h"
#include "BehaviorTree/Blackboard/BlackboardKeyType_Object.h"
#include "BehaviorTree/Blackboard/BlackboardKeyType_Vector.h"
#include "BlackboardKeyType_GameplayTag.h"
#include "Combat/PokemonHeldAim.h"
#include "Combat/PokemonHeldExposure.h"
#include "Combat/PokemonHeldBeamVisual.h"
#include "CollisionQueryParams.h"
#include "Engine/NetSerialization.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "DataAssets/PokemonMoveDataAsset.h"
#include "DataAssets/PokemonDataAsset.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Interfaces/PokemonCombatInterface.h"
#include "Player/TrainerPlayerState.h"


namespace PokemonAttackTests
{
	struct FFixture : PokemonCompositeMoveTests::FFixture
	{
		UPokemonCommandComponent* Command = nullptr;
		UPokemonIntentSequenceComponent* Intent = nullptr;
		UPokemonAttackAutomationProbe* Probe = nullptr;
		UPokemonMoveDataAsset* Move = nullptr;
		UPokemonAbilitySystemComponent* ASC = nullptr;

		UBlackboardComponent* Blackboard = nullptr;
		FPokemonCommandTarget Target;

		int32 CommandResults = 0;
		int32 IntentResults = 0;

		bool bRetiredAtResult = false;
		bool bTasksEndedAtResult = false;

		FPokemonIntentSequence LastResult;
		EPokemonAttackExecutionOutcome LastCommandOutcome = EPokemonAttackExecutionOutcome::None;
		FName LastCommandReason = NAME_None;
		FDelegateHandle CommandHandle, IntentHandle;
		FAutomationTestBase* TestContext = nullptr;

		~FFixture()
		{
			if (Command) Command->OnTrainerCommandResolved.Remove(CommandHandle);
			if (Intent) Intent->OnIntentResolved.Remove(IntentHandle);
		}

		bool Init(FAutomationTestBase& Test, bool bGrant = true, bool bNavigation = false)
		{
			TestContext = &Test;
			if (!PokemonCompositeMoveTests::FFixture::Init(Test))
			{
				return false;
			}

			TestWorld.GetTestWorld()->CreateAISystem();

			GetMutableDefault<UPokemonAttackAutomationAbility>()->MoveActionTag =
				FGameplayTag::RequestGameplayTag(TEXT("PokemonMoves.MoveAction.Melee"));

			GetMutableDefault<UPokemonRangedAutomationAbility>()->MoveActionTag =
				FGameplayTag::RequestGameplayTag(TEXT("PokemonMoves.MoveAction.Projectile"));

			Nav->ClearNavigationIntent();

			if (bNavigation && !EnableNavigation(Test)) return false;
			APokemonAIController* Controller = TestWorld.GetTestWorld()->SpawnActor<APokemonAIController>();
			UBlackboardData* Data = NewObject<UBlackboardData>(Controller);
			const auto Key = [Data](FName Name, UBlackboardKeyType* Type)
				{
					FBlackboardEntry& Entry = Data->Keys.AddDefaulted_GetRef();
					Entry.EntryName = Name;
					Entry.KeyType = Type;
				};

			Key(TEXT("CurrentMove"), NewObject<UBlackboardKeyType_Object>(Data));
			Key(TEXT("CombatTarget"), NewObject<UBlackboardKeyType_Object>(Data));
			Key(TEXT("DesiredCombatMode"), NewObject<UBlackboardKeyType_GameplayTag>(Data));
			Key(TEXT("PokemonActionState"), NewObject<UBlackboardKeyType_GameplayTag>(Data));
			Key(TEXT("PokemonState"), NewObject<UBlackboardKeyType_Enum>(Data));
			Key(TEXT("SpawnLocationAnchor"), NewObject<UBlackboardKeyType_Vector>(Data));
			Key(TEXT("PokemonASC"), NewObject<UBlackboardKeyType_Object>(Data));

			if (!Test.TestTrue(TEXT("Real Pokemon Blackboard"),
				Controller->UseBlackboard(Data, Blackboard)))
			{
				return false;
			}
			Controller->Possess(Pokemon);
			Probe = NewObject<UPokemonAttackAutomationProbe>(Pokemon);
			Pokemon->AddInstanceComponent(Probe);
			Probe->RegisterComponent();

			Pokemon->OnAttackEnd.AddDynamic(Probe, &UPokemonAttackAutomationProbe::LegacyEnded);
			Command = Pokemon->FindComponentByClass<UPokemonCommandComponent>();
			Intent = Pokemon->GetIntentSequenceComponent();
			ASC = Pokemon->GetPokemonASC();

			Move = NewObject<UPokemonMoveDataAsset>(Pokemon);
			Move->Ability = UPokemonAttackAutomationAbility::StaticClass();
			Move->InputTag = FGameplayTag::RequestGameplayTag(TEXT("InputTag.1"));
			Move->BaseStaminaCost = 10.f;

			Pokemon->GetMovesetComponent()->SetupMoveset({ Move });

			if (bGrant)
			{
				ASC->AddCharacterAbilities({ Move });
			}

			Target.TargetType = EPokemonCommandTargetType::Location;
			Target.TargetLocation = FVector(75.f, 20.f, 2.f);

			CommandHandle = Command->OnTrainerCommandResolved.AddLambda([this](FGuid Id, EPokemonAttackExecutionOutcome Outcome, FName Reason)
				{
					++CommandResults;
					LastCommandOutcome = Outcome;
					LastCommandReason = Reason;
					bRetiredAtResult = Command->GetActiveTrainerCommandId() != Id;
					bTasksEndedAtResult = !Probe->Task.IsValid() || Probe->Task->IsFinished();
				});

			IntentHandle = Intent->OnIntentResolved.AddLambda([this](const FPokemonIntentSequence& Result)
				{
					++IntentResults;
					LastResult = Result;
				});

			return Test.TestTrue(TEXT("Fixture can act"), Pokemon->CanAct());
		}

		bool CompleteApproach(FGuid ExpectedIntentId)
		{
			// Completion can sychronously advance or replace the sequence.
			const FPokemonIntentSequence Before = Intent->GetCurrentSequence();

			if (!TestContext->TestTrue(
				TEXT("Accepted melee has a running approach"),
				Before.IntentId == ExpectedIntentId
				&& Before.State == EPokemonIntentSequenceState::Running
				&& Before.Actions.Num() == 2
				&& Before.ActiveActionIndex == 0
				&& Before.Actions[0].Spec.Type == EPokemonIntentActionType::CombatApproach
				&& Before.Actions[0].State == EPokemonIntentActionState::Running))
			{
				return false;
			}

			// Arrange the fixture inside its existing 50-unit attack range.
			const FVector TargetLocation = Before.Actions[0].Spec.CommandTarget.TargetLocation;

			SetFeet(TargetLocation - FVector(25.f, 0.f, 0.f));

			// Exercise the actual reach gate and navigation resolution.
			Nav->TickComponent(1.f / 60.f, LEVELTICK_All, nullptr);

			const FPokemonIntentSequence After = Intent->GetCurrentSequence();

			return TestContext->TestTrue(
				TEXT("Production approach completed before execution assertions"),
				After.IntentId == ExpectedIntentId && After.Actions.Num() == 2
				&& After.Actions[0].State == EPokemonIntentActionState::Succeeded);
		}

		FGuid Submit()
		{
			const FGuid Id = Intent->SubmitAttackIntent(0, Target);

			if (Id.IsValid() && !CompleteApproach(Id))
			{
				return FGuid();
			}

			return Id;
		}

		bool RequireActiveAbility(bool bRequireSequenced = true)
		{
			if (!TestContext->TestNotNull(
				TEXT("Expected attack ability instance"), Probe->Ability.Get()))
			{
				return false;
			}

			if (!TestContext->TestTrue(
				TEXT("Expected active attack ability"), Probe->Ability->IsActive()))
			{
				return false;
			}

			return !bRequireSequenced || TestContext->TestTrue(
				TEXT("Ability belongs to the running attack command"),
				Probe->Ability->GetSequencedCommandId() == Command->GetActiveTrainerCommandId()
				&& Intent->IsRunningAttackExecutionForCommand(Command->GetActiveTrainerCommandId()));
		}

		bool SubmitRunning()
		{
			const FGuid Id = Submit();

			return TestContext->TestTrue(TEXT("Attack accepted"), Id.IsValid())
				&& RequireActiveAbility();
		}

		void AssertResolved(FAutomationTestBase& Test, EPokemonIntentSequenceState State, FName Outcome)
		{
			Test.TestEqual(TEXT("Exactly one intent result"), IntentResults, 1);
			Test.TestEqual(TEXT("Exactly one command result"), CommandResults, 1);
			Test.TestEqual(TEXT("Parent lifecycle"), LastResult.State, State);
			Test.TestEqual(TEXT("Parent outcome"), LastResult.Outcome, Outcome);
			if (Test.TestEqual(TEXT("Approach and execution snapshots"), LastResult.Actions.Num(), 2))
			{
				Test.TestEqual(TEXT("Approach action"), LastResult.Actions[0].Spec.Type, EPokemonIntentActionType::CombatApproach);
				Test.TestEqual(TEXT("Approach succeeded"), LastResult.Actions[0].State, EPokemonIntentActionState::Succeeded);

				const auto& Execution = LastResult.Actions[1];

				Test.TestEqual(TEXT("Execution action"), Execution.Spec.Type,
					EPokemonIntentActionType::AttackExecution);

				Test.TestEqual(TEXT("Action outcome"), Execution.Outcome, Outcome);

				const auto ActionState = State == EPokemonIntentSequenceState::Succeeded
					? EPokemonIntentActionState::Succeeded
					: State == EPokemonIntentSequenceState::Failed
					? EPokemonIntentActionState::Failed
					: EPokemonIntentActionState::Interrupted;

				Test.TestEqual(TEXT("Action lifecycle"), Execution.State, ActionState);
			}
			Test.TestTrue(TEXT("Command retired before result"), bRetiredAtResult);
			Test.TestTrue(TEXT("Old GAS tasks ended before result"), bTasksEndedAtResult);
			Test.TestEqual(TEXT("Legacy end preserved once"), Probe->LegacyEnds, 1);
			Test.TestNull(TEXT("Move cleaned"), Command->GetActiveMove());
			Test.TestFalse(TEXT("Target cleaned"), Command->GetCommandTarget().IsValidTarget());
			Test.TestNull(TEXT("Blackboard clear"), Blackboard->GetValueAsObject(TEXT("CurrentMove")));
		}

		APokemonJumpAutomationPawn* SpawnDefender()
		{
			const FTransform Transform(FVector(75.f, 20.f, 100.f));
			auto* Defender = TestWorld.GetTestWorld()->SpawnActorDeferred<APokemonJumpAutomationPawn>(
				APokemonJumpAutomationPawn::StaticClass(), Transform, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
			Defender->ConfigureForAutomation();
			Defender->FinishSpawning(Transform);
			return Defender;
		}

		APawn* TrainerPawn = nullptr;

		bool DispatchMoveEdge(FVector Aim, int64 Activation, bool bStart, int32 Slot,
			APokemon_Parent* Expected)
		{
			UWorld* World = TestWorld.GetTestWorld();
			UClass* Class = FindObject<UClass>(nullptr, TEXT("/Script/ProjectMimikyu.TrainerCharacter"));
			if (!Class || !World)
			{
				return false;
			}
			if (!TrainerPawn)
			{
				TrainerPawn = World->SpawnActor<APawn>(Class, FVector(-1000.f, 900.f, 200.f), FRotator::ZeroRotator);
				auto* Controller = World->SpawnActor<AAIController>();
				auto* Selected = FindFProperty<FObjectProperty>(Class, TEXT("CurrentPokemon"));

				if (!TrainerPawn || !Controller || !Selected)
				{
					return false;
				}

				Controller->Possess(TrainerPawn);
				if (Controller->GetPawn() != TrainerPawn)
				{
					return false;
				}

				Selected->SetObjectPropertyValue_InContainer(TrainerPawn, Pokemon);
				Pokemon->SetPokemonTrainer(TrainerPawn);
			}
			UFunction* Rpc = Class->FindFunctionByName(bStart ? TEXT("ServerCallCommand") : TEXT("ServerEndMoveInput"));
			if (!Rpc)
			{
				return false;
			}
			FStructOnScope Params(Rpc);
			uint8* Data = Params.GetStructMemory();
			auto* ActorProp = FindFProperty<FObjectProperty>(Rpc, TEXT("ExpectedPokemon"));
			auto* SlotProp = FindFProperty<FIntProperty>(Rpc, TEXT("MoveIndex"));
			auto* IdProp = FindFProperty<FInt64Property>(Rpc, TEXT("Activation"));

			if (!Data || !ActorProp || !SlotProp || !IdProp)
			{
				return false;
			}

			ActorProp->SetObjectPropertyValue_InContainer(Data, Expected ? Expected : Pokemon);
			SlotProp->SetPropertyValue_InContainer(Data, Slot);
			IdProp->SetPropertyValue_InContainer(Data, Activation);

			if (bStart)
			{
				auto* AimProp = FindFProperty<FStructProperty>(Rpc, TEXT("AimData"));

				// FAimData has no module export. Validate the reflected type without linking StaticStruct()
				if (!AimProp || !AimProp->Struct || AimProp->Struct->GetFName() != FName(TEXT("AimData"))
					|| AimProp->Struct->GetStructureSize() != static_cast<int32>(sizeof(FAimData)))
				{
					return false;
				}

				AimProp->ContainerPtrToValuePtr<FAimData>(Data)->AimWorldLocation = Aim;
			}
			TrainerPawn->ProcessEvent(Rpc, Data);
			return true;
		}

		bool SendMoveEdge(FVector Aim, int64 Activation, bool bStart, int32 Slot = 0,
			APokemon_Parent* Expected = nullptr)
		{
			return TestContext->TestTrue(bStart ? TEXT("Dispatch trainer press") : TEXT("Dispatch trainer end"),
				DispatchMoveEdge(Aim, Activation, bStart, Slot, Expected));
		}

		int32 RemainingPP() const
		{
			const auto* State = Pokemon->GetMovesetComponent()->FindRuntimeState(Move);
			return State ? State->CurrentPowerPoints :INDEX_NONE;
		}

		bool PrepareHeldProjectile(FAutomationTestBase& Test)
		{
			if (!Init(Test, false)) return false;
			Move->Ability = UPokemonRangedAutomationAbility::StaticClass();
			Move->bSupportsHeldCommand = true;
			ASC->AddCharacterAbilities({ Move });
			Probe->Mode = EPokemonAttackTestMode::CommitAndHold;
			return true;
		}

		bool StartHeldProjectile(FAutomationTestBase& Test)
		{
			return PrepareHeldProjectile(Test)
				&& SendMoveEdge(Target.TargetLocation, 1, true)
				&& RequireActiveAbility()
				&& Test.TestTrue(TEXT("Commited hold"), Probe->bCommitSucceeded && Intent->HasHeldMove())
				&& Test.TestEqual(TEXT("One initial debit"), RemainingPP(), 2);
		}

		bool PrepareRepeater(FAutomationTestBase& Test)
		{
			if (!PrepareHeldProjectile(Test)) return false;
			Move->bRepeatWhileHeld = true;
			Move->HeldPulseInterval = 0.25f;
			Move->HeldMaxDuration = 3.f;
			Move->SustainedStaminaCostPerSecond = 8.f;
			return Test.TestEqual(TEXT("Initial stamina"),Stamina(), 100.f);
		}

		bool PressRepeater(int64 Activation = 1)
		{
			const int32 Before = Probe->Pulses.Num();
			return SendMoveEdge(Target.TargetLocation, Activation, true)
				&& RequireActiveAbility()
				&& TestContext->TestTrue(TEXT("Paid held command"), Probe->bCommitSucceeded && Intent->HasHeldMove())
				&& TestContext->TestEqual(TEXT("One immediate pulse"), Probe->Pulses.Num(), Before + 1)
				&& TestContext->TestEqual(TEXT("New pulse sequence starts at zero"), Probe->Pulses.Last().Index, 0);
		}

		float Stamina() const
		{
			return Pokemon->GetStaminaComponent()->GetStamina();
		}

		double AdvanceFrames(int32 Frames, float Step = 0.01f)
		{
			const double Start = TestWorld.GetTestWorld()->GetTimeSeconds();
			for (int32 Frame = 0; Frame < Frames; ++Frame)
			{
				if (!TestWorld.TickTestWorld(Step))
				{
					TestContext->AddError(TEXT("Unable to tick the held move test world"));
					break;
				}
			}
			return TestWorld.GetTestWorld()->GetTimeSeconds() - Start;
		}

		void CheckForcedStop(FName Reason)
		{
			TestContext->TestFalse(TEXT("No held identity"), Intent->HasHeldMove());
			TestContext->TestFalse(TEXT("No active reservation"), Command->IsCommandActive());
			TestContext->TestEqual(TEXT("One parent result"), IntentResults, 1);
			TestContext->TestEqual(TEXT("One command result"), CommandResults, 1);
			TestContext->TestEqual(TEXT("Parent interrupted"), LastResult.State, EPokemonIntentSequenceState::Interrupted);
			TestContext->TestEqual(TEXT("Command interrupted"), LastCommandOutcome, EPokemonAttackExecutionOutcome::Interrupted);
			TestContext->TestEqual(TEXT("First parent reason"), LastResult.Reason, Reason);
			TestContext->TestEqual(TEXT("First command reason"), LastCommandReason, Reason);
			TestContext->TestTrue(TEXT("Old command retired before notification"), bRetiredAtResult);
			TestContext->TestTrue(TEXT("Old tasks ended before command result"), bTasksEndedAtResult);
		}

		bool TrainerCall(FAutomationTestBase& Test, FVector AimLocation)
		{
			// Both discrete routes must survive an ordinary button-up.
			if (!SendMoveEdge(AimLocation, 1, true) || !SendMoveEdge(AimLocation, 1, false))
			{
				return false;
			}

			Test.TestFalse(TEXT("Ordinary move did not open a hold"), Intent->HasHeldMove());

			const FPokemonIntentSequence Sequence = Intent->GetCurrentSequence();

			if (UPokemonCommandComponent::IsSupportedSequencedMove(Move)
				&& Sequence.IntentId.IsValid())
			{
				return CompleteApproach(Sequence.IntentId);
			}

			return true;
		}
	};
}

using namespace PokemonAttackTests;
#define ATTACK_TEST(Name) IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPokemonAttack##Name, "ProjectMimikyu.Intent.Attack." #Name, EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter) \
	bool FPokemonAttack##Name::RunTest(const FString& Parameters)

ATTACK_TEST(CreationAndOwnership)
{
	FFixture F; if (!F.Init(*this)) return false;
	const FGuid I = F.Submit();
	if (!F.RequireActiveAbility()) return false;

	const auto& S = F.Intent->GetCurrentSequence();

	if (!TestEqual(TEXT("Two actions"), S.Actions.Num(), 2)) 
	{
		return false;
	}

	TestEqual(TEXT("Approach completed"), S.Actions[0].State, EPokemonIntentActionState::Succeeded);
	const auto& A = S.Actions[1];
	
	TestTrue(TEXT("Distinct valid I/A/C"), I.IsValid() && A.ActionId.IsValid() && A.ExecutorRequestId.IsValid()
		&& I != A.ActionId && I != A.ExecutorRequestId && A.ActionId != A.ExecutorRequestId);

	TestEqual(TEXT("Attack parent"), S.Type, EPokemonIntentType::Attack);
	TestEqual(TEXT("Attack action"), A.Spec.Type, EPokemonIntentActionType::AttackExecution);
	TestEqual(TEXT("Parent linked on command"), F.Command->GetParentIntentId(), I);
	TestEqual(TEXT("Traversal uses C"), F.Command->GetTrainerCommandIdForTraversal(), A.ExecutorRequestId);

	TestTrue(TEXT("Running ownership precedes GAS"), F.Probe->bOwnedBeforeActivation);
	TestEqual(TEXT("Direct GAS activation once"), F.Probe->Activations, 1);
	TestFalse(TEXT("Duplicate execute rejected"), F.Command->ExecuteSequencedCommand(A.ExecutorRequestId));
	TestNull(TEXT("No Blackboard dispatch"), F.Blackboard->GetValueAsObject(TEXT("CurrentMove")));
	F.Probe->Ability->Finish();
	F.AssertResolved(*this, EPokemonIntentSequenceState::Succeeded, TEXT("Missed"));
	return true;
}

ATTACK_TEST(ReservationSnapshots)
{
	FFixture F; if (!F.Init(*this)) return false;
	const FGuid I = FGuid::NewGuid();
	const auto Reservation = F.Command->ReserveSequencedCommand(F.Move, F.Target, I);

	TestTrue(TEXT("Reservation accepted"), Reservation.IsAccepted());
	TestEqual(TEXT("Reservation does not activate"), F.Probe->Activations, 0);
	TestNull(TEXT("Reservation does not dispatch BT"), F.Blackboard->GetValueAsObject(TEXT("CurrentMove")));

	const FVector Original = F.Target.TargetLocation;
	F.Target.TargetLocation = FVector(200.f);
	F.Pokemon->GetMovesetComponent()->CurrentPokemonMoves[0] = NewObject<UPokemonMoveDataAsset>(F.Pokemon);

	TestEqual(TEXT("Resolved asset retained"), F.Command->GetActiveMove(), F.Move);
	TestEqual(TEXT("Target copied"), F.Command->GetCommandTarget().TargetLocation, Original);

	TestFalse(TEXT("Jump budget starts unused"), F.Command->HasConsumedAttackJump(Reservation.CommandId));
	TestTrue(TEXT("Momentum starts zero"), F.Command->GetAuthorizedTraversalMomentum(Reservation.CommandId).IsZero());
	TestTrue(TEXT("Execute original reservation"), F.Command->ExecuteSequencedCommand(Reservation.CommandId));
	TestEqual(TEXT("Original ability activated once"), F.Probe->Activations, 1);
	F.Command->CancelSequencedCommand(Reservation.CommandId, TEXT("TestDone"));
	return true;
}

ATTACK_TEST(SynchronousMiss)
{
	FFixture F; if (!F.Init(*this)) return false;
	F.Probe->Mode = EPokemonAttackTestMode::SynchronousMiss;
	TestTrue(TEXT("Accepted ID survives synchronous end"), F.Submit().IsValid());
	TestTrue(TEXT("Owned during synchronous activation"), F.Probe->bOwnedBeforeActivation);
	F.AssertResolved(*this, EPokemonIntentSequenceState::Succeeded, TEXT("Missed"));
	return true;
}

ATTACK_TEST(GASActivationRejected)
{
	FFixture F; if (!F.Init(*this)) return false;
	F.ASC->SetNumericAttributeBase(UPokemonBaseAttributeSet::GetStaminaAttribute(), 0.f);
	TestTrue(TEXT("Reservation precedes GAS cost rejection"), F.Submit().IsValid());
	TestEqual(TEXT("No native activation"), F.Probe->Activations, 0);
	F.AssertResolved(*this, EPokemonIntentSequenceState::Failed, TEXT("ActivationFailed"));
	TestEqual(TEXT("Specific failure"), F.LastResult.Reason, FName(TEXT("AbilityActivationRejected")));
	return true;
}

ATTACK_TEST(MissingReservedAbility)
{
	FFixture F; if (!F.Init(*this, false)) return false;
	TestTrue(TEXT("Submission accepted before execute validation"), F.Submit().IsValid());
	F.AssertResolved(*this, EPokemonIntentSequenceState::Failed, TEXT("ActivationFailed"));
	TestEqual(TEXT("Missing grant reason"), F.LastResult.Reason, FName(TEXT("ReservedAbilityUnavailable")));
	return true;
}

ATTACK_TEST(CommitFailureIsNotMiss)
{
	FFixture F; if (!F.Init(*this)) return false;
	F.Probe->Mode = EPokemonAttackTestMode::RejectCommit;
	F.Submit();
	TestFalse(TEXT("GAS commit rejected"), F.Probe->bCommitSucceeded);
	F.AssertResolved(*this, EPokemonIntentSequenceState::Failed, TEXT("ActivationFailed"));
	TestEqual(TEXT("Commit reason retained"), F.LastResult.Reason, FName(TEXT("CommitCostRejected")));
	return true;
}

ATTACK_TEST(ResourcesRemainOwnedByGAS)
{
	FFixture F; if (!F.Init(*this)) return false;
	F.Probe->Mode = EPokemonAttackTestMode::CommitAndHold;
	if (!F.SubmitRunning()) return false;
	TestTrue(TEXT("Existing commit succeeds"), F.Probe->bCommitSucceeded);
	TestEqual(TEXT("One PP spent"), F.Pokemon->GetMovesetComponent()->FindRuntimeState(F.Move)->CurrentPowerPoints, 2);
	TestEqual(TEXT("Stamina spent once"), F.ASC->GetNumericAttribute(UPokemonBaseAttributeSet::GetStaminaAttribute()), 90.f);
	F.Command->ExecuteSequencedCommand(F.Command->GetActiveTrainerCommandId());
	TestEqual(TEXT("Duplicate execute spends no PP"), F.Pokemon->GetMovesetComponent()->FindRuntimeState(F.Move)->CurrentPowerPoints, 2);
	F.Probe->Ability->Finish();
	F.AssertResolved(*this, EPokemonIntentSequenceState::Succeeded, TEXT("Missed"));
	return true;
}

ATTACK_TEST(ContactWaitsForRecovery)
{
	FFixture F; if (!F.Init(*this)) return false;
	if (!F.SubmitRunning()) return false;
	const auto Impact = F.Probe->Ability->Contact(F.SpawnDefender());
	TestTrue(TEXT("Production direct impact resolved"), Impact.ImpactResult != EPokemonImpactResult::None);
	TestEqual(TEXT("Contact is not terminal"), F.CommandResults, 0);
	TestEqual(TEXT("Parent still running through recovery"), F.Intent->GetCurrentSequence().State, EPokemonIntentSequenceState::Running);
	F.Command->AttackEnded();
	F.AssertResolved(*this, EPokemonIntentSequenceState::Succeeded, TEXT("Connected"));
	return true;
}

ATTACK_TEST(NoSellIsConnected)
{
	FFixture F; if (!F.Init(*this)) return false;
	auto* Defender = F.SpawnDefender();
	Defender->GetPokemonASC()->SetNumericAttributeBase(UPokemonBaseAttributeSet::GetDefenseAttribute(), 1000.f);
	if (!F.SubmitRunning()) return false;
	const auto Impact = F.Probe->Ability->Contact(Defender);
	TestEqual(TEXT("Production NoSell contact"), Impact.ImpactResult, EPokemonImpactResult::NoSell);
	F.Probe->Ability->Finish();
	F.AssertResolved(*this, EPokemonIntentSequenceState::Succeeded, TEXT("Connected"));
	return true;
}

ATTACK_TEST(ImpactCallbackCanEndSynchronously)
{
	FFixture F; if (!F.Init(*this)) return false;
	auto* Defender = F.SpawnDefender();
	Defender->FindComponentByClass<UPokemonImpactResolverComponent>()->OnImpactResolved.AddDynamic(F.Probe, &UPokemonAttackAutomationProbe::ImpactResolved);
	F.Probe->bEndOnImpact = true;
	if (!F.SubmitRunning()) return false;
	F.Probe->Ability->Contact(Defender);
	F.AssertResolved(*this, EPokemonIntentSequenceState::Succeeded, TEXT("Connected"));
	return true;
}

ATTACK_TEST(ExplicitCancellation)
{
	FFixture F; if (!F.Init(*this)) return false;
	const auto I = F.Submit();
	if (!F.RequireActiveAbility()) return false;

	const auto C = F.Command->GetActiveTrainerCommandId();

	TestFalse(TEXT("Wrong command cannot cancel"), F.Command->CancelSequencedCommand(FGuid::NewGuid(), TEXT("Wrong")));
	TestTrue(TEXT("Cancel own parent"), F.Intent->CancelIntent(I, TEXT("TestCancel")));

	TestFalse(TEXT("Matching GAS ability ended"), F.Probe->Ability->IsActive());
	TestFalse(TEXT("Duplicate cancellation ignored"), F.Command->CancelSequencedCommand(C, TEXT("Duplicate")));
	
	F.AssertResolved(*this, EPokemonIntentSequenceState::Interrupted, TEXT("Interrupted"));
	return true;
}

ATTACK_TEST(AbilityCancellation)
{
	FFixture F; if (!F.Init(*this)) return false;
	if (!F.SubmitRunning()) return false;
	F.Probe->Ability->Finish(true);
	F.AssertResolved(*this, EPokemonIntentSequenceState::Interrupted, TEXT("Interrupted"));
	return true;
}

ATTACK_TEST(ReplacementRejectsStaleCallbacks)
{
	FFixture F; if (!F.Init(*this)) return false;
	const auto OldI = F.Submit();
	if (!F.RequireActiveAbility()) return false;

	const auto OldC = F.Command->GetActiveTrainerCommandId();
	const auto OldAbility = F.Probe->Ability;
	const auto NewI = F.Submit();
	if (!F.RequireActiveAbility()) return false;

	const auto NewC = F.Command->GetActiveTrainerCommandId();

	TestTrue(TEXT("Replacement uses new identities"), NewI.IsValid() && NewI != OldI && NewC != OldC);
	TestFalse(TEXT("Old ability cancelled"), OldAbility->IsActive());

	F.Command->NotifySequencedContact(OldAbility.Get(), OldC);
	F.Command->NotifySequencedAbilityEnded(OldAbility.Get(), OldC, false, NAME_None);
	F.Command->OnTrainerCommandResolved.Broadcast(OldC, EPokemonAttackExecutionOutcome::Connected, NAME_None);

	OldAbility->Finish();

	TestEqual(TEXT("Stale result cannot resolve new intent"), F.Intent->GetCurrentSequence().State, EPokemonIntentSequenceState::Running);
	TestEqual(TEXT("New command retained"), F.Command->GetActiveTrainerCommandId(), NewC);

	F.Probe->Ability->Finish();

	TestEqual(TEXT("Stale contact did not latch new attack"), F.LastResult.Outcome, FName(TEXT("Missed")));
	TestEqual(TEXT("Two real intent results"), F.IntentResults, 2);
	return true;
}

ATTACK_TEST(MoveToReplacesAttack)
{
	FFixture F; if (!F.Init(*this, true, true)) return false;
	if (!F.SubmitRunning()) return false;

	const auto OldC = F.Command->GetActiveTrainerCommandId();
	const auto OldAbility = F.Probe->Ability;
	const auto MoveI = F.Intent->SubmitMoveToIntent(F.Parent.TargetLocation);

	TestTrue(TEXT("MoveTo replacement accepted"), MoveI.IsValid());
	TestFalse(TEXT("Attack ability stopped"), OldAbility->IsActive());
	TestEqual(TEXT("Attack interrupted"), F.LastResult.Outcome, FName(TEXT("Interrupted")));

	const auto Before = F.Intent->GetCurrentSequence();

	TestEqual(TEXT("Navigation action dispatched"), Before.Actions[0].Spec.Type, EPokemonIntentActionType::NavigateToLocation);
	TestTrue(TEXT("Navigation running"), F.Nav->HasActiveNavigationRequest());

	// MoveTo acceptance check stops before indexing the action array if submission fails
	if(!TestTrue(TEXT("MoveTo replacement accepted"),MoveI.IsValid()))
	{
		return false;
	}

	F.Command->OnTrainerCommandResolved.Broadcast(OldC, EPokemonAttackExecutionOutcome::Connected, NAME_None);

	OldAbility->Finish();

	TestEqual(TEXT("Old attack cannot change MoveTo"), F.Intent->GetCurrentSequence().IntentId, MoveI);
	TestEqual(TEXT("MoveTo state preserved"), F.Intent->GetCurrentSequence().State, Before.State);

	F.Intent->CancelIntent(MoveI, TEXT("TestDone"));
	return true;
}

ATTACK_TEST(DuplicateCompletion)
{
	FFixture F; if (!F.Init(*this)) return false;
	if (!F.SubmitRunning()) return false;
	F.Probe->Ability->Finish();
	F.Probe->Ability->Finish();
	F.Command->AttackEnded();
	F.Command->AttackEnded();
	F.AssertResolved(*this, EPokemonIntentSequenceState::Succeeded, TEXT("Missed"));
	return true;
}

ATTACK_TEST(LegacyBlackboardDispatch)
{
	FFixture F; if (!F.Init(*this)) return false;
	F.Command->SetCommandTarget(F.Target);
	TestTrue(TEXT("Legacy reservation accepted"), F.Command->TryCallCommand(0));
	TestEqual(TEXT("Legacy publishes move"), F.Blackboard->GetValueAsObject(TEXT("CurrentMove")), static_cast<UObject*>(F.Move));
	TestEqual(TEXT("Legacy does not activate directly"), F.Probe->Activations, 0);
	TestFalse(TEXT("Legacy has no parent"), F.Command->GetParentIntentId().IsValid());

	TestTrue(TEXT("Existing BT-style tag activation"), F.ASC->ActivateAbilityByTag(F.Move->InputTag));
	if (!F.RequireActiveAbility(false)) return false;
	F.Probe->Ability->Finish();

	TestEqual(TEXT("Legacy event preserved"), F.Probe->LegacyEnds, 1);
	TestEqual(TEXT("No native sequenced result"), F.CommandResults, 0);
	TestEqual(TEXT("No intent created"), F.IntentResults, 0);
	TestNull(TEXT("Legacy cleanup clears BB"), F.Blackboard->GetValueAsObject(TEXT("CurrentMove")));
	return true;
}

ATTACK_TEST(TrainerMeleeRouting)
{
	FFixture F; if (!F.Init(*this)) return false;
	if (!F.TrainerCall(*this, F.Target.TargetLocation)) return false;
	if (!F.RequireActiveAbility()) return false;

	TestEqual(TEXT("Trainer created Attack Intent"), F.Intent->GetCurrentSequence().Type, EPokemonIntentType::Attack);
	TestEqual(TEXT("Trainer activated once"), F.Probe->Activations, 1);
	TestNull(TEXT("Trainer melee did not dispatch BT"), F.Blackboard->GetValueAsObject(TEXT("CurrentMove")));
	
	F.Probe->Ability->Finish();
	F.AssertResolved(*this, EPokemonIntentSequenceState::Succeeded, TEXT("Missed"));
	
	return true;
}

ATTACK_TEST(TrainerRangedStaysLegacy)
{
	FFixture F; if (!F.Init(*this, false)) return false;
	F.Move->Ability = UPokemonRangedAutomationAbility::StaticClass();
	F.ASC->AddCharacterAbilities({ F.Move });
	TestFalse(TEXT("Projectile is unsupported by Attack 0.2"), UPokemonCommandComponent::IsSupportedSequencedMove(F.Move));
	if (!F.TrainerCall(*this, F.Target.TargetLocation)) return false;
	TestEqual(TEXT("Ranged publishes to legacy BB"), F.Blackboard->GetValueAsObject(TEXT("CurrentMove")), static_cast<UObject*>(F.Move));
	TestEqual(TEXT("Ranged awaits legacy BT activation"), F.Probe->Activations, 0);
	TestFalse(TEXT("Ranged creates no parent"), F.Intent->GetCurrentSequence().IntentId.IsValid());
	const FGuid OriginalId = F.Command->GetActiveTrainerCommandId();
	const FVector OriginalTarget = F.Command->GetCommandTarget().TargetLocation;
	if (!TestTrue(TEXT("Legacy command active"), OriginalId.IsValid())) return false;
	TestEqual(TEXT("Legacy target installed"), OriginalTarget, F.Target.TargetLocation);
	if (!F.SendMoveEdge(FVector(415.f, 300.f, 2.f), 2, true))return false;
	TestEqual(TEXT("Busy press leaves the original target intact"), F.Command->GetCommandTarget().TargetLocation, OriginalTarget);
	TestEqual(TEXT("Busy press preserves original command"), F.Command->GetActiveTrainerCommandId(), OriginalId);
	F.SendMoveEdge(FVector::ZeroVector, 2, false);
	F.Command->AttackEnded();
	TestEqual(TEXT("Ranged has no command result"), F.CommandResults, 0);
	return true;
}

ATTACK_TEST(HeldProjectileEdges)
{
	FFixture F;
	if (!F.Init(*this, false))return false;
	F.Move->Ability = UPokemonRangedAutomationAbility::StaticClass();
	F.Move->bSupportsHeldCommand = true;
	F.ASC->AddCharacterAbilities({ F.Move });
	F.Probe->Mode = EPokemonAttackTestMode::CommitAndHold;
	const auto PP = [&F]()
		{
			const auto* State = F.Pokemon->GetMovesetComponent()->FindRuntimeState(F.Move);
			return State ? State->CurrentPowerPoints : INDEX_NONE;
		};
	const FVector Aim = F.Target.TargetLocation;
	if (!F.SendMoveEdge(Aim, 10, true) || !F.RequireActiveAbility()) return false;
	const FGuid A = F.Command->GetActiveTrainerCommandId();
	TestTrue(TEXT("Held identity is queryable for the live ability"), F.Intent->IsHeldMoveCommand(A));
	TestEqual(TEXT("Ranged execution alone"), F.Intent->GetCurrentSequence().Actions.Num(), 1);
	TestNull(TEXT("No BT move published"), F.Blackboard->GetValueAsObject(TEXT("CurrentMove")));
	TestTrue(TEXT("First commit succeeded"), F.Probe->bCommitSucceeded);
	TestTrue(TEXT("Repeated commit observes existing debit"), F.Probe->Ability->CommitPokemonMove());
	F.SendMoveEdge(Aim, 10, true);
	F.SendMoveEdge(Aim, 11, true);
	F.SendMoveEdge(Aim, 10, false,1);
	TestTrue(TEXT("Wrong slot cannot end held move"), F.Intent->IsHeldMoveCommand(A));
	TestEqual(TEXT("Only one activation while held"), F.Probe->Activations, 1);
	TestEqual(TEXT("Only one PP for this activation"), PP(), 2);
	F.SendMoveEdge(Aim, 10, false);
	F.SendMoveEdge(Aim, 10, false);
	TestFalse(TEXT("Retired on first release"), F.Intent->HasHeldMove());
	TestEqual(TEXT("One command end"), F.CommandResults, 1);
	F.SendMoveEdge(Aim, 11, true);
	TestFalse(TEXT("Previously rejected press cannot acquire a future command"), F.Intent->HasHeldMove());

	if (!F.SendMoveEdge(Aim, 12, true) || !F.RequireActiveAbility()) return false;
	const FGuid B = F.Command->GetActiveTrainerCommandId();
	F.SendMoveEdge(Aim, 10, false);
	TestTrue(TEXT("Old release preserves new use of same slot"), A != B && F.Intent->IsHeldMoveCommand(B));
	F.Probe->Ability->Finish();
	TestFalse(TEXT("Natural GAS end retires authorization"), F.Intent->HasHeldMove());
	TestEqual(TEXT("Contact-neutral ranged completion"), F.LastCommandOutcome, EPokemonAttackExecutionOutcome::Completed);
	TestEqual(TEXT("Two committed activations"), PP(), 1);
	TestEqual(TEXT("No legacy BT end for execution-only projectile"), F.Probe->LegacyEnds, 0);
	return true;
}

ATTACK_TEST(HeldReleaseBeforeActivation)
{
	FFixture F;
	if (!F.Init(*this, true, true)) return false;
	F.Move->bSupportsHeldCommand = true;
	const FVector Aim = F.Target.TargetLocation;
	if (!F.SendMoveEdge(Aim, 1, true)) return false;
	if (!TestTrue(TEXT("Approach reserved"), F.Intent->HasHeldMove() && F.Command->IsCommandActive())) return false;
	TestEqual(TEXT("GAS has not run"), F.Probe->Activations, 0);
	F.SendMoveEdge(Aim, 1, false);
	F.Nav->TickComponent(1.f / 60.f, LEVELTICK_All, nullptr);
	TestFalse(TEXT("Reservation retired"), F.Command->IsCommandActive());
	TestFalse(TEXT("Held input retired"), F.Intent->HasHeldMove());
	TestEqual(TEXT("Late approach cannot activate"), F.Probe->Activations, 0);
	TestEqual(TEXT("Uncommitted command costs zero"), F.Pokemon->GetMovesetComponent()->FindRuntimeState(F.Move)->CurrentPowerPoints, 3);
	return true;
}

ATTACK_TEST(HeldReleaseDuringGasDispatch)
{
	FFixture F;
	if (!F.Init(*this, false)) return false;
	F.Move->Ability = UPokemonRangedAutomationAbility::StaticClass();
	F.Move->bSupportsHeldCommand = true;
	F.ASC->AddCharacterAbilities({ F.Move });
	F.Probe->Mode = EPokemonAttackTestMode::CommitAndHold;
	const FDelegateHandle Hook = F.ASC->AbilityActivatedCallbacks.AddLambda([&F](UGameplayAbility*)
		{
			F.SendMoveEdge(F.Target.TargetLocation, 1, false);
		});
	F.SendMoveEdge(F.Target.TargetLocation, 1, true);
	F.ASC->AbilityActivatedCallbacks.Remove(Hook);
	TestEqual(TEXT("GAS completed interrupted dispatch"), F.CommandResults, 1);
	TestEqual(TEXT("One interrupted result"), F.LastCommandOutcome, EPokemonAttackExecutionOutcome::Interrupted);
	TestFalse(TEXT("No input lease"), F.Intent->HasHeldMove());
	TestFalse(TEXT("No command stranded"), F.Command->IsCommandActive());
	TestEqual(TEXT("No Blueprint-side execution"), F.Probe->Activations, 0);
	TestEqual(TEXT("No PP after pre-activation release"), F.Pokemon->GetMovesetComponent()->FindRuntimeState(F.Move)->CurrentPowerPoints, 3);
	return true;
}

ATTACK_TEST(HeldMovePokemonReplacement)
{
	FFixture F;
	if (!F.Init(*this, false)) return false;
	F.Move->Ability = UPokemonRangedAutomationAbility::StaticClass();
	F.Move->bSupportsHeldCommand = true;
	F.ASC->AddCharacterAbilities({ F.Move });
	const FVector Aim = F.Target.TargetLocation;
	if (!F.SendMoveEdge(Aim, 1, true) || !F.RequireActiveAbility()) return false;

	auto* Replacement = F.SpawnDefender();
	if (!TestNotNull(TEXT("Replacement pawn"), Replacement)) return false;
	Replacement->SetPokemonTrainer(F.TrainerPawn);
	Replacement->GetMovesetComponent()->SetupMoveset({ F.Move });
	Replacement->GetPokemonASC()->AddCharacterAbilities({ F.Move });
	auto* Probe = NewObject<UPokemonAttackAutomationProbe>(Replacement);
	Replacement->AddInstanceComponent(Probe);
	Probe->RegisterComponent();

	auto* Rpc = F.TrainerPawn->FindFunction(TEXT("ServerSetPokemon"));
	if (!TestNotNull(TEXT("Selection RPC"), Rpc)) return false;
	FStructOnScope Params(Rpc);
	auto* Lead = FindFProperty<FObjectProperty>(Rpc, TEXT("LeadPokemon"));
	if (!TestNotNull(TEXT("Selected pawn parameter"), Lead)) return false;
	Lead->SetObjectPropertyValue_InContainer(Params.GetStructMemory(), Replacement);
	F.TrainerPawn->ProcessEvent(Rpc, Params.GetStructMemory());
	TestFalse(TEXT("Old session ended on switch"), F.Intent->HasHeldMove());
	if (!F.SendMoveEdge(Aim, 2, true, 0, Replacement)) return false;
	auto* NewIntent = Replacement->GetIntentSequenceComponent();
	if (!TestTrue(TEXT("New pawn owns a session"), NewIntent->HasHeldMove())) return false;
	F.SendMoveEdge(Aim, 1, false, 0, F.Pokemon);
	TestTrue(TEXT("Delayed old-pawn release leaves replacement running"), NewIntent->HasHeldMove());
	F.SendMoveEdge(Aim, 2, false, 0, Replacement);
	TestFalse(TEXT("Matching new release ends replacement"), NewIntent->HasHeldMove());
	return true;
}

ATTACK_TEST(HeldMoveAdmission)
{
	FFixture F;
	if (!F.Init(*this, false)) return false;
	F.Move->Ability = UPokemonRangedAutomationAbility::StaticClass();
	F.Move->bSupportsHeldCommand = true;
	const FVector Aim = F.Target.TargetLocation;
	// The slot exists but has no grant. A legacy fallback would publish to CurrentMove.
	if (!F.SendMoveEdge(Aim, 1, true)) return false;
	TestFalse(TEXT("Missing grant leaves no hold"), F.Intent->HasHeldMove());
	TestFalse(TEXT("Missing grant leaves no command"), F.Command->IsCommandActive());
	TestNull(TEXT("Missing grant never falls back"), F.Blackboard->GetValueAsObject(TEXT("CurrentMove")));

	F.ASC->AddCharacterAbilities({ F.Move });
	F.SendMoveEdge(Aim, 1, true);
	F.SendMoveEdge(Aim, 0, true);
	F.SendMoveEdge(Aim, 2, true, -1);
	F.SendMoveEdge(Aim, 3, true, 99);
	if (!TestEqual(TEXT("Replayed and invalid presses cannot start"), F.Probe->Activations, 0)) return false;

	F.Pokemon->SetPokemonTrainer(nullptr);
	F.SendMoveEdge(Aim, 4, true);
	F.Pokemon->SetPokemonTrainer(F.TrainerPawn);
	F.SendMoveEdge(Aim, 4, true);
	if (!TestEqual(TEXT("Restoring ownership cannot resurrect press 4"), F.Probe->Activations, 0)) return false;

	auto* Other = F.SpawnDefender();
	if (!TestNotNull(TEXT("Other Pokemon"), Other)) return false;
	Other->SetPokemonTrainer(F.TrainerPawn);
	F.SendMoveEdge(Aim, 5, true, 0, Other);
	F.SendMoveEdge(Aim, 5, true);
	if (!TestEqual(TEXT("Stale selection cannot redirect to the current Pokemon"), F.Probe->Activations, 0)) return false;

	if (!F.SendMoveEdge(Aim, 6, true) || !F.RequireActiveAbility()) return false;
	TestEqual(TEXT("Fresh valid press activates once"), F.Probe->Activations, 1);
	F.SendMoveEdge(Aim, 6, false, 0, Other);
	TestTrue(TEXT("Matching slot and activation on wrong actor are harmless"), F.Intent->HasHeldMove());
	F.SendMoveEdge(Aim, 6, false);
	TestFalse(TEXT("Original actor can end"), F.Intent->HasHeldMove());
	return true;
}

ATTACK_TEST(HeldMoveAuthorityExit)
{
	for (int32 Case = 0; Case < 5; ++Case)
	{
		FFixture F;
		if (!F.Init(*this, false)) return false;
		F.Move->Ability = UPokemonRangedAutomationAbility::StaticClass();
		F.Move->bSupportsHeldCommand = true;
		F.ASC->AddCharacterAbilities({ F.Move });
		if (!F.SendMoveEdge(F.Target.TargetLocation, 1, true) || !F.RequireActiveAbility()) return false;
		switch (Case)
		{
		case 0: F.Pokemon->SetPokemonTrainer(nullptr); break;
		case 1: F.Pokemon->PrepareForFieldRemoval(); break;
		case 2: F.Probe->Ability->Finish(true); break;
		case 3: F.TrainerPawn->GetController()->UnPossess(); break;
		case 4: F.TrainerPawn->Destroy(); break;
		}
		TestFalse(TEXT("Retired held input"), F.Intent->HasHeldMove());
		TestFalse(TEXT("Retired command"), F.Command->IsCommandActive());
		TestEqual(TEXT("One command result"), F.CommandResults, 1);
		TestEqual(TEXT("One parent result"), F.IntentResults, 1);
		TestTrue(TEXT("GAS task gone"), !F.Probe->Task.IsValid() || F.Probe->Task->IsFinished());
		if (Case == 1)
		{
			F.SendMoveEdge(F.Target.TargetLocation, 2, true);
			TestFalse(TEXT("A departing pawn cannot restart"), F.Intent->HasHeldMove());
		}
	}
	return true;
}

ATTACK_TEST(RejectedMeleeNeverFallsBack)
{
	FFixture F; if (!F.Init(*this)) return false;
	// Invalid target is rejected only by the new melee API. Legacy TryCallCommand
	// would accept it, so this catches an accidental fallthrough after rejection.
	if (!F.TrainerCall(*this, FVector::ZeroVector)) return false;
	TestFalse(TEXT("Rejected melee creates no intent"), F.Intent->GetCurrentSequence().IntentId.IsValid());
	TestFalse(TEXT("No legacy reservation after rejection"), F.Command->IsCommandActive());
	TestNull(TEXT("Rejected melee never reaches BB"), F.Blackboard->GetValueAsObject(TEXT("CurrentMove")));
	TestEqual(TEXT("Rejected melee never activates"), F.Probe->Activations, 0);
	return true;
}

ATTACK_TEST(ReentrantCompletionStartsNewAttack)
{
	FFixture F; if (!F.Init(*this)) return false;

	const auto OldI = F.Submit();
	if (!F.RequireActiveAbility()) return false;

	FGuid NewI;
	const auto Listener = F.Intent->OnIntentResolved.AddLambda([&](const FPokemonIntentSequence& Result)
	{
		if (Result.IntentId == OldI) NewI = F.Submit();
	});

	F.Probe->Ability->Finish();
	F.Intent->OnIntentResolved.Remove(Listener);
	if (!F.RequireActiveAbility()) return false;

	TestTrue(TEXT("Listener accepted new attack"), NewI.IsValid() && NewI != OldI);
	TestEqual(TEXT("New activation occurs once"), F.Probe->Activations, 2);
	TestEqual(TEXT("New intent survives old stack unwind"), F.Intent->GetCurrentSequence().State, EPokemonIntentSequenceState::Running);
	
	TestTrue(TEXT("New ability survives old cleanup"), F.Probe->Ability->IsActive());
	TestEqual(TEXT("New target survives"), F.Command->GetCommandTarget().TargetLocation, F.Target.TargetLocation);
	
	F.Probe->Ability->Finish();
	TestEqual(TEXT("Each intent completed once"), F.IntentResults, 2);
	return true;
}

ATTACK_TEST(DeferredAbilityEnd)
{
	FFixture F; if (!F.Init(*this)) return false;
	if (!F.SubmitRunning()) return false;
	F.Probe->Ability->WithAbilityScopeLock([&]
	{
		F.Probe->Ability->Finish();
		TestEqual(TEXT("Result waits for GAS scope unlock"), F.CommandResults, 0);
	});
	F.AssertResolved(*this, EPokemonIntentSequenceState::Succeeded, TEXT("Missed"));
	return true;
}

ATTACK_TEST(CancellationWaitsForDeferredCleanup)
{
	FFixture F; if (!F.Init(*this)) return false;
	const auto I = F.Submit();
	if (!F.RequireActiveAbility()) return false;

	F.Probe->Ability->WithAbilityScopeLock([&]
	{
		TestFalse(TEXT("Replacement waits for GAS scope unlock"), F.Intent->SubmitMoveToIntent(F.Target.TargetLocation).IsValid());
		TestEqual(TEXT("Rejected replacement preserves parent"), F.Intent->GetCurrentSequence().IntentId, I);
		TestTrue(TEXT("Explicit cancellation accepted"), F.Intent->CancelIntent(I, TEXT("DeferredCancel")));
		TestEqual(TEXT("Command result waits for old tasks"), F.CommandResults, 0);
		TestFalse(TEXT("New attack barred during deferred cancellation"), F.Submit().IsValid());
	});

	F.AssertResolved(*this, EPokemonIntentSequenceState::Interrupted, TEXT("Interrupted"));
	
	if (!F.SubmitRunning()) return false;
	F.Probe->Ability->Finish();

	return true;
}

ATTACK_TEST(HeldForcedCombatStop)
{
	FFixture F;
	if (!F.StartHeldProjectile(*this)) return false;
	auto* Controller = Cast<APokemonAIController>(F.Pokemon->GetController());
	if (!TestNotNull(TEXT("Possessed controller"), Controller)) return false;
	const FGuid First = F.Command->GetActiveTrainerCommandId();
	bool bObserved = false;
	const FDelegateHandle Hook = F.Intent->OnIntentResolved.AddLambda([&](const FPokemonIntentSequence&)
		{
			if (bObserved) return;
			bObserved = true;
			TestFalse(TEXT("Identity gone inside observer"), F.Intent->HasHeldMove());
			F.Command->ClearActiveMove();
			TestFalse(TEXT("Nested clear preserves outer guard"), F.Pokemon->CanAct());
			F.SendMoveEdge(F.Target.TargetLocation, 2, true);
			TestFalse(TEXT("Callback cannot install a hold"), F.Intent->HasHeldMove());
		});

	Controller->EndCombat();
	F.Intent->OnIntentResolved.Remove(Hook);
	TestTrue(TEXT("Observer ran"), bObserved);
	Controller->EndCombat();
	F.SendMoveEdge(F.Target.TargetLocation, 1, false);
	F.CheckForcedStop(TEXT("CombatEnded"));
	TestEqual(TEXT("One charge despite overlapping signals"), F.RemainingPP(), 2);
	TestTrue(TEXT("Stop scope restored"), F.Pokemon->CanAct());
	F.SendMoveEdge(F.Target.TargetLocation, 2, true);
	TestFalse(TEXT("Rejected activation stays spent"), F.Intent->HasHeldMove());
	if (!F.SendMoveEdge(F.Target.TargetLocation, 3, true) || !F.RequireActiveAbility()) return false;
	const FGuid Second = F.Command->GetActiveTrainerCommandId();
	F.SendMoveEdge(F.Target.TargetLocation, 1, false);
	TestTrue(TEXT("Stale release leaves replacement intact"), Second != First && F.Intent->IsHeldMoveCommand(Second));
	F.SendMoveEdge(F.Target.TargetLocation, 3, false);
	TestEqual(TEXT("Only two accepted commands"), F.CommandResults, 2);
	TestEqual(TEXT("Only two debits"), F.RemainingPP(), 1);
	return true;
}

ATTACK_TEST(HeldStopDuringApproach)
{
	FFixture F;
	if (!F.Init(*this, true, true)) return false;
	F.Move->bSupportsHeldCommand = true;
	if (!F.SendMoveEdge(F.Target.TargetLocation, 1, true)
		|| !TestTrue(TEXT("Reserved before GAS"), F.Intent->HasHeldMove() && F.Command->IsCommandActive())) return false;
	if (F.Pokemon && F.Pokemon->Implements<UPokemonCombatInterface>())
	{
		TScriptInterface<IPokemonCombatInterface> Combat = F.Pokemon;
		Combat->DisengageFromCombat();
	}
	else
	{
		TestFalse(TEXT("Pokemon does not implement combat interface"), true);
		return false;
	}
	F.Nav->TickComponent(1.f / 60.f, LEVELTICK_All, nullptr);
	F.SendMoveEdge(F.Target.TargetLocation, 1, false);
	F.CheckForcedStop(TEXT("CombatEnded"));
	TestEqual(TEXT("A late tick cannot launch"), F.Probe->Activations, 0);
	TestEqual(TEXT("Pre-commit stop costs zero"), F.RemainingPP(), 3);
	return true;
}

ATTACK_TEST(HeldIncapacitation)
{
	for (int32 Case = 0; Case < 4; ++Case)
	{
		FFixture F;
		if (!F.StartHeldProjectile(*this)) return false;
		auto* Incap = F.Pokemon->FindComponentByClass<UPokemonIncapacitationComponent>();
		if (!TestNotNull(TEXT("Incapacitation component"), Incap)) return false;
		Incap->InitializePokemonOwner(F.Pokemon);
		switch (Case)
		{
		case 0: Incap->ApplyKnockback(FVector(10.f, 0.f, 15.f), false, false); break;
		case 1: Incap->EnterProneState(); break;
		case 2: Incap->FinalizeFaintedProneState(); break;
		case 3: F.Pokemon->Debug_TestCollapseFaint(); break;
		}
		TestTrue(TEXT("Incapacitation installed"), F.Pokemon->IsIncapacitated());
		if (Case >= 2)
		{
			TestTrue(TEXT("Faint remains prone"), F.Pokemon->IsPokemonFaintedProne());
			TestFalse(TEXT("Return remains manual"), F.Pokemon->IsActorBeingDestroyed());
		}
		F.SendMoveEdge(F.Target.TargetLocation, 2, true);
		F.SendMoveEdge(F.Target.TargetLocation, 1, false);
		F.CheckForcedStop(Case >= 2 ? TEXT("OwnerFainted") : TEXT("OwnerIncapacitated"));
		TestEqual(TEXT("No second commit"), F.RemainingPP(), 2);
	}
	return true;
}

ATTACK_TEST(HeldHardCombatStates)
{
	const auto& Tags = FPokemonCombatGameplayTags::Get();
	for (const FGameplayTag HardStop : { Tags.Combat_State_HitStun, Tags.Combat_State_Launched })
	{
		FFixture F;
		if (!F.StartHeldProjectile(*this)) return false;
		auto* States = F.Pokemon->GetCombatStateComponent();
		if (!TestNotNull(TEXT("Combat states"), States)) return false;
		const FGuid Id = F.Command->GetActiveTrainerCommandId();
		States->SetCombatState(Tags.Combat_State_Attacking, 0.f);
		TestFalse(TEXT("Busy for new actions"), F.Pokemon->CanAct());
		TestTrue(TEXT("Own action keeps hold"), F.Intent->IsHeldMoveCommand(Id));
		States->ClearCombatState(Tags.Combat_State_Attacking);
		States->SetCombatState(HardStop, 1.f);
		States->SetCombatState(HardStop, 2.f);
		F.Command->ClearActiveMove();
		F.CheckForcedStop(HardStop.GetTagName());
		TestTrue(TEXT("Hard stop remains active"), States->HasCombatState(HardStop));
		States->ClearCombatState(HardStop);
		TestTrue(TEXT("Clearing restores eligibility"), F.Pokemon->CanAct());
		TestFalse(TEXT("Clearing never resurrects a hold"), F.Intent->HasHeldMove());
	}
	return true;
}

ATTACK_TEST(HeldCommandAndPossessionExit)
{
	for (int32 Case = 0; Case < 2; ++Case)
	{
		FFixture F;
		if (!F.StartHeldProjectile(*this)) return false;
		if (Case == 0) F.Command->ClearActiveMove();
		else 
		{
			F.Pokemon->GetController()->UnPossess();
			TestNull(TEXT("Unpossessed pawn has no combat target"), 
				IPokemonCombatInterface::Execute_GetCombatTarget(F.Pokemon));
		}
		F.SendMoveEdge(F.Target.TargetLocation, 1, false);
		F.CheckForcedStop(Case == 0 ? TEXT("CommandCleared") : TEXT("PokemonUnpossessed"));
	}
	return true;
}

ATTACK_TEST(HeldMovesetReplacement)
{
	for (int32 Case = 0; Case < 3; ++Case)
	{
		FFixture F;
		if (!F.StartHeldProjectile(*this)) return false;
		auto* Moves = F.Pokemon->GetMovesetComponent();
		UPokemonMoveDataAsset* Replacement = Case == 0 ? F.Move : NewObject<UPokemonMoveDataAsset>(F.Pokemon);

		const FGameplayTag SuppliedTag = Case == 1
			? FGameplayTag::RequestGameplayTag(TEXT("InputTag.2"))
			: F.Move->InputTag;
		Replacement->InputTag = SuppliedTag;
		
		const FDelegateHandle Hook = F.Intent->OnIntentResolved.AddLambda([&](const FPokemonIntentSequence&)
			{
				TestTrue(TEXT("Observer sees original slot"), Moves->CurrentPokemonMoves.Num() == 1 && Moves->CurrentPokemonMoves[0] == F.Move);
				TestEqual(TEXT("Observer sees original debit"), F.RemainingPP(), 2);
				Moves->SetupMoveset({});
				TestEqual(TEXT("Nested rebuild ignored"), F.RemainingPP(), 2);
			});
		if (Case == 2) Moves->SetupMoveset({});
		else Moves->SetupMoveset({ Replacement });
		F.Intent->OnIntentResolved.Remove(Hook);
		F.SendMoveEdge(F.Target.TargetLocation, 1, false);
		F.CheckForcedStop(TEXT("MovesetRebuilt"));
		TestEqual(TEXT("Outer slots installed"), Moves->CurrentPokemonMoves.Num(), Case == 2 ? 0 : 1);
		if (Case != 0) TestNull(TEXT("Old resource record gone"), Moves->FindRuntimeState(F.Move));
		if (Case == 2) continue;
		const auto* Fresh = Moves->FindRuntimeState(Replacement);
		if (!TestNotNull(TEXT("New PP record"), Fresh)) return false;
		TestTrue(TEXT("Direct setup preserves the supplied tag"), Replacement->InputTag == SuppliedTag);
		TestTrue(TEXT("PP record uses the supplied tag"), Fresh->InputTag == SuppliedTag);
		TestEqual(TEXT("Existing rebuild policy starts full"), Fresh->CurrentPowerPoints, Fresh->MaxPowerPoints);
	}
	return true;
}

ATTACK_TEST(HeldSparseLevelRebuild)
{
	FFixture F;
	if (!F.StartHeldProjectile(*this)) return false;
	auto* Moves = F.Pokemon->GetMovesetComponent();
	Moves->SpawnWithDataMoveSet(10, nullptr);
	TestTrue(TEXT("Invalid source leaves hold alone"), F.Intent->HasHeldMove());
	auto* Data = NewObject<UPokemonDataAsset>(F.Pokemon);
	auto* Fresh = NewObject<UPokemonMoveDataAsset>(F.Pokemon);
	const auto AddRow = [Data](int32 Level, UPokemonMoveDataAsset* Move)
		{
			FPokemonMovesetList& Row = Data->PokemonMoveInfo.AddDefaulted_GetRef();
			Row.LevelLearned = Level;
			if (Move) Row.PokemonMovesLearntAtLevel.Add(Move);
		};
	AddRow(12, F.Move);
	AddRow(2, Fresh);
	AddRow(8, nullptr);
	AddRow(8, Fresh);
	Moves->SpawnWithDataMoveSet(10, Data);
	F.CheckForcedStop(TEXT("MovesetRebuilt"));
	TestTrue(TEXT("Only one eligible distinct move"), Moves->CurrentPokemonMoves.Num() == 1 
		&& Moves->CurrentPokemonMoves[0] == Fresh);
	TestNull(TEXT("No stale PP"), Moves->FindRuntimeState(F.Move));
	TestNotNull(TEXT("New PP initialized"), Moves->FindRuntimeState(Fresh));
	TestEqual(TEXT("One PP record for the distinct move"),Moves->MoveRuntimeStates.Num(), 1);
	TestTrue(TEXT("Level selection assigns the first slot"), 
		Fresh->InputTag == FGameplayTag::RequestGameplayTag(TEXT("InputTag.1")));
	return true;
}

ATTACK_TEST(HeldRebuildDuringDispatch)
{
	FFixture F;
	if (!F.PrepareHeldProjectile(*this)) return false;
	const FDelegateHandle Hook = F.ASC->AbilityActivatedCallbacks.AddLambda([&F](UGameplayAbility*)
		{
			F.Pokemon->GetMovesetComponent()->SetupMoveset({ F.Move });
		});
	F.SendMoveEdge(F.Target.TargetLocation, 1, true);
	F.ASC->AbilityActivatedCallbacks.Remove(Hook);
	F.CheckForcedStop(TEXT("MovesetRebuilt"));
	TestEqual(TEXT("Cancelled before ability body"), F.Probe->Activations, 0);
	TestEqual(TEXT("No debit on new data"), F.RemainingPP(), 3);
	return true;
}

ATTACK_TEST(HeldDeferredInterruption)
{
	FFixture F;
	if (!F.StartHeldProjectile(*this)) return false;
	F.Probe->Ability->WithAbilityScopeLock([&]
		{
			F.Pokemon->GetMovesetComponent()->SetupMoveset({ F.Move });
			if (F.Pokemon && F.Pokemon->Implements<UPokemonCombatInterface>())
			{
				TScriptInterface<IPokemonCombatInterface> Combat = F.Pokemon;
				Combat->DisengageFromCombat();
			}
			else
			{
				TestFalse(TEXT("Pokemon does not implement combat interface"), true);
			}
			F.SendMoveEdge(F.Target.TargetLocation, 1, false);
			TestFalse(TEXT("Hold retired immediately"), F.Intent->HasHeldMove());
			TestEqual(TEXT("Parent resolves immediately"), F.IntentResults, 1);
			TestEqual(TEXT("Command waits for unlock"), F.CommandResults, 0);
			TestTrue(TEXT("GAS cleanup pending"), F.Command->IsSequencedExecutionEnding());
			TestFalse(TEXT("Old ability cannot spend from rebuilt PP"), F.Probe->Ability->CommitPokemonMove());
			F.SendMoveEdge(F.Target.TargetLocation, 2, true);
			TestFalse(TEXT("No overlap while ending"), F.Intent->HasHeldMove());
		});
	F.CheckForcedStop(TEXT("MovesetRebuilt"));
	TestEqual(TEXT("Rebuilt pool untouched"), F.RemainingPP(), 3);
	if (!F.SendMoveEdge(F.Target.TargetLocation, 3, true) || !F.RequireActiveAbility()) return false;
	F.SendMoveEdge(F.Target.TargetLocation, 1, false);
	TestTrue(TEXT("Replacement survives late release"), F.Intent->HasHeldMove());
	F.SendMoveEdge(F.Target.TargetLocation, 3, false);
	TestEqual(TEXT("Replacement paid once"), F.RemainingPP(), 2);
	return true;
}

// Held Repeat Tests

// Set a drain rate on a move with repetition disabled. 
// Expect one regular payment, no pulses and no continuing drain.
ATTACK_TEST(HeldRepeatOptIn)
{
	FFixture F;
	if (!F.PrepareHeldProjectile(*this)) return false;
	F.Move->SustainedStaminaCostPerSecond = 8.f;
	if (!F.SendMoveEdge(F.Target.TargetLocation, 1, true) || !F.RequireActiveAbility()) return false;
	F.AdvanceFrames(60);
	TestTrue(TEXT("Original hold remains active"), F.Intent->HasHeldMove());
	TestEqual(TEXT("No pulses without repeat flag"), F.Probe->Pulses.Num(), 0);
	F.SendMoveEdge(F.Target.TargetLocation, 1, false);
	TestEqual(TEXT("Only base stamina"), F.Stamina(), 90.f);
	TestEqual(TEXT("One PP"), F.RemainingPP(), 2);
	return true;
}

// Send a duplicate commit and press. Verify one activation, 
// three attempts, one GUID, matching aim and elapsed cost down to the last partial interval.
ATTACK_TEST(HeldRepeatCadenceAndRelease)
{
	FFixture F;
	if (!F.PrepareRepeater(*this) || !F.PressRepeater()) return false;
	const FGuid CommandId = F.Command->GetActiveTrainerCommandId();
	TestTrue(TEXT("Second commit sees the first payment"), F.Probe->Ability->CommitPokemonMove());
	F.SendMoveEdge(F.Target.TargetLocation, 1, true);
	TestEqual(TEXT("One immediate base cost"), F.Stamina(), 90.f);
	double Elapsed = F.AdvanceFrames(19);
	TestEqual(TEXT("No duplicate initial or early pulse"), F.Probe->Pulses.Num(), 1);
	Elapsed += F.AdvanceFrames(47);
	Elapsed += F.AdvanceFrames(1, 0.007f);
	const auto& Pulses = F.Probe->Pulses;
	if (!TestEqual(TEXT("Initial plus two repeats"), Pulses.Num(), 3)) return false;
	for (int32 I = 0; I < Pulses.Num(); ++I)
	{
		TestEqual(TEXT("Contiguous pulse index"), Pulses[I].Index, I);
		TestEqual(TEXT("Original command"), Pulses[I].CommandId, CommandId);
		TestEqual(TEXT("Resolved aim"), Pulses[I].TargetLocation, F.Target.TargetLocation);
		if (I) TestTrue(TEXT("Minimum spacing"), Pulses[I].Time - Pulses[I - 1].Time >= 0.2499);
	}
	TestEqual(TEXT("One GAS activation"), F.Probe->Activations, 1);
	F.SendMoveEdge(F.Target.TargetLocation, 1, false);
	F.SendMoveEdge(F.Target.TargetLocation, 1, false);
	F.CheckForcedStop(TEXT("InputEnded"));
	TestEqual(TEXT("Only the initial PP"), F.RemainingPP(), 2);
	const float Final = F.Stamina();
	TestTrue(TEXT("Includes the partial interval at release"),
		FMath::IsNearlyEqual(static_cast<double>(Final), 90.0 - 8.0 * Elapsed, 0.002));
	F.AdvanceFrames(40);
	TestEqual(TEXT("No late callback"), Pulses.Num(), 3);
	TestEqual(TEXT("No drain after release"), F.Stamina(), Final);
	return true;
}

// Advance through multiple due intervals in one world tick.
// Expect a single additional emission and an elapsed-time charge.
ATTACK_TEST(HeldRepeatHitch)
{
	FFixture F;
	if (!F.PrepareRepeater(*this)) return false;
	F.Move->HeldPulseInterval = 0.1f;
	if (!F.PressRepeater()) return false;
	const double Warmup = F.AdvanceFrames(1);
	const double Hitch = F.AdvanceFrames(1, 0.375f);
	TestTrue(TEXT("Hitch crossed multiple intervals"), Hitch > 0.2);
	TestEqual(TEXT("One new pulse during the hitch"), F.Probe->Pulses.Num(), 2);
	F.SendMoveEdge(F.Target.TargetLocation, 1, false);
	TestTrue(TEXT("Hitch paid once by elapsed time"),
		FMath::IsNearlyEqual(static_cast<double>(F.Stamina()), 90.0 - 8.0 * (Warmup + Hitch), 0.002));
	return true;
}

// Reject invalid spacing and a foreign regeneration token before either resource is spent.
// Then permit a clean retry.
ATTACK_TEST(HeldRepeatAdmission)
{
	FFixture F;
	if (!F.PrepareRepeater(*this)) return false;
	F.Move->HeldPulseInterval = 0.f;
	F.SendMoveEdge(F.Target.TargetLocation, 1, true);
	TestFalse(TEXT("Invalid interval leaves no reservation"), F.Command->IsCommandActive() || F.Intent->HasHeldMove());
	F.Move->HeldPulseInterval = 0.25f;
	auto* Stamina = F.Pokemon->GetStaminaComponent();
	const FGuid Token = Stamina->BeginSustainedSpending(F.Probe);
	if (!TestTrue(TEXT("Another spender owns the lease"), Token.IsValid())) return false;
	F.SendMoveEdge(F.Target.TargetLocation, 2, true);
	TestTrue(TEXT("Original lease preserved"), Stamina->IsSustainedSpending(Token));
	Stamina->EndSustainedSpending(Token);
	TestFalse(TEXT("Busy lease leaves no reservation"), F.Command->IsCommandActive() || F.Intent->HasHeldMove());
	TestEqual(TEXT("Neither attempt emitted"), F.Probe->Pulses.Num(), 0);
	TestEqual(TEXT("No PP billed"), F.RemainingPP(), 3);
	TestEqual(TEXT("No stamina billed"), F.Stamina(), 100.f);
	if (!F.PressRepeater(3)) return false;
	F.SendMoveEdge(F.Target.TargetLocation, 3, false);
	return true;
}

// End at the half-second deadline ahead of a coincident pulse. 
// Leave 86 stamina and one completed parent.
ATTACK_TEST(HeldRepeatDeadline)
{
	FFixture F;
	if (!F.PrepareRepeater(*this)) return false;
	F.Move->HeldMaxDuration = 0.5f;
	if (!F.PressRepeater()) return false;
	F.AdvanceFrames(75);
	TestEqual(TEXT("No emission at the deadline"), F.Probe->Pulses.Num(), 2);
	TestEqual(TEXT("Natural command end"), F.LastCommandOutcome, EPokemonAttackExecutionOutcome::Completed);
	TestEqual(TEXT("Parent completed"), F.LastResult.State, EPokemonIntentSequenceState::Succeeded);
	TestTrue(TEXT("Cost capped at duration"), FMath::IsNearlyEqual(F.Stamina(), 86.f, 0.002f));
	F.SendMoveEdge(F.Target.TargetLocation, 1, false);
	TestEqual(TEXT("Late release is inert"), F.IntentResults, 1);
	return true;
}

// Consume the last PP, modify the live data asset and verify that the existing activation retains its
// captured rate and spacing. Reject a new press with no PP.
ATTACK_TEST(HeldRepeatLastPP)
{
	FFixture F;
	if (!F.PrepareRepeater(*this)) return false;
	auto* Moves = F.Pokemon->GetMovesetComponent();
	if (!TestTrue(TEXT("Arrange the final PP"), Moves->ConsumePowerPoint(F.Move)
		&& Moves->ConsumePowerPoint(F.Move) && F.RemainingPP() == 1)) return false;

	if (!F.PressRepeater()) return false;
	TestEqual(TEXT("The press used the last PP"), F.RemainingPP(), 0);
	F.Move->HeldPulseInterval = 1.f;
	F.Move->SustainedStaminaCostPerSecond = 20.f;
	const double Elapsed = F.AdvanceFrames(38);
	TestEqual(TEXT("Paid hold retains its original interval"), F.Probe->Pulses.Num(), 2);
	F.SendMoveEdge(F.Target.TargetLocation, 1, false);
	TestTrue(TEXT("Paid hold retains its original rate"),
		FMath::IsNearlyEqual(static_cast<double>(F.Stamina()), 90.0 - 8.0 * Elapsed, 0.002));
	const float Balance = F.Stamina();
	F.SendMoveEdge(F.Target.TargetLocation, 2, true);
	TestFalse(TEXT("A new press needs PP"), F.Intent->HasHeldMove());
	TestEqual(TEXT("Only one activation"), F.Probe->Activations, 1);
	TestEqual(TEXT("Rejected press costs nothing"), F.Stamina(), Balance);
	return true;
}

// Refill to 70 from inside a stamina listener. The old command must finish and
// leave the entire refill untouched.
ATTACK_TEST(HeldRepeatRefillDuringExhaustion)
{
	FFixture F;
	if (!F.PrepareRepeater(*this)) return false;
	const auto Attribute = UPokemonBaseAttributeSet::GetStaminaAttribute();
	F.ASC->SetNumericAttributeBase(Attribute, 11.f);
	if (!F.PressRepeater()) return false;

	bool bRefilled = false;
	auto& Changed = F.ASC->GetGameplayAttributeValueChangeDelegate(Attribute);
	const FDelegateHandle Hook = Changed.AddLambda([&](const FOnAttributeChangeData& Data)
		{
			if (!bRefilled && Data.NewValue <= KINDA_SMALL_NUMBER)
			{
				bRefilled = true;
				F.ASC->SetNumericAttributeBase(Attribute, 70.f);
			}
		});
	F.AdvanceFrames(40);
	Changed.Remove(Hook);
	TestTrue(TEXT("The empty callback ran"), bRefilled);
	TestTrue(TEXT("No remaining debt carried into the refill"), FMath::IsNearlyEqual(F.Stamina(), 70.f, 0.002f));
	TestEqual(TEXT("Refill cannot rescue an exhausted hold"), F.Probe->Pulses.Num(), 1);
	TestFalse(TEXT("No stale hold"), F.Intent->HasHeldMove());
	TestEqual(TEXT("One completion"), F.CommandResults, 1);
	return true;
}

// Recall before the first scheduled debit. Party storage must include the 
// fractional charge made by EndAbility, even if a callback requests recall again.
ATTACK_TEST(HeldRepeatRecallSettlement)
{
	FFixture F;
	if (!F.PrepareRepeater(*this) || !F.PressRepeater()) return false;

	auto* State = F.TestWorld.GetTestWorld()->SpawnActor<ATrainerPlayerState>();
	auto* CachedState = FindFProperty<FObjectProperty>(F.TrainerPawn->GetClass(), TEXT("TrainerPlayerState"));
	auto* Party = FindFProperty<FArrayProperty>(ATrainerPlayerState::StaticClass(), TEXT("CurrentPartyInfo"));
	auto* Recall = F.TrainerPawn->FindFunction(TEXT("ServerRequestReturnCurrentPokemon"));

	if (!TestNotNull(TEXT("Trainer state"), State) || !TestNotNull(TEXT("Cached state"), CachedState)
		|| !TestNotNull(TEXT("Party array"), Party) || !TestNotNull(TEXT("Return RPC"), Recall)) return false;

	// Seed one slot without requiring a species data asset or UI for this native pawn.
	CachedState->SetObjectPropertyValue_InContainer(F.TrainerPawn, State);
	FScriptArrayHelper Slots(Party, Party->ContainerPtrToValuePtr<void>(State));
	Slots.AddValue();
	State->PokemonIsOut(F.Pokemon);

	const double Elapsed = F.AdvanceFrames(2, 0.01f);
	if (!TestTrue(TEXT("Between payments"), Elapsed > 0.0 && Elapsed < 0.05)
		|| !TestEqual(TEXT("Only base paid before recall"), F.Stamina(), 90.f)) return false;

	bool bNested = false;

	const auto Hook = F.Intent->OnIntentResolved.AddLambda([&](const FPokemonIntentSequence&)
	{
		if (bNested) return;
		bNested = true;
		F.TrainerPawn->ProcessEvent(Recall, nullptr);
		TestTrue(TEXT("Only outer recall may save"), State->GetCurrentPokemonInfo().PartyMode == EPartyStatus::EPS_Out);
	});
	F.TrainerPawn->ProcessEvent(Recall, nullptr);
	F.Intent->OnIntentResolved.Remove(Hook);
	TestTrue(TEXT("Nested recall attempted"), bNested);
	F.CheckForcedStop(TEXT("PokemonChanged"));
	const auto Saved = State->GetCurrentPokemonInfo();
	TestTrue(TEXT("Member returned"), Saved.PartyMode == EPartyStatus::EPS_Ready);
	const float Balance = Saved.GetStoredAttributeValue(FGameplayTag::RequestGameplayTag(TEXT("Attributes.Vital.Stamina")));
	const float Expected = 90.f - 8.f * static_cast<float>(Elapsed);
	TestTrue(TEXT("Party includes final debit"), FMath::IsNearlyEqual(Balance, Expected, 0.002f));
	TestTrue(TEXT("Actor and party agree"), FMath::IsNearlyEqual(Balance, F.Stamina(), 0.002f));
	TestEqual(TEXT("Recall emits no extra pulse"), F.Probe->Pulses.Num(), 1);
	return true;
}

// Start at 12 stamina. The last 2 disappear by the second opportunity. 
// Confirm that regeneration resumes without reactivation and a new press works.
ATTACK_TEST(HeldRepeatExhaustion)
{
	FFixture F;
	if (!F.PrepareRepeater(*this)) return false;
	F.ASC->SetNumericAttributeBase(UPokemonBaseAttributeSet::GetStaminaAttribute(), 12.f);
	if (!F.PressRepeater()) return false;
	F.AdvanceFrames(50);
	TestTrue(TEXT("Two stamina drained after base cost"), FMath::IsNearlyZero(F.Stamina(), 0.002f));
	TestEqual(TEXT("Exhaustion takes priority over pulse one"), F.Probe->Pulses.Num(), 1);
	TestEqual(TEXT("Exhaustion completes the command"), F.LastCommandOutcome, EPokemonAttackExecutionOutcome::Completed);
	TestFalse(TEXT("Hold retired"), F.Intent->HasHeldMove());
	F.AdvanceFrames(150, 0.02f);
	TestTrue(TEXT("Lease released and regeneration resumed"), F.Stamina() > 10.f);
	TestEqual(TEXT("Regeneration cannot auto-fire"), F.Probe->Pulses.Num(), 1);
	TestEqual(TEXT("No automatic reactivation"), F.Probe->Activations, 1);
	F.SendMoveEdge(F.Target.TargetLocation, 1, false);
	if (!F.PressRepeater(2)) return false;
	TestEqual(TEXT("A fresh press pays a fresh PP"), F.RemainingPP(), 1);
	F.SendMoveEdge(F.Target.TargetLocation, 2, false);
	return true;
}

// Release inside the attribute callback. There must be one charge, 
// no recursive debit and no later pulse.
ATTACK_TEST(HeldRepeatReleaseDuringSpend)
{
	FFixture F;
	if (!F.PrepareRepeater(*this) || !F.PressRepeater()) return false;
	auto& Changed = F.ASC->GetGameplayAttributeValueChangeDelegate(UPokemonBaseAttributeSet::GetStaminaAttribute());
	int32 Charges = 0;
	const FDelegateHandle Hook = Changed.AddLambda([&](const FOnAttributeChangeData& Data)
		{
			if (Data.NewValue < Data.OldValue && ++Charges == 1) F.SendMoveEdge(F.Target.TargetLocation, 1, false);
		});
	F.AdvanceFrames(60);
	Changed.Remove(Hook);
	TestEqual(TEXT("Release did not bill recursively"), Charges, 1);
	TestEqual(TEXT("Spend callback prevented later emission"), F.Probe->Pulses.Num(), 1);
	F.CheckForcedStop(TEXT("InputEnded"));
	return true;
}

// Rebuild the moveset under a GAS scope lock. Verify that the old hold 
// does no work while deferred and the replacement is safe from the previous release.
ATTACK_TEST(HeldRepeatDeferredStop)
{
	FFixture F;
	if (!F.PrepareRepeater(*this) || !F.PressRepeater()) return false;
	const FGuid Old = F.Command->GetActiveTrainerCommandId();
	F.Probe->Ability->WithAbilityScopeLock([&]
		{
			F.Pokemon->GetMovesetComponent()->SetupMoveset({ F.Move });
			const float Balance = F.Stamina();
			F.AdvanceFrames(40);
			TestEqual(TEXT("No pulses while GAS end waits"), F.Probe->Pulses.Num(), 1);
			TestEqual(TEXT("No stale charges"), F.Stamina(), Balance);
		});
	F.CheckForcedStop(TEXT("MovesetRebuilt"));
	if (!F.PressRepeater(2)) return false;
	const FGuid NewId = F.Command->GetActiveTrainerCommandId();
	F.SendMoveEdge(F.Target.TargetLocation, 1, false);
	F.AdvanceFrames(35);
	TestTrue(TEXT("New command owns the next pulse"), Old != NewId && F.Probe->Pulses.Last().CommandId == NewId);
	TestEqual(TEXT("Only replacement repeats"), F.Probe->Pulses.Num(), 3);
	TestEqual(TEXT("Replacement paid once from rebuilt pool"), F.RemainingPP(), 2);
	F.SendMoveEdge(F.Target.TargetLocation, 2, false);
	return true;
}

// Reject a pulse, clear the target and replace the target with another valid point in 
// separate runs. Each must fail once with no further PP cost.
ATTACK_TEST(HeldRepeatExecutionFailure)
{
	for (int32 Scenario = 0; Scenario < 3; ++Scenario)
	{
		FFixture F;
		if (!F.PrepareRepeater(*this) || !F.PressRepeater()) return false;
		if (Scenario == 0) F.Probe->RejectPulse = 1;
		else if (Scenario == 1) F.Command->ClearCommandTarget();
		else
		{
			auto Replacement = F.Command->GetCommandTarget();
			Replacement.TargetLocation.X += 100.f;
			F.Command->SetCommandTarget(Replacement);
		}
		F.AdvanceFrames(75);
		TestEqual(TEXT("Only valid attempts reach the callback"), F.Probe->Pulses.Num(), Scenario == 0 ? 2 : 1);
		TestFalse(TEXT("Failed execution releases hold"), F.Intent->HasHeldMove() || F.Command->IsCommandActive());
		TestEqual(TEXT("Failure reaches the parent"), F.LastResult.State, EPokemonIntentSequenceState::Failed);
		TestEqual(TEXT("One command result"), F.CommandResults, 1);
		TestEqual(TEXT("One parent result"), F.IntentResults, 1);
		TestEqual(TEXT("No second PP on failure"), F.RemainingPP(), 2);
	}
	return true;
}

namespace PokemonAttackTests
{
	// A fixed world aim beyond a live pawn exercises collision and the real GAS damage path.
	struct FHeldBeamFixture : FFixture
	{
		APokemonJumpAutomationPawn* Defender = nullptr;

		bool PrepareBeam(FAutomationTestBase& Test)
		{
			if (!PrepareRepeater(Test)) return false;
			Move->HeldBeam.bEnabled = true;
			Move->HeldBeam.PowerPerSecond = 20.f;
			Move->HeldBeam.Range = 1200.f;
			Move->HeldBeam.ExhaustionRecovery = 0.6f;

			Pokemon->PokemonDataAsset = NewObject<UPokemonDataAsset>(Pokemon);
			Pokemon->GetCharacterMovement()->SetComponentTickEnabled(false);
			ASC->SetNumericAttributeBase(UPokemonBaseAttributeSet::GetSpecialAttackAttribute(), 60.f);
			Target.TargetLocation = Pokemon->GetActorLocation() + FVector(650.f, 0.f, 0.f);
			Defender = SpawnDefender();
			return PrepareDefender(Defender, FVector(450.f, 0.f, 0.f));
		}

		bool PrepareDefender(APokemonJumpAutomationPawn* Other, FVector Offset)
		{
			if (!TestContext->TestNotNull(TEXT("Beam defender"), Other)) return false;
			Other->PokemonDataAsset = NewObject<UPokemonDataAsset>(Other);
			Other->SetIsCaught(false);
			Other->GetCharacterMovement()->SetComponentTickEnabled(false);
			Other->SetActorLocation(Pokemon->GetActorLocation() + Offset, false, nullptr, ETeleportType::TeleportPhysics);
			Other->SetActorEnableCollision(true);
			auto* Capsule = Other->GetCapsuleComponent();
			Capsule->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
			Capsule->SetCollisionObjectType(ECC_Pawn);
			Capsule->SetCollisionResponseToAllChannels(ECR_Block);
			Capsule->SetCollisionResponseToChannel(ECC_Visibility, ECR_Ignore);
			auto* OtherASC = Other->GetPokemonASC();
			if (!TestContext->TestNotNull(TEXT("Defender ASC"), OtherASC)) return false;
			OtherASC->InitAbilityActorInfo(Other, Other);
			OtherASC->SetNumericAttributeBase(UPokemonBaseAttributeSet::GetMaxHealthAttribute(), 100.f);
			OtherASC->SetNumericAttributeBase(UPokemonBaseAttributeSet::GetHealthAttribute(), 100.f);
			OtherASC->SetNumericAttributeBase(UPokemonBaseAttributeSet::GetSpecialDefenseAttribute(), 30.f);
			const auto* Field = Other->GetFieldPresenceComponent();
			return TestContext->TestTrue(TEXT("Defender on field"), IsValid(Field) && !Field->IsPreparedForFieldRemoval())
				&& TestContext->TestTrue(TEXT("Defender ASC bound"), OtherASC->GetAvatarActor() == Other && LossOn(Other) == 0.f)
				&& TestContext->TestTrue(TEXT("Live wild defender"), Other->GetPokemonStatus() == EPokemonStatus::EPS_Wild
					&& !Other->HasTrainer() && !Other->GetIsCaught() && !Other->IsFainted()
					&& Other->CanBeCombatTargeted());
		}

		bool SendBeamPress()
		{
			// Configure this activation alone. Other tests share the native ranged ability class.
			const FDelegateHandle Hook = ASC->AbilityActivatedCallbacks.AddLambda([](UGameplayAbility* Activated)
				{
					if (auto* Beam = Cast<UPokemonRangedAutomationAbility>(Activated))
					{
						Beam->MoveTypeTag = FGameplayTag::RequestGameplayTag(TEXT("PokemonMoves.MoveType.Special"));
						Beam->MoveElementalType = EElementalType::EET_None;
					}
				});
			const bool bSent = SendMoveEdge(Target.TargetLocation, 1, true);
			ASC->AbilityActivatedCallbacks.Remove(Hook);
			return bSent;
		}

		bool PressBeam()
		{
			return SendBeamPress() && RequireActiveAbility()
				&& TestContext->TestTrue(TEXT("Paid beam"), Probe->bCommitSucceeded && Intent->HasHeldMove());
		}

		int32 VisualCount()
		{
			int32 Count = 0;
			for (TActorIterator<APokemonHeldBeamVisual> It(TestWorld.GetTestWorld()); It; ++It)
			{
				if (It->GetOwner() == Pokemon && !It->IsActorBeingDestroyed()) ++Count;
			}
			return Count;
		}

		static float LossOn(APokemonJumpAutomationPawn* Other)
		{
			return 100.f - Other->GetPokemonASC()->GetNumericAttribute(UPokemonBaseAttributeSet::GetHealthAttribute());
		}

		float Loss() const { return LossOn(Defender); }

		float ExpectedLoss(double Seconds) const
		{
			// Neutral, 20 power/s, 60 Special Attack, 30 Special Defense.
			const int32 Level = static_cast<IPokemonCombatInterface*>(Pokemon)->GetPokemonLevel();
			return static_cast<float>(Seconds * (160.0 + 15.0 * Level) / 20.0);
		}
	};
}

ATTACK_TEST(HeldBeamExposure)
{
	FPokemonHeldExposure Exposure;
	TestEqual(TEXT("First contact interval"), Exposure.TakeSlice(0.25, true), 0.25);
	TestEqual(TEXT("Duplicate sample"), Exposure.TakeSlice(0.25, true), 0.0);
	TestEqual(TEXT("Changed contact forfeits the interval"), Exposure.TakeSlice(0.50, false), 0.0);
	TestEqual(TEXT("An older sample cannot rewind time"), Exposure.TakeSlice(0.375, true), 0.0);
	TestEqual(TEXT("Only new continuous time counts"), Exposure.TakeSlice(0.625, true), 0.125);
	return true;
}

ATTACK_TEST(HeldBeamInvalidSettings)
{
	FHeldBeamFixture F;
	if (!F.PrepareBeam(*this)) return false;
	F.Move->HeldBeam.Range = 0.f;
	if (!F.SendBeamPress()) return false;
	TestEqual(TEXT("Validation reached the beam ability"), F.Probe->Activations, 1);
	TestFalse(TEXT("No commitment"), F.Probe->bCommitSucceeded);
	TestFalse(TEXT("Rejected before starting"), F.Intent->HasHeldMove() || F.Command->IsCommandActive());
	TestEqual(TEXT("Invalid beam spends no PP"), F.RemainingPP(), 3);
	TestEqual(TEXT("Invalid beam spends no stamina"), F.Stamina(), 100.f);
	TestEqual(TEXT("No rejected beam visual"), F.VisualCount(), 0);
	return true;
}

ATTACK_TEST(HeldBeamReleaseAndInterruption)
{
	for (bool bRelease : { true, false })
	{
		FHeldBeamFixture F;
		if (!F.PrepareBeam(*this) || !F.PressBeam()) return false;
		const double Elapsed = F.AdvanceFrames(2);
		TestEqual(TEXT("One visual per live command"), F.VisualCount(), 1);
		TestEqual(TEXT("No free damage before first payment"), F.Loss(), 0.f);
		if (bRelease) F.SendMoveEdge(F.Target.TargetLocation, 1, false);
		else F.Intent->RevokeHeldMove(TEXT("CombatEnded"));
		F.SendMoveEdge(F.Target.TargetLocation, 1, false);
		F.CheckForcedStop(bRelease ? TEXT("InputEnded") : TEXT("CombatEnded"));
		TestTrue(TEXT("Both endings settle stamina"), FMath::IsNearlyEqual(
			static_cast<double>(F.Stamina()), 90.0 - 8.0 * Elapsed, 0.002));
		const float Expected = bRelease ? F.ExpectedLoss(Elapsed) : 0.f;
		TestTrue(TEXT("Only the matching input end pays fractional damage"), FMath::IsNearlyEqual(F.Loss(), Expected, 0.002f));
		F.AdvanceFrames(40);
		TestEqual(TEXT("Visual retired on release or combat exit"), F.VisualCount(), 0);
		TestTrue(TEXT("No damage after retirement"), FMath::IsNearlyEqual(F.Loss(), Expected, 0.002f));
		TestEqual(TEXT("Only the initial PP"), F.RemainingPP(), 2);
	}
	return true;
}

ATTACK_TEST(HeldBeamDeadline)
{
	FHeldBeamFixture F;
	if (!F.PrepareBeam(*this)) return false;
	F.Move->HeldMaxDuration = 0.5f;
	if (!F.PressBeam()) return false;
	F.AdvanceFrames(1);
	F.AdvanceFrames(1, 0.375f);
	F.AdvanceFrames(35);
	TestEqual(TEXT("No visual left after the cap"), F.VisualCount(), 0);
	TestEqual(TEXT("No nonfatal launch during a beam"), F.Defender->LaunchCalls, 0);
	TestEqual(TEXT("Beam bypasses Blueprint pulses"), F.Probe->Pulses.Num(), 0);
	TestTrue(TEXT("Deadline caps damage across a hitch"), FMath::IsNearlyEqual(F.Loss(), F.ExpectedLoss(0.5), 0.002f));
	TestTrue(TEXT("Deadline caps the debit"), FMath::IsNearlyEqual(F.Stamina(), 86.f, 0.002f));
	TestEqual(TEXT("One natural completion"), F.CommandResults, 1);
	TestEqual(TEXT("Completed"), F.LastCommandOutcome, EPokemonAttackExecutionOutcome::Completed);
	return true;
}

ATTACK_TEST(HeldBeamOcclusion)
{
	FHeldBeamFixture F;
	if (!F.PrepareBeam(*this)) return false;
	AActor* Wall = F.TestWorld.GetTestWorld()->SpawnActor<AActor>();
	if (!TestNotNull(TEXT("Test wall"), Wall)) return false;
	auto* Box = NewObject<UBoxComponent>(Wall);
	Wall->SetRootComponent(Box);
	Box->SetBoxExtent(FVector(15.f, 150.f, 150.f));
	Box->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	Box->SetCollisionObjectType(ECC_WorldStatic);
	Box->SetCollisionResponseToAllChannels(ECR_Block);
	Box->SetWorldLocation(F.Pokemon->GetActorLocation() + FVector(225.f, 0.f, 0.f));
	Box->RegisterComponent();
	if (!F.PressBeam()) return false;
	F.AdvanceFrames(30);
	TestEqual(TEXT("Wall blocks damage"), F.Loss(), 0.f);
	TestTrue(TEXT("Obstructed beam still costs stamina"), F.Stamina() < 90.f);
	Box->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	const double ClearTime = F.AdvanceFrames(36);
	const float ClearLoss = F.Loss();
	TestTrue(TEXT("New contact cannot recover blocked time"), ClearLoss > 0.f && ClearLoss <= F.ExpectedLoss(ClearTime) + 0.002f);

	// The pawn is at 450 and the aim point is at 650. Both traces not hit.
	Box->SetWorldLocation(F.Pokemon->GetActorLocation() + FVector(575.f, 0.f, 0.f));
	Box->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	FHitResult WallHit;
	const FCollisionQueryParams Query(SCENE_QUERY_STAT(HeldBeamOcclusion), false, F.Pokemon);
	TestTrue(TEXT("Visibility sees the wall behind the defender"),
		F.TestWorld.GetTestWorld()->LineTraceSingleByChannel(WallHit, F.Pokemon->GetActorLocation(),
			F.Target.TargetLocation, ECC_Visibility, Query) && WallHit.GetActor() == Wall);
	const double RearWallTime = F.AdvanceFrames(30);
	TestTrue(TEXT("A wall behind the nearer pawn does not stop damage"), F.Loss() > ClearLoss);
	F.SendMoveEdge(F.Target.TargetLocation, 1, false);
	F.CheckForcedStop(TEXT("InputEnded"));
	TestTrue(TEXT("Wall changes do not bank any damage"), F.Loss() <= F.ExpectedLoss(ClearTime + RearWallTime) + 0.002f);
	return true;
}

ATTACK_TEST(HeldBeamRangeAndAlly)
{
	for (bool bAlly : { true, false })
	{
		FHeldBeamFixture F;
		if (!F.PrepareBeam(*this)) return false;
		if (!bAlly) F.Move->HeldBeam.Range = 200.f;
		if (!F.PressBeam()) return false;
		if (bAlly)
		{
			// Ownership changes after the initial contact, before the first paid sample.
			F.Defender->SetPokemonTrainer(F.TrainerPawn);
			TestTrue(TEXT("Both pawns share a trainer"), F.Defender->HasTrainer());
		}
		F.AdvanceFrames(30);
		F.SendMoveEdge(F.Target.TargetLocation, 1, false);
		F.CheckForcedStop(TEXT("InputEnded"));
		TestEqual(bAlly ? TEXT("New ally protected") : TEXT("Distant defender beyond beam range"), F.Loss(), 0.f);
		TestTrue(TEXT("Misses still cost stamina"), F.Stamina() < 90.f);
	}
	return true;
}

ATTACK_TEST(HeldBeamExhaustion)
{
	FHeldBeamFixture F;
	if (!F.PrepareBeam(*this)) return false;
	F.ASC->SetNumericAttributeBase(UPokemonBaseAttributeSet::GetStaminaAttribute(), 12.f);
	if (!F.PressBeam()) return false;
	F.AdvanceFrames(40);
	TestEqual(TEXT("Visual retired on exhaustion"), F.VisualCount(), 0);
	TestTrue(TEXT("Only 0.25 seconds affordable"), FMath::IsNearlyEqual(F.Loss(), F.ExpectedLoss(0.25), 0.002f));
	TestTrue(TEXT("Stamina empty"), FMath::IsNearlyZero(F.Stamina(), 0.002f));
	TestEqual(TEXT("Natural exhaustion"), F.LastCommandOutcome, EPokemonAttackExecutionOutcome::Completed);
	auto* States = F.Pokemon->GetCombatStateComponent();
	if (!TestNotNull(TEXT("Combat states"), States)) return false;
	const FGameplayTag Recovery = FPokemonCombatGameplayTags::Get().Combat_State_Recovering;
	TestTrue(TEXT("Exhaustion leaves recovery active"), States->GetCombatStateRemainingTime(Recovery) > 0.f);
	F.AdvanceFrames(70);
	TestFalse(TEXT("Recovery expires"), States->HasCombatState(Recovery));
	return true;
}

ATTACK_TEST(HeldBeamReleaseDuringDamage)
{
	FHeldBeamFixture F;
	if (!F.PrepareBeam(*this) || !F.PressBeam()) return false;
	auto& Changed = F.Defender->GetPokemonASC()->GetGameplayAttributeValueChangeDelegate(UPokemonBaseAttributeSet::GetHealthAttribute());
	int32 Changes = 0;
	const FDelegateHandle Hook = Changed.AddLambda([&](const FOnAttributeChangeData& Data)
		{
			if (Data.NewValue < Data.OldValue && ++Changes == 1) F.SendMoveEdge(F.Target.TargetLocation, 1, false);
		});
	F.AdvanceFrames(60);
	Changed.Remove(Hook);
	F.CheckForcedStop(TEXT("InputEnded"));
	TestEqual(TEXT("Outer sample cannot recreate the visual"), F.VisualCount(), 0);
	TestEqual(TEXT("Release cannot apply the same slice twice"), Changes, 1);
	TestTrue(TEXT("Single debit matches damage"), FMath::IsNearlyEqual(F.Loss(), F.ExpectedLoss((90.0 - F.Stamina()) / 8.0), 0.002f));
	return true;
}

namespace PokemonAttackTests
{
	struct FHeldAimFixture : FHeldBeamFixture
	{
		FGuid Id;

		bool Start(FAutomationTestBase& Test, bool bAllow = true)
		{
			if (!PrepareBeam(Test)) return false;
			// Keep pulse deadlines away from the between-sample release check.
			Move->HeldPulseInterval = 0.75f;
			Move->HeldBeam.bAllowTrainerAim = bAllow;
			if (!PressBeam()) return false;
			Id = Command->GetActiveTrainerCommandId();

			// Keep the trainer behind the caster and the controller facing +X.
			auto* Movement = TrainerPawn->FindComponentByClass<UCharacterMovementComponent>();
			auto* Controller = TrainerPawn->GetController();
			if (!Test.TestNotNull(TEXT("Trainer movement"), Movement)
				|| !Test.TestNotNull(TEXT("Trainer controller"), Controller)) return false;
			Movement->SetComponentTickEnabled(false);
			TrainerPawn->SetActorLocationAndRotation(Pokemon->GetActorLocation() - FVector(200.f, 0.f, 0.f),
				FRotator::ZeroRotator, false, nullptr, ETeleportType::TeleportPhysics);
			Controller->SetControlRotation(FRotator::ZeroRotator);
			return true;
		}

		// Invoke the same server entry points as a trainer. No local viewport or network driver required.
		bool Send(int32 Revision, bool bReset = false, int64 Activation = 1, int32 Slot = 0,
			FVector Direction = FVector(1., 1., 0.).GetSafeNormal(), FVector Offset = FVector::ZeroVector)
		{
			UFunction* Rpc = TrainerPawn->FindFunction(bReset ? TEXT("ServerResetHeldAim") : TEXT("ServerUpdateHeldAim"));
			if (!TestContext->TestNotNull(TEXT("Held aim trainer RPC"), Rpc)) return false;

			if (!bReset)
			{ 
				// Local ProcessEvent bypasses network serialization. Asize check alone
				// cannot tell two equal-size vector serializers apart.
				const auto* DirectionProp = FindFProperty<FStructProperty>(Rpc, TEXT("ViewDirection"));
				const auto* OffsetProp = FindFProperty<FStructProperty>(Rpc, TEXT("ViewOffset"));
				if (!TestContext->TestTrue(TEXT("Held aim RPC uses a network normal for direction"),
					DirectionProp && DirectionProp->Struct
					&& DirectionProp->Struct->GetFName() == FName(TEXT("Vector_NetQuantizeNormal")))
					|| !TestContext->TestTrue(TEXT("Held aim RPC preserves tenths for the view offset"),
						OffsetProp && OffsetProp->Struct
						&& OffsetProp->Struct->GetFName() == FName(TEXT("Vector_NetQuantize10"))))
				{
					return false;
				}
			}
			FStructOnScope Params(Rpc);
			uint8* Data = Params.GetStructMemory();
			auto* ActorProp = FindFProperty<FObjectProperty>(Rpc, TEXT("ExpectedPokemon"));
			auto* SlotProp = FindFProperty<FIntProperty>(Rpc, TEXT("MoveIndex"));
			auto* ActivationProp = FindFProperty<FInt64Property>(Rpc, TEXT("Activation"));
			auto* RevisionProp = FindFProperty<FIntProperty>(Rpc, TEXT("Revision"));
			const auto SetStruct = [Rpc, Data](FName Name, const auto& Value)
				{
					const auto* Prop = FindFProperty<FStructProperty>(Rpc, Name);
					if (!Prop || !Prop->Struct || Prop->Struct->GetStructureSize() != static_cast<int32>(sizeof(Value))) return false;
					Prop->CopyCompleteValue(Prop->ContainerPtrToValuePtr<void>(Data), &Value);
					return true;
				};
			if (!TestContext->TestTrue(TEXT("Held aim parameters"),
				Data && ActorProp && SlotProp && ActivationProp && RevisionProp && SetStruct(TEXT("CommandId"), Id)
				&& (bReset || (SetStruct(TEXT("ViewDirection"), FVector_NetQuantizeNormal(Direction))
					&& SetStruct(TEXT("ViewOffset"), FVector_NetQuantize10(Offset)))))) return false;

			ActorProp->SetObjectPropertyValue_InContainer(Data, Pokemon);
			SlotProp->SetPropertyValue_InContainer(Data, Slot);
			ActivationProp->SetPropertyValue_InContainer(Data, Activation);
			RevisionProp->SetPropertyValue_InContainer(Data, Revision);
			TrainerPawn->ProcessEvent(Rpc, Data);
			return true;
		}

		void Release()
		{
			SendMoveEdge(Target.TargetLocation, 1, false);
			CheckForcedStop(TEXT("InputEnded"));
			TestContext->TestEqual(TEXT("No extra activation"), Probe->Activations, 1);
			TestContext->TestEqual(TEXT("No second PP debit"), RemainingPP(), 2);
			TestContext->TestEqual(TEXT("Visual retired"), VisualCount(), 0);
		}
	};
}

ATTACK_TEST(HeldAimRate)
{
	FPokemonHeldAim Aim;
	const FVector Point(450.f, 450.f, 0.f);
	const FVector Forward = FVector::ForwardVector;
	TestTrue(TEXT("Ordinary view ray"), FPokemonHeldAim::ValidRay(FVector::ZeroVector, Forward, Forward));
	TestFalse(TEXT("Reject zero direction"), FPokemonHeldAim::ValidRay(FVector::ZeroVector, FVector::ZeroVector, Forward));
	TestFalse(TEXT("Reject unnormalized direction"), FPokemonHeldAim::ValidRay(FVector::ZeroVector, Forward * 2.0, Forward));
	TestFalse(TEXT("Reject excessive camera offset"), FPokemonHeldAim::ValidRay(Forward * 601.0, Forward, Forward));
	TestFalse(TEXT("Reject view outside control cone"), FPokemonHeldAim::ValidRay(FVector::ZeroVector, -Forward, Forward));
	FVector Result = FVector::ZeroVector;
	TestTrue(TEXT("First sample admitted"), Aim.Admit(1, 1.0));
	Aim.SetPoint(Point, 1.0);
	TestFalse(TEXT("Burst throttled"), Aim.Admit(3, 1.025));
	TestFalse(TEXT("Throttled revision still blocks older samples"), Aim.Admit(2, 1.060));
	TestTrue(TEXT("Current sample remains usable"), Aim.TryOverride(1.29, Result) && Result == Point);
	TestFalse(TEXT("Burst cannot refresh timeout"), Aim.TryOverride(1.31, Result));
	TestTrue(TEXT("New packet after expiry"), Aim.Admit(4, 1.32));
	Aim.SetPoint(Point, 1.32);
	TestTrue(TEXT("Immediate reset bypasses rate limit"), Aim.Reset(5));
	TestFalse(TEXT("Reset removes override"), Aim.TryOverride(1.33, Result));
	TestFalse(TEXT("Delayed sample cannot undo reset"), Aim.Admit(4, 1.40));
	return true;
}

ATTACK_TEST(HeldAimSweep)
{
	FHeldAimFixture F;
	if (!F.Start(*this)) return false;
	auto* Second = F.SpawnDefender();
	if (!F.PrepareDefender(Second, FVector(450.f, 450.f, 0.f))) return false;
	const FGuid Parent = F.Intent->GetCurrentSequence().IntentId;
	const double Started = F.TestWorld.GetTestWorld()->GetTimeSeconds();
	F.AdvanceFrames(14);
	const float OriginalLoss = F.Loss();
	const float Before = F.Stamina();
	TestTrue(TEXT("Initial beam hits the first pawn"), OriginalLoss > 0.f);
	// Trainer and muzzle see different angles to the second pawn. A camera
	// channel that ignores its capsule would aim past it at distant scenery.
	const FVector ToSecond = (Second->GetActorLocation() - F.TrainerPawn->GetActorLocation()).GetSafeNormal();
	if (!F.Send(1, false, 1, 0, ToSecond)) return false;
	TestEqual(TEXT("Aim RPC cannot spend"), F.Stamina(), Before);
	TestEqual(TEXT("Aim RPC cannot deal damage"), F.LossOn(Second), 0.f);

	// Wait for the first real sample instead of assuming an exact timer deadline.
	for (int32 Frame = 0; Frame < 12 && F.Stamina() == Before; ++Frame) F.AdvanceFrames(1);
	TestTrue(TEXT("Next paid sample arrived"), F.Stamina() < Before);
	TestEqual(TEXT("No transfer to the new pawn on acquisition"), F.LossOn(Second), 0.f);
	F.AdvanceFrames(13);
	TestTrue(TEXT("Continued contact pays the second pawn"), F.LossOn(Second) > 0.f);
	TestEqual(TEXT("Original pawn receives no diverted time"), F.Loss(), OriginalLoss);
	TestEqual(TEXT("Same command"), F.Command->GetActiveTrainerCommandId(), F.Id);
	TestEqual(TEXT("Same parent"), F.Intent->GetCurrentSequence().IntentId, Parent);
	TestEqual(TEXT("Installed location unchanged"), F.Command->GetCommandTarget().TargetLocation, F.Target.TargetLocation);
	TestEqual(TEXT("One visual throughout"), F.VisualCount(), 1);

	// Release just after a paid sample. The final fraction still belongs to the second pawn.
	const float LastDebit = F.Stamina();
	for (int32 Frame = 0; Frame < 10 && F.Stamina() == LastDebit; ++Frame) F.AdvanceFrames(1);
	const float SecondLoss = F.LossOn(Second);
	const float PreRelease = F.Stamina();
	F.AdvanceFrames(1);
	TestEqual(TEXT("Release occurs between beam samples"), F.Stamina(), PreRelease);
	const double Elapsed = F.TestWorld.GetTestWorld()->GetTimeSeconds() - Started;
	F.Release();
	TestEqual(TEXT("No snap back on release"), F.Loss(), OriginalLoss);
	TestTrue(TEXT("Final fraction paid once to the steered pawn"), PreRelease > F.Stamina()
		&& FMath::IsNearlyEqual(F.LossOn(Second) - SecondLoss, F.ExpectedLoss((PreRelease - F.Stamina()) / 8.0), 0.002f));
	TestTrue(TEXT("Single continuous stamina clock"), FMath::IsNearlyEqual(
		static_cast<double>(F.Stamina()), 90.0 - 8.0 * Elapsed, 0.002));
	return true;
}

ATTACK_TEST(HeldAimResetAndOrdering)
{
	FHeldAimFixture F;
	if (!F.Start(*this) || !F.Send(2)) return false;
	F.AdvanceFrames(5);
	if (!F.Send(1, true) || !F.Send(2, true)) return false;
	F.AdvanceFrames(7);
	TestEqual(TEXT("Old or duplicate reset cannot steal focus"), F.Loss(), 0.f);
	if (!F.Send(3, true) || !F.Send(2)) return false;
	F.AdvanceFrames(16);
	TestTrue(TEXT("Reset restores original aim despite a delayed update"), F.Loss() > 0.f);
	F.Release();
	const float Loss = F.Loss();
	if (!F.Send(4)) return false;
	F.AdvanceFrames(20);
	TestEqual(TEXT("Late update cannot deal damage"), F.Loss(), Loss);
	TestEqual(TEXT("Late update cannot reopen the beam"), F.VisualCount(), 0);
	TestEqual(TEXT("One terminal result"), F.CommandResults, 1);
	return true;
}

ATTACK_TEST(HeldAimExpiry)
{
	FHeldAimFixture F;
	if (!F.Start(*this) || !F.Send(1)) return false;
	F.AdvanceFrames(21);
	TestEqual(TEXT("Fresh steering keeps the beam off target"), F.Loss(), 0.f);
	F.AdvanceFrames(32);
	TestTrue(TEXT("Silence restores automatic aim without backfill"), F.Loss() > 0.f
		&& F.Loss() <= F.ExpectedLoss(0.24) + 0.002f);
	TestEqual(TEXT("Original command survives timeout"), F.Command->GetActiveTrainerCommandId(), F.Id);
	F.Release();
	return true;
}

ATTACK_TEST(HeldAimSelfTarget)
{
	FHeldAimFixture F;
	if (!F.PrepareBeam(*this)) return false;
	F.Target.TargetType = EPokemonCommandTargetType::EnemyPokemon;
	F.Target.TargetActor = F.Pokemon;
	F.Target.TargetLocation = F.Pokemon->GetActorLocation();
	const FName Reason = F.Command->ValidateSequencedCommand(F.Move, F.Target, FGuid(), true);
	TestEqual(TEXT("Reject caster as its own enemy before reservation"), Reason, FName(TEXT("HeldBeamSelfTarget")));
	return true;
}

ATTACK_TEST(HeldAimAdmission)
{
	for (bool bAllow : { false, true })
	{
		FHeldAimFixture F;
		if (!F.Start(*this, bAllow)) return false;
		if (!bAllow)
		{
			if (!F.Send(1)) return false;
		}
		else
		{
			const FGuid RealId = F.Id;
			F.Id = FGuid::NewGuid();
			if (!F.Send(1)) return false;
			F.Id = RealId;
			if (!F.Send(2, false, 2) || !F.Send(3, false, 1, 1)
				|| !F.Send(4, false, 1, 0, -FVector::ForwardVector)
				|| !F.Send(5, false, 1, 0, FVector(1., 1., 0.).GetSafeNormal(), FVector(900.f, 0.f, 0.f))) return false;
		}
		const double Elapsed = F.AdvanceFrames(19);
		F.Release();
		TestTrue(bAllow ? TEXT("Wrong identity or invalid view ignored") : TEXT("Opt-out preserves ordinary aim"),
			FMath::IsNearlyEqual(F.Loss(), F.ExpectedLoss(Elapsed), 0.002f));
	}
	return true;
}

#undef ATTACK_TEST
#endif
