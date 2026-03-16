// Fill out your copyright notice in the Description page of Project Settings.


#include "../Tools/AsyncDelayLoop.h"

UAsyncDelayLoop* UAsyncDelayLoop::StartDelayLoop(UObject* WorldContextObject, float IntervalSeconds, int32 LoopCount, int32 ExecutionsPerTick)
{
    // 参数校验
    if (IntervalSeconds <= 0.0f)
    {
        return nullptr;
    }
    if (ExecutionsPerTick <= 0)
    {
        ExecutionsPerTick = 1;
    }

    UAsyncDelayLoop* Action = NewObject<UAsyncDelayLoop>();
    Action->WorldContext = WorldContextObject;
    Action->Interval = IntervalSeconds;
    Action->TotalLoopCount = LoopCount > 0 ? LoopCount : 0; // 0 表示无限
    Action->ExecutionsPerInterval = ExecutionsPerTick;
    Action->CurrentExecutionCount = 0;
    Action->bIsActive = true;
    Action->RegisterWithGameInstance(WorldContextObject);
    return Action;
}

void UAsyncDelayLoop::Activate()
{
    if (UWorld* World = GEngine->GetWorldFromContextObject(WorldContext, EGetWorldErrorMode::ReturnNull))
    {
        World->GetTimerManager().SetTimer(TimerHandle, this, &UAsyncDelayLoop::LoopBody, Interval, true);
    }
    else
    {
        SetReadyToDestroy();
    }
}

void UAsyncDelayLoop::LoopBody()
{
    if (!bIsActive || !WorldContext || !IsValid(this))
    {
        return;
    }

    for (int32 i = 0; i < ExecutionsPerInterval; i++)
    {
        // 检查是否已达到总次数
        if (TotalLoopCount > 0 && CurrentExecutionCount >= TotalLoopCount)
        {
            // 正常结束，触发完成事件
            if (OnCompleted.IsBound())
            {
                OnCompleted.Broadcast();
            }
            CancelLoop(); // 内部会将 bIsActive 设为 false 并清理定时器
            return;
        }

        // 计算进度百分比
        float Progress = 0.0f;
        if (TotalLoopCount > 0)
        {
            Progress = (float)CurrentExecutionCount / TotalLoopCount;
        }
        // 广播循环体，带索引和进度
        OnLoopBody.Broadcast(CurrentExecutionCount, Progress);
        CurrentExecutionCount++;

        // 再次检查是否刚好在广播后达到总次数
        if (TotalLoopCount > 0 && CurrentExecutionCount >= TotalLoopCount)
        {
            if (OnCompleted.IsBound())
            {
                OnCompleted.Broadcast();
            }
            CancelLoop();
            return;
        }
    }
}

void UAsyncDelayLoop::CancelLoop()
{
    if (bIsActive)
    {
        bIsActive = false;
        if (UWorld* World = GEngine->GetWorldFromContextObject(WorldContext, EGetWorldErrorMode::ReturnNull))
        {
            World->GetTimerManager().ClearTimer(TimerHandle);
        }
        SetReadyToDestroy();
    }
}