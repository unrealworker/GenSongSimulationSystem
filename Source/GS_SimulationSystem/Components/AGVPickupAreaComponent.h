// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "AGVPickupAreaComponent.generated.h"

enum class ESWP_WarehouseObjectType : uint8;
/*
 * 定义AGV取货区域的组件
 */
UCLASS(ClassGroup=(Custom), meta=(BlueprintSpawnableComponent))
class GS_SIMULATIONSYSTEM_API UAGVPickupAreaComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	// Sets default values for this component's properties
	UAGVPickupAreaComponent();

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GSS")
	ESWP_WarehouseObjectType WarehouseObjectType;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GSS")
	TMap<FString,FVector> PickupAreaPointsMap;
	
	// 添加或更新一个取货区域点位，Code 为点位编号，WorldLocation 为点位世界坐标。
	UFUNCTION(BlueprintCallable, Category = "GSS")
	void AddPickupAreaPoints(const FString& Code, const FVector WorldLocation);

	// 清空当前记录的所有取货区域点位。
	UFUNCTION(BlueprintCallable, Category = "GSS")
	void ClearPickupAreaPoints();

	// 获取当前取货区域点位表，并输出该组件对应的仓储对象类型。
	UFUNCTION(BlueprintCallable, Category = "GSS")
	TMap<FString, FVector> GetPickupAreaPoints(ESWP_WarehouseObjectType& OutWarehouseObjectType)
	{
		OutWarehouseObjectType = WarehouseObjectType;
		return PickupAreaPointsMap;
	}

protected:
	// Called when the game starts
	virtual void BeginPlay() override;

public:
	// Called every frame
	virtual void TickComponent(float DeltaTime, ELevelTick TickType,
	                           FActorComponentTickFunction* ThisTickFunction) override;
};
