// Copyright Guy (Drakynfly) Lundvall. All Rights Reserved.

#pragma once

#include "FaerieMassFragment.h"

#include "TrackedContainerRecordFragment.generated.h"

/**
 * Stores the last TrackerID stored in us by a container we were stored in. Updates each time a new Tracked container
 * takes ownership of us.
 * Useful for having items be able to remember the last "holster/sheathe" container they were in, when moved to other
 * temporary containers.
 */
USTRUCT()
struct FAERIEINVENTORY_API FFaerieTrackedContainerRecordFragment : public FFaerieMassFragment
{
	GENERATED_BODY()

	UPROPERTY()
	FGuid TrackerID;

____FAERIE_FRAGMENT_DECL(FFaerieTrackedContainerRecordFragment)
};
