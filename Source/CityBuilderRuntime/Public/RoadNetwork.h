// Copyright 2023 WorldBLD. All rights reserved. 

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"

#include "RoadTypes.h"
#include "CityKitElementUtils.h"

#include "RoadNetwork.generated.h"

DECLARE_LOG_CATEGORY_EXTERN(LogRoadNetwork, Log, All);

///////////////////////////////////////////////////////////////////////////////////////////////////

UCLASS(Abstract, BlueprintType, Blueprintable)
class CITYBUILDERRUNTIME_API URoadNodeActorProcessor : public UObject
{
	GENERATED_BODY()
public:
	UFUNCTION(BlueprintNativeEvent, BlueprintPure, Category = "Road Network")
	bool ActorIsRoadNode(AActor* Actor) const;

	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Road Network")
	void GetRoadNodeViewFromActor(AActor* Actor, FRoadNodeView& OutView) const;

	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Road Network")
	AActor* AllocateBlockShape() const;

	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Road Network")
	void FixupConnection(AActor* ActorWithProblemConnection, int32 ConnectionId, AActor* ActorToAssign);

protected:
	virtual bool ActorIsRoadNode_Implementation(AActor* Actor) const { return false; }
	virtual void GetRoadNodeViewFromActor_Implementation(AActor* Actor, FRoadNodeView& OutView) const { }
	virtual AActor* AllocateBlockShape_Implementation() const { return nullptr; }
	virtual void FixupConnection_Implementation(AActor* ActorWithProblemConnection, int32 ConnectionId, AActor* ActorToAssign) { }
};

///////////////////////////////////////////////////////////////////////////////////////////////////

// Raw list of connections, even if some are invalid.
USTRUCT(BlueprintType)
struct FRoadConnectionGroup
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category = "Road")
	int32 Id {0};

	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category = "Road")
	TArray<FRoadConnectorPair> Connections;

	FRoadConnectionGroup() {}

	friend inline bool operator==(const FRoadConnectionGroup& LHS, int32 Key)
	{
		return LHS.Id == Key;
	}

	friend inline bool operator==(const FRoadConnectionGroup& LHS, const FRoadConnectionGroup& RHS)
	{
		return LHS.Id == RHS.Id;
	}
};

///////////////////////////////////////////////////////////////////////////////////////////////////

UCLASS(Blueprintable, BlueprintType)
class CITYBUILDERRUNTIME_API URoadNetworkSubsystem : public UTickableWorldSubsystem, public FCityBuildCommonUndoClient
{
	GENERATED_BODY()
public:

	///////////////////////////////////////////////////////////////////////////////////////////////

	UFUNCTION(BlueprintPure, CallInEditor, Category = "Road Network")
	static URoadNetworkSubsystem* GetLevelEditorRoadNetwork();

	UFUNCTION(BlueprintPure, CallInEditor, Category = "Road Network")
	static URoadNetworkSubsystem* Get(UObject* WorldContextObject);

	UFUNCTION(BlueprintPure, Category = "Road Network")
	URoadNodeActorProcessor* GetRoadProcessor() const;

	UFUNCTION(BlueprintCallable, Category = "Road Network")
	TArray<AActor*> ExpandRoadNodesToNeighbors(TArray<AActor*> RoadNodes, bool bExpandRoadsOnly) const;

	UFUNCTION(BlueprintCallable, Category = "Road Network")
	void GetRoadNodeViewsFromActors(const TArray<AActor*>& Actors, TArray<FRoadNodeView>& OutViews) const;

	///////////////////////////////////////////////////////////////////////////////////////////////

	// Allocates a positive, non-zero ID guaranteed to be unique for the current road network in the world.
	UFUNCTION(BlueprintCallable, Category = "Road Network|Graph Runtime")
	void AllocateUniqueId(int32& OutId);

	UFUNCTION(BlueprintCallable, Category = "Road Network|Graph Runtime")
	void HandleRoadNodeModified(AActor* Actor);

	///////////////////////////////////////////////////////////////////////////////////////////////

protected:

	// The class which can process incoming actors and generate road node views of them.
	UPROPERTY(EditDefaultsOnly, meta=(CallableWithoutWorldContext), Category = "Road Network")
	TSoftClassPtr<URoadNodeActorProcessor> RoadProcessorClass;

public:
	// > USubsystem
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;
	// < USubsystem

	// > FTickableGameObject
	virtual ETickableTickType GetTickableTickType() const override;
	virtual bool IsTickableInEditor() const override {return true;}
	virtual TStatId GetStatId() const override;
	virtual void Tick(float DeltaTime) override;
	// < FTickableGameObject
	
	void OnActorSpawned(AActor* InActor);
	void OnActorDeleted(AActor* InActor);
	void OnLevelsChanged();

#if WITH_EDITOR
	void OnLevelActorListChanged();

	// > FEditorUndoClient
	virtual void PostUndo(bool bSuccess) override;
	virtual void PostRedo(bool bSuccess) override;
	// < FEditorUndoClient
#endif

protected:
	// > UWorldSubsystem
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;
	// < UWorldSubsystem

protected:
	UPROPERTY(Transient)
	URoadNodeActorProcessor* RoadProcessor {nullptr};

	UPROPERTY(Transient)
	TMap<AActor*, FRoadNodeView> RoadNodeGraph;

	UPROPERTY(Transient)
	TMap<int32, FRoadConnectorPair> Connections;

	UPROPERTY(VisibleAnywhere, Transient, Category="Connectivity")
	TArray<FRoadConnectionGroup> RawConnectionGroups;

	UPROPERTY(VisibleAnywhere, Transient, Category="Issues")
	TArray<int32> ConnectionsWithIssues;

	UPROPERTY(VisibleAnywhere, Transient, Category="Issues")
	TArray<FRoadConnectionGroup> ConnectionGroupsWithIssues;

	UPROPERTY(VisibleAnywhere, Transient, Category="Issues")
	TArray<AActor*> RoadNodesWithConnectionErrors;

	UPROPERTY(VisibleAnywhere, Category="Connectivity")
	int32 NextUniqueId {0};
	
	// Force-rebuilds the entire network representation.
	UFUNCTION(CallInEditor, Category="Actions")
	void RebuildNetwork();

private:

	UFUNCTION()
	void HandleRoadNodeModified_Delegate(AActor* ModifiedActor);

	struct FGraphGenData
	{
		TArray<TPair<int32, AActor*>> ConnectionsToAutoFixup;
	};
	
	void RebuildSubgraph(const TArray<AActor*>& Nodes, FGraphGenData& GraphGenData);
	void RemoveNodeConnections(AActor* Node);
	void RemoveNodeFromGraph(AActor* Node);
	void CheckForIncrementalGraphEdits(TArray<AActor*> ModifiedNodes);

	UPROPERTY(Transient)
	TArray<AActor*> PendingActorAdds;

	bool bPendingNetworkRebuild {false};

	UPROPERTY(Transient)
	TArray<AActor*> PendingActorsModified;
};

///////////////////////////////////////////////////////////////////////////////////////////////////
