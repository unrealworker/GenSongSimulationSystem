#include "AGVMapRebuilder.h"

#include "AGVMapActorBase.h"
#include "AGVMapBlueprintLibrary.h"

namespace
{
	constexpr float RoadHeightOffset = -1.0f;

	bool ShouldBuildMap(int32 MapCode, const TArray<int32>& AllowedMapCodes)
	{
		if (AllowedMapCodes.IsEmpty())
		{
			return true;
		}

		return AllowedMapCodes.Contains(MapCode);
	}

	bool IsValidRoadType(const FMapRoad& Road)
	{
		return Road.type == 1 || Road.type == 3;
	}

	FString MakeUndirectedRoadKey(int64 A, int64 B)
	{
		const int64 MinCode = FMath::Min(A, B);
		const int64 MaxCode = FMath::Max(A, B);
		return FString::Printf(TEXT("%lld_%lld"), MinCode, MaxCode);
	}

	FVector BuildMapLocation(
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

	bool TryFindNodeLocationInSelectedMaps(
		const FCompleteMapData& MapData,
		const TArray<int32>& AllowedMapCodes,
		int64 NodeCode,
		float ScaleX,
		float ScaleY,
		const FAGVMapCoordinateSystem& CoordinateSystem,
		FVector& OutLocation)
	{
		bool bFound = false;
		for (const FMapData& Map : MapData.maps)
		{
			if (!ShouldBuildMap(Map.code, AllowedMapCodes))
			{
				continue;
			}

			for (const FMapNode& Node : Map.nodes)
			{
				if (Node.code == NodeCode)
				{
					OutLocation = BuildMapLocation(Node.x, Node.y, ScaleX, ScaleY, CoordinateSystem);
					bFound = true;
				}
			}
		}

		if (!bFound)
		{
			OutLocation = FVector::ZeroVector;
		}
		return bFound;
	}

	bool AddSegmentTransform(
		const FVector& StartLocation,
		const FVector& EndLocation,
		float RoadScale,
		TArray<FTransform>& OutTransforms,
		FString& OutError,
		int64 RoadCode)
	{
		const FVector Delta = EndLocation - StartLocation;
		const float Length = Delta.Size();
		if (Length <= KINDA_SMALL_NUMBER)
		{
			UE_LOG(LogTemp, Warning, TEXT("AGVMap skipped zero length road segment: Road=%lld"), RoadCode);
			return true;
		}

		const FVector MidPoint = (StartLocation + EndLocation) * 0.5f;
		const FRotator Rotation = Delta.Rotation();
		const FVector Scale(Length, RoadScale, 1.0f);
		OutTransforms.Add(FTransform(Rotation, MidPoint + FVector::UpVector * RoadHeightOffset, Scale));
		return true;
	}
}

bool FAGVMapRebuilder::BuildPointTransforms(
	const FCompleteMapData& MapData,
	const TArray<int32>& AllowedMapCodes,
	float ScaleX,
	float ScaleY,
	const FAGVMapGenerateConfig& GenerateConfig,
	const FAGVMapCoordinateSystem& CoordinateSystem,
	TMap<int32, TArray<FTransform>>& OutTransformsByCategory,
	TMap<int32, TArray<int64>>& OutPointCodesByCategory,
	FString& OutError)
{
	OutTransformsByCategory.Reset();
	OutPointCodesByCategory.Reset();

	TArray<const FMapData*> SelectedMaps;
	for (const FMapData& Map : MapData.maps)
	{
		if (ShouldBuildMap(Map.code, AllowedMapCodes))
		{
			SelectedMaps.Add(&Map);
		}
	}

	if (SelectedMaps.IsEmpty())
	{
		OutError = TEXT("No maps matched the configured MapCode list.");
		return false;
	}

	int32 TotalNodes = 0;
	for (const FMapData* Map : SelectedMaps)
	{
		TotalNodes += Map->nodes.Num();
	}
	if (TotalNodes <= 0)
	{
		OutError = TEXT("Matched maps do not contain any nodes.");
		return false;
	}

	for (const FMapData* Map : SelectedMaps)
	{
		for (const FMapNode& Node : Map->nodes)
		{
			const int32 Category = Node.category;
			const FVector Location = BuildMapLocation(Node.x, Node.y, ScaleX, ScaleY, CoordinateSystem);

			float CategoryScale = GenerateConfig.PointScale;
			switch (Category)
			{
				case 4: CategoryScale = GenerateConfig.ElevatorPoint.Scale > 0.0f ? GenerateConfig.ElevatorPoint.Scale : GenerateConfig.PointScale; break;
				case 5: CategoryScale = GenerateConfig.CargoPoint.Scale    > 0.0f ? GenerateConfig.CargoPoint.Scale    : GenerateConfig.PointScale; break;
				case 6: CategoryScale = GenerateConfig.CachePoint.Scale    > 0.0f ? GenerateConfig.CachePoint.Scale    : GenerateConfig.PointScale; break;
				case 7: CategoryScale = GenerateConfig.ChargerPoint.Scale  > 0.0f ? GenerateConfig.ChargerPoint.Scale  : GenerateConfig.PointScale; break;
				default: break;
			}

			OutTransformsByCategory.FindOrAdd(Category).Add(FTransform(FRotator::ZeroRotator, Location, FVector(CategoryScale)));
			OutPointCodesByCategory.FindOrAdd(Category).Add(Node.code);
		}
	}

	return true;
}

bool FAGVMapRebuilder::BuildNodeLocationMap(
	const FCompleteMapData& MapData,
	const TArray<int32>& AllowedMapCodes,
	float ScaleX,
	float ScaleY,
	const FAGVMapCoordinateSystem& CoordinateSystem,
	TMap<int64, FVector>& OutPointLocationByCode,
	FString& OutError)
{
	OutPointLocationByCode.Reset();

	for (const FMapData& Map : MapData.maps)
	{
		if (!ShouldBuildMap(Map.code, AllowedMapCodes))
		{
			continue;
		}

		for (const FMapNode& Node : Map.nodes)
		{
			OutPointLocationByCode.Add(Node.code, BuildMapLocation(Node.x, Node.y, ScaleX, ScaleY, CoordinateSystem));
		}
	}

	if (OutPointLocationByCode.IsEmpty())
	{
		OutError = TEXT("No node locations were built for roads.");
		return false;
	}

	return true;
}

bool FAGVMapRebuilder::BuildRoadTransforms(
	const FCompleteMapData& MapData,
	const TArray<int32>& AllowedMapCodes,
	float ScaleX,
	float ScaleY,
	float RoadScale,
	const FAGVMapCoordinateSystem& CoordinateSystem,
	const TMap<int64, FVector>& PointLocationByCode,
	TArray<FTransform>& OutTransforms,
	FString& OutError)
{
	OutTransforms.Reset();

	TArray<const FMapData*> SelectedMaps;
	for (const FMapData& Map : MapData.maps)
	{
		if (ShouldBuildMap(Map.code, AllowedMapCodes))
		{
			SelectedMaps.Add(&Map);
		}
	}

	if (SelectedMaps.IsEmpty())
	{
		OutError = TEXT("No maps matched the configured MapCode list for roads.");
		return false;
	}

	int32 TotalRoads = 0;
	for (const FMapData* Map : SelectedMaps)
	{
		for (const FMapRoad& Road : Map->roads)
		{
			if (IsValidRoadType(Road))
			{
				++TotalRoads;
			}
		}
	}

	if (TotalRoads <= 0)
	{
		return true;
	}

	OutTransforms.Reserve(TotalRoads);
	TSet<FString> BuiltRoadKeys;

	for (const FMapData* Map : SelectedMaps)
	{
		for (const FMapRoad& Road : Map->roads)
		{
			if (!IsValidRoadType(Road))
			{
				continue;
			}

			const FString RoadKey = MakeUndirectedRoadKey(Road.startnode, Road.endnode);
			if (BuiltRoadKeys.Contains(RoadKey))
			{
				continue;
			}

			FVector StartLocation = FVector::ZeroVector;
			FVector EndLocation = FVector::ZeroVector;
			if (const FVector* FoundStartLocation = PointLocationByCode.Find(Road.startnode))
			{
				StartLocation = *FoundStartLocation;
			}
			else if (!TryFindNodeLocationInSelectedMaps(MapData, AllowedMapCodes, Road.startnode, ScaleX, ScaleY, CoordinateSystem, StartLocation))
			{
				UE_LOG(LogTemp, Warning, TEXT("AGVMap skipped road with missing start node position: Road=%lld StartNode=%lld"), Road.code, Road.startnode);
				continue;
			}

			if (const FVector* FoundEndLocation = PointLocationByCode.Find(Road.endnode))
			{
				EndLocation = *FoundEndLocation;
			}
			else if (!TryFindNodeLocationInSelectedMaps(MapData, AllowedMapCodes, Road.endnode, ScaleX, ScaleY, CoordinateSystem, EndLocation))
			{
				UE_LOG(LogTemp, Warning, TEXT("AGVMap skipped road with missing end node position: Road=%lld EndNode=%lld"), Road.code, Road.endnode);
				continue;
			}

			if (Road.type == 1)
			{
				if (OutTransforms.Num() < 10)
				{
					const FVector Delta = EndLocation - StartLocation;
					const FRotator Rotation = Delta.Rotation();
					UE_LOG(LogTemp, Log, TEXT("BuildRoadTransforms Line Road=%lld StartNode=%lld EndNode=%lld Start=(%.3f, %.3f, %.3f) End=(%.3f, %.3f, %.3f) Length=%.3f Rotation=(%.3f, %.3f, %.3f)"),
						Road.code,
						Road.startnode,
						Road.endnode,
						StartLocation.X, StartLocation.Y, StartLocation.Z,
						EndLocation.X, EndLocation.Y, EndLocation.Z,
						Delta.Size(),
						Rotation.Roll, Rotation.Pitch, Rotation.Yaw);
				}

				if (!AddSegmentTransform(StartLocation, EndLocation, RoadScale, OutTransforms, OutError, Road.code))
				{
					return false;
				}
			}
			else if (Road.type == 3)
			{
				TArray<FVector> TempArr;
				TempArr.Reserve(Road.controlpoints.Num());
				for (const FMapControlPoint& ControlPoint : Road.controlpoints)
				{
					TempArr.Add(BuildMapLocation(ControlPoint.x, ControlPoint.y, ScaleX, ScaleY, CoordinateSystem));
				}

				TArray<FVector> ReturnArr = UAGVMapBlueprintLibrary::GenerateNURBSPoints(TempArr, 0.01, 1000.0);
				TArray<FVector> Arr = UAGVMapBlueprintLibrary::SampleLocationArray(ReturnArr, 5);
				if (Arr.Num() < 2)
				{
					UE_LOG(LogTemp, Warning, TEXT("AGVMap skipped curve road with insufficient sampled points: Road=%lld"), Road.code);
					continue;
				}

				if (OutTransforms.Num() < 10)
				{
					UE_LOG(LogTemp, Log, TEXT("BuildRoadTransforms Curve Road=%lld StartNode=%lld EndNode=%lld ControlPoints=%d NURBSPoints=%d SampledPoints=%d"),
						Road.code,
						Road.startnode,
						Road.endnode,
						TempArr.Num(),
						ReturnArr.Num(),
						Arr.Num());
				}

				for (int32 Index = 0; Index < Arr.Num() - 1; ++Index)
				{
					if (!AddSegmentTransform(Arr[Index], Arr[Index + 1], RoadScale, OutTransforms, OutError, Road.code))
					{
						return false;
					}
				}
			}

			BuiltRoadKeys.Add(RoadKey);
		}
	}

	return true;
}
