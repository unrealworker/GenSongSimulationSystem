// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintAsyncActionBase.h"
#include "AsyncDelayLoop.generated.h"

/**
 * 
 */

// 带索引和进度的循环体委托
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnLoopBodyWithProgressSignature, int32, Index, float, Progress);

// 循环完成委托（无参数）
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnLoopCompletedSignature);

/**
 * 异步延迟循环节点
 * 在游戏线程上每隔指定时间触发一次 OnLoopBody，可控制每个间隔内执行次数和总循环次数，
 * 并输出当前执行索引和进度百分比，循环完成时触发 OnCompleted。
 */
UCLASS()
class UAsyncDelayLoop : public UBlueprintAsyncActionBase
{
	GENERATED_BODY()

public:
	UPROPERTY(BlueprintAssignable)
	FOnLoopBodyWithProgressSignature OnLoopBody;
	
	UPROPERTY(BlueprintAssignable)
	FOnLoopCompletedSignature OnCompleted;

	/**
	 * 启动一个异步延迟循环
	 * @param WorldContextObject  任何有效的UObject，用于获取世界定时器
	 * @param IntervalSeconds     循环间隔（秒）
	 * @param LoopCount           循环总次数（0表示无限循环，直到手动取消）
	 * @param ExecutionsPerTick   每个定时器触发时执行循环体的次数（至少为1）
	 * @return 返回异步动作对象，可调用 CancelLoop 停止循环
	 */
	UFUNCTION(BlueprintCallable, meta = (WorldContext = "WorldContextObject", BlueprintInternalUseOnly = "true", AutoCreateRefTerm = "LoopCount, ExecutionsPerTick"))
	static UAsyncDelayLoop* StartDelayLoop(UObject* WorldContextObject, float IntervalSeconds, int32 LoopCount = 0, int32 ExecutionsPerTick = 1);

	/** 取消循环，停止触发 OnLoopBody，并销毁动作对象（不会触发 OnCompleted） */
	UFUNCTION(BlueprintCallable)
	void CancelLoop();

	//~ Begin UBlueprintAsyncActionBase Interface
	virtual void Activate() override;
	//~ End UBlueprintAsyncActionBase Interface

private:
	void LoopBody();
	
	UObject* WorldContext;

	/** 循环间隔 */
	float Interval;

	/** 循环总次数（0表示无限） */
	int32 TotalLoopCount;

	/** 每个间隔内执行次数 */
	int32 ExecutionsPerInterval;

	/** 当前已执行的总次数（下一次执行时的索引） */
	int32 CurrentExecutionCount;

	/** 定时器句柄 */
	FTimerHandle TimerHandle;

	/** 是否处于激活状态 */
	bool bIsActive;
};