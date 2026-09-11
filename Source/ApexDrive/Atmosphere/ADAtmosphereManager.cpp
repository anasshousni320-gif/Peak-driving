// ADAtmosphereManager.cpp - Implementation of AADAtmosphereManager.
// Location: Source/ApexDrive/Atmosphere/ADAtmosphereManager.cpp
#include "Atmosphere/ADAtmosphereManager.h"

#include "ApexDrive.h" // LogApexDrive
#include "Core/ADDeveloperSettings.h"
#include "Core/ADGameUserSettings.h"
#include "Core/ADWeatherDriven.h"
#include "Atmosphere/ADAtmosphereConfigDataAsset.h"
#include "Atmosphere/ADTimeOfDay.h"
#include "Atmosphere/ADWeatherSystem.h"
#include "Atmosphere/ADPedestrianManager.h"
#include "Components/AudioComponent.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/SkyLightComponent.h"
#include "Engine/DirectionalLight.h"
#include "Engine/ExponentialHeightFog.h"
#include "Engine/SkyLight.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "GameFramework/Pawn.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"

namespace
{
	/** Fog density scale: normalized preset value to engine density. */
	constexpr float ADFogToEngine = 0.0004f;
	/** Lightning flash envelope decay per second. */
	constexpr float ADFlashDecay = 6.0f;
}

AADAtmosphereManager::AADAtmosphereManager()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickInterval = 0.25f;
}

void AADAtmosphereManager::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (!IsValid(TimeOfDay) || !IsValid(WeatherSystem) || !AtmosphereConfig)
	{
		return;
	}
	TimeOfDay->Update(DeltaSeconds);
	WeatherSystem->Update(DeltaSeconds);

	const float NightFactor = TimeOfDay->GetNightFactor();
	const FADWeatherPreset Blended = WeatherSystem->GetBlended();
	AmbienceTag = ResolveAmbienceTag(TimeOfDay->IsNight(), Blended);

	ApplyLighting(NightFactor, Blended.AmbientDimming);
	UpdateRainVFX(Blended, WeatherSystem->GetWetness());
	UpdateAmbience(DeltaSeconds);
	UpdateLightningFlash(DeltaSeconds);
}

AADAtmosphereManager* AADAtmosphereManager::Get(const UWorld* World)
{
	if (!World)
	{
		return nullptr;
	}
	return Cast<AADAtmosphereManager>(UGameplayStatics::GetActorOfClass(World, AADAtmosphereManager::StaticClass()));
}

void AADAtmosphereManager::SetTimeHours(float NewHours)
{
	if (IsValid(TimeOfDay))
	{
		TimeOfDay->SetTimeHours(NewHours);
	}
}

bool AADAtmosphereManager::SetWeather(EADWeatherType Type)
{
	return IsValid(WeatherSystem) ? WeatherSystem->SetWeather(Type) : false;
}

void AADAtmosphereManager::SetRainVFXEnabled(bool bEnabled)
{
	bRainVFXEnabled = bEnabled;
	if (!bRainVFXEnabled && IsValid(RainVFXActor))
	{
		RainVFXActor->Destroy();
		RainVFXActor = nullptr;
		RainDriven = nullptr;
	}
}

FADAtmosphereTelemetry AADAtmosphereManager::GetTelemetry() const
{
	FADAtmosphereTelemetry T;
	if (IsValid(TimeOfDay))
	{
		T.TimeHours = TimeOfDay->GetTimeHours();
		T.bIsNight = TimeOfDay->IsNight();
	}
	if (IsValid(WeatherSystem))
	{
		T.Weather = WeatherSystem->GetWeather();
		T.TransitionProgress01 = WeatherSystem->GetTransitionProgress01();
		T.RainIntensity = WeatherSystem->GetBlended().RainIntensity;
		T.Wetness = WeatherSystem->GetWetness();
	}
	T.AmbienceTag = AmbienceTag;
	if (const AADPedestrianManager* Peds = AADPedestrianManager::Get(GetWorld()))
	{
		T.PedestrianCount = Peds->GetPedestrianCount();
		T.PedestrianTarget = Peds->GetDensityTarget();
	}
	return T;
}

void AADAtmosphereManager::BeginPlay()
{
	Super::BeginPlay();

	TimeOfDay = NewObject<UADTimeOfDay>(this);
	WeatherSystem = NewObject<UADWeatherSystem>(this);
	if (AtmosphereConfig)
	{
		FString ConfigError;
		if (!AtmosphereConfig->ValidateConfig(ConfigError))
		{
			UE_LOG(LogApexDrive, Warning, TEXT("Atmosphere config invalid: %s"), *ConfigError);
		}
		TimeOfDay->Initialize(AtmosphereConfig->StartHour, AtmosphereConfig->HoursPerSecond);
		WeatherSystem->Initialize(AtmosphereConfig->WeatherPresets, AtmosphereConfig->WeatherTransitionSeconds,
			AtmosphereConfig->bDynamicWeather, AtmosphereConfig->WeatherChangeMinSeconds,
			AtmosphereConfig->WeatherChangeMaxSeconds, AtmosphereConfig->WetRatePerSecond,
			AtmosphereConfig->DryRatePerSecond);
		WeatherSystem->OnLightningStrike.AddDynamic(this, &AADAtmosphereManager::HandleLightningStrike);
	}
	else
	{
		UE_LOG(LogApexDrive, Warning, TEXT("Atmosphere manager %s has no config; time/weather frozen."), *GetName());
		TimeOfDay->Initialize(12.0f, 0.0f);
		WeatherSystem->Initialize(TArray<FADWeatherPreset>(), 8.0f, false, 90.0f, 240.0f, 0.05f, 0.01f);
	}

	AmbienceA = NewObject<UAudioComponent>(this);
	AmbienceB = NewObject<UAudioComponent>(this);
	if (AmbienceA)
	{
		AmbienceA->RegisterComponent();
	}
	if (AmbienceB)
	{
		AmbienceB->RegisterComponent();
	}
	UE_LOG(LogApexDrive, Log, TEXT("Atmosphere manager ready."));
}

void AADAtmosphereManager::EndPlay(EEndPlayReason::Type EndPlayReason)
{
	if (IsValid(WeatherSystem))
	{
		WeatherSystem->OnLightningStrike.RemoveDynamic(this, &AADAtmosphereManager::HandleLightningStrike);
	}
	if (IsValid(RainVFXActor))
	{
		RainVFXActor->Destroy();
		RainVFXActor = nullptr;
		RainDriven = nullptr;
	}
	Super::EndPlay(EndPlayReason);
}

void AADAtmosphereManager::ApplyLighting(float NightFactor, float WeatherDimming)
{
	if (!AtmosphereConfig || !IsValid(TimeOfDay))
	{
		return;
	}
	const float Elevation = TimeOfDay->GetSunElevation();
	const float Azimuth = ADSunAzimuthDegrees(TimeOfDay->GetTimeHours());
	const FRotator SunRotation(-Elevation, Azimuth, 0.0f);
	const float Dimmed = FMath::Clamp(WeatherDimming, 0.0f, 1.0f);

	if (ADirectionalLight* Sun = SunLight.Get())
	{
		Sun->SetActorRotation(SunRotation);
		if (UDirectionalLightComponent* Light = Sun->GetLightComponent())
		{
			const float Intensity = FMath::Lerp(AtmosphereConfig->DaySunIntensity,
				AtmosphereConfig->NightSunIntensity, NightFactor) * Dimmed + LightningFlash;
			Light->SetIntensity(FMath::Max(Intensity, 0.0f));
			const FColor Color = FColor(
				static_cast<uint8>(FMath::Lerp(AtmosphereConfig->DaySunColor.R, AtmosphereConfig->NightSunColor.R, NightFactor)),
				static_cast<uint8>(FMath::Lerp(AtmosphereConfig->DaySunColor.G, AtmosphereConfig->NightSunColor.G, NightFactor)),
				static_cast<uint8>(FMath::Lerp(AtmosphereConfig->DaySunColor.B, AtmosphereConfig->NightSunColor.B, NightFactor)));
			Light->SetLightColor(Color);
		}
	}
	if (ASkyLight* Sky = SkyLight.Get())
	{
		if (USkyLightComponent* SkyComp = Sky->GetLightComponent())
		{
			SkyComp->SetIntensity(FMath::Lerp(AtmosphereConfig->DaySkyIntensity,
				AtmosphereConfig->NightSkyIntensity, NightFactor) * Dimmed);
		}
	}
	if (AExponentialHeightFog* Fog = FogActor.Get())
	{
		if (UExponentialHeightFogComponent* FogComp = Fog->GetComponent())
		{
			const float FogValue = IsValid(WeatherSystem) ? WeatherSystem->GetBlended().FogDensity : 0.0f;
			FogComp->SetFogDensity(FogValue * ADFogToEngine);
		}
	}
}

void AADAtmosphereManager::UpdateRainVFX(const FADWeatherPreset& Blended, float Wetness)
{
	if (!AtmosphereConfig || !bRainVFXEnabled)
	{
		return;
	}
	if (!IsValid(RainVFXActor) && AtmosphereConfig->RainVFXActorClass && Blended.RainIntensity > 0.01f)
	{
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		RainVFXActor = GetWorld()->SpawnActor<AActor>(AtmosphereConfig->RainVFXActorClass,
			FVector::ZeroVector, FRotator::ZeroRotator, Params);
		RainDriven = Cast<IADWeatherDriven>(RainVFXActor.Get());
		if (!IsValid(RainVFXActor))
		{
			RainDriven = nullptr;
		}
	}
	if (IsValid(RainVFXActor))
	{
		if (const APawn* PlayerPawn = UGameplayStatics::GetPlayerPawn(GetWorld(), 0))
		{
			RainVFXActor->SetActorLocation(PlayerPawn->GetActorLocation());
		}
		if (RainDriven)
		{
			RainDriven->ApplyWeatherParameters(Blended.RainIntensity, Blended.FogDensity,
				Blended.WindSpeedCMs, Wetness);
		}
		if (Blended.RainIntensity <= 0.01f)
		{
			RainVFXActor->Destroy();
			RainVFXActor = nullptr;
			RainDriven = nullptr;
		}
	}
}

void AADAtmosphereManager::UpdateAmbience(float DeltaSeconds)
{
	if (!AtmosphereConfig)
	{
		return;
	}
	if (ActiveLoopTag != AmbienceTag)
	{
		USoundBase* Sound = nullptr;
		if (TObjectPtr<USoundBase>* Found = AtmosphereConfig->AmbienceSounds.Find(AmbienceTag))
		{
			Sound = Found->Get();
		}
		ActiveLoopTag = AmbienceTag;
		SwitchAmbienceLoop(Sound);
	}
	// Crossfade toward targets (A fades in when flip is false, B when true),
	// scaled by the player's master volume (Step 12 settings).
	float MasterGain = 1.0f;
	if (const UADGameUserSettings* Settings = UADGameUserSettings::GetAdGameUserSettings())
	{
		MasterGain = Settings->GetMasterVolume();
	}
	const float FadeRate = DeltaSeconds / FMath::Max(AtmosphereConfig->AmbienceFadeSeconds, 0.5f);
	auto FadeToward = [FadeRate](UAudioComponent* Comp, float Target)
	{
		if (IsValid(Comp))
		{
			Comp->SetVolumeMultiplier(FMath::Clamp(Comp->VolumeMultiplier + FMath::Sign(Target - Comp->VolumeMultiplier) * FadeRate, 0.0f, 1.0f));
		}
	};
	FadeToward(AmbienceA.Get(), (bAmbienceFlip ? 0.0f : 1.0f) * MasterGain);
	FadeToward(AmbienceB.Get(), (bAmbienceFlip ? 1.0f : 0.0f) * MasterGain);
}

void AADAtmosphereManager::UpdateLightningFlash(float DeltaSeconds)
{
	if (LightningFlash > 0.0f)
	{
		LightningFlash = FMath::Max(LightningFlash - ADFlashDecay * DeltaSeconds, 0.0f);
	}
}

FName AADAtmosphereManager::ResolveAmbienceTag(bool bIsNight, const FADWeatherPreset& Blended) const
{
	if (Blended.LightningPerMinute > 0.0f || Blended.Type == EADWeatherType::Storm)
	{
		return TEXT("Storm");
	}
	if (Blended.RainIntensity >= 0.5f)
	{
		return TEXT("Rain");
	}
	if (Blended.FogDensity >= 0.5f)
	{
		return TEXT("Fog");
	}
	if (Blended.CloudCoverage >= 0.5f)
	{
		return TEXT("Cloudy");
	}
	return bIsNight ? TEXT("Night") : TEXT("Day");
}

void AADAtmosphereManager::SwitchAmbienceLoop(USoundBase* Sound)
{
	// Flip loops: the incoming sound starts silent on the back loop and fades in.
	UAudioComponent* Back = bAmbienceFlip ? AmbienceA.Get() : AmbienceB.Get();
	bAmbienceFlip = !bAmbienceFlip;
	if (!IsValid(Back))
	{
		return;
	}
	Back->Stop();
	if (Sound)
	{
		Back->SetSound(Sound);
		Back->SetVolumeMultiplier(0.0f);
		Back->Play();
	}
}

void AADAtmosphereManager::HandleLightningStrike()
{
	LightningFlash = 2.0f;
	UE_LOG(LogApexDrive, Log, TEXT("Lightning strike."));
	if (AtmosphereConfig && AtmosphereConfig->ThunderSound)
	{
		if (const APawn* PlayerPawn = UGameplayStatics::GetPlayerPawn(GetWorld(), 0))
		{
			UGameplayStatics::PlaySoundAtLocation(this, AtmosphereConfig->ThunderSound, PlayerPawn->GetActorLocation());
		}
	}
}
