// Copyright  WorldBLD LLC. All rights reserved. 

#pragma once

#include "CoreMinimal.h"
#include "Components/SplineComponent.h" 
#include "NativeGameplayTags.h"
#include "GeometryScript/MeshUVFunctions.h"

#include "DynameshActor.h"
#include "IRoadNodeInterface.h"
#include "RoadModule.h"
#include "ISplineVizCustomizerInterface.h"

#include "Road.generated.h"

CITYBUILDERRUNTIME_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Tag_CityBLD_Detail_Edge_Road);
CITYBUILDERRUNTIME_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Tag_CityBLD_Detail_Point_Road);
CITYBUILDERRUNTIME_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Tag_CityBLD_Detail_Point_Road_Conn);

CITYBUILDERRUNTIME_API extern TAutoConsoleVariable<bool> CVar_CityBld_RoadSystem_DebugDraw;
CITYBUILDERRUNTIME_API extern TAutoConsoleVariable<bool> CVar_CityBld_RoadSystem_DebugDrawDev;

class USplineComponent;
class URoadControlSplineComponent;

USTRUCT(BlueprintType)
struct FRoadSplineSamplingParameters
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadonly, Category = "Road")
	int32 NumSamples {0};

	UPROPERTY(BlueprintReadonly, Category = "Road")
	float SampleLen{0.0f};
};

UCLASS(Meta=(PrioritizeCategories="Road"))
class CITYBUILDERRUNTIME_API ARoad : public ADynameshActor, public IRoadNodeInterface, public ISplineVizCustomizerInterface
{
	GENERATED_BODY()

public:

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Road")
	URoadControlSplineComponent* ControlSpline{ nullptr };

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Road")
	class UCityKitElementComponent* Element{ nullptr };

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Road")
	TArray<FRoadNetworkConnection> ConnectedNodes;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Road")
	float RoadWidthV2{ 6400.0f };

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Road")
	float Thickness {0.0f};

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Road")
	FVector MeshDensity{ FVector(3.0f, 1.0f, 1.0f) };

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Road")
	FVector MeshOffset{ FVector(0.0f, 0.0f, 5.0f) };

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Road")
	FVector2D UVScale{ FVector2D(1.0f, 1.0f) };

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Road")
	FVector2D UVOffset{ FVector2D(0.0f, 0.0f) };

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Road|Test")
	bool bStartCap {true};

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Road|Test")
	bool bEndCap {true};

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Road|Test")
	bool bFlipNormals {true};

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Road|Test")
	float SplitNormalsAngle {89.0f};
	
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Road|Test")
	bool bRoundedEnds{ false };

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Road|Test")
	bool bLockPrimarySpline{ true };

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Road|Test")
	bool bUseCopyAndOffsetSpline{ false };

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Road|Test")
	bool bAlignToLandscape{ false };

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Road|Test", meta = (EditCondition = "bAlignToLandscape", EditConditionHides))
	FVector2D TraceRate{ FVector2D(1.0f, 1.0f) };

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Road|Test", meta = (EditCondition = "bAlignToLandscape", EditConditionHides))
	bool bDebugDrawTrace {false};

	// Use a different geometry sweep algorithm that better handles self-intersections
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Road|Test")
	bool bExperimentalSmartSweep {false};

	// Use a different implementation for circular turns
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Road|Test")
	bool bExperimentalCircularTurnsV2 {true};

	// Turn Radius will scale down dynamically if points are too close to one another.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Road|Test", Meta=(EditCondition="!bExperimentalCircularTurnsV2"))
	bool bExperimentalDynamicTurnRadius {true};

	/////////////////////////////////////////////////////////////////////////////////	
	
	// The edges of roads are incorrectly assigned directions. Set this to False to get the correct assignments.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Road|Test")
	bool bFIXME_UseReversedEdgeAssignments {false};

	UPROPERTY(BlueprintReadWrite, Category = "Road") 
	float MaxConnectionDistanceV2 {3000.0f}; 
	
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Road|Test")
	FVector2D MeshClipOffset {FVector2D(0.0f, 0.0f)}; 		

	UPROPERTY(VisibleAnywhere, BlueprintReadWrite, Category = "Road")
	FName PresetName {NAME_None};

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Road", meta = (GetOptions = "GetPresetOptions"))
	FString RoadPresetOverride{ "None" };

	UFUNCTION(BlueprintImplementableEvent, Category = "Road")
	TArray<FString> GetPresetOptions() const;

	UFUNCTION(BlueprintImplementableEvent, Category = "Road")
	void OnRoadPresetChanged();	
	
	/////////////////////////////////////////////////////////////////////////////////
	// Modules

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Road")
	struct FSpawnModulesParams ModulesParams;

	void FixupModulesParams();

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Road")
	TArray<AActor*> Modules;	

	bool bUpdateModules{ true };

	/////////////////////////////////////////////////////////////////////////////////

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Road")
	TMap<int32, int32> PrimarySplineTurnSegments;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Road")
	TMap<int32, int32> PrimarySegmentsToControlPoints;
	
	UPROPERTY(BlueprintReadWrite, Category = "Road")
	float MaxCircularTurnTangentSize {10000.0f};

	UPROPERTY()
	bool bClearPointsOnSpawn {true};
	
	UPROPERTY(VisibleAnywhere, Category="Road|Debug")
	TArray<bool>bSnapPointsSet{ false, false };

	UFUNCTION(BlueprintPure, Category="Road")
	FTransform GetCorrectedTransformAtDistanceAlongPrimarySpline(float PrimarySplineDistance, ESplineCoordinateSpace::Type CoordinateSpace, float& OutBankingAngle) const;

	UFUNCTION(BlueprintPure, Category="Road")
	FTransform GetCorrectedTransformAtDistanceAlongControlSpline(float ControlSplineDistance, ESplineCoordinateSpace::Type CoordinateSpace, float& OutBankingAngle) const;

	/////////////////////////////////////////////////////////////////////////////////
	 
	ARoad(const FObjectInitializer& ObjectInitializer);	
	
	UFUNCTION(Blueprintcallable, Category = "Road")
	void RebuildMesh(bool bRebuildSpline=true);	

	UFUNCTION(BlueprintCallable, Category="Road")
	void Transact();	

	UFUNCTION(BlueprintCallable, Category = "Road")
	FRoadSplineSamplingParameters GetRoadSplineSamplingParameters() const;

	UFUNCTION(BlueprintCallable, Category = "Road")
	void UpdateRoadSplineSamplingParameters();	

	float GetSplineDistanceAtSample(int32 Index);

	int32 GetSplineSampleIndexAtDistance(float Distance);

	UFUNCTION(BlueprintPure, Category = "Road")
	USplineComponent* GetPrimarySpline() const;

	UFUNCTION(BlueprintCallable, Category = "Road")
	void TriggerModified();

	UFUNCTION(BlueprintCallable, Category = "Road|Utils")
	int32 MakeConnectionIdV2();

	UFUNCTION(BlueprintCallable, Category = "Road|Utils")
	void TryMigrateData();

	UFUNCTION(BlueprintCallable, Category = "Road")
	void AppendRoad(const ARoad* Road, bool bEnd = true, bool bReverseControlData = false);

	UFUNCTION(BlueprintCallable, Category = "Road")
	bool CanConnectToNode(AActor* Node, int SourcePoint, int DestinationPoint);
	
	UFUNCTION(BlueprintCallable, Category = "Road|Test")
	int32 GetLaneAtLocation(FVector Location);	

	//UFUNCTION()
	void OnControlSplineMetaDataChanged(struct FRoadControlSplinePointData& PointData, struct FPropertyChangedEvent& PropertyChangedEvent);

	UFUNCTION(BlueprintCallable, Category = "Road")
	void AddSplinePointToRoad(int32 Index, FVector Location, ESplinePointType::Type PointType = ESplinePointType::Linear, bool bUpdate = false);

	// Spawns the modules on this road. 
	UFUNCTION(BlueprintCallable, Category = "Road", Meta=(AutoCreateRefTerm="Sides"))
	void SpawnModules(bool bDestroyFirst = true);

	UFUNCTION(BlueprintCallable, Category = "Road")
	void UpdateModules();

	UFUNCTION(BlueprintCallable, Category = "Road")
	void DestroyModules();

	UFUNCTION(BlueprintCallable, Category = "Road")
	FTransform GetEndTransform(bool bEnd, bool bAlwaysOut=true) const;

	UFUNCTION(BlueprintCallable, Category = "Road")
	bool IsEndConnected(bool bEnd);

	UFUNCTION(BlueprintCallable, Category = "Road")
	bool IsCircularTurn(float Ik, int& TurnPointIndex);

	UFUNCTION(BlueprintImplementableEvent, Category = "Road")
	void OnMoveFinished();

	UFUNCTION(BlueprintImplementableEvent, Category = "Road")
	void OnBeingMoved();

	UFUNCTION(Blueprintcallable, CallinEditor, Category = "Road")
	void GetRoadAndModulesWidth(float& RoadWidth, float& LeftModule, float& RightModule) const;

	UFUNCTION(Blueprintcallable, CallinEditor, Category = "Road")
	float GetFullRoadWidth() const;

	UFUNCTION(Blueprintcallable, Category = "Road")
	void UpdateSnapPoints();
	
	const FCityKitElementPoint& GetSnapPoint(bool RoadEnd);
	
	void SetMeshClipOffset(FVector Location, bool bIsEdgeOfDeadZone, bool RoadEnd);
	void FlushSnapPointStates();
	void CleanupSplineMetaData();
	void ClearSnapPoint(const FName& PointName);
	void SetSnapPointOnRoad(FVector SourceWorldLocation, FVector TargetWorldLocation, FVector TargetWorldDirection, bool bIsEdgeOfDeadZone, bool bAtEnd);		
	void RemoveSnapPoint(bool RoadEnd);
	void FindDirectionsToNeibghourPoints(const USplineComponent& Spline, int32 index, FVector& VIn, FVector& VOut, bool bNormalize = true);

	UFUNCTION(BlueprintCallable, Category="Road")
	float MeasureLengthAlongDirection(FVector Direction, bool bReversed, float MaxAllowedDeflection, FVector& OutStart, FVector& OutEnd);
	
	UFUNCTION(BlueprintCallable, CallinEditor, Category="Road")
	void DebugDrawConnectionDirections();

	UFUNCTION(BlueprintCallable, CallInEditor, Category = "Road")
	void DebugFullRebuild();

	////////////////////////////////////////////////////////////////////////////////
	// RoadNodeInterface

	virtual int32 RoadNode_Connect_Implementation(AActor* TargetNode, FName SelfPoint, FName TargetPoint);
	virtual void RoadNode_Disconnect_Implementation(FName SelfPoint);	
	virtual void RoadNode_Reconnect_Implementation(AActor* OldSource, AActor* TargetNode, int32 Id, FName SelfPoint, FName NodePoint);
	virtual int32 RoadNode_OnConnected_Implementation(AActor* Node, FRoadNetworkConnection& Connection);
	virtual void RoadNode_OnDisconnected_Implementation(int32 Id);
	virtual bool RoadNode_GetConnection_Implementation(FName SnapPoint, FRoadNetworkConnection& OutConnection);
	virtual void RoadNode_GetConnections_Implementation(TArray<FRoadNetworkConnection>& OutConnections) const;
	virtual void RoadNode_GetParameters_Implementation(int32 Id, FRoadNodeParameters& OutParameters) const;
	virtual void RoadNode_OnNodeModified_Implementation(int32 Id, const FRoadNodeParameters& Parameters);
	virtual void RoadNode_Transact_Implementation();
	virtual void RoadNode_BindRoadNodeModifiedDelegate_Implementation(const FOnRoadNodeModified& Delegate);
	virtual void RoadNode_GetModulesAssignedToEdge_Implementation(const FCityKitElementEdgeRef& EdgeRef, TArray<ARoadModule*>& OutModules);
	virtual void RoadNode_AssignModuleToEdge_Implementation(const FCityKitElementEdgeRef& EdgeRef, const FSpawnModuleDesc& SpawnDescriptor);
	virtual void RoadNode_RemoveModulesFromEdge_Implementation(const FCityKitElementEdgeRef& EdgeRef);

	// RoadNodeInterface
	////////////////////////////////////////////////////////////////////////////////

#if WITH_EDITOR
	virtual bool Modify(bool bAlwaysMarkDirty = true) override;
	virtual void PostEditMove(bool bFinished) override;
	virtual void PostEditChangeChainProperty(FPropertyChangedChainEvent& PropertyChangedEvent) override;
	virtual void PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent) override;
#endif

protected:
	
	virtual void Destroyed() override;
	virtual void PostInitProperties() override;
	virtual void PostActorCreated() override;
	
	// Actually performs data migration. If anything changed, return true.
	UFUNCTION(BlueprintImplementableEvent, Category="Road|Utils")
	bool PerformDataMigration();

	bool bDataMigrated {false};

	virtual void PostRegisterAllComponents() override;
	virtual void PostInitializeComponents() override;

	virtual void OnTotalRebuild_Implementation() override;
	
	virtual FSplineVizCustomizations SplineViz_GetCustomizations_Implementation(const class UActorComponent* Component) const override;

private:

	UPROPERTY(Transient)
	USplineComponent* CachedSpline {nullptr};		

	TArray<FOnRoadNodeModified> ModifiedListeners;
	FRoadSplineSamplingParameters RoadSplineSamplingParameters;
	TArray<FHitResult> Hits;	
	 
	void RebuildPrimarySpline(USplineComponent* Spline, float OffsetRadius = 0.0f);
	void CutoffIntersectingTangents(USplineComponent* Spline);

	void RebuildMeshFromSpline();
	UDynamicMesh* MakeCircleMesh(FVector2D Range, float Radius, FVector2D Density, const FTransform& Transform, const FVector& MeshOffset, float UVVPos, struct FCityKitElementEdge* EdgeRef);

	FVector GetLaneOffsetVector(int32 LaneIndex);

};
