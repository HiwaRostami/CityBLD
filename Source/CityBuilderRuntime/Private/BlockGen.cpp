// Copyright WorldBLD LLC. All rights reserved. 

#include "BlockGen.h"

#include "IBlockShapeInterface.h"
#include "RoadNetwork.h"
#include "ICityKitElementInterface.h"

#include "Engine/World.h"
#include "Components/SplineComponent.h"
#include "Components/DynamicMeshComponent.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Algo/Reverse.h"

#include "GeometryScript/MeshPrimitiveFunctions.h"
#include "GeometryScript/MeshRemeshFunctions.h"

///////////////////////////////////////////////////////////////////////////////////////////////////

enum EDebugLoopGenerationMode
{
	Disabled = 0,
	RoadSplineCopy = 1,
	RoadSplineVsOffsetSpline = 2,
	RoadSplineVsOffsetSplineNoFixups = 3,
	OffsetSpline = 4,
};

TAutoConsoleVariable<int32> CVar_CityBld_BlockGen_DebugLoopGeneration(
	TEXT("CityBld.BlockGen.DebugLoopGeneration"),
	0,
	TEXT("Used for debugging BlockShape generation. [0] = disabled, [1] = debug road spline copy, [2] = debug road spline vs offset spline, [3] = debug offset spline"),
	ECVF_SetByConsole);

///////////////////////////////////////////////////////////////////////////////////////////////////

UBlockGenFunctionLibrary::UBlockGenFunctionLibrary(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	// Empty
}

///////////////////////////////////////////////////////////////////////////////////////////////////

struct FNodeMapping
{
	const FRoadNodeView* NodeRef {nullptr};
	TArray<int32> SplineMap;
	bool bIsFlipped {false};
};

static void GenerateInitialSplineFromRoadLoop(
	USplineComponent* BorderSpline,
	AActor* StartingActor,
	TMap<AActor*, FNodeMapping>& NodeMap,
	TMap<int32, AActor*>& SplineIdxToNodeActor,
	bool bUseReverseTraversalOrder,
	TArray<AActor*>& InOutTraversalOrder,
	bool& bOutIsLoop);

struct FRoadIntersectionInfo
{
	int32 RoadIdx {-1};
	FVector Point1 {FVector::ZeroVector};
	FVector Point2 {FVector::ZeroVector};
	FVector Direction {FVector::ZeroVector};
	FVector Left {FVector::ZeroVector};
	float Width {0.0f};
	FVector Inset {FVector::ZeroVector};
	FPlane IntersectionPlane;
	FPlane IntersectionPlaneParallel;
	TArray<int32> Indices;

	FVector RayStart() const { return Point1 + Inset + Direction * Width; }
	FPlane Plane() const     { return FPlane(Point2 + Inset - Direction * Width, Inset.GetSafeNormal()); }
	FPlane PerpPlane() const { return FPlane(Point2 + Inset - Direction * Width, Direction.GetSafeNormal()); }

	FVector Intersect(const FRoadIntersectionInfo& Other) const { return Other.Intersect(RayStart(), Direction); }
	FVector Intersect(const FVector& SegmentOrigin, const FVector& SegmentDirection) const
	{
		// Perform a Ray x Plane intersection test to figure out where the roads meet.
		// NOTE: This only works if the roads are not parallel.
		bool bNearlyParallel = FMath::IsNearlyEqual(FVector::DotProduct(Direction, SegmentDirection), 1.0f);
		if (bNearlyParallel)
		{
			return FMath::Lerp(RayStart(), SegmentOrigin, 0.5f);
		}
		return FMath::RayPlaneIntersection(SegmentOrigin, SegmentDirection, Plane());
	}
};

///////////////////////////////////////////////////////////////////////////////////////////////////

void UBlockGenFunctionLibrary::RegenerateBlockShapeMesh( 
	AActor* BlockShapeActor, 
	const FBlockShapeMeshGenerationParams& Params,
	FBlockGenResult& OutResult)
{
	OutResult = FBlockGenResult();

	if (!IsValid(BlockShapeActor))
	{
		CITYBLD_LOG(LogCityBuild, OutResult, Error, TEXT("[RegenerateBlockShapeMesh] Invalid actor"));
		return;
	}

	if (!UKismetSystemLibrary::DoesImplementInterface(BlockShapeActor, UBlockShapeInterface::StaticClass()))
	{
		CITYBLD_LOG(LogCityBuild, OutResult, Error, TEXT("[RegenerateBlockShapeMesh] Actor %s does not implement IBlockShapeInterface"), 
				*UKismetSystemLibrary::GetDisplayName(BlockShapeActor));
		return;
	}

	USplineComponent* BorderSpline = IBlockShapeInterface::Execute_GetBlockBorderSpline(BlockShapeActor);
	UDynamicMeshComponent* DynamicMeshComp = IBlockShapeInterface::Execute_GetBlockDynamicMesh(BlockShapeActor);

	if (!IsValid(BorderSpline))
	{
		CITYBLD_LOG(LogCityBuild, OutResult, Error, TEXT("[RegenerateBlockShapeMesh] Actor %s does not provide a BorderSpline (check implementation in BP)"), 
				*UKismetSystemLibrary::GetDisplayName(BlockShapeActor));
		return;
	}

	if (!BorderSpline->IsClosedLoop())
	{
		CITYBLD_LOG(LogCityBuild, OutResult, Error, TEXT("[RegenerateBlockShapeMesh] %s.BorderSpline does not have a closed BorderSpline"), 
				*UKismetSystemLibrary::GetDisplayName(BlockShapeActor));
		return;
	}

	FGeometryScriptVectorList VectorList;
	TArray<FVector2D> FlatVerts;

	VectorList.Reset(); // Ensure we have a list pointer

	// (A) Sample points along BorderSpline
	float TotalLength = BorderSpline->GetSplineLength();
	float CurrentDistance = 0.0f;
	UCitySplineAlgorithms::VisitPointsAlongSpline(BorderSpline, 0.0f, BorderSpline->GetSplineLength(), Params.SplineSampleSettings, [&](float CurrentDistance)
	{
		FVector Location = BorderSpline->GetLocationAtDistanceAlongSpline(CurrentDistance, ESplineCoordinateSpace::Local);
		VectorList.List->Add(Location);
		FlatVerts.Add(FVector2D(Location));
		return true;
	});

	// (B) Call "Append Triangulated Polygon"
	FGeometryScriptPrimitiveOptions Options;
	FTransform Transform;
	UGeometryScriptLibrary_MeshPrimitiveFunctions::AppendTriangulatedPolygon(DynamicMeshComp->GetDynamicMesh(),
			Options, Transform, FlatVerts, /* Allow Self Intersections? */ true);

	// (B+) Remesh to make the triangles be spread more evenly
	if (Params.GenerationMode == EBlockShapeGenerationMode::SnapToGround)
	{
		FGeometryScriptRemeshOptions RemeshOptions;
		RemeshOptions.bAutoCompact = false;
		FGeometryScriptUniformRemeshOptions UniformOptions;
		UniformOptions.TargetTriangleCount = 2000;
		UGeometryScriptLibrary_RemeshingFunctions::ApplyUniformRemesh(DynamicMeshComp->GetDynamicMesh(), RemeshOptions, UniformOptions);
	}

	// (C) Deform the mesh to counter to our implied surface.
	// First, flatten the spline so "InaccurateFindNearest()" is actually very accurate.
	FSplineCurves FlattenedSpline;
	UCitySplineAlgorithms::GetFlattenedSplineCurve(BorderSpline, FlattenedSpline);
	
	// Iterate through the verts and adjust their heights (probably needs some averaging).
	TFunction<void(FDynamicMesh3&)> EditFunc {nullptr};
	switch (Params.GenerationMode)
	{
		case EBlockShapeGenerationMode::Flat: {
			EditFunc = [&](FDynamicMesh3& EditMesh)
			{
				for (int32 VertexID : EditMesh.VertexIndicesItr())
				{
					FVector Position = EditMesh.GetVertex(VertexID);
					Position.Z += Params.HeightOffset;
					EditMesh.SetVertex(VertexID, Position);
				}
			};
			break; }
		case EBlockShapeGenerationMode::AlongSpline: {
			EditFunc = [&](FDynamicMesh3& EditMesh)
			{
				for (int32 VertexID : EditMesh.VertexIndicesItr())
				{
					FVector Position = EditMesh.GetVertex(VertexID);
					float DistSquared {0.0f};
					float Time = FlattenedSpline.Position.InaccurateFindNearest(Position, DistSquared);
					FVector CurveLocation = BorderSpline->GetLocationAtSplineInputKey(Time, ESplineCoordinateSpace::Local);
					Position.Z += Params.HeightOffset + CurveLocation.Z;
					EditMesh.SetVertex(VertexID, Position);
				}
			};
			break; }
		case EBlockShapeGenerationMode::SnapToGround: {
			EditFunc = [&](FDynamicMesh3& EditMesh)
			{
				UWorld* World = BlockShapeActor->GetWorld();
				if (!IsValid(World))
				{
					return;
				}

				const FVector Delta = FVector(0, 0, Params.GroundSnapTraceHeight);
				const FTransform ToWorld = BlockShapeActor->GetTransform();
				const FTransform ToActor = ToWorld.Inverse();
				FCollisionObjectQueryParams ObjectQueryParams;
				ObjectQueryParams.AddObjectTypesToQuery(ECC_WorldStatic);
				// @TODO: We problably need to ignore generated actors attached to the BlockShapeActor.
				FCollisionQueryParams QueryParams("RegenerateBlockShapeMesh", /* Trace Complex */ false, /* Ignore Actor */ BlockShapeActor);
				FHitResult HitResult;

				for (int32 VertexID : EditMesh.VertexIndicesItr())
				{
					FVector Position = EditMesh.GetVertex(VertexID);
					FVector WorldPosition = ToWorld.TransformPosition(Position);
					if (World->LineTraceSingleByObjectType(HitResult, WorldPosition + Delta, WorldPosition - Delta, ObjectQueryParams, QueryParams))
					{
						Position = ToActor.TransformPosition(HitResult.ImpactPoint);
					}
					Position.Z += Params.HeightOffset;
					EditMesh.SetVertex(VertexID, Position);
				}
			};
			break; }
		default:
			CITYBLD_LOG(LogCityBuild, OutResult, Error, TEXT("[RegenerateBlockShapeMesh] Invalid GenerationMode supplied"));
			break;
	}

	// Actually perform the deformation.
	if (EditFunc != nullptr)
	{
		DynamicMeshComp->GetDynamicMesh()->EditMesh(EditFunc, EDynamicMeshChangeType::DeformationEdit, 
				EDynamicMeshAttributeChangeFlags::VertexPositions, /* Defer Change Events? */ false);
	}

	OutResult.bSuccess = true;
}

void UBlockGenFunctionLibrary::TryGenerateBlockShapesAlongRoadLoop(
	const FBlockShapeFormationParams& Params,
	URoadNetworkSubsystem* RoadNetwork, 
	const FClosedRoadLoop& RoadLoop,
	FBlockGenResult& OutResult)
{
	OutResult = FBlockGenResult();
	
	if (!IsValid(RoadNetwork) || !IsValid(RoadNetwork->GetRoadProcessor()))
	{
		CITYBLD_LOG(LogCityBuild, OutResult, Error, TEXT("Road Network is Invalid"));
		return;
	}

	URoadNodeActorProcessor* RoadProcessor = RoadNetwork->GetRoadProcessor();
	AActor* BlockShapeActor = RoadProcessor->AllocateBlockShape();
	
	CreateSplineAlongRoads(Params, BlockShapeActor, RoadLoop, OutResult);

	if (!OutResult.bSuccess && BlockShapeActor)
	{
		BlockShapeActor->Destroy();
	}
}

void UBlockGenFunctionLibrary::CreateSplineAlongRoads(
	const FBlockShapeFormationParams& Params,
	AActor* BlockShapeActor,
	const FClosedRoadLoop& RoadLoop,
	FBlockGenResult& OutResult)
{
	if (!IsValid(BlockShapeActor))
	{
		CITYBLD_LOG(LogCityBuild, OutResult, Error, TEXT("[CreateSplineAlongRoads] Invalid actor"));
		return;
	}

	if (!UKismetSystemLibrary::DoesImplementInterface(BlockShapeActor, UBlockShapeInterface::StaticClass()))
	{
		CITYBLD_LOG(LogCityBuild, OutResult, Error, TEXT("[CreateSplineAlongRoads] Actor %s does not implement IBlockShapeInterface"), 
				*UKismetSystemLibrary::GetDisplayName(BlockShapeActor));
		return;
	}

#if WITH_EDITOR
	// NOTE: We need to make sure the actor is fully initialized so we can access its components.
	if (!BlockShapeActor->IsActorInitialized())
	{
		BlockShapeActor->UnregisterAllComponents();
		BlockShapeActor->RerunConstructionScripts();
		BlockShapeActor->RegisterAllComponents();
		BlockShapeActor->InitializeComponents();
		BlockShapeActor->PostInitializeComponents();
	}
#endif

	USplineComponent* BorderSpline = IBlockShapeInterface::Execute_GetBlockBorderSpline(BlockShapeActor);
	USplineComponent* InteriorSpline = IBlockShapeInterface::Execute_GetBlockInteriorSpline(BlockShapeActor);
	
	if (!IsValid(BorderSpline) || !IsValid(InteriorSpline))
	{
		CITYBLD_LOG(LogCityBuild, OutResult, Error, TEXT("[CreateSplineAlongRoads] Actor %s does not provide a BorderSpline/InteriorSpline (check implementation in BP)"), 
				*UKismetSystemLibrary::GetDisplayName(BlockShapeActor));
		return;
	}

	if (RoadLoop.Nodes.Num() == 0)
	{
		CITYBLD_LOG(LogCityBuild, OutResult, Error, TEXT("[CreateSplineAlongRoads] No RoadNodes provided"));
		return;
	}

	TMap<AActor*, FNodeMapping> NodeMap;

	// (A) Figure out a good average center as a starting point.
	AActor* RandomConnector {nullptr};
	FVector AverageCenter {FVector::ZeroVector};
	for (const FRoadNodeView& Node : RoadLoop.Nodes)
	{
		NodeMap.Emplace(Node.Actor).NodeRef = &Node;

		if (Node.PrimarySpline)
		{
			FBoxSphereBounds Bounds = Node.PrimarySpline->GetLocalBounds();
			AverageCenter += Node.PrimarySpline->GetComponentTransform().TransformPosition(Bounds.Origin);
		}
		else
		{
			RandomConnector = Node.Actor;
			AverageCenter += Node.Actor->GetActorLocation();
		}
	}

	AverageCenter /= (float)RoadLoop.Nodes.Num();
	BlockShapeActor->SetActorLocation(AverageCenter);

	// (B) Modify the spline to follow along the path.
	TMap<int32, AActor*> SplineIdxToNodeActor;
	TArray<AActor*> TraversalOrder;
	bool bIsLoop = false;
	GenerateInitialSplineFromRoadLoop(BorderSpline, RandomConnector ? RandomConnector : RoadLoop.Nodes[0].Actor, NodeMap, SplineIdxToNodeActor, 
			/* Traverse Backward? */ false, TraversalOrder, bIsLoop);

	if (!bIsLoop)
	{
		CITYBLD_LOG(LogCityBuild, OutResult, Error, TEXT("[CreateSplineAlongRoads] Selected roads do not form a loop!"));
		BorderSpline->ClearSplinePoints();
		return;
	}

	UE_LOG(LogCityBuild, Verbose, TEXT("[CreateSplineAlongRoads] %d nodes in loop"), TraversalOrder.Num());

	// (C) Figure out if the clockwise-ness of the curve
	// SEE: https://stackoverflow.com/a/1165943
	float Accumulator = 0.0f;
	bool bClockwise = UCitySplineAlgorithms::CalculateSplineWinding(BorderSpline, Accumulator);

	// Regenerate the spline so it is the correct winding.
	if (bClockwise)
	{
		UE_LOG(LogCityBuild, Verbose, TEXT("[CreateSplineAlongRoads] %s is %sclockwise (%.0f) - rewinding!"), 
				*UKismetSystemLibrary::GetDisplayName(BlockShapeActor), 
				(Accumulator < 0.f) ? TEXT("counter-") : TEXT(""), 
				Accumulator);

		NodeMap.Empty();
		for (const FRoadNodeView& Node : RoadLoop.Nodes)
		{
			NodeMap.Emplace(Node.Actor).NodeRef = &Node;
		}

		GenerateInitialSplineFromRoadLoop(BorderSpline, RandomConnector ? RandomConnector : RoadLoop.Nodes[0].Actor, NodeMap, SplineIdxToNodeActor, 
				/* Traverse Backward? */ true, TraversalOrder, bIsLoop);

		if (!bIsLoop)
		{
			CITYBLD_LOG(LogCityBuild, OutResult, Error, TEXT("[CreateSplineAlongRoads] Selected roads do not form a loop!"));
			BorderSpline->ClearSplinePoints();
			return;
		}

		bClockwise = UCitySplineAlgorithms::CalculateSplineWinding(BorderSpline, Accumulator);
	}

	UE_LOG(LogCityBuild, Verbose, TEXT("[CreateSplineAlongRoads] %s is %sclockwise (%.0f)"), 
			*UKismetSystemLibrary::GetDisplayName(BlockShapeActor), 
			(Accumulator < 0.f) ? TEXT("counter-") : TEXT(""), 
			Accumulator);

	if (bClockwise)
	{
		CITYBLD_LOG(LogCityBuild, OutResult, Error, TEXT("[CreateSplineAlongRoads] Could not create a counter-clockwise winding of roads!"));
		BorderSpline->ClearSplinePoints();
		return;
	}

	// DEBUG: Early out for road spline copying
	if (EDebugLoopGenerationMode::RoadSplineCopy == CVar_CityBld_BlockGen_DebugLoopGeneration.GetValueOnAnyThread())
	{
		BorderSpline->UpdateSpline();
		OutResult.bSuccess = true;
		return;
	}

	const bool bExperimentalCopyOffsetApporach = false;
	// EXPERIMENTAL METHOD - Simply use the CopyOffset function to help us create a better spline
	// @TODO: using copy-offset would allow us to re-use quite a bit of existing code used in other areas.
	//        One issue with this method is that we don't have a built-in way to remove excess points
	//        along really curvy areas yet. Maybe we need to make the curve and then run through it and pop
	//        off excess points? The issue though is that we want to retain "corners" / hard turns. Maybe
	//        we need to take a second derivative and find those spots where we can't remove them?
	if (bExperimentalCopyOffsetApporach)
	{
		TMap<int32, TArray<AActor*>> SplineIdxToRoadActors;
		TArray<AActor*> RelevantNodes;
		SplineIdxToNodeActor.GenerateValueArray(RelevantNodes);

		for (const auto& KVP : SplineIdxToNodeActor)
		{
			AActor* AssociatedActor = KVP.Value;
			const FRoadNodeView* AssociatedNode = NodeMap[AssociatedActor].NodeRef;
			TArray<AActor*>& RoadList = SplineIdxToRoadActors.Emplace(KVP.Key);

			if (AssociatedNode->PrimarySpline == nullptr)
			{
				for (const FRoadNetworkConnection& Conn : AssociatedNode->Connections)
				{
					if (RelevantNodes.Contains(Conn.Node))
					{
						RoadList.Add(Conn.Node);
					}
				}
			}
			else
			{
				RoadList.Add(AssociatedActor);
			}
		}

		FSplineCopyOffsetParams BorderOffsetParams;
		BorderOffsetParams.bMoveDestActorToRootOfSpline = false;
		BorderOffsetParams.bSimpleCopyOnly = false;
		BorderOffsetParams.bTrimEdgePoints = false;
		BorderOffsetParams.SplineSampleSettings = Params.SplineSampleSettings;
		BorderOffsetParams.SplineSampleSettings.NewPointDistanceThreshold = Params.NewPointDistanceThreshold;
		BorderOffsetParams.OffsetFunc = [&](float Distance, float& OutRight, float& OutUp)
		{
			OutRight = 0.0f;
			OutUp = 0.0f;
			float InputKey = BorderSpline->GetInputKeyValueAtDistanceAlongSpline(Distance);
			int32 SplineIdx = FMath::RoundToInt(InputKey);

			if (auto ActorListRef = SplineIdxToRoadActors.Find(SplineIdx))
			{
				const TArray<AActor*>& ActorList = *ActorListRef;
				for (AActor* AssociatedActor : ActorList)
				{
					const FRoadNodeView* AssociatedNode = NodeMap[AssociatedActor].NodeRef;
					float ThisRight = 0.5f * AssociatedNode->Width;
					if (AssociatedNode->Sidewalks.Num() > 0)
					{
						ThisRight += AssociatedNode->Sidewalks[0].Width;
					}
					OutRight = FMath::Max(OutRight, ThisRight);
				}
			}
		};

		FSplineCopyOffsetOutput BorderOffsetResult;
		UCitySplineAlgorithms::CopyAndOffsetSpline(BorderSpline, BorderOffsetParams, InteriorSpline, BorderOffsetResult);

		OutResult.bSuccess = BorderOffsetResult.bSuccess;
		OutResult.Errors.Append(BorderOffsetResult.Errors);
	}
	// TRIED AND TRUE METHOD - Try and figure out offset in a more complicated way
	else
	{
		// (D) Re-process the Curve but now we want to inset it to account for sidewalks. 
		// Store this into InteriorSpline temporarily.
		FSplineCurves FlattenedSpline;
		UCitySplineAlgorithms::GetFlattenedSplineCurve(BorderSpline, FlattenedSpline);

		int32 TotalNumberPoints = BorderSpline->GetNumberOfSplinePoints();
		InteriorSpline->ClearSplinePoints(/* Update? */ false);
		int32 LocalSplineIdx = -1;
		TArray<AActor*> JustRoadLoop;

		// Get just the loop of road pieces. We will sample their spline points.
		for (int32 SIdx = 0; SIdx < TotalNumberPoints; SIdx += 1)
		{
			// Iterate counter-clockwise to simplify our logic.
			int32 Idx = SIdx;
			AActor* AssociatedActor{ nullptr };
			const FRoadNodeView* AssociatedNode{ nullptr };

			if (auto ActorRef = SplineIdxToNodeActor.Find(Idx))
			{
				AssociatedActor = *ActorRef;
				AssociatedNode = NodeMap[AssociatedActor].NodeRef;
			}

			// Skip points with no association.
			if (!IsValid(AssociatedActor) || (AssociatedNode == nullptr))
			{
				continue;
			}

			// Skip over connectors (we only care about real roads for this part).
			if (AssociatedNode->PrimarySpline == nullptr)
			{
				continue;
			}

			JustRoadLoop.AddUnique(AssociatedNode->Actor);
			auto& RoadData = NodeMap[AssociatedActor];
		}

		UE_LOG(LogCityBuild, Verbose, TEXT("[CreateSplineAlongRoads] %d roads in loop"), JustRoadLoop.Num());

		// Generates information needed to figure out road x road intersections
		auto IntersectionInfoFromIdx = [&](int32 RIdx, bool bFromBeginning) -> FRoadIntersectionInfo
		{
			FRoadIntersectionInfo Info;
			Info.RoadIdx = RIdx;

			const auto& ThisRoadData = NodeMap[JustRoadLoop[RIdx]];
			const FRoadNodeView& ThisRoad = *ThisRoadData.NodeRef;
			Info.Indices = ThisRoadData.SplineMap;

			if (Info.Indices.Num() < 2)
			{
				CITYBLD_LOG(LogCityBuild, OutResult, Error, TEXT("[CreateSplineAlongRoads] Road does not have enough spline points!"));
				Info.RoadIdx = -1;
				return Info;
			}

			int32 StartIdx = bFromBeginning ? 0 : Info.Indices.Num() - 2;

			Info.Point1 = BorderSpline->GetLocationAtSplinePoint(Info.Indices[StartIdx], ESplineCoordinateSpace::Local);
			Info.Point2 = BorderSpline->GetLocationAtSplinePoint(Info.Indices[StartIdx + 1], ESplineCoordinateSpace::Local);
			Info.Direction = (Info.Point2 - Info.Point1).GetSafeNormal();
			Info.Left = -FVector::CrossProduct(FVector::UpVector, Info.Direction).GetSafeNormal();

			Info.Width = 0.5f * ThisRoad.Width;
			if (ThisRoad.Sidewalks.Num() > 0)
			{
				Info.Width += ThisRoad.Sidewalks[0].Width;
			}

			Info.Inset = Info.Width * Info.Left;

			return Info;
		};

		FVector LastPlacedPosition{ FVector::ZeroVector };
		bool bLastLocationValid{ false };
		TArray<FFloatRange> SampledRanges;
		// JustRoadLoop should now be a counter-clockwise loop of roads (with splines!).
		for (int32 RIdx = 0; RIdx < JustRoadLoop.Num(); RIdx += 1)
		{
			FRoadIntersectionInfo PrevRoadEnd = IntersectionInfoFromIdx((RIdx - 1 + JustRoadLoop.Num()) % JustRoadLoop.Num(), false);
			FRoadIntersectionInfo ThisRoadStart = IntersectionInfoFromIdx(RIdx, true);
			FRoadIntersectionInfo ThisRoadEnd = IntersectionInfoFromIdx(RIdx, false);
			FRoadIntersectionInfo NextRoadStart = IntersectionInfoFromIdx((RIdx + 1) % JustRoadLoop.Num(), true);

			if ((PrevRoadEnd.RoadIdx == -1) || (ThisRoadEnd.RoadIdx == -1) || (NextRoadStart.RoadIdx == -1))
			{
				continue;
			}

			float DistSquared{ 0.0f };
			FVector EndIntersectionPoint = ThisRoadEnd.Intersect(NextRoadStart);
			FVector StartIntersectionPoint = PrevRoadEnd.Intersect(ThisRoadStart);
			float TrueLineEndTime = FlattenedSpline.Position.InaccurateFindNearest(EndIntersectionPoint - ThisRoadEnd.Inset, DistSquared);
			float TrueLineStartTime = FlattenedSpline.Position.InaccurateFindNearest(StartIntersectionPoint - ThisRoadStart.Inset, DistSquared);

			TArray<FFloatRange> AllowedRanges;
			// Because we are a closed loop, we may need to split along the [... end) and [start ... )
			if (TrueLineStartTime <= TrueLineEndTime)
			{
				AllowedRanges.Add(FFloatRange(TrueLineStartTime, TrueLineEndTime));
			}
			else
			{
				float LastTime = BorderSpline->SplineCurves.Position.Points.Last().InVal;
				AllowedRanges.Add(FFloatRange(0, TrueLineEndTime));
				AllowedRanges.Add(FFloatRange(TrueLineStartTime, LastTime));
			}

			for (const FFloatRange& AllowedRange : AllowedRanges)
			{
				UE_LOG(LogCityBuild, Verbose, TEXT("[RoadIdx=%d] AllowedRange=[%.2f,%.2f)"), ThisRoadEnd.RoadIdx,
					AllowedRange.GetLowerBoundValue(), AllowedRange.GetUpperBoundValue());

				// Sample along the road spline segments.
				for (int32 SIdx = 0; SIdx < ThisRoadEnd.Indices.Num() - 1; SIdx += 1)
				{
					int32 Idx1 = ThisRoadEnd.Indices[SIdx];
					int32 Idx2 = ThisRoadEnd.Indices[SIdx + 1];
					FVector InnerPoint1 = BorderSpline->GetLocationAtSplinePoint(Idx1, ESplineCoordinateSpace::Local);
					FVector InnerPoint2 = BorderSpline->GetLocationAtSplinePoint(Idx2, ESplineCoordinateSpace::Local);
					float StartTime = FlattenedSpline.Position.InaccurateFindNearest(InnerPoint1, DistSquared);
					float EndTime = FlattenedSpline.Position.InaccurateFindNearest(InnerPoint2, DistSquared);

					FFloatRange MyRange = FFloatRange(FMath::Min(StartTime, EndTime), FMath::Max(StartTime, EndTime));
					if (!MyRange.Overlaps(AllowedRange))
					{
						// This segment isn't even captured.
						UE_LOG(LogCityBuild, Verbose, TEXT("[SplineIdx=%d] Skipped! (No overlap)"), Idx1);
						continue;
					}

					FFloatRange ConstrictedRange = FFloatRange::Intersection(MyRange, AllowedRange);
					FFloatRange OriginalConstrictedRange = ConstrictedRange;
					// @FIXME: Part of the range could already be covered (which is technically a BUG!) so let's filter out the badness.
					// NOTE: The issue appears to be sometimes the last spline index somehow wraps backwards into the spline which doesn't make any sense.
					for (const FFloatRange& CoveredRange : SampledRanges)
					{
						if (CoveredRange.Overlaps(ConstrictedRange))
						{
							auto Ranges = FFloatRange::Difference(ConstrictedRange, CoveredRange);
							if (Ranges.Num() > 0)
							{
								ConstrictedRange = Ranges[0];
								UE_LOG(LogCityBuild, Verbose, TEXT("[SplineIdx=%d] Range overlaps, constricting further [%.3f,%.3f)"), Idx1,
									ConstrictedRange.GetLowerBoundValue(), ConstrictedRange.GetUpperBoundValue());
							}
							else
							{
								ConstrictedRange = FFloatRange();
								UE_LOG(LogCityBuild, Verbose, TEXT("[SplineIdx=%d] Range overlaps with perfect overlap (constricting to nothing)"), Idx1);
								break;
							}
						}
					}

					// It's possible the range reduced to actually nothing
					if (!ConstrictedRange.HasLowerBound() || !ConstrictedRange.HasUpperBound())
					{
						UE_LOG(LogCityBuild, Verbose, TEXT("[SplineIdx=%d] Skipped! (too short)"), Idx1);
						continue;
					}

					StartTime = ConstrictedRange.GetLowerBoundValue();
					EndTime = ConstrictedRange.GetUpperBoundValue();

					float StartDistance = BorderSpline->GetDistanceAlongSplineAtSplineInputKey(StartTime);
					float EndDistance = BorderSpline->GetDistanceAlongSplineAtSplineInputKey(EndTime);

					if (FMath::Abs(StartDistance - EndDistance) < Params.SplineDistanceSampleThreshold)
					{
						UE_LOG(LogCityBuild, Verbose, TEXT("[SplineIdx=%d] Skipped! (too short)"), Idx1);
						continue;
					}

					SampledRanges.Add(OriginalConstrictedRange);

					UE_LOG(LogCityBuild, Verbose, TEXT("[SplineIdx=%d] (End=%d) Constricted=[%.3f,%.3f) x [%.2f,%.2f)"), Idx1, Idx2,
						ConstrictedRange.GetLowerBoundValue(), ConstrictedRange.GetUpperBoundValue(),
						StartDistance, EndDistance);

					const float MinNewPointThreshold = Params.NewPointDistanceThreshold * Params.NewPointDistanceThreshold;
					bool bDone = false;
					float Distance = StartDistance;
					while (!bDone)
					{
						FVector InnerPoint = BorderSpline->GetLocationAtDistanceAlongSpline(Distance, ESplineCoordinateSpace::Local);
						FVector InnerDirection = -BorderSpline->GetDirectionAtDistanceAlongSpline(Distance, ESplineCoordinateSpace::Local).GetSafeNormal();
						FVector InnerLeft = FVector::CrossProduct(FVector::UpVector, InnerDirection).GetSafeNormal();
						FVector InnerInset = ThisRoadEnd.Width * InnerLeft;

						FVector FinalLocation = InnerPoint + InnerInset;
						FVector Offset = FVector::ZeroVector;
						// DEBUG: Let us see how we are traversing through the different pieces of road.
						if (EDebugLoopGenerationMode::OffsetSpline == CVar_CityBld_BlockGen_DebugLoopGeneration.GetValueOnAnyThread())
						{
							Offset = FVector(0, 0, 0) + (FVector(0, 0, 1000) * (float)RIdx);
						}

						if ((InnerInset.Length() > (0.5 * ThisRoadEnd.Width)) &&
							!FMath::IsNearlyEqual(FVector::DotProduct(InnerDirection, InnerLeft), 1.0f) &&
							(!bLastLocationValid || (bLastLocationValid && ((LastPlacedPosition - FinalLocation).SquaredLength() > MinNewPointThreshold))) &&
							((EndIntersectionPoint - FinalLocation).SquaredLength() > MinNewPointThreshold) &&
							((StartIntersectionPoint - FinalLocation).SquaredLength() > MinNewPointThreshold))
						{
							LocalSplineIdx += 1;
							InteriorSpline->AddSplinePoint(FinalLocation + Offset, ESplineCoordinateSpace::Local, /* Update? */ false);
							InteriorSpline->SetSplinePointType(LocalSplineIdx, ESplinePointType::Linear, /* Update? */ false);
							LastPlacedPosition = FinalLocation;
							bLastLocationValid = true;
						}

						float DistanceBefore = Distance;
						float DistanceDelta = ((EndDistance > StartDistance) ? 1.0f : -1.0f) * Params.SplineSampleSettings.SamplingDistance;
						switch (Params.SplineSampleSettings.SamplingMode)
						{
						case ESplineSampleMode::Uniform: {
							Distance += DistanceDelta;
							break; }
						case ESplineSampleMode::CurvatureThreshold: {
							Distance = UCitySplineAlgorithms::FindNextDistanceThatMeetsCurvatureThreshold(BorderSpline, 
									Distance, DistanceDelta, EndDistance, Params.SplineSampleSettings);
							break; }
						}
						bDone = (EndDistance > StartDistance) ? (Distance >= EndDistance) : (Distance <= EndDistance);
					}
				}
			}

			FVector Offset = FVector::ZeroVector;
			// DEBUG: Let us see how we are traversing through the different pieces of road.
			if (EDebugLoopGenerationMode::OffsetSpline == CVar_CityBld_BlockGen_DebugLoopGeneration.GetValueOnAnyThread())
			{
				Offset = FVector(0, 0, 500) + (FVector(0, 0, 1000) * (float)RIdx);
			}

			LocalSplineIdx += 1;
			InteriorSpline->AddSplinePoint(EndIntersectionPoint + Offset, ESplineCoordinateSpace::Local, /* Update? */ false);
			InteriorSpline->SetSplinePointType(LocalSplineIdx, ESplinePointType::Linear, /* Update? */ false);
			LastPlacedPosition = EndIntersectionPoint;
			OutResult.IntersectionPoints.Add(EndIntersectionPoint);
			bLastLocationValid = true;
		}
		InteriorSpline->UpdateSpline();

		/// @TODO: Remove points that are not needed (no curvature change)

		OutResult.bSuccess = true;
	} // END - TRIED AND TRUE METHOD

	// (E) Make the Border the final spline (clear the interior spline).
	// DEBUG: Let us skip this step in case we want to look at roads vs offset
	if (EDebugLoopGenerationMode::RoadSplineVsOffsetSpline != CVar_CityBld_BlockGen_DebugLoopGeneration.GetValueOnAnyThread())
	{
		BorderSpline->ClearSplinePoints();
		FSplineCopyOffsetOutput CopyOffsetResult;
		CopyOffsetResult.bSourceClockwiseWinding = bClockwise;
		CopyOffsetResult.SourceWindingValue = Accumulator;

		UCitySplineAlgorithms::CopySplineIntoSpline(/* Dest */ BorderSpline, /* Source */ InteriorSpline, &OutResult.ShapePoints);
		if (Params.SplineSampleSettings.bRemoveSelfIntersections &&
			(EDebugLoopGenerationMode::RoadSplineVsOffsetSplineNoFixups != CVar_CityBld_BlockGen_DebugLoopGeneration.GetValueOnAnyThread()))
		{
			FSelfIntersectionParams FixupParams;
			FixupParams.ZHeightThreshold = Params.SplineSampleSettings.SelfIntersectionZHeightThreshold;
			FixupParams.WindingThreshold = Params.SplineSampleSettings.SelfIntersectionWindingThreshold;
			UCitySplineAlgorithms::FixupLinearSplineSelfIntersections(BorderSpline, FixupParams, CopyOffsetResult);
			if (!CopyOffsetResult.bSuccess)
			{
				OutResult.bSuccess = false;
				CITYBLD_LOG(LogCityBuild, OutResult, Error, 
						TEXT("Fixing up self-intersections failed, meaning too large of an offset was applied inverting the curve."));
				OutResult.Errors.Append(CopyOffsetResult.Errors);
			}
		}
		InteriorSpline->ClearSplinePoints();
	}

	BorderSpline->UpdateSpline();
	InteriorSpline->UpdateSpline();

	// Finally, update the splines one last time.
	if (OutResult.bSuccess)
	{
		IBlockShapeInterface::Execute_AcceptBlockGenResult(BlockShapeActor, OutResult);
	}
}

static void GenerateInitialSplineFromRoadLoop(
	USplineComponent* BorderSpline,
	AActor* StartingActor,
	TMap<AActor*, FNodeMapping>& NodeMap,
	TMap<int32, AActor*>& SplineIdxToNodeActor,
	bool bUseReverseTraversalOrder,
	TArray<AActor*>& InOutTraversalOrder,
	bool& bOutIsLoop)
{
	SplineIdxToNodeActor.Empty();

	BorderSpline->ClearSplinePoints();

	AActor* CurrentNode = StartingActor;
	AActor* LastNode = nullptr;
	FVector LastNodeLoc {FVector::ZeroVector};
	TArray<AActor*> VisitedNodes;
	int32 LocalSplineIdx = -1;
	const bool bSkipDuplicatePoints = true;

	if (bUseReverseTraversalOrder && (InOutTraversalOrder.Num() > 0))
	{
		CurrentNode = InOutTraversalOrder.Last();
		StartingActor = CurrentNode;
		InOutTraversalOrder.Pop();
	}

	int32 LoopIdx = -1;
	while (!VisitedNodes.Contains(CurrentNode))
	{
		if (!bUseReverseTraversalOrder)
		{
			InOutTraversalOrder.AddUnique(CurrentNode);
		}
		LoopIdx += 1;
		UE_LOG(LogCityBuild, Verbose, TEXT("[GenerateInitialSplineFromRoadLoop] (%d) Visiting %s"),
				LoopIdx, *UKismetSystemLibrary::GetDisplayName(CurrentNode));

		VisitedNodes.AddUnique(CurrentNode);
		const FRoadNodeView& Node = *NodeMap[CurrentNode].NodeRef;

		// DEBUG: Allow us to take a peek at the spline looping internals.
		FVector Offset = FVector::ZeroVector;
		if (EDebugLoopGenerationMode::RoadSplineCopy == CVar_CityBld_BlockGen_DebugLoopGeneration.GetValueOnAnyThread())
		{
			Offset = FVector(0,0,1000) * (float)LoopIdx;
		}
		
		if (IsValid(Node.PrimarySpline))
		{
			bool bFlip = false;
			const int32 NumSplinePoints = Node.PrimarySpline->GetNumberOfSplinePoints();
			// Make sure we copy the other spline along the correct winding direction.
			if (LastNode && (NumSplinePoints > 1))
			{
				FVector FirstLoc = Node.PrimarySpline->GetLocationAtSplinePoint(0, ESplineCoordinateSpace::World);
				FVector LastLoc = Node.PrimarySpline->GetLocationAtSplinePoint(NumSplinePoints - 1, ESplineCoordinateSpace::World);
				if ((LastLoc - LastNodeLoc).SquaredLength() < (FirstLoc - LastNodeLoc).SquaredLength())
				{
					bFlip = true;
					UE_LOG(LogCityBuild, Verbose, TEXT("[GenerateInitialSplineFromRoadLoop] %s is 'flipped'"),
							*UKismetSystemLibrary::GetDisplayName(CurrentNode));
				}
			}
			/// @FIXME: This kind of works but in the "one road loop" case but needs more careful thought
			// If we are just starting to traverse but are trying a reversal, the first element should always be flipped?
			else if (!LastNode && (NodeMap.Num() == 2) && bUseReverseTraversalOrder)
			{
				bFlip = true;
			}

			NodeMap[Node.Actor].bIsFlipped = bFlip;

			for (int32 SIdx = 0; SIdx < NumSplinePoints; SIdx += 1)
			{
				int32 Idx = SIdx;
				// In the case of flipping, we basically are just iterating backwards.
				if (bFlip)
				{
					Idx = NumSplinePoints - SIdx - 1;
				}

				FVector SplineWorldLoc = Node.PrimarySpline->GetLocationAtSplinePoint(Idx, ESplineCoordinateSpace::World);
				float DistFromLast = LastNode ? (LastNodeLoc - SplineWorldLoc).Length() : -1.0f;

				// If we are basically at the same point, skip.
				if (bSkipDuplicatePoints && LastNode && (DistFromLast < 10.0f))
				{
					NodeMap[Node.Actor].SplineMap.Add(LocalSplineIdx);
					BorderSpline->SetSplinePointType(LocalSplineIdx, ESplinePointType::Linear, /* Update? */ false);
					continue;
				}

				LastNodeLoc = SplineWorldLoc;

				LocalSplineIdx += 1;
				NodeMap[Node.Actor].SplineMap.Add(LocalSplineIdx);

				SplineIdxToNodeActor.Emplace(LocalSplineIdx) = Node.Actor;
				BorderSpline->AddSplinePoint(SplineWorldLoc + Offset, ESplineCoordinateSpace::World, /* Update? */ false);
				FVector ArriveTangent = Node.PrimarySpline->GetArriveTangentAtSplinePoint(Idx, ESplineCoordinateSpace::World);
				FVector LeaveTangent  = Node.PrimarySpline->GetLeaveTangentAtSplinePoint(Idx, ESplineCoordinateSpace::World);
				// Need to swap AND invert for this to be correct during a Flip.
				BorderSpline->SetTangentsAtSplinePoint(LocalSplineIdx, 
						bFlip ? -LeaveTangent : ArriveTangent,
						bFlip ? -ArriveTangent : LeaveTangent,
						ESplineCoordinateSpace::World, /* Update? */ false);
				BorderSpline->SetSplinePointType(LocalSplineIdx, Node.PrimarySpline->GetSplinePointType(Idx), /* Update? */ false);
			}
		}
		else
		{
			FVector Origin = Node.Actor->GetActorLocation();
			float DistFromLast = LastNode ? (LastNodeLoc - Origin).Length() : -1.0f;
			// if the points are basically the same then switch it to a constant point.
			if (bSkipDuplicatePoints && LastNode && (DistFromLast < 10.0f))
			{
				BorderSpline->SetSplinePointType(LocalSplineIdx, ESplinePointType::Linear, /* Update? */ false);
			}
			else
			{
				LocalSplineIdx += 1;
				BorderSpline->AddSplineWorldPoint(Origin + Offset);
				BorderSpline->SetSplinePointType(LocalSplineIdx, ESplinePointType::Linear, /* Update? */ false);
			}
			SplineIdxToNodeActor.Emplace(LocalSplineIdx) = Node.Actor;
			NodeMap[Node.Actor].SplineMap.Add(LocalSplineIdx);
			LastNodeLoc = Origin;
		}

		LastNode = CurrentNode;

		if (bUseReverseTraversalOrder && (InOutTraversalOrder.Num() > 0))
		{
			CurrentNode = InOutTraversalOrder.Last();
			InOutTraversalOrder.RemoveAt(InOutTraversalOrder.Num() - 1);
		}
		else
		{
			bool bFoundNext = false;
			bool bFoundStart = false;
			// Look for the next connection we can traverse to.
			for (int32 CIdx = 0; CIdx < Node.Connections.Num(); CIdx += 1)
			{
				int32 Idx = CIdx;
				const FRoadNetworkConnection& Conn = Node.Connections[Idx];
				if (Conn.Node == StartingActor)
				{
					bFoundStart = true;
				}
				if (NodeMap.Contains(Conn.Node) && !VisitedNodes.Contains(Conn.Node))
				{
					CurrentNode = Conn.Node;
					bFoundNext = true;
					break;
				}
			}

			if (!bFoundNext && bFoundStart)
			{
				CurrentNode = StartingActor;
			}
		}
	}

	BorderSpline->UpdateSpline();

	bOutIsLoop = (CurrentNode == StartingActor);
}

///////////////////////////////////////////////////////////////////////////////////////////////////

static void GenerateBlockShapeFromEdges_Internal(
	const FBlockShapeFormationParams& Params, 
	AActor* BlockShapeActor,
	TArray<struct FCityKitElementEdge> Edges, 
	FBlockGenResult& OutResult);

void UBlockGenFunctionLibrary::GenerateBlockShapeFromEdges(
	const FBlockShapeFormationParams& Params, 
	class URoadNetworkSubsystem* RoadNetwork,
	const TArray<struct FCityKitElementEdge>& Edges, 
	FBlockGenResult& OutResult)
{
	OutResult = FBlockGenResult();
	
	if (!IsValid(RoadNetwork))
	{
		CITYBLD_LOG(LogCityBuild, OutResult, Error, TEXT("Road Network is Invalid"));
		return;
	}

	URoadNodeActorProcessor* RoadProcessor = RoadNetwork->GetRoadProcessor();
	AActor* BlockShapeActor = RoadProcessor->AllocateBlockShape();

	GenerateBlockShapeFromEdges_Internal(Params, BlockShapeActor, Edges, OutResult);

	if (!OutResult.bSuccess && BlockShapeActor)
	{
		BlockShapeActor->Destroy();
	}
}

void UBlockGenFunctionLibrary::AdaptShapeToEdges(const FBlockShapeFormationParams& Params,
	class URoadNetworkSubsystem* RoadNetwork, AActor* TargetShapeActor, const TArray<struct FCityKitElementEdge>& Edges,
	FBlockGenResult& OutResult)
{
	OutResult = FBlockGenResult();
	
	if (!IsValid(RoadNetwork))
	{
		CITYBLD_LOG(LogCityBuild, OutResult, Error, TEXT("Road Network is Invalid"));
		return;
	}

	URoadNodeActorProcessor* RoadProcessor = RoadNetwork->GetRoadProcessor();

	GenerateBlockShapeFromEdges_Internal(Params, TargetShapeActor, Edges, OutResult);
	
}

static void GenerateBlockShapeFromEdges_Internal(
	const FBlockShapeFormationParams& Params,
	AActor* BlockShapeActor,
	TArray<struct FCityKitElementEdge> Edges,
	FBlockGenResult& OutResult)
{
	if (!IsValid(BlockShapeActor))
	{
		CITYBLD_LOG(LogCityBuild, OutResult, Error, TEXT("[GenerateBlockShapeFromEdges] Invalid actor"));
		return;
	}

	if (!UKismetSystemLibrary::DoesImplementInterface(BlockShapeActor, UBlockShapeInterface::StaticClass()))
	{
		CITYBLD_LOG(LogCityBuild, OutResult, Error, TEXT("[GenerateBlockShapeFromEdges] Actor %s does not implement IBlockShapeInterface"), 
				*UKismetSystemLibrary::GetDisplayName(BlockShapeActor));
		return;
	}

#if WITH_EDITOR
	// NOTE: We need to make sure the actor is fully initialized so we can access its components.
	if (!BlockShapeActor->IsActorInitialized())
	{
		BlockShapeActor->UnregisterAllComponents();
		BlockShapeActor->RerunConstructionScripts();
		BlockShapeActor->RegisterAllComponents();
		BlockShapeActor->InitializeComponents();
		BlockShapeActor->PostInitializeComponents();
	}
#endif

	USplineComponent* BorderSpline = IBlockShapeInterface::Execute_GetBlockBorderSpline(BlockShapeActor);
	USplineComponent* InteriorSpline = IBlockShapeInterface::Execute_GetBlockInteriorSpline(BlockShapeActor);
	
	if (!IsValid(BorderSpline) || !IsValid(InteriorSpline))
	{
		CITYBLD_LOG(LogCityBuild, OutResult, Error, TEXT("[GenerateBlockShapeFromEdges] Actor %s does not provide a BorderSpline/InteriorSpline (check implementation in BP)"), 
				*UKismetSystemLibrary::GetDisplayName(BlockShapeActor));
		return;
	}

	if (Edges.Num() == 0)
	{
		CITYBLD_LOG(LogCityBuild, OutResult, Error, TEXT("[GenerateBlockShapeFromEdges] No Edges provided"));
		return;
	}

	// Figure out the best ordering of edges (endpoints aligned correctly). 
	TArray<FCityKitElementEdge> RemainingEdges = Edges;
	TArray<FCityKitElementEdge> SortedEdges;

	for (int32 Idx = 0; Idx < RemainingEdges.Num(); Idx += 1)
	{
		if (RemainingEdges[Idx].SplineCurve.Position.Points.Num() == 0)
		{
			RemainingEdges.RemoveAtSwap(Idx);
			Idx -= 1;
		}
	}

	if (RemainingEdges.Num() == 0)
	{
		CITYBLD_LOG(LogCityBuild, OutResult, Error, TEXT("[GenerateBlockShapeFromEdges] All edges are empty"));
		return;
	}

	SortedEdges.Add(RemainingEdges[0]);
	RemainingEdges.RemoveAtSwap(0);

	// Figure out the best ordering of edges (endpoints aligned correctly).
	while (RemainingEdges.Num() > 0)
	{
		int32 ClosestIdx = -1;
		float ClosestDistanceSq = std::numeric_limits<float>::infinity();
		bool bAddToEnd = true;
		bool bFlipped = false;
		FVector FirstPoint = SortedEdges[0].SplineCurveToWorldTransform.TransformPosition(SortedEdges[0].SplineCurve.Position.Points[0].OutVal);
		FVector LastPoint = SortedEdges.Last().SplineCurveToWorldTransform.TransformPosition(SortedEdges.Last().SplineCurve.Position.Points.Last().OutVal);
		TArray<FVector, TFixedAllocator<2>> TestPoints = { FirstPoint, LastPoint };
		for (int32 Idx = 0; Idx < RemainingEdges.Num(); Idx += 1)
		{
			const FCityKitElementEdge& Edge = RemainingEdges[Idx];

			FVector ThisFirstPoint = Edge.SplineCurveToWorldTransform.TransformPosition(Edge.SplineCurve.Position.Points[0].OutVal);
			FVector ThisLastPoint = Edge.SplineCurveToWorldTransform.TransformPosition(Edge.SplineCurve.Position.Points.Last().OutVal);

			for (int32 TIdx = 0; TIdx < TestPoints.Num(); TIdx += 1)
			{
				const FVector& TestPoint = TestPoints[TIdx];
				float FirstDistSq = (TestPoint - ThisFirstPoint).SquaredLength();
				float LastDistSq = (TestPoint - ThisLastPoint).SquaredLength();

				if ((ClosestIdx == -1) || (FirstDistSq < ClosestDistanceSq) || (LastDistSq < ClosestDistanceSq))
				{
					ClosestIdx = Idx;
					ClosestDistanceSq = FMath::Min(FirstDistSq, LastDistSq);
					bAddToEnd = (TIdx != 0);
					bFlipped = bAddToEnd ? (FirstDistSq > LastDistSq) : (FirstDistSq < LastDistSq);
				}
			}
		}

		// Apply the closest one found.
		if (ClosestIdx >= 0)
		{
			bool bRejectEdge = (Params.MaxEdgeStitchDistance > 0.0f) && (ClosestDistanceSq > (Params.MaxEdgeStitchDistance * Params.MaxEdgeStitchDistance));
			if (bRejectEdge)
			{
				RemainingEdges.RemoveAtSwap(ClosestIdx);
				continue;
			}

			int32 NewIdx;
			if (bAddToEnd)
			{
				NewIdx = SortedEdges.Add(RemainingEdges[ClosestIdx]);
				RemainingEdges.RemoveAtSwap(ClosestIdx);
			}
			else
			{
				NewIdx = 0;
				SortedEdges.Insert(RemainingEdges[ClosestIdx], 0);
				RemainingEdges.RemoveAtSwap(ClosestIdx);
			}

			// In case the connection is to the other end, then flip it around.
			if (bFlipped)
			{
				FSplineCurves ReversedCurve;
				const auto& ThisCurve = SortedEdges[NewIdx].SplineCurve;
				for (int32 Idx = ThisCurve.Position.Points.Num() - 1; Idx >= 0; Idx -= 1)
				{
					const auto& InterpPoint = ThisCurve.Position.Points[Idx];
					UCitySplineAlgorithms::SplineCurves_AddPoint(ReversedCurve, InterpPoint.OutVal);
				}
				SortedEdges[NewIdx].SplineCurve = ReversedCurve;
			}
		}
		else
		{
			// This is kind of a failure case... just pop and try again?
			check(false);
			SortedEdges.Add(RemainingEdges[0]);
			RemainingEdges.RemoveAtSwap(0);
		}
	}

	// Figure out the average center and use that to transform the points relative to this new center
	FVector AverageCenter = FVector::ZeroVector;
	TArray<FVector> EdgeLoop;
	int32 SampledPoints = 0;

	//Clear the owners from SortedEdges
	for (int32 Idx = 0; Idx < SortedEdges.Num(); Idx += 1)
	{
		SortedEdges[Idx].Owner = nullptr;
	}

	//Clear the owners from RemainingEdges
	for (int32 Idx = 0; Idx < RemainingEdges.Num(); Idx += 1)
	{
		RemainingEdges[Idx].Owner = nullptr;
	}

	//Clear the owners from Edges
	for (int32 Idx = 0; Idx < Edges.Num(); Idx += 1)
	{
		Edges[Idx].Owner = nullptr;
	}
	
	
	for (FCityKitElementEdge Edge : SortedEdges)
	{
		for (const auto& InterpPoint : Edge.SplineCurve.Position.Points)
		{
			FVector Location = Edge.SplineCurveToWorldTransform.TransformPosition(InterpPoint.OutVal);
			EdgeLoop.Add(Location);
			AverageCenter += Location;
			SampledPoints += 1;
		}
		
	}
	AverageCenter /= (float)SampledPoints;
	BlockShapeActor->SetActorLocation(AverageCenter);

	float Accumulator = 0.0f;
	bool bClockwise = UCitySplineAlgorithms::CalculateEdgeLoopWinding(EdgeLoop, Accumulator);

	// If the winding is the wrong direction then reverse the sorting.
	if (bClockwise)
	{
		Algo::Reverse(SortedEdges);
	}

	// Generate the border spline from the raw data.
	FSplineCurves CompleteCurve;
	for (FCityKitElementEdge& Edge : SortedEdges)
	{
		if (bClockwise)
		{
			Algo::Reverse(Edge.SplineCurve.Position.Points);
		}
		OutResult.ProcessedEdgeLoop.Add(Edge);
		for (const auto& InterpPoint : Edge.SplineCurve.Position.Points)
		{
			FVector PointInWorld = Edge.SplineCurveToWorldTransform.TransformPosition(InterpPoint.OutVal);
			FVector PointInObject = PointInWorld - AverageCenter;
			UCitySplineAlgorithms::SplineCurves_AddPoint(CompleteCurve, PointInObject);
		}
	}

	OutResult.FinalPerimeter.SplineCurve = CompleteCurve;
	OutResult.FinalPerimeter.Id = FName(TEXT("GeneratedPerimeter"));
	OutResult.FinalPerimeter.Owner = BlockShapeActor;
	OutResult.FinalPerimeter.SplineCurveToWorldTransform = BlockShapeActor->GetActorTransform();

	BorderSpline->SplineCurves = CompleteCurve;
	BorderSpline->UpdateSpline();
	InteriorSpline->ClearSplinePoints();
	
	// Border Spline Cleanup
	FCleanupSplineResult CleanupResult;
	UCitySplineAlgorithms::CleanupSpline(BorderSpline, Params.CleanupSettings, CleanupResult);
	UCitySplineAlgorithms::CleanupSpline(BorderSpline, Params.CleanupSettings, CleanupResult); /// @TODO: Why do I need to do twice?
	OutResult.bSuccess = true;

	if (Params.SplineSampleSettings.bRemoveSelfIntersections)
	{
		Accumulator = 0.0f;
		bClockwise = UCitySplineAlgorithms::CalculateSplineWinding(BorderSpline, Accumulator);
		FSplineCopyOffsetOutput CopyOffsetResult;
		CopyOffsetResult.bSourceClockwiseWinding = bClockwise;
		CopyOffsetResult.SourceWindingValue = Accumulator;

		FSelfIntersectionParams FixupParams;
		FixupParams.ZHeightThreshold = Params.SplineSampleSettings.SelfIntersectionZHeightThreshold;
		FixupParams.WindingThreshold = Params.SplineSampleSettings.SelfIntersectionWindingThreshold;
		UCitySplineAlgorithms::FixupLinearSplineSelfIntersections(BorderSpline, FixupParams, CopyOffsetResult);
		if (!CopyOffsetResult.bSuccess)
		{
			OutResult.bSuccess = false;
			CITYBLD_LOG(LogCityBuild, OutResult, Error, 
					TEXT("Fixing up self-intersections failed, meaning too large of an offset was applied inverting the curve."));
			OutResult.Errors.Append(CopyOffsetResult.Errors);
		}
	}

	// Finally, update the splines one last time.
	if (OutResult.bSuccess)
	{
		IBlockShapeInterface::Execute_AcceptBlockGenResult(BlockShapeActor, OutResult);
	}
}

///////////////////////////////////////////////////////////////////////////////////////////////////
