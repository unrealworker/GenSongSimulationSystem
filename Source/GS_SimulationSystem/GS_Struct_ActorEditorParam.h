#pragma once
#include "CoreMinimal.h"
#include "Engine/DataTable.h"
#include "GameFramework/Actor.h"
#include "GS_Struct_ActorEditorParam.generated.h"

//结构基类
USTRUCT(BlueprintType)
struct GS_SIMULATIONSYSTEM_API FGSS_EditorParamBaseInfo
{
	GENERATED_BODY()
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GSS_ActorEditorParam")
	TMap<FString,FString> PropertyNameMap;
};
//输送线编辑参数结构
USTRUCT(BlueprintType)
struct GS_SIMULATIONSYSTEM_API FGSS_ConveyorEditorParamInfo : public FGSS_EditorParamBaseInfo
{
	GENERATED_BODY()
	//Group-第一个分组
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GSS_ActorEditorParam")
	FName GroupTitleName = "DefaultGroupName";
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GSS_ActorEditorParam")
	float Length = 300.;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GSS_ActorEditorParam")
	float Width = 160.;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GSS_ActorEditorParam")
	float Height = 87.;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GSS_ActorEditorParam")
	int32 Number = 1;
	//Group-第二个分组
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GSS_ActorEditorParam")
	FName GroupTitleName1 = "DefaultGroupName";
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GSS_ActorEditorParam")
	TArray<int32> CodeList;
};

//堆垛机关联货架编辑参数结构
USTRUCT(BlueprintType)
struct GS_SIMULATIONSYSTEM_API FGSS_SCShelfEditorParamInfo : public FGSS_EditorParamBaseInfo
{
	GENERATED_BODY()

	FGSS_SCShelfEditorParamInfo()
	{
		PropertyNameMap.Add(TEXT("LineNum"), TEXT("货架排号"));
	}
	
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GSS_ActorEditorParam")
	int32 LineNum = 1;
};
//直线堆垛机编辑参数结构
USTRUCT(BlueprintType)
struct GS_SIMULATIONSYSTEM_API FGSS_SLStackerCraneEditorParamInfo : public FGSS_EditorParamBaseInfo
{
	GENERATED_BODY()
	
	//Group-第一个分组
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GSS_ActorEditorParam")
	FName GroupTitleName = "DefaultGroupName";
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GSS_ActorEditorParam")
	int32 Code = 0;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GSS_ActorEditorParam")
	float Length = 300.;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GSS_ActorEditorParam")
	float Height = 1000.;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GSS_ActorEditorParam")
	int32 ColumnNum = 1;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GSS_ActorEditorParam")
	int32 LayerNum = 8;
	//默认物料占比
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GSS_ActorEditorParam")
	float DefaultPackageRate = 0.5;
	
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GSS_ActorEditorParam")
	FName GroupTitleNameAnima = "AnimationGroup";
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GSS_ActorEditorParam")
	float MoveSpeed = 400.;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GSS_ActorEditorParam")
	float InPackageTime = 6.;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GSS_ActorEditorParam")
	float OutPackageTime = 6.;
	
	
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GSS_ActorEditorParam")
	FName GroupTitleName1 = "DefaultGroupName";
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GSS_ActorEditorParam")
	bool EnableShelf_Shelf1Param = true;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GSS_ActorEditorParam")
	FGSS_SCShelfEditorParamInfo Shelf1Param;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GSS_ActorEditorParam")
	bool EnableShelf_Shelf2Param = true;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GSS_ActorEditorParam")
	FGSS_SCShelfEditorParamInfo Shelf2Param;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GSS_ActorEditorParam")
	bool EnableShelf_Shelf3Param = true;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GSS_ActorEditorParam")
	FGSS_SCShelfEditorParamInfo Shelf3Param;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GSS_ActorEditorParam")
	bool EnableShelf_Shelf4Param = true;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GSS_ActorEditorParam")
	FGSS_SCShelfEditorParamInfo Shelf4Param;
	
};
