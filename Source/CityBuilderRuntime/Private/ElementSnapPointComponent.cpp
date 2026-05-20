// Copyright 2023 WorldBLD. All rights reserved. 

#include "ElementSnapPointComponent.h"
#include "CityBuilderRuntimeSettings.h"

#include "Engine/Texture2D.h"

UElementSnapPointComponent::UElementSnapPointComponent()
{
	TSoftObjectPtr<class UTexture2D> MaybeTexture = UCityBuilderRuntimeSettings::Get()->SnapPointTexture;
	if (!MaybeTexture.IsNull())
	{
		if (UTexture2D* Texture = MaybeTexture.LoadSynchronous())
		{
			Sprite = Texture;
		}
	}
}

FCityKitElementPoint UElementSnapPointComponent::GetPoint() const
{
	FCityKitElementPoint ThisPoint;

	ThisPoint.Owner = GetOwner();
	ThisPoint.Id = PointId;
	if (PointId.IsNone())
	{
		/// @TODO: Use full component path?
		ThisPoint.Id = *GetName();
	}
	ThisPoint.Tags = PointTags;
	ThisPoint.LocalTransform = GetSocketTransform(NAME_None, ERelativeTransformSpace::RTS_Actor);
	
	return ThisPoint;
}
