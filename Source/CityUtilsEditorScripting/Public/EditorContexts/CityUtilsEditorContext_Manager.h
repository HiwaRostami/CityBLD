// Copyright 2023 WorldBLD. All rights reserved. 

#pragma once

#include "CoreMinimal.h"
#include "UObject/NoExportTypes.h"
#include "CityUtilsEditorContext_Manager.generated.h"

class UCityUtilsEditorContext_Notification;
struct FS_CityUtilsNotificationInfo;

/**
 * 
 */
UCLASS()
class CITYUTILSEDITORSCRIPTING_API UCityUtilsEditorContext_Manager : public UObject
{
	GENERATED_BODY()

public:

	UCityUtilsEditorContext_Notification* GetNotificationContext(const FS_CityUtilsNotificationInfo& Info, UObject* InGraphObject, const bool ShowNotification);

protected:

	UPROPERTY()
	TMap<UObject*, UCityUtilsEditorContext_Notification*> ActiveNotifications;
};
