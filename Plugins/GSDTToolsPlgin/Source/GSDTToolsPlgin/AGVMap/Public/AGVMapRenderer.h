#pragma once

#include "CoreMinimal.h"

class AGVMapActorBase;
class UHierarchicalInstancedStaticMeshComponent;
class UMaterialInterface;

class GSDTTOOLSPLGIN_API FAGVMapRenderer
{
public:
	static bool ApplyPointInstances(
		UHierarchicalInstancedStaticMeshComponent* TargetHISM,
		const TArray<FTransform>& InstanceTransforms,
		UMaterialInterface* PointMaterial,
		int32& OutSpawnedCount,
		FString& OutError);

	static bool ApplyRoadInstances(
		AGVMapActorBase* TargetActor,
		const TArray<FTransform>& InstanceTransforms,
		UMaterialInterface* RoadMaterial,
		int32& OutSpawnedCount,
		FString& OutError);

	static bool PreparePointInstances(
		UHierarchicalInstancedStaticMeshComponent* TargetHISM,
		UMaterialInterface* PointMaterial,
		bool bEnablePointCollision,
		FString& OutError);

	static bool PrepareRoadInstances(
		AGVMapActorBase* TargetActor,
		UMaterialInterface* RoadMaterial,
		FString& OutError);
};
