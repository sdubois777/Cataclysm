// Copyright Stephen Dubois. All Rights Reserved.

#include "Character/CataclysmWardenCracks.h"

float FCataclysmWardenCracks::WalkCm(float WarningSeconds)
{
	return FMath::Max(0.0f, WarningSeconds - NoticeSeconds) * SlowestWalkCmPerSecond;
}

bool FCataclysmWardenCracks::HasAWayOut(const FRoar& Roar, const TArray<FVector2D>& Cracks,
										TFunctionRef<bool(const FVector2D&)> bIsFloor)
{
	const float Clear = Roar.PlayerRadiusCm + MarginCm;
	const auto IsSafe = [&](const FVector2D& At)
	{
		if (FVector2D::Distance(At, Roar.Ring) < Roar.RingRadiusCm + Clear)
		{
			return false;
		}
		return !Cracks.ContainsByPredicate(
			[&](const FVector2D& Crack) { return FVector2D::Distance(At, Crack) < RadiusCm + Clear; });
	};
	if (IsSafe(Roar.Player))
	{
		return true;
	}

	// THE BODY ON FLOOR AND NOT ITS MIDDLE ALONE, so a way along a wall is one the player fits through.
	const auto FitsAt = [&](const FVector2D& At)
	{
		const float Body = Roar.PlayerRadiusCm;
		return bIsFloor(At) && bIsFloor(At + FVector2D(Body, 0.0)) && bIsFloor(At - FVector2D(Body, 0.0))
			&& bIsFloor(At + FVector2D(0.0, Body)) && bIsFloor(At - FVector2D(0.0, Body));
	};
	const double StartsFromTheRoarer = FVector2D::Distance(Roar.Player, Roar.Ring);
	const double BodiesTouch = Roar.RoarersRadiusCm + Roar.PlayerRadiusCm;
	const float Walk = WalkCm(Roar.WarningSeconds);

	for (int32 Index = 0; Index < Directions; ++Index)
	{
		const double Angle = UE_DOUBLE_TWO_PI * Index / Directions;
		// FROM THE ROARER OUTWARD FIRST, so the shortest way out of the ring is always one of those tried.
		const FVector2D Away = StartsFromTheRoarer > UE_KINDA_SMALL_NUMBER
			? (Roar.Player - Roar.Ring) / StartsFromTheRoarer
			: FVector2D(1.0, 0.0);
		const FVector2D Along = Away.GetRotated(FMath::RadiansToDegrees(Angle));
		for (float Gone = StepCm;; Gone += StepCm)
		{
			const FVector2D At = Roar.Player + Along * FMath::Min(Gone, Walk);
			const double FromTheRoarer = FVector2D::Distance(At, Roar.Ring);
			if (!FitsAt(At) || (FromTheRoarer < BodiesTouch && FromTheRoarer < StartsFromTheRoarer))
			{
				break;
			}
			if (IsSafe(At))
			{
				return true;
			}
			if (Gone >= Walk)
			{
				break;
			}
		}
	}
	return false;
}

TOptional<TArray<int32>> FCataclysmWardenCracks::ThatBreakOpen(const FRoar& Roar, const TArray<FVector2D>& Cracks,
															  TFunctionRef<bool(const FVector2D&)> bIsFloor)
{
	TArray<int32> Opening;
	for (int32 Index = 0; Index < Cracks.Num(); ++Index)
	{
		Opening.Add(Index);
	}
	// FARTHEST FIRST, so the last of the list is the nearest to the player and the first to be left out.
	Opening.Sort([&](int32 A, int32 B)
	{
		return FVector2D::DistSquared(Cracks[A], Roar.Player) > FVector2D::DistSquared(Cracks[B], Roar.Player);
	});
	while (true)
	{
		TArray<FVector2D> Circles;
		for (const int32 Index : Opening)
		{
			Circles.Add(Cracks[Index]);
		}
		if (HasAWayOut(Roar, Circles, bIsFloor))
		{
			return Opening;
		}
		if (Opening.IsEmpty())
		{
			return TOptional<TArray<int32>>();
		}
		Opening.Pop();
	}
}
