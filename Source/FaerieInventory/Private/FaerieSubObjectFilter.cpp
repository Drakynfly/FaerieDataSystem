// Copyright Guy (Drakynfly) Lundvall. All Rights Reserved.

#include "FaerieSubObjectFilter.h"
#include "FaerieContainerIterator.h"
#include "FaerieInventoryLog.h"
#include "FaerieMassFragmentAccessors.h"
#include "FaerieItemAsset.h"
#include "FaerieItemStackContainer.h"
#include "FaerieItemStorage.h"

#include "Fragments/FaerieItemStorageFragment.h"

namespace Faerie::SubObject
{
	void GetTemplateContainersInInstanceDirect(const TNotNull<const UFaerieItemAsset*> Item, const TAdderRef<TNotNull<const UFaerieItemContainerBase*>> Containers, const TNotNull<const UClass*> Class)
	{
		if (auto&& StacksFragment = Item->GetDefaultFragment<FFaerieChildStackFragment>();
			StacksFragment.IsValid())
		{
			for (auto&& Slot : StacksFragment->Slots)
			{
				if (IsValid(Slot.Stack) && Slot.Stack.IsA(Class))
				{
					Containers.Add(Slot.Stack);
				}
			}
		}

		if (auto&& StorageFragment = Item->GetDefaultFragment<FFaerieItemStorageFragment>();
			StorageFragment.IsValid())
		{
			const TObjectPtr<UFaerieItemStorage>& ItemStorage = StorageFragment->Storage.Storage;
			if (!IsValid(ItemStorage))
			{
				UE_LOGF(LogFaerieInventory, Error, "Storage invalid in ItemStorageFragment. This fragment should not contain a null container!")
			}
			else
			{
				if (ItemStorage.IsA(Class))
				{
					Containers.Add(ItemStorage);
				}
			}
		}
	}

	void GetTemplateContainersInInstanceRecursive(const TNotNull<const UFaerieItemAsset*> Item, const TAdderRef<TNotNull<const UFaerieItemContainerBase*>> Containers, const TNotNull<const UClass*> Class)
	{
		/*
		 * Most items will not contain more than 3 containers. That allows 1 storage and 2 slots or 3 slots,
		 * which is more than most will have.
		 */
		TArray<TNotNull<const UFaerieItemContainerBase*>, TInlineAllocator<3>> Children;
		GetTemplateContainersInInstanceDirect(Item, Children, Class);
		for (TNotNull<const UFaerieItemContainerBase*>& Child : Children)
		{
			Containers.Add(Child);
			// @Todo implement accessing items in default container fragments
			//for (auto It = Container::ItemRange(EntityManager, Child); It; ++It)
			//{
			//	GetTemplateContainersInInstanceRecursive((*It).GetItemAsset(), Containers, Class);
			//}
		}
	}

	bool HasContainerInInstance_Stack(const FMassEntityManager& EntityManager, const FMassEntityHandle Item, const TNotNull<const UFaerieItemStackContainer*> TestContainer)
	{
		if (auto* StacksFragment = ItemData::GetItemFragment<FFaerieChildStackFragment>(EntityManager, Item))
		{
			for (auto&& Slot : StacksFragment->Slots)
			{
				if (IsValid(Slot.Stack) && Slot.Stack == TestContainer)
				{
					return true;
				}
			}
		}

		return false;
	}

	bool HasContainerInInstance_Storage(const FMassEntityManager& EntityManager, const FMassEntityHandle Item, const TNotNull<const UFaerieItemStorage*> TestContainer)
	{
		if (auto* StorageFragment = ItemData::GetItemFragment<FFaerieItemStorageFragment>(EntityManager, Item))
		{
			const TObjectPtr<UFaerieItemStorage>& ItemStorage = StorageFragment->Storage.Storage;
			if (!IsValid(ItemStorage))
			{
				UE_LOGF(LogFaerieInventory, Error, "Storage invalid in ItemStorageFragment. This fragment should not contain a null container!")
			}
			else
			{
				if (ItemStorage == TestContainer)
				{
					return true;
				}
			}
		}

		return false;
	}

	bool HasContainerInInstance_Recursive(const FMassEntityManager& EntityManager,
		const FMassEntityHandle Item, const TNotNull<const UFaerieItemContainerBase*> TestContainer)
	{
		if (const FFaerieChildStackFragment* StacksFragment = ItemData::GetItemFragment<FFaerieChildStackFragment>(EntityManager, Item))
		{
			for (const FFaerieInlineStackContainer& Slot : StacksFragment->Slots)
			{
				if (IsValid(Slot.Stack) && Slot.Stack == TestContainer)
				{
					return true;
				}

				for (auto It = Container::MutableItemRange(&EntityManager, Slot.Stack); It; ++It)
				{
					if (HasContainerInInstance_Recursive(EntityManager, *It, TestContainer))
					{
						return true;
					}
				}
			}
		}

		if (const FFaerieItemStorageFragment* StorageFragment = ItemData::GetItemFragment<FFaerieItemStorageFragment>(EntityManager, Item))
		{
			const TObjectPtr<UFaerieItemStorage>& ItemStorage = StorageFragment->Storage.Storage;
			if (!IsValid(ItemStorage))
			{
				UE_LOGF(LogFaerieInventory, Error, "Storage invalid in ItemStorageFragment. This fragment should not contain a null container!")
			}
			else
			{
				if (ItemStorage == TestContainer)
				{
					return true;
				}

				for (auto It = Container::MutableItemRange(&EntityManager, ItemStorage); It; ++It)
				{
					if (HasContainerInInstance_Recursive(EntityManager, *It, TestContainer))
					{
						return true;
					}
				}
			}
		}

		return false;
	}

	void ForEachContainerInInstanceDirect_All(const FMassEntityManager& EntityManager, const FMassEntityHandle Item, const TFunctionRef<EIteration(TNotNull<UFaerieItemContainerBase*>)>& Predicate)
	{
		if (auto* StacksFragment = ItemData::GetItemFragment<FFaerieChildStackFragment>(EntityManager, Item))
		{
			for (const FFaerieInlineStackContainer& Slot : StacksFragment->Slots)
			{
				if (IsValid(Slot.Stack))
				{
					if (Predicate(Slot.Stack.Get()) == EIteration::Break)
					{
						return;
					}
				}
			}
		}

		if (auto* StorageFragment = ItemData::GetItemFragment<FFaerieItemStorageFragment>(EntityManager, Item))
		{
			const TObjectPtr<UFaerieItemStorage>& ItemStorage = StorageFragment->Storage.Storage;
			if (!IsValid(ItemStorage))
			{
				UE_LOGF(LogFaerieInventory, Error, "Storage invalid in ItemStorageFragment. This fragment should not contain a null container!")
			}
			else
			{
				if (Predicate(ItemStorage.Get()) == EIteration::Break)
				{
					return;
				}
			}
		}
	}

	void ForEachContainerInInstanceDirect_Stack(const FMassEntityManager& EntityManager, const FMassEntityHandle Item, const TFunctionRef<EIteration(TNotNull<UFaerieItemStackContainer*>)>& Predicate)
	{
		if (auto* StacksFragment = ItemData::GetItemFragment<FFaerieChildStackFragment>(EntityManager, Item))
		{
			for (const FFaerieInlineStackContainer& Slot : StacksFragment->Slots)
			{
				if (IsValid(Slot.Stack))
				{
					if (Predicate(Slot.Stack) == EIteration::Break)
					{
						return;
					}
				}
			}
		}
	}

	void ForEachContainerInInstanceDirect_Storage(const FMassEntityManager& EntityManager, const FMassEntityHandle Item, const TFunctionRef<EIteration(TNotNull<UFaerieItemStorage*>)>& Predicate)
	{
		if (auto* StorageFragment = ItemData::GetItemFragment<FFaerieItemStorageFragment>(EntityManager, Item))
		{
			const TObjectPtr<UFaerieItemStorage>& ItemStorage = StorageFragment->Storage.Storage;
			if (!IsValid(ItemStorage))
			{
				UE_LOGF(LogFaerieInventory, Error, "Storage invalid in ItemStorageFragment. This fragment should not contain a null container!")
			}
			else
			{
				if (Predicate(ItemStorage) == EIteration::Break)
				{
					return;
				}
			}
		}
	}

	void ForEachContainerInInstanceRecursive_All(const FMassEntityManager& EntityManager, const FMassEntityHandle Item, const TFunctionRef<EIteration(TNotNull<UFaerieItemContainerBase*>)>& Predicate)
	{
		ForEachContainerInInstanceDirect_All(EntityManager, Item,
			[&Predicate, &EntityManager](const TNotNull<UFaerieItemContainerBase*>& Child)
			{
				if (Predicate(Child) == EIteration::Break)
				{
					return EIteration::Break;
				}

				bool ShortCircuit = false;
				for (auto It = Container::ItemRange(&EntityManager, Child); It; ++It)
				{
					ForEachContainerInInstanceRecursive_All(EntityManager, *It,
						[Predicate, &ShortCircuit](const TNotNull<UFaerieItemContainerBase*> Container)
						{
							if (Predicate(Container) == EIteration::Break)
							{
								ShortCircuit = true;
								return EIteration::Break;
							}
							return EIteration::Continue;
						});
					if (ShortCircuit) return EIteration::Break;
				}
				return EIteration::Continue;
			});
	}

	void ForEachContainerInInstanceRecursive_Stack(const FMassEntityManager& EntityManager, const FMassEntityHandle Item, const TFunctionRef<EIteration(TNotNull<UFaerieItemStackContainer*>)>& Predicate)
	{
		ForEachContainerInInstanceDirect_All(EntityManager, Item,
			[&Predicate, &EntityManager](const TNotNull<UFaerieItemContainerBase*>& Child)
			{
				if (UFaerieItemStackContainer* AsStack = Cast<UFaerieItemStackContainer>(Child))
				{
					if (Predicate(AsStack) == EIteration::Break)
					{
						return EIteration::Break;
					}
				}

				bool ShortCircuit = false;
				for (auto It = Container::ItemRange(&EntityManager, Child); It; ++It)
				{
					ForEachContainerInInstanceRecursive_Stack(EntityManager, *It,
						[Predicate, &ShortCircuit](const TNotNull<UFaerieItemStackContainer*> Container)
						{
							if (Predicate(Container) == EIteration::Break)
							{
								ShortCircuit = true;
								return EIteration::Break;
							}
							return EIteration::Continue;
						});
					if (ShortCircuit) return EIteration::Break;
				}
				return EIteration::Continue;
			});
	}

	void ForEachContainerInInstanceRecursive_Storage(const FMassEntityManager& EntityManager, const FMassEntityHandle Item, const TFunctionRef<EIteration(TNotNull<UFaerieItemStorage*>)>& Predicate)
	{
		/*
		 * Most items will not contain more than 1 storage.
		 */
		TArray<TNotNull<UFaerieItemContainerBase*>, TInlineAllocator<3>> Children;
		ForEachContainerInInstanceDirect_All(EntityManager, Item,
			[&Predicate, &EntityManager](const TNotNull<UFaerieItemContainerBase*> Child)
			{
				if (UFaerieItemStorage* AsStorage = Cast<UFaerieItemStorage>(Child))
				{
					if (Predicate(AsStorage) == EIteration::Break)
					{
						return EIteration::Break;
					}
				}

				bool ShortCircuit = false;

				for (auto It = Container::ItemRange(&EntityManager, Child); It; ++It)
				{
					ForEachContainerInInstanceRecursive_Storage(EntityManager, *It, [Predicate, &ShortCircuit](const TNotNull<UFaerieItemStorage*> Container)
						{
							if (Predicate(Container) == EIteration::Break)
							{
								ShortCircuit = true;
								return EIteration::Break;
							}
							return EIteration::Continue;
						});
					if (ShortCircuit) return EIteration::Break;
				}
				return EIteration::Continue;
			});
	}

	void ForEachContainerInInstanceDirect(const FMassEntityManager& EntityManager, const FMassEntityHandle Item,
		const TFunctionRef<EIteration(TNotNull<UFaerieItemContainerBase*>)>& Predicate, const TNotNull<const UClass*> Class)
	{
		if (Class == UFaerieItemContainerBase::StaticClass())
		{
			ForEachContainerInInstanceDirect_All(EntityManager, Item,
				[&Predicate](const TNotNull<UFaerieItemContainerBase*> Container) { return Predicate(Container); });
		}
		else if (Class == UFaerieItemStackContainer::StaticClass())
		{
			ForEachContainerInInstanceDirect_Stack(EntityManager, Item,
				[&Predicate](const TNotNull<UFaerieItemStackContainer*> Container) { return Predicate(Container); });
		}
		else if (Class == UFaerieItemStorage::StaticClass())
		{
			ForEachContainerInInstanceDirect_Storage(EntityManager, Item,
				[&Predicate](const TNotNull<UFaerieItemStorage*> Container) { return Predicate(Container); });
		}
	}

	void ForEachContainerInInstanceRecursive(const FMassEntityManager& EntityManager, const FMassEntityHandle Item, const TFunctionRef<EIteration(TNotNull<UFaerieItemContainerBase*>)>& Predicate, const TNotNull<const UClass*> Class)
	{
		if (Class == UFaerieItemContainerBase::StaticClass())
		{
			ForEachContainerInInstanceRecursive_All(EntityManager, Item,
				[&Predicate](const TNotNull<UFaerieItemContainerBase*> Container) { return Predicate(Container); });
		}
		else if (Class == UFaerieItemStackContainer::StaticClass())
		{
			ForEachContainerInInstanceRecursive_Stack(EntityManager, Item,
				[&Predicate](const TNotNull<UFaerieItemStackContainer*> Container) { return Predicate(Container); });
		}
		else if (Class == UFaerieItemStorage::StaticClass())
		{
			ForEachContainerInInstanceRecursive_Storage(EntityManager, Item,
				[&Predicate](const TNotNull<UFaerieItemStorage*> Container) { return Predicate(Container); });
		}
	}

	void GetChildrenInItem(const FMassEntityManager& EntityManager, const FMassEntityHandle Item, const TFunctionRef<EIteration(const FFaerieItemProxy&)>& Predicate)
	{
		for (UFaerieItemContainerBase* Container : SubObject::Iterate(EntityManager, Item))
		{
			for (auto It = Container::ItemRange(&EntityManager, Container); It; ++It)
			{
				if (Predicate(Container->Proxy(EntityManager, It.GetEntityHandle())) == EIteration::Break)
				{
					return;
				}
			}
		}
	}

	void GetChildrenInItemRecursive(const FMassEntityManager& EntityManager, const FMassEntityHandle Item, const TFunctionRef<EIteration(const FFaerieItemProxy&)>& Predicate)
	{
		GetChildrenInItem(EntityManager, Item,
			[&EntityManager, Predicate](const FFaerieItemProxy& Child)
			{
				if (Predicate(Child) == EIteration::Break)
				{
					return EIteration::Break;
				}

				const FMassEntityHandle ChildItem = Child.GetEntityHandle();
				if (ItemData::IsMutable(EntityManager, ChildItem))
				{
					for (UFaerieItemContainerBase* Container : SubObject::Iterate(EntityManager, ChildItem))
					{
						for (auto It = Container::MutableItemRange(&EntityManager, Container); It; ++It)
						{
							GetChildrenInItemRecursive(EntityManager, *It, Predicate);
						}
					}
				}
				return EIteration::Continue;
			});
	}

	static TArray<TNotNull<UFaerieItemContainerBase*>> GetAllContainersInItem_Inline(const FMassEntityManager& EntityManager, const FMassEntityHandle Item)
	{
		TArray<TNotNull<UFaerieItemContainerBase*>> Containers;
		ForEachContainerInInstanceDirect_All(EntityManager, Item,
			[&Containers](const TNotNull<UFaerieItemContainerBase*> Container){ Containers.Add(Container); return EIteration::Continue; });
		return Containers;
	}

	static TArray<TNotNull<UFaerieItemContainerBase*>> GetAllContainersInItemRecursive_Inline(const FMassEntityManager& EntityManager, const FMassEntityHandle Item)
	{
		TArray<TNotNull<UFaerieItemContainerBase*>> Containers;
		ForEachContainerInInstanceRecursive_All(EntityManager, Item,
			[&Containers](const TNotNull<UFaerieItemContainerBase*> Container){ Containers.Add(Container); return EIteration::Continue; });
		return Containers;
	}

	static TArray<TNotNull<UFaerieItemContainerBase*>> GetAllContainersInItem_Inline(const FFaerieItemProxy& Item)
	{
		TArray<TNotNull<UFaerieItemContainerBase*>> Containers;
		if (Item.HasEntityManager())
		{
			ForEachContainerInInstanceDirect_All(*Item.GetEntityManager(), Item.GetEntityHandle(),
				[&Containers](const TNotNull<UFaerieItemContainerBase*> Container){ Containers.Add(Container); return EIteration::Continue; });
		}
		else
		{
			//GetTemplateContainersInInstanceDirect(Item.GetItemAsset(), Containers);
		}
		return Containers;
	}

	static TArray<TNotNull<UFaerieItemContainerBase*>> GetAllContainersInItemRecursive_Inline(const FFaerieItemProxy& Item)
	{
		if (Item.HasEntityManager())
		{
			return GetAllContainersInItemRecursive_Inline(*Item.GetEntityManager(), Item.GetEntityHandle());
		}
		else
		{
			//GetTemplateContainersInInstanceRecursive(Item.GetItemAsset(), Containers);
		}
		return {};
	}

	FContainerIterator::FContainerIterator(const FMassEntityManager& EntityManager, const FMassEntityHandle Item)
	  : Containers(GetAllContainersInItem_Inline(EntityManager, Item)),
		Iterator(Containers.CreateIterator()) {}

	FContainerIterator::FContainerIterator(const FFaerieItemProxy& Item)
	  : Containers(GetAllContainersInItem_Inline(Item)),
		Iterator(Containers.CreateIterator()) {}

	void FContainerIterator::operator++()
	{
		do
		{
			++Iterator;
		}
		while (Iterator && !IsValid(NotNullGet(Iterator.operator*())));
	}

	FRecursiveContainerIterator::FRecursiveContainerIterator(const FMassEntityManager& EntityManager, const FMassEntityHandle Item)
	  : Containers(GetAllContainersInItemRecursive_Inline(EntityManager, Item)),
		Iterator(Containers.CreateIterator()) {}

	FRecursiveContainerIterator::FRecursiveContainerIterator(const FFaerieItemProxy& Item)
	  : Containers(GetAllContainersInItemRecursive_Inline(Item)),
		Iterator(Containers.CreateIterator()) {}
}
