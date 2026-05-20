// Copyright 2023 WorldBLD. All rights reserved. 

#include "DynameshActor.h"

#include "Engine/World.h"
#include "Engine/Engine.h"
#include "Engine/Level.h"
#include "Engine/StaticMeshActor.h"
#include "Components/StaticMeshComponent.h"
#include "Misc/ScopedSlowTask.h"
#include "UObject/Package.h"

#if WITH_EDITOR
# include "Editor.h"
# include "Editor/EditorEngine.h" // for CopyPropertiesForUnrelatedObjects
#endif

#define LOCTEXT_NAMESPACE "ADynameshActor"

ADynameshActor::ADynameshActor(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	// Empty
}

ADynameshActor::~ADynameshActor()
{
	// make sure we are unregistered on destruction
	UnregisterWithGenerationManager();
}

void ADynameshActor::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);

	// Currently we rely on a mix of various Actor functions to tell us when to register w/ generation manager.
	// If that turns out to not work reliably, we can do it here at every Construction script invocation
	//RegisterWithGenerationManager();

	bGeneratedMeshRebuildPending = true;
}

void ADynameshActor::PostLoad()
{
	Super::PostLoad();
	RegisterWithGenerationManager();
}

void ADynameshActor::PostActorCreated()
{
	Super::PostActorCreated();
	RegisterWithGenerationManager();
}

void ADynameshActor::Destroyed()
{
	UnregisterWithGenerationManager();
	Super::Destroyed();
}

void ADynameshActor::PreRegisterAllComponents()
{
	Super::PreRegisterAllComponents();

	// Handle UWorld::AddToWorld(), i.e. turning on level visibility
	if (const ULevel* Level = GetLevel())
	{
		// This function gets called in editor all the time, we're only interested the case where our level is being added to world.
		if (Level->bIsAssociatingLevel)
		{
			RegisterWithGenerationManager();
		}
	}
}

void ADynameshActor::BeginPlay()
{
	Super::BeginPlay();
	TriggerMeshRebuild();
}

void ADynameshActor::PostUnregisterAllComponents()
{
	// Handle UWorld::RemoveFromWorld(), i.e. turning off level visibility
	if (const ULevel* Level = GetLevel())
	{
		// This function gets called in editor all the time, we're only interested the case where our level is being removed from world.
		if (Level->bIsDisassociatingLevel)
		{
			UnregisterWithGenerationManager();
		}
	}

	Super::PostUnregisterAllComponents();
}

#if WITH_EDITOR

void ADynameshActor::PostEditUndo()
{
	Super::PostEditUndo();
	AutoManageRegistrationWithGenerationManager();
	bTotalRebuildPending = true;
}

void ADynameshActor::PostEditUndo(TSharedPtr<ITransactionObjectAnnotation> TransactionAnnotation)
{
	// NOTE: This code lives in the Super::PostEditUndo() chain but not this one for some reason (this is in AActor::PostEditUndo)
	UWorld* World = GetWorld();
	if (World && World->Scene)
	{
		ENQUEUE_RENDER_COMMAND(UpdateAllPrimitiveSceneInfosCmd)([Scene = World->Scene](FRHICommandListImmediate& RHICmdList) {
			Scene->UpdateAllPrimitiveSceneInfos(RHICmdList);
		});
	}

	Super::PostEditUndo(TransactionAnnotation);
	AutoManageRegistrationWithGenerationManager();
	bTotalRebuildPending = true;
}

#endif

void ADynameshActor::AutoManageRegistrationWithGenerationManager()
{
	// There is no direct signal that an Actor is being created or destroyed due to undo/redo.
	// Currently (5.1) the checks below will tell us if the undo/redo has destroyed the
	// Actor, and we assume otherwise it was created

	if ( IsActorBeingDestroyed() || !IsValid(this) )	// equivalent to AActor::IsPendingKillPending()
	{
		UnregisterWithGenerationManager();
	}
	else
	{
		RegisterWithGenerationManager();
	}
}

void ADynameshActor::RegisterWithGenerationManager()
{
	// do not run mesh generation for CDO
	if (HasAnyFlags(RF_ClassDefaultObject))
	{
		return;
	}

	// Do not run mesh generation for actors spawned for PIE.
	// (If the Actor existed in Editor the existing UDynamicMesh will still be duplicated to PIE)
	if (GetPackage()->GetPIEInstanceID() != INDEX_NONE)
	{
		return;
	}

	if (bIsRegisteredWithGenerationManager == false)
	{
		// this could fail if the subsystem is not initialized yet, or if it is shutting down
		bIsRegisteredWithGenerationManager = UDynameshGenerationSubsystem::RegisterGeneratedMeshActor(this);
	}
}

void ADynameshActor::UnregisterWithGenerationManager()
{
	if (bIsRegisteredWithGenerationManager)
	{
		UDynameshGenerationSubsystem::UnregisterGeneratedMeshActor(this);
		bIsRegisteredWithGenerationManager = false;
		bGeneratedMeshRebuildPending = false;
	}
}

void ADynameshActor::TriggerMeshRebuild()
{
	bGeneratedMeshRebuildPending = true;
}

void ADynameshActor::TriggerTotalRebuild()
{
	bTotalRebuildPending = true;
	bGeneratedMeshRebuildPending = true;
}

void ADynameshActor::ExecuteRebuildGeneratedMeshIfPending()
{
	// If you hit this failure then something is wrong! This can happen when you don't call Super::PostEditX functions properly.
	if (!ensure(DynamicMeshComponent->IsRegistered()))
	{
		return;
	}
	
	if (bFrozen)
	{
		return;
	}

	if (bTotalRebuildPending)
	{
#if WITH_EDITOR
		FEditorScriptExecutionGuard Guard;
#endif
		OnTotalRebuild();
		bTotalRebuildPending = false;
		DynamicMeshComponent->UpdateCollision(false);
	}

	if (!bGeneratedMeshRebuildPending)
	{
		return;
	}

	// Automatically defer collision updates during generated mesh rebuild. If we do not do this, then
	// each mesh change will result in collision being rebuilt, which is very expensive !!
	bool bEnabledDeferredCollision = false;
	if (DynamicMeshComponent->bDeferCollisionUpdates == false)
	{
		DynamicMeshComponent->SetDeferredCollisionUpdatesEnabled(true, false);
		bEnabledDeferredCollision = true;
	}

	if (bResetOnRebuild && DynamicMeshComponent && DynamicMeshComponent->GetDynamicMesh())
	{
		DynamicMeshComponent->GetDynamicMesh()->Reset();
	}

#if WITH_EDITOR
	FEditorScriptExecutionGuard Guard;
#endif

	if (bEnableRebuildProgress)
	{
		FScopedSlowTask Progress(this->NumProgressSteps, FText::FromString(this->ProgressMessage));
		Progress.MakeDialogDelayed(this->DialogDelay, true);
		ActiveSlowTask = &Progress;
		CurProgressAccumSteps = 0;
		OnRebuildGeneratedMesh(DynamicMeshComponent->GetDynamicMesh());
		ActiveSlowTask = nullptr;
	}
	else
	{
		OnRebuildGeneratedMesh(DynamicMeshComponent->GetDynamicMesh());
	}

	bGeneratedMeshRebuildPending = false;

	if (bEnabledDeferredCollision)
	{
		DynamicMeshComponent->SetDeferredCollisionUpdatesEnabled(false, true);
	}
}

void ADynameshActor::IncrementProgress(int NumSteps, FString Message)
{
	if (ActiveSlowTask)
	{
		int NextProgressAccumSteps = FMath::Min(CurProgressAccumSteps + NumSteps, NumProgressSteps);
		ActiveSlowTask->EnterProgressFrame((float)(NextProgressAccumSteps - CurProgressAccumSteps), FText::FromString(Message));
		CurProgressAccumSteps = NextProgressAccumSteps;
	}
}

void ADynameshActor::CopyPropertiesToStaticMesh(AStaticMeshActor* StaticMeshActor, bool bCopyComponentMaterials)
{
	StaticMeshActor->Modify();
	StaticMeshActor->UnregisterAllComponents();
#if WITH_EDITOR
	UEditorEngine::CopyPropertiesForUnrelatedObjects(this, StaticMeshActor);
#endif

	if (bCopyComponentMaterials)
	{
		if (UStaticMeshComponent* SMComponent = StaticMeshActor->GetStaticMeshComponent())
		{
			if (UDynamicMeshComponent* DMComponent = this->GetDynamicMeshComponent())
			{
				TArray<UMaterialInterface*> Materials = DMComponent->GetMaterials();
				for (int32 k = 0; k < Materials.Num(); ++k)
				{
					SMComponent->SetMaterial(k, Materials[k]);
				}
			}
		}
	}

	StaticMeshActor->ReregisterAllComponents();
}


void ADynameshActor::CopyPropertiesFromStaticMesh(AStaticMeshActor* StaticMeshActor, bool bCopyComponentMaterials)
{
	this->Modify();
	this->UnregisterAllComponents();
#if WITH_EDITOR
	UEditorEngine::CopyPropertiesForUnrelatedObjects(StaticMeshActor, this);
#endif

	if (bCopyComponentMaterials)
	{
		if (UStaticMeshComponent* SMComponent = StaticMeshActor->GetStaticMeshComponent())
		{
			if (UDynamicMeshComponent* DMComponent = this->GetDynamicMeshComponent())
			{
				TArray<UMaterialInterface*> Materials = SMComponent->GetMaterials();
				DMComponent->ConfigureMaterialSet(Materials);
			}
		}
	}

	this->ReregisterAllComponents();
}

#undef LOCTEXT_NAMESPACE

///////////////////////////////////////////////////////////////////////////////////////////////////

void UDynameshGenerationManager::Tick(float DeltaTime)
{
	// rebuild all valid generated actors, if necessary
	TSet<ADynameshActor*> SavedActiveGeneratedActors = ActiveGeneratedActors;
	for (ADynameshActor* Actor : SavedActiveGeneratedActors)
	{
		if (Actor->IsValidLowLevel() && IsValid(Actor) && !Actor->IsUnreachable() && Actor->GetLevel() != nullptr)
		{
			Actor->ExecuteRebuildGeneratedMeshIfPending();
		}
	}
}

bool UDynameshGenerationManager::IsTickable() const
{
	return (ActiveGeneratedActors.Num() > 0);
}

TStatId UDynameshGenerationManager::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UDynameshGenerationManager, STATGROUP_Tickables);
}

void UDynameshGenerationManager::Shutdown()
{
	ActiveGeneratedActors.Reset();
}

void UDynameshGenerationManager::RegisterGeneratedMeshActor(ADynameshActor* Actor)
{
	ActiveGeneratedActors.Add(Actor);
}

void UDynameshGenerationManager::UnregisterGeneratedMeshActor(ADynameshActor* Actor)
{
	ActiveGeneratedActors.Remove(Actor);
}


///////////////////////////////////////////////////////////////////////////////////////////////////

bool UDynameshGenerationSubsystem::bIsShuttingDown = false;


void UDynameshGenerationSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	GenerationManager = NewObject<UDynameshGenerationManager>(this);

#if WITH_EDITOR
	if (GEditor)
	{
		GEditor->OnEditorClose().AddUObject(this, &UDynameshGenerationSubsystem::OnShutdown);
	}
#endif
	FCoreDelegates::OnEnginePreExit.AddUObject(this, &UDynameshGenerationSubsystem::OnShutdown);
}

void UDynameshGenerationSubsystem::Deinitialize()
{
#if WITH_EDITOR
	if (GEditor)
	{
		GEditor->OnEditorClose().RemoveAll(this);
	}
#endif
	FCoreDelegates::OnEnginePreExit.RemoveAll(this);
	bIsShuttingDown = true;

	if (GenerationManager)
	{
		GenerationManager->Shutdown();
		GenerationManager = nullptr;
	}
}

void UDynameshGenerationSubsystem::OnShutdown()
{
	bIsShuttingDown = true;
}

bool UDynameshGenerationSubsystem::RegisterGeneratedMeshActor(ADynameshActor* Actor)
{
	if (bIsShuttingDown || GEngine == nullptr)		// subsystem no longer exists
	{
		return false;
	}

	UDynameshGenerationSubsystem* Subsystem = GEngine->GetEngineSubsystem<UDynameshGenerationSubsystem>();
	if (ensure(Subsystem))
	{
		Subsystem->GenerationManager->RegisterGeneratedMeshActor(Actor);
		return true;
	}
	return false;
}

void UDynameshGenerationSubsystem::UnregisterGeneratedMeshActor(ADynameshActor* Actor)
{
	if (bIsShuttingDown || GEngine == nullptr)		// subsystem no longer exists
	{
		return;
	}

	UDynameshGenerationSubsystem* Subsystem = GEngine->GetEngineSubsystem<UDynameshGenerationSubsystem>();
	if (ensure(Subsystem))
	{
		Subsystem->GenerationManager->UnregisterGeneratedMeshActor(Actor);
	}
}

///////////////////////////////////////////////////////////////////////////////////////////////////
