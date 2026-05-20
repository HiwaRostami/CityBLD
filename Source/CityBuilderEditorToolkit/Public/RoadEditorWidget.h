// Copyright 2023 WorldBLD. All rights reserved. 

#pragma once

#include "CoreMinimal.h"
//#include "Engine/DataTable.h"

#include "CityEditorToolkit.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "CityKitElementUtils.h"
#include "CityBuilderEditController.h"
#include "RoadModule.h"

#include "GameplayTagContainer.h"
#include "RoadEditorWidget.generated.h"

UENUM(BlueprintType)
enum class ERoadEditorMode : uint8
{
	None,
	Roads,
	Lanes,
	Modules
};

UENUM(BlueprintType)
enum class ERoadEditorDrawRoadBrushTargetType : uint8
{
	None,
	Invalid,
	Spline,
	SnapPoint,
	Intersection
};

UENUM(BlueprintType)
enum class ERoadEditorDrawRoadMode : uint8
{
	None,
	Select,
	DrawStart,
	DrawContinue,
	DrawFinish
}; 

UENUM(BlueprintType)
enum class ERoadEditorDrawRoadBrushTargetStatus : uint8
{
	None,
	RoadTooShort,
	IntersectIntersection,
	IntersectSelf,
	PresetMismatch,
	SlopeAngle,
	AngleIsTooSharp,
	ImplementationLimitation,
};

USTRUCT(BlueprintType)
struct FRoadEditorDrawRoadBrushTarget
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Roads")
	FTransform Transform {FTransform::Identity};

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Roads")
	FName SnapPoint {NAME_None};

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Roads")
	float SplineIk{-1.0};

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Roads")
	AActor* Actor {nullptr};

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Roads")
	ERoadEditorDrawRoadBrushTargetType TargetType {0};

	UPROPERTY(VisibleAnywhere, BlueprintReadWrite, Category = "Roads")
	FString TargetTypeReason{};

	UPROPERTY(VisibleAnywhere, BlueprintReadWrite, Category = "Roads")
	AActor* PendingIntersectionInsertActor {nullptr};

};

USTRUCT(BlueprintType, Blueprintable)
struct FRoadEditorRoadModulesPreset
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Roads") FString Name;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Roads") FString StreetStyleName;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Roads") TArray<UClass*> LeftSideModules;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Roads") TArray<UClass*> RightSideModules;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Roads") TArray<UClass*> CenterModules;
};

////////////////////////////////////////////////////////////////////////////////////////////////


UCLASS(BlueprintType, Blueprintable)
class CITYBUILDEREDITORTOOLKIT_API ARoadEditorDrawRoadBrush : public AActor
{
	GENERATED_BODY()

	friend class URoadEditorWidget;

public:

	UFUNCTION(Blueprintcallable, Category = "Tool")
	virtual void Update(FVector Location);  

	TArray<TTuple<float, FRoadEditorDrawRoadBrushTarget>> GetSplineEndTargetsAtSameSpot(float MinDistance);

private:
	
	//TArray<TTuple<float, FRoadEditorDrawRoadBrushTarget>> Targets;
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnDrawRoadModeChanged, ERoadEditorDrawRoadMode, PreviousMode, ERoadEditorDrawRoadMode, NewMode);


UCLASS()
class CITYBUILDEREDITORTOOLKIT_API URoadEditorWidget : public UCityBuilderEditController
{
	GENERATED_BODY()

public:

	URoadEditorWidget(const class FObjectInitializer& ObjectInitializer);

	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Tool")
	TSubclassOf<ARoadEditorDrawRoadBrush> RoadDrawBrushClass;

	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Tool", meta = (MustImplement = "/Script/CityBuilderRuntime.RoadNodeInterface"))
	TSubclassOf<AActor> RoadClass;

	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Tool", meta = (MustImplement = "/Script/CityBuilderRuntime.RoadNodeInterface"))
	TSubclassOf<AActor> IntersectionClass;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tool")
	ERoadEditorDrawRoadMode DrawRoadMode;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tool")
	ARoad* DrawRoad{ nullptr };

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tool")
	int DrawRoadPoint{ 0 };

	UPROPERTY(BlueprintAssignable)
	FOnDrawRoadModeChanged OnDrawRoadModeChangedDelegate;

	UPROPERTY(BlueprintReadWrite, Category = "Tool")
	ARoadEditorDrawRoadBrush* RoadDrawBrush;

	// See ERoadEditorDrawRoadBrushTargetType
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tool")
	TArray<float> BrushSnapDistances{ 0, 0, 800.0f, 900.0f, 900.0f };

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tool")
	bool bSnappingEnabled {true};

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tool")
	float MaxTargetSearchDistance{ 10000.0f };

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tool")
	FRoadEditorDrawRoadBrushTarget CurrentTarget;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tool")
	FRoadEditorDrawRoadBrushTarget SelectedTarget;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tool")
	bool bCanDraw{ false };

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tool")
	ERoadEditorDrawRoadBrushTargetStatus CurrentTargetStatus;

	// Actors that are spawned as a preview during a draw operation 
	// and will be removed on draw cancel
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tool")
	TMap<AActor*, AActor*> PreviewActors;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tool")
	FSpawnModulesParams ModulesSpawnParams;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tool")
	bool bGenerateBridgeModules{ false };

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tool")
	float MinRoadLengthMultiplier {2.5f};

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tool")
	float MinAllowedDistanceToIntersectionMultiplier{ 1.25f };

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tool|Constraints")
	bool bUseEditorConstraints {true};

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tool|Constraints")
	float MaxSlopeAngle {30.0f};

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tool|Constraints")
	float IntersectionMinAngleBetweenRoads {30.0f};

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tool|Constraints")
	float MinAngleAtRoadBends {25.0f};

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tool|Constraints")
	float MinDistanceBetweenIntersections {2000.0};

	// True - ignore road styles mismatch, False - use the matching list
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tool|Constraints")
	bool bAllowRoadPresetMismatch {false};

	// Pairs of presets(i, i+1) which we consider matching
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tool|Constraints")
	TArray<FName> MatchingRoadPresets;

	// False - always use preset of the road that you start to draw from
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tool")
	bool bCheckRoadPresetOnDrawStart {true};

	bool IsTurnSegment(float InputKey, const ARoad* Road);

	///////////////////////////////////////////////////////////////////

	UFUNCTION(BlueprintCallable, Category = "Tool")
	void FindTargets(FVector Location);

	UFUNCTION(BlueprintCallable, Category = "Tool")
	bool BrushShouldSnap(FVector MouseLocation);
	
	UFUNCTION(BlueprintCallable, Category = "Tool")
	void DrawRoadStart();

	UFUNCTION(BlueprintCallable, Category = "Tool")
	void DrawRoadContinue();

	UFUNCTION(BlueprintCallable, Category = "Tool")
	void DrawUpdate();

	UFUNCTION(BlueprintCallable, Category = "Tool")
	void DrawConfirm();

	UFUNCTION(BlueprintCallable, Category = "Tool")
	void DrawCancel();

	UFUNCTION(BlueprintCallable, Category = "Tool")
	bool SpawnDrawBrush(const FTransform& Transform, bool bDeleteIfExists = true);

	UFUNCTION(BlueprintCallable, Category = "Tool")
	void SetDrawRoadMode(ERoadEditorDrawRoadMode NewMode);

	UFUNCTION()
	void OnDrawRoadModeChanged(ERoadEditorDrawRoadMode PrevMode, ERoadEditorDrawRoadMode NewMode);

	UFUNCTION(BlueprintCallable, Category = "Tool")
	ARoad* SplitRoad(ARoad* Road, float InputKey);

	UFUNCTION(BlueprintCallable, Category = "Tool")
	void AppendRoad(ARoad* HeadRoad, ARoad* TailRoad, int32 HeadPoint, int32 TailPoint);

	UFUNCTION(BlueprintCallable, Category = "Tool")
	ARoad* SpawnRoad(FTransform Transform, ARoad* Template = nullptr, bool bPreconfigure = true, bool bPostconfigure = true);

	UFUNCTION(BlueprintImplementableEvent, Category = "Tool")
	void PreConfigureSpawnedRoad(ARoad* NewRoad);

	UFUNCTION(BlueprintImplementableEvent, Category = "Tool")
	void PostConfigureSpawnedRoad(ARoad* NewRoad);

	UFUNCTION(BlueprintCallable, Category = "Tool")
	ARoadIntersection* SpawnIntersection(FTransform Transform, ARoadIntersection* Template = nullptr);

	UFUNCTION(BlueprintImplementableEvent, Category = "Tool")
	void PreConfigureSpawnedIntersection(ARoadIntersection* NewIntersection);

	UFUNCTION(BlueprintImplementableEvent, Category = "Tool")
	void PostConfigureSpawnedIntersection(ARoadIntersection* NewIntersection);

	UFUNCTION(BlueprintPure, BlueprintImplementableEvent, Category = "Tool")
	FCityKitElementPoint GetActiveSnapPoint() const;

	UFUNCTION(BlueprintCallable, BlueprintImplementableEvent, Category = "Tool")
	void GetActiveSnapLines(TArray<FCityKitElementEdge>& OutLines);

	UFUNCTION(BlueprintCallable, BlueprintImplementableEvent, Category = "Tool")
	void GetActiveSnapJunctions(TArray<FCityKitElementPoint>& OutPoints);

	UFUNCTION(BlueprintCallable, Category = "Tool")
	void GetSnapAngleVector(const FVector& MouseLocation, FVector& Direction, float SnapAngle=45.0f);

	UFUNCTION(BlueprintImplementableEvent, Category = "Tool")
	void CurrentTargetStatusChanged();

	UFUNCTION(BlueprintCallable, Category = "Tool")
	void AddRoadPresetsMatch(FName Preset1, FName Preset2);

	UFUNCTION(BlueprintCallable, Category = "Tool")
	bool DoesRoadPresetMatch(FName Preset1, FName Preset2);

	UFUNCTION(BlueprintImplementableEvent, Category = "Tool")
	void OnDrawConfirmed();
	
	UFUNCTION(BlueprintCallable, Category = "Tool")
	int32 AddPointToRoad(ARoad* Road, FVector& Location, bool bEnd = true, ESplinePointType::Type PointType = ESplinePointType::Linear, bool bUpdate = true);

private:
	
	void UpdateIntersectionConnections(ARoadIntersection* Intersection);

	int32 DrawStartConnectionId{ -1 };
	int32 GetPointClosestToInputKeyByDistance(class USplineComponent* Spline, float Ik, float MaxDistance);
	void SafeDeleteActors(TSubclassOf<UInterface> Class);

	// Will remove later
	TArray<AActor*> UpdateActors;

	bool PresetsMatchAtDrawTarget();

};


UCLASS(BlueprintType, Blueprintable)
class CITYBUILDEREDITORTOOLKIT_API ARoadEditorSlotBrush : public AActor
{
	GENERATED_BODY()

public:
	

	UFUNCTION(BlueprintCallable, Category = "Tool")
	void Update(FVector Location);

};

UCLASS()
class CITYBUILDEREDITORTOOLKIT_API USlotBrushController : public UCityBuilderEditController
{
	GENERATED_BODY()

public:

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tool")
	ARoadEditorSlotBrush* Brush {nullptr};

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tool")
	ERoadEditorDrawRoadMode Mode { ERoadEditorDrawRoadMode::Select };

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tool")
	float MaxTargetSearchDistance{ 10000.0f };

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tool")
	UClass* TargetClass{ nullptr };

	UPROPERTY(VisibleAnywhere, BlueprintReadonly, Category = "Tool")
	class USplineComponent* CurrentTarget{ nullptr };
	
	UPROPERTY(VisibleAnywhere, BlueprintReadonly, Category = "Tool")
	float CurrentTargetIk{ 0.0f };

	UPROPERTY(VisibleAnywhere, BlueprintReadonly, Category = "Tool")
	bool bValidTarget{ false };

	UFUNCTION(BlueprintCallable, Category = "Tool")
	void FindTargets(FVector Location);

	UFUNCTION(BlueprintCallable, Category = "Tool")
	void TryDraw(); 

	UFUNCTION(BlueprintCallable, Category = "Tool")
	ARoad* SplitRoad(ARoad* HeadRoad, float InputKey);

private:

	TArray<AActor*> Actors;
	TArray<TTuple<float, class USplineComponent*, float>> Targets;
	  
};
