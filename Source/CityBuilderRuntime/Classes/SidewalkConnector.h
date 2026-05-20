// Copyright 2023 WorldBLD. All rights reserved. 

#pragma once

#include "CoreMinimal.h"
#include "DynameshActor.h"
#include "SidewalkConnector.generated.h"



UCLASS()
class CITYBUILDERRUNTIME_API ASidewalkConnector : public ADynameshActor
{
	GENERATED_BODY()

public:

	UFUNCTION(BlueprintImplementableEvent, BlueprintCallable, Category="RoadV2")
	void RebuildMesh() const;
	
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="RoadV2") 
	FVector2D Height;	
	
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="RoadV2") 
	FVector Begin;
	
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="RoadV2") 
	FVector End;
	
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="RoadV2") 
	TArray<FVector> ExtentLeftPoints;
	
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="RoadV2") 
	TArray<FVector> ExtentRightPoints;
	
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="RoadV2") 
	FVector Intersection;
	
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="RoadV2") 
	int32 Samples;
	
	///////////////////////////////////////////////////////////////////////////////////////////////

	UFUNCTION(BlueprintCallable, Category="RoadV2|Utils")
	void TryMigrateData();

protected:
	
	// Actually performs data migration. If anything changed, return true.
	UFUNCTION(BlueprintImplementableEvent, Category="RoadV2|Utils")
	bool PerformDataMigration();

	bool bDataMigrated {false};

};
