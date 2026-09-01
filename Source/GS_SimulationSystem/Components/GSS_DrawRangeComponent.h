// Copyright GSS. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "GSS_DrawRangeComponent.generated.h"

class AActor;
class UHierarchicalInstancedStaticMeshComponent;
class UMaterialInterface;
class UMaterialInstanceDynamic;
class UStaticMesh;
struct FPropertyChangedEvent;

/**
 * 合并多个 Actor 的世界边界，并以八个角的短线形式绘制范围。
 * 未配置材质时使用调试线段绘制；配置材质时使用 HISM 批量绘制实体线段，
 * 颜色会写入材质的 Color 向量参数。
 */
UCLASS(ClassGroup = (Custom), BlueprintType, Blueprintable, meta = (BlueprintSpawnableComponent))
class GS_SIMULATIONSYSTEM_API UGSS_DrawRangeComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UGSS_DrawRangeComponent();

	/** 边界的显示颜色；配置材质时会同步写入材质参数 Color。 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "范围绘制")
	FLinearColor BoundaryColor = FLinearColor(0.0f, 0.85f, 0.35f, 1.0f);

	/** 绘制边界向外扩展的世界距离，单位 cm；仅影响显示，避免与模型或辅助线重叠。 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "范围绘制", meta = (ClampMin = "0.0"))
	float BoundaryOutwardOffset = 2.0f;

	/** 是否仅统计可见实体组件的边界。开启后会忽略碰撞盒、辅助线和文字等非实体组件。 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "范围绘制")
	bool bUseVisibleMeshBoundsOnly = true;

	/** 角部短线长度占合并边界最短边的比例。 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "范围绘制", meta = (ClampMin = "0.001", ClampMax = "0.5"))
	float CornerLengthRatio = 0.08f;

	/** 角部短线长度的最小世界尺寸，单位 cm。 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "范围绘制", meta = (ClampMin = "0.0"))
	float MinimumCornerLength = 2.0f;

	/** 角部短线长度的最大世界尺寸，单位 cm。 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "范围绘制", meta = (ClampMin = "0.0"))
	float MaximumCornerLength = 500.0f;

	/** 线条粗细占合并边界最短边的比例。 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "范围绘制", meta = (ClampMin = "0.0001", ClampMax = "0.1"))
	float LineThicknessRatio = 0.005f;

	/** 线条粗细的最小世界尺寸，单位 cm。 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "范围绘制", meta = (ClampMin = "0.0"))
	float MinimumLineThickness = 0.25f;

	/** 线条粗细的最大世界尺寸，单位 cm。 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "范围绘制", meta = (ClampMin = "0.0"))
	float MaximumLineThickness = 20.0f;

	/** 边界线材质；为空时使用调试线段绘制，配置后会使用材质参数 Color。 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "范围绘制")
	TObjectPtr<UMaterialInterface> BoundaryMaterial = nullptr;

	/**
	 * 合并输入 Actor 的世界包围盒并绘制八个角。
	 * 无效 Actor 会被自动忽略；没有可用 Actor 时会清除旧绘制并返回 false。
	 */
	UFUNCTION(BlueprintCallable, Category = "范围绘制")
	bool DrawMergedActorBounds(const TArray<AActor*>& Actors);

	/** 清除当前组件绘制的所有范围线，不影响其它调试绘制。 */
	UFUNCTION(BlueprintCallable, Category = "范围绘制")
	void ClearDrawRange();

protected:
	virtual void OnComponentDestroyed(bool bDestroyingHierarchy) override;

#if WITH_EDITOR
	virtual void PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent) override;
#endif

private:
	/** 确保材质绘制需要的 HISM 组件已创建并注册。 */
	UHierarchicalInstancedStaticMeshComponent* GetOrCreateMaterialLineInstances();
	/** 将当前缓存的 Actor 列表重新合并并绘制。 */
	bool RedrawCachedActors();
	/** 清除当前组件占用的持久调试线批次。 */
	void ClearDebugLineBatch() const;
	/** 获取 Actor 的绘制用边界；默认排除不代表实体范围的辅助组件。 */
	bool GetActorDrawBounds(const AActor* Actor, FBox& OutBounds) const;
	/** 根据当前配置和合并边界创建 24 条角部线段。 */
	bool DrawBounds(const FBox& Bounds);

	/** 用于材质模式的 100cm 默认 Cube 网格。 */
	UPROPERTY(Transient)
	TObjectPtr<UStaticMesh> LineMesh = nullptr;

	/** 材质模式下复用的 24 段 HISM 组件。 */
	UPROPERTY(Transient)
	TObjectPtr<UHierarchicalInstancedStaticMeshComponent> MaterialLineInstances = nullptr;

	/** 当前材质对应的动态实例，只覆盖 Color 参数，不修改原始材质资产。 */
	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> BoundaryDynamicMaterial = nullptr;

	/** 动态材质实例当前对应的原始材质。 */
	TWeakObjectPtr<UMaterialInterface> BoundaryDynamicMaterialSource;

	/** 上次成功绘制的 Actor，配置变化时用于自动刷新范围。 */
	TArray<TWeakObjectPtr<AActor>> CachedActors;

	/** 本组件专用的调试线批次 ID，确保清理不影响其它系统。 */
	uint32 DebugLineBatchId = 0;
};
