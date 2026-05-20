// Copyright 2023 WorldBLD. All rights reserved. 

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"

class AActor;

#include "CityKitEditorUtils.h"
#include "PrimitiveDrawWrapper.h"

#include "CityBuilderEditController.generated.h"

///////////////////////////////////////////////////////////////////////////////////////////////////

USTRUCT(BlueprintType)
struct FKeyHandlingSpec
{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadWrite, EditAnywhere, Category="Settings")
    FKey InterceptedKey;

    UPROPERTY(BlueprintReadWrite, EditAnywhere, Category="Settings")
    bool bConsumesKey {true};
};

// Changes how the CityBuilderEdMode functions in terms of user interaction.
UCLASS(BlueprintType, Blueprintable, Abstract)
class UCityBuilderEditController : public UUserWidget
{
    GENERATED_BODY()

/* friends: */
    friend class UCityBuilderEdMode;
    friend class FCityBuilderSelectModeWidgetHelper;

public:
    
    ///////////////////////////////////////////////////////////////////////////////////////////////

    UPROPERTY(BlueprintReadWrite, EditAnywhere, Category="Tool")
    TArray<FKeyHandlingSpec> InterceptedKeyEvents;

    ///////////////////////////////////////////////////////////////////////////////////////////////

    // Whether or not to allow standard selection behavior. Defaults to NO.
    UFUNCTION(BlueprintNativeEvent, BlueprintPure, Category="Tool")
    bool AllowStandardSelectionControls() const;
    
    UFUNCTION(BlueprintNativeEvent, BlueprintPure, Category="Tool")
    bool PressingEscapeTriggersExit() const;

    // Called when the tool becomes active for the first time.
    UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category="Tool")
    void ToolBegin();

    // Called when the tool becomes active (from a resigned state).
    UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category="Tool")
    void ToolActivate();

    UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category="Tool")
    void ToolRender(FPrimitiveDrawWrapper Renderer);

    UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category="Tool")
    void ToolPostUndoRedo(bool bIsUndo);

    // Called when the tool is still available, but no longer top of the stack.
    UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category="Tool")
    void ToolResign();

    // Tries to trigger this tool to exit.
    UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category="Tool")
    void TryExitTool(bool bForceEnd);

    // Actually causes this tool to exit. 
    UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category="Tool")
    void ToolExit(bool bForceEnd);

    UFUNCTION(BlueprintCallable, BlueprintCallable, Category="Tool")
	bool AddToEditorLevelViewport();

    UFUNCTION(BlueprintCallable, BlueprintCallable, Category="Tool")
    void RemoveFromEditorLevelViewport();

    UPROPERTY(BlueprintReadWrite, VisibleAnywhere, Category="Tool|Runtime")
    AActor* ActiveBrushActor {nullptr};

    UPROPERTY(BlueprintReadWrite, EditAnywhere, Category="Tool")
    bool bActiveBrushIsForceSelected {true};

    UFUNCTION(BlueprintCallable, Category="Tool")
    bool ForceEditorSelectionToActiveBrushActor();

    UFUNCTION(BlueprintNativeEvent, Category="Tool")
    void ToolActorSelectionChanged(const TArray<AActor*>& NewlySelected, const TArray<AActor*>& Deselected,
            const TArray<AActor*>& CurrentSelections);

    UFUNCTION(BlueprintPure, Category="CityBuilderEditor|Util")
    static bool EditorViewportHasFocus();

    UFUNCTION(BlueprintNativeEvent, BlueprintPure, Category="Tool")
    bool ConsumesMouseScroll() const;
    
    UFUNCTION(BlueprintNativeEvent, Category="Tool")
    void ToolMouseScroll(float ScrollDelta, bool bControl, bool bAlt, bool bShift);

    UFUNCTION(BlueprintNativeEvent, Category="Tool")
    void ToolKeyEvent(FKey Key, bool bPressed, bool bControl, bool bAlt, bool bShift);

    UFUNCTION(BlueprintNativeEvent, BlueprintPure, Category="Tool")
    bool ConsumesMouseClick(int32 Which, bool& bIsPassive) const;

    UFUNCTION(BlueprintNativeEvent, Category="Tool")
    void ToolMouseClick(int32 WhichButton, bool bPressed);

    UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category="Tool")
    void ToolHitProxyClick(FElementHitProxyContext Element, const FKey& MouseKey);

    UPROPERTY(Instanced, EditAnywhere, BlueprintReadOnly, Category=Tool)
	class UTraceHitFilterBase* TracePlacementFilter;

protected:
    virtual bool AllowStandardSelectionControls_Implementation() const {return false;}
    virtual bool PressingEscapeTriggersExit_Implementation() const {return false;}
    virtual void ToolBegin_Implementation();
    virtual void ToolActivate_Implementation();
    virtual void ToolPostUndoRedo_Implementation(bool bIsUndo) {}
    virtual void ToolResign_Implementation();
    virtual void TryExitTool_Implementation(bool bForceEnd);
    virtual void ToolExit_Implementation(bool bForceEnd);
    virtual bool ConsumesMouseScroll_Implementation() const {return false;}
    virtual void ToolMouseScroll_Implementation(float ScrollDelta, bool bControl, bool bAlt, bool bShift) {};
    virtual void ToolKeyEvent_Implementation(FKey Key, bool bPressed, bool bControl, bool bAlt, bool bShift) {};
    virtual bool ConsumesMouseClick_Implementation(int32 Which, bool& bIsPassive) const {bIsPassive = false; return false;}
    virtual void ToolMouseClick_Implementation(int32 WhichButton, bool bPressed) {};
    virtual void ToolHitProxyClick_Implementation(FElementHitProxyContext Element, const FKey& MouseKey) {};
    virtual void ToolRender_Implementation(FPrimitiveDrawWrapper Renderer) {};
    virtual void RenderInView(const FSceneView* View, FViewport* Viewport, FPrimitiveDrawInterface* PDI);
    virtual void ToolActorSelectionChanged_Implementation(const TArray<AActor*>& NewlySelected, const TArray<AActor*>& Deselected, const TArray<AActor*>& CurrentSelections) {}

    void CleanupSelection();

    UFUNCTION()
    void OnBrushActorDestroyed(AActor* DestroyedActor);

    void OnActorSelectionSetChanged();

    UFUNCTION(BlueprintPure, Category="Tool")
    class UEditorActorSubsystem* InternalGetEditorActorSubsystem() const;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Tool|Runtime")
    bool bHasBegun {false};

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Tool|Runtime")
    bool bIsActive {false};

private:
    bool bForceSelectionGuard {false};
    TArray<TWeakObjectPtr<AActor>> TrackedSelections;

};

