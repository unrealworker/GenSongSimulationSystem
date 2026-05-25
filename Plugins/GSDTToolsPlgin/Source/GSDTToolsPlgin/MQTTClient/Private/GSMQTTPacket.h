#pragma once

#include "CoreMinimal.h"
#include "GSMQTTTypes.h"

enum class EGSMQTTPacketType : uint8
{
	Connect = 1,
	ConnAck = 2,
	Publish = 3,
	PubAck = 4,
	PubRec = 5,
	PubRel = 6,
	PubComp = 7,
	Subscribe = 8,
	SubAck = 9,
	Unsubscribe = 10,
	UnsubAck = 11,
	PingReq = 12,
	PingResp = 13,
	Disconnect = 14
};

struct FGSMQTTPublishPacket
{
	FString Topic;
	TArray<uint8> Payload;
	EGSMQTTQoS QoS = EGSMQTTQoS::AtMostOnce;
	bool bRetain = false;
	uint16 PacketId = 0;
};

struct FGSMQTTPacketReader
{
	TArray<uint8> Buffer;
	int32 Offset = 0;

	explicit FGSMQTTPacketReader(const TArray<uint8>& InBuffer);
	bool ReadUInt8(uint8& OutValue);
	bool ReadUInt16(uint16& OutValue);
	bool ReadBytes(int32 Count, TArray<uint8>& OutBytes);
	bool ReadString(FString& OutString);
	int32 Remaining() const;
};

class FGSMQTTPacket
{
public:
	static constexpr int32 MaxRemainingLength = 1024 * 1024;

	static bool BuildConnect(const FGSMQTTConnectionOptions& Options, TArray<uint8>& OutPacket, FString& OutError);
	static bool BuildSubscribe(uint16 PacketId, const FString& TopicFilter, EGSMQTTQoS QoS, TArray<uint8>& OutPacket, FString& OutError);
	static bool BuildUnsubscribe(uint16 PacketId, const FString& TopicFilter, TArray<uint8>& OutPacket, FString& OutError);
	static bool BuildAck(EGSMQTTPacketType PacketType, uint16 PacketId, TArray<uint8>& OutPacket);
	static void BuildPingReq(TArray<uint8>& OutPacket);
	static void BuildDisconnect(TArray<uint8>& OutPacket);

	static bool DecodeFixedHeaderByte(uint8 Header, EGSMQTTPacketType& OutType, uint8& OutFlags);
	static bool DecodeConnAck(const TArray<uint8>& Body, bool& bOutAccepted, FString& OutError);
	static bool DecodeSubAck(const TArray<uint8>& Body, uint16& OutPacketId, TArray<uint8>& OutReturnCodes, FString& OutError);
	static bool DecodeUnsubAck(const TArray<uint8>& Body, uint16& OutPacketId, FString& OutError);
	static bool DecodePacketId(const TArray<uint8>& Body, uint16& OutPacketId, FString& OutError);
	static bool DecodePublish(uint8 HeaderFlags, const TArray<uint8>& Body, FGSMQTTPublishPacket& OutPublish, FString& OutError);
	static bool EncodeRemainingLength(int32 Length, TArray<uint8>& OutBytes);
	static bool DecodeRemainingLengthByte(uint8 EncodedByte, int32& InOutMultiplier, int32& InOutValue, bool& bOutComplete);

private:
	static void AppendUInt16(TArray<uint8>& OutBytes, uint16 Value);
	static void AppendString(TArray<uint8>& OutBytes, const FString& Value);
	static void AppendFixedHeader(TArray<uint8>& OutPacket, EGSMQTTPacketType Type, uint8 Flags, int32 RemainingLength);
};
