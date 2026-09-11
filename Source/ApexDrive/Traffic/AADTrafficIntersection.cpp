// AADTrafficIntersection.cpp - Implementation of AADTrafficIntersection.
// Location: Source/ApexDrive/Traffic/AADTrafficIntersection.cpp
#include "Traffic/AADTrafficIntersection.h"

#include "Traffic/ADRoadNode.h"
#include "Traffic/ADTrafficManager.h" // config resolution; manager does not include this header (cpp-only cross-reference)
#include "Core/ADDeveloperSettings.h"
#include "ApexDrive.h" // LogADTraffic
#include "DrawDebugHelpers.h"
#include "Engine/World.h"
#include "Engine/Engine.h"

AADTrafficIntersection::AADTrafficIntersection()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = true;
}

void AADTrafficIntersection::BeginPlay()
{
	Super::BeginPlay();

	ResolveConfig();
	SetPhase(InitialPhase);
	if (InitialPhaseSeconds > 0.0f)
	{
		SecondsUntilNextChange = InitialPhaseSeconds;
	}

	UE_LOG(LogADTraffic, Log, TEXT("Intersection %s: phase %d, %.1f s until change (config %s)."),
		*GetName(), static_cast<int32>(CurrentPhase), SecondsUntilNextChange,
		ResolvedConfig ? TEXT("resolved") : TEXT("<none>"));
}

void AADTrafficIntersection::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	UpdatePhase(DeltaSeconds);

#if !UE_BUILD_SHIPPING
	if (bDebugDrawEnabled)
	{
		DrawIntersectionDebug();
	}
#endif
}

void AADTrafficIntersection::ResolveConfig()
{
	if (ConfigOverride)
	{
		ResolvedConfig = ConfigOverride;
		return;
	}

	const UWorld* World = GetWorld();
	const AADTrafficManager* Manager = AADTrafficManager::Get(World);
	ResolvedConfig = Manager ? Manager->GetTrafficConfig() : nullptr;

	if (!ResolvedConfig && !bWarnedNoConfig)
	{
		bWarnedNoConfig = true;
		UE_LOG(LogADTraffic, Warning, TEXT("Intersection %s: no traffic config (assign ConfigOverride or add an AADTrafficManager). Built-in phase defaults apply."),
			*GetName());
	}
}

float AADTrafficIntersection::GetGreenSeconds() const
{
	return (GreenOverrideSeconds > 0.0f)
		? GreenOverrideSeconds
		: (ResolvedConfig ? ResolvedConfig->GreenSeconds : 8.0f);
}

float AADTrafficIntersection::GetYellowSeconds() const
{
	return (YellowOverrideSeconds > 0.0f)
		? YellowOverrideSeconds
		: (ResolvedConfig ? ResolvedConfig->YellowSeconds : 2.0f);
}

float AADTrafficIntersection::GetRedSeconds() const
{
	return (RedOverrideSeconds > 0.0f)
		? RedOverrideSeconds
		: (ResolvedConfig ? ResolvedConfig->RedSeconds : 8.0f);
}

void AADTrafficIntersection::UpdatePhase(float DeltaSeconds)
{
	// Lights disabled globally: hold green and skip the timer entirely.
	if (ResolvedConfig && ResolvedConfig->bEnableTrafficLights == false)
	{
		if (CurrentPhase != EADTrafficLightState::Green)
		{
			CurrentPhase = EADTrafficLightState::Green;
			SecondsUntilNextChange = GetGreenSeconds();
			OnLightChanged.Broadcast(CurrentPhase, SecondsUntilNextChange);
		}
		return;
	}

	SecondsUntilNextChange -= DeltaSeconds;
	if (SecondsUntilNextChange > 0.0f)
	{
		return;
	}

	// Cycle: Red -> Green -> Yellow -> Red.
	switch (CurrentPhase)
	{
	case EADTrafficLightState::Red:
		SetPhase(EADTrafficLightState::Green);
		break;
	case EADTrafficLightState::Green:
		SetPhase(EADTrafficLightState::Yellow);
		break;
	case EADTrafficLightState::Yellow:
	case EADTrafficLightState::Red /* unreachable; silences -Wswitch defaults */:
	default:
		SetPhase(EADTrafficLightState::Red);
		break;
	}
}

void AADTrafficIntersection::SetPhase(EADTrafficLightState NewPhase)
{
	CurrentPhase = NewPhase;
	switch (NewPhase)
	{
	case EADTrafficLightState::Green:
		SecondsUntilNextChange = GetGreenSeconds();
		break;
	case EADTrafficLightState::Yellow:
		SecondsUntilNextChange = GetYellowSeconds();
		break;
	case EADTrafficLightState::Red:
	default:
		SecondsUntilNextChange = GetRedSeconds();
		break;
	}
	OnLightChanged.Broadcast(CurrentPhase, SecondsUntilNextChange);
}

EADTrafficLightState AADTrafficIntersection::GetStateForNode(const AADRoadNode* Node) const
{
	// No node / not controlled here / lights disabled: unconstrained (green).
	if (!Node || !ControlledNodes.Contains(Node))
	{
		return EADTrafficLightState::Green;
	}
	if (ResolvedConfig && ResolvedConfig->bEnableTrafficLights == false)
	{
		return EADTrafficLightState::Green;
	}
	return CurrentPhase;
}

AADTrafficIntersection* AADTrafficIntersection::GetIntersectionForNode(const UWorld* World, const AADRoadNode* Node)
{
	if (!World || !Node)
	{
		return nullptr;
	}
	// Junctions are few (one actor per signal group); a linear scan is fine
	// and avoids the manager keeping a registry for this.
	for (TObjectIterator<AADTrafficIntersection> It; It; ++It)
	{
		AADTrafficIntersection* Intersection = *It;
		if (Intersection->GetWorld() == World && Intersection->ControlledNodes.Contains(Node))
		{
			return Intersection;
		}
	}
	return nullptr;
}

#if !UE_BUILD_SHIPPING
bool AADTrafficIntersection::bDebugDrawEnabled = false;

void AADTrafficIntersection::SetDebugDrawEnabled(bool bEnabled)
{
	bDebugDrawEnabled = bEnabled;
}

void AADTrafficIntersection::DrawIntersectionDebug() const
{
	const UADDeveloperSettings* Settings = GetDefault<UADDeveloperSettings>();
	if (!Settings || !Settings->bShowDebugOverlays)
	{
		return;
	}

	const UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	const FColor PhaseColor = (CurrentPhase == EADTrafficLightState::Green) ? FColor::Green
		: (CurrentPhase == EADTrafficLightState::Yellow) ? FColor::Yellow
		: FColor::Red;

	for (const TObjectPtr<AADRoadNode>& Node : ControlledNodes)
	{
		if (!Node)
		{
			continue;
		}
		const FVector Position = Node->GetNodePosition() + FVector(0.0f, 0.0f, 150.0f);
		DrawDebugSphere(World, Position, 60.0f, 10, PhaseColor, false, -1.0f, SDPG_World);
		DrawDebugString(World, Position + FVector(0.0f, 0.0f, 120.0f),
			FString::Printf(TEXT("%s\n%.1fs"), *GetName(), SecondsUntilNextChange),
			nullptr, PhaseColor, 0.0f, true);
	}
}
#endif
