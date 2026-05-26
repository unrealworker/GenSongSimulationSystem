#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "AGVMapBlueprintLibrary.generated.h"

USTRUCT(BlueprintType)
struct FNURBSVector2D
{
	GENERATED_BODY()

	/** 二维向量的 X 坐标。 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "NURBS")
	double X;

	/** 二维向量的 Y 坐标。 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "NURBS")
	double Y;

	FNURBSVector2D() : X(0.0), Y(0.0) {}
	FNURBSVector2D(double InX, double InY) : X(InX), Y(InY) {}

	double Length() const { return FMath::Sqrt(X * X + Y * Y); }
	double LengthSquared() const { return X * X + Y * Y; }

	FNURBSVector2D operator+(const FNURBSVector2D& Other) const
	{
		return FNURBSVector2D(X + Other.X, Y + Other.Y);
	}

	FNURBSVector2D operator-(const FNURBSVector2D& Other) const
	{
		return FNURBSVector2D(X - Other.X, Y - Other.Y);
	}

	FNURBSVector2D operator*(double Scalar) const
	{
		return FNURBSVector2D(X * Scalar, Y * Scalar);
	}

	FNURBSVector2D operator/(double Scalar) const
	{
		return FNURBSVector2D(X / Scalar, Y / Scalar);
	}

	bool operator==(const FNURBSVector2D& Other) const
	{
		return FMath::Abs(X - Other.X) < 1e-7 && FMath::Abs(Y - Other.Y) < 1e-7;
	}

	bool operator!=(const FNURBSVector2D& Other) const
	{
		return !(*this == Other);
	}
};

UCLASS()
class GSDTTOOLSPLGIN_API UAGVMapBlueprintLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	/** 在两个向量之间按 Alpha 进行线性插值，Alpha 会被限制到 0 到 1。 */
	UFUNCTION(BlueprintPure, Category = "GSDT Tools|AGVMap|Math")
	static FVector LerpVector(const FVector& A, const FVector& B, float Alpha);

	/** 使用指定位置创建一个无旋转、单位缩放的 Transform。 */
	UFUNCTION(BlueprintPure, Category = "GSDT Tools|AGVMap|Math")
	static FTransform MakeLocationTransform(const FVector& Location);

	/** 根据编码和楼层生成稳定的字符串 Key。 */
	UFUNCTION(BlueprintPure, Category = "GSDT Tools|AGVMap|Math")
	static FString MakeMapKey(int64 Code, int32 Floor);

	/** 将 Alpha 限制到 0 到 1 范围。 */
	UFUNCTION(BlueprintPure, Category = "GSDT Tools|AGVMap|Math")
	static float ClampAlpha(float Alpha);

	/** 计算两个世界坐标点的二维距离，忽略 Z 值。 */
	UFUNCTION(BlueprintPure, Category = "GSDT Tools|AGVMap|Math")
	static float Distance2D(const FVector& A, const FVector& B);

	/** 根据位置数组获取近似包围中心、四个边界参考点和最大跨度。 */
	UFUNCTION(BlueprintCallable, Category = "GSDT Tools|AGVMap|Location")
	static FVector FindQuadrilateralCenterFromLocations(
		const TArray<FVector>& Locations,
		TArray<FVector>& OutFourPoints,
		float& OutMaxExtent);

	/** 判断目标路线编码是否存在于数组中，同时支持反向编码匹配，例如 1001_1002 与 1002_1001。 */
	UFUNCTION(BlueprintPure, Category = "GSDT Tools|AGVMap|Route")
	static bool IsRouteCodeInArray(
		const FString& TargetCode,
		const TArray<FString>& CodeArray,
		const FString& Separator = TEXT("_"));

	/** 将相邻节点编码转换为地图 road code 数组，公式为 startnode * 1000000 + endnode。 */
	UFUNCTION(BlueprintPure, Category = "GSDT Tools|AGVMap|Route")
	static TArray<int64> ConvertNodeCodesToRoadCodes(const TArray<int32>& NodeCodes);

	/** 按指定间隔采样位置数组，始终保留首尾点。 */
	UFUNCTION(BlueprintCallable, Category = "GSDT Tools|AGVMap|Array")
	static TArray<FVector> SampleLocationArray(
		const TArray<FVector>& InLocations,
		int32 Factor);

	/** 根据控制点生成指定数量的贝塞尔曲线采样点。 */
	UFUNCTION(BlueprintCallable, Category = "GSDT Tools|AGVMap|Curve")
	static TArray<FVector> GenerateBezierCurvePoints(
		const TArray<FVector>& ControlPoints,
		int32 NumPoints);

	/** 比较当前字符串数组和旧数组是否不同；如果不同会自动更新旧数组。空数组直接返回 false。 */
	UFUNCTION(BlueprintCallable, Category = "GSDT Tools|AGVMap|Array", meta = (WorldContext = "WorldContextObject"))
	static bool IsStringArrayChanged(
		UObject* WorldContextObject,
		const TArray<FString>& CurrentArray,
		UPARAM(ref) TArray<FString>& OldArray);

	/** 根据控制点生成 NURBS 曲线拟合点。控制点数量至少需要 4 个。 */
	UFUNCTION(BlueprintCallable, Category = "GSDT Tools|AGVMap|Curve")
	static TArray<FVector> GenerateNURBSPoints(
		const TArray<FVector>& ControlPoints,
		double ChordError = 0.01,
		double MaxSegmentLength = 1000.0);

private:
	/**
	 * 拆分路线编码并生成反向编码。
	 * @param SourceCode 原始路线编码。
	 * @param Separator 起终点编码分隔符。
	 * @param OutReversedCode 输出反向路线编码。
	 * @return 拆分并生成成功时返回 true。
	 */
	static bool SplitCodeAndGenerateReversed(
		const FString& SourceCode,
		const FString& Separator,
		FString& OutReversedCode);

	class FNURBS
	{
	public:
		/** 创建 NURBS 曲线计算器。 */
		FNURBS();

		/** 设置 NURBS 控制点。ControlPoints 为二维控制点数组。 */
		void SetControlPoints(const TArray<FNURBSVector2D>& ControlPoints);

		/** 将 NURBS 曲线转换为折线点。ChordError 为弦高误差，MaxSegmentLength 为最大线段长度。 */
		TArray<FNURBSVector2D> ConvertToPolyline(double ChordError, double MaxSegmentLength);

	private:
		static constexpr int32 Order = 4;
		TArray<double> Knots;
		TArray<FNURBSVector2D> ControlPoles;

		/** 查找指定节点值所在的节点区间。 */
		int32 FindSpan(double Knot) const;

		/** 使用 De Boor 算法计算指定节点值对应的曲线点。 */
		FNURBSVector2D DeBoor(double Knot) const;

		/** 递归细分曲线段，直到满足误差或最大线段长度要求。 */
		void RecursiveSubdivide(
			const FNURBSVector2D& StartPoint,
			double StartKnot,
			const FNURBSVector2D& EndPoint,
			double EndKnot,
			TArray<FNURBSVector2D>& Result,
			double ChordErrorSq,
			double MaxLenSq) const;

		/** 判断三点近似曲线段是否足够平直。 */
		bool IsFlat(const FNURBSVector2D& P1, const FNURBSVector2D& P2, const FNURBSVector2D& P3, double ToleranceSq) const;
	};
};
