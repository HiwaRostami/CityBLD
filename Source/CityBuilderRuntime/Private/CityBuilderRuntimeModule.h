// Copyright 2023 WorldBLD. All rights reserved. 

#pragma once

#include "Modules\ModuleManager.h"

class FCityBuilderRuntimeModule : public IModuleInterface
{
public:

	// > IModuleInterface
	virtual void StartupModule() override;
	virtual void ShutdownModule() override;
	// < IModuleInterface
};
