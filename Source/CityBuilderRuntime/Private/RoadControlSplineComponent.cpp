// Copyright 2023 WorldBLD. All rights reserved. 

#include "RoadControlSplineComponent.h"
#include "Kismet/KismetMathLibrary.h"

///////////////////////////////////////////////////////////////////////////////////////////////////

URoadControlSplineComponent::URoadControlSplineComponent(const FObjectInitializer& ObjectInitializer) 
	: Super(ObjectInitializer)
{
	CustomMetadata = ObjectInitializer.CreateDefaultSubobject<URoadControlSplineMetadata>(this, TEXT("CustomMetadata"));
	if (CustomMetadata)
	{
		CustomMetadata->OwningSpline = this;
	}
}

USplineMetadata* URoadControlSplineComponent::GetSplinePointsMetadata() { return CustomMetadata; }
const USplineMetadata* URoadControlSplineComponent::GetSplinePointsMetadata() const { return CustomMetadata; }

#if WITH_EDITOR
void URoadControlSplineComponent::PostEditChangeProperty(struct FPropertyChangedEvent& PropertyChangedEvent)
{
	Super::PostEditChangeProperty(PropertyChangedEvent);
#if 0
	if (PropertyChangedEvent.Property && !CustomMetadata->PerPointControlData.IsEmpty())
	{
		OnCustomMetadataChanged.Broadcast(CustomMetadata->PerPointControlData[0], PropertyChangedEvent);
	}
#endif
	GetOwner()->PostEditChangeProperty(PropertyChangedEvent);
}

bool URoadControlSplineComponent::Modify(bool bAlwaysMarkDirty)
{
	Super::Modify(bAlwaysMarkDirty);
	if (CustomMetadata)
	{
		CustomMetadata->Modify(bAlwaysMarkDirty);
	}
	return true;
}

#endif

float URoadControlSplineComponent::GetAngle(int32 Index)
{	
	int NumPoints = GetNumberOfSplinePoints();
	check(NumPoints);

	Index = (Index + NumPoints) % NumPoints;
	int IPrev = (Index - 1 + NumPoints) % NumPoints;
	int INext = (Index + 1 + NumPoints) % NumPoints;
	
	FInterpCurveVector& SplinePosition = GetSplinePointsPosition();		
	FInterpCurvePoint<FVector>& CurrPoint = SplinePosition.Points[Index];
	FInterpCurvePoint<FVector>& PrevPoint = SplinePosition.Points[IPrev];
	FInterpCurvePoint<FVector>& NextPoint = SplinePosition.Points[INext];

	FVector VIn = (CurrPoint.OutVal - PrevPoint.OutVal).GetSafeNormal();
	FVector VOut = (NextPoint.OutVal - CurrPoint.OutVal).GetSafeNormal();
	if (!IsClosedLoop())
	{
		if (Index == 0) VIn = VOut * 1.0f;
		if (Index == NumPoints - 1)  VOut = VIn * -1.0f;
	}

	//FRotator Delta = UKismetMathLibrary::NormalizedDeltaRotator(VIn.Rotation(), VOut.Rotation());
	return FQuat::FindBetweenNormals(VIn, VOut).GetAngle(); //UKismetMathLibrary::DegreesToRadians(Delta.Yaw);
}

float URoadControlSplineComponent::GetTangLen(int32 Index)
{
	check(CustomMetadata);
	TArray<FRoadControlSplinePointData>& CustomPointsData = CustomMetadata->PerPointControlData;
	if (Index > 0 && Index < CustomPointsData.Num())
	{
		FRoadControlSplinePointData& PointData = CustomPointsData[Index];

		if (PointData.bIsTurn)
		{
			float Angle = GetAngle(Index);
			if (FMath::IsNearlyEqual(abs(Angle), PI))
			{
				Angle = 0.0f;
			}
			return abs(PointData.TurnRadius * tan(Angle * 0.5));
		}
	}
	return 0.0f;
}

void URoadControlSplineComponent::GetChildPoints(int32 Index, FVector& A, FVector& B)
{
	check(CustomMetadata);
	TArray<FRoadControlSplinePointData>& CustomPointsData = CustomMetadata->PerPointControlData;
	FRoadControlSplinePointData& PointData = CustomPointsData[Index];

	int NumPoints = GetNumberOfSplinePoints();
	check(NumPoints);

	Index = (Index + NumPoints) % NumPoints;
	int IPrev = (Index - 1 + NumPoints) % NumPoints;
	int INext = (Index + 1 + NumPoints) % NumPoints;

	FVector Point = GetLocationAtSplinePoint(Index, ESplineCoordinateSpace::World);
	FVector Next  = GetLocationAtSplinePoint(INext, ESplineCoordinateSpace::World);
	FVector Prev = GetLocationAtSplinePoint(IPrev, ESplineCoordinateSpace::World);

	A = (Prev - Point).GetSafeNormal();
	B = (Next - Point).GetSafeNormal();
		
	if (PointData.bIsTurn)
	{
		float Angle = GetAngle(Index);
		float TangLen = abs(PointData.TurnRadius * tan(Angle * 0.5));

		A = Point + A * TangLen; 
		B = Point + B * TangLen;		
	}	
}


///////////////////////////////////////////////////////////////////////////////////////////////////

#if WITH_EDITOR
void URoadControlSplineMetadata::PostEditChangeProperty(struct FPropertyChangedEvent& PropertyChangedEvent)
{
	Super::PostEditChangeProperty(PropertyChangedEvent);
}
#endif

void URoadControlSplineMetadata::InsertPoint(int32 Index, float t, bool bClosedLoop)
{	
	FRoadControlSplinePointData& NewData = PerPointControlData.InsertDefaulted_GetRef(Index);
	if (OwningSpline)
	{
		NewData.TurnRadius = OwningSpline->DefaultTurnRadius;
	}
}

void URoadControlSplineMetadata::UpdatePoint(int32 Index, float t, bool bClosedLoop)
{
	// Empty
}

void URoadControlSplineMetadata::AddPoint(float InputKey)
{
	FRoadControlSplinePointData& NewData = PerPointControlData.AddDefaulted_GetRef();
	if (OwningSpline)
	{
		NewData.TurnRadius = OwningSpline->DefaultTurnRadius;
	}
}

void URoadControlSplineMetadata::RemovePoint(int32 Index)
{
	if (PerPointControlData.IsValidIndex(Index))
	{
		PerPointControlData.RemoveAt(Index);
	}
}

void URoadControlSplineMetadata::DuplicatePoint(int32 Index)
{
	PerPointControlData.AddDefaulted_GetRef() = PerPointControlData[Index];
}

void URoadControlSplineMetadata::CopyPoint(const USplineMetadata* FromSplineMetadata, int32 FromIndex, int32 ToIndex)
{
	/// @TODO
}

void URoadControlSplineMetadata::Reset(int32 NumPoints)
{
	//PerPointControlData.Empty();
	PerPointControlData.Reset(NumPoints);
	for (int32 Idx = 0; Idx < NumPoints; Idx += 1)
	{
		FRoadControlSplinePointData& NewData = PerPointControlData.AddDefaulted_GetRef();
		if (OwningSpline)
		{
			NewData.TurnRadius = OwningSpline->DefaultTurnRadius;
		}
	}
}

void URoadControlSplineMetadata::Fixup(int32 NumPoints, USplineComponent* SplineComp)
{
	/// @TODO
}

///////////////////////////////////////////////////////////////////////////////////////////////////