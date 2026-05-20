// Copyright 2023 WorldBLD. All rights reserved.

#include "RoadIntersection.h"

#include "Containers/Map.h"
#include "Components/SplineComponent.h"
#include "UObject/ConstructorHelpers.h"
#include "Math/TransformNonVectorized.h"
#include "GeometryScript/ListUtilityFunctions.h"
#include "GeometryScript/MeshTransformFunctions.h"
#include "GeometryScript/MeshBasicEditFunctions.h"
#include "GeometryScript/MeshPrimitiveFunctions.h"
#include "GeometryScript/MeshMaterialFunctions.h"
#include "GeometryScript/MeshSelectionFunctions.h"
#include "GeometryScript/MeshSubdivideFunctions.h"
#include "GeometryScript/MeshNormalsFunctions.h"
#include "GeometryScript/MeshUVFunctions.h"
#include "GeometryScript/MeshPolygroupFunctions.h"
#include "GeometryScript/MeshDecompositionFunctions.h"
#include "GeometryScript/MeshQueryFunctions.h"
#include "GeometryScript/MeshModelingFunctions.h"
#include "Kismet/KismetMathLibrary.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Algo/Reverse.h"
#include "DrawDebugHelpers.h"
#include "Intersection/IntrSegment2Segment2.h"
#include "Engine/World.h"
#include "Math/UnrealMathUtility.h"

#include "Road.h"
#include "RoadModule.h"
#include "SegmentTypes.h"
#include "RoadNetwork.h"
#include "RoadLogging.h"
#include "RoadUtilityLibrary.h"
#include "RoadControlSplineComponent.h" 
#include "CityKitElementComponent.h"
#include "CitySplineAlgorithms.h"

#if WITH_EDITOR
#include "Editor.h"
# include "EditorFilterLibrary.h"
# include "Subsystems/EditorActorSubsystem.h"
#endif

#define SWS ESplineCoordinateSpace::World
#define SLS ESplineCoordinateSpace::Local

ARoadIntersection::ARoadIntersection(const FObjectInitializer& ObjectInitializer) : Super(ObjectInitializer)
{
    Element = CreateDefaultSubobject<UCityKitElementComponent>(TEXT("Element"));
    Element->bUseOwningActorTraits = false;
    Element->ElementProperties.bValidElement = true;
    Element->ElementProperties.bIsRoad = true;
}

void ARoadIntersection::DebugFullRebuild()
{
    UKismetSystemLibrary::BeginTransaction(FString("RoadEditor"), FText::FromString(FString::Printf(TEXT("Full Rebuild %s"), *UKismetSystemLibrary::GetDisplayName(this))), this);

    bTotalRebuildPending = false;
    bGeneratedMeshRebuildPending = false;
    UpdateConnectionsFromNodes(false);
    OnTotalRebuild();
    SpawnModules();

    UKismetSystemLibrary::EndTransaction();
}

void ARoadIntersection::OnTotalRebuild_Implementation()
{
    Super::OnTotalRebuild_Implementation();
    LastActorLocation = GetActorLocation();
    OnActorMoved(/* Finished? */ false);
    OnActorMoved(/* Finished? */ true);
    Rebuild();
}

void ARoadIntersection::Rebuild()
{
    // An intersection is a junction... let other elements know about this capability
    Element->ElementPoints.Reset();
    FCityKitElementPoint& PointCenter = Element->AllocateElementPoint(TEXT("Center"));
    PointCenter.Tags = Tag_CityBLD_Detail_Point_Road | Tag_CityBLD_Detail_Junction;
    PointCenter.LocalTransform = GetTransform().Inverse();

    SortConnections();
    ValidateConnections();
    FindIntersectionPoints();

    UpdateConnectedNodes(true);

    RebuildMesh();    
}

bool ARoadIntersection::SetNetworkConnection(
    AActor* Road,
    FName SnapPointId,
    FName OtherSnapPointId,
    FRoadNetworkConnection& OutConnection,
    int32 Id)
{
    if (IsValid(Road) && UKismetSystemLibrary::DoesImplementInterface(Road, URoadNodeInterface::StaticClass()))
    {
        if (FRoadNetworkConnection* Connection = ConnectedNodes.FindByKey(Id))
        {
            Connection->Node = Road;
            Connection->Point = SnapPointId;
            Connection->NodePoint = OtherSnapPointId;
            OutConnection = *Connection;
            return true;
        }
        else
        {
            OutConnection.Id = Id == -1 ? MakeConnectionIdV2() : Id;
            OutConnection.Node = Road;
            OutConnection.Point = SnapPointId;
            OutConnection.NodePoint = OtherSnapPointId;
            ConnectedNodes.Push(OutConnection);
            return false;
        }
    }
    return false;
}

void ARoadIntersection::UpdateConnectionsFromNodes(bool bRebuild)
{    
    FTransform Transform = GetActorTransform();

    for (FRoadNetworkConnection& Connection : ConnectedNodes)
    {                    
        FRoadNodeParameters Parameters;
        IRoadNodeInterface::Execute_RoadNode_GetParameters(Connection.Node, Connection.Id, Parameters);
        if (!bExperimentalSlopedIntersections)
        {
            Parameters.Direction.Z = 0;
            Parameters.Direction.Normalize();
        }
        UpdateConnectionFromNode(Connection.Id, Parameters);
    }

    check(Connections.Num() == ConnectedNodes.Num());        
    
    if (bRebuild)
    {
        Rebuild();
    }    
}

int32 ARoadIntersection::UpdateConnectionFromNode(int32 Id, const FRoadNodeParameters& Parameters)
{
    FRoadNetworkConnection* NetConnection = ConnectedNodes.FindByKey(Id);
    if (NetConnection && IsValid(NetConnection->Node))
    {
        bool bUpdateDirection = true; // !Parameters.Direction.IsZero();
                
        //Connections.AddDefaulted_GetRef();
        FIntersectionConnection NewConnection;
        FIntersectionConnection* Connection = Connections.FindByKey(Id);
        bool bExist = !!Connection;
        if (!Connection)
        {
            Connection = &NewConnection; 
        }
        
        Connection->Id = Id;
        Connection->Road = NetConnection->Node;
        Connection->Width = Parameters.WidthLeft + Parameters.WidthRight;
        
        // Set direction
        FVector Direction = Parameters.Direction * -1;
        if (bUpdateDirection)
        {            
            //if (!bExist) CorrectDirection(Direction, MinConnectionsAngle);
            Direction = GetActorTransform().InverseTransformVector(Direction);
        }
        else
        {
            Direction = Connection->Direction;
        }
        Connection->Direction = Direction;
        Connection->Up = Parameters.Up;

        if (!bExist)
        {
            Connection->TurnRadius = FMath::Max(Parameters.WidthLeft, Parameters.WidthRight);
            Connections.Push(*Connection);
        }
                    
        if (CVar_CityBld_RoadSystem_DebugDrawDev.GetValueOnAnyThread())
        {
            UKismetSystemLibrary::DrawDebugLine(
                GetWorld(),
                GetActorTransform().GetLocation(),
                GetActorTransform().GetLocation() + Direction * 3000,
                FColor::Purple, 5.0f, 200.0f
            );
        }

        return Id;                 
    }
    
    return -1;
}

void ARoadIntersection::FindIntersectionPoints()
{
    //UKismetSystemLibrary::FlushPersistentDebugLines(GetWorld());

    FTransform Transform = GetActorTransform();

    // Find intersection and curve points
    for (int i = 0; i < Connections.Num(); i++)
    {
        // Connections are sorted clockwise
        FIntersectionConnection& ConnectionL = Connections[i];
        FIntersectionConnection& ConnectionR = Connections[(i + 1) % Connections.Num()];

        FVector DirL = ConnectionL.Direction.GetSafeNormal();
        FVector DirR = ConnectionR.Direction.GetSafeNormal();

        float WidthL = ConnectionL.Width * 0.5f;
        float WidthR = ConnectionR.Width * 0.5f;

        // Find intersection point        
        {
            if ((DirL + DirR).Length() < 0.001f)
            {
                ConnectionL.IntersectionPoint = DirR.Cross(ConnectionR.Up) * WidthR;
            }
            else
            {
                FTransform TL = FTransform(FRotationMatrix::MakeFromXZ(DirL, ConnectionL.Up).ToQuat());
                FTransform TR = FTransform(FRotationMatrix::MakeFromXZ(DirR, ConnectionR.Up).ToQuat());

                FVector R = TR.TransformVector(FVector::LeftVector);
                FVector L = TL.TransformVector(FVector::RightVector);

                float AR = abs(UKismetMathLibrary::NormalizedDeltaRotator(R.Rotation(), DirL.Rotation()).Yaw);
                float AL = abs(UKismetMathLibrary::NormalizedDeltaRotator(L.Rotation(), DirR.Rotation()).Yaw);

                FVector VR = DirL * (WidthR / FMath::Cos(FMath::DegreesToRadians(AR)));
                FVector VL = DirR * (WidthL / FMath::Cos(FMath::DegreesToRadians(AL)));

                ConnectionL.IntersectionPoint = (VL + VR).GetClampedToMaxSize((WidthL + WidthR) * 3.0f);
                // @TODO: We need to do better with placing the Z of this intersection point
            }
        }

        // Find curve points
        {
            const FVector& IntersectionPoint = ConnectionL.IntersectionPoint;
            float Radius = ConnectionL.TurnRadius;
            float Degrees = UKismetMathLibrary::NormalizedDeltaRotator((DirL * -1).Rotation(), DirR.Rotation()).Yaw;
            float Angle = UKismetMathLibrary::DegreesToRadians(Degrees);
            
            float TangLen = Radius * FMath::Tan(Angle * 0.5f);
            // NOTE: 180 angle (PI radians) is a straight line!
            if (FMath::IsNaN(TangLen) || !FMath::IsFinite(TangLen) || FMath::IsNearlyEqual(Angle, PI, 0.001f))
            {
                TangLen = Radius;
            }
            
            if (bExperimentalDynamicSnapLimits)
            {
                // There should be a limit to the the tangent distance... 
                float ConnectionRLimit = std::numeric_limits<float>().infinity();
                float ConnectionLLimit = std::numeric_limits<float>().infinity();
                float RequestedPointDist = FVector::Dist(Transform.TransformPosition(IntersectionPoint + DirL * TangLen), GetActorLocation());

                if (ARoad* RoadR = Cast<ARoad>(ConnectionR.Road))
                {
                    FVector Start, End;
                    ConnectionRLimit = RoadR->MeasureLengthAlongDirection(ConnectionR.Direction, 
                            /* Reversed? */ ConnectedNodes[(i + 1) % Connections.Num()].NodePoint == TEXT("End"), 45.0f, Start, End);
                    ConnectionRLimit -= 200.0f;
                }
                if (ARoad* RoadL = Cast<ARoad>(ConnectionL.Road))
                {
                    FVector Start, End;
                    ConnectionLLimit = RoadL->MeasureLengthAlongDirection(ConnectionL.Direction, 
                            /* Reversed? */ ConnectedNodes[i].NodePoint == TEXT("End"), 45.0f, Start, End);
                    ConnectionLLimit -= 200.0f;
                }

                if (RequestedPointDist > FMath::Min(ConnectionLLimit, ConnectionRLimit))
                {
                    float CorePointDist = FVector::Dist(Transform.TransformPosition(IntersectionPoint), GetActorLocation());
                    TangLen = FMath::Min(TangLen, FMath::Max(FMath::Min(ConnectionLLimit, ConnectionRLimit) - CorePointDist, 0.0f));
                }
            }

            // Curve points
            FVector PointL = IntersectionPoint + DirL * TangLen;
            FVector PointR = IntersectionPoint + DirR * TangLen;
            bool bValidSnapPoints = false;

            // Fix up the Z position of the curve points. Getting this "correct" will effect how everything else looks.
            if (!ConnectionL.SnapPoint.IsNearlyZero() && !ConnectionR.SnapPoint.IsNearlyZero())
            {
                bValidSnapPoints = true;
                PointL.Z = ConnectionL.SnapPoint.Z;
                PointR.Z = ConnectionR.SnapPoint.Z;
                
                float LeftVariance = FVector::DotProduct((PointL - ConnectionL.SnapPoint).GetSafeNormal(0.0001f, FVector::ZeroVector), ConnectionL.Direction);
                float RightVariance = FVector::DotProduct((PointR - ConnectionR.SnapPoint).GetSafeNormal(0.0001f, FVector::ZeroVector), ConnectionR.Direction);
                if (!FMath::IsNearlyEqual(LeftVariance, 0.0f, 0.001f))
                {
                    float LeftAngle = FMath::RadiansToDegrees(FMath::Acos(FMath::Abs(LeftVariance)));
                    float LeftLerp = 1.0f - FMath::Abs(LeftVariance); //FMath::Clamp(LeftAngle / 90.0f, 0.0f, 1.0f);
                    PointL.Z = FMath::LerpStable(ConnectionL.IntersectionPoint.Z, ConnectionL.SnapPoint.Z, LeftLerp);
                }
                if (!FMath::IsNearlyEqual(RightVariance, 0.0f, 0.001f))
                {
                    float RightAngle = FMath::RadiansToDegrees(FMath::Acos(FMath::Abs(RightVariance)));
                    float RightLerp = FMath::Clamp(RightAngle / 90.0f, 0.0f, 1.0f);
                    PointR.Z = FMath::LerpStable(ConnectionR.IntersectionPoint.Z, ConnectionR.SnapPoint.Z, RightLerp);
                }
            }

            // Distance from the intersection point to the curve 
            float BisecLen = Radius * (1.0f / FMath::Cos(Angle * 0.5f) - 1);
            FVector CirclePoint = IntersectionPoint + IntersectionPoint.GetSafeNormal() * (BisecLen + Radius);

            // Tangent multiplier to make bezier curve look like a circle
            float Mul = FMath::Abs((4.0f / 3.0f) * FMath::Tan(Angle * 0.25)) * ConnectionL.TurnTangentMultiplier;            

            FVector TangL = PointL - (DirL * (Radius * Mul));
            FVector TangR = PointR - (DirR * (Radius * Mul));

            if (FMath::IsNearlyZero(TangLen, 0.001f))
            {
                TangL = FVector::ZeroVector;
                TangR = FVector::ZeroVector;
                PointL = IntersectionPoint;
                PointR = IntersectionPoint;
            }

            ConnectionL.CirclePoint = CirclePoint;
            ConnectionL.CurvePoints = { PointL, TangL, TangR, PointR };

            if (CVar_CityBld_RoadSystem_DebugDrawDev.GetValueOnAnyThread())
            {
                UE_LOG(LogRoadEditor, Warning, TEXT("[%s] Edge %s <==> %s has angle %.2f"), *UKismetSystemLibrary::GetDisplayName(this),
                        *UKismetSystemLibrary::GetDisplayName(ConnectionL.Road), *UKismetSystemLibrary::GetDisplayName(ConnectionR.Road), 
                        FMath::RadiansToDegrees(Angle));

                UKismetSystemLibrary::DrawDebugPoint(GetWorld(), Transform.TransformPosition(IntersectionPoint), 20, FLinearColor::White, 10.0f);
                UKismetSystemLibrary::DrawDebugPoint(GetWorld(), Transform.TransformPosition(PointL), 20, FLinearColor::Green, 10.0f);
                UKismetSystemLibrary::DrawDebugPoint(GetWorld(), Transform.TransformPosition(PointR), 20, FLinearColor::Red, 10.0f);
                if (bValidSnapPoints)
                {
                    UKismetSystemLibrary::DrawDebugPoint(GetWorld(), Transform.TransformPosition(ConnectionL.SnapPoint), 20, FLinearColor::Green, 10.0f);
                    UKismetSystemLibrary::DrawDebugPoint(GetWorld(), Transform.TransformPosition(ConnectionR.SnapPoint), 20, FLinearColor::Red, 10.0f);
                }

                UKismetSystemLibrary::DrawDebugLine(GetWorld(), Transform.TransformPosition(PointL), Transform.TransformPosition(TangL), FColor::Green, 5, 20);
                UKismetSystemLibrary::DrawDebugLine(GetWorld(), Transform.TransformPosition(PointR), Transform.TransformPosition(TangR), FColor::Red, 5, 20);

                UKismetSystemLibrary::DrawDebugLine(GetWorld(), Transform.TransformPosition(FVector::ZeroVector), 
                        Transform.TransformPosition(ConnectionL.Direction * 3000.0f), FColor::White, 5, 20);
                
                TArray<FVector> Points;
                if (ConnectionL.CurvePoints.Num())
                {
                    FVector::EvaluateBezier(ConnectionL.CurvePoints.GetData(), 32, Points);
                    for (int j = 0; j < Points.Num() - 1; j++)
                    {
                        UKismetSystemLibrary::DrawDebugLine(
                            GetWorld(),
                            Transform.TransformPosition(Points[j]),
                            Transform.TransformPosition(Points[j + 1]),
                            FColor::Magenta,
                            3.0f, 60.0f
                        );
                    }
                }

                UKismetSystemLibrary::DrawDebugCircle(GetWorld(),
                    Transform.TransformPosition(ConnectionL.CirclePoint),
                    ConnectionL.TurnRadius,
                    32,
                    FColor::White,
                    5.0f,
                    10.0f,
                    Transform.TransformVector(FVector::ForwardVector),
                    Transform.TransformVector(FVector::RightVector),
                    false
                );
            }
        }
    }

    float MaxConnWidth = 0.0f;
    for (const FIntersectionConnection& Conn : Connections)
    {
        MaxConnWidth = FMath::Max(MaxConnWidth, Conn.Width);
    }

    // Find snap points
    for (int i = 0; i < Connections.Num(); i++)
    {
        int IntersectionIndexL = i % Connections.Num();
        int IntersectionIndexR = (i + 1) % Connections.Num();
        FIntersectionConnection& ConnectionL = Connections[IntersectionIndexL];
        FIntersectionConnection& ConnectionR = Connections[IntersectionIndexR];
        check(ConnectionL.CurvePoints.Num() == 4);
        check(ConnectionR.CurvePoints.Num() == 4);
        
        FVector& CurvePointL = ConnectionL.CurvePoints[3];
        FVector& CurvePointR = ConnectionR.CurvePoints[0];

        FTransform ConnectionTransform(ConnectionR.Direction.Rotation());

        const FVector* FarthestPoint = &CurvePointL;
        if (ConnectionTransform.InverseTransformPosition(CurvePointL).X < 
            ConnectionTransform.InverseTransformPosition(CurvePointR).X)
        {
            FarthestPoint = &CurvePointR;
        }
        
        ConnectionR.SnapPoint = UKismetMathLibrary::FindClosestPointOnLine(*FarthestPoint, FVector::ZeroVector, ConnectionR.Direction);
        bool bZeroSnap = ConnectionR.SnapPoint.IsNearlyZero(0.001f);
        bool bFlippedSnap = FVector::DotProduct(ConnectionR.SnapPoint, ConnectionR.Direction) < 0.0f;
        if (bZeroSnap)
        {
            UE_LOG(LogRoadEditor, Warning, TEXT("[%s] Oh! Snap point for connection %d (%s) was 0! Recalcuating using Direction..."),
                    *UKismetSystemLibrary::GetDisplayName(this), i, *UKismetSystemLibrary::GetDisplayName(ConnectionR.Road));
            ConnectionR.SnapPoint = ConnectionR.Direction * FMath::Min(ConnectionR.TurnRadius, MaxConnWidth);
        }
        else if (bFlippedSnap)
        {
            UE_LOG(LogRoadEditor, Warning, TEXT("[%s] Oh! Snap point for connection %d (%s) was flipped! Reversing...."),
                    *UKismetSystemLibrary::GetDisplayName(this), i, *UKismetSystemLibrary::GetDisplayName(ConnectionR.Road));
            ConnectionR.SnapPoint = ConnectionR.Direction * ConnectionR.SnapPoint.Length();
        }
        UE_LOG(LogRoadEditor, Verbose, TEXT("[%s] For connection %d to %s setting snap point to <%.2f,%.2f,%.2f> locally"),
                *UKismetSystemLibrary::GetDisplayName(this), i, *UKismetSystemLibrary::GetDisplayName(Connections[i].Road), 
                ConnectionR.SnapPoint.X, ConnectionR.SnapPoint.Y, ConnectionR.SnapPoint.Z)

        // Make the L/R curve points agree with the snap point.
        CurvePointL = UKismetMathLibrary::FindClosestPointOnLine(CurvePointL, ConnectionR.SnapPoint,
                ConnectionR.Direction.RotateAngleAxis(90.0f, FVector::ZAxisVector));
        CurvePointR = UKismetMathLibrary::FindClosestPointOnLine(CurvePointR, ConnectionR.SnapPoint,
                ConnectionR.Direction.RotateAngleAxis(-90.0f, FVector::ZAxisVector));

        if (CVar_CityBld_RoadSystem_DebugDrawDev.GetValueOnAnyThread())
        {
            UKismetSystemLibrary::DrawDebugLine(GetWorld(), FVector::ZeroVector, ConnectionR.Direction * 3000.0f, FColor::White, 1000, 20);
            UKismetSystemLibrary::DrawDebugPoint(GetWorld(), ConnectionR.SnapPoint, 20, FLinearColor::Yellow, 1000.0f);
            UKismetSystemLibrary::DrawDebugPoint(GetWorld(), CurvePointL, 20, FLinearColor::Green, 1000.0f);
            UKismetSystemLibrary::DrawDebugPoint(GetWorld(), CurvePointR, 20, FLinearColor::Red, 1000.0f);
        }
    }

    for (auto& Connection : Connections)
    {
        Connection.bPointsSet = true;
    }
}

void ARoadIntersection::RebuildMesh()
{
    //UKismetSystemLibrary::FlushPersistentDebugLines(GetWorld());

    Element->ElementEdges.Empty();

    FTransform Transform = GetActorTransform();
    //FVector Move = GetActorLocation() - LastActorLocation;

    UDynamicMesh* DynMesh = DynamicMeshComponent->GetDynamicMesh();
    UDynamicMesh* DynMesh0 = AllocateComputeMesh();

    TArray<FVector> Verts;
    TArray<FIntVector> Tris;
    TArray<FGeometryScriptUVTriangle> UVs;

    int NumVerts = 0;
    bool bMakeCurves = 0;

    // Road mesh parts
    if (true)
    {
        for (int i = 0; i < Connections.Num(); i++)
        {
            int IndexL = i;
            int IndexR = (i + 1) % Connections.Num();

            const FIntersectionConnection& ConnectionL = Connections[IndexL];
            const FIntersectionConnection& ConnectionR = Connections[IndexR];

            if (!ConnectionL.bPointsSet || !ConnectionR.bPointsSet)
            {
                continue;
            }

            float DirectionDot = FVector::DotProduct(ConnectionL.Direction, ConnectionR.Direction);
            bool bNearly180 = FMath::IsNearlyEqual(DirectionDot, -1.0f, 0.001f) && (Connections.Num() == 2);

            const FVector& CurvePointL = ConnectionL.CurvePoints[3];
            const FVector& CurvePointR = ConnectionR.CurvePoints[0];
            const FVector& SnapPoint = ConnectionR.SnapPoint;

            bool bIsRight = FVector::DistSquared(SnapPoint, CurvePointR) < FVector::DistSquared(SnapPoint, CurvePointL);
            if (bNearly180)
            {
                bIsRight = i == 0;
            }
            const FVector& ClosestCurvePoint = bIsRight ? CurvePointR : CurvePointL;
            const FVector& FarthestCurvePoint = bIsRight ? CurvePointL : CurvePointR;
            FVector PadPoint = SnapPoint - (ClosestCurvePoint - (!bNearly180 ? SnapPoint : FVector::ZeroVector));
            FVector PadPointAlt = SnapPoint - (FarthestCurvePoint - (!bNearly180 ? SnapPoint : FVector::ZeroVector));
            PadPoint.Z = SnapPoint.Z;
            PadPointAlt.Z = SnapPoint.Z;

            if (CVar_CityBld_RoadSystem_DebugDrawDev.GetValueOnAnyThread())
            {
                UKismetSystemLibrary::DrawDebugPoint(GetWorld(), Transform.TransformPosition(ClosestCurvePoint), 40, FColor::Magenta, 4);
                UKismetSystemLibrary::DrawDebugPoint(GetWorld(), Transform.TransformPosition(CurvePointL), 20, FColor::Green, 4);
                UKismetSystemLibrary::DrawDebugPoint(GetWorld(), Transform.TransformPosition(CurvePointR), 20, FColor::Red, 4);
                UKismetSystemLibrary::DrawDebugPoint(GetWorld(), Transform.TransformPosition(SnapPoint), 20, FColor::Yellow, 4);
                UKismetSystemLibrary::DrawDebugPoint(GetWorld(), Transform.TransformPosition(PadPoint), 20, FColor::Cyan, 4);

                UKismetSystemLibrary::DrawDebugLine(GetWorld(), Transform.TransformPosition(FVector::ZeroVector), Transform.TransformPosition(ConnectionL.Direction * 1000.0f), FColor::White, 4, 20);
                UKismetSystemLibrary::DrawDebugLine(GetWorld(), Transform.TransformPosition(FVector::ZeroVector), Transform.TransformPosition(ConnectionR.Direction * 1000.0f), FColor::White, 4, 20);
            }

            FIntVector Offset(NumVerts, NumVerts, NumVerts);

            Verts.Push(FVector(PadPoint));
            Verts.Push(FVector(CurvePointL));
            Verts.Push(FVector(CurvePointR));
            if (bNearly180)
            {
                Verts.Push(FVector(PadPointAlt));

                Tris.Push(FIntVector(0, 2, 1) + Offset);    //Pad CR CL
                Tris.Push(FIntVector(0, 3, bIsRight ? 2 : 1) + Offset);    //CL CR Pad'

                NumVerts += 4;
            }
            else
            {
                Verts.Push(FVector(ConnectionL.IntersectionPoint));
                Verts.Push(FVector(ConnectionR.IntersectionPoint));

                Tris.Push(FIntVector(0, 2, 1) + Offset);    //Pad CR CL
                Tris.Push(FIntVector(1, 2, 4) + Offset);    //CL CR IsecR
                Tris.Push(FIntVector(1, 4, 3) + Offset);    //CL IsecR IsecL

                NumVerts += 5;
            }

            // TODO UVs
        }
    }

    FIntVector Offset(NumVerts, NumVerts, NumVerts);
    int IntersectionVertsOffset = 0;

    // Center polygon
    {
        FVector Center = FVector::ZeroVector;
        for (int i = 0; i < Connections.Num(); i++)
            Center += Connections[i].IntersectionPoint;
        Center.Z = 0.0;
        Center = Center / Connections.Num();

        Verts.Push(Center);
        for (int i = 0; i < Connections.Num(); i++)
        {
            Verts.Push(Connections[i].IntersectionPoint);
            Tris.Push(FIntVector(i + 1, 0, (i + 1) % Connections.Num() + 1) + Offset);
        }

        IntersectionVertsOffset = NumVerts + 1;
        NumVerts += Connections.Num() + 1;
    }

    // Curved corner for each intersection 
    if (true)
    {
        for (int i = 0; i < Connections.Num(); i++)
        {
            const FIntersectionConnection& Connection = Connections[i];
            if (!Connection.bPointsSet)
            {
                continue;
            }

            FCityKitElementEdge& CurveEdge = Element->AllocateElementEdge();
            CurveEdge.Tags = Tag_CityBLD_Detail_Edge_Border_Left | Tag_CityBLD_Detail_Edge_Road;

            int NumIntersections = Connections.Num();
            int RoadIndexL = i;
            int RoadIndexR = (i + 1) % NumIntersections;

            FVector PadPointL, PadPointR;            
            bool bSideL = FindPadPoint(RoadIndexL, PadPointL);
            bool bSideR = FindPadPoint(RoadIndexR, PadPointR);
            
            TArray<FVector> CurvePoints;
            int32 NumPoints = 0;
            // Add a curved corner (there is a non-zero curve)
            if (!FMath::IsNearlyZero(Connection.CurvePoints[1].SquaredLength()))
            {
                FRotator Delta = UKismetMathLibrary::NormalizedDeltaRotator(
                    (Connection.IntersectionPoint - Connection.CurvePoints[0]).GetSafeNormal().Rotation(),
                    (Connection.CurvePoints[3] - Connection.IntersectionPoint).GetSafeNormal().Rotation()
                );

                // EvaluateBezier
                NumPoints = Delta.Yaw * Connection.TurnMeshDensity;
                NumPoints = FMath::Clamp(NumPoints, 3, 1e4);
                CurvePoints.Reserve(NumPoints);
                FVector::EvaluateBezier(Connection.CurvePoints.GetData(), NumPoints, CurvePoints);

                if (bSideL)
                {
                    CurveEdge.AddPoint(PadPointL);
                }

                Offset = FIntVector(NumVerts, NumVerts, NumVerts);
                for (int j = 0; j < NumPoints - 1; j++)
                {
                    FVector CurvePoint = CurvePoints[j];

                    Verts.Push(CurvePoint);
                    Tris.Push(FIntVector(j + 1 + NumVerts, IntersectionVertsOffset + i, j + NumVerts));

                    CurveEdge.AddPoint(CurvePoint);
                }

                if (CurvePoints.Num() > 0)
                {
                    FVector LastPoint = FVector(CurvePoints[NumPoints - 1]);
                    Verts.Push(LastPoint);
                    CurveEdge.AddPoint(LastPoint);
                }

                if (!bSideR)
                {
                    CurveEdge.AddPoint(PadPointR);
                }
            }
            // Add just the pad points
            else
            {
                if (bSideL)
                {
                    CurveEdge.AddPoint(PadPointL);
                }

                CurveEdge.AddPoint(Connection.CurvePoints[0]);
                CurveEdge.AddPoint(Connection.CurvePoints[3]);

                if (!bSideR)
                {
                    CurveEdge.AddPoint(PadPointR);
                }
            }

            UCitySplineAlgorithms::ReverseSplineCurves(CurveEdge.SplineCurve);
            FSplineSpitShineCleanupParameters SpitShineParams;
		    SpitShineParams.bAutoCloseLoop = false;
		    SpitShineParams.CleanupParams.bRemoveRedundantLinearPoints = true;
            SpitShineParams.CleanupParams.bRemoveMultipointCorners = false;
            SpitShineParams.CleanupParams.bCollapseNearbyPoints = true;
            SpitShineParams.CleanupParams.CollapseRadius = 8.0f;
            SpitShineParams.IntersectionParams.ZHeightThreshold = 50.0f;
            SpitShineParams.CleanupParams.bRemoveQuickReversals = false;
            SpitShineParams.CleanupParams.QuickReversalDistanceThreshold = 10.0f;

		    UCitySplineAlgorithms::SpitShineMySplineCurves(CurveEdge.SplineCurve, SpitShineParams);
            
            NumVerts += NumPoints;
        }
    }

    if (!Verts.IsEmpty())
    {
        FGeometryScriptVectorList VectorList;
        FGeometryScriptIndexList IndexList;
        UGeometryScriptLibrary_ListUtilityFunctions::ConvertArrayToVectorList(Verts, VectorList);
        UGeometryScriptLibrary_MeshBasicEditFunctions::AddVerticesToMesh(DynMesh0, VectorList, IndexList);

        FGeometryScriptTriangleList TriangleList;
        UGeometryScriptLibrary_ListUtilityFunctions::ConvertArrayToTriangleList(Tris, TriangleList);
        UGeometryScriptLibrary_MeshBasicEditFunctions::AddTrianglesToMesh(DynMesh0, TriangleList, IndexList);

        //////// TODO: UVS

        /*for (int i = 0; i < UVs.Num(); i++)
        {
            bool bIsValidTriangle;
            UGeometryScriptLibrary_MeshUVFunctions::SetMeshTriangleUVs(DynMesh0, 0, i, UVs[i], bIsValidTriangle);
        }*/

        FGeometryScriptMeshSelection AllSelection;
        UGeometryScriptLibrary_MeshSelectionFunctions::CreateSelectAllMeshSelection(DynMesh0, AllSelection);

        // Test
        if (bAlignToLandscape)
        {
            UGeometryScriptLibrary_MeshSubdivideFunctions::ApplyUniformTessellation(DynMesh0, 3);
        }

        float MaxThickness = 0.0f;

        /*for (FRoadNetworkConnection& Connection : ConnectedNodes)
        {
            FRoadNodeParameters Parameters;
            IRoadNodeInterface::Execute_RoadNode_GetParameters(Connection.Node, Connection.Id, Parameters);
            MaxThickness = FMath::Max(Parameters.Thickness, MaxThickness);            
        }*/

        if (!FMath::IsNearlyZero(Thickness))
        {
            MaxThickness = Thickness;
        }

        FGeometryScriptMeshLinearExtrudeOptions Options;
        Options.Distance = MaxThickness * -1.0f;
        UGeometryScriptLibrary_MeshModelingFunctions::ApplyMeshLinearExtrudeFaces(DynMesh0, Options, AllSelection);

        UGeometryScriptLibrary_MeshUVFunctions::SetMeshUVsFromPlanarProjection(DynMesh0, 0, FTransform(UVRotation, UVOffset), AllSelection);
        UGeometryScriptLibrary_MeshUVFunctions::ScaleMeshUVs(DynMesh0, 0, UVScale / 4096, FVector2D(0, 0), AllSelection);

        FGeometryScriptCalculateNormalsOptions CalculateNormalsOptions;
        FGeometryScriptSplitNormalsOptions SplitNormalsOptions;
        SplitNormalsOptions.bSplitByOpeningAngle = true;
        SplitNormalsOptions.OpeningAngleDeg = 89.0f;
        UGeometryScriptLibrary_MeshNormalsFunctions::ComputeSplitNormals(DynMesh0, SplitNormalsOptions, CalculateNormalsOptions);

        ////////////////////////////////////////////////

        UGeometryScriptLibrary_MeshTransformFunctions::TranslateMesh(DynMesh0, MeshOffset);
        UGeometryScriptLibrary_MeshDecompositionFunctions::CopyMeshToMesh(DynMesh0, DynMesh, DynMesh0);
    }

    ReleaseAllComputeMeshes();
}

bool ARoadIntersection::FindPadPoint(int32 ConnectionIndex, FVector& Point)
{
    //UKismetSystemLibrary::FlushPersistentDebugLines(GetWorld());    

    if (!Connections.IsValidIndex(ConnectionIndex))
    {
        return false;
    }
    
    int IndexL = (ConnectionIndex - 1 + Connections.Num()) % Connections.Num();
    int IndexR = ConnectionIndex;
    const FIntersectionConnection& ConnectionL = Connections[IndexL];
    const FIntersectionConnection& ConnectionR = Connections[IndexR];
    if (!ConnectionL.bPointsSet || !ConnectionR.bPointsSet)
    {
        return false;
    }

    const FVector& CurvePointL = ConnectionL.CurvePoints[3];
    const FVector& CurvePointR = ConnectionR.CurvePoints[0]; 
    const FVector& SnapPoint = ConnectionR.SnapPoint;

    FTransform ConnectionTransform(ConnectionR.Direction.Rotation());
    
    bool bRightCloserToSnapPoint = ConnectionTransform.InverseTransformPosition(CurvePointR).X >
                                   ConnectionTransform.InverseTransformPosition(CurvePointL).X;

    const FVector* ClosetsCurvePoint = bRightCloserToSnapPoint ? &CurvePointR : &CurvePointL;
    Point = SnapPoint - (*ClosetsCurvePoint - SnapPoint);
    //Point.Z = SnapPoint.Z;
    //UKismetSystemLibrary::DrawDebugPoint(GetWorld(), GetActorTransform().TransformPosition(Point), 20, FColor::Magenta, 10);
    
    return !bRightCloserToSnapPoint;
    
}
 
void ARoadIntersection::UpdateConnectedNodes(bool bFinished)
{
    TArray<FIntersectionConnection> SavedConnections = Connections;
    for (const FIntersectionConnection& Connection : SavedConnections)
    {
        if (IsValid(Connection.Road) && Connection.bPointsSet)
        {
            FRoadNodeParameters Parameters;
            Parameters.SnapPoint = Connection.SnapPoint;
            IRoadNodeInterface::Execute_RoadNode_OnNodeModified(Connection.Road, Connection.Id, Parameters);
#if WITH_EDITOR
            Connection.Road->PostEditMove(bFinished);
#endif
        }
    }
}

void ARoadIntersection::SetDebugConnections()
{
    Connections.Empty();

    FTransform Transform = GetActorTransform();
    int NumConnections = 3;
    for (int i = 0; i < NumConnections; i++)
    {        
        FIntersectionConnection Connection;
        Connection.Id = i;
        Connection.Direction = FRotator(0.0f, i * (360.0f / NumConnections), 0.0f).Vector();
        Connection.Width = 2000.0f;
        Connections.Add(Connection);
    }

    SortConnections();
}

void ARoadIntersection::DrawIntersectionPoints()
{
    UKismetSystemLibrary::FlushPersistentDebugLines(GetWorld());

    FTransform Tx = GetActorTransform();
    float DrawDuration = 120.0f; // 1000.0f;

    for (FIntersectionConnection& Connection : Connections)
    {
        UKismetSystemLibrary::DrawDebugPoint(GetWorld(), Tx.TransformPosition(Connection.IntersectionPoint), 20, FColor::Red, DrawDuration);
        UKismetSystemLibrary::DrawDebugPoint(GetWorld(), Tx.TransformPosition(Connection.SnapPoint), 20, FColor::Yellow, DrawDuration);
        
        UKismetSystemLibrary::DrawDebugLine(GetWorld(), 
            Tx.GetLocation(), Tx.GetLocation() + Tx.TransformVector(Connection.Direction) * 3000, FColor::Yellow, DrawDuration, 10.0f);
        
        if (false && Connection.CurvePoints.Num() > 3)
        {
            UKismetSystemLibrary::DrawDebugPoint(GetWorld(), Tx.TransformPosition(Connection.CurvePoints[0]), 5, FColor::Cyan, DrawDuration);
            UKismetSystemLibrary::DrawDebugPoint(GetWorld(), Tx.TransformPosition(Connection.CurvePoints[3]), 5, FColor::Cyan, DrawDuration);
        }

        TArray<FVector> Points;
        if (Connection.CurvePoints.Num())
        {
            FVector::EvaluateBezier(Connection.CurvePoints.GetData(), 32, Points);
            for (int i = 0; i < Points.Num() - 1; i++)
            {
                UKismetSystemLibrary::DrawDebugLine(
                    GetWorld(),
                    Tx.TransformPosition(Points[i]),
                    Tx.TransformPosition(Points[i+1]),
                    FColor::White, 
                    1000.0f, 10.0f
                );
            }
        }
        UKismetSystemLibrary::DrawDebugPoint(GetWorld(), Tx.TransformPosition(Connection.CirclePoint), 20, FColor::White, DrawDuration);
        /*UKismetSystemLibrary::DrawDebugCircle(GetWorld(),
            Tx.TransformPosition(Connection.CirclePoint),
            Connection.TurnRadius,
            32,
            FColor::White,
            1000.0f,
            10.0f,
            Tx.TransformVector(FVector::ForwardVector),
            Tx.TransformVector(FVector::RightVector),
            false
        );*/

    }
}

//////////////////////////////////////////////////////////////////////////////////////////////////////////////

void ARoadIntersection::OnActorMoved(bool bFinished)
{
    UpdateConnectedNodes(bFinished);

    // Update modules 
    {
        FTransform Transform = GetActorTransform();
        FVector Move = Transform.GetLocation() - LastActorLocation;
        for (int i = 0; i < Modules.Num(); i++)
        {
            if (ARoadModule* Module = Cast<ARoadModule>(Modules[i]))
            {
                if (IsValid(Module))
                {
#if WITH_EDITOR
                    Module->SetIsTemporarilyHiddenInEditor(!bFinished);
#endif
                    Module->SetActorLocation(Module->GetActorLocation() + Move);
                    if (bFinished && !bLockIntersectionMesh)
                    {
                        if (USplineComponent* ModuleSpline = Cast<USplineComponent>(Module->GetComponentByClass(USplineComponent::StaticClass())))
                        {
                            ModuleSpline->ClearSplinePoints();
                            GetCurveSpline(i, ModuleSpline);
                            ModuleSpline->UpdateSpline();
                        }
                    }
                    Module->Modify();
                }
            }
        }

        if (bFinished)
        {
            UCityKitElementUtils::TryForceRunConstructionScipts({ Modules });
        }
    }
}

#if WITH_EDITOR

void ARoadIntersection::PostEditMove(bool bFinished)
{
    TGuardValue<bool> AutoRestore(GAllowActorScriptExecutionInEditor, true);
    
    OnActorMoved(bFinished);

    Super::PostEditMove(bFinished);
    LastActorLocation = GetActorLocation();
}

void ARoadIntersection::PostEditChangeChainProperty(FPropertyChangedChainEvent& PropertyChangedEvent)
{
    Super::PostEditChangeChainProperty(PropertyChangedEvent);

    //FName PropName = PropertyChangedEvent.GetPropertyName();
    ////UE_LOG(LogTemp, Log, TEXT("PostEditChangeChainProperty: %s"), *PropName.ToString());

    //FString AllowUpdateNames = "\
    //    ConnectedNodesV2\
    //    Connections\
    //    bLockIntersectionMesh\
    //    TurnTangentsMultiplier\
    //    ";

    //if (AllowUpdateNames.Find(PropertyChangedEvent.GetPropertyName().ToString()) != -1)
    //{
    //    if (PropertyChangedEvent.ChangeType != EPropertyChangeType::Interactive)
    //    {
    //        Update(false);
    //        UpdateModules();
    //    }
    //    RebuildMesh();
    //}
    //else
    //{
    //    RebuildMesh();
    //}
}

void ARoadIntersection::PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent)
{
    Super::PostEditChangeProperty(PropertyChangedEvent);

    //FName PropName = PropertyChangedEvent.GetPropertyName();
    ////UE_LOG(LogTemp, Log, TEXT("PostEditChangeProperty: %s"), *PropName.ToString());

    //FString AllowUpdateNames = "\
    //    ConnectedNodesV2\
    //    Connections\
    //    bLockIntersectionMesh\
    //    TurnTangentsMultiplier\
    //    TurnRadius\
    //    ";

    //if (AllowUpdateNames.Find(PropName.ToString()) != -1)
    //{
    //    if (PropertyChangedEvent.ChangeType != EPropertyChangeType::Interactive)
    //    {
    //        Update(false);
    //        UpdateModules();
    //    }
    //    RebuildMesh();
    //}
    //else
    //{
    //    RebuildMesh();
    //}
}

#endif

void ARoadIntersection::Clear()
{
    UKismetSystemLibrary::BeginTransaction(FString("RoadEditor"), FText::FromString(FString::Printf(TEXT("Clear %s"), *UKismetSystemLibrary::GetDisplayName(this))), this);
    
    Connections.Empty();
    GetDynamicMeshComponent()->GetDynamicMesh()->Reset();

    UKismetSystemLibrary::EndTransaction();
}

void ARoadIntersection::GetCurveSpline(int32 IntersectionIndex, USplineComponent* Spline)
{           
    if (!Spline || !Connections.IsValidIndex(IntersectionIndex))
    {
        return;
    }

    const FCityKitElementEdge& Edge = Element->ElementEdges[IntersectionIndex];
    UCitySplineAlgorithms::SetSplineCurvesOnComponent(Spline, Edge.SplineCurve);
}

void ARoadIntersection::Transact()
{
    UKismetSystemLibrary::TransactObject(this);
#if 0
    for (FIntersectionConnection& Connection : Connections)
    {
        if (IsValid(Connection.Road))
        {
            UKismetSystemLibrary::TransactObject(Connection.Road);
        }
    }
#endif
    TriggerModified();
}

TArray<class AActor*> ARoadIntersection::FilterByActorLabel(const TArray<class AActor*>& TargetArray, const FString& NameSubString)
{
#if WITH_EDITOR
    return UEditorFilterLibrary::ByActorLabel(TargetArray, NameSubString, EEditorScriptingStringMatchType::Contains, EEditorScriptingFilterType::Exclude, false);
#else
    return TargetArray;
#endif
}

void ARoadIntersection::TriggerModified()
{
    TArray<FOnRoadNodeModified> Listeners = ModifiedListeners;
    for (const auto& Listener : Listeners)
    {
        Listener.ExecuteIfBound(this);
    }
}

void ARoadIntersection::PostRegisterAllComponents()
{
    Super::PostRegisterAllComponents();

    LastActorLocation = GetTransform().GetLocation();
}

void ARoadIntersection::Destroyed()
{
    if (!GetName().StartsWith("REINST"))
    {
        UE_LOG(LogRoadEditor, Verbose, TEXT("[%s] Is being destroyed..."), *UKismetSystemLibrary::GetDisplayName(this));

        TGuardValue<bool> AutoRestore(GAllowActorScriptExecutionInEditor, true);
        DestroyModules();

        TArray<FRoadNetworkConnection> SavedConnections = ConnectedNodes;
        for (const FRoadNetworkConnection& Connection : SavedConnections)
        {
            if (IsValid(Connection.Node))
            {
                // Let the other thing know that we are being destroyed
                FRoadNodeParameters Parameters;
                IRoadNodeInterface::Execute_RoadNode_OnNodeModified(Connection.Node, Connection.Id, Parameters);
                // Finalize the disconnect.
                IRoadNodeInterface::Execute_RoadNode_OnDisconnected(Connection.Node, Connection.Id);
            }
        }
        ConnectedNodes.Empty();
        UE_LOG(LogRoadEditor, Verbose, TEXT("[%s] ... finished being destroyed"), *UKismetSystemLibrary::GetDisplayName(this));
    }

    Super::Destroyed();
}

void ARoadIntersection::SortConnections()
{
    Connections.Sort([&](const FIntersectionConnection& C0, const FIntersectionConnection& C1)
        {
            double C0Yaw = C0.Direction.Rotation().Yaw;
            double C1Yaw = C1.Direction.Rotation().Yaw;

            C0Yaw = C0Yaw < 0 ? 360 + C0Yaw : C0Yaw;
            C1Yaw = C1Yaw < 0 ? 360 + C1Yaw : C1Yaw;

            return C0Yaw < C1Yaw;
        }
    );

    for (int i = 0; i < Connections.Num(); i++)
    {
        Connections[i].Index = i;
    }

    // Have these two arrays maintain the same order.
    check(Connections.Num() == ConnectedNodes.Num());
    for (int32 Idx = 0; Idx < Connections.Num(); Idx += 1)
    {
        int32 OtherIdx = ConnectedNodes.IndexOfByPredicate([Id=Connections[Idx].Id](const FRoadNetworkConnection& Conn) {return Conn.Id == Id;});
        check(OtherIdx != INDEX_NONE);
        if ((OtherIdx != INDEX_NONE) && (OtherIdx != Idx))
        {
            ConnectedNodes.Swap(Idx, OtherIdx);
        }
    }
}

void ARoadIntersection::ValidateConnections()
{
    // TODO: Validate connection parameters here somehow

}

bool ARoadIntersection::FindClosestConnections(float Angle, FIntersectionConnection& ConnectionL, FIntersectionConnection& ConnectionR)
{
    if (Connections.Num() < 1)
    {
        return false;
    }

    SortConnections();

    int IndexR = 0;
    Angle = Angle < 0 ? Angle + 360 : Angle;
    for (int i = 0; i < Connections.Num(); i++)
    {
        float A = Connections[i].Direction.Rotation().Yaw;
        A = A < 0 ? A + 360 : A;
        if (A > Angle)
        {
            IndexR = i;
            break;
        }
    }
    int IndexL = ((IndexR - 1) + Connections.Num()) % Connections.Num();
    ConnectionL = Connections[IndexL];
    ConnectionR = Connections[IndexR];
    return true;
}

void ARoadIntersection::CorrectDirection(FVector& Direction, float MinAngle)
{
    FIntersectionConnection ConnL, ConnR;
    if (FindClosestConnections(Direction.Rotation().Yaw, ConnL, ConnR))
    {
        FRotator ConnLRot = ConnL.Direction.Rotation();
        FRotator ConnRRot = ConnR.Direction.Rotation();

        CorrectDirection(Direction, ConnL, ConnR, MinAngle);
    }
}

void ARoadIntersection::CorrectDirection(
    FVector& Direction,
    const FIntersectionConnection& ConnL,
    const FIntersectionConnection& ConnR,
    float MinAngle)
{
    if (ConnL == ConnR)
    {
        return;
    }

    FRotator Rotation = Direction.Rotation();
    FRotator ConnLRot = ConnL.Direction.Rotation();
    FRotator ConnRRot = ConnR.Direction.Rotation();

    ConnLRot.Yaw += MinAngle;
    ConnRRot.Yaw -= MinAngle;

    ConnLRot.Normalize();
    ConnRRot.Normalize();

    if (ConnLRot.Yaw < ConnRRot.Yaw)
    {       
        Rotation.Yaw = FMath::ClampAngle(Rotation.Yaw, ConnLRot.Yaw, ConnRRot.Yaw);
    }
    else
    {
        FRotator Mid = UKismetMathLibrary::RLerp(ConnLRot, ConnRRot, 0.5, true);
        if (ConnL == ConnR) {}
        Rotation.Yaw = Mid.Yaw;        
    }

    Direction = Rotation.Vector();
}


////////////////////////////////////////////////////////////////////////////////

void ARoadIntersection::FixupModulesParams()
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

            // NOTE: Intersections have spawned modules per connection
            for (int32 CIdx = 0; CIdx < Connections.Num(); CIdx += 1)
            {
                int32 ModuleIdx = (Idx * Connections.Num()) + CIdx;
                if (Modules.IsValidIndex(ModuleIdx))
                {
                    NewDesc.SpawnedModules.Add(Modules[ModuleIdx]);
                }
            }
        }

        ModulesParams.Classes.Empty();
        ModulesParams.Positions.Empty();
        MarkPackageDirty();
    }
}

void ARoadIntersection::SpawnModules(bool bDestroy)
{
    FixupModulesParams();

    if (bDestroy)
    {
        DestroyModules();
    }

    TArray<AActor*> SavedModules = Modules;
    Modules.Empty();
    UWorld* World = GetWorld();
    for (FSpawnModuleDesc& Descriptor : ModulesParams.ModulesToSpawn)
    {
        if (IsValid(Descriptor.ModuleClass))
        {
            // Spawn a module per connection per module class
            for (int32 CIdx = 0; CIdx < Connections.Num(); CIdx++)
            {
                ARoadModule* DefaultModule = Descriptor.ModuleClass->GetDefaultObject<ARoadModule>();

                FName EdgeId = Element->ElementEdges.IsValidIndex(CIdx) ? Element->ElementEdges[CIdx].Id : NAME_None;
                bool bIsFilteredEdge = (!Descriptor.SpecificEdgeIds.IsEmpty() && !Descriptor.SpecificEdgeIds.Contains(EdgeId)) || 
                    (!Descriptor.RemovedEdgeIds.IsEmpty() && Descriptor.RemovedEdgeIds.Contains(EdgeId));

                // Ignore bridge and non-left modules
                if ((DefaultModule->bIsBridgeModule && !ModulesParams.bSpawnBridges) || (Descriptor.Position != ERoadModulePosition::Left) || bIsFilteredEdge)
                {
                    Modules.Add(nullptr);
                    continue;
                }

                if (!Descriptor.SpawnedModules.IsValidIndex(CIdx))
                {
                    FActorSpawnParameters SpawnParameters;
                    SpawnParameters.Owner = this;
                    if (ARoadModule* Module = World->SpawnActor<ARoadModule>(Descriptor.ModuleClass, GetActorLocation(), GetActorRotation()))
                    {
                        UE_LOG(LogRoadEditor, Verbose, TEXT("[%s] Spawned module %s"), *UKismetSystemLibrary::GetDisplayName(this), *UKismetSystemLibrary::GetDisplayName(Module));
                        Module->Parent = this;
                        Modules.Add(Module);
                        Descriptor.SpawnedModules.Add(Module);
                    }
                }
            }
        }
    }

    // Destroy modules that are no longer referenced
    TArray<AActor*> DeadModules = TSet<AActor*>(SavedModules).Difference(TSet<AActor*>(Modules)).Array();
    for (AActor* DeadModule : DeadModules)
    {
        UCityKitElementUtils::SafeDeleteActor(DeadModule);
    }
    
    UpdateModules();
}

void ARoadIntersection::UpdateModules()
{
    FixupModulesParams();

    for (const FSpawnModuleDesc& Descriptor : ModulesParams.ModulesToSpawn)
    {
        for (auto Module : Descriptor.SpawnedModules)
        {
            if (IsValid(Module.Get()))
            {
                UpdateModule(Module.Get());
            }
        }
    }
    
    UCityKitElementUtils::TryForceRunConstructionScipts(Modules);
}

void ARoadIntersection::UpdateModule(ARoadModule* Module)
{
    if (IsValid(Module))
    {
        int Index = Modules.Find(Module);
        if (Index != -1)
        {
            UKismetSystemLibrary::TransactObject(Module);
            UE_LOG(LogRoadEditor, Verbose, TEXT("[%s] Captured %s in the transaction buffer"), *UKismetSystemLibrary::GetDisplayName(this), *UKismetSystemLibrary::GetDisplayName(Module));
            Module->Parent = this;
            Module->ModulePosition = ERoadModulePosition::Left;
            if (USplineComponent* ModuleSpline = Cast<USplineComponent>(Module->GetComponentByClass(USplineComponent::StaticClass())))
            {
                ModuleSpline->ClearSplinePoints();
                int32 ConnIdx = Index % Connections.Num();
                if (Connections.IsValidIndex(ConnIdx))
                {
                    const FCityKitElementEdge& Edge = Element->ElementEdges[ConnIdx];
                    Module->ModuleEdgeId = Edge.Id;
                    Module->ModuleEdgeTags = Edge.Tags;
                    if (Edge.Tags.HasTag(Tag_CityBLD_Detail_Edge_Border_Right))
                    {
                        Module->ModulePosition = ERoadModulePosition::Right;
                    }
                    else if (Edge.Tags.HasTag(Tag_CityBLD_Detail_Edge_Centerline))
                    {
                        Module->ModulePosition = ERoadModulePosition::Center;
                    }
                    UCitySplineAlgorithms::SetSplineCurvesOnComponent(ModuleSpline, Edge.SplineCurve);
                }
            }
            if (UCityKitElementComponent* ElementComp = Module->FindComponentByClass<UCityKitElementComponent>())
            {
                ElementComp->ElementParent = this;
            }
        }
    }
}

void ARoadIntersection::UpdateModulesAtConnection(const FIntersectionConnection& Connection)
{
    int32 ConnectionIndex = Connections.IndexOfByPredicate([&](const FIntersectionConnection& Conn) {return Conn.Id == Connection.Id;});
    // Update this module and the ones to the left and right.
    TArray<int32> Indices = {
        ConnectionIndex,
        (ConnectionIndex - 1 + Connections.Num()) % Connections.Num(),
        (ConnectionIndex + 1 + Connections.Num()) % Connections.Num()
    };

    if (Connections.IsValidIndex(ConnectionIndex))
    {
        for (const FSpawnModuleDesc& Descriptor : ModulesParams.ModulesToSpawn)
        {
            for (int32 CIdx : Indices)
            {
                if (Descriptor.SpawnedModules.IsValidIndex(CIdx) && Descriptor.SpawnedModules[CIdx].IsValid())
                {
                    UpdateModule(Descriptor.SpawnedModules[CIdx].Get());
                }
            }
        }
    }
}

void ARoadIntersection::DestroyModules()
{
    for (FSpawnModuleDesc& Descriptor : ModulesParams.ModulesToSpawn)
    {
        for (auto ModuleRef : Descriptor.SpawnedModules)
        {
            if (ModuleRef.IsValid())
            {
                UE_LOG(LogRoadEditor, Verbose, TEXT("[%s] Deleting module %s"), *UKismetSystemLibrary::GetDisplayName(this), *UKismetSystemLibrary::GetDisplayName(ModuleRef.Get()));
                UCityKitElementUtils::SafeDeleteActor(ModuleRef.Get());
            }
        }

        Descriptor.SpawnedModules.Empty();
    }

    for (int i = 0; i < Modules.Num(); i++)
    {
        if (IsValid(Modules[i]))
        {
            UE_LOG(LogRoadEditor, Verbose, TEXT("[%s] Deleting module %d %s"), *UKismetSystemLibrary::GetDisplayName(this), i, *UKismetSystemLibrary::GetDisplayName(Modules[i]));
            Modules[i]->Destroy();
        }
    }
    Modules.Reset();
}

int32 ARoadIntersection::MakeConnectionIdV2()
{
    int32 NewId{ 0 };
    URoadNetworkSubsystem::Get(this)->AllocateUniqueId(NewId);
    return NewId;
}
 
////////////////////////////////////////////////////////////////////////////////
// RoadNodeInterface

int32 ARoadIntersection::RoadNode_Connect_Implementation(AActor* TargetNode, FName SelfPoint, FName TargetPoint)
{    
    int32 Id = -1;

    FRoadNetworkConnection* OldConnection = ConnectedNodes.FindByPredicate([&](auto& Connection) {
        return Connection.Node == TargetNode && Connection.NodePoint.IsEqual(TargetPoint);
        });
    
    bool Exists = !!OldConnection;
    if (Exists) Id = OldConnection->Id;
    
    FRoadNetworkConnection NewtorkConnection;
    SetNetworkConnection(TargetNode, SelfPoint, TargetPoint, NewtorkConnection, Id);
    
    if (!Exists)
    {
        IRoadNodeInterface::Execute_RoadNode_OnConnected(TargetNode, this, NewtorkConnection);
        return NewtorkConnection.Id;
    }

    return Id;
}

int32 ARoadIntersection::RoadNode_OnConnected_Implementation(AActor* Node, FRoadNetworkConnection& Connection)
{
    FRoadNetworkConnection NewConnection;
    if (Connection.Id == -1)
    {
        Connection.Id = MakeConnectionIdV2();
    }

    bool Exists = SetNetworkConnection(
        Node,
        Connection.NodePoint, 
        Connection.Point, 
        NewConnection,
        Connection.Id
    );
    
    return Connection.Id;
}

void ARoadIntersection::RoadNode_Update_Implementation(bool bRebuild)
{
    UpdateConnectionsFromNodes(bRebuild);
    //UpdateConnectionsFromNodes(bRebuild); /// @FIXME: why does this need to run twice?
    SpawnModules();
}

void ARoadIntersection::RoadNode_OnNodeModified_Implementation(int32 Id, const FRoadNodeParameters& Parameters)
{
    if (FRoadNetworkConnection* Connection = ConnectedNodes.FindByKey(Id))
    {
        UpdateConnectionFromNode(Id, Parameters);
    }
}

void ARoadIntersection::RoadNode_OnDisconnected_Implementation(int32 Id)
{    
    AActor* OtherNode {nullptr};
    int Index = ConnectedNodes.IndexOfByKey(Id);
    bool bShouldRebuild = false;
    if (Index != INDEX_NONE) 
    {
        OtherNode = ConnectedNodes[Index].Node;
        ConnectedNodes.RemoveAt(Index);
        bShouldRebuild = true;
    }
    Index = Connections.IndexOfByPredicate([Id](const FIntersectionConnection& Connection) -> bool
    {
        return Connection.Id == Id; 
    });
    if (Index != INDEX_NONE)
    {
        Connections.RemoveAt(Index);
        bShouldRebuild = true;
    }

    if ((Connections.Num() <= 2) && !IsActorBeingDestroyed() && OtherNode && OtherNode->IsActorBeingDestroyed())
    {
        UCityKitElementUtils::SafeDeleteActor(this);
        //IRoadNodeInterface::Execute_RoadNode_Update(this, true);
    }
    else if (bShouldRebuild && OtherNode && OtherNode->IsActorBeingDestroyed())
    {
        // When we delete a connection, our connecting nodes also need an update
        IRoadNodeInterface::Execute_RoadNode_Update(this, true);
    }
}

void ARoadIntersection::RoadNode_GetConnections_Implementation(TArray<FRoadNetworkConnection>& OutConnections) const
{
    OutConnections = ConnectedNodes;
}

void ARoadIntersection::RoadNode_GetParameters_Implementation(int32 Id, FRoadNodeParameters& OutParameters) const
{    
    if (const FIntersectionConnection* Connection = Connections.FindByKey(Id))
    {
        FTransform Transform = GetActorTransform();
        OutParameters.SnapPoint = Transform.TransformPosition(Connection->SnapPoint);
        OutParameters.Direction = Transform.TransformVector(Connection->Direction).GetSafeNormal();
        OutParameters.bSnapPointIsEdgeOfDeadZone = true;
    }
}

void ARoadIntersection::RoadNode_Transact_Implementation()
{
    Transact();
#if 0
    Modify();
    for (auto& Connection : ConnectedNodes)
    {
        if (UKismetSystemLibrary::DoesImplementInterface(Connection.Node, URoadNodeInterface::StaticClass()))
        {
            IRoadNodeInterface::Execute_RoadNode_Transact(Connection.Node);
        }
    }
#endif
}

void ARoadIntersection::RoadNode_BindRoadNodeModifiedDelegate_Implementation(const FOnRoadNodeModified& Delegate)
{
    ModifiedListeners.Add(Delegate);
}

void ARoadIntersection::RoadNode_GetModulesAssignedToEdge_Implementation(const FCityKitElementEdgeRef& EdgeRef, TArray<ARoadModule*>& OutModules)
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

void ARoadIntersection::RoadNode_AssignModuleToEdge_Implementation(const FCityKitElementEdgeRef& EdgeRef, const FSpawnModuleDesc& SpawnDescriptor)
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

void ARoadIntersection::RoadNode_RemoveModulesFromEdge_Implementation(const FCityKitElementEdgeRef& EdgeRef)
{
    for (int32 DIdx = 0; DIdx < ModulesParams.ModulesToSpawn.Num(); DIdx += 1)
    {
        FSpawnModuleDesc& Descriptor = ModulesParams.ModulesToSpawn[DIdx];
        for (int32 Idx = 0; Idx < Descriptor.SpawnedModules.Num(); Idx += 1)
        {
            TSoftObjectPtr<ARoadModule> SoftModule = Descriptor.SpawnedModules[Idx];
            if (IsValid(SoftModule.Get()) && (SoftModule.Get()->ModuleEdgeId == EdgeRef.Id))
            {
                Descriptor.RemovedEdgeIds.AddUnique(EdgeRef.Id);
                UCityKitElementUtils::SafeDeleteActor(SoftModule.Get());
                Descriptor.SpawnedModules[Idx] = nullptr;
            }
        }

        if ((Descriptor.SpecificEdgeIds.Num() > 0) && (Descriptor.SpecificEdgeIds == Descriptor.RemovedEdgeIds))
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