// Copyright WorldBLD. All rights reserved. 

#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"

#include "CityBuilderRuntimeSettings.generated.h"

///////////////////////////////////////////////////////////////////////////////////////////////////

// These settings are loaded directly from the Plugin's INI file.
UCLASS(Config=CityBuilder)
class CITYBUILDERRUNTIME_API UCityBuilderRuntimeSettings : public UDeveloperSettings
{
    GENERATED_BODY()
public:

    ///////////////////////////////////////////////////////////////////////////////////////////////

    UFUNCTION(BlueprintPure, Category="CityBLD", Meta = (DisplayName = "CityBLD Settings"))
    static UCityBuilderRuntimeSettings* Get();

    ///////////////////////////////////////////////////////////////////////////////////////////////

    // Shared global line trace distance for tool traces
    UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category="CityBLD")
    float GlobalLineTraceDistance {100000.0f};
    

    // Classes of actors that are ignored for line traces. See UCityKitElementSubsystem::GetAllToolIgnorableActors
    UPROPERTY(Config, VisibleAnywhere, BlueprintReadOnly, Category="CityBLD", Meta=(Untracked))
    TArray<TSoftClassPtr<AActor>> TraceIgnoredActorClasses;
	
    UPROPERTY(Config, VisibleAnywhere, BlueprintReadOnly, Category="CityBLD")
    TSoftClassPtr<class URoadNodeActorProcessor> RoadProcessorClass;

    // Whether or not to print debug messages to screen.
    UPROPERTY(Config, VisibleAnywhere, BlueprintReadWrite, Category="CityBLD|Dev")
    bool bDebugMessages {false};

    UFUNCTION(BlueprintPure, Category="CityBLD|Dev", Meta=(DisplayName="Show Debug Messages (CityBLD)"))
    static bool ShowDebugMessages() { return GetDefault<UCityBuilderRuntimeSettings>()->bDebugMessages; }

    // Texture used for UElementSnapPointComponent
    UPROPERTY(Config, VisibleAnywhere, BlueprintReadWrite, Category="CityBLD|Dev")
    TSoftObjectPtr<class UTexture2D> SnapPointTexture;
};

///////////////////////////////////////////////////////////////////////////////////////////////////
