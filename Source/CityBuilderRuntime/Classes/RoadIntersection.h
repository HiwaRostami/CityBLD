// Copyright 2023 CityUtilsSoft. All rights reserved. 

#pragma once

#include "CoreMinimal.h"
#include "DynameshActor.h"
#include "IRoadNodeInterface.h"
#include "RoadModule.h"
#include "RoadIntersection.generated.h"

struct FSplinePoint;
class ARoad;

USTRUCT(BlueprintType)
struct FIntersectionConnection
{
    GENERATED_BODY()
    
    UPROPERTY(VisibleAnywhere, BlueprintReadWrite, Category = "Road")
    int32 Id {0};

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Road") 
    AActor* Road {nullptr};
    
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Road")
    FVector Direction {FVector::ZeroVector};

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Road")
    FVector Up {FVector::UpVector};

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Road")
    float Width {0.0f};
        
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Road")
    FVector IntersectionPoint {FVector::ZeroVector};
    
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Road")
    FVector SnapPoint {FVector::ZeroVector};
    
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Road")
    FVector CirclePoint {FVector::ZeroVector};

    // The radius of the inscribed circle used to figure out where to place snap points.
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Road")
    float TurnRadius {1000.0f};

    // Controls how "circular" the meshes between connected pieces are. 0 = linear, 1 = circular.
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Road")
    float TurnTangentMultiplier {1.0f};

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Road")
    float TurnMeshDensity {0.25f};
      
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Road");
    TArray<FVector> CurvePoints;
    
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Road")
    bool bPointsSet {false};

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Road")
    bool bValid {false};

    int32 Index {0};

    bool operator==(const FIntersectionConnection& Connection) const
    {
        return Id == Connection.Id;
    }
    bool operator==(int32 ConnectionId) const
    {
        return Id == ConnectionId;
    }

};


UCLASS(Meta=(PrioritizeCategories="Road"))
class CITYBUILDERRUNTIME_API ARoadIntersection : public ADynameshActor, public IRoadNodeInterface
{
    GENERATED_BODY()

public:

    ARoadIntersection(const FObjectInitializer& ObjectInitializer);

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Road")
	class UCityKitElementComponent* Element {nullptr};    

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Road")
    FVector MeshOffset { FVector(0, 0, 5)};

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Road")
    float Thickness {0.0f};

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Road")
    float MinConnectionsAngle {15.0f};

    //////////////////////////////////////////////////////////////////////

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Road|UV")
    FVector UVOffset;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Road|UV")
    FRotator UVRotation;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Road|UV")
    FVector2D UVScale { FVector2D(1.0, 1.0) };

    //////////////////////////////////////////////////////////////////////

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Road|Test")
    TArray<FRoadNetworkConnection> ConnectedNodes;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Road|Test")
    TArray<FIntersectionConnection> Connections;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Road|Test")
    TArray<AActor*> Modules;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Road|Test")
    struct FSpawnModulesParams ModulesParams;

    void FixupModulesParams();

    //////////////////////////////////////////////////////////////////////


    UPROPERTY(BlueprintReadWrite, Category = "Road|Test")
    float MaxConnectionDistance{ 3000.0f };

    UPROPERTY(BlueprintReadOnly, Category = "Road|Test")
    bool bLockIntersectionMesh {true};

    UPROPERTY(BlueprintReadOnly, Category = "Road|Test")
    bool bAlignToLandscape {false};

    UPROPERTY(BlueprintReadWrite, Category = "Road|Test")
    bool bExperimentalDynamicSnapLimits {true};

    UPROPERTY(BlueprintReadWrite, Category = "Road|Test")
    bool bExperimentalSlopedIntersections {false};

private:

    UPROPERTY()
    FVector LastActorLocation;

    TArray<FOnRoadNodeModified> ModifiedListeners;
    

    /////////////////////////////////////////////////////////////////////////////////////

public:
    
    UFUNCTION(BlueprintCallable, Category = "Road")
    void UpdateConnectionsFromNodes(bool bRebuild = true);

    UFUNCTION(BlueprintCallable, Category = "Road")
    void Rebuild();        

    UFUNCTION(BlueprintCallable, Category = "Road")
    void FindIntersectionPoints();

    UFUNCTION(Blueprintcallable, Category = "Road")
    void RebuildMesh();

    UFUNCTION(Blueprintcallable, Category = "Road")
    bool SetNetworkConnection(AActor* Road, FName SnapPointId, FName OtherSnapPointId, FRoadNetworkConnection& OutConnection, int32 Id = -1);

    UFUNCTION(Blueprintcallable, Category = "Road")
    int32 UpdateConnectionFromNode(int32 Id, const FRoadNodeParameters& Parameters);
    
    UFUNCTION(BlueprintCallable, Category="Road")
    void Clear(); 

    UFUNCTION(BlueprintCallable, Category="Road") 
    void Transact();

    UFUNCTION(BlueprintCallable, Category = "Road")
    void GetCurveSpline(int32 IntersectionIndex, USplineComponent* Spline);

    UFUNCTION(BlueprintCallable, Category = "Road|Utils")
    bool FindClosestConnections(float Angle, FIntersectionConnection& Connection1, FIntersectionConnection& Connection2);
    
    UFUNCTION(BlueprintCallable, CallInEditor, Category = "Road")
	void DebugFullRebuild();

    // Sort Connections by angle to world X (clockwise)
    UFUNCTION(BlueprintCallable, Category = "Road")
    void SortConnections();    

    UFUNCTION(BlueprintCallable, Category = "Road")
    void ValidateConnections();

    UFUNCTION(BlueprintCallable, Category = "Road")
    void SetDebugConnections();

    //////////////////////////////////////////////////////////////////////

    // Modules

    UFUNCTION(BlueprintCallable, Category = "Road")
    void SpawnModules(bool bDestroy = true);

    UFUNCTION(BlueprintCallable, Category = "Road")
    void UpdateModules();

    UFUNCTION(BlueprintCallable, Category = "Road")
    void UpdateModule(ARoadModule* Module);

    UFUNCTION(BlueprintCallable, Category = "Road")
    void UpdateModulesAtConnection(const FIntersectionConnection& Connection);

    UFUNCTION(BlueprintCallable, Category = "Road")
    void DestroyModules();

    //////////////////////////////////////////////////////////////////////

    UFUNCTION(BlueprintCallable, CallInEditor, Category = "Road")
    void DrawIntersectionPoints();

private:

    UFUNCTION(BlueprintCallable, meta = (DisplayName = "(Runtime Safe) Filter by Actor Label", DeterminesOutputType = "TargetArray"), Category = "Road")
    TArray<class AActor*> FilterByActorLabel(const TArray<class AActor*>& TargetArray, const FString& NameSubString);

    UFUNCTION(BlueprintCallable, Category = "Road")
    void TriggerModified();

    UFUNCTION(BlueprintCallable, Category = "Road|Utils")
    int32 MakeConnectionIdV2();
    
protected:

#if WITH_EDITOR
    virtual void PostEditMove(bool bFinished) override;
    virtual void PostEditChangeChainProperty(FPropertyChangedChainEvent& PropertyChangedEvent) override;
    virtual void PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent) override;
#endif

    void OnActorMoved(bool bFinished);

    virtual void PostRegisterAllComponents() override;
    virtual void Destroyed() override;

    virtual void OnTotalRebuild_Implementation() override;
     
public:

    bool FindPadPoint(int32 ConnectionIndex, FVector& Point);

    ////////////////////////////////////////////////////////////////////////////////
    // RoadNodeInterface
    
    virtual int32 RoadNode_Connect_Implementation(AActor* TargetNode, FName SelfPoint, FName TargetPoint);
    //virtual void RoadNode_Disconnect_Implementation(FName SelfPoint);
    virtual int32 RoadNode_OnConnected_Implementation(AActor* Node, FRoadNetworkConnection& InConnection);
    virtual void RoadNode_OnDisconnected_Implementation(int32 Id);    
    virtual void RoadNode_GetConnections_Implementation(TArray<FRoadNetworkConnection>& OutConnections) const;
    virtual void RoadNode_GetParameters_Implementation(int32 Id, FRoadNodeParameters& OutParameters) const;    
    virtual void RoadNode_Update_Implementation(bool bRebuild);
    virtual void RoadNode_OnNodeModified_Implementation(int32 Id, const FRoadNodeParameters& Parameters);
    virtual void RoadNode_Transact_Implementation();
    virtual void RoadNode_BindRoadNodeModifiedDelegate_Implementation(const FOnRoadNodeModified& Delegate);
    virtual void RoadNode_GetModulesAssignedToEdge_Implementation(const FCityKitElementEdgeRef& EdgeRef, TArray<ARoadModule*>& OutModules);
	virtual void RoadNode_AssignModuleToEdge_Implementation(const FCityKitElementEdgeRef& EdgeRef, const FSpawnModuleDesc& SpawnDescriptor);
    virtual void RoadNode_RemoveModulesFromEdge_Implementation(const FCityKitElementEdgeRef& EdgeRef);

    // RoadNodeInterface
    ////////////////////////////////////////////////////////////////////////////////

private:

    void UpdateConnectedNodes(bool bFinished = true);    
    void CorrectDirection(FVector& Direction, float MinAngle);
    void CorrectDirection(FVector& Direction, const FIntersectionConnection& ConnL, const FIntersectionConnection& ConnR, float MinAngle);


};
