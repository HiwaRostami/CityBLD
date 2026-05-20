// Copyright 2023 WorldBLD. All rights reserved. 

#include "RoadControlSplineMetadataDetails.h"
#include "RoadControlSplineComponent.h"

#include "IDetailChildrenBuilder.h"
#include "IDetailGroup.h"
#include "DetailLayoutBuilder.h"
#include "DetailWidgetRow.h"
#include "Internationalization/Internationalization.h"
#include "Widgets/Text/STextBlock.h"
#include "Widgets/Input/SNumericEntryBox.h"
#include "ScopedTransaction.h"
#include "ComponentVisualizer.h"
#include "Widgets/Input/SVectorInputBox.h"
#include "Editor.h"

#define LOCTEXT_NAMESPACE "FRoadControlSplineMetadataDetails"

URoadControlSplineMetadataDetailsFactory::URoadControlSplineMetadataDetailsFactory(const FObjectInitializer& ObjInitializer)
	: Super(ObjInitializer)
{
	// Empty++
}

UClass* URoadControlSplineMetadataDetailsFactory::GetMetadataClass() const
{
	return URoadControlSplineMetadata::StaticClass();
}

TSharedPtr<ISplineMetadataDetails> URoadControlSplineMetadataDetailsFactory::Create()
{
	return MakeShared<FRoadControlSplineMetadataDetails>();
}

FText FRoadControlSplineMetadataDetails::GetDisplayName() const
{
	return LOCTEXT("RoadControlSplineMetadataDetails", "Road Metadata");
}

template<class T>
bool UpdateMultipleValue(TOptional<T>& CurrentValue, T InValue)
{
	if (!CurrentValue.IsSet())
	{
		CurrentValue = InValue;
	}
	else if (CurrentValue.IsSet() && CurrentValue.GetValue() != InValue)
	{
		CurrentValue.Reset();
		return false;
	}

	return true;
}

void FRoadControlSplineMetadataDetails::Update(USplineComponent* InSplineComponent, const TSet<int32>& InSelectedKeys)
{
	SplineComp = InSplineComponent;
	SelectedKeys = InSelectedKeys;
	TurnRadiusValue.Reset();
	bIsTurnValue.Reset();
	BankingAngleValue.Reset();

	if (InSplineComponent)
	{
		bool bUpdateTurnRadius = true;
		bool bUpdatebIsTurn = true;
		bool bUpdateBankingAngle = true;

		URoadControlSplineMetadata* Metadata = Cast<URoadControlSplineMetadata>(InSplineComponent->GetSplinePointsMetadata());
		if (Metadata)
		{
			for (int32 Index : InSelectedKeys)
			{
				if (bUpdateTurnRadius)
				{
					if (Metadata->PerPointControlData.IsValidIndex(Index))
					{
						FRoadControlSplinePointData* PointData = &Metadata->PerPointControlData[Index];
						if (PointData)
						{
							bUpdateTurnRadius = UpdateMultipleValue(TurnRadiusValue, PointData->TurnRadius);
						}
					}
				}

				if (bUpdatebIsTurn)
				{
					if (Metadata->PerPointControlData.IsValidIndex(Index))
					{
						FRoadControlSplinePointData* PointData = &Metadata->PerPointControlData[Index];
						if (PointData)
						{
							bUpdatebIsTurn = UpdateMultipleValue(bIsTurnValue, PointData->bIsTurn);
						}
					}
				}

				if (bUpdateBankingAngle)
				{
					if (Metadata->PerPointControlData.IsValidIndex(Index))
					{
						FRoadControlSplinePointData* PointData = &Metadata->PerPointControlData[Index];
						if (PointData)
						{
							bUpdatebIsTurn = UpdateMultipleValue(BankingAngleValue, PointData->BankingAngle);
						}
					}
				}
			}
		}
	}
}
template<class T>
void SetValues(FRoadControlSplineMetadataDetails& Details, TArray<FInterpCurvePoint<T>>& Points, const T& NewValue)
{
	Details.SplineComp->GetSplinePointsMetadata()->Modify();
	for (int32 Index : Details.SelectedKeys)
	{
		Points[Index].OutVal = NewValue;
	}

	Details.SplineComp->UpdateSpline();
	Details.SplineComp->bSplineHasBeenEdited = true;
	static FProperty* SplineCurvesProperty = FindFProperty<FProperty>(USplineComponent::StaticClass(), GET_MEMBER_NAME_CHECKED(USplineComponent, SplineCurves));
	FComponentVisualizer::NotifyPropertyModified(Details.SplineComp, SplineCurvesProperty);
	Details.Update(Details.SplineComp, Details.SelectedKeys);

	if (GEditor)
	{
		GEditor->RedrawLevelEditingViewports(true);
	}
}

void FRoadControlSplineMetadataDetails::OnBeginSliderMovement()
{
	EditSliderValueTransaction = MakeUnique<FScopedTransaction>(LOCTEXT("EditRoadSplineProperty", "Edit Road Spline Property"));
}

void FRoadControlSplineMetadataDetails::OnEndSliderMovement(float NewValue)
{
	EditSliderValueTransaction.Reset();
}

URoadControlSplineMetadata* FRoadControlSplineMetadataDetails::GetMetadata() const
{
	URoadControlSplineMetadata* Metadata = SplineComp ? Cast<URoadControlSplineMetadata>(SplineComp->GetSplinePointsMetadata()) : nullptr;
	return Metadata;
}

EVisibility FRoadControlSplineMetadataDetails::IsTurnRadiusVisible() const
{
	URoadControlSplineMetadata* Metadata = GetMetadata();
	return (Metadata && Metadata->CanEditTurnRadius()) ? IsEnabled() : EVisibility::Collapsed;
}

void FRoadControlSplineMetadataDetails::OnSetTurnRadius(float NewValue, ETextCommit::Type CommitInfo)
{
	if (URoadControlSplineMetadata* Metadata = GetMetadata())
	{
		for (int32 SelectedKey : SelectedKeys)
		{
			Metadata->PerPointControlData[SelectedKey].TurnRadius = NewValue;
		}
		
		const FScopedTransaction Transaction(LOCTEXT("SetTurnRadius", "Set spline point corner radius"));
			
		if (FProperty* PerPointControlDataProperty = FindFProperty<FProperty>(URoadControlSplineMetadata::StaticClass(),
			GET_MEMBER_NAME_CHECKED(URoadControlSplineMetadata, PerPointControlData)))
		{
			FPropertyChangedEvent PropertyChangedEvent(PerPointControlDataProperty, EPropertyChangeType::Unspecified);
			Metadata->OwningSpline->PostEditChangeProperty(PropertyChangedEvent);
		}	
		
		if (GEditor)
		{
			GEditor->RedrawLevelEditingViewports(true);
		}
	}
}

void FRoadControlSplineMetadataDetails::OnSetBankingAngle(float NewValue, ETextCommit::Type CommitInfo)
{
	if (URoadControlSplineMetadata* Metadata = GetMetadata())
	{
		for (int32 SelectedKey : SelectedKeys)
		{
			Metadata->PerPointControlData[SelectedKey].BankingAngle = NewValue;
		}
		
		const FScopedTransaction Transaction(LOCTEXT("SetBankingAngle", "Set spline point banking angle"));
			
		if (FProperty* PerPointControlDataProperty = FindFProperty<FProperty>(URoadControlSplineMetadata::StaticClass(),
			GET_MEMBER_NAME_CHECKED(URoadControlSplineMetadata, PerPointControlData)))
		{
			FPropertyChangedEvent PropertyChangedEvent(PerPointControlDataProperty, EPropertyChangeType::Unspecified);
			Metadata->OwningSpline->PostEditChangeProperty(PropertyChangedEvent);
		}	
		
		if (GEditor)
		{
			GEditor->RedrawLevelEditingViewports(true);
		}
	}
}

ECheckBoxState FRoadControlSplineMetadataDetails::GetbIsTurn() const 
{ 
	if (!bIsTurnValue.IsSet())
	{
		return ECheckBoxState::Undetermined;
	}
	return bIsTurnValue.GetValue() ? ECheckBoxState::Checked : ECheckBoxState::Unchecked;
}

void FRoadControlSplineMetadataDetails::OnSetbIsTurn(ECheckBoxState NewCheckboxState)
{
	if (URoadControlSplineMetadata* Metadata = GetMetadata())
	{
		const FScopedTransaction Transaction(LOCTEXT("SetIsTurn", "Set spline point turn switch"));

		for (int32 SelectedKey : SelectedKeys)
		{
			Metadata->PerPointControlData[SelectedKey].bIsTurn = NewCheckboxState == ECheckBoxState::Checked;
		}

		//SetValues<float>(*this, Metadata->Depth.Points, NewValue);
		FProperty* PerPointControlDataProperty = FindFProperty<FProperty>(URoadControlSplineMetadata::StaticClass(),
			GET_MEMBER_NAME_CHECKED(URoadControlSplineMetadata, PerPointControlData));

		FComponentVisualizer::NotifyPropertyModified(Metadata->OwningSpline, PerPointControlDataProperty);
		//GEditor->RedrawLevelEditingViewports(true);
	}
}

EVisibility FRoadControlSplineMetadataDetails::IsbIsTurnVisible() const
{
	return IsTurnRadiusVisible();
}

void FRoadControlSplineMetadataDetails::GenerateChildContent(IDetailGroup& DetailGroup)
{
	DetailGroup.AddWidgetRow()
		.RowTag("Turn Radius")
		.FilterString(LOCTEXT("TurnRadius", "Turn Radius"))
		.Visibility(TAttribute<EVisibility>(this, &FRoadControlSplineMetadataDetails::IsTurnRadiusVisible))
		.NameContent()
		.HAlign(HAlign_Left)
		.VAlign(VAlign_Center)
		[
			SNew(STextBlock)
			.Text(LOCTEXT("TurnRadius", "Turn Radius"))
			.Font(IDetailLayoutBuilder::GetDetailFont())
		]
		.ValueContent()
		.MinDesiredWidth(125.0f)
		.MaxDesiredWidth(125.0f)
		[
			SNew(SNumericEntryBox<float>)
			.Value(this, &FRoadControlSplineMetadataDetails::GetTurnRadius)
			.AllowSpin(true)
			.MinValue(0.0f)
			// Because we have no upper limit in MaxSliderValue, we need to "unspecify" the max value here, otherwise the spinner has a limited range,
			//  with TNumericLimits<NumericType>::Max() as the MaxValue and the spinning increment is huge
			.MaxValue(TOptional<float>()) 
			.MinSliderValue(0.0f)
			.MaxSliderValue(TOptional<float>()) // No upper limit
			.OnBeginSliderMovement(this, &FRoadControlSplineMetadataDetails::OnBeginSliderMovement)
			.OnEndSliderMovement(this, &FRoadControlSplineMetadataDetails::OnEndSliderMovement)
			.UndeterminedString(LOCTEXT("Multiple", "Multiple"))
			.OnValueCommitted(this, &FRoadControlSplineMetadataDetails::OnSetTurnRadius)
			.OnValueChanged(this, &FRoadControlSplineMetadataDetails::OnSetTurnRadius, ETextCommit::OnEnter)
			.Font(IDetailLayoutBuilder::GetDetailFont())
		];

	DetailGroup.AddWidgetRow()
		.RowTag("IsTurn")
		.FilterString(LOCTEXT("IsTurn", "IsTurn"))
		.Visibility(TAttribute<EVisibility>(this, &FRoadControlSplineMetadataDetails::IsbIsTurnVisible))
		.NameContent()
		.HAlign(HAlign_Left)
		.VAlign(VAlign_Center)
		[
			SNew(STextBlock)
			.Text(LOCTEXT("Is Turn", "Is Turn"))
			.Font(IDetailLayoutBuilder::GetDetailFont())
		]
		.ValueContent()
		.MinDesiredWidth(125.0f)
		.MaxDesiredWidth(125.0f)
		[
			SNew(SCheckBox)
			.IsChecked(this, &FRoadControlSplineMetadataDetails::GetbIsTurn)
			.OnCheckStateChanged(this, &FRoadControlSplineMetadataDetails::OnSetbIsTurn)
		];

	DetailGroup.AddWidgetRow()
		.RowTag("Banking Angle")
		.FilterString(LOCTEXT("BankingAngle", "Banking Angle"))
		.Visibility(EVisibility::Visible)
		.NameContent()
		.HAlign(HAlign_Left)
		.VAlign(VAlign_Center)
		[
			SNew(STextBlock)
			.Text(LOCTEXT("BankingAngle", "Banking Angle"))
			.Font(IDetailLayoutBuilder::GetDetailFont())
		]
		.ValueContent()
		.MinDesiredWidth(125.0f)
		.MaxDesiredWidth(125.0f)
		[
			SNew(SNumericEntryBox<float>)
			.Value(this, &FRoadControlSplineMetadataDetails::GetBankingAngle)
			.AllowSpin(true)
			.MinValue(-180.0f)
			.MaxValue(180.0f) 
			.MinSliderValue(-180.0f)
			.MaxSliderValue(180.0f)
			.OnBeginSliderMovement(this, &FRoadControlSplineMetadataDetails::OnBeginSliderMovement)
			.OnEndSliderMovement(this, &FRoadControlSplineMetadataDetails::OnEndSliderMovement)
			.UndeterminedString(LOCTEXT("Multiple", "Multiple"))
			.OnValueCommitted(this, &FRoadControlSplineMetadataDetails::OnSetBankingAngle)
			.OnValueChanged(this, &FRoadControlSplineMetadataDetails::OnSetBankingAngle, ETextCommit::OnEnter)
			.Font(IDetailLayoutBuilder::GetDetailFont())
		];
}

#undef LOCTEXT_NAMESPACE
