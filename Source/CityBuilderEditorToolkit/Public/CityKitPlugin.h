// Copyright 2023 WorldBLD. All rights reserved. 

#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "Interfaces/IPluginManager.h"

#include "CityKitPlugin.generated.h"

USTRUCT(BlueprintType)
struct FCityKitPluginReference
{
	GENERATED_BODY()

	// The name of the plugin.
	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category="CityBLD")
	FString PluginName;

	// The literal content root path.
	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category="CityBLD")
	FString MountedContentRoot;

	// The associated bundle with this plugin.
	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category="CityBLD")
	class UCityKitBundle* CityKitBundle {nullptr};

	TSharedPtr<class IPlugin> GetPlugin();
	TSharedPtr<class IPlugin> GetPlugin() const;

	void ProcessPlugin(TSharedPtr<class IPlugin> Plugin);
	static FString GetPluginCityKitPath(TSharedPtr<class IPlugin> Plugin);
	static bool PluginIsCityKit(TSharedPtr<class IPlugin> Plugin);

private:
	TWeakPtr<class IPlugin> PluginHandle;
};

UCLASS()
class UCityKitPluginUtils : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	///////////////////////////////////////////////////////////////////////////////////////////////

	// Returns all of the CityKit plugins currently loaded by the project.
	UFUNCTION(BlueprintCallable, Category="CityBuilderEditor|CityKits")
	static TArray<FCityKitPluginReference> GetAllCityKitPlugins();

	UFUNCTION(BlueprintPure, Category="CityBuilderEditor", Meta=(DisplayName="Get CityBLD Version String"))
	static FString GetCityBldVersionString();

	UFUNCTION(BlueprintCallable, Category="CityBuilderEditor|CityKits")
	static void EnsureCityKitPluginLoaded(UPARAM(ref) FCityKitPluginReference& PluginRef);

	// Returns the version string of the plugin by reference.
	UFUNCTION(BlueprintPure, Category="CityBuilderEditor|CityKits")
	static FString GetCityKitPluginVersionString(const FCityKitPluginReference& PluginRef);
	
	UFUNCTION(BlueprintCallable, Category="CityBuilderEditor|CityKits")
	static bool FindCityKitPluginForBundle(class UCityKitBundle* Bundle, FCityKitPluginReference& OutPluginRef);

};
