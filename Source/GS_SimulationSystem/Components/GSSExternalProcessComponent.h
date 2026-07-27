// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "HAL/PlatformProcess.h"
#include "GSSExternalProcessComponent.generated.h"

// 外部后端进程当前状态。
UENUM(BlueprintType)
enum class EGSSExternalProcessState : uint8
{
	Stopped = 0 UMETA(DisplayName = "Stopped"),
	Running = 1 UMETA(DisplayName = "Running"),
	LaunchFailed = 2 UMETA(DisplayName = "Launch Failed")
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FGSSExternalProcessRunningChanged, bool, bIsRunning, EGSSExternalProcessState, NewState);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FGSSExternalProcessStarted, int32, ProcessId, bool, bLaunchHidden);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FGSSExternalProcessLaunchFailed, const FString&, ErrorMessage);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FGSSExternalProcessStopped, int32, ReturnCode);

// 启动并持续监听外部 exe 后端程序的组件。
UCLASS(ClassGroup=(GSS), meta=(BlueprintSpawnableComponent))
class GS_SIMULATIONSYSTEM_API UGSSExternalProcessComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UGSSExternalProcessComponent();

	// 要启动和监听的 exe 路径。
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GSS|ExternalProcess")
	FString ExePath;

	// 启动 exe 时传入的命令行参数。
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GSS|ExternalProcess")
	FString LaunchArguments;

	// 工作目录。为空时默认使用 exe 所在目录。
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GSS|ExternalProcess")
	FString WorkingDirectory;

	// 组件开始运行时是否自动启动监听。
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GSS|ExternalProcess")
	bool bAutoStartMonitor = true;

	// 是否按 exe 文件名检查外部已存在的同名进程，防止重复启动。
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GSS|ExternalProcess")
	bool bPreventDuplicateByProcessName = true;

	// 监听间隔，单位秒。
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GSS|ExternalProcess", meta = (ClampMin = "0.1", UIMin = "0.1"))
	float CheckIntervalSeconds = 1.0f;

	// 进程运行状态变化时广播。
	UPROPERTY(BlueprintAssignable, Category = "GSS|ExternalProcess")
	FGSSExternalProcessRunningChanged OnRunningStateChanged;

	// 成功启动进程时广播。
	UPROPERTY(BlueprintAssignable, Category = "GSS|ExternalProcess")
	FGSSExternalProcessStarted OnProcessStarted;

	// 启动失败时广播。
	UPROPERTY(BlueprintAssignable, Category = "GSS|ExternalProcess")
	FGSSExternalProcessLaunchFailed OnLaunchFailed;

	// 由本组件启动的进程退出时广播。
	UPROPERTY(BlueprintAssignable, Category = "GSS|ExternalProcess")
	FGSSExternalProcessStopped OnProcessStopped;

	// 开始定时监听 exe 是否运行。
	UFUNCTION(BlueprintCallable, Category = "GSS|ExternalProcess")
	void StartMonitor();

	// 停止定时监听。
	UFUNCTION(BlueprintCallable, Category = "GSS|ExternalProcess")
	void StopMonitor();

	// 启动配置的 exe。bLaunchHidden 为 true 时后台隐藏启动，为 false 时前台启动。
	UFUNCTION(BlueprintCallable, Category = "GSS|ExternalProcess")
	bool LaunchProcess(bool bLaunchHidden);

	// 使用临时 exe 路径启动，并同步更新组件配置。
	UFUNCTION(BlueprintCallable, Category = "GSS|ExternalProcess")
	bool LaunchProcessWithPath(const FString& InExePath, bool bLaunchHidden);

	// 重启配置的 exe。当前进程由本组件启动时会先关闭再启动。
	UFUNCTION(BlueprintCallable, Category = "GSS|ExternalProcess")
	bool RestartProcess(bool bLaunchHidden);

	// 使用临时 exe 路径重启，并同步更新组件配置。
	UFUNCTION(BlueprintCallable, Category = "GSS|ExternalProcess")
	bool RestartProcessWithPath(const FString& InExePath, bool bLaunchHidden);

	// 关闭当前由本组件启动和管理的 exe。
	UFUNCTION(BlueprintCallable, Category = "GSS|ExternalProcess")
	bool CloseProcess();

	// 返回当前 exe 是否正在运行。
	UFUNCTION(BlueprintCallable, Category = "GSS|ExternalProcess")
	bool IsProcessRunning();

	// 返回当前记录的进程状态。
	UFUNCTION(BlueprintPure, Category = "GSS|ExternalProcess")
	EGSSExternalProcessState GetProcessState() const;

	// 返回本组件最近一次成功启动的进程 ID。
	UFUNCTION(BlueprintPure, Category = "GSS|ExternalProcess")
	int32 GetLaunchedProcessId() const;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	void HandleMonitorTimerTick();
	bool IsManagedProcessRunning();
	bool IsExternalProcessRunningByName() const;
	bool IsKnownProcessRunning();
	bool TerminateManagedProcess();
	void SetProcessState(EGSSExternalProcessState NewState);
	void CloseManagedProcessHandle();
	FString GetProcessName() const;
	FString ResolveWorkingDirectory() const;
	void BroadcastLaunchFailed(const FString& ErrorMessage);

	FTimerHandle MonitorTimerHandle;
	FProcHandle ManagedProcessHandle;
	uint32 ManagedProcessId = 0;
	EGSSExternalProcessState CurrentState = EGSSExternalProcessState::Stopped;
	bool bLastRunningState = false;
};
