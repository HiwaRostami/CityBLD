// Copyright 2023 WorldBLD. All rights reserved. 

#include "EditorContexts/CityUtilsEditorContext_BP.h"

#include "EditorContexts/CityUtilsEditorContext_Manager.h"
#include "CityUtilsEditorScripting.h"

#include "Editor.h"
#include "AssetRegistry/AssetRegistryModule.h"


UCityUtilsEditorContext_Notification* UCityUtilsEditorContext_BP::GetNotificationContext(const FS_CityUtilsNotificationInfo& Info, const bool ShowNotification, UObject* InGraphObject)
{
	FCityUtilsEditorScriptingModule& CityUtilsEditorScriptModule = FModuleManager::Get().LoadModuleChecked<FCityUtilsEditorScriptingModule>(TEXT("CityUtilsEditorScripting"));
	return CityUtilsEditorScriptModule.GetContextManager().GetNotificationContext(Info, InGraphObject, ShowNotification);
}

void UCityUtilsEditorContext_BP::ShowQuickNotification(const FText Text, const FS_CityUtilsNotificationIcon Icon, EBPNotificationCompletionState State, const float Duration, FS_CityUtilsNotificationButtons Buttons, UObject* InGraphObject)
{
	FS_CityUtilsNotificationInfo info;
	info.Text = Text;
	info.ExpireDuration = Duration;
	info.Buttons = Buttons;
	
	if (Icon.Texture != nullptr) {
		FSlateBrush brush;
		brush.SetResourceObject(Icon.Texture);
		brush.ImageSize = Icon.Size;
		info.Image = brush;
	}

	UCityUtilsEditorContext_Notification* notification = GetNotificationContext(info, true, InGraphObject);
	notification->SetCompletionState(State);
}

