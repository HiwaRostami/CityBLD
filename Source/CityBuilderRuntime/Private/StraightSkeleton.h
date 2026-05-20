// Copyright 2023 WorldBLD. All rights reserved.

#pragma once

#include "CoreMinimal.h"
#include "Kismet/KismetMathLibrary.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Polygon2.h"
#include "LineTypes.h"
#include "Intersection/IntrLine2Line2.h"
#include "Components/SplineComponent.h"

#define SLS ESplineCoordinateSpace::Local
#define SWS ESplineCoordinateSpace::World
#define FV3(x) FVector(x, 0.0)

using namespace UE::Geometry;

typedef TLine2<double> FLine;

namespace StraightSkeleton
{
	struct FVertex;
	class LAV;

	struct FEdge
	{
		FVertex* V1{ nullptr };
		FVertex* V2{ nullptr };

		FEdge(FVertex* V1, FVertex* V2);
		FVector2D GetNearestPoint(FVector2D Point);
	};

	struct FVertex
	{
		int Id {-1};

		LAV* Lav{ nullptr };

		FVertex* Next{ nullptr };
		FVertex* Prev{ nullptr };

		FEdge* EdgeL{ nullptr };
		FEdge* EdgeR{ nullptr };

		FVector2D Pos;
		FVector2D Bisector;

		bool bReflex;

		bool bVisited{ false };
		int Depth{ 0 };

		FVertex(const int Id, const FVector2D& Pos) : Id(Id), Pos(Pos) {}

		void Init();
		void GetEdgesDirections(FVector2D& L, FVector2D& R, bool Normalize = true);

	};

	class LAV
	{
		FVertex* Head{ nullptr };
		FVertex* Tail{ nullptr };

	public:

		TArray<FVector2D> InitialPoints;
		TPolygon2<double> Polygon;
		FVector2D Inwards{ FVector2D::ZeroVector };

		int Size{ 0 };

		void Init(const TArray<FVector2D>& Points);

		FVertex* Begin() const { return Head; }
		void InsertAfter(FVertex* Node, FVertex* NewNode);
		void InsertBefore(FVertex* Node, FVertex* NewNode);
		void PushBack(FVertex* Node);
		void PushFront(FVertex* Node);
		void Erase(FVertex* Node);
	};

	enum EIntersectionEventType
	{
		Edge,
		Split
	};

	struct FIntersectionEvent
	{
		EIntersectionEventType Type;

		FVertex* V1{ nullptr };
		FVertex* V2{ nullptr };

		FVector2D Pos{ FVector2D::ZeroVector };
		double Dist{ INFINITY };

		FIntersectionEvent() {}
		FIntersectionEvent(FVertex* V1, FVertex* V2, FVector2D Pos, double Dist) :
			V1(V1), V2(V2), Pos(Pos), Dist(Dist)
		{}
	};
	
	struct FResultVertex
	{
		int32 Id {-1};
		FVector2D Pos {FVector::ZeroVector};
		int32 Depth {0};
		TArray<int32> Verts;
		
		FResultVertex(int32 Id, const FVector2D& Pos, int32 Depth) : 
			Id(Id), Pos(Pos), Depth(Depth)
		{}
	};

	struct FResultEdge
	{
		int32 V1, V2;
		FResultEdge(int32 V1, int32 V2) : V1(V1), V2(V2) {}
	};

	struct FResults
	{
		TArray<FResultVertex> Verts;		
		TArray<FResultEdge> Edges;
	};

	class SSkeleton
	{
		// SLAV for later use with split events (not implemented)
		TArray<LAV> SLav;
		LAV* Lav{ nullptr };
		TArray<FIntersectionEvent> PointQueue;

		TArray<FVertex*> Vertices;
		TArray<FEdge*> Edges;
	
	public:
		FResults Results;
		TArray<FVector2D> InitialPoints;
	
	private:
		FIntersectionEvent* GetNextEvent(FVertex* Vert);
		void HandleEventEdge(FIntersectionEvent* Event);
		void HandleEventSplit(FIntersectionEvent* Event);

		bool PopIntersectionEvent(FIntersectionEvent& Isec);
		void Reset();

	public:
		void Init(const TArray<FVector2D>& Points);
		void Rebuild();

		void Inset(float Value, TArray<TTuple<FResultEdge*, FVector2D>>& OutInsetVerts);

		int DebugDrawLimit{ 0 };
		int DebugDrawIndex{ 0 };
		bool bDebugDrawLAV{ false };
		TArray<TTuple<FVector2D, FVector2D>> Skeleton;		
		UWorld* World{ nullptr };
		
		void DebugDrawVertex(FVertex* Vert);

	};

}

#undef SWS
#undef SLS