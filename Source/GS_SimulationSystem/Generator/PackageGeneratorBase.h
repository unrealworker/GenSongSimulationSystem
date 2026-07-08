// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "../Interface/AGVTaskDataInterface.h"
#include "../Interface/EditorActorCustomParamInterface.h"
#include "PackageTask/PackageTaskBase.h"
#include "PackageGeneratorBase.generated.h"

class USphereComponent;
class UPackageTaskBase;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnPackageGeneratorFinished, float, ElapsedTime, int32, PackageCount);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnPackageNumberChanged, int32, PreviousPackageNumber, int32, CurrentPackageNumber);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnPackageTaskNumberChanged, int32, PreviousTaskNumber, int32, CurrentTaskNumber);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnPackageTaskCreated, UPackageTaskBase*, CreatedTask);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnPackageGeneratorReset);

UCLASS(Abstract)
class GS_SIMULATIONSYSTEM_API APackageGeneratorBase : public AActor, public IEditorActorCustomParamInterface, public IAGVTaskDataInterface
{
	GENERATED_BODY()

public:
	// 货物生成器公共基类：负责共享状态、模拟时间和公共事件。
	APackageGeneratorBase();

	// 设置模拟时间缩放系数，供各子类的时间逻辑使用。运行时会自动同步 GameMode 的 TimeFactor。
	UFUNCTION(BlueprintCallable, Category="PackageGenerator")
	virtual void SetTimeDilationScale(float NewTimeDilationScale = 1.0f);

	UFUNCTION(BlueprintCallable, Category="PackageGenerator")
	void SetTaskGenerationEnabled(bool bNewTaskGenerationEnabled);
	UFUNCTION(BlueprintPure, Category="PackageGenerator")
	bool GetTaskGenerationEnabled();

	UFUNCTION(BlueprintCallable, Category="PackageGenerator")
	void SetTaskGenerateFrequencyPerHour(int32 NewTaskGenerateFrequencyPerHour);

	UFUNCTION(BlueprintCallable, Category="PackageGenerator")
	void SetPackageTaskType(EGSS_PackageTaskType NewPackageTaskType);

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

	// Resets this generator to the state recorded immediately after InitGenerator/InitializeGeneratorState completed.
	UFUNCTION(BlueprintCallable, Category="PackageGenerator")
	void ResetPackageGenerator();

	virtual void StopSimulation_Implementation() override;

	UFUNCTION(BlueprintCallable, BlueprintNativeEvent, Category="PackageGenerator")
	int32 FindPackageGeneratorCustomParam(const FString& Key) const;
	virtual int32 FindPackageGeneratorCustomParam_Implementation(const FString& Key) const;

	// Returns the package count that is not reserved by tasks.
	UFUNCTION(BlueprintPure, Category="PackageGenerator")
	int32 GetExpectantPackageNumber() const;

	// Returns all pending package transport tasks on this generator.
	UFUNCTION(BlueprintPure, Category="PackageGenerator")
	TMap<int32, UPackageTaskBase*> GetPackageTaskPool() const;

	// Builds and adds a task using this generator's configured PackageTaskType.
	UFUNCTION(BlueprintCallable, Category="PackageGenerator")
	UPackageTaskBase* CreatePackageTask(int32 TransportPackageNumber, int32 EndPoint = 0);

	// Adds an externally created task and reserves packages from the expectant count.
	UFUNCTION(BlueprintCallable, Category="PackageGenerator")
	bool AddPackageTask(UPackageTaskBase* NewTask);

	UPackageTaskBase* BuildPackageTask(
		int32 TaskID,
		int32 TransportPackageNumber,
		int32 EndPoint = 0,
		const FVector& StartPointWorldLocation = FVector::ZeroVector,
		const FVector& EndPointWorldLocation = FVector::ZeroVector);
	void RecyclePackageTask(UPackageTaskBase* Task);

	// 判断当前货物生成器自身是否可以接收指定数量的运输任务，子类可重写扩展条件。
	UFUNCTION(BlueprintCallable, BlueprintNativeEvent, Category="PackageGenerator")
	bool CanAcceptPackageTask(int32 TransportPackageNumber) const;
	virtual bool CanAcceptPackageTask_Implementation(int32 TransportPackageNumber) const;

	UFUNCTION(BlueprintCallable, BlueprintNativeEvent, Category="PackageGenerator")
	bool CanGeneratePackageTask(int32 TransportPackageNumber, int32 WaitingTransportPackageNumber, int32 WaitingTaskCount, int32 ActiveTaskCount) const;
	virtual bool CanGeneratePackageTask_Implementation(int32 TransportPackageNumber, int32 WaitingTransportPackageNumber, int32 WaitingTaskCount, int32 ActiveTaskCount) const;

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
	bool MatchPackageTask(int32 TransportPackageNumber, int32 InPalletType, int32& OutTaskKey, UPackageTaskBase*& OutTask) const;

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

	UPROPERTY(BlueprintAssignable, Category="PackageGenerator")
	FOnPackageGeneratorReset OnPackageGeneratorReset;

	UPROPERTY(BlueprintReadWrite,Category="PackageGenerator")
	int32 MaxPackageNumber = 0;
	UPROPERTY(BlueprintReadWrite,Category="PackageGenerator")
	int32 NowPackageNumber = 0;
	UPROPERTY(BlueprintReadWrite,Category="PackageGenerator")
	int32 ExpectantPackageNumber = 0;
	UPROPERTY(BlueprintReadWrite,Category="PackageGenerator")
	int32 CompletedPackageTaskNumber = 0;
	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category="PackageGenerator")
	int32 PalletType = 1;

	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category="PackageGenerator")
	EGSS_PackageTaskType PackageTaskType = EGSS_PackageTaskType::AGV;

	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category="PackageGenerator")
	int32 TaskType = 2;

	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category="PackageGenerator")
	bool bEnableTaskGeneration = true;

	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category="PackageGenerator")
	int32 TaskGenerateFrequencyPerHour = 720;

	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category="PackageGenerator")
	int32 MaxTaskCount = 1;

	UPROPERTY(BlueprintReadWrite, Category="PackageGenerator")
	float TimeDilationScale = 1.0f;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="PackageGenerator")
	TMap<int32, TObjectPtr<UPackageTaskBase>> PackageTaskPool;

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
	void BroadcastPackageTaskCreated(UPackageTaskBase* CreatedTask);
	void BroadcastPackageGeneratorReset();
	// Called after a task has removed real packages.
	virtual void HandlePackageTaskExecuted(UPackageTaskBase* ExecutedTask);
	// 时间缩放系数变化后回调，供子类重算时间相关逻辑。
	virtual void HandleTimeDilationScaleChanged();
	// Called during ResetPackageGenerator after common state has been restored and before the reset event is broadcast.
	virtual void HandleGeneratorReset();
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

	UPROPERTY()
	bool bHasInitialGeneratorSnapshot = false;

	UPROPERTY()
	int32 InitialMaxPackageNumber = 0;

	UPROPERTY()
	int32 InitialNowPackageNumber = 0;

	UPROPERTY()
	int32 InitialPalletType = 1;

	UPROPERTY()
	EGSS_PackageTaskType InitialPackageTaskType = EGSS_PackageTaskType::AGV;

	UPROPERTY()
	int32 InitialTaskType = 2;

	UPROPERTY()
	bool bInitialEnableTaskGeneration = true;

	UPROPERTY()
	int32 InitialTaskGenerateFrequencyPerHour = 720;

	UPROPERTY()
	int32 InitialMaxTaskCount = 2;

	int32 GetTotalTaskTransportPackageNumber() const;
	int32 GeneratePackageTaskID();
	float GetGameModeTimeFactor() const;
	void SyncTimeDilationScaleWithGameMode();
	UPackageTaskBase* AcquirePackageTask(EGSS_PackageTaskType InPackageTaskType);
	void AddPackageTaskToReusablePool(UPackageTaskBase* Task);

	UPROPERTY()
	TArray<TObjectPtr<UPackageTaskBase>> ReusableAGVTaskPool;

	UPROPERTY()
	TArray<TObjectPtr<UPackageTaskBase>> ReusableStackerCraneTaskPool;
	
public:
	// 在初始化后每帧推进公共模拟时间。
	virtual void Tick(float DeltaTime) override;
	
	virtual TMap<FString, FString> GetEditorActorCustomParam_Implementation() override;
	virtual FVector GetStartPointWorldLocation_Implementation() const override;
	virtual FVector GetEndPointWorldLocation_Implementation() const override;
};
