// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Components/Widget.h"
#include "Fonts/SlateFontInfo.h"
#include "Styling/SlateBrush.h"
#include "Styling/SlateColor.h"
#include "Styling/SlateTypes.h"
#include "GSSIpPortInputWidget.generated.h"

class SBorder;
class SEditableTextBox;
class SHorizontalBox;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FGSSOnIpPortChanged, const FString&, IpAddress, int32, Port);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FGSSOnIpPortCommitted, const FString&, IpAddress, int32, Port, ETextCommit::Type, CommitMethod);

// IP 端口输入框的宽度布局模式。
UENUM(BlueprintType)
enum class EGSSIpPortInputWidthMode : uint8
{
	// 使用固定宽度，IPPartWidth 和 PortWidth 表示像素宽度。
	AutoWidth = 0 UMETA(DisplayName = "Auto Width"),
	// 使用自适应填充，IPPartWidth 和 PortWidth 表示填充比例。
	FillWidth = 1 UMETA(DisplayName = "Fill Width")
};

// 用于蓝图 UserWidget 的 IP 和端口输入控件。
UCLASS(meta = (DisplayName = "GSS IP Port Input"))
class GS_SIMULATIONSYSTEM_API UGSSIpPortInputWidget : public UWidget
{
	GENERATED_BODY()

public:
	UGSSIpPortInputWidget(const FObjectInitializer& ObjectInitializer);

	// IP 地址第一段，范围 0-255。
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Content", meta = (ClampMin = "0", ClampMax = "255", UIMin = "0", UIMax = "255"))
	int32 IpPartA = 127;

	// IP 地址第二段，范围 0-255。
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Content", meta = (ClampMin = "0", ClampMax = "255", UIMin = "0", UIMax = "255"))
	int32 IpPartB = 0;

	// IP 地址第三段，范围 0-255。
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Content", meta = (ClampMin = "0", ClampMax = "255", UIMin = "0", UIMax = "255"))
	int32 IpPartC = 0;

	// IP 地址第四段，范围 0-255。
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Content", meta = (ClampMin = "0", ClampMax = "255", UIMin = "0", UIMax = "255"))
	int32 IpPartD = 1;

	// 端口号，必须大于 0。
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Content", meta = (ClampMin = "1", UIMin = "1"))
	int32 Port = 8080;

	// 控件外层 Border 的背景样式。
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Style")
	FSlateBrush BorderBackground;

	// 控件外层 Border 的内边距。
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Style")
	FMargin BorderPadding = FMargin(4.0f);

	// 每个数字输入框的样式。
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Style")
	FEditableTextBoxStyle TextBoxStyle;

	// 输入框字体，可在细节面板设置字体大小和字形。
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Style")
	FSlateFontInfo Font;

	// 输入框文字颜色。
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Style")
	FSlateColor TextColor;

	// 分隔符文字颜色。
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Style")
	FSlateColor SeparatorColor;

	// 输入框宽度模式：AutoWidth 时使用固定宽度，FillWidth 时使用比例填充。
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Layout")
	EGSSIpPortInputWidthMode WidthMode = EGSSIpPortInputWidthMode::FillWidth;

	// IP 每段输入框宽度。AutoWidth 时表示固定宽度，FillWidth 时表示填充比例。
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Layout", meta = (ClampMin = "1.0", UIMin = "1.0", DisplayName = "IP Part Width"))
	float IpPartWidth = 100.0f;

	// 端口输入框宽度。AutoWidth 时表示固定宽度，FillWidth 时表示填充比例。
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Layout", meta = (ClampMin = "1.0", UIMin = "1.0", DisplayName = "Port Width"))
	float PortWidth = 120.0f;

	// 数值变化时广播当前 IP 字符串和端口。
	UPROPERTY(BlueprintAssignable, Category = "IPPortInput|Events")
	FGSSOnIpPortChanged OnAddressChanged;

	// 输入提交时广播当前 IP 字符串、端口和提交方式。
	UPROPERTY(BlueprintAssignable, Category = "IPPortInput|Events")
	FGSSOnIpPortCommitted OnAddressCommitted;

	UFUNCTION(BlueprintCallable, Category = "IPPortInput")
	void SetAddress(const FString& InIpAddress, int32 InPort);

	UFUNCTION(BlueprintPure, Category = "IPPortInput")
	FString GetIpAddress() const;

	UFUNCTION(BlueprintPure, Category = "IPPortInput")
	int32 GetPort() const;

	UFUNCTION(BlueprintPure, Category = "IPPortInput")
	void GetIpParts(int32& OutIpPartA, int32& OutIpPartB, int32& OutIpPartC, int32& OutIpPartD) const;

	UFUNCTION(BlueprintPure, Category = "IPPortInput")
	bool IsValidAddress() const;

	virtual void SynchronizeProperties() override;
	virtual void ReleaseSlateResources(bool bReleaseChildren) override;

#if WITH_EDITOR
	virtual const FText GetPaletteCategory() override;
#endif

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;

private:
	void AddTextBoxSlot(const TSharedRef<SHorizontalBox>& Row, int32 FieldIndex, float WidthValue);
	TSharedRef<SWidget> BuildTextBox(int32 FieldIndex, float WidthValue);
	void ApplyStyle();
	void RefreshTextBoxes();
	void HandleTextChanged(const FText& NewText, int32 FieldIndex);
	void HandleTextCommitted(const FText& NewText, ETextCommit::Type CommitMethod, int32 FieldIndex);
	FReply HandleTextBoxKeyDown(const FGeometry& Geometry, const FKeyEvent& KeyEvent, int32 FieldIndex);
	bool VerifyTextChanged(const FText& NewText, FText& OutErrorMessage, int32 FieldIndex) const;
	void SetFieldValueFromText(int32 FieldIndex, const FString& Text);
	void FocusField(int32 FieldIndex);
	int32 GetFieldValue(int32 FieldIndex) const;
	void SetFieldValue(int32 FieldIndex, int32 NewValue);
	int32 GetMaxValueForField(int32 FieldIndex) const;
	int32 GetMaxLengthForField(int32 FieldIndex) const;
	bool IsIpField(int32 FieldIndex) const;
	FString SanitizeTextForField(const FString& Text, int32 FieldIndex) const;
	void BroadcastAddressChanged();

	TArray<TSharedPtr<SEditableTextBox>> TextBoxes;
	TSharedPtr<SBorder> MyBorder;
	bool bUpdatingTextFromCode = false;
};
