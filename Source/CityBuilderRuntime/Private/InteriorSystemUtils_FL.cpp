// Copyright 2023 WorldBLD. All rights reserved. 


#include "InteriorSystemUtils_FL.h"

#include "Serialization/ObjectAndNameAsStringProxyArchive.h"

bool UInteriorSystemUtils_FL::GetSplineBoundingBoxI(USplineComponent* SplineComponent, float Offset, bool World,
	FVector2DI& Min, FVector2DI& Max)
{
	if (!SplineComponent) return {};

	FBox Box(ForceInit);
    
	// Iterate over spline points to construct the bounding box
	const int32 PointCount = SplineComponent->GetNumberOfSplinePoints();
	for (int32 i = 0; i < PointCount; ++i)
	{
		const FVector PointLocation = SplineComponent->GetLocationAtSplinePoint(i, World ? ESplineCoordinateSpace::World : ESplineCoordinateSpace::Local );
		Box += PointLocation;
	}

	// Expand the box by the offset amount
	
	Box = Box.ExpandBy(Offset);

	// Convert to 2D box (ignoring Z-axis)
	FBox2D Box2D(ForceInit);
	Box2D += FVector2D(Box.Min);
	Box2D += FVector2D(Box.Max);

	Min = FVector2DI(Box2D.Min.X, Box2D.Min.Y);
	Max = FVector2DI(Box2D.Max.X, Box2D.Max.Y);

	return true;
}

TArray<FVector2DI> UInteriorSystemUtils_FL::GetPointsInsidePolygonI(int X, int Y, const TArray<FVector2DI>& PolygonPoints)
{
	TArray<FVector2DI> InsidePoints;

	if (PolygonPoints.Num() < 3) 
	{
		return InsidePoints; // A valid polygon cannot have less than 3 points
	}

	// Iterate through each point in the grid
	for (int i = 0; i < X; ++i)
	{
		for (int j = 0; j < Y; ++j)
		{
			FVector2DI TestPoint(i, j);

			// Check if the point is inside the polygon
			if (IsPointInsidePolygonI(TestPoint, PolygonPoints))
			{
				InsidePoints.Add(TestPoint);
			}
		}
	}

	return InsidePoints;
}

bool UInteriorSystemUtils_FL::IsPointInsidePolygonI(const FVector2DI& TestPoint, const TArray<FVector2DI>& PolygonPoints)
{
	bool Inside = false;
	int Count = PolygonPoints.Num();

	for (int i = 0, j = Count - 1; i < Count; j = i++)
	{
		const FVector2D& Pi = PolygonPoints[i];
		const FVector2D& Pj = PolygonPoints[j];

		// Check if the point is within the bounds of the line segment
		if (((Pi.Y > TestPoint.Y) != (Pj.Y > TestPoint.Y)) &&
			(TestPoint.X < (Pj.X - Pi.X) * (TestPoint.Y - Pi.Y) / (Pj.Y - Pi.Y) + Pi.X))
		{
			Inside = !Inside;
		}
	}

	return Inside;
}

bool UInteriorSystemUtils_FL::AreLinesIntersecting(const FVector2D& LineStart1, const FVector2D& LineEnd1,
	const FVector2D& LineStart2, const FVector2D& LineEnd2)
{
	FVector2D Dir1 = LineEnd1 - LineStart1;
	FVector2D Dir2 = LineEnd2 - LineStart2;

	float Determinant = Dir1.X * Dir2.Y - Dir1.Y * Dir2.X;

	if (FMath::IsNearlyZero(Determinant))
	{
		return false;
	}

	FVector2D Diff = LineStart2 - LineStart1;

	float Param1 = (Diff.X * Dir2.Y - Diff.Y * Dir2.X) / Determinant;
	float Param2 = (Diff.X * Dir1.Y - Diff.Y * Dir1.X) / Determinant;

	if (Param1 >= 0.0f && Param1 <= 1.0f && Param2 >= 0.0f && Param2 <= 1.0f)
	{
		return true;
	}

	return false;
}

bool UInteriorSystemUtils_FL::FindIntersectionPointFromVector(const FVector& PointA, const FVector& DirectionA,
	const FVector& PointB, const FVector& DirectionB, FVector& Intersection)
{
	const FVector Delta = PointB - PointA;
	const FVector CrossProduct = FVector::CrossProduct(DirectionA, DirectionB);
    
	if (CrossProduct.IsNearlyZero())
	{
		return false; // Lines are parallel, no intersection
	}
    
	const float s = FVector::CrossProduct(Delta, DirectionB).Size() / CrossProduct.Size();
	FVector IntersectionTemp = PointA + s * DirectionA;
	Intersection = IntersectionTemp;
	return true;
}

FVector UInteriorSystemUtils_FL::FindSplineCenterPoint(const TArray<FVector>& SplinePoints)
{
	FVector CenterPoint = FVector::ZeroVector;

	if (SplinePoints.Num() == 0)
	{
		return CenterPoint;
	}

	for (const FVector& Point : SplinePoints)
	{
		CenterPoint += Point;
	}

	CenterPoint /= SplinePoints.Num();

	return CenterPoint;
}

void UInteriorSystemUtils_FL::test32()
{
	//int coord[5][5];
}

TArray<FVector2D> UInteriorSystemUtils_FL::ComputeCentralLine(const TArray<FVector2D>& PolygonPoints)
{
	TArray<FVector2D> CentralLine;

	// Check if there are enough points to form a polygon
	if (PolygonPoints.Num() < 3)
	{
		// Not enough points to form a polygon, return an empty array
		return CentralLine;
	}

	// Compute the centroid of the polygon
	FVector2D Centroid(0.0f, 0.0f);
	float SignedArea = 0.0f;
	float A = 0.0f; // Partial signed area

	// Iterate over polygon vertices to compute the centroid
	for (int32 i = 0; i < PolygonPoints.Num(); ++i)
	{
		FVector2D CurrentPoint = PolygonPoints[i];
		FVector2D NextPoint = PolygonPoints[(i + 1) % PolygonPoints.Num()]; // Wrap around to the first point

		A = CurrentPoint.X * NextPoint.Y - NextPoint.X * CurrentPoint.Y;
		SignedArea += A;

		Centroid += (CurrentPoint + NextPoint) * A;
	}

	SignedArea *= 0.5f;
	Centroid /= (6.0f * SignedArea);

	// Compute the central line points by averaging each side's midpoint with the centroid
	for (int32 i = 0; i < PolygonPoints.Num(); ++i)
	{
		FVector2D Midpoint = (PolygonPoints[i] + PolygonPoints[(i + 1) % PolygonPoints.Num()]) * 0.5f;
		CentralLine.Add((Midpoint + Centroid) * 0.5f);
	}

	// Return the computed central line points
	return CentralLine;
}
