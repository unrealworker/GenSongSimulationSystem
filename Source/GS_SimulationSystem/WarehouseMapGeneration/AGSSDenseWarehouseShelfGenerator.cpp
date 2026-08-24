#include "AGSSDenseWarehouseShelfGenerator.h"
#include "GSS_AGVMapPointActorBase.h"

#include "AGVMapManager.h"
#include "AGVMapActorBase.h"
#include "Components/BoxComponent.h"
#include "Components/LineBatchComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/World.h"
#include "HAL/PlatformTime.h"
#include "Math/RotationMatrix.h"
#include "UObject/UnrealType.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
	enum class EDenseLayoutOverlayState : uint8
	{
		Physical,
		Missing,
		Elevator
	};

	struct FDenseLayoutOverlaySlot
	{
		FIntPoint Key = FIntPoint::ZeroValue;
		FVector WorldLocation = FVector::ZeroVector;
		int32 StartLevel = 1;
		int32 LevelCount = 1;
		EDenseLayoutOverlayState State = EDenseLayoutOverlayState::Physical;
	};

	struct FDensePreviewMapLock
	{
		TWeakObjectPtr<UWorld> World;
		int32 MapCode = 0;
		TWeakObjectPtr<AGSSDenseWarehouseShelfGenerator> Owner;
		uint64 TaskId = 0;
	};

	TArray<FDensePreviewMapLock> GDensePreviewMapLocks;
	uint64 GDensePreviewNextTaskId = 0;

	void RemoveStaleDensePreviewMapLocks()
	{
		GDensePreviewMapLocks.RemoveAll([](const FDensePreviewMapLock& Lock)
		{
			return !Lock.World.IsValid() || !Lock.Owner.IsValid();
		});
	}

	const FDensePreviewMapLock* FindDensePreviewMapLock(UWorld* World, int32 MapCode)
	{
		RemoveStaleDensePreviewMapLocks();
		return GDensePreviewMapLocks.FindByPredicate([World, MapCode](const FDensePreviewMapLock& Lock)
		{
			return Lock.World.Get() == World && Lock.MapCode == MapCode;
		});
	}
}

FLinearColor AGSSDenseWarehouseShelfGenerator::GetDenseWarehouseLayoutColor(uint8 State) const
{
	switch (static_cast<EDenseLayoutOverlayState>(State))
	{
	case EDenseLayoutOverlayState::Missing:
		return DenseWarehouseLayoutMissingColor;
	case EDenseLayoutOverlayState::Elevator:
		return DenseWarehouseLayoutElevatorColor;
	default:
		return DenseWarehouseLayoutPhysicalColor;
	}
}

AGSSDenseWarehouseShelfGenerator::AGSSDenseWarehouseShelfGenerator()
{
	ScopeVolumeCube = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("ScopeVolumeCube"));
	ScopeVolumeCube->SetupAttachment(SelectionVolume);
	ScopeVolumeCube->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	ScopeVolumeCube->SetCanEverAffectNavigation(false);
	ScopeVolumeCube->SetCastShadow(false);
	ScopeVolumeCube->SetVisibility(false);
	ScopeVolumeCube->SetHiddenInGame(true);

	static ConstructorHelpers::FObjectFinder<UStaticMesh> ScopeCubeFinder(TEXT("/Engine/BasicShapes/Cube.Cube"));
	if (ScopeCubeFinder.Succeeded())
	{
		ScopeVolumeCube->SetStaticMesh(ScopeCubeFinder.Object);
	}

	DenseWarehouseLayoutOverlayLines = CreateDefaultSubobject<ULineBatchComponent>(TEXT("DenseWarehouseLayoutOverlayLines"));
	DenseWarehouseLayoutOverlayLines->SetupAttachment(GetRootComponent());
	DenseWarehouseLayoutOverlayLines->SetAbsolute(true, true, true);
	DenseWarehouseLayoutOverlayLines->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	DenseWarehouseLayoutOverlayLines->SetCanEverAffectNavigation(false);
	DenseWarehouseLayoutOverlayLines->SetVisibility(false);
	DenseWarehouseLayoutOverlayLines->SetHiddenInGame(true);
	SyncScopeVolumeCube();
}

void AGSSDenseWarehouseShelfGenerator::BeginPlay()
{
	Super::BeginPlay();
	SyncScopeVolumeCube();
}

void AGSSDenseWarehouseShelfGenerator::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (DensePreviewStage != EDensePreviewStage::Idle)
	{
		TickDenseWarehousePreview();
	}
}

void AGSSDenseWarehouseShelfGenerator::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (DensePreviewStage != EDensePreviewStage::Idle)
	{
		FinishDenseWarehousePreview(false, FText::FromString(TEXT("生成器已结束运行，预览任务已取消。")), true);
	}
	else
	{
		ReleaseDensePreviewMapLocks();
	}
	Super::EndPlay(EndPlayReason);
}

bool AGSSDenseWarehouseShelfGenerator::StartDenseWarehousePreview(FText& OutError)
{
	SyncScopeVolumeCube();
	if (IsGenerating())
	{
		OutError = FText::FromString(TEXT("正式货架正在生成，不能同时启动密集库预览。"));
		SetWorkflowLastError(OutError);
		return false;
	}

	if (DensePreviewStage != EDensePreviewStage::Idle)
	{
		FinishDenseWarehousePreview(false, FText::FromString(TEXT("旧预览任务被新的预览请求取消。")), true);
	}

	AAGVMapManager* Manager = nullptr;
	if (!ResolveMapManagerForWorkflow(Manager, OutError))
	{
		SetWorkflowLastError(OutError);
		return false;
	}
	const int32 BaseMapCode = ResolveAnalysisMapCode(Manager, OutError);
	if (BaseMapCode <= 0 || !OutError.IsEmpty())
	{
		SetWorkflowLastError(OutError);
		return false;
	}

	const int32 ExistingGroupIndex = FindWarehouseLayerGroupForMap(BaseMapCode);
	FGSS_AGVMapWarehouseLayerGroup PreparedGroup;
	if (GenerationParams.WarehouseLayerGroups.IsValidIndex(ExistingGroupIndex))
	{
		PreparedGroup = GenerationParams.WarehouseLayerGroups[ExistingGroupIndex];
		FGSS_AGVMapLayerMatch BaseLayer;
		for (int32 LayerIndex = PreparedGroup.Layers.Num() - 1; LayerIndex >= 0; --LayerIndex)
		{
			if (PreparedGroup.Layers[LayerIndex].MapCode == BaseMapCode)
			{
				BaseLayer = PreparedGroup.Layers[LayerIndex];
				PreparedGroup.Layers.RemoveAt(LayerIndex);
			}
		}
		BaseLayer.MapCode = BaseMapCode;
		PreparedGroup.Layers.Insert(BaseLayer, 0);
	}
	else
	{
		PreparedGroup.WarehouseName = FString::Printf(TEXT("密集仓库_%d"), BaseMapCode);
		FGSS_AGVMapLayerMatch BaseLayer;
		BaseLayer.MapCode = BaseMapCode;
		PreparedGroup.Layers.Add(BaseLayer);
	}
	if (PreparedGroup.Layers.IsEmpty() || PreparedGroup.Layers[0].MapCode != BaseMapCode)
	{
		OutError = FText::FromString(TEXT("当前仓库层级的第一项不是选中的底图。"));
		SetWorkflowLastError(OutError);
		return false;
	}

	TArray<int32> MapCodes;
	TMap<int32, FTransform> OriginalTransforms;
	for (const FGSS_AGVMapLayerMatch& Layer : PreparedGroup.Layers)
	{
		if (Layer.MapCode <= 0 || MapCodes.Contains(Layer.MapCode))
		{
			OutError = FText::FromString(TEXT("仓库层级中存在无效或重复的 MapCode。"));
			SetWorkflowLastError(OutError);
			return false;
		}
		bool bMapActorSuccess = false;
		FText MapActorError;
		AGVMapActorBase* MapActor = Manager->GetGeneratedMapActorByCode(Layer.MapCode, bMapActorSuccess, MapActorError);
		if (!bMapActorSuccess || !MapActor)
		{
			OutError = MapActorError.IsEmpty()
				? FText::FromString(FString::Printf(TEXT("地图 %d 尚未生成。"), Layer.MapCode))
				: MapActorError;
			SetWorkflowLastError(OutError);
			return false;
		}
		MapCodes.Add(Layer.MapCode);
		OriginalTransforms.Add(Layer.MapCode, MapActor->GetActorTransform());
	}

	const uint64 NewTaskId = ++GDensePreviewNextTaskId;
	if (!AcquireDensePreviewMapLocks(MapCodes, NewTaskId, OutError))
	{
		SetWorkflowLastError(OutError);
		return false;
	}

	if (GenerationParams.WarehouseLayerGroups.IsValidIndex(ExistingGroupIndex))
	{
		GenerationParams.WarehouseLayerGroups[ExistingGroupIndex] = PreparedGroup;
	}
	else
	{
		GenerationParams.WarehouseLayerGroups.Insert(PreparedGroup, 0);
	}
	MarkLayerConfigDirty();

	DensePreviewTaskId = NewTaskId;
	DensePreviewManager = Manager;
	DensePreviewGroup = MoveTemp(PreparedGroup);
	DensePreviewLockedMapCodes = MoveTemp(MapCodes);
	DensePreviewOriginalMapTransforms = MoveTemp(OriginalTransforms);
	DensePreviewStagedAnalysis = FGSS_AGVMapShelfAnalysisResult();
	DensePreviewTransforms.Reset();
	DensePreviewLayerIndex = 1;
	DensePreviewTransformIndex = 0;
	DensePreviewProgressPercent = 0.0f;
	DensePreviewStageText = FText::GetEmpty();
	DensePreviewStage = EDensePreviewStage::Analyze;
	SetWorkflowLastError(FText::GetEmpty());
	SetActorTickEnabled(true);
	OnDensePreviewStarted.Broadcast();
	if (DensePreviewTaskId != NewTaskId || DensePreviewStage == EDensePreviewStage::Idle)
	{
		OutError = FText::GetEmpty();
		return true;
	}
	SetDensePreviewProgress(5.0f, FText::FromString(TEXT("准备地图")));
	OutError = FText::GetEmpty();
	return true;
}

void AGSSDenseWarehouseShelfGenerator::CancelDenseWarehousePreview()
{
	if (DensePreviewStage != EDensePreviewStage::Idle)
	{
		FinishDenseWarehousePreview(false, FText::FromString(TEXT("密集库预览任务已取消。")), true);
	}
}

bool AGSSDenseWarehouseShelfGenerator::IsDenseWarehousePreviewLoading() const
{
	return DensePreviewStage != EDensePreviewStage::Idle;
}

float AGSSDenseWarehouseShelfGenerator::GetDenseWarehousePreviewProgress() const
{
	return DensePreviewProgressPercent;
}

#if WITH_DEV_AUTOMATION_TESTS
bool AGSSDenseWarehouseShelfGenerator::AcquireDensePreviewMapLocksForTest(
	const TArray<int32>& MapCodes,
	FText& OutError)
{
	const uint64 NewTaskId = ++GDensePreviewNextTaskId;
	if (!AcquireDensePreviewMapLocks(MapCodes, NewTaskId, OutError))
	{
		return false;
	}
	DensePreviewTaskId = NewTaskId;
	DensePreviewLockedMapCodes = MapCodes;
	return true;
}

void AGSSDenseWarehouseShelfGenerator::ReleaseDensePreviewMapLocksForTest()
{
	ReleaseDensePreviewMapLocks();
}

void AGSSDenseWarehouseShelfGenerator::SyncScopeVolumeCubeForTest()
{
	SyncScopeVolumeCube();
}
#endif

bool AGSSDenseWarehouseShelfGenerator::AnalyzeDenseMap(FText& OutError)
{
	AAGVMapManager* Manager = nullptr;
	if (!ResolveMapManagerForWorkflow(Manager, OutError))
	{
		SetWorkflowLastError(OutError);
		return false;
	}

	const int32 CurrentBaseMapCode = GenerationParams.MapCode;
	const int32 SelectedBaseMapCode = ResolveAnalysisMapCode(Manager, OutError);
	if (SelectedBaseMapCode <= 0 || !OutError.IsEmpty())
	{
		SetWorkflowLastError(OutError);
		return false;
	}
	if (!ValidateMapOperationAccess({SelectedBaseMapCode}, OutError))
	{
		SetWorkflowLastError(OutError);
		return false;
	}

	if (CurrentBaseMapCode != 0 && CurrentBaseMapCode != SelectedBaseMapCode)
	{
		// 仅清理本生成器创建的内容，其他生成器管理的仓库货架保持不变。
		ResetGeneratorToDefaults();
		MapManager = Manager;
		GenerationParams.MapCode = SelectedBaseMapCode;
	}
	else
	{
		// 即使通过世界自动找到 Manager，也保存引用以便后续生成和层级配置复用。
		MapManager = Manager;
	}

	return AnalyzeSelectedMap(OutError);
}

bool AGSSDenseWarehouseShelfGenerator::ConfigureDenseBaseMapAndAnalyze(
	int32 MapCode,
	FText& OutError,
	float VolumePadding)
{
	if (MapCode <= 0)
	{
		OutError = FText::FromString(TEXT("地图 Code 必须大于 0。"));
		SetWorkflowLastError(OutError);
		return false;
	}

	CancelDenseWarehousePreview();
	AAGVMapManager* Manager = nullptr;
	if (!ResolveMapManagerForWorkflow(Manager, OutError))
	{
		SetWorkflowLastError(OutError);
		return false;
	}
	if (!ValidateMapOperationAccess({MapCode}, OutError))
	{
		SetWorkflowLastError(OutError);
		return false;
	}

	bool bMapActorSuccess = false;
	FText MapActorError;
	AGVMapActorBase* MapActor = Manager->GetGeneratedMapActorByCode(MapCode, bMapActorSuccess, MapActorError);
	if (!bMapActorSuccess || !MapActor)
	{
		OutError = MapActorError.IsEmpty()
			? FText::FromString(FString::Printf(TEXT("地图 %d 尚未生成。"), MapCode))
			: MapActorError;
		SetWorkflowLastError(OutError);
		return false;
	}
	if (!SelectionVolume)
	{
		OutError = FText::FromString(TEXT("密集货架生成器未初始化作用体积。"));
		SetWorkflowLastError(OutError);
		return false;
	}

	FMapData MapData;
	if (!Manager->GetMapDataByCode(MapCode, MapData, OutError))
	{
		SetWorkflowLastError(OutError);
		return false;
	}

	// 使用点位在地图 Actor 局部空间中的包围盒，再应用地图旋转，避免旋转地图被世界 AABB 过度放大。
	const FTransform MapTransform = MapActor->GetActorTransform();
	FBox LocalNodeBounds(ForceInit);
	for (const FMapNode& Node : MapData.nodes)
	{
		if (!Node.enable)
		{
			continue;
		}
		FVector WorldLocation = FVector::ZeroVector;
		FText LocationError;
		if (Manager->ConvertMapCoordinateToWorldLocation(MapCode, Node.x, Node.y, WorldLocation, LocationError))
		{
			LocalNodeBounds += MapTransform.InverseTransformPosition(WorldLocation);
		}
	}
	if (!LocalNodeBounds.IsValid)
	{
		OutError = FText::FromString(FString::Printf(TEXT("地图 %d 没有可用的启用点位包围盒。"), MapCode));
		SetWorkflowLastError(OutError);
		return false;
	}

	const FVector Padding(FMath::Max(0.0f, VolumePadding));
	const FVector WorldExtent = LocalNodeBounds.GetExtent() * MapTransform.GetScale3D().GetAbs();
	SelectionVolume->SetWorldLocation(MapTransform.TransformPosition(LocalNodeBounds.GetCenter()));
	SelectionVolume->SetWorldRotation(MapTransform.GetRotation());
	SelectionVolume->SetWorldScale3D(FVector::OneVector);
	SelectionVolume->SetBoxExtent(FVector::Max(WorldExtent + Padding, FVector(1.0f)));
	SyncScopeVolumeCube();

	const int32 CurrentBaseMapCode = GenerationParams.MapCode;
	if (CurrentBaseMapCode != 0 && CurrentBaseMapCode != MapCode)
	{
		// 仅清理当前生成器管理的旧仓库会话，不影响其他生成器的货架。
		ResetGeneratorToDefaults();
	}
	MapManager = Manager;
	GenerationParams.MapCode = MapCode;
	TGuardValue<int32> ForceMapCodeGuard(ForcedAnalysisMapCode, MapCode);
	return AnalyzeSelectedMap(OutError);
}

bool AGSSDenseWarehouseShelfGenerator::ConfirmBaseMapAsFirstLayer(FText& OutError)
{
	OutError = FText::GetEmpty();
	const int32 BaseMapCode = GenerationParams.MapCode;
	if (BaseMapCode <= 0)
	{
		OutError = FText::FromString(TEXT("请先设置 MapCode，或先调用 AnalyzeDenseMap 自动选择底图。"));
		return false;
	}

	if (EnsureWarehouseLayerGroupForBaseMap(BaseMapCode) == INDEX_NONE)
	{
		OutError = FText::FromString(TEXT("确认底图失败，MapCode 必须大于 0。"));
		return false;
	}

	MarkLayerConfigDirty();
	RefreshWarehouseLayerDisplayFields();
	return true;
}

bool AGSSDenseWarehouseShelfGenerator::SetWarehouseMapLayers(const TArray<int32>& MapCodes, FText& OutError)
{
	OutError = FText::GetEmpty();
	if (MapCodes.IsEmpty())
	{
		OutError = FText::FromString(TEXT("地图层级数组不能为空，第一项必须是最低层底图。"));
		return false;
	}

	TSet<int32> UsedMapCodes;
	for (const int32 MapCode : MapCodes)
	{
		if (MapCode <= 0)
		{
			OutError = FText::FromString(TEXT("地图层级数组中存在无效 MapCode，MapCode 必须大于 0。"));
			return false;
		}
		if (UsedMapCodes.Contains(MapCode))
		{
			OutError = FText::FromString(FString::Printf(TEXT("地图层级数组中存在重复 MapCode：%d。"), MapCode));
			return false;
		}
		UsedMapCodes.Add(MapCode);
	}

	GenerationParams.MapCode = MapCodes[0];
	const int32 GroupIndex = EnsureWarehouseLayerGroupForBaseMap(GenerationParams.MapCode);
	if (GroupIndex == INDEX_NONE)
	{
		OutError = FText::FromString(TEXT("设置地图层级失败，底图 MapCode 无效。"));
		return false;
	}

	FGSS_AGVMapWarehouseLayerGroup& Group = GenerationParams.WarehouseLayerGroups[GroupIndex];
	Group.Layers.Reset(MapCodes.Num());
	for (const int32 MapCode : MapCodes)
	{
		FGSS_AGVMapLayerMatch Layer;
		Layer.MapCode = MapCode;
		Group.Layers.Add(Layer);
	}

	const int32 LevelCount = FMath::Max(1, Group.Layers.Num());
	for (FGSS_AGVMapShelfRow& Row : AnalysisResult.Rows)
	{
		Row.StartLevel = FMath::Max(1, GenerationParams.StartLevel);
		Row.LevelCount = LevelCount;
	}
	for (FGSS_AGVMapMappedNode& MappedNode : AnalysisResult.MappedNodes)
	{
		MappedNode.StartLevel = FMath::Max(1, GenerationParams.StartLevel);
		MappedNode.LevelCount = LevelCount;
	}

	MarkLayerConfigDirty();
	RefreshWarehouseLayerDisplayFields();
	return true;
}

bool AGSSDenseWarehouseShelfGenerator::AddWarehouseMapLayer(int32 MapCode, FText& OutError)
{
	OutError = FText::GetEmpty();
	if (MapCode <= 0)
	{
		OutError = FText::FromString(TEXT("追加地图层级失败，MapCode 必须大于 0。"));
		return false;
	}

	if (!ConfirmBaseMapAsFirstLayer(OutError))
	{
		return false;
	}

	const int32 GroupIndex = FindWarehouseLayerGroupForMap(GenerationParams.MapCode);
	if (GroupIndex == INDEX_NONE)
	{
		OutError = FText::FromString(TEXT("追加地图层级失败，未找到当前底图所在仓库组。"));
		return false;
	}

	FGSS_AGVMapWarehouseLayerGroup& Group = GenerationParams.WarehouseLayerGroups[GroupIndex];
	for (const FGSS_AGVMapLayerMatch& Layer : Group.Layers)
	{
		if (Layer.MapCode == MapCode)
		{
			return true;
		}
	}

	FGSS_AGVMapLayerMatch NewLayer;
	NewLayer.MapCode = MapCode;
	Group.Layers.Add(NewLayer);

	const int32 LevelCount = FMath::Max(1, Group.Layers.Num());
	for (FGSS_AGVMapShelfRow& Row : AnalysisResult.Rows)
	{
		Row.StartLevel = FMath::Max(1, GenerationParams.StartLevel);
		Row.LevelCount = LevelCount;
	}
	for (FGSS_AGVMapMappedNode& MappedNode : AnalysisResult.MappedNodes)
	{
		MappedNode.StartLevel = FMath::Max(1, GenerationParams.StartLevel);
		MappedNode.LevelCount = LevelCount;
	}

	MarkLayerConfigDirty();
	RefreshWarehouseLayerDisplayFields();
	return true;
}

bool AGSSDenseWarehouseShelfGenerator::RemoveWarehouseMapLayer(int32 MapCode, FText& OutError)
{
	OutError = FText::GetEmpty();
	const int32 GroupIndex = FindWarehouseLayerGroupForMap(GenerationParams.MapCode);
	if (GroupIndex == INDEX_NONE)
	{
		OutError = FText::FromString(TEXT("移除地图层级失败，未找到当前底图所在仓库组。"));
		return false;
	}

	FGSS_AGVMapWarehouseLayerGroup& Group = GenerationParams.WarehouseLayerGroups[GroupIndex];
	if (!Group.Layers.IsValidIndex(0) || Group.Layers[0].MapCode == MapCode)
	{
		OutError = FText::FromString(TEXT("不能移除最低层底图；如需更换底图，请使用 SetWarehouseMapLayers。"));
		return false;
	}

	const int32 RemovedCount = Group.Layers.RemoveAll([MapCode](const FGSS_AGVMapLayerMatch& Layer)
	{
		return Layer.MapCode == MapCode;
	});
	if (RemovedCount <= 0)
	{
		return true;
	}

	const int32 LevelCount = FMath::Max(1, Group.Layers.Num());
	for (FGSS_AGVMapShelfRow& Row : AnalysisResult.Rows)
	{
		Row.LevelCount = LevelCount;
	}
	for (FGSS_AGVMapMappedNode& MappedNode : AnalysisResult.MappedNodes)
	{
		MappedNode.LevelCount = LevelCount;
	}

	MarkLayerConfigDirty();
	RefreshWarehouseLayerDisplayFields();
	return true;
}

bool AGSSDenseWarehouseShelfGenerator::ClearWarehouseMapLayers(FText& OutError)
{
	OutError = FText::GetEmpty();
	if (!ConfirmBaseMapAsFirstLayer(OutError))
	{
		return false;
	}

	const int32 GroupIndex = FindWarehouseLayerGroupForMap(GenerationParams.MapCode);
	if (GroupIndex == INDEX_NONE)
	{
		OutError = FText::FromString(TEXT("清空地图层级失败，未找到当前底图所在仓库组。"));
		return false;
	}

	FGSS_AGVMapWarehouseLayerGroup& Group = GenerationParams.WarehouseLayerGroups[GroupIndex];
	FGSS_AGVMapLayerMatch BaseLayer = Group.Layers.Num() > 0 ? Group.Layers[0] : FGSS_AGVMapLayerMatch();
	BaseLayer.MapCode = GenerationParams.MapCode;
	Group.Layers.Reset(1);
	Group.Layers.Add(BaseLayer);

	for (FGSS_AGVMapShelfRow& Row : AnalysisResult.Rows)
	{
		Row.StartLevel = FMath::Max(1, GenerationParams.StartLevel);
		Row.LevelCount = 1;
	}
	for (FGSS_AGVMapMappedNode& MappedNode : AnalysisResult.MappedNodes)
	{
		MappedNode.StartLevel = FMath::Max(1, GenerationParams.StartLevel);
		MappedNode.LevelCount = 1;
	}

	MarkLayerConfigDirty();
	RefreshWarehouseLayerDisplayFields();
	return true;
}

TArray<int32> AGSSDenseWarehouseShelfGenerator::GetWarehouseMapLayers() const
{
	TArray<int32> MapCodes;
	const int32 GroupIndex = FindWarehouseLayerGroupForMap(GenerationParams.MapCode);
	const FGSS_AGVMapWarehouseLayerGroup* Group = GroupIndex != INDEX_NONE
		? &GenerationParams.WarehouseLayerGroups[GroupIndex]
		: (GenerationParams.WarehouseLayerGroups.Num() > 0 ? &GenerationParams.WarehouseLayerGroups[0] : nullptr);
	if (!Group)
	{
		return MapCodes;
	}

	MapCodes.Reserve(Group->Layers.Num());
	for (const FGSS_AGVMapLayerMatch& Layer : Group->Layers)
	{
		if (Layer.MapCode > 0)
		{
			MapCodes.Add(Layer.MapCode);
		}
	}
	return MapCodes;
}

void AGSSDenseWarehouseShelfGenerator::AnalyzeDenseMapInEditor()
{
	FText Error;
	AnalyzeDenseMap(Error);
}

void AGSSDenseWarehouseShelfGenerator::ConfirmBaseMapAsFirstLayerInEditor()
{
	FText Error;
	ConfirmBaseMapAsFirstLayer(Error);
}

void AGSSDenseWarehouseShelfGenerator::AddPendingWarehouseMapLayerInEditor()
{
	FText Error;
	AddWarehouseMapLayer(PendingLayerMapCode, Error);
}

void AGSSDenseWarehouseShelfGenerator::RemovePendingWarehouseMapLayerInEditor()
{
	FText Error;
	RemoveWarehouseMapLayer(PendingLayerMapCode, Error);
}

void AGSSDenseWarehouseShelfGenerator::ClearWarehouseMapLayersInEditor()
{
	FText Error;
	ClearWarehouseMapLayers(Error);
}

void AGSSDenseWarehouseShelfGenerator::StartDenseWarehousePreviewInEditor()
{
	FText Error;
	if (!StartDenseWarehousePreview(Error) && !Error.IsEmpty())
	{
		UE_LOG(LogTemp, Warning, TEXT("密集库分帧预览启动失败：%s"), *Error.ToString());
	}
}

void AGSSDenseWarehouseShelfGenerator::CancelDenseWarehousePreviewInEditor()
{
	CancelDenseWarehousePreview();
}

void AGSSDenseWarehouseShelfGenerator::TickDenseWarehousePreview()
{
	const uint64 ProcessingTaskId = DensePreviewTaskId;
	FText Error;
	switch (DensePreviewStage)
	{
	case EDensePreviewStage::Analyze:
		{
			SetDensePreviewProgress(10.0f, FText::FromString(TEXT("分析底图")));
			if (DensePreviewTaskId != ProcessingTaskId || DensePreviewStage == EDensePreviewStage::Idle)
			{
				return;
			}
			AAGVMapManager* Manager = DensePreviewManager.Get();
			bool bMapActorSuccess = false;
			FText MapActorError;
			AGVMapActorBase* BaseMapActor = Manager
				? Manager->GetGeneratedMapActorByCode(DensePreviewGroup.Layers[0].MapCode, bMapActorSuccess, MapActorError)
				: nullptr;
			if (!Manager || !bMapActorSuccess || !BaseMapActor)
			{
				FinishDenseWarehousePreview(false,
					MapActorError.IsEmpty() ? FText::FromString(TEXT("底图 Actor 已失效，无法继续分析。")) : MapActorError,
					true);
				return;
			}

			const uint32 AnalysisSignature = BuildDensePreviewAnalysisSignature(Manager, BaseMapActor);
			const bool bAnalysisCacheHit = bHasDensePreviewAnalysisCache
				&& DensePreviewAnalysisCacheSignature == AnalysisSignature
				&& DensePreviewAnalysisCacheManager.Get() == Manager
				&& DensePreviewAnalysisCacheActor.Get() == BaseMapActor;
			if (bAnalysisCacheHit)
			{
				DensePreviewStagedAnalysis = DensePreviewAnalysisCache;
			}
			else
			{
				TGuardValue<bool> InternalOperationGuard(bDensePreviewInternalOperation, true);
				if (!BuildStagedAnalysisForMapCode(
					DensePreviewGroup.Layers[0].MapCode,
					DensePreviewStagedAnalysis,
					Error))
				{
					FinishDenseWarehousePreview(false, Error, true);
					return;
				}
				DensePreviewAnalysisCache = DensePreviewStagedAnalysis;
				DensePreviewAnalysisCacheSignature = AnalysisSignature;
				DensePreviewAnalysisCacheManager = Manager;
				DensePreviewAnalysisCacheActor = BaseMapActor;
				bHasDensePreviewAnalysisCache = true;
			}
			DensePreviewStage = EDensePreviewStage::AlignLayers;
			SetDensePreviewProgress(60.0f, FText::FromString(
				bAnalysisCacheHit ? TEXT("复用分析缓存") : TEXT("分析完成")));
			break;
		}

	case EDensePreviewStage::AlignLayers:
		{
			if (DensePreviewLayerIndex >= DensePreviewGroup.Layers.Num())
			{
				DensePreviewStage = EDensePreviewStage::PreparePreview;
				SetDensePreviewProgress(80.0f, FText::FromString(TEXT("地图对齐完成")));
				break;
			}
			AAGVMapManager* Manager = DensePreviewManager.Get();
			if (!Manager || !AlignConfiguredMapLayer(DensePreviewGroup, DensePreviewLayerIndex, Manager, Error))
			{
				if (Error.IsEmpty())
				{
					Error = FText::FromString(TEXT("地图管理器已失效，无法继续层级对齐。"));
				}
				FinishDenseWarehousePreview(false, Error, true);
				return;
			}
			++DensePreviewLayerIndex;
			const int32 UpperLayerCount = FMath::Max(1, DensePreviewGroup.Layers.Num() - 1);
			const float Alpha = static_cast<float>(DensePreviewLayerIndex - 1) / static_cast<float>(UpperLayerCount);
			SetDensePreviewProgress(FMath::Lerp(60.0f, 80.0f, Alpha), FText::FromString(TEXT("对齐地图层级")));
			break;
		}

	case EDensePreviewStage::PreparePreview:
		if (!ApplyDenseLayerSlotExclusions(DensePreviewGroup, DensePreviewManager.Get(), DensePreviewStagedAnalysis, Error))
		{
			FinishDenseWarehousePreview(false, Error, true);
			return;
		}
		BuildPreviewWorldTransformsForResult(DensePreviewStagedAnalysis, DensePreviewTransforms);
		if (DensePreviewTransforms.IsEmpty())
		{
			FinishDenseWarehousePreview(false, FText::FromString(TEXT("分析结果没有可显示的预览实例。")), true);
			return;
		}
		if (!BeginStagedPreview(Error))
		{
			FinishDenseWarehousePreview(false, Error, true);
			return;
		}
		DensePreviewTransformIndex = 0;
		DensePreviewStage = EDensePreviewStage::BuildPreview;
		SetDensePreviewProgress(80.0f, FText::FromString(TEXT("构建预览")));
		break;

	case EDensePreviewStage::BuildPreview:
		{
			const double EndTime = FPlatformTime::Seconds()
				+ FMath::Max(0.5f, DensePreviewFrameBudgetMs) / 1000.0;
			int32 AddedThisFrame = 0;
			while (DensePreviewTransforms.IsValidIndex(DensePreviewTransformIndex)
				&& AddedThisFrame < 256
				&& FPlatformTime::Seconds() < EndTime)
			{
				AddStagedPreviewInstance(DensePreviewTransforms[DensePreviewTransformIndex]);
				++DensePreviewTransformIndex;
				++AddedThisFrame;
			}
			const float Alpha = DensePreviewTransforms.IsEmpty()
				? 1.0f
				: static_cast<float>(DensePreviewTransformIndex) / static_cast<float>(DensePreviewTransforms.Num());
			SetDensePreviewProgress(FMath::Lerp(80.0f, 99.0f, Alpha), FText::FromString(TEXT("构建预览")));
			if (DensePreviewTaskId != ProcessingTaskId || DensePreviewStage == EDensePreviewStage::Idle)
			{
				return;
			}
			if (DensePreviewTransformIndex >= DensePreviewTransforms.Num())
			{
				DensePreviewStage = EDensePreviewStage::Commit;
			}
			break;
		}

	case EDensePreviewStage::Commit:
		if (!CommitStagedPreview(Error))
		{
			FinishDenseWarehousePreview(false, Error, true);
			return;
		}
		CommitStagedAnalysis(DensePreviewGroup.Layers[0].MapCode, DensePreviewStagedAnalysis);
		ClearGeneratedShelves();
		OnPreviewVisualizationUpdated();
		SetDensePreviewProgress(100.0f, FText::FromString(TEXT("预览完成")));
		if (DensePreviewTaskId != ProcessingTaskId || DensePreviewStage == EDensePreviewStage::Idle)
		{
			return;
		}
		FinishDenseWarehousePreview(true, FText::GetEmpty(), false);
		break;

	default:
		break;
	}
}

bool AGSSDenseWarehouseShelfGenerator::ApplyDenseLayerSlotExclusions(
	const FGSS_AGVMapWarehouseLayerGroup& Group,
	AAGVMapManager* Manager,
	FGSS_AGVMapShelfAnalysisResult& InOutResult,
	FText& OutError)
{
	if (!Manager || Group.Layers.IsEmpty())
	{
		OutError = FText::FromString(TEXT("密集库层级地图或管理器无效，无法更新逐层货位剔除。"));
		return false;
	}

	for (FGSS_AGVMapShelfRow& Row : InOutResult.Rows)
	{
		Row.SlotLevelExclusions.Reset();
	}
	if (Group.Layers.Num() <= 1)
	{
		OutError = FText::GetEmpty();
		return true;
	}

	const float SlotLength = InOutResult.InferredSlotLength > KINDA_SMALL_NUMBER
		? InOutResult.InferredSlotLength
		: FMath::Max(GenerationParams.SlotLength, 1.0f);
	const float MatchDistance = FMath::Max(GenerationParams.RowTolerance, SlotLength * 0.45f);
	const float MatchDistanceSquared = MatchDistance * MatchDistance;
	const float CellSize = FMath::Max(1.0f, MatchDistance);

	for (int32 LayerIndex = 1; LayerIndex < Group.Layers.Num(); ++LayerIndex)
	{
		const int32 MapCode = Group.Layers[LayerIndex].MapCode;
		bool bMapActorSuccess = false;
		FText MapActorError;
		AGVMapActorBase* LayerMapActor = Manager->GetGeneratedMapActorByCode(MapCode, bMapActorSuccess, MapActorError);
		if (!bMapActorSuccess || !LayerMapActor)
		{
			OutError = MapActorError.IsEmpty()
				? FText::FromString(FString::Printf(TEXT("地图 %d 尚未生成，无法更新逐层货位剔除。"), MapCode))
				: MapActorError;
			return false;
		}

		TArray<FVector> LayerLocations;
		bool bCacheHit = false;
		if (!CollectEnabledNodeWorldLocations(MapCode, Manager, LayerMapActor, LayerLocations, bCacheHit, OutError))
		{
			return false;
		}

		TMap<FIntPoint, TArray<FVector2D>> LocationsByCell;
		for (const FVector& Location : LayerLocations)
		{
			const FVector2D Point(Location.X, Location.Y);
			const FIntPoint Cell(FMath::FloorToInt(Point.X / CellSize), FMath::FloorToInt(Point.Y / CellSize));
			LocationsByCell.FindOrAdd(Cell).Add(Point);
		}

		const int32 Level = FMath::Max(1, GenerationParams.StartLevel) + LayerIndex;
		for (FGSS_AGVMapShelfRow& Row : InOutResult.Rows)
		{
			const FTransform RowTransform(FRotator(0.0f, Row.WorldYawDegrees, 0.0f), Row.ActorWorldLocation);
			for (const FSWP_ShelfColumnLayout& Layout : Row.ColumnLayouts)
			{
				const FVector SlotWorldLocation = RowTransform.TransformPosition(FVector(Layout.LocalCenter.X, Layout.LocalCenter.Y, 0.0f));
				const FVector2D SlotXY(SlotWorldLocation.X, SlotWorldLocation.Y);
				const FIntPoint SlotCell(FMath::FloorToInt(SlotXY.X / CellSize), FMath::FloorToInt(SlotXY.Y / CellSize));
				bool bHasPhysicalPoint = false;
				for (int32 OffsetX = -1; OffsetX <= 1 && !bHasPhysicalPoint; ++OffsetX)
				{
					for (int32 OffsetY = -1; OffsetY <= 1 && !bHasPhysicalPoint; ++OffsetY)
					{
						if (const TArray<FVector2D>* Candidates = LocationsByCell.Find(SlotCell + FIntPoint(OffsetX, OffsetY)))
						{
							bHasPhysicalPoint = Candidates->ContainsByPredicate([&SlotXY, MatchDistanceSquared](const FVector2D& Candidate)
							{
								return FVector2D::DistSquared(Candidate, SlotXY) <= MatchDistanceSquared;
							});
						}
					}
				}
				if (!bHasPhysicalPoint)
				{
					FSWP_ShelfSlotLevelExclusion& Exclusion = Row.SlotLevelExclusions.AddDefaulted_GetRef();
					Exclusion.Column = Layout.Column;
					Exclusion.Level = Level;
				}
			}
		}
	}

	OutError = FText::GetEmpty();
	return true;
}

bool AGSSDenseWarehouseShelfGenerator::ConfirmGenerateShelves(FText& OutError)
{
	if (!AnalysisResult.bSuccess)
	{
		return Super::ConfirmGenerateShelves(OutError);
	}

	AAGVMapManager* Manager = nullptr;
	if (!ResolveMapManagerForWorkflow(Manager, OutError))
	{
		SetWorkflowLastError(OutError);
		return false;
	}
	const int32 GroupIndex = FindWarehouseLayerGroupForMap(GenerationParams.MapCode);
	if (GenerationParams.WarehouseLayerGroups.IsValidIndex(GroupIndex)
		&& !ApplyDenseLayerSlotExclusions(GenerationParams.WarehouseLayerGroups[GroupIndex], Manager, AnalysisResult, OutError))
	{
		SetWorkflowLastError(OutError);
		return false;
	}

	return Super::ConfirmGenerateShelves(OutError);
}

void AGSSDenseWarehouseShelfGenerator::SetDensePreviewProgress(float NewProgress, const FText& NewStage)
{
	NewProgress = FMath::Clamp(NewProgress, DensePreviewProgressPercent, 100.0f);
	if (FMath::IsNearlyEqual(NewProgress, DensePreviewProgressPercent, KINDA_SMALL_NUMBER)
		&& NewStage.EqualTo(DensePreviewStageText))
	{
		return;
	}
	DensePreviewProgressPercent = NewProgress;
	DensePreviewStageText = NewStage;
	OnDensePreviewProgress.Broadcast(DensePreviewProgressPercent, DensePreviewStageText);
}

void AGSSDenseWarehouseShelfGenerator::FinishDenseWarehousePreview(
	bool bSuccess,
	const FText& Error,
	bool bRestoreMapTransforms)
{
	if (DensePreviewStage == EDensePreviewStage::Idle)
	{
		return;
	}
	if (bRestoreMapTransforms)
	{
		RestoreDensePreviewMapTransforms();
	}
	if (!bSuccess)
	{
		DiscardStagedPreview();
	}
	ReleaseDensePreviewMapLocks();
	DensePreviewStage = EDensePreviewStage::Idle;
	DensePreviewManager.Reset();
	DensePreviewGroup = FGSS_AGVMapWarehouseLayerGroup();
	DensePreviewOriginalMapTransforms.Reset();
	DensePreviewStagedAnalysis = FGSS_AGVMapShelfAnalysisResult();
	DensePreviewTransforms.Reset();
	DensePreviewLayerIndex = 1;
	DensePreviewTransformIndex = 0;
	bDensePreviewInternalOperation = false;
	SetActorTickEnabled(IsGenerating());
	SetWorkflowLastError(Error);
	OnDensePreviewFinished.Broadcast(bSuccess, Error);
}

void AGSSDenseWarehouseShelfGenerator::RestoreDensePreviewMapTransforms()
{
	AAGVMapManager* Manager = DensePreviewManager.Get();
	if (!Manager)
	{
		return;
	}
	for (const TPair<int32, FTransform>& Pair : DensePreviewOriginalMapTransforms)
	{
		bool bMapActorSuccess = false;
		FText MapActorError;
		if (AGVMapActorBase* MapActor = Manager->GetGeneratedMapActorByCode(Pair.Key, bMapActorSuccess, MapActorError))
		{
#if WITH_EDITOR
			if (GetWorld() && GetWorld()->IsEditorWorld())
			{
				MapActor->Modify();
			}
#endif
			MapActor->SetActorTransform(Pair.Value);
		}
	}
}

bool AGSSDenseWarehouseShelfGenerator::AcquireDensePreviewMapLocks(
	const TArray<int32>& MapCodes,
	uint64 TaskId,
	FText& OutError)
{
	UWorld* World = GetWorld();
	if (!World)
	{
		OutError = FText::FromString(TEXT("生成器没有有效 World，无法申请地图占用。"));
		return false;
	}
	RemoveStaleDensePreviewMapLocks();
	for (const int32 MapCode : MapCodes)
	{
		if (const FDensePreviewMapLock* Lock = FindDensePreviewMapLock(World, MapCode))
		{
			if (Lock->Owner.Get() != this)
			{
				OutError = FText::FromString(FString::Printf(
					TEXT("地图 %d 正被密集库生成器 %s 占用。"),
					MapCode,
					Lock->Owner.IsValid() ? *Lock->Owner->GetName() : TEXT("未知")));
				return false;
			}
		}
	}
	GDensePreviewMapLocks.RemoveAll([this, World](const FDensePreviewMapLock& Lock)
	{
		return Lock.World.Get() == World && Lock.Owner.Get() == this;
	});
	for (const int32 MapCode : MapCodes)
	{
		FDensePreviewMapLock& Lock = GDensePreviewMapLocks.AddDefaulted_GetRef();
		Lock.World = World;
		Lock.MapCode = MapCode;
		Lock.Owner = this;
		Lock.TaskId = TaskId;
	}
	OutError = FText::GetEmpty();
	return true;
}

void AGSSDenseWarehouseShelfGenerator::ReleaseDensePreviewMapLocks()
{
	UWorld* World = GetWorld();
	const uint64 ReleasingTaskId = DensePreviewTaskId;
	GDensePreviewMapLocks.RemoveAll([this, World, ReleasingTaskId](const FDensePreviewMapLock& Lock)
	{
		return Lock.World.Get() == World && Lock.Owner.Get() == this
			&& (ReleasingTaskId == 0 || Lock.TaskId == ReleasingTaskId);
	});
	DensePreviewLockedMapCodes.Reset();
	DensePreviewTaskId = 0;
}

bool AGSSDenseWarehouseShelfGenerator::ValidateMapOperationAccess(
	const TArray<int32>& MapCodes,
	FText& OutError) const
{
	if (DensePreviewStage != EDensePreviewStage::Idle && !bDensePreviewInternalOperation)
	{
		OutError = FText::FromString(TEXT("当前生成器正在执行分帧预览，不能同时调用独立分析或对齐函数。"));
		return false;
	}
	UWorld* World = GetWorld();
	for (const int32 MapCode : MapCodes)
	{
		if (const FDensePreviewMapLock* Lock = FindDensePreviewMapLock(World, MapCode))
		{
			if (Lock->Owner.Get() != this)
			{
				OutError = FText::FromString(FString::Printf(
					TEXT("地图 %d 正被密集库生成器 %s 占用。"),
					MapCode,
					Lock->Owner.IsValid() ? *Lock->Owner->GetName() : TEXT("未知")));
				return false;
			}
		}
	}
	OutError = FText::GetEmpty();
	return true;
}

bool AGSSDenseWarehouseShelfGenerator::ValidateShelfGenerationStart(FText& OutError) const
{
	if (DensePreviewStage != EDensePreviewStage::Idle)
	{
		OutError = FText::FromString(TEXT("密集库预览正在执行，不能同时生成正式货架。"));
		return false;
	}
	OutError = FText::GetEmpty();
	return true;
}

uint32 AGSSDenseWarehouseShelfGenerator::BuildDensePreviewAnalysisSignature(
	AAGVMapManager* Manager,
	AGVMapActorBase* MapActor) const
{
	uint32 Signature = GetTypeHash(GenerationParams.MapCode);
	auto AddHash = [&Signature](uint32 Value)
	{
		Signature = HashCombine(Signature, Value);
	};
	AddHash(GetTypeHash(Manager));
	AddHash(GetTypeHash(MapActor));
	if (MapActor)
	{
		const FTransform Transform = MapActor->GetActorTransform();
		AddHash(GetTypeHash(Transform.GetLocation()));
		AddHash(GetTypeHash(Transform.GetRotation()));
		AddHash(GetTypeHash(Transform.GetScale3D()));
	}
	AddHash(GetTypeHash(GenerationParams.StartRow));
	AddHash(GetTypeHash(GenerationParams.StartColumn));
	AddHash(GetTypeHash(GenerationParams.StartLevel));
	AddHash(GetTypeHash(static_cast<uint8>(GenerationParams.ShelfDirectionMode)));
	AddHash(GetTypeHash(static_cast<uint8>(GenerationParams.RowSortDirection)));
	AddHash(GetTypeHash(static_cast<uint8>(GenerationParams.ColumnSortDirection)));
	AddHash(GetTypeHash(GenerationParams.CustomYawDegrees));
	AddHash(GetTypeHash(GenerationParams.RowTolerance));
	AddHash(GetTypeHash(GenerationParams.ColumnGapTolerance));
	AddHash(GetTypeHash(GenerationParams.SlotLength));
	AddHash(GetTypeHash(GenerationParams.ShelfDepth));
	AddHash(GetTypeHash(GenerationParams.LevelHeight));
	AddHash(GetTypeHash(GenerationParams.BaseHeight));
	AddHash(GetTypeHash(GenerationParams.DefaultLevelCount));
	AddHash(GetTypeHash(DensePreviewGroup.Layers.Num()));

	TArray<int32> MappedCategories;
	GenerationParams.NodeCategoryActorClassMap.GetKeys(MappedCategories);
	MappedCategories.Sort();
	for (const int32 Category : MappedCategories)
	{
		AddHash(GetTypeHash(Category));
		const TSubclassOf<AGSSAGVMapPointActorBase>* ActorClass = GenerationParams.NodeCategoryActorClassMap.Find(Category);
		AddHash(GetTypeHash(ActorClass && *ActorClass ? (*ActorClass)->GetPathName() : FString()));
	}
	return Signature;
}

void AGSSDenseWarehouseShelfGenerator::ClearLayerAlignmentCache()
{
	Super::ClearLayerAlignmentCache();
	bHasDensePreviewAnalysisCache = false;
	DensePreviewAnalysisCacheSignature = 0;
	DensePreviewAnalysisCacheManager.Reset();
	DensePreviewAnalysisCacheActor.Reset();
	DensePreviewAnalysisCache = FGSS_AGVMapShelfAnalysisResult();
}

void AGSSDenseWarehouseShelfGenerator::SyncScopeVolumeCube()
{
	if (!ScopeVolumeCube || !SelectionVolume)
	{
		return;
	}

	const bool bShouldShow = ScopeVolumeMaterial != nullptr && ScopeVolumeCube->GetStaticMesh() != nullptr;
	if (ScopeVolumeMaterial)
	{
		ScopeVolumeCube->SetMaterial(0, ScopeVolumeMaterial);
	}
	ScopeVolumeCube->SetRelativeLocation(FVector::ZeroVector);
	ScopeVolumeCube->SetRelativeRotation(FRotator::ZeroRotator);
	ScopeVolumeCube->SetRelativeScale3D(SelectionVolume->GetUnscaledBoxExtent() * (2.0f / 100.0f));
	ScopeVolumeCube->SetHiddenInGame(!bShouldShow, true);
	ScopeVolumeCube->SetVisibility(bShouldShow, true);
}

bool AGSSDenseWarehouseShelfGenerator::GenerateDenseWarehouseLayoutOverlay(FText& OutError)
{
	ClearDenseWarehouseLayoutOverlayComponents();
	if (!AnalysisResult.bSuccess || AnalysisResult.Rows.IsEmpty())
	{
		OutError = FText::FromString(TEXT("请先完成密集库地图分析。"));
		return false;
	}
	if (!DenseWarehouseLayoutOverlayLines)
	{
		OutError = FText::FromString(TEXT("密集库排列层覆盖图线条组件未初始化。"));
		return false;
	}

	TMap<FIntPoint, FDenseLayoutOverlaySlot> Slots;
	float HighestZ = -MAX_flt;
	for (const FGSS_AGVMapShelfRow& Row : AnalysisResult.Rows)
	{
		if (!Row.bEnabled)
		{
			continue;
		}
		const FTransform RowTransform(FRotator(0.0f, Row.WorldYawDegrees, 0.0f), Row.ActorWorldLocation);
		const int32 StartLevel = FMath::Max(1, Row.StartLevel);
		const int32 LevelCount = FMath::Max(1, Row.LevelCount);
		HighestZ = FMath::Max(HighestZ,
			Row.ActorWorldLocation.Z + FMath::Max(1.0f, GenerationParams.LevelHeight) * LevelCount);

		for (const FSWP_ShelfColumnLayout& Layout : Row.ColumnLayouts)
		{
			FDenseLayoutOverlaySlot Slot;
			Slot.Key = FIntPoint(Row.RowIndex, Layout.Column);
			Slot.WorldLocation = RowTransform.TransformPosition(FVector(Layout.LocalCenter.X, Layout.LocalCenter.Y, 0.0f));
			Slot.StartLevel = StartLevel;
			Slot.LevelCount = LevelCount;
			Slot.State = Layout.bExcluded || Layout.PhysicalMaxX <= Layout.PhysicalMinX
				? EDenseLayoutOverlayState::Missing
				: EDenseLayoutOverlayState::Physical;
			Slots.Add(Slot.Key, Slot);
		}
	}

	for (const FGSS_AGVMapMappedNode& MappedNode : AnalysisResult.MappedNodes)
	{
		if (!MappedNode.bEnabled)
		{
			continue;
		}
		FDenseLayoutOverlaySlot& Slot = Slots.FindOrAdd(FIntPoint(MappedNode.RowIndex, MappedNode.ColumnIndex));
		Slot.Key = FIntPoint(MappedNode.RowIndex, MappedNode.ColumnIndex);
		Slot.WorldLocation = MappedNode.WorldLocation;
		Slot.StartLevel = FMath::Max(1, MappedNode.StartLevel);
		Slot.LevelCount = FMath::Max(1, MappedNode.LevelCount);
		Slot.State = EDenseLayoutOverlayState::Elevator;
		HighestZ = FMath::Max(HighestZ,
			MappedNode.WorldLocation.Z + FMath::Max(1.0f, GenerationParams.LevelHeight) * Slot.LevelCount);
	}

	if (Slots.IsEmpty())
	{
		OutError = FText::FromString(TEXT("当前分析结果没有可显示的逻辑库位。"));
		return false;
	}

	float OverlayDirectionYaw = AnalysisResult.InferredWorldYawDegrees;
	if (!FMath::IsFinite(OverlayDirectionYaw))
	{
		OverlayDirectionYaw = AnalysisResult.Rows[0].WorldYawDegrees;
	}
	const FVector OverlayDirection = FRotator(0.0f, OverlayDirectionYaw, 0.0f).Vector().GetSafeNormal();
	// TextRender 的正面法线是局部 +X，文字从左到右使用局部 -Y。
	// 正面朝上可避免顶视镜像，局部 -Y 对齐分析方向可使文字跟随地图旋转。
	const FRotator OverlayLabelRotation = FRotationMatrix::MakeFromXY(
		FVector::UpVector,
		-OverlayDirection).Rotator();

	const float OverlayZ = (HighestZ > -MAX_flt ? HighestZ : GetActorLocation().Z)
		+ FMath::Max(0.0f, DenseWarehouseLayoutOverlayHeightOffset);
	TMap<int32, TArray<FDenseLayoutOverlaySlot*>> SlotsByRow;
	TMap<int32, TArray<FDenseLayoutOverlaySlot*>> SlotsByColumn;
	for (TPair<FIntPoint, FDenseLayoutOverlaySlot>& Pair : Slots)
	{
		Pair.Value.WorldLocation.Z = OverlayZ;
		SlotsByRow.FindOrAdd(Pair.Key.X).Add(&Pair.Value);
		SlotsByColumn.FindOrAdd(Pair.Key.Y).Add(&Pair.Value);
	}

	auto DrawConnectedLine = [this](TArray<FDenseLayoutOverlaySlot*>& LineSlots, bool bSortByColumn)
	{
		LineSlots.Sort([bSortByColumn](const FDenseLayoutOverlaySlot& A, const FDenseLayoutOverlaySlot& B)
		{
			return bSortByColumn ? A.Key.Y < B.Key.Y : A.Key.X < B.Key.X;
		});
		for (int32 Index = 1; Index < LineSlots.Num(); ++Index)
		{
			const FDenseLayoutOverlaySlot* Previous = LineSlots[Index - 1];
			const FDenseLayoutOverlaySlot* Current = LineSlots[Index];
			const EDenseLayoutOverlayState SegmentState =
				Previous->State == EDenseLayoutOverlayState::Elevator || Current->State == EDenseLayoutOverlayState::Elevator
				? EDenseLayoutOverlayState::Elevator
				: (Previous->State == EDenseLayoutOverlayState::Missing || Current->State == EDenseLayoutOverlayState::Missing
					? EDenseLayoutOverlayState::Missing
					: EDenseLayoutOverlayState::Physical);
			DenseWarehouseLayoutOverlayLines->DrawLine(
				Previous->WorldLocation,
				Current->WorldLocation,
				GetDenseWarehouseLayoutColor(static_cast<uint8>(SegmentState)),
				// 使用世界深度组，使抬高的文字可以正确遮挡排列线。
				SDPG_World,
				FMath::Max(0.1f, DenseWarehouseLayoutOverlayLineThickness),
				-1.0f);
		}
	};
	for (TPair<int32, TArray<FDenseLayoutOverlaySlot*>>& Pair : SlotsByRow)
	{
		DrawConnectedLine(Pair.Value, true);
	}
	for (TPair<int32, TArray<FDenseLayoutOverlaySlot*>>& Pair : SlotsByColumn)
	{
		DrawConnectedLine(Pair.Value, false);
	}

	for (const TPair<FIntPoint, FDenseLayoutOverlaySlot>& Pair : Slots)
	{
		const FDenseLayoutOverlaySlot& Slot = Pair.Value;
		UTextRenderComponent* Label = NewObject<UTextRenderComponent>(this);
		if (!Label)
		{
			continue;
		}
		Label->SetupAttachment(GetRootComponent());
		Label->SetAbsolute(true, true, true);
		Label->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Label->SetCanEverAffectNavigation(false);
		Label->SetHorizontalAlignment(EHTA_Center);
		Label->SetVerticalAlignment(EVRTA_TextCenter);
		Label->SetWorldSize(FMath::Max(1.0f, DenseWarehouseLayoutOverlayTextSize));
		Label->SetTextRenderColor(GetDenseWarehouseLayoutColor(static_cast<uint8>(Slot.State)).ToFColor(true));
		FString SlotLevelsText;
		for (int32 LevelOffset = 0; LevelOffset < Slot.LevelCount; ++LevelOffset)
		{
			if (LevelOffset > 0)
			{
				SlotLevelsText.AppendChar(TEXT(','));
			}
			SlotLevelsText.Append(FString::FromInt(Slot.StartLevel + LevelOffset));
		}
		const FString SlotNumberText = FString::Printf(TEXT("%d_%d\n(%s)"), Slot.Key.X, Slot.Key.Y, *SlotLevelsText);
		Label->SetText(FText::FromString(SlotNumberText));
		Label->RegisterComponent();
		// 标签与排列层交叉点中心对齐，仅在 Z 方向抬高，确保始终在线条上方。
		const FVector LabelOffset = FVector::UpVector * FMath::Max(0.0f, DenseWarehouseLayoutOverlayTextHeightOffset);
		Label->SetWorldLocation(Slot.WorldLocation + LabelOffset);
		Label->SetWorldRotation(OverlayLabelRotation);
		DenseWarehouseLayoutOverlayLabels.Add(Label);
	}

	SetDenseWarehouseLayoutOverlayVisible(bShowDenseWarehouseLayoutOverlay);
	OutError = FText::GetEmpty();
	return true;
}

void AGSSDenseWarehouseShelfGenerator::GenerateDenseWarehouseLayoutOverlayInEditor()
{
	FText Error;
	GenerateDenseWarehouseLayoutOverlay(Error);
	SetWorkflowLastError(Error);
}

void AGSSDenseWarehouseShelfGenerator::ClearDenseWarehouseLayoutOverlayComponents()
{
	if (DenseWarehouseLayoutOverlayLines)
	{
		DenseWarehouseLayoutOverlayLines->Flush();
		DenseWarehouseLayoutOverlayLines->SetVisibility(false, true);
		DenseWarehouseLayoutOverlayLines->SetHiddenInGame(true, true);
	}
	for (UTextRenderComponent* Label : DenseWarehouseLayoutOverlayLabels)
	{
		if (IsValid(Label))
		{
			Label->DestroyComponent();
		}
	}
	DenseWarehouseLayoutOverlayLabels.Reset();
}

void AGSSDenseWarehouseShelfGenerator::ClearDenseWarehouseLayoutOverlay()
{
	ClearDenseWarehouseLayoutOverlayComponents();
}

void AGSSDenseWarehouseShelfGenerator::SetDenseWarehouseLayoutOverlayVisible(bool bVisible)
{
	bShowDenseWarehouseLayoutOverlay = bVisible;
	if (DenseWarehouseLayoutOverlayLines)
	{
		DenseWarehouseLayoutOverlayLines->SetVisibility(bVisible, true);
		DenseWarehouseLayoutOverlayLines->SetHiddenInGame(!bVisible, true);
	}
	for (UTextRenderComponent* Label : DenseWarehouseLayoutOverlayLabels)
	{
		if (IsValid(Label))
		{
			Label->SetVisibility(bVisible, true);
			Label->SetHiddenInGame(!bVisible, true);
		}
	}
}

void AGSSDenseWarehouseShelfGenerator::OnPreviewVisualizationUpdated()
{
	FText Error;
	GenerateDenseWarehouseLayoutOverlay(Error);
}

void AGSSDenseWarehouseShelfGenerator::OnGenerationVisualizationUpdated(bool bSuccess)
{
	if (bSuccess)
	{
		FText Error;
		GenerateDenseWarehouseLayoutOverlay(Error);
	}
}

void AGSSDenseWarehouseShelfGenerator::OnPreviewVisualizationCleared()
{
	ClearDenseWarehouseLayoutOverlay();
}

void AGSSDenseWarehouseShelfGenerator::ResetDerivedGeneratorState()
{
	CancelDenseWarehousePreview();
	ClearDenseWarehouseLayoutOverlay();
	PendingLayerMapCode = 0;
	CurrentWarehouseLayerCodes.Reset();
	CurrentWarehouseLayerSummary.Empty();
	bShowDenseWarehouseLayoutOverlay = true;
	DenseWarehouseLayoutOverlayHeightOffset = 300.0f;
	DenseWarehouseLayoutOverlayLineThickness = 4.0f;
	DenseWarehouseLayoutOverlayTextSize = 24.0f;
	DenseWarehouseLayoutOverlayTextHeightOffset = 20.0f;
	DenseWarehouseLayoutPhysicalColor = FLinearColor(0.15f, 0.65f, 1.0f, 1.0f);
	DenseWarehouseLayoutMissingColor = FLinearColor(0.65f, 0.65f, 0.65f, 1.0f);
	DenseWarehouseLayoutElevatorColor = FLinearColor(1.0f, 0.35f, 0.05f, 1.0f);
	DensePreviewFrameBudgetMs = 4.0f;
	DenseShelfTitleDisplaySide = ESWP_ShelfTitleDisplaySide::Both;
	DenseShelfFootDisplaySide = ESWP_ShelfFootDisplaySide::Bottom;
	SyncScopeVolumeCube();
}

void AGSSDenseWarehouseShelfGenerator::ApplySpawnedShelfConfiguration(ASWP_ShelfBase* Shelf)
{
	if (!Shelf)
	{
		return;
	}
	Shelf->ShelfTitleDisplaySide = DenseShelfTitleDisplaySide;
	Shelf->bShowShelfTitle = DenseShelfTitleDisplaySide != ESWP_ShelfTitleDisplaySide::None;
	Shelf->ShelfFootDisplaySide = DenseShelfFootDisplaySide;
	Shelf->HasFoot = DenseShelfFootDisplaySide != ESWP_ShelfFootDisplaySide::None;
}

#if WITH_EDITOR
void AGSSDenseWarehouseShelfGenerator::PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent)
{
	Super::PostEditChangeProperty(PropertyChangedEvent);
	RefreshWarehouseLayerDisplayFields();
	SyncScopeVolumeCube();
}
#endif

int32 AGSSDenseWarehouseShelfGenerator::ResolveAnalysisMapCode(AAGVMapManager* Manager, FText& OutError)
{
	OutError = FText::GetEmpty();
	if (!Manager || !SelectionVolume)
	{
		OutError = FText::FromString(TEXT("密集货架生成器缺少 AGVMapManager 或 SelectionVolume。"));
		return 0;
	}

	FCompleteMapData CompleteMapData;
	FString LoadError;
	if (!Manager->GetLoadedMapData(CompleteMapData, LoadError))
	{
		OutError = FText::FromString(LoadError.IsEmpty() ? TEXT("AGVMapManager 没有可用的已加载地图数据。") : LoadError);
		return 0;
	}

	const FTransform VolumeTransform = SelectionVolume->GetComponentTransform();
	const FVector Extent = SelectionVolume->GetUnscaledBoxExtent();
	auto IsInside = [&VolumeTransform, Extent](const FVector& WorldPoint)
	{
		const FVector LocalPoint = VolumeTransform.InverseTransformPosition(WorldPoint);
		return FMath::Abs(LocalPoint.X) <= Extent.X + KINDA_SMALL_NUMBER
			&& FMath::Abs(LocalPoint.Y) <= Extent.Y + KINDA_SMALL_NUMBER
			&& FMath::Abs(LocalPoint.Z) <= Extent.Z + KINDA_SMALL_NUMBER;
	};

	int32 SelectedMapCode = 0;
	for (const FMapData& MapData : CompleteMapData.maps)
	{
		if (MapData.code == 0)
		{
			continue;
		}

		bool bMapActorSuccess = false;
		FText MapActorError;
		AGVMapActorBase* MapActor = Manager->GetGeneratedMapActorByCode(MapData.code, bMapActorSuccess, MapActorError);
		if (!bMapActorSuccess || !MapActor)
		{
			continue;
		}

		const FBox WorldBounds = MapActor->GetComponentsBoundingBox(true);
		if (!WorldBounds.IsValid)
		{
			continue;
		}

		bool bFullyCovered = true;
		for (int32 CornerIndex = 0; CornerIndex < 8; ++CornerIndex)
		{
			const FVector Corner(
				(CornerIndex & 1) != 0 ? WorldBounds.Max.X : WorldBounds.Min.X,
				(CornerIndex & 2) != 0 ? WorldBounds.Max.Y : WorldBounds.Min.Y,
				(CornerIndex & 4) != 0 ? WorldBounds.Max.Z : WorldBounds.Min.Z);
			if (!IsInside(Corner))
			{
				bFullyCovered = false;
				break;
			}
		}

		if (bFullyCovered && (SelectedMapCode == 0 || MapData.code < SelectedMapCode))
		{
			SelectedMapCode = MapData.code;
		}
	}

	if (SelectedMapCode == 0)
	{
		OutError = FText::FromString(TEXT("SelectionVolume 没有完整罩住任何一张有启用节点的地图。"));
		return 0;
	}

	GenerationParams.MapCode = SelectedMapCode;
	return SelectedMapCode;
}

void AGSSDenseWarehouseShelfGenerator::CustomizeAnalysisResult()
{
	const int32 GroupIndex = EnsureWarehouseLayerGroupForBaseMap(GenerationParams.MapCode);
	const int32 LevelCount = FMath::Max(1, GenerationParams.WarehouseLayerGroups[GroupIndex].Layers.Num());

#if WITH_EDITOR
	if (GetWorld() && GetWorld()->IsEditorWorld())
	{
		Modify();
		MarkPackageDirty();
	}
#endif

	for (FGSS_AGVMapShelfRow& Row : AnalysisResult.Rows)
	{
		Row.StartLevel = FMath::Max(1, GenerationParams.StartLevel);
		Row.LevelCount = LevelCount;
	}
	for (FGSS_AGVMapMappedNode& MappedNode : AnalysisResult.MappedNodes)
	{
		MappedNode.StartLevel = FMath::Max(1, GenerationParams.StartLevel);
		MappedNode.LevelCount = LevelCount;
	}
	RefreshWarehouseLayerDisplayFields();
}

bool AGSSDenseWarehouseShelfGenerator::UsesDenseGeometryTopology() const
{
	return true;
}

void AGSSDenseWarehouseShelfGenerator::RefreshWarehouseLayerDisplayFields()
{
	CurrentWarehouseLayerCodes.Reset();
	CurrentWarehouseLayerSummary.Reset();

	const int32 GroupIndex = FindWarehouseLayerGroupForMap(GenerationParams.MapCode);
	const FGSS_AGVMapWarehouseLayerGroup* Group = GroupIndex != INDEX_NONE
		? &GenerationParams.WarehouseLayerGroups[GroupIndex]
		: (GenerationParams.WarehouseLayerGroups.Num() > 0 ? &GenerationParams.WarehouseLayerGroups[0] : nullptr);
	if (!Group)
	{
		CurrentWarehouseLayerSummary = TEXT("未配置地图层级");
		return;
	}

	for (const FGSS_AGVMapLayerMatch& Layer : Group->Layers)
	{
		if (Layer.MapCode <= 0)
		{
			continue;
		}

		CurrentWarehouseLayerCodes.Add(Layer.MapCode);
		if (!CurrentWarehouseLayerSummary.IsEmpty())
		{
			CurrentWarehouseLayerSummary += TEXT(" -> ");
		}
		CurrentWarehouseLayerSummary += FString::Printf(TEXT("%d"), Layer.MapCode);
	}

	if (CurrentWarehouseLayerSummary.IsEmpty())
	{
		CurrentWarehouseLayerSummary = TEXT("未配置地图层级");
	}
}

int32 AGSSDenseWarehouseShelfGenerator::EnsureWarehouseLayerGroupForBaseMap(int32 BaseMapCode)
{
	if (BaseMapCode <= 0)
	{
		return INDEX_NONE;
	}

	int32 GroupIndex = FindWarehouseLayerGroupForMap(BaseMapCode);
	if (GroupIndex == INDEX_NONE)
	{
		FGSS_AGVMapWarehouseLayerGroup NewGroup;
		NewGroup.WarehouseName = FString::Printf(TEXT("密集仓库_%d"), BaseMapCode);
		FGSS_AGVMapLayerMatch BaseLayer;
		BaseLayer.MapCode = BaseMapCode;
		NewGroup.Layers.Add(BaseLayer);
		GenerationParams.WarehouseLayerGroups.Insert(MoveTemp(NewGroup), 0);
		return 0;
	}

	FGSS_AGVMapWarehouseLayerGroup& Group = GenerationParams.WarehouseLayerGroups[GroupIndex];
	FGSS_AGVMapLayerMatch BaseLayer;
	for (int32 LayerIndex = Group.Layers.Num() - 1; LayerIndex >= 0; --LayerIndex)
	{
		if (Group.Layers[LayerIndex].MapCode == BaseMapCode)
		{
			BaseLayer = Group.Layers[LayerIndex];
			Group.Layers.RemoveAt(LayerIndex);
		}
	}
	BaseLayer.MapCode = BaseMapCode;
	Group.Layers.Insert(BaseLayer, 0);
	return GroupIndex;
}

int32 AGSSDenseWarehouseShelfGenerator::FindWarehouseLayerGroupForMap(int32 MapCode) const
{
	if (MapCode <= 0)
	{
		return INDEX_NONE;
	}

	for (int32 Index = 0; Index < GenerationParams.WarehouseLayerGroups.Num(); ++Index)
	{
		const FGSS_AGVMapWarehouseLayerGroup& Group = GenerationParams.WarehouseLayerGroups[Index];
		for (const FGSS_AGVMapLayerMatch& Layer : Group.Layers)
		{
			if (Layer.MapCode == MapCode)
			{
				return Index;
			}
		}
	}
	return INDEX_NONE;
}

void AGSSDenseWarehouseShelfGenerator::MarkLayerConfigDirty()
{
#if WITH_EDITOR
	if (GetWorld() && GetWorld()->IsEditorWorld())
	{
		Modify();
		MarkPackageDirty();
	}
#endif
	RefreshWarehouseLayerDisplayFields();
}
