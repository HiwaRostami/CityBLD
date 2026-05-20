// Copyright WorldBLD LLC. All rights reserved.

#include "Road.h"
#include "UDynamicMesh.h"
#include "ICityKitElementInterface.h"

#include "UObject/ConstructorHelpers.h"
#include "GeometryScript/MeshDecompositionFunctions.h"
#include "GeometryScript/MeshBasicEditFunctions.h"
#include "GeometryScript/ListUtilityFunctions.h"
#include "GeometryScript/MeshDecompositionFunctions.h"
#include "GeometryScript/MeshTransformFunctions.h"
#include "GeometryScript/MeshBasicEditFunctions.h"
#include "GeometryScript/MeshPrimitiveFunctions.h"
#include "GeometryScript/MeshMaterialFunctions.h"
#include "GeometryScript/MeshModelingFunctions.h"
#include "GeometryScript/MeshSelectionFunctions.h"
#include "GeometryScript/MeshNormalsFunctions.h"
#include "GeometryScript/MeshUVFunctions.h"
#include "GeometryScript/MeshPolygroupFunctions.h"
#include "GeometryScript/MeshSimplifyFunctions.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Kismet/KismetMathLibrary.h"
#include "Math/UnrealMathUtility.h"
#include "DrawDebugHelpers.h"
#include "Algo/Reverse.h"
#include "Engine/World.h"
#include "Materials/MaterialInterface.h"

#include "Engine/Engine.h"
#include "UObject/SoftObjectPtr.h"

#if WITH_EDITOR
#include "Editor.h"
#include "SplineComponentVisualizer.h"
# include "Editor/UnrealEdEngine.h"
#include "UnrealEdGlobals.h"
#include "Subsystems/EditorActorSubsystem.h"
#include "Subsystems/UnrealEditorSubsystem.h"
#include "CityKitElementUtils.h"
#endif

#include "RoadLogging.h"
#include "RoadUtilityLibrary.h"
#include "RoadNetwork.h"
#include "RoadControlSplineComponent.h"
#include "CityKitElementComponent.h"
#include "CitySplineAlgorithms.h"
#include "RoadModule.h"
#include "PrimitiveDrawWrapper.h"
#include "CityMiscUtils.h"

#define SWS ESplineCoordinateSpace::World
#define SLS ESplineCoordinateSpace::Local

#define MAX_SPLINE_SAMPLES 1e6

///////////////////////////////////////////////////////////////////////////////////////////////////

UE_DEFINE_GAMEPLAY_TAG(Tag_CityBLD_Detail_Edge_Road, TEXT("CityBLD.Detail.Edge.Road"));
UE_DEFINE_GAMEPLAY_TAG(Tag_CityBLD_Detail_Point_Road, TEXT("CityBLD.Detail.Point.Road"));
UE_DEFINE_GAMEPLAY_TAG(Tag_CityBLD_Detail_Point_Road_Conn, TEXT("CityBLD.Detail.Point.Road.Conn"));

TAutoConsoleVariable<bool> CVar_CityBld_RoadSystem_DebugDraw(
	TEXT("CityBld.RoadSystem.DebugDraw"),
	false,
	TEXT("Used for debugging the Road System visually"),
	ECVF_SetByConsole);

TAutoConsoleVariable<bool> CVar_CityBld_RoadSystem_DebugDrawDev(
	TEXT("CityBld.RoadSystem.DebugDrawDev"),
	false,
	TEXT("Used for debugging the Road System visually internal developer mode)"),
	ECVF_SetByConsole);

TAutoConsoleVariable<bool> CVar_CityBld_RoadSystem_SelectablePrimarySpline(
	TEXT("CityBld.RoadSystem.SelectablePrimarySpline"),
	false,
	TEXT("Used for debugging the Road System visually"),
	ECVF_SetByConsole);

///////////////////////////////////////////////////////////////////////////////////////////////////

ARoad::ARoad(const FObjectInitializer& ObjectInitializer) : Super(ObjectInitializer)
{
    // NOTE: The spline is defined in BP

    if (!ControlSpline)
    {
        ControlSpline = CreateDefaultSubobject<URoadControlSplineComponent>(TEXT("ControlSpline"));
        ControlSpline->SetupAttachment(RootComponent);
        ControlSpline->bEditableWhenInherited = true;
    }

    Element = CreateDefaultSubobject<UCityKitElementComponent>(TEXT("Element"));
    Element->bUseOwningActorTraits = false;
    Element->ElementProperties.bValidElement = true;
    Element->ElementProperties.bIsRoad = true;
    /// @TODO: Add delegates for OnUpdateRebuild and OnDemolished

}

void ARoad::FindDirectionsToNeibghourPoints(const USplineComponent& Spline, int32 Index, FVector& VIn, FVector& VOut, bool bNormalize)
{
    int NumSplinePoints = Spline.GetNumberOfSplinePoints();
    FVector Point = Spline.GetLocationAtSplinePoint(Index, SWS);
    VIn = VOut = FVector::ZeroVector;

    if (Index < NumSplinePoints - 1 || Spline.IsClosedLoop())
    {
        VOut = Spline.GetLocationAtSplinePoint((Index + 1) % NumSplinePoints, SWS) - Point;
    }
    if (Index > 0 || Spline.IsClosedLoop())
    {
        VIn = Point - Spline.GetLocationAtSplinePoint((Index - 1 + NumSplinePoints) % NumSplinePoints, SWS);
    }
    if (VIn.IsZero())
    {
        VIn = VOut;
    }
    if (VOut.IsZero())
    {
        VOut = VIn;
    }

    if (bNormalize)
    {
        VIn.Normalize();
        VOut.Normalize();
    }
    VIn *= -1;
}

void GetCircleTangentPointFromPoint(const FVector& Point, const FVector& Circle, float Radius, FVector& OutPoint)
{
    FVector DC = Point - Circle;
    float SinA = Radius / DC.Length();
    float CosA = FMath::Sqrt(1 - SinA * SinA);
    float X = -SinA * DC.X * SinA + SinA * DC.Y * CosA;
    float Y = -SinA * DC.X * CosA - SinA * DC.Y * SinA;
    OutPoint = FVector(X, Y, 0);
};

void ARoad::RebuildPrimarySpline(USplineComponent* Spline, float OffsetRadius)
{
    if (!bLockPrimarySpline || !Spline)
    {
        return;
    }
    bool bClosedLoop = ControlSpline->IsClosedLoop();

    Spline->ClearSplinePoints(false);
    PrimarySplineTurnSegments.Empty();
    Spline->SetClosedLoop(bClosedLoop, false);

    FVector2D& TurnLim = ControlSpline->TurnRadiusLimit;
    int NumSplinePoints = 0;
    int NumControlSplinePoints = ControlSpline->GetNumberOfSplinePoints();
    float ControlSplineLen = ControlSpline->GetSplineLength();
    TArray<FRoadControlSplinePointData>& ControlData = ControlSpline->CustomMetadata->PerPointControlData;
    
    enum class EConnType : uint8
    {
        None = 0,
        Intersection = 1,
        SnapPoint = 2,
    };
    
    EConnType ConnectionType[] = {EConnType::None, EConnType::None};    
    FCityKitElementPoint SnapPoints[2] = {};    
    FlushSnapPointStates();
    for (int i = 0; i < ConnectedNodes.Num(); i++)
    {
        if (i > 1) 
            break;

        AActor* Node = ConnectedNodes[i].Node;
        if (IsValid(Node))
        {
            int RoadEnd = ConnectedNodes[i].Point.IsEqual("End") ? 1 : 0;

            if (UKismetSystemLibrary::DoesImplementInterface(Node, URoadNodeInterface::StaticClass()))
            {
                ConnectionType[RoadEnd] = bSnapPointsSet[RoadEnd] ? EConnType::Intersection : EConnType::None;
            }
            else if (UCityKitElementComponent* ElementComp = Node->FindComponentByClass<UCityKitElementComponent>())
            {
                TArray<FCityKitElementPoint> ElementPoints;
                UCityKitElementUtils::CityKitElement_GetPoints(Node, FElementFilterSpec(), ElementPoints);
                for (FCityKitElementPoint& P : ElementPoints)
                {
                    if (P.Id == ConnectedNodes[i].NodePoint && IsValid(P.Owner))
                    {                        
                        ConnectionType[RoadEnd] = EConnType::SnapPoint;
                        SnapPoints[RoadEnd] = P;
                    }
                }                                
            }
        }
        
    }

    if (bExperimentalCircularTurnsV2)
    {
        struct FCtrlPointData
        {
            FTransform ControlXform;
            FVector Location;
            FName SnapId {NAME_None};
            bool bIsEndPoint;
            bool bIsJoint;
            bool bIsTurn;
            bool bCanBeTurn;
            EConnType ThisPointConnType;
            int32 ThisSnapPointIdx;
            float TangentsAngle;
            float RequestedTurnRadius;
        };

        URoadControlSplineComponent* LinearControlSpline = NewObject<URoadControlSplineComponent>(this, NAME_None, RF_Transient);
        UCitySplineAlgorithms::SetSplineCurvesOnComponent(LinearControlSpline, ControlSpline->SplineCurves);

        auto GetPointData = [&](int32 ControlIdx, FCtrlPointData& OutData)
        {
            OutData.ControlXform = ControlSpline->GetTransformAtSplinePoint(ControlIdx, SWS);
            OutData.Location = OutData.ControlXform.GetLocation();
            OutData.SnapId = ControlData.IsValidIndex(ControlIdx) ? ControlData[ControlIdx].SnapId : NAME_None;
            OutData.bIsEndPoint = ((ControlIdx == 0) || (ControlIdx == NumControlSplinePoints - 1)) && !bClosedLoop;
            OutData.bIsJoint = ControlData.IsValidIndex(ControlIdx) && ControlData[ControlIdx].bIsSnapJoint;
            // NOTE: We only evaluate turns at endpoints if we are in a closed loop
            OutData.bIsTurn = ControlData.IsValidIndex(ControlIdx) && ControlData[ControlIdx].bIsTurn;
            OutData.bCanBeTurn = (OutData.bIsTurn) && 
                    (bClosedLoop || (!bClosedLoop && !ControlData[ControlIdx].bIsSnapPoint));
            OutData.ThisPointConnType = OutData.bIsEndPoint? ((ControlIdx == 0)? ConnectionType[0] : ConnectionType[1]) : EConnType::None;
            OutData.ThisSnapPointIdx = OutData.bIsEndPoint? ((ControlIdx == 0)? 0 : 1) : INDEX_NONE;
            OutData.TangentsAngle = (OutData.bCanBeTurn && !OutData.bIsEndPoint) ? 
                    (180.0f - FMath::Abs(FMath::RadiansToDegrees(LinearControlSpline->GetAngle(ControlIdx)))) : 180.0f;
            OutData.RequestedTurnRadius = (OutData.bCanBeTurn && ControlData.IsValidIndex(ControlIdx))? ControlData[ControlIdx].TurnRadius : 0.0f;
        };

        // Make all control spline points linear
        bool bChangedControlSpline = false;
        for (int32 Idx = 0; Idx < NumControlSplinePoints; Idx += 1)
        {
            LinearControlSpline->SetSplinePointType(Idx, ESplinePointType::Linear, false);
        }
        LinearControlSpline->UpdateSpline();

        struct FArcPointDesc
        {
            int32 ControlIdx {-1};
            int32 ArcStartIdx {-1};
            int32 ArcEndIdx {-1};
            FVector ArcStartLoc {FVector::ZeroVector};
            FVector ArcStartArriveTangent {FVector::ZeroVector};
            FVector ArcStartLeaveTangent {FVector::ZeroVector};
            float ArcStartConsumedLength {0.0f};
            FVector ArcEndLoc {FVector::ZeroVector};
            FVector ArcEndArriveTangent {FVector::ZeroVector};
            FVector ArcEndLeaveTangent {FVector::ZeroVector};
            float ArcEndConsumedLength {0.0f};
            FVector ArcShift {FVector::ZeroVector};
            bool bIsFreeCurve {false};
            bool bIsFromTurn {false};
            bool IsSinglePoint() const { return ArcStartIdx == ArcEndIdx; }
        };
        TArray<FArcPointDesc> ArcPoints;

        // No go through and generate the Primary Spline used for meshes and edges.
        for (int32 Idx = 0; Idx < NumControlSplinePoints; Idx += 1)
        {
            FCtrlPointData PointData;
            GetPointData(Idx, PointData);

            FVector InTangent = ControlSpline->GetArriveTangentAtSplinePoint(Idx, SWS);
            FVector OutTangent = ControlSpline->GetLeaveTangentAtSplinePoint(Idx, SWS);

            if (InTangent.IsNearlyZero() && OutTangent.IsNearlyZero())
            {
#if 0
                UE_LOG(LogRoadEditor, Warning, TEXT("[%s] @FIXME: Control point %d has 'zero' tangents... something needs to be fixed up?"),
                        *UKismetSystemLibrary::GetDisplayName(this), Idx);
                if (InTangent.IsNearlyZero() && Idx > 0)
                {
                    InTangent = 0.3f * (ControlSpline->GetLocationAtSplinePoint(Idx - 1, SWS) - PointData.Location);
                }
                if (OutTangent.IsNearlyZero() && Idx < NumControlSplinePoints - 1)
                {
                    OutTangent = 0.3f * (ControlSpline->GetLocationAtSplinePoint(Idx + 1, SWS) - PointData.Location);
                }
                
                ControlSpline->SetTangentsAtSplinePoint(Idx, InTangent, OutTangent, SWS);
#endif
            }

            // Directly insert the point (mostly) unchanged
            if (PointData.bIsEndPoint || !PointData.bCanBeTurn)
            {
                int32 NewIdx = Spline->GetNumberOfSplinePoints();
                Spline->AddSplinePoint(PointData.Location, SWS, false);
                Spline->SetSplinePointType(NewIdx, ControlSpline->GetSplinePointType(Idx), false);
                Spline->SetScaleAtSplinePoint(NewIdx, PointData.ControlXform.GetScale3D(), false);
                
                switch (PointData.ThisPointConnType)
                {
                    case EConnType::Intersection:
                    case EConnType::None: {
                        Spline->SetRotationAtSplinePoint(NewIdx, PointData.ControlXform.GetRotation().Rotator(), SWS, false);
                        break; }
                    case EConnType::SnapPoint: {
                        const FCityKitElementPoint& SnapPoint = SnapPoints[PointData.ThisSnapPointIdx];
                        FVector PointLoc, PointForward, PointRight, PointTangent;
                        UCityKitElementUtils::GetElementPointWorldBasis(SnapPoint, SnapPoint.TangentMagnitude, PointLoc, PointForward, PointRight, PointTangent);
                        Spline->SetRotationAtSplinePoint(NewIdx, FRotationMatrix::MakeFromXY(PointForward, PointRight).Rotator(), SWS, false);
                        OutTangent = PointTangent;
                        break; }
                }

                if (OutTangent.IsNearlyZero(0.001f) && (Idx > 0))
                {
                    OutTangent = ControlSpline->GetTangentAtSplinePoint(Idx - 1, SWS);
                    InTangent = OutTangent;
                }
                Spline->SetTangentsAtSplinePoint(NewIdx, InTangent, OutTangent, SWS, false);

                FArcPointDesc& ArcDesc = ArcPoints.AddDefaulted_GetRef();
                ArcDesc.ControlIdx = Idx;
                ArcDesc.ArcStartIdx = NewIdx;
                ArcDesc.ArcEndIdx = NewIdx;
                ArcDesc.ArcStartLoc = PointData.Location;
                ArcDesc.ArcEndLoc = PointData.Location;
                ArcDesc.ArcStartArriveTangent = InTangent;
                ArcDesc.ArcStartLeaveTangent = OutTangent;
                ArcDesc.ArcEndArriveTangent = InTangent;
                ArcDesc.ArcEndLeaveTangent = OutTangent;
                ArcDesc.bIsFreeCurve = !PointData.bIsTurn;
            }
            // Synthesize a circular turn section
            else
            {
                // SEE: https://gamedev.stackexchange.com/questions/75262/how-can-i-make-a-spline-out-of-three-points-that-define-a-circular-arc

                FCtrlPointData PrevPointData, NextPointData;
                int32 IPrev = (Idx - 1 + NumControlSplinePoints) % NumControlSplinePoints;
                int32 INext = (Idx + 1 + NumControlSplinePoints) % NumControlSplinePoints;
                GetPointData(IPrev, PrevPointData);
                GetPointData(INext, NextPointData);

                if (ArcPoints.Num() > 0)
                {
                    PrevPointData.Location += ArcPoints.Last().ArcShift;
                }

                float HalfAngle = PointData.TangentsAngle/2.0f;
                float CircleHalfAngle = (180.0f - PointData.TangentsAngle)/2.0f;
                FVector ToPrev = (PrevPointData.Location - PointData.Location);
                FVector ToNext = (NextPointData.Location - PointData.Location);
                float PrevDist = ToPrev.Length();
                float NextDist = ToNext.Length();

                bool bPrevIsJointAnchor = PointData.bIsJoint && PrevPointData.bIsEndPoint && (PointData.SnapId == PrevPointData.SnapId);
                bool bNextIsJointAnchor = PointData.bIsJoint && NextPointData.bIsEndPoint && (PointData.SnapId == NextPointData.SnapId);

                float LocalMaxTurnRadius = 0.0f;
                // Figure out what turn radius we can actually place between our neighbors.
                // NOTE: 180 angle is a straight line!
                if (!FMath::IsNearlyEqual(PointData.TangentsAngle, 180.0f, 0.1f))
                {
                    // d = sin(HalfAngle) * HA
                    // r = d / sin(CircleHalfAngle)
                    // NOTE: Don't let the circle tangents go more than half way along the distance between the points
                    float ArcSizeLimit = 0.8f;
                    float PrevLengthLimit = ArcSizeLimit * PrevDist;
                    float NextLengthLimit = ArcSizeLimit * NextDist;
                    if (ArcPoints.Num() > 0)
                    {
                        PrevLengthLimit = FMath::Min(PrevLengthLimit, FMath::Max(PrevDist - ArcPoints.Last().ArcEndConsumedLength, 0.0f));
                    }
                    if (bClosedLoop && (Idx == (ControlSpline->GetNumberOfSplinePoints() - 1)))
                    {
                        NextLengthLimit = FMath::Min(NextLengthLimit, FMath::Max(NextDist - ArcPoints[0].ArcStartConsumedLength, 0.0f));
                    }

                    float RadiusPrev = (FMath::Sin(FMath::DegreesToRadians(HalfAngle)) * PrevLengthLimit) / FMath::Sin(FMath::DegreesToRadians(CircleHalfAngle));
                    if (FMath::IsNaN(RadiusPrev) || !FMath::IsFinite(RadiusPrev))
                    {
                        RadiusPrev = 0.0f;
                    }
                    float RadiusNext = (FMath::Sin(FMath::DegreesToRadians(HalfAngle)) * NextLengthLimit) / FMath::Sin(FMath::DegreesToRadians(CircleHalfAngle));
                    if (FMath::IsNaN(RadiusNext) || !FMath::IsFinite(RadiusNext))
                    {
                        RadiusNext = 0.0f;
                    }

                    LocalMaxTurnRadius = FMath::Min3(RadiusPrev, RadiusNext, PointData.RequestedTurnRadius);
                    /// @TODO: Need to do something smarter than this
                    if (PointData.bIsJoint)
                    {
                        LocalMaxTurnRadius *= 0.5f;
                    }
                    UE_LOG(LogRoadEditor, VeryVerbose, TEXT("[%s] ControlPoint[%d] Angle=%.2f, CircAngle=%.2f, PrevD=%.2f, NextD=%.2f, RadiusPrev=%.2f, RadiusNext=%.2f, ReqRadius=%.2f, Final=%.2f"), 
                            *UKismetSystemLibrary::GetDisplayName(this), Idx, 2.0f * HalfAngle, 2.0f * CircleHalfAngle, PrevDist, NextDist,
                            RadiusPrev, RadiusNext, PointData.RequestedTurnRadius, LocalMaxTurnRadius);
                }

                // Given this radius, figure out where our tangent points are.
                // d = sin(CircleHalfAngle) * r
                // HA = d / sin(HalfAngle)
                float PointDist = (FMath::Sin(FMath::DegreesToRadians(CircleHalfAngle)) * LocalMaxTurnRadius) / FMath::Sin(FMath::DegreesToRadians(HalfAngle));
                if (FMath::IsNaN(PointDist) || !FMath::IsFinite(PointDist))
                {
                    PointDist = 0.0f;
                }
                
                // Just place a single point (there is no circle that meets the requirement)
                if (FMath::IsNearlyZero(PointDist, 0.001f))
                {
                    // NOTE: This devolves back to the non-turn-radius version (minuse snap points and stuff).
                    int32 NewIdx = Spline->GetNumberOfSplinePoints();
                    Spline->AddSplinePoint(PointData.Location, SWS, false);
                    Spline->SetScaleAtSplinePoint(NewIdx, PointData.ControlXform.GetScale3D(), false);
                    Spline->SetRotationAtSplinePoint(NewIdx, PointData.ControlXform.GetRotation().Rotator(), SWS, false);
                    Spline->SetTangentsAtSplinePoint(NewIdx, InTangent, OutTangent, SWS, false);

                    FArcPointDesc& ArcDesc = ArcPoints.AddDefaulted_GetRef();
                    ArcDesc.ControlIdx = Idx;
                    ArcDesc.ArcStartIdx = NewIdx;
                    ArcDesc.ArcEndIdx = NewIdx;
                    ArcDesc.ArcStartLoc = PointData.Location;
                    ArcDesc.ArcEndLoc = PointData.Location;
                    ArcDesc.ArcStartArriveTangent = InTangent;
                    ArcDesc.ArcStartLeaveTangent = OutTangent;
                    ArcDesc.ArcEndArriveTangent = InTangent;
                    ArcDesc.ArcEndLeaveTangent = OutTangent;
                    ArcDesc.bIsFreeCurve = !PointData.bIsTurn;
                    ArcDesc.bIsFromTurn = true;
                }
                // Place two points and set their tangents
                else
                {
                    FVector PrevAttachPoint = PointDist * ToPrev.GetSafeNormal() + PointData.Location;
                    FVector NextAttachPoint = PointDist * ToNext.GetSafeNormal() + PointData.Location;
                    float PrevAppxInputKey = (1.0f - (PointDist / FMath::Max(PrevDist, 1.0f))) + (float)IPrev;
                    float NextAppxInputKey =         (PointDist / FMath::Max(NextDist, 1.0f))  + (float)Idx;

                    // If we are at a joint, then shift the points around
                    FVector JointDelta = FVector::ZeroVector;
                    if (bPrevIsJointAnchor)
                    {
                        JointDelta = PointData.Location - PrevAttachPoint;
                    }
                    if (bNextIsJointAnchor)
                    {
                        JointDelta = PointData.Location - NextAttachPoint;
                    }
                    
                    PointData.Location += JointDelta;
                    PrevAttachPoint += JointDelta;
                    NextAttachPoint += JointDelta;

                    float DistToCenter = FMath::Cos(FMath::DegreesToRadians(HalfAngle)) * PointDist + FMath::Cos(FMath::DegreesToRadians(CircleHalfAngle)) * LocalMaxTurnRadius;
                    FVector CircleCenter = (0.5f * (PrevAttachPoint + NextAttachPoint) - PointData.Location).GetSafeNormal() * DistToCenter + PointData.Location;
                    FVector CircleToCurrentPoint = (PointData.Location - CircleCenter).GetSafeNormal();
                    FVector IdealCirclePoint = CircleCenter + CircleToCurrentPoint.GetSafeNormal() * LocalMaxTurnRadius;

                    // Debug draw the circle
                    if (CVar_CityBld_RoadSystem_DebugDraw.GetValueOnAnyThread())
                    {
                        bool bRadiusSmallerThanDesired = LocalMaxTurnRadius < PointData.RequestedTurnRadius;
                        ::DrawDebugCircle(GEngine->GetWorldFromContextObject(this, EGetWorldErrorMode::ReturnNull), 
                                FTransform(FRotator(90.0f, 0.0f, 0.0f), CircleCenter).ToMatrixNoScale(), LocalMaxTurnRadius, 30, 
                                bRadiusSmallerThanDesired ? FColor::Yellow : FColor::Cyan, false, 1.0f, SDPG_Foreground, 5.0f);
                    }
                    
                    FVector PrevGenTangent = (PointData.Location - PrevAttachPoint);
                    FVector NextGenTangent = (NextAttachPoint - PointData.Location);

                    // Prev point
                    int32 PrevGenIdx = Spline->GetNumberOfSplinePoints();
                    {
                        int32 NewIdx = PrevGenIdx;
                        FVector LocalTangent = PrevGenTangent;
                        FTransform InterpXform = LinearControlSpline->GetTransformAtSplineInputKey(PrevAppxInputKey, SWS);
                        Spline->AddSplinePoint(PrevAttachPoint, SWS, false);
                        Spline->SetScaleAtSplinePoint(NewIdx, InterpXform.GetScale3D(), false);
                        Spline->SetRotationAtSplinePoint(NewIdx, InterpXform.GetRotation().Rotator(), SWS, false);
                        Spline->SetTangentsAtSplinePoint(NewIdx, LocalTangent, LocalTangent, SWS, false);
                    }

                    // Next point
                    int32 NextGenIdx = Spline->GetNumberOfSplinePoints();
                    {
                        int32 NewIdx = NextGenIdx;
                        FVector LocalTangent = NextGenTangent;
                        FTransform InterpXform = LinearControlSpline->GetTransformAtSplineInputKey(NextAppxInputKey, SWS);
                        Spline->AddSplinePoint(NextAttachPoint, SWS, false);
                        Spline->SetScaleAtSplinePoint(NewIdx, InterpXform.GetScale3D(), false);
                        Spline->SetRotationAtSplinePoint(NewIdx, InterpXform.GetRotation().Rotator(), SWS, false);
                        Spline->SetTangentsAtSplinePoint(NewIdx, LocalTangent, LocalTangent, SWS, false);
                    }
                    
                    // Try some error correction to tune the tangent value.
                    {
                        float TargetPointKey = ((float)Spline->GetNumberOfSplinePoints()) - 1.5f; // (-1.5 samples the "midpoint" of the arc)
                        FVector CurrentCirclePoint = Spline->GetComponentTransform().TransformPosition(Spline->SplineCurves.Position.Eval(TargetPointKey));
                        if (CVar_CityBld_RoadSystem_DebugDraw.GetValueOnAnyThread())
                        {
                            ::DrawDebugLine(GetWorld(), IdealCirclePoint, CurrentCirclePoint, FColor::Magenta, false, 1.0f, SDPG_Foreground, 5.0f);
                        }

                        FVector Error = IdealCirclePoint - CurrentCirclePoint;
                        float ErrorAmount = Error.Length();
                        int32 RemainingChecks = 10;
                        do
                        {
                            // NOTE: I heuristically picked a 5x multiplier for a one-step error correction.
                            float ErrorDelta = -3.0f * FMath::Sign(FVector::DotProduct(CircleToCurrentPoint, Error)) * ErrorAmount;
                            PrevGenTangent = PrevGenTangent.GetUnsafeNormal() * (PrevGenTangent.Length() - ErrorDelta);
                            NextGenTangent = NextGenTangent.GetUnsafeNormal() * (NextGenTangent.Length() - ErrorDelta);
                            Spline->SetTangentsAtSplinePoint(PrevGenIdx, PrevGenTangent, PrevGenTangent, SWS, false);
                            Spline->SetTangentsAtSplinePoint(NextGenIdx, NextGenTangent, NextGenTangent, SWS, false);

                            CurrentCirclePoint = Spline->GetComponentTransform().TransformPosition(Spline->SplineCurves.Position.Eval(TargetPointKey));
                            if (CVar_CityBld_RoadSystem_DebugDraw.GetValueOnAnyThread())
                            {
                                ::DrawDebugLine(GetWorld(),
                                        IdealCirclePoint, CurrentCirclePoint, FColor::Green, false, 1.0f, SDPG_Foreground, 5.0f);
                            }

                            Error = IdealCirclePoint - CurrentCirclePoint;
                            ErrorAmount = Error.Length();
                            RemainingChecks -= 1;

                        } while ((ErrorAmount > 50.0f) && (RemainingChecks > 0));
                    }

                    FArcPointDesc& ArcDesc = ArcPoints.AddDefaulted_GetRef();
                    ArcDesc.ControlIdx = Idx;
                    ArcDesc.ArcStartIdx = PrevGenIdx;
                    ArcDesc.ArcEndIdx = NextGenIdx;
                    ArcDesc.ArcStartLoc = PrevAttachPoint;
                    ArcDesc.ArcEndLoc = NextAttachPoint;
                    ArcDesc.ArcStartArriveTangent = PrevGenTangent;
                    ArcDesc.ArcStartLeaveTangent = PrevGenTangent;
                    ArcDesc.ArcEndArriveTangent = NextGenTangent;
                    ArcDesc.ArcEndLeaveTangent = NextGenTangent;
                    ArcDesc.ArcStartConsumedLength = PointDist;
                    ArcDesc.ArcEndConsumedLength = PointDist;
                    ArcDesc.ArcShift = JointDelta;
                    ArcDesc.bIsFreeCurve = !PointData.bIsTurn;
                    ArcDesc.bIsFromTurn = true;

                } // End two points that are tangent
            } // End circular turn generation
        } // End main generation for loop

        // Shorten tangents between arc segments
        TArray<int32> ArcsToMerge;
        int32 LastIndex = ControlSpline->IsClosedLoop() ? ArcPoints.Num() : (ArcPoints.Num() - 1);
        for (int32 ArcIdx = 0; ArcIdx < LastIndex; ArcIdx += 1)
        {
            FArcPointDesc& ArcA = ArcPoints[ArcIdx];
            FArcPointDesc& ArcB = ArcPoints[(ArcIdx + 1) % ArcPoints.Num()];

            // Only do fixups if the arcs are not free curves
            if (ArcA.bIsFreeCurve && ArcB.bIsFreeCurve)
            {
                continue;
            }
            
            FVector AtoB = ArcB.ArcStartLoc - ArcA.ArcEndLoc;
            float AtoBDist = AtoB.Length();

            // Points that are too close together should get merged.
            if (FMath::IsNearlyZero(AtoBDist, 1.0f))
            {
                ArcsToMerge.Add(ArcIdx);
                continue;
            }

            FVector NewTangent = FMath::Min3<float>(0.25f * AtoBDist, ArcA.ArcEndLeaveTangent.Length(), ArcB.ArcStartArriveTangent.Length()) * AtoB.GetUnsafeNormal();
            FVector OverrideTangent = NewTangent;
            // If we have "free curves" then we don't want hard-turns at these points. Shorten the tangents though so the turns work as expected.
            if (ArcA.bIsFreeCurve)
            {
                OverrideTangent = FMath::Min<float>(1.0f * AtoBDist, ArcA.ArcEndLeaveTangent.Length()) * ArcA.ArcEndLeaveTangent.GetSafeNormal();
            }
            if (ArcB.bIsFreeCurve)
            {
                OverrideTangent = FMath::Min<float>(1.0f * AtoBDist, ArcB.ArcStartArriveTangent.Length()) * ArcB.ArcStartArriveTangent.GetSafeNormal();
            }

            if (ArcA.IsSinglePoint())
            {
                ArcA.ArcEndLeaveTangent = OverrideTangent;
                ArcA.ArcEndArriveTangent = OverrideTangent;
                ArcA.ArcStartArriveTangent = OverrideTangent;
                ArcA.ArcStartLeaveTangent = OverrideTangent;
            }
            else
            {
                ArcA.ArcEndLeaveTangent = NewTangent;
            }
            
            if (ArcB.IsSinglePoint())
            {
                ArcB.ArcStartArriveTangent =  OverrideTangent;
                ArcB.ArcStartLeaveTangent = OverrideTangent;
                ArcB.ArcEndArriveTangent = OverrideTangent;
                ArcB.ArcEndLeaveTangent = OverrideTangent;
            }
            else
            {
                ArcB.ArcStartArriveTangent = NewTangent;
            }

            Spline->SetTangentsAtSplinePoint(ArcA.ArcEndIdx,   ArcA.ArcEndArriveTangent,   ArcA.ArcEndLeaveTangent, SWS, false);
            Spline->SetTangentsAtSplinePoint(ArcB.ArcStartIdx, ArcB.ArcStartArriveTangent, ArcB.ArcStartLeaveTangent, SWS, false);
        }

        // Remove arc points that are too close together
        Algo::Reverse(ArcsToMerge);
        // NOTE: For closed loops it's possible index 0 could be at the end (merge the first point to the end)
        if ((ArcsToMerge.Num() > 0) && (ArcsToMerge[0] == ArcPoints.Num() - 1))
        {
            ArcsToMerge.RemoveAt(0);
            ArcsToMerge.Add(ArcPoints.Num() - 1);
        }
        for (int32 ArcIdx : ArcsToMerge)
        {
            FArcPointDesc& ArcA = ArcPoints[ArcIdx];
            FArcPointDesc& ArcB = ArcPoints[(ArcIdx + 1) % ArcPoints.Num()];

            Spline->RemoveSplinePoint(ArcB.ArcStartIdx, false);
            Spline->SetTangentsAtSplinePoint(ArcA.ArcEndIdx, ArcA.ArcEndArriveTangent, ArcB.ArcStartLeaveTangent, SWS, false);
        }

        // Creat Primary ==> Control spline mappings
        PrimarySegmentsToControlPoints.Empty();
        PrimarySplineTurnSegments.Empty();
        for (const auto& Arc : ArcPoints)
        {
            PrimarySegmentsToControlPoints.Add(Arc.ArcStartIdx, Arc.ControlIdx);
            if (!Arc.IsSinglePoint())
            {
                PrimarySegmentsToControlPoints.Add(Arc.ArcEndIdx, Arc.ControlIdx);
            }
            if (Arc.bIsFromTurn)
            {
                PrimarySplineTurnSegments.Add(Arc.ArcStartIdx, Arc.ControlIdx);
            }
        }

        Spline->UpdateSpline();
        LinearControlSpline->ConditionalBeginDestroy();

        // Doing this prevents you from interacting with the generated spline
        Spline->bModifiedByConstructionScript = !CVar_CityBld_RoadSystem_SelectablePrimarySpline.GetValueOnAnyThread();
    }
    else
    {
        auto IsTurnPoint = [&ControlData, NumControlSplinePoints, bClosedLoop](int Index)
            {
                return ControlData[Index].bIsTurn && !((Index == 0 || Index == NumControlSplinePoints - 1) && !bClosedLoop);
            };

        int IndexPrime = 0;
        for (int Index = 0; Index < NumControlSplinePoints; Index++)
        {
            int IPrev = (Index - 1 + NumControlSplinePoints) % NumControlSplinePoints;
            int INext = (Index + 1 + NumControlSplinePoints) % NumControlSplinePoints;

            FTransform PointTransform = ControlSpline->GetTransformAtSplinePoint(Index, SWS);
            FVector PointLocation = PointTransform.GetLocation();
            FVector Right = PointTransform.TransformVector(FVector::RightVector);

            FVector VIn, VOut;
            FindDirectionsToNeibghourPoints(*ControlSpline, Index, VIn, VOut);
            if (Index == NumControlSplinePoints - 1 && !bClosedLoop)
            {
                VOut = VIn * -1.0f;
            }
            FVector VTurn = (VIn + VOut).GetSafeNormal();

            float CurrDist = ControlSpline->GetDistanceAlongSplineAtSplinePoint(Index);
            float PrevDist = ControlSpline->GetDistanceAlongSplineAtSplinePoint(IPrev);
            float NextDist = ControlSpline->GetDistanceAlongSplineAtSplinePoint(INext);

            FVector Prev = ControlSpline->GetLocationAtSplinePoint(IPrev, SWS);
            FVector Curr = ControlSpline->GetLocationAtSplinePoint(Index, SWS);
            FVector Next = ControlSpline->GetLocationAtSplinePoint(INext, SWS);

            FVector CurrA, CurrB, NextA, PrevB, Blank;
            ControlSpline->GetChildPoints(Index, CurrA, CurrB);
            ControlSpline->GetChildPoints(IPrev, Blank, PrevB);
            ControlSpline->GetChildPoints(INext, NextA, Blank);

            bool bIsEndPoint = Index == 0 || Index == NumControlSplinePoints - 1;

            if (IsTurnPoint(Index))
            {
                //////// Set new points on PrimarySpline

                ControlSpline->SetSplinePointType(Index, ESplinePointType::Linear, false);
                //ControlData[Index].bIsTurn = false;

                // Angle between In/Out tangents
                float CurrAngle = ControlSpline->GetAngle(Index);

                float FinalTurnRadius = ControlData[Index].TurnRadius;
                if (bExperimentalDynamicTurnRadius)
                {
                    float ThreshRadius = FinalTurnRadius * 2.0f;
                    float ClosestDistSq = FMath::Min(FVector::DistSquared(Curr, Next), FVector::DistSquared(Curr, Prev));
                    if (ClosestDistSq < (ThreshRadius * ThreshRadius))
                    {
                        FinalTurnRadius *= ClosestDistSq / (ThreshRadius * ThreshRadius);
                        FinalTurnRadius = FMath::Max(FinalTurnRadius, 0.5f * RoadWidthV2);
                        UE_LOG(LogRoadEditor, VeryVerbose, TEXT("[%s] Point %d is closer than its turn radius of %.2f to neighboring points (reducing to %.2f)"),
                            *UKismetSystemLibrary::GetDisplayName(this), Index, ControlData[Index].TurnRadius, FinalTurnRadius);
                    }
                }

                // Tangents, set to the special length to look like a circle 
                float CurrTang = abs(FinalTurnRadius * tan(CurrAngle * 0.5));
                float PrevTang = ControlSpline->GetTangLen(IPrev);
                float NextTang = ControlSpline->GetTangLen(INext);

                // New points indices (on the PrimarySpline)
                int IndexA = IndexPrime;
                int IndexB = IndexPrime + 1;

                // Neighbors segments vectors
                FVector VPrev = PointLocation - Prev;
                FVector VNext = PointLocation - Next;

                // Tangent length ratio
                float PrevRate = CurrTang / (CurrTang + PrevTang);
                float NextRate = CurrTang / (CurrTang + NextTang);

                // Prevent self-intersections
                PrevTang = FMath::Min(PrevTang, VPrev.Length());
                NextTang = FMath::Min(NextTang, VNext.Length());

                // Prevent self-intersections
                float CurrTangPrev = CurrTang;
                float CurrTangNext = CurrTang;
                if (PrevTang + CurrTang > VPrev.Length())
                {
                    CurrTangPrev = VPrev.Length() * PrevRate;
                }
                if (NextTang + CurrTang > VNext.Length())
                {
                    CurrTangNext = VNext.Length() * NextRate;
                }

                // Just to be sure
                CurrTang = FMath::Min(CurrTangNext, CurrTangPrev);
                CurrTang = FMath::Min(CurrTang, VPrev.Length());
                CurrTang = FMath::Min(CurrTang, VNext.Length());

                // New points positions on the PrimarySpline (with +- Offset to a side of the road)
                FTransform PrevTransform = ControlSpline->GetTransformAtSplinePoint(IPrev, SWS);
                FVector RightA = PrevTransform.TransformVector(FVector::RightVector);
                FVector RightB = PointTransform.TransformVector(FVector::RightVector);
                FVector PointA = PointLocation + VIn * CurrTang + RightA * OffsetRadius;
                FVector PointB = PointLocation + VOut * CurrTang + RightB * OffsetRadius;

                // Just in case
                const float MaxSegLen = 1e12;
                if (DistanceSquared(PointLocation, PointA) > MaxSegLen || DistanceSquared(PointLocation, PointB) > MaxSegLen)
                {
                    UE_LOG(LogTemp, Warning, TEXT("Spline segment length limit exceeded: \"%s\""), *GetName());
                    return;
                }

                // Special case for intersections. Make one side of the circle to be an anchor point            
                int Lock = 0;
                if (Index == 1 && ConnectionType[0] == EConnType::Intersection)
                {
                    Lock = 1;
                }
                if (Index == NumControlSplinePoints - 2 && ConnectionType[1] == EConnType::Intersection)
                {
                    Lock = 2;
                }
                if (Lock)
                {
                    FVector Delta = FVector::ZeroVector;

                    if (Lock == 1) Delta = (PointLocation + RightA * OffsetRadius) - PointA;
                    if (Lock == 2) Delta = (PointLocation + RightB * OffsetRadius) - PointB;

                    PointA += Delta;
                    PointB += Delta;
                    PointLocation += Delta;
                }

                Spline->AddSplinePointAtIndex(PointA, IndexA, SWS, false);
                Spline->AddSplinePointAtIndex(PointB, IndexB, SWS, false);
                PrimarySplineTurnSegments.Add(IndexA, Index);

                if (CVar_CityBld_RoadSystem_DebugDrawDev.GetValueOnAnyThread())
                {
                    UKismetSystemLibrary::DrawDebugPoint(GetWorld(), PointA, 20, FColor::Green, 1000);
                    UKismetSystemLibrary::DrawDebugPoint(GetWorld(), PointB, 20, FColor::Red, 1000);
                    UKismetSystemLibrary::DrawDebugLine(GetWorld(), PointA, PointA + RightA * 3000, FColor::Green, 1000, 60);
                    UKismetSystemLibrary::DrawDebugLine(GetWorld(), PointB, PointB + RightB * 3000, FColor::Red, 1000, 60);
                }

                //////// Set tangents            

                float Radius = 0;
                if (!FMath::IsNearlyZero(CurrAngle))
                {
                    Radius = abs(CurrTang / tan(CurrAngle * 0.5f));
                }
                Radius += CurrAngle > 0 ? OffsetRadius : OffsetRadius * -1.0f;

                // Special multiplier for tangents to look like a circle
                float Mul = FMath::Abs((4.0 / 3.0) * FMath::Tan(CurrAngle / 4.0));

                float TanModifierIn = 3.0f;
                float TanModifierOut = 0.3f;

                // Tangents that look inside the circle
                FVector OutTangA = VIn * -1 * FMath::Max(0.0f, Radius * Mul * TanModifierIn);
                FVector InTangB = VOut * FMath::Max(0.0f, Radius * Mul * TanModifierIn);

                // Tangents that look outwards the circle 

                float TangALen = FMath::Max(0.0f, VPrev.Length() - CurrTangPrev - PrevTang) * TanModifierOut;
                float TangBLen = FMath::Max(0.0f, VNext.Length() - CurrTangNext - NextTang) * TanModifierOut;

                // Special case for intersections -
                // Fix length towards intersection center; smooth tangents on slopes
                if (ConnectionType[0] == EConnType::Intersection && Index == 1)
                {
                    TangALen = VPrev.Length() * TanModifierOut;
                    VOut.Z = 0.0f;
                }
                if (ConnectionType[1] == EConnType::Intersection && Index == NumControlSplinePoints - 2)
                {
                    TangBLen = VNext.Length() * TanModifierOut;
                    VIn.Z = 0.0f;
                }

                if (!IsTurnPoint(IPrev))
                {
                    TangALen *= TanModifierIn;
                }
                if (!IsTurnPoint(INext))
                {
                    TangBLen *= TanModifierIn;
                }

                FVector InTangA = VIn * -1 * TangALen;
                FVector OutTangB = VOut * TangBLen;

                Spline->SetTangentsAtSplinePoint(IndexA, InTangA, OutTangA, SWS, false);
                Spline->SetTangentsAtSplinePoint(IndexB, InTangB, OutTangB, SWS, false);

                if (CVar_CityBld_RoadSystem_DebugDrawDev.GetValueOnAnyThread())
                {
                    UKismetSystemLibrary::DrawDebugPoint(GetWorld(), PointA, 20, FColor::Green, 1000);
                    UKismetSystemLibrary::DrawDebugPoint(GetWorld(), PointB, 20, FColor::Red, 1000);
                    UKismetSystemLibrary::DrawDebugLine(GetWorld(), PointLocation, PointLocation + VIn * 3000, FColor::Green, 1000, 60);
                    UKismetSystemLibrary::DrawDebugLine(GetWorld(), PointLocation, PointLocation + VOut * 3000, FColor::Red, 1000, 60);
                }

                IndexPrime += 2;
            }
            else
            {
                //FVector VTurn = (VIn + VOut).GetSafeNormal();            
                if (bIsEndPoint)
                {
                    VTurn = FVector::CrossProduct(VIn, PointTransform.TransformVector(FVector::UpVector));
                }

                FVector VOffset = VTurn * OffsetRadius;
                Spline->AddSplinePointAtIndex(PointLocation + VOffset, IndexPrime, SWS, false);

                if (bIsEndPoint && !bClosedLoop)
                {
                    FVector VTangIn = VIn * -1.0f;
                    FVector VTangOut = VOut;

                    // For intersections
                    if (Index == 0 && ConnectionType[0] == EConnType::Intersection) VTangIn = FVector::ZeroVector;
                    if (Index == NumControlSplinePoints - 1 && ConnectionType[1] == EConnType::Intersection) VTangOut = FVector::ZeroVector;

                    // For SnapPoints
                    if (Index == 0 && ConnectionType[0] == EConnType::SnapPoint)
                    {
                        const FCityKitElementPoint& SP = SnapPoints[0];
                        FTransform SnapTransform = SP.LocalTransform * SP.Owner->GetTransform();

                        FVector Direction = SP.Id.IsEqual("End") ? FVector::ForwardVector : FVector::BackwardVector;
                        VTangOut = SnapTransform.TransformVector(Direction) * SP.TangentMagnitude;
                        VTangIn = VTangOut;

                        //Spline->SetRotationAtSplinePoint(Index, SnapTransform.Rotator(), SWS, false);                    
                    }
                    if (Index == NumControlSplinePoints - 1 && ConnectionType[1] == EConnType::SnapPoint)
                    {
                        const FCityKitElementPoint& SP = SnapPoints[1];
                        FTransform SnapTransform = SP.LocalTransform * SP.Owner->GetTransform();

                        FVector Direction = SP.Id.IsEqual("End") ? FVector::BackwardVector : FVector::ForwardVector;
                        VTangOut = SnapTransform.TransformVector(Direction) * SP.TangentMagnitude;
                        VTangIn = VTangOut;

                        //Spline->SetRotationAtSplinePoint(Index, SnapTransform.Rotator(), SWS, false);                    
                    }

                    Spline->SetTangentsAtSplinePoint(IndexPrime, VTangIn, VTangOut, SWS, false);
                }
                else
                {
                    Spline->SetTangentsAtSplinePoint(
                        IndexPrime,
                        ControlSpline->GetArriveTangentAtSplinePoint(Index, SWS),
                        ControlSpline->GetLeaveTangentAtSplinePoint(Index, SWS),
                        SWS, false
                    );
                }

                IndexPrime += 1;
            }

            //IndexPrime += ControlData[Index].bIsTurn ? 2 : 1;

        }
    }
    
    auto& Curves = ControlSpline->SplineCurves;
    int NumPoints = ControlSpline->GetNumberOfSplinePoints();
    if (Curves.Rotation.Points.Num() != NumPoints || Curves.Scale.Points.Num() != NumPoints)
    {
        ControlSpline->ClearSplinePoints();
        Spline->ClearSplinePoints();
    }
    else
    {
        ControlSpline->UpdateSpline();
        Spline->UpdateSpline();
    }
}

void ARoad::DebugFullRebuild()
{
    UKismetSystemLibrary::BeginTransaction(FString("RoadEditor"), FText::FromString(FString::Printf(TEXT("Full Rebuild %s"), *UKismetSystemLibrary::GetDisplayName(this))), this);

    bTotalRebuildPending = false;
    bGeneratedMeshRebuildPending = false;
    SpawnModules();
    OnTotalRebuild();
    
    UKismetSystemLibrary::EndTransaction();
}

void ARoad::OnTotalRebuild_Implementation()
{
    Super::OnTotalRebuild_Implementation();
    RebuildMesh();
}

void ARoad::RebuildMesh(bool bRebuildSpline)
{   
    if (bRebuildSpline)
    {
        USplineComponent* PrimeSpline = GetPrimarySpline();
        if (!IsValid(PrimeSpline))
        {
            return;
        }
        RebuildPrimarySpline(PrimeSpline, 0.0f);
    }

    RebuildMeshFromSpline();
    UpdateSnapPoints();

    if (bUpdateModules)
    {
        UpdateModules();
    }

    MarkComponentsRenderStateDirty();
}

void ARoad::RebuildMeshFromSpline()
{
    //UKismetSystemLibrary::FlushPersistentDebugLines(GetWorld());

    Element->ElementEdges.Empty();
    USplineComponent* Spline = GetPrimarySpline();
    if (!IsValid(Spline))
    {
        UE_LOG(LogRoadEditor, Error, TEXT("RebuildMeshFromSpline : No spline at \"%s\""), *GetName());
        return;
    }
    float SplineLen = Spline->GetSplineLength();
    int NumPoints = Spline->GetNumberOfSplinePoints();
    if (SplineLen < 1.0f || SplineLen > 1e10)
    {
        UE_LOG(LogRoadEditor, Log, TEXT("%s is either too small or too large (length = %.2f)"), *UKismetSystemLibrary::GetDisplayName(this), SplineLen);
        return;
    }

    float RoadWidth = RoadWidthV2 * 0.5;
    MeshDensity.X = std::fmax(1.0f, MeshDensity.X);
    float NegThickness = Thickness * -1.0f;

    UDynamicMesh* DynMesh = DynamicMeshComponent->GetDynamicMesh();
    DynMesh->Reset();

    auto MakeEndCapMesh = [this](UDynamicMesh* Mesh, const FTransform& Transform, bool bFlipForward = false)
    {
        FVector Forward = bFlipForward ? FVector::BackwardVector : FVector::ForwardVector;
        if (Thickness > 0.0f)
        {
            Forward *= -1.0f;
        }
        FTransform NewTransform(FRotationMatrix::MakeFromXZ(
            Transform.TransformVector(FVector::RightVector),
            Transform.TransformVector(Forward)).ToQuat(),
            Transform.GetLocation() + Transform.TransformVector(FVector::UpVector) * Thickness * -0.5f
        );

        UGeometryScriptLibrary_MeshPrimitiveFunctions::AppendRectangleXY(
            Mesh,
            FGeometryScriptPrimitiveOptions(),
            NewTransform * GetActorTransform().Inverse(),
            RoadWidthV2,
            Thickness,
            MeshDensity.Y + 1,
            MeshDensity.Z + 1
        );
    };
    
    int NumVerts = (MeshDensity.X * SplineLen * 0.001f) * MeshDensity.Y;
    int NumYVerts = std::max(2, int(MeshDensity.Y) + 1);
    int NumZVerts = std::max(2, int(MeshDensity.Z) + 1);

    UpdateRoadSplineSamplingParameters();
    FRoadSplineSamplingParameters SamplingParameters = GetRoadSplineSamplingParameters();
    if (SamplingParameters.NumSamples <= 0 || SamplingParameters.SampleLen <= 0.0f)
    {
        UE_LOG(LogRoadEditor, Warning, TEXT("[%s] No samples to make! %d, %.2f"), 
                *UKismetSystemLibrary::GetDisplayName(this), SamplingParameters.NumSamples, SamplingParameters.SampleLen);
    }
    float UVSampleLen = SamplingParameters.SampleLen / RoadWidthV2;

    FCityKitElementEdge& EdgeLeft = Element->AllocateElementEdge(TEXT("LHS"));
    FCityKitElementEdge& EdgeCenter = Element->AllocateElementEdge(TEXT("CenterLine"));
    FCityKitElementEdge& EdgeRight = Element->AllocateElementEdge(TEXT("RHS"));

    EdgeLeft.Tags = Tag_CityBLD_Detail_Edge_Border_Left | Tag_CityBLD_Detail_Edge_Road;
    EdgeCenter.Tags = Tag_CityBLD_Detail_Edge_Centerline | Tag_CityBLD_Detail_Edge_Road;
    EdgeRight.Tags = Tag_CityBLD_Detail_Edge_Border_Right | Tag_CityBLD_Detail_Edge_Road;

    //////////////////////////////////////////////// Add vertices

    TArray<FTransform> SweepPath;
    TArray<float> PolylineTexParamU;
    TArray<float> SweepPathTexParamV;
    TArray<FVector2D> PolylineVertices;

    int NumSamples = FMath::Min(SamplingParameters.NumSamples, MAX_SPLINE_SAMPLES);

    // Top
    for (int j = 0; j < NumYVerts; j++)
    {
        float U = (float)j / (NumYVerts - 1);
        PolylineVertices.Push(FVector2D(RoadWidth * -1 + (RoadWidth * 2) * U, NegThickness > 0 ? NegThickness : 0));
        PolylineTexParamU.Push(U);
    }

    if (!FMath::IsNearlyZero(NegThickness))
    {
        float UVDir = NegThickness > 0 ? -1.0f : 1.0f;
        float HSample = NegThickness / RoadWidthV2;

        // Right side
        for (int j = 1; j < NumZVerts; j++)
        {
            float U = (float)j / (NumZVerts - 1);
            float VY = NegThickness > 0 ? 1.0f - U : U;
            PolylineVertices.Push(FVector2D(RoadWidth, NegThickness * VY));
            PolylineTexParamU.Push(1.0f + HSample * U * UVDir);
        }

        // Bottom
        for (int j = 1; j < NumYVerts - 1; j++)
        {
            float U = (float)j / (NumYVerts - 1);
            PolylineVertices.Push(FVector2D(RoadWidth + (RoadWidth * 2) * -1 * U, NegThickness < 0 ? NegThickness : 0));
            PolylineTexParamU.Push(U);
        }

        // Left side
        float SampleSz = NegThickness / RoadWidthV2;
        for (int j = 0; j < NumZVerts; j++)
        {
            float U = (float)j / (NumZVerts - 1);
            float VY = NegThickness > 0 ? 1.0f - U : U;
            PolylineVertices.Push(FVector2D(RoadWidth * -1, NegThickness - NegThickness * VY));
            PolylineTexParamU.Push(1.0f - HSample * ((1.0f - U) * UVDir));
        }
    }


    // Add samples to sweep path
    FTransform WorldTransform = GetActorTransform();
    FSplineSamplingParams SampleParams;
    const float SweepPathLength = Spline->GetSplineLength();
    SampleParams.SamplingMode = ESplineSampleMode::CurvatureThreshold;
    SampleParams.CurvatureThreshold = 4.0f;
    SampleParams.StartDistance = MeshClipOffset.X;
    SampleParams.EndDistance   = SweepPathLength - MeshClipOffset.Y;
    SampleParams.ForceMaxTravelDistance = FMath::IsNearlyZero(RoadSplineSamplingParameters.SampleLen) ? -1.0f : RoadSplineSamplingParameters.SampleLen;
    FVector SplineStart = Spline->GetLocationAtDistanceAlongSpline(SampleParams.StartDistance, SWS);
    FVector SplineEnd = Spline->GetLocationAtDistanceAlongSpline(SampleParams.EndDistance, SWS);
    bool bForceLinearEnds = UCityMiscUtils::CheckUnrealEngineVersion(EEngineVersionCompare::GreaterThanOrEqual, FUnrealEngineVersion(5, 4, 0));

    FPlane StartCutPlane = FPlane(SplineStart, 
            Spline->GetDirectionAtDistanceAlongSpline(FMath::Max(SampleParams.StartDistance - 10.0f, 0.0f), SWS));
    FPlane EndCutPlane = FPlane(SplineEnd, 
            Spline->GetDirectionAtDistanceAlongSpline(FMath::Min(SampleParams.EndDistance + 10.0f, SweepPathLength), SWS));

    if (CVar_CityBld_RoadSystem_DebugDraw.GetValueOnAnyThread())
    {
        ::DrawDebugDirectionalArrow(GetWorld(), SplineStart + FVector(0, 0, 50), SplineStart + 200.0f * StartCutPlane.GetNormal() + FVector(0, 0, 50), 500.0f,
                FColor::Red, false, 1.0f, SDPG_World, 15.0f);
        ::DrawDebugDirectionalArrow(GetWorld(), SplineEnd + FVector(0, 0, 50), SplineEnd + 200.0f * EndCutPlane.GetNormal() + FVector(0, 0, 50), 500.0f,
                FColor::Blue, false, 1.0f, SDPG_World, 15.0f);
    }

    UCitySplineAlgorithms::VisitPointsAlongSpline(Spline, 
			(SampleParams.StartDistance >= 0.0f) ? SampleParams.StartDistance : 0.0f, 
			(SampleParams.EndDistance >= 0.0f) ? SampleParams.EndDistance : SweepPathLength, 
			SampleParams, [&](float CurrentDistance)
	{
        float Ik = Spline->GetInputKeyValueAtDistanceAlongSpline(CurrentDistance);
        FTransform Xform = Spline->GetTransformAtDistanceAlongSpline(CurrentDistance, SWS);
        float BankingAngle = 0.0f;
        FTransform XformFixedRotation = GetCorrectedTransformAtDistanceAlongPrimarySpline(CurrentDistance, SWS, BankingAngle);

		SweepPath.Push(XformFixedRotation);
        SweepPathTexParamV.Push(1.0f - CurrentDistance / RoadWidthV2);
        
        FVector Right = XformFixedRotation.TransformVector(RoadWidth * FVector::RightVector);
        FVector Location = XformFixedRotation.GetLocation();
        FVector PointRight = Location + Right;
        FVector PointLeft = Location - Right;

        FQuat RotationAtPoint = WorldTransform.InverseTransformRotation(XformFixedRotation.GetRotation());
        FQuat OrigRotationAtPoint = WorldTransform.InverseTransformRotation(Xform.GetRotation()) * FRotator(0, 0, BankingAngle).Quaternion();
        FVector NextLeft = WorldTransform.InverseTransformPosition(PointLeft);
        FVector NextCenter = WorldTransform.InverseTransformPosition(Location + MeshOffset);
        FVector NextRight = WorldTransform.InverseTransformPosition(PointRight);

        bool bAddLeft = true;
        bool bAddRight = true;
        bool bAtBegin = FMath::IsNearlyEqual(CurrentDistance, SampleParams.StartDistance, 1.0f);
        bool bAtEnd = FMath::IsNearlyEqual(CurrentDistance, SampleParams.EndDistance, 1.0f);
        bool bIsNearBegin = (FVector::Dist(Location, SplineStart) < 200.0f) || (FMath::Abs(CurrentDistance - SampleParams.StartDistance) < 500.0f);
        bool bIsNearEnd = (FVector::Dist(Location, SplineEnd) < 200.0f) ||  (FMath::Abs(CurrentDistance - SampleParams.EndDistance) < 500.0f);

        // This isn't perfect, but addresses some issues with the spline points going weird at the ends of a spline as we sample.
        if ((SweepPath.Num() > 1) && (!bAtBegin && !bAtEnd) && (bIsNearBegin || bIsNearEnd))
        {
            FVector NextLeftTravel = (NextLeft - EdgeLeft.SplineCurve.Position.Points.Last().OutVal).GetUnsafeNormal();
            FVector CenterTravel = (NextCenter - EdgeCenter.SplineCurve.Position.Points.Last().OutVal).GetUnsafeNormal();
            FVector NextRightTravel = (NextRight - EdgeRight.SplineCurve.Position.Points.Last().OutVal).GetUnsafeNormal();
            bAddLeft = FVector::DotProduct(CenterTravel, NextLeftTravel) > 0.05f;
            bAddRight = FVector::DotProduct(CenterTravel, NextRightTravel) > 0.05f;
            if (bIsNearBegin)
            {
                bAddLeft = bAddLeft && 
                    (FVector::DotProduct(StartCutPlane.GetNormal(), NextLeftTravel) > 0.0f) &&
                    (StartCutPlane.PlaneDot(PointLeft) >= 0.0f);
                bAddRight = bAddRight && 
                    (FVector::DotProduct(StartCutPlane.GetNormal(), NextRightTravel) > 0.0f) &&
                    (StartCutPlane.PlaneDot(PointRight) >= 0.0f);
            }
            if (bIsNearEnd)
            {
                bAddLeft = bAddLeft && 
                        (FVector::DotProduct(EndCutPlane.GetNormal(), NextLeftTravel) > 0.0f) &&
                        (EndCutPlane.PlaneDot(PointLeft) <= 0.0f);
                bAddRight = bAddRight && 
                        (FVector::DotProduct(EndCutPlane.GetNormal(), NextRightTravel) > 0.0f) &&
                        (EndCutPlane.PlaneDot(PointRight) <= 0.0f);
            }
            
            if (CVar_CityBld_RoadSystem_DebugDraw.GetValueOnAnyThread())
            {
                ::DrawDebugPoint(GetWorld(), PointLeft + FVector(0, 0, 0), 15.f, bAddLeft ? FColor::Green : FColor::Red, false, 15.0f, SDPG_World);
                ::DrawDebugPoint(GetWorld(), PointRight + FVector(0, 0, 0), 15.f, bAddRight ? FColor::Green : FColor::Red, false, 15.0f, SDPG_World);
            }
        }

        if (bAddLeft)
        {
            EdgeLeft.AddPoint(NextLeft, OrigRotationAtPoint, FVector(1), /* Linear? */ bForceLinearEnds || !(bAtEnd) || Spline->IsClosedLoop());
        }

        EdgeCenter.AddPoint(NextCenter, RotationAtPoint, FVector(1),  /* Linear? */ bForceLinearEnds || !(bAtEnd) || Spline->IsClosedLoop());

        if (bAddRight)
        {
            EdgeRight.AddPoint(NextRight, OrigRotationAtPoint, FVector(1), /* Linear? */ bForceLinearEnds || !(bAtEnd) || Spline->IsClosedLoop());
        }

        return true;
	});
    
    if (ControlSpline->IsClosedLoop())
    {
        SweepPathTexParamV.Push(1.0f);
        EdgeLeft.SplineCurve.Position.bIsLooped = true;
        EdgeCenter.SplineCurve.Position.bIsLooped = true;
        EdgeRight.SplineCurve.Position.bIsLooped = true;
    }

    if (SweepPath.Num() < 2)
    {
        UE_LOG(LogRoadEditor, Log, TEXT("[%s] Swept path is too small, not adding any geometry"), *UKismetSystemLibrary::GetDisplayName(this));
        return;
    }



    FGeometryScriptPrimitiveOptions PrimitiveOptions;
    PrimitiveOptions.PolygroupMode = EGeometryScriptPrimitivePolygroupMode::PerQuad;

    if (!bExperimentalSmartSweep)
    {
        FSplineSpitShineCleanupParameters SpitShineParams;
		SpitShineParams.bAutoCloseLoop = false;
		SpitShineParams.CleanupParams.bRemoveRedundantLinearPoints = false;
        SpitShineParams.CleanupParams.bRemoveMultipointCorners = false;
        SpitShineParams.CleanupParams.bCollapseNearbyPoints = true;
        SpitShineParams.CleanupParams.CollapseRadius = 8.0f;
        SpitShineParams.IntersectionParams.ZHeightThreshold = 50.0f;
        SpitShineParams.CleanupParams.bRemoveQuickReversals = false;
        SpitShineParams.CleanupParams.QuickReversalDistanceThreshold = 10.0f;

		UCitySplineAlgorithms::SpitShineMySplineCurves(EdgeLeft.SplineCurve, SpitShineParams);
        UCitySplineAlgorithms::SpitShineMySplineCurves(EdgeRight.SplineCurve, SpitShineParams);

        UGeometryScriptLibrary_MeshPrimitiveFunctions::AppendSweepPolyline(DynMesh,
            PrimitiveOptions,
            GetActorTransform().Inverse(),
            PolylineVertices,
            SweepPath,
            PolylineTexParamU,
            SweepPathTexParamV,
            ControlSpline->IsClosedLoop(),
            1.0f, 1.0f, 0.0f);
    }
    else
    {
        FAppendSweepPolylineParameters SweepParams;
        SweepParams.PrimitiveOptions = PrimitiveOptions;
        SweepParams.SweepPathSampleParams.ForceMaxTravelDistance = RoadWidthV2;
        SweepParams.SweepPathSampleParams.SelfIntersectionZHeightThreshold = -1.0f;
        SweepParams.SweepPathSampleParams.StartDistance = MeshClipOffset.X;
        SweepParams.SweepPathSampleParams.EndDistance = Spline->GetSplineLength() - MeshClipOffset.Y;
        SweepParams.bAllowCollapsedLoops = false;
        SweepParams.SweepPath = Spline;
        SweepParams.SweepShape = NewObject<UCurveFloat>();
        for (const auto& Vertex : PolylineVertices)
        {
            SweepParams.SweepShape->FloatCurve.AddKey(Vertex.X, Vertex.Y);
        }
        SweepParams.SweepShapeScale = 1.0f;
        UDynamicMesh* Dummy {nullptr};
        FCityKitElementEdge MinEdge;
        FCityKitElementEdge MaxEdge;
        UCitySplineAlgorithms::AppendSweepPolylineToDynamicMeshV2(DynMesh, SweepParams, Dummy, SweepPath, MinEdge, MaxEdge);
        EdgeLeft.SplineCurve = MinEdge.SplineCurve;
        EdgeRight.SplineCurve = MaxEdge.SplineCurve;
        EdgeCenter.SplineCurve = FSplineCurves();
        for (const FTransform& Xform : SweepPath)
        {
            UCitySplineAlgorithms::SplineCurves_AddPoint(EdgeCenter.SplineCurve, Xform.GetLocation());
        }
    }

    // Reverse the LHS edge
    if (!bFIXME_UseReversedEdgeAssignments)
    {
        UCitySplineAlgorithms::ReverseSplineCurves(EdgeLeft.SplineCurve);
    }


    /* TODO, attempt to close the hole will get you "Non-manifold geometry" error */
#if 0
    // Close the hole between first and last vertices
    if (!FMath::IsNearlyZero(NegThickness))
    {
        float HSample = NegThickness / RoadWidthV2;
        float UVDir = NegThickness > 0 ? -1.0f : 1.0f;

        TArray<FIntVector> Tris;
        TArray<FGeometryScriptUVTriangle> UVs;
        for (int i = 0; i < SamplingParameters.NumSamples - 1; i++)
        {
            int NumVertsInRing = (NumYVerts - 1) * 2 + (NumZVerts - 1) * 2;

            int A0 = i * NumVertsInRing;
            int A1 = A0 + NumVertsInRing - 1;
            int B0 = (i + 1) * NumVertsInRing;
            int B1 = B0 + NumVertsInRing - 1;

            Tris.Push(FIntVector(A1, B1, A0));
            Tris.Push(FIntVector(A0, B1, B0));

            //UE_LOG(LogTemp, Log, TEXT("ADD: %d %d %d"), A0, A1, B0);

            float U0 = 0.0f;
            float U1 = (Thickness / RoadWidthV2) * (1.0f - (float)(NumZVerts - 2) / (NumZVerts - 1));
            float V0 = UVSampleLen * i;
            float V1 = UVSampleLen * i - UVSampleLen;

            UVs.Push({ FVector2D(U1, V0), FVector2D(U1, V1), FVector2D(U0, V0) });
            UVs.Push({ FVector2D(U0, V0), FVector2D(U1, V1), FVector2D(U0, V1) });
        }

        FGeometryScriptIndexList IndexList;
        FGeometryScriptTriangleList TriangleList;
        UGeometryScriptLibrary_ListUtilityFunctions::ConvertArrayToTriangleList(Tris, TriangleList);
        //UGeometryScriptLibrary_MeshBasicEditFunctions::AddTrianglesToMesh(DynMesh, TriangleList, IndexList);

        int NumTrisPerRing = ((NumYVerts - 1) * 2 + (NumZVerts - 1) * 2) * 2;
        int NumTrisAll = (SamplingParameters.NumSamples - 1) * (NumTrisPerRing - 2);
        for (int i = 0; i < UVs.Num(); i++)
        {
            int Index = NumTrisAll + i;
            bool bIsValidTriangle = false;
            //UGeometryScriptLibrary_MeshUVFunctions::SetMeshTriangleUVs(DynMesh, 0, Index, UVs[i], bIsValidTriangle);
        }
    }
  #endif

    if (!FMath::IsNearlyZero(NegThickness))
    {
        if (bStartCap)
        {
            MakeEndCapMesh(DynMesh, Spline->GetTransformAtDistanceAlongSpline(MeshClipOffset.X, SWS), true);
        }

        if (bEndCap)
        {
            MakeEndCapMesh(DynMesh, Spline->GetTransformAtDistanceAlongSpline(Spline->GetSplineLength() - MeshClipOffset.Y, SWS));
        }
    }

    ////////////////////////////////////////////////////////////////////////////////////////////////

#if 0
    FRoadNetworkConnection* ConnectionFirst = ConnectedNodes.FindByPredicate([](auto& Connection) { return Connection.Point.IsEqual("Begin"); });
    FRoadNetworkConnection* ConnectionLast = ConnectedNodes.FindByPredicate([](auto& Connection) { return Connection.Point.IsEqual("End"); });

    // Road begin cap
    if (!ConnectionFirst && !ControlSpline->IsClosedLoop() && bRoundedEnds)
    {
        FCityKitElementEdge& EdgeBeginCap = Element->AllocateElementEdge(TEXT("BeginCap"));
        EdgeBeginCap.Tags = Tag_CityBLD_Detail_Edge_Border | Tag_CityBLD_Detail_Edge_Road;

        float Distance = Spline->GetDistanceAlongSplineAtSplinePoint(0);
        FTransform PointTransform = Spline->GetTransformAtDistanceAlongSpline(Distance, SLS);
         
        UDynamicMesh* CircleMesh = MakeCircle({ 0.25f, 0.75f }, RoadWidthV2 * 0.5f, MeshDensity, PointTransform, MeshOffset, &EdgeBeginCap);
        FGeometryScriptMeshSelection AllSelection;
        UGeometryScriptLibrary_MeshSelectionFunctions::CreateSelectAllMeshSelection(CircleMesh, AllSelection);

        UGeometryScriptLibrary_MeshUVFunctions::TranslateMeshUVs(CircleMesh, 0, FVector2D(UVOffset.X + RoadWidthV2 * 0.5f, UVOffset.Y - RoadWidthV2 * 0.5f), AllSelection);
        //UGeometryScriptLibrary_MeshTransformFunctions::TranslateMesh(CircleMesh, MeshOffset);
        UGeometryScriptLibrary_MeshBasicEditFunctions::AppendMesh(DynMesh, CircleMesh, PointTransform);
    }

    // Road end cap
    if (!ConnectionLast && !ControlSpline->IsClosedLoop() && bRoundedEnds)
    {
        FCityKitElementEdge& EdgeEndCap = Element->AllocateElementEdge(TEXT("EndCap"));
        EdgeEndCap.Tags = Tag_CityBLD_Detail_Edge_Border | Tag_CityBLD_Detail_Edge_Road;

        float Distance = Spline->GetDistanceAlongSplineAtSplinePoint(Spline->GetNumberOfSplinePoints() - 1);
        FTransform PointTransform = Spline->GetTransformAtDistanceAlongSpline(Distance, SLS);

        UDynamicMesh* CircleMesh = MakeCircle({ -0.25f, 0.25f }, RoadWidthV2 * 0.5f, MeshDensity, PointTransform, MeshOffset, &EdgeEndCap);

        FGeometryScriptMeshSelection AllSelection;
        UGeometryScriptLibrary_MeshSelectionFunctions::CreateSelectAllMeshSelection(CircleMesh, AllSelection);

        UGeometryScriptLibrary_MeshUVFunctions::TranslateMeshUVs(CircleMesh, 0, FVector2D(UVOffset.X + RoadWidthV2 * 0.5f, UVVPos + UVOffset.Y), AllSelection);
        //UGeometryScriptLibrary_MeshTransformFunctions::TranslateMesh(CircleMesh, MeshOffset);
        UGeometryScriptLibrary_MeshBasicEditFunctions::AppendMesh(DynMesh, CircleMesh, PointTransform);
    }
#endif

    FGeometryScriptMeshSelection SelectionAll;
    FGeometryScriptMeshSelection SelectionTop;
    FGeometryScriptMeshSelection SelectionLeft;
    FGeometryScriptMeshSelection SelectionRight;
    FGeometryScriptMeshSelection SelectionBottom;
    UGeometryScriptLibrary_MeshSelectionFunctions::CreateSelectAllMeshSelection(DynMesh, SelectionAll);

    int NumRingTris = ((NumYVerts - 1) * 2 + (NumZVerts - 1) * 2) * 2;
    auto MakeSelection = [DynMesh, NumRingTris, NumSamples](int Offset, int NumTris, FGeometryScriptMeshSelection& Selection)
        {
            TArray<int> Tris;
            Tris.Reset(NumSamples * NumTris);
            for (int i = 0; i < NumSamples; i++)
            {
                for (int j = 0; j < NumTris; j++)
                {
                    Tris.Push(i * NumRingTris + Offset + j);
                }
            }
            UGeometryScriptLibrary_MeshSelectionFunctions::ConvertIndexArrayToMeshSelection(DynMesh, Tris, EGeometryScriptMeshSelectionType::Triangles, Selection);
        };

    int TrisOffset = 0;
    int NumYTris = (NumYVerts - 1) * 2;
    int NumZTris = (NumZVerts - 1) * 2;

    UGeometryScriptLibrary_MeshMaterialFunctions::EnableMaterialIDs(DynMesh);
    FGeometryScriptGroupLayer GroupLayer;
    int SetPolygroupIDOut;

    if (FMath::IsNearlyZero(NegThickness))
    {
        MakeSelection(0, NumYTris, SelectionTop);
        UGeometryScriptLibrary_MeshMaterialFunctions::SetMaterialIDForMeshSelection(DynMesh, SelectionTop, 0);
        UGeometryScriptLibrary_MeshPolygroupFunctions::SetPolygroupForMeshSelection(DynMesh, GroupLayer, SelectionTop, SetPolygroupIDOut, 0);
    }
    else
    {
        MakeSelection(0, NumYTris, SelectionTop);
        MakeSelection(NumYTris, NumZTris, SelectionRight);
        MakeSelection(NumYTris + NumZTris, NumYTris, SelectionBottom);
        MakeSelection(NumYTris * 2 + NumZTris, NumZTris, SelectionLeft);

        UGeometryScriptLibrary_MeshMaterialFunctions::SetMaterialIDForMeshSelection(DynMesh, SelectionTop, 0);
        UGeometryScriptLibrary_MeshMaterialFunctions::SetMaterialIDForMeshSelection(DynMesh, SelectionLeft, 1);
        UGeometryScriptLibrary_MeshMaterialFunctions::SetMaterialIDForMeshSelection(DynMesh, SelectionRight, 2);
        UGeometryScriptLibrary_MeshMaterialFunctions::SetMaterialIDForMeshSelection(DynMesh, SelectionBottom, 3);

        UGeometryScriptLibrary_MeshPolygroupFunctions::SetPolygroupForMeshSelection(DynMesh, GroupLayer, SelectionTop, SetPolygroupIDOut, 0);
        UGeometryScriptLibrary_MeshPolygroupFunctions::SetPolygroupForMeshSelection(DynMesh, GroupLayer, SelectionLeft, SetPolygroupIDOut, 1);
        UGeometryScriptLibrary_MeshPolygroupFunctions::SetPolygroupForMeshSelection(DynMesh, GroupLayer, SelectionRight, SetPolygroupIDOut, 2);
        UGeometryScriptLibrary_MeshPolygroupFunctions::SetPolygroupForMeshSelection(DynMesh, GroupLayer, SelectionBottom, SetPolygroupIDOut, 3);
    }

    if (!bExperimentalSmartSweep)
    {
        FGeometryScriptCalculateNormalsOptions CalculateNormalsOptions;
        FGeometryScriptSplitNormalsOptions SplitNormalsOptions;
        SplitNormalsOptions.bSplitByOpeningAngle = true;
        SplitNormalsOptions.OpeningAngleDeg = SplitNormalsAngle;
        UGeometryScriptLibrary_MeshNormalsFunctions::ComputeSplitNormals(DynMesh, SplitNormalsOptions, CalculateNormalsOptions);

        if (bFlipNormals)
        {
            UGeometryScriptLibrary_MeshNormalsFunctions::FlipNormals(DynMesh);
        }
    }

    UGeometryScriptLibrary_MeshTransformFunctions::TranslateMesh(DynMesh, MeshOffset);

    ReleaseAllComputeMeshes();
}

FTransform ARoad::GetCorrectedTransformAtDistanceAlongPrimarySpline(float PrimarySplineDistance, ESplineCoordinateSpace::Type CoordinateSpace, float& OutBankingAngle) const
{
    USplineComponent* Spline = GetPrimarySpline();

    float Ik = Spline->GetInputKeyValueAtDistanceAlongSpline(PrimarySplineDistance);
    FTransform Transform = Spline->GetTransformAtDistanceAlongSpline(PrimarySplineDistance, CoordinateSpace);
    FTransform XformFixedRotation = Transform;

    float BankingAngle = 0.0f;
    // Experimental "Banking Angle" support.
    // @FIXME: Street scatter props don't work as expected.
    if (PrimarySegmentsToControlPoints.Contains(FMath::FloorToInt32(Ik)))
    {
        int32 ControlPointA = PrimarySegmentsToControlPoints[FMath::FloorToInt32(Ik)];
        int32 ControlPointB = ControlPointA;
        if (PrimarySegmentsToControlPoints.Contains(FMath::CeilToInt32(Ik)))
        {
            ControlPointB = PrimarySegmentsToControlPoints[FMath::CeilToInt32(Ik)];
        }

        if (ControlSpline->CustomMetadata->PerPointControlData.IsValidIndex(ControlPointA) &&
                ControlSpline->CustomMetadata->PerPointControlData.IsValidIndex(ControlPointB))
        {
            float LerpAlpha = FMath::Fmod(Ik, 1.0f);
            float BankA = ControlSpline->CustomMetadata->PerPointControlData[ControlPointA].BankingAngle;
            float BankB = ControlSpline->CustomMetadata->PerPointControlData[ControlPointB].BankingAngle;
            if (FMath::IsNearlyEqual(BankA, 0.0f))
            {
                LerpAlpha = FMath::Min(2.0f * FMath::Max(LerpAlpha - 0.5f, 0.0f), 1.0f);
            }
            if (FMath::IsNearlyEqual(BankB, 0.0f))
            {
                LerpAlpha = FMath::Min(2.0f * (FMath::Max(LerpAlpha + 0.5f, 0.0f) - 0.5f), 1.0f);
            }
            BankingAngle = FMath::LerpStable(BankA, BankB, LerpAlpha);
        }
    }

    XformFixedRotation.SetRotation(FRotator(Transform.GetRotation().Rotator().Pitch, Transform.GetRotation().Rotator().Yaw, BankingAngle).Quaternion());

#if 0 // IDEA: What if we "lift" the road to accomadate the banked angle?
    float HeightOffset = 0.5f * FMath::Sin(FMath::DegreesToRadians(BankingAngle)) * RoadWidthV2;
    XformFixedRotation.SetLocation(XformFixedRotation.GetLocation() + FVector::UpVector * HeightOffset);
#endif
    OutBankingAngle = BankingAngle;

    return XformFixedRotation;
}

FTransform ARoad::GetCorrectedTransformAtDistanceAlongControlSpline(float ControlSplineDistance, ESplineCoordinateSpace::Type CoordinateSpace, float& OutBankingAngle) const
{
    float Ik = ControlSpline->GetInputKeyValueAtDistanceAlongSpline(ControlSplineDistance);
    FTransform Transform = ControlSpline->GetTransformAtDistanceAlongSpline(ControlSplineDistance, CoordinateSpace);
    FTransform XformFixedRotation = Transform;

    float BankingAngle = 0.0f;
    // Experimental "Banking Angle" support.
    // @FIXME: Street scatter props don't work as expected.
    {
        int32 ControlPointA = FMath::FloorToInt32(Ik);
        int32 ControlPointB = FMath::CeilToInt32(Ik);
        float LerpAlpha = FMath::Fmod(Ik, 1.0f);
        float BankA = ControlSpline->CustomMetadata->PerPointControlData[ControlPointA].BankingAngle;
        float BankB = ControlSpline->CustomMetadata->PerPointControlData[ControlPointB].BankingAngle;
        if (FMath::IsNearlyEqual(BankA, 0.0f))
        {
            LerpAlpha = FMath::Min(2.0f * FMath::Max(LerpAlpha - 0.5f, 0.0f), 1.0f);
        }
        if (FMath::IsNearlyEqual(BankB, 0.0f))
        {
            LerpAlpha = FMath::Min(2.0f * (FMath::Max(LerpAlpha + 0.5f, 0.0f) - 0.5f), 1.0f);
        }
        BankingAngle = FMath::LerpStable(BankA, BankB, LerpAlpha);
    }

    XformFixedRotation.SetRotation(FRotator(Transform.GetRotation().Rotator().Pitch, Transform.GetRotation().Rotator().Yaw, BankingAngle).Quaternion());

#if 0 // IDEA: What if we "lift" the road to accomadate the banked angle?
    float HeightOffset = 0.5f * FMath::Sin(FMath::DegreesToRadians(BankingAngle)) * RoadWidthV2;
    XformFixedRotation.SetLocation(XformFixedRotation.GetLocation() + FVector::UpVector * HeightOffset);
#endif
    OutBankingAngle = BankingAngle;

    return XformFixedRotation;
}

UDynamicMesh* ARoad::MakeCircleMesh(
    FVector2D Range,
    float Radius,
    FVector2D Density,
    const FTransform& Transform,
    const FVector& Offset,
    float UVVPos,
    FCityKitElementEdge* EdgeRef)
{

    const float CircleMeshDensityMultiplier = 0.05f;

    //FTransform DbgDrawTx = PointTransform * GetActorTransform();

    UDynamicMesh* DMesh = AllocateComputeMesh();
    TArray<FVector> Verts;
    TArray<FIntVector> Tris;
    TArray<FGeometryScriptUVTriangle> UVs;

    FVector Fwd = FVector::ForwardVector.RotateAngleAxis(Range.X * 360, FVector::UpVector);

    FRotator R0(0, Range.X * 360, 0);
    FRotator R1(0, Range.Y * 360, 0);
    float Angle = Range.Y - Range.X;
    float Degrees = Angle * 360;
    int TurnSteps = Degrees * (Density.X * CircleMeshDensityMultiplier);
    int BeamSteps = FMath::CeilToInt(Density.Y * 0.5);
    BeamSteps = FMath::Max(1, BeamSteps);
    Density.Y = FMath::Max(1.0, Density.Y);

    for (int i = 0; i <= TurnSteps; i++)
    {
        FRotator RDelta0 = UKismetMathLibrary::RLerp(R0, R1, (float)i / TurnSteps, false);

        FVector Dir = RDelta0.Vector();

        float BeamLen = 0;
        for (int j = 0; j <= BeamSteps; j++)
        {
            //FVector Vert = Dir * (j / Density.Y) * Radius;
            // This is to match the road mesh                
            float SegLen = FMath::Min(Radius, (Radius * 2) / Density.Y);
            if (j == 0 && BeamSteps != 1 && (int)Density.Y % 2)
            {
                SegLen = SegLen * 0.5;
            }

            FVector Vert = Dir * BeamLen;
            BeamLen += SegLen;
            Verts.Push(Vert);

            if ((EdgeRef != nullptr) && (j == BeamSteps))
            {
                EdgeRef->AddPoint(Transform.TransformPosition(Vert + Offset));
            }

            //UKismetSystemLibrary::DrawDebugPoint(GetWorld(), DbgDrawTx.TransformPosition(Vert), 10, FColor::White, 1000.0f);

            if (i < TurnSteps && j < BeamSteps)
            {
                int BeamA = i * (BeamSteps + 1) + j;
                int BeamB = (i + 1) * (BeamSteps + 1) + j;

                Tris.Push(FIntVector(BeamA + 0, BeamB + 0, BeamA + 1));
                Tris.Push(FIntVector(BeamB + 0, BeamB + 1, BeamA + 1));
            }
        }
    }

    if (!Verts.IsEmpty())
    {
        FGeometryScriptVectorList VectorList;
        FGeometryScriptIndexList IndexList;
        UGeometryScriptLibrary_ListUtilityFunctions::ConvertArrayToVectorList(Verts, VectorList);
        UGeometryScriptLibrary_MeshBasicEditFunctions::AddVerticesToMesh(DMesh, VectorList, IndexList);

        FGeometryScriptTriangleList TriangleList;
        UGeometryScriptLibrary_ListUtilityFunctions::ConvertArrayToTriangleList(Tris, TriangleList);
        UGeometryScriptLibrary_MeshBasicEditFunctions::AddTrianglesToMesh(DMesh, TriangleList, IndexList);

        FTransform UVTransform(FRotator(0, 270, 0).Quaternion(), FVector(UVOffset.X, UVOffset.Y, 0.0));

        FGeometryScriptMeshSelection AllSelection;
        UGeometryScriptLibrary_MeshSelectionFunctions::CreateSelectAllMeshSelection(DMesh, AllSelection);

        UGeometryScriptLibrary_MeshUVFunctions::SetMeshUVsFromPlanarProjection(DMesh, 0, UVTransform, AllSelection);
        UGeometryScriptLibrary_MeshUVFunctions::ScaleMeshUVs(DMesh, 0, UVScale / RoadWidthV2, FVector2D(Radius * -1, 0), AllSelection);

        FGeometryScriptCalculateNormalsOptions CalculateNormalsOptions;
        FGeometryScriptSplitNormalsOptions SplitNormalsOptions;
        SplitNormalsOptions.bSplitByOpeningAngle = true;
        SplitNormalsOptions.OpeningAngleDeg = 90.0f;
        UGeometryScriptLibrary_MeshNormalsFunctions::ComputeSplitNormals(DMesh, SplitNormalsOptions, CalculateNormalsOptions);

    }


    return DMesh;
};

void ARoad::TriggerModified()
{
    TArray<FOnRoadNodeModified> Listeners = ModifiedListeners;
    for (const auto& Listener : Listeners)
    {
        Listener.ExecuteIfBound(this);
    }
}

void ARoad::TryMigrateData()
{
    if (!bDataMigrated)
    {
        if (PerformDataMigration())
        {
            UE_LOG(LogRoadEditor, Log, TEXT("[Data Migration] %s had data to migrate, please resave your map"), *UKismetSystemLibrary::GetDisplayName(this));
            MarkPackageDirty();
        }
        bDataMigrated = true;
    }
}

void ARoad::Transact()
{
    UKismetSystemLibrary::TransactObject(this);
}

void ARoad::PostInitProperties()
{
    Super::PostInitProperties();
    if (bClearPointsOnSpawn)
    {
        ControlSpline->ClearSplinePoints();
        bClearPointsOnSpawn = false;
    }
}

void ARoad::PostActorCreated()
{
    Super::PostActorCreated();
}

void ARoad::PostRegisterAllComponents()
{
    Super::PostRegisterAllComponents();

    USplineComponent* Spline = GetPrimarySpline();
    if (!Spline)
    { 
        return;
    }
    
    // If we don't have a ControlSpline on the road
    int NumControlPoints = ControlSpline->GetNumberOfSplinePoints();
    int NumSplinePoints = Spline->GetNumberOfSplinePoints();
    if (NumSplinePoints && !NumControlPoints)
    {
        for (int i = 0; i < Spline->GetNumberOfSplinePoints(); i++)
        {
            FSplinePoint Point = URoadUtilityLibrary::GetSplinePoint(Spline, i, SWS);

            ControlSpline->AddSplinePoint(Point.Position, SWS);
            ControlSpline->SetTangentsAtSplinePoint(i, Point.ArriveTangent, Point.LeaveTangent, SWS, true);
            ControlSpline->SetSplinePointType(i, Point.Type, true);
        }
    }
    else if (!NumSplinePoints && !NumControlPoints)
    {
        ControlSpline->AddSplinePoint(FVector(0.0f, 0.0f, 0.0f), SLS);
        ControlSpline->AddSplinePoint(FVector(1000.0f, 0.0f, 0.0f), SLS);
    }
}

void ARoad::PostInitializeComponents()
{
    Super::PostInitializeComponents();

    UCitySplineAlgorithms::SanitizeSplineComponent(ControlSpline);
    UCitySplineAlgorithms::SanitizeSplineComponent(GetPrimarySpline());

    /*if (USplineComponent * Spline = GetPrimarySpline())
    {
        Spline->SetVisibility(bShowPrimerySpline);
    }*/
}

void ARoad::Destroyed()
{
    // Disconnect this actor from things that rely on it
    if (!GetName().StartsWith("REINST_"))
    {
        TGuardValue<bool> AutoRestore(GAllowActorScriptExecutionInEditor, true);
        DestroyModules();

        TArray<FRoadNetworkConnection> CopiedConnections = ConnectedNodes;
        for (const auto& Connection: CopiedConnections)
        {            
            if (IsValid(Connection.Node))
            {
                if (UKismetSystemLibrary::DoesImplementInterface(Connection.Node, URoadNodeInterface::StaticClass()))
                {
                    UE_LOG(LogTemp, Error, TEXT("%s"), *Connection.Node->GetName());

                    UKismetSystemLibrary::TransactObject(Connection.Node);
                    Execute_RoadNode_Disconnect(this, Connection.Point);
                }
                if (UCityKitElementComponent* ElementComp = Connection.Node->FindComponentByClass<UCityKitElementComponent>())
                {
                    /// @TODO: Something we can do here? Like get notified when this road dies?
                }
            }
        }
        ConnectedNodes.Empty();

        // Demolish my stuff
        if (UObject* Implementor = UCityKitElementUtils::FindCityKitElementImplementor(this))
        {
            ICityKitElementInterface::Execute_CityKitElement_Demolish(Implementor);
        }
    }

    Super::Destroyed();
}

void ARoad::FixupModulesParams()
{
    /// @FIXME: Temp (delete later)
    // Migrate old modules to new format
    if ((ModulesParams.Classes.Num() > 0) || (ModulesParams.Positions.Num() > 0))
    {
        for (int32 Idx = 0; Idx < ModulesParams.Classes.Num(); Idx += 1)
        {
            FSpawnModuleDesc& NewDesc = ModulesParams.ModulesToSpawn.AddDefaulted_GetRef();
            NewDesc.ModuleClass = ModulesParams.Classes[Idx];
            if (ModulesParams.Positions.IsValidIndex(Idx))
            {
                NewDesc.Position = (ERoadModulePosition)ModulesParams.Positions[Idx];
            }

            if (Modules.IsValidIndex(Idx))
            {
                NewDesc.SpawnedModules.Add(Modules[Idx]);
            }
        }

        ModulesParams.Classes.Empty();
        ModulesParams.Positions.Empty();
        MarkPackageDirty();
    }
}

void ARoad::SpawnModules(bool bDestroyFirst)
{
    FixupModulesParams();

    if (bDestroyFirst)
    {
        DestroyModules();
    }

    UWorld* World = GetWorld();
    USplineComponent* Spline = GetPrimarySpline();

    TArray<AActor*> SavedModules = Modules;
    Modules.Empty();

    for (FSpawnModuleDesc& Descriptor : ModulesParams.ModulesToSpawn)
    {
        for (int32 MIdx = 0; MIdx < Descriptor.SpawnedModules.Num(); MIdx += 1)
        {
            if (!Descriptor.SpawnedModules[MIdx].IsValid())
            {
                Descriptor.SpawnedModules.RemoveAt(MIdx);
                MIdx -=1;
            }
        }
    }

    for (FSpawnModuleDesc& Descriptor : ModulesParams.ModulesToSpawn)
    {
        if (IsValid(Descriptor.ModuleClass))
        {
            ARoadModule* DefaultModule = Descriptor.ModuleClass->GetDefaultObject<ARoadModule>();
            if (DefaultModule->bIsBridgeModule && !ModulesParams.bSpawnBridges)
            {
                //UE_LOG(LogTemp, Warning, TEXT("Can't spawn bridge module, - bridge generation disabled for %s"), *GetName());
                Modules.Add(nullptr);
                continue;
            }

            FActorSpawnParameters SpawnParameters;
            SpawnParameters.Owner = this;
            ARoadModule* UsedModule = nullptr;
            if (Descriptor.SpawnedModules.IsValidIndex(0) && IsValid(Descriptor.SpawnedModules[0].Get()) && Descriptor.SpawnedModules[0]->IsA(Descriptor.ModuleClass))
            {
                UsedModule = Descriptor.SpawnedModules[0].Get();
            }
            else if (ARoadModule* NewModule = World->SpawnActor<ARoadModule>(Descriptor.ModuleClass, GetActorLocation(), GetActorRotation()))
            {
                UsedModule = NewModule;
                Descriptor.SpawnedModules.Add(NewModule);
                NewModule->Parent = this;
            }

            if (UCityKitElementComponent* ElementComp = UsedModule->FindComponentByClass<UCityKitElementComponent>())
            {
                ElementComp->ElementParent = this;
            }
            Modules.Add(UsedModule);

            UKismetSystemLibrary::TransactObject(UsedModule);
            if (USplineComponent* ModuleSpline = Cast<USplineComponent>(UsedModule->GetComponentByClass(USplineComponent::StaticClass())))
            {
                ModuleSpline->ClearSplinePoints();
            }
        }
        else
        {
            Modules.Add(nullptr);
        }
    }

    // Destroy modules that are no longer referenced
    TArray<AActor*> DeadModules = TSet<AActor*>(SavedModules).Difference(TSet<AActor*>(Modules)).Array();
    for (AActor* DeadModule : DeadModules)
    {
        UCityKitElementUtils::SafeDeleteActor(DeadModule);
    }
    
    UCityKitElementUtils::TryForceRunConstructionScipts(Modules);
    UpdateModules();
}

void ARoad::UpdateModules()
{
    FixupModulesParams();

    USplineComponent* PrimeSpline = GetPrimarySpline();
    if (!PrimeSpline)
    {
        return;
    }

    const TMap<ERoadModulePosition, FName> SideToEdgeName = {
        { ERoadModulePosition::Left, bFIXME_UseReversedEdgeAssignments ? TEXT("RHS") : TEXT("LHS")},
        { ERoadModulePosition::Right, bFIXME_UseReversedEdgeAssignments ? TEXT("LHS") : TEXT("RHS")},
        { ERoadModulePosition::Center, TEXT("CenterLine")},
    };

    for (int32 Idx = 0; Idx < ModulesParams.ModulesToSpawn.Num(); Idx += 1)
    {
        const FSpawnModuleDesc& Descriptor = ModulesParams.ModulesToSpawn[Idx];
        if (!Descriptor.SpawnedModules.IsValidIndex(0) || !IsValid(Descriptor.SpawnedModules[0].Get()) || !SideToEdgeName.Contains(Descriptor.Position))
        {
            continue;
        }
        ARoadModule* Module = Descriptor.SpawnedModules[0].Get();
        Module->SetActorLocation(GetActorLocation());
        Module->ModulePosition = Descriptor.Position;
        if (USplineComponent* ModuleSpline = Cast<USplineComponent>(Module->GetComponentByClass(USplineComponent::StaticClass())))
        {
            FName DesiredName = SideToEdgeName[Descriptor.Position];
            if (const FCityKitElementEdge* EdgeRef = Element->ElementEdges.FindByPredicate([=](const FCityKitElementEdge& E) { return E.Id == DesiredName; }))
            {
                Module->SplineOffset = FVector(0.0f, 0.0f, 0.0f);
                Module->ModuleEdgeId = EdgeRef->Id;
                Module->ModuleEdgeTags = EdgeRef->Tags;
                UCitySplineAlgorithms::SetSplineCurvesOnComponent(ModuleSpline, EdgeRef->SplineCurve);
            }
        }
    }

    UCityKitElementUtils::TryForceRunConstructionScipts(Modules);
}

void ARoad::DestroyModules()
{
    for (FSpawnModuleDesc& Descriptor : ModulesParams.ModulesToSpawn)
    {
        for (auto ModuleRef : Descriptor.SpawnedModules)
        {
            if (ModuleRef.IsValid())
            {
                UCityKitElementUtils::SafeDeleteActor(ModuleRef.Get());
            }
        }

        Descriptor.SpawnedModules.Empty();
    }

    for (int32 i = 0; i < Modules.Num(); i++)
    {
        if (IsValid(Modules[i]))
        {
            Modules[i]->Destroy();
        }
    }
    Modules.Reset();
}

#if WITH_EDITOR
void ARoad::PostEditMove(bool bFinished)
{
    //UE_LOG(LogTemp, Log, TEXT("PostEditMove"));    

    bUpdateModules = bFinished;
    for (int i = 0; i < Modules.Num(); i++)
    {
        if (IsValid(Modules[i]))
        {
            Modules[i]->SetIsTemporarilyHiddenInEditor(!bFinished);
            /// @FIXME: When you modify a spline point it will call this with bFinished=false and never do it with true
            if (!UCityKitElementUtils::UserIsDraggingGizmoInViewport())
            {
                Modules[i]->SetIsTemporarilyHiddenInEditor(false);
            }
        }
    }

    TGuardValue<bool> AutoRestore(GAllowActorScriptExecutionInEditor, true);
    Super::PostEditMove(bFinished);

    if (IsValid(ControlSpline) && ControlSpline->GetNumberOfSplinePoints() <= 1)
    {
        UE_LOG(LogRoadEditor, Warning, TEXT("%s has %d spline points... auto-deleting"), *UKismetSystemLibrary::GetDisplayName(this), ControlSpline->GetNumberOfSplinePoints());
        Destroy();
    }
}

void ARoad::PostEditChangeChainProperty(FPropertyChangedChainEvent& PropertyChangedEvent)
{
    Super::PostEditChangeChainProperty(PropertyChangedEvent);
}

void ARoad::PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent)
{
    TGuardValue<bool> AutoRestore(GAllowActorScriptExecutionInEditor, true);

    Super::PostEditChangeProperty(PropertyChangedEvent);

    FName PropName = PropertyChangedEvent.GetPropertyName();
    if (PropName.IsEqual("bLockPrimarySpline"))
    {
        USplineComponent* Spline = GetPrimarySpline();
        if (Spline)
        {
            Spline->bModifiedByConstructionScript = bLockPrimarySpline;
            RebuildPrimarySpline(GetPrimarySpline());
        }
    }

    if (PropName.IsEqual("RoadPresetOverride"))
    {
        OnRoadPresetChanged();
    }

    if (PropName.IsEqual("SplineCurves"))
    {
        RebuildMesh(true);
    }
}

bool ARoad::Modify(bool bAlwaysMarkDirty)
{
    //UE_LOG(LogTemp, Log, TEXT("Modify"));

    if (ControlSpline)
    {
        ControlSpline->Modify(bAlwaysMarkDirty);
    }

    for (AActor* Module : Modules)
    {
        if (IsValid(Module))
        {
            Module->Modify(bAlwaysMarkDirty);
        }
    }

    Super::Modify(bAlwaysMarkDirty);
    if (bAlwaysMarkDirty)
    {
        TriggerModified();
    }
    
    return true;
}

#endif

void ARoad::OnControlSplineMetaDataChanged(FRoadControlSplinePointData& PointData, FPropertyChangedEvent& PropertyChangedEvent)
{
    //UE_LOG(LogTemp, Log, TEXT("OnControlSplineMetaDataChanged"));

    FName PropName = PropertyChangedEvent.GetPropertyName();
    if (PropName.IsEqual("PerPointControlData"))
    {
        RebuildMesh();
    }

    return;
}

void ARoad::AppendRoad(const ARoad* Road, bool bEnd, bool bReverseControlData)
{
    URoadUtilityLibrary::AppendSpline(ControlSpline, Road->ControlSpline, bEnd, true);

    TArray<FRoadControlSplinePointData>& ControlData1 = ControlSpline->CustomMetadata->PerPointControlData;
    TArray<FRoadControlSplinePointData> ControlData2 = Road->ControlSpline->CustomMetadata->PerPointControlData;

    if (bReverseControlData)
    {
        Algo::Reverse(ControlData2);
    }

    int NumPoints1 = ControlData1.Num();
    int NumPoints2 = ControlData2.Num();
    int InsertPos = bEnd ? NumPoints1 : 0;

    ControlData1.Insert(ControlData2, InsertPos);

    CleanupSplineMetaData();
}

void ARoad::UpdateRoadSplineSamplingParameters()
{
    RoadSplineSamplingParameters = { 0, 0.0f };

    USplineComponent* Spline = GetPrimarySpline();
    check(Spline)
    
    float SplineLen = Spline->GetSplineLength();
    if (!FMath::IsNearlyZero(SplineLen))
    {
        float DistanceToSample = std::fmax(0.0f, SplineLen - MeshClipOffset.X - MeshClipOffset.Y);
        int NumSamples = FMath::Min(ceil(MeshDensity.X * DistanceToSample * 0.001f), MAX_SPLINE_SAMPLES);
        float SampleLen = DistanceToSample / std::max(1, NumSamples - 1);
        RoadSplineSamplingParameters = { NumSamples, SampleLen };
    }    
}

FRoadSplineSamplingParameters ARoad::GetRoadSplineSamplingParameters() const
{
    return RoadSplineSamplingParameters;
}

float ARoad::GetSplineDistanceAtSample(int32 Index)
{
    return Index * RoadSplineSamplingParameters.SampleLen + MeshClipOffset.X;
}

int32 ARoad::GetSplineSampleIndexAtDistance(float Distance)
{
    return std::floorf(Distance / (RoadSplineSamplingParameters.NumSamples * RoadSplineSamplingParameters.SampleLen));
}

bool ARoad::IsEndConnected(bool bEnd)
{
    for (FRoadNetworkConnection& Connection : ConnectedNodes)
    {        
        if (bEnd && Connection.Point.IsEqual("End"))
        {
            return true;
        }
        if (!bEnd && Connection.Point.IsEqual("Begin"))
        {
            return true;
        }
    }
    return false;
}

bool ARoad::IsCircularTurn(float Ik, int& TurnPointIndex)
{
    TurnPointIndex = -1;
    int PrimeSplineSegment = FMath::Floor(Ik);
    if (PrimarySplineTurnSegments.Contains(PrimeSplineSegment))
    {
        TurnPointIndex = PrimarySplineTurnSegments[PrimeSplineSegment];
        if (ControlSpline->CustomMetadata)
        {
            TArray<FRoadControlSplinePointData>& PointData = ControlSpline->CustomMetadata->PerPointControlData;
            if (PointData.IsValidIndex(TurnPointIndex))
            {
                return PointData[TurnPointIndex].bIsTurn;
            }
        }
    }
    return false;
};

void ARoad::SetMeshClipOffset(FVector Location, bool bIsEdgeOfDeadZone, bool RoadEnd)
{
    if (USplineComponent* PrimeSpline = GetPrimarySpline())
    {
        // Flush our Primary before doing an operation on it.
        if (bGeneratedMeshRebuildPending || bTotalRebuildPending)
        {
            RebuildPrimarySpline(PrimeSpline, 0.0f);
        }

        float Ik = PrimeSpline->FindInputKeyClosestToWorldLocation(Location);
        float Distance = PrimeSpline->GetDistanceAlongSplineAtSplineInputKey(Ik);
        /// @FIXME: The clip offset is not being set correctly...
        //if (bIsEdgeOfDeadZone)
        //{
        //   Distance = PrimeSpline->GetDistanceAlongSplineAtSplinePoint(RoadEnd ? (PrimeSpline->GetNumberOfSplinePoints() - 2) : 1);
        //}

        if (RoadEnd)
        {
            MeshClipOffset.Y = PrimeSpline->GetSplineLength() - Distance;
        }
        else
        {
            MeshClipOffset.X = Distance;
        }

        UE_LOG(LogRoadEditor, Verbose, TEXT("%s [SetMeshClipOffset(XYZ, RoadEnd=%d)] Ik=%.2f, Dist=%.2f, Clip=<%.2f,%.2f>, Len=%.2f"), 
                *UKismetSystemLibrary::GetDisplayName(this), (int32)RoadEnd, Ik, Distance, MeshClipOffset.X, MeshClipOffset.Y, PrimeSpline->GetSplineLength());
    }    
}

void ARoad::FlushSnapPointStates()
{
    TArray<FRoadControlSplinePointData>& PerPointControlData = ControlSpline->CustomMetadata->PerPointControlData;
    if (PerPointControlData.Num() > 0)
    {
        bSnapPointsSet[0] = PerPointControlData[0].bIsSnapPoint && (PerPointControlData[0].SnapId == TEXT("Begin"));
        bSnapPointsSet[1] = PerPointControlData.Last().bIsSnapPoint && (PerPointControlData.Last().SnapId == TEXT("End"));
    }
    else
    {
        bSnapPointsSet = { false, false };
    }
}

void ARoad::SetSnapPointOnRoad(FVector SourceWorldLocation, FVector TargetWorldLocation, FVector TargetWorldDirection, bool bIsEdgeOfDeadZone, bool bAtEnd)
{
    int NumPoints = ControlSpline->GetNumberOfSplinePoints();
    if (NumPoints < 2)
    {
        UE_LOG(LogRoadEditor, Warning, TEXT("[%s] Not enough spline points (%d) to set a snap point; ignoring..."), 
                *UKismetSystemLibrary::GetDisplayName(this), NumPoints);
        return;
    }

    UE_LOG(LogRoadEditor, Verbose, TEXT("[%s] Setting up snap point (we have %d spline points)"),
                        *UKismetSystemLibrary::GetDisplayName(this), ControlSpline->GetNumberOfSplinePoints());

    CleanupSplineMetaData();

    TArray<FRoadControlSplinePointData>& PerPointControlData = ControlSpline->CustomMetadata->PerPointControlData;
    FlushSnapPointStates();
    bool bExistingSnapPoint = bSnapPointsSet[bAtEnd ? 1 : 0];

    // Destructively modify this spline and make sure the last point is at the center of
    if (bIsEdgeOfDeadZone)
    {
        float DeadZoneRadius = FVector::Distance(TargetWorldLocation, SourceWorldLocation);
        UE_LOG(LogRoadEditor, Verbose, TEXT("[%s] [SetSnapPointOnRoad] Attempting to adjust spline to meet dead zone of radius %.2f"),
                    *UKismetSystemLibrary::GetDisplayName(this), DeadZoneRadius);

        if (DeadZoneRadius > 1e9f)
        {
            UE_LOG(LogRoadEditor, Error, TEXT("[%s] [SetSnapPointOnRoad] Radius is way too large... something went wrong generating the snap point location"),
                    *UKismetSystemLibrary::GetDisplayName(this));
            return;
        }
        
        if (CVar_CityBld_RoadSystem_DebugDraw.GetValueOnAnyThread())
        {
            ::DrawDebugDirectionalArrow(GetWorld(), SourceWorldLocation + FVector(0,0,50), TargetWorldLocation + FVector(0,0,50), 500.0f, 
                    FColor::Magenta, false, 1.0f, SDPG_World, 15.0f);
        }

        // Move the end point to the source location.
        int32 CapIndex = bAtEnd ? NumPoints - 1 : 0;
        ControlSpline->SetLocationAtSplinePoint(CapIndex, SourceWorldLocation, SWS, /* Update? */ false);

        // Find where on the spline the dead zone first ends. 
        FSplineSamplingParams SampleParams;
        SampleParams.SamplingMode = ESplineSampleMode::CurvatureThreshold;
        SampleParams.ForceMaxTravelDistance = 100.0f;
        SampleParams.SamplingDistance *= bAtEnd ? -1.0f : 1.0f; // Run this backwards if we are at the end
        float CutDistance = 0.0f;
	    UCitySplineAlgorithms::VisitPointsAlongSpline(ControlSpline, 
                /* Start */ bAtEnd ? ControlSpline->GetSplineLength() : 0.0f,
                /* End   */ bAtEnd ? 0.0f : ControlSpline->GetSplineLength(),
			    SampleParams, [&](float CurrentDistance)
	    {
		    FVector CurrentLocation = ControlSpline->GetLocationAtDistanceAlongSpline(CurrentDistance, SWS);
            CutDistance = CurrentDistance;
		    float DistToDeadZoneCenterSq = FVector::DistSquared(CurrentLocation, SourceWorldLocation);
            if (DistToDeadZoneCenterSq >= (DeadZoneRadius * DeadZoneRadius))
            {
                return false;
            }

            return true;
	    });

        float InputKey = ControlSpline->GetInputKeyValueAtDistanceAlongSpline(CutDistance);
        int32 InsertIndex = FMath::CeilToInt32(InputKey);
        
        UE_LOG(LogRoadEditor, Verbose, TEXT("[%s] [SetSnapPointOnRoad] CutDistance=%.2f, InputKey=%.2f, InsertIndex=%d, DirectionWS=<%.2f,%.2f,%.2f>"),
                    *UKismetSystemLibrary::GetDisplayName(this), CutDistance, InputKey, InsertIndex, 
                    TargetWorldDirection.X, TargetWorldDirection.Y, TargetWorldDirection.Z);

        ControlSpline->AddSplinePointAtIndex(TargetWorldLocation, InsertIndex, SWS, true);
        ControlSpline->SetSplinePointType(InsertIndex, ESplinePointType::Linear, true);
        
        FName TargetSnapId = bAtEnd ? TEXT("End") : TEXT("Begin");
        // Ensure that the second-to-last point is marked as a Joint
        if (PerPointControlData.IsValidIndex(InsertIndex))
        {
            FRoadControlSplinePointData& ControlPointData = PerPointControlData[InsertIndex];
            ControlPointData.bIsTurn = true;
            ControlPointData.bIsSnapJoint = true;
            ControlPointData.SnapId = TargetSnapId;
        }

        // Delete all of the points between InsertIndex and the new CapIndex
        bool bRemovedExistingSnapPoint = !bExistingSnapPoint;
        CapIndex = bAtEnd ? ControlSpline->GetNumberOfSplinePoints() - 1 : 0;
        int32 PointsToRemove = FMath::Max(FMath::Abs(CapIndex - InsertIndex) - 1, 0);
        int32 RemoveIndex = FMath::Min(CapIndex, InsertIndex) + 1;
        UE_LOG(LogRoadEditor, Verbose, TEXT("[%s] Removing %d control points from (%d,%d) in dead zone while setting snap point"),
                    *UKismetSystemLibrary::GetDisplayName(this), PointsToRemove, InsertIndex, CapIndex);
        bool bSnapPointSwap = false;
        int32 PointsActuallyRemoved = 0;
        if ((RemoveIndex > 0) && (RemoveIndex < ControlSpline->GetNumberOfSplinePoints() - 1))
        {
            while (PointsToRemove > 0)
            {
                PointsToRemove -= 1;
                if (PerPointControlData.IsValidIndex(RemoveIndex))
                {
                    if (PerPointControlData[RemoveIndex].bIsSnapJoint)
                    {
                        if (PerPointControlData[RemoveIndex].SnapId != TargetSnapId)
                        {
                            UE_LOG(LogRoadEditor, Verbose, TEXT("[%s] Snap points pass one another! We need to fix this up..."),
                                    *UKismetSystemLibrary::GetDisplayName(this));
                            bSnapPointSwap = true;
                            break;
                        }
                        bRemovedExistingSnapPoint = true;
                    }
                }
                ControlSpline->RemoveSplinePoint(RemoveIndex);
                PointsActuallyRemoved += 1;
            }
        }

        if (!bRemovedExistingSnapPoint)
        {
            for (int32 RIdx = 0; RIdx < ControlSpline->GetNumberOfSplinePoints(); RIdx += 1)
            {
                if ((RIdx == InsertIndex) || !PerPointControlData.IsValidIndex(RIdx))
                {
                    continue;
                }
                if (PerPointControlData[RIdx].bIsSnapJoint && (PerPointControlData[RIdx].SnapId == TargetSnapId))
                {
                    ControlSpline->RemoveSplinePoint(RIdx);
                    bRemovedExistingSnapPoint = true;
                    PointsActuallyRemoved += 1;
                }
            }
        }

        UE_LOG(LogRoadEditor, Verbose, TEXT("[%s] ... %d control points were actually removed (existing snap was removed? %d)"),
                    *UKismetSystemLibrary::GetDisplayName(this), PointsActuallyRemoved, (int32)bRemovedExistingSnapPoint);
        
        if (bSnapPointSwap)
        {
            int32 NewPointIdx = bAtEnd ? RemoveIndex - 1 : RemoveIndex + 1;
            int32 OtherPointIdx = RemoveIndex;
            FSplinePoint NewPoint = ControlSpline->GetSplinePointAt(NewPointIdx, SLS);
            FSplinePoint OldPoint = ControlSpline->GetSplinePointAt(OtherPointIdx, SLS);

            UE_LOG(LogRoadEditor, Verbose, TEXT("[%s] Swapped control points %d and %d"),
                    *UKismetSystemLibrary::GetDisplayName(this), NewPointIdx, OtherPointIdx);
            
            ControlSpline->SetLocationAtSplinePoint(NewPointIdx, OldPoint.Position, SLS, false);
            ControlSpline->SetRotationAtSplinePoint(NewPointIdx, OldPoint.Rotation, SLS, false);
            ControlSpline->SetScaleAtSplinePoint(NewPointIdx, OldPoint.Scale, SLS);
            ControlSpline->SetTangentsAtSplinePoint(NewPointIdx, OldPoint.ArriveTangent, OldPoint.LeaveTangent, SLS, false);
            ControlSpline->SetSplinePointType(NewPointIdx, OldPoint.Type, false);

            ControlSpline->SetLocationAtSplinePoint(OtherPointIdx, NewPoint.Position, SLS, false);
            ControlSpline->SetRotationAtSplinePoint(OtherPointIdx, NewPoint.Rotation, SLS, false);
            ControlSpline->SetScaleAtSplinePoint(OtherPointIdx, NewPoint.Scale, SLS);
            ControlSpline->SetTangentsAtSplinePoint(OtherPointIdx, NewPoint.ArriveTangent, NewPoint.LeaveTangent, SLS, false);
            ControlSpline->SetSplinePointType(OtherPointIdx, NewPoint.Type, false);
            
            ControlSpline->UpdateSpline();
        }

        // See if any points afterwards are too close together to this point.
        int32 RequiredMinPoints = bSnapPointsSet[bAtEnd ? 0 : 1] ? 4 : 3;
        if ((ControlSpline->GetNumberOfSplinePoints() > RequiredMinPoints) && !bSnapPointSwap)
        {
            const float SafetyZone = 300.0f;
            int32 OtherCapIndex = bAtEnd ? 1 : ControlSpline->GetNumberOfSplinePoints() - 2;
            int32 ExtraPointsRemoved = 0;
            for (int32 Idx = InsertIndex + (bAtEnd ? -1 : 1); (Idx != OtherCapIndex) && (Idx > 0) && (Idx < ControlSpline->GetNumberOfSplinePoints() - 1); Idx += (bAtEnd ? -1 : 1))
            {
                float DistToPointSq = FVector::DistSquared(ControlSpline->GetLocationAtSplinePoint(Idx, SWS), TargetWorldLocation);
                bool bTooClose = (DistToPointSq < (SafetyZone * SafetyZone));
                if (bTooClose || !bRemovedExistingSnapPoint)
                {
                    bool bThisIsTheSnapPoint = false;
                    if (PerPointControlData.IsValidIndex(Idx) && PerPointControlData[Idx].bIsSnapJoint)
                    {
                        // We hit a snap point that wasn't us... don't delete!
                        if ((PerPointControlData[Idx].SnapId != TargetSnapId) || bRemovedExistingSnapPoint)
                        {
                            break;
                        }

                        bRemovedExistingSnapPoint = true;
                        bThisIsTheSnapPoint = true;
                    }
                    if (bTooClose || bThisIsTheSnapPoint)
                    {
                        ExtraPointsRemoved += 1;
                        ControlSpline->RemoveSplinePoint(Idx);
                        Idx += (bAtEnd ? 0 : -1);
                        OtherCapIndex = bAtEnd ? 1 : ControlSpline->GetNumberOfSplinePoints() - 2;
                    }
                }
                else
                {
                    break;
                }
            }

            if (ExtraPointsRemoved > 0)
            {
                UE_LOG(LogRoadEditor, Verbose, TEXT("[%s] Removed %d additional control points from while setting snap point"),
                        *UKismetSystemLibrary::GetDisplayName(this), ExtraPointsRemoved);
            }
        }
    }
    else
    {
        // Move the end point to the target location.
        int32 CapIndex = bAtEnd ? NumPoints - 1 : 0;
        ControlSpline->SetLocationAtSplinePoint(CapIndex, TargetWorldLocation, SWS, /* Update? */ false);
        ControlSpline->SetTangentAtSplinePoint(CapIndex, TargetWorldDirection * 2000.0f, SWS, /* Update? */ false);
    }

    NumPoints = ControlSpline->GetNumberOfSplinePoints();
    
    // Constrain the cap (mark it as a SnapPoint)
    int32 CapIndex = bAtEnd ? NumPoints - 1 : 0;
    if (PerPointControlData.IsValidIndex(CapIndex))
    {
        FRoadControlSplinePointData& ControlPointData = PerPointControlData[CapIndex];
        ControlPointData.bIsSnapJoint = false;
        ControlPointData.bIsSnapPoint = true;
        ControlPointData.SnapId = bAtEnd ? TEXT("End") : TEXT("Begin");
    }

    UE_LOG(LogRoadEditor, Verbose, TEXT("[%s] Finished setting up snap point (we have %d spline points)"),
                        *UKismetSystemLibrary::GetDisplayName(this), ControlSpline->GetNumberOfSplinePoints());

    CleanupSplineMetaData();
}

void ARoad::CleanupSplineMetaData()
{
    int32 NumPoints = ControlSpline->GetNumberOfSplinePoints();
    TArray<FRoadControlSplinePointData>& PerPointControlData = ControlSpline->CustomMetadata->PerPointControlData;

    FlushSnapPointStates();
    // Ensure that all of our properties are correctly set
    for (int32 Idx = 0; Idx < PerPointControlData.Num() - 1; Idx += 1)
    {
        FRoadControlSplinePointData& ControlPointData = PerPointControlData[Idx];
        bool bIsValidBeginSnapJoint = bSnapPointsSet[0] && (Idx == 1) && ControlPointData.bIsSnapJoint;
        bool bIsValidEndSnapJoint = bSnapPointsSet[1] && (Idx == NumPoints - 2) && ControlPointData.bIsSnapJoint;
        if ((!bSnapPointsSet[0] && (Idx == 1) && ControlPointData.bIsSnapJoint && !bIsValidEndSnapJoint) || 
                (!bSnapPointsSet[1] && (Idx == NumPoints - 2) && ControlPointData.bIsSnapJoint && !bIsValidBeginSnapJoint) || 
                ((Idx > 1) && (Idx < NumPoints - 2) && (ControlPointData.bIsSnapJoint || ControlPointData.SnapId != NAME_None)))
        {
            UE_LOG(LogRoadEditor, Warning, TEXT("[%s] Clearing CustomMetaData[%d] (mismanaged control point data?)"), 
                    *UKismetSystemLibrary::GetDisplayName(this), Idx);
            ControlPointData.SnapId = NAME_None;
            ControlPointData.bIsSnapJoint = false;
        }
        if (bSnapPointsSet[0] && (Idx < 2) && (ControlPointData.SnapId != TEXT("Begin")))
        {
            ControlPointData.SnapId = TEXT("Begin");
            if (!ControlPointData.bIsSnapJoint || !ControlPointData.bIsSnapPoint)
            {
                UE_LOG(LogRoadEditor, Warning, TEXT("[%s] Setting CustomMetaData[%d] Begin snap data (mismanaged control point data?)"), 
                        *UKismetSystemLibrary::GetDisplayName(this), Idx);
                ControlPointData.bIsSnapPoint = Idx == 0;
                ControlPointData.bIsSnapJoint = !ControlPointData.bIsSnapPoint;
            }
        }
        if (bSnapPointsSet[1] && (Idx > NumPoints - 3) && (ControlPointData.SnapId != TEXT("End")))
        {
            ControlPointData.SnapId = TEXT("End");
            if (!ControlPointData.bIsSnapJoint || !ControlPointData.bIsSnapPoint)
            {
                UE_LOG(LogRoadEditor, Warning, TEXT("[%s] Setting CustomMetaData[%d] End snap data (mismanaged control point data?)"), 
                        *UKismetSystemLibrary::GetDisplayName(this), Idx);
                ControlPointData.bIsSnapPoint = Idx == NumPoints - 1;
                ControlPointData.bIsSnapJoint = !ControlPointData.bIsSnapPoint;
            }
        }
        if (!bSnapPointsSet[0] && (Idx == 0) && (ControlPointData.SnapId != NAME_None))
        {
            UE_LOG(LogRoadEditor, Warning, TEXT("[%s] Clearing CustomMetaData[%d] Begin snap data (mismanaged control point data?)"), 
                        *UKismetSystemLibrary::GetDisplayName(this), Idx);
            ControlPointData.SnapId = NAME_None;
            ControlPointData.bIsSnapPoint = false;
            ControlPointData.bIsSnapJoint = false;
        }
        if (!bSnapPointsSet[1] && (Idx == NumPoints - 1) && (ControlPointData.SnapId != NAME_None))
        {
            UE_LOG(LogRoadEditor, Warning, TEXT("[%s] Clearing CustomMetaData[%d] End snap data (mismanaged control point data?)"), 
                    *UKismetSystemLibrary::GetDisplayName(this), Idx);
            ControlPointData.SnapId = NAME_None;
            ControlPointData.bIsSnapPoint = false;
            ControlPointData.bIsSnapJoint = false;
        }
        if (ControlPointData.bIsTurn && (ControlSpline->GetSplinePointType(Idx) != ESplinePointType::Linear))
        {
            UE_LOG(LogRoadEditor, Warning, TEXT("[%s] CustomMetaData[%d] is a turn but ControlSpline is not Linear at that point?"), 
                    *UKismetSystemLibrary::GetDisplayName(this), Idx);
            ControlSpline->SetSplinePointType(Idx, ESplinePointType::Linear);
        }
    }
}

void ARoad::RemoveSnapPoint(bool bRoadEnd)
{    
    int32 RoadEnd = bRoadEnd ? 1 : 0;
    if (bSnapPointsSet[RoadEnd])
    {
        int32 SnapPointIndex = RoadEnd ? ControlSpline->GetNumberOfSplinePoints() - 1 : 0;
        ControlSpline->RemoveSplinePoint(SnapPointIndex, true);
        bSnapPointsSet[RoadEnd] = false;
    }

    MeshClipOffset[RoadEnd] = 0.0f;

    // Unconstrain the cap
    int32 CapIndex = RoadEnd ? ControlSpline->GetNumberOfSplinePoints() - 1 : 0;
    TArray<FRoadControlSplinePointData>& PerPointControlData = ControlSpline->CustomMetadata->PerPointControlData;
    if (PerPointControlData.IsValidIndex(CapIndex))
    {
        FRoadControlSplinePointData& ControlPointData = PerPointControlData[CapIndex];
        ControlPointData.bIsSnapJoint = false;
        ControlPointData.bIsSnapPoint = false;
    }

    CleanupSplineMetaData();
    TriggerMeshRebuild();
}

void ARoad::ClearSnapPoint(const FName& PointName)
{
    UE_LOG(LogRoadEditor, Verbose, TEXT("[%s] Clearing snap point %s"), *UKismetSystemLibrary::GetDisplayName(this), *PointName.ToString());
    for (FRoadControlSplinePointData& Data : ControlSpline->CustomMetadata->PerPointControlData)
    {
        if (Data.SnapId == PointName)
        {
            Data.SnapId = NAME_None;
            Data.bIsSnapJoint = false;
            Data.bIsSnapPoint = false;
        }
    }
}

const FCityKitElementPoint& ARoad::GetSnapPoint(bool RoadEnd)
{
    FName Id = RoadEnd ? FName(TEXT("End")) : FName(TEXT("Begin"));
    return *Element->ElementPoints.FindByPredicate([Id](const FCityKitElementPoint& Point) {
            return Point.Id.IsEqual(Id);
        });
}

void ARoad::UpdateSnapPoints()
{
    Element->ElementPoints.Empty();

    FRoadNetworkConnection* ConnectionFirst = ConnectedNodes.FindByPredicate([](auto& Connection) { return Connection.Point.IsEqual("Begin"); });
    FRoadNetworkConnection* ConnectionLast = ConnectedNodes.FindByPredicate([](auto& Connection) { return Connection.Point.IsEqual("End"); });    
    USplineComponent* Spline = GetPrimarySpline();

    // Road begin snap point
    if (!ConnectionFirst && !ControlSpline->IsClosedLoop() && (Spline && Spline->GetNumberOfSplinePoints() > 0))
    {
        FCityKitElementPoint& PointBegin = Element->AllocateElementPoint(TEXT("Begin"));
        PointBegin.Tags = Tag_CityBLD_Detail_Point_Road_Conn | Tag_CityBLD_Detail_Enter;
        float Distance = Spline->GetDistanceAlongSplineAtSplinePoint(0);
        FTransform PointTransform = Spline->GetTransformAtDistanceAlongSpline(Distance, SLS);
        PointBegin.LocalTransform = PointTransform;
    }

    // Road end snap point
    if (!ConnectionLast && !ControlSpline->IsClosedLoop() && (Spline && Spline->GetNumberOfSplinePoints() > 0))
    {
        FCityKitElementPoint& PointEnd = Element->AllocateElementPoint(TEXT("End"));
        PointEnd.Tags = Tag_CityBLD_Detail_Point_Road_Conn | Tag_CityBLD_Detail_Exit;
        float Distance = Spline->GetDistanceAlongSplineAtSplinePoint(Spline->GetNumberOfSplinePoints() - 1);
        FTransform PointTransform = Spline->GetTransformAtDistanceAlongSpline(Distance, SLS);
        PointEnd.LocalTransform = PointTransform;
    }

    CleanupSplineMetaData();
}

float ARoad::MeasureLengthAlongDirection(FVector Direction, bool bReversed, float MaxAllowedDeflection, FVector& OutStart, FVector& OutEnd)
{
    ARoad* Road = this;
    URoadControlSplineComponent* TestSpline = Road->ControlSpline;
    float LengthAlongDirection = 0.0f;
    float AccumulatedDeflection = 0.0f;

    FSplineSamplingParams SampleParams;
    SampleParams.ForceMaxTravelDistance = 100.0f;
    SampleParams.StartDistance = 0.0f;
    SampleParams.EndDistance = TestSpline->GetSplineLength();
    if (TestSpline->GetNumberOfSplinePoints() > 1 && 
            TestSpline->CustomMetadata->PerPointControlData.IsValidIndex(1) &&
            TestSpline->CustomMetadata->PerPointControlData[1].bIsSnapJoint && 
            TestSpline->CustomMetadata->PerPointControlData[1].SnapId == TEXT("Begin"))
    {
        SampleParams.StartDistance = TestSpline->GetDistanceAlongSplineAtSplinePoint(1);
    }
    int32 EndPoint = (TestSpline->GetNumberOfSplinePoints() - 2);
    if (TestSpline->GetNumberOfSplinePoints() > 1 && 
            TestSpline->CustomMetadata->PerPointControlData.IsValidIndex(EndPoint) &&
            TestSpline->CustomMetadata->PerPointControlData[EndPoint].bIsSnapJoint &&
            TestSpline->CustomMetadata->PerPointControlData[EndPoint].SnapId == TEXT("End"))
    {
        SampleParams.EndDistance = TestSpline->GetDistanceAlongSplineAtSplinePoint(EndPoint);
    }
    
    if (bReversed)
    {
        Swap(SampleParams.StartDistance, SampleParams.EndDistance);
        SampleParams.SamplingDistance *= -1.0f;
    }
    OutStart = TestSpline->GetLocationAtDistanceAlongSpline(SampleParams.StartDistance, SWS);
    FVector LastDirection = Direction;
    UCitySplineAlgorithms::VisitPointsAlongSpline(TestSpline, SampleParams.StartDistance, SampleParams.EndDistance,
        SampleParams, [&](float CurrentDistance)
        {
            OutEnd = TestSpline->GetLocationAtDistanceAlongSpline(CurrentDistance, SWS);
            FVector InnerDirection = TestSpline->GetDirectionAtDistanceAlongSpline(CurrentDistance, SWS);
            if (bReversed)
            {
                InnerDirection *= -1.0f;
            }
            if (InnerDirection.IsNearlyZero())
            {
                return true;
            }

            float ThisDeflection = FMath::RadiansToDegrees(FMath::Acos(FVector::DotProduct(LastDirection, InnerDirection)));
            AccumulatedDeflection += ThisDeflection;
            if (AccumulatedDeflection < MaxAllowedDeflection)
            {
                LengthAlongDirection = CurrentDistance;
            }
            LastDirection = InnerDirection;
            return AccumulatedDeflection < MaxAllowedDeflection;
        });
    return bReversed ? (TestSpline->GetSplineLength() - LengthAlongDirection) : LengthAlongDirection;
};

void ARoad::DebugDrawConnectionDirections()
{
    for (const FRoadNetworkConnection& Conn : ConnectedNodes)
    {
        if (!IsValid(Conn.Node))
        {
            continue;
        }
        FRoadNodeParameters Params;
        IRoadNodeInterface::Execute_RoadNode_GetParameters(Conn.Node, Conn.Id, Params);
        
        FVector Start, End;
        float Distance = MeasureLengthAlongDirection(Params.Direction, Conn.Point == TEXT("End"), 45.0f, Start, End);
        FVector ConnStart = Conn.Node->GetActorLocation();

        FVector Offs = FVector(0, 0, 300.0f);
        UKismetSystemLibrary::DrawDebugPoint(GetWorld(), Start + Offs, 20.0f, FColor::Green, 3.0f);
        UKismetSystemLibrary::DrawDebugPoint(GetWorld(), End + Offs, 20.0f, FColor::Red, 3.0f);
        UKismetSystemLibrary::DrawDebugLine(GetWorld(), Start + Offs, End + Offs, FColor::Blue, 3.0f, 10.0f);
        UKismetSystemLibrary::DrawDebugArrow(GetWorld(), ConnStart + 2.0f * Offs, ConnStart + Params.Direction * 1000.0f + 2.0f * Offs, 50.0f, FColor::Magenta, 3.0f, 10.0f);
    }
}

USplineComponent* ARoad::GetPrimarySpline() const
{    
    TArray<USplineComponent*> Components;
    GetComponents<USplineComponent>(Components);
    USplineComponent** Component = Components.FindByPredicate([](const USplineComponent* Component) { 
            return Component->GetName().Equals("Spline"); 
        });
    
    return Component ? *Component : NULL;
}

int32 ARoad::GetLaneAtLocation(FVector Location)
{
    return 0;
}

int ARoad::MakeConnectionIdV2()
{
    int32 NewId{ 0 };
    URoadNetworkSubsystem::Get(this)->AllocateUniqueId(NewId);
    return NewId;
}

bool ARoad::CanConnectToNode(AActor* Node, int Point, int NodePoint)
{
    TGuardValue<bool> AutoRestore(GAllowActorScriptExecutionInEditor, true);

    if (!IsValid(Node))
    {
        UE_LOG(LogRoadEditor, Warning, TEXT(" \"%s\" Unable to connect. No target."), *GetName());
        return false;
    }

    if (!UKismetSystemLibrary::DoesImplementInterface(Node, URoadNodeInterface::StaticClass()))
    {
        UE_LOG(LogRoadEditor, Warning, TEXT("\"%s\" Unable to connect to \"%s\". Target must implement IRoadNodeInterface."), *GetName(), *GetName());
        return false;
    }

    return true;
}

void ARoad::AddSplinePointToRoad(int32 Index, FVector Location, ESplinePointType::Type PointType, bool bUpdate)
{
    if (Index < 0)
    {
        Index = 0;
    }

    if (Index > 0 && Index < ControlSpline->GetNumberOfSplinePoints())
    {
        URoadUtilityLibrary::InsertSplinePoint(ControlSpline, Index, Location, PointType, false);
    }
    else
    {
        ControlSpline->AddSplinePointAtIndex(Location, Index, SWS, false);
        ControlSpline->SetSplinePointType(Index, PointType);
    }


    TArray<FRoadControlSplinePointData>& ControlData = ControlSpline->CustomMetadata->PerPointControlData;
    if (ControlData.IsValidIndex(Index))
    {
        ControlData[Index].bIsTurn = PointType == ESplinePointType::Linear;
    }

    if (bUpdate)
    {
        ControlSpline->UpdateSpline();
        RebuildMesh(true);
    }
}

FTransform ARoad::GetEndTransform(bool bEnd, bool bAlwaysOut) const
{
    if (USplineComponent* PrimeSpline = GetPrimarySpline())
    {
        float Distance = bEnd ? PrimeSpline->GetSplineLength() - 0.1f : 0.0f;

        FTransform Transform = PrimeSpline->GetTransformAtDistanceAlongSpline(Distance, ESplineCoordinateSpace::World);

        if (!bEnd && bAlwaysOut)
        {
            Transform = FTransform(FRotationMatrix::MakeFromXZ(
                Transform.TransformVector(FVector::ForwardVector * -1),
                Transform.TransformVector(FVector::UpVector)).ToQuat(), Transform.GetLocation()
            );
        }
        return Transform;
    }

    return FTransform::Identity;
}

float ARoad::GetFullRoadWidth() const
{
    float RoadWidth, LModule, RModule;
    GetRoadAndModulesWidth(RoadWidth, LModule, RModule);
    return RoadWidth + LModule + RModule;
}

void ARoad::GetRoadAndModulesWidth(float& RoadWidth, float& LeftModule, float& RightModule) const
{
    FEditorScriptExecutionGuard ScriptGuard;

    RoadWidth = RoadWidthV2;
    LeftModule = RightModule = 0.0f;

    for (const FSpawnModuleDesc& Descriptor : ModulesParams.ModulesToSpawn)
    {
        if (Descriptor.SpawnedModules.IsValidIndex(0) && !Descriptor.SpawnedModules[0].IsNull())
        {
            float Width = 0.0f;
            Descriptor.SpawnedModules[0]->GetModuleWidth(Width);
            if (Descriptor.Position == ERoadModulePosition::Left) LeftModule = FMath::Max(Width, LeftModule);
            if (Descriptor.Position == ERoadModulePosition::Right) RightModule = FMath::Max(Width, RightModule);
        }
    }
}

////////////////////////////////////////////////////////////////////////////////
// RoadNodeInterface

int32 ARoad::RoadNode_Connect_Implementation(AActor* Node, FName RoadPoint, FName NodePoint)
{
    if (IsValid(Node) && UKismetSystemLibrary::DoesImplementInterface(Node, URoadNodeInterface::StaticClass()))
    {        
        if (FRoadNetworkConnection* Connection = ConnectedNodes.FindByKey(RoadPoint))
        {            
            UE_LOG(LogTemp, Warning, TEXT("%s already has a connection %d (%s) at %s"),
                *GetName(), Connection->Id, *Connection->Node->GetName(), *RoadPoint.ToString());

            Connection->Point = RoadPoint;
            Connection->NodePoint = NodePoint;
            IRoadNodeInterface::Execute_RoadNode_OnConnected(Node, this, *Connection);
            return Connection->Id;
        }
        else
        {
            FRoadNetworkConnection NewConnection({ -1, RoadPoint, NodePoint, Node });            
            NewConnection.Id = IRoadNodeInterface::Execute_RoadNode_OnConnected(Node, this, NewConnection);
            ConnectedNodes.Add(NewConnection);
            ConnectedNodes.Sort([](const FRoadNetworkConnection& LHS, const FRoadNetworkConnection& RHS) {return LHS.Id < RHS.Id;});
            return NewConnection.Id;
        }                
    }
    return -1;
}

void ARoad::RoadNode_Disconnect_Implementation(FName RoadPoint)
{    
    int Index = ConnectedNodes.IndexOfByKey(RoadPoint);
    if (Index != -1)
    {
        IRoadNodeInterface::Execute_RoadNode_OnDisconnected(ConnectedNodes[Index].Node, ConnectedNodes[Index].Id);
        ConnectedNodes.RemoveAt(Index);
        ClearSnapPoint(RoadPoint);
    }
    else
    {
        UE_LOG(LogTemp, Warning, TEXT("%s failed to disconnect - %s"), *GetName(), *RoadPoint.ToString());
    }

    CleanupSplineMetaData();
}

void ARoad::RoadNode_Reconnect_Implementation(AActor* OldSource, AActor* TargetNode, int32 Id, FName SelfPoint, FName NodePoint)
{
    if (IsValid(TargetNode) && UKismetSystemLibrary::DoesImplementInterface(TargetNode, URoadNodeInterface::StaticClass()))
    {        
        FRoadNetworkConnection* Connection = ConnectedNodes.FindByKey(Id);        
        Connection = Connection ? Connection : &ConnectedNodes.AddDefaulted_GetRef();

        Connection->Id = Id;
        Connection->Point = SelfPoint;
        Connection->NodePoint = NodePoint;
        Connection->Node = TargetNode;
    
        IRoadNodeInterface::Execute_RoadNode_OnConnected(TargetNode, this, *Connection);
    }

    if (IsValid(OldSource) && UKismetSystemLibrary::DoesImplementInterface(OldSource, URoadNodeInterface::StaticClass()))
    {
        IRoadNodeInterface::Execute_RoadNode_OnDisconnected(OldSource, Id);
    }

    CleanupSplineMetaData();
}

bool ARoad::RoadNode_GetConnection_Implementation(FName SnapPoint, FRoadNetworkConnection& OutConnection)
{
    FRoadNetworkConnection* Connection = ConnectedNodes.FindByPredicate([&](auto& Connection) {
        return Connection.Point == SnapPoint; });
    
    if (Connection)
    {
        OutConnection = *Connection;
    }

    return Connection != 0;
}

void ARoad::RoadNode_GetConnections_Implementation(TArray<FRoadNetworkConnection>& OutConnections) const
{
    OutConnections = ConnectedNodes;
}

void ARoad::RoadNode_GetParameters_Implementation(int32 Id, FRoadNodeParameters& OutParameters) const
{
    if (const FRoadNetworkConnection* NodeConnection = ConnectedNodes.FindByKey(Id))
    {                                        
        // Find direction towards intersection center
        FVector Direction = FVector::ZeroVector;
        FVector Up = FVector::UpVector;
        bool bRoadEnd = NodeConnection->Point.IsEqual("End");
        USplineComponent* Spline = ControlSpline;
        int NumPoints = Spline->GetNumberOfSplinePoints();
        if ((NumPoints > 0) && Direction.IsNearlyZero(0.001))
        {         
            if (NumPoints == 1)
            {
                Direction = Spline->GetTransformAtDistanceAlongSpline(0.0f, SWS).GetRotation().GetForwardVector();   
                Up = Spline->GetTransformAtDistanceAlongSpline(0.0f, SWS).GetRotation().GetUpVector();   
                if (!bRoadEnd) 
                {
                    Direction *= -1;
                }
            }
            else
            {
                int ConnectedPointIndex = bRoadEnd ? NumPoints - 1 : 0;
                int TargetPointIndex = ConnectedPointIndex + (bRoadEnd ? -1 : 1);

                Direction = Spline->GetLocationAtSplinePoint(ConnectedPointIndex, SWS)
                          - Spline->GetLocationAtSplinePoint(TargetPointIndex, SWS);  
                
                float BankingAngle;
                Up = GetCorrectedTransformAtDistanceAlongControlSpline(
                        Spline->GetDistanceAlongSplineAtSplinePoint(bRoadEnd ? Spline->GetNumberOfSplinePoints() - 1 : 0), SWS, BankingAngle)
                        .GetRotation().GetUpVector();
                if (Direction.IsNearlyZero(0.001))
                {
                    UE_LOG(LogRoadEditor, Warning, TEXT("[%s] Snap point directionality (End=%d, Snap=%d) is off... reverting to getting direction directly"),
                            *UKismetSystemLibrary::GetDisplayName(this), ConnectedPointIndex, TargetPointIndex);
                    Direction = Spline->GetDirectionAtSplinePoint(ConnectedPointIndex, SWS);
                }
            } 
        }

        if (Direction.IsNearlyZero(0.001))
        {
            UE_LOG(LogRoadEditor, Warning, TEXT("[%s] Snap point directionality failed... reverting to getting direction by actor directions"),
                    *UKismetSystemLibrary::GetDisplayName(this));
            Direction = (ControlSpline->GetComponentLocation() - NodeConnection->Node->GetActorLocation()).GetSafeNormal();
        }
        if (Direction.IsNearlyZero(0.001))
        {
            UE_LOG(LogRoadEditor, Warning, TEXT("[%s] Snap point directionality super failed... reverting to getting direction using actor forward"),
                    *UKismetSystemLibrary::GetDisplayName(this));
            Direction = GetActorForwardVector();
        }
        if (Up.IsNearlyZero(0.001))
        {
            UE_LOG(LogRoadEditor, Warning, TEXT("[%s] Snap point up failed... reverting to getting up using actor up"),
                    *UKismetSystemLibrary::GetDisplayName(this));
            Up = GetActorUpVector();;
        }
   
        Direction.Normalize();
        Up.Normalize();
        OutParameters.Direction = Direction;
        OutParameters.Up = Up;
        OutParameters.WidthLeft = RoadWidthV2 * 0.5f;
        OutParameters.WidthRight = RoadWidthV2 * 0.5f;
        OutParameters.Thickness = Thickness;
        UE_LOG(LogRoadEditor, Verbose, TEXT("[%s] GetParameters(): DirectionWS=<%.2f,%.2f,%.2f>"),
                    *UKismetSystemLibrary::GetDisplayName(this), Direction.X, Direction.Y, Direction.Z);
    }        
}

int32 ARoad::RoadNode_OnConnected_Implementation(AActor* Node, FRoadNetworkConnection& Connection)
{           
    return -1;
}

void ARoad::RoadNode_OnDisconnected_Implementation(int32 Id)
{
    int Index = ConnectedNodes.IndexOfByKey(Id);
    if (Index != -1)
    {        
        if (!ConnectedNodes[Index].Point.IsNone())
        {
            ClearSnapPoint(ConnectedNodes[Index].Point);
        }
        ConnectedNodes.RemoveAt(Index);
    }
}

void ARoad::RoadNode_OnNodeModified_Implementation(int32 Id, const FRoadNodeParameters& Parameters)
{
    if (FRoadNetworkConnection* Connection = ConnectedNodes.FindByKey(Id))
    {
        UKismetSystemLibrary::TransactObject(this);

        FRoadNodeParameters Params;
        IRoadNodeInterface::Execute_RoadNode_GetParameters(Connection->Node, Connection->Id, Params);
        
        bool bRoadEnd = Connection->Point.IsEqual("End");

        SetSnapPointOnRoad(Connection->Node->GetActorLocation(), Params.SnapPoint, Params.Direction, Params.bSnapPointIsEdgeOfDeadZone, bRoadEnd);            

        TriggerMeshRebuild();
        SetMeshClipOffset(Params.SnapPoint, Params.bSnapPointIsEdgeOfDeadZone, bRoadEnd);

        // Commit to the mesh clip offset if the other node is actively being destroyed.
        if (Connection->Node->IsActorBeingDestroyed())
        {
            FVector2D SavedMeshClip = MeshClipOffset;
            int32 ControlPoints = ControlSpline->GetNumberOfSplinePoints();
            // Remove the connection point
            RemoveSnapPoint(bRoadEnd);
        }

        UpdateSnapPoints();
    }

    CleanupSplineMetaData();
}

void ARoad::RoadNode_Transact_Implementation()
{
    UKismetSystemLibrary::TransactObject(this);
#if !WITH_EDITOR
    TriggerModified();
#endif
}

void ARoad::RoadNode_BindRoadNodeModifiedDelegate_Implementation(const FOnRoadNodeModified& Delegate)
{
    ModifiedListeners.Add(Delegate);
}

void ARoad::RoadNode_GetModulesAssignedToEdge_Implementation(const FCityKitElementEdgeRef& EdgeRef, TArray<ARoadModule*>& OutModules)
{
    OutModules.Empty();

    for (int32 Idx = 0; Idx < ModulesParams.ModulesToSpawn.Num(); Idx += 1)
    {
        const FSpawnModuleDesc& Descriptor = ModulesParams.ModulesToSpawn[Idx];
        for (TSoftObjectPtr<ARoadModule> SoftModule : Descriptor.SpawnedModules)
        {
            if (IsValid(SoftModule.Get()) && (SoftModule.Get()->ModuleEdgeId == EdgeRef.Id))
            {
                OutModules.Add(SoftModule.Get());
            }
        }
    }
}

void ARoad::RoadNode_AssignModuleToEdge_Implementation(const FCityKitElementEdgeRef& EdgeRef, const FSpawnModuleDesc& SpawnDescriptor)
{
    if (EdgeRef.Id == NAME_None)
    {
        return;
    }

    FSpawnModuleDesc& NewDescriptor = ModulesParams.ModulesToSpawn.Add_GetRef(SpawnDescriptor);
    
    // Assign the correct side based on tags
    if (EdgeRef.Tags.HasTag(Tag_CityBLD_Detail_Edge_Border_Left))
    {
        NewDescriptor.Position = ERoadModulePosition::Left;
    }
    else if (EdgeRef.Tags.HasTag(Tag_CityBLD_Detail_Edge_Border_Right))
    {
        NewDescriptor.Position = ERoadModulePosition::Right;
    }
    else if (EdgeRef.Tags.HasTag(Tag_CityBLD_Detail_Edge_Centerline))
    {
        NewDescriptor.Position = ERoadModulePosition::Center;
    }

    // Spawn the module if it doesn't exist already.
    if (NewDescriptor.SpawnedModules.IsEmpty() && IsValid(NewDescriptor.ModuleClass))
    {
        SpawnModules(/* Destroy First? */ true);
    }
}

FSplineVizCustomizations ARoad::SplineViz_GetCustomizations_Implementation(const class UActorComponent* Component) const
{
    FSplineVizCustomizations Customizations = FSplineVizCustomizations();
    if (Component == GetPrimarySpline())
    {
        Customizations.bRender = CVar_CityBld_RoadSystem_SelectablePrimarySpline.GetValueOnAnyThread();
    }
    return Customizations;
}

void ARoad::RoadNode_RemoveModulesFromEdge_Implementation(const FCityKitElementEdgeRef& EdgeRef)
{
    // Assign the correct side based on tags
    ERoadModulePosition Position = ERoadModulePosition::Center;
    if (EdgeRef.Tags.HasTag(Tag_CityBLD_Detail_Edge_Border_Left))
    {
        Position = ERoadModulePosition::Left;
    }
    else if (EdgeRef.Tags.HasTag(Tag_CityBLD_Detail_Edge_Border_Right))
    {
        Position = ERoadModulePosition::Right;
    }
    else if (EdgeRef.Tags.HasTag(Tag_CityBLD_Detail_Edge_Centerline))
    {
        Position = ERoadModulePosition::Center;
    }

    for (int32 DIdx = 0; DIdx < ModulesParams.ModulesToSpawn.Num(); DIdx += 1)
    {
        FSpawnModuleDesc& Descriptor = ModulesParams.ModulesToSpawn[DIdx];
        if (Position == Descriptor.Position)
        {
            for (int32 Idx = 0; Idx < Descriptor.SpawnedModules.Num(); Idx += 1)
            {
                TSoftObjectPtr<ARoadModule> SoftModule = Descriptor.SpawnedModules[Idx];
                Descriptor.RemovedEdgeIds.AddUnique(EdgeRef.Id);
                UCityKitElementUtils::SafeDeleteActor(SoftModule.Get());
                Descriptor.SpawnedModules.RemoveAt(Idx);
                Idx -= 1;
            }
        }

        if (Descriptor.SpawnedModules.Num() == 0)
        {
            ModulesParams.ModulesToSpawn.RemoveAt(DIdx);
            DIdx -= 1;
        }
    }

    SpawnModules(/* Destroy First? */ true);
}

// RoadNodeInterface
////////////////////////////////////////////////////////////////////////////////

#undef SWS
#undef SLS