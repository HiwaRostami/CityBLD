// Copyright 2023 WorldBLD. All rights reserved. 

#pragma once

#include "CoreMinimal.h"

class UStaticMesh;

#include "RoadSupportData.generated.h"

USTRUCT(BlueprintType)
struct FRoadSupportData
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category="Data")
	TArray<TObjectPtr<UStaticMesh>> SupportMeshes;

	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category="Data")
	float DistanceBetweenSupportMeshes {500.0f};

	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category="Data")
	bool bAvoidRoadOverlap {true};

	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category="Data")
	float MeshZOffset {0.0f};

	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category="Data")
	float RotationOffset {0.0f};
};
