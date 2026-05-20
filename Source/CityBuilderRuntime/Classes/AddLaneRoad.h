// Copyright 2023 WorldBLD. All rights reserved.

#pragma once

#include "CoreMinimal.h"
#include "Engine/StaticMesh.h"
#include "Components/ActorComponent.h"
#include "Components/SplineComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "AddLaneRoad.generated.h"

// Enum to switch between road and lane painting modes
UENUM(BlueprintType)
enum class ELaneRoadSwitcher : uint8
{
    Road UMETA(DisplayName = "Road"),
    Lane UMETA(DisplayName = "Lane")
};

UCLASS(ClassGroup = (Custom), meta = (BlueprintSpawnableComponent))
class CITYBUILDERRUNTIME_API UAddLaneRoad : public UActorComponent
{
    GENERATED_BODY()

public:
    UAddLaneRoad();

    // Set the static mesh for lane painting
    UFUNCTION(BlueprintCallable, Category = "Lane")
        void SetLaneStaticMesh(UStaticMesh* NewMesh);

    // Generate lane along a spline
    UFUNCTION(BlueprintCallable, Category = "Lane")
        void GenerateLane(USplineComponent* Spline, float InLaneWidth);

    // Add a lane point at a specific world position
    UFUNCTION(BlueprintCallable, Category = "Lane")
        void AddLaneAtPosition(const FVector& WorldPosition);

    // Start the process of adding a lane
    UFUNCTION(BlueprintCallable, Category = "Lane")
        void StartAddingLane(USplineComponent* TargetSpline);

    // Update a temporary lane point
    UFUNCTION(BlueprintCallable, Category = "Lane")
        void UpdateTemporaryLane(const FVector& NewPoint);

    // Finalize the lane and update geometry
    UFUNCTION(BlueprintCallable, Category = "Lane")
        void FinalizeLane();

    // Toggle lane painting mode
    UFUNCTION(BlueprintCallable, Category = "Lane")
        void ToggleLanePaintingMode(bool bEnable);

protected:
    virtual void BeginPlay() override;

private:
    UInstancedStaticMeshComponent* LaneMeshComponent;
    UStaticMesh* LaneStaticMesh;
    USplineComponent* ControlledSpline;
    TArray<FVector> TempLanePoints;
    float LaneWidth;
    bool bIsLanePaintingMode;

    void CreateNewSplineSegmentAt(const FVector& WorldPosition);
};
