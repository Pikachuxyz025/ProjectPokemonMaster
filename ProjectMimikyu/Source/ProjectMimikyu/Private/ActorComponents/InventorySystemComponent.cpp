// Fill out your copyright notice in the Description page of Project Settings.


#include "ActorComponents/InventorySystemComponent.h"
#include "Items/Item.h"
#include "ActorComponents/ItemDataComponent.h"
#include "Characters/TrainerCharacter.h"
#include "Engine/DataTable.h"
#include "GameFramework/PlayerState.h"
#include "Net/UnrealNetwork.h"


UInventorySystemComponent::UInventorySystemComponent()
{	
	PrimaryComponentTick.bCanEverTick = true;
	SetIsReplicatedByDefault(true);
}


// Called when the game starts
void UInventorySystemComponent::BeginPlay()
{
	Super::BeginPlay();

	if (GetOwner() && GetOwner()->HasAuthority())
	{
		Content.SetNum(FMath::Max(InventorySize, 0));
	}
}

void UInventorySystemComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME_CONDITION(UInventorySystemComponent, Content, COND_OwnerOnly);
}

void UInventorySystemComponent::OnRep_Content()
{
	const APlayerState* State = IsValid(OwnerCharacter) ? OwnerCharacter->GetPlayerState() : nullptr;
	const int32 PlayerId = IsValid(State) ? State->GetPlayerId() : INDEX_NONE;

	int64 TotalUnits = 0;
	for (const FInventorySlotInfo& Slot : Content)
	{
		TotalUnits += Slot.Quantity;
	}

	UE_LOG(LogTemp,Display,TEXT("[Pickup] InventorySync PlayerId=%d TotalUnits=%lld"), PlayerId, TotalUnits);
	OnInventoryUpdated.Broadcast();
}	

void UInventorySystemComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
}

bool UInventorySystemComponent::Interact(AItem* ItemToAdd)
{
	if (!IsValid(OwnerCharacter) || !OwnerCharacter->HasAuthority() || !IsValid(ItemToAdd)
		|| ItemToAdd->IsActorBeingDestroyed() || !ItemToAdd->IsOverlappingActor(OwnerCharacter))
	{
		return false;
	}

	UItemDataComponent* ItemData = ItemToAdd->GetItemData();
	if (!IsValid(ItemData) || !ItemData->GetInvetoryItemInfo())
	{
		return false;
	}

	// Both the row and the quantity come from the server's world item.
	const FName ItemID = ItemToAdd->GetItemID();
	return GetInventoryItemInfo(ItemID) && TryInsert(ItemID, ItemToAdd->GetQuantity(), ItemToAdd);
}


bool UInventorySystemComponent::AddToInventory(FName ItemID, int32 Quantity)
{
	return TryInsert(ItemID, Quantity, nullptr);
}
	
bool UInventorySystemComponent::TryInsert(FName ItemID, int32 Quantity, AItem* PickupActor)
{
	if (!GetOwner() || !GetOwner()->HasAuthority() || ItemID.IsNone() || Quantity <= 0)
	{
		return false;
	}

	// Stage the entire pickup so a full inventory cannot keep a partial grant on retry.
	TArray<FInventorySlotInfo> Proposed = Content;

	const int32 MaxStackSize = GetMaxStackSize(ItemID);
	int32 Remaining = Quantity;
	for (FInventorySlotInfo& Slot : Proposed)
	{
		if (Remaining == 0)
		{
			break;
		}

		if (Slot.ItemID == ItemID && !Slot.IsEmpty() && Slot.Quantity < MaxStackSize)
		{
			const int32 Added = FMath::Min(Remaining, MaxStackSize - Slot.Quantity);
			Slot.Quantity += Added;
			Remaining -= Added;
		}
	}

	for (FInventorySlotInfo& Slot : Proposed)
	{
		if (Remaining == 0)
		{
			break;
		}
		if (Slot.IsEmpty())
		{
			Slot.ItemID = ItemID;
			Slot.Quantity = FMath::Min(Remaining, MaxStackSize);
			Remaining -= Slot.Quantity;
		}
	}

	if (Remaining > 0 || (PickupActor && !PickupActor->Destroy()))
	{
		return false;
	}

	Content = MoveTemp(Proposed);

	if (PickupActor && IsValid(OwnerCharacter))
	{
		OwnerCharacter->SetOverlappingItem(nullptr);
	}

	OnInventoryUpdated.Broadcast();
	return true;
}

void UInventorySystemComponent::RemoveFromInventory()
{
}

bool UInventorySystemComponent::CreateNewStack(FName ItemID, int32 Quantity)
{
	int32 EmptyStack = INDEX_NONE;

	if (!AnyEmptySlotAvailable(EmptyStack))
	{
		return false;
	}
	
	FInventorySlotInfo NewItemInfo;
	NewItemInfo.ItemID = ItemID;
	NewItemInfo.Quantity = Quantity;
	Content[EmptyStack] = NewItemInfo;

	return true;
}

bool UInventorySystemComponent::AnyEmptySlotAvailable(int32& EmptyIndex)
{
	EmptyIndex = INDEX_NONE;

	for (int32 i = 0; i < Content.Num(); i++)
	{
		if (Content[i].IsEmpty())
		{
			EmptyIndex = i;
			return true;
		}
	}

	return false;
}

void UInventorySystemComponent::AddToStack(int32 Index, int32 Quantity,FName ItemID)
{	
	if (!Content.IsValidIndex(Index))
	{
		return;
	}

	if(Content[Index].ItemID != ItemID)
	{
		return;
	}

	Content[Index].Quantity += Quantity;
}

bool UInventorySystemComponent::FindSlot(FName ItemID,int32& Index)
{
	for (int32 i = 0; i < Content.Num(); i++)
	{
		if (Content[i].ItemID == ItemID)
		{
			if (Content[i].Quantity < GetMaxStackSize(ItemID))
			{
				Index = i;
				return true;
			}
		}
	} 
	Index = -1;
	return false;
}

void UInventorySystemComponent::TransferSlot(int32 SourceIndex, UInventorySystemComponent* SourceInventory, int32 DestinationIndex)
{

	if (!SourceInventory ||
		!SourceInventory->Content.IsValidIndex(SourceIndex) ||
		!Content.IsValidIndex(DestinationIndex))
	{
		return;
	}

	FInventorySlotInfo& SourceSlot = SourceInventory->Content[SourceIndex];
	FInventorySlotInfo& DestinationSlot = Content[DestinationIndex];

	if (SourceSlot.IsEmpty())
	{
		return;
	}

	if (DestinationSlot.IsEmpty())
	{
		DestinationSlot = SourceSlot;
		SourceSlot.ClearSlot();

		SourceInventory->OnInventoryUpdated.Broadcast();
		OnInventoryUpdated.Broadcast();
		return;
	}

	if (SourceSlot.ItemID == DestinationSlot.ItemID)
	{
		const int32 MaxStackSize = GetMaxStackSize(DestinationSlot.ItemID);
		const int32 SpaceRemaining = MaxStackSize - DestinationSlot.Quantity;

		if (SpaceRemaining>0)
		{
			const int32 AmountToTransfer = FMath::Min(SpaceRemaining, SourceSlot.Quantity);

			DestinationSlot.Quantity += AmountToTransfer;
			SourceSlot.Quantity -= AmountToTransfer;

			if (SourceSlot.Quantity <= 0)
			{
				SourceSlot.ClearSlot();
			}
		}

		SourceInventory->OnInventoryUpdated.Broadcast();
		OnInventoryUpdated.Broadcast();
		return;
	}

	Swap(SourceSlot, DestinationSlot);

	SourceInventory->OnInventoryUpdated.Broadcast();
	OnInventoryUpdated.Broadcast();
}

bool UInventorySystemComponent::HasItem(FName ItemID, int32 RequiredQuantity) const
{
	if (ItemID.IsNone() || RequiredQuantity <= 0)
	{
		return false;
	}

	int32 TotalQuantity = 0;

	for (const FInventorySlotInfo& SlotInfo : Content)
	{
		if (SlotInfo.ItemID == ItemID)
		{
			TotalQuantity += SlotInfo.Quantity;

			if (TotalQuantity >= RequiredQuantity)
			{
				return true;
			}
		}
	}
	return false;
}

bool UInventorySystemComponent::TryConsumeItem(FName ItemID, int32 QuantityToConsume)
{
	if (ItemID.IsNone() || QuantityToConsume <= 0)
	{
		return false;
	}

	for (FInventorySlotInfo& SlotInfo : Content)
	{
		if (SlotInfo.ItemID != ItemID)
		{
			continue;
		}

		if (SlotInfo.Quantity < QuantityToConsume)
		{
			return false;
		}

		SlotInfo.Quantity -= QuantityToConsume;

		if (SlotInfo.Quantity <= 0)
		{
			SlotInfo.ClearSlot();
		}

		OnInventoryUpdated.Broadcast();
		return true;
	}

	return false;
}

bool UInventorySystemComponent::GetSlotByItemID(FName ItemID, FInventorySlotInfo& OutSlotInfo) const
{
	if (ItemID.IsNone())
	{
		return false;
	}

	for (const FInventorySlotInfo& SlotInfo : Content)
	{
		if (SlotInfo.ItemID == ItemID && SlotInfo.Quantity > 0)
		{
			OutSlotInfo = SlotInfo;
			return true;
		}
	}

	return false;
}

int32 UInventorySystemComponent::GetMaxStackSize(FName ItemID)
{
	FInventoryItemInfo* ItemInfo = GetInventoryItemInfo(ItemID);

	if (!ItemInfo)
	{
		return 1;
	}

	return FMath::Max(1, ItemInfo->MaxStackSize);
}

TArray<FInventoryDisplayInfo> UInventorySystemComponent::GetThrowableDisplayItems() const
{
	TArray<FInventoryDisplayInfo> Results;

	for (const FInventorySlotInfo& SlotInfo : Content)
	{
		FInventoryDisplayInfo DisplayInfo;

		if (!BuildInventoryDisplayInfo(SlotInfo, DisplayInfo))
		{
			continue;
		}

		if (DisplayInfo.bIsThrowable)
		{
			Results.Add(DisplayInfo);
		}
	}

	return Results;
}

TArray<FInventoryDisplayInfo> UInventorySystemComponent::GetInventoryDisplayItems() const
{
	TArray<FInventoryDisplayInfo> Results;

	for (const FInventorySlotInfo& SlotInfo : Content)
	{
		FInventoryDisplayInfo DisplayInfo;

		if (BuildInventoryDisplayInfo(SlotInfo, DisplayInfo))
		{
			Results.Add(DisplayInfo);
		}
	}

	return Results;
}

FInventoryItemInfo* UInventorySystemComponent::GetInventoryItemInfo(FName ItemID) const
{
	if(!ItemDataTable||ItemID.IsNone())
	return nullptr;

	FString ItemContextString;

	FDataTableRowHandle ItemRow;
	ItemRow.DataTable = ItemDataTable;
	ItemRow.RowName = ItemID;

	return ItemRow.GetRow<FInventoryItemInfo>(ItemContextString);
}

bool UInventorySystemComponent::BuildInventoryDisplayInfo(const FInventorySlotInfo& SlotInfo, FInventoryDisplayInfo& OutDisplayInfo) const
{
	OutDisplayInfo = FInventoryDisplayInfo();

	if (SlotInfo.IsEmpty())
	{
		return false;
	}

	FInventoryItemInfo* ItemInfo = GetInventoryItemInfo(SlotInfo.ItemID);

	if(!ItemInfo)
	{
		return false;
	}

	OutDisplayInfo.ItemID = SlotInfo.ItemID;
	OutDisplayInfo.Quantity = SlotInfo.Quantity;
	OutDisplayInfo.Description = ItemInfo->Description;
	OutDisplayInfo.Thumbnail = ItemInfo->Thumbnail;
	OutDisplayInfo.bIsThrowable = ItemInfo->bIsThrowable;
	OutDisplayInfo.MaxStackSize = ItemInfo->MaxStackSize;
	OutDisplayInfo.ProjectileClass = ItemInfo->ProjectileClass;
	OutDisplayInfo.ItemName = ItemInfo->ItemName;

	return true;
}