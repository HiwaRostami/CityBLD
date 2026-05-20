// Copyright 2023 WorldBLD. All rights reserved. 

#pragma once

#include "CoreMinimal.h"
#include "EditorUtilityWidget.h"

#include "CityBuilderToolPaletteWidget.generated.h"

///////////////////////////////////////////////////////////////////////////////////////////////////

// Widgets that is a logically grouped set of tools/functionality. For example, the Road Tools would
// all be organized under one of these widgets.
UCLASS(BlueprintType, Blueprintable, Abstract)
class CITYBUILDEREDITORTOOLKIT_API UCityBuilderToolPaletteWidget : public UEditorUtilityWidget
{
    GENERATED_BODY()
public:

    ///////////////////////////////////////////////////////////////////////////////////////////////
    
    // The unique ID of the tool.
    UPROPERTY(BlueprintReadWrite, EditAnywhere, Category="Tool")
    FName ToolId {NAME_None};

    // The display name for the tool.
    UPROPERTY(BlueprintReadWrite, EditAnywhere, Category="Tool")
    FText ToolDisplayName;

    // The tab icon for this tool
    UPROPERTY(BlueprintReadWrite, EditAnywhere, Category="Tool")
    TSoftObjectPtr<class UTexture2D> ToolTabIcon;

    // Whether or not this tool palette requires a loaded city kit in the map.
    UPROPERTY(BlueprintReadWrite, EditAnywhere, Category="Tool")
    bool bRequiresLoadedCityKits {false};

    // If this tool is always enabled regardless of the number of city kits
    UPROPERTY(BlueprintReadWrite, EditAnywhere, Category="Tool")
    bool bIsAlwaysEnabled {false};

    ///////////////////////////////////////////////////////////////////////////////////////////////

    // Whether or not this tool is usable for the provided Kit.
    UFUNCTION(BlueprintNativeEvent, BlueprintPure, Category="Tool") 
    bool IsToolPaletteSupportedByCityKit(class ACityKitBase* CityKit) const;

    // The user switched to this tab.
    UFUNCTION(BlueprintNativeEvent, Category="Tool")
    void ToolPaletteActivate();

    UFUNCTION(BlueprintNativeEvent, Category="Tool")
    void ToolPaletteActorSelectionChanged(class UCityBuilderEditController* ActiveTool, 
            const TArray<AActor*>& NewlySelected, const TArray<AActor*>& Deselected,
            const TArray<AActor*>& CurrentSelectionSet);

    // The user switched away from this tab.
    UFUNCTION(BlueprintNativeEvent, Category="Tool")
    void ToolPaletteDeactivate();

    // Makes this tool the foremost one in the EdMode.
    UFUNCTION(BlueprintCallable, Category="Tool")
    void ToolMakeForemostPalette(bool bForceFocused = false);

    ///////////////////////////////////////////////////////////////////////////////////////////////

    UPROPERTY(Transient, BlueprintReadOnly, VisibleAnywhere, Category="Tool")
    class UCityBuilderEdMode* EdMode;

    ///////////////////////////////////////////////////////////////////////////////////////////////

protected:
    virtual bool IsToolPaletteSupportedByCityKit_Implementation(class ACityKitBase* CityKit) const {return true;}
    virtual void ToolPaletteActivate_Implementation() {}
    virtual void ToolPaletteActorSelectionChanged_Implementation(class UCityBuilderEditController* ActiveTool, 
            const TArray<AActor*>& NewlySelected, const TArray<AActor*>& Deselected,
            const TArray<AActor*>& CurrentSelectionSet) {}
    virtual void ToolPaletteDeactivate_Implementation() {}
};

///////////////////////////////////////////////////////////////////////////////////////////////////
