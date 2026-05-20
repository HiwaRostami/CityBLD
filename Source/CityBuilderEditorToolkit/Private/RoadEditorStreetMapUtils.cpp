// Copyright 2023 WorldBLD. All rights reserved. 

#include "RoadEditorStreetMapUtils.h"

#include "Kismet/KismetSystemLibrary.h"

#include "Road.h"
#include "RoadIntersection.h"
#include "RoadControlSplineComponent.h"
#include "RoadEditorUtilityLibrary.h"
#include "CityKitElementUtils.h"

void URoadEditorStreetMapUtils::CombineRoadsAllJoints(FCombineRoadsAtJointSettings Settings, FStreetMapRoadStripResult& InRoadStrips)
{
	TGuardValue<bool> AutoRestore(GAllowActorScriptExecutionInEditor, true);

	// Pre-split all of the roads at every joint.
	if (Settings.bSplitRoads)
	{
		TMap<AActor*, TMap<int32, TArray<int32>>> RoadToJointMap;
		TMap<AActor*, TArray<int32>> SplitPoints;
		for (const auto& KVP : InRoadStrips.Joints)
		{
			const FStreetMapRoadJoint& Joint = KVP.Value;
			for (int32 Idx = 0; Idx < Joint.Items.Num(); Idx += 1)
			{
				const auto& Item = Joint.Items[Idx];
				if (IsValid(Item.RoadActor))
				{
					RoadToJointMap.FindOrAdd(Item.RoadActor).FindOrAdd(KVP.Key).Add(Idx);
					SplitPoints.FindOrAdd(Item.RoadActor).AddUnique(Item.RoadPointIndex);
				}
			}
		}

		for (auto& KVP : SplitPoints)
		{
			if (ARoad* Road = Cast<ARoad>(KVP.Key))
			{
				if (Settings.bIncrementSlowTaskProgress)
				{
					UCityKitElementSubsystem::UpdateSlowTask(1);
					if (UCityKitElementSubsystem::UserRequestedCancelSlowTask())
					{
						break;
					}
				}

				Algo::Sort(KVP.Value);
				Algo::Reverse(KVP.Value);

				for (int32 RoadPoint : KVP.Value)
				{
					// No need to split at start or end, and only if you have 3 or more roads coming into a spot
					if ((RoadPoint == 0) || (RoadPoint == (Road->ControlSpline->GetNumberOfSplinePoints() - 1)))
					{
						continue;
					}

					FSpawnRoadElementParams SpawnParams = Settings.RoadSpawnTemplate;
					if (!IsValid(SpawnParams.ElementClass))
					{
						SpawnParams.ElementClass = Road->GetClass();
					}
					SpawnParams.Template = Road;
					SpawnParams.Transform = Road->GetActorTransform();

					ARoad* NewRoad = URoadEditorFunctionLibrary::SplitRoad(Road, (float)RoadPoint, SpawnParams);
					NewRoad->SpawnModules();

					InRoadStrips.GeneratedRoadSegments.Add(NewRoad);
					for (auto& JointKVP : RoadToJointMap[Road])
					{
						int32 JointIdx = JointKVP.Key;
						for (int32 ItemIdx : JointKVP.Value)
						{
							FStreetMapRoadJointItem& Item = InRoadStrips.Joints[JointIdx].Items[ItemIdx];
							int32 SavedRoadIndex = Item.RoadIndex;
							int32 SavedRoadPointIndex = Item.RoadPointIndex;
							if (Item.RoadActor == Road)
							{
								if (Item.RoadPointIndex > RoadPoint)
								{
									Item.RoadActor = NewRoad;
									Item.RoadPointIndex -= RoadPoint;
									ensure((Item.RoadPointIndex == 0) || 
											(Item.RoadPointIndex == NewRoad->ControlSpline->GetNumberOfSplinePoints() - 1));
								}

								if (SavedRoadPointIndex == RoadPoint)
								{
									FStreetMapRoadJointItem& NewItem = InRoadStrips.Joints[JointIdx].Items.AddDefaulted_GetRef();
									NewItem.RoadActor = NewRoad;
									NewItem.RoadIndex = SavedRoadIndex;
									NewItem.RoadPointIndex = 0;
								}
							}
						}
					}
				}
			}
		}
	}

	
	// Connect all of the roads at every join.
	if (Settings.bFormIntersections)
	{
		TMap<int32, FVector> PerJointLocations;
		for (auto& KVP : InRoadStrips.Joints)
		{
			FStreetMapRoadJoint& InJoint = KVP.Value;
			// Split each road as needed and then combine each road together into a single intersection.
			for (const FStreetMapRoadJointItem& Item : InJoint.Items)
			{
				if (ARoad* Road = Cast<ARoad>(Item.RoadActor))
				{
					// Just take the first one and assume they are all the same (?)
					PerJointLocations.Emplace(KVP.Key, Road->ControlSpline->GetWorldLocationAtSplinePoint(Item.RoadPointIndex));
					break;
				}
			}
		}

		for (auto& KVP : InRoadStrips.Joints)
		{
			if (Settings.bIncrementSlowTaskProgress)
			{
				if (UCityKitElementSubsystem::UserRequestedCancelSlowTask())
				{
					break;
				}
			}

			FStreetMapRoadJoint& InJoint = KVP.Value;
			TArray<TPair<AActor*, FName>> RoadsToConnect;
			if (Settings.bIncrementSlowTaskProgress)
			{
				UCityKitElementSubsystem::UpdateSlowTask(1);
			}
	
			// Split each road as needed and then combine each road together into a single intersection.
			for (const FStreetMapRoadJointItem& Item : InJoint.Items)
			{
				if (ARoad* Road = Cast<ARoad>(Item.RoadActor))
				{
					// Because of our splitting process, the point is either the begin or end of the road segment.
					// Just add the road no questions asked.
					RoadsToConnect.Add({Item.RoadActor, (Item.RoadPointIndex == 0) ? FName(TEXT("Begin")) : FName(TEXT("End"))});
				}
			}
			
			if (PerJointLocations.Contains(KVP.Key) && (RoadsToConnect.Num() > 1))
			{
				FSpawnRoadElementParams SpawnParams = Settings.IntersectionSpawnTemplate;
				SpawnParams.Transform =	FTransform(PerJointLocations[KVP.Key]);
				ensure(IsValid(SpawnParams.ElementClass));

				ARoadIntersection* Intersection = URoadEditorFunctionLibrary::SpawnIntersection(RoadsToConnect[0].Key, SpawnParams);
				InJoint.PrincipalAssignedActor = Intersection;
		
				for (const auto& RKVP : RoadsToConnect)
				{
					IRoadNodeInterface::Execute_RoadNode_Connect(RKVP.Key, Intersection, RKVP.Value, "Center");
				}
		
				check(Intersection->ConnectedNodes.Num() == RoadsToConnect.Num());

				// Rebuild intersection
				IRoadNodeInterface::Execute_RoadNode_Update(Intersection, true);
				Intersection->SpawnModules();

				for (const auto& RKVP : RoadsToConnect)
				{
					if (ARoad* Road = Cast<ARoad>(RKVP.Key))
					{
						Road->SpawnModules();
					}
				}
			}
		}
	}
}
