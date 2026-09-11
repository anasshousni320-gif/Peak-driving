// ADVehicleVFXComponent.h - Placeholder vehicle effects (pooled).
// Location: Source/ApexDrive/Presentation/ADVehicleVFXComponent.h
//
// Event/telemetry-driven effects with fixed-size pools: no per-frame spawns.
// Niagara systems + light templates are assigned in the vehicle Blueprint
// (placeholders documented in Documentation/Presentation/VFXSetup.md).
#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "ADVehicleVFXComponent.generated.h"

class UNiagaraComponent;
class UNiagaraSystem;
class UADVehicleTelemetryComponent;
class UADVehicleInputComponent;
class UPointLightComponent;

/**
 * UADVehicleVFXComponent
 *
 * Pooled placeholder effects: tire smoke (4 wheels), skid dust, brake glow
 * light, headlights/taillights/reverse lights. Activation is telemetry- and
 * event-driven; intensity is smoothed. Nothing spawns per frame.
 */
UCLASS(ClassGroup = (ApexDrive), meta = (BlueprintSpawnableComponent))
class UADVehicleVFXComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	static constexpr int32 MaxWheelFX = 4;

	UADVehicleVFXComponent();

	//~ UActorComponent interface
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	/** Niagara systems (editor-created placeholders; null = feature silently off). */
	UPROPERTY(EditDefaultsOnly, Category = "ApexDrive|VFX")
	TObjectPtr<UNiagaraSystem> TireSmokeSystem = nullptr;

	UPROPERTY(EditDefaultsOnly, Category = "ApexDrive|VFX")
	TObjectPtr<UNiagaraSystem> DustSystem = nullptr;

	UPROPERTY(EditDefaultsOnly, Category = "ApexDrive|VFX")
	TObjectPtr<UNiagaraSystem> CollisionSparksSystem = nullptr;

	/** Called by AADVehicle (BeginPlay). */
	void Configure(UADVehicleTelemetryComponent* InTelemetry, UADVehicleInputComponent* InInput);

	/** Event-driven spark burst at a world location (collision). */
	void SpawnCollisionSparks(const FVector& Location, float ImpactStrength);

	/** Debug: how many FX components exist (pool size). */
	int32 GetPooledFXCount() const;

protected:
	virtual void BeginPlay() override;

private:
	/** Creates one NiagaraComponent per wheel + one for dust (lazy, pooled). */
	void EnsurePoolCreated();

	UPROPERTY()
	TObjectPtr<UADVehicleTelemetryComponent> Telemetry = nullptr;

	UPROPERTY()
	TObjectPtr<UADVehicleInputComponent> Input = nullptr;

	UPROPERTY()
	TArray<TObjectPtr<UNiagaraComponent>> WheelSmokePool;

	UPROPERTY()
	TObjectPtr<UNiagaraComponent> DustComponent = nullptr;

	/** Brake glow light (intensity tracks braking). */
	UPROPERTY()
	TObjectPtr<UPointLightComponent> BrakeGlowLight = nullptr;

	/** Reverse light (on while reversing). */
	UPROPERTY()
	TObjectPtr<UPointLightComponent> ReverseLight = nullptr;

	bool bPoolCreated = false;
	bool bConfigured = false;

	/** Smoothed per-wheel smoke intensity (stability + debug). */
	float WheelSmokeIntensity[MaxWheelFX] = {};
};
