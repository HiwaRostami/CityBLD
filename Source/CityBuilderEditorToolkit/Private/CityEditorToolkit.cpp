// Copyright 2023 WorldBLD. All rights reserved.

#include "CityEditorToolkit.h"
#include "CityBuilderEditController.h"
#include "CityBuilderMainWidget.h"
#include "CityBuilderToolButtonWidget.h"
#include "CityBuilderToolPaletteWidget.h"
#include "DefaultEditController.h"

#include "CityKitBase.h"
#include "CityBuilderEditorToolkitModule.h"
#include "CityKitElementUtils.h"

#include "Toolkits/ToolkitManager.h"
#include "EditorModeManager.h"
#include "EditorUtilityWidget.h"
#include "Blueprint/WidgetTree.h"
#include "Widgets/DeclarativeSyntaxSupport.h"
#include "Widgets/Docking/SDockTab.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SNullWidget.h"
#include "LevelEditor.h"
#include "LevelEditorSubsystem.h"
#include "LevelEditorViewport.h"
#include "SLevelViewport.h"
#include "InteractiveToolManager.h"
#include "Engine/Selection.h"
#include "Editor/Transbuffer.h"
#include "Subsystems/EditorActorSubsystem.h"

#include "Framework/Docking/SDockingTabStack.h" // Private Slate class used for toggling sidebar state of our tab
#include "Framework/Docking/SDockingArea.h"

///////////////////////////////////////////////////////////////////////////////////////////////////

#define LOCTEXT_NAMESPACE "CityEditorToolkit"

///////////////////////////////////////////////////////////////////////////////////////////////////

class FCityBuilderSelectModeWidgetHelper;
const FEditorModeID UCityBuilderEdMode::EditorModeID(TEXT("CityBuilderEditorMode"));

DEFINE_LOG_CATEGORY(LogCityBuildEditor);

///////////////////////////////////////////////////////////////////////////////////////////////////

// SEE: DefaultEdMode.cpp
class FCityBuilderSelectModeWidgetHelper : public FLegacyEdModeWidgetHelper
{
	using Super = FLegacyEdModeWidgetHelper;
public:
	virtual bool AllowWidgetMove() override;
	virtual bool CanCycleWidgetMode() const override;
	virtual bool ShowModeWidgets() const override;
	virtual bool ShouldDrawWidget() const override;
	virtual bool UsesTransformWidget() const override;
	virtual bool UsesTransformWidget(UE::Widget::EWidgetMode CheckMode) const override;
	virtual bool UsesPropertyWidgets() const override;

	virtual void ActorSelectionChangeNotify() override; // testing only

	UCityBuilderEditController* GetActiveController() const;
};

///////////////////////////////////////////////////////////////////////////////////////////////////

UCityBuilderEdMode::UCityBuilderEdMode()
{
	bool bIsBlueprintTemplate = GetClass()->GetName().Contains("SKEL_");
    Info = FEditorModeInfo(
        bIsBlueprintTemplate ? FEditorModeID(TEXT("CityBuilderEditorMode_Dummy")) : EditorModeID,
		NSLOCTEXT("CityEditorToolkit", "DisplayName", "City Builder"),
		FSlateIcon("CityBLD", "CityBLD.ToolIcon"),
		/* Visibility */ !bIsBlueprintTemplate,
		/* PriorityOrder */ 5001 // Picked semi-randomly
    );

	DefaultToolClass = UDefaultEditController::StaticClass();
}

bool UCityBuilderEdMode::IsThisEdModeActive() const
{
	return Toolkit != nullptr;
}

UCityBuilderEdMode* UCityBuilderEdMode::GetCityBuilderEdMode()
{
	return Cast<UCityBuilderEdMode>(GLevelEditorModeTools().GetActiveScriptableMode(UCityBuilderEdMode::EditorModeID));
}

UCityBuilderToolPaletteWidget* UCityBuilderEdMode::GetToolPaletteByClass(TSubclassOf<UCityBuilderToolPaletteWidget> ToolClass)
{
	UCityBuilderToolPaletteWidget* Tool = nullptr;

	for (UUserWidget* ToolWidget : CustomTools)
	{
		if (IsValid(ToolWidget) && ToolWidget->IsA(ToolClass))
		{
			Tool = Cast<UCityBuilderToolPaletteWidget>(ToolWidget);
		}
	}

	return Tool;
}

UCityBuilderToolPaletteWidget* UCityBuilderEdMode::GetActiveToolPalette()
{
	UCityBuilderToolPaletteWidget* Palette = nullptr;

	if (UCityBuilderMainWidget* MainWidget = Cast<UCityBuilderMainWidget>(FocusInlineWidget))
	{
		Palette = MainWidget->GetActiveTool();
	}

	return Palette;
}

TArray<UCityBuilderToolPaletteWidget*> UCityBuilderEdMode::GetAvailableToolPalettes()
{
	TArray<UCityBuilderToolPaletteWidget*> Palettes;

	for (UUserWidget* ToolWidget : CustomTools)
	{
		if (IsValid(ToolWidget))
		{
			Palettes.Add(Cast<UCityBuilderToolPaletteWidget>(ToolWidget));
		}
	}

	return Palettes;
}

void UCityBuilderEdMode::SwitchToToolPaletteByClass(TSubclassOf<UCityBuilderToolPaletteWidget> ToolClass)
{
	if (UCityBuilderToolPaletteWidget* Palette = GetToolPaletteByClass(ToolClass))
	{
		if (UCityBuilderMainWidget* MainWidget = Cast<UCityBuilderMainWidget>(FocusInlineWidget))
		{
			MainWidget->SetActiveTool(Palette->ToolId);
		}
	}
}

void UCityBuilderEdMode::SwitchToToolPalette(UCityBuilderToolPaletteWidget* Palette, bool bForceFocused)
{
	if (IsValid(Palette))
	{
		if (UCityBuilderMainWidget* MainWidget = Cast<UCityBuilderMainWidget>(FocusInlineWidget))
		{
			MainWidget->SetActiveTool(Palette->ToolId);
			if (bForceFocused)
			{
				TryOpenPrimaryTabSidebarDrawer();
			}
		}
	}
}

void UCityBuilderEdMode::TryOpenPrimaryTabSidebarDrawer() const
{
	if (Toolkit.IsValid() && IsPrimaryTabInSidebar())
	{
		TSharedPtr<SDockTab> PrimaryTab = StaticCastSharedPtr<FCityBuilderEdModeToolkit>(Toolkit)->GetPrimaryTab();
		if (PrimaryTab.IsValid())
		{
			PrimaryTab->GetParentDockTabStack()->GetDockArea()->TryOpenSidebarDrawer(PrimaryTab.ToSharedRef());
		}
	}
}

void UCityBuilderToolPaletteWidget::ToolMakeForemostPalette(bool bForceFocused)
{
	if (IsValid(EdMode))
	{
		EdMode->SwitchToToolPalette(this, bForceFocused);
	}
}

bool UCityBuilderEdMode::UsesToolkits() const
{
	return true;
}

bool UCityBuilderEdMode::InputKey(FEditorViewportClient* ViewportClient, FViewport* Viewport, FKey Key, EInputEvent Event)
{
	if (UCityBuilderEditController* Controller = GetActiveEditController())
	{
		if (Controller->PressingEscapeTriggersExit() && (Key == EKeys::Escape) && (Event == EInputEvent::IE_Pressed))
		{
			Controller->TryExitTool(/* Force? */ false);
			return true;
		}

		FModifierKeysState ModifierState = FSlateApplication::Get().GetModifierKeys();
		
		if (((Key == EKeys::MouseScrollDown) || (Key == EKeys::MouseScrollUp)) && 
				(Event == EInputEvent::IE_Pressed) && Controller->ConsumesMouseScroll())
		{
			Controller->ToolMouseScroll((Key == EKeys::MouseScrollDown) ? -1.0f : 1.0f, ModifierState.IsControlDown(), ModifierState.IsAltDown(), ModifierState.IsShiftDown());
			return true;
		}

		if ((Key == EKeys::LeftMouseButton) || (Key == EKeys::MiddleMouseButton) || (Key == EKeys::RightMouseButton))
		{
			int32 MouseIndex = (Key == EKeys::LeftMouseButton) ? 0 : ((Key == EKeys::MiddleMouseButton) ? 1 : 2);
			bool bPassivelyConsumes = false;
			if (Controller->ConsumesMouseClick(MouseIndex, bPassivelyConsumes) || bPassivelyConsumes)
			{
				Controller->ToolMouseClick(MouseIndex, Event == EInputEvent::IE_Pressed);
				return !bPassivelyConsumes;
			}
		}

		for (const FKeyHandlingSpec& KeySpec : Controller->InterceptedKeyEvents)
		{
			if ((Key == KeySpec.InterceptedKey) && (Event != EInputEvent::IE_Repeat))
			{
				Controller->ToolKeyEvent(Key, Event == EInputEvent::IE_Pressed,
						ModifierState.IsControlDown(), ModifierState.IsAltDown(), ModifierState.IsShiftDown());
				if (KeySpec.bConsumesKey)
				{
					return true;
				}
			}
		}
	}

	return ILegacyEdModeViewportInterface::InputKey(ViewportClient, Viewport, Key, Event);
}

TSharedRef<FLegacyEdModeWidgetHelper> UCityBuilderEdMode::CreateWidgetHelper()
{
	return MakeShared<FCityBuilderSelectModeWidgetHelper>();
}

void UCityBuilderEdMode::CreateToolkit()
{
    TSharedPtr<FCityBuilderEdModeToolkit> CityToolkit = MakeShareable(new FCityBuilderEdModeToolkit);
    CityToolkit->EditModeRef = this;

    check(!Toolkit.IsValid());
    Toolkit = CityToolkit;

    TryConstructInlineContent(/* Force? */ true);

	// Listen for if key blueprints recompile.

	TArray<UBlueprint*> Blueprints = {
		UBlueprint::GetBlueprintFromClass(GetClass()),
	};

	if (IsValid(FocusInlineWidget))
	{
		Blueprints.AddUnique(UBlueprint::GetBlueprintFromClass(FocusInlineWidget->GetClass()));
		if (UCityBuilderMainWidget* MainWidget = Cast<UCityBuilderMainWidget>(FocusInlineWidget))
		{
			Blueprints.AddUnique(UBlueprint::GetBlueprintFromClass(MainWidget->ButtonWidgetClass));
		}
	}

	for (UUserWidget* Tool : CustomTools)
	{
		if (IsValid(Tool))
		{
			Blueprints.AddUnique(UBlueprint::GetBlueprintFromClass(Tool->GetClass()));
		}
	}

	for (UBlueprint* Blueprint : Blueprints)
	{
		if (IsValid(Blueprint))
		{
			Blueprint->OnCompiled().AddUObject(this, &UCityBuilderEdMode::RegenerateContents);
		}
	}

#if 0
	InstallDefaultSelectionTool();
#endif

	FCityBuilderEditorToolkitModule& ToolkitModule = FModuleManager::LoadModuleChecked<FCityBuilderEditorToolkitModule>("CityBuilderEditorToolkit");
	ToolkitModule.OnAvailableCityKitBundlesChanged.AddUObject(this, &UCityBuilderEdMode::OnKitBundlesChanged);
	// Synchronize the kit bundles that are loaded by the module.
	OnKitBundlesChanged();

	if (UCityBuilderEdModeLicenseSettings* LicSettings = Cast<UCityBuilderEdModeLicenseSettings>(
			UCityBuilderEdModeLicenseSettings::StaticClass()->ClassDefaultObject))
	{
		LicSettings->OnLicenseChanged.AddUniqueDynamic(this, &UCityBuilderEdMode::OnLicSettingsChanged);
	}

	if (UCityBuilderMainWidget* MainWidget = Cast<UCityBuilderMainWidget>(FocusInlineWidget))
	{
		MainWidget->MakeFirstEnabledPaletteActive();
	}
}

bool UCityBuilderEdMode::IsLicensed() const
{
		return (UCityKitEditorUtils::CheckLicenseStatus() == ECityBldLicenseState::Licensed || UCityKitEditorUtils::CheckLicenseStatus() == ECityBldLicenseState::Trial);
}

void UCityBuilderEdModeLicenseSettings::PostEditChangeProperty(struct FPropertyChangedEvent& PropertyChangedEvent)
{
	Super::PostEditChangeProperty(PropertyChangedEvent);
	OnLicenseChanged.Broadcast(this, LicenseFile);
}

void UCityBuilderEdModeLicenseSettings::ResetLicense()
{
	LicenseFile.FilePath = TEXT("");
	UCityKitElementUtils::SaveConfigObject(this);
	OnLicenseChanged.Broadcast(this, LicenseFile);
}

void UCityBuilderEdMode::OnLicSettingsChanged(class UCityBuilderEdModeLicenseSettings* Settings, const FFilePath& FilePath)
{
	PostLicSettingsChanged();
}

void UCityBuilderEdMode::PostLicSettingsChanged()
{
	InstallDefaultSelectionTool();

	if (UCityBuilderMainWidget* MainWidget = Cast<UCityBuilderMainWidget>(FocusInlineWidget))
	{
		MainWidget->OnLoadedCityKitsChanged(this);
		MainWidget->MakeFirstEnabledPaletteActive();
	}
}

void UCityBuilderEdMode::OnKitBundlesChanged()
{
	FCityBuilderEditorToolkitModule& ToolkitModule = FModuleManager::LoadModuleChecked<FCityBuilderEditorToolkitModule>("CityBuilderEditorToolkit");
	TArray<UCityKitBundle*> NewAvailableBundles;
	for (TWeakObjectPtr<UCityKitBundle> WeakBundle : ToolkitModule.AvailableCityKitBundles)
	{
		if (WeakBundle.IsValid())
		{
			NewAvailableBundles.AddUnique(WeakBundle.Get());
		}
	}
	
	TSet<UCityKitBundle*> NewBundlesSet = TSet<UCityKitBundle*>(NewAvailableBundles);
	TSet<UCityKitBundle*> CurrentBundlesSet = TSet<UCityKitBundle*>(LoadedCityKitBundles);

	TArray<UCityKitBundle*> BundlesNoLongerLoaded = CurrentBundlesSet.Difference(NewBundlesSet).Array();
	TArray<UCityKitBundle*> BundlesThatAreNew     = NewBundlesSet.Difference(CurrentBundlesSet).Array();

	// Remove bundles that no longer are referenced
	for (auto Bundle : BundlesNoLongerLoaded)
	{
		UnregisterCityKitBundle(Bundle);
	}

	// Add bundles that we don't know about yet
	for (auto Bundle : BundlesThatAreNew)
	{
		RegisterCityKitBundle(Bundle);
	}
}

void UCityBuilderEdMode::Enter()
{
    Super::Enter();
		
	FLevelEditorModule& LevelEditor = FModuleManager::LoadModuleChecked<FLevelEditorModule>("LevelEditor");
	LevelEditor.OnMapChanged().AddUObject(this, &UCityBuilderEdMode::OnMapChanged);

	if (GEditor)
	{
		if (UTransBuffer* TransBuffer = Cast<UTransBuffer>(GEditor->Trans))
		{
			TransBuffer->OnUndo().AddUObject(this, &UCityBuilderEdMode::PostEditorUndo);
			TransBuffer->OnRedo().AddUObject(this, &UCityBuilderEdMode::PostEditorRedo);
		}
	}

	if (GEngine)
	{
		GEngine->OnLevelActorAdded().AddUObject(this, &UCityBuilderEdMode::OnActorSpawned);
		GEngine->OnLevelActorDeleted().AddUObject(this, &UCityBuilderEdMode::OnActorDeleted);
	}
}

void UCityBuilderEdMode::OnActorSpawned(AActor* InActor)
{
	if (ACityKitBase* CityKit = Cast<ACityKitBase>(InActor))
	{
		if (ULevelEditorSubsystem* LevelEditor = GEditor->GetEditorSubsystem<ULevelEditorSubsystem>())
		{
			if ((CityKit != CityKit->GetClass()->GetDefaultObject()) && (CityKit->GetWorld() == LevelEditor->GetCurrentLevel()->OwningWorld))
			{
				RegisterCityKit(CityKit);
			}
		}
	}
}

void UCityBuilderEdMode::OnActorDeleted(AActor* InActor)
{
	if (ACityKitBase* CityKit = Cast<ACityKitBase>(InActor))
	{
		UnregisterCityKit(CityKit);
	}
}
    
void UCityBuilderEdMode::Exit()
{
	if (GEditor)
	{
		if (UTransBuffer* TransBuffer = Cast<UTransBuffer>(GEditor->Trans))
		{
			TransBuffer->OnUndo().RemoveAll(this);
			TransBuffer->OnRedo().RemoveAll(this);
		}
	}

	if (GEngine)
	{
		GEngine->OnLevelActorAdded().RemoveAll(this);
		GEngine->OnLevelActorDeleted().RemoveAll(this);
	}

	// If we already had a widget, make sure it can get garbage collected.
	if (FocusInlineWidget)
	{
		if (TSharedPtr<SVerticalBox> Container = StaticCastSharedPtr<SVerticalBox>(TSharedPtr<SWidget>(TabWidget)))
		{
			Container->GetSlot(0).AttachWidget(SNullWidget::NullWidget);
		}

		DestroyAllWidgets();
	}

    Super::Exit();
}

void UCityBuilderEdMode::Tick(FEditorViewportClient* ViewportClient, float DeltaTime)
{
	// Empty
}

void UCityBuilderEdMode::Render(const FSceneView* View, FViewport* Viewport, FPrimitiveDrawInterface* PDI)
{
	Super::Render(View, Viewport, PDI);

	if (ToolModeStack.Num() > 0)
	{
		ToolModeStack.Last()->RenderInView(View, Viewport, PDI);
	}
}

bool UCityBuilderEdMode::HandleClick(FEditorViewportClient* InViewportClient, HHitProxy* HitProxy, const FViewportClick& Click)
{
	bool bHandled = false;
	
	HCityKitSelectableObjectHitProxy* SelectedItemProxy = HitProxyCast<HCityKitSelectableObjectHitProxy>(HitProxy);
	if (SelectedItemProxy != nullptr && (ToolModeStack.Num() > 0))
	{
		ToolModeStack.Last()->ToolHitProxyClick(SelectedItemProxy->Context, Click.GetKey());
		bHandled = true;
	}

	if (!bHandled)
	{
		bHandled = Super::HandleClick(InViewportClient, HitProxy, Click);
	}
	return bHandled;
}

void UCityBuilderEdMode::InstallDefaultRecompileHandler()
{
	UBlueprint* MyBlueprint = UBlueprint::GetBlueprintFromClass(GetClass());
	if (IsValid(MyBlueprint))
	{
		MyBlueprint->OnCompiled().AddUObject(this, &UCityBuilderEdMode::RegenerateContents);
	}
}

void UCityBuilderEdMode::MovePrimaryTabToSidebar() const
{
	if (Toolkit.IsValid() && !IsPrimaryTabInSidebar())
	{
		TSharedPtr<SDockTab> PrimaryTab = StaticCastSharedPtr<FCityBuilderEdModeToolkit>(Toolkit)->GetPrimaryTab();
		if (PrimaryTab.IsValid())
		{
			PrimaryTab->GetParentDockTabStack()->MoveTabToSidebar(PrimaryTab.ToSharedRef());
		}
	}
}

void UCityBuilderEdMode::RestorePrimaryTabFromSidebar() const
{
	if (Toolkit.IsValid() && IsPrimaryTabInSidebar())
	{
		TSharedPtr<SDockTab> PrimaryTab = StaticCastSharedPtr<FCityBuilderEdModeToolkit>(Toolkit)->GetPrimaryTab();
		if (PrimaryTab.IsValid())
		{
			PrimaryTab->GetParentDockTabStack()->GetDockArea()->RestoreTabFromSidebar(PrimaryTab.ToSharedRef());
		}
	}
}

bool UCityBuilderEdMode::IsPrimaryTabInSidebar() const
{
	if (Toolkit.IsValid())
	{
		TSharedPtr<SDockTab> PrimaryTab = StaticCastSharedPtr<FCityBuilderEdModeToolkit>(Toolkit)->GetPrimaryTab();
		return PrimaryTab.IsValid() && PrimaryTab->GetParentDockTabStack()->GetDockArea()->IsTabInSidebar(PrimaryTab.ToSharedRef());
	}

	return false;
}

void UCityBuilderEdMode::RegenerateContents(UBlueprint* RecompiledBlueprint)
{
	DestroyAllWidgets();

	// Regenerating contents is expensive, so if the ed mode is not presented then ignore this.
	if (!IsThisEdModeActive())
	{
		return;
	}

	// If we are recompiling ourselves, we need to entirely delete this mode so it can be re-registered by the new class.
	if (RecompiledBlueprint == UBlueprint::GetBlueprintFromClass(GetClass()))
	{
		GLevelEditorModeTools().DestroyMode(EditorModeID);
	}
#if 1
	else
	{
		// NOTE: Regenerating contents is just too expensive. Deactivate the EdMode and let it regenerate its contents later.
		GLevelEditorModeTools().DeactivateMode(EditorModeID);
	}
#else
	else
	{	
		TryConstructInlineContent(/* Force? */ true);
	}

	for (UCityKitBundle* Bundle : LoadedCityKitBundles)
	{
		if (Bundle && (RecompiledBlueprint == UBlueprint::GetBlueprintFromClass(Bundle->GetClass())))
		{
			OnKitBundlesChanged();
		}
	}

	InstallDefaultSelectionTool();
#endif
}

void UCityBuilderEdMode::OnMapChanged(UWorld* World, EMapChangeType MapChangeType)
{
	if (MapChangeType == EMapChangeType::TearDownWorld)
	{
		// Release our references to the in-map CityKit actors. Otherwise the engine will complain about a memory leak.
		ResetRegisteredCityKits();

		// We need to Delete the UMG widget if we are tearing down the World it was built with.
		if (FocusInlineWidget && (World == FocusInlineWidget->GetWorld()))
		{
			if (TSharedPtr<SVerticalBox> Container = StaticCastSharedPtr<SVerticalBox>(TSharedPtr<SWidget>(TabWidget)))
			{
				Container->GetSlot(0).AttachWidget(SNullWidget::NullWidget);
			}

			DestroyAllWidgets();
		}
	}
	else if (MapChangeType != EMapChangeType::SaveMap)
	{
		// Recreate the widget if we are loading a map or opening a new map
		TryConstructInlineContent(/* force? */ true);
	}
}

void UCityBuilderEdMode::PostEditorUndo(const struct FTransactionContext& TransactionContext, bool bSucceeded)
{
	if (IsThisEdModeActive())
	{
		if (UCityBuilderEditController* Tool = GetActiveEditController())
		{
			Tool->ToolPostUndoRedo(/* is undo? */ true);
		}
	}
}

void UCityBuilderEdMode::PostEditorRedo(const struct FTransactionContext& TransactionContext, bool bSucceeded)
{
	if (IsThisEdModeActive())
	{
		if (UCityBuilderEditController* Tool = GetActiveEditController())
		{
			Tool->ToolPostUndoRedo(/* is undo? */ false);
		}
	}
}

UUserWidget* UCityBuilderEdMode::TryConstructInlineContent(bool bForce)
{
	// Ensure our other custom tools are all available.
	while (CustomTools.Num() < CustomToolClasses.Num())
	{
		CustomTools.AddDefaulted();
	}
	while (CustomTools.Num() > CustomToolClasses.Num())
	{
		DestructWidget(CustomTools.Last());
		CustomTools.Pop();
	}
	for (int32 Idx = 0; Idx < CustomToolClasses.Num(); Idx += 1)
	{
		UUserWidget*& ToolRef = CustomTools[Idx];
		TryConstructUserWidget(ToolRef, CustomToolClasses[Idx], bForce);
	}

	// Ensure the main widget
	if ((FocusInlineWidget == nullptr) && !UserInterfaceClass.IsNull())
	{
		TryConstructUserWidget(FocusInlineWidget, UserInterfaceClass, bForce);
		if (UCityBuilderMainWidget* MainWidget = Cast<UCityBuilderMainWidget>(FocusInlineWidget))
		{
			MainWidget->EdMode = this;
			OnCityKitListChanged.AddUniqueDynamic(MainWidget, &UCityBuilderMainWidget::OnLoadedCityKitsChanged);

			TArray<UCityBuilderToolPaletteWidget*> PaletteTools;
			for (UUserWidget* Widget : CustomTools)
			{
				if (UCityBuilderToolPaletteWidget* Tool = Cast<UCityBuilderToolPaletteWidget>(Widget))
				{
					Tool->EdMode = this;
					PaletteTools.Add(Tool);
				}
			}
			
			MainWidget->SetTools(PaletteTools);
			MainWidget->OnLoadedCityKitsChanged(this);
			MainWidget->MakeFirstEnabledPaletteActive();
		}
	}

	// Now update our actually rendered widget.
	UpdateFocusWidget(bForce);
    
    return FocusInlineWidget;
}

void UCityBuilderEdMode::UpdateFocusWidget(bool bForce)
{
	// Make sure our current widget is actually assigned as the visible one.
    if ((bForce || (TabWidget == SNullWidget::NullWidget)) && IsValid(FocusInlineWidget))
    {
		if (TabWidget == SNullWidget::NullWidget)
		{
			TabWidget = SNew(SVerticalBox)
				+ SVerticalBox::Slot()
				.HAlign(HAlign_Fill)
				[
					FocusInlineWidget->TakeWidget()
				];
		}
		// If we have already created the container, then replace the inner contents with the new contents.
		else if (TSharedPtr<SVerticalBox> Container = StaticCastSharedPtr<SVerticalBox>(TSharedPtr<SWidget>(TabWidget)))
		{
			Container->GetSlot(0).AttachWidget(FocusInlineWidget->TakeWidget());
		}
    }
}

void UCityBuilderEdMode::TryConstructUserWidget(UUserWidget*& WidgetRef, TSoftClassPtr<UUserWidget> WidgetClass, bool bForce)
{
	if ((!IsValid(WidgetRef) || bForce) && !WidgetClass.IsNull() && GEditor)
    {
        /// NOTE: see UEditorUtilityWidgetBlueprint::CreateUtilityWidget() as a reference
        UWorld* World = GEditor->GetEditorWorldContext().World();
        if (World)
        {
			DestructWidget(WidgetRef);
            WidgetRef = CreateWidget<UUserWidget>(World, WidgetClass.LoadSynchronous());
		    if (WidgetRef)
		    {
			    // Editor Utility is flagged as transient to prevent from dirty the World it's created in when a property added to the Utility Widget is changed
			    WidgetRef->SetFlags(RF_Transient);

			    // Also mark nested utility widgets as transient to prevent them from dirtying the world (since they'll be created via CreateWidget and not CreateUtilityWidget)
			    TArray<UWidget*> AllWidgets;
			    WidgetRef->WidgetTree->GetAllWidgets(AllWidgets);

			    for (UWidget* Widget : AllWidgets)
			    {
				    if (Widget->IsA(UEditorUtilityWidget::StaticClass()))
				    {
					    Widget->SetFlags(RF_Transient);
					    Widget->Slot->SetFlags(RF_Transient);
				    }
			    }
		    }
        }
    }
}

void UCityBuilderEdMode::DestructWidget(UUserWidget*& WidgetRef)
{
	if (WidgetRef)
	{
		WidgetRef->Rename(nullptr, GetTransientPackage(), REN_DoNotDirty);
		WidgetRef = nullptr;
	}
}

void UCityBuilderEdMode::DestroyAllWidgets()
{
	ClearToolModeStack();

	if (UCityBuilderMainWidget* MainWidget = Cast<UCityBuilderMainWidget>(FocusInlineWidget))
	{
		MainWidget->ResetContent();
	}

	DestructWidget(FocusInlineWidget);
	for (UUserWidget*& Tool : CustomTools)
	{
		DestructWidget(Tool);
	}
	CustomTools.Empty();
}

void UCityBuilderEdMode::RegisterCityKit(ACityKitBase* Kit)
{
	if (IsValid(Kit) && !LoadedCityKits.Contains(Kit))
	{
		LoadedCityKits.Add(Kit);
		OnCityKitListChanged.Broadcast(this);
		Kit->OnDestroyed.AddUniqueDynamic(this, &UCityBuilderEdMode::OnKitDestroyed);
	}
}

void UCityBuilderEdMode::OnKitDestroyed(AActor* DestroyedActor)
{
	UnregisterCityKit(Cast<ACityKitBase>(DestroyedActor));
}

void UCityBuilderEdMode::UnregisterCityKit(ACityKitBase* Kit)
{
	if (IsValid(Kit) && LoadedCityKits.Contains(Kit))
	{
		LoadedCityKits.Remove(Kit);
		OnCityKitListChanged.Broadcast(this);
	}
}

void UCityBuilderEdMode::ResetRegisteredCityKits()
{
	if (!LoadedCityKits.IsEmpty())
	{
		LoadedCityKits.Empty();
		OnCityKitListChanged.Broadcast(this);
	}
}

void UCityBuilderEdMode::RegisterCityKitBundle(UCityKitBundle* Bundle)
{
	if (IsValid(Bundle) && !LoadedCityKitBundles.Contains(Bundle))
	{
		LoadedCityKitBundles.Add(Bundle);
		OnCityKitBundleListChanged.Broadcast(this);
		
		UBlueprint* Blueprint = UBlueprint::GetBlueprintFromClass(Bundle->GetClass());
		if (IsValid(Blueprint))
		{
			Blueprint->OnCompiled().AddUObject(this, &UCityBuilderEdMode::RegenerateContents);
		}
	}
}

void UCityBuilderEdMode::UnregisterCityKitBundle(UCityKitBundle* Bundle)
{
	if (IsValid(Bundle) && LoadedCityKitBundles.Contains(Bundle))
	{
		LoadedCityKitBundles.Remove(Bundle);
		OnCityKitBundleListChanged.Broadcast(this);
	}
}

UCityBuilderEditController* UCityBuilderEdMode::GetActiveEditController() const
{
	return ToolModeStack.IsEmpty() ? nullptr : ToolModeStack.Last();
}

void UCityBuilderEdMode::PushEditController(UCityBuilderEditController* Controller)
{
// [PROD-REM] START
	if ((ToolModeStack.Num() == 1) && !IsLicensed())
	{
		return;
	}
// [PROD-REM] END

	if (IsValid(Controller))
	{
		ToolModeStack.Remove(Controller);
		if (ToolModeStack.Num() > 0)
		{
			ToolModeStack.Last()->ToolResign();
		}
		ToolModeStack.Add(Controller);
		
		UBlueprint* ToolBlueprint = UBlueprint::GetBlueprintFromClass(Controller->GetClass());
		if (IsValid(ToolBlueprint))
		{
			ToolBlueprint->OnCompiled().AddUObject(this, &UCityBuilderEdMode::RegenerateContents);
		}
		
		Controller->AddToEditorLevelViewport();
		Controller->ToolBegin();
	}
}

void UCityBuilderEdMode::PopEditController(UCityBuilderEditController* OptionalController)
{
	if (IsValid(OptionalController))
	{
		OptionalController->ToolResign();
		OptionalController->RemoveFromEditorLevelViewport();
		OptionalController->RemoveFromParent();
		ToolModeStack.Remove(OptionalController);
	}
	else if (ensure(!ToolModeStack.IsEmpty()))
	{
		if (IsValid(ToolModeStack.Last()))
		{
			ToolModeStack.Last()->ToolResign();
			ToolModeStack.Last()->RemoveFromEditorLevelViewport();
			ToolModeStack.Last()->RemoveFromParent();
		}
		ToolModeStack.Pop();
	}

	// New tool on top of stack gets a notification.
	if ((ToolModeStack.Num() > 0) && IsValid(ToolModeStack.Last()))
	{
		ToolModeStack.Last()->ToolActivate();
	}
}

void UCityBuilderEdMode::ClearToolModeStack()
{
	while (!ToolModeStack.IsEmpty())
	{
		UCityBuilderEditController* Controller = ToolModeStack.Last();
		if (IsValid(Controller))
		{
			Controller->ToolExit(/* Force? */ true);
			if (ToolModeStack.Contains(Controller))
			{
				PopEditController(Controller);
			}
		}
		else
		{
			PopEditController(Controller);
		}

		UUserWidget* WidgetVersion = Cast<UUserWidget>(Controller);
		DestructWidget(WidgetVersion);
	}
}

void UCityBuilderEdMode::InstallDefaultSelectionTool()
{
	ClearToolModeStack();

	UUserWidget* NewTool {nullptr};
	TSoftClassPtr<UUserWidget> LoadedToolClass = UDefaultEditController::StaticClass();
// [PROD-REM] START
	if (IsLicensed())
// [PROD-REM] END
	{
		if (TSubclassOf<UCityBuilderEditController> SuppliedTool = DefaultToolClass.LoadSynchronous())
		{
			LoadedToolClass = SuppliedTool;
		}
	}

	TryConstructUserWidget(NewTool, LoadedToolClass, /* Force */ true);

	if (ensure(IsValid(NewTool)))
	{
		PushEditController(Cast<UCityBuilderEditController>(NewTool));
	}

	// If we aren't licensed, move CityBLD tab from Sidebar so the user can address the license
	if (!IsLicensed() && IsPrimaryTabInSidebar())
	{
		RestorePrimaryTabFromSidebar();
	}
}

///////////////////////////////////////////////////////////////////////////////////////////////////

FCityBuilderEdModeToolkit::FCityBuilderEdModeToolkit()
{
    // Empty
}

FName FCityBuilderEdModeToolkit::GetToolkitFName() const 
{ 
    return FName("CityBuilderEdMode"); 
}

FText FCityBuilderEdModeToolkit::GetBaseToolkitName() const 
{ 
    return NSLOCTEXT("CityEditorToolkit", "DisplayName", "City Builder"); 
}

TSharedPtr<class SWidget> FCityBuilderEdModeToolkit::GetInlineContent() const 
{
    return EditModeRef.IsValid() ? TSharedPtr<SWidget>(EditModeRef->TabWidget) : nullptr;
}

TSharedPtr<SDockTab> FCityBuilderEdModeToolkit::GetPrimaryTab() const
{
	return PrimaryTab.Pin();
}

void FCityBuilderEdModeToolkit::InvokeUI()
{
	Super::InvokeUI();
	HACK_RemoveScrollView();
	if (EditModeRef.IsValid())
	{
		EditModeRef->InstallDefaultSelectionTool();
	}
}

void FCityBuilderEdModeToolkit::HACK_RemoveScrollView()
{
	// NOTE: In BaseToolkit.cpp the InlineContentHolder puts a scroll view around GetInlineContent().
	//       However, this prevents internal scroll views in the content from working. So directly override
	//       this behavior by just directly inserting the widget in there.
	if (InlineContentHolder.IsValid())
	{
		if (TSharedPtr<SWidget> InlineContent = GetInlineContent())
		{
			InlineContentHolder->SetContent(InlineContent.ToSharedRef());
		}
	}
}

///////////////////////////////////////////////////////////////////////////////////////////////////

bool UCityBuilderEdMode::IsSelectionAllowed(AActor* InActor, bool bInSelection) const
{
	if (UCityBuilderEditController* Controller = GetActiveEditController())
	{
		return Controller->AllowStandardSelectionControls() || (Controller->ActiveBrushActor == InActor);
	}
	return true;
}

bool FCityBuilderSelectModeWidgetHelper::AllowWidgetMove()
{
	if (UCityBuilderEditController* Controller = GetActiveController())
	{
		return Controller->AllowStandardSelectionControls();
	}
	return Super::AllowWidgetMove();
}

bool FCityBuilderSelectModeWidgetHelper::CanCycleWidgetMode() const
{
	if (UCityBuilderEditController* Controller = GetActiveController())
	{
		return Controller->AllowStandardSelectionControls();
	}
	return Super::CanCycleWidgetMode();
}

bool FCityBuilderSelectModeWidgetHelper::ShowModeWidgets() const
{
	if (UCityBuilderEditController* Controller = GetActiveController())
	{
		return Controller->AllowStandardSelectionControls();
	}
	return Super::ShowModeWidgets();
}

bool FCityBuilderSelectModeWidgetHelper::ShouldDrawWidget() const
{
	bool bDoDefaultBehavior = true;
	if (UCityBuilderEditController* Controller = GetActiveController())
	{
		bDoDefaultBehavior = Controller->AllowStandardSelectionControls();
	}

	if (GCurrentLevelEditingViewportClient && bDoDefaultBehavior)
	{
		FTypedElementListConstRef ElementsToManipulate = GCurrentLevelEditingViewportClient->GetElementsToManipulate();
		return ElementsToManipulate->Num() > 0;
	}
	return false;
}

bool FCityBuilderSelectModeWidgetHelper::UsesTransformWidget() const
{
	if (UCityBuilderEditController* Controller = GetActiveController())
	{
		return Controller->AllowStandardSelectionControls();
	}
	return Super::UsesTransformWidget();
}

bool FCityBuilderSelectModeWidgetHelper::UsesTransformWidget(UE::Widget::EWidgetMode CheckMode) const
{
	if (UCityBuilderEditController* Controller = GetActiveController())
	{
		return Controller->AllowStandardSelectionControls();
	}
	return Super::UsesTransformWidget(CheckMode);
}

bool FCityBuilderSelectModeWidgetHelper::UsesPropertyWidgets() const
{
	if (UCityBuilderEditController* Controller = GetActiveController())
	{
		return Controller->AllowStandardSelectionControls();
	}
	return true;
}

void FCityBuilderSelectModeWidgetHelper::ActorSelectionChangeNotify()
{
	// If the current tool has a brush actor, then make sure it is the only thing selected.
	if (UCityBuilderEditController* Controller = GetActiveController())
	{
		if (!Controller->ForceEditorSelectionToActiveBrushActor())
		{
			Controller->OnActorSelectionSetChanged();
		}
	}
}

UCityBuilderEditController* FCityBuilderSelectModeWidgetHelper::GetActiveController() const
{
	UCityBuilderEditController* Controller = nullptr;
	if (UCityBuilderEdMode* EdMode = UCityBuilderEdMode::GetCityBuilderEdMode())
	{
		Controller = EdMode->GetActiveEditController();
	}
	return Controller;
}

///////////////////////////////////////////////////////////////////////////////////////////////////

#undef LOCTEXT_NAMESPACE

