// Copyright 2023 WorldBLD. All rights reserved. 

#pragma once

#include "CoreMinimal.h"

class UStaticMesh;

#include "StreetScatterData.generated.h"

///////////////////////////////////////////////////////////////////////////////////////////////////

USTRUCT(BlueprintType)
struct FStreetScatterData
{
	GENERATED_BODY()

	/** The meshes that can be randomly chosen to be placed. */
	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category="Data")
	TArray<TObjectPtr<UStaticMesh>> MeshesToChooseFrom;

	/** Minimum distance from the center of the street. */
	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category="Data")
	float MinOffset {0.0f};

	/** Maximum distance from the center of the street. */
	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category="Data")
	float MaxOffset {0.0f};

	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category="Data")
	float MinDistanceBetweenMeshes {500.0f};

	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category="Data")
	float MaxDistanceBetweenMeshes {500.0f};

	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category="Data")
	bool bRandomizeRotation {false};

	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category="Data", Meta=(EditCondition="bRandomizeRotation"))
	float RotationOffset {0.0f};

	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category="Data")
	float ZOffset {1.0f};

	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category="Data")
	float YScale {1.0f};

	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category="Data")
	float MinScale {1.0f};

	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category="Data")
	float MaxScale {1.0f};

	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category="Data")
	float IntersectionOffset {500.0f};

	/** Whether to cast a ray towards the road to find the location at which to spawn the mesh. */
	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category="Data")
	bool bUseTrace {false};

	/** Please add a variable description */
	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category="Data")
	bool AlignToZ {false};

	/** (Requires HISM scatter to be disabled) Allows meshes to simulate physics when something collides with them. */
	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category="Data")
	bool bDestructible {false};

	/** (must be above 0 to take effect) The distance from the camera at which HISM instances will be culled. */
	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category="Data")
	int32 CullDistance {0};

	/** If destructible is enabled, this is the physical mass of the object. */
	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category="Data", Meta=(EditCondition="bDestructible"))
	float Mass {1000.0f};

	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category="Data")
	bool bUseChildActor {false};

	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category="Data", Meta=(EditCondition="bUseChildActor"))
	TSubclassOf<AActor> ChildActorClass;
};

///////////////////////////////////////////////////////////////////////////////////////////////////
