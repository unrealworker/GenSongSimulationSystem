#pragma once

#include "CoreMinimal.h"

class FGSMQTTTopicFilter
{
public:
	static bool IsValidFilter(const FString& TopicFilter);
	static bool Matches(const FString& TopicFilter, const FString& TopicName);
};
