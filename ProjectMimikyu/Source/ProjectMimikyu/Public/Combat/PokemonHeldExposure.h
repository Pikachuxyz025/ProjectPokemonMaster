#pragma once

#include "CoreMinimal.h"
 
// Monotone paid time, independent of the pulse index and timer frequency.
// A changed, missing or blocked target consumes its interval with zero credit.
struct FPokemonHeldExposure
{
	double LastPaidSeconds = 0.0;
	double TakeSlice(double PaidSeconds, bool bContinuous)
	{
		if (!FMath::IsFinite(PaidSeconds) || PaidSeconds <= LastPaidSeconds)
		{
			return 0.0;
		}
		const double Delta = PaidSeconds - LastPaidSeconds;
		LastPaidSeconds = PaidSeconds; // Claim before GAS can cause a nested retirement.
		return bContinuous ? Delta : 0.0;
	}
};