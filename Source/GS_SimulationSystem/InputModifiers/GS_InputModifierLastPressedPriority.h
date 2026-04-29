// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "InputModifiers.h"
#include "GS_InputModifierLastPressedPriority.generated.h"

class UEnhancedPlayerInput;

/**
 * For paired digital axis keys such as W/S or A/D, keeps only the most recently pressed key active.
 * Usage example:
 * - W mapping: ThisKey = W, OppositeKey = S, OutputValue = 1
 * - S mapping: ThisKey = S, OppositeKey = W, OutputValue = -1
 */
UCLASS(Blueprintable, EditInlineNew, CollapseCategories, meta = (DisplayName = "GS Last Pressed Priority"))
class GS_SIMULATIONSYSTEM_API UGS_InputModifierLastPressedPriority : public UInputModifier
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GS|Input Modifier")
	FKey ThisKey;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GS|Input Modifier")
	FKey OppositeKey;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GS|Input Modifier")
	float OutputValue = 1.0f;

protected:
	virtual FInputActionValue ModifyRaw_Implementation(
		const UEnhancedPlayerInput* PlayerInput,
		FInputActionValue CurrentValue,
		float DeltaTime) override;
};
