// Copyright 2023 WorldBLD. All rights reserved. 


#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"

#include "Vector2DI.generated.h"


USTRUCT(BlueprintType, Category = "Vector2DI")
struct FVector2DI
{
	GENERATED_BODY()
	
	UPROPERTY(BlueprintReadWrite, EditDefaultsOnly, Category = "Vector2DI")
	int X;

	UPROPERTY(BlueprintReadWrite, EditDefaultsOnly, Category = "Vector2DI")
	int Y;

	//---------------Constructors----------------------------------
	FVector2DI() : X(0), Y(0) {} // Default constructor with initialization

	FVector2DI(int inX, int inY) : X(inX), Y(inY) {}

	FVector2DI(double inX, double inY) : X(static_cast<int>(inX)), Y(static_cast<int>(inY)) {}

	FVector2DI(FVector2D inXY) : X(static_cast<int>(inXY.X)), Y(static_cast<int>(inXY.Y)) {}
	
	
	//---------------Custom----------------------------------
	
	// Hash function
	friend uint32 GetTypeHash(const FVector2DI& Vector2DI)
	{
		// This combines the X and Y hash values.
		return HashCombine(::GetTypeHash(Vector2DI.X), ::GetTypeHash(Vector2DI.Y));
	}

	
	FString ToString() const
	{
		return FString::Printf(TEXT("X: %d Y: %d"), X, Y);
	}
	
	
	//---------------operators----------------------------------

	operator FVector2D() const
	{
		return FVector2D(static_cast<float>(X), static_cast<float>(Y));
	}
	
	// Equality operator
	bool operator==(const FVector2DI& Other) const
	{
		return X == Other.X && Y == Other.Y;
	}

	// Inequality operator
	bool operator!=(const FVector2DI& Other) const
	{
		return !(*this == Other);
	}

	FVector2DI operator+(const FVector2DI& Other) const
    {
        return FVector2DI(X + Other.X, Y + Other.Y);
    }
    
    FVector2DI operator-(const FVector2DI& Other) const
    {
        return FVector2DI(X - Other.X, Y - Other.Y);
    }

	FVector2DI operator*(const FVector2DI& Other) const
	{
		return FVector2DI(X * Other.X, Y * Other.Y);
	}
	
    // Scalar multiplication
    FVector2DI operator*(int32 Scalar) const
    {
        return FVector2DI(X * Scalar, Y * Scalar);
    }
    
    // Scalar division
    FVector2DI operator/(int32 Scalar) const
    {
        if (Scalar != 0)
        {
            return FVector2DI(X / Scalar, Y / Scalar);
        }
        else
        {
            // Handle division by zero as you see fit
            // For now, return the original vector
            return *this;
        }
    }
};


/**
 * 
 */
UCLASS()
class CITYBUILDERRUNTIME_API UVector2DI_FL : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

	//--------------------------------------------------------
    // Addition
    UFUNCTION(BlueprintPure, meta=(DisplayName = "Vector2DI + Vector2DI", CompactNodeTitle = "+", Keywords = "add plus", CommutativeAssociativeBinaryOperator = "true"), Category="Math|Vector2DI")
    static FVector2DI AddVector2DI(const FVector2DI& A, const FVector2DI& B)
	{
		return A + B;
	}
    
	// Subtraction
	UFUNCTION(BlueprintPure, meta=(DisplayName = "Vector2DI - Vector2DI", CompactNodeTitle = "-", Keywords = "subtract minus", CommutativeAssociativeBinaryOperator = "true"), Category="Math|Vector2DI")
	static FVector2DI SubtractVector2DI(const FVector2DI& A, const FVector2DI& B)
	{
		return A - B;
	}

	UFUNCTION(BlueprintPure, meta=(DisplayName = "Vector2DI * Vector2DI", CompactNodeTitle = "*", Keywords = "multiply element-wise Hadamard", CommutativeAssociativeBinaryOperator = "true"), Category="Math|Vector2DI")
	static FVector2DI MultiplyVector2DIElementWise(const FVector2DI& A, const FVector2DI& B)
	{
		return FVector2DI(A.X * B.X, A.Y * B.Y);
	}
	
	// Multiplication by scalar
	UFUNCTION(BlueprintPure, meta=(DisplayName = "Vector2DI * int", CompactNodeTitle = "*", Keywords = "multiply times"), Category="Math|Vector2DI")
	static FVector2DI MultiplyVector2DI(const FVector2DI& A, int32 Scalar)
	{
		return A * Scalar;
	}
    
	// Division by scalar
	UFUNCTION(BlueprintPure, meta=(DisplayName = "Vector2DI / int", CompactNodeTitle = "/", Keywords = "divide division"), Category="Math|Vector2DI")
	static FVector2DI DivideVector2DI(const FVector2DI& A, int32 Scalar)
	{
		if (Scalar != 0)
		{
			return A / Scalar;
		}
		else
		{
			// Handle division by zero as you see fit
			// For now, return the original vector
			FVector2DI ZeroVector(0, 0);
			UE_LOG(LogTemp, Warning, TEXT("Division by zero in DivideVector2DI"));
			return ZeroVector;
		}
	}
	UFUNCTION(BlueprintPure, meta=(DisplayName = "ToString (Vector2DI)", CompactNodeTitle = "ToString", Keywords = "convert to string", BlueprintAutocast), Category="Utilities|String")
	static FString Conv_Vector2DIToString(const FVector2DI& Vector)
	{
		return Vector.ToString();
	}
};