
#pragma once
#include "CoreMinimal.h"
#include "StreetMapTypes.generated.h"

/** Types of ways */
UENUM(BlueprintType)
enum class EOSMWayType: uint8
{
	///
	/// ROADS
	///
		
	/** A restricted access major divided highway, normally with 2 or more running lanes plus emergency hard shoulder. Equivalent to the Freeway, Autobahn, etc. */
	Motorway,

	/** The link roads (sliproads/ramps) leading to/from a motorway from/to a motorway or lower class highway. Normally with the same motorway restrictions. */
	Motorway_Link,

	/** The most important roads in a country's system that aren't motorways. (Need not necessarily be a divided highway.) */
	Trunk,

	/** The link roads (sliproads/ramps) leading to/from a trunk road from/to a trunk road or lower class highway. */
	Trunk_Link,

	/** The next most important roads in a country's system. (Often link larger towns.) */
	Primary,

	/** The link roads (sliproads/ramps) leading to/from a primary road from/to a primary road or lower class highway. */
	Primary_Link,

	/** The next most important roads in a country's system. (Often link smaller towns and villages.) */
	Secondary,

	/** The link roads (sliproads/ramps) leading to/from a secondary road from/to a secondary road or lower class highway. */
	Secondary_Link,

	/** The next most important roads in a country's system. */
	Tertiary,

	/** The link roads (sliproads/ramps) leading to/from a tertiary road from/to a tertiary road or lower class highway. */
	Tertiary_Link,

	/** Roads which are primarily lined with and serve as an access to housing. */
	Residential,

	/** For access roads to, or within an industrial estate, camp site, business park, car park etc. */
	Service,

	/** The least most important through roads in a country's system, i.e. minor roads of a lower classification than tertiary, but which serve a purpose other than access to properties. */
	Unclassified,


	///
	/// NON-ROADS
	///
		
	/** Residential streets where pedestrians have legal priority over cars, speeds are kept very low and where children are allowed to play on the street. */
	Living_Street,

	/** For roads used mainly/exclusively for pedestrians in shopping and some residential areas which may allow access by motorised vehicles only for very limited periods of the day. */
	Pedestrian,

	/** Roads for agricultural or forestry uses etc, often rough with unpaved/unsealed surfaces, that can be used only by off-road vehicles (4WD, tractors, ATVs, etc.) */
	Track,

	/** A busway where the vehicle guided by the way (though not a railway) and is not suitable for other traffic. */
	Bus_Guideway,

	/** A course or track for (motor) racing */
	Raceway,

	/** A road where the mapper is unable to ascertain the classification from the information available. */
	Road,


	///
	/// PATHS
	///
		
	/** For designated footpaths; i.e., mainly/exclusively for pedestrians. This includes walking tracks and gravel paths. */
	Footway,

	/** For designated cycleways. */
	Cycleway,

	/** Paths normally used by horses */
	Bridleway,

	/** For flights of steps (stairs) on footways. */
	Steps,

	/** A non-specific path. */
	Path,


	///
	/// LIFECYCLE
	///
		
	/** For planned roads, use with proposed=* and also proposed=* with a value of the proposed highway value. */
	Proposed,

	/** For roads under construction. */
	Construction,


	///
	/// BUILDINGS
	///

	/** Default type of building.  A general catch-all. */
	Building,


	///
	/// UNSUPPORTED
	/// 
		
	/** Currently unrecognized type */
	Other,
};

/**	A single vertex on a street map mesh */
USTRUCT()
struct FStreetMapVertex
{

	GENERATED_USTRUCT_BODY()

	/** Location of the vertex in local space */
	UPROPERTY()
	FVector3f Position;

	/** Texture coordinate */
	UPROPERTY()
	FVector2f TextureCoordinate;

	/** Tangent vector X */
	UPROPERTY()
	FVector3f TangentX;

	/** Tangent vector Z (normal) */
	UPROPERTY()
	FVector3f TangentZ;

	/** Color */
	UPROPERTY()
	FColor Color;


	/** Default constructor */
	FStreetMapVertex() :
		Position(FVector3f::ZeroVector),
		TextureCoordinate(FVector2f::ZeroVector),
		TangentX(FVector3f::ZeroVector),
		TangentZ(FVector3f::ZeroVector),
		Color(FColor::White)	
	{
	}

	/** Construct with a supplied position and tangents for the vertex */
	FStreetMapVertex(const FVector InitLocation, const FVector2D InitTextureCoordinate, const FVector InitTangentX, const FVector InitTangentZ, const FColor InitColor)
		: Position(InitLocation),
		  TextureCoordinate(InitTextureCoordinate),
		  TangentX(InitTangentX),
		  TangentZ(InitTangentZ),
		  Color(InitColor)
	{
	}
};
