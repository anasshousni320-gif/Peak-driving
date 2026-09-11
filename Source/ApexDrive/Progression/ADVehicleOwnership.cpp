// ADVehicleOwnership.cpp - Implementation of UADVehicleOwnership.
// Location: Source/ApexDrive/Progression/ADVehicleOwnership.cpp
#include "Progression/ADVehicleOwnership.h"

#include "ApexDrive.h" // LogApexDrive

void UADVehicleOwnership::Initialize(int32 InMaxOwned)
{
	MaxOwned = FMath::Max(InMaxOwned, 1);
	OwnedVehicles.Reset();
	ActiveInstanceID.Invalidate();
}

FGuid UADVehicleOwnership::AcquireVehicle(FName VehicleID)
{
	if (VehicleID.IsNone() || IsAtCapacity())
	{
		UE_LOG(LogApexDrive, Warning, TEXT("AcquireVehicle %s rejected (capacity %d/%d)."),
			*VehicleID.ToString(), OwnedVehicles.Num(), MaxOwned);
		return FGuid();
	}
	FADOwnedVehicle Record;
	Record.InstanceID = FGuid::NewGuid();
	Record.VehicleID = VehicleID;
	OwnedVehicles.Add(Record);
	if (!ActiveInstanceID.IsValid())
	{
		ActiveInstanceID = Record.InstanceID;
	}
	OnOwnershipChanged.Broadcast();
	UE_LOG(LogApexDrive, Log, TEXT("Vehicle acquired: %s (%s)."), *VehicleID.ToString(), *Record.InstanceID.ToString());
	return Record.InstanceID;
}

bool UADVehicleOwnership::RemoveVehicle(FGuid InstanceID)
{
	const int32 Index = FindIndex(InstanceID);
	if (Index < 0)
	{
		return false;
	}
	OwnedVehicles.RemoveAt(Index);
	if (ActiveInstanceID == InstanceID)
	{
		ActiveInstanceID.Invalidate();
		if (OwnedVehicles.Num() > 0)
		{
			ActiveInstanceID = OwnedVehicles[0].InstanceID;
		}
	}
	OnOwnershipChanged.Broadcast();
	return true;
}

bool UADVehicleOwnership::SetActiveVehicle(FGuid InstanceID)
{
	if (FindIndex(InstanceID) < 0)
	{
		UE_LOG(LogApexDrive, Warning, TEXT("SetActiveVehicle rejected: unknown instance."));
		return false;
	}
	ActiveInstanceID = InstanceID;
	OnOwnershipChanged.Broadcast();
	return true;
}

bool UADVehicleOwnership::OwnsVehicle(FGuid InstanceID) const
{
	return FindIndex(InstanceID) >= 0;
}

bool UADVehicleOwnership::GetOwnedVehicle(FGuid InstanceID, FADOwnedVehicle& OutRecord) const
{
	const int32 Index = FindIndex(InstanceID);
	if (Index < 0)
	{
		return false;
	}
	OutRecord = OwnedVehicles[Index];
	return true;
}

void UADVehicleOwnership::LoadState(const TArray<FADOwnedVehicle>& SavedVehicles, FGuid SavedActive)
{
	OwnedVehicles.Reset();
	for (const FADOwnedVehicle& Record : SavedVehicles)
	{
		if (Record.IsValidRecord() && OwnedVehicles.Num() < MaxOwned)
		{
			OwnedVehicles.Add(Record);
		}
	}
	ActiveInstanceID.Invalidate();
	if (SavedActive.IsValid() && FindIndex(SavedActive) >= 0)
	{
		ActiveInstanceID = SavedActive;
	}
	else if (OwnedVehicles.Num() > 0)
	{
		ActiveInstanceID = OwnedVehicles[0].InstanceID;
	}
}

int32 UADVehicleOwnership::FindIndex(FGuid InstanceID) const
{
	for (int32 i = 0; i < OwnedVehicles.Num(); ++i)
	{
		if (OwnedVehicles[i].InstanceID == InstanceID)
		{
			return i;
		}
	}
	return -1;
}
