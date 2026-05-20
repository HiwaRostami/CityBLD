// Fill out your copyright notice in the Description page of Project Settings.


#include "RoadModule.h"
#include "Road.h"

#include "CityKitElementUtils.h"
#include "CityKitElementComponent.h"

ARoadModule::ARoadModule(const FObjectInitializer& ObjectInitializer) 
    : Super(ObjectInitializer)
{
    // Empty
}

UDynamicMesh* ARoadModule::Update()
{
    UDynamicMeshComponent* DynMeshComponent = GetDynamicMeshComponent();
    UDynamicMesh* DynMesh = DynMeshComponent->GetDynamicMesh();

    DynMesh->Reset();
    OnRebuildGeneratedMesh(DynMesh);

    return DynMesh;
}

FSplineVizCustomizations ARoadModule::SplineViz_GetCustomizations_Implementation(const class UActorComponent* Component) const
{
    return FSplineVizCustomizations(bShowSplines);
}
