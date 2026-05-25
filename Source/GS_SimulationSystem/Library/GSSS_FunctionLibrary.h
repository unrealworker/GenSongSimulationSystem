// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "../GSS_EditorActorParamKeys.h"
#include "../Components/LanguageComponent.h"
#include "Engine/DataTable.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "GSSS_FunctionLibrary.generated.h"

/**
 * OriginalActor:原对象
 * SpawnTransform:生成位置
 * bUseOverrideTransform:
 */
UCLASS()
class GS_SIMULATIONSYSTEM_API UGSSS_FunctionLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()
public:
    UFUNCTION(BlueprintCallable, Category = "GSDT|Actor", meta = (AdvancedDisplay = "SpawnTransform,bUseOverrideTransform", AutoCreateRefTerm = "SpawnTransform"))
    static AActor* DuplicateActorRuntime(
        AActor* OriginalActor,
        const FTransform& SpawnTransform,
        bool bUseOverrideTransform = false);

    UFUNCTION(BlueprintPure, Category = "GS|Language")
    static FString Translate(const FString& ChineseText);

    UFUNCTION(BlueprintPure, Category = "GS|Language")
    static EGSS_LanguageType GetLanguage();
    
#pragma region EditorActorParamKeys

    UFUNCTION(BlueprintPure, Category = "GS|EditorActorParamKeys")
    static FString GetParamKey_BindMapPoint() { return GSS_EditorActorParamKeys::BindMapPoint; }
    UFUNCTION(BlueprintPure, Category = "GS|EditorActorParamKeys")
    static FString GetParamKey_MapCode() { return GSS_EditorActorParamKeys::MapCode; }
    UFUNCTION(BlueprintPure, Category = "GS|EditorActorParamKeys")
    static FString GetParamKey_MapJsonName() { return GSS_EditorActorParamKeys::JsonPath; }
    UFUNCTION(BlueprintPure, Category = "GS|EditorActorParamKeys")
    static FString GetParamKey_UniqueID_Unix() { return GSS_EditorActorParamKeys::UniqueID_Unix; }
#pragma endregion
};
