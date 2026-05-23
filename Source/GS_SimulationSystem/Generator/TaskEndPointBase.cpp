// Fill out your copyright notice in the Description page of Project Settings.


#include "TaskEndPointBase.h"
#include "../Components/EditorActorParamComponent.h"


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
	return EditorActorParamComponent ? EditorActorParamComponent->GetCustomParam(TEXT("BindMapPoint"), IsValid) : FString();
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

