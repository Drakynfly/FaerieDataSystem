// Copyright Guy (Drakynfly) Lundvall. All Rights Reserved.

#pragma once

#include "FaerieItemContainerStructs.h"
#include "FaerieItemProxy.h"

#include "FaerieItemProxyBase.generated.h"

UINTERFACE(NotBlueprintable)
class UFaerieContainerProxy : public UFaerieItemDataProxy
{
	GENERATED_BODY()
};

/**
 * A proxy that is aware of FaerieInventory module types.
 */
class IFaerieContainerProxy : public IFaerieItemDataProxy
{
	GENERATED_BODY()

public:
	virtual UFaerieItemContainerBase* Proxy_GetContainer() const PURE_VIRTUAL(IFaerieContainerProxy::GetContainer, return nullptr; )
	virtual FFaerieAddress Proxy_GetAddress() const PURE_VIRTUAL(IFaerieContainerProxy::GetAddress, return FFaerieAddress(); )

private:
#if WITH_EDITOR
	// As IFaerieContainerProxy is only implemented by runtime containers, it will never provide an item asset object.
	// ReSharper disable once CppOverrideWithDifferentVisibility
	virtual const UFaerieItemAsset* GetItemAsset() const override final { return nullptr; }
#endif
};