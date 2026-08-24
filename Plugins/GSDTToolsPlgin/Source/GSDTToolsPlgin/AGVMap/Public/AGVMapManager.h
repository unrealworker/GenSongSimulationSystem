#pragma once

#include "CoreMinimal.h"
#include "AGVMapActorBase.h"
#include "Async/Future.h"
#include "GameFramework/Actor.h"
#include "AGVMapManager.generated.h"

class UMaterialInterface;
class UPrimitiveComponent;
class USceneComponent;
class UAGVMapSpawnAGVMapAsyncAction;

struct FAGVMapAsyncLoadResult
{
	bool bSuccess = false;
	FString NormalizedPath;
	FCompleteMapData MapData;
	FString Error;
};

USTRUCT(BlueprintType)
struct FAGVMapManagerConfig
{
	GENERATED_BODY()

	/** 管理器统一下发到所有生成地图 Actor 的绘制配置。 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GSDT Tools|AGVMap")
	FAGVMapGenerateConfig GenerateConfig;

	/** 生成每张地图时使用的 Actor 类，可指定 AGVMapActorBase 的蓝图子类来配置轴向。 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GSDT Tools|AGVMap")
	TSubclassOf<AGVMapActorBase> MapActorClass;
};

UCLASS(BlueprintType, Blueprintable)
class GSDTTOOLSPLGIN_API AAGVMapManager : public AActor
{
	GENERATED_BODY()

public:
	AAGVMapManager();

	/** 管理器配置：包含全局生成参数和每张地图要生成的 Actor 类型。 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GSDT Tools|AGVMap")
	FAGVMapManagerConfig Config;

	UPROPERTY(VisibleDefaultsOnly, BlueprintReadOnly, Category = "GSDT Tools|AGVMap", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<USceneComponent> DefaultSceneRoot;

	UFUNCTION(BlueprintCallable, Category = "GSDT Tools|AGVMap", meta = (CPP_Default_HISMInstanceBatchSize = "5000", CPP_Default_PointCodeLabelBatchSize = "1000"))
	bool SpawnAGVMap(const FString& MapJsonPath, int32 HISMInstanceBatchSize, int32 PointCodeLabelBatchSize, FAGVMapSpawnResult& OutResult, FText& OutError);

	UFUNCTION(BlueprintCallable, Category = "GSDT Tools|AGVMap")
	bool LoadMapJson(const FString& MapJsonPath, FCompleteMapData& OutMapData, FString& OutError);

	UFUNCTION(BlueprintCallable, Category = "GSDT Tools|AGVMap")
	bool RefreshMapCache(FCompleteMapData& OutMapData, FString& OutError);

	UFUNCTION(BlueprintCallable, Category = "GSDT Tools|AGVMap")
	void ClearMapCache(bool bClearAllCache = false);

	UFUNCTION(BlueprintCallable, Category = "GSDT Tools|AGVMap")
	void ClearGeneratedMaps();

	UFUNCTION(BlueprintPure, Category = "GSDT Tools|AGVMap")
	bool GetLoadedMapData(FCompleteMapData& OutMapData, FString& OutError) const;

	UFUNCTION(BlueprintPure, Category = "GSDT Tools|AGVMap")
	bool GetMapDataByCode(int32 MapCode, FMapData& OutMapData, FText& OutError) const;

	UFUNCTION(BlueprintPure, Category = "GSDT Tools|AGVMap")
	AGVMapActorBase* GetGeneratedMapActorByCode(int32 MapCode, bool& bSuccess, FText& OutError) const;

	/** 确保 MapCode 到地图 Actor 的运行时查询索引可用；编辑器持久化子类会在关卡重开后自动恢复索引。 */
	virtual bool EnsureGeneratedMapIndex(FText& OutError);

	UFUNCTION(BlueprintPure, Category = "GSDT Tools|AGVMap")
	TMap<int32, AGVMapActorBase*> GetGeneratedMapActorMap() const;

	UFUNCTION(BlueprintPure, Category = "GSDT Tools|AGVMap")
	bool IsAGVMapSpawnComplete() const;

	UFUNCTION(BlueprintPure, Category = "GSDT Tools|AGVMap")
	float GetAGVMapSpawnProgressPercent() const;

	UFUNCTION(BlueprintPure, Category = "GSDT Tools|AGVMap")
	bool GetFieldAsString(const FString& FieldPath, FString& OutValue, FString& OutError) const;

	UFUNCTION(BlueprintPure, Category = "GSDT Tools|AGVMap")
	bool GetFieldAsInt(const FString& FieldPath, int32& OutValue, FString& OutError) const;

	UFUNCTION(BlueprintPure, Category = "GSDT Tools|AGVMap")
	bool GetFieldAsFloat(const FString& FieldPath, float& OutValue, FString& OutError) const;

	UFUNCTION(BlueprintPure, Category = "GSDT Tools|AGVMap")
	bool GetFieldAsBool(const FString& FieldPath, bool& OutValue, FString& OutError) const;

	UFUNCTION(BlueprintPure, Category = "GSDT Tools|AGVMap")
	FString GetLoadedMapPath() const;

	UFUNCTION(BlueprintPure, Category = "GSDT Tools|AGVMap")
	bool GetGeneratedNodeWorldLocationByCode(int64 NodeCode, FVector& OutWorldLocation, FAGVMapInfo& OutMapInfo, FText& OutError) const;

	UFUNCTION(BlueprintPure, Category = "GSDT Tools|AGVMap")
	bool ConvertMapCoordinateToWorldLocation(int32 MapCode, int32 MapX, int32 MapY, FVector& OutWorldLocation, FText& OutError) const;

	/** 按 MapCode 将地图坐标和地图局部角度转换为对应 MapActor 当前世界变换。 */
	UFUNCTION(BlueprintPure, Category = "GSDT Tools|AGVMap")
	bool ConvertMapPoseToWorldTransform(int32 MapCode, int32 MapX, int32 MapY, int32 MapYawDegrees, FVector& OutWorldLocation, FRotator& OutWorldRotation, FText& OutError) const;

	UFUNCTION(BlueprintPure, Category = "GSDT Tools|AGVMap")
	bool GetGeneratedPointCodeByHitItem(UPrimitiveComponent* HitComponent, int32 HitItem, int32& OutMapCode, int64& OutNodeCode, FText& OutError) const;

	/** 根据 MapID/MapCode 数组切换已生成地图显示；数组为空时隐藏全部地图。 */
	UFUNCTION(BlueprintCallable, Category = "GSDT Tools|AGVMap", meta = (AutoCreateRefTerm = "MapCodes"))
	bool SetVisibleMapsByCodes(const TArray<int32>& MapCodes, FText& OutError);

	/** 查询指定 MapCode 当前是否被 SetVisibleMapsByCodes 隐藏。 */
	UFUNCTION(BlueprintPure, Category = "GSDT Tools|AGVMap")
	bool IsMapHiddenByCode(int32 MapCode, bool& bIsHidden, FText& OutError) const;

	UFUNCTION(BlueprintCallable, Category = "GSDT Tools|AGVMap", meta = (AutoCreateRefTerm = "NodeCodes"))
	bool DrawRouteByNodeCodesArr(int32 AGVId, const TArray<int32>& NodeCodes, TArray<FMapRoad>& OutRoads, FText& OutError);

	UFUNCTION(BlueprintCallable, Category = "GSDT Tools|AGVMap|Config")
	bool SetAGVMapPointMaterial(UMaterialInterface* NewMaterial, FText& OutError);

	UFUNCTION(BlueprintCallable, Category = "GSDT Tools|AGVMap|Config")
	bool SetAGVMapRoadMaterial(UMaterialInterface* NewMaterial, FText& OutError);

	UFUNCTION(BlueprintCallable, Category = "GSDT Tools|AGVMap|Config")
	bool SetAGVMapRouteHighlightMaterial(UMaterialInterface* NewMaterial, FText& OutError);

	UFUNCTION(BlueprintCallable, Category = "GSDT Tools|AGVMap|Config")
	bool SetAGVMapScaleX(float NewScaleX, FText& OutError);

	UFUNCTION(BlueprintCallable, Category = "GSDT Tools|AGVMap|Config")
	bool SetAGVMapScaleY(float NewScaleY, FText& OutError);

	UFUNCTION(BlueprintCallable, Category = "GSDT Tools|AGVMap|Config")
	bool SetAGVMapPointScale(float NewPointScale, FText& OutError);

	UFUNCTION(BlueprintCallable, Category = "GSDT Tools|AGVMap|Config")
	bool SetAGVMapEnablePointCollision(bool bNewEnablePointCollision, FText& OutError);

	UFUNCTION(BlueprintCallable, Category = "GSDT Tools|AGVMap|Config")
	bool SetAGVMapRoadScale(float NewRoadScale, FText& OutError);

	UFUNCTION(BlueprintCallable, Category = "GSDT Tools|AGVMap|Config")
	bool SetAGVMapRouteHighlightScale(float NewRouteHighlightScale, FText& OutError);

	UFUNCTION(BlueprintCallable, Category = "GSDT Tools|AGVMap|Config")
	bool SetAGVMapShowPointCode(bool bNewShowPointCode, FText& OutError);

	UFUNCTION(BlueprintCallable, Category = "GSDT Tools|AGVMap|Config")
	bool SetAGVMapPointCodeScale(float NewPointCodeScale, FText& OutError);

	UFUNCTION(BlueprintCallable, Category = "GSDT Tools|AGVMap|Config")
	bool SetAGVMapPointCodeHeightOffset(float NewPointCodeHeightOffset, FText& OutError);

	UFUNCTION(BlueprintCallable, Category = "GSDT Tools|AGVMap|Config")
	bool SetAGVMapPointCodeColor(FColor NewPointCodeColor, FText& OutError);

protected:
	virtual void Tick(float DeltaSeconds) override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	friend class UAGVMapSpawnAGVMapAsyncAction;

	bool StartGeneratedMapsFromLoadedData(int32 HISMInstanceBatchSize, int32 PointCodeLabelBatchSize, FAGVMapSpawnResult& OutResult, FText& OutError);
	void FinishAGVMapSpawnFailure(const FText& Error);
	void TickAsyncMapLoad();
	void TickSpawnCompletion();
	bool RebuildAllGeneratedMaps(FText& OutError);
	void SyncConfigToGeneratedActors();
	bool ValidateUniqueMapCodes(FText& OutError) const;
	void BuildResultFromLoadedData(FAGVMapSpawnResult& OutResult) const;

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "GSDT Tools|AGVMap", meta = (AllowPrivateAccess = "true"))
	FString LoadedMapPath;

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "GSDT Tools|AGVMap", meta = (AllowPrivateAccess = "true"))
	FCompleteMapData LoadedMapData;


protected:
	/** 已生成地图的运行时查询索引；编辑器持久化子类可在关卡加载后恢复此索引。 */
	UPROPERTY(Transient)
	TMap<int32, TObjectPtr<AGVMapActorBase>> GeneratedMapActorsByCode;

private:

	/** SetVisibleMapsByCodes 后当前被隐藏的 MapCode 集合。 */
	UPROPERTY(Transient)
	TSet<int32> HiddenMapCodes;

	TFuture<FAGVMapAsyncLoadResult> PendingMapLoadFuture;
	bool bSpawnTaskActive = false;
	bool bAsyncMapLoadActive = false;
	bool bGeneratedMapBuildStarted = false;
	bool bSpawnTaskFailed = false;
	int32 PendingHISMInstanceBatchSize = 5000;
	int32 PendingPointCodeLabelBatchSize = 1000;
	FAGVMapSpawnResult LastSpawnResult;
	FText LastSpawnError;
};
