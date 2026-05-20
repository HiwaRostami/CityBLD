// Copyright 2023 WorldBLD. All rights reserved.

#pragma once

#include "Modules/ModuleManager.h"

#include "EditorContexts/CityUtilsEditorContext_Manager.h"

class FCityUtilsEditorScriptingModule : public IModuleInterface
{
public:

	/** IModuleInterface implementation */
	virtual void StartupModule() override;
	virtual void ShutdownModule() override;

	virtual UCityUtilsEditorContext_Manager& GetContextManager() const;

private:
	TWeakObjectPtr<class UCityUtilsEditorContext_Manager> ContextManagerPtr;
	static TSharedPtr<class FSlateStyleSet> InstalledStyle;
};
