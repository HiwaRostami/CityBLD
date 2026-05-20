// Copyright 2023 CityUtilsSoft. All rights reserved. 

#include "ModularKitRoad.h"

#include "RoadControlSplineComponent.h"
#include "CityKitElementComponent.h"
#include "Road.h" // for gameplay tags

#include "Components/SplineComponent.h"

///////////////////////////////////////////////////////////////////////////////////////////////////

AModularKitRoad::AModularKitRoad(const FObjectInitializer& ObjectInitializer) 
    : Super(ObjectInitializer) 
{
    ControlSpline = CreateDefaultSubobject<USplineComponent>(TEXT("ControlSpline"));
    ControlSpline->SetupAttachment(RootComponent);
    ControlSpline->bEditableWhenInherited = true;

    Element = CreateDefaultSubobject<UCityKitElementComponent>(TEXT("Element"));
    Element->bUseOwningActorTraits = false;
    Element->ElementProperties.bValidElement = true;
    Element->ElementProperties.bIsRoad = true;
}

///////////////////////////////////////////////////////////////////////////////////////////////////

///////////////////////////////////////////////////////////////////////////////////////////////////
