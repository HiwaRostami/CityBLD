// Copyright 2023 WorldBLD. All rights reserved. 

#pragma once

#include "CoreMinimal.h"

#include "EnhancedSplineComponentVisualizer.h"

class CITYBUILDEREDITORTOOLKIT_API FRoadControlSplineComponentVisualizer : public FEnhancedSplineComponentVisualizer
{
	using Super = FEnhancedSplineComponentVisualizer;
public:
	
	FRoadControlSplineComponentVisualizer();
	virtual ~FRoadControlSplineComponentVisualizer();

	virtual void DrawVisualization(const UActorComponent* Component, const FSceneView* View, FPrimitiveDrawInterface* PDI) override;
	virtual bool VisProxyHandleClick(FEditorViewportClient* InViewportClient, HComponentVisProxy* VisProxy, const FViewportClick& Click) override;
	
protected:
	virtual void ChangeSelectionState(int32 Index, bool bIsCtrlHeld) override;

	void TriggerSelectionUpdate();

};
