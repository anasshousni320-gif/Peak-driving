// ADWantedSystem.cpp - Implementation of UADWantedSystem.
// Location: Source/ApexDrive/Police/ADWantedSystem.cpp
#include "Police/ADWantedSystem.h"

#include "ApexDrive.h" // LogApexDrive

void UADWantedSystem::Initialize(const TArray<FADWantedLevelDef>& InLevels, float InSuspicionThreshold, float InClearCooldownSeconds)
{
	Levels = InLevels;
	Levels.Sort([](const FADWantedLevelDef& A, const FADWantedLevelDef& B) { return A.HeatRequired < B.HeatRequired; });
	SuspicionThreshold = FMath::Max(InSuspicionThreshold, 0.0f);
	ClearCooldownSeconds = FMath::Max(InClearCooldownSeconds, 0.0f);
	ResetWanted();
}

void UADWantedSystem::ReportIncident(const FADIncidentReport& Report)
{
	if (!Report.bPlayerInvolved || Report.HeatAmount <= 0.0f)
	{
		return;
	}
	AddHeat(Report.HeatAmount);
	UE_LOG(LogApexDrive, Log, TEXT("Incident %d reported (+%.1f heat, total %.1f)."),
		static_cast<int32>(Report.Type), Report.HeatAmount, Heat);
}

void UADWantedSystem::AddHeat(float Amount)
{
	if (Amount <= 0.0f)
	{
		return;
	}
	Heat = FMath::Clamp(Heat + Amount, 0.0f, 100.0f);
	CooldownElapsedSeconds = 0.0f;
	EvaluateState(true);
}

void UADWantedSystem::ForceHeat(float NewHeat)
{
	Heat = FMath::Clamp(NewHeat, 0.0f, 100.0f);
	CooldownElapsedSeconds = 0.0f;
	SearchElapsedSeconds = 0.0f;
	EvaluateState(Heat > 0.0f);
}

void UADWantedSystem::Update(float DeltaSeconds, bool bTargetVisible)
{
	if (DeltaSeconds <= 0.0f)
	{
		return;
	}

	switch (WantedState)
	{
	case EADWantedState::Wanted:
		if (!bTargetVisible)
		{
			// Lost visual: the search clock runs on the CURRENT level's budget.
			SearchElapsedSeconds += DeltaSeconds;
			if (const FADWantedLevelDef* Def = FindLevelDef(WantedLevel))
			{
				if (SearchElapsedSeconds >= Def->SearchDurationSeconds)
				{
					WantedState = EADWantedState::CoolingDown;
					CooldownElapsedSeconds = 0.0f;
					OnWantedChanged.Broadcast(WantedState, WantedLevel);
				}
			}
			else
			{
				WantedState = EADWantedState::Search;
				OnWantedChanged.Broadcast(WantedState, WantedLevel);
			}
		}
		else
		{
			SearchElapsedSeconds = 0.0f;
		}
		break;

	case EADWantedState::Search:
		if (bTargetVisible)
		{
			EvaluateState(true);
		}
		else
		{
			SearchElapsedSeconds += DeltaSeconds;
			const float Budget = GetSearchDuration() > 0.0f ? GetSearchDuration() : 20.0f;
			if (SearchElapsedSeconds >= Budget)
			{
				WantedState = EADWantedState::CoolingDown;
				CooldownElapsedSeconds = 0.0f;
				OnWantedChanged.Broadcast(WantedState, WantedLevel);
			}
		}
		break;

	case EADWantedState::CoolingDown:
		if (bTargetVisible && Heat > 0.0f)
		{
			EvaluateState(true);
			break;
		}
		CooldownElapsedSeconds += DeltaSeconds;
		if (CooldownElapsedSeconds >= ClearCooldownSeconds)
		{
			const float Decay = FindLevelDef(WantedLevel) ? FindLevelDef(WantedLevel)->HeatDecayPerSecond : 2.0f;
			const float OldHeat = Heat;
			Heat = FMath::Max(Heat - Decay * DeltaSeconds, 0.0f);
			if (!FMath::IsNearlyEqual(OldHeat, Heat))
			{
				EvaluateState(false);
			}
			if (Heat <= 0.0f && WantedState == EADWantedState::CoolingDown)
			{
				WantedState = EADWantedState::Clear;
				WantedLevel = 0;
				OnWantedChanged.Broadcast(WantedState, WantedLevel);
			}
		}
		break;

	case EADWantedState::Suspicious:
		if (bTargetVisible)
		{
			EvaluateState(true);
		}
		else if (Heat <= 0.0f)
		{
			WantedState = EADWantedState::Clear;
			OnWantedChanged.Broadcast(WantedState, 0);
		}
		break;

	case EADWantedState::Clear:
	default:
		break;
	}
}

void UADWantedSystem::ResetWanted()
{
	Heat = 0.0f;
	WantedLevel = 0;
	SearchElapsedSeconds = 0.0f;
	CooldownElapsedSeconds = 0.0f;
	if (WantedState != EADWantedState::Clear)
	{
		WantedState = EADWantedState::Clear;
		OnWantedChanged.Broadcast(WantedState, 0);
	}
}

int32 UADWantedSystem::GetMaxPursuers() const
{
	if (WantedState != EADWantedState::Wanted && WantedState != EADWantedState::Search)
	{
		return 0;
	}
	if (const FADWantedLevelDef* Def = FindLevelDef(WantedLevel))
	{
		return Def->MaxPursuers;
	}
	return 0;
}

float UADWantedSystem::GetSearchDuration() const
{
	if (const FADWantedLevelDef* Def = FindLevelDef(WantedLevel))
	{
		return Def->SearchDurationSeconds;
	}
	return 0.0f;
}

void UADWantedSystem::EvaluateState(bool bTargetVisible)
{
	const EADWantedState OldState = WantedState;
	const int32 OldLevel = WantedLevel;

	int32 NewLevel = 0;
	for (const FADWantedLevelDef& Def : Levels)
	{
		if (Heat >= Def.HeatRequired)
		{
			NewLevel = Def.Level;
		}
	}
	WantedLevel = NewLevel;

	if (NewLevel > 0)
	{
		WantedState = bTargetVisible ? EADWantedState::Wanted : EADWantedState::Search;
		SearchElapsedSeconds = 0.0f;
	}
	else if (Heat > SuspicionThreshold)
	{
		WantedState = EADWantedState::Suspicious;
	}
	else if (Heat > 0.0f)
	{
		WantedState = EADWantedState::Suspicious;
	}
	else
	{
		WantedState = EADWantedState::Clear;
	}

	if (WantedState != OldState || WantedLevel != OldLevel)
	{
		UE_LOG(LogApexDrive, Log, TEXT("Wanted: %d/%d -> %d/%d (heat %.1f)."),
			static_cast<int32>(OldState), OldLevel,
			static_cast<int32>(WantedState), WantedLevel, Heat);
		OnWantedChanged.Broadcast(WantedState, WantedLevel);
	}
}

const FADWantedLevelDef* UADWantedSystem::FindLevelDef(int32 Level) const
{
	for (const FADWantedLevelDef& Def : Levels)
	{
		if (Def.Level == Level)
		{
			return &Def;
		}
	}
	return nullptr;
}
