// ADGameUserSettings.h - Per-user persisted settings (GameUserSettings.ini).
// Location: Source/ApexDrive/Core/ADGameUserSettings.h
//
// Registered as the project's GameUserSettings class in DefaultEngine.ini
// ([/Script/EngineSettings.GameMapsSettings] GameUserSettingsClass). Values
// persist to GameUserSettings.ini under [/Script/ApexDrive.ADGameUserSettings]
// when ApplySettings/SaveSettings runs (auto-saved on clean exit).
//
// Layer rule (ProjectArchitecture.md §1): Core never includes system headers.
// The camera mode is stored as a validated uint8; casting to the typed enum
// lives in Presentation (UADVehicleCameraComponent).
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameUserSettings.h"
#include "ADGameUserSettings.generated.h"

/**
 * UADGameUserSettings - player settings that survive sessions.
 *
 * Per-vehicle feel stays in data assets; only player-level preferences and
 * future video/audio settings live here. Keep values validated: this class
 * may outlive an enum change (the file is outside version control).
 */
UCLASS()
class UADGameUserSettings : public UGameUserSettings
{
	GENERATED_BODY()

public:
	UADGameUserSettings(const FObjectInitializer& ObjectInitializer);

	/** Casts the singleton to the project class; null before registration. */
	static UADGameUserSettings* GetAdGameUserSettings();

	/** Highest valid camera-mode value. Core cannot include the Presentation
	 *  enum header (architecture layer rule), so this constant documents the
	 *  coupling: adding an EADVehicleCameraMode value requires bumping it
	 *  here. 4 = FirstPerson (index of the last mode). */
	static constexpr uint8 AD_MAX_VEHICLE_CAMERA_MODE = 4;

	/** Sentinel: camera mode not stored yet (first run default). */
	static constexpr uint8 CAMERA_MODE_UNSET = 255;

	/** True when a stored value is within the known camera-mode range. */
	static bool IsValidVehicleCameraModeValue(uint8 Value) { return Value <= AD_MAX_VEHICLE_CAMERA_MODE; }

	//~ Camera mode (persisted) ---------------------------------------------
	/** Last selected vehicle camera mode (EADVehicleCameraMode as uint8). */
	UFUNCTION(BlueprintPure, Category = "ApexDrive|Settings")
	uint8 GetVehicleCameraMode() const { return VehicleCameraMode; }

	/** Sets + persists the camera mode (clamped to the known enum range). */
	UFUNCTION(BlueprintCallable, Category = "ApexDrive|Settings")
	void SetVehicleCameraMode(uint8 NewMode);

	//~ Graphics preset (Step 12: applies engine scalability, persisted) ----
	/** 0 Low, 1 Medium, 2 High, 3 Epic. Clamped; -1 Custom (manual tweaks). */
	UFUNCTION(BlueprintPure, Category = "ApexDrive|Settings")
	int32 GetGraphicsPreset() const { return GraphicsPreset; }

	/** Applies a preset through the engine scalability setters + persists. */
	UFUNCTION(BlueprintCallable, Category = "ApexDrive|Settings")
	void ApplyGraphicsPreset(int32 NewPreset);

	//~ Audio volumes (Step 12: persisted; consumers scale their loops) ------
	UFUNCTION(BlueprintPure, Category = "ApexDrive|Settings")
	float GetMasterVolume() const { return MasterVolume; }

	UFUNCTION(BlueprintCallable, Category = "ApexDrive|Settings")
	void SetMasterVolume(float NewVolume);

	UFUNCTION(BlueprintPure, Category = "ApexDrive|Settings")
	float GetMusicVolume() const { return MusicVolume; }

	UFUNCTION(BlueprintCallable, Category = "ApexDrive|Settings")
	void SetMusicVolume(float NewVolume);

protected:
	//~ UGameUserSettings interface
	virtual void ApplySettings() override;

	/** Last selected vehicle camera mode. 255 = unset (first run default). */
	UPROPERTY(Config, EditAnywhere, Category = "ApexDrive|Settings")
	uint8 VehicleCameraMode = CAMERA_MODE_UNSET;

	/** -1 = custom (user tweaked individual knobs outside presets). */
	UPROPERTY(Config, EditAnywhere, Category = "ApexDrive|Settings")
	int32 GraphicsPreset = 2;

	UPROPERTY(Config, EditAnywhere, Category = "ApexDrive|Settings", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float MasterVolume = 1.0f;

	UPROPERTY(Config, EditAnywhere, Category = "ApexDrive|Settings", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float MusicVolume = 0.8f;
};
