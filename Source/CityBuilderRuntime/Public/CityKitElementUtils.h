// Copyright 2023 WorldBLD. All rights reserved. 

#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "Subsystems/WorldSubsystem.h"
#include "Curves/CurveFloat.h"
#include "GameplayTagContainer.h"
#include "NativeGameplayTags.h"
#include "Components/SplineComponent.h"

#if WITH_EDITOR
# include "EditorUndoClient.h"
#endif

#include "CityKitElementUtils.generated.h"

///////////////////////////////////////////////////////////////////////////////////////////////////

DECLARE_LOG_CATEGORY_EXTERN(LogCityKitTiming, Log, All);

CITYBUILDERRUNTIME_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Tag_CityBLD_Detail_Edge); // an edge-specific detail
CITYBUILDERRUNTIME_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Tag_CityBLD_Detail_Edge_Centerline); // this edge is a centerline
CITYBUILDERRUNTIME_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Tag_CityBLD_Detail_Edge_Border); // this edge is a border
CITYBUILDERRUNTIME_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Tag_CityBLD_Detail_Edge_Border_Left); // this edge is a border
CITYBUILDERRUNTIME_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Tag_CityBLD_Detail_Edge_Border_Right); // this edge is a border
CITYBUILDERRUNTIME_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Tag_CityBLD_Detail_Point); // a point-specific detail
CITYBUILDERRUNTIME_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Tag_CityBLD_Detail_Enter); // this element represents an entrance (things flow in)
CITYBUILDERRUNTIME_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Tag_CityBLD_Detail_Exit); // this element represents an exit (things flow out)
CITYBUILDERRUNTIME_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Tag_CityBLD_Detail_Junction); // multiple things can connect at this element

static inline FGameplayTagContainer operator|(const FGameplayTag& LHS, const FGameplayTag& RHS)
{
	FGameplayTagContainer Tags(LHS);
	Tags.AddTag(RHS);
	return Tags;
}

static inline FGameplayTagContainer operator|(const FGameplayTagContainer& LHS, const FGameplayTag& RHS)
{
	FGameplayTagContainer Tags(LHS);
	Tags.AddTag(RHS);
	return Tags;
}

static inline FGameplayTagContainer operator|(const FGameplayTag& LHS, const FGameplayTagContainer& RHS)
{
	FGameplayTagContainer Tags(RHS);
	Tags.AddTag(LHS);
	return Tags;
}

static inline FGameplayTagContainer operator|(const FGameplayTagContainer& LHS, const FGameplayTagContainer& RHS)
{
	FGameplayTagContainer Tags(LHS);
	Tags.AppendTags(RHS);
	return Tags;
}

///////////////////////////////////////////////////////////////////////////////////////////////////

// NOTE: Use this to handle the case where we might be built outside of the editor.
#if WITH_EDITOR
class FCityBuildCommonUndoClient : public FEditorUndoClient { };
#else
class FCityBuildCommonUndoClient { };
#endif

USTRUCT()
struct FElementTimingEntry
{
	GENERATED_BODY()

	FString Context;
	UPROPERTY()
	UObject* ContextObject {nullptr};
	double CapturedTime {-1.0f};
	double CapturedDuration {-1.0f};
};

///////////////////////////////////////////////////////////////////////////////////////////////////

UCLASS(Blueprintable, BlueprintType)
class CITYBUILDERRUNTIME_API UCityKitElementSubsystem : public UTickableWorldSubsystem, public FCityBuildCommonUndoClient
{
	GENERATED_BODY()
public:

	///////////////////////////////////////////////////////////////////////////////////////////////

	UFUNCTION(BlueprintPure, CallInEditor, Category = "CityBLD")
	static UCityKitElementSubsystem* GetActiveCityKitElementSubsystem();

	UFUNCTION(BlueprintPure, CallInEditor, Category = "CityBLD", Meta=(DisplayName="Get City Kit Element Subsystem"))
	static UCityKitElementSubsystem* Get(UObject* WorldContextObject);

	///////////////////////////////////////////////////////////////////////////////////////////////

	UFUNCTION(BlueprintCallable, CallInEditor, Category = "CityBLD|Utils")
	void GetAllToolIgnorableActors(UPARAM(ref) TArray<AActor*>& Array);

	void CheckAddIgnorableActor(AActor* Actor);
	void CheckRemoveIgnorableActor(AActor* Actor);

	///////////////////////////////////////////////////////////////////////////////////////////////

	UFUNCTION(BlueprintCallable, CallInEditor, Category = "CityBLD|Utils")
	static void BeginTimingBlock(const FString& Context, UObject* ContextObject);

	UFUNCTION(BlueprintCallable, CallInEditor, Category = "CityBLD|Utils")
	static void ContinueTimingBlock(const FString& NewContext, UObject* ContextObject);

	UFUNCTION(BlueprintCallable, CallInEditor, Category = "CityBLD|Utils")
	static void EndTimingBlock();

	UFUNCTION(BlueprintCallable, CallInEditor, Category = "CityBLD|Utils")
	static void BeginSlowTask(FText TaskTitle, int32 UnitsOfWork);

	UFUNCTION(BlueprintCallable, CallInEditor, Category = "CityBLD|Utils")
	static void UpdateSlowTask(int32 WorkCompleted);

	UFUNCTION(BlueprintPure, CallInEditor, Category = "CityBLD|Utils")
	static bool UserRequestedCancelSlowTask();

	UFUNCTION(BlueprintCallable, CallInEditor, Category = "CityBLD|Utils")
	static void EndSlowTask();

	///////////////////////////////////////////////////////////////////////////////////////////////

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
	
	UPROPERTY(Transient)
	TArray<FElementTimingEntry> TimingStack;

	UPROPERTY(Transient)
	TArray<TWeakObjectPtr<AActor>> ToolIgnoredActors;

	bool bPendingFullRebuild {true};
	void RebuildActorLists();

	TArray<TSubclassOf<AActor>> TraceIgnoreList;

	static TSharedPtr<struct FSlowTask> ActiveSlowTask;
};

///////////////////////////////////////////////////////////////////////////////////////////////////

USTRUCT(BlueprintType)
struct FEdgeRefSet
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category="Edges")
	TArray<FCityKitElementEdgeRef> Refs;
};

USTRUCT(BlueprintType)
struct FElementFilterSpec
{
	GENERATED_BODY()

	// The element must have all of these tags or it will be filtered.
	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category="Parameters", Meta=(Categories="CityBLD.Detail"))
	FGameplayTagContainer RequiredTags;

	// The element must have at least one of these tags.
	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category="Parameters", Meta=(Categories="CityBLD.Detail"))
	FGameplayTagContainer RequestedTags;

	// If the element has this tag, it is completely ignored.
	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category="Parameters", Meta=(Categories="CityBLD.Detail"))
	FGameplayTagContainer IgnoredTags;

	bool ConditionsMet(const FGameplayTagContainer& Tags) const;
};

USTRUCT(BlueprintType)
struct FAutoExpandEdgeLoopParams
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category="Parameters")
	float SphereTraceRadius {100.0f};

	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category="Parameters")
	FElementFilterSpec EdgeFilter;
};

///////////////////////////////////////////////////////////////////////////////////////////////////

UCLASS()
class CITYBUILDERRUNTIME_API UCityKitElementUtils : public UBlueprintFunctionLibrary
{
    GENERATED_BODY()
public:

	///////////////////////////////////////////////////////////////////////////////////////////////
	
	// Call within CityKitElement_Children() to expand your known child array out fully.
	UFUNCTION(BlueprintCallable, Category="CityBuilder|Utils")
	static TArray<AActor*> CityKitElement_GetSubChildrenHelper(TArray<AActor*> ChildrenToExpand);

	// Returns an array containing Element and all of its children (assuming it is a CityKitElement).
	UFUNCTION(BlueprintCallable, Category="CityBuilder|Utils")
	static TArray<AActor*> TryGetExpandedCityKitElementChildren(AActor* Element);

	UFUNCTION(BlueprintCallable, Category="CityBuilder|Utils")
	static FCityKitElementProperties TryGetCityKitElementProperties(AActor* Element);

	UFUNCTION(BlueprintCallable, Category="CityBuilder|Utils")
	static UObject* FindCityKitElementImplementor(UObject* Source);

	// Tries to call Demolish() and then SafeDeleteActor()
	UFUNCTION(BlueprintCallable, Category="CityBuilder|Utils")
	static void CityKitElement_DemolishAndDestroy(AActor* Actor);

	UFUNCTION(BlueprintCallable, Category="CityBuilder|Utils")
	static void CityKitElement_DemolishChildren(AActor* Actor);

	// Calls "UpdateRebuild()" followed by trying to re-run the construction script of this actor and its children.
	UFUNCTION(BlueprintCallable, Category="CityBuilder|Utils")
	static void CityKitElement_UpdateRebuild_Helper(AActor* Actor, bool bRerunConstructionScript = false);

	// Grabs the Edges for this element, if any. If Filter is non-empty, then all edges must contain all of the tags in Filter.
	UFUNCTION(BlueprintCallable, Category="CityBuilder|Utils")
	static void CityKitElement_GetEdges(AActor* Actor, FElementFilterSpec Filter, TArray<FCityKitElementEdge>& OutEdges);

	// Grabs the Edges for this element, if any. If Filter is non-empty, then all points must contain all of the tags in Filter.
	UFUNCTION(BlueprintCallable, Category="CityBuilder|Utils")
	static void CityKitElement_GetPoints(AActor* Actor, FElementFilterSpec Filter, TArray<FCityKitElementPoint>& OutPoints);

	UFUNCTION(BlueprintPure, Category="CityBuilder|Utils")
	static void CreateElementPointTransformFromSplinePoint(class USplineComponent* Spline, int32 SplinePoint, 
			ESplineCoordinateSpace::Type CoordinateSpace, FTransform& Transform, float& TangentMagnitude);

	UFUNCTION(BlueprintPure, Category="CityBuilder|Utils")
	static bool GetElementPointWorldBasis(const FCityKitElementPoint& Point, float DefaultTangent, 
			FVector& OutLocation, FVector& OutForward, FVector& OutRight, FVector& OutTangent);

	UFUNCTION(BlueprintPure, Category="CityBuilder|Utils")
	static bool GetElementPointWorldTransform(const FCityKitElementPoint& Point, FTransform& OutTransform);

	UFUNCTION(BlueprintPure, Category="CityBuilder|Utils")
	static bool IsElementPointValid(const FCityKitElementPoint& Point);

	UFUNCTION(BlueprintCallable, Category="CityBuilder|Utils")
	static void CityKitElement_GatherPlacedSnapPoints(AActor* Actor, TArray<FCityKitElementPoint>& OutPoints, bool bEmptyFirst = true);

	// Exposes access to "UObject::MarkPackageDirty()"
	UFUNCTION(BlueprintCallable, Category="CityBuilder|Utils")
	static void MarkObjectPackageDirty(UObject* Object);

	///////////////////////////////////////////////////////////////////////////////////////////////

	// Spawns the actor giving it editor-only traits as appropriate.
	UFUNCTION(BlueprintCallable, Category = "CityBuilder|Utils", meta = (DeterminesOutputType = "ActorClass", KeyWords = "Transient"))
	static AActor* SpawnActorFromClassInMainWorld(TSubclassOf<class AActor> ActorClass, FVector Location, FRotator Rotation = FRotator::ZeroRotator, 
			bool bTransient = false, bool bTemporaryEditorActor = false, bool bHideFromSceneOutliner = false, bool bIncludeInTransactionBuffer = true);

	// Runs construction scripts for the provided actors if we are in the Editor.
	UFUNCTION(BlueprintCallable, Category = "CityBuilder|Utils")
	static void TryForceRunConstructionScipts(TArray<AActor*> Actors);

	// Runs construction script for the provided actor if we are in the Editor.
	UFUNCTION(BlueprintCallable, Category = "CityBuilder|Utils")
	static void RunConstructionScipt(AActor* Actor);

	// Runs construction scripts for the provided actors if we are in the Editor. (Alias for TryForceRunConstructionScripts())
	UFUNCTION(BlueprintCallable, Category = "CityBuilder|Utils")
	static void RunConstructionScipts(TArray<AActor*> Actors);

	// Tries to delete Actor (that is the closest thing to hitting the "delete" key depending on your context).
	// This should fix issues where the undo/redo buffer doesn't seem to work correctly.
	UFUNCTION(BlueprintCallable, Category = "CityBuilder|Utils")
	static void SafeDeleteActor(AActor* Actor);

	// [Editor Only!]
	UFUNCTION(BlueprintPure, Category = "CityBuilder|Utils|Editor")
	static bool UserIsDraggingGizmoInViewport();

	UFUNCTION(BlueprintPure, Category = "CityBuilder|Utils")
	static int32 GetBlueprintMaximumLoopIterationCount();

	// Retrieves the mutable config of the provided class.
	UFUNCTION(BlueprintPure, Category = "CityBuilder|Utils", meta=(BlueprintAutocast, DeterminesOutputType="ConfigClass"))
	static UObject* GetMutableClassConfig(UClass* ConfigClass);

	// Saves the object as the config. This must be the CDO for the class or it will do nothing.
	UFUNCTION(BlueprintCallable, Category = "CityBuilder|Utils")
	static void SaveConfigObject(UObject* ConfigObject, bool bClearDirtyFlag = true);

	///////////////////////////////////////////////////////////////////////////////////////////////

	UFUNCTION(BlueprintPure, Category = "CityBuilder|Utils")
	static FCityKitElementEdgeRef MakeEdgeReference(const struct FCityKitElementEdge& InEdge);

	UFUNCTION(BlueprintPure, Category = "CityBuilder|Utils")
	static void ResolveEdgeReference(FCityKitElementEdgeRef Reference, bool& bValid, struct FCityKitElementEdge& OutEdge);

	UFUNCTION(BlueprintCallable, Category = "CityBuilder|Utils")
	static void AddPointToElementEdge(UPARAM(Ref) struct FCityKitElementEdge& InEdge, const FVector& Location, const FQuat& Rotation, const FVector& Scale = FVector(1), bool bLinear = true);

	UFUNCTION(BlueprintCallable, Category = "CityBuilder|Utils")
	static void AssignElementEdgeToSpline(const struct FCityKitElementEdge& Edge, class USplineComponent* Spline);

	UFUNCTION(BlueprintPure, Category = "CityBuilder|Utils")
	static bool FindMatchingEdge(const TArray<struct FCityKitElementEdge>& Edges, AActor* Actor, FName Id, struct FCityKitElementEdge& OutEdge);

	UFUNCTION(BlueprintPure, Category = "CityBuilder|Utils")
	static bool FindMatchingEdgeFromReference(const TArray<struct FCityKitElementEdge>& Edges, FCityKitElementEdgeRef Reference, 
			struct FCityKitElementEdge& OutEdge);

	UFUNCTION(BlueprintPure, Category = "CityBuilder|Utils")
	static bool FindMatchingEdgeReference(const TArray<struct FCityKitElementEdgeRef>& References, FCityKitElementEdgeRef Reference, int32& OutIndex);

	UFUNCTION(BlueprintCallable, Category = "CityBuilder|Utils", meta = (CallableWithoutWorldContext, WorldContext="WorldContext"))
	static void AutoExpandEdgeLoop(const UObject* WorldContext, FAutoExpandEdgeLoopParams Params, const TArray<FCityKitElementEdge>& InEdges, 
			TArray<FCityKitElementEdge>& OutFoundEdges);

	static void CalculateEdgeAlongPolylinePath(const TArray<FTransform>& LocalSweepPath, UCurveFloat* SweepShape, float Scale, bool bAlongMax, 
			FCityKitElementEdge& OutEdge, bool bFlatten = false, const struct FCleanupSplineParams* OverrideCleanupParams = nullptr,
			const struct FSelfIntersectionParams* OverrideSelfIntersectionParams = nullptr, bool bIsClosedLoop = false);

	UFUNCTION(BlueprintPure, Category = "CityBuilder|Utils")
	static bool FindMatchingPoint(const TArray<struct FCityKitElementPoint>& Points, AActor* Actor, FName Id, struct FCityKitElementPoint& OutPoint);

	UFUNCTION(BlueprintCallable, Category = "CityBuilder|Utils")
	static void AssignActorsToCityFolderPath(TArray<AActor*> Actors);



	///////////////////////////////////////////////////////////////////////////////////////////////
};

///////////////////////////////////////////////////////////////////////////////////////////////////
