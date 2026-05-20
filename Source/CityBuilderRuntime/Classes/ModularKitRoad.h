// Copyright 2023 CityUtilsSoft. All rights reserved. 

#pragma once

#include "CoreMinimal.h"
#include "Components/SplineComponent.h"

#include "DynameshActor.h"

#include "ModularKitRoad.generated.h"

// A kit road is built using static meshes to generate the look of the road. 
UCLASS()
class CITYBUILDERRUNTIME_API AModularKitRoad : public ADynameshActor
{
	GENERATED_BODY()

public:
	AModularKitRoad(const FObjectInitializer& ObjectInitializer);

	///////////////////////////////////////////////////////////////////////////////////////////////

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Components")
	class USplineComponent* ControlSpline {nullptr};

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Components")
	class UCityKitElementComponent* Element {nullptr};

	///////////////////////////////////////////////////////////////////////////////////////////////

	///////////////////////////////////////////////////////////////////////////////////////////////
};

