// Copyright 2023 WorldBLD. All rights reserved. 

#include "CityBuilderMainWidget.h"

#include "CityEditorToolkit.h"
#include "CityBuilderToolPaletteWidget.h"
#include "CityBuilderToolButtonWidget.h"

///////////////////////////////////////////////////////////////////////////////////////////////////

void UCityBuilderMainWidget::SetTools(TArray<UCityBuilderToolPaletteWidget*> Tools)
{
	TabButtonContainer->ClearChildren();
	MainWidgetSwitcher->ClearChildren();

	UWorld* World = GEditor->GetEditorWorldContext().World();
	if (!IsValid(World))
	{
		return;
	}

	for (UCityBuilderToolPaletteWidget* Tool : Tools)
	{
		if (!IsValid(Tool))
		{
			continue;
		}

		FLocalWidgetSet& WidgetSet = AssignedWidgets.AddDefaulted_GetRef();
		if (IsValid(ButtonWidgetClass))
		{
			UCityBuilderToolButtonWidget* NewButton = CreateWidget<UCityBuilderToolButtonWidget>(World, ButtonWidgetClass);
			if (IsValid(NewButton))
			{
				NewButton->OptionalId = Tool->ToolId;
				NewButton->SetIcon(Tool->ToolTabIcon.LoadSynchronous());
				NewButton->SetCustomTooltip(Tool->ToolDisplayName);
				NewButton->OnClicked.AddUniqueDynamic(this, &UCityBuilderMainWidget::OnButtonClicked);
				TabButtonContainer->AddChild(NewButton);
				WidgetSet.ButtonContent = NewButton;
			}
		}

		WidgetSet.UniqueId = Tool->ToolId;
		WidgetSet.BodyContent = Tool;
		MainWidgetSwitcher->AddChild(Tool);
	}

	SetActiveTool(ActiveTool);
}

void UCityBuilderMainWidget::OnButtonClicked(UWidget* Widget)
{
	if (UCityBuilderToolButtonWidget* ToolButton = Cast<UCityBuilderToolButtonWidget>(Widget))
	{
		SetActiveTool(ToolButton->OptionalId);
	}
}

void UCityBuilderMainWidget::OnLoadedCityKitsChanged(UCityBuilderEdMode* InEdMode)
{
	if (!IsValid(EdMode))
	{
		return;
	}

	// Update the enabled state of various buttons and widgets.
	bool bAtLeastOneKitLoaded = EdMode->LoadedCityKits.Num() > 0;
	for (const FLocalWidgetSet& WidgetSet : AssignedWidgets)
	{
		if (WidgetSet.BodyContent.IsValid() && WidgetSet.ButtonContent.IsValid())
		{
			bool bShouldBeEnabled = !WidgetSet.BodyContent->bRequiresLoadedCityKits || 
					(WidgetSet.BodyContent->bRequiresLoadedCityKits && bAtLeastOneKitLoaded);

			// If no Kit is relevant to this tool palette, then disable it.
			int32 SupportedKits = 0;
			for (ACityKitBase* CityKit : EdMode->LoadedCityKits)
			{
				if (WidgetSet.BodyContent->IsToolPaletteSupportedByCityKit(CityKit))
				{
					SupportedKits += 1;
				}
			}
			bool bSetEnabled = bShouldBeEnabled && (WidgetSet.BodyContent->bIsAlwaysEnabled || (SupportedKits > 0));
// [PROD-REM] START
			if (!EdMode->IsLicensed())
			{
				// If you don't have a license, the only tab enabled is the Settings tab.
				bSetEnabled = (WidgetSet.BodyContent->ToolId == FName(TEXT("Settings")));
			}
// [PROD-REM] END
			WidgetSet.ButtonContent->SetEnabled(bShouldBeEnabled && bSetEnabled);
		}
	}
}

void UCityBuilderMainWidget::MakeFirstEnabledPaletteActive()
{
	for (const FLocalWidgetSet& WidgetSet : AssignedWidgets)
	{
		if (WidgetSet.BodyContent.IsValid() && WidgetSet.ButtonContent.IsValid())
		{
			if (WidgetSet.ButtonContent->bButtonIsEnabled)
			{
				SetActiveTool(WidgetSet.UniqueId);
				break;
			}
		}
	}
}

void UCityBuilderMainWidget::SetActiveTool(const FName& NewActiveTool)
{
	if (IsValid(EdMode) && !EdMode->IsThisEdModeActive())
	{
		// Don't allow tool switching if we aren't presented on screen.
		return;
	}

	for (int32 Idx = 0; Idx < AssignedWidgets.Num(); Idx += 1)
	{
		const FLocalWidgetSet& WidgetSet = AssignedWidgets[Idx];
		UCityBuilderToolPaletteWidget* Tool = WidgetSet.BodyContent.Get();
		if (IsValid(Tool) && (ActiveTool == WidgetSet.UniqueId))
		{
			Tool->ToolPaletteDeactivate();
		}

		if (WidgetSet.UniqueId == NewActiveTool)
		{
			MainWidgetSwitcher->SetActiveWidget(Tool);
			WidgetSet.ButtonContent->SetHighlighted(true);
			NewToolTabSelected(Tool);
			if (IsValid(Tool))
			{
				Tool->ToolPaletteActivate();
			}
		}
		else
		{
			WidgetSet.ButtonContent->SetHighlighted(false);
		}
	}

	ActiveTool = NewActiveTool;
}

UCityBuilderToolPaletteWidget* UCityBuilderMainWidget::GetActiveTool() const
{
	for (int32 Idx = 0; Idx < AssignedWidgets.Num(); Idx += 1)
	{
		const FLocalWidgetSet& WidgetSet = AssignedWidgets[Idx];
		UCityBuilderToolPaletteWidget* Tool = WidgetSet.BodyContent.Get();
		if (IsValid(Tool) && (ActiveTool == WidgetSet.UniqueId))
		{
			return Tool;
		}
	}

	return nullptr;
}

FName UCityBuilderMainWidget::GetFirstToolName() const
{
	return (AssignedWidgets.Num() > 0) ? AssignedWidgets[0].UniqueId : NAME_None;
}

void UCityBuilderMainWidget::ResetContent()
{
	for (int32 Idx = 0; Idx < AssignedWidgets.Num(); Idx += 1)
	{
		const FLocalWidgetSet& WidgetSet = AssignedWidgets[Idx];
		if (WidgetSet.ButtonContent.IsValid())
		{
			WidgetSet.ButtonContent->Rename(nullptr, GetTransientPackage(), REN_DoNotDirty);
		}
		if (WidgetSet.BodyContent.IsValid())
		{
			WidgetSet.BodyContent->Rename(nullptr, GetTransientPackage(), REN_DoNotDirty);
		}
	}

	AssignedWidgets.Empty();
}

///////////////////////////////////////////////////////////////////////////////////////////////////
