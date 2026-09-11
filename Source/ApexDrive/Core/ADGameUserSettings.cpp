// ADGameUserSettings.cpp - Implementation of UADGameUserSettings.
// Location: Source/ApexDrive/Core/ADGameUserSettings.cpp
#include "Core/ADGameUserSettings.h"

#include "ApexDrive.h" // LogApexDrive

UADGameUserSettings::UADGameUserSettings(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
}

UADGameUserSettings* UADGameUserSettings::GetAdGameUserSettings()
{
	return Cast<UADGameUserSettings>(UGameUserSettings::GetGameUserSettings());
}

void UADGameUserSettings::SetVehicleCameraMode(uint8 NewMode)
{
	// Validate at the boundary: the settings file may outlive an enum change
	// (see AD_MAX_VEHICLE_CAMERA_MODE in the header for the documented range).
	if (!IsValidVehicleCameraModeValue(NewMode))
	{
		UE_LOG(LogApexDrive, Warning, TEXT("Ignored invalid camera mode value %u in player settings."), NewMode);
		return;
	}

	if (VehicleCameraMode != NewMode)
	{
		VehicleCameraMode = NewMode;
		ApplySettings();
	}
}

void UADGameUserSettings::ApplySettings()
{
	Super::ApplySettings();
	// Persist to GameUserSettings.ini immediately (a crash must not lose the
	// last camera choice; the file write is tiny and rare).
	SaveSettings();
}

void UADGameUserSettings::ApplyGraphicsPreset(int32 NewPreset)
{
	// Clamp at the boundary: the ini file is hand-editable and outlives code.
	const int32 Clamped = FMath::Clamp(NewPreset, 0, 3);
	GraphicsPreset = Clamped;

	// Engine-verified scalability setters (UGameUserSettings): overall level
	// plus the per-domain knobs so Low truly sheds shadow/effect cost.
	SetOverallScalabilityLevel(Clamped);
	SetShadowQuality(Clamped);
	SetPostProcessingQuality(Clamped);
	SetTextureQuality(Clamped);
	SetVisualEffectQuality(Clamped);
	SetViewDistanceQuality(FMath::Min(Clamped + 1, 3)); // world readability first
	SetAntiAliasingQuality(Clamped >= 2 ? Clamped : 1); // never below TAA on Low
	ApplySettings();
}

void UADGameUserSettings::SetMasterVolume(float NewVolume)
{
	const float Clamped = FMath::Clamp(NewVolume, 0.0f, 1.0f);
	if (!FMath::IsNearlyEqual(MasterVolume, Clamped))
	{
		MasterVolume = Clamped;
		ApplySettings();
	}
}

void UADGameUserSettings::SetMusicVolume(float NewVolume)
{
	const float Clamped = FMath::Clamp(NewVolume, 0.0f, 1.0f);
	if (!FMath::IsNearlyEqual(MusicVolume, Clamped))
	{
		MusicVolume = Clamped;
		ApplySettings();
	}
}
