// Copyright 2023 WorldBLD. All rights reserved. 

#include "BlueprintDynamicMeshComponent.h"
#include "Components/HierarchicalInstancedStaticMeshComponent.h"

UHierarchicalInstancedStaticMeshComponent* UBlueprintDynamicMeshComponent::AddHismCompToOwner(bool& Success)
{
	auto* Hism = Cast<UHierarchicalInstancedStaticMeshComponent>(GetOwner()->AddComponentByClass(UHierarchicalInstancedStaticMeshComponent::StaticClass(), false, FTransform(), false));

	Success = true;
	return Hism;
}