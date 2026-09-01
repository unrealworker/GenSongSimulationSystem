// Fill out your copyright notice in the Description page of Project Settings.

#include "GS_2DEditorModePawn.h"

#include "Camera/CameraComponent.h"
#include "Components/SphereComponent.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/SpringArmComponent.h"
#include "InputCoreTypes.h"

namespace
{
	FVector2D ClosestPointOnSegment2D(const FVector2D& Point, const FVector2D& SegmentStart, const FVector2D& SegmentEnd)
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

	bool IsPointInsideConvexPolygon2D(const FVector2D& Point, const TArray<FVector2D>& Polygon)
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

AGS_2DEditorModePawn::AGS_2DEditorModePawn()
{
	if (SpringArm)
	{
		SpringArm->TargetArmLength = Editor2DConfig.CameraHeight;
		SpringArm->bDoCollisionTest = false;
		SpringArm->bEnableCameraLag = false;
		SpringArm->bEnableCameraRotationLag = false;
		SpringArm->SetRelativeRotation(FRotator(-90.0f, 0.0f, 0.0f));
	}

	if (Camera)
	{
		Camera->ProjectionMode = ECameraProjectionMode::Orthographic;
		Camera->OrthoWidth = Editor2DConfig.CurrentOrthoWidth;
		Camera->bConstrainAspectRatio = false;
	}

	TargetOrthoWidth = Editor2DConfig.CurrentOrthoWidth;
	LastMousePosition = FVector2D::ZeroVector;
	bHasLastMousePosition = false;
}

void AGS_2DEditorModePawn::BeginPlay()
{
	Super::BeginPlay();
	Editor2DConfig.CurrentYaw = GetYawForTopViewDirection(Editor2DConfig.CurrentScreenUpDirection);
	TargetOrthoWidth = Editor2DConfig.CurrentOrthoWidth;
	ApplyConfigToComponents();
}

void AGS_2DEditorModePawn::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	if (!IsFlyToActive())
	{
		UpdateMouseControl(DeltaTime);
		UpdateOrthoWidthInterpolation(DeltaTime);
		ApplyConfigToComponents();
	}
}

bool AGS_2DEditorModePawn::FocusActors(const TArray<AActor*>& Actors, float ScreenRatio, float InterpSpeed, bool bForceTopDownView, bool bUseCustomYaw, EGSFocusYawDirection CustomYaw)
{
	const EGSFocusYawDirection FocusDirection = bUseCustomYaw ? CustomYaw : Editor2DConfig.CurrentScreenUpDirection;
	FVector TargetLocation = FVector::ZeroVector;
	float TargetWidth = 0.0f;
	if (!TryCalculateFocusTarget(Actors, ScreenRatio, FocusDirection, TargetLocation, TargetWidth))
	{
		return false;
	}

	SetTopViewDirectionInternal(FocusDirection, false);
	TargetOrthoWidth = TargetWidth;
	FlyTo(TargetLocation, -90.0f, GetYawForTopViewDirection(FocusDirection), TargetWidth, InterpSpeed);
	return true;
}

void AGS_2DEditorModePawn::ApplyConfig(const FGS_2DEditorModePawnConfig& InConfig)
{
	Editor2DConfig = InConfig;
	SetTopViewDirectionInternal(Editor2DConfig.CurrentScreenUpDirection, true);
	ClampEditor2DConfig();
	TargetOrthoWidth = Editor2DConfig.CurrentOrthoWidth;
	ApplyConfigToComponents();
}

FGS_2DEditorModePawnConfig AGS_2DEditorModePawn::GetCurrentConfig() const
{
	return Editor2DConfig;
}

void AGS_2DEditorModePawn::SetView(const FVector& WorldLocation, EGSFocusYawDirection ScreenUpDirection, float OrthoWidth)
{
	StopFlyTo();
	SetTopViewDirectionInternal(ScreenUpDirection, true);
	Editor2DConfig.CurrentWorldLocation = ClampLocationToMovementRange(WorldLocation);
	Editor2DConfig.CurrentOrthoWidth = ClampFlyToSpringArmLength(OrthoWidth);
	TargetOrthoWidth = Editor2DConfig.CurrentOrthoWidth;
	ApplyConfigToComponents();
}

void AGS_2DEditorModePawn::SetTopViewDirection(EGSFocusYawDirection ScreenUpDirection, float InterpSpeed)
{
	SetTopViewDirectionInternal(ScreenUpDirection, false);
	const float TargetYaw = GetYawForTopViewDirection(ScreenUpDirection);
	if (InterpSpeed > KINDA_SMALL_NUMBER)
	{
		FlyTo(Editor2DConfig.CurrentWorldLocation, -90.0f, TargetYaw, Editor2DConfig.CurrentOrthoWidth, InterpSpeed);
	}
	else
	{
		Editor2DConfig.CurrentYaw = TargetYaw;
		StopFlyTo();
		ApplyConfigToComponents();
	}
}

void AGS_2DEditorModePawn::SetOrthoWidth(float OrthoWidth)
{
	TargetOrthoWidth = ClampFlyToSpringArmLength(OrthoWidth);
}

void AGS_2DEditorModePawn::FocusActorsInView(const TArray<AActor*>& Actors, float ScreenRatio, bool bUseCustomDirection, EGSFocusYawDirection ScreenUpDirection)
{
	const EGSFocusYawDirection FocusDirection = bUseCustomDirection ? ScreenUpDirection : Editor2DConfig.CurrentScreenUpDirection;
	FVector TargetLocation = FVector::ZeroVector;
	float TargetWidth = 0.0f;
	if (!TryCalculateFocusTarget(Actors, ScreenRatio, FocusDirection, TargetLocation, TargetWidth))
	{
		return;
	}

	StopFlyTo();
	SetTopViewDirectionInternal(FocusDirection, true);
	Editor2DConfig.CurrentWorldLocation = ClampLocationToMovementRange(TargetLocation);
	Editor2DConfig.CurrentOrthoWidth = TargetWidth;
	TargetOrthoWidth = TargetWidth;
	ApplyConfigToComponents();
}

void AGS_2DEditorModePawn::FocusActorsInViewSmooth(const TArray<AActor*>& Actors, float ScreenRatio, float InterpSpeed, bool bUseCustomDirection, EGSFocusYawDirection ScreenUpDirection)
{
	FocusActors(Actors, ScreenRatio, InterpSpeed, true, bUseCustomDirection, ScreenUpDirection);
}

float AGS_2DEditorModePawn::GetYawForTopViewDirection(EGSFocusYawDirection ScreenUpDirection)
{
	switch (ScreenUpDirection)
	{
	case EGSFocusYawDirection::Y:
		return 90.0f;

	case EGSFocusYawDirection::NegativeX:
		return 180.0f;

	case EGSFocusYawDirection::NegativeY:
		return -90.0f;

	case EGSFocusYawDirection::X:
	default:
		return 0.0f;
	}
}

bool AGS_2DEditorModePawn::SetSceneShadowsEnabled(bool bEnabled)
{
	if (!GEngine || !GEngine->GameViewport)
	{
		return false;
	}

	FEngineShowFlags& ShowFlags = GEngine->GameViewport->EngineShowFlags;
	ShowFlags.SetDynamicShadows(bEnabled);
	ShowFlags.SetContactShadows(bEnabled);
	ShowFlags.SetCapsuleShadows(bEnabled);
	ShowFlags.SetRayTracedDistanceFieldShadows(bEnabled);
	return true;
}

bool AGS_2DEditorModePawn::AreSceneShadowsEnabled() const
{
	if (!GEngine || !GEngine->GameViewport)
	{
		return true;
	}

	const FEngineShowFlags& ShowFlags = GEngine->GameViewport->EngineShowFlags;
	return ShowFlags.DynamicShadows &&
		ShowFlags.ContactShadows &&
		ShowFlags.CapsuleShadows &&
		ShowFlags.RayTracedDistanceFieldShadows;
}

bool AGS_2DEditorModePawn::GetMouseRay(FVector& OutRayOrigin, FVector& OutRayDirection) const
{
	OutRayOrigin = FVector::ZeroVector;
	OutRayDirection = FVector::DownVector;

	if (!Camera)
	{
		return false;
	}

	APlayerController* PlayerController = nullptr;
	if (!TryGetPlayerController(PlayerController))
	{
		return false;
	}

	float MouseX = 0.0f;
	float MouseY = 0.0f;
	if (!PlayerController->GetMousePosition(MouseX, MouseY))
	{
		return false;
	}

	FVector2D ViewportSize = FVector2D::ZeroVector;
	if (GEngine && GEngine->GameViewport)
	{
		GEngine->GameViewport->GetViewportSize(ViewportSize);
	}

	if (ViewportSize.X <= KINDA_SMALL_NUMBER || ViewportSize.Y <= KINDA_SMALL_NUMBER)
	{
		return false;
	}

	const float AspectRatio = ViewportSize.X / ViewportSize.Y;
	if (AspectRatio <= KINDA_SMALL_NUMBER)
	{
		return false;
	}

	const float OrthoWidth = FMath::Max(Camera->OrthoWidth, KINDA_SMALL_NUMBER);
	const float OrthoHeight = OrthoWidth / AspectRatio;
	const FVector2D ViewportCenter = ViewportSize * 0.5f;
	const FVector2D MouseOffset(MouseX - ViewportCenter.X, ViewportCenter.Y - MouseY);

	// Camera->GetUpVector() is the world direction shown at the top of the screen.
	OutRayOrigin = Camera->GetComponentLocation()
		+ Camera->GetRightVector() * (MouseOffset.X / ViewportSize.X * OrthoWidth)
		+ Camera->GetUpVector() * (MouseOffset.Y / ViewportSize.Y * OrthoHeight);
	OutRayDirection = FVector::DownVector;
	return true;
}

FVector AGS_2DEditorModePawn::ClampFlyToLocation(const FVector& InLocation) const
{
	return ClampLocationToMovementRange(InLocation);
}

float AGS_2DEditorModePawn::ClampFlyToPitch(float InPitch) const
{
	return -90.0f;
}

float AGS_2DEditorModePawn::ClampFlyToSpringArmLength(float InSpringArmLength) const
{
	const float SafeMinWidth = FMath::Min(Editor2DConfig.MinOrthoWidth, Editor2DConfig.MaxOrthoWidth);
	const float SafeMaxWidth = FMath::Max(Editor2DConfig.MinOrthoWidth, Editor2DConfig.MaxOrthoWidth);
	return FMath::Clamp(InSpringArmLength, FMath::Max(SafeMinWidth, 1.0f), FMath::Max(SafeMaxWidth, 1.0f));
}

FVector AGS_2DEditorModePawn::GetViewLocation() const
{
	return Editor2DConfig.CurrentWorldLocation;
}

float AGS_2DEditorModePawn::GetViewPitch() const
{
	return -90.0f;
}

float AGS_2DEditorModePawn::GetViewYaw() const
{
	return Editor2DConfig.CurrentYaw;
}

float AGS_2DEditorModePawn::GetViewSpringArmLength() const
{
	return Editor2DConfig.CurrentOrthoWidth;
}

void AGS_2DEditorModePawn::ApplyViewState(const FVector& WorldLocation, float Pitch, float Yaw, float SpringArmLength)
{
	Editor2DConfig.CurrentWorldLocation = ClampLocationToMovementRange(WorldLocation);
	Editor2DConfig.CurrentYaw = FMath::UnwindDegrees(Yaw);
	Editor2DConfig.CurrentOrthoWidth = ClampFlyToSpringArmLength(SpringArmLength);
	TargetOrthoWidth = Editor2DConfig.CurrentOrthoWidth;
	ApplyConfigToComponents();
}

bool AGS_2DEditorModePawn::ApplyCameraViewForSeamlessSwitch(const FVector& CameraWorldLocation, const FRotator& CameraWorldRotation, float SourceSpringArmLength)
{
	const FVector CameraForward = CameraWorldRotation.Vector().GetSafeNormal();
	const float TargetZ = Editor2DConfig.CurrentWorldLocation.Z;
	FVector TargetLocation = CameraWorldLocation;
	if (FMath::Abs(CameraForward.Z) > KINDA_SMALL_NUMBER)
	{
		const float DistanceToTargetPlane = (TargetZ - CameraWorldLocation.Z) / CameraForward.Z;
		TargetLocation = CameraWorldLocation + CameraForward * DistanceToTargetPlane;
	}
	TargetLocation.Z = TargetZ;

	StopFlyTo();
	Editor2DConfig.CurrentWorldLocation = ClampLocationToMovementRange(TargetLocation);
	Editor2DConfig.CurrentYaw = FMath::UnwindDegrees(CameraWorldRotation.Yaw);
	Editor2DConfig.CurrentOrthoWidth = ClampFlyToSpringArmLength(SourceSpringArmLength);
	TargetOrthoWidth = Editor2DConfig.CurrentOrthoWidth;
	ApplyConfigToComponents();
	ResetSpringArmLagStateForCurrentView();
	return true;
}

void AGS_2DEditorModePawn::UpdateMouseControl(float DeltaTime)
{
	if (!Editor2DConfig.bEnableMouseControl)
	{
		bHasLastMousePosition = false;
		return;
	}

	APlayerController* PlayerController = nullptr;
	if (!TryGetPlayerController(PlayerController))
	{
		bHasLastMousePosition = false;
		return;
	}

	float MouseX = 0.0f;
	float MouseY = 0.0f;
	if (!PlayerController->GetMousePosition(MouseX, MouseY))
	{
		bHasLastMousePosition = false;
		return;
	}

	const FVector2D CurrentMousePosition(MouseX, MouseY);
	const FVector2D MouseDelta = bHasLastMousePosition ? CurrentMousePosition - LastMousePosition : FVector2D::ZeroVector;
	LastMousePosition = CurrentMousePosition;
	bHasLastMousePosition = true;

	if (PlayerController->IsInputKeyDown(EKeys::RightMouseButton) && !MouseDelta.IsNearlyZero())
	{
		FVector2D ViewportSize = FVector2D::ZeroVector;
		if (GEngine && GEngine->GameViewport)
		{
			GEngine->GameViewport->GetViewportSize(ViewportSize);
		}

		const float ViewportWidth = ViewportSize.X > 0.0f ? ViewportSize.X : 1920.0f;
		const float WorldUnitsPerPixel = Editor2DConfig.CurrentOrthoWidth / ViewportWidth;
		const FRotator YawRotation(0.0f, Editor2DConfig.CurrentYaw, 0.0f);
		const FVector ScreenUp = FRotationMatrix(YawRotation).GetUnitAxis(EAxis::X);
		const FVector ScreenRight = FRotationMatrix(YawRotation).GetUnitAxis(EAxis::Y);
		const float PanSign = Editor2DConfig.bInvertPan ? -1.0f : 1.0f;
		FVector WorldOffset = (-ScreenRight * MouseDelta.X + ScreenUp * MouseDelta.Y) * WorldUnitsPerPixel * Editor2DConfig.PanSensitivity * PanSign;
		WorldOffset.Z = 0.0f;
		Editor2DConfig.CurrentWorldLocation = ClampLocationToMovementRange(Editor2DConfig.CurrentWorldLocation + WorldOffset);
	}

	const float WheelAxis = PlayerController->GetInputAnalogKeyState(EKeys::MouseWheelAxis);
	if (!FMath::IsNearlyZero(WheelAxis))
	{
		const float ZoomFactor = FMath::Max(0.01f, 1.0f - WheelAxis * Editor2DConfig.ZoomSensitivity);
		TargetOrthoWidth = ClampFlyToSpringArmLength(TargetOrthoWidth * ZoomFactor);
	}
}

void AGS_2DEditorModePawn::UpdateOrthoWidthInterpolation(float DeltaTime)
{
	TargetOrthoWidth = ClampFlyToSpringArmLength(TargetOrthoWidth);
	if (Editor2DConfig.ZoomInterpSpeed <= KINDA_SMALL_NUMBER ||
		FMath::IsNearlyEqual(Editor2DConfig.CurrentOrthoWidth, TargetOrthoWidth, 0.1f))
	{
		Editor2DConfig.CurrentOrthoWidth = TargetOrthoWidth;
		return;
	}

	Editor2DConfig.CurrentOrthoWidth = FMath::FInterpTo(
		Editor2DConfig.CurrentOrthoWidth,
		TargetOrthoWidth,
		DeltaTime,
		Editor2DConfig.ZoomInterpSpeed);
}

void AGS_2DEditorModePawn::ApplyConfigToComponents()
{
	ClampEditor2DConfig();
	SetActorLocation(Editor2DConfig.CurrentWorldLocation);
	SetActorRotation(FRotator(0.0f, Editor2DConfig.CurrentYaw, 0.0f));

	if (SpringArm)
	{
		SpringArm->TargetArmLength = Editor2DConfig.CameraHeight;
		SpringArm->bDoCollisionTest = false;
		SpringArm->bEnableCameraLag = false;
		SpringArm->bEnableCameraRotationLag = false;
		SpringArm->SetRelativeRotation(FRotator(-90.0f, 0.0f, 0.0f));
	}

	if (Camera)
	{
		Camera->ProjectionMode = ECameraProjectionMode::Orthographic;
		Camera->OrthoWidth = Editor2DConfig.CurrentOrthoWidth;
		Camera->bConstrainAspectRatio = false;
	}
}

void AGS_2DEditorModePawn::ClampEditor2DConfig()
{
	const float SafeMinWidth = FMath::Max(1.0f, FMath::Min(Editor2DConfig.MinOrthoWidth, Editor2DConfig.MaxOrthoWidth));
	const float SafeMaxWidth = FMath::Max(SafeMinWidth, FMath::Max(Editor2DConfig.MinOrthoWidth, Editor2DConfig.MaxOrthoWidth));
	Editor2DConfig.MinOrthoWidth = SafeMinWidth;
	Editor2DConfig.MaxOrthoWidth = SafeMaxWidth;
	Editor2DConfig.CurrentOrthoWidth = FMath::Clamp(Editor2DConfig.CurrentOrthoWidth, SafeMinWidth, SafeMaxWidth);
	Editor2DConfig.CameraHeight = FMath::Max(Editor2DConfig.CameraHeight, 1.0f);
	Editor2DConfig.PanSensitivity = FMath::Max(Editor2DConfig.PanSensitivity, 0.0f);
	Editor2DConfig.ZoomSensitivity = FMath::Max(Editor2DConfig.ZoomSensitivity, 0.0f);
	Editor2DConfig.ZoomInterpSpeed = FMath::Max(Editor2DConfig.ZoomInterpSpeed, 0.0f);
	Editor2DConfig.DefaultFocusScreenRatio = FMath::Clamp(Editor2DConfig.DefaultFocusScreenRatio, 0.1f, 1.0f);
	Editor2DConfig.CurrentWorldLocation = ClampLocationToMovementRange(Editor2DConfig.CurrentWorldLocation);
}

FVector AGS_2DEditorModePawn::ClampLocationToMovementRange(const FVector& InLocation) const
{
	FVector ClampedLocation = InLocation;
	if (Editor2DConfig.bClampMovementToBox)
	{
		const FVector MinBounds(
			FMath::Min(Editor2DConfig.MovementMin.X, Editor2DConfig.MovementMax.X),
			FMath::Min(Editor2DConfig.MovementMin.Y, Editor2DConfig.MovementMax.Y),
			FMath::Min(Editor2DConfig.MovementMin.Z, Editor2DConfig.MovementMax.Z));
		const FVector MaxBounds(
			FMath::Max(Editor2DConfig.MovementMin.X, Editor2DConfig.MovementMax.X),
			FMath::Max(Editor2DConfig.MovementMin.Y, Editor2DConfig.MovementMax.Y),
			FMath::Max(Editor2DConfig.MovementMin.Z, Editor2DConfig.MovementMax.Z));
		ClampedLocation.X = FMath::Clamp(ClampedLocation.X, MinBounds.X, MaxBounds.X);
		ClampedLocation.Y = FMath::Clamp(ClampedLocation.Y, MinBounds.Y, MaxBounds.Y);
		ClampedLocation.Z = FMath::Clamp(ClampedLocation.Z, MinBounds.Z, MaxBounds.Z);
	}

	if (Editor2DConfig.MovementRangePoints.Num() < 3)
	{
		return ClampedLocation;
	}

	TArray<FVector2D> PolygonPoints;
	PolygonPoints.Reserve(Editor2DConfig.MovementRangePoints.Num());
	FVector2D Center = FVector2D::ZeroVector;
	for (const FVector& Point : Editor2DConfig.MovementRangePoints)
	{
		const FVector2D Point2D(Point.X, Point.Y);
		PolygonPoints.Add(Point2D);
		Center += Point2D;
	}
	Center /= static_cast<float>(PolygonPoints.Num());

	PolygonPoints.Sort([Center](const FVector2D& A, const FVector2D& B)
	{
		return FMath::Atan2(A.Y - Center.Y, A.X - Center.X) < FMath::Atan2(B.Y - Center.Y, B.X - Center.X);
	});

	const FVector2D Location2D(ClampedLocation.X, ClampedLocation.Y);
	if (IsPointInsideConvexPolygon2D(Location2D, PolygonPoints))
	{
		return ClampedLocation;
	}

	FVector2D ClosestPoint = PolygonPoints[0];
	float ClosestDistanceSquared = TNumericLimits<float>::Max();
	for (int32 Index = 0; Index < PolygonPoints.Num(); ++Index)
	{
		const FVector2D Candidate = ClosestPointOnSegment2D(Location2D, PolygonPoints[Index], PolygonPoints[(Index + 1) % PolygonPoints.Num()]);
		const float DistanceSquared = FVector2D::DistSquared(Location2D, Candidate);
		if (DistanceSquared < ClosestDistanceSquared)
		{
			ClosestDistanceSquared = DistanceSquared;
			ClosestPoint = Candidate;
		}
	}

	ClampedLocation.X = ClosestPoint.X;
	ClampedLocation.Y = ClosestPoint.Y;
	return ClampedLocation;
}

bool AGS_2DEditorModePawn::TryGetPlayerController(APlayerController*& OutPlayerController) const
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

bool AGS_2DEditorModePawn::TryCalculateFocusTarget(const TArray<AActor*>& Actors, float ScreenRatio, EGSFocusYawDirection ScreenUpDirection, FVector& OutTargetLocation, float& OutTargetOrthoWidth) const
{
	FBox FocusBox(EForceInit::ForceInit);
	bool bHasValidActor = false;
	for (const AActor* Actor : Actors)
	{
		if (!IsValid(Actor))
		{
			continue;
		}

		FBox ActorBounds(EForceInit::ForceInit);
		if (GetVisibleEntityBoundsForFocus(Actor, ActorBounds))
		{
			FocusBox += ActorBounds;
			bHasValidActor = true;
		}
	}

	if (!bHasValidActor || !FocusBox.IsValid)
	{
		return false;
	}

	FVector2D ViewportSize = FVector2D::ZeroVector;
	if (GEngine && GEngine->GameViewport)
	{
		GEngine->GameViewport->GetViewportSize(ViewportSize);
	}

	const float ViewportWidth = ViewportSize.X > 0.0f ? ViewportSize.X : 1920.0f;
	const float ViewportHeight = ViewportSize.Y > 0.0f ? ViewportSize.Y : 1080.0f;
	const float AspectRatio = ViewportWidth / ViewportHeight;
	const float SafeScreenRatio = FMath::Clamp(ScreenRatio, 0.1f, 1.0f);
	const FVector BoundsCenter = FocusBox.GetCenter();
	const float TargetYaw = GetYawForTopViewDirection(ScreenUpDirection);
	const FRotator YawRotation(0.0f, TargetYaw, 0.0f);
	const FVector ScreenUp = FRotationMatrix(YawRotation).GetUnitAxis(EAxis::X);
	const FVector ScreenRight = FRotationMatrix(YawRotation).GetUnitAxis(EAxis::Y);

	float MaxRightOffset = 0.0f;
	float MaxUpOffset = 0.0f;
	for (int32 CornerIndex = 0; CornerIndex < 4; ++CornerIndex)
	{
		const FVector Corner(
			(CornerIndex & 1) ? FocusBox.Max.X : FocusBox.Min.X,
			(CornerIndex & 2) ? FocusBox.Max.Y : FocusBox.Min.Y,
			BoundsCenter.Z);
		const FVector Offset = Corner - BoundsCenter;
		MaxRightOffset = FMath::Max(MaxRightOffset, FMath::Abs(FVector::DotProduct(Offset, ScreenRight)));
		MaxUpOffset = FMath::Max(MaxUpOffset, FMath::Abs(FVector::DotProduct(Offset, ScreenUp)));
	}

	const float RequiredWidthForHorizontal = MaxRightOffset * 2.0f / SafeScreenRatio;
	const float RequiredWidthForVertical = MaxUpOffset * 2.0f * AspectRatio / SafeScreenRatio;
	OutTargetLocation = ClampLocationToMovementRange(BoundsCenter);
	OutTargetOrthoWidth = ClampFlyToSpringArmLength(FMath::Max3(RequiredWidthForHorizontal, RequiredWidthForVertical, Editor2DConfig.MinOrthoWidth));
	return true;
}

void AGS_2DEditorModePawn::SetTopViewDirectionInternal(EGSFocusYawDirection ScreenUpDirection, bool bUpdateYaw)
{
	Editor2DConfig.CurrentScreenUpDirection = ScreenUpDirection;
	if (bUpdateYaw)
	{
		Editor2DConfig.CurrentYaw = GetYawForTopViewDirection(ScreenUpDirection);
	}
}
