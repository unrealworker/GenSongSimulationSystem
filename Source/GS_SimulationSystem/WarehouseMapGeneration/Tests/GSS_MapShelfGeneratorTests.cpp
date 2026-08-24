#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "../../GS_Struct_ActorEditorParam.h"
#include "../AGSSCustomRegionShelfGenerator.h"
#include "../AGSSDenseWarehouseShelfGenerator.h"
#include "../GSS_AGVMapElevatorActor.h"
#include "Shelf/SWP_ShelfByColumnLayout.h"
#include "SWPEditorTools/SWP_ShelfSlotExclusionTool.h"
#include "Engine/World.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Materials/MaterialInterface.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FGSSWarehouseMapShelfGenerationDefaultsTest,
	"GS.WarehouseMapGeneration.Defaults",
	EAutomationTestFlags::ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FGSSWarehouseMapShelfGenerationDefaultsTest::RunTest(const FString& Parameters)
{
	const FGSS_AGVMapShelfGenerationParamInfo Defaults;
	TestTrue(TEXT("体积过滤默认开启"), Defaults.bUseVolumeFilter);
	TestTrue(TEXT("节点类别数组默认为空，表示不筛选类别"), Defaults.NodeCategoryFilter.IsEmpty());
	TestEqual(TEXT("默认层数有效"), Defaults.DefaultLevelCount, 1);
	TestTrue(TEXT("默认货架深度有效"), Defaults.ShelfDepth > 0.0f);
	TestTrue(TEXT("默认层高有效"), Defaults.LevelHeight > 0.0f);
	TestTrue(TEXT("默认地图层间距使用层高回退"), Defaults.MapLayerSpacing <= 0.0f);
	const FGSS_AGVMapWarehouseLayerGroup Group;
	TestEqual(TEXT("默认地图对齐容差有效"), Group.AlignmentTolerance, 50.0f);
	TestTrue(TEXT("默认地图层数组为空"), Group.Layers.IsEmpty());
	const AGSSDenseWarehouseShelfGenerator* DenseDefaults = GetDefault<AGSSDenseWarehouseShelfGenerator>();
	TestNotNull(TEXT("密集生成器默认对象有效"), DenseDefaults);
	const TSubclassOf<AGSSAGVMapPointActorBase>* ElevatorClass = DenseDefaults
		? DenseDefaults->GenerationParams.NodeCategoryActorClassMap.Find(4)
		: nullptr;
	TestTrue(TEXT("category=4 默认映射电梯类"), ElevatorClass && *ElevatorClass == AGSSAGVMapElevatorActor::StaticClass());
	TestTrue(TEXT("电梯类提供货位排除体积"), AGSSAGVMapElevatorActor::StaticClass()->IsChildOf(ASWP_ShelfSlotExclusionTool::StaticClass()));
	AGSSDenseWarehouseShelfGenerator* VisualDefaults = NewObject<AGSSDenseWarehouseShelfGenerator>();
	TestNotNull(TEXT("密集生成器显示组件测试对象有效"), VisualDefaults);
	if (VisualDefaults)
	{
		TestNotNull(TEXT("密集生成器提供作用范围 Cube"), VisualDefaults->ScopeVolumeCube.Get());
		TestFalse(TEXT("作用范围材质为空时 Cube 隐藏"),
			VisualDefaults->ScopeVolumeCube && VisualDefaults->ScopeVolumeCube->IsVisible());

		UMaterialInterface* PreviewMaterial = LoadObject<UMaterialInterface>(
			nullptr,
			TEXT("/Engine/EngineMaterials/WorldGridMaterial.WorldGridMaterial"));
		TestNotNull(TEXT("测试预览材质加载成功"), PreviewMaterial);
		if (PreviewMaterial)
		{
			VisualDefaults->ScopeVolumeMaterial = PreviewMaterial;
			VisualDefaults->SyncScopeVolumeCubeForTest();
			TestTrue(TEXT("设置作用范围材质后 Cube 显示"), VisualDefaults->ScopeVolumeCube->IsVisible());
			TestEqual(TEXT("作用范围 Cube 应用指定材质"), VisualDefaults->ScopeVolumeCube->GetMaterial(0), PreviewMaterial);
			const FVector ExpectedScale = VisualDefaults->SelectionVolume->GetUnscaledBoxExtent() * (2.0f / 100.0f);
			TestTrue(TEXT("作用范围 Cube 尺寸跟随 SelectionVolume"),
				VisualDefaults->ScopeVolumeCube->GetRelativeScale3D().Equals(ExpectedScale));

			VisualDefaults->SetPreviewShelfMaterialForTest(PreviewMaterial);
			TestTrue(TEXT("当前和暂存预览同步使用指定材质"),
				VisualDefaults->DoPreviewComponentsUseMaterialForTest(PreviewMaterial));
			VisualDefaults->SetPreviewShelfMaterialForTest(nullptr);
			TestFalse(TEXT("预览材质为空时清除指定材质覆盖"),
				VisualDefaults->DoPreviewComponentsUseMaterialForTest(PreviewMaterial));
		}
	}
	const FGSS_AGVMapMappedNode MappedNodeDefaults;
	TestEqual(TEXT("映射节点默认排号有效"), MappedNodeDefaults.RowIndex, 1);
	TestEqual(TEXT("映射节点默认列号有效"), MappedNodeDefaults.ColumnIndex, 1);
	TestEqual(TEXT("映射节点默认层数有效"), MappedNodeDefaults.LevelCount, 1);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FGSSWarehouseMapShelfLayerApiTest,
	"GS.WarehouseMapGeneration.LayerApi",
	EAutomationTestFlags::ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FGSSWarehouseMapShelfLayerApiTest::RunTest(const FString& Parameters)
{
	AGSSDenseWarehouseShelfGenerator* Generator = NewObject<AGSSDenseWarehouseShelfGenerator>();
	TestNotNull(TEXT("密集生成器创建成功"), Generator);
	if (!Generator)
	{
		return false;
	}

	FText Error;
	TestTrue(TEXT("完整数组设置地图层级成功"), Generator->SetWarehouseMapLayers({1, 2, 3, 4}, Error));
	TestEqual(TEXT("数组第一项成为当前底图"), Generator->GenerationParams.MapCode, 1);
	TestEqual(TEXT("地图层级数量正确"), Generator->GetWarehouseMapLayers().Num(), 4);
	TestEqual(TEXT("第三层地图 Code 正确"), Generator->GetWarehouseMapLayers()[2], 3);
	TestEqual(TEXT("只读展示数组同步"), Generator->CurrentWarehouseLayerCodes.Num(), 4);
	TestEqual(TEXT("只读展示摘要同步"), Generator->CurrentWarehouseLayerSummary, FString(TEXT("1 -> 2 -> 3 -> 4")));

	TestTrue(TEXT("重复追加已有地图视为成功"), Generator->AddWarehouseMapLayer(4, Error));
	TestEqual(TEXT("重复追加不会增加层级"), Generator->GetWarehouseMapLayers().Num(), 4);

	TestTrue(TEXT("追加新上层地图成功"), Generator->AddWarehouseMapLayer(5, Error));
	TestEqual(TEXT("追加后层级数量正确"), Generator->GetWarehouseMapLayers().Num(), 5);
	TestEqual(TEXT("追加地图位于末尾"), Generator->GetWarehouseMapLayers().Last(), 5);

	TestTrue(TEXT("移除上层地图成功"), Generator->RemoveWarehouseMapLayer(3, Error));
	TestEqual(TEXT("移除后层级数量正确"), Generator->GetWarehouseMapLayers().Num(), 4);
	TestFalse(TEXT("被移除地图不再存在"), Generator->GetWarehouseMapLayers().Contains(3));

	TestFalse(TEXT("不允许移除底图"), Generator->RemoveWarehouseMapLayer(1, Error));

	TestTrue(TEXT("清空上层地图成功"), Generator->ClearWarehouseMapLayers(Error));
	TestEqual(TEXT("清空后只保留底图"), Generator->GetWarehouseMapLayers().Num(), 1);
	TestEqual(TEXT("底图仍保留在第一层"), Generator->GetWarehouseMapLayers()[0], 1);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FGSSWarehouseMapShelfLayerAlignmentTargetTest,
	"GS.WarehouseMapGeneration.LayerAlignmentTarget",
	EAutomationTestFlags::ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FGSSWarehouseMapShelfLayerAlignmentTargetTest::RunTest(const FString& Parameters)
{
	const AGSSDenseWarehouseShelfGenerator* Generator = NewObject<AGSSDenseWarehouseShelfGenerator>();
	TestNotNull(TEXT("密集生成器创建成功"), Generator);
	if (!Generator)
	{
		return false;
	}

	const FVector BaseLocation(500.0f, 700.0f, 100.0f);
	const FVector LayerLocation(100.0f, 900.0f, 5000.0f);
	const FVector AutomaticTarget = Generator->BuildLayerAlignmentTargetForTest(
		BaseLocation,
		LayerLocation,
		FVector2D(400.0f, -200.0f),
		300.0f,
		true);
	TestEqual(TEXT("自动修正基于上层 Actor 当前位置计算 X"), AutomaticTarget.X, 500.0);
	TestEqual(TEXT("自动修正基于上层 Actor 当前位置计算 Y"), AutomaticTarget.Y, 700.0);
	TestEqual(TEXT("层级 Z 始终基于底图 Actor"), AutomaticTarget.Z, 400.0);

	const FVector RepeatedTarget = Generator->BuildLayerAlignmentTargetForTest(
		BaseLocation,
		AutomaticTarget,
		FVector2D::ZeroVector,
		300.0f,
		true);
	TestTrue(TEXT("重复自动对齐不会继续漂移"), RepeatedTarget.Equals(AutomaticTarget));

	const FVector ManualTarget = Generator->BuildLayerAlignmentTargetForTest(
		BaseLocation,
		LayerLocation,
		FVector2D(25.0f, -50.0f),
		600.0f,
		false);
	TestEqual(TEXT("纯手动偏移相对底图 Actor 计算 X"), ManualTarget.X, 525.0);
	TestEqual(TEXT("纯手动偏移相对底图 Actor 计算 Y"), ManualTarget.Y, 650.0);
	TestEqual(TEXT("纯手动层级 Z 基于底图 Actor"), ManualTarget.Z, 700.0);

	const FTransform BaseTransform(
		FRotator(5.0f, 37.0f, -3.0f),
		BaseLocation,
		FVector(2.0f, 0.75f, 1.25f));
	const FTransform LayerTransform(
		FRotator(-10.0f, -90.0f, 8.0f),
		LayerLocation,
		FVector(0.5f, 3.0f, 4.0f));
	const FTransform PreAlignmentTransform = Generator->BuildLayerPreAlignmentTransformForTest(
		BaseTransform,
		LayerTransform);
	TestTrue(TEXT("预对齐保留上层地图当前位置"),
		PreAlignmentTransform.GetLocation().Equals(LayerTransform.GetLocation()));
	TestTrue(TEXT("预对齐旋转与底图完全一致"),
		PreAlignmentTransform.GetRotation().Equals(BaseTransform.GetRotation()));
	TestTrue(TEXT("预对齐缩放与底图完全一致"),
		PreAlignmentTransform.GetScale3D().Equals(BaseTransform.GetScale3D()));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FGSSWarehouseMapShelfDensePreviewMapLockTest,
	"GS.WarehouseMapGeneration.DensePreviewMapLock",
	EAutomationTestFlags::ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FGSSWarehouseMapShelfDensePreviewMapLockTest::RunTest(const FString& Parameters)
{
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false, TEXT("DensePreviewMapLockTestWorld"));
	TestNotNull(TEXT("地图锁测试 World 创建成功"), World);
	if (!World)
	{
		return false;
	}

	AGSSDenseWarehouseShelfGenerator* First = World->SpawnActor<AGSSDenseWarehouseShelfGenerator>();
	AGSSDenseWarehouseShelfGenerator* Second = World->SpawnActor<AGSSDenseWarehouseShelfGenerator>();
	TestNotNull(TEXT("第一个密集生成器创建成功"), First);
	TestNotNull(TEXT("第二个密集生成器创建成功"), Second);
	if (!First || !Second)
	{
		World->DestroyWorld(false);
		return false;
	}

	FText Error;
	TestTrue(TEXT("第一个生成器一次性占用 1、2、3 号地图"),
		First->AcquireDensePreviewMapLocksForTest({1, 2, 3}, Error));
	TestFalse(TEXT("第二个生成器包含重叠的 3 号地图时申请失败"),
		Second->AcquireDensePreviewMapLocksForTest({3, 4}, Error));
	TestTrue(TEXT("占用冲突错误包含 MapCode"), Error.ToString().Contains(TEXT("3")));
	TestTrue(TEXT("占用冲突错误包含占用生成器名称"), Error.ToString().Contains(First->GetName()));

	First->ReleaseDensePreviewMapLocksForTest();
	TestTrue(TEXT("第一个生成器释放后第二个生成器可以申请原重叠地图"),
		Second->AcquireDensePreviewMapLocksForTest({2, 3, 4}, Error));
	Second->ReleaseDensePreviewMapLocksForTest();
	World->DestroyWorld(false);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FGSSWarehouseMapShelfLogicalRowTest,
	"GS.WarehouseMapGeneration.LogicalRowSegments",
	EAutomationTestFlags::ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FGSSWarehouseMapShelfLogicalRowTest::RunTest(const FString& Parameters)
{
	AGSSDenseWarehouseShelfGenerator* Generator = NewObject<AGSSDenseWarehouseShelfGenerator>();
	TestNotNull(TEXT("测试生成器创建成功"), Generator);
	if (!Generator)
	{
		return false;
	}

	Generator->GenerationParams.StartRow = 7;
	Generator->GenerationParams.StartColumn = 5;
	Generator->GenerationParams.RowTolerance = 10.0f;

	// 第一排是完整 1-9 网格，第四列 category=4 电梯只占列号。
	// 第二排只存在 1、2、7、8、9；逻辑排列层仍必须补齐 1-9，且 3-6 不生成物理货架。
	const TArray<FVector> Locations = {
		FVector(0.0f, 0.0f, 0.0f),
		FVector(100.0f, 0.0f, 0.0f),
		FVector(200.0f, 0.0f, 0.0f),
		FVector(300.0f, 0.0f, 0.0f),
		FVector(400.0f, 0.0f, 0.0f),
		FVector(500.0f, 0.0f, 0.0f),
		FVector(600.0f, 80.0f, 0.0f),
		FVector(700.0f, 80.0f, 0.0f),
		FVector(800.0f, 80.0f, 0.0f),
		FVector(0.0f, 300.0f, 0.0f),
		FVector(100.0f, 300.0f, 0.0f),
		FVector(600.0f, 300.0f, 0.0f),
		FVector(700.0f, 300.0f, 0.0f),
		FVector(800.0f, 300.0f, 0.0f)
	};
	const TArray<int32> Categories = {5, 5, 5, 4, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5};
	const TArray<int32> Rows = {10, 10, 10, 10, 10, 10, 10, 10, 10, 20, 20, 20, 20, 20};
	const TArray<int32> Columns = {1, 2, 3, 4, 5, 6, 7, 8, 9, 1, 2, 7, 8, 9};
	FText Error;
	const bool bAnalyzed = Generator->AnalyzePointLayoutForTest(
		Locations,
		Categories,
		Rows,
		Columns,
		FVector::ForwardVector,
		100.0f,
		Error);
	TestTrue(*FString::Printf(TEXT("测试点分析成功：%s"), *Error.ToString()), bAnalyzed);
	if (!bAnalyzed)
	{
		return false;
	}

	TestEqual(TEXT("两个逻辑排各含两条偏移线，共生成两个货架 Actor"), Generator->AnalysisResult.Rows.Num(), 2);
	TestEqual(TEXT("电梯点生成一个映射节点"), Generator->AnalysisResult.MappedNodes.Num(), 1);
	if (Generator->AnalysisResult.Rows.Num() >= 2)
	{
		const FGSS_AGVMapShelfRow& FirstRow = Generator->AnalysisResult.Rows[0];
		const FGSS_AGVMapShelfRow& SecondRow = Generator->AnalysisResult.Rows[1];
		TestEqual(TEXT("第一逻辑排排号"), FirstRow.RowIndex, 7);
		TestEqual(TEXT("第二逻辑排排号递增"), SecondRow.RowIndex, 8);
		TestEqual(TEXT("第一排从配置起始列开始"), FirstRow.StartColumn, 5);
		TestEqual(TEXT("第二排从配置起始列开始"), SecondRow.StartColumn, 5);
		TestEqual(TEXT("第一排保留完整全局列数"), FirstRow.ColumnCount, 9);
		TestEqual(TEXT("第二排保留完整全局列数"), SecondRow.ColumnCount, 9);
		TestEqual(TEXT("第一排显式布局覆盖完整列范围"), FirstRow.ColumnLayouts.Num(), 9);
		TestEqual(TEXT("第二排显式布局覆盖完整列范围"), SecondRow.ColumnLayouts.Num(), 9);
		TestTrue(TEXT("第一排包含偏移线布局告警"), FirstRow.Warnings.Num() > 0);
		TestTrue(TEXT("第一排电梯占位列被排除"), FirstRow.ColumnLayouts.IsValidIndex(3) && FirstRow.ColumnLayouts[3].bExcluded);
		TestTrue(TEXT("第二排缺失第三列被排除"), SecondRow.ColumnLayouts.IsValidIndex(2) && SecondRow.ColumnLayouts[2].bExcluded);
		TestTrue(TEXT("第二排缺失第六列被排除"), SecondRow.ColumnLayouts.IsValidIndex(5) && SecondRow.ColumnLayouts[5].bExcluded);
		TestTrue(TEXT("第二排第七列恢复物理货架"), SecondRow.ColumnLayouts.IsValidIndex(6) && !SecondRow.ColumnLayouts[6].bExcluded);
		TestTrue(TEXT("第二排第一物理段存在有效边界"), SecondRow.ColumnLayouts.IsValidIndex(1)
			&& SecondRow.ColumnLayouts[1].PhysicalMaxX > SecondRow.ColumnLayouts[1].PhysicalMinX);
		TestTrue(TEXT("第二排第二物理段存在有效边界"), SecondRow.ColumnLayouts.IsValidIndex(6)
			&& SecondRow.ColumnLayouts[6].PhysicalMaxX > SecondRow.ColumnLayouts[6].PhysicalMinX);
	}
	if (Generator->AnalysisResult.MappedNodes.Num() == 1)
	{
		const FGSS_AGVMapMappedNode& Elevator = Generator->AnalysisResult.MappedNodes[0];
		TestEqual(TEXT("电梯沿用逻辑排号"), Elevator.RowIndex, 7);
		TestEqual(TEXT("电梯占用第四列"), Elevator.ColumnIndex, 8);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FGSSWarehouseMapShelfMappedOnlyRowTest,
	"GS.WarehouseMapGeneration.MappedOnlyRow",
	EAutomationTestFlags::ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FGSSWarehouseMapShelfMappedOnlyRowTest::RunTest(const FString& Parameters)
{
	AGSSDenseWarehouseShelfGenerator* Generator = NewObject<AGSSDenseWarehouseShelfGenerator>();
	TestNotNull(TEXT("测试生成器创建成功"), Generator);
	if (!Generator)
	{
		return false;
	}

	Generator->GenerationParams.StartRow = 10;
	Generator->GenerationParams.StartColumn = 5;
	Generator->GenerationParams.RowTolerance = 10.0f;
	const TArray<FVector> MiddleElevatorLocations = {
		FVector(0.0f, 0.0f, 0.0f), FVector(100.0f, 0.0f, 0.0f),
		FVector(0.0f, 100.0f, 0.0f),
		FVector(0.0f, 200.0f, 0.0f), FVector(100.0f, 200.0f, 0.0f)
	};
	const TArray<int32> Categories = {5, 5, 4, 5, 5};
	const TArray<int32> MetadataRows = {1, 1, 1, 1, 1};
	const TArray<int32> MetadataColumns = {1, 1, 1, 1, 1};
	FText Error;
	TestTrue(TEXT("中间电梯独占线分析成功"), Generator->AnalyzePointLayoutForTest(
		MiddleElevatorLocations,
		Categories,
		MetadataRows,
		MetadataColumns,
		FVector::ForwardVector,
		100.0f,
		Error));
	TestEqual(TEXT("中间电梯线不单独消耗排号"), Generator->AnalysisResult.Rows.Num(), 2);
	TestEqual(TEXT("中间电梯生成一个显示映射节点"), Generator->AnalysisResult.MappedNodes.Num(), 1);
	if (Generator->AnalysisResult.Rows.Num() == 2 && Generator->AnalysisResult.MappedNodes.Num() == 1)
	{
		const FGSS_AGVMapShelfRow& MergedRow = Generator->AnalysisResult.Rows[1];
		const FGSS_AGVMapMappedNode& Elevator = Generator->AnalysisResult.MappedNodes[0];
		TestEqual(TEXT("下一实体排连续编号为 11"), MergedRow.RowIndex, 11);
		TestEqual(TEXT("电梯与下一实体排共用排号"), Elevator.RowIndex, 11);
		const FSWP_ShelfColumnLayout* ElevatorLayout = MergedRow.ColumnLayouts.FindByPredicate([&Elevator](const FSWP_ShelfColumnLayout& Layout)
		{
			return Layout.Column == Elevator.ColumnIndex;
		});
		TestNotNull(TEXT("货架显式布局保留电梯列"), ElevatorLayout);
		if (ElevatorLayout)
		{
			TestTrue(TEXT("电梯列标记为剔除"), ElevatorLayout->bExcluded);
			const FTransform RowTransform(FRotator(0.0f, MergedRow.WorldYawDegrees, 0.0f), MergedRow.ActorWorldLocation);
			const FVector LayoutWorld = RowTransform.TransformPosition(FVector(ElevatorLayout->LocalCenter.X, ElevatorLayout->LocalCenter.Y, 0.0f));
			TestTrue(TEXT("Safe 布局位置等于电梯地图点位置"), LayoutWorld.Equals(Elevator.WorldLocation, 0.1f));

			ASWP_ShelfByColumnLayout* SafeShelf = NewObject<ASWP_ShelfByColumnLayout>();
			SafeShelf->RowIndex = MergedRow.RowIndex;
			SafeShelf->StartColumn = MergedRow.StartColumn;
			SafeShelf->ColumnCount = MergedRow.ColumnCount;
			SafeShelf->StartLevel = MergedRow.StartLevel;
			SafeShelf->LevelCount = MergedRow.LevelCount;
			SafeShelf->SlotSize = FVector(100.0f, 100.0f, 100.0f);
			SafeShelf->CargoBottomOffset = 0.0f;
			SafeShelf->ColumnLayouts = MergedRow.ColumnLayouts;
			SafeShelf->SetActorTransform(RowTransform);
			SafeShelf->SWPRefresh_Implementation();
			const FString ElevatorSlotID = ASWP_ShelfBase::CreateCargoUniqueID(
				SafeShelf->WarehouseObjectType,
				Elevator.RowIndex,
				Elevator.ColumnIndex,
				Elevator.StartLevel);
			FTransform SafeTransform;
			TestTrue(TEXT("货架 Safe 接口可查询被剔除的电梯库位"),
				SafeShelf->GetCargoWorldTransform_Safe_Implementation(ElevatorSlotID, SafeTransform));
			TestTrue(TEXT("货架 Safe 接口返回电梯地图点位置"),
				SafeTransform.GetLocation().Equals(Elevator.WorldLocation, 0.1f));
		}
	}

	Generator->GenerationParams.RowSortDirection = EGSS_AGVShelfIndexSortDirection::Reverse;
	Generator->GenerationParams.ColumnSortDirection = EGSS_AGVShelfIndexSortDirection::Reverse;
	TestTrue(TEXT("排列反向分析成功"), Generator->AnalyzePointLayoutForTest(
		MiddleElevatorLocations,
		Categories,
		MetadataRows,
		MetadataColumns,
		FVector::ForwardVector,
		100.0f,
		Error));
	if (Generator->AnalysisResult.Rows.Num() == 2 && Generator->AnalysisResult.MappedNodes.Num() == 1)
	{
		const FGSS_AGVMapMappedNode& Elevator = Generator->AnalysisResult.MappedNodes[0];
		TestEqual(TEXT("排反向后电梯按当前排序方向并入下一实体排"), Elevator.RowIndex, 11);
		TestEqual(TEXT("列反向后几何首列取得较大列号"), Elevator.ColumnIndex, 6);
		TestEqual(TEXT("反向排序仍保持两个连续排"), Generator->AnalysisResult.Rows[1].RowIndex, 11);
	}

	Generator->GenerationParams.RowSortDirection = EGSS_AGVShelfIndexSortDirection::Forward;
	Generator->GenerationParams.ColumnSortDirection = EGSS_AGVShelfIndexSortDirection::Forward;
	const TArray<FVector> TailElevatorLocations = {
		FVector(0.0f, 0.0f, 0.0f), FVector(100.0f, 0.0f, 0.0f),
		FVector(0.0f, 100.0f, 0.0f)
	};
	const TArray<int32> TailCategories = {5, 5, 4};
	const TArray<int32> TailMetadata = {1, 1, 1};
	TestTrue(TEXT("尾部电梯独占线分析成功"), Generator->AnalyzePointLayoutForTest(
		TailElevatorLocations,
		TailCategories,
		TailMetadata,
		TailMetadata,
		FVector::ForwardVector,
		100.0f,
		Error));
	TestEqual(TEXT("尾部电梯独占一排"), Generator->AnalysisResult.Rows.Num(), 2);
	if (Generator->AnalysisResult.Rows.Num() == 2)
	{
		const FGSS_AGVMapShelfRow& TailRow = Generator->AnalysisResult.Rows[1];
		TestEqual(TEXT("尾部电梯排号连续"), TailRow.RowIndex, 11);
		TestTrue(TEXT("尾部电梯排全部列均被剔除"), TailRow.ColumnLayouts.ContainsByPredicate([](const FSWP_ShelfColumnLayout& Layout)
		{
			return Layout.bExcluded;
		}) && !TailRow.ColumnLayouts.ContainsByPredicate([](const FSWP_ShelfColumnLayout& Layout)
		{
			return !Layout.bExcluded;
		}));
	}

	Generator->GenerationParams.NodeCategoryActorClassMap.Reset();
	const TArray<FVector> UnmappedElevatorLocations = {
		FVector(0.0f, 0.0f, 0.0f), FVector(100.0f, 0.0f, 0.0f)
	};
	const TArray<int32> UnmappedElevatorCategories = {4, 4};
	const TArray<int32> UnmappedElevatorMetadata = {1, 1};
	TestTrue(TEXT("清空映射后重新分析成功"), Generator->AnalyzePointLayoutForTest(
		UnmappedElevatorLocations,
		UnmappedElevatorCategories,
		UnmappedElevatorMetadata,
		UnmappedElevatorMetadata,
		FVector::ForwardVector,
		100.0f,
		Error));
	TestEqual(TEXT("没有有效映射时电梯点所在物理线正常生成货架"), Generator->AnalysisResult.Rows.Num(), 1);
	TestEqual(TEXT("没有有效映射时不生成显示 Actor"), Generator->AnalysisResult.MappedNodes.Num(), 0);
	if (Generator->AnalysisResult.Rows.Num() == 1)
	{
		TestFalse(TEXT("没有有效映射时 category 4 库位不被剔除"), Generator->AnalysisResult.Rows[0].ColumnLayouts[0].bExcluded);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FGSSWarehouseMapShelfMetadataAxisSwapTest,
	"GS.WarehouseMapGeneration.MetadataAxisSwap",
	EAutomationTestFlags::ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FGSSWarehouseMapShelfMetadataAxisSwapTest::RunTest(const FString& Parameters)
{
	AGSSCustomRegionShelfGenerator* Generator = NewObject<AGSSCustomRegionShelfGenerator>();
	TestNotNull(TEXT("测试生成器创建成功"), Generator);
	if (!Generator)
	{
		return false;
	}

	Generator->GenerationParams.RowTolerance = 10.0f;
	// 所选货架长度轴为世界 X，但样例元数据是 Row 沿 X 递增、Column 沿 Y 递增。
	// 分析器应自动交换排列含义，仍得到两排、每排三列，而不是三排、每排两列。
	const TArray<FVector> Locations = {
		FVector(0.0f, 0.0f, 0.0f), FVector(100.0f, 0.0f, 0.0f), FVector(200.0f, 0.0f, 0.0f),
		FVector(0.0f, 300.0f, 0.0f), FVector(100.0f, 300.0f, 0.0f), FVector(200.0f, 300.0f, 0.0f)
	};
	const TArray<int32> Categories = {5, 5, 5, 5, 5, 5};
	const TArray<int32> Rows = {1, 2, 3, 1, 2, 3};
	const TArray<int32> Columns = {10, 10, 10, 20, 20, 20};
	FText Error;
	const bool bAnalyzed = Generator->AnalyzePointLayoutForTest(
		Locations,
		Categories,
		Rows,
		Columns,
		FVector::ForwardVector,
		100.0f,
		Error);
	TestTrue(*FString::Printf(TEXT("元数据轴交换分析成功：%s"), *Error.ToString()), bAnalyzed);
	if (!bAnalyzed)
	{
		return false;
	}

	TestEqual(TEXT("交换后生成两个逻辑排"), Generator->AnalysisResult.Rows.Num(), 2);
	for (const FGSS_AGVMapShelfRow& Row : Generator->AnalysisResult.Rows)
	{
		TestEqual(TEXT("交换后每排保留三列"), Row.ColumnCount, 3);
		TestEqual(TEXT("交换后每排包含三项显式布局"), Row.ColumnLayouts.Num(), 3);
		TestTrue(TEXT("货架长度方向保持世界 X"), FMath::IsNearlyEqual(Row.WorldYawDegrees, 0.0f, 0.1f));
	}
	TestTrue(TEXT("分析结果包含元数据轴交换提示"), Generator->AnalysisResult.Warnings.ContainsByPredicate([](const FString& Warning)
	{
		return Warning.Contains(TEXT("交换 Row/Column"));
	}));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FGSSWarehouseMapShelfSparseMetadataRowsTest,
	"GS.WarehouseMapGeneration.SparseMetadataRows",
	EAutomationTestFlags::ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FGSSWarehouseMapShelfSparseMetadataRowsTest::RunTest(const FString& Parameters)
{
	AGSSDenseWarehouseShelfGenerator* Generator = NewObject<AGSSDenseWarehouseShelfGenerator>();
	TestNotNull(TEXT("测试生成器创建成功"), Generator);
	if (!Generator)
	{
		return false;
	}

	Generator->GenerationParams.RowTolerance = 50.0f;
	TArray<FVector> Locations;
	TArray<int32> Categories;
	TArray<int32> Rows;
	TArray<int32> Columns;
	auto AddPoint = [&Locations, &Categories, &Rows, &Columns](int32 Row, int32 Column, float WorldY)
	{
		Locations.Add(FVector(static_cast<float>(Column - 1) * 100.0f, WorldY, 0.0f));
		Categories.Add(5);
		Rows.Add(Row);
		Columns.Add(Column);
	};

	// 复现样例地图 8、9、10 排的稀疏列结构；缺列只保留排列层占位，不能吸入相邻排。
	for (const int32 Column : {1, 2, 3, 7, 8, 9, 13, 14, 15, 17, 18, 19})
	{
		AddPoint(8, Column, 0.0f);
	}
	for (const int32 Column : {1, 2, 3, 17, 18, 19, 20})
	{
		AddPoint(9, Column, 300.0f);
	}
	for (const int32 Column : {1, 2, 3, 5, 6, 7, 8, 9, 11, 12, 13, 14, 15, 17, 18, 19, 20})
	{
		AddPoint(10, Column, 600.0f);
	}
	// 四个重复 1/1 点会被判定为不可信元数据，并按横向距离归入最近可信排。
	AddPoint(1, 4, 10.0f);
	Rows.Last() = 1;
	Columns.Last() = 1;
	AddPoint(1, 10, 290.0f);
	Rows.Last() = 1;
	Columns.Last() = 1;
	AddPoint(1, 16, 590.0f);
	Rows.Last() = 1;
	Columns.Last() = 1;
	AddPoint(1, 20, 610.0f);
	Rows.Last() = 1;
	Columns.Last() = 1;

	FText Error;
	const bool bAnalyzed = Generator->AnalyzePointLayoutForTest(
		Locations,
		Categories,
		Rows,
		Columns,
		FVector::ForwardVector,
		100.0f,
		Error);
	TestTrue(*FString::Printf(TEXT("稀疏 MES 排分析成功：%s"), *Error.ToString()), bAnalyzed);
	if (!bAnalyzed)
	{
		return false;
	}

	TestEqual(TEXT("8、9、10 三个可信 MES 排保持为三个货架"), Generator->AnalysisResult.Rows.Num(), 3);
	const TArray<float> ExpectedWorldY = {0.0f, 300.0f, 600.0f};
	for (int32 RowIndex = 0; RowIndex < Generator->AnalysisResult.Rows.Num() && RowIndex < ExpectedWorldY.Num(); ++RowIndex)
	{
		const FGSS_AGVMapShelfRow& ShelfRow = Generator->AnalysisResult.Rows[RowIndex];
		TestEqual(TEXT("每排保留全局 1-20 列排列层"), ShelfRow.ColumnCount, 20);
		for (const FSWP_ShelfColumnLayout& Layout : ShelfRow.ColumnLayouts)
		{
			if (Layout.bExcluded)
			{
				continue;
			}
			const float SlotWorldY = ShelfRow.ActorWorldLocation.Y + Layout.LocalCenter.Y;
			TestTrue(TEXT("可信点和默认元数据点均不得跨入相邻排"),
				FMath::Abs(SlotWorldY - ExpectedWorldY[RowIndex]) <= 15.0f);
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FGSSWarehouseMapShelfDenseAllNodeGeometryTest,
	"GS.WarehouseMapGeneration.DenseAllNodeGeometry",
	EAutomationTestFlags::ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FGSSWarehouseMapShelfDenseAllNodeGeometryTest::RunTest(const FString& Parameters)
{
	AGSSDenseWarehouseShelfGenerator* Generator = NewObject<AGSSDenseWarehouseShelfGenerator>();
	TestNotNull(TEXT("测试生成器创建成功"), Generator);
	if (!Generator)
	{
		return false;
	}

	Generator->GenerationParams.RowTolerance = 25.0f;
	Generator->GenerationParams.LevelHeight = 100.0f;
	TArray<FVector> DirectionLocations;
	for (int32 Row = 0; Row < 20; ++Row)
	{
		for (int32 Column = 0; Column < 24; ++Column)
		{
			DirectionLocations.Add(FVector(Column * 1440.0f, Row * 1070.0f, 0.0f));
		}
	}
	// 少量附件点不应让覆盖主要节点的长排改变方向。
	DirectionLocations.Add(FVector(-3000.0f, 25000.0f, 0.0f));
	DirectionLocations.Add(FVector(37000.0f, 26000.0f, 0.0f));
	EGSS_AGVShelfDirectionMode DirectionMode = EGSS_AGVShelfDirectionMode::Auto;
	TestTrue(TEXT("全点几何 Auto 成功比较 MapX/MapY"), Generator->ResolveDenseGeometryDirectionForTest(
		DirectionLocations,
		FVector::ForwardVector,
		FVector(0.0f, -1.0f, 0.0f),
		DirectionMode));
	TestEqual(TEXT("长排沿 X 时 Auto 选择 MapX"), DirectionMode, EGSS_AGVShelfDirectionMode::MapX);

	TArray<FVector> Locations;
	TArray<int32> Categories;
	TArray<int32> MetadataRows;
	TArray<int32> MetadataColumns;
	const TSet<int32> TrackOnlyColumns = {7, 11, 25, 26, 27};
	for (int32 Row = 0; Row < 3; ++Row)
	{
		for (int32 Column = 0; Column < 30; ++Column)
		{
			Locations.Add(FVector(Column * 1440.0f, Row * 1070.0f, 0.0f));
			const bool bTrackOnly = TrackOnlyColumns.Contains(Column);
			Categories.Add(bTrackOnly ? 1 : 5);
			// category 5 故意提供与几何轴语义不同的 MES；密集模式不得由它压缩其它类别的新列线。
			MetadataRows.Add(bTrackOnly ? 1 : Column + 1);
			MetadataColumns.Add(bTrackOnly ? 1 : Row + 1);
		}
	}

	FText Error;
	const bool bAnalyzed = Generator->AnalyzePointLayoutForTest(
		Locations,
		Categories,
		MetadataRows,
		MetadataColumns,
		FVector::ForwardVector,
		1440.0f,
		Error);
	TestTrue(*FString::Printf(TEXT("密集全点排列分析成功：%s"), *Error.ToString()), bAnalyzed);
	if (!bAnalyzed)
	{
		return false;
	}

	TestEqual(TEXT("三条几何横线生成三排货架"), Generator->AnalysisResult.Rows.Num(), 3);
	for (int32 RowIndex = 0; RowIndex < Generator->AnalysisResult.Rows.Num(); ++RowIndex)
	{
		const FGSS_AGVMapShelfRow& ShelfRow = Generator->AnalysisResult.Rows[RowIndex];
		TestEqual(TEXT("category 1 补出的五条线使每排保留全部 30 列"), ShelfRow.ColumnCount, 30);
		TestEqual(TEXT("每排显式布局包含全部 30 列"), ShelfRow.ColumnLayouts.Num(), 30);
		for (int32 ColumnIndex = 0; ColumnIndex < ShelfRow.ColumnLayouts.Num(); ++ColumnIndex)
		{
			const FSWP_ShelfColumnLayout& Layout = ShelfRow.ColumnLayouts[ColumnIndex];
			TestFalse(TEXT("未映射的轨道点同样生成物理货位"), Layout.bExcluded);
			const FTransform RowTransform(FRotator(0.0f, ShelfRow.WorldYawDegrees, 0.0f), ShelfRow.ActorWorldLocation);
			const FVector SlotWorldLocation = RowTransform.TransformPosition(FVector(Layout.LocalCenter.X, Layout.LocalCenter.Y, 0.0f));
			TestTrue(TEXT("列中心不得侵入相邻列"), FMath::IsNearlyEqual(SlotWorldLocation.X, ColumnIndex * 1440.0f, 1.0f));
			TestTrue(TEXT("列中心不得侵入相邻排"), FMath::IsNearlyEqual(SlotWorldLocation.Y, RowIndex * 1070.0f, 1.0f));
		}
	}

	TArray<FTransform> PreviewTransforms;
	Generator->BuildPreviewWorldTransformsForTest(PreviewTransforms);
	TestEqual(TEXT("手动 MapX 为全部 3x30 物理货位生成预览实例"), PreviewTransforms.Num(), 90);
	for (const FTransform& PreviewTransform : PreviewTransforms)
	{
		TestFalse(TEXT("预览世界变换必须有效"), PreviewTransform.ContainsNaN());
		TestTrue(TEXT("预览长度轴保持世界 X"), FMath::Abs(PreviewTransform.GetRotation().GetForwardVector().X) > 0.99f);
	}

	Generator->SetActorTransform(FTransform(
		FRotator(0.0f, 37.0f, 0.0f),
		FVector(1200.0f, -350.0f, 80.0f),
		FVector(2.0f, 0.5f, 1.25f)));
	TestTrue(TEXT("生成器旋转并非等比缩放后预览组件仍使用单位世界变换"),
		Generator->IsPreviewComponentWorldSpaceIsolatedForTest());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FGSSWarehouseMapShelfWorldAxisAndTitleTest,
	"GS.WarehouseMapGeneration.WorldAxisAndTitle",
	EAutomationTestFlags::ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FGSSWarehouseMapShelfWorldAxisAndTitleTest::RunTest(const FString& Parameters)
{
	const AGSSDenseWarehouseShelfGenerator* Generator = NewObject<AGSSDenseWarehouseShelfGenerator>();
	TestNotNull(TEXT("测试生成器创建成功"), Generator);
	if (!Generator)
	{
		return false;
	}

	const TArray<int32> Categories = {5, 5, 5, 5, 5, 5};
	const TArray<int32> Rows = {1, 1, 1, 2, 2, 2};
	const TArray<int32> Columns = {1, 2, 3, 1, 2, 3};
	FVector WorldShelfAxis = FVector::ZeroVector;
	const bool bResolvedWorldX = Generator->ResolveMetadataWorldShelfAxisForTest(
		{FVector(0.0, 0.0, 0.0), FVector(100.0, 0.0, 0.0), FVector(200.0, 0.0, 0.0),
		 FVector(0.0, 300.0, 0.0), FVector(100.0, 300.0, 0.0), FVector(200.0, 300.0, 0.0)},
		Categories,
		Rows,
		Columns,
		WorldShelfAxis);
	TestTrue(TEXT("可信 MES Column 成功解析世界货架轴"), bResolvedWorldX);
	TestTrue(TEXT("世界货架轴与地图 Forward 对齐时应选择 MapX"),
		FMath::Abs(FVector::DotProduct(WorldShelfAxis, FVector::ForwardVector)) > 0.99f);

	WorldShelfAxis = FVector::ZeroVector;
	const bool bResolvedRotatedWorldAxis = Generator->ResolveMetadataWorldShelfAxisForTest(
		{FVector(0.0, 0.0, 0.0), FVector(0.0, -100.0, 0.0), FVector(0.0, -200.0, 0.0),
		 FVector(300.0, 0.0, 0.0), FVector(300.0, -100.0, 0.0), FVector(300.0, -200.0, 0.0)},
		Categories,
		Rows,
		Columns,
		WorldShelfAxis);
	TestTrue(TEXT("地图旋转后仍成功解析世界货架轴"), bResolvedRotatedWorldAxis);
	TestTrue(TEXT("世界货架轴跟随旋转后的地图 Y 反方向"),
		FMath::Abs(FVector::DotProduct(WorldShelfAxis, FVector(0.0, -1.0, 0.0))) > 0.99f);

	TArray<FVector> ImbalancedLocations;
	TArray<int32> ImbalancedCategories;
	TArray<int32> ImbalancedRows;
	TArray<int32> ImbalancedColumns;
	for (int32 Row = 1; Row <= 2; ++Row)
	{
		for (int32 Column = 1; Column <= 3; ++Column)
		{
			ImbalancedLocations.Add(FVector(Row * 300.0, Column * 100.0, 0.0));
			ImbalancedCategories.Add(5);
			ImbalancedRows.Add(Row);
			ImbalancedColumns.Add(Column);
		}
	}
	for (int32 Column = 1; Column <= 20; ++Column)
	{
		// 异常排包含更多点且沿世界 X；按排等权后不能压过两条正常世界 Y 排。
		ImbalancedLocations.Add(FVector(Column * 100.0, 900.0, 0.0));
		ImbalancedCategories.Add(5);
		ImbalancedRows.Add(3);
		ImbalancedColumns.Add(Column);
	}
	WorldShelfAxis = FVector::ZeroVector;
	const bool bResolvedImbalanced = Generator->ResolveMetadataWorldShelfAxisForTest(
		ImbalancedLocations,
		ImbalancedCategories,
		ImbalancedRows,
		ImbalancedColumns,
		WorldShelfAxis);
	TestTrue(TEXT("节点数量失衡时仍能解析世界货架轴"), bResolvedImbalanced);
	TestTrue(TEXT("异常密集排不压过多数逻辑排"),
		FMath::Abs(FVector::DotProduct(WorldShelfAxis, FVector::RightVector)) > 0.99f);

	ASWP_ShelfByColumnLayout* Shelf = NewObject<ASWP_ShelfByColumnLayout>();
	Shelf->SlotSize = FVector(100.0, 80.0, 100.0);
	Shelf->ColumnCount = 3;
	FSWP_ShelfColumnLayout& LeftLayout = Shelf->ColumnLayouts.AddDefaulted_GetRef();
	LeftLayout.Column = 1;
	LeftLayout.LocalCenter = FVector2D(50.0, -20.0);
	LeftLayout.PhysicalMinX = 0.0f;
	LeftLayout.PhysicalMaxX = 100.0f;
	LeftLayout.bExcluded = true;
	FSWP_ShelfColumnLayout& MiddleLayout = Shelf->ColumnLayouts.AddDefaulted_GetRef();
	MiddleLayout.Column = 2;
	MiddleLayout.LocalCenter = FVector2D(200.0, 0.0);
	MiddleLayout.PhysicalMinX = 125.0f;
	MiddleLayout.PhysicalMaxX = 275.0f;
	FSWP_ShelfColumnLayout& RightLayout = Shelf->ColumnLayouts.AddDefaulted_GetRef();
	RightLayout.Column = 3;
	RightLayout.LocalCenter = FVector2D(350.0, 30.0);
	RightLayout.PhysicalMinX = 300.0f;
	RightLayout.PhysicalMaxX = 400.0f;
	RightLayout.bExcluded = true;
	Shelf->SWPRefresh_Implementation();
	float BoundaryX = 0.0f;
	float CenterY = 0.0f;
	TestTrue(TEXT("排除首列后左标题找到当前层最近显示货位"), Shelf->GetShelfTitleBoundaryForTest(true, BoundaryX, CenterY));
	TestEqual(TEXT("左标题移动到中间货位左侧物理边界"), BoundaryX, 125.0f);
	TestEqual(TEXT("左标题沿用中间显示货位横向偏移"), CenterY, 0.0f);
	TestTrue(TEXT("排除末列后右标题找到当前层最近显示货位"), Shelf->GetShelfTitleBoundaryForTest(false, BoundaryX, CenterY));
	TestEqual(TEXT("右标题移动到中间货位右侧物理边界"), BoundaryX, 275.0f);
	TestEqual(TEXT("右标题沿用中间显示货位横向偏移"), CenterY, 0.0f);

	Shelf->ColumnLayouts[1].bExcluded = true;
	Shelf->SWPRefresh_Implementation();
	TestFalse(TEXT("标题指定层没有显示货位时隐藏左标题"), Shelf->GetShelfTitleBoundaryForTest(true, BoundaryX, CenterY));
	TestFalse(TEXT("标题指定层没有显示货位时隐藏右标题"), Shelf->GetShelfTitleBoundaryForTest(false, BoundaryX, CenterY));
	return true;
}

#endif
