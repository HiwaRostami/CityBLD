// Copyright 2023 WorldBLD. All rights reserved. 

#pragma once

#include "CoreMinimal.h"

#include "UObject/ObjectMacros.h"
#include "SplineMetadataDetailsFactory.h"
#include "Layout/Visibility.h"
#include "Types/SlateEnums.h"
#include "ScopedTransaction.h"
#include "Styling/SlateTypes.h"

#include "RoadControlSplineMetadataDetails.generated.h"

class USplineComponent;
class IDetailGroup;

UCLASS()
class URoadControlSplineMetadataDetailsFactory : public USplineMetadataDetailsFactoryBase
{
	GENERATED_UCLASS_BODY()

public:
	virtual ~URoadControlSplineMetadataDetailsFactory() {}
	virtual TSharedPtr<ISplineMetadataDetails> Create() override;
	virtual UClass* GetMetadataClass() const override;
};

class FRoadControlSplineMetadataDetails : public ISplineMetadataDetails, public TSharedFromThis<FRoadControlSplineMetadataDetails>
{
public:
	virtual ~FRoadControlSplineMetadataDetails() {}
	virtual FName GetName() const override { return FName(TEXT("RoadControlSplineMetadataDetails")); }
	virtual FText GetDisplayName() const override;
	virtual void Update(USplineComponent* InSplineComponent, const TSet<int32>& InSelectedKeys) override;
	virtual void GenerateChildContent(IDetailGroup& InGroup) override;

	TOptional<float> TurnRadiusValue;
	TOptional<bool> bIsTurnValue;
	TOptional<float> BankingAngleValue;

	USplineComponent* SplineComp = nullptr;
	TSet<int32> SelectedKeys;

private:
	void OnBeginSliderMovement();
	void OnEndSliderMovement(float NewValue);
	
	EVisibility IsEnabled() const { return (SelectedKeys.Num() > 0) ? EVisibility::Visible : EVisibility::Collapsed; }
	bool IsOnePointSelected() const { return SelectedKeys.Num() == 1; }

	EVisibility IsTurnRadiusVisible() const;
	TOptional<float> GetTurnRadius() const { return TurnRadiusValue; }
	void OnSetTurnRadius(float NewValue, ETextCommit::Type CommitInfo);

	EVisibility IsbIsTurnVisible() const;
	ECheckBoxState GetbIsTurn() const;
	void OnSetbIsTurn(ECheckBoxState NewCheckboxState);

	TOptional<float> GetBankingAngle() const { return BankingAngleValue; }
	void OnSetBankingAngle(float NewValue, ETextCommit::Type CommitInfo);

	class URoadControlSplineMetadata* GetMetadata() const;

private:
	TUniquePtr<FScopedTransaction> EditSliderValueTransaction;
};

