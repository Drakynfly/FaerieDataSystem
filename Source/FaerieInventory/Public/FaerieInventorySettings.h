// Copyright Guy (Drakynfly) Lundvall. All Rights Reserved.

#pragma once

#include "Engine/DeveloperSettingsBackedByCVars.h"
#include "FaerieInventorySettings.generated.h"

/**
 * Settings for global container behavior.
 */
UCLASS(config = Project, defaultconfig, meta = (DisplayName = "Faerie Inventory"))
class FAERIEINVENTORY_API UFaerieInventorySettings : public UDeveloperSettingsBackedByCVars
{
	GENERATED_BODY()

public:
	// UDeveloperSettings implementation
	virtual FName GetCategoryName() const override;
	// End UDeveloperSettings implementation

	UPROPERTY(config, EditAnywhere, Category = "Ownership", meta = (ConsoleVariable = "fae.TakeOwnershipOfImmutableStacks"))
	bool TakeOwnershipOfImmutableStacks = false;
};