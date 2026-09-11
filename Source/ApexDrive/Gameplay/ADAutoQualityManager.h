// ADAutoQualityManager.h - Frame-time-driven quality governor (Gameplay glue).
// Location: Source/ApexDrive/Gameplay/ADAutoQualityManager.h
//
// Measures an EMA of frame time at 1 Hz and steps a 0..3 quality level that
// drives existing levers only: density population scale, traffic cap
// (density manager) and rain VFX (atmosphere manager). Never touches
// rendering settings (those are explicit player settings). No per-frame work.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ADAutoQualityManager.generated.h"

/**
 * AADAutoQualityManager - automatic headroom guard for the release slice.
 * Downgrades fast on sustained hitches, recovers slowly with headroom.
 */
UCLASS()
class AADAutoQualityManager : public AActor
{
	GENERATED_BODY()

public:
	AADAutoQualityManager();

	//~ AActor interface
	virtual void Tick(float DeltaSeconds) override;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ApexDrive|Quality")
	bool bAutoQualityEnabled = true;

	/** EMA seconds above which we step down (ms). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ApexDrive|Quality", meta = (ClampMin = "1.0"))
	float DowngradeFrameMs = 20.0f;

	/** EMA seconds below which we may step up (ms). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ApexDrive|Quality", meta = (ClampMin = "1.0"))
	float UpgradeFrameMs = 12.0f;

	/** Sustained seconds before a step (down and up share the budget). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ApexDrive|Quality", meta = (ClampMin = "1.0"))
	float StepSustainSeconds = 5.0f;

	/** Current level 0 (full) .. 3 (minimum). */
	UFUNCTION(BlueprintPure, Category = "ApexDrive|Quality")
	int32 GetQualityLevel() const { return QualityLevel; }

protected:
	virtual void BeginPlay() override;

private:
	/** Pushes the level into the density/atmosphere levers. */
	void ApplyLevel();

	int32 QualityLevel = 0;
	float FrameTimeEMA = 16.6f;
	float SustainTimer = 0.0f;
};
