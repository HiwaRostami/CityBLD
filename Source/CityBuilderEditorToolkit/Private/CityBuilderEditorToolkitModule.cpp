// Copyright 2023 WorldBLD. All rights reserved.

#include "CityBuilderEditorToolkitModule.h"

#include "CityEditorToolkit.h"
#include "CityKitEditorUtils.h"
#include "RoadControlSplineComponent.h"
#include "RoadControlSplineComponentVisualizer.h"
#include "CityBuilderRuntimeSettings.h"
#include "CityKitBase.h"
#include "CallInEditorAssetActions.h"
#include "CityKitPlugin.h"
#include "EnhancedSplineComponentVisualizer.h"

#include "UnrealEdGlobals.h"
#include "Editor/UnrealEdEngine.h"
#include "Misc/ConfigCacheIni.h"
#include "Interfaces/IPluginManager.h"

IMPLEMENT_MODULE(FCityBuilderEditorToolkitModule, CityBuilderEditorToolkit)

FString FCityBuilderEditorToolkitModule::GetModuleName()
{
	return TEXT("CityBuilderEditorToolkit");
}

void FCityBuilderEditorToolkitModule::StartupModule()
{
	IPluginManager::Get().OnNewPluginMounted().AddRaw(this, &FCityBuilderEditorToolkitModule::OnPluginMounted);
	IPluginManager::Get().OnPluginUnmounted().AddRaw(this, &FCityBuilderEditorToolkitModule::OnPluginUnmounted);

	FCallInEditorAssetActions::InstallHooks();

	for (auto PluginPtr : IPluginManager::Get().GetEnabledPluginsWithContent())
	{
		OnPluginMounted(*PluginPtr);
	}

	if (UCityBuilderEdModeSettings* Settings = GetMutableDefault<UCityBuilderEdModeSettings>())
	{
		TSharedPtr<IPlugin> Plugin = IPluginManager::Get().FindPlugin(TEXT("CityBLD"));
		FString BasePluginDir = FPaths::GetPath(Plugin->GetContentDir());
		FString ConfigFilePath = FConfigCacheIni::NormalizeConfigIniPath(BasePluginDir / "Config" / "DefaultCityBLD.ini");
		Settings->LoadConfig(nullptr, *ConfigFilePath);

		if (!Settings->EditModeClass.IsNull())
		{
			if (TSubclassOf<UCityBuilderEdMode> EdModeClass = Settings->EditModeClass.LoadSynchronous())
			{
				// Make sure we handle gracefully recompiling this blueprint so we don't crash the editor.
				if (UCityBuilderEdMode* CDO = Cast<UCityBuilderEdMode>(EdModeClass->GetDefaultObject()))
				{
					CDO->InstallDefaultRecompileHandler();
				}
			}
		}
	}

	if (GEditor) 
	{
		OnPostEngineInit();
	}
	else 
	{
		if (!FCoreDelegates::OnPostEngineInit.IsBoundToObject(this))
		{
			FCoreDelegates::OnPostEngineInit.AddRaw(this, &FCityBuilderEditorToolkitModule::OnPostEngineInit);
		}
	}
}

void FCityBuilderEditorToolkitModule::OnPluginMounted(IPlugin& PluginRef)
{
	int32 PathCount = AvailableCityKitBundles.Num();

	TSharedPtr<IPlugin> Plugin = IPluginManager::Get().FindPlugin(*PluginRef.GetName());
	if (FCityKitPluginReference::PluginIsCityKit(Plugin))
	{
		FCityKitPluginReference PluginData;
		PluginData.ProcessPlugin(Plugin);
		if (IsValid(PluginData.CityKitBundle))
		{
			AvailableCityKitBundles.AddUnique(PluginData.CityKitBundle);
		}
	}

	if (AvailableCityKitBundles.Num() != PathCount)
	{
		OnAvailableCityKitBundlesChanged.Broadcast();
	}
}

void FCityBuilderEditorToolkitModule::OnPluginUnmounted(IPlugin& PluginRef)
{
	int32 PathCount = AvailableCityKitBundles.Num();

	TSharedPtr<IPlugin> Plugin = IPluginManager::Get().FindPlugin(*PluginRef.GetName());
	if (FCityKitPluginReference::PluginIsCityKit(Plugin))
	{
		FCityKitPluginReference PluginData;
		PluginData.ProcessPlugin(Plugin);
		AvailableCityKitBundles.Remove(PluginData.CityKitBundle);
	}

	if (AvailableCityKitBundles.Num() != PathCount)
	{
		OnAvailableCityKitBundlesChanged.Broadcast();
	}
}

void FCityBuilderEditorToolkitModule::ShutdownModule()
{
	if (GUnrealEd != nullptr)
	{
		for (FName ClassName : RegisteredComponentClassNames)
		{
			GUnrealEd->UnregisterComponentVisualizer(ClassName);
		}
		RegisteredComponentClassNames.Empty();
	}

	FCallInEditorAssetActions::RemoveHooks();
	Visualizers.Empty();
}

void FCityBuilderEditorToolkitModule::OnPostEngineInit()
{	
	if (Visualizers.Num() == 0)
	{
		Visualizers = {
			{ URoadControlSplineComponent::StaticClass()->GetFName(), MakeShareable(new FRoadControlSplineComponentVisualizer) },
			{ USplineComponent::StaticClass()->GetFName(), MakeShareable(new FEnhancedSplineComponentVisualizer) },
		};
	}
	
	for (int32 Idx = 0; Idx < Visualizers.Num(); Idx += 1)
	{
		TPair<FName, TSharedPtr<class FComponentVisualizer>> KVP = Visualizers[Idx];
		if (GUnrealEd != nullptr)
		{
			// HACK: If there is an existing one, save it first so it doesn't get accidentally destructed.
			if (auto ExistingViz = GUnrealEd->FindComponentVisualizer(KVP.Key))
			{
				Visualizers.Insert({KVP.Key, ExistingViz}, 0);
				Idx += 1;
			}
			GUnrealEd->RegisterComponentVisualizer(KVP.Key, KVP.Value);
			KVP.Value->OnRegister();
		}
		RegisteredComponentClassNames.Add(KVP.Key);
	}
}