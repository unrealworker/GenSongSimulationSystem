// Fill out your copyright notice in the Description page of Project Settings.


#include "../Library/GSSS_FunctionLibrary.h"
#include <cmath>
#include "Components/ActorComponent.h"
#include "Components/MeshComponent.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/UnrealType.h"


//拷贝Actor所用函数功能
namespace
{
    static bool ShouldDuplicateReferencedObject(const UObject* ReferencedObject, const UObject* SourceOwner)
    {
        if (!IsValid(ReferencedObject) || !IsValid(SourceOwner))
        {
            return false;
        }

        if (ReferencedObject->IsA<AActor>() || ReferencedObject->IsA<UActorComponent>())
        {
            return false;
        }

        return ReferencedObject->GetOuter() == SourceOwner
            || ReferencedObject->HasAnyFlags(RF_DefaultSubObject)
            || ReferencedObject->GetClass()->HasAnyClassFlags(CLASS_EditInlineNew);
    }

    static UObject* DuplicateReferencedObject(
        UObject* ReferencedObject,
        UObject* NewOwner,
        TMap<const UObject*, UObject*>& DuplicatedObjectMap);

    static void DuplicateInstancedObjectProperties(
        UObject* SourceObject,
        UObject* TargetObject,
        TMap<const UObject*, UObject*>& DuplicatedObjectMap)
    {
        if (!IsValid(SourceObject) || !IsValid(TargetObject))
        {
            return;
        }

        for (TFieldIterator<FProperty> PropertyIt(SourceObject->GetClass(), EFieldIterationFlags::IncludeSuper); PropertyIt; ++PropertyIt)
        {
            FProperty* Property = *PropertyIt;
            if (Property == nullptr)
            {
                continue;
            }

            if (FObjectProperty* ObjectProperty = CastField<FObjectProperty>(Property))
            {
                UObject* SourceValue = ObjectProperty->GetObjectPropertyValue_InContainer(SourceObject);
                if (!ShouldDuplicateReferencedObject(SourceValue, SourceObject))
                {
                    continue;
                }

                UObject* NewValue = DuplicateReferencedObject(SourceValue, TargetObject, DuplicatedObjectMap);
                if (IsValid(NewValue))
                {
                    ObjectProperty->SetObjectPropertyValue_InContainer(TargetObject, NewValue);
                }
                continue;
            }

            if (FArrayProperty* ArrayProperty = CastField<FArrayProperty>(Property))
            {
                FObjectProperty* InnerObjectProperty = CastField<FObjectProperty>(ArrayProperty->Inner);
                if (InnerObjectProperty == nullptr)
                {
                    continue;
                }

                FScriptArrayHelper SourceArrayHelper(ArrayProperty, ArrayProperty->ContainerPtrToValuePtr<void>(SourceObject));
                FScriptArrayHelper TargetArrayHelper(ArrayProperty, ArrayProperty->ContainerPtrToValuePtr<void>(TargetObject));
                const int32 Num = FMath::Min(SourceArrayHelper.Num(), TargetArrayHelper.Num());
                for (int32 Index = 0; Index < Num; ++Index)
                {
                    UObject* SourceValue = InnerObjectProperty->GetObjectPropertyValue(SourceArrayHelper.GetRawPtr(Index));
                    if (!ShouldDuplicateReferencedObject(SourceValue, SourceObject))
                    {
                        continue;
                    }

                    UObject* NewValue = DuplicateReferencedObject(SourceValue, TargetObject, DuplicatedObjectMap);
                    if (IsValid(NewValue))
                    {
                        InnerObjectProperty->SetObjectPropertyValue(TargetArrayHelper.GetRawPtr(Index), NewValue);
                    }
                }
            }
        }
    }

    static UObject* DuplicateReferencedObject(
        UObject* ReferencedObject,
        UObject* NewOwner,
        TMap<const UObject*, UObject*>& DuplicatedObjectMap)
    {
        if (!IsValid(ReferencedObject) || !IsValid(NewOwner))
        {
            return nullptr;
        }

        if (UObject** ExistingObject = DuplicatedObjectMap.Find(ReferencedObject))
        {
            return *ExistingObject;
        }

        UObject* NewObject = DuplicateObject<UObject>(ReferencedObject, NewOwner);
        if (!IsValid(NewObject))
        {
            return nullptr;
        }

        DuplicatedObjectMap.Add(ReferencedObject, NewObject);
        DuplicateInstancedObjectProperties(ReferencedObject, NewObject, DuplicatedObjectMap);
        return NewObject;
    }

    static void DuplicateNestedRuntimeObjects(const AActor* OriginalActor, AActor* NewActor)
    {
        if (!IsValid(OriginalActor) || !IsValid(NewActor))
        {
            return;
        }

        TMap<const UObject*, UObject*> DuplicatedObjectMap;
        DuplicatedObjectMap.Add(OriginalActor, NewActor);

        DuplicateInstancedObjectProperties(const_cast<AActor*>(OriginalActor), NewActor, DuplicatedObjectMap);

        TArray<UActorComponent*> OriginalComponents;
        OriginalActor->GetComponents(OriginalComponents);

        TArray<UActorComponent*> NewComponents;
        NewActor->GetComponents(NewComponents);

        TMap<FName, UActorComponent*> NewComponentByName;
        for (UActorComponent* NewComponent : NewComponents)
        {
            if (IsValid(NewComponent))
            {
                NewComponentByName.Add(NewComponent->GetFName(), NewComponent);
            }
        }

        for (UActorComponent* OriginalComponent : OriginalComponents)
        {
            if (!IsValid(OriginalComponent))
            {
                continue;
            }

            UActorComponent* const* NewComponentPtr = NewComponentByName.Find(OriginalComponent->GetFName());
            if (NewComponentPtr == nullptr || !IsValid(*NewComponentPtr))
            {
                continue;
            }

            DuplicatedObjectMap.Add(OriginalComponent, *NewComponentPtr);
            DuplicateInstancedObjectProperties(OriginalComponent, *NewComponentPtr, DuplicatedObjectMap);
        }
    }

    static void DuplicateRuntimeMaterials(const AActor* OriginalActor, AActor* NewActor)
    {
        if (!IsValid(OriginalActor) || !IsValid(NewActor))
        {
            return;
        }

        TArray<UMeshComponent*> OriginalMeshComponents;
        OriginalActor->GetComponents<UMeshComponent>(OriginalMeshComponents);

        TArray<UMeshComponent*> NewMeshComponents;
        NewActor->GetComponents<UMeshComponent>(NewMeshComponents);

        TMap<FName, UMeshComponent*> NewMeshByName;
        for (UMeshComponent* NewMeshComponent : NewMeshComponents)
        {
            if (IsValid(NewMeshComponent))
            {
                NewMeshByName.Add(NewMeshComponent->GetFName(), NewMeshComponent);
            }
        }

        for (UMeshComponent* OriginalMeshComponent : OriginalMeshComponents)
        {
            if (!IsValid(OriginalMeshComponent))
            {
                continue;
            }

            UMeshComponent* const* FoundNewMeshComponent = NewMeshByName.Find(OriginalMeshComponent->GetFName());
            if (FoundNewMeshComponent == nullptr || !IsValid(*FoundNewMeshComponent))
            {
                continue;
            }

            UMeshComponent* NewMeshComponent = *FoundNewMeshComponent;
            const int32 MaterialCount = OriginalMeshComponent->GetNumMaterials();
            for (int32 MaterialIndex = 0; MaterialIndex < MaterialCount; ++MaterialIndex)
            {
                UMaterialInterface* OriginalMaterial = OriginalMeshComponent->GetMaterial(MaterialIndex);
                if (!IsValid(OriginalMaterial))
                {
                    continue;
                }

                if (UMaterialInstanceDynamic* OriginalMID = Cast<UMaterialInstanceDynamic>(OriginalMaterial))
                {
                    UMaterialInstanceDynamic* NewMID =
                        DuplicateObject<UMaterialInstanceDynamic>(OriginalMID, NewMeshComponent);
                    if (IsValid(NewMID))
                    {
                        NewMeshComponent->SetMaterial(MaterialIndex, NewMID);
                    }
                }
                else
                {
                    NewMeshComponent->SetMaterial(MaterialIndex, OriginalMaterial);
                }
            }
        }
    }
}

AActor* UGSSS_FunctionLibrary::DuplicateActorRuntime(
    AActor* OriginalActor,
    const FTransform& SpawnTransform,
    bool bUseOverrideTransform)
{
    if (!IsValid(OriginalActor))
    {
        return nullptr;
    }

    UWorld* World = OriginalActor->GetWorld();
    if (!IsValid(World))
    {
        return nullptr;
    }

    FActorSpawnParameters SpawnParameters;
    SpawnParameters.Template = OriginalActor;
    SpawnParameters.OverrideLevel = OriginalActor->GetLevel();
    SpawnParameters.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    SpawnParameters.Name = MakeUniqueObjectName(
        OriginalActor->GetLevel(),
        OriginalActor->GetClass(),
        OriginalActor->GetFName());

    const FTransform& FinalTransform = bUseOverrideTransform
        ? SpawnTransform
        : OriginalActor->GetActorTransform();

    AActor* NewActor = World->SpawnActor<AActor>(
        OriginalActor->GetClass(),
        FTransform::Identity,
        SpawnParameters);

    if (!IsValid(NewActor))
    {
        return nullptr;
    }

    DuplicateNestedRuntimeObjects(OriginalActor, NewActor);
    DuplicateRuntimeMaterials(OriginalActor, NewActor);
    NewActor->SetActorTransform(FinalTransform);
    return NewActor;
}
