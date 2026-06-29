#include "GSDispatchSmoothMovementComponent.h"

#include "GameFramework/Actor.h"

UGSDispatchSmoothMovementComponent::UGSDispatchSmoothMovementComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = true;
}

void UGSDispatchSmoothMovementComponent::BeginPlay()
{
	Super::BeginPlay();

	if (const AActor* Owner = GetOwner())
	{
		StartTransform = Owner->GetActorTransform();
		TargetTransform = StartTransform;
	}
}

void UGSDispatchSmoothMovementComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	if (!bIsMoving || !bEnableSmoothing)
	{
		return;
	}

	UWorld* World = GetWorld();
	AActor* Owner = GetOwner();
	if (!World || !Owner)
	{
		return;
	}

	const double NowSeconds = World->GetTimeSeconds();
	const float Duration = FMath::Max(ActiveMoveDuration, KINDA_SMALL_NUMBER);
	float Alpha = static_cast<float>((NowSeconds - MoveStartTimeSeconds) / static_cast<double>(Duration));
	Alpha = FMath::Clamp(Alpha, 0.0f, 1.0f);
	const float SmoothAlpha = bUseEaseInOut ? FMath::InterpEaseInOut(0.0f, 1.0f, Alpha, 2.0f) : Alpha;

	const FVector NewLocation = FMath::Lerp(StartTransform.GetLocation(), TargetTransform.GetLocation(), SmoothAlpha);
	const FQuat NewRotation = bSmoothRotation
		? FQuat::Slerp(StartTransform.GetRotation(), TargetTransform.GetRotation(), SmoothAlpha).GetNormalized()
		: TargetTransform.GetRotation();
	const FVector NewScale = bApplyTargetScale
		? FMath::Lerp(StartTransform.GetScale3D(), TargetTransform.GetScale3D(), SmoothAlpha)
		: Owner->GetActorScale3D();

	ApplyTransformToOwner(FTransform(NewRotation, NewLocation, NewScale), ETeleportType::None);

	if (Alpha >= 1.0f)
	{
		ApplyTransformToOwner(TargetTransform, ETeleportType::None);
		StartTransform = TargetTransform;
		bIsMoving = false;
	}
}

void UGSDispatchSmoothMovementComponent::SetSmoothTargetTransform(const FTransform& InTargetTransform, bool bTeleport)
{
	UWorld* World = GetWorld();
	AActor* Owner = GetOwner();
	if (!World || !Owner)
	{
		return;
	}

	const FTransform NewTargetTransform = BuildTransformForOwner(InTargetTransform);
	const float DistanceToTarget = FVector::Dist(Owner->GetActorLocation(), NewTargetTransform.GetLocation());
	const bool bShouldTeleport = bTeleport
		|| !bEnableSmoothing
		|| !bHasReceivedTarget
		|| (TeleportDistanceThreshold > 0.0f && DistanceToTarget > TeleportDistanceThreshold);

	const double NowSeconds = World->GetTimeSeconds();

	if (bShouldTeleport)
	{
		LastTargetReceiveTimeSeconds = NowSeconds;
		bHasReceivedTarget = true;
		bIsMoving = false;
		StartTransform = NewTargetTransform;
		TargetTransform = NewTargetTransform;
		ApplyTransformToOwner(NewTargetTransform, ETeleportType::TeleportPhysics);
		return;
	}

	StartTransform = Owner->GetActorTransform();
	if (!bApplyTargetScale)
	{
		StartTransform.SetScale3D(Owner->GetActorScale3D());
	}
	TargetTransform = NewTargetTransform;
	ActiveMoveDuration = ComputeMoveDuration(NowSeconds);
	MoveStartTimeSeconds = NowSeconds;
	LastTargetReceiveTimeSeconds = NowSeconds;
	bHasReceivedTarget = true;
	bIsMoving = true;
}

void UGSDispatchSmoothMovementComponent::SetSmoothTargetTransformWithRate(const FTransform& InTargetTransform, float InSimulationRate, bool bTeleport)
{
	SetSimulationRate(InSimulationRate);
	SetSmoothTargetTransform(InTargetTransform, bTeleport);
}

void UGSDispatchSmoothMovementComponent::TeleportToTransform(const FTransform& InTargetTransform)
{
	UWorld* World = GetWorld();
	const double NowSeconds = World ? World->GetTimeSeconds() : 0.0;
	const FTransform NewTargetTransform = BuildTransformForOwner(InTargetTransform);

	LastTargetReceiveTimeSeconds = NowSeconds;
	bHasReceivedTarget = true;
	bIsMoving = false;
	StartTransform = NewTargetTransform;
	TargetTransform = NewTargetTransform;
	ApplyTransformToOwner(NewTargetTransform, ETeleportType::TeleportPhysics);
}

void UGSDispatchSmoothMovementComponent::ResetSmoothing()
{
	if (const AActor* Owner = GetOwner())
	{
		StartTransform = Owner->GetActorTransform();
		TargetTransform = StartTransform;
	}

	MoveStartTimeSeconds = 0.0;
	LastTargetReceiveTimeSeconds = 0.0;
	ActiveMoveDuration = 0.0f;
	bHasReceivedTarget = false;
	bIsMoving = false;
}

void UGSDispatchSmoothMovementComponent::SetSimulationRate(float InSimulationRate)
{
	SimulationRate = FMath::Max(0.01f, InSimulationRate);
}

bool UGSDispatchSmoothMovementComponent::IsSmoothingActive() const
{
	return bIsMoving;
}

FTransform UGSDispatchSmoothMovementComponent::GetCurrentTargetTransform() const
{
	return TargetTransform;
}

float UGSDispatchSmoothMovementComponent::ComputeMoveDuration(double NowSeconds) const
{
	float Duration = DefaultSmoothingDuration;
	if (LastTargetReceiveTimeSeconds > 0.0)
	{
		Duration = static_cast<float>(NowSeconds - LastTargetReceiveTimeSeconds) * DurationScale;
	}

	if (bUseSimulationRateToLimitDuration && SimulationRate > 1.0f)
	{
		const float RateLimitedMaxDuration = MaxSmoothingDuration / FMath::Sqrt(SimulationRate);
		Duration = FMath::Min(Duration, FMath::Max(MinSmoothingDuration, RateLimitedMaxDuration));
	}

	return FMath::Clamp(Duration, MinSmoothingDuration, MaxSmoothingDuration);
}

FTransform UGSDispatchSmoothMovementComponent::BuildTransformForOwner(const FTransform& InTransform) const
{
	FTransform Result = InTransform;
	if (!bApplyTargetScale)
	{
		if (const AActor* Owner = GetOwner())
		{
			Result.SetScale3D(Owner->GetActorScale3D());
		}
		else
		{
			Result.SetScale3D(FVector::OneVector);
		}
	}
	return Result;
}

void UGSDispatchSmoothMovementComponent::ApplyTransformToOwner(const FTransform& InTransform, ETeleportType TeleportType) const
{
	if (AActor* Owner = GetOwner())
	{
		Owner->SetActorTransform(InTransform, false, nullptr, TeleportType);
	}
}
