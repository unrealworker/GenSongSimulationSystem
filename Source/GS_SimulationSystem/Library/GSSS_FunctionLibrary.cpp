// Fill out your copyright notice in the Description page of Project Settings.


#include "../Library/GSSS_FunctionLibrary.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/GameUserSettings.h"
#include "JsonObjectConverter.h"
#include "Layout/WidgetPath.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "UObject/Package.h"
#include "UObject/UnrealType.h"
#include "../GamePlay/GSS_GameModeBase.h"


namespace
{
    static FString GetRuntimeEnumDisplayName(
        const FConfigFile* EnumDisplayNameConfig,
        const UEnum* Enum,
        const FString& EnumValueName)
    {
        if (EnumDisplayNameConfig == nullptr || Enum == nullptr)
        {
            return FString();
        }

        const FString SectionName = FString::Printf(
            TEXT("GS.EnumDisplayNames.%s"),
            *Enum->GetPathName());
        FString DisplayName;
        return EnumDisplayNameConfig->GetString(*SectionName, *EnumValueName, DisplayName)
            ? DisplayName
            : FString();
    }

    static FString GetYamlIndent(const FString& Line)
    {
        int32 Index = 0;
        while (Index < Line.Len() && FChar::IsWhitespace(Line[Index]))
        {
            ++Index;
        }

        return Line.Left(Index);
    }

    static FString GetYamlValue(const FString& Line)
    {
        FString TrimmedLine = Line;
        TrimmedLine.TrimStartAndEndInline();

        FString Left;
        FString Right;
        if (!TrimmedLine.Split(TEXT(":"), &Left, &Right))
        {
            return FString();
        }

        Right.TrimStartAndEndInline();
        return Right;
    }

    static FString StripYamlInlineComment(const FString& Value)
    {
        bool bInQuote = false;
        for (int32 Index = 0; Index < Value.Len(); ++Index)
        {
            const TCHAR Character = Value[Index];
            if (Character == TEXT('"'))
            {
                bInQuote = !bInQuote;
                continue;
            }

            if (Character == TEXT('#') && !bInQuote)
            {
                return Value.Left(Index).TrimStartAndEnd();
            }
        }

        return Value.TrimStartAndEnd();
    }

    static FString UnquoteYamlValue(FString Value)
    {
        Value = StripYamlInlineComment(Value);
        if (Value.Len() >= 2 && Value[0] == TEXT('"') && Value[Value.Len() - 1] == TEXT('"'))
        {
            return Value.Mid(1, Value.Len() - 2);
        }

        return Value;
    }

    static bool DoesYamlLineUseQuotedValue(const FString& Line)
    {
        FString Value = GetYamlValue(Line);
        Value.TrimStartInline();
        return Value.StartsWith(TEXT("\""));
    }

    static FString GetYamlInlineCommentSuffix(const FString& Line)
    {
        bool bInQuote = false;
        for (int32 Index = 0; Index < Line.Len(); ++Index)
        {
            const TCHAR Character = Line[Index];
            if (Character == TEXT('"'))
            {
                bInQuote = !bInQuote;
                continue;
            }

            if (Character == TEXT('#') && !bInQuote)
            {
                return FString::Printf(TEXT(" %s"), *Line.Mid(Index).TrimStartAndEnd());
            }
        }

        return FString();
    }

    static FString MakeYamlScalarLine(const FString& ExistingLine, const FString& Key, const FString& Value)
    {
        const FString Indent = GetYamlIndent(ExistingLine);
        const FString CommentSuffix = GetYamlInlineCommentSuffix(ExistingLine);
        if (Value.IsEmpty())
        {
            return FString::Printf(TEXT("%s%s:%s"), *Indent, *Key, *CommentSuffix);
        }

        const FString FormattedValue = DoesYamlLineUseQuotedValue(ExistingLine)
            ? FString::Printf(TEXT("\"%s\""), *Value)
            : Value;
        return FString::Printf(TEXT("%s%s: %s%s"), *Indent, *Key, *FormattedValue, *CommentSuffix);
    }

    static bool IsTopLevelYamlKey(const FString& Line, const FString& Key)
    {
        FString TrimmedLine = Line;
        TrimmedLine.TrimStartAndEndInline();
        return !Line.StartsWith(TEXT(" ")) && TrimmedLine == FString::Printf(TEXT("%s:"), *Key);
    }

    static int32 FindYamlTopLevelSection(const TArray<FString>& Lines, const FString& SectionName)
    {
        for (int32 Index = 0; Index < Lines.Num(); ++Index)
        {
            if (IsTopLevelYamlKey(Lines[Index], SectionName))
            {
                return Index;
            }
        }

        return INDEX_NONE;
    }

    static int32 FindYamlSectionEnd(const TArray<FString>& Lines, int32 SectionStartIndex)
    {
        for (int32 Index = SectionStartIndex + 1; Index < Lines.Num(); ++Index)
        {
            const FString TrimmedLine = Lines[Index].TrimStartAndEnd();
            if (!TrimmedLine.IsEmpty() && !Lines[Index].StartsWith(TEXT(" ")) && !Lines[Index].StartsWith(TEXT("\t")))
            {
                return Index;
            }
        }

        return Lines.Num();
    }

    static bool UpdateYamlSectionAddress(TArray<FString>& Lines, const FString& SectionName, const FString& NewAddress)
    {
        const int32 SectionStartIndex = FindYamlTopLevelSection(Lines, SectionName);
        if (SectionStartIndex == INDEX_NONE)
        {
            return false;
        }

        const int32 SectionEndIndex = FindYamlSectionEnd(Lines, SectionStartIndex);
        for (int32 Index = SectionStartIndex + 1; Index < SectionEndIndex; ++Index)
        {
            FString TrimmedLine = Lines[Index];
            TrimmedLine.TrimStartAndEndInline();
            if (TrimmedLine.StartsWith(TEXT("addr:")))
            {
                Lines[Index] = MakeYamlScalarLine(Lines[Index], TEXT("addr"), NewAddress);
                return true;
            }
        }

        return false;
    }

    static bool UpdateYamlMqttClientAddress(TArray<FString>& Lines, const FString& ClientType, const FString& NewAddress)
    {
        const int32 MqttStartIndex = FindYamlTopLevelSection(Lines, TEXT("mqtt"));
        if (MqttStartIndex == INDEX_NONE)
        {
            return false;
        }

        const int32 MqttEndIndex = FindYamlSectionEnd(Lines, MqttStartIndex);
        int32 ClientBlockStartIndex = INDEX_NONE;
        int32 ClientAddrLineIndex = INDEX_NONE;
        FString FoundClientType;

        auto TryApplyClientBlock = [&]() -> bool
        {
            if (ClientAddrLineIndex != INDEX_NONE && FoundClientType == ClientType)
            {
                Lines[ClientAddrLineIndex] = MakeYamlScalarLine(Lines[ClientAddrLineIndex], TEXT("- addr"), NewAddress);
                return true;
            }

            return false;
        };

        for (int32 Index = MqttStartIndex + 1; Index < MqttEndIndex; ++Index)
        {
            FString TrimmedLine = Lines[Index];
            TrimmedLine.TrimStartAndEndInline();

            if (TrimmedLine.StartsWith(TEXT("- ")) || TrimmedLine.StartsWith(TEXT("addr:")))
            {
                if (ClientBlockStartIndex != INDEX_NONE && TryApplyClientBlock())
                {
                    return true;
                }

                ClientBlockStartIndex = Index;
                ClientAddrLineIndex = INDEX_NONE;
                FoundClientType.Reset();

                const FString InlineItem = TrimmedLine.StartsWith(TEXT("- "))
                    ? TrimmedLine.Mid(2).TrimStartAndEnd()
                    : TrimmedLine;
                if (InlineItem.StartsWith(TEXT("addr:")))
                {
                    ClientAddrLineIndex = Index;
                }
                else if (InlineItem.StartsWith(TEXT("type:")))
                {
                    FoundClientType = UnquoteYamlValue(GetYamlValue(InlineItem));
                }
                continue;
            }

            if (ClientBlockStartIndex == INDEX_NONE)
            {
                continue;
            }

            if (TrimmedLine.StartsWith(TEXT("addr:")))
            {
                ClientAddrLineIndex = Index;
            }
            else if (TrimmedLine.StartsWith(TEXT("type:")))
            {
                FoundClientType = UnquoteYamlValue(GetYamlValue(TrimmedLine));
            }
        }

        return ClientBlockStartIndex != INDEX_NONE && TryApplyClientBlock();
    }

    static bool UpdateYamlProjectType(TArray<FString>& Lines, const FString& ProjectType)
    {
        for (FString& Line : Lines)
        {
            FString TrimmedLine = Line;
            TrimmedLine.TrimStartAndEndInline();
            if (TrimmedLine.StartsWith(TEXT("projectType:")))
            {
                Line = MakeYamlScalarLine(Line, TEXT("projectType"), ProjectType);
                return true;
            }
        }

        return false;
    }

    static FString JoinYamlLines(const TArray<FString>& Lines)
    {
        FString Content;
        for (int32 Index = 0; Index < Lines.Num(); ++Index)
        {
            if (Index > 0)
            {
                Content += LINE_TERMINATOR;
            }

            Content += Lines[Index];
        }

        Content += LINE_TERMINATOR;
        return Content;
    }

    static FString NormalizeLineEndingsForCompare(FString Content)
    {
        Content.ReplaceInline(TEXT("\r\n"), TEXT("\n"));
        Content.ReplaceInline(TEXT("\r"), TEXT("\n"));
        return Content;
    }

    static bool SaveYamlLinesToFileVerified(const TArray<FString>& Lines, const FString& FilePath)
    {
        const FString TargetContent = JoinYamlLines(Lines);
        if (FFileHelper::SaveStringToFile(TargetContent, *FilePath, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM))
        {
            return true;
        }

        FString SavedContent;
        return FFileHelper::LoadFileToString(SavedContent, *FilePath) &&
            NormalizeLineEndingsForCompare(SavedContent) == NormalizeLineEndingsForCompare(TargetContent);
    }

    static FString GetDigitalTwinAgvConfigTemplatePath(EGSS_MonitorModeType ProjectMode)
    {
        const FString TemplateDirectory = FPaths::Combine(
            FPaths::ProjectContentDir(),
            TEXT("ConfigTemplate"),
            TEXT("digitalTwinAgv"),
            TEXT("ConfigMode"));

        switch (ProjectMode)
        {
        case EGSS_MonitorModeType::SS_Warehouse:
            return FPaths::Combine(TemplateDirectory, TEXT("config-Warehouse.yaml"));
        case EGSS_MonitorModeType::Agv:
            return FPaths::Combine(TemplateDirectory, TEXT("config-AGV.yaml"));
        case EGSS_MonitorModeType::Mixture:
            return FPaths::Combine(TemplateDirectory, TEXT("config-Mixed.yaml"));
        default:
            return FString();
        }
    }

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

    static void FillEnumOptions(const UEnum* Enum, TArray<FString>& OutEnumOptions, TArray<FString>& OutEnumDisplayOptions)
    {
        OutEnumOptions.Reset();
        OutEnumDisplayOptions.Reset();

        if (Enum == nullptr)
        {
            return;
        }

        FConfigFile EnumDisplayNameConfig;
        const FString ConfigPath = FPaths::ProjectContentDir() / TEXT("ConfigTemplate/EnumDisplayNames.ini");
        EnumDisplayNameConfig.Read(ConfigPath);
        const FConfigFile* RuntimeEnumDisplayNameConfig = EnumDisplayNameConfig.Num() > 0
            ? &EnumDisplayNameConfig
            : nullptr;

        for (int32 Index = 0; Index < Enum->NumEnums(); ++Index)
        {
#if WITH_EDITOR
            if (Enum->HasMetaData(TEXT("Hidden"), Index))
            {
                continue;
            }
#endif

            const FString EnumName = Enum->GetAuthoredNameStringByIndex(Index);
            if (EnumName.EndsWith(TEXT("_MAX")))
            {
                continue;
            }

            OutEnumOptions.Add(EnumName);
            FString DisplayName = GetRuntimeEnumDisplayName(RuntimeEnumDisplayNameConfig, Enum, EnumName);
            if (!DisplayName.IsEmpty())
            {
                DisplayName = UGSSS_FunctionLibrary::Translate(DisplayName);
            }
            else
            {
                DisplayName = Enum->GetDisplayNameTextByIndex(Index).ToString();
            }
            OutEnumDisplayOptions.Add(DisplayName.IsEmpty() ? EnumName : DisplayName);
        }
    }

    static EGSS_StructPropertyValueType GetStructPropertyValueType(
        const FProperty* Property,
        FString& OutStructTypeName,
        TArray<FString>& OutEnumOptions,
        TArray<FString>& OutEnumDisplayOptions)
    {
        OutStructTypeName.Reset();
        OutEnumOptions.Reset();
        OutEnumDisplayOptions.Reset();

        if (Property == nullptr)
        {
            return EGSS_StructPropertyValueType::Unsupported;
        }

        if (CastField<FArrayProperty>(Property))
        {
            return EGSS_StructPropertyValueType::Array;
        }

        if (CastField<FMapProperty>(Property))
        {
            return EGSS_StructPropertyValueType::Map;
        }

        if (CastField<FSetProperty>(Property))
        {
            return EGSS_StructPropertyValueType::Set;
        }

        if (const FEnumProperty* EnumProperty = CastField<FEnumProperty>(Property))
        {
            FillEnumOptions(EnumProperty->GetEnum(), OutEnumOptions, OutEnumDisplayOptions);
            return EGSS_StructPropertyValueType::Enum;
        }

        if (const FByteProperty* ByteProperty = CastField<FByteProperty>(Property))
        {
            if (const UEnum* Enum = ByteProperty->Enum)
            {
                FillEnumOptions(Enum, OutEnumOptions, OutEnumDisplayOptions);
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

    static void FillStructPropertyValueItem(const FProperty* Property, const void* ValuePtr, FGSS_StructPropertyValueItem& OutItem)
    {
        OutItem = FGSS_StructPropertyValueItem();

        if (Property == nullptr)
        {
            return;
        }

        OutItem.TypeName = Property->GetCPPType();
        OutItem.ValueType = GetStructPropertyValueType(
            Property,
            OutItem.StructTypeName,
            OutItem.EnumOptions,
            OutItem.EnumDisplayOptions);

        if (ValuePtr)
        {
            Property->ExportTextItem_Direct(OutItem.ValueString, ValuePtr, nullptr, nullptr, PPF_None);
        }
    }

    static void FillArrayValueItems(const FArrayProperty* ArrayProperty, const void* ArrayPtr, TArray<FGSS_StructPropertyValueItem>& OutItems)
    {
        OutItems.Reset();

        if (ArrayProperty == nullptr || ArrayProperty->Inner == nullptr || ArrayPtr == nullptr)
        {
            return;
        }

        FScriptArrayHelper ArrayHelper(ArrayProperty, ArrayPtr);
        for (int32 Index = 0; Index < ArrayHelper.Num(); ++Index)
        {
            FGSS_StructPropertyValueItem Item;
            FillStructPropertyValueItem(ArrayProperty->Inner, ArrayHelper.GetRawPtr(Index), Item);
            OutItems.Add(Item);
        }
    }

    static void FillMapValueItems(const FMapProperty* MapProperty, const void* MapPtr, TArray<FGSS_StructPropertyMapValueItem>& OutItems)
    {
        OutItems.Reset();

        if (MapProperty == nullptr || MapProperty->KeyProp == nullptr || MapProperty->ValueProp == nullptr || MapPtr == nullptr)
        {
            return;
        }

        FScriptMapHelper MapHelper(MapProperty, MapPtr);
        for (int32 Index = 0; Index < MapHelper.GetMaxIndex(); ++Index)
        {
            if (!MapHelper.IsValidIndex(Index))
            {
                continue;
            }

            FGSS_StructPropertyMapValueItem Item;
            FillStructPropertyValueItem(MapProperty->KeyProp, MapHelper.GetKeyPtr(Index), Item.Key);
            FillStructPropertyValueItem(MapProperty->ValueProp, MapHelper.GetValuePtr(Index), Item.Value);
            OutItems.Add(Item);
        }
    }

    static UGSS_StructPropertyInfoNode* CreateStructPropertyInfoNode(const FGSS_StructPropertyInfo& PropertyInfo)
    {
        UGSS_StructPropertyInfoNode* Node = NewObject<UGSS_StructPropertyInfoNode>(GetTransientPackage());
        if (Node)
        {
            Node->SetPropertyInfo(PropertyInfo);
        }

        return Node;
    }

    static void ReadPropertyNameMap(const UScriptStruct* StructDefinition, const void* StructValue, TMap<FString, FString>& OutPropertyNameMap)
    {
        OutPropertyNameMap.Reset();

        if (StructDefinition == nullptr || StructValue == nullptr)
        {
            return;
        }

        const FMapProperty* MapProperty = nullptr;
        for (TFieldIterator<FProperty> PropertyIt(StructDefinition, EFieldIterationFlags::IncludeSuper); PropertyIt; ++PropertyIt)
        {
            const FProperty* Property = *PropertyIt;
            if (Property && Property->GetAuthoredName() == TEXT("PropertyNameMap"))
            {
                MapProperty = CastField<FMapProperty>(Property);
                break;
            }
        }

        if (MapProperty == nullptr ||
            CastField<FStrProperty>(MapProperty->KeyProp) == nullptr ||
            CastField<FStrProperty>(MapProperty->ValueProp) == nullptr)
        {
            return;
        }

        const void* MapPtr = MapProperty->ContainerPtrToValuePtr<void>(StructValue);
        FScriptMapHelper MapHelper(MapProperty, MapPtr);
        const FStrProperty* KeyProperty = CastFieldChecked<FStrProperty>(MapProperty->KeyProp);
        const FStrProperty* ValueProperty = CastFieldChecked<FStrProperty>(MapProperty->ValueProp);

        for (int32 Index = 0; Index < MapHelper.GetMaxIndex(); ++Index)
        {
            if (!MapHelper.IsValidIndex(Index))
            {
                continue;
            }

            const FString Key = KeyProperty->GetPropertyValue(MapHelper.GetKeyPtr(Index));
            const FString Value = ValueProperty->GetPropertyValue(MapHelper.GetValuePtr(Index));
            if (!Key.IsEmpty())
            {
                OutPropertyNameMap.Add(Key, Value);
            }
        }
    }

    static bool IsEscapedQuote(const FString& Text, int32 QuoteIndex)
    {
        int32 BackslashCount = 0;
        for (int32 Index = QuoteIndex - 1; Index >= 0 && Text[Index] == TEXT('\\'); --Index)
        {
            ++BackslashCount;
        }

        return BackslashCount % 2 != 0;
    }

    static FString UnquotePropertyName(const FString& PropertyName)
    {
        FString Result = PropertyName;
        Result.TrimStartAndEndInline();

        if (Result.Len() >= 2 && Result[0] == TEXT('"') && Result[Result.Len() - 1] == TEXT('"'))
        {
            Result = Result.Mid(1, Result.Len() - 2);
        }

        return Result;
    }

    static bool SplitStructValueString(const FString& InValueString, TArray<TPair<FString, FString>>& OutPropertyValues)
    {
        OutPropertyValues.Reset();

        FString Content = InValueString;
        Content.TrimStartAndEndInline();
        if (Content.Len() < 2 || Content[0] != TEXT('(') || Content[Content.Len() - 1] != TEXT(')'))
        {
            return false;
        }

        Content = Content.Mid(1, Content.Len() - 2);
        int32 SegmentStart = 0;
        int32 AssignmentIndex = INDEX_NONE;
        int32 NestingDepth = 0;
        bool bInQuotedString = false;

        auto AddSegment = [&](int32 SegmentEnd) -> bool
        {
            if (AssignmentIndex == INDEX_NONE)
            {
                return false;
            }

            FString PropertyName = Content.Mid(SegmentStart, AssignmentIndex - SegmentStart);
            FString PropertyValue = Content.Mid(AssignmentIndex + 1, SegmentEnd - AssignmentIndex - 1);
            PropertyName = UnquotePropertyName(PropertyName);
            PropertyValue.TrimStartAndEndInline();

            if (PropertyName.IsEmpty())
            {
                return false;
            }

            OutPropertyValues.Add(TPair<FString, FString>(PropertyName, PropertyValue));
            return true;
        };

        for (int32 Index = 0; Index < Content.Len(); ++Index)
        {
            const TCHAR Character = Content[Index];
            if (Character == TEXT('"') && !IsEscapedQuote(Content, Index))
            {
                bInQuotedString = !bInQuotedString;
                continue;
            }

            if (bInQuotedString)
            {
                continue;
            }

            if (Character == TEXT('(') || Character == TEXT('[') || Character == TEXT('{'))
            {
                ++NestingDepth;
                continue;
            }

            if (Character == TEXT(')') || Character == TEXT(']') || Character == TEXT('}'))
            {
                --NestingDepth;
                if (NestingDepth < 0)
                {
                    return false;
                }
                continue;
            }

            if (Character == TEXT('=') && NestingDepth == 0 && AssignmentIndex == INDEX_NONE)
            {
                AssignmentIndex = Index;
                continue;
            }

            if (Character == TEXT(',') && NestingDepth == 0)
            {
                if (!AddSegment(Index))
                {
                    return false;
                }

                SegmentStart = Index + 1;
                AssignmentIndex = INDEX_NONE;
            }
        }

        return AddSegment(Content.Len());
    }

    static FProperty* FindStructPropertyByImportName(const UScriptStruct* StructDefinition, const FString& PropertyName)
    {
        if (StructDefinition == nullptr || PropertyName.IsEmpty())
        {
            return nullptr;
        }

        if (FProperty* Property = StructDefinition->FindPropertyByName(FName(*PropertyName)))
        {
            return Property;
        }

        for (TFieldIterator<FProperty> PropertyIt(StructDefinition, EFieldIterationFlags::IncludeSuper); PropertyIt; ++PropertyIt)
        {
            FProperty* Property = *PropertyIt;
            if (Property && (Property->GetAuthoredName() == PropertyName || Property->GetName() == PropertyName))
            {
                return Property;
            }
        }

        return nullptr;
    }

    static bool IsQuotedText(const FString& Text)
    {
        return Text.Len() >= 2 && Text[0] == TEXT('"') && Text[Text.Len() - 1] == TEXT('"');
    }

    static FString MakeDelimitedValueString(const FGSS_StructPropertyValueItem& Item)
    {
        FString Value = Item.ValueString;
        Value.TrimStartAndEndInline();

        if (Item.ValueType == EGSS_StructPropertyValueType::String ||
            Item.ValueType == EGSS_StructPropertyValueType::Name ||
            Item.ValueType == EGSS_StructPropertyValueType::Text)
        {
            if (IsQuotedText(Value) ||
                Value.StartsWith(TEXT("NSLOCTEXT(")) ||
                Value.StartsWith(TEXT("LOCTEXT(")) ||
                Value.StartsWith(TEXT("INVTEXT(")))
            {
                return Value;
            }

            return FString::Printf(TEXT("\"%s\""), *Value.ReplaceCharWithEscapedChar());
        }

        return Value;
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

bool UGSSS_FunctionLibrary::UpdateDigitalTwinAgvConfigAddresses(const FString& WarehouseHttp, const FString& WarehouseMqtt, const FString& AGVHttp, const FString& AGVMqtt, const FString& ConfigFilePath, EGSS_MonitorModeType ProjectMode)
{
    if (ConfigFilePath.IsEmpty())
    {
        return false;
    }

    const FString TemplateFilePath = GetDigitalTwinAgvConfigTemplatePath(ProjectMode);
    if (TemplateFilePath.IsEmpty())
    {
        return false;
    }

    TArray<FString> ConfigLines;
    if (!FFileHelper::LoadFileToStringArray(ConfigLines, *TemplateFilePath))
    {
        return false;
    }

    bool bUpdated = false;
    switch (ProjectMode)
    {
    case EGSS_MonitorModeType::SS_Warehouse:
        bUpdated = UpdateYamlSectionAddress(ConfigLines, TEXT("dataCenter"), WarehouseHttp) &&
            UpdateYamlMqttClientAddress(ConfigLines, TEXT("warehouse"), WarehouseMqtt) &&
            UpdateYamlProjectType(ConfigLines, TEXT("warehouse"));
        break;
    case EGSS_MonitorModeType::Agv:
        bUpdated = UpdateYamlSectionAddress(ConfigLines, TEXT("dispatchServer"), AGVHttp) &&
            UpdateYamlMqttClientAddress(ConfigLines, TEXT("agv"), AGVMqtt) &&
            UpdateYamlProjectType(ConfigLines, TEXT("agv"));
        break;
    case EGSS_MonitorModeType::Mixture:
        bUpdated = UpdateYamlSectionAddress(ConfigLines, TEXT("dataCenter"), WarehouseHttp) &&
            UpdateYamlSectionAddress(ConfigLines, TEXT("dispatchServer"), AGVHttp) &&
            UpdateYamlMqttClientAddress(ConfigLines, TEXT("warehouse"), WarehouseMqtt) &&
            UpdateYamlMqttClientAddress(ConfigLines, TEXT("agv"), AGVMqtt) &&
            UpdateYamlProjectType(ConfigLines, TEXT("mixed"));
        break;
    default:
        return false;
    }

    if (!bUpdated)
    {
        return false;
    }

    return SaveYamlLinesToFileVerified(ConfigLines, ConfigFilePath);
}

bool UGSSS_FunctionLibrary::IsMouseOverHitTestableUI()
{
    if (!FSlateApplication::IsInitialized())
    {
        return false;
    }

    FSlateApplication& SlateApplication = FSlateApplication::Get();
    const FVector2D CursorPosition = SlateApplication.GetCursorPos();
    const TArray<TSharedRef<SWindow>> InteractiveWindows = SlateApplication.GetInteractiveTopLevelWindows();
    const FWidgetPath WidgetPath = SlateApplication.LocateWindowUnderMouse(CursorPosition, InteractiveWindows, true);

    if (!WidgetPath.IsValid())
    {
        return false;
    }

    static const FName ObjectWidgetType(TEXT("SObjectWidget"));
    for (int32 WidgetIndex = 0; WidgetIndex < WidgetPath.Widgets.Num(); ++WidgetIndex)
    {
        const FArrangedWidget& ArrangedWidget = WidgetPath.Widgets[WidgetIndex];
        if (ArrangedWidget.Widget->GetType() == ObjectWidgetType)
        {
            return true;
        }
    }

    return false;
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

bool UGSSS_FunctionLibrary::StructValueStringToStruct(const FString& InValueString, int32& OutStruct)
{
    // CustomThunk node placeholder. Blueprint calls execStructValueStringToStruct.
    return false;
}

bool UGSSS_FunctionLibrary::GetStructPropertyInfos(const int32& StructValue, TArray<FGSS_StructPropertyInfo>& OutPropertyInfos)
{
    // CustomThunk node placeholder. Blueprint calls execGetStructPropertyInfos.
    OutPropertyInfos.Reset();
    return false;
}

bool UGSSS_FunctionLibrary::ApplyStructPropertyInfosToStruct(const TArray<FGSS_StructPropertyInfo>& PropertyInfos, int32& OutStruct)
{
    // CustomThunk node placeholder. Blueprint calls execApplyStructPropertyInfosToStruct.
    return false;
}

FString UGSSS_FunctionLibrary::ArrayValueItemsToValueString(const TArray<FGSS_StructPropertyValueItem>& ArrayValueItems)
{
    if (ArrayValueItems.IsEmpty())
    {
        return FString();
    }

    FString ValueString = TEXT("(");
    for (int32 Index = 0; Index < ArrayValueItems.Num(); ++Index)
    {
        if (Index > 0)
        {
            ValueString += TEXT(",");
        }

        ValueString += MakeDelimitedValueString(ArrayValueItems[Index]);
    }
    ValueString += TEXT(")");
    return ValueString;
}

FString UGSSS_FunctionLibrary::MapValueItemsToValueString(const TArray<FGSS_StructPropertyMapValueItem>& MapValueItems)
{
    if (MapValueItems.IsEmpty())
    {
        return TEXT("()");
    }

    FString ValueString = TEXT("(");
    for (int32 Index = 0; Index < MapValueItems.Num(); ++Index)
    {
        if (Index > 0)
        {
            ValueString += TEXT(",");
        }

        ValueString += TEXT("(");
        ValueString += MakeDelimitedValueString(MapValueItems[Index].Key);
        ValueString += TEXT(", ");
        ValueString += MakeDelimitedValueString(MapValueItems[Index].Value);
        ValueString += TEXT(")");
    }
    ValueString += TEXT(")");
    return ValueString;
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

FGSS_StructPropertyInfo UGSS_StructPropertyInfoNode::GetPropertyInfo() const
{
    return PropertyInfo;
}

void UGSS_StructPropertyInfoNode::SetPropertyInfo(const FGSS_StructPropertyInfo& InPropertyInfo)
{
    PropertyInfo = InPropertyInfo;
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

bool UGSSS_FunctionLibrary::StructValueStringToStructInternal(const FString& InValueString, const UScriptStruct* StructDefinition, void* OutStruct)
{
    if (InValueString.IsEmpty() || StructDefinition == nullptr || OutStruct == nullptr)
    {
        return false;
    }

    TArray<TPair<FString, FString>> PropertyValues;
    if (!SplitStructValueString(InValueString, PropertyValues) || PropertyValues.IsEmpty())
    {
        return false;
    }

    bool bSuccess = true;
    for (const TPair<FString, FString>& PropertyValue : PropertyValues)
    {
        FProperty* Property = FindStructPropertyByImportName(StructDefinition, PropertyValue.Key);
        if (Property == nullptr || Property->HasAnyPropertyFlags(CPF_Transient))
        {
            bSuccess = false;
            continue;
        }

        void* ValuePtr = Property->ContainerPtrToValuePtr<void>(OutStruct);
        if (ValuePtr == nullptr)
        {
            bSuccess = false;
            continue;
        }

        if (Property->ImportText_Direct(*PropertyValue.Value, ValuePtr, nullptr, PPF_None) == nullptr)
        {
            bSuccess = false;
        }
    }

    return bSuccess;
}

bool UGSSS_FunctionLibrary::GetStructPropertyInfosInternal(const UScriptStruct* StructDefinition, const void* StructValue, TArray<FGSS_StructPropertyInfo>& OutPropertyInfos)
{
    OutPropertyInfos.Reset();

    if (StructDefinition == nullptr || StructValue == nullptr)
    {
        return false;
    }

    TMap<FString, FString> PropertyNameMap;
    ReadPropertyNameMap(StructDefinition, StructValue, PropertyNameMap);

    for (TFieldIterator<FProperty> PropertyIt(StructDefinition, EFieldIterationFlags::IncludeSuper); PropertyIt; ++PropertyIt)
    {
        const FProperty* Property = *PropertyIt;
        if (Property == nullptr || Property->HasAnyPropertyFlags(CPF_Transient))
        {
            continue;
        }

        FGSS_StructPropertyInfo PropertyInfo;
        PropertyInfo.PropertyName = Property->GetAuthoredName();
        PropertyInfo.InternalPropertyName = Property->GetName();
        if (PropertyInfo.PropertyName == TEXT("PropertyNameMap"))
        {
            continue;
        }

        const FString* MappedDisplayName = PropertyNameMap.Find(PropertyInfo.PropertyName);
        PropertyInfo.DisplayName = FText::FromString(MappedDisplayName && !MappedDisplayName->IsEmpty() ? *MappedDisplayName : PropertyInfo.PropertyName);
        PropertyInfo.TypeName = Property->GetCPPType();
        PropertyInfo.ValueType = GetStructPropertyValueType(
            Property,
            PropertyInfo.StructTypeName,
            PropertyInfo.EnumOptions,
            PropertyInfo.EnumDisplayOptions);

        const void* ValuePtr = Property->ContainerPtrToValuePtr<void>(StructValue);
        if (ValuePtr)
        {
            Property->ExportTextItem_Direct(PropertyInfo.ValueString, ValuePtr, nullptr, nullptr, PPF_None);
            if (const FArrayProperty* ArrayProperty = CastField<FArrayProperty>(Property))
            {
                FillArrayValueItems(ArrayProperty, ValuePtr, PropertyInfo.ArrayValueItems);
            }
            else if (const FMapProperty* MapProperty = CastField<FMapProperty>(Property))
            {
                FillMapValueItems(MapProperty, ValuePtr, PropertyInfo.MapValueItems);
            }
            else if (PropertyInfo.ValueType == EGSS_StructPropertyValueType::Struct)
            {
                const FStructProperty* StructProperty = CastField<FStructProperty>(Property);
                if (StructProperty && StructProperty->Struct)
                {
                    TArray<FGSS_StructPropertyInfo> ChildPropertyInfos;
                    if (GetStructPropertyInfosInternal(StructProperty->Struct, ValuePtr, ChildPropertyInfos))
                    {
                        for (const FGSS_StructPropertyInfo& ChildPropertyInfo : ChildPropertyInfos)
                        {
                            if (UGSS_StructPropertyInfoNode* ChildNode = CreateStructPropertyInfoNode(ChildPropertyInfo))
                            {
                                PropertyInfo.StructPropertyInfos.Add(ChildNode);
                            }
                        }
                    }
                }
            }
        }

        OutPropertyInfos.Add(PropertyInfo);
    }

    return true;
}

bool UGSSS_FunctionLibrary::ApplyStructPropertyInfosToStructInternal(const TArray<FGSS_StructPropertyInfo>& PropertyInfos, const UScriptStruct* StructDefinition, void* OutStruct)
{
    if (StructDefinition == nullptr || OutStruct == nullptr)
    {
        return false;
    }

    bool bSuccess = true;
    for (const FGSS_StructPropertyInfo& PropertyInfo : PropertyInfos)
    {
        if (PropertyInfo.PropertyName.IsEmpty() ||
            PropertyInfo.PropertyName == TEXT("PropertyNameMap") ||
            PropertyInfo.ValueType == EGSS_StructPropertyValueType::Unsupported)
        {
            continue;
        }

        const FString LookupPropertyName = PropertyInfo.InternalPropertyName.IsEmpty() ? PropertyInfo.PropertyName : PropertyInfo.InternalPropertyName;
        FProperty* Property = StructDefinition->FindPropertyByName(FName(*LookupPropertyName));
        if (Property == nullptr || Property->HasAnyPropertyFlags(CPF_Transient))
        {
            bSuccess = false;
            continue;
        }

        void* ValuePtr = Property->ContainerPtrToValuePtr<void>(OutStruct);
        if (ValuePtr == nullptr)
        {
            bSuccess = false;
            continue;
        }

        if (PropertyInfo.ValueType == EGSS_StructPropertyValueType::Struct && !PropertyInfo.StructPropertyInfos.IsEmpty())
        {
            const FStructProperty* StructProperty = CastField<FStructProperty>(Property);
            if (StructProperty == nullptr || StructProperty->Struct == nullptr)
            {
                bSuccess = false;
                continue;
            }

            TArray<FGSS_StructPropertyInfo> ChildPropertyInfos;
            ChildPropertyInfos.Reserve(PropertyInfo.StructPropertyInfos.Num());
            for (const UGSS_StructPropertyInfoNode* ChildNode : PropertyInfo.StructPropertyInfos)
            {
                if (ChildNode)
                {
                    ChildPropertyInfos.Add(ChildNode->GetPropertyInfo());
                }
            }

            if (!ApplyStructPropertyInfosToStructInternal(ChildPropertyInfos, StructProperty->Struct, ValuePtr))
            {
                bSuccess = false;
            }
            continue;
        }

        FString ValueString = PropertyInfo.ValueString;
        if (PropertyInfo.ValueType == EGSS_StructPropertyValueType::Array)
        {
            ValueString = ArrayValueItemsToValueString(PropertyInfo.ArrayValueItems);
        }
        else if (PropertyInfo.ValueType == EGSS_StructPropertyValueType::Map)
        {
            ValueString = MapValueItemsToValueString(PropertyInfo.MapValueItems);
        }

        if (Property->ImportText_Direct(*ValueString, ValuePtr, nullptr, PPF_None) == nullptr)
        {
            bSuccess = false;
        }
    }

    return bSuccess;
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

DEFINE_FUNCTION(UGSSS_FunctionLibrary::execStructValueStringToStruct)
{
    P_GET_PROPERTY(FStrProperty, InValueString);

    Stack.MostRecentProperty = nullptr;
    Stack.StepCompiledIn<FStructProperty>(nullptr);
    void* StructPtr = Stack.MostRecentPropertyAddress;
    const FStructProperty* StructProperty = CastField<FStructProperty>(Stack.MostRecentProperty);

    P_FINISH;

    const bool bSuccess = StructProperty && StructPtr
        ? StructValueStringToStructInternal(InValueString, StructProperty->Struct, StructPtr)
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

DEFINE_FUNCTION(UGSSS_FunctionLibrary::execApplyStructPropertyInfosToStruct)
{
    P_GET_TARRAY_REF(FGSS_StructPropertyInfo, PropertyInfos);

    Stack.MostRecentProperty = nullptr;
    Stack.StepCompiledIn<FStructProperty>(nullptr);
    void* StructPtr = Stack.MostRecentPropertyAddress;
    const FStructProperty* StructProperty = CastField<FStructProperty>(Stack.MostRecentProperty);

    P_FINISH;

    const bool bSuccess = StructProperty && StructPtr
        ? ApplyStructPropertyInfosToStructInternal(PropertyInfos, StructProperty->Struct, StructPtr)
        : false;
    *(bool*)RESULT_PARAM = bSuccess;
}
