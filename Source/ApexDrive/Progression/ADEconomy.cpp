// ADEconomy.cpp - Implementation of UADEconomy.
// Location: Source/ApexDrive/Progression/ADEconomy.cpp
#include "Progression/ADEconomy.h"

#include "ApexDrive.h" // LogApexDrive

void UADEconomy::Initialize(int32 StartingMoney, int32 InMaxMoney)
{
	MaxBalance = FMath::Max(InMaxMoney, 1);
	Balance = FMath::Clamp(StartingMoney, 0, MaxBalance);
}

EADTransactionResult UADEconomy::Earn(int32 Amount)
{
	if (Amount <= 0)
	{
		UE_LOG(LogApexDrive, Warning, TEXT("Earn rejected: invalid amount %d."), Amount);
		return EADTransactionResult::InvalidAmount;
	}
	const int32 NewBalance = Balance + Amount;
	if (NewBalance > MaxBalance)
	{
		Balance = MaxBalance;
		OnBalanceChanged.Broadcast(Balance, MaxBalance - (Balance - Amount));
		UE_LOG(LogApexDrive, Log, TEXT("Earn capped at max balance %d."), MaxBalance);
		return EADTransactionResult::LimitReached;
	}
	Balance = NewBalance;
	OnBalanceChanged.Broadcast(Balance, Amount);
	return EADTransactionResult::Success;
}

EADTransactionResult UADEconomy::Spend(int32 Amount)
{
	if (Amount <= 0)
	{
		UE_LOG(LogApexDrive, Warning, TEXT("Spend rejected: invalid amount %d."), Amount);
		return EADTransactionResult::InvalidAmount;
	}
	if (Balance < Amount)
	{
		return EADTransactionResult::InsufficientFunds;
	}
	Balance -= Amount;
	OnBalanceChanged.Broadcast(Balance, -Amount);
	return EADTransactionResult::Success;
}

void UADEconomy::LoadState(int32 SavedBalance)
{
	Balance = FMath::Clamp(SavedBalance, 0, MaxBalance);
}
