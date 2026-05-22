// Fill out your copyright notice in the Description page of Project Settings.


#include "EditorActorParamComponent.h"


// Sets default values for this component's properties
UEditorActorParamComponent::UEditorActorParamComponent()
{
	// Set this component to be initialized when the game starts, and to be ticked every frame.  You can turn these features
	// off to improve performance if you don't need them.
	PrimaryComponentTick.bCanEverTick = true;

	// ...
}

void UEditorActorParamComponent::Init(const FString& Name, const int32 DT_UniqueID, FString& UniqueIDUnixTime)
{
	ParamInfo.Name = Name;
	ParamInfo.DT_UniqueID = DT_UniqueID;
	ParamInfo.UniqueID_UnixTime = FString::SanitizeFloat(FDateTime::Now().ToUnixTimestampDecimal()); 
	UniqueIDUnixTime = ParamInfo.UniqueID_UnixTime;
}

FGSS_EditorActorParamInfo UEditorActorParamComponent::GetParam()
{
	return ParamInfo;
}

FString UEditorActorParamComponent::GetCustomParam(const FString& Key, bool& IsValid) const
{
	FString Value = "";
	IsValid = CustomParam.Contains(Key);
	if (IsValid)
	{
		Value = CustomParam.FindRef(Key);
	}
	return Value;
}

TMap<FString, FString> UEditorActorParamComponent::InitCustomParam(TMap<FString, FString> InCustomParam)
{
	for (auto& Key : InCustomParam)
	{
		if (!CustomParam.Contains(Key.Key))
		{
			CustomParam.Add(Key.Key, Key.Value);
		}
	}
	return CustomParam;
}

void UEditorActorParamComponent::SetBindMapPoint(const FString& BindMapPoint)
{
	CustomParam.Add("BindMapPoint", BindMapPoint);
}

void UEditorActorParamComponent::SetIsValidInWorld(bool InIsValid)
{
	ParamInfo.IsValidInWorld = InIsValid;
}

// Called when the game starts
void UEditorActorParamComponent::BeginPlay()
{
	Super::BeginPlay();

	// ...
	
}


// Called every frame
void UEditorActorParamComponent::TickComponent(float DeltaTime, ELevelTick TickType,
                                               FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	// ...
}

