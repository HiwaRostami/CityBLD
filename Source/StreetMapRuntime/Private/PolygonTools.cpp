#include "PolygonTools.h"

#include "Polygon2.h"
#include "Curve/GeneralPolygon2.h"
#include "ConstrainedDelaunay2.h"
#include "Arrangement2d.h"
#include "Generators/FlatTriangulationMeshGenerator.h"

UE_DISABLE_OPTIMIZATION

bool FPolygonTools::TriangulatePolygonV2(
	const TArray<FVector2D>& InPolygon,
	TArray<int32>& TriangulatedIndices, 
	bool& OutWindsClockwise)
{
	using namespace UE::Geometry;
	
	bool bReverseIt = Area(InPolygon) < 0.0f;
	
	FPolygon2d Polygon;
	FConstrainedDelaunay2d Triangulator;
	FFlatTriangulationMeshGenerator TriangulationMeshGen;

	auto RemapIdx = [&](int32 Idx) { return bReverseIt ? (InPolygon.Num() - Idx - 1) : Idx; };
	
	// SEE: UGeometryScriptLibrary_MeshPrimitiveFunctions::AppendTriangulatedPolygon
	{
		for (int32 Idx = 0; Idx < InPolygon.Num(); Idx += 1)
		{
			Polygon.AppendVertex(InPolygon[RemapIdx(Idx)]);
		}
		FGeneralPolygon2d GeneralPolygon(Polygon);
		
		{
			FArrangement2d Arrangement(Polygon.Bounds());
			// Arrangement2d builds a general 2d graph that discards orientation info ...
			Triangulator.FillRule = FConstrainedDelaunay2d::EFillRule::Odd;
			Triangulator.bOrientedEdges = true;
			Triangulator.bOutputCCW = true;
			Triangulator.bSplitBowties = false;
			for (FSegment2d Seg : GeneralPolygon.GetOuter().Segments())
			{
				Arrangement.Insert(Seg);
			}
			Triangulator.Add(Arrangement.Graph);
		}

		bool bTriangulationSuccess = Triangulator.Triangulate();

		// Even if bTriangulationSuccess is false, there may still be some triangles, so only fail if the mesh is empty
		if (Triangulator.Triangles.Num() == 0)
		{
			/// @TODO: ERROR
			return false;
		}

		TriangulationMeshGen.Vertices2D = Triangulator.Vertices;
		TriangulationMeshGen.Triangles2D = Triangulator.Triangles;
	}

	// SEE: UGeometryScriptLibrary_MeshPrimitiveFunctions::AppendPrimitive
	{
		FMeshShapeGenerator* Generator = &TriangulationMeshGen.Generate();
		TriangulatedIndices.Empty(Generator->TrianglePolygonIDs.Num() * 3);
		int32 NumTriangles = Generator->TrianglePolygonIDs.Num();
		for (int32 TriIdx = 0; TriIdx < NumTriangles; TriIdx += 1)
		{
			FIndex3i VertexIds = Generator->Triangles[TriIdx];
			TriangulatedIndices.Add(RemapIdx(VertexIds.A));
			TriangulatedIndices.Add(RemapIdx(VertexIds.B));
			TriangulatedIndices.Add(RemapIdx(VertexIds.C));
		}
	}

	OutWindsClockwise = Area( InPolygon ) < 0.0f;
	return true;
}

UE_ENABLE_OPTIMIZATION


// Based off "Efficient Polygon Triangulation" algorithm by John W. Ratcliff (http://flipcode.net/archives/Efficient_Polygon_Triangulation.shtml)
bool FPolygonTools::TriangulatePolygon( const TArray<FVector2D>& Polygon, TArray<int32>& TempIndices, TArray<int32>& TriangulatedIndices, bool& OutWindsClockwise )
{
	checkSlow( &TempIndices != &TriangulatedIndices );
	TriangulatedIndices.Reset();
	OutWindsClockwise = false;

	int32 NumVertices = Polygon.Num();
	if( NumVertices < 3 )
	{
		return false;
	}

	// Allocate and initialize a list of vertex indices for the new polygon
	TempIndices.SetNumUninitialized( NumVertices );
	int32* VertexIndices = TempIndices.GetData();

	// We want a counter-clockwise polygon
	OutWindsClockwise = Area( Polygon ) < 0.0f;
	if( !OutWindsClockwise )
	{
		for( int32 PointIndex = 0; PointIndex < NumVertices; PointIndex++ )
		{
			VertexIndices[ PointIndex ] = PointIndex;
		}
	}
	else
	{
		for( int32 PointIndex = 0; PointIndex < NumVertices; PointIndex++ )
		{
			VertexIndices[ PointIndex ] = ( NumVertices - 1 ) - PointIndex;
		}
	}

	// Remove NumVertices-2 vertices, creating one triangle every time 
	int32 ErrorDetectionCounter = 2 * NumVertices;
	for( int32 V = NumVertices - 1; NumVertices > 2; )
	{
		// If we loop, it is probably a non-simple polygon
		if( --ErrorDetectionCounter <= 0 )
		{
			// Bad polygon!  This can happen if there are adjacent points that are exactly overlapping
			return false;
		}

		// Three consecutive vertices in current polygon, <u,v,w>
		const int32 U = ( V < NumVertices ) ? V : 0;
		V = ( ( U + 1 ) < NumVertices ) ? U + 1 : 0;
		const int32 W = ( ( V + 1 ) < NumVertices ) ? V + 1 : 0;

		if( Snip( Polygon, U, V, W, NumVertices, VertexIndices ) )
		{
			// Output triangle as indices into the original polygon arrayyy
			TriangulatedIndices.Add( VertexIndices[ U ] );
			TriangulatedIndices.Add( VertexIndices[ V ] );
			TriangulatedIndices.Add( VertexIndices[ W ] );

			/* Remove V from remaining polygon */
			for( int32 S = V, T = V + 1; T < NumVertices; S++, T++ )
			{
				VertexIndices[ S ] = VertexIndices[ T ]; 
			}
			NumVertices--;

			// Reset error detection counter
			ErrorDetectionCounter = 2 * NumVertices;
		}
	}

	return true;
}

