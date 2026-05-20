// Copyright 2023 WorldBLD. All rights reserved. 

#include "EditorContexts/CityUtilsEditorContext_Manager.h"
#include "EditorContexts/CityUtilsEditorContext_Notification.h"


UCityUtilsEditorContext_Notification* UCityUtilsEditorContext_Manager::GetNotificationContext(const FS_CityUtilsNotificationInfo& Info, UObject* InGraphObject, const bool ShowNotification)
{
	float CurrentTime = (float)(FPlatformTime::Seconds() - GStartTime);
	if (IsValid(InGraphObject))
	{
		if (auto* ToastRef = ActiveNotifications.Find(InGraphObject))
		{
			if (IsValid(*ToastRef))
			{
				// Throttle notifications so they don't swarm the UI (might want to make this configurable)
				if ((CurrentTime - (*ToastRef)->CreationTimestamp) < 0.700f)
				{
					return *ToastRef;
				}
				// Force the existing notification to fade out.
				(*ToastRef)->Fadeout();
			}
		}
	}
	UCityUtilsEditorContext_Notification* notification = NewObject<UCityUtilsEditorContext_Notification>();
	if (IsValid(InGraphObject))
	{
		ActiveNotifications.Emplace(InGraphObject) = notification;
	}
	notification->CreationTimestamp = CurrentTime;
	notification->Setup(Info, InGraphObject, ShowNotification);
	return notification;
}

