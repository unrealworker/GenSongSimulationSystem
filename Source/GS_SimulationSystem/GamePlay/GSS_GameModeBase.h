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

	UFUNCTION(BlueprintCallable, Category = "GS|Flow")
	void SetFlowState(EGSS_FlowState NewFlowState);

	UFUNCTION(BlueprintPure, Category = "GS|Flow")
	EGSS_FlowState GetFlowState() const { return FlowState; }

	UPROPERTY(BlueprintAssignable, Category = "GS|Flow")
	FOnGSSFlowStateChanged OnFlowStateChanged;

protected:
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "GS|Language")
	TObjectPtr<ULanguageComponent> LanguageComponent;

	UPROPERTY(EditAnywhere, BlueprintGetter=GetFlowState, BlueprintSetter=SetFlowState, Category = "GS|Flow", meta=(DisplayName="流程状态"))
	EGSS_FlowState FlowState = EGSS_FlowState::Outbound;
	
	UFUNCTION(BlueprintCallable, Category = "GS|Time")
	void SetTimeFactor(float NewTimeFactor);
	//时间系数，控制倍速
	float TimeFactor = 1.;

private:
	void NotifyFlowStateReceivers(EGSS_FlowState NewFlowState);
};
