// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "../GSS_EditorActorParamKeys.h"
#include "../GS_Enum.h"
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
	Class,
	Array,
	Map,
	Set
};

class UGSS_StructPropertyInfoNode;

USTRUCT(BlueprintType)
struct GS_SIMULATIONSYSTEM_API FGSS_StructPropertyValueItem
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadWrite, Category = "GSS|StructProperty")
	FString ValueString;

	UPROPERTY(BlueprintReadOnly, Category = "GSS|StructProperty")
	EGSS_StructPropertyValueType ValueType = EGSS_StructPropertyValueType::Unsupported;

	UPROPERTY(BlueprintReadOnly, Category = "GSS|StructProperty")
	FString TypeName;

	UPROPERTY(BlueprintReadOnly, Category = "GSS|StructProperty")
	FString StructTypeName;

	UPROPERTY(BlueprintReadWrite, Category = "GSS|StructProperty")
	TArray<FString> EnumOptions;

	UPROPERTY(BlueprintReadWrite, Category = "GSS|StructProperty")
	TArray<FString> EnumDisplayOptions;
};

USTRUCT(BlueprintType)
struct GS_SIMULATIONSYSTEM_API FGSS_StructPropertyMapValueItem
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadWrite, Category = "GSS|StructProperty")
	FGSS_StructPropertyValueItem Key;

	UPROPERTY(BlueprintReadOnly, Category = "GSS|StructProperty")
	FGSS_StructPropertyValueItem Value;
};

USTRUCT(BlueprintType)
struct GS_SIMULATIONSYSTEM_API FGSS_StructPropertyInfo
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "GSS|StructProperty")
	FString PropertyName;

	UPROPERTY(BlueprintReadOnly, Category = "GSS|StructProperty")
	FString InternalPropertyName;

	UPROPERTY(BlueprintReadOnly, Category = "GSS|StructProperty")
	FText DisplayName;

	UPROPERTY(BlueprintReadOnly, Category = "GSS|StructProperty")
	EGSS_StructPropertyValueType ValueType = EGSS_StructPropertyValueType::Unsupported;

	UPROPERTY(BlueprintReadWrite, Category = "GSS|StructProperty")
	FString ValueString;

	UPROPERTY(BlueprintReadOnly, Category = "GSS|StructProperty")
	FString TypeName;

	UPROPERTY(BlueprintReadOnly, Category = "GSS|StructProperty")
	FString StructTypeName;

	UPROPERTY(BlueprintReadWrite, Category = "GSS|StructProperty")
	TArray<FString> EnumOptions;

	UPROPERTY(BlueprintReadWrite, Category = "GSS|StructProperty")
	TArray<FString> EnumDisplayOptions;

	UPROPERTY(BlueprintReadWrite, Category = "GSS|StructProperty")
	TArray<FGSS_StructPropertyValueItem> ArrayValueItems;

	UPROPERTY(BlueprintReadWrite, Category = "GSS|StructProperty")
	TArray<FGSS_StructPropertyMapValueItem> MapValueItems;

	UPROPERTY(BlueprintReadWrite, Category = "GSS|StructProperty")
	TArray<UGSS_StructPropertyInfoNode*> StructPropertyInfos;
};

UCLASS(BlueprintType)
class GS_SIMULATIONSYSTEM_API UGSS_StructPropertyInfoNode : public UObject
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintPure, Category = "GSS|StructProperty")
	FGSS_StructPropertyInfo GetPropertyInfo() const;
	
	UFUNCTION(BlueprintCallable, Category = "GSS|StructProperty")
	void SetPropertyInfo(const FGSS_StructPropertyInfo& InPropertyInfo);

protected:
	UPROPERTY()
	FGSS_StructPropertyInfo PropertyInfo;
};

UCLASS()
class GS_SIMULATIONSYSTEM_API UGSSS_FunctionLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()
public:
    UFUNCTION(BlueprintPure, Category = "GSS|Language")
    static FString Translate(const FString& ChineseText);

    UFUNCTION(BlueprintPure, Category = "GSS|Language")
    static EGSS_LanguageType GetLanguage();
    
    //获取GSS下的时间系数
    UFUNCTION(BlueprintPure, Category = "GSS|Time")
    static float GetGSSTimeFactor(float& MultiFactor);

    UFUNCTION(BlueprintCallable, Category = "GSS|Window")
    static bool SetWindowedMode(int32 Width, int32 Height, float ResolutionScale = 100.0f);

    UFUNCTION(BlueprintCallable, Category = "GSS|Window")
    static bool SetWindowedModeByScreenRatio(float WidthRatio = 0.8f, float HeightRatio = 0.8f, float ResolutionScale = 100.0f);

    UFUNCTION(BlueprintCallable, Category = "GSS|Window")
    static bool SetFullscreenMode(float ResolutionScale = 100.0f);

    UFUNCTION(BlueprintCallable, Category = "GSS|Window")
    static bool SetWindowedFullscreenMode(float ResolutionScale = 100.0f);

    UFUNCTION(BlueprintCallable, Category = "GSS|Config")
    static bool UpdateDigitalTwinAgvConfigAddresses(const FString& WarehouseHttp, const FString& WarehouseMqtt, const FString& AGVHttp, const FString& AGVMqtt, const FString& ConfigFilePath, EGSS_MonitorModeType ProjectMode = EGSS_MonitorModeType::Mixture);

	UFUNCTION(BlueprintPure, Category = "GSS|UI", DisplayName = "Is Mouse Over Hit Testable UI")
	static bool IsMouseOverHitTestableUI();

	//结构体转FString
    UFUNCTION(BlueprintCallable, CustomThunk, Category = "GSS|StructString", meta = (CustomStructureParam = "StructValue", DisplayName = "Struct To String"))
    static bool StructToString(const int32& StructValue, FString& OutString);
    DECLARE_FUNCTION(execStructToString);

	//结构体FString反转为结构体
    UFUNCTION(BlueprintCallable, CustomThunk, Category = "GSS|StructString", meta = (CustomStructureParam = "OutStruct", DisplayName = "String To Struct"))
    static bool StringToStruct(const FString& InString, UPARAM(ref) int32& OutStruct);
    DECLARE_FUNCTION(execStringToStruct);

	UFUNCTION(BlueprintCallable, CustomThunk, Category = "GSS|StructString", meta = (CustomStructureParam = "OutStruct", DisplayName = "Struct Value String To Struct"))
	static bool StructValueStringToStruct(const FString& InValueString, UPARAM(ref) int32& OutStruct);
	DECLARE_FUNCTION(execStructValueStringToStruct);

	UFUNCTION(BlueprintCallable, CustomThunk, Category = "GSS|StructProperty", meta = (CustomStructureParam = "StructValue", DisplayName = "Get Struct Property Infos"))
	static bool GetStructPropertyInfos(const int32& StructValue, TArray<FGSS_StructPropertyInfo>& OutPropertyInfos);
	DECLARE_FUNCTION(execGetStructPropertyInfos);

	UFUNCTION(BlueprintCallable, CustomThunk, Category = "GSS|StructProperty", meta = (CustomStructureParam = "OutStruct", DisplayName = "Apply Struct Property Infos To Struct"))
	static bool ApplyStructPropertyInfosToStruct(const TArray<FGSS_StructPropertyInfo>& PropertyInfos, UPARAM(ref) int32& OutStruct);
	DECLARE_FUNCTION(execApplyStructPropertyInfosToStruct);

	UFUNCTION(BlueprintPure, Category = "GSS|StructProperty", DisplayName = "Array Value Items To Value String")
	static FString ArrayValueItemsToValueString(const TArray<FGSS_StructPropertyValueItem>& ArrayValueItems);

	UFUNCTION(BlueprintPure, Category = "GSS|StructProperty", DisplayName = "Map Value Items To Value String")
	static FString MapValueItemsToValueString(const TArray<FGSS_StructPropertyMapValueItem>& MapValueItems);

    static bool StructToStringInternal(const UScriptStruct* StructDefinition, const void* StructValue, FString& OutString);
    static bool StringToStructInternal(const FString& InString, const UScriptStruct* StructDefinition, void* OutStruct);
	static bool StructValueStringToStructInternal(const FString& InValueString, const UScriptStruct* StructDefinition, void* OutStruct);
	static bool GetStructPropertyInfosInternal(const UScriptStruct* StructDefinition, const void* StructValue, TArray<FGSS_StructPropertyInfo>& OutPropertyInfos);
	static bool ApplyStructPropertyInfosToStructInternal(const TArray<FGSS_StructPropertyInfo>& PropertyInfos, const UScriptStruct* StructDefinition, void* OutStruct);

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

    UFUNCTION(BlueprintPure, Category = "GSS|EditorActorParamKeys")
    static FString GetParamKey_BindMapPoint() { return GSS_EditorActorParamKeys::GSS_BindMapPoint; }
    UFUNCTION(BlueprintPure, Category = "GSS|EditorActorParamKeys")
    static FString GetParamKey_MapCode() { return GSS_EditorActorParamKeys::GSS_MapCode; }
    UFUNCTION(BlueprintPure, Category = "GSS|EditorActorParamKeys")
    static FString GetParamKey_MapJsonName() { return GSS_EditorActorParamKeys::GSS_JsonPath; }
    UFUNCTION(BlueprintPure, Category = "GSS|EditorActorParamKeys")
    static FString GetParamKey_UniqueID_Unix() { return GSS_EditorActorParamKeys::GSS_UniqueID_Unix; }
    UFUNCTION(BlueprintPure, Category = "GSS|EditorActorParamKeys")
    static FString GetParamKey_AGVType() { return GSS_EditorActorParamKeys::GSS_AGVType; }
	UFUNCTION(BlueprintPure, Category = "GSS|EditorActorParamKeys")
	static FString GetParamKey_NULL_AGVCode() { return GSS_EditorActorParamKeys::GSS_NULLAgvMeshCode; }
	UFUNCTION(BlueprintPure, Category = "GSS|EditorActorParamKeys")
	static FString GetParamKey_NULL_AGVRow() { return GSS_EditorActorParamKeys::GSS_NULLAgvRow; }
	UFUNCTION(BlueprintPure, Category = "GSS|EditorActorParamKeys")
	static FString GetParamKey_GroupTag() { return GSS_EditorActorParamKeys::GSS_GroupTag; }
	UFUNCTION(BlueprintPure, Category = "GSS|EditorActorParamKeys")
	static FString GetParamKey_EditorParamStruct() { return GSS_EditorActorParamKeys::GSS_EditorParamStruct; }
#pragma endregion
};
