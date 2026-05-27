// Fill out your copyright notice in the Description page of Project Settings.


#include "../Library/GSSS_FunctionLibrary.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Components/ActorComponent.h"
#include "Components/MeshComponent.h"
#include "GameFramework/GameUserSettings.h"
#include "../GamePlay/GSS_GameModeBase.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/UnrealType.h"


//拷贝Actor所用函数功能
namespace
{
    static bool ShouldDuplicateReferencedObject(const UObject* ReferencedObject, const UObject* SourceOwner)
    {
        if (!IsValid(ReferencedObject) || !IsValid(SourceOwner))
        {
            return false;
        }

        if (ReferencedObject->IsA<AActor>() || ReferencedObject->IsA<UActorComponent>())
        {
            return false;
        }

        if (ReferencedObject->HasAnyFlags(RF_ClassDefaultObject | RF_ArchetypeObject | RF_DefaultSubObject))
        {
            return false;
        }

        return ReferencedObject->GetOuter() == SourceOwner;
    }

    static UObject* DuplicateReferencedObject(
        UObject* ReferencedObject,
        UObject* NewOwner,
        TMap<const UObject*, UObject*>& DuplicatedObjectMap);

    static void DuplicateInstancedObjectProperties(
        UObject* SourceObject,
        UObject* TargetObject,
        TMap<const UObject*, UObject*>& DuplicatedObjectMap)
    {
        if (!IsValid(SourceObject) || !IsValid(TargetObject))
        {
            return;
        }

        for (TFieldIterator<FProperty> PropertyIt(SourceObject->GetClass(), EFieldIterationFlags::IncludeSuper); PropertyIt; ++PropertyIt)
        {
            FProperty* Property = *PropertyIt;
            if (Property == nullptr)
            {
                continue;
            }

            if (FObjectProperty* ObjectProperty = CastField<FObjectProperty>(Property))
            {
                UObject* SourceValue = ObjectProperty->GetObjectPropertyValue_InContainer(SourceObject);
                if (!ShouldDuplicateReferencedObject(SourceValue, SourceObject))
                {
                    continue;
                }

                UObject* NewValue = DuplicateReferencedObject(SourceValue, TargetObject, DuplicatedObjectMap);
                if (IsValid(NewValue))
                {
                    ObjectProperty->SetObjectPropertyValue_InContainer(TargetObject, NewValue);
                }
                continue;
            }

            if (FArrayProperty* ArrayProperty = CastField<FArrayProperty>(Property))
            {
                FObjectProperty* InnerObjectProperty = CastField<FObjectProperty>(ArrayProperty->Inner);
                if (InnerObjectProperty == nullptr)
                {
                    continue;
                }

                FScriptArrayHelper SourceArrayHelper(ArrayProperty, ArrayProperty->ContainerPtrToValuePtr<void>(SourceObject));
                FScriptArrayHelper TargetArrayHelper(ArrayProperty, ArrayProperty->ContainerPtrToValuePtr<void>(TargetObject));
                const int32 Num = FMath::Min(SourceArrayHelper.Num(), TargetArrayHelper.Num());
                for (int32 Index = 0; Index < Num; ++Index)
                {
                    UObject* SourceValue = InnerObjectProperty->GetObjectPropertyValue(SourceArrayHelper.GetRawPtr(Index));
                    if (!ShouldDuplicateReferencedObject(SourceValue, SourceObject))
                    {
                        continue;
                    }

                    UObject* NewValue = DuplicateReferencedObject(SourceValue, TargetObject, DuplicatedObjectMap);
                    if (IsValid(NewValue))
                    {
                        InnerObjectProperty->SetObjectPropertyValue(TargetArrayHelper.GetRawPtr(Index), NewValue);
                    }
                }
            }
        }
    }

    static UObject* DuplicateReferencedObject(
        UObject* ReferencedObject,
        UObject* NewOwner,
        TMap<const UObject*, UObject*>& DuplicatedObjectMap)
    {
        if (!IsValid(ReferencedObject) || !IsValid(NewOwner))
        {
            return nullptr;
        }

        if (UObject** ExistingObject = DuplicatedObjectMap.Find(ReferencedObject))
        {
            return *ExistingObject;
        }

        UObject* ExistingOwnedObject = StaticFindObjectFast(
            UObject::StaticClass(),
            NewOwner,
            ReferencedObject->GetFName(),
            false);
        if (IsValid(ExistingOwnedObject) && ExistingOwnedObject->GetClass() == ReferencedObject->GetClass())
        {
            DuplicatedObjectMap.Add(ReferencedObject, ExistingOwnedObject);
            DuplicateInstancedObjectProperties(ReferencedObject, ExistingOwnedObject, DuplicatedObjectMap);
            return ExistingOwnedObject;
        }

        UObject* NewObject = DuplicateObject<UObject>(ReferencedObject, NewOwner);
        if (!IsValid(NewObject))
        {
            return nullptr;
        }

        DuplicatedObjectMap.Add(ReferencedObject, NewObject);
        DuplicateInstancedObjectProperties(ReferencedObject, NewObject, DuplicatedObjectMap);
        return NewObject;
    }

    static void DuplicateNestedRuntimeObjects(AActor* OriginalActor, AActor* NewActor)
    {
        if (!IsValid(OriginalActor) || !IsValid(NewActor))
        {
            return;
        }

        TMap<const UObject*, UObject*> DuplicatedObjectMap;
        DuplicatedObjectMap.Add(OriginalActor, NewActor);

        DuplicateInstancedObjectProperties(OriginalActor, NewActor, DuplicatedObjectMap);

        TArray<UActorComponent*> OriginalComponents;
        OriginalActor->GetComponents(OriginalComponents);

        TArray<UActorComponent*> NewComponents;
        NewActor->GetComponents(NewComponents);

        TMap<FName, UActorComponent*> NewComponentByName;
        for (UActorComponent* NewComponent : NewComponents)
        {
            if (IsValid(NewComponent))
            {
                NewComponentByName.Add(NewComponent->GetFName(), NewComponent);
            }
        }

        for (UActorComponent* OriginalComponent : OriginalComponents)
        {
            if (!IsValid(OriginalComponent))
            {
                continue;
            }

            UActorComponent* const* NewComponentPtr = NewComponentByName.Find(OriginalComponent->GetFName());
            if (NewComponentPtr == nullptr || !IsValid(*NewComponentPtr))
            {
                continue;
            }

            DuplicatedObjectMap.Add(OriginalComponent, *NewComponentPtr);
            DuplicateInstancedObjectProperties(OriginalComponent, *NewComponentPtr, DuplicatedObjectMap);
        }
    }

}

AActor* UGSSS_FunctionLibrary::DuplicateActorRuntime(
    AActor* OriginalActor,
    const FTransform& SpawnTransform,
    bool bUseOverrideTransform)
{
    if (!IsValid(OriginalActor))
    {
        return nullptr;
    }

    UWorld* World = OriginalActor->GetWorld();
    if (!IsValid(World))
    {
        return nullptr;
    }

    FActorSpawnParameters SpawnParameters;
    SpawnParameters.Template = OriginalActor;
    SpawnParameters.OverrideLevel = OriginalActor->GetLevel();
    SpawnParameters.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    SpawnParameters.bDeferConstruction = true;
    SpawnParameters.Name = MakeUniqueObjectName(
        OriginalActor->GetLevel(),
        OriginalActor->GetClass(),
        OriginalActor->GetFName());

    const FTransform& FinalTransform = bUseOverrideTransform
        ? SpawnTransform
        : OriginalActor->GetActorTransform();

    AActor* NewActor = World->SpawnActor<AActor>(
        OriginalActor->GetClass(),
        FinalTransform,
        SpawnParameters);

    if (!IsValid(NewActor))
    {
        return nullptr;
    }

    DuplicateNestedRuntimeObjects(OriginalActor, NewActor);
    NewActor->FinishSpawning(FinalTransform, false);
    return NewActor;
}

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
