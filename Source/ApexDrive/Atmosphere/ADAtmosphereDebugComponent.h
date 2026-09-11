// ADAtmosphereDebugComponent.h - Test-only atmosphere debug display.
// Location: Source/ApexDrive/Atmosphere/ADAtmosphereDebugComponent.h
//
// On-screen block at 4 Hz: time, weather, transition, wetness, pedestrians,
// density policy, ambience, frame time. Dev-only, shipping compiled out,
// gated by bShowDebugOverlays + local switch.
#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "ADAtmosphereDebugComponent.generated.h"

class AADAtmosphereManager;
class AADDensityManager;

/**
 * UADAtmosphereDebugComponent - stopgap debug view until ambient UI exists.
 */
UCLASS(ClassGroup = (ApexDrive), meta = (BlueprintSpawnableComponent))
class UADAtmosphereDebugComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UADAtmosphereDebugComponent();

	//~ UActorComponent interface
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ApexDrive|Atmosphere|Debug")
	bool bEnableAtmosphereDebug = true;

protected:
	virtual void BeginPlay() override;

private:
	TWeakObjectPtr<AADAtmosphereManager> CachedAtmosphere = nullptr;
	TWeakObjectPtr<AADDensityManager> CachedDensity = nullptr;
};
