// Copyright 2023 WorldBLD. All rights reserved. 

#include "StreetMapUtils.h"

#include "StreetMap.h"
#include "StreetMapActor.h"
#include "StreetMapComponent.h"
#include "CitySplineAlgorithms.h"

#include "Engine/World.h"
#include "Components/SplineComponent.h"

#if WITH_EDITOR
# include "Editor.h"
# include "UnrealEdGlobals.h"
# include "Editor/UnrealEdEngine.h"
# include "Subsystems/UnrealEditorSubsystem.h"
#endif

/// @TODO: Construct a TOctree2 where we can store road nodes and do fast lookups for sphere overlaps

///////////////////////////////////////////////////////////////////////////////////////////////////

UWorld* UStreetMapImportCustomizer::GetWorld() const
{
#if WITH_EDITOR
	UUnrealEditorSubsystem* UnrealEditorSubsystem = GEditor ? GEditor->GetEditorSubsystem<UUnrealEditorSubsystem>() : nullptr;
	UWorld* World = UnrealEditorSubsystem ? UnrealEditorSubsystem->GetEditorWorld() : Super::GetWorld();
	return World;
#else
	return Super::GetWorld();
#endif
}

void UStreetMapImportCustomizer:: ResetState_Implementation()
{
	GeneratedActors.Empty();
}

void UStreetMapImportCustomizer::SelfDestruct()
{
	ConditionalBeginDestroy();
}

///////////////////////////////////////////////////////////////////////////////////////////////////

void UStreetMapUtils::GenerateBuildingFootprintsFromOSM(
	AStreetMapActor* PlacedStreetMap, 
	const FStreetMapBuildingFootprintSettings& Settings,
	FStreetMapBuildingFootprintResult& OutResult)
{
	OutResult = FStreetMapBuildingFootprintResult();
	if (!IsValid(PlacedStreetMap))
	{
		return;
	}

	UStreetMap* UsedStreetMap = PlacedStreetMap->StreetMapComponent->GetStreetMap();
	if (!IsValid(UsedStreetMap))
	{
		return;
	}

	for (int32 BIdx = 0; BIdx < UsedStreetMap->GetBuildings().Num(); BIdx += 1)
	{
		const FStreetMapBuilding& MapBuilding = UsedStreetMap->GetBuildings()[BIdx];
		FBuildingFootprint& NewFootprint = OutResult.Footprints.AddDefaulted_GetRef();
		NewFootprint.SuggestedHeight = MapBuilding.Height;
		NewFootprint.SourceIndex = BIdx;
		NewFootprint.Tags = MapBuilding.Tags;
		for (int32 PIdx = 0; PIdx < MapBuilding.BuildingPoints.Num(); PIdx += 1)
		{
			const FVector2D& Point = MapBuilding.BuildingPoints[PIdx];
			const FTransform& ToWorld = PlacedStreetMap->StreetMapComponent->GetComponentTransform();
			NewFootprint.CenterPoint += NewFootprint.Positions.Add_GetRef(ToWorld.TransformPosition(FVector(Point, 0)));
			if (PIdx < MapBuilding.BuildingPoints.Num() - 1)
			{
				NewFootprint.ImportantSegments.Add(PIdx);
			}
		}

		if (MapBuilding.BuildingPoints.Num() > 0)
		{
			NewFootprint.CenterPoint = NewFootprint.CenterPoint / (float)MapBuilding.BuildingPoints.Num();
		}

		// Heuristic: First segment defines the "forward" vector
		if (MapBuilding.BuildingPoints.Num() > 2)
		{
			FQuat DesiredRotation = FRotationMatrix::MakeFromXZ(
					(NewFootprint.Positions[1] - NewFootprint.Positions[0]).GetSafeNormal(), 
					FVector::UpVector).ToQuat();
			NewFootprint.SuggestedOrientation = DesiredRotation.Rotator();
		}

		UCitySplineAlgorithms::CalculateEdgeLoopWinding(NewFootprint.Positions, NewFootprint.SquareMeters);
		NewFootprint.SquareMeters = FMath::Abs(NewFootprint.SquareMeters) * 0.0001f;
	}
}

void UStreetMapUtils::SetSplinePointsFromFootprint(USplineComponent* Spline, const FBuildingFootprint& Footprint)
{
	if (!IsValid(Spline))
	{
		return;
	}

	Spline->ClearSplinePoints();
	int32 Idx = 0;
	for (const FVector& WorldPosition : Footprint.Positions)
	{
		Spline->AddSplinePoint(WorldPosition, ESplineCoordinateSpace::World, /* Update? */ false);
		Spline->SetSplinePointType(Idx, ESplinePointType::Linear, /* Update? */ false);
		Idx += 1;
	}

	float Winding {0.0f};
	bool bClockwise = UCitySplineAlgorithms::CalculateSplineWinding(Spline, Winding);
	if (bClockwise)
	{
		UCitySplineAlgorithms::ReverseSplineCurves(Spline->SplineCurves);
	}

	Spline->UpdateSpline();
}

void UStreetMapUtils::GenerateRoadStripsFromOSM(
	AStreetMapActor* PlacedStreetMap, 
	const FStreetMapRoadStripSettings& Settings,
	FStreetMapRoadStripResult& OutResult)
{
	OutResult = FStreetMapRoadStripResult();
	if (!IsValid(PlacedStreetMap))
	{
		return;
	}

	UStreetMap* UsedStreetMap = PlacedStreetMap->StreetMapComponent->GetStreetMap();
	if (!IsValid(UsedStreetMap))
	{
		return;
	}

	for (int32 Idx = 0; Idx < UsedStreetMap->GetRoads().Num(); Idx += 1)
	{
		if (!Settings.DebugFocusRoads.IsEmpty() && !Settings.DebugFocusRoads.Contains(Idx))
		{
			continue;
		}

		const FStreetMapRoad& Road = UsedStreetMap->GetRoads()[Idx];
		FStreetMapRoadStrip& NewRoad = OutResult.Roads.AddDefaulted_GetRef();
		NewRoad.SourceIndex = Road.GetRoadIndex(*UsedStreetMap);
		NewRoad.OSMRoadRef = &Road;

		for (int32 PIdx = 0; PIdx < Road.RoadPoints.Num(); PIdx += 1)
		{
			const FVector2D& Point = Road.RoadPoints[PIdx];
			const FTransform& ToWorld = PlacedStreetMap->StreetMapComponent->GetComponentTransform();
			FVector Position = NewRoad.Positions.Add_GetRef(ToWorld.TransformPosition(FVector(Point, 0)));
			if (PIdx == 0)
			{
				NewRoad.StartPosition = Position;
			}
		}
	}

	for (int32 Idx = 0; Idx < UsedStreetMap->GetNodes().Num(); Idx += 1)
	{
		 const FStreetMapNode& Node = UsedStreetMap->GetNodes()[Idx];
		 FStreetMapRoadJoint& NewJoint = OutResult.Joints.Add(Idx);
		 int32 RIdx = 0;
		 for (const FStreetMapRoadRef& RoadRef : Node.RoadRefs)
		 {
			FStreetMapRoadJointItem& NewItem = NewJoint.Items.AddDefaulted_GetRef();
			NewItem.RoadIndex = RoadRef.RoadIndex;
			NewItem.RoadPointIndex = RoadRef.RoadPointIndex;
			NewJoint.RoadItemMap.Emplace(RoadRef.RoadIndex, RIdx);
			RIdx += 1;
		 }
	}
}

void UStreetMapUtils::OsmRoadFromRoadStrip(const FStreetMapRoadStrip& RoadStrip, FStreetMapRoad& OutRoad, bool& OutValid)
{
	if (RoadStrip.OSMRoadRef != nullptr)
	{
		OutRoad = *RoadStrip.OSMRoadRef;
		OutValid = true;
	}
	else
	{
		OutRoad = FStreetMapRoad();
		OutValid = false;
	}
}

void UStreetMapUtils::SpliceGeneratedRoadsIntoJointDescriptions(FStreetMapRoadStripResult& InResult)
{
	for (const FStreetMapRoadStrip& Strip : InResult.Roads)
	{
		if (Strip.OSMRoadRef != nullptr)
		{
			for (int32 Idx = 0; Idx < Strip.OSMRoadRef->NodeIndices.Num(); Idx += 1)
			{
				int32 NodeIdx = Strip.OSMRoadRef->NodeIndices[Idx];
				if (NodeIdx != INDEX_NONE)
				{
					FStreetMapRoadJoint& Joint = InResult.Joints.FindOrAdd(NodeIdx);
					Joint.Items[Joint.RoadItemMap[Strip.SourceIndex]].RoadActor = Strip.PrincipalAssignedActor;
				}
			}
		}
	}
}
