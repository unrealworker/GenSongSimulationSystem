// Fill out your copyright notice in the Description page of Project Settings.


#include "DuplicateActorRuntime.h"

#include "Components/ActorComponent.h"
#include "Components/PrimitiveComponent.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "UObject/Class.h"
#include "UObject/UnrealType.h"


namespace
{
	static void RemapObjectReferencesInValue(
		FProperty* Property,
		void* ValuePtr,
		const TMap<const UObject*, UObject*>& ObjectRemap)
	{
		if (Property == nullptr || ValuePtr == nullptr)
		{
			return;
		}

		if (FObjectPropertyBase* ObjectProperty = CastField<FObjectPropertyBase>(Property))
		{
			UObject* CurrentValue = ObjectProperty->GetObjectPropertyValue(ValuePtr);
			if (UObject* const* NewValue = ObjectRemap.Find(CurrentValue))
			{
				ObjectProperty->SetObjectPropertyValue(ValuePtr, *NewValue);
			}
			return;
		}

		if (FArrayProperty* ArrayProperty = CastField<FArrayProperty>(Property))
		{
			FScriptArrayHelper ArrayHelper(ArrayProperty, ValuePtr);
			for (int32 Index = 0; Index < ArrayHelper.Num(); ++Index)
			{
				RemapObjectReferencesInValue(ArrayProperty->Inner, ArrayHelper.GetRawPtr(Index), ObjectRemap);
			}
			return;
		}

		if (FMapProperty* MapProperty = CastField<FMapProperty>(Property))
		{
			FScriptMapHelper MapHelper(MapProperty, ValuePtr);
			for (int32 Index = 0; Index < MapHelper.GetMaxIndex(); ++Index)
			{
				if (MapHelper.IsValidIndex(Index))
				{
					RemapObjectReferencesInValue(MapProperty->ValueProp, MapHelper.GetValuePtr(Index), ObjectRemap);
				}
			}
			return;
		}

		if (FStructProperty* StructProperty = CastField<FStructProperty>(Property))
		{
			for (TFieldIterator<FProperty> ChildIt(StructProperty->Struct, EFieldIterationFlags::IncludeSuper); ChildIt; ++ChildIt)
			{
				FProperty* ChildProperty = *ChildIt;
				RemapObjectReferencesInValue(
					ChildProperty,
					ChildProperty->ContainerPtrToValuePtr<void>(ValuePtr),
					ObjectRemap);
			}
		}
	}

	static bool ShouldCopyRuntimeProperty(const FProperty* Property)
	{
		if (Property == nullptr)
		{
			return false;
		}

		if (Property->HasAnyPropertyFlags(CPF_Deprecated | CPF_DuplicateTransient | CPF_NonPIEDuplicateTransient))
		{
			return false;
		}

		if (Property->IsA<FDelegateProperty>() || Property->IsA<FMulticastDelegateProperty>())
		{
			return false;
		}

		return true;
	}

	static bool IsEngineBaseActorOrComponentProperty(const FProperty* Property)
	{
		if (Property == nullptr)
		{
			return true;
		}

		const UClass* OwnerClass = Property->GetOwnerClass();
		return OwnerClass == AActor::StaticClass() ||
			OwnerClass == UActorComponent::StaticClass() ||
			OwnerClass == USceneComponent::StaticClass();
	}

	static void CopyRuntimeProperties(
		UObject* SourceObject,
		UObject* TargetObject,
		bool bSkipEngineBaseProperties,
		const TMap<const UObject*, UObject*>& ObjectRemap)
	{
		if (!IsValid(SourceObject) || !IsValid(TargetObject))
		{
			return;
		}

		for (TFieldIterator<FProperty> PropertyIt(SourceObject->GetClass(), EFieldIterationFlags::IncludeSuper); PropertyIt; ++PropertyIt)
		{
			FProperty* Property = *PropertyIt;
			if (!ShouldCopyRuntimeProperty(Property))
			{
				continue;
			}

			if (bSkipEngineBaseProperties && IsEngineBaseActorOrComponentProperty(Property))
			{
				continue;
			}

			Property->CopyCompleteValue_InContainer(TargetObject, SourceObject);
			RemapObjectReferencesInValue(
				Property,
				Property->ContainerPtrToValuePtr<void>(TargetObject),
				ObjectRemap);
		}
	}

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

		if (ReferencedObject->HasAnyFlags(RF_ClassDefaultObject | RF_ArchetypeObject | RF_DefaultSubObject))
		{
			return false;
		}

		return ReferencedObject->GetOuter() == SourceOwner;
	}

	static UObject* DuplicateReferencedObject(
		UObject* ReferencedObject,
		UObject* NewOwner,
		TMap<const UObject*, UObject*>& DuplicatedObjectMap);

	static void DuplicateInstancedObjectReferencesInValue(
		FProperty* Property,
		void* SourceValuePtr,
		void* TargetValuePtr,
		UObject* SourceOwner,
		UObject* TargetOwner,
		TMap<const UObject*, UObject*>& DuplicatedObjectMap)
	{
		if (Property == nullptr || SourceValuePtr == nullptr || TargetValuePtr == nullptr)
		{
			return;
		}

		if (FObjectPropertyBase* ObjectProperty = CastField<FObjectPropertyBase>(Property))
		{
			UObject* SourceValue = ObjectProperty->GetObjectPropertyValue(SourceValuePtr);
			if (ShouldDuplicateReferencedObject(SourceValue, SourceOwner))
			{
				UObject* NewValue = DuplicateReferencedObject(SourceValue, TargetOwner, DuplicatedObjectMap);
				if (IsValid(NewValue))
				{
					ObjectProperty->SetObjectPropertyValue(TargetValuePtr, NewValue);
				}
			}
			else if (UObject* const* NewValue = DuplicatedObjectMap.Find(SourceValue))
			{
				ObjectProperty->SetObjectPropertyValue(TargetValuePtr, *NewValue);
			}
			return;
		}

		if (FArrayProperty* ArrayProperty = CastField<FArrayProperty>(Property))
		{
			FScriptArrayHelper SourceArrayHelper(ArrayProperty, SourceValuePtr);
			FScriptArrayHelper TargetArrayHelper(ArrayProperty, TargetValuePtr);
			const int32 Num = FMath::Min(SourceArrayHelper.Num(), TargetArrayHelper.Num());
			for (int32 Index = 0; Index < Num; ++Index)
			{
				DuplicateInstancedObjectReferencesInValue(
					ArrayProperty->Inner,
					SourceArrayHelper.GetRawPtr(Index),
					TargetArrayHelper.GetRawPtr(Index),
					SourceOwner,
					TargetOwner,
					DuplicatedObjectMap);
			}
			return;
		}

		if (FMapProperty* MapProperty = CastField<FMapProperty>(Property))
		{
			FScriptMapHelper SourceMapHelper(MapProperty, SourceValuePtr);
			FScriptMapHelper TargetMapHelper(MapProperty, TargetValuePtr);
			for (int32 Index = 0; Index < SourceMapHelper.GetMaxIndex() && Index < TargetMapHelper.GetMaxIndex(); ++Index)
			{
				if (SourceMapHelper.IsValidIndex(Index) && TargetMapHelper.IsValidIndex(Index))
				{
					DuplicateInstancedObjectReferencesInValue(
						MapProperty->ValueProp,
						SourceMapHelper.GetValuePtr(Index),
						TargetMapHelper.GetValuePtr(Index),
						SourceOwner,
						TargetOwner,
						DuplicatedObjectMap);
				}
			}
			return;
		}

		if (FStructProperty* StructProperty = CastField<FStructProperty>(Property))
		{
			for (TFieldIterator<FProperty> ChildIt(StructProperty->Struct, EFieldIterationFlags::IncludeSuper); ChildIt; ++ChildIt)
			{
				FProperty* ChildProperty = *ChildIt;
				DuplicateInstancedObjectReferencesInValue(
					ChildProperty,
					ChildProperty->ContainerPtrToValuePtr<void>(SourceValuePtr),
					ChildProperty->ContainerPtrToValuePtr<void>(TargetValuePtr),
					SourceOwner,
					TargetOwner,
					DuplicatedObjectMap);
			}
		}
	}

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

			DuplicateInstancedObjectReferencesInValue(
				Property,
				Property->ContainerPtrToValuePtr<void>(SourceObject),
				Property->ContainerPtrToValuePtr<void>(TargetObject),
				SourceObject,
				TargetObject,
				DuplicatedObjectMap);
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

		UObject* ExistingOwnedObject = StaticFindObjectFast(
			UObject::StaticClass(),
			NewOwner,
			ReferencedObject->GetFName(),
			false);
		if (IsValid(ExistingOwnedObject) && ExistingOwnedObject->GetClass() == ReferencedObject->GetClass())
		{
			DuplicatedObjectMap.Add(ReferencedObject, ExistingOwnedObject);
			DuplicateInstancedObjectProperties(ReferencedObject, ExistingOwnedObject, DuplicatedObjectMap);
			return ExistingOwnedObject;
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

	static void DuplicateNestedRuntimeObjects(AActor* OriginalActor, AActor* NewActor)
	{
		if (!IsValid(OriginalActor) || !IsValid(NewActor))
		{
			return;
		}

		TArray<UActorComponent*> OriginalComponents;
		OriginalActor->GetComponents(OriginalComponents);

		TArray<UActorComponent*> NewComponents;
		NewActor->GetComponents(NewComponents);

		TMap<const UObject*, UObject*> DuplicatedObjectMap;
		DuplicatedObjectMap.Add(OriginalActor, NewActor);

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
			if (NewComponentPtr != nullptr && IsValid(*NewComponentPtr))
			{
				DuplicatedObjectMap.Add(OriginalComponent, *NewComponentPtr);
			}
		}

		CopyRuntimeProperties(OriginalActor, NewActor, true, DuplicatedObjectMap);
		DuplicateInstancedObjectProperties(OriginalActor, NewActor, DuplicatedObjectMap);

		for (UActorComponent* OriginalComponent : OriginalComponents)
		{
			if (!IsValid(OriginalComponent))
			{
				continue;
			}

			UObject* const* NewComponentPtr = DuplicatedObjectMap.Find(OriginalComponent);
			if (NewComponentPtr == nullptr || !IsValid(*NewComponentPtr))
			{
				continue;
			}

			CopyRuntimeProperties(OriginalComponent, *NewComponentPtr, true, DuplicatedObjectMap);
			DuplicateInstancedObjectProperties(OriginalComponent, *NewComponentPtr, DuplicatedObjectMap);
		}
	}

	static void RefreshActorRenderState(AActor* Actor)
	{
		if (!IsValid(Actor))
		{
			return;
		}

		TInlineComponentArray<UPrimitiveComponent*> PrimitiveComponents;
		Actor->GetComponents(PrimitiveComponents);
		for (UPrimitiveComponent* PrimitiveComponent : PrimitiveComponents)
		{
			if (!IsValid(PrimitiveComponent) || !PrimitiveComponent->IsRegistered())
			{
				continue;
			}

			PrimitiveComponent->MarkRenderStateDirty();
		}

		Actor->MarkComponentsRenderStateDirty();
		Actor->ReregisterAllComponents();
	}
}

AActor* UDuplicateActorRuntime::DuplicateActorRuntime(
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
	SpawnParameters.bDeferConstruction = true;
	SpawnParameters.Name = MakeUniqueObjectName(
		OriginalActor->GetLevel(),
		OriginalActor->GetClass(),
		OriginalActor->GetFName());

	const FTransform& FinalTransform = bUseOverrideTransform
		? SpawnTransform
		: OriginalActor->GetActorTransform();

	AActor* NewActor = World->SpawnActor<AActor>(
		OriginalActor->GetClass(),
		FinalTransform,
		SpawnParameters);

	if (!IsValid(NewActor))
	{
		return nullptr;
	}

	NewActor->FinishSpawning(FinalTransform, false);
	DuplicateNestedRuntimeObjects(OriginalActor, NewActor);
	NewActor->SetActorTransform(FinalTransform);
	RefreshActorRenderState(NewActor);
	if (NewActor->GetClass()->ImplementsInterface(UDuplicateActorCopyCompletedInterface::StaticClass()))
	{
		IDuplicateActorCopyCompletedInterface::Execute_OnDuplicateActorCopyCompleted(NewActor, OriginalActor);
	}
	return NewActor;
}
