// Copyright WorldBLD LLC. All rights reserved. 

#pragma once

#include "Kismet/BlueprintFunctionLibrary.h"

#include "CityMiscUtils.generated.h"

///////////////////////////////////////////////////////////////////////////////////////////////////

// A BP-friendly wrapper around EObjectFlags (CPP-only)
UENUM(BlueprintType, Meta=(Bitflags, UseEnumValuesAsMaskValuesInEditor = "true", ScriptName="ObjectFlags"))
enum class EObjectFlagsBP : uint8
{
	// No Flags set
    NoFlags				= 0,
	
	// Object is publically visible outside of package
	Public				= 1 << 0,

	// Keep object around for editing even if unreference
	Standalone			= 1 << 1,

	// Object is transactional
	Transactional		= 1 << 2,
	
	// This object is its class's default object
	ClassDefaultObject	= 1 << 3,

	// This object is a template for another object - treat like a class default object
	ArchetypeObject		= 1 << 4,

	// Object is transient
	Transient			= 1 << 5,

	// Flagged on subobjects that are defaults
	DefaultSubObject    = 1 << 6,

	///////////////////////////////////////////////////////////////////////////////////////////////

	// Mask for all object flags
	AllFlagsMask		= 0xFF,

	// Sub-objects will inherit these flags from their SuperObject
	PropagateToSubObjectsMask = Public | ArchetypeObject | Transactional | Transient,
};

ENUM_CLASS_FLAGS(EObjectFlagsBP);

USTRUCT(BlueprintType)
struct FUnrealEngineVersion
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category="Version")
	int32 Major {0};

	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category="Version")
	int32 Minor {0};

	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category="Version")
	int32 Patch {0};

	FUnrealEngineVersion() {};
	FUnrealEngineVersion(int32 InMajor, int32 InMinor, int32 InPatch) : Major(InMajor), Minor(InMinor), Patch(InPatch) {}

	// Returns the current engine version.
	static FUnrealEngineVersion Current();

	int32 AsNumber() const;

	// Returns [0] if they are equal, [<0] is this < Other, and [>0] if this > Other.
	int32 Compare(const FUnrealEngineVersion& Other) const;

	// Converts the engine version to a string (Major.Minor.Revision).
	FString ToString() const;
};

UENUM(BlueprintType)
enum class EEngineVersionCompare : uint8
{
	EqualTo = 0,
	LessThan,
	LessThanOrEqual,
	GreaterThan,
	GreaterThanOrEqual,
	NotEqualTo,
};

///////////////////////////////////////////////////////////////////////////////////////////////////

UCLASS()
class CITYBUILDERRUNTIME_API UCityMiscUtils : public UBlueprintFunctionLibrary
{
    GENERATED_BODY()
public:

	UFUNCTION(BlueprintCallable, Category="CityBuilder|Util|Misc")
	static int32 ConvertToInternalObjectFlags(EObjectFlagsBP Flags);

	// Modifies the object's flags. Do this carefully! Use the "Make Bitmask" node with EObjectFlagsBP set as the enum
	UFUNCTION(BlueprintCallable, Category="CityBuilder|Util|Misc")
	static void ModifyObjectFlags(UObject* Object, int32 FlagsToSet, int32 FlagsToClear);

	UFUNCTION(BlueprintCallable, Category="CityBuilder|Util|Misc")
	static void DestroyObject(UObject* Object);

	// Loads the requested asset (synchronously blocking) and returns the value in OutObject.
	UFUNCTION(BlueprintCallable, Category = "CityBuilder|Util")
	static void LoadStaticMeshAsset(TSoftObjectPtr<class UStaticMesh> Asset, class UStaticMesh*& OutMesh);

	UFUNCTION(BlueprintPure, Category="CityBuilder|Util")
	static bool CheckUnrealEngineVersion(EEngineVersionCompare Operator, FUnrealEngineVersion CheckVersion);


};
