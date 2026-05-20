// Copyright 2023 WorldBLD. All rights reserved. 

#pragma once

#include "CoreMinimal.h"
#include "Components/SplineComponent.h"

#include "ISplineVizCustomizerInterface.h"

#include "RoadControlSplineComponent.generated.h"

///////////////////////////////////////////////////////////////////////////////////////////////////

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnSplinePointSelectionChanged, USplineComponent*, Spline, const TSet<int32>&, Selection);

// A custom spline component for creating Roads in CityBLD.
UCLASS(BlueprintType, Blueprintable, ClassGroup = (CityBLD), meta = (BlueprintSpawnableComponent))
class CITYBUILDERRUNTIME_API URoadControlSplineComponent : public USplineComponent, public ISplineVizCustomizerInterface
{
	GENERATED_BODY()
public:
	URoadControlSplineComponent(const FObjectInitializer& ObjectInitializer);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Roads")
	float DefaultTurnRadius {2000.0f};

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Roads")
	FVector2D TurnRadiusLimit{ 1000.0f, 10000.0f };

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Roads|Visuals")
	FVector VisOffset{ FVector(0.0f, 0.0f, 1.0f) };

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Roads|Visuals")
	float SegmentLineThicknessOverride {0.0f};

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Roads|Visuals")
	bool bDrawLines {false};

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Roads|Visuals")
	float GrabHandleSize {16.0f};

	UPROPERTY(Instanced, BlueprintReadWrite, Category = "Roads")
	class URoadControlSplineMetadata* CustomMetadata;

	virtual USplineMetadata* GetSplinePointsMetadata() override;
	virtual const USplineMetadata* GetSplinePointsMetadata() const override;

	DECLARE_MULTICAST_DELEGATE_TwoParams(FOnChangeData, FRoadControlSplinePointData&, FPropertyChangedEvent&);
	FOnChangeData OnCustomMetadataChanged;

	UPROPERTY(BlueprintAssignable)
	FOnSplinePointSelectionChanged OnPointSelectionChanged;

#if WITH_EDITOR
	virtual void PostEditChangeProperty(struct FPropertyChangedEvent& PropertyChangedEvent) override;
	virtual bool Modify(bool bAlwaysMarkDirty=true) override;	        
#endif

	float GetAngle(int32 Index);
	float GetTangLen(int32 Index);
	void GetChildPoints(int32 Index, FVector& PointA, FVector& PointB);
	
};

///////////////////////////////////////////////////////////////////////////////////////////////////

USTRUCT(BlueprintType)
struct CITYBUILDERRUNTIME_API FRoadControlSplinePointData
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Roads")
	bool bIsTurn {true};

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Roads", Meta=(EditCondition="bIsTurn"))
	float TurnRadius {0.0f};
	
	// The banking angle at this control point. This is the counter-clockwise angle (in Degrees) around the direction of road travel.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Roads")
	float BankingAngle {0.0f};

	// (Advanced) This point is weakly attached to another actor and can be semi-freely moved.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Roads")
	bool bIsSnapJoint {false};

	// (Advanced) This point is strongly attached to another actor.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Roads")
	bool bIsSnapPoint {false};

	// (Advanced) The identify of this snap point
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Roads")
	FName SnapId {NAME_None};

};

UCLASS(BlueprintType, Blueprintable)
class CITYBUILDERRUNTIME_API URoadControlSplineMetadata : public USplineMetadata
{
	GENERATED_BODY()

public:
#if WITH_EDITOR
	virtual void PostEditChangeProperty(struct FPropertyChangedEvent& PropertyChangedEvent) override;
#endif
	virtual void InsertPoint(int32 Index, float t, bool bClosedLoop) override;
	virtual void UpdatePoint(int32 Index, float t, bool bClosedLoop) override;
	virtual void AddPoint(float InputKey) override;
	virtual void RemovePoint(int32 Index) override;
	virtual void DuplicatePoint(int32 Index) override;
	virtual void CopyPoint(const USplineMetadata* FromSplineMetadata, int32 FromIndex, int32 ToIndex) override;
	virtual void Reset(int32 NumPoints) override;
	virtual void Fixup(int32 NumPoints, USplineComponent* SplineComp) override;
	
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Roads")
	TArray<FRoadControlSplinePointData> PerPointControlData;

	bool CanEditTurnRadius() { return true; }

	UPROPERTY(Transient)
	URoadControlSplineComponent* OwningSpline {nullptr};
};

///////////////////////////////////////////////////////////////////////////////////////////////////
