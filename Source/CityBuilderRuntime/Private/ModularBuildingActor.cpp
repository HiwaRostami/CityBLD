//Copyright WorldBLD LLC. All rights reserved.

#include "ModularBuildingActor.h"

#include "CitySplineAlgorithms.h"

// Sets default values
AModularBuildingActor::AModularBuildingActor()
{
 	// Tick is disabled to keep this actor as lightweight as possible
	PrimaryActorTick.bCanEverTick = false;

	USceneComponent* SceneRoot = CreateDefaultSubobject<USceneComponent>(TEXT("SceneRoot"));
	RootComponent = SceneRoot;

	// Initialize our backend variables
	HeightOfNextFloor = 0.0f;

	CornerMeshLength = 0.0f;

	LastPlacedMesh = nullptr; 
	
	IndexOfLastPlacedMesh = 0;

	RotationOfLongestSide.Roll = 0.0f;
	RotationOfLongestSide.Pitch = 0.0f;
	RotationOfLongestSide.Yaw = 0.0f;
}

#if WITH_EDITOR
void AModularBuildingActor::PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent)
{
	Super::PostEditChangeProperty(PropertyChangedEvent);
	UE_LOG(LogCityBuild, Log, TEXT("Posteditchangeproperty called"));
	OnBuildingParametersChanged.Broadcast();
}
#endif

