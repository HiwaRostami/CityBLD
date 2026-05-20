// Copyright 2023 WorldBLD. All rights reserved. 

#include "RoadNetwork.h"
#include "IRoadNodeInterface.h"
#include "CityBuilderRuntimeSettings.h"

#include "UObject/UObjectThreadContext.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Engine/Engine.h"
#include "EngineUtils.h"

#if WITH_EDITOR
#include "Editor.h"
#include "Subsystems/UnrealEditorSubsystem.h"
#include "Subsystems/EditorActorSubsystem.h"
#endif

DEFINE_LOG_CATEGORY(LogRoadNetwork);
DECLARE_CYCLE_STAT(TEXT("RoadNetwork Tick"), STAT_RoadNetwork_TickTime, STATGROUP_Game);

#define ROAD_NETWORK_DEBUG 0

bool URoadNetworkSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	// For now, only support Editor (level viewport) worlds
	return (WorldType == EWorldType::Editor);	
}

void URoadNetworkSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
#if WITH_EDITOR
	if ((GetWorld()->WorldType == EWorldType::Editor) && GEngine)
	{
		GEngine->OnLevelActorAdded().AddUObject(this, &URoadNetworkSubsystem::OnActorSpawned);
		GEngine->OnLevelActorDeleted().AddUObject(this, &URoadNetworkSubsystem::OnActorDeleted);
		GEngine->OnLevelActorListChanged().AddUObject(this, &URoadNetworkSubsystem::OnLevelActorListChanged);
		if (GEditor)
		{
			GEditor->RegisterForUndo(this);
		}		
	}
#endif
	// In some cases EndPlay is not guaranteed to be called when level is removed.
	GetWorld()->OnLevelsChanged().AddUObject(this, &URoadNetworkSubsystem::OnLevelsChanged);	

	if (UCityBuilderRuntimeSettings* Settings = GetMutableDefault<UCityBuilderRuntimeSettings>())
	{
		RoadProcessorClass = Settings->RoadProcessorClass;
	}

	if (!RoadProcessorClass.IsNull())
	{
		if (TSubclassOf<URoadNodeActorProcessor> ResolvedClass = RoadProcessorClass.LoadSynchronous())
		{
			RoadProcessor = NewObject<URoadNodeActorProcessor>(this, ResolvedClass.Get());
		}
	}
	else
	{
		UE_LOG(LogRoadNetwork, Error, TEXT("No valid class set for ActorProcessorClass. Check your INI file if it points to a valid class."))
	}

	UE_LOG(LogRoadNetwork, Verbose, TEXT("[RoadNetwork] Initialize"));
}

URoadNetworkSubsystem* URoadNetworkSubsystem::GetLevelEditorRoadNetwork()
{
	URoadNetworkSubsystem* RoadNetwork {nullptr};
#if WITH_EDITOR
	if (GEditor)
	{
		UUnrealEditorSubsystem* EditorSubsystem = GEditor->GetEditorSubsystem<UUnrealEditorSubsystem>();
		if (UWorld* EditorWorld = EditorSubsystem->GetEditorWorld())
		{
			RoadNetwork = EditorWorld->GetSubsystem<URoadNetworkSubsystem>();
		}
	}
#endif
	return RoadNetwork;
}

URoadNetworkSubsystem* URoadNetworkSubsystem::Get(UObject* WorldContextObject)
{
	URoadNetworkSubsystem* RoadNetwork {nullptr};
	if (WorldContextObject)
	{
		if (UWorld* World = WorldContextObject->GetWorld())
		{
			RoadNetwork = World->GetSubsystem<URoadNetworkSubsystem>();
		}
	}
	return RoadNetwork;
}

URoadNodeActorProcessor* URoadNetworkSubsystem::GetRoadProcessor() const
{
	return RoadProcessor;
}

TArray<AActor*> URoadNetworkSubsystem::ExpandRoadNodesToNeighbors(
	TArray<AActor*> RoadNodes, 
	bool bExpandRoadsOnly) const
{
	if (!IsValid(RoadProcessor))
	{
		return RoadNodes;
	}

	TArray<AActor*> Network;
	for (AActor* Node : RoadNodes)
	{
		if (!IsValid(Node) || !RoadProcessor->ActorIsRoadNode(Node))
		{
			continue;
		}

		FRoadNodeView View;
		RoadProcessor->GetRoadNodeViewFromActor(Node, View);

		Network.AddUnique(Node);

		for (const auto& Conn : View.Connections)
		{
			if (bExpandRoadsOnly)
			{
				// NOTE: "Roads" are things with a PrimarySpline
				if (View.PrimarySpline != nullptr)
				{
					Network.AddUnique(Conn.Node);
				}
			}
			else
			{
				Network.AddUnique(Conn.Node);
			}
		}
	}

	return Network;
}

void URoadNetworkSubsystem::GetRoadNodeViewsFromActors(
	const TArray<AActor*>& Actors, 
	TArray<FRoadNodeView>& OutViews) const
{
	OutViews.Empty();
	if (!IsValid(RoadProcessor))
	{
		UE_LOG(LogRoadNetwork, Error, TEXT("[RoadNetwork] No road processor available"));
		return;
	}

	for (AActor* Actor : Actors)
	{
		if (!IsValid(Actor) || !RoadProcessor->ActorIsRoadNode(Actor))
		{
			continue;
		}

		RoadProcessor->GetRoadNodeViewFromActor(Actor, OutViews.AddDefaulted_GetRef());
	}
}

ETickableTickType URoadNetworkSubsystem::GetTickableTickType() const
{
	return IsTemplate() ? ETickableTickType::Never : ETickableTickType::Always;
}

TStatId URoadNetworkSubsystem::GetStatId() const
{
	return GET_STATID(STAT_RoadNetwork_TickTime);
}

void URoadNetworkSubsystem::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	// Weird edge case where we shouldn't be operating on the network if we are routing postload somehow.
	if (FUObjectThreadContext::Get().IsRoutingPostLoad)
	{
		return;
	}

	if (bPendingNetworkRebuild)
	{
		bPendingNetworkRebuild = false;
		PendingActorsModified.Empty();
		RebuildNetwork();
		return;
	}

	if (PendingActorAdds.Num() > 0)
	{
		TArray<AActor*> ActorsAdded = PendingActorAdds;
		PendingActorAdds.Empty();

		for (AActor* InActor : PendingActorAdds)
		{
			if (IsValid(InActor) && IsValid(RoadProcessor) && RoadProcessor->ActorIsRoadNode(InActor))
			{
				RoadNodeGraph.Emplace(InActor);

				if (UKismetSystemLibrary::DoesImplementInterface(InActor, URoadNodeInterface::StaticClass()))
				{
					FOnRoadNodeModified Delegate;
					Delegate.BindDynamic(this, &URoadNetworkSubsystem::HandleRoadNodeModified_Delegate);
					IRoadNodeInterface::Execute_RoadNode_BindRoadNodeModifiedDelegate(InActor, Delegate);
				}

				FGraphGenData GraphGenData;
				RebuildSubgraph({ InActor }, GraphGenData);
			}
		}
	}

	if (PendingActorsModified.Num() > 0)
	{
		TArray<AActor*> ModifiedActors = PendingActorsModified;
		PendingActorsModified.Empty();
		CheckForIncrementalGraphEdits(ModifiedActors);
	}
}

void URoadNetworkSubsystem::Deinitialize()
{
	UE_LOG(LogRoadNetwork, Verbose, TEXT("[RoadNetwork] Deinitialize"));

#if WITH_EDITOR
	if ((GetWorld()->WorldType == EWorldType::Editor) && GEngine)
	{
		GEngine->OnLevelActorAdded().RemoveAll(this);
		GEngine->OnLevelActorDeleted().RemoveAll(this);
		GEngine->OnLevelActorListChanged().RemoveAll(this);
		if (GEditor)
		{
			GEditor->UnregisterForUndo(this);
		}
		
	}
#endif
	GetWorld()->OnLevelsChanged().RemoveAll(this);

	RoadNodeGraph.Empty();
	Connections.Empty();
	RoadNodesWithConnectionErrors.Empty();
	ConnectionsWithIssues.Empty();
	RoadProcessor = nullptr;

	Super::Deinitialize();
}

void URoadNetworkSubsystem::OnActorSpawned(AActor* InActor)
{
	UE_LOG(LogRoadNetwork, Verbose, TEXT("[RoadNetwork] OnActorSpawned(%s)"), *UKismetSystemLibrary::GetDisplayName(InActor));
	PendingActorAdds.AddUnique(InActor);
}

void URoadNetworkSubsystem::OnActorDeleted(AActor* InActor)
{
	if (FRoadNodeView* ViewRef = RoadNodeGraph.Find(InActor))
	{
		UE_LOG(LogRoadNetwork, Verbose, TEXT("[RoadNetwork] OnActorDeleted(%s)"), *UKismetSystemLibrary::GetDisplayName(InActor));
		RemoveNodeFromGraph(InActor);
	}
}

void URoadNetworkSubsystem::OnLevelsChanged()
{
	UE_LOG(LogRoadNetwork, Verbose, TEXT("[RoadNetwork] OnLevelsChanged()"));
	bPendingNetworkRebuild = true;

	if (ULevel* Level = GetWorld()->GetCurrentLevel())
	{
		if (Level->bIsBeingRemoved)
		{
			PendingActorAdds.Empty();
			PendingActorsModified.Empty();
		}
	}
}

#if WITH_EDITOR

void URoadNetworkSubsystem::OnLevelActorListChanged()
{
	UE_LOG(LogRoadNetwork, Verbose, TEXT("[RoadNetwork] OnLevelActorListChanged()"));
	bPendingNetworkRebuild = true;
}

void URoadNetworkSubsystem::PostUndo(bool bSuccess)
{
	UE_LOG(LogRoadNetwork, Verbose, TEXT("[RoadNetwork] PostUndo()"));
	bPendingNetworkRebuild = true;
}

void URoadNetworkSubsystem::PostRedo(bool bSuccess)
{
	UE_LOG(LogRoadNetwork, Verbose, TEXT("[RoadNetwork] PostRedo()"));
	bPendingNetworkRebuild = true;
}

#endif // WITH_EDITOR

void URoadNetworkSubsystem::RebuildNetwork()
{
	UE_LOG(LogRoadNetwork, Verbose, TEXT("[RoadNetwork] Rebuilding entire network..."));
	RoadNodeGraph.Empty();
	RoadNodesWithConnectionErrors.Empty();
	ConnectionsWithIssues.Empty();
	Connections.Empty();
	RawConnectionGroups.Empty();
	NextUniqueId = 0;

	if (!IsValid(RoadProcessor))
	{
		UE_LOG(LogRoadNetwork, Error, TEXT("[RoadNetwork] No road processor available"));
		return;
	}

	TArray<AActor*> ActorList;
	TArray<AActor*> FilteredList;
#if WITH_EDITOR
	if (GEditor)
	{
		UUnrealEditorSubsystem* EditorSubsystem = GEditor->GetEditorSubsystem<UUnrealEditorSubsystem>();
		UWorld* EditorWorld = EditorSubsystem->GetEditorWorld();
		if (!IsValid(EditorWorld))
		{
			return;
		}

		if (UEditorActorSubsystem* EditorActorSubsystem = GEditor->GetEditorSubsystem<UEditorActorSubsystem>())
		{
			ActorList = EditorActorSubsystem->GetAllLevelActors();
		}
	}
#endif
	
	TMap<UClass*, int32> NetworkStats;
	TArray<TPair<int32, AActor*>> ConnectionsToAutoFixup;

	for (AActor* Actor : ActorList)
	{
		if (RoadProcessor->ActorIsRoadNode(Actor))
		{
			NetworkStats.FindOrAdd(Actor->GetClass(), 0) += 1;
			FilteredList.Add(Actor);
		}
	}

	FGraphGenData GraphGenData;
	RebuildSubgraph(FilteredList, GraphGenData);

	// Print out some stats about the network
	for (const auto& NetStat : NetworkStats)
	{
		UE_LOG(LogRoadNetwork, Verbose, TEXT("[RoadNetwork] - %s occurred %d times"), *NetStat.Key->GetAuthoredName(), NetStat.Value);
	}
}

void URoadNetworkSubsystem::RebuildSubgraph(const TArray<AActor*>& Nodes, FGraphGenData& GraphGenData)
{
	for (AActor* Actor : Nodes)
	{
		if (!IsValid(Actor))
		{
			continue;
		}

		FRoadNodeView& View = RoadNodeGraph.FindOrAdd(Actor);

		RoadNodesWithConnectionErrors.Remove(Actor);
		RemoveNodeConnections(Actor);

		RoadProcessor->GetRoadNodeViewFromActor(Actor, View);

		// Process the connections for the Actor
		for (const FRoadNetworkConnection& Conn : View.Connections)
		{
			if (Conn.Id > 0)
			{
				// DEBUG: Track raw group sets so we can properly fix them up if there is an issue.
				if (FRoadConnectionGroup* GroupRef = RawConnectionGroups.FindByKey(Conn.Id))
				{
					GroupRef->Connections.Add(FRoadConnectorPair(Actor, Conn.Node));
				}
				else
				{
					auto& NewGroup = RawConnectionGroups.AddDefaulted_GetRef();
					NewGroup.Id = Conn.Id;
					NewGroup.Connections.AddUnique(FRoadConnectorPair(Actor, Conn.Node));
				}

				// Try and create our connection network.
				FRoadConnectorPair& ConnPair = Connections.FindOrAdd(Conn.Id);
				if (Conn.Node == nullptr)
				{
#if ROAD_NETWORK_DEBUG
					UE_LOG(LogRoadNetwork, Error, TEXT("[RoadNetwork] Connection with ID %d of %s is missing a reference to the other connected actor"), 
							Conn.Id, *UKismetSystemLibrary::GetDisplayName(Actor));
#endif
					RoadNodesWithConnectionErrors.AddUnique(Actor);
					GraphGenData.ConnectionsToAutoFixup.AddUnique({Conn.Id, Actor});
					ConnectionsWithIssues.AddUnique(Conn.Id);
				}
				else if (ConnPair.SideA == nullptr)
				{
					ConnPair.SideA = Conn.Node;
				}
				else if (ConnPair.SideB == nullptr)
				{
					ConnPair.SideB = Conn.Node;
				}
				else if ((ConnPair.SideA == Actor && ConnPair.SideB == Conn.Node) || (ConnPair.SideB == Actor && ConnPair.SideA == Conn.Node))
				{
					// Node is already connected! Ignore.
				}
				else
				{
#if ROAD_NETWORK_DEBUG
					UE_LOG(LogRoadNetwork, Error, TEXT("[RoadNetwork] Connection with ID %d of '%s' already has two nodes connected to it ('%s' and '%s') but '%s' is also connected"), 
							Conn.Id, *UKismetSystemLibrary::GetDisplayName(Actor),
							*UKismetSystemLibrary::GetDisplayName(ConnPair.SideA), 
							*UKismetSystemLibrary::GetDisplayName(ConnPair.SideB), 
							*UKismetSystemLibrary::GetDisplayName(Conn.Node));
#endif
					RoadNodesWithConnectionErrors.AddUnique(Actor);
					RoadNodesWithConnectionErrors.AddUnique(Conn.Node);
					RoadNodesWithConnectionErrors.AddUnique(ConnPair.SideA);
					RoadNodesWithConnectionErrors.AddUnique(ConnPair.SideB);
					ConnectionsWithIssues.AddUnique(Conn.Id);
				}
			}
			else
			{
#if ROAD_NETWORK_DEBUG
				UE_LOG(LogRoadNetwork, Error, TEXT("[RoadNetwork] %s has an invalid connection ID of -1"), *UKismetSystemLibrary::GetDisplayName(Actor));
#endif
				RoadNodesWithConnectionErrors.AddUnique(Actor);
			}
		}
	}

	RawConnectionGroups.Sort([](const FRoadConnectionGroup& LHS, const FRoadConnectionGroup& RHS)
	{
		return LHS.Id < RHS.Id;
	});
	ConnectionsWithIssues.Sort();

	ConnectionGroupsWithIssues.Empty();
	for (int32 ConnectionId : ConnectionsWithIssues)
	{
		if (const FRoadConnectionGroup* GroupRef = RawConnectionGroups.FindByKey(ConnectionId))
		{
			ConnectionGroupsWithIssues.Add(*GroupRef);
		}
	}
}

void URoadNetworkSubsystem::RemoveNodeConnections(AActor* Node)
{
	FRoadNodeView& View = RoadNodeGraph.FindOrAdd(Node);
	
	// Remove existing connections.
	for (const FRoadNetworkConnection& Conn : View.Connections)
	{
		// Update connection pairs
		if (FRoadConnectorPair* ExistingConn = Connections.Find(Conn.Id))
		{
			if (ExistingConn->SideA == Conn.Node)
			{
				ExistingConn->SideA = nullptr;
			}
			if (ExistingConn->SideB == Conn.Node)
			{
				ExistingConn->SideB = nullptr;
			}
			if ((ExistingConn->SideA == nullptr) && (ExistingConn->SideB == nullptr))
			{
				Connections.Remove(Conn.Id);
			}
		}

		// Update raw connections
		if (FRoadConnectionGroup* GroupRef = RawConnectionGroups.FindByKey(Conn.Id))
		{
			GroupRef->Connections.Remove(FRoadConnectorPair(Node, Conn.Node));
			if (GroupRef->Connections.Num() == 0)
			{
				RawConnectionGroups.Remove(FRoadConnectionGroup(*GroupRef));
			}
		}
	}
}

void URoadNetworkSubsystem::RemoveNodeFromGraph(AActor* Node)
{
	RemoveNodeConnections(Node);
	RoadNodesWithConnectionErrors.Remove(Node);
	RoadNodeGraph.Remove(Node);
}

void URoadNetworkSubsystem::AllocateUniqueId(int32& OutId)
{
	while (Connections.Contains(++NextUniqueId))
		;
	OutId = NextUniqueId;
}

void URoadNetworkSubsystem::HandleRoadNodeModified_Delegate(AActor* ModifiedActor)
{
	HandleRoadNodeModified(ModifiedActor);
}

void URoadNetworkSubsystem::HandleRoadNodeModified(AActor* Actor)
{
	if (!IsValid(RoadProcessor))
	{
		UE_LOG(LogRoadNetwork, Error, TEXT("[RoadNetwork] No road processor available"));
		return;
	}

	if (!RoadProcessor->ActorIsRoadNode(Actor))
	{
		return;
	}

	UE_LOG(LogRoadNetwork, Verbose, TEXT("[RoadNetwork] HandleRoadNodeModified(%s)"), *UKismetSystemLibrary::GetDisplayName(Actor));
	PendingActorsModified.AddUnique(Actor);
}

void URoadNetworkSubsystem::CheckForIncrementalGraphEdits(TArray<AActor*> ModifiedNodes)
{
	// Stash away the current graph so we can make comparisons.
	TMap<AActor*, FRoadNodeView> OldGraph = RoadNodeGraph;

	// Update the graph. RoadNodeGraph will now hold the new graph state.
	FGraphGenData GraphGenData;
	RebuildSubgraph(ModifiedNodes, GraphGenData);
}

#undef ROAD_NETWORK_DEBUG
