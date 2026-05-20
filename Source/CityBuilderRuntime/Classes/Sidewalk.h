// Copyright 2023 WorldBLD. All rights reserved. 

#pragma once

#include "CoreMinimal.h"
#include "DynameshActor.h"
#include "Sidewalk.generated.h"


UCLASS()
class CITYBUILDERRUNTIME_API ASidewalk : public ADynameshActor
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintImplementableEvent, BlueprintCallable, Category="RoadV2")
	void RebuildMesh() const;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Meta = (ExposeOnSpawn = true), Category = "RoadV2")  class ARoad* ParentRoadV2;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="RoadV2")  float SidewalkWidthV2 {600};
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="RoadV2")  float SidewalkHeightV2 {60};
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="RoadV2")  bool bSide {false};
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="RoadV2")  TArray<FVector2D> SpacingV2;	
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="RoadV2")  FVector2D MeshDensity { FVector2D(1.0f, 1.0f) };
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="RoadV2")  FVector2D MeshOffset { FVector2D(0.0f, 0.0f) };	
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="RoadV2")  FVector2D OverallGlobalUVScale = FVector2D(1.0f, 1.0f);	
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="RoadV2")  FVector2D OverallUVOffset { FVector2D(0.0f, 0.0f) };

public:
	UFUNCTION(BlueprintCallable, Category = "RoadV2|Utils")
	void TryMigrateData();

protected:

	// Actually performs data migration. If anything changed, return true.
	UFUNCTION(BlueprintImplementableEvent, Category = "RoadV2|Utils")
	bool PerformDataMigration();

	bool bDataMigrated{ false };

	
};
