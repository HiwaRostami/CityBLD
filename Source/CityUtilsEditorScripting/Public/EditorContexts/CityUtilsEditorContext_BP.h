// Copyright 2023 WorldBLD. All rights reserved. 

#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "UObject/TextProperty.h"

#include "EditorContexts/CityUtilsEditorContext_Notification.h"

#include "CityUtilsEditorContext_BP.generated.h"

class AActor;


/**
 * 
 */
UCLASS()
class CITYUTILSEDITORSCRIPTING_API UCityUtilsEditorContext_BP : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

	/*
		Return a NotificationContext object so you can pop up a notification in the right bottom corner.
	*/
	UFUNCTION(BlueprintPure, Category = "CityUtilsEditor|Notification", Meta = (DefaultToSelf = "InGraphObject", AdvancedDisplay = "2", ShowNotification = "true"))
		static UCityUtilsEditorContext_Notification* GetNotificationContext(const FS_CityUtilsNotificationInfo& Info, const bool ShowNotification, UObject* InGraphObject);


	/* Show a quick notification message */
	UFUNCTION(BlueprintCallable, Category = "CityUtilsEditor|Notification", Meta = (DefaultToSelf = "InGraphObject", AdvancedDisplay = "1", Duration = "8.0"))
		static void ShowQuickNotification(const FText Text, const FS_CityUtilsNotificationIcon Icon, EBPNotificationCompletionState State, const float Duration, FS_CityUtilsNotificationButtons Buttons, UObject* InGraphObject);

};