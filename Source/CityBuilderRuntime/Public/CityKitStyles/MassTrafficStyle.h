// Copyright 2023 WorldBLD. All rights reserved. 

#pragma once

#include "CoreMinimal.h"
#include "MassEntityConfigAsset.h"
#include "MassSpawnerTypes.h"
#include "ZoneGraphTypes.h"

#include "CityKitBase.h"

#include "MassTrafficStyle.generated.h"

///////////////////////////////////////////////////////////////////////////////////////////////////

CITYBUILDERRUNTIME_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Tag_CityBLD_Style_MassTraffic);

///////////////////////////////////////////////////////////////////////////////////////////////////

UCLASS(BlueprintType, Blueprintable, EditInlineNew)
class CITYBUILDERRUNTIME_API UMassTrafficStyle : public UCityKitPrimaryStyleBase
{
	GENERATED_BODY()
public:
	UMassTrafficStyle();
	
	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category="Style")
	TArray<FMassSpawnedEntityType> MassEntityConfigs;

	// Editor only: trigger a zone graph rebuild.
	UFUNCTION(BlueprintCallable, CallInEditor, Category="CityBLD|Utils")
	static void ForceTriggerZoneGraphRebuild();
};
