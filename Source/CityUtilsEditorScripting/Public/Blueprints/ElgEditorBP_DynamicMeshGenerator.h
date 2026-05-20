// Copyright 2023 WorldBLD. All rights reserved. 

#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "Components/SplineComponent.h" 

#include "ElgEditorBP_DynamicMeshGenerator.generated.h"

/**
 * 
 */
UCLASS()
class CITYUTILSEDITORSCRIPTING_API UElgEditorBP_DynamicMeshActor : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()
	
public:
	UFUNCTION(BlueprintCallable, Category = "ElgEditor|Blueprint|DynamicMeshActor", meta = (DisplayName = "Compare By Angle 2D"))
	static bool CompareByAngle2D(const FVector2D& A, const FVector2D& B, const FVector2D& ReferencePoint);

	UFUNCTION(BlueprintCallable, Category = "ElgEditor|Blueprint|DynamicMeshActor", meta = (DisplayName = "Sort Counter Clockwise 2D"))
	static TArray<FVector2D> SortCounterClockwise2D(TArray<FVector2D> Points, const FVector2D& ReferencePoint);

	UFUNCTION(BlueprintCallable, Category = "ElgEditor|Blueprint|DynamicMeshActor", meta = (DisplayName = "Compare Vectors 2D"))
	static bool CompareVectors2D(const FVector2D& A, const FVector2D& B, bool CompareY, bool IsLower);

	UFUNCTION(BlueprintCallable, Category = "ElgEditor|Blueprint|DynamicMeshActor", meta = (DisplayName = "Sort Vector 2D Array 2D"))
	static TArray<FVector2D> SortVector2DArray(TArray<FVector2D> Vector2DArray, bool SortByY, bool IsLower);

	UFUNCTION(BlueprintCallable, Category = "ElgEditor|Blueprint|DynamicMeshActor", meta = (DisplayName = "Is PointOn Line 2D"))
	static bool IsPointOnLine2D(const FVector2D& x, const FVector2D& y, const FVector2D& z, float Tolerance = 0.1);

	UFUNCTION(BlueprintCallable, Category = "ElgEditor|Blueprint|DynamicMeshActor", meta = (DisplayName = "Is Point On Other Side Of Line 2D"))
	static bool IsPointOnOtherSideOfLine2D(const FVector2D& Start, const FVector2D& End, const FVector2D& Point);

	UFUNCTION(BlueprintPure, Category = "ElgEditor|Blueprint|DynamicMeshActor", meta = (DisplayName = "Is Point On Other Side Of Line"))
	static bool IsPointOnOtherSideOfLine(const FVector& StartPoint, const FVector& EndPoint, const FVector& PointToCheck, bool IsOnLineOk);
	
	UFUNCTION(BlueprintPure, Category = "ElgEditor|Blueprint|DynamicMeshActor", meta = (DisplayName = "Is Point On Other Side Of Line Based Direction"))
	static bool IsPointOnOtherSideOfLineBasedDirection(const FVector& Point, const FVector& Direction, const FVector& PointToCheck, bool IsOnLineOk);
	
	UFUNCTION(BlueprintPure, Category = "ElgEditor|Blueprint|DynamicMeshActor", meta = (DisplayName = "Get Intersection Point Of Two Vector With Directions"))
	static bool FindIntersectionPointFromVector(const FVector& PointA, const FVector& DirectionA,
						   const FVector& PointB, const FVector& DirectionB, FVector& Intersection);
	UFUNCTION(BlueprintCallable, Category = "ElgEditor|Blueprint|DynamicMeshActor", meta = (DisplayName = "Move Spline Points Inward"))
	static TArray<FVector> MoveSplinePointsInward(USplineComponent* SplineComponent, float Offset);
	
	UFUNCTION(BlueprintCallable, Category = "ElgEditor|Blueprint|DynamicMeshActor", meta = (DisplayName = "FindSplineCenterPoint"))
	static FVector FindSplineCenterPoint(const TArray<FVector>& SplinePoints);
	
	UFUNCTION(BlueprintCallable, Category = "ElgEditor|Blueprint|DynamicMeshActor", meta = (DisplayName = "GetSplinePointLocations"))
	static TArray<FVector> GetSplinePointLocations(USplineComponent* SplineComponent, ESplineCoordinateSpace::Type CoordinateSpace);

	UFUNCTION(BlueprintCallable, Category = "ElgEditor|Blueprint|DynamicMeshActor", meta = (DisplayName = "MovePointTowardPoint"))
	static FVector MovePointTowardPoint(const FVector& PointToMove, const FVector& MoveTowards, float Offset);

	UFUNCTION(BlueprintCallable, Category = "ElgEditor|Blueprint|DynamicMeshActor")
	static void OffsetSplinePoints(USplineComponent* SourceSplineComponent, USplineComponent* TargetSplineComponent, float Offset, bool bOffsetInward);

	UFUNCTION(BlueprintPure, Category = "ElgEditor|Blueprint|DynamicMeshActor")
	static bool IsPointDirectedTo(const FVector& Point, const FVector& Direction, const FVector& PointToCheck);

	UFUNCTION(BlueprintCallable, Category = "ElgEditor|Blueprint|DynamicMeshActor")
	static void GenerateSplineTangents(USplineComponent* SplineComponent);

	UFUNCTION(BlueprintCallable, Category = "ElgEditor|Blueprint|DynamicMeshActor")
	static void InsetSpline(USplineComponent* SourceSpline, USplineComponent* TargetSpline, float InsetDistance);

	UFUNCTION(BlueprintCallable, Category = "ElgEditor|Blueprint|DynamicMeshActor")
	static bool AreLinesIntersecting(const FVector2D& LineStart1, const FVector2D& LineEnd1,
						  const FVector2D& LineStart2, const FVector2D& LineEnd2);

	UFUNCTION(BlueprintPure, Category = "ElgEditor|Blueprint|DynamicMeshActor")
	static void CalculateRotationDegreeForTwoLine(const FVector& middlepoint,
	const FVector& line1point, const FVector& line2point, float& RotationRadians, float& RotationDegrees, float& RotationDegrees360);
	
};