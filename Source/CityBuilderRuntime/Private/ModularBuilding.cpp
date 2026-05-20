// Copyright 2023 WorldBLD. All rights reserved.

#include "ModularBuilding.h"
#include "UObject/ConstructorHelpers.h"
#include "Kismet/KismetMathLibrary.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Polygon2.h"
#include "Components/SplineComponent.h"
#include "Intersection/IntrSegment2Segment2.h"
#include "Curve/PolygonIntersectionUtils.h"

#include "GeometryScript/MeshAssetFunctions.h"
#include "GeometryScript/MeshBasicEditFunctions.h"
#include "GeometryScript/MeshPrimitiveFunctions.h"
#include "GeometryScript/MeshBooleanFunctions.h"
#include "GeometryScript/MeshQueryFunctions.h"
#include "GeometryScript/MeshSelectionQueryFunctions.h"
#include "GeometryScript/MeshModelingFunctions.h"
#include "GeometryScript/MeshDecompositionFunctions.h"
#include "GeometryScript/MeshRepairFunctions.h"
#include "GeometryScript/MeshRemeshFunctions.h"
#include "GeometryScript/MeshTransformFunctions.h"
#include "GeometryScript/MeshPolygroupFunctions.h"
#include "GeometryScript/MeshMaterialFunctions.h"
#include "GeometryScript/MeshVertexColorFunctions.h"
#include "Materials/MaterialInterface.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"

#include "Runtime/Launch/Resources/Version.h"

#include "StraightSkeleton.h"
#include "OMBB.h"

#define SLS ESplineCoordinateSpace::Local
#define SWS ESplineCoordinateSpace::World
#define NEXT(x, y) ((x + 1)) % y
#define PREV(x, y) ((x - 1 + y)) % y
#define ITER(x, y, z) ((x + y + z)) % z

using namespace UE::Geometry;
using namespace StraightSkeleton;

typedef TTuple<FRegion*, FDoubleRange> RegionRange;

// Util

void DebugDrawPoints(UWorld* World, const TArray<FVector2d>& Points, FColor Color = FColor::White, int Duration = 10, int Width = 6, float Z = 0.0, float PointsRate = 0.1)
{
	if (Points.IsEmpty())
		return;

	double LineLen = 0.0f;
	for (int i = 0; i < Points.Num(); i++)
	{
		int INext = NEXT(i, Points.Num());
		FSegment2d Seg(Points[i], Points[INext]);
		LineLen += Seg.Length();
	}

	FColor Half = FColor(.5 * Color.R, .5 * Color.G, .5 * Color.B);
	int Sample = 0;
	for (int i = 0; i < Points.Num(); i++)
	{
		int INext = NEXT(i, Points.Num());

		FSegment2d Seg(Points[i], Points[INext]);
		float Samples = Seg.Length() * PointsRate;
		Samples = FMath::Min(1e4, Samples);
		for (int j = 0; j < Samples; j++)
		{
			double Scale = FMath::Min(1.0, (double)Sample / (LineLen * PointsRate));
			FColor NewColor = FColor(
				(float)Color.R * (1.0 - Scale),
				(float)Color.G * (1.0 - Scale),
				(float)Color.B * (1.0 - Scale)
			);

			UKismetSystemLibrary::DrawDebugPoint((UObject*)World, FVector(Seg.PointBetween(j / Samples), Z), Width, NewColor, Duration);
			Sample += 1;
		}

		/*UKismetSystemLibrary::DrawDebugLine(World,
			FV3(Points[i]),
			FV3(Points[INext]),
			Color, Duration, Width
		);*/
	}

	UKismetSystemLibrary::DrawDebugPoint((UObject*)World, FVector(Points[0], Z), Width * 1.25, FColor::Red, Duration);
	for (int i = 1; i < Points.Num(); i++)
	{
		UKismetSystemLibrary::DrawDebugPoint((UObject*)World, FVector(Points[i], Z), Width * 1.25, FColor::White, Duration);
	}
}

void DebugDrawLines(UWorld* World, const TArray<FVector2d>& Points, FColor Color = FColor::White, int Duration = 10, int Width = 20, float Z = 0.0, bool bClosedLoop = true)
{
	int PointsNum = Points.Num() - (int)!bClosedLoop;
	for (int i = 0; i < PointsNum; i++)
	{
		int INext = NEXT(i, PointsNum);
		UKismetSystemLibrary::DrawDebugLine((UObject*)World, FVector(Points[i], Z), FVector(Points[INext], Z), Color, Duration, Width);
	}

	if (!Points.IsEmpty())
		UKismetSystemLibrary::DrawDebugPoint((UObject*)World, FVector(Points[0], Z), 12, FColor::Red, Duration);
}

double GetLineLen(const FPolygon2d& Poly, int Index)
{
	double Len = 0.0;
	for (int i = 0; i < Index; i++)
		Len += Poly.Segment(i).Length();
	return Len;
}

double GetLineLen(const TArray<FVector2d>& Points, int Index)
{
	double Len = 0.0;
	for (int i = 0; i < Index; i++)
	{
		int INext = (i + 1) % Points.Num();
		Len += (Points[INext] - Points[i]).Length();
	}
	return Len;
}

int GetSegmentAtDist(const TArray<FVector2d>& Points, double Dist)
{
	double CurrDist = 0.0;
	for (int i = 0; i < Points.Num(); i++)
	{
		int INext = (i + 1) % Points.Num();
		CurrDist += (Points[INext] - Points[i]).Length();
		if (CurrDist > Dist)
			return i;
	}
	return Points.Num();
}

FVector2d GetPointAtDist(const TArray<FVector2d>& Poly, double Dist, int* Index = nullptr)
{
	double Len = GetLineLen(Poly, Poly.Num());
	Dist = FMath::Fmod(Dist, Len);

	if (Poly.IsEmpty())
	{
		if (Index) *Index = -1;
		return FVector2d::ZeroVector;
	}

	double Pos = 0.0;
	for (int i = 0; i < Poly.Num(); i++)
	{
		int INext = (i + 1) % Poly.Num();
		FVector2d Seg = (Poly[INext] - Poly[i]);
		double NextPos = Pos + Seg.Length();
		if (NextPos >= Dist)
		{
			if (Index) *Index = i;
			return Poly[i] + Seg.GetSafeNormal() * (Dist - Pos);
		}
		Pos += Seg.Length();
	}
	if (Index) *Index = Poly.Num() - 1;
	return FVector2d::ZeroVector;
};

void GetPointsLoop(const TArray<FVector2d>& Points, double Dist1, double Dist2, int Dir, TArray<FVector2d>& OutPoints)
{

	TArray<FVector2d> PointsL, PointsR;
	PointsL.Reserve(Points.Num());
	PointsR.Reserve(Points.Num());

	//FVector2d Point1, Point2;
	//The line above is commented out because the variables are not used, throwing an error in UE5.5+

	double CurrDist = 0.0;
	for (int i = 0; i < Points.Num(); i++)
	{
		int INext = (i + 1) % Points.Num();
		FSegment2d Seg(Points[INext], Points[i]);

		if (CurrDist < Dist1 || CurrDist > Dist2)
		{
			PointsL.Push(Points[i]);
			double Extent = CurrDist - Dist1;
			if (Extent > 0 && Extent < Seg.Length())
			{
				FVector2d Point = Seg.PointBetween(Extent / Seg.Length());
				PointsL.Push(Point);
				PointsR.Push(Point);
			}
		}
		else
		{
			PointsR.Push(Points[i]);
			double Extent = CurrDist - Dist2;
			if (Extent > 0 && Extent < Seg.Length())
			{
				FVector2d Point = Seg.PointBetween(Extent / Seg.Length());
				PointsL.Push(Point);
				PointsR.Push(Point);
			}
		}

		CurrDist += Seg.Length();
	}


	OutPoints.Reset();
	OutPoints.Append(Dir > 0 ? PointsR : PointsL);
	return;
}

void GetPointsInRange(const TArray<FVector2d>& Points, const FDoubleRange& Range, TArray<FVector2d>& OutPoints, TArray<double>& OutDistances)
{
	double LineLen = GetLineLen(Points, Points.Num());
	double DistA = Range.HasLowerBound() ? Range.GetLowerBoundValue() : 0.0;
	double DistB = Range.HasUpperBound() ? Range.GetUpperBoundValue() : LineLen;

	int SegAIdx = 0;
	int SegBIdx = Points.Num() - 1;

	bool bClosedLoop = FMath::IsNearlyEqual(DistB, LineLen);
	int NumPoints = Points.Num() + (int)bClosedLoop;

	double CurrDist = 0.0;
	for (int i = 0; i < NumPoints; i++)
	{
		int Idx = i % Points.Num();
		if ((CurrDist > DistA || FMath::IsNearlyEqual(CurrDist, DistA, 1.0)) &&
			(CurrDist < DistB || FMath::IsNearlyEqual(CurrDist, DistB, 1.0)))
		{
			OutPoints.Push(Points[Idx]);
			OutDistances.Push(CurrDist);
		}

		int INext = (Idx + 1) % Points.Num();
		FSegment2d Seg(Points[Idx], Points[INext]);
		CurrDist += Seg.Length();
	}

}

int GetIndexAtDistance(const TArray<FVector2d>& Poly, double Dist)
{
	double Len = 0.0;
	for (int i = 0; i < Poly.Num(); i++)
	{
		int INext = (i + 1) % Poly.Num();
		double SegLen = (Poly[i] - Poly[INext]).Length();
		if (Len + SegLen > Dist)
			return i;
		Len += SegLen;
	}
	return Poly.Num() - 1;
}

double GetDistanceAt(const TArray<FVector2d>& Poly, int Index)
{
	double Dist = 0.0;
	if (Poly.IsValidIndex(Index))
	{
		for (int i = 0; i < Index; i++)
		{
			Dist += (Poly[i] - Poly[NEXT(i, Poly.Num())]).Length();
		}
	}
	return Dist;
}

void GetVectorsAt(const TArray<FVector2d>& Points, int Index, FVector2d* OutVectors)
{
	OutVectors[0] = (Points[PREV(Index, Points.Num())] - Points[Index]).GetSafeNormal();
	OutVectors[1] = (Points[NEXT(Index, Points.Num())] - Points[Index]).GetSafeNormal();
	OutVectors[2] = (OutVectors[0] + OutVectors[1]).GetSafeNormal();
};

bool FindNearestSegmentPoint(const TArray<FVector2d>& Poly, const FVector2d& Point, FSegmentPoint& OutPoint, double Offset = 0.0)
{
	TArray<TTuple<double, FSegmentPoint>> ClosestPoints;
	for (int i = 0; i < Poly.Num(); i++)
	{
		int INext = (i + 1) % Poly.Num();
		FSegment2d Seg(Poly[i], Poly[INext]);

		// Shortened segment
		if (Offset)
		{
			Seg = FSegment2d({
				Seg.StartPoint() + Seg.Direction * Offset,
				Seg.EndPoint() - Seg.Direction * Offset
				});
		}

		FVector2d Nearest = Seg.NearestPoint(Point);
		ClosestPoints.Push({
				FVector2d::Distance(Point, Nearest),
				FSegmentPoint(Nearest, i, Seg.ProjectUnitRange(Nearest))
			});
	}

	ClosestPoints.Sort([](const TTuple<double, FSegmentPoint>& E1, const TTuple<double, FSegmentPoint>& E2) {
		return E1.Get<0>() < E2.Get<0>();
		});
	if (!ClosestPoints.IsEmpty())
	{
		OutPoint = ClosestPoints[0].Get<1>();
		return true;
	}
	return false;
};

bool FindNearestSegmentPoint(const FPolygon2d& Poly, const FVector2d& Point, FSegmentPoint& OutPoint, double Offset = 0.0)
{
	return FindNearestSegmentPoint(Poly.GetVertices(), Point, OutPoint, Offset);
};

FVector2d FindNearestSegmentPoint(const FPolygon2d& Poly, const FVector2d Point)
{
	FVector2d NearestPoint{ FVector2d::ZeroVector };
	double MinDist = INFINITY;
	for (int i = 0; i < Poly.VertexCount(); i++)
	{
		FVector2d SegmentPoint = Poly.Segment(i).NearestPoint(Point);
		double Dist = FVector2d::DistSquared(SegmentPoint, Point);
		if (Dist < MinDist)
		{
			MinDist = Dist;
			NearestPoint = SegmentPoint;
		}
	}
	return NearestPoint;
}

void FindPolySegmentIntersections(const TArray<FVector2d>& Poly, const FSegment2d& Segment, TArray<FSegmentPoint>& Results, double DotThresh = 0.01, double IntervalThresh = 0.1, const TArray<int>* IgnoreSegments = nullptr)
{
	if (Poly.Num() < 2 || Segment.Length() == 0.0)
		return;

	for (int i = 0; i < Poly.Num(); i++)
	{
		if (IgnoreSegments && (*IgnoreSegments).Contains(i))
			continue;

		int INext = (i + 1) % Poly.Num();
		FSegment2d CurrSeg(Poly[i], Poly[INext]);

		FIntrSegment2Segment2d Isec(CurrSeg, Segment);
		Isec.SetDotThreshold(DotThresh);
		Isec.SetIntervalThreshold(IntervalThresh);
		Isec.Compute();
		if (Isec.Result == EIntersectionResult::Intersects)
		{
			FSegmentPoint& Res = Results.AddDefaulted_GetRef();
			Res.Pos = Isec.Point0;
			Res.Extent = CurrSeg.ProjectUnitRange(Res.Pos);
			Res.Segment = i;
		}
	}
}

bool FindFirstPolySegmentIntersection(const TArray<FVector2d>& Poly, const FSegment2d& Segment, FSegmentPoint& Result, double DotThresh = 0.01, double IntervalThresh = 0.1, const TArray<int>* IgnoreSegments = nullptr)
{
	TArray<FSegmentPoint> IsecRes;
	FindPolySegmentIntersections(Poly, Segment, IsecRes, DotThresh, IntervalThresh, IgnoreSegments);
	if (IsecRes.IsEmpty())
		return false;

	// Sort intersection points by distance, get closest point
	IsecRes.Sort([&](const FSegmentPoint& A, const FSegmentPoint& B) {
		return FVector2d::DistSquared(A.Pos, Segment.StartPoint()) < FVector2d::DistSquared(B.Pos, Segment.StartPoint());
		});
	Result = IsecRes[0];
	return true;
}

int RemoveDuplicatePoints(TArray<FVector2d>& Points, double Threshold = 0.01)
{
	int Removed = 0;
	for (int i = 0; i < Points.Num(); i++)
	{
		for (int j = 0; j < Points.Num(); j++)
		{
			if (i != j && Points[i].Equals(Points[j], Threshold))
			{
				Points.RemoveAt(i);
				Removed += 1;
				i -= 1;
				break;
			}
		}
	}
	return Removed;
}

void RemoveRedundantPoints(TArray<FVector2d>& Points, double DotThreshold = 0.01, const TArray<int>* Indices = nullptr)
{
	for (int i = Points.Num() - 1; i >= 0; i--)
	{
		if (Indices && !Indices->Contains(i))
			continue;

		int IPrev = PREV(i, Points.Num());
		int INext = NEXT(i, Points.Num());

		FVector2d Prev = (Points[IPrev] - Points[i]).GetSafeNormal();
		FVector2d Next = (Points[INext] - Points[i]).GetSafeNormal();

		if (1.0 - FMath::Abs(Prev.Dot(Next)) < DotThreshold)
		{
			Points.RemoveAt(i);
		}
	}
}

void RemoveCollinearNeighbours(FPolygon2d& Poly, double DotThresh = 0.01)
{
	// Remove pointing at same direction collinear Neighbours

	for (int i = 0; i < Poly.VertexCount(); i++)
	{
		FVector2d In, Out;
		Poly.NeighbourVectors(i, In, Out, true);

		if (FMath::IsNearlyEqual(In.Dot(Out), 1.0, DotThresh))
		{
			Poly.RemoveVertex(i);
			i -= 1;
		}
	}
}

void AddPointsIfNotExist(TArray<FVector2d>& Polygon, const TArray<FVector2d>& Points, double Threshold = 1.0)
{
	for (int i = 0; i < Points.Num(); i++)
	{
		int Index = Polygon.IndexOfByPredicate([&](const FVector2d& P) {
			return P.Equals(Points[i], Threshold);
			});
		if (Index == -1)
			Polygon.Insert(Points[i], Index);
		else
			Polygon[Index] = Points[i];
	}
}

void CorrectPointsPositions(TArray<FVector2d>& Points, TArray<FVector2d> Correction, double Threshold = 0.1)
{
	for (int i = 0; i < Correction.Num(); i++)
	{
		int Index = Points.IndexOfByPredicate([&](const FVector2d& P) {
			return P.Equals(Points[i], Threshold);
			});
		if (Index != -1)
			Points[Index] = Correction[i];
	}
}

void GetSubPoly(const TArray<FVector2d>& Poly, double BeginDist, double EndDist, TArray<FVector2d>& SubPoly, int Dir = 1)
{
	if (!Poly.Num())
		return;
	Dir = Dir > 0 ? 1 : -1;

	int BeginIdx, EndIdx;
	FVector2d Begin = GetPointAtDist(Poly, BeginDist, &BeginIdx);
	FVector2d End = GetPointAtDist(Poly, EndDist, &EndIdx);

	if (Dir > 0)
	{
		BeginIdx = NEXT(BeginIdx, Poly.Num());
		EndIdx = NEXT(EndIdx, Poly.Num());
	}

	SubPoly.Push(End);
	SubPoly.Push(Begin);
	int Index = BeginIdx;
	int dbgcount = 0;
	while (Index != EndIdx)
	{
		SubPoly.Push(Poly[Index]);
		Index = ITER(Index, Dir, Poly.Num());
		dbgcount += 1;
		check(dbgcount < Poly.Num());
		if (dbgcount >= Poly.Num())
			break;
	}

}

void GetSubPoly(const TArray<FVector2d>& Poly, double Dist[4], TArray<FVector2d>& SubPoly)
{
	if (!Poly.Num())
		return;

	bool bTwoPoints = Dist[0] == -1;

	//Dist[1] = FMath::Min(Dist[1], Dist[3]);

	FVector2d Points[4];
	int Indices[] = { 0, 0, 0, 0 };
	for (int i = 0; i < 4; i++)
	{
		if (Dist[i] != -1.0)
			Points[i] = GetPointAtDist(Poly, Dist[i], &Indices[i]);
	}

	SubPoly.Reset();

	if (bTwoPoints)
	{
		int Index = Indices[2];
		SubPoly.Push(Points[2]);
		while (Index != Indices[3])
		{
			Index = (Index + 1) % Poly.Num();
			SubPoly.Push(Poly[Index]);
		}
		SubPoly.Push(Points[3]);
	}
	else
	{
		int dbgcount = 0;
		SubPoly.Append({ Points[1], Points[0] });
		int Index = Indices[0];
		while (Index != Indices[2])
		{
			Index = (Index + 1) % Poly.Num();
			SubPoly.Push(Poly[Index]);
			check(dbgcount < Poly.Num());
			dbgcount++;
		}

		dbgcount = 0;
		SubPoly.Append({ Points[2], Points[3] });
		Index = Indices[3];
		while (Index != Indices[1])
		{
			Index = (Index + 1) % Poly.Num();
			SubPoly.Push(Poly[Index]);
			check(dbgcount < Poly.Num());
			dbgcount++;
		}
	}

}

bool IsPolySelfIntersect(const FPolygon2d& Poly, double Threshold = 0.1, int* Indices = nullptr)
{
	for (int i = 0; i < Poly.VertexCount(); i++)
	{
		const FSegment2d& A = Poly.Segment(i);

		for (int j = 0; j < Poly.VertexCount(); j++)
		{
			if (i == j)
				continue;
			const FSegment2d& B = Poly.Segment(j);

			FIntrSegment2Segment2d Isec(A, B);
			Isec.Compute();

			if (Isec.Result == EIntersectionResult::Intersects && Isec.Quantity == 1)
			{
				if (FVector2d::Distance(Isec.Point0, A.StartPoint()) < Threshold)
					continue;
				if (FVector2d::Distance(Isec.Point0, A.EndPoint()) < Threshold)
					continue;

				if (Indices)
				{
					Indices[0] = i;
					Indices[1] = j;
				}
				return true;
			}
		}
	}
	return false;
}

bool IsOverlaping(const FSegment2d& SegA, const FSegment2d& SegB, double MinOverlapLen = 1.0, double MaxDist = 0.01, double DotThresh = 0.01, FDoubleRange* Intersection = nullptr)
{
	double MinX = MinOverlapLen;
	double MaxY = MaxDist;
	double Dot = SegA.Direction.Dot(SegB.Direction);
	if (1.0 - abs(Dot) > DotThresh)
		return false;

	FTransform Transform(FV3(SegA.Direction).Rotation(), FV3(SegA.StartPoint()));
	FVector A2 = Transform.InverseTransformPosition(FV3(SegA.EndPoint()));
	FVector B1 = Transform.InverseTransformPosition(FV3(SegB.StartPoint()));
	FVector B2 = Transform.InverseTransformPosition(FV3(SegB.EndPoint()));

	if (abs(B1.Y) > MaxY || abs(B2.Y) > MaxY)
		return false;

	if (B1.X > B2.X)
		Swap(B1, B2);

	FDoubleRange RangeA(0.0, A2.X);
	FDoubleRange RangeB(B1.X, B2.X);
	FDoubleRange Isec = FDoubleRange::Intersection(RangeA, RangeB);
	if (Intersection)
		*Intersection = Isec;
	return Isec.Size<double>() > MinX;
}

void FindOverlappingSegments(const FPolygon2d& A, const FPolygon2d& B, TArray<int>& OutOverlapping, int Result = -1, double MinOverlapLen = 1.0, double MaxDist = 0.01, double DotThresh = 0.01)
{
	OutOverlapping.Reset();

	for (int i = 0; i < A.VertexCount(); i++)
	{
		const FSegment2d& SegA = A.Segment(i);
		for (int j = 0; j < B.VertexCount(); j++)
		{
			const FSegment2d& SegB = B.Segment(j);

			if (IsOverlaping(SegA, SegB, MinOverlapLen, MaxDist, DotThresh))
			{
				if (Result < 0 || Result > 1)
					OutOverlapping.Append({ i, j });
				if (Result == 0)
					OutOverlapping.Add(i);
				if (Result == 1)
					OutOverlapping.Add(j);
			}
		}
	}
}

void FindOverlappingSegments(const FPolygon2d& Poly, const FSegment2d& Seg, TArray<int>& OutOverlapping, double MinOverlapLen = 1.0, double MaxDist = 0.01, double DotThresh = 0.01)
{
	OutOverlapping.Reset();
	for (int i = 0; i < Poly.VertexCount(); i++)
	{
		const FSegment2d& SegA = Poly.Segment(i);
		if (IsOverlaping(SegA, Seg, MinOverlapLen, MaxDist, DotThresh))
		{
			OutOverlapping.Add(i);
		}
	}
}

void FindOverlappingRange(const FPolygon2d& Poly, const FSegment2d& Seg, TArray<FDoubleRange>& OutRanges)
{
	TArray<int> OverlappingSegments;
	FindOverlappingSegments(Poly, Seg, OverlappingSegments, 10, 10, 0.1);

	for (int j = 0; j < OverlappingSegments.Num(); j += 2)
	{
		FSegment2d MHSeg = Poly.Segment(OverlappingSegments[j]);

		double Pos1 = MHSeg.ProjectUnitRange(Seg.StartPoint());
		double Pos2 = MHSeg.ProjectUnitRange(Seg.EndPoint());
		Pos1 *= MHSeg.Length();
		Pos2 *= MHSeg.Length();
		if (Pos1 > Pos2) Swap(Pos1, Pos2);

		double SegDist = GetLineLen(Poly.GetVertices(), OverlappingSegments[j]);
		OutRanges.Push(FDoubleRange(SegDist + Pos1, SegDist + Pos2));

		/*UKismetSystemLibrary::DrawDebugLine(GetWorld(),
			FV3(MHSeg.PointBetween(Pos1 / MHSeg.Length())),
			FV3(MHSeg.PointBetween(Pos2 / MHSeg.Length())), FColor::Red, 10, 40);*/
	}
}

void FindOverlappingRange(const FPolygon2d& PolyA, const FPolygon2d& PolyB, TArray<FDoubleRange>& OutRanges)
{
	TArray<int> OverlappingSegments;
	FindOverlappingSegments(PolyA, PolyB, OverlappingSegments, -1, 10, 10, 0.1);

	for (int j = 0; j < OverlappingSegments.Num(); j += 2)
	{
		int SegAIdx = OverlappingSegments[j];
		int SegBIdx = OverlappingSegments[j + 1];
		FSegment2d SegA = PolyA.Segment(SegAIdx);
		FSegment2d SegB = PolyB.Segment(SegBIdx);

		double Pos1 = SegA.ProjectUnitRange(SegB.StartPoint());
		double Pos2 = SegA.ProjectUnitRange(SegB.EndPoint());
		Pos1 *= SegA.Length();
		Pos2 *= SegA.Length();
		if (Pos1 > Pos2) Swap(Pos1, Pos2);

		double SegDist = GetLineLen(PolyA.GetVertices(), OverlappingSegments[j]);
		OutRanges.Push(FDoubleRange(SegDist + Pos1, SegDist + Pos2));

		/*UKismetSystemLibrary::DrawDebugLine(GetWorld(),
			FV3(MHSeg.PointBetween(Pos1 / MHSeg.Length())),
			FV3(MHSeg.PointBetween(Pos2 / MHSeg.Length())), FColor::Red, 10, 40);*/
	}

}

void FindRangeOverlapping(const FRegion* Region, const TArray<FRegion*>& Neighbours, TArray<FDoubleRange>& OutRange)
{
	const TArray<FVector2d>& Points = Region->Poly.GetVertices();
	for (int i = 0; i < Neighbours.Num(); i++)
	{
		TArray<FDoubleRange> Range;
		FRegion* Neighbour = Neighbours[i];
		FindOverlappingRange(Region->Poly, Neighbour->Poly, Range);
		OutRange.Append(Range);

		/*for (FDoubleRange& R : Range)
		{
			FVector2d P1 = GetPointAtDist(Points, R.GetLowerBoundValue());
			FVector2d P2 = GetPointAtDist(Points, R.GetUpperBoundValue());
		}*/
	}
}

bool NearlyAdjoins(const FDoubleRange& R1, const FDoubleRange& R2, double Thresh = 0.1)
{
	if (!(R1.HasLowerBound() && R1.HasUpperBound() && R2.HasLowerBound() && R2.HasUpperBound()))
		return false;

	double R1V[] = { R1.GetLowerBoundValue(), R1.GetUpperBoundValue() };
	double R2V[] = { R2.GetLowerBoundValue(), R2.GetUpperBoundValue() };

	return FMath::IsNearlyEqual(R1V[1], R2V[0], Thresh) || FMath::IsNearlyEqual(R2V[1], R1V[0], Thresh);
}

void RangesUnion(TArray<FDoubleRange>& Ranges)
{
	for (int i = 0; i < Ranges.Num(); i++)
	{
		for (int j = 0; j < Ranges.Num(); j++)
		{
			if (Ranges[j] == Ranges[i])
				continue;

			if (Ranges[i].Overlaps(Ranges[j]))
			{
				Ranges[i] = FDoubleRange::Union(Ranges[i], Ranges[j])[0];
				Ranges.RemoveAt(j);
				i -= 1;
				break;
			}
		}
	}
}

void RangesDiff(const TArray<FDoubleRange>& RangesNeg, TArray<FDoubleRange>& RangesPos)
{
	for (int i = 0; i < RangesNeg.Num(); i++)
	{
		for (int j = 0; j < RangesPos.Num(); j++)
		{
			if (RangesNeg[i].Overlaps(RangesPos[j]))
			{
				TArray<FDoubleRange> Diff = FDoubleRange::Difference(RangesPos[j], RangesNeg[i]);
				RangesPos.RemoveAt(j);
				//RangesPos.Append(Diff);
				RangesPos.Insert(Diff, j);
			}
		}
	}
}

void RangesDiff(TArray<FDoubleRange>& RangesPos, TArray<int32>& RangesTypes, const TArray<FDoubleRange>& RangesNeg)
{
	for (int i = 0; i < RangesNeg.Num(); i++)
	{
		for (int j = 0; j < RangesPos.Num(); j++)
		{
			const FDoubleRange& RangeNeg = RangesNeg[i];
			FDoubleRange& RangePos = RangesPos[j];
			int32 RangePosType = RangesTypes[j];

			if (RangeNeg.Overlaps(RangePos))
			{
				TArray<FDoubleRange> Diff = FDoubleRange::Difference(RangePos, RangeNeg);
				RangesPos.RemoveAt(j);
				RangesTypes.RemoveAt(j);
				for (int k = 0; k < Diff.Num(); k++)
				{
					if (!Diff[k].IsEmpty())
					{
						RangesPos.Insert(Diff[k], j);
						RangesTypes.Insert(RangePosType, j);
					}
				}
			}
		}
	}
};

void RangesJoin(TArray<FDoubleRange>& Ranges, TArray<int32>* RangesTypes = nullptr, double Thresh = 0.1)
{
	for (int i = 0; i < Ranges.Num(); i++)
	{
		for (int j = 0; j < Ranges.Num(); j++)
		{
			if (&Ranges[j] == &Ranges[i])
				continue;

			if (RangesTypes && (*RangesTypes)[i] != (*RangesTypes)[j])
				continue;

			FDoubleRange& RangeA = Ranges[i];
			FDoubleRange& RangeB = Ranges[j];

			if (RangeA.Overlaps(RangeB) || NearlyAdjoins(RangeA, RangeB, Thresh))
			{
				double A[]{ RangeA.GetLowerBoundValue(), RangeA.GetUpperBoundValue() };
				double B[]{ RangeB.GetLowerBoundValue(), RangeB.GetUpperBoundValue() };

				if (A[0] > A[1]) Swap(A[0], A[1]);
				if (B[0] > B[1]) Swap(B[0], B[1]);

				if (FMath::IsNearlyEqual(B[1], A[0], Thresh))
					RangeA = FDoubleRange(B[0], A[1]);

				if (FMath::IsNearlyEqual(A[1], B[0], Thresh))
					RangeA = FDoubleRange(A[0], B[1]);

				Ranges.RemoveAt(j);
				if (RangesTypes)
					RangesTypes->RemoveAt(j);
				i -= 1;
				break;
			}
		}
	}
}

void GetMeshBounds(const TArray<UDynamicMesh*>& Meshes, TArray<FVector>& OutBounds)
{
	OutBounds.Reset(Meshes.Num());
	for (int i = 0; i < Meshes.Num(); i++)
	{
		OutBounds.Push(UGeometryScriptLibrary_MeshQueryFunctions::GetMeshBoundingBox(Meshes[i]).GetSize());
	}
}

double GetBestFitScale(const TArray<double>& Values, double Length)
{
	double Sum = 0.0;
	for (double Size : Values)
		Sum += Size;

	double Remainder = FMath::Fmod(Length, Sum);
	double Curr = 0.0;
	double MinDiff = INFINITY;
	double Closest = 0.0;

	for (int i = 0; i < Values.Num() + 1; i++)
	{
		double Diff = FMath::Abs(Remainder - Curr);
		if (Diff < MinDiff)
		{
			MinDiff = Diff;
			Closest = Curr;
		}
		Curr += Values[FMath::Min(i, Values.Num() - 1)];
	}

	double Diff = Remainder - Closest;
	double Scale = Length / (Length - Diff);
	return Scale;
}

double GetBestFitScale(const TArray<FVector>& Values, double Length, int Axis)
{
	double Sum = 0.0;
	for (const FVector& Size : Values)
		Sum += Size[Axis];

	double Remainder = FMath::Fmod(Length, Sum);
	double Curr = 0.0;
	double MinDiff = INFINITY;
	double Closest = 0.0;

	for (int i = 0; i < Values.Num() + 1; i++)
	{
		double Diff = FMath::Abs(Remainder - Curr);
		if (Diff < MinDiff)
		{
			MinDiff = Diff;
			Closest = Curr;
		}
		Curr += Values[FMath::Min(i, Values.Num() - 1)][Axis];
	}

	double Diff = Remainder - Closest;
	double Scale = Length / (Length - Diff);
	return Scale;
}

void GetOverlappingMeshModulesRanges(const FRegion* Reg1, const FRegion* Reg2, TArray<EMeshModuleType>& ModulesTypes, TArray<FDoubleRange>& ModulesRanges, float Threshold = 1.0)
{
	if (Reg2->MeshModulesRanges.IsEmpty())
		return;

	const TArray<FVector2d>& Reg1Points = Reg1->Poly.GetVertices();
	const TArray<FVector2d>& Reg2Points = Reg2->Poly.GetVertices();

	TArray<int> Segments;
	Reg1->FindAdjacentSegments(Reg2, Segments);

	for (int i = 0; i < Segments.Num(); i += 2)
	{
		int Reg1SegIdx = Segments[i];
		int Reg2SegIdx = Segments[i + 1];

		for (int j = 0; j < Reg2->MeshModulesRanges.Num(); j++)
		{
			const EMeshModuleType ModuleType = Reg2->MeshModulesTypes[j];
			const FDoubleRange& ModuleRange = Reg2->MeshModulesRanges[j];

			if (!ModuleRange.HasLowerBound() || !ModuleRange.HasUpperBound())
				continue;

			int Reg2SegAIdx = -1;
			int Reg2SegBIdx = -1;
			FVector2d A = GetPointAtDist(Reg2Points, ModuleRange.GetLowerBoundValue(), &Reg2SegAIdx);
			FVector2d B = GetPointAtDist(Reg2Points, ModuleRange.GetUpperBoundValue(), &Reg2SegBIdx);

			if (Reg2SegAIdx == Reg2SegIdx || Reg2SegBIdx == Reg2SegIdx)
			{
				FSegment2d RegSegment = Reg1->Poly.Segment(Reg1SegIdx);
				double Reg1SegDist = GetLineLen(Reg1Points, Reg1SegIdx);

				double ADist = Reg1SegDist + RegSegment.ProjectUnitRange(A) * RegSegment.Length();
				double BDist = Reg1SegDist + RegSegment.ProjectUnitRange(B) * RegSegment.Length();

				if (BDist < ADist)
					Swap(ADist, BDist);

				FDoubleRange RegModuleRange(ADist, BDist);

				double Range1Len = ModuleRange.Size<double>();
				double Range2Len = RegModuleRange.Size<double>();

				double Diff = Range2Len / Range1Len;

				if (FMath::IsNearlyEqual(Diff, 1.0, 1e-3) || Diff > Threshold)
				{
					ModulesRanges.Push(RegModuleRange);
					ModulesTypes.Push(ModuleType);
				}
			}
		}
	}
};

inline FDoubleRange RangeNormalized(const TArray<FVector2d>& Points, const FDoubleRange& Range)
{
	return FDoubleRange(
		Range.HasLowerBound() ? Range.GetLowerBoundValue() : 0.0,
		Range.HasUpperBound() ? Range.GetUpperBoundValue() : GetLineLen(Points, Points.Num())
	);
}

double ProjectDistance(double Distance, const FPolygon2d& From, const FPolygon2d& To, int* Segment = nullptr, double* Extent = nullptr, double* PointSegDist = nullptr)
{
	FVector2d PointFrom = GetPointAtDist(From.GetVertices(), Distance);

	int SegToIdx = -1;
	double SegToParam = 0.0;
	double PointDistSq = To.DistanceSquared(PointFrom, SegToIdx, SegToParam);
	FSegment2d Seg = To.Segment(SegToIdx);
	double Dist = GetLineLen(To, SegToIdx);

	if (Segment) *Segment = SegToIdx;
	if (Extent) *Extent = SegToParam;
	if (PointSegDist) *PointSegDist = FMath::Sqrt(PointDistSq);
	return Dist + (SegToParam + Seg.Extent);
}

FDoubleRange ProjectRange(const FDoubleRange& Range, const FPolygon2d& From, const FPolygon2d& To, double DistThresh = 1.0)
{
	FDoubleRange RangeProjected;

	if (Range.HasLowerBound())
	{
		double PointDist = INFINITY;
		double RangeDist = ProjectDistance(Range.GetLowerBoundValue(), From, To, 0, 0, &PointDist);
		if (FMath::IsNearlyZero(PointDist, DistThresh))
			RangeProjected.SetLowerBound(FDoubleRangeBound(RangeDist));
	}
	if (Range.HasUpperBound())
	{
		double PointDist = INFINITY;
		double RangeDist = ProjectDistance(Range.GetUpperBoundValue(), From, To, 0, 0, &PointDist);
		if (FMath::IsNearlyZero(PointDist, DistThresh))
			RangeProjected.SetUpperBound(FDoubleRangeBound(RangeDist));
	}
	return RangeProjected;
}

///////////////////////////////////////////////////////////////////////////////////////////////////////

void FRegion::FindAdjacentSegments(const FSegment2d& Segment, TArray<int>& OutAdjacent, double MinOverlapLen, double MaxDist, double DotThresh) const
{
	OutAdjacent.Reset();
	for (int i = 0; i < Poly.VertexCount(); i++)
	{
		const FSegment2d& SegA = Poly.Segment(i);
		if (IsOverlaping(SegA, Segment, MinOverlapLen, MaxDist, DotThresh))
		{
			OutAdjacent.Add(i);
		}
	}
}

void FRegion::FindAdjacentSegments(const FRegion* Other, TArray<int>& OutAdjacent, int Result, double MinOverlapLen, double MaxDist, double DotThresh) const
{
	const FRegion* A = this;
	const FRegion* B = Other;

	OutAdjacent.Reset();

	for (int i = 0; i < Poly.VertexCount(); i++)
	{
		const FSegment2d& SegA = A->Poly.Segment(i);
		for (int j = 0; j < B->Poly.VertexCount(); j++)
		{
			const FSegment2d& SegB = B->Poly.Segment(j);

			if (IsOverlaping(SegA, SegB, MinOverlapLen, MaxDist, DotThresh))
			{
				if (Result < 0 || Result > 1)
					OutAdjacent.Append({ i, j });
				if (Result == 0)
					OutAdjacent.Add(i);
				if (Result == 1)
					OutAdjacent.Add(j);
			}
		}
	} 
}

bool FRegion::MergeAdjacent(const FRegion* Other, TArray<FVector2d>& OutPoints, TArray<FRegion*>& OutNeighbours, double MinOverlapLen, double MaxDist, double DotThresh) const
{
	const FRegion* A = this;
	const FRegion* B = Other;

	const TArray<FVector2d>& PointsA = A->Poly.GetVertices();
	const TArray<FVector2d>& PointsB = B->Poly.GetVertices();

	TArray<int> Adjacent;
	FindAdjacentSegments(B, Adjacent, MinOverlapLen, MaxDist, DotThresh);
	if (Adjacent.IsEmpty())
	{
		UE_LOG(LogTemp, Warning, TEXT("Merge failed. No adjacent segments"))
			return false;
	}

	TArray<int> AdjA, AdjB;
	for (int i = 0; i < Adjacent.Num(); i += 2)
	{
		AdjA.Push(Adjacent[i]);
		AdjB.Push(Adjacent[i + 1]);
	}

	int A0 = NEXT(AdjA.Last(), PointsA.Num());
	int B1 = NEXT(AdjB.Last(), PointsB.Num());

	for (int i = 0; i < PointsA.Num() - AdjA.Num(); i++)
	{
		int Index = (A0 + i) % PointsA.Num();
		OutPoints.Push(PointsA[Index]);
	}
	for (int i = 0; i < PointsB.Num() - AdjB.Num(); i++)
	{
		int Index = (B1 + i) % PointsB.Num();
		OutPoints.Push(PointsB[Index]);
	}
	return true;
}

void FRegion::FindOverlappingRanges(const FDoubleRange& Range, const FRegion* Region, TArray<TTuple<FDoubleRange, FDoubleRange>>& OutRanges)
{
	const double MinOverlapLen = 10.0;
	const double MaxOverlapDist = 10.0;
	const double DotThresh = 0.1;

	TArray<FVector2d> RangePoints;
	TArray<double> Distances;
	GetPointsInRange(Poly.GetVertices(), Range, RangePoints, Distances);

	for (int i = 0; i < RangePoints.Num(); i++)
	{
		int INext = (i + 1) % RangePoints.Num();
		FSegment2d SegA(RangePoints[i], RangePoints[INext]);

		for (int k = 0; k < Region->Poly.VertexCount(); k++)
		{
			FSegment2d SegB = Region->Poly.Segment(k);
			FDoubleRange Intersection;
			if (IsOverlaping(SegA, SegB, MinOverlapLen, MaxOverlapDist, DotThresh, &Intersection))
			{
				double SegADist = Distances[i];
				double SegBDist = GetLineLen(Region->Poly, k);

				double Isec[]
				{
					Intersection.GetLowerBoundValue(),
					Intersection.GetUpperBoundValue()
				};
				FDoubleRange RangeA(SegADist + Isec[0], SegADist + Isec[1]);

				//NeighbourRanges.Push({ const_cast<FRegion*>(Region), RangeA });

				FVector2d IsecP[]
				{
					SegA.PointAt(Isec[0] - SegA.Length() * 0.5),
					SegA.PointAt(Isec[1] - SegA.Length() * 0.5)
				};

				double SegBA = SegB.Project(IsecP[0]);
				double SegBB = SegB.Project(IsecP[1]);
				if (SegBA > SegBB) Swap(SegBA, SegBB);
				SegBA += SegBDist + SegB.Length() * 0.5;
				SegBB += SegBDist + SegB.Length() * 0.5;

				FDoubleRange RangeB(SegBA, SegBB);
				OutRanges.Push({ RangeA, RangeB });

			}
		}

	}

}

void FRegion::FindNeighboursRanges(TArray<FRegion*>* NeighbourRegions)
{
	NeighboursRanges.Empty();

	const double MinOverlapLen = 10.0;
	const double MaxOverlapDist = 10.0;
	const double DotThresh = 0.1;
	FDoubleRange RangeAll(0.0, Poly.Perimeter());

	// Collect Neighbour-regions candidates
	TArray<FRegion*> Regions;
	if (NeighbourRegions)
	{
		Regions.Append(*NeighbourRegions);
	}
	else
	{
		Regions.Append(Parent->SubRegions);
		for (FRegion* Region : Parent->SubRegions)
		{
			if (Region != this)
				Region->GetAllSubRegions(Regions);
		}

		//FRegion* ParentReg = Parent;
		//while (ParentReg)
		//{
		//	Regions.Push(ParentReg);
		//	// Append "Building" region's Neighbours - regions outside the building 
		//	if (!ParentReg->Parent)
		//	{
		//		for (int i = 0; i < ParentReg->NeighboursRanges.Num(); i++)
		//		{
		//			Regions.Push(ParentReg->NeighboursRanges[i].Get<0>());
		//		}
		//	}
		//	ParentReg = ParentReg->Parent;
		//}
	}

	Regions.Remove(this);
	if (Regions.IsEmpty())
		return;

	// Find overlapping ranges	
	for (FRegion* Region : Regions)
	{
		TArray<TTuple<FDoubleRange, FDoubleRange>> Ranges;
		FindOverlappingRanges(RangeAll, Region, Ranges);
		for (const auto& RangesPair : Ranges)
		{
			FDoubleRange Range = RangesPair.Get<0>();
			NeighboursRanges.Push({Region, Range});
		}
	}
	
}

int FRegion::GetDepth() const
{
	int Depth = 0;
	FRegion* Next = Parent;
	while (Next)
	{
		Depth += 1;
		Next = Next->Parent;
	}
	return Depth;
}

double FRegion::GetWallsLen(const TArray<ERegionType>& WallTypes)
{
	double Len = 0.0;
	for (auto& RP : NeighboursRanges)
	{
		const FRegion* Neighbour = RP.Get<0>();
		if (WallTypes.Contains(Neighbour->Type))
		{
			Len += RP.Get<1>().Size<double>();
		}
	}
	return Len;
}

void GetNeighbourRangesProjected()
{
	//double RangeDist = Ranges[j].GetLowerBoundValue() + RangeLen * 0.5;
	//FDoubleRange DoorRange(RangeDist - MeshSize.X * 0.5, RangeDist + MeshSize.X * 0.5);
	//Region->MeshModulesRanges.Push(DoorRange);
	//Region->MeshModulesTypes.Push(EMeshModuleType::Door);

	//// Project range to the Neighbour polygon
	//const TArray<FVector2d>& RegionPoints = Region->Poly.GetVertices();
	//const TArray<FVector2d>& NeighbourPoints = Neighbour->Poly.GetVertices();
	//FVector2d RangePoint = GetPointAtDist(RegionPoints, RangeDist);
	//FSegmentPoint NeighbourSegPoint;
	//FindNearestSegmentPoint(NeighbourPoints, RangePoint, NeighbourSegPoint);

	//double NeighbourSegDist = GetDistanceAt(NeighbourPoints, NeighbourSegPoint.Segment);
	//FSegment2d NeighbourSeg = Neighbour->Poly.Segment(NeighbourSegPoint.Segment);

	//double NeighbourRangeDist = NeighbourSegDist + NeighbourSeg.Length() * NeighbourSegPoint.Extent;
	//double NeighbourRangeBegin = NeighbourRangeDist - MeshSize.X * 0.5;
	//double NeighbourRangeEnd = NeighbourRangeDist + MeshSize.X * 0.5;


	//if (NeighbourRangeBegin < 0.0) NeighbourRangeBegin = Neighbour->Poly.Perimeter() - NeighbourRangeBegin;
	//NeighbourRangeEnd = FMath::Fmod(NeighbourRangeEnd, Neighbour->Poly.Perimeter());
	//FDoubleRange NeighbourDoorRange(NeighbourRangeBegin, NeighbourRangeEnd);
	//Neighbour->MeshModulesRanges.Push(NeighbourDoorRange);
	//Neighbour->MeshModulesTypes.Push(EMeshModuleType::Door);
}


///////////////////////////////////////////////////////////////////////////////////////////////////////


AModularBuilding::AModularBuilding(const FObjectInitializer& ObjectInitializer) : Super(ObjectInitializer)
{
	if (MeshModuleSets.IsEmpty())
	{

		UStaticMesh* FloorMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Sample_CityKit/CityBLDSampleContent/Meshes/Modular/Buildings/Floor_400x400.Floor_400x400"));
		UStaticMesh* WallsMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Sample_CityKit/CityBLDSampleContent/Meshes/Modular/Buildings/Wall_400x400.Wall_400x400"));
		UStaticMesh* WindowMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Sample_CityKit/CityBLDSampleContent/Meshes/Modular/Buildings/Wall_Window_400x400.Wall_Window_400x400"));
		UStaticMesh* DoorMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Sample_CityKit/CityBLDSampleContent/Meshes/Modular/Buildings/Wall_Door_400x400.Wall_Door_400x400"));

		// TODO: use bitmask 
		TArray<ERegionType> OutdoorAppearance{ ERegionType::Building,  ERegionType::Backyard, ERegionType::Street };

		MeshModuleSets.Append(
			{
				FMeshModulesSet({"Building Wall", true, { WallsMesh }, EMeshModuleType::Wall, {ERegionType::Building }, OutdoorAppearance }),
				FMeshModulesSet({"Building Window", true, { WindowMesh }, EMeshModuleType::Window, {ERegionType::Building }, OutdoorAppearance }),

				FMeshModulesSet(
				{
					"Wall",
					true,
					{ WallsMesh },
					EMeshModuleType::Wall,
					{
						ERegionType::Entrance,
						ERegionType::Hall,
						ERegionType::SubRegion,
						ERegionType::Stairs,
						ERegionType::Elevator
					},
					{},
					EPlacementSide::Inside,
					EModulePlacementMethod::Repeat,
					EModulePlacementMode::Overall
				}),

				FMeshModulesSet(
				{
					"Window",
					true,
					{
						WindowMesh,
						WallsMesh
					},
					EMeshModuleType::Window,
					{
						ERegionType::SubRegion
					},
					{
						ERegionType::Street,
						ERegionType::Backyard
					},
					EPlacementSide::Inside,
					EModulePlacementMethod::Repeat,
					EModulePlacementMode::PerWall,
					FVector2f(1, 2)
				}),

				FMeshModulesSet(
				{
					"Door",
					true,
					{ DoorMesh, WallsMesh },
					EMeshModuleType::Door,
					{
						ERegionType::Hall,
						ERegionType::SubRegion
					},
					{
						ERegionType::Hall,
						ERegionType::SubRegion
					},
					EPlacementSide::Inside,
					EModulePlacementMethod::Repeat,
					EModulePlacementMode::PerWall,
					FVector2f(1, 2)
				}),

				FMeshModulesSet(
				{
					"Stairs Door",
					true,
					{ DoorMesh, WallsMesh },
					EMeshModuleType::Door,
					{
						ERegionType::Hall,
						ERegionType::Stairs
					},
					{
						ERegionType::Hall,
						ERegionType::Stairs
					},
					EPlacementSide::Inside,
					EModulePlacementMethod::Repeat,
					EModulePlacementMode::PerWall,
					FVector2f(1, 2)
				}),

				FMeshModulesSet(
				{
					"Elevator Door",
					true,
					{ DoorMesh, WallsMesh },
					EMeshModuleType::Door,
					{
						ERegionType::Hall,
						ERegionType::Elevator
					},
					{
						ERegionType::Hall,
						ERegionType::Elevator
					},
					EPlacementSide::Inside,
					EModulePlacementMethod::Repeat,
					EModulePlacementMode::PerWall,
					FVector2f(1, 2)
				}),

				FMeshModulesSet(
				{
					"Entrance Door",
					true,
					{ DoorMesh, WallsMesh },
					EMeshModuleType::Door,
					{
						ERegionType::Entrance
					},
					{
						ERegionType::Hall,
						ERegionType::Street,
						ERegionType::Backyard,
						ERegionType::Building
					},
					EPlacementSide::Inside,
					EModulePlacementMethod::Repeat,
					EModulePlacementMode::PerWall,
					FVector2f(1, 2)
				}),

				FMeshModulesSet({"Floor", true, { FloorMesh }, EMeshModuleType::Floor })
			});
	}

	if (StairwaysDimensions.IsEmpty()) StairwaysDimensions.Append({ {200, 400, 0} });
	if (ElevatorsDimensions.IsEmpty()) ElevatorsDimensions.Append({ {200, 200, 0} });

	if (IgnoreRegionsTypes.IsEmpty())
	{
		IgnoreRegionsTypes.Append({
			ERegionType::None,
			ERegionType::Building,
			ERegionType::Region,
			ERegionType::Street,
			ERegionType::Backyard,
			ERegionType::Level		
			});
	}

	DoorsPlacementParameters = {
		{ "Hall Entrance", ERegionType::Hall, ERegionType::Entrance, 1, 1},
		{ "Hall SubRegion", ERegionType::Hall, ERegionType::SubRegion, 1, 1},
		{ "Hall Stairs", ERegionType::Hall, ERegionType::Stairs, 1, 1},
		{ "Hall Elevator", ERegionType::Hall, ERegionType::Elevator, 1, 1},
		{ "Entrance Street", ERegionType::Entrance, ERegionType::Street, 1, 1},		
		{ "Entrance Backyard", ERegionType::Entrance, ERegionType::Backyard, 1, 1}
	};

}

void AModularBuilding::OnTotalRebuild_Implementation()
{
	Super::OnTotalRebuild_Implementation();
	GeometryTest();

	UE_LOG(LogTemp, Warning, TEXT("OnTatalRebuild"));
}

#if WITH_EDITOR

void AModularBuilding::PostEditChangeChainProperty(FPropertyChangedChainEvent& PropertyChangedEvent)
{
	Super::PostEditChangeChainProperty(PropertyChangedEvent);
	
	auto* HeadNode = PropertyChangedEvent.PropertyChain.GetHead();
	if (!HeadNode)
		return;	
	FProperty* Property = HeadNode->GetValue();
	if (!Property)
		return;
	FString HeadPropName = Property->GetName();
	FName PropName = PropertyChangedEvent.GetPropertyName();

	if (HeadPropName.Equals("MeshModuleSets") && PropName.IsEqual("Meshes"))
	{
		InitializeMeshModules();
	}

	if (HeadPropName.Equals("DoorsPlacementParameters"))
	{			
		int Idx = PropertyChangedEvent.GetArrayIndex(HeadPropName);
			
		if (DoorsPlacementParameters.IsValidIndex(Idx))
		{
			UEnum* TypeEnum = FindObject<UEnum>(nullptr, TEXT("/Script/CityBuilderRuntime.ERegionType"), true);				

			FDoorsPlacementParameters& Params = DoorsPlacementParameters[Idx];
			FString RegionTypeName = TypeEnum->GetNameStringByIndex((int)Params.Region);
			FString NeighbourTypeName = TypeEnum->GetNameStringByIndex((int)Params.Neighbour);
			RegionTypeName.Append(" ");
			RegionTypeName.Append(NeighbourTypeName);
			DoorsPlacementParameters[Idx].Name = RegionTypeName;
		}			
	}
		
	
}

void AModularBuilding::PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent)
{
	Super::PostEditChangeProperty(PropertyChangedEvent);

	TGuardValue<bool> AutoRestore(GAllowActorScriptExecutionInEditor, true);

	FName PropName = PropertyChangedEvent.GetPropertyName();
	if (PropName.IsEqual("ActiveLevel") || PropName.IsEqual("ActiveRegion"))
	{
		//DrawRegionsByType({}, true, ActiveLevel, ActiveRegion);
	}
	if (PropName.IsEqual("DbgDepth"))
	{
		DebugDrawRanges();
	}

	if (PropName.IsEqual("Segment"))
	{
		DrawRegionsByType({}, true, ActiveLevel, ActiveRegion);

		TArray<FRegion*> Regions;
		FindRegions(ActiveLevel, ActiveRegion, Regions);

		if (!Regions.IsEmpty())
		{
			FRegion* Reg = Regions[0];

			double Z = 0.0;
			FRegion* Level = Reg;
			while (Level && Level->Type != ERegionType::Level)
				Level = Level->Parent;
			if (Level)
			{
				int LevelIdx = Building->SubRegions.IndexOfByKey(Level);
				if (LevelsZ.IsValidIndex(LevelIdx))
					Z = LevelsZ[LevelIdx] + 10.0;
			}

			if (Reg && Segment > -1 && Segment < Reg->Poly.VertexCount())
			{
				FSegment2d Seg = Reg->Poly.Segment(Segment);
				UKismetSystemLibrary::DrawDebugLine(GetWorldObject(), FVector(Seg.StartPoint(), Z), FVector(Seg.EndPoint(), Z), FColor::Red, 1000, 30);
			}
		}

	}

}
#endif

inline FRegion* AModularBuilding::FindRegion(FName Name)
{
	TArray<FRegion*> Regions;
	Building->GetAllSubRegions(Regions);

	FRegion** Reg = Regions.FindByPredicate([Name](FRegion* Region) { return Region->Name.IsEqual(Name); });
	return Reg ? *Reg : nullptr;
}

void AModularBuilding::FindRegions(int LevelIdx, int RegionIdx, TArray<FRegion*>& Regions)
{
	if (!Building->SubRegions.IsValidIndex(LevelIdx))
		return;
	FRegion* Level = Building->SubRegions[LevelIdx];
	Regions.Push(Level);
	Level->GetAllSubRegions(Regions);
	if (Regions.IsValidIndex(RegionIdx))
		Regions = { Regions[RegionIdx] };
};

void AModularBuilding::FindEntrancePaths(const FRegion* Outer, const FRegion* Inner, const TArray<FVector2d>& EntrancePoints, TArray<FEntrance>& OutEntrancePaths)
{
	double HalfEntranceWidth = EntranceWidth * 0.5;

	for (const FVector2d& EntrancePos : EntrancePoints)
	{
		// Check if segment points are far enough from corners
		auto GetExtent = [&](FSegment2d& Seg, FSegmentPoint& SegPoint) {
			double MinE = HalfEntranceWidth / Seg.Length();
			double E = SegPoint.Extent;
			if (E < MinE) E = MinE;
			if (1.0 - E < MinE) E = 1.0 - MinE;
			if (E < MinE) E = 0.5;
			return E;
			};

		// Make transform for outer point, segment direction (cw) - right 
		FSegmentPoint OuterSegPoint;
		FindNearestSegmentPoint(Outer->Poly, EntrancePos, OuterSegPoint, HalfEntranceWidth);
		FSegment2d OutSeg = Outer->Poly.Segment(OuterSegPoint.Segment);
		OuterSegPoint.Extent = GetExtent(OutSeg, OuterSegPoint);
		OuterSegPoint.Pos = OutSeg.PointBetween(OuterSegPoint.Extent);

		// Clamp direction between Neighbour segments to 
		// prevent entrance going out of the Outer
		FVector2d OutDir = OutSeg.Direction.GetRotated(90);
		const TArray<FVector2d>& OuterPoints = Outer->Poly.GetVertices();
		int INext = NEXT(OuterSegPoint.Segment, Outer->Poly.VertexCount());

		FVector2d Prev, Next, Temp;
		Outer->Poly.NeighbourVectors(OuterSegPoint.Segment, Prev, Temp, true);
		Outer->Poly.NeighbourVectors(INext, Temp, Next, true);

		if (OuterSegPoint.Extent < 0.5 && OutDir.Dot(Prev) > 0.0 && OutSeg.Direction.Dot(Prev) > 0.0)
		{
			OutDir = FMath::Lerp(Prev, OutDir, OuterSegPoint.Extent / 0.5);
		}
		if (OuterSegPoint.Extent > 0.5 && OutDir.Dot(Next) > 0.0 && OutSeg.Direction.Dot(Next) < 0.0)
		{
			OutDir = FMath::Lerp(OutDir, Next, (OuterSegPoint.Extent - 0.5) / 0.5);
		}
		OutDir.Normalize();

		FTransform OuterEntTransform(
			FRotationMatrix::MakeFromXZ(FV3(OutDir), FVector::UpVector).ToQuat(),
			FV3(OuterSegPoint.Pos)
		);

		// Make a step into the Outer, find closest inner point to it
		FVector2d OuterEntStepPoint(OuterEntTransform.TransformPosition(FVector(HalfEntranceWidth, 0, 0)));
		// TODO check if this point is inside the Outer or intersects with walls ?

		// Make transform for inner point, segment direction (cw) - right 
		FSegmentPoint InnerSegPoint;
		FindNearestSegmentPoint(Inner->Poly, OuterEntStepPoint, InnerSegPoint, 0.0);
		FSegment2d InSeg = Inner->Poly.Segment(InnerSegPoint.Segment);
		InnerSegPoint.Extent = GetExtent(InSeg, InnerSegPoint);
		InnerSegPoint.Pos = InSeg.PointBetween(InnerSegPoint.Extent);

		FVector2d InDir = InSeg.Direction.GetRotated(-90);
		FTransform InnerEntTransform(
			FRotationMatrix::MakeFromXZ(FV3(InDir), FVector::UpVector).ToQuat(),
			FV3(InnerSegPoint.Pos)
		);

		auto IsValidPoint = [&](FVector2d& Point) {
			return Outer->Poly.Contains(Point) && !Inner->Poly.Contains(Point);
			};

		// Check entrance's directions


		//UKismetSystemLibrary::DrawDebugLine(GetWorld(), FV3(InnerSegPoint.Pos), FV3(InnerSegPoint.Pos) + FV3(InDir) * 300, FColor::Green, 10, 20);
		//UKismetSystemLibrary::DrawDebugLine(GetWorld(), FV3(OuterSegPoint.Pos), FV3(OuterSegPoint.Pos) + FV3(OutDir) * 300, FColor::Red, 10, 20);


		//double dot = OutDir.Dot(InDir);
		bool bFacingOneOther = FMath::IsNearlyEqual(OutDir.Dot(InDir), -1.0, 0.05);
		bool bCollinear = FMath::IsNearlyZero(InnerEntTransform.InverseTransformPosition(FV3(OuterEntStepPoint)).Y, 10.0);

		// Build entrance path
		// First Point
		FEntrance Entrance{ InnerSegPoint, OuterSegPoint };
		Entrance.Path.Push(OuterSegPoint.Pos);

		// Check if Otuer and Inner Entrance direction vectors intersects
		// If so, add intersection as a middle turn-point, 
		// otherwise make 2 middle turn-points		
		FLine2d OutLn(OuterSegPoint.Pos, OutDir);
		FLine2d InLn(InnerSegPoint.Pos, InDir);
		TIntrLine2Line2<double> Isec(OutLn, InLn);
		Isec.Compute();

		// Straight path(no turns) or
		// One turn or
		// Two turns
		if (bFacingOneOther && bCollinear)
		{
			//pass
		}
		else if (Isec.Result == EIntersectionResult::Intersects && IsValidPoint(Isec.Point))
		{
			Entrance.Path.Push(Isec.Point);
		}
		else
		{
			// Middle Points
			FVector InnerEntrancePos = OuterEntTransform.InverseTransformPosition(FV3(InnerSegPoint.Pos));
			FVector OuterEntrancePos = InnerEntTransform.InverseTransformPosition(FV3(OuterSegPoint.Pos));

			if (!FMath::IsNearlyZero(InnerEntrancePos.Y, 1e-3))
			{
				FVector Turn1(InnerEntrancePos.X * 0.5, 0.0, 0.0);
				Entrance.Path.Push(FVector2d(OuterEntTransform.TransformPosition(Turn1)));

				FVector Turn2(OuterEntrancePos.X * 0.5, 0.0, 0.0);
				Entrance.Path.Push(FVector2d(InnerEntTransform.TransformPosition(Turn2)));
			}
		}


		// Last Point
		Entrance.Path.Push(InnerSegPoint.Pos);
		OutEntrancePaths.Push(Entrance);
	}
}

void AModularBuilding::MakeEntranceRegions(const FRegion* Outer, const FRegion* Inner, TArray<FEntrance>& EntrancePaths, TArray<FRegion*>& OutRegions)
{
	// TODO: must be aware of other regions positons - must not overlap other regions

	const TArray<FVector2d>& InnerPoints = Inner->Poly.GetVertices();
	const TArray<FVector2d>& OuterPoints = Outer->Poly.GetVertices();

	OutRegions.Reset();

	double HalfWidth = EntranceWidth * 0.5;

	for (int i = 0; i < EntrancePaths.Num(); i++)
	{
		FEntrance& Entrance = EntrancePaths[i];
		if (Entrance.Path.Num() < 2)
		{
			UE_LOG(LogTemp, Error, TEXT("Entrance %d invalid path < 2"), i);
			continue;
		}

		TArray<FVector2d> Points;
		TArray<FVector2d> PointsL, PointsR;

		const FSegment2d& OuterSeg = Outer->Poly.Segment(Entrance.Outer.Segment);
		const FSegment2d& InnerSeg = Inner->Poly.Segment(Entrance.Inner.Segment);

		FVector2d InitialPoints[] = {
			Entrance.Path[0] + OuterSeg.Direction * HalfWidth,
			Entrance.Path[0] - OuterSeg.Direction * HalfWidth,
			Entrance.Path.Last() + InnerSeg.Direction * HalfWidth,
			Entrance.Path.Last() - InnerSeg.Direction * HalfWidth,
		};
		for (int j = 0; j < 2; j++) InitialPoints[j] = OuterSeg.NearestPoint(InitialPoints[j]);
		for (int j = 2; j < 4; j++) InitialPoints[j] = InnerSeg.NearestPoint(InitialPoints[j]);

		FVector2d OutVX = OuterSeg.Direction.GetRotated(90);
		FVector2d InVX = InnerSeg.Direction.GetRotated(-90);

		FTransform OuterEntTransform(FRotationMatrix::MakeFromXZ(FV3(OutVX), FVector::UpVector).ToQuat(), FV3(Entrance.Path[0]));
		FTransform InnerEntTransform(FRotationMatrix::MakeFromXZ(FV3(InVX), FVector::UpVector).ToQuat(), FV3(Entrance.Path.Last()));

		PointsL.Push(InitialPoints[0]);
		PointsR.Push(InitialPoints[1]);

		for (int j = 1; j < Entrance.Path.Num() - 1; j++)
		{
			const FVector2d& Point = Entrance.Path[j];
			FVector2d Next = (Entrance.Path[j + 1] - Point).GetSafeNormal();
			FVector2d Prev = (Entrance.Path[j - 1] - Point).GetSafeNormal();
			FVector2d Side = (Next + Prev).GetSafeNormal();
			FVector2d Right = Next.GetRotated(90);

			bool bRight = (Right.Dot(Side) > 0.0);
			FVector2d DirR = bRight ? Side : Side * -1.0;
			FVector2d DirL = DirR * -1.0;
			double Angle = FMath::Acos(Next.Dot(Prev));
			double Width = HalfWidth * (1.0f / FMath::Cos(Angle * 0.5f));

			FVector L = FV3(Point + DirL * Width);
			FVector R = FV3(Point + DirR * Width);

			// Make sure entrance region wont go out of first and last entrance points bounds
			FVector OutLocL = OuterEntTransform.InverseTransformPosition(L);
			FVector OutLocR = OuterEntTransform.InverseTransformPosition(R);
			OutLocL.X = FMath::Max(0.0, OutLocL.X);
			OutLocR.X = FMath::Max(0.0, OutLocR.X);
			L = OuterEntTransform.TransformPosition(OutLocL);
			R = OuterEntTransform.TransformPosition(OutLocR);

			FVector InLocL = InnerEntTransform.InverseTransformPosition(L);
			FVector InLocR = InnerEntTransform.InverseTransformPosition(R);
			InLocL.X = FMath::Max(0.0, InLocL.X);
			InLocR.X = FMath::Max(0.0, InLocR.X);
			L = InnerEntTransform.TransformPosition(InLocL);
			R = InnerEntTransform.TransformPosition(InLocR);

			PointsL.Push(FVector2d(L));
			PointsR.Push(FVector2d(R));
		}

		PointsL.Push(InitialPoints[2]);
		PointsR.Push(InitialPoints[3]);

		Algo::Reverse(PointsR);
		Points.Append(PointsL);
		Points.Append(PointsR);

		FPolygon2d Poly(Points);

		// Must not overlap other entrances
		bool bOverlapOther = false;
		/*for (FRegion* OtherEntrance : EntranceRegions)
		{
			if (OtherEntrance->Poly.Overlaps(Poly))
			{
				bOverlapOther = true;
				break;
			}
		}*/
		if (bOverlapOther)
			continue;

		// Make sure entrance is inside the Outer and outside the main hall
		TArray<FGeneralPolygon2d> Result;

		Poly.PolyOffset(-1.0);
		if (Poly.Intersects(Outer->Poly))
		{
			UE_LOG(LogTemp, Warning, TEXT("Entrance %d intersects Outer"), i);
			continue;
		}
		if (Poly.Intersects(Inner->Poly))
		{
			UE_LOG(LogTemp, Warning, TEXT("Entrance %d intersects hall"), i);
			continue;
		}

		UE_LOG(LogTemp, Warning, TEXT("Entrance %d invalid placement"), i);

		FRegion* Region = new FRegion(Points, ERegionType::Entrance);

		//Region->Poly.Simplify(1e-3, 0.01);
		//RemoveDuplicatePoints(Points, 0.01);
		//RemoveRedundantPoints(Points, 0.01);

		// Make sure initial entrance points are in place				
		//double Tolerance = 10.0;
		//for (int j = 0; j < 4; j++)
		//{
		//	//UKismetSystemLibrary::DrawDebugPoint(GetWorld(), FV3(InitialPoints[j]), 20, FColor::Blue, 10);
		//	FSegmentPoint Point;
		//	FindNearestSegmentPoint(Points, InitialPoints[j], Point);

		//	const FVector2d& InitialPoint = InitialPoints[j];
		//	int Index = Points.IndexOfByPredicate([&InitialPoint, &Tolerance](const FVector2d& P) {
		//		return P.Equals(InitialPoint, Tolerance);
		//		});

		//	if (Index == -1)
		//	{
		//		Points.Insert(InitialPoints[j], Point.Segment);
		//		//UKismetSystemLibrary::DrawDebugPoint(GetWorld(), FV3(InitialPoints[j]), 20, FColor::Red, 10);
		//	}
		//	else
		//	{
		//		Points[Index] = InitialPoint;
		//	}
		//}
		//check(Points.Num() >= 4);


		// Find first initial point index
		int FirstPointIndex = -1;
		for (int j = 0; j < Points.Num(); j++)
		{
			if (Points[j].Equals(InitialPoints[0], 1e-2))
			{
				FirstPointIndex = j;
				break;
			}
		}
		check(FirstPointIndex != -1);

		// Sort points to start from the first initial point (outer-ccw)
		Algo::Rotate(Points, FirstPointIndex);

		Region->SetPoints(Points);
		Region->Parent = const_cast<FRegion*>(Outer);
		OutRegions.Push(Region);

		FindNearestSegmentPoint(Region->Poly, Entrance.Inner.Pos, Entrance.SelfInner);
		FindNearestSegmentPoint(Region->Poly, Entrance.Outer.Pos, Entrance.SelfOuter);

	}

}

void AModularBuilding::MakeMainRegions(FRegion* Level, TArray<FRegion*>& OutRegions)
{
	// Cut out main hall and entrance regions from the Level region

	TArray<ERegionType> NegRegionTypes
	{
		ERegionType::Hall,
		ERegionType::Entrance,
		ERegionType::Stairs,
		ERegionType::Elevator
	};
	TArray<FGeneralPolygon2d> NegPolygons;
	FGeneralPolygon2d OuterPoly(Level->Poly);

	// Enlarge polygons a bit or PolygonsDifference will fail
	// (Have to correct vertices positions later)
	for (const FRegion* Reg : Level->SubRegions)
	{
		if (Reg && NegRegionTypes.Contains(Reg->Type))
		{
			FPolygon2d Poly = Reg->Poly;
			Poly.PolyOffset(0.01);
			NegPolygons.Push(Poly);
		}
	}

	TArray<FGeneralPolygon2d> PolygonsDiff;
	PolygonsDifference({ OuterPoly }, NegPolygons, PolygonsDiff);

	for (FGeneralPolygon2d& RegPoly : PolygonsDiff)
	{
		FPolygon2d Outer = RegPoly.GetOuter();
		if (Outer.Area() < 1e3)
			continue;
		if (Outer.IsClockwise())
			Outer.Reverse();

		// Clean up region polygon
		//Poly.Simplify(0.1);
		TArray<FVector2d> OuterPoints = Outer.GetVertices();
		RemoveDuplicatePoints(OuterPoints, 1.0);

		// Add holes to the outer contour
		if (RegPoly.HasHoles())
		{
			TArray<FPolygon2d> Holes = RegPoly.GetHoles();

			//UE_LOG(LogTemp, Warning, TEXT("Diff Num holes : %d"), Holes.Num());

			for (FPolygon2d& Hole : Holes)
			{
				if (!Hole.IsClockwise())
					Hole.Reverse();

				// Find closest point on the outer contour

				TArray<FVector2d> HolePoints = Hole.GetVertices();
				FSegmentPoint ClosestSegPoint;
				int ClosestHolePoint = -1;
				double ClosestDistance = INFINITY;
				for (int j = 0; j < HolePoints.Num(); j++)
				{
					const FVector2d& Point = HolePoints[j];
					FSegmentPoint SegPoint;
					FindNearestSegmentPoint(Outer, Point, SegPoint);
					if (FVector2d::DistSquared(Point, SegPoint.Pos) < ClosestDistance)
					{
						ClosestHolePoint = j;
						ClosestSegPoint = SegPoint;
					}
				}

				// "Connect" hole to outer contour
				Algo::Rotate(HolePoints, ClosestHolePoint + 1);
				HolePoints.Insert({ ClosestSegPoint.Pos, HolePoints[ClosestHolePoint] }, 0);
				HolePoints.Push(ClosestSegPoint.Pos);

				int InsertIdx = (ClosestSegPoint.Segment + 1) % OuterPoints.Num();
				OuterPoints.Insert(HolePoints, InsertIdx);
			}
		}

		FRegion* Region = new FRegion();
		Region->Type = ERegionType::Region;
		Region->SetPoints(OuterPoints);
		//RemoveCollinearNeighbours(Region->Poly);
		Region->Parent = const_cast<FRegion*>(Level);
		Level->SubRegions.Push(Region);
		OutRegions.Push(Region);
	}



}

void AModularBuilding::MakeSubRegions(FRegion* Region, const TArray<FDoubleRange>* IgnoreRanges, bool bDDraw)
{
	if (bDDraw)
		DrawRegionsByType({}, true, ActiveLevel);

	const float TraceStepSize = 100.0f;
	const float SubRegionMinLenFromCorner = 0.0f;
	const float TraceSnapAngle = 0.1f;
	const float TraceSnapDist = 0.8f;
	const float MaxTraceLen = 3000.0f;
	const float MaxAspectRate = 3.0f;
	const double MinWallLen = FMath::Sqrt(MinSubRegionArea);
	const double MinHallWallsLen = 400.0;
	const double MinHitCornerDist = 50.0;

	if (!Region || Region->Type != ERegionType::Region)
		return;

	FRegion* MainHall = nullptr;
	if (FRegion** RegPtr = Region->Parent->SubRegions.FindByPredicate([](FRegion* Reg) { return Reg && Reg->Type == ERegionType::Hall; }))
		MainHall = *RegPtr;
	check(MainHall);

	const TArray<ERegionType> HallTypes{
		ERegionType::Entrance,
		ERegionType::Hall
	};

	const FPolygon2d& Poly = Region->Poly;
	const TArray<FVector2d>& Points = Region->Poly.GetVertices();

	if (Region->Poly.Area() < MinSubRegionArea * 2)
	{
		FRegion* SubReg = new FRegion();
		SubReg->SetPoints(Region->Poly.GetVertices());
		SubReg->Type = ERegionType::SubRegion;
		SubReg->Parent = Region;
		Region->SubRegions.Push(SubReg);
		return;
	}

	// Debug
	FColor WallPairColor = FColor::MakeRandomColor();
	TArray<ERegionType> TraceWallTypes{ ERegionType::Hall, ERegionType::Stairs, ERegionType::Elevator };	

	TArray<FDoubleRange> TraceRanges;
	TArray<int> RangeTypes;
	for (RegionRange& RP : Region->NeighboursRanges)
	{
		if (TraceWallTypes.Contains(RP.Get<0>()->Type))
		{
			TraceRanges.Push(RP.Get<1>());
			RangeTypes.Push((int)RP.Get<0>()->Type);
		}
	}
	RangesJoin(TraceRanges, &RangeTypes);
	RangesJoin(TraceRanges);

	/*TraceRanges = TraceRanges.FilterByPredicate([&TraceWallTypes](const FDoubleRange& RP){
			return TraceWallTypes.Contains(RP.Get<0>()->Type);
		});*/

	if (TraceRanges.IsEmpty())
	{
		UE_LOG(LogTemp, Error, TEXT("Trance range empty"));
		return;
	}

	FDoubleRange& TraceRange = TraceRanges[0];
	double TraceRangeBegin = TraceRange.GetLowerBoundValue();
	double TraceRangeEnd = TraceRange.GetUpperBoundValue();
	//HallStartIndex = GetSegmentAtDist(Region->Poly.GetVertices(), TraceRangeBegin);
	//HallEndIndex = GetSegmentAtDist(Region->Poly.GetVertices(), TraceRangeEnd);
	//HallEndIndex = (HallEndIndex + 1) % Region->Poly.VertexCount();

	//if (HallEndIndex == -1 || HallStartIndex == -1)
	//{
	//	//check(false);
	//	UE_LOG(LogTemp, Error, TEXT("Unable to find hall bounds for region"));
	//	return;
	//}		

	/*TArray<int> OuterWalls, InnerWalls;
	for (int i = 0; i < Points.Num(); i++)
	{
		int Index = (HallStartIndex + i) % Points.Num();
		if (Region->GetNeihborType(Index) == ERegionType::Hall)
			InnerWalls.Push(Index);
		else if (Region->GetNeihborType(Index) == ERegionType::Building)
			OuterWalls.Push(Index);
	}*/

	// TODO: use bitmask ?
	const TArray<ERegionType> ValidWallHitTypes{ ERegionType::None, ERegionType::Street, ERegionType::Backyard, ERegionType::Building };

	int CurrSegIdx = GetIndexAtDistance(Points, TraceRangeBegin);
	FSegment2d CurrSeg = Poly.Segment(CurrSegIdx);

	double CurrSegDist = TraceRangeBegin; //GetDistanceAt(Points, CurrSegIdx);
	double HallEndDist = TraceRangeEnd; //GetDistanceAt(Points, HallEndIndex);
	double NextSegDist = CurrSegDist + CurrSeg.Length();
	double CurrDist = CurrSegDist - TraceStepSize;
	int Step = -1;
	double SubRegDist[4] = { -1, -1 };
	bool bSegEnd = false;

	FRegion SubRegCandidate;
	double CandidateRating = INFINITY;
	double CandidateDist[2] = { -1, -1 };
	double LastCandidateDist = CurrSegDist;

	////////////////////////////////////////////////////////////////////////////////////////////////					

	while (true)
	{
		// If we've reached the end
		if (CurrDist > HallEndDist || FMath::IsNearlyEqual(CurrDist, HallEndDist, 1e-3))
		{
			CurrDist = HallEndDist;

			// If we don't have a candidate, make one from the whole region
			bool bHasCandidate = CandidateDist[0] != -1;
			if (!bHasCandidate)
			{
				FRegion* NewSubReg = new FRegion(Region->Poly.GetVertices());
				Region->SubRegions.Push(NewSubReg);
				NewSubReg->Parent = Region;
				NewSubReg->Type = ERegionType::SubRegion;
				break;
			}

			// If not done splitting the space, go back to the previous sub-region candidate
			if (!FMath::IsNearlyEqual(CurrDist, CandidateDist[0]))
			{
				CurrDist = CandidateDist[0];
				CurrSegIdx = GetIndexAtDistance(Points, CurrDist);
				check(Points.IsValidIndex(CurrSegIdx + 1));

				CurrSeg = Poly.Segment(CurrSegIdx);
				CurrSegDist = GetDistanceAt(Points, CurrSegIdx);
				NextSegDist = CurrSegDist + CurrSeg.Length();
				bSegEnd = false;
			}

			SubRegDist[0] = CandidateDist[0];
			SubRegDist[1] = CandidateDist[1];
			CandidateRating = INFINITY;

			// If we don't have new sub-region candidates since the last check - make one from what's left, then exit
			if (SubRegDist[0] == LastCandidateDist)
			{
				TArray<FVector2d> LastSubRegPoints;
				GetSubPoly(Points, SubRegDist[0], SubRegDist[1], LastSubRegPoints, 1);
				FRegion* NewSubReg = new FRegion(LastSubRegPoints);
				Region->SubRegions.Push(NewSubReg);
				NewSubReg->Parent = Region;
				NewSubReg->Type = ERegionType::SubRegion;
				//DebugDrawPoints(GetWorld(), NewSubReg->Poly.GetVertices(), WallPairColor, 15, 5);

				if (bDDraw)
				{
					UE_LOG(LogTemp, Warning, TEXT("%d %d %.1f Add new sub-region with rating: %.2f Area(%.2f)"),
						Step, CurrSegIdx, CurrDist, CandidateRating, NewSubReg->Poly.Area());
				}

				break;
			}
			LastCandidateDist = SubRegDist[0];

			// Make sub-region from the best candidate
			FRegion* NewSubReg = new FRegion(SubRegCandidate);
			NewSubReg->Parent = Region;
			NewSubReg->Type = ERegionType::SubRegion;
			Region->SubRegions.Push(NewSubReg);

			if (bDDraw)
			{
				UE_LOG(LogTemp, Warning, TEXT("%d %d %.1f Add new sub-region with rating: %.2f Area(%.2f)"),
					Step, CurrSegIdx, CurrDist, CandidateRating, NewSubReg->Poly.Area());
			}

			//DebugDrawPoints(GetWorld(), SubRegCandidate.Poly.GetVertices(), WallPairColor, 15, 5);
			WallPairColor = FColor::MakeRandomColor();
		}

		CurrDist += TraceStepSize;
		Step += 1;

		// Keep track of what segment we at
		if (bSegEnd)
		{
			CurrDist = NextSegDist;
			CurrSegIdx += 1;

			if (!Points.IsValidIndex(CurrSegIdx))
				return;

			CurrSeg = Poly.Segment(CurrSegIdx);
			CurrSegDist = NextSegDist;
			NextSegDist = CurrSegDist + CurrSeg.Length();
			bSegEnd = false;
		}

		// If we step out of current segment, 
		// get back to its last point
		if (CurrDist > NextSegDist)
		{
			CurrDist = NextSegDist;
			bSegEnd = true;
		}

		// Snap sample position to closest segment end(if too close)
		double InSegPos = (CurrDist - CurrSegDist) / CurrSeg.Length();
		if (InSegPos > TraceSnapDist)
		{
			CurrDist = NextSegDist;
			bSegEnd = true;
		}

		// Do not make candidate at the end of a region
		if (CurrDist > HallEndDist || FMath::IsNearlyEqual(CurrDist, HallEndDist))
		{
			CurrDist = HallEndDist;
			continue;
		}

		////////////////////////////////////////////////////////////////////////////////////////////////

		// Trace walls
		//FVector2d Sample = InnerSeq.GetPointAt(CurrDist);
		FVector2d Sample = GetPointAtDist(Points, CurrDist);
		FVector2d TraceDir = CurrSeg.Direction.GetRotated(90.0f);

		if (bDDraw)
		{
			if (bSegEnd || CurrDist == CurrSegDist)
				UKismetSystemLibrary::DrawDebugLine(GetWorldObject(), FV3(Sample), FV3(Sample + TraceDir * 100), FLinearColor::Red, 10, 10);
			else
				UKismetSystemLibrary::DrawDebugLine(GetWorldObject(), FV3(Sample), FV3(Sample + TraceDir * 100), FLinearColor::White, 10, 5);
		}

		// Snap trace direction to the closest edge(if needed).
		// While tracing, ignore segment if snapped.
		TArray<int> IgnoreTraceSegments;
		int PrevSegIdx = PREV(CurrSegIdx, Points.Num());
		int NextSegIdx = NEXT(CurrSegIdx, Points.Num());
		bool bSnapNext = false;
		bool bSnapPrev = false;
		if (CurrDist == NextSegDist || CurrDist == CurrSegDist)
		{
			FVector2d Prev, Next;
			int PointIdx = CurrDist == NextSegDist ? NextSegIdx : CurrSegIdx;
			Region->Poly.NeighbourVectors(PointIdx, Prev, Next, true);
			double DotNext = TraceDir.Dot(Next);
			double DotPrev = TraceDir.Dot(Prev);
			if (1.0 - DotPrev < TraceSnapAngle)
			{
				TraceDir = Prev;
				IgnoreTraceSegments.Push(PrevSegIdx);
				bSnapPrev = true;
			}
			if (1.0 - DotNext < TraceSnapAngle)
			{
				TraceDir = Next;
				IgnoreTraceSegments.Push(NextSegIdx);
				bSnapNext = true;
			}
		}

		FSegment2d TraceSeg(Sample + TraceDir * 1.0f, Sample + TraceDir * MaxTraceLen);
		FSegmentPoint Isec;

		// Trace
		TArray<int> IgnoreSegments{ PrevSegIdx, NextSegIdx };
		if (!FindFirstPolySegmentIntersection(Points, TraceSeg, Isec, 0.0, 1e-8, &IgnoreSegments))
		{
			if (bDDraw)
			{
				UE_LOG(LogTemp, Log, TEXT("%d %d %.1f No intersection"), Step, CurrSegIdx, CurrDist);
			}
			continue;
		}

		// If hit is close to a corner(point), snap hit position to it
		const FSegment2d HitSeg = Region->Poly.Segment(Isec.Segment);
		double HitSegPos = Isec.Extent * HitSeg.Length();
		int ClosestPointToHit = -1;
		FVector2d Correction;
		if (HitSegPos < MinHitCornerDist)
		{
			ClosestPointToHit = Isec.Segment;
			Correction = HitSeg.StartPoint() - Isec.Pos;
			Isec.Pos = HitSeg.StartPoint();
			Isec.Extent = 0.0;
		}
		if (HitSegPos > HitSeg.Length() - MinHitCornerDist)
		{
			ClosestPointToHit = NEXT(Isec.Segment, Points.Num());
			Correction = HitSeg.EndPoint() - Isec.Pos;
			Isec.Pos = HitSeg.EndPoint();
			Isec.Extent = 1.0;
		}
		// Try to correct sample point position
		if (ClosestPointToHit != -1)
		{
			double CurrSegPos = (CurrDist - CurrSegDist) / CurrSeg.Length();

			FSegment2d TraceBackSeg(Isec.Pos, Isec.Pos + TraceDir * -1.0 * MaxTraceLen);
			FIntrSegment2Segment2d TraceBack(CurrSeg, TraceBackSeg);
			TraceBack.Compute();
			if (TraceBack.Result == EIntersectionResult::Intersects)
			{
				//Sample = TraceBack.Point0;
				//CurrDist = CurrSegDist + CurrSeg.ProjectUnitRange(TraceBack.Point0) * CurrSeg.Length();
			}
		}

		const FVector2d& IntersectionPoint = Isec.Pos;

		if (bDDraw)
		{
			//UKismetSystemLibrary::DrawDebugLine(GetWorldObject(), FV3(Sample), FV3(IntersectionPoint), FColor::White, 10, 5);
		}
		if (bDDraw && Step == ActiveRegion)
		{
			UKismetSystemLibrary::DrawDebugLine(GetWorldObject(), FV3(Sample), FV3(IntersectionPoint), FColor::Magenta, 10, 20);
		}

		double HitDist = GetLineLen(Points, Isec.Segment) + Poly.Segment(Isec.Segment).Length() * Isec.Extent;

		SubRegDist[2] = CurrDist;
		SubRegDist[3] = HitDist;

		if (false && IgnoreRanges)
		{
			bool HitIgnoreRange = false;
			for (int i = 0; i < IgnoreRanges->Num(); i++)
			{
				const FDoubleRange* IgnoreRange = &(*IgnoreRanges)[i];

				if (!IgnoreRange->HasLowerBound() || !IgnoreRange->HasUpperBound())
				{
					UE_LOG(LogTemp, Log, TEXT("%d %d %.1f Range has no bouds"), Step, CurrSegIdx, CurrDist);
					continue;
				}
				double Begin = IgnoreRange->GetLowerBoundValue();
				double End = IgnoreRange->GetUpperBoundValue();
				if (Begin < HitDist && HitDist < End)
				{
					HitIgnoreRange = true;
					break;
				}
			}
			if (HitIgnoreRange)
			{
				if (bDDraw)
				{
					UE_LOG(LogTemp, Log, TEXT("%d %d %.1f Ignore range"), Step, CurrSegIdx, CurrDist);
				}
				continue;
			}
		}

		TArray<FRegion*> NeighboursAtHit;
		Region->GetNeihborsAt(HitDist, NeighboursAtHit);
		if (NeighboursAtHit.IsEmpty())
		{
			if (bDDraw)
			{
				UE_LOG(LogTemp, Log, TEXT("%d %d %.1f Unknown wall type hit"), Step, CurrSegIdx, CurrDist);
			}
			continue;
		}

		TArray<FRegion*> ValidNeighboursAtHit = NeighboursAtHit.FilterByPredicate([&ValidWallHitTypes](const FRegion* Reg) {
			return Reg && ValidWallHitTypes.Contains(Reg->Type);
			});

		if (ValidNeighboursAtHit.IsEmpty())
		{
			if (bDDraw)
			{
				UE_LOG(LogTemp, Log, TEXT("%d %d %.1f Wrong wall hit"), Step, CurrSegIdx, CurrDist);
				//UKismetSystemLibrary::DrawDebugLine(GetWorld(), FV3(Sample), FV3(Isec.Pos), FColor::Cyan, 10, 10);
			}
			continue;
		}

		////////////////////////////////////////////////////////////////////////////////////////////////

		TArray<FVector2d> SubPoints;
		if (SubRegDist[0] == -1)
		{
			GetSubPoly(Points, SubRegDist[2], SubRegDist[3], SubPoints, -1);
		}
		else
		{
			GetSubPoly(Points, SubRegDist, SubPoints);
		}

		// Sub-Region Candidate
		FRegion SubReg(SubPoints);
		SubReg.Parent = Region;

		if (SubReg.Poly.Area() < MinSubRegionArea)
		{
			if (bDDraw)
			{
				UE_LOG(LogTemp, Log, TEXT("%d %d %.1f Area too small %1.f"), Step, CurrSegIdx, CurrDist, SubReg.Poly.Area());
			}
			continue;
		}

		if (IsPolySelfIntersect(SubReg.Poly, 1.0))
		{
			if (bDDraw)
			{
				UE_LOG(LogTemp, Log, TEXT("%d %d %.1f Region polygon is self intersecting"), Step, CurrSegIdx, CurrDist);
			}
			continue;
		}

		TArray<FRegion*> Neighbours{ Building, MainHall };
		SubReg.FindNeighboursRanges(&Neighbours);

		if (!SubReg.NeighboursRanges.FindByPredicate([](const RegionRange& RP) {return RP.Get<0>()->Type == ERegionType::Building; }))
		{
			if (bDDraw)
			{
				UE_LOG(LogTemp, Log, TEXT("%d %d %.1f Has no outer walls"), Step, CurrSegIdx, CurrDist);
			}
			continue;
		}

		/*double SubRegSharedWallsLen = 0.0;
		for (int j = 0; j < SubReg.Neighbours.Num(); j++)
		{
			if (SubReg.Neighbours[j] == nullptr || SubReg.Neighbours[j]->Type == ERegionType::SubRegion)
				SubRegSharedWallsLen += SubReg.Poly.Segment(j).Length();
		}*/

		// Bounding box to check aspect rate
		// Simplify to make sure we don't have unnecessary vertices, or it will fail!
		TArray<FVector2D> BBoxPoints;
		FPolygon2d ObbPoly(SubReg.Poly.GetVertices());
		ObbPoly.Simplify();
		CalcOMBB(ObbPoly.GetVertices(), BBoxPoints);
		ObbPoly.SetVertices(BBoxPoints);
		FVector2d XAxis, YAxis;
		ObbPoly.NeighbourVectors(0, XAxis, YAxis);
		double LenX = XAxis.Length();
		double LenY = YAxis.Length();
		if (LenX < LenY)
			Swap(LenX, LenY);

		double AreaRate = SubReg.Poly.Area() / (MinSubRegionArea * MaxAspectRate);
		double AspectRate = LenX / LenY;
		if (AspectRate > MaxAspectRate)
		{
			if (bDDraw)
			{
				UE_LOG(LogTemp, Log, TEXT("%d %d %.1f Aspect Rate : %.1f"), Step, CurrSegIdx, CurrDist, AspectRate);
			}
			continue;
		}

		// Bounding box fill rate
		double FormRate = SubReg.Poly.Area() / ObbPoly.Area();
		if (FormRate < 0.5)
		{
			if (bDDraw)
			{
				UE_LOG(LogTemp, Log, TEXT("%d %d %.1f Form Rate: %.1f"), Step, CurrSegIdx, CurrDist, FormRate);
			}
			continue;
		}

		double HallWallsLen = SubReg.GetWallsLen(HallTypes);
		if (HallWallsLen < MinHallWallsLen)
		{
			if (bDDraw)
			{
				UE_LOG(LogTemp, Log, TEXT("%d %d %.1f Not enough hall walls length %.1f"), Step, CurrSegIdx, CurrDist, HallWallsLen);
			}
			continue;
		}

		double WallRate = (Sample - IntersectionPoint).Length() / (MinWallLen * MaxAspectRate);

		// Lower rating = smaller, more sqare subregion
		float SubRegRating = (AreaRate + WallRate) / 2.0;

		if (bSegEnd || CurrDist == CurrSegDist || ClosestPointToHit != -1)
		{
			SubRegRating *= 0.8;
		}

		if (SubRegRating < CandidateRating)
		{
			SubRegCandidate = SubReg;
			CandidateRating = SubRegRating;
			CandidateDist[0] = SubRegDist[2];
			CandidateDist[1] = SubRegDist[3];

			if (bDDraw)
			{
				UE_LOG(LogTemp, Warning, TEXT("%d %d %.1f Update: Rating:%.2f (Area:%.2f Aspect:%.2f SharedWalls:%.2f Form:%.2f)"),
					Step, CurrSegIdx, CurrDist, SubRegRating, AreaRate, AspectRate, WallRate, FormRate);
			}

			if (bDDraw)
			{
				UKismetSystemLibrary::DrawDebugLine(GetWorldObject(), FV3(Sample), FV3(IntersectionPoint), FColor::Yellow, 10, 20);
			}
		}
		else
		{
			if (bDDraw)
			{
				UE_LOG(LogTemp, Log, TEXT("%d %d %.1f Rating is worse than previous:%.2f (Area:%.2f Aspect:%.2f SharedWalls:%.2f) Previous: %.2f"),
					Step, CurrSegIdx, CurrDist, SubRegRating, AreaRate, AspectRate, WallRate, CandidateRating);
			}
		}

	}


	////////////////////////////////////////////////////////////////////////////////////////////////		

	for (FRegion* Reg : Region->SubRegions)
	{
		if (Reg->Type == ERegionType::SubRegion)
		{
			TArray<FVector2d> RegPoints = Reg->Poly.GetVertices();
			RemoveDuplicatePoints(RegPoints, 1.0);
			Reg->SetPoints(RegPoints);
		}
	}


}

void AModularBuilding::MakeRegionsOnBorder(
	FRegion* Region,
	const FRegionsPlacementParameters& Params,
	TArray<FRegion*>& OutRegions,
	bool (*PlacementValidator)(FRegion* NewRegion, FRegion* Building))
{
	if (!Region)
		return;

	if (Params.Dimensions.IsEmpty())
		return;
	TArray<FVector2d> Dimensions;
	Dimensions.Append(Params.Dimensions);

	if (Params.bAllowRotation)
	{
		TArray<FVector2d> Rotated = Dimensions;
		for (int i = 0; i < Rotated.Num(); i++)
			Swap(Rotated[i].X, Rotated[i].Y);
		Dimensions.Append(Rotated);
	}

	double MaxTraceLen = Region->Poly.Bounds().DiagonalLength() * 2.0;
	//double MHLen = MainHall->Poly.Perimeter();
	const TArray<FVector2d>& Points = Region->Poly.GetVertices();

	struct FPlacementRanges
	{
		FVector2d Dimensions;
		TArray<FDoubleRange> Unavailable;
		TArray<TTuple<int, FDoubleRange>> Available;
	};
	TArray<FPlacementRanges> Ranges;

	auto UpdateRanges = [&Region](FPlacementRanges& Ranges)
		{
			Ranges.Available.Reset();

			RangesUnion(Ranges.Unavailable);

			double CurrDist = 0.0;
			for (int i = 0; i < Region->Poly.VertexCount(); i++)
			{
				FSegment2d Seg = Region->Poly.Segment(i);
				FDoubleRange SegRange(CurrDist, CurrDist + Seg.Length());

				if (Seg.Length() < Ranges.Dimensions.X)
				{
					CurrDist += Seg.Length();
					continue;
				}

				TArray<FDoubleRange> Diff{ SegRange };
				RangesDiff(Ranges.Unavailable, Diff);

				for (FDoubleRange& R : Diff)
				{
					if (R.Size<double>() > Ranges.Dimensions.X)
						Ranges.Available.Push({ i, R });
				}

				CurrDist += Seg.Length();
			}

			// Sort free ranges by size
			Ranges.Available.Sort([](const TTuple<int, FDoubleRange>& R1, const TTuple<int, FDoubleRange>& R2) {
				return R1.Get<1>().Size<double>() < R2.Get<1>().Size<double>();
				});

			// Remove too small ranges
			Ranges.Available = Ranges.Available.FilterByPredicate([&Ranges](const TTuple<int, FDoubleRange>& Range) {
				return Range.Get<1>().Size<double>() > Ranges.Dimensions.X;
				});

		};

	for (int i = 0; i < Dimensions.Num(); i++)
	{
		Ranges.Push({ Dimensions[i] });
		FindRangeOverlapping(Region, Region->SubRegions, Ranges[i].Unavailable);
		UpdateRanges(Ranges[i]);
	}

	int Done = 0;
	int DimensionsIdx = -1;
	while (true)
	{
		if (Done >= Params.NumRegions)
			break;

		int NumAvailable = 0;
		for (int i = 0; i < Ranges.Num(); i++)
		{
			NumAvailable += Ranges[i].Available.Num();
		}
		if (!NumAvailable)
			break;

		DimensionsIdx = (DimensionsIdx + 1) % Ranges.Num();
		auto& CurrRanges = Ranges[DimensionsIdx];
		UpdateRanges(CurrRanges);
		if (CurrRanges.Available.IsEmpty())
			continue;

		// Get random range
		int RangeIdx = UKismetMathLibrary::RandomInteger(CurrRanges.Available.Num());
		int SegIdx = CurrRanges.Available[RangeIdx].Get<0>();
		FDoubleRange Range = CurrRanges.Available[RangeIdx].Get<1>();
		FVector2d& Size = CurrRanges.Dimensions;

		// Find random position on this range
		double RandPos = UKismetMathLibrary::RandomFloatInRange(
			Range.GetLowerBoundValue() + Size.X,
			Range.GetUpperBoundValue() - Size.X
		);

		for (int i = 0; i < Ranges.Num(); i++)
		{
			Ranges[i].Unavailable.Push(FDoubleRange(RandPos - Size.X, RandPos + Size.X));
		}

		const FVector2d Pos = GetPointAtDist(Points, RandPos);
		const FSegment2d MHSeg = Region->Poly.Segment(SegIdx);
		const FVector2d& DirX = MHSeg.Direction;
		const FVector2d  DirY = MHSeg.Direction.GetRotated(-90.0);

		// Make a polygon for the region
		FPolygon2d NewRegPoly(
			{
				Pos - DirX * Size.X,
				Pos - DirX * Size.X + DirY * (Size.Y * 2.0),
				Pos + DirX * Size.X + DirY * (Size.Y * 2.0),
				Pos + DirX * Size.X,
			});

		// Cannot intersect parent region
		NewRegPoly.Translate(DirY);
		bool bIntersectParent = Region->Poly.Intersects(NewRegPoly);
		NewRegPoly.Translate(DirY * -1.0);
		if (bIntersectParent)
			continue;

		//FRegion Reg(NewRegPoly.GetVertices());
		FRegion* NewReg = new FRegion(NewRegPoly.GetVertices(), ERegionType::SubRegion);
		FRegion* Level = Region;
		while (Level && Level->Type != ERegionType::Level)
			Level = Level->Parent;
		NewReg->Parent = Level ? Level : Building;

		// Ask user if we can place the polygon at position
		if (PlacementValidator && !PlacementValidator(NewReg, Building))
		{
			delete NewReg;
			continue;
		}

		OutRegions.Push(NewReg);
		//Region->SubRegions.Push(NewReg);
		Done += 1;

		// Actually create new region

		// double SegDist = GetDistanceAt(Points, SegIdx);
		// double Extent = (RandPos - SegDist) / MHSeg.Length();
		// Stairways.Push({ FSegmentPoint(Pos, SegIdx,  Extent), Size });

		/*FRegion* NewReg = new FRegion(Reg.Poly.GetVertices(), ERegionType::SubRegion);
		OutRegions.Push(NewReg);
		NewReg->Parent = Region;
		Region->SubRegions.Push(NewReg);
		Done += 1;*/

	}

}


void AModularBuilding::MakeFloorMesh(const FPolygon2d Poly, double Height, UDynamicMesh* TargetMesh, const TArray<FMeshModulesSet*>& MeshSets, const FFloorModulesPlacementParameters& Params)
{
	if (MeshSets.IsEmpty())
		return;

	TArray<FVector2D> BBoxPoints;
	FPolygon2d ObbPoly(Poly.GetVertices());
	ObbPoly.Simplify();
	CalcOMBB(ObbPoly.GetVertices(), BBoxPoints);
	ObbPoly.SetVertices(BBoxPoints);

	//FVector2i Dimensions = Params.Dimensions;
	FVector2i Dimensions(1, 1);
	FVector2d AxisX, AxisY;
	ObbPoly.NeighbourVectors(0, AxisX, AxisY);
	if (AxisY.Length() < AxisY.Length())
		Swap(AxisY, AxisX);

	//DebugDrawPoints(GetWorld(), BBoxPoints, FColor::White, 10, 10);

	auto MakeMeshSetsModules = [](const TArray<FMeshModulesSet*>& MeshSets, TArray<FMeshModule>& OutModules, TArray<int>& OutMeshSetOffset) {
		for (FMeshModulesSet* MeshSet : MeshSets)
		{
			OutMeshSetOffset.Push(OutModules.Num());
			for (UStaticMesh* SMesh : MeshSet->Meshes)
				OutModules.Push({ SMesh, MeshSet->Type });
		}
		};

	TArray<FMeshModule> Modules;
	TArray<int> ModuleSetsOffsets;
	MakeMeshSetsModules(MeshSets, Modules, ModuleSetsOffsets);

	/*TArray<FVector> Bounds;
	GetMeshBounds(Meshes, Bounds);*/
	/*if (Bounds.IsEmpty())
		return;*/

	TArray<FVector> Bounds;
	for (int i = 0; i < Modules.Num(); i++)
		Bounds.Push(Modules[i].StaticMesh->GetBoundingBox().GetSize());
	if (Bounds.IsEmpty())
		return;

	double ScaleX = GetBestFitScale(Bounds, AxisX.Length(), 0);
	double ScaleY = GetBestFitScale(Bounds, AxisY.Length(), 1);

	TArray<double> RowsHeight;
	for (int i = 0; i < Dimensions.Y; i++)
	{
		double RowHeight = 0.0;
		for (int j = 0; j < Dimensions.X; j++)
		{
			int Index = i * Dimensions.X + j;
			if (Bounds[Index].Z > RowHeight)
				RowHeight = Bounds[Index].Y;
		}
		RowsHeight.Push(RowHeight);
	}

	UDynamicMesh* CurrMesh = AllocateComputeMesh();
	//UDynamicMesh* ResultMesh = AllocateComputeMesh();
	FTransform Transform = GetActorTransform();

	const TArray<FVector2d> Points = ObbPoly.GetVertices();

	FVector2d DirX = AxisX.GetSafeNormal();
	FVector2d DirY = AxisY.GetSafeNormal();

	//FTransform BoundsTransform(FV3(DirX).Rotation());

	int CurrMeshIdx = UKismetMathLibrary::RandomInteger(Modules.Num());
	FMeshModule& MeshModule = Modules[CurrMeshIdx];
	if (MeshModule.StaticMesh && MeshSelection.Contains(MeshModule.StaticMesh))
	{
		UGeometryScriptLibrary_MeshDecompositionFunctions::CopyMeshSelectionToMesh(
			MeshModulesPalette, CurrMesh, MeshSelection[MeshModule.StaticMesh], CurrMesh, false, false);
	}

	double CurrY = 0.0;
	int StepY = 0;
	while (CurrY < AxisY.Length())
	{
		int StepX = 0;
		double CurrX = 0.0;
		while (CurrX < AxisX.Length())
		{
			//int CurrMeshIdx = StepX % Dimensions.X;

			//CurrMesh = Meshes[CurrMeshIdx];			

			FVector2d Pos = DirX * CurrX + DirY * CurrY;

			FVector Location(Pos, Height);
			Location = FV3(Points[0]) + Location;

			const FVector& MeshBounds = Bounds[CurrMeshIdx];

			TArray<FVector2d> BoundsPoints{
				FVector2d::ZeroVector,
				DirX * MeshBounds.X,
				DirX * MeshBounds.X + DirY * MeshBounds.Y,
				DirY * MeshBounds.Y
			};
			FPolygon2d MeshPoly(BoundsPoints);
			/*MeshPoly.Transform([&BoundsTransform](const FVector2d& V) {
				return FVector2d(BoundsTransform.TransformPosition(FV3(V)));
				});*/
			MeshPoly.Translate(FVector2d(Location));

			/*if (StairwaysNum == -1 || (StepX == StairwaysNum && StepY == ElevatorsNum))
			{
				DebugDrawPoints(GetWorld(), MeshPoly.GetVertices(), FColor::Red);
			}*/

			if (Poly.Overlaps(MeshPoly))
			{
				FGeometryScriptAppendMeshOptions AppendOptions;
				UGeometryScriptLibrary_MeshBasicEditFunctions::AppendMesh(
					TargetMesh, CurrMesh, FTransform(FV3(DirY).Rotation(), Location), true, AppendOptions
				);
			}
			StepX += 1;
			CurrX += Bounds[CurrMeshIdx].X;
		}
		CurrY += RowsHeight[StepY % Dimensions.Y];
		StepY += 1;
	}

	// Make a temp mesh to carve the floor form from the boudning box
	float CarveMeshHeight = 1000.0;

	UDynamicMesh* CarveFloorMesh = AllocateComputeMesh();
	FGeometryScriptPrimitiveOptions PrimitiveOptions;
	EGeometryScriptPrimitiveOriginMode Origin = EGeometryScriptPrimitiveOriginMode::Base;
	UGeometryScriptLibrary_MeshPrimitiveFunctions::AppendSimpleExtrudePolygon(
		CarveFloorMesh, PrimitiveOptions, FTransform(FVector(0, 0, CarveMeshHeight * -0.5)), Poly.GetVertices(), CarveMeshHeight, 0
	);

	// Self Union floor (or not?)
	FGeometryScriptMeshSelfUnionOptions SelfUnionOptions;
	SelfUnionOptions.bFillHoles = false;
	SelfUnionOptions.bSimplifyOutput = false;
	UGeometryScriptLibrary_MeshBooleanFunctions::ApplyMeshSelfUnion(TargetMesh, SelfUnionOptions);

	// Cut-off outside poly part
	FGeometryScriptMeshBooleanOptions MeshBooleanOptions;
	MeshBooleanOptions.bSimplifyOutput = false;
	MeshBooleanOptions.bFillHoles = false;
	UGeometryScriptLibrary_MeshBooleanFunctions::ApplyMeshBoolean(
		TargetMesh,
		Transform,
		CarveFloorMesh,
		Transform,
		EGeometryScriptBooleanOperation::Intersection,
		MeshBooleanOptions
	);

	ReleaseComputeMesh(CurrMesh);
	ReleaseComputeMesh(CarveFloorMesh);
	return;
}

void AModularBuilding::InitializeMeshModules()
{
	if (!MeshModulesPalette)
		MeshModulesPalette = AllocateComputeMesh();

	MeshModulesPalette->Reset();
	MeshSelection.Reset();
	MeshModules.Reset();

	UDynamicMesh* CopyMesh = AllocateComputeMesh();
	TArray<UMaterialInterface*> Materials;

	int NumMeshes = 0;
	for (int i = 0; i < MeshModuleSets.Num(); i++)
		NumMeshes += MeshModuleSets[i].Meshes.Num();
	MeshSelection.Reserve(NumMeshes);

	// Copy all static meshes into one big dynamic mesh. Remap all materials
	for (int i = 0; i < MeshModuleSets.Num(); i++)
	{
		FMeshModulesSet& MeshSet = MeshModuleSets[i];
		if (MeshSet.Meshes.Num() == 0)
		{
			UE_LOG(LogTemp, Warning, TEXT("Meshset %d empty"), i);
			continue;
		}

		/*int X = MeshSet.Dimensions.X;
		int Y = MeshSet.Dimensions.Y;
		if (X == 0 || X * Y != MeshSet.Meshes.Num())
		{
			X = MeshSet.Meshes.Num();
			Y = 1;
			if (X != 0)
				UE_LOG(LogTemp, Warning, TEXT("Invalid meshset size"));
		}*/
		//MeshSetOffset.Append({ DynamicMeshes.Num(), X, Y });		

		for (int j = 0; j < MeshSet.Meshes.Num(); j++)
		{
			UStaticMesh* SMesh = MeshSet.Meshes[j];

			// If we already have corresponding dynamic mesh			
			if (MeshSelection.Contains(SMesh))
			{
				/*FMeshModule MeshModule;
				MeshModule.StaticMesh = SMesh;
				MeshModule.Type = MeshSet.Type;*/
				//MeshModule.Selection = &MeshSelection[SMesh];

				/*bool bIsEmpty = false;
				UGeometryScriptLibrary_MeshSelectionQueryFunctions::GetMeshSelectionBoundingBox(
					MeshModulesPalette, MeshSelection[SMesh], MeshModule.BBox, bIsEmpty
				);*/

				//MeshModules.Push(MeshModule);
				continue;
			}

			CopyMesh->Reset();

			// Remap-combine all materials(and try to not remap already remapped)
			FGeometryScriptCopyMeshFromAssetOptions AssetOptions;
			AssetOptions.bApplyBuildSettings = false;
			FGeometryScriptMeshReadLOD RequestedLOD;
			EGeometryScriptOutcomePins Outcome;
			UGeometryScriptLibrary_StaticMeshFunctions::CopyMeshFromStaticMesh(SMesh, CopyMesh, AssetOptions, RequestedLOD, Outcome);

			TArray<int> MatIndices;
			TArray<UMaterialInterface*> SMeshMats;
			TArray<FName> MaterialSlotNames;
			UGeometryScriptLibrary_StaticMeshFunctions::GetSectionMaterialListFromStaticMesh(SMesh, RequestedLOD, SMeshMats, MatIndices,
#if ENGINE_MAJOR_VERSION >= 5 && ENGINE_MINOR_VERSION > 3
				MaterialSlotNames,
#endif
				Outcome);

			bool bHasMatIds;
			FGeometryScriptIndexList MatIdList;
			UGeometryScriptLibrary_MeshMaterialFunctions::GetAllTriangleMaterialIDs(CopyMesh, MatIdList, bHasMatIds);
			TArray<int>& List = *MatIdList.List.Get();
			for (int k = 0; k < List.Num(); k++)
				List[k] = 1000 + List[k];

			for (int k = 0; k < SMeshMats.Num(); k++)
			{
				UMaterialInterface* Mat = SMeshMats[k];
				int OldId = k;// MatIndices[k];
				int NewId = Materials.AddUnique(Mat);
				if (NewId != OldId)
				{
					for (int l = 0; l < List.Num(); l++)
						if (List[l] == 1000 + OldId) List[l] = NewId;
				}
			}

			for (int k = 0; k < List.Num(); k++)
				List[k] = List[k] >= 1000 ? List[k] - 1000 : List[k];

			UGeometryScriptLibrary_MeshMaterialFunctions::SetAllTriangleMaterialIDs(CopyMesh, MatIdList);

			// Store selection of each part of the dynamic mesh
			FGeometryScriptMeshSelection SelectionAll;
			UGeometryScriptLibrary_MeshSelectionFunctions::CreateSelectAllMeshSelection(MeshModulesPalette, SelectionAll);

			FGeometryScriptAppendMeshOptions AppendOptions;
			UGeometryScriptLibrary_MeshBasicEditFunctions::AppendMesh(MeshModulesPalette, CopyMesh, FTransform(), true, AppendOptions);

			FGeometryScriptMeshSelection SelectionAppended;
			UGeometryScriptLibrary_MeshSelectionFunctions::InvertMeshSelection(MeshModulesPalette, SelectionAll, SelectionAppended);

			MeshSelection.Add({ SMesh, SelectionAppended });

			//FMeshModule MeshModule;
			//MeshModule.StaticMesh = SMesh;
			//MeshModule.Type = MeshSet.Type;
			////MeshModule.Selection = &MeshSelection[SMesh];

			//bool bIsEmpty = false;
			//UGeometryScriptLibrary_MeshSelectionQueryFunctions::GetMeshSelectionBoundingBox(
			//	MeshModulesPalette, SelectionAppended, MeshModule.BBox, bIsEmpty
			//);
			//
			//MeshModules.Push(MeshModule);
		}
	}

	DynamicMeshComponent->ConfigureMaterialSet(Materials);
	ReleaseComputeMesh(CopyMesh);
}

void AModularBuilding::Initialize(const FBuildingParameters& InBuildingParameters)
{


}

void AModularBuilding::LoadMeshModules(const TArray<UStaticMesh*>& StaticMeshes, TArray<UDynamicMesh*>& DynMeshes, bool bReset)
{
	if (bReset)
	{
		for (int i = 0; i < DynMeshes.Num(); i++)
			ReleaseComputeMesh(DynMeshes[i]);
		DynMeshes.Reset(StaticMeshes.Num());
	}

	for (int i = 0; i < StaticMeshes.Num(); i++)
	{
		UStaticMesh* SMesh = StaticMeshes[i];
		UDynamicMesh* DMesh = DynMeshes.Add_GetRef(AllocateComputeMesh());

		FGeometryScriptCopyMeshFromAssetOptions AssetOptions;
		FGeometryScriptMeshReadLOD RequestedLOD;
		EGeometryScriptOutcomePins Outcome;
		UGeometryScriptLibrary_StaticMeshFunctions::CopyMeshFromStaticMesh(SMesh, DMesh, AssetOptions, RequestedLOD, Outcome);

		//UE_LOG(LogTemp, Warning, TEXT("%d -- %s"), i, *SMesh->GetName());		
	}
}

bool AModularBuilding::ValidateBuilding()
{
	return Building != nullptr;
}

bool AModularBuilding::ValidateRegions(const TArray<FRegion*>& Regions)
{
	//bool Valid = true;
	//const double AreaErrTh = 0.1f;
	//
	//for (int i = 0; i < Regions.Num(); i++)
	//{
	//	FRegion* Region = Regions[i];
	//	if (Region->Type != ERegionType::Region)
	//		continue;

	//	if (Region->Poly.Area() < MinRegionArea)
	//	{
	//		UE_LOG(LogTemp, Warning, TEXT("Region %d is too small (%.1f < %.1f)"), i, Region->Poly.Area(), MinRegionArea);
	//		//Valid = false;
	//	}

	//	for (int j = 0; j < Region->Poly.VertexCount(); j++)
	//	{
	//		double SegLen = Region->Poly.Segment(j).Length();
	//		if (SegLen < 100.0)
	//		{
	//			UE_LOG(LogTemp, Warning, TEXT("Region %d too short wall segment at %d (%.1f)"), i, j, SegLen);
	//		}
	//	}

	//	if (Region->SubRegions.IsEmpty())		
	//	{
	//		UE_LOG(LogTemp, Warning, TEXT("Region %d has no sub-regions"), i);
	//		Valid = false;
	//	}
	//	else
	//	{
	//		// Make sure sub-regions have Neighbours set
	//		for (int j = 0; j < Region->SubRegions.Num(); j++)
	//		{
	//			if (FRegion* SubRegion = Region->SubRegions[j])
	//			{
	//				for (FRegion* Neighbour : SubRegion->Neighbours)
	//				{
	//					if (!Neighbour)
	//					{
	//						UE_LOG(LogTemp, Warning, TEXT("Invalid Neighbour at Region %d SubRegion %d"), i, j);
	//						Valid = false;
	//					}
	//				}
	//			}
	//			else
	//			{
	//				UE_LOG(LogTemp, Warning, TEXT("Invalid Sub-Region"), i, j);
	//				Valid = false;
	//			}
	//		}

	//		// Make sure the whole region was split to subregions
	//		double SubregionsArea = 0.0;
	//		for (FRegion* SubRegion : Region->SubRegions)
	//		{
	//			SubregionsArea += SubRegion->Poly.Area();
	//		}

	//		double Diff = FMath::Abs(Region->Poly.Area() - SubregionsArea);
	//		double Err = Diff / Region->Poly.Area();
	//		if (Err > AreaErrTh)
	//		{
	//			UE_LOG(LogTemp, Warning, TEXT("Region/sub-regions area mismatch at region %d. Area diff: %.1f (%.1f%%)"),
	//				i, Diff, Err * 100.0);
	//			Valid = false;
	//		}
	//	}
	//	

	//	if (Region->Neighbours.IsEmpty())
	//	{
	//		UE_LOG(LogTemp, Warning, TEXT("Region %d has no Neighbours set"), i);
	//		Valid = false;
	//	}
	//	else
	//	{
	//		// Make sure we have all the Neighbours set
	//		bool bHasHallNeighbour = false;
	//		for (int j = 0; j < Region->Neighbours.Num(); j++)
	//		{
	//			const FRegion* Neighbour = Region->Neighbours[j];
	//			if (!Neighbour)
	//			{
	//				const FSegment2d& Seg = Region->Poly.Segment(j);

	//				UKismetSystemLibrary::DrawDebugLine(GetWorldObject(), FV3(Seg.StartPoint()), FV3(Seg.EndPoint()), FColor::Magenta, 10, 40);

	//				UE_LOG(LogTemp, Warning, TEXT("Invalid Neighbour at Region %d Segment %d"), i, j);
	//				Valid = false;
	//				continue;
	//			}
	//			if (Neighbour->Type == ERegionType::Hall)
	//				bHasHallNeighbour = true;
	//		}
	//		if (!bHasHallNeighbour)
	//		{
	//			UE_LOG(LogTemp, Warning, TEXT("Region %d has no hall Neighbours"), i);
	//		}
	//	}		
	//
	//}

	//// Duplicate points
	//for (int i = 0; i < Regions.Num(); i++)
	//{
	//	if (FRegion* Reg = Regions[i])
	//	{
	//		const TArray<FVector2d>& Points = Reg->Poly.GetVertices();
	//		for (int j = 0; j < Points.Num(); j++)
	//		{
	//			for (int k = 0; k < Points.Num(); k++)
	//			{
	//				if (Points[j].Equals(Points[k], 1.0))
	//				{
	//					if (k != j)
	//					{
	//						UE_LOG(LogTemp, Warning, TEXT("Duplicate point at Region %d Points %d %d (%.3f)"), 
	//							i, j, k, FVector2d::Distance(Points[j], Points[k]));
	//					}
	//				}
	//			}
	//		}
	//	}
	//}

	//return Valid;
	return true;
}

bool AModularBuilding::ValidateBuildingParameters()
{
	//todo
	return true;
}

void AModularBuilding::Destroyed()
{
	if (!GetName().StartsWith("REINST_"))
	{
		Reset();
	}
}

void AModularBuilding::Reset()
{
	if (Building)
	{
		int Num = Building->NeighboursRanges.Num();
		for (int i = Num - 1; i >= 0; i--)
		{
			FRegion* Reg = Building->NeighboursRanges[i].Get<0>();
			Building->NeighboursRanges.RemoveAt(i);
			delete Reg;
		}
		delete Building;
		Building = nullptr;
	}

	ReleaseAllComputeMeshes();
}

void AModularBuilding::Stats()
{
	if (!Building)
	{
		UE_LOG(LogTemp, Log, TEXT("No building"));
		return;
	}

	if (ActiveRegion == -1)
	{
		UE_LOG(LogTemp, Log, TEXT("Building Parameters:"));
		UE_LOG(LogTemp, Log, TEXT("\tArea:%10.2f"), Building->Poly.Area() * 1e-6);
		UE_LOG(LogTemp, Log, TEXT("\tPoints:%10d"), BuildingParameters.Contour.Num());
		UE_LOG(LogTemp, Log, TEXT("\tLevels:%10d"), BuildingParameters.LevelsHeights.Num());
		UE_LOG(LogTemp, Log, TEXT("\tHeight:%10.2f"), BuildingParameters.BuildingHeight);
		UE_LOG(LogTemp, Log, TEXT("\tMeshModules:%10d"), BuildingParameters.Meshes.Num());

		UE_LOG(LogTemp, Log, TEXT("\tEntrances:"));
		for (int i = 0; i < BuildingParameters.EntrancePoints.Num(); i++)
		{
			FVector V = BuildingParameters.EntrancePoints[i].GetLocation();
			UE_LOG(LogTemp, Log, TEXT("\t%d : FVector(%.3f, %.3f, %.3f)"), i, V.X, V.Y, V.Z);
		}

		return;
	}

	TArray<FRegion*> Regions;
	FindRegions(ActiveLevel, ActiveRegion, Regions);
	if (Regions.IsEmpty())
		Building->GetAllSubRegions(Regions);

	if (!Regions.IsEmpty())
	{
		FRegion* Region = Regions[0];

		UEnum* RegionTypeEnum = FindObject<UEnum>(nullptr, TEXT("/Script/CityBuilderRuntime.ERegionType"), true);
		if (!RegionTypeEnum)
			return;

		FString RegionTypeName = RegionTypeEnum->GetNameStringByIndex((int)Region->Type);

		UE_LOG(LogTemp, Log, TEXT("Region %d \"%s\" (%s):"), ActiveRegion, *Region->Name.ToString(), *RegionTypeName);

		UE_LOG(LogTemp, Log, TEXT("\tArea:%10.2f"), Region->Poly.Area() * 1e-6);
		UE_LOG(LogTemp, Log, TEXT("\tPerimeter:%.2f"), Region->Poly.Perimeter());
		UE_LOG(LogTemp, Log, TEXT("\tPoints:%10d"), Region->Poly.VertexCount());

		UE_LOG(LogTemp, Log, TEXT("\tVertices:"));
		for (FVector2d Point : Region->Poly.GetVertices())
		{
			UE_LOG(LogTemp, Log, TEXT("\t\tFVector2d(%.4f %.4f)"), Point.X, Point.Y);
		}

		UE_LOG(LogTemp, Log, TEXT("\tSubregions:"));
		for (int i = 0; i < Region->SubRegions.Num(); i++)
		{
			if (FRegion* SubReg = Region->SubRegions[i])
			{
				FString TypeName = RegionTypeEnum->GetNameStringByIndex((int)SubReg->Type);
				UE_LOG(LogTemp, Log, TEXT("\t%d: %s"), i, *TypeName);
			}
			else
			{
				UE_LOG(LogTemp, Log, TEXT("\t%d: NULL"), i);
			}
		}

		UE_LOG(LogTemp, Log, TEXT("Region %d %s (%s) Neighbours:"), ActiveRegion, *RegionTypeName, *Region->Name.ToString());
		for (int i = 0; i < Region->NeighboursRanges.Num(); i++)
		{
			if (FRegion* Neighbour = Region->NeighboursRanges[i].Get<0>())
			{
				FDoubleRange& Range = Region->NeighboursRanges[i].Get<1>();
				FString TypeName = RegionTypeEnum->GetNameStringByIndex((int)Neighbour->Type);
				double RangeV[]{
					Range.HasLowerBound() ? Range.GetLowerBoundValue() : -1.0,
					Range.HasUpperBound() ? Range.GetUpperBoundValue() : -1.0
				};
				UE_LOG(LogTemp, Log, TEXT("\t%d: %s %.1f %.1f"), i, *TypeName, RangeV[0], RangeV[1]);
			}
			else
			{
				UE_LOG(LogTemp, Log, TEXT("\t%d: NULL"), i);
			}
		}

		if (Region->Parent)
		{
			FString ParentTypeName = RegionTypeEnum->GetNameStringByIndex((int)Region->Parent->Type);
			UE_LOG(LogTemp, Log, TEXT("Region (%s) parent: %s (%s)"),
				*Region->Name.ToString(), *ParentTypeName, *Region->Parent->Name.ToString());
		}
		else
		{
			UE_LOG(LogTemp, Log, TEXT("Region has no parent."));
		}


		UEnum* ModuleTypeEnum = FindObject<UEnum>(nullptr, TEXT("/Script/CityBuilderRuntime.EMeshModuleType"), true);

		UE_LOG(LogTemp, Log, TEXT("Region ranges: %d "), Region->MeshModulesRanges.Num());
		for (int i = 0; i < Region->MeshModulesRanges.Num(); i++)
		{
			FString ModuleTypeName = ModuleTypeEnum->GetNameStringByIndex((int)Region->MeshModulesTypes[i]);

			UE_LOG(LogTemp, Log, TEXT("%d (%.1f %.1f) (%s)"),
				i, Region->MeshModulesRanges[i].GetLowerBoundValue(), Region->MeshModulesRanges[i].GetUpperBoundValue(), *ModuleTypeName);
		}

	}


}

bool ValidateRegionPlacement(FRegion* NewRegion, FRegion* Building)
{
	if (!NewRegion || !Building)
		return false;

	// Cannot overlap siblings		
	for (const FRegion* Reg : NewRegion->Parent->SubRegions)
	{
		if (Reg == NewRegion)
			continue;
		if (Reg->Poly.Overlaps(NewRegion->Poly))
			return false;
	}

	// Cannot intersect building
	if (NewRegion->Poly.Intersects(Building->Poly))
		return false;

	/*const TArray<FVector2d>& BuilingPoints = Building->Poly.GetVertices();
	TArray<FVector2d> Points = NewRegion->Poly.GetVertices();
	double MaxTraceLen = Building->Poly.Bounds().DiagonalLength() * 2.0;

	FVector2d DirX = (Points[3] - Points[0]).GetSafeNormal();
	FVector2d DirY = (Points[1] - Points[0]).GetSafeNormal();

	// Check if we have enough space to make the region
	FSegment2d TraceSeg;
	FSegmentPoint Isec1, Isec2;
	TraceSeg = FSegment2d(Points[0], Points[0] + DirY * MaxTraceLen);
	bool bIsec1 = FindFirstPolySegmentIntersection(BuilingPoints, TraceSeg, Isec1);
	TraceSeg = FSegment2d(Points[3], Points[3] + DirY * MaxTraceLen);
	bool bIsec2 = FindFirstPolySegmentIntersection(BuilingPoints, TraceSeg, Isec2);
	check(bIsec1 && bIsec2);

	// Distance to outer wall
	double Len1 = (Isec1.Pos - Points[1]).Length();
	double Len2 = (Isec2.Pos - Points[2]).Length();

	// Snap region to the next wall if it's too close
	const double SnapDist = Size.Y + Size.Y * 0.5;
	if (Len1 < SnapDist && Len2 < SnapDist)
	{
		Points[1] = Isec1.Pos;
		Points[2] = Isec2.Pos;
		NewRegion->Poly.SetVertices(Points);
	}*/

	// TODO: Snap to closest segment end,
	// lerp direction with Neighbour segment,
	// add more intersection checks

	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////

void AModularBuilding::MakeDummyWindowsPositions(const FRegion* Level, TArray<FDoubleRange>& WindowsRanges)
{
	// Generate windows modules for main regions.
	// We take windows positions for all regions from Building region, 
	// so we have to generate modules for it first.

	const TArray<ERegionType> OutdoorTypes
	{
		ERegionType::Street,
		ERegionType::Backyard,
		ERegionType::Building
	};

	// Find all valid MeshSets
	TArray<FMeshModulesSet*> ValidMeshSets;
	for (int i = 0; i < MeshModuleSets.Num(); i++)
	{
		if (!MeshModuleSets[i].Meshes.Num())
			continue;

		bool bValidMeshSet = true;
		for (int j = 0; j < MeshModuleSets[i].Meshes.Num(); j++)
		{
			if (!MeshModuleSets[i].Meshes[j] || !MeshModuleSets[i].bEnabled)
			{
				bValidMeshSet = false;
				break;
			}

			MeshModuleSets[i].Meshes[j]->WaitForPendingInitOrStreaming();
		}

		if (bValidMeshSet)
			ValidMeshSets.Push(&MeshModuleSets[i]);
	}

	TArray<FMeshModulesSet*> WallSets = ValidMeshSets.FilterByPredicate([&](FMeshModulesSet* MeshSet) {
		return MeshSet->Appearance.Contains(ERegionType::Building) && (MeshSet->Type == EMeshModuleType::Wall || MeshSet->Type == EMeshModuleType::Window);
		});

	TArray<FRegion*> MainRegions = Level->SubRegions.FilterByPredicate([](const FRegion* Region) {
		return Region->Type == ERegionType::Region;
		});

	TArray<FMeshModule> Modules;
	TArray<int> ModuleSetOffset;
	MakeMeshSetsModules(WallSets, Modules, ModuleSetOffset);

	for (int i = 0; i < MainRegions.Num(); i++)
	{
		FRegion* Region = MainRegions[i];
		FModuleSequencePlacementParameters WallsParams;

		int LevelIdx = -1;
		if (Region->Parent)
			LevelIdx = Building->SubRegions.IndexOfByKey(Region->Parent);
		if (BuildingParameters.LevelsHeights.IsValidIndex(LevelIdx))
			WallsParams.Height = BuildingParameters.LevelsHeights[LevelIdx];

		TArray<FDoubleRange> OuterRanges;
		for (auto& RP : Region->NeighboursRanges)
		{
			FRegion* Neighbour = RP.Get<0>();
			if (OutdoorTypes.Contains(Neighbour->Type))
			{
				OuterRanges.Push(RP.Get<1>());
			}
		}

		RangesJoin(OuterRanges);
		//check(!OuterRanges.IsEmpty());
		if (OuterRanges.IsEmpty())
			continue;

		// Make windows modules for the region
		TArray<FMeshModule> RegionModules;
		TArray<FDoubleRange> RegionRanges;

		MakeRegionWallsModulesSequence(Region, OuterRanges[0], Modules, ModuleSetOffset, WallSets, WallsParams, RegionModules, RegionRanges);

		// Copy windows modules from main region to building region
		for (int j = 0; j < RegionModules.Num(); j++)
		{
			if (RegionModules[j].Type == EMeshModuleType::Window)
			{
				Region->MeshModulesTypes.Push(EMeshModuleType::Window);
				Region->MeshModulesRanges.Push(RegionRanges[j]);
			}
		}


		TArray<EMeshModuleType> ModulesTypes;
		GetOverlappingMeshModulesRanges(Level, Region, ModulesTypes, WindowsRanges);


	}
}

FRegion* AModularBuilding::MakeFloorPlan(const FFLoorPlanGenerationParameters& Parameters)
{
	FRegion* Level = new FRegion(Parameters.Poly.GetVertices(), ERegionType::Level);
	Level->Parent = Building;
	Building->SubRegions.Push(Level);

	int LevelIdx = Building->SubRegions.Num() - 1;

	Level->NeighboursRanges = Building->NeighboursRanges;

	for (FRegion* Region : Parameters.CopyRegions)
	{
		FRegion* NewReg = new FRegion(Region->Poly.GetVertices(), Region->Type);
		NewReg->Parent = Level;
		//NewReg->NeighboursRanges = Region->NeighboursRanges;
		Level->SubRegions.Push(NewReg);
	}

	// Make main hall region	
	FRegion* MainHall = nullptr;
	FRegion* const* ExistingHall = Level->SubRegions.FindByPredicate([](FRegion* Reg) { return Reg->Type == ERegionType::Hall; });
	if (ExistingHall)
	{
		MainHall = *ExistingHall;
	}
	else
	{
		// Find centerline of the contour with straight skeleton
		SSkeleton SSKel;
		SSKel.World = GetWorld();
		SSKel.Init(Parameters.Poly.GetVertices());
		SSKel.Rebuild();

		// Loop inset - expand walls from centerline until enough space to place an entrance reached
		const float MinWallLen = Parameters.MinHallWidth;
		const float MinWallsLen = (Parameters.MinHallWidth) * 4;
		const float Inset = 0.8f;
		const float MinInset = 0.5f;
		const float TraceStepSize = 0.05f;
		int NumSteps = FMath::RoundToInt((Inset - MinInset) / TraceStepSize);
		double WallsLen = 0.0;

		TArray<TTuple<FResultEdge*, FVector2d>> InsetResult;
		TArray<FVector2d> InsetPoints;
		for (int i = 0; i < NumSteps; i++)
		{
			WallsLen = 0.0;
			InsetResult.Reset(Parameters.Poly.VertexCount());
			InsetPoints.Reset(Parameters.Poly.VertexCount());
			SSKel.Inset(Inset - i * TraceStepSize, InsetResult);
			for (int j = 0; j < InsetResult.Num(); j++)
			{
				InsetPoints.Push(InsetResult[j].Get<1>());
			}
			RemoveDuplicatePoints(InsetPoints);

			for (int j = 0; j < InsetPoints.Num(); j++)
			{
				int JNext = (j + 1) % InsetPoints.Num();
				FVector2d A = InsetPoints[j];
				FVector2d B = InsetPoints[JNext];
				double WallLen = (A - B).Length();
				if (WallLen < MinWallLen)
					break;

				WallsLen += (A - B).Length();
			}

			if (WallsLen >= MinWallsLen)
				break;
		}

		if (WallsLen < MinWallsLen)
		{
			UE_LOG(LogTemp, Warning, TEXT("Not enough space to make entrance at \"%s\""), *GetName());
		}

		// Make main hall region
		TArray<FVector2d> MainHallPoints;
		for (int i = 0; i < InsetPoints.Num(); i++)
			MainHallPoints.Push(InsetPoints[i]);
		MainHall = new FRegion(MainHallPoints, ERegionType::Hall);
		MainHall->Parent = Level;
		Level->SubRegions.Push(MainHall);
	}

	// Make entrance regions 
	TArray<FRegion*> EntranceRegions;
	if (!Parameters.EntrancePoints.IsEmpty())
	{
		TArray<FEntrance> EntrancePaths;
		FindEntrancePaths(Level, MainHall, Parameters.EntrancePoints, EntrancePaths);

		EntrancePaths.Sort([](const FEntrance& E1, const FEntrance& E2) {
			return (E1.Inner.Extent + E1.Inner.Segment) > (E2.Inner.Extent + E2.Inner.Segment);
			});

		MakeEntranceRegions(Level, MainHall, EntrancePaths, EntranceRegions);

		// TEMP Remove overlapping entrances 
		for (int i = EntranceRegions.Num() - 1; i >= 0; i--)
		{
			FRegion* EntRegA = EntranceRegions[i];
			for (int j = 0; j < EntranceRegions.Num(); j++)
			{
				FRegion* EntRegB = EntranceRegions[j];
				if (EntRegA == EntRegB)
					continue;

				if (EntRegA->Poly.Overlaps(EntRegB->Poly))
				{
					UE_LOG(LogTemp, Error, TEXT("Entrance %d is overlapping %d"), i, j);

					EntranceRegions.RemoveAt(i);
					i--;

					delete EntRegA;
					EntRegA = nullptr;
					break;
				}
			}
		}

		Level->SubRegions.Append(EntranceRegions);
		for (FRegion* EntReg : EntranceRegions)
			EntReg->Parent = Level;
	}

	// Place stairways	
	TArray<FRegion*> StairsRegions;
	if (Parameters.NumStairways > 0)
	{
		FRegionsPlacementParameters StairwaysParams;
		StairwaysParams.NumRegions = Parameters.NumStairways;
		for (const FVector& V : StairwaysDimensions)
			StairwaysParams.Dimensions.Push(FVector2d(V));

		MakeRegionsOnBorder(MainHall, StairwaysParams, StairsRegions, ValidateRegionPlacement);

		for (FRegion* Reg : StairsRegions)
		{
			Reg->Type = ERegionType::Stairs;
			Reg->Parent = Level;
		}
		Level->SubRegions.Append(StairsRegions);
	}

	// Place elevators	
	TArray<FRegion*> ElevatorsRegions;
	if (Parameters.NumElevators > 0)
	{
		FRegionsPlacementParameters ElevatorsParams;
		ElevatorsParams.NumRegions = Parameters.NumElevators;
		for (const FVector& V : ElevatorsDimensions)
			ElevatorsParams.Dimensions.Push(FVector2d(V));

		MakeRegionsOnBorder(MainHall, ElevatorsParams, ElevatorsRegions, ValidateRegionPlacement);
		for (FRegion* Reg : ElevatorsRegions)
		{
			Reg->Type = ERegionType::Elevator;
			Reg->Parent = Level;
		}
		Level->SubRegions.Append(ElevatorsRegions);
	}

	TArray<FRegion*> MainRegions;
	MakeMainRegions(Level, MainRegions);

	TArray<FRegion*> MainRegionsNeighbours;
	MainRegionsNeighbours.Append(OutdoorRegions);
	MainRegionsNeighbours.Append({ Level, Building });
	MainRegionsNeighbours.Append(Level->SubRegions);
	for (FRegion* Region : MainRegions)
	{
		Region->FindNeighboursRanges(&MainRegionsNeighbours);
	}

	TArray<FDoubleRange> WindowsRanges;
	MakeDummyWindowsPositions(Level, WindowsRanges);

	// Make sub-regions
	TArray<FRegion*> SubRegions;
	for (FRegion* Region : MainRegions)
	{
		MakeSubRegions(Region, &WindowsRanges, false);
		SubRegions.Append(Region->SubRegions);

		// Copy windows modules from main region to sub-regions
		for (FRegion* SubReg : Region->SubRegions)
		{
			GetOverlappingMeshModulesRanges(SubReg, Region, SubReg->MeshModulesTypes, SubReg->MeshModulesRanges, 0.8);
		}
	}

	// Setup Neighbours
	TArray<FRegion*> LevelRegions;
	Level->GetAllSubRegions(LevelRegions);
	TArray<FRegion*> Neighbours;
	Neighbours.Append(LevelRegions);
	for (auto& RP : Building->NeighboursRanges)
	{
		Neighbours.Push(RP.Get<0>());
	}
	for (FRegion* Region : LevelRegions)
	{
		Region->FindNeighboursRanges(&Neighbours);
	}


	///////////////////////////

	// Setup doors positions
	
	TArray<FMeshModulesSet*> DoorSets = GetValidMeshSets().FilterByPredicate([&](FMeshModulesSet* MeshSet) {
		return MeshSet->Type == EMeshModuleType::Door;
		});
		
	TArray<ERegionType> RegionsWithDoorsTypes;
	for (FDoorsPlacementParameters& DoorsParams : DoorsPlacementParameters)
	{
		RegionsWithDoorsTypes.AddUnique(DoorsParams.Region);
		RegionsWithDoorsTypes.AddUnique(DoorsParams.Neighbour);		
	}

	TArray<FRegion*> RegionsWithDoors;
	Level->GetAllSubRegions(RegionsWithDoors);
	RegionsWithDoors = RegionsWithDoors.FilterByPredicate([&](FRegion* Reg) { 
			return RegionsWithDoorsTypes.Contains(Reg->Type); 
		});
	
	MakeDummyDoorsPositions(RegionsWithDoors, DoorSets);
	return Level;
}

TArray<FMeshModulesSet*> AModularBuilding::GetValidMeshSets() const
{
	TArray<FMeshModulesSet*> MeshSets;
	for (int i = 0; i < MeshModuleSets.Num(); i++)
	{
		if (!MeshModuleSets[i].Meshes.Num())
			continue;
		bool bValidMeshSet = true;
		for (int j = 0; j < MeshModuleSets[i].Meshes.Num(); j++)
		{
			if (!MeshModuleSets[i].Meshes[j] || !MeshModuleSets[i].bEnabled)
			{
				bValidMeshSet = false;
				break;
			}

			MeshModuleSets[i].Meshes[j]->WaitForPendingInitOrStreaming();
		}
		if (bValidMeshSet)
		{
			MeshSets.Push(const_cast<FMeshModulesSet*>(&MeshModuleSets[i]));
		}
	}
	return MeshSets;
}

void AModularBuilding::MakeDummyDoorsPositions(TArray<FRegion*>& Regions, TArray<FMeshModulesSet*>& MeshSets)
{  

	for (FRegion* Region : Regions)
	{		
		// Find door parameters for the region
		TArray<FDoorsPlacementParameters> AllDoorsParams;
		for (FDoorsPlacementParameters& Params : DoorsPlacementParameters)
		{
			if (Params.Region == Region->Type)
				AllDoorsParams.Push(Params);
		}
		
		if (AllDoorsParams.IsEmpty())		
			continue;		
		FDoorsPlacementParameters& Params = AllDoorsParams[0];

		// Get all Neighbours
		TArray<FRegion*> Neighbours;
		for (RegionRange& NeighbourRange : Region->NeighboursRanges)		
			Neighbours.AddUnique(NeighbourRange.Get<0>());
				

		FDoubleRange RangeAll(0.0, Region->Poly.Perimeter());
		for (FRegion* Neighbour : Neighbours)
		{
			int DoorsForNeighbour = 0;

			TArray<FMeshModulesSet*> NeighbourMeshSets = MeshSets.FilterByPredicate([&](FMeshModulesSet* MeshSet) {
				return (MeshSet->Appearance.Contains(Region->Type) || MeshSet->Appearance.IsEmpty()) &&
					(MeshSet->NeighbourAppearance.IsEmpty() || MeshSet->NeighbourAppearance.Contains(Neighbour->Type));
				});
			if (NeighbourMeshSets.IsEmpty())
				continue;			
			
			// Get ranges projected to the neighbour
			TArray<TTuple<FDoubleRange, FDoubleRange>> Ranges;
			Region->FindOverlappingRanges(RangeAll, Neighbour, Ranges);
			for (auto& RangePair : Ranges)
			{
				FDoubleRange& RegionRange = RangePair.Get<0>();
				FDoubleRange& NeighbourRange = RangePair.Get<1>();

				// Choose one meshset or spawn all?

				int DoorsForSegment = 0;

				for (FMeshModulesSet* MeshSet : NeighbourMeshSets)
				{
					for (int l = 0; l < MeshSet->Meshes.Num(); l++)
					{
						FVector MeshSize = MeshSet->Meshes[l]->GetBoundingBox().GetSize();
						double RangeSize = RegionRange.Size<double>();
						double RegionRangeCenter = RegionRange.GetLowerBoundValue() + RangeSize * 0.5;
						double NeighbourRangeCenter = NeighbourRange.GetLowerBoundValue() + RangeSize * 0.5;						

						// Ranges have same size
						if (RangeSize < MeshSize.X && !FMath::IsNearlyEqual(RangeSize, MeshSize.X, 1.0))
							continue;
						if (DoorsForNeighbour > Params.MaxDoors)
							break;
						if (DoorsForSegment > Params.MaxDoorsPerWall)
							break;
						
						FDoubleRange RegionDoorRange(RegionRangeCenter - MeshSize.X * 0.5, RegionRangeCenter + MeshSize.X * 0.5);
						FDoubleRange NeighbourDoorRange(NeighbourRangeCenter - MeshSize.X * 0.5, NeighbourRangeCenter + MeshSize.X * 0.5);

						Region->MeshModulesRanges.Push(RegionDoorRange);
						Region->MeshModulesTypes.Push(EMeshModuleType::Door);

						Neighbour->MeshModulesRanges.Push(NeighbourDoorRange);
						Neighbour->MeshModulesTypes.Push(EMeshModuleType::Door);

						DoorsForSegment += 1;
						DoorsForNeighbour += 1;
					}
				}
			}
			
			
			if (!Region->MeshModulesTypes.Contains(EMeshModuleType::Door))
			{
				UE_LOG(LogTemp, Warning, TEXT("Failed to set door at region \"%s\" (%s) neighboor \"%s\" (%s)"),
					*Region->Name.ToString(), *Region->GetTypeName(), *Neighbour->Name.ToString(), *Neighbour->GetTypeName());
			}
		}
	}
}

void AModularBuilding::InteriorTest(FBuildingParameters InParameters)
{
	{
		if (InParameters.Contour.IsEmpty())
		{
			UE_LOG(LogTemp, Error, TEXT("InteriorTest Invalid BuildingParameters: No points"));
			return;
		}
		if (InParameters.Contour.Num() != InParameters.WallTypes.Num())
		{
			UE_LOG(LogTemp, Error, TEXT("InteriorTest Invalid BuildingParameters: WallTypes mismatch"));
			return;
		}
		if (InParameters.Meshes.Num() < 4)
		{
			UE_LOG(LogTemp, Error, TEXT("InteriorTest Invalid BuildingParameters: Not enougth modules set"));
			return;
		}
		if (InParameters.LevelsHeights.Num() < 1)
		{
			UE_LOG(LogTemp, Error, TEXT("InteriorTest BuildingParameters has no levels heights"));
			return;
		}
	}


	Reset();
	InitializeMeshModules();

	/////////// Debug

	TArray<FRegion*> DbgRegions;

	BuildingParameters = InParameters;
	if (false)
	{
		BuildingParameters.EntrancePoints.Reset();
		TArray<FVector> XEntrances =
		{
			// B16 test
			FVector(-79344.445, -8990.151, -100.000),
			FVector(-83124.636, -6200.144, -100.000)

		};
		for (FVector& Entrance : XEntrances)
			BuildingParameters.EntrancePoints.Push(FTransform(Entrance));

		TArray<FVector2d> Stairs = {
			FVector2d(-83134.2522, -7402.8030),
			FVector2d(-83533.0119, -7371.3270),
			FVector2d(-83595.9639, -8168.8463),
			FVector2d(-83197.2043, -8200.3223),
		};
		DbgRegions.Push(new FRegion(Stairs, ERegionType::Stairs, "DgbStairs"));

		TArray<FVector2d> Elevator = {
			FVector2d(-83138.2206, -8286.2791),
			FVector2d(-83123.8139, -8686.0196),
			FVector2d(-82724.0735, -8671.6129),
			FVector2d(-82738.4802, -8271.8724)
		};
		DbgRegions.Push(new FRegion(Elevator, ERegionType::Elevator, "DgbStairs"));

	}

	if (!DbgEntrance.IsEmpty())
	{
		BuildingParameters.EntrancePoints.Reset();
		FTransform Transform = GetActorTransform();
		for (int i = 0; i < DbgEntrance.Num(); i++)
		{
			FVector Point = Transform.TransformPosition(DbgEntrance[i]);
			BuildingParameters.EntrancePoints.Push(FTransform(Point));
			//UKismetSystemLibrary::DrawDebugPoint(GetWorld(), Point)
		}
	}

	///////////////

	TArray<FVector2d> OuterPoints;
	for (FVector& Point : BuildingParameters.Contour)
		OuterPoints.Push(FVector2d(Point));
	RemoveRedundantPoints(OuterPoints);	

	// Bulding's starting Z position	
	for (FVector& Point : BuildingParameters.Contour)
		BuildingStartZ += Point.Z;
	if (!BuildingParameters.Contour.IsEmpty())
		BuildingStartZ /= BuildingParameters.Contour.Num();

	// Each level Z coordinate
	double Height = BuildingStartZ;
	for (double Z : BuildingParameters.LevelsHeights)
	{
		LevelsZ.Push(Height);
		Height += Z;
	}

	// Make Building region		
	Building = new FRegion(OuterPoints, ERegionType::Building, "Building");
	Building->Poly.Simplify();
	if (Building->bReverted)
	{
		Algo::Reverse(BuildingParameters.WallTypes);
		Algo::Rotate(BuildingParameters.WallTypes, 1);
	}

	// Inset building polygon by the outer walls width
	double MaxBuildingWallWidth = 0.0;
	if (BuildingParameters.bInsetContourAuto)
	{
		TArray<FMeshModulesSet> BuildingWallsMeshSets = MeshModuleSets.FilterByPredicate([](const FMeshModulesSet& MeshSet) {
			return MeshSet.Appearance.Contains(ERegionType::Building) && MeshSet.Type == EMeshModuleType::Wall;
			});
		for (FMeshModulesSet& MeshSet : BuildingWallsMeshSets)
		{
			for (UStaticMesh* SM : MeshSet.Meshes)
				MaxBuildingWallWidth = FMath::Max(MaxBuildingWallWidth, SM->GetBoundingBox().GetSize().Y);
		}
	}
	else
	{
		MaxBuildingWallWidth = BuildingParameters.ContourInset;
	}
	Building->Poly.PolyOffset(MaxBuildingWallWidth);

	// Set Building's region wall types 
	double Dist = 0.0;
	TArray<EBuildingSideType>& SideTypes = BuildingParameters.WallTypes;
	for (int i = 0; i < BuildingParameters.WallTypes.Num(); i++)
	{
		int INext = NEXT(i, SideTypes.Num());
		int IPrev = PREV(i, SideTypes.Num());

		if (SideTypes[i] != EBuildingSideType::Primary &&
			(SideTypes[INext] == EBuildingSideType::Primary ||
				SideTypes[IPrev] == EBuildingSideType::Primary))
		{
			SideTypes[i] = EBuildingSideType::Firewall;
		}

		double OutdoorRegWidth = 1000.0;
		FSegment2d Seg = Building->Poly.Segment(i);
		FVector2d Left = Seg.Direction.GetRotated(-90.0).GetSafeNormal();
		TArray<FVector2d> OutdoorRegPoints
		{
			Seg.StartPoint(),
			Seg.EndPoint(),
			Seg.EndPoint() + Left * OutdoorRegWidth,
			Seg.StartPoint() + Left * OutdoorRegWidth
		};
		FRegion* OutdoorReg = new FRegion();
		OutdoorReg->SetPoints(OutdoorRegPoints);

		if (SideTypes[i] == EBuildingSideType::Primary)   OutdoorReg->Type = ERegionType::Street;
		if (SideTypes[i] == EBuildingSideType::Secondary) OutdoorReg->Type = ERegionType::Backyard;
		if (SideTypes[i] == EBuildingSideType::Firewall)  OutdoorReg->Type = ERegionType::Building;

		OutdoorRegions.Push(OutdoorReg);
		Building->NeighboursRanges.Push({ OutdoorReg, FDoubleRange(Dist, Dist + Seg.Length()) });
		Dist += Seg.Length();
	}

	// In case we have one same height parameter for all levels
	if (LevelHeight > 0.0)
	{
		int NumLevels = BuildingParameters.BuildingHeight / LevelHeight;
		BuildingParameters.LevelsHeights.Reset();
		BuildingParameters.LevelsHeights.Init(LevelHeight, NumLevels);
	}

	//////////////////////////////

	int NumLevels = BuildingParameters.LevelsHeights.Num();
	if (!NumLevels)
	{
		UE_LOG(LogTemp, Warning, TEXT("Building parameters - no levels heights."));
		return;
	}


	TArray<ERegionType> CopyRegionTypes
	{
		ERegionType::Stairs,
		ERegionType::Elevator,
		ERegionType::Hall
	};

	TArray<FRegion*>& Levels = Building->SubRegions;
	for (int i = 0; i < NumLevels; i++)
	{
		FFLoorPlanGenerationParameters FloorPlanParams;
		FloorPlanParams.Poly = Building->Poly;
		FloorPlanParams.MinHallWidth = EntranceWidth;

		if (i == 0)
		{
			if (DbgRegions.IsEmpty())
			{
				FloorPlanParams.NumStairways = NumLevels > 2 ? 1 : 0;
				FloorPlanParams.NumElevators = NumLevels > 5 ? 1 : 0;
			}
			else
			{
				for (FRegion* Reg : DbgRegions)
				{
					FloorPlanParams.CopyRegions.Push(Reg);
				}
			}

			for (FTransform& Entrance : BuildingParameters.EntrancePoints)
			{
				FloorPlanParams.EntrancePoints.Push(FVector2d(Entrance.GetLocation()));
			}
		}
		else
		{
			FloorPlanParams.CopyRegions = Levels[0]->SubRegions.FilterByPredicate([&CopyRegionTypes](FRegion* Reg) {
				return CopyRegionTypes.Contains(Reg->Type);
				});
			FloorPlanParams.Windows = Building->MeshModulesRanges;
		}

		FRegion* Level = MakeFloorPlan(FloorPlanParams);

		TArray<FRegion*> LevelRegions;
		Level->GetAllSubRegions(LevelRegions);
		ValidateRegions(LevelRegions);

		//UE_LOG(LogTemp, Warning, TEXT("Level: %d Regions : %d"), i, Level.Num());
	}


	//////////////////////////////////////////////////////////////////////////////////////////////////////
	// Build geometry	

	GeometryTest();

	//ReleaseAllComputeMeshes();
	Stats();

	for (int i = DbgRegions.Num() - 1; i >= 0; i--)
	{
		FRegion* Reg = DbgRegions[i];
		DbgRegions.RemoveAt(i);
		delete Reg;
	}

	return;
}

void AModularBuilding::GeometryTest()
{
	if (!Building)
		return;

	UDynamicMesh* MainMesh = DynamicMeshComponent->GetDynamicMesh();
	MainMesh->Reset();

	// Find all valid MeshSets
	TArray<FMeshModulesSet*> ValidMeshSets;
	for (int i = 0; i < MeshModuleSets.Num(); i++)
	{
		if (!MeshModuleSets[i].Meshes.Num())
			continue;

		bool bValidMeshSet = true;
		for (int j = 0; j < MeshModuleSets[i].Meshes.Num(); j++)
		{
			if (!MeshModuleSets[i].Meshes[j] || !MeshModuleSets[i].bEnabled)
			{
				bValidMeshSet = false;
				break;
			}

			MeshModuleSets[i].Meshes[j]->WaitForPendingInitOrStreaming();
		}

		if (bValidMeshSet)
			ValidMeshSets.Push(&MeshModuleSets[i]);
	}

	// Build geometry for all regions

	TArray<FRegion*> Regions;
	FindRegions(ActiveLevel, ActiveRegion, Regions);
	if (Regions.IsEmpty())
		Building->GetAllSubRegions(Regions);

	// Build only regions specified by type
	if (!IgnoreRegionsTypes.IsEmpty())
	{
		Regions = Regions.FilterByPredicate([this](const FRegion* Region) {
			return !IgnoreRegionsTypes.Contains(Region->Type);
			});
	}

	UDynamicMesh* RegionMesh = AllocateComputeMesh();

	for (int i = 0; i < Regions.Num(); i++)
	{
		RegionMesh->Reset();
		FRegion* Region = Regions[i];

		// Get regions level and floor height
		int Level = -1;
		double CurrLevelHeight = 0.0;
		double LevelZ = 0.0;
		FRegion* Reg = Region;
		while (Reg)
		{
			if (Reg->Type == ERegionType::Level)
			{
				Level = Building->SubRegions.IndexOfByKey(Reg);
				if (BuildingParameters.LevelsHeights.IsValidIndex(Level))
					CurrLevelHeight = BuildingParameters.LevelsHeights[Level];
			}
			Reg = Reg->Parent;
		}
		if (LevelsZ.IsValidIndex(Level))
			LevelZ = LevelsZ[Level];

		TArray<FMeshModulesSet*> RegionSets = ValidMeshSets.FilterByPredicate([&](FMeshModulesSet* MeshSet) {
			return MeshSet->Appearance.Contains(Region->Type) || MeshSet->Appearance.IsEmpty();
			});
		TArray<FMeshModulesSet*> FloorSets = RegionSets.FilterByPredicate([&](FMeshModulesSet* MeshSet) {
			return MeshSet->Type == EMeshModuleType::Floor;
			});



		// Make modules

		EPlacementSide Sides[] = { EPlacementSide::Inside, EPlacementSide::Outside, EPlacementSide::Center };

		TArray<FDoubleRange> RegionWallsRanges[3];
		TArray<FMeshModule> RegionWallsModules[3];
		for (int j = 0; j < 3; j++)
		{
			MakeRegionWallModules(Region, RegionSets, Sides[j], CurrLevelHeight, RegionWallsRanges[j], RegionWallsModules[j]);
		}

		///////////////////////

		// Build geometry				

		FGeometryScriptMeshSelection Selection;
		UGeometryScriptLibrary_MeshSelectionFunctions::CreateSelectAllMeshSelection(RegionMesh, Selection);

		// Get region trnasform

		FTransform RegionTransform{ FTransform::Identity };
		if (LevelsZ.IsValidIndex(Level))
			RegionTransform.SetLocation(FVector(0, 0, LevelsZ[Level]));

		for (int j = 0; j < 3; j++)
		{
			if (!RegionWallsRanges->IsEmpty())
				BuildRegionWallsGeometry(Region, RegionMesh, LevelZ, RegionWallsModules[j], RegionWallsRanges[j]);
		}

		// Generate  floor

		if (Region->Type != ERegionType::Elevator || Level == 0)
		{
			UDynamicMesh* FloorMesh = AllocateComputeMesh();
			FFloorModulesPlacementParameters FloorParams;
			MakeFloorMesh(Region->Poly, 0, FloorMesh, FloorSets, FloorParams);

			if (Region->Type == ERegionType::Stairs)
			{

				// Get Floor mesh height
				/*double FloorHeight = 0.0;
				for (FMeshModulesSet* MeshSet : FloorSets)
				{
					for (UStaticMesh* Mesh : MeshSet->Meshes)
					{
						double MeshHeight = Mesh->GetBoundingBox().GetSize().Z;
						FloorHeight = FMath::Max(FloorHeight, MeshHeight);
					}
				}*/

				// Find points for stairs hole

				// Get index of the longest main-hall wall
				FDoubleRange HallRange;
				TArray<RegionRange> HallRanges = Region->NeighboursRanges.FilterByPredicate([](const RegionRange& RP) {
					return RP.Get<0>()->Type == ERegionType::Hall;
					});
				HallRanges.Sort([](const RegionRange& RP1, const RegionRange& RP2) {
					return RP1.Get<1>().Size<double>() > RP2.Get<1>().Size<double>();
					});
				if (!HallRanges.IsEmpty())
				{
					HallRange = HallRanges[0].Get<1>();
				}
				else
				{
					UE_LOG(LogTemp, Warning, TEXT("Stairways region has hall range."));
					HallRange = FDoubleRange(0.0, Region->Poly.Perimeter());
				}

				const FPolygon2d& Poly = Region->Poly;
				double WallCenter = HallRange.GetLowerBoundValue() + HallRange.Size<double>() * 0.5;
				int HallWallIdx = GetIndexAtDistance(Poly.GetVertices(), WallCenter);

				/*int Index = -1;
				FVector2d Point = GetPointAtDist(Poly.GetVertices(), WallCenter, &Index);
				UKismetSystemLibrary::DrawDebugPoint(GetWorldObject(), FV3(Point), 20, FColor::Red, 10);*/

				// Get wall opposite to the door wall
				int StairsCenterWall = (HallWallIdx + 2) % Poly.VertexCount();
				int StairsSideWall = (HallWallIdx + 1) % Poly.VertexCount();
				FSegment2d StairsCenterSeg = Poly.Segment(StairsCenterWall);
				FSegment2d StairsSideSeg = Poly.Segment(StairsSideWall);
				bool bSwapSides = StairsCenterSeg.Length() > StairsSideSeg.Length();

				if (bSwapSides)
				{
					Swap(StairsCenterSeg, StairsSideSeg);
					Swap(StairsCenterWall, StairsSideWall);
				}

				//UKismetSystemLibrary::DrawDebugLine(GetWorldObject(), FV3(StairsCenterSeg.StartPoint()), FV3(StairsCenterSeg.EndPoint()), FColor::Red, 10, 10);
				//UKismetSystemLibrary::DrawDebugLine(GetWorldObject(), FV3(StairsSideSeg.StartPoint()), FV3(StairsSideSeg.EndPoint()), FColor::Green, 10, 10);

				double StepsStartDist = StairsSideSeg.Length() * 0.25;
				double StepsEndDist = StairsSideSeg.Length() * 0.75;

				double StairwayLen = StairsSideSeg.Length() * 0.5;
				double StairwayWidth = StairsCenterSeg.Length() * 0.75;
				StairwayWidth = FMath::Min(StairwayWidth, 400.0);

				FVector2d SideDir = StairsSideSeg.Direction;
				FVector2d CenterDir = StairsCenterSeg.Direction;
				if (bSwapSides)
					CenterDir *= -1;

				FVector2d PStepsStartA = Poly[StairsSideWall] + SideDir * StepsStartDist;
				FVector2d PStepsEndA = Poly[StairsSideWall] + SideDir * StepsEndDist;
				FVector2d PStepsEndB = PStepsEndA + CenterDir * StairwayWidth;
				FVector2d PStepsStartB = PStepsStartA + CenterDir * StairwayWidth;

				TArray<FVector2d> StairsHolePoly{
					PStepsStartA,
					PStepsEndA,
					PStepsEndB,
					PStepsStartB
				};

				// Make a temp mesh to carve the floor form from the boudning box
				float CarveMeshHeight = 400.0;
				FVector InvLocation = GetActorTransform().Inverse().GetLocation();
				UDynamicMesh* CarveStairsMesh = AllocateComputeMesh();
				FGeometryScriptPrimitiveOptions PrimitiveOptions;
				EGeometryScriptPrimitiveOriginMode Origin = EGeometryScriptPrimitiveOriginMode::Base;
				UGeometryScriptLibrary_MeshPrimitiveFunctions::AppendSimpleExtrudePolygon(
					CarveStairsMesh, PrimitiveOptions, FTransform(FVector(0, 0, CarveMeshHeight * -0.5)), StairsHolePoly, CarveMeshHeight, 0
				);

				// Cut out a hole for the stairs			
				if (Level > 0)
				{
					FTransform Transform = GetActorTransform();
					FGeometryScriptMeshBooleanOptions MeshBooleanOptions;
					MeshBooleanOptions.bSimplifyOutput = false;
					MeshBooleanOptions.bFillHoles = false;
					UGeometryScriptLibrary_MeshBooleanFunctions::ApplyMeshBoolean(
						FloorMesh,
						Transform,
						CarveStairsMesh,
						Transform,
						EGeometryScriptBooleanOperation::Subtract,
						MeshBooleanOptions
					);
				}

				//FGeometryScriptPrimitiveOptions PrimitiveOptions;

				int StepsWidth = StairwayWidth * 0.5;
				int NumSteps = CurrLevelHeight / 20;
				float StepDepth = StairwayLen / NumSteps;
				float StepHeight = CurrLevelHeight / NumSteps;
				bool bFloating = Level != 0;

				FVector StairsStartPos = FV3(PStepsStartA + CenterDir * StepsWidth * 0.5);
				FRotator StairsRotation = FV3(StairsSideSeg.Direction).Rotation();

				if (Level % 2)
				{
					StairsStartPos = FV3(PStepsEndB + (CenterDir * -1) * StepsWidth * 0.5);
					StairsRotation = FV3(SideDir.GetRotated(180)).Rotation();
				}

				FTransform StairsTransofrm(StairsRotation, GetActorTransform().InverseTransformPosition(StairsStartPos));

				UGeometryScriptLibrary_MeshPrimitiveFunctions::AppendLinearStairs(
					RegionMesh,
					PrimitiveOptions,
					StairsTransofrm,
					StepsWidth,
					StepHeight,
					StepDepth,
					NumSteps,
					bFloating
				);

				ReleaseComputeMesh(CarveStairsMesh);
			}

			FGeometryScriptAppendMeshOptions AppendOptions;
			UGeometryScriptLibrary_MeshBasicEditFunctions::AppendMesh(RegionMesh, FloorMesh, GetActorTransform().Inverse(), true, AppendOptions);
			ReleaseComputeMesh(FloorMesh);
		}


		FGeometryScriptMeshSelection RegionSelection;
		UGeometryScriptLibrary_MeshSelectionFunctions::InvertMeshSelection(RegionMesh, Selection, RegionSelection);

		FLinearColor VertsColor = FLinearColor::MakeRandomColor();
		FGeometryScriptColorFlags Flags;
		UGeometryScriptLibrary_MeshVertexColorFunctions::SetMeshSelectionVertexColor(RegionMesh, RegionSelection, VertsColor, Flags);

		FGeometryScriptAppendMeshOptions AppendOptions;
		UGeometryScriptLibrary_MeshBasicEditFunctions::AppendMesh(MainMesh, RegionMesh, RegionTransform, true, AppendOptions);
	}

	if (RegionMesh)
	{
		ReleaseComputeMesh(RegionMesh);
	}
	DynamicMeshComponent->NotifyMeshModified();

}

void AModularBuilding::MakeMeshSetsModules(const TArray<FMeshModulesSet*>& MeshSets, TArray<FMeshModule>& OutModules, TArray<int>& OutMeshSetOffset)
{
	for (FMeshModulesSet* MeshSet : MeshSets)
	{
		OutMeshSetOffset.Push(OutModules.Num());
		for (UStaticMesh* SMesh : MeshSet->Meshes)
			OutModules.Push({ SMesh, MeshSet->Type });
	}
};

void AModularBuilding::MakeRegionWallModules(const FRegion* Region, const TArray<FMeshModulesSet*>& RegionSets, EPlacementSide Side, double Height, TArray<FDoubleRange>& RegionWallsRanges, TArray<FMeshModule>& RegionWallsModules)
{
	if (!Region)
		return;

	// Make modules from mesh-sets
	TArray<FMeshModule> Modules;
	TArray<int> ModuleSetOffset;
	MakeMeshSetsModules(RegionSets, Modules, ModuleSetOffset);
		
	// Split overlapping ranges

	TArray<FDoubleRange> Ranges;
	TArray<int32> RangesTypes;
	for (const RegionRange& RegRange : Region->NeighboursRanges)
	{		
		FRegion* Reg = RegRange.Get<0>();
		int32 RegType = 1 << (int)Reg->Type;		
		const FDoubleRange& Range = RegRange.Get<1>();
		Ranges.Push(Range); 
		RangesTypes.Push(RegType);
	}

	for (int i = 0; i < Ranges.Num(); i++)
	{
		for (int j = 0; j < Ranges.Num(); j++)
		{			
			if (&Ranges[i] == &Ranges[j])
				continue;

			int32 TypesA = RangesTypes[i];
			int32 TypesB = RangesTypes[j];

			FDoubleRange& RangeA = Ranges[i];
			FDoubleRange& RangeB = Ranges[j];
			
			if (FMath::IsNearlyEqual(RangeA.GetLowerBoundValue(), RangeB.GetLowerBoundValue(), 0.1) &&
				FMath::IsNearlyEqual(RangeA.GetUpperBoundValue(), RangeB.GetUpperBoundValue(), 0.1))
			{
				RangesTypes[i] = TypesA & TypesB;
				Ranges.RemoveAt(j);
				RangesTypes.RemoveAt(j);
				i -= 1;
				break;
			}

			if (RangeA.Overlaps(RangeB))
			{
				FDoubleRange Isec = FDoubleRange::Intersection(RangeA, RangeB);
				
				if (!Isec.IsEmpty() && Isec.Size<double>() > 0.1)
				{					
					Ranges.Push(Isec);
					RangesTypes.Push(TypesA & TypesB);

					TArray<FDoubleRange> DiffA = FDoubleRange::Difference(RangeA, Isec);
					if (!DiffA.IsEmpty() && !DiffA[0].IsEmpty())
						RangeA = DiffA[0];
					TArray<FDoubleRange> DiffB = FDoubleRange::Difference(RangeB, Isec);
					if (!DiffB.IsEmpty() && !DiffB[0].IsEmpty())
						RangeB = DiffB[0];
				}				
			}
		}		
	}	
	
	TArray<FDoubleRange> OverallRanges = Ranges;
	TArray<int32> OverallRangesTypes = RangesTypes;
	RangesJoin(OverallRanges, &OverallRangesTypes, 0.1);	
	RangesDiff(Ranges, RangesTypes, Region->MeshModulesRanges);
	RangesDiff(OverallRanges, OverallRangesTypes, Region->MeshModulesRanges);
	
	int NumPerWallRanges = Ranges.Num();
	Ranges.Append(OverallRanges);
	RangesTypes.Append(OverallRangesTypes);	


	// Get MeshSets for each range
	TArray<TArray<FMeshModulesSet*>> RangesMeshSets;
	for (int i = 0; i < Ranges.Num(); i++)
	{			 			 		
		const FDoubleRange& Range = Ranges[i];
		int32 RangeTypes = RangesTypes[i];

		EModulePlacementMode RangePlacementMode = EModulePlacementMode::PerWall;
		if (i >= NumPerWallRanges)
			RangePlacementMode = EModulePlacementMode::Overall;

		TArray<FMeshModulesSet*>& RangeMeshSets = RangesMeshSets.AddDefaulted_GetRef();
		for (FMeshModulesSet* MeshSet : RegionSets)
		{		
			if (MeshSet->Type != EMeshModuleType::Wall || MeshSet->Side != Side)
				continue;
			if (MeshSet->PlacementMode != RangePlacementMode)
				continue;

			if (MeshSet->NeighbourAppearance.IsEmpty())
			{
				RangeMeshSets.Push(MeshSet);
				continue;
			}
			
			for (int j = 0; j < MeshSet->NeighbourAppearance.Num(); j++)
			{
				int32 NeighbourType = 1 << (int32)MeshSet->NeighbourAppearance[j];
				if ((RangeTypes & NeighbourType) == NeighbourType)
				{
					RangeMeshSets.Push(MeshSet);
					break;
				}
			}			
		}
	}

	// Make modules for main ranges

	for (int i = 0; i < Ranges.Num(); i++)
	{
		const FDoubleRange& Range = Ranges[i];
		const TArray<FMeshModulesSet*>& RangeMeshSets = RangesMeshSets[i];

		if (RangeMeshSets.IsEmpty())
		{
			//UE_LOG(LogTemp, Warning, TEXT("No meshsets for the range"));
			continue;
		}

		// Modules offsets for the range				
		TArray<int> RangeModuleSetOffset;
		for (const FMeshModulesSet* MeshSet : RangeMeshSets)
		{
			int Idx = RegionSets.IndexOfByKey(MeshSet);
			int ModulesBegin = ModuleSetOffset[Idx];
			RangeModuleSetOffset.Push(ModulesBegin);
		}


		TArray<FMeshModule> RangeModules;
		TArray<FDoubleRange> RangeModulesRanges;
		FModuleSequencePlacementParameters ModulesPlacementParameters;
		ModulesPlacementParameters.Height = Height;

		
		FString MeshSetsList;
		for (FMeshModulesSet* MS : RangeMeshSets)
		{
			MeshSetsList.Append(MS->Name.ToString());
			MeshSetsList.Append(" ");
		}

		/*UE_LOG(LogTemp, Log, TEXT("MakeRegionWallsModulesSequence : %s (%s) %.1f-%.1f : %s"), 
			*Region->Name.ToString(), *Region->GetTypeName(), Range.GetLowerBoundValue(), Range.GetUpperBoundValue(), *MeshSetsList);*/

		MakeRegionWallsModulesSequence(
			Region,
			Range,
			Modules,
			RangeModuleSetOffset,
			RangeMeshSets,
			ModulesPlacementParameters,
			RangeModules,
			RangeModulesRanges
		);

		RegionWallsModules.Append(RangeModules);
		RegionWallsRanges.Append(RangeModulesRanges);
	}	 	


	// Make modules for ranges defined in the region (doors, windows)

	for (int j = 0; j < Region->MeshModulesRanges.Num(); j++)
	{
		const FDoubleRange& CurrRange = Region->MeshModulesRanges[j];

		const TArray<FMeshModulesSet*>& RangeMeshSets = RegionSets.FilterByPredicate([Region, j, Side](FMeshModulesSet* MeshSet) {
			return MeshSet->Type == Region->MeshModulesTypes[j] && MeshSet->Side == Side;
			});
		if (RangeMeshSets.IsEmpty())
			continue;

		// Modules offsets for the range				
		TArray<int> RangeModuleSetOffset;
		for (const FMeshModulesSet* MeshSet : RangeMeshSets)
		{
			int Idx = RegionSets.IndexOfByKey(MeshSet);
			int ModulesBegin = ModuleSetOffset[Idx];
			RangeModuleSetOffset.Push(ModulesBegin);
		}

		TArray<FMeshModule> RangeModules;
		TArray<FDoubleRange> RangeModulesRanges;
		FModuleSequencePlacementParameters ModulesPlacementParameters;
		ModulesPlacementParameters.Height = Height;

		MakeRegionWallsModulesSequence(
			Region,
			CurrRange,
			Modules,
			RangeModuleSetOffset,
			RangeMeshSets,
			ModulesPlacementParameters,
			RangeModules,
			RangeModulesRanges
		);

		RegionWallsModules.Append(RangeModules);
		RegionWallsRanges.Append(RangeModulesRanges);

	}

	check(RegionWallsModules.Num() == RegionWallsRanges.Num());

}

void AModularBuilding::MakeRegionWallsModulesSequence(
	const FRegion* Region,
	const FDoubleRange& Range,
	const TArray<FMeshModule>& Modules,
	const TArray<int>& ModulesOffsets,
	const TArray<FMeshModulesSet*>& MeshSets,
	const FModuleSequencePlacementParameters& Parameters,
	TArray<FMeshModule>& OutModules,
	TArray<FDoubleRange>& OutRanges)
{
	if (!Region)
		return;
	if (Modules.IsEmpty())
		return;
	if (MeshSets.IsEmpty())
		return;

	FTransform Transform = GetActorTransform();
	FVector Pos = Transform.GetLocation();
	const FPolygon2d& Poly = Region->Poly;
	TArray<FVector2d> Points = Poly.GetVertices();

	double RangeBegin = Range.HasLowerBound() ? Range.GetLowerBoundValue() : 0.0;
	double RangeEnd = Range.HasUpperBound() ? Range.GetUpperBoundValue() : GetLineLen(Points, Points.Num());
	double RangeLen = RangeEnd - RangeBegin;

	if (FMath::IsNearlyZero(Parameters.Height) || Parameters.Height < 0)
		return;

	//UE_LOG(LogTemp, Log, TEXT("Range %.1f %.1f"), RangeBegin, RangeEnd);

	int NumMeshesX = 0;
	for (int i = 0; i < MeshSets.Num(); i++)
	{
		NumMeshesX += MeshSets[i]->Dimensions.X;
	}

	double CurrDist = 0.0;
	int MeshSetIdx = 0;
	int Step = 0;	
	int Col = 0;
	while (CurrDist < RangeLen)
	{
		MeshSetIdx = 0;
		int NumMeshes = 0;
		for (int i = 0; i < MeshSets.Num(); i++)
		{
			NumMeshes += MeshSets[i]->Dimensions.X;
			if ((Step % NumMeshesX) < NumMeshes)
			{
				MeshSetIdx = i;
				break;
			}
		}
		const FMeshModulesSet* MeshSet = MeshSets[MeshSetIdx];
		FVector2i Dimensions = (FVector2i)MeshSet->Dimensions;
				
		TArray<FDoubleRange> StepRanges;
		TArray<FMeshModule> StepModules;

		double CurrStepLen = 0.0;
		double CurrStepHeight = 0.0;
		int Row = 0;		
		while (CurrStepHeight < Parameters.Height || !Row)
		{
			int MeshIdx = ((Row % Dimensions.Y) * Dimensions.X + Col) % MeshSet->Meshes.Num();
			int MeshModuleIdx = ModulesOffsets[MeshSetIdx] + MeshIdx;
			if (!Modules.IsValidIndex(MeshModuleIdx))
			{
				UE_LOG(LogTemp, Warning, TEXT("Invalid module index %d %d"), MeshModuleIdx, Modules.Num());
				break;
			}
			FMeshModule MeshModule = Modules[MeshModuleIdx];
			FVector MeshSize = MeshModule.StaticMesh->GetBoundingBox().GetSize();

			bool bIsLast = CurrStepHeight + MeshSize.Z > Parameters.Height;
			bool bShouldAddLast = false;
			if (bIsLast)
			{
				double LenAfter = (CurrStepHeight + MeshSize.Z) - Parameters.Height;
				double LenBefore = Parameters.Height - CurrStepHeight;
				bShouldAddLast = LenAfter < LenBefore;
			}
			if (bIsLast && !bShouldAddLast)
				break;

			float YOffset = 0;
			if (MeshSet->Side == EPlacementSide::Inside)  YOffset = 1.0;
			if (MeshSet->Side == EPlacementSide::Outside) YOffset = -1.0;

			MeshModule.Offset = FTransform(FVector(0, MeshSize.Y * 0.5 * YOffset, CurrStepHeight));

			if (MeshSet->Side == EPlacementSide::Outside)
			{
				MeshModule.Offset.AddToTranslation(FVector(0, MeshSize.Y, 0));
				MeshModule.Offset.Mirror(EAxis::Y, EAxis::Y);
			}

			StepRanges.Push(FDoubleRange(CurrDist, CurrDist + MeshSize.X));
			StepModules.Push(MeshModule);
			Row += 1;
			CurrStepHeight += MeshSize.Z;
			CurrStepLen = FMath::Max(MeshSize.X, CurrStepLen);
		}

		// Set Z scale and correct Z positions of current step modules
		double ScaleZ = Parameters.Height / CurrStepHeight;
		for (FMeshModule& MeshModule : StepModules)
		{
			MeshModule.Offset.SetScale3D({ 1.0, 1.0, ScaleZ });
			FVector Location = MeshModule.Offset.GetLocation();
			Location.Z *= ScaleZ;
			MeshModule.Offset.SetLocation(Location);
		}

		bool bIsLast = false;
		double CurrDistAbs = RangeBegin + CurrDist;
		bIsLast = CurrDistAbs + CurrStepLen > RangeEnd;
		bool bShouldAddLast = false;
		if (bIsLast)
		{
			double LenAfter = CurrStepLen - (RangeEnd - CurrDistAbs);
			double LenBefore = RangeEnd - CurrDistAbs;
			bShouldAddLast = LenAfter < LenBefore;
		}
		if (bIsLast && !bShouldAddLast && OutRanges.Num())
			break;

		OutRanges.Append(StepRanges);
		OutModules.Append(StepModules);

		Col = (Col + 1) % Dimensions.X;
		Step += 1;
		CurrDist += CurrStepLen;
	}

	// Scale ranges	
	double Scale = RangeLen / CurrDist;
	if (!FMath::IsNearlyZero(Scale))
	{
		for (int i = 0; i < OutRanges.Num(); i++)
		{
			double Begin = OutRanges[i].GetLowerBoundValue();
			double End = OutRanges[i].GetUpperBoundValue();

			Begin = RangeBegin + Begin * Scale;
			End = RangeBegin + End * Scale;
			OutRanges[i] = FDoubleRange(Begin, End);
		}
	}
}

void AModularBuilding::BuildRegionWallsGeometry(
	const FRegion* Region,
	UDynamicMesh* TargetMesh,
	double Height,
	const TArray<FMeshModule>& Modules,
	const TArray<FDoubleRange>& Ranges)
{
	if (!TargetMesh)
		return;

	// Place wall meshes

	UDynamicMesh* ResultMesh = AllocateComputeMesh();
	UDynamicMesh* WallMesh = AllocateComputeMesh();
	UDynamicMesh* StepMesh = AllocateComputeMesh();
	FGeometryScriptAppendMeshOptions AppendOptions;

	TArray<FVector2d> Points = Region->Poly.GetVertices();
	double RangeLen = GetLineLen(Points, Points.Num());

	FTransform TransformInv = GetActorTransform().Inverse();

	for (int i = 0; i < Ranges.Num(); i++)
	{
		const FMeshModule& MeshModule = Modules[i];
		if (!MeshModule.StaticMesh)
			continue;
		const FDoubleRange& MeshRange = Ranges[i];
		if (!MeshRange.HasLowerBound() || !MeshRange.HasUpperBound())
			continue;

		double DistA = MeshRange.GetLowerBoundValue();
		double DistB = MeshRange.GetUpperBoundValue();
		double MeshRangeLen = DistB - DistA;
		if (MeshRangeLen < 0)
			MeshRangeLen += RangeLen;
		double MeshLen = MeshModule.StaticMesh->GetBoundingBox().GetSize().X;
		int IndexA = -1;
		int IndexB = -1;
		FVector2d PosA = GetPointAtDist(Points, DistA, &IndexA);
		FVector2d PosB = GetPointAtDist(Points, DistB, &IndexB);
		int IndexNext = (IndexA + 1) % Points.Num();
		FVector2d Dir = (Points[IndexNext] - Points[IndexA]).GetSafeNormal();

		FVector MeshScale = MeshModule.Offset.GetScale3D();
		MeshScale.X = MeshRangeLen / MeshLen;
		FBox BBox = MeshModule.StaticMesh->GetBoundingBox();

		WallMesh->Reset();
		StepMesh->Reset();

		// Obtain the wall mesh sample from palette
		if (MeshModule.StaticMesh && MeshSelection.Contains(MeshModule.StaticMesh))
		{
			UGeometryScriptLibrary_MeshDecompositionFunctions::CopyMeshSelectionToMesh(
				MeshModulesPalette, WallMesh, MeshSelection[MeshModule.StaticMesh], WallMesh, false, false);
		}


		UGeometryScriptLibrary_MeshTransformFunctions::ScaleMesh(WallMesh, MeshScale, FVector::ZeroVector);

		//UGeometryScriptLibrary_MeshTransformFunctions::TranslateMesh(WallMesh, MeshModule.Offset.GetLocation());

		FTransform OffsetTrnasform = MeshModule.Offset;
		OffsetTrnasform.SetScale3D(FVector::OneVector);
		UGeometryScriptLibrary_MeshTransformFunctions::TransformMesh(WallMesh, OffsetTrnasform);


		// Copy wall mesh to a temporary "StepMesh"
		if (IndexA != IndexB) // || IndexB == Points.Num() - 1)
		{
			int NumCorners = IndexB - IndexA;
			if (IndexB < IndexA)
				NumCorners = Points.Num() - 1 - IndexA + IndexB;

			FVector CornerPos = FVector(Points[IndexNext], GetActorLocation().Z);
			FVector2d CurrVectors[3];
			GetVectorsAt(Points, IndexNext, CurrVectors);

			UGeometryScriptLibrary_MeshBasicEditFunctions::AppendMesh(
				StepMesh, WallMesh, FTransform(FV3(Dir).Rotation(), FV3(PosA)), true, AppendOptions
			);

			for (int j = 1; j <= NumCorners; j++)
			{
				// Get vectors at corner
				int Idx = (IndexA + j) % Points.Num();
				GetVectorsAt(Points, Idx, CurrVectors);
				FVector2d Bisec = CurrVectors[2];
				FVector2d Right = CurrVectors[1].GetRotated(90);
				if (Right.Dot(Bisec) > 0.0)
					Bisec *= -1.0f;
				Bisec = Bisec.GetRotated(90);

				// Cut off next part
				CornerPos = FVector(Points[Idx], BBox.GetSize().Z * MeshScale.Z);
				FRotator Rotation = FRotationMatrix::MakeFromZX(FV3(Bisec), FVector::UpVector).Rotator();
				FTransform CutPlaneTransform(Rotation, CornerPos);
				FGeometryScriptMeshPlaneCutOptions CutOptions;
				UGeometryScriptLibrary_MeshBooleanFunctions::ApplyMeshPlaneCut(StepMesh, CutPlaneTransform, CutOptions);
				UGeometryScriptLibrary_MeshBasicEditFunctions::AppendMesh(ResultMesh, StepMesh, TransformInv, true, AppendOptions);
				StepMesh->Reset();

				//double LenAfterCorner = (DistA + MeshRangeLen) - CornerDist;
				//double LenBeforeCorner = MeshRangeLen - LenAfterCorner;

				double CornerDist = GetDistanceAt(Points, Idx);
				double LenAfterCorner = DistB - CornerDist;
				double LenBeforeCorner = CornerDist - DistA;
				double MeshEndDist = DistA + (MeshLen * MeshScale.X);

				FVector2d Pos = Points[Idx];
				Pos = Pos + (CurrVectors[1] * -1) * LenBeforeCorner;

				FTransform AppendTransform(FV3(CurrVectors[1]).Rotation(), FV3(Pos));
				UGeometryScriptLibrary_MeshBasicEditFunctions::AppendMesh(StepMesh, WallMesh, AppendTransform, true, AppendOptions);

				if (MeshEndDist > DistB)
				{
					FTransform CutTransform(FRotationMatrix::MakeFromZX(FV3(Dir), FVector::UpVector).Rotator(), FVector(PosB, BBox.GetSize().Z));
					UGeometryScriptLibrary_MeshBooleanFunctions::ApplyMeshPlaneCut(StepMesh, CutTransform, CutOptions);
				}

				CutOptions.bFlipCutSide = true;
				UGeometryScriptLibrary_MeshBooleanFunctions::ApplyMeshPlaneCut(StepMesh, CutPlaneTransform, CutOptions);

			}

			UGeometryScriptLibrary_MeshBasicEditFunctions::AppendMesh(ResultMesh, StepMesh, TransformInv, true, AppendOptions);
		}
		else
		{
			FTransform AppendTransform(FV3(Dir).Rotation(), FV3(PosA));
			UGeometryScriptLibrary_MeshBasicEditFunctions::AppendMesh(ResultMesh, WallMesh, AppendTransform * TransformInv, true, AppendOptions);
		}

		// Debug Draw

		/*BBox.Min *= MeshScale;
		BBox.Max *= MeshScale;
		FVector BBoxOFfset(0, BBox.GetSize().Y * -0.5, GetActorLocation().Z + BBox.GetSize().Z * 0.5);

		FVector CenterPos = FV3(GetPointAtDist(Points, DistA + MeshRangeLen * 0.5));
		CenterPos += FTransform(FV3(Dir).Rotation()).TransformPosition(BBoxOFfset);
		UKismetSystemLibrary::DrawDebugBox(GetWorldObject(), CenterPos, BBox.GetExtent(), FColor::Yellow, FV3(Dir).Rotation(), 1000, 5);
		UKismetSystemLibrary::DrawDebugPoint(GetWorldObject(), CenterPos, 5, FColor::Red, 1000);		*/


	}


	UGeometryScriptLibrary_MeshBasicEditFunctions::AppendMesh(
		TargetMesh, ResultMesh, FTransform(), true, AppendOptions
	);


	ReleaseComputeMesh(WallMesh);
	ReleaseComputeMesh(StepMesh);
	ReleaseComputeMesh(ResultMesh);

}

/////////////////////////////////////////////////////////////////////////

void AModularBuilding::Test()
{

	TArray<FRegion*> Regions;
	FindRegions(ActiveLevel, ActiveRegion, Regions);

	if (!Regions.IsEmpty())
	{
		for (int i = Regions[0]->SubRegions.Num() - 1; i >= 0; i--)
		{
			FRegion* SubReg = Regions[0]->SubRegions[i];
			Regions[0]->SubRegions.RemoveAt(i);
			delete SubReg;
		}

		MakeSubRegions(Regions[0], {}, false);


		//Regions[0]->FindNeighboursRanges();

		/*FRegion* Level = Building->SubRegions[ActiveLevel];
		TArray<FRegion*> MainRegionsNeighbours;
		MainRegionsNeighbours.Append(OutdoorRegions);
		MainRegionsNeighbours.Append({ Level, Building });
		MainRegionsNeighbours.Append(Level->SubRegions);
		Regions[0]->FindNeighboursRanges(&MainRegionsNeighbours);*/

	}

	return;

	/*TArray<FVector2d> MainPoints { {0, 0}, {1000, 0}, {1000, 1000}, {0, 1000}};
	TArray<FVector2d> SubPoints1 { {500, 0}, {1500, 0}, {1500, -1000}, {500, -1000} };*/

	TArray<FVector2d> MainPoints{ {0, 0}, {1000, 0}, {1000, 1000}, {0, 1000} };
	TArray<FVector2d> SubPoints1{ {0, 0}, {1000, 0}, {1000, 1000}, {2000, 1000}, {2000, -1000}, {0, -1000} };
	TArray<FVector2d> SubPoints2{ {500, 0}, {1500, 0}, {1500, -1000}, {500, -1000} };

	FRegion* MainReg = new FRegion(MainPoints, ERegionType::Building, "Building");
	FRegion* SubReg1 = new FRegion(SubPoints1, ERegionType::Region, "SubReg1");
	FRegion* SubReg2 = new FRegion(SubPoints2, ERegionType::Region, "SubReg2");

	MainReg->SubRegions.Push(SubReg1);
	SubReg1->Parent = MainReg;
	SubReg2->Parent = SubReg1;

	DebugDrawLines(GetWorld(), MainReg->Poly.GetVertices(), FColor::White, 15, 20);
	DebugDrawLines(GetWorld(), SubReg1->Poly.GetVertices(), FColor::Yellow, 15, 20);
	DebugDrawLines(GetWorld(), SubReg2->Poly.GetVertices(), FColor::Green, 15, 20);

	SubReg1->FindNeighboursRanges();
	SubReg2->FindNeighboursRanges();

	for (auto& RP : SubReg2->NeighboursRanges)
	{
		FRegion* Neighbour = RP.Get<0>();
		FDoubleRange& RangeA = RP.Get<1>();
		//FDoubleRange& RangeB = RP.Get<2>();

		TArray<FVector2d> RangePointsA;
		TArray<double> DistancesA;
		GetPointsInRange(SubReg2->Poly.GetVertices(), RangeA, RangePointsA, DistancesA);
		DebugDrawLines(GetWorld(), RangePointsA, FColor::Red, 15, 30, true);

		for (int i = 0; i < RangePointsA.Num() - 1; i++)
			UKismetSystemLibrary::DrawDebugLine(GetWorldObject(), FV3(RangePointsA[i]), FV3(RangePointsA[i + 1]), FColor::Red, 15, 25);

		/*TArray<FVector2d> RangePointsB;
		TArray<double> DistancesB;
		GetPointsInRange(Neighbour->Poly.GetVertices(), RangeB, RangePointsB, DistancesB);*/
		//DebugDrawLines(GetWorld(), RangePointsB, FColor::Green, 15, 30);
	}

}

void AModularBuilding::DebugDraw()
{
	UKismetSystemLibrary::FlushPersistentDebugLines(GetWorldObject());

	DrawRegionsByType({}, true, ActiveLevel, ActiveRegion);


	for (FRegion* Reg : OutdoorRegions)
	{
		DebugDrawPoints(GetWorld(), Reg->Poly.GetVertices(), FColor::MakeRandomColor());
	}


	/*if (Building)
	{
		FTransform Transform = GetActorTransform();
		FVector Position = Transform.GetLocation();

		int Begin = 0;
		int End = LevelsZ.Num();

		if (ActiveLevel != -1)
		{
			Begin = ActiveLevel;
			End = FMath::Clamp(ActiveLevel + 1, 0, LevelsZ.Num());
		}

		int NumPoints = Building->Poly.VertexCount();
		for (int i = Begin; i < End; i++)
		{
			for (int j = 0; j < NumPoints; j++)
			{
				int INext = (j + 1) % NumPoints;
				FVector A = BuildingParameters.Contour[j];
				FVector B = BuildingParameters.Contour[INext];

				A.Z = BuildingStartZ + LevelsZ[i];
				B.Z = BuildingStartZ + LevelsZ[i];

				UKismetSystemLibrary::DrawDebugLine(GetWorld(), A, B, FColor::Red, 30.0f, 10.0f);
			}
		}
	}*/

}

void AModularBuilding::DebugDrawRanges()
{
	UKismetSystemLibrary::FlushPersistentDebugLines(GetWorldObject());

	TArray<FRegion*> Regions;
	FindRegions(ActiveLevel, ActiveRegion, Regions);
	if (Regions.IsEmpty())
	{
		Building->GetAllSubRegions(Regions);
	}

	FColorList ColorList;
	ColorList.CreateColorMap();



	for (FRegion* Region : Regions)
	{

		////////////////

		TArray<ERegionType> TraceWallTypes{ ERegionType::Hall, ERegionType::Stairs, ERegionType::Elevator };

		TArray<FDoubleRange> TraceRanges;
		TArray<int> RangeTypes;
		for (RegionRange& RP : Region->NeighboursRanges)
		{
			if (TraceWallTypes.Contains(RP.Get<0>()->Type))
			{
				TraceRanges.Push(RP.Get<1>());
				RangeTypes.Push((int)RP.Get<0>()->Type);
			}
		}
		RangesJoin(TraceRanges, &RangeTypes);
		RangesJoin(TraceRanges);

		////////////////

		for (int i = 0; i < Region->NeighboursRanges.Num(); i++)
		{
			RegionRange& RP = Region->NeighboursRanges[i];

			FRegion* Neighbour = RP.Get<0>();
			if (DbgDepth != -1 && Neighbour->GetDepth() != DbgDepth)
				continue;

			FDoubleRange& Range = RP.Get<1>();
			TArray<FVector2d> Points;
			TArray<double> Distances;
			GetPointsInRange(Region->Poly.GetVertices(), Range, Points, Distances);

			//FColor RangeColor = FColor::MakeRandomSeededColor((int)Neighbour->Type);

			int ColorIdx = (int)Neighbour->Type;
			FColor RangeColor = ColorList.GetFColorByIndex(ColorIdx);
			FString ColorName = ColorList.GetColorNameByIndex(ColorIdx);

			FString NeighbourRegionTypeName = RP.Get<0>()->GetTypeName();

			UE_LOG(LogTemp, Log, TEXT("%d %s (%s) : %.2f %.2f %d"),
				i, *NeighbourRegionTypeName, *ColorName, Range.GetLowerBoundValue(), Range.GetUpperBoundValue(), Points.Num());

			if (Points.Num() < 2)
				continue;

			for (int j = 0; j < Points.Num(); j++)
			{
				int Next = (j + 1) % Points.Num();
				UKismetSystemLibrary::DrawDebugLine(GetWorldObject(), FV3(Points[j]), FV3(Points[Next]), RangeColor, 1000, 40);
			}

		}

	}
}

void AModularBuilding::DrawRegionsByType(const TArray<ERegionType>& Types, bool Flush, int Level, int Region)
{
	if (Flush)
		UKismetSystemLibrary::FlushPersistentDebugLines(GetWorldObject());

	TArray<FRegion*> Regions;
	FindRegions(Level, Region, Regions);
	if (Regions.IsEmpty())
		Building->GetAllSubRegions(Regions);

	if (!Types.IsEmpty())
	{
		Regions = Regions.FilterByPredicate([&](FRegion* Region) { return Types.Contains(Region->Type); });
	}

	// Draw regions for selected level(s)
	for (FRegion* Reg : Regions)
	{
		float Z = 0.0;
		if (LevelsZ.IsValidIndex(ActiveLevel))
			Z = LevelsZ[ActiveLevel];

		//DebugDrawLines(GetWorld(), Reg->Poly.GetVertices(), FColor::MakeRandomColor(), 10, 20, Z);
		DebugDrawPoints(GetWorld(), Reg->Poly.GetVertices(), FColor::MakeRandomColor(), 10, 6, Z);
	}
}

/////////////////////////////////////////////////////////////////////////








#undef SLS
#undef SWS
#undef NEXT
#undef PREV
#undef ITER