#pragma once

#include "CoreMinimal.h"
#include "GSMQTTTypes.generated.h"

UENUM(BlueprintType)
enum class EGSMQTTQoS : uint8
{
	AtMostOnce = 0 UMETA(DisplayName = "QoS 0 - At Most Once"),
	AtLeastOnce = 1 UMETA(DisplayName = "QoS 1 - At Least Once"),
	ExactlyOnce = 2 UMETA(DisplayName = "QoS 2 - Exactly Once")
};

UENUM(BlueprintType)
enum class EGSMQTTConnectionState : uint8
{
	Disconnected,
	Connecting,
	Connected,
	Reconnecting
};

USTRUCT(BlueprintType)
struct FGSMQTTConnectionOptions
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category = "GSDT Tools|MQTT")
	FString Host = TEXT("127.0.0.1");

	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category = "GSDT Tools|MQTT")
	int32 Port = 11883;

	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category = "GSDT Tools|MQTT")
	FString ClientId = TEXT("GSDTUnrealClient");

	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category = "GSDT Tools|MQTT")
	FString Username;

	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category = "GSDT Tools|MQTT")
	FString Password;

	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category = "GSDT Tools|MQTT")
	int32 KeepAliveSeconds = 30;

	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category = "GSDT Tools|MQTT")
	float ReconnectIntervalSeconds = 3.0f;
};

USTRUCT(BlueprintType)
struct FGSMQTTMessage
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "GSDT Tools|MQTT")
	FString Topic;

	UPROPERTY(BlueprintReadOnly, Category = "GSDT Tools|MQTT")
	FString PayloadString;

	UPROPERTY(BlueprintReadOnly, Category = "GSDT Tools|MQTT")
	TArray<uint8> PayloadBytes;

	UPROPERTY(BlueprintReadOnly, Category = "GSDT Tools|MQTT")
	EGSMQTTQoS QoS = EGSMQTTQoS::AtMostOnce;

	UPROPERTY(BlueprintReadOnly, Category = "GSDT Tools|MQTT")
	bool bRetain = false;

	UPROPERTY(BlueprintReadOnly, Category = "GSDT Tools|MQTT")
	int32 PacketId = 0;
};

USTRUCT(BlueprintType)
struct FGSMQTTSubscription
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category = "GSDT Tools|MQTT")
	FString TopicFilter;

	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category = "GSDT Tools|MQTT")
	EGSMQTTQoS QoS = EGSMQTTQoS::AtMostOnce;
};

/** MQTT 连通性检测结果 */
USTRUCT(BlueprintType)
struct FGSMQTTConnectionTestResult
{
	GENERATED_BODY()

	/** 连接是否成功 */
	UPROPERTY(BlueprintReadOnly, Category = "GSDT Tools|MQTT")
	bool bSuccess = false;

	/** 失败时的错误描述（成功时为空） */
	UPROPERTY(BlueprintReadOnly, Category = "GSDT Tools|MQTT")
	FString ErrorMessage;

	/** 连接耗时（毫秒），从开始 TCP 连接到收到 CONNACK 的时间 */
	UPROPERTY(BlueprintReadOnly, Category = "GSDT Tools|MQTT")
	int32 LatencyMs = 0;
};
