// Copyright 2023 WorldBLD. All rights reserved.


#include "SidewalkConnector.h"
#include "RoadLogging.h"

void ASidewalkConnector::TryMigrateData()
{
	if (!bDataMigrated)
	{
		if (PerformDataMigration())
		{
			UE_LOG(LogRoadEditor, Log, TEXT("[Data Migration] %s had data to migrate, please resave your map"), *UKismetSystemLibrary::GetDisplayName(this));
			MarkPackageDirty();
		}
		bDataMigrated = true;
	}
}
