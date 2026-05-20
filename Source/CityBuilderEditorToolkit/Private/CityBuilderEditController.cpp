// Copyright 2023 WorldBLD. All rights reserved. 

#include "CityBuilderEditController.h"

#include "CityEditorToolkit.h"
#include "CityKitElementUtils.h"
#include "CityBuilderToolPaletteWidget.h"

#include "Engine/Selection.h"
#include "GameFramework/Actor.h"
#include "Subsystems/EditorActorSubsystem.h"
#include "LevelEditor.h"
#include "LevelEditorViewport.h"
#include "SLevelViewport.h"
#include "Modules/ModuleManager.h"

///////////////////////////////////////////////////////////////////////////////////////////////////

void UCityBuilderEditController::ToolBegin_Implementation()
{
	bHasBegun = true;
	ToolActivate();
}

void UCityBuilderEditController::ToolActivate_Implementation()
{
	bIsActive = true;
	SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	
	// Force focus to this controller.
	SetIsFocusable(true);
	if (GetCachedWidget() != nullptr)
	{
		FSlateApplication::Get().SetKeyboardFocus(GetCachedWidget());
	}
}

void UCityBuilderEditController::RenderInView(const FSceneView* View, FViewport* Viewport, FPrimitiveDrawInterface* PDI)
{
	FPrimitiveDrawWrapper Renderer;
	Renderer.PDI = PDI;

	PDI->SetHitProxy(nullptr);
	ToolRender(Renderer);
	PDI->SetHitProxy(nullptr);
}

void UCityBuilderEditController::ToolResign_Implementation()
{
	SetVisibility(ESlateVisibility::Hidden);
	bIsActive = false;
	CleanupSelection();
}

void UCityBuilderEditController::CleanupSelection()
{
	USelection* EditorSelections = GEditor->GetSelectedActors();
	if (IsValid(ActiveBrushActor) && EditorSelections->IsSelected(ActiveBrushActor))
	{
		EditorSelections->Deselect(ActiveBrushActor);
	}
}

void UCityBuilderEditController::TryExitTool_Implementation(bool bForceEnd)
{
	ToolExit(bForceEnd);
}

void UCityBuilderEditController::ToolExit_Implementation(bool bForceEnd)
{
	bHasBegun = false;
	if (UCityBuilderEdMode* EdMode = UCityBuilderEdMode::GetCityBuilderEdMode())
	{
		EdMode->PopEditController(this);
	}

	CleanupSelection();
	if (IsValid(ActiveBrushActor))
	{
		UCityKitElementUtils::CityKitElement_DemolishAndDestroy(ActiveBrushActor);
		OnBrushActorDestroyed(ActiveBrushActor);
		ActiveBrushActor = nullptr;
	}
}

bool UCityBuilderEditController::AddToEditorLevelViewport()
{
	bool bSuccess = false;

	// SEE: https://forums.unrealengine.com/t/how-to-draw-hud-in-editor/58807
	FLevelEditorModule& LevelEditor = FModuleManager::GetModuleChecked<FLevelEditorModule>(TEXT("LevelEditor"));
    
    TWeakPtr<ILevelEditor> Editor = LevelEditor.GetLevelEditorInstance();
    TSharedPtr<ILevelEditor> PinnedEditor(Editor.Pin());
    
    if (PinnedEditor.IsValid())
    {
		if (TSharedPtr<SLevelViewport> ActiveViewport = PinnedEditor->GetActiveViewportInterface())
		{
			TSharedPtr<SViewport> ViewportWidget = ActiveViewport->GetViewportWidget().Pin();
			if (FChildren* Children = ViewportWidget->GetChildren())
			{
				for (int32 Idx = 0; Idx < Children->Num(); Idx += 1)
				{
					TSharedPtr<SWidget> Child = Children->GetChildAt(Idx);
					if (Child->GetType() == TEXT("SOverlay"))
					{
						TSharedPtr<SOverlay> Overlay = StaticCastSharedPtr<SOverlay>(Child);
						// Add the widget to the overlay.
						Overlay->AddSlot()
							.VAlign(VAlign_Fill)
							.HAlign(HAlign_Fill)
							[
								TakeWidget()
							];
						bSuccess = true;
						break;
					}
				}
			}        
		}
    }

	return bSuccess;
}

void UCityBuilderEditController::RemoveFromEditorLevelViewport()
{
	// SEE: https://forums.unrealengine.com/t/how-to-draw-hud-in-editor/58807
	FLevelEditorModule& LevelEditor = FModuleManager::GetModuleChecked<FLevelEditorModule>(TEXT("LevelEditor"));
    
    TWeakPtr<ILevelEditor> Editor = LevelEditor.GetLevelEditorInstance();
    TSharedPtr<ILevelEditor> PinnedEditor(Editor.Pin());
    
    if (PinnedEditor.IsValid())
    {
		if (TSharedPtr<SLevelViewport> ActiveViewport = PinnedEditor->GetActiveViewportInterface())
		{
			TSharedPtr<SViewport> ViewportWidget = ActiveViewport->GetViewportWidget().Pin();
			if (FChildren* Children = ViewportWidget->GetChildren())
			{
				for (int32 Idx = 0; Idx < Children->Num(); Idx += 1)
				{
					TSharedPtr<SWidget> Child = Children->GetChildAt(Idx);
					if (Child->GetType() == TEXT("SOverlay"))
					{
						TSharedPtr<SOverlay> Overlay = StaticCastSharedPtr<SOverlay>(Child);
						Overlay->RemoveSlot(TakeWidget());
						break;
					}
				}
			}        
		}
    }
}

bool UCityBuilderEditController::ForceEditorSelectionToActiveBrushActor()
{
	if (bForceSelectionGuard || !bIsActive)
	{
		return false;
	}

	bForceSelectionGuard = true;
	USelection* EditorSelections = GEditor->GetSelectedActors();
	bool bHandled = false;
	if (IsValid(ActiveBrushActor) && (!EditorSelections->IsSelected(ActiveBrushActor) || (EditorSelections->CountSelections<AActor>() != 1)))
	{
		GEditor->SelectNone(/* Note Change? */ true, /* Deselect BSPs Surfaces? */ true);
		if (bActiveBrushIsForceSelected)
		{
			GEditor->SelectActor(ActiveBrushActor, /* Selected? */ true, /* Notify? */ true, /* Select Even if Hidden? */ true);
			ActiveBrushActor->OnDestroyed.AddUniqueDynamic(this, &UCityBuilderEditController::OnBrushActorDestroyed);
			bHandled = true;
		}
	}
	bForceSelectionGuard = false;
	return bHandled;
}

void UCityBuilderEditController::OnActorSelectionSetChanged()
{
	USelection* EditorSelections = GEditor->GetSelectedActors();
	TArray<UObject*> SelectedObjects;
	EditorSelections->GetSelectedObjects(AActor::StaticClass(), SelectedObjects);

	// Cleanup dead tracked actors
	for (int32 Idx = 0; Idx < TrackedSelections.Num(); Idx += 1)
	{
		if (!TrackedSelections[Idx].IsValid())
		{
			TrackedSelections.RemoveAtSwap(Idx);
			Idx -= 1;
		}
	}

	using FWeakActorSet = TSet<TWeakObjectPtr<AActor>>;
	TArray<TWeakObjectPtr<AActor>> CurrentSelections;
	for (UObject* Object : SelectedObjects)
	{
		CurrentSelections.Add((AActor*)Object);
	}

	TArray<TWeakObjectPtr<AActor>> NewSelections = FWeakActorSet(CurrentSelections).Difference(FWeakActorSet(TrackedSelections)).Array();
	TArray<TWeakObjectPtr<AActor>> RemovedSelections = FWeakActorSet(TrackedSelections).Difference(FWeakActorSet(CurrentSelections)).Array();
	TArray<AActor*> StrongNewSelections;
	TArray<AActor*> StrongRemovedSelections;
	TArray<AActor*> StrongCurrentSelections;

	auto ToStrongArray = [](const TArray<TWeakObjectPtr<AActor>>& WeakArray, TArray<AActor*>& OutStrongArray)
	{
		for (auto Item : WeakArray)
		{
			OutStrongArray.Add(Item.Get());
		}
	};

	ToStrongArray(NewSelections, StrongNewSelections);
	ToStrongArray(RemovedSelections, StrongRemovedSelections);
	ToStrongArray(CurrentSelections, StrongCurrentSelections);

	ToolActorSelectionChanged(StrongNewSelections, StrongRemovedSelections, StrongCurrentSelections);

	if (UCityBuilderEdMode* EdMode = UCityBuilderEdMode::GetCityBuilderEdMode())
	{
		if (UCityBuilderToolPaletteWidget* ToolPalette = EdMode->GetActiveToolPalette())
		{
			ToolPalette->ToolPaletteActorSelectionChanged(this, StrongNewSelections, 
					StrongRemovedSelections, StrongCurrentSelections);
		}
	}
}

void UCityBuilderEditController::OnBrushActorDestroyed(AActor* DestroyedActor)
{
	CleanupSelection();
}

bool UCityBuilderEditController::EditorViewportHasFocus()
{
	return GCurrentLevelEditingViewportClient ? GCurrentLevelEditingViewportClient->Viewport->HasFocus() : false;
}

UEditorActorSubsystem* UCityBuilderEditController::InternalGetEditorActorSubsystem() const
{
	return GEditor->GetEditorSubsystem<UEditorActorSubsystem>();
}

///////////////////////////////////////////////////////////////////////////////////////////////////
