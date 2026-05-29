// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "EditorActorParamComponent.generated.h"

USTRUCT(BlueprintType)
struct GS_SIMULATIONSYSTEM_API FGSS_EditorActorParamInfo
{
	GENERATED_BODY()
	//唯一ID
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "EditorActorParam")
	FString UniqueID_UnixTime = "";
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "EditorActorParam")
	FString Name ="";
	//配置表中的Row
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "EditorActorParam")
	FString DT_Row = "";
	//是否有效，可能进入删除缓冲区
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "EditorActorParam")
	bool IsValidInWorld  = true;
};

UCLASS(ClassGroup=(Custom), meta=(BlueprintSpawnableComponent))
class GS_SIMULATIONSYSTEM_API UEditorActorParamComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	// Sets default values for this component's properties
	UEditorActorParamComponent();
	
	UFUNCTION(BlueprintCallable,Category = "EditorActorParamComponent")
	void Init(const FString& Name,const FString DT_UniqueID, FString& UniqueIDUnixTime);
	
	UFUNCTION(BlueprintPure,Category = "EditorActorParamComponent")
	FGSS_EditorActorParamInfo GetParam();
	
	UFUNCTION(BlueprintPure,Category = "EditorActorParamComponent")
	FString GetCustomParam(const FString& Key,bool& IsValid) const;
	
	UFUNCTION(BlueprintCallable,Category = "EditorActorParamComponent")
	void SetCustomParam(const FString& Key,const FString& Value);
	
	//初始化自定义参数，补齐自定义参数字段，不会覆盖已有参数
	UFUNCTION(BlueprintCallable,Category = "EditorActorParamComponent")
	TMap<FString,FString> InitCustomParam(TMap<FString,FString> InCustomParam);
	
	UFUNCTION(BlueprintCallable,Category = "EditorActorParamComponent")
	void SetBindMapPoint(const FString& BindMapPoint);
	
	UFUNCTION(BlueprintCallable,Category = "EditorActorParamComponent")
	void SetIsValidInWorld(bool InIsValid);
protected:
	// Called when the game starts
	virtual void BeginPlay() override;
	
	//编辑对象基础参数
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "EditorActorParam", meta = (AllowPrivateAccess = "true"))
	FGSS_EditorActorParamInfo ParamInfo;
	//编辑对象自定义参数
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "EditorActorParam", meta = (AllowPrivateAccess = "true"))
	TMap<FString,FString> CustomParam;
public:
	// Called every frame
	virtual void TickComponent(float DeltaTime, ELevelTick TickType,FActorComponentTickFunction* ThisTickFunction) override;
};
