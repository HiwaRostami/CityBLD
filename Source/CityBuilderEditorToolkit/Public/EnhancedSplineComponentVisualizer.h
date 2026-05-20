// Copyright 2023 WorldBLD. All rights reserved. 

#pragma once

#include "CoreMinimal.h"
#include "SplineComponentVisualizer.h"

#include "ISplineVizCustomizerInterface.h"

class CITYBUILDEREDITORTOOLKIT_API FEnhancedSplineComponentVisualizer : public FSplineComponentVisualizer
{
	using Super = FSplineComponentVisualizer;
public:
	
	FEnhancedSplineComponentVisualizer();
	virtual ~FEnhancedSplineComponentVisualizer();

	virtual void DrawVisualization(const UActorComponent* Component, const FSceneView* View, FPrimitiveDrawInterface* PDI) override;
	virtual void TrackingStopped(FEditorViewportClient* InViewportClient, bool bInDidMove) override;

	virtual FSplineVizCustomizations GetComponentCustomizations(const UActorComponent* Component);
};
