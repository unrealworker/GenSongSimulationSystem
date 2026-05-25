// Fill out your copyright notice in the Description page of Project Settings.


#include "PackageGroupInstanceMesh.h"

void UPackageGroupInstanceMesh::InitGroup(int32 Length, int32 Width, int32 MaxLayer, int32 PackageNumber)
{
	GroupLength = FMath::Max(Length, 1);
	GroupWidth = FMath::Max(Width, 1);
	GroupMaxLayer = FMath::Max(MaxLayer, 1);
	UpdateGroup(PackageNumber);
}

void UPackageGroupInstanceMesh::UpdateGroup(int32 PackageNumber)
{
	const int32 MaxPackageNumber = GroupLength * GroupWidth * GroupMaxLayer;
	GroupPackageNumber = FMath::Clamp(PackageNumber, 0, MaxPackageNumber);
	RebuildGroupInstances();
}

void UPackageGroupInstanceMesh::SetGroupStyle(float PackageGapX, float PackageGapY, float PackageGapZ)
{
	GroupPackageGapX = FMath::Max(PackageGapX, 0.0f);
	GroupPackageGapY = FMath::Max(PackageGapY, 0.0f);
	GroupPackageGapZ = FMath::Max(PackageGapZ, 0.0f);
	RebuildGroupInstances();
}

void UPackageGroupInstanceMesh::RebuildGroupInstances()
{
	ClearInstances();

	const int32 PackageNumberPerLayer = GroupLength * GroupWidth;
	if (PackageNumberPerLayer <= 0 || GroupPackageNumber <= 0)
	{
		return;
	}

	const FVector PackageStep = GetPackageStep();
	for (int32 PackageIndex = 0; PackageIndex < GroupPackageNumber; ++PackageIndex)
	{
		const int32 LayerIndex = PackageIndex / PackageNumberPerLayer;
		const int32 LayerPackageIndex = PackageIndex % PackageNumberPerLayer;
		const int32 XIndex = LayerPackageIndex % GroupLength;
		const int32 YIndex = LayerPackageIndex / GroupLength;
		const int32 BackToFrontXIndex = GroupLength - 1 - XIndex;

		const FVector Location(
			-BackToFrontXIndex * PackageStep.X,
			YIndex * PackageStep.Y,
			LayerIndex * PackageStep.Z);

		AddInstance(FTransform(Location));
	}
}

FVector UPackageGroupInstanceMesh::GetPackageStep() const
{
	FVector PackageExtent = FVector::ZeroVector;
	if (const UStaticMesh* PackageMesh = GetStaticMesh())
	{
		PackageExtent = PackageMesh->GetBounds().BoxExtent;
	}

	const FVector ComponentScale = GetComponentScale().GetAbs();
	const FVector PackageSize = PackageExtent * 2.0f * ComponentScale;
	return FVector(
		PackageSize.X + GroupPackageGapX,
		PackageSize.Y + GroupPackageGapY,
		PackageSize.Z + GroupPackageGapZ);
}
