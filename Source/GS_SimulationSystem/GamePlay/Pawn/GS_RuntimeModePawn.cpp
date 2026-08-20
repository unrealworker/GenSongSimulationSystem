// Fill out your copyright notice in the Description page of Project Settings.

#include "GS_RuntimeModePawn.h"

#include "Camera/CameraComponent.h"
#include "Components/SphereComponent.h"
#include "Engine/DataTable.h"
#include "Engine/Engine.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/SpringArmComponent.h"
#include "InputCoreTypes.h"

namespace
{
	constexpr float RightMouseDragStartDistancePixels = 8.0f;
	constexpr float RuntimeRotationSpeedScale = 0.8f;
	constexpr float RuntimeZoomInterpSpeed = 10.0f;

	FVector2D RuntimeClosestPointOnSegment2D(const FVector2D& Point, const FVector2D& SegmentStart, const FVector2D& SegmentEnd)
	{
		const FVector2D Segment = SegmentEnd - SegmentStart;
		const float SegmentLengthSquared = Segment.SizeSquared();
		if (SegmentLengthSquared <= KINDA_SMALL_NUMBER)
		{
			return SegmentStart;
		}

		const float Alpha = FMath::Clamp(FVector2D::DotProduct(Point - SegmentStart, Segment) / SegmentLengthSquared, 0.0f, 1.0f);
		return SegmentStart + Segment * Alpha;
	}

	bool RuntimeIsPointInsideConvexPolygon2D(const FVector2D& Point, const TArray<FVector2D>& Polygon)
	{
		if (Polygon.Num() < 3)
		{
			return false;
		}

		float PreviousCross = 0.0f;
		for (int32 Index = 0; Index < Polygon.Num(); ++Index)
		{
			const FVector2D& A = Polygon[Index];
			const FVector2D& B = Polygon[(Index + 1) % Polygon.Num()];
			const FVector2D Edge = B - A;
			const FVector2D ToPoint = Point - A;
			const float Cross = Edge.X * ToPoint.Y - Edge.Y * ToPoint.X;

			if (FMath::IsNearlyZero(Cross))
			{
				continue;
			}

			if (!FMath::IsNearlyZero(PreviousCross) && FMath::Sign(Cross) != FMath::Sign(PreviousCross))
			{
				return false;
			}

			PreviousCross = Cross;
		}

		return true;
	}
}

AGS_RuntimeModePawn::AGS_RuntimeModePawn()
{
	SpringArm->TargetArmLength = RuntimeConfig.CurrentSpringArmLength;
	SpringArm->bDoCollisionTest = false;
	SpringArm->bEnableCameraLag = RuntimeConfig.bEnableSpringArmLag;
	SpringArm->CameraLagSpeed = 8.0f;
	SpringArm->bEnableCameraRotationLag = RuntimeConfig.bEnableSpringArmLag;
	SpringArm->CameraRotationLagSpeed = 8.0f;

	ConfigDataTable = nullptr;
	bEnableMouseControl = true;
	MoveMode = EGS_RuntimeModePawnMoveMode::AdaptiveSpeed;
	RotationSensitivity = 0.2f;
	PanSensitivity = 1.0f;
	ZoomSensitivity = 120.0f;

	TargetSpringArmLength = RuntimeConfig.CurrentSpringArmLength;
	LastMousePosition = FVector2D::ZeroVector;
	bHasLastMousePosition = false;
	bWasRightMouseDown = false;
	bIsRightMouseDragActive = false;
	RightMouseDownPosition = FVector2D::ZeroVector;
	bIsGrabPanning = false;
	GrabMousePosition = FVector2D::ZeroVector;
	GrabCameraLocation = FVector::ZeroVector;
	GrabCameraForward = FVector::ForwardVector;
	GrabCameraRight = FVector::RightVector;
	GrabCameraUp = FVector::UpVector;
	GrabPlaneOrigin = FVector::ZeroVector;
	GrabPlaneNormal = FVector::ForwardVector;
	GrabStartWorldPoint = FVector::ZeroVector;
	GrabPreviousWorldPoint = FVector::ZeroVector;
	GrabViewportSize = FVector2D(1920.0f, 1080.0f);
	GrabHalfHorizontalFOVRadians = FMath::DegreesToRadians(45.0f);
}

void AGS_RuntimeModePawn::BeginPlay()
{
	Super::BeginPlay();
	ApplyRuntimeConfigToComponents();
}

void AGS_RuntimeModePawn::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	if (!IsFlyToActive())
	{
		UpdateMouseControl(DeltaTime);
	}
}

bool AGS_RuntimeModePawn::ResetPawn(FName Name)
{
	if (!ConfigDataTable || Name.IsNone())
	{
		return false;
	}

	const FString ContextString = TEXT("GS Runtime Pawn Config");
	const FGS_RuntimeModePawnConfig* FoundConfig = ConfigDataTable->FindRow<FGS_RuntimeModePawnConfig>(Name, ContextString);
	if (!FoundConfig)
	{
		return false;
	}

	ApplyConfig(*FoundConfig);
	return true;
}

void AGS_RuntimeModePawn::ApplyConfig(const FGS_RuntimeModePawnConfig& InConfig)
{
	RuntimeConfig = InConfig;
	ClampRuntimeConfig();
	TargetSpringArmLength = RuntimeConfig.CurrentSpringArmLength;
	ApplyRuntimeConfigToComponents();
}

void AGS_RuntimeModePawn::SetView(const FVector& WorldLocation, float Pitch, float Yaw, float SpringArmLength)
{
	StopFlyTo();
	RuntimeConfig.CurrentWorldLocation = ClampLocationToMovementRange(WorldLocation);
	RuntimeConfig.CurrentPitch = FMath::Clamp(Pitch, FMath::Min(RuntimeConfig.MinPitch, RuntimeConfig.MaxPitch), FMath::Max(RuntimeConfig.MinPitch, RuntimeConfig.MaxPitch));
	RuntimeConfig.CurrentYaw = Yaw;
	RuntimeConfig.CurrentSpringArmLength = FMath::Clamp(
		SpringArmLength,
		FMath::Min(RuntimeConfig.MinSpringArmLength, RuntimeConfig.MaxSpringArmLength),
		FMath::Max(RuntimeConfig.MinSpringArmLength, RuntimeConfig.MaxSpringArmLength));
	TargetSpringArmLength = RuntimeConfig.CurrentSpringArmLength;
	ApplyRuntimeConfigToComponents();
}

void AGS_RuntimeModePawn::SetMoveMode(EGS_RuntimeModePawnMoveMode InMoveMode)
{
	if (MoveMode == InMoveMode)
	{
		return;
	}

	MoveMode = InMoveMode;
	bIsRightMouseDragActive = false;
	bIsGrabPanning = false;
	ApplyRuntimeConfigToComponents();
}

FGS_RuntimeModePawnConfig AGS_RuntimeModePawn::GetCurrentConfig() const
{
	return RuntimeConfig;
}

FVector AGS_RuntimeModePawn::ClampFlyToLocation(const FVector& InLocation) const
{
	return ClampLocationToMovementRange(InLocation);
}

float AGS_RuntimeModePawn::ClampFlyToPitch(float InPitch) const
{
	return FMath::Clamp(InPitch, FMath::Min(RuntimeConfig.MinPitch, RuntimeConfig.MaxPitch), FMath::Max(RuntimeConfig.MinPitch, RuntimeConfig.MaxPitch));
}

float AGS_RuntimeModePawn::ClampFlyToSpringArmLength(float InSpringArmLength) const
{
	return FMath::Clamp(
		InSpringArmLength,
		FMath::Min(RuntimeConfig.MinSpringArmLength, RuntimeConfig.MaxSpringArmLength),
		FMath::Max(RuntimeConfig.MinSpringArmLength, RuntimeConfig.MaxSpringArmLength));
}

FVector AGS_RuntimeModePawn::GetViewLocation() const
{
	return RuntimeConfig.CurrentWorldLocation;
}

float AGS_RuntimeModePawn::GetViewPitch() const
{
	return RuntimeConfig.CurrentPitch;
}

float AGS_RuntimeModePawn::GetViewYaw() const
{
	return RuntimeConfig.CurrentYaw;
}

float AGS_RuntimeModePawn::GetViewSpringArmLength() const
{
	return RuntimeConfig.CurrentSpringArmLength;
}

void AGS_RuntimeModePawn::ApplyViewState(const FVector& WorldLocation, float Pitch, float Yaw, float SpringArmLength)
{
	RuntimeConfig.CurrentWorldLocation = ClampLocationToMovementRange(WorldLocation);
	RuntimeConfig.CurrentPitch = ClampFlyToPitch(Pitch);
	RuntimeConfig.CurrentYaw = Yaw;
	RuntimeConfig.CurrentSpringArmLength = ClampFlyToSpringArmLength(SpringArmLength);
	TargetSpringArmLength = RuntimeConfig.CurrentSpringArmLength;
	ApplyRuntimeConfigToComponents();
}

bool AGS_RuntimeModePawn::ApplyCameraViewForSeamlessSwitch(const FVector& CameraWorldLocation, const FRotator& CameraWorldRotation, float SourceSpringArmLength)
{
	if (!SpringArm)
	{
		return false;
	}

	const float TargetPitch = ClampFlyToPitch(CameraWorldRotation.Pitch);
	const float TargetYaw = CameraWorldRotation.Yaw;
	const FRotator TargetViewRotation(TargetPitch, TargetYaw, 0.0f);
	const FVector FixedOffsetWorld = SpringArm->TargetOffset + FRotationMatrix(TargetViewRotation).TransformVector(SpringArm->SocketOffset);
	const FVector ViewBackward = FRotationMatrix(TargetViewRotation).TransformVector(FVector(-1.0f, 0.0f, 0.0f));
	const float CurrentPawnZ = RuntimeConfig.CurrentWorldLocation.Z;
	const float DeltaZPerArmLength = ViewBackward.Z;

	float DesiredSpringArmLength = SourceSpringArmLength;
	if (FMath::Abs(DeltaZPerArmLength) > KINDA_SMALL_NUMBER)
	{
		DesiredSpringArmLength = (CameraWorldLocation.Z - CurrentPawnZ - FixedOffsetWorld.Z) / DeltaZPerArmLength;
	}

	DesiredSpringArmLength = ClampFlyToSpringArmLength(DesiredSpringArmLength);
	FVector TargetPawnLocation = CameraWorldLocation - FixedOffsetWorld - ViewBackward * DesiredSpringArmLength;
	TargetPawnLocation.Z = CurrentPawnZ;
	ApplyViewState(TargetPawnLocation, TargetPitch, TargetYaw, DesiredSpringArmLength);
	ResetSpringArmLagStateForCurrentView();
	return true;
}

void AGS_RuntimeModePawn::UpdateMouseControl(float DeltaTime)
{
	if (!bEnableMouseControl)
	{
		bWasRightMouseDown = false;
		bIsRightMouseDragActive = false;
		return;
	}

	APlayerController* PlayerController = nullptr;
	if (!TryGetPlayerController(PlayerController))
	{
		bWasRightMouseDown = false;
		bIsRightMouseDragActive = false;
		return;
	}

	float MouseX = 0.0f;
	float MouseY = 0.0f;
	if (!PlayerController->GetMousePosition(MouseX, MouseY))
	{
		bHasLastMousePosition = false;
		bWasRightMouseDown = false;
		bIsRightMouseDragActive = false;
		return;
	}

	const FVector2D CurrentMousePosition(MouseX, MouseY);
	const FVector2D MouseDelta = bHasLastMousePosition ? CurrentMousePosition - LastMousePosition : FVector2D::ZeroVector;
	LastMousePosition = CurrentMousePosition;
	bHasLastMousePosition = true;

	const bool bLeftMouseDown = PlayerController->IsInputKeyDown(EKeys::LeftMouseButton);
	const bool bRightMouseDown = PlayerController->IsInputKeyDown(EKeys::RightMouseButton);
	if (bRightMouseDown && !bWasRightMouseDown)
	{
		RightMouseDownPosition = CurrentMousePosition;
		bIsRightMouseDragActive = false;
	}

	const bool bWasRightMouseDragActive = bIsRightMouseDragActive;
	if (bRightMouseDown && !bIsRightMouseDragActive)
	{
		bIsRightMouseDragActive = FVector2D::DistSquared(CurrentMousePosition, RightMouseDownPosition) >= FMath::Square(RightMouseDragStartDistancePixels);
	}

	if (bLeftMouseDown)
	{
		const float ScaledRotationSensitivity = RotationSensitivity * RuntimeRotationSpeedScale;
		RuntimeConfig.CurrentYaw += MouseDelta.X * ScaledRotationSensitivity;
		RuntimeConfig.CurrentPitch = FMath::Clamp(
			RuntimeConfig.CurrentPitch - MouseDelta.Y * ScaledRotationSensitivity,
			FMath::Min(RuntimeConfig.MinPitch, RuntimeConfig.MaxPitch),
			FMath::Max(RuntimeConfig.MinPitch, RuntimeConfig.MaxPitch));
	}

	if (bRightMouseDown && bIsRightMouseDragActive)
	{
		const FVector2D DragMouseDelta = bWasRightMouseDragActive ? MouseDelta : FVector2D::ZeroVector;
		if (MoveMode == EGS_RuntimeModePawnMoveMode::GrabScreen)
		{
			UpdateGrabScreenPan(PlayerController, true, CurrentMousePosition, DragMouseDelta);
		}
		else
		{
			UpdateAdaptiveSpeedPan(PlayerController, DragMouseDelta);
		}
	}
	else
	{
		if (!bRightMouseDown)
		{
			bIsRightMouseDragActive = false;
		}
		UpdateGrabScreenPan(PlayerController, false, CurrentMousePosition, FVector2D::ZeroVector);
	}

	const float WheelAxis = PlayerController->GetInputAnalogKeyState(EKeys::MouseWheelAxis);
	if (!FMath::IsNearlyZero(WheelAxis))
	{
		TargetSpringArmLength = FMath::Clamp(
			TargetSpringArmLength - WheelAxis * GetAdaptiveZoomSpeed(PlayerController),
			FMath::Min(RuntimeConfig.MinSpringArmLength, RuntimeConfig.MaxSpringArmLength),
			FMath::Max(RuntimeConfig.MinSpringArmLength, RuntimeConfig.MaxSpringArmLength));
	}

	UpdateSpringArmLengthInterpolation(DeltaTime);
	ApplyRuntimeConfigToComponents();
	bWasRightMouseDown = bRightMouseDown;
}

void AGS_RuntimeModePawn::UpdateSpringArmLengthInterpolation(float DeltaTime)
{
	TargetSpringArmLength = FMath::Clamp(
		TargetSpringArmLength,
		FMath::Min(RuntimeConfig.MinSpringArmLength, RuntimeConfig.MaxSpringArmLength),
		FMath::Max(RuntimeConfig.MinSpringArmLength, RuntimeConfig.MaxSpringArmLength));

	if (FMath::IsNearlyEqual(RuntimeConfig.CurrentSpringArmLength, TargetSpringArmLength, 0.1f))
	{
		RuntimeConfig.CurrentSpringArmLength = TargetSpringArmLength;
		return;
	}

	RuntimeConfig.CurrentSpringArmLength = FMath::FInterpTo(
		RuntimeConfig.CurrentSpringArmLength,
		TargetSpringArmLength,
		DeltaTime,
		RuntimeZoomInterpSpeed);
}

void AGS_RuntimeModePawn::UpdateAdaptiveSpeedPan(APlayerController* PlayerController, const FVector2D& MouseDelta)
{
	const FRotator YawRotation(0.0f, RuntimeConfig.CurrentYaw, 0.0f);
	const FVector Right = FRotationMatrix(YawRotation).GetUnitAxis(EAxis::Y);
	const FVector Forward = FRotationMatrix(YawRotation).GetUnitAxis(EAxis::X);
	const FVector WorldOffset = (-Right * MouseDelta.X + Forward * MouseDelta.Y) * PanSensitivity * GetAdaptiveMoveSpeed(PlayerController);
	RuntimeConfig.CurrentWorldLocation = ClampLocationToMovementRange(RuntimeConfig.CurrentWorldLocation + WorldOffset);
}

void AGS_RuntimeModePawn::UpdateGrabScreenPan(APlayerController* PlayerController, bool bRightMouseDown, const FVector2D& CurrentMousePosition, const FVector2D& MouseDelta)
{
	if (!bRightMouseDown)
	{
		if (bIsGrabPanning)
		{
			bIsGrabPanning = false;
			ApplyRuntimeConfigToComponents();
		}
		return;
	}

	if (!Camera)
	{
		return;
	}

	if (!bIsGrabPanning)
	{
		bIsGrabPanning = true;

		const float FocusDistance = GetCameraFocusDistance(PlayerController);
		GrabMousePosition = CurrentMousePosition;
		GrabCameraLocation = Camera->GetComponentLocation();
		const FRotator CameraRotation = Camera->GetComponentRotation();
		GrabCameraForward = FRotationMatrix(CameraRotation).GetUnitAxis(EAxis::X);
		GrabCameraRight = FRotationMatrix(CameraRotation).GetUnitAxis(EAxis::Y);
		GrabCameraUp = FRotationMatrix(CameraRotation).GetUnitAxis(EAxis::Z);
		GrabPlaneNormal = GrabCameraForward;
		if (!TryGetMouseGrabPoint(PlayerController, GrabMousePosition, GrabStartWorldPoint))
		{
			GrabStartWorldPoint = GrabCameraLocation + GrabCameraForward * FocusDistance;
		}
		GrabPlaneOrigin = GrabStartWorldPoint;
		GrabViewportSize = FVector2D::ZeroVector;
		if (GEngine && GEngine->GameViewport)
		{
			GEngine->GameViewport->GetViewportSize(GrabViewportSize);
		}
		if (GrabViewportSize.X <= 0.0f || GrabViewportSize.Y <= 0.0f)
		{
			GrabViewportSize = FVector2D(1920.0f, 1080.0f);
		}
		GrabHalfHorizontalFOVRadians = FMath::DegreesToRadians(FMath::Max(Camera->FieldOfView * 0.5f, 1.0f));
		if (!TryProjectScreenPointToGrabPlane(GrabMousePosition, GrabPreviousWorldPoint))
		{
			GrabPreviousWorldPoint = GrabStartWorldPoint;
		}
		return;
	}

	FVector CurrentWorldPoint = FVector::ZeroVector;
	if (TryProjectScreenPointToGrabPlane(CurrentMousePosition, CurrentWorldPoint))
	{
		FVector WorldOffset = GrabPreviousWorldPoint - CurrentWorldPoint;
		WorldOffset.Z = 0.0f;
		RuntimeConfig.CurrentWorldLocation = ClampLocationToMovementRange(RuntimeConfig.CurrentWorldLocation + WorldOffset);
		GrabPreviousWorldPoint = CurrentWorldPoint;
	}
}

bool AGS_RuntimeModePawn::TryGetMouseGrabPoint(APlayerController* PlayerController, const FVector2D& MousePosition, FVector& OutWorldLocation) const
{
	if (!IsValid(PlayerController) || !IsValid(GetWorld()))
	{
		return false;
	}

	FVector RayOrigin = FVector::ZeroVector;
	FVector RayDirection = FVector::ForwardVector;
	if (!PlayerController->DeprojectScreenPositionToWorld(MousePosition.X, MousePosition.Y, RayOrigin, RayDirection))
	{
		return false;
	}

	const float TraceDistance = FMath::Max(RuntimeConfig.MaxSpringArmLength * 2.0f, RuntimeConfig.CurrentSpringArmLength + 10000.0f);
	FHitResult HitResult;
	FCollisionQueryParams QueryParams(SCENE_QUERY_STAT(GSRuntimePawnMouseGrabTrace), true);
	QueryParams.AddIgnoredActor(this);
	if (!GetWorld()->LineTraceSingleByChannel(HitResult, RayOrigin, RayOrigin + RayDirection.GetSafeNormal() * TraceDistance, ECC_Visibility, QueryParams))
	{
		return false;
	}

	OutWorldLocation = HitResult.ImpactPoint;
	return true;
}

bool AGS_RuntimeModePawn::TryProjectScreenPointToGrabPlane(const FVector2D& ScreenPosition, FVector& OutWorldLocation) const
{
	if (GrabViewportSize.X <= 0.0f || GrabViewportSize.Y <= 0.0f)
	{
		return false;
	}

	const float NormalizedX = (ScreenPosition.X / GrabViewportSize.X - 0.5f) * 2.0f;
	const float NormalizedY = (0.5f - ScreenPosition.Y / GrabViewportSize.Y) * 2.0f;
	const float AspectRatio = GrabViewportSize.X / GrabViewportSize.Y;
	const float HalfVerticalFOVRadians = FMath::Atan(FMath::Tan(GrabHalfHorizontalFOVRadians) / AspectRatio);
	const FVector RayDirection = (
		GrabCameraForward
		+ GrabCameraRight * (NormalizedX * FMath::Tan(GrabHalfHorizontalFOVRadians))
		+ GrabCameraUp * (NormalizedY * FMath::Tan(HalfVerticalFOVRadians))
	).GetSafeNormal();

	const float Denominator = FVector::DotProduct(RayDirection, GrabPlaneNormal);
	if (FMath::Abs(Denominator) <= KINDA_SMALL_NUMBER)
	{
		return false;
	}

	const float T = FVector::DotProduct(GrabPlaneOrigin - GrabCameraLocation, GrabPlaneNormal) / Denominator;
	if (T < 0.0f)
	{
		return false;
	}

	OutWorldLocation = GrabCameraLocation + RayDirection * T;
	return true;
}

void AGS_RuntimeModePawn::ClampRuntimeConfig()
{
	const float SafeMinArmLength = FMath::Min(RuntimeConfig.MinSpringArmLength, RuntimeConfig.MaxSpringArmLength);
	const float SafeMaxArmLength = FMath::Max(RuntimeConfig.MinSpringArmLength, RuntimeConfig.MaxSpringArmLength);
	RuntimeConfig.MinSpringArmLength = SafeMinArmLength;
	RuntimeConfig.MaxSpringArmLength = SafeMaxArmLength;
	RuntimeConfig.CurrentSpringArmLength = FMath::Clamp(RuntimeConfig.CurrentSpringArmLength, SafeMinArmLength, SafeMaxArmLength);

	const float SafeMinPitch = FMath::Min(RuntimeConfig.MinPitch, RuntimeConfig.MaxPitch);
	const float SafeMaxPitch = FMath::Max(RuntimeConfig.MinPitch, RuntimeConfig.MaxPitch);
	RuntimeConfig.MinPitch = SafeMinPitch;
	RuntimeConfig.MaxPitch = SafeMaxPitch;
	RuntimeConfig.CurrentPitch = FMath::Clamp(RuntimeConfig.CurrentPitch, SafeMinPitch, SafeMaxPitch);

	const float SafeMinMoveSpeed = FMath::Min(RuntimeConfig.MinMoveSpeed, RuntimeConfig.MaxMoveSpeed);
	const float SafeMaxMoveSpeed = FMath::Max(RuntimeConfig.MinMoveSpeed, RuntimeConfig.MaxMoveSpeed);
	RuntimeConfig.MinMoveSpeed = FMath::Max(SafeMinMoveSpeed, 0.0f);
	RuntimeConfig.MaxMoveSpeed = FMath::Max(RuntimeConfig.MinMoveSpeed, SafeMaxMoveSpeed);
	RuntimeConfig.CurrentWorldLocation = ClampLocationToMovementRange(RuntimeConfig.CurrentWorldLocation);
}

float AGS_RuntimeModePawn::GetAdaptiveMoveSpeed(APlayerController* PlayerController) const
{
	const float FocusDistance = GetCameraFocusDistance(PlayerController);
	if (!Camera || FocusDistance <= KINDA_SMALL_NUMBER)
	{
		return RuntimeConfig.MinMoveSpeed;
	}

	FVector2D ViewportSize = FVector2D::ZeroVector;
	if (GEngine && GEngine->GameViewport)
	{
		GEngine->GameViewport->GetViewportSize(ViewportSize);
	}

	const float ViewportHeight = ViewportSize.Y > 0.0f ? ViewportSize.Y : 1080.0f;
	const float ViewportWidth = ViewportSize.X > 0.0f ? ViewportSize.X : 1920.0f;
	const float AspectRatio = ViewportWidth / ViewportHeight;
	const float HalfHorizontalFOVRadians = FMath::DegreesToRadians(FMath::Max(Camera->FieldOfView * 0.5f, 1.0f));
	const float HalfVerticalFOVRadians = FMath::Atan(FMath::Tan(HalfHorizontalFOVRadians) / AspectRatio);
	const float WorldUnitsPerPixel = (2.0f * FocusDistance * FMath::Tan(HalfVerticalFOVRadians)) / ViewportHeight;
	const float ScreenSpaceSpeed = WorldUnitsPerPixel;

	return FMath::Clamp(ScreenSpaceSpeed, RuntimeConfig.MinMoveSpeed, RuntimeConfig.MaxMoveSpeed);
}

float AGS_RuntimeModePawn::GetAdaptiveZoomSpeed(APlayerController* PlayerController) const
{
	const float FocusDistance = GetCameraFocusDistance(PlayerController);
	if (!Camera || FocusDistance <= KINDA_SMALL_NUMBER)
	{
		return ZoomSensitivity;
	}

	FVector2D ViewportSize = FVector2D::ZeroVector;
	if (GEngine && GEngine->GameViewport)
	{
		GEngine->GameViewport->GetViewportSize(ViewportSize);
	}

	const float ViewportHeight = ViewportSize.Y > 0.0f ? ViewportSize.Y : 1080.0f;
	const float ViewportWidth = ViewportSize.X > 0.0f ? ViewportSize.X : 1920.0f;
	const float AspectRatio = ViewportWidth / ViewportHeight;
	const float HalfHorizontalFOVRadians = FMath::DegreesToRadians(FMath::Max(Camera->FieldOfView * 0.5f, 1.0f));
	const float HalfVerticalFOVRadians = FMath::Atan(FMath::Tan(HalfHorizontalFOVRadians) / AspectRatio);
	const float WorldUnitsPerPixel = (2.0f * FocusDistance * FMath::Tan(HalfVerticalFOVRadians)) / ViewportHeight;

	return FMath::Max(WorldUnitsPerPixel * ZoomSensitivity, 1.0f);
}

float AGS_RuntimeModePawn::GetCameraFocusDistance(APlayerController* PlayerController) const
{
	if (!Camera)
	{
		return RuntimeConfig.CurrentSpringArmLength;
	}

	const FVector CameraLocation = Camera->GetComponentLocation();
	const FVector CameraForward = Camera->GetForwardVector();
	const float TraceDistance = FMath::Max(RuntimeConfig.MaxSpringArmLength * 2.0f, RuntimeConfig.CurrentSpringArmLength + 10000.0f);

	if (IsValid(PlayerController) && IsValid(GetWorld()))
	{
		FHitResult HitResult;
		FCollisionQueryParams QueryParams(SCENE_QUERY_STAT(GSRuntimePawnFocusDistanceTrace), true);
		QueryParams.AddIgnoredActor(this);
		if (GetWorld()->LineTraceSingleByChannel(HitResult, CameraLocation, CameraLocation + CameraForward * TraceDistance, ECC_Visibility, QueryParams))
		{
			return FMath::Max(HitResult.Distance, RuntimeConfig.MinSpringArmLength);
		}
	}

	const float PitchRadians = FMath::DegreesToRadians(FMath::Abs(RuntimeConfig.CurrentPitch));
	const float PitchFactor = FMath::Clamp(FMath::Sin(PitchRadians), 0.25f, 1.0f);
	return FMath::Max(RuntimeConfig.CurrentSpringArmLength * PitchFactor, RuntimeConfig.MinSpringArmLength);
}

FVector AGS_RuntimeModePawn::ClampLocationToMovementRange(const FVector& InLocation) const
{
	if (RuntimeConfig.MovementRangePoints.Num() < 4)
	{
		return InLocation;
	}

	TArray<FVector2D> PolygonPoints;
	PolygonPoints.Reserve(4);
	FVector2D Center = FVector2D::ZeroVector;
	for (int32 Index = 0; Index < 4; ++Index)
	{
		const FVector2D Point(RuntimeConfig.MovementRangePoints[Index].X, RuntimeConfig.MovementRangePoints[Index].Y);
		PolygonPoints.Add(Point);
		Center += Point;
	}
	Center /= 4.0f;

	PolygonPoints.Sort([Center](const FVector2D& A, const FVector2D& B)
	{
		return FMath::Atan2(A.Y - Center.Y, A.X - Center.X) < FMath::Atan2(B.Y - Center.Y, B.X - Center.X);
	});

	const FVector2D Location2D(InLocation.X, InLocation.Y);
	if (RuntimeIsPointInsideConvexPolygon2D(Location2D, PolygonPoints))
	{
		return InLocation;
	}

	FVector2D ClosestPoint = PolygonPoints[0];
	float ClosestDistanceSquared = TNumericLimits<float>::Max();
	for (int32 Index = 0; Index < PolygonPoints.Num(); ++Index)
	{
		const FVector2D Candidate = RuntimeClosestPointOnSegment2D(Location2D, PolygonPoints[Index], PolygonPoints[(Index + 1) % PolygonPoints.Num()]);
		const float DistanceSquared = FVector2D::DistSquared(Location2D, Candidate);
		if (DistanceSquared < ClosestDistanceSquared)
		{
			ClosestDistanceSquared = DistanceSquared;
			ClosestPoint = Candidate;
		}
	}

	return FVector(ClosestPoint.X, ClosestPoint.Y, InLocation.Z);
}

bool AGS_RuntimeModePawn::TryGetPlayerController(APlayerController*& OutPlayerController) const
{
	OutPlayerController = nullptr;

	UWorld* World = GetWorld();
	if (!IsValid(World))
	{
		return false;
	}

	OutPlayerController = World->GetFirstPlayerController();
	return IsValid(OutPlayerController);
}

void AGS_RuntimeModePawn::ApplyRuntimeConfigToComponents()
{
	ClampRuntimeConfig();
	SetActorLocation(RuntimeConfig.CurrentWorldLocation);
	SetActorRotation(FRotator(0.0f, RuntimeConfig.CurrentYaw, 0.0f));

	if (SpringArm)
	{
		SpringArm->TargetArmLength = RuntimeConfig.CurrentSpringArmLength;
		SpringArm->bDoCollisionTest = false;
		const bool bEnableSpringArmLag = RuntimeConfig.bEnableSpringArmLag && MoveMode != EGS_RuntimeModePawnMoveMode::GrabScreen && !bIsGrabPanning && !IsSpringArmLagDisabledForSeamlessSwitch();
		const bool bSpringArmLagChanged = SpringArm->bEnableCameraLag != bEnableSpringArmLag || SpringArm->bEnableCameraRotationLag != bEnableSpringArmLag;
		SpringArm->SetRelativeRotation(FRotator(RuntimeConfig.CurrentPitch, 0.0f, 0.0f));
		if (bSpringArmLagChanged)
		{
			ResetSpringArmLagState();
		}
		SpringArm->bEnableCameraLag = bEnableSpringArmLag;
		SpringArm->bEnableCameraRotationLag = bEnableSpringArmLag;
	}
}

void AGS_RuntimeModePawn::ResetSpringArmLagState()
{
	if (!SpringArm)
	{
		return;
	}

	const FVector ArmOrigin = SpringArm->GetComponentLocation() + SpringArm->TargetOffset;
	SpringArm->PreviousArmOrigin = ArmOrigin;
	SpringArm->PreviousDesiredLoc = ArmOrigin;
	SpringArm->PreviousDesiredRot = SpringArm->GetTargetRotation();
}
