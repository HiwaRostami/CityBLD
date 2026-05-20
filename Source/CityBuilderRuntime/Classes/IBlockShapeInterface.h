// Copyright 2023 WorldBLD. All rights reserved. 

#pragma once

#include "CoreMinimal.h"

#include "BlockGen.h"

class USplineComponent;
class UDynamicMeshComponent;

#include "IBlockShapeInterface.generated.h"

///////////////////////////////////////////////////////////////////////////////////////////////////

UINTERFACE(BlueprintType)
class UBlockShapeInterface : public UInterface { GENERATED_BODY() };

// Abstracted version of a BlockShape actor so C++ can interact with BP.
// NOTE: CallInEditor is needed because we sometimes operate on these actors in special editor contexts.
class IBlockShapeInterface
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintNativeEvent, CallInEditor)
	UDynamicMeshComponent* GetBlockDynamicMesh() const;

	UFUNCTION(BlueprintNativeEvent, CallInEditor)
	USplineComponent* GetBlockBorderSpline() const;

	UFUNCTION(BlueprintNativeEvent, CallInEditor)
	USplineComponent* GetBlockInteriorSpline() const;

	UFUNCTION(BlueprintNativeEvent, CallInEditor)
	void AcceptBlockGenResult(const FBlockGenResult& Result);
};

///////////////////////////////////////////////////////////////////////////////////////////////////