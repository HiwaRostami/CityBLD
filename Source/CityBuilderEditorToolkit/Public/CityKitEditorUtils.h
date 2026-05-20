// Copyright WorldBLD LLC. All rights reserved. 

#pragma once

#include "CoreMinimal.h"
#include "UDynamicMesh.h"

#include "AssetRegistry/AssetRegistryModule.h"

#include "Kismet/BlueprintFunctionLibrary.h"
#include "HitProxies.h"

//#include "MeshUtilities.h"
//#include "MeshMergeModule.h"
#include "Editor/MergeActors/Private/MergeProxyUtils/Utils.h"
//#include "ContentBrowserModule.h"
//#include "IContentBrowserSingleton.h"
//#include "Engine/StaticMeshActor.h"
//#include "ObjectTools.h"



#include "CityKitEditorUtils.generated.h"

USTRUCT(BlueprintType)
struct FCityKitCleanupParams
{
	GENERATED_BODY()
	
	// The "Source of Truth" (the thing we consolidate into).
	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category="CityBLD")
	FString SourceOfTruthAssetPath;

	// The comparable directory (the assets we suspect should be cleaned up).
	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category="CityBLD")
	FString CleanupAssetPath;

	// String types of assets that are required (non-matchers are removed).
	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category="CityBLD")
	TArray<FString> RequiredAssetTypes;

	// String types of assets that are ignored (matchers are removed).
	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category="CityBLD")
	TArray<FString> IgnoredAssetTypes;
};

USTRUCT(BlueprintType)
struct FCityKitCleanupInfo
{
	GENERATED_BODY()

	// Mapping of "Cleanup Asset" ==> "Source of Truth Asset" by literal string path.
	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category="CityBLD")
	TMap<FString, FString> CleanupToTruthAssetMap;

	// Simply counts the number of assets by type.
	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category="CityBLD")
	TMap<FString, int32> AssetCountsByType;
};

USTRUCT(BlueprintType)
struct FCityKitCleanupResult
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category="CityBLD")
	int32 AssetsConsolidated {0};

	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category="CityBLD")
	int32 AssetsFailedToConsolidate {0};

	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category="CityBLD")
	TArray<FString> Errors;
};

USTRUCT(BlueprintType)
struct FBulkReferencersParams
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category="Params")
	FString FolderPath;

	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category="Params")
	TArray<FString> RequiredFolders;

	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category="Params")
	TArray<FString> IgnoredFolders;

	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category="Params")
	TArray<FString> FocusAssets;
};

USTRUCT(BlueprintType)
struct FBulkReferencerSet
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category="Result")
	TArray<FString> ReferencesIn;

	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category="Result")
	TArray<FString> ReferencesOut;
};

USTRUCT(BlueprintType)
struct FBulkReferencersResult
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category="Result")
	FBulkReferencerSet FolderReferences;

	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category="Result")
	TMap<FString, FBulkReferencerSet> FocusAssetReferences;
};

UENUM(BlueprintType)
enum class ECityBldLicenseState : uint8
{
	NotFound = 0,
	Invalid,
	NoMatch,
	Expired,
	Licensed,
	Trial,
	TrialAlreadyUsed
};

UCLASS()
class UCityKitEditorUtils : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:

	///////////////////////////////////////////////////////////////////////////////////////////////

	// Compares the literal asset names between two folders and emits the list of asset pairs that can be consolidated.
	// SEE: DeduplicateCityBuildAssets()
	UFUNCTION(BlueprintCallable, Category="CityBuilderEditor|CityKits")
	static void GatherCityBuildAssetsToDeduplicate(FCityKitCleanupParams CleanupParams, FCityKitCleanupInfo& OutInfo);

	// Takes the result from `GatherCityBuildAssetsToDeduplicate()` and actually performs asset consolidation.
	UFUNCTION(BlueprintCallable, Category="CityBuilderEditor|CityKits")
	static void DeduplicateCityBuildAssets(FCityKitCleanupParams CleanupParams, const FCityKitCleanupInfo& InInfo, FCityKitCleanupResult& OutResult);

	///////////////////////////////////////////////////////////////////////////////////////////////

	// Finds the list of references crossing the barrier of a particular folder. 
	UFUNCTION(BlueprintCallable, Category="CityBuilderEditor|Utils")
	static void BulkFindReferencersAcrossFolder(FBulkReferencersParams Params, FBulkReferencersResult& OutResult);
	
	///////////////////////////////////////////////////////////////////////////////////////////////

	UFUNCTION(BlueprintPure, Category="CityBuilderEditor|Utils")
	static bool MouseIsHoveringOverViewport(bool bGame, bool bLevelEditor, bool bPreview);

	UFUNCTION(BlueprintPure, Category="CityBuilderEditor|Utils")
	static bool GetMousePositionInLevelEditorViewport(FVector2D& OutViewportPosition);

	///////////////////////////////////////////////////////////////////////////////////////////////

	UFUNCTION(BlueprintCallable, Category="CityBuilderEditor|Utils")
	static void OpenLevelByAssetReference(TSoftObjectPtr<UWorld> LevelReference);

	UFUNCTION(BlueprintCallable, Category="CityBuilderEditor|Utils")
	static void OpenLevelByDataAsset(TSoftObjectPtr<class UUntrackedLevelReferenceAsset> LevelReferenceAsset);

	UFUNCTION(BlueprintCallable, Category="CityBuilderEditor|Utils")
	static void OpenExternalUrlLinkInWebBrowser(const FString& Url);

	///////////////////////////////////////////////////////////////////////////////////////////////

	// Equivalent to "File > Refresh All nodes" followed by "Compile"
	UFUNCTION(BlueprintCallable, Category="CityBuilderEditor|Utils")
	static void RefreshAndRecompileBlueprint(class UBlueprint* Blueprint);

	///////////////////////////////////////////////////////////////////////////////////////////////

	UFUNCTION(BlueprintCallable, Category="CityBuilderEditor|Utils")
	static FString GetPlatformUserUniqueId();

	UFUNCTION(BlueprintCallable, Category="CityBuilderEditor|Utils")
	static void CopyTextToClipboard(FString Text);

	// Whether or not the current user is licensed to use the CityBLD Editor tools.
	// NOTE: This returns "ECityBldLicenseState::Licensed" in Source distributions because it would
	//       be trivial to remove these checks from their tools.
	UFUNCTION(BlueprintCallable, Category="CityBuilderEditor|Utils")
	static ECityBldLicenseState CheckLicenseStatus();


	//Clear the activation records for testing
	UFUNCTION(BlueprintCallable, Category="CityBuilderEditor|Utils")
	static void ClearActivations();

	//////////////////////////////////////////////////////////////////////////////////////////////////

	static FString Internal_GetPlatformUserUniqueId();

	/////////////////////////////////////////////////
#if WITH_EDITOR
	UFUNCTION(BlueprintCallable, Category="CityBuilder|Util", meta = (DevelopmentOnly))
	static UStaticMesh* MakeStaticMeshFromDynamic(UObject* Owner, class UDynamicMesh* FromDynamicMesh);

	//Bakes any given mesh components, including Spline Meshes, down to a single Static Mesh asset. FinalPackagePath should be the desired package path, for example: /Game/CityBLD/Meshes/Generated/MyNewMeshAsset
	UFUNCTION(BlueprintCallable, Category="CityBuilderEditor|Utils")
	static AStaticMeshActor* BakeSplineMeshesToStaticMesh(const FString& FinalPackagePath, TArray<AActor*> SplineMeshActors, bool bSpawnStaticMeshActors, bool bDeleteSourceActors);

	static TArray<TSharedPtr<FMergeComponentData>> GetComponentDataFromActors(TArray<AActor*> TargetActors);

	static AStaticMeshActor* RunMeshMergeOp(const bool& bSpawnNewActors, const bool& bDeleteSourceActors, const FString& PackageName, const TArray<TSharedPtr<FMergeComponentData>>& SelectedComponents);
	
#endif
	
};

UCLASS(Blueprintable, BlueprintType)
class UUntrackedLevelReferenceAsset : public UDataAsset
{
	GENERATED_BODY()
public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Reference", Meta=(Untracked))
	TSoftObjectPtr<UWorld> LevelReference;
};

///////////////////////////////////////////////////////////////////////////////////////////////////
