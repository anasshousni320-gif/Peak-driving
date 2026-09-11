// ADDistrictBounds.h - Named district volume for boundaries + world debug.
// Location: Source/ApexDrive/World/ADDistrictBounds.h
//
// World-layer helper (ProjectArchitecture 2): marks a rectangular district
// area for boundary visualization, containment queries and future
// streaming/traffic logic. Pure geometry: it never drives gameplay on its own.
// Place one per district area (garage, commercial strip, industrial block...).
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ADDistrictBounds.generated.h"

class UBoxComponent;
class UWorld;

UCLASS()
class ADDistrictBounds : public AActor
{
	GENERATED_BODY()

public:
	ADDistrictBounds();

	//~ AActor interface
	virtual void Tick(float DeltaSeconds) override;

protected:
	virtual void BeginPlay() override;

public:
	//~ Configuration -----------------------------------------------------------
	/** Human-readable district label (debug draw + future streaming logic). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ApexDrive|District")
	FName DistrictName = NAME_None;

	/** Draw the volume boundary + label (also gated by UADDeveloperSettings::bShowDebugOverlays). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ApexDrive|District|Debug")
	bool bDrawDebug = true;

	//~ Queries -------------------------------------------------------------------
	/** True when WorldPoint is inside this volume (XY/Z within the box). */
	UFUNCTION(BlueprintPure, Category = "ApexDrive|District")
	bool IsPointInside(const FVector& WorldPoint) const;

	/** Volume center in world space. */
	UFUNCTION(BlueprintPure, Category = "ApexDrive|District")
	FVector GetCenter() const;

	/** Full-box extent (half sizes) in world axes. */
	UFUNCTION(BlueprintPure, Category = "ApexDrive|District")
	FVector GetExtent() const;

	/** The district label. */
	UFUNCTION(BlueprintPure, Category = "ApexDrive|District")
	FName GetDistrictName() const;

	/** First district volume containing WorldPoint (null when outside all districts).
	 *  Lookup is level-iteration based; call sites should cache the result. */
	static ADDistrictBounds* FindDistrictAtPoint(UWorld* World, const FVector& WorldPoint);

private:
	/** The district volume (root; collision disabled - queries are geometric). */
	UPROPERTY(VisibleAnywhere, Category = "ApexDrive|District")
	TObjectPtr<UBoxComponent> BoundsBox = nullptr;
};
