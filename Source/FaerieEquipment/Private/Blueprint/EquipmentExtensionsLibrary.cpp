// Copyright Guy (Drakynfly) Lundvall. All Rights Reserved.

#include "EquipmentExtensionsLibrary.h"
#include "EntityManagerHelpers.h"
#include "FaerieEquipmentManager.h"
#include "FaerieEquipmentSlotStructs.h"
#include "FaerieItemContainerBase.h"

#include "Capacity/InventoryCapacityExtension.h"

#include "Extensions/ContentHashExtension.h"

#include "Visualizer/EquipmentVisualizationUpdater.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(EquipmentExtensionsLibrary)

using namespace Faerie;

FFaerieSlotTag UFaerieEquipmentExtensionsLibrary::GetContainerSlotTag(UFaerieItemContainerBase* Container)
{
	const FMassEntityManager& EntityManager = ItemData::GetFaerieEntityManagerChecked(Container->GetWorld());
	if (const FFaerieContainerDataSlotTag* TagData = Container->ReadContainerData<FFaerieContainerDataSlotTag>(EntityManager))
	{
		return TagData->SlotTag;
	}
	return FFaerieSlotTag();
}

void UFaerieEquipmentExtensionsLibrary::GetChildItemInSlot(const FFaerieItemProxy& Proxy, FFaerieSlotTag SlotTag,
	FFaerieItemProxy& FoundChild, const bool Recursive)
{
	if (!Proxy.HasValidStack())
	{
		FFrame::KismetExecutionMessage(TEXT("Invalid Proxy passed to UFaerieEquipmentExtensionsLibrary::GetChildItemInSlot"), ELogVerbosity::Error);
		return;
	}

	// Only mutable items have children, so we can early-out if it's not.
	if (!Proxy.IsMutable()) return;

	const TSharedPtr<const FMassEntityManager>& EntityManager = Proxy.GetEntityManager();
	if (!EntityManager)
	{
		FFrame::KismetExecutionMessage(TEXT("No Entity Manager assigned to handle UFaerieEquipmentExtensionsLibrary::GetChildItemInSlot"), ELogVerbosity::Error);
		return;
	}

	auto CheckContainer = [&EntityManager, SlotTag, &FoundChild](const TNotNull<UFaerieItemStackContainer*> Container)
	{
		if (const FFaerieContainerDataSlotTag* TagData = Container->ReadContainerData<FFaerieContainerDataSlotTag>(*EntityManager))
		{
			if (TagData->SlotTag == SlotTag)
			{
				FoundChild = FFaerieItemProxy(EntityManager, Container);
				return EIteration::Break;
			}
		}
		return EIteration::Continue;
	};

	if (Recursive)
	{
		SubObject::ForEachContainerInInstanceDirect_Stack(*EntityManager.Get(), Proxy.GetEntityHandle(), CheckContainer);
	}
	else
	{
		SubObject::ForEachContainerInInstanceRecursive_Stack(*EntityManager.Get(), Proxy.GetEntityHandle(), CheckContainer);
	}
}

UFaerieVisualSlotConfiguration* UFaerieEquipmentExtensionsLibrary::GetVisualSlotConfiguration(
	UFaerieItemContainerBase* Container)
{
	const FMassEntityManager& EntityManager = ItemData::GetFaerieEntityManagerChecked(Container->GetWorld());
	if (const FFaerieContainerExtensionVisualUpdater* VisualUpdater = Container->ReadContainerData<FFaerieContainerExtensionVisualUpdater>(EntityManager, true))
	{
		return VisualUpdater->Config;
	}
	return nullptr;
}

UFaerieItemContainerCapacityView* UFaerieEquipmentExtensionsLibrary::GetOrCreateCapacityView_EquipmentManager(
	UFaerieEquipmentManager* Manager)
{
	if (!IsValid(Manager))
	{
		FFrame::KismetExecutionMessage(TEXT("Invalid Manager passed to UFaerieEquipmentExtensionsLibrary::GetOrCreateCapacityView_EquipmentManager"), ELogVerbosity::Error);
		return nullptr;
	}

	if (!ItemData::HasFaerieEntityManagerBeenAssigned(Manager->GetWorld()))
	{
		FFrame::KismetExecutionMessage(TEXT("No Entity Manager assigned to handle UFaerieEquipmentExtensionsLibrary::GetOrCreateCapacityView_EquipmentManager"), ELogVerbosity::Error);
		return nullptr;
	}

	FMassEntityManager& EntityManager = ItemData::GetFaerieEntityManagerChecked(Manager->GetWorld());

	UFaerieItemContainerCapacityView* View = NewObject<UFaerieItemContainerCapacityView>(Manager);
	View->InitializeView(EntityManager, Content::FContainerCapacityViewFragment::StaticStruct(), Manager);

	return View;
}

UFaerieContainerContentHashView* UFaerieEquipmentExtensionsLibrary::GetOrCreateContentHashView_EquipmentManager(
	UFaerieEquipmentManager* Manager)
{
	if (!IsValid(Manager))
	{
		FFrame::KismetExecutionMessage(TEXT("Invalid Manager passed to UFaerieEquipmentExtensionsLibrary::GetOrCreateContentHashView_EquipmentManager"), ELogVerbosity::Error);
		return nullptr;
	}

	if (!ItemData::HasFaerieEntityManagerBeenAssigned(Manager->GetWorld()))
	{
		FFrame::KismetExecutionMessage(TEXT("No Entity Manager assigned to handle UFaerieEquipmentExtensionsLibrary::GetOrCreateContentHashView_EquipmentManager"), ELogVerbosity::Error);
		return nullptr;
	}

	auto& EntityManager = ItemData::GetFaerieEntityManagerChecked(Manager->GetWorld());

	UFaerieContainerContentHashView* View = NewObject<UFaerieContainerContentHashView>(Manager);
	View->InitializeView(EntityManager, Content::FContentHashViewFragment::StaticStruct(), Manager);

	return View;
}
