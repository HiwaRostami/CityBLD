// Copyright WorldBLD LLC. All rights reserved. 

#pragma once

#include "CoreMinimal.h"
#include "CityKitEditorUtils.h"
#include "Misc/IEngineCrypto.h"

#ifdef CITYBLD_LANE_CHECKS
#define CITYBLD_CHECK_LANE(ret) CityBLD::CheckLane(ret)

namespace CityBLD
{
	void CheckLane(ECityBldLicenseState& OutResult);
	FRSAKeyHandle GetPrivateKey_RSA(const FStringView PemSource);
}

#else
#define CITYBLD_CHECK_LANE(ret)
#endif


#define CITYBLD_CLEAR_ACTIVATIONS() CityBLD::ClearActivationRecords()
namespace CityBLD
{
	bool ClearActivationRecords();
}