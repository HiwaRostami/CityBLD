// Copyright 2023 WorldBLD. All rights reserved.

#pragma once

#include "CoreMinimal.h"
#include "LineTypes.h"
#include "Curve/GeneralPolygon2.h"
#include "DynameshActor.h"
#include "GeometryScript/MeshSelectionFunctions.h"
#include "ModularBuilding.generated.h"

using namespace UE::Geometry;

UENUM(BlueprintType)
enum class EBuildingSideType : uint8
{		
	Primary,
	Secondary,
	Firewall
};

UENUM(BlueprintType)
enum class ERegionType : uint8
{
	None = 0,
	Level,
	Entrance,
	Hall,
	Stairs,
	Elevator,
	Region,
	SubRegion,
	Room,
	Street,
	Backyard,
	Building
};

UENUM(BlueprintType)
enum class EModulePlacementMode : uint8
{
	PerWall,	
	Overall
};

UENUM(BlueprintType)
enum class EModulePlacementMethod : uint8
{
	Repeat,	
	Random,
	Custom
};

UENUM(BlueprintType)
enum class EMeshModuleType : uint8
{
	None,
	Wall,
	Corner,
	Floor,
	Ceiling,
	Door,
	Window
};

UENUM(BlueprintType)
enum class EPlacementSide : uint8
{
	Inside,
	Outside,
	Both,
	Center
};

struct FSegmentPoint
{
	FVector2D Pos;
	int Segment;
	double Extent;
};

struct FEntrance
{
	// Inner(Hall) and Outer(Building) region points
	FSegmentPoint Inner;
	FSegmentPoint Outer;

	// Self region points
	FSegmentPoint SelfInner;
	FSegmentPoint SelfOuter;

	// Centerline points
	TArray<FVector2d> Path;

	double Width = 400.0; 

};

struct FRegion
{
	FName Name { NAME_None };
	ERegionType Type { ERegionType::None };
	FPolygon2d Poly;
	bool bReverted {false};

	FRegion* Parent {nullptr};
	TArray<FRegion*> SubRegions;
	
	TArray<TTuple<FRegion*, FDoubleRange>> NeighboursRanges;
	TArray<FDoubleRange> MeshModulesRanges;
	TArray<EMeshModuleType> MeshModulesTypes;

	FRegion() {}

	~FRegion()
	{
		int Num = SubRegions.Num();
		for (int i = Num - 1; i >= 0; i--)
		{
			if (SubRegions[i])
			{
				FRegion* SubReg = SubRegions[i];
				SubRegions.RemoveAt(i);				
				delete SubReg;
			}
		}
	};
	
	FRegion(const TArray<FVector2d>& Points, ERegionType Type = ERegionType::None, const FName Name = NAME_None)
		: Name(Name), Type(Type)
	{		
		SetPoints(Points);		
	}

	void SetPoints(const TArray<FVector2d>& Points)
	{				
		Poly.SetVertices(Points);
		if (Poly.IsClockwise())
		{
			Poly.Reverse();
			bReverted = true;
		}	
	}

	void GetNeihborsAt(double Distance, TArray<FRegion*>& Regions) const
	{
		for (auto& RP : NeighboursRanges)
		{
			const FDoubleRange& Range = RP.Get<1>();

			if (!Range.HasLowerBound() || !Range.HasUpperBound())
				continue;

			double A = Range.GetLowerBoundValue();
			double B = Range.GetUpperBoundValue();

			if ((A < Distance || FMath::IsNearlyEqual(A, Distance, 0.1)) && 
				(B > Distance || FMath::IsNearlyEqual(B, Distance, 0.1)))
			{
				Regions.Push(RP.Get<0>());
			}
		}		
	}

	void FindOverlappingRanges(const FDoubleRange& Range, const FRegion* Region, TArray<TTuple<FDoubleRange, FDoubleRange>>& OutRanges);

	void FindNeighboursRanges(TArray<FRegion*>* NeighbourRegions = nullptr);

	// Result: -1 = Both regions indices, 0 - Only self, 1 - Only other
	void FindAdjacentSegments(const FRegion* Other, TArray<int>& OutAdjacent, int Result = -1, double MinOverlapLen = 1.0, double MaxDist = 0.1, double DotThresh = 0.01) const;
	
	void FindAdjacentSegments(const FSegment2d& Segment, TArray<int>& OutAdjacent, double MinOverlapLen = 1.0, double MaxDist = 0.1, double DotThresh = 0.01) const;

	bool MergeAdjacent(const FRegion* Other, TArray<FVector2d>& OutPoints, TArray<FRegion*>& OutNeighbours, double MinOverlapLen = 1.0, double MaxDist = 1.0, double DotThresh = 0.01) const;

	double GetWallsLen(const TArray<ERegionType>& WallTypes);

	int GetDepth() const;

	FString GetTypeName() const
	{
		UEnum* RegionTypeEnum = FindObject<UEnum>(nullptr, TEXT("/Script/CityBuilderRuntime.ERegionType"), true);
		return RegionTypeEnum->GetNameStringByIndex((int)Type);
	}

	void GetAllSubRegions(TArray<FRegion*>& OutSubRegions)
	{
		OutSubRegions.Append(SubRegions);
		for (FRegion* SubRegion : SubRegions)		
			SubRegion->GetAllSubRegions(OutSubRegions);		
	};


};
 
struct FRegionsPlacementParameters
{
	int NumRegions {1};
	TArray<FVector2d> Dimensions;
	bool bAllowRotation {true};
	EPlacementSide Side {EPlacementSide::Inside};	
};

struct FMeshModule
{
	UStaticMesh* StaticMesh {nullptr};
	EMeshModuleType Type {EMeshModuleType::None};
	FTransform Offset {FTransform::Identity};
	
};

USTRUCT(BlueprintType)
struct FMeshModulesSet
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category = "Building")
	FName Name {NAME_None};

	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category = "Building")
	bool bEnabled {true};

	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category = "Building") 
	TArray<UStaticMesh*> Meshes;

	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category = "Building")
	EMeshModuleType Type { EMeshModuleType::None };

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Building")
	TArray<ERegionType> Appearance;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Building", meta = (EditCondition = "Type != EMeshModuleType::Floor", EditConditionHides))
	TArray<ERegionType> NeighbourAppearance;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Building")
	EPlacementSide Side{ EPlacementSide::Inside };

	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category = "Building")
	EModulePlacementMethod PlacementMethod { EModulePlacementMethod::Repeat };
	
	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category = "Building", meta = (EditCondition = "Type != EMeshModuleType::Floor", EditConditionHides))
	EModulePlacementMode PlacementMode { EModulePlacementMode::PerWall };
		
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Building")
	FVector2f Dimensions {1.0f, 1.0f};
	
	/////////////////////////////////////////////////////////////	

	UPROPERTY(BlueprintReadWrite, Category = "Building")
	bool bAdvanced {false};

	UPROPERTY(BlueprintReadWrite, Category = "Building", meta = (EditCondition = "bAdvanced && Type == EMeshModuleType::Wall", EditConditionHides))
	TArray<EMeshModuleType> IgnoreRegionModules;
	

		
};

struct FMeshModulesPreset
{
	TArray<FMeshModulesSet> MeshModuleSets;
};

struct FModuleSequencePlacementParameters
{		
	double Height {0.0};
	FVector2d MaxScale {0.5, 2.0};
};

struct FWallModulesPlacementParameters
{
	FTransform Transform {FTransform::Identity};
	double Height {0.0};	
	FVector2i Dimensions {0, 0};	
	EPlacementSide Side { EPlacementSide::Center };
	FVector2d Offset {0.0, 0.0};
	EModulePlacementMethod ModeX{ EModulePlacementMethod::Repeat };
	EModulePlacementMethod ModeY{ EModulePlacementMethod::Repeat };
	bool bScaleTofitX {true};
	bool bScaleTofitY {true};
};

struct FFloorModulesPlacementParameters
{
	FTransform Transform{ FTransform::Identity };	
	FVector2i Dimensions{ -1, 1 };
	EPlacementSide Side{ EPlacementSide::Center };	
	EModulePlacementMethod ModeX{ EModulePlacementMethod::Repeat };
	EModulePlacementMethod ModeY{ EModulePlacementMethod::Repeat };
};

struct FWindowsPlacementParameters
{	
	int Step {0};
	double Interval {0.0};
	double BeginOffset {0.0};
	double EndOffset {0.0};

	// TODO: use bitmask
	TArray<ERegionType> Appearance;
	TArray<ERegionType> NeighbourAppearance;

};

struct FFLoorPlanGenerationParameters
{
	FPolygon2d Poly;
	TArray<FDoubleRange> Windows;
	TArray<FVector2d> EntrancePoints;
	TArray<FRegion*> CopyRegions;

	int NumStairways {0};
	int NumElevators {0};

	double MinHallWidth{ 400.0 };

};

USTRUCT(BlueprintType)
struct FDoorsPlacementParameters
{
	GENERATED_BODY()	

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Building")
	FString Name;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Building")
	ERegionType Region { ERegionType::None };

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Building")
	ERegionType Neighbour {ERegionType::None};

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Building")
	int MaxDoors {0};

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Building")
	int MaxDoorsPerWall {0};		
};

USTRUCT(BlueprintType)
struct FBuildingParameters
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category = "Building")
	TArray<FVector> Contour;

	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category = "Building")
	double ContourInset {0.0};

	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category = "Building")
	bool bInsetContourAuto {false};

	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category = "Building")
	TArray<EBuildingSideType> WallTypes;

	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category = "Building")
	float BuildingHeight{ 0.0f };

	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category = "Building")
	TArray<float> LevelsHeights;

	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category = "Building")
	TArray<UStaticMesh*> Meshes;

	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category = "Building")
	TArray<FTransform> EntrancePoints;
};

UCLASS(BlueprintType)
class CITYBUILDERRUNTIME_API AModularBuilding : public ADynameshActor
{
	GENERATED_BODY()

public:

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Building", meta = (TitleProperty = "Name"))
	TArray<FMeshModulesSet> MeshModuleSets;
			
	/*UFUNCTION(BlueprintImplementableEvent, Category = "Building")
	void GetBuildingParameters(FBuildingParameters& OutParameters);	*/

	AModularBuilding(const FObjectInitializer& ObjectInitializer);
#if WITH_EDITOR
	virtual void PostEditChangeProperty(FPropertyChangedEvent& Event) override;		
	virtual void PostEditChangeChainProperty(FPropertyChangedChainEvent& PropertyChangedEvent) override;
#endif

	virtual void OnRebuildGeneratedMesh_Implementation(UDynamicMesh* TargetMesh) 
	{
		GeometryTest();
	}

private:
	
	FBuildingParameters BuildingParameters;
	
	TArray<double> LevelsZ;
	double BuildingStartZ {0.0};

	// All module meshes combined in one mesh
	UDynamicMesh* MeshModulesPalette;

	// Selection for each mesh in pallette
	TMap<UStaticMesh*, FGeometryScriptMeshSelection> MeshSelection;		

	TArray<FMeshModule> MeshModules;

	FRegion* Building {nullptr};

	TArray<FRegion*> OutdoorRegions;
			
	TArray<TTuple<FSegmentPoint, FVector2d>> Stairways;

	void Initialize(const FBuildingParameters& BuildingParameters);	
	void InitializeMeshModules();
	void LoadMeshModules(const TArray<UStaticMesh*>& StaticMeshes, TArray<UDynamicMesh*>& DynMeshes, bool bReset = true);

	bool ValidateBuilding();	
	bool ValidateRegions(const TArray<FRegion*>& Regions);
	bool ValidateBuildingParameters();
	void Reset();
	FRegion* FindRegion(FName Name);
	void FindRegions(int LevelIdx, int RegionIdx, TArray<FRegion*>& Regions);
	
	// Floor plan generation

	void FindEntrancePaths(const FRegion* Outer, const FRegion* Inner, const TArray<FVector2d>& EntrancePoints, TArray<FEntrance>& OutEntrancePaths);
	void MakeEntranceRegions(const FRegion* Outer, const FRegion* Inner, TArray<FEntrance>& EntrancePaths, TArray<FRegion*>& OutRegions);
	
	void MakeRegionsOnBorder(
		FRegion* Region,
		const FRegionsPlacementParameters& Params,
		TArray<FRegion*>& OutRegions,		
		bool (*PlacementValidator)(FRegion* NewRegion, FRegion* Building) = nullptr
	);
	
	void MakeMainRegions(FRegion* Outer, TArray<FRegion*>& OutRegions);
	void MakeSubRegions(FRegion* Region, const TArray<FDoubleRange>* IgnoreRanges = nullptr, bool bDDraw = false); 

	FRegion* MakeFloorPlan(const FFLoorPlanGenerationParameters& Parameters);
	
	
	void MakeDummyWindowsPositions(const FRegion* Level, TArray<FDoubleRange>& OutRanges);
	void MakeDummyDoorsPositions(TArray<FRegion*>& Regions, TArray<FMeshModulesSet*>& MeshSets);


	// Mesh-modules placement 

	void MakeMeshSetsModules(const TArray<FMeshModulesSet*>& MeshSets, TArray<FMeshModule>& OutModules, TArray<int>& OutMeshSetOffset);
	TArray<FMeshModulesSet*> GetValidMeshSets() const;

	void MakeRegionWallsModulesSequence(
		const FRegion* Region,
		const FDoubleRange& Range,
		const TArray<FMeshModule>& Modules,
		const TArray<int>& ModulesOffsets,
		const TArray<FMeshModulesSet*>& MeshSets,
		const FModuleSequencePlacementParameters& Parameters,
		TArray<FMeshModule>& OutModules,
		TArray<FDoubleRange>& OutRanges
	);
	
	// Mesh generation
		
	void MakeFloorMesh(const FPolygon2d Poly, double Height, UDynamicMesh* TargetMesh, const TArray<FMeshModulesSet*>& MeshSets, const FFloorModulesPlacementParameters& Params);		
	void BuildRegionWallsGeometry(const FRegion* Region, UDynamicMesh* TargetMesh, double Height, const TArray<FMeshModule>& Modules, const TArray<FDoubleRange>& Ranges);

	void MakeRegionWallModules(
		const FRegion* Region, 
		const TArray<FMeshModulesSet*>& RegionSets, 
		EPlacementSide Side, 
		double Height,
		TArray<FDoubleRange>& RegionWallsRanges, 
		TArray<FMeshModule>& RegionWallsModules
	);


	virtual void OnTotalRebuild_Implementation() override;
	virtual void Destroyed() override;

	////////////////////////////////////////////////////////////////////////////////////////////////////////////

	// Debug stuff

public:
	
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Building")
	bool bDebug{ true };

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Building", meta = (EditCondition = "bDebug", EditConditionHides))
	int ActiveLevel { -1 };

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Building", meta = (EditCondition = "bDebug", EditConditionHides))
	int ActiveRegion{ -1 };

	//UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Building", meta = (EditCondition = "bDebug", EditConditionHides))
	int Segment{ -1 };

	//UPROPERTY(BlueprintReadWrite, Category = "Building", meta = (EditCondition = "bDebug", EditConditionHides))
	int DbgDepth{ -1 };

	//UPROPERTY(BlueprintReadWrite, Category = "Building", meta = (MakeEditWidget, EditCondition = "bDebug", EditConditionHides))
	TArray<FVector> DbgEntrance;
	 
	/*UPROPERTY(BlueprintReadWrite, Category = "Building", meta = (EditCondition = "bDebug", EditConditionHides))
	int NumStairways{ 1 };

	UPROPERTY(BlueprintReadWrite, Category = "Building", meta = (EditCondition = "bDebug", EditConditionHides))
	int NumElevators{ 1 };*/

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Building", meta = (EditCondition = "bDebug", EditConditionHides))
	TArray<ERegionType> IgnoreRegionsTypes;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Building", meta = (TitleProperty = "Name"))
	TArray<FDoorsPlacementParameters> DoorsPlacementParameters;

	float Wall1Width{ 200.0 };
	float Wall2Width{ 300.0 };

	UPROPERTY(BlueprintReadWrite, Category = "Building")
	EModulePlacementMethod DbgModuleSelection { EModulePlacementMethod::Repeat };
	
	UPROPERTY(BlueprintReadWrite, Category = "Building") UMaterialInterface* DbgMaterial{ nullptr };
	UPROPERTY(BlueprintReadWrite, Category = "Building") float LevelHeight{ 0.0 };
	UPROPERTY(BlueprintReadWrite, Category = "Building") double EntranceWidth{ 400.0 };
	UPROPERTY(BlueprintReadWrite, Category = "Building") double MinSubRegionArea{ 1e6 };	
	UPROPERTY(BlueprintReadWrite, Category = "Building") double MinRegionArea{ 1e6 };		
	UPROPERTY(BlueprintReadWrite, Category = "Building")  TArray<FVector> StairwaysDimensions;
	UPROPERTY(BlueprintReadWrite, Category = "Building")  TArray<FVector> ElevatorsDimensions;
	UPROPERTY(BlueprintReadWrite, Category = "Building") double MinWallModuleScale{ 0.75 };

	//////////////////////////////////////////////////////////////////////////

	UFUNCTION(BlueprintCallable, Category = "Building")
	void InteriorTest(FBuildingParameters InParameters);

	UFUNCTION(BlueprintCallable, CallInEditor, Category = "Building") void DebugDraw();
	UFUNCTION(BlueprintCallable, CallInEditor, Category = "Building") void DebugDrawRanges();
	//UFUNCTION(BlueprintCallable, CallInEditor, Category = "Building") void DebugDrawHallRanges();
	
	UFUNCTION(BlueprintCallable, CallInEditor, Category = "Building") void Stats();
	UFUNCTION(BlueprintCallable, CallInEditor, Category = "Building") void ResetMesh()
	{
		UDynamicMesh* MainMesh = DynamicMeshComponent->GetDynamicMesh();
		MainMesh->Reset();
	}
	
	UFUNCTION(BlueprintCallable, CallInEditor, Category = "Building") void GeometryTest();

	UFUNCTION(BlueprintCallable, CallInEditor, Category = "Building") void Test();

	UFUNCTION(BlueprintCallable, Category = "Building") void DrawRegionsByType(const TArray<ERegionType>& Types, bool Flush = true, int Level = -1, int Region = -1);

	inline const UObject* GetWorldObject() { return (const UObject*)GetWorld(); };

	////////////////////////////////////////////////////////////////////////////////////////////////////////////


};
