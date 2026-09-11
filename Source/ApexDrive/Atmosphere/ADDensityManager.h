// ADDensityManager.h - Centralized atmosphere density policy.
// Location: Source/ApexDrive/Atmosphere/ADDensityManager.h
//
// Computes one policy (pedestrian target, traffic level) from time + weather
// every 2 s and pushes the pedestrian target directly. Traffic changes go
// through Gameplay glue (the bridge maps the level int to the traffic enum),
// so this file never includes Traffic/ headers. No per-frame work.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Atmosphere/ADAtmosphereTypes.h"
#include "ADDensityManager.generated.h"

class AADAtmosphereManager;
class AADPedestrianManager;
class UADAtmosphereConfigDataAsset;

/**
 * AADDensityManager - time/weather-driven population policy.
 */
UCLASS()
class AADDensityManager : public AActor
{
	GENERATED_BODY()

public:
	AADDensityManager();

	//~ AActor interface
	virtual void Tick(float DeltaSeconds) override;

	/** Finds the level's manager (single instance expected). */
	static AADDensityManager* Get(const UWorld* World);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ApexDrive|Atmosphere")
	TObjectPtr<UADAtmosphereConfigDataAsset> AtmosphereConfig = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ApexDrive|Atmosphere")
	bool bDensityEnabled = true;

	/** Latest computed policy (bridge + debug read this). */
	UFUNCTION(BlueprintPure, Category = "ApexDrive|Atmosphere")
	FADDensityPolicy GetPolicy() const { return Policy; }

	/** Step 12 quality lever: scales the pedestrian target (1.0 = full). */
	UFUNCTION(BlueprintCallable, Category = "ApexDrive|Atmosphere")
	void SetPopulationScale(float NewScale) { PopulationScale = FMath::Clamp(NewScale, 0.0f, 1.0f); }

	/** Step 12 quality lever: caps the traffic level (0..2, default 2 = uncapped). */
	UFUNCTION(BlueprintCallable, Category = "ApexDrive|Atmosphere")
	void SetTrafficCap(int32 NewCap) { TrafficCapLevel = FMath::Clamp(NewCap, 0, 2); }

protected:
	virtual void BeginPlay() override;

private:
	/** Recomputes the policy from the atmosphere manager's telemetry. */
	void UpdatePolicy();

	/** Pure policy math (automation-tested, no world needed). */
	static FADDensityPolicy ComputePolicy(int32 BaseCount, int32 MaxCount, bool bIsNight,
		EADWeatherType Weather, float RainIntensity, int32 NightTraffic, int32 StormTraffic,
		int32 DefaultTraffic, float NightFactor, float StormFactor);

	FADDensityPolicy Policy;

	/** Quality multipliers (auto-quality manager; defaults = full quality). */
	float PopulationScale = 1.0f;
	int32 TrafficCapLevel = 2;

	TWeakObjectPtr<AADAtmosphereManager> AtmosphereManager = nullptr;
	TWeakObjectPtr<AADPedestrianManager> PedestrianManager = nullptr;
};
