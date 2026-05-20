// Copyright 2023 WorldBLD. All rights reserved. 

#include "CityKitStyles/ModularKitRoadStyle.h"

///////////////////////////////////////////////////////////////////////////////////////////////////

UE_DEFINE_GAMEPLAY_TAG(Tag_CityBLD_Style_KitRoad_Highway, TEXT("CityBLD.Style.KitRoad.Highway"));
UE_DEFINE_GAMEPLAY_TAG(Tag_CityBLD_Style_KitRoadModule_Merge, TEXT("CityBLD.Style.KitRoadModule.Merge"));
UE_DEFINE_GAMEPLAY_TAG(Tag_CityBLD_Style_KitRoadModule_Split, TEXT("CityBLD.Style.KitRoadModule.Split"));

///////////////////////////////////////////////////////////////////////////////////////////////////

UModularKitRoadStyle::UModularKitRoadStyle()
{
	StyleType = Tag_CityBLD_Style_KitRoad;
	StyleName = TEXT("New Kit Road Style");
	StyleText = FText::FromString(StyleName);
}

TArray<UCityKitStyleBase*> UModularKitRoadStyle::SubStyles_Implementation() const
{
	TArray<UCityKitStyleBase*> MyStyles;
	MyStyles.Append(MergeModules);
	MyStyles.Append(SplitModules);
	return MyStyles;
}

UHighwayStyle::UHighwayStyle()
{
	StyleType = Tag_CityBLD_Style_KitRoad_Highway;
	StyleName = TEXT("New Highway Style");
	StyleText = FText::FromString(StyleName);
}

UModularKitRoadModuleStyle::UModularKitRoadModuleStyle()
{
	StyleType = Tag_CityBLD_Style_KitRoadModule;
	StyleName = TEXT("New Kit Road Module Style");
	StyleText = FText::FromString(StyleName);
}

UHighwayMergeStyle::UHighwayMergeStyle()
{
	StyleType = Tag_CityBLD_Style_KitRoadModule_Merge;
	StyleName = TEXT("New Highway Merge Style");
	StyleText = FText::FromString(StyleName);
}

UHighwaySplitStyle::UHighwaySplitStyle()
{
	StyleType = Tag_CityBLD_Style_KitRoadModule_Split;
	StyleName = TEXT("New Highway Split Style");
	StyleText = FText::FromString(StyleName);
}

///////////////////////////////////////////////////////////////////////////////////////////////////
