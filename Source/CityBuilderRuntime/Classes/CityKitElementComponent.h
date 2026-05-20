// Copyright 2023 WorldBLD. All rights reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"

#include "ICityKitElementInterface.h"
#include "CityKitBase.h"

#include "CityKitElementComponent.generated.h"

///////////////////////////////////////////////////////////////////////////////////////////////////

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FCityKitElementEvent, class UCityKitElementComponent*, Element);

// Component that maintains references between various elements present in a CityKit.
UCLASS(BlueprintType, Blueprintable, ClassGroup = (CityBLD), meta = (BlueprintSpawnableComponent))
class UCityKitElementComponent : public UActorComponent, public ICityKitElementInterface
{
	GENERATED_BODY()

public:
	///////////////////////////////////////////////////////////////////////////////////////////////

	// Whether or not to use the properties on the parent actor (it implements ICityKitElementInterface) or to use the properties
	// directly from this component (default).
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="CityKitElement")
	bool bUseOwningActorTraits {false};

	// The properties of this element. Used for filtering and comparing elements.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="CityKitElement", Meta=(EditCondition="!bUseOwningActorTraits"))
	FCityKitElementProperties ElementProperties;

	// The parent actor to this element.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="CityKitElement", Meta=(EditCondition="!bUseOwningActorTraits"))
	AActor* ElementParent {nullptr};

	// The child actors of this element.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="CityKitElement", Meta=(EditCondition="!bUseOwningActorTraits"))
	TArray<AActor*> ElementChildren;

	// The edges of this element.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="CityKitElement", Meta=(EditCondition="!bUseOwningActorTraits"))
	TArray<FCityKitElementEdge> ElementEdges;

	// The points of this element.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="CityKitElement", Meta=(EditCondition="!bUseOwningActorTraits"))
	TArray<FCityKitElementPoint> ElementPoints;

	// Which styles are allowed to be assigned to this element.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="CityKitElement", Meta=(Categories="CityBLD.Style"))
	FGameplayTagContainer AllowedElementStyles;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="CityKitElement")
	bool bAutoAssignOwnerToFolder {true};

	///////////////////////////////////////////////////////////////////////////////////////////////

	// Called when CityKitElement_UpdateRebuild() is triggered.
	UPROPERTY(BlueprintAssignable)
	FCityKitElementEvent OnUpdateRebuild;

	// Called when CityKitElement_Demolish() is triggered.
	UPROPERTY(BlueprintAssignable)
	FCityKitElementEvent OnDemolished;

	// Called when SetAssignedStyle() actually changes the style.
	UPROPERTY(BlueprintAssignable)
	FCityKitElementEvent OnStyleAssigned;

	///////////////////////////////////////////////////////////////////////////////////////////////

	// Allocates a new element edge.
	UFUNCTION(BlueprintCallable, Category="CityKitElement")
	FCityKitElementEdge& AllocateElementEdge(FName OptionalId = NAME_None);

	UFUNCTION(BlueprintCallable, Category="CityKitElement")
	int32 AllocateElementEdgeIndexed(FName OptionalId = NAME_None);

	// Allocates an edge along a swept polyline.
	UFUNCTION(BlueprintCallable, Category="CityKitElement")
	FCityKitElementEdge& AllocateElementEdgeAlongExtrudedPolyline(FName OptionalId, UPARAM(meta=(Categories="CityBLD.Detail.Edge")) FGameplayTagContainer Tags, 
			const TArray<FTransform>& LocalSweepPath, UCurveFloat* SweepShape, float Scale, bool bAlongMax, int32& OutIndex);

	// Allocates a new element point.
	UFUNCTION(BlueprintCallable, Category="CityKitElement")
	FCityKitElementPoint& AllocateElementPoint(FName OptionalId = NAME_None);

	// Allocates a new element point returns its index.
	UFUNCTION(BlueprintCallable, Category="CityKitElement")
	int32 AllocateElementPointIndexed(FName OptionalId = NAME_None);

	///////////////////////////////////////////////////////////////////////////////////////////////

	// Goes through the immediate children and verifies that they have their parent set to the owning actor.
	UFUNCTION(BlueprintCallable, Category="CityKitElement")
	void ValidateChildAssociations(TArray<AActor*>& OutInvalidChildren);

	UFUNCTION(CallInEditor, Category="CityKitElement|Util")
	void RerunOwnerConstructionScript();

	///////////////////////////////////////////////////////////////////////////////////////////////

	// Sets the assigned style storing a local copy of it, calling `OnStyleAssigned` when this happens. 
	// Returns false if the style could not be accepted (SEE: AllowedElementStyles). By default all styles
	// are duplicated as sharing a unique id. 
	UFUNCTION(BlueprintCallable, Category="CityKitElement")
	bool SetAssignedStyle(UCityKitStyleBase* Style, bool bForce = false);

	// Retrieves the assigned style.
	UFUNCTION(BlueprintPure, Category="CityKitElement")
	UCityKitStyleBase* GetAssignedStyle() const;

	///////////////////////////////////////////////////////////////////////////////////////////////

	UFUNCTION(BlueprintCallable, Category="CityKitElement")
	void CityKitElement_DemolishRoads();

	UFUNCTION(BlueprintCallable, Category="CityKitElement")
	void CityKitElement_DemolishBuildings();

	///////////////////////////////////////////////////////////////////////////////////////////////

	// >> UActorComponent
	virtual void OnRegister() override;
	// << UActorComponent

protected:
	// > ICityKitElementInterface
	virtual FCityKitElementProperties CityKitElement_Properties_Implementation() const override;
	virtual void CityKitElement_UpdateRebuild_Implementation(bool bRerunConstructionScripts) override;
	virtual void CityKitElement_Demolish_Implementation() override;
	virtual AActor* CityKitElement_ParentActor_Implementation() const override;
	virtual TArray<AActor*> CityKitElement_Children_Implementation(bool bIncludeSubChildren) const override;
	virtual void CityKitElement_RetrieveEdges_Implementation(TArray<FCityKitElementEdge>& OutEdges) const override;
	virtual void CityKitElement_RetrievePoints_Implementation(TArray<FCityKitElementPoint>& OutPoints) const override;
	// < ICityKitElementInterface

	UPROPERTY(EditAnywhere, Instanced, Category="CityKitElement", Meta=(TitleProperty="[{StyleType}] {StyleText}"))
	UCityKitStyleBase* AssignedStyle;
};

///////////////////////////////////////////////////////////////////////////////////////////////////
