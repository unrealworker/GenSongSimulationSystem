#include "GSS_AGVMapPointActorBase.h"

AGSSAGVMapPointActorBase::AGSSAGVMapPointActorBase()
{
	bShowVisualization = true;
}

void AGSSAGVMapPointActorBase::InitializeFromMapNode(
	int32 InMapCode,
	int64 InNodeCode,
	int32 InNodeCategory,
	int32 InRowIndex,
	int32 InColumnIndex,
	const FVector& InExclusionExtent)
{
	MapCode = InMapCode;
	NodeCode = InNodeCode;
	NodeCategory = InNodeCategory;
	RowIndex = FMath::Max(1, InRowIndex);
	ColumnIndex = FMath::Max(1, InColumnIndex);
	BoxExtent = FVector(
		FMath::Max(1.0f, InExclusionExtent.X),
		FMath::Max(1.0f, InExclusionExtent.Y),
		FMath::Max(1.0f, InExclusionExtent.Z));
}
