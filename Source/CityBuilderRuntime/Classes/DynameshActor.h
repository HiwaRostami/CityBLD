// Copyright 2023 WorldBLD. All rights reserved. 

#pragma once

#include "CoreMinimal.h"
#include "DynamicMeshActor.h"
#include "Subsystems/EngineSubsystem.h"
#include "Tickable.h"

#if WITH_EDITOR
# include "TickableEditorObject.h"
#endif

#include "DynameshActor.generated.h"

// NOTE: This is a copy of AGeneratedDynamicMeshActor that can be used both in the Editor and at Runtime.
// 
// ADynameshActor is an (mostly) Editor-only subclass of ADynamicMeshActor that provides 
// special support for dynamic procedural generation of meshes in the Editor, eg via Blueprints. 
// Expensive procedural generation implemented via BP can potentially cause major problems in 
// the Editor, in particular with interactive performance. AGeneratedDynamicMeshActor provides
// special infrastructure for this use case. Essentially, instead of doing procedural generation
// in the Construction Script, a BP-implementable event OnRebuildGeneratedMesh is available,
// and doing the procedural mesh regeneration when that function fires will generally provide
// better in-Editor interactive performance.
UCLASS()
class CITYBUILDERRUNTIME_API ADynameshActor : public ADynamicMeshActor
{
	GENERATED_BODY()
public:

	ADynameshActor(const FObjectInitializer& ObjectInitializer);
	virtual ~ADynameshActor();
	
public:
	/** If true, the DynamicMeshComponent will be "Frozen" in its current state, and automatic rebuilding will be disabled. However the DynamicMesh can still be modified by explicitly-called functions/etc. */
	UPROPERTY(Category = "DynamicMeshActor", EditAnywhere, BlueprintReadWrite)
	bool bFrozen = false;

	/** If true, the DynamicMeshComponent will be cleared before the OnRebuildGeneratedMesh event is executed. */
	UPROPERTY(Category = "DynamicMeshActor|Advanced", EditAnywhere, BlueprintReadWrite)
	bool bResetOnRebuild = true;

	/**
	 * This event will be fired to notify the BP that the generated Mesh should
	 * be rebuilt. GeneratedDynamicMeshActor BP subclasses should rebuild their 
	 * meshes on this event, instead of doing so directly from the Construction Script.
	 */
	UFUNCTION(BlueprintNativeEvent, CallInEditor, Category = "Events")
	void OnRebuildGeneratedMesh(UDynamicMesh* TargetMesh);

	// This function fires when the entire mesh and related systems should be completely rebuilt.
	UFUNCTION(BlueprintNativeEvent, Category = "Events")
	void OnTotalRebuild();

	/**
	 * This function will fire the OnRebuildGeneratedMesh event if the actor has been
	 * marked for a pending rebuild (eg via OnConstruction)
	 */
	virtual void ExecuteRebuildGeneratedMeshIfPending();

	// Queues up a rebuild (of just the mesh) on the next frame.
	UFUNCTION(BlueprintCallable, Category="Events")
	void TriggerMeshRebuild();

	// Queues up a rebuild (of all of the internal derived data) on the next frame.
	UFUNCTION(BlueprintCallable, Category="Events")
	void TriggerTotalRebuild();

public:

	/** 
	 * Attempt to copy Actor Properties to a StaticMeshActor. Optionally copy DynamicMeshComponent material list to the StaticMeshComponent.
	 * This function is useful when (eg) swapping from a DynamicMeshActor to a StaticMeshActor as it will allow
	 * many configured Actor settings to be preserved (like assigned DataLayers, etc)
	 */
	UFUNCTION(BlueprintCallable, Category = DynamicMeshActor)
	void CopyPropertiesToStaticMesh(AStaticMeshActor* StaticMeshActor, bool bCopyComponentMaterials = false);

	/**
	 * Attempt to copy Actor Properties from a StaticMeshActor. Optionally copy DynamicMeshComponent material list to the StaticMeshComponent.
	 * This function is useful when (eg) swapping from a StaticMeshActor to a DynamicMeshActor as it will allow
	 * many configured Actor settings to be preserved (like assigned DataLayers, etc) 
	 */
	UFUNCTION(BlueprintCallable, Category = DynamicMeshActor)
	void CopyPropertiesFromStaticMesh(AStaticMeshActor* StaticMeshActor, bool bCopyComponentMaterials = false);



public:

	//~ Begin UObject/AActor Interface
	virtual void PostLoad() override;
	virtual void PostActorCreated() override;
	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void Destroyed() override;

	virtual void BeginPlay() override;

	// these are called when Actor exists in a sublevel that is hidden/shown
	virtual void PreRegisterAllComponents() override;
	virtual void PostUnregisterAllComponents() override;

#if WITH_EDITOR
	virtual void PostEditUndo() override;
	virtual void PostEditUndo(TSharedPtr<ITransactionObjectAnnotation> TransactionAnnotation) override;
#endif

protected:
	// this internal flag is set in OnConstruction, and will cause ExecuteRebuildGeneratedMesh to
	// fire the OnRebuildGeneratedMesh event, after which the flag will be cleared
	bool bGeneratedMeshRebuildPending = false;

	// Will cause OnTotalRebuild to fire after which the flag will be cleared.
	bool bTotalRebuildPending = false;

	// indicates that this Actor is registered with the UEditorGeometryGenerationSubsystem, which 
	// is where the mesh rebuilds are executed
	bool bIsRegisteredWithGenerationManager = false;

	virtual void RegisterWithGenerationManager();
	virtual void UnregisterWithGenerationManager();

	void AutoManageRegistrationWithGenerationManager();

	virtual void OnRebuildGeneratedMesh_Implementation(UDynamicMesh* TargetMesh) {}
	virtual void OnTotalRebuild_Implementation() {}

	//
	// Support for progress dialog display during OnRebuildGeneratedMesh. This is intended to be
	// used for long-running procedural generators that otherwise block the Editor. 
	// 
	// This functionality may be deprecated/removed in the future.
	//

public:
	/** If enabled, a long-running OnRebuildGeneratedMesh event will show a progress dialog (The Script being executed must call IncrementProgress regularly) */
	UPROPERTY(Category = "DynamicMeshActor|Progress", EditAnywhere, BlueprintReadWrite)
	bool bEnableRebuildProgress = false;

	/** Delay in seconds before the progress dialog is shown, if enabled */
	UPROPERTY(Category = "DynamicMeshActor|Progress", EditAnywhere, BlueprintReadWrite)
	float DialogDelay = 1;

	/** Number of progress steps/ticks that the progress bar will be subdivided into */
	UPROPERTY(Category = "DynamicMeshActor|Progress", EditAnywhere, BlueprintReadWrite)
	int NumProgressSteps = 4;

	/** The default progress message */
	UPROPERTY(Category = "DynamicMeshActor|Progress", EditAnywhere, BlueprintReadWrite)
	FString ProgressMessage = TEXT("Rebuilding Mesh...");

	/** Call this function from within OnRebuildGeneratedMesh to update progress tracking. */
	UFUNCTION(BlueprintCallable, Category = "DynamicMeshActor|Progress")
	void IncrementProgress(int NumSteps, FString Message);

protected:
	struct FScopedSlowTask* ActiveSlowTask = nullptr;
	int32 CurProgressAccumSteps = 0;
};

/**
 * UDynameshGenerationSubsystem manages recomputation of "generated" mesh actors, eg
 * to provide procedural mesh generation in-Editor. Generally such procedural mesh generation
 * is expensive, and if many objects need to be generated, the regeneration needs to be 
 * managed at a higher level to ensure that the Editor remains responsive/interactive.
 * 
 * ADynameshActors register themselves with this Subsystem, and
 * allow the Subsystem to tell them when they should regenerate themselves (if necessary).
 * The current behavior is to run all pending generations on a Tick, however in future
 * this regeneration will be more carefully managed via throttling / timeslicing / etc.
 * 
 */
UCLASS()
class UDynameshGenerationSubsystem : public UEngineSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

public:
	UPROPERTY()
	TObjectPtr<UDynameshGenerationManager> GenerationManager;

	//
	// Static functions that simplify registration of an Actor w/ the Subsystem
	//
public:
	static bool RegisterGeneratedMeshActor(ADynameshActor* Actor);
	static void UnregisterGeneratedMeshActor(ADynameshActor* Actor);


protected:
	// callback connected to engine/editor shutdown events to set bIsShuttingDown, which disables the subsystem static functions above
	virtual void OnShutdown();

private:
	static bool bIsShuttingDown;
};

#if WITH_EDITOR
using FBuildSpecificTickable = FTickableEditorObject;
#else
using FBuildSpecificTickable = FTickableGameObject;
#endif

/**
 * UDynameshGenerationManager is a class used by UDynameshGenerationSubsystem to
 * store registrations and provide a Tick()
 */
UCLASS()
class UDynameshGenerationManager : public UObject, public FBuildSpecificTickable
{
	GENERATED_BODY()

public:
	virtual void Shutdown();

	virtual void RegisterGeneratedMeshActor(ADynameshActor* Actor);
	virtual void UnregisterGeneratedMeshActor(ADynameshActor* Actor);

public:

	//~ Begin FTickableEditorObject interface
	virtual void Tick(float DeltaTime) override;
	virtual ETickableTickType GetTickableTickType() const override { return ETickableTickType::Conditional; }
	virtual bool IsTickable() const override;
	virtual TStatId GetStatId() const override;
	//~ End FTickableEditorObject interface

protected:
	TSet<ADynameshActor*> ActiveGeneratedActors;
};
