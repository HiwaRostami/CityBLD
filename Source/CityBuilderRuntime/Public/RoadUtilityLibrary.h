// Copyright 2023 WorldBLD. All rights reserved. 

#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "VectorTypes.h"
#include "Algo/Reverse.h"
#include "Components/SplineComponent.h"
#include "DrawDebugHelpers.h"
#include "RoadUtilityLibrary.generated.h"

#define SWS ESplineCoordinateSpace::World

using namespace UE::Math;
using namespace UE::Geometry;

//class USplineComponent;

UCLASS()
class CITYBUILDERRUNTIME_API URoadUtilityLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public: 

	UFUNCTION(BlueprintCallable, Category = "CityBuilder | RoadEditor")
	static FSplinePoint GetSplinePoint(USplineComponent* Spline, int Index, ESplineCoordinateSpace::Type CoordSpace = ESplineCoordinateSpace::World);

	UFUNCTION(BlueprintCallable, Category = "CityBuilder | RoadEditor")
	static void SetSplinePoint(USplineComponent* Spline, const FSplinePoint& Point, int Index, ESplineCoordinateSpace::Type CoordSpace = ESplineCoordinateSpace::World, bool UpdateSpline = false);

	UFUNCTION(BlueprintCallable, Category = "CityBuilder | RoadEditor")
	static void GetSplinePoints(USplineComponent* Spline, TArray<FSplinePoint>& Points, int Begin, int End, ESplineCoordinateSpace::Type CoordSpace = ESplineCoordinateSpace::World);

	UFUNCTION(BlueprintCallable, Category = "CityBuilder | RoadEditor")
	static void InsertSplinePoint(USplineComponent* Spline, int Index, FVector WorldLocation, ESplinePointType::Type SplinePointType, bool UpdateSpline);

	UFUNCTION(BlueprintCallable, Category = "CityBuilder | RoadEditor")
	static void InvertSpline(USplineComponent* Spline);

	UFUNCTION(BlueprintCallable, Category = "CityBuilder | RoadEditor")
	static void CutSpline(USplineComponent* Spline, float InputKey, bool bDirection=true, ESplinePointType::Type NewPointType=ESplinePointType::Linear);

	UFUNCTION(BlueprintCallable, Category = "CityBuilder | RoadEditor")
	static void AppendSpline(USplineComponent* Spline1, const USplineComponent* Spline2, bool bEnd=true, bool bUpdateSpline=true);

	UFUNCTION(BlueprintCallable, Category = "CityBuilder | RoadEditor")
	static void SampleSplineToTransforms(const USplineComponent* Spline, float TimeBegin, float TimeEnd, 
		TArray<FTransform>& Frames, TArray<double>& FrameTimes,
		FGeometryScriptSplineSamplingOptions SamplingOptions, FTransform RelativeTransform, bool bIncludeScale
	);

	UFUNCTION(BlueprintPure, Category = "CityBuilder | RoadEditor")
	static float FindInputKeyClosestToWorldLocationInRange(const USplineComponent* Spline, const FVector& WorldLocation, int Begin, int End);
	
	UFUNCTION(BlueprintPure, Category = "CityBuilder | RoadEditor")
	static FVector GetAverageLocation(const TArray<FVector>& Points);

	UFUNCTION(BlueprintCallable, Category = "CityBuilder | RoadEditor")
	static void FindClosestSplinePointAmongActors(const TArray<AActor*>& Actors, const FVector& Location, const FString& ComponentName, FVector& Point, AActor*& Actor, float& Ik);

	UFUNCTION(BlueprintCallable, Category = "CityBuilder | RoadEditor")
	static bool ConvertSplineToPolyLineWithDistances(const USplineComponent* Spline, ESplineCoordinateSpace::Type CoordinateSpace, float MaxSquareDistanceFromSpline, TArray<FVector>& OutPoints, TArray<double>& OutDistances, float IkBegin=0.0f, float IkEnd=0.0f);

	UFUNCTION(BlueprintCallable, Category = "CityBuilder | RoadEditor")
	static bool ConvertSplineSegmentToPolyLineWithDistances(const USplineComponent* Spline, int32 SplinePointStartIndex, ESplineCoordinateSpace::Type CoordinateSpace, float MaxSquareDistanceFromSpline, TArray<FVector>& OutPoints, TArray<double>& OutDistances);

#if WITH_EDITOR
	UFUNCTION(BlueprintCallable, Category = "CityBuilder | RoadEditor")
	static void GetLandscapeEditLayersNames(class ALandscapeProxy* LandscapeProxy, TArray<FString>& Names); 

	UFUNCTION(BlueprintCallable, Category = "CityBuilder | RoadEditor")
	static void RequestLandscapeUpdate(ALandscapeProxy* LandscapeProxy, bool bInUserTriggered);
	
	UFUNCTION(BlueprintCallable, Category = "CityBuilder | RoadEditor")
	void ApplySpline(ALandscapeProxy* LandscapeProxy, USplineComponent* InSplineComponent, float StartWidth, float EndWidth, float StartSideFalloff, float EndSideFalloff, float StartRoll, float EndRoll, int32 NumSubdivisions, bool bRaiseHeights, bool bLowerHeights, class ULandscapeLayerInfoObject* PaintLayer, FName EditLayerName);

	UFUNCTION(BlueprintCallable, Category = "CityBuilder | RoadEditor")
	static void ResetLandscapeHeightData(ALandscapeProxy* LandscapeProxy, FName EditLayerName);

#endif

	UFUNCTION(BlueprintCallable, Category = "CityBuilder | RoadEditor")
	static void SaveUStructAsJson(UScriptStruct* Struct, FString OutPath);

};

#undef SWS