#include "GSMQTTTopicFilter.h"

bool FGSMQTTTopicFilter::IsValidFilter(const FString& TopicFilter)
{
	if (TopicFilter.IsEmpty())
	{
		return false;
	}

	TArray<FString> Levels;
	TopicFilter.ParseIntoArray(Levels, TEXT("/"), false);

	for (int32 Index = 0; Index < Levels.Num(); ++Index)
	{
		const FString& Level = Levels[Index];
		if (Level.Contains(TEXT("#")))
		{
			if (Level != TEXT("#") || Index != Levels.Num() - 1)
			{
				return false;
			}
		}

		if (Level.Contains(TEXT("+")) && Level != TEXT("+"))
		{
			return false;
		}
	}

	return true;
}

bool FGSMQTTTopicFilter::Matches(const FString& TopicFilter, const FString& TopicName)
{
	if (!IsValidFilter(TopicFilter) || TopicName.IsEmpty())
	{
		return false;
	}

	TArray<FString> FilterLevels;
	TArray<FString> TopicLevels;
	TopicFilter.ParseIntoArray(FilterLevels, TEXT("/"), false);
	TopicName.ParseIntoArray(TopicLevels, TEXT("/"), false);

	for (int32 Index = 0; Index < FilterLevels.Num(); ++Index)
	{
		const FString& FilterLevel = FilterLevels[Index];
		if (FilterLevel == TEXT("#"))
		{
			return true;
		}

		if (!TopicLevels.IsValidIndex(Index))
		{
			return false;
		}

		if (FilterLevel != TEXT("+") && FilterLevel != TopicLevels[Index])
		{
			return false;
		}
	}

	return FilterLevels.Num() == TopicLevels.Num();
}
