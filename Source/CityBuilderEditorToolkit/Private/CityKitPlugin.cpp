// Copyright 2023 WorldBLD. All rights reserved. 

#include "CityKitPlugin.h"

#include "CityEditorToolkit.h"
#include "CityBuilderRuntimeSettings.h"
#include "CityKitBase.h"
#include "CityBuilderEditorToolkitModule.h"

///////////////////////////////////////////////////////////////////////////////////////////////////

TSharedPtr<class IPlugin> FCityKitPluginReference::GetPlugin()
{
	if (TSharedPtr<IPlugin> Plugin = PluginHandle.Pin())
	{
		return Plugin;
	}
	TSharedPtr<IPlugin> Plugin = IPluginManager::Get().FindPlugin(*PluginName);
	PluginHandle = Plugin;
	if (Plugin.IsValid())
	{
		ProcessPlugin(Plugin);
	}
	return Plugin;
}

TSharedPtr<class IPlugin> FCityKitPluginReference::GetPlugin() const
{
	return PluginHandle.Pin();
}

FString FCityKitPluginReference::GetPluginCityKitPath(TSharedPtr<class IPlugin> Plugin)
{
	FString BasePluginDir = FPaths::GetPath(Plugin->GetContentDir());
	FString ConfigFilePath = FConfigCacheIni::NormalizeConfigIniPath(BasePluginDir / "Config" / "CityKit.ini");
	return ConfigFilePath;
}

bool FCityKitPluginReference::PluginIsCityKit(TSharedPtr<class IPlugin> Plugin)
{
	return Plugin && FPaths::FileExists(GetPluginCityKitPath(Plugin));
}

void FCityKitPluginReference::ProcessPlugin(TSharedPtr<class IPlugin> Plugin)
{
	PluginHandle = Plugin;
	PluginName = Plugin->GetName();
	MountedContentRoot = Plugin->GetMountedAssetPath();

	UCityKitPluginSettings* LocalSettings = NewObject<UCityKitPluginSettings>();
	LocalSettings->LoadConfig(nullptr, *GetPluginCityKitPath(Plugin));
	CityKitBundle = LocalSettings->CityKitBundle.LoadSynchronous();
	LocalSettings->ConditionalBeginDestroy();
}

///////////////////////////////////////////////////////////////////////////////////////////////////

TArray<FCityKitPluginReference> UCityKitPluginUtils::GetAllCityKitPlugins()
{
	TArray<FCityKitPluginReference> PluginList;

	for (TSharedPtr<IPlugin> PluginPtr : IPluginManager::Get().GetEnabledPluginsWithContent())
	{
		FString BasePluginDir = FPaths::GetPath(PluginPtr->GetContentDir());
		FString ConfigFilePath = FConfigCacheIni::NormalizeConfigIniPath(BasePluginDir / "Config" / "CityKit.ini");
		if (FPaths::FileExists(ConfigFilePath))
		{
			FCityKitPluginReference& PluginData = PluginList.AddDefaulted_GetRef();
			PluginData.ProcessPlugin(PluginPtr);
		}
	}

	return PluginList;
}

FString UCityKitPluginUtils::GetCityBldVersionString()
{
	FString Version = TEXT("0.0.0");
	if (TSharedPtr<IPlugin> Plugin = IPluginManager::Get().GetModuleOwnerPlugin(*FCityBuilderEditorToolkitModule::GetModuleName()))
	{
		Version = Plugin->GetDescriptor().VersionName;
	}
	return Version;
}

void UCityKitPluginUtils::EnsureCityKitPluginLoaded(FCityKitPluginReference& PluginRef)
{
	(void)PluginRef.GetPlugin();
}

FString UCityKitPluginUtils::GetCityKitPluginVersionString(const FCityKitPluginReference& PluginRef)
{
	FString Version = TEXT("0.0.0");
	if (TSharedPtr<IPlugin> Plugin = PluginRef.GetPlugin())
	{
		Version = Plugin->GetDescriptor().VersionName;
	}
	return Version;
}

bool UCityKitPluginUtils::FindCityKitPluginForBundle(class UCityKitBundle* Bundle, FCityKitPluginReference& OutPluginRef)
{
	bool bFound = false;
	OutPluginRef = FCityKitPluginReference();
	if (IsValid(Bundle))
	{
		for (const FCityKitPluginReference& Ref : GetAllCityKitPlugins())
		{
			if (Ref.CityKitBundle == Bundle)
			{
				OutPluginRef = Ref;
				bFound = true;
				break;
			}
		}
	}
	return bFound;
}

///////////////////////////////////////////////////////////////////////////////////////////////////
