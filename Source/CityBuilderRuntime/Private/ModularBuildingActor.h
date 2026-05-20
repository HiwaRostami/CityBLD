//Copyright WorldBLD LLC. All rights reserved.

#pragma once

#include "GameFramework/Actor.h"
#include "ModularBuildingActor.generated.h"



UCLASS()
class CITYBUILDERRUNTIME_API AModularBuildingActor : public AActor
{
	GENERATED_BODY()

	DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnBuildingParametersChanged);

	// This float is used on the backend and tracks the height at which we are currently placing modules
	// - meta=(AllowPrivateAccess=true) lets blueprints access this private variable
	UPROPERTY(meta = (AllowPrivateAccess = true))
	float HeightOfNextFloor;

	//This saves the length of the corner mesh for use in future calculations
	UPROPERTY(meta = (AllowPrivateAccess = true))
	float CornerMeshLength;

	UPROPERTY(meta = (AllowPrivateAccess = true))
	TObjectPtr<UStaticMesh> LastPlacedMesh;

	UPROPERTY(meta = (AllowPrivateAccess = true))
	int32 IndexOfLastPlacedMesh;

	UPROPERTY(meta = (AllowPrivateAccess = true))
	FRotator RotationOfLongestSide;

	UPROPERTY(BlueprintAssignable, Category = "Building")
	FOnBuildingParametersChanged OnBuildingParametersChanged;
	
public:	
	// Sets default values for this actor's properties
	AModularBuildingActor();

	// Getter functions to access the value from blueprints if needed
	// BlueprintPure means it has no side effects and can be executed in the editor
	UFUNCTION(BlueprintPure, Category = "Data")
	float GetHeightOfNextFloor() const { return HeightOfNextFloor; }
	
	UFUNCTION(BlueprintPure, Category = "Data")
	float GetCornerMeshLength() const { return CornerMeshLength; }

	UFUNCTION(BlueprintCallable, Category = "Backend")
	UStaticMesh* GetLastPlacedMesh() const { return LastPlacedMesh; }

	UFUNCTION(BlueprintCallable, Category = "Backend")
	int32 GetIndexOfLastPlacedMesh() const { return IndexOfLastPlacedMesh; }

	UFUNCTION(BlueprintPure, Category = "Backend")
	FRotator GetRotationOfLongestSide() const { return RotationOfLongestSide; }

	// Setter functions for blueprint access
	// BlueprintCallable allows it to be called from Editor Utility Widgets
	UFUNCTION(BlueprintCallable, Category = "Data")
	void SetHeightOfNextFloor(float NewValue) { HeightOfNextFloor = NewValue; }

	UFUNCTION(BlueprintCallable, Category = "Data")
	void SetCornerMeshLength(float NewValue) { CornerMeshLength = NewValue; }

	UFUNCTION(BlueprintCallable, Category = "Backend")
	void SetLastPlacedMesh(UStaticMesh* NewMesh) { LastPlacedMesh = NewMesh; }

	UFUNCTION(BlueprintCallable, Category = "Backend")
	void SetIndexOfLastPlacedMesh(int32 NewValue) { IndexOfLastPlacedMesh = NewValue; }

	UFUNCTION(BlueprintCallable, Category = "Backend")
	void SetRotationOfLongestSide(FRotator NewRotation) { RotationOfLongestSide = NewRotation; }

#if WITH_EDITOR
	virtual void PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent) override;
#endif
};
