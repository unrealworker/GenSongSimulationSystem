// Copyright 2024 RLoris

#pragma once

#include "Kismet/BlueprintAsyncActionBase.h"
#include "Tickable.h"
#include "TcpConnectionTest.generated.h"

UENUM(BlueprintType)
enum class ETcpConnectionTestStatus : uint8
{
	Connected	UMETA(DisplayName = "Connected"),
	Failed		UMETA(DisplayName = "Failed"),
	TimedOut	UMETA(DisplayName = "TimedOut")
};

USTRUCT(BlueprintType)
struct FTcpConnectionTestResult
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "HttpHelper|Network")
	FString HostOrIp;

	UPROPERTY(BlueprintReadOnly, Category = "HttpHelper|Network")
	FString ResolvedAddress;

	UPROPERTY(BlueprintReadOnly, Category = "HttpHelper|Network")
	int32 Port = 0;

	UPROPERTY(BlueprintReadOnly, Category = "HttpHelper|Network")
	bool bConnected = false;

	UPROPERTY(BlueprintReadOnly, Category = "HttpHelper|Network")
	bool bTimedOut = false;

	UPROPERTY(BlueprintReadOnly, Category = "HttpHelper|Network")
	float ElapsedTime = 0.f;

	UPROPERTY(BlueprintReadOnly, Category = "HttpHelper|Network")
	ETcpConnectionTestStatus Status = ETcpConnectionTestStatus::Failed;

	UPROPERTY(BlueprintReadOnly, Category = "HttpHelper|Network")
	FString Error;
};

UCLASS()
class HTTPHELPER_API UTcpConnectionTest : public UBlueprintAsyncActionBase, public FTickableGameObject
{
	GENERATED_BODY()

public:
	DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FTcpConnectionTestOutputPin, const FTcpConnectionTestResult&, Result);

	UPROPERTY(BlueprintAssignable)
	FTcpConnectionTestOutputPin Connected;

	UPROPERTY(BlueprintAssignable)
	FTcpConnectionTestOutputPin Failed;

	UPROPERTY(BlueprintAssignable)
	FTcpConnectionTestOutputPin TimedOut;

	UFUNCTION(BlueprintCallable, Category = "HttpHelper|Network", meta = (BlueprintInternalUseOnly = "true", WorldContext = "WorldContextObject", DisplayName = "Async Tcp Connection Test"))
	static UTcpConnectionTest* AsyncTcpConnectionTest(UObject* WorldContextObject, const FString& HostOrIp, int32 Port, float TimeoutSeconds = 3.f);

	virtual void Activate() override;

private:
	void Finish(const FTcpConnectionTestResult& Result);

	// Begin FTickableGameObject interface
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override { RETURN_QUICK_DECLARE_CYCLE_STAT(UTcpConnectionTest, STATGROUP_Tickables); }
	virtual bool IsTickable() const override { return IsValid(this) && bActive && !bFinished; }
	virtual bool IsTickableInEditor() const override { return false; }
	virtual bool IsTickableWhenPaused() const override { return true; }
	// End FTickableGameObject interface

	FString HostOrIp;
	int32 Port = 0;
	float TimeoutSeconds = 3.f;
	double StartTimeSeconds = 0.0;
	bool bActive = false;
	bool bFinished = false;
};
