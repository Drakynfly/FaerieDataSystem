// Copyright Guy (Drakynfly) Lundvall. All Rights Reserved.

#include "Consumable/FaerieItemUsesFragment.h"
#include "FaerieMassFragmentAccessors.h"
#include "FaerieItemContainerBase.h"
#include "FaerieItemEvent.h"
#include "FaerieItemGenerationLog.h"
#include "FaerieMassEntity.h"
#include "FaerieItemOwnership.h"
#include "FaerieItemSource.h"
#include "FaerieUnownedItemStack.h"
#include "ItemContainerEvent.h"
#include "ItemInstancingContext_Crafting.h"
#include "MassCommandBuffer.h"
#include "MassEntityManager.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(FaerieItemUsesFragment)

using namespace Faerie;

void FFaerieItemLastUseLogicBase::HandleOnLastUse(const FFaerieItemLastUseLogicBase* ThisBase, FMassEntityManager& EntityManager,
	const FFaerieItemProxy& Proxy, const bool ProcessAsync) const
{
	check(OnLastUseFuncPtr)
	OnLastUseFuncPtr(ThisBase, EntityManager, Proxy, ProcessAsync);
}

FFaerieItemLastUseLogic_Destroy::FFaerieItemLastUseLogic_Destroy()
{
	OnLastUseFuncPtr = &OnLastUse_Destroy;
}

void FFaerieItemLastUseLogic_Destroy::OnLastUse_Destroy(const FFaerieItemLastUseLogicBase* ThisBase, FMassEntityManager& EntityManager, const FFaerieItemProxy& Proxy, bool ProcessAsync)
{
	if (UFaerieItemContainerBase* Container = Container::GetItemOwner(EntityManager, Proxy.GetEntityHandle()))
	{
		// Destroy and cast into the aether.
		(void)Container->Release(EntityManager, Proxy, 1, Inventory::Tags::RemovalDeletion);
	}
}

FFaerieItemLastUseLogic_Replace::FFaerieItemLastUseLogic_Replace()
{
	OnLastUseFuncPtr = &OnLastUse_Replace;
}

void FFaerieItemLastUseLogic_Replace::OnLastUse_Replace(const FFaerieItemLastUseLogicBase* ThisBase, FMassEntityManager& EntityManager, const FFaerieItemProxy& Proxy, const bool ProcessAsync)
{
	const FFaerieItemLastUseLogic_Replace* ThisPtr = static_cast<const FFaerieItemLastUseLogic_Replace*>(ThisBase);

	TSoftObjectPtr<const UObject> BaseItemSourceObject = ThisPtr->BaseItemSource.Object;
	if (BaseItemSourceObject.IsNull()) return;

	struct FLocal
	{
		static void GameThread_Run(const FFaerieItemProxy& InProxy, FMassEntityManager& InEntityManager, const UObject* Object)
		{
			const IFaerieItemSource* ItemSource = Cast<IFaerieItemSource>(Object);
			if (!ItemSource)
			{
				UE_LOGF(LogItemGeneration, Error, "Invalid ItemSource for FFaerieItemLastUseLogic_Replace on '%ls'", *InProxy.GetProxyObject()->GetName())
				return;
			}

			UFaerieItemContainerBase* Container = Container::GetItemOwner(InEntityManager, InProxy.GetEntityHandle());
			if (!IsValid(Container))
			{
				UE_LOGF(LogItemGeneration, Error, "Invalid Container (no item owner) for FFaerieItemLastUseLogic_Replace on '%ls'", *InProxy.GetProxyObject()->GetName())
				return;
			}

			FFaerieItemInstancingContext Context;
			Context.EntityManager = &InEntityManager;
			const ItemData::FItemDataBuilder Result = ItemSource->CreateItemStack(Context);
			if (!Result.IsValid())
			{
				UE_LOGF(LogItemGeneration, Error, "Failed to create item stack for FFaerieItemLastUseLogic_Replace on '%ls'", *InProxy.GetProxyObject()->GetName())
				return;
			}

			// Destroy and cast into the aether.
			(void)Container->Release(InEntityManager, InProxy, ItemData::EntireStack, Inventory::Tags::RemovalDeletion);

			// Possess new item
			if (!Container->Possess(InEntityManager, Result.GetItemStack()))
			{
				UE_LOGF(LogItemGeneration, Error, "Container failed to possess new item stacj for FFaerieItemLastUseLogic_Replace on '%ls'", *InProxy.GetProxyObject()->GetName())
			}
		}
	};

	if (BaseItemSourceObject.IsPending())
	{
		if (ProcessAsync && Proxy.IsSafeToPersist())
		{
			BaseItemSourceObject.LoadAsync(FLoadSoftObjectPathAsyncDelegate::CreateWeakLambda(Proxy.GetProxyObject(),
				[Proxy, &EntityManager](const FSoftObjectPath& Path, const UObject* Object)
				{
					FLocal::GameThread_Run(Proxy, EntityManager, Object);
				}));
			return;
		}
	}

	// Note: Known LoadSync code path; accepted use.
	FLocal::GameThread_Run(Proxy, EntityManager, BaseItemSourceObject.LoadSynchronous());
}

namespace Faerie::ItemData
{
	FAERIE_REGISTER_TRAITS(FFaerieItemUses)

	namespace
	{
		FFieldChangePayload GetUsesRemainingFieldData()
		{
			return FFieldChangePayload().SetFlag(FFaerieItemUses::EFieldFlags::UsesRemaining);
		}

		FFieldChangePayload GetMaxUsesFieldData()
		{
			return FFieldChangePayload().SetFlag(FFaerieItemUses::EFieldFlags::MaxUses);
		}

		FFieldChangePayload GetAllItemUsesFieldData()
		{
			return FFieldChangePayload().SetFlag(FFaerieItemUses::EFieldFlags::All);
		}
	}

	FUsesHelper::FUsesHelper(const FMassEntityManager& EntityManager, const FMassEntityHandle Item)
	  : EntityManager(&EntityManager), EntityHandle(Item)
	{
		FragmentPtr = GetItemFragment<FFaerieItemUses>(EntityManager, Item);
		Defaults_FragmentPtr = ItemData::GetDefaultFragment<FFaerieItemUses>(EntityManager, Item).GetPtr();
	}

	FUsesHelper::FUsesHelper(const FFaerieItemProxy& Item)
	  : EntityManager(Item.GetEntityManager().Get()), EntityHandle(Item.GetEntityHandle())
	{
		FragmentPtr = ItemData::GetItemFragment<FFaerieItemUses>(Item);
		Defaults_FragmentPtr = ItemData::GetDefaultFragment<FFaerieItemUses>(Item).GetPtr();
	}

	void FUsesHelper::CreateFragment(FMassEntityManager& InEntityManager, const TOptional<int32>& MaxUses, const TOptional<int32>& InitialUses)
	{
		checkfSlow(!FragmentPtr, TEXT("CreateFragment should not be called for an item that already has a uses fragment."))
		checkfSlow(EntityManager, TEXT("An entity manager is required to initialize mass fragments"))

		FFaerieItemUses NewUses;
		if (MaxUses.IsSet())
		{
			NewUses.MaxUses = MaxUses.GetValue();
		}
		else if (Defaults_FragmentPtr)
		{
			NewUses.MaxUses = Defaults_FragmentPtr->MaxUses;
		}
		else
		{
			NewUses.MaxUses = 1;
		}
		if (InitialUses.IsSet())
		{
			NewUses.UsesRemaining = InitialUses.GetValue();
		}
		else if (Defaults_FragmentPtr)
		{
			NewUses.UsesRemaining = Defaults_FragmentPtr->UsesRemaining;
		}
		else
		{
			NewUses.UsesRemaining = NewUses.MaxUses;
		}

		FInstancedStruct Fragment;
		Fragment.InitializeAs<FFaerieItemUses>(NewUses);
		AddFragment(InEntityManager, EntityHandle, MoveTemp(Fragment));
		if (const FFaerieItemUses* UsesStruct = GetItemFragment<FFaerieItemUses>(*EntityManager, EntityHandle))
		{
			FragmentPtr = UsesStruct;
		}
	}

	bool FUsesHelper::HasUsesRemaining(const int32 Amount) const
	{
		return GetFragmentValue()->UsesRemaining >= Amount;
	}

	void FUsesHelper::AddUses(const int32 Amount, const bool ClampToMax)
	{
		if (Amount <= 0) return;

		// Ensure live fragment is registered.
		check(HasRuntimeValue())

		EntityManager->Defer().PushCommand<FMassDeferredSetCommand>(
			[Entity = EntityHandle, Amount, ClampToMax](FMassEntityManager& InEntityManager)
			{
				if (!InEntityManager.IsEntityValid(Entity))
				{
					return;
				}

				// Get fragment
				auto& Fragment = InEntityManager.GetFragmentDataChecked<FFaerieItemUses>(Entity);

				// Assign new value
				if (ClampToMax)
				{
					const int32 NewUses = FMath::Min(Fragment.UsesRemaining + Amount, Fragment.MaxUses);
					Fragment.UsesRemaining = NewUses;
				}
				else
				{
					Fragment.UsesRemaining += Amount;
				}

				// Broadcast change and tell replication to pass this along to clients.
				OnItemFragmentEdited(InEntityManager, Entity, FFaerieItemUses::StaticStruct(), GetUsesRemainingFieldData());
			});
	}

	void FUsesHelper::RemoveUses(const FFaerieItemProxy& Proxy_TempForNow, const int32 Amount)
	{
		if (Amount <= 0) return;

		// Ensure live fragment is registered.
		check(HasRuntimeValue())
		check(Proxy_TempForNow.IsSafeToPersist())

		EntityManager->Defer().PushCommand<FMassDeferredSetCommand>(
			[Proxy_TempForNow, Amount](FMassEntityManager& InEntityManager)
			{
				// Get fragment
				const FMassEntityHandle Entity = Proxy_TempForNow.GetEntityHandle();
				auto& Fragment = InEntityManager.GetFragmentDataChecked<FFaerieItemUses>(Entity);

				// Assign new value
				const int32 NewUses = FMath::Max(Fragment.UsesRemaining - Amount, 0);
				Fragment.UsesRemaining = NewUses;

				// Broadcast change and tell replication to pass this along to clients.
				OnItemFragmentEdited(InEntityManager, Entity, FFaerieItemUses::StaticStruct(), GetUsesRemainingFieldData());

				if (Fragment.UsesRemaining <= 0)
				{
					auto LastUseLogicFragment = GetItemDataOrDefault<FFaerieItemLastUseLogicBase>(Proxy_TempForNow);
					if (LastUseLogicFragment.IsValid())
					{
						LastUseLogicFragment->HandleOnLastUse(LastUseLogicFragment.GetPtr<FFaerieItemLastUseLogicBase>(), InEntityManager, Proxy_TempForNow, true);
					}
				}
			});
	}

	void FUsesHelper::SetUses(int32 Amount)
	{
		// Ensure live fragment is registered.
		check(HasRuntimeValue())

		// Always clamp Amount to a positive value
		Amount = FMath::Max(Amount, 0);

		if (FragmentPtr->UsesRemaining == Amount)
		{
			// Already at value, nothing to change.
			return;
		}

		EntityManager->Defer().PushCommand<FMassDeferredSetCommand>(
			[Entity = EntityHandle, Amount](FMassEntityManager& InEntityManager)
			{
				if (!InEntityManager.IsEntityValid(Entity))
				{
					return;
				}

				// Get fragment
				auto& Fragment = InEntityManager.GetFragmentDataChecked<FFaerieItemUses>(Entity);

				// Assign new value
				Fragment.UsesRemaining = Amount;

				// Broadcast change and tell replication to pass this along to clients.
				OnItemFragmentEdited(InEntityManager, Entity, FFaerieItemUses::StaticStruct(), GetUsesRemainingFieldData());
			});
	}

	void FUsesHelper::ResetUses()
	{
		if (!ensureMsgf(HasDefaultValue(), TEXT("ResetUses should not be called for an item that does not have defaults!")))
		{
			return;
		}

		// Ensure live fragment is registered.
		check(HasRuntimeValue())

		if (FragmentPtr->UsesRemaining == Defaults_FragmentPtr->UsesRemaining)
		{
			// Already at default, nothing to reset.
			return;
		}

		EntityManager->Defer().PushCommand<FMassDeferredSetCommand>(
			[Entity = EntityHandle, NewValue = Defaults_FragmentPtr->UsesRemaining](FMassEntityManager& InEntityManager)
			{
				if (!InEntityManager.IsEntityValid(Entity))
				{
					return;
				}

				// Get fragment
				auto& Fragment = InEntityManager.GetFragmentDataChecked<FFaerieItemUses>(Entity);

				// Assign new value
				Fragment.UsesRemaining = NewValue;

				// Broadcast change and tell replication to pass this along to clients.
				OnItemFragmentEdited(InEntityManager, Entity, FFaerieItemUses::StaticStruct(), GetUsesRemainingFieldData());
			});
	}

	void FUsesHelper::SetMaxUses(int32 Value, bool ClampRemainingIfOverMax)
	{
		// Ensure live fragment is registered.
		check(HasRuntimeValue())

		// Always clamp Value to a positive value
		Value = FMath::Max(Value, 0);

		if (FragmentPtr->MaxUses == Value)
		{
			// Already at value, nothing to change.
			return;
		}

		EntityManager->Defer().PushCommand<FMassDeferredSetCommand>(
			[Entity = EntityHandle, Value, ClampRemainingIfOverMax](FMassEntityManager& InEntityManager)
			{
				if (!InEntityManager.IsEntityValid(Entity))
				{
					return;
				}

				// Get fragment
				auto& Fragment = InEntityManager.GetFragmentDataChecked<FFaerieItemUses>(Entity);

				// Assign new value
				Fragment.MaxUses = Value;
				bool ChangedRemaining = false;
				if (ClampRemainingIfOverMax && (Fragment.MaxUses > Fragment.UsesRemaining))
				{
					Fragment.UsesRemaining = Fragment.MaxUses;
					ChangedRemaining = true;
				}

				// Broadcast change and tell replication to pass this along to clients.
				if (ChangedRemaining)
				{
					OnItemFragmentEdited(InEntityManager, Entity, FFaerieItemUses::StaticStruct(), GetAllItemUsesFieldData());
				}
				else
				{
					OnItemFragmentEdited(InEntityManager, Entity, FFaerieItemUses::StaticStruct(), GetMaxUsesFieldData());
				}
			});
	}
}
