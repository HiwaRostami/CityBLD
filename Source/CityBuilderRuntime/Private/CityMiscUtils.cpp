// Copyright WorldBLD LLC. All rights reserved. 

#include "CityMiscUtils.h"
#include "Engine/StaticMesh.h"

#include "Runtime/Launch/Resources/Version.h"

int32 UCityMiscUtils::ConvertToInternalObjectFlags(EObjectFlagsBP Flags)
{
	EObjectFlags FinalFlags = RF_NoFlags;
	const TMap<EObjectFlagsBP, EObjectFlags> Mappings = {
		{ EObjectFlagsBP::Public, RF_Public },
		{ EObjectFlagsBP::Standalone, RF_Standalone },
		{ EObjectFlagsBP::Transactional, RF_Transactional },
		{ EObjectFlagsBP::ClassDefaultObject, RF_ClassDefaultObject },
		{ EObjectFlagsBP::ArchetypeObject, RF_ArchetypeObject },
		{ EObjectFlagsBP::Transient, RF_Transient },
		{ EObjectFlagsBP::DefaultSubObject, RF_DefaultSubObject },
	};
	for (const auto& Mapping : Mappings)
	{
		if (!!(Flags & Mapping.Key))
		{
			FinalFlags |= Mapping.Value;
		}
	}
	return (int32)FinalFlags;
}

void UCityMiscUtils::ModifyObjectFlags(UObject* Object, int32 FlagsToSet, int32 FlagsToClear)
{
	if (!IsValid(Object))
	{
		return;
	}

	if (FlagsToSet != RF_NoFlags)
	{
		Object->AtomicallySetFlags((EObjectFlags)ConvertToInternalObjectFlags((EObjectFlagsBP)FlagsToSet));
	}

	if (FlagsToClear != RF_NoFlags)
	{
		Object->AtomicallyClearFlags((EObjectFlags)ConvertToInternalObjectFlags((EObjectFlagsBP)FlagsToClear));
	}
}

void UCityMiscUtils::DestroyObject(UObject* Object)
{
	if (IsValid(Object))
	{
		Object->ConditionalBeginDestroy();
	}
}

void UCityMiscUtils::LoadStaticMeshAsset(TSoftObjectPtr<class UStaticMesh> Asset, class UStaticMesh*& OutMesh)
{
	OutMesh = Asset.LoadSynchronous();
}

FUnrealEngineVersion FUnrealEngineVersion::Current()
{
	return FUnrealEngineVersion(ENGINE_MAJOR_VERSION, ENGINE_MINOR_VERSION, ENGINE_PATCH_VERSION);
}

int32 FUnrealEngineVersion::AsNumber() const
{
	return (Major * 10000) + (Minor * 100) + Patch;
}

int32 FUnrealEngineVersion::Compare(const FUnrealEngineVersion& Other) const
{
	return AsNumber() - Other.AsNumber();
}

FString FUnrealEngineVersion::ToString() const
{
	return FString::Printf(TEXT("%d.%d.%d"), Major, Minor, Patch);
}

bool UCityMiscUtils::CheckUnrealEngineVersion(EEngineVersionCompare Operator, FUnrealEngineVersion CheckVersion)
{
	int32 Comparison = FUnrealEngineVersion::Current().Compare(CheckVersion);
	bool bResult = false;
	switch (Operator)
	{
		case EEngineVersionCompare::EqualTo:
			bResult = Comparison == 0;
			break;

		case EEngineVersionCompare::LessThan:
			bResult = Comparison < 0;
			break;

		case EEngineVersionCompare::LessThanOrEqual:
			bResult = Comparison <= 0;
			break;

		case EEngineVersionCompare::GreaterThan:
			bResult = Comparison > 0;
			break;

		case EEngineVersionCompare::GreaterThanOrEqual:
			bResult = Comparison >= 0;
			break;

		case EEngineVersionCompare::NotEqualTo:
			bResult = Comparison != 0;
			break;
	}
	
	return bResult;
}


