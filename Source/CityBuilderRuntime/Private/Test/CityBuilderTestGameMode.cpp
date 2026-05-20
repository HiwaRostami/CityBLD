// Copyright 2023 WorldBLD. All rights reserved. 

#include "CityBuilderTestGameMode.h"
#include "Components/SphereComponent.h"

ACityBuilderTestGameMode::ACityBuilderTestGameMode(const FObjectInitializer& ObjectInitializer) :
	Super(ObjectInitializer)
{
	PlayerControllerClass = ACityBuilderTestPlayerController::StaticClass();
	DefaultPawnClass = ACityBuilderTestDebugFlyPawn::StaticClass();
}

ACityBuilderTestPlayerController::ACityBuilderTestPlayerController(const FObjectInitializer& ObjectInitializer) :
	Super(ObjectInitializer)
{
	PlayerCameraManagerClass = ACityBuilderTestPlayerCameraManager::StaticClass();
}

ACityBuilderTestPlayerCameraManager::ACityBuilderTestPlayerCameraManager(const FObjectInitializer& ObjectInitializer) :
	Super(ObjectInitializer)
{
	// Empty
}

ACityBuilderTestDebugFlyPawn::ACityBuilderTestDebugFlyPawn() : Super()
{
	// Disable collision by default
	USphereComponent* Collision = GetCollisionComponent();
	Collision->SetCollisionEnabled(ECollisionEnabled::NoCollision);
}

float ACityBuilderTestDebugFlyPawn::GetMovementSpeed() const
{
	return bFastMovement ? FMath::LerpStable(NormalMovementSpeed, FastMovementSpeed, FastMovementLerpAlpha) : NormalMovementSpeed;
}

void ACityBuilderTestDebugFlyPawn::MoveForward(float Val)
{
	Super::MoveForward(Val * GetMovementSpeed());
}

void ACityBuilderTestDebugFlyPawn::MoveRight(float Val)
{
	Super::MoveRight(Val * GetMovementSpeed());
}

void ACityBuilderTestDebugFlyPawn::MoveUp_World(float Val)
{
	Super::MoveUp_World(Val * GetMovementSpeed());
}

void USnappyFlycamMovement::ApplyControlInputToVelocity(float DeltaTime)
{
	Velocity = 60.0f * DeltaTime * GetPendingInputVector();
	ConsumeInputVector();
}
