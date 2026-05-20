#include "AddLaneRoad.h"
#include "Kismet/KismetMathLibrary.h"

UAddLaneRoad::UAddLaneRoad()
{
    PrimaryComponentTick.bCanEverTick = false;
    LaneMeshComponent = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("LaneMeshComponent"));
    LaneWidth = 100.0f;
    bIsLanePaintingMode = false; // Lane painting mode is initially disabled
}

void UAddLaneRoad::BeginPlay()
{
    Super::BeginPlay();

    if (GetOwner())
    {
        LaneMeshComponent->SetupAttachment(GetOwner()->GetRootComponent());
    }

    LaneWidth = 100.0f; // Default value for LaneWidth
}

void UAddLaneRoad::SetLaneStaticMesh(UStaticMesh* NewMesh)
{
    LaneStaticMesh = NewMesh;
    if (LaneMeshComponent)
    {
        LaneMeshComponent->SetStaticMesh(LaneStaticMesh);
    }
}

void UAddLaneRoad::GenerateLane(USplineComponent* Spline, float InLaneWidth)
{
    if (!Spline || !LaneStaticMesh || InLaneWidth <= 0.0f)
    {
        UE_LOG(LogTemp, Warning, TEXT("UAddLaneRoad::GenerateLane - Invalid parameters."));
        return;
    }

    LaneMeshComponent->ClearInstances();

    const int32 NumPoints = Spline->GetNumberOfSplinePoints();
    for (int32 i = 0; i < NumPoints - 1; ++i)
    {
        const FVector StartPoint = Spline->GetLocationAtSplinePoint(i, ESplineCoordinateSpace::World);
        const FVector EndPoint = Spline->GetLocationAtSplinePoint(i + 1, ESplineCoordinateSpace::World);
        const FVector Segment = EndPoint - StartPoint;
        const FVector SegmentCenter = (StartPoint + EndPoint) / 2.0f;
        const float SegmentLength = Segment.Size();

        FRotator Rotation = UKismetMathLibrary::MakeRotFromX(Segment);
        FTransform InstanceTransform(Rotation, SegmentCenter);

        FVector Scale(SegmentLength / LaneStaticMesh->GetBoundingBox().GetSize().X, InLaneWidth / LaneStaticMesh->GetBoundingBox().GetSize().Y, 1.0f);
        InstanceTransform.SetScale3D(Scale);

        LaneMeshComponent->AddInstance(InstanceTransform);
    }
}

void UAddLaneRoad::AddLaneAtPosition(const FVector& WorldPosition)
{
    if (!ControlledSpline)
    {
        UE_LOG(LogTemp, Warning, TEXT("UAddLaneRoad::AddLaneAtPosition - ControlledSpline is null."));
        return;
    }

    CreateNewSplineSegmentAt(WorldPosition);
}

void UAddLaneRoad::CreateNewSplineSegmentAt(const FVector& WorldPosition)
{
    // Check for a valid spline
    if (!ControlledSpline)
    {
        UE_LOG(LogTemp, Warning, TEXT("UAddLaneRoad::CreateNewSplineSegmentAt - ControlledSpline is null."));
        return;
    }

    ControlledSpline->AddSplinePoint(WorldPosition, ESplineCoordinateSpace::World, true);

    // Recalculate tangents to maintain smooth spline transitions
    ControlledSpline->SetTangentAtSplinePoint(ControlledSpline->GetNumberOfSplinePoints() - 1, FVector::ZeroVector, ESplineCoordinateSpace::World, true);
    ControlledSpline->UpdateSpline();

    // Optionally, regenerate the entire lane geometry to reflect the new spline layout if in Lane painting mode
    if (bIsLanePaintingMode)
    {
        GenerateLane(ControlledSpline, LaneWidth);
    }
}

void UAddLaneRoad::ToggleLanePaintingMode(bool bEnable)
{
    bIsLanePaintingMode = bEnable;
}

void UAddLaneRoad::StartAddingLane(USplineComponent* TargetSpline)
{
    ControlledSpline = TargetSpline;
    TempLanePoints.Empty();
}

void UAddLaneRoad::UpdateTemporaryLane(const FVector& NewPoint)
{
    if (ControlledSpline)
    {
        ControlledSpline->AddSplinePoint(NewPoint, ESplineCoordinateSpace::World, true);
        ControlledSpline->UpdateSpline();
    }
}

void UAddLaneRoad::FinalizeLane()
{
    if (ControlledSpline && TempLanePoints.Num() > 0)
    {
        for (const FVector& Point : TempLanePoints)
        {
            ControlledSpline->AddSplinePoint(Point, ESplineCoordinateSpace::World, true);
        }
        ControlledSpline->UpdateSpline();

        if (bIsLanePaintingMode)
        {
            GenerateLane(ControlledSpline, LaneWidth);
        }

        TempLanePoints.Empty();
    }
}

