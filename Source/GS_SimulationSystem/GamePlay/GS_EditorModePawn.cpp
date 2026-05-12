// Fill out your copyright notice in the Description page of Project Settings.

#include "GS_EditorModePawn.h"

#include "Camera/CameraComponent.h"
#include "Components/SphereComponent.h"
#include "GameFramework/SpringArmComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetMathLibrary.h"

AGS_EditorModePawn::AGS_EditorModePawn()
{
	PrimaryActorTick.bCanEverTick = true;

	SphereCollision = CreateDefaultSubobject<USphereComponent>(TEXT("SphereCollision"));
	SetRootComponent(SphereCollision);
	SphereCollision->InitSphereRadius(32.0f);
	SphereCollision->SetCollisionProfileName(TEXT("Pawn"));

	SpringArm = CreateDefaultSubobject<USpringArmComponent>(TEXT("SpringArm"));
	SpringArm->SetupAttachment(SphereCollision);
	SpringArm->TargetArmLength = 1.0f;
	SpringArm->bEnableCameraLag = true;
	SpringArm->CameraLagSpeed = 5.0f;
	SpringArm->bEnableCameraRotationLag = true;
	SpringArm->CameraRotationLagSpeed = 5.0f;

	Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("Camera"));
	Camera->SetupAttachment(SpringArm, USpringArmComponent::SocketName);
	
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
}

void AGS_EditorModePawn::BeginPlay()
{
	Super::BeginPlay();
}

void AGS_EditorModePawn::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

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

void AGS_EditorModePawn::MoveForwardBackward(float AxisValue)
{
	if (!bIsCanMove) return;
	MovementInput.X = FMath::Clamp(AxisValue, -1.0f, 1.0f);
}

void AGS_EditorModePawn::MoveRightLeft(float AxisValue)
{
	if (!bIsCanMove) return;
	MovementInput.Y = FMath::Clamp(AxisValue, -1.0f, 1.0f);
}

void AGS_EditorModePawn::MoveUpDown(float AxisValue)
{
	if (!bIsCanMove) return;
	MovementInput.Z = FMath::Clamp(AxisValue, -1.0f, 1.0f);
}

void AGS_EditorModePawn::SetMoveSpeed(float NewMoveSpeed)
{
	if (!bIsCanMove) return;
	const float RequestedMinSpeed = FMath::Min(MinMoveSpeed, MaxMoveSpeed);
	const float RequestedMaxSpeed = FMath::Max(MinMoveSpeed, MaxMoveSpeed);
	const float SafeMinSpeed = FMath::Max(0.0f, RequestedMinSpeed);
	const float SafeMaxSpeed = FMath::Max(SafeMinSpeed, RequestedMaxSpeed);
	MoveSpeed = FMath::Clamp(NewMoveSpeed, SafeMinSpeed, SafeMaxSpeed);
}

void AGS_EditorModePawn::RotateYaw(float AxisValue)
{
	if (!bIsCanMove) return;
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
	if (!bIsCanMove) return;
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
