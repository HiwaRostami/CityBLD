// Copyright 2023 WorldBLD. All rights reserved.


#include "CityUtilsEditorScripting.h"
#include "EditorContexts/CityUtilsEditorContext_Manager.h"

#include "Styling/SlateStyle.h"
#include "Interfaces/IPluginManager.h"
#include "Styling/SlateStyleRegistry.h"


#define LOCTEXT_NAMESPACE "FCityUtilsEditorScriptingModule"

TSharedPtr<class FSlateStyleSet> FCityUtilsEditorScriptingModule::InstalledStyle {nullptr};

void FCityUtilsEditorScriptingModule::StartupModule()
{
	// This code will execute after your module is loaded into memory; the exact timing is specified in the .uplugin file per-module
	
	ContextManagerPtr = MakeWeakObjectPtr(const_cast<UCityUtilsEditorContext_Manager*>(GetDefault<UCityUtilsEditorContext_Manager>()));

	// Install our custom style for icons.
	if (!InstalledStyle.IsValid())
	{
		TSharedRef<FSlateStyleSet> CustomStyleSet = MakeShareable(new FSlateStyleSet("CityBLD"));
		// @TODO: Find this in a more sustainable way
		const FString IconDirectory = IPluginManager::Get().FindPlugin(TEXT("CityBLD"))->GetBaseDir() / "Resources";
		CustomStyleSet->SetContentRoot(IconDirectory);

		//const FVector2D Icon128x128(128.0f, 128.0f);
		const FVector2D Icon64x64(64.0f, 64.0f);
		const FVector2D Icon32x32(32.0f, 32.0f);

		//CustomStyleSet->Set("CityBLD.ToolIcon.128", new FSlateImageBrush(IconDirectory/"Icons/ToolIcon128.png", Icon128x128));
		CustomStyleSet->Set("CityBLD.ToolIcon.64", new FSlateImageBrush(IconDirectory/"Icons/ToolIcon64.png", Icon64x64));
		CustomStyleSet->Set("CityBLD.ToolIcon.32", new FSlateImageBrush(IconDirectory/"Icons/ToolIcon32.png", Icon32x32));
		CustomStyleSet->Set("CityBLD.ToolIcon", new FSlateImageBrush(IconDirectory/"Icons/ToolIcon64.png", Icon64x64));

		InstalledStyle = CustomStyleSet;
		FSlateStyleRegistry::RegisterSlateStyle(*CustomStyleSet);
	}
}

void FCityUtilsEditorScriptingModule::ShutdownModule()
{
	// This function may be called during shutdown to clean up your module.  For modules that support dynamic reloading,
	// we call this function before unloading the module.
	
	ContextManagerPtr = nullptr;
}

UCityUtilsEditorContext_Manager& FCityUtilsEditorScriptingModule::GetContextManager() const
{
	return *ContextManagerPtr;
}

#undef LOCTEXT_NAMESPACE
	
IMPLEMENT_MODULE(FCityUtilsEditorScriptingModule, CityUtilsEditorScripting)