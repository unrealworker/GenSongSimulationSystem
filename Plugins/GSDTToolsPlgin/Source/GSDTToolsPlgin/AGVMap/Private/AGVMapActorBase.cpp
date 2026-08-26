#include "AGVMapActorBase.h"

#include "AGVMapBlueprintLibrary.h"
#include "AGVMapRenderer.h"
#include "AGVMapTransformCacheService.h"

#include "Components/ArrowComponent.h"
#include "Components/HierarchicalInstancedStaticMeshComponent.h"
#include "Components/SceneComponent.h"
#include "Components/TextRenderComponent.h"
#include "Materials/MaterialInterface.h"
#include "Kismet/GameplayStatics.h"
#include "Engine/StaticMesh.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
	constexpr float RouteHeightOffset = -0.5f;
	constexpr int32 MaxPointCodeDigits = 5;
	constexpr float PointCodeVisibilityUpdateInterval = 0.2f;

	/** 解析道路材质，兼容旧持久化地图中尚未保存道路材质的情况。 */
	UMaterialInterface* ResolveRoadMaterial(
		const FAGVMapPersistentHISMVisualConfig& PersistentConfig,
		UMaterialInterface* ConfiguredMaterial,
		const UHierarchicalInstancedStaticMeshComponent* RoadComponent,
		bool bPreferPersistentConfig)
	{
		if (bPreferPersistentConfig && PersistentConfig.Material)
		{
			return PersistentConfig.Material.Get();
		}

		if (ConfiguredMaterial)
		{
			return ConfiguredMaterial;
		}

		if (PersistentConfig.Material)
		{
			return PersistentConfig.Material.Get();
		}

		if (RoadComponent && RoadComponent->GetMaterial(0))
		{
			return RoadComponent->GetMaterial(0);
		}

		return LoadObject<UMaterialInterface>(nullptr, TEXT("/GSDTToolsPlgin/Material/Mat_Point.Mat_Point"));
	}

	bool ShouldUseMap(int32 MapCode, const TArray<int32>& AllowedMapCodes)
	{
		return AllowedMapCodes.IsEmpty() || AllowedMapCodes.Contains(MapCode);
	}

	FVector BuildGeneratedMapLocation(
		float X,
		float Y,
		float ScaleX,
		float ScaleY,
		const FAGVMapCoordinateSystem& CoordinateSystem)
	{
		return CoordinateSystem.Origin
			+ CoordinateSystem.XAxis.GetSafeNormal() * ((X - CoordinateSystem.MapOriginX) * ScaleX)
			+ CoordinateSystem.YAxis.GetSafeNormal() * ((Y - CoordinateSystem.MapOriginY) * ScaleY);
	}

	FRotator BuildGeneratedMapRotation(float YawDegrees, const FAGVMapCoordinateSystem& CoordinateSystem)
	{
		const float YawRadians = FMath::DegreesToRadians(YawDegrees);
		const FVector WorldForward =
			CoordinateSystem.XAxis.GetSafeNormal() * FMath::Cos(YawRadians)
			+ CoordinateSystem.YAxis.GetSafeNormal() * FMath::Sin(YawRadians);

		return WorldForward.IsNearlyZero() ? FRotator::ZeroRotator : WorldForward.Rotation();
	}

	bool AddRouteSegmentTransform(
		const FVector& StartLocation,
		const FVector& EndLocation,
		float RouteScale,
		TArray<FTransform>& OutTransforms,
		FText& OutError,
		int64 RoadCode)
	{
		const FVector Delta = EndLocation - StartLocation;
		const float Length = Delta.Size();
		if (Length <= KINDA_SMALL_NUMBER)
		{
			UE_LOG(LogTemp, Warning, TEXT("AGVMap skipped zero length route segment: Road=%lld"), RoadCode);
			return true;
		}

		const FVector MidPoint = (StartLocation + EndLocation) * 0.5f;
		const FRotator Rotation = Delta.Rotation();
		const FVector Scale(Length, RouteScale, 1.0f);
		OutTransforms.Add(FTransform(Rotation, MidPoint + FVector::UpVector * RouteHeightOffset, Scale));
		return true;
	}

	FVector BuildRouteLocalMapLocation(float X, float Y, float ScaleX, float ScaleY, const FAGVMapCoordinateSystem& CoordinateSystem)
	{
		return FVector(
			(X - CoordinateSystem.MapOriginX) * ScaleX,
			(Y - CoordinateSystem.MapOriginY) * ScaleY,
			0.0f);
	}

	FVector BuildRouteWorldLocationFromLocal(const FVector2D& LocalLocation, const FAGVMapCoordinateSystem& CoordinateSystem)
	{
		return CoordinateSystem.Origin
			+ CoordinateSystem.XAxis.GetSafeNormal() * LocalLocation.X
			+ CoordinateSystem.YAxis.GetSafeNormal() * LocalLocation.Y;
	}

	void AddSelectedMapBoundsPoint(float X, float Y, bool& bHasBounds, float& MinX, float& MinY, float& MaxX, float& MaxY)
	{
		if (!bHasBounds)
		{
			MinX = X;
			MinY = Y;
			MaxX = X;
			MaxY = Y;
			bHasBounds = true;
			return;
		}

		MinX = FMath::Min(MinX, X);
		MinY = FMath::Min(MinY, Y);
		MaxX = FMath::Max(MaxX, X);
		MaxY = FMath::Max(MaxY, Y);
	}

	bool ResolveSelectedMapCenterOrigin(const FCompleteMapData& MapData, const TArray<int32>& MapCodes, FAGVMapCoordinateSystem& CoordinateSystem)
	{
		bool bHasBounds = false;
		float MinX = 0.0f;
		float MinY = 0.0f;
		float MaxX = 0.0f;
		float MaxY = 0.0f;

		for (const FMapData& Map : MapData.maps)
		{
			if (!ShouldUseMap(Map.code, MapCodes))
			{
				continue;
			}

			for (const FMapNode& Node : Map.nodes)
			{
				AddSelectedMapBoundsPoint(Node.x, Node.y, bHasBounds, MinX, MinY, MaxX, MaxY);
			}

			for (const FMapRoad& Road : Map.roads)
			{
				for (const FMapControlPoint& ControlPoint : Road.controlpoints)
				{
					AddSelectedMapBoundsPoint(ControlPoint.x, ControlPoint.y, bHasBounds, MinX, MinY, MaxX, MaxY);
				}
			}
		}

		if (bHasBounds)
		{
			CoordinateSystem.MapOriginX = (MinX + MaxX) * 0.5f;
			CoordinateSystem.MapOriginY = (MinY + MaxY) * 0.5f;
			return true;
		}

		return false;
	}

	bool AreNodeCodeArraysEqual(const TArray<int32>& A, const TArray<int32>& B)
	{
		if (A.Num() != B.Num())
		{
			return false;
		}

		for (int32 Index = 0; Index < A.Num(); ++Index)
		{
			if (A[Index] != B[Index])
			{
				return false;
			}
		}

		return true;
	}

	float CalculatePointCodeWorldSize(int32 CodeLength, float PointScale, float PointCodeScale, const UStaticMesh* PointMesh)
	{
		const int32 SafeCodeLength = FMath::Clamp(CodeLength, 1, MaxPointCodeDigits);
		float PointDiameter = FMath::Max(PointScale * 2.0f, 1.0f);
		if (PointMesh)
		{
			const FBoxSphereBounds MeshBounds = PointMesh->GetBounds();
			const float MeshDiameter = FMath::Min(MeshBounds.BoxExtent.X, MeshBounds.BoxExtent.Y) * 2.0f;
			if (MeshDiameter > KINDA_SMALL_NUMBER)
			{
				PointDiameter = MeshDiameter * PointScale;
			}
		}

		constexpr float TargetFillRatio = 0.78f;
		constexpr float DigitWidthRatio = 0.62f;
		const float TargetTextWidth = PointDiameter * TargetFillRatio;
		const float SizeByWidth = TargetTextWidth / (static_cast<float>(SafeCodeLength) * DigitWidthRatio);
		return FMath::Max(SizeByWidth * PointCodeScale, 0.1f);
	}

	bool HasSameMapPose(const FTransform& A, const FTransform& B)
	{
		return A.GetLocation().Equals(B.GetLocation()) && A.GetRotation().Equals(B.GetRotation());
	}

}

AGVMapActorBase::AGVMapActorBase()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;

	static ConstructorHelpers::FObjectFinder<UStaticMesh> PointMeshFinder(TEXT("/Script/Engine.StaticMesh'/GSDTToolsPlgin/Mesh/SM_Point.SM_Point'"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> RoadMeshFinder(TEXT("/Script/Engine.StaticMesh'/GSDTToolsPlgin/Mesh/SM_Plane_Line.SM_Plane_Line'"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> PointMaterialFinder(TEXT("/Script/Engine.Material'/GSDTToolsPlgin/Material/Mat_Point.Mat_Point'"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> RouteHighlightMaterialFinder(TEXT("/Script/Engine.Material'/GSDTToolsPlgin/Material/Mat_RoutRoad.Mat_RoutRoad'"));

	if (PointMaterialFinder.Succeeded())
	{
		GenerateConfig.Mat_Point = PointMaterialFinder.Object;
	}
	if (RouteHighlightMaterialFinder.Succeeded())
	{
		GenerateConfig.Mat_RouteHighlight = RouteHighlightMaterialFinder.Object;
	}
	DefaultSceneRoot = CreateDefaultSubobject<USceneComponent>(TEXT("DefaultSceneRoot"));
	SetRootComponent(DefaultSceneRoot);

	HISM_Point = CreateDefaultSubobject<UHierarchicalInstancedStaticMeshComponent>(TEXT("HISM_Point"));
	HISM_Point->SetupAttachment(DefaultSceneRoot);
	HISM_Point->SetMobility(EComponentMobility::Movable);
	HISM_Point->SetUsingAbsoluteScale(true);
	if (PointMeshFinder.Succeeded())
	{
		HISM_Point->SetStaticMesh(PointMeshFinder.Object);
	}

	HISM_Road = CreateDefaultSubobject<UHierarchicalInstancedStaticMeshComponent>(TEXT("HISM_Road"));
	HISM_Road->SetupAttachment(DefaultSceneRoot);
	HISM_Road->SetMobility(EComponentMobility::Movable);
	HISM_Road->SetUsingAbsoluteScale(true);
	if (RoadMeshFinder.Succeeded())
	{
		HISM_Road->SetStaticMesh(RoadMeshFinder.Object);
	}

	HISM_Point_Elevator = CreateDefaultSubobject<UHierarchicalInstancedStaticMeshComponent>(TEXT("HISM_Point_Elevator"));
	HISM_Point_Elevator->SetupAttachment(DefaultSceneRoot);
	HISM_Point_Elevator->SetMobility(EComponentMobility::Movable);
	HISM_Point_Elevator->SetUsingAbsoluteScale(true);
	HISM_Point_Elevator->SetVisibility(false);
	if (PointMeshFinder.Succeeded())
	{
		HISM_Point_Elevator->SetStaticMesh(PointMeshFinder.Object);
	}

	HISM_Point_Cargo = CreateDefaultSubobject<UHierarchicalInstancedStaticMeshComponent>(TEXT("HISM_Point_Cargo"));
	HISM_Point_Cargo->SetupAttachment(DefaultSceneRoot);
	HISM_Point_Cargo->SetMobility(EComponentMobility::Movable);
	HISM_Point_Cargo->SetUsingAbsoluteScale(true);
	HISM_Point_Cargo->SetVisibility(false);
	if (PointMeshFinder.Succeeded())
	{
		HISM_Point_Cargo->SetStaticMesh(PointMeshFinder.Object);
	}

	HISM_Point_Cache = CreateDefaultSubobject<UHierarchicalInstancedStaticMeshComponent>(TEXT("HISM_Point_Cache"));
	HISM_Point_Cache->SetupAttachment(DefaultSceneRoot);
	HISM_Point_Cache->SetMobility(EComponentMobility::Movable);
	HISM_Point_Cache->SetUsingAbsoluteScale(true);
	HISM_Point_Cache->SetVisibility(false);
	if (PointMeshFinder.Succeeded())
	{
		HISM_Point_Cache->SetStaticMesh(PointMeshFinder.Object);
	}

	HISM_Point_Charger = CreateDefaultSubobject<UHierarchicalInstancedStaticMeshComponent>(TEXT("HISM_Point_Charger"));
	HISM_Point_Charger->SetupAttachment(DefaultSceneRoot);
	HISM_Point_Charger->SetMobility(EComponentMobility::Movable);
	HISM_Point_Charger->SetUsingAbsoluteScale(true);
	HISM_Point_Charger->SetVisibility(false);
	if (PointMeshFinder.Succeeded())
	{
		HISM_Point_Charger->SetStaticMesh(PointMeshFinder.Object);
	}

	Arrow = CreateDefaultSubobject<UArrowComponent>(TEXT("Arrow"));
	Arrow->SetupAttachment(DefaultSceneRoot);

	Arrow1 = CreateDefaultSubobject<UArrowComponent>(TEXT("Arrow1"));
	Arrow1->SetupAttachment(DefaultSceneRoot);
}

void AGVMapActorBase::BeginPlay()
{
	Super::BeginPlay();
}

void AGVMapActorBase::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (bIncrementalInstanceBuildActive)
	{
		TickIncrementalInstanceBuild();
	}

	if (bPointCodeLabelBuildActive)
	{
		TickPointCodeLabelBuild();
	}

	TickRouteUpdates();

	if (!GenerateConfig.bShowPointCode || GeneratedNodeWorldLocationByCode.IsEmpty())
	{
		RefreshTickEnabled();
		return;
	}

	PointCodeVisibilityUpdateAccumulator += DeltaSeconds;
	if (PointCodeVisibilityUpdateAccumulator < PointCodeVisibilityUpdateInterval)
	{
		return;
	}

	PointCodeVisibilityUpdateAccumulator = 0.0f;
	CreateVisiblePointCodeLabelsForCurrentView(CurrentPointCodeLabelBatchSize);
	UpdatePointCodeLabelVisibility();
	RefreshTickEnabled();
}

bool AGVMapActorBase::GetGeneratedNodeWorldLocationByCode(int64 NodeCode, FVector& OutWorldLocation, FAGVMapInfo& OutMapInfo, FText& OutError) const
{
	OutMapInfo = FAGVMapInfo();

	if (GeneratedNodeWorldLocationByCode.IsEmpty())
	{
		OutWorldLocation = FVector::ZeroVector;
		OutError = FText::FromString(TEXT("Map has not been generated."));
		return false;
	}

	if (GeneratedNodeWorldLocationByCode.Contains(NodeCode))
	{
		return GetCurrentNodeWorldLocationByCode(NodeCode, OutWorldLocation, &OutMapInfo, OutError);
	}

	OutWorldLocation = FVector::ZeroVector;
	OutError = FText::FromString(TEXT("Node code was not found."));
	return false;
}

bool AGVMapActorBase::GetGeneratedMapData(FMapData& OutMapData, FText& OutError) const
{
	if (GeneratedMapData.code == 0)
	{
		OutMapData = FMapData();
		OutError = FText::FromString(TEXT("Generated map data is not available."));
		return false;
	}

	OutMapData = GeneratedMapData;
	OutError = FText::GetEmpty();
	return true;
}

bool AGVMapActorBase::ConvertMapCoordinateToWorldLocation(int32 MapX, int32 MapY, FVector& OutWorldLocation, FText& OutError) const
{
	if (GeneratedMapData.code == 0)
	{
		OutWorldLocation = FVector::ZeroVector;
		OutError = FText::FromString(TEXT("Map has not been generated."));
		return false;
	}

	OutWorldLocation = BuildGeneratedMapLocation(
		static_cast<float>(MapX),
		static_cast<float>(MapY),
		GenerateConfig.ScaleX,
		GenerateConfig.ScaleY,
		BuildCurrentCoordinateSystem());
	OutWorldLocation.Z = GetActorLocation().Z;
	OutError = FText::GetEmpty();
	return true;
}

bool AGVMapActorBase::ConvertMapPoseToWorldTransform(int32 MapX, int32 MapY, int32 MapYawDegrees, FVector& OutWorldLocation, FRotator& OutWorldRotation, FText& OutError) const
{
	if (GeneratedMapData.code == 0)
	{
		OutWorldLocation = FVector::ZeroVector;
		OutWorldRotation = FRotator::ZeroRotator;
		OutError = FText::FromString(TEXT("Map has not been generated."));
		return false;
	}

	// 使用当前 Actor/Arrow 的实时坐标系，保证动态移动或旋转地图后 AGV 位姿同步变化。
	const FAGVMapCoordinateSystem CurrentCoordinateSystem = BuildCurrentCoordinateSystem();
	OutWorldLocation = BuildGeneratedMapLocation(
		static_cast<float>(MapX),
		static_cast<float>(MapY),
		GenerateConfig.ScaleX,
		GenerateConfig.ScaleY,
		CurrentCoordinateSystem);
	OutWorldLocation.Z = GetActorLocation().Z;
	OutWorldRotation = BuildGeneratedMapRotation(static_cast<float>(MapYawDegrees), CurrentCoordinateSystem);
	OutError = FText::GetEmpty();
	return true;
}

bool AGVMapActorBase::GetGeneratedPointCodeByHitItem(UPrimitiveComponent* HitComponent, int32 HitItem, int64& OutNodeCode, FText& OutError) const
{
	OutNodeCode = 0;

	const UHierarchicalInstancedStaticMeshComponent* HitHISM = Cast<UHierarchicalInstancedStaticMeshComponent>(HitComponent);
	if (!HitHISM)
	{
		OutError = FText::FromString(TEXT("Hit component is not a HISM component."));
		return false;
	}

	const TArray<int64>* CodeArray = PointCodeIndexByHISM.Find(HitHISM);
	if (!CodeArray)
	{
		OutError = FText::FromString(TEXT("Hit HISM component does not have a point code index."));
		return false;
	}

	if (!CodeArray->IsValidIndex(HitItem))
	{
		OutError = FText::FromString(FString::Printf(TEXT("HitItem %d is out of range for this HISM component."), HitItem));
		return false;
	}

	OutNodeCode = (*CodeArray)[HitItem];
	OutError = FText::GetEmpty();
	return true;
}

bool AGVMapActorBase::DrawRouteByNodeCodesArr(int32 AGVId, const TArray<int32>& NodeCodes, TArray<FMapRoad>& OutRoads, FText& OutError)
{
	OutRoads.Reset();

	if (NodeCodes.IsEmpty())
	{
		DestroyRouteComponent(AGVId);
		OutError = FText::GetEmpty();
		RefreshTickEnabled();
		return true;
	}

	if (NodeCodes.Num() < 2)
	{
		OutError = FText::FromString(TEXT("Route node code array must contain at least two nodes."));
		return false;
	}

	const FTransform* LastRouteActorTransform = LastRouteActorTransformByAGVId.Find(AGVId);
	const bool bActorTransformUnchanged = LastRouteActorTransform && HasSameMapPose(*LastRouteActorTransform, GetActorTransform());
	if (bActorTransformUnchanged)
	{
		if (const TArray<int32>* LastNodeCodes = LastRouteNodeCodesByAGVId.Find(AGVId))
		{
			if (AreNodeCodeArraysEqual(*LastNodeCodes, NodeCodes))
			{
				if (const TArray<FMapRoad>* LastRoads = LastRouteRoadsByAGVId.Find(AGVId))
				{
					OutRoads = *LastRoads;
				}
				OutError = FText::GetEmpty();
				return true;
			}
		}
	}

	if (LoadedMapData.maps.IsEmpty())
	{
		OutError = FText::FromString(TEXT("Map data has not been loaded."));
		return false;
	}

	if (GeneratedNodeWorldLocationByCode.IsEmpty())
	{
		OutError = FText::FromString(TEXT("Map has not been generated."));
		return false;
	}

	TArray<FTransform> RouteTransforms;
	RouteTransforms.Reserve(NodeCodes.Num() - 1);
	const FAGVMapCoordinateSystem CurrentCoordinateSystem = BuildCurrentCoordinateSystem();

	for (int32 NodeIndex = 0; NodeIndex < NodeCodes.Num() - 1; ++NodeIndex)
	{
		const int64 SegmentStartNodeCode = NodeCodes[NodeIndex];
		const int64 SegmentEndNodeCode = NodeCodes[NodeIndex + 1];
		const FRouteRoadPairKey RoadPairKey(SegmentStartNodeCode, SegmentEndNodeCode);

		const FMapRoad* const* FoundRoadPtr = RouteRoadByNodePair.Find(RoadPairKey);
		if (!FoundRoadPtr || !*FoundRoadPtr)
		{
			continue;
		}

		const FMapRoad* FoundRoad = *FoundRoadPtr;
		FText BuildError;
		if (FoundRoad->type == 1)
		{
			const FRouteNodeLookupEntry* StartNodeEntry = RouteNodeByCode.Find(FoundRoad->startnode);
			const FRouteNodeLookupEntry* EndNodeEntry = RouteNodeByCode.Find(FoundRoad->endnode);
			if (!StartNodeEntry || !StartNodeEntry->Node || !EndNodeEntry || !EndNodeEntry->Node)
			{
				OutError = FText::FromString(TEXT("Matching road is missing generated node positions."));
				return false;
			}

			const FVector CurrentStartLocation = BuildGeneratedMapLocation(
				StartNodeEntry->Node->x,
				StartNodeEntry->Node->y,
				GenerateConfig.ScaleX,
				GenerateConfig.ScaleY,
				CurrentCoordinateSystem);
			const FVector CurrentEndLocation = BuildGeneratedMapLocation(
				EndNodeEntry->Node->x,
				EndNodeEntry->Node->y,
				GenerateConfig.ScaleX,
				GenerateConfig.ScaleY,
				CurrentCoordinateSystem);
			if (!AddRouteSegmentTransform(CurrentStartLocation, CurrentEndLocation, GenerateConfig.RoadScale * GenerateConfig.RouteHighlightScale, RouteTransforms, BuildError, FoundRoad->code))
			{
				OutError = BuildError;
				return false;
			}
		}
		else if (FoundRoad->type == 3)
		{
			const TArray<FVector2D>* SampledLocalLocations = RouteCurveSamplePointsByRoadPair.Find(RoadPairKey);
			if (!SampledLocalLocations || SampledLocalLocations->Num() < 2)
			{
				OutError = FText::FromString(TEXT("Matching curve road did not generate enough cached sampled points."));
				return false;
			}

			for (int32 Index = 0; Index < SampledLocalLocations->Num() - 1; ++Index)
			{
				const FVector StartLocation = BuildRouteWorldLocationFromLocal((*SampledLocalLocations)[Index], CurrentCoordinateSystem);
				const FVector EndLocation = BuildRouteWorldLocationFromLocal((*SampledLocalLocations)[Index + 1], CurrentCoordinateSystem);
				if (!AddRouteSegmentTransform(StartLocation, EndLocation, GenerateConfig.RoadScale * GenerateConfig.RouteHighlightScale, RouteTransforms, BuildError, FoundRoad->code))
				{
					OutError = BuildError;
					return false;
				}
			}
		}
		else
		{
			OutError = FText::FromString(FString::Printf(TEXT("Matching road type %d is not supported."), FoundRoad->type));
			return false;
		}

		OutRoads.Add(*FoundRoad);
	}

	if (OutRoads.IsEmpty())
	{
		DestroyRouteComponent(AGVId);
		OutError = FText::FromString(TEXT("No matching route segment belongs to this generated map actor."));
		RefreshTickEnabled();
		return false;
	}

	PendingRouteTransformsByAGVId.Add(AGVId, MoveTemp(RouteTransforms));
	LastRouteNodeCodesByAGVId.Add(AGVId, NodeCodes);
	LastRouteRoadsByAGVId.Add(AGVId, OutRoads);
	LastRouteActorTransformByAGVId.Add(AGVId, GetActorTransform());
	OutError = FText::GetEmpty();
	RefreshTickEnabled();

	UE_LOG(LogTemp, Log, TEXT("DrawRouteByNodeCodesArr queued: AGVId=%d Nodes=%d Roads=%d Segments=%d"),
		AGVId,
		NodeCodes.Num(),
		OutRoads.Num(),
		PendingRouteTransformsByAGVId.FindChecked(AGVId).Num());

	return true;
}

void AGVMapActorBase::ApplyLoadedMapData(const FString& InLoadedMapPath, const FCompleteMapData& InLoadedMapData)
{
	LoadedMapPath = InLoadedMapPath;
	LoadedMapData = InLoadedMapData;
}

bool AGVMapActorBase::BuildGeneratedMapFromLoadedData(
	const FString& InLoadedMapPath,
	const FCompleteMapData& InLoadedMapData,
	int32 MapCode,
	int32& OutSpawnedCount,
	FBox& OutBounds,
	FText& OutError,
	int32 HISMInstanceBatchSize,
	int32 PointCodeLabelBatchSize)
{
	OutSpawnedCount = 0;
	OutBounds = FBox(ForceInit);
	bIncrementalInstanceBuildActive = false;
	bPointCodeLabelBuildActive = false;
	PendingPointTransformsByCategory.Reset();
	PendingRoadInstanceTransforms.Reset();
	PendingPointCodeLabelNodeCodes.Reset();
	NextPointInstanceIndexByCategory.Reset();
	NextRoadInstanceIndex = 0;
	NextPointCodeLabelIndex = 0;
	TotalPendingInstanceCount = 0;
	SpawnedPendingInstanceCount = 0;

	ApplyLoadedMapData(InLoadedMapPath, InLoadedMapData);
	CapturePersistentRenderConfig();
	GeneratedMapCodes.Reset();
	GeneratedMapCodes.Add(MapCode);
	GeneratedMapData = FMapData();

	for (const FMapData& Map : LoadedMapData.maps)
	{
		if (Map.code == MapCode)
		{
			GeneratedMapData = Map;
			break;
		}
	}

	if (GeneratedMapData.code != MapCode)
	{
		OutError = FText::FromString(FString::Printf(TEXT("Map code %d was not found in loaded map data."), MapCode));
		return false;
	}

	FAGVMapCoordinateSystem CoordinateSystem;
	CoordinateSystem.Origin = GetActorLocation();
	CoordinateSystem.XAxis = Arrow ? Arrow->GetForwardVector() : GetActorForwardVector();
	CoordinateSystem.YAxis = (Arrow1 ? Arrow1->GetForwardVector() : GetActorRightVector()) * -1.0f;
	CoordinateSystem.ZAxis = FVector::UpVector;

	TSharedPtr<FAGVMapBuiltMapTransforms> BuiltTransforms;
	bool bTransformCacheHit = false;
	FString BuildError;
	if (!FAGVMapTransformCacheService::GetOrBuildTransforms(
			LoadedMapPath,
			LoadedMapData,
			GenerateConfig,
			GeneratedMapCodes,
			CoordinateSystem,
			BuiltTransforms,
			bTransformCacheHit,
			BuildError))
	{
		OutError = FText::FromString(BuildError);
		return false;
	}

	if (!BuiltTransforms.IsValid())
	{
		OutError = FText::FromString(TEXT("Built map transforms are invalid."));
		return false;
	}

	ApplyGeneratedMapState(
		BuiltTransforms->NodeWorldLocationByCode,
		BuiltTransforms->PointCodesByCategory,
		BuiltTransforms->CoordinateSystem,
		BuiltTransforms->MapCodes);

	UMaterialInterface* RoadMaterial = ResolveRoadMaterial(
		PersistentRenderConfig.Road,
		GenerateConfig.Mat_Road.Get(),
		HISM_Road,
		false);
	// The constructor material can be a placeholder. Persist the material selected
	// for this initial build so later rebuilds do not restore that placeholder.
	PersistentRenderConfig.Road.Material = RoadMaterial;
	if (!FAGVMapRenderer::PrepareRoadInstances(this, RoadMaterial, BuildError))
	{
		OutError = FText::FromString(BuildError);
		return false;
	}

	CurrentHISMInstanceBatchSize = FMath::Max(HISMInstanceBatchSize, 1);
	CurrentPointCodeLabelBatchSize = FMath::Max(PointCodeLabelBatchSize, 1);

	// 按 category 准备各 HISM 并填充待分帧写入队列
	PendingPointTransformsByCategory.Reset();
	NextPointInstanceIndexByCategory.Reset();
	TotalPendingInstanceCount = 0;
	SpawnedPendingInstanceCount = 0;

	const int32 AllCategories[] = {1, 4, 5, 6, 7};
	for (int32 Cat : AllCategories)
	{
		UHierarchicalInstancedStaticMeshComponent* TargetHISM = GetPointHISMByCategory(this, Cat);
		if (!TargetHISM) continue;

		const TArray<FTransform>* CatTransforms = BuiltTransforms->PointTransformsByCategory.Find(Cat);
		if (!CatTransforms || CatTransforms->IsEmpty())
		{
			TargetHISM->ClearInstances();
			TargetHISM->SetVisibility(false);
			continue;
		}

		const FAGVMapCategoryPointConfig& CatConfig = GetCategoryPointConfig(Cat);
		const FAGVMapPersistentHISMVisualConfig& PersistentVisual = GetPersistentVisualConfig(Cat);
		UMaterialInterface* Mat = CatConfig.Material
			? CatConfig.Material.Get()
			: (PersistentVisual.Material ? PersistentVisual.Material.Get() : GenerateConfig.Mat_Point.Get());
		bool bCollision = CatConfig.Scale > 0.0f ? CatConfig.bEnableCollision : GenerateConfig.bEnablePointCollision;

		if (CatConfig.Mesh)
		{
			TargetHISM->SetStaticMesh(CatConfig.Mesh.Get());
		}

		TargetHISM->SetCollisionObjectType(CatConfig.CollisionObjectType);

		if (!FAGVMapRenderer::PreparePointInstances(TargetHISM, Mat, bCollision, BuildError))
		{
			OutError = FText::FromString(BuildError);
			return false;
		}

		TargetHISM->SetVisibility(true);
		PendingPointTransformsByCategory.Add(Cat, *CatTransforms);
		NextPointInstanceIndexByCategory.Add(Cat, 0);
		TotalPendingInstanceCount += CatTransforms->Num();
	}

	PendingRoadInstanceTransforms = BuiltTransforms->RoadTransforms;
	TotalPendingInstanceCount += PendingRoadInstanceTransforms.Num();
	bIncrementalInstanceBuildActive = TotalPendingInstanceCount > 0;

	if (!bIncrementalInstanceBuildActive)
	{
		StartPointCodeLabelBuild();
	}

	OutSpawnedCount = TotalPendingInstanceCount;
	OutBounds = BuiltTransforms->Bounds;
	OutError = FText::GetEmpty();
	RefreshTickEnabled();
	UE_LOG(LogTemp, Log, TEXT("AGVMap actor started incremental map %d: TransformCache=%s, categories %d, roads %d, HISM batch %d, label batch %d."),
		MapCode,
		bTransformCacheHit ? TEXT("Hit") : TEXT("Miss"),
		PendingPointTransformsByCategory.Num(),
		PendingRoadInstanceTransforms.Num(),
		CurrentHISMInstanceBatchSize,
		CurrentPointCodeLabelBatchSize);
	return true;
}

bool AGVMapActorBase::IsGeneratedMapBuildComplete() const
{
	return !bIncrementalInstanceBuildActive && !bPointCodeLabelBuildActive;
}

bool AGVMapActorBase::IsGeneratedMapRuntimeStateReady() const
{
	return !GeneratedMapData.nodes.IsEmpty()
		&& !GeneratedNodeWorldLocationByCode.IsEmpty()
		&& !RouteNodeByCode.IsEmpty();
}

bool AGVMapActorBase::RestoreGeneratedMapRuntimeState(FText& OutError)
{
	if (GeneratedMapData.code == 0)
	{
		OutError = FText::FromString(TEXT("地图原始数据未保存，无法恢复运行时查询缓存。"));
		return false;
	}
	if (GeneratedMapCodes.IsEmpty())
	{
		GeneratedMapCodes.Add(GeneratedMapData.code);
	}

	FCompleteMapData MapDataForRuntime;
	MapDataForRuntime.maps.Add(GeneratedMapData);
	FAGVMapCoordinateSystem CoordinateSystem;
	CoordinateSystem.Origin = GetActorLocation();
	CoordinateSystem.XAxis = Arrow ? Arrow->GetForwardVector() : GetActorForwardVector();
	CoordinateSystem.YAxis = (Arrow1 ? Arrow1->GetForwardVector() : GetActorRightVector()) * -1.0f;
	CoordinateSystem.ZAxis = FVector::UpVector;
	// GeneratedCoordinateSystem 仅在当前会话有效。关卡重开后必须用本地图的数据重建中心基准，
	// 否则节点查询会回到 JSON 原始坐标，和已保存的地图视觉位置不一致。
	if (!ResolveSelectedMapCenterOrigin(MapDataForRuntime, GeneratedMapCodes, CoordinateSystem))
	{
		OutError = FText::FromString(TEXT("持久化 AGV 地图缺少可用于恢复坐标基准的点位或路线数据。"));
		return false;
	}

	FString RestoreError;
	TMap<int32, TArray<FTransform>> IgnoredPointTransforms;
	TMap<int32, TArray<int64>> PointCodesByCategory;
	if (!FAGVMapRebuilder::BuildPointTransforms(
			MapDataForRuntime, GeneratedMapCodes, GenerateConfig.ScaleX, GenerateConfig.ScaleY,
			GenerateConfig, CoordinateSystem, IgnoredPointTransforms, PointCodesByCategory, RestoreError))
	{
		OutError = FText::FromString(RestoreError);
		return false;
	}

	TMap<int64, FVector> NodeWorldLocations;
	if (!FAGVMapRebuilder::BuildNodeLocationMap(
			MapDataForRuntime, GeneratedMapCodes, GenerateConfig.ScaleX, GenerateConfig.ScaleY,
			CoordinateSystem, NodeWorldLocations, RestoreError))
	{
		OutError = FText::FromString(RestoreError);
		return false;
	}

	ApplyGeneratedMapState(NodeWorldLocations, PointCodesByCategory, CoordinateSystem, GeneratedMapCodes);
	// 点码标签本身是临时组件，按保存的 GenerateConfig 重新创建，不触碰地图 HISM 视觉。
	BuildPointCodeLabels();
	OutError = FText::GetEmpty();
	return true;
}

float AGVMapActorBase::GetGeneratedMapBuildProgressPercent() const
{
	const float InstanceProgress = TotalPendingInstanceCount > 0
		? static_cast<float>(SpawnedPendingInstanceCount) / static_cast<float>(TotalPendingInstanceCount)
		: 1.0f;
	const float LabelProgress = PendingPointCodeLabelNodeCodes.Num() > 0
		? static_cast<float>(NextPointCodeLabelIndex) / static_cast<float>(PendingPointCodeLabelNodeCodes.Num())
		: 1.0f;

	return FMath::Clamp((InstanceProgress * 85.0f) + (LabelProgress * 15.0f), 0.0f, 100.0f);
}

void AGVMapActorBase::ApplyGeneratedMapState(
	const TMap<int64, FVector>& InNodeWorldLocationByCode,
	const TMap<int32, TArray<int64>>& InPointCodesByCategory,
	const FAGVMapCoordinateSystem& InCoordinateSystem,
	const TArray<int32>& InGeneratedMapCodes)
{
	GeneratedNodeWorldLocationByCode = InNodeWorldLocationByCode;
	GeneratedCoordinateSystem = InCoordinateSystem;
	GeneratedMapCodes = InGeneratedMapCodes;

	// 按 category → HISM 写入 PointCodeIndexByHISM
	PointCodeIndexByHISM.Reset();
	for (const auto& Pair : InPointCodesByCategory)
	{
		if (UHierarchicalInstancedStaticMeshComponent* HISM = GetPointHISMByCategory(this, Pair.Key))
		{
			PointCodeIndexByHISM.Add(HISM, Pair.Value);
		}
	}

	RebuildRouteLookupCaches();
	DestroyAllRouteComponents();
	ClearPointCodeLabels();
}

void AGVMapActorBase::RebuildPointCodeLabels()
{
	BuildPointCodeLabels();
}

void AGVMapActorBase::RefreshRouteHighlightMaterial()
{
	for (TPair<int32, TObjectPtr<UHierarchicalInstancedStaticMeshComponent>>& RoutePair : RouteComponentByAGVId)
	{
		if (UHierarchicalInstancedStaticMeshComponent* RouteComponent = RoutePair.Value.Get())
		{
			RouteComponent->SetMaterial(0, GenerateConfig.Mat_RouteHighlight);
		}
	}
}

bool AGVMapActorBase::RebuildActiveRoutes(FText& OutError)
{
	TArray<TPair<int32, TArray<int32>>> RoutesToRebuild;
	RoutesToRebuild.Reserve(LastRouteNodeCodesByAGVId.Num());
	for (const TPair<int32, TArray<int32>>& RoutePair : LastRouteNodeCodesByAGVId)
	{
		RoutesToRebuild.Add(TPair<int32, TArray<int32>>(RoutePair.Key, RoutePair.Value));
	}

	for (const TPair<int32, TArray<int32>>& RoutePair : RoutesToRebuild)
	{
		TArray<FMapRoad> IgnoredRoads;
		LastRouteActorTransformByAGVId.Remove(RoutePair.Key);
		if (!DrawRouteByNodeCodesArr(RoutePair.Key, RoutePair.Value, IgnoredRoads, OutError))
		{
			return false;
		}
	}

	OutError = FText::GetEmpty();
	return true;
}

UHierarchicalInstancedStaticMeshComponent* AGVMapActorBase::GetOrCreateRouteComponent(int32 AGVId, FText& OutError)
{
	if (TObjectPtr<UHierarchicalInstancedStaticMeshComponent>* ExistingComponent = RouteComponentByAGVId.Find(AGVId))
	{
		if (ExistingComponent->Get())
		{
			OutError = FText::GetEmpty();
			return ExistingComponent->Get();
		}
	}

	if (!DefaultSceneRoot)
	{
		OutError = FText::FromString(TEXT("DefaultSceneRoot is not available."));
		return nullptr;
	}

	UStaticMesh* RouteMesh = HISM_Road ? HISM_Road->GetStaticMesh() : nullptr;
	if (!RouteMesh)
	{
		OutError = FText::FromString(TEXT("Route static mesh is not available."));
		return nullptr;
	}

	const FName RouteComponentName(*FString::Printf(TEXT("HISM_Route_%d"), AGVId));
	UHierarchicalInstancedStaticMeshComponent* RouteComponent = NewObject<UHierarchicalInstancedStaticMeshComponent>(this, RouteComponentName);
	if (!RouteComponent)
	{
		OutError = FText::FromString(TEXT("Failed to create route HISM component."));
		return nullptr;
	}

	RouteComponent->SetMobility(EComponentMobility::Movable);
	RouteComponent->SetUsingAbsoluteScale(true);
	RouteComponent->SetStaticMesh(RouteMesh);
	RouteComponent->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	RouteComponent->SetCanEverAffectNavigation(false);
	RouteComponent->SetCastShadow(false);

	if (!GenerateConfig.Mat_RouteHighlight)
	{
		GenerateConfig.Mat_RouteHighlight = LoadObject<UMaterialInterface>(nullptr, TEXT("/GSDTToolsPlgin/Material/Mat_RoutRoad.Mat_RoutRoad"));
	}
	RouteComponent->SetMaterial(0, GenerateConfig.Mat_RouteHighlight);

	RouteComponent->SetupAttachment(DefaultSceneRoot);
	RouteComponent->RegisterComponent();

	RouteComponentByAGVId.Add(AGVId, RouteComponent);
	OutError = FText::GetEmpty();
	return RouteComponent;
}

void AGVMapActorBase::DestroyRouteComponent(int32 AGVId)
{
	if (TObjectPtr<UHierarchicalInstancedStaticMeshComponent>* ExistingComponent = RouteComponentByAGVId.Find(AGVId))
	{
		if (UHierarchicalInstancedStaticMeshComponent* RouteComponent = ExistingComponent->Get())
		{
			RouteComponent->ClearInstances();
			RouteComponent->DestroyComponent();
		}
	}

	RouteComponentByAGVId.Remove(AGVId);
	PendingRouteTransformsByAGVId.Remove(AGVId);
	LastRouteNodeCodesByAGVId.Remove(AGVId);
	LastRouteRoadsByAGVId.Remove(AGVId);
	LastRouteActorTransformByAGVId.Remove(AGVId);
}

void AGVMapActorBase::DestroyAllRouteComponents()
{
	for (TPair<int32, TObjectPtr<UHierarchicalInstancedStaticMeshComponent>>& RoutePair : RouteComponentByAGVId)
	{
		if (UHierarchicalInstancedStaticMeshComponent* RouteComponent = RoutePair.Value.Get())
		{
			RouteComponent->ClearInstances();
			RouteComponent->DestroyComponent();
		}
	}

	RouteComponentByAGVId.Reset();
	PendingRouteTransformsByAGVId.Reset();
	LastRouteNodeCodesByAGVId.Reset();
	LastRouteRoadsByAGVId.Reset();
	LastRouteActorTransformByAGVId.Reset();
}

void AGVMapActorBase::BuildPointCodeLabels()
{
	ClearPointCodeLabels();
	StartPointCodeLabelBuild();
}

void AGVMapActorBase::StartPointCodeLabelBuild()
{
	ClearPointCodeLabels();

	if (!GenerateConfig.bShowPointCode || !DefaultSceneRoot)
	{
		bPointCodeLabelBuildActive = false;
		RefreshTickEnabled();
		return;
	}

	if (GeneratedNodeWorldLocationByCode.IsEmpty())
	{
		bPointCodeLabelBuildActive = false;
		RefreshTickEnabled();
		return;
	}

	PendingPointCodeLabelNodeCodes.Reset();
	PendingPointCodeLabelNodeCodes.Reserve(GeneratedNodeWorldLocationByCode.Num());
	for (const TPair<int64, FVector>& NodePair : GeneratedNodeWorldLocationByCode)
	{
		PendingPointCodeLabelNodeCodes.Add(NodePair.Key);
	}

	NextPointCodeLabelIndex = 0;
	bPointCodeLabelBuildActive = !PendingPointCodeLabelNodeCodes.IsEmpty();
	LastPointCodeActorTransform = GetActorTransform();
	RefreshTickEnabled();
}

void AGVMapActorBase::TickPointCodeLabelBuild()
{
	if (!bPointCodeLabelBuildActive)
	{
		return;
	}

	const int32 EndIndex = FMath::Min(NextPointCodeLabelIndex + CurrentPointCodeLabelBatchSize, PendingPointCodeLabelNodeCodes.Num());
	for (; NextPointCodeLabelIndex < EndIndex; ++NextPointCodeLabelIndex)
	{
		FVector CurrentNodeLocation = FVector::ZeroVector;
		FText LocationError;
		const int64 NodeCode = PendingPointCodeLabelNodeCodes[NextPointCodeLabelIndex];
		if (!GetCurrentNodeWorldLocationByCode(NodeCode, CurrentNodeLocation, nullptr, LocationError))
		{
			continue;
		}

		if (!IsNodeLocationInViewport(CurrentNodeLocation))
		{
			continue;
		}

		if (CreatePointCodeLabelComponent(NodeCode, CurrentNodeLocation))
		{
			CreatedPointCodeLabelNodeCodes.Add(NodeCode);
		}
	}

	if (NextPointCodeLabelIndex >= PendingPointCodeLabelNodeCodes.Num())
	{
		bPointCodeLabelBuildActive = false;
		UE_LOG(LogTemp, Log, TEXT("AGVMap visible point code labels built: %d / %d."),
			PointCodeTextComponents.Num(),
			PendingPointCodeLabelNodeCodes.Num());
		UpdatePointCodeLabelVisibility();
	}
}

void AGVMapActorBase::ClearPointCodeLabels()
{
	for (TObjectPtr<UTextRenderComponent>& TextComponent : PointCodeTextComponents)
	{
		if (TextComponent)
		{
			TextComponent->DestroyComponent();
		}
	}

	PointCodeTextComponents.Reset();
	CreatedPointCodeLabelNodeCodes.Reset();
	PointCodeVisibilityUpdateAccumulator = 0.0f;
	LastPointCodeActorTransform = FTransform::Identity;
	PendingPointCodeLabelNodeCodes.Reset();
	NextPointCodeLabelIndex = 0;
	NextVisiblePointCodeRefreshIndex = 0;
	bPointCodeLabelBuildActive = false;
	RefreshTickEnabled();
}

void AGVMapActorBase::UpdatePointCodeLabelVisibility()
{
	if (!HasSameMapPose(LastPointCodeActorTransform, GetActorTransform()))
	{
		BuildPointCodeLabels();
		return;
	}

	APlayerController* PlayerController = UGameplayStatics::GetPlayerController(this, 0);
	if (!PlayerController)
	{
		return;
	}

	int32 ViewportSizeX = 0;
	int32 ViewportSizeY = 0;
	PlayerController->GetViewportSize(ViewportSizeX, ViewportSizeY);
	if (ViewportSizeX <= 0 || ViewportSizeY <= 0)
	{
		return;
	}

	constexpr float ScreenPadding = 32.0f;
	for (TObjectPtr<UTextRenderComponent>& TextComponent : PointCodeTextComponents)
	{
		if (!TextComponent)
		{
			continue;
		}

		FVector2D ScreenPosition = FVector2D::ZeroVector;
		const bool bProjected = UGameplayStatics::ProjectWorldToScreen(
			PlayerController,
			TextComponent->GetComponentLocation(),
			ScreenPosition,
			true);

		const bool bInScreen =
			bProjected
			&& ScreenPosition.X >= -ScreenPadding
			&& ScreenPosition.Y >= -ScreenPadding
			&& ScreenPosition.X <= static_cast<float>(ViewportSizeX) + ScreenPadding
			&& ScreenPosition.Y <= static_cast<float>(ViewportSizeY) + ScreenPadding;

		TextComponent->SetVisibility(bInScreen, true);
	}
}

void AGVMapActorBase::TickIncrementalInstanceBuild()
{
	if (!bIncrementalInstanceBuildActive)
	{
		return;
	}

	int32 RemainingBatchCount = CurrentHISMInstanceBatchSize;

	// 遍历所有 category 的分帧写入队列
	const int32 AllCategories[] = {1, 4, 5, 6, 7};
	for (int32 Cat : AllCategories)
	{
		if (RemainingBatchCount <= 0) break;

		UHierarchicalInstancedStaticMeshComponent* TargetHISM = GetPointHISMByCategory(this, Cat);
		TArray<FTransform>* Pending = PendingPointTransformsByCategory.Find(Cat);
		int32* NextIdx = NextPointInstanceIndexByCategory.Find(Cat);
		if (!TargetHISM || !Pending || !NextIdx) continue;
		if (*NextIdx >= Pending->Num()) continue;

		const int32 AddCount = FMath::Min(RemainingBatchCount, Pending->Num() - *NextIdx);
		TArray<FTransform> BatchTransforms;
		BatchTransforms.Reserve(AddCount);
		for (int32 Index = 0; Index < AddCount; ++Index)
		{
			BatchTransforms.Add((*Pending)[*NextIdx + Index]);
		}

		TargetHISM->AddInstances(BatchTransforms, false, true, false);
		*NextIdx += AddCount;
		SpawnedPendingInstanceCount += AddCount;
		RemainingBatchCount -= AddCount;
	}

	if (HISM_Road && NextRoadInstanceIndex < PendingRoadInstanceTransforms.Num() && RemainingBatchCount > 0)
	{
		const int32 AddCount = FMath::Min(RemainingBatchCount, PendingRoadInstanceTransforms.Num() - NextRoadInstanceIndex);
		TArray<FTransform> BatchTransforms;
		BatchTransforms.Reserve(AddCount);
		for (int32 Index = 0; Index < AddCount; ++Index)
		{
			BatchTransforms.Add(PendingRoadInstanceTransforms[NextRoadInstanceIndex + Index]);
		}

		HISM_Road->AddInstances(BatchTransforms, false, true, false);
		NextRoadInstanceIndex += AddCount;
		SpawnedPendingInstanceCount += AddCount;
	}

	// 检查所有 category 和道路是否都写入完成
	bool bAllPointsDone = true;
	for (int32 Cat : AllCategories)
	{
		const TArray<FTransform>* Pending = PendingPointTransformsByCategory.Find(Cat);
		const int32* NextIdx = NextPointInstanceIndexByCategory.Find(Cat);
		if (Pending && NextIdx && *NextIdx < Pending->Num())
		{
			bAllPointsDone = false;
			break;
		}
	}

	if (bAllPointsDone
		&& NextRoadInstanceIndex >= PendingRoadInstanceTransforms.Num())
	{
		bIncrementalInstanceBuildActive = false;
		PendingPointTransformsByCategory.Reset();
		NextPointInstanceIndexByCategory.Reset();
		PendingRoadInstanceTransforms.Reset();
		StartPointCodeLabelBuild();
	}
}

void AGVMapActorBase::TickRouteUpdates()
{
	if (PendingRouteTransformsByAGVId.IsEmpty())
	{
		return;
	}

	TMap<int32, TArray<FTransform>> RouteUpdates;
	RouteUpdates = MoveTemp(PendingRouteTransformsByAGVId);
	PendingRouteTransformsByAGVId.Reset();

	for (TPair<int32, TArray<FTransform>>& RouteUpdate : RouteUpdates)
	{
		const int32 AGVId = RouteUpdate.Key;
		TArray<FTransform>& RouteTransforms = RouteUpdate.Value;

		FText ComponentError;
		UHierarchicalInstancedStaticMeshComponent* RouteComponent = GetOrCreateRouteComponent(AGVId, ComponentError);
		if (!RouteComponent)
		{
			UE_LOG(LogTemp, Warning, TEXT("AGVMap failed to update queued route: AGVId=%d Error=%s"), AGVId, *ComponentError.ToString());
			continue;
		}

		// 路线刷新集中到 Tick 中执行，避免 MQTT 回调高频直接重建 HISM 实例树。
		RouteComponent->ClearInstances();
		RouteComponent->AddInstances(RouteTransforms, false, true, false);
		UE_LOG(LogTemp, Log, TEXT("DrawRouteByNodeCodesArr applied: AGVId=%d Segments=%d"), AGVId, RouteTransforms.Num());
	}
}

void AGVMapActorBase::RefreshTickEnabled()
{
	const bool bNeedsTick =
		bIncrementalInstanceBuildActive
		|| bPointCodeLabelBuildActive
		|| !PendingRouteTransformsByAGVId.IsEmpty()
		|| (GenerateConfig.bShowPointCode && !GeneratedNodeWorldLocationByCode.IsEmpty());
	SetActorTickEnabled(bNeedsTick);
}

bool AGVMapActorBase::IsNodeLocationInViewport(const FVector& WorldLocation) const
{
	APlayerController* PlayerController = UGameplayStatics::GetPlayerController(this, 0);
	if (!PlayerController)
	{
		return false;
	}

	int32 ViewportSizeX = 0;
	int32 ViewportSizeY = 0;
	PlayerController->GetViewportSize(ViewportSizeX, ViewportSizeY);
	if (ViewportSizeX <= 0 || ViewportSizeY <= 0)
	{
		return false;
	}

	FVector2D ScreenPosition = FVector2D::ZeroVector;
	const bool bProjected = UGameplayStatics::ProjectWorldToScreen(PlayerController, WorldLocation, ScreenPosition, true);
	constexpr float ScreenPadding = 32.0f;
	return bProjected
		&& ScreenPosition.X >= -ScreenPadding
		&& ScreenPosition.Y >= -ScreenPadding
		&& ScreenPosition.X <= static_cast<float>(ViewportSizeX) + ScreenPadding
		&& ScreenPosition.Y <= static_cast<float>(ViewportSizeY) + ScreenPadding;
}

UTextRenderComponent* AGVMapActorBase::CreatePointCodeLabelComponent(int64 NodeCode, const FVector& WorldLocation)
{
	if (CreatedPointCodeLabelNodeCodes.Contains(NodeCode))
	{
		return nullptr;
	}

	if (!DefaultSceneRoot)
	{
		return nullptr;
	}

	const FString CodeText = FString::Printf(TEXT("%lld"), NodeCode);
	const FName ComponentName(*FString::Printf(TEXT("PointCode_%lld"), NodeCode));
	UTextRenderComponent* TextComponent = NewObject<UTextRenderComponent>(this, ComponentName, RF_Transient);
	if (!TextComponent)
	{
		return nullptr;
	}

	TextComponent->SetMobility(EComponentMobility::Movable);
	TextComponent->SetUsingAbsoluteScale(true);
	TextComponent->SetText(FText::FromString(CodeText));
	TextComponent->SetTextRenderColor(GenerateConfig.PointCodeColor);
	TextComponent->SetHorizontalAlignment(EHTA_Center);
	TextComponent->SetVerticalAlignment(EVRTA_TextCenter);
	UStaticMesh* CodeSizeMesh = HISM_Point ? HISM_Point->GetStaticMesh() : nullptr;
	TextComponent->SetWorldSize(CalculatePointCodeWorldSize(CodeText.Len(), GenerateConfig.PointScale, GenerateConfig.PointCodeScale, CodeSizeMesh));
	TextComponent->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	TextComponent->SetCanEverAffectNavigation(false);
	TextComponent->SetCastShadow(false);
	TextComponent->SetupAttachment(DefaultSceneRoot);
	TextComponent->RegisterComponent();

	TextComponent->SetWorldLocation(WorldLocation + FVector::UpVector * GenerateConfig.PointCodeHeightOffset);
	TextComponent->SetWorldRotation(FRotator(90.0f, 0.0f, 0.0f));

	PointCodeTextComponents.Add(TextComponent);
	return TextComponent;
}

void AGVMapActorBase::CreateVisiblePointCodeLabelsForCurrentView(int32 MaxNodesToScan)
{
	if (!GenerateConfig.bShowPointCode || GeneratedNodeWorldLocationByCode.IsEmpty())
	{
		return;
	}

	if (PendingPointCodeLabelNodeCodes.IsEmpty())
	{
		PendingPointCodeLabelNodeCodes.Reserve(GeneratedNodeWorldLocationByCode.Num());
		for (const TPair<int64, FVector>& NodePair : GeneratedNodeWorldLocationByCode)
		{
			PendingPointCodeLabelNodeCodes.Add(NodePair.Key);
		}
	}

	const int32 NodeCount = PendingPointCodeLabelNodeCodes.Num();
	if (NodeCount <= 0)
	{
		return;
	}

	const int32 ScanCount = FMath::Min(FMath::Max(MaxNodesToScan, 1), NodeCount);
	for (int32 ScanIndex = 0; ScanIndex < ScanCount; ++ScanIndex)
	{
		if (NextVisiblePointCodeRefreshIndex >= NodeCount)
		{
			NextVisiblePointCodeRefreshIndex = 0;
		}

		const int64 NodeCode = PendingPointCodeLabelNodeCodes[NextVisiblePointCodeRefreshIndex++];
		if (CreatedPointCodeLabelNodeCodes.Contains(NodeCode))
		{
			continue;
		}

		FVector CurrentNodeLocation = FVector::ZeroVector;
		FText LocationError;
		if (!GetCurrentNodeWorldLocationByCode(NodeCode, CurrentNodeLocation, nullptr, LocationError))
		{
			continue;
		}

		if (IsNodeLocationInViewport(CurrentNodeLocation) && CreatePointCodeLabelComponent(NodeCode, CurrentNodeLocation))
		{
			CreatedPointCodeLabelNodeCodes.Add(NodeCode);
		}
	}
}

FAGVMapCoordinateSystem AGVMapActorBase::BuildCurrentCoordinateSystem() const
{
	FAGVMapCoordinateSystem CurrentCoordinateSystem = GeneratedCoordinateSystem;
	CurrentCoordinateSystem.Origin = GetActorLocation();
	CurrentCoordinateSystem.XAxis = Arrow ? Arrow->GetForwardVector() : GetActorForwardVector();
	CurrentCoordinateSystem.YAxis = (Arrow1 ? Arrow1->GetForwardVector() : GetActorRightVector()) * -1.0f;
	CurrentCoordinateSystem.ZAxis = FVector::UpVector;
	return CurrentCoordinateSystem;
}

void AGVMapActorBase::RebuildRouteLookupCaches()
{
	RouteRoadByNodePair.Reset();
	RouteNodeByCode.Reset();
	RouteCurveSamplePointsByRoadPair.Reset();

	int32 NodeCount = 0;
	int32 RoadCount = 0;
	for (const FMapData& Map : LoadedMapData.maps)
	{
		if (!ShouldUseMap(Map.code, GeneratedMapCodes))
		{
			continue;
		}

		NodeCount += Map.nodes.Num();
		RoadCount += Map.roads.Num();
	}

	RouteNodeByCode.Reserve(NodeCount);
	RouteRoadByNodePair.Reserve(RoadCount);

	for (const FMapData& Map : LoadedMapData.maps)
	{
		if (!ShouldUseMap(Map.code, GeneratedMapCodes))
		{
			continue;
		}

		FAGVMapInfo MapInfo;
		MapInfo.Code = Map.code;
		MapInfo.Name = Map.name;
		MapInfo.Floor = Map.floor;

		for (const FMapNode& Node : Map.nodes)
		{
			FRouteNodeLookupEntry NodeEntry;
			NodeEntry.Node = &Node;
			NodeEntry.MapInfo = MapInfo;
			RouteNodeByCode.Add(Node.code, NodeEntry);
		}

		for (const FMapRoad& Road : Map.roads)
		{
			const FRouteRoadPairKey RoadPairKey(Road.startnode, Road.endnode);
			if (RouteRoadByNodePair.Contains(RoadPairKey))
			{
				continue;
			}

			RouteRoadByNodePair.Add(RoadPairKey, &Road);

			if (Road.type != 3 || Road.controlpoints.Num() < 4)
			{
				continue;
			}

			TArray<FVector> ControlPointLocations;
			ControlPointLocations.Reserve(Road.controlpoints.Num());
			for (const FMapControlPoint& ControlPoint : Road.controlpoints)
			{
				ControlPointLocations.Add(BuildRouteLocalMapLocation(
					ControlPoint.x,
					ControlPoint.y,
					GenerateConfig.ScaleX,
					GenerateConfig.ScaleY,
					GeneratedCoordinateSystem));
			}

			const TArray<FVector> NURBSLocations = UAGVMapBlueprintLibrary::GenerateNURBSPoints(ControlPointLocations, 0.01, 1000.0);
			const TArray<FVector> SampledLocations = UAGVMapBlueprintLibrary::SampleLocationArray(NURBSLocations, 5);
			if (SampledLocations.Num() < 2)
			{
				continue;
			}

			TArray<FVector2D> SampledLocalLocations;
			SampledLocalLocations.Reserve(SampledLocations.Num());
			for (const FVector& SampledLocation : SampledLocations)
			{
				SampledLocalLocations.Add(FVector2D(SampledLocation.X, SampledLocation.Y));
			}

			RouteCurveSamplePointsByRoadPair.Add(RoadPairKey, MoveTemp(SampledLocalLocations));
		}
	}

	UE_LOG(LogTemp, Verbose, TEXT("AGVMap route lookup caches rebuilt: Nodes=%d Roads=%d Curves=%d"),
		RouteNodeByCode.Num(),
		RouteRoadByNodePair.Num(),
		RouteCurveSamplePointsByRoadPair.Num());
}

bool AGVMapActorBase::GetCurrentNodeWorldLocationByCode(int64 NodeCode, FVector& OutWorldLocation, FAGVMapInfo* OutMapInfo, FText& OutError) const
{
	if (const FRouteNodeLookupEntry* NodeEntry = RouteNodeByCode.Find(NodeCode))
	{
		if (NodeEntry->Node)
		{
			OutWorldLocation = BuildGeneratedMapLocation(
				NodeEntry->Node->x,
				NodeEntry->Node->y,
				GenerateConfig.ScaleX,
				GenerateConfig.ScaleY,
				BuildCurrentCoordinateSystem());

			if (OutMapInfo)
			{
				*OutMapInfo = NodeEntry->MapInfo;
			}

			OutError = FText::GetEmpty();
			return true;
		}
	}

	for (const FMapData& Map : LoadedMapData.maps)
	{
		if (!ShouldUseMap(Map.code, GeneratedMapCodes))
		{
			continue;
		}

		for (const FMapNode& Node : Map.nodes)
		{
			if (Node.code == NodeCode)
			{
				OutWorldLocation = BuildGeneratedMapLocation(
					Node.x,
					Node.y,
					GenerateConfig.ScaleX,
					GenerateConfig.ScaleY,
					BuildCurrentCoordinateSystem());

				if (OutMapInfo)
				{
					OutMapInfo->Code = Map.code;
					OutMapInfo->Name = Map.name;
					OutMapInfo->Floor = Map.floor;
				}

				OutError = FText::GetEmpty();
				return true;
			}
		}
	}

	OutWorldLocation = FVector::ZeroVector;
	if (OutMapInfo)
	{
		*OutMapInfo = FAGVMapInfo();
	}
	OutError = FText::FromString(TEXT("Node code was not found."));
	return false;
}

bool AGVMapActorBase::RebuildGeneratedMapFromCurrentState(FText& OutError)
{
	if (LoadedMapData.maps.IsEmpty() && GeneratedMapData.code != 0)
	{
		// 持久化地图不保存整份 JSON，仅由当前 MapCode 的原始数据恢复临时渲染与查询缓存。
		LoadedMapData = FCompleteMapData();
		LoadedMapData.maps.Add(GeneratedMapData);
	}
	if (LoadedMapData.maps.IsEmpty())
	{
		OutError = FText::FromString(TEXT("地图原始数据未保存，无法恢复地图渲染。"));
		return false;
	}
	// 兼容旧关卡：早期版本未序列化 GeneratedMapCodes，但 GeneratedMapData 已保存单张地图身份。
	if (GeneratedMapCodes.IsEmpty() && GeneratedMapData.code != 0)
	{
		GeneratedMapCodes.Add(GeneratedMapData.code);
	}
	if (GeneratedMapCodes.IsEmpty())
	{
		OutError = FText::FromString(TEXT("Map code state has not been saved."));
		return false;
	}
	ApplyPersistentRenderConfig();

	bIncrementalInstanceBuildActive = false;
	bPointCodeLabelBuildActive = false;
	PendingPointTransformsByCategory.Reset();
	PendingRoadInstanceTransforms.Reset();
	PendingPointCodeLabelNodeCodes.Reset();
	NextPointInstanceIndexByCategory.Reset();
	NextRoadInstanceIndex = 0;
	NextPointCodeLabelIndex = 0;
	NextVisiblePointCodeRefreshIndex = 0;
	TotalPendingInstanceCount = 0;
	SpawnedPendingInstanceCount = 0;

	FAGVMapCoordinateSystem CoordinateSystem;
	CoordinateSystem.Origin = GetActorLocation();
	CoordinateSystem.XAxis = Arrow ? Arrow->GetForwardVector() : GetActorForwardVector();
	CoordinateSystem.YAxis = (Arrow1 ? Arrow1->GetForwardVector() : GetActorRightVector()) * -1.0f;
	CoordinateSystem.ZAxis = FVector::UpVector;

	if (!ResolveSelectedMapCenterOrigin(LoadedMapData, GeneratedMapCodes, CoordinateSystem))
	{
		OutError = FText::FromString(TEXT("No map bounds point was found in the selected map data."));
		return false;
	}

	FString RebuildError;
	TMap<int32, TArray<FTransform>> PointTransformsByCategory;
	TMap<int32, TArray<int64>> PointCodesByCategory;
	const TArray<int32> RebuildMapCodes = GeneratedMapCodes;
	if (!FAGVMapRebuilder::BuildPointTransforms(
			LoadedMapData,
			RebuildMapCodes,
			GenerateConfig.ScaleX,
			GenerateConfig.ScaleY,
			GenerateConfig,
			CoordinateSystem,
			PointTransformsByCategory,
			PointCodesByCategory,
			RebuildError))
	{
		OutError = FText::FromString(RebuildError);
		return false;
	}

	TMap<int64, FVector> PointLocationByCode;
	if (!FAGVMapRebuilder::BuildNodeLocationMap(
			LoadedMapData,
			RebuildMapCodes,
			GenerateConfig.ScaleX,
			GenerateConfig.ScaleY,
			CoordinateSystem,
			PointLocationByCode,
			RebuildError))
	{
		OutError = FText::FromString(RebuildError);
		return false;
	}

	TArray<FTransform> RoadTransforms;
	if (!FAGVMapRebuilder::BuildRoadTransforms(
			LoadedMapData,
			RebuildMapCodes,
			GenerateConfig.ScaleX,
			GenerateConfig.ScaleY,
			GenerateConfig.RoadScale,
			CoordinateSystem,
			PointLocationByCode,
			RoadTransforms,
			RebuildError))
	{
		OutError = FText::FromString(RebuildError);
		return false;
	}

	int32 TotalSpawnedPointCount = 0;
	const int32 AllRebuildCategories[] = {1, 4, 5, 6, 7};
	for (int32 Cat : AllRebuildCategories)
	{
		UHierarchicalInstancedStaticMeshComponent* TargetHISM = GetPointHISMByCategory(this, Cat);
		if (!TargetHISM) continue;

		const TArray<FTransform>* CatTransforms = PointTransformsByCategory.Find(Cat);
		if (!CatTransforms || CatTransforms->IsEmpty())
		{
			TargetHISM->ClearInstances();
			TargetHISM->SetVisibility(false);
			continue;
		}

		const FAGVMapCategoryPointConfig& CatConfig = GetCategoryPointConfig(Cat);
		const FAGVMapPersistentHISMVisualConfig& PersistentVisual = GetPersistentVisualConfig(Cat);
		UMaterialInterface* Mat = CatConfig.Material
			? CatConfig.Material.Get()
			: (PersistentVisual.Material ? PersistentVisual.Material.Get() : GenerateConfig.Mat_Point.Get());

		if (CatConfig.Mesh)
		{
			TargetHISM->SetStaticMesh(CatConfig.Mesh.Get());
		}

		TargetHISM->SetCollisionObjectType(CatConfig.CollisionObjectType);

		int32 SpawnedCount = 0;
		if (!FAGVMapRenderer::ApplyPointInstances(TargetHISM, *CatTransforms, Mat, SpawnedCount, RebuildError))
		{
			OutError = FText::FromString(RebuildError);
			return false;
		}
		TargetHISM->SetVisibility(true);
		TotalSpawnedPointCount += SpawnedCount;
	}

	int32 SpawnedRoadCount = 0;
	UMaterialInterface* RoadMaterial = ResolveRoadMaterial(
		PersistentRenderConfig.Road,
		GenerateConfig.Mat_Road.Get(),
		HISM_Road,
		true);
	if (!FAGVMapRenderer::ApplyRoadInstances(this, RoadTransforms, RoadMaterial, SpawnedRoadCount, RebuildError))
	{
		OutError = FText::FromString(RebuildError);
		return false;
	}

	ApplyGeneratedMapState(
		PointLocationByCode,
		PointCodesByCategory,
		CoordinateSystem,
		RebuildMapCodes);
	BuildPointCodeLabels();

	OutError = FText::GetEmpty();
	UE_LOG(LogTemp, Log, TEXT("AGVMap config rebuild succeeded: points %d, roads %d."), TotalSpawnedPointCount, SpawnedRoadCount);
	return true;
}

UHierarchicalInstancedStaticMeshComponent* AGVMapActorBase::GetPointHISMByCategory(AGVMapActorBase* Actor, int32 Category)
{
	if (!Actor) return nullptr;
	switch (Category)
	{
		case 1:  return Actor->HISM_Point.Get();
		case 4:  return Actor->HISM_Point_Elevator.Get();
		case 5:  return Actor->HISM_Point_Cargo.Get();
		case 6:  return Actor->HISM_Point_Cache.Get();
		case 7:  return Actor->HISM_Point_Charger.Get();
		default: return nullptr;
	}
}

bool AGVMapActorBase::IsOwnedPointHISM(const UHierarchicalInstancedStaticMeshComponent* Component) const
{
	return Component == HISM_Point.Get()
		|| Component == HISM_Point_Elevator.Get()
		|| Component == HISM_Point_Cargo.Get()
		|| Component == HISM_Point_Cache.Get()
		|| Component == HISM_Point_Charger.Get();
}

const FAGVMapCategoryPointConfig& AGVMapActorBase::GetCategoryPointConfig(int32 Category) const
{
	switch (Category)
	{
		case 4:  return GenerateConfig.ElevatorPoint;
		case 5:  return GenerateConfig.CargoPoint;
		case 6:  return GenerateConfig.CachePoint;
		case 7:  return GenerateConfig.ChargerPoint;
		default: break;
	}
	static const FAGVMapCategoryPointConfig DefaultConfig;
	return DefaultConfig;
}

const FAGVMapPersistentHISMVisualConfig& AGVMapActorBase::GetPersistentVisualConfig(int32 Category) const
{
	switch (Category)
	{
		case 1: return PersistentRenderConfig.WayPoint;
		case 4: return PersistentRenderConfig.ElevatorPoint;
		case 5: return PersistentRenderConfig.CargoPoint;
		case 6: return PersistentRenderConfig.CachePoint;
		case 7: return PersistentRenderConfig.ChargerPoint;
		default: break;
	}
	static const FAGVMapPersistentHISMVisualConfig DefaultConfig;
	return DefaultConfig;
}

void AGVMapActorBase::CapturePersistentRenderConfig()
{
	auto Capture = [](UHierarchicalInstancedStaticMeshComponent* Component, FAGVMapPersistentHISMVisualConfig& OutConfig)
	{
		if (!Component)
		{
			return;
		}
		OutConfig.Mesh = Component->GetStaticMesh();
		OutConfig.Material = Component->GetMaterial(0);
	};

	Capture(HISM_Point, PersistentRenderConfig.WayPoint);
	Capture(HISM_Point_Elevator, PersistentRenderConfig.ElevatorPoint);
	Capture(HISM_Point_Cargo, PersistentRenderConfig.CargoPoint);
	Capture(HISM_Point_Cache, PersistentRenderConfig.CachePoint);
	Capture(HISM_Point_Charger, PersistentRenderConfig.ChargerPoint);
	Capture(HISM_Road, PersistentRenderConfig.Road);
}

void AGVMapActorBase::ApplyPersistentRenderConfig()
{
	auto Apply = [](UHierarchicalInstancedStaticMeshComponent* Component, const FAGVMapPersistentHISMVisualConfig& Config)
	{
		if (!Component)
		{
			return;
		}
		if (Config.Mesh)
		{
			Component->SetStaticMesh(Config.Mesh.Get());
		}
		if (Config.Material)
		{
			Component->SetMaterial(0, Config.Material.Get());
		}
	};

	Apply(HISM_Point, PersistentRenderConfig.WayPoint);
	Apply(HISM_Point_Elevator, PersistentRenderConfig.ElevatorPoint);
	Apply(HISM_Point_Cargo, PersistentRenderConfig.CargoPoint);
	Apply(HISM_Point_Cache, PersistentRenderConfig.CachePoint);
	Apply(HISM_Point_Charger, PersistentRenderConfig.ChargerPoint);
	Apply(HISM_Road, PersistentRenderConfig.Road);
}
