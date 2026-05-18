#pragma once
#include "CoreMinimal.h"
#include "Engine/DataTable.h"
#include "GameFramework/Actor.h"
#include "GS_Enum.h"
#include "GS_Struct.generated.h"

//Runtime下，可编辑对象属性
USTRUCT(BlueprintType)
struct GS_SIMULATIONSYSTEM_API FGSS_RuntimeEditorActorData : public FTableRowBase
{
	GENERATED_BODY()
	//唯一ID,用于查找配置
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "RuntimeEditorActor")
	int32 UniqueID = 0;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "RuntimeEditorActor")
	FName ActorName = "";
	//所属类型
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "RuntimeEditorActor")
	EGSS_EditorActorType ActorType;
	//备注类别
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "RuntimeEditorActor")
	FString RemarkType = "";
	//图标
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "RuntimeEditorActor")
	UTexture2D* Icon = nullptr;
	//编辑对象的类
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "RuntimeEditorActor")
	TSubclassOf<AActor> EditorActorClass;
	
};

//Runtime下，可编辑对象类别属性
USTRUCT(BlueprintType)
struct GS_SIMULATIONSYSTEM_API FGSS_ActorTypeMenuData : public FTableRowBase
{
	GENERATED_BODY()
	//唯一ID,用于查找配置
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "RuntimeEditorActor")
	int32 UniqueID = 0;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "RuntimeEditorActor")
	FName ActorName = "";
	//所属类型
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "RuntimeEditorActor")
	EGSS_EditorActorType ActorType;
	//默认图标
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "RuntimeEditorActor")
	UTexture2D* DefaultIcon = nullptr;
	//选中图标
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "RuntimeEditorActor")
	UTexture2D* SelectedIcon = nullptr;
};
