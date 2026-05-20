// Copyright 2023 WorldBLD. All rights reserved. 

#pragma once

#include "CoreMinimal.h"
#include "UObject/NoExportTypes.h"
#include "PropsGeneratorBase.generated.h"

/**
 * 
 */
UCLASS(Abstract, Blueprintable)
class CITYBUILDERRUNTIME_API UPropsGeneratorBase : public UObject
{
	GENERATED_BODY()

public:

	UFUNCTION(BlueprintCallable, BlueprintImplementableEvent, Category = "Road")
	void RebuildGeometry(const UObject* Road, const UStruct* Style);

};
