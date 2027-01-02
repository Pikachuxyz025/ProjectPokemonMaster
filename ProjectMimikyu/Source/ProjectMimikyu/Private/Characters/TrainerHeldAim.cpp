#include "Characters/TrainerCharacter.h"

#include "ActorComponents/PokemonIntentSequenceComponent.h"
#include "ActorComponents/TargetingComponent.h"
#include "Characters/Pokemon_Parent.h"
#include "Combat/PokemonHeldAim.h"
#include "DrawDebugHelpers.h"
#include "Engine/GameViewportClient.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"

namespace
{
	TAutoConsoleVariable<int32> CvarHeldAimDebug(TEXT("pokemon.HeldAim.Debug"), 0,
		TEXT("1 logs held aim input. 2 also shows server ray and beam geometry."), ECVF_Cheat);
}

int32 FPokemonHeldAim::DebugLevel()
{
	return CvarHeldAimDebug.GetValueOnGameThread();
}

void ATrainerCharacter::ClientHeldAimWindow_Implementation(int32 MoveIndex,int64 Activation,
	FGuid CommandId,bool bOpen)
{
	FMoveInput* Input = MoveInputs.Find(MoveIndex);
	if (!IsLocallyControlled() || !Input || Input->Activation != Activation || !CommandId.IsValid()
		|| !Input->Pokemon.IsValid() || Input->Pokemon.Get() != CurrentPokemon.Get())
	{
		return; // The reliable reply can arrive after key-up or a new press.
	}

	if (bOpen && !Input->AimCommandId.IsValid())
	{
		Input->AimCommandId = CommandId;
	}
	else if (!bOpen && Input->AimCommandId == CommandId)
	{
		Input->AimCommandId.Invalidate();
	}
	else
	{
		return;
	}
	if (FPokemonHeldAim::DebugLevel())
	{
		UE_LOG(LogTemp, Display, TEXT("[HeldAim] Window Command=%s Slot=%d Activation=%lld Open=%d"),
			*CommandId.ToString(), MoveIndex, Activation, bOpen);
	}
}

void ATrainerCharacter::TickHeldAim()
{
	auto* PC = Cast<APlayerController>(GetController());
	if (!IsValid(PC) || !GetWorld() || bEndingMoveInput || bRetiringMoveInput) return;

	// Unlocking alone means FreeAim. The separate focus button opts into steering.
	const bool bFocus = IsValid(TargetingComponent.Get()) && TargetingComponent->IsInFocusAim()
		&& TargetingComponent->IsInFreeAim();
	for (auto& Entry : MoveInputs)
	{
		FMoveInput& Input = Entry.Value;
		APokemon_Parent* Pokemon = Input.Pokemon.Get();
		if (!Input.AimCommandId.IsValid() || !Pokemon || Pokemon != CurrentPokemon.Get()
			|| Input.AimRevision == MAX_int32) continue;

		if (!bFocus)
		{
			if (Input.bSentFocus)
			{
				Input.bSentFocus = false;
				ServerResetHeldAim(Pokemon, Entry.Key, Input.Activation, Input.AimCommandId, ++Input.AimRevision);
			}
			return;
		}

		const double Now = GetWorld()->GetTimeSeconds();
		if (Now < Input.NextAimSendAt) return;
		Input.NextAimSendAt = Now + FPokemonHeldAim::SendInterval;

		// Resolve the owning PIE viewport locally. The server has no remote viewport.
		const ULocalPlayer* Local = PC->GetLocalPlayer();
		if (!Local || !Local->ViewportClient) return;
		FVector2D Size(0.0, 0.0);
		Local->ViewportClient->GetViewportSize(Size);
		FVector View, Direction;
		if (Size.X <= 0.0 || Size.Y <= 0.0
			|| !PC->DeprojectScreenPositionToWorld(Size.X * 0.5f, Size.Y * 0.5f, View, Direction)
			|| View.ContainsNaN() || Direction.ContainsNaN()) return;

		Input.bSentFocus = true;
		const int32 Revision = ++Input.AimRevision;
		if (FPokemonHeldAim::DebugLevel() >= 2)
		{
			UE_LOG(LogTemp, Display, TEXT("[HeldAim] Send Command=%s Revision=%d"),
				*Input.AimCommandId.ToString(), Revision);
		}
		ServerUpdateHeldAim(Pokemon, Entry.Key, Input.Activation, Input.AimCommandId, Revision,
			FVector_NetQuantize10(View - GetActorLocation()), FVector_NetQuantizeNormal(Direction));
		return; // At most one active beam. Do not touch a map entry after a local RPC.
	}
}


FPokemonHeldAim* ATrainerCharacter::ResolveHeldAimInput(APokemon_Parent* ExpectedPokemon,
	int32 MoveIndex, int64 Activation, FGuid CommandId) const
{
	const AController* OwnerController = GetController();
	if (!HasAuthority() || bEndingMoveInput || bRetiringMoveInput || IsActorBeingDestroyed()
		|| !IsValid(OwnerController) || OwnerController->GetPawn() != this
		|| !IsValid(ExpectedPokemon) || ExpectedPokemon != CurrentPokemon.Get()
		|| !CommandId.IsValid() || !GetWorld())
	{
		return nullptr;
	}
	const auto* Intent = ExpectedPokemon->GetIntentSequenceComponent();
	return IsValid(Intent) ? Intent->FindHeldAim(this, MoveIndex, Activation, CommandId) : nullptr;
}

void ATrainerCharacter::ServerUpdateHeldAim_Implementation(APokemon_Parent* ExpectedPokemon,
	int32 MoveIndex, int64 Activation, FGuid CommandId, int32 Revision,
	FVector_NetQuantize10 ViewOffset, FVector_NetQuantizeNormal ViewDirection)
{
	const auto Reject = [CommandId, Revision](const TCHAR* Reason)
		{
			if (FPokemonHeldAim::DebugLevel() >= 2)
			{
				UE_LOG(LogTemp, Display, TEXT("[HeldAim] Reject Command=%s Revision=%d Reason=%s"),
					*CommandId.ToString(), Revision, Reason);
			}
		};
	auto* Aim = ResolveHeldAimInput(ExpectedPokemon, MoveIndex, Activation, CommandId);
	if (!Aim || !IsValid(TargetingComponent.Get()))
	{
		Reject(TEXT("InactiveOrUnavailable"));
		return;
	}

	const FVector Forward = GetController()->GetControlRotation().Vector();
	if (!FPokemonHeldAim::ValidRay(ViewOffset, ViewDirection, Forward))
	{
		if (FPokemonHeldAim::DebugLevel() >= 2)
		{
			UE_LOG(LogTemp, Display, 
				TEXT("[HeldAim] Reject Command=%s Revision=%d Reason=InvalidRay LengthSq=%.6f Offset=%.2f Dot=%.4f"),
				*CommandId.ToString(), Revision, ViewDirection.SizeSquared(), ViewOffset.Size(),
				FVector::DotProduct(ViewDirection, Forward));
		}
		return;
	}

	const double Now = GetWorld()->GetTimeSeconds();
	if (!Aim->Admit(Revision, Now)) 
	{
		Reject(TEXT("OutOfOrderOrThrottled"));
		return;
	}

	// Only a camera ray crosses the network. Resolve a raw point here, then the
	// paid beam sample independently tests reach, cover and eligible bodies.
	FHitResult Pick;
	const FVector Direction = ViewDirection.GetSafeNormal();
	const FVector View = GetActorLocation() + ViewOffset;
	if (!TargetingComponent->TraceAimRay(View, Direction, Pick, ExpectedPokemon, true)
		|| Pick.ImpactPoint.ContainsNaN() || Pick.bStartPenetrating) 
	{
		Reject(TEXT("InvalidPick"));
		return;
	}

	// A trace ending exactly on a surface can miss it by rounding error.
	// Step just through the pick. The existing muzzle trace still caps range.
	const FVector Point = Pick.ImpactPoint + (Pick.bBlockingHit ? Direction * 2.0 : FVector::ZeroVector);
	Aim->SetPoint(Point, Now);
#if ENABLE_DRAW_DEBUG && !UE_BUILD_SHIPPING
	if (FPokemonHeldAim::DebugLevel() >= 2 && !IsNetMode(NM_DedicatedServer))
	{
		const FVector TraceOrigin = View + Direction * (ViewOffset.Size() + 100.0);
		DrawDebugLine(GetWorld(), TraceOrigin, Pick.ImpactPoint, FColor::Cyan, false, 0.09f, 0, 1.f);
	}
#endif
	if (FPokemonHeldAim::DebugLevel())
	{
		UE_LOG(LogTemp, Display, TEXT("[HeldAim] Focus Command=%s Revision=%d Pick=%s Point=%s"),
			*CommandId.ToString(), Revision, *GetNameSafe(Pick.GetActor()), *Point.ToString());
	}
}

void ATrainerCharacter::ServerResetHeldAim_Implementation(APokemon_Parent* ExpectedPokemon,
	int32 MoveIndex, int64 Activation, FGuid CommandId, int32 Revision)
{
	auto* Aim = ResolveHeldAimInput(ExpectedPokemon, MoveIndex, Activation, CommandId);
	if (Aim && Aim->Reset(Revision) && FPokemonHeldAim::DebugLevel())
	{
		UE_LOG(LogTemp, Display, TEXT("[HeldAim] Restore Command=%s Revision=%d"),
			*CommandId.ToString(), Revision);
	}
}
