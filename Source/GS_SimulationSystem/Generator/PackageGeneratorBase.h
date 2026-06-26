// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "../Interface/EditorActorCustomParamInterface.h"
#include "PackageGeneratorBase.generated.h"

class USphereComponent;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnPackageGeneratorFinished, float, ElapsedTime, int32, PackageCount);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnPackageNumberChanged, int32, PreviousPackageNumber, int32, CurrentPackageNumber);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnPackageTaskNumberChanged, int32, PreviousTaskNumber, int32, CurrentTaskNumber);

USTRUCT(BlueprintType)
struct FPackageTransportTask
{
	GENERATED_BODY()
	
	UPROPERTY(BlueprintReadOnly, EditAnywhere, Category="PackageTask")
	int32 TaskID = 0;
	UPROPERTY(BlueprintReadOnly, EditAnywhere, Category="PackageTask")
	int32 TaskType = 2;
	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category="PackageTask")
	int32 StartPoint = 1000;
	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category="PackageTask")
	int32 StartMapId = 0;
	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category="PackageTask")
	int32 EndPoint = 0;
	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category="PackageTask")
	int32 EndMapId = 0;
	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category="PackageTask")
	int32 TransportPackageNumber = 0;

	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category="PackageTask")
	int32 PalletType = 1;
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnPackageTaskCreated, const FPackageTransportTask&, CreatedTask);

UCLASS(Abstract)
class GS_SIMULATIONSYSTEM_API APackageGeneratorBase : public AActor,public IEditorActorCustomParamInterface
{
	GENERATED_BODY()

public:
	// 货物生成器公共基类：负责共享状态、模拟时间和公共事件。
	APackageGeneratorBase();

	// 设置模拟时间缩放系数，供各子类的时间逻辑使用。
	UFUNCTION(BlueprintCallable, Category="PackageGenerator")
	virtual void SetTimeDilationScale(float NewTimeDilationScale = 1.0f);

	UFUNCTION(BlueprintCallable, Category="PackageGenerator")
	void SetOverlapSphereRadius(float NewRadius);

	UFUNCTION(BlueprintPure, Category="PackageGenerator")
	float GetOverlapSphereRadius() const;

	// 返回生成器配置的最大货物数量。
	UFUNCTION(BlueprintPure, Category="PackageGenerator")
	int32 GetMaxPackageNumber() const;

	// 返回生成器当前记录的货物数量。
	UFUNCTION(BlueprintPure, Category="PackageGenerator")
	int32 GetNowPackageNumber() const;

	UFUNCTION(BlueprintCallable, BlueprintNativeEvent, Category="PackageGenerator")
	int32 FindPackageGeneratorCustomParam(const FString& Key) const;
	virtual int32 FindPackageGeneratorCustomParam_Implementation(const FString& Key) const;

	// Returns the package count that is not reserved by tasks.
	UFUNCTION(BlueprintPure, Category="PackageGenerator")
	int32 GetExpectantPackageNumber() const;

	// Returns all pending package transport tasks on this generator.
	UFUNCTION(BlueprintPure, Category="PackageGenerator")
	TMap<int32, FPackageTransportTask> GetPackageTaskPool() const;

	// Adds a task and reserves packages from the expectant count. Returns -1 if creation fails.
	UFUNCTION(BlueprintCallable, Category="PackageGenerator")
	int32 CreatePackageTask(int32 EndPoint, int32 TransportPackageNumber);

	// Adds an externally created task and reserves packages from the expectant count.
	UFUNCTION(BlueprintCallable, Category="PackageGenerator")
	bool AddPackageTask(const FPackageTransportTask& NewTask);

	// 判断当前货物生成器自身是否可以接收指定数量的运输任务，子类可重写扩展条件。
	UFUNCTION(BlueprintCallable, BlueprintNativeEvent, Category="PackageGenerator")
	bool CanAcceptPackageTask(int32 TransportPackageNumber) const;
	virtual bool CanAcceptPackageTask_Implementation(int32 TransportPackageNumber) const;

	// Executes the first matched task and removes the real packages.
	UFUNCTION(BlueprintCallable, Category="PackageGenerator")
	bool ExecutePackageTask(int32 TransportPackageNumber = 1,int32 InPalletType = 1);

	// Cancels a task by key and returns its packages to the expectant count.
	UFUNCTION(BlueprintCallable, Category="PackageGenerator")
	bool CancelPackageTask(int32 TaskKey);

	UFUNCTION(BlueprintCallable, Category="PackageGenerator")
	void ClearPackageTasks();

	// 找到具有相同运输包裹数量的第一项任务。
	UFUNCTION(BlueprintPure, Category="PackageGenerator")
	bool MatchPackageTask(int32 TransportPackageNumber, int32 InPalletType, int32& OutTaskKey, FPackageTransportTask& OutTask) const;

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

	UPROPERTY(BlueprintAssignable, Category="PackageGenerator")
	FOnPackageNumberChanged OnPackageNumberChanged;

	UPROPERTY(BlueprintAssignable, Category="PackageGenerator")
	FOnPackageTaskNumberChanged OnPackageTaskNumberChanged;

	UPROPERTY(BlueprintAssignable, Category="PackageGenerator")
	FOnPackageTaskCreated OnPackageTaskCreated;

	UPROPERTY(BlueprintReadWrite,Category="PackageGenerator")
	int32 MaxPackageNumber = 0;
	UPROPERTY(BlueprintReadWrite,Category="PackageGenerator")
	int32 NowPackageNumber = 0;
	UPROPERTY(BlueprintReadWrite,Category="PackageGenerator")
	int32 ExpectantPackageNumber = 0;
	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category="PackageGenerator")
	int32 PalletType = 1;

	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category="PackageGenerator")
	bool bCanGenerateAGVTask = true;

	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category="PackageGenerator")
	int32 TaskGenerateFrequencyPerHour = 720;

	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category="PackageGenerator")
	int32 MaxTaskCount = 30;

	UPROPERTY(BlueprintReadWrite, Category="PackageGenerator")
	float TimeDilationScale = 1.0f;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="PackageGenerator")
	TMap<int32, FPackageTransportTask> PackageTaskPool;

protected:
	// 处理基类启动时的公共逻辑。
	virtual void BeginPlay() override;
	
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "PackageGenerator")
	UEditorActorParamComponent* EditorActorParamComponent;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "PackageGenerator")
	USphereComponent* OverlapSphereComponent;

	// 提供给具体子类的公共初始化入口。
	void InitializeGeneratorState(int32 InMaxPackageNumber = 0, int32 InNowPackageNumber = 0, int32 InPalletType = 1);
	// 设置当前货物数量，并通知子类数量已发生变化。
	void SetNowPackageNumber(int32 InNowPackageNumber);
	// Sets the real package count after a task execution without changing the expectant count.
	void SetNowPackageNumberAfterTaskExecution(int32 InNowPackageNumber);
	// 公共初始化完成后回调，供子类扩展。
	virtual void HandleGeneratorInitialized();
	// 当前货物数量变化时回调，供子类刷新自身逻辑。
	virtual void HandlePackageCountChanged();
	void BroadcastPackageNumberChanged(int32 PreviousPackageNumber, int32 CurrentPackageNumber);
	void BroadcastPackageTaskNumberChanged(int32 PreviousTaskNumber, int32 CurrentTaskNumber);
	void BroadcastPackageTaskCreated(const FPackageTransportTask& CreatedTask);
	// Called after a task has removed real packages.
	virtual void HandlePackageTaskExecuted(const FPackageTransportTask& ExecutedTask);
	// 时间缩放系数变化后回调，供子类重算时间相关逻辑。
	virtual void HandleTimeDilationScaleChanged();
	// 广播公共完成事件，并附带当前模拟耗时和数量信息。
	void BroadcastGeneratorFinished(int32 PackageCount);
	// 返回内部使用的累计模拟时间。
	float GetElapsedTimeSinceInitialized() const;

	UPROPERTY()
	bool bIsGeneratorInitialized = false;

	UPROPERTY()
	float ElapsedSimulatedTimeSeconds = 0.0f;

	UPROPERTY()
	int32 NextPackageTaskKey = 0;

	int32 GetTotalTaskTransportPackageNumber() const;
	
public:
	// 在初始化后每帧推进公共模拟时间。
	virtual void Tick(float DeltaTime) override;
	
	virtual TMap<FString, FString> GetEditorActorCustomParam_Implementation() override;
};
