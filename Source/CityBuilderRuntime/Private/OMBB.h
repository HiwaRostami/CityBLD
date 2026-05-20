// Copyright 2023 WorldBLD. All rights reserved. 

#include "CoreMinimal.h"
#include "Polygon2.h"
#include "Intersection/IntrLine2Line2.h"

// Calculate 2D Oriented Minimum Bounding Box
void CalcOMBB(const TArray<FVector2d>& Polygon, TArray<FVector2d>& OMBB)
{    
    //See https://geidav.wordpress.com/2014/01/23/computing-oriented-minimum-bounding-boxes-in-2d/

    // Check if input polygon is convex    
    TArray<FVector2d> ConvexHull;
    if (!FPolygon2d(Polygon).IsConvex())
    {
        TArray<int> Indices;
        ConvexHull2D::ComputeConvexHull(Polygon, Indices);        
        for (int i = 0; i < Indices.Num(); i++)
        {
            ConvexHull.Push(Polygon[Indices[i]]);
        }
    }
    else
    {
        ConvexHull = Polygon;
    }
    
    // Initialize attributes
    double BestOBBArea = INFINITY;
    FVector2d BestOBB[4];

    // LeftStart, LeftDir, RightStart, RightDir, TopStart, TopDir, BottomStart, BottomDir
    auto UpdateOMBB = [&](FVector2d* Points)
        {                                    
            // UpperLeft, UpperRight, BottomLeft, BottomRight
            int Idx[] {
                0, 1, 4, 5,
                2, 3, 4, 5,
                6, 7, 0, 1,
                6, 7, 2, 3                
            };

            FVector2d Result[4];
            for (int i = 0; i < 4; i++)
            {                
                int j = i * 4;            
                const FLine2d Line1(Points[Idx[j]],     Points[Idx[j + 1]]);
                const FLine2d Line2(Points[Idx[j + 2]], Points[Idx[j + 3]]);
                FIntrLine2Line2d LineIsec(Line1, Line2);
                LineIsec.Compute();
                Result[i] = LineIsec.Point;
            }                       

            double DistLeftRight = FVector2d::Distance(Result[0], Result[1]);
            double DistTopBottom = FVector2d::Distance(Result[0], Result[2]);
            double OBBArea = DistLeftRight * DistTopBottom;
            
            // UpperLeft, BottomLeft, BottomRight, UpperRight
            if (OBBArea < BestOBBArea)
            {                
                BestOBB[0] = Result[0]; 
                BestOBB[1] = Result[2];
                BestOBB[2] = Result[3];
                BestOBB[3] = Result[1];
                BestOBBArea = OBBArea;
            }
        };
       
    // Compute directions of convex hull edges    
    TArray<FVector2d> EdgeDirs;
    for (int i = 0; i < ConvexHull.Num(); i++)
    {        
        FVector2d Dir = ConvexHull[(i + 1) % ConvexHull.Num()] - ConvexHull[i];
        EdgeDirs.Push(Dir.GetSafeNormal());        
    }

    // Compute extreme points
    FVector2d MinPt(INFINITY, INFINITY);
    FVector2d MaxPt(-INFINITY, -INFINITY);
    int LeftIdx {0}, RightIdx {0}, TopIdx {0}, BottomIdx {0};

    for (int i = 0; i < ConvexHull.Num(); i++)
    {
        FVector2d Pt = ConvexHull[i];

        if (Pt.X < MinPt.X)
        {
            MinPt.X = Pt.X;
            LeftIdx = i;
        }

        if (Pt.X > MaxPt.X)
        {
            MaxPt.X = Pt.X;
            RightIdx = i;
        }

        if (Pt.Y < MinPt.Y)
        {
            MinPt.Y = Pt.Y;
            BottomIdx = i;
        }

        if (Pt.Y > MaxPt.Y)
        {
            MaxPt.Y = Pt.Y;
            TopIdx = i;
        }
    }

    // Initial caliper lines + directions
    //
    //        top
    //      <-------
    //      |      A
    //      |      | right
    // left |      |
    //      V      |
    //      ------->
    //       bottom
     
    FVector2d LeftDir(0, -1);
    FVector2d RightDir(0, 1);
    FVector2d TopDir(-1, 0);
    FVector2d BottomDir(1, 0);

    // Rotating caliper algorithm
    for (int i = 0; i < ConvexHull.Num(); i++)
    {        
        // Left, Right, Top, Bottom
        TArray<double> Phis
        {
            FMath::Acos(LeftDir.Dot(EdgeDirs[LeftIdx])),
            FMath::Acos(RightDir.Dot(EdgeDirs[RightIdx])),
            FMath::Acos(TopDir.Dot(EdgeDirs[TopIdx])),
            FMath::Acos(BottomDir.Dot(EdgeDirs[BottomIdx])),
        };
                
        int LineWithSmallestAngle = Phis.IndexOfByKey(FMath::Min(Phis));

        switch (LineWithSmallestAngle)
        {
        case 0: // Left
            LeftDir = EdgeDirs[LeftIdx];
            RightDir = LeftDir * -1;            
            TopDir = { LeftDir.Y, -LeftDir.X };
            BottomDir = TopDir * -1;            
            LeftIdx = (LeftIdx + 1) % ConvexHull.Num();
            break;
        case 1: // Right
            RightDir = EdgeDirs[RightIdx];
            LeftDir = RightDir * -1;            
            TopDir = FVector2d(LeftDir.Y, -LeftDir.X);
            BottomDir = TopDir * -1;            
            RightIdx = (RightIdx + 1) % ConvexHull.Num();
            break;
        case 2: // Top
            TopDir = EdgeDirs[TopIdx];
            BottomDir = TopDir * -1;            
            LeftDir = { BottomDir.Y, -BottomDir.X };
            RightDir = LeftDir * -1;            
            TopIdx = (TopIdx + 1) % ConvexHull.Num();
            break;
        case 3: // Bottom
            BottomDir = EdgeDirs[BottomIdx];
            TopDir = BottomDir * -1;            
            LeftDir = { BottomDir.Y, -BottomDir.X };
            RightDir = LeftDir * -1;            
            BottomIdx = (BottomIdx + 1) % ConvexHull.Num();
            break;
        }

        FVector2d Points[] = { 
            ConvexHull[LeftIdx], LeftDir,
            ConvexHull[RightIdx], RightDir,
            ConvexHull[TopIdx], TopDir,
            ConvexHull[BottomIdx], BottomDir 
        };
        
        UpdateOMBB(&Points[0]);
    }    

    OMBB.Reset(4);
    OMBB.Append(BestOBB);
}
