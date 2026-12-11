// Copyright Guy (Drakynfly) Lundvall. All Rights Reserved.

#pragma once

#include "ItemContainerExtensionBase.h"
#include "ContainerTrackerExtension.generated.h"

/**
 * A Tracker Extension marks a container with a "TrackerID", a guid, that is copied to any item stored inside.
 * This allows this container to be retrieved, even if the item is released from our hold. If the item is moved to a
 * different container with a tracker, it's stored guid will be updated to the new container.
 */
USTRUCT()
struct FAERIEINVENTORY_API FFaerieContainerTrackerExtension : public FFaerieItemContainerExtensionBase
{
	GENERATED_BODY()

	virtual void CacheTransientData(FMassEntityManager& EntityManager, TNotNull<const UFaerieItemContainerBase*> Container) override;

	UE_REWRITE const FGuid& GetTrackerID() const { return TrackerID; }

protected:
	// Not exposed to BP, this is only initialized by CacheTransientData.
	UPROPERTY()
	FGuid TrackerID;
};
