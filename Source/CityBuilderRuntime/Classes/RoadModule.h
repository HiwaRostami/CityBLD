// Copyright WorldBLD LLC. All rights reserved. 

#pragma once

#include "CoreMinimal.h"
#include "DynameshActor.h"
#include "GameplayTagContainer.h"

#include "RoadTypes.h"
#include "ISplineVizCustomizerInterface.h"

#include "RoadModule.generated.h"

USTRUCT(BlueprintType, Blueprintable)
struct CITYBUILDERRUNTIME_API FSpawnModulesParams
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Roads")
	FString PresetName;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Roads")
	FString StreetStyleName;

	// DEPRECATED: The module classes to spawn. SEE: ModulesToSpawn
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Roads")
	TArray<UClass*> Classes;

	// DEPRECATED: Predefined modules positions - Left, Right, Center. SEE: ModulesToSpawn
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Roads")
	TArray<int> Positions;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Roads")
	TArray<FSpawnModuleDesc> ModulesToSpawn;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Roads")
	bool bSpawnBridges{ false };
};

UCLASS()
class CITYBUILDERRUNTIME_API ARoadModule : public ADynameshActor, public ISplineVizCustomizerInterface
{
	GENERATED_BODY()

public:

	ARoadModule(const FObjectInitializer& ObjectInitializer);

public:

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Road")
	bool bShowSplines {false};

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Road")
	UCurveFloat* PolylineProfile{ nullptr };

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Road")
	FVector SplineOffset{ 0.0f };

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Road")
	AActor* Parent{ nullptr };

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Road")
	ERoadModulePosition ModulePosition { ERoadModulePosition::Center };

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Road")
	FName ModuleEdgeId {NAME_None};

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Road")
	FGameplayTagContainer ModuleEdgeTags;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Road")
	bool bIsBridgeModule{ false };

	UFUNCTION(BlueprintImplementableEvent, Category = "Road")
	void GetModuleWidth(float& Width);

	UFUNCTION(BlueprintCallable, Category = "Road")
	UDynamicMesh* Update();

protected:

	virtual FSplineVizCustomizations SplineViz_GetCustomizations_Implementation(const class UActorComponent* Component) const override;

};