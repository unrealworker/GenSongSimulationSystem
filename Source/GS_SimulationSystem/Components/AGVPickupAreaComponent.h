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
	
	UFUNCTION(BlueprintCallable, Category = "GSS")
	void AddPickupAreaPoints(const FString& Code, const FVector WorldLocation);
	UFUNCTION(BlueprintCallable, Category = "GSS")
	void ClearPickupAreaPoints();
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
