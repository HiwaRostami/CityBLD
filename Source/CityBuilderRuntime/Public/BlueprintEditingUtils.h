// Copyright 2023 WorldBLD. All rights reserved. 

#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "Templates/SubclassOf.h"
#include "Components/ActorComponent.h" // For UActorComponent
#include "GameFramework/Actor.h"  // If using AActor types
#include "UObject/Class.h"  // For UClass functionality


class UBlueprint;
class UActorComponent;


#include "BlueprintEditingUtils.generated.h"

UCLASS()
class UBlueprintEditingUtils : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:

	UFUNCTION(BlueprintPure, Category="CityBLD|Util|BP")
	static UBlueprint* GetBlueprintFromObject(UObject* Object);

	UFUNCTION(BlueprintPure, Category="CityBLD|Util|BP")
	static UBlueprint* GetBlueprintFromClass(UClass* Class);

	UFUNCTION(BlueprintPure, Category="CityBLD|Util|BP")
	static FString GetBlueprintDisplayName(UBlueprint* Blueprint);

	UFUNCTION(BlueprintPure, Category="CityBLD|Util|BP")
	static bool IsClassDefaultObject(UObject* Object);

	// Returns the list of template components that exists on the Blueprint.
	UFUNCTION(BlueprintPure, Category="CityBLD|Util|BP")
	static TArray<UActorComponent*> GetTemplateComponentsFromBlueprint(UBlueprint* Blueprint, TSubclassOf<UActorComponent> ClassFilter = nullptr, bool bIncludeInherited = false);

	// Adds a new component templace with class ComponentClass, returning the template as OutComponent.
	UFUNCTION(BlueprintCallable, Category="CityBLD|Util|BP", Meta=(DeterminesOutputType="ComponentClass", DynamicOutputParam="OutComponent"))
	static bool AddTemplateComponentToBlueprint(UBlueprint* Blueprint, TSubclassOf<UActorComponent> ComponentClass, UActorComponent*& OutComponent);

	UFUNCTION(BlueprintCallable, Category="CityBLD|Util|BP")
	static void AddCopiesOfComponentsAsTemplatesForBlueprint(UBlueprint* Blueprint, TArray<UActorComponent*> Components);

	// Tries to remove the ComponentTemplate from the SimpleConstructScript of Blueprint.
	UFUNCTION(BlueprintCallable, Category="CityBLD|Util|BP")
	static void TryRemoveComponentsByTemplateFromBlueprint(UBlueprint* Blueprint, TArray<UActorComponent*> ComponentTemplates);

	UFUNCTION(BlueprintCallable, Category="CityBLD|Util|BP")
	static void RecompileBlueprint(UBlueprint* Blueprint);
};
