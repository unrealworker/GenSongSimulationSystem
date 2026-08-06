#pragma once
#include "CoreMinimal.h"
#include "Engine/DataTable.h"
#include "GameFramework/Actor.h"
#include "GS_Enum.h"
#include "GS_Struct.generated.h"

//*********编辑对象相关结构***************************************************************************//
#pragma region EditorActorStruct
//Runtime下，可编辑对象属性
USTRUCT(BlueprintType)
struct GS_SIMULATIONSYSTEM_API FGSS_RuntimeEditorActorData : public FTableRowBase
{
	GENERATED_BODY()
	//CodeID,用于AGV模型数据匹配
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "RuntimeEditorActor")
	FString CodeID = "";
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "RuntimeEditorActor")
	FName ActorName = "";
	//所属类型
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "RuntimeEditorActor")
	EGSS_EditorActorType ActorType = EGSS_EditorActorType::Buildings;
	//备注类别
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "RuntimeEditorActor")
	FString RemarkType = "";
	//图标
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "RuntimeEditorActor")
	UTexture2D* Icon = nullptr;
	//编辑对象的类
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "RuntimeEditorActor")
	TSubclassOf<AActor> EditorActorClass;
	//是否显示在编辑菜单
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "RuntimeEditorActor")
	bool bIsInEditorMenu = true;
};
 
//Runtime下，可编辑对象类别属性
USTRUCT(BlueprintType)
struct GS_SIMULATIONSYSTEM_API FGSS_ActorTypeMenuData : public FTableRowBase
{
	GENERATED_BODY()
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "RuntimeEditorActor")
	FName ActorName = "";
	//所属类型
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "RuntimeEditorActor")
	EGSS_EditorActorType ActorType = EGSS_EditorActorType::Buildings;
	//默认图标
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "RuntimeEditorActor")
	UTexture2D* DefaultIcon = nullptr;
	//选中图标
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "RuntimeEditorActor")
	UTexture2D* SelectedIcon = nullptr;
};
# pragma endregion

//*********存储信息数据结构***************************************************************************//
#pragma region SavedMessageStructs

//建筑存储数据信息
USTRUCT(BlueprintType)
struct GS_SIMULATIONSYSTEM_API FGSS_SavedMessage_EditorActor
{
	GENERATED_BODY()
	//类型唯一ID,用于查找配置类型
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "RuntimeEditorActor")
	FString TypeUniqueID = "";
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "RuntimeEditorActor")
	FTransform Transform = FTransform::Identity;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "RuntimeEditorActor")
	TMap<FString,FString> CustomMessage;
};

//图片存储数据信息
USTRUCT(BlueprintType)
struct GS_SIMULATIONSYSTEM_API FGSS_SavedImageData
{
	GENERATED_BODY()
	//图片格式，例如 PNG、JPG
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SavedImageData")
	FString Format = TEXT("PNG");
	//压缩后的图片字节数据
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	TArray<uint8> ImageBytes;
};

//AGV地图配置
USTRUCT(BlueprintType)
struct GS_SIMULATIONSYSTEM_API FGSS_SavedAGVMapConfigInfo
{
	GENERATED_BODY()
	
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SavedAGVMap")
	FVector WorldLocation = FVector::ZeroVector;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SavedAGVMap")
	FRotator WorldRotator = FRotator::ZeroRotator;
};

//AGV地图存储数据列表
USTRUCT(BlueprintType)
struct GS_SIMULATIONSYSTEM_API FGSS_SavedAGVMapInfo
{
	GENERATED_BODY()
	
	//地图路径
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SavedAGVMap")
	FString MapFilePath;
	//子地图的配置信息
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SavedAGVMap")
	TMap<int32,FGSS_SavedAGVMapConfigInfo> MapCodeConfig;
};

//编辑对象存储数据列表
USTRUCT(BlueprintType)
struct GS_SIMULATIONSYSTEM_API FGSS_SavedMessageList
{
	GENERATED_BODY()
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SavedMessageList")
	FString SceneName;
	
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SavedMessageList")
	int64 SavedTimeUnix = 0;
	
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SavedMessageList")
	FGSS_SavedImageData SavedIcon; 
	
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SavedMessageList")
	FGSS_SavedAGVMapInfo SavedAGVMap;
	
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SavedMessageList")
	TArray<FGSS_SavedMessage_EditorActor> EditorActorList;
	//厂房模型的变换
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SavedMessageList")
	FTransform FactoryBuildTransform = FTransform(FRotator::ZeroRotator,FVector::ZeroVector,FVector::ZeroVector);
	
};
#pragma endregion
