// Copyright 2023 WorldBLD. All rights reserved. 

#pragma once

#include "CoreMinimal.h"
#include "Components/DynamicMeshComponent.h"
#include "Components/HierarchicalInstancedStaticMeshComponent.h"
#include "Engine/Blueprint.h"
#include "BlueprintDynamicMeshComponent.generated.h"

/**
 * 
 */
UCLASS(Blueprintable)
class CITYBUILDERRUNTIME_API UBlueprintDynamicMeshComponent : public UDynamicMeshComponent
{
	GENERATED_BODY()

public:

	UFUNCTION(BlueprintCallable, Category="Util")
	UHierarchicalInstancedStaticMeshComponent* AddHismCompToOwner(bool& Success);
	
};
