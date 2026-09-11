// AADTrafficIntersection.h - Traffic-light group for one junction.
// Location: Source/ApexDrive/Traffic/AADTrafficIntersection.h
//
// One actor = one signal group: it drives the shared phase (red/yellow/green)
// for all nodes in ControlledNodes (a wide junction lists several nodes; they
// count as ONE logical intersection). Timing defaults come from the traffic
// config data asset; per-intersection overrides are optional.
//
// Independent of vehicles by design (Step 6 §14): it never reads traffic
// state. Controllers query GetStateForNode + GetSecondsUntilNextChange and
// plan their own braking. Red -> Green -> Yellow -> Red cycle.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ADTrafficTypes.h"
#include "AADTrafficIntersection.generated.h"

class AADRoadNode;
class UADTrafficConfigDataAsset;

UCLASS()
class AADTrafficIntersection : public AActor
{
	GENERATED_BODY()

public:
	AADTrafficIntersection();

	//~ AActor interface
	virtual void Tick(float DeltaSeconds) override;

	//~ Configuration (level-authored) -------------------------------------------
	/** Nodes whose approaches this group controls (all share one phase). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ApexDrive|Traffic|Intersection")
	TArray<TObjectPtr<AADRoadNode>> ControlledNodes;

	/** Optional config override; falls back to the traffic manager's config. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ApexDrive|Traffic|Intersection")
	TObjectPtr<UADTrafficConfigDataAsset> ConfigOverride = nullptr;

	/** Phase to start in (level designers stagger groups with this). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ApexDrive|Traffic|Intersection")
	EADTrafficLightState InitialPhase = EADTrafficLightState::Red;

	/** Seconds to hold the initial phase (0 = use the phase default). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ApexDrive|Traffic|Intersection", meta = (ClampMin = "0.0"))
	float InitialPhaseSeconds = 0.0f;

	/** Per-junction green override in seconds (0 = config default). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ApexDrive|Traffic|Intersection", meta = (ClampMin = "0.0"))
	float GreenOverrideSeconds = 0.0f;

	/** Per-junction yellow override in seconds (0 = config default). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ApexDrive|Traffic|Intersection", meta = (ClampMin = "0.0"))
	float YellowOverrideSeconds = 0.0f;

	/** Per-junction red override in seconds (0 = config default). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ApexDrive|Traffic|Intersection", meta = (ClampMin = "0.0"))
	float RedOverrideSeconds = 0.0f;

	//~ Runtime state (read by controllers / debug) --------------------------------
	/** Current group phase. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "ApexDrive|Traffic|Intersection")
	EADTrafficLightState CurrentPhase = EADTrafficLightState::Red;

	/** Seconds until the next phase switch (for approach speed planning). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "ApexDrive|Traffic|Intersection")
	float SecondsUntilNextChange = 0.0f;

	//~ Queries ---------------------------------------------------------------------
	/** Phase applying to approaches of Node (Green when lights are disabled). */
	EADTrafficLightState GetStateForNode(const AADRoadNode* Node) const;

	/** Seconds until the phase changes (drivers plan stops with this). */
	float GetSecondsUntilNextChange() const { return SecondsUntilNextChange; }

	/** Config this intersection resolves to (override -> manager -> null). */
	const UADTrafficConfigDataAsset* GetResolvedConfig() const { return ResolvedConfig; }

	/** Fired on every phase switch (debug widgets later). */
	UPROPERTY(BlueprintAssignable, Category = "ApexDrive|Traffic|Intersection")
	FADTrafficLightChanged OnLightChanged;

	/** Finds the intersection controlling Node (level scan; junctions are few). */
	static AADTrafficIntersection* GetIntersectionForNode(const UWorld* World, const AADRoadNode* Node);

	/** Global debug-draw gate (set by the manager; default off). */
	static void SetDebugDrawEnabled(bool bEnabled);

protected:
	virtual void BeginPlay() override;

private:
	/** Resolves ConfigOverride -> manager config; warns once when neither exists. */
	void ResolveConfig();

	/** Advances the phase machine (Red -> Green -> Yellow -> Red). */
	void UpdatePhase(float DeltaSeconds);

	/** Switches phase and restarts the timer from config/overrides. */
	void SetPhase(EADTrafficLightState NewPhase);

	/** Phase durations from overrides with config fallback. */
	float GetGreenSeconds() const;
	float GetYellowSeconds() const;
	float GetRedSeconds() const;

#if !UE_BUILD_SHIPPING
	/** Development-only: controlled nodes + current phase visualization. */
	void DrawIntersectionDebug() const;

	/** Global gate shared by all intersections (mirrors the manager view flag). */
	static bool bDebugDrawEnabled;
#endif

	UPROPERTY()
	TObjectPtr<const UADTrafficConfigDataAsset> ResolvedConfig = nullptr;

	bool bWarnedNoConfig = false;
};
