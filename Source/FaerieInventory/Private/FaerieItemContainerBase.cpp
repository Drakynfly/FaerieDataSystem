// Copyright Guy (Drakynfly) Lundvall. All Rights Reserved.

#include "FaerieItemContainerBase.h"
#include "AssetLoadFlagFixer.h"
#include "EntityManagerHelpers.h"
#include "FaerieContainerEvent.h"
#include "FaerieContainerFilter.h"
#include "FaerieMassFragmentAccessors.h"
#include "FaerieItemEvent.h"
#include "FaerieItemExportData.h"
#include "ItemContainerExtensionBase.h"
#include "MassCommandBuffer.h"

#include "Actions/FaerieInventoryClient.h"

#include "Fragments/ContainerMetadataFragment.h"

#include "GameFramework/Actor.h"
#include "Net/UnrealNetwork.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(FaerieItemContainerBase)

using namespace Faerie;

void FFaerieItemContainerExtensions::PreStackReplicatedRemove(
	const FFaerieItemContainerExtensionStorageElement& Element) const
{
}

void FFaerieItemContainerExtensions::PostStackReplicatedAdd(
	const FFaerieItemContainerExtensionStorageElement& Element) const
{
}

void FFaerieItemContainerExtensions::PostStackReplicatedChange(
	const FFaerieItemContainerExtensionStorageElement& Element) const
{
}

FFaerieItemContainerExtensions* FFaerieItemContainerExtensions::GetParentExtensions() const
{
	if (ChangeListener)
	{
		if (auto Parent = Cast<IFaerieTempInterfaceForGettingParentExtensions>(ChangeListener->ParentThatImplementsExtensions))
		{
			return Parent->GetExtensions();
		}
	}
	return nullptr;
}

FConstStructView FFaerieItemContainerExtensions::Find(const TNotNull<const UScriptStruct*> Type, const bool RecurseParents) const
{
	for (const FFaerieItemContainerExtensionStorageElement& Item : Items)
	{
		if (Item.ExtensionStruct.GetScriptStruct() == Type)
		{
			return Item.ExtensionStruct;
		}
	}

	if (RecurseParents)
	{
		if (FFaerieItemContainerExtensions* Parent = GetParentExtensions())
		{
			return Parent->Find(Type, true);
		}
	}

	return FConstStructView();
}

FStructView FFaerieItemContainerExtensions::Find(const TNotNull<const UScriptStruct*> Type, const bool RecurseParents)
{
	for (FFaerieItemContainerExtensionStorageElement& Item : Items)
	{
		if (Item.ExtensionStruct.GetScriptStruct() == Type)
		{
			return Item.ExtensionStruct;
		}
	}

	if (RecurseParents)
	{
		if (FFaerieItemContainerExtensions* Parent = GetParentExtensions())
		{
			return Parent->Find(Type, true);
		}
	}

	return FStructView();
}

void FFaerieItemContainerExtensions::InstallExtension(FMassEntityManager& EntityManager, const FConstStructView Value)
{
	auto& Element = [this, &Value]() -> FFaerieItemContainerExtensionStorageElement&
	{
		for (FFaerieItemContainerExtensionStorageElement& Element : Items)
		{
			if (Element.ExtensionStruct.GetScriptStruct() == Value.GetScriptStruct())
			{
				return Element;
			}
		}
		return Items.AddDefaulted_GetRef();
	}();

	Element.ExtensionStruct = Value;

	if (FFaerieItemContainerExtensionBase* Extension = Element.ExtensionStruct.GetMutablePtr<FFaerieItemContainerExtensionBase>())
	{
		// We need to re-initialize transient data after writing over the value with a new struct.
		if (ChangeListener) // @Todo ChangeListener should always be valid, this is temporary until the EquipmentManager situation is resolved
		{
			Extension->CacheTransientData(EntityManager, ChangeListener);
		}
	}

	MarkItemDirty(Element);
}

FInstancedStruct& FFaerieItemContainerExtensions::AddOrGetRef(FMassEntityManager& EntityManager, const TNotNull<const UScriptStruct*> Type, EWriteContainerDataFlag* OutFlag)
{
	auto& Element = [this, Type, &OutFlag]() -> FFaerieItemContainerExtensionStorageElement&
	{
		for (FFaerieItemContainerExtensionStorageElement& Element : Items)
		{
			if (Element.ExtensionStruct.GetScriptStruct() == Type)
			{
				if (OutFlag)
				{
					*OutFlag = None;
				}
				return Element;
			}
		}
		if (OutFlag)
		{
			*OutFlag = Created;
		}
		return Items.AddDefaulted_GetRef();
	}();

	Element.ExtensionStruct.InitializeAs(Type);

	if (FFaerieItemContainerExtensionBase* Extension = Element.ExtensionStruct.GetMutablePtr<FFaerieItemContainerExtensionBase>())
	{
		// Initialize transient data after creating the extension.
		Extension->CacheTransientData(EntityManager, ChangeListener);
	}
	MarkItemDirty(Element);

	return Element.ExtensionStruct;
}

void FFaerieItemContainerExtensions::Remove(const int32 Index)
{
	Items.RemoveAt(Index);

	// Notify clients of this removal.
	MarkArrayDirty();
}

void FFaerieItemContainerExtensions::Reset()
{
	Items.Empty();
	MarkArrayDirty();
}

void FFaerieItemContainerExtensions::ForEach(const TFunctionRef<EIteration(FConstStructView)>& Functor) const
{
	for (const FFaerieItemContainerExtensionStorageElement& Item : Items)
	{
		if (!Item.ExtensionStruct.IsValid()) continue;

		switch (Functor(Item.ExtensionStruct))
		{
		case EIteration::Break:
			// Exit loop
			return;
		case EIteration::Continue:
			break;
		}
	}
}

void FFaerieItemContainerExtensions::ForEachMutable(const TFunctionRef<EIteration(FStructView)>& Functor)
{
	for (FFaerieItemContainerExtensionStorageElement& Item : Items)
	{
		if (!Item.ExtensionStruct.IsValid()) continue;

		switch (Functor(Item.ExtensionStruct))
		{
		case EIteration::Break:
			// Exit loop
			return;
		case EIteration::Continue:
			break;
		}
	}
}

void FFaerieItemContainerExtensions::ForEach_Recursive(
	const TFunctionRef<EIteration(FConstStructView)>& Functor, bool& RecursingParents) const
{
	for (const FFaerieItemContainerExtensionStorageElement& Item : Items)
	{
		if (!Item.ExtensionStruct.IsValid()) continue;

		switch (Functor(Item.ExtensionStruct))
		{
		case EIteration::Break:
			// Exit loop
			return;
		case EIteration::Continue:
			break;
		}
	}

	RecursingParents = true;
	if (FFaerieItemContainerExtensions* Parent = GetParentExtensions())
	{
		Parent->ForEach_Recursive(Functor, RecursingParents);
	}
}

void FFaerieItemContainerExtensions::ForEachMutable_Recursive(
	const TFunctionRef<EIteration(FStructView)>& Functor, bool& RecursingParents)
{
	for (FFaerieItemContainerExtensionStorageElement& Item : Items)
	{
		if (!Item.ExtensionStruct.IsValid()) continue;

		switch (Functor(Item.ExtensionStruct))
		{
		case EIteration::Break:
			// Exit loop
			return;
		case EIteration::Continue:
			break;
		}
	}

	RecursingParents = true;
	if (FFaerieItemContainerExtensions* Parent = GetParentExtensions())
	{
		Parent->ForEachMutable_Recursive(Functor, RecursingParents);
	}
}

UFaerieItemContainerBase::UFaerieItemContainerBase()
{
}

void UFaerieItemContainerBase::PostInitProperties()
{
	Super::PostInitProperties();

	// Bind replication functions out into this class.
	ExtensionData.ChangeListener = this;
}

void UFaerieItemContainerBase::GetLifetimeReplicatedProps(TArray<class FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(ThisClass, ExtensionData)

	FDoRepLifetimeParams Params;
	Params.bIsPushBased = true;
	DOREPLIFETIME_WITH_PARAMS_FAST(ThisClass, ParentThatImplementsExtensions, Params)
}

void UFaerieItemContainerBase::InitializeContainer(FMassEntityManager& EntityManager)
{
	ensureAlwaysMsgf(!Faerie::Utils::HasLoadFlag(this),
		TEXT("Containers must not be assets loaded from disk. (DuplicateObjectFromDiskForReplication or ClearLoadFlags can fix this)"
			LINE_TERMINATOR
			"	Failing Container: '%s'"), *GetFullName());
	RefreshExtensionTransientData(EntityManager);
}

FFaerieItemExportData UFaerieItemContainerBase::ExportItemData(const FMassEntityManager& EntityManager, const FMassEntityHandle Item) const
{
	static constexpr ItemData::EMassFragmentExportOptions ExportOptions = ItemData::EMassFragmentExportOptions::OnlyFaerieMassFragments;

	FFaerieItemExportData ExportData;
	ItemData::ExportFragmentData(EntityManager, Item, ExportData, ExportOptions);
	return ExportData;
}

FMassEntityHandle UFaerieItemContainerBase::ImportItemData(FMassEntityManager& EntityManager, const FFaerieItemExportData& ExportData)
{
	return ItemData::ImportFragmentData(EntityManager, ExportData);
}

#if FAERIE_DEBUG
TAutoConsoleVariable<bool> CVarIncludeNoExportTypesInExtensionDataRavel(
	TEXT("fae.IncludeNoExportTypesInExtensionDataRavel"),
	false,
	TEXT("Enable to track down bugs in container ExtensionData."));
#endif

void UFaerieItemContainerBase::RavelExtensionData(const FMassEntityManager& EntityManager, TAdderRef<FInstancedStruct> SaveData) const
{
	ExtensionData.ForEach([this, &SaveData](const FConstStructView Element)
		{
#if FAERIE_DEBUG
			const bool IncludeNoExportTypes = CVarIncludeNoExportTypesInExtensionDataRavel.GetValueOnGameThread();
#else
			static constexpr bool IncludeNoExportTypes = false;
#endif

			// Skip NoExport types.
			if (Element.GetScriptStruct()->IsChildOf<Container::FNoExport>() && !IncludeNoExportTypes)
			{
				return EIteration::Continue;
			}

			SaveData.Add(FInstancedStruct(Element));
			return EIteration::Continue;
		});
}

void UFaerieItemContainerBase::UnravelExtensionData(FMassEntityManager& EntityManager, const TConstArrayView<FInstancedStruct> SaveData)
{
	for (const FInstancedStruct& Element : SaveData)
	{
		ExtensionData.InstallExtension(EntityManager, Element);
	}
}

void UFaerieItemContainerBase::OnItemDataChanged(FMassEntityManager& EntityManager, const FMassEntityHandle Item, const FGameplayTag EditTag)
{
}

// Note: Implementations for these PURE_VIRTUAL need to be here because TUniquePtr complains about their dtors if they are forward declared.
TUniquePtr<Container::IEntryIterator> UFaerieItemContainerBase::CreateEntryIterator() const
	PURE_VIRTUAL(UFaerieItemContainerBase::CreateEntryIterator, return nullptr; )

TUniquePtr<Container::IAddressIterator> UFaerieItemContainerBase::CreateAddressIterator() const
	PURE_VIRTUAL(UFaerieItemContainerBase::CreateAddressIterator, return nullptr; )

TUniquePtr<Container::IAddressIterator> UFaerieItemContainerBase::CreateSingleEntryIterator(FFaerieEntryKey Key) const
	PURE_VIRTUAL(UFaerieItemContainerBase::CreateSingleEntryIterator, return nullptr; )

void UFaerieItemContainerBase::WriteContainerData(FMassEntityManager& EntityManager, const TNotNull<const UScriptStruct*> Type, const TFunctionRef<void(FStructView, FFaerieItemContainerExtensions::EWriteContainerDataFlag)>& Functor, const bool CreateIfMissing)
{
	FFaerieItemContainerExtensions::EWriteContainerDataFlag DataFlag;
	if (CreateIfMissing)
	{
		FInstancedStruct& Element = ExtensionData.AddOrGetRef(EntityManager, Type, &DataFlag);
		Functor(Element, DataFlag);
	}
	else
	{
		if (const FStructView ElementView = ExtensionData.Find(Type, false);
			ElementView.IsValid())
		{
			Functor(ElementView, FFaerieItemContainerExtensions::EWriteContainerDataFlag::None);
		}
	}
}

void UFaerieItemContainerBase::WriteContainerData(FMassEntityManager& EntityManager, const TNotNull<const UScriptStruct*> Type, const TFunctionRef<void(FStructView)>& Functor, const bool CreateIfMissing)
{
	FFaerieItemContainerExtensions::EWriteContainerDataFlag DataFlag;
	if (CreateIfMissing)
	{
		FInstancedStruct& Element = ExtensionData.AddOrGetRef(EntityManager, Type, &DataFlag);
		Functor(Element);
	}
	else
	{
		if (const FStructView ElementView = ExtensionData.Find(Type, false);
			ElementView.IsValid())
		{
			Functor(ElementView);
		}
	}
}

bool UFaerieItemContainerBase::HasContainerData(const FMassEntityManager& EntityManager, const TNotNull<const UScriptStruct*> Type, const bool RecurseParents) const
{
	if (const FConstStructView Value = ExtensionData.Find(Type, RecurseParents);
		Value.IsValid())
	{
		return true;
	}

	return false;
}

FConstStructView UFaerieItemContainerBase::ReadContainerData(const FMassEntityManager& EntityManager, const TNotNull<const UScriptStruct*> Type, const bool RecurseParents) const
{
	if (const FConstStructView Value = ExtensionData.Find(Type, RecurseParents);
		Value.IsValid())
	{
		return Value;
	}

	return FConstStructView();
}

void UFaerieItemContainerBase::SetParentExtensions(const TNotNull<IFaerieTempInterfaceForGettingParentExtensions*> Obj)
{
	ParentThatImplementsExtensions = Cast<UObject>(Obj);
	MARK_PROPERTY_DIRTY_FROM_NAME(ThisClass, ParentThatImplementsExtensions, this);
}

void UFaerieItemContainerBase::ClearParentExtensions()
{
	ParentThatImplementsExtensions = nullptr;
	MARK_PROPERTY_DIRTY_FROM_NAME(ThisClass, ParentThatImplementsExtensions, this);
}

void UFaerieItemContainerBase::RefreshExtensionTransientData(FMassEntityManager& EntityManager)
{
	// Note: Not recursive, we only init *our* own extensions, not our parents.
	ExtensionData.ForEachMutable([this, &EntityManager](const FStructView Element)
		{
			if (FFaerieItemContainerExtensionBase* AsExtensionBase = Element.GetPtr<FFaerieItemContainerExtensionBase>())
			{
				AsExtensionBase->CacheTransientData(EntityManager, this);
			}
			return EIteration::Continue;
		});
}

bool UFaerieItemContainerBase::AllowsAddition(const FMassEntityManager& EntityManager,
	const Utils::TArrayAdapter<FFaerieItemProxy>& Proxies, const FFaerieExtensionAllowsAdditionArgs Args,
	const bool DefaultResult) const
{
	TOptional<bool> AllowedByStructs;
	bool RecursingCall = false;
	ExtensionData.ForEach_Recursive([this, Proxies, &RecursingCall, Args, &AllowedByStructs, &EntityManager](const FConstStructView Element)
		{
			if (const FFaerieItemContainerExtensionBase* AsExtensionBase = Element.GetPtr<FFaerieItemContainerExtensionBase>())
			{
				switch (AsExtensionBase->AllowsAddition(EntityManager, this, Proxies, Args, RecursingCall))
				{
				case EFaerieExtensionResponse::Disallowed:
					// Mark disallowance, and exit loop
					AllowedByStructs = false;
					return EIteration::Break;
				case EFaerieExtensionResponse::Allowed:
					AllowedByStructs = true;
					break;
				case EFaerieExtensionResponse::NoExplicitResponse:
					default:
					break;
				}
			}
			return EIteration::Continue;
		}, RecursingCall);

	if (AllowedByStructs.IsSet())
	{
		return AllowedByStructs.GetValue();
	}
	return DefaultResult;
}

bool UFaerieItemContainerBase::AllowsRemoval(const FMassEntityManager& EntityManager, const TNotNull<const Container::IAddressView*> DataView,
	const FFaerieInventoryTag Reason, const bool DefaultResult) const
{
	TOptional<bool> AllowedByStructs;

	// Check this container for permission
	if (auto* ContainerPermissions = ReadContainerData<FFaerieItemContainerClientPermissions>(EntityManager, true))
	{
		if (ContainerPermissions->AllowedActions.HasTag(Reason))
		{
			AllowedByStructs = true;
		}
	}

	// Check the item for permission overrides.
	if (const TConstStructView<FFaerieContainerMetadataFragment> Metadata = Faerie::ItemData::GetItemDataOrDefault<FFaerieContainerMetadataFragment>(EntityManager, DataView->GetEntityHandle());
		Metadata.IsValid())
	{
		if (Metadata->AllowedActions.HasTag(Reason))
		{
			AllowedByStructs = true;
		}
		if (Metadata->DisallowedActions.HasTag(Reason))
		{
			// Exit immediately, no need to check extension data.
			return false;
		}
	}

	bool RecursingCall = false;
	ExtensionData.ForEach_Recursive([this, DataView, Reason, &AllowedByStructs, &EntityManager](const FConstStructView Element)
		{
			if (const FFaerieItemContainerExtensionBase* AsExtensionBase = Element.GetPtr<FFaerieItemContainerExtensionBase>())
			{
				switch (AsExtensionBase->AllowsRemoval(EntityManager, this, DataView, Reason))
				{
				case EFaerieExtensionResponse::Disallowed:
					// Mark disallowance, and exit loop
					AllowedByStructs = false;
					return EIteration::Break;
				case EFaerieExtensionResponse::Allowed:
					AllowedByStructs = true;
					break;
				case EFaerieExtensionResponse::NoExplicitResponse:
				default:
					break;
				}
			}
			return EIteration::Continue;
		}, RecursingCall);

	if (AllowedByStructs.IsSet())
	{
		return AllowedByStructs.GetValue();
	}
	return DefaultResult;
}

bool UFaerieItemContainerBase::AllowsEdit(const FMassEntityManager& EntityManager, const TNotNull<const Container::IAddressView*> DataView,
	const FFaerieInventoryTag EditTag, const bool DefaultResult) const
{
	TOptional<bool> AllowedByStructs;

	bool RecursingCall = false;
	ExtensionData.ForEach_Recursive([this, DataView, EditTag, &AllowedByStructs, &EntityManager](const FConstStructView Element)
		{
			if (const FFaerieItemContainerExtensionBase* AsExtensionBase = Element.GetPtr<FFaerieItemContainerExtensionBase>())
			{
				switch (AsExtensionBase->AllowsEdit(EntityManager, this, DataView, EditTag))
				{
				case EFaerieExtensionResponse::Disallowed:
					// Mark disallowance, and exit loop
					AllowedByStructs = false;
					return EIteration::Break;
				case EFaerieExtensionResponse::Allowed:
					AllowedByStructs = true;
					break;
				case EFaerieExtensionResponse::NoExplicitResponse:
				default:
					break;
				}
			}
			return EIteration::Continue;
		}, RecursingCall);

	if (AllowedByStructs.IsSet())
	{
		return AllowedByStructs.GetValue();
	}
	return DefaultResult;
}

void UFaerieItemContainerBase::PostEvent(FMassEntityManager& EntityManager, const Container::FContainerEventPayload& Event)
{
	UE_CLOGF(!Event.DebugCheck(), LogFaerieInventory, Error, "PostEvent: Given Invalid Event to Post")

	FInstancedStruct EventStruct = FInstancedStruct::Make(Event);
	EntityManager.Defer().PushCommand<FMassDeferredCreateCommand>(
		[EventStruct = MoveTemp(EventStruct)](FMassEntityManager& DeferredEntityManager)
		{
			DeferredEntityManager.CreateEntity(MakeConstArrayView(&EventStruct, 1));
		});

	if (const Container::FNestedContainer* Nesting = ReadContainerData<Container::FNestedContainer>(EntityManager))
	{
		// Create an event to tell our owning item that our data has changed.
		// @todo we don't know which fragment type was changed...
		const ItemData::FMutationEvent Payload(Nesting->ItemHandle, ItemData::Tags::FragmentGenericPropertyEdit, Container::FContainerEventPayload::StaticStruct());
		ItemData::PostMutationEvent(EntityManager, Payload);
	}
}

void UFaerieItemContainerBase::PostEventBatch(FMassEntityManager& EntityManager, const TConstArrayView<Container::FContainerEventPayload> Events)
{
	// @Todo can we use a BatchCreateEntity here
	for (const Container::FContainerEventPayload& Event : Events)
	{
		UE_CLOGF(!Event.DebugCheck(), LogFaerieInventory, Error, "PostEventBatch: Given Invalid Event to Post")

		FInstancedStruct EventStruct = FInstancedStruct::Make(Event);
		EntityManager.Defer().PushCommand<FMassDeferredCreateCommand>(
			[EventStruct = MoveTemp(EventStruct)](FMassEntityManager& DeferredEntityManager)
			{
				DeferredEntityManager.CreateEntity(MakeConstArrayView(&EventStruct, 1));
			});
	}

	if (const Container::FNestedContainer* Nesting = ReadContainerData<Container::FNestedContainer>(EntityManager))
	{
		// Create an event to tell our owning item that our data has changed.
		// @todo we don't know which fragment type was changed...
		const ItemData::FMutationEvent Payload(Nesting->ItemHandle, ItemData::Tags::FragmentGenericPropertyEdit, Container::FContainerEventPayload::StaticStruct());
		ItemData::PostMutationEvent(EntityManager, Payload);
	}
}

bool UFaerieItemContainerBase::CanPossess(const FFaerieItemProxy& Proxy) const
{
	return CanPossess(ItemData::GetFaerieEntityManagerChecked(GetWorld()), Proxy);
}

bool UFaerieItemContainerBase::CanRelease(const FFaerieItemProxy& Proxy, const FFaerieInventoryTag Reason) const
{
	return CanRelease(ItemData::GetFaerieEntityManagerChecked(GetWorld()), Proxy, Reason);
}

FFaerieUnownedItemStack UFaerieItemContainerBase::ReleaseCopies(const FFaerieItemProxy& Proxy, const FFaerieInventoryTag Reason, const int32 Copies)
{
	TOptional<FFaerieUnownedItemStack> Result = Release(ItemData::GetFaerieEntityManagerChecked(
		GetWorld()), Proxy, Copies, Reason);
	if (Result.IsSet())
	{
		return Result.GetValue();
	}
	return FFaerieUnownedItemStack();
}
