// ADGameInstance.h - Per-process game singleton.
// Location: Source/ApexDrive/Core/ADGameInstance.h
#pragma once

#include "CoreMinimal.h"
#include "Engine/GameInstance.h"
#include "ADGameInstance.generated.h"

/**
 * UADGameInstance
 *
 * Created once per running game and survives every map change. Later this is
 * the home for process-wide services (save/load, session/flow, platform
 * hooks) exposed via GameInstance Subsystems - keep the class itself thin.
 *
 * Registered in Config/DefaultEngine.ini:
 * [/Script/EngineSettings.GameMapsSettings] GameInstanceClass=/Script/ApexDrive.ADGameInstance
 */
UCLASS()
class UADGameInstance : public UGameInstance
{
	GENERATED_BODY()

public:
	//~ UGameInstance interface
	virtual void Init() override;
	virtual void Shutdown() override;
};
