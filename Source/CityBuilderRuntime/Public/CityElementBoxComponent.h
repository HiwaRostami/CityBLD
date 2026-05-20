// Copyright 2023 WorldBLD. All rights reserved. 

#pragma once

#include "CoreMinimal.h"
#include "Components/BoxComponent.h"

#include "CityElementBoxComponent.generated.h"

///////////////////////////////////////////////////////////////////////////////////////////////////

// BP-exposed BoxComponent that we can subclass
UCLASS(BlueprintType, Blueprintable, ClassGroup="CityBLD", meta=(DisplayName="Element Box Collision", BlueprintSpawnableComponent))
class UCityElementBoxComponent : public UBoxComponent
{
	GENERATED_BODY()
};
