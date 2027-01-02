// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Engine/NetSerialization.h"
#include "GameFramework/Character.h"
#include "Logging/LogMacros.h"
#include "Interfaces/PlayerInterface.h"
#include "ActorComponents/TargetingType.h"
#include "GameplayTagContainer.h"
#include "Intent/PokemonHeldDefenseTypes.h"
#include "Characters/CharacterTypes.h"
#include "TrainerCharacter.generated.h"

class USpringArmComponent;
class UCameraComponent;
class UPokemonInputConfig;
class ATrainerController;
class ATrainerPlayerState;
class UInputMappingContext;
class UInputAction;
struct FInputActionValue;
class AItem;
class APokemon_Parent;
class UPokemonAbilitySystemComponent;
class UInventorySystemComponent;
class UTargetingComponent;
class APokeBall;
class UPokemonGameplayAbilities;
class UEnhancedInputLocalPlayerSubsystem;
class UTrainerQuickSlotComponent;
class UTrainerThrowableComponent;
class UCrowdObstacleAgentComponent;
struct FPokemonHeldAim;

DECLARE_LOG_CATEGORY_EXTERN(LogTemplateCharacter, Log, All);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnPartyUpdated,TArray<APokemon_Parent*>, PokemonParty);
//DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnPokemonHealthUpdated);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnTargetRegistered,const FHitResult&,CombatHitResult);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnPokemonSentOut, AActor*, NewPokemon);

UENUM()
enum class EPokemonFieldTransition :uint8
{
	None,
	SendingOut,
	Returning
};

UCLASS(config = Game)
class ATrainerCharacter : public ACharacter, public IPlayerInterface
{
	GENERATED_BODY()

public:
	ATrainerCharacter();

	// Public gameplay API
	void SetOverlappingItem(AItem* NewItem);
	void SetCurrentPokemon(APokemon_Parent* LeadPokemon);
	void CommandDodge(FGameplayTag GameplayTag);

	virtual void PostInitializeComponents() override;
	virtual void UpdatePokemonInfoInParty_Implementation(APokemon_Parent* AlteredPokemon) override;

	// Delegates
	FOnPartyUpdated OnPartyUpdated;
	FOnTargetRegistered OnTargetRegistered;
	FOnPokemonSentOut OnPokemonSentOut;

	// Getters
	FORCEINLINE USpringArmComponent* GetCameraBoom() const { return CameraBoom; }
	FORCEINLINE UCameraComponent* GetFollowCamera() const { return FollowCamera; }
	FORCEINLINE UInventorySystemComponent* GetInventorySystem() const { return InventorySystem; }
	FORCEINLINE TArray<APokemon_Parent*> GetCurrentParty() const { return CurrentParty; }
	FORCEINLINE UTrainerQuickSlotComponent* GetQuickSlotComponent() const { return QuickSlotComponent; }

	UFUNCTION(BlueprintCallable, BlueprintPure)
	FORCEINLINE APokemon_Parent* GetCurrentPokemon() const { return CurrentPokemon; }

	FORCEINLINE void SetCurrentThrowableItem(FName ItemID, TSubclassOf<AProjectile> ProjectileClass)
	{
		CurrentThrowableItemID = ItemID;
		CurrentThrowableProjectileClass = ProjectileClass;
	}

	UFUNCTION(Server, Reliable)
	void ServerRequestCatchPokemonWithPokeball(APokemon_Parent* TargetPokemon, TSubclassOf<APokeBall> PokeballClass);

	
protected:
	// Unreal lifecycle
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void UnPossessed() override;
	virtual void OnRep_Controller() override;
	virtual void OnRep_PlayerState() override;
	virtual void Tick(float DeltaTime) override;
	virtual void SetupPlayerInputComponent(UInputComponent* PlayerInputComponent) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	// Input handlers
	void Move(const FInputActionValue& Value);
	void Look(const FInputActionValue& Value);
	bool bPickupSentForPress = false;
	void BeginPickupInput() { bPickupSentForPress = false; }
	void Pickup();
	void TargetAndEngage();

	void Input_ToggleLockOn();
	void Input_BeginFocusAim();
	void Input_EndFocusAim();
	void BeginHeldDodgeInput();
	void EndHeldDodgeInput();

	void ThrowQuickSlotInput();
	void ThrowSelectedInventoryItemInput();
	void ThrowSelectedPokemonInput();

	void CatchPokemon();
	void CommandPokemonMove();

	void TogglePokemonCombatMode();

	void ServerRequestSendOutPokemon_Implementation(int32 SelectedPartyIndex, FVector TraceStart, FVector TraceEnd);

	void SelectMove(int32 MoveIndex);
	void EndMoveInput(int32 MoveIndex, FName Reason);
	void ShowPokemonMoveset();
	void RemovePokemonMoveset();
	void HandleLockOnLookInput(const FVector2D& LookAxisVector);

	// Camera
	void UpdateTargetingCamera(float DeltaTime);
	void UpdateLockOnCamera(float DeltaTime);
	void UpdateAimZoom(float DeltaTime);

private:
	// Server RPCs
	UFUNCTION(Server,Reliable)
	void ServerRequestPickup(AItem* RequestedItem);

	UFUNCTION(Server, Reliable)
	void ServerSetPokemon(APokemon_Parent* LeadPokemon);

	UFUNCTION(Server, Reliable)
	void ServerRequestCatchPokemon(FVector TraceStart, FVector TraceEnd);

	UFUNCTION(Server, Reliable)
	void ServerRequestReturnCurrentPokemon();

	UFUNCTION(Server, Reliable)
	void ServerRequestSendOutPokemon(int32 SelectedPartyIndex,FVector TraceStart, FVector TraceEnd);

	UFUNCTION(Server, Reliable)
	void ServerCallCommand(APokemon_Parent* ExpectedPokemon, int32 MoveIndex, int64 Activation, const FAimData& AimData);

	UFUNCTION(Client, Reliable)
	void ClientHeldAimWindow(int32 MoveIndex, int64 Activation, FGuid CommandId, bool bOpen);

	UFUNCTION(Server,Reliable)
	void ServerEndMoveInput(APokemon_Parent* ExpectedPokemon, int32 MoveIndex, int64 Activation);

	friend class UPokemonIntentSequenceComponent;

	UFUNCTION(Server,Unreliable)
	void ServerUpdateHeldAim(APokemon_Parent* ExpectedPokemon, int32 MoveIndex, int64 Activation,
		FGuid CommandId, int32 Revision, FVector_NetQuantize10 ViewOffset, FVector_NetQuantizeNormal ViewDirection);

	UFUNCTION(Server,Reliable)
	void ServerResetHeldAim(APokemon_Parent* ExpectedPokemon, int32 MoveIndex, int64 Activation, FGuid CommandId,
		int32 Revision);

	void TickHeldAim();
	FPokemonHeldAim* ResolveHeldAimInput(APokemon_Parent* ExpectedPokemon, int32 MoveIndex,
		int64 Activation, FGuid CommandId) const;

	UFUNCTION(Server, Reliable)
	void ServerAddToCurrentParty(AActor* AddedActor);

	UFUNCTION(Server, Reliable)
	void ServerBroadcastTarget(const FHitResult& CombatHitResult);

	UFUNCTION(Server, Reliable)
	void ServerThrowSelectedInventoryItem(FName ItemID, const FAimData& AimData);

	UFUNCTION(Server, Reliable)
	void ServerThrowSelectedPokemon(int32 SelectedPartyIndex, const FAimData& AimData);

	UFUNCTION(Server, Reliable)
	void ServerCommandPokemonMove(FVector RequestedLocation);

	UFUNCTION(Server, Reliable)
	void ServerCommandPokemonDodge(FGameplayTag DodgeDirectionTag,FVector ReferenceForward);

	UFUNCTION(Server, Reliable)
	void ServerSetDefensiveDodgeHeld(APokemon_Parent* ExpectedPokemon, int32 Activation, int32 Revision, bool bHeld);

	UFUNCTION(Client, Reliable)
	void ClientAcknowledgeHeldDefense(const FPokemonHeldDefenseSession& Snapshot);

	void HandleApplicationActivationChanged(bool bActive);
	void PollHeldDefenseAcknowledgement(TWeakObjectPtr<APokemon_Parent> ExpectedPokemon, int32 Activation);
	void StopTrackingHeldDefense(FName Reason);
	void ClearDodgeInputs(APokemon_Parent* KeepPokemon = nullptr);

	void ClearMoveInputs(FName Reason, APokemon_Parent* KeepPokemon = nullptr);
	void AssignCurrentPokemon(APokemon_Parent* NewPokemon);
	void RevokeCurrentHeldMove(FName Reason);
	bool HasCommandViewportFocus() const;
	void BeginWatchingCommandFocus();

	// One Local record for each accepted slot press.
	struct FMoveInput
	{
		TWeakObjectPtr<APokemon_Parent>Pokemon;
		int64 Activation = 0;
		FGuid AimCommandId;
		int32 AimRevision = 0;
		double NextAimSendAt = 0.0;
		bool bSentFocus = false;
	};

	TMap<int32, FMoveInput> MoveInputs;
	int64 NextMoveActivation = 0;
	bool bEndingMoveInput = false;
	bool bRetiringMoveInput = false;

	// Server bookkeeping only. Survives selection changes and re-possession by the same controller.
	TMap<TWeakObjectPtr<AController>, int64> LastMovePressByController;

	// Physical button edges own this latch. Direction-combo triggers have independent lifetimes.
	struct FDodgeInput
	{
		TWeakObjectPtr<APokemon_Parent> Pokemon;
		int32 Activation = 0;
		int32 Revision = 0;
		int32 LastServerRevision = -1;
	};
	FDodgeInput DodgeInput;
	int32 NextDodgeActivation = 0;

	bool bCommandViewportHadFocus = false;

	FDelegateHandle ApplicationActivationHandle;
	UPROPERTY(Transient, VisibleInstanceOnly, Category = "Pokemon|Defense|Prototype")
	FPokemonHeldDefenseSession LastHeldDefenseAcknowledgement;

	// The trainer consumes even rejected presses so holding before MoveTo cannot bind a later intent.
	int32 LastServerDodgeActivation = 0;
	TWeakObjectPtr<APokemon_Parent> AcknowledgedPokemon;
	int32 AcknowledgedActivation = 0;
	int32 LastAcknowledgedRevision = 0;
	FTimerHandle DefenseAcknowledgementTimer;

	UFUNCTION(Server, Reliable)
	void ServerTogglePokemonCombatMode();

	// Server gameplay implementation
	bool TryGetCatchTarget(const FVector& TraceStart, const FVector& TraceEnd, APokemon_Parent*& OutPokemon) const;
	void HandleCatchPokemon(APokemon_Parent* CaughtPokemon, TSubclassOf<APokeBall> PokeballClass);
	void HandleReturnedPokemon(APokemon_Parent* ReturnedPokemon);

	void ThrowThrowableProjectile(TSubclassOf<AProjectile> ProjectileClass, const FAimData& AimData, const FPokeballThrowRequest& ThrowRequest);
	void ThrowPokeballForCapture(TSubclassOf<AProjectile> ProjectileClass, const FAimData& AimData, EPokeballType PokeballType);
	void ThrowPokeballForSummon(TSubclassOf<AProjectile> ProjectileClass, const FAimData& AimData, int32 PartySlotIndex);
	void ResetPokemonFieldTransition(const TCHAR* Reason);

	bool TryBuildPokemonSpawnTransform(const FVector& TraceStart, const FVector& TraceEnd, FTransform& OutSpawnTransform) const;

	UFUNCTION()
	void HandlePokeballSummonLanded(FVector LandingLocation, FVector LandingNormal, int32 PartySlotIndex);

	void HandleSendOutPokemonAtIndex(int32 SelectedPartyIndex, const FVector& TraceStart, const FVector& TraceEnd);
	void HandleSendOutPokemonAtLanding(int32 SelectedPartyIndex, const FVector& LandingLocation, const FVector& LandingNormal);
	void HandleSendOutPokemonAtTransform(int32 SelectedPartyIndex, const FTransform& SpawnTransform);

	FPokemonInfo GetCurrentPokemonInfo();
	void BasicLineTrace(FHitResult& OutHit, const FVector& Start, const FVector& End) const;
	// Cached getters
	ATrainerController* GetTC();
	ATrainerPlayerState* GetTPS();
	UPokemonAbilitySystemComponent* GetPASC();

	UFUNCTION()
	void OnRep_CurrentPokemon();

private:
	// Components
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Camera", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<USpringArmComponent> CameraBoom;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Camera", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UCameraComponent> FollowCamera;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Components", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UInventorySystemComponent> InventorySystem;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Components", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UTargetingComponent> TargetingComponent;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Components", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UTrainerQuickSlotComponent> QuickSlotComponent;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Components", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UTrainerThrowableComponent> ThrowableComponent;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Components", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UCrowdObstacleAgentComponent> CrowdObstacleAgentComponent;

	// Input assets
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UInputMappingContext> DefaultMappingContext;

	UPROPERTY(EditDefaultsOnly, Category = "Input")
	TObjectPtr<UPokemonInputConfig> InputConfig;

	UPROPERTY(EditDefaultsOnly, Category = "Input|Development")
	TSoftObjectPtr<UInputAction> HeldDodgeAction;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UInputAction> JumpAction;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UInputAction> MoveAction;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UInputAction> LookAction;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UInputAction> IA_Pickup;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UInputAction> IA_Throw;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UInputAction> IA_ThrowPokeball;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UInputAction> IA_Engage;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UInputAction> IA_Command;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UInputAction> IA_ToggleLockOn;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UInputAction> IA_Aim;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UInputAction> IA_CommandMove;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input|Debug", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UInputAction> IA_TogglePokemonCombatMode;

	// Poké Ball settings
	UPROPERTY(EditAnywhere, Category = "Items|Pokeball")
	TSubclassOf<APokeBall> PokeballProjectileClass;

	UPROPERTY(VisibleAnywhere,Category = "Inventory")
	TSubclassOf<AProjectile> CurrentThrowableProjectileClass;

	UPROPERTY(EditAnywhere, Category = "Items|Pokeball")
	float PokeballThrowSpeed = 1800.f;

	UPROPERTY(EditAnywhere, Category = "Items|Pokeball")
	float PokeballSpawnForwardOffset = 80.f;

	UPROPERTY(EditAnywhere, Category = "Items|Pokeball")
	float PokeballSpawnUpOffset = 40.f;

	UPROPERTY(EditAnywhere, Category = "Items|Pokeball")
	float PokeballCollisionRadius = 12.f;

	UPROPERTY(VisibleAnywhere, Category = "Inventory")
	FName CurrentThrowableItemID = NAME_None;

	// Camera settings
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Camera|LockOn", meta = (AllowPrivateAccess = "true"))
	bool bEnableLockOnCamera = true;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Camera|LockOn", meta = (AllowPrivateAccess = "true"))
	float LockOnCameraInterpSpeed = 8.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Camera|LockOn", meta = (AllowPrivateAccess = "true"))
	float LockOnFocusTargetBias = .65f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Camera|LockOn", meta = (AllowPrivateAccess = "true"))
	float LockOnFocusHeightOffset = 50.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Camera|LockOn", meta = (AllowPrivateAccess = "true"))
	float TargetSwitchCooldown = .35f;

	float LastTargetSwitchTime = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Camera|Aim", meta = (AllowPrivateAccess = "true"))
	float DefaultFOV = 90.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Camera|Aim", meta = (AllowPrivateAccess = "true"))
	float FreeAimZoomFOV = 65.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Camera|Aim", meta = (AllowPrivateAccess = "true"))
	float AimFOVInterpSpeed = 8.f;

	UPROPERTY(EditAnywhere, Category = "Movement|Aim")
	float NormalWalkSpeed = 500.f;

	UPROPERTY(EditAnywhere, Category = "Movement|Aim")
	float AimWalkSpeed = 275.f;

	UPROPERTY(EditAnywhere, Category = "Movement|Aim")
	float WalkSpeedInterpSpeed = 8.f;

	// Runtime state
	UPROPERTY()
	TObjectPtr<UEnhancedInputLocalPlayerSubsystem> Subsystem;

	UPROPERTY()
	TObjectPtr<ATrainerController> TrainerController;

	UPROPERTY()
	TObjectPtr<ATrainerPlayerState> TrainerPlayerState;

	UPROPERTY()
	TObjectPtr<UPokemonAbilitySystemComponent> PokemonASC;

	UPROPERTY(VisibleAnywhere, ReplicatedUsing = OnRep_CurrentPokemon, Category = "Pokemon Party")
	TObjectPtr<APokemon_Parent> CurrentPokemon = nullptr;

	UPROPERTY(VisibleAnywhere, Category = "Pokemon Party")
	TArray<TObjectPtr<APokemon_Parent>> CurrentParty;

	UPROPERTY(VisibleAnywhere, Category = "Pokemon Party")
	bool bHasPokemon = false;

	EPokemonFieldTransition PokemonFieldTransitionState = EPokemonFieldTransition::None;

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<AItem> OverlappingItem;

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<AActor> EngagedTarget;

	UPROPERTY(VisibleAnywhere)
	TSubclassOf<AProjectile> CurrentThrowableItem;

	UPROPERTY(VisibleAnywhere)
	bool bPokemonIsOut = false;

	UPROPERTY(VisibleAnywhere)
	bool bAreMovesSelectable = false;

	UPROPERTY(EditAnywhere)
	float CatchingDistance = 1000.f;

	UPROPERTY(EditDefaultsOnly)
	TSubclassOf<UPokemonGameplayAbilities> DodgeAbility;

	UPROPERTY(EditDefaultsOnly)
	TArray<FKey> DirectionKeyBind;
};

