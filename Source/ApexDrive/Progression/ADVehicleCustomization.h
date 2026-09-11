// ADVehicleCustomization.h - Visual-only customization records.
// Location: Source/ApexDrive/Progression/ADVehicleCustomization.h
//
// Paint/wheels/body-kit/presets per vehicle instance. Visual data ONLY:
// performance content cannot be expressed here by construction (modifiers
// live in upgrade defs). Pawn application happens in Gameplay glue through
// the OnCustomizationChanged delegate + generic material parameters.
#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "Progression/ADProgressionTypes.h"
#include "ADVehicleCustomization.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FADCustomizationChanged, FGuid, InstanceID);

/**
 * UADVehicleCustomization - validated visual records + preset application.
 */
UCLASS()
class UADVehicleCustomization : public UObject
{
	GENERATED_BODY()

public:
	void Initialize(const TArray<FLinearColor>& InPalette, const TArray<FName>& InWheels,
		const TArray<FName>& InBodyKits, const TArray<FADCustomizationPreset>& InPresets);

	/** Sets paint (palette entry or free color when bAllowFreeColor). */
	bool SetPaint(FGuid InstanceID, FLinearColor Color, bool bAllowFreeColor, FString& OutError);

	/** Sets a wheel option (must exist in the catalogue). */
	bool SetWheels(FGuid InstanceID, FName WheelOption, FString& OutError);

	/** Sets a body-kit option (must exist in the catalogue). */
	bool SetBodyKit(FGuid InstanceID, FName BodyKitOption, FString& OutError);

	/** Applies a preset wholesale; false when unknown. */
	bool ApplyPreset(FGuid InstanceID, FName PresetID, FString& OutError);

	/** Removes the instance record (sell path). */
	void RemoveForInstance(FGuid InstanceID);

	UFUNCTION(BlueprintPure, Category = "ApexDrive|Progression")
	bool GetCustomization(FGuid InstanceID, FADVehicleCustomization& OutRecord) const;

	//~ Save support ----------------------------------------------------------------------
	TArray<FADVehicleCustomization> BuildSaveRecords() const;
	void LoadRecords(const TArray<FADVehicleCustomization>& Records);

	UPROPERTY(BlueprintAssignable, Category = "ApexDrive|Progression")
	FADCustomizationChanged OnCustomizationChanged;

private:
	FADVehicleCustomization& FindOrAdd(FGuid InstanceID);

	UPROPERTY()
	TArray<FADVehicleCustomization> Records;

	TArray<FLinearColor> Palette;
	TArray<FName> WheelOptions;
	TArray<FName> BodyKitOptions;
	TArray<FADCustomizationPreset> Presets;
};
