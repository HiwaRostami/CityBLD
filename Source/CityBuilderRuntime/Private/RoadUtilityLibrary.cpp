// Copyright 2023 WorldBLD. All rights reserved.


#include "RoadUtilityLibrary.h"
#include "Math/NumericLimits.h"
#include "GeometryScript/PolyPathFunctions.h"
#include "DrawDebugHelpers.h"
#include "SegmentTypes.h"

#include "JsonObjectConverter.h"

#if WITH_EDITOR
#include "LandscapeProxy.h"
#include "LandscapeInfo.h"
#include "Landscape.h"
#include "CityKitElementUtils.h"
#endif

#include "RoadControlSplineComponent.h"

#define SWS ESplineCoordinateSpace::World

using namespace UE::Geometry;
using namespace UE::Math;


FSplinePoint URoadUtilityLibrary::GetSplinePoint(USplineComponent* Spline, int Index, ESplineCoordinateSpace::Type CoordSpace)
{
	return FSplinePoint(Index,
		Spline->GetLocationAtSplineInputKey(Index, CoordSpace),
		Spline->GetArriveTangentAtSplinePoint(Index, CoordSpace),
		Spline->GetLeaveTangentAtSplinePoint(Index, CoordSpace),
		Spline->GetRotationAtSplinePoint(Index, CoordSpace),
		Spline->GetScaleAtSplinePoint(Index),
		Spline->GetSplinePointType(Index)
	);
}

void URoadUtilityLibrary::SetSplinePoint(USplineComponent* Spline, const FSplinePoint& Point, int Index, ESplineCoordinateSpace::Type CoordSpace, bool UpdateSpline)
{
	Spline->SetLocationAtSplinePoint(Index, Point.Position, CoordSpace, false);
	Spline->SetTangentsAtSplinePoint(Index, Point.ArriveTangent, Point.LeaveTangent, CoordSpace, false);
	Spline->SetRotationAtSplinePoint(Index, Point.Rotation, CoordSpace, false);
	Spline->SetScaleAtSplinePoint(Index, Point.Scale, false);
	Spline->SetSplinePointType(Index, Point.Type, false);
	if (UpdateSpline)
		Spline->UpdateSpline();
}

void URoadUtilityLibrary::GetSplinePoints(USplineComponent* Spline, TArray<FSplinePoint>& Points, int Begin, int End, ESplineCoordinateSpace::Type CoordSpace)
{
	for (int i = Begin; i <= End; i++)
	{
		FSplinePoint Point = GetSplinePoint(Spline, i, CoordSpace);
		Points.Push(Point);
	}
}

void URoadUtilityLibrary::InsertSplinePoint(USplineComponent* Spline, int Index, FVector WorldLocation, ESplinePointType::Type SplinePointType, bool UpdateSpline)
{
	float InputKey = Spline->FindInputKeyClosestToWorldLocation(WorldLocation);
	float t = InputKey - floor(InputKey);

	FVector PrevInTangent = Spline->GetArriveTangentAtSplinePoint(Index - 1, ESplineCoordinateSpace::World);
	FVector NextOutTangent = Spline->GetLeaveTangentAtSplinePoint(Index, ESplineCoordinateSpace::World);

	FVector Points[4][4];

	FVector CP0 = Spline->GetLocationAtSplinePoint(Index - 1, ESplineCoordinateSpace::World);
	FVector CP1 = CP0 + Spline->GetLeaveTangentAtSplinePoint(Index - 1, ESplineCoordinateSpace::World) * 1 / 3;
	FVector CP3 = Spline->GetLocationAtSplinePoint(Index, ESplineCoordinateSpace::World);
	FVector CP2 = CP3 - Spline->GetArriveTangentAtSplinePoint(Index, ESplineCoordinateSpace::World) * 1 / 3;

	Points[0][0] = CP0;
	Points[0][1] = CP1;
	Points[0][2] = CP2;
	Points[0][3] = CP3;

	for (int i = 1; i < 4; i++)
	{
		for (int j = 0; j < 3; j++)
		{
			Points[i][j] = (1 - t) * Points[i - 1][j] + t * Points[i - 1][j + 1];
		}
	}

	Spline->AddSplinePointAtIndex(WorldLocation, Index, ESplineCoordinateSpace::World, false);
	Spline->SetSplinePointType(Index, SplinePointType, false);
	
	FVector FirstP0 = Points[0][0];
	FVector FirstP1 = Points[1][0];
	FVector FirstP2 = Points[2][0];
	FVector FirstP3 = Points[3][0];

	FVector SecondP0 = Points[3][0];
	FVector SecondP1 = Points[2][1];
	FVector SecondP2 = Points[1][2];
	FVector SecondP3 = Points[0][3];

	FVector FirstT0 = (FirstP1 - FirstP0) * 3;
	FVector FirstT1 = (FirstP3 - FirstP2) * 3;
	FVector SecondT0 = (SecondP1 - SecondP0) * 3;
	FVector SecondT1 = (SecondP3 - SecondP2) * 3;

	if (SplinePointType == ESplinePointType::Curve || SplinePointType == ESplinePointType::CurveCustomTangent)
	{
		Spline->SetTangentsAtSplinePoint(Index, FirstT1, SecondT0, ESplineCoordinateSpace::World, false);
	}

	ESplinePointType::Type NextPointType = Spline->GetSplinePointType(Index - 1);
	if (NextPointType == ESplinePointType::Curve || NextPointType == ESplinePointType::CurveCustomTangent)
	{
		Spline->SetTangentsAtSplinePoint(Index - 1, PrevInTangent, FirstT0, ESplineCoordinateSpace::World, false);
	}
	
	NextPointType = Spline->GetSplinePointType(Index + 1);
	if (NextPointType == ESplinePointType::Curve || NextPointType == ESplinePointType::CurveCustomTangent)
	{
		Spline->SetTangentsAtSplinePoint(Index + 1, SecondT1, NextOutTangent, ESplineCoordinateSpace::World, false);
	}

	if (UpdateSpline)
	{
		Spline->UpdateSpline();
	}	

}

void URoadUtilityLibrary::SampleSplineToTransforms(
	const USplineComponent* Spline,
	float TimeBegin, float TimeEnd,
	TArray<FTransform>& Frames,
	TArray<double>& FrameTimes,
	FGeometryScriptSplineSamplingOptions SamplingOptions,
	FTransform RelativeTransform,
	bool bIncludeScale)
{
	Frames.Reset();
	FrameTimes.Reset();

	// Currently ErrorTolerance sampling can only be done via Spline->ConvertSplineToPolyLine, which only returns a list of points.
	// To convert to Transforms we would have to reverse-engineer the Time at each Point which could be very expensive...
	if (SamplingOptions.SampleSpacing == EGeometryScriptSampleSpacing::ErrorTolerance)
	{
		UE_LOG(LogTemp, Warning, TEXT("SampleSplineToTransforms: ErrorTolerance sampling mode is currently not supported, falling back to UniformDistance"));
		SamplingOptions.SampleSpacing = EGeometryScriptSampleSpacing::UniformDistance;
	}

	if (Spline != nullptr)
	{
		bool bIsLoop = Spline->IsClosedLoop();

		float Duration = TimeEnd - TimeBegin;

		bool bUseConstantVelocity = SamplingOptions.SampleSpacing == EGeometryScriptSampleSpacing::UniformDistance;
		int32 UseSamples = FMath::Max(2, SamplingOptions.NumSamples); // Always use at least 2 samples
																		// In non-loops, we adjust DivNum so we exactly sample the end of the spline
																		// In loops we don't sample the endpoint, by convention, as it's the same as the start
		float DivNum = float(UseSamples - (int32)!bIsLoop);
		Frames.Reserve(UseSamples);
		FrameTimes.Reserve(UseSamples);
		for (int32 Idx = 0; Idx < UseSamples; Idx++)
		{
			float Time = TimeBegin + Duration * (float)Idx / (DivNum-1);
			FTransform Transform = Spline->GetTransformAtTime(Time, SamplingOptions.CoordinateSpace, bUseConstantVelocity, bIncludeScale);
			FTransform::Multiply(&Transform, &RelativeTransform, &Transform);
			Frames.Add(Transform);
			FrameTimes.Add(Time);
		}
	}
}

float URoadUtilityLibrary::FindInputKeyClosestToWorldLocationInRange(const USplineComponent* Spline, const FVector& WorldLocation, int Begin, int End)
{
	if (!Spline)
	{
		UE_LOG(LogTemp, Warning, TEXT("FindInputKeyClosestToWorldLocationInRange: No spline"));
		return 0.0f;
	}

	FVector PointInSpace = Spline->GetComponentTransform().InverseTransformPosition(WorldLocation);
	const int32 NumPoints = Spline->GetNumberOfSplinePoints();
	const int32 NumSegments = Spline->IsClosedLoop() ? NumPoints : NumPoints - 1;
	
	Begin = FMath::Clamp(Begin, 0, NumSegments);
	End = FMath::Clamp(End, 0, NumSegments);	
	if (End < Begin)
	{
		Swap(Begin, End);
	}

	if (NumPoints > 1)
	{
		float BestDistanceSq;		
		float BestResult = Spline->SplineCurves.Position.InaccurateFindNearestOnSegment(PointInSpace, Begin, BestDistanceSq);
		float BestSegment = 0;
		for (int32 Segment = Begin; Segment < End; ++Segment)
		{
			float LocalDistanceSq;
			float LocalResult = Spline->SplineCurves.Position.InaccurateFindNearestOnSegment(PointInSpace, Segment, LocalDistanceSq);
			if (LocalDistanceSq < BestDistanceSq)
			{
				BestDistanceSq = LocalDistanceSq;
				BestResult = LocalResult;
				BestSegment = (float)Segment;
			}
		}		
		return BestResult;
	}

	if (NumPoints == 1)
	{		
		return Spline->SplineCurves.Position.Points[0].InVal;
	}

	return 0.0f;
}

FVector URoadUtilityLibrary::GetAverageLocation(const TArray<FVector>& Points)
{
	FVector Sum(0,0,0);
	FVector Average(0,0,0);

	for (int32 i = 0; i < Points.Num(); i++)
	{				
		Sum += Points[i];			
	}
	
	if (Points.Num() > 0)
	{
		Average = Sum / ((float)Points.Num());
	}

	return Average;
}

//
//bool URoadUtilityLibrary::TestClothoid(FVector2D p0, double a0, FVector2D p1, double a1, TArray<FVector>& Points, int numPoints, double tolerance)
//{		
//	auto pointsOnClothoid = [](double x0, double y0, double theta0, double kappa, double dkappa, double L, int npts, FVector* Out)
//	{		
//		int LenSeg = L / npts;
//
//		for (int i = 0; i < npts; i++)
//		{
//			double C, S;
//
//			Clothoid::GeneralizedFresnelCS(1, dkappa * std::pow(i, 2), kappa * i, theta0, &C, &S);
//
//			Out[i] = FVector(x0 + i * C, y0 + i * S, 0.f);
//		}
//	};
//
//	if (Distance(p0, p1) < 1.f)
//	{
//		return false;
//	}
//
//	p0 *= 0.001;
//	p1 *= 0.001;
//
//	double k, dk, L;
//	int Res = Clothoid::buildClothoid(p0.X, p0.Y, a0, p1.X, p1.Y, a1, k, dk, L);
//
//
//	//int npts = int(L * 0.001);
//	int npts = numPoints;
//	if (npts < 2)
//	{
//		return false;
//	}
//
//	FVector* points = new FVector[npts];
//	pointsOnClothoid(p0.X, p0.Y, a0, k, dk, L, npts, points);
//	for (int i = 0; i < npts; i++)
//	{
//		points[i] = points[i] * 1000.0;
//	}
//
//
//	Points.Append(points, npts);
//
//	//UWorld* W = GEngine->GetWorld();
//	//FlushPersistentDebugLines(W);
//	/*for (int i = 0; i < npts; i++)
//	{
//		DrawDebugPoint(W, points[i], 40, FColor::White, false, 0.1f);
//		UE_LOG(LogTemp, Warning, TEXT("%.3f %.3f"), points[i].X, points[i].Y)
//	}*/
//
//	delete[] points;
//	return true;
//}

void URoadUtilityLibrary::InvertSpline(USplineComponent* Spline)
{	
	auto Position = Spline->SplineCurves.Position.Points.GetData();
	auto Rotation = Spline->SplineCurves.Rotation.Points.GetData();
	auto Scale = Spline->SplineCurves.Scale.Points.GetData();

	for (int i = 0; i < Spline->GetNumberOfSplinePoints(); i++)
	{
		int v = Spline->GetNumberOfSplinePoints() - 1 - i;		
		Position[i].InVal = v;
		Position[i].ArriveTangent = Position[i].ArriveTangent * -1;
		Position[i].LeaveTangent = Position[i].LeaveTangent * -1;

		Rotation[i].InVal = v;
		Scale[i].InVal = v;
	}
	
	auto SortPoints = [](const auto A, const auto B) { return A.InVal < B.InVal; };
	Spline->SplineCurves.Position.Points.Sort(SortPoints);
	Spline->SplineCurves.Rotation.Points.Sort(SortPoints);
	Spline->SplineCurves.Scale.Points.Sort(SortPoints);

	Spline->UpdateSpline();
	//Spline->bSplineHasBeenEdited = true;	
}

// Append Spline2 to Spline1 at Point bEnd true - last point, bEnd false - first
// Spline2 connection point is always 0
void URoadUtilityLibrary::AppendSpline(USplineComponent* Spline1, const USplineComponent* Spline2, bool bEnd, bool UpdateSpline)
{		
	FTransform Transform = Spline2->GetComponentTransform() * Spline1->GetComponentTransform().Inverse();

	int NumPoints1 = Spline1->GetNumberOfSplinePoints();
	int NumPoints2 = Spline2->GetNumberOfSplinePoints();
	int NumPoints = NumPoints1 + NumPoints2;
	int InsertPos = bEnd ? NumPoints1 : 0;	

	auto& Position = Spline1->SplineCurves.Position.Points;
	auto& Rotation = Spline1->SplineCurves.Rotation.Points;
	auto& Scale    = Spline1->SplineCurves.Scale.Points;

	Position.Insert(Spline2->SplineCurves.Position.Points, InsertPos);
	Rotation.Insert(Spline2->SplineCurves.Rotation.Points, InsertPos);
	Scale.Insert(Spline2->SplineCurves.Scale.Points, InsertPos);	

	for (int i = 0; i < NumPoints; i++)
	{		
		if ((bEnd && i >= NumPoints1) || (!bEnd && i < NumPoints2))
		{			
			Position[i].OutVal = Transform.TransformPosition(Position[i].OutVal);
			Rotation[i].OutVal = Transform.TransformRotation(Rotation[i].OutVal);
		}

		Position[i].InVal = i;
		Rotation[i].InVal = i;
		Scale[i].InVal = i;
	}	
	
	if (UpdateSpline)
	{
		Spline1->bSplineHasBeenEdited = true;
		Spline1->UpdateSpline();
	}
}

void URoadUtilityLibrary::CutSpline(USplineComponent* Spline, float InputKey, bool bDirection, ESplinePointType::Type NewPointType)
{
	if (!Spline)
		return;
	int NumPoints = Spline->GetNumberOfSplinePoints();
	if (NumPoints < 2)
		return;

	int NewIndex = FMath::CeilToInt(InputKey);
	bool bInputKeyIsPoint = FMath::Fmod(InputKey, 1) <= KINDA_SMALL_NUMBER;
	if (!bInputKeyIsPoint)
	{				
		FVector NewPointLocation = Spline->GetLocationAtSplineInputKey(InputKey, SWS);
		//URoadUtilityLibrary::InsertSplinePoint(Spline, NewIndex, NewPointLocation, NewPointType, false);
		Spline->AddSplinePointAtIndex(NewPointLocation, NewIndex, SWS, false);
		Spline->SetSplinePointType(NewIndex, NewPointType, false);
	}	

	int NumPointsToRemove = bDirection ? Spline->GetNumberOfSplinePoints() - NewIndex - 1: NewIndex;
	for (int i = 0; i < NumPointsToRemove; i++)
	{
		Spline->RemoveSplinePoint(bDirection ? Spline->GetNumberOfSplinePoints() - 1 : 0, false);
	}
	Spline->UpdateSpline();
}

void URoadUtilityLibrary::FindClosestSplinePointAmongActors(const TArray<AActor*>& Actors, const FVector& Location, const FString& ComponentName, FVector& Point, AActor*& Actor, float& Ik)
{
	float ClosestDistance = MAX_flt;

	for (int i = 0; i < Actors.Num(); i++)
	{
		AActor* CurrentActor = Actors[i];
		if (!CurrentActor)
			continue;

		TArray<USplineComponent*> Components;
		CurrentActor->GetComponents<USplineComponent>(Components);
		for (USplineComponent* Spline : Components)
		{
			if (Spline && Spline->GetName().Equals(ComponentName))
			{
				const FTransform& Transform = Spline->GetComponentTransform();
				for (const FInterpCurvePointVector& CurvePoint : Spline->SplineCurves.Position.Points)
				{
					FVector CurvePointLocation = Transform.TransformPosition(CurvePoint.OutVal);
					float Distance = FVector::DistSquared(CurvePointLocation, Location);
					if (Distance < ClosestDistance)
					{
						ClosestDistance = Distance;
						Actor = CurrentActor;
						Point = CurvePointLocation;
						Ik = CurvePoint.InVal;
					}
				}
			}
		}
	}
}


bool URoadUtilityLibrary::ConvertSplineToPolyLineWithDistances(const USplineComponent* Spline, ESplineCoordinateSpace::Type CoordinateSpace, float MaxSquareDistanceFromSpline, TArray<FVector>& OutPoints, TArray<double>& OutDistances, float IkBegin, float IkEnd)
{
	if (!Spline)
	{
		return false;
	}
	if (IkEnd == 0.0f)
	{
		IkEnd = Spline->GetNumberOfSplinePoints() - 1;
	}	
	
	int32 NumSplinePoints = Spline->GetNumberOfSplinePoints();
	int32 BeginPointIndex = FMath::Clamp(FMath::FloorToInt(IkBegin), 0, NumSplinePoints - 1);
	int32 EndPointIndex = FMath::Clamp(FMath::CeilToInt(IkEnd), 0, NumSplinePoints - 1);
	int32 NumPoints = EndPointIndex - BeginPointIndex + 1;
	int32 NumSegments = (Spline->IsClosedLoop() ? NumPoints : NumPoints - 1);
	if (NumSegments < 1)
	{
		return false;
	}

	OutPoints.Empty();
	OutDistances.Empty();
	OutPoints.Reserve(NumSegments * 2); // We sub-divide each segment in at least 2 sub-segments, so let's start with this amount of points
	OutDistances.Reserve(NumSegments * 2);

	TArray<FVector> SegmentPoints;
	TArray<double> Distances;
	for (int32 SegmentIndex = BeginPointIndex; SegmentIndex < NumSegments + BeginPointIndex; ++SegmentIndex)
	{
		if (URoadUtilityLibrary::ConvertSplineSegmentToPolyLineWithDistances(Spline, SegmentIndex, CoordinateSpace, MaxSquareDistanceFromSpline, SegmentPoints, Distances))
		{
			if (OutPoints.Num() > 0)
			{
				check(OutPoints.Last() == SegmentPoints[0]); // our last point must be the same as the new segment's first
				OutPoints.RemoveAt(OutPoints.Num() - 1);
				OutDistances.RemoveAt(OutDistances.Num() - 1);
			}
			OutPoints.Append(SegmentPoints);
			OutDistances.Append(Distances);
		}
	}

	return (OutPoints.Num() > 0);
}

bool URoadUtilityLibrary::ConvertSplineSegmentToPolyLineWithDistances(const USplineComponent* Spline, int32 SplinePointStartIndex, ESplineCoordinateSpace::Type CoordinateSpace, float MaxSquareDistanceFromSpline, TArray<FVector>& OutPoints, TArray<double>& OutDistances)
{
	OutPoints.Empty();
	OutDistances.Empty();

	const double StartDist = Spline->GetDistanceAlongSplineAtSplinePoint(SplinePointStartIndex);
	const double StopDist = Spline->GetDistanceAlongSplineAtSplinePoint(SplinePointStartIndex + 1);

	const int32 NumLines = 2; // Dichotomic subdivision of the spline segment
	double Dist = StopDist - StartDist;
	if (Dist == 0.0)
	{
		return false;
	}
	double SubstepSize = Dist / NumLines;
	if (SubstepSize == 0.0)
	{
		// Make sure there's at least 1 sub-step so that we get a single spline vertex for constant interpolation : 
		SubstepSize = StopDist + 1.0;
	}

	double SubstepStartDist = StartDist;
	for (int32 i = 0; i < NumLines; ++i)
	{
		double SubstepEndDist = SubstepStartDist + SubstepSize;
		TArray<FVector> NewPoints;
		TArray<double> Distances;
		// Recursively sub-divide each segment until the requested precision is reached :
		if (Spline->DivideSplineIntoPolylineRecursiveWithDistances(SubstepStartDist, SubstepEndDist, CoordinateSpace, MaxSquareDistanceFromSpline, NewPoints, Distances))
		{
			if (OutPoints.Num() > 0)
			{
				check(OutPoints.Last() == NewPoints[0]); // our last point must be the same as the new segment's first
				OutPoints.RemoveAt(OutPoints.Num() - 1);
				OutDistances.RemoveAt(OutDistances.Num() - 1);
			}
			OutPoints.Append(NewPoints);
			OutDistances.Append(Distances);
		}

		SubstepStartDist = SubstepEndDist;
	}

	return (OutPoints.Num() > 0);
}

#if WITH_EDITOR
void URoadUtilityLibrary::GetLandscapeEditLayersNames(ALandscapeProxy* LandscapeProxy, TArray<FString>& Names)
{
	Names.Empty();
	if (!IsValid(LandscapeProxy))
	{
		return;
	}

	if (ALandscape* Landscape = LandscapeProxy->GetLandscapeActor())
	{
		for (FLandscapeLayer& Layer : Landscape->LandscapeLayers_DEPRECATED)
		{
			Names.Push(Layer.Name.ToString());
		}		
	}
}

void URoadUtilityLibrary::RequestLandscapeUpdate(ALandscapeProxy* LandscapeProxy, bool bInUserTriggered)
{
#if WITH_EDITORONLY_DATA
	
	if (!IsValid(LandscapeProxy))
	{
		return;
	}

	if (ALandscape* OwningLandscape = LandscapeProxy->GetLandscapeActor())
	{		
		OwningLandscape->RequestLayersContentUpdateForceAll(ELandscapeLayerUpdateMode::Update_All, bInUserTriggered);
	}
#endif
}

void URoadUtilityLibrary::ApplySpline(ALandscapeProxy* LandscapeProxy, USplineComponent* InSplineComponent, float StartWidth, float EndWidth, float StartSideFalloff, float EndSideFalloff, float StartRoll, float EndRoll, int32 NumSubdivisions, bool bRaiseHeights, bool bLowerHeights, ULandscapeLayerInfoObject* PaintLayer, FName EditLayerName)
{
#if 0 // WITH_EDITOR
	if (InSplineComponent && !GetWorld()->IsGameWorld())
	{
		if (ALandscape* Landscape = LandscapeProxy->GetLandscapeInfo()->LandscapeActor.Get())
		{
			const FLandscapeLayer* Layer = Landscape->GetLayer(EditLayerName);
			if (Landscape->HasLayersContent() && (Layer == nullptr))
			{
				UE_LOG(LogTemp, Error, TEXT("Invalid landscape edit layer name (\"%s\") for Edit Layers-enabled landscape. Cannot apply spline. "), *EditLayerName.ToString());
				return;
			}

			FScopedSetLandscapeEditingLayer Scope(Landscape, Layer ? Layer->Guid : FGuid(), [=] { Landscape->RequestLayersContentUpdate(ELandscapeLayerUpdateMode::Update_All); });
			

			TArray<FLandscapeSplineInterpPoint> Points;
			LandscapeSplineRaster::FPointifyFalloffs Falloffs(StartSideFalloff, EndSideFalloff);
			LandscapeSplineRaster::Pointify(InSplineComponent->SplineCurves.Position, Points, NumSubdivisions, 0.0f, 0.0f, StartWidth, EndWidth, StartWidth, EndWidth, Falloffs, StartRoll, EndRoll);

			FTransform SplineToWorld = InSplineComponent->GetComponentTransform();
			LandscapeSplineRaster::RasterizeSegmentPoints(LandscapeProxy->GetLandscapeInfo(), MoveTemp(Points), SplineToWorld, bRaiseHeights, bLowerHeights, PaintLayer);
		}
	}
#endif
}

void URoadUtilityLibrary::ResetLandscapeHeightData(ALandscapeProxy* LandscapeProxy, FName EditLayerName)
{
	if (ULandscapeInfo* LandscapeInfo = LandscapeProxy->GetLandscapeInfo())
	{
		if (ALandscape* Landscape = LandscapeInfo->LandscapeActor.Get())
		{
			if (const FLandscapeLayer* Layer = Landscape->GetLayer(EditLayerName))
			{				
				FScopedSetLandscapeEditingLayer Scope(Landscape, Layer->Guid, [=] { Landscape->RequestLayersContentUpdate(ELandscapeLayerUpdateMode::Update_All_Editing); });
			
				int32 LayerIndex = Landscape->GetLayerIndex(EditLayerName);
				Landscape->ClearLayer(LayerIndex, nullptr, ELandscapeClearMode::Clear_All);
			}
			else
			{
				UE_LOG(LogTemp, Error, TEXT("Invalid landscape edit layer name (\"%s\")."), *EditLayerName.ToString());
				return;
			}			
		}
	}

	UE_LOG(LogTemp, Warning, TEXT("ResetLandscapeHeightData"));

}

#endif

UFUNCTION(BlueprintCallable, Category = "CityBuilder | RoadEditor")
void URoadUtilityLibrary::SaveUStructAsJson(UScriptStruct* Struct, FString OutPath)
{	
	FString Str = TEXT("");
	Struct->ExportText(Str, Struct, 0, 0, (PPF_SimpleObjectText | PPF_Delimited), nullptr);
	
	TArray<FString> PropNames;
	FString LStr, PropValue;
	while (Str.Split(FString(","), &LStr, &Str))
	{
		int32 StartSearchPos = LStr.Find("=", ESearchCase::IgnoreCase, ESearchDir::FromStart);		
		PropValue = LStr.Right(LStr.Len() - StartSearchPos + 1);
		
		for (int i = 0; i < 2; i++)
		{
			StartSearchPos = LStr.Find("_", ESearchCase::IgnoreCase, ESearchDir::FromEnd, StartSearchPos) - 1;
			//StartSearchPos = LStr.Len() - StartSearchPos;
		}
		if (StartSearchPos > 0)
		{
			LStr = LStr.Left(StartSearchPos + 1);			
			PropNames.Push(LStr);
		}
		UE_LOG(LogTemp, Log, TEXT("%s"), *LStr);
	}


}

#undef SWS