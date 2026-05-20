// Copyright 2023 WorldBLD. All rights reserved. 

#pragma once

#include "CoreMinimal.h"
#include "Templates/SubclassOf.h" // For TSubclassOf
#include "UObject/Class.h" // For UClass
#include "GameFramework/Actor.h" // If RoadModule inherits from AActor
#include "UObject/SoftObjectPtr.h"


class AActor;
class USplineComponent;
class ARoadModule;



#include "RoadTypes.generated.h"


///////////////////////////////////////////////////////////////////////////////////////////////////

UENUM(BlueprintType)
enum class ERoadModulePosition : uint8
{
	Left = 0,
	Right = 1,
	Center = 2,
};

USTRUCT(BlueprintType, Blueprintable)
struct CITYBUILDERRUNTIME_API FSpawnModuleDesc
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Roads")
	TSubclassOf<class ARoadModule> ModuleClass;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Roads")
	TArray<FName> SpecificEdgeIds;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Roads")
	TArray<FName> RemovedEdgeIds;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Roads")
	ERoadModulePosition Position {ERoadModulePosition::Left};

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Roads")
	TArray<TSoftObjectPtr<ARoadModule>> SpawnedModules;
};

USTRUCT(BlueprintType)
struct FRoadNetworkConnection
{
	GENERATED_BODY()

	// The unique ID of this connection in the network
	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category = "Road") 
	int32 Id {0};

	// My spline point index that forms the connection.
	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category = "Road") 
	FName Point {NAME_None};

	// The spline point index from Node's perspective that forms the connection.
	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category = "Road")
	FName NodePoint {NAME_None};

	// The other Node we are connected to.
	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category = "Road") 
	AActor* Node {nullptr};

	bool operator==(const FRoadNetworkConnection& Connection) const
	{
		return Id == Connection.Id;
	}
	bool operator==(FName SnapPoint) const
	{
		return SnapPoint == Point;
	}
	bool operator==(int32 OtherId) const
	{
		return Id == OtherId;
	}
};

USTRUCT(BlueprintType)
struct FRoadConnectorPair
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category = "Road")
	AActor* SideA {nullptr};

	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category = "Road")
	AActor* SideB {nullptr};

	FRoadConnectorPair() {}
	FRoadConnectorPair(AActor* InSideA, AActor* InSideB) : SideA(InSideA), SideB(InSideB) {}

	friend bool operator==(const FRoadConnectorPair& LHS, const FRoadConnectorPair& RHS)
	{
		return (LHS.SideA == RHS.SideA) && (LHS.SideB == RHS.SideB);
	}
};

USTRUCT(BlueprintType)
struct FSidewalkActorView
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category = "Road")
	AActor* Actor {nullptr};

	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category = "Road")
	AActor* ParentRoadNode {nullptr};

	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category = "Road")
	float Width {0.0f};

	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category = "Road")
	bool bIsCorner {false};
};

USTRUCT(BlueprintType)
struct FRoadNodeView
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category = "Road")
	AActor* Actor {nullptr};

	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category = "Road")
	USplineComponent* PrimarySpline {nullptr};

	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category = "Road")
	TArray<FSidewalkActorView> Sidewalks;

	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category = "Road")
	TArray<FRoadNetworkConnection> Connections;

	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category = "Road")
	float Width {0.0f};
};

USTRUCT(BlueprintType)
struct FClosedRoadLoop
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category = "Road")
	TArray<FRoadNodeView> Nodes;
};

///////////////////////////////////////////////////////////////////////////////////////////////////
