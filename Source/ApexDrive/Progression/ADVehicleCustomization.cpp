// ADVehicleCustomization.cpp - Implementation of UADVehicleCustomization.
// Location: Source/ApexDrive/Progression/ADVehicleCustomization.cpp
#include "Progression/ADVehicleCustomization.h"

#include "ApexDrive.h" // LogApexDrive

void UADVehicleCustomization::Initialize(const TArray<FLinearColor>& InPalette, const TArray<FName>& InWheels,
	const TArray<FName>& InBodyKits, const TArray<FADCustomizationPreset>& InPresets)
{
	Palette = InPalette;
	WheelOptions = InWheels;
	BodyKitOptions = InBodyKits;
	Presets = InPresets;
	Records.Reset();
}

bool UADVehicleCustomization::SetPaint(FGuid InstanceID, FLinearColor Color, bool bAllowFreeColor, FString& OutError)
{
	if (!InstanceID.IsValid())
	{
		OutError = TEXT("Unknown vehicle instance.");
		return false;
	}
	if (!bAllowFreeColor && !Palette.Contains(Color))
	{
		OutError = TEXT("Paint color is not in the palette.");
		return false;
	}
	FindOrAdd(InstanceID).PaintColor = Color;
	FindOrAdd(InstanceID).PresetID = NAME_None;
	OnCustomizationChanged.Broadcast(InstanceID);
	OutError.Reset();
	return true;
}

bool UADVehicleCustomization::SetWheels(FGuid InstanceID, FName WheelOption, FString& OutError)
{
	if (!InstanceID.IsValid())
	{
		OutError = TEXT("Unknown vehicle instance.");
		return false;
	}
	if (!WheelOption.IsNone() && !WheelOptions.Contains(WheelOption))
	{
		OutError = FString::Printf(TEXT("Unknown wheel option %s."), *WheelOption.ToString());
		return false;
	}
	FindOrAdd(InstanceID).WheelOption = WheelOption;
	FindOrAdd(InstanceID).PresetID = NAME_None;
	OnCustomizationChanged.Broadcast(InstanceID);
	OutError.Reset();
	return true;
}

bool UADVehicleCustomization::SetBodyKit(FGuid InstanceID, FName BodyKitOption, FString& OutError)
{
	if (!InstanceID.IsValid())
	{
		OutError = TEXT("Unknown vehicle instance.");
		return false;
	}
	if (!BodyKitOption.IsNone() && !BodyKitOptions.Contains(BodyKitOption))
	{
		OutError = FString::Printf(TEXT("Unknown body-kit option %s."), *BodyKitOption.ToString());
		return false;
	}
	FindOrAdd(InstanceID).BodyKitOption = BodyKitOption;
	FindOrAdd(InstanceID).PresetID = NAME_None;
	OnCustomizationChanged.Broadcast(InstanceID);
	OutError.Reset();
	return true;
}

bool UADVehicleCustomization::ApplyPreset(FGuid InstanceID, FName PresetID, FString& OutError)
{
	if (!InstanceID.IsValid())
	{
		OutError = TEXT("Unknown vehicle instance.");
		return false;
	}
	const FADCustomizationPreset* Preset = nullptr;
	for (const FADCustomizationPreset& Candidate : Presets)
	{
		if (Candidate.PresetID == PresetID)
		{
			Preset = &Candidate;
			break;
		}
	}
	if (!Preset)
	{
		OutError = FString::Printf(TEXT("Unknown preset %s."), *PresetID.ToString());
		return false;
	}
	FADVehicleCustomization& Record = FindOrAdd(InstanceID);
	Record.PaintColor = Preset->PaintColor;
	Record.WheelOption = Preset->WheelOption;
	Record.BodyKitOption = Preset->BodyKitOption;
	Record.PresetID = PresetID;
	OnCustomizationChanged.Broadcast(InstanceID);
	OutError.Reset();
	return true;
}

void UADVehicleCustomization::RemoveForInstance(FGuid InstanceID)
{
	for (int32 i = Records.Num() - 1; i >= 0; --i)
	{
		if (Records[i].InstanceID == InstanceID)
		{
			Records.RemoveAt(i);
			OnCustomizationChanged.Broadcast(InstanceID);
			return;
		}
	}
}

bool UADVehicleCustomization::GetCustomization(FGuid InstanceID, FADVehicleCustomization& OutRecord) const
{
	for (const FADVehicleCustomization& Record : Records)
	{
		if (Record.InstanceID == InstanceID)
		{
			OutRecord = Record;
			return true;
		}
	}
	return false;
}

TArray<FADVehicleCustomization> UADVehicleCustomization::BuildSaveRecords() const
{
	return Records;
}

void UADVehicleCustomization::LoadRecords(const TArray<FADVehicleCustomization>& InRecords)
{
	Records.Reset();
	for (const FADVehicleCustomization& Record : InRecords)
	{
		if (Record.InstanceID.IsValid())
		{
			Records.Add(Record);
		}
	}
}

FADVehicleCustomization& UADVehicleCustomization::FindOrAdd(FGuid InstanceID)
{
	for (FADVehicleCustomization& Record : Records)
	{
		if (Record.InstanceID == InstanceID)
		{
			return Record;
		}
	}
	FADVehicleCustomization Fresh;
	Fresh.InstanceID = InstanceID;
	Records.Add(Fresh);
	return Records.Last();
}
