// ADDeveloperSettings.h - Project-wide developer settings.
// Location: Source/ApexDrive/Core/ADDeveloperSettings.h
#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "ADDeveloperSettings.generated.h"

/**
 * UADDeveloperSettings
 *
 * Coarse, project-level switches editable without a build:
 * Edit > Project Settings > Game > ApexDrive.
 * Values persist to Config/DefaultGame.ini under
 * [/Script/ApexDrive.ADDeveloperSettings].
 *
 * Rules:
 * - Only global switches live here (debug toggles, feature flags).
 * - Per-system tunables (handling curves, spawn tables, ...) belong in
 *   UPrimaryDataAsset subclasses under Content/Core/Data, NOT here.
 */
UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "ApexDrive"))
class UADDeveloperSettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	/** Master switch for debug overlays. Systems check this before drawing debug output. */
	UPROPERTY(EditAnywhere, Config, Category = "Debug")
	bool bShowDebugOverlays = false;

	/** Accessibility: global camera shake/tilt kill switch (Step 4 presentation systems). */
	UPROPERTY(EditAnywhere, Config, Category = "Accessibility")
	bool bEnableCameraMotionEffects = true;

	/** Accessibility: global controller vibration kill switch. */
	UPROPERTY(EditAnywhere, Config, Category = "Accessibility")
	bool bEnableControllerVibration = true;
};
