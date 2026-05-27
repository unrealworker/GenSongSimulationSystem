// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "../Components/LanguageComponent.h"
#include "GSS_GameModeBase.generated.h"

UCLASS(Blueprintable)
class GS_SIMULATIONSYSTEM_API AGSS_GameModeBase : public AGameModeBase
{
	GENERATED_BODY()

public:
	AGSS_GameModeBase();

	UFUNCTION(BlueprintCallable, Category = "GS|Language")
	bool SetLanguage(EGSS_LanguageType NewLanguage);

	UFUNCTION(BlueprintPure, Category = "GS|Language")
	EGSS_LanguageType GetLanguage() const;

	UFUNCTION(BlueprintCallable, Category = "GS|Language")
	FString GetTranslate(const FString& ChineseText, EGSS_LanguageType TargetLanguage) const;

	UFUNCTION(BlueprintPure, Category = "GS|Language")
	FString Translate(const FString& ChineseText) const;

	UFUNCTION(BlueprintCallable, Category = "GS|Language")
	bool SaveLanguage() const;

	UFUNCTION(BlueprintPure, Category = "GS|Language")
	ULanguageComponent* GetLanguageComponent() const;

	UFUNCTION(BlueprintCallable, Category = "GS|Time")
	float GetTimeFactor() const { return TimeFactor; }

protected:
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "GS|Language")
	TObjectPtr<ULanguageComponent> LanguageComponent;
	
	UFUNCTION(BlueprintCallable, Category = "GS|Time")
	void SetTimeFactor(float NewTimeFactor);
	//时间系数，控制倍速
	float TimeFactor = 1.;
};
