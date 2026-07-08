// Fill out your copyright notice in the Description page of Project Settings.


#include "TaskEndPointBase.h"
#include "../Components/EditorActorParamComponent.h"
#include "../GSS_EditorActorParamKeys.h"


// Sets default values
ATaskEndPointBase::ATaskEndPointBase()
{
	// Set this actor to call Tick() every frame.  You can turn this off to improve performance if you don't need it.
	PrimaryActorTick.bCanEverTick = true;

	EditorActorParamComponent = CreateDefaultSubobject<UEditorActorParamComponent>(TEXT("EditorActorParamComponent"));
}

FString ATaskEndPointBase::GetEndPoint() const
{
	bool IsValid = false;
	return EditorActorParamComponent ? EditorActorParamComponent->GetCustomParam(GSS_EditorActorParamKeys::GSS_BindMapPoint, IsValid) : FString();
}

void ATaskEndPointBase::SetTaskEndPointEnabled(bool bNewEnabled)
{
	bTaskEndPointEnabled = bNewEnabled;
}

bool ATaskEndPointBase::GetTaskEndPointEnabled() const
{
	return bTaskEndPointEnabled;
}

FString ATaskEndPointBase::GetTaskEndPointValue() const
{
	return GetEndPoint();
}

bool ATaskEndPointBase::IsTaskEndPointEnabled() const
{
	return bTaskEndPointEnabled;
}

FVector ATaskEndPointBase::GetStartPointWorldLocation_Implementation() const
{
	return GetActorLocation();
}

FVector ATaskEndPointBase::GetEndPointWorldLocation_Implementation() const
{
	return GetActorLocation();
}

TMap<FString, FString> ATaskEndPointBase::GetEditorActorCustomParam_Implementation()
{
	TMap<FString, FString> CustomParam;
	CustomParam.Add(GSS_EditorActorParamKeys::GSS_BindMapPoint, FString());
	return EditorActorParamComponent->InitCustomParam(CustomParam);
}

// Called when the game starts or when spawned
void ATaskEndPointBase::BeginPlay()
{
	Super::BeginPlay();
	
}

// Called every frame
void ATaskEndPointBase::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
}
