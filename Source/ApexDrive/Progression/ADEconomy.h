// ADEconomy.h - Validated money balance.
// Location: Source/ApexDrive/Progression/ADEconomy.h
//
// Single balance with explicit transaction results. No prices here (catalogue
// lives in config); callers validate affordability from results. No UI.
#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "Progression/ADProgressionTypes.h"
#include "ADEconomy.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FADBalanceChanged, int32, NewBalance, int32, Delta);

/**
 * UADEconomy - earn/spend with validation. Balance capped (config MaxMoney).
 */
UCLASS()
class UADEconomy : public UObject
{
	GENERATED_BODY()

public:
	void Initialize(int32 StartingMoney, int32 InMaxMoney);

	/** Adds money; InvalidAmount for <= 0, LimitReached caps at MaxMoney. */
	UFUNCTION(BlueprintCallable, Category = "ApexDrive|Progression")
	EADTransactionResult Earn(int32 Amount);

	/** Removes money; InsufficientFunds leaves the balance untouched. */
	UFUNCTION(BlueprintCallable, Category = "ApexDrive|Progression")
	EADTransactionResult Spend(int32 Amount);

	UFUNCTION(BlueprintPure, Category = "ApexDrive|Progression")
	int32 GetBalance() const { return Balance; }

	UFUNCTION(BlueprintPure, Category = "ApexDrive|Progression")
	bool CanAfford(int32 Amount) const { return Amount > 0 && Balance >= Amount; }

	//~ Save support ----------------------------------------------------------------------
	void LoadState(int32 SavedBalance);

	UPROPERTY(BlueprintAssignable, Category = "ApexDrive|Progression")
	FADBalanceChanged OnBalanceChanged;

private:
	int32 Balance = 0;
	int32 MaxBalance = 10000000;
};
