// Copyright 2023 WorldBLD. All rights reserved. 

#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"

#include "StreetMapUtils.h"
#include "RoadEditorUtilityLibrary.h"

#include "RoadEditorStreetMapUtils.generated.h"

USTRUCT(BlueprintType)
struct FCombineRoadsAtJointSettings
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category="Settings")
	FSpawnRoadElementParams RoadSpawnTemplate;

	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category="Settings")
	FSpawnRoadElementParams IntersectionSpawnTemplate;

	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category="Settings")
	bool bSplitRoads {true};

	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category="Settings")
	bool bFormIntersections {true};

	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category="Settings")
	bool bIncrementSlowTaskProgress {false};
};

UCLASS()
class URoadEditorStreetMapUtils : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()
public:
	
	UFUNCTION(BlueprintCallable, Category="CityBLD|StreetMap")
	static void CombineRoadsAllJoints(FCombineRoadsAtJointSettings Settings, UPARAM(ref) FStreetMapRoadStripResult& InRoadStrips);
};
