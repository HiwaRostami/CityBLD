// Copyright WorldBLD LLC. All rights reserved. 

#include "RoadEditorUtilityLibrary.h"

#include "Road.h"
#include "RoadIntersection.h"
#include "RoadEditorWidget.h"
#include "RoadControlSplineComponent.h"
#include "RoadUtilityLibrary.h"

#include "Kismet/GameplayStatics.h"
#include "Subsystems/EditorActorSubsystem.h"
#include "Subsystems/UnrealEditorSubsystem.h"

ARoad* URoadEditorFunctionLibrary::SpawnRoad(const UObject* WorldContextObject, FSpawnRoadElementParams SpawnParams)
{
	if (!IsValid(WorldContextObject) || !IsValid(SpawnParams.ElementClass))
	{
		return nullptr;
	}

	/// @FIXME: We aren't we using deferred spawning?
	//ARoad* Road = GetWorld()->SpawnActorDeferred<ARoad>(RoadClass, Transform);
	//ARoad* Road = Cast<ARoad>(UGameplayStatics::BeginDeferredActorSpawnFromClass(GetWorld(), RoadClass, Transform));

	UUnrealEditorSubsystem* UnrealEditorSubsystem = GEditor->GetEditorSubsystem<UUnrealEditorSubsystem>();
	UWorld* World = WorldContextObject->GetWorld();

	FActorSpawnParameters SpawnParameters;
	if (SpawnParams.Template)
	{
		SpawnParameters.Template = SpawnParams.Template;
		SpawnParams.Transform = FTransform::Identity;
	}
	SpawnParameters.bDeferConstruction = true;
	SpawnParameters.bNoFail = true;
	ARoad* Road = World->SpawnActor<ARoad>(SpawnParams.ElementClass, SpawnParams.Transform, SpawnParameters);

	if (!SpawnParams.Template && SpawnParams.RoadTool)
	{
		Road->ModulesParams = SpawnParams.RoadTool->ModulesSpawnParams;
	}

	if (SpawnParams.Template)
	{
		Road->Modules.Empty();
	}

	if (ARoad* Template = Cast<ARoad>(SpawnParams.Template))
	{
		Road->Modules.Empty();
		int NumTemplatePoints = Template->ControlSpline->GetNumberOfSplinePoints();
		int NumPoints = Road->ControlSpline->GetNumberOfSplinePoints();
		if (NumPoints != NumTemplatePoints)
		{
			Road->ControlSpline->ClearSplinePoints();
			Road->ControlSpline->SplineCurves.Position.Points = Template->ControlSpline->SplineCurves.Position.Points;
			Road->ControlSpline->SplineCurves.Rotation.Points = Template->ControlSpline->SplineCurves.Rotation.Points;
			Road->ControlSpline->SplineCurves.Scale.Points = Template->ControlSpline->SplineCurves.Scale.Points;
			Road->ControlSpline->SplineCurves.ReparamTable = Template->ControlSpline->SplineCurves.ReparamTable;
			Road->ControlSpline->UpdateSpline();
		}
	}

	if (SpawnParams.bPreconfigure && SpawnParams.RoadTool)
	{
		SpawnParams.RoadTool->PreConfigureSpawnedRoad(Road);
	}
	Road = Cast<ARoad>(UGameplayStatics::FinishSpawningActor(Road, SpawnParams.Transform));
	Road->SpawnModules();
	if (SpawnParams.bPostconfigure && SpawnParams.RoadTool)
	{
		SpawnParams.RoadTool->PostConfigureSpawnedRoad(Road);
	}

	return Road;
}

ARoadIntersection* URoadEditorFunctionLibrary::SpawnIntersection(const UObject* WorldContextObject, FSpawnRoadElementParams SpawnParams)
{
	if (!IsValid(WorldContextObject) || !IsValid(SpawnParams.ElementClass))
	{
		return nullptr;
	}

	UWorld* World = WorldContextObject->GetWorld();

	FActorSpawnParameters SpawnParameters;
	if (ARoadIntersection* Template = Cast<ARoadIntersection>(SpawnParams.Template))
	{
		SpawnParameters.Template = Template;
		SpawnParams.Transform = FTransform::Identity;
	}
	SpawnParameters.bDeferConstruction = true;
	SpawnParameters.bNoFail = true;
	ARoadIntersection* Intersection = World->SpawnActor<ARoadIntersection>(SpawnParams.ElementClass, SpawnParams.Transform, SpawnParameters);

	if (!SpawnParams.Template && SpawnParams.RoadTool)
	{
		Intersection->ModulesParams = SpawnParams.RoadTool->ModulesSpawnParams;
	}

	/*if (SpawnParams.Template)
	{
		Intersection->Modules.Empty();
	}*/

	if (SpawnParams.bPreconfigure)
	{
		SpawnParams.RoadTool->PreConfigureSpawnedIntersection(Intersection);
	}
	Intersection = Cast<ARoadIntersection>(UGameplayStatics::FinishSpawningActor(Intersection, SpawnParams.Transform));
	Intersection->SpawnModules();
	if (SpawnParams.bPostconfigure)
	{
		SpawnParams.RoadTool->PostConfigureSpawnedIntersection(Intersection);
	}

	return Intersection;
}

ARoad* URoadEditorFunctionLibrary::SplitRoad(ARoad* Road, float InputKey, FSpawnRoadElementParams SpawnParams)
{
	ARoad* RoadHead = Road;
	if (!IsValid(RoadHead) || !IsValid(SpawnParams.ElementClass))
	{
		return nullptr;
	}

	RoadHead->DestroyModules();

	int NumPoints = RoadHead->ControlSpline->GetNumberOfSplinePoints();
	int PointIndex = FMath::FloorToInt(InputKey) % NumPoints; 
	bool bIkIsPoint = fmodf(InputKey, 1.0f) <= KINDA_SMALL_NUMBER;

	if (RoadHead->ControlSpline->IsClosedLoop())
	{
		URoadControlSplineComponent* Spline = RoadHead->ControlSpline;

		FVector Position = Spline->GetLocationAtSplineInputKey(InputKey, ESplineCoordinateSpace::World);
		int NewPoint = bIkIsPoint ? PointIndex + 1: FMath::CeilToFloat(InputKey);
		int Segment = bIkIsPoint ? PointIndex : FMath::Floor(InputKey);
		ESplinePointType::Type SplinePointType = Spline->GetSplinePointType(Segment);
		FRoadControlSplinePointData NewData = Spline->CustomMetadata->PerPointControlData[Segment];
		NewData.bIsSnapJoint = false;
		NewData.bIsSnapPoint = false;
		NewData.SnapId = NAME_None;
		
		Spline->AddSplinePointAtIndex(Position, NewPoint, ESplineCoordinateSpace::World, false);
		Spline->SetSplinePointType(NewPoint, SplinePointType, false);
		Spline->CustomMetadata->PerPointControlData[NewPoint] = NewData;
		
		if (!bIkIsPoint)
		{
			Spline->AddSplinePointAtIndex(Position, NewPoint + 1, ESplineCoordinateSpace::World, false);
			Spline->SetSplinePointType(NewPoint + 1, SplinePointType, false);
			Spline->CustomMetadata->PerPointControlData[NewPoint + 1] = NewData;
		}

		int FirstPoint = NewPoint + !bIkIsPoint;
		NumPoints = Spline->GetNumberOfSplinePoints(); 
		for (int i = 0; i < NumPoints; i++)
		{
			int Index = (i + FirstPoint) % NumPoints;
			Spline->SplineCurves.Position.Points[Index].InVal = i;
			Spline->SplineCurves.Rotation.Points[Index].InVal = i;
			Spline->SplineCurves.Scale.Points[Index].InVal = i;
		}		

		auto InValSort = [](auto& P1, auto& P2) { return P1.InVal < P2.InVal; };
		Spline->SplineCurves.Position.Points.Sort(InValSort);
		Spline->SplineCurves.Rotation.Points.Sort(InValSort);
		Spline->SplineCurves.Scale.Points.Sort(InValSort);

		// Rotate last point towards first point
		FRotator Rotation = Spline->GetRotationAtSplinePoint(0, ESplineCoordinateSpace::World);
		Spline->SetRotationAtSplinePoint(NumPoints - 1, Rotation, ESplineCoordinateSpace::World, false);

		Spline->SetClosedLoop(false);
		Spline->UpdateSpline();

		RoadHead->CleanupSplineMetaData();

		return RoadHead;
	}
	 
	UUnrealEditorSubsystem* UnrealEditorSubsystem = GEditor->GetEditorSubsystem<UUnrealEditorSubsystem>();
	
	UWorld* World = UnrealEditorSubsystem->GetEditorWorld();	
	FActorSpawnParameters SpawnParameters;	
	SpawnParameters.Template = RoadHead;
	SpawnParameters.bNoFail = true; 
	SpawnParams.Transform = FTransform(FVector::ZeroVector);
	SpawnParams.Template = RoadHead;
	SpawnParams.bPreconfigure = false;
	SpawnParams.bPostconfigure = true;
	ARoad* RoadTail = SpawnRoad(RoadHead, SpawnParams);
	if (!RoadTail || !RoadTail->ControlSpline->GetNumberOfSplinePoints())
	{
		return nullptr;
	} 
	
	URoadUtilityLibrary::CutSpline(RoadHead->ControlSpline, InputKey, true);
	URoadUtilityLibrary::CutSpline(RoadTail->ControlSpline, InputKey, false);

	RoadHead->CleanupSplineMetaData();
	RoadTail->CleanupSplineMetaData();
	
	RoadTail->MeshClipOffset.X = 0.0f;
	RoadHead->MeshClipOffset.Y = 0.0f;

	RoadHead->RebuildMesh();
	RoadTail->RebuildMesh();

	RoadHead->SpawnModules();

	UCityKitElementUtils::TryForceRunConstructionScipts({ RoadHead, RoadTail });

	return RoadTail;
}

void URoadEditorFunctionLibrary::UpdateRoadActors(const TArray<AActor*>& InActors)
{
	for (AActor* Actor : InActors)
	{
		if (IsValid(Actor))
		{
			if (ARoadIntersection* UpdateIntersection = Cast<ARoadIntersection>(Actor))
			{
				UpdateIntersection->UpdateConnectionsFromNodes(true);
			}
		}
	}
}

void URoadEditorFunctionLibrary::InsertIntersectionAtInputKeyInRoad(
	ARoad* Road, 
	float InputKey, 
	FSpawnRoadElementParams RoadSpawnParams, 
	FSpawnRoadElementParams IntersectionSpawnParams,
	ARoad*& OutNewRoad, 
	ARoadIntersection*& OutNewIntersection)
{
	/// @TODO
}

void URoadEditorFunctionLibrary::SpawnIntersectionAtRoadEnd(
	ARoad* Road, 
	bool bAtEnd,
	TArray<AActor*> AdditionalRoads,
	FSpawnRoadElementParams IntersectionSpawnParams, 
	ARoadIntersection*& OutNewIntersection)
{
	/// @TODO
}
