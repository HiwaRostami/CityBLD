// Copyright 2023 WorldBLD. All rights reserved. 

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Engine/DataAsset.h"
#include "Engine/DeveloperSettings.h"
#include "GameplayTagContainer.h"
#include "NativeGameplayTags.h"

#include "CityKitBase.generated.h"

///////////////////////////////////////////////////////////////////////////////////////////////////

CITYBUILDERRUNTIME_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Tag_CityBLD_Style);
CITYBUILDERRUNTIME_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Tag_CityBLD_Style_Street);
CITYBUILDERRUNTIME_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Tag_CityBLD_Style_KitRoad);
CITYBUILDERRUNTIME_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Tag_CityBLD_Style_KitRoadModule);
CITYBUILDERRUNTIME_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Tag_CityBLD_Style_RoadPreset);

///////////////////////////////////////////////////////////////////////////////////////////////////

// Used to reference or search for a particular style.
USTRUCT(BlueprintType)
struct FCityKitStyleReference
{
	GENERATED_BODY()

	/////////////////////////////////
	
	// The type of the style.
	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category="Style", Meta=(Categories="CityBLD.Style"))
	FGameplayTag Type;
	
	// The class of the style.
	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category="Style")
	TSubclassOf<class UCityKitStyleBase> Class;
	
	// The name of the style
	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category="Style")
	FString Name {TEXT("")};

	// Whether or not the target style is a sub-style (nested style).
	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category="Style")
	bool bIsSubStyle {false};

	////////////////////////////////

	// The unique id of the style we are referencing.
	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category="Style")
	FGuid Guid;
};

UCLASS(BlueprintType, Blueprintable, Abstract, EditInlineNew, DefaultToInstanced)
class CITYBUILDERRUNTIME_API UCityKitStyleBase : public UObject
{
	GENERATED_BODY()
public:
	UCityKitStyleBase();

	virtual void Serialize(FArchive& Ar) override;

	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category="Setup", Meta=(Categories="CityBLD.Style"))
	FGameplayTag StyleType;

	// The human-readable (localizable) name of this style.
	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category="Setup")
	FText StyleText {FText::FromString(TEXT("New Style"))};

	// Internal name used for lookups (if you aren't using the UniqueId). 
	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category="Setup")
	FString StyleName {TEXT("New Style")};

	// The unique id of this style.
	UPROPERTY(BlueprintReadOnly, VisibleAnywhere, AdvancedDisplay, Category="Setup")
	FGuid UniqueId;

	// Whether the id is actually shared with an existing style object.
	UPROPERTY(BlueprintReadOnly, VisibleAnywhere, AdvancedDisplay, Category="Setup")
	bool bIdIsShared {false};

	///////////////////////////////////////////////////////////////////////////////////////////////

	UFUNCTION(BlueprintPure, Category="CityBLD")
	FCityKitStyleReference CreateReference() const;

	UFUNCTION(BlueprintPure, BlueprintNativeEvent, Category="Style")
	TArray<UCityKitStyleBase*> SubStyles() const;

	UFUNCTION(BlueprintCallable, Category="CityBLD")
	UCityKitStyleBase* Duplicate(UObject* NewOwner, bool bSharedUniqueId = true) const;

	// Assigns a new UniqueId
	UFUNCTION(BlueprintCallable, Category="Style")
	void MakeUnique(bool bForce = false);

	//////////////////////////////////////////////////////////////////////////////////////////////

protected:
	virtual TArray<UCityKitStyleBase*> SubStyles_Implementation() const { return {}; }
};

// A primary (root-level) style.
UCLASS(BlueprintType, Blueprintable, Abstract)
class CITYBUILDERRUNTIME_API UCityKitPrimaryStyleBase : public UCityKitStyleBase
{
	GENERATED_BODY()
};

// A sub (nested) style.
UCLASS(BlueprintType, Blueprintable, Abstract)
class CITYBUILDERRUNTIME_API UCityKitSubStyleBase : public UCityKitStyleBase
{
	GENERATED_BODY()
};

///////////////////////////////////////////////////////////////////////////////////////////////////

// An actor placed in a map that lets you customize city generation settings.
UCLASS(BlueprintType, Blueprintable, Abstract)
class CITYBUILDERRUNTIME_API ACityKitBase : public AActor
{
	GENERATED_BODY()
public:
	///////////////////////////////////////////////////////////////////////////////////////////////

	// Whether or not this CityKit supports using the Road Editor
	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category="CityBLD")
	bool bSupportsRoadEditor {true};

	// The styles of this CityKit.
	UPROPERTY(BlueprintReadWrite, EditAnywhere, Instanced, Category="CityBLD", Meta=(TitleProperty="[{StyleType}] {StyleText}"))
	TArray<UCityKitPrimaryStyleBase*> Styles;

	// Extensions assigned to this CityKit.
	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category="CityBLD", Meta=(TitleProperty="{UserDisplayName}"))
	TArray<class UCityKitExtension*> Extensions; 

	///////////////////////////////////////////////////////////////////////////////////////////////

	UFUNCTION(BlueprintPure, Category="CityBLD|Style")
	const TArray<UCityKitStyleBase*>& GetAllStyles(bool bIncludeSubStyles = false);

	UFUNCTION(BlueprintPure, Category="CityBLD|Style")
	TArray<UCityKitStyleBase*> FindStylesByType(FGameplayTag Type, bool bIncludeSubStyles = false);

	UFUNCTION(BlueprintPure, Category="CityBLD|Style")
	TArray<UCityKitStyleBase*> FindStylesByClass(TSubclassOf<UCityKitStyleBase> Class, bool bIncludeSubStyles = false);

	UFUNCTION(BlueprintPure, Category="CityBLD|Style")
	UCityKitStyleBase* FindStyleByGuid(const FGuid& Guid);

	UFUNCTION(BlueprintPure, Category="CityBLD|Style")
	UCityKitStyleBase* FindStyleByTypeAndName(FGameplayTag Type, const FString& Name, bool bIncludeSubStyles = false);

	UFUNCTION(BlueprintPure, Category="CityBLD|Style")
	UCityKitStyleBase* FindStyleByClassAndName(TSubclassOf<UCityKitStyleBase> Class, const FString& Name, bool bIncludeSubStyles = false);

	UFUNCTION(BlueprintPure, Category="CityBLD|Style")
	UCityKitStyleBase* FindStyleByReference(const FCityKitStyleReference& Reference);

	// Call this to manually invalidate the style cache. This is done automatically when editing using the Editor. However if you are
	// manually constructing a CityKit in code you will want to call this whenever you change `Styles` in any way.
	UFUNCTION(BlueprintCallable, Category="CityBLD|Style")
	void InvalidateStyleCache();

	///////////////////////////////////////////////////////////////////////////////////////////////

	// >> AActor
	virtual void OnConstruction(const FTransform& Transform) override;
	// << AActor

#if WITH_EDITOR
	virtual void PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent) override;
#endif

private:
	bool bDirtyStyleCache {true};

	UPROPERTY(Transient, DuplicateTransient)
	TArray<UCityKitStyleBase*> CachedAllStyles;

	UPROPERTY(Transient, DuplicateTransient)
	TArray<UCityKitStyleBase*> CachedAllStylesDeep;
};

// An extension to a city kit.
UCLASS(BlueprintType, Blueprintable)
class CITYBUILDERRUNTIME_API UCityKitExtension : public UDataAsset
{
	GENERATED_BODY()
public:
	// Human-readable name display in interfaces.
	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category="CityBLD")
	FText UserDisplayName;

	// The styles to add to an owning city kit.
	UPROPERTY(BlueprintReadWrite, EditAnywhere, Instanced, Category="CityBLD", Meta=(TitleProperty="[{StyleType}] {StyleText}"))
	TArray<UCityKitPrimaryStyleBase*> Styles;
};

///////////////////////////////////////////////////////////////////////////////////////////////////

// A reference wrapper around a CityKit. This is so you have some meta-data about a kit before you
// have to fully load it.
USTRUCT(BlueprintType)
struct FCityKitBundleItem
{
	GENERATED_BODY()

	// Human-readable name display in interfaces.
	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category="CityBLD")
	FText UserDisplayName;

	// Soft reference to the CityKit class.
	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category="CityBLD", Meta=(Untracked))
	TSoftClassPtr<class ACityKitBase> CityKitClass;
};

// A reference wrapper around a CityKit. This is so you have some meta-data about a kit before you
// have to fully load it.
USTRUCT(BlueprintType)
struct FCityKitExtensionBundleItem
{
	GENERATED_BODY()

	// Human-readable name display in interfaces.
	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category="CityBLD")
	FText UserDisplayName;

	// Soft reference to the CityKit Extension class.
	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category="CityBLD", Meta=(Untracked))
	TSoftObjectPtr<class UCityKitExtension> Extension;
};

// The kinds of tutorial map
UENUM(BlueprintType)
enum class ECityKitExampleType : uint8
{
	Demo = 0,
	Tutorial,
	Misc,
};

// A reference wrapper to a map associated with the City Kits in the bundle. These will get populated
// in the "Welcome to CityBLD" window when you open up the tool.
USTRUCT(BlueprintType)
struct FCityKitExampleBundleItem
{
	GENERATED_BODY()

	// The type of example map.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="CityBLD")
	ECityKitExampleType Type {ECityKitExampleType::Misc};

	// The title of the map
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="CityBLD")
	FText Title;

	// The description of the map
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="CityBLD")
	FText Description;

	// Tile image for the level preview
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="CityBLD", Meta=(Untracked))
	TSoftObjectPtr<class UTexture2D> LevelPreview;

	// The map to load
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="CityBLD", Meta=(Untracked))
	TSoftObjectPtr<UWorld> LevelReference;

	// Whether or not this example shows up in the list of examples.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="CityBLD")
	bool bVisible {true};

	// Whether or not the user can actually load the example.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="CityBLD")
	bool bCanLoad {true};
};

///////////////////////////////////////////////////////////////////////////////////////////////////

// A collection of CityKits that a particular plugin provides.
UCLASS(BlueprintType)
class CITYBUILDERRUNTIME_API UCityKitBundle : public UDataAsset
{
	GENERATED_BODY()
public:
	
	// The list of city kits and metadata for it.
	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category="CityBLD", Meta=(Untracked))
	TArray<FCityKitBundleItem> CityKits;

	// List of city kit extensions.
	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category="CityBLD", Meta=(Untracked))
	TArray<FCityKitExtensionBundleItem> CityKitExtensions;

	// The example maps associated with this collection of kits.
	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category="CityBLD", Meta=(Untracked))
	TArray<FCityKitExampleBundleItem> ExampleMaps;
};

///////////////////////////////////////////////////////////////////////////////////////////////////

// These settings are loaded directly from the Plugin's INI file.
UCLASS(Config=CityKit)
class CITYBUILDERRUNTIME_API UCityKitPluginSettings : public UDeveloperSettings
{
    GENERATED_BODY()
public:
	
	// The city kit BPs available from this plugin that should be loaded.
	UPROPERTY(Config, VisibleAnywhere, BlueprintReadOnly, Category="CityBLD", Meta=(Untracked))
	TSoftObjectPtr<UCityKitBundle> CityKitBundle;

};

///////////////////////////////////////////////////////////////////////////////////////////////////
