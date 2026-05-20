// [PROD-REM]
// Copyright 2023 WorldBLD. All rights reserved. 

#include "StayInYourLane.h"
#include "CityKitEditorUtils.h"
#include "CityEditorToolkit.h"

CITYBUILDERRUNTIME_API DECLARE_LOG_CATEGORY_EXTERN(LogCityBuild, Log, All);

namespace CityBLD
{
	void CheckLane(ECityBldLicenseState& OutResult)
	{
		// ===== EDUCATIONAL PATCH - BYPASS LICENSE CHECK =====
		OutResult = ECityBldLicenseState::Licensed;
		// ===== END PATCH =====
	}

	bool ClearActivationRecords()
	{
		// ===== EDUCATIONAL PATCH - STUB FUNCTION =====
		return true;
		// ===== END PATCH =====
	}
}