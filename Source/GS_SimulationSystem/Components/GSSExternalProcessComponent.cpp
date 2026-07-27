// Fill out your copyright notice in the Description page of Project Settings.

#include "GSSExternalProcessComponent.h"

#include "Engine/World.h"
#include "Misc/Paths.h"
#include "TimerManager.h"

UGSSExternalProcessComponent::UGSSExternalProcessComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

void UGSSExternalProcessComponent::BeginPlay()
{
	Super::BeginPlay();

	if (bAutoStartMonitor)
	{
		StartMonitor();
	}
}

void UGSSExternalProcessComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	StopMonitor();
	TerminateManagedProcess();

	Super::EndPlay(EndPlayReason);
}

void UGSSExternalProcessComponent::StartMonitor()
{
	if (!GetWorld())
	{
		return;
	}

	HandleMonitorTimerTick();
	GetWorld()->GetTimerManager().SetTimer(
		MonitorTimerHandle,
		this,
		&UGSSExternalProcessComponent::HandleMonitorTimerTick,
		FMath::Max(CheckIntervalSeconds, 0.1f),
		true);
}

void UGSSExternalProcessComponent::StopMonitor()
{
	if (GetWorld())
	{
		GetWorld()->GetTimerManager().ClearTimer(MonitorTimerHandle);
	}
}

bool UGSSExternalProcessComponent::LaunchProcess(bool bLaunchHidden)
{
	if (IsKnownProcessRunning())
	{
		return false;
	}

	if (ExePath.IsEmpty())
	{
		BroadcastLaunchFailed(TEXT("ExePath is empty."));
		return false;
	}

	if (!FPaths::FileExists(ExePath))
	{
		BroadcastLaunchFailed(FString::Printf(TEXT("Exe does not exist: %s"), *ExePath));
		return false;
	}

	CloseManagedProcessHandle();

	const FString ResolvedWorkingDirectory = ResolveWorkingDirectory();
	const TCHAR* WorkingDirectoryPtr = ResolvedWorkingDirectory.IsEmpty() ? nullptr : *ResolvedWorkingDirectory;
	ManagedProcessId = 0;
	ManagedProcessHandle = FPlatformProcess::CreateProc(
		*ExePath,
		*LaunchArguments,
		true,
		bLaunchHidden,
		bLaunchHidden,
		&ManagedProcessId,
		0,
		WorkingDirectoryPtr,
		nullptr,
		nullptr);

	if (!ManagedProcessHandle.IsValid())
	{
		ManagedProcessId = 0;
		BroadcastLaunchFailed(FString::Printf(TEXT("Failed to launch exe: %s"), *ExePath));
		return false;
	}

	SetProcessState(EGSSExternalProcessState::Running);
	OnProcessStarted.Broadcast(static_cast<int32>(ManagedProcessId), bLaunchHidden);

	if (bAutoStartMonitor)
	{
		StartMonitor();
	}

	return true;
}

bool UGSSExternalProcessComponent::LaunchProcessWithPath(const FString& InExePath, bool bLaunchHidden)
{
	ExePath = InExePath;
	if (IsManagedProcessRunning())
	{
		return RestartProcess(bLaunchHidden);
	}

	return LaunchProcess(bLaunchHidden);
}

bool UGSSExternalProcessComponent::RestartProcess(bool bLaunchHidden)
{
	if (IsManagedProcessRunning() && !TerminateManagedProcess())
	{
		BroadcastLaunchFailed(FString::Printf(TEXT("Failed to stop existing process before restart: %s"), *ExePath));
		return false;
	}

	return LaunchProcess(bLaunchHidden);
}

bool UGSSExternalProcessComponent::RestartProcessWithPath(const FString& InExePath, bool bLaunchHidden)
{
	ExePath = InExePath;
	return RestartProcess(bLaunchHidden);
}

bool UGSSExternalProcessComponent::CloseProcess()
{
	return TerminateManagedProcess();
}

bool UGSSExternalProcessComponent::IsProcessRunning()
{
	return IsKnownProcessRunning();
}

EGSSExternalProcessState UGSSExternalProcessComponent::GetProcessState() const
{
	return CurrentState;
}

int32 UGSSExternalProcessComponent::GetLaunchedProcessId() const
{
	return static_cast<int32>(ManagedProcessId);
}

void UGSSExternalProcessComponent::HandleMonitorTimerTick()
{
	const bool bIsRunning = IsKnownProcessRunning();
	if (!bIsRunning && ManagedProcessHandle.IsValid())
	{
		int32 ReturnCode = 0;
		if (FPlatformProcess::GetProcReturnCode(ManagedProcessHandle, &ReturnCode))
		{
			OnProcessStopped.Broadcast(ReturnCode);
		}
		CloseManagedProcessHandle();
	}

	SetProcessState(bIsRunning ? EGSSExternalProcessState::Running : EGSSExternalProcessState::Stopped);
}

bool UGSSExternalProcessComponent::IsManagedProcessRunning()
{
	if (ManagedProcessHandle.IsValid() && FPlatformProcess::IsProcRunning(ManagedProcessHandle))
	{
		return true;
	}

	if (ManagedProcessId != 0 && FPlatformProcess::IsApplicationRunning(ManagedProcessId))
	{
		return true;
	}

	return false;
}

bool UGSSExternalProcessComponent::IsExternalProcessRunningByName() const
{
	if (!bPreventDuplicateByProcessName)
	{
		return false;
	}

	const FString ProcessName = GetProcessName();
	return !ProcessName.IsEmpty() && FPlatformProcess::IsApplicationRunning(*ProcessName);
}

bool UGSSExternalProcessComponent::IsKnownProcessRunning()
{
	return IsManagedProcessRunning() || IsExternalProcessRunningByName();
}

bool UGSSExternalProcessComponent::TerminateManagedProcess()
{
	if (!ManagedProcessHandle.IsValid())
	{
		ManagedProcessId = 0;
		SetProcessState(EGSSExternalProcessState::Stopped);
		return true;
	}

	FPlatformProcess::TerminateProc(ManagedProcessHandle, true);
	FPlatformProcess::WaitForProc(ManagedProcessHandle);

	int32 ReturnCode = 0;
	if (FPlatformProcess::GetProcReturnCode(ManagedProcessHandle, &ReturnCode))
	{
		OnProcessStopped.Broadcast(ReturnCode);
	}

	CloseManagedProcessHandle();
	SetProcessState(EGSSExternalProcessState::Stopped);
	return true;
}

void UGSSExternalProcessComponent::SetProcessState(EGSSExternalProcessState NewState)
{
	const bool bNewRunningState = NewState == EGSSExternalProcessState::Running;
	if (CurrentState == NewState && bLastRunningState == bNewRunningState)
	{
		return;
	}

	CurrentState = NewState;
	bLastRunningState = bNewRunningState;
	OnRunningStateChanged.Broadcast(bNewRunningState, CurrentState);
}

void UGSSExternalProcessComponent::CloseManagedProcessHandle()
{
	if (ManagedProcessHandle.IsValid())
	{
		FPlatformProcess::CloseProc(ManagedProcessHandle);
		ManagedProcessHandle = FProcHandle();
	}

	ManagedProcessId = 0;
}

FString UGSSExternalProcessComponent::GetProcessName() const
{
	if (ExePath.IsEmpty())
	{
		return FString();
	}

	return FPaths::GetCleanFilename(ExePath);
}

FString UGSSExternalProcessComponent::ResolveWorkingDirectory() const
{
	if (!WorkingDirectory.IsEmpty())
	{
		return WorkingDirectory;
	}

	return ExePath.IsEmpty() ? FString() : FPaths::GetPath(ExePath);
}

void UGSSExternalProcessComponent::BroadcastLaunchFailed(const FString& ErrorMessage)
{
	SetProcessState(EGSSExternalProcessState::LaunchFailed);
	OnLaunchFailed.Broadcast(ErrorMessage);
}
