// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "PackageGroupInstanceMesh.generated.h"

/**
 * 
 */
UCLASS(BlueprintType, Blueprintable, ClassGroup=(Custom), meta=(BlueprintSpawnableComponent))
class GS_SIMULATIONSYSTEM_API UPackageGroupInstanceMesh : public UInstancedStaticMeshComponent
{
	GENERATED_BODY()
	
public:
	UFUNCTION(BlueprintCallable, Category="PackageGroupInstanceMesh")
	void InitGroup(int32 Length, int32 Width, int32 MaxLayer, int32 PackageNumber);

	UFUNCTION(BlueprintCallable, Category="PackageGroupInstanceMesh")
	void UpdateGroup(int32 PackageNumber);

	UFUNCTION(BlueprintCallable, Category="PackageGroupInstanceMesh")
	void SetGroupStyle(float PackageGapX, float PackageGapY, float PackageGapZ);

protected:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="PackageGroupInstanceMesh")
	int32 GroupLength = 1;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="PackageGroupInstanceMesh")
	int32 GroupWidth = 1;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="PackageGroupInstanceMesh")
	int32 GroupMaxLayer = 1;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="PackageGroupInstanceMesh")
	int32 GroupPackageNumber = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="PackageGroupInstanceMesh")
	float GroupPackageGapX = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="PackageGroupInstanceMesh")
	float GroupPackageGapY = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="PackageGroupInstanceMesh")
	float GroupPackageGapZ = 0.0f;

private:
	void RebuildGroupInstances();
	FVector GetPackageStep() const;
};
