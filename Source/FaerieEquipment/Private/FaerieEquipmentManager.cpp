// Copyright Guy (Drakynfly) Lundvall. All Rights Reserved.

#include "FaerieEquipmentManager.h"
#include "EntityManagerHelpers.h"
#include "FaerieEquipmentLog.h"
#include "FaerieEquipmentSlotDescription.h"
#include "FaerieItemStorage.h"

#include "Engine/World.h"

#include "Extensions/InventoryContentFilterExtension.h"
#include "Extensions/ItemContainerCountLimit.h"

#include "GameFramework/Actor.h"

#include "Net/UnrealNetwork.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(FaerieEquipmentManager)

DECLARE_STATS_GROUP(TEXT("FaerieEquipmentManager"), STATGROUP_FaerieEquipmentManager, STATCAT_Advanced);
DECLARE_CYCLE_STAT(TEXT("BuildPaths"), STAT_Equipment_BuildPaths, STATGROUP_FaerieEquipmentManager);

namespace Faerie::Equipment::Tags
{
	UE_DEFINE_GAMEPLAY_TAG_TYPED(FFaerieInventoryTag, SlotCreated, "Fae.Inventory.SlotCreated")
	UE_DEFINE_GAMEPLAY_TAG_TYPED(FFaerieInventoryTag, SlotDeleted, "Fae.Inventory.SlotDeleted")
}

using namespace Faerie;

UFaerieEquipmentManager::UFaerieEquipmentManager()
{
	PrimaryComponentTick.bCanEverTick = false;
	SetIsReplicatedByDefault(true);
	bReplicateUsingRegisteredSubObjectList = true;
}

void UFaerieEquipmentManager::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	FDoRepLifetimeParams Params;
	Params.bIsPushBased = true;
	DOREPLIFETIME_WITH_PARAMS_FAST(ThisClass, Slots, Params)
}

void UFaerieEquipmentManager::InitializeComponent()
{
	Super::InitializeComponent();

	AddDefaultSlots();
}

void UFaerieEquipmentManager::OnComponentCreated()
{
	Super::OnComponentCreated();

	if (!IsTemplate() && GetWorld()->HasBegunPlay())
	{
		AddDefaultSlots();
	}
}

void UFaerieEquipmentManager::ReadyForReplication()
{
	Super::ReadyForReplication();

	AddSubobjectsForReplication();
}

void UFaerieEquipmentManager::BeginPlay()
{
	Super::BeginPlay();

	// Initialize all existing containers once.
	FMassEntityManager& EntityManager = ItemData::GetFaerieEntityManagerChecked(GetWorld());
	for (const TObjectPtr<UFaerieItemStackContainer>& Slot : Slots)
	{
		Slot->InitializeContainer(EntityManager);
	}
}

void UFaerieEquipmentManager::AddDefaultSlots()
{
	if (!Slots.IsEmpty())
	{
		// Default slots already added
		return;
	}

	FMassEntityManager& EntityManager = ItemData::GetFaerieEntityManagerChecked(GetWorld());
	for (const FFaerieEquipmentDefaultSlot& Element : InstanceDefaultSlots)
	{
		AddSlotImpl(EntityManager, Element.SlotConfig);
	}
}

void UFaerieEquipmentManager::AddSubobjectsForReplication()
{
	AActor* Owner = GetOwner();
	check(Owner);

	if (!Owner->HasAuthority()) return;

	if (!Owner->IsUsingRegisteredSubObjectList())
	{
		UE_LOGF(LogFaerieEquipment, Warning,
			"Owner of Equipment Manager '%ls' does not replicate SubObjectList. Component will not be replicated correctly!", *Owner->GetName())
	}
	else
	{
		for (TObjectPtr<UFaerieItemStackContainer>& Slot : Slots)
		{
			if (IsValid(Slot))
			{
				GetOwner()->AddReplicatedSubObject(Slot);
			}
		}

		// Make slots replicate once
		MARK_PROPERTY_DIRTY_FROM_NAME(ThisClass, Slots, this)
	}
}

void UFaerieEquipmentManager::OnDataChangeEvent(const FFaerieItemProxy& Proxy, const FFaerieInventoryTag Tag)
{
	BroadcastSlotEvent(Proxy, Inventory::Tags::ReplicationEdit);
}

void UFaerieEquipmentManager::BroadcastSlotEvent(const FFaerieItemProxy& Proxy, const FFaerieInventoryTag Event)
{
	OnEquipmentSlotEventNative.Broadcast(Proxy, Event);
	OnEquipmentChangedEvent.Broadcast(Proxy, Event);
}

UFaerieItemStackContainer* UFaerieEquipmentManager::AddSlotImpl(FMassEntityManager& EntityManager, const FFaerieEquipmentSlotConfig& Config)
{
	if (UFaerieItemStackContainer* NewSlot = NewObject<UFaerieItemStackContainer>(this);
		ensure(IsValid(NewSlot)))
	{
		AActor* Owner = GetOwner();

		if (Config.SlotID.IsValid())
		{
			NewSlot->WriteContainerData(EntityManager, FFaerieContainerDataSlotTag::StaticStruct(),
				[Config](const FStructView Data)
				{
					Data.Get<FFaerieContainerDataSlotTag>().SlotTag = Config.SlotID;
				}, true);
		}

		if (IsValid(Config.SlotDescription))
		{
			NewSlot->WriteContainerData(EntityManager, FFaerieItemContainerContentFilter::StaticStruct(),
				[Config](const FStructView Data)
				{
					Data.Get<FFaerieItemContainerContentFilter>().Filter = Config.SlotDescription->Template;
				}, true);
		}

		if (Config.SingleItemSlot)
		{
			NewSlot->WriteContainerData(EntityManager, FFaerieItemContainerCountLimit::StaticStruct(),
				[](const FStructView Data)
				{
					Data.Get<FFaerieItemContainerCountLimit>().SetMaxInstanceCount(1).SetCountChildItems(false);
				}, true);
		}

		MARK_PROPERTY_DIRTY_FROM_NAME(ThisClass, Slots, this)
		Slots.Add(NewSlot);
		Owner->AddReplicatedSubObject(NewSlot);
		NewSlot->InitializeContainer(EntityManager);

		NewSlot->GetContentChangedEvent().AddUObject(this, &ThisClass::OnDataChangeEvent);

		NewSlot->SetParentExtensions(this);

		BroadcastSlotEvent(FFaerieItemProxy(EntityManager.AsShared(), NewSlot), Equipment::Tags::SlotCreated);

		return NewSlot;
	}

	return nullptr;
}

const UFaerieItemStackContainer* UFaerieEquipmentManager::FindSlotImpl(const FMassEntityManager& EntityManager, const FFaerieSlotTag SlotTag, const bool bRecursive) const
{
	for (const TObjectPtr<UFaerieItemStackContainer>& Slot : Slots)
	{
		if (!IsValid(Slot)) continue;
		const FFaerieContainerDataSlotTag& DataSlotTag = Slot->ReadContainerDataChecked<FFaerieContainerDataSlotTag>(EntityManager);
		if (DataSlotTag.SlotTag == SlotTag)
		{
			return Slot;
		}
	}

	if (bRecursive)
	{
		for (const TObjectPtr<UFaerieItemStackContainer>& Slot : Slots)
		{
			if (!IsValid(Slot)) continue;
			if (const UFaerieItemStackContainer* ChildSlot = FindSubSlotImpl(Slot, EntityManager, SlotTag, true))
			{
				return ChildSlot;
			}
		}
	}

	return nullptr;
}

const UFaerieItemStackContainer* UFaerieEquipmentManager::FindSubSlotImpl(const UFaerieItemStackContainer* ParentSlot,
	const FMassEntityManager& EntityManager, const FFaerieSlotTag SlotTag, const bool bRecursive)
{
	if (!ParentSlot->IsFilled())
	{
		return nullptr;
	}

	const FMassEntityHandle SlotItem = ParentSlot->GetEntityHandle();
	if (!SlotItem.IsSet() || !ItemData::IsMutable(EntityManager, SlotItem))
	{
		// If the item is not mutable, it will never contain children.
		return nullptr;
	}

	TArray<TNotNull<UFaerieItemStackContainer*>> Children;
	Equipment::SlotFilter.Emit(EntityManager, SlotItem, Children);

	for (const TNotNull<UFaerieItemStackContainer*> Child : Children)
	{
		const FGameplayTag ChildSlotTag = Child->ReadContainerDataChecked<FFaerieContainerDataSlotTag>(EntityManager).SlotTag;
		if (ChildSlotTag == SlotTag)
		{
			return Child;
		}
	}

	if (bRecursive)
	{
		for (const TNotNull<UFaerieItemStackContainer*> Child : Children)
		{
			if (const UFaerieItemStackContainer* ChildSlot = FindSubSlotImpl(Child, EntityManager, SlotTag, true))
			{
				return ChildSlot;
			}
		}
	}

	return nullptr;
}

FFaerieEquipmentSaveData UFaerieEquipmentManager::MakeSaveData(const FMassEntityManager& EntityManager, const Container::FSaveParams Params) const
{
	FFaerieEquipmentSaveData ManagerSaveData;

	// This is copied from RavelExtensionData, since we can't use that function (yet)
	ExtensionData.ForEach([this, &SaveData = ManagerSaveData.ExtensionData](const FConstStructView Element)
		{
			static constexpr bool IncludeNoExportTypes = false;

			// Skip NoExport types.
			if (Element.GetScriptStruct()->IsChildOf<Container::FNoExport>() && !IncludeNoExportTypes)
			{
				return EIteration::Continue;
			}

			SaveData.Add(FInstancedStruct(Element));
			return EIteration::Continue;
		});

	ManagerSaveData.PerSlotData.Reserve(Slots.Num());
	for (const TObjectPtr<UFaerieItemStackContainer>& Slot : Slots)
	{
		FFaerieSimpleItemStackSaveData& SlotData = ManagerSaveData.PerSlotData.AddDefaulted_GetRef();
		Slot->MakeSaveData(EntityManager, SlotData, Params);
	}

	return ManagerSaveData;
}

void UFaerieEquipmentManager::LoadSaveData(FMassEntityManager& EntityManager, const FFaerieEquipmentSaveData& SaveData, const Container::FLoadParams Params)
{
	// This is copied from UnravelExtensionData, since we can't use that function (yet)
	for (const FInstancedStruct& Element : SaveData.ExtensionData)
	{
		ExtensionData.InstallExtension(EntityManager, Element);
	}

	MARK_PROPERTY_DIRTY_FROM_NAME(ThisClass, Slots, this);
	Slots.Reset();

	for (const FFaerieSimpleItemStackSaveData& PerSlotDatum : SaveData.PerSlotData)
	{
		// Extract SlotTag from ExtensionData
		FFaerieSlotTag SlotTag;
		for (const FInstancedStruct& Element : PerSlotDatum.ExtensionData)
		{
			if (const FFaerieContainerDataSlotTag* AsSlotTag = Element.GetPtr<FFaerieContainerDataSlotTag>())
			{
				SlotTag = AsSlotTag->SlotTag;
			}
		}
		if (!SlotTag.IsValid()) continue;

		// Find or create slot for this ID.
		UFaerieItemStackContainer* EquipmentSlot = FindSlot(EntityManager, SlotTag);
		if (!IsValid(EquipmentSlot))
		{
			EquipmentSlot = AddSlotImpl(EntityManager, FFaerieEquipmentSlotConfig());
		}
		check(IsValid(EquipmentSlot))

		EquipmentSlot->LoadSaveData(EntityManager, PerSlotDatum, Params);
	}
}

void UFaerieEquipmentManager::AddSlot(const FFaerieEquipmentSlotConfig& Config)
{
	if (!Config.SlotID.IsValid()) return;
	FMassEntityManager& EntityManager = ItemData::GetFaerieEntityManagerChecked(GetWorld());
	AddSlotImpl(EntityManager, Config);
}

bool UFaerieEquipmentManager::RemoveSlot(const FFaerieSlotTag Slot)
{
	FMassEntityManager& EntityManager = ItemData::GetFaerieEntityManagerChecked(GetWorld());
	UFaerieItemStackContainer* Slot_Obj = FindSlot(EntityManager, Slot, true);
	if (!IsValid(Slot_Obj))
	{
		return false;
	}

	if (Slots.Remove(Slot_Obj))
	{
		BroadcastSlotEvent(FFaerieItemProxy(EntityManager.AsShared(), Slot_Obj), Equipment::Tags::SlotDeleted);

		Slot_Obj->ClearParentExtensions();

		MARK_PROPERTY_DIRTY_FROM_NAME(ThisClass, Slots, this)
		Slot_Obj->DeinitializeContainer(EntityManager);
		GetOwner()->RemoveReplicatedSubObject(Slot_Obj);

		Slot_Obj->GetContentChangedEvent().RemoveAll(this);

		return true;
	}

	return false;
}

bool UFaerieEquipmentManager::TrySwapSlots(const FFaerieSlotTag SlotA, const FFaerieSlotTag SlotB)
{
	FMassEntityManager& EntityManager = ItemData::GetFaerieEntityManagerChecked(GetWorld());
	UFaerieItemStackContainer* SlotA_Obj = FindSlot(EntityManager, SlotA, true);
	UFaerieItemStackContainer* SlotB_Obj = FindSlot(EntityManager, SlotB, true);
	if (!IsValid(SlotA_Obj) || !IsValid(SlotB_Obj))
	{
		return false;
	}

	if (SlotB_Obj->IsFilled() && !SlotA_Obj->CouldSetInSlot(EntityManager, FFaerieItemProxy(EntityManager.AsShared(), SlotB_Obj))) return false;
	if (SlotA_Obj->IsFilled() && !SlotB_Obj->CouldSetInSlot(EntityManager, FFaerieItemProxy(EntityManager.AsShared(), SlotA_Obj))) return false;

	const FFaerieUnownedItemStack ContentA = SlotA_Obj->TakeItemFromSlot(EntityManager, ItemData::EntireStack,
															 Inventory::Tags::RemovalMoving);
	const FFaerieUnownedItemStack ContentB = SlotB_Obj->TakeItemFromSlot(EntityManager, ItemData::EntireStack,
															 Inventory::Tags::RemovalMoving);

	// Use Impl version to bypass redundant checks to CanSetInSlot
	if (ContentA.IsValid())
	{
		SlotB_Obj->SetStoredItem_Impl(EntityManager, ContentA);
	}
	if (ContentB.IsValid())
	{
		SlotA_Obj->SetStoredItem_Impl(EntityManager, ContentB);
	}

	return true;
}

TArray<UObject*> UFaerieEquipmentManager::GetProxyObjects() const
{
	TArray<UObject*> Proxies;
	Proxies.Reserve(Slots.Num());
	for (UObject* Slot : Slots)
	{
		Proxies.Add(Slot);
	}
	return Proxies;
}

const UFaerieItemStackContainer* UFaerieEquipmentManager::FindSlot(const FFaerieSlotTag SlotID, const bool Recursive) const
{
	const FMassEntityManager& EntityManager = ItemData::GetFaerieEntityManagerChecked(GetWorld());
	return FindSlotImpl(EntityManager, SlotID, Recursive);
}

const UFaerieItemStackContainer* UFaerieEquipmentManager::FindSlot(const FMassEntityManager& EntityManager, const FFaerieSlotTag SlotID, const bool Recursive) const
{
	return FindSlotImpl(EntityManager, SlotID, Recursive);
}

UFaerieItemStackContainer* UFaerieEquipmentManager::FindSlot(const FMassEntityManager& EntityManager, const FFaerieSlotTag SlotID, const bool Recursive)
{
	return const_cast<UFaerieItemStackContainer*>(FindSlotImpl(EntityManager, SlotID, Recursive));
}

FFaerieItemProxy UFaerieEquipmentManager::FindSlotProxy(const FFaerieSlotTag SlotID, const bool Recursive) const
{
	FMassEntityManager& EntityManager = ItemData::GetFaerieEntityManagerChecked(GetWorld());
	return FFaerieItemProxy(EntityManager.AsShared(), FindSlotImpl(EntityManager, SlotID, Recursive));
}

void UFaerieEquipmentManager::WriteContainerData(FMassEntityManager& EntityManager, const TNotNull<const UScriptStruct*> Type,
												 const TFunctionRef<void(FStructView)>& Functor)
{
	Functor(ExtensionData.AddOrGetRef(EntityManager, Type));
}

TArray<FFaerieItemContainerPath> UFaerieEquipmentManager::GetAllContainerPaths() const
{
	SCOPE_CYCLE_COUNTER(STAT_Equipment_BuildPaths);

	const UWorld* World = GetWorld();
	if (!ItemData::HasFaerieEntityManagerBeenAssigned(World))
	{
		FFrame::KismetExecutionMessage(TEXT("No Entity Manager assigned to handle UFaerieEquipmentManager::GetAllContainerPaths"), ELogVerbosity::Error);
		return {};
	}

	const FMassEntityManager& EntityManager = ItemData::GetFaerieEntityManagerChecked(World);

	TArray<FFaerieItemContainerPath> OutPaths;
	OutPaths.Reserve(Slots.Num());
	for (const TObjectPtr<UFaerieItemStackContainer>& Slot : Slots)
	{
		if (Slot->IsFilled())
		{
			const FFaerieItemProxy Proxy(EntityManager.AsShared(), Slot);
			if (Proxy.IsMutable())
			{
				FFaerieItemContainerPath::BuildChildrenPaths(&EntityManager, Slot, OutPaths);
			}
		}
	}

	return OutPaths;
}

void UFaerieEquipmentManager::PrintSlotDebugInfo() const
{
#if !UE_BUILD_SHIPPING
	for (const TObjectPtr<UFaerieItemStackContainer>& Slot : Slots)
	{
		///
	}
#endif
}
