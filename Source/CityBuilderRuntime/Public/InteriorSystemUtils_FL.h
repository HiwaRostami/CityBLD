// Copyright 2023 WorldBLD. All rights reserved. 


#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"

#include "Components/SplineComponent.h" 

#include "Utils\Vector2DI.h"

#include "InteriorSystemUtils_FL.generated.h"


/**
 * 
 */
UCLASS()
class CITYBUILDERRUNTIME_API UInteriorSystemUtils_FL : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintCallable, Category = "CityBuilder|InteriorSystem")
	static bool GetSplineBoundingBoxI(USplineComponent* SplineComponent, float Offset, bool World, FVector2DI& Min, FVector2DI& Max);
	
	UFUNCTION(BlueprintCallable, Category = "CityBuilder|InteriorSystem")
	static TArray<FVector2DI> GetPointsInsidePolygonI(int X, int Y, const TArray<FVector2DI>& PolygonPoints);
	
	UFUNCTION(BlueprintCallable, Category = "CityBuilder|InteriorSystem")
	static bool IsPointInsidePolygonI(const FVector2DI& TestPoint, const TArray<FVector2DI>& PolygonPoints);
	
	//--------------------------------------------------------
	
	UFUNCTION(BlueprintCallable, Category = "CityBuilder|InteriorSystem")
	static bool AreLinesIntersecting(const FVector2D& LineStart1, const FVector2D& LineEnd1,
						  const FVector2D& LineStart2, const FVector2D& LineEnd2);

	UFUNCTION(BlueprintPure, Category = "CityBuilder|InteriorSystem", meta = (DisplayName = "Get Intersection Point Of Two Vector With Directions"))
	static bool FindIntersectionPointFromVector(const FVector& PointA, const FVector& DirectionA,
						   const FVector& PointB, const FVector& DirectionB, FVector& Intersection);

	UFUNCTION(BlueprintCallable, Category = "CityBuilder|InteriorSystem", meta = (DisplayName = "FindSplineCenterPoint"))
	static FVector FindSplineCenterPoint(const TArray<FVector>& SplinePoints);

	UFUNCTION(BlueprintCallable, Category = "CityBuilder|InteriorSystem")
	static void test32();

	UFUNCTION(BlueprintCallable, Category = "CityBuilder|InteriorSystem")
	static TArray<FVector2D> ComputeCentralLine(const TArray<FVector2D>& PolygonPoints);
};