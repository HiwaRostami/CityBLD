// Copyright 2023 WorldBLD. All rights reserved. 

#pragma once

#include "CoreMinimal.h"

#include "SocketLightSettings.generated.h"

///////////////////////////////////////////////////////////////////////////////////////////////////

UENUM(BlueprintType)
enum class ESocketLightType : uint8
{
	PointLight = 0,
	SpotLight,
};

USTRUCT(BlueprintType)
struct FSocketLightSettingsData
{
	GENERATED_BODY()
public:
	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category="Data")
	bool bCastShadows {false};

	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category="Data")
	float Intensity {500.0f};

	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category="Data")
	FLinearColor Color {FLinearColor(1, 1, 1, 1)};

	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category="Data")
	float HeightOffset {0.0f};

	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category="Data")
	float AttentuationRadius {150.0f};

	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category="Data")
	float ConeAngle {0.0f};

	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category="Data")
	FRotator RotationOffset {FRotator::ZeroRotator};
};


USTRUCT(BlueprintType)
struct FSocketLightData
{
	GENERATED_BODY()
public:
	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category="Data")
	FName SocketName {NAME_None};

	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category="Data")
	ESocketLightType Type {ESocketLightType::PointLight};

	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category="Data")
	FSocketLightSettingsData Settings;
};

///////////////////////////////////////////////////////////////////////////////////////////////////
