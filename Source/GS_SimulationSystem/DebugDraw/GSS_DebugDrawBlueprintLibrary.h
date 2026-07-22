#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "GSS_DebugDrawBlueprintLibrary.generated.h"

UENUM(BlueprintType)
enum class EGSSDebugDrawDepthPriority : uint8
{
	World,
	Foreground
};

UCLASS()
class GS_SIMULATIONSYSTEM_API UGSS_DebugDrawBlueprintLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintCallable, Category = "GSS|Debug Draw", meta = (WorldContext = "WorldContextObject", AdvancedDisplay = "bPersistentLines,LifeTime,DepthPriority"))
	static void GSS_DrawDebugPoint(const UObject* WorldContextObject, FVector Position, float Size, FLinearColor PointColor, bool bPersistentLines = false, float LifeTime = -1.0f, EGSSDebugDrawDepthPriority DepthPriority = EGSSDebugDrawDepthPriority::World);

	UFUNCTION(BlueprintCallable, Category = "GSS|Debug Draw", meta = (WorldContext = "WorldContextObject", AdvancedDisplay = "bPersistentLines,LifeTime,DepthPriority,Thickness"))
	static void GSS_DrawDebugLine(const UObject* WorldContextObject, FVector LineStart, FVector LineEnd, FLinearColor Color, bool bPersistentLines = false, float LifeTime = -1.0f, EGSSDebugDrawDepthPriority DepthPriority = EGSSDebugDrawDepthPriority::World, float Thickness = 0.0f);

	UFUNCTION(BlueprintCallable, Category = "GSS|Debug Draw", meta = (WorldContext = "WorldContextObject", AdvancedDisplay = "Rotation,bPersistentLines,LifeTime,DepthPriority,Thickness"))
	static void GSS_DrawDebugBox(const UObject* WorldContextObject, FVector Center, FVector Extent, FLinearColor Color, FRotator Rotation = FRotator::ZeroRotator, bool bPersistentLines = false, float LifeTime = -1.0f, EGSSDebugDrawDepthPriority DepthPriority = EGSSDebugDrawDepthPriority::World, float Thickness = 0.0f);

	UFUNCTION(BlueprintCallable, Category = "GSS|Debug Draw", meta = (WorldContext = "WorldContextObject", AdvancedDisplay = "bPersistentLines,LifeTime,DepthPriority,Thickness"))
	static void GSS_DrawDebugSphere(const UObject* WorldContextObject, FVector Center, float Radius, int32 Segments, FLinearColor Color, bool bPersistentLines = false, float LifeTime = -1.0f, EGSSDebugDrawDepthPriority DepthPriority = EGSSDebugDrawDepthPriority::World, float Thickness = 0.0f);

	UFUNCTION(BlueprintCallable, Category = "GSS|Debug Draw", meta = (WorldContext = "WorldContextObject", AdvancedDisplay = "bPersistentLines,LifeTime,DepthPriority,Thickness,YAxis,ZAxis,bDrawAxis"))
	static void GSS_DrawDebugCircle(const UObject* WorldContextObject, FVector Center, float Radius, int32 Segments, FLinearColor Color, bool bPersistentLines = false, float LifeTime = -1.0f, EGSSDebugDrawDepthPriority DepthPriority = EGSSDebugDrawDepthPriority::World, float Thickness = 0.0f, FVector YAxis = FVector(0.0f, 1.0f, 0.0f), FVector ZAxis = FVector(0.0f, 0.0f, 1.0f), bool bDrawAxis = true);

	UFUNCTION(BlueprintCallable, Category = "GSS|Debug Draw", meta = (WorldContext = "WorldContextObject", AdvancedDisplay = "Rotation,bPersistentLines,LifeTime,DepthPriority,Thickness"))
	static void GSS_DrawDebugCapsule(const UObject* WorldContextObject, FVector Center, float HalfHeight, float Radius, FLinearColor Color, FRotator Rotation = FRotator::ZeroRotator, bool bPersistentLines = false, float LifeTime = -1.0f, EGSSDebugDrawDepthPriority DepthPriority = EGSSDebugDrawDepthPriority::World, float Thickness = 0.0f);

	UFUNCTION(BlueprintCallable, Category = "GSS|Debug Draw", meta = (WorldContext = "WorldContextObject", AdvancedDisplay = "bPersistentLines,LifeTime,DepthPriority,Thickness"))
	static void GSS_DrawDebugDirectionalArrow(const UObject* WorldContextObject, FVector LineStart, FVector LineEnd, float ArrowSize, FLinearColor Color, bool bPersistentLines = false, float LifeTime = -1.0f, EGSSDebugDrawDepthPriority DepthPriority = EGSSDebugDrawDepthPriority::World, float Thickness = 0.0f);

	UFUNCTION(BlueprintCallable, Category = "GSS|Debug Draw", meta = (WorldContext = "WorldContextObject", AdvancedDisplay = "bPersistentLines,LifeTime,DepthPriority,Thickness"))
	static void GSS_DrawDebugCoordinateSystem(const UObject* WorldContextObject, FVector AxisLocation, FRotator AxisRotation, float Scale, bool bPersistentLines = false, float LifeTime = -1.0f, EGSSDebugDrawDepthPriority DepthPriority = EGSSDebugDrawDepthPriority::World, float Thickness = 0.0f);

	UFUNCTION(BlueprintCallable, Category = "GSS|Debug Draw", meta = (WorldContext = "WorldContextObject"))
	static void GSS_FlushDebugDraw(const UObject* WorldContextObject);
};
