// Copyright GSS. All Rights Reserved.

#include "GSS_DrawRangeComponent.h"

#include "Components/HierarchicalInstancedStaticMeshComponent.h"
#include "Components/ShapeComponent.h"
#include "Components/SceneComponent.h"
#include "Components/LineBatchComponent.h"
#include "Components/TextRenderComponent.h"
#include "Components/PrimitiveComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"
#include "UObject/UnrealType.h"

namespace
{
	constexpr float DefaultCubeSize = 100.0f;
	uint32 NextDrawRangeBatchId = 0x47535200; // "GSR"

	uint32 AllocateDrawRangeBatchId()
	{
		++NextDrawRangeBatchId;
		return NextDrawRangeBatchId == ULineBatchComponent::INVALID_ID
			? ++NextDrawRangeBatchId
			: NextDrawRangeBatchId;
	}
}

UGSS_DrawRangeComponent::UGSS_DrawRangeComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
	DebugLineBatchId = AllocateDrawRangeBatchId();

	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeFinder(TEXT("/Engine/BasicShapes/Cube.Cube"));
	if (CubeFinder.Succeeded())
	{
		LineMesh = CubeFinder.Object;
	}
}

bool UGSS_DrawRangeComponent::DrawMergedActorBounds(const TArray<AActor*>& Actors)
{
	CachedActors.Reset();
	CachedActors.Reserve(Actors.Num());
	for (AActor* Actor : Actors)
	{
		if (IsValid(Actor))
		{
			CachedActors.Add(Actor);
		}
	}
	return RedrawCachedActors();
}

void UGSS_DrawRangeComponent::ClearDrawRange()
{
	ClearDebugLineBatch();
	if (MaterialLineInstances)
	{
		MaterialLineInstances->ClearInstances();
		MaterialLineInstances->SetVisibility(false, true);
	}
	CachedActors.Reset();
}

void UGSS_DrawRangeComponent::OnComponentDestroyed(bool bDestroyingHierarchy)
{
	ClearDrawRange();
	Super::OnComponentDestroyed(bDestroyingHierarchy);
}

#if WITH_EDITOR
void UGSS_DrawRangeComponent::PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent)
{
	Super::PostEditChangeProperty(PropertyChangedEvent);
	if (!CachedActors.IsEmpty())
	{
		RedrawCachedActors();
	}
}
#endif

UHierarchicalInstancedStaticMeshComponent* UGSS_DrawRangeComponent::GetOrCreateMaterialLineInstances()
{
	if (MaterialLineInstances)
	{
		return MaterialLineInstances;
	}

	AActor* Owner = GetOwner();
	if (!Owner || !LineMesh)
	{
		return nullptr;
	}

	MaterialLineInstances = NewObject<UHierarchicalInstancedStaticMeshComponent>(
		Owner,
		TEXT("DrawRangeMaterialLineInstances"),
		RF_Transient);
	Owner->AddInstanceComponent(MaterialLineInstances);
	if (USceneComponent* RootComponent = Owner->GetRootComponent())
	{
		MaterialLineInstances->SetupAttachment(RootComponent);
	}
	MaterialLineInstances->SetStaticMesh(LineMesh);
	MaterialLineInstances->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	MaterialLineInstances->SetCanEverAffectNavigation(false);
	MaterialLineInstances->SetCastShadow(false);
	MaterialLineInstances->SetAbsolute(true, true, true);
	MaterialLineInstances->RegisterComponent();
	return MaterialLineInstances;
}

bool UGSS_DrawRangeComponent::RedrawCachedActors()
{
	ClearDebugLineBatch();
	if (MaterialLineInstances)
	{
		MaterialLineInstances->ClearInstances();
		MaterialLineInstances->SetVisibility(false, true);
	}

	FBox MergedBounds(EForceInit::ForceInit);
	TSet<const AActor*> ProcessedActors;
	for (const TWeakObjectPtr<AActor>& CachedActor : CachedActors)
	{
		AActor* RootActor = CachedActor.Get();
		if (!IsValid(RootActor) || ProcessedActors.Contains(RootActor))
		{
			continue;
		}

		TArray<AActor*> ActorsToProcess;
		ActorsToProcess.Reserve(1);
		ActorsToProcess.Add(RootActor);
		// 附着层级可能超过一层；递归收集并通过集合去重，避免同一 Actor 被重复合并。
		RootActor->GetAttachedActors(ActorsToProcess, false, true);
		for (const AActor* Actor : ActorsToProcess)
		{
			if (!IsValid(Actor) || ProcessedActors.Contains(Actor))
			{
				continue;
			}
			ProcessedActors.Add(Actor);

			FBox ActorBounds(EForceInit::ForceInit);
			if (GetActorDrawBounds(Actor, ActorBounds))
			{
				MergedBounds += ActorBounds;
			}
		}
	}

	if (!MergedBounds.IsValid || MergedBounds.GetSize().IsNearlyZero())
	{
		return false;
	}
	return DrawBounds(MergedBounds);
}

bool UGSS_DrawRangeComponent::GetActorDrawBounds(const AActor* Actor, FBox& OutBounds) const
{
	OutBounds = FBox(EForceInit::ForceInit);
	if (!IsValid(Actor))
	{
		return false;
	}

	if (!bUseVisibleMeshBoundsOnly)
	{
		OutBounds = Actor->GetComponentsBoundingBox(true);
		return OutBounds.IsValid != 0;
	}

	TInlineComponentArray<UPrimitiveComponent*> PrimitiveComponents;
	Actor->GetComponents(PrimitiveComponents);
	for (const UPrimitiveComponent* Component : PrimitiveComponents)
	{
		if (!IsValid(Component) || !Component->IsRegistered() || Component->IsVisible() == 0)
		{
			continue;
		}

		// 边界应表达实际模型占用范围，不能被编辑器交互盒、调试线或标注文字扩大。
		if (Component->IsA<UShapeComponent>()
			|| Component->IsA<ULineBatchComponent>()
			|| Component->IsA<UTextRenderComponent>())
		{
			continue;
		}

		const FBox ComponentBounds = Component->Bounds.GetBox();
		if (ComponentBounds.IsValid)
		{
			OutBounds += ComponentBounds;
		}
	}
	return OutBounds.IsValid != 0;
}

void UGSS_DrawRangeComponent::ClearDebugLineBatch() const
{
	if (const UWorld* World = GetWorld())
	{
		if (ULineBatchComponent* PersistentBatcher = World->PersistentLineBatcher)
		{
			PersistentBatcher->ClearBatch(DebugLineBatchId);
		}
	}
}

bool UGSS_DrawRangeComponent::DrawBounds(const FBox& Bounds)
{
	const FBox DisplayBounds = Bounds.ExpandBy(FMath::Max(0.0f, BoundaryOutwardOffset));
	const FVector Size = DisplayBounds.GetSize();
	const float MinimumDimension = Size.GetMin();
	if (MinimumDimension <= KINDA_SMALL_NUMBER)
	{
		return false;
	}

	const float MinimumCornerLengthValue = FMath::Max(0.0f, MinimumCornerLength);
	const float MaximumCornerLengthValue = FMath::Max(MinimumCornerLengthValue, MaximumCornerLength);
	const float CornerLength = FMath::Min(
		FMath::Max(MinimumCornerLengthValue, MinimumDimension * FMath::Clamp(CornerLengthRatio, 0.001f, 0.5f)),
		FMath::Min(MaximumCornerLengthValue, MinimumDimension * 0.5f));
	const float MinimumLineThicknessValue = FMath::Max(0.0f, MinimumLineThickness);
	const float MaximumLineThicknessValue = FMath::Max(MinimumLineThicknessValue, MaximumLineThickness);
	const float LineThickness = FMath::Min(
		FMath::Max(MinimumLineThicknessValue, MinimumDimension * FMath::Clamp(LineThicknessRatio, 0.0001f, 0.1f)),
		MaximumLineThicknessValue);

	struct FRangeLineSegment
	{
		FVector Start;
		FVector End;
	};
	TArray<FRangeLineSegment, TInlineAllocator<24>> Segments;
	Segments.Reserve(24);
	for (int32 XIndex = 0; XIndex < 2; ++XIndex)
	{
		for (int32 YIndex = 0; YIndex < 2; ++YIndex)
		{
			for (int32 ZIndex = 0; ZIndex < 2; ++ZIndex)
			{
				const FVector Corner(
					XIndex == 0 ? DisplayBounds.Min.X : DisplayBounds.Max.X,
					YIndex == 0 ? DisplayBounds.Min.Y : DisplayBounds.Max.Y,
					ZIndex == 0 ? DisplayBounds.Min.Z : DisplayBounds.Max.Z);
				const FVector Direction(
					XIndex == 0 ? 1.0f : -1.0f,
					YIndex == 0 ? 1.0f : -1.0f,
					ZIndex == 0 ? 1.0f : -1.0f);
				Segments.Add({ Corner, Corner + FVector(Direction.X * CornerLength, 0.0f, 0.0f) });
				Segments.Add({ Corner, Corner + FVector(0.0f, Direction.Y * CornerLength, 0.0f) });
				Segments.Add({ Corner, Corner + FVector(0.0f, 0.0f, Direction.Z * CornerLength) });
			}
		}
	}

	if (BoundaryMaterial)
	{
		UHierarchicalInstancedStaticMeshComponent* Instances = GetOrCreateMaterialLineInstances();
		if (!Instances)
		{
			return false;
		}
		if (!BoundaryDynamicMaterial || BoundaryDynamicMaterialSource.Get() != BoundaryMaterial)
		{
			BoundaryDynamicMaterial = UMaterialInstanceDynamic::Create(BoundaryMaterial, this);
			BoundaryDynamicMaterialSource = BoundaryMaterial;
		}
		Instances->SetMaterial(0, BoundaryDynamicMaterial ? BoundaryDynamicMaterial : BoundaryMaterial);
		if (BoundaryDynamicMaterial)
		{
			BoundaryDynamicMaterial->SetVectorParameterValue(TEXT("Color"), BoundaryColor);
		}

		for (const FRangeLineSegment& Segment : Segments)
		{
			const FVector Delta = Segment.End - Segment.Start;
			const FVector Center = (Segment.Start + Segment.End) * 0.5f;
			const FQuat Rotation = FQuat::FindBetweenNormals(FVector::ForwardVector, Delta.GetSafeNormal());
			const FVector InstanceScale(Delta.Length() / DefaultCubeSize, LineThickness / DefaultCubeSize, LineThickness / DefaultCubeSize);
			Instances->AddInstance(FTransform(Rotation, Center, InstanceScale), true);
		}
		Instances->SetVisibility(true, true);
		return true;
	}

	BoundaryDynamicMaterial = nullptr;
	BoundaryDynamicMaterialSource.Reset();
	UWorld* World = GetWorld();
	if (!World || !World->PersistentLineBatcher)
	{
		return false;
	}
	for (const FRangeLineSegment& Segment : Segments)
	{
		World->PersistentLineBatcher->DrawLine(
			Segment.Start,
			Segment.End,
			BoundaryColor,
			SDPG_World,
			LineThickness,
			-1.0f,
			DebugLineBatchId);
	}
	return true;
}
