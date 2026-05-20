// Copyright 2023 WorldBLD. All rights reserved. 

#pragma once

#include "CoreMinimal.h"

class FCallInEditorAssetActions
{
public:
	// Extends the content browser to expose CallInEditor functions as asset actions.
	static void InstallHooks();
	static void RemoveHooks();
};

