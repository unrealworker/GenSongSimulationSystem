#include "AGVMapRenderer.h"

#include "AGVMapActorBase.h"

#include "Components/HierarchicalInstancedStaticMeshComponent.h"
#include "Materials/MaterialInterface.h"

namespace
{
	bool PrepareHISMComponent(
		UHierarchicalInstancedStaticMeshComponent* TargetComponent,
		UMaterialInterface* Material,
		const TCHAR* ComponentName,
		ECollisionEnabled::Type CollisionEnabled,
		FString& OutError)
	{
		if (!TargetComponent)
		{
			OutError = FString::Printf(TEXT("%s is not available."), ComponentName);
			return false;
		}

		if (!TargetComponent->GetStaticMesh())
		{
			OutError = FString::Printf(TEXT("%s has no static mesh assigned."), ComponentName);
			return false;
		}

		if (Material)
		{
			TargetComponent->SetMaterial(0, Material);
		}

		TargetComponent->SetCollisionEnabled(CollisionEnabled);
		TargetComponent->SetCanEverAffectNavigation(false);
		TargetComponent->SetCastShadow(false);
		TargetComponent->ClearInstances();
		return true;
	}
}

bool FAGVMapRenderer::ApplyPointInstances(
	AGVMapActorBase* TargetActor,
	const TArray<FTransform>& InstanceTransforms,
	UMaterialInterface* PointMaterial,
	int32& OutSpawnedCount,
	FString& OutError)
{
	if (!PreparePointInstances(TargetActor, PointMaterial, TargetActor ? TargetActor->GenerateConfig.bEnablePointCollision : false, OutError))
	{
		return false;
	}

	TargetActor->HISM_Point->AddInstances(InstanceTransforms, false, true, false);
	OutSpawnedCount = InstanceTransforms.Num();
	return true;
}

bool FAGVMapRenderer::ApplyRoadInstances(
	AGVMapActorBase* TargetActor,
	const TArray<FTransform>& InstanceTransforms,
	UMaterialInterface* RoadMaterial,
	int32& OutSpawnedCount,
	FString& OutError)
{
	if (!PrepareRoadInstances(TargetActor, RoadMaterial, OutError))
	{
		return false;
	}

	TargetActor->HISM_Road->AddInstances(InstanceTransforms, false, true, false);
	OutSpawnedCount = InstanceTransforms.Num();
	return true;
}

bool FAGVMapRenderer::PreparePointInstances(
	AGVMapActorBase* TargetActor,
	UMaterialInterface* PointMaterial,
	bool bEnablePointCollision,
	FString& OutError)
{
	return PrepareHISMComponent(
		TargetActor ? TargetActor->HISM_Point : nullptr,
		PointMaterial,
		TEXT("HISM_Point"),
		bEnablePointCollision ? ECollisionEnabled::QueryOnly : ECollisionEnabled::NoCollision,
		OutError);
}

bool FAGVMapRenderer::PrepareRoadInstances(
	AGVMapActorBase* TargetActor,
	UMaterialInterface* RoadMaterial,
	FString& OutError)
{
	return PrepareHISMComponent(TargetActor ? TargetActor->HISM_Road : nullptr, RoadMaterial, TEXT("HISM_Road"), ECollisionEnabled::NoCollision, OutError);
}
