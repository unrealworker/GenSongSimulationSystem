#pragma once

#include "CoreMinimal.h"

class UWorld;

GS_SIMULATIONSYSTEM_API void GSS_DrawDebugPoint(
	const UWorld* InWorld,
	const FVector& Position,
	float Size,
	const FColor& PointColor,
	bool bPersistentLines = false,
	float LifeTime = -1.0f,
	uint8 DepthPriority = 0);

GS_SIMULATIONSYSTEM_API void GSS_DrawDebugLine(
	const UWorld* InWorld,
	const FVector& LineStart,
	const FVector& LineEnd,
	const FColor& Color,
	bool bPersistentLines = false,
	float LifeTime = -1.0f,
	uint8 DepthPriority = 0,
	float Thickness = 0.0f);

GS_SIMULATIONSYSTEM_API void GSS_DrawDebugBox(
	const UWorld* InWorld,
	const FVector& Center,
	const FVector& Extent,
	const FColor& Color,
	bool bPersistentLines = false,
	float LifeTime = -1.0f,
	uint8 DepthPriority = 0,
	float Thickness = 0.0f);

GS_SIMULATIONSYSTEM_API void GSS_DrawDebugBox(
	const UWorld* InWorld,
	const FVector& Center,
	const FVector& Extent,
	const FQuat& Rotation,
	const FColor& Color,
	bool bPersistentLines = false,
	float LifeTime = -1.0f,
	uint8 DepthPriority = 0,
	float Thickness = 0.0f);

GS_SIMULATIONSYSTEM_API void GSS_DrawDebugSphere(
	const UWorld* InWorld,
	const FVector& Center,
	float Radius,
	int32 Segments,
	const FColor& Color,
	bool bPersistentLines = false,
	float LifeTime = -1.0f,
	uint8 DepthPriority = 0,
	float Thickness = 0.0f);

GS_SIMULATIONSYSTEM_API void GSS_DrawDebugCircle(
	const UWorld* InWorld,
	FVector Center,
	float Radius,
	int32 Segments,
	const FColor& Color,
	bool bPersistentLines = false,
	float LifeTime = -1.0f,
	uint8 DepthPriority = 0,
	float Thickness = 0.0f,
	FVector YAxis = FVector(0.0f, 1.0f, 0.0f),
	FVector ZAxis = FVector(0.0f, 0.0f, 1.0f),
	bool bDrawAxis = true);

GS_SIMULATIONSYSTEM_API void GSS_DrawDebugCapsule(
	const UWorld* InWorld,
	const FVector& Center,
	float HalfHeight,
	float Radius,
	const FQuat& Rotation,
	const FColor& Color,
	bool bPersistentLines = false,
	float LifeTime = -1.0f,
	uint8 DepthPriority = 0,
	float Thickness = 0.0f);

GS_SIMULATIONSYSTEM_API void GSS_DrawDebugDirectionalArrow(
	const UWorld* InWorld,
	const FVector& LineStart,
	const FVector& LineEnd,
	float ArrowSize,
	const FColor& Color,
	bool bPersistentLines = false,
	float LifeTime = -1.0f,
	uint8 DepthPriority = 0,
	float Thickness = 0.0f);

GS_SIMULATIONSYSTEM_API void GSS_DrawDebugCoordinateSystem(
	const UWorld* InWorld,
	const FVector& AxisLoc,
	const FRotator& AxisRot,
	float Scale,
	bool bPersistentLines = false,
	float LifeTime = -1.0f,
	uint8 DepthPriority = 0,
	float Thickness = 0.0f);

GS_SIMULATIONSYSTEM_API void GSS_FlushDebugDraw(const UWorld* InWorld);
