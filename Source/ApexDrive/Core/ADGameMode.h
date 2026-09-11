// ADGameMode.h - Root game mode for all ApexDrive maps.
// Location: Source/ApexDrive/Core/ADGameMode.h
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "ADGameMode.generated.h"

/**
 * AADGameMode
 *
 * Minimal match rules: which controller players get and how the match starts.
 * AGameModeBase (not AGameMode) is used because we do not need
 * match-state/restart machinery; re-evaluate only if competitive modes need it.
 *
 * Registered as the project default in Config/DefaultEngine.ini.
 */
UCLASS()
class AADGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	AADGameMode();

protected:
	//~ AGameModeBase interface
	virtual void StartPlay() override;
};
