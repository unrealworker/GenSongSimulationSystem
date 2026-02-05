// Fill out your copyright notice in the Description page of Project Settings.


#include "SWP_ConfigSubsystem.h"

void USWP_ConfigSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	
	FString ConfigFilePath = FPaths::ProjectDir() / TEXT("SWPConfig.ini");
	if (!FPaths::FileExists(ConfigFilePath))
		return;
	
	GConfig->GetFloat(TEXT("SWPTaskController"), TEXT("TimeSpace"), TimeSpace, ConfigFilePath);
	GConfig->GetFloat(TEXT("SWPTaskController"), TEXT("Overtime"), Overtime, ConfigFilePath);
	GConfig->GetFloat(TEXT("SWPTaskController"), TEXT("PakScale"), PakScale, ConfigFilePath);
	GConfig->GetFloat(TEXT("SWPTaskController"), TEXT("PakRadius"), PakRadius, ConfigFilePath);
	
	GConfig->GetInt(TEXT("SWP_HTTPController"), TEXT("HttpPakColumnOffset"), HttpPakColumnOffset, ConfigFilePath);
	GConfig->GetInt(TEXT("SWP_HTTPController"), TEXT("HttpPakLayerOffset"), HttpPakLayerOffset, ConfigFilePath);
	
	GConfig->GetBool(TEXT("SWPDebug"), TEXT("bDebug1"), bDebug1, ConfigFilePath);
	GConfig->GetBool(TEXT("SWPDebug"), TEXT("bDebug2"), bDebug2, ConfigFilePath);
	GConfig->GetBool(TEXT("SWPDebug"), TEXT("bDebug3"), bDebug3, ConfigFilePath);
	GConfig->GetBool(TEXT("SWPDebug"), TEXT("bDebug4"), bDebug4, ConfigFilePath);
	GConfig->GetBool(TEXT("SWPDebug"), TEXT("bDebug5"), bDebug5, ConfigFilePath);
	GConfig->GetBool(TEXT("SWPDebug"), TEXT("bDebug6"), bDebug6, ConfigFilePath);
	GConfig->GetBool(TEXT("SWPDebug"), TEXT("bDebug7"), bDebug7, ConfigFilePath);
	GConfig->GetBool(TEXT("SWPDebug"), TEXT("bDebug8"), bDebug8, ConfigFilePath);
}
