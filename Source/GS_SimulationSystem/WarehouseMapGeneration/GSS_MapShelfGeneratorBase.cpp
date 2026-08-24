#include "GSS_MapShelfGeneratorBase.h"
#include "GSS_AGVMapElevatorActor.h"
#include "GSS_AGVMapPointActorBase.h"

#include "AGVMapActorBase.h"
#include "AGVMapManager.h"
#include "Algo/Reverse.h"
#include "Components/ArrowComponent.h"
#include "Components/BoxComponent.h"
#include "Components/HierarchicalInstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Shelf/SWP_ShelfBase.h"
#include "Shelf/SWP_ShelfByColumnLayout.h"
#include "Shelf/SWP_ShelfBySlotSize.h"
#include "Shelf/SWP_ShelfByTotalSize.h"
#include "Controller/SWP_ShelfController.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
	constexpr float DefaultPreviewCubeSize = 100.0f;

	FVector FlattenDirection(const FVector& InDirection)
	{
		FVector Direction(InDirection.X, InDirection.Y, 0.0f);
		return Direction.GetSafeNormal();
	}

	float NormalizeAxisYaw(float InYaw)
	{
		float Result = FMath::Fmod(InYaw, 180.0f);
		if (Result < 0.0f)
		{
			Result += 180.0f;
		}
		return Result;
	}

	bool TryParsePositiveInt(const FString& Value, int32& OutValue)
	{
		return !Value.IsEmpty() && LexTryParseString(OutValue, *Value) && OutValue > 0;
	}

	void AddUniqueString(TArray<FString>& Values, const FString& Value)
	{
		if (!Value.IsEmpty() && !Values.Contains(Value))
		{
			Values.Add(Value);
		}
	}

	/** 预览和正式生成共用同一套货架 Actor 世界变换，避免两条路径的朝向或原点不一致。 */
	FTransform BuildShelfRowWorldTransform(const FGSS_AGVMapShelfRow& Row, float SlotLength)
	{
		const FRotator Rotation(0.0f, Row.WorldYawDegrees, 0.0f);
		if (!Row.ColumnLayouts.IsEmpty())
		{
			return FTransform(Rotation, Row.ActorWorldLocation);
		}

		const FVector LegacyOrigin = Row.FirstSlotWorldLocation - Rotation.Vector() * SlotLength * 0.5f;
		return FTransform(Rotation, LegacyOrigin);
	}
}

struct AGSSMapShelfGeneratorBase::FSlotMetadata
{
	int32 Row = 0;
	int32 Column = 0;
	int32 Level = 0;
	bool bHasMetadata = false;
};

struct AGSSMapShelfGeneratorBase::FNodeCandidate
{
	int64 NodeCode = 0;
	int32 Category = 0;
	FVector2D MapCoordinate = FVector2D::ZeroVector;
	FVector WorldLocation = FVector::ZeroVector;
	TArray<FSlotMetadata> Slots;
};

struct AGSSMapShelfGeneratorBase::FMetadataTrustContext
{
	TMap<FIntPoint, int32> PairCounts;
	TMap<int32, TSet<int32>> RowsByCategory;
	TMap<int32, TSet<int32>> ColumnsByCategory;
	bool bHasReliableGrid = false;
};

struct AGSSMapShelfGeneratorBase::FDenseAxisScore
{
	float EffectiveCoverage = 0.0f;
	float MedianPointCount = 0.0f;
	float MedianSpan = 0.0f;
	float CompositeScore = 0.0f;
	int32 EffectiveLineCount = 0;
};

AGSSMapShelfGeneratorBase::AGSSMapShelfGeneratorBase()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;
	PrimaryActorTick.bAllowTickOnDedicatedServer = true;

	DefaultSceneRoot = CreateDefaultSubobject<USceneComponent>(TEXT("DefaultSceneRoot"));
	SetRootComponent(DefaultSceneRoot);

	SelectionVolume = CreateDefaultSubobject<UBoxComponent>(TEXT("SelectionVolume"));
	SelectionVolume->SetupAttachment(DefaultSceneRoot);
	SelectionVolume->SetBoxExtent(FVector(1000.0f, 1000.0f, 500.0f));
	SelectionVolume->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	// 运行时也保持体积线框可见，便于现有 UI 或调试流程确认筛选范围。
	SelectionVolume->SetHiddenInGame(false);
	SelectionVolume->SetVisibility(true);
	SelectionVolume->bDrawOnlyIfSelected = false;
	SelectionVolume->ShapeColor = FColor(40, 180, 255, 80);

	PreviewInstances = CreateDefaultSubobject<UHierarchicalInstancedStaticMeshComponent>(TEXT("PreviewInstances"));
	PreviewInstances->SetupAttachment(DefaultSceneRoot);
	PreviewInstances->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	PreviewInstances->SetCanEverAffectNavigation(false);
	PreviewInstances->SetCastShadow(false);
	// 世界实例不继承生成器变换，避免地图旋转叠加非等比缩放后产生剪切和方向畸变。
	PreviewInstances->SetAbsolute(true, true, true);
	PreviewInstances->SetRelativeTransform(FTransform::Identity);
	PreviewInstances->SetVisibility(false);

	StagedPreviewInstances = CreateDefaultSubobject<UHierarchicalInstancedStaticMeshComponent>(TEXT("StagedPreviewInstances"));
	StagedPreviewInstances->SetupAttachment(DefaultSceneRoot);
	StagedPreviewInstances->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	StagedPreviewInstances->SetCanEverAffectNavigation(false);
	StagedPreviewInstances->SetCastShadow(false);
	StagedPreviewInstances->SetAbsolute(true, true, true);
	StagedPreviewInstances->SetRelativeTransform(FTransform::Identity);
	StagedPreviewInstances->SetVisibility(false);

	static ConstructorHelpers::FObjectFinder<UStaticMesh> PreviewCubeFinder(TEXT("/Engine/BasicShapes/Cube.Cube"));
	if (PreviewCubeFinder.Succeeded())
	{
		PreviewInstances->SetStaticMesh(PreviewCubeFinder.Object);
		StagedPreviewInstances->SetStaticMesh(PreviewCubeFinder.Object);
	}
	RefreshPreviewShelfMaterial();

	ShelfController = CreateDefaultSubobject<USWP_ShelfController>(TEXT("ShelfController"));
	GenerationParams.ShelfClass = ASWP_ShelfByColumnLayout::StaticClass();
	// 电梯点默认生成 Cube 电梯；用户可在实例或 Blueprint 中替换映射类。
	GenerationParams.NodeCategoryActorClassMap.Add(4, AGSSAGVMapElevatorActor::StaticClass());
}

void AGSSMapShelfGeneratorBase::BeginPlay()
{
	Super::BeginPlay();
	if (SelectionVolume)
	{
		// 蓝图实例可能覆盖构造默认值，BeginPlay 再次确保运行时可见。
		SelectionVolume->SetHiddenInGame(false);
		SelectionVolume->SetVisibility(true);
		SelectionVolume->bDrawOnlyIfSelected = false;
	}
	SetActorTickEnabled(false);
}

#if WITH_EDITOR
void AGSSMapShelfGeneratorBase::PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent)
{
	Super::PostEditChangeProperty(PropertyChangedEvent);
	RefreshPreviewShelfMaterial();
}
#endif

void AGSSMapShelfGeneratorBase::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (bGenerationActive)
	{
		GenerateNextBatch();
	}
}

void AGSSMapShelfGeneratorBase::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	ClearPreviewInternal();
	DiscardStagedPreview();
	if (GetWorld() && (!GetWorld()->IsEditorWorld() || EndPlayReason == EEndPlayReason::Destroyed))
	{
		ClearGeneratedShelves();
	}

	Super::EndPlay(EndPlayReason);
}

bool AGSSMapShelfGeneratorBase::ShouldTickIfViewportsOnly() const
{
	return true;
}

bool AGSSMapShelfGeneratorBase::ResolveMapManager(AAGVMapManager*& OutManager, FText& OutError) const
{
	OutManager = IsValid(MapManager) ? MapManager.Get() : nullptr;
	if (!OutManager && GetWorld())
	{
		for (TActorIterator<AAGVMapManager> It(GetWorld()); It; ++It)
		{
			OutManager = *It;
			break;
		}
	}

	if (!OutManager)
	{
		OutError = FText::FromString(TEXT("未找到 AGVMapManager，请在生成器上设置地图管理器引用。"));
		return false;
	}

	OutError = FText::GetEmpty();
	return true;
}

bool AGSSMapShelfGeneratorBase::IsWorldPointInsideSelectionVolume(const FVector& WorldPoint) const
{
	if (!SelectionVolume)
	{
		return false;
	}

	const FVector LocalPoint = SelectionVolume->GetComponentTransform().InverseTransformPosition(WorldPoint);
	const FVector Extent = SelectionVolume->GetUnscaledBoxExtent();
	return FMath::Abs(LocalPoint.X) <= Extent.X + KINDA_SMALL_NUMBER
		&& FMath::Abs(LocalPoint.Y) <= Extent.Y + KINDA_SMALL_NUMBER
		&& FMath::Abs(LocalPoint.Z) <= Extent.Z + KINDA_SMALL_NUMBER;
}

void AGSSMapShelfGeneratorBase::AddAnalysisWarning(const FString& Warning)
{
	AddUniqueString(AnalysisResult.Warnings, Warning);
}

AGSSMapShelfGeneratorBase::FMetadataTrustContext AGSSMapShelfGeneratorBase::BuildMetadataTrustContext(
	const TArray<FNodeCandidate>& Candidates) const
{
	FMetadataTrustContext Context;
	for (const FNodeCandidate& Candidate : Candidates)
	{
		const FSlotMetadata* Metadata = Candidate.Slots.FindByPredicate([](const FSlotMetadata& Value)
		{
			return Value.bHasMetadata;
		});
		if (!Metadata)
		{
			continue;
		}

		++Context.PairCounts.FindOrAdd(FIntPoint(Metadata->Row, Metadata->Column));
		Context.RowsByCategory.FindOrAdd(Candidate.Category).Add(Metadata->Row);
		Context.ColumnsByCategory.FindOrAdd(Candidate.Category).Add(Metadata->Column);
	}

	for (const TPair<int32, TSet<int32>>& RowPair : Context.RowsByCategory)
	{
		const TSet<int32>* Columns = Context.ColumnsByCategory.Find(RowPair.Key);
		if (RowPair.Value.Num() > 1 && Columns && Columns->Num() > 1)
		{
			Context.bHasReliableGrid = true;
			break;
		}
	}
	return Context;
}

const AGSSMapShelfGeneratorBase::FSlotMetadata* AGSSMapShelfGeneratorBase::FindTrustedMetadata(
	const FNodeCandidate& Candidate,
	const FMetadataTrustContext& Context) const
{
	const FSlotMetadata* Metadata = Candidate.Slots.FindByPredicate([](const FSlotMetadata& Value)
	{
		return Value.bHasMetadata;
	});
	if (!Metadata)
	{
		return nullptr;
	}

	const TSet<int32>* CategoryRows = Context.RowsByCategory.Find(Candidate.Category);
	const TSet<int32>* CategoryColumns = Context.ColumnsByCategory.Find(Candidate.Category);
	const bool bCategoryFormsGrid = CategoryRows && CategoryRows->Num() > 1
		&& CategoryColumns && CategoryColumns->Num() > 1;
	return bCategoryFormsGrid
		&& Context.PairCounts.FindRef(FIntPoint(Metadata->Row, Metadata->Column)) <= 3
		? Metadata
		: nullptr;
}

bool AGSSMapShelfGeneratorBase::TryResolveMetadataWorldShelfAxis(
	const TArray<FNodeCandidate>& Candidates,
	FVector& OutDirection) const
{
	OutDirection = FVector::ZeroVector;
	const FMetadataTrustContext Context = BuildMetadataTrustContext(Candidates);
	if (!Context.bHasReliableGrid)
	{
		return false;
	}

	// 每条逻辑排只贡献一个轴向证据，避免点数较多的异常排压过其它排。
	TMap<FIntPoint, TArray<FVector>> AxisSamplesByRow;
	for (int32 Index = 0; Index < Candidates.Num(); ++Index)
	{
		const FNodeCandidate& Candidate = Candidates[Index];
		const FSlotMetadata* Metadata = FindTrustedMetadata(Candidate, Context);
		if (!Metadata)
		{
			continue;
		}

		int32 BestColumnDelta = MAX_int32;
		float BestDistanceSquared = TNumericLimits<float>::Max();
		FVector BestDelta = FVector::ZeroVector;
		for (int32 OtherIndex = 0; OtherIndex < Candidates.Num(); ++OtherIndex)
		{
			if (OtherIndex == Index || Candidates[OtherIndex].Category != Candidate.Category)
			{
				continue;
			}

			const FSlotMetadata* OtherMetadata = FindTrustedMetadata(Candidates[OtherIndex], Context);
			if (!OtherMetadata || OtherMetadata->Row != Metadata->Row || OtherMetadata->Column == Metadata->Column)
			{
				continue;
			}

			const int32 ColumnDelta = FMath::Abs(OtherMetadata->Column - Metadata->Column);
			const FVector Delta = Candidates[OtherIndex].WorldLocation - Candidate.WorldLocation;
			const float DistanceSquared = Delta.SizeSquared2D();
			if (DistanceSquared <= KINDA_SMALL_NUMBER
				|| ColumnDelta > BestColumnDelta
				|| (ColumnDelta == BestColumnDelta && DistanceSquared >= BestDistanceSquared))
			{
				continue;
			}

			BestColumnDelta = ColumnDelta;
			BestDistanceSquared = DistanceSquared;
			BestDelta = Delta;
			if (OtherMetadata->Column < Metadata->Column)
			{
				BestDelta *= -1.0f;
			}
		}

		const FVector Axis = FlattenDirection(BestDelta);
		if (!Axis.IsNearlyZero())
		{
			AxisSamplesByRow.FindOrAdd(FIntPoint(Candidate.Category, Metadata->Row)).Add(Axis);
		}
	}

	TArray<FVector> RowAxes;
	for (TPair<FIntPoint, TArray<FVector>>& Pair : AxisSamplesByRow)
	{
		if (Pair.Value.IsEmpty())
		{
			continue;
		}

		// 轴向没有正负区别，使用双角度平均并恢复为一个稳定的单位向量。
		double SumCos = 0.0;
		double SumSin = 0.0;
		for (const FVector& Axis : Pair.Value)
		{
			const double Angle = FMath::Atan2(static_cast<double>(Axis.Y), static_cast<double>(Axis.X));
			SumCos += FMath::Cos(Angle * 2.0);
			SumSin += FMath::Sin(Angle * 2.0);
		}
		const double AxisAngle = FMath::Atan2(SumSin, SumCos) * 0.5;
		const FVector RowAxis(
			static_cast<float>(FMath::Cos(AxisAngle)),
			static_cast<float>(FMath::Sin(AxisAngle)),
			0.0f);
		if (!RowAxis.IsNearlyZero())
		{
			RowAxes.Add(RowAxis);
		}
	}

	if (RowAxes.IsEmpty())
	{
		return false;
	}

	double SumCos = 0.0;
	double SumSin = 0.0;
	for (const FVector& Axis : RowAxes)
	{
		const double Angle = FMath::Atan2(static_cast<double>(Axis.Y), static_cast<double>(Axis.X));
		SumCos += FMath::Cos(Angle * 2.0);
		SumSin += FMath::Sin(Angle * 2.0);
	}
	const double AxisAngle = FMath::Atan2(SumSin, SumCos) * 0.5;
	OutDirection = FVector(
		static_cast<float>(FMath::Cos(AxisAngle)),
		static_cast<float>(FMath::Sin(AxisAngle)),
		0.0f);
	return !OutDirection.IsNearlyZero();
}

bool AGSSMapShelfGeneratorBase::ShouldSwapMetadataAxes(
	const TArray<FNodeCandidate>& Candidates,
	FVector Direction,
	const FMetadataTrustContext& Context) const
{
	Direction = FlattenDirection(Direction);
	if (!Context.bHasReliableGrid || Direction.IsNearlyZero())
	{
		return false;
	}

	struct FAxisEvidence
	{
		double AlignmentSum = 0.0;
		int32 SampleCount = 0;

		void Add(const FVector& Delta, const FVector& AlongDirection)
		{
			const FVector Axis = FlattenDirection(Delta);
			if (!Axis.IsNearlyZero())
			{
				AlignmentSum += FMath::Abs(FVector::DotProduct(Axis, AlongDirection));
				++SampleCount;
			}
		}

		double Average() const
		{
			return SampleCount > 0 ? AlignmentSum / static_cast<double>(SampleCount) : 0.0;
		}
	};

	FAxisEvidence RowAxisEvidence;
	FAxisEvidence ColumnAxisEvidence;
	for (int32 Index = 0; Index < Candidates.Num(); ++Index)
	{
		const FSlotMetadata* Metadata = FindTrustedMetadata(Candidates[Index], Context);
		if (!Metadata)
		{
			continue;
		}

		int32 BestRowIndexDelta = MAX_int32;
		int32 BestColumnIndexDelta = MAX_int32;
		float BestRowDistanceSquared = TNumericLimits<float>::Max();
		float BestColumnDistanceSquared = TNumericLimits<float>::Max();
		FVector BestRowDelta = FVector::ZeroVector;
		FVector BestColumnDelta = FVector::ZeroVector;
		for (int32 OtherIndex = 0; OtherIndex < Candidates.Num(); ++OtherIndex)
		{
			if (OtherIndex == Index || Candidates[OtherIndex].Category != Candidates[Index].Category)
			{
				continue;
			}

			const FSlotMetadata* OtherMetadata = FindTrustedMetadata(Candidates[OtherIndex], Context);
			if (!OtherMetadata)
			{
				continue;
			}

			const FVector Delta = Candidates[OtherIndex].WorldLocation - Candidates[Index].WorldLocation;
			const float DistanceSquared = Delta.SizeSquared2D();
			if (DistanceSquared <= KINDA_SMALL_NUMBER)
			{
				continue;
			}

			if (OtherMetadata->Column == Metadata->Column && OtherMetadata->Row != Metadata->Row)
			{
				const int32 IndexDelta = FMath::Abs(OtherMetadata->Row - Metadata->Row);
				if (IndexDelta < BestRowIndexDelta
					|| (IndexDelta == BestRowIndexDelta && DistanceSquared < BestRowDistanceSquared))
				{
					BestRowIndexDelta = IndexDelta;
					BestRowDistanceSquared = DistanceSquared;
					BestRowDelta = Delta;
				}
			}

			if (OtherMetadata->Row == Metadata->Row && OtherMetadata->Column != Metadata->Column)
			{
				const int32 IndexDelta = FMath::Abs(OtherMetadata->Column - Metadata->Column);
				if (IndexDelta < BestColumnIndexDelta
					|| (IndexDelta == BestColumnIndexDelta && DistanceSquared < BestColumnDistanceSquared))
				{
					BestColumnIndexDelta = IndexDelta;
					BestColumnDistanceSquared = DistanceSquared;
					BestColumnDelta = Delta;
				}
			}
		}

		RowAxisEvidence.Add(BestRowDelta, Direction);
		ColumnAxisEvidence.Add(BestColumnDelta, Direction);
	}

	if (RowAxisEvidence.SampleCount == 0)
	{
		return false;
	}
	if (ColumnAxisEvidence.SampleCount == 0)
	{
		return true;
	}

	// 只有 Row 方向明显更平行时才交换；接近时保留原始语义，避免噪声导致反复翻转。
	return RowAxisEvidence.Average() > ColumnAxisEvidence.Average() + 0.05;
}

bool AGSSMapShelfGeneratorBase::BuildAnalysisForMap(const FMapData& MapData, AAGVMapManager* Manager, FText& OutError)
{
	AnalysisResult = FGSS_AGVMapShelfAnalysisResult();
	AnalysisResult.MapCode = GenerationParams.MapCode;
	const bool bDenseGeometry = UsesDenseGeometryTopology();

	TArray<FNodeCandidate> Candidates;
	Candidates.Reserve(MapData.nodes.Num());

	for (const FMapNode& Node : MapData.nodes)
	{
		if (!Node.enable)
		{
			continue;
		}

		if (!bDenseGeometry
			&& GenerationParams.NodeCategoryFilter.Num() > 0
			&& !GenerationParams.NodeCategoryFilter.Contains(Node.category))
		{
			continue;
		}

		FVector WorldLocation = FVector::ZeroVector;
		FText LocationError;
		if (!Manager->ConvertMapCoordinateToWorldLocation(
			GenerationParams.MapCode,
			Node.x,
			Node.y,
			WorldLocation,
			LocationError))
		{
			AddAnalysisWarning(FString::Printf(TEXT("节点 %lld 无法转换为世界坐标：%s"), Node.code, *LocationError.ToString()));
			continue;
		}

		if (!bDenseGeometry
			&& GenerationParams.bUseVolumeFilter
			&& !IsWorldPointInsideSelectionVolume(WorldLocation))
		{
			continue;
		}

		FNodeCandidate Candidate;
		Candidate.NodeCode = Node.code;
		Candidate.Category = Node.category;
		Candidate.MapCoordinate = FVector2D(static_cast<double>(Node.x), static_cast<double>(Node.y));
		Candidate.WorldLocation = WorldLocation;

		for (const FMapNodeMesNode& MesNode : Node.mesNodes)
		{
			FSlotMetadata Metadata;
			const bool bRowValid = TryParsePositiveInt(MesNode.Row, Metadata.Row);
			const bool bColumnValid = TryParsePositiveInt(MesNode.Column, Metadata.Column);
			const bool bLevelValid = TryParsePositiveInt(MesNode.Level, Metadata.Level);
			Metadata.bHasMetadata = bRowValid && bColumnValid && bLevelValid;
			if (!Metadata.bHasMetadata)
			{
				AddAnalysisWarning(FString::Printf(TEXT("节点 %lld 的 mesNodes 行/列/层信息不完整，将使用推断值。"), Node.code));
			}
			Candidate.Slots.Add(Metadata);
		}

		if (Candidate.Slots.IsEmpty())
		{
			if (!bDenseGeometry && GenerationParams.bRequireMesNode)
			{
				AddAnalysisWarning(FString::Printf(TEXT("节点 %lld 没有 mesNodes，已按参数过滤。"), Node.code));
				continue;
			}

			Candidate.Slots.Add(FSlotMetadata());
			AddAnalysisWarning(FString::Printf(TEXT("节点 %lld 没有 mesNodes，已保留为默认层位。"), Node.code));
		}

		Candidates.Add(MoveTemp(Candidate));
	}

	AnalysisResult.FilteredNodeCount = Candidates.Num();
	for (const FNodeCandidate& Candidate : Candidates)
	{
		AnalysisResult.CandidateSlotCount += Candidate.Slots.Num();
	}

	if (Candidates.IsEmpty())
	{
		OutError = FText::FromString(TEXT("筛选后没有可用于货架分析的地图节点。"));
		return false;
	}

	float DirectionYaw = 0.0f;
	FText DirectionError;
	const FVector Direction = ResolveShelfDirection(Candidates, Manager, DirectionYaw, DirectionError);
	if (Direction.IsNearlyZero())
	{
		OutError = DirectionError.IsEmpty()
			? FText::FromString(TEXT("无法确定货架长度方向。"))
			: DirectionError;
		return false;
	}

	float SlotLength = GenerationParams.SlotLength;
	if (SlotLength <= KINDA_SMALL_NUMBER)
	{
		SlotLength = InferSlotLength(Candidates, Direction);
		if (SlotLength <= KINDA_SMALL_NUMBER)
		{
			SlotLength = 100.0f;
			AddAnalysisWarning(TEXT("候选点不足以推断货位长度，已使用默认值 100。"));
		}
		else
		{
			AddAnalysisWarning(FString::Printf(TEXT("货位长度由点间距推断为 %.2f。"), SlotLength));
		}
	}

	AnalysisResult.InferredSlotLength = SlotLength;
	AnalysisResult.InferredWorldYawDegrees = DirectionYaw;
	if (GenerationParams.ShelfDirectionMode == EGSS_AGVShelfDirectionMode::Auto)
	{
		AddAnalysisWarning(FString::Printf(TEXT("货架方向由点分布推断为 %.2f 度，请确认。"), DirectionYaw));
	}

	if (!BuildShelfRows(Candidates, Direction, SlotLength, OutError))
	{
		return false;
	}
	CustomizeAnalysisResult();

	AnalysisResult.ShelfRowCount = AnalysisResult.Rows.Num();
	AnalysisResult.MappedNodeCount = AnalysisResult.MappedNodes.Num();
	AnalysisResult.bSuccess = AnalysisResult.ShelfRowCount > 0 || AnalysisResult.MappedNodeCount > 0;
	if (!AnalysisResult.bSuccess)
	{
		OutError = FText::FromString(TEXT("没有形成有效的候选货架段或映射节点。"));
		return false;
	}

	OutError = FText::GetEmpty();
	return true;
}

bool AGSSMapShelfGeneratorBase::EvaluateDenseShelfAxis(
	const TArray<FNodeCandidate>& Candidates,
	FVector Direction,
	FDenseAxisScore& OutScore) const
{
	OutScore = FDenseAxisScore();
	Direction = FlattenDirection(Direction);
	if (Candidates.Num() < 2 || Direction.IsNearlyZero())
	{
		return false;
	}

	struct FAxisPoint
	{
		float Along = 0.0f;
		float Across = 0.0f;
	};
	struct FAxisLine
	{
		TArray<float> AlongValues;
		float MeanAcross = 0.0f;
		int32 PointCount = 0;
	};

	const FVector Perpendicular(-Direction.Y, Direction.X, 0.0f);
	const FVector Origin = Candidates[0].WorldLocation;
	TArray<FAxisPoint> Points;
	Points.Reserve(Candidates.Num());
	for (const FNodeCandidate& Candidate : Candidates)
	{
		const FVector Delta = Candidate.WorldLocation - Origin;
		FAxisPoint& Point = Points.AddDefaulted_GetRef();
		Point.Along = static_cast<float>(FVector::DotProduct(Delta, Direction));
		Point.Across = static_cast<float>(FVector::DotProduct(Delta, Perpendicular));
	}
	Points.Sort([](const FAxisPoint& Left, const FAxisPoint& Right)
	{
		return Left.Across < Right.Across;
	});

	const float LineTolerance = FMath::Max(GenerationParams.RowTolerance, 0.1f);
	TArray<FAxisLine> Lines;
	for (const FAxisPoint& Point : Points)
	{
		if (Lines.IsEmpty() || FMath::Abs(Point.Across - Lines.Last().MeanAcross) > LineTolerance)
		{
			FAxisLine& Line = Lines.AddDefaulted_GetRef();
			Line.MeanAcross = Point.Across;
		}

		FAxisLine& Line = Lines.Last();
		Line.MeanAcross = (Line.MeanAcross * Line.PointCount + Point.Across) / static_cast<float>(Line.PointCount + 1);
		++Line.PointCount;
		Line.AlongValues.Add(Point.Along);
	}

	TArray<float> EffectivePointCounts;
	TArray<float> EffectiveSpans;
	int32 CoveredPointCount = 0;
	const float CoincidentTolerance = FMath::Max(1.0f, FMath::Min(LineTolerance, 10.0f));
	for (FAxisLine& Line : Lines)
	{
		Line.AlongValues.Sort();
		TArray<float> UniqueAlong;
		for (const float Along : Line.AlongValues)
		{
			if (UniqueAlong.IsEmpty() || FMath::Abs(Along - UniqueAlong.Last()) > CoincidentTolerance)
			{
				UniqueAlong.Add(Along);
			}
		}
		if (UniqueAlong.Num() < 2)
		{
			continue;
		}

		CoveredPointCount += Line.PointCount;
		EffectivePointCounts.Add(static_cast<float>(UniqueAlong.Num()));
		EffectiveSpans.Add(UniqueAlong.Last() - UniqueAlong[0]);
	}

	if (EffectivePointCounts.IsEmpty())
	{
		return false;
	}
	EffectivePointCounts.Sort();
	EffectiveSpans.Sort();
	OutScore.EffectiveLineCount = EffectivePointCounts.Num();
	OutScore.EffectiveCoverage = static_cast<float>(CoveredPointCount) / static_cast<float>(Candidates.Num());
	OutScore.MedianPointCount = EffectivePointCounts[EffectivePointCounts.Num() / 2];
	OutScore.MedianSpan = EffectiveSpans[EffectiveSpans.Num() / 2];
	// 覆盖率与典型排点数相乘，避免少量单点附件线或高覆盖短交叉线单独决定方向。
	OutScore.CompositeScore = OutScore.EffectiveCoverage * OutScore.MedianPointCount;
	return true;
}

FVector AGSSMapShelfGeneratorBase::ResolveShelfDirection(
	const TArray<FNodeCandidate>& Candidates,
	AAGVMapManager* Manager,
	float& OutYaw,
	FText& OutError)
{
	FVector Direction = FVector::ZeroVector;
	auto ResolveMapActorDirection = [this, Manager, &OutError](EGSS_AGVShelfDirectionMode DirectionMode, FVector& OutDirection) -> bool
	{
		bool bMapActorSuccess = false;
		FText MapActorError;
		AGVMapActorBase* MapActor = Manager->GetGeneratedMapActorByCode(GenerationParams.MapCode, bMapActorSuccess, MapActorError);
		if (!bMapActorSuccess || !MapActor)
		{
			OutError = MapActorError.IsEmpty() ? FText::FromString(TEXT("选定地图尚未生成地图 Actor。")) : MapActorError;
			return false;
		}

		if (DirectionMode == EGSS_AGVShelfDirectionMode::MapX)
		{
			// MapX 对应地图 Actor 本地 X 正方向，地图旋转后货架同步旋转。
			OutDirection = MapActor->GetActorForwardVector();
		}
		else
		{
			// 地图 JSON 与 UE5 坐标系手性不同，MapY 使用地图 Actor 本地 Y 的反方向。
			OutDirection = MapActor->GetActorRightVector() * -1.0f;
		}
		return true;
	};

	if (GenerationParams.ShelfDirectionMode == EGSS_AGVShelfDirectionMode::CustomYaw)
	{
		Direction = FRotator(0.0f, GenerationParams.CustomYawDegrees, 0.0f).Vector();
	}
	else if (GenerationParams.ShelfDirectionMode == EGSS_AGVShelfDirectionMode::MapX
		|| GenerationParams.ShelfDirectionMode == EGSS_AGVShelfDirectionMode::MapY)
	{
		if (!ResolveMapActorDirection(GenerationParams.ShelfDirectionMode, Direction))
		{
			return FVector::ZeroVector;
		}
	}
	else
	{
		if (UsesDenseGeometryTopology())
		{
			bool bMapActorSuccess = false;
			FText MapActorError;
			AGVMapActorBase* MapActor = Manager->GetGeneratedMapActorByCode(GenerationParams.MapCode, bMapActorSuccess, MapActorError);
			if (!bMapActorSuccess || !MapActor)
			{
				OutError = MapActorError.IsEmpty() ? FText::FromString(TEXT("选定地图尚未生成地图 Actor。")) : MapActorError;
				return FVector::ZeroVector;
			}

			const FVector MapXDirection = FlattenDirection(MapActor->GetActorForwardVector());
			const FVector MapYDirection = FlattenDirection(MapActor->GetActorRightVector() * -1.0f);
			FDenseAxisScore MapXScore;
			FDenseAxisScore MapYScore;
			const bool bHasMapXScore = EvaluateDenseShelfAxis(Candidates, MapXDirection, MapXScore);
			const bool bHasMapYScore = EvaluateDenseShelfAxis(Candidates, MapYDirection, MapYScore);
			if (bHasMapXScore || bHasMapYScore)
			{
				bool bSelectMapX = bHasMapXScore && !bHasMapYScore;
				if (bHasMapXScore && bHasMapYScore)
				{
					const float ScoreScale = FMath::Max3(MapXScore.CompositeScore, MapYScore.CompositeScore, 1.0f);
					if (FMath::Abs(MapXScore.CompositeScore - MapYScore.CompositeScore) > ScoreScale * 0.05f)
					{
						bSelectMapX = MapXScore.CompositeScore > MapYScore.CompositeScore;
					}
					else if (!FMath::IsNearlyEqual(MapXScore.MedianSpan, MapYScore.MedianSpan, 1.0f))
					{
						bSelectMapX = MapXScore.MedianSpan > MapYScore.MedianSpan;
					}
					else
					{
						bSelectMapX = MapXScore.EffectiveCoverage >= MapYScore.EffectiveCoverage;
					}
				}
				Direction = bSelectMapX ? MapXDirection : MapYDirection;
				AddAnalysisWarning(FString::Printf(
					TEXT("密集库 Auto 使用全部启用节点选择 %s：MapX 评分 %.2f/覆盖 %.3f/中位点 %.0f，MapY 评分 %.2f/覆盖 %.3f/中位点 %.0f。"),
					bSelectMapX ? TEXT("MapX") : TEXT("MapY"),
					MapXScore.CompositeScore,
					MapXScore.EffectiveCoverage,
					MapXScore.MedianPointCount,
					MapYScore.CompositeScore,
					MapYScore.EffectiveCoverage,
					MapYScore.MedianPointCount));
			}
		}
		else
		{
			// 自定义区域模式仍可用可信 MES Column 的世界方向辅助选择长度轴。
			FVector MetadataWorldAxis = FVector::ZeroVector;
			if (TryResolveMetadataWorldShelfAxis(Candidates, MetadataWorldAxis))
			{
				bool bMapActorSuccess = false;
				FText MapActorError;
				AGVMapActorBase* MapActor = Manager->GetGeneratedMapActorByCode(GenerationParams.MapCode, bMapActorSuccess, MapActorError);
				if (!bMapActorSuccess || !MapActor)
				{
					OutError = MapActorError.IsEmpty() ? FText::FromString(TEXT("选定地图尚未生成地图 Actor。")) : MapActorError;
					return FVector::ZeroVector;
				}

				const FVector MapXDirection = FlattenDirection(MapActor->GetActorForwardVector());
				const FVector MapYDirection = FlattenDirection(MapActor->GetActorRightVector() * -1.0f);
				const float MapXAlignment = FMath::Abs(FVector::DotProduct(MetadataWorldAxis, MapXDirection));
				const float MapYAlignment = FMath::Abs(FVector::DotProduct(MetadataWorldAxis, MapYDirection));
				if (FMath::Abs(MapXAlignment - MapYAlignment) > 0.05f)
				{
					Direction = MapXAlignment > MapYAlignment ? MapXDirection : MapYDirection;
				}
			}
		}

		// 明确模式无法选轴时，使用现有元数据或最近邻方向投票作为回退。
		const FMetadataTrustContext MetadataContext = UsesDenseGeometryTopology()
			? FMetadataTrustContext()
			: BuildMetadataTrustContext(Candidates);

		if (Direction.IsNearlyZero() && MetadataContext.bHasReliableGrid)
		{
			double SumCos = 0.0;
			double SumSin = 0.0;
			int32 DirectionSampleCount = 0;
			for (int32 Index = 0; Index < Candidates.Num(); ++Index)
			{
				const FSlotMetadata* LeftMetadata = FindTrustedMetadata(Candidates[Index], MetadataContext);
				if (!LeftMetadata)
				{
					continue;
				}

				float BestColumnDelta = TNumericLimits<float>::Max();
				FVector BestDelta = FVector::ZeroVector;
				int32 BestSignedColumnDelta = 0;
				for (int32 OtherIndex = 0; OtherIndex < Candidates.Num(); ++OtherIndex)
				{
					if (OtherIndex == Index)
					{
						continue;
					}
					const FSlotMetadata* RightMetadata = FindTrustedMetadata(Candidates[OtherIndex], MetadataContext);
					if (!RightMetadata || RightMetadata->Row != LeftMetadata->Row || RightMetadata->Column == LeftMetadata->Column
						)
					{
						continue;
					}

					const int32 SignedColumnDelta = RightMetadata->Column - LeftMetadata->Column;
					const float ColumnDelta = FMath::Abs(static_cast<float>(SignedColumnDelta));
					if (ColumnDelta < BestColumnDelta)
					{
						BestColumnDelta = ColumnDelta;
						BestSignedColumnDelta = SignedColumnDelta;
						BestDelta = Candidates[OtherIndex].WorldLocation - Candidates[Index].WorldLocation;
					}
				}

				if (!BestDelta.IsNearlyZero())
				{
					if (BestSignedColumnDelta < 0)
					{
						BestDelta *= -1.0f;
					}
					const double Angle = FMath::Atan2(BestDelta.Y, BestDelta.X);
					SumCos += FMath::Cos(Angle * 2.0);
					SumSin += FMath::Sin(Angle * 2.0);
					++DirectionSampleCount;
				}
			}

			if (DirectionSampleCount >= 3)
			{
				double AxisAngle = FMath::Atan2(SumSin, SumCos) * 0.5;
				Direction = FVector(FMath::Cos(AxisAngle), FMath::Sin(AxisAngle), 0.0f);
			}
		}

		// 全图元数据退化为默认值时，再使用最近邻方向直方图。
		TArray<float> Angles;
		if (Direction.IsNearlyZero())
		{
			Angles.Reserve(Candidates.Num());
			for (int32 Index = 0; Index < Candidates.Num(); ++Index)
			{
				float BestDistanceSquared = TNumericLimits<float>::Max();
				FVector BestDelta = FVector::ZeroVector;
				for (int32 OtherIndex = 0; OtherIndex < Candidates.Num(); ++OtherIndex)
				{
					if (Index == OtherIndex)
					{
						continue;
					}

					const FVector Delta = Candidates[OtherIndex].WorldLocation - Candidates[Index].WorldLocation;
					const float DistanceSquared = FVector::DistSquared2D(Delta, FVector::ZeroVector);
					if (DistanceSquared > KINDA_SMALL_NUMBER && DistanceSquared < BestDistanceSquared)
					{
						BestDistanceSquared = DistanceSquared;
						BestDelta = Delta;
					}
				}

				if (!BestDelta.IsNearlyZero())
				{
					const float Angle = NormalizeAxisYaw(FMath::RadiansToDegrees(FMath::Atan2(BestDelta.Y, BestDelta.X)));
					Angles.Add(Angle);
				}
			}

			if (!Angles.IsEmpty())
			{
				constexpr int32 BinCount = 36;
				TArray<int32> Histogram;
				Histogram.Init(0, BinCount);
				for (const float Angle : Angles)
				{
					const int32 Bin = FMath::Clamp(FMath::FloorToInt(Angle / 5.0f), 0, BinCount - 1);
					++Histogram[Bin];
				}

				int32 BestBin = 0;
				for (int32 Bin = 1; Bin < Histogram.Num(); ++Bin)
				{
					if (Histogram[Bin] > Histogram[BestBin])
					{
						BestBin = Bin;
					}
				}
				Direction = FRotator(0.0f, BestBin * 5.0f + 2.5f, 0.0f).Vector();
			}
		}
	}

	Direction = FlattenDirection(Direction);
	if (Direction.IsNearlyZero())
	{
		OutError = FText::FromString(TEXT("货架方向向量为空。"));
		return FVector::ZeroVector;
	}

	OutYaw = FMath::RadiansToDegrees(FMath::Atan2(Direction.Y, Direction.X));
	OutError = FText::GetEmpty();
	return Direction;
}

float AGSSMapShelfGeneratorBase::InferSlotLength(const TArray<FNodeCandidate>& Candidates, FVector Direction) const
{
	const FMetadataTrustContext MetadataContext = UsesDenseGeometryTopology()
		? FMetadataTrustContext()
		: BuildMetadataTrustContext(Candidates);
	const bool bSwapMetadataAxes = !UsesDenseGeometryTopology()
		&& ShouldSwapMetadataAxes(Candidates, Direction, MetadataContext);

	TArray<float> MetadataDistances;
	if (MetadataContext.bHasReliableGrid)
	{
		for (int32 Index = 0; Index < Candidates.Num(); ++Index)
		{
			const FSlotMetadata* Left = FindTrustedMetadata(Candidates[Index], MetadataContext);
			if (!Left)
			{
				continue;
			}

			const int32 LeftRow = bSwapMetadataAxes ? Left->Column : Left->Row;
			const int32 LeftColumn = bSwapMetadataAxes ? Left->Row : Left->Column;
			float BestDistance = TNumericLimits<float>::Max();
			for (int32 OtherIndex = 0; OtherIndex < Candidates.Num(); ++OtherIndex)
			{
				if (OtherIndex == Index)
				{
					continue;
				}
				const FSlotMetadata* Right = FindTrustedMetadata(Candidates[OtherIndex], MetadataContext);
				if (!Right)
				{
					continue;
				}
				const int32 RightRow = bSwapMetadataAxes ? Right->Column : Right->Row;
				const int32 RightColumn = bSwapMetadataAxes ? Right->Row : Right->Column;
				if (RightRow != LeftRow || RightColumn == LeftColumn)
				{
					continue;
				}

				const float ColumnDelta = FMath::Abs(static_cast<float>(RightColumn - LeftColumn));
				const float AlongDistance = FMath::Abs(FVector::DotProduct(
					Candidates[OtherIndex].WorldLocation - Candidates[Index].WorldLocation,
					Direction));
				if (ColumnDelta > 0.0f && AlongDistance > KINDA_SMALL_NUMBER)
				{
					BestDistance = FMath::Min(BestDistance, AlongDistance / ColumnDelta);
				}
			}
			if (BestDistance < TNumericLimits<float>::Max())
			{
				MetadataDistances.Add(BestDistance);
			}
		}
	}

	if (MetadataDistances.Num() >= 3)
	{
		MetadataDistances.Sort();
		return MetadataDistances[MetadataDistances.Num() / 2];
	}

	const FVector Perpendicular(-Direction.Y, Direction.X, 0.0f);
	TArray<float> Distances;
	for (int32 Index = 0; Index < Candidates.Num(); ++Index)
	{
		float BestAlongDistance = TNumericLimits<float>::Max();
		const FVector& Current = Candidates[Index].WorldLocation;
		for (int32 OtherIndex = 0; OtherIndex < Candidates.Num(); ++OtherIndex)
		{
			if (Index == OtherIndex)
			{
				continue;
			}

			const FVector Delta = Candidates[OtherIndex].WorldLocation - Current;
			const float AcrossDistance = FMath::Abs(FVector::DotProduct(Delta, Perpendicular));
			const float AlongDistance = FMath::Abs(FVector::DotProduct(Delta, Direction));
			if (AcrossDistance <= FMath::Max(GenerationParams.RowTolerance * 2.0f, 1.0f)
				&& AlongDistance > KINDA_SMALL_NUMBER)
			{
				BestAlongDistance = FMath::Min(BestAlongDistance, AlongDistance);
			}
		}

		if (BestAlongDistance < TNumericLimits<float>::Max())
		{
			Distances.Add(BestAlongDistance);
		}
	}

	if (Distances.IsEmpty())
	{
		return 0.0f;
	}

	Distances.Sort();
	return Distances[Distances.Num() / 2];
}

bool AGSSMapShelfGeneratorBase::BuildShelfRows(
	const TArray<FNodeCandidate>& Candidates,
	FVector Direction,
	float SlotLength,
	FText& OutError)
{
	struct FProjectedPoint
	{
		int32 CandidateIndex = INDEX_NONE;
		float Along = 0.0f;
		float Across = 0.0f;
		int32 MetadataRow = 0;
		int32 MetadataColumn = 0;
		bool bTrustedMetadata = false;
		int32 LogicalColumn = 0;
	};
	struct FPhysicalSegment
	{
		TArray<FProjectedPoint> Points;
		float MeanAcross = 0.0f;
		float MinAlong = 0.0f;
		float MaxAlong = 0.0f;
		int32 MetadataRow = 0;
	};
	struct FLogicalRow
	{
		TArray<int32> SegmentIndices;
		int32 MetadataRow = 0;
		float SortAcross = 0.0f;
	};

	const FVector Perpendicular(-Direction.Y, Direction.X, 0.0f);
	const FVector Origin = Candidates[0].WorldLocation;
	const bool bDenseGeometry = UsesDenseGeometryTopology();
	// 密集库的 MES 常由某个 category 独占，不能让它覆盖轨道等其它类型形成的几何排列线。
	const FMetadataTrustContext MetadataContext = bDenseGeometry
		? FMetadataTrustContext()
		: BuildMetadataTrustContext(Candidates);
	const bool bSwapMetadataAxes = !bDenseGeometry
		&& ShouldSwapMetadataAxes(Candidates, Direction, MetadataContext);
	if (bSwapMetadataAxes)
	{
		AddAnalysisWarning(TEXT("MES Row 方向更贴近当前货架长度轴，已自动交换 Row/Column 的排列含义。"));
	}

	TArray<FProjectedPoint> Projected;
	Projected.Reserve(Candidates.Num());
	for (int32 Index = 0; Index < Candidates.Num(); ++Index)
	{
		const FVector Delta = Candidates[Index].WorldLocation - Origin;
		FProjectedPoint Point;
		Point.CandidateIndex = Index;
		Point.Along = static_cast<float>(FVector::DotProduct(Delta, Direction));
		Point.Across = static_cast<float>(FVector::DotProduct(Delta, Perpendicular));
		if (const FSlotMetadata* Metadata = FindTrustedMetadata(Candidates[Index], MetadataContext))
		{
			Point.MetadataRow = bSwapMetadataAxes ? Metadata->Column : Metadata->Row;
			Point.MetadataColumn = bSwapMetadataAxes ? Metadata->Row : Metadata->Column;
			Point.bTrustedMetadata = true;
		}
		Projected.Add(Point);
	}

	Projected.Sort([](const FProjectedPoint& Left, const FProjectedPoint& Right)
	{
		return Left.Across < Right.Across;
	});
	if (bDenseGeometry)
	{
		AddAnalysisWarning(TEXT("密集库已使用全部启用节点建立几何排和全局列索引；节点类别与 MES 完整性不参与拓扑筛选。"));
	}

	// 第一次聚类只识别几何直线；同一条直线上仍可能混有多个错位逻辑排的端点。
	TArray<FPhysicalSegment> PhysicalLines;
	for (const FProjectedPoint& Point : Projected)
	{
		if (PhysicalLines.IsEmpty())
		{
			FPhysicalSegment& Line = PhysicalLines.AddDefaulted_GetRef();
			Line.Points.Add(Point);
			Line.MeanAcross = Point.Across;
			continue;
		}

		FPhysicalSegment& LastLine = PhysicalLines.Last();
		if (FMath::Abs(Point.Across - LastLine.MeanAcross) <= FMath::Max(GenerationParams.RowTolerance, 0.1f))
		{
			const int32 PreviousCount = LastLine.Points.Num();
			LastLine.Points.Add(Point);
			LastLine.MeanAcross = (LastLine.MeanAcross * PreviousCount + Point.Across) / LastLine.Points.Num();
		}
		else
		{
			FPhysicalSegment& Line = PhysicalLines.AddDefaulted_GetRef();
			Line.Points.Add(Point);
			Line.MeanAcross = Point.Across;
		}
	}

	TArray<FPhysicalSegment> Segments;
	if (MetadataContext.bHasReliableGrid)
	{
		// 可信 MES 排直接作为逻辑排边界，避免 RowTolerance 把相邻排合并后再错误吸附。
		TMap<int32, int32> RowToSegmentIndex;
		for (const FProjectedPoint& Point : Projected)
		{
			int32 TargetRow = Point.bTrustedMetadata ? Point.MetadataRow : 0;
			if (TargetRow <= 0)
			{
				float BestAcrossDistance = TNumericLimits<float>::Max();
				float BestAlongDistance = TNumericLimits<float>::Max();
				for (const FProjectedPoint& Anchor : Projected)
				{
					if (!Anchor.bTrustedMetadata)
					{
						continue;
					}
					const float AcrossDistance = FMath::Abs(Point.Across - Anchor.Across);
					const float AlongDistance = FMath::Abs(Point.Along - Anchor.Along);
					if (AcrossDistance < BestAcrossDistance
						|| (FMath::IsNearlyEqual(AcrossDistance, BestAcrossDistance) && AlongDistance < BestAlongDistance))
					{
						BestAcrossDistance = AcrossDistance;
						BestAlongDistance = AlongDistance;
						TargetRow = Anchor.MetadataRow;
					}
				}
			}

			if (TargetRow <= 0)
			{
				continue;
			}
			int32* SegmentIndex = RowToSegmentIndex.Find(TargetRow);
			if (!SegmentIndex)
			{
				FPhysicalSegment& Segment = Segments.AddDefaulted_GetRef();
				Segment.MetadataRow = TargetRow;
				RowToSegmentIndex.Add(TargetRow, Segments.Num() - 1);
				SegmentIndex = RowToSegmentIndex.Find(TargetRow);
			}
			Segments[*SegmentIndex].Points.Add(Point);
		}

		for (FPhysicalSegment& Segment : Segments)
		{
			Segment.Points.Sort([](const FProjectedPoint& Left, const FProjectedPoint& Right)
			{
				return Left.Along < Right.Along;
			});
			if (!Segment.Points.IsEmpty())
			{
				float AcrossSum = 0.0f;
				for (const FProjectedPoint& Point : Segment.Points)
				{
					AcrossSum += Point.Across;
				}
				Segment.MeanAcross = AcrossSum / Segment.Points.Num();
				Segment.MinAlong = Segment.Points[0].Along;
				Segment.MaxAlong = Segment.Points.Last().Along;
			}
		}
		AddAnalysisWarning(TEXT("已按可信 MES 排直接归组；无完整元数据点按横向最近排归入，避免相邻排互相侵占。"));
	}
	else
	{
		for (FPhysicalSegment& Line : PhysicalLines)
		{
			Line.Points.Sort([](const FProjectedPoint& Left, const FProjectedPoint& Right)
			{
				return Left.Along < Right.Along;
			});

			TArray<const FProjectedPoint*> TrustedAnchors;
			TSet<int32> TrustedRows;
			for (const FProjectedPoint& Point : Line.Points)
			{
				if (Point.bTrustedMetadata)
				{
					TrustedAnchors.Add(&Point);
					TrustedRows.Add(Point.MetadataRow);
				}
			}

			if (TrustedRows.Num() <= 1)
			{
				FPhysicalSegment& Segment = Segments.AddDefaulted_GetRef();
				Segment.Points = MoveTemp(Line.Points);
				Segment.MeanAcross = Line.MeanAcross;
				Segment.MinAlong = Segment.Points[0].Along;
				Segment.MaxAlong = Segment.Points.Last().Along;
				Segment.MetadataRow = TrustedRows.Num() == 1 ? *TrustedRows.CreateConstIterator() : 0;
				continue;
			}

			// 非标准网格可能让多个逻辑排的短段落在同一条直线上。可信点保留自己的排，
			// 默认 1/1/1 的轨道、电梯等点归入长度方向上最近的可信排锚点。
			TMap<int32, int32> RowToSegmentIndex;
			for (const FProjectedPoint& Point : Line.Points)
			{
				int32 TargetRow = Point.bTrustedMetadata ? Point.MetadataRow : 0;
				if (TargetRow <= 0)
				{
					float BestDistance = TNumericLimits<float>::Max();
					for (const FProjectedPoint* Anchor : TrustedAnchors)
					{
						const float Distance = FMath::Abs(Point.Along - Anchor->Along);
						if (Distance < BestDistance)
						{
							BestDistance = Distance;
							TargetRow = Anchor->MetadataRow;
						}
					}
				}

				int32* SegmentIndex = RowToSegmentIndex.Find(TargetRow);
				if (!SegmentIndex)
				{
					FPhysicalSegment& Segment = Segments.AddDefaulted_GetRef();
					Segment.MetadataRow = TargetRow;
					Segment.MeanAcross = Line.MeanAcross;
					const int32 NewIndex = Segments.Num() - 1;
					RowToSegmentIndex.Add(TargetRow, NewIndex);
					SegmentIndex = RowToSegmentIndex.Find(TargetRow);
				}
				Segments[*SegmentIndex].Points.Add(Point);
			}

			for (const TPair<int32, int32>& Pair : RowToSegmentIndex)
			{
				FPhysicalSegment& Segment = Segments[Pair.Value];
				Segment.MinAlong = Segment.Points[0].Along;
				Segment.MaxAlong = Segment.Points.Last().Along;
			}
			AddAnalysisWarning(TEXT("同一物理直线包含多个逻辑排，已按可信排锚点拆分并将默认元数据点归入最近排。"));
		}
	}

	TArray<FLogicalRow> LogicalRows;
	TMap<int32, int32> MetadataRowToLogicalIndex;
	TArray<int32> UnassignedSegmentIndices;
	// 只有存在有效映射类的节点才是映射点；未配置或空类必须继续生成普通货架。
	auto IsMappedCandidate = [this, &Candidates](const FProjectedPoint& Point) -> bool
	{
		if (!Candidates.IsValidIndex(Point.CandidateIndex))
		{
			return false;
		}
		const TSubclassOf<AGSSAGVMapPointActorBase>* MappedClass =
			GenerationParams.NodeCategoryActorClassMap.Find(Candidates[Point.CandidateIndex].Category);
		return MappedClass && *MappedClass;
	};
	for (int32 SegmentIndex = 0; SegmentIndex < Segments.Num(); ++SegmentIndex)
	{
		const FPhysicalSegment& Segment = Segments[SegmentIndex];
		if (Segment.MetadataRow > 0)
		{
			int32* ExistingIndex = MetadataRowToLogicalIndex.Find(Segment.MetadataRow);
			if (!ExistingIndex)
			{
				FLogicalRow& LogicalRow = LogicalRows.AddDefaulted_GetRef();
				LogicalRow.MetadataRow = Segment.MetadataRow;
				LogicalRow.SegmentIndices.Add(SegmentIndex);
				MetadataRowToLogicalIndex.Add(Segment.MetadataRow, LogicalRows.Num() - 1);
			}
			else
			{
				LogicalRows[*ExistingIndex].SegmentIndices.Add(SegmentIndex);
			}
		}
		else
		{
			UnassignedSegmentIndices.Add(SegmentIndex);
		}
	}

	UnassignedSegmentIndices.Sort([&Segments](int32 Left, int32 Right)
	{
		return Segments[Left].MinAlong < Segments[Right].MinAlong;
	});
	const float JoinGap = GenerationParams.ColumnGapTolerance > KINDA_SMALL_NUMBER
		? GenerationParams.ColumnGapTolerance
		: SlotLength * 3.5f;
	const float MaxOffset = FMath::Max(GenerationParams.RowTolerance * 8.0f, GenerationParams.ShelfDepth * 2.0f);
	for (const int32 SegmentIndex : UnassignedSegmentIndices)
	{
		const FPhysicalSegment& Segment = Segments[SegmentIndex];
		const bool bMappedOnlySegment = !Segment.Points.IsEmpty()
			&& !Segment.Points.ContainsByPredicate([&IsMappedCandidate](const FProjectedPoint& Point)
			{
				return !IsMappedCandidate(Point);
			});
		if (bMappedOnlySegment)
		{
			// 映射点独占线必须先保持独立，归属只由后续逻辑排顺序决定，不能在此按距离吸附。
			FLogicalRow& LogicalRow = LogicalRows.AddDefaulted_GetRef();
			LogicalRow.SegmentIndices.Add(SegmentIndex);
			continue;
		}
		int32 BestLogicalIndex = INDEX_NONE;
		float BestJoinScore = TNumericLimits<float>::Max();
		for (int32 LogicalIndex = 0; LogicalIndex < LogicalRows.Num(); ++LogicalIndex)
		{
			const FLogicalRow& LogicalRow = LogicalRows[LogicalIndex];
			bool bLogicalRowHasShelfPoint = false;
			for (const int32 ExistingSegmentIndex : LogicalRow.SegmentIndices)
			{
				bLogicalRowHasShelfPoint |= Segments[ExistingSegmentIndex].Points.ContainsByPredicate(
					[&IsMappedCandidate](const FProjectedPoint& Point)
					{
						return !IsMappedCandidate(Point);
					});
			}
			if (!bLogicalRowHasShelfPoint)
			{
				continue;
			}
			float LastAlong = -TNumericLimits<float>::Max();
			float LastAcross = 0.0f;
			for (const int32 ExistingSegmentIndex : LogicalRow.SegmentIndices)
			{
				const FPhysicalSegment& ExistingSegment = Segments[ExistingSegmentIndex];
				if (ExistingSegment.MaxAlong > LastAlong)
				{
					LastAlong = ExistingSegment.MaxAlong;
					LastAcross = ExistingSegment.MeanAcross;
				}
			}

			const float AlongGap = Segment.MinAlong - LastAlong;
			const float AcrossGap = FMath::Abs(Segment.MeanAcross - LastAcross);
			if (AlongGap >= -GenerationParams.RowTolerance && AlongGap <= JoinGap && AcrossGap <= MaxOffset)
			{
				const float Score = FMath::Max(0.0f, AlongGap) + AcrossGap;
				if (Score < BestJoinScore)
				{
					BestJoinScore = Score;
					BestLogicalIndex = LogicalIndex;
				}
			}
		}

		if (BestLogicalIndex == INDEX_NONE)
		{
			FLogicalRow& LogicalRow = LogicalRows.AddDefaulted_GetRef();
			LogicalRow.SegmentIndices.Add(SegmentIndex);
		}
		else
		{
			LogicalRows[BestLogicalIndex].SegmentIndices.Add(SegmentIndex);
		}
	}

	for (FLogicalRow& LogicalRow : LogicalRows)
	{
		double AcrossSum = 0.0;
		int32 PointCount = 0;
		for (const int32 SegmentIndex : LogicalRow.SegmentIndices)
		{
			AcrossSum += static_cast<double>(Segments[SegmentIndex].MeanAcross) * Segments[SegmentIndex].Points.Num();
			PointCount += Segments[SegmentIndex].Points.Num();
		}
		LogicalRow.SortAcross = PointCount > 0 ? static_cast<float>(AcrossSum / PointCount) : 0.0f;
	}
	LogicalRows.Sort([](const FLogicalRow& Left, const FLogicalRow& Right)
	{
		return Left.SortAcross < Right.SortAcross;
	});
	if (GenerationParams.RowSortDirection == EGSS_AGVShelfIndexSortDirection::Reverse)
	{
		Algo::Reverse(LogicalRows);
	}

	// 映射点独占的物理线不通过距离寻找所属排，而是按当前编号方向挂到下一条实体货架线。
	// 如果后面没有实体线，则保留为尾部全剔除逻辑排，确保它仍拥有唯一排号和 Safe 查询入口。
	TArray<FLogicalRow> MergedLogicalRows;
	TArray<int32> PendingMappedOnlySegments;
	for (FLogicalRow& LogicalRow : LogicalRows)
	{
		bool bHasPhysicalShelfPoint = false;
		for (const int32 SegmentIndex : LogicalRow.SegmentIndices)
		{
			for (const FProjectedPoint& Point : Segments[SegmentIndex].Points)
			{
				if (!IsMappedCandidate(Point))
				{
					bHasPhysicalShelfPoint = true;
					break;
				}
			}
			if (bHasPhysicalShelfPoint)
			{
				break;
			}
		}

		if (!bHasPhysicalShelfPoint)
		{
			PendingMappedOnlySegments.Append(LogicalRow.SegmentIndices);
			continue;
		}

		if (!PendingMappedOnlySegments.IsEmpty())
		{
			LogicalRow.SegmentIndices.Insert(PendingMappedOnlySegments, 0);
			PendingMappedOnlySegments.Reset();
		}
		MergedLogicalRows.Add(MoveTemp(LogicalRow));
	}

	if (!PendingMappedOnlySegments.IsEmpty())
	{
		FLogicalRow& TailRow = MergedLogicalRows.AddDefaulted_GetRef();
		TailRow.SegmentIndices = MoveTemp(PendingMappedOnlySegments);
		TailRow.MetadataRow = Segments[TailRow.SegmentIndices[0]].MetadataRow;
		AddAnalysisWarning(TEXT("末尾没有实体货架线，映射点独占线已生成全列剔除逻辑排并独占排号。"));
	}
	LogicalRows = MoveTemp(MergedLogicalRows);

	const float SafeSlotLength = FMath::Max(SlotLength, 1.0f);
	// 全图共享一套长度方向排列线，使某排缺少实际点时仍保留对应的列号和理论位置。
	TMap<int32, TArray<float>> TrustedColumnAlongValues;
	for (const FProjectedPoint& Point : Projected)
	{
		if (Point.bTrustedMetadata && Point.MetadataColumn > 0)
		{
			TrustedColumnAlongValues.FindOrAdd(Point.MetadataColumn).Add(Point.Along);
		}
	}

	TArray<float> GlobalColumnAlong;
	int32 GlobalColumnBase = 0;
	if (TrustedColumnAlongValues.Num() >= 2)
	{
		TArray<int32> TrustedColumns;
		TrustedColumnAlongValues.GetKeys(TrustedColumns);
		TrustedColumns.Sort();
		GlobalColumnBase = TrustedColumns[0];
		const int32 LastTrustedColumn = TrustedColumns.Last();
		TMap<int32, float> TrustedColumnCenters;
		for (const int32 Column : TrustedColumns)
		{
			TArray<float>& Values = TrustedColumnAlongValues.FindChecked(Column);
			Values.Sort();
			TrustedColumnCenters.Add(Column, Values[Values.Num() / 2]);
		}

		for (int32 Column = GlobalColumnBase; Column <= LastTrustedColumn; ++Column)
		{
			if (const float* Center = TrustedColumnCenters.Find(Column))
			{
				GlobalColumnAlong.Add(*Center);
				continue;
			}

			int32 PreviousColumn = Column - 1;
			while (PreviousColumn >= GlobalColumnBase && !TrustedColumnCenters.Contains(PreviousColumn))
			{
				--PreviousColumn;
			}
			int32 NextColumn = Column + 1;
			while (NextColumn <= LastTrustedColumn && !TrustedColumnCenters.Contains(NextColumn))
			{
				++NextColumn;
			}
			const float PreviousAlong = PreviousColumn >= GlobalColumnBase
				? TrustedColumnCenters.FindChecked(PreviousColumn)
				: TrustedColumnCenters.FindChecked(NextColumn) - SafeSlotLength * static_cast<float>(NextColumn - Column);
			const float NextAlong = NextColumn <= LastTrustedColumn
				? TrustedColumnCenters.FindChecked(NextColumn)
				: TrustedColumnCenters.FindChecked(PreviousColumn) + SafeSlotLength * static_cast<float>(Column - PreviousColumn);
			const float Alpha = PreviousColumn == NextColumn ? 0.0f
				: static_cast<float>(Column - PreviousColumn) / static_cast<float>(NextColumn - PreviousColumn);
			GlobalColumnAlong.Add(FMath::Lerp(PreviousAlong, NextAlong, Alpha));
		}
	}
	else
	{
		TArray<float> SortedAlong;
		SortedAlong.Reserve(Projected.Num());
		for (const FProjectedPoint& Point : Projected)
		{
			SortedAlong.Add(Point.Along);
		}
		SortedAlong.Sort();
		const float ClusterTolerance = FMath::Max(1.0f, FMath::Min(GenerationParams.RowTolerance, SafeSlotLength * 0.25f));
		for (const float Along : SortedAlong)
		{
			if (GlobalColumnAlong.IsEmpty() || FMath::Abs(Along - GlobalColumnAlong.Last()) > ClusterTolerance)
			{
				GlobalColumnAlong.Add(Along);
			}
			else
			{
				GlobalColumnAlong.Last() = (GlobalColumnAlong.Last() + Along) * 0.5f;
			}
		}
	}

	auto ResolveGlobalColumnIndex = [&GlobalColumnAlong, GlobalColumnBase](const FProjectedPoint& Point) -> int32
	{
		if (Point.bTrustedMetadata && Point.MetadataColumn > 0)
		{
			return Point.MetadataColumn - GlobalColumnBase;
		}

		int32 BestIndex = 0;
		float BestDistance = TNumericLimits<float>::Max();
		for (int32 Index = 0; Index < GlobalColumnAlong.Num(); ++Index)
		{
			const float Distance = FMath::Abs(Point.Along - GlobalColumnAlong[Index]);
			if (Distance < BestDistance)
			{
				BestDistance = Distance;
				BestIndex = Index;
			}
		}
		return BestIndex;
	};
	const float WorldYaw = FMath::RadiansToDegrees(FMath::Atan2(Direction.Y, Direction.X));
	for (int32 LogicalRowIndex = 0; LogicalRowIndex < LogicalRows.Num(); ++LogicalRowIndex)
	{
		FLogicalRow& LogicalRow = LogicalRows[LogicalRowIndex];
		TArray<FProjectedPoint*> RowPoints;
		for (const int32 SegmentIndex : LogicalRow.SegmentIndices)
		{
			for (FProjectedPoint& Point : Segments[SegmentIndex].Points)
			{
				RowPoints.Add(&Point);
			}
		}
		if (RowPoints.IsEmpty())
		{
			continue;
		}

		const int32 RowNumber = FMath::Max(1, GenerationParams.StartRow) + LogicalRowIndex;
		TMap<int32, FProjectedPoint*> PointByGlobalColumn;
		for (FProjectedPoint* Point : RowPoints)
		{
			const int32 ColumnIndex = ResolveGlobalColumnIndex(*Point);
			FProjectedPoint*& ExistingPoint = PointByGlobalColumn.FindOrAdd(ColumnIndex);
			const bool bPointIsMapped = IsMappedCandidate(*Point);
			const bool bExistingIsMapped = ExistingPoint && IsMappedCandidate(*ExistingPoint);
			if (!ExistingPoint
				|| (bPointIsMapped && !bExistingIsMapped)
				|| (bPointIsMapped == bExistingIsMapped
					&& FMath::Abs(Point->Along - GlobalColumnAlong[ColumnIndex])
					< FMath::Abs(ExistingPoint->Along - GlobalColumnAlong[ColumnIndex])))
			{
				ExistingPoint = Point;
			}
		}

		struct FColumnWork
		{
			FProjectedPoint* Point = nullptr;
			float Along = 0.0f;
			float Across = 0.0f;
			bool bExcluded = true;
		};
		TArray<FColumnWork> ColumnWorks;
		ColumnWorks.Reserve(GlobalColumnAlong.Num());
		bool bHasShelfPoint = false;
		bool bHasTheoreticalOnlyColumn = false;
		float MinimumAcross = TNumericLimits<float>::Max();
		float MaximumAcross = TNumericLimits<float>::Lowest();
		for (int32 ColumnIndex = 0; ColumnIndex < GlobalColumnAlong.Num(); ++ColumnIndex)
		{
			FColumnWork& Work = ColumnWorks.AddDefaulted_GetRef();
			Work.Point = PointByGlobalColumn.FindRef(ColumnIndex);
			Work.Along = GlobalColumnAlong[ColumnIndex];
			if (Work.Point)
			{
				Work.Across = Work.Point->Across;
				Work.bExcluded = IsMappedCandidate(*Work.Point);
				bHasShelfPoint |= !Work.bExcluded;
			}
			else
			{
				bHasTheoreticalOnlyColumn = true;
				float BestDistance = TNumericLimits<float>::Max();
				for (const TPair<int32, FProjectedPoint*>& Pair : PointByGlobalColumn)
				{
					const float Distance = FMath::Abs(static_cast<float>(Pair.Key - ColumnIndex));
					if (Distance < BestDistance)
					{
						BestDistance = Distance;
						Work.Across = Pair.Value->Across;
					}
				}
			}
			MinimumAcross = FMath::Min(MinimumAcross, Work.Across);
			MaximumAcross = FMath::Max(MaximumAcross, Work.Across);
		}

		for (FProjectedPoint* Point : RowPoints)
		{
			const FNodeCandidate& Candidate = Candidates[Point->CandidateIndex];
			const TSubclassOf<AGSSAGVMapPointActorBase>* MappedClass = GenerationParams.NodeCategoryActorClassMap.Find(Candidate.Category);
			if (MappedClass && *MappedClass)
			{
				FGSS_AGVMapMappedNode MappedNode;
				MappedNode.MapCode = GenerationParams.MapCode;
				MappedNode.NodeCode = Candidate.NodeCode;
				MappedNode.NodeCategory = Candidate.Category;
				MappedNode.RowIndex = RowNumber;
				const int32 SpatialColumnIndex = ResolveGlobalColumnIndex(*Point);
				const int32 NumberedColumnOffset = GenerationParams.ColumnSortDirection == EGSS_AGVShelfIndexSortDirection::Reverse
					? GlobalColumnAlong.Num() - 1 - SpatialColumnIndex
					: SpatialColumnIndex;
				MappedNode.ColumnIndex = FMath::Max(1, GenerationParams.StartColumn) + NumberedColumnOffset;
				MappedNode.StartLevel = FMath::Max(1, GenerationParams.StartLevel);
				MappedNode.LevelCount = FMath::Max(1, GenerationParams.DefaultLevelCount);
				MappedNode.WorldLocation = Candidate.WorldLocation + FVector::UpVector * GenerationParams.BaseHeight;
				MappedNode.WorldYawDegrees = WorldYaw;
				AnalysisResult.MappedNodes.Add(MappedNode);
			}
		}

		const bool bHasMappedPoint = RowPoints.ContainsByPredicate([&IsMappedCandidate](const FProjectedPoint* Point)
		{
			return IsMappedCandidate(*Point);
		});
		if (!bHasShelfPoint && !bHasMappedPoint)
		{
			continue;
		}

		const float LayoutOriginAlong = GlobalColumnAlong[0] - SafeSlotLength * 0.5f;
		const float LayoutOriginAcross = (MinimumAcross + MaximumAcross) * 0.5f;
		FGSS_AGVMapShelfRow Row;
		Row.RowIndex = RowNumber;
		Row.StartColumn = FMath::Max(1, GenerationParams.StartColumn);
		Row.ColumnCount = GlobalColumnAlong.Num();
		Row.StartLevel = FMath::Max(1, GenerationParams.StartLevel);
		Row.LevelCount = FMath::Max(1, GenerationParams.DefaultLevelCount);
		Row.WorldYawDegrees = WorldYaw;
		Row.ActorWorldLocation = Origin + Direction * LayoutOriginAlong + Perpendicular * LayoutOriginAcross
			+ FVector::UpVector * GenerationParams.BaseHeight;
		const int32 FirstNumberedColumnIndex = GenerationParams.ColumnSortDirection == EGSS_AGVShelfIndexSortDirection::Reverse
			? ColumnWorks.Num() - 1
			: 0;
		Row.FirstSlotWorldLocation = Origin + Direction * ColumnWorks[FirstNumberedColumnIndex].Along
			+ Perpendicular * ColumnWorks[FirstNumberedColumnIndex].Across
			+ FVector::UpVector * GenerationParams.BaseHeight;

		for (int32 ColumnIndex = 0; ColumnIndex < ColumnWorks.Num(); ++ColumnIndex)
		{
			const FColumnWork& Work = ColumnWorks[ColumnIndex];
			FSWP_ShelfColumnLayout& Layout = Row.ColumnLayouts.AddDefaulted_GetRef();
			const int32 NumberedColumnOffset = GenerationParams.ColumnSortDirection == EGSS_AGVShelfIndexSortDirection::Reverse
				? ColumnWorks.Num() - 1 - ColumnIndex
				: ColumnIndex;
			Layout.Column = Row.StartColumn + NumberedColumnOffset;
			Layout.LocalCenter = FVector2D(Work.Along - LayoutOriginAlong, Work.Across - LayoutOriginAcross);
			Layout.bExcluded = Work.bExcluded;
			if (Work.Point)
			{
				Row.NodeCodes.AddUnique(Candidates[Work.Point->CandidateIndex].NodeCode);
			}
		}

		const float PhysicalBreakDistance = GenerationParams.ColumnGapTolerance > KINDA_SMALL_NUMBER
			? GenerationParams.ColumnGapTolerance
			: SafeSlotLength * 3.5f;
		for (int32 SegmentStart = 0; SegmentStart < Row.ColumnLayouts.Num();)
		{
			while (SegmentStart < Row.ColumnLayouts.Num() && Row.ColumnLayouts[SegmentStart].bExcluded)
			{
				++SegmentStart;
			}
			if (SegmentStart >= Row.ColumnLayouts.Num())
			{
				break;
			}
			int32 SegmentEnd = SegmentStart;
			while (SegmentEnd + 1 < Row.ColumnLayouts.Num()
				&& !Row.ColumnLayouts[SegmentEnd + 1].bExcluded
				&& Row.ColumnLayouts[SegmentEnd + 1].LocalCenter.X - Row.ColumnLayouts[SegmentEnd].LocalCenter.X <= PhysicalBreakDistance)
			{
				++SegmentEnd;
			}
			for (int32 Index = SegmentStart; Index <= SegmentEnd; ++Index)
			{
				FSWP_ShelfColumnLayout& Layout = Row.ColumnLayouts[Index];
				Layout.PhysicalMinX = Index == SegmentStart
					? Layout.LocalCenter.X - SafeSlotLength * 0.5f
					: (Row.ColumnLayouts[Index - 1].LocalCenter.X + Layout.LocalCenter.X) * 0.5f;
				Layout.PhysicalMaxX = Index == SegmentEnd
					? Layout.LocalCenter.X + SafeSlotLength * 0.5f
					: (Layout.LocalCenter.X + Row.ColumnLayouts[Index + 1].LocalCenter.X) * 0.5f;
			}
			SegmentStart = SegmentEnd + 1;
		}

		Row.bHasInferredValues = !MetadataContext.bHasReliableGrid || bHasTheoreticalOnlyColumn;
		// 可信 MES 排可能在归组阶段已合并成一个 Segment，仍需根据实际横向跨度识别平行偏移线。
		const bool bHasParallelOffset = MaximumAcross - MinimumAcross
			> FMath::Max(GenerationParams.RowTolerance, 0.1f);
		if (LogicalRow.SegmentIndices.Num() > 1 || bHasParallelOffset)
		{
			Row.Warnings.Add(TEXT("同一逻辑排包含平行偏移线，已保留为一个显式列布局货架。"));
		}
		if (bHasTheoreticalOnlyColumn)
		{
			Row.Warnings.Add(TEXT("排列层补出了缺少实际节点的列；这些列仅支持 Safe 定位，不生成货位和结构。"));
		}
		AnalysisResult.Rows.Add(MoveTemp(Row));
	}

	AnalysisResult.MappedNodeCount = AnalysisResult.MappedNodes.Num();

	if (AnalysisResult.Rows.IsEmpty() && AnalysisResult.MappedNodes.IsEmpty())
	{
		OutError = FText::FromString(TEXT("几何分析没有形成货架段或映射节点。"));
		return false;
	}

	for (FGSS_AGVMapShelfRow& Row : AnalysisResult.Rows)
	{
		for (const FString& Warning : Row.Warnings)
		{
			AddAnalysisWarning(Warning);
		}
	}

	OutError = FText::GetEmpty();
	return true;
}

#if WITH_DEV_AUTOMATION_TESTS
bool AGSSMapShelfGeneratorBase::AnalyzePointLayoutForTest(
	const TArray<FVector>& WorldLocations,
	const TArray<int32>& Categories,
	const TArray<int32>& MetadataRows,
	const TArray<int32>& MetadataColumns,
	FVector Direction,
	float SlotLength,
	FText& OutError)
{
	const int32 PointCount = WorldLocations.Num();
	if (PointCount <= 0 || Categories.Num() != PointCount || MetadataRows.Num() != PointCount
		|| MetadataColumns.Num() != PointCount || Direction.IsNearlyZero() || SlotLength <= KINDA_SMALL_NUMBER)
	{
		OutError = FText::FromString(TEXT("自动化测试点数据数量不一致，或方向、货位长度无效。"));
		return false;
	}

	AnalysisResult = FGSS_AGVMapShelfAnalysisResult();
	TArray<FNodeCandidate> Candidates;
	Candidates.Reserve(PointCount);
	for (int32 Index = 0; Index < PointCount; ++Index)
	{
		FNodeCandidate& Candidate = Candidates.AddDefaulted_GetRef();
		Candidate.NodeCode = Index + 1;
		Candidate.Category = Categories[Index];
		Candidate.MapCoordinate = FVector2D(WorldLocations[Index].X, WorldLocations[Index].Y);
		Candidate.WorldLocation = WorldLocations[Index];
		FSlotMetadata& Metadata = Candidate.Slots.AddDefaulted_GetRef();
		Metadata.Row = MetadataRows[Index];
		Metadata.Column = MetadataColumns[Index];
		Metadata.Level = 1;
		Metadata.bHasMetadata = Metadata.Row > 0 && Metadata.Column > 0;
	}

	const bool bSuccess = BuildShelfRows(Candidates, Direction.GetSafeNormal2D(), SlotLength, OutError);
	AnalysisResult.InferredSlotLength = SlotLength;
	AnalysisResult.InferredWorldYawDegrees = FMath::RadiansToDegrees(FMath::Atan2(Direction.Y, Direction.X));
	AnalysisResult.ShelfRowCount = AnalysisResult.Rows.Num();
	AnalysisResult.MappedNodeCount = AnalysisResult.MappedNodes.Num();
	AnalysisResult.bSuccess = bSuccess;
	return bSuccess;
}

bool AGSSMapShelfGeneratorBase::ResolveMetadataWorldShelfAxisForTest(
	const TArray<FVector>& WorldLocations,
	const TArray<int32>& Categories,
	const TArray<int32>& MetadataRows,
	const TArray<int32>& MetadataColumns,
	FVector& OutDirection) const
{
	const int32 PointCount = WorldLocations.Num();
	if (PointCount <= 0 || Categories.Num() != PointCount || MetadataRows.Num() != PointCount
		|| MetadataColumns.Num() != PointCount)
	{
		return false;
	}

	TArray<FNodeCandidate> Candidates;
	Candidates.Reserve(PointCount);
	for (int32 Index = 0; Index < PointCount; ++Index)
	{
		FNodeCandidate& Candidate = Candidates.AddDefaulted_GetRef();
		Candidate.NodeCode = Index + 1;
		Candidate.Category = Categories[Index];
		Candidate.MapCoordinate = FVector2D(WorldLocations[Index].X, WorldLocations[Index].Y);
		Candidate.WorldLocation = WorldLocations[Index];
		FSlotMetadata& Metadata = Candidate.Slots.AddDefaulted_GetRef();
		Metadata.Row = MetadataRows[Index];
		Metadata.Column = MetadataColumns[Index];
		Metadata.Level = 1;
		Metadata.bHasMetadata = Metadata.Row > 0 && Metadata.Column > 0;
	}

	return TryResolveMetadataWorldShelfAxis(Candidates, OutDirection);
}

bool AGSSMapShelfGeneratorBase::ResolveDenseGeometryDirectionForTest(
	const TArray<FVector>& WorldLocations,
	FVector MapXDirection,
	FVector MapYDirection,
	EGSS_AGVShelfDirectionMode& OutDirectionMode) const
{
	if (WorldLocations.Num() < 2)
	{
		return false;
	}

	TArray<FNodeCandidate> Candidates;
	Candidates.Reserve(WorldLocations.Num());
	for (int32 Index = 0; Index < WorldLocations.Num(); ++Index)
	{
		FNodeCandidate& Candidate = Candidates.AddDefaulted_GetRef();
		Candidate.NodeCode = Index + 1;
		Candidate.WorldLocation = WorldLocations[Index];
	}

	FDenseAxisScore MapXScore;
	FDenseAxisScore MapYScore;
	const bool bHasMapXScore = EvaluateDenseShelfAxis(Candidates, MapXDirection, MapXScore);
	const bool bHasMapYScore = EvaluateDenseShelfAxis(Candidates, MapYDirection, MapYScore);
	if (!bHasMapXScore && !bHasMapYScore)
	{
		return false;
	}
	if (bHasMapXScore && !bHasMapYScore)
	{
		OutDirectionMode = EGSS_AGVShelfDirectionMode::MapX;
		return true;
	}
	if (!bHasMapXScore)
	{
		OutDirectionMode = EGSS_AGVShelfDirectionMode::MapY;
		return true;
	}

	const float ScoreScale = FMath::Max3(MapXScore.CompositeScore, MapYScore.CompositeScore, 1.0f);
	if (FMath::Abs(MapXScore.CompositeScore - MapYScore.CompositeScore) > ScoreScale * 0.05f)
	{
		OutDirectionMode = MapXScore.CompositeScore > MapYScore.CompositeScore
			? EGSS_AGVShelfDirectionMode::MapX
			: EGSS_AGVShelfDirectionMode::MapY;
	}
	else if (!FMath::IsNearlyEqual(MapXScore.MedianSpan, MapYScore.MedianSpan, 1.0f))
	{
		OutDirectionMode = MapXScore.MedianSpan > MapYScore.MedianSpan
			? EGSS_AGVShelfDirectionMode::MapX
			: EGSS_AGVShelfDirectionMode::MapY;
	}
	else
	{
		OutDirectionMode = MapXScore.EffectiveCoverage >= MapYScore.EffectiveCoverage
			? EGSS_AGVShelfDirectionMode::MapX
			: EGSS_AGVShelfDirectionMode::MapY;
	}
	return true;
}

void AGSSMapShelfGeneratorBase::BuildPreviewWorldTransformsForTest(TArray<FTransform>& OutTransforms) const
{
	BuildPreviewWorldTransforms(OutTransforms);
}

bool AGSSMapShelfGeneratorBase::IsPreviewComponentWorldSpaceIsolatedForTest() const
{
	return PreviewInstances
		&& PreviewInstances->IsUsingAbsoluteLocation()
		&& PreviewInstances->IsUsingAbsoluteRotation()
		&& PreviewInstances->IsUsingAbsoluteScale()
		&& PreviewInstances->GetComponentTransform().Equals(FTransform::Identity, KINDA_SMALL_NUMBER);
}
#endif

bool AGSSMapShelfGeneratorBase::AnalyzeSelectedMap(FText& OutError)
{
	ClearPreviewInternal();
	AAGVMapManager* Manager = nullptr;
	if (!ResolveMapManager(Manager, OutError))
	{
		SetLastError(OutError);
		return false;
	}

	const int32 SelectedMapCode = ResolveAnalysisMapCode(Manager, OutError);
	if (!OutError.IsEmpty())
	{
		SetLastError(OutError);
		return false;
	}

	if (SelectedMapCode == 0)
	{
		OutError = FText::FromString(TEXT("MapCode 不能为 0。"));
		SetLastError(OutError);
		return false;
	}
	if (!ValidateMapOperationAccess({SelectedMapCode}, OutError))
	{
		SetLastError(OutError);
		return false;
	}

	FMapData MapData;
	FText MapError;
	if (!Manager->GetMapDataByCode(SelectedMapCode, MapData, MapError))
	{
		OutError = MapError;
		SetLastError(OutError);
		return false;
	}

	bool bMapActorSuccess = false;
	FText MapActorError;
	Manager->GetGeneratedMapActorByCode(SelectedMapCode, bMapActorSuccess, MapActorError);
	if (!bMapActorSuccess)
	{
		OutError = MapActorError.IsEmpty() ? FText::FromString(TEXT("选定地图尚未由 AGVMapManager 生成。")) : MapActorError;
		SetLastError(OutError);
		return false;
	}

	AnalysisMapCode = SelectedMapCode;
	const bool bSuccess = BuildAnalysisForMap(MapData, Manager, OutError);
	AnalysisMapCode = bSuccess ? SelectedMapCode : 0;
	AnalysisInputSignature = bSuccess ? BuildAnalysisInputSignature(Manager, SelectedMapCode) : 0;
	if (!bSuccess)
	{
		SetLastError(OutError);
		return false;
	}

	SetLastError(FText::GetEmpty());
	return true;
}

int32 AGSSMapShelfGeneratorBase::ResolveAnalysisMapCode(AAGVMapManager* Manager, FText& OutError)
{
	int32 SelectedMapCode = GenerationParams.MapCode;
	if (SelectedMapCode == 0 && GenerationParams.WarehouseLayerGroups.Num() == 1
		&& GenerationParams.WarehouseLayerGroups[0].Layers.Num() > 0)
	{
		// 只配置一个仓库组时，默认直接使用其最低层地图作为货架分析基准。
		SelectedMapCode = GenerationParams.WarehouseLayerGroups[0].Layers[0].MapCode;
		GenerationParams.MapCode = SelectedMapCode;
	}

	OutError = SelectedMapCode == 0
		? FText::FromString(TEXT("MapCode 不能为 0。"))
		: FText::GetEmpty();
	return SelectedMapCode;
}

void AGSSMapShelfGeneratorBase::CustomizeAnalysisResult()
{
}

uint32 AGSSMapShelfGeneratorBase::BuildAnalysisInputSignature(AAGVMapManager* Manager, int32 MapCode) const
{
	uint32 Signature = GetTypeHash(MapCode);
	auto AddHash = [&Signature](uint32 Value) { Signature = HashCombine(Signature, Value); };
	AddHash(GetTypeHash(Manager));
	AddHash(GetTypeHash(GenerationParams.bUseVolumeFilter));
	AddHash(GetTypeHash(GenerationParams.bRequireMesNode));
	AddHash(GetTypeHash(GenerationParams.StartRow));
	AddHash(GetTypeHash(GenerationParams.StartColumn));
	AddHash(GetTypeHash(GenerationParams.StartLevel));
	AddHash(GetTypeHash(GenerationParams.ManualLevelCount));
	AddHash(GetTypeHash(GenerationParams.DefaultLevelCount));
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
	AddHash(GetTypeHash(GenerationParams.MapLayerSpacing));
	for (const int32 Category : GenerationParams.NodeCategoryFilter)
	{
		AddHash(GetTypeHash(Category));
	}
	for (const FGSS_AGVMapWarehouseLayerGroup& Group : GenerationParams.WarehouseLayerGroups)
	{
		for (const FGSS_AGVMapLayerMatch& Layer : Group.Layers)
		{
			AddHash(GetTypeHash(Layer.MapCode));
			AddHash(GetTypeHash(Layer.ZOffset));
			AddHash(GetTypeHash(Layer.bOverrideZOffset));
		}
	}
	if (SelectionVolume)
	{
		const FTransform VolumeTransform = SelectionVolume->GetComponentTransform();
		AddHash(GetTypeHash(VolumeTransform.GetLocation()));
		AddHash(GetTypeHash(VolumeTransform.GetRotation()));
		AddHash(GetTypeHash(VolumeTransform.GetScale3D()));
		AddHash(GetTypeHash(SelectionVolume->GetUnscaledBoxExtent()));
	}
	if (Manager)
	{
		bool bMapActorSuccess = false;
		FText MapActorError;
		if (AGVMapActorBase* MapActor = Manager->GetGeneratedMapActorByCode(MapCode, bMapActorSuccess, MapActorError))
		{
			const FTransform MapTransform = MapActor->GetActorTransform();
			AddHash(GetTypeHash(MapTransform.GetLocation()));
			AddHash(GetTypeHash(MapTransform.GetRotation()));
			AddHash(GetTypeHash(MapTransform.GetScale3D()));
		}
	}
	return Signature;
}

bool AGSSMapShelfGeneratorBase::UsesDenseGeometryTopology() const
{
	return false;
}

void AGSSMapShelfGeneratorBase::ResetDerivedGeneratorState()
{
}

void AGSSMapShelfGeneratorBase::ApplySpawnedShelfConfiguration(ASWP_ShelfBase* Shelf)
{
}

void AGSSMapShelfGeneratorBase::BuildPreviewWorldTransforms(TArray<FTransform>& OutTransforms) const
{
	BuildPreviewWorldTransforms(AnalysisResult, OutTransforms);
}

void AGSSMapShelfGeneratorBase::BuildPreviewWorldTransforms(
	const FGSS_AGVMapShelfAnalysisResult& Result,
	TArray<FTransform>& OutTransforms) const
{
	OutTransforms.Reset();
	const float SlotLength = FMath::Max(Result.InferredSlotLength, 1.0f);
	for (const FGSS_AGVMapShelfRow& Row : Result.Rows)
	{
		if (!Row.bEnabled)
		{
			continue;
		}

		const float Height = FMath::Max(1.0f, GenerationParams.LevelHeight) * FMath::Max(1, Row.LevelCount);
		const FTransform RowWorldTransform = BuildShelfRowWorldTransform(Row, SlotLength);
		if (!Row.ColumnLayouts.IsEmpty())
		{
			for (const FSWP_ShelfColumnLayout& Layout : Row.ColumnLayouts)
			{
				if (Layout.bExcluded || Layout.PhysicalMaxX <= Layout.PhysicalMinX)
				{
					continue;
				}

				const float Length = Layout.PhysicalMaxX - Layout.PhysicalMinX;
				const FTransform LocalPreviewTransform(
					FRotator::ZeroRotator,
					FVector((Layout.PhysicalMinX + Layout.PhysicalMaxX) * 0.5f, Layout.LocalCenter.Y, Height * 0.5f),
					FVector(Length / DefaultPreviewCubeSize, FMath::Max(1.0f, GenerationParams.ShelfDepth) / DefaultPreviewCubeSize, Height / DefaultPreviewCubeSize));
				OutTransforms.Add(LocalPreviewTransform * RowWorldTransform);
			}
		}
		else
		{
			const float Length = SlotLength * FMath::Max(1, Row.ColumnCount);
			const FTransform LocalPreviewTransform(
				FRotator::ZeroRotator,
				FVector(Length * 0.5f, 0.0f, Height * 0.5f),
				FVector(Length / DefaultPreviewCubeSize, FMath::Max(1.0f, GenerationParams.ShelfDepth) / DefaultPreviewCubeSize, Height / DefaultPreviewCubeSize));
			OutTransforms.Add(LocalPreviewTransform * RowWorldTransform);
		}
	}

	for (const FGSS_AGVMapMappedNode& MappedNode : Result.MappedNodes)
	{
		if (!MappedNode.bEnabled)
		{
			continue;
		}

		const float Height = FMath::Max(1.0f, GenerationParams.LevelHeight) * FMath::Max(1, MappedNode.LevelCount);
		const FVector Center = MappedNode.WorldLocation
			+ FVector::UpVector * FMath::Max(0, MappedNode.LevelCount - 1) * FMath::Max(1.0f, GenerationParams.LevelHeight) * 0.5f;
		OutTransforms.Add(FTransform(
			FRotator(0.0f, MappedNode.WorldYawDegrees, 0.0f),
			Center,
			FVector(
				SlotLength / DefaultPreviewCubeSize,
				FMath::Max(1.0f, GenerationParams.ShelfDepth) / DefaultPreviewCubeSize,
				Height / DefaultPreviewCubeSize)));
	}
}

void AGSSMapShelfGeneratorBase::PreparePreviewComponentForWorldInstances()
{
	if (!PreviewInstances)
	{
		return;
	}

	// 三个绝对通道使组件不再继承生成器 Actor；单位组件世界变换让实例世界变换无需二次换算。
	PreviewInstances->SetAbsolute(true, true, true);
	PreviewInstances->SetWorldTransform(FTransform::Identity);
	PreviewInstances->UpdateComponentToWorld();
}

void AGSSMapShelfGeneratorBase::RefreshPreviewShelfMaterial()
{
	if (PreviewInstances)
	{
		if (PreviewShelfMaterial)
		{
			PreviewInstances->SetMaterial(0, PreviewShelfMaterial);
		}
		else
		{
			PreviewInstances->EmptyOverrideMaterials();
		}
	}
	if (StagedPreviewInstances)
	{
		if (PreviewShelfMaterial)
		{
			StagedPreviewInstances->SetMaterial(0, PreviewShelfMaterial);
		}
		else
		{
			StagedPreviewInstances->EmptyOverrideMaterials();
		}
	}
}

bool AGSSMapShelfGeneratorBase::PreviewAnalysis(FText& OutError)
{
	AAGVMapManager* Manager = nullptr;
	if (!ResolveMapManager(Manager, OutError))
	{
		SetLastError(OutError);
		return false;
	}
	const int32 SelectedMapCode = ResolveAnalysisMapCode(Manager, OutError);
	if (SelectedMapCode <= 0 || !OutError.IsEmpty())
	{
		SetLastError(OutError);
		return false;
	}
	const uint32 CurrentInputSignature = BuildAnalysisInputSignature(Manager, SelectedMapCode);
	if (!AnalysisResult.bSuccess || AnalysisMapCode != SelectedMapCode || AnalysisInputSignature != CurrentInputSignature)
	{
		// 仅分析输入发生变化时重新分析，不覆盖手动编辑的候选排数据。
		if (!AnalyzeSelectedMap(OutError))
		{
			return false;
		}
	}

	if (!PreviewInstances)
	{
		OutError = FText::FromString(TEXT("预览组件未初始化。"));
		SetLastError(OutError);
		return false;
	}

	ClearPreviewInternal();
	RefreshPreviewShelfMaterial();
	PreparePreviewComponentForWorldInstances();
	TArray<FTransform> PreviewWorldTransforms;
	BuildPreviewWorldTransforms(PreviewWorldTransforms);
	for (const FTransform& Transform : PreviewWorldTransforms)
	{
		if (!Transform.ContainsNaN() && Transform.GetScale3D().GetMin() > KINDA_SMALL_NUMBER)
		{
			PreviewInstances->AddInstance(Transform, true);
		}
	}

	if (PreviewInstances->GetInstanceCount() <= 0)
	{
		OutError = FText::FromString(TEXT("当前分析结果没有可显示的货架或映射节点预览实例。"));
		SetLastError(OutError);
		return false;
	}

	PreviewInstances->SetHiddenInGame(false, true);
	PreviewInstances->SetVisibility(true, true);
	PreviewInstances->UpdateBounds();
	PreviewInstances->MarkRenderStateDirty();
	OnPreviewVisualizationUpdated();
	OutError = FText::GetEmpty();
	SetLastError(OutError);
	return true;
}

void AGSSMapShelfGeneratorBase::ClearPreviewInternal()
{
	if (PreviewInstances)
	{
		PreviewInstances->ClearInstances();
		PreviewInstances->SetVisibility(false);
	}
}

void AGSSMapShelfGeneratorBase::ClearPreview()
{
	ClearPreviewInternal();
	OnPreviewVisualizationCleared();
	SetLastError(FText::GetEmpty());
}

void AGSSMapShelfGeneratorBase::ResetGeneratorToDefaults()
{
	// 先让派生类停止分帧任务并清理附加可视化，再清理基类生成内容。
	ResetDerivedGeneratorState();
	ClearPreview();
	DiscardStagedPreview();
	ClearGeneratedShelves();
	ClearLayerAlignmentCache();

	MapManager = nullptr;
	GenerationParams = FGSS_AGVMapShelfGenerationParamInfo();
	GenerationParams.ShelfClass = ASWP_ShelfByColumnLayout::StaticClass();
	GenerationParams.NodeCategoryActorClassMap.Add(4, AGSSAGVMapElevatorActor::StaticClass());
	AnalysisResult = FGSS_AGVMapShelfAnalysisResult();
	AnalysisMapCode = 0;
	AnalysisInputSignature = 0;
	GenerationProgressPercent = 0.0f;
	bGenerationActive = false;
	PendingGenerationRows.Reset();
	PendingMappedNodes.Reset();
	PendingGenerationIndex = 0;
	PendingMappedIndex = 0;
	PendingGenerationCount = 0;
	SetLastError(FText::GetEmpty());
}

bool AGSSMapShelfGeneratorBase::SpawnShelfForRow(const FGSS_AGVMapShelfRow& Row, AAGVMapManager* Manager, FText& OutError)
{
	if (!GenerationParams.ShelfClass)
	{
		OutError = FText::FromString(TEXT("未配置 ShelfClass。"));
		return false;
	}

	const float SlotLength = GenerationParams.SlotLength > KINDA_SMALL_NUMBER
		? GenerationParams.SlotLength
		: FMath::Max(AnalysisResult.InferredSlotLength, 1.0f);
	const float ShelfDepth = FMath::Max(GenerationParams.ShelfDepth, 1.0f);
	const float LevelHeight = FMath::Max(GenerationParams.LevelHeight, 1.0f);
	const bool bHasExplicitLayout = !Row.ColumnLayouts.IsEmpty();
	if (bHasExplicitLayout && !GenerationParams.ShelfClass->IsChildOf(ASWP_ShelfByColumnLayout::StaticClass()))
	{
		OutError = FText::FromString(TEXT("当前分析结果使用显式列布局，ShelfClass 必须继承 ASWP_ShelfByColumnLayout。"));
		return false;
	}
	const FTransform SpawnTransform = BuildShelfRowWorldTransform(Row, SlotLength);

	UWorld* World = GetWorld();
	if (!World)
	{
		OutError = FText::FromString(TEXT("生成器没有有效 World。"));
		return false;
	}

	ASWP_ShelfBase* Shelf = World->SpawnActorDeferred<ASWP_ShelfBase>(
		GenerationParams.ShelfClass,
		SpawnTransform,
		this,
		nullptr,
		ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	if (!Shelf)
	{
		OutError = FText::FromString(TEXT("货架 Actor 创建失败。"));
		return false;
	}

	Shelf->RowIndex = FMath::Max(1, Row.RowIndex);
	Shelf->StartColumn = FMath::Max(1, Row.StartColumn);
	Shelf->ColumnCount = FMath::Max(1, Row.ColumnCount);
	Shelf->StartLevel = FMath::Max(1, Row.StartLevel);
	Shelf->LevelCount = FMath::Max(1, Row.LevelCount);
	Shelf->SetOwner(this);
	Shelf->Tags.AddUnique(GetGeneratedShelfTag());

	if (ASWP_ShelfBySlotSize* ShelfBySlotSize = Cast<ASWP_ShelfBySlotSize>(Shelf))
	{
		ShelfBySlotSize->SlotSize = FVector(SlotLength, ShelfDepth, LevelHeight);
	}
	else if (ASWP_ShelfByColumnLayout* ShelfByColumnLayout = Cast<ASWP_ShelfByColumnLayout>(Shelf))
	{
		ShelfByColumnLayout->SlotSize = FVector(SlotLength, ShelfDepth, LevelHeight);
		ShelfByColumnLayout->ColumnLayouts = Row.ColumnLayouts;
		ShelfByColumnLayout->SlotLevelExclusions = Row.SlotLevelExclusions;
	}
	else if (ASWP_ShelfByTotalSize* ShelfByTotalSize = Cast<ASWP_ShelfByTotalSize>(Shelf))
	{
		ShelfByTotalSize->TotalSize = FVector(
			SlotLength * FMath::Max(1, Row.ColumnCount),
			ShelfDepth,
			LevelHeight * FMath::Max(1, Row.LevelCount));
	}
	else
	{
		AddAnalysisWarning(TEXT("ShelfClass 不是按货位尺寸或整体尺寸派生类，已保留其默认尺寸。"));
	}

	Shelf->FinishSpawning(SpawnTransform);
	// FinishSpawning 会执行货架 Blueprint 的构造脚本；显示配置必须在其后写入，避免被默认值覆盖。
	ApplySpawnedShelfConfiguration(Shelf);
	Shelf->SWPRefresh();
	GeneratedShelves.Add(Shelf);

#if WITH_EDITOR
	if (World->IsEditorWorld())
	{
		Shelf->SetActorLabel(FString::Printf(TEXT("AGV_Shelf_%d_%d"), GenerationParams.MapCode, Row.RowIndex));
		Shelf->MarkPackageDirty();
	}
#endif

	OutError = FText::GetEmpty();
	return true;
}

bool AGSSMapShelfGeneratorBase::SpawnMappedActorForNode(const FGSS_AGVMapMappedNode& MappedNode, FText& OutError)
{
	const TSubclassOf<AGSSAGVMapPointActorBase>* ActorClass = GenerationParams.NodeCategoryActorClassMap.Find(MappedNode.NodeCategory);
	if (!ActorClass || !*ActorClass || (*ActorClass)->HasAnyClassFlags(CLASS_Abstract))
	{
		OutError = FText::FromString(FString::Printf(TEXT("节点类型 %d 没有可实例化的映射 Actor 类。"), MappedNode.NodeCategory));
		return false;
	}

	UWorld* World = GetWorld();
	if (!World)
	{
		OutError = FText::FromString(TEXT("生成器没有有效 World。"));
		return false;
	}

	const float SlotLength = GenerationParams.SlotLength > KINDA_SMALL_NUMBER
		? GenerationParams.SlotLength
		: FMath::Max(AnalysisResult.InferredSlotLength, 1.0f);
	const float ShelfDepth = FMath::Max(GenerationParams.ShelfDepth, 1.0f);
	const float LevelHeight = FMath::Max(GenerationParams.LevelHeight, 1.0f);
	const int32 LevelCount = FMath::Max(1, MappedNode.LevelCount);
	const FVector Center = MappedNode.WorldLocation
		+ FVector::UpVector * static_cast<float>(LevelCount - 1) * LevelHeight * 0.5f;
	const FVector ExclusionExtent(
		FMath::Max(1.0f, SlotLength * 0.45f),
		FMath::Max(1.0f, ShelfDepth * 0.45f),
		FMath::Max(1.0f, LevelHeight * static_cast<float>(LevelCount) * 0.5f));
	const FTransform SpawnTransform(FRotator(0.0f, MappedNode.WorldYawDegrees, 0.0f), Center);

	AGSSAGVMapPointActorBase* Actor = World->SpawnActorDeferred<AGSSAGVMapPointActorBase>(
		*ActorClass,
		SpawnTransform,
		this,
		nullptr,
		ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	if (!Actor)
	{
		OutError = FText::FromString(TEXT("点类型映射 Actor 创建失败。"));
		return false;
	}

	Actor->InitializeFromMapNode(
		MappedNode.MapCode,
		MappedNode.NodeCode,
		MappedNode.NodeCategory,
		MappedNode.RowIndex,
		MappedNode.ColumnIndex,
		ExclusionExtent);
	Actor->SetOwner(this);
	Actor->Tags.AddUnique(GetGeneratedShelfTag());
	Actor->FinishSpawning(SpawnTransform);
	GeneratedMappedActors.Add(Actor);

#if WITH_EDITOR
	if (World->IsEditorWorld())
	{
		Actor->SetActorLabel(FString::Printf(TEXT("AGV_Mapped_%d_%lld"), MappedNode.NodeCategory, MappedNode.NodeCode));
		Actor->MarkPackageDirty();
	}
#endif

	OutError = FText::GetEmpty();
	return true;
}

FName AGSSMapShelfGeneratorBase::GetGeneratedShelfTag() const
{
	return FName(*FString::Printf(TEXT("GSS_AGVGeneratedShelf_%s_%d"), *GetName(), GenerationParams.MapCode));
}

void AGSSMapShelfGeneratorBase::GenerateNextBatch()
{
	if (!bGenerationActive)
	{
		return;
	}

	AAGVMapManager* Manager = nullptr;
	FText ManagerError;
	if (!ResolveMapManager(Manager, ManagerError))
	{
		SetLastError(ManagerError);
		ClearGeneratedShelves();
		FinishGeneration(false);
		return;
	}

	const int32 BatchSize = FMath::Max(1, GenerationParams.GenerateBatchSize);
	int32 SpawnedThisBatch = 0;
	// 映射 Actor 必须先生成，使其排除体积在货架首次刷新前生效。
	while (PendingMappedIndex < PendingMappedNodes.Num() && SpawnedThisBatch < BatchSize)
	{
		const FGSS_AGVMapMappedNode& MappedNode = PendingMappedNodes[PendingMappedIndex++];
		if (MappedNode.bEnabled)
		{
			FText SpawnError;
			if (!SpawnMappedActorForNode(MappedNode, SpawnError))
			{
				SetLastError(SpawnError);
				ClearGeneratedShelves();
				FinishGeneration(false);
				return;
			}
			++SpawnedThisBatch;
		}
	}
	while (PendingGenerationIndex < PendingGenerationRows.Num() && SpawnedThisBatch < BatchSize)
	{
		const FGSS_AGVMapShelfRow& Row = PendingGenerationRows[PendingGenerationIndex++];
		if (Row.bEnabled)
		{
			FText SpawnError;
			if (!SpawnShelfForRow(Row, Manager, SpawnError))
			{
				SetLastError(SpawnError);
				ClearGeneratedShelves();
				FinishGeneration(false);
				return;
			}
			++SpawnedThisBatch;
		}
	}

	const int32 CompletedCount = PendingMappedIndex + PendingGenerationIndex;
	GenerationProgressPercent = PendingGenerationCount <= 0
		? 100.0f
		: static_cast<float>(CompletedCount) / static_cast<float>(PendingGenerationCount) * 100.0f;
	OnGenerationProgress.Broadcast(GenerationProgressPercent);

	if (PendingMappedIndex >= PendingMappedNodes.Num() && PendingGenerationIndex >= PendingGenerationRows.Num())
	{
		FinishGeneration(true);
	}
}

void AGSSMapShelfGeneratorBase::FinishGeneration(bool bSuccess)
{
	bGenerationActive = false;
	SetActorTickEnabled(false);
	GenerationProgressPercent = bSuccess ? 100.0f : GenerationProgressPercent;
	if (bSuccess)
	{
		// 正式货架生成完成后清除临时预览实例，顶部排列覆盖图由后续可视化刷新保留。
		ClearPreviewInternal();
	}
	if (bSuccess && ShelfController)
	{
		ShelfController->RefreshShelves();
	}

#if WITH_EDITOR
	if (bSuccess && GetWorld() && GetWorld()->IsEditorWorld())
	{
		Modify();
		MarkPackageDirty();
	}
#endif

	OnGenerationProgress.Broadcast(GenerationProgressPercent);
	OnGenerationFinished.Broadcast(bSuccess);
	OnGenerationVisualizationUpdated(bSuccess);
}

bool AGSSMapShelfGeneratorBase::ConfirmGenerateShelves(FText& OutError)
{
	if (!ValidateShelfGenerationStart(OutError))
	{
		SetLastError(OutError);
		return false;
	}
	if (bGenerationActive)
	{
		OutError = FText::FromString(TEXT("当前已经有货架生成任务在进行。"));
		SetLastError(OutError);
		return false;
	}

	if (!AnalysisResult.bSuccess || AnalysisMapCode != GenerationParams.MapCode)
	{
		OutError = FText::FromString(TEXT("请先对当前 MapCode 执行分析。"));
		SetLastError(OutError);
		return false;
	}

	// 先清理旧结果；ClearGeneratedShelves 会同时重置上一轮待生成队列。
	ClearGeneratedShelves();
	PendingGenerationRows.Reset();
	for (const FGSS_AGVMapShelfRow& Row : AnalysisResult.Rows)
	{
		if (Row.bEnabled)
		{
			PendingGenerationRows.Add(Row);
		}
	}
	PendingMappedNodes.Reset();
	for (const FGSS_AGVMapMappedNode& MappedNode : AnalysisResult.MappedNodes)
	{
		if (MappedNode.bEnabled)
		{
			PendingMappedNodes.Add(MappedNode);
		}
	}
	if (!PendingGenerationRows.IsEmpty() && !GenerationParams.ShelfClass)
	{
		OutError = FText::FromString(TEXT("请配置 ShelfClass。"));
		SetLastError(OutError);
		return false;
	}
	if (PendingGenerationRows.IsEmpty() && PendingMappedNodes.IsEmpty())
	{
		OutError = FText::FromString(TEXT("没有启用的候选货架段或映射节点。"));
		SetLastError(OutError);
		return false;
	}

	PendingGenerationIndex = 0;
	PendingMappedIndex = 0;
	PendingGenerationCount = PendingGenerationRows.Num() + PendingMappedNodes.Num();
	GenerationProgressPercent = 0.0f;
	bGenerationActive = true;
	SetActorTickEnabled(true);
	SetLastError(FText::GetEmpty());
	GenerateNextBatch();
	// 编辑器视口不保证会持续 Tick，CallInEditor 时同步完成剩余批次，避免按钮看起来无反应。
#if WITH_EDITOR
	if (GetWorld() && GetWorld()->IsEditorWorld())
	{
		while (bGenerationActive)
		{
			GenerateNextBatch();
		}
	}
#endif

	OutError = LastError;
	return !bGenerationActive || LastError.IsEmpty();
}

void AGSSMapShelfGeneratorBase::ClearGeneratedShelves()
{
	bGenerationActive = false;
	SetActorTickEnabled(false);
	PendingGenerationRows.Reset();
	PendingMappedNodes.Reset();
	PendingGenerationIndex = 0;
	PendingMappedIndex = 0;
	PendingGenerationCount = 0;

	for (AGSSAGVMapPointActorBase* Actor : GeneratedMappedActors)
	{
		if (IsValid(Actor))
		{
			Actor->Destroy();
		}
	}
	GeneratedMappedActors.Reset();

	for (ASWP_ShelfBase* Shelf : GeneratedShelves)
	{
		if (IsValid(Shelf))
		{
			Shelf->Destroy();
		}
	}
	GeneratedShelves.Reset();
	if (ShelfController)
	{
		ShelfController->RefreshShelves();
	}
}

bool AGSSMapShelfGeneratorBase::CollectEnabledNodeWorldLocations(
	int32 MapCode,
	AAGVMapManager* Manager,
	AGVMapActorBase* MapActor,
	TArray<FVector>& OutLocations,
	bool& bOutCacheHit,
	FText& OutError)
{
	OutLocations.Reset();
	bOutCacheHit = false;
	if (!Manager || !MapActor || MapCode == 0)
	{
		OutError = FText::FromString(TEXT("地图对齐缺少有效的 MapCode 或 AGVMapManager。"));
		return false;
	}
	// 本地点云只与地图数据和 Actor 实例有关；世界位置、旋转和缩放变化时直接重新变换即可。
	for (const FLayerPointCacheEntry& Entry : LayerPointCache)
	{
		if (Entry.MapCode == MapCode && Entry.Manager.Get() == Manager && Entry.MapActor.Get() == MapActor)
		{
			OutLocations.Reserve(Entry.LocalLocations.Num());
			const FTransform ActorTransform = MapActor->GetActorTransform();
			for (const FVector& LocalLocation : Entry.LocalLocations)
			{
				OutLocations.Add(ActorTransform.TransformPosition(LocalLocation));
			}
			bOutCacheHit = true;
			OutError = FText::GetEmpty();
			return !OutLocations.IsEmpty();
		}
	}

	FMapData MapData;
	if (!Manager->GetMapDataByCode(MapCode, MapData, OutError))
	{
		return false;
	}

	// 对齐不按点类型排除节点；鲁棒位移投票会从所有启用节点中选出共同的平移量。
	for (const FMapNode& Node : MapData.nodes)
	{
		if (!Node.enable)
		{
			continue;
		}

		FVector WorldLocation;
		FText LocationError;
		if (Manager->ConvertMapCoordinateToWorldLocation(MapCode, Node.x, Node.y, WorldLocation, LocationError))
		{
			OutLocations.Add(WorldLocation);
		}
	}

	if (OutLocations.IsEmpty())
	{
		OutError = FText::FromString(FString::Printf(TEXT("地图 %d 没有可用于鲁棒对齐的启用节点。"), MapCode));
		return false;
	}

	FLayerPointCacheEntry& NewEntry = LayerPointCache.AddDefaulted_GetRef();
	NewEntry.MapCode = MapCode;
	NewEntry.Manager = Manager;
	NewEntry.MapActor = MapActor;
	NewEntry.LocalLocations.Reserve(OutLocations.Num());
	const FTransform ActorTransform = MapActor->GetActorTransform();
	for (const FVector& WorldLocation : OutLocations)
	{
		NewEntry.LocalLocations.Add(ActorTransform.InverseTransformPosition(WorldLocation));
	}

	OutError = FText::GetEmpty();
	return true;
}

bool AGSSMapShelfGeneratorBase::ComputeRobustLayerOffset(
	const TArray<FVector>& BaseLocations,
	const TArray<FVector>& LayerLocations,
	float Tolerance,
	int32 MinimumInliers,
	FVector2D& OutOffset,
	int32& OutInlierCount) const
{
	OutOffset = FVector2D::ZeroVector;
	OutInlierCount = 0;
	if (BaseLocations.IsEmpty() || LayerLocations.IsEmpty())
	{
		return false;
	}

	const float SafeTolerance = FMath::Max(Tolerance, 1.0f);
	const float InverseTolerance = 1.0f / SafeTolerance;
	// 点数很多时，完整点对投票是 O(N*M) 且会阻塞编辑器。均匀抽样保留整张地图的空间分布，
	// 后续仍用所有点验证内点数，因此不会把抽样数量当作对齐成功依据。
	constexpr int32 MaxVoteSamplesPerMap = 384;
	auto BuildSampleIndices = [](int32 Count, TArray<int32>& OutIndices)
	{
		OutIndices.Reset();
		const int32 SampleCount = FMath::Min(Count, MaxVoteSamplesPerMap);
		OutIndices.Reserve(SampleCount);
		for (int32 SampleIndex = 0; SampleIndex < SampleCount; ++SampleIndex)
		{
			const int32 SourceIndex = (SampleIndex * Count) / SampleCount;
			OutIndices.Add(SourceIndex);
		}
	};
	TArray<int32> BaseSampleIndices;
	TArray<int32> LayerSampleIndices;
	BuildSampleIndices(BaseLocations.Num(), BaseSampleIndices);
	BuildSampleIndices(LayerLocations.Num(), LayerSampleIndices);
	TMap<FIntPoint, int32> OffsetVotes;
	FIntPoint BestBin(0, 0);
	int32 BestVoteCount = 0;

	// 每一对货位点产生一个平移假设；空间量化投票可抵抗额外通道和少量缺失点。
	for (const int32 BaseIndex : BaseSampleIndices)
	{
		const FVector& BaseLocation = BaseLocations[BaseIndex];
		for (const int32 LayerIndex : LayerSampleIndices)
		{
			const FVector& LayerLocation = LayerLocations[LayerIndex];
			const FVector2D Delta(BaseLocation.X - LayerLocation.X, BaseLocation.Y - LayerLocation.Y);
			const FIntPoint Bin(
				FMath::RoundToInt(Delta.X * InverseTolerance),
				FMath::RoundToInt(Delta.Y * InverseTolerance));
			const int32 Votes = ++OffsetVotes.FindOrAdd(Bin);
			if (Votes > BestVoteCount)
			{
				BestVoteCount = Votes;
				BestBin = Bin;
			}
		}
	}

	if (BestVoteCount <= 0)
	{
		return false;
	}

	TArray<float> CandidateX;
	TArray<float> CandidateY;
	for (const int32 BaseIndex : BaseSampleIndices)
	{
		const FVector& BaseLocation = BaseLocations[BaseIndex];
		for (const int32 LayerIndex : LayerSampleIndices)
		{
			const FVector& LayerLocation = LayerLocations[LayerIndex];
			const FVector2D Delta(BaseLocation.X - LayerLocation.X, BaseLocation.Y - LayerLocation.Y);
			const FIntPoint Bin(
				FMath::RoundToInt(Delta.X * InverseTolerance),
				FMath::RoundToInt(Delta.Y * InverseTolerance));
			if (Bin == BestBin)
			{
				CandidateX.Add(Delta.X);
				CandidateY.Add(Delta.Y);
			}
		}
	}

	if (CandidateX.IsEmpty())
	{
		return false;
	}
	CandidateX.Sort();
	CandidateY.Sort();
	OutOffset.X = CandidateX[CandidateX.Num() / 2];
	OutOffset.Y = CandidateY[CandidateY.Num() / 2];

	const float ToleranceSquared = SafeTolerance * SafeTolerance;
	TMap<FIntPoint, TArray<FVector2D>> BaseLocationsByCell;
	BaseLocationsByCell.Reserve(BaseLocations.Num());
	for (const FVector& BaseLocation : BaseLocations)
	{
		const FVector2D BaseXY(BaseLocation.X, BaseLocation.Y);
		BaseLocationsByCell.FindOrAdd(FIntPoint(
			FMath::FloorToInt(BaseXY.X * InverseTolerance),
			FMath::FloorToInt(BaseXY.Y * InverseTolerance))).Add(BaseXY);
	}
	for (const FVector& LayerLocation : LayerLocations)
	{
		const FVector2D AlignedLocation(LayerLocation.X + OutOffset.X, LayerLocation.Y + OutOffset.Y);
		bool bHasInlier = false;
		const FIntPoint Cell(
			FMath::FloorToInt(AlignedLocation.X * InverseTolerance),
			FMath::FloorToInt(AlignedLocation.Y * InverseTolerance));
		for (int32 OffsetX = -1; OffsetX <= 1 && !bHasInlier; ++OffsetX)
		{
			for (int32 OffsetY = -1; OffsetY <= 1 && !bHasInlier; ++OffsetY)
			{
				const TArray<FVector2D>* CellLocations = BaseLocationsByCell.Find(Cell + FIntPoint(OffsetX, OffsetY));
				if (!CellLocations)
				{
					continue;
				}
				for (const FVector2D& BaseLocation : *CellLocations)
				{
					if (FVector2D::DistSquared(AlignedLocation, BaseLocation) <= ToleranceSquared)
					{
						bHasInlier = true;
						break;
					}
				}
			}
		}
		if (bHasInlier)
		{
			++OutInlierCount;
		}
	}

	return OutInlierCount >= FMath::Max(1, MinimumInliers);
}

bool AGSSMapShelfGeneratorBase::ResolveLayerAlignmentOffset(
	const FGSS_AGVMapWarehouseLayerGroup& Group,
	const FGSS_AGVMapLayerMatch& Layer,
	AAGVMapManager* Manager,
	AGVMapActorBase* BaseMapActor,
	AGVMapActorBase* LayerMapActor,
	FVector2D& OutOffset,
	bool& bOutOffsetFromCurrentLayer,
	bool& bOutAlignmentCacheHit,
	FText& OutError)
{
	OutOffset = FVector2D::ZeroVector;
	bOutOffsetFromCurrentLayer = false;
	bOutAlignmentCacheHit = false;
	if (Group.AlignmentMode == EGSS_AGVMapLayerAlignmentMode::ManualOffset)
	{
		// 纯手动模式的数值表示相对底图 Actor 的目标偏移。
		OutOffset = Layer.ManualXYOffset;
		OutError = FText::GetEmpty();
		return true;
	}

	if (Group.AlignmentMode == EGSS_AGVMapLayerAlignmentMode::AnchorNode)
	{
		if (Layer.BaseAnchorNodeCode == 0 || Layer.LayerAnchorNodeCode == 0)
		{
			OutError = FText::FromString(TEXT("节点锚点对齐需要同时配置基础层和本层节点编码。"));
			return false;
		}

		FVector BaseAnchorLocation;
		FVector LayerAnchorLocation;
		FAGVMapInfo BaseMapInfo;
		FAGVMapInfo LayerMapInfo;
		if (!Manager->GetGeneratedNodeWorldLocationByCode(Layer.BaseAnchorNodeCode, BaseAnchorLocation, BaseMapInfo, OutError)
			|| !Manager->GetGeneratedNodeWorldLocationByCode(Layer.LayerAnchorNodeCode, LayerAnchorLocation, LayerMapInfo, OutError))
		{
			return false;
		}
		OutOffset = FVector2D(BaseAnchorLocation.X - LayerAnchorLocation.X, BaseAnchorLocation.Y - LayerAnchorLocation.Y);
		// 锚点差是基于上层地图当前位置计算出的移动修正量。
		bOutOffsetFromCurrentLayer = true;
		if (Layer.bUseManualXYOffset)
		{
			OutOffset += Layer.ManualXYOffset;
		}
		OutError = FText::GetEmpty();
		return true;
	}

	const int32 BaseMapCode = Group.Layers.Num() > 0 ? Group.Layers[0].MapCode : 0;
	if (BaseMapCode == 0 || !BaseMapActor || !LayerMapActor)
	{
		OutError = FText::FromString(TEXT("鲁棒地图对齐缺少有效的底图或上层地图 Actor。"));
		return false;
	}

	// 地图对缓存保存相对底图的局部目标位置，因此底图整体移动、旋转或缩放后仍可复用。
	for (const FLayerPairAlignmentCacheEntry& Entry : LayerPairAlignmentCache)
	{
		if (Entry.BaseMapCode == BaseMapCode
			&& Entry.LayerMapCode == Layer.MapCode
			&& FMath::IsNearlyEqual(Entry.Tolerance, Group.AlignmentTolerance)
			&& Entry.MinimumInliers == Group.MinimumAlignmentInliers
			&& Entry.Manager.Get() == Manager
			&& Entry.BaseMapActor.Get() == BaseMapActor
			&& Entry.LayerMapActor.Get() == LayerMapActor)
		{
			const FVector TargetWorld = BaseMapActor->GetActorTransform().TransformPosition(Entry.TargetPositionInBaseSpace);
			OutOffset = FVector2D(
				TargetWorld.X - LayerMapActor->GetActorLocation().X,
				TargetWorld.Y - LayerMapActor->GetActorLocation().Y);
			bOutOffsetFromCurrentLayer = true;
			bOutAlignmentCacheHit = true;
			if (Layer.bUseManualXYOffset)
			{
				OutOffset += Layer.ManualXYOffset;
			}
			OutError = FText::GetEmpty();
			return true;
		}
	}

	TArray<FVector> BaseLocations;
	TArray<FVector> LayerLocations;
	bool bBasePointCacheHit = false;
	bool bLayerPointCacheHit = false;
	if (!CollectEnabledNodeWorldLocations(BaseMapCode, Manager, BaseMapActor, BaseLocations, bBasePointCacheHit, OutError)
		|| !CollectEnabledNodeWorldLocations(Layer.MapCode, Manager, LayerMapActor, LayerLocations, bLayerPointCacheHit, OutError))
	{
		if (Layer.bUseManualXYOffset)
		{
			// 自动数据不可用时，手动值作为相对底图 Actor 的目标偏移。
			OutOffset = Layer.ManualXYOffset;
			bOutOffsetFromCurrentLayer = false;
			OutError = FText::GetEmpty();
			return true;
		}
		return false;
	}

	int32 InlierCount = 0;
	if (!ComputeRobustLayerOffset(
			BaseLocations,
			LayerLocations,
			Group.AlignmentTolerance,
			Group.MinimumAlignmentInliers,
			OutOffset,
			InlierCount))
	{
		if (Layer.bUseManualXYOffset)
		{
			// 点云差异过大时，手动值作为相对底图 Actor 的目标偏移。
			OutOffset = Layer.ManualXYOffset;
			bOutOffsetFromCurrentLayer = false;
			OutError = FText::GetEmpty();
			return true;
		}
		OutError = FText::FromString(FString::Printf(
			TEXT("地图 %d 与基础地图 %d 的货位点鲁棒对齐内点不足。"),
			Layer.MapCode,
			BaseMapCode));
		return false;
	}

	const FVector LayerActorLocation = LayerMapActor->GetActorLocation();
	const FVector TargetWorldPosition(
		LayerActorLocation.X + OutOffset.X,
		LayerActorLocation.Y + OutOffset.Y,
		BaseMapActor->GetActorLocation().Z);
	FLayerPairAlignmentCacheEntry& NewEntry = LayerPairAlignmentCache.AddDefaulted_GetRef();
	NewEntry.BaseMapCode = BaseMapCode;
	NewEntry.LayerMapCode = Layer.MapCode;
	NewEntry.Tolerance = Group.AlignmentTolerance;
	NewEntry.MinimumInliers = Group.MinimumAlignmentInliers;
	NewEntry.Manager = Manager;
	NewEntry.BaseMapActor = BaseMapActor;
	NewEntry.LayerMapActor = LayerMapActor;
	NewEntry.TargetPositionInBaseSpace = BaseMapActor->GetActorTransform().InverseTransformPosition(TargetWorldPosition);

	// 鲁棒点云差是基于上层地图当前位置计算出的移动修正量。
	bOutOffsetFromCurrentLayer = true;
	if (Layer.bUseManualXYOffset)
	{
		OutOffset += Layer.ManualXYOffset;
	}
	UE_LOG(LogTemp, Verbose, TEXT("AGV shelf map point cache: Base=%s Layer=%s"),
		bBasePointCacheHit ? TEXT("Hit") : TEXT("Miss"),
		bLayerPointCacheHit ? TEXT("Hit") : TEXT("Miss"));
	OutError = FText::GetEmpty();
	return true;
}

void AGSSMapShelfGeneratorBase::BuildPreviewWorldTransformsForResult(
	const FGSS_AGVMapShelfAnalysisResult& Result,
	TArray<FTransform>& OutTransforms) const
{
	BuildPreviewWorldTransforms(Result, OutTransforms);
}

bool AGSSMapShelfGeneratorBase::BeginStagedPreview(FText& OutError)
{
	if (!StagedPreviewInstances)
	{
		OutError = FText::FromString(TEXT("暂存预览组件未初始化。"));
		return false;
	}
	RefreshPreviewShelfMaterial();
	StagedPreviewInstances->ClearInstances();
	StagedPreviewInstances->SetAbsolute(true, true, true);
	StagedPreviewInstances->SetWorldTransform(FTransform::Identity);
	StagedPreviewInstances->SetHiddenInGame(true, true);
	StagedPreviewInstances->SetVisibility(false, true);
	StagedPreviewInstances->UpdateComponentToWorld();
	OutError = FText::GetEmpty();
	return true;
}

bool AGSSMapShelfGeneratorBase::AddStagedPreviewInstance(const FTransform& WorldTransform)
{
	if (!StagedPreviewInstances || WorldTransform.ContainsNaN()
		|| WorldTransform.GetScale3D().GetMin() <= KINDA_SMALL_NUMBER)
	{
		return false;
	}
	StagedPreviewInstances->AddInstance(WorldTransform, true);
	return true;
}

bool AGSSMapShelfGeneratorBase::CommitStagedPreview(FText& OutError)
{
	if (!StagedPreviewInstances || StagedPreviewInstances->GetInstanceCount() <= 0)
	{
		OutError = FText::FromString(TEXT("暂存预览没有可提交的有效实例。"));
		return false;
	}

	if (PreviewInstances)
	{
		PreviewInstances->SetVisibility(false, true);
		PreviewInstances->SetHiddenInGame(true, true);
	}
	Swap(PreviewInstances, StagedPreviewInstances);
	RefreshPreviewShelfMaterial();
	PreviewInstances->SetHiddenInGame(false, true);
	PreviewInstances->SetVisibility(true, true);
	PreviewInstances->UpdateBounds();
	PreviewInstances->MarkRenderStateDirty();

	StagedPreviewInstances->ClearInstances();
	StagedPreviewInstances->SetVisibility(false, true);
	StagedPreviewInstances->SetHiddenInGame(true, true);
	OutError = FText::GetEmpty();
	return true;
}

void AGSSMapShelfGeneratorBase::DiscardStagedPreview()
{
	if (StagedPreviewInstances)
	{
		StagedPreviewInstances->ClearInstances();
		StagedPreviewInstances->SetVisibility(false, true);
		StagedPreviewInstances->SetHiddenInGame(true, true);
	}
}

bool AGSSMapShelfGeneratorBase::BuildStagedAnalysisForMapCode(
	int32 MapCode,
	FGSS_AGVMapShelfAnalysisResult& OutResult,
	FText& OutError)
{
	OutResult = FGSS_AGVMapShelfAnalysisResult();
	if (MapCode <= 0 || !ValidateMapOperationAccess({MapCode}, OutError))
	{
		if (OutError.IsEmpty())
		{
			OutError = FText::FromString(TEXT("暂存分析需要有效的 MapCode。"));
		}
		return false;
	}

	AAGVMapManager* Manager = nullptr;
	if (!ResolveMapManager(Manager, OutError))
	{
		return false;
	}
	FMapData MapData;
	if (!Manager->GetMapDataByCode(MapCode, MapData, OutError))
	{
		return false;
	}

	bool bMapActorSuccess = false;
	FText MapActorError;
	Manager->GetGeneratedMapActorByCode(MapCode, bMapActorSuccess, MapActorError);
	if (!bMapActorSuccess)
	{
		OutError = MapActorError.IsEmpty()
			? FText::FromString(TEXT("暂存分析指定的地图尚未生成。"))
			: MapActorError;
		return false;
	}

	const int32 PreviousMapCode = GenerationParams.MapCode;
	const int32 PreviousAnalysisMapCode = AnalysisMapCode;
	FGSS_AGVMapShelfAnalysisResult PreviousResult = MoveTemp(AnalysisResult);
	GenerationParams.MapCode = MapCode;
	AnalysisMapCode = MapCode;
	const bool bSuccess = BuildAnalysisForMap(MapData, Manager, OutError);
	if (bSuccess)
	{
		OutResult = MoveTemp(AnalysisResult);
	}
	AnalysisResult = MoveTemp(PreviousResult);
	AnalysisMapCode = PreviousAnalysisMapCode;
	GenerationParams.MapCode = PreviousMapCode;
	return bSuccess;
}

void AGSSMapShelfGeneratorBase::CommitStagedAnalysis(
	int32 MapCode,
	const FGSS_AGVMapShelfAnalysisResult& Result)
{
	GenerationParams.MapCode = MapCode;
	AnalysisMapCode = MapCode;
	AnalysisResult = Result;
}

void AGSSMapShelfGeneratorBase::SetWorkflowLastError(const FText& Error)
{
	SetLastError(Error);
}

bool AGSSMapShelfGeneratorBase::ValidateMapOperationAccess(
	const TArray<int32>& MapCodes,
	FText& OutError) const
{
	OutError = FText::GetEmpty();
	return true;
}

bool AGSSMapShelfGeneratorBase::ValidateShelfGenerationStart(FText& OutError) const
{
	OutError = FText::GetEmpty();
	return true;
}

void AGSSMapShelfGeneratorBase::OnPreviewVisualizationUpdated()
{
}

void AGSSMapShelfGeneratorBase::OnGenerationVisualizationUpdated(bool bSuccess)
{
}

void AGSSMapShelfGeneratorBase::OnPreviewVisualizationCleared()
{
}

bool AGSSMapShelfGeneratorBase::ResolveMapManagerForWorkflow(AAGVMapManager*& OutManager, FText& OutError) const
{
	return ResolveMapManager(OutManager, OutError);
}

FVector AGSSMapShelfGeneratorBase::BuildLayerAlignmentTarget(
	FVector BaseActorLocation,
	FVector CurrentLayerActorLocation,
	FVector2D XYOffset,
	float ZOffset,
	bool bOffsetFromCurrentLayer) const
{
	// 自动和锚点模式返回当前位置修正量；纯手动及自动失败兜底返回相对底图的目标偏移。
	FVector TargetLocation = bOffsetFromCurrentLayer ? CurrentLayerActorLocation : BaseActorLocation;
	TargetLocation.X += XYOffset.X;
	TargetLocation.Y += XYOffset.Y;
	TargetLocation.Z = BaseActorLocation.Z + ZOffset;
	return TargetLocation;
}

FTransform AGSSMapShelfGeneratorBase::BuildLayerPreAlignmentTransform(
	const FTransform& BaseTransform,
	const FTransform& LayerTransform) const
{
	FTransform Result = LayerTransform;
	Result.SetRotation(BaseTransform.GetRotation());
	Result.SetScale3D(BaseTransform.GetScale3D());
	return Result;
}

#if WITH_DEV_AUTOMATION_TESTS
FVector AGSSMapShelfGeneratorBase::BuildLayerAlignmentTargetForTest(
	FVector BaseActorLocation,
	FVector CurrentLayerActorLocation,
	FVector2D XYOffset,
	float ZOffset,
	bool bOffsetFromCurrentLayer) const
{
	return BuildLayerAlignmentTarget(
		BaseActorLocation,
		CurrentLayerActorLocation,
		XYOffset,
		ZOffset,
		bOffsetFromCurrentLayer);
}

FTransform AGSSMapShelfGeneratorBase::BuildLayerPreAlignmentTransformForTest(
	const FTransform& BaseTransform,
	const FTransform& LayerTransform) const
{
	return BuildLayerPreAlignmentTransform(BaseTransform, LayerTransform);
}

void AGSSMapShelfGeneratorBase::SetPreviewShelfMaterialForTest(UMaterialInterface* Material)
{
	PreviewShelfMaterial = Material;
	RefreshPreviewShelfMaterial();
}

bool AGSSMapShelfGeneratorBase::DoPreviewComponentsUseMaterialForTest(UMaterialInterface* Material) const
{
	return PreviewInstances && StagedPreviewInstances
		&& PreviewInstances->HasOverrideMaterials()
		&& StagedPreviewInstances->HasOverrideMaterials()
		&& PreviewInstances->GetMaterial(0) == Material
		&& StagedPreviewInstances->GetMaterial(0) == Material;
}
#endif

bool AGSSMapShelfGeneratorBase::AlignConfiguredMapLayer(
	const FGSS_AGVMapWarehouseLayerGroup& Group,
	int32 LayerIndex,
	AAGVMapManager* Manager,
	FText& OutError)
{
	if (!Manager || Group.Layers.Num() < 2 || !Group.Layers.IsValidIndex(LayerIndex) || LayerIndex <= 0
		|| Group.Layers[0].MapCode == 0)
	{
		OutError = FText::FromString(TEXT("单层地图对齐参数无效。"));
		return false;
	}

	const int32 BaseMapCode = Group.Layers[0].MapCode;
	const FGSS_AGVMapLayerMatch& Layer = Group.Layers[LayerIndex];
	if (Layer.MapCode == 0 || Layer.MapCode == BaseMapCode)
	{
		OutError = FText::FromString(TEXT("仓库组上层地图代码无效，不能与基础层重复。"));
		return false;
	}

	bool bBaseMapSuccess = false;
	FText BaseMapError;
	AGVMapActorBase* BaseMapActor = Manager->GetGeneratedMapActorByCode(BaseMapCode, bBaseMapSuccess, BaseMapError);
	if (!bBaseMapSuccess || !BaseMapActor)
	{
		OutError = BaseMapError.IsEmpty() ? FText::FromString(TEXT("仓库组基础层地图尚未生成。")) : BaseMapError;
		return false;
	}

	bool bLayerMapSuccess = false;
	FText LayerMapError;
	AGVMapActorBase* LayerMapActor = Manager->GetGeneratedMapActorByCode(Layer.MapCode, bLayerMapSuccess, LayerMapError);
	if (!bLayerMapSuccess || !LayerMapActor)
	{
		OutError = LayerMapError.IsEmpty()
			? FText::FromString(FString::Printf(TEXT("仓库组地图 %d 尚未生成。"), Layer.MapCode))
			: LayerMapError;
		return false;
	}

#if WITH_EDITOR
	if (GetWorld() && GetWorld()->IsEditorWorld())
	{
		LayerMapActor->Modify();
	}
#endif

	LayerMapActor->SetActorTransform(BuildLayerPreAlignmentTransform(
		BaseMapActor->GetActorTransform(),
		LayerMapActor->GetActorTransform()));

	FVector2D XYOffset;
	bool bOffsetFromCurrentLayer = false;
	bool bAlignmentCacheHit = false;
	if (!ResolveLayerAlignmentOffset(Group, Layer, Manager, BaseMapActor, LayerMapActor,
		XYOffset, bOffsetFromCurrentLayer, bAlignmentCacheHit, OutError))
	{
		return false;
	}

	const float DefaultSpacing = GenerationParams.MapLayerSpacing > KINDA_SMALL_NUMBER
		? GenerationParams.MapLayerSpacing
		: FMath::Max(GenerationParams.LevelHeight, 1.0f);
	const float LayerSpacing = Group.LayerSpacing > KINDA_SMALL_NUMBER ? Group.LayerSpacing : DefaultSpacing;
	const float ZOffset = Layer.bOverrideZOffset ? Layer.ZOffset : LayerSpacing * static_cast<float>(LayerIndex);
	const FVector TargetLocation = BuildLayerAlignmentTarget(
		BaseMapActor->GetActorLocation(), LayerMapActor->GetActorLocation(), XYOffset, ZOffset, bOffsetFromCurrentLayer);
	LayerMapActor->SetActorLocation(TargetLocation);
	UE_LOG(LogTemp, Log, TEXT("AGV shelf map layer aligned: Base=%d Layer=%d OffsetXY=(%.2f, %.2f) OffsetZ=%.2f FromCurrent=%d AlignmentCache=%s Target=(%.2f, %.2f, %.2f) Mode=%d"),
		BaseMapCode, Layer.MapCode, XYOffset.X, XYOffset.Y, ZOffset, bOffsetFromCurrentLayer ? 1 : 0,
		bAlignmentCacheHit ? TEXT("Hit") : TEXT("Miss"), TargetLocation.X, TargetLocation.Y, TargetLocation.Z,
		static_cast<int32>(Group.AlignmentMode));

#if WITH_EDITOR
	if (GetWorld() && GetWorld()->IsEditorWorld())
	{
		LayerMapActor->MarkPackageDirty();
	}
#endif
	OutError = FText::GetEmpty();
	return true;
}

bool AGSSMapShelfGeneratorBase::AlignConfiguredMapLayers(FText& OutError)
{
	AAGVMapManager* Manager = nullptr;
	if (!ResolveMapManager(Manager, OutError))
	{
		SetLastError(OutError);
		return false;
	}
	if (GenerationParams.WarehouseLayerGroups.IsEmpty())
	{
		OutError = FText::FromString(TEXT("没有配置仓库多层地图组。"));
		SetLastError(OutError);
		return false;
	}

	TArray<int32> MapCodes;
	for (const FGSS_AGVMapWarehouseLayerGroup& Group : GenerationParams.WarehouseLayerGroups)
	{
		for (const FGSS_AGVMapLayerMatch& Layer : Group.Layers)
		{
			if (Layer.MapCode > 0)
			{
				MapCodes.AddUnique(Layer.MapCode);
			}
		}
	}
	if (!ValidateMapOperationAccess(MapCodes, OutError))
	{
		SetLastError(OutError);
		return false;
	}

	for (const FGSS_AGVMapWarehouseLayerGroup& Group : GenerationParams.WarehouseLayerGroups)
	{
		if (Group.Layers.Num() < 2 || Group.Layers[0].MapCode == 0)
		{
			OutError = FText::FromString(TEXT("仓库多层地图组必须在 Layers[0] 配置基础层，并至少配置一张上层地图。"));
			SetLastError(OutError);
			return false;
		}
		for (int32 LayerIndex = 1; LayerIndex < Group.Layers.Num(); ++LayerIndex)
		{
			if (!AlignConfiguredMapLayer(Group, LayerIndex, Manager, OutError))
			{
				SetLastError(OutError);
				return false;
			}
		}
	}

	OutError = FText::GetEmpty();
	SetLastError(OutError);
	return true;
}

void AGSSMapShelfGeneratorBase::ClearLayerAlignmentCache()
{
	LayerPointCache.Reset();
	LayerPairAlignmentCache.Reset();
	SetLastError(FText::GetEmpty());
	UE_LOG(LogTemp, Log, TEXT("AGV shelf map layer alignment session cache cleared."));
}

void AGSSMapShelfGeneratorBase::AnalyzeSelectedMapInEditor()
{
	FText Error;
	AnalyzeSelectedMap(Error);
}

void AGSSMapShelfGeneratorBase::PreviewAnalysisInEditor()
{
	FText Error;
	PreviewAnalysis(Error);
}

void AGSSMapShelfGeneratorBase::ConfirmGenerateShelvesInEditor()
{
	FText Error;
	if (!ConfirmGenerateShelves(Error) && !Error.IsEmpty())
	{
		UE_LOG(LogTemp, Warning, TEXT("AGV 货架生成失败：%s"), *Error.ToString());
	}
}

void AGSSMapShelfGeneratorBase::AlignConfiguredMapLayersInEditor()
{
	FText Error;
	AlignConfiguredMapLayers(Error);
}

void AGSSMapShelfGeneratorBase::ClearLayerAlignmentCacheInEditor()
{
	ClearLayerAlignmentCache();
}

void AGSSMapShelfGeneratorBase::ClearGeneratedShelvesInEditor()
{
	ClearGeneratedShelves();
}

void AGSSMapShelfGeneratorBase::ClearPreviewInEditor()
{
	ClearPreview();
}

FGSS_AGVMapShelfAnalysisResult AGSSMapShelfGeneratorBase::GetLastAnalysisResult() const
{
	return AnalysisResult;
}

TArray<FGSS_AGVMapShelfRow> AGSSMapShelfGeneratorBase::GetAnalysisRows() const
{
	return AnalysisResult.Rows;
}

TArray<ASWP_ShelfBase*> AGSSMapShelfGeneratorBase::GetGeneratedShelves() const
{
	TArray<ASWP_ShelfBase*> Result;
	Result.Reserve(GeneratedShelves.Num());
	for (ASWP_ShelfBase* Shelf : GeneratedShelves)
	{
		if (IsValid(Shelf))
		{
			Result.Add(Shelf);
		}
	}
	return Result;
}

TArray<AGSSAGVMapPointActorBase*> AGSSMapShelfGeneratorBase::GetGeneratedMappedActors() const
{
	TArray<AGSSAGVMapPointActorBase*> Result;
	Result.Reserve(GeneratedMappedActors.Num());
	for (AGSSAGVMapPointActorBase* Actor : GeneratedMappedActors)
	{
		if (IsValid(Actor))
		{
			Result.Add(Actor);
		}
	}
	return Result;
}

void AGSSMapShelfGeneratorBase::SetAnalysisRows(const TArray<FGSS_AGVMapShelfRow>& InRows)
{
	AnalysisResult.Rows = InRows;
	AnalysisResult.ShelfRowCount = InRows.Num();
}

FText AGSSMapShelfGeneratorBase::GetLastError() const
{
	return LastError;
}

bool AGSSMapShelfGeneratorBase::IsGenerating() const
{
	return bGenerationActive;
}

float AGSSMapShelfGeneratorBase::GetGenerationProgress() const
{
	return GenerationProgressPercent;
}

void AGSSMapShelfGeneratorBase::SetLastError(const FText& Error)
{
	LastError = Error;
}
