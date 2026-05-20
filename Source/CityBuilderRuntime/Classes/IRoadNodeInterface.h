// Copyright 2023 WorldBLD. All rights reserved.

#pragma once

#include "CoreMinimal.h"
#include "UObject/Interface.h"

#include "RoadTypes.h"
#include "ICityKitElementInterface.h"

#include "IRoadNodeInterface.generated.h"

struct FCityKitElementPoint;

DECLARE_DYNAMIC_DELEGATE_OneParam(FOnRoadNodeModified, AActor*, ModifiedActor);

//////////////////////////////////////////////////////////////////////////////////////////

// Rename to FRoadConnectionParameters
USTRUCT(BlueprintType)
struct FRoadNodeParameters
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category = "Road")
	FVector Direction {FVector::ZeroVector};

	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category = "Road")
	FVector Up {FVector::UpVector};

	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category = "Road")
	FVector SnapPoint {FVector::ZeroVector};

	// If true, SnapPoint lies on a circle centered on the other node. We should avoid placing any additional
	// points inside of this zone. 
	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category = "Road")
	bool bSnapPointIsEdgeOfDeadZone {false};

	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category = "Road")
	float WidthLeft {0.0f};
	
	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category = "Road")
	float WidthRight {0.0f};

	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category = "Road")
	float Thickness {0.0f};

};

UINTERFACE(MinimalAPI, Blueprintable)
class URoadNodeInterface : public UInterface
{
	GENERATED_BODY()
};

class CITYBUILDERRUNTIME_API IRoadNodeInterface
{
	GENERATED_BODY()

public:

	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "RoadNode")
	int32 RoadNode_Connect(AActor* TargetNode, FName SelfPoint, FName TargetPoint);

	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "RoadNode")
	void RoadNode_Disconnect(FName SelfPoint);

	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "RoadNode")
	void RoadNode_Reconnect(AActor* OldSource, AActor* Node, int32 Id, FName SelfPoint, FName NodePoint);

	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "RoadNode")
	int32 RoadNode_OnConnected(AActor* Node, FRoadNetworkConnection& Connection);

	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "RoadNode")
	void RoadNode_OnDisconnected(int32 Id);

	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "RoadNode")
	bool RoadNode_GetConnection(FName SnapPoint, FRoadNetworkConnection& OutConnection);

	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "RoadNode")
	void RoadNode_GetConnections(TArray<FRoadNetworkConnection>& OutConnections) const;

	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "RoadNode")
	void RoadNode_GetParameters(int32 Id, FRoadNodeParameters& OutParameters) const;

	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "RoadNode")
	void RoadNode_Update(bool bRebuild);

	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "RoadNode")
	void RoadNode_OnNodeModified(int32 Id, const FRoadNodeParameters& Parameters);

	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "RoadNode")
	void RoadNode_Transact();

	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, CallInEditor, Category = "RoadNode")
	void RoadNode_BindRoadNodeModifiedDelegate(const FOnRoadNodeModified& Delegate);

	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, CallInEditor, Category="RoadNode")
	class USplineComponent* RoadNode_GetPrimarySpline() const;

	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, CallInEditor, Category="RoadNode")
	class USplineComponent* RoadNode_GetControlSpline() const;
	
	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, CallInEditor, Category="RoadNode")
	void RoadNode_GetModulesAssignedToEdge(const FCityKitElementEdgeRef& EdgeRef, TArray<class ARoadModule*>& OutModules);

	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, CallInEditor, Category="RoadNode")
	void RoadNode_AssignModuleToEdge(const FCityKitElementEdgeRef& EdgeRef, const FSpawnModuleDesc& SpawnDescriptor);

	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, CallInEditor, Category="RoadNode")
	void RoadNode_RemoveModulesFromEdge(const FCityKitElementEdgeRef& EdgeRef);
};
