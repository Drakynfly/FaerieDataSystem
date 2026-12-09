// Copyright Guy (Drakynfly) Lundvall. All Rights Reserved.

#include "FaerieMassFragmentAccessors.h"
#include "FaerieItemAsset.h"
#include "FaerieItemProxy.h"
#include "FaerieMassTypeTraits.h"
#include "MassArchetypeData.h"
#include "MassEntityView.h"
#include "Misc/DefinePrivateMemberPtr.h"

namespace Faerie::ItemData
{
	UE_DEFINE_PRIVATE_MEMBER_PTR(TArray<FMassArchetypeChunk>, GChunks, FMassArchetypeData, Chunks);

	// Note: Epic didn't export GetSparseElementsBitSetForEntity from FEntityManager, so we make our own.
	FMassElementBitSet GetSparseElementsBitSetForEntity(const FMassArchetypeData& Data, const FMassEntityHandle EntityHandle)
	{
		const TArray<FMassArchetypeChunk>& Chunks = Data.*GChunks;
		FMassEntityInChunkDataHandle EntityInChunkHandle = Data.MakeEntityHandle(EntityHandle.Index);
		checkSlow(Chunks.IsValidIndex(EntityInChunkHandle.ChunkIndex));
		return Chunks[EntityInChunkHandle.ChunkIndex].HasSparseElements()
			? Chunks[EntityInChunkHandle.ChunkIndex].GetSparseElementsUnsafe().GetElementsForEntity(EntityInChunkHandle)
			: FMassElementBitSet();
	}

	void ForEachEntityElementType(const FMassEntityManager& EntityManager, const FMassEntityHandle Item, const TFunctionRef<bool(const UScriptStruct*)>& Func)
	{
		// Iterate archetype elements.
		const FMassArchetypeHandle Archetype = EntityManager.GetArchetypeForEntity(Item);
		EntityManager.ForEachArchetypeElementType(Archetype, Func);

		// Iterate sparse elements, as they are not handled by the archetype.
		const FMassElementBitSet SparseElements = GetSparseElementsBitSetForEntity(*reinterpret_cast<const TSharedPtr<FMassArchetypeData>*>(&Archetype)->Get(), Item);
		for (auto&& It = SparseElements.GetIndexIterator(); It; ++It)
		{
			if (!Func(SparseElements.GetTypeAtIndex(*It)))
			{
				return;
			}
		}
	}

	bool ComparePrimaryIdentifiers(const FMassEntityManager& EntityManager, FMassEntityHandle ItemA, FMassEntityHandle ItemB)
	{
		check(ItemA != ItemB);

		// @todo might be worth caching the hash of the primary identifiers... and just comparing the caches.

		bool Succeeded = true;
		ForEachEntityElementType(EntityManager, ItemB,
			[&EntityManager, ItemA, ItemB, &Succeeded](const UScriptStruct* ElementType)
			{
				if (const FMassTypeTraitsInterface* Traits = GetMassTraitsInterface(ElementType))
				{
					if (Traits->PrimaryIdentifier)
					{
						if (IsFaerieMassTag(ElementType))
						{
							if (!HasItemElement(EntityManager, ItemA, ElementType))
							{
								// Missing PrimaryIdentifier tag fragment. Cannot merge.
								Succeeded = false;
							}
						}
						else
						{
							const FConstStructView ItemFragment = GetItemFragment(EntityManager, ItemA, ElementType);
							if (!ItemFragment.IsValid())
							{
								// Missing PrimaryIdentifier fragment. Cannot merge.
								Succeeded = false;
								return false;
							}

							const FConstStructView EntryFragment = GetItemFragment(EntityManager, ItemB, ElementType);

							const uint32 ItemElementHash = ElementType->GetStructTypeHash(ItemFragment.GetMemory());
							const uint32 EntryElementHash = ElementType->GetStructTypeHash(EntryFragment.GetMemory());
							if (ItemElementHash != EntryElementHash)
							{
								// Mismatching PrimaryIdentifier fragment data. Cannot merge.
								Succeeded = false;
							}
						}
					}
				}
				// As long as we have not found a reason to fail, keep checking.
				return Succeeded;
			});
		return Succeeded;
	}

	bool HasDefaultFragment(const FMassEntityManager& EntityManager, const FMassEntityHandle Item,
		const TNotNull<const UScriptStruct*> FragmentType, const TSubScriptStructOf<FFaerieMassItemObject>& ReferenceType)
	{
		if (EntityManager.IsEntityValid(Item))
		{
			if (const FConstStructView ItemAssetFragment = EntityManager.GetConstSharedFragmentDataStruct(Item, ReferenceType);
				ItemAssetFragment.IsValid())
			{
				if (const TObjectPtr<const UFaerieItemAsset> ItemAsset = ItemAssetFragment.Get<FFaerieMassItemObject>().ItemAsset;
					IsValid(ItemAsset))
				{
					if (ItemAsset->HasDefaultFragment(FragmentType))
					{
						return true;
					}
				}
			}
		}
		return false;
	}

	bool HasDefaultFragment(const FFaerieItemProxy& Item, const TNotNull<const UScriptStruct*> FragmentType,
		const TSubScriptStructOf<FFaerieMassItemObject>& ReferenceType)
	{
		if (const TSharedPtr<const FMassEntityManager>& EntityManager = Item.GetEntityManager();
			EntityManager.IsValid())
		{
			if (HasDefaultFragment(*EntityManager, Item.GetEntityHandle(), FragmentType))
			{
				return true;
			}
		}

#if WITH_EDITOR
		if (const UFaerieItemAsset* ItemAsset = Item.GetItemAsset())
		{
			return ItemAsset->HasDefaultFragment(FragmentType, ReferenceType);
		}
#endif

		return false;
	}

	bool HasItemElement(const FMassEntityManager& EntityManager, const FMassEntityHandle Item,
		const TNotNull<const UScriptStruct*> FragmentType)
	{
		if (const FMassEntityView View = FMassEntityView::TryMakeView(EntityManager, Item);
			View.IsValid())
		{
			return View.HasElement(FragmentType, UE::Mass::EIncludeSparseElements::Yes);
		}
		return false;
	}

	bool HasItemElement(const FFaerieItemProxy& Item, const TNotNull<const UScriptStruct*> FragmentType)
	{
		if (Item.HasEntityManager())
		{
			return HasItemElement(*Item.GetEntityManager(), Item.GetEntityHandle(), FragmentType);
		}
		return false;
	}

	bool HasItemFragmentOrDefault(const FFaerieItemProxy& Item, const TNotNull<const UScriptStruct*> FragmentType,
		const TSubScriptStructOf<FFaerieMassItemObject>& ReferenceType)
	{
		// Look for a live fragment of the given type.
		if (HasItemElement(Item, FragmentType))
		{
			return true;
		}

		return HasDefaultFragment(Item, FragmentType, ReferenceType);
	}

	FConstStructView GetDefaultFragment(const FMassEntityManager& EntityManager, const FMassEntityHandle Item,
		const TNotNull<const UScriptStruct*> FragmentType, const TSubScriptStructOf<FFaerieMassItemObject>& ReferenceType)
	{
		if (EntityManager.IsEntityValid(Item))
		{
			if (auto&& ItemAssetFragment = EntityManager.GetConstSharedFragmentDataStruct(Item, ReferenceType);
				ItemAssetFragment.IsValid())
			{
				if (const TObjectPtr<const UFaerieItemAsset> ItemAsset = ItemAssetFragment.Get<FFaerieMassItemObject>().ItemAsset;
					IsValid(ItemAsset))
				{
					if (const FConstStructView Fragment = ItemAsset->GetDefaultFragment(FragmentType, ReferenceType);
						Fragment.IsValid())
					{
						return Fragment;
					}
				}
			}
		}

		return FConstStructView();
	}

	FConstStructView GetDefaultFragment(const FFaerieItemProxy& Item, const TNotNull<const UScriptStruct*> FragmentType,
		const TSubScriptStructOf<FFaerieMassItemObject>& ReferenceType)
	{
		if (Item.HasEntityManager())
		{
			if (const FConstStructView Fragment = GetDefaultFragment(*Item.GetEntityManager(), Item.GetEntityHandle(),
					FragmentType, ReferenceType);
				Fragment.IsValid())
			{
				return Fragment;
			}
		}

#if WITH_EDITOR
		if (const UFaerieItemAsset* ItemAsset = Item.GetItemAsset())
		{
			return ItemAsset->GetDefaultFragment(FragmentType, ReferenceType);
		}
#endif

		return FConstStructView();
	}

	namespace Private
	{
		FORCEINLINE FConstStructView GetItemFragment_Unsafe(const FMassEntityManager& EntityManager, const FMassEntityHandle ItemHandle,
		const TNotNull<const UScriptStruct*> FragmentType)
		{
			if (FragmentType->IsChildOf<FFaerieMassFragment>() || FragmentType->IsChildOf<FFaerieMassSparseFragment>())
			{
				return EntityManager.GetFragmentDataStruct(ItemHandle, FragmentType);
			}
			if (FragmentType->IsChildOf<FFaerieMassSharedFragment>())
			{
				return EntityManager.GetSharedFragmentDataStruct(ItemHandle, FragmentType);
			}
			if (FragmentType->IsChildOf<FFaerieMassConstSharedFragment>())
			{
				return EntityManager.GetConstSharedFragmentDataStruct(ItemHandle, FragmentType);
			}
			return nullptr;
		}
	}

	FConstStructView GetItemFragment(const FMassEntityManager& EntityManager, const FMassEntityHandle ItemHandle,
		const TNotNull<const UScriptStruct*> FragmentType)
	{
		if (EntityManager.IsEntityValid(ItemHandle))
		{
			return Private::GetItemFragment_Unsafe(EntityManager, ItemHandle, FragmentType);
		}
		return FConstStructView();
	}

	FConstStructView GetItemFragment(const FFaerieItemProxy& Item, const TNotNull<const UScriptStruct*> FragmentType)
	{
		if (Item.HasEntityManager())
		{
			return GetItemFragment(*Item.GetEntityManager(), Item.GetEntityHandle(), FragmentType);
		}
		return FConstStructView();
	}

	FConstStructView GetItemFragmentOrDefault(const FMassEntityManager& EntityManager, const FMassEntityHandle Item, const TNotNull<const UScriptStruct*> FragmentType, const TSubScriptStructOf<FFaerieMassItemObject>& ReferenceType)
	{
		// Look for a live fragment of the given type.
		if (const FConstStructView View = GetItemFragment(EntityManager, Item, FragmentType);
			View.IsValid())
		{
			return View;
		}

		return GetDefaultFragment(EntityManager, Item, FragmentType, ReferenceType);
	}

	FConstStructView GetItemFragmentOrDefault(const FFaerieItemProxy& Item, const TNotNull<const UScriptStruct*> FragmentType, const TSubScriptStructOf<FFaerieMassItemObject>& ReferenceType)
	{
		if (Item.HasEntityManager())
		{
			if (const FConstStructView View = GetItemFragment(*Item.GetEntityManager(), Item.GetEntityHandle(), FragmentType);
				View.IsValid())
			{
				return View;
			}
		}
		return GetDefaultFragment(Item, FragmentType, ReferenceType);
	}
}
