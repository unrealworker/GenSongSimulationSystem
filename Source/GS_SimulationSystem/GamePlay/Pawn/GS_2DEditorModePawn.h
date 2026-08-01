// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataTable.h"
#include "GS_ModePawnBase.h"
#include "GS_2DEditorModePawn.generated.h"

class APlayerController;

USTRUCT(BlueprintType)
struct GS_SIMULATIONSYSTEM_API FGS_2DEditorModePawnConfig : public FTableRowBase
{
	GENERATED_BODY()

	/** 是否启用鼠标控制。关闭后不会响应滚轮缩放和右键拖拽平移。 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GS|2D Editor Pawn|Input")
	bool bEnableMouseControl = true;

	/** 当前顶视图中心点的世界坐标。 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GS|2D Editor Pawn|Camera")
	FVector CurrentWorldLocation = FVector::ZeroVector;

	/** 当前屏幕上方对应的世界方向，可在 X、-X、Y、-Y 之间切换。 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GS|2D Editor Pawn|Camera")
	EGSFocusYawDirection CurrentScreenUpDirection = EGSFocusYawDirection::X;

	/** 当前相机偏航角，由屏幕上方方向计算并记录。 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GS|2D Editor Pawn|Camera")
	float CurrentYaw = 0.0f;

	/** 当前正交视口宽度，数值越大看到的范围越大。 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GS|2D Editor Pawn|Camera", meta = (ClampMin = "1.0", UIMin = "1.0"))
	float CurrentOrthoWidth = 8000.0f;

	/** 允许缩放到的最小正交视口宽度。 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GS|2D Editor Pawn|Camera", meta = (ClampMin = "1.0", UIMin = "1.0"))
	float MinOrthoWidth = 300.0f;

	/** 允许缩放到的最大正交视口宽度。 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GS|2D Editor Pawn|Camera", meta = (ClampMin = "1.0", UIMin = "1.0"))
	float MaxOrthoWidth = 200000.0f;

	/** 顶视相机离视图中心点的高度。 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GS|2D Editor Pawn|Camera", meta = (ClampMin = "1.0", UIMin = "1.0"))
	float CameraHeight = 10000.0f;

	/** 右键拖拽平移灵敏度，数值越大移动越快。 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GS|2D Editor Pawn|Movement", meta = (ClampMin = "0.0", UIMin = "0.0"))
	float PanSensitivity = 1.0f;

	/** 是否反转右键拖拽平移方向。 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GS|2D Editor Pawn|Movement")
	bool bInvertPan = false;

	/** 鼠标滚轮缩放灵敏度，数值越大每次滚轮改变的视口宽度越多。 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GS|2D Editor Pawn|Zoom", meta = (ClampMin = "0.0", UIMin = "0.0"))
	float ZoomSensitivity = 0.15f;

	/** 缩放插值速度，数值越大越快接近目标缩放。 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GS|2D Editor Pawn|Zoom", meta = (ClampMin = "0.0", UIMin = "0.0"))
	float ZoomInterpSpeed = 12.0f;

	/** 默认聚焦屏幕占比，值越大聚焦对象在屏幕中显示得越大。 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GS|2D Editor Pawn|Focus", meta = (ClampMin = "0.1", ClampMax = "1.0", UIMin = "0.1", UIMax = "1.0"))
	float DefaultFocusScreenRatio = 0.75f;

	/** 是否把视图中心点限制在 MovementMin 和 MovementMax 定义的盒形范围内。 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GS|2D Editor Pawn|Movement Range")
	bool bClampMovementToBox = false;

	/** 盒形移动范围的最小世界坐标，仅在 bClampMovementToBox 开启时生效。 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GS|2D Editor Pawn|Movement Range", meta = (EditCondition = "bClampMovementToBox"))
	FVector MovementMin = FVector(-100000.0f, -100000.0f, -100000.0f);

	/** 盒形移动范围的最大世界坐标，仅在 bClampMovementToBox 开启时生效。 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GS|2D Editor Pawn|Movement Range", meta = (EditCondition = "bClampMovementToBox"))
	FVector MovementMax = FVector(100000.0f, 100000.0f, 100000.0f);

	/** 可选的 XY 平面多边形移动范围。至少设置三个点时，视图中心点会被限制在该多边形内。 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GS|2D Editor Pawn|Movement Range")
	TArray<FVector> MovementRangePoints;
};

UCLASS(Blueprintable)
class GS_SIMULATIONSYSTEM_API AGS_2DEditorModePawn : public AGS_ModePawnBase
{
	GENERATED_BODY()

public:
	AGS_2DEditorModePawn();

	virtual void Tick(float DeltaTime) override;
	virtual bool FocusActors(const TArray<AActor*>& Actors, float ScreenRatio = 0.5f, float InterpSpeed = 10.0f, bool bForceTopDownView = false, bool bUseCustomYaw = false, EGSFocusYawDirection CustomYaw = EGSFocusYawDirection::X) override;

	UFUNCTION(BlueprintCallable, Category = "GS|2D Editor Pawn")
	void ApplyConfig(const FGS_2DEditorModePawnConfig& InConfig);

	UFUNCTION(BlueprintPure, Category = "GS|2D Editor Pawn")
	FGS_2DEditorModePawnConfig GetCurrentConfig() const;

	UFUNCTION(BlueprintCallable, Category = "GS|2D Editor Pawn|Camera")
	void SetView(const FVector& WorldLocation, EGSFocusYawDirection ScreenUpDirection, float OrthoWidth);

	UFUNCTION(BlueprintCallable, Category = "GS|2D Editor Pawn|Camera")
	void SetTopViewDirection(EGSFocusYawDirection ScreenUpDirection, float InterpSpeed = 0.0f);

	UFUNCTION(BlueprintCallable, Category = "GS|2D Editor Pawn|Camera")
	void SetOrthoWidth(float OrthoWidth);

	UFUNCTION(BlueprintCallable, Category = "GS|2D Editor Pawn|Camera", meta = (AutoCreateRefTerm = "Actors"))
	void FocusActorsInView(const TArray<AActor*>& Actors, float ScreenRatio = 0.75f, bool bUseCustomDirection = false, EGSFocusYawDirection ScreenUpDirection = EGSFocusYawDirection::X);

	UFUNCTION(BlueprintCallable, Category = "GS|2D Editor Pawn|Camera", meta = (AutoCreateRefTerm = "Actors"))
	void FocusActorsInViewSmooth(const TArray<AActor*>& Actors, float ScreenRatio = 0.75f, float InterpSpeed = 8.0f, bool bUseCustomDirection = false, EGSFocusYawDirection ScreenUpDirection = EGSFocusYawDirection::X);

	UFUNCTION(BlueprintPure, Category = "GS|2D Editor Pawn|Camera")
	static float GetYawForTopViewDirection(EGSFocusYawDirection ScreenUpDirection);

	UFUNCTION(BlueprintCallable, Category = "GS|2D Editor Pawn|Rendering")
	bool SetSceneShadowsEnabled(bool bEnabled);

	UFUNCTION(BlueprintPure, Category = "GS|2D Editor Pawn|Rendering")
	bool AreSceneShadowsEnabled() const;

	/** 获取当前鼠标位置对应的正交顶视射线。射线起点位于相机平面，方向为世界坐标 -Z。 */
	UFUNCTION(BlueprintCallable, Category = "GS|2D Editor Pawn|Camera")
	bool GetMouseRay(FVector& OutRayOrigin, FVector& OutRayDirection) const;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GS|2D Editor Pawn|Camera")
	FGS_2DEditorModePawnConfig Editor2DConfig;

protected:
	virtual void BeginPlay() override;
	virtual FVector ClampFlyToLocation(const FVector& InLocation) const override;
	virtual float ClampFlyToPitch(float InPitch) const override;
	virtual float ClampFlyToSpringArmLength(float InSpringArmLength) const override;
	virtual FVector GetViewLocation() const override;
	virtual float GetViewPitch() const override;
	virtual float GetViewYaw() const override;
	virtual float GetViewSpringArmLength() const override;
	virtual void ApplyViewState(const FVector& WorldLocation, float Pitch, float Yaw, float SpringArmLength) override;
	virtual bool ApplyCameraViewForSeamlessSwitch(const FVector& CameraWorldLocation, const FRotator& CameraWorldRotation, float SourceSpringArmLength) override;

private:
	void UpdateMouseControl(float DeltaTime);
	void UpdateOrthoWidthInterpolation(float DeltaTime);
	void ApplyConfigToComponents();
	void ClampEditor2DConfig();
	FVector ClampLocationToMovementRange(const FVector& InLocation) const;
	bool TryGetPlayerController(APlayerController*& OutPlayerController) const;
	bool TryCalculateFocusTarget(const TArray<AActor*>& Actors, float ScreenRatio, EGSFocusYawDirection ScreenUpDirection, FVector& OutTargetLocation, float& OutTargetOrthoWidth) const;
	void SetTopViewDirectionInternal(EGSFocusYawDirection ScreenUpDirection, bool bUpdateYaw);

	float TargetOrthoWidth;
	FVector2D LastMousePosition;
	bool bHasLastMousePosition;
};
