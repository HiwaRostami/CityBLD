// Copyright 2023 WorldBLD. All rights reserved. 

#include "Blueprints/ElgEditorBP_DynamicMeshGenerator.h"


bool UElgEditorBP_DynamicMeshActor::CompareVectors2D(const FVector2D& A, const FVector2D& B, bool CompareY, bool IsLower)
{
	if (IsLower)
	{
		return (CompareY) ? A.Y < B.Y : A.X < B.X;
	}
	return (CompareY) ? A.Y > B.Y : A.X > B.X;
}

TArray<FVector2D> UElgEditorBP_DynamicMeshActor::SortVector2DArray(TArray<FVector2D> Vector2DArray, bool SortByY, bool IsLower)
{
	const int32 NumVectors = Vector2DArray.Num();
	for (int32 i = 0; i < NumVectors - 1; ++i)
	{
		for (int32 j = i + 1; j < NumVectors; ++j)
		{
			if (CompareVectors2D(Vector2DArray[j], Vector2DArray[i], SortByY, IsLower))
			{
				FVector2D TempVector = Vector2DArray[i];
				Vector2DArray[i] = Vector2DArray[j];
				Vector2DArray[j] = TempVector;
			}
		}
	}
	return Vector2DArray;
}

bool UElgEditorBP_DynamicMeshActor::IsPointOnLine2D(const FVector2D& x, const FVector2D& y, const FVector2D& z, float Tolerance)
{
	const FVector2D xy = y - x;
	const FVector2D xz = z - x;

	const float DotProduct = FVector2D::DotProduct(xy, xz);
	const float CrossProduct = FVector2D::CrossProduct(xy, xz);
	Tolerance = KINDA_SMALL_NUMBER;
	return FMath::Abs(CrossProduct) < Tolerance && DotProduct >= -Tolerance && DotProduct <= xy.SizeSquared();

}

bool UElgEditorBP_DynamicMeshActor::IsPointOnOtherSideOfLine2D(const FVector2D& Start, const FVector2D& End, const FVector2D& Point)
{
	const FVector2D xy = End - Start;
	const FVector2D xz = Point - Start;

	const float CrossProduct = FVector2D::CrossProduct(xy, xz);
	return CrossProduct > 0.0f;
}

bool UElgEditorBP_DynamicMeshActor::IsPointOnOtherSideOfLine(const FVector& StartPoint, const FVector& EndPoint,
	const FVector& PointToCheck, bool IsOnLineOk)
{
	FVector LineDirection = (EndPoint - StartPoint).GetSafeNormal();
	FVector PointToCheckDirection = (PointToCheck - StartPoint).GetSafeNormal();
	
	if (IsOnLineOk)
	{
		return FVector::DotProduct(LineDirection, PointToCheckDirection) >= 0;
	}
	
	return FVector::DotProduct(LineDirection, PointToCheckDirection) > 0;
}

bool UElgEditorBP_DynamicMeshActor::IsPointOnOtherSideOfLineBasedDirection(const FVector& Point, const FVector& Direction, const FVector& PointToCheck, bool IsOnLineOk)
{
	FVector LineDirection = Direction.GetSafeNormal();
	FVector PointToCheckDirection = (PointToCheck - Point).GetSafeNormal();

	if (IsOnLineOk)
	{
		return FVector::DotProduct(LineDirection, PointToCheckDirection) >= 0;
	}
	return FVector::DotProduct(LineDirection, PointToCheckDirection) > 0;
}

bool UElgEditorBP_DynamicMeshActor::FindIntersectionPointFromVector(const FVector& PointA, const FVector& DirectionA,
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

TArray<FVector> UElgEditorBP_DynamicMeshActor::MoveSplinePointsInward(USplineComponent* SplineComponent, float Offset)
{
	TArray<FVector> NewPoints;

	if (!SplineComponent || SplineComponent->GetNumberOfSplinePoints() == 0)
	{
		return NewPoints;
	}

	const int32 NumPoints = SplineComponent->GetNumberOfSplinePoints();
	NewPoints.Reserve(NumPoints);

	for (int32 i = 0; i < NumPoints; ++i)
	{
		FVector PointLocation = SplineComponent->GetLocationAtSplinePoint(i, ESplineCoordinateSpace::Local);
		FVector NewPointLocation = PointLocation - (SplineComponent->GetTangentAtSplinePoint(i, ESplineCoordinateSpace::Local) * Offset);
		NewPoints.Add(NewPointLocation);
	}

	return NewPoints;
}

FVector UElgEditorBP_DynamicMeshActor::FindSplineCenterPoint(const TArray<FVector>& SplinePoints)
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

TArray<FVector> UElgEditorBP_DynamicMeshActor::GetSplinePointLocations(USplineComponent* SplineComponent, ESplineCoordinateSpace::Type CoordinateSpace)
{
	TArray<FVector> PointLocations;

	if (!SplineComponent || SplineComponent->GetNumberOfSplinePoints() == 0)
	{
		return PointLocations;
	}

	const int32 NumPoints = SplineComponent->GetNumberOfSplinePoints();
	PointLocations.Reserve(NumPoints);

	for (int32 i = 0; i < NumPoints; ++i)
	{
		FVector PointLocation = SplineComponent->GetLocationAtSplinePoint(i, CoordinateSpace);
		PointLocations.Add(PointLocation);
	}

	return PointLocations;
}

FVector UElgEditorBP_DynamicMeshActor::MovePointTowardPoint(const FVector& PointToMove, const FVector& MoveTowards,
	float Offset)
{
	FVector Direction = (MoveTowards - PointToMove).GetSafeNormal();
	FVector NewPoint = PointToMove + (Direction * Offset);
	return NewPoint;
}

void UElgEditorBP_DynamicMeshActor::OffsetSplinePoints(USplineComponent* SourceSplineComponent, USplineComponent* TargetSplineComponent, float Offset, bool bOffsetInward)
{
	if (!SourceSplineComponent || !TargetSplineComponent)
	{
		return;
	}

	const int32 NumPoints = FMath::Min(SourceSplineComponent->GetNumberOfSplinePoints(), TargetSplineComponent->GetNumberOfSplinePoints());
	if (NumPoints == 0)
	{
		return;
	}

	FVector SourceSplineCenter = SourceSplineComponent->GetLocationAtSplineInputKey(0.5f, ESplineCoordinateSpace::Local);

	for (int32 i = 0; i < NumPoints; ++i)
	{
		FVector PointLocation = TargetSplineComponent->GetLocationAtSplinePoint(i, ESplineCoordinateSpace::Local);
		FVector OffsetDirection = (PointLocation - SourceSplineCenter).GetSafeNormal();
		float ScaleFactor = 1.0f + (bOffsetInward ? -Offset : Offset);

		FVector OffsetVector = OffsetDirection * Offset * ScaleFactor;
		PointLocation += OffsetVector;

		TargetSplineComponent->SetLocationAtSplinePoint(i, PointLocation, ESplineCoordinateSpace::Local);
	}
}

bool UElgEditorBP_DynamicMeshActor::IsPointDirectedTo(const FVector& Point, const FVector& Direction,
	const FVector& PointToCheck)
{
	FVector DirectionToCheck = (PointToCheck - Point).GetSafeNormal();
	float DotProduct = FVector::DotProduct(DirectionToCheck, Direction);
	return DotProduct > 0.0f;
}

void UElgEditorBP_DynamicMeshActor::GenerateSplineTangents(USplineComponent* SplineComponent)
{
	if (!SplineComponent)
	{
		return;
	}

	const int32 NumPoints = SplineComponent->GetNumberOfSplinePoints();
	if (NumPoints == 0)
	{
		return;
	}

	for (int32 PointIndex = 0; PointIndex < NumPoints; ++PointIndex)
	{
		FVector PointLocation = SplineComponent->GetLocationAtSplinePoint(PointIndex, ESplineCoordinateSpace::Local);
		FVector PreviousPointLocation = SplineComponent->GetLocationAtSplinePoint(FMath::Max(PointIndex - 1, 0), ESplineCoordinateSpace::Local);
		FVector NextPointLocation = SplineComponent->GetLocationAtSplinePoint(FMath::Min(PointIndex + 1, NumPoints - 1), ESplineCoordinateSpace::Local);

		FVector ArrivalTangent = (PointLocation - PreviousPointLocation).GetSafeNormal();
		FVector LeaveTangent = (NextPointLocation - PointLocation).GetSafeNormal();

		SplineComponent->SetTangentAtSplinePoint(PointIndex, ArrivalTangent, ESplineCoordinateSpace::Local);
		SplineComponent->SetTangentAtSplinePoint(PointIndex, LeaveTangent, ESplineCoordinateSpace::Local);
	}
}

void UElgEditorBP_DynamicMeshActor::InsetSpline(USplineComponent* SourceSpline, USplineComponent* TargetSpline,
	float InsetDistance)
{
	if (!SourceSpline || !TargetSpline)
	{
		return;
	}

	TargetSpline->ClearSplinePoints();

	const int32 NumPoints = SourceSpline->GetNumberOfSplinePoints();
	for (int32 PointIndex = 0; PointIndex < NumPoints; ++PointIndex)
	{
		FVector Position = SourceSpline->GetLocationAtSplinePoint(PointIndex, ESplineCoordinateSpace::World);
		FVector Tangent = SourceSpline->GetTangentAtSplinePoint(PointIndex, ESplineCoordinateSpace::World).GetSafeNormal();

		FVector NewPosition = Position + Tangent * InsetDistance;

		TargetSpline->AddSplinePoint(NewPosition, ESplineCoordinateSpace::World, false);
	}

	TargetSpline->UpdateSpline();
}

bool UElgEditorBP_DynamicMeshActor::AreLinesIntersecting(const FVector2D& LineStart1, const FVector2D& LineEnd1,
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

void UElgEditorBP_DynamicMeshActor::CalculateRotationDegreeForTwoLine(const FVector& middlepoint,
	const FVector& line1point, const FVector& line2point, float& RotationRadians, float& RotationDegrees, float& RotationDegrees360)
{
	FVector direction1 = line1point - middlepoint;
	FVector direction2 = line2point - middlepoint;

	direction1.Normalize();
	direction2.Normalize();

	float dotProduct = FVector::DotProduct(direction1, direction2);

	float rotationRadians = FMath::Acos(dotProduct);

	float rotationDegrees = FMath::RadiansToDegrees(rotationRadians);

	float rotationDegrees360 = rotationDegrees;
	
	if (FVector::CrossProduct(direction1, direction2).Z < 0)
	{
		rotationDegrees360 = 360.0f - rotationDegrees;
	}
	
	RotationRadians = rotationRadians;
	RotationDegrees = rotationDegrees;
	RotationDegrees360 = rotationDegrees360;
}

bool UElgEditorBP_DynamicMeshActor::CompareByAngle2D(const FVector2D& A, const FVector2D& B, const FVector2D& ReferencePoint)
{
	const float AngleA = FMath::Atan2(A.Y - ReferencePoint.Y, A.X - ReferencePoint.X);
	const float AngleB = FMath::Atan2(B.Y - ReferencePoint.Y, B.X - ReferencePoint.X);
	return AngleA < AngleB;
}

TArray<FVector2D> UElgEditorBP_DynamicMeshActor::SortCounterClockwise2D(TArray<FVector2D> Points, const FVector2D& ReferencePoint)
{
	std::sort(Points.GetData(), Points.GetData() + Points.Num(),
	   [&](const FVector2D& A, const FVector2D& B)
	   {
		   return CompareByAngle2D(A, B, ReferencePoint);
	   });
	return Points;
}
