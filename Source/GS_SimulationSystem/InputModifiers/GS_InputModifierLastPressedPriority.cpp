// Fill out your copyright notice in the Description page of Project Settings.

#include "GS_InputModifierLastPressedPriority.h"

#include "EnhancedPlayerInput.h"

namespace GSInputModifierLastPressedPriority
{
	static FInputActionValue MakeZeroValue(const FInputActionValue& TemplateValue)
	{
		return FInputActionValue(TemplateValue.GetValueType(), FVector::ZeroVector);
	}

	static FInputActionValue MakeOutputValue(const FInputActionValue& TemplateValue, float ScalarValue)
	{
		switch (TemplateValue.GetValueType())
		{
		case EInputActionValueType::Boolean:
			return FInputActionValue(ScalarValue > 0.0f);

		case EInputActionValueType::Axis1D:
			return FInputActionValue(ScalarValue);

		case EInputActionValueType::Axis2D:
			return FInputActionValue(FVector2D(ScalarValue, 0.0f));

		case EInputActionValueType::Axis3D:
		default:
			return FInputActionValue(FVector(ScalarValue, 0.0f, 0.0f));
		}
	}
}

FInputActionValue UGS_InputModifierLastPressedPriority::ModifyRaw_Implementation(
	const UEnhancedPlayerInput* PlayerInput,
	FInputActionValue CurrentValue,
	float DeltaTime)
{
	Super::ModifyRaw_Implementation(PlayerInput, CurrentValue, DeltaTime);

	const float InputMagnitude = FMath::Abs(CurrentValue.Get<FInputActionValue::Axis1D>());
	if (InputMagnitude <= KINDA_SMALL_NUMBER)
	{
		return GSInputModifierLastPressedPriority::MakeZeroValue(CurrentValue);
	}

	if (!PlayerInput || !ThisKey.IsValid())
	{
		return GSInputModifierLastPressedPriority::MakeOutputValue(CurrentValue, OutputValue * InputMagnitude);
	}

	if (!PlayerInput->IsPressed(ThisKey))
	{
		return GSInputModifierLastPressedPriority::MakeZeroValue(CurrentValue);
	}

	if (OppositeKey.IsValid() && PlayerInput->IsPressed(OppositeKey))
	{
		if (PlayerInput->WasJustPressed(OppositeKey))
		{
			return GSInputModifierLastPressedPriority::MakeZeroValue(CurrentValue);
		}

		if (!PlayerInput->WasJustPressed(ThisKey))
		{
			const float ThisKeyTimeDown = PlayerInput->GetTimeDown(ThisKey);
			const float OppositeKeyTimeDown = PlayerInput->GetTimeDown(OppositeKey);
			if (ThisKeyTimeDown > OppositeKeyTimeDown)
			{
				return GSInputModifierLastPressedPriority::MakeZeroValue(CurrentValue);
			}
		}
	}

	return GSInputModifierLastPressedPriority::MakeOutputValue(CurrentValue, OutputValue * InputMagnitude);
}
