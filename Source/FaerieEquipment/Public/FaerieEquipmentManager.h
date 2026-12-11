// Copyright Guy (Drakynfly) Lundvall. All Rights Reserved.

#pragma once

#include "FaerieEquipmentSlotStructs.h"
#include "FaerieInventoryTag.h"
#include "FaerieItemContainerBase.h"
#include "FaerieSlotTag.h"
#include "FaerieItemContainerPath.h"
#include "FaerieItemStackContainer.h"
#include "FaerieSubObjectFilter.h"

#include "Components/ActorComponent.h"

#include "FaerieEquipmentManager.generated.h"

class UFaerieItemTemplate;

USTRUCT()
struct FFaerieEquipmentDefaultSlot
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category = "EquipmentDefaultSlot")
	FFaerieEquipmentSlotConfig SlotConfig;
};

USTRUCT()
struct FFaerieEquipmentSaveData
{
	GENERATED_BODY()

	UPROPERTY()
	TArray<FFaerieSimpleItemStackSaveData> PerSlotData;

	UPROPERTY()
	TArray<FInstancedStruct> ExtensionData;
};

namespace Faerie::Equipment
{
	namespace Tags
	{
		FAERIEEQUIPMENT_API UE_DECLARE_GAMEPLAY_TAG_TYPED_EXTERN(FFaerieInventoryTag, SlotCreated)
		FAERIEEQUIPMENT_API UE_DECLARE_GAMEPLAY_TAG_TYPED_EXTERN(FFaerieInventoryTag, SlotDeleted)
	}

	using FSlotEvent = TMulticastDelegate<void(const FFaerieItemProxy&, FFaerieInventoryTag)>;

	static inline const auto SlotFilter = SubObject::Filter().ByClass<UFaerieItemStackContainer>();
	static inline const auto RecursiveSlotFilter = SubObject::Filter().Recursive().ByClass<UFaerieItemStackContainer>();
}

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FEquipmentChangedEvent, const FFaerieItemProxy&, Proxy, FFaerieInventoryTag, Event);

/*
 * An actor component that manages an array of Equipment Slots, which can each store a single item entry.
 * A group of extensions is shared with all slots. Extension Interface calls on this object only apply to extension shared
 * between all slots. Slot-specific extensions must be requested from the slot itself.
 */
UCLASS(Blueprintable, ClassGroup = ("Faerie"), meta = (BlueprintSpawnableComponent),
	HideCategories = (Collision, ComponentTick, Replication, ComponentReplication, Activation, Sockets, Navigation))
class FAERIEEQUIPMENT_API UFaerieEquipmentManager : public UActorComponent, public IFaerieTempInterfaceForGettingParentExtensions
{
	GENERATED_BODY()

public:
	UFaerieEquipmentManager();

	//~ UObject
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	//~ UObject

	//~ UActorComponent
	virtual void InitializeComponent() override;
	virtual void OnComponentCreated() override;
	virtual void ReadyForReplication() override;
	virtual void BeginPlay() override;
	//~ UActorComponent

	//~ IFaerieTempInterfaceForGettingParentExtensions
	virtual FFaerieItemContainerExtensions* GetExtensions() override { return &ExtensionData; }
	//~ IFaerieTempInterfaceForGettingParentExtensions

private:
	void AddDefaultSlots();
	void AddSubobjectsForReplication();

protected:
	void OnDataChangeEvent(const FFaerieItemProxy& Proxy, FFaerieInventoryTag Tag);
	void BroadcastSlotEvent(const FFaerieItemProxy& Proxy, FFaerieInventoryTag Event);

	UFaerieItemStackContainer* AddSlotImpl(FMassEntityManager& EntityManager, const FFaerieEquipmentSlotConfig& Config);

	static void ForEachContainer(TConstArrayView<const UFaerieItemStackContainer*> Containers, const FMassEntityManager& EntityManager, const TFunctionRef<EIteration(TNotNull<const UFaerieItemStackContainer*>)>& Func, bool Recursive);

	const UFaerieItemStackContainer* FindSlotImpl(const FMassEntityManager& EntityManager, FFaerieSlotTag SlotTag, bool Recursive) const;
	TArray<const UFaerieItemStackContainer*> FindSlotByTemplateImpl(const FMassEntityManager& EntityManager, const TNotNull<const UFaerieItemTemplate*> Template, bool Recursive) const;
	const UFaerieItemStackContainer* FindSlotByTrackerIDImpl(const FMassEntityManager& EntityManager, const FGuid& TrackerID) const;
	const UFaerieItemStackContainer* FindSlotToHoldItemImpl(const FMassEntityManager& EntityManager, const FFaerieItemProxy& Item, bool Recursive) const;

public:
	/**------------------------------*/
	/*		 SAVE DATA API			 */
	/**------------------------------*/

	FFaerieEquipmentSaveData MakeSaveData(const FMassEntityManager& EntityManager, Faerie::Container::FSaveParams Params) const;
	void LoadSaveData(FMassEntityManager& EntityManager, const FFaerieEquipmentSaveData& SaveData, Faerie::Container::FLoadParams Params);


	/**------------------------------*/
	/*			SLOTS API			 */
	/**------------------------------*/

	Faerie::Equipment::FSlotEvent::RegistrationType& GetOnEquipmentSlotEvent() { return OnEquipmentSlotEventNative; }

	UFUNCTION(BlueprintCallable, Category = "Faerie|EquipmentManager")
	void AddSlot(const FFaerieEquipmentSlotConfig& Config);

	UFUNCTION(BlueprintCallable, Category = "Faerie|EquipmentManager")
	bool RemoveSlot(FFaerieSlotTag Slot);

	// Switches the content of two slots, as long as the content of each can fit in the other.
	UFUNCTION(BlueprintCallable, Category = "Faerie|EquipmentManager")
	bool TrySwapSlots(FFaerieSlotTag SlotA, FFaerieSlotTag SlotB);

protected:
	UFUNCTION(BlueprintCallable, Category = "Faerie|EquipmentManager")
	TArray<UObject*> GetProxyObjects() const;

	/**
	 * Find a slot contained in this manager. Enable recursive to check slots contained in other slots.
	 */
	UFUNCTION(BlueprintCallable, Category = "Faerie|EquipmentManager")
	const UFaerieItemStackContainer* FindSlot(FFaerieSlotTag SlotID, bool Recursive = false) const;

	UFUNCTION(BlueprintCallable, Category = "Faerie|EquipmentManager")
	TArray<UFaerieItemStackContainer*> FindSlotsByTemplate(UFaerieItemTemplate* Template, bool Recursive = false) const;

	UFUNCTION(BlueprintCallable, Category = "Faerie|EquipmentManager")
	const UFaerieItemStackContainer* TryResolveTrackerID(FGuid TrackerID) const;

	UFUNCTION(BlueprintCallable, Category = "Faerie|EquipmentManager")
	const UFaerieItemStackContainer* FindSlotToHoldItem(const FFaerieItemProxy& Item, bool Recursive = false) const;

public:
	TConstArrayView<UFaerieItemStackContainer*> GetSlots() const { return Slots; }

	const UFaerieItemStackContainer* FindSlot(const FMassEntityManager& EntityManager, FFaerieSlotTag SlotID, bool Recursive = false) const;
	UFaerieItemStackContainer* FindSlot(const FMassEntityManager& EntityManager, FFaerieSlotTag SlotID, bool Recursive = false);

	/**
	 * Find a slot contained in this manager. Enable recursive to check slots contained in other slots.
	 */
	UFUNCTION(BlueprintCallable, Category = "Faerie|EquipmentManager")
	FFaerieItemProxy FindSlotProxy(FFaerieSlotTag SlotID, bool Recursive = false) const;


	/**------------------------------*/
	/*		 EXTENSIONS SYSTEM		 */
	/**------------------------------*/

	void WriteContainerData(FMassEntityManager& EntityManager, TNotNull<const UScriptStruct*> Type, const TFunctionRef<void(FStructView)>& Functor);


	/**------------------------------*/
	/*		 EXTRA UTILITIES		 */
	/**------------------------------*/

	// Gets all Slots and Storage objects for this manager and all contained items.
	// For only top-level containers, use GetSlots instead.
	UFUNCTION(BlueprintCallable, Category = "Faerie|EquipmentManager")
	TArray<FFaerieItemContainerPath> GetAllContainerPaths() const;

	UFUNCTION(BlueprintCallable, BlueprintPure = false, Category = "Faerie|EquipmentManager", meta = (DevelopmentOnly))
	void PrintSlotDebugInfo() const;


	/**------------------------------*/
	/*		C++ AND NATIVE EVENTS	 */
	/**------------------------------*/

protected:
	// A generic event when any slot is added, removed, or changed, either by adding or removing the item, or the item itself is changed.
	UPROPERTY(BlueprintAssignable, Transient, Category = "Events")
	FEquipmentChangedEvent OnEquipmentChangedEvent;

private:
	Faerie::Equipment::FSlotEvent OnEquipmentSlotEventNative;

protected:
	// Slots and their extensions to add to this equipment manager by default.
	UPROPERTY(EditAnywhere, Category = "Equipment")
	TArray<FFaerieEquipmentDefaultSlot> InstanceDefaultSlots;

	// @todo not correctly implemented as we are not a ContainerBase... but works for now
	UPROPERTY(EditAnywhere, Category = "Extensions")
	FFaerieItemContainerExtensions ExtensionData;

private:
	UPROPERTY(Replicated, DuplicateTransient)
	TArray<TObjectPtr<UFaerieItemStackContainer>> Slots;
};