// Copyright 2023 WorldBLD. All rights reserved. 

#pragma once

#include "CoreMinimal.h"

#include "CityKitBase.h"
#include "CityKitStyles/SocketLightSettings.h"
#include "CityKitStyles/StreetScatterData.h"
#include "CityKitStyles/RoadSupportData.h"

class UStaticMesh;
class UModularKitRoadModuleStyle;

#include "ModularKitRoadStyle.generated.h"

///////////////////////////////////////////////////////////////////////////////////////////////////

CITYBUILDERRUNTIME_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Tag_CityBLD_Style_KitRoad_Highway);
CITYBUILDERRUNTIME_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Tag_CityBLD_Style_KitRoadModule_Merge);
CITYBUILDERRUNTIME_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Tag_CityBLD_Style_KitRoadModule_Split);

///////////////////////////////////////////////////////////////////////////////////////////////////

UENUM(BlueprintType)
enum class ERoadElevationType : uint8
{
	Standard = 0,
	Bridge,
	Tunnel,
};

USTRUCT(BlueprintType)
struct FModularKitRoadMeshData
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category="Data")
	TArray<TObjectPtr<UStaticMesh>> StandardMeshes;

	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category="Data")
	TArray<TObjectPtr<UStaticMesh>> BridgeMeshes;

	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category="Data")
	TArray<TObjectPtr<UStaticMesh>> TunnelMeshes;
	
	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category="Data")
	TArray<FStreetScatterData> StandardPropScatter;

	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category="Data")
	TArray<FStreetScatterData> BridgePropScatter;

	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category="Data")
	TArray<FStreetScatterData> TunnelPropScatter;
};

///////////////////////////////////////////////////////////////////////////////////////////////////

UCLASS(BlueprintType, Blueprintable, EditInlineNew)
class CITYBUILDERRUNTIME_API UModularKitRoadStyle : public UCityKitPrimaryStyleBase
{
	GENERATED_BODY()
public:
	UModularKitRoadStyle();

	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category="Style")
	FModularKitRoadMeshData PrimarySplineMesh;

	UPROPERTY(BlueprintReadWrite, EditAnywhere, Instanced, Category="Style", Meta=(TitleProperty="[{StyleType}] {StyleText}"))
	TArray<UModularKitRoadModuleStyle*> MergeModules;

	UPROPERTY(BlueprintReadWrite, EditAnywhere, Instanced, Category="Style", Meta=(TitleProperty="[{StyleType}] {StyleText}"))
	TArray<UModularKitRoadModuleStyle*> SplitModules;

	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category="Style")
	FRoadSupportData Supports;
	
	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category="Style")
	TArray<FSocketLightData> SocketLights;

protected:
	virtual TArray<UCityKitStyleBase*> SubStyles_Implementation() const;
};

UCLASS(BlueprintType, Blueprintable, EditInlineNew)
class CITYBUILDERRUNTIME_API UHighwayStyle : public UModularKitRoadStyle
{
	GENERATED_BODY()
public:
	UHighwayStyle();
};

///////////////////////////////////////////////////////////////////////////////////////////////////

USTRUCT(BlueprintType)
struct FModularRoadSocketData
{
	GENERATED_BODY()

	/** Enter the name of the modular kit road style that should be assigned when creating a new modular kit road at this socket. */
	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category="Data")
	FCityKitStyleReference StyleAtSocket;

	/** Tags associated with this socket. Use CityBLD.Detail.* to control editor tool behavior. */
	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category="Data", meta=(Categories="CityBLD.Detail"))
	FGameplayTagContainer SocketTags;

	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category="Data")
	FVector AttachmentStartOffset {FVector::ZeroVector};
};

///////////////////////////////////////////////////////////////////////////////////////////////////

UCLASS(BlueprintType, Blueprintable, EditInlineNew)
class CITYBUILDERRUNTIME_API UModularKitRoadModuleStyle : public UCityKitSubStyleBase
{
	GENERATED_BODY()
public:
	UModularKitRoadModuleStyle();

	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category="Style")
	FModularKitRoadMeshData Meshes;

	/** Enter the names of the sockets that exist in `Meshes` and what data is associated with each. */
	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category="Style")
	TMap<FName, FModularRoadSocketData> SocketData;

	/** Tags associated with this module generally. Use CityBLD.Detail.* to control editor tool behavior. */
	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category="Data", meta=(Categories="CityBLD.Detail"))
	FGameplayTagContainer PrimaryTags;
};

UCLASS(BlueprintType, Blueprintable, EditInlineNew)
class CITYBUILDERRUNTIME_API UHighwayMergeStyle : public UModularKitRoadModuleStyle
{
	GENERATED_BODY()
public:
	UHighwayMergeStyle();
};

UCLASS(BlueprintType, Blueprintable, EditInlineNew)
class CITYBUILDERRUNTIME_API UHighwaySplitStyle : public UModularKitRoadModuleStyle
{
	GENERATED_BODY()
public:
	UHighwaySplitStyle();
};

///////////////////////////////////////////////////////////////////////////////////////////////////
