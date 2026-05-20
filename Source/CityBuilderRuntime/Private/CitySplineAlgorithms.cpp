// Copyright WorldBLD LLC. All rights reserved. 

#include "CitySplineAlgorithms.h"

#include "ICityKitElementInterface.h"
#include "CityKitElementUtils.h"
#include "CityMiscUtils.h"

#include "Components/DynamicMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/HierarchicalInstancedStaticMeshComponent.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Algo/Reverse.h"

#include "GeometryScript/MeshPrimitiveFunctions.h"
#include "GeometryScript/MeshRemeshFunctions.h"

#include "Polygon2.h"
#include "Curve/GeneralPolygon2.h"
#include "ConstrainedDelaunay2.h"
#include "Arrangement2d.h"
#include "Generators/FlatTriangulationMeshGenerator.h"

#include "Engine/World.h"
#include "Engine/StaticMesh.h"
#include "Engine/Engine.h"
#include "GameFramework/Actor.h"
#include "DrawDebugHelpers.h"

///////////////////////////////////////////////////////////////////////////////////////////////////

DEFINE_LOG_CATEGORY(LogCityBuild);

///////////////////////////////////////////////////////////////////////////////////////////////////

UInstancedStaticMeshComponent* UCitySplineAlgorithms::AddInstancedMeshComponentToActor(AActor* Actor)
{
	if (!Actor)
	{
		UE_LOG(LogTemp, Warning, TEXT("AddInstancedMeshComponentToActor: Invalid Actor provided"));
		return nullptr;
	}

	// Check if we're in the editor and not playing or simulating
	if (!Actor->GetWorld() || !Actor->GetWorld()->IsEditorWorld() || Actor->GetWorld()->IsPlayInEditor())
	{
		UE_LOG(LogTemp, Warning, TEXT("AddInstancedMeshComponentToActor: This function should only be called in the editor, not at runtime"));
		return nullptr;
	}

	// Generate a unique name for the new component
	FName ComponentName = *FString::Printf(TEXT("InstancedStaticMeshComponent_%s"), *FGuid::NewGuid().ToString());

	UInstancedStaticMeshComponent* NewComponent = NewObject<UInstancedStaticMeshComponent>(Actor, UInstancedStaticMeshComponent::StaticClass(), ComponentName, RF_Transactional);

	if (!NewComponent)
	{
		UE_LOG(LogTemp, Error, TEXT("AddInstancedMeshComponentToActor: Failed to create UInstancedStaticMeshComponent"));
		return nullptr;
	}

	// Add the component to the Actor
	Actor->AddInstanceComponent(NewComponent);
	NewComponent->OnComponentCreated();
	NewComponent->RegisterComponent();

	// Attach the component to the Actor's root component
	if (Actor->GetRootComponent())
	{
		NewComponent->AttachToComponent(Actor->GetRootComponent(), FAttachmentTransformRules::KeepRelativeTransform);
	}
	else
	{
		Actor->SetRootComponent(NewComponent);
	}

	(void)Actor->MarkPackageDirty();

#if WITH_EDITOR
	// Notify the editor that the actor has been modified
	if (GEditor)
	{
		GEditor->Modify();
		GEditor->RedrawLevelEditingViewports();
	}
#endif

	return NewComponent;
}

void UCitySplineAlgorithms::RemoveInstancedStaticMeshComponents(AActor* TargetActor)
{
#if WITH_EDITOR
	if (!GEditor)
	{
		return;
	}
#endif // WITH_EDITOR

	if (!TargetActor)
	{
		return;
	}

	TArray<UActorComponent*> Components;
	TargetActor->GetComponents(Components);

	TArray<UInstancedStaticMeshComponent*> ComponentsToRemove;

	for (UActorComponent* Component : Components)
	{
		if (UInstancedStaticMeshComponent* ISMComponent = Cast<UInstancedStaticMeshComponent>(Component))
		{
			ComponentsToRemove.Add(ISMComponent);
		}
	}


	for (UInstancedStaticMeshComponent* ComponentToRemove : ComponentsToRemove)
	{
		ComponentToRemove->Modify();
		ComponentToRemove->DestroyComponent(true);
	}

	(void)TargetActor->MarkPackageDirty();
}

TArray<UInstancedStaticMeshComponent*> UCitySplineAlgorithms::GetInstancedMeshComponentsFromActor(const AActor* Actor)
{
	TArray<UInstancedStaticMeshComponent*> InstancedComponents;

	
	if (!Actor)
	{
		UE_LOG(LogTemp, Warning, TEXT("GetInstancedMeshComponentsFromActor: Invalid Actor provided"));
		return InstancedComponents;
	}

	
	Actor->GetComponents<UInstancedStaticMeshComponent>(InstancedComponents);

	return InstancedComponents;
}

USplineComponent* UCitySplineAlgorithms::AddClosedLinearSplineToActor(AActor* Actor, const TArray<FVector>& Points)
{
	if (!Actor)
	{
		UE_LOG(LogTemp, Warning, TEXT("AddClosedLinearSplineToActor: Invalid Actor provided"));
		return nullptr;
	}

	if (Points.Num() < 2)
	{
		UE_LOG(LogTemp, Warning, TEXT("AddClosedLinearSplineToActor: At least 2 points are required to create a spline"));
		return nullptr;
	}

	// Check if we're in the editor and not playing or simulating
	if (!Actor->GetWorld() || !Actor->GetWorld()->IsEditorWorld() || Actor->GetWorld()->IsPlayInEditor())
	{
		UE_LOG(LogTemp, Warning, TEXT("AddClosedLinearSplineToActor: This function should only be called in the editor, not at runtime"));
		return nullptr;
	}

	// Create a unique name for the spline component
	FName ComponentName = *FString::Printf(TEXT("SplineComponent_%s_%d"),
		*Actor->GetName(), Actor->GetComponents().Num());

	USplineComponent* SplineComponent = NewObject<USplineComponent>(Actor,
		USplineComponent::StaticClass(), ComponentName, RF_Transactional);

	if (!SplineComponent)
	{
		UE_LOG(LogTemp, Error, TEXT("AddClosedLinearSplineToActor: Failed to create SplineComponent"));
		return nullptr;
	}

	// Configure the spline component
	SplineComponent->bEditableWhenInherited = true;
	SplineComponent->SetClosedLoop(true);
	SplineComponent->ClearSplinePoints();

	// Add points to the spline - using the proper point addition method
	for (int32 i = 0; i < Points.Num(); ++i)
	{
		// Add the point to the spline - no need to capture return value
		SplineComponent->AddSplinePoint(Points[i], ESplineCoordinateSpace::Local, false);

		SplineComponent->SetSplinePointType(i, ESplinePointType::Linear, false);

		
	}

	SplineComponent->UpdateSpline();

	// Register and attach the component
	Actor->AddInstanceComponent(SplineComponent);
	SplineComponent->OnComponentCreated();
	SplineComponent->RegisterComponent();

	// Attach to root component if it exists
	if (Actor->GetRootComponent())
	{
		SplineComponent->AttachToComponent(Actor->GetRootComponent(),
			FAttachmentTransformRules::KeepRelativeTransform);
	}
	else
	{
		Actor->SetRootComponent(SplineComponent);
	}
	
	(void)Actor->MarkPackageDirty();

#if WITH_EDITOR
	// Update editor viewports
	if (GEditor)
	{
		GEditor->RedrawLevelEditingViewports(false);
	}
#endif

	return SplineComponent;
}

void UCitySplineAlgorithms::RemoveAllSplineComponentsFromActor(AActor* Actor)
{
	if (!Actor)
	{
		UE_LOG(LogTemp, Warning, TEXT("RemoveAllSplineComponentsFromActor: Invalid Actor provided"));
		return;
	}

	// Check if we're in the editor and not playing or simulating
	// This is important because component removal in runtime vs editor requires different handling
	if (!Actor->GetWorld() || !Actor->GetWorld()->IsEditorWorld() || Actor->GetWorld()->IsPlayInEditor())
	{
		UE_LOG(LogTemp, Warning, TEXT("RemoveAllSplineComponentsFromActor: This function should only be called in the editor, not at runtime"));
		return;
	}

	TArray<USplineComponent*> SplineComponents;
	Actor->GetComponents<USplineComponent>(SplineComponents);

	// If we found any spline components, we'll need to handle them properly
	if (SplineComponents.Num() > 0)
	{
		// Keep track if this actor needs a new root component
		bool bNeedsNewRoot = false;

		// Iterate through all found spline components
		for (USplineComponent* SplineComp : SplineComponents)
		{
			if (SplineComp)
			{
				// Check if this component is the root component
				if (Actor->GetRootComponent() == SplineComp)
				{
					bNeedsNewRoot = true;
				}

				// Detach from parent if attached
				SplineComp->DetachFromComponent(FDetachmentTransformRules::KeepRelativeTransform);

				// Deregister the component
				SplineComp->DestroyComponent(true);
			}
		}

		// If we removed the root component, we should try to set a new one
		if (bNeedsNewRoot)
		{
			// Try to find any other suitable component to be the root
			TArray<USceneComponent*> SceneComponents;
			Actor->GetComponents<USceneComponent>(SceneComponents);

			if (SceneComponents.Num() > 0)
			{
				Actor->SetRootComponent(SceneComponents[0]);
			}
		}

		(void)Actor->MarkPackageDirty();

#if WITH_EDITOR
		if (GEditor)
		{
			GEditor->RedrawLevelEditingViewports(false);
		}
#endif
	}
}

TArray<FName> UCitySplineAlgorithms::GetSocketNamesFromInstancedMesh(
	const UInstancedStaticMeshComponent* InstancedMeshComponent)
{
	// Initialize our return array
	TArray<FName> SocketNames;

	// First, validate our input component
	if (!InstancedMeshComponent)
	{
		UE_LOG(LogTemp, Warning, TEXT("GetSocketNamesFromInstancedMesh: Invalid InstancedStaticMeshComponent provided"));
		return SocketNames;
	}

	// Get the static mesh asset from the component
	UStaticMesh* StaticMesh = InstancedMeshComponent->GetStaticMesh();
	if (!StaticMesh)
	{
		UE_LOG(LogTemp, Warning, TEXT("GetSocketNamesFromInstancedMesh: No StaticMesh asset found in component"));
		return SocketNames;
	}

	// Get all socket names from the static mesh
	const TArray<TObjectPtr<UStaticMeshSocket>>& Sockets = StaticMesh->Sockets;
	for (const TObjectPtr<UStaticMeshSocket> Socket : Sockets)
	{
		if (Socket)
		{
			SocketNames.Add(Socket->SocketName);
		}
	}

	return SocketNames;
}

TArray<FVector> UCitySplineAlgorithms::ConvertWorldVectorsToLocal(const TArray<FVector>& WorldVectors,
	const FTransform& ActorTransform)
{
	// Initialize our output array for the local space vectors
	TArray<FVector> LocalVectors;

	// Reserve space in our output array to avoid reallocations
	// This is a small optimization that helps when working with larger arrays
	LocalVectors.Reserve(WorldVectors.Num());

	// Create an inverse transform that we'll use to convert from world to local space
	// We only need to calculate this once, rather than for each vector
	const FTransform InverseTransform = ActorTransform.Inverse();

	// Process each world vector
	for (const FVector& WorldPos : WorldVectors)
	{
		// TransformPosition handles the full transformation including rotation, translation, and scale
		// It's more accurate than doing the math manually
		FVector LocalPos = InverseTransform.TransformPosition(WorldPos);
		LocalVectors.Add(LocalPos);
	}

	return LocalVectors;
}

TArray<FVector2D> UCitySplineAlgorithms::CalulateAllowedDistanceRanges(float TotalSplineLength,
	const TArray<FVector2D>& ForbiddenCuts)
{
	// Step 1: Create a copy of intersection ranges for processing
    TArray<FVector2D> SortedRanges = ForbiddenCuts;
    
    // Step 2: Sort the ranges by their starting points (X values)
    SortedRanges.Sort([](const FVector2D& A, const FVector2D& B) {
        return A.X < B.X;
    });
    
    // Step 3: Merge overlapping ranges
    TArray<FVector2D> MergedRanges;
    
    if (SortedRanges.Num() > 0)
    {
        FVector2D CurrentRange = SortedRanges[0];
        
        for (int32 i = 1; i < SortedRanges.Num(); i++)
        {
            // If current range overlaps with the next range
            if (CurrentRange.Y >= SortedRanges[i].X)
            {
                // Extend the current range if needed
                CurrentRange.Y = FMath::Max(CurrentRange.Y, SortedRanges[i].Y);
            }
            else
            {
                // No overlap, so add the current range to results and start a new one
                MergedRanges.Add(CurrentRange);
                CurrentRange = SortedRanges[i];
            }
        }
        
        // Add the last range
        MergedRanges.Add(CurrentRange);
    }
    
    // Step 4: Calculate the complementary ranges (allowed road areas)
    TArray<FVector2D> AllowedRanges;
    
    // If there are no intersection ranges, the entire spline is available
    if (MergedRanges.Num() == 0)
    {
        AllowedRanges.Add(FVector2D(0.0f, TotalSplineLength));
        return AllowedRanges;
    }
    
    // Check if there's space before the first intersection
    if (MergedRanges[0].X > 0.0f)
    {
        AllowedRanges.Add(FVector2D(0.0f, MergedRanges[0].X));
    }
    
    // Add ranges between intersections
    for (int32 i = 0; i < MergedRanges.Num() - 1; i++)
    {
        AllowedRanges.Add(FVector2D(MergedRanges[i].Y, MergedRanges[i+1].X));
    }
    
    // Check if there's space after the last intersection
    if (MergedRanges.Last().Y < TotalSplineLength)
    {
        AllowedRanges.Add(FVector2D(MergedRanges.Last().Y, TotalSplineLength));
    }
    
    return AllowedRanges;
}

TArray<FVector2D> UCitySplineAlgorithms::GetBlockingHitRanges(USplineComponent* SplineComponent, int32 NumSamples,
	float TraceDistance, ECollisionChannel TraceChannel, bool bDrawDebug, float DebugDrawTime,
	TArray<AActor*> ActorsToIgnore)
{
	 // Validate input parameters
    if (!SplineComponent || NumSamples <= 1)
    {
        UE_LOG(LogTemp, Warning, TEXT("GetBlockingHitRanges: Invalid input parameters"));
        return TArray<FVector2D>();
    }

    TArray<FVector2D> BlockingRanges;
    const float SplineLength = SplineComponent->GetSplineLength();
    
    // If spline has no length, return empty array
    if (SplineLength <= 0.0f)
    {
        return BlockingRanges;
    }

    // Initialize variables for tracking blocking hit ranges
    bool bInBlockingRange = false;
    float RangeStart = 0.0f;
    float DistanceBetweenSamples = SplineLength / (NumSamples - 1);
    
    // Setup collision parameters
    FCollisionQueryParams QueryParams;
    QueryParams.bTraceComplex = true;
	QueryParams.AddIgnoredActors(ActorsToIgnore);
    
    // Get world pointer
    UWorld* World = SplineComponent->GetOwner()->GetWorld();
    if (!World)
    {
        return BlockingRanges;
    }

    // Sample the spline and perform line traces
    for (int32 i = 0; i < NumSamples; ++i)
    {
        // Calculate distance along spline
        float Distance = i * DistanceBetweenSamples;
        
        // Get location and up vector at this distance
        FVector SampleLocation = SplineComponent->GetLocationAtDistanceAlongSpline(Distance, ESplineCoordinateSpace::World);
        FVector UpVector = SplineComponent->GetUpVectorAtDistanceAlongSpline(Distance, ESplineCoordinateSpace::World);
        
        // Start trace from sample point
        FVector TraceStart = SampleLocation;
        FVector TraceEnd = SampleLocation - (UpVector.GetSafeNormal() * TraceDistance);
        
        // Perform line trace
        FHitResult HitResult;
        bool bHit = World->LineTraceSingleByChannel(
            HitResult,
            TraceStart,
            TraceEnd,
            TraceChannel,
            QueryParams
        );
        
        // Draw debug line if requested
        if (bDrawDebug)
        {
            FColor LineColor = bHit ? FColor::Green : FColor::Red;
            DrawDebugLine(World, TraceStart, TraceEnd, LineColor, false, DebugDrawTime, 0, 1.0f);
            
            if (bHit)
            {
                DrawDebugPoint(World, HitResult.ImpactPoint, 10.0f, FColor::Blue, false, DebugDrawTime);
            }
        }
        
        // Process the hit result
        if (bHit && HitResult.bBlockingHit)
        {
            // If this is the first hit in a potential range, mark the start
            if (!bInBlockingRange)
            {
                bInBlockingRange = true;
                RangeStart = Distance;
            }
        }
        else
        {
            // If we were in a blocking range but no longer have a hit,
            // add the completed range and reset tracking
            if (bInBlockingRange)
            {
                BlockingRanges.Add(FVector2D(RangeStart, Distance));
                bInBlockingRange = false;
            }
        }
    }
    
    // If we're still in a blocking range at the end of sampling,
    // add the final range
    if (bInBlockingRange)
    {
        BlockingRanges.Add(FVector2D(RangeStart, SplineLength));
    }
    
    return BlockingRanges;
}

TArray<UStaticMeshSocket*> UCitySplineAlgorithms::GetSocketsFromInstancedMesh(
	const UInstancedStaticMeshComponent* InstancedMeshComponent)
{
	TArray<UStaticMeshSocket*> SocketRefs;

	if (!InstancedMeshComponent)
	{
		UE_LOG(LogTemp, Warning, TEXT("GetSocketsFromInstancedMesh: Invalid InstancedStaticMeshComponent provided"));
		return SocketRefs;
	}

	UStaticMesh* StaticMesh = InstancedMeshComponent->GetStaticMesh();
	if (!StaticMesh)
	{
		UE_LOG(LogTemp, Warning, TEXT("GetSocketsFromInstancedMesh: No StaticMesh asset found in component"));
		return SocketRefs;
	}

	// Simply return the array of socket pointers
	// The Sockets array is already a TArray<UStaticMeshSocket*>, exactly what we want
	return StaticMesh->Sockets;
}

void UCitySplineAlgorithms::CopyAndOffsetSpline(
	class USplineComponent* SourceSpline, 
	const FSplineCopyOffsetParams& Params, 
	class USplineComponent* DestSpline,
	FSplineCopyOffsetOutput& OutResult)
{
	OutResult = FSplineCopyOffsetOutput();

	if (!IsValid(SourceSpline) || !IsValid(DestSpline))
	{
		CITYBLD_LOG(LogCityBuild, OutResult, Error, TEXT("One of SourceSpline or DestSpline are missing"));
		return;
	}

	OutResult.bSuccess = true;
	
	if (Params.bMoveDestActorToRootOfSpline && DestSpline->GetOwner() && SourceSpline->GetOwner())
	{
		DestSpline->GetOwner()->SetActorLocation(SourceSpline->GetOwner()->GetActorLocation());
	}

	const bool bInPlaceModify = (SourceSpline == DestSpline) && IsValid(SourceSpline);
	if (!bInPlaceModify)
	{
		DestSpline->ClearSplinePoints();
	}
	OutResult.bSourceClockwiseWinding = CalculateSplineWinding(SourceSpline, OutResult.SourceWindingValue);

	if (Params.bSimpleCopyOnly)
	{
		// Simple Copy
		if (!bInPlaceModify)
		{
			CopySplineIntoSpline(DestSpline, SourceSpline);
		}

		int32 Inset = Params.bTrimEdgePoints ? 1 : 0;
		for (int32 Idx = Inset; Idx < SourceSpline->GetNumberOfSplinePoints() - Inset; Idx += 1)
		{
			FVector Point = SourceSpline->GetLocationAtSplinePoint(Idx, ESplineCoordinateSpace::Local);
			FVector Direction = SourceSpline->GetDirectionAtSplinePoint(Idx, ESplineCoordinateSpace::Local).GetSafeNormal();
			FVector Up = SourceSpline->GetUpVectorAtSplinePoint(Idx, ESplineCoordinateSpace::Local).GetSafeNormal();
			FVector Right = FVector::CrossProduct(Direction, Up).GetSafeNormal();

			float OffsetRight = Params.OffsetRight;
			float OffsetUp = Params.OffsetUp;
			if (Params.OffsetFunc)
			{
				Params.OffsetFunc(SourceSpline->GetDistanceAlongSplineAtSplinePoint(Idx), OffsetRight, OffsetUp);
			}

			DestSpline->SetLocationAtSplinePoint(Idx, 
					Point + OffsetRight * Right + OffsetUp * Up, 
					ESplineCoordinateSpace::Local, /* Update? */ false);
		}
	}
	else
	{
		// Edge Resample
		int32 LocalSplineIdx = -1;
		TArray<FSplineSample> SamplePoints;
		OffsetSpline_Internal(SourceSpline, Params, ESplineCoordinateSpace::World, SamplePoints);
		const bool bSourceIsLoop = SourceSpline->IsClosedLoop();
		if (bInPlaceModify)
		{
			DestSpline->ClearSplinePoints();
		}
		for (const FSplineSample& Sample : SamplePoints)
		{
			LocalSplineIdx += 1;
			DestSpline->AddSplinePoint(Sample.Location + Sample.Inset, ESplineCoordinateSpace::World, /* Update? */ false);
			DestSpline->SetSplinePointType(LocalSplineIdx, ESplinePointType::Linear, /* Update? */ false);
		}

		if (Params.SplineSampleSettings.bRemoveSelfIntersections)
		{
			FSelfIntersectionParams FixupParams;
			FixupParams.ZHeightThreshold = Params.SplineSampleSettings.SelfIntersectionZHeightThreshold;
			FixupParams.WindingThreshold = Params.SplineSampleSettings.SelfIntersectionWindingThreshold;
			FixupLinearSplineSelfIntersections(DestSpline, FixupParams, OutResult);
		}

		DestSpline->SetClosedLoop(bSourceIsLoop);
	}

	DestSpline->UpdateSpline();
}

void UCitySplineAlgorithms::OffsetSpline_Internal(
	class USplineComponent* Spline,
	const FSplineCopyOffsetParams& OffsetParams,
	ESplineCoordinateSpace::Type CoordSpace,
	TArray<FSplineSample>& OutSamplePoints)
{
	// Edge Resample
	float StartDistance = (OffsetParams.SplineSampleSettings.StartDistance >= 0.0f) ? OffsetParams.SplineSampleSettings.StartDistance : 0.0f;
	float EndDistance = (OffsetParams.SplineSampleSettings.EndDistance >= 0.0f) ? OffsetParams.SplineSampleSettings.EndDistance : Spline->GetSplineLength();
	int32 LocalSplineIdx = -1;

	if (OffsetParams.bTrimEdgePoints && (Spline->GetNumberOfSplinePoints() > 2))
	{
		StartDistance = Spline->GetDistanceAlongSplineAtSplinePoint(1);
		EndDistance = Spline->GetDistanceAlongSplineAtSplinePoint(Spline->GetNumberOfSplinePoints() - 2);
	}

	const float MinNewPointThreshold = OffsetParams.SplineSampleSettings.NewPointDistanceThreshold * OffsetParams.SplineSampleSettings.NewPointDistanceThreshold;
	const bool bHasMinPointTheshold = OffsetParams.SplineSampleSettings.NewPointDistanceThreshold > 0.0f;
	FVector LastPlacedPosition {FVector::ZeroVector};

	bool bDone = false;
	bool bAtLinearCorner = false;
	bool bLastSample = false;
	float Distance = StartDistance;
	while (!bDone || bLastSample)
	{
		float OffsetRight = OffsetParams.OffsetRight;
		float OffsetUp = OffsetParams.OffsetUp;
		if (OffsetParams.OffsetFunc)
		{
			OffsetParams.OffsetFunc(Distance, OffsetRight, OffsetUp);
		}
			
		FVector Point, Right;
		float BendAngle;
		CalculateLinearBendRightVectorAtDistance(Spline, Distance,
				OffsetParams.SplineSampleSettings.SamplingDistance, BendAngle, Point, Right, CoordSpace);
		FVector Up = Spline->GetUpVectorAtDistanceAlongSpline(Distance, CoordSpace).GetSafeNormal();
		FVector Direction = Spline->GetDirectionAtDistanceAlongSpline(Distance, CoordSpace).GetSafeNormal();
		if (OffsetParams.SplineSampleSettings.bQuickSampleLinearNeighbors)
		{
			Right *= -1.0;
		}
		else
		{
			Right = FVector::CrossProduct(Direction, Up).GetSafeNormal();
		}
		FVector Inset = OffsetRight * Right + OffsetUp * Up;
		FVector FinalLocation = Point + Inset;
			
		bool bHasSevereBend = false;
		if (bHasMinPointTheshold && (OffsetParams.SplineSampleSettings.SamplingMode == ESplineSampleMode::CurvatureThreshold))
		{
			bHasSevereBend = BendAngle > OffsetParams.SplineSampleSettings.CurvatureThreshold;
		}
			
		if ((LocalSplineIdx < 0) || !bHasMinPointTheshold || bHasSevereBend ||
			((LocalSplineIdx >= 0) && ((LastPlacedPosition - FinalLocation).SquaredLength() > MinNewPointThreshold)))
		{
			LocalSplineIdx += 1;
			
			FSplineSample& NewSample = OutSamplePoints.AddDefaulted_GetRef();
			NewSample.bIsLinearCorner = bAtLinearCorner;
			NewSample.Distance = Distance;
			NewSample.Inset = Inset;
			NewSample.Location = Point;
			LastPlacedPosition = FinalLocation;
		}

		if (bLastSample)
		{
			break;
		}

		float DistanceBefore = Distance;
		float DistanceDelta = ((EndDistance > StartDistance) ? 1.0f : -1.0f) * OffsetParams.SplineSampleSettings.SamplingDistance;
		switch (OffsetParams.SplineSampleSettings.SamplingMode)
		{
		case ESplineSampleMode::Uniform: {
			Distance += DistanceDelta;
			break; }
		case ESplineSampleMode::CurvatureThreshold: {
			Distance = FindNextDistanceThatMeetsCurvatureThreshold(Spline, Distance, DistanceDelta, EndDistance, OffsetParams.SplineSampleSettings, &bAtLinearCorner);
			break; }
		}
		bDone = (EndDistance > StartDistance) ? (Distance >= EndDistance) : (Distance <= EndDistance);
		if (bDone)
		{
			bLastSample = true;
			// Fix an edge case right at the end where we sample the same point again the same way
			if (OffsetParams.SplineSampleSettings.SamplingMode == ESplineSampleMode::CurvatureThreshold)
			{
				Distance -= DistanceDelta;
			}
		}
	}
}

float UCitySplineAlgorithms::FindNextDistanceThatMeetsCurvatureThreshold(
	USplineComponent* Spline,
	float StartingDistance,
	float DirectionDelta,
	float CutoffDistance,
	FSplineSamplingParams SampleParams,
	bool* bAtCornerRef)
{
	float Current = StartingDistance;
	bool bDone = false, bEarlyExit = false;
	float AccumulatedDeflection = 0.0f;
	const float DeflectionThreshold = SampleParams.CurvatureThreshold;
	bool bGoingStraight = false;
	const float SplineLen = Spline->GetSplineLength();
	const bool bIsClosedLoop = Spline->IsClosedLoop();
	const int32 NumSplinePoints = Spline->GetNumberOfSplinePoints();

	auto LoopedDistance = [&]() -> float
	{
		return FMath::IsNearlyZero(SplineLen) ? 0.0f : (bIsClosedLoop ? FMath::Fmod(Current + SplineLen, SplineLen) : Current);
	};
	auto LoopedSplinePoint = [&](int32 Idx) -> int32
	{
		return bIsClosedLoop ? FMath::Clamp(Idx, 0, NumSplinePoints - 1) : ((Idx + NumSplinePoints) % NumSplinePoints);
	};

	if (bAtCornerRef)
	{
		*bAtCornerRef = false;
	}
	
	float LastSample = Current;
	FVector LastDirection = -Spline->GetDirectionAtDistanceAlongSpline(LoopedDistance(), ESplineCoordinateSpace::Local).GetSafeNormal();
	if (LastDirection.IsNearlyZero())
	{
		return CutoffDistance;
	}
	
	if (SampleParams.bQuickSampleLinearNeighbors)
	{
		float SplinePointProgress = Spline->GetInputKeyValueAtDistanceAlongSpline(LoopedDistance());
		int32 NearestSplinePoint = FMath::RoundToInt(SplinePointProgress);
		int32 CurrentSplinePoint = FMath::Floor(SplinePointProgress);
		bool bAllNearbyPointsAreLinear =
			(Spline->GetSplinePointType(LoopedSplinePoint(NearestSplinePoint - 1)) == ESplinePointType::Linear) &&
			(Spline->GetSplinePointType(LoopedSplinePoint(NearestSplinePoint + 0)) == ESplinePointType::Linear) &&
			(Spline->GetSplinePointType(LoopedSplinePoint(NearestSplinePoint + 1)) == ESplinePointType::Linear);

		if (bAllNearbyPointsAreLinear && (NearestSplinePoint != NumSplinePoints - 1) && (NearestSplinePoint != 0))
		{
			Current = Spline->GetDistanceAlongSplineAtSplinePoint(LoopedSplinePoint(NearestSplinePoint + 1)) + DirectionDelta;
			if (bAtCornerRef)
			{
				*bAtCornerRef = true;
			}
			bEarlyExit = true;
		}
	}

	while (!bDone && !bEarlyExit)
	{
		FVector InnerDirection = -Spline->GetDirectionAtDistanceAlongSpline(LoopedDistance(), ESplineCoordinateSpace::Local).GetSafeNormal();
		if (InnerDirection.IsNearlyZero())
		{
			bDone = true;
			break;
		}
		float ThisDeflection = FMath::RadiansToDegrees(FMath::Acos(FVector::DotProduct(LastDirection, InnerDirection)));
		if (FMath::IsNearlyEqual(ThisDeflection, 180.0f, 0.1f))
		{
			FString OwnerContext = UKismetSystemLibrary::GetDisplayName(IsValid(Spline->GetOwner()) ? (UObject*)Spline->GetOwner() : Spline);
			UE_LOG(LogCityBuild, Warning, TEXT("[FindNextDistanceThatMeetsCurvatureThreshold] (%s) Found reversed direction between [%.2f, %.2f) at %.2f"), 
					*OwnerContext, StartingDistance, CutoffDistance, Current);
		}
		AccumulatedDeflection += ThisDeflection;

		// If we have deflected too much, exit
		if (AccumulatedDeflection > DeflectionThreshold)
		{
			bEarlyExit = true;
			break;
		}

		// Detect if we are "going straight". If we detect a "kink" after going straight, then place a sample there.
		if (!FMath::IsNearlyEqual(LastSample, Current) && FMath::IsNearlyEqual(ThisDeflection, 0.0f, 0.0001f))
		{
			bGoingStraight = true;
		}
		else if (bGoingStraight)
		{
			bEarlyExit = true;
			break;
		}

		LastSample = Current;
		Current += DirectionDelta;
		// Check to see if we have moved too far.
		bDone = (DirectionDelta < 0.0f) ? (Current <= CutoffDistance) : (Current >= CutoffDistance);
		LastDirection = InnerDirection;
	}

	float FinalDistance = bDone ? CutoffDistance : (Current - DirectionDelta);
	if (FMath::IsNearlyEqual(StartingDistance, FinalDistance))
	{
		FinalDistance += DirectionDelta;
	}
	return FinalDistance;
}

void UCitySplineAlgorithms::FixupLinearSplineSelfIntersections(
	USplineComponent* Spline,
	const FSelfIntersectionParams& Params,
	FSplineCopyOffsetOutput& InOutResult)
{
	InOutResult.bSuccess = true;
	if (Spline->GetNumberOfSplinePoints() < 3)
	{
		return;
	}

	bool bMadeACut {true};
	while (bMadeACut)
	{
		bMadeACut = false;
		int32 SplineLen = Spline->GetNumberOfSplinePoints();
		for (int32 Idx = 0; Idx < SplineLen; Idx += 1)
		{
			int32 Idx2 = (Idx + 1) % SplineLen;
			FVector CurrentStart = Spline->GetLocationAtSplinePoint(Idx, ESplineCoordinateSpace::Local);
			FVector CurrentEnd = Spline->GetLocationAtSplinePoint(Idx2, ESplineCoordinateSpace::Local);
			
			int32 CheckLen = Spline->IsClosedLoop() ? (SplineLen - 2) : (SplineLen - Idx - 2);
			for (int32 OOff = 1; OOff < CheckLen; OOff += 1)
			{
				int32 OIdx = (Idx + 1 + OOff) % SplineLen;
				int32 OIdx2 = (OIdx + 1) % SplineLen;
				FVector OtherStart = Spline->GetLocationAtSplinePoint(OIdx, ESplineCoordinateSpace::Local);
				FVector OtherEnd = Spline->GetLocationAtSplinePoint(OIdx2, ESplineCoordinateSpace::Local);

				// If the Z values are too far apart, don't worry about self-intersection.
				if ((Params.ZHeightThreshold > 0.0f) &&
					(FMath::Abs(OtherStart.Z - CurrentStart.Z) >= Params.ZHeightThreshold) &&
					(FMath::Abs(CurrentEnd.Z - OtherEnd.Z) >= Params.ZHeightThreshold))
				{
					continue;
				}

				// If the distances are too far apart, don't worry about self-intersection.
				if (Params.MaxDistanceBetweenPoints > 0.0f)
				{
					float Dist1 = Spline->GetDistanceAlongSplineAtSplinePoint(Idx), Dist2 = Spline->GetDistanceAlongSplineAtSplinePoint(Idx2);
					float ODist1 = Spline->GetDistanceAlongSplineAtSplinePoint(OIdx), ODist2 = Spline->GetDistanceAlongSplineAtSplinePoint(OIdx2);
					float SmallestDist = FMath::Min(
							FMath::Min(FMath::Abs(Dist2 - ODist2), FMath::Abs(Dist2 - ODist1)), 
							FMath::Min(FMath::Abs(Dist1 - ODist2), FMath::Abs(Dist1 - ODist1)));
					if (SmallestDist > Params.MaxDistanceBetweenPoints)
					{
						continue;
					}
				}

				// Parallel lines should be ignored for intersection tests.
				if (FMath::IsNearlyEqual(
					FMath::Abs(
						FVector::DotProduct(
							(OtherEnd - OtherStart).GetSafeNormal(), 
							(CurrentEnd - CurrentStart).GetSafeNormal())), 1.0f, 0.0001f))
				{
					continue;
				}

				FVector IntersectionPoint;
				// This function projects the points into the XY plane and checks for an intersection. The resulting value though includes proper Z value.
				if (FMath::SegmentIntersection2D(CurrentStart, CurrentEnd, OtherStart, OtherEnd, IntersectionPoint))
				{
					// By default, reject the next part of the loop.
					int32 CutEnd = Idx2; // the piece we move
					int32 CutStart = Idx2 + 1; // where we start deleting
					int32 NextLoopLen = (OIdx - Idx);
					if (OIdx < Idx) // NOTE: this will only happen on closed loops
					{
						NextLoopLen = SplineLen - (Idx - OIdx);
					}
					int32 PrevLoopLen = SplineLen - NextLoopLen;
					int32 CutLength = NextLoopLen - 1; // Length of the cut

					// If we have a closed loop, we need to make sure we maintain our winding.
					if (Spline->IsClosedLoop())
					{
						// Because there is a crossing, we expect each side to have a different winding (or the Winding value is zero).
						float PrevLoopWinding {0.0f}, NextLoopWinding {0.0f};
						bool bPrevLoopClockwise = CalculateSplineWinding(Spline, OIdx2, PrevLoopLen, {IntersectionPoint}, PrevLoopWinding);
						bool bPrevHasCrossings = SplineSegmentHasAnyCrossings(Spline, Params.ZHeightThreshold, OIdx2, PrevLoopLen);
						bool bNextLoopClockwise = CalculateSplineWinding(Spline, Idx2, NextLoopLen, {IntersectionPoint}, NextLoopWinding);
						bool bNextHasCrossings = SplineSegmentHasAnyCrossings(Spline, Params.ZHeightThreshold, Idx2, NextLoopLen);
						
						auto WindingIsInsignificant = [&](float WindingValue) -> bool
						{
							// Old logic: FMath::IsNearlyZero(WindingValue)
							return FMath::IsWithinInclusive(FMath::Abs(WindingValue), -SMALL_NUMBER, Params.WindingThreshold + SMALL_NUMBER);
						};

						// Previous winding being zero means it is a very tiny "loop" (overlapping points)
						bool bConditionA = WindingIsInsignificant(PrevLoopWinding);
						// Previous loop is "perfect" and is oppositely wound
						bool bConditionB = (!bPrevHasCrossings && !WindingIsInsignificant(PrevLoopWinding) && (bPrevLoopClockwise != InOutResult.bSourceClockwiseWinding));
						// If the next loop's winding matches, then the previous one should be deleted
						bool bConditionC = (!WindingIsInsignificant(NextLoopWinding) && (bNextLoopClockwise == InOutResult.bSourceClockwiseWinding)) &&
								(FMath::Abs(PrevLoopWinding) < FMath::Abs(NextLoopWinding));

						// Use our winding to figure out which part of the cross loop to keep.
						if (bConditionA || bConditionB || bConditionC)
						{
							// Cut the previous part of the loop out.
							CutEnd = OIdx2;
							CutStart = OIdx2 + 1;
							CutLength = PrevLoopLen - 1;
						}

						// Degenerate case... note sure where to make the cut (the curve must be really deformed!)
						if (!WindingIsInsignificant(PrevLoopWinding) && !WindingIsInsignificant(NextLoopWinding) && (bPrevLoopClockwise == bNextLoopClockwise))
						{
							// We hit the degenerate case when there are lots of crossings messing up our winding calculation. However, if our next loop
							// doesn't have any crossings, then if we got here then it is oppositely wound and should be cut. Otherwise we just need to
							// skip and hope at another iteration we will eventually fix up this intersection.
							if (bNextHasCrossings)
							{
								continue;
							}
						}
					}
					
					CutEnd = CutEnd % SplineLen;
					CutStart = CutStart % SplineLen;

					// Move CurrentEnd to the intersection point and remove all points between Idx + 1 and OIdx + 1.
					Spline->SetLocationAtSplinePoint(CutEnd, IntersectionPoint, ESplineCoordinateSpace::Local, /* Update? */ false);

					// Actually make the cut!
					for (int32 RIdx = 0; RIdx < CutLength; RIdx += 1)
					{
						// If that index is no longer value, remove from beginning
						if (CutStart >= Spline->GetNumberOfSplinePoints())
						{
							CutStart = 0;
						}
						Spline->RemoveSplinePoint(CutStart, /* Update? */ false);
					}

					bMadeACut = true;
					break;
				}
			} // for (other)

			// If we made a cut, then start searching for a crossing again from the beginning.
			if (bMadeACut)
			{
				break;
			}
		} // for (current)
	} // while (cut)

	// Closed loops should maintain their chirality.
	//if (Spline->IsClosedLoop())
	{
		float FinalWinding;
		bool bFinalIsClockwise = CalculateSplineWinding(Spline, FinalWinding);

		if (bFinalIsClockwise != InOutResult.bSourceClockwiseWinding)
		{
			InOutResult.bSuccess = false;
			CITYBLD_LOG(LogCityBuild, InOutResult, Error, TEXT("Final curve is inverted."));
		}
	}
	//else
	{
		/// @TODO: How do we check if a line inverts?
	}
}

bool UCitySplineAlgorithms::SplineSegmentHasAnyCrossings(
	USplineComponent* Spline,
	float ZHeightThreshold,
	int32 StartIdx,
	int32 Len)
{
	bool bHasCrossing = false;

	int32 SplineLen = Spline->GetNumberOfSplinePoints();
	for (int32 Offs = 0; Offs < Len; Offs += 1)
	{
		int32 Idx = (StartIdx + Offs) % SplineLen;
		int32 Idx2 = (Idx + 1) % SplineLen;
		FVector CurrentStart = Spline->GetLocationAtSplinePoint(Idx, ESplineCoordinateSpace::Local);
		FVector CurrentEnd = Spline->GetLocationAtSplinePoint(Idx2, ESplineCoordinateSpace::Local);
			
		for (int32 OOff = 1; OOff < Len - 2; OOff += 1)
		{
			int32 OIdx = (Idx + 1 + OOff) % SplineLen;
			int32 OIdx2 = (OIdx + 1) % SplineLen;
			FVector OtherStart = Spline->GetLocationAtSplinePoint(OIdx, ESplineCoordinateSpace::Local);
			FVector OtherEnd = Spline->GetLocationAtSplinePoint(OIdx2, ESplineCoordinateSpace::Local);
			
			// If the Z values are too far apart, don't worry about self-intersection.
			if ((ZHeightThreshold > 0.0f) && 
				(FMath::Abs(OtherStart.Z - CurrentStart.Z) >= ZHeightThreshold) &&
				(FMath::Abs(CurrentEnd.Z - OtherEnd.Z) >= ZHeightThreshold))
			{
				continue;
			}

			// Parallel lines should be ignored for intersection tests.
			if (FMath::IsNearlyEqual(
				FMath::Abs(
					FVector::DotProduct(
						(OtherEnd - OtherStart).GetSafeNormal(), 
						(CurrentEnd - CurrentStart).GetSafeNormal())), 1.0f, 0.0001f))
			{
				continue;
			}

			FVector IntersectionPoint;
			// This function projects the points into the XY plane and checks for an intersection. The resulting value though includes proper Z value.
			if (FMath::SegmentIntersection2D(CurrentStart, CurrentEnd, OtherStart, OtherEnd, IntersectionPoint))
			{
				bHasCrossing = true;
				break;
			}
		}

		if (bHasCrossing)
		{
			break;
		}
	}

	return bHasCrossing;
}

void UCitySplineAlgorithms::GenerateInnerRectanglesBetweenSplines(
	class USplineComponent* InnerSpline, 
	class USplineComponent* OuterSpline,
	const FInnerRectangleGenParams& Params,
	FInnerRectangleGenOutput& OutResult)
{
	OutResult.bSuccess = false;

	if (!IsValid(InnerSpline) || !IsValid(OuterSpline))
	{
		CITYBLD_LOG(LogCityBuild, OutResult, Error, TEXT("[GenerateInnerRectanglesBetweenSplines] Invalid input splines"));
		return;
	}

	if ((InnerSpline->GetNumberOfSplinePoints() < 3) || (OuterSpline->GetNumberOfSplinePoints() < 3))
	{
		CITYBLD_LOG(LogCityBuild, OutResult, Error, TEXT("[GenerateInnerRectanglesBetweenSplines] Not enough points in input splines"));
		return;
	}

	if (Params.LotLengthRange.IsEmpty() ||
		(!Params.LotLengthRange.GetUpperBound().IsClosed() || !Params.LotLengthRange.GetLowerBound().IsClosed()) ||
		(Params.LotLengthRange.GetLowerBoundValue() < 0.01f))
	{
		CITYBLD_LOG(LogCityBuild, OutResult, Error, TEXT("[GenerateInnerRectanglesBetweenSplines] LotLengthRange must be non-empty, non-zero, and closed"));
		return;
	}

	if (Params.SplineSampleSettings.SamplingMode != ESplineSampleMode::CurvatureThreshold)
	{
		CITYBLD_LOG(LogCityBuild, OutResult, Error, TEXT("[GenerateInnerRectanglesBetweenSplines] SplineSampleSettings must be set to ::CurvatureThreshold"));
		return;
	}

	// Trace along the inner spline's points, projecting towards the outer spline. 
	
	FSplineCurves FlattenedSpline;
	GetFlattenedSplineCurve(OuterSpline, FlattenedSpline);

	float InnerDistance = 0.0f;
	float OuterDistanceWatermark = -1.0f;
	float InnerSplineLength = InnerSpline->GetSplineLength();
	float OuterSplineLength = OuterSpline->GetSplineLength();
	FInnerRectangleDescription* CurrentLot = nullptr;
	
	auto FinishLot = [&]()
	{
		if (CurrentLot)
		{
			ensure(CurrentLot->InnerDistances.Num() > 1);
			
			TArray<TArray<float>*> ArraysToCheck = {&CurrentLot->InnerDistances, &CurrentLot->OuterDistances};
			TArray<float*> Totals = {&CurrentLot->TotalInnerDistance, &CurrentLot->TotalOuterDistance};
			TArray<float> Lengths = {InnerSplineLength, OuterSplineLength};
			for (int32 ArrayIdx = 0; ArrayIdx < ArraysToCheck.Num(); ArrayIdx += 1)
			{
				// Remove extra points that are probably too close together.
				TArray<float>* ArrayRef = ArraysToCheck[ArrayIdx];
				TArray<float>& Array = *ArrayRef;
				for (int32 Idx = 1; Idx < Array.Num(); Idx += 1)
				{
					float Previous = Array[Idx - 1];
					float Current = Array[Idx];
					if (FMath::Abs(Current - Previous) <= Params.MinDistanceDifference)
					{
						Array.RemoveAt(Idx);
						Idx -= 1;
					}
				}

				// Calculate the length of each edge
				float& Total = *Totals[ArrayIdx];
				float Length = Lengths[ArrayIdx];
				for (int32 Idx = 1; Idx < Array.Num(); Idx += 1)
				{
					float Current = Array[Idx];
					float Previous = Array[Idx - 1];
					if (Current < Previous)
					{
						// Wrap around the end.
						Total += (Current + Length) - Previous;
					}
					else
					{
						Total += Current - Previous;
					}
				}
			}
		}
	};

	auto StartNewLot = [&]()
	{
		FinishLot();

		CurrentLot = &OutResult.CalculatedLots.AddDefaulted_GetRef();
		CurrentLot->InnerStartDistance = InnerDistance;
		CurrentLot->DesiredLotLength = FMath::FRandRange(Params.LotLengthRange.GetLowerBoundValue(), Params.LotLengthRange.GetUpperBoundValue());
		
		if (OutResult.CalculatedLots.Num() > 1)
		{
			auto& LastLot = OutResult.CalculatedLots[OutResult.CalculatedLots.Num() - 2];
			CurrentLot->InnerDistances.Add(LastLot.InnerDistances.Last());
			CurrentLot->OuterDistances.Add(LastLot.OuterDistances.Last());
		}
	};

	// Create our initial lot.
	StartNewLot();
	
	float SqrDist {0.0f};
	bool bInnerDone = false;
	bool bInnerLastSample = false;
	bool bPendingNewLot = false;
	while (!bInnerDone || bInnerLastSample)
	{
		float InnerAngle;
		FVector InnerLocation, InnerRight;
		CalculateLinearBendRightVectorAtDistance(InnerSpline, InnerDistance, 
				Params.SplineSampleSettings.SamplingDistance, InnerAngle, InnerLocation, InnerRight);
		// Record the largest angle. Useful for figuring out "corners".
		if (CurrentLot->InnerDistances.Num() > 0)
		{
			CurrentLot->LargestInnerBendAngle = FMath::Max(CurrentLot->LargestInnerBendAngle, InnerAngle);
		}
		
		// Figure out an intersection point on the OuterSpline (if any) and then approximate the current distance along it.
		FVector OffsetEndpoint = InnerLocation + Params.OffsetDistanceHint * InnerRight;
		float OffsetTime = FlattenedSpline.Position.InaccurateFindNearest(OffsetEndpoint, SqrDist);
		float TargetOuterDistance = OuterSpline->GetDistanceAlongSplineAtSplineInputKey(OffsetTime);
		// NOTE: We do some wrapping here to cancel out very tiny errors where we might sample the the end of the spline rather
		//       than the start by a small epsilon.
		TargetOuterDistance = FMath::Fmod(TargetOuterDistance + OuterSplineLength, OuterSplineLength);
		
		float LastOuterDistance = CurrentLot->OuterDistances.IsEmpty() ? TargetOuterDistance : CurrentLot->OuterDistances.Last();
		float LastModifier = 0.0f;

		// Special case for the last spline point.
		if (bInnerLastSample)
		{
			TargetOuterDistance = OutResult.CalculatedLots[0].OuterDistances[0];
		}

		// When we wrap around the spline subtract out the length so we can traverse it correctly...
		if (OuterDistanceWatermark > TargetOuterDistance)
		{
			if ((FMath::IsNearlyEqual(TargetOuterDistance, OutResult.CalculatedLots[0].OuterDistances[0]) ||
				(TargetOuterDistance <= OutResult.CalculatedLots[0].OuterDistances[0])) &&
				(OuterDistanceWatermark > OutResult.CalculatedLots[0].OuterDistances[0]))
			{
				LastModifier = -OuterSplineLength;
				LastOuterDistance += LastModifier;
			}
			else
			{
				TargetOuterDistance = OuterDistanceWatermark;
			}
		}

		// From the last outer spline sample to the current, perform a curvature sample along it to pick up any additional important points.
		if (TargetOuterDistance >= LastOuterDistance)
		{
			bool bOuterDone = false;
			bool bOuterLastSample = false;
			while (!bOuterDone || bOuterLastSample)
			{
				float OuterAngle;
				FVector OuterLocation, OuterRight;
				float WrappedOuterDistance = FMath::Fmod(LastOuterDistance + OuterSplineLength, OuterSplineLength);
				CalculateLinearBendRightVectorAtDistance(OuterSpline, WrappedOuterDistance, 
						Params.SplineSampleSettings.SamplingDistance, OuterAngle, OuterLocation, OuterRight);
				// Record the largest angle. Useful for figuring out "corners".
				if (CurrentLot->OuterDistances.Num() > 0)
				{
					CurrentLot->LargestOuterBendAngle = FMath::Max(CurrentLot->LargestOuterBendAngle, FMath::Abs(OuterAngle));
				}

				if (CurrentLot->OuterDistances.IsEmpty() || (LastOuterDistance > CurrentLot->OuterDistances.Last() + LastModifier))
				{
					CurrentLot->OuterDistances.Add(WrappedOuterDistance);
				}

				if (bOuterLastSample)
				{
					break;
				}

				float DistanceBefore = LastOuterDistance;
				LastOuterDistance = FindNextDistanceThatMeetsCurvatureThreshold(OuterSpline, LastOuterDistance,
						Params.SplineSampleSettings.SamplingDistance, TargetOuterDistance, Params.SplineSampleSettings);
				bOuterDone = (LastOuterDistance >= TargetOuterDistance);
				if (bOuterDone)
				{
					bOuterLastSample = true;
				}
			}
		}

		// Record our inner distance.
		CurrentLot->InnerDistances.Add(InnerDistance);
		OuterDistanceWatermark = TargetOuterDistance;
		if (bInnerLastSample)
		{
			break;
		}

		if (bPendingNewLot)
		{
			bPendingNewLot = false;
			StartNewLot();
		}

		// Search for the next sample point.
		float DistanceBefore = InnerDistance;
		float CuttoffDistance = FMath::Clamp(CurrentLot->InnerStartDistance + CurrentLot->DesiredLotLength, 0.0f, InnerSplineLength);
		InnerDistance = FindNextDistanceThatMeetsCurvatureThreshold(InnerSpline, InnerDistance, 
				Params.SplineSampleSettings.SamplingDistance, CuttoffDistance, Params.SplineSampleSettings);
		bInnerDone = (InnerDistance >= InnerSplineLength);
		bPendingNewLot = (InnerDistance >= CuttoffDistance);
		if (bInnerDone)
		{
			bInnerLastSample = true;
		}
	}

	FinishLot();

	// Sometimes a random lot will be too small (especially at the end). Make sure to merge together smaller lots if requested.
	if (Params.bMergeSmallerLots)
	{
		for (int32 Idx = 1; Idx < OutResult.CalculatedLots.Num(); Idx += 1)
		{
			auto& Lot = OutResult.CalculatedLots[Idx];
			if (FMath::Max(Lot.TotalInnerDistance, Lot.TotalOuterDistance) < (Params.LotLengthRange.GetLowerBoundValue() * 0.95f))
			{
				auto& PrevLot = OutResult.CalculatedLots[Idx - 1];
				PrevLot.InnerDistances.Append(Lot.InnerDistances);
				PrevLot.TotalInnerDistance += Lot.TotalInnerDistance;
				PrevLot.LargestInnerBendAngle = FMath::Max(PrevLot.LargestInnerBendAngle, Lot.LargestInnerBendAngle);
				PrevLot.OuterDistances.Append(Lot.OuterDistances);
				PrevLot.TotalOuterDistance += Lot.TotalOuterDistance;
				PrevLot.LargestOuterBendAngle = FMath::Max(PrevLot.LargestOuterBendAngle, Lot.LargestOuterBendAngle);

				OutResult.CalculatedLots.RemoveAt(Idx);
				Idx -= 1;
			}
		}
	}

	// Don't quite trust the "BendAngle" we computed... let's recompute them.
	for (int32 LIdx = 1; LIdx < OutResult.CalculatedLots.Num(); LIdx += 1)
	{
		auto& Lot = OutResult.CalculatedLots[LIdx];
		Lot.LargestInnerBendAngle = 0.0f;
		Lot.LargestOuterBendAngle = 0.0f;

		for (int32 Idx = 0; Idx < Lot.InnerDistances.Num() - 2; Idx += 1)
		{
			TArray<FVector> Locations = {
				InnerSpline->GetLocationAtDistanceAlongSpline(Lot.InnerDistances[Idx + 0], ESplineCoordinateSpace::Local),
				InnerSpline->GetLocationAtDistanceAlongSpline(Lot.InnerDistances[Idx + 1], ESplineCoordinateSpace::Local),
				InnerSpline->GetLocationAtDistanceAlongSpline(Lot.InnerDistances[Idx + 2], ESplineCoordinateSpace::Local),
			};

			FVector AB = (Locations[1] - Locations[0]).GetSafeNormal();
			FVector BC = (Locations[2] - Locations[1]).GetSafeNormal();
			float Angle = FMath::RadiansToDegrees(FMath::Acos(FVector::DotProduct(AB, BC)));
			Lot.LargestInnerBendAngle = FMath::Max(Lot.LargestInnerBendAngle, Angle);
		}

		for (int32 Idx = 0; Idx < Lot.OuterDistances.Num() - 2; Idx += 1)
		{
			TArray<FVector> Locations = {
				OuterSpline->GetLocationAtDistanceAlongSpline(Lot.OuterDistances[Idx + 0], ESplineCoordinateSpace::Local),
				OuterSpline->GetLocationAtDistanceAlongSpline(Lot.OuterDistances[Idx + 1], ESplineCoordinateSpace::Local),
				OuterSpline->GetLocationAtDistanceAlongSpline(Lot.OuterDistances[Idx + 2], ESplineCoordinateSpace::Local),
			};

			FVector AB = (Locations[1] - Locations[0]).GetSafeNormal();
			FVector BC = (Locations[2] - Locations[1]).GetSafeNormal();
			float Angle = FMath::RadiansToDegrees(FMath::Acos(FVector::DotProduct(AB, BC)));
			Lot.LargestOuterBendAngle = FMath::Max(Lot.LargestOuterBendAngle, Angle);
		}
	}

	OutResult.bSuccess = true;
}

void UCitySplineAlgorithms::FillLotFromClosedSpline(
	class USplineComponent* LotSpline, 
	class USplineComponent* SourceSpline,
	FFillLotParams Params, 
	FFillLotResult& OutResult)
{
	OutResult = FFillLotResult();
	if (!IsValid(LotSpline) || !IsValid(SourceSpline))
	{
		/// @TODO: error
		return;
	}
	TArray<FVector> WorldLoop;
	WorldLoop.Reserve(SourceSpline->GetNumberOfSplinePoints());

	FVector AverageLocation = FVector::ZeroVector;
	float MaxZ = -std::numeric_limits<float>::infinity(), MinZ = std::numeric_limits<float>::infinity();

	for (int32 Idx = 0; Idx < SourceSpline->GetNumberOfSplinePoints(); Idx += 1)
	{
		FVector Loc = SourceSpline->GetLocationAtSplinePoint(Idx, ESplineCoordinateSpace::World);

		AverageLocation += Loc;
		MinZ = FMath::Min(MinZ, Loc.Z);
		MaxZ = FMath::Max(MaxZ, Loc.Z);

		WorldLoop.Add(Loc);
		OutResult.IsOuterArray.Add(true);
	}

	AverageLocation /= (float)WorldLoop.Num();

	auto ApplyZTransform = [&](FVector Location) -> FVector
	{
		if (Params.bFlattenLot)
		{
			if (Params.ZAnchor < 0.0f)
			{
				Location.Z = FMath::Lerp(MinZ, AverageLocation.Z, Params.ZAnchor + 1.0f);
			}
			else if (Params.ZAnchor > 0.0f)
			{
				Location.Z = FMath::Lerp(AverageLocation.Z, MaxZ, Params.ZAnchor);
			}
			else
			{
				Location.Z = AverageLocation.Z;
			}
		}
		return Location;
	};

	LotSpline->ClearSplinePoints();
	if (AActor* Lot = LotSpline->GetOwner())
	{
		Lot->SetActorLocation(ApplyZTransform(AverageLocation));
	}

	for (const FVector& WorldLoc : WorldLoop)
	{
		LotSpline->AddSplinePoint(ApplyZTransform(WorldLoc), ESplineCoordinateSpace::World, /* Update? */ false);
		LotSpline->SetSplinePointType(LotSpline->GetNumberOfSplinePoints() - 1, ESplinePointType::Linear, /* Update? */ false);
	}
	LotSpline->UpdateSpline();
}

void UCitySplineAlgorithms::FillLotBorderSpline(
	class USplineComponent* LotSpline, 
	class USplineComponent* InnerSpline,
	class USplineComponent* OuterSpline,
	FFillLotParams Params,
	const FInnerRectangleDescription& PlotDescription,
	FFillLotResult& OutResult)
{
	OutResult = FFillLotResult();
	if (!IsValid(LotSpline) || !IsValid(InnerSpline) || !IsValid(OuterSpline))
	{
		/// @TODO: error
		return;
	}

	const float InnerSplineLen = InnerSpline->GetSplineLength();
	const float OuterSplineLen = OuterSpline->GetSplineLength();
	
	TArray<FVector> WorldLoop;
	WorldLoop.Reserve(PlotDescription.InnerDistances.Num() + PlotDescription.OuterDistances.Num());

	FVector AverageLocation = FVector::ZeroVector;
	float MaxZ = -std::numeric_limits<float>::infinity(), MinZ = std::numeric_limits<float>::infinity();

	bool bIsTooCurvy = (PlotDescription.LargestInnerBendAngle > Params.VarianceAngleThreshold) || (PlotDescription.LargestOuterBendAngle > Params.VarianceAngleThreshold);
	if ((Params.InnerOffsetVariance.HasLowerBound() && Params.InnerOffsetVariance.HasUpperBound()) && !PlotDescription.InnerDistances.IsEmpty() && !bIsTooCurvy)
	{
		float RandOffset = 0.0f;
		if (Params.VarianceSeed >= 0)
		{
			FRandomStream Stream(Params.VarianceSeed);
			RandOffset = Stream.FRandRange(Params.InnerOffsetVariance.GetLowerBoundValue(), Params.InnerOffsetVariance.GetUpperBoundValue());
		}
		else
		{
			RandOffset = FMath::FRandRange(Params.InnerOffsetVariance.GetLowerBoundValue(), Params.InnerOffsetVariance.GetUpperBoundValue());
		}
		
		FSplineCopyOffsetParams OffsetParams;
		OffsetParams.bSimpleCopyOnly = false;
		OffsetParams.bMoveDestActorToRootOfSpline = false;
		OffsetParams.bTrimEdgePoints = false;
		OffsetParams.SplineSampleSettings.SamplingMode = ESplineSampleMode::CurvatureThreshold;
		OffsetParams.SplineSampleSettings.StartDistance = FMath::Min(PlotDescription.InnerDistances[0], PlotDescription.InnerDistances.Last());
		OffsetParams.SplineSampleSettings.EndDistance   = FMath::Max(PlotDescription.InnerDistances[0], PlotDescription.InnerDistances.Last());
		OffsetParams.OffsetRight = RandOffset;

		TArray<FSplineSample> SamplePoints;
		OffsetSpline_Internal(InnerSpline, OffsetParams, ESplineCoordinateSpace::World, SamplePoints);

		for (int32 Idx = SamplePoints.Num() - 1; Idx >= 0; Idx -= 1)
		{
			const FSplineSample& Sample = SamplePoints[Idx];
			FVector Loc = Sample.Location + Sample.Inset;
			AverageLocation += Loc;
			WorldLoop.Add(Loc);
			OutResult.IsOuterArray.Add(false);
		}
	}
	else
	{
		for (int32 Idx = PlotDescription.InnerDistances.Num() - 1; Idx >= 0; Idx -= 1)
		{
			float Distance = FMath::Fmod(PlotDescription.InnerDistances[Idx] + InnerSplineLen, InnerSplineLen);
			FVector Loc = InnerSpline->GetLocationAtDistanceAlongSpline(Distance, ESplineCoordinateSpace::World);
		
			AverageLocation += Loc;
			WorldLoop.Add(Loc);
			OutResult.IsOuterArray.Add(false);
		}
	}

	for (int32 Idx = 0; Idx < PlotDescription.OuterDistances.Num(); Idx += 1)
	{
		float Distance = FMath::Fmod(PlotDescription.OuterDistances[Idx] + OuterSplineLen, OuterSplineLen);
		FVector Loc = OuterSpline->GetLocationAtDistanceAlongSpline(Distance, ESplineCoordinateSpace::World);

		AverageLocation += Loc;
		MinZ = FMath::Min(MinZ, Loc.Z);
		MaxZ = FMath::Max(MaxZ, Loc.Z);

		WorldLoop.Add(Loc);
		OutResult.IsOuterArray.Add(true);
	}

	AverageLocation /= (float)WorldLoop.Num();

	auto ApplyZTransform = [&](FVector Location) -> FVector
	{
		if (Params.bFlattenLot)
		{
			if (Params.ZAnchor < 0.0f)
			{
				Location.Z = FMath::Lerp(MinZ, AverageLocation.Z, Params.ZAnchor + 1.0f);
			}
			else if (Params.ZAnchor > 0.0f)
			{
				Location.Z = FMath::Lerp(AverageLocation.Z, MaxZ, Params.ZAnchor);
			}
			else
			{
				Location.Z = AverageLocation.Z;
			}
		}
		return Location;
	};

	LotSpline->ClearSplinePoints();
	if (AActor* Lot = LotSpline->GetOwner())
	{
		Lot->SetActorLocation(ApplyZTransform(AverageLocation));
	}

	for (const FVector& WorldLoc : WorldLoop)
	{
		LotSpline->AddSplinePoint(ApplyZTransform(WorldLoc), ESplineCoordinateSpace::World, /* Update? */ false);
		LotSpline->SetSplinePointType(LotSpline->GetNumberOfSplinePoints() - 1, ESplinePointType::Linear, /* Update? */ false);
	}
	LotSpline->UpdateSpline();
}

void UCitySplineAlgorithms::UpdateLotBorderProperties(
	FFillLotResult InFillResult, 
	FCleanupSplineResult CleanupResult, 
	FFillLotResult& OutFillResult)
{
	OutFillResult = InFillResult;
	OutFillResult.RemovedPointsDuringCleanup = CleanupResult.RemovedPoints;

	int32 PointsRemoved = 0;
	for (int32 Idx : CleanupResult.RemovedPoints)
	{
		if (ensure(OutFillResult.IsOuterArray.IsValidIndex(Idx - PointsRemoved)))
		{
			OutFillResult.IsOuterArray.RemoveAt(Idx - PointsRemoved);
		}
		PointsRemoved += 1;
	}
}

void UCitySplineAlgorithms::ConvertStaticMeshesToInstances(
	AActor* TargetActor,
	const TArray<class UStaticMeshComponent*>& StaticMeshes,
	bool bDestroyStaticMeshes,
	TArray<class UHierarchicalInstancedStaticMeshComponent*>& OutHISMs)
{
	OutHISMs.Empty();

	struct FMatInfo
	{
		class UMaterialInterface* Material {nullptr};
		FName Slot {NAME_None};

		FMatInfo() {}
		FMatInfo(class UMaterialInterface* InMaterial, FName InSlot) : Material(InMaterial), Slot(InSlot) {}

		bool operator==(const FMatInfo& Other) const
		{
			return (Material == Other.Material) && (Slot == Other.Slot);
		}
	};
	struct FMeshMatSet
	{
		class UStaticMesh* Mesh {nullptr};
		TArray<FMatInfo> Materials;
		TArray<UStaticMeshComponent*> AssociatedComponents;
		UHierarchicalInstancedStaticMeshComponent* ExistingHISM {nullptr};

		bool operator==(const FMeshMatSet& Other) const
		{
			return (Mesh == Other.Mesh) && (Materials == Other.Materials);
		}
	};
	
	TArray<FMeshMatSet> UniqueMeshMats;

	for (UStaticMeshComponent* SM : StaticMeshes)
	{
		FMeshMatSet NewSet;
		NewSet.Mesh = SM->GetStaticMesh();

		const auto& Slots = SM->GetMaterialSlotNames();
		const auto& Mats = SM->GetMaterials();
		for (int32 Idx = 0; Idx < Mats.Num(); Idx += 1)
		{
			NewSet.Materials.Add(FMatInfo(Mats[Idx], Slots[Idx]));
		}

		int32 AddIdx = UniqueMeshMats.AddUnique(NewSet);
		UniqueMeshMats[AddIdx].AssociatedComponents.Add(SM);
	}
	
	TArray<UHierarchicalInstancedStaticMeshComponent*> ExistingHISMs;
	if (TargetActor)
	{
		TargetActor->ForEachComponent(false, [&](UActorComponent* ActorComp)
		{
			if (auto* HISM = Cast<UHierarchicalInstancedStaticMeshComponent>(ActorComp))
			{
				FMeshMatSet NewSet;
				NewSet.Mesh = HISM->GetStaticMesh();

				const auto& Slots = HISM->GetMaterialSlotNames();
				const auto& Mats = HISM->GetMaterials();
				for (int32 Idx = 0; Idx < Mats.Num(); Idx += 1)
				{
					NewSet.Materials.Add(FMatInfo(Mats[Idx], Slots[Idx]));
				}

				int32 Index = UniqueMeshMats.Find(NewSet);
				if (Index != INDEX_NONE)
				{
					UniqueMeshMats[Index].ExistingHISM = HISM;
				}
			}
		});
	}

	for (const FMeshMatSet& Set : UniqueMeshMats)
	{
		UHierarchicalInstancedStaticMeshComponent* HISM = Set.ExistingHISM;
		if (!IsValid(HISM))
		{
			if (IsValid(TargetActor) && !TargetActor->HasAnyFlags(RF_ClassDefaultObject))
			{
				HISM = Cast<UHierarchicalInstancedStaticMeshComponent>(
					TargetActor->AddComponentByClass(UHierarchicalInstancedStaticMeshComponent::StaticClass(),
						/* Manual Attachment? */ false, FTransform(), /* Deferred? */ false));
			}
			// Allow this case for when we are converting a Blueprint CDO to use HISMs instead of SMs
			else
			{
				HISM = NewObject<UHierarchicalInstancedStaticMeshComponent>();
			}
		}

		if (ensure(IsValid(HISM)))
		{
			HISM->SetStaticMesh(Set.Mesh);
			for (int32 Idx = 0; Idx < Set.Materials.Num(); Idx += 1)
			{
				HISM->SetMaterial(Idx, Set.Materials[Idx].Material);
			}
			OutHISMs.Add(HISM);

			for (UStaticMeshComponent* SM : Set.AssociatedComponents)
			{
				HISM->AddInstance(SM->GetComponentTransform(), /* World Space? */ true);
				if (bDestroyStaticMeshes)
				{
					SM->DestroyComponent();
				}
			}
		}
	}
}

void UCitySplineAlgorithms::CopyOverHismProperties(class UHierarchicalInstancedStaticMeshComponent* Source, class UHierarchicalInstancedStaticMeshComponent* Dest)
{
	if (!IsValid(Source) || !IsValid(Dest))
	{
		return;
	}

	Dest->SetStaticMesh(Source->GetStaticMesh());
	for (int32 Idx = 0; Idx < Source->GetNumMaterials(); Idx += 1)
	{
		Dest->SetMaterial(Idx, Source->GetMaterial(Idx));
	}
	
	for (int32 Idx = 0; Idx < Source->GetInstanceCount(); Idx += 1)
	{
		FTransform InstanceXform;
		Source->GetInstanceTransform(Idx, InstanceXform);
		Dest->AddInstance(InstanceXform);
	}
}

void UCitySplineAlgorithms::GetKeyValuePairsFromCurve(
	UCurveFloat* Curve, 
	TArray<FVector2D>& OutPairs)
{
	OutPairs.Empty();
	if (!IsValid(Curve))
	{
		return;
	}

	for (const FRichCurveKey& Key : Curve->FloatCurve.Keys)
	{
		OutPairs.Add(FVector2D(Key.Time, Key.Value));
	}
}

void UCitySplineAlgorithms::ExtractCurveSamples(UCurveFloat* Curve, FExtractCurveParams Params, TArray<FVector2D>& OutPairs)
{
	OutPairs.Empty();
	if (!IsValid(Curve))
	{
		return;
	}

	for (int32 Idx = 0; Idx < Curve->FloatCurve.Keys.Num(); Idx += 1)
	{
		const FRichCurveKey& Key = Curve->FloatCurve.Keys[Idx];
		switch (Key.InterpMode)
		{
			case RCIM_Linear:
				OutPairs.Add(FVector2D(Key.Time, Key.Value));
				break;

			case RCIM_Constant: {
				OutPairs.Add(FVector2D(Key.Time, Key.Value));
				if (Idx < Curve->FloatCurve.Keys.Num() - 1)
				{
					const FRichCurveKey& NextKey = Curve->FloatCurve.Keys[Idx + 1];
					OutPairs.Add(FVector2D(NextKey.Time, Key.Value));
				}
				break; }
			
			case RCIM_Cubic:
				/// @TODO: Do something smart here.
				OutPairs.Add(FVector2D(Key.Time, Key.Value));
				break;

			case RCIM_None:
				// Skip!
			default:
				break;
		}
	}

	// Apply transformation
	for (FVector2D& Sample : OutPairs)
	{
		Sample = Sample * Params.CurveScale;
	}
}

void UCitySplineAlgorithms::FindIntersectionsBetweenSplines(
	class USplineComponent* SplineA, 
	class USplineComponent* SplineB,
	FSplineIntersectionTestParams Params, 
	FSplineIntersectionTestOutput& OutOutput)
{
	OutOutput = FSplineIntersectionTestOutput();
	if (!IsValid(SplineA) || !IsValid(SplineB) || (SplineA->GetNumberOfSplinePoints() == 0) || (SplineB->GetNumberOfSplinePoints() == 0))
	{
		return;
	}

	FSplineCopyOffsetParams OffsetParams;
	OffsetParams.bMoveDestActorToRootOfSpline = false;
	OffsetParams.bSimpleCopyOnly = false;
	OffsetParams.bTrimEdgePoints = false;
	OffsetParams.SplineSampleSettings = Params.SampleSettings;

	// NOTE: use flattened splines to figure out nearest distances along curve to intersections.
	FSplineCurves FlattenedSplineA;
	FSplineCurves FlattenedSplineB;
	GetFlattenedSplineCurve(SplineA, FlattenedSplineA);
	GetFlattenedSplineCurve(SplineB, FlattenedSplineB);

	TArray<FSplineSample> SplineASamples;
	TArray<FSplineSample> SplineBSamples;
	OffsetSpline_Internal(SplineA, OffsetParams, ESplineCoordinateSpace::World, SplineASamples);
	OffsetSpline_Internal(SplineB, OffsetParams, ESplineCoordinateSpace::World, SplineBSamples);

	int32 SplineALen   = SplineASamples.Num();
	int32 SplineARange = SplineALen + (SplineA->IsClosedLoop() ? 1 : 0) - 1;
	int32 SplineBLen   = SplineBSamples.Num();
	int32 SplineBRange = SplineBLen + (SplineB->IsClosedLoop() ? 1 : 0) - 1;

	for (int32 Idx = 0; Idx < SplineARange; Idx += 1)
	{
		const FVector& CurrentStart = SplineASamples[Idx % SplineALen].Location;
		const FVector& CurrentEnd   = SplineASamples[(Idx + 1) % SplineALen].Location;
		for (int32 OIdx = 0; OIdx < SplineBRange; OIdx += 1)
		{
			const FVector& OtherStart = SplineBSamples[OIdx % SplineBLen].Location;
			const FVector& OtherEnd   = SplineBSamples[(OIdx + 1) % SplineBLen].Location;

			// If the Z values are too far apart, don't worry about self-intersection.
			if ((Params.ZDistanceThreshold > 0.0f) &&
				(FMath::Abs(OtherStart.Z - CurrentStart.Z) >= Params.ZDistanceThreshold) &&
				(FMath::Abs(CurrentEnd.Z - OtherEnd.Z) >= Params.ZDistanceThreshold))
			{
				continue;
			}

			// Parallel lines should be ignored for intersection tests.
			if (FMath::IsNearlyEqual(
				FMath::Abs(
					FVector::DotProduct(
						(OtherEnd - OtherStart).GetSafeNormal(), 
						(CurrentEnd - CurrentStart).GetSafeNormal())), 1.0f, 0.0001f))
			{
				continue;
			}

			FVector IntersectionPoint;
			// This function projects the points into the XY plane and checks for an intersection. The resulting value though includes proper Z value.
			if (FMath::SegmentIntersection2D(CurrentStart, CurrentEnd, OtherStart, OtherEnd, IntersectionPoint))
			{
				FSplineDistancePair& Intersection = OutOutput.Intersections.AddDefaulted_GetRef();
				FVector IntersectionPointA = SplineA->GetComponentToWorld().InverseTransformPosition(IntersectionPoint);
				FVector IntersectionPointB = SplineB->GetComponentToWorld().InverseTransformPosition(IntersectionPoint);

				IntersectionPointA.Z = 0.0f;
				IntersectionPointB.Z = 0.0f;

				float TmpDistance;
				// We can probably find this analytically... but eh
				Intersection.DistanceSplineA = SplineA->GetDistanceAlongSplineAtSplineInputKey(
						FlattenedSplineA.Position.InaccurateFindNearest(IntersectionPointA, TmpDistance));
				Intersection.DistanceSplineB = SplineB->GetDistanceAlongSplineAtSplineInputKey(
						FlattenedSplineB.Position.InaccurateFindNearest(IntersectionPointB, TmpDistance));
			}
		}
	}
}

bool UCitySplineAlgorithms::SegmentIntersection2D(
	const FVector& SegmentStartA, 
	const FVector& SegmentEndA, 
	const FVector& SegmentStartB, 
	const FVector& SegmentEndB, 
	FVector& OutIntersectionPoint)
{
	if (FMath::IsNearlyEqual(
		FMath::Abs(
			FVector::DotProduct(
				(SegmentEndA - SegmentStartA).GetSafeNormal(), 
				(SegmentEndB - SegmentStartB).GetSafeNormal())), 1.0f, 0.0001f))
	{
		return false;
	}

	return FMath::SegmentIntersection2D(SegmentStartA, SegmentEndA, SegmentStartB, SegmentEndB, OutIntersectionPoint);
}

float UCitySplineAlgorithms::ApproximateSurfaceAreaOfClosedSpline(class USplineComponent* Spline)
{
	float SurfaceArea = 0.0f;
	CalculateSplineWinding(Spline, SurfaceArea);
	return FMath::Abs(SurfaceArea);
}

void UFlattenPolylineAlongPrimaryEdge::ApplyModifier_Implementation(
	FVector SweepMinWS, 
	bool bMinEdgeIsPrimary, 
	FVector SweepMaxWS, 
	bool bMaxEdgeIsPrimary,
	TArray<FVector2D>& InOutLocalSweepEdge) const
{
	float MinValue = bMinEdgeIsPrimary ? 0.0f : 1.0f;
	float MaxValue = bMaxEdgeIsPrimary ? 0.0f : 1.0f;
	FVector2D StartPoint = (InOutLocalSweepEdge.Num() > 0)? InOutLocalSweepEdge[0] : FVector2D::ZeroVector;
	FVector2D EndPoint = (InOutLocalSweepEdge.Num() > 0)? InOutLocalSweepEdge.Last() : FVector2D::ZeroVector;
	for (FVector2D& EdgePoint : InOutLocalSweepEdge)
	{
		float Alpha = (EdgePoint - StartPoint).X / FMath::Abs(EndPoint.X - StartPoint.X);
		float Modifier = FMath::LerpStable(MinValue, MaxValue, Alpha);
		EdgePoint.Y *= Modifier;
	}
}

void UCitySplineAlgorithms::AppendSweepPolylineToDynamicMeshV2(
	UDynamicMesh* TargetMesh, 
	FAppendSweepPolylineParameters Parameters,
	UDynamicMesh*& OutTargetMesh, 
	TArray<FTransform>& OutSweptPath,
	FCityKitElementEdge& OutMinEdge, 
	FCityKitElementEdge& OutMaxEdge)
{
	OutTargetMesh = TargetMesh;
	OutSweptPath.Empty();

	TArray<FTransform> FlatPath;

	if (!IsValid(Parameters.SweepPath) || !IsValid(TargetMesh) || !IsValid(Parameters.SweepShape) || (Parameters.SweepShapeScale <= SMALL_NUMBER))
	{
		return;
	}

	FSplineSamplingParams SampleParams = Parameters.SweepPathSampleParams;
	const float SweepPathLength = Parameters.SweepPath->GetSplineLength();
	TArray<float> DebugSweepDistanceSamples;
	VisitPointsAlongSpline(Parameters.SweepPath, 
			(SampleParams.StartDistance >= 0.0f) ? SampleParams.StartDistance : 0.0f, 
			(SampleParams.EndDistance >= 0.0f) ? SampleParams.EndDistance : SweepPathLength, 
			SampleParams, [&](float CurrentDistance)
	{
		DebugSweepDistanceSamples.Add(CurrentDistance);

		FTransform Xform = Parameters.SweepPath->GetTransformAtDistanceAlongSpline(CurrentDistance, ESplineCoordinateSpace::Local);
		OutSweptPath.Add(Xform);

		FVector Translation = Xform.GetTranslation();
		Translation.Z = 0.0f;
		Xform.SetTranslation(Translation);
		FlatPath.Add(Xform);

		return true;
	});

	FCleanupSplineParams CleanupOutput;
	CleanupOutput.bRemoveRedundantLinearPoints = (Parameters.SweepPathSampleParams.ForceMaxTravelDistance < 0.0f);
	FSelfIntersectionParams FixupParams;
	FixupParams.ZHeightThreshold = 1000.0f;// std::numeric_limits<float>::max();
	FixupParams.MaxDistanceBetweenPoints = 10000.0f;

	// Calculate the min and max edges so we can sweep across them.
	FCityKitElementEdge MaxEdge, MinEdge;
	UCityKitElementUtils::CalculateEdgeAlongPolylinePath(OutSweptPath, Parameters.SweepShape, Parameters.SweepShapeScale, /* Along Max */ true, MaxEdge, 
			/* Flatten? */ true, &CleanupOutput, &FixupParams, /* Closed Loop? */ Parameters.SweepPath->IsClosedLoop());
	UCityKitElementUtils::CalculateEdgeAlongPolylinePath(OutSweptPath, Parameters.SweepShape, Parameters.SweepShapeScale, /* Along Max */ false, MinEdge, 
			/* Flatten? */ true, &CleanupOutput, &FixupParams, /* Closed Loop? */ Parameters.SweepPath->IsClosedLoop());

	OutMinEdge = MinEdge;
	OutMaxEdge = MaxEdge;

	if ((MinEdge.SplineCurve.Position.Points.Num() < 2) || (MaxEdge.SplineCurve.Position.Points.Num() < 2))
	{
		return;
	}

	TArray<FVector2D> SweepShapeEdge;
	ExtractCurveSamples(Parameters.SweepShape, Parameters.SweepShapeSampleParams, SweepShapeEdge);

	if (SweepShapeEdge.Num() < 2)
	{
		return;
	}

	float SweepShapeStart = SweepShapeEdge[0].X;
	float SweepShapeWidth = SweepShapeEdge.Last().X - SweepShapeStart;

	// Create temporary splines so we get some of the nice functions they provide.
	USplineComponent* MinSpline = NewObject<USplineComponent>(Parameters.SweepPath->GetOwner());
	USplineComponent* MaxSpline = NewObject<USplineComponent>(Parameters.SweepPath->GetOwner());

	MinSpline->AttachToComponent(Parameters.SweepPath, FAttachmentTransformRules::SnapToTargetIncludingScale);
	MaxSpline->AttachToComponent(Parameters.SweepPath, FAttachmentTransformRules::SnapToTargetIncludingScale);

	SetSplineCurvesOnComponent(MinSpline, MinEdge.SplineCurve);
	SetSplineCurvesOnComponent(MaxSpline, MaxEdge.SplineCurve);

	float SourceWinding, MinSplineWinding, MaxSplineWinding;
	bool bSourceIsClockwise = CalculateSplineWinding(Parameters.SweepPath, SourceWinding);
	bool bMinIsClockwise = CalculateSplineWinding(MinSpline, MinSplineWinding);
	bool bMaxIsClockwise = CalculateSplineWinding(MaxSpline, MaxSplineWinding);

	// If clockwise-ness doesn't match or if one loop is much smaller than another, then the shape created is too tight and we will get bad geo.
	bool bMinIsTooSmall = (MinSplineWinding / MaxSplineWinding) < 0.05f;
	bool bMaxIsTooSmall = (MaxSplineWinding / MinSplineWinding) < 0.05f;
	if (Parameters.bAllowCollapsedLoops && Parameters.SweepPath->IsClosedLoop() && 
			((bMinIsClockwise != bMaxIsClockwise) || bMinIsTooSmall || bMaxIsTooSmall))
	{
		FVector AveragePoint {FVector::ZeroVector};
		USplineComponent* SplineToCollapse {nullptr};

		// Min is closer to Source
		if (((bMinIsClockwise != bMaxIsClockwise) && (bMinIsClockwise == bSourceIsClockwise)) || bMaxIsTooSmall)
		{
			// Convert Max spline into a single point.
			for (const auto& Point : MinEdge.SplineCurve.Position.Points)
			{
				AveragePoint += Point.OutVal;
			}
			AveragePoint /= (float)MinEdge.SplineCurve.Position.Points.Num();
			SplineToCollapse = MaxSpline;
		}
		// Max is closer to Source
		else
		{
			// Convert Min spline into a single point.
			for (const auto& Point : MaxEdge.SplineCurve.Position.Points)
			{
				AveragePoint += Point.OutVal;
			}
			AveragePoint /= (float)MaxEdge.SplineCurve.Position.Points.Num();
			SplineToCollapse = MinSpline;
		}

		SplineToCollapse->ClearSplinePoints();
		SplineToCollapse->AddSplinePoint(AveragePoint, ESplineCoordinateSpace::Local);
		SplineToCollapse->AddSplinePoint(AveragePoint, ESplineCoordinateSpace::Local);

		if (SplineToCollapse == MinSpline)
		{
			OutMinEdge = MinEdge;
		}
		else
		{
			OutMaxEdge = MaxEdge;
		}
	}

	FVector ToMaxEdge = (
			MaxSpline->GetLocationAtSplinePoint(0, ESplineCoordinateSpace::Local) - 
			MinSpline->GetLocationAtSplinePoint(0, ESplineCoordinateSpace::Local)).GetSafeNormal();
	float RightMultiplier = FMath::Sign(FVector::DotProduct(ToMaxEdge, MinSpline->GetRightVectorAtSplinePoint(0, ESplineCoordinateSpace::Local)));
	TArray<FVector> EdgeLoop;
	TArray<UE::Geometry::FVertexInfo> EdgeVerts;
	int32 EdgeLoopStart = 0, EdgeLoopMiddle = 0, EdgeLoopEnd = 0;
	FEdgeLoopTriangulationResult FinalTriangulation;
	float MinSplineLength = MinSpline->GetSplineLength();
	float MaxSplineLength = MaxSpline->GetSplineLength();
	float InitialMinToMax = (MaxSpline->GetLocationAtDistanceAlongSpline(0.0f, ESplineCoordinateSpace::Local) - 
			MinSpline->GetLocationAtDistanceAlongSpline(0.0f, ESplineCoordinateSpace::Local)).Length();
	
	struct FLocalMultisample
	{
		bool bValid {false};
		float MinDist {0.0f};
		float MaxDist {0.0f};
		FVector MinLoc {FVector::ZeroVector};
		FVector MinLocWS {FVector::ZeroVector};
		FVector MinUp {FVector::UpVector};
		FVector MaxLoc {FVector::ZeroVector};
		FVector MaxLocWS {FVector::ZeroVector};
		FVector MaxUp {FVector::UpVector};
		FVector MinToMax {FVector::RightVector};
		float ApproxDistBetween {0.0f};
		FQuat MinToMaxUp {FQuat::Identity};
		float AngleBetweenUps {0.0f};
		TArray<FVector2D> SweepEdge;
	};
	FLocalMultisample CurrentSample, LastSample;

	int32 MinThreshIdx = 1, MaxThreshIdx = 1;
	float MinDist = 0.0f; float MaxDist = 0.0f;
	float MinThresh = MinSpline->GetDistanceAlongSplineAtSplinePoint(MinThreshIdx);
	float MaxThresh = MaxSpline->GetDistanceAlongSplineAtSplinePoint(MaxThreshIdx);
	const float MinLength = MinSpline->GetSplineLength(), MaxLength = MaxSpline->GetSplineLength();
	bool bFlippedEdge = false;
	bool bLastSample = false;
	int32 IterationsWithoutProgress = 0;
	
	auto CaptureSample = [&]()
	{
		LastSample = CurrentSample;
		CurrentSample.bValid = true;
		CurrentSample.MinDist = MinDist;
		CurrentSample.MaxDist = MaxDist;
		CurrentSample.MinLoc = MinSpline->GetLocationAtDistanceAlongSpline(MinDist, ESplineCoordinateSpace::Local);
		CurrentSample.MinLocWS = MinSpline->GetLocationAtDistanceAlongSpline(MinDist, ESplineCoordinateSpace::World);
		CurrentSample.MinUp = MinSpline->GetUpVectorAtDistanceAlongSpline(MinDist, ESplineCoordinateSpace::Local);
		CurrentSample.MaxLoc = MaxSpline->GetLocationAtDistanceAlongSpline(MaxDist, ESplineCoordinateSpace::Local);
		CurrentSample.MaxLocWS = MaxSpline->GetLocationAtDistanceAlongSpline(MaxDist, ESplineCoordinateSpace::World);
		CurrentSample.MaxUp = MaxSpline->GetUpVectorAtDistanceAlongSpline(MaxDist, ESplineCoordinateSpace::Local);
		CurrentSample.MinToMax = CurrentSample.MaxLoc - CurrentSample.MinLoc;
		CurrentSample.ApproxDistBetween = FMath::Min(InitialMinToMax, CurrentSample.MinToMax.Length());
		CurrentSample.MinToMaxUp = FQuat::FindBetweenNormals(CurrentSample.MinUp, CurrentSample.MaxUp);
		CurrentSample.AngleBetweenUps = FMath::Abs(FMath::RadiansToDegrees(FMath::Acos(FVector::DotProduct(CurrentSample.MinUp, CurrentSample.MaxUp))));
		CurrentSample.SweepEdge = SweepShapeEdge;
	};

	bool bFlipFlop = false;

	while ((MinThreshIdx <= MinSpline->GetNumberOfSplinePoints()) || (MaxThreshIdx <= MaxSpline->GetNumberOfSplinePoints()) || bLastSample)
	{
		EdgeLoopStart = EdgeLoopMiddle;
		EdgeLoopMiddle = EdgeLoopEnd;

		CaptureSample();

		// Failsafe
		if ((LastSample.MinDist >= CurrentSample.MinDist) && (LastSample.MaxDist >= CurrentSample.MaxDist))
		{
			IterationsWithoutProgress += 1;
			if (IterationsWithoutProgress > 1000)
			{
				break;
			}
		}
		else
		{
			IterationsWithoutProgress = 0;
		}

		if (LastSample.bValid)
		{
			EdgeLoopStart = EdgeLoop.Num();
			
			TArray<FVector2D>& LocalSweepShapeEdge = CurrentSample.SweepEdge;
			// Optionally apply modifiers to the sweep.
			for (const FPolylineModifierSpec& ModifierSpec : Parameters.PolylineModifiers)
			{
				if (IsValid(ModifierSpec.ModifierModuleClass) && IsValid(ModifierSpec.OverlappingComponentClass))
				{
					FVector SweepStart = CurrentSample.MinLocWS;
					FVector SweepEnd = CurrentSample.MaxLocWS;
					TArray<TEnumAsByte<EObjectTypeQuery> > ObjectTypes { 
						UEngineTypes::ConvertToObjectType(ECollisionChannel::ECC_WorldDynamic),
						UEngineTypes::ConvertToObjectType(ECollisionChannel::ECC_WorldStatic),
					};
					TArray<AActor*> ActorsToIgnore;
					TArray<FHitResult> OutHits;
					UKismetSystemLibrary::SphereTraceMultiForObjects(TargetMesh, SweepStart, SweepEnd, 
							ModifierSpec.TraceRadius, ObjectTypes, true, ActorsToIgnore, EDrawDebugTrace::None, OutHits, true);
					for (const FHitResult& Hit : OutHits)
					{
						if (IsValid(Hit.GetComponent()) && Hit.GetComponent()->IsA(ModifierSpec.OverlappingComponentClass))
						{
							Cast<UPolylineModifierModule>(ModifierSpec.ModifierModuleClass->ClassDefaultObject)->ApplyModifier(
									SweepStart, Parameters.bMinEdgeIsPrimary, SweepEnd, Parameters.bMaxEdgeIsPrimary, LocalSweepShapeEdge);
						}
					}
				}
			}

			float MaxAngleUps = FMath::Max(CurrentSample.AngleBetweenUps, LastSample.AngleBetweenUps);
			MaxAngleUps = FMath::Max(MaxAngleUps, FMath::Abs(FMath::RadiansToDegrees(FMath::Acos(FVector::DotProduct(CurrentSample.MinUp, LastSample.MaxUp)))));
			MaxAngleUps = FMath::Max(MaxAngleUps, FMath::Abs(FMath::RadiansToDegrees(FMath::Acos(FVector::DotProduct(LastSample.MinUp, CurrentSample.MaxUp)))));
			float RequiredSampleRate = FMath::Max(MaxAngleUps / Parameters.MaxAllowedQuadTwistAngle, 0.0f);

			// Up-sample the edge here so we can handle warping
			if (RequiredSampleRate > 0.5f && (LocalSweepShapeEdge.Num() > 1))
			{
				const float SweepClamp = 1.0f / RequiredSampleRate;
				for (int32 EIdx = 1; EIdx < LocalSweepShapeEdge.Num(); EIdx += 1)
				{
					FVector2D Sample = LocalSweepShapeEdge[EIdx];
					FVector2D PrevSample = LocalSweepShapeEdge[EIdx - 1];
					float SweepXRatio = (Sample.X - SweepShapeStart) / SweepShapeWidth;
					float LastXRatio = (PrevSample.X - SweepShapeStart) / SweepShapeWidth;
					float SweepDist = SweepXRatio - LastXRatio;
					if (FMath::Abs(SweepDist) > SweepClamp)
					{
						float LerpFactor = SweepClamp / FMath::Abs(SweepDist);
						FVector2D NewSample;
						NewSample.X = FMath::Lerp(PrevSample.X, Sample.X, SweepClamp / FMath::Abs(SweepDist));
						NewSample.Y = FMath::Lerp(PrevSample.Y, Sample.Y, SweepClamp / FMath::Abs(SweepDist));
						LocalSweepShapeEdge.Insert(NewSample, EIdx);
					}
				}
			}

			bFlippedEdge = false;
			for (int32 LIdx = 0; LIdx < 2; LIdx += 1)
			{
				const FLocalMultisample& ThisSample = (LIdx == 0) ? LastSample : CurrentSample;
				for (int32 EIdx = 0; EIdx < ThisSample.SweepEdge.Num(); EIdx += 1)
				{
					FVector2D Sample = ThisSample.SweepEdge[bFlippedEdge ? (ThisSample.SweepEdge.Num() - EIdx - 1) : EIdx];
					float SweepXRatio = (Sample.X - SweepShapeStart) / SweepShapeWidth;
					
					FQuat UpRotator = FQuat::Slerp(FQuat::Identity, ThisSample.MinToMaxUp, SweepXRatio);
					FVector AppxUp = UpRotator.RotateVector(ThisSample.MinUp).GetSafeNormal();
					FVector EdgeLoc = ThisSample.MinLoc + (ThisSample.MinToMax * SweepXRatio) + (Parameters.SweepShapeScale * FVector::UpVector * Sample.Y);
					EdgeLoop.Add(EdgeLoc);
					UE::Geometry::FVertexInfo& NewVert = EdgeVerts.AddDefaulted_GetRef();
					NewVert.Position = EdgeLoc;
					// NOTE: Flip around UVs so they better match old method for UV generation
					NewVert.UV.X = (1.0f - SweepXRatio);
					NewVert.UV.Y = (FMath::Max(MinSplineLength, MaxSplineLength) - FMath::Max(ThisSample.MinDist, ThisSample.MaxDist)) / SampleParams.ForceMaxTravelDistance;
					NewVert.Normal = FVector3f(AppxUp);
					NewVert.bHaveN = true;
					NewVert.bHaveUV = true;
				}

				bFlippedEdge = !bFlippedEdge;
			}

			EdgeLoopEnd = EdgeLoop.Num();

			// Triangulate the edge.
			TArray<int32> NextBatch;
			for (int32 VIdx = 0; VIdx < (EdgeLoopEnd - EdgeLoopStart)/2 - 1; VIdx += 1)
			{
				NextBatch.Add(EdgeLoopStart + VIdx);
				NextBatch.Add(EdgeLoopEnd - VIdx - 2);
				NextBatch.Add(EdgeLoopEnd - VIdx - 1);

				NextBatch.Add(EdgeLoopStart + VIdx);
				NextBatch.Add(EdgeLoopStart + VIdx + 1);
				NextBatch.Add(EdgeLoopEnd - VIdx - 2);
			}
			
			FinalTriangulation.TriangleIndices.Append(NextBatch);
		}

		auto TryAdvanceIndex = [&](
			USplineComponent* SplineA, float& ADist, float& AThresh, int32& AThreshI,
			USplineComponent* SplineB, float& BDist, float& BThresh, int32& BThreshI,
			float Multiplier) -> bool
		{
			float DistTravel = 1.0f / Multiplier; //0.1f; // @FIXME: Not sure why but this improves the algorithm
			// Sample on SplineB to see where we are at with AThresh.
			FVector AThreshLoc = SplineA->GetLocationAtDistanceAlongSpline(AThresh, ESplineCoordinateSpace::Local);
			FVector BLocTest = AThreshLoc + DistTravel * Multiplier * SplineA->GetRightVectorAtDistanceAlongSpline(AThresh, ESplineCoordinateSpace::Local);
			float SqrDistance;
			float OffsetTime = SplineB->SplineCurves.Position.InaccurateFindNearest(BLocTest, SqrDistance);
			float TargetBDistance = SplineB->GetDistanceAlongSplineAtSplineInputKey(OffsetTime);
			
			float ALen = SplineA->GetSplineLength();
			float BLen = SplineB->GetSplineLength();
			// Wrap before beginning
			if (FMath::Abs((BDist + BLen) - TargetBDistance) < FMath::Abs(BDist - TargetBDistance))
			{
				TargetBDistance -= BLen;
			}
			// Wrap after end
			else if (FMath::Abs((TargetBDistance + BLen) - BDist) < FMath::Abs(TargetBDistance - BDist))
			{
				TargetBDistance += BLen;
			}
			
			// We have already sampled this distance. Fail.
			if ((TargetBDistance < BDist) || FMath::IsNearlyEqual(BDist, TargetBDistance, 0.001f))			
			{
				return false;
			}

			// Sample is farther than we should reach. Clamp and move to next threshold marker.
			if ((TargetBDistance > BThresh) || FMath::IsNearlyEqual(BThresh, TargetBDistance, 0.001f))
			{
				if (BThreshI >= SplineB->GetNumberOfSplinePoints())
				{
					return false;
				}
				BDist = BThresh;
				BThreshI += 1;
				if (BThreshI < SplineB->GetNumberOfSplinePoints())
				{
					BThresh = FMath::Max(SplineB->GetDistanceAlongSplineAtSplinePoint(BThreshI), BThresh);
				}
				else
				{
					BThresh = SplineB->GetSplineLength();
				}
			}
			else
			{
				BDist = TargetBDistance;
			}

			// Sample backwards on SplineA
			FVector ALocTest = SplineB->GetLocationAtDistanceAlongSpline(BDist, ESplineCoordinateSpace::Local) + 
					DistTravel * -Multiplier * SplineB->GetRightVectorAtDistanceAlongSpline(BDist, ESplineCoordinateSpace::Local);
			OffsetTime = SplineA->SplineCurves.Position.InaccurateFindNearest(ALocTest, SqrDistance);
			float DistToA = FVector::Dist(ALocTest, SplineB->GetLocationAtSplineInputKey(OffsetTime, ESplineCoordinateSpace::Local));
			float DistanceError = FMath::Sqrt(SqrDistance);
			float TargetADistance = SplineA->GetDistanceAlongSplineAtSplineInputKey(OffsetTime);
			
			// Wrap before beginning
			if (FMath::Abs((ADist + ALen) - TargetADistance) < FMath::Abs(ADist - TargetADistance))
			{
				TargetADistance -= ALen;
			}
			// Wrap after end
			else if (FMath::Abs((TargetADistance + ALen) - ADist) < FMath::Abs(TargetADistance - ADist))
			{
				TargetADistance += ALen;
			}
			
			// Only set ADist if it would advance it.
			if (TargetADistance > ADist)
			{
				// Greather than our threshold. Move threshold.
				if ((TargetADistance > AThresh) || FMath::IsNearlyEqual(AThresh, TargetADistance, 0.001f))
				{
					if (AThreshI < SplineA->GetNumberOfSplinePoints())
					{
						ADist = AThresh;
						AThreshI += 1;
						if (AThreshI < SplineA->GetNumberOfSplinePoints())
						{
							AThresh = FMath::Max(SplineA->GetDistanceAlongSplineAtSplinePoint(AThreshI), AThresh);
						}
						else
						{
							AThresh = SplineA->GetSplineLength();
						}
					}
				}
				// Accept new distance.
				else
				{
					ADist = TargetADistance;
				}
			}

			return true;
		};

		// Try to advance the distance along each spline.
		if (!bLastSample)
		{
			if (MaxThreshIdx > MaxSpline->GetNumberOfSplinePoints() || (MinThreshIdx > MinSpline->GetNumberOfSplinePoints()))
			{
				bFlipFlop = false;
			}

			if (!bFlipFlop && (MinThreshIdx <= MinSpline->GetNumberOfSplinePoints()))
			{
				if (!TryAdvanceIndex(MinSpline, MinDist, MinThresh, MinThreshIdx, MaxSpline, MaxDist, MaxThresh, MaxThreshIdx, 
						RightMultiplier * CurrentSample.ApproxDistBetween))
				{
					if (!TryAdvanceIndex(MaxSpline, MaxDist, MaxThresh, MaxThreshIdx, MinSpline, MinDist, MinThresh, MinThreshIdx, 
							-RightMultiplier * CurrentSample.ApproxDistBetween))
					{
						bFlipFlop = !bFlipFlop;
						MinDist = MinThresh;
						MinThreshIdx += 1;
						if (MinThreshIdx < MinSpline->GetNumberOfSplinePoints())
						{
							MinThresh = FMath::Max(MinSpline->GetDistanceAlongSplineAtSplinePoint(MinThreshIdx), MinThresh);
						}
						else
						{
							MinThresh = MinSplineLength;
						}
					}
				}
			}
			else if (MaxThreshIdx <= MaxSpline->GetNumberOfSplinePoints())
			{
				if (!TryAdvanceIndex(MaxSpline, MaxDist, MaxThresh, MaxThreshIdx, MinSpline, MinDist, MinThresh, MinThreshIdx, 
						-RightMultiplier * CurrentSample.ApproxDistBetween))
				{
					if (!TryAdvanceIndex(MinSpline, MinDist, MinThresh, MinThreshIdx, MaxSpline, MaxDist, MaxThresh, MaxThreshIdx, 
							RightMultiplier * CurrentSample.ApproxDistBetween))
					{
						bFlipFlop = !bFlipFlop;
						MaxDist = MaxThresh;
						MaxThreshIdx += 1;
						if (MaxThreshIdx < MaxSpline->GetNumberOfSplinePoints())
						{
							MaxThresh = FMath::Max(MaxSpline->GetDistanceAlongSplineAtSplinePoint(MaxThreshIdx), MaxThresh);
						}
						else
						{
							MaxThresh = MaxSplineLength;
						}
					}
				}
			}
		}

		// For closed loops, do one final sample to the beginning.
		if (!bLastSample && (MinThreshIdx > MinSpline->GetNumberOfSplinePoints()) && 
				(MaxThreshIdx && MaxSpline->GetNumberOfSplinePoints()) && Parameters.SweepPath->IsClosedLoop())
		{
			bLastSample = true;
			MinDist = MinLength;
			MaxDist = MaxLength;
		}
		else if (bLastSample)
		{
			break;
		}
	}

	// Append the mesh we triangulated
	TargetMesh->EditMesh([&](FDynamicMesh3& Mesh)
	{
		// SEE: FDynamicMesh.Copy()
		Mesh.EnableMeshComponents((int32)UE::Geometry::EMeshComponents::VertexNormals | 
				(int32)UE::Geometry::EMeshComponents::VertexUVs | 
				(int32)UE::Geometry::EMeshComponents::FaceGroups);
		Mesh.EnableAttributes();

		// See FDynamicMesh.Copy()
		UE::Geometry::FDynamicMeshUVOverlay* UVOverlay = Mesh.Attributes()->PrimaryUV();
		UE::Geometry::FDynamicMeshNormalOverlay* NormalOverlay = Mesh.Attributes()->PrimaryNormals();
		TMap<int32, int32> EdgeVertToVID;
		for (int32 EIdx = 0; EIdx < EdgeVerts.Num(); EIdx += 1)
		{
			const UE::Geometry::FVertexInfo& VertInfo = EdgeVerts[EIdx];
			EdgeVertToVID.Add(EIdx, Mesh.AppendVertex(VertInfo));

			UVOverlay->AppendElement(VertInfo.UV);
			NormalOverlay->AppendElement(VertInfo.Normal);
		}
		
		for (int32 TIdx = 0; TIdx < FinalTriangulation.TriangleIndices.Num(); TIdx += 3)
		{
			UE::Geometry::FIndex3i TriSet = UE::Geometry::FIndex3i(
				EdgeVertToVID[FinalTriangulation.TriangleIndices[TIdx + 0]],
				EdgeVertToVID[FinalTriangulation.TriangleIndices[TIdx + 1]],
				EdgeVertToVID[FinalTriangulation.TriangleIndices[TIdx + 2]]
			);
			int TriID = Mesh.AppendTriangle(TriSet.A, TriSet.B, TriSet.C);

			ensure(UVOverlay->SetTriangle(TriID, TriSet) == UE::Geometry::EMeshResult::Ok);
			ensure(NormalOverlay->SetTriangle(TriID, TriSet) == UE::Geometry::EMeshResult::Ok);
		}
		
		// SEE: ApplyPrimitiveOptionsToMesh()
		if (Parameters.PrimitiveOptions.PolygroupMode == EGeometryScriptPrimitivePolygroupMode::SingleGroup)
		{
			for (int32 tid : Mesh.TriangleIndicesItr())
			{
				Mesh.SetTriangleGroup(tid, 0);
			}
		}
		if (Parameters.PrimitiveOptions.bFlipOrientation)
		{
			Mesh.ReverseOrientation(true);
			if (Mesh.HasAttributes())
			{
				UE::Geometry::FDynamicMeshNormalOverlay* Normals = Mesh.Attributes()->PrimaryNormals();
				for (int elemid : Normals->ElementIndicesItr())
				{
					Normals->SetElement(elemid, -Normals->GetElement(elemid));
				}
			}
		}
	});
	
	MinSpline->ConditionalBeginDestroy();
	MaxSpline->ConditionalBeginDestroy();
}

#if 0
		auto CalcBendVector = [](USplineComponent* Spline, float Dist, float DistDelta) -> FVector
		{
			FVector Points[3] = {
				Spline->GetLocationAtDistanceAlongSpline(Dist - DistDelta, ESplineCoordinateSpace::Local),
				Spline->GetLocationAtDistanceAlongSpline(Dist, ESplineCoordinateSpace::Local),
				Spline->GetLocationAtDistanceAlongSpline(Dist + DistDelta, ESplineCoordinateSpace::Local),
			};
			FVector BA = (Points[0] - Points[1]).GetSafeNormal();
			FVector BC = (Points[2] - Points[1]).GetSafeNormal();
			// NOTE: We don't actually need to convert between radians and degrees, but it is useful for debugging.
			float AngleBA = FMath::RadiansToDegrees(FMath::Atan2(BA.Y, BA.X));
			float AngleBC = FMath::RadiansToDegrees(FMath::Atan2(BC.Y, BC.X));
			float AngleBetween = AngleBC - AngleBA;
			FVector LocalUp = FVector::CrossProduct(BA, BC).GetSafeNormal(SMALL_NUMBER, FVector::UpVector);
			FVector Result = FQuat(LocalUp, FMath::DegreesToRadians(0.5f * AngleBetween)).RotateVector(BA);
			FVector RightVectorForComparison = Spline->GetRightVectorAtDistanceAlongSpline(Dist, ESplineCoordinateSpace::Local);
			float Dots = FVector::DotProduct(RightVectorForComparison, Result);
			//Result = Result * FMath::Sign(Dots);
			if (Dots < 0.6f)
			{
				UE_LOG(LogTemp, Verbose, TEXT("BreakpointSpot"));
			}
			return Result;
		};
#endif

void UCitySplineAlgorithms::FixupLinearSplineEndTangent(USplineComponent* Spline)
{
	// NOTE: This issue appears to be a bug in earlier engine versions.
	if (UCityMiscUtils::CheckUnrealEngineVersion(EEngineVersionCompare::LessThan, FUnrealEngineVersion(5,4,0)))
	{
		/// @FIXME: For some reason the last point is messed up (bad tagent?). Specifically this only happens if the last point is Linear
		if ((Spline->GetNumberOfSplinePoints() > 1) && !Spline->IsClosedLoop() &&
			(Spline->GetSplinePointType(Spline->GetNumberOfSplinePoints() - 1) == ESplinePointType::Linear))
		{
			Spline->SetSplinePointType(Spline->GetNumberOfSplinePoints() - 1, ESplinePointType::Curve);
#if 0
			Spline->SetTangentAtSplinePoint(Spline->GetNumberOfSplinePoints() - 1,
				Spline->GetTangentAtSplinePoint(Spline->GetNumberOfSplinePoints() - 2, ESplineCoordinateSpace::World),
				ESplineCoordinateSpace::World);
#endif
		}
	}
}

void UCitySplineAlgorithms::SpitShineMySplineCurves(
	struct FSplineCurves& SplineCurves, 
	const FSplineSpitShineCleanupParameters& Params)
{
	// It's possible the swept edge is self-intersecting. Try and fix that up.
	USplineComponent* TempSpline = IsValid(Params.ExistingSpline) ? Params.ExistingSpline : NewObject<USplineComponent>();
	TempSpline->SplineCurves = SplineCurves;
	TempSpline->SetClosedLoop(SplineCurves.Position.bIsLooped);
	TempSpline->UpdateSpline();

	if (Params.bAutoCloseLoop && (TempSpline->GetNumberOfSplinePoints() > 1))
	{
		FVector Start = TempSpline->GetLocationAtSplinePoint(0, ESplineCoordinateSpace::Local);
		FVector End = TempSpline->GetLocationAtSplinePoint(TempSpline->GetNumberOfSplinePoints() - 1, ESplineCoordinateSpace::Local);
		// Auto-close loop the spline if it isn't already
		if ((FVector::Dist(Start, End) < 100.0f) && !TempSpline->IsClosedLoop())
		{
			TempSpline->RemoveSplinePoint(TempSpline->GetNumberOfSplinePoints() - 1);
			TempSpline->SetClosedLoop(true);
			SplineCurves = TempSpline->SplineCurves;
		}
	}
	
	// Do any requested general cleanup.
	if (Params.bCleanup)
	{
		FCleanupSplineResult CleanupOutput;
		UCitySplineAlgorithms::CleanupSpline(TempSpline, Params.CleanupParams, CleanupOutput);

		FixupLinearSplineEndTangent(TempSpline);
		SplineCurves = TempSpline->SplineCurves;
	}
	
	// Fix self-intersections, if any.
	if (Params.bRemoveSelfIntersection)
	{
		FSplineCopyOffsetOutput Output;
		Output.bSourceClockwiseWinding = UCitySplineAlgorithms::CalculateSplineWinding(TempSpline, Output.SourceWindingValue);
		UCitySplineAlgorithms::FixupLinearSplineSelfIntersections(TempSpline, Params.IntersectionParams, Output);

		if (Output.bSuccess)
		{
			FixupLinearSplineEndTangent(TempSpline);
			SplineCurves = TempSpline->SplineCurves;
		}
	}
		
	if (!IsValid(Params.ExistingSpline))
	{
		TempSpline->DestroyComponent();
	}
}

void UCitySplineAlgorithms::SpitShineMySpline(class USplineComponent* Spline, const FSpitShineMySplineParams& Params)
{
	FSplineSpitShineCleanupParameters InternalParams;
	InternalParams.bAutoCloseLoop = Params.bAutoCloseLoop;
	InternalParams.bCleanup = Params.bCleanup;
	InternalParams.CleanupParams = Params.CleanupParams;
	InternalParams.ExistingSpline = Spline;
	InternalParams.bRemoveSelfIntersection = Params.bRemoveSelfIntersection;
	InternalParams.IntersectionParams = Params.IntersectionParams;
	SpitShineMySplineCurves(Spline->SplineCurves, InternalParams);
}

void UCitySplineAlgorithms::GetLocalBoundsOfComponent(
	USceneComponent* Component,
	FVector& OutOrigin, 
	FVector& OutExtent, 
	float& OutSphereRadius, 
	FTransform Transform, 
	bool bCached)
{
	if (IsValid(Component))
	{
		FBoxSphereBounds Bounds = bCached ? Component->CalcBounds(Transform) : Component->Bounds.TransformBy(Transform.Inverse());
		OutOrigin = Bounds.GetBox().GetCenter();
		OutExtent = Bounds.GetBox().GetExtent();
		OutSphereRadius = Bounds.GetSphere().W;
	}
	else
	{
		OutOrigin = FVector::ZeroVector;
		OutExtent = FVector::ZeroVector;
		OutSphereRadius = 0.0f;
	}
}

///////////////////////////////////////////////////////////////////////////////////////////////////

void UCitySplineAlgorithms::VisitPointsAlongSpline(
	USplineComponent* Spline,
	float StartingDistance,
	float CutoffDistance,
	const FSplineSamplingParams& Params, 
	TFunction<bool(float)> DistanceCallback)
{
	bool bUserKeepGoing = true;
	float CurrentDistance = StartingDistance;
	float LastSampledDistance = StartingDistance;
	const float SampleSign = FMath::Sign(Params.SamplingDistance);

	if (FMath::Max(FMath::Abs(StartingDistance), FMath::Abs(CutoffDistance)) > 1e9f)
	{
		UE_LOG(LogCityBuild, Error, TEXT("[VisitPointsAlongSpline] Sampling a spline (owner %s) with a huge distance bounds"),
				*UKismetSystemLibrary::GetDisplayName(Spline->GetOwner()));
		return;
	}

	switch (Params.SamplingMode)
	{
		case ESplineSampleMode::Uniform: {
			for (; (SampleSign * CurrentDistance) < (SampleSign * CutoffDistance); CurrentDistance += Params.SamplingDistance)
			{
				bUserKeepGoing = DistanceCallback(CurrentDistance);
				LastSampledDistance = CurrentDistance;
				if (!bUserKeepGoing)
				{
					break;
				}
			}
			break; }
		
		case ESplineSampleMode::CurvatureThreshold: {
			auto CanProceed = [&]() -> bool
			{
				if (SampleSign > 0.0f)
				{
					return CurrentDistance < CutoffDistance;
				}
				else
				{
					return CurrentDistance > CutoffDistance;
				}
			};
			while (CanProceed())
			{
				bUserKeepGoing = DistanceCallback(CurrentDistance);
				if (!bUserKeepGoing)
				{
					break;
				}

				LastSampledDistance = CurrentDistance;
				float TrueCutoff = CutoffDistance;
				if (Params.ForceMaxTravelDistance > 0.0f)
				{
					if (SampleSign > 0.0f)
					{
						TrueCutoff = FMath::Min(LastSampledDistance + Params.ForceMaxTravelDistance, CutoffDistance);
					}
					else
					{
						TrueCutoff = FMath::Max(LastSampledDistance - Params.ForceMaxTravelDistance, CutoffDistance);
					}
				}
				CurrentDistance = FindNextDistanceThatMeetsCurvatureThreshold(Spline, CurrentDistance, 
						Params.SamplingDistance, TrueCutoff, Params);
			}
			break; }
	}

	if (bUserKeepGoing && !FMath::IsNearlyEqual(CurrentDistance, LastSampledDistance, Params.SamplingDistance))
	{
		bUserKeepGoing = DistanceCallback(CutoffDistance);
	} 
}

bool UCitySplineAlgorithms::CalculateSplineWinding(
	USplineComponent* Spline, 
	int32 StartIdx, 
	int32 Len, 
	const TArray<FVector>& AdditionalPoints, 
	float& OutWindingValue)
{
	int32 TotalNumberPoints = Spline->GetNumberOfSplinePoints();
	TArray<FVector> Locations;
	for (int32 Offs = 0; Offs < Len; Offs += 1)
	{
		int32 Idx = (StartIdx + Offs) % TotalNumberPoints;
		Locations.Add(Spline->GetLocationAtSplinePoint(Idx, ESplineCoordinateSpace::Local));
	}
	Locations.Append(AdditionalPoints);

	return CalculateEdgeLoopWinding(Locations, OutWindingValue);
}

bool UCitySplineAlgorithms::CalculateEdgeLoopWinding(const TArray<FVector>& EdgeLoop, float& OutWindingValue)
{
	float Accumulator = 0.0f;
	for (int32 Idx = 0; Idx < EdgeLoop.Num(); Idx += 1)
	{
		FVector P1 = EdgeLoop[(Idx + 0) % EdgeLoop.Num()];
		FVector P2 = EdgeLoop[(Idx + 1) % EdgeLoop.Num()];
		float Value = (P2.X - P1.X) * (P2.Y + P1.Y);
		Accumulator += Value;
	}
	Accumulator *= -1.0f;

	// If Accumulator > 0.0 the curve points are clockwise, otherwise they are counter-clockwise.
	OutWindingValue = Accumulator;
	
	return Accumulator > 0.0f;
}

bool UCitySplineAlgorithms::CalculateSplineWinding(USplineComponent* BorderSpline, float& OutWindingValue)
{
	return CalculateSplineWinding(BorderSpline, 0, BorderSpline->GetNumberOfSplinePoints(), {}, OutWindingValue);
}

void UCitySplineAlgorithms::CopySplineIntoSpline(USplineComponent* DestinationSpline, USplineComponent* SourceSpline, TArray<FVector>* OptionalOutPoints)
{
	const int32 NumSplinePoints = SourceSpline->GetNumberOfSplinePoints();
	int32 LocalSplineIdx = -1;
	for (int32 Idx = 0; Idx < NumSplinePoints; Idx += 1)
	{
		FVector SplineWorldLoc = SourceSpline->GetLocationAtSplinePoint(Idx, ESplineCoordinateSpace::World);
		if (OptionalOutPoints)
		{
			OptionalOutPoints->Add(SourceSpline->GetLocationAtSplinePoint(Idx, ESplineCoordinateSpace::Local));
		}

		LocalSplineIdx += 1;
		DestinationSpline->AddSplinePoint(SplineWorldLoc, ESplineCoordinateSpace::World, /* Update? */ false);
		ESplinePointType::Type PointType = SourceSpline->GetSplinePointType(Idx);
		FVector ArriveTangent = SourceSpline->GetArriveTangentAtSplinePoint(Idx, ESplineCoordinateSpace::World);
		FVector LeaveTangent = SourceSpline->GetLeaveTangentAtSplinePoint(Idx, ESplineCoordinateSpace::World);
		DestinationSpline->SetTangentsAtSplinePoint(LocalSplineIdx, ArriveTangent, LeaveTangent, ESplineCoordinateSpace::World, /* Update? */ false);
		DestinationSpline->SetSplinePointType(LocalSplineIdx, PointType, /* Update? */ false);
	}
	DestinationSpline->SetClosedLoop(SourceSpline->IsClosedLoop());
	DestinationSpline->UpdateSpline();
}

void UCitySplineAlgorithms::GetFlattenedSplineCurve(
	USplineComponent* Spline,
	FSplineCurves& OutFlattened)
{
	OutFlattened = Spline->SplineCurves;
	int32 TotalNumberPoints = Spline->GetNumberOfSplinePoints();
	for (int32 Idx = 0; Idx < TotalNumberPoints; Idx += 1)
	{
		OutFlattened.Position.Points[Idx].OutVal.Z = 0.0f;
	}
}

void UCitySplineAlgorithms::CalculateLinearBendRightVectorAtDistance(
	class USplineComponent* Spline,
	float Distance,
	float SampleDelta,
	float& OutBendAngle,
	FVector& OutLocation,
	FVector& OutDirection,
	ESplineCoordinateSpace::Type CoordinateSpace)
{
	OutBendAngle = 0.0f;
	OutLocation = Spline->GetLocationAtDistanceAlongSpline(Distance, CoordinateSpace);

	// NOTE: Can't make the delta too small or it won't show any differences
	const float Delta = FMath::Min(5.0f, SampleDelta) * 0.2f;
	if (!Spline->IsClosedLoop() && ((Distance <= 0.0f + Delta) || (Distance >= Spline->GetSplineLength() - Delta)))
	{
		float ClampedDistance = FMath::Clamp(Distance, 0.0f, Spline->GetSplineLength());
		OutDirection = Spline->GetRightVectorAtDistanceAlongSpline(ClampedDistance, CoordinateSpace);
	}
	else
	{
		FVector RightBefore = Spline->GetRightVectorAtDistanceAlongSpline(Distance - Delta, CoordinateSpace);
		FVector RightAfter  = Spline->GetRightVectorAtDistanceAlongSpline(Distance + Delta, CoordinateSpace);
		float AngleBetween = FMath::RadiansToDegrees(FMath::Acos(FVector::DotProduct(RightBefore, RightAfter)));
		if (FMath::IsNearlyEqual(FMath::Abs(AngleBetween), 0.0f, 0.001f))
		{
			OutDirection = RightAfter;
		}
		else
		{
			// We always want to rotate using right-handed chirality.
			if (AngleBetween < 0.0f)
			{
				AngleBetween += 360.0f;
			}
			FVector Axis = FVector::CrossProduct(RightBefore, RightAfter).GetSafeNormal();
			OutDirection = RightBefore.RotateAngleAxis(0.5f * AngleBetween, Axis);
			OutBendAngle = AngleBetween;
		}
	}
}

///////////////////////////////////////////////////////////////////////////////////////////////////

void UCitySplineAlgorithms::TriangulateEdgeLoop(
	const TArray<FVector>& EdgeLoop, 
	FEdgeLoopTriangulationResult& OutResult, 
	int32 StartIdx, 
	int32 Length)
{
	using namespace UE::Geometry;
	
	FPolygon2d Polygon;
	FConstrainedDelaunay2d Triangulator;
	FFlatTriangulationMeshGenerator TriangulationMeshGen;
	
	// SEE: UGeometryScriptLibrary_MeshPrimitiveFunctions::AppendTriangulatedPolygon
	{
		for (int32 Idx = StartIdx; Idx < ((Length < 0) ? EdgeLoop.Num() : (StartIdx + Length)); Idx += 1)
		{
			const FVector& Location = EdgeLoop[Idx];
			Polygon.AppendVertex(FVector2D(Location));
		}
		FGeneralPolygon2d GeneralPolygon(Polygon);

		if (/* bAllowSelfIntersections */ true)
		{
			FArrangement2d Arrangement(Polygon.Bounds());
			// Arrangement2d builds a general 2d graph that discards orientation info ...
			Triangulator.FillRule = FConstrainedDelaunay2d::EFillRule::Odd;
			Triangulator.bOrientedEdges = false;
			Triangulator.bOutputCCW = false;
			Triangulator.bSplitBowties = true;
			for (FSegment2d Seg : GeneralPolygon.GetOuter().Segments())
			{
				Arrangement.Insert(Seg);
			}
			Triangulator.Add(Arrangement.Graph);
		}
		else
		{
			Triangulator.Add(GeneralPolygon);
		}

		bool bTriangulationSuccess = Triangulator.Triangulate([&GeneralPolygon](const TArray<FVector2d>& Vertices, FIndex3i Tri)
		{
			/// @TODO: This rejects the triangle if the center is not contained within the polygon... 
			///        we probably want this to be check if other points (weighted to the corners) are also included.
				
			// keep triangles based on the input polygon's winding
			return GeneralPolygon.Contains((Vertices[Tri.A] + Vertices[Tri.B] + Vertices[Tri.C]) / 3.0);
		});

		// Even if bTriangulationSuccess is false, there may still be some triangles, so only fail if the mesh is empty
		if (Triangulator.Triangles.Num() == 0)
		{
			/// @TODO: ERROR
			return;
		}

		TriangulationMeshGen.Vertices2D = Triangulator.Vertices;
		TriangulationMeshGen.Triangles2D = Triangulator.Triangles;
	}

	// SEE: UGeometryScriptLibrary_MeshPrimitiveFunctions::AppendPrimitive
	{
		FMeshShapeGenerator* Generator = &TriangulationMeshGen.Generate();
		OutResult.TriangleIndices.Empty(Generator->TrianglePolygonIDs.Num() * 3);
		int32 NumTriangles = Generator->TrianglePolygonIDs.Num();
		for (int32 TriIdx = 0; TriIdx < NumTriangles; TriIdx += 1)
		{
			FIndex3i VertexIds = Generator->Triangles[TriIdx];
			OutResult.TriangleIndices.Add(StartIdx + VertexIds.A);
			OutResult.TriangleIndices.Add(StartIdx + VertexIds.B);
			OutResult.TriangleIndices.Add(StartIdx + VertexIds.C);
		}
	}
}

///////////////////////////////////////////////////////////////////////////////////////////////////

void UCitySplineAlgorithms::CleanupSpline(
	class USplineComponent* Spline, 
	const FCleanupSplineParams& Params, 
	FCleanupSplineResult& OutResult)
{
	OutResult = FCleanupSplineResult();

	if (!IsValid(Spline))
	{
		/// @TODO: errors
		return;
	}

	int32 OrigPointCount = Spline->GetNumberOfSplinePoints();
	TArray<int32> PointRemap;
	TArray<int32> IdentityMap;
	for (int32 Idx = 0; Idx < Spline->GetNumberOfSplinePoints(); Idx += 1)
	{
		PointRemap.Add(Idx);
	}
	IdentityMap = PointRemap;

	auto IndexWrapped = [&](int32 Idx, bool bReversed = false) -> int32
	{
		int32 Points = Spline->GetNumberOfSplinePoints();
		int32 NewIdx = (Idx + Points) % Points;
		if (bReversed)
		{
			NewIdx = Points - NewIdx - 1;
		}
		return NewIdx;
	};

	if (Params.bCollapseNearbyPoints)
	{
		int32 EndOffset = Spline->IsClosedLoop() ? 1 : -1;
		int32 NumPoints = Spline->GetNumberOfSplinePoints();
		TArray<int32> PointsToRemove;
		for (int32 Idx = 0; (NumPoints >= 2) && (Idx < (NumPoints + EndOffset)); Idx += 1)
		{
			int32 Ai = IndexWrapped(Idx + 0), Bi = IndexWrapped(Idx + 1);
			{
				FVector Locations[2] = {
					Spline->GetLocationAtSplinePoint(Ai, ESplineCoordinateSpace::Local), // A
					Spline->GetLocationAtSplinePoint(Bi, ESplineCoordinateSpace::Local), // B
				};

				FVector AB = (Locations[1] - Locations[0]);
				if (AB.SquaredLength() <= (Params.CollapseRadius * Params.CollapseRadius))
				{
					PointsToRemove.Add(Bi);
				}
			}
		}

		// Remove points in reverse
		if (Spline->IsClosedLoop())
		{
			PointsToRemove.Sort(); // Do this for when we have a closed loop
		}
		for (int32 Idx = PointsToRemove.Num() - 1; Idx >= 0; Idx -= 1)
		{
			PointRemap.RemoveAt(PointsToRemove[Idx]);
			Spline->RemoveSplinePoint(PointsToRemove[Idx], false);
		}

		if (PointsToRemove.Num() > 0)
		{
			Spline->UpdateSpline();
		}
	}

	if (Params.bRemoveRedundantLinearPoints)
	{
		int32 EndOffset = Spline->IsClosedLoop() ? 1 : -2;
		int32 NumPoints = Spline->GetNumberOfSplinePoints();
		TArray<int32> PointsToRemove;
		for (int32 Idx = 0; (NumPoints >= 3) && (Idx < (NumPoints + EndOffset)); Idx += 1)
		{
			int32 Ai = IndexWrapped(Idx + 0), Bi = IndexWrapped(Idx + 1), Ci = IndexWrapped(Idx + 2);
			if ((Spline->GetSplinePointType(Ai) == Spline->GetSplinePointType(Bi)) &&
				(Spline->GetSplinePointType(Bi) == Spline->GetSplinePointType(Ci)) &&
				(Spline->GetSplinePointType(Ai) == ESplinePointType::Linear))
			{
				FVector Locations[3] = {
					Spline->GetLocationAtSplinePoint(Ai, ESplineCoordinateSpace::Local), // A
					Spline->GetLocationAtSplinePoint(Bi, ESplineCoordinateSpace::Local), // B
					Spline->GetLocationAtSplinePoint(Ci, ESplineCoordinateSpace::Local), // C
				};

				FVector AB = (Locations[1] - Locations[0]).GetSafeNormal();
				FVector BC = (Locations[2] - Locations[1]).GetSafeNormal();
				float AngleBetween = FMath::RadiansToDegrees(FMath::Acos(FVector::DotProduct(AB, BC)));
				if (FMath::Abs(AngleBetween) <= Params.LinearPointDeflectionThreshold)
				{
					PointsToRemove.AddUnique(Bi);
				}
			}
		}

		// Remove points in reverse
		if (Spline->IsClosedLoop())
		{
			PointsToRemove.Sort(); // Do this for when we have a closed loop
		}
		for (int32 Idx = PointsToRemove.Num() - 1; Idx >= 0; Idx -= 1)
		{
			PointRemap.RemoveAt(PointsToRemove[Idx]);
			Spline->RemoveSplinePoint(PointsToRemove[Idx], false);
		}

		if (PointsToRemove.Num() > 0)
		{
			Spline->UpdateSpline();
		}
	}

	if (Params.bRemoveMultipointCorners)
	{
		int32 EndOffset = Spline->IsClosedLoop() ? 2 : -3;
		for (int32 Idx = 0; (Spline->GetNumberOfSplinePoints() >= 4) && (Idx < Spline->GetNumberOfSplinePoints() + EndOffset); Idx += 1)
		{
			int32 Ai = IndexWrapped(Idx + 0), Bi = IndexWrapped(Idx + 1), Ci = IndexWrapped(Idx + 2), Di = IndexWrapped(Idx + 3);
			if ((Spline->GetSplinePointType(Ai) == Spline->GetSplinePointType(Bi)) &&
				(Spline->GetSplinePointType(Bi) == Spline->GetSplinePointType(Ci)) &&
				(Spline->GetSplinePointType(Ci) == Spline->GetSplinePointType(Di)) &&
				(Spline->GetSplinePointType(Ai) == ESplinePointType::Linear))
			{
				TArray<FVector> Locations = {
					Spline->GetLocationAtSplinePoint(Ai, ESplineCoordinateSpace::Local), // A
					Spline->GetLocationAtSplinePoint(Bi, ESplineCoordinateSpace::Local), // B
					Spline->GetLocationAtSplinePoint(Ci, ESplineCoordinateSpace::Local), // C
					Spline->GetLocationAtSplinePoint(Di, ESplineCoordinateSpace::Local), // D
				};

				float Distance = (Locations[2] - Locations[1]).Length();
				if (Distance <= Params.MultipointCornerRadius)
				{
#if 1
					// Simply average the points together.
					FVector NewCorner = 0.5f * (Locations[2] + Locations[1]);
					Spline->SetLocationAtSplinePoint(Ci, NewCorner, ESplineCoordinateSpace::Local);
					Spline->RemoveSplinePoint(Bi);
					PointRemap.RemoveAt(Bi);
					Idx -= 1;
#else
					// For geometric thinking, see: https://www.notion.so/CitySplineAlgorithms-CleanupSpline-Multi-point-corners-e374a6cfd4a442ca9a0067cadedd301e?pvs=4
					FVector BA = (Locations[0] - Locations[1]).GetSafeNormal();
					FVector CD = (Locations[3] - Locations[2]).GetSafeNormal();
					float AngleBetween = FMath::Acos(FVector::DotProduct(BA, CD));
					// If the angle is nearly zero, then the point we might place could go really far out in the distance (avoid that!).
					if (FMath::Abs(AngleBetween) > 0.001f)
					{
						float Extension = (0.5f * Distance) / FMath::Sin(AngleBetween / 2.0f);
						FVector NewCorner = Locations[2] - CD * Extension; // Move C to the new spot.
						FVector NewCorner = 0.5f * (Locations[2] + Locations[1]);
						Spline->SetLocationAtSplinePoint(Ci, NewCorner, ESplineCoordinateSpace::Local);
						Spline->RemoveSplinePoint(Bi);
						PointRemap.RemoveAt(Bi);
						Idx -= 1;
					}
#endif
				}
			}
		}
	}

	if (Params.bRemoveQuickReversals)
	{
		for (int32 IterIdx = 0; IterIdx < 2; IterIdx += 1)
		{
			int32 EndOffset = Spline->IsClosedLoop() ? 1 : -2;
			int32 NumPoints = Spline->GetNumberOfSplinePoints();
			TArray<int32> PointsToRemove;
			bool bReversed = IterIdx != 0;

			for (int32 Idx = 0; (NumPoints >= 3) && (Idx < (NumPoints + EndOffset)); Idx += 1)
			{
				int32 Ai = IndexWrapped(Idx + 0, bReversed), Bi = IndexWrapped(Idx + 1, bReversed), Ci = IndexWrapped(Idx + 2, bReversed);
				{
					FVector Locations[3] = {
						Spline->GetLocationAtSplinePoint(Ai, ESplineCoordinateSpace::Local), // A
						Spline->GetLocationAtSplinePoint(Bi, ESplineCoordinateSpace::Local), // B
						Spline->GetLocationAtSplinePoint(Ci, ESplineCoordinateSpace::Local), // C
					};

					FVector AB = (Locations[1] - Locations[0]);
					FVector BC = (Locations[2] - Locations[1]);
					bool bABisSmall = (AB.SquaredLength() <= (Params.QuickReversalDistanceThreshold * Params.QuickReversalDistanceThreshold));
					bool bBCisSmall = (BC.SquaredLength() <= (Params.QuickReversalDistanceThreshold * Params.QuickReversalDistanceThreshold));
					if ((bABisSmall || bBCisSmall) && (bABisSmall != bBCisSmall) && FMath::Sign(FVector::DotProduct(AB.GetSafeNormal(), BC.GetSafeNormal())) < 0.0f)
					{
						PointsToRemove.AddUnique(bABisSmall ? Bi : Ci);
					}
				}
			}

			// Remove points in reverse
			if (Spline->IsClosedLoop())
			{
				PointsToRemove.Sort(); // Do this for when we have a closed loop
			}
			for (int32 Idx = PointsToRemove.Num() - 1; Idx >= 0; Idx -= 1)
			{
				PointRemap.RemoveAt(PointsToRemove[Idx]);
				Spline->RemoveSplinePoint(PointsToRemove[Idx], false);
			}

			if (PointsToRemove.Num() > 0)
			{
				Spline->UpdateSpline();
			}
		}
	}

	for (int32 Idx : IdentityMap)
	{
		if (!PointRemap.Contains(Idx))
		{
			OutResult.RemovedPoints.Add(Idx);
		}
	}
}

///////////////////////////////////////////////////////////////////////////////////////////////////

void UCitySplineAlgorithms::RebuildSpline(class USplineComponent* Spline)
{
	const int32 NumSplinePoints = Spline->GetNumberOfSplinePoints();
	struct FLocalPointSet {
		FVector WorldLoc {FVector::ZeroVector};
		ESplinePointType::Type PointType {ESplinePointType::Linear};
		FVector ArriveTangent {FVector::ZeroVector};
		FVector LeaveTangent {FVector::ZeroVector};
	};
	
	TArray<FLocalPointSet> PointData;
	for (int32 Idx = 0; Idx < NumSplinePoints; Idx += 1)
	{
		FLocalPointSet& Data = PointData.AddDefaulted_GetRef();
		Data.WorldLoc = Spline->GetLocationAtSplinePoint(Idx, ESplineCoordinateSpace::World);
		Data.PointType = Spline->GetSplinePointType(Idx);
		Data.ArriveTangent = Spline->GetArriveTangentAtSplinePoint(Idx, ESplineCoordinateSpace::World);
		Data.LeaveTangent = Spline->GetLeaveTangentAtSplinePoint(Idx, ESplineCoordinateSpace::World);
	}

	Spline->SplineCurves.Position.Points.Reset(NumSplinePoints);
	Spline->SplineCurves.Rotation.Points.Reset(NumSplinePoints);
	Spline->SplineCurves.Scale.Points.Reset(NumSplinePoints);
	
	for (int32 Idx = 0; Idx < NumSplinePoints; Idx += 1)
	{
		const FLocalPointSet& Data = PointData[Idx];
		Spline->AddSplinePoint(Data.WorldLoc, ESplineCoordinateSpace::World, /* Update? */ false);
		Spline->SetTangentsAtSplinePoint(Idx, Data.ArriveTangent, Data.LeaveTangent, ESplineCoordinateSpace::World, /* Update? */ false);
		Spline->SetSplinePointType(Idx, Data.PointType, /* Update? */ false);
	}

	Spline->UpdateSpline();
}

void UCitySplineAlgorithms::SampleSplineToTransforms(class USplineComponent* Spline, FSplineSamplingParams SweepPathSampleParams, TArray<FTransform>& OutTransforms)
{
	OutTransforms.Empty();
	const float SweepPathLength =  Spline->GetSplineLength();
	VisitPointsAlongSpline(Spline, 
			(SweepPathSampleParams.StartDistance >= 0.0f) ? SweepPathSampleParams.StartDistance : 0.0f, 
			(SweepPathSampleParams.EndDistance >= 0.0f) ? SweepPathSampleParams.EndDistance : SweepPathLength, 
			SweepPathSampleParams, [&](float CurrentDistance)
	{
		OutTransforms.Add(Spline->GetTransformAtDistanceAlongSpline(CurrentDistance, ESplineCoordinateSpace::Local));
		return true;
	});
}

float UCitySplineAlgorithms::ComputeSplineWrappedDistance(class USplineComponent* Spline, float Distance)
{
	float WrappedDistance = Distance;
	if (IsValid(Spline))
	{
		const float SplineLen = Spline->GetSplineLength();
		if (Spline->IsClosedLoop())
		{
			WrappedDistance = (Distance < 0.0f) ? 
					(SplineLen - FMath::Fmod(-Distance, SplineLen)) : 
					FMath::Fmod(Distance, SplineLen);
		}
		else
		{
			WrappedDistance = FMath::Clamp(Distance, 0.0f, SplineLen);
		}
	}
	return WrappedDistance;
}

///////////////////////////////////////////////////////////////////////////////////////////////////

void UCitySplineAlgorithms::SplineCurves_AddPoint(struct FSplineCurves& SplineCurves, const FVector& Position, const FQuat& Rotation, const FVector& Scale, bool bLinear)
{
	const float InKey = SplineCurves.Position.Points.Num() ? SplineCurves.Position.Points.Last().InVal + 1.0f : 0.0f;
	SplineCurves.Position.Points.Emplace(InKey, Position, FVector::ZeroVector, FVector::ZeroVector, bLinear ? CIM_Linear : CIM_CurveAuto);
	SplineCurves.Rotation.Points.Emplace(InKey, Rotation, FQuat::Identity, FQuat::Identity, bLinear ? CIM_Linear : CIM_CurveAuto);
	SplineCurves.Scale.Points.Emplace(InKey, Scale, FVector::ZeroVector, FVector::ZeroVector, bLinear ? CIM_Linear : CIM_CurveAuto);
}

void UCitySplineAlgorithms::SetSplineCurvesOnComponent(class USplineComponent* Spline, const struct FSplineCurves& SplineCurves)
{
	Spline->SplineCurves = SplineCurves;
	SplineCurves_Sanitize(Spline->SplineCurves);
	Spline->SetClosedLoop(SplineCurves.Position.bIsLooped);
	FixupLinearSplineEndTangent(Spline);
}

void UCitySplineAlgorithms::SplineCurves_Sanitize(struct FSplineCurves& SplineCurves)
{
	if ((SplineCurves.Position.Points.Num() != SplineCurves.Rotation.Points.Num()) || (SplineCurves.Position.Points.Num() != SplineCurves.Scale.Points.Num()))
	{
		// Fix up rotations
		while (SplineCurves.Rotation.Points.Num() < SplineCurves.Position.Points.Num())
		{
			SplineCurves.Rotation.AddPoint(SplineCurves.Position.Points[SplineCurves.Rotation.Points.Num()].InVal, FQuat::Identity);
		}
		while (SplineCurves.Rotation.Points.Num() > SplineCurves.Position.Points.Num())
		{
			SplineCurves.Rotation.Points.RemoveAt(SplineCurves.Rotation.Points.Num() - 1);
		}

		// Fix up scales
		while (SplineCurves.Scale.Points.Num() < SplineCurves.Position.Points.Num())
		{
			SplineCurves.Scale.AddPoint(SplineCurves.Position.Points[SplineCurves.Scale.Points.Num()].InVal, FVector(1));
		}
		while (SplineCurves.Scale.Points.Num() > SplineCurves.Position.Points.Num())
		{
			SplineCurves.Scale.Points.RemoveAt(SplineCurves.Scale.Points.Num() - 1);
		}
	}
}

void UCitySplineAlgorithms::SanitizeSplineComponent(USplineComponent* Spline, bool bUpdate)
{
	if (IsValid(Spline))
	{
		SplineCurves_Sanitize(Spline->SplineCurves);
		if (bUpdate)
		{
			Spline->UpdateSpline();
		}
	}
}

void UCitySplineAlgorithms::ReverseSplineCurves(struct FSplineCurves& SplineCurves)
{
	SplineCurves_Sanitize(SplineCurves);

	TArray<float> InVals;
	InVals.Reserve(SplineCurves.Position.Points.Num());
	for (const auto& InterpPoint : SplineCurves.Position.Points)
	{
		InVals.Add(InterpPoint.InVal);
	}
	Algo::Reverse(SplineCurves.Position.Points);
	Algo::Reverse(SplineCurves.Rotation.Points);
	Algo::Reverse(SplineCurves.Scale.Points);

	for (int32 Idx = 0; Idx < InVals.Num(); Idx += 1)
	{
		SplineCurves.Position.Points[Idx].InVal = InVals[Idx];
		SplineCurves.Rotation.Points[Idx].InVal = InVals[Idx];
		SplineCurves.Scale.Points[Idx].InVal = InVals[Idx];
		/// @TODO: Do we need to reverse tangents or rotations?
	}
}

///////////////////////////////////////////////////////////////////////////////////////////////////