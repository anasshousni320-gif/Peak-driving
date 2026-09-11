// ApexDriveAtmosphereTests.cpp - Automation tests for Step 11 atmosphere.
// Location: Source/ApexDrive/Tests/ApexDriveAtmosphereTests.cpp
//
// World-free tests (Steps 2-10 policy): sun math, clock wrap/flips, weather
// blending/auto/wetness/lightning, config validation, pedestrian route legs.
// Live lighting, audio, spawning and district runs stay in
// Tests/Step11_TestPlan.md.
#include "CoreMinimal.h"
#include "Misc/AutomationTest.h"

#include "Atmosphere/ADAtmosphereTypes.h"
#include "Atmosphere/ADAtmosphereConfigDataAsset.h"
#include "Atmosphere/ADTimeOfDay.h"
#include "Atmosphere/ADWeatherSystem.h"
#include "Atmosphere/ADPedestrian.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace
{
	UADAtmosphereConfigDataAsset* MakeAtmosphereConfig(UObject* Outer)
	{
		UADAtmosphereConfigDataAsset* Config = NewObject<UADAtmosphereConfigDataAsset>(Outer);
		Config->HoursPerSecond = 0.1f;
		Config->StartHour = 9.0f;

		FADWeatherPreset Clear;
		Clear.Type = EADWeatherType::Clear;
		Config->WeatherPresets.Add(Clear);

		FADWeatherPreset Storm;
		Storm.Type = EADWeatherType::Storm;
		Storm.RainIntensity = 1.0f;
		Storm.LightningPerMinute = 6.0f;
		Storm.WetnessTarget = 1.0f;
		Config->WeatherPresets.Add(Storm);

		FADPedestrianType Walker;
		Walker.TypeID = TEXT("PED_WALKER");
		Walker.WalkSpeedCMs = 140.0f;
		Walker.RelativeWeight = 1.0f;
		Config->PedestrianTypes.Add(Walker);

		Config->BasePedestrianCount = 12;
		Config->MaxPedestrians = 30;
		Config->PedSpawnMinCM = 3000.0f;
		Config->PedSpawnMaxCM = 15000.0f;
		Config->PedDespawnCM = 30000.0f;
		return Config;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FADAtmosphereSunMath,
	"ApexDrive.Atmosphere.Sun Math",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FADAtmosphereSunMath::RunTest(const FString& Parameters)
{
	TestTrue("Noon high", ADSunElevationDegrees(12.0f) > 80.0f);
	TestTrue("Midnight low", ADSunElevationDegrees(0.0f) < -80.0f);
	TestTrue("Sunrise horizon", FMath::Abs(ADSunElevationDegrees(6.0f)) < 1.0f);
	TestTrue("Sunset horizon", FMath::Abs(ADSunElevationDegrees(18.0f)) < 1.0f);
	TestTrue("Day factor 0", FMath::IsNearlyEqual(ADNightFactor(45.0f), 0.0f));
	TestTrue("Night factor 1", FMath::IsNearlyEqual(ADNightFactor(-45.0f), 1.0f));
	TestTrue("Wraps past 24", FMath::IsNearlyEqual(ADSunElevationDegrees(36.0f), ADSunElevationDegrees(12.0f)));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FADAtmosphereClock,
	"ApexDrive.Atmosphere.Clock Advance And Flips",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FADAtmosphereClock::RunTest(const FString& Parameters)
{
	UADTimeOfDay* Clock = NewObject<UADTimeOfDay>(GetTransientPackage());
	Clock->Initialize(17.5f, 1.0f); // Late day, 1 game-hour per second.
	TestFalse("Starts day-side", Clock->IsNight());
	Clock->Update(1.0f); // 18.5h: past sunset.
	TestTrue("Sunset flips to night", Clock->IsNight());

	Clock->SetTimeHours(12.0f);
	TestFalse("Noon is day", Clock->IsNight());
	TestEqual("Set lands on noon", Clock->GetTimeHours(), 12.0f);
	Clock->SetTimeHours(25.0f);
	TestTrue("Hours wrap past 24", Clock->GetTimeHours() < 2.0f);

	UADTimeOfDay* Frozen = NewObject<UADTimeOfDay>(GetTransientPackage());
	Frozen->Initialize(10.0f, 0.0f);
	Frozen->Update(60.0f);
	TestEqual("Frozen clock holds", Frozen->GetTimeHours(), 10.0f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FADAtmosphereWeatherBlend,
	"ApexDrive.Atmosphere.Weather Blend And Wetness",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FADAtmosphereWeatherBlend::RunTest(const FString& Parameters)
{
	UADAtmosphereConfigDataAsset* Config = MakeAtmosphereConfig(GetTransientPackage());
	UADWeatherSystem* Weather = NewObject<UADWeatherSystem>(GetTransientPackage());
	Weather->Initialize(Config->WeatherPresets, 8.0f, false, 90.0f, 240.0f, 0.5f, 0.5f);

	TestEqual("Starts Clear", Weather->GetWeather(), EADWeatherType::Clear);
	TestFalse("Unknown weather rejected", Weather->SetWeather(EADWeatherType::Fog));
	TestTrue("Storm requested", Weather->SetWeather(EADWeatherType::Storm));
	TestTrue("Blending", Weather->GetTransitionProgress01() < 1.0f);

	Weather->Update(4.0f); // Half blend: rain ~0.5.
	TestTrue("Mid-blend rain partial",
		Weather->GetBlended().RainIntensity > 0.2f && Weather->GetBlended().RainIntensity < 0.8f);
	Weather->Update(4.0f);
	TestEqual("Blend completes to Storm", Weather->GetWeather(), EADWeatherType::Storm);
	TestTrue("Wetness climbs in storm", Weather->GetWetness() > 0.0f);

	TestTrue("Back to Clear", Weather->SetWeather(EADWeatherType::Clear));
	Weather->Update(8.0f);
	TestEqual("Clear active", Weather->GetWeather(), EADWeatherType::Clear);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FADAtmosphereConfigValidation,
	"ApexDrive.Atmosphere.Config Validation",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FADAtmosphereConfigValidation::RunTest(const FString& Parameters)
{
	UADAtmosphereConfigDataAsset* Valid = MakeAtmosphereConfig(GetTransientPackage());
	FString Error;
	TestTrue("Valid config passes", Valid->ValidateConfig(Error));

	UADAtmosphereConfigDataAsset* NoWeather = MakeAtmosphereConfig(GetTransientPackage());
	NoWeather->WeatherPresets.Reset();
	TestFalse("Empty presets fail", NoWeather->ValidateConfig(Error));

	UADAtmosphereConfigDataAsset* DupWeather = MakeAtmosphereConfig(GetTransientPackage());
	DupWeather->WeatherPresets.Add(DupWeather->WeatherPresets[0]);
	TestFalse("Duplicate preset fails", DupWeather->ValidateConfig(Error));

	UADAtmosphereConfigDataAsset* BadBand = MakeAtmosphereConfig(GetTransientPackage());
	BadBand->PedDespawnCM = BadBand->PedSpawnMaxCM;
	TestFalse("Broken spawn band fails", BadBand->ValidateConfig(Error));

	UADAtmosphereConfigDataAsset* ZeroWeight = MakeAtmosphereConfig(GetTransientPackage());
	ZeroWeight->PedestrianTypes[0].RelativeWeight = 0.0f;
	TestFalse("Zero total weight fails", ZeroWeight->ValidateConfig(Error));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FADAtmospherePedestrian,
	"ApexDrive.Atmosphere.Pedestrian Route Legs",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FADAtmospherePedestrian::RunTest(const FString& Parameters)
{
	AADPedestrian* Ped = NewObject<AADPedestrian>(GetTransientPackage());
	TestNotNull("Pedestrian created", Ped);
	if (!Ped)
	{
		return false;
	}
	TestTrue("Starts idle", Ped->IsIdle());

	// Crossing route: first leg flagged, state reads Crossing immediately.
	Ped->WalkRoute({ FVector(1500.0f, 600.0f, 0.0f), FVector(5000.0f, 0.0f, 0.0f) }, true);
	TestEqual("Crossing leg flagged", Ped->GetPedestrianState(), EADPedestrianState::Crossing);

	// Plain route reads Walking; empty route stays Idle.
	Ped->WalkRoute({ FVector(5000.0f, 0.0f, 0.0f) }, false);
	TestEqual("Plain leg walks", Ped->GetPedestrianState(), EADPedestrianState::Walking);
	Ped->WalkRoute({}, false);
	TestTrue("Empty route idles", Ped->IsIdle());
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
