#include "GSMQTTPacket.h"

namespace
{
	TArray<uint8> StringToUtf8Bytes(const FString& Value)
	{
		FTCHARToUTF8 Converter(*Value);
		TArray<uint8> Bytes;
		Bytes.Append(reinterpret_cast<const uint8*>(Converter.Get()), Converter.Length());
		return Bytes;
	}
}

FGSMQTTPacketReader::FGSMQTTPacketReader(const TArray<uint8>& InBuffer)
	: Buffer(InBuffer)
{
}

bool FGSMQTTPacketReader::ReadUInt8(uint8& OutValue)
{
	if (Offset >= Buffer.Num())
	{
		return false;
	}

	OutValue = Buffer[Offset++];
	return true;
}

bool FGSMQTTPacketReader::ReadUInt16(uint16& OutValue)
{
	if (Offset + 2 > Buffer.Num())
	{
		return false;
	}

	OutValue = static_cast<uint16>((Buffer[Offset] << 8) | Buffer[Offset + 1]);
	Offset += 2;
	return true;
}

bool FGSMQTTPacketReader::ReadBytes(int32 Count, TArray<uint8>& OutBytes)
{
	if (Count < 0 || Offset + Count > Buffer.Num())
	{
		return false;
	}

	OutBytes.Reset();
	OutBytes.Append(Buffer.GetData() + Offset, Count);
	Offset += Count;
	return true;
}

bool FGSMQTTPacketReader::ReadString(FString& OutString)
{
	uint16 Length = 0;
	if (!ReadUInt16(Length) || Offset + Length > Buffer.Num())
	{
		return false;
	}

	FUTF8ToTCHAR Converter(reinterpret_cast<const ANSICHAR*>(Buffer.GetData() + Offset), Length);
	OutString = FString(Converter.Length(), Converter.Get());
	Offset += Length;
	return true;
}

int32 FGSMQTTPacketReader::Remaining() const
{
	return Buffer.Num() - Offset;
}

bool FGSMQTTPacket::BuildConnect(const FGSMQTTConnectionOptions& Options, TArray<uint8>& OutPacket, FString& OutError)
{
	if (Options.ClientId.IsEmpty())
	{
		OutError = TEXT("MQTT ClientId is empty.");
		return false;
	}

	TArray<uint8> Body;
	AppendString(Body, TEXT("MQTT"));
	Body.Add(4);

	uint8 ConnectFlags = 0x02;
	if (!Options.Username.IsEmpty())
	{
		ConnectFlags |= 0x80;
		if (!Options.Password.IsEmpty())
		{
			ConnectFlags |= 0x40;
		}
	}

	Body.Add(ConnectFlags);
	AppendUInt16(Body, static_cast<uint16>(FMath::Clamp(Options.KeepAliveSeconds, 0, 65535)));
	AppendString(Body, Options.ClientId);
	if (!Options.Username.IsEmpty())
	{
		AppendString(Body, Options.Username);
		if (!Options.Password.IsEmpty())
		{
			AppendString(Body, Options.Password);
		}
	}

	OutPacket.Reset();
	AppendFixedHeader(OutPacket, EGSMQTTPacketType::Connect, 0, Body.Num());
	OutPacket.Append(Body);
	return true;
}

bool FGSMQTTPacket::BuildSubscribe(uint16 PacketId, const FString& TopicFilter, EGSMQTTQoS QoS, TArray<uint8>& OutPacket, FString& OutError)
{
	if (PacketId == 0 || TopicFilter.IsEmpty())
	{
		OutError = TEXT("Invalid MQTT subscribe request.");
		return false;
	}

	TArray<uint8> Body;
	AppendUInt16(Body, PacketId);
	AppendString(Body, TopicFilter);
	Body.Add(static_cast<uint8>(QoS));

	OutPacket.Reset();
	AppendFixedHeader(OutPacket, EGSMQTTPacketType::Subscribe, 0x02, Body.Num());
	OutPacket.Append(Body);
	return true;
}

bool FGSMQTTPacket::BuildUnsubscribe(uint16 PacketId, const FString& TopicFilter, TArray<uint8>& OutPacket, FString& OutError)
{
	if (PacketId == 0 || TopicFilter.IsEmpty())
	{
		OutError = TEXT("Invalid MQTT unsubscribe request.");
		return false;
	}

	TArray<uint8> Body;
	AppendUInt16(Body, PacketId);
	AppendString(Body, TopicFilter);

	OutPacket.Reset();
	AppendFixedHeader(OutPacket, EGSMQTTPacketType::Unsubscribe, 0x02, Body.Num());
	OutPacket.Append(Body);
	return true;
}

bool FGSMQTTPacket::BuildAck(EGSMQTTPacketType PacketType, uint16 PacketId, TArray<uint8>& OutPacket)
{
	if (PacketId == 0)
	{
		return false;
	}

	uint8 Flags = PacketType == EGSMQTTPacketType::PubRel ? 0x02 : 0;
	TArray<uint8> Body;
	AppendUInt16(Body, PacketId);
	OutPacket.Reset();
	AppendFixedHeader(OutPacket, PacketType, Flags, Body.Num());
	OutPacket.Append(Body);
	return true;
}

void FGSMQTTPacket::BuildPingReq(TArray<uint8>& OutPacket)
{
	OutPacket = { static_cast<uint8>(static_cast<uint8>(EGSMQTTPacketType::PingReq) << 4), 0 };
}

void FGSMQTTPacket::BuildDisconnect(TArray<uint8>& OutPacket)
{
	OutPacket = { static_cast<uint8>(static_cast<uint8>(EGSMQTTPacketType::Disconnect) << 4), 0 };
}

bool FGSMQTTPacket::DecodeFixedHeaderByte(uint8 Header, EGSMQTTPacketType& OutType, uint8& OutFlags)
{
	const uint8 Type = Header >> 4;
	if (Type < 1 || Type > 14)
	{
		return false;
	}

	OutType = static_cast<EGSMQTTPacketType>(Type);
	OutFlags = Header & 0x0F;
	return true;
}

bool FGSMQTTPacket::DecodeConnAck(const TArray<uint8>& Body, bool& bOutAccepted, FString& OutError)
{
	if (Body.Num() != 2)
	{
		OutError = TEXT("Malformed MQTT CONNACK.");
		return false;
	}

	bOutAccepted = Body[1] == 0;
	if (!bOutAccepted)
	{
		OutError = FString::Printf(TEXT("MQTT broker rejected connection. Return code: %d"), Body[1]);
	}
	return true;
}

bool FGSMQTTPacket::DecodeSubAck(const TArray<uint8>& Body, uint16& OutPacketId, TArray<uint8>& OutReturnCodes, FString& OutError)
{
	FGSMQTTPacketReader Reader(Body);
	if (!Reader.ReadUInt16(OutPacketId) || Reader.Remaining() <= 0)
	{
		OutError = TEXT("Malformed MQTT SUBACK.");
		return false;
	}

	return Reader.ReadBytes(Reader.Remaining(), OutReturnCodes);
}

bool FGSMQTTPacket::DecodeUnsubAck(const TArray<uint8>& Body, uint16& OutPacketId, FString& OutError)
{
	return DecodePacketId(Body, OutPacketId, OutError);
}

bool FGSMQTTPacket::DecodePacketId(const TArray<uint8>& Body, uint16& OutPacketId, FString& OutError)
{
	FGSMQTTPacketReader Reader(Body);
	if (!Reader.ReadUInt16(OutPacketId))
	{
		OutError = TEXT("Malformed MQTT packet id.");
		return false;
	}

	return true;
}

bool FGSMQTTPacket::DecodePublish(uint8 HeaderFlags, const TArray<uint8>& Body, FGSMQTTPublishPacket& OutPublish, FString& OutError)
{
	const uint8 QoSValue = (HeaderFlags >> 1) & 0x03;
	if (QoSValue > 2)
	{
		OutError = TEXT("Invalid MQTT PUBLISH QoS.");
		return false;
	}

	FGSMQTTPacketReader Reader(Body);
	if (!Reader.ReadString(OutPublish.Topic) || OutPublish.Topic.IsEmpty())
	{
		OutError = TEXT("Malformed MQTT PUBLISH topic.");
		return false;
	}

	OutPublish.QoS = static_cast<EGSMQTTQoS>(QoSValue);
	OutPublish.bRetain = (HeaderFlags & 0x01) != 0;
	if (OutPublish.QoS != EGSMQTTQoS::AtMostOnce)
	{
		if (!Reader.ReadUInt16(OutPublish.PacketId) || OutPublish.PacketId == 0)
		{
			OutError = TEXT("MQTT PUBLISH is missing packet id.");
			return false;
		}
	}

	return Reader.ReadBytes(Reader.Remaining(), OutPublish.Payload);
}

bool FGSMQTTPacket::EncodeRemainingLength(int32 Length, TArray<uint8>& OutBytes)
{
	if (Length < 0 || Length > MaxRemainingLength)
	{
		return false;
	}

	OutBytes.Reset();
	do
	{
		uint8 EncodedByte = Length % 128;
		Length /= 128;
		if (Length > 0)
		{
			EncodedByte |= 128;
		}
		OutBytes.Add(EncodedByte);
	}
	while (Length > 0);

	return true;
}

bool FGSMQTTPacket::DecodeRemainingLengthByte(uint8 EncodedByte, int32& InOutMultiplier, int32& InOutValue, bool& bOutComplete)
{
	InOutValue += (EncodedByte & 127) * InOutMultiplier;
	if (InOutValue > MaxRemainingLength)
	{
		return false;
	}

	bOutComplete = (EncodedByte & 128) == 0;
	InOutMultiplier *= 128;
	return InOutMultiplier <= 128 * 128 * 128 * 128;
}

void FGSMQTTPacket::AppendUInt16(TArray<uint8>& OutBytes, uint16 Value)
{
	OutBytes.Add(static_cast<uint8>((Value >> 8) & 0xFF));
	OutBytes.Add(static_cast<uint8>(Value & 0xFF));
}

void FGSMQTTPacket::AppendString(TArray<uint8>& OutBytes, const FString& Value)
{
	const TArray<uint8> Bytes = StringToUtf8Bytes(Value);
	AppendUInt16(OutBytes, static_cast<uint16>(Bytes.Num()));
	OutBytes.Append(Bytes);
}

void FGSMQTTPacket::AppendFixedHeader(TArray<uint8>& OutPacket, EGSMQTTPacketType Type, uint8 Flags, int32 RemainingLength)
{
	OutPacket.Add(static_cast<uint8>((static_cast<uint8>(Type) << 4) | (Flags & 0x0F)));
	TArray<uint8> RemainingLengthBytes;
	EncodeRemainingLength(RemainingLength, RemainingLengthBytes);
	OutPacket.Append(RemainingLengthBytes);
}
