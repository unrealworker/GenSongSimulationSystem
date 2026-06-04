// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "../GSS_EditorActorParamKeys.h"
#include "../Components/LanguageComponent.h"
#include "Engine/DataTable.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "GSSS_FunctionLibrary.generated.h"

UENUM(BlueprintType)
enum class EGSS_StructPropertyValueType : uint8
{
	Unsupported,
	Float,
	Double,
	Int,
	Int64,
	Bool,
	String,
	Name,
	Text,
	Enum,
	Vector,
	Rotator,
	Transform,
	LinearColor,
	Color,
	Struct,
	Object,
	Class
};

USTRUCT(BlueprintType)
struct GS_SIMULATIONSYSTEM_API FGSS_StructPropertyInfo
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "GS|StructProperty")
	FString PropertyName;

	UPROPERTY(BlueprintReadOnly, Category = "GS|StructProperty")
	FText DisplayName;

	UPROPERTY(BlueprintReadOnly, Category = "GS|StructProperty")
	FText ToolTip;

	UPROPERTY(BlueprintReadOnly, Category = "GS|StructProperty")
	EGSS_StructPropertyValueType ValueType = EGSS_StructPropertyValueType::Unsupported;

	UPROPERTY(BlueprintReadOnly, Category = "GS|StructProperty")
	FString ValueString;

	UPROPERTY(BlueprintReadOnly, Category = "GS|StructProperty")
	FString TypeName;

	UPROPERTY(BlueprintReadOnly, Category = "GS|StructProperty")
	FString StructTypeName;

	UPROPERTY(BlueprintReadOnly, Category = "GS|StructProperty")
	TArray<FString> EnumOptions;

	UPROPERTY(BlueprintReadOnly, Category = "GS|StructProperty")
	FString ClampMin;

	UPROPERTY(BlueprintReadOnly, Category = "GS|StructProperty")
	FString ClampMax;

	UPROPERTY(BlueprintReadOnly, Category = "GS|StructProperty")
	FString UIMin;

	UPROPERTY(BlueprintReadOnly, Category = "GS|StructProperty")
	FString UIMax;
};

UCLASS()
class GS_SIMULATIONSYSTEM_API UGSSS_FunctionLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()
public:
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

	//结构体转FString
    UFUNCTION(BlueprintCallable, CustomThunk, Category = "GS|StructString", meta = (CustomStructureParam = "StructValue", DisplayName = "Struct To String"))
    static bool StructToString(const int32& StructValue, FString& OutString);
    DECLARE_FUNCTION(execStructToString);

	//结构体FString反转为结构体
    UFUNCTION(BlueprintCallable, CustomThunk, Category = "GS|StructString", meta = (CustomStructureParam = "OutStruct", DisplayName = "String To Struct"))
    static bool StringToStruct(const FString& InString, UPARAM(ref) int32& OutStruct);
    DECLARE_FUNCTION(execStringToStruct);

	UFUNCTION(BlueprintCallable, CustomThunk, Category = "GS|StructProperty", meta = (CustomStructureParam = "StructValue", DisplayName = "Get Struct Property Infos"))
	static bool GetStructPropertyInfos(const int32& StructValue, TArray<FGSS_StructPropertyInfo>& OutPropertyInfos);
	DECLARE_FUNCTION(execGetStructPropertyInfos);

	UFUNCTION(BlueprintCallable, CustomThunk, Category = "GS|StructProperty", meta = (CustomStructureParam = "StructValue", DisplayName = "Set Struct Property By String"))
	static bool SetStructPropertyByString(UPARAM(ref) int32& StructValue, const FString& PropertyName, const FString& NewValueString);
	DECLARE_FUNCTION(execSetStructPropertyByString);

    static bool StructToStringInternal(const UScriptStruct* StructDefinition, const void* StructValue, FString& OutString);
    static bool StringToStructInternal(const FString& InString, const UScriptStruct* StructDefinition, void* OutStruct);
	static bool GetStructPropertyInfosInternal(const UScriptStruct* StructDefinition, const void* StructValue, TArray<FGSS_StructPropertyInfo>& OutPropertyInfos);
	static bool SetStructPropertyByStringInternal(const UScriptStruct* StructDefinition, void* StructValue, const FString& PropertyName, const FString& NewValueString);

    template <typename StructType>
    static bool StructToStringTyped(const StructType& StructValue, FString& OutString)
    {
        return StructToStringInternal(StructType::StaticStruct(), &StructValue, OutString);
    }

    template <typename StructType>
    static bool StringToStructTyped(const FString& InString, StructType& OutStruct)
    {
        return StringToStructInternal(InString, StructType::StaticStruct(), &OutStruct);
    }
    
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
	UFUNCTION(BlueprintPure, Category = "GS|EditorActorParamKeys")
	static FString GetParamKey_NULL_AGVCode() { return GSS_EditorActorParamKeys::GSS_NULLAgvMeshCode; }
	UFUNCTION(BlueprintPure, Category = "GS|EditorActorParamKeys")
	static FString GetParamKey_NULL_AGVRow() { return GSS_EditorActorParamKeys::GSS_NULLAgvRow; }
	UFUNCTION(BlueprintPure, Category = "GS|EditorActorParamKeys")
	static FString GetParamKey_GroupTag() { return GSS_EditorActorParamKeys::GSS_GroupTag; }
#pragma endregion
};
