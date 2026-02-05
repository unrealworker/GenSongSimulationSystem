// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "AGVFunctionLibrary.generated.h"


USTRUCT(BlueprintType)
struct FNURBSVector2D
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "NURBS")
	double X;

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
/**
 * 
 */
UCLASS()
class SMARTAGVPLATFORM_API UAGVFunctionLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()
	
public:
	//根据控制点来生成贝塞尔曲线的点
	UFUNCTION(BlueprintCallable, Category = "BezierCurve")
	static TArray<FVector> GenerateBezierCurvePoints(const TArray<FVector>& ControlPoints, int32 NumPoints);
	
	/**
	 * 检查String数组是否发生变化（空数组直接返回false）
	 * @param WorldContextObject  世界上下文（蓝图调用必备）
	 * @param CurrentArray        当前要检查的数组（为空则直接返回false）
	 * @param OldArray            保存旧状态的数组（会自动更新，需传入持久化变量）
	 * @return                    数组是否发生变化
	 */
	UFUNCTION(BlueprintCallable, meta = (WorldContext = "WorldContextObject"))
	static bool IsStringArrayChanged(UObject* WorldContextObject, const TArray<FString>& CurrentArray, UPARAM(ref) TArray<FString>& OldArray);



	
public:
	/**
	 * 生成NURBS曲线拟合点
	 * @param ControlPoints 控制点数组（所有点Z值相同）
	 * @param ChordError 弦高误差，控制拟合精度
	 * @param MaxSegmentLength 最大线段长度
	 * @return 拟合后的点数组
	 */
	UFUNCTION(BlueprintCallable, Category = "NURBS|Curve")
	static TArray<FVector> GenerateNURBSPoints(
		const TArray<FVector>& ControlPoints,
		double ChordError = 0.01,
		double MaxSegmentLength = 1000.0
	);

private:
	// NURBS曲线类
	class FNURBS
	{
	public:
		FNURBS();
        
		// 设置控制点并生成节点向量
		void SetControlPoints(const TArray<FNURBSVector2D>& ControlPoints);
        
		// 根据弦高误差将NURBS曲线转换为折线
		TArray<FNURBSVector2D> ConvertToPolyline(double ChordError, double MaxSegmentLength);
        
	private:
		// 基础参数
		static constexpr int32 Order = 4;  // 4阶NURBS
		TArray<double> Knots;              // 节点向量
		TArray<FNURBSVector2D> ControlPoles; // 控制点
        
		// 找到节点所在的区间
		int32 FindSpan(double Knot) const;
        
		// De Boor算法计算曲线上一点
		FNURBSVector2D DeBoor(double Knot) const;
        
		// 细分算法
		void RecursiveSubdivide(const FNURBSVector2D& StartPoint, double StartKnot,
								const FNURBSVector2D& EndPoint, double EndKnot,
								TArray<FNURBSVector2D>& Result,
								double ChordErrorSq, double MaxLenSq) const;
        
		// 判断三点是否近似共线（用于简化递归）
		bool IsFlat(const FNURBSVector2D& P1, const FNURBSVector2D& P2, 
				   const FNURBSVector2D& P3, double ToleranceSq) const;
	};
};
