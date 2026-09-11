// ADExternalAgentRegistry.h - Core-owned perception-registry contract.
// Location: Source/ApexDrive/Core/ADExternalAgentRegistry.h
//
// Generic traffic-perception extension: any system (police, events, future
// breakdowns) can register actors that traffic AI should SEE without giving
// those systems control over traffic or traffic knowledge of those systems.
// Perception only: registration never moves, spawns or despawns anything.
#pragma once

#include "CoreMinimal.h"
#include "UObject/Interface.h"
#include "ADExternalAgentRegistry.generated.h"

UINTERFACE(MinimalAPI, meta = (CannotImplementInterfaceInBlueprint))
class UADExternalAgentRegistry : public UInterface
{
	GENERATED_BODY()
};

class IADExternalAgentRegistry
{
	GENERATED_BODY()

public:
	/** Adds an actor to traffic perception (idempotent, weak reference). */
	virtual void RegisterExternalAgent(AActor* Agent) = 0;

	/** Removes a previously registered actor (missing entries ignored). */
	virtual void UnregisterExternalAgent(AActor* Agent) = 0;
};
