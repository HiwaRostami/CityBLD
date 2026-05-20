// Copyright 2023 WorldBLD. All rights reserved. 

#pragma once

#include "CoreMinimal.h"

#include "CityBuilderEditController.h"
#include "DefaultEditController.generated.h"

// Restores the EdMode to standard engine selection behavior.
UCLASS()
class UDefaultEditController : public UCityBuilderEditController
{
    GENERATED_BODY()
protected:
    virtual bool AllowStandardSelectionControls_Implementation() const override {return true;}
};
