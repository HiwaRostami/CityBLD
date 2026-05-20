// Copyright 2023 WorldBLD. All rights reserved. 

#include "CityKitElementUtils.h"
#include "ICityKitElementInterface.h"
#include "CitySplineAlgorithms.h"
#include "CityKitElementComponent.h"
#include "ElementSnapPointComponent.h"
#include "CityBuilderRuntimeSettings.h"

#include "UObject/Package.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Engine/World.h"
#include "Engine/Engine.h"
#include "Engine/Level.h"
#include "GameFramework/Volume.h"
#include "Framework/Application/SlateApplication.h"

#if WITH_EDITOR
# include "Editor.h"
# include "Editor/GroupActor.h"
# include "UnrealEdGlobals.h"
# include "Editor/UnrealEdEngine.h"
# include "Subsystems/EditorActorSubsystem.h"
# include "Subsystems/UnrealEditorSubsystem.h"
# include "Subsystems/AssetEditorSubsystem.h"
# include "Engine/Selection.h"
# include "LevelEditor.h"
# include "LevelEditorViewport.h"
# include "SLevelViewport.h"
# include "MouseDeltaTracker.h"
# include "Elements/Framework/EngineElementsLibrary.h"
# include "Layers/LayersSubsystem.h"
# include "Misc/SlowTask.h"
#endif

///////////////////////////////////////////////////////////////////////////////////////////////////

DEFINE_LOG_CATEGORY(LogCityKitTiming);

UE_DEFINE_GAMEPLAY_TAG(Tag_CityBLD_Detail_Edge,					TEXT("CityBLD.Detail.Edge"));
UE_DEFINE_GAMEPLAY_TAG(Tag_CityBLD_Detail_Edge_Centerline,		TEXT("CityBLD.Detail.Edge.Centerline"));
UE_DEFINE_GAMEPLAY_TAG(Tag_CityBLD_Detail_Edge_Border,			TEXT("CityBLD.Detail.Edge.Border"));
UE_DEFINE_GAMEPLAY_TAG(Tag_CityBLD_Detail_Edge_Border_Left,		TEXT("CityBLD.Detail.Edge.Border.Left"));
UE_DEFINE_GAMEPLAY_TAG(Tag_CityBLD_Detail_Edge_Border_Right,	TEXT("CityBLD.Detail.Edge.Border.Right"));
UE_DEFINE_GAMEPLAY_TAG(Tag_CityBLD_Detail_Point,				TEXT("CityBLD.Detail.Point"));

UE_DEFINE_GAMEPLAY_TAG(Tag_CityBLD_Detail_Enter,				TEXT("CityBLD.Detail.Enter"));
UE_DEFINE_GAMEPLAY_TAG(Tag_CityBLD_Detail_Exit,					TEXT("CityBLD.Detail.Exit"));
UE_DEFINE_GAMEPLAY_TAG(Tag_CityBLD_Detail_Junction,				TEXT("CityBLD.Detail.Junction"));

///////////////////////////////////////////////////////////////////////////////////////////////////

DECLARE_CYCLE_STAT(TEXT("CityKitElement Subsystem Tick"), STAT_CityKitElementSubsystem_TickTime, STATGROUP_Game);

/* @TODO - Some ideas:
     o  Track all CityKitElement actors and what they are used for
	 o  Have a debug overlay we can render showing all of the different kinds
	    OR we can just a overview of what is in a given level
*/

bool UCityKitElementSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	// Supported for every world type
	return true;	
}

void UCityKitElementSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
#if WITH_EDITOR
	if ((GetWorld()->WorldType == EWorldType::Editor) && GEngine)
	{
		GEngine->OnLevelActorAdded().AddUObject(this, &UCityKitElementSubsystem::OnActorSpawned);
		GEngine->OnLevelActorDeleted().AddUObject(this, &UCityKitElementSubsystem::OnActorDeleted);
		GEngine->OnLevelActorListChanged().AddUObject(this, &UCityKitElementSubsystem::OnLevelActorListChanged);
		if (GEditor)
		{
			GEditor->RegisterForUndo(this);
		}
	}
#endif
	// In some cases EndPlay is not guaranteed to be called when level is removed.
	GetWorld()->OnLevelsChanged().AddUObject(this, &UCityKitElementSubsystem::OnLevelsChanged);
}

UCityKitElementSubsystem* UCityKitElementSubsystem::GetActiveCityKitElementSubsystem()
{
	UCityKitElementSubsystem* Subsystem {nullptr};
	if (GEngine)
	{
		if (UWorld* World = GEngine->GetCurrentPlayWorld())
		{
			Subsystem = World->GetSubsystem<UCityKitElementSubsystem>();
		}
	}
#if WITH_EDITOR
	if ((Subsystem == nullptr) && GEditor)
	{
		UUnrealEditorSubsystem* EditorSubsystem = GEditor->GetEditorSubsystem<UUnrealEditorSubsystem>();
		UWorld* EditorWorld = EditorSubsystem->GetEditorWorld();
		Subsystem = EditorWorld->GetSubsystem<UCityKitElementSubsystem>();
	}
#endif
	return Subsystem;
}

UCityKitElementSubsystem* UCityKitElementSubsystem::Get(UObject* WorldContextObject)
{
	UCityKitElementSubsystem* Subsystem {nullptr};
	if (WorldContextObject)
	{
		if (UWorld* World = WorldContextObject->GetWorld())
		{
			Subsystem = World->GetSubsystem<UCityKitElementSubsystem>();
		}
	}
	return Subsystem;
}

ETickableTickType UCityKitElementSubsystem::GetTickableTickType() const
{
	return IsTemplate() ? ETickableTickType::Never : ETickableTickType::Always;
}

TStatId UCityKitElementSubsystem::GetStatId() const
{
	return GET_STATID(STAT_CityKitElementSubsystem_TickTime);
}

void UCityKitElementSubsystem::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	
	if (bPendingFullRebuild)
	{
		bPendingFullRebuild = false;
		RebuildActorLists();
	}
}

void UCityKitElementSubsystem::RebuildActorLists()
{
	TraceIgnoreList.Empty();
	TraceIgnoreList.Add(AVolume::StaticClass());
	if (auto RuntimeSettings = UCityBuilderRuntimeSettings::Get())
	{
		for (TSoftClassPtr<AActor> ActorClassRef : RuntimeSettings->TraceIgnoredActorClasses)
		{
			TSubclassOf<AActor> ActorClass = ActorClassRef.LoadSynchronous();
			if (IsValid(ActorClass))
			{
				TraceIgnoreList.AddUnique(ActorClass);
			}
		}
	}

	TArray<AActor*> ActorList;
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
#else
	/// @TODO: Handle this in a normal play world?
#endif
	
	ToolIgnoredActors.Empty();
	for (AActor* Actor : ActorList)
	{
		CheckAddIgnorableActor(Actor);
	}
}

void UCityKitElementSubsystem::Deinitialize()
{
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

	Super::Deinitialize();
}

void UCityKitElementSubsystem::OnActorSpawned(AActor* InActor)
{
	CheckAddIgnorableActor(InActor);
}

void UCityKitElementSubsystem::OnActorDeleted(AActor* InActor)
{
	CheckRemoveIgnorableActor(InActor);
}

void UCityKitElementSubsystem::OnLevelsChanged()
{
	bPendingFullRebuild = true;
}

#if WITH_EDITOR

void UCityKitElementSubsystem::OnLevelActorListChanged()
{
	bPendingFullRebuild = true;
}

void UCityKitElementSubsystem::PostUndo(bool bSuccess)
{
	bPendingFullRebuild = true;
}

void UCityKitElementSubsystem::PostRedo(bool bSuccess)
{
	bPendingFullRebuild = true;
}

#endif // WITH_EDITOR

void UCityKitElementSubsystem::BeginTimingBlock(const FString& Context, UObject* ContextObject)
{
	UCityKitElementSubsystem* Subsystem = UCityKitElementSubsystem::GetActiveCityKitElementSubsystem();
	if (IsValid(Subsystem))
	{
		FElementTimingEntry& Entry = Subsystem->TimingStack.AddDefaulted_GetRef();
		Entry.Context = Context;
		Entry.ContextObject = ContextObject;
		Entry.CapturedTime = FPlatformTime::Seconds();
		Entry.CapturedDuration = 0.0f;

		FString Indent = FString::ChrN((Subsystem->TimingStack.Num() - 1) * 2, (TCHAR)' ');
		UE_LOG(LogCityKitTiming, Verbose, TEXT("%s%s - BEGIN (%s)"), *Indent, *Context, 
				*UKismetSystemLibrary::GetDisplayName(ContextObject));
	}
}

void UCityKitElementSubsystem::ContinueTimingBlock(const FString& NewContext, UObject* ContextObject)
{
	UCityKitElementSubsystem* Subsystem = UCityKitElementSubsystem::GetActiveCityKitElementSubsystem();
	if (IsValid(Subsystem))
	{
		check(Subsystem->TimingStack.Num() > 0);
		if (Subsystem->TimingStack.Num() > 0)
		{
			double Now = FPlatformTime::Seconds();
			FElementTimingEntry& Entry = Subsystem->TimingStack.Last();
			Entry.CapturedDuration = Now - Entry.CapturedTime;
			FString Indent = FString::ChrN((Subsystem->TimingStack.Num() - 1) * 2, (TCHAR)' ');
			UE_LOG(LogCityKitTiming, Verbose, TEXT("%s%s - END (%s) - %.3fs"), *Indent, *Entry.Context, 
					*UKismetSystemLibrary::GetDisplayName(Entry.ContextObject), (float)Entry.CapturedDuration);
			
			Entry.Context = NewContext;
			Entry.CapturedTime = Now;
			Entry.CapturedDuration = 0.0f;
			if (IsValid(ContextObject))
			{
				Entry.ContextObject = ContextObject;
			}

			UE_LOG(LogCityKitTiming, Verbose, TEXT("%s%s - BEGIN (%s)"), *Indent, *Entry.Context, 
					*UKismetSystemLibrary::GetDisplayName(Entry.ContextObject));
		}
	}
}

void UCityKitElementSubsystem::EndTimingBlock()
{
	UCityKitElementSubsystem* Subsystem = UCityKitElementSubsystem::GetActiveCityKitElementSubsystem();
	if (IsValid(Subsystem))
	{
		check(Subsystem->TimingStack.Num() > 0);
		if (Subsystem->TimingStack.Num() > 0)
		{
			FElementTimingEntry& Entry = Subsystem->TimingStack.Last();
			Entry.CapturedDuration = FPlatformTime::Seconds() - Entry.CapturedTime;
			FString Indent = FString::ChrN((Subsystem->TimingStack.Num() - 1) * 2, (TCHAR)' ');
			UE_LOG(LogCityKitTiming, Verbose, TEXT("%s%s - END (%s) - %.3fs"), *Indent, *Entry.Context, 
					*UKismetSystemLibrary::GetDisplayName(Entry.ContextObject), (float)Entry.CapturedDuration);
			Subsystem->TimingStack.Pop();
		}
	}
}

TSharedPtr<struct FSlowTask> UCityKitElementSubsystem::ActiveSlowTask;

void UCityKitElementSubsystem::BeginSlowTask(FText TaskTitle, int32 UnitsOfWork)
{
#if WITH_EDITOR
	if (ActiveSlowTask != nullptr)
	{
		ActiveSlowTask->Destroy();
		ActiveSlowTask = nullptr;
	}
	ActiveSlowTask = MakeShared<FSlowTask>(UnitsOfWork, TaskTitle, true, *GWarn);
	ActiveSlowTask->Initialize();
	ActiveSlowTask->MakeDialog(true);
#endif
}

void UCityKitElementSubsystem::UpdateSlowTask(int32 WorkCompleted)
{
#if WITH_EDITOR
	if (ActiveSlowTask != nullptr)
	{
		ActiveSlowTask->EnterProgressFrame(WorkCompleted);
	}
#endif
}

bool UCityKitElementSubsystem::UserRequestedCancelSlowTask()
{
#if WITH_EDITOR
	return GWarn->ReceivedUserCancel();
#else
	return false;
#endif
}

void UCityKitElementSubsystem::EndSlowTask()
{
#if WITH_EDITOR
	if (ActiveSlowTask != nullptr)
	{
		ActiveSlowTask->Destroy();
		ActiveSlowTask = nullptr;
	}
#endif
}

void UCityKitElementSubsystem::GetAllToolIgnorableActors(TArray<AActor*>& Array)
{
	for (TWeakObjectPtr<AActor> IgnoredActor : ToolIgnoredActors)
	{
		if (IgnoredActor.IsValid())
		{
			Array.AddUnique(IgnoredActor.Get());
		}
	}
}

void UCityKitElementSubsystem::CheckAddIgnorableActor(AActor* Actor)
{
	if (IsValid(Actor))
	{
		for (auto ActorClass : TraceIgnoreList)
		{
			if (Actor->IsA(ActorClass))
			{
				ToolIgnoredActors.AddUnique(Actor);
				break;
			}
		}
	}
}

void UCityKitElementSubsystem::CheckRemoveIgnorableActor(AActor* Actor)
{
	ToolIgnoredActors.Remove(Actor);
}

///////////////////////////////////////////////////////////////////////////////////////////////////

TArray<AActor*> UCityKitElementUtils::CityKitElement_GetSubChildrenHelper(TArray<AActor*> ChildrenToExpand)
{
	TArray<AActor*> ExpandedChildren;

	for (AActor* Child : ChildrenToExpand)
	{
		if (IsValid(Child))
		{
			ExpandedChildren.AddUnique(Child);
			if (UObject* Implementor = FindCityKitElementImplementor(Child))
			{
				ExpandedChildren.Append(ICityKitElementInterface::Execute_CityKitElement_Children(Implementor, /* Include Sub-Children? */ true));
			}
		}
	}

	return ExpandedChildren;
}

TArray<AActor*> UCityKitElementUtils::TryGetExpandedCityKitElementChildren(AActor* Element)
{
	TArray<AActor*> Result;
	if (IsValid(Element))
	{
		Result.Add(Element);
		if (UObject* Implementor = FindCityKitElementImplementor(Element))
		{
			Result.Append(ICityKitElementInterface::Execute_CityKitElement_Children(Implementor, /* Sub-Children? */ true));
		}
	}
	return Result;
}

FCityKitElementProperties UCityKitElementUtils::TryGetCityKitElementProperties(AActor* Element)
{
	FCityKitElementProperties Props;
	Props.bValidElement = false;
	if (UObject* Implementor = FindCityKitElementImplementor(Element))
	{
		Props = ICityKitElementInterface::Execute_CityKitElement_Properties(Implementor);
	}
	return Props;
}

UObject* UCityKitElementUtils::FindCityKitElementImplementor(UObject* Source)
{
	UObject* Implementor = nullptr;
	if (AActor* Actor = Cast<AActor>(Source))
	{
		if (UKismetSystemLibrary::DoesImplementInterface(Actor, UCityKitElementInterface::StaticClass()))
		{
			Implementor = Actor;
		}
		else if (UCityKitElementComponent* Comp = Actor->FindComponentByClass<UCityKitElementComponent>())
		{
			Implementor = Comp;
		}
	}
	return Implementor;
}

void UCityKitElementUtils::CityKitElement_DemolishAndDestroy(AActor* Actor)
{
	if (UObject* Implementor = FindCityKitElementImplementor(Actor))
	{
		ICityKitElementInterface::Execute_CityKitElement_Demolish(Implementor);
	}

	if (IsValid(Actor))
	{
		SafeDeleteActor(Actor);
	}
}

void UCityKitElementUtils::CityKitElement_DemolishChildren(AActor* Actor)
{
	TArray<AActor*> Children = TryGetExpandedCityKitElementChildren(Actor);
	Children.Remove(Actor);
	for (AActor* Child : Children)
	{
		if (IsValid(Child))
		{
			CityKitElement_DemolishAndDestroy(Child);
		}
	}
}

void UCityKitElementUtils::CityKitElement_UpdateRebuild_Helper(AActor* Actor, bool bRerunConstructionScript)
{
	if (UObject* Implementor = FindCityKitElementImplementor(Actor))
	{
		ICityKitElementInterface::Execute_CityKitElement_UpdateRebuild(Implementor, bRerunConstructionScript);
	}
}

bool FElementFilterSpec::ConditionsMet(const FGameplayTagContainer& Tags) const
{
	bool bValid = RequiredTags.IsEmpty() || (Tags.Filter(RequiredTags).Num() == RequiredTags.Num());
	if (bValid)
	{
		bValid = IgnoredTags.IsEmpty() || (IgnoredTags.Filter(Tags).Num() == 0);
	}
	if (bValid)
	{
		bValid = RequestedTags.IsEmpty() || (Tags.Filter(RequestedTags).Num() > 0);
	}

	return bValid;
}

void UCityKitElementUtils::CityKitElement_GetEdges(AActor* Actor, FElementFilterSpec Filter, TArray<FCityKitElementEdge>& OutEdges)
{
	if (UObject* Implementor = FindCityKitElementImplementor(Actor))
	{
		ICityKitElementInterface::Execute_CityKitElement_RetrieveEdges(Implementor, OutEdges);
	}

	for (int32 Idx = 0; Idx < OutEdges.Num(); Idx += 1)
	{
		if (!Filter.ConditionsMet(OutEdges[Idx].Tags))
		{
			OutEdges.RemoveAtSwap(Idx);
			Idx -= 1;
		}
	}
}

void UCityKitElementUtils::CityKitElement_GetPoints(AActor* Actor, FElementFilterSpec Filter, TArray<FCityKitElementPoint>& OutPoints)
{
	OutPoints.Empty();

	if (UObject* Implementor = FindCityKitElementImplementor(Actor))
	{
		ICityKitElementInterface::Execute_CityKitElement_RetrievePoints(Implementor, OutPoints);
	}

	CityKitElement_GatherPlacedSnapPoints(Actor, OutPoints, /* Empty First? */ false);

	for (int32 Idx = 0; Idx < OutPoints.Num(); Idx += 1)
	{
		if (!Filter.ConditionsMet(OutPoints[Idx].Tags))
		{
			OutPoints.RemoveAtSwap(Idx);
			Idx -= 1;
		}
	}
}

void UCityKitElementUtils::CreateElementPointTransformFromSplinePoint(
	class USplineComponent* Spline, 
	int32 SplinePoint, 
	ESplineCoordinateSpace::Type CoordinateSpace, 
	FTransform& Transform, 
	float& TangentMagnitude)
{
	FTransform Result = FTransform::Identity;
	float Tangent = 1.0f;
	if (IsValid(Spline) && (Spline->GetNumberOfSplinePoints() > 0))
	{
		int32 Idx = SplinePoint % Spline->GetNumberOfSplinePoints();
		if (Idx < Spline->GetNumberOfSplinePoints())
		{
			Result = FTransform(
				Spline->GetRotationAtSplinePoint(SplinePoint, CoordinateSpace), 
				Spline->GetLocationAtSplinePoint(SplinePoint, CoordinateSpace),
				Spline->GetScaleAtSplinePoint(SplinePoint));
			Tangent = Spline->GetTangentAtSplinePoint(SplinePoint, CoordinateSpace).Length();
		}
	}
	Transform = Result;
	TangentMagnitude = Tangent;
}

bool UCityKitElementUtils::GetElementPointWorldBasis(
	const FCityKitElementPoint& Point, 
	float DefaultTangent, 
	FVector& OutLocation, 
	FVector& OutForward, 
	FVector& OutRight, 
	FVector& OutTangent)
{
	bool bPointIsValid = IsElementPointValid(Point);

	OutLocation = FVector::ZeroVector;
	OutForward = FVector::ForwardVector;
	OutRight = FVector::RightVector;

	if (bPointIsValid)
	{
		const FTransform& OwnerXform = Point.Owner->GetActorTransform();
		const FTransform& PointXform = Point.LocalTransform;

		OutLocation = OwnerXform.TransformPosition(PointXform.TransformPosition(OutLocation));
		OutForward = OwnerXform.TransformVector(PointXform.TransformVector(OutForward)).GetSafeNormal();
		OutRight = OwnerXform.TransformVector(PointXform.TransformVector(OutRight)).GetSafeNormal();

		float TangentLen = FMath::IsNearlyZero(Point.TangentMagnitude) ? (FMath::IsNearlyZero(DefaultTangent) ? 1.0f : DefaultTangent) : Point.TangentMagnitude;
		OutTangent = OutForward * TangentLen;
	}
	return bPointIsValid;
}

bool UCityKitElementUtils::GetElementPointWorldTransform(const FCityKitElementPoint& Point, FTransform& OutTransform)
{
	bool bPointIsValid = IsElementPointValid(Point);
	
	if (bPointIsValid)
	{
		const FTransform& OwnerXform = Point.Owner->GetActorTransform();
		const FTransform& PointXform = Point.LocalTransform;

		OutTransform = OwnerXform * PointXform;
	}
	else
	{
		OutTransform = FTransform::Identity;
	}

	return bPointIsValid;
}

bool UCityKitElementUtils::IsElementPointValid(const FCityKitElementPoint& Point)
{
	return (Point.Owner != nullptr) && !Point.Id.IsNone();
}

void UCityKitElementUtils::CityKitElement_GatherPlacedSnapPoints(AActor* Actor, TArray<FCityKitElementPoint>& OutPoints, bool bEmptyFirst)
{
	if (bEmptyFirst)
	{
		OutPoints.Empty();
	}

	if (!IsValid(Actor))
	{
		return;
	}
	
	TArray<UElementSnapPointComponent*> SnapPoints;
	Actor->GetComponents<UElementSnapPointComponent>(SnapPoints);
	for (UElementSnapPointComponent* SnapPoint : SnapPoints)
	{
		if (ensure(IsValid(SnapPoint)))
		{
			OutPoints.AddUnique(SnapPoint->GetPoint());
		}
	}
}

void UCityKitElementUtils::MarkObjectPackageDirty(UObject* Object)
{
	if (IsValid(Object))
	{
		Object->MarkPackageDirty();
	}
}

///////////////////////////////////////////////////////////////////////////////////////////////////

AActor* UCityKitElementUtils::SpawnActorFromClassInMainWorld(
	TSubclassOf<class AActor> ActorClass,
	FVector Location,
	FRotator Rotation,
	bool bTransient,
	bool bTemporaryEditorActor, 
	bool bHideFromSceneOutliner,
	bool bIncludeInTransactionBuffer)
{
	if (UWorld* PlayWorld = GEngine->GetCurrentPlayWorld())
	{
		FActorSpawnParameters SpawnParams;
		SpawnParams.bAllowDuringConstructionScript = true;
		SpawnParams.bNoFail = true;
#if WITH_EDITOR
		SpawnParams.bTemporaryEditorActor = bTemporaryEditorActor;
		SpawnParams.bHideFromSceneOutliner = bHideFromSceneOutliner;
#endif
		if (bTransient)
		{
			SpawnParams.ObjectFlags |= RF_Transient;
		}
		if (!bIncludeInTransactionBuffer)
		{
			SpawnParams.ObjectFlags &= ~RF_Transactional;
		}
		return PlayWorld->SpawnActor<AActor>(ActorClass, Location, Rotation, SpawnParams);
	}
#if WITH_EDITOR
	{
		// NOTE: Expanded version of UEditorActorSubsystem::SpawnActorFromClass()
		TGuardValue<bool> UnattendedScriptGuard(GIsRunningUnattendedScript, true);
		UUnrealEditorSubsystem* UnrealEditorSubsystem = GEditor ? GEditor->GetEditorSubsystem<UUnrealEditorSubsystem>() : nullptr;
		UObject* ObjToUse = ActorClass.Get();
		const TCHAR* MessageName = TEXT("SpawnActorFromClass");

		if (!UnrealEditorSubsystem)
		{
			return nullptr;
		}

		if (!ObjToUse)
		{
			UE_LOG(LogCityBuild, Error, TEXT("%s. ObjToUse is not valid."), MessageName);
			return nullptr;
		}

		UWorld* World = UnrealEditorSubsystem->GetEditorWorld();
		if (!World)
		{
			UE_LOG(LogCityBuild, Error, TEXT("%s. Can't spawn the actor because there is no world."), MessageName);
			return nullptr;
		}

		ULevel* DesiredLevel = World->GetCurrentLevel();
		if (!DesiredLevel)
		{
			UE_LOG(LogCityBuild, Error, TEXT("%s. Can't spawn the actor because there is no Level."), MessageName);
			return nullptr;
		}

		GEditor->ClickLocation = Location;
		GEditor->ClickPlane = FPlane(Location, FVector::UpVector);

		EObjectFlags NewObjectFlags = RF_NoFlags;
		
		if (bIncludeInTransactionBuffer)
		{
			NewObjectFlags |= RF_Transactional;
		}

		if (bTransient)
		{
			NewObjectFlags |= RF_Transient;
		}

		UActorFactory* FactoryToUse = nullptr;
		// @FIXME: Getting "bHideFromSceneOutliner" to work is not really exposed at this level. FSetActorHiddenInSceneOutliner is not
		//         available to call for us by default form the engine, and TryPlacingActorFromObject doesn't let us change the spawn parameters.
		//         We might be able to get this working if we sub-class UActorFactory and provide that to TryPlacingActorFromObject().
		TArray<AActor*> Actors = FLevelEditorViewportClient::TryPlacingActorFromObject(DesiredLevel, ObjToUse, 
				/* Select Actors? */ false, NewObjectFlags, FactoryToUse);

		if (Actors.Num() == 0 || Actors[0] == nullptr)
		{
			UE_LOG(LogCityBuild, Warning, TEXT("%s. No actor was spawned."), MessageName);
			return nullptr;
		}

		for (AActor* Actor : Actors)
		{
			if (Actor)
			{
				Actor->SetActorLocationAndRotation(Location, Rotation, false, nullptr, ETeleportType::TeleportPhysics);
				Actor->bIsEditorPreviewActor = bTemporaryEditorActor;
			}
		}

		return Actors[0];
	}
#else
	return nullptr;	
#endif
}

void UCityKitElementUtils::TryForceRunConstructionScipts(TArray<AActor*> Actors)
{
#if WITH_EDITOR
	for (AActor* Actor : Actors)
	{
		if (IsValid(Actor))
		{
			Actor->UnregisterAllComponents();
			Actor->RerunConstructionScripts();
			Actor->RegisterAllComponents();
		}
	}
#endif
}

void UCityKitElementUtils::RunConstructionScipt(AActor* Actor)
{
	TryForceRunConstructionScipts({Actor});
}

void UCityKitElementUtils::RunConstructionScipts(TArray<AActor*> Actors)
{
	TryForceRunConstructionScipts(Actors);
}

void UCityKitElementUtils::SafeDeleteActor(AActor* Actor)
{
	if (IsValid(Actor))
	{
		if (UWorld* PlayWorld = GEngine->GetCurrentPlayWorld())
		{
			Actor->Destroy();
		}
#if WITH_EDITOR
		else if (GUnrealEd && !GIsPlayInEditorWorld && GEditor)
		{
#if 1
			// SEE: GUnrealEd->DeleteActors() ... the following is a simplified version of that function
			//      The main issue is that DeleteActors() performs garbage collection at each deletion which
			//      is very expensive.
			
			UTypedElementSelectionSet* InSelectionSet = GUnrealEd->GetSelectedActors()->GetElementSelectionSet();

			// Fire ULevel::LevelDirtiedEvent when falling out of scope.
			FScopedLevelDirtied LevelDirtyCallback;
			
			// If the actor about to be deleted is in a group, be sure to remove it from the group
			AGroupActor* ActorParentGroup = Cast<AGroupActor>(Actor->GroupActor);
			if (ActorParentGroup)
			{
				ActorParentGroup->Remove(*Actor);
			}

			// Remove actor from all asset editors
			GEditor->GetEditorSubsystem<UAssetEditorSubsystem>()->RemoveAssetFromAllEditors(Actor);

			// Mark the actor's level as dirty.
			Actor->MarkPackageDirty();
			LevelDirtyCallback.Request();

			const FTypedElementSelectionOptions SelectionOptions = FTypedElementSelectionOptions()
				.SetAllowHidden(true)
				.SetAllowGroups(false)
				.SetWarnIfLocked(false)
				.SetChildElementInclusionMethod(ETypedElementChildInclusionMethod::Recursive);

			ULayersSubsystem* LayersSubsystem = GEditor->GetEditorSubsystem<ULayersSubsystem>();

			// Deselect the Actor.
			if (InSelectionSet)
			{
				if (FTypedElementHandle ActorHandle = UEngineElementsLibrary::AcquireEditorActorElementHandle(Actor, /*bAllowCreate*/false))
				{
					InSelectionSet->DeselectElement(ActorHandle, SelectionOptions);
				}
			}

			// Destroy actor and clear references.
			LayersSubsystem->DisassociateActorFromLayers(Actor);
			bool WasDestroyed = Actor->GetWorld()->EditorDestroyActor(Actor, false);
			checkf(WasDestroyed, TEXT("Failed to destroy Actor %s (%s)"), *Actor->GetClass()->GetName(), *Actor->GetActorLabel());
#else
			UWorld* WorldToApplyTo = Actor->GetWorld();
			if (UUnrealEditorSubsystem* UnrealEditorSubsystem = GEditor->GetEditorSubsystem<UUnrealEditorSubsystem>())
			{
				WorldToApplyTo = UnrealEditorSubsystem->GetEditorWorld();
			}
			GUnrealEd->DeleteActors({Actor}, WorldToApplyTo, GUnrealEd->GetSelectedActors()->GetElementSelectionSet(),
					/* Verify? */ true, /* Warn about references ? */ false, /* Warn about references ? */ false);
#endif
		}
#endif
	}
}

bool UCityKitElementUtils::UserIsDraggingGizmoInViewport()
{
	bool bDragging = false;
#if WITH_EDITOR
	FLevelEditorModule* LevelEditorModule = static_cast<FLevelEditorModule*>(FModuleManager::Get().GetModule("LevelEditor"));
	if (LevelEditorModule != nullptr)
	{
		if (TSharedPtr<ILevelEditor> LevelEditor = LevelEditorModule->GetFirstLevelEditor())
		{
			for (TSharedPtr<SLevelViewport> LevelViewport : LevelEditor->GetViewports())
			{
				if (LevelViewport.IsValid())
				{
					if (TSharedPtr<FEditorViewportClient> Viewport = LevelViewport->GetViewportClient())
					{
						if (FMouseDeltaTracker* DeltaTracker = Viewport->GetMouseDeltaTracker())
						{
							auto WidgetMode = DeltaTracker->GetTrackingWidgetMode();
							if (((int32)WidgetMode > (int32)UE::Widget::EWidgetMode::WM_None) && ((int32)WidgetMode < (int32)UE::Widget::EWidgetMode::WM_Max))
							{
								bDragging = bDragging || !DeltaTracker->GetRawDelta().IsNearlyZero();
							}
						}
					}
				}
			}
		}
	}
#endif
	return bDragging && FSlateApplication::Get().GetPressedMouseButtons().Contains(EKeys::LeftMouseButton);
}

int32 UCityKitElementUtils::GetBlueprintMaximumLoopIterationCount()
{
	return IsValid(GEngine) ? GEngine->MaximumLoopIterationCount : -1;
}

UObject* UCityKitElementUtils::GetMutableClassConfig(UClass* ConfigClass)
{
	UObject* Object {nullptr};
	if (IsValid(ConfigClass))
	{
		Object = ConfigClass->ClassDefaultObject;
		Object->LoadConfig();
	}
	return Object;
}

void UCityKitElementUtils::SaveConfigObject(UObject* ConfigObject, bool bClearDirtyFlag)
{
	if (IsValid(ConfigObject) && (ConfigObject->GetClass()->ClassDefaultObject == ConfigObject))
	{
		ConfigObject->SaveConfig();
		if (bClearDirtyFlag)
		{
			ConfigObject->GetPackage()->ClearDirtyFlag();
		}
	}
}

///////////////////////////////////////////////////////////////////////////////////////////////////

void FCityKitElementEdge::AddPoint(const FVector& Location, const FQuat& Rotation, const FVector& Scale, bool bLinear)
{
	UCitySplineAlgorithms::SplineCurves_AddPoint(SplineCurve, Location, Rotation, Scale, bLinear);
}

bool FCityKitElementEdge::operator==(const FCityKitElementEdge& RHS) const
{
	return (Owner == RHS.Owner) && (Id == RHS.Id);
}

bool FCityKitElementEdge::operator==(const struct FCityKitElementEdgeRef& RHS) const
{
	return (Owner == RHS.Owner) && (Id == RHS.Id);
}

bool FCityKitElementEdgeRef::IsValid() const
{
	return ::IsValid(Owner) && !Id.IsNone();
}

FCityKitElementEdge* FCityKitElementEdgeRef::Get() const
{
	FCityKitElementEdge* TheEdge = nullptr;
	
	if (IsValid())
	{
		if (UCityKitElementComponent* Comp = Owner->FindComponentByClass<UCityKitElementComponent>())
		{
			if (!Comp->bUseOwningActorTraits)
			{
				for (auto& Edge : Comp->ElementEdges)
				{
					if (Edge.Id == Id)
					{
						TheEdge = &Edge;
						break;
					}
				}
			}
		}

		if (TheEdge == nullptr)
		{
			/// @TODO: Error: not supported pathway
		}
	}

	return TheEdge;
}

bool FCityKitElementEdgeRef::operator==(const FCityKitElementEdge& RHS) const
{
	return (Owner == RHS.Owner) && (Id == RHS.Id);
}

bool FCityKitElementEdgeRef::operator==(const FCityKitElementEdgeRef& RHS) const
{
	return (Owner == RHS.Owner) && (Id == RHS.Id);
}

bool FCityKitElementPoint::operator==(const FCityKitElementPoint& RHS) const
{
	return (Owner == RHS.Owner) && (Id == RHS.Id);
}

FCityKitElementEdgeRef UCityKitElementUtils::MakeEdgeReference(const struct FCityKitElementEdge& InEdge)
{
	return FCityKitElementEdgeRef(InEdge);
}

void UCityKitElementUtils::ResolveEdgeReference(FCityKitElementEdgeRef Reference, bool& bValid, struct FCityKitElementEdge& OutEdge)
{
	bValid = false;
	if (FCityKitElementEdge* EdgeRef = Reference.Get())
	{
		bValid = true;
		OutEdge = *EdgeRef;
	}

	if (!bValid)
	{
		OutEdge = FCityKitElementEdge();
	}
}

void UCityKitElementUtils::AddPointToElementEdge(struct FCityKitElementEdge& InEdge, const FVector& Location, const FQuat& Rotation, const FVector& Scale, bool bLinear)
{
	UCitySplineAlgorithms::SplineCurves_AddPoint(InEdge.SplineCurve, Location, Rotation, Scale, bLinear);
}

void UCityKitElementUtils::AssignElementEdgeToSpline(const struct FCityKitElementEdge& Edge, class USplineComponent* Spline)
{
	if (IsValid(Spline))
	{
		if (IsValid(Edge.Spline))
		{
			Spline->SplineCurves = Edge.Spline->SplineCurves;
			Spline->SetComponentToWorld(Edge.Spline->GetComponentToWorld());
		}
		else
		{
			Spline->SplineCurves = Edge.SplineCurve;
			Spline->SetComponentToWorld(Edge.SplineCurveToWorldTransform);
		}
		Spline->UpdateSpline();
	}
}

bool UCityKitElementUtils::FindMatchingEdge(const TArray<struct FCityKitElementEdge>& Edges, AActor* Actor, FName Id, struct FCityKitElementEdge& OutEdge)
{
	bool bFound = false;

	OutEdge = FCityKitElementEdge();
	for (const auto& Edge : Edges)
	{
		if ((Edge.Owner == Actor) && ((Id == NAME_None) || (Edge.Id == Id)))
		{
			OutEdge = Edge;
			bFound = true;
			break;
		}
	}

	return bFound;
}

 bool UCityKitElementUtils::FindMatchingEdgeFromReference(
	const TArray<struct FCityKitElementEdge>& Edges, 
	FCityKitElementEdgeRef Reference, 
	struct FCityKitElementEdge& OutEdge)
 {
	bool bFound = false;

	OutEdge = FCityKitElementEdge();
	for (const auto& Edge : Edges)
	{
		if ((Edge.Owner == Reference.Owner) && ((Reference.Id == NAME_None) || (Edge.Id == Reference.Id)))
		{
			OutEdge = Edge;
			bFound = true;
			break;
		}
	}

	return bFound;
 }

 bool UCityKitElementUtils::FindMatchingEdgeReference(
	const TArray<struct FCityKitElementEdgeRef>& References, 
	FCityKitElementEdgeRef Reference,
	int32& OutIndex)
 {
	bool bFound = false;
	OutIndex = INDEX_NONE;

	for (int32 Idx = 0; Idx < References.Num(); Idx += 1)
	{
		const FCityKitElementEdgeRef& Ref = References[Idx];
		if (Ref == Reference)
		{
			bFound = true;
			OutIndex = Idx;
			break;
		}
	}
	return bFound;
 }

void UCityKitElementUtils::AutoExpandEdgeLoop(
	const UObject* WorldContext, 
	FAutoExpandEdgeLoopParams Params, 
	const TArray<FCityKitElementEdge>& InEdges, 
	TArray<FCityKitElementEdge>& OutFoundEdges)
{
	OutFoundEdges.Empty();
	if (!IsValid(WorldContext) || (InEdges.Num() == 0) || (Params.SphereTraceRadius <= 0.0f))
	{
		return;
	}

	const TArray<TEnumAsByte<EObjectTypeQuery> > ObjectTypes { 
		UEngineTypes::ConvertToObjectType(ECollisionChannel::ECC_WorldStatic),
		UEngineTypes::ConvertToObjectType(ECollisionChannel::ECC_WorldDynamic),
	};

	TArray<FCityKitElementEdge> EdgesToTrace = InEdges;
	const float TraceLenSq = Params.SphereTraceRadius * Params.SphereTraceRadius;

	while (EdgesToTrace.Num() > 0)
	{
		FCityKitElementEdge CurrentEdge = EdgesToTrace[0];
		EdgesToTrace.RemoveAtSwap(0);

		if (CurrentEdge.SplineCurve.Position.Points.Num() == 0)
		{
			continue;
		}
		TArray<FVector, TFixedAllocator<2>> TestPoints = {
			CurrentEdge.SplineCurveToWorldTransform.TransformPosition(CurrentEdge.SplineCurve.Position.Points[0].OutVal),
			CurrentEdge.SplineCurveToWorldTransform.TransformPosition(CurrentEdge.SplineCurve.Position.Points.Last().OutVal),
		};

		for (const FVector& TestPoint : TestPoints)
		{
			TArray<AActor*> ActorsToIgnore;
			TArray<FHitResult> OutHits;
			UKismetSystemLibrary::SphereTraceMultiForObjects(WorldContext, TestPoint, TestPoint, Params.SphereTraceRadius, ObjectTypes, /* Trace Complex? */ false,
					ActorsToIgnore, EDrawDebugTrace::None, OutHits, /* Ignore Self? */ true);

			for (const FHitResult& Hit : OutHits)
			{
				TArray<FCityKitElementEdge> ActorEdges;
				UCityKitElementUtils::CityKitElement_GetEdges(Hit.GetActor(), Params.EdgeFilter, ActorEdges);
				for (const FCityKitElementEdge& ActorEdge : ActorEdges)
				{
					if (ActorEdge.SplineCurve.Position.Points.Num() == 0)
					{
						continue;
					}
					FVector Start = ActorEdge.SplineCurveToWorldTransform.TransformPosition(ActorEdge.SplineCurve.Position.Points[0].OutVal);
					FVector End = ActorEdge.SplineCurveToWorldTransform.TransformPosition(ActorEdge.SplineCurve.Position.Points.Last().OutVal);

					if (((Start - TestPoint).SquaredLength() <= TraceLenSq) || ((End - TestPoint).SquaredLength() <= TraceLenSq))
					{
						FCityKitElementEdge DummyEdge;
						if (!UCityKitElementUtils::FindMatchingEdge(InEdges, ActorEdge.Owner, ActorEdge.Id, DummyEdge) && 
								!UCityKitElementUtils::FindMatchingEdge(OutFoundEdges, ActorEdge.Owner, ActorEdge.Id, DummyEdge) &&
								!UCityKitElementUtils::FindMatchingEdge(EdgesToTrace, ActorEdge.Owner, ActorEdge.Id, DummyEdge))
						{
							OutFoundEdges.Add(ActorEdge);
							EdgesToTrace.Add(ActorEdge);
						}
					}
				}
			}
		}
	}
}

void UCityKitElementUtils::CalculateEdgeAlongPolylinePath(
	const TArray<FTransform>& LocalSweepPath, 
	UCurveFloat* SweepShape, 
	float Scale, 
	bool bAlongMax, 
	FCityKitElementEdge& OutEdge,
	bool bFlatten,
	const FCleanupSplineParams* OverrideCleanupParams,
	const FSelfIntersectionParams* OverrideSelfIntersectionParams,
	bool bIsClosedLoop)
{
	OutEdge.SplineCurve = FSplineCurves();

	float SampleTime = 0.0f;
	float SampleHeight = 0.0f;

	if (IsValid(SweepShape))
	{
		double MinTime, MaxTime;
		SweepShape->GetTimeRange(MinTime, MaxTime);
		SampleTime = bAlongMax ? MaxTime : MinTime;
		SampleHeight = SweepShape->FloatCurve.Eval(SampleTime);
		if (bFlatten)
		{
			SampleHeight = 0.0f;
		}
	}
	
#if 0
	FTransform SweepStart {FTransform::Identity}, SweepEnd {FTransform::Identity};
	if (LocalSweepPath.Num() > 0)
	{
		SweepStart = LocalSweepPath[0];
		SweepEnd = LocalSweepPath.Last();
	}
	FPlane StartCutPlane = FPlane(SweepStart.GetLocation(), SweepStart.GetUnitAxis(EAxis::X));
    FPlane EndCutPlane = FPlane(SweepEnd.GetLocation(), SweepEnd.GetUnitAxis(EAxis::X));
#endif

	const FVector LocalPoint = Scale * (FVector::RightVector * SampleTime + FVector::UpVector * SampleHeight);
	TOptional<FVector> LastPoint;
	TOptional<FVector> LastCenter;
	FVector FirstPoint {FVector::ZeroVector};
	for (int32 Idx = 0; Idx < LocalSweepPath.Num(); Idx += 1)
	{
		const FTransform& SweepXform = LocalSweepPath[Idx];
		FVector CenterPoint = SweepXform.GetTranslation();
		FVector Point = SweepXform.TransformPosition(LocalPoint);
		bool bAddThisPoint = true;
		if (!LastPoint.IsSet())
		{
			FirstPoint = Point;
		}
		else
		{
			bool bNearStart = (FVector::Dist(CenterPoint, LocalSweepPath[0].GetLocation()) < 100.0f);
			bool bNearEnd = (FVector::Dist(CenterPoint, LocalSweepPath.Last().GetLocation()) < 100.0f);

			// This isn't perfect, but addresses some issues with the spline points going weird at the ends of a spline as we sample.
			if (LastCenter.IsSet() && 
					((Idx != 0) && (Idx < LocalSweepPath.Num() - 1)) &&
					(bNearStart || bNearEnd))
			{
				FVector Travel = (Point - *LastPoint).GetUnsafeNormal();
				FVector CenterTravel = (CenterPoint - *LastCenter).GetUnsafeNormal();
				bAddThisPoint = (FVector::DotProduct(CenterTravel, Travel) > 0.0f);
#if 0
				if (bNearStart)
				{
					bAddThisPoint = bAddThisPoint && (StartCutPlane.PlaneDot(Point) >= 0.0f);
				}
				if (bNearEnd)
				{
					bAddThisPoint = bAddThisPoint && (EndCutPlane.PlaneDot(Point) <= 0.0f);
				}
#endif
			}
		}

		LastCenter = CenterPoint;

		if (bAddThisPoint)
		{
			LastPoint = Point;
			OutEdge.AddPoint(Point, SweepXform.GetRotation());
		}
	}

	if (OutEdge.SplineCurve.Position.Points.Num() > 2)
	{
		// It's possible the swept edge is self-intersecting. Try and fix that up.
		FCleanupSplineParams CleanupParams;
		if (OverrideCleanupParams)
		{
			CleanupParams = *OverrideCleanupParams;
		}
		else
		{
			CleanupParams.bRemoveRedundantLinearPoints = true;
			CleanupParams.LinearPointDeflectionThreshold = 0.8f;
		}

		FSelfIntersectionParams FixupParams;
		if (OverrideSelfIntersectionParams)
		{
			FixupParams = *OverrideSelfIntersectionParams;
		}
		else
		{
			FixupParams.ZHeightThreshold = 300.0f;
		}

		FSplineSpitShineCleanupParameters SpitShineParams;
		SpitShineParams.bAutoCloseLoop = true;
		SpitShineParams.CleanupParams = CleanupParams;
		SpitShineParams.CleanupParams.bCollapseNearbyPoints = true;
		SpitShineParams.CleanupParams.CollapseRadius = 8.0f;
		SpitShineParams.IntersectionParams = FixupParams;
		SpitShineParams.bAutoCloseLoop = false;
		UCitySplineAlgorithms::SpitShineMySplineCurves(OutEdge.SplineCurve, SpitShineParams);
	}
}

bool UCityKitElementUtils::FindMatchingPoint(const TArray<struct FCityKitElementPoint>& Points, AActor* Actor, FName Id, struct FCityKitElementPoint& OutPoint)
{
	bool bFound = false;

	OutPoint = FCityKitElementPoint();
	for (const auto& Point : Points)
	{
		if ((Point.Owner == Actor) && ((Id == NAME_None) || (Point.Id == Id)))
		{
			OutPoint = Point;
			bFound = true;
			break;
		}
	}

	return bFound;
}

void UCityKitElementUtils::AssignActorsToCityFolderPath(TArray<AActor*> Actors)
{
#if WITH_EDITOR
	/// @TODO: Make this configurable by the user?
	for (AActor* Actor : Actors)
	{
		if (IsValid(Actor) && (Actor->GetFolderPath() == NAME_None))
		{
			FString Path = TEXT("City");
			FCityKitElementProperties Props = TryGetCityKitElementProperties(Actor);
			if (Props.bValidElement)
			{
				if (Props.bIsRoad || Props.bIsRoadProp)
				{
					Path += TEXT("/Roads");
				}
				else if (Props.bIsBuilding)
				{
					Path += TEXT("/Structures");
				}
				else if (Props.bIsBoundary)
				{
					Path += TEXT("/Lots");
				}
				else if (Props.bIsPlaceholder)
				{
					Path += TEXT("/Preview");
				}
			}
			if (Actor->IsA<ACityKitBase>())
			{
				Path += TEXT("/Kits");
			}
			Actor->SetFolderPath(FName(*Path));
		}
	}
#endif
}

///////////////////////////////////////////////////////////////////////////////////////////////////
