// ADPoliceTypes.h - Shared police & dynamic-event value types.
// Location: Source/ApexDrive/Police/ADPoliceTypes.h
//
// Pure data + tiny pure helpers; no engine calls. CoreMinimal only: never
// includes Vehicles/, Traffic/, Missions/ or UI/ headers.
#pragma once

#include "CoreMinimal.h"
#include "ADPoliceTypes.generated.h"

/** State machine of one police unit (owned by its controller component). */
UENUM(BlueprintType)
enum class EADPoliceState : uint8
{
	Inactive,
	Patrol,
	Investigate,
	Pursuit,
	Search,
	Returning
};

/** Central wanted state (owned by UADWantedSystem). */
UENUM(BlueprintType)
enum class EADWantedState : uint8
{
	Clear,
	Suspicious,
	Wanted,
	Search,
	CoolingDown
};

/** Extensible detection/incident sources. Future systems add values + report. */
UENUM(BlueprintType)
enum class EADIncidentType : uint8
{
	VisualContact,
	DangerousDriving,
	Collision,
	MissionIncident,
	Custom
};

/** Reusable dynamic-event kinds (data selects behavior, no per-type classes). */
UENUM(BlueprintType)
enum class EADDynamicEventType : uint8
{
	Roadblock,
	Accident,
	EmergencyResponse
};

/** Lifecycle of one dynamic-event instance. */
UENUM(BlueprintType)
enum class EADDynamicEventState : uint8
{
	Inactive,
	Active,
	Completed,
	Failed
};

/** One incident pushed into the police system (never a raw object reference). */
USTRUCT(BlueprintType)
struct FADIncidentReport
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ApexDrive|Police")
	EADIncidentType Type = EADIncidentType::Custom;

	/** Heat added (0..100 scale). VisualContact is continuous instead. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ApexDrive|Police", meta = (ClampMin = "0.0"))
	float HeatAmount = 10.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ApexDrive|Police")
	FVector Location = FVector::ZeroVector;

	/** True when the player caused it (AI-on-AI incidents stay local). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ApexDrive|Police")
	bool bPlayerInvolved = true;
};

/** One data-driven wanted level: heat gate + police response + cooldown. */
USTRUCT(BlueprintType)
struct FADWantedLevelDef
{
	GENERATED_BODY()

	/** 1-based level. Array order must ascend; validated. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ApexDrive|Police", meta = (ClampMin = "1"))
	int32 Level = 1;

	/** Heat (0..100) at or above which this level is active. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ApexDrive|Police", meta = (ClampMin = "0.0", ClampMax = "100.0"))
	float HeatRequired = 25.0f;

	/** Pursuers assigned at this level. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ApexDrive|Police", meta = (ClampMin = "1"))
	int32 MaxPursuers = 1;

	/** Seconds of lost-sight before CoolingDown at this level. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ApexDrive|Police", meta = (ClampMin = "1.0"))
	float SearchDurationSeconds = 20.0f;

	/** Heat drained per second while CoolingDown at this level. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ApexDrive|Police", meta = (ClampMin = "0.1"))
	float HeatDecayPerSecond = 2.0f;
};

/** One data-driven dynamic-event entry (consumed by ADEventManager). */
USTRUCT(BlueprintType)
struct FADEventDef
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ApexDrive|Police")
	FName EventID = NAME_None;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ApexDrive|Police")
	EADDynamicEventType Type = EADDynamicEventType::Roadblock;

	/** Effect radius in cm (debug draw + future traffic slow zone). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ApexDrive|Police", meta = (ClampMin = "0.0"))
	float RadiusCM = 1200.0f;

	/** Lifetime in seconds before auto-completion (<= 0 = until cleaned). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ApexDrive|Police", meta = (ClampMin = "0.0"))
	float DurationSeconds = 120.0f;

	/** Spawn physical blocker vehicles traffic must react to. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ApexDrive|Police")
	bool bBlocksRoad = true;

	/** Blockers placed across the road (ignored when not blocking). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ApexDrive|Police", meta = (ClampMin = "0", ClampMax = "4"))
	int32 BlockerCount = 2;
};

/** UI/debug-facing police snapshot (no logic, no refs). */
USTRUCT(BlueprintType)
struct FADPoliceTelemetry
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "ApexDrive|Police")
	EADWantedState WantedState = EADWantedState::Clear;

	/** 0 = no wanted level. */
	UPROPERTY(BlueprintReadOnly, Category = "ApexDrive|Police")
	int32 WantedLevel = 0;

	UPROPERTY(BlueprintReadOnly, Category = "ApexDrive|Police")
	float Heat = 0.0f;

	UPROPERTY(BlueprintReadOnly, Category = "ApexDrive|Police")
	int32 ActivePolice = 0;

	UPROPERTY(BlueprintReadOnly, Category = "ApexDrive|Police")
	int32 ActivePursuers = 0;

	UPROPERTY(BlueprintReadOnly, Category = "ApexDrive|Police")
	int32 ActiveEvents = 0;
};

/** UI/debug-facing snapshot of one dynamic event. */
USTRUCT(BlueprintType)
struct FADEventTelemetry
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "ApexDrive|Police")
	FName EventID = NAME_None;

	UPROPERTY(BlueprintReadOnly, Category = "ApexDrive|Police")
	EADDynamicEventType Type = EADDynamicEventType::Roadblock;

	UPROPERTY(BlueprintReadOnly, Category = "ApexDrive|Police")
	EADDynamicEventState State = EADDynamicEventState::Inactive;

	UPROPERTY(BlueprintReadOnly, Category = "ApexDrive|Police")
	float ElapsedSeconds = 0.0f;

	UPROPERTY(BlueprintReadOnly, Category = "ApexDrive|Police")
	float RemainingSeconds = -1.0f;
};

/** Controlled police-unit transitions (illegal moves rejected with a log). */
inline bool ADPoliceCanTransition(EADPoliceState From, EADPoliceState To)
{
	switch (From)
	{
	case EADPoliceState::Inactive:
		return To == EADPoliceState::Patrol;
	case EADPoliceState::Patrol:
		return To == EADPoliceState::Investigate || To == EADPoliceState::Pursuit || To == EADPoliceState::Inactive;
	case EADPoliceState::Investigate:
		return To == EADPoliceState::Pursuit || To == EADPoliceState::Search || To == EADPoliceState::Returning || To == EADPoliceState::Inactive;
	case EADPoliceState::Pursuit:
		return To == EADPoliceState::Search || To == EADPoliceState::Returning || To == EADPoliceState::Inactive;
	case EADPoliceState::Search:
		return To == EADPoliceState::Pursuit || To == EADPoliceState::Returning || To == EADPoliceState::Inactive;
	case EADPoliceState::Returning:
		return To == EADPoliceState::Patrol || To == EADPoliceState::Investigate || To == EADPoliceState::Pursuit || To == EADPoliceState::Inactive;
	default:
		return false;
	}
}
