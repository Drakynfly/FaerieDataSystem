// Copyright Guy (Drakynfly) Lundvall. All Rights Reserved.

#include "Extensions/ContainerTrackerExtension.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(ContainerTrackerExtension)

void FFaerieContainerTrackerExtension::CacheTransientData(FMassEntityManager& EntityManager,
	const TNotNull<const UFaerieItemContainerBase*> Container)
{
	// Generate a new guid only if we were initialized with an invalid one.
	if (!TrackerID.IsValid())
	{
		TrackerID = FGuid::NewGuid();
	}
}
