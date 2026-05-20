// Copyright 2023 WorldBLD. All rights reserved. 

#pragma once

#include "CoreMinimal.h"
#include "Components/BillboardComponent.h"

#include "ICityKitElementInterface.h"

#include "ElementSnapPointComponent.generated.h"

UCLASS(BlueprintType, Blueprintable, ClassGroup = (CityBLD), meta = (BlueprintSpawnableComponent))
class CITYBUILDERRUNTIME_API UElementSnapPointComponent : public UBillboardComponent
{
	GENERATED_BODY()
public:
	UElementSnapPointComponent();

	///////////////////////////////////////////////////////////////////////////////////////////////

	// The unique identifier of this point in Owner. If set to NAME_None, will auto-generate a name based on component hierarchy in the owner.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="SnapPoint")
	FName PointId {NAME_None};

	// Tags for this point.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="SnapPoint", Meta=(Categories="CityBLD.Detail"))
	FGameplayTagContainer PointTags;

	///////////////////////////////////////////////////////////////////////////////////////////////

	UFUNCTION(BlueprintPure, Category="SnapPoint")
	FCityKitElementPoint GetPoint() const;
};
