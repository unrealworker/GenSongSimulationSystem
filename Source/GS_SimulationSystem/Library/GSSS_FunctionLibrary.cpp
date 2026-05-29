// Fill out your copyright notice in the Description page of Project Settings.


#include "../Library/GSSS_FunctionLibrary.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/GameUserSettings.h"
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
