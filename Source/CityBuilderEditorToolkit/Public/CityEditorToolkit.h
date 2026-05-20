// Copyright 2023 WorldBLD. All rights reserved. 

#pragma once

#include "CoreMinimal.h"

#include "Tools/UEdMode.h"
#include "Tools/LegacyEdModeWidgetHelpers.h"
#include "Toolkits/BaseToolkit.h"

#include "Blueprint/UserWidget.h"
#include "Components/Button.h"
#include "Components/WidgetSwitcher.h"
#include "Components/WrapBox.h"
#include "EditorUtilityWidget.h"
#include "UnrealEdMisc.h"

class ACityKitBase;
class UCityKitBundle;
class UCityBuilderToolPaletteWidget;

#include "CityEditorToolkit.generated.h"

CITYBUILDEREDITORTOOLKIT_API DECLARE_LOG_CATEGORY_EXTERN(LogCityBuildEditor, Log, All);

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnCityKitListChanged, class UCityBuilderEdMode*, EdMode);

///////////////////////////////////////////////////////////////////////////////////////////////////

// The root of the Edit Mode for the CityEditorToolkit. This is mostly a place to expose functionality
// to a Blueprint (see UCityBuilderEdModeSettings::EditModeClass) that actually is the real Edit Mode.
UCLASS(BlueprintType, Blueprintable, Abstract)
class UCityBuilderEdMode : public UBaseLegacyWidgetEdMode
{
	GENERATED_BODY()

/* friends: */
    friend class FCityBuilderEdModeToolkit;
    friend class UCityBuilderMainWidget;
    friend class UCityKitEditorUtils;

public:
    static const FEditorModeID EditorModeID;

	UCityBuilderEdMode();

    ///////////////////////////////////////////////////////////////////////////////////////////////

    UFUNCTION(BlueprintPure, Category="CityBLDEditor")
    bool IsThisEdModeActive() const;

    UFUNCTION(BlueprintPure, Category="CityBLDEditor")
    static UCityBuilderEdMode* GetCityBuilderEdMode();

    UFUNCTION(BlueprintPure, Category="CityBLDEditor")
    UCityBuilderToolPaletteWidget* GetToolPaletteByClass(TSubclassOf<UCityBuilderToolPaletteWidget> ToolClass);

    UFUNCTION(BlueprintPure, Category="CityBLDEditor")
    UCityBuilderToolPaletteWidget* GetActiveToolPalette();

    UFUNCTION(BlueprintPure, Category="CityBLDEditor")
    TArray<UCityBuilderToolPaletteWidget*> GetAvailableToolPalettes();

    UFUNCTION(BlueprintCallable, Category="CityBLDEditor")
    void SwitchToToolPaletteByClass(TSubclassOf<UCityBuilderToolPaletteWidget> ToolClass);

    UFUNCTION(BlueprintCallable, Category="CityBLDEditor")
    void SwitchToToolPalette(UCityBuilderToolPaletteWidget* Palette, bool bForceFocused = false);

    ///////////////////////////////////////////////////////////////////////////////////////////////

    // The user interface for this Edit Mode. Will be spawned a supplied as the "inline content" of this widget.
    // This interface will be given instances of `CustomToolClasses` to display.
    UPROPERTY(EditDefaultsOnly, BlueprintReadonly, Category="Config", Meta=(Untracked))
    TSoftClassPtr<UCityBuilderMainWidget> UserInterfaceClass;

    // Custom tools used by the Edit Mode.
    UPROPERTY(EditDefaultsOnly, BlueprintReadonly, Category="Config", Meta=(Untracked))
    TArray<TSoftClassPtr<UCityBuilderToolPaletteWidget>> CustomToolClasses;

    UPROPERTY(EditDefaultsOnly, BlueprintReadonly, Category="Config", Meta=(Untracked))
    TSoftClassPtr<class UCityBuilderEditController> DefaultToolClass;

    ///////////////////////////////////////////////////////////////////////////////////////////////

    // Registers a new actively used CityKit. Triggers `OnCityKitListChanged()`.
    UFUNCTION(BlueprintCallable, Category="CityBLD|Kits")
    void RegisterCityKit(ACityKitBase* Kit);

    // Unregisters a CityKit. Triggers `OnCityKitListChanged()`.
    UFUNCTION(BlueprintCallable, Category="CityBLD|Kits")
    void UnregisterCityKit(ACityKitBase* Kit);

    // Removes all registered CityKits
    UFUNCTION(BlueprintCallable, Category="CityBLD|Kits")
    void ResetRegisteredCityKits();

    // Called when in-map spawned city kits have changed
    UPROPERTY(BlueprintAssignable, Category="CityBLD|Kits")
    FOnCityKitListChanged OnCityKitListChanged;

    ///////////////////////////////////////////////////////////////////////////////////////////////

    void RegisterCityKitBundle(UCityKitBundle* Bundle);
    void UnregisterCityKitBundle(UCityKitBundle* Bundle);

    // Called when available CityKit classes have changed
    UPROPERTY(BlueprintAssignable, Category="CityBLD|Kits")
    FOnCityKitListChanged OnCityKitBundleListChanged;

    ///////////////////////////////////////////////////////////////////////////////////////////////

    void InstallDefaultRecompileHandler();

    UFUNCTION(BlueprintCallable, Category="CityBLDEditor")
    void MovePrimaryTabToSidebar() const;

    UFUNCTION(BlueprintCallable, Category="CityBLDEditor")
    void RestorePrimaryTabFromSidebar() const;

    UFUNCTION(BlueprintPure, Category="CityBLDEditor")
    bool IsPrimaryTabInSidebar() const;

    UFUNCTION(BlueprintCallable, Category="CityBLDEditor")
    void TryOpenPrimaryTabSidebarDrawer() const;

protected:
    // The spawned city kits currently in the map
    UPROPERTY(Transient, BlueprintReadOnly, Category="CityBLD|Kits", Meta=(Untracked))
    TArray<ACityKitBase*> LoadedCityKits;

    UFUNCTION()
    void OnKitDestroyed(AActor* DestroyedActor);

    ///////////////////////////////////////////////////////////////////////////////////////////////

    void OnKitBundlesChanged();

    UFUNCTION()
    void OnLicSettingsChanged(class UCityBuilderEdModeLicenseSettings* Settings, const FFilePath& FilePath);
    void PostLicSettingsChanged();

    // These are CityKit bundles available that could be used in a map
    UPROPERTY(Transient, BlueprintReadOnly, Category="CityBuilder|Kits", Meta=(Untracked))
    TArray<UCityKitBundle*> LoadedCityKitBundles;

    ///////////////////////////////////////////////////////////////////////////////////////////////

    UPROPERTY(Transient, BlueprintReadOnly, Category="CityBuilder|Tool")
    TArray<UCityBuilderEditController*> ToolModeStack;

    void ClearToolModeStack();
    void InstallDefaultSelectionTool();

public:

    UFUNCTION(BlueprintPure, Category="CityBuilder|Tool")
    UCityBuilderEditController* GetActiveEditController() const;

    UFUNCTION(BlueprintCallable, Category="CityBuilder|Tool")
    void PushEditController(UCityBuilderEditController* Controller);

    UFUNCTION(BlueprintCallable, Category="CityBuilder|Tool")
    void PopEditController(UCityBuilderEditController* OptionalController = nullptr);

    ///////////////////////////////////////////////////////////////////////////////////////////////

    virtual bool InputKey(FEditorViewportClient* ViewportClient, FViewport* Viewport, FKey Key, EInputEvent Event) override;
    virtual bool IsSelectionAllowed(AActor* InActor, bool bInSelection) const override;

public:
    // >> UEdMode
    virtual void Enter() override;
    virtual void Exit() override;
    virtual void Tick(FEditorViewportClient* ViewportClient, float DeltaTime) override;
    virtual void Render(const FSceneView* View, FViewport* Viewport, FPrimitiveDrawInterface* PDI) override;
protected:
	virtual void CreateToolkit() override;
    // << UEdMode

    bool HasEverExpired;
    bool IsLicensed() const;

public:
    // >> UBaseLegacyWidgetEdMode
    virtual bool UsesToolkits() const override;
    virtual bool HandleClick(FEditorViewportClient* InViewportClient, HHitProxy* HitProxy, const FViewportClick& Click) override;
protected:
    virtual TSharedRef<FLegacyEdModeWidgetHelper> CreateWidgetHelper() override;
    // << UBaseLegacyWidgetEdMode

protected:
    UUserWidget* TryConstructInlineContent(bool bForce = false);
    void TryConstructUserWidget(UUserWidget*& WidgetRef, TSoftClassPtr<UUserWidget> WidgetClass, bool bForce = false);
    void DestructWidget(UUserWidget*& WidgetRef);
    void DestroyAllWidgets();
    void UpdateFocusWidget(bool bForce = false);

    void RegenerateContents(UBlueprint* RecompiledBlueprint);
    void OnMapChanged(UWorld* World, EMapChangeType MapChangeType);

    void OnActorSpawned(AActor* InActor);
    void OnActorDeleted(AActor* InActor);

    void PostEditorUndo(const struct FTransactionContext& TransactionContext, bool bSucceeded);
    void PostEditorRedo(const struct FTransactionContext& TransactionContext, bool bSucceeded);

private:
    UPROPERTY(Transient)
    UUserWidget* FocusInlineWidget {nullptr};
    TSharedRef<class SWidget> TabWidget {SNullWidget::NullWidget};
    UPROPERTY(Transient)
    TArray<UUserWidget*> CustomTools;
};

///////////////////////////////////////////////////////////////////////////////////////////////////

// These settings are loaded directly from the Plugin's INI file.
UCLASS(Config=CityBuilder)
class UCityBuilderEdModeSettings : public UDeveloperSettings
{
    GENERATED_BODY()
public:

    // The Edit Mode class used. This shouldn't change.
    UPROPERTY(Config, Meta=(Untracked))
    TSoftClassPtr<UCityBuilderEdMode> EditModeClass;
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnCityBldLicChanged, class UCityBuilderEdModeLicenseSettings*, Settings, const FFilePath&, FilePath);

UCLASS(Config=EditorPerProjectUserSettings, BlueprintType)
class UCityBuilderEdModeLicenseSettings : public UDeveloperSettings
{
    GENERATED_BODY()
public:

    // Point this to your CityBLD License File (.lic) generated from worldbld.com
    UPROPERTY(Config, EditAnywhere, BlueprintReadWrite, Category="CityBLD", Meta=(FilePathFilter = "CityBLD License File (*.lic)|*.lic"))
    FFilePath LicenseFile;

    UFUNCTION(BlueprintCallable,  Category="CityBuildEditor")
    void ResetLicense();

    UPROPERTY(BlueprintAssignable)
    FOnCityBldLicChanged OnLicenseChanged;

    virtual void PostEditChangeProperty(struct FPropertyChangedEvent& PropertyChangedEvent) override;
};

///////////////////////////////////////////////////////////////////////////////////////////////////

class FCityBuilderEdModeToolkit: public FModeToolkit
{
    using Super = FModeToolkit;
public:

    FCityBuilderEdModeToolkit();

    // >> IToolkit
    virtual FName GetToolkitFName() const override;
    virtual FText GetBaseToolkitName() const override;
    virtual TSharedPtr<class SWidget> GetInlineContent() const override;
    virtual void InvokeUI() override;
    // << IToolkit

    TSharedPtr<SDockTab> GetPrimaryTab() const;

    TWeakObjectPtr<UCityBuilderEdMode> EditModeRef;
    void HACK_RemoveScrollView();
};

///////////////////////////////////////////////////////////////////////////////////////////////////

