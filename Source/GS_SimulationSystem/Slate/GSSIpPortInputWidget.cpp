// Fill out your copyright notice in the Description page of Project Settings.

#include "GSSIpPortInputWidget.h"

#include "Brushes/SlateRoundedBoxBrush.h"
#include "Engine/Font.h"
#include "Framework/Application/SlateApplication.h"
#include "InputCoreTypes.h"
#include "Styling/CoreStyle.h"
#include "UObject/ConstructorHelpers.h"
#include "Widgets/Input/SEditableTextBox.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(GSSIpPortInputWidget)

#define LOCTEXT_NAMESPACE "GSSIpPortInputWidget"

namespace GSSIpPortInput
{
	constexpr int32 IpPartCount = 4;
	constexpr int32 PortFieldIndex = 4;
	constexpr int32 TotalFieldCount = 5;
}

UGSSIpPortInputWidget::UGSSIpPortInputWidget(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	if (!IsRunningDedicatedServer())
	{
		static ConstructorHelpers::FObjectFinder<UFont> RobotoFontObj(*UWidget::GetDefaultFontName());
		Font = FSlateFontInfo(RobotoFontObj.Object, 12, FName("Regular"));
	}

	TextBoxStyle = FCoreStyle::Get().GetWidgetStyle<FEditableTextBoxStyle>("NormalEditableTextBox");
	TextColor = FSlateColor(FLinearColor(0.02f, 0.02f, 0.02f, 1.0f));
	SeparatorColor = TextColor;

	const FLinearColor InputBackgroundColor = FLinearColor::White;
	const FLinearColor InputOutlineColor = FLinearColor(0.78f, 0.78f, 0.78f, 1.0f);
	const FSlateRoundedBoxBrush NormalInputBrush(InputBackgroundColor, 2.0f, InputOutlineColor, 1.0f);
	const FSlateRoundedBoxBrush HoveredInputBrush(InputBackgroundColor, 2.0f, FLinearColor(0.68f, 0.68f, 0.68f, 1.0f), 1.0f);
	const FSlateRoundedBoxBrush FocusedInputBrush(InputBackgroundColor, 2.0f, FLinearColor(0.42f, 0.62f, 0.95f, 1.0f), 1.0f);

	TextBoxStyle.SetBackgroundImageNormal(NormalInputBrush)
		.SetBackgroundImageHovered(HoveredInputBrush)
		.SetBackgroundImageFocused(FocusedInputBrush)
		.SetBackgroundImageReadOnly(NormalInputBrush)
		.SetForegroundColor(TextColor)
		.SetFocusedForegroundColor(TextColor)
		.SetReadOnlyForegroundColor(TextColor)
		.SetBackgroundColor(FSlateColor(InputBackgroundColor));
	TextBoxStyle.TextStyle.SetColorAndOpacity(TextColor);
}

void UGSSIpPortInputWidget::SetAddress(const FString& InIpAddress, int32 InPort)
{
	TArray<FString> Parts;
	InIpAddress.ParseIntoArray(Parts, TEXT("."));
	if (Parts.Num() == GSSIpPortInput::IpPartCount)
	{
		for (int32 Index = 0; Index < GSSIpPortInput::IpPartCount; ++Index)
		{
			SetFieldValue(Index, FCString::Atoi(*Parts[Index]));
		}
	}

	SetFieldValue(GSSIpPortInput::PortFieldIndex, InPort);
	RefreshTextBoxes();
	BroadcastAddressChanged();
}

FString UGSSIpPortInputWidget::GetIpAddress() const
{
	return FString::Printf(TEXT("%d.%d.%d.%d"), IpPartA, IpPartB, IpPartC, IpPartD);
}

int32 UGSSIpPortInputWidget::GetPort() const
{
	return Port;
}

void UGSSIpPortInputWidget::GetIpParts(int32& OutIpPartA, int32& OutIpPartB, int32& OutIpPartC, int32& OutIpPartD) const
{
	OutIpPartA = IpPartA;
	OutIpPartB = IpPartB;
	OutIpPartC = IpPartC;
	OutIpPartD = IpPartD;
}

bool UGSSIpPortInputWidget::IsValidAddress() const
{
	return IpPartA >= 0 && IpPartA <= 255 &&
		IpPartB >= 0 && IpPartB <= 255 &&
		IpPartC >= 0 && IpPartC <= 255 &&
		IpPartD >= 0 && IpPartD <= 255 &&
		Port > 0;
}

void UGSSIpPortInputWidget::SynchronizeProperties()
{
	Super::SynchronizeProperties();

	IpPartA = FMath::Clamp(IpPartA, 0, 255);
	IpPartB = FMath::Clamp(IpPartB, 0, 255);
	IpPartC = FMath::Clamp(IpPartC, 0, 255);
	IpPartD = FMath::Clamp(IpPartD, 0, 255);
	Port = FMath::Max(Port, 1);

	ApplyStyle();
	RefreshTextBoxes();
}

void UGSSIpPortInputWidget::ReleaseSlateResources(bool bReleaseChildren)
{
	Super::ReleaseSlateResources(bReleaseChildren);

	MyBorder.Reset();
	TextBoxes.Empty();
}

TSharedRef<SWidget> UGSSIpPortInputWidget::RebuildWidget()
{
	TextBoxes.SetNum(GSSIpPortInput::TotalFieldCount);

	TSharedRef<SHorizontalBox> Row = SNew(SHorizontalBox);
	AddTextBoxSlot(Row, 0, IpPartWidth);

	Row->AddSlot()
		.AutoWidth()
		.VAlign(VAlign_Center)
		[
			SNew(STextBlock)
			.Text(FText::FromString(TEXT(".")))
			.Font(Font)
			.ColorAndOpacity(SeparatorColor)
		];
	AddTextBoxSlot(Row, 1, IpPartWidth);

	Row->AddSlot()
		.AutoWidth()
		.VAlign(VAlign_Center)
		[
			SNew(STextBlock)
			.Text(FText::FromString(TEXT(".")))
			.Font(Font)
			.ColorAndOpacity(SeparatorColor)
		];
	AddTextBoxSlot(Row, 2, IpPartWidth);

	Row->AddSlot()
		.AutoWidth()
		.VAlign(VAlign_Center)
		[
			SNew(STextBlock)
			.Text(FText::FromString(TEXT(".")))
			.Font(Font)
			.ColorAndOpacity(SeparatorColor)
		];
	AddTextBoxSlot(Row, 3, IpPartWidth);

	Row->AddSlot()
		.AutoWidth()
		.VAlign(VAlign_Center)
		.Padding(4.0f, 0.0f)
		[
			SNew(STextBlock)
			.Text(FText::FromString(TEXT(":")))
			.Font(Font)
			.ColorAndOpacity(SeparatorColor)
		];
	AddTextBoxSlot(Row, GSSIpPortInput::PortFieldIndex, PortWidth);

	SAssignNew(MyBorder, SBorder)
		.BorderImage(&BorderBackground)
		.Padding(BorderPadding)
		[
			Row
		];

	RefreshTextBoxes();
	return MyBorder.ToSharedRef();
}

void UGSSIpPortInputWidget::AddTextBoxSlot(const TSharedRef<SHorizontalBox>& Row, int32 FieldIndex, float WidthValue)
{
	if (WidthMode == EGSSIpPortInputWidthMode::FillWidth)
	{
		Row->AddSlot()
			.FillWidth(FMath::Max(WidthValue, KINDA_SMALL_NUMBER))
			[
				BuildTextBox(FieldIndex, WidthValue)
			];
	}
	else
	{
		Row->AddSlot()
			.AutoWidth()
			[
				BuildTextBox(FieldIndex, WidthValue)
			];
	}
}

TSharedRef<SWidget> UGSSIpPortInputWidget::BuildTextBox(int32 FieldIndex, float WidthValue)
{
	TSharedPtr<SEditableTextBox> TextBox;
	SAssignNew(TextBox, SEditableTextBox)
		.Style(&TextBoxStyle)
		.Font(Font)
		.ForegroundColor(TextColor)
		.SelectAllTextWhenFocused(true)
		.ClearKeyboardFocusOnCommit(false)
		.SelectAllTextOnCommit(false)
		.Justification(ETextJustify::Center)
		.OnTextChanged(FOnTextChanged::CreateUObject(this, &UGSSIpPortInputWidget::HandleTextChanged, FieldIndex))
		.OnTextCommitted(FOnTextCommitted::CreateUObject(this, &UGSSIpPortInputWidget::HandleTextCommitted, FieldIndex))
		.OnVerifyTextChanged(FOnVerifyTextChanged::CreateUObject(this, &UGSSIpPortInputWidget::VerifyTextChanged, FieldIndex))
		.OnKeyDownHandler(FOnKeyDown::CreateUObject(this, &UGSSIpPortInputWidget::HandleTextBoxKeyDown, FieldIndex));

	TextBoxes[FieldIndex] = TextBox;

	if (WidthMode == EGSSIpPortInputWidthMode::AutoWidth)
	{
		return SNew(SBox)
			.WidthOverride(WidthValue)
			[
				TextBox.ToSharedRef()
			];
	}

	return SNew(SBox)
		[
			TextBox.ToSharedRef()
		];
}

void UGSSIpPortInputWidget::ApplyStyle()
{
	if (MyBorder.IsValid())
	{
		MyBorder->SetBorderImage(&BorderBackground);
		MyBorder->SetPadding(BorderPadding);
	}

	for (const TSharedPtr<SEditableTextBox>& TextBox : TextBoxes)
	{
		if (!TextBox.IsValid())
		{
			continue;
		}

		TextBox->SetStyle(&TextBoxStyle);
		TextBox->SetFont(Font);
		TextBox->SetForegroundColor(TextColor);
		TextBox->SetJustification(ETextJustify::Center);
	}
}

void UGSSIpPortInputWidget::RefreshTextBoxes()
{
	TGuardValue<bool> Guard(bUpdatingTextFromCode, true);

	for (int32 FieldIndex = 0; FieldIndex < TextBoxes.Num(); ++FieldIndex)
	{
		if (TextBoxes[FieldIndex].IsValid())
		{
			TextBoxes[FieldIndex]->SetText(FText::FromString(FString::FromInt(GetFieldValue(FieldIndex))));
		}
	}
}

void UGSSIpPortInputWidget::HandleTextChanged(const FText& NewText, int32 FieldIndex)
{
	if (bUpdatingTextFromCode || !TextBoxes.IsValidIndex(FieldIndex))
	{
		return;
	}

	const FString SanitizedText = SanitizeTextForField(NewText.ToString(), FieldIndex);
	if (SanitizedText != NewText.ToString())
	{
		TGuardValue<bool> Guard(bUpdatingTextFromCode, true);
		TextBoxes[FieldIndex]->SetText(FText::FromString(SanitizedText));
	}

	if (SanitizedText.IsEmpty())
	{
		SetFieldValue(FieldIndex, IsIpField(FieldIndex) ? 0 : 1);
		BroadcastAddressChanged();
		return;
	}

	SetFieldValueFromText(FieldIndex, SanitizedText);
	BroadcastAddressChanged();

	if (IsIpField(FieldIndex) && SanitizedText.Len() >= GetMaxLengthForField(FieldIndex) && FieldIndex + 1 < GSSIpPortInput::TotalFieldCount)
	{
		FocusField(FieldIndex + 1);
	}
}

void UGSSIpPortInputWidget::HandleTextCommitted(const FText& NewText, ETextCommit::Type CommitMethod, int32 FieldIndex)
{
	if (bUpdatingTextFromCode || !TextBoxes.IsValidIndex(FieldIndex))
	{
		return;
	}

	const FString SanitizedText = SanitizeTextForField(NewText.ToString(), FieldIndex);
	SetFieldValueFromText(FieldIndex, SanitizedText);
	RefreshTextBoxes();
	OnAddressCommitted.Broadcast(GetIpAddress(), Port, CommitMethod);
}

FReply UGSSIpPortInputWidget::HandleTextBoxKeyDown(const FGeometry& Geometry, const FKeyEvent& KeyEvent, int32 FieldIndex)
{
	if (KeyEvent.GetKey() == EKeys::BackSpace && TextBoxes.IsValidIndex(FieldIndex) && TextBoxes[FieldIndex].IsValid())
	{
		if (TextBoxes[FieldIndex]->GetText().IsEmpty() && FieldIndex > 0)
		{
			FocusField(FieldIndex - 1);
			return FReply::Handled();
		}
	}

	return FReply::Unhandled();
}

bool UGSSIpPortInputWidget::VerifyTextChanged(const FText& NewText, FText& OutErrorMessage, int32 FieldIndex) const
{
	const FString Text = NewText.ToString();
	if (Text.IsEmpty())
	{
		return true;
	}

	if (Text.Len() > GetMaxLengthForField(FieldIndex))
	{
		return false;
	}

	for (const TCHAR Character : Text)
	{
		if (!FChar::IsDigit(Character))
		{
			return false;
		}
	}

	return true;
}

void UGSSIpPortInputWidget::SetFieldValueFromText(int32 FieldIndex, const FString& Text)
{
	if (Text.IsEmpty())
	{
		SetFieldValue(FieldIndex, IsIpField(FieldIndex) ? 0 : 1);
		return;
	}

	SetFieldValue(FieldIndex, FCString::Atoi(*Text));
}

void UGSSIpPortInputWidget::FocusField(int32 FieldIndex)
{
	if (!TextBoxes.IsValidIndex(FieldIndex) || !TextBoxes[FieldIndex].IsValid())
	{
		return;
	}

	FSlateApplication::Get().SetKeyboardFocus(TextBoxes[FieldIndex], EFocusCause::SetDirectly);
	TextBoxes[FieldIndex]->SelectAllText();
}

int32 UGSSIpPortInputWidget::GetFieldValue(int32 FieldIndex) const
{
	switch (FieldIndex)
	{
	case 0:
		return IpPartA;
	case 1:
		return IpPartB;
	case 2:
		return IpPartC;
	case 3:
		return IpPartD;
	case GSSIpPortInput::PortFieldIndex:
		return Port;
	default:
		return 0;
	}
}

void UGSSIpPortInputWidget::SetFieldValue(int32 FieldIndex, int32 NewValue)
{
	const int32 ClampedValue = IsIpField(FieldIndex)
		? FMath::Clamp(NewValue, 0, 255)
		: FMath::Max(NewValue, 1);

	switch (FieldIndex)
	{
	case 0:
		IpPartA = ClampedValue;
		break;
	case 1:
		IpPartB = ClampedValue;
		break;
	case 2:
		IpPartC = ClampedValue;
		break;
	case 3:
		IpPartD = ClampedValue;
		break;
	case GSSIpPortInput::PortFieldIndex:
		Port = ClampedValue;
		break;
	default:
		break;
	}
}

int32 UGSSIpPortInputWidget::GetMaxValueForField(int32 FieldIndex) const
{
	return IsIpField(FieldIndex) ? 255 : TNumericLimits<int32>::Max();
}

int32 UGSSIpPortInputWidget::GetMaxLengthForField(int32 FieldIndex) const
{
	return IsIpField(FieldIndex) ? 3 : 5;
}

bool UGSSIpPortInputWidget::IsIpField(int32 FieldIndex) const
{
	return FieldIndex >= 0 && FieldIndex < GSSIpPortInput::IpPartCount;
}

FString UGSSIpPortInputWidget::SanitizeTextForField(const FString& Text, int32 FieldIndex) const
{
	FString Result;
	for (const TCHAR Character : Text)
	{
		if (FChar::IsDigit(Character))
		{
			Result.AppendChar(Character);
		}
	}

	const int32 MaxLength = GetMaxLengthForField(FieldIndex);
	if (Result.Len() > MaxLength)
	{
		Result.LeftInline(MaxLength);
	}

	if (Result.IsEmpty())
	{
		return Result;
	}

	const int32 MaxValue = GetMaxValueForField(FieldIndex);
	const int32 NumericValue = FCString::Atoi(*Result);
	if (NumericValue > MaxValue)
	{
		return FString::FromInt(MaxValue);
	}

	return Result;
}

void UGSSIpPortInputWidget::BroadcastAddressChanged()
{
	if (!IsDesignTime())
	{
		OnAddressChanged.Broadcast(GetIpAddress(), Port);
	}
}

#if WITH_EDITOR
const FText UGSSIpPortInputWidget::GetPaletteCategory()
{
	return LOCTEXT("GSSWidgetPaletteCategory", "GSS");
}
#endif

#undef LOCTEXT_NAMESPACE
