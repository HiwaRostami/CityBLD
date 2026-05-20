// Copyright 2023 WorldBLD. All rights reserved. 

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/DefaultPawn.h"
#include "Camera/PlayerCameraManager.h"
#include "GameFramework/FloatingPawnMovement.h"

#include "CityBuilderTestGameMode.generated.h"

UCLASS(BlueprintType, Blueprintable)
class ACityBuilderTestGameMode : public AGameModeBase
{
	GENERATED_BODY()
public:
	ACityBuilderTestGameMode(const FObjectInitializer& ObjectInitializer);
};

UCLASS(BlueprintType, Blueprintable)
class ACityBuilderTestPlayerController : public APlayerController
{
	GENERATED_BODY()
public:
	ACityBuilderTestPlayerController(const FObjectInitializer& ObjectInitializer);
};

UCLASS(BlueprintType, Blueprintable)
class ACityBuilderTestPlayerCameraManager : public APlayerCameraManager
{
	GENERATED_BODY()
public:
	ACityBuilderTestPlayerCameraManager(const FObjectInitializer& ObjectInitializer);
};

UCLASS(BlueprintType, Blueprintable)
class ACityBuilderTestDebugFlyPawn : public ADefaultPawn
{
	GENERATED_BODY()
public:
	ACityBuilderTestDebugFlyPawn();

	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category="Movement")
	float FastMovementSpeed {10000.0f};

	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category="Movement")
	float NormalMovementSpeed {5000.0f};

	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category="Movement")
	float FastMovementLerpAlpha {1.0f};

	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category="Movement")
	bool bFastMovement {false};

	UFUNCTION(BlueprintPure, Category="Movement")
	float GetMovementSpeed() const;

protected:
	// >> ADefaultPawn
	virtual void MoveForward(float Val) override;
	virtual void MoveRight(float Val) override;
	virtual void MoveUp_World(float Val) override;
	// << ADefaultPawn
};

// This is a simplified version of FloatingPawnMovement where the input vector (x DeltaTime) = movement speed
UCLASS(ClassGroup = Movement, meta = (BlueprintSpawnableComponent), MinimalAPI, HideCategories=(FloatingPawnMovement, NavMovement, PlanarMovement))
class USnappyFlycamMovement : public UFloatingPawnMovement
{
	GENERATED_BODY()

protected:
	
	virtual void ApplyControlInputToVelocity(float DeltaTime) override;
};


