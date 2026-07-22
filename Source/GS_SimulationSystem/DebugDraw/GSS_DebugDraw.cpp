#include "GSS_DebugDraw.h"

#include "GSS_DebugDrawSettings.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/LineBatchComponent.h"
#include "Containers/Ticker.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "Misc/Paths.h"
#include "SceneManagement.h"
#include "Stats/Stats.h"
#include "UnrealClient.h"

DEFINE_LOG_CATEGORY_STATIC(LogGSSDebugDraw, Log, All);

DECLARE_STATS_GROUP(TEXT("GSS Debug Draw"), STATGROUP_GSSDebugDraw, STATCAT_Advanced);
DECLARE_DWORD_ACCUMULATOR_STAT(TEXT("Submitted Lines"), STAT_GSSDebugDrawSubmittedLines, STATGROUP_GSSDebugDraw);
DECLARE_DWORD_ACCUMULATOR_STAT(TEXT("Submitted Points"), STAT_GSSDebugDrawSubmittedPoints, STATGROUP_GSSDebugDraw);
DECLARE_DWORD_ACCUMULATOR_STAT(TEXT("Rejected Calls"), STAT_GSSDebugDrawRejectedCalls, STATGROUP_GSSDebugDraw);
DECLARE_DWORD_ACCUMULATOR_STAT(TEXT("Rejected Primitives"), STAT_GSSDebugDrawRejectedPrimitives, STATGROUP_GSSDebugDraw);

namespace
{
	constexpr uint32 GSSDebugDrawBatchId = 0x47535344; // "GSSD"
	constexpr int32 BoxLineCount = 12;
	constexpr int32 CapsuleLineCount = 68;
	constexpr int32 ArrowLineCount = 3;
	constexpr int32 CoordinateSystemLineCount = 3;

	struct FGSSDebugDrawTarget
	{
		ULineBatchComponent* Batcher = nullptr;
		bool bUsesPersistentBudget = false;
		float LifeTime = 0.0f;
	};

	bool IsFinite(float Value)
	{
		return FMath::IsFinite(Value);
	}

	bool IsFinite(const FVector& Value)
	{
		return !Value.ContainsNaN();
	}

	bool IsFinite(const FQuat& Value)
	{
		return !Value.ContainsNaN();
	}

	bool IsFinite(const FRotator& Value)
	{
		return !Value.ContainsNaN();
	}

	bool IsValidDrawWorld(const UWorld* World)
	{
		if (!IsInGameThread())
		{
			ensureMsgf(false, TEXT("GSS debug draw functions may only be called from the game thread."));
			return false;
		}

		return IsValid(World)
			&& !World->bIsTearingDown
			&& !World->IsBeingCleanedUp()
			&& World->GetNetMode() != NM_DedicatedServer;
	}

	FGSSDebugDrawTarget ResolveTarget(const UWorld* World, bool bPersistentLines, float LifeTime, uint8 DepthPriority)
	{
		FGSSDebugDrawTarget Target;
		if (!IsValidDrawWorld(World) || !IsFinite(LifeTime))
		{
			return Target;
		}

		if (DepthPriority == SDPG_Foreground)
		{
			Target.Batcher = World->ForegroundLineBatcher;
		}
		else if (bPersistentLines || LifeTime > 0.0f)
		{
			Target.Batcher = World->PersistentLineBatcher;
			Target.bUsesPersistentBudget = true;
		}
		else
		{
			Target.Batcher = World->LineBatcher;
		}

		if (!IsValid(Target.Batcher) || !Target.Batcher->IsRegistered())
		{
			Target.Batcher = nullptr;
			return Target;
		}

		Target.LifeTime = bPersistentLines
			? -1.0f
			: (LifeTime > 0.0f ? LifeTime : Target.Batcher->DefaultLifeTime);
		return Target;
	}

	int32 GetLineCount(const ULineBatchComponent* Batcher)
	{
		return Batcher ? Batcher->BatchedLines.Num() : 0;
	}

	int32 GetPointCount(const ULineBatchComponent* Batcher)
	{
		return Batcher ? Batcher->BatchedPoints.Num() : 0;
	}

	bool HasBudget(const UWorld* World, const FGSSDebugDrawTarget& Target, int32 RequestedLines, int32 RequestedPoints)
	{
		const UGSS_DebugDrawSettings* Settings = GetDefault<UGSS_DebugDrawSettings>();
		if (!Settings || !Target.Batcher || RequestedLines < 0 || RequestedPoints < 0)
		{
			return false;
		}

		int64 CurrentLines = 0;
		int64 CurrentPoints = 0;
		int32 MaxLines = 0;
		int32 MaxPoints = 0;

		if (Target.bUsesPersistentBudget)
		{
			CurrentLines = GetLineCount(World->PersistentLineBatcher);
			CurrentPoints = GetPointCount(World->PersistentLineBatcher);
			MaxLines = FMath::Max(Settings->MaxPersistentLineSegments, 0);
			MaxPoints = FMath::Max(Settings->MaxPersistentPoints, 0);
		}
		else
		{
			CurrentLines = static_cast<int64>(GetLineCount(World->LineBatcher)) + GetLineCount(World->ForegroundLineBatcher);
			CurrentPoints = static_cast<int64>(GetPointCount(World->LineBatcher)) + GetPointCount(World->ForegroundLineBatcher);
			MaxLines = FMath::Max(Settings->MaxTransientLineSegments, 0);
			MaxPoints = FMath::Max(Settings->MaxTransientPoints, 0);
		}

		const bool bHasLineBudget = RequestedLines == 0 || CurrentLines + RequestedLines <= MaxLines;
		const bool bHasPointBudget = RequestedPoints == 0 || CurrentPoints + RequestedPoints <= MaxPoints;
		if (bHasLineBudget && bHasPointBudget)
		{
			return true;
		}

		INC_DWORD_STAT(STAT_GSSDebugDrawRejectedCalls);
		INC_DWORD_STAT_BY(STAT_GSSDebugDrawRejectedPrimitives, RequestedLines + RequestedPoints);
		return false;
	}

	int32 ClampSegments(int32 Segments)
	{
		const UGSS_DebugDrawSettings* Settings = GetDefault<UGSS_DebugDrawSettings>();
		const int32 MaxSegments = Settings ? FMath::Max(Settings->MaxSegmentsPerShape, 4) : 64;
		return FMath::Clamp(Segments, 4, MaxSegments);
	}

	FLinearColor ToLinearColor(const FColor& Color)
	{
		return Color.ReinterpretAsLinear();
	}

	void RecordSubmittedLines(int32 Count)
	{
		INC_DWORD_STAT_BY(STAT_GSSDebugDrawSubmittedLines, Count);
	}

	bool DrawSmokeTest(UWorld* World)
	{
		if (!IsValidDrawWorld(World))
		{
			return false;
		}

		const APlayerController* PlayerController = World->GetFirstPlayerController();
		const APlayerCameraManager* CameraManager = PlayerController ? PlayerController->PlayerCameraManager : nullptr;
		if (!IsValid(CameraManager))
		{
			return false;
		}

		const FVector CameraLocation = CameraManager->GetCameraLocation();
		const FRotator CameraRotation = CameraManager->GetCameraRotation();
		const FVector Forward = CameraRotation.Vector();
		const FVector Right = FRotationMatrix(CameraRotation).GetUnitAxis(EAxis::Y);
		const FVector Up = FRotationMatrix(CameraRotation).GetUnitAxis(EAxis::Z);
		const FVector Base = CameraLocation + Forward * 1200.0f;
		const auto Cell = [&Base, &Right, &Up](int32 Column, int32 Row)
		{
			return Base + Right * ((Column - 1.5f) * 240.0f) + Up * ((0.5f - Row) * 260.0f);
		};

		GSS_DrawDebugPoint(World, Cell(0, 0), 24.0f, FColor::White, true);
		GSS_DrawDebugLine(World, Cell(1, 0) - Right * 80.0f, Cell(1, 0) + Right * 80.0f, FColor::Cyan, true, -1.0f, SDPG_World, 4.0f);
		GSS_DrawDebugBox(World, Cell(2, 0), FVector(70.0f), CameraRotation.Quaternion(), FColor::Yellow, true, -1.0f, SDPG_World, 3.0f);
		GSS_DrawDebugSphere(World, Cell(3, 0), 80.0f, 12, FColor::Green, true, -1.0f, SDPG_World, 2.0f);
		GSS_DrawDebugCircle(World, Cell(0, 1), 80.0f, 24, FColor::Magenta, true, -1.0f, SDPG_World, 3.0f, Right, Up, true);
		GSS_DrawDebugCapsule(World, Cell(1, 1), 100.0f, 50.0f, FQuat::FindBetweenNormals(FVector::UpVector, Up), FColor::Orange, true, -1.0f, SDPG_World, 2.0f);
		GSS_DrawDebugDirectionalArrow(World, Cell(2, 1) - Right * 80.0f, Cell(2, 1) + Right * 80.0f, 64.0f, FColor::Red, true, -1.0f, SDPG_World, 4.0f);
		GSS_DrawDebugCoordinateSystem(World, Cell(3, 1), CameraRotation, 90.0f, true, -1.0f, SDPG_World, 3.0f);

		UE_LOG(LogGSSDebugDraw, Display, TEXT("Submitted all eight GSS Shipping debug draw smoke-test shapes."));
		return true;
	}

	TWeakObjectPtr<UWorld> SmokeTestWorld;
	FTSTicker::FDelegateHandle SmokeTestTickerHandle;
	int32 SmokeTestFramesUntilScreenshot = INDEX_NONE;

	UWorld* FindSmokeTestWorld()
	{
		if (UWorld* World = SmokeTestWorld.Get())
		{
			return World;
		}

		if (!GEngine)
		{
			return nullptr;
		}

		for (const FWorldContext& WorldContext : GEngine->GetWorldContexts())
		{
			if (WorldContext.WorldType == EWorldType::Game && IsValid(WorldContext.World()))
			{
				SmokeTestWorld = WorldContext.World();
				return WorldContext.World();
			}
		}

		return nullptr;
	}

	bool TickSmokeTest(float DeltaTime)
	{
		if (SmokeTestFramesUntilScreenshot == INDEX_NONE)
		{
			if (!DrawSmokeTest(FindSmokeTestWorld()))
			{
				return true;
			}

			SmokeTestFramesUntilScreenshot = 3;
			return true;
		}

		if (--SmokeTestFramesUntilScreenshot > 0)
		{
			return true;
		}

		const FString ScreenshotPath = FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("Screenshots/Windows/GSSDebugDrawShippingSmoke.png"));
		FScreenshotRequest::RequestScreenshot(ScreenshotPath, false, false);
		UE_LOG(LogGSSDebugDraw, Display, TEXT("Requested GSS Shipping smoke-test screenshot: %s"), *ScreenshotPath);
		SmokeTestTickerHandle.Reset();
		return false;
	}

	void RunSmokeTest(UWorld* World)
	{
		SmokeTestWorld = World;
		SmokeTestFramesUntilScreenshot = INDEX_NONE;
		if (SmokeTestTickerHandle.IsValid())
		{
			FTSTicker::GetCoreTicker().RemoveTicker(SmokeTestTickerHandle);
		}

		SmokeTestTickerHandle = FTSTicker::GetCoreTicker().AddTicker(
			TEXT("GSSDebugDrawShippingSmokeTest"),
			0.0f,
			[](float DeltaTime)
			{
				return TickSmokeTest(DeltaTime);
			});
	}

	void RunFlush(UWorld* World)
	{
		GSS_FlushDebugDraw(World);
	}

	FAutoConsoleCommandWithWorld GSSDebugDrawSmokeTestCommand(
		TEXT("GSS.DebugDraw.SmokeTest"),
		TEXT("Draws all supported GSS debug primitives permanently in front of the active player camera."),
		FConsoleCommandWithWorldDelegate::CreateStatic(&RunSmokeTest),
		ECVF_Default);

	FAutoConsoleCommandWithWorld GSSDebugDrawFlushCommand(
		TEXT("GSS.DebugDraw.Flush"),
		TEXT("Clears GSS-owned debug primitives from the current World."),
		FConsoleCommandWithWorldDelegate::CreateStatic(&RunFlush),
		ECVF_Default);
}

void GSS_DrawDebugPoint(const UWorld* InWorld, const FVector& Position, float Size, const FColor& PointColor, bool bPersistentLines, float LifeTime, uint8 DepthPriority)
{
	if (!IsFinite(Position) || !IsFinite(Size) || Size <= 0.0f)
	{
		return;
	}

	const FGSSDebugDrawTarget Target = ResolveTarget(InWorld, bPersistentLines, LifeTime, DepthPriority);
	if (!Target.Batcher || !HasBudget(InWorld, Target, 0, 1))
	{
		return;
	}

	Target.Batcher->DrawPoint(Position, ToLinearColor(PointColor), Size, DepthPriority, Target.LifeTime, GSSDebugDrawBatchId);
	INC_DWORD_STAT(STAT_GSSDebugDrawSubmittedPoints);
}

void GSS_DrawDebugLine(const UWorld* InWorld, const FVector& LineStart, const FVector& LineEnd, const FColor& Color, bool bPersistentLines, float LifeTime, uint8 DepthPriority, float Thickness)
{
	if (!IsFinite(LineStart) || !IsFinite(LineEnd) || !IsFinite(Thickness) || Thickness < 0.0f)
	{
		return;
	}

	const FGSSDebugDrawTarget Target = ResolveTarget(InWorld, bPersistentLines, LifeTime, DepthPriority);
	if (!Target.Batcher || !HasBudget(InWorld, Target, 1, 0))
	{
		return;
	}

	Target.Batcher->DrawLine(LineStart, LineEnd, ToLinearColor(Color), DepthPriority, Thickness, Target.LifeTime, GSSDebugDrawBatchId);
	RecordSubmittedLines(1);
}

void GSS_DrawDebugBox(const UWorld* InWorld, const FVector& Center, const FVector& Extent, const FColor& Color, bool bPersistentLines, float LifeTime, uint8 DepthPriority, float Thickness)
{
	GSS_DrawDebugBox(InWorld, Center, Extent, FQuat::Identity, Color, bPersistentLines, LifeTime, DepthPriority, Thickness);
}

void GSS_DrawDebugBox(const UWorld* InWorld, const FVector& Center, const FVector& Extent, const FQuat& Rotation, const FColor& Color, bool bPersistentLines, float LifeTime, uint8 DepthPriority, float Thickness)
{
	if (!IsFinite(Center) || !IsFinite(Extent) || Extent.IsNearlyZero() || !IsFinite(Rotation) || Rotation.SizeSquared() <= UE_SMALL_NUMBER || !IsFinite(Thickness) || Thickness < 0.0f)
	{
		return;
	}

	const FGSSDebugDrawTarget Target = ResolveTarget(InWorld, bPersistentLines, LifeTime, DepthPriority);
	if (!Target.Batcher || !HasBudget(InWorld, Target, BoxLineCount, 0))
	{
		return;
	}

	Target.Batcher->DrawBox(Center, Extent.GetAbs(), Rotation.GetNormalized(), ToLinearColor(Color), Target.LifeTime, DepthPriority, Thickness, GSSDebugDrawBatchId);
	RecordSubmittedLines(BoxLineCount);
}

void GSS_DrawDebugSphere(const UWorld* InWorld, const FVector& Center, float Radius, int32 Segments, const FColor& Color, bool bPersistentLines, float LifeTime, uint8 DepthPriority, float Thickness)
{
	if (!IsFinite(Center) || !IsFinite(Radius) || Radius <= 0.0f || !IsFinite(Thickness) || Thickness < 0.0f)
	{
		return;
	}

	const int32 ClampedSegments = ClampSegments(Segments);
	const int32 LineCount = 2 * ClampedSegments * ClampedSegments;
	const FGSSDebugDrawTarget Target = ResolveTarget(InWorld, bPersistentLines, LifeTime, DepthPriority);
	if (!Target.Batcher || !HasBudget(InWorld, Target, LineCount, 0))
	{
		return;
	}

	Target.Batcher->DrawSphere(Center, Radius, ClampedSegments, ToLinearColor(Color), Target.LifeTime, DepthPriority, Thickness, GSSDebugDrawBatchId);
	RecordSubmittedLines(LineCount);
}

void GSS_DrawDebugCircle(const UWorld* InWorld, FVector Center, float Radius, int32 Segments, const FColor& Color, bool bPersistentLines, float LifeTime, uint8 DepthPriority, float Thickness, FVector YAxis, FVector ZAxis, bool bDrawAxis)
{
	if (!IsFinite(Center) || !IsFinite(Radius) || Radius <= 0.0f || !IsFinite(Thickness) || Thickness < 0.0f || !IsFinite(YAxis) || !IsFinite(ZAxis) || YAxis.IsNearlyZero() || ZAxis.IsNearlyZero() || YAxis.Cross(ZAxis).IsNearlyZero())
	{
		return;
	}

	const int32 ClampedSegments = ClampSegments(Segments);
	const int32 LineCount = ClampedSegments + (bDrawAxis ? 2 : 0);
	const FGSSDebugDrawTarget Target = ResolveTarget(InWorld, bPersistentLines, LifeTime, DepthPriority);
	if (!Target.Batcher || !HasBudget(InWorld, Target, LineCount, 0))
	{
		return;
	}

	TArray<FBatchedLine, TInlineAllocator<66>> Lines;
	Lines.Reserve(LineCount);
	const FLinearColor LinearColor = ToLinearColor(Color);
	const float AngleStep = 2.0f * UE_PI / static_cast<float>(ClampedSegments);
	float Angle = 0.0f;
	for (int32 SegmentIndex = 0; SegmentIndex < ClampedSegments; ++SegmentIndex)
	{
		const FVector Vertex1 = Center + Radius * (YAxis * FMath::Cos(Angle) + ZAxis * FMath::Sin(Angle));
		Angle += AngleStep;
		const FVector Vertex2 = Center + Radius * (YAxis * FMath::Cos(Angle) + ZAxis * FMath::Sin(Angle));
		Lines.Emplace(Vertex1, Vertex2, LinearColor, Target.LifeTime, Thickness, DepthPriority, GSSDebugDrawBatchId);
	}

	if (bDrawAxis)
	{
		Lines.Emplace(Center - Radius * YAxis, Center + Radius * YAxis, LinearColor, Target.LifeTime, Thickness, DepthPriority, GSSDebugDrawBatchId);
		Lines.Emplace(Center - Radius * ZAxis, Center + Radius * ZAxis, LinearColor, Target.LifeTime, Thickness, DepthPriority, GSSDebugDrawBatchId);
	}

	Target.Batcher->DrawLines(MakeArrayView(Lines));
	RecordSubmittedLines(LineCount);
}

void GSS_DrawDebugCapsule(const UWorld* InWorld, const FVector& Center, float HalfHeight, float Radius, const FQuat& Rotation, const FColor& Color, bool bPersistentLines, float LifeTime, uint8 DepthPriority, float Thickness)
{
	if (!IsFinite(Center) || !IsFinite(HalfHeight) || HalfHeight <= 0.0f || !IsFinite(Radius) || Radius <= 0.0f || !IsFinite(Rotation) || Rotation.SizeSquared() <= UE_SMALL_NUMBER || !IsFinite(Thickness) || Thickness < 0.0f)
	{
		return;
	}

	const FGSSDebugDrawTarget Target = ResolveTarget(InWorld, bPersistentLines, LifeTime, DepthPriority);
	if (!Target.Batcher || !HasBudget(InWorld, Target, CapsuleLineCount, 0))
	{
		return;
	}

	Target.Batcher->DrawCapsule(Center, HalfHeight, Radius, Rotation.GetNormalized(), ToLinearColor(Color), Target.LifeTime, DepthPriority, Thickness, GSSDebugDrawBatchId);
	RecordSubmittedLines(CapsuleLineCount);
}

void GSS_DrawDebugDirectionalArrow(const UWorld* InWorld, const FVector& LineStart, const FVector& LineEnd, float ArrowSize, const FColor& Color, bool bPersistentLines, float LifeTime, uint8 DepthPriority, float Thickness)
{
	if (!IsFinite(LineStart) || !IsFinite(LineEnd) || LineStart.Equals(LineEnd) || !IsFinite(ArrowSize) || ArrowSize <= 0.0f || !IsFinite(Thickness) || Thickness < 0.0f)
	{
		return;
	}

	const FGSSDebugDrawTarget Target = ResolveTarget(InWorld, bPersistentLines, LifeTime, DepthPriority);
	if (!Target.Batcher || !HasBudget(InWorld, Target, ArrowLineCount, 0))
	{
		return;
	}

	Target.Batcher->DrawDirectionalArrow(LineStart, LineEnd, ArrowSize, ToLinearColor(Color), Target.LifeTime, DepthPriority, Thickness, GSSDebugDrawBatchId);
	RecordSubmittedLines(ArrowLineCount);
}

void GSS_DrawDebugCoordinateSystem(const UWorld* InWorld, const FVector& AxisLoc, const FRotator& AxisRot, float Scale, bool bPersistentLines, float LifeTime, uint8 DepthPriority, float Thickness)
{
	if (!IsFinite(AxisLoc) || !IsFinite(AxisRot) || !IsFinite(Scale) || Scale <= 0.0f || !IsFinite(Thickness) || Thickness < 0.0f)
	{
		return;
	}

	const FGSSDebugDrawTarget Target = ResolveTarget(InWorld, bPersistentLines, LifeTime, DepthPriority);
	if (!Target.Batcher || !HasBudget(InWorld, Target, CoordinateSystemLineCount, 0))
	{
		return;
	}

	const FRotationMatrix RotationMatrix(AxisRot);
	TArray<FBatchedLine, TInlineAllocator<CoordinateSystemLineCount>> Lines;
	Lines.Emplace(AxisLoc, AxisLoc + RotationMatrix.GetScaledAxis(EAxis::X) * Scale, FLinearColor::Red, Target.LifeTime, Thickness, DepthPriority, GSSDebugDrawBatchId);
	Lines.Emplace(AxisLoc, AxisLoc + RotationMatrix.GetScaledAxis(EAxis::Y) * Scale, FLinearColor::Green, Target.LifeTime, Thickness, DepthPriority, GSSDebugDrawBatchId);
	Lines.Emplace(AxisLoc, AxisLoc + RotationMatrix.GetScaledAxis(EAxis::Z) * Scale, FLinearColor::Blue, Target.LifeTime, Thickness, DepthPriority, GSSDebugDrawBatchId);
	Target.Batcher->DrawLines(MakeArrayView(Lines));
	RecordSubmittedLines(CoordinateSystemLineCount);
}

void GSS_FlushDebugDraw(const UWorld* InWorld)
{
	if (!IsValidDrawWorld(InWorld))
	{
		return;
	}

	if (ULineBatchComponent* LineBatcher = InWorld->LineBatcher)
	{
		LineBatcher->ClearBatch(GSSDebugDrawBatchId);
	}
	if (ULineBatchComponent* PersistentLineBatcher = InWorld->PersistentLineBatcher)
	{
		PersistentLineBatcher->ClearBatch(GSSDebugDrawBatchId);
	}
	if (ULineBatchComponent* ForegroundLineBatcher = InWorld->ForegroundLineBatcher)
	{
		ForegroundLineBatcher->ClearBatch(GSSDebugDrawBatchId);
	}
}
