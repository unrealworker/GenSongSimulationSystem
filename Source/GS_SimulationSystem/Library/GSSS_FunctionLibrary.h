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
    
    //获取GSS下的时间系数
    UFUNCTION(BlueprintPure, Category = "GS|Language")
    static float GetGSSTimeFactor(float& MultiFactor);

    UFUNCTION(BlueprintCallable, Category = "GS|Window")
    static bool SetWindowedMode(int32 Width, int32 Height, float ResolutionScale = 100.0f);

    UFUNCTION(BlueprintCallable, Category = "GS|Window")
    static bool SetWindowedModeByScreenRatio(float WidthRatio = 0.8f, float HeightRatio = 0.8f, float ResolutionScale = 100.0f);

    UFUNCTION(BlueprintCallable, Category = "GS|Window")
    static bool SetFullscreenMode(float ResolutionScale = 100.0f);

    UFUNCTION(BlueprintCallable, Category = "GS|Window")
    static bool SetWindowedFullscreenMode(float ResolutionScale = 100.0f);
    
#pragma region EditorActorParamKeys

    UFUNCTION(BlueprintPure, Category = "GS|EditorActorParamKeys")
    static FString GetParamKey_BindMapPoint() { return GSS_EditorActorParamKeys::GSS_BindMapPoint; }
    UFUNCTION(BlueprintPure, Category = "GS|EditorActorParamKeys")
    static FString GetParamKey_MapCode() { return GSS_EditorActorParamKeys::GSS_MapCode; }
    UFUNCTION(BlueprintPure, Category = "GS|EditorActorParamKeys")
    static FString GetParamKey_MapJsonName() { return GSS_EditorActorParamKeys::GSS_JsonPath; }
    UFUNCTION(BlueprintPure, Category = "GS|EditorActorParamKeys")
    static FString GetParamKey_UniqueID_Unix() { return GSS_EditorActorParamKeys::GSS_UniqueID_Unix; }
    UFUNCTION(BlueprintPure, Category = "GS|EditorActorParamKeys")
    static FString GetParamKey_AGVType() { return GSS_EditorActorParamKeys::GSS_AGVType; }
#pragma endregion
};
