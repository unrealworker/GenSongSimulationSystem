// Fill out your copyright notice in the Description page of Project Settings.


#include "DuplicateActorRuntime.h"
#include "DuplicateRuntimeSubObjectsComponent.h"
#include "Components/ActorComponent.h"
#include "Components/PrimitiveComponent.h"
#include "Components/SceneComponent.h"
#include "Conveyor/SWP_ConveyorConnectionSubsystem.h"
#include "Conveyor/SWP_ConveyorTopologyComponent.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "UObject/Class.h"
#include "UObject/UnrealType.h"

DEFINE_LOG_CATEGORY_STATIC(LogDuplicateActorRuntime, Log, All);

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
					RemapObjectReferencesInValue(MapProperty->KeyProp, MapHelper.GetKeyPtr(Index), ObjectRemap);
					RemapObjectReferencesInValue(MapProperty->ValueProp, MapHelper.GetValuePtr(Index), ObjectRemap);
				}
			}
			MapHelper.Rehash();
			return;
		}

		if (FSetProperty* SetProperty = CastField<FSetProperty>(Property))
		{
			FScriptSetHelper SetHelper(SetProperty, ValuePtr);
			for (int32 Index = 0; Index < SetHelper.GetMaxIndex(); ++Index)
			{
				if (SetHelper.IsValidIndex(Index))
				{
					RemapObjectReferencesInValue(SetProperty->ElementProp, SetHelper.GetElementPtr(Index), ObjectRemap);
				}
			}
			SetHelper.Rehash();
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

	static bool IsSceneAttachmentProperty(const FProperty* Property)
	{
		if (Property == nullptr || Property->GetOwnerClass() != USceneComponent::StaticClass())
		{
			return false;
		}

		const FName PropertyName = Property->GetFName();
		return PropertyName == TEXT("AttachParent") ||
			PropertyName == TEXT("AttachChildren") ||
			PropertyName == TEXT("AttachSocketName");
	}

	static bool ContainsActorReferenceProperty(const FProperty* Property)
	{
		if (Property == nullptr)
		{
			return false;
		}

		if (const FObjectPropertyBase* ObjectProperty = CastField<FObjectPropertyBase>(Property))
		{
			const UClass* PropertyClass = ObjectProperty->PropertyClass;
			return PropertyClass != nullptr && PropertyClass->IsChildOf(AActor::StaticClass());
		}

		if (const FArrayProperty* ArrayProperty = CastField<FArrayProperty>(Property))
		{
			return ContainsActorReferenceProperty(ArrayProperty->Inner);
		}

		if (const FMapProperty* MapProperty = CastField<FMapProperty>(Property))
		{
			return ContainsActorReferenceProperty(MapProperty->KeyProp) ||
				ContainsActorReferenceProperty(MapProperty->ValueProp);
		}

		if (const FSetProperty* SetProperty = CastField<FSetProperty>(Property))
		{
			return ContainsActorReferenceProperty(SetProperty->ElementProp);
		}

		if (const FStructProperty* StructProperty = CastField<FStructProperty>(Property))
		{
			for (TFieldIterator<FProperty> ChildIt(StructProperty->Struct, EFieldIterationFlags::IncludeSuper); ChildIt; ++ChildIt)
			{
				if (ContainsActorReferenceProperty(*ChildIt))
				{
					return true;
				}
			}
		}

		return false;
	}

	static bool ContainsActorReferenceValue(const FProperty* Property, const void* ValuePtr)
	{
		if (Property == nullptr || ValuePtr == nullptr)
		{
			return false;
		}

		if (const FObjectPropertyBase* ObjectProperty = CastField<FObjectPropertyBase>(Property))
		{
			UObject* ObjectValue = ObjectProperty->GetObjectPropertyValue(ValuePtr);
			return ObjectValue != nullptr && ObjectValue->IsA<AActor>();
		}

		if (const FArrayProperty* ArrayProperty = CastField<FArrayProperty>(Property))
		{
			FScriptArrayHelper ArrayHelper(ArrayProperty, ValuePtr);
			for (int32 Index = 0; Index < ArrayHelper.Num(); ++Index)
			{
				if (ContainsActorReferenceValue(ArrayProperty->Inner, ArrayHelper.GetRawPtr(Index)))
				{
					return true;
				}
			}
			return false;
		}

		if (const FMapProperty* MapProperty = CastField<FMapProperty>(Property))
		{
			FScriptMapHelper MapHelper(MapProperty, ValuePtr);
			for (int32 Index = 0; Index < MapHelper.GetMaxIndex(); ++Index)
			{
				if (MapHelper.IsValidIndex(Index) &&
					(ContainsActorReferenceValue(MapProperty->KeyProp, MapHelper.GetKeyPtr(Index)) ||
						ContainsActorReferenceValue(MapProperty->ValueProp, MapHelper.GetValuePtr(Index))))
				{
					return true;
				}
			}
			return false;
		}

		if (const FSetProperty* SetProperty = CastField<FSetProperty>(Property))
		{
			FScriptSetHelper SetHelper(SetProperty, ValuePtr);
			for (int32 Index = 0; Index < SetHelper.GetMaxIndex(); ++Index)
			{
				if (SetHelper.IsValidIndex(Index) &&
					ContainsActorReferenceValue(SetProperty->ElementProp, SetHelper.GetElementPtr(Index)))
				{
					return true;
				}
			}
			return false;
		}

		if (const FStructProperty* StructProperty = CastField<FStructProperty>(Property))
		{
			for (TFieldIterator<FProperty> ChildIt(StructProperty->Struct, EFieldIterationFlags::IncludeSuper); ChildIt; ++ChildIt)
			{
				const FProperty* ChildProperty = *ChildIt;
				if (ContainsActorReferenceValue(
					ChildProperty,
					ChildProperty->ContainerPtrToValuePtr<void>(ValuePtr)))
				{
					return true;
				}
			}
		}

		return false;
	}

	static bool IsEngineBaseActorOrComponentProperty(const FProperty* Property);

	static void RemapObjectReferencesInObject(
		UObject* TargetObject,
		const TMap<const UObject*, UObject*>& ObjectRemap)
	{
		if (!IsValid(TargetObject))
		{
			return;
		}

		for (TFieldIterator<FProperty> PropertyIt(TargetObject->GetClass(), EFieldIterationFlags::IncludeSuper); PropertyIt; ++PropertyIt)
		{
			FProperty* Property = *PropertyIt;
			if (Property == nullptr ||
				Property->IsA<FDelegateProperty>() ||
				Property->IsA<FMulticastDelegateProperty>() ||
				IsSceneAttachmentProperty(Property) ||
				ContainsActorReferenceProperty(Property) ||
				IsEngineBaseActorOrComponentProperty(Property))
			{
				continue;
			}

			RemapObjectReferencesInValue(
				Property,
				Property->ContainerPtrToValuePtr<void>(TargetObject),
				ObjectRemap);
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
			OwnerClass == USceneComponent::StaticClass() ||
			OwnerClass == UPrimitiveComponent::StaticClass();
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

			if (IsSceneAttachmentProperty(Property) ||
				ContainsActorReferenceProperty(Property) ||
				ContainsActorReferenceValue(Property, Property->ContainerPtrToValuePtr<void>(SourceObject)))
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

	static bool IsObjectInSourceRoot(const UObject* Object, const UObject* SourceRoot)
	{
		return IsValid(Object) &&
			IsValid(SourceRoot) &&
			Object != SourceRoot &&
			Object->IsIn(SourceRoot);
	}

	static bool IsObjectInDuplicatedSourceGraph(
		const UObject* Object,
		const UObject* SourceRoot,
		const TMap<const UObject*, UObject*>& DuplicatedObjectMap)
	{
		if (IsObjectInSourceRoot(Object, SourceRoot))
		{
			return true;
		}

		for (const TPair<const UObject*, UObject*>& DuplicatedObjectPair : DuplicatedObjectMap)
		{
			const UObject* SourceObject = DuplicatedObjectPair.Key;
			if (IsValid(SourceObject) &&
				SourceObject != SourceRoot &&
				IsValid(Object) &&
				Object->IsIn(SourceObject))
			{
				return true;
			}
		}

		return false;
	}

	static bool ShouldDuplicateReferencedObject(
		const UObject* ReferencedObject,
		const UObject* SourceRoot,
		const TMap<const UObject*, UObject*>& DuplicatedObjectMap)
	{
		if (!IsValid(ReferencedObject) || !IsValid(SourceRoot))
		{
			return false;
		}

		if (ReferencedObject->IsA<AActor>())
		{
			return false;
		}

		if (ReferencedObject->HasAnyFlags(RF_ClassDefaultObject | RF_ArchetypeObject | RF_DefaultSubObject))
		{
			return false;
		}

		return IsObjectInDuplicatedSourceGraph(ReferencedObject, SourceRoot, DuplicatedObjectMap);
	}

	static UObject* DuplicateReferencedObject(
		UObject* ReferencedObject,
		UObject* SourceRoot,
		UObject* TargetRoot,
		TMap<const UObject*, UObject*>& DuplicatedObjectMap,
		TArray<TPair<AActor*, AActor*>>& DuplicatedActorPairs);

	static AActor* DuplicateReferencedActor(
		AActor* ReferencedActor,
		UObject* SourceRoot,
		UObject* TargetRoot,
		TMap<const UObject*, UObject*>& DuplicatedObjectMap,
		TArray<TPair<AActor*, AActor*>>& DuplicatedActorPairs);

	static void DuplicateExplicitRuntimeSubObjectActors(
		AActor* OriginalActor,
		AActor* NewActor,
		TMap<const UObject*, UObject*>& DuplicatedObjectMap,
		TArray<TPair<AActor*, AActor*>>& DuplicatedActorPairs);

	static void AddActorComponentMappings(
		AActor* SourceActor,
		AActor* TargetActor,
		TMap<const UObject*, UObject*>& DuplicatedObjectMap);

	static void DuplicateInstancedObjectProperties(
		UObject* SourceObject,
		UObject* TargetObject,
		UObject* SourceRoot,
		UObject* TargetRoot,
		TMap<const UObject*, UObject*>& DuplicatedObjectMap,
		TArray<TPair<AActor*, AActor*>>& DuplicatedActorPairs);

	static bool IsRuntimeSubObjectOwnedByActor(AActor* RuntimeSubObject, AActor* OwnerActor)
	{
		if (!IsValid(RuntimeSubObject) || !IsValid(OwnerActor))
		{
			return false;
		}

		if (RuntimeSubObject->GetOwner() == OwnerActor)
		{
			return true;
		}

		USceneComponent* RootComponent = RuntimeSubObject->GetRootComponent();
		USceneComponent* AttachParent = RootComponent ? RootComponent->GetAttachParent() : nullptr;
		return AttachParent && AttachParent->GetOwner() == OwnerActor;
	}

	static void AddAutoCreatedRuntimeSubObjectActorMappings(
		AActor* OriginalActor,
		AActor* NewActor,
		TMap<const UObject*, UObject*>& DuplicatedObjectMap,
		TArray<TPair<AActor*, AActor*>>& DuplicatedActorPairs)
	{
		if (!IsValid(OriginalActor) || !IsValid(NewActor))
		{
			return;
		}

		TArray<AActor*> SourceRuntimeSubObjects;
		TArray<UDuplicateRuntimeSubObjectsComponent*> SourceDuplicateComponents;
		OriginalActor->GetComponents(SourceDuplicateComponents);
		for (UDuplicateRuntimeSubObjectsComponent* SourceDuplicateComponent : SourceDuplicateComponents)
		{
			if (!IsValid(SourceDuplicateComponent))
			{
				continue;
			}

			for (AActor* RuntimeSubObject : SourceDuplicateComponent->RuntimeSubObjectsToDuplicate)
			{
				if (IsValid(RuntimeSubObject) && RuntimeSubObject != OriginalActor)
				{
					SourceRuntimeSubObjects.Add(RuntimeSubObject);
				}
			}
		}

		TArray<AActor*> TargetRuntimeSubObjects;
		TArray<UDuplicateRuntimeSubObjectsComponent*> TargetDuplicateComponents;
		NewActor->GetComponents(TargetDuplicateComponents);
		for (UDuplicateRuntimeSubObjectsComponent* TargetDuplicateComponent : TargetDuplicateComponents)
		{
			if (!IsValid(TargetDuplicateComponent))
			{
				continue;
			}

			for (AActor* RuntimeSubObject : TargetDuplicateComponent->RuntimeSubObjectsToDuplicate)
			{
				if (IsRuntimeSubObjectOwnedByActor(RuntimeSubObject, NewActor))
				{
					TargetRuntimeSubObjects.Add(RuntimeSubObject);
				}
			}

			TargetDuplicateComponent->ClearRuntimeSubObjectsToDuplicate();
		}

		TSet<AActor*> UsedTargetRuntimeSubObjects;
		for (AActor* SourceRuntimeSubObject : SourceRuntimeSubObjects)
		{
			if (!IsValid(SourceRuntimeSubObject) || DuplicatedObjectMap.Contains(SourceRuntimeSubObject))
			{
				continue;
			}

			AActor* MatchedTargetRuntimeSubObject = nullptr;
			for (AActor* TargetRuntimeSubObject : TargetRuntimeSubObjects)
			{
				if (IsValid(TargetRuntimeSubObject) &&
					!UsedTargetRuntimeSubObjects.Contains(TargetRuntimeSubObject) &&
					TargetRuntimeSubObject->GetClass() == SourceRuntimeSubObject->GetClass())
				{
					MatchedTargetRuntimeSubObject = TargetRuntimeSubObject;
					break;
				}
			}

			if (!IsValid(MatchedTargetRuntimeSubObject))
			{
				continue;
			}

			DuplicatedObjectMap.Add(SourceRuntimeSubObject, MatchedTargetRuntimeSubObject);
			DuplicatedActorPairs.Emplace(SourceRuntimeSubObject, MatchedTargetRuntimeSubObject);
			UsedTargetRuntimeSubObjects.Add(MatchedTargetRuntimeSubObject);
			AddActorComponentMappings(SourceRuntimeSubObject, MatchedTargetRuntimeSubObject, DuplicatedObjectMap);
			DuplicateExplicitRuntimeSubObjectActors(SourceRuntimeSubObject, MatchedTargetRuntimeSubObject, DuplicatedObjectMap, DuplicatedActorPairs);

			CopyRuntimeProperties(SourceRuntimeSubObject, MatchedTargetRuntimeSubObject, true, DuplicatedObjectMap);
			DuplicateInstancedObjectProperties(SourceRuntimeSubObject, MatchedTargetRuntimeSubObject, OriginalActor, NewActor, DuplicatedObjectMap, DuplicatedActorPairs);

			TArray<UActorComponent*> SourceComponents;
			SourceRuntimeSubObject->GetComponents(SourceComponents);
			for (UActorComponent* SourceComponent : SourceComponents)
			{
				if (!IsValid(SourceComponent))
				{
					continue;
				}

				UObject* const* TargetComponentPtr = DuplicatedObjectMap.Find(SourceComponent);
				if (TargetComponentPtr == nullptr || !IsValid(*TargetComponentPtr))
				{
					UE_LOG(
						LogDuplicateActorRuntime,
						Warning,
						TEXT("No reused component found for runtime copy. SourceActor=%s SourceComponent=%s Class=%s"),
						*GetNameSafe(SourceRuntimeSubObject),
						*GetNameSafe(SourceComponent),
						*GetNameSafe(SourceComponent->GetClass()));
					continue;
				}

				CopyRuntimeProperties(SourceComponent, *TargetComponentPtr, true, DuplicatedObjectMap);
				DuplicateInstancedObjectProperties(SourceComponent, *TargetComponentPtr, OriginalActor, NewActor, DuplicatedObjectMap, DuplicatedActorPairs);
			}
		}
	}

	static void DuplicateInstancedObjectReferencesInValue(
		FProperty* Property,
		void* SourceValuePtr,
		void* TargetValuePtr,
		UObject* SourceRoot,
		UObject* TargetRoot,
		TMap<const UObject*, UObject*>& DuplicatedObjectMap,
		TArray<TPair<AActor*, AActor*>>& DuplicatedActorPairs)
	{
		if (Property == nullptr || SourceValuePtr == nullptr || TargetValuePtr == nullptr)
		{
			return;
		}

		if (FObjectPropertyBase* ObjectProperty = CastField<FObjectPropertyBase>(Property))
		{
			UObject* SourceValue = ObjectProperty->GetObjectPropertyValue(SourceValuePtr);
			if (SourceValue != nullptr && SourceValue->IsA<AActor>())
			{
				return;
			}

			if (ShouldDuplicateReferencedObject(SourceValue, SourceRoot, DuplicatedObjectMap))
			{
				UObject* NewValue = DuplicateReferencedObject(SourceValue, SourceRoot, TargetRoot, DuplicatedObjectMap, DuplicatedActorPairs);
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
					SourceRoot,
					TargetRoot,
					DuplicatedObjectMap,
					DuplicatedActorPairs);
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
						MapProperty->KeyProp,
						SourceMapHelper.GetKeyPtr(Index),
						TargetMapHelper.GetKeyPtr(Index),
						SourceRoot,
						TargetRoot,
						DuplicatedObjectMap,
						DuplicatedActorPairs);
					DuplicateInstancedObjectReferencesInValue(
						MapProperty->ValueProp,
						SourceMapHelper.GetValuePtr(Index),
						TargetMapHelper.GetValuePtr(Index),
						SourceRoot,
						TargetRoot,
						DuplicatedObjectMap,
						DuplicatedActorPairs);
				}
			}
			TargetMapHelper.Rehash();
			return;
		}

		if (FSetProperty* SetProperty = CastField<FSetProperty>(Property))
		{
			FScriptSetHelper SourceSetHelper(SetProperty, SourceValuePtr);
			FScriptSetHelper TargetSetHelper(SetProperty, TargetValuePtr);
			for (int32 Index = 0; Index < SourceSetHelper.GetMaxIndex() && Index < TargetSetHelper.GetMaxIndex(); ++Index)
			{
				if (SourceSetHelper.IsValidIndex(Index) && TargetSetHelper.IsValidIndex(Index))
				{
					DuplicateInstancedObjectReferencesInValue(
						SetProperty->ElementProp,
						SourceSetHelper.GetElementPtr(Index),
						TargetSetHelper.GetElementPtr(Index),
						SourceRoot,
						TargetRoot,
						DuplicatedObjectMap,
						DuplicatedActorPairs);
				}
			}
			TargetSetHelper.Rehash();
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
					SourceRoot,
					TargetRoot,
					DuplicatedObjectMap,
					DuplicatedActorPairs);
			}
		}
	}

	static void DuplicateInstancedObjectProperties(
		UObject* SourceObject,
		UObject* TargetObject,
		UObject* SourceRoot,
		UObject* TargetRoot,
		TMap<const UObject*, UObject*>& DuplicatedObjectMap,
		TArray<TPair<AActor*, AActor*>>& DuplicatedActorPairs)
	{
		if (!IsValid(SourceObject) || !IsValid(TargetObject))
		{
			return;
		}

		for (TFieldIterator<FProperty> PropertyIt(SourceObject->GetClass(), EFieldIterationFlags::IncludeSuper); PropertyIt; ++PropertyIt)
		{
			FProperty* Property = *PropertyIt;
			if (!ShouldCopyRuntimeProperty(Property) ||
				IsSceneAttachmentProperty(Property) ||
				ContainsActorReferenceProperty(Property) ||
				IsEngineBaseActorOrComponentProperty(Property))
			{
				continue;
			}

			DuplicateInstancedObjectReferencesInValue(
				Property,
				Property->ContainerPtrToValuePtr<void>(SourceObject),
				Property->ContainerPtrToValuePtr<void>(TargetObject),
				SourceRoot,
				TargetRoot,
				DuplicatedObjectMap,
				DuplicatedActorPairs);
		}
	}

	static UObject* DuplicateReferencedObject(
		UObject* ReferencedObject,
		UObject* SourceRoot,
		UObject* TargetRoot,
		TMap<const UObject*, UObject*>& DuplicatedObjectMap,
		TArray<TPair<AActor*, AActor*>>& DuplicatedActorPairs)
	{
		if (!IsValid(ReferencedObject) || !IsValid(SourceRoot) || !IsValid(TargetRoot))
		{
			return nullptr;
		}

		if (UObject** ExistingObject = DuplicatedObjectMap.Find(ReferencedObject))
		{
			return *ExistingObject;
		}

		if (ReferencedObject->IsA<AActor>())
		{
			return nullptr;
		}

		UObject* NewOwner = TargetRoot;
		UObject* SourceOuter = ReferencedObject->GetOuter();
		if (SourceOuter != nullptr && SourceOuter != SourceRoot)
		{
			if (UObject* const* ExistingOuter = DuplicatedObjectMap.Find(SourceOuter))
			{
				NewOwner = *ExistingOuter;
			}
			else if (ShouldDuplicateReferencedObject(SourceOuter, SourceRoot, DuplicatedObjectMap))
			{
				NewOwner = DuplicateReferencedObject(SourceOuter, SourceRoot, TargetRoot, DuplicatedObjectMap, DuplicatedActorPairs);
			}
		}

		if (!IsValid(NewOwner))
		{
			return nullptr;
		}

		if (AActor* ReferencedActor = Cast<AActor>(ReferencedObject))
		{
			return DuplicateReferencedActor(ReferencedActor, SourceRoot, TargetRoot, DuplicatedObjectMap, DuplicatedActorPairs);
		}

		UObject* ExistingOwnedObject = StaticFindObjectFast(
			UObject::StaticClass(),
			NewOwner,
			ReferencedObject->GetFName(),
			false);
		if (IsValid(ExistingOwnedObject) && ExistingOwnedObject->GetClass() == ReferencedObject->GetClass())
		{
			DuplicatedObjectMap.Add(ReferencedObject, ExistingOwnedObject);
			DuplicateInstancedObjectProperties(ReferencedObject, ExistingOwnedObject, SourceRoot, TargetRoot, DuplicatedObjectMap, DuplicatedActorPairs);
			return ExistingOwnedObject;
		}

		UObject* NewObject = DuplicateObject<UObject>(ReferencedObject, NewOwner);
		if (!IsValid(NewObject))
		{
			return nullptr;
		}

		DuplicatedObjectMap.Add(ReferencedObject, NewObject);
		if (UActorComponent* NewComponent = Cast<UActorComponent>(NewObject))
		{
			if (AActor* NewOwnerActor = Cast<AActor>(NewOwner))
			{
				NewOwnerActor->AddInstanceComponent(NewComponent);
			}
		}

		DuplicateInstancedObjectProperties(ReferencedObject, NewObject, SourceRoot, TargetRoot, DuplicatedObjectMap, DuplicatedActorPairs);
		return NewObject;
	}

	static void AddActorComponentMappings(
		AActor* SourceActor,
		AActor* TargetActor,
		TMap<const UObject*, UObject*>& DuplicatedObjectMap)
	{
		if (!IsValid(SourceActor) || !IsValid(TargetActor))
		{
			return;
		}

		TArray<UActorComponent*> SourceComponents;
		SourceActor->GetComponents(SourceComponents);

		TArray<UActorComponent*> TargetComponents;
		TargetActor->GetComponents(TargetComponents);

		TMap<FName, UActorComponent*> TargetComponentByName;
		TSet<UActorComponent*> UsedTargetComponents;
		for (UActorComponent* TargetComponent : TargetComponents)
		{
			if (IsValid(TargetComponent))
			{
				TargetComponentByName.Add(TargetComponent->GetFName(), TargetComponent);
			}
		}

		for (UActorComponent* SourceComponent : SourceComponents)
		{
			if (!IsValid(SourceComponent) || DuplicatedObjectMap.Contains(SourceComponent))
			{
				continue;
			}

			UActorComponent* const* TargetComponentPtr = TargetComponentByName.Find(SourceComponent->GetFName());
			if (TargetComponentPtr != nullptr && IsValid(*TargetComponentPtr))
			{
				DuplicatedObjectMap.Add(SourceComponent, *TargetComponentPtr);
				UsedTargetComponents.Add(*TargetComponentPtr);
			}
		}

		for (UActorComponent* SourceComponent : SourceComponents)
		{
			if (!IsValid(SourceComponent) || DuplicatedObjectMap.Contains(SourceComponent))
			{
				continue;
			}

			for (UActorComponent* TargetComponent : TargetComponents)
			{
				if (!IsValid(TargetComponent) ||
					UsedTargetComponents.Contains(TargetComponent) ||
					SourceComponent->GetClass() != TargetComponent->GetClass() ||
					SourceComponent->IsCreatedByConstructionScript() != TargetComponent->IsCreatedByConstructionScript())
				{
					continue;
				}

				DuplicatedObjectMap.Add(SourceComponent, TargetComponent);
				UsedTargetComponents.Add(TargetComponent);
				break;
			}
		}
	}

	static AActor* DuplicateReferencedActor(
		AActor* ReferencedActor,
		UObject* SourceRoot,
		UObject* TargetRoot,
		TMap<const UObject*, UObject*>& DuplicatedObjectMap,
		TArray<TPair<AActor*, AActor*>>& DuplicatedActorPairs)
	{
		if (!IsValid(ReferencedActor) || !IsValid(TargetRoot))
		{
			return nullptr;
		}

		if (UObject** ExistingObject = DuplicatedObjectMap.Find(ReferencedActor))
		{
			return Cast<AActor>(*ExistingObject);
		}

		AActor* TargetRootActor = Cast<AActor>(TargetRoot);
		UWorld* World = TargetRootActor != nullptr ? TargetRootActor->GetWorld() : nullptr;
		if (!IsValid(TargetRootActor) || !IsValid(World))
		{
			return nullptr;
		}

		AActor* NewOwner = nullptr;
		if (AActor* SourceOwner = ReferencedActor->GetOwner())
		{
			if (UObject* const* NewOwnerObject = DuplicatedObjectMap.Find(SourceOwner))
			{
				NewOwner = Cast<AActor>(*NewOwnerObject);
			}
		}

		FActorSpawnParameters SpawnParameters;
		SpawnParameters.Owner = NewOwner;
		SpawnParameters.OverrideLevel = TargetRootActor->GetLevel();
		SpawnParameters.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		SpawnParameters.bDeferConstruction = true;
		SpawnParameters.Name = MakeUniqueObjectName(
			TargetRootActor->GetLevel(),
			ReferencedActor->GetClass(),
			ReferencedActor->GetFName());

		const FTransform SourceTransform = ReferencedActor->GetActorTransform();
		AActor* NewActor = World->SpawnActor<AActor>(
			ReferencedActor->GetClass(),
			SourceTransform,
			SpawnParameters);
		if (!IsValid(NewActor))
		{
			return nullptr;
		}

		DuplicatedObjectMap.Add(ReferencedActor, NewActor);
		DuplicatedActorPairs.Emplace(ReferencedActor, NewActor);
		NewActor->FinishSpawning(SourceTransform, false);
		AddActorComponentMappings(ReferencedActor, NewActor, DuplicatedObjectMap);
		DuplicateExplicitRuntimeSubObjectActors(ReferencedActor, NewActor, DuplicatedObjectMap, DuplicatedActorPairs);

		CopyRuntimeProperties(ReferencedActor, NewActor, true, DuplicatedObjectMap);
		DuplicateInstancedObjectProperties(ReferencedActor, NewActor, SourceRoot, TargetRoot, DuplicatedObjectMap, DuplicatedActorPairs);

		TArray<UActorComponent*> SourceComponents;
		ReferencedActor->GetComponents(SourceComponents);
		for (UActorComponent* SourceComponent : SourceComponents)
		{
			if (!IsValid(SourceComponent))
			{
				continue;
			}

			UObject* const* TargetComponentPtr = DuplicatedObjectMap.Find(SourceComponent);
			if (TargetComponentPtr == nullptr || !IsValid(*TargetComponentPtr))
			{
				UE_LOG(
					LogDuplicateActorRuntime,
					Warning,
					TEXT("No duplicated component found for runtime copy. SourceActor=%s SourceComponent=%s Class=%s"),
					*GetNameSafe(ReferencedActor),
					*GetNameSafe(SourceComponent),
					*GetNameSafe(SourceComponent->GetClass()));
				continue;
			}

			CopyRuntimeProperties(SourceComponent, *TargetComponentPtr, true, DuplicatedObjectMap);
			DuplicateInstancedObjectProperties(SourceComponent, *TargetComponentPtr, SourceRoot, TargetRoot, DuplicatedObjectMap, DuplicatedActorPairs);
		}

		return NewActor;
	}

	static void DuplicateExplicitRuntimeSubObjectActors(
		AActor* OriginalActor,
		AActor* NewActor,
		TMap<const UObject*, UObject*>& DuplicatedObjectMap,
		TArray<TPair<AActor*, AActor*>>& DuplicatedActorPairs)
	{
		if (!IsValid(OriginalActor) || !IsValid(NewActor))
		{
			return;
		}

		TArray<UDuplicateRuntimeSubObjectsComponent*> SourceComponents;
		OriginalActor->GetComponents(SourceComponents);
		for (UDuplicateRuntimeSubObjectsComponent* SourceComponent : SourceComponents)
		{
			if (!IsValid(SourceComponent))
			{
				continue;
			}

			for (AActor* RuntimeSubObject : SourceComponent->RuntimeSubObjectsToDuplicate)
			{
				if (IsValid(RuntimeSubObject) && RuntimeSubObject != OriginalActor)
				{
					DuplicateReferencedActor(RuntimeSubObject, OriginalActor, NewActor, DuplicatedObjectMap, DuplicatedActorPairs);
				}
			}
		}
	}

	static void RestoreExplicitRuntimeSubObjectActorAttachment(
		AActor* SourceActor,
		AActor* TargetActor,
		const TMap<const UObject*, UObject*>& DuplicatedObjectMap)
	{
		if (!IsValid(SourceActor) || !IsValid(TargetActor))
		{
			return;
		}

		USceneComponent* SourceRoot = SourceActor->GetRootComponent();
		USceneComponent* TargetRoot = TargetActor->GetRootComponent();
		if (!IsValid(SourceRoot) || !IsValid(TargetRoot))
		{
			return;
		}

		USceneComponent* SourceAttachParent = SourceRoot->GetAttachParent();
		USceneComponent* TargetAttachParent = nullptr;
		if (UObject* const* TargetAttachParentObject = DuplicatedObjectMap.Find(SourceAttachParent))
		{
			TargetAttachParent = Cast<USceneComponent>(*TargetAttachParentObject);
		}

		if (IsValid(TargetAttachParent))
		{
			USceneComponent* CurrentAttachParent = TargetRoot->GetAttachParent();
			if (CurrentAttachParent == TargetAttachParent &&
				TargetAttachParent->GetAttachChildren().Contains(TargetRoot))
			{
				TargetRoot->SetRelativeTransform(SourceRoot->GetRelativeTransform());
				return;
			}

			if (CurrentAttachParent != nullptr &&
				!CurrentAttachParent->GetAttachChildren().Contains(TargetRoot))
			{
				UE_LOG(
					LogDuplicateActorRuntime,
					Warning,
					TEXT("Skip reattaching inconsistent actor root to avoid detach assert. Actor=%s Root=%s CurrentParent=%s"),
					*GetNameSafe(TargetActor),
					*GetNameSafe(TargetRoot),
					*GetNameSafe(CurrentAttachParent));
				return;
			}

			TargetRoot->AttachToComponent(
				TargetAttachParent,
				FAttachmentTransformRules::KeepRelativeTransform,
				SourceRoot->GetAttachSocketName());
			TargetRoot->SetRelativeTransform(SourceRoot->GetRelativeTransform());
		}
	}

	static void RestoreExplicitRuntimeSubObjectActorAttachments(
		const TArray<TPair<AActor*, AActor*>>& DuplicatedActorPairs,
		const TMap<const UObject*, UObject*>& DuplicatedObjectMap)
	{
		for (const TPair<AActor*, AActor*>& DuplicatedActorPair : DuplicatedActorPairs)
		{
			RestoreExplicitRuntimeSubObjectActorAttachment(DuplicatedActorPair.Key, DuplicatedActorPair.Value, DuplicatedObjectMap);
		}
	}

	static void DuplicateNestedRuntimeObjects(AActor* OriginalActor, AActor* NewActor)
	{
		if (!IsValid(OriginalActor) || !IsValid(NewActor))
		{
			return;
		}

		TArray<UActorComponent*> OriginalComponents;
		OriginalActor->GetComponents(OriginalComponents);

		TMap<const UObject*, UObject*> DuplicatedObjectMap;
		TArray<TPair<AActor*, AActor*>> DuplicatedActorPairs;
		DuplicatedObjectMap.Add(OriginalActor, NewActor);

		AddActorComponentMappings(OriginalActor, NewActor, DuplicatedObjectMap);

		for (UActorComponent* OriginalComponent : OriginalComponents)
		{
			if (ShouldDuplicateReferencedObject(OriginalComponent, OriginalActor, DuplicatedObjectMap) &&
				!DuplicatedObjectMap.Contains(OriginalComponent))
			{
				DuplicateReferencedObject(OriginalComponent, OriginalActor, NewActor, DuplicatedObjectMap, DuplicatedActorPairs);
			}
		}

		CopyRuntimeProperties(OriginalActor, NewActor, true, DuplicatedObjectMap);
		DuplicateInstancedObjectProperties(OriginalActor, NewActor, OriginalActor, NewActor, DuplicatedObjectMap, DuplicatedActorPairs);

		for (UActorComponent* OriginalComponent : OriginalComponents)
		{
			if (!IsValid(OriginalComponent))
			{
				continue;
			}

			UObject* const* NewComponentPtr = DuplicatedObjectMap.Find(OriginalComponent);
			if (NewComponentPtr == nullptr || !IsValid(*NewComponentPtr))
			{
				UE_LOG(
					LogDuplicateActorRuntime,
					Warning,
					TEXT("No duplicated component found for runtime copy. SourceActor=%s SourceComponent=%s Class=%s"),
					*GetNameSafe(OriginalActor),
					*GetNameSafe(OriginalComponent),
					*GetNameSafe(OriginalComponent->GetClass()));
				continue;
			}

			CopyRuntimeProperties(OriginalComponent, *NewComponentPtr, true, DuplicatedObjectMap);
			DuplicateInstancedObjectProperties(OriginalComponent, *NewComponentPtr, OriginalActor, NewActor, DuplicatedObjectMap, DuplicatedActorPairs);
		}

		for (const TPair<const UObject*, UObject*>& DuplicatedObjectPair : DuplicatedObjectMap)
		{
			RemapObjectReferencesInObject(DuplicatedObjectPair.Value, DuplicatedObjectMap);
		}

		RestoreExplicitRuntimeSubObjectActorAttachments(DuplicatedActorPairs, DuplicatedObjectMap);

		for (const TPair<const UObject*, UObject*>& DuplicatedObjectPair : DuplicatedObjectMap)
		{
			if (USWP_ConveyorTopologyComponent* ConveyorComponent = Cast<USWP_ConveyorTopologyComponent>(DuplicatedObjectPair.Value))
			{
				ConveyorComponent->MarkPointIdsDirtyAfterDuplicate();
			}
		}

		for (UActorComponent* OriginalComponent : OriginalComponents)
		{
			UObject* const* NewComponentPtr = DuplicatedObjectMap.Find(OriginalComponent);
			UActorComponent* NewComponent = NewComponentPtr != nullptr ? Cast<UActorComponent>(*NewComponentPtr) : nullptr;
			if (IsValid(OriginalComponent) &&
				IsValid(NewComponent) &&
				OriginalComponent->IsRegistered() &&
				!NewComponent->IsRegistered())
			{
				NewComponent->RegisterComponent();
			}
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

	static void RefreshDuplicatedConveyorTopology(AActor* NewActor)
	{
		if (!IsValid(NewActor))
		{
			return;
		}

		USWP_ConveyorConnectionSubsystem* ConnectionSubsystem = nullptr;
		if (UWorld* World = NewActor->GetWorld())
		{
			ConnectionSubsystem = World->GetSubsystem<USWP_ConveyorConnectionSubsystem>();
		}

		TArray<USWP_ConveyorTopologyComponent*> ConveyorComponents;
		NewActor->GetComponents(ConveyorComponents);
		for (USWP_ConveyorTopologyComponent* ConveyorComponent : ConveyorComponents)
		{
			if (IsValid(ConveyorComponent))
			{
				if (ConnectionSubsystem)
				{
					ConnectionSubsystem->RefreshDuplicatedConveyorTopology(ConveyorComponent);
				}
				else
				{
					ConveyorComponent->MarkPointIdsDirtyAfterDuplicate();
				}
			}
		}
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
	RefreshDuplicatedConveyorTopology(NewActor);
	return NewActor;
}
