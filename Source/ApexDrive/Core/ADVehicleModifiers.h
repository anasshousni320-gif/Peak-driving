// ADVehicleModifiers.h - Core-owned stat-modifier contract.
// Location: Source/ApexDrive/Core/ADVehicleModifiers.h
//
// Upgrade/customization SYSTEMS live in Progression/ and never touch vehicle
// code. They compute an FADVehicleStatModifiers value (pure data) and hand it
// to any pawn through IADStatModifiable. AADVehicle implements the interface
// by scaling its existing input-shaping pipeline; it knows nothing about
// upgrades, shops, prices or ownership. All multipliers are 1.0 = stock.
#pragma once

#include "CoreMinimal.h"
#include "UObject/Interface.h"
#include "ADVehicleModifiers.generated.h"

/** Multiplicative stat adjustments applied to the stock data-asset behavior. */
USTRUCT(BlueprintType)
struct FADVehicleStatModifiers
{
	GENERATED_BODY()

	/** Engine/acceleration: scales commanded throttle. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ApexDrive|Modifiers", meta = (ClampMin = "0.1", ClampMax = "3.0"))
	float EngineMult = 1.0f;

	/** Brakes: scales commanded brake. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ApexDrive|Modifiers", meta = (ClampMin = "0.1", ClampMax = "3.0"))
	float BrakeMult = 1.0f;

	/** Steering: scales availability + response/return rates. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ApexDrive|Modifiers", meta = (ClampMin = "0.1", ClampMax = "3.0"))
	float SteeringMult = 1.0f;

	/** Top speed: scales the MaxSpeedKMH limiter. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ApexDrive|Modifiers", meta = (ClampMin = "0.1", ClampMax = "3.0"))
	float TopSpeedMult = 1.0f;

	/** Grip: scales assist effectiveness (traction/ABS/stability strengths). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ApexDrive|Modifiers", meta = (ClampMin = "0.1", ClampMax = "3.0"))
	float GripMult = 1.0f;

	/** True when every multiplier is (nearly) stock. */
	bool IsStock() const
	{
		return FMath::IsNearlyEqual(EngineMult, 1.0f)
			&& FMath::IsNearlyEqual(BrakeMult, 1.0f)
			&& FMath::IsNearlyEqual(SteeringMult, 1.0f)
			&& FMath::IsNearlyEqual(TopSpeedMult, 1.0f)
			&& FMath::IsNearlyEqual(GripMult, 1.0f);
	}

	/** Combines two sets (upgrade stacking is multiplicative). */
	void CombineWith(const FADVehicleStatModifiers& Other)
	{
		EngineMult *= Other.EngineMult;
		BrakeMult *= Other.BrakeMult;
		SteeringMult *= Other.SteeringMult;
		TopSpeedMult *= Other.TopSpeedMult;
		GripMult *= Other.GripMult;
	}
};

UINTERFACE(MinimalAPI, meta = (CannotImplementInterfaceInBlueprint))
class UADStatModifiable : public UInterface
{
	GENERATED_BODY()
};

class IADStatModifiable
{
	GENERATED_BODY()

public:
	/** Applies a combined modifier set (replaces any previous set). */
	virtual void ApplyStatModifiers(const FADVehicleStatModifiers& Modifiers) = 0;

	/** Restores stock behavior. */
	virtual void ClearStatModifiers() = 0;
};
