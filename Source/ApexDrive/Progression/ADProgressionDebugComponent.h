// ADProgressionDebugComponent.h - Test-only progression debug display.
// Location: Source/ApexDrive/Progression/ADProgressionDebugComponent.h
//
// On-screen progression block at 4 Hz (XP/level/money/vehicles/upgrades/
// garages/unlocks via AADProgressionManager::GetDebugText). Dev-only,
// shipping compiled out, gated by bShowDebugOverlays + local switch.
#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "ADProgressionDebugComponent.generated.h"

class AADProgressionManager;

/**
 * UADProgressionDebugComponent - stopgap debug view until the Step 10 UI.
 */
UCLASS(ClassGroup = (ApexDrive), meta = (BlueprintSpawnableComponent))
class UADProgressionDebugComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UADProgressionDebugComponent();

	//~ UActorComponent interface
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ApexDrive|Progression|Debug")
	bool bEnableProgressionDebug = true;

protected:
	virtual void BeginPlay() override;

private:
	TWeakObjectPtr<AADProgressionManager> CachedManager = nullptr;
};
