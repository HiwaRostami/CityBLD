#include "StreetMapImporting.h"
#include "StreetMapAssetTypeActions.h"
#include "Modules/ModuleManager.h"
#include "StreetMapStyle.h"
#include "StreetMapComponentDetails.h"
#include "Interfaces/IPluginManager.h"
#include "Misc/ConfigCacheIni.h"

class FStreetMapImportingModule : public IModuleInterface
{

public:

	// IModuleInterface interface
	virtual void StartupModule() override;
	virtual void ShutdownModule() override;

	TSharedPtr< FStreetMapAssetTypeActions > StreetMapAssetTypeActions;
};


IMPLEMENT_MODULE( FStreetMapImportingModule, StreetMapImporting )



void FStreetMapImportingModule::StartupModule()
{
	// Register asset types
	IAssetTools& AssetTools = FModuleManager::LoadModuleChecked<FAssetToolsModule>( "AssetTools" ).Get();
	StreetMapAssetTypeActions = MakeShareable( new FStreetMapAssetTypeActions() );
	AssetTools.RegisterAssetTypeActions( StreetMapAssetTypeActions.ToSharedRef() );

	// Initialize & Register StreetMap Style
	FStreetMapStyle::Initialize();

	// Register StreetMapComponent Detail Customization
	FPropertyEditorModule& PropertyModule = FModuleManager::GetModuleChecked<FPropertyEditorModule>("PropertyEditor");
	PropertyModule.RegisterCustomClassLayout("StreetMapComponent", FOnGetDetailCustomizationInstance::CreateStatic(&FStreetMapComponentDetails::MakeInstance));
	PropertyModule.NotifyCustomizationModuleChanged();

	// Force load the settings to make sure one-time setup is complete.
	(void)UStreetMapImportingSettings::Get();
}


void FStreetMapImportingModule::ShutdownModule()
{
	// Unregister all the asset types that we registered
	if( FModuleManager::Get().IsModuleLoaded( "AssetTools" ) )
	{
		IAssetTools& AssetTools = FModuleManager::GetModuleChecked<FAssetToolsModule>( "AssetTools" ).Get();
		AssetTools.UnregisterAssetTypeActions( StreetMapAssetTypeActions.ToSharedRef() );
		StreetMapAssetTypeActions.Reset();
	}

	// Unregister StreetMap Style
	FStreetMapStyle::Shutdown();

	if (FModuleManager::Get().IsModuleLoaded("PropertyEditor"))
	{
		FPropertyEditorModule& PropertyModule = FModuleManager::GetModuleChecked<FPropertyEditorModule>("PropertyEditor");
		PropertyModule.UnregisterCustomClassLayout("StreetMapComponent");
		PropertyModule.NotifyCustomizationModuleChanged();
	}
}

UStreetMapImportingSettings* UStreetMapImportingSettings::Get()
{
	static bool bLoadedOnce = false;
	UStreetMapImportingSettings* Settings = GetMutableDefault<UStreetMapImportingSettings>();
	if (!bLoadedOnce)
	{
		TSharedPtr<IPlugin> Plugin = IPluginManager::Get().FindPlugin(TEXT("CityBLD"));
		FString BasePluginDir = FPaths::GetPath(Plugin->GetContentDir());
		FString ConfigFilePath = FConfigCacheIni::NormalizeConfigIniPath(BasePluginDir / "Config" / "DefaultCityBLD.ini");
		Settings->LoadConfig(nullptr, *ConfigFilePath);
		bLoadedOnce = true;
	}
	return Settings;
}
