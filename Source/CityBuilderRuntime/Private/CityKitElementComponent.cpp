// Copyright 2023 WorldBLD. All rights reserved.

#include "CityKitElementComponent.h"
#include "CityKitElementUtils.h"

#include "Async/Async.h"
#include "Kismet/KismetSystemLibrary.h"

void UCityKitElementComponent::OnRegister()
{
	Super::OnRegister();

	if (bAutoAssignOwnerToFolder)
	{
		UCityKitElementUtils::AssignActorsToCityFolderPath({GetOwner()});
	}
}

FCityKitElementProperties UCityKitElementComponent::CityKitElement_Properties_Implementation() const
{
	FCityKitElementProperties Props = ElementProperties;
	if (bUseOwningActorTraits)
	{
		if (AActor* MyOwner = GetOwner())
		{
			if (UKismetSystemLibrary::DoesImplementInterface(MyOwner, UCityKitElementInterface::StaticClass()))
			{
				Props = ICityKitElementInterface::Execute_CityKitElement_Properties(MyOwner);
			}
		}
	}
	return Props;
}

void UCityKitElementComponent::CityKitElement_UpdateRebuild_Implementation(bool bRerunConstructionScripts)
{
	if (bUseOwningActorTraits)
	{
		if (AActor* MyOwner = GetOwner())
		{
			if (UKismetSystemLibrary::DoesImplementInterface(MyOwner, UCityKitElementInterface::StaticClass()))
			{
				ICityKitElementInterface::Execute_CityKitElement_UpdateRebuild(MyOwner, bRerunConstructionScripts);
			}
		}
	}
	else
	{
		OnUpdateRebuild.Broadcast(this);

		if (bRerunConstructionScripts)
		{
			UCityKitElementUtils::TryForceRunConstructionScipts({GetOwner()});
		}
		
		// Gather all of the children, demolish them, then safely delete them.
		TArray<AActor*> TheChildren = ICityKitElementInterface::Execute_CityKitElement_Children(this, false);
		for (AActor* Child : TheChildren)
		{
			if (UObject* Implementor = UCityKitElementUtils::FindCityKitElementImplementor(Child))
			{
				ICityKitElementInterface::Execute_CityKitElement_UpdateRebuild(Implementor, bRerunConstructionScripts);
			}
		}
	}
}

void UCityKitElementComponent::CityKitElement_Demolish_Implementation()
{
	OnDemolished.Broadcast(this);

	if (bUseOwningActorTraits)
	{
		if (AActor* MyOwner = GetOwner())
		{
			if (UKismetSystemLibrary::DoesImplementInterface(MyOwner, UCityKitElementInterface::StaticClass()))
			{
				ICityKitElementInterface::Execute_CityKitElement_Demolish(MyOwner);
			}
		}
	}
	else
	{
		// Gather all of the children, demolish them, then safely delete them.
		TArray<AActor*> TheChildren = ICityKitElementInterface::Execute_CityKitElement_Children(this, false);
		for (AActor* Child : TheChildren)
		{
			if (UObject* Implementor = UCityKitElementUtils::FindCityKitElementImplementor(Child))
			{
				ICityKitElementInterface::Execute_CityKitElement_Demolish(Implementor);
			}

			if (IsValid(Child))
			{
				UCityKitElementUtils::SafeDeleteActor(Child);
			}
		}
	}
}

void UCityKitElementComponent::CityKitElement_DemolishRoads()
{
	TArray<AActor*> Children = UCityKitElementUtils::TryGetExpandedCityKitElementChildren(GetOwner());
	Children.Remove(GetOwner());
	for (AActor* Child : Children)
	{
		FCityKitElementProperties Properties = UCityKitElementUtils::TryGetCityKitElementProperties(Child);
		if (Properties.bValidElement && (Properties.bIsRoad || Properties.bIsRoadProp))
		{
			UCityKitElementUtils::CityKitElement_DemolishAndDestroy(Child);
		}
	}
}

void UCityKitElementComponent::CityKitElement_DemolishBuildings()
{
	TArray<AActor*> Children = UCityKitElementUtils::TryGetExpandedCityKitElementChildren(GetOwner());
	Children.Remove(GetOwner());
	for (AActor* Child : Children)
	{
		FCityKitElementProperties Properties = UCityKitElementUtils::TryGetCityKitElementProperties(Child);
		if (Properties.bValidElement && (Properties.bIsBuilding))
		{
			UCityKitElementUtils::CityKitElement_DemolishAndDestroy(Child);
		}
	}
}

AActor* UCityKitElementComponent::CityKitElement_ParentActor_Implementation() const
{
	AActor* Parent = ElementParent;
	if (bUseOwningActorTraits)
	{
		if (AActor* MyOwner = GetOwner())
		{
			if (UKismetSystemLibrary::DoesImplementInterface(MyOwner, UCityKitElementInterface::StaticClass()))
			{
				Parent = ICityKitElementInterface::Execute_CityKitElement_ParentActor(MyOwner);
			}
		}
	}
	return Parent;
}

TArray<AActor*> UCityKitElementComponent::CityKitElement_Children_Implementation(bool bIncludeSubChildren) const
{
	TArray<AActor*> TheChildren;
	if (bUseOwningActorTraits)
	{
		if (AActor* MyOwner = GetOwner())
		{
			if (UKismetSystemLibrary::DoesImplementInterface(MyOwner, UCityKitElementInterface::StaticClass()))
			{
				TheChildren = ICityKitElementInterface::Execute_CityKitElement_Children(MyOwner, bIncludeSubChildren);
			}
		}
	}
	else
	{
		TheChildren = bIncludeSubChildren? UCityKitElementUtils::CityKitElement_GetSubChildrenHelper(ElementChildren) : ElementChildren;
	}
	return TheChildren;
}

void UCityKitElementComponent::CityKitElement_RetrieveEdges_Implementation(TArray<FCityKitElementEdge>& OutEdges) const
{
	if (bUseOwningActorTraits)
	{
		if (AActor* MyOwner = GetOwner())
		{
			if (UKismetSystemLibrary::DoesImplementInterface(MyOwner, UCityKitElementInterface::StaticClass()))
			{
				ICityKitElementInterface::Execute_CityKitElement_RetrieveEdges(MyOwner, OutEdges);
			}
		}
	}
	else
	{
		OutEdges = ElementEdges;
	}
}

FCityKitElementEdge& UCityKitElementComponent::AllocateElementEdge(FName OptionalId)
{
	return ElementEdges[AllocateElementEdgeIndexed(OptionalId)];
}

int32 UCityKitElementComponent::AllocateElementEdgeIndexed(FName OptionalId)
{
	// NOTE: We can't allocate anything if we rely on the owner to do this for us.
	ensure(!bUseOwningActorTraits);

	// Search for an existing edge of this same name.
	if (!OptionalId.IsNone())
	{
		if (auto* ElementRef = ElementEdges.FindByPredicate([&](const FCityKitElementEdge& Member) -> bool { return Member.Id == OptionalId; }))
		{
			return ((int64)ElementRef - (int64)ElementEdges.GetData()) / sizeof(void*);
		}
	}

	FCityKitElementEdge& NewEdge = ElementEdges.AddDefaulted_GetRef();
    NewEdge.Owner = GetOwner();
    NewEdge.Id = OptionalId.IsNone() ? FName(FString::Printf(TEXT("Edge%d"), ElementEdges.Num() - 1)) : OptionalId;
    NewEdge.SplineCurveToWorldTransform = GetOwner()->GetActorTransform();

	return ElementEdges.Num() - 1;
}

FCityKitElementEdge& UCityKitElementComponent::AllocateElementEdgeAlongExtrudedPolyline(
	FName OptionalId, 
	FGameplayTagContainer Tags,
	const TArray<FTransform>& LocalSweepPath,
	UCurveFloat* SweepShape, 
	float Scale, 
	bool bAlongMax,
	int32& OutIndex)
{
	int32 EdgeIdx = AllocateElementEdgeIndexed(OptionalId);
	FCityKitElementEdge& NewEdge = ElementEdges[EdgeIdx];
	NewEdge.Tags = Tags;
	UCityKitElementUtils::CalculateEdgeAlongPolylinePath(LocalSweepPath, SweepShape, Scale, bAlongMax, NewEdge);

	OutIndex = EdgeIdx;
	return NewEdge;
}

void UCityKitElementComponent::CityKitElement_RetrievePoints_Implementation(TArray<FCityKitElementPoint>& OutPoints) const
{
	if (bUseOwningActorTraits)
	{
		if (AActor* MyOwner = GetOwner())
		{
			if (UKismetSystemLibrary::DoesImplementInterface(MyOwner, UCityKitElementInterface::StaticClass()))
			{
				ICityKitElementInterface::Execute_CityKitElement_RetrievePoints(MyOwner, OutPoints);
			}
		}
	}
	else
	{
		OutPoints = ElementPoints;
	}
}

FCityKitElementPoint& UCityKitElementComponent::AllocateElementPoint(FName OptionalId)
{
	return ElementPoints[AllocateElementPointIndexed(OptionalId)];
}

int32 UCityKitElementComponent::AllocateElementPointIndexed(FName OptionalId)
{
	// NOTE: We can't allocate anything if we rely on the owner to do this for us.
	ensure(!bUseOwningActorTraits);

	// Search for an existing edge of this same name.
	if (!OptionalId.IsNone())
	{
		if (auto* ElementRef = ElementPoints.FindByPredicate([&](const FCityKitElementPoint& Member) -> bool { return Member.Id == OptionalId; }))
		{
			return ((int64)ElementRef - (int64)ElementPoints.GetData()) / sizeof(void*);
		}
	}

	FCityKitElementPoint& NewPoint = ElementPoints.AddDefaulted_GetRef();
    NewPoint.Owner = GetOwner();
    NewPoint.Id = OptionalId.IsNone() ? FName(FString::Printf(TEXT("Point%d"), ElementPoints.Num() - 1)) : OptionalId;

	return ElementPoints.Num() - 1;
}

void UCityKitElementComponent::ValidateChildAssociations(TArray<AActor*>& OutInvalidChildren)
{
	TArray<AActor*> Children = ICityKitElementInterface::Execute_CityKitElement_Children(this, /* Sub-children? */ false);
	AActor* MyOwner = GetOwner();

	OutInvalidChildren.Empty();
	for (AActor* Child : Children)
	{
		if (UObject* ChildImpl = UCityKitElementUtils::FindCityKitElementImplementor(Child))
		{
			AActor* ReportedParent = ICityKitElementInterface::Execute_CityKitElement_ParentActor(ChildImpl);
			if (MyOwner != ReportedParent)
			{
				OutInvalidChildren.Add(Child);
			}
		}
	}
}

void UCityKitElementComponent::RerunOwnerConstructionScript()
{
	if (IsValid(GetOwner()))
	{
		UCityKitElementUtils::TryForceRunConstructionScipts({GetOwner()});
	}
}

bool UCityKitElementComponent::SetAssignedStyle(UCityKitStyleBase* Style, bool bForce)
{
	bool bAcceptedStyle = true;
	if (IsValid(Style))
	{
		bAcceptedStyle = Style->StyleType.GetSingleTagContainer().HasAny(AllowedElementStyles);
	}
	if (bAcceptedStyle)
	{
		FGuid OriginalId;
		bool bDestroyCurrent = false;
		UCityKitStyleBase* OutgoingStyle = AssignedStyle;
		if (IsValid(OutgoingStyle))
		{
			OriginalId = OutgoingStyle->UniqueId;
		}

		// Actually assign the pointer
		if (IsValid(Style) && ((OriginalId != Style->UniqueId) || bForce))
		{
			AssignedStyle = Style->Duplicate(this, /* Shared ID */ true);
			bDestroyCurrent = true;
		}
		else if (!IsValid(Style))
		{
			AssignedStyle = nullptr;
		}

		// Notify if the style actually changed
		if (OutgoingStyle != AssignedStyle)
		{
			OnStyleAssigned.Broadcast(this);
		}

		// Destroy the old one
		if (bDestroyCurrent && OutgoingStyle)
		{
			OutgoingStyle->ConditionalBeginDestroy();
		}
	}
	return bAcceptedStyle;
}

UCityKitStyleBase* UCityKitElementComponent::GetAssignedStyle() const
{
	return AssignedStyle;
}
