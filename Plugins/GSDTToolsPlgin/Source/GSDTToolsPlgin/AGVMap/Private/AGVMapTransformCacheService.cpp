#include "AGVMapTransformCacheService.h"

#include "AGVMapFileWatcher.h"
#include "AGVMapRebuilder.h"

namespace
{
	TMap<FString, TSharedPtr<FAGVMapBuiltMapTransforms>> GAGVMapTransformCache;
	FCriticalSection GAGVMapTransformCacheMutex;

	FString FormatMapCodeKey(const TArray<int32>& MapCodes)
	{
		if (MapCodes.IsEmpty())
		{
			return TEXT("all");
		}

		TArray<int32> SortedMapCodes = MapCodes;
		SortedMapCodes.Sort();

		FString Result;
		for (int32 Index = 0; Index < SortedMapCodes.Num(); ++Index)
		{
			if (Index > 0)
			{
				Result += TEXT(",");
			}
			Result += FString::FromInt(SortedMapCodes[Index]);
		}
		return Result;
	}

	void AddMapBoundsPoint(float X, float Y, bool& bHasBounds, float& MinX, float& MinY, float& MaxX, float& MaxY)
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

	bool ResolveMapCenterOrigin(
		const FCompleteMapData& MapData,
		const TArray<int32>& MapCodes,
		FAGVMapCoordinateSystem& CoordinateSystem,
		FString& OutError)
	{
		bool bHasBounds = false;
		float MinX = 0.0f;
		float MinY = 0.0f;
		float MaxX = 0.0f;
		float MaxY = 0.0f;

		for (const FMapData& Map : MapData.maps)
		{
			if (!MapCodes.IsEmpty() && !MapCodes.Contains(Map.code))
			{
				continue;
			}

			for (const FMapNode& Node : Map.nodes)
			{
				AddMapBoundsPoint(Node.x, Node.y, bHasBounds, MinX, MinY, MaxX, MaxY);
			}

			for (const FMapRoad& Road : Map.roads)
			{
				for (const FMapControlPoint& ControlPoint : Road.controlpoints)
				{
					AddMapBoundsPoint(ControlPoint.x, ControlPoint.y, bHasBounds, MinX, MinY, MaxX, MaxY);
				}
			}
		}

		if (bHasBounds)
		{
			CoordinateSystem.MapOriginX = (MinX + MaxX) * 0.5f;
			CoordinateSystem.MapOriginY = (MinY + MaxY) * 0.5f;
			return true;
		}

		OutError = TEXT("No map bounds point was found in the selected map data.");
		return false;
	}

	FBox BuildTransformBounds(const TArray<FTransform>& PointTransforms, const TArray<FTransform>& RoadTransforms)
	{
		FBox Bounds(ForceInit);
		for (const FTransform& Transform : PointTransforms)
		{
			Bounds += Transform.GetLocation();
		}
		for (const FTransform& Transform : RoadTransforms)
		{
			Bounds += Transform.GetLocation();
		}

		return Bounds;
	}
}

bool FAGVMapTransformCacheService::GetOrBuildTransforms(
	const FString& NormalizedMapPath,
	const FCompleteMapData& MapData,
	const FAGVMapGenerateConfig& GenerateConfig,
	const TArray<int32>& MapCodes,
	const FAGVMapCoordinateSystem& CoordinateSystem,
	TSharedPtr<FAGVMapBuiltMapTransforms>& OutBuiltTransforms,
	bool& bOutCacheHit,
	FString& OutError)
{
	OutBuiltTransforms.Reset();
	bOutCacheHit = false;

	FDateTime FileTimestamp;
	if (!FAGVMapFileWatcher::GetFileTimestamp(NormalizedMapPath, FileTimestamp))
	{
		OutError = FString::Printf(TEXT("Failed to get map file timestamp for transform cache: %s"), *NormalizedMapPath);
		return false;
	}

	FAGVMapCoordinateSystem ResolvedCoordinateSystem = CoordinateSystem;
	if (!ResolveMapCenterOrigin(MapData, MapCodes, ResolvedCoordinateSystem, OutError))
	{
		return false;
	}

	const FString CacheKey = BuildCacheKey(NormalizedMapPath, FileTimestamp, GenerateConfig, MapCodes, ResolvedCoordinateSystem);
	{
		FScopeLock Lock(&GAGVMapTransformCacheMutex);
		if (const TSharedPtr<FAGVMapBuiltMapTransforms>* CachedTransforms = GAGVMapTransformCache.Find(CacheKey))
		{
			if (CachedTransforms->IsValid())
			{
				(*CachedTransforms)->CoordinateSystem = ResolvedCoordinateSystem;
				(*CachedTransforms)->MapCodes = MapCodes;
				(*CachedTransforms)->Bounds = BuildTransformBounds((*CachedTransforms)->PointTransforms, (*CachedTransforms)->RoadTransforms);
				OutBuiltTransforms = *CachedTransforms;
				bOutCacheHit = true;
				UE_LOG(LogTemp, Log, TEXT("AGVMap transform cache hit bounds rebuilt: Points=%d Roads=%d BoundsValid=%d Min=(%.3f, %.3f, %.3f) Max=(%.3f, %.3f, %.3f)"),
					(*CachedTransforms)->PointTransforms.Num(),
					(*CachedTransforms)->RoadTransforms.Num(),
					(*CachedTransforms)->Bounds.IsValid,
					(*CachedTransforms)->Bounds.Min.X, (*CachedTransforms)->Bounds.Min.Y, (*CachedTransforms)->Bounds.Min.Z,
					(*CachedTransforms)->Bounds.Max.X, (*CachedTransforms)->Bounds.Max.Y, (*CachedTransforms)->Bounds.Max.Z);
				return true;
			}
		}
	}

	TSharedPtr<FAGVMapBuiltMapTransforms> NewTransforms = MakeShared<FAGVMapBuiltMapTransforms>();
	TMap<int64, FVector> PointLocationByCode;
	if (!FAGVMapRebuilder::BuildPointTransforms(
			MapData,
			MapCodes,
			GenerateConfig.ScaleX,
			GenerateConfig.ScaleY,
			GenerateConfig.PointScale,
			ResolvedCoordinateSystem,
			NewTransforms->PointTransforms,
			NewTransforms->PointCodesByInstanceIndex,
			OutError))
	{
		return false;
	}

	if (!FAGVMapRebuilder::BuildNodeLocationMap(
			MapData,
			MapCodes,
			GenerateConfig.ScaleX,
			GenerateConfig.ScaleY,
			ResolvedCoordinateSystem,
			PointLocationByCode,
			OutError))
	{
		return false;
	}

	if (!FAGVMapRebuilder::BuildRoadTransforms(
			MapData,
			MapCodes,
			GenerateConfig.ScaleX,
			GenerateConfig.ScaleY,
			GenerateConfig.RoadScale,
			ResolvedCoordinateSystem,
			PointLocationByCode,
			NewTransforms->RoadTransforms,
			OutError))
	{
		return false;
	}

	NewTransforms->NodeWorldLocationByCode = PointLocationByCode;
	NewTransforms->CoordinateSystem = ResolvedCoordinateSystem;
	NewTransforms->MapCodes = MapCodes;
	NewTransforms->Bounds = BuildTransformBounds(NewTransforms->PointTransforms, NewTransforms->RoadTransforms);
	UE_LOG(LogTemp, Log, TEXT("AGVMap transform cache miss bounds built: Points=%d Roads=%d BoundsValid=%d Min=(%.3f, %.3f, %.3f) Max=(%.3f, %.3f, %.3f)"),
		NewTransforms->PointTransforms.Num(),
		NewTransforms->RoadTransforms.Num(),
		NewTransforms->Bounds.IsValid,
		NewTransforms->Bounds.Min.X, NewTransforms->Bounds.Min.Y, NewTransforms->Bounds.Min.Z,
		NewTransforms->Bounds.Max.X, NewTransforms->Bounds.Max.Y, NewTransforms->Bounds.Max.Z);

	{
		FScopeLock Lock(&GAGVMapTransformCacheMutex);
		GAGVMapTransformCache.Add(CacheKey, NewTransforms);
	}

	OutBuiltTransforms = NewTransforms;
	return true;
}

void FAGVMapTransformCacheService::ClearTransformCache()
{
	FScopeLock Lock(&GAGVMapTransformCacheMutex);
	GAGVMapTransformCache.Empty();
}

FString FAGVMapTransformCacheService::BuildCacheKey(
	const FString& NormalizedMapPath,
	const FDateTime& FileTimestamp,
	const FAGVMapGenerateConfig& GenerateConfig,
	const TArray<int32>& MapCodes,
	const FAGVMapCoordinateSystem& CoordinateSystem)
{
	return FString::Printf(
		TEXT("%s|%lld|codes=%s|sx=%.6f|sy=%.6f|ps=%.6f|rs=%.6f|mapOrigin=%.6f,%.6f|origin=%s|x=%s|y=%s|z=%s"),
		*NormalizedMapPath,
		FileTimestamp.GetTicks(),
		*FormatMapCodeKey(MapCodes),
		GenerateConfig.ScaleX,
		GenerateConfig.ScaleY,
		GenerateConfig.PointScale,
		GenerateConfig.RoadScale,
		CoordinateSystem.MapOriginX,
		CoordinateSystem.MapOriginY,
		*CoordinateSystem.Origin.ToString(),
		*CoordinateSystem.XAxis.ToString(),
		*CoordinateSystem.YAxis.ToString(),
		*CoordinateSystem.ZAxis.ToString());
}
