// Copyright 2023 WorldBLD. All rights reserved.

#pragma once

// SEE: https://github.com/juj/MathGeoLib

#include "CoreMinimal.h"
#include "VectorTypes.h"
#include "SegmentTypes.h"

using namespace UE::Math;
using namespace UE::Geometry;

static inline void ClosestPointLineLine(const FVector& v0, const FVector& v10, const FVector& v2, const FVector& v32, float& d, float& d2)
{
	//assume(!v10.IsZero());
	//assume(!v32.IsZero());
	FVector v02 = v0 - v2;
	float d0232 = v02.Dot(v32);
	float d3210 = v32.Dot(v10);
	float d3232 = v32.Dot(v32);
	//assume(d3232 != 0.f); // Don't call with a zero direction vector.
	float d0210 = v02.Dot(v10);
	float d1010 = v10.Dot(v10);
	float denom = d1010 * d3232 - d3210 * d3210;
	if (denom != 0.f)
		d = (d0232 * d3210 - d0210 * d3232) / denom;
	else
		d = 0.f;
	d2 = (d0232 + d * d3210) / d3232;
}

static inline FVector ClosestPoint(const TSegment3<double>& S, const FVector& point, float& d)
{
	FVector dir = S.EndPoint() - S.StartPoint();
	d = FMath::Clamp(Dot(point - S.StartPoint(), dir) / dir.SquaredLength(), 0.f, 1.f);
	return S.StartPoint() + d * dir;
}

static inline FVector ClosestPoint(const TSegment3<double>& S1, const TSegment3<double>& S2, float& d, float& d2)
{
	FVector a0 = S1.StartPoint();
	FVector a1 = S1.EndPoint();
	FVector b0 = S2.StartPoint();
	FVector b1 = S2.EndPoint();

	FVector dir = a1 - a0;
	ClosestPointLineLine(a0, a1 - a0, b0, b1 - b0, d, d2);
	if (d >= 0.f && d <= 1.f && d2 >= 0.f && d2 <= 1.f)
		return a0 + d * dir;
	else if (d >= 0.f && d <= 1.f) // Only d2 is out of bounds.
	{
		FVector p;
		if (d2 < 0.f)
		{
			d2 = 0.f;
			p = b0;
		}
		else
		{
			d2 = 1.f;
			p = b1;
		}
		return ClosestPoint(S1, p, d);
	}
	else if (d2 >= 0.f && d2 <= 1.f) // Only d is out of bounds.
	{
		FVector p;
		if (d < 0.f)
		{
			d = 0.f;
			p = a0;
		}
		else
		{
			d = 1.f;
			p = a1;
		}

		return ClosestPoint(S2, p, d2);
	}
	else // Both u and u2 are out of bounds.
	{
		FVector p;
		if (d < 0.f)
		{
			p = a0;
			d = 0.f;
		}
		else
		{
			p = a1;
			d = 1.f;
		}

		FVector p2;
		if (d2 < 0.f)
		{
			p2 = b0;
			d2 = 0.f;
		}
		else
		{
			p2 = b1;
			d2 = 1.f;
		}

		float T, T2;
		FVector closestPoint = ClosestPoint(S1, p2, T);
		FVector closestPoint2 = ClosestPoint(S2, p, T2);

		if (FVector::DistSquared(closestPoint, p2) <= FVector::DistSquared(closestPoint2, p))
		{
			d = T;
			return closestPoint;
		}
		else
		{
			d2 = T2;
			return p;
		}
	}
}

static inline FVector GetPoint(const TSegment3<double>& S, float d)
{
	return (1.f - d) * S.StartPoint() + d * S.EndPoint();
}

static inline float DistanceSq(const TSegment3<double>& S1, const TSegment3<double>& S2)
{
	float d1, d2;
	ClosestPoint(S1, S2, d1, d2);
	FVector P1 = GetPoint(S1, d1);
	FVector P2 = GetPoint(S2, d2);
	return FVector::DistSquared(P1, P2);
}

static inline bool Intersects(const TSegment3<double>& S1, const TSegment3<double>& S2, FVector& P, const float Threshold = 10000.f)
{
	float d1, d2;
	ClosestPoint(S1, S2, d1, d2);
	
	FVector P1 = GetPoint(S1, d1);
	FVector P2 = GetPoint(S2, d2);	

	if (FVector::DistSquared(P1, P2) <= Threshold) 
	{
		P = P1 + (P2 - P1) * 0.5;
		return true;
	}

	return false;
}