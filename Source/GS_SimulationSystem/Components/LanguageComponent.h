// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "LanguageComponent.generated.h"

USTRUCT()
struct FGSS_LanguageTable
{
	GENERATED_BODY()

	UPROPERTY()
	TMap<FString, FString> Translations;
};

USTRUCT(BlueprintType)
struct FGSS_LanguageCsvColumnMapping
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "GS|Language")
	int32 ColumnIndex = INDEX_NONE;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "GS|Language")
	FString ColumnName;
};

UENUM(BlueprintType)
enum class EGSS_LanguageType : uint8
{
	Chinese = 0 UMETA(DisplayName = "Chinese"),
	English = 1 UMETA(DisplayName = "English"),
	French = 2 UMETA(DisplayName = "French")
};

UCLASS(ClassGroup = (Custom), meta = (BlueprintSpawnableComponent))
class GS_SIMULATIONSYSTEM_API ULanguageComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	ULanguageComponent();

protected:
	virtual void BeginPlay() override;

public:
	UFUNCTION(BlueprintCallable, Category = "GS|Language")
	FString GetTranslate(const FString& ChineseText, EGSS_LanguageType TargetLanguage) const;

	UFUNCTION(BlueprintPure, Category = "GS|Language")
	FString Translate(const FString& ChineseText) const;

	UFUNCTION(BlueprintCallable, Category = "GS|Language")
	bool SetLanguage(EGSS_LanguageType NewLanguage);

	UFUNCTION(BlueprintPure, Category = "GS|Language")
	EGSS_LanguageType GetLanguage() const;

	UFUNCTION(BlueprintCallable, Category = "GS|Language")
	bool ReloadLanguageTable();

	UFUNCTION(BlueprintCallable, Category = "GS|Language")
	bool SaveLanguage() const;

protected:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "GS|Language")
	EGSS_LanguageType CurrentLanguage;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "GS|Language")
	FDirectoryPath LanguageFilesDirectory;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "GS|Language")
	FString LanguageFileName;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "GS|Language")
	int32 ChineseColumnIndex;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "GS|Language")
	FString ChineseColumnName;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "GS|Language")
	TMap<EGSS_LanguageType, FGSS_LanguageCsvColumnMapping> LanguageColumnMappings;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "GS|Language|Config")
	FString LanguageConfigSection;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "GS|Language|Config")
	FString LanguageConfigKey;

private:
	void LoadCurrentLanguageFromConfig();
	bool LoadLanguageFile();
	bool ParseLanguageCsv(const FString& CsvContent);
	FString GetLanguageFilePath() const;
	bool ParseCsvLine(const FString& Line, TArray<FString>& OutColumns) const;
	static FString UnescapeCsvCell(const FString& Cell);
	int32 ResolveColumnIndex(const TArray<FString>& HeaderColumns, const FGSS_LanguageCsvColumnMapping& Mapping) const;
	int32 ResolveChineseColumnIndex(const TArray<FString>& HeaderColumns) const;

	UPROPERTY()
	TMap<EGSS_LanguageType, FGSS_LanguageTable> LanguageTables;
};
