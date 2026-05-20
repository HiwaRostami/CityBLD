// Copyright 2023 WorldBLD. All rights reserved. 

#include "CityStreetMapActor.h"
#include "CityKitElementComponent.h"

ACityStreetMapActor::ACityStreetMapActor(const FObjectInitializer& ObjectInitializer) 
	: Super(ObjectInitializer)
{
	Element = CreateDefaultSubobject<UCityKitElementComponent>(TEXT("Element"));
    Element->bUseOwningActorTraits = false;
    Element->ElementProperties.bValidElement = true;
    Element->ElementProperties.bIsPlaceholder = true;
}
