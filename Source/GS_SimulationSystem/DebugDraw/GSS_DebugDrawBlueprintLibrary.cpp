#include "GSS_DebugDrawBlueprintLibrary.h"

#include "GSS_DebugDraw.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "SceneManagement.h"

namespace
{
	UWorld* ResolveWorld(const UObject* WorldContextObject)
	{
		return GEngine ? GEngine->GetWorldFromContextObject(WorldContextObject, EGetWorldErrorMode::ReturnNull) : nullptr;
	}

	uint8 ResolveDepthPriority(EGSSDebugDrawDepthPriority DepthPriority)
	{
		return DepthPriority == EGSSDebugDrawDepthPriority::Foreground ? SDPG_Foreground : SDPG_World;
	}

	FColor ResolveColor(const FLinearColor& Color)
	{
		return Color.ToFColor(true);
	}
}

void UGSS_DebugDrawBlueprintLibrary::GSS_DrawDebugPoint(const UObject* WorldContextObject, FVector Position, float Size, FLinearColor PointColor, bool bPersistentLines, float LifeTime, EGSSDebugDrawDepthPriority DepthPriority)
{
	::GSS_DrawDebugPoint(ResolveWorld(WorldContextObject), Position, Size, ResolveColor(PointColor), bPersistentLines, LifeTime, ResolveDepthPriority(DepthPriority));
}

void UGSS_DebugDrawBlueprintLibrary::GSS_DrawDebugLine(const UObject* WorldContextObject, FVector LineStart, FVector LineEnd, FLinearColor Color, bool bPersistentLines, float LifeTime, EGSSDebugDrawDepthPriority DepthPriority, float Thickness)
{
	::GSS_DrawDebugLine(ResolveWorld(WorldContextObject), LineStart, LineEnd, ResolveColor(Color), bPersistentLines, LifeTime, ResolveDepthPriority(DepthPriority), Thickness);
}

void UGSS_DebugDrawBlueprintLibrary::GSS_DrawDebugBox(const UObject* WorldContextObject, FVector Center, FVector Extent, FLinearColor Color, FRotator Rotation, bool bPersistentLines, float LifeTime, EGSSDebugDrawDepthPriority DepthPriority, float Thickness)
{
	::GSS_DrawDebugBox(ResolveWorld(WorldContextObject), Center, Extent, Rotation.Quaternion(), ResolveColor(Color), bPersistentLines, LifeTime, ResolveDepthPriority(DepthPriority), Thickness);
}

void UGSS_DebugDrawBlueprintLibrary::GSS_DrawDebugSphere(const UObject* WorldContextObject, FVector Center, float Radius, int32 Segments, FLinearColor Color, bool bPersistentLines, float LifeTime, EGSSDebugDrawDepthPriority DepthPriority, float Thickness)
{
	::GSS_DrawDebugSphere(ResolveWorld(WorldContextObject), Center, Radius, Segments, ResolveColor(Color), bPersistentLines, LifeTime, ResolveDepthPriority(DepthPriority), Thickness);
}

void UGSS_DebugDrawBlueprintLibrary::GSS_DrawDebugCircle(const UObject* WorldContextObject, FVector Center, float Radius, int32 Segments, FLinearColor Color, bool bPersistentLines, float LifeTime, EGSSDebugDrawDepthPriority DepthPriority, float Thickness, FVector YAxis, FVector ZAxis, bool bDrawAxis)
{
	::GSS_DrawDebugCircle(ResolveWorld(WorldContextObject), Center, Radius, Segments, ResolveColor(Color), bPersistentLines, LifeTime, ResolveDepthPriority(DepthPriority), Thickness, YAxis, ZAxis, bDrawAxis);
}

void UGSS_DebugDrawBlueprintLibrary::GSS_DrawDebugCapsule(const UObject* WorldContextObject, FVector Center, float HalfHeight, float Radius, FLinearColor Color, FRotator Rotation, bool bPersistentLines, float LifeTime, EGSSDebugDrawDepthPriority DepthPriority, float Thickness)
{
	::GSS_DrawDebugCapsule(ResolveWorld(WorldContextObject), Center, HalfHeight, Radius, Rotation.Quaternion(), ResolveColor(Color), bPersistentLines, LifeTime, ResolveDepthPriority(DepthPriority), Thickness);
}

void UGSS_DebugDrawBlueprintLibrary::GSS_DrawDebugDirectionalArrow(const UObject* WorldContextObject, FVector LineStart, FVector LineEnd, float ArrowSize, FLinearColor Color, bool bPersistentLines, float LifeTime, EGSSDebugDrawDepthPriority DepthPriority, float Thickness)
{
	::GSS_DrawDebugDirectionalArrow(ResolveWorld(WorldContextObject), LineStart, LineEnd, ArrowSize, ResolveColor(Color), bPersistentLines, LifeTime, ResolveDepthPriority(DepthPriority), Thickness);
}

void UGSS_DebugDrawBlueprintLibrary::GSS_DrawDebugCoordinateSystem(const UObject* WorldContextObject, FVector AxisLocation, FRotator AxisRotation, float Scale, bool bPersistentLines, float LifeTime, EGSSDebugDrawDepthPriority DepthPriority, float Thickness)
{
	::GSS_DrawDebugCoordinateSystem(ResolveWorld(WorldContextObject), AxisLocation, AxisRotation, Scale, bPersistentLines, LifeTime, ResolveDepthPriority(DepthPriority), Thickness);
}

void UGSS_DebugDrawBlueprintLibrary::GSS_FlushDebugDraw(const UObject* WorldContextObject)
{
	::GSS_FlushDebugDraw(ResolveWorld(WorldContextObject));
}
