#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"

#include "StreetMapImporting.generated.h"

///////////////////////////////////////////////////////////////////////////////////////////////////

// These settings are loaded directly from the Plugin's INI file.
UCLASS(Config=CityBuilder)
class STREETMAPIMPORTING_API UStreetMapImportingSettings : public UDeveloperSettings
{
    GENERATED_BODY()
public:

    ///////////////////////////////////////////////////////////////////////////////////////////////

    UFUNCTION(BlueprintPure, Category="StreetMap", Meta = (DisplayName = "StreetMap Import Settings"))
    static UStreetMapImportingSettings* Get();

    ///////////////////////////////////////////////////////////////////////////////////////////////
	
    // StreetMap actor used when placing a map into the world.
    UPROPERTY(Config, VisibleAnywhere, BlueprintReadOnly, Category="CityBLD", Meta=(Untracked))
    TSoftClassPtr<class AStreetMapActor> StreetMapActorClass;
};

///////////////////////////////////////////////////////////////////////////////////////////////////
