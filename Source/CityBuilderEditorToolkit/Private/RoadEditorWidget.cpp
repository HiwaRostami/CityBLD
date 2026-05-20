// Copyright 2023 WorldBLD. All rights reserved. 

#include "RoadEditorWidget.h"

#include "RoadControlSplineComponent.h"
#include "CityKitElementUtils.h"
#include "RoadUtilityLibrary.h"
#include "Road.h"
#include "RoadIntersection.h"
#include "ModularKitRoad.h"
#include "RoadEditorUtilityLibrary.h"
#include "ICityKitElementInterface.h"
#include "RoadLogging.h"

#include "Kismet/GameplayStatics.h"
#include "Components/SplineComponent.h"
#include "EditorFilterLibrary.h"
#include "Subsystems/EditorActorSubsystem.h"
#include "Subsystems/UnrealEditorSubsystem.h"
#include "UObject/ConstructorHelpers.h"
#include "Kismet/KismetMathLibrary.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Kismet/KismetInputLibrary.h"

///////////////////////////////////////////////////////////////////////////////////////////////////

void ARoadEditorDrawRoadBrush::Update(FVector Location)
{
	
}

TArray<TTuple<float, FRoadEditorDrawRoadBrushTarget>> ARoadEditorDrawRoadBrush::GetSplineEndTargetsAtSameSpot(float MinDistance)
{
	return TArray<TTuple<float, FRoadEditorDrawRoadBrushTarget>>();
	//return Targets.FilterByPredicate([MinDistance](auto& Tuple)
	//{
	//	float Distance = Tuple.Get<0>();
	//	const FRoadEditorDrawRoadBrushTarget& Target = Tuple.Get<1>();

	//	if (Distance > MinDistance || Target.TargetType != ERoadEditorDrawRoadBrushTargetType::Spline)
	//		return false;

	//	// Target.SplineIk is for PrimeSpline...
	//	USplineComponent* Spline = nullptr;
	//	if (ARoad* TargetRoad = Cast<ARoad>(Target.Actor))
	//	{
	//		Spline = TargetRoad->GetPrimarySpline();
	//	}
	//	else
	//	{
	//		Spline = Target.Actor->FindComponentByClass<USplineComponent>();
	//	}
	//	if (Spline)
	//	{
	//		int NumPoints = Spline->GetNumberOfSplinePoints();
	//		int ClosestPoint = FMath::RoundToInt(Target.SplineIk);
	//		return (ClosestPoint == 0 || ClosestPoint == NumPoints - 1);
	//	}
	//	return false;
	//});
}

////////////////////////////////////////////////////////////////////////////////////////////////

URoadEditorWidget::URoadEditorWidget(const class FObjectInitializer& ObjectInitializer) : Super(ObjectInitializer)
{
	static ConstructorHelpers::FClassFinder<ARoadEditorDrawRoadBrush> DrawRoadBrushDefaultClass(TEXT("/CityBLD/CityBLD/Blueprints/EditorUtilities/RoadEditor/BP_RoadBrush"));
	static ConstructorHelpers::FClassFinder<ARoad> RoadDefaultClass(TEXT("/CityBLD/CityBLD/Blueprints/Roads/BP_MeshRoad"));
	static ConstructorHelpers::FClassFinder<ARoadIntersection> IntersectionDefaultClass(TEXT("/CityBLD/CityBLD/Blueprints/Roads/BP_MeshIntersection"));
	if (!RoadDrawBrushClass && DrawRoadBrushDefaultClass.Class)
	{
		RoadDrawBrushClass = DrawRoadBrushDefaultClass.Class;
	}
	if (!RoadClass && RoadDefaultClass.Class)
	{
		RoadClass = RoadDefaultClass.Class;
	}
	if (!IntersectionClass && IntersectionDefaultClass.Class)
	{
		IntersectionClass = IntersectionDefaultClass.Class;
	}

	OnDrawRoadModeChangedDelegate.AddDynamic(this, &URoadEditorWidget::OnDrawRoadModeChanged);
	
	
};

void URoadEditorWidget::FindTargets(FVector Location)
{

	CurrentTarget = { FTransform(Location), NAME_None, -1.0f, nullptr, ERoadEditorDrawRoadBrushTargetType::None };

	TArray<TTuple<float, FRoadEditorDrawRoadBrushTarget>> Targets;
	
	// Collect snap point targets
	FCityKitElementPoint SnapPoint = GetActiveSnapPoint();
		
	if (IsValid(SnapPoint.Owner))
	{
		FTransform SnapPointTransform = SnapPoint.LocalTransform * SnapPoint.Owner->GetTransform();
		float Distance = FVector::Distance(Location, SnapPointTransform.GetLocation());
		
		ERoadEditorDrawRoadBrushTargetType TargetType = ERoadEditorDrawRoadBrushTargetType::Invalid;

		if (SnapPoint.Tags.HasTag(Tag_CityBLD_Detail_Point) || SnapPoint.Tags.HasTag(Tag_CityBLD_Detail_Point_Road))
		{
			if (Cast<ARoad>(SnapPoint.Owner))
			{
				TargetType = ERoadEditorDrawRoadBrushTargetType::Spline;
			}
			else
			{
				TargetType = ERoadEditorDrawRoadBrushTargetType::SnapPoint;
			}
		}
		if (SnapPoint.Tags.HasTag(Tag_CityBLD_Detail_Junction))
		{
			TargetType = ERoadEditorDrawRoadBrushTargetType::Intersection;
		}

		Targets.Push(TTuple<float, FRoadEditorDrawRoadBrushTarget>(
			Distance,
			FRoadEditorDrawRoadBrushTarget({ 
				SnapPointTransform,
				SnapPoint.Id,
				SnapPoint.TangentMagnitude,
				SnapPoint.Owner,
				TargetType
			}))
		);
	}

	// Collect spline - targets
	TArray<FCityKitElementEdge> SnapLines;
	GetActiveSnapLines(SnapLines);
	
	for (FCityKitElementEdge& Line : SnapLines)
	{
		if (ARoad* Road = Cast<ARoad>(Line.Owner))
		{
			if (USplineComponent* PrimarySpline = Road->GetPrimarySpline())
			{
				float InputKeyValue = PrimarySpline->FindInputKeyClosestToWorldLocation(Location);
				FTransform Transform = PrimarySpline->GetTransformAtSplineInputKey(InputKeyValue, ESplineCoordinateSpace::World);
				float Distance = FVector::Distance(Transform.GetLocation(), Location);

				if (MaxTargetSearchDistance == 0.0f || Distance < MaxTargetSearchDistance)
				{
					Targets.Push(TTuple<float, FRoadEditorDrawRoadBrushTarget>(
						Distance,
						FRoadEditorDrawRoadBrushTarget({ 
							Transform, 
							NAME_None, 
							InputKeyValue, 
							Road,
							ERoadEditorDrawRoadBrushTargetType::Spline 
						}))
					);
				}
			}
		}
		
	}

	TArray<FCityKitElementPoint> SnapJunctions;
	GetActiveSnapJunctions(SnapJunctions);

	for (FCityKitElementPoint& Junction : SnapJunctions)
	{
		FTransform Transform = Junction.Owner->GetTransform();
		float Distance = FVector::Distance(Transform.GetLocation(), Location);

		if (MaxTargetSearchDistance == 0.0f || Distance < MaxTargetSearchDistance)
		{
			Targets.Push(TTuple<float, FRoadEditorDrawRoadBrushTarget>(
				Distance,
				FRoadEditorDrawRoadBrushTarget({
					Transform,
					Junction.Id,
					-1,
					Junction.Owner,
					ERoadEditorDrawRoadBrushTargetType::Intersection
					}))
			);
		}
	}

	if (!Targets.Num())
	{
		return;
	}

	const TTuple<float, FRoadEditorDrawRoadBrushTarget>* ClosestPointTarget = Targets.FindByPredicate([&](auto Target) {
		return Target.Get<0>() < BrushSnapDistances[3] && Target.Get<1>().TargetType == ERoadEditorDrawRoadBrushTargetType::SnapPoint;
		});

	const TTuple<float, FRoadEditorDrawRoadBrushTarget>* ClosestIntersectionTarget = Targets.FindByPredicate([&](auto Target) {
		return Target.Get<0>() < BrushSnapDistances[4] && Target.Get<1>().TargetType == ERoadEditorDrawRoadBrushTargetType::Intersection;
		});

	const TTuple<float, FRoadEditorDrawRoadBrushTarget>* ClosestSplineTarget = Targets.FindByPredicate([&](auto Target) {
		return Target.Get<0>() < BrushSnapDistances[2] && Target.Get<1>().TargetType == ERoadEditorDrawRoadBrushTargetType::Spline;
		});
	

	if (ClosestPointTarget)
	{
		CurrentTarget = ClosestPointTarget->Get<1>();
	}
	else if (ClosestIntersectionTarget)
	{
		CurrentTarget = ClosestIntersectionTarget->Get<1>();
	}
	else if (ClosestSplineTarget)
	{
		CurrentTarget = ClosestSplineTarget->Get<1>();
	}

}

bool URoadEditorWidget::BrushShouldSnap(FVector MouseLocation)
{
	if (!IsValid(RoadDrawBrush))
	{
		return false;
	}
	int SnapIndex = (int)CurrentTarget.TargetType;
	if (!BrushSnapDistances.IsValidIndex(SnapIndex))
	{
		return false;
	}
	float SnapDistanceForTarget = BrushSnapDistances[SnapIndex];

	if (CurrentTarget.TargetType == ERoadEditorDrawRoadBrushTargetType::Spline)
	{
		ARoad* Road = Cast<ARoad>(CurrentTarget.Actor);
		if (USplineComponent* Spline = Road->GetPrimarySpline())
		{
			float MouseIk = Spline->GetInputKeyAtDistanceAlongSpline(Spline->GetDistanceAlongSplineAtLocation(MouseLocation, ESplineCoordinateSpace::World));
			TArray<int32> ClosestPoints = {
				FMath::FloorToInt32(CurrentTarget.SplineIk),
				FMath::CeilToInt32(CurrentTarget.SplineIk),
				FMath::FloorToInt32(MouseIk),
				FMath::CeilToInt32(MouseIk),
			};

			UE_LOG(LogRoadEditor, VeryVerbose, TEXT("Checking TargetIK %0.2f [%d,%d], MouseIK %0.2f [%d,%d] (%.2f, %.2f, %.2f)"), 
					CurrentTarget.SplineIk, FMath::FloorToInt32(CurrentTarget.SplineIk), FMath::CeilToInt32(CurrentTarget.SplineIk),
					MouseIk, FMath::FloorToInt32(MouseIk), FMath::CeilToInt32(MouseIk), MouseLocation.X, MouseLocation.Y, MouseLocation.Z);

			bool bFound = false;
			float BestDistance = std::numeric_limits<float>().infinity();
			for (int32 ClosestPoint : ClosestPoints)
			{
				if ((ClosestPoint == 0) || (ClosestPoint == Spline->GetNumberOfSplinePoints() - 1))
				{
					FVector ClosestPointLocation = Spline->GetLocationAtSplinePoint(ClosestPoint, ESplineCoordinateSpace::World);
					float Distance = FVector::Distance(ClosestPointLocation, MouseLocation);
					if ((Distance < BrushSnapDistances[SnapIndex + 1]) && (Distance < BestDistance))
					{
						CurrentTarget.Transform.SetLocation(ClosestPointLocation);
						BestDistance = Distance;
						bFound = true;
					}
				}
			}
			if (bFound)
			{
				return true;
			}
		}
	}

	float Distance = FVector::Distance(CurrentTarget.Transform.GetLocation(), MouseLocation);
	return Distance < SnapDistanceForTarget;
}

bool URoadEditorWidget::SpawnDrawBrush(const FTransform& Transform, bool bDeleteIfExists)
{
	if (bDeleteIfExists)
	{
		TArray<AActor*> DrawBrushes;
		UGameplayStatics::GetAllActorsWithInterface(GetWorld(), ARoadEditorDrawRoadBrush::StaticClass(), DrawBrushes);
		for (int i = DrawBrushes.Num(); i > 0; i--)
		{
			UCityKitElementUtils::SafeDeleteActor(DrawBrushes[i]);
		}
	}

	//AActor* BrushActor = UCityKitElementUtils::SpawnActorFromClassInMainWorld(BrushClass, Transform.GetLocation(), Transform.GetRotation().Rotator());		
	UUnrealEditorSubsystem* UnrealEditorSubsystem = GEditor->GetEditorSubsystem<UUnrealEditorSubsystem>();
	UWorld* World = UnrealEditorSubsystem->GetEditorWorld();
	if (World)
	{
		//FActorSpawnParameters SpawnParameters;
		RoadDrawBrush = World->SpawnActor<ARoadEditorDrawRoadBrush>(RoadDrawBrushClass, Transform.GetLocation(), Transform.GetRotation().Rotator());
		return RoadDrawBrush != nullptr;
	}
	
	
	return false;
}

void URoadEditorWidget::SetDrawRoadMode(ERoadEditorDrawRoadMode NewMode)
{
	ERoadEditorDrawRoadMode PreviousMode = DrawRoadMode;
	DrawRoadMode = NewMode;
	OnDrawRoadModeChangedDelegate.Broadcast(PreviousMode, NewMode);
}

void URoadEditorWidget::OnDrawRoadModeChanged(ERoadEditorDrawRoadMode PrevMode, ERoadEditorDrawRoadMode NewMode)
{
	
}

void URoadEditorWidget::DrawUpdate()
{
	ERoadEditorDrawRoadBrushTargetStatus PreviousCurrentTargetStatus = CurrentTargetStatus;
	CurrentTargetStatus = ERoadEditorDrawRoadBrushTargetStatus::None;

	auto CheckRoadAgainstIntersectionConnectionsAngles = [this](ARoadIntersection* Intersection, FVector Target, float MinAngle)
		{
			const FVector VTarget = (Target - Intersection->GetActorLocation()).GetSafeNormal();
			float TargetAngle = VTarget.Rotation().Yaw;
			TargetAngle = TargetAngle < 0 ? TargetAngle + 360 : TargetAngle;

			int32 ConnCCWIdx = Intersection->Connections.Num() - 1;
			for (int32 Idx = 0; Idx < Intersection->Connections.Num(); Idx++)
			{
				const FIntersectionConnection& Connection = Intersection->Connections[Idx];
				float Angle = Connection.Direction.Rotation().Yaw;
				Angle = Angle < 0 ? Angle + 360.0f : Angle;

				if (FMath::Abs(FMath::FindDeltaAngleDegrees(Angle, TargetAngle)) < MinAngle)
				{
					CurrentTarget.TargetType = ERoadEditorDrawRoadBrushTargetType::Invalid;
					CurrentTargetStatus = ERoadEditorDrawRoadBrushTargetStatus::AngleIsTooSharp;
					break;
				}
			}
		};

	if (DrawRoadMode == ERoadEditorDrawRoadMode::DrawContinue)
	{
		if (USplineComponent* PreviewSpline = RoadDrawBrush->FindComponentByClass<USplineComponent>())
		{
			//TODO: Make PreviewSpline look better 
			FVector Tang = (CurrentTarget.Transform.GetLocation() - SelectedTarget.Transform.GetLocation()).GetSafeNormal() * 1000.0f;
			PreviewSpline->SetTangentsAtSplinePoint(0, Tang, Tang, ESplineCoordinateSpace::World, true);
			PreviewSpline->SetTangentsAtSplinePoint(1, Tang, Tang, ESplineCoordinateSpace::World, true);
			PreviewSpline->SetWorldRotation(FQuat::Identity);

			if (SelectedTarget.TargetType == ERoadEditorDrawRoadBrushTargetType::SnapPoint)
			{
				if (DrawRoad->ControlSpline->GetNumberOfSplinePoints() == 1)
				{
					if (!DrawRoad->ConnectedNodes.IsEmpty())
					{
						for (FRoadNetworkConnection& Connection : DrawRoad->ConnectedNodes)
						{
							if (Connection.Point.IsEqual("Begin"))
							{
								FTransform& SnapTransform = SelectedTarget.Transform;
								FVector Direction = SelectedTarget.SnapPoint == FName("End") ? FVector::ForwardVector : FVector::BackwardVector;

								FQuat NewRotation = FRotationMatrix::MakeFromXZ(
									SnapTransform.TransformVector(Direction * -1),
									SnapTransform.TransformVector(FVector::UpVector)).ToQuat();

								PreviewSpline->SetWorldRotation(NewRotation);

								Tang = SnapTransform.TransformVector(Direction) * SelectedTarget.SplineIk;
								PreviewSpline->SetTangentAtSplinePoint(0, Tang, ESplineCoordinateSpace::World, false);

							}
						}
					}
				}
			}

			/*FTransform& SnapTransform = CurrentTarget.Transform;
			UKismetSystemLibrary::DrawDebugLine(
				GetWorld(),
				SnapTransform.GetLocation(),
				SnapTransform.GetLocation() + SnapTransform.TransformVector(FVector::ForwardVector) * 2000,
				FColor::Blue, 0.1f, 200
			);*/


			PreviewSpline->UpdateSpline();
		}
	}

	// Limit what the user can do.
	if (bUseEditorConstraints)
	{	
		auto CanContinueChecks = [&]()
		{
			return CurrentTarget.TargetType != ERoadEditorDrawRoadBrushTargetType::Invalid;
		};
		auto SplineInputKeyIsNearFreeCurve = [](ARoad* TargetRoad, float Ik) -> bool
		{
			TArray<int32> PointsToCheck = {
				FMath::FloorToInt32(Ik),
				FMath::FloorToInt32(Ik) - 1,
				FMath::FloorToInt32(Ik) + 1,
				FMath::FloorToInt32(Ik) - 2,
			};
			bool bTargetRoadSegmentIsFreeformCurve = false;
			for (int32 PointCheckIdx : PointsToCheck)
			{
				if (TargetRoad && 
						TargetRoad->ControlSpline->CustomMetadata->PerPointControlData.IsValidIndex(PointCheckIdx) && 
						!TargetRoad->ControlSpline->CustomMetadata->PerPointControlData[PointCheckIdx].bIsTurn)
				{
					bTargetRoadSegmentIsFreeformCurve = true;
					break;
				}
			}
			return bTargetRoadSegmentIsFreeformCurve;
		};

		// Check road preset
		bool bMatch = true;
		if (!bAllowRoadPresetMismatch)
		{
			if (ARoad* Road = Cast<ARoad>(CurrentTarget.Actor))
			{
				const float Ik = CurrentTarget.SplineIk;
				float ControlSplineIk = Road->ControlSpline->FindInputKeyClosestToWorldLocation(CurrentTarget.Transform.GetLocation());
				int ClosestPoint = GetPointClosestToInputKeyByDistance(Road->ControlSpline, ControlSplineIk, BrushSnapDistances[3]);
				bool bIsEnd = (ClosestPoint == 0 || ClosestPoint == Road->ControlSpline->GetNumberOfSplinePoints() - 1) && !Road->ControlSpline->IsClosedLoop();

				if (DrawRoadMode == ERoadEditorDrawRoadMode::DrawContinue && bIsEnd)
				{
					if (IsValid(DrawRoad))
					{
						bMatch = DoesRoadPresetMatch(*DrawRoad->ModulesParams.PresetName, *Road->ModulesParams.PresetName);
					}
				}
				else if (DrawRoadMode == ERoadEditorDrawRoadMode::Select && bIsEnd)
				{
					if (bCheckRoadPresetOnDrawStart)
					{
						bMatch = DoesRoadPresetMatch(FName(*ModulesSpawnParams.PresetName), *Road->ModulesParams.PresetName);
					}
				}
			}
			if (!bMatch)
			{
				CurrentTarget.TargetType = ERoadEditorDrawRoadBrushTargetType::Invalid;
				CurrentTargetStatus = ERoadEditorDrawRoadBrushTargetStatus::PresetMismatch;
			}
		}

		// Check road length, slope angle, angle between roads in intersection
		if (CanContinueChecks() && IsValid(DrawRoad) && DrawRoadMode == ERoadEditorDrawRoadMode::DrawContinue)
		{
			// Make sure the current segment is not too small
			if (CanContinueChecks())
			{
				float RoadLength = 0.0f;
				if (USplineComponent* PreviewSpline = RoadDrawBrush->FindComponentByClass<USplineComponent>())
				{
					RoadLength += PreviewSpline->GetSplineLength();
				}
				if (RoadLength < DrawRoad->RoadWidthV2 * MinRoadLengthMultiplier)
				{
					CurrentTarget.TargetType = ERoadEditorDrawRoadBrushTargetType::Invalid;
					CurrentTargetStatus = ERoadEditorDrawRoadBrushTargetStatus::RoadTooShort;
				}
			}

			// Check slope angle
			if (CanContinueChecks())
			{
				FVector Direction = (RoadDrawBrush->GetActorLocation() - SelectedTarget.Transform.GetLocation()).GetSafeNormal();
				if (abs(Direction.Rotation().Pitch) > MaxSlopeAngle)
				{
					CurrentTarget.TargetType = ERoadEditorDrawRoadBrushTargetType::Invalid;
					CurrentTargetStatus = ERoadEditorDrawRoadBrushTargetStatus::SlopeAngle;
				}
			}

			// If drawing from intersection	
			if (SelectedTarget.TargetType == ERoadEditorDrawRoadBrushTargetType::Intersection)
			{
				if (ARoadIntersection* Intersection = Cast<ARoadIntersection>(SelectedTarget.Actor))
				{
					CheckRoadAgainstIntersectionConnectionsAngles(Intersection, CurrentTarget.Transform.GetLocation(), IntersectionMinAngleBetweenRoads);
				}
			}

			// If drawing towards intersection
			if (CurrentTarget.TargetType == ERoadEditorDrawRoadBrushTargetType::Intersection)
			{
				if (ARoadIntersection* Intersection = Cast<ARoadIntersection>(CurrentTarget.Actor))
				{
					CheckRoadAgainstIntersectionConnectionsAngles(Intersection, SelectedTarget.Transform.GetLocation(), IntersectionMinAngleBetweenRoads);
				}
			}
			
			// Check that (for the existing road) that we aren't creating angles that are too sharp
			if (DrawRoad->ControlSpline->GetNumberOfSplinePoints() >= 2)
			{
				FVector A, B, C;
				// Prepending road
				if (DrawRoadPoint == 0)
				{
					A = RoadDrawBrush->GetActorLocation();
					B = DrawRoad->ControlSpline->GetLocationAtSplinePoint(0, ESplineCoordinateSpace::World);
					C = DrawRoad->ControlSpline->GetLocationAtSplinePoint(1, ESplineCoordinateSpace::World);
				}
				// Extending road
				else
				{
					int32 NumPoints = DrawRoad->ControlSpline->GetNumberOfSplinePoints();
					A = DrawRoad->ControlSpline->GetLocationAtSplinePoint(NumPoints - 2, ESplineCoordinateSpace::World);
					B = DrawRoad->ControlSpline->GetLocationAtSplinePoint(NumPoints - 1, ESplineCoordinateSpace::World);
					C = RoadDrawBrush->GetActorLocation();
				}

				FVector BA = (A - B).GetSafeNormal();
				FVector BC = (C - B).GetSafeNormal();
				float AngleBetween = FMath::RadiansToDegrees(FMath::Acos(FVector::DotProduct(BA, BC)));
				if (FMath::Abs(AngleBetween) < MinAngleAtRoadBends)
				{
					CurrentTarget.TargetType = ERoadEditorDrawRoadBrushTargetType::Invalid;
					CurrentTargetStatus = ERoadEditorDrawRoadBrushTargetStatus::AngleIsTooSharp;
				}
			}
		}

		// We are snapped to a road center-spline...
		if (CanContinueChecks() && CurrentTarget.TargetType == ERoadEditorDrawRoadBrushTargetType::Spline)
		{
			if (ARoad* Road = Cast<ARoad>(CurrentTarget.Actor))
			{
				const float Ik = CurrentTarget.SplineIk;
				float ControlSplineIk = Road->ControlSpline->FindInputKeyClosestToWorldLocation(CurrentTarget.Transform.GetLocation());
				int ClosestPoint = GetPointClosestToInputKeyByDistance(Road->ControlSpline, ControlSplineIk, BrushSnapDistances[3]);
				bool bIsEnd = (ClosestPoint == 0 || ClosestPoint == Road->ControlSpline->GetNumberOfSplinePoints() - 1) && !Road->ControlSpline->IsClosedLoop();

				// Near intersections?
				if (CanContinueChecks() && !bIsEnd)
				{
					for (const FRoadNetworkConnection& NodeConnection : Road->ConnectedNodes)
					{
						if (ARoadIntersection* Intersection = Cast<ARoadIntersection>(NodeConnection.Node))
						{
							TArray<FVector> CheckLocations = { Intersection->GetActorLocation() };
							for (const auto& IntersectionConn : Intersection->Connections)
							{
								CheckLocations.Add(Intersection->GetActorTransform().TransformPosition(IntersectionConn.SnapPoint));
							}

							for (const FVector& CheckLocation : CheckLocations)
							{
								if (FVector::Dist(RoadDrawBrush->GetActorLocation(), CheckLocation) < MinDistanceBetweenIntersections)
								{
									CurrentTarget.TargetType = ERoadEditorDrawRoadBrushTargetType::Invalid;
									CurrentTargetStatus = ERoadEditorDrawRoadBrushTargetStatus::IntersectIntersection;
									break;
								}
							}

							if (!CanContinueChecks())
							{
								break;
							}
						}
					}
				}

				// Check that (for the we are going to connect to) that we aren't creating angles that are too sharp
				if (CanContinueChecks() && DrawRoadMode == ERoadEditorDrawRoadMode::DrawContinue)
				{
					FVector A, B, C, I;

					FVector DirectionA = Road->GetPrimarySpline()->GetDirectionAtSplineInputKey(Ik + 0.001f, ESplineCoordinateSpace::World);
					FVector DirectionC = -Road->GetPrimarySpline()->GetDirectionAtSplineInputKey(Ik - 0.001f, ESplineCoordinateSpace::World);
					A = SelectedTarget.Transform.GetLocation();
					I = RoadDrawBrush->GetActorLocation();
					B = I + DirectionA;
					C = I + DirectionC;
					
					FVector IA = (A - I).GetSafeNormal();
					FVector IB = (B - I).GetSafeNormal();
					FVector IC = (C - I).GetSafeNormal();
					auto GetAngle = [](const FVector& First, const FVector& Second) -> float
					{
						return FMath::Abs(FMath::RadiansToDegrees(FMath::Acos(FVector::DotProduct(First, Second))));
					};
					float AnglesBetween[3] = {
						GetAngle(IA, IB), GetAngle(IB, IC), GetAngle(IC, IA),
					};
					// For connecting road ends we can ignore this constraint
					if (bIsEnd || !PresetsMatchAtDrawTarget())
					{
						AnglesBetween[2] += 180.f;
					}

					UE_LOG(LogRoadEditor, VeryVerbose, TEXT("Angle on road: %.2f, %.2f, %.2f (IK=%.2f)"), AnglesBetween[0], AnglesBetween[1], AnglesBetween[2], Ik);
					if (FMath::Min3<float>(AnglesBetween[0], AnglesBetween[1], AnglesBetween[2]) < IntersectionMinAngleBetweenRoads)
					{
						CurrentTarget.TargetType = ERoadEditorDrawRoadBrushTargetType::Invalid;
						CurrentTargetStatus = ERoadEditorDrawRoadBrushTargetStatus::AngleIsTooSharp;
					}
				}

				// If we split the road, would it become too small?
				if (CanContinueChecks() && !bIsEnd)
				{
					TArray<FVector> CheckLocations = { 
						Road->ControlSpline->GetLocationAtSplinePoint(0, ESplineCoordinateSpace::World),
						Road->ControlSpline->GetLocationAtSplinePoint(Road->ControlSpline->GetNumberOfSplinePoints() - 1, ESplineCoordinateSpace::World),
					};

					for (const FVector& CheckLocation : CheckLocations)
					{
						if (FVector::Dist(RoadDrawBrush->GetActorLocation(), CheckLocation) < (Road->RoadWidthV2 * MinRoadLengthMultiplier))
						{
							CurrentTarget.TargetType = ERoadEditorDrawRoadBrushTargetType::Invalid;
							CurrentTargetStatus = ERoadEditorDrawRoadBrushTargetStatus::IntersectIntersection;
							break;
						}
					}

				}

				/// @FIXME: Check if we are tring to make an intersection from or to a non-turn
				if (CanContinueChecks() && IsValid(DrawRoad))
				{
					if (URoadControlSplineMetadata* Metadata = DrawRoad->ControlSpline->CustomMetadata)
					{
						int32 PointIndex = (DrawRoadPoint == 0) ? 0 : DrawRoad->ControlSpline->GetNumberOfSplinePoints() - 1;
						if (Metadata->PerPointControlData.IsValidIndex(PointIndex))
						{
							const FRoadControlSplinePointData& PointData = Metadata->PerPointControlData[PointIndex];
							bool bTargetRoadSegmentIsFreeformCurve = SplineInputKeyIsNearFreeCurve(Road, Ik);
							if (!PointData.bIsTurn || bTargetRoadSegmentIsFreeformCurve)
							{
								UE_LOG(LogRoadEditor, Warning, TEXT("@TODO: Intersections on free-form curves"));
								CurrentTarget.TargetType = ERoadEditorDrawRoadBrushTargetType::Invalid;
								CurrentTargetStatus = ERoadEditorDrawRoadBrushTargetStatus::ImplementationLimitation;
							}
						}
					}
				}
			}
		}

		// Check angle limit
		if (false && RoadDrawBrush && DrawRoadMode == ERoadEditorDrawRoadMode::DrawContinue
			&& SelectedTarget.TargetType == ERoadEditorDrawRoadBrushTargetType::Spline)
		{
			if (ARoad* SelectedRoad = Cast<ARoad>(SelectedTarget.Actor))
			{
				if (URoadControlSplineMetadata* Pointdata = SelectedRoad->ControlSpline->CustomMetadata)
				{
					int PointIndex = (int)SelectedTarget.SplineIk;
					if (Pointdata->PerPointControlData.IsValidIndex(PointIndex))
					{
						const FRoadControlSplinePointData& PointData = Pointdata->PerPointControlData[PointIndex];
						if (PointData.bIsTurn)
						{
							FTransform& Transform = SelectedTarget.Transform;

							FVector Start = SelectedTarget.Transform.GetLocation();
							FVector Direction = CurrentTarget.Transform.GetLocation() - Start;
							FRotator Delta = UKismetMathLibrary::NormalizedDeltaRotator(
								Transform.TransformVector(FVector::ForwardVector).Rotation(),
								Direction.Rotation()
							);

							float Angle = UKismetMathLibrary::DegreesToRadians(Delta.Yaw);
							float TangLen = abs(PointData.TurnRadius * FMath::Tan(Angle * 0.5));

							if (TangLen > SelectedRoad->MaxCircularTurnTangentSize)
							{
								CurrentTarget.TargetType = ERoadEditorDrawRoadBrushTargetType::Invalid;
								CurrentTargetStatus = ERoadEditorDrawRoadBrushTargetStatus::IntersectSelf;
							}
						}
					}
				}
			}
		}
	}


	//Draw debug point on a spline for the roadbrush target
	if (false)
	{
		if (CurrentTarget.TargetType == ERoadEditorDrawRoadBrushTargetType::Spline)
		{
			UKismetSystemLibrary::FlushPersistentDebugLines(GetWorld());
			ARoad* Road = Cast<ARoad>(CurrentTarget.Actor);
			if (Road)
			{
				FVector Location = CurrentTarget.Transform.GetLocation();
				UKismetSystemLibrary::DrawDebugSphere(GetWorld(), Location, 100.0f, 32, FColor::White, 1000, 100.0f);

				float ControlSplineIk = Road->ControlSpline->FindInputKeyClosestToWorldLocation(Location);
				int ClosestPoint = GetPointClosestToInputKeyByDistance(Road->ControlSpline, ControlSplineIk, BrushSnapDistances[3]);

				UE_LOG(LogTemp, Warning, TEXT("%.1f %.1f"), CurrentTarget.SplineIk, ControlSplineIk);
			}
		}
	}

	if ((PreviousCurrentTargetStatus != CurrentTargetStatus))
	{
		CurrentTargetStatusChanged();
	}
}

bool URoadEditorWidget::PresetsMatchAtDrawTarget() 
{
	bool bMatch = false;
	if (ARoad* Road = Cast<ARoad>(CurrentTarget.Actor))
	{
		const float Ik = CurrentTarget.SplineIk;
		float ControlSplineIk = Road->ControlSpline->FindInputKeyClosestToWorldLocation(CurrentTarget.Transform.GetLocation());
		int ClosestPoint = GetPointClosestToInputKeyByDistance(Road->ControlSpline, ControlSplineIk, BrushSnapDistances[3]);
		bool bIsEnd = (ClosestPoint == 0 || ClosestPoint == Road->ControlSpline->GetNumberOfSplinePoints() - 1) && !Road->ControlSpline->IsClosedLoop();

		if (DrawRoadMode == ERoadEditorDrawRoadMode::DrawContinue && bIsEnd)
		{
			if (IsValid(DrawRoad))
			{
				bMatch = DoesRoadPresetMatch(*DrawRoad->ModulesParams.PresetName, *Road->ModulesParams.PresetName);
			}
		}
		else if (DrawRoadMode == ERoadEditorDrawRoadMode::Select && bIsEnd)
		{
			bMatch = DoesRoadPresetMatch(FName(*ModulesSpawnParams.PresetName), *Road->ModulesParams.PresetName);
		}
	}
	return bMatch;
}

void URoadEditorWidget::DrawConfirm()
{	
	TGuardValue<bool> AutoRestore(GAllowActorScriptExecutionInEditor, true);
	PreviewActors.Empty();
	OnDrawConfirmed();
}

void URoadEditorWidget::DrawCancel()
{
	if (DrawRoadMode == ERoadEditorDrawRoadMode::DrawContinue)
	{
		int32 Transaction = GEditor->EndTransaction();
		
		// If we were going to spawn an intersection, the target road was splitted,
		// so we need to undo the split
		if (Cast<ARoadIntersection>(SelectedTarget.Actor))
		{
			GEditor->UndoTransaction(false);
		}
	}	

	// Destroy preview actors	
	TArray<AActor*> Actors;
	PreviewActors.GetKeys(Actors);
	for (int i = Actors.Num() - 1; i >= 0; i--)
	{
		//UCityKitElementUtils::SafeDeleteActor(Actors[i]);
		Actors[i]->Destroy(true, false);
	}
	PreviewActors.Empty();
	Actors.Empty();
	
	DrawStartConnectionId = -1;
	UEditorActorSubsystem* ActorSubsystem = GEditor->GetEditorSubsystem<UEditorActorSubsystem>();
	ActorSubsystem->SelectNothing();
	SelectedTarget = FRoadEditorDrawRoadBrushTarget();

	CurrentTargetStatus = ERoadEditorDrawRoadBrushTargetStatus::None;
	CurrentTargetStatusChanged();
	DrawRoad = NULL;
}

void URoadEditorWidget::DrawRoadStart()
{
	TGuardValue<bool> AutoRestore(GAllowActorScriptExecutionInEditor, true); 
	UEditorActorSubsystem* ActorSubsystem = GEditor->GetEditorSubsystem<UEditorActorSubsystem>();  
	ActorSubsystem->SelectNothing();
	if (!IsValid(RoadDrawBrush))
	{
		SpawnDrawBrush(FTransform());
		if (!IsValid(RoadDrawBrush))
		{
			SetDrawRoadMode(ERoadEditorDrawRoadMode::Select);
			return;
		}
	}
	
	PreviewActors.Empty();
	DrawStartConnectionId = -1;
	FVector Location = CurrentTarget.Transform.GetLocation();
	
	ESplinePointType::Type NewPointType = ESplinePointType::Linear;
	if (UKismetInputLibrary::ModifierKeysState_IsShiftDown(UKismetInputLibrary::GetModifierKeysState()))
	{
		NewPointType = ESplinePointType::Curve;
	}

	// Invalid target
	if (CurrentTarget.TargetType == ERoadEditorDrawRoadBrushTargetType::Invalid)
	{
		UE_LOG(LogTemp, Log, TEXT("Can't place here"));
		return;
	}
	
	// From Empty place
	if (CurrentTarget.TargetType == ERoadEditorDrawRoadBrushTargetType::None)
	{					
		GEditor->BeginTransaction(FText::FromString("Draw Road Start"));		
		
		DrawRoad = SpawnRoad(FTransform(Location));				
		AddPointToRoad(DrawRoad, Location, true, NewPointType, false);
		PreviewActors.Add(DrawRoad, 0);

		SelectedTarget.Actor = DrawRoad;
		SelectedTarget.TargetType = ERoadEditorDrawRoadBrushTargetType::None;		
		SelectedTarget.Transform = CurrentTarget.Transform;
		SetDrawRoadMode(ERoadEditorDrawRoadMode::DrawContinue);
		return;
	}
	
	// From Spline
	if (CurrentTarget.TargetType == ERoadEditorDrawRoadBrushTargetType::Spline)
	{
		if (!IsValid(CurrentTarget.Actor))
		{
			SetDrawRoadMode(ERoadEditorDrawRoadMode::Select);
			return;
		}
		
		ARoad* CurrentRoad = Cast<ARoad>(CurrentTarget.Actor);
		check(CurrentRoad);

		float ControlSplineIk = CurrentRoad->ControlSpline->FindInputKeyClosestToWorldLocation(CurrentTarget.Transform.GetLocation());
		int ClosestPoint = GetPointClosestToInputKeyByDistance(CurrentRoad->ControlSpline, ControlSplineIk, BrushSnapDistances[3]);
		FVector CurrentTargetLocation = CurrentRoad->ControlSpline->GetLocationAtSplineInputKey(ControlSplineIk, ESplineCoordinateSpace::World);
		if (ClosestPoint != -1)
		{
			CurrentTargetLocation = CurrentRoad->ControlSpline->GetLocationAtSplineInputKey(ClosestPoint, ESplineCoordinateSpace::World);
		}		
		 		
		int TurnSplinePoint = -1;
		bool bIsTurnSegment = CurrentRoad->IsCircularTurn(CurrentTarget.SplineIk, TurnSplinePoint);

		// Target is spline's end. Draw new road from it
		if ((ClosestPoint == 0 || ClosestPoint == CurrentRoad->ControlSpline->GetNumberOfSplinePoints() - 1) 
			&& !CurrentRoad->ControlSpline->IsClosedLoop())
		{
			if (PresetsMatchAtDrawTarget())
			{
				// Find roads at the same spot
				auto Targets = RoadDrawBrush->GetSplineEndTargetsAtSameSpot(BrushSnapDistances[2]);

				// If we have more then one road's end at the same point, - spawn an intersection
				if (Targets.Num() > 1)
				{
					//TODO: Connect several roads at same point
				}
				else
				{
					GEditor->BeginTransaction(FText::FromString("Draw Road Start"));
					CurrentRoad->Modify();
					DrawRoad = CurrentRoad;
					DrawRoadPoint = ClosestPoint;

					SelectedTarget.Actor = CurrentTarget.Actor;
					SelectedTarget.TargetType = ERoadEditorDrawRoadBrushTargetType::Spline;
					//SelectedTarget.Transform = CurrentTarget.Transform;			
					SelectedTarget.Transform = CurrentRoad->GetEndTransform(ClosestPoint != 0);
					SelectedTarget.SplineIk = ClosestPoint;

					SetDrawRoadMode(ERoadEditorDrawRoadMode::DrawContinue);
					return;
				}
			}
			// If the presets don't match then create an intersection and start the new road.
			else
			{
				UE_LOG(LogRoadEditor, Log, TEXT("[Editor] (DrawBegin) Road preset merge at %s..."), *UKismetSystemLibrary::GetDisplayName(CurrentRoad));
				int32 DrawTransactionId = GEditor->BeginTransaction(FText::FromString("Draw Road Start"));
				CurrentRoad->Modify();
											
				// Spawn road					
				DrawRoad = SpawnRoad(FTransform(CurrentTargetLocation));			
				AddPointToRoad(DrawRoad, Location);
				PreviewActors.Add(DrawRoad, 0);
				FRotator Rotation = CurrentRoad->ControlSpline->GetRotationAtSplinePoint(ClosestPoint, ESplineCoordinateSpace::World);
				Rotation.Yaw += 90.0f;
				DrawRoad->ControlSpline->SetRotationAtSplinePoint(0, Rotation, ESplineCoordinateSpace::World, true);				

				// Spawn Intersection
				ARoadIntersection* Intersection = SpawnIntersection(FTransform(CurrentTargetLocation));			
				PreviewActors.Add(Intersection, 0);

				FName HeadEnd = (ClosestPoint == 0) ? "Begin" : "End";

				IRoadNodeInterface::Execute_RoadNode_Connect(CurrentRoad, Intersection, HeadEnd, "Center");
				// Defer connecting DrawRoad until later
				check(Intersection->ConnectedNodes.Num() >= 1);

				// Rebuild intersection
				IRoadNodeInterface::Execute_RoadNode_Update(Intersection, true);
				Intersection->SpawnModules();
			
				SelectedTarget = FRoadEditorDrawRoadBrushTarget();
				SelectedTarget.Actor = Intersection;
				SelectedTarget.TargetType = ERoadEditorDrawRoadBrushTargetType::Intersection;
				SelectedTarget.SnapPoint = "Center";
				SelectedTarget.Transform = Intersection->GetActorTransform();
				SelectedTarget.PendingIntersectionInsertActor = DrawRoad;
				SetDrawRoadMode(ERoadEditorDrawRoadMode::DrawContinue);
				UE_LOG(LogRoadEditor, Log, TEXT("[Editor] (DrawBegin) ... finished Road preset merge %s and created %s"), 
						*UKismetSystemLibrary::GetDisplayName(CurrentRoad), *UKismetSystemLibrary::GetDisplayName(Intersection));
				return; 
			}

		}

		// Target is inside the spline. Spawn an intersection
		else
		{
			UE_LOG(LogRoadEditor, Log, TEXT("[Editor] (DrawBegin) Splitting target road %s..."), *UKismetSystemLibrary::GetDisplayName(CurrentRoad));
			int32 DrawTransactionId = GEditor->BeginTransaction(FText::FromString("Draw Road Start"));
			CurrentRoad->Modify();

			//bool bSameRoad = SelectedTarget.Actor != CurrentTarget.Actor;
			bool bClosedLoop = CurrentRoad->ControlSpline->IsClosedLoop();

			// For a circular turn, use ControlSpline's point if it's close enough
			if (ClosestPoint != -1)
			{
				CurrentTargetLocation = CurrentRoad->ControlSpline->GetLocationAtSplinePoint(ClosestPoint, ESplineCoordinateSpace::World);
			}
			// If point is too far and it's a turn, move the point to the brush
			else if (bIsTurnSegment)
			{
				CurrentRoad->ControlSpline->SetLocationAtSplinePoint(TurnSplinePoint, CurrentTargetLocation, ESplineCoordinateSpace::World);
				ClosestPoint = TurnSplinePoint;
				ControlSplineIk = TurnSplinePoint;
				CurrentRoad->RebuildMesh();
			}
			

			FTransform IkTransform = CurrentRoad->ControlSpline->GetTransformAtSplineInputKey(ControlSplineIk, ESplineCoordinateSpace::World);
			
			// Split selected road
			ARoad* HeadRoad = CurrentRoad;			
			ARoad* TailRoad = SplitRoad(HeadRoad, ClosestPoint == -1 ? ControlSplineIk : ClosestPoint);			
							
			// Spawn road					
			DrawRoad = SpawnRoad(FTransform(CurrentTargetLocation));			
			AddPointToRoad(DrawRoad, Location);
			PreviewActors.Add(DrawRoad, 0);
			FRotator Rotation = TailRoad->ControlSpline->GetRotationAtSplinePoint(0, ESplineCoordinateSpace::World);
			Rotation.Yaw += 90.0f;
			DrawRoad->ControlSpline->SetRotationAtSplinePoint(0, Rotation, ESplineCoordinateSpace::World, true);				

			// Spawn Intersection
			ARoadIntersection* Intersection = SpawnIntersection(FTransform(CurrentTargetLocation));			
			PreviewActors.Add(Intersection, 0);

			FName HeadEnd = bClosedLoop ? "Begin" : "End";
			FName TailEnd = bClosedLoop ? "End" : "Begin";

			IRoadNodeInterface::Execute_RoadNode_Connect(HeadRoad, Intersection, HeadEnd, "Center");
			IRoadNodeInterface::Execute_RoadNode_Connect(TailRoad, Intersection, TailEnd, "Center");
			// Defer connecting DrawRoad until later
			check(Intersection->ConnectedNodes.Num() >= 2);

			// Rebuild intersection
			IRoadNodeInterface::Execute_RoadNode_Update(Intersection, true);
			Intersection->SpawnModules();
			
			SelectedTarget = FRoadEditorDrawRoadBrushTarget();
			SelectedTarget.Actor = Intersection;
			SelectedTarget.TargetType = ERoadEditorDrawRoadBrushTargetType::Intersection;
			SelectedTarget.SnapPoint = "Center";
			SelectedTarget.Transform = Intersection->GetActorTransform();
			SelectedTarget.PendingIntersectionInsertActor = DrawRoad;
			SetDrawRoadMode(ERoadEditorDrawRoadMode::DrawContinue);
			UE_LOG(LogRoadEditor, Log, TEXT("[Editor] (DrawBegin) ... finished Splitting target road %s and created %s and %s"), 
					*UKismetSystemLibrary::GetDisplayName(CurrentRoad), *UKismetSystemLibrary::GetDisplayName(TailRoad), *UKismetSystemLibrary::GetDisplayName(Intersection));
			return; 
		} 
	}
	
	// From Intersection
	if (CurrentTarget.TargetType == ERoadEditorDrawRoadBrushTargetType::Intersection)
	{ 
		check(IsValid(CurrentTarget.Actor));		

		// Intersection
		if (ARoadIntersection* Intersection = Cast<ARoadIntersection>(CurrentTarget.Actor))
		{
			GEditor->BeginTransaction(FText::FromString("Draw Road Start"));
			UKismetSystemLibrary::TransactObject(Intersection);
						
			DrawRoad = SpawnRoad(FTransform(Location));
			PreviewActors.Add(DrawRoad, 0);

			AddPointToRoad(DrawRoad, Location);	
			// Defer connecting DrawRoad until after we add a snap point to it.
			
			SelectedTarget = FRoadEditorDrawRoadBrushTarget();
			SelectedTarget.PendingIntersectionInsertActor = DrawRoad;
			SelectedTarget.Actor = Intersection;
			SelectedTarget.TargetType = ERoadEditorDrawRoadBrushTargetType::Intersection;
			SelectedTarget.SnapPoint = "Center";
			SelectedTarget.Transform = Intersection->GetActorTransform();
		}
		
		SetDrawRoadMode(ERoadEditorDrawRoadMode::DrawContinue);
		return;
	} 

	// From SnapPoint
	if (CurrentTarget.TargetType == ERoadEditorDrawRoadBrushTargetType::SnapPoint)
	{
		GEditor->BeginTransaction(FText::FromString("Draw Road Start"));
		DrawRoad = SpawnRoad(FTransform(Location));		
		PreviewActors.Add(DrawRoad, nullptr);

		// Let the road know that it connected to something
		int32 Id = -1;

		//IRoadNodeInterface::Execute_RoadNode_Connect(DrawRoad, CurrentTarget.Actor, "Begin", CurrentTarget.SnapPoint);

		//ESplinePointType::Type NewPointType = ESplinePointType::Linear;
		if (UKismetInputLibrary::ModifierKeysState_IsShiftDown(UKismetInputLibrary::GetModifierKeysState()))
		{
			NewPointType = ESplinePointType::Curve;
			//DrawRoad->AddSplinePointToRoad(0, Location, NewPointType);
			AddPointToRoad(DrawRoad, Location, true, NewPointType);
			DrawRoad->ControlSpline->SetTangentsAtSplinePoint(
				0, 
				FVector::ZeroVector, 
				CurrentTarget.Transform.TransformVector(FVector::ForwardVector) * CurrentTarget.SplineIk,
				ESplineCoordinateSpace::World, 
				true
			);
		}
		else
		{
			//DrawRoad->AddSplinePointToRoad(0, Location, NewPointType);
			AddPointToRoad(DrawRoad, Location, true, NewPointType);
		}

		DrawRoadPoint = 0;
		PreviewActors.Add(DrawRoad, 0);

		// Set Actor to SnaPoint's owner? 
		SelectedTarget.Actor = CurrentTarget.Actor;
		SelectedTarget.TargetType = ERoadEditorDrawRoadBrushTargetType::SnapPoint;
		SelectedTarget.SnapPoint = CurrentTarget.SnapPoint;
		SelectedTarget.Transform = CurrentTarget.Transform;
		SelectedTarget.SplineIk = CurrentTarget.SplineIk;
		SetDrawRoadMode(ERoadEditorDrawRoadMode::DrawContinue);
		return;

	}
}

void URoadEditorWidget::DrawRoadContinue()
{	 
	TGuardValue<bool> AutoRestore(GAllowActorScriptExecutionInEditor, true); 
	UEditorActorSubsystem* ActorSubsystem = GEditor->GetEditorSubsystem<UEditorActorSubsystem>();
	ActorSubsystem->SelectNothing();
	check(DrawRoad);

	int NumPoints = DrawRoad->ControlSpline->GetNumberOfSplinePoints();
	bool bDrawRoadEnd = !NumPoints || DrawRoadPoint;
	FName DrawRoadDirection = bDrawRoadEnd ? "End" : "Begin";

	ESplinePointType::Type NewPointType = ESplinePointType::Linear;
	if (UKismetInputLibrary::ModifierKeysState_IsShiftDown(UKismetInputLibrary::GetModifierKeysState()))
	{
		NewPointType = ESplinePointType::Curve;
	}

	TArray<FRoadNetworkConnection> Connections;
	IRoadNodeInterface::Execute_RoadNode_GetConnections(DrawRoad, Connections);
	FRoadNetworkConnection* DrawRoadConnection = Connections.Num() ? &Connections[0] : NULL;	

	// Invalid target
	if (CurrentTarget.TargetType == ERoadEditorDrawRoadBrushTargetType::Invalid)
	{
		UE_LOG(LogTemp, Log, TEXT("Can't place here"));
		return;
	}

	auto FlushPendingIntersectionCreation = [&]()
	{
		// Actually make the intersection connection now that we have a longer spline
		if (SelectedTarget.PendingIntersectionInsertActor && SelectedTarget.Actor)
		{
			IRoadNodeInterface::Execute_RoadNode_Connect(SelectedTarget.PendingIntersectionInsertActor, SelectedTarget.Actor, "Begin", "Center");
			IRoadNodeInterface::Execute_RoadNode_Update(SelectedTarget.Actor, true);
			SelectedTarget.PendingIntersectionInsertActor = nullptr;
		}
	};

	// To Empty place
	if (CurrentTarget.TargetType == ERoadEditorDrawRoadBrushTargetType::None)
	{ 	
		FVector Location = CurrentTarget.Transform.GetLocation();  
		AddPointToRoad(DrawRoad, Location, bDrawRoadEnd, NewPointType);
		UCityKitElementUtils::TryForceRunConstructionScipts({ DrawRoad });
		
		if (DrawRoadConnection)
		{
			//IRoadNodeInterface::Execute_RoadNode_OnNodeModified(DrawRoadConnection->Node, DrawRoadConnection->Id);
			IRoadNodeInterface::Execute_RoadNode_Update(DrawRoadConnection->Node, true);
		}

		FlushPendingIntersectionCreation();

		SelectedTarget.TargetType = ERoadEditorDrawRoadBrushTargetType::Spline;
		SelectedTarget.Transform = DrawRoad->GetEndTransform(bDrawRoadEnd);
		SelectedTarget.SplineIk = DrawRoadPoint;
		DrawConfirm(); 
		GEditor->EndTransaction();
		GEditor->BeginTransaction(FText::FromString("Draw Road Continue"));
		DrawRoad->Modify();
		return;
	}

	// To Spline
	else if (CurrentTarget.TargetType == ERoadEditorDrawRoadBrushTargetType::Spline)
	{ 		
		ARoad* TargetRoad = Cast<ARoad>(CurrentTarget.Actor);
		check(TargetRoad);		

		bool bSameRoad = SelectedTarget.Actor == CurrentTarget.Actor;
		//bool bIsSelectedTargetHead = bSameRoad && SelectedTarget.SplineIk == 0.0f;		

		TargetRoad->ControlSpline->UpdateSpline();
		float ControlSplineIk = TargetRoad->ControlSpline->FindInputKeyClosestToWorldLocation(CurrentTarget.Transform.GetLocation());		
		FVector CurrentTargetLocation = TargetRoad->ControlSpline->GetLocationAtSplineInputKey(ControlSplineIk, ESplineCoordinateSpace::World);
		int ClosestPoint = GetPointClosestToInputKeyByDistance(TargetRoad->ControlSpline, ControlSplineIk, BrushSnapDistances[3]);
		
		int TurnSplinePoint = -1;
		bool bIsTurnSegment = TargetRoad->IsCircularTurn(CurrentTarget.SplineIk, TurnSplinePoint);		
			
		// Target is any end of the road
		if ((ClosestPoint == 0 || ClosestPoint == TargetRoad->ControlSpline->GetNumberOfSplinePoints() - 1) && !TargetRoad->ControlSpline->IsClosedLoop())
		{			
			auto Targets = RoadDrawBrush->GetSplineEndTargetsAtSameSpot(BrushSnapDistances[2]);

			// If we have more then one road's end at the same point, - spawn an intersection
			if (Targets.Num() > 1)
			{
				/// @TODO
			}
			else
			{
				if (bSameRoad)
				{
					DrawRoad->ControlSpline->SetClosedLoop(true);
					DrawRoad->RebuildMesh();

					FlushPendingIntersectionCreation();

					SelectedTarget = FRoadEditorDrawRoadBrushTarget();
					DrawRoadMode = ERoadEditorDrawRoadMode::Select;

					UCityKitElementUtils::TryForceRunConstructionScipts({ DrawRoad });
				}
				// Convert the target road to an extension of the current draw road, assuming presets match
				else if (PresetsMatchAtDrawTarget())
				{
					// This will destroy TargetRoad
					AppendRoad(DrawRoad, TargetRoad, DrawRoadPoint, ClosestPoint);
					FlushPendingIntersectionCreation();

					DrawStartConnectionId = -1;					
					DrawConfirm();
					GEditor->EndTransaction();
					SelectedTarget = FRoadEditorDrawRoadBrushTarget();
					DrawRoadMode = ERoadEditorDrawRoadMode::Select;
					UCityKitElementUtils::TryForceRunConstructionScipts({ DrawRoad });
					DrawRoad->RebuildMesh();
					DrawRoad = NULL;
					return;
				}
				// Preset don't match, create an intersection here
				else
				{
					UE_LOG(LogRoadEditor, Log, TEXT("[Editor] (DrawContinue) Merge road presets at road %s..."), 
							*UKismetSystemLibrary::GetDisplayName(TargetRoad));
					TargetRoad->Modify();

					AddPointToRoad(DrawRoad, CurrentTargetLocation, bDrawRoadEnd, NewPointType);

					// Spawn Intersection			
					ARoadIntersection* Intersection = SpawnIntersection(FTransform(CurrentTargetLocation));

					// Update node on the other end
					if (DrawRoadConnection)
					{				
						IRoadNodeInterface::Execute_RoadNode_Update(DrawRoadConnection->Node, true);
					}

					FName HeadEnd = (ClosestPoint == 0) ? "Begin" : "End";
					
					UE_LOG(LogRoadEditor, Log, TEXT("[Editor] (DrawContinue) ... connecting elements together"));

					IRoadNodeInterface::Execute_RoadNode_Connect(TargetRoad, Intersection, HeadEnd, "Center");
					IRoadNodeInterface::Execute_RoadNode_Connect(DrawRoad, Intersection, DrawRoadDirection, "Center");
					check(Intersection->ConnectedNodes.Num() == 2);

					UE_LOG(LogRoadEditor, Log, TEXT("[Editor] (DrawContinue) ... finished connecting elements together"));

					IRoadNodeInterface::Execute_RoadNode_Update(Intersection, true);
					Intersection->SpawnModules();

					DrawRoadMode = ERoadEditorDrawRoadMode::Select;
					ActorSubsystem->SelectNothing();

					FlushPendingIntersectionCreation();
					SelectedTarget = FRoadEditorDrawRoadBrushTarget();
					DrawConfirm();
					DrawRoad = NULL;
					GEditor->EndTransaction();

					UE_LOG(LogRoadEditor, Log, TEXT("[Editor] (DrawContinue) ... finished merge presets at road %s and created %s"), 
							*UKismetSystemLibrary::GetDisplayName(TargetRoad), *UKismetSystemLibrary::GetDisplayName(Intersection));
					return;
				}
			}

		}
		// Target is inside the spline, spawn intersection
		else
		{ 
			UE_LOG(LogRoadEditor, Log, TEXT("[Editor] (DrawContinue) Splitting target road %s..."), *UKismetSystemLibrary::GetDisplayName(TargetRoad));
			TargetRoad->Modify();

			// For a circular turn, use ControlSpline's point if it's close enough
			if (ClosestPoint != -1)
			{
				CurrentTargetLocation = TargetRoad->ControlSpline->GetLocationAtSplinePoint(ClosestPoint, ESplineCoordinateSpace::World);
			}
			// If point is too far and it's a turn, move the point to the brush
			else if (bIsTurnSegment)
			{
				//FVector ControlSplinePointLocation = TargetRoad->ControlSpline->GetLocationAtSplinePoint(TurnSplinePoint, ESplineCoordinateSpace::World);
				TargetRoad->ControlSpline->SetLocationAtSplinePoint(TurnSplinePoint, CurrentTargetLocation, ESplineCoordinateSpace::World);	 
				ClosestPoint = TurnSplinePoint;
				ControlSplineIk = TurnSplinePoint;
				TargetRoad->RebuildMesh();
			}
			
			bSameRoad = TargetRoad == DrawRoad;
			bool ClosedLoop = TargetRoad->ControlSpline->IsClosedLoop();

			//////// Split road 
			
			ARoad* HeadRoad = TargetRoad;
			ARoad* TailRoad = SplitRoad(HeadRoad, ClosestPoint == -1 ? ControlSplineIk : ClosestPoint);

			
			//////////////////////////////

			//UCityKitElementUtils::TryForceRunConstructionScipts({ TailRoad });

			if (bSameRoad && DrawRoadPoint)
			{
				DrawRoad = TailRoad;
			}		

			AddPointToRoad(DrawRoad, CurrentTargetLocation, bDrawRoadEnd, NewPointType);

			// Spawn Intersection			
			ARoadIntersection* Intersection = SpawnIntersection(FTransform(CurrentTargetLocation));

			// Update node on the other end
			if (DrawRoadConnection)
			{				
				IRoadNodeInterface::Execute_RoadNode_Update(DrawRoadConnection->Node, true);
			}

			FName HeadEnd = ClosedLoop ? "Begin" : "End";
			FName TailEnd = ClosedLoop ? "End" : "Begin";

			UE_LOG(LogRoadEditor, Log, TEXT("[Editor] (DrawContinue) ... connecting elements together"));

			IRoadNodeInterface::Execute_RoadNode_Connect(HeadRoad, Intersection, HeadEnd, "Center");
			IRoadNodeInterface::Execute_RoadNode_Connect(TailRoad, Intersection, TailEnd, "Center");
			IRoadNodeInterface::Execute_RoadNode_Connect(DrawRoad, Intersection, DrawRoadDirection, "Center");
			check(Intersection->ConnectedNodes.Num() == 3);

			UE_LOG(LogRoadEditor, Log, TEXT("[Editor] (DrawContinue) ... finished connecting elements together"));

			IRoadNodeInterface::Execute_RoadNode_Update(Intersection, true);
			Intersection->SpawnModules();

			DrawRoadMode = ERoadEditorDrawRoadMode::Select;
			ActorSubsystem->SelectNothing();

			FlushPendingIntersectionCreation();
			SelectedTarget = FRoadEditorDrawRoadBrushTarget();
			DrawConfirm();
			DrawRoad = NULL;
			GEditor->EndTransaction();

			UE_LOG(LogRoadEditor, Log, TEXT("[Editor] (DrawContinue) ... finished Splitting target road %s and created %s and %s"), 
					*UKismetSystemLibrary::GetDisplayName(TargetRoad), *UKismetSystemLibrary::GetDisplayName(TailRoad), *UKismetSystemLibrary::GetDisplayName(Intersection));
			return;
		}
	
	}

	// To Intersection
	else if (CurrentTarget.TargetType == ERoadEditorDrawRoadBrushTargetType::Intersection)
	{
		if (IsValid(CurrentTarget.Actor))
		{
			//IRoadNodeInterface::Execute_RoadNode_Transact(CurrentTarget.Actor);
			UKismetSystemLibrary::TransactObject(CurrentTarget.Actor);

			FVector NewPointLocation = CurrentTarget.Transform.GetLocation();
			AddPointToRoad(DrawRoad, NewPointLocation, bDrawRoadEnd);

			FlushPendingIntersectionCreation();

			if (DrawRoadConnection)
			{
				IRoadNodeInterface::Execute_RoadNode_Update(DrawRoadConnection->Node, true);
			}

			IRoadNodeInterface::Execute_RoadNode_Connect(DrawRoad, CurrentTarget.Actor, DrawRoadPoint ? "End" : "Begin", "Center");
			IRoadNodeInterface::Execute_RoadNode_Update(CurrentTarget.Actor, true);

			if (ARoadIntersection* Intersection = Cast<ARoadIntersection>(CurrentTarget.Actor))
			{
				Intersection->SpawnModules();
			}
		}
	}

	// To SnapPoint
	else if (CurrentTarget.TargetType == ERoadEditorDrawRoadBrushTargetType::SnapPoint)
	{
		int NewPointIndex = DrawRoadPoint == 0 ? 0 : DrawRoad->ControlSpline->GetNumberOfSplinePoints();
		DrawRoad->AddSplinePointToRoad(NewPointIndex, CurrentTarget.Transform.GetLocation(), ESplinePointType::Linear, true);
		
		FlushPendingIntersectionCreation();

		// Let the road know that something is connected to it
		int32 Id = -1;
		IRoadNodeInterface::Execute_RoadNode_Connect(DrawRoad, CurrentTarget.Actor, "End", CurrentTarget.SnapPoint);

		DrawRoadPoint = NewPointIndex;
		DrawRoad->Modify();
		DrawRoad->PostEditMove(true);
		DrawConfirm();
		GEditor->EndTransaction();		
	}

	// Update connection on the other end ?
	FlushPendingIntersectionCreation();

	GEditor->EndTransaction();
	DrawRoadMode = ERoadEditorDrawRoadMode::Select;
	ActorSubsystem->SelectNothing();
	SelectedTarget = FRoadEditorDrawRoadBrushTarget();
	DrawConfirm();
	DrawRoad = NULL;
	return;

}

void URoadEditorWidget::UpdateIntersectionConnections(ARoadIntersection* Intersection)
{		
	/// @TODO
}

int32 URoadEditorWidget::GetPointClosestToInputKeyByDistance(USplineComponent* Spline, float Ik, float MaxDistance)
{
	int Segment = FMath::Floor(Ik);
	float Fraction = Ik - Segment;
	float TargetDistance = Spline->GetDistanceAlongSplineAtSplineInputKey(Ik);	
	Segment += Fraction > 0.5f ? 1 : 0;
	float PointDistance = Spline->GetDistanceAlongSplineAtSplinePoint(Segment);	
	return abs(PointDistance - TargetDistance) < MaxDistance ? Segment : -1;	
}

ARoad* URoadEditorWidget::SplitRoad(ARoad* HeadRoad, float InputKey)
{
	// Split road
	// Connections stays on both roads
	UE_LOG(LogRoadEditor, Log, TEXT("[Editor] (SplitRoad) %s..."), *UKismetSystemLibrary::GetDisplayName(HeadRoad));

	// Remove connections from disconnected other ends
	FRoadNetworkConnection ConnAtEnd, ConnAtBegin;
	IRoadNodeInterface::Execute_RoadNode_GetConnection(HeadRoad, "End", ConnAtEnd);
	IRoadNodeInterface::Execute_RoadNode_GetConnection(HeadRoad, "Begin", ConnAtBegin);
	AActor* ActorAtEnd = ConnAtEnd.Node;
	AActor* ActorAtBegin = ConnAtBegin.Node;

	FSpawnRoadElementParams Params;
	Params.ElementClass = RoadClass;
	Params.RoadTool = this;
	ARoad* TailRoad = URoadEditorFunctionLibrary::SplitRoad(HeadRoad, InputKey, Params);
	TailRoad->ConnectedNodes.Empty();
	TailRoad->ClearSnapPoint(TEXT("Begin"));
	TailRoad->ClearSnapPoint(TEXT("End"));

	if (ActorAtEnd)
	{
		ActorAtEnd->Modify();
		IRoadNodeInterface::Execute_RoadNode_Disconnect(HeadRoad, "End");
		IRoadNodeInterface::Execute_RoadNode_Update(ActorAtEnd, true);
	}
	if (ActorAtBegin)
	{
		ActorAtBegin->Modify();
		IRoadNodeInterface::Execute_RoadNode_Disconnect(HeadRoad, "Begin");	
		IRoadNodeInterface::Execute_RoadNode_Update(ActorAtBegin, true);
	}

	// Element Snap Points will be removed during RebuildMesh 
	
	// Update connections of the opposite ends 
	if (ActorAtBegin)
	{
		IRoadNodeInterface::Execute_RoadNode_Connect(HeadRoad, ActorAtBegin, "Begin", "Center");
		IRoadNodeInterface::Execute_RoadNode_Update(ActorAtBegin, true);
	}
	if (ActorAtEnd)
	{
		IRoadNodeInterface::Execute_RoadNode_Connect(TailRoad, ActorAtEnd, "End", "Center");
		IRoadNodeInterface::Execute_RoadNode_Update(ActorAtEnd, true);
	}

	UE_LOG(LogRoadEditor, Log, TEXT("[Editor] (SplitRoad) ... %s <==> %s"), *UKismetSystemLibrary::GetDisplayName(HeadRoad), *UKismetSystemLibrary::GetDisplayName(TailRoad));
	
	return TailRoad;
}

void URoadEditorWidget::AppendRoad(ARoad* HeadRoad, ARoad* TailRoad, int32 HeadPoint, int32 TailPoint)
{			
	FRoadNetworkConnection HeadRoadOtherEnd, TailRoadOtherEnd;
	bool bHeadHasConnection = IRoadNodeInterface::Execute_RoadNode_GetConnection(HeadRoad, HeadPoint ? "Begin" : "End", HeadRoadOtherEnd);
	bool bTailHasConnection = IRoadNodeInterface::Execute_RoadNode_GetConnection(TailRoad, TailPoint ? "Begin" : "End", TailRoadOtherEnd);
	if (bHeadHasConnection && IsValid(HeadRoadOtherEnd.Node)) HeadRoadOtherEnd.Node->Modify();
	if (bTailHasConnection && IsValid(TailRoadOtherEnd.Node)) TailRoadOtherEnd.Node->Modify();
	TailRoad->Modify();
	
	// Change connected actor on the other TailRoad end's connected Node to DrawRoad
	if (bTailHasConnection)
	{		
		IRoadNodeInterface::Execute_RoadNode_Reconnect(
			HeadRoad,
			TailRoad,
			TailRoadOtherEnd.Node,
			TailRoadOtherEnd.Id,
			HeadPoint ? "End" : "Begin",
			TailRoadOtherEnd.NodePoint
		);	
	}
		
	TailRoad->RemoveSnapPoint(!TailPoint);		
	bool bEnd = HeadPoint || HeadRoad->ControlSpline->GetNumberOfSplinePoints() == 1;
	bool bInvertTarget = (bEnd && TailPoint) || (!bEnd && !TailPoint);
	if (bInvertTarget)
	{
		URoadUtilityLibrary::InvertSpline(TailRoad->ControlSpline);
	}		
	
	// This will destroy TailRoad
	HeadRoad->AppendRoad(TailRoad, bEnd, bInvertTarget);
	HeadRoad->RebuildMesh();
	TailRoad->Destroy();

	UCityKitElementUtils::TryForceRunConstructionScipts({ HeadRoad });

	// Update nodes on other ends
	if (bTailHasConnection) IRoadNodeInterface::Execute_RoadNode_Update(TailRoadOtherEnd.Node, true);
	if (bHeadHasConnection) IRoadNodeInterface::Execute_RoadNode_Update(HeadRoadOtherEnd.Node, true);

}

ARoad* URoadEditorWidget::SpawnRoad(FTransform Transform, ARoad* Template, bool bPreconfigure, bool bPostconfigure)
{		
	FSpawnRoadElementParams Params;
	Params.ElementClass = RoadClass;
	Params.RoadTool = this;
	Params.Transform = Transform;
	Params.Template = Template;
	Params.bPreconfigure = bPreconfigure;
	Params.bPostconfigure = bPostconfigure;

	return URoadEditorFunctionLibrary::SpawnRoad(this, Params);
}

ARoadIntersection* URoadEditorWidget::SpawnIntersection(FTransform Transform, ARoadIntersection* Template)
{		
	FSpawnRoadElementParams Params;
	Params.ElementClass = IntersectionClass;
	Params.RoadTool = this;
	Params.Transform = Transform;
	Params.Template = Template;
	Params.bPreconfigure = true;
	Params.bPostconfigure = true;

	return URoadEditorFunctionLibrary::SpawnIntersection(this, Params);
}

void URoadEditorWidget::GetSnapAngleVector(const FVector& MouseLocation, FVector& NewLocation, float SnapAngle)
{
	NewLocation = FVector::ZeroVector;
	FTransform Transform = FTransform::Identity;

	if (SelectedTarget.TargetType == ERoadEditorDrawRoadBrushTargetType::Spline)
	{
		Transform = SelectedTarget.Transform;
	}
	
	FVector Start = SelectedTarget.Transform.GetLocation();
	FVector Direction = MouseLocation - Start;
	FRotator Delta = UKismetMathLibrary::NormalizedDeltaRotator(Transform.TransformVector(FVector::ForwardVector).Rotation(), Direction.Rotation());

	float ClosestAngle = 0.0f;
	if (SnapAngle)
	{
		ClosestAngle = FMath::RoundToFloat(Delta.Yaw / SnapAngle) * SnapAngle * -1;
	}

	NewLocation = Start + Transform.TransformVector(FRotator(0, ClosestAngle, 0).Quaternion().Vector()) * Direction.Length();

}

void URoadEditorWidget::AddRoadPresetsMatch(FName Preset1, FName Preset2)
{
	MatchingRoadPresets.Push(Preset1);
	MatchingRoadPresets.Push(Preset2);
}

bool URoadEditorWidget::DoesRoadPresetMatch(FName Preset1, FName Preset2)
{
	if (Preset1.IsEqual(Preset2))
	{
		return true;
	}

	for (int i = 0; i < MatchingRoadPresets.Num(); i+= 2)
	{
		if ((MatchingRoadPresets[i].IsEqual(Preset1) || MatchingRoadPresets[i].IsEqual(Preset2)) 
			&& (MatchingRoadPresets[i + 1].IsEqual(Preset1) || MatchingRoadPresets[i + 1].IsEqual(Preset2)))
		{
			return true;
		}
	}
	return false;
}

int32 URoadEditorWidget::AddPointToRoad(ARoad* Road, FVector& Location, bool bEnd, ESplinePointType::Type PointType, bool bUpdate)
{
	int NumPoints = Road->ControlSpline->GetNumberOfSplinePoints();
	int EndPoint = NumPoints ? NumPoints : 0;
	int Index = bEnd ? EndPoint : 0;
	Road->AddSplinePointToRoad(Index, Location, PointType, bUpdate);
	DrawRoadPoint = Index + bEnd ? 1 : 0;
	return DrawRoadPoint;
}

bool URoadEditorWidget::IsTurnSegment(float InputKey, const ARoad* Road)
{
	bool bIsTurnSegment = false;
	int TurnSplinePoint = -1;
	int PrimeSplineSegment = FMath::Floor(InputKey);
	if (Road->PrimarySplineTurnSegments.Contains(PrimeSplineSegment))
	{
		TurnSplinePoint = Road->PrimarySplineTurnSegments[PrimeSplineSegment];
		if (Road->ControlSpline->CustomMetadata)
		{
			TArray<FRoadControlSplinePointData>& PointData = Road->ControlSpline->CustomMetadata->PerPointControlData;
			if (PointData.IsValidIndex(TurnSplinePoint))
			{
				bIsTurnSegment = PointData[TurnSplinePoint].bIsTurn;
			}
		}
	}
	return bIsTurnSegment;
}

////////////////////////////////////////////////////////////////////////////////////////////////

AActor* SplitSplineActor(USplineComponent* Spline, float InputKey)
{
	if (!Spline)
	{
		return nullptr;
	}

	AActor* Owner = Spline->GetOwner();
	int NumPoints = Spline->GetNumberOfSplinePoints();
	int PointIndex = FMath::FloorToInt(InputKey) % NumPoints;
	bool bIkIsPoint = fmodf(InputKey, 1.0f) <= KINDA_SMALL_NUMBER;

	if (Spline->IsClosedLoop())
	{
		FVector Position = Spline->GetLocationAtSplineInputKey(InputKey, ESplineCoordinateSpace::World);
		int NewPoint = bIkIsPoint ? PointIndex + 1 : FMath::CeilToFloat(InputKey);
		int Segment = bIkIsPoint ? PointIndex : FMath::Floor(InputKey);
		ESplinePointType::Type SplinePointType = Spline->GetSplinePointType(Segment);

		Spline->AddSplinePointAtIndex(Position, NewPoint, ESplineCoordinateSpace::World, false);
		Spline->SetSplinePointType(NewPoint, SplinePointType, false);

		if (!bIkIsPoint)
		{
			Spline->AddSplinePointAtIndex(Position, NewPoint + 1, ESplineCoordinateSpace::World, false);
			Spline->SetSplinePointType(NewPoint + 1, SplinePointType, false);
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

		Spline->SetClosedLoop(false);
		Spline->UpdateSpline();
		return Owner;
	}

	UUnrealEditorSubsystem* UnrealEditorSubsystem = GEditor->GetEditorSubsystem<UUnrealEditorSubsystem>();
	UWorld* World = UnrealEditorSubsystem->GetEditorWorld();
	//ARoad* Owner = Cast<ARoad>(Spline->GetOwner());

	FActorSpawnParameters SpawnParameters;
	SpawnParameters.Template = Spline->GetOwner();
	SpawnParameters.bNoFail = true;	
	Spline->bModifiedByConstructionScript = true;

	UClass* OwnerClass = Owner->GetClass();
	if (!OwnerClass)
	{
		OwnerClass = Owner->StaticClass();
	}
	AActor* Tail = World->SpawnActor<AActor>(OwnerClass, FVector::ZeroVector, FRotator::ZeroRotator, SpawnParameters);
	if (!Tail)
	{
		return nullptr;
	}
	USplineComponent* TailSpline = Cast<USplineComponent>(Tail->GetComponentByClass(USplineComponent::StaticClass()));
	if (!TailSpline)
	{
		return nullptr;
	}

	if (TailSpline->GetNumberOfSplinePoints() != Spline->GetNumberOfSplinePoints())
	{
		// How to duplicate a spline component properly?

		UE_LOG(LogTemp, Warning, TEXT("SplitSplineActor failed. Number of spline points %d != %d"), 
			TailSpline->GetNumberOfSplinePoints(), Spline->GetNumberOfSplinePoints());

		TailSpline->SplineCurves.Position.Points = Spline->SplineCurves.Position.Points;
		TailSpline->SplineCurves.Rotation.Points = Spline->SplineCurves.Rotation.Points;
		TailSpline->SplineCurves.Scale.Points = Spline->SplineCurves.Scale.Points;
		TailSpline->SplineCurves.ReparamTable.Points = Spline->SplineCurves.ReparamTable.Points;
		TailSpline->UpdateSpline();
	}

	URoadUtilityLibrary::CutSpline(Spline, InputKey, true);
	URoadUtilityLibrary::CutSpline(TailSpline, InputKey, false);

	return Tail;
}

void ARoadEditorSlotBrush::Update(FVector Location)
{
	
}

void USlotBrushController::FindTargets(FVector Location)
{
	if (TargetClass)
	{
		Actors.Reset();
		Targets.Reset();
		CurrentTarget = nullptr;
		bValidTarget = false;

		UGameplayStatics::GetAllActorsOfClass(GetWorld(), TargetClass, Actors);

		for (AActor* Actor : Actors)
		{
			if (IsValid(Actor))
			{								
				if (USplineComponent* Spline = Cast<USplineComponent>(Actor->GetComponentByClass(USplineComponent::StaticClass())))
				{
					float InputKeyValue = Spline->FindInputKeyClosestToWorldLocation(Location);
					FTransform Transform = Spline->GetTransformAtSplineInputKey(InputKeyValue, ESplineCoordinateSpace::World);
					float Distance = FVector::Distance(Transform.GetLocation(), Location);

					if (MaxTargetSearchDistance == 0.0f || Distance < MaxTargetSearchDistance)
					{
						Targets.Push(TTuple<float, USplineComponent*, float>(Distance, Spline, InputKeyValue));
					}
				}
			}
		}

		// Sort targets by distance to the brush	
		Targets.Sort([](auto& TargA, auto& TargB) {  return TargA.Get<0>() < TargB.Get<0>(); });	

		if (!Targets.IsEmpty())
		{
			bValidTarget = true;
			CurrentTarget   = Targets[0].Get<1>();
			CurrentTargetIk = Targets[0].Get<2>();
		}
	}
}

void USlotBrushController::TryDraw()
{
	if (!Brush)
	{
		return;
	}

	if (IsValid(CurrentTarget))
	{
		USplineComponent* Spline = CurrentTarget;
		AActor* Tail = SplitSplineActor(Spline, CurrentTargetIk);		
	}

}

ARoad* USlotBrushController::SplitRoad(ARoad* HeadRoad, float InputKey)
{
	// Split road
	// Connections stays on both roads
	UE_LOG(LogRoadEditor, Log, TEXT("[Editor] (SplitRoad) %s..."), *UKismetSystemLibrary::GetDisplayName(HeadRoad));

	// Remove connections from disconnected other ends
	FEditorScriptExecutionGuard ScriptGuard;

	FRoadNetworkConnection ConnAtEnd, ConnAtBegin;
	IRoadNodeInterface::Execute_RoadNode_GetConnection(HeadRoad, "End", ConnAtEnd);
	IRoadNodeInterface::Execute_RoadNode_GetConnection(HeadRoad, "Begin", ConnAtBegin);
	AActor* ActorAtEnd = ConnAtEnd.Node;
	AActor* ActorAtBegin = ConnAtBegin.Node;

	FSpawnRoadElementParams Params;
	Params.ElementClass = HeadRoad->GetClass();
	ARoad* TailRoad = URoadEditorFunctionLibrary::SplitRoad(HeadRoad, InputKey, Params);	
	TailRoad->ConnectedNodes.Empty();
	TailRoad->ClearSnapPoint(TEXT("Begin"));
	TailRoad->ClearSnapPoint(TEXT("End"));

	if (ActorAtEnd)
	{
		ActorAtEnd->Modify();
		IRoadNodeInterface::Execute_RoadNode_Disconnect(HeadRoad, "End");
		IRoadNodeInterface::Execute_RoadNode_Update(ActorAtEnd, true);
	}
	if (ActorAtBegin)
	{
		ActorAtBegin->Modify();
		IRoadNodeInterface::Execute_RoadNode_Disconnect(HeadRoad, "Begin");
		IRoadNodeInterface::Execute_RoadNode_Update(ActorAtBegin, true);
	}

	// Element Snap Points will be removed during RebuildMesh 

	// Update connections of the opposite ends 
	if (ActorAtBegin)
	{
		IRoadNodeInterface::Execute_RoadNode_Connect(HeadRoad, ActorAtBegin, "Begin", "Center");
		IRoadNodeInterface::Execute_RoadNode_Update(ActorAtBegin, true);
	}
	if (ActorAtEnd)
	{
		IRoadNodeInterface::Execute_RoadNode_Connect(TailRoad, ActorAtEnd, "End", "Center");
		IRoadNodeInterface::Execute_RoadNode_Update(ActorAtEnd, true);
	}

	UE_LOG(LogRoadEditor, Log, TEXT("[Editor] (SplitRoad) ... %s <==> %s"), *UKismetSystemLibrary::GetDisplayName(HeadRoad), *UKismetSystemLibrary::GetDisplayName(TailRoad));

	return TailRoad;
}


