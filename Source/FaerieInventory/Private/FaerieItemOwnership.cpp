// Copyright Guy (Drakynfly) Lundvall. All Rights Reserved.

#include "FaerieItemOwnership.h"
#include "FaerieContainerIterator.h"
#include "FaerieInventoryGlobals.h"
#include "FaerieMassFragmentAccessors.h"
#include "FaerieItemContainerBase.h"
#include "FaerieItemProxyBase.h"
#include "FaerieMassEntity.h"
#include "FaerieSubObjectFilter.h"
#include "MassCommandBuffer.h"
#include "MassCommands.h"

#include "Extensions/ContainerTrackerExtension.h"

#include "Fragments/FaerieItemOwningContainer.h"
#include "Fragments/TrackedContainerRecordFragment.h"

#include "GameFramework/Actor.h"

namespace Faerie::Container
{
	static int32 BlockTakeOwnershipScopeCount = 0;

	FBlockTakeOwnershipScope::FBlockTakeOwnershipScope() { BlockTakeOwnershipScopeCount++; }
	FBlockTakeOwnershipScope::~FBlockTakeOwnershipScope() { BlockTakeOwnershipScopeCount--; }

	FMassEntityHandle GetContainerOwner(const FMassEntityManager& EntityManager, const TNotNull<const UFaerieItemContainerBase*> Container)
	{
		if (const FNestedContainer* NestedContainer = Container->ReadContainerData<FNestedContainer>(EntityManager))
		{
			UE_CLOGF(!NestedContainer->ItemHandle.IsValid(), LogFaerieInventory, Error, "GetContainerOwner found NestedContainer, but ItemHandle was not valid!")
			UE_CLOGF(!EntityManager.IsEntityActive(NestedContainer->ItemHandle), LogFaerieInventory, Error, "GetContainerOwner found NestedContainer, but ItemHandle was not built!")
			return NestedContainer->ItemHandle;
		}

		// Container has no owner.
		return FMassEntityHandle();
	}

	UFaerieItemContainerBase* GetItemOwner(const FMassEntityManager& EntityManager, const FMassEntityHandle Item)
	{
		if (!EntityManager.IsEntityValid(Item) || !EntityManager.IsEntityBuilt(Item))
		{
			UE_LOGF(LogFaerieInventory, Warning, "GetItemOwner called with invalid Item!")
			return nullptr;
		}

		if (const FFaerieMassItemOwningContainer* Fragment = EntityManager.GetConstSharedFragmentDataPtr<FFaerieMassItemOwningContainer>(Item))
		{
			UE_CLOGF(!IsValid(Fragment->Owner), LogFaerieInventory, Error, "GetItemOwner found MassItemOwningContainer, but Owner ptr was not valid!")
			return Fragment->Owner;
		}

		// Item has no owner.
		return nullptr;
	}

	UFaerieItemContainerBase* GetItemOwner(const FFaerieItemProxy& Proxy)
	{
		if (const IFaerieContainerProxy* ContainerProxy = Proxy.GetTypedProxyObject<IFaerieContainerProxy>())
		{
			return ContainerProxy->Proxy_GetContainer();
		}

		const TSharedPtr<const FMassEntityManager> EntityManager = Proxy.GetEntityManager();
		if (EntityManager.IsValid())
		{
			return GetItemOwner(*EntityManager.Get(), Proxy.GetEntityHandle());
		}

		UE_LOGF(LogFaerieInventory, Warning, "GetItemOwner on a proxy that neither is a ContainerProxy nor has a valid EntityManager. Owner cannot be found!")
		return nullptr;
	}

	FGuid GetItemTrackedContainerID(const FMassEntityManager& EntityManager, const FMassEntityHandle Item)
	{
		if (const FFaerieTrackedContainerRecordFragment* Fragment = EntityManager.GetFragmentDataPtr<FFaerieTrackedContainerRecordFragment>(Item))
		{
			UE_CLOGF(!Fragment->TrackerID.IsValid(), LogFaerieInventory, Error, "GetItemTrackedContainerID found RecordFragment, but TrackerID was not valid!")
			return Fragment->TrackerID;
		}

		// Item has no tracked container.
		return FGuid();
	}

	FGuid GetItemTrackedContainerID(const FFaerieItemProxy& Proxy)
	{
		const TSharedPtr<const FMassEntityManager> EntityManager = Proxy.GetEntityManager();
		if (EntityManager.IsValid())
		{
			return GetItemTrackedContainerID(*EntityManager.Get(), Proxy.GetEntityHandle());
		}

		UE_LOGF(LogFaerieInventory, Warning, "GetItemTrackedContainerID on a proxy without a valid EntityManager. TrackedContainer cannot be found!")
		return FGuid();
	}

	namespace
	{
		template <bool IsSubItem>
		void ReleaseOwnership_Impl(FMassEntityManager& EntityManager, AActor* RegisteringActor, const TNotNull<UFaerieItemContainerBase*> Owner, const FMassEntityHandle Item)
		{
			const bool Mutability = ItemData::IsMutable(EntityManager, Item);

			// If it's mutable, look for sub-items
			if (Mutability)
			{
				SubObject::ForEachContainerInInstanceDirect_All(EntityManager, Item,
					[&](const TNotNull<UFaerieItemContainerBase*> Container)
					{
						if (RegisteringActor)
						{
							Container->DeinitializeContainer(EntityManager);
							RegisteringActor->RemoveReplicatedSubObject(Container);
						}

						// If the object has an extension parent, clear it.
						Container->ClearParentExtensions();

						check(Container->GetOuter() == Owner);
						Container->Rename(nullptr, GetTransientPackageAsObject());

						// If the object contains nested items, release ownership recursively.
						for (auto It = Container::MutableItemRange(&EntityManager, Container); It; ++It)
						{
							ReleaseOwnership_Impl<true>(EntityManager, RegisteringActor, Owner, *It);
						}

						return EIteration::Continue;
					});
			}

			if (Mutability || TakeOwnershipOfImmutableStacks)
			{
				// Remove the owner fragment
				if (EntityManager.IsProcessing())
				{
					EntityManager.Defer().PushCommand<FMassDeferredRemoveCommand>([Item](FMassEntityManager& InEntityManager)
					{
						if (InEntityManager.IsEntityValid(Item))
						{
							InEntityManager.RemoveConstSharedFragmentFromEntity<FFaerieMassItemOwningContainer>(Item);
						}
					});
				}
				else
				{
					EntityManager.RemoveConstSharedFragmentFromEntity<FFaerieMassItemOwningContainer>(Item);
				}
			}
		}

		template <bool IsSubItem>
		void TakeOwnership_Impl(FMassEntityManager& EntityManager, const TNotNull<AActor*> RegisteringActor, const TNotNull<UFaerieItemContainerBase*> Owner, const FMassEntityHandle Item)
		{
			// Make sure we are already build and do not already have an owner bound to this item.
			check(EntityManager.IsEntityValid(Item) && EntityManager.IsEntityBuilt(Item))
			checkfSlow(!EntityManager.GetConstSharedFragmentDataPtr<FFaerieMassItemOwningContainer>(Item), TEXT("This should always have been removed by the previous owner!"))

			const bool Mutability = ItemData::IsMutable(EntityManager, Item);

			if (Mutability || TakeOwnershipOfImmutableStacks)
			{
				// Mark the item with an owner fragment.
				const FConstSharedStruct SharedOwner = EntityManager.GetOrCreateConstSharedFragment<FFaerieMassItemOwningContainer>(Owner);
				if (EntityManager.IsProcessing())
				{
					EntityManager.Defer().PushCommand<FMassDeferredAddCommand>([Item, SharedOwner](FMassEntityManager& InEntityManager)
						{
							if (InEntityManager.IsEntityValid(Item))
							{
								InEntityManager.AddConstSharedFragmentToEntity(Item, SharedOwner);
							}
						});
				}
				else
				{
					EntityManager.AddConstSharedFragmentToEntity(Item, SharedOwner);
				}
			}

			if (Mutability)
			{
				// @todo move TrackerID update to a processor once containers run their own.
				if constexpr (!IsSubItem)
				{
					if (const FFaerieContainerTrackerExtension* Tracker = Owner->ReadContainerData<FFaerieContainerTrackerExtension>(EntityManager, false))
					{
						if (EntityManager.IsProcessing())
						{
							EntityManager.Defer().PushCommand<FMassDeferredAddCommand>([Item, TrackerID = Tracker->GetTrackerID()](FMassEntityManager& InEntityManager)
								{
									if (InEntityManager.IsEntityValid(Item))
									{
										InEntityManager.AddFragmentToEntity(Item, FFaerieTrackedContainerRecordFragment::StaticStruct(),
											[TrackerID](void* Fragment, const UScriptStruct&)
											{
												static_cast<FFaerieTrackedContainerRecordFragment*>(Fragment)->TrackerID = TrackerID;
											});
									}
								});
						}
						else
						{
							EntityManager.AddFragmentToEntity(Item, FFaerieTrackedContainerRecordFragment::StaticStruct(),
								[TrackerID = Tracker->GetTrackerID()](void* Fragment, const UScriptStruct&)
								{
									static_cast<FFaerieTrackedContainerRecordFragment*>(Fragment)->TrackerID = TrackerID;
								});
						}
					}
				}

				// Look for sub-items to also take ownership of.
				SubObject::ForEachContainerInInstanceDirect_All(EntityManager, Item,
					[&](const TNotNull<UFaerieItemContainerBase*> Container)
					{
						UE_LOGF(LogFaerieInventory, Verbose, "Sub-container (%ls) found. Recursing TakeOwnership!", *Container->GetName())

						if (Container->GetOuter() != Owner)
						{
							check(Container->GetOuter() == GetTransientPackageAsObject());
							Container->Rename(nullptr, Owner);
						}

						RegisteringActor->AddReplicatedSubObject(Container);
						Container->InitializeContainer(EntityManager);

						Container->SetParentExtensions(Owner);

						// If the object contains nested items, take ownership recursively.
						for (auto It = Container::MutableItemRange(&EntityManager, Container); It; ++It)
						{
							TakeOwnership_Impl<true>(EntityManager, RegisteringActor, Container, *It);
						}

						return EIteration::Continue;
					});
			}
		}
	}

	void ClearOwnership(FMassEntityManager& EntityManager, const FMassEntityHandle Item)
	{
		if (UFaerieItemContainerBase* Outer = GetItemOwner(EntityManager, Item))
		{
			ReleaseOwnership(EntityManager, Outer, Item);
		}
	}

	void ReleaseOwnership(FMassEntityManager& EntityManager, const TNotNull<UFaerieItemContainerBase*> Owner, const FMassEntityHandle Item)
	{
		AActor* RegisteringActor = [Owner]() -> AActor*
		{
			if (AActor* Actor = Owner->GetTypedOuter<AActor>();
				IsValid(Actor) && Actor->IsUsingRegisteredSubObjectList())
			{
				return Actor;
			}
			return nullptr;
		}();

		UE_CLOGF(!IsValid(RegisteringActor), LogFaerieInventory, Warning, "Unable to find owning Actor for container. Release ownership will continue anyway!")

		ReleaseOwnership_Impl<false>(EntityManager, RegisteringActor, Owner, Item);
	}

	void TakeOwnership(FMassEntityManager& EntityManager, const TNotNull<UFaerieItemContainerBase*> Owner, const FMassEntityHandle Instance)
	{
		if (BlockTakeOwnershipScopeCount > 0) return;

		AActor* RegisteringActor = [Owner]() -> AActor*
		{
			if (AActor* Actor = Owner->GetTypedOuter<AActor>();
				IsValid(Actor) && Actor->IsUsingRegisteredSubObjectList())
			{
				return Actor;
			}
			return nullptr;
		}();

		if (!ensure(IsValid(RegisteringActor)))
		{
			UE_LOGF(LogFaerieInventory, Error, "Unable to find owning Actor for container (%ls). Unable to take ownership of the item!", *Owner->GetName())
			return;
		}

		TakeOwnership_Impl<false>(EntityManager, RegisteringActor, Owner, Instance);
	}
}
