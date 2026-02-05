// CustomMovementComponent.cpp
#include "../Components/AGVMovementComponent.h"
#include "GameFramework/Actor.h"
#include "Math/UnrealMathUtility.h"

UAGVMovementComponent::UAGVMovementComponent()
{
    PrimaryComponentTick.bCanEverTick = true;
}

void UAGVMovementComponent::BeginPlay()
{
    Super::BeginPlay();
    AActor* Owner = GetOwner();
    if (Owner)
    {
        StartLocation = TargetLocation = Owner->GetActorLocation();
        StartRotation = TargetRotation = Owner->GetActorRotation();
    }
}

void UAGVMovementComponent::SetTargetWithTime(const FVector& NewLocation, const FRotator& NewRotation, float TimeToTarget)
{
    if (TimeToTarget <= 0.0f) return;

    AActor* Owner = GetOwner();
    if (!Owner) return;

    StartLocation = Owner->GetActorLocation();
    StartRotation = Owner->GetActorRotation();
    TargetLocation = NewLocation;
    TargetRotation = NewRotation;

    TotalTime = TimeToTarget;
    RemainingTime = TimeToTarget;

    CalculateMovementParameters();
    bIsMoving = true;
}

void UAGVMovementComponent::CalculateMovementParameters()
{
  
    const float Distance = FVector::Distance(StartLocation, TargetLocation);
    TranslationSpeed = Distance / FMath::Max(TotalTime, SMALL_NUMBER);


    const FRotator DeltaRotation = (TargetRotation - StartRotation).GetNormalized();
    const float TotalRotationDiff = FMath::Abs(DeltaRotation.Yaw) + FMath::Abs(DeltaRotation.Pitch) + FMath::Abs(DeltaRotation.Roll);
    RotationSpeed = TotalRotationDiff / FMath::Max(TotalTime, SMALL_NUMBER);
}

void UAGVMovementComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
    Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

    if (!bIsMoving) return;

    AActor* Owner = GetOwner();
    if (!Owner) return;

    RemainingTime -= DeltaTime;
    const float Alpha = FMath::Clamp(1.0f - (RemainingTime / TotalTime), 0.0f, 1.0f);


    FVector NewLocation = FMath::Lerp(StartLocation, TargetLocation, Alpha);


    FRotator NewRotation = FMath::Lerp(StartRotation, TargetRotation, Alpha);

    Owner->SetActorLocationAndRotation(NewLocation, NewRotation, true);


    if (RemainingTime <= 0.0f)
    {
        Owner->SetActorLocationAndRotation(TargetLocation, TargetRotation);
        bIsMoving = false;
    }
}