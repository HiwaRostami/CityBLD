// Copyright 2023 WorldBLD. All rights reserved. 

#pragma once

#include "CoreMinimal.h"
#include "Components/SplineComponent.h"
#include "ISplineVizCustomizerInterface.generated.h"

///////////////////////////////////////////////////////////////////////////////////////////////////

USTRUCT(BlueprintType)
struct FSplineVizCustomizations
{
	GENERATED_BODY()

	FSplineVizCustomizations() {}
	FSplineVizCustomizations(bool bInRender) : bRender(bInRender) {}

	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category="Debug")
	bool bRender {true};
};

UINTERFACE(MinimalAPI, BlueprintType)
class USplineVizCustomizerInterface : public UInterface { GENERATED_BODY() };

// Interface for requesting spline rendering properties from an Actor or Component.
class CITYBUILDERRUNTIME_API ISplineVizCustomizerInterface
{
	GENERATED_BODY()

public:

	// Gets the properties of this element.
	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, CallInEditor, Category="Debug")
	FSplineVizCustomizations SplineViz_GetCustomizations(const class UActorComponent* Component) const;


protected:
	virtual FSplineVizCustomizations SplineViz_GetCustomizations_Implementation(const class UActorComponent* Component) const {return FSplineVizCustomizations();}
};

///////////////////////////////////////////////////////////////////////////////////////////////////

