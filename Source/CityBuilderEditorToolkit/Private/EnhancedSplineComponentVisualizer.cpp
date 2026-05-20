// Copyright 2023 WorldBLD. All rights reserved. 

#include "EnhancedSplineComponentVisualizer.h"


#include "Components/SplineComponent.h"
#include "Kismet/KismetSystemLibrary.h"


FEnhancedSplineComponentVisualizer::FEnhancedSplineComponentVisualizer() : Super()
{
	// Empty
}

FEnhancedSplineComponentVisualizer::~FEnhancedSplineComponentVisualizer()
{
	// Empty
}

void FEnhancedSplineComponentVisualizer::DrawVisualization(const UActorComponent* Component, const FSceneView* View, FPrimitiveDrawInterface* PDI)
{
	FSplineVizCustomizations Customizations = GetComponentCustomizations(Component);
	if (Customizations.bRender)
	{
		Super::DrawVisualization(Component, View, PDI);
	}
}

FSplineVizCustomizations FEnhancedSplineComponentVisualizer::GetComponentCustomizations(const UActorComponent* Component)
{
	FSplineVizCustomizations Customizations;
	if (IsValid(Component) && UKismetSystemLibrary::DoesImplementInterface(Component, USplineVizCustomizerInterface::StaticClass()))
	{
		Customizations = ISplineVizCustomizerInterface::Execute_SplineViz_GetCustomizations(Component, Component);
	}
	else if (IsValid(Component) && IsValid(Component->GetOwner()) &&
			UKismetSystemLibrary::DoesImplementInterface(Component->GetOwner(), USplineVizCustomizerInterface::StaticClass()))
	{
		Customizations = ISplineVizCustomizerInterface::Execute_SplineViz_GetCustomizations(Component->GetOwner(), Component);
	}
	return Customizations;
}

void FEnhancedSplineComponentVisualizer::TrackingStopped(FEditorViewportClient* InViewportClient, bool bInDidMove)
{
	/// @FIXME: There is a bug here where we will crash in the parent implementation if the spline was deleted under our noses.
	USplineComponent* SplineComp = GetEditedSplineComponent();
	if (IsValid(SplineComp))
	{
		Super::TrackingStopped(InViewportClient, bInDidMove);
	}
}
