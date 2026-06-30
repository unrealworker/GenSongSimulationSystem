// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "../Components/LanguageComponent.h"
#include "GSS_GameModeBase.generated.h"

UENUM(BlueprintType)
enum class EGSS_FlowState : uint8
{
	Inbound = 0 UMETA(DisplayName="入库"),
	Outbound = 1 UMETA(DisplayName="出库")
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnGSSFlowStateChanged, EGSS_FlowState, NewFlowState);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnGSSTimeFactorChanged, float, NewTimeFactor);

UCLASS(Blueprintable)
class GS_SIMULATIONSYSTEM_API AGSS_GameModeBase : public AGameModeBase
{
	GENERATED_BODY()

public:
	AGSS_GameModeBase();

	UFUNCTION(BlueprintCallable, Category = "GSS|Language")
	bool SetLanguage(EGSS_LanguageType NewLanguage);

	UFUNCTION(BlueprintPure, Category = "GSS|Language")
	EGSS_LanguageType GetLanguage() const;

	UFUNCTION(BlueprintCallable, Category = "GSS|Language")
	FString GetTranslate(const FString& ChineseText, EGSS_LanguageType TargetLanguage) const;

	UFUNCTION(BlueprintPure, Category = "GSS|Language")
	FString Translate(const FString& ChineseText) const;

	UFUNCTION(BlueprintCallable, Category = "GSS|Language")
	bool SaveLanguage() const;

	UFUNCTION(BlueprintPure, Category = "GSS|Language")
	ULanguageComponent* GetLanguageComponent() const;

	UFUNCTION(BlueprintCallable, Category = "GSS|Time")
	float GetTimeFactor() const { return TimeFactor; }

	UFUNCTION(BlueprintCallable, Category = "GSS|Flow")
	void SetFlowState(EGSS_FlowState NewFlowState);

	UFUNCTION(BlueprintPure, Category = "GSS|Flow")
	EGSS_FlowState GetFlowState() const { return FlowState; }

	UPROPERTY(BlueprintAssignable, Category = "GSS|Flow")
	FOnGSSFlowStateChanged OnFlowStateChanged;

	UPROPERTY(BlueprintAssignable, Category = "GSS|Time")
	FOnGSSTimeFactorChanged OnTimeFactorChanged;

protected:
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "GSS|Language")
	TObjectPtr<ULanguageComponent> LanguageComponent;

	UPROPERTY(EditAnywhere, BlueprintGetter=GetFlowState, BlueprintSetter=SetFlowState, Category = "GSS|Flow", meta=(DisplayName="流程状态"))
	EGSS_FlowState FlowState = EGSS_FlowState::Outbound;
	
	UFUNCTION(BlueprintCallable, Category = "GSS|Time")
	void SetTimeFactor(float NewTimeFactor);
	//时间系数，控制倍速
	float TimeFactor = 1.;

private:
	void NotifyFlowStateReceivers(EGSS_FlowState NewFlowState);
};
