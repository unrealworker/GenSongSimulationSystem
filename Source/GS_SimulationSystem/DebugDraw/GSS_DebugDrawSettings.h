#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "GSS_DebugDrawSettings.generated.h"

UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "GSS Debug Draw"))
class GS_SIMULATIONSYSTEM_API UGSS_DebugDrawSettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	virtual FName GetCategoryName() const override { return TEXT("Game"); }

	UPROPERTY(Config, EditAnywhere, Category = "Budget", meta = (ClampMin = "0", UIMin = "0"))
	int32 MaxTransientLineSegments = 4096;

	UPROPERTY(Config, EditAnywhere, Category = "Budget", meta = (ClampMin = "0", UIMin = "0"))
	int32 MaxTransientPoints = 1024;

	UPROPERTY(Config, EditAnywhere, Category = "Budget", meta = (ClampMin = "0", UIMin = "0"))
	int32 MaxPersistentLineSegments = 8192;

	UPROPERTY(Config, EditAnywhere, Category = "Budget", meta = (ClampMin = "0", UIMin = "0"))
	int32 MaxPersistentPoints = 2048;

	UPROPERTY(Config, EditAnywhere, Category = "Geometry", meta = (ClampMin = "4", ClampMax = "256", UIMin = "4", UIMax = "128"))
	int32 MaxSegmentsPerShape = 64;
};
