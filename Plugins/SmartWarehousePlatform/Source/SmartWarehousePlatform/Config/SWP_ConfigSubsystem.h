// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "SWP_ConfigSubsystem.generated.h"

/**
 * 
 */
UCLASS()
class SMARTWAREHOUSEPLATFORM_API USWP_ConfigSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()
	
public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	
	//SWPTaskController
	//数据插值时间间隔
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "SWPTaskController")
	float TimeSpace = 1.f;
	//超时时间
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "SWPTaskController")
	float Overtime = 3600.f;
	//物料缩放
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "SWPTaskController")
	float PakScale = 1.f;
	//物料半径
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "SWPTaskController")
	float PakRadius = 75.f;
	
	//SWP_HTTPController
	//Http库位列偏移
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "SWPTaskController")
	int HttpPakColumnOffset = 0;
	//Http库位层偏移
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "SWPTaskController")
	int HttpPakLayerOffset = 0;
	
	//SWPDebug
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "SWPDebug")
	bool bDebug1 = false;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "SWPDebug")
	bool bDebug2 = false;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "SWPDebug")
	bool bDebug3 = false;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "SWPDebug")
	bool bDebug4 = false;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "SWPDebug")
	bool bDebug5 = false;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "SWPDebug")
	bool bDebug6 = false;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "SWPDebug")
	bool bDebug7 = false;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "SWPDebug")
	bool bDebug8 = false;
};
