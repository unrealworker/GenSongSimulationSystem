// Fill out your copyright notice in the Description page of Project Settings.


#include "AGVFunctionLibrary.h"
#include <cmath>

// 计算二项式系数
int32 BinomialCoefficient(int32 n, int32 k)
{
	if (k == 0 || k == n)
		return 1;
	if (k > n)
		return 0;
	int32 result = 1;
	for (int32 i = 1; i <= k; ++i)
	{
		result *= (n - (k - i));
		result /= i;
	}
	return result;
}

TArray<FVector> UAGVFunctionLibrary::GenerateBezierCurvePoints(const TArray<FVector>& ControlPoints, int32 NumPoints)
{
	TArray<FVector> CurvePoints;
	int32 n = ControlPoints.Num() - 1;

	for (int32 p = 0; p < NumPoints; ++p)
	{
		float t = static_cast<float>(p) / (NumPoints - 1);
		FVector Point(0.f, 0.f, 0.f);
		for (int32 i = 0; i <= n; ++i)
		{
			int32 binomial = BinomialCoefficient(n, i);
			float factor = binomial * std::pow(1 - t, n - i) * std::pow(t, i);
			Point += factor * ControlPoints[i];
		}
		CurvePoints.Add(Point);
	}

	return CurvePoints;
}
bool UAGVFunctionLibrary::IsStringArrayChanged(UObject* WorldContextObject, const TArray<FString>& CurrentArray, TArray<FString>& OldArray)
{
	// 第一步：检查当前数组是否为空，空则直接返回false
	if (CurrentArray.IsEmpty())
	{
		return false;
	}

	// 第二步：快速对比元素数量（优先排除无变化场景）
	if (CurrentArray.Num() != OldArray.Num())
	{
		OldArray = CurrentArray; // 自动更新旧状态
		return true;
	}

	// 第三步：逐元素对比字符串内容
	for (int32 i = 0; i < CurrentArray.Num(); ++i)
	{
		if (CurrentArray[i] != OldArray[i])
		{
			OldArray = CurrentArray; // 自动更新旧状态
			return true;
		}
	}

	// 数组无变化
	return false;
}




// NURBS实现
UAGVFunctionLibrary::FNURBS::FNURBS()
{
  
}

void UAGVFunctionLibrary::FNURBS::SetControlPoints(const TArray<FNURBSVector2D>& InControlPoints)
{
    if (InControlPoints.Num() < Order)
    {
        return;
    }
    
    ControlPoles = InControlPoints;
    Knots.Empty();
    
    int32 n = ControlPoles.Num();
    int32 m = n + Order;
    
    // 生成均匀节点向量
    for (int32 i = 0; i < m; i++)
    {
        if (i < Order)
        {
            Knots.Add(0.0);
        }
        else if (i < n)
        {
            Knots.Add(static_cast<double>(i - Order + 1));
        }
        else
        {
            Knots.Add(static_cast<double>(n - Order + 1));
        }
    }
}

int32 UAGVFunctionLibrary::FNURBS::FindSpan(double Knot) const
{
    int32 n = ControlPoles.Num() - 1;
    
    // 特殊情况
    if (Knot >= Knots[n + 1]) return n;
    if (Knot <= Knots[Order - 1]) return Order - 1;
    
    // 二分查找
    int32 low = Order - 1;
    int32 high = n + 1;
    int32 mid = (low + high) / 2;
    
    while (Knot < Knots[mid] || Knot >= Knots[mid + 1])
    {
        if (Knot < Knots[mid])
            high = mid;
        else
            low = mid;
        
        mid = (low + high) / 2;
    }
    
    return mid;
}

FNURBSVector2D UAGVFunctionLibrary::FNURBS::DeBoor(double Knot) const
{
    int32 span = FindSpan(Knot);
    
    // 创建一个工作数组
    TArray<FNURBSVector2D> temp;
    for (int32 i = 0; i < Order; i++)
    {
        temp.Add(ControlPoles[span - Order + 1 + i]);
    }
    
    // 执行De Boor算法
    for (int32 level = 1; level < Order; level++)
    {
        for (int32 i = 0; i < Order - level; i++)
        {
            double alpha = (Knot - Knots[span - Order + 1 + level + i]) / 
                          (Knots[span + 1 + i] - Knots[span - Order + 1 + level + i]);
            
            temp[i] = temp[i] * (1.0 - alpha) + temp[i + 1] * alpha;
        }
    }
    
    return temp[0];
}

bool UAGVFunctionLibrary::FNURBS::IsFlat(const FNURBSVector2D& P1, const FNURBSVector2D& P2, 
                                        const FNURBSVector2D& P3, double ToleranceSq) const
{
    // 计算点到线段(P1, P3)的距离平方
    double area = FMath::Abs((P2.X - P1.X) * (P3.Y - P1.Y) - (P2.Y - P1.Y) * (P3.X - P1.X));
    double baseSq = (P3 - P1).LengthSquared();
    
    if (baseSq < 1e-12)
        return true;
        
    double distanceSq = (area * area) / baseSq;
    return distanceSq <= ToleranceSq;
}

void UAGVFunctionLibrary::FNURBS::RecursiveSubdivide(
    const FNURBSVector2D& StartPoint, double StartKnot,
    const FNURBSVector2D& EndPoint, double EndKnot,
    TArray<FNURBSVector2D>& Result,
    double ChordErrorSq, double MaxLenSq) const
{
    double midKnot = (StartKnot + EndKnot) * 0.5;
    FNURBSVector2D midPoint = DeBoor(midKnot);
    
    // 检查是否满足停止条件
    double segmentLenSq = (EndPoint - StartPoint).LengthSquared();
    
    // 强制细分
    if (segmentLenSq > MaxLenSq)
    {
        RecursiveSubdivide(StartPoint, StartKnot, midPoint, midKnot, Result, ChordErrorSq, MaxLenSq);
        RecursiveSubdivide(midPoint, midKnot, EndPoint, EndKnot, Result, ChordErrorSq, MaxLenSq);
        return;
    }
    
    // 检查弦高误差
    if (IsFlat(StartPoint, midPoint, EndPoint, ChordErrorSq))
    {
        Result.Add(EndPoint);
    }
    else
    {
        RecursiveSubdivide(StartPoint, StartKnot, midPoint, midKnot, Result, ChordErrorSq, MaxLenSq);
        RecursiveSubdivide(midPoint, midKnot, EndPoint, EndKnot, Result, ChordErrorSq, MaxLenSq);
    }
}

TArray<FNURBSVector2D> UAGVFunctionLibrary::FNURBS::ConvertToPolyline(double ChordError, double MaxSegmentLength)
{
    TArray<FNURBSVector2D> result;
    
    if (ControlPoles.Num() < Order || Knots.Num() == 0)
    {
        return result;
    }
    
    double startKnot = Knots[Order - 1];
    double endKnot = Knots[ControlPoles.Num()];
    
    FNURBSVector2D startPoint = DeBoor(startKnot);
    FNURBSVector2D endPoint = DeBoor(endKnot);
    
    result.Add(startPoint);
    
    double chordErrorSq = ChordError * ChordError;
    double maxLenSq = MaxSegmentLength * MaxSegmentLength;
    
    RecursiveSubdivide(startPoint, startKnot, endPoint, endKnot, result, chordErrorSq, maxLenSq);
    
    return result;
}

// 公开的蓝图函数
TArray<FVector> UAGVFunctionLibrary::GenerateNURBSPoints(
    const TArray<FVector>& ControlPoints,
    double ChordError,
    double MaxSegmentLength)
{
    TArray<FVector> result;
    
    // 检查输入
    if (ControlPoints.Num() < 4)
    {
        UE_LOG(LogTemp, Warning, TEXT("Need at least 4 control points for NURBS curve!"));
        return result;
    }
    
    if (ChordError <= 0.0)
    {
        ChordError = 0.01;
    }
    
    if (MaxSegmentLength <= 0.0)
    {
        MaxSegmentLength = 1000.0;
    }
    
    // 提取公共Z值
    float commonZ = ControlPoints[0].Z;
    
    // 将3D控制点转换为2D
    TArray<FNURBSVector2D> controlPoints2D;
    for (const FVector& point : ControlPoints)
    {
        controlPoints2D.Add(FNURBSVector2D(point.X, point.Y));
    }
    
    // 创建NURBS曲线并计算拟合点
    FNURBS nurbs;
    nurbs.SetControlPoints(controlPoints2D);
    
    TArray<FNURBSVector2D> polyline2D = nurbs.ConvertToPolyline(ChordError, MaxSegmentLength);
    
    // 将2D点转换回3D，恢复Z值
    for (const FNURBSVector2D& point2D : polyline2D)
    {
        result.Add(FVector(point2D.X, point2D.Y, commonZ));
    }
    
    return result;
}