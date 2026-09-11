// ADAtmosphereTrafficBridge.h - Density policy into traffic (Gameplay glue).
// Location: Source/ApexDrive/Gameplay/ADAtmosphereTrafficBridge.h
//
// Applies the density manager's traffic level to the traffic manager's
// Density property (public, no traffic changes needed). Change-driven only:
// writes happen on level flips, never per tick. No Tick.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ADAtmosphereTrafficBridge.generated.h"

/**
 * AADAtmosphereTrafficBridge - policy int (0/1/2) to EADTrafficDensity.
 */
UCLASS()
class AADAtmosphereTrafficBridge : public AActor
{
	GENERATED_BODY()

public:
	AADAtmosphereTrafficBridge();

	//~ AActor interface
	virtual void Tick(float DeltaSeconds) override;

protected:
	virtual void BeginPlay() override;

private:
	int32 LastAppliedLevel = -1;
};
