#pragma once

#include "CoreMinimal.h"
#include "GSMQTTTypes.h"
#include "Containers/Ticker.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "GSMQTTSubsystem.generated.h"

class FGSMQTTClient;

struct FGSMQTTClientDeleter
{
	void operator()(FGSMQTTClient* Client) const;
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FGSMQTTConnectedPin);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FGSMQTTDisconnectedPin, const FString&, Reason);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FGSMQTTReconnectingPin, int32, Attempt, const FString&, Reason);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FGSMQTTMessageReceivedPin, const FGSMQTTMessage&, Message);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FGSMQTTErrorPin, const FString&, Error);

UCLASS()
class GSDTTOOLSPLGIN_API UGSMQTTSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual ~UGSMQTTSubsystem() override;

	UPROPERTY(BlueprintAssignable, Category = "GSDT Tools|MQTT")
	FGSMQTTConnectedPin OnMQTTConnected;

	UPROPERTY(BlueprintAssignable, Category = "GSDT Tools|MQTT")
	FGSMQTTDisconnectedPin OnMQTTDisconnected;

	UPROPERTY(BlueprintAssignable, Category = "GSDT Tools|MQTT")
	FGSMQTTReconnectingPin OnMQTTReconnecting;

	UPROPERTY(BlueprintAssignable, Category = "GSDT Tools|MQTT")
	FGSMQTTMessageReceivedPin OnMQTTMessageReceived;

	UPROPERTY(BlueprintAssignable, Category = "GSDT Tools|MQTT")
	FGSMQTTErrorPin OnMQTTError;

	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	UFUNCTION(BlueprintCallable, Category = "GSDT Tools|MQTT")
	bool ConnectMQTT(const FGSMQTTConnectionOptions& Options);

	UFUNCTION(BlueprintCallable, Category = "GSDT Tools|MQTT")
	void DisconnectMQTT();

	UFUNCTION(BlueprintCallable, Category = "GSDT Tools|MQTT")
	bool SubscribeMQTT(const FString& TopicFilter, EGSMQTTQoS QoS);

	UFUNCTION(BlueprintCallable, Category = "GSDT Tools|MQTT")
	bool UnsubscribeMQTT(const FString& TopicFilter);

	UFUNCTION(BlueprintPure, Category = "GSDT Tools|MQTT")
	bool IsMQTTConnected() const;

	UFUNCTION(BlueprintPure, Category = "GSDT Tools|MQTT")
	EGSMQTTConnectionState GetMQTTConnectionState() const;

private:
	void HandleConnected();
	void HandleDisconnected(const FString& Reason);
	void HandleReconnecting(int32 Attempt, const FString& Reason);
	void HandleMessageReceived(const FGSMQTTMessage& Message);
	void HandleError(const FString& Error);
	void SetConnectionState(EGSMQTTConnectionState NewState);
	bool ValidateConnectionOptions(const FGSMQTTConnectionOptions& Options, FString& OutError) const;
	bool TickMQTT(float DeltaTime);

	TUniquePtr<FGSMQTTClient, FGSMQTTClientDeleter> Client;
	TMap<FString, EGSMQTTQoS> Subscriptions;
	FTSTicker::FDelegateHandle TickerHandle;
	EGSMQTTConnectionState ConnectionState = EGSMQTTConnectionState::Disconnected;
	bool bManualDisconnect = false;
};
