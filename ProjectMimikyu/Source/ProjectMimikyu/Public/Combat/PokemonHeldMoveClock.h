#pragma once

#include "CoreMinimal.h"

// One instance per paid activation. Only server game time advances this clock.
// The clock has no timer, resource owner, Blueprint or ability dependencies.
struct FPokemonHeldMoveClock
{
	double StartedAt = 0.0;
	double Interval = 0.0;
	double Duration = 0.0;
	double Rate = 0.0;
	double Accounted = 0.0;
	double NextPulse = 0.0;
	int32 PulseCount = 0;
	bool bExhausted = false;

	bool Configure(double Now, float InInterval, float InDuration, float InRate)
	{
		if (!FMath::IsFinite(Now) || !FMath::IsFinite(InInterval)
			|| !FMath::IsFinite(InDuration) || !FMath::IsFinite(InRate)
			|| InInterval < 0.05f || InDuration <= InInterval || InDuration >60.f
			|| InRate < 0.0f || InRate * InInterval <= KINDA_SMALL_NUMBER)
		{
			return false;
		}

		*this = FPokemonHeldMoveClock();
		StartedAt = Now;
		Interval = InInterval;
		Duration = InDuration;
		Rate = InRate;
		return true;
	}

	// Reserve the debit BEFORE calling GAS. A recursive end at the same
	// timestamp must see only the unpaid remainder, never the same bill.
	float TakeDebit(double Now, float Available)
	{
		if (bExhausted) return 0.f;
		const double Elapsed = FMath::Clamp(Now - StartedAt, 0.0, Duration);
		const double Due = Elapsed * Rate - Accounted;
		const float Amount = static_cast<float>(FMath::Min(Due, static_cast<double>(Available)));

		// Latch depletion before GAS listeners can refill the attribute. Never
		// charge an unaffordable reminder to the newly restored stamina.
		bExhausted = Available <= KINDA_SMALL_NUMBER || Available - Amount <= KINDA_SMALL_NUMBER;

		if (Amount <= KINDA_SMALL_NUMBER)
		{
			return 0.f; // Keep the fraction until the component can actually spend it.
		}
		Accounted += Amount;
		return Amount;
	}

	bool Expired(double Now) const { return Now - StartedAt >= Duration; }

	// A slow frame may skip emissions. Never replay a backlog in a burst.
	int32 TakePulse(double Now)
	{
		const double Elapsed = Now - StartedAt;
		if(bExhausted||Elapsed<NextPulse||Elapsed>=Duration)
		{
			return INDEX_NONE;
		}
		NextPulse = Elapsed + Interval;
		return PulseCount++;
	}
};