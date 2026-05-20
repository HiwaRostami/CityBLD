// Copyright 2023 WorldBLD. All rights reserved. 

#pragma once

#include "CoreMinimal.h"
#include "Components/SplineComponent.h"
#include "GameplayTagContainer.h"

#include "ICityKitElementInterface.generated.h"

///////////////////////////////////////////////////////////////////////////////////////////////////

USTRUCT(BlueprintType)
struct FCityKitElementProperties
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category="CityKitElement")
	bool bValidElement {true};

	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category="CityKitElement")
	bool bIsBuilding {false};

	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category="CityKitElement")
	bool bIsRoad {false};

	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category="CityKitElement")
	bool bIsRoadProp {false};

	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category="CityKitElement")
	bool bIsBoundary {false};

	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category="CityKitElement")
	bool bIsVehicle {false};

	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category="CityKitElement")
	bool bIsHiddenElement {false};

	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category="CityKitElement")
	bool bIsPlaceholder {false};
};

// An edge to a CityKit element.
USTRUCT(BlueprintType)
struct FCityKitElementEdge
{
	GENERATED_BODY()

	// Which actor owns this edge.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="CityKitElement")
	AActor* Owner {nullptr};
	
	// The unique identifier of this edge in Owner.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="CityKitElement")
	FName Id {NAME_None};

	// Tags for this edge.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="CityKitElement", Meta=(Categories="CityBLD.Detail"))
	FGameplayTagContainer Tags;

	// The spline representing this edge (optional).
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="CityKitElement")
	USplineComponent* Spline {nullptr};

	// The transform of Spline/SplineCurve.
	/// @FIXME: This should probably be a local transform and we need to apply the Owner's ToWorld transform as well
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="CityKitElement")
	FTransform SplineCurveToWorldTransform;

	// Used if Spline is invalid.
	UPROPERTY()
	FSplineCurves SplineCurve;

	void AddPoint(const FVector& Location, const FQuat& Rotation = FQuat::Identity, const FVector& Scale = FVector(1), bool bLinear = true);
	bool operator==(const FCityKitElementEdge& RHS) const;
	bool operator==(const struct FCityKitElementEdgeRef& RHS) const;
};

// A reference to an Edge.
USTRUCT(BlueprintType)
struct FCityKitElementEdgeRef
{
	GENERATED_BODY()

	// The owner of the referenced Edge.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="CityKitElement")
	AActor* Owner {nullptr};

	// The ID of the referenced Edge.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="CityKitElement")
	FName Id {NAME_None};

	// Tags for the referenced edge.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="CityKitElement")
	FGameplayTagContainer Tags;

	// Whether or not we are referring to the reversed version of the Edge.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="CityKitElement")
	bool bFlipped {false};

	FCityKitElementEdgeRef() {}
	FCityKitElementEdgeRef(const FCityKitElementEdge& Edge) : Owner(Edge.Owner), Id(Edge.Id), Tags(Edge.Tags) {}

	bool IsValid() const;
	FCityKitElementEdge* Get() const;

	bool operator==(const FCityKitElementEdge& RHS) const;
	bool operator==(const FCityKitElementEdgeRef& RHS) const;
};

USTRUCT(BlueprintType)
struct FCityKitElementPoint
{
	GENERATED_BODY()

	// Which actor owns this point.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="CityKitElement")
	AActor* Owner {nullptr};
	
	// The unique identifier of this point in Owner.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="CityKitElement")
	FName Id {NAME_None};

	// Tags for this point.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="CityKitElement", Meta=(Categories="CityBLD.Detail"))
	FGameplayTagContainer Tags;

	// The location of this point in the local space of Owner.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="CityKitElement")
	FVector Location {FVector::ZeroVector};

	// The magnitude of the tangent at this point.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="CityKitElement")
	float TangentMagnitude {0.0f};

	// The transform that orients this point in the Owner's local space. Apply the owner's transform to get the
	// world transform of this point.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="CityKitElement")
	FTransform LocalTransform;

	bool operator==(const FCityKitElementPoint& RHS) const;
};

///////////////////////////////////////////////////////////////////////////////////////////////////

UINTERFACE(MinimalAPI, BlueprintType)
class UCityKitElementInterface : public UInterface { GENERATED_BODY() };

// Abstracted version of a entity that is placeable from a CityKit.
class CITYBUILDERRUNTIME_API ICityKitElementInterface
{
	GENERATED_BODY()

public:

	// Gets the properties of this element.
	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, CallInEditor, Category="CityKitElement")
	FCityKitElementProperties CityKitElement_Properties() const;

	// Called when the underlying data of this element has changed and we need to rebuild or recalculate data.
	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, CallInEditor, Category="CityKitElement")
	void CityKitElement_UpdateRebuild(bool bRerunConstructionScripts);

	// Destroys this element's associated actors and detaches from other associated actors. This does
	// not destroy this actor (you must do that yourself).
	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, CallInEditor, Category="CityKitElement")
	void CityKitElement_Demolish();

	// Returns the logical owning parent actor to this element.
	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, CallInEditor, Category="CityKitElement")
	AActor* CityKitElement_ParentActor() const;

	// Returns the child-spawned actors of this element.
	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, CallInEditor, Category="CityKitElement")
	TArray<AActor*> CityKitElement_Children(bool bIncludeSubChildren = false) const;

	// Grabs all of the edges of the element.
	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, CallInEditor, Category="CityKitElement")
	void CityKitElement_RetrieveEdges(TArray<FCityKitElementEdge>& OutEdges) const;

	// Grabs all of the points of the element.
	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, CallInEditor, Category="CityKitElement")
	void CityKitElement_RetrievePoints(TArray<FCityKitElementPoint>& OutPoints) const;

protected:
	virtual FCityKitElementProperties CityKitElement_Properties_Implementation() const {return FCityKitElementProperties();}
	virtual void CityKitElement_UpdateRebuild_Implementation(bool bRerunConstructionScripts) {}
	virtual void CityKitElement_Demolish_Implementation() {}
	virtual AActor* CityKitElement_ParentActor_Implementation() const {return nullptr;}
	virtual TArray<AActor*> CityKitElement_Children_Implementation(bool bIncludeSubChildren) const {return TArray<AActor*>();}
	virtual void CityKitElement_RetrieveEdges_Implementation(TArray<FCityKitElementEdge>& OutEdges) const {OutEdges.Empty();}
	virtual void CityKitElement_RetrievePoints_Implementation(TArray<FCityKitElementPoint>& OutPoints) const {OutPoints.Empty();}
};

///////////////////////////////////////////////////////////////////////////////////////////////////

