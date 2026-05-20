// Copyright WorldBLD LLC. All rights reserved. 

#include "CityKitEditorUtils.h"

#include "CityEditorToolkit.h"
#include "CityBuilderRuntimeSettings.h"
#include "CityKitBase.h"
#include "CityBuilderEditorToolkitModule.h"

#include "AssetRegistry/AssetRegistryModule.h"
#include "Interfaces/IPluginManager.h"
#include "ObjectTools.h"
#include "FileHelpers.h"
#include "Misc/ScopedSlowTask.h"
#include "Misc/ConfigCacheIni.h"
#include "Interfaces/IPluginManager.h"

#include "Widgets/SWidget.h"
#include "Widgets/SViewport.h"
#include "SEditorViewport.h"
#include "LevelEditorViewport.h"
#include "EditorViewportClient.h"
#include "Dialogs/Dialogs.h"

#include "EditorAssetLibrary.h"
#include "AssetManagerEditorModule.h"
#include "Kismet2/BlueprintEditorUtils.h"
#include "Kismet2/KismetEditorUtilities.h"

#include "DynamicMeshToMeshDescription.h"
#include "MeshConversionOptions.h"
#include "StaticMeshAttributes.h"
#include "StaticMeshOperations.h"
#include "StaticMeshResources.h"
#include "UDynamicMesh.h"
#include "AssetUtils/CreateStaticMeshUtil.h"
#include "AssetUtils/StaticMeshMaterialUtil.h"
#include "ConversionUtils/SceneComponentToDynamicMesh.h"
#include "Engine/StaticMesh.h"
#include "MaterialDomain.h"
#include "PhysicsEngine/BodySetup.h"
#include "GeometryScript/MeshAssetFunctions.h"
#include "MeshUtilities.h"
#include "MeshMergeModule.h"

#include "ContentBrowserModule.h"
#include "IContentBrowserSingleton.h"
#include "StayInYourLane.h"
#include "Engine/StaticMeshActor.h"
#include "MeshMerge/MeshMergingSettings.h"


#include "HAL/PlatformApplicationMisc.h"

#if PLATFORM_WINDOWS
#include "Windows/WindowsSystemIncludes.h"
#pragma pack (push,8)
#include "Windows/AllowWindowsPlatformTypes.h"
#include <WinBase.h>
#include "Windows/HideWindowsPlatformTypes.h"
#pragma pack (pop)
#else
/// @TODO: Other platforms
#endif



namespace
{
	UStaticMesh* CreateTransientStaticMesh(UObject* Owner, UE::AssetUtils::FStaticMeshAssetOptions& Options)
	{
		UStaticMesh* NewStaticMesh = NewObject<UStaticMesh>(Owner, NAME_None, RF_Transactional);

		// initialize the MeshDescription SourceModel LODs
		int32 UseNumSourceModels = FMath::Max(1, Options.NumSourceModels);
		NewStaticMesh->SetNumSourceModels(UseNumSourceModels);
		for (int32 i = 0; i < UseNumSourceModels; ++i)
		{
			FMeshBuildSettings& BuildSettings = NewStaticMesh->GetSourceModel(i).BuildSettings;

			BuildSettings.bRecomputeNormals = false;
			BuildSettings.bRecomputeTangents = true;
			BuildSettings.bGenerateLightmapUVs = false;
			BuildSettings.bUseFullPrecisionUVs = false;
			BuildSettings.bBuildReversedIndexBuffer = true;

			NewStaticMesh->CreateMeshDescription(i);
		}

		// create physics body and configure appropriately
		NewStaticMesh->CreateBodySetup();
		NewStaticMesh->GetBodySetup()->CollisionTraceFlag = Options.CollisionType;

		// Must always have one material slot.
		int32 UseNumMaterialSlots = FMath::Max(1, Options.NumMaterialSlots);
		// initialize list of Static Materials. Set Default Surface Material in each slot if no
		// other Material was provided. Derive slot names from material names 
		TArray<FStaticMaterial> StaticMaterials;
		for (int32 MatIdx = 0; MatIdx < UseNumMaterialSlots; ++MatIdx)
		{
			FStaticMaterial NewMaterial;
			// fallback to default material if no material is found
			if (MatIdx < Options.AssetMaterials.Num() && Options.AssetMaterials[MatIdx] != nullptr)
			{
				NewMaterial.MaterialInterface = Options.AssetMaterials[MatIdx];
				NewMaterial.MaterialSlotName = UE::AssetUtils::GenerateNewMaterialSlotName(
					StaticMaterials, NewMaterial.MaterialInterface, MatIdx);
			}
			else
			{
				NewMaterial.MaterialInterface = UMaterial::GetDefaultMaterial(MD_Surface);
				NewMaterial.MaterialSlotName = UE::AssetUtils::GenerateNewMaterialSlotName(
					StaticMaterials, nullptr, MatIdx);
			}
			NewMaterial.ImportedMaterialSlotName = NewMaterial.MaterialSlotName;
			NewMaterial.UVChannelData = FMeshUVChannelInfo(1.f);
			// this avoids an ensure in  UStaticMesh::GetUVChannelData
			StaticMaterials.Add(NewMaterial);
		}
		NewStaticMesh->SetStaticMaterials(StaticMaterials);


		// determine maximum number of sections across all mesh LODs
		int32 MaxNumSections = 0;

		// if options included SourceModel meshes, copy them over
		if (Options.SourceMeshes.MoveMeshDescriptions.Num() > 0)
		{
			if (ensure(Options.SourceMeshes.MoveMeshDescriptions.Num() == UseNumSourceModels))
			{
				for (int32 i = 0; i < UseNumSourceModels; ++i)
				{
					FMeshDescription* Mesh = NewStaticMesh->GetMeshDescription(i);
					*Mesh = MoveTemp(*Options.SourceMeshes.MoveMeshDescriptions[i]);
					MaxNumSections = FMath::Max(MaxNumSections, Mesh->PolygonGroups().Num());
					NewStaticMesh->CommitMeshDescription(i);
				}
			}
		}
		else if (Options.SourceMeshes.MeshDescriptions.Num() > 0)
		{
			if (ensure(Options.SourceMeshes.MeshDescriptions.Num() == UseNumSourceModels))
			{
				for (int32 i = 0; i < UseNumSourceModels; ++i)
				{
					FMeshDescription* Mesh = NewStaticMesh->GetMeshDescription(i);
					*Mesh = *Options.SourceMeshes.MeshDescriptions[i];
					MaxNumSections = FMath::Max(MaxNumSections, Mesh->PolygonGroups().Num());
					NewStaticMesh->CommitMeshDescription(i);
				}
			}
		}
		else if (Options.SourceMeshes.DynamicMeshes.Num() > 0)
		{
			if (ensure(Options.SourceMeshes.DynamicMeshes.Num() == UseNumSourceModels))
			{
				for (int32 i = 0; i < UseNumSourceModels; ++i)
				{
					FMeshDescription* Mesh = NewStaticMesh->GetMeshDescription(i);
					FConversionToMeshDescriptionOptions ConverterOptions;
					ConverterOptions.bConvertBackToNonManifold = Options.bConvertBackToNonManifold;
					FDynamicMeshToMeshDescription Converter(ConverterOptions);
					Converter.Convert(Options.SourceMeshes.DynamicMeshes[i], *Mesh, !Options.bEnableRecomputeTangents);
					MaxNumSections = FMath::Max(MaxNumSections, Mesh->PolygonGroups().Num());
					NewStaticMesh->CommitMeshDescription(i);
				}
			}
		}

		// Ensure that we have a Material Slot for each Section that exists on the mesh.
		// This is not technically correct as the Sections on the MeshDescription (ie PolygonGroups)
		// may reference any MaterialSlot (via the PolygonGroup::ImportedMaterialSlotName attribute),
		// so it is valid for there to be fewer Materials than Sections. *However* if a Section does
		// not have an ImportedMaterialSlotName, then the Section Index is used as Material Slot Index,
		// and if that Material Slot Index does not exist, we are in a bit of an undefined state, for
		// example the Section will not appear in the Static Mesh Editor, and various other code that
		// does not properly handle Sections/Slots will be broken. 
		// So, some of these extra Slots may be unused, but this is not a catastrophe. Note that the
		// extra Slots will end up with no Material assigned.
		int32 CurNumValidSections = UseNumMaterialSlots;
		while (CurNumValidSections < MaxNumSections)
		{
			NewStaticMesh->GetStaticMaterials().Add(FStaticMaterial());
			CurNumValidSections++;
		}

		// populate section info map
		FMeshSectionInfoMap SectionInfoMap;
		for (int32 LODIndex = 0; LODIndex < UseNumSourceModels; ++LODIndex)
		{
			if (FMeshDescription* Mesh = NewStaticMesh->GetMeshDescription(LODIndex))
			{
				FStaticMeshConstAttributes MeshDescriptionAttributes(*Mesh);
				TPolygonGroupAttributesConstRef<FName> MaterialSlotNames = MeshDescriptionAttributes.
					GetPolygonGroupMaterialSlotNames();
				int32 SectionIndex = 0;
				for (FPolygonGroupID PolygonGroupID : Mesh->PolygonGroups().GetElementIDs())
				{
					// Material index is either from the matching material slot name or the section index if that name is not found
					int32 MaterialIndex = INDEX_NONE;
					if (MaterialSlotNames[PolygonGroupID] != FName())
					{
						MaterialIndex = NewStaticMesh->GetStaticMaterials().IndexOfByPredicate(
							[&MaterialSlotName = MaterialSlotNames[PolygonGroupID]](
							const FStaticMaterial& StaticMaterial)
							{
								return StaticMaterial.MaterialSlotName == MaterialSlotName;
							}
						);
					}
					if (MaterialIndex == INDEX_NONE)
					{
						MaterialIndex = SectionIndex;
					}
					SectionInfoMap.Set(LODIndex, SectionIndex, FMeshSectionInfo(MaterialIndex));
					SectionIndex++;
				}
			}
		}
		NewStaticMesh->GetSectionInfoMap().CopyFrom(SectionInfoMap);
		NewStaticMesh->GetOriginalSectionInfoMap().CopyFrom(SectionInfoMap);

		// Nanite options
		NewStaticMesh->NaniteSettings.bEnabled = false;
		if (Options.bGenerateNaniteEnabledMesh)
		{
			NewStaticMesh->NaniteSettings = Options.NaniteSettings;
		}

		// Ray tracing
		NewStaticMesh->bSupportRayTracing = Options.bSupportRayTracing;

		// Distance field
		NewStaticMesh->bGenerateMeshDistanceField = Options.bAllowDistanceField;

		// Set the initial overall static mesh lightmap settings to match the first lightmap build settings
		if (Options.bGenerateLightmapUVs)
		{
			FMeshBuildSettings& BuildSettings = NewStaticMesh->GetSourceModel(0).BuildSettings;
			NewStaticMesh->SetLightMapCoordinateIndex(BuildSettings.DstLightmapIndex);
			NewStaticMesh->SetLightMapResolution(BuildSettings.MinLightmapResolution);
		}

		[[maybe_unused]] bool MarkedDirty = NewStaticMesh->MarkPackageDirty();
		if (Options.bDeferPostEditChange == false)
		{
			NewStaticMesh->PostEditChange();
		}

		return NewStaticMesh;
	}
}

#define LOCTEXT_NAMESPACE "CityEditorToolkit"

static void GrabDefaultCityBuildContentPath(FCityKitCleanupParams& InOutCleanupParams);

void UCityKitEditorUtils::GatherCityBuildAssetsToDeduplicate(
	FCityKitCleanupParams CleanupParams,
	FCityKitCleanupInfo& OutInfo)
{
	OutInfo = FCityKitCleanupInfo();
	if (CleanupParams.CleanupAssetPath.IsEmpty())
	{
		return;
	}

	GrabDefaultCityBuildContentPath(CleanupParams);

	// Go through the assets in CleanupParams.SourceOfTruthAssetPath and compare them
	// to ones in CleanupParams.CleanupAssetPath. If there are name matches, then we
	// should try and use the SourceOfTruthAsset and delete the "duplicate" one.

	FAssetRegistryModule& AssetRegistryModule = FModuleManager::LoadModuleChecked<FAssetRegistryModule>("AssetRegistry");
	if (AssetRegistryModule.Get().IsLoadingAssets())
	{
		UE_LOG(LogCityBuildEditor, Error, TEXT("[UCityKitEditorUtils::GatherCityBuildAssetsToDeduplicate] Assets are not done loading! Aborting."));
		return;
	}

	TArray<FString> AssetsInMainPlugin = UEditorAssetLibrary::ListAssets(CleanupParams.SourceOfTruthAssetPath, /* Recursive */ true);
	TArray<FString> AssetsInOtherPlugin = UEditorAssetLibrary::ListAssets(CleanupParams.CleanupAssetPath, /* Recursive */ true);
	
	TMap<FString, FString> MainAssetNamesToPaths;
	TSet<FString> MainAssetNameSet;
	TMap<FString, FString> OtherAssetNamesToPaths;
	TSet<FString> OtherAssetNameSet;
	TMap<FString, FString> AssetNameToType;

	auto ProcessAssets = [&](const TArray<FString>& AssetList, TMap<FString, FString>& AssetMap, TSet<FString>& NameSet)
	{
		for (const FString& AssetPath : AssetList)
		{
			FAssetData AssetData = AssetRegistryModule.Get().GetAssetByObjectPath(FSoftObjectPath(AssetPath));
			NameSet.Add(AssetData.AssetName.ToString());
			AssetMap.Emplace(AssetData.AssetName.ToString(), AssetPath);
			AssetNameToType.Emplace(AssetData.AssetName.ToString()) = AssetData.AssetClassPath.ToString();
		}
	};

	ProcessAssets(AssetsInMainPlugin, MainAssetNamesToPaths, MainAssetNameSet);
	ProcessAssets(AssetsInOtherPlugin, OtherAssetNamesToPaths, OtherAssetNameSet);

	TArray<FString> SharedAssetNames = OtherAssetNameSet.Intersect(MainAssetNameSet).Array();
	for (const FString& AssetName : SharedAssetNames)
	{
		const FString& AssetType = AssetNameToType[AssetName];
		if ((!CleanupParams.RequiredAssetTypes.IsEmpty() && !CleanupParams.RequiredAssetTypes.Contains(AssetType)) || 
				CleanupParams.IgnoredAssetTypes.Contains(AssetType))
		{
			continue;
		}

		const FString& OtherAssetPath = OtherAssetNamesToPaths[AssetName];
		const FString& MainAssetPath = MainAssetNamesToPaths[AssetName];
		OutInfo.CleanupToTruthAssetMap.Emplace(OtherAssetPath, MainAssetPath);
		OutInfo.AssetCountsByType.FindOrAdd(AssetType, 0) += 1;
	}
}

void UCityKitEditorUtils::DeduplicateCityBuildAssets(
	FCityKitCleanupParams CleanupParams, 
	const FCityKitCleanupInfo& InInfo,
	FCityKitCleanupResult& OutResult)
{
	OutResult = FCityKitCleanupResult();

	if (CleanupParams.CleanupAssetPath.IsEmpty() || CleanupParams.SourceOfTruthAssetPath.IsEmpty() || InInfo.CleanupToTruthAssetMap.IsEmpty())
	{
		return;
	}

	FAssetRegistryModule& AssetRegistryModule = FModuleManager::LoadModuleChecked<FAssetRegistryModule>("AssetRegistry");
	if (AssetRegistryModule.Get().IsLoadingAssets())
	{
		UE_LOG(LogCityBuildEditor, Error, TEXT("[UCityKitEditorUtils::DeduplicateCityBuildAssets] Assets are not done loading! Aborting."));
		return;
	}

	// Do the consolidation
	{
		TMap<FString, FString> CleanupToTruthAssetMap = InInfo.CleanupToTruthAssetMap;
		FScopedSlowTask SlowTask(CleanupToTruthAssetMap.Num(), LOCTEXT("BulkAssetConsolidation", "Consolidating Assets..."));
		SlowTask.MakeDialog();

		for (const auto& AssetKVP : CleanupToTruthAssetMap)
		{
			SlowTask.EnterProgressFrame(1, FText::FromString(AssetKVP.Key));

			const FString& DupeAssetPath = AssetKVP.Key;
			const FString& MainAssetPath = AssetKVP.Value;

			FAssetData DupeAssetData = AssetRegistryModule.Get().GetAssetByObjectPath(FSoftObjectPath(DupeAssetPath));
			FAssetData MainAssetData = AssetRegistryModule.Get().GetAssetByObjectPath(FSoftObjectPath(MainAssetPath));

			UObject* ObjectToConsolidateTo = MainAssetData.GetAsset();
			TArray<UObject*> FinalConsolidationObjects = { DupeAssetData.GetAsset() };

			if (!IsValid(ObjectToConsolidateTo) || FinalConsolidationObjects.IsEmpty() || !IsValid(FinalConsolidationObjects[0]))
			{
				OutResult.Errors.Add(FString::Printf(TEXT("Failed to consolidate %s ==> %s (does not exist)"), *DupeAssetPath, *MainAssetPath));
				continue;
			}

			ObjectTools::FConsolidationResults ConsResults = ObjectTools::ConsolidateObjects(ObjectToConsolidateTo, FinalConsolidationObjects, /* bShowDeleteConfirmation */ false);
			const bool bSavePackagesChecked = true;

			// Check if the user has specified if they'd like to save the dirtied packages post-consolidation
			if (bSavePackagesChecked)
			{
				// If the consolidation went off successfully with no failed objects, prompt the user to checkout/save the packages dirtied by the operation
				if ((ConsResults.DirtiedPackages.Num() > 0) && (ConsResults.FailedConsolidationObjs.Num() == 0))
				{
					OutResult.AssetsConsolidated += 1;
				}
				// If the consolidation resulted in failed (partially consolidated) objects, do not save, and inform the user no save attempt was made
				else if (ConsResults.FailedConsolidationObjs.Num() > 0)
				{
					OutResult.AssetsFailedToConsolidate += 1;
					OutResult.Errors.Add(FString::Printf(TEXT("Failed to consolidate %s ==> %s (ObjectTools::ConsolidateObjects)"), *DupeAssetPath, *MainAssetPath));
				}
			}
		}
	}
}

static void GrabDefaultCityBuildContentPath(FCityKitCleanupParams& InOutCleanupParams)
{
	if (InOutCleanupParams.SourceOfTruthAssetPath.IsEmpty())
	{
		TSharedPtr<IPlugin> Plugin = IPluginManager::Get().FindPlugin(TEXT("CityBLD"));
		InOutCleanupParams.SourceOfTruthAssetPath = Plugin->GetContentDir();
	}
}

void UCityKitEditorUtils::BulkFindReferencersAcrossFolder(FBulkReferencersParams Params, FBulkReferencersResult& OutResult)
{
	OutResult = FBulkReferencersResult();

	if (Params.FolderPath.IsEmpty())
	{
		// Nothing to do.
		return;
	}

	FAssetRegistryModule& AssetRegistryModule = FModuleManager::LoadModuleChecked<FAssetRegistryModule>(TEXT("AssetRegistry"));
	IAssetRegistry& AssetRegistry = AssetRegistryModule.Get();
	FAssetManagerDependencyQuery Query;
		
	if (AssetRegistry.IsLoadingAssets())
	{
		UE_LOG(LogCityBuildEditor, Error, TEXT("[UCityKitEditorUtils::BulkFindReferencersAcrossFolder] Assets are not done loading! Aborting."));
		return;
	}

	TArray<FString> AssetsInFolder = UEditorAssetLibrary::ListAssets(Params.FolderPath, /* Recursive */ true);
	TMap<FString, TArray<FAssetDependency>> DependencyMap;
	TMap<FString, TArray<FAssetDependency>> ReferencerMap;
	TMap<FString, TArray<FString>> FocusMap;
	{
		FScopedSlowTask SlowTask(AssetsInFolder.Num(), LOCTEXT("FindAssetReferences", "Finding Folder References..."));
		SlowTask.MakeDialog();

		for (const FString& AssetPath : AssetsInFolder)
		{
			SlowTask.EnterProgressFrame(1, FText::FromString(AssetPath));

			FString AssetPackageName = FPackageName::ObjectPathToPackageName(AssetPath);
			FAssetIdentifier AssetId = FAssetIdentifier::FromString(AssetPackageName);

			TArray<FAssetDependency>& LinksToAsset = ReferencerMap.FindOrAdd(AssetPath);
			if (!AssetRegistry.GetReferencers(AssetId, LinksToAsset, Query.Categories, Query.Flags))
			{
				UE_LOG(LogCityBuildEditor, Error, TEXT("[UCityKitEditorUtils::BulkFindReferencersAcrossFolder] Failed to find referencers for asset %s"), *AssetPath);
			}

			TArray<FAssetDependency>& LinksFromAsset = DependencyMap.FindOrAdd(AssetPath);
			if (!AssetRegistry.GetDependencies(AssetId, LinksFromAsset, Query.Categories, Query.Flags))
			{
				UE_LOG(LogCityBuildEditor, Error, TEXT("[UCityKitEditorUtils::BulkFindReferencersAcrossFolder] Failed to find dependencies for asset %s"), *AssetPath);
			}
		}
	}

	using LocalPairType = TPair< TMap<FString, TArray<FAssetDependency>>*, TArray<FString>* >;
	TArray<LocalPairType> LinkIteration = {
		LocalPairType(&ReferencerMap, &OutResult.FolderReferences.ReferencesIn),
		LocalPairType(&DependencyMap, &OutResult.FolderReferences.ReferencesOut),
	};

	for (const FString& FocusAsset : Params.FocusAssets)
	{
		OutResult.FocusAssetReferences.FindOrAdd(FocusAsset);
	}

	for (const auto& KVP : LinkIteration)
	{
		const TMap<FString, TArray<FAssetDependency>>& LinkData = *KVP.Key;
		TArray<FString>& OutData = *KVP.Value;

		for (const auto& LinkKVP : LinkData)
		{
			for (const FAssetDependency& Link : LinkKVP.Value)
			{
				FString AssetString = Link.AssetId.ToString();
				if (!AssetString.StartsWith(Params.FolderPath))
				{
					bool bCanAdd = true;
					// Check required folders.
					if (!Params.RequiredFolders.IsEmpty())
					{
						bCanAdd = false;
						for (const FString& RequiredFolder : Params.RequiredFolders)
						{
							if (AssetString.StartsWith(RequiredFolder))
							{
								bCanAdd = true;
								break;
							}
						}
					}

					// Check ignored folders
					if (!Params.IgnoredFolders.IsEmpty())
					{
						for (const FString& IgnoredFolder : Params.IgnoredFolders)
						{
							if (AssetString.StartsWith(IgnoredFolder))
							{
								bCanAdd = false;
								break;
							}
						}
					}

					if (bCanAdd)
					{
						OutData.AddUnique(AssetString);
					}

					if (FBulkReferencerSet* FocusSet = OutResult.FocusAssetReferences.Find(AssetString))
					{
						if (&OutData == &OutResult.FolderReferences.ReferencesIn)
						{
							FocusSet->ReferencesOut.AddUnique(LinkKVP.Key);
						}
						else
						{
							FocusSet->ReferencesIn.AddUnique(LinkKVP.Key);
						}
					}
				}
			}
		}
	}

	OutResult.FolderReferences.ReferencesIn.Sort();
	OutResult.FolderReferences.ReferencesOut.Sort();

	for (auto& FocusKVP : OutResult.FocusAssetReferences)
	{
		FocusKVP.Value.ReferencesIn.Sort();
		FocusKVP.Value.ReferencesOut.Sort();
	}
}

#undef LOCTEXT_NAMESPACE

///////////////////////////////////////////////////////////////////////////////////////////////////

bool UCityKitEditorUtils::MouseIsHoveringOverViewport(bool bGame, bool bLevelEditor, bool bPreview)
{
	bool bIsHovering = false;

	// SEE: https://forums.unrealengine.com/t/checking-if-mouse-is-under-a-widget-or-viewport/636337
	FWidgetPath Path = FSlateApplication::Get().LocateWindowUnderMouse(FSlateApplication::Get().GetCursorPos(), FSlateApplication::Get().GetInteractiveTopLevelWindows(), true);

	if (Path.IsValid() && GEditor)
	{
		if (bLevelEditor)
		{
			for (FLevelEditorViewportClient* LevelVC : GEditor->GetLevelViewportClients())
			{
				TSharedPtr<SEditorViewport> ViewportWidget = LevelVC->GetEditorViewportWidget();
				if (ViewportWidget.IsValid() && Path.ContainsWidget(ViewportWidget.Get()))
				{
					bIsHovering = true;
				}
			}
		}

		if (bGame)
		{
			TSharedPtr<SViewport> GameViewport = FSlateApplication::Get().GetGameViewport();
			if (GameViewport.IsValid() && Path.ContainsWidget(GameViewport.Get()))
			{
				bIsHovering = true;
			}
		}

		if (bPreview)
		{
			for (FEditorViewportClient* EditorVC : GEditor->GetAllViewportClients())
			{
				TSharedPtr<SEditorViewport> ViewportWidget = EditorVC->GetEditorViewportWidget();
				if (!EditorVC->IsLevelEditorClient() && ViewportWidget.IsValid() && Path.ContainsWidget(ViewportWidget.Get()))
				{
					bIsHovering = true;
				}
			}
		}
	}

	return bIsHovering;
}

bool UCityKitEditorUtils::GetMousePositionInLevelEditorViewport(FVector2D& OutViewportPosition)
{
	bool bFound = false;
	if (FSlateApplication::IsInitialized() && GEditor)
	{
		FWidgetPath Path = FSlateApplication::Get().LocateWindowUnderMouse(FSlateApplication::Get().GetCursorPos(), FSlateApplication::Get().GetInteractiveTopLevelWindows(), true);

		if (Path.IsValid())
		{
			FVector2D MouseLocation = FSlateApplication::Get().GetCursorPos();
			for (FLevelEditorViewportClient* LevelVC : GEditor->GetLevelViewportClients())
			{
				TSharedPtr<SEditorViewport> ViewportWidget = LevelVC->GetEditorViewportWidget();
				if (ViewportWidget.IsValid() && Path.ContainsWidget(ViewportWidget.Get()))
				{
					FGeometry ViewportGeo = ViewportWidget->GetCachedGeometry();
					OutViewportPosition = ViewportGeo.AbsoluteToLocal(MouseLocation);
					bFound = true;
					break;
				}
			}
		}
	}

	return bFound;
}

///////////////////////////////////////////////////////////////////////////////////////////////////

void UCityKitEditorUtils::OpenLevelByAssetReference(TSoftObjectPtr<UWorld> LevelReference)
{
	if (!LevelReference.IsNull())
	{
		const FString LevelName = FPackageName::ObjectPathToPackageName(LevelReference.ToString());
		const FString FileToOpen = FPackageName::LongPackageNameToFilename(LevelName, FPackageName::GetMapPackageExtension());
		const bool bLoadAsTemplate = false;
		const bool bShowProgress = true;
		FEditorFileUtils::LoadMap(FileToOpen, bLoadAsTemplate, bShowProgress);
	}
}

void UCityKitEditorUtils::OpenLevelByDataAsset(TSoftObjectPtr<class UUntrackedLevelReferenceAsset> LevelReferenceAsset)
{
	if (LevelReferenceAsset.IsNull())
	{
		if (UUntrackedLevelReferenceAsset* Asset = LevelReferenceAsset.LoadSynchronous())
		{
			OpenLevelByAssetReference(Asset->LevelReference);
		}
	}
}

#define LOCTEXT_NAMESPACE "CityEditorToolkit"

void UCityKitEditorUtils::OpenExternalUrlLinkInWebBrowser(const FString& Url)
{
	if (Url.StartsWith(TEXT("http")) || Url.StartsWith(TEXT("https")))
	{
		FText Message = LOCTEXT("OpeningURLMessage", "You are about to open an external URL. This will open your web browser. Do you want to proceed?");
		FText URLDialog = LOCTEXT("OpeningURLTitle", "Open external link");

		FSuppressableWarningDialog::FSetupInfo Info(Message, URLDialog, "SuppressOpenURLWarning");
		Info.ConfirmText = LOCTEXT("OpenURL_yes", "Yes");
		Info.CancelText = LOCTEXT("OpenURL_no", "No");
		FSuppressableWarningDialog OpenURLWarning(Info);
		if (OpenURLWarning.ShowModal() != FSuppressableWarningDialog::Cancel)
		{
			FPlatformProcess::LaunchURL(*Url, nullptr, nullptr);
		}
	}
}

#undef LOCTEXT_NAMESPACE

void UCityKitEditorUtils::RefreshAndRecompileBlueprint(class UBlueprint* Blueprint)
{
	if (IsValid(Blueprint))
	{
		FBlueprintEditorUtils::RefreshAllNodes(Blueprint);
		FKismetEditorUtilities::CompileBlueprint(Blueprint, EBlueprintCompileOptions::SkipGarbageCollection);
	}
}

///////////////////////////////////////////////////////////////////////////////////////////////////

#if PLATFORM_WINDOWS

static FString Platform_GetHwid()
{
	FString Id = FString(TEXT("(unknown)"));
#if 0 // NOTE: We could use this but it may change when docking your laptop
	HW_PROFILE_INFO hwProfileInfo;
	if (GetCurrentHwProfile(&hwProfileInfo))
	{
		Id = hwProfileInfo.szHwProfileGuid;
	}
#else // This appears to be something the user can access with needing to run a script
	TArray<TCHAR> Output;
	Output.AddZeroed(128);
	DWORD OutBytes = (DWORD)Output.Num();
	if (RegGetValue(HKEY_LOCAL_MACHINE, TEXT("SOFTWARE\\Microsoft\\SQMClient"), TEXT("MachineID"), RRF_RT_REG_SZ, nullptr,
		Output.GetData(), &OutBytes) == ERROR_SUCCESS)
	{
		Id = FString(OutBytes, Output.GetData());
	}
#endif

	return Id;
}
#else // Unsupported platform
static FString Platform_GetHwid()
{
	return FString(TEXT("(unsupported)"));
}
#endif

FString UCityKitEditorUtils::GetPlatformUserUniqueId()
{
	return Internal_GetPlatformUserUniqueId();
}

ECityBldLicenseState UCityKitEditorUtils::CheckLicenseStatus()
{
	ECityBldLicenseState Ret {ECityBldLicenseState::Licensed};
	int32 PrevExpiry {0};
	CITYBLD_CHECK_LANE(Ret);
// [PROD-REM] START
	static ECityBldLicenseState CachedRet {ECityBldLicenseState::Licensed};
	if (CachedRet != Ret)
	{
		CachedRet = Ret;
		if (UCityBuilderEdMode* EdMode = UCityBuilderEdMode::GetCityBuilderEdMode())
		{
			EdMode->PostLicSettingsChanged();
		}
	}
// [PROD-REM] END
	return Ret;
}



void UCityKitEditorUtils::ClearActivations()
{
	CITYBLD_CLEAR_ACTIVATIONS();
}

FString UCityKitEditorUtils::Internal_GetPlatformUserUniqueId()
{
	FString HWID = FPlatformMisc::GetDeviceId();
	if (HWID.IsEmpty())
	{
		HWID = Platform_GetHwid();
	}

	if (HWID.IsEmpty())
	{
		HWID = TEXT("(unknown)");
	}

	HWID.ReplaceInline(TEXT("{"), TEXT(""));
	HWID.ReplaceInline(TEXT("}"), TEXT(""));
	
	return HWID;
}

#if WITH_EDITOR
UStaticMesh* UCityKitEditorUtils::MakeStaticMeshFromDynamic(UObject* Owner, class UDynamicMesh* FromDynamicMesh)
{
	
	if(Owner == nullptr || FromDynamicMesh == nullptr)
	{
		return nullptr;
	}

	FGeometryScriptMeshWriteLOD TargetLOD;
	const int32 UseLODIndex = FMath::Clamp(TargetLOD.LODIndex, 0, MAX_STATIC_MESH_LODS);
	FlushRenderingCommands();

	UE::AssetUtils::FStaticMeshAssetOptions InitialOptions;
	UStaticMesh* ToStaticMeshAsset = CreateTransientStaticMesh(Owner, InitialOptions);
	ToStaticMeshAsset->Modify();

	auto ConfigureBuildSettings = [](FStaticMeshSourceModel& SourceModel) -> FVector
	{
		FMeshBuildSettings& BuildSettings = SourceModel.BuildSettings;
		BuildSettings.bRecomputeNormals = false;
		BuildSettings.bRecomputeTangents = false;
		BuildSettings.bRemoveDegenerates = false;
		return BuildSettings.BuildScale3D;
	};
	
	auto ApplyInverseBuildScale = [](FMeshDescription& MeshDescription, FVector BuildScale)
	{
		if (BuildScale.Equals(FVector::OneVector))
		{
			return;
		}

		FTransform InverseBuildScaleTransform = FTransform::Identity;
		FVector InverseBuildScale;
		// Safely invert BuildScale
		for (int32 Idx = 0; Idx < 3; ++Idx)
		{
			InverseBuildScale[Idx] = FMath::IsNearlyZero(BuildScale[Idx], FMathd::Epsilon) ? 1.0 : 1.0 / BuildScale[Idx];
		}
		InverseBuildScaleTransform.SetScale3D(InverseBuildScale);
		FStaticMeshOperations::ApplyTransform(MeshDescription, InverseBuildScaleTransform, true); // use correct normal transforms
	};

	if (TargetLOD.bWriteHiResSource)
	{
		// update model build settings
		const FVector BuildScale = ConfigureBuildSettings(ToStaticMeshAsset->GetHiResSourceModel());

		ToStaticMeshAsset->ModifyHiResMeshDescription();
		FMeshDescription* NewHiResMD = ToStaticMeshAsset->CreateHiResMeshDescription();

		FConversionToMeshDescriptionOptions ConversionOptions;
		FDynamicMeshToMeshDescription Converter(ConversionOptions);
		FromDynamicMesh->ProcessMesh([&](const FDynamicMesh3& ReadMesh)
		{
			Converter.Convert(&ReadMesh, *NewHiResMD, true);
		});

		ApplyInverseBuildScale(*NewHiResMD, BuildScale);

		ToStaticMeshAsset->CommitHiResMeshDescription();
	}
	else
	{
		if (ToStaticMeshAsset->GetNumSourceModels() < UseLODIndex+1)
		{
			ToStaticMeshAsset->SetNumSourceModels(UseLODIndex+1);
		}

		// update model build settings
		const FVector BuildScale = ConfigureBuildSettings(ToStaticMeshAsset->GetSourceModel(UseLODIndex));

		FMeshDescription* MeshDescription = ToStaticMeshAsset->GetMeshDescription(UseLODIndex);
		if (MeshDescription == nullptr)
		{
			MeshDescription = ToStaticMeshAsset->CreateMeshDescription(UseLODIndex);
		}

		ToStaticMeshAsset->ModifyMeshDescription(UseLODIndex);

		const TArray<int32> MaterialIDMap = UE::Conversion::GetPolygonGroupToMaterialIndexMap(ToStaticMeshAsset, UE::Conversion::EMeshLODType::SourceModel, UseLODIndex);
		FDynamicMeshToMeshDescription Converter;
		Converter.SetMaterialIDMapFromInverseMap(MaterialIDMap);
		
		FromDynamicMesh->ProcessMesh([&](const FDynamicMesh3& ReadMesh)
		{
			Converter.Convert(&ReadMesh, *MeshDescription, true);
		});

		ApplyInverseBuildScale(*MeshDescription, BuildScale);

		// Setting to prevent the standard static mesh reduction from running and replacing the render LOD.
		FStaticMeshSourceModel& ThisSourceModel = ToStaticMeshAsset->GetSourceModel(UseLODIndex);
		ThisSourceModel.ResetReductionSetting();

		ToStaticMeshAsset->CommitMeshDescription(UseLODIndex);
	}

	ToStaticMeshAsset->PostEditChange();
	return ToStaticMeshAsset;

}

AStaticMeshActor* UCityKitEditorUtils::BakeSplineMeshesToStaticMesh(const FString& FinalPackagePath, TArray<AActor*> SplineMeshActors, bool bSpawnStaticMeshActors, bool bDeleteSourceActors)
{
	TArray<TSharedPtr<FMergeComponentData>> ComponentsData = GetComponentDataFromActors(SplineMeshActors);

	AStaticMeshActor* OutSMActor = RunMeshMergeOp(bSpawnStaticMeshActors, bDeleteSourceActors, FinalPackagePath, ComponentsData);
	
	if (OutSMActor)
	{
		return OutSMActor;
	}
	else
	{
		return nullptr;
	}
}

TArray<TSharedPtr<FMergeComponentData>> UCityKitEditorUtils::GetComponentDataFromActors(TArray<AActor*> TargetActors)
{
	TArray<TSharedPtr<FMergeComponentData>> OutComponentsData;

	TSet<AActor*> Actors;

	for (AActor* Actor : TargetActors)
	{
		if (Actor)
		{
			Actors.Add(Actor);

			// Add child actors & actors found under foundations
			Actor->EditorGetUnderlyingActors(Actors);
		}
	}

	for (AActor* Actor : Actors)
	{
		check(Actor != nullptr);

		TArray<UPrimitiveComponent*> PrimComponents;
		Actor->GetComponents(PrimComponents);
		for (UPrimitiveComponent* PrimComponent : PrimComponents)
		{
			bool bInclude = false; // Should put into UI list
			bool bShouldIncorporate = false; // Should default to part of merged mesh
			bool bIsMesh = false;
			if (UStaticMeshComponent* StaticMeshComponent = Cast<UStaticMeshComponent>(PrimComponent))
			{
				bShouldIncorporate = (StaticMeshComponent->GetStaticMesh() != nullptr);
				bInclude = true;
				bIsMesh = true;
			}

			if (bInclude)
			{
				OutComponentsData.Add(TSharedPtr<FMergeComponentData>(new FMergeComponentData(PrimComponent)));
				TSharedPtr<FMergeComponentData>& ComponentData = OutComponentsData.Last();
				ComponentData->bShouldIncorporate = bShouldIncorporate;
			}
		}
	}

	return OutComponentsData;
}

AStaticMeshActor* UCityKitEditorUtils::RunMeshMergeOp(const bool& bSpawnNewActors, const bool& bDeleteSourceActors, const FString& PackageName, const TArray<TSharedPtr<FMergeComponentData>>& SelectedComponents)
{
	//Load in module with utilities for merging meshes
	const IMeshMergeUtilities& MeshUtilities = FModuleManager::Get().LoadModuleChecked<IMeshMergeModule>("MeshMergeUtilities").GetUtilities();

	AStaticMeshActor* MergedActor = nullptr;
	
	//Store all the levels & sublevels that the actors being merged are in
	TArray<ULevel*> UniqueLevels;

	// This restriction is only for replacement of selected actors with merged mesh actor
	if (UniqueLevels.Num() > 1 && bSpawnNewActors)
	{
		FText Message = NSLOCTEXT("UnrealEd", "FailedToMergeActorsSublevels_Msg", "The selected actors should be in the same level");
		const FText Title = NSLOCTEXT("UnrealEd", "FailedToMergeActors_Title", "Unable to merge actors");
		FMessageDialog::Open(EAppMsgType::Ok, Message, Title);
		return nullptr;
	}

	//Store all the actors being affected
	TArray<AActor*> Actors;
	//BuildActorsListFromMergeComponentsData(SelectedComponents, Actors, bReplaceSourceActors ? &UniqueLevels : nullptr);

	for (const TSharedPtr<FMergeComponentData>& SelectedComponent : SelectedComponents)
	{
		if (SelectedComponent->PrimComponent.IsValid())
		{
			AActor* Actor = SelectedComponent->PrimComponent.Get()->GetOwner();
			Actors.AddUnique(Actor);
			UniqueLevels.AddUnique(Actor->GetLevel());
		}
	}

	FMeshMergingSettings SettingsToUse;
	const FMeshMergingSettings& SettingsForMerge = SettingsToUse;
	

	// Extracting static mesh components from the selected mesh components in the dialog
	TArray<UPrimitiveComponent*> ComponentsToMerge;

	FVector MergedActorLocation{0.0f, 0.0f, 0.0f};
	TArray<UObject*> AssetsToSync;

	
	for ( const TSharedPtr<FMergeComponentData>& SelectedComponent : SelectedComponents)
	{
		if (SelectedComponent->PrimComponent.IsValid())
		{
			ComponentsToMerge.Add(SelectedComponent->PrimComponent.Get());
		}
	}

	if (ComponentsToMerge.Num())
	{
		UWorld* World = ComponentsToMerge[0]->GetWorld();
		checkf(World != nullptr, TEXT("Invalid World retrieved from Mesh components"));
		const float ScreenAreaSize = TNumericLimits<float>::Max();

		// If the merge destination package already exists, it is possible that the mesh is already used in a scene somewhere, or its materials or even just its textures.
		// Static primitives uniform buffers could become invalid after the operation completes and lead to memory corruption. To avoid it, we force a global reregister.
		if (FindObject<UObject>(nullptr, *PackageName))
		{
			FGlobalComponentReregisterContext GlobalReregister;
			MeshUtilities.MergeComponentsToStaticMesh(ComponentsToMerge, World, SettingsForMerge, nullptr, nullptr, PackageName, AssetsToSync, MergedActorLocation, ScreenAreaSize, true);
		}
		else
		{
			MeshUtilities.MergeComponentsToStaticMesh(ComponentsToMerge, World, SettingsForMerge, nullptr, nullptr, PackageName, AssetsToSync, MergedActorLocation, ScreenAreaSize, true);
		}
	}

	

	if (AssetsToSync.Num())
	{
		FAssetRegistryModule& AssetRegistry = FModuleManager::Get().LoadModuleChecked<FAssetRegistryModule>("AssetRegistry");

		for (UObject* AssetToSync : AssetsToSync)
		{
			// MergeComponentsToStaticMesh() will have outered all assets (material instance, textures) to the static mesh package.
			// Move each of them to their own package, so that they show up in the Content Browser
			if (AssetToSync && !AssetToSync->IsA<UStaticMesh>())
			{
				FString AssetName = AssetToSync->GetName();
				FString AssetPackagePath = FPackageName::GetLongPackagePath(AssetToSync->GetPathName());
				FString AssetPackageName = AssetPackagePath / AssetName;

				UPackage* AssetPackage = CreatePackage(*AssetPackageName);
				check(AssetPackage);
				AssetPackage->FullyLoad();
				AssetPackage->Modify();

				// Replace existing asset by the new one.
				if (UObject* OldAsset = FindObject<UObject>(AssetPackage, *AssetName))
				{
					FName ObjectName = OldAsset->GetFName();
					UObject* Outer = OldAsset->GetOuter();
					OldAsset->Rename(nullptr, GetTransientPackage(), REN_DoNotDirty | REN_DontCreateRedirectors);
												
					// Consolidate or "Replace" the old object with the new object for any living references.
					bool bShowDeleteConfirmation = false;
					TArray<UObject*> OldDataAssetArray = { OldAsset };
					ObjectTools::ConsolidateObjects(AssetToSync, { OldDataAssetArray }, bShowDeleteConfirmation);
				}

				AssetToSync->Rename(*AssetName, AssetPackage, REN_DontCreateRedirectors);
				AssetToSync->SetFlags(RF_Public | RF_Standalone);
			}

			AssetRegistry.AssetCreated(AssetToSync);
			GEditor->BroadcastObjectReimported(AssetToSync);
		}

		//Also notify the content browser that the new assets exist
		FContentBrowserModule& ContentBrowserModule = FModuleManager::Get().LoadModuleChecked<FContentBrowserModule>("ContentBrowser");
		ContentBrowserModule.Get().SyncBrowserToAssets(AssetsToSync, true);

		

		// Place new mesh in the world
		if (bSpawnNewActors)
		{
			UStaticMesh* MergedMesh = nullptr;
			if (AssetsToSync.FindItemByClass(&MergedMesh))
			{
				UniqueLevels[0]->Modify();

				UWorld* World = UniqueLevels[0]->OwningWorld;
				FActorSpawnParameters Params;
				Params.OverrideLevel = UniqueLevels[0];
				FRotator MergedActorRotation(ForceInit);
								
				MergedActor = World->SpawnActor<AStaticMeshActor>(MergedActorLocation, MergedActorRotation, Params);
				MergedActor->GetStaticMeshComponent()->SetStaticMesh(MergedMesh);
				MergedActor->SetActorLabel(MergedMesh->GetName());
				World->UpdateCullDistanceVolumes(MergedActor, MergedActor->GetStaticMeshComponent());
				//GEditor->SelectNone(true, true);
				//GEditor->SelectActor(MergedActor, true, true);
				
			}
		}

		if (bDeleteSourceActors)
		{
			// Remove source actors
			for (AActor* Actor : Actors)
			{
				Actor->Destroy();
			}
		}
	}

	return MergedActor;
}

#endif

void UCityKitEditorUtils::CopyTextToClipboard(FString Text)
{
	FPlatformApplicationMisc::ClipboardCopy(*Text);
}

///////////////////////////////////////////////////////////////////////////////////////////////////
