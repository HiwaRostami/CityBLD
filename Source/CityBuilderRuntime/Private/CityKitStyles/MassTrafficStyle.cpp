// Copyright 2023 WorldBLD. All rights reserved. 

#include "CityKitStyles/MassTrafficStyle.h"

#include "ZoneGraphDelegates.h"

UE_DEFINE_GAMEPLAY_TAG(Tag_CityBLD_Style_MassTraffic, TEXT("CityBLD.Style.MassTraffic"));

UMassTrafficStyle::UMassTrafficStyle()
{
	StyleType = Tag_CityBLD_Style_MassTraffic;
	StyleName = TEXT("New Mass Traffic Style");
	StyleText = FText::FromString(StyleName);
}

void UMassTrafficStyle::ForceTriggerZoneGraphRebuild()
{
#if WITH_EDITOR
	// Luckily this function is exposed which can trigger the rebuild.
	UE::ZoneGraphDelegates::OnZoneGraphRequestRebuild.Broadcast();
#endif
}
