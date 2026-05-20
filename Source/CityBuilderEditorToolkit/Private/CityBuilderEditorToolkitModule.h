// Copyright 2023 WorldBLD. All rights reserved.

#pragma once

#include "Modules/ModuleManager.h"

#include "CityKitBase.h"

DECLARE_MULTICAST_DELEGATE(FOnCityKitPathsChanged);

class FCityBuilderEditorToolkitModule : public IModuleInterface
{
public:

	static FString GetModuleName();

	// > IModuleInterface
	virtual void StartupModule() override;
	virtual void ShutdownModule() override;
	// < IModuleInterface

	FOnCityKitPathsChanged OnAvailableCityKitBundlesChanged;
	TArray<TWeakObjectPtr<UCityKitBundle>> AvailableCityKitBundles;
	
private:

	void OnPluginMounted(class IPlugin& PluginRef);
	void OnPluginUnmounted(class IPlugin& PluginRef);

	TArray<FName> RegisteredComponentClassNames;

	TArray<TPair<FName, TSharedPtr<class FComponentVisualizer>>> Visualizers;

	void OnPostEngineInit();
};
