// Fill out your copyright notice in the Description page of Project Settings.

#include "GSS_GameModeBase.h"

#include "EngineUtils.h"
#include "GameFramework/Actor.h"
#include "../Interface/FlowStateReceiverInterface.h"

AGSS_GameModeBase::AGSS_GameModeBase()
{
	LanguageComponent = CreateDefaultSubobject<ULanguageComponent>(TEXT("LanguageComponent"));
}

bool AGSS_GameModeBase::SetLanguage(EGSS_LanguageType NewLanguage)
{
	return LanguageComponent != nullptr ? LanguageComponent->SetLanguage(NewLanguage) : false;
}

EGSS_LanguageType AGSS_GameModeBase::GetLanguage() const
{
	return LanguageComponent != nullptr ? LanguageComponent->GetLanguage() : EGSS_LanguageType::Chinese;
}

FString AGSS_GameModeBase::GetTranslate(const FString& ChineseText, EGSS_LanguageType TargetLanguage) const
{
	return LanguageComponent != nullptr ? LanguageComponent->GetTranslate(ChineseText, TargetLanguage) : ChineseText;
}

FString AGSS_GameModeBase::Translate(const FString& ChineseText) const
{
	return LanguageComponent != nullptr ? LanguageComponent->Translate(ChineseText) : ChineseText;
}

bool AGSS_GameModeBase::SaveLanguage() const
{
	return LanguageComponent != nullptr ? LanguageComponent->SaveLanguage() : false;
}

ULanguageComponent* AGSS_GameModeBase::GetLanguageComponent() const
{
	return LanguageComponent;
}

void AGSS_GameModeBase::SetTimeFactor(float NewTimeFactor)
{
	const float ClampedTimeFactor = FMath::Clamp(NewTimeFactor, 0.1f, 5.0f);
	if (FMath::IsNearlyEqual(TimeFactor, ClampedTimeFactor))
	{
		return;
	}

	TimeFactor = ClampedTimeFactor;
	OnTimeFactorChanged.Broadcast(TimeFactor);
}

void AGSS_GameModeBase::SetFlowState(EGSS_FlowState NewFlowState)
{
	if (FlowState == NewFlowState)
	{
		//没改变但也要广播
		NotifyFlowStateReceivers(FlowState);
		return;
	}

	FlowState = NewFlowState;
	OnFlowStateChanged.Broadcast(FlowState);
	NotifyFlowStateReceivers(FlowState);
}

void AGSS_GameModeBase::NotifyFlowStateReceivers(EGSS_FlowState NewFlowState)
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	for (TActorIterator<AActor> It(World); It; ++It)
	{
		AActor* Actor = *It;
		if (IsValid(Actor) && Actor->GetClass()->ImplementsInterface(UFlowStateReceiverInterface::StaticClass()))
		{
			IFlowStateReceiverInterface::Execute_ReceiveFlowStateChanged(Actor, NewFlowState);
		}
	}
}
