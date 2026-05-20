// Copyright 2023 WorldBLD. All rights reserved. 

#include "CityBuilderRuntimeModule.h"

#include "CityBuilderRuntimeSettings.h"
#include "CityKitBase.h"

#include "GameplayTagsManager.h"
#include "Interfaces/IPluginManager.h"
#include "Misc/ConfigCacheIni.h"

IMPLEMENT_MODULE(FCityBuilderRuntimeModule, CityBuilderRuntime)

void FCityBuilderRuntimeModule::StartupModule()
{
	// Force load the settings to make sure one-time setup is complete.
	(void)UCityBuilderRuntimeSettings::Get();
}

void FCityBuilderRuntimeModule::ShutdownModule()
{
	// Empty
}

UCityBuilderRuntimeSettings* UCityBuilderRuntimeSettings::Get()
{
	static bool bLoadedOnce = false;
	UCityBuilderRuntimeSettings* Settings = GetMutableDefault<UCityBuilderRuntimeSettings>();
	if (!bLoadedOnce)
	{
		TSharedPtr<IPlugin> Plugin = IPluginManager::Get().FindPlugin(TEXT("CityBLD"));
		FString BasePluginDir = FPaths::GetPath(Plugin->GetContentDir());
		FString ConfigFilePath = FConfigCacheIni::NormalizeConfigIniPath(BasePluginDir / "Config" / "DefaultCityBLD.ini");
		Settings->LoadConfig(nullptr, *ConfigFilePath);

		UGameplayTagsManager::Get().AddTagIniSearchPath(FConfigCacheIni::NormalizeConfigIniPath(BasePluginDir / "Config" / "Tags"));

		bLoadedOnce = true;
	}
	return Settings;
}
