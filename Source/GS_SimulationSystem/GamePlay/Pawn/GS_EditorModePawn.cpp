// Fill out your copyright notice in the Description page of Project Settings.

#include "GS_EditorModePawn.h"

#include "Camera/CameraComponent.h"
#include "Components/SphereComponent.h"
#include "Engine/Engine.h"
#include "GameFramework/SpringArmComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetMathLibrary.h"

AGS_EditorModePawn::AGS_EditorModePawn()
{
	SpringArm->TargetArmLength = 1.0f;
	SpringArm->bEnableCameraLag = true;
	SpringArm->CameraLagSpeed = 5.0f;
	SpringArm->bEnableCameraRotationLag = true;
	SpringArm->CameraRotationLagSpeed = 5.0f;
	
	MoveSpeed = 1200.0f;
	MinMoveSpeed = 100.0f;
	MaxMoveSpeed = 5000.0f;
	RotationSpeed = 90.0f;
	MinPitchAngle = -88.0f;
	MaxPitchAngle = 88.0f;

	MovementInput = FVector::ZeroVector;
	CurrentForwardSpeed = 0.0f;
	CurrentRightSpeed = 0.0f;
	CurrentUpSpeed = 0.0f;
	bIsFocusInterpolating = false;
	FocusTargetPawnLocation = FVector::ZeroVector;
	FocusTargetSpringArmRotation = FRotator::ZeroRotator;
	FocusInterpolationSpeed = 8.0f;
}

void AGS_EditorModePawn::BeginPlay()
{
	Super::BeginPlay();
	if (SpringArm)
	{
		SpringArm->TargetArmLength = 1.0f;
	}
}

void AGS_EditorModePawn::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	UpdateFocusInterpolation(DeltaTime);
	if (bIsFocusInterpolating || IsFlyToActive())
	{
		MovementInput = FVector::ZeroVector;
		CurrentForwardSpeed = 0.0f;
		CurrentRightSpeed = 0.0f;
		CurrentUpSpeed = 0.0f;
		return;
	}

	CurrentForwardSpeed = MovementInput.X * MoveSpeed;
	CurrentRightSpeed = MovementInput.Y * MoveSpeed;
	CurrentUpSpeed = MovementInput.Z * MoveSpeed;
	const FRotator CameraRotation = UGameplayStatics::GetPlayerCameraManager(this,0)->GetCameraRotation();
	const FVector WorldOffsetDirection = UKismetMathLibrary::Normal(
	UKismetMathLibrary::GetForwardVector(CameraRotation)*CurrentForwardSpeed
	+ UKismetMathLibrary::GetRightVector(CameraRotation)*CurrentRightSpeed
	+ FVector(0.0f, 0.0f, CurrentUpSpeed)
	);
	
	const FVector WorldOffset = WorldOffsetDirection * MoveSpeed * DeltaTime;
	
	if (!WorldOffset.IsNearlyZero())
	{
		AddActorWorldOffset(WorldOffset, true);
	}

	MovementInput = FVector::ZeroVector;
	CurrentForwardSpeed = 0.0f;
	CurrentRightSpeed = 0.0f;
	CurrentUpSpeed = 0.0f;
}

bool AGS_EditorModePawn::FocusActors(const TArray<AActor*>& Actors, float ScreenRatio, float InterpSpeed, bool bForceTopDownView, bool bUseCustomYaw, EGSFocusYawDirection CustomYaw)
{
	FVector TargetPawnLocation = FVector::ZeroVector;
	FRotator TargetSpringArmRotation = FRotator::ZeroRotator;
	if (!TryCalculateFocusTarget(Actors, 1.0f / FMath::Clamp(ScreenRatio, 0.1f, 1.0f), bForceTopDownView, bUseCustomYaw, CustomYaw, TargetPawnLocation, TargetSpringArmRotation))
	{
		return false;
	}

	FocusTargetPawnLocation = TargetPawnLocation;
	FocusTargetSpringArmRotation = TargetSpringArmRotation;
	FocusInterpolationSpeed = FMath::Max(InterpSpeed, KINDA_SMALL_NUMBER);
	StopFlyTo();
	bIsFocusInterpolating = true;
	return true;
}

void AGS_EditorModePawn::MoveForwardBackward(float AxisValue)
{
	if (!bIsCanMove || bIsFocusInterpolating || IsFlyToActive()) return;
	MovementInput.X = FMath::Clamp(AxisValue, -1.0f, 1.0f);
}

void AGS_EditorModePawn::MoveRightLeft(float AxisValue)
{
	if (!bIsCanMove || bIsFocusInterpolating || IsFlyToActive()) return;
	MovementInput.Y = FMath::Clamp(AxisValue, -1.0f, 1.0f);
}

void AGS_EditorModePawn::MoveUpDown(float AxisValue)
{
	if (!bIsCanMove || bIsFocusInterpolating || IsFlyToActive()) return;
	MovementInput.Z = FMath::Clamp(AxisValue, -1.0f, 1.0f);
}

void AGS_EditorModePawn::SetMoveSpeed(float NewMoveSpeed)
{
	if (!bIsCanMove || bIsFocusInterpolating || IsFlyToActive()) return;
	const float RequestedMinSpeed = FMath::Min(MinMoveSpeed, MaxMoveSpeed);
	const float RequestedMaxSpeed = FMath::Max(MinMoveSpeed, MaxMoveSpeed);
	const float SafeMinSpeed = FMath::Max(0.0f, RequestedMinSpeed);
	const float SafeMaxSpeed = FMath::Max(SafeMinSpeed, RequestedMaxSpeed);
	MoveSpeed = FMath::Clamp(NewMoveSpeed, SafeMinSpeed, SafeMaxSpeed);
}

void AGS_EditorModePawn::SetLocationAndView(const FVector& Location, float Pitch, float Yaw)
{
	if (!SpringArm)
	{
		return;
	}

	bIsFocusInterpolating = false;
	StopFlyTo();
	SetActorLocation(Location);
	SetActorRotation(FRotator(0.0f, Yaw, 0.0f));

	FRotator SpringArmRotation = SpringArm->GetRelativeRotation();
	SpringArmRotation.Pitch = FMath::Clamp(Pitch, FMath::Min(MinPitchAngle, MaxPitchAngle), FMath::Max(MinPitchAngle, MaxPitchAngle));
	SpringArmRotation.Yaw = 0.0f;
	SpringArmRotation.Roll = 0.0f;
	SpringArm->TargetArmLength = 1.0f;
	SpringArm->SetRelativeRotation(SpringArmRotation);
}

void AGS_EditorModePawn::RotateYaw(float AxisValue)
{
	if (!bIsCanMove || bIsFocusInterpolating || IsFlyToActive()) return;
	if (FMath::IsNearlyZero(AxisValue))
	{
		return;
	}

	const float DeltaSeconds = GetWorld() ? GetWorld()->GetDeltaSeconds() : 0.0f;
	const float DeltaYaw = AxisValue * RotationSpeed * DeltaSeconds;
	AddActorLocalRotation(FRotator(0.0f, DeltaYaw, 0.0f));
}

void AGS_EditorModePawn::RotatePitch(float AxisValue)
{
	if (!bIsCanMove || bIsFocusInterpolating || IsFlyToActive()) return;
	if (!SpringArm || FMath::IsNearlyZero(AxisValue))
	{
		return;
	}

	const float DeltaSeconds = GetWorld() ? GetWorld()->GetDeltaSeconds() : 0.0f;
	const float DeltaPitch = AxisValue * RotationSpeed * DeltaSeconds;
	const float SafeMinPitch = FMath::Min(MinPitchAngle, MaxPitchAngle);
	const float SafeMaxPitch = FMath::Max(MinPitchAngle, MaxPitchAngle);

	FRotator RelativeRotation = SpringArm->GetRelativeRotation();
	RelativeRotation.Pitch = FMath::Clamp(RelativeRotation.Pitch + DeltaPitch, SafeMinPitch, SafeMaxPitch);
	SpringArm->SetRelativeRotation(RelativeRotation);
}

void AGS_EditorModePawn::FocusActorsInView(const TArray<AActor*>& Actors, float PaddingScale, bool bForceTopDownView)
{
	FVector TargetPawnLocation = FVector::ZeroVector;
	FRotator TargetSpringArmRotation = FRotator::ZeroRotator;
	if (!TryCalculateFocusTarget(Actors, PaddingScale, bForceTopDownView, false, EGSFocusYawDirection::X, TargetPawnLocation, TargetSpringArmRotation))
	{
		return;
	}

	bIsFocusInterpolating = false;
	StopFlyTo();
	SetActorLocation(TargetPawnLocation);
	SpringArm->TargetArmLength = 1.0f;
	SpringArm->SetRelativeRotation(TargetSpringArmRotation);
}

void AGS_EditorModePawn::FocusActorsInViewSmooth(const TArray<AActor*>& Actors, float PaddingScale, float InterpSpeed, bool bForceTopDownView)
{
	FVector TargetPawnLocation = FVector::ZeroVector;
	FRotator TargetSpringArmRotation = FRotator::ZeroRotator;
	if (!TryCalculateFocusTarget(Actors, PaddingScale, bForceTopDownView, false, EGSFocusYawDirection::X, TargetPawnLocation, TargetSpringArmRotation))
	{
		return;
	}

	FocusTargetPawnLocation = TargetPawnLocation;
	FocusTargetSpringArmRotation = TargetSpringArmRotation;
	FocusInterpolationSpeed = FMath::Max(InterpSpeed, KINDA_SMALL_NUMBER);
	StopFlyTo();
	bIsFocusInterpolating = true;
}

float AGS_EditorModePawn::ClampFlyToPitch(float InPitch) const
{
	return FMath::Clamp(InPitch, FMath::Min(MinPitchAngle, MaxPitchAngle), FMath::Max(MinPitchAngle, MaxPitchAngle));
}

float AGS_EditorModePawn::ClampFlyToSpringArmLength(float InSpringArmLength) const
{
	return 1.0f;
}

float AGS_EditorModePawn::GetViewSpringArmLength() const
{
	return 1.0f;
}

void AGS_EditorModePawn::ApplyViewState(const FVector& WorldLocation, float Pitch, float Yaw, float SpringArmLength)
{
	SetActorLocation(WorldLocation);
	SetActorRotation(FRotator(0.0f, Yaw, 0.0f));

	if (SpringArm)
	{
		SpringArm->TargetArmLength = 1.0f;
		SpringArm->SetRelativeRotation(FRotator(ClampFlyToPitch(Pitch), 0.0f, 0.0f));
	}
}

bool AGS_EditorModePawn::ApplyCameraViewForSeamlessSwitch(const FVector& CameraWorldLocation, const FRotator& CameraWorldRotation, float SourceSpringArmLength)
{
	bIsFocusInterpolating = false;
	return Super::ApplyCameraViewForSeamlessSwitch(CameraWorldLocation, CameraWorldRotation, SourceSpringArmLength);
}

bool AGS_EditorModePawn::TryCalculateFocusTarget(const TArray<AActor*>& Actors, float PaddingScale, bool bForceTopDownView, bool bUseCustomYaw, EGSFocusYawDirection CustomYaw, FVector& OutTargetPawnLocation, FRotator& OutTargetSpringArmRotation) const
{
	if (!SpringArm || !Camera)
	{
		return false;
	}

	FBox FocusBox(EForceInit::ForceInit);
	bool bHasValidActor = false;
	const AActor* FirstValidActor = nullptr;

	for (AActor* Actor : Actors)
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
			if (!FirstValidActor)
			{
				FirstValidActor = Actor;
			}
		}
	}

	if (!bHasValidActor || !FocusBox.IsValid)
	{
		return false;
	}

	const FBoxSphereBounds Bounds(FocusBox);
	const FVector FocusCenter = Bounds.Origin;
	const float SafePaddingScale = FMath::Max(PaddingScale, 1.0f);
	const FVector CameraLocation = Camera->GetComponentLocation();
	const float TargetYaw = bUseCustomYaw
		? GetActorYawByFocusDirection(FirstValidActor, CustomYaw)
		: (bForceTopDownView ? GetActorRotation().Yaw : Camera->GetComponentRotation().Yaw);
	const FRotator ForcedTopDownRotation(-55.0f, TargetYaw, 0.0f);
	FRotator InitialCameraRotation = bForceTopDownView ? ForcedTopDownRotation : Camera->GetComponentRotation();
	InitialCameraRotation.Yaw = TargetYaw;
	const FVector ViewDirectionToCenter = bForceTopDownView
		? InitialCameraRotation.Vector().GetSafeNormal()
		: (bUseCustomYaw ? InitialCameraRotation.Vector().GetSafeNormal() : (FocusCenter - CameraLocation).GetSafeNormal());
	if (ViewDirectionToCenter.IsNearlyZero())
	{
		return false;
	}

	const FVector CameraRight = FRotationMatrix(InitialCameraRotation).GetUnitAxis(EAxis::Y);
	const FVector CameraUp = FRotationMatrix(InitialCameraRotation).GetUnitAxis(EAxis::Z);

	float MaxProjectedHalfWidth = 0.0f;
	float MaxProjectedHalfHeight = 0.0f;
	const FVector LocalExtent = Bounds.BoxExtent;

	for (int32 XSign = -1; XSign <= 1; XSign += 2)
	{
		for (int32 YSign = -1; YSign <= 1; YSign += 2)
		{
			for (int32 ZSign = -1; ZSign <= 1; ZSign += 2)
			{
				const FVector Corner = FocusCenter + FVector(
					LocalExtent.X * static_cast<float>(XSign),
					LocalExtent.Y * static_cast<float>(YSign),
					LocalExtent.Z * static_cast<float>(ZSign));
				const FVector ToCorner = Corner - FocusCenter;

				MaxProjectedHalfWidth = FMath::Max(MaxProjectedHalfWidth, FMath::Abs(FVector::DotProduct(ToCorner, CameraRight)));
				MaxProjectedHalfHeight = FMath::Max(MaxProjectedHalfHeight, FMath::Abs(FVector::DotProduct(ToCorner, CameraUp)));
			}
		}
	}

	FVector2D ViewportSize = FVector2D::ZeroVector;
	if (GEngine && GEngine->GameViewport)
	{
		GEngine->GameViewport->GetViewportSize(ViewportSize);
	}

	const float AspectRatio = (ViewportSize.X > 0.0f && ViewportSize.Y > 0.0f)
		? ViewportSize.X / ViewportSize.Y
		: FMath::Max(Camera->AspectRatio, KINDA_SMALL_NUMBER);

	const float HalfVerticalFOVRadians = FMath::DegreesToRadians(FMath::Max(Camera->FieldOfView * 0.5f, 1.0f));
	const float HalfHorizontalFOVRadians = FMath::Atan(FMath::Tan(HalfVerticalFOVRadians) * AspectRatio);

	const float VerticalTan = FMath::Max(FMath::Tan(HalfVerticalFOVRadians), KINDA_SMALL_NUMBER);
	const float HorizontalTan = FMath::Max(FMath::Tan(HalfHorizontalFOVRadians), KINDA_SMALL_NUMBER);
	const float RequiredDistanceForHalfHeight = (MaxProjectedHalfHeight * SafePaddingScale) / VerticalTan;
	const float RequiredDistanceForHalfWidth = (MaxProjectedHalfWidth * SafePaddingScale) / HorizontalTan;
	const float RequiredDistanceForSphere = Bounds.SphereRadius * SafePaddingScale;
	const float RequiredDistance = FMath::Max(RequiredDistanceForHalfHeight, FMath::Max(RequiredDistanceForHalfWidth, RequiredDistanceForSphere));

	const FVector TargetCameraLocation = FocusCenter - (ViewDirectionToCenter * FMath::Max(RequiredDistance, 1.0f));
	const FRotator TargetCameraRotation = (bForceTopDownView || bUseCustomYaw)
		? InitialCameraRotation
		: UKismetMathLibrary::FindLookAtRotation(TargetCameraLocation, FocusCenter);
	const FRotator PawnRotation = GetActorRotation();
	OutTargetSpringArmRotation = (TargetCameraRotation - PawnRotation).GetNormalized();
	const FVector TargetSocketOffsetWorld = FRotationMatrix(PawnRotation + OutTargetSpringArmRotation).TransformVector(SpringArm->SocketOffset);
	OutTargetPawnLocation = TargetCameraLocation - TargetSocketOffsetWorld;

	return true;
}

void AGS_EditorModePawn::UpdateFocusInterpolation(float DeltaTime)
{
	if (!bIsFocusInterpolating || !SpringArm)
	{
		return;
	}

	const FVector NewLocation = FMath::VInterpTo(GetActorLocation(), FocusTargetPawnLocation, DeltaTime, FocusInterpolationSpeed);
	const FRotator NewSpringArmRotation = FMath::RInterpTo(
		SpringArm->GetRelativeRotation(),
		FocusTargetSpringArmRotation,
		DeltaTime,
		FocusInterpolationSpeed);

	SetActorLocation(NewLocation);
	SpringArm->TargetArmLength = 1.0f;
	SpringArm->SetRelativeRotation(NewSpringArmRotation);

	const bool bLocationReached = NewLocation.Equals(FocusTargetPawnLocation, 1.0f);
	const bool bRotationReached = NewSpringArmRotation.Equals(FocusTargetSpringArmRotation, 0.5f);
	if (bLocationReached && bRotationReached)
	{
		SetActorLocation(FocusTargetPawnLocation);
		SpringArm->TargetArmLength = 1.0f;
		SpringArm->SetRelativeRotation(FocusTargetSpringArmRotation);
		bIsFocusInterpolating = false;
	}
}
