// Copyright Guy (Drakynfly) Lundvall. All Rights Reserved.

#include "FaerieInventoryGlobals.h"

namespace Faerie::Container
{
	bool TakeOwnershipOfImmutableStacks = false;

	static FAutoConsoleVariableRef CVarTakeOwnershipOfImmutableStacks(TEXT("fae.TakeOwnershipOfImmutableStacks"),
		TakeOwnershipOfImmutableStacks,
		TEXT("If enabled, all immutable stacks will be given a FFaerieMassItemOwningContainer fragment for their owning container, to allow calling Container::GetItemOwner. This requires duplicating the entity when removing a partial stack."), ECVF_Cheat);
}