// Fill out your copyright notice in the Description page of Project Settings.


#include "../Library/GSSS_FunctionLibrary.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/GameUserSettings.h"
#include "JsonObjectConverter.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "UObject/UnrealType.h"
#include "../GamePlay/GSS_GameModeBase.h"


namespace
{
    static bool ApplyWindowSettings(EWindowMode::Type WindowMode, int32 Width, int32 Height, float ResolutionScale)
    {
        if (GEngine == nullptr)
        {
            return false;
        }

        UGameUserSettings* GameUserSettings = GEngine->GetGameUserSettings();
        if (!IsValid(GameUserSettings))
        {
            return false;
        }

        FIntPoint Resolution(Width, Height);
        if (WindowMode != EWindowMode::Windowed && (Resolution.X <= 0 || Resolution.Y <= 0))
        {
            Resolution = GameUserSettings->GetDesktopResolution();
        }
        else if (Resolution.X <= 0 || Resolution.Y <= 0)
        {
            Resolution = GameUserSettings->GetScreenResolution();
        }

        if (Resolution.X <= 0 || Resolution.Y <= 0)
        {
            return false;
        }

        GameUserSettings->SetFullscreenMode(WindowMode);
        GameUserSettings->SetScreenResolution(Resolution);
        GameUserSettings->SetResolutionScaleValueEx(FMath::Max(ResolutionScale, 1.0f));
        GameUserSettings->ApplySettings(false);
        GameUserSettings->SaveSettings();
        return true;
    }

    static UWorld* GetActiveGameWorld()
    {
        if (GEngine == nullptr)
        {
            return nullptr;
        }

        for (const FWorldContext& WorldContext : GEngine->GetWorldContexts())
        {
            if (WorldContext.WorldType == EWorldType::Game || WorldContext.WorldType == EWorldType::PIE)
            {
                return WorldContext.World();
            }
        }

        return nullptr;
    }

    static EGSS_StructPropertyValueType GetStructPropertyValueType(const FProperty* Property, FString& OutStructTypeName, TArray<FString>& OutEnumOptions)
    {
        OutStructTypeName.Reset();
        OutEnumOptions.Reset();

        if (Property == nullptr)
        {
            return EGSS_StructPropertyValueType::Unsupported;
        }

        if (const FEnumProperty* EnumProperty = CastField<FEnumProperty>(Property))
        {
            if (const UEnum* Enum = EnumProperty->GetEnum())
            {
                for (int32 Index = 0; Index < Enum->NumEnums() - 1; ++Index)
                {
                    OutEnumOptions.Add(Enum->GetNameStringByIndex(Index));
                }
            }
            return EGSS_StructPropertyValueType::Enum;
        }

        if (const FByteProperty* ByteProperty = CastField<FByteProperty>(Property))
        {
            if (const UEnum* Enum = ByteProperty->Enum)
            {
                for (int32 Index = 0; Index < Enum->NumEnums() - 1; ++Index)
                {
                    OutEnumOptions.Add(Enum->GetNameStringByIndex(Index));
                }
                return EGSS_StructPropertyValueType::Enum;
            }
        }

        if (CastField<FBoolProperty>(Property))
        {
            return EGSS_StructPropertyValueType::Bool;
        }

        if (CastField<FFloatProperty>(Property))
        {
            return EGSS_StructPropertyValueType::Float;
        }

        if (CastField<FDoubleProperty>(Property))
        {
            return EGSS_StructPropertyValueType::Double;
        }

        if (CastField<FInt64Property>(Property) || CastField<FUInt64Property>(Property))
        {
            return EGSS_StructPropertyValueType::Int64;
        }

        if (const FNumericProperty* NumericProperty = CastField<FNumericProperty>(Property))
        {
            if (NumericProperty->IsInteger())
            {
                return EGSS_StructPropertyValueType::Int;
            }
        }

        if (CastField<FStrProperty>(Property))
        {
            return EGSS_StructPropertyValueType::String;
        }

        if (CastField<FNameProperty>(Property))
        {
            return EGSS_StructPropertyValueType::Name;
        }

        if (CastField<FTextProperty>(Property))
        {
            return EGSS_StructPropertyValueType::Text;
        }

        if (const FStructProperty* StructProperty = CastField<FStructProperty>(Property))
        {
            OutStructTypeName = StructProperty->Struct ? StructProperty->Struct->GetName() : FString();
            if (StructProperty->Struct == TBaseStructure<FVector>::Get())
            {
                return EGSS_StructPropertyValueType::Vector;
            }
            if (StructProperty->Struct == TBaseStructure<FRotator>::Get())
            {
                return EGSS_StructPropertyValueType::Rotator;
            }
            if (StructProperty->Struct == TBaseStructure<FTransform>::Get())
            {
                return EGSS_StructPropertyValueType::Transform;
            }
            if (StructProperty->Struct == TBaseStructure<FLinearColor>::Get())
            {
                return EGSS_StructPropertyValueType::LinearColor;
            }
            if (StructProperty->Struct == TBaseStructure<FColor>::Get())
            {
                return EGSS_StructPropertyValueType::Color;
            }
            return EGSS_StructPropertyValueType::Struct;
        }

        if (CastField<FClassProperty>(Property))
        {
            return EGSS_StructPropertyValueType::Class;
        }

        if (CastField<FObjectPropertyBase>(Property))
        {
            return EGSS_StructPropertyValueType::Object;
        }

        return EGSS_StructPropertyValueType::Unsupported;
    }

}

FString UGSSS_FunctionLibrary::Translate(const FString& ChineseText)
{
    UWorld* World = GetActiveGameWorld();
    if (!IsValid(World))
    {
        return ChineseText;
    }

    const AGSS_GameModeBase* LanguageGameMode = Cast<AGSS_GameModeBase>(World->GetAuthGameMode());
    if (!IsValid(LanguageGameMode))
    {
        return ChineseText;
    }

    return LanguageGameMode->Translate(ChineseText);
}

EGSS_LanguageType UGSSS_FunctionLibrary::GetLanguage()
{
    UWorld* World = GetActiveGameWorld();
    if (!IsValid(World))
    {
        return EGSS_LanguageType::Chinese;
    }

    const AGSS_GameModeBase* LanguageGameMode = Cast<AGSS_GameModeBase>(World->GetAuthGameMode());
    if (!IsValid(LanguageGameMode))
    {
        return EGSS_LanguageType::Chinese;
    }

    return LanguageGameMode->GetLanguage();
}

float UGSSS_FunctionLibrary::GetGSSTimeFactor(float& MultiFactor)
{
    MultiFactor = 1.f;
    UWorld* World = GetActiveGameWorld();
    if (!IsValid(World))
    {
        return 1.;
    }
    const AGSS_GameModeBase* GSSGameMode = Cast<AGSS_GameModeBase>(World->GetAuthGameMode());
    if (!IsValid(GSSGameMode))
    {
        return 1.;
    }
    MultiFactor = 1./GSSGameMode->GetTimeFactor();
    return GSSGameMode->GetTimeFactor();
}

bool UGSSS_FunctionLibrary::SetWindowedMode(int32 Width, int32 Height, float ResolutionScale)
{
    return ApplyWindowSettings(EWindowMode::Windowed, Width, Height, ResolutionScale);
}

bool UGSSS_FunctionLibrary::SetWindowedModeByScreenRatio(float WidthRatio, float HeightRatio, float ResolutionScale)
{
    if (GEngine == nullptr)
    {
        return false;
    }

    UGameUserSettings* GameUserSettings = GEngine->GetGameUserSettings();
    if (!IsValid(GameUserSettings))
    {
        return false;
    }

    const FIntPoint DesktopResolution = GameUserSettings->GetDesktopResolution();
    if (DesktopResolution.X <= 0 || DesktopResolution.Y <= 0)
    {
        return false;
    }

    const int32 WindowWidth = FMath::Max(FMath::RoundToInt(DesktopResolution.X * WidthRatio), 1);
    const int32 WindowHeight = FMath::Max(FMath::RoundToInt(DesktopResolution.Y * HeightRatio), 1);
    return SetWindowedMode(WindowWidth, WindowHeight, ResolutionScale);
}

bool UGSSS_FunctionLibrary::SetFullscreenMode(float ResolutionScale)
{
    return ApplyWindowSettings(EWindowMode::Fullscreen, 0, 0, ResolutionScale);
}

bool UGSSS_FunctionLibrary::SetWindowedFullscreenMode(float ResolutionScale)
{
    return ApplyWindowSettings(EWindowMode::WindowedFullscreen, 0, 0, ResolutionScale);
}

bool UGSSS_FunctionLibrary::StructToString(const int32& StructValue, FString& OutString)
{
    // CustomThunk node placeholder. Blueprint calls execStructToString.
    OutString.Reset();
    return false;
}

bool UGSSS_FunctionLibrary::StringToStruct(const FString& InString, int32& OutStruct)
{
    // CustomThunk node placeholder. Blueprint calls execStringToStruct.
    return false;
}

bool UGSSS_FunctionLibrary::GetStructPropertyInfos(const int32& StructValue, TArray<FGSS_StructPropertyInfo>& OutPropertyInfos)
{
    // CustomThunk node placeholder. Blueprint calls execGetStructPropertyInfos.
    OutPropertyInfos.Reset();
    return false;
}

bool UGSSS_FunctionLibrary::SetStructPropertyByString(int32& StructValue, const FString& PropertyName, const FString& NewValueString)
{
    // CustomThunk node placeholder. Blueprint calls execSetStructPropertyByString.
    return false;
}

bool UGSSS_FunctionLibrary::StructToStringInternal(const UScriptStruct* StructDefinition, const void* StructValue, FString& OutString)
{
    OutString.Reset();

    if (StructDefinition == nullptr || StructValue == nullptr)
    {
        return false;
    }

    return FJsonObjectConverter::UStructToJsonObjectString(StructDefinition, StructValue, OutString, 0, 0, 0, nullptr, false);
}

bool UGSSS_FunctionLibrary::StringToStructInternal(const FString& InString, const UScriptStruct* StructDefinition, void* OutStruct)
{
    if (InString.IsEmpty() || StructDefinition == nullptr || OutStruct == nullptr)
    {
        return false;
    }

    TSharedPtr<FJsonObject> JsonObject;
    TSharedRef<TJsonReader<>> JsonReader = TJsonReaderFactory<>::Create(InString);
    if (!FJsonSerializer::Deserialize(JsonReader, JsonObject) || !JsonObject.IsValid())
    {
        return false;
    }

    return FJsonObjectConverter::JsonObjectToUStruct(JsonObject.ToSharedRef(), StructDefinition, OutStruct, 0, 0);
}

bool UGSSS_FunctionLibrary::GetStructPropertyInfosInternal(const UScriptStruct* StructDefinition, const void* StructValue, TArray<FGSS_StructPropertyInfo>& OutPropertyInfos)
{
    OutPropertyInfos.Reset();

    if (StructDefinition == nullptr || StructValue == nullptr)
    {
        return false;
    }

    for (TFieldIterator<FProperty> PropertyIt(StructDefinition, EFieldIterationFlags::IncludeSuper); PropertyIt; ++PropertyIt)
    {
        const FProperty* Property = *PropertyIt;
        if (Property == nullptr || Property->HasAnyPropertyFlags(CPF_Transient))
        {
            continue;
        }

        FGSS_StructPropertyInfo PropertyInfo;
        PropertyInfo.PropertyName = Property->GetName();
        PropertyInfo.DisplayName = FText::FromString(PropertyInfo.PropertyName);
        PropertyInfo.ToolTip = FText::GetEmpty();
        PropertyInfo.TypeName = Property->GetCPPType();
        PropertyInfo.ValueType = GetStructPropertyValueType(Property, PropertyInfo.StructTypeName, PropertyInfo.EnumOptions);

        const void* ValuePtr = Property->ContainerPtrToValuePtr<void>(StructValue);
        if (ValuePtr)
        {
            Property->ExportTextItem_Direct(PropertyInfo.ValueString, ValuePtr, nullptr, nullptr, PPF_None);
        }

        OutPropertyInfos.Add(PropertyInfo);
    }

    return true;
}

bool UGSSS_FunctionLibrary::SetStructPropertyByStringInternal(const UScriptStruct* StructDefinition, void* StructValue, const FString& PropertyName, const FString& NewValueString)
{
    if (StructDefinition == nullptr || StructValue == nullptr || PropertyName.IsEmpty())
    {
        return false;
    }

    FProperty* Property = StructDefinition->FindPropertyByName(FName(*PropertyName));
    if (Property == nullptr || Property->HasAnyPropertyFlags(CPF_Transient))
    {
        return false;
    }

    void* ValuePtr = Property->ContainerPtrToValuePtr<void>(StructValue);
    if (ValuePtr == nullptr)
    {
        return false;
    }

    return Property->ImportText_Direct(*NewValueString, ValuePtr, nullptr, PPF_None) != nullptr;
}

DEFINE_FUNCTION(UGSSS_FunctionLibrary::execStructToString)
{
    Stack.MostRecentProperty = nullptr;
    Stack.StepCompiledIn<FStructProperty>(nullptr);
    const void* StructPtr = Stack.MostRecentPropertyAddress;
    const FStructProperty* StructProperty = CastField<FStructProperty>(Stack.MostRecentProperty);

    P_GET_PROPERTY_REF(FStrProperty, OutString);
    P_FINISH;

    const bool bSuccess = StructProperty && StructPtr
        ? StructToStringInternal(StructProperty->Struct, StructPtr, OutString)
        : false;
    *(bool*)RESULT_PARAM = bSuccess;
}

DEFINE_FUNCTION(UGSSS_FunctionLibrary::execStringToStruct)
{
    P_GET_PROPERTY(FStrProperty, InString);

    Stack.MostRecentProperty = nullptr;
    Stack.StepCompiledIn<FStructProperty>(nullptr);
    void* StructPtr = Stack.MostRecentPropertyAddress;
    const FStructProperty* StructProperty = CastField<FStructProperty>(Stack.MostRecentProperty);

    P_FINISH;

    const bool bSuccess = StructProperty && StructPtr
        ? StringToStructInternal(InString, StructProperty->Struct, StructPtr)
        : false;
    *(bool*)RESULT_PARAM = bSuccess;
}

DEFINE_FUNCTION(UGSSS_FunctionLibrary::execGetStructPropertyInfos)
{
    Stack.MostRecentProperty = nullptr;
    Stack.StepCompiledIn<FStructProperty>(nullptr);
    const void* StructPtr = Stack.MostRecentPropertyAddress;
    const FStructProperty* StructProperty = CastField<FStructProperty>(Stack.MostRecentProperty);

    P_GET_TARRAY_REF(FGSS_StructPropertyInfo, OutPropertyInfos);
    P_FINISH;

    const bool bSuccess = StructProperty && StructPtr
        ? GetStructPropertyInfosInternal(StructProperty->Struct, StructPtr, OutPropertyInfos)
        : false;
    *(bool*)RESULT_PARAM = bSuccess;
}

DEFINE_FUNCTION(UGSSS_FunctionLibrary::execSetStructPropertyByString)
{
    Stack.MostRecentProperty = nullptr;
    Stack.StepCompiledIn<FStructProperty>(nullptr);
    void* StructPtr = Stack.MostRecentPropertyAddress;
    const FStructProperty* StructProperty = CastField<FStructProperty>(Stack.MostRecentProperty);

    P_GET_PROPERTY(FStrProperty, PropertyName);
    P_GET_PROPERTY(FStrProperty, NewValueString);
    P_FINISH;

    const bool bSuccess = StructProperty && StructPtr
        ? SetStructPropertyByStringInternal(StructProperty->Struct, StructPtr, PropertyName, NewValueString)
        : false;
    *(bool*)RESULT_PARAM = bSuccess;
}
