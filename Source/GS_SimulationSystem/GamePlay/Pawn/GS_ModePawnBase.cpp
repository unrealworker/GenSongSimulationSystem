// Fill out your copyright notice in the Description page of Project Settings.

#include "GS_ModePawnBase.h"

#include "Camera/CameraComponent.h"
#include "Components/LineBatchComponent.h"
#include "Components/PrimitiveComponent.h"
#include "Components/ShapeComponent.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/Engine.h"
#include "GameFramework/Actor.h"
#include "GameFramework/SpringArmComponent.h"

AGS_ModePawnBase::AGS_ModePawnBase()
{
	PrimaryActorTick.bCanEverTick = true;

	SphereCollision = CreateDefaultSubobject<USphereComponent>(TEXT("SphereCollision"));
	SetRootComponent(SphereCollision);
	SphereCollision->InitSphereRadius(32.0f);
	SphereCollision->SetCollisionProfileName(TEXT("Pawn"));

	SpringArm = CreateDefaultSubobject<USpringArmComponent>(TEXT("SpringArm"));
	SpringArm->SetupAttachment(SphereCollision);
	SpringArm->TargetArmLength = 1.0f;
	SpringArm->bDoCollisionTest = false;

	Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("Camera"));
	Camera->SetupAttachment(SpringArm, USpringArmComponent::SocketName);

	bIsFlyToActive = false;
	FlyToTargetLocation = FVector::ZeroVector;
	FlyToTargetPitch = 0.0f;
	FlyToTargetYaw = 0.0f;
	FlyToTargetSpringArmLength = 1.0f;
	FlyToInterpSpeed = 5.0f;
	bShouldRestoreSpringArmLagAfterSeamlessSwitch = false;
	bSavedSpringArmCameraLag = false;
	bSavedSpringArmCameraRotationLag = false;
	SeamlessSwitchLagDisableTicksRemaining = 0;
}

void AGS_ModePawnBase::BeginPlay()
{
	Super::BeginPlay();
}

void AGS_ModePawnBase::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	RestoreSpringArmLagAfterSeamlessSwitch();
	UpdateFlyTo(DeltaTime);
}

void AGS_ModePawnBase::FlyTo(const FVector& TargetWorldLocation, float TargetPitch, float TargetYaw, float TargetSpringArmLength, float InterpSpeed)
{
	FlyToTargetLocation = ClampFlyToLocation(TargetWorldLocation);
	FlyToTargetPitch = ClampFlyToPitch(TargetPitch);
	FlyToTargetYaw = TargetYaw;
	FlyToTargetSpringArmLength = ClampFlyToSpringArmLength(TargetSpringArmLength);
	FlyToInterpSpeed = FMath::Max(InterpSpeed, KINDA_SMALL_NUMBER);
	bIsFlyToActive = true;
}

bool AGS_ModePawnBase::FocusActors(const TArray<AActor*>& Actors, float ScreenRatio, float InterpSpeed, bool bForceTopDownView, bool bUseCustomYaw, EGSFocusYawDirection CustomYaw)
{
	FBox CombinedBounds(ForceInit);
	const AActor* FirstValidActor = nullptr;
	for (const AActor* Actor : Actors)
	{
		if (!IsValid(Actor))
		{
			continue;
		}

		FBox ActorBounds(EForceInit::ForceInit);
		if (GetVisibleEntityBoundsForFocus(Actor, ActorBounds))
		{
			CombinedBounds += ActorBounds;
			if (!FirstValidActor)
			{
				FirstValidActor = Actor;
			}
		}
	}

	if (!CombinedBounds.IsValid || !Camera)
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
	const float HalfHorizontalFOVRadians = FMath::DegreesToRadians(FMath::Max(Camera->FieldOfView * 0.5f, 1.0f));
	const float HalfVerticalFOVRadians = FMath::Atan(FMath::Tan(HalfHorizontalFOVRadians) / AspectRatio);
	const float HorizontalTan = FMath::Tan(HalfHorizontalFOVRadians);
	const float VerticalTan = FMath::Tan(HalfVerticalFOVRadians);
	if (HorizontalTan <= KINDA_SMALL_NUMBER || VerticalTan <= KINDA_SMALL_NUMBER)
	{
		return false;
	}

	const FVector BoundsCenter = CombinedBounds.GetCenter();
	const float TargetPitch = bForceTopDownView ? -55.0f : GetViewPitch();
	const float TargetYaw = bUseCustomYaw ? GetActorYawByFocusDirection(FirstValidActor, CustomYaw) : GetViewYaw();
	const FRotator ViewRotation(TargetPitch, TargetYaw, 0.0f);
	const FVector ViewForward = FRotationMatrix(ViewRotation).GetUnitAxis(EAxis::X);
	const FVector ViewRight = FRotationMatrix(ViewRotation).GetUnitAxis(EAxis::Y);
	const FVector ViewUp = FRotationMatrix(ViewRotation).GetUnitAxis(EAxis::Z);

	float RequiredSpringArmLength = 1.0f;
	for (int32 CornerIndex = 0; CornerIndex < 8; ++CornerIndex)
	{
		const FVector Corner(
			(CornerIndex & 1) ? CombinedBounds.Max.X : CombinedBounds.Min.X,
			(CornerIndex & 2) ? CombinedBounds.Max.Y : CombinedBounds.Min.Y,
			(CornerIndex & 4) ? CombinedBounds.Max.Z : CombinedBounds.Min.Z);
		const FVector OffsetFromCenter = Corner - BoundsCenter;
		const float ForwardOffset = FVector::DotProduct(OffsetFromCenter, ViewForward);
		const float RightOffset = FMath::Abs(FVector::DotProduct(OffsetFromCenter, ViewRight));
		const float UpOffset = FMath::Abs(FVector::DotProduct(OffsetFromCenter, ViewUp));
		RequiredSpringArmLength = FMath::Max(RequiredSpringArmLength, RightOffset / (SafeScreenRatio * HorizontalTan) - ForwardOffset);
		RequiredSpringArmLength = FMath::Max(RequiredSpringArmLength, UpOffset / (SafeScreenRatio * VerticalTan) - ForwardOffset);
	}

	FlyTo(BoundsCenter, TargetPitch, TargetYaw, RequiredSpringArmLength, InterpSpeed);
	return true;
}

bool AGS_ModePawnBase::GetVisibleEntityBoundsForFocus(const AActor* Actor, FBox& OutBounds)
{
	OutBounds = FBox(EForceInit::ForceInit);
	if (!IsValid(Actor))
	{
		return false;
	}

	TArray<AActor*> ActorsToProcess;
	ActorsToProcess.Reserve(1);
	ActorsToProcess.Add(const_cast<AActor*>(Actor));

	// 密集库生成器的 ScopeVolumeCube 就是用户看到的作用范围；优先使用它，
	// 避免把附着货架或其它组件混入后导致聚焦范围与可视体积不一致。
	TInlineComponentArray<UStaticMeshComponent*> StaticMeshComponents;
	Actor->GetComponents(StaticMeshComponents);
	for (const UStaticMeshComponent* StaticMeshComponent : StaticMeshComponents)
	{
		if (IsValid(StaticMeshComponent)
			&& StaticMeshComponent->IsRegistered()
			&& StaticMeshComponent->IsVisible() != 0
			&& StaticMeshComponent->GetStaticMesh()
			&& StaticMeshComponent->GetName().Equals(TEXT("ScopeVolumeCube"), ESearchCase::IgnoreCase))
		{
			OutBounds = StaticMeshComponent->Bounds.GetBox();
			return OutBounds.IsValid != 0;
		}
	}

	// 生成器通常把货架挂在自身下面，聚焦时需要把这些实际模型一起纳入。
	Actor->GetAttachedActors(ActorsToProcess, false, true);
	TSet<const AActor*> ProcessedActors;
	for (const AActor* ChildActor : ActorsToProcess)
	{
		if (!IsValid(ChildActor) || ProcessedActors.Contains(ChildActor))
		{
			continue;
		}
		ProcessedActors.Add(ChildActor);

		TInlineComponentArray<UPrimitiveComponent*> PrimitiveComponents;
		ChildActor->GetComponents(PrimitiveComponents);
		for (const UPrimitiveComponent* Component : PrimitiveComponents)
		{
			if (!IsValid(Component) || !Component->IsRegistered() || Component->IsVisible() == 0)
			{
				continue;
			}

			// 这些组件是交互或说明性辅助对象，不代表生成器实际可视模型范围。
			if (Component->IsA<UShapeComponent>()
				|| Component->IsA<ULineBatchComponent>()
				|| Component->IsA<UTextRenderComponent>())
			{
				continue;
			}

			const FBox ComponentBounds = Component->Bounds.GetBox();
			if (ComponentBounds.IsValid)
			{
				OutBounds += ComponentBounds;
			}
		}
	}
	return OutBounds.IsValid != 0;
}

bool AGS_ModePawnBase::SyncCameraViewFromModePawn(AGS_ModePawnBase* SourcePawn)
{
	if (!IsValid(SourcePawn) || !SourcePawn->Camera)
	{
		return false;
	}

	StopFlyTo();
	const FVector CameraWorldLocation = SourcePawn->Camera->GetComponentLocation();
	const FRotator CameraWorldRotation = SourcePawn->Camera->GetComponentRotation();
	const bool bApplied = ApplyCameraViewForSeamlessSwitch(CameraWorldLocation, CameraWorldRotation, SourcePawn->GetViewSpringArmLength());
	if (bApplied)
	{
		DisableSpringArmLagForSeamlessSwitch();
	}
	return bApplied;
}

FVector AGS_ModePawnBase::ClampFlyToLocation(const FVector& InLocation) const
{
	return InLocation;
}

float AGS_ModePawnBase::ClampFlyToPitch(float InPitch) const
{
	return InPitch;
}

float AGS_ModePawnBase::ClampFlyToSpringArmLength(float InSpringArmLength) const
{
	return FMath::Max(InSpringArmLength, 1.0f);
}

FVector AGS_ModePawnBase::GetViewLocation() const
{
	return GetActorLocation();
}

float AGS_ModePawnBase::GetViewPitch() const
{
	return SpringArm ? SpringArm->GetRelativeRotation().Pitch : 0.0f;
}

float AGS_ModePawnBase::GetViewYaw() const
{
	return GetActorRotation().Yaw;
}

float AGS_ModePawnBase::GetViewSpringArmLength() const
{
	return SpringArm ? SpringArm->TargetArmLength : 1.0f;
}

void AGS_ModePawnBase::ApplyViewState(const FVector& WorldLocation, float Pitch, float Yaw, float SpringArmLength)
{
	SetActorLocation(WorldLocation);
	SetActorRotation(FRotator(0.0f, Yaw, 0.0f));
	if (SpringArm)
	{
		SpringArm->TargetArmLength = SpringArmLength;
		SpringArm->SetRelativeRotation(FRotator(Pitch, 0.0f, 0.0f));
	}
}

bool AGS_ModePawnBase::ApplyCameraViewForSeamlessSwitch(const FVector& CameraWorldLocation, const FRotator& CameraWorldRotation, float SourceSpringArmLength)
{
	if (!SpringArm)
	{
		return false;
	}

	const float TargetSpringArmLength = ClampFlyToSpringArmLength(SourceSpringArmLength);
	const FVector TargetPawnLocation = CalculatePawnLocationForCameraView(CameraWorldLocation, CameraWorldRotation, TargetSpringArmLength);
	ApplyViewState(TargetPawnLocation, CameraWorldRotation.Pitch, CameraWorldRotation.Yaw, TargetSpringArmLength);
	ResetSpringArmLagStateForCurrentView();
	return true;
}

float AGS_ModePawnBase::GetActorYawByFocusDirection(const AActor* Actor, EGSFocusYawDirection FocusYawDirection)
{
	if (!IsValid(Actor))
	{
		return 0.0f;
	}

	float YawOffset = 0.0f;
	switch (FocusYawDirection)
	{
	case EGSFocusYawDirection::Y:
		YawOffset = 90.0f;
		break;
	case EGSFocusYawDirection::NegativeX:
		YawOffset = 180.0f;
		break;
	case EGSFocusYawDirection::NegativeY:
		YawOffset = -90.0f;
		break;
	case EGSFocusYawDirection::X:
	default:
		break;
	}

	return FMath::UnwindDegrees(Actor->GetActorRotation().Yaw + YawOffset);
}

void AGS_ModePawnBase::StopFlyTo()
{
	bIsFlyToActive = false;
}

bool AGS_ModePawnBase::IsFlyToActive() const
{
	return bIsFlyToActive;
}

FVector AGS_ModePawnBase::CalculatePawnLocationForCameraView(const FVector& CameraWorldLocation, const FRotator& ViewRotation, float SpringArmLength) const
{
	if (!SpringArm)
	{
		return CameraWorldLocation;
	}

	const FVector ArmOffset = SpringArm->TargetOffset + FRotationMatrix(ViewRotation).TransformVector(FVector(-SpringArmLength, 0.0f, 0.0f) + SpringArm->SocketOffset);
	return CameraWorldLocation - ArmOffset;
}

void AGS_ModePawnBase::ResetSpringArmLagStateForCurrentView()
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

void AGS_ModePawnBase::DisableSpringArmLagForSeamlessSwitch()
{
	if (!SpringArm)
	{
		return;
	}

	if (!bShouldRestoreSpringArmLagAfterSeamlessSwitch)
	{
		bSavedSpringArmCameraLag = SpringArm->bEnableCameraLag;
		bSavedSpringArmCameraRotationLag = SpringArm->bEnableCameraRotationLag;
	}
	SpringArm->bEnableCameraLag = false;
	SpringArm->bEnableCameraRotationLag = false;
	bShouldRestoreSpringArmLagAfterSeamlessSwitch = true;
	SeamlessSwitchLagDisableTicksRemaining = 2;
	ResetSpringArmLagStateForCurrentView();
}

bool AGS_ModePawnBase::IsSpringArmLagDisabledForSeamlessSwitch() const
{
	return bShouldRestoreSpringArmLagAfterSeamlessSwitch;
}

void AGS_ModePawnBase::RestoreSpringArmLagAfterSeamlessSwitch()
{
	if (!bShouldRestoreSpringArmLagAfterSeamlessSwitch || !SpringArm)
	{
		return;
	}

	if (SeamlessSwitchLagDisableTicksRemaining > 0)
	{
		--SeamlessSwitchLagDisableTicksRemaining;
		ResetSpringArmLagStateForCurrentView();
		return;
	}

	bShouldRestoreSpringArmLagAfterSeamlessSwitch = false;
	ResetSpringArmLagStateForCurrentView();
	SpringArm->bEnableCameraLag = bSavedSpringArmCameraLag;
	SpringArm->bEnableCameraRotationLag = bSavedSpringArmCameraRotationLag;
}

void AGS_ModePawnBase::UpdateFlyTo(float DeltaTime)
{
	if (!bIsFlyToActive)
	{
		return;
	}

	const FVector NewLocation = FMath::VInterpTo(GetViewLocation(), FlyToTargetLocation, DeltaTime, FlyToInterpSpeed);
	const float NewPitch = FMath::FInterpTo(GetViewPitch(), FlyToTargetPitch, DeltaTime, FlyToInterpSpeed);
	const float CurrentYaw = GetViewYaw();
	const float YawDelta = FMath::FindDeltaAngleDegrees(CurrentYaw, FlyToTargetYaw);
	const float NewYaw = CurrentYaw + FMath::FInterpTo(0.0f, YawDelta, DeltaTime, FlyToInterpSpeed);
	const float NewSpringArmLength = FMath::FInterpTo(GetViewSpringArmLength(), FlyToTargetSpringArmLength, DeltaTime, FlyToInterpSpeed);
	ApplyViewState(NewLocation, NewPitch, NewYaw, NewSpringArmLength);

	const bool bLocationReached = NewLocation.Equals(FlyToTargetLocation, 1.0f);
	const bool bPitchReached = FMath::IsNearlyEqual(NewPitch, FlyToTargetPitch, 0.2f);
	const bool bYawReached = FMath::Abs(FMath::FindDeltaAngleDegrees(NewYaw, FlyToTargetYaw)) <= 0.2f;
	const bool bArmReached = FMath::IsNearlyEqual(NewSpringArmLength, FlyToTargetSpringArmLength, 1.0f);
	if (bLocationReached && bPitchReached && bYawReached && bArmReached)
	{
		ApplyViewState(FlyToTargetLocation, FlyToTargetPitch, FlyToTargetYaw, FlyToTargetSpringArmLength);
		bIsFlyToActive = false;
	}
}
