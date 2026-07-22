#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"

#include "../GSS_DebugDraw.h"
#include "../GSS_DebugDrawBlueprintLibrary.h"
#include "../GSS_DebugDrawSettings.h"
#include "Components/LineBatchComponent.h"
#include "Engine/Engine.h"
#include "Engine/EngineBaseTypes.h"
#include "Engine/World.h"

namespace
{
	UWorld* CreateGSSDebugDrawTestWorld()
	{
		UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
		if (!World)
		{
			return nullptr;
		}

		FWorldContext& WorldContext = GEngine->CreateNewWorldContext(EWorldType::Game);
		WorldContext.SetCurrentWorld(World);
		FURL URL;
		World->InitializeActorsForPlay(URL);
		World->BeginPlay();
		World->UpdateWorldComponents(false, false);
		return World;
	}

	void DestroyGSSDebugDrawTestWorld(UWorld* World)
	{
		if (!World)
		{
			return;
		}

		GEngine->DestroyWorldContext(World);
		World->DestroyWorld(false);
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGSSDebugDrawShapesTest, "GSS.DebugDraw.Shapes", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FGSSDebugDrawShapesTest::RunTest(const FString& Parameters)
{
	UWorld* World = CreateGSSDebugDrawTestWorld();
	TestNotNull(TEXT("Test World is created"), World);
	if (!World)
	{
		return false;
	}

	TestNotNull(TEXT("Line batcher is registered"), World->LineBatcher.Get());
	TestNotNull(TEXT("Persistent line batcher is registered"), World->PersistentLineBatcher.Get());

	GSS_DrawDebugPoint(World, FVector::ZeroVector, 10.0f, FColor::White);
	TestEqual(TEXT("Point submits one point"), World->LineBatcher->BatchedPoints.Num(), 1);

	GSS_DrawDebugLine(World, FVector::ZeroVector, FVector::ForwardVector, FColor::Red);
	TestEqual(TEXT("Line submits one line"), World->LineBatcher->BatchedLines.Num(), 1);
	TestTrue(TEXT("Line has a non-zero GSS batch ID"), World->LineBatcher->BatchedLines[0].BatchID != ULineBatchComponent::INVALID_ID);

	GSS_FlushDebugDraw(World);
	GSS_DrawDebugBox(World, FVector::ZeroVector, FVector(10.0f), FColor::Green);
	TestEqual(TEXT("Box submits twelve lines"), World->LineBatcher->BatchedLines.Num(), 12);

	GSS_FlushDebugDraw(World);
	GSS_DrawDebugSphere(World, FVector::ZeroVector, 10.0f, 4, FColor::Blue);
	TestEqual(TEXT("Four-segment sphere submits 32 lines"), World->LineBatcher->BatchedLines.Num(), 32);

	GSS_FlushDebugDraw(World);
	GSS_DrawDebugCircle(World, FVector::ZeroVector, 10.0f, 4, FColor::Yellow, false, -1.0f, SDPG_World, 0.0f, FVector::YAxisVector, FVector::ZAxisVector, true);
	TestEqual(TEXT("Circle submits segments plus two axes"), World->LineBatcher->BatchedLines.Num(), 6);

	GSS_FlushDebugDraw(World);
	GSS_DrawDebugCapsule(World, FVector::ZeroVector, 20.0f, 5.0f, FQuat::Identity, FColor::Cyan);
	TestEqual(TEXT("Capsule submits 68 lines"), World->LineBatcher->BatchedLines.Num(), 68);

	GSS_FlushDebugDraw(World);
	GSS_DrawDebugDirectionalArrow(World, FVector::ZeroVector, FVector::ForwardVector, 4.0f, FColor::Magenta);
	TestEqual(TEXT("Arrow submits three lines"), World->LineBatcher->BatchedLines.Num(), 3);

	GSS_FlushDebugDraw(World);
	GSS_DrawDebugCoordinateSystem(World, FVector::ZeroVector, FRotator::ZeroRotator, 10.0f);
	TestEqual(TEXT("Coordinate system submits three lines"), World->LineBatcher->BatchedLines.Num(), 3);

	GSS_FlushDebugDraw(World);
	UGSS_DebugDrawBlueprintLibrary::GSS_DrawDebugPoint(World, FVector::ZeroVector, 10.0f, FLinearColor::White);
	TestEqual(TEXT("Blueprint wrapper submits through core path"), World->LineBatcher->BatchedPoints.Num(), 1);

	DestroyGSSDebugDrawTestWorld(World);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGSSDebugDrawRoutingAndFlushTest, "GSS.DebugDraw.RoutingAndFlush", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FGSSDebugDrawRoutingAndFlushTest::RunTest(const FString& Parameters)
{
	UWorld* World = CreateGSSDebugDrawTestWorld();
	TestNotNull(TEXT("Test World is created"), World);
	if (!World)
	{
		return false;
	}

	GSS_DrawDebugLine(World, FVector::ZeroVector, FVector::ForwardVector, FColor::White, true);
	TestEqual(TEXT("Permanent line uses persistent batcher"), World->PersistentLineBatcher->BatchedLines.Num(), 1);

	GSS_DrawDebugPoint(World, FVector::ZeroVector, 10.0f, FColor::White, false, 2.0f);
	TestEqual(TEXT("Timed point uses persistent batcher"), World->PersistentLineBatcher->BatchedPoints.Num(), 1);

	GSS_DrawDebugLine(World, FVector::ZeroVector, FVector::ForwardVector, FColor::White, false, -1.0f, SDPG_Foreground);
	TestEqual(TEXT("Foreground line uses foreground batcher"), World->ForegroundLineBatcher->BatchedLines.Num(), 1);

	World->PersistentLineBatcher->DrawLine(FVector::ZeroVector, FVector::UpVector, FLinearColor::White, SDPG_World, 0.0f, -1.0f, 1234);
	TestEqual(TEXT("Foreign line is present before flush"), World->PersistentLineBatcher->BatchedLines.Num(), 2);

	GSS_FlushDebugDraw(World);
	TestEqual(TEXT("Flush removes only GSS persistent lines"), World->PersistentLineBatcher->BatchedLines.Num(), 1);
	TestEqual(TEXT("Flush removes GSS foreground lines"), World->ForegroundLineBatcher->BatchedLines.Num(), 0);

	DestroyGSSDebugDrawTestWorld(World);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGSSDebugDrawValidationTest, "GSS.DebugDraw.Validation", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FGSSDebugDrawValidationTest::RunTest(const FString& Parameters)
{
	UWorld* World = CreateGSSDebugDrawTestWorld();
	TestNotNull(TEXT("Test World is created"), World);
	if (!World)
	{
		return false;
	}

	GSS_DrawDebugPoint(World, FVector::ZeroVector, 0.0f, FColor::White);
	GSS_DrawDebugSphere(World, FVector::ZeroVector, -1.0f, 12, FColor::White);
	GSS_DrawDebugCircle(World, FVector::ZeroVector, 10.0f, 12, FColor::White, false, -1.0f, SDPG_World, 0.0f, FVector::ZeroVector, FVector::ZAxisVector);
	GSS_DrawDebugDirectionalArrow(World, FVector::ZeroVector, FVector::ZeroVector, 10.0f, FColor::White);
	TestEqual(TEXT("Invalid geometry is ignored"), World->LineBatcher->BatchedLines.Num(), 0);
	TestEqual(TEXT("Invalid point is ignored"), World->LineBatcher->BatchedPoints.Num(), 0);

	const UGSS_DebugDrawSettings* Settings = GetDefault<UGSS_DebugDrawSettings>();
	const int32 SavedMaxTransientLines = Settings->MaxTransientLineSegments;
	const_cast<UGSS_DebugDrawSettings*>(Settings)->MaxTransientLineSegments = 1;
	GSS_DrawDebugBox(World, FVector::ZeroVector, FVector(10.0f), FColor::White);
	TestEqual(TEXT("Over-budget shape is rejected as a whole"), World->LineBatcher->BatchedLines.Num(), 0);
	const_cast<UGSS_DebugDrawSettings*>(Settings)->MaxTransientLineSegments = SavedMaxTransientLines;

	DestroyGSSDebugDrawTestWorld(World);
	return true;
}

#endif
