// ADWantedSystem.h - Centralized heat/wanted state machine.
// Location: Source/ApexDrive/Police/ADWantedSystem.h
//
// Owns heat (0..100), the data-driven level table, and the state machine:
// Clear <-> Suspicious <-> Wanted <-> Search -> CoolingDown -> Clear.
// Pure logic + delegates: no pawns, no vehicles, no world queries. The police
// manager feeds it incidents/visibility and reads level/pursuer budgets.
#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "Police/ADPoliceTypes.h"
#include "ADWantedSystem.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FADWantedChanged,
	EADWantedState, NewState, int32, WantedLevel);

/**
 * UADWantedSystem - heat-driven wanted state, fully data-driven levels.
 * World-free (Update takes deltas + visibility); automation-testable.
 */
UCLASS()
class UADWantedSystem : public UObject
{
	GENERATED_BODY()

public:
	/** Loads the level table + thresholds (copies; asset never written). */
	void Initialize(const TArray<FADWantedLevelDef>& InLevels, float InSuspicionThreshold, float InClearCooldownSeconds);

	/** One-shot incident heat (ignored when not player-involved). */
	void ReportIncident(const FADIncidentReport& Report);

	/** Continuous heat (visual contact); clamps to the 0..100 scale. */
	void AddHeat(float Amount);

	/** Direct set (mission bridge / debug); still routes through state eval. */
	void ForceHeat(float NewHeat);

	/**
	 * Advances search timers + cooldown + decay.
	 * @param bTargetVisible - any unit currently sees the player.
	 */
	void Update(float DeltaSeconds, bool bTargetVisible);

	/** Clears everything (arrest cleared / debug reset / level reload). */
	void ResetWanted();

	EADWantedState GetWantedState() const { return WantedState; }

	/** 0 = no level (Clear/Suspicious/CoolingDown without heat). */
	int32 GetWantedLevel() const { return WantedLevel; }

	float GetHeat() const { return Heat; }

	/** Pursuer budget of the current level (0 when not Wanted/Search). */
	int32 GetMaxPursuers() const;

	/** Search seconds of the current level (0 when no level). */
	float GetSearchDuration() const;

	UPROPERTY(BlueprintAssignable, Category = "ApexDrive|Police")
	FADWantedChanged OnWantedChanged;

private:
	/** Recomputes level + state from heat/visibility; broadcasts on change. */
	void EvaluateState(bool bTargetVisible);

	const FADWantedLevelDef* FindLevelDef(int32 Level) const;

	TArray<FADWantedLevelDef> Levels;
	float SuspicionThreshold = 10.0f;
	float ClearCooldownSeconds = 8.0f;

	float Heat = 0.0f;
	EADWantedState WantedState = EADWantedState::Clear;
	int32 WantedLevel = 0;
	float SearchElapsedSeconds = 0.0f;
	float CooldownElapsedSeconds = 0.0f;
};
