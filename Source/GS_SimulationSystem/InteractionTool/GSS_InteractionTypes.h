// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GSS_InteractionTypes.generated.h"

UENUM(BlueprintType)
enum class EGSS_InteractionDragMoveType : uint8
{
	Free UMETA(DisplayName = "Free"),
	XAxis UMETA(DisplayName = "X Axis"),
	YAxis UMETA(DisplayName = "Y Axis"),
	ZAxis UMETA(DisplayName = "Z Axis")
};
