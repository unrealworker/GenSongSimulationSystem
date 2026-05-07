// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "PackageGeneratorBase.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnPackageGeneratorFinished, float, ElapsedTime, int32, PackageCount);

UCLASS(Abstract)
class GS_SIMULATIONSYSTEM_API APackageGeneratorBase : public AActor
{
	GENERATED_BODY()

public:
	// 货物生成器公共基类：负责共享状态、模拟时间和公共事件。
	APackageGeneratorBase();

	// 设置模拟时间缩放系数，供各子类的时间逻辑使用。
	UFUNCTION(BlueprintCallable, Category="PackageGenerator")
	virtual void SetTimeDilationScale(float NewTimeDilationScale = 1.0f);

	// 返回生成器配置的最大货物数量。
	UFUNCTION(BlueprintPure, Category="PackageGenerator")
	int32 GetMaxPackageNumber() const;

	// 返回生成器当前记录的货物数量。
	UFUNCTION(BlueprintPure, Category="PackageGenerator")
	int32 GetNowPackageNumber() const;

	// 返回当前生成器是否已经完成初始化。
	UFUNCTION(BlueprintPure, Category="PackageGenerator")
	bool IsGeneratorInitialized() const;

	// 返回从初始化开始累计的模拟时间。
	UFUNCTION(BlueprintPure, Category="PackageGenerator")
	float GetElapsedSimulatedTime() const;

	// 按照具体子类规则增加货物数量。
	UFUNCTION(BlueprintCallable, BlueprintNativeEvent, Category="PackageGenerator")
	void AddPackage(int32 Count = 1);
	virtual void AddPackage_Implementation(int32 Count) PURE_VIRTUAL(APackageGeneratorBase::AddPackage_Implementation, );

	// 按照具体子类规则减少货物数量。
	UFUNCTION(BlueprintCallable, BlueprintNativeEvent, Category="PackageGenerator")
	void RemovePackage(int32 Count = 1);
	virtual void RemovePackage_Implementation(int32 Count) PURE_VIRTUAL(APackageGeneratorBase::RemovePackage_Implementation, );

	UPROPERTY(BlueprintAssignable, Category="PackageGenerator")
	FOnPackageGeneratorFinished OnPackageGeneratorFinished;

protected:
	// 处理基类启动时的公共逻辑。
	virtual void BeginPlay() override;

	// 提供给具体子类的公共初始化入口。
	void InitializeGeneratorState(int32 InMaxPackageNumber = 0, int32 InNowPackageNumber = 0);
	// 设置当前货物数量，并通知子类数量已发生变化。
	void SetNowPackageNumber(int32 InNowPackageNumber);
	// 公共初始化完成后回调，供子类扩展。
	virtual void HandleGeneratorInitialized();
	// 当前货物数量变化时回调，供子类刷新自身逻辑。
	virtual void HandlePackageCountChanged();
	// 时间缩放系数变化后回调，供子类重算时间相关逻辑。
	virtual void HandleTimeDilationScaleChanged();
	// 广播公共完成事件，并附带当前模拟耗时和数量信息。
	void BroadcastGeneratorFinished(int32 PackageCount);
	// 返回内部使用的累计模拟时间。
	float GetElapsedTimeSinceInitialized() const;

	UPROPERTY(BlueprintReadWrite,Category="PackageGenerator")
	int32 MaxPackageNumber = 0;
	UPROPERTY(BlueprintReadWrite,Category="PackageGenerator")
	int32 NowPackageNumber = 0;

	UPROPERTY(BlueprintReadWrite, Category="PackageGenerator")
	float TimeDilationScale = 1.0f;

	bool bIsGeneratorInitialized = false;
	float ElapsedSimulatedTimeSeconds = 0.0f;
	
public:
	// 在初始化后每帧推进公共模拟时间。
	virtual void Tick(float DeltaTime) override;
};
