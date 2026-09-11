// ADPedestrian.h - One lightweight ambient pedestrian.
// Location: Source/ApexDrive/Atmosphere/ADPedestrian.h
//
// Blockout walker: follows assigned legs at WalkSpeedCMs, idles between
// routes, faces movement. No physics bodies, no per-frame tick (0.2 s),
// no traffic/vehicle knowledge. Managed (spawned/retired) by
// AADPedestrianManager only.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Atmosphere/ADAtmosphereTypes.h"
#include "ADPedestrian.generated.h"

/**
 * AADPedestrian - ambient foot traffic. Sidewalk-accurate paths are future
 * work; current routes are lane-snapped waypoints (crossing legs cross the
 * road corridor, which is why Crossing reads correctly in telemetry).
 */
UCLASS()
class AADPedestrian : public AActor
{
	GENERATED_BODY()

public:
	AADPedestrian();

	//~ AActor interface
	virtual void Tick(float DeltaSeconds) override;

	/** Starts a route (first leg may be flagged as a street crossing). */
	void WalkRoute(const TArray<FVector>& Legs, bool bCrossFirst);

	/** Walk speed for this type (set by the manager at spawn). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ApexDrive|Atmosphere")
	float WalkSpeedCMs = 140.0f;

	UFUNCTION(BlueprintPure, Category = "ApexDrive|Atmosphere")
	EADPedestrianState GetPedestrianState() const { return PedState; }

	/** True while idling with no route (manager may retire or reroute). */
	UFUNCTION(BlueprintPure, Category = "ApexDrive|Atmosphere")
	bool IsIdle() const { return PedState == EADPedestrianState::Idle; }

protected:
	virtual void BeginPlay() override;

private:
	/** Advances along the current leg; returns true when the route finished. */
	bool AdvanceRoute(float DeltaSeconds);

	EADPedestrianState PedState = EADPedestrianState::Idle;
	TArray<FVector> RouteLegs;
	int32 CurrentLeg = 0;
	bool bCrossFirstLeg = false;
	float IdleTimeLeft = 0.0f;
};
