// Copyright Guy (Drakynfly) Lundvall. All Rights Reserved.

#include "Components/FaerieItemMeshComponent.h"
#include "FaerieItemMeshLoader.h"
#include "FaerieItemMeshLog.h"
#include "FaerieMeshStructs.h"
#include "FaerieMeshSubsystem.h"

#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"

#include "ConversionUtils/SceneComponentToDynamicMesh.h"

#include "DynamicMesh/DynamicMesh3.h"

#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/StreamableManager.h"
#include "Engine/World.h"
#include "Net/UnrealNetwork.h"
#include "Net/Core/PushModel/PushModel.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(FaerieItemMeshComponent)

using namespace Faerie;

UFaerieItemMeshComponent::UFaerieItemMeshComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
	PreferredTag = Mesh::Tags::MeshPurpose_Display;
	PreferredType = EItemMeshType::Static;
	ActualType = EItemMeshType::None;
}

void UFaerieItemMeshComponent::GetLifetimeReplicatedProps(TArray<class FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	FDoRepLifetimeParams SharedParams;
	SharedParams.bIsPushBased = true;

	DOREPLIFETIME_WITH_PARAMS_FAST(ThisClass, SkeletalMeshLeader, SharedParams)
	DOREPLIFETIME_WITH_PARAMS_FAST(ThisClass, PreferredTag, SharedParams)
}

void UFaerieItemMeshComponent::DestroyComponent(const bool bPromoteChildren)
{
	if (IsValid(MeshComponent))
	{
		MeshComponent->DestroyComponent();
		MeshComponent = nullptr;
	}

	Super::DestroyComponent(bPromoteChildren);
}

void UFaerieItemMeshComponent::UpdateCachedBounds()
{
	static constexpr UE::Conversion::FToMeshOptions StaticToMeshOptions = []()
	{
		UE::Conversion::FToMeshOptions ToMeshOptions;
		ToMeshOptions.LODType = UE::Conversion::EMeshLODType::RenderData;
		ToMeshOptions.bUseClosestLOD = false;
		return ToMeshOptions;
	}();

	constexpr bool bTransformToWorld = false;
	static FTransform LocalToWorld;
	static FText ErrorMessage;

	QUICK_SCOPE_CYCLE_COUNTER(STAT_UBoundsCachingSkeletalMeshComponent_UpdateCachedBounds)

	// Make sure skeletal mesh has its animation initialized.
	Cast<USkeletalMeshComponent>(MeshComponent)->RefreshBoneTransforms();

	UE::Geometry::FDynamicMesh3 NewMesh;
	if (UE::Conversion::SceneComponentToDynamicMesh(MeshComponent, StaticToMeshOptions, bTransformToWorld, NewMesh, LocalToWorld, ErrorMessage))
	{
		CachedBounds = static_cast<FBox>(NewMesh.GetBounds(true));
	}
	else
	{
		CachedBounds.Reset();
	}
}

void UFaerieItemMeshComponent::OnSourceProxyDataChanged(const FFaerieItemProxy& Item, FGameplayTag ChangeType)
{
	// @todo we could try to filter this based on changes that would effect the mesh result, rather then repeatedly
	// rebuilding any time any data is changed... I can see this getting annoying for rebuilding weapon/armor meshes each time
	// durability is removed.
	LoadMeshFromSource(true, false);
}

void UFaerieItemMeshComponent::LoadMeshFromSource(const bool Async, const bool ClearExistingDataDuringAsync)
{
	if (!SourceProxy.HasValidStack())
	{
		return;
	}

	if (AsyncMeshLoadingHandle.IsValid())
	{
		AsyncMeshLoadingHandle->CancelHandle();
		AsyncMeshLoadingHandle.Reset();
	}

	UFaerieMeshSubsystem* MeshSubsystem = GetWorld()->GetSubsystem<UFaerieMeshSubsystem>();
	if (!IsValid(MeshSubsystem))
	{
#if WITH_EDITOR
		if (const UFaerieItemAsset* ItemAsset = SourceProxy.GetItemAsset())
		{
			// @todo: this is a hack to allow the editor to load meshes when world subsystems aren't available...
			auto Loader = GetMutableDefault<UFaerieItemMeshLoader>();
			Loader->LoadMeshFromAssetSynchronous(ItemAsset, PreferredTag, MeshData);
			RebuildMesh();
		}
#endif
		return;
	}

	if (Async)
	{
		if (ClearExistingDataDuringAsync)
		{
			ClearMeshData();
		}

		AsyncMeshLoadingHandle = MeshSubsystem->LoadMeshFromProxyAsynchronous(SourceProxy, PreferredTag,
			Mesh::FAsyncLoadResult::CreateUObject(this, &ThisClass::AsyncLoadMeshReturn));
	}
	else
	{
		MeshSubsystem->LoadMeshFromProxySynchronous(SourceProxy, PreferredTag, MeshData);
		RebuildMesh();
	}
}

void UFaerieItemMeshComponent::AsyncLoadMeshReturn(const bool Success, FFaerieItemMesh&& InMeshData)
{
	if (Success)
	{
		MeshData = MoveTemp(InMeshData);
		RebuildMesh();
	}
	else
	{
		ClearMeshData();
	}

	if (AsyncMeshLoadingHandle.IsValid())
	{
		AsyncMeshLoadingHandle->CancelHandle();
		AsyncMeshLoadingHandle.Reset();
	}
}

void UFaerieItemMeshComponent::RebuildMesh()
{
	EItemMeshType NewMeshType = EItemMeshType::None;

	// Select new type by preferred first
	switch (PreferredType)
	{
	case EItemMeshType::None:
		// Fallthrough to first valid mesh.
	case EItemMeshType::Skeletal:
		// Check skeletal next
		if (MeshData.IsSkeletal())
		{
			NewMeshType = EItemMeshType::Skeletal;
			break;
		}
	case EItemMeshType::Static:
		// Check static last
		if (MeshData.IsStatic())
		{
			NewMeshType = EItemMeshType::Static;
			break;
		}
		break;
	default: checkNoEntry();
	}

	// If the new type is not valid yet, select by what is actually present instead.
	if (NewMeshType == EItemMeshType::None)
	{
		if (MeshData.IsStatic())
		{
			NewMeshType = EItemMeshType::Static;
		}
		else if (MeshData.IsSkeletal())
		{
			NewMeshType = EItemMeshType::Skeletal;
		}
	}

	// If we are switching types, then destroy the old component if it exists.
	if (NewMeshType != ActualType)
	{
		if (IsValid(MeshComponent))
		{
			MeshComponent->DestroyComponent();
			MeshComponent = nullptr;
		}

		ActualType = NewMeshType;
	}

	if (NewMeshType == EItemMeshType::None)
	{
		if (WarnIfMeshInvalid)
		{
			// Warn if we have switched to None illegally.
			UE_LOGF(LogFaerieItemMesh, Error, "No valid mesh in Mesh Data.")
		}
		return;
	}

	// Create the appropriate new mesh component for the type.
	if (!IsValid(MeshComponent))
	{
#if WITH_EDITOR
		// If we are in a runtime context where we have an owning actor, use that.
		UObject* Outer;
		if (GetOwner())
		{
			Outer = GetOwner();
		}
		// But in editor-only contexts, just parent the mesh components to the world.
		else
		{
			Outer = GetWorld();
		}
#else
		UObject* Outer = GetOwner();
#endif

		switch (ActualType)
		{
		case EItemMeshType::None: break;
		case EItemMeshType::Static:
			MeshComponent = NewObject<UStaticMeshComponent>(Outer);
			break;
		case EItemMeshType::Skeletal:
			MeshComponent = NewObject<USkeletalMeshComponent>(Outer);
			break;
		default: checkNoEntry();
		}

		MeshComponent->RegisterComponentWithWorld(GetWorld());

		// *This* component controls the transform, so hard snap the mesh component to ourself.
		MeshComponent->AttachToComponent(this, FAttachmentTransformRules::SnapToTargetIncludingScale);
	}

	bool CanCenterByBounds = CenterMeshByBounds;

	// Load the mesh and materials to the mesh component.
	switch (ActualType)
	{
	case EItemMeshType::None: break;
	case EItemMeshType::Static:
		if (UStaticMeshComponent* StaticMesh = Cast<UStaticMeshComponent>(MeshComponent))
		{
			StaticMesh->SetCollisionEnabled(CollisionType);
			StaticMesh->SetStaticMesh(MeshData.GetStatic_Unsafe());
			for (int32 i = 0; i < MeshData.Materials.Num(); ++i)
			{
				const TObjectPtr<UMaterialInterface> MaterialOverride = MeshData.Materials[i].Material;
				if (IsValid(MaterialOverride))
				{
					StaticMesh->SetMaterial(i, MaterialOverride);
				}
			}
		}
		break;
	case EItemMeshType::Skeletal:
		if (USkeletalMeshComponent* SkeletalMesh = Cast<USkeletalMeshComponent>(MeshComponent))
		{
			SkeletalMesh->SetCollisionEnabled(CollisionType);

			auto&& Skeletal = MeshData.GetSkeletal();
			SkeletalMesh->SetSkeletalMesh(ConstCast(Skeletal.Mesh));

			// Try to set up animation. Disable CenterByBounds while animating.
			if (IsValid(Skeletal.AnimClass))
			{
				SkeletalMesh->SetAnimInstanceClass(Skeletal.AnimClass);
				//CanCenterByBounds = false;
			}
			else if (IsValid(Skeletal.AnimationAsset))
			{
				SkeletalMesh->PlayAnimation(Skeletal.AnimationAsset, true);
				//CanCenterByBounds = false;
			}
			else if (IsValid(SkeletalMeshLeader))
			{
				// If there is no Animation Class or Asset, maybe we were supposed to be a LeaderPose component.
				SkeletalMesh->SetLeaderPoseComponent(SkeletalMeshLeader, true);
				CanCenterByBounds = false;
			}

			// Setup Materials
			for (int32 i = 0; i < MeshData.Materials.Num(); ++i)
			{
				const TObjectPtr<UMaterialInterface> MaterialOverride = MeshData.Materials[i].Material;
				if (IsValid(MaterialOverride))
				{
					SkeletalMesh->SetMaterial(i, MaterialOverride);
				}
			}

			if (CacheSkeletalBoundsInPose)
			{
				UpdateCachedBounds();
			}
		}
		break;
	default: checkNoEntry();
	}

	if (CanCenterByBounds)
	{
		const FBoxSphereBounds MeshBounds = GetMeshBounds();
		MeshComponent->AddLocalOffset(-MeshBounds.Origin);
	}

#if WITH_EDITOR
	MeshComponent->bSelectable = true;
#endif

	OnMeshRebuiltNative.Broadcast(this);
	OnMeshRebuilt.Broadcast();
}

void UFaerieItemMeshComponent::ClearMeshData()
{
	ActualType = EItemMeshType::None;
	MeshData = FFaerieItemMesh();

	if (IsValid(MeshComponent))
	{
		MeshComponent->DestroyComponent();
		MeshComponent = nullptr;
	}
}

void UFaerieItemMeshComponent::OnRep_SkeletalMeshLeader()
{
	if (USkeletalMeshComponent* SkeletalMesh = Cast<USkeletalMeshComponent>(MeshComponent))
	{
		if (IsValid(SkeletalMeshLeader))
		{
			SkeletalMesh->SetLeaderPoseComponent(SkeletalMeshLeader, true);
		}
		else
		{
			SkeletalMesh->SetLeaderPoseComponent(nullptr, true);
		}
	}
}

void UFaerieItemMeshComponent::OnRep_PreferredTag()
{
	LoadMeshFromSource(true, false);
}

void UFaerieItemMeshComponent::SetItemMeshFromProxy(const FFaerieItemProxy& InProxy)
{
	//if (SourceProxy != InProxy)
	{
		if (SourceProxy.HasValidStack())
		{
			// @todo unsubscribe from data change events
		}

		SourceProxy = InProxy;

		if (SourceProxy.HasValidStack())
		{
			// @todo subscribe to data change events
		}

		// Item changed, so clear existing data.
		LoadMeshFromSource(true, true);
	}
}

#if WITH_EDITOR
void UFaerieItemMeshComponent::SetItemMeshFromAsset(const TNotNull<const UFaerieItemAsset*> ItemAsset)
{
	UFaerieMeshSubsystem* MeshSubsystem = GetWorld()->GetSubsystem<UFaerieMeshSubsystem>();
	if (IsValid(MeshSubsystem))
	{
		MeshSubsystem->LoadMeshFromAssetSynchronous(ItemAsset, PreferredTag, MeshData);
		RebuildMesh();
		return;
	}


	// @todo: this is a hack to allow the editor to load meshes when world subsystems aren't available...
	auto Loader = GetMutableDefault<UFaerieItemMeshLoader>();
	Loader->LoadMeshFromAssetSynchronous(ItemAsset, PreferredTag, MeshData);
	RebuildMesh();
}
#endif

void UFaerieItemMeshComponent::SetSkeletalMeshLeaderPoseComponent(USkinnedMeshComponent* LeaderComponent)
{
	COMPARE_ASSIGN_AND_MARK_PROPERTY_DIRTY(ThisClass, SkeletalMeshLeader, LeaderComponent, this);
}

void UFaerieItemMeshComponent::ClearItemMesh()
{
	if (AsyncMeshLoadingHandle.IsValid())
	{
		AsyncMeshLoadingHandle->CancelHandle();
		AsyncMeshLoadingHandle.Reset();
	}

	ActualType = EItemMeshType::None;
	MeshData = FFaerieItemMesh();

	if (SourceProxy.HasValidStack())
	{
		// @todo unsubscribe from data change events
	}

	SourceProxy = FFaerieItemProxy();

	if (IsValid(MeshComponent))
	{
		MeshComponent->DestroyComponent();
		MeshComponent = nullptr;
	}
}

void UFaerieItemMeshComponent::SetPreferredTag(const FGameplayTag MeshTag)
{
	if (PreferredTag != MeshTag)
	{
		MARK_PROPERTY_DIRTY_FROM_NAME(ThisClass, PreferredTag, this);
		PreferredTag = MeshTag;
		LoadMeshFromSource(true, false);
	}
}

void UFaerieItemMeshComponent::SetPreferredMeshType(const EItemMeshType MeshType)
{
	if (PreferredType != MeshType)
	{
		PreferredType = MeshType;
		RebuildMesh();
	}
}

FBoxSphereBounds UFaerieItemMeshComponent::GetMeshBounds() const
{
	switch (ActualType)
	{
	case EItemMeshType::Static: return MeshData.GetStatic()->GetBounds();
	case EItemMeshType::Skeletal:
		{
			if (CacheSkeletalBoundsInPose && CachedBounds.IsSet())
			{
				return CachedBounds.GetValue();
			}
			return MeshData.GetSkeletal().Mesh->GetBounds();
		}
	default: return FBoxSphereBounds();
	}
}