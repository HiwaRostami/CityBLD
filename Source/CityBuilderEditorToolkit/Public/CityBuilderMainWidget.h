// Copyright 2023 WorldBLD. All rights reserved. 

#pragma once

#include "CoreMinimal.h"

#include "Blueprint/UserWidget.h"
#include "Components/WrapBox.h"
#include "Components/WidgetSwitcher.h"

class UCityBuilderToolPaletteWidget;
class UCityBuilderToolButtonWidget;

#include "CityBuilderMainWidget.generated.h"

///////////////////////////////////////////////////////////////////////////////////////////////////

// The main widget for the CityBuilder Edit Mode. It mainly consists of a tab switcher and a
// set of tab content bodies (instances of UCityBuilderToolPaletteWidget). 
UCLASS(BlueprintType, Blueprintable, Abstract)
class UCityBuilderMainWidget : public UUserWidget
{
    GENERATED_BODY()

/* friends: */
    friend class UCityBuilderEdMode;

public:
    
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Meta=(BindWidget), Category="Tool")
    UWrapBox* TabButtonContainer;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Meta=(BindWidget), Category="Tool")
    UWidgetSwitcher* MainWidgetSwitcher;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Tool|Design")
    TSubclassOf<UCityBuilderToolButtonWidget> ButtonWidgetClass;

    void SetTools(TArray<UCityBuilderToolPaletteWidget*> Tools);
    void SetActiveTool(const FName& NewActiveTool);
    UCityBuilderToolPaletteWidget* GetActiveTool() const;
    FName GetFirstToolName() const;

    UFUNCTION(BlueprintImplementableEvent, Category="Tool")
    void NewToolTabSelected(UCityBuilderToolPaletteWidget* NewTool);

    ///////////////////////////////////////////////////////////////////////////////////////////////

    UPROPERTY(Transient, BlueprintReadOnly, VisibleAnywhere, Category="Tool")
    class UCityBuilderEdMode* EdMode;

    void ResetContent();
    void MakeFirstEnabledPaletteActive();

protected:
    struct FLocalWidgetSet
    {
        FName UniqueId {NAME_None};
        TWeakObjectPtr<UCityBuilderToolPaletteWidget> BodyContent;
        TWeakObjectPtr<UCityBuilderToolButtonWidget> ButtonContent;
    };

    TArray<FLocalWidgetSet> AssignedWidgets;
    FName ActiveTool {NAME_None};

    UFUNCTION()
    void OnButtonClicked(UWidget* Widget);

    UFUNCTION()
    void OnLoadedCityKitsChanged(class UCityBuilderEdMode* InEdMode);
};

///////////////////////////////////////////////////////////////////////////////////////////////////
