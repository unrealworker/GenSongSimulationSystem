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
	//类型唯一ID,用于查找配置类型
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
