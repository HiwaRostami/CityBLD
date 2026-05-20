// Copyright 2023 WorldBLD. All rights reserved. 

#pragma once

#include "CoreMinimal.h"
#include "StreetMapActor.h"

class UCityKitElementComponent;

#include "CityStreetMapActor.generated.h"

UCLASS()
class CITYBUILDERRUNTIME_API ACityStreetMapActor : public AStreetMapActor
{
	GENERATED_BODY()
public:
	ACityStreetMapActor(const FObjectInitializer& ObjectInitializer); 
	
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "CityBLD")
	class UCityKitElementComponent* Element {nullptr};
};
