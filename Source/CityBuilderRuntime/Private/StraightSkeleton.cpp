// Copyright 2023 WorldBLD. All rights reserved.

#include "StraightSkeleton.h" 
#include "Algo/Reverse.h"
#include "Engine/World.h"

namespace StraightSkeleton
{
	FEdge::FEdge(FVertex* V1, FVertex* V2) : V1(V1), V2(V2)
	{}

	FVector2D FEdge::GetNearestPoint(FVector2D Point)
	{
		return FSegment2d(V1->Pos, V2->Pos).NearestPoint(Point);
	}

	void FVertex::Init()
	{
		FVector2D L, R;
		GetEdgesDirections(L, R);
		bReflex = FVector2D::CrossProduct(L, R) < 0;
		Bisector = (L + R).GetSafeNormal() * (bReflex ? -1 : 1);
	}

	void FVertex::GetEdgesDirections(FVector2D& L, FVector2D& R, bool Normalize)
	{
		if (EdgeL && EdgeR)
		{
			L = EdgeL->V1->Pos - EdgeL->V2->Pos;
			R = EdgeR->V2->Pos - EdgeR->V1->Pos;

			if (Normalize)
			{
				L.Normalize();
				R.Normalize();
			}
		}
	}

	void LAV::InsertAfter(FVertex* Vert, FVertex* NewVert)
	{
		NewVert->Prev = Vert;
		NewVert->Next = Vert->Next;
		Vert->Next->Prev = NewVert;
		Vert->Next = NewVert;
		if (Tail == Vert) Tail = NewVert;
		Size++;
	}

	void LAV::InsertBefore(FVertex* Vert, FVertex* NewVert)
	{
		NewVert->Prev = Vert->Prev;
		NewVert->Next = Vert;
		Vert->Prev->Next = NewVert;
		Vert->Prev = NewVert;
		if (Head == Vert) Head = NewVert;
		Size++;
	}

	void LAV::PushBack(FVertex* Vert)
	{
		if (Head == nullptr)
		{
			Head = Vert;
			Tail = Vert;
			Vert->Next = Vert;
			Vert->Prev = Vert;
			++Size;
			return;
		}
		InsertAfter(Tail, Vert);
	}

	void LAV::PushFront(FVertex* Node)
	{
		if (Head == nullptr)
		{
			Head = Node;
			Tail = Node;
			Node->Next = Node;
			Node->Prev = Node;
			++Size;
			return;
		}
		InsertBefore(Head, Node);
	}

	void LAV::Erase(FVertex* Node)
	{
		if (Size == 1)
		{
			Size = 0;
			Head = nullptr;
			return;
		}
		if (Head == Node) Head = Node->Next;
		Node->Prev->Next = Node->Next;
		Node->Next->Prev = Node->Prev;
		Node->Prev = nullptr;
		Node->Next = nullptr;
		Size--;
	}

	void LAV::Init(const TArray<FVector2D>& Points)
	{
		InitialPoints.Reset(Points.Num());
		InitialPoints.Append(Points);
		Polygon.SetVertices(InitialPoints);

		if (!Polygon.IsClockwise())
		{
			Algo::Reverse(InitialPoints);
			Polygon.SetVertices(InitialPoints);
		}

		Inwards = FVector2D(Polygon.IsClockwise() ? FVector::LeftVector : FVector::RightVector);
	}

	/////////////////////////////////////////////////////////////////////////////////////////////

	bool SSkeleton::PopIntersectionEvent(FIntersectionEvent& Isec)
	{
		if (!PointQueue.IsEmpty())
		{
			PointQueue.Sort([](const FIntersectionEvent& Isec1, const FIntersectionEvent& Isec2) {
				return Isec1.Dist > Isec2.Dist;
				});

			Isec = PointQueue.Pop();
			return true;
		}
		return false;
	}

	void SSkeleton::Inset(float Value, TArray<TTuple<FResultEdge*, FVector2D>>& InsetVerts)
	{
		Value = FMath::Clamp(Value, 0, 1.0f);
				
		if (!InitialPoints.Num())
		{
			return;
		}

		if (!Results.Verts.Num())
		{
			Rebuild();
		}

		InsetVerts.Reset(InitialPoints.Num());

		for (auto& Edge : Results.Edges)
		{
			const FResultVertex& V1 = Results.Verts[Edge.V1];
			const FResultVertex& V2 = Results.Verts[Edge.V2];

			bool bCenterline = V1.Depth && V2.Depth;
			bool bDepthOne = (V1.Depth || V2.Depth) && !bCenterline;

			if (bDepthOne)
			{
				FVector2D Inset = V1.Pos + (V2.Pos - V1.Pos) * Value;
				InsetVerts.Push(TTuple<FResultEdge*, FVector2D>(&Edge, Inset));
			}			
		}

		InsetVerts.Sort([](const TTuple<FResultEdge*, FVector2D>& Tuple1, const TTuple<FResultEdge*, FVector2D> Tuple2) {
			return Tuple1.Get<0>()->V1 < Tuple2.Get<0>()->V1;
		});

	}

	void SSkeleton::Init(const TArray<FVector2D>& Points)
	{
		Reset();
		InitialPoints.Reset();
		InitialPoints.Append(Points);
	}

	void SSkeleton::Reset()
	{
		SLav.Reset();
		PointQueue.Reset();

		for (FVertex* Vert : Vertices) { delete Vert; }
		for (FEdge* Edge : Edges) { delete Edge; }
		Vertices.Reset();
		Edges.Reset();
	}

	FIntersectionEvent* SSkeleton::GetNextEvent(FVertex* Vert)
	{
		check(Lav);

		if (Vert->bReflex)
		{
			// TODO: Split event
		}

		FVertex* VertL = Vert->Prev;
		FVertex* VertR = Vert->Next;

		FLine2d Bisec(Vert->Pos, Vert->Bisector);
		FLine2d BisecL(VertL->Pos, VertL->Bisector);
		FLine2d BisecR(VertR->Pos, VertR->Bisector);

		FVector2D IsecPosL, IsecPosR;
		bool bIsecL = Bisec.IntersectionPoint(BisecL, IsecPosL);
		bool bIsecR = Bisec.IntersectionPoint(BisecR, IsecPosR);

		FIntersectionEvent IsecL, IsecR;
		if (bIsecL && Lav->Polygon.Contains(IsecPosL))
		{
			FVector2D Nearest = Vert->EdgeL->GetNearestPoint(IsecPosL);
			double Distance = FVector2D::Distance(Nearest, IsecPosL);
			IsecL = FIntersectionEvent(VertL, Vert, IsecPosL, Distance);
		}
		else bIsecL = false;

		if (bIsecR && Lav->Polygon.Contains(IsecPosR))
		{
			FVector2D Nearest = Vert->EdgeR->GetNearestPoint(IsecPosR);
			double Distance = FVector2D::Distance(Nearest, IsecPosR);
			IsecR = FIntersectionEvent(Vert, VertR, IsecPosR, Distance);
		}
		else bIsecR = false;

		// Closest
		FIntersectionEvent* Isec = NULL;
		if (bIsecL && bIsecR)
		{
			Isec = IsecL.Dist < IsecR.Dist ? &IsecL : &IsecR;
		}
		else if (bIsecL || bIsecR)
		{
			Isec = bIsecL ? &IsecL : &IsecR;
		}

		if (Isec && !Isec->V1->bVisited && !Isec->V2->bVisited)
		{
			Isec->Type = EIntersectionEventType::Edge;
			return &PointQueue.Add_GetRef(*Isec);
		}

		return NULL;
	}

	void SSkeleton::HandleEventEdge(FIntersectionEvent* Event)
	{
		// Create a new vertex
		FVertex* Vert = new FVertex(Vertices.Num(), Event->Pos);

		check(Lav);
		Vertices.Add(Vert);
		Lav->InsertBefore(Event->V2, Vert);

		int Depth = FMath::Min(Event->V1->Depth, Event->V2->Depth) + 1;

		// Add to result
		FResultVertex& ResVert = Results.Verts.Add_GetRef(FResultVertex(Vert->Id, Vert->Pos, Depth));
		ResVert.Verts.Add(Event->V1->Id);
		ResVert.Verts.Add(Event->V2->Id);
		Results.Verts[Event->V1->Id].Verts.AddUnique(ResVert.Id);
		Results.Verts[Event->V2->Id].Verts.AddUnique(ResVert.Id);
		Results.Edges.Push(FResultEdge(Vert->Prev->Id, ResVert.Id));
		Results.Edges.Push(FResultEdge(Vert->Next->Id, ResVert.Id));

		// Setup LAV
		Vert->Prev = Event->V1->Prev;
		Vert->Next = Event->V2->Next;
		Event->V1->Prev->Next = Vert;
		Event->V2->Next->Prev = Vert;

		// Setup edges
		Vert->EdgeL = Event->V1->EdgeL;
		Vert->EdgeR = Event->V2->EdgeR;

		Vert->Init();
		Vert->Depth = Depth;

		GetNextEvent(Vert);

	}

	void SSkeleton::HandleEventSplit(FIntersectionEvent* Event)
	{
		// TODO
	}

	void SSkeleton::Rebuild()
	{
		Results.Verts.Reset(InitialPoints.Num() * 2);
		Reset();

		Lav = &SLav.AddDefaulted_GetRef();
		Lav->Init(InitialPoints);

		for (int i = 0; i < InitialPoints.Num(); i++)
		{			
			FVertex* Vert = new FVertex(i, InitialPoints[i]);
			Vertices.Add(Vert);
			Lav->PushBack(Vert);			
		}

		FVertex* Vert = Lav->Begin();
		for (int i = 0; i < Lav->Size; i++)
		{
			FEdge* Edge = new FEdge(Vert, Vert->Next);
			Vert->EdgeR = Edge;
			Vert->Next->EdgeL = Edge;
			Edges.Add(Edge);

			Vert = Vert->Next;			
		}

		Vert = Lav->Begin();
		for (int i = 0; i < Lav->Size; i++)
		{
			Vert->Init();
			Vert = Vert->Next;
		}

		Vert = Lav->Begin();
		for (int i = 0; i < Lav->Size; i++)
		{
			GetNextEvent(Vert);
			Vert = Vert->Next;
		}
		
		Vert = Lav->Begin();
		for (int i = 0; i < Lav->Size; i++)
		{
			FResultVertex& ResVert = Results.Verts.Add_GetRef(FResultVertex(i, Vert->Pos, 0));
			int IPrev = (i - 1 + Lav->Size) % Lav->Size;
			int INext = (i + 1 + Lav->Size) % Lav->Size;
			ResVert.Verts.AddUnique(IPrev);
			ResVert.Verts.AddUnique(INext);
			Results.Edges.Push(FResultEdge(i, INext));
			Vert = Vert->Next;
		}

		//////////////////////////////////////////////////////////////

		int i = 0;

		while (!PointQueue.IsEmpty())
		{
			FIntersectionEvent Isec;

			if (!PopIntersectionEvent(Isec))
				continue;

			if (Isec.V1->bVisited && Isec.V2->bVisited)
				continue;

			// Check if we have reached the end
			if (Isec.V2->Prev->Prev == Isec.V1)
			{
				Skeleton.Push({ Isec.Pos, Isec.V1->Pos });
				Skeleton.Push({ Isec.Pos, Isec.V2->Pos });
				Skeleton.Push({ Isec.Pos, Isec.V1->Prev->Pos });
				break;
			}

			// Push the result
			Skeleton.Push({ Isec.Pos, Isec.V1->Pos });
			Skeleton.Push({ Isec.Pos, Isec.V2->Pos });

			Isec.V1->bVisited = true;
			Isec.V2->bVisited = true;

			if (Isec.Type == EIntersectionEventType::Edge)
			{
				HandleEventEdge(&Isec);
			}
			if (Isec.Type == EIntersectionEventType::Split)
			{
				HandleEventSplit(&Isec);
			}

			i += 1;
		}

		
	}

	void SSkeleton::DebugDrawVertex(FVertex* Vert)
	{
		FVector2D L, R;
		Vert->GetEdgesDirections(L, R);

		UKismetSystemLibrary::DrawDebugLine(World,
			FV3(Vert->Pos),
			FV3(Vert->Pos) + FV3(L) * 1000.0f,
			FColor::Green, 30.0, 40.0f
		);

		UKismetSystemLibrary::DrawDebugLine(World,
			FV3(Vert->Pos),
			FV3(Vert->Pos) + FV3(R) * 1000.0f,
			FColor::Red, 30.0, 40.0f
		);

		UKismetSystemLibrary::DrawDebugLine(World,
			FV3(Vert->Pos),
			FV3(Vert->Pos) + FV3(Vert->Bisector) * 1000.0f,
			FColor::Yellow, 30.0, 40.0f
		);
	}

}

#undef FV3