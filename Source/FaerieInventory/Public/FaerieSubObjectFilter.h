// Copyright Guy (Drakynfly) Lundvall. All Rights Reserved.

#pragma once

#include "LoopUtils.h"
#include "FaerieInventoryConcepts.h"
#include "FaerieItemContainerBase.h"
#include "PredicateTuple.h"

#include "Templates/SubclassOf.h"

#define FAE_API FAERIEINVENTORY_API

class UFaerieItemContainerBase;
class UFaerieItemStackContainer;
class UFaerieItemStorage;

// Too many functions here, but merging them
namespace Faerie::SubObject
{
	// Returns immutable default containers.
	FAE_API void GetTemplateContainersInInstanceDirect(TNotNull<const UFaerieItemAsset*> Item, TAdderRef<TNotNull<const UFaerieItemContainerBase*>> Containers, TNotNull<const UClass*> Class = UFaerieItemContainerBase::StaticClass());
	FAE_API void GetTemplateContainersInInstanceRecursive(TNotNull<const UFaerieItemAsset*> Item, TAdderRef<TNotNull<const UFaerieItemContainerBase*>> Containers, TNotNull<const UClass*> Class = UFaerieItemContainerBase::StaticClass());

	// Looks for runtime containers only. As such, requires an entity manager.
	FAE_API bool HasContainerInInstance_Stack(const FMassEntityManager& EntityManager, FMassEntityHandle Item, TNotNull<const UFaerieItemStackContainer*> TestContainer);
	FAE_API bool HasContainerInInstance_Storage(const FMassEntityManager& EntityManager, FMassEntityHandle Item, TNotNull<const UFaerieItemStorage*> TestContainer);
	FAE_API bool HasContainerInInstance_Recursive(const FMassEntityManager& EntityManager, FMassEntityHandle Item, TNotNull<const UFaerieItemContainerBase*> TestContainer);

	// Returns runtime containers only. As such, requires an entity manager.
	FAE_API void ForEachContainerInInstanceDirect_All(const FMassEntityManager& EntityManager, FMassEntityHandle Item, const TFunctionRef<EIteration(TNotNull<UFaerieItemContainerBase*>)>& Predicate);
	FAE_API void ForEachContainerInInstanceDirect_Stack(const FMassEntityManager& EntityManager, FMassEntityHandle Item, const TFunctionRef<EIteration(TNotNull<UFaerieItemStackContainer*>)>& Predicate);
	FAE_API void ForEachContainerInInstanceDirect_Storage(const FMassEntityManager& EntityManager, FMassEntityHandle Item, const TFunctionRef<EIteration(TNotNull<UFaerieItemStorage*>)>& Predicate);
	FAE_API void ForEachContainerInInstanceRecursive_All(const FMassEntityManager& EntityManager, FMassEntityHandle Item, const TFunctionRef<EIteration(TNotNull<UFaerieItemContainerBase*>)>& Predicate);
	FAE_API void ForEachContainerInInstanceRecursive_Stack(const FMassEntityManager& EntityManager, FMassEntityHandle Item, const TFunctionRef<EIteration(TNotNull<UFaerieItemStackContainer*>)>& Predicate);
	FAE_API void ForEachContainerInInstanceRecursive_Storage(const FMassEntityManager& EntityManager, FMassEntityHandle Item, const TFunctionRef<EIteration(TNotNull<UFaerieItemStorage*>)>& Predicate);

	FAE_API void ForEachContainerInInstanceDirect(const FMassEntityManager& EntityManager, FMassEntityHandle Item, const TFunctionRef<EIteration(TNotNull<UFaerieItemContainerBase*>)>& Predicate, TNotNull<const UClass*> Class);
	FAE_API void ForEachContainerInInstanceRecursive(const FMassEntityManager& EntityManager, FMassEntityHandle Item, const TFunctionRef<EIteration(TNotNull<UFaerieItemContainerBase*>)>& Predicate, TNotNull<const UClass*> Class);

	// Returns runtime containers only. As such, requires an entity manager.
	template <typename TFaerieItemContainerBase>
	void ForEachContainerInInstanceDirect(const FMassEntityManager& EntityManager, FMassEntityHandle Item, const TFunctionRef<EIteration(TNotNull<TFaerieItemContainerBase*>)>& Predicate)
	{
		if constexpr (std::is_same_v<UFaerieItemContainerBase, TFaerieItemContainerBase>)
		{
			ForEachContainerInInstanceDirect_All(EntityManager, Item, Predicate);
		}
		else if constexpr (std::is_same_v<UFaerieItemStackContainer, TFaerieItemContainerBase>)
		{
			ForEachContainerInInstanceDirect_Stack(EntityManager, Item, Predicate);
		}
		else if constexpr (std::is_same_v<UFaerieItemStorage, TFaerieItemContainerBase>)
		{
			ForEachContainerInInstanceDirect_Storage(EntityManager, Item, Predicate);
		}
	}

	// Returns runtime containers only. As such, requires an entity manager.
	template <typename TFaerieItemContainerBase>
	void ForEachContainerInInstanceRecursive(const FMassEntityManager& EntityManager, FMassEntityHandle Item, const TFunctionRef<EIteration(TNotNull<TFaerieItemContainerBase*>)>& Predicate)
	{
		if constexpr (std::is_same_v<UFaerieItemContainerBase, TFaerieItemContainerBase>)
		{
			ForEachContainerInInstanceRecursive_All(EntityManager, Item, Predicate);
		}
		else if constexpr (std::is_same_v<UFaerieItemStackContainer, TFaerieItemContainerBase>)
		{
			ForEachContainerInInstanceRecursive_Stack(EntityManager, Item, Predicate);
		}
		else if constexpr (std::is_same_v<UFaerieItemStorage, TFaerieItemContainerBase>)
		{
			ForEachContainerInInstanceRecursive_Storage(EntityManager, Item, Predicate);
		}
	}

	FAE_API void GetChildrenInItem(const FMassEntityManager& EntityManager, FMassEntityHandle Item, const TFunctionRef<EIteration(const FFaerieItemProxy&)>& Predicate);
	FAE_API void GetChildrenInItemRecursive(const FMassEntityManager& EntityManager, FMassEntityHandle Item, const TFunctionRef<EIteration(const FFaerieItemProxy&)>& Predicate);

	/**
	 * Iterates over all item containers in a Faerie Item
	 */
	class FContainerIterator
	{
		using FStorageType = TArray<TNotNull<UFaerieItemContainerBase*>>;

	public:
		explicit FContainerIterator(const FMassEntityManager& EntityManager, FMassEntityHandle Item);
		explicit FContainerIterator(const FFaerieItemProxy& Item);

		[[nodiscard]] UE_REWRITE UFaerieItemContainerBase* operator*() const { return Iterator.operator*(); }

		UE_REWRITE explicit operator bool() const { return static_cast<bool>(Iterator); }

		void operator++();

		[[nodiscard]] UE_REWRITE bool operator!=(Utils::EIteratorType) const
		{
			// As long as we are valid, then we have not ended.
			return static_cast<bool>(*this);
		}

		[[nodiscard]] UE_REWRITE const FContainerIterator& begin() const { return *this; }
		[[nodiscard]] UE_REWRITE Utils::EIteratorType end() const { return Utils::End; }

	protected:
		FStorageType Containers;
		FStorageType::TIterator Iterator;
	};

	/**
	 * Iterates over all Item Containers in a Faerie Item, and any found in sub-Items
	 */
	class FRecursiveContainerIterator
	{
		using FStorageType = TArray<UFaerieItemContainerBase*>;

	public:
		explicit FRecursiveContainerIterator(const FMassEntityManager& EntityManager, FMassEntityHandle Item);
		explicit FRecursiveContainerIterator(const FFaerieItemProxy& Item);

		[[nodiscard]] UE_REWRITE UFaerieItemContainerBase* operator*() const { return Iterator.operator*(); }

		UE_REWRITE explicit operator bool() const { return static_cast<bool>(Iterator); }

		UE_REWRITE void operator++() { ++Iterator; }

		[[nodiscard]] UE_REWRITE bool operator!=(Utils::EIteratorType) const
		{
			// As long as we are valid, then we have not ended.
			return static_cast<bool>(*this);
		}

		[[nodiscard]] UE_REWRITE const FRecursiveContainerIterator& begin() const { return *this; }
		[[nodiscard]] UE_REWRITE Utils::EIteratorType end() const { return Utils::End; }

	protected:
		FStorageType Containers;
		FStorageType::TIterator Iterator;
	};

	template <Container::CItemContainerBase TClass>
	class TFilteredArrayIterator
	{
		using FStorageType = TArray<TNotNull<TClass*>>;

	public:
		explicit TFilteredArrayIterator(FStorageType&& Array)
		  : Containers(MoveTemp(Array)),
			Iterator(Containers.CreateIterator()) {}

		explicit TFilteredArrayIterator(const FStorageType& Array)
		  : Containers(Array),
			Iterator(Containers.CreateIterator()) {}

	public:
		[[nodiscard]] UE_REWRITE TNotNull<TClass*> operator*() const { return CastChecked<TClass>(Iterator.operator*()); }

		UE_REWRITE explicit operator bool() const { return static_cast<bool>(Iterator); }

		UE_REWRITE void operator++()
		{
			++Iterator;
		}

		[[nodiscard]] UE_REWRITE bool operator!=(Utils::EIteratorType) const
		{
			// As long as we are valid, then we have not ended.
			return static_cast<bool>(*this);
		}

		[[nodiscard]] UE_REWRITE const TFilteredArrayIterator& begin() const { return *this; }
		[[nodiscard]] UE_REWRITE Utils::EIteratorType end() const { return Utils::End; }

	protected:
		FStorageType Containers;
		FStorageType::TIterator Iterator;
	};

	enum class EFilterFlags : uint32
	{
		None = 0,

		Recursive = 1 << 0,
	};
	ENUM_CLASS_FLAGS(EFilterFlags)

	template <Container::CItemContainerBase TClass, EFilterFlags Flags, typename... TPredicates>
	class TFilter
	{
	public:
		TFilter() = default;

		TFilter(const Utils::TPredicateTuple<TPredicates...>& PredicateTuple)
		  : PredicateTuple(PredicateTuple) {}

		TFilter(Utils::TPredicateTuple<TPredicates...>&& PredicateTuple)
		  : PredicateTuple(MoveTemp(PredicateTuple)) {}

		// Mark this filter as searching recursively through all children.
		// @Note: The awkward template here is to prevent calling this on a filter that is already recursive.
		template <
			EFilterFlags Flag = EFilterFlags::Recursive
			UE_REQUIRES(Flag == EFilterFlags::Recursive && !EnumHasAnyFlags(Flags, EFilterFlags::Recursive))
		>
		[[nodiscard]] auto Recursive() const &
		{
			return TFilter<TClass, Flags | EFilterFlags::Recursive>(PredicateTuple);
		}

		// Mark this filter as searching recursively through all children.
		// @Note: The awkward template here is to prevent calling this on a filter that is already recursive.
		template <
			EFilterFlags Flag = EFilterFlags::Recursive
			UE_REQUIRES(Flag == EFilterFlags::Recursive && !EnumHasAnyFlags(Flags, EFilterFlags::Recursive))
		>
		[[nodiscard]] auto Recursive() &&
		{
			return TFilter<TClass, Flags | EFilterFlags::Recursive>(MoveTemp(PredicateTuple));
		}

		template <typename T UE_REQUIRES(TIsDerivedFrom<T, TClass>::Value)>
		[[nodiscard]] auto ByClass() const &
		{
			return TFilter<T, Flags, TPredicates...>(PredicateTuple);
		}

		template <typename T UE_REQUIRES(TIsDerivedFrom<T, TClass>::Value)>
		[[nodiscard]] auto ByClass() &&
		{
			return TFilter<T, Flags, TPredicates...>(MoveTemp(PredicateTuple));
		}

		// @todo restrict TPredicate to only allow filter structs
		template <typename TPredicate>
		[[nodiscard]] auto By(TPredicate&& NewFilter) const &
		{
			return TFilter<UFaerieItemContainerBase, Flags, TPredicates..., TPredicate>(PredicateTuple.template AddPredicateAndCopy<TPredicate>(MoveTemp(NewFilter)));
		}

		// @todo restrict TPredicate to only allow filter structs
		template <typename TPredicate, typename... TArgs>
		[[nodiscard]] auto By(TArgs&&... Args) const &
		{
			return TFilter<UFaerieItemContainerBase, Flags, TPredicates..., TPredicate>(PredicateTuple.template AddPredicateAndCopy<TPredicate>(TPredicate(Args...)));
		}

		// @todo restrict TPredicate to only allow filter structs
		template <typename TPredicate>
		[[nodiscard]] auto By(TPredicate&& NewFilter) &&
		{
			return TFilter<UFaerieItemContainerBase, Flags, TPredicates..., TPredicate>(PredicateTuple.template AddPredicateAndMove<TPredicate>(MoveTemp(NewFilter)));
		}

		// @todo restrict TPredicate to only allow filter structs
		template <typename TPredicate, typename... TArgs>
		[[nodiscard]] auto By(TArgs&&... Args) &&
		{
			return TFilter<UFaerieItemContainerBase, Flags, TPredicates..., TPredicate>(PredicateTuple.template AddPredicateAndMove<TPredicate>(TPredicate(Args...)));
		}

		template <typename TOutContainer>
		void Emit(const FMassEntityManager& EntityManager, FMassEntityHandle Item, TOutContainer& OutContainer) const
		{
			auto TestContainer = [&](TNotNull<TClass*> Container)
			{
				if (PredicateTuple.TestAll(Container))
				{
					OutContainer.Add(Container);
				}
				return EIteration::Continue;
			};

			if constexpr (EnumHasAnyFlags(Flags, EFilterFlags::Recursive))
			{
				ForEachContainerInInstanceRecursive<TClass>(EntityManager, Item, TestContainer);
			}
			else
			{
				ForEachContainerInInstanceDirect<TClass>(EntityManager, Item, TestContainer);
			}
		}

		// Create an iterator from this filter.
		[[nodiscard]] UE_REWRITE auto Iterate(const FMassEntityManager& EntityManager, const FMassEntityHandle Item) const &
		{
			// @TODO FIX THIS
			TArray<TNotNull<TClass*>> Containers;
			Emit(EntityManager, Item, Containers);
			return TFilteredArrayIterator<TClass>(MoveTemp(Containers));
		}

		// Create an iterator from this filter.
		[[nodiscard]] UE_REWRITE auto Iterate(const FMassEntityManager& EntityManager, const FMassEntityHandle Item) &&
		{
			// @TODO FIX THIS
			TArray<TNotNull<TClass*>> Containers;
			Emit(EntityManager, Item, Containers);
			return TFilteredArrayIterator<TClass>(MoveTemp(Containers));
		}

	private:
		Utils::TPredicateTuple<TPredicates...> PredicateTuple;
	};

	// Forward declare the default parameters of the template
	template <Container::CItemContainerBase TClass = UFaerieItemContainerBase, EFilterFlags Flags = EFilterFlags::None, typename... Filter>
	class TFilter;

	// Iterate over the direct containers in an item.
	UE_REWRITE FContainerIterator Iterate(const FMassEntityManager& EntityManager, const FMassEntityHandle Item)
	{
		return FContainerIterator(EntityManager, Item);
	}

	// Iterate over the direct containers in an item.
	UE_REWRITE FContainerIterator Iterate(const FFaerieItemProxy& Item)
	{
		return FContainerIterator(Item);
	}

	// Iterate over the all containers in an item recursively.
	UE_REWRITE FRecursiveContainerIterator IterateRecursive(const FMassEntityManager& EntityManager, const FMassEntityHandle Item)
	{
		return FRecursiveContainerIterator(EntityManager, Item);
	}

	// Iterate over the all containers in an item recursively.
	UE_REWRITE FRecursiveContainerIterator IterateRecursive(const FFaerieItemProxy& Item)
	{
		return FRecursiveContainerIterator(Item);
	}

	UE_REWRITE TFilter<UFaerieItemContainerBase> Filter()
	{
		return TFilter<>();
	}
}

#undef FAE_API