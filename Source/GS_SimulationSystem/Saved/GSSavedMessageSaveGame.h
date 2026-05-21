#pragma once

#include "CoreMinimal.h"
#include "GameFramework/SaveGame.h"
#include "../GS_Struct.h"
#include "GSSavedMessageSaveGame.generated.h"

UCLASS()
class GS_SIMULATIONSYSTEM_API UGSSavedMessageSaveGame : public USaveGame
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GSSavedMessage")
	FGSS_SavedMessageList SavedMessageList;
};
