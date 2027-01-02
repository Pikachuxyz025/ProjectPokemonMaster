#pragma once

#include "CoreMinimal.h"

// One instance per paid beam. Only the server clock controls freshness.
// Reset keeps the revision barrier so late packets cannot undo a newer input edge.
struct FPokemonHeldAim
{
	static int32 DebugLevel();

	static constexpr double SendInterval = 1.0 / 15.0;
	static constexpr double MinSampleSpacing = 0.040;
	static constexpr double FreshSeconds = 0.300;

	static bool ValidRay(const FVector& Offset, const FVector& Direction, const FVector& ControlForward)
	{
		return !Offset.ContainsNaN() && !Direction.ContainsNaN() && !ControlForward.ContainsNaN()
			&& Offset.SizeSquared()<=600.0*600.0
			&& FMath::Abs(Direction.SizeSquared() - 1.0) <= 0.002
			&& FVector::DotProduct(Direction, ControlForward) >= 0.5;
	}

	// Called only after checking the owner, activation, command and ray.
	// Observe a newer revision even when throttled. Do not extend the previous sample.
	bool Admit(int32 Revision, double Now)
	{
		if (Revision <= LastRevision || !FMath::IsFinite(Now)) return false;
		LastRevision = Revision;
		if (Now < NextSampleAt) return false;
		NextSampleAt = Now + MinSampleSpacing;
		return true;
	}

	void SetPoint(const FVector& InPoint,double Now)
	{
		Point = InPoint;
		ExpiresAt = Now + FreshSeconds;
	}

	bool Reset(int32 Revision)
	{
		if (Revision <= LastRevision)
			return false;
		LastRevision = Revision;
		ExpiresAt = -1.0;
		return true;
	}

	bool TryOverride(double Now,FVector& InOutAim) const
	{
		if (!(Now >= 0.0 && Now < ExpiresAt)) return false;
		InOutAim = Point;
		return true;
	}

private:
	int32 LastRevision = 0;
	double NextSampleAt = 0.0;
	double ExpiresAt = -1.0;
	FVector Point = FVector::ZeroVector;
};