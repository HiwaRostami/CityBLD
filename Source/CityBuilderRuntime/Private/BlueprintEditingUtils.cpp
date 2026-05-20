// Copyright 2023 WorldBLD. All rights reserved. 

#include "BlueprintEditingUtils.h"

#include "Engine/SimpleConstructionScript.h"
#include "Engine/SCS_Node.h"

#if WITH_EDITOR
#include "Kismet2/BlueprintEditorUtils.h"
#include "Kismet2/KismetEditorUtilities.h"
#include "SubobjectDataSubsystem.h"
#include "SubobjectDataHandle.h"
#endif

UBlueprint* UBlueprintEditingUtils::GetBlueprintFromObject(UObject* Object)
{
	UBlueprint* Result = Cast<UBlueprint>(Object);
#if WITH_EDITORONLY_DATA
	if (!IsValid(Result))
	{
		Result = Cast<UBlueprint>(Object->GetClass()->ClassGeneratedBy);
	}
#endif
	return Result;
}

UBlueprint* UBlueprintEditingUtils::GetBlueprintFromClass(UClass* Class)
{
	UBlueprint* Result = nullptr;
#if WITH_EDITORONLY_DATA
	if (IsValid(Class))
	{
		Result = Cast<UBlueprint>(Class->ClassGeneratedBy);
	}
#endif
	return Result;
}

FString UBlueprintEditingUtils::GetBlueprintDisplayName(UBlueprint* Blueprint)
{
	FString Result;
#if WITH_EDITORONLY_DATA
	Result = IsValid(Blueprint) ? Blueprint->BlueprintDisplayName : FString();
#endif
	return Result;
}

bool UBlueprintEditingUtils::IsClassDefaultObject(UObject* Object)
{
	return IsValid(Object) && (Object->GetMaskedFlags(RF_ClassDefaultObject | RF_DefaultSubObject | RF_ArchetypeObject) != RF_NoFlags);
}

TArray<UActorComponent*> UBlueprintEditingUtils::GetTemplateComponentsFromBlueprint(UBlueprint* Blueprint, TSubclassOf<UActorComponent> ClassFilter, bool bIncludeInherited)
{
	TArray<UActorComponent*> Result;
#if WITH_EDITOR
	if (IsValid(Blueprint))
	{
		Result = Blueprint->ComponentTemplates;
		UClass* GenClass = Blueprint->GeneratedClass.Get();
		// iterate all the inherent classes and add their components to the array.
		do {
			UBlueprintGeneratedClass* BPGenClass = Cast<UBlueprintGeneratedClass>(GenClass);
			if (!IsValid(BPGenClass))
			{
				break;
			}

			const TArray<USCS_Node*>& Nodes = BPGenClass->SimpleConstructionScript->GetAllNodes();
			for (USCS_Node* Node : Nodes) 
			{
				UActorComponent* ActualTemplate = Node->ComponentTemplate; //GetActualComponentTemplate(Cast<UBlueprintGeneratedClass>(Blueprint->GeneratedClass));
				if ((ClassFilter == nullptr) || (ActualTemplate->IsA(ClassFilter)))
				{
					Result.Add(Node->ComponentTemplate);
				}
			}

			if (!bIncludeInherited)
			{
				break;
			}

		} while (GenClass != AActor::StaticClass());
	}
#endif
	return Result;
}


bool UBlueprintEditingUtils::AddTemplateComponentToBlueprint(UBlueprint* Blueprint, TSubclassOf<UActorComponent> ComponentClass, UActorComponent*& OutComponent)
{
	OutComponent = nullptr;
	bool bResult = false;
#if WITH_EDITOR
	if (!IsValid(Blueprint) || !IsValid(ComponentClass) || !FBlueprintEditorUtils::DoesSupportComponents(Blueprint))
	{
		return bResult;
	}

	if (USCS_Node* Node = Blueprint->SimpleConstructionScript->CreateNode(ComponentClass, ComponentClass->GetFName()))
	{
		OutComponent = Node->ComponentTemplate; //GetActualComponentTemplate(Cast<UBlueprintGeneratedClass>(Blueprint->GeneratedClass));
		Blueprint->SimpleConstructionScript->AddNode(Node);
		bResult = true;
	}
#endif
	return bResult;
}

void UBlueprintEditingUtils::AddCopiesOfComponentsAsTemplatesForBlueprint(UBlueprint* Blueprint, TArray<UActorComponent*> Components)
{
#if WITH_EDITOR
	// NOTE: Rename components so they don't conflict with existing names.
	for (UActorComponent* Component : Components)
	{
		const FString ClassNameThatWillBeUsedInGenerator = FBlueprintEditorUtils::GetClassNameWithoutSuffix(Component->GetClass());
		FString NewBaseName = Blueprint->SimpleConstructionScript->GenerateNewComponentName(Component->GetClass(), FName(*ClassNameThatWillBeUsedInGenerator)).ToString();
		Component->Rename(*NewBaseName);

		FKismetEditorUtilities::FAddComponentsToBlueprintParams Params;
		Params.HarvestMode = FKismetEditorUtilities::EAddComponentToBPHarvestMode::Harvest_UseComponentName;
		FKismetEditorUtilities::AddComponentsToBlueprint(Blueprint, {Component}, Params);
	}
#endif
}

void UBlueprintEditingUtils::TryRemoveComponentsByTemplateFromBlueprint(UBlueprint* Blueprint, TArray<UActorComponent*> ComponentTemplates)
{
#if WITH_EDITOR
	if (!IsValid(Blueprint) || (ComponentTemplates.Num() == 0))
	{
		return;
	}

	if (USubobjectDataSubsystem* System = USubobjectDataSubsystem::Get())
	{
		FSubobjectDataHandle HandleToSelect;
		TArray<FSubobjectDataHandle> Subobjects;
		TArray<FSubobjectDataHandle> SubobjectsToProcess;
		TArray<FSubobjectDataHandle> SubobjectsToRemove;
		System->GatherSubobjectData(Blueprint->GeneratedClass->ClassDefaultObject, SubobjectsToProcess);
		FSubobjectDataHandle TrueRoot = SubobjectsToProcess[0];

		do 
		{
			Subobjects = SubobjectsToProcess;
			SubobjectsToProcess.Empty();
			for (FSubobjectDataHandle Subobject : Subobjects)
			{
				if (const UActorComponent* NodeComponentTemplate = Cast<UActorComponent>(Subobject.GetData()->GetObject()))
				{
					if (ComponentTemplates.Contains(NodeComponentTemplate))
					{
						SubobjectsToRemove.Add(Subobject);
					}
				}
			}
		} while (SubobjectsToProcess.Num() > 0);

		System->DeleteSubobjects(TrueRoot, SubobjectsToRemove, HandleToSelect, Blueprint);
	}
#endif
}

void UBlueprintEditingUtils::RecompileBlueprint(UBlueprint* Blueprint)
{
#if WITH_EDITOR
	FKismetEditorUtilities::CompileBlueprint(Blueprint);
#endif
}

