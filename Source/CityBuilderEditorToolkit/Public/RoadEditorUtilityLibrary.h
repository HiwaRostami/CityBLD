// Copyright 2023 WorldBLD. All rights reserved. 

#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"

class URoadEditorWidget;
class ARoad;
class ARoadIntersection;

#include "RoadEditorUtilityLibrary.generated.h"

USTRUCT(BlueprintType)
struct FSpawnRoadElementParams
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category=Spawn)
	TSubclassOf<AActor> ElementClass;

	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category=Spawn)
	AActor* Template {nullptr};

	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category=Spawn)
	FTransform Transform {FTransform::Identity};
	
	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category=Tool)
	URoadEditorWidget* RoadTool {nullptr};

	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category=Tool)
	bool bPreconfigure {true};

	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category=Tool)
	bool bPostconfigure {true};

	FSpawnRoadElementParams() {}
};

UCLASS()
class CITYBUILDEREDITORTOOLKIT_API URoadEditorFunctionLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()
public:
	
	///////////////////////////////////////////////////////////////////////////////////////////////

	// Splits `Road` at `InputKey` of its ControlSpline. Spawns a new road using `SpawnParams`.
	UFUNCTION(BlueprintCallable, Category="CityBuilderEditor|Roads")
	static ARoad* SplitRoad(ARoad* Road, float InputKey, FSpawnRoadElementParams SpawnParams);

	// Spawns a new road using `SpawnParams`.
	UFUNCTION(BlueprintCallable, Category="CityBuilderEditor|Roads")
	static ARoad* SpawnRoad(const UObject* WorldContextObject, FSpawnRoadElementParams SpawnParams);

	// Spawns a new intersection using `SpawnParams`.
	UFUNCTION(BlueprintCallable, Category="CityBuilderEditor|Roads")
	static ARoadIntersection* SpawnIntersection(const UObject* WorldContextObject, FSpawnRoadElementParams SpawnParams);

	// Triggers updates for each road actor (ARoad, ARoadIntersection) in the array.
	UFUNCTION(BlueprintCallable, Category="CityBuilderEditor|Roads")
	static void UpdateRoadActors(const TArray<AActor*>& InActors);

	///////////////////////////////////////////////////////////////////////////////////////////////

	// Splits `Road` at `InputKey` of its ControlSpline. Spawns a new road using `RoadSpawnParams` 
	// and a new intersection using `IntersectionSpawnParams`.
	UFUNCTION(BlueprintCallable, Category="CityBuilderEditor|Roads")
	static void InsertIntersectionAtInputKeyInRoad(ARoad* Road, float InputKey, FSpawnRoadElementParams RoadSpawnParams, 
			FSpawnRoadElementParams IntersectionSpawnParams, ARoad*& OutNewRoad, ARoadIntersection*& OutNewIntersection);

	// Spawns an intersection using params `IntersectionSpawnParams` at either the end (bAtEnd = true) 
	// or beginning (= false) of the Road's ControlSpline.
	UFUNCTION(BlueprintCallable, Category="CityBuilderEditor|Roads")
	static void SpawnIntersectionAtRoadEnd(ARoad* Road, bool bAtEnd, TArray<AActor*> AdditionalRoads, 
			FSpawnRoadElementParams IntersectionSpawnParams, ARoadIntersection*& OutNewIntersection);
};
