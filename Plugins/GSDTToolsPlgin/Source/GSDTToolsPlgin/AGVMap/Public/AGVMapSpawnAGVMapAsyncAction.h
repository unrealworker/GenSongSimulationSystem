#pragma once

#include "CoreMinimal.h"
#include "AGVMapActorBase.h"
#include "Kismet/BlueprintAsyncActionBase.h"
#include "AGVMapSpawnAGVMapAsyncAction.generated.h"

class AAGVMapManager;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FAGVMapSpawnAGVMapResultDelegate, const FAGVMapSpawnResult&, Result);

UCLASS()
class GSDTTOOLSPLGIN_API UAGVMapSpawnAGVMapAsyncAction : public UBlueprintAsyncActionBase
{
	GENERATED_BODY()

public:
	UPROPERTY(BlueprintAssignable)
	FAGVMapSpawnAGVMapResultDelegate Completed;

	UPROPERTY(BlueprintAssignable)
	FAGVMapSpawnAGVMapResultDelegate Failed;

	UPROPERTY(BlueprintAssignable)
	FAGVMapSpawnAGVMapResultDelegate Progress;

	UFUNCTION(BlueprintCallable, Category = "GSDT Tools|AGVMap", meta = (BlueprintInternalUseOnly = "true"))
	static UAGVMapSpawnAGVMapAsyncAction* SpawnAGVMap(AAGVMapManager* Manager, const FString& MapJsonPath, int32 HISMInstanceBatchSize = 5000, int32 PointCodeLabelBatchSize = 1000);

	virtual void Activate() override;

private:
	void PollSpawnProgress();
	void BroadcastCompleted(const FAGVMapSpawnResult& Result);
	void BroadcastFailed(const FText& Error);
	void BroadcastProgress(float InProgress);

	UPROPERTY()
	TObjectPtr<AAGVMapManager> Manager;

	UPROPERTY()
	FString MapJsonPath;

	UPROPERTY()
	FAGVMapSpawnResult LastResult;

	int32 HISMInstanceBatchSize = 5000;
	int32 PointCodeLabelBatchSize = 1000;

	bool bStarted = false;
	bool bFinished = false;
	float LastProgress = 0.0f;
};
