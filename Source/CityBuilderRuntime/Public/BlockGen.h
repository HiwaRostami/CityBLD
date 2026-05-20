// Copyright WorldBLD LLC. All rights reserved. 

#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"

#include "RoadTypes.h"
#include "CitySplineAlgorithms.h"
#include "ICityKitElementInterface.h"

#include "BlockGen.generated.h"

///////////////////////////////////////////////////////////////////////////////////////////////////

UENUM(BlueprintType)
enum class EBlockShapeGenerationMode : uint8
{
	Flat = 0,
	AlongSpline,
	SnapToGround,
};

USTRUCT(BlueprintType)
struct FBlockShapeMeshGenerationParams
{
	GENERATED_BODY()

	// How we generate the BlockShape's mesh.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Blocks")
	EBlockShapeGenerationMode GenerationMode {EBlockShapeGenerationMode::Flat};

	// Z Offset applied to every generated vertex.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Blocks")
	float HeightOffset {10.0f};

	// How we sample the BorderSpline for mesh generation.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Blocks")
	FSplineSamplingParams SplineSampleSettings;

	// When using EBlockShapeGenerationMode::SnapToGround, how far should we trace up and down?
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Blocks")
	float GroundSnapTraceHeight {50000.0f};
};

USTRUCT(BlueprintType)
struct FBlockShapeFormationParams
{
	GENERATED_BODY()

	// Max distance to consider when stitching an edge into the loop. If this distance isn't met
	// the edge is thrown out. <0 means we accept all edges.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Blocks")
	float MaxEdgeStitchDistance {-1.0};

	// How we sample the road splines for generating best-fit lines.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Blocks")
	FSplineSamplingParams SplineSampleSettings;

	// The minimum distance between placed points (outside of corners) before we consider placing it.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Blocks")
	float NewPointDistanceThreshold {1000.0f};

	// How "long" a spline must be in order for us to even sample it.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Blocks")
	float SplineDistanceSampleThreshold {10.0f};

	// How we should cleanup the spline.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Blocks")
	FCleanupSplineParams CleanupSettings;
};

USTRUCT(BlueprintType)
struct FBlockGenResult
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category = "Blocks")
	bool bSuccess {false};

	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category = "Blocks")
	TArray<FString> Errors;

	// The points of the spline that was generated in local space for the generated actor.
	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category = "Blocks")
	TArray<FVector> ShapePoints;

	// Points that exist "at" the intersections
	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category = "Blocks")
	TArray<FVector> IntersectionPoints;

	// The actor spawned as a result of the operation.
	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category = "Blocks")
	AActor* SpawnedActor {nullptr};

	// The sorted, end-to-end connect set of edges.
	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category = "Blocks")
	TArray<FCityKitElementEdge> ProcessedEdgeLoop;

	// The final computed edge loop.
	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category = "Blocks")
	FCityKitElementEdge FinalPerimeter;
};

///////////////////////////////////////////////////////////////////////////////////////////////////

// The library of functions used to generate Blocks and Lots within Blocks.
UCLASS(meta=(BlueprintThreadSafe))
class UBlockGenFunctionLibrary : public UBlueprintFunctionLibrary
{
    GENERATED_UCLASS_BODY()
public:

	///////////////////////////////////////////////////////////////////////////////////////////////
	//  Blocks

	// Given a BlockShape actor (implements IBlockShapeInterface) regenerate its dynamic mesh.
	UFUNCTION(BlueprintCallable, Category = "CityBuilder|BlockGen")
	static void RegenerateBlockShapeMesh(AActor* BlockShapeActor, const FBlockShapeMeshGenerationParams& Params, FBlockGenResult& OutResult);

	// Tries to take a road loop and create a new BlockShape from it.
	UFUNCTION(BlueprintCallable, Category = "CityBuilder|BlockGen")
	static void TryGenerateBlockShapesAlongRoadLoop(const FBlockShapeFormationParams& Params, class URoadNetworkSubsystem* RoadNetwork, const FClosedRoadLoop& RoadLoop, FBlockGenResult& OutResult);

	// Takes a series of edges and converts them into a new BlockShape from it.
	UFUNCTION(BlueprintCallable, Category = "CityBuilder|BlockGen")
	static void GenerateBlockShapeFromEdges(const FBlockShapeFormationParams& Params, class URoadNetworkSubsystem* RoadNetwork, const TArray<struct FCityKitElementEdge>& Edges, FBlockGenResult& OutResult);


	// Takes a series of edges and adapts the given Shape actor to fit them.
	UFUNCTION(BlueprintCallable, Category = "CityBuilder|BlockGen")
	static void AdaptShapeToEdges(const FBlockShapeFormationParams& Params, class URoadNetworkSubsystem* RoadNetwork, AActor* TargetShapeActor, const TArray<struct FCityKitElementEdge>& Edges, FBlockGenResult& OutResult);

	
	// Helper function used by TryGenerateBlockShapesAlongRoadLoop() to actually do the work of filling in the block shape spline.
	static void CreateSplineAlongRoads(const FBlockShapeFormationParams& Params, AActor* BlockShapeActor, const FClosedRoadLoop& RoadLoop, FBlockGenResult& OutResults);
};
