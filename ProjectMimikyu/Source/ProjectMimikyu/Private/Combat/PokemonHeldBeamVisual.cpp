


#include "Combat/PokemonHeldBeamVisual.h"
#include "DrawDebugHelpers.h"
#include "Net/UnrealNetwork.h"
#include "NiagaraComponent.h"
#include "NiagaraSystem.h"

APokemonHeldBeamVisual::APokemonHeldBeamVisual()
{
	bReplicates = true;
	bNetUseOwnerRelevancy = true;
	SetReplicateMovement(false);
	SetNetUpdateFrequency(20.f);
	SetActorEnableCollision(false);

	// Only the asset-free debug line needs an actor tick.
#if ENABLE_DRAW_DEBUG&&!UE_BUILD_SHIPPING
	PrimaryActorTick.bCanEverTick = true;
#endif
	PrimaryActorTick.bStartWithTickEnabled = false;
	PrimaryActorTick.bAllowTickOnDedicatedServer = false;

	Beam = CreateDefaultSubobject<UNiagaraComponent>(TEXT("Beam"));
	SetRootComponent(Beam);
	Beam->SetAutoActivate(false);
	Beam->SetAutoDestroy(false);
	Beam->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Beam->SetCanEverAffectNavigation(false);
	Beam->PrimaryComponentTick.bAllowTickOnDedicatedServer = false;
}

void APokemonHeldBeamVisual::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(APokemonHeldBeamVisual, BeamFrame);
}

void APokemonHeldBeamVisual::SetBeamFrame(const FVector& Start, const FVector& End, UNiagaraSystem* System)
{
	if (!HasAuthority() || IsActorBeingDestroyed() || Start.ContainsNaN() || End.ContainsNaN())
	{
		return;
	}

	BeamFrame.Start = FVector_NetQuantize10(Start);
	BeamFrame.End = FVector_NetQuantize10(End);
	BeamFrame.System = System;

	OnRep_BeamFrame(); // Listen servers render their own updates.
}

// Called when the game starts or when spawned
void APokemonHeldBeamVisual::BeginPlay()
{
	Super::BeginPlay();
	
	RefreshVisual(); // Initial replication can precede BeginPlay.
}

void APokemonHeldBeamVisual::OnRep_BeamFrame()
{
	if(HasActorBegunPlay())
	{
		RefreshVisual();
	}
}

void APokemonHeldBeamVisual::RefreshVisual()
{
	if (IsNetMode(NM_DedicatedServer))
	{
		return;
	}
	const bool bHasLength = !BeamFrame.Start.Equals(BeamFrame.End);
	UNiagaraSystem* System = BeamFrame.System.Get();

#if ENABLE_DRAW_DEBUG&&!UE_BUILD_SHIPPING
	SetActorTickEnabled(bHasLength && !IsValid(System));
#endif
	if (Beam->IsActive() && (!bHasLength || Beam->GetAsset() != System || !IsValid(System)))
	{
		Beam->DeactivateImmediate();
	}
	if (!bHasLength || !IsValid(System))
	{
		return;
	}

	SetActorLocation(BeamFrame.Start);
	if (Beam->GetAsset() != System)
	{
		Beam->SetAsset(System);
	}

	static const FName StartParameter(TEXT("User.BeamStart"));
	static const FName EndParameter(TEXT("User.BeamEnd"));
	Beam->SetVariablePosition(StartParameter, BeamFrame.Start);
	Beam->SetVariablePosition(EndParameter, BeamFrame.End);
	if (!Beam->IsActive())
	{
		Beam->Activate(true);
	}
}


void APokemonHeldBeamVisual::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

#if ENABLE_DRAW_DEBUG&&!UE_BUILD_SHIPPING
	DrawDebugLine(GetWorld(), BeamFrame.Start,
		BeamFrame.End, FColor::Orange, false,
		0.f, 0, 3.f);
#endif
}

void APokemonHeldBeamVisual::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	SetActorTickEnabled(false);
	if (Beam->IsActive())
	{
		Beam->DeactivateImmediate();
	}
	Super::EndPlay(EndPlayReason);
}


