// Fill out your copyright notice in the Description page of Project Settings.

#include "LanguageComponent.h"

#include "HAL/FileManager.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

ULanguageComponent::ULanguageComponent()
{
	PrimaryComponentTick.bCanEverTick = false;

	CurrentLanguage = EGSS_LanguageType::Chinese;
	LanguageFilesDirectory.Path = TEXT("Config");
	LanguageFileName = TEXT("Language.csv");
	ChineseColumnIndex = 0;
	ChineseColumnName = TEXT("Chinese");
	LanguageConfigSection = TEXT("GS.Language");
	LanguageConfigKey = TEXT("CurrentLanguage");

	FGSS_LanguageCsvColumnMapping EnglishMapping;
	EnglishMapping.ColumnIndex = 1;
	EnglishMapping.ColumnName = TEXT("English");
	LanguageColumnMappings.Add(EGSS_LanguageType::English, EnglishMapping);

	FGSS_LanguageCsvColumnMapping FrenchMapping;
	FrenchMapping.ColumnIndex = 2;
	FrenchMapping.ColumnName = TEXT("French");
	LanguageColumnMappings.Add(EGSS_LanguageType::French, FrenchMapping);
}

void ULanguageComponent::BeginPlay()
{
	Super::BeginPlay();

	ReloadLanguageTable();
	LoadCurrentLanguageFromConfig();
}

FString ULanguageComponent::GetTranslate(const FString& ChineseText, EGSS_LanguageType TargetLanguage) const
{
	if (ChineseText.IsEmpty() || TargetLanguage == EGSS_LanguageType::Chinese)
	{
		return ChineseText;
	}

	const FGSS_LanguageTable* LanguageTable = LanguageTables.Find(TargetLanguage);
	if (LanguageTable == nullptr)
	{
		return ChineseText;
	}

	const FString* FoundTranslation = LanguageTable->Translations.Find(ChineseText);
	if (FoundTranslation == nullptr || FoundTranslation->TrimStartAndEnd().IsEmpty())
	{
		return ChineseText;
	}

	return *FoundTranslation;
}

FString ULanguageComponent::Translate(const FString& ChineseText) const
{
	return GetTranslate(ChineseText, CurrentLanguage);
}

bool ULanguageComponent::SetLanguage(EGSS_LanguageType NewLanguage)
{
	if (NewLanguage != EGSS_LanguageType::Chinese &&
		!LanguageTables.Contains(NewLanguage) &&
		!LoadLanguageFile())
	{
		return false;
	}

	CurrentLanguage = NewLanguage;
	return SaveLanguage();
}

EGSS_LanguageType ULanguageComponent::GetLanguage() const
{
	return CurrentLanguage;
}

bool ULanguageComponent::ReloadLanguageTable()
{
	LanguageTables.Empty();
	return LoadLanguageFile();
}

bool ULanguageComponent::SaveLanguage() const
{
	if (LanguageConfigSection.IsEmpty() || LanguageConfigKey.IsEmpty() || GConfig == nullptr)
	{
		return false;
	}

	GConfig->SetInt(*LanguageConfigSection, *LanguageConfigKey, static_cast<int32>(CurrentLanguage), GGameIni);
	GConfig->Flush(false, GGameIni);
	return true;
}

void ULanguageComponent::LoadCurrentLanguageFromConfig()
{
	if (LanguageConfigSection.IsEmpty() || LanguageConfigKey.IsEmpty() || GConfig == nullptr)
	{
		return;
	}

	int32 SavedLanguageValue = static_cast<int32>(EGSS_LanguageType::Chinese);
	if (!GConfig->GetInt(*LanguageConfigSection, *LanguageConfigKey, SavedLanguageValue, GGameIni))
	{
		return;
	}

	const EGSS_LanguageType SavedLanguage = static_cast<EGSS_LanguageType>(SavedLanguageValue);
	SetLanguage(SavedLanguage);
}

bool ULanguageComponent::LoadLanguageFile()
{
	const FString FilePath = GetLanguageFilePath();
	if (FilePath.IsEmpty() || !IFileManager::Get().FileExists(*FilePath))
	{
		return false;
	}

	FString CsvContent;
	if (!FFileHelper::LoadFileToString(CsvContent, *FilePath))
	{
		return false;
	}

	return ParseLanguageCsv(CsvContent);
}

bool ULanguageComponent::ParseLanguageCsv(const FString& CsvContent)
{
	TArray<FString> Lines;
	CsvContent.ParseIntoArrayLines(Lines, true);
	if (Lines.Num() <= 0)
	{
		return false;
	}

	TArray<FString> HeaderColumns;
	if (!ParseCsvLine(Lines[0].TrimStartAndEnd(), HeaderColumns) || HeaderColumns.Num() <= 0)
	{
		return false;
	}

	const int32 ResolvedChineseColumnIndex = ResolveChineseColumnIndex(HeaderColumns);
	if (!HeaderColumns.IsValidIndex(ResolvedChineseColumnIndex))
	{
		return false;
	}

	TMap<EGSS_LanguageType, int32> ResolvedLanguageColumnIndexes;
	for (const TPair<EGSS_LanguageType, FGSS_LanguageCsvColumnMapping>& MappingPair : LanguageColumnMappings)
	{
		if (MappingPair.Key == EGSS_LanguageType::Chinese)
		{
			continue;
		}

		const int32 ColumnIndex = ResolveColumnIndex(HeaderColumns, MappingPair.Value);
		if (HeaderColumns.IsValidIndex(ColumnIndex))
		{
			ResolvedLanguageColumnIndexes.Add(MappingPair.Key, ColumnIndex);
		}
	}

	TMap<EGSS_LanguageType, FGSS_LanguageTable> NewLanguageTables;
	for (const TPair<EGSS_LanguageType, int32>& ColumnPair : ResolvedLanguageColumnIndexes)
	{
		NewLanguageTables.Add(ColumnPair.Key, FGSS_LanguageTable());
	}

	for (int32 LineIndex = 1; LineIndex < Lines.Num(); ++LineIndex)
	{
		const FString TrimmedLine = Lines[LineIndex].TrimStartAndEnd();
		if (TrimmedLine.IsEmpty())
		{
			continue;
		}

		TArray<FString> Columns;
		if (!ParseCsvLine(TrimmedLine, Columns) || !Columns.IsValidIndex(ResolvedChineseColumnIndex))
		{
			continue;
		}

		const FString ChineseText = Columns[ResolvedChineseColumnIndex].TrimStartAndEnd();
		if (ChineseText.IsEmpty())
		{
			continue;
		}

		for (const TPair<EGSS_LanguageType, int32>& ColumnPair : ResolvedLanguageColumnIndexes)
		{
			if (!Columns.IsValidIndex(ColumnPair.Value))
			{
				continue;
			}

			FGSS_LanguageTable* LanguageTable = NewLanguageTables.Find(ColumnPair.Key);
			if (LanguageTable == nullptr)
			{
				continue;
			}

			LanguageTable->Translations.Add(ChineseText, Columns[ColumnPair.Value].TrimStartAndEnd());
		}
	}

	LanguageTables = MoveTemp(NewLanguageTables);
	return true;
}

FString ULanguageComponent::GetLanguageFilePath() const
{
	if (LanguageFileName.IsEmpty())
	{
		return FString();
	}

	const FString BaseDirectory = FPaths::ProjectDir()/ LanguageFilesDirectory.Path;
	return BaseDirectory / LanguageFileName;
}

bool ULanguageComponent::ParseCsvLine(const FString& Line, TArray<FString>& OutColumns) const
{
	OutColumns.Reset();

	FString CurrentCell;
	bool bInsideQuotes = false;

	for (int32 Index = 0; Index < Line.Len(); ++Index)
	{
		const TCHAR CurrentChar = Line[Index];
		if (CurrentChar == TEXT('"'))
		{
			const bool bHasEscapedQuote = bInsideQuotes && Index + 1 < Line.Len() && Line[Index + 1] == TEXT('"');
			if (bHasEscapedQuote)
			{
				CurrentCell.AppendChar(TEXT('"'));
				++Index;
			}
			else
			{
				bInsideQuotes = !bInsideQuotes;
			}

			continue;
		}

		if (CurrentChar == TEXT(',') && !bInsideQuotes)
		{
			OutColumns.Add(UnescapeCsvCell(CurrentCell));
			CurrentCell.Reset();
			continue;
		}

		CurrentCell.AppendChar(CurrentChar);
	}

	if (bInsideQuotes)
	{
		return false;
	}

	OutColumns.Add(UnescapeCsvCell(CurrentCell));
	return OutColumns.Num() > 0;
}

FString ULanguageComponent::UnescapeCsvCell(const FString& Cell)
{
	FString Result = Cell.TrimStartAndEnd();
	Result.ReplaceInline(TEXT("\"\""), TEXT("\""));
	return Result;
}

int32 ULanguageComponent::ResolveColumnIndex(const TArray<FString>& HeaderColumns, const FGSS_LanguageCsvColumnMapping& Mapping) const
{
	if (!Mapping.ColumnName.IsEmpty())
	{
		for (int32 Index = 0; Index < HeaderColumns.Num(); ++Index)
		{
			if (HeaderColumns[Index].Equals(Mapping.ColumnName, ESearchCase::IgnoreCase))
			{
				return Index;
			}
		}
	}

	return Mapping.ColumnIndex;
}

int32 ULanguageComponent::ResolveChineseColumnIndex(const TArray<FString>& HeaderColumns) const
{
	if (!ChineseColumnName.IsEmpty())
	{
		for (int32 Index = 0; Index < HeaderColumns.Num(); ++Index)
		{
			if (HeaderColumns[Index].Equals(ChineseColumnName, ESearchCase::IgnoreCase))
			{
				return Index;
			}
		}
	}

	return ChineseColumnIndex;
}
