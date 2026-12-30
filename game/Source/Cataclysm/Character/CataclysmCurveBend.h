// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"

/**
 * A FOUR-LEGGED CREATURE BENDS AND LEANS INTO A CURVE: the head first, the hips last. A clip knows only the way straight ahead; how
 * fast the creature turns only the game knows. Drawing only. The numbers are those of `into_a_curve` in `tools/models/hound_rig.py`,
 * which its film was made with, and the bones are the Hellhounds'.
 *
 * No pose in here, only the angles: `FCataclysmCreatureAnimInstanceProxy` turns the bones by them.
 */
struct FCataclysmCurveBend
{
	/** A bone, by how many degrees it turns for each 100 degrees a second, and how much later than the head it does. */
	struct FPart
	{
		const TCHAR* Bone;
		float Degrees;
		float LaterSeconds;
	};

	/** From the hips to the head, so that each is turned after the one it hangs on. */
	static constexpr int32 Count = 6;
	static constexpr FPart Parts[Count] = {
		{TEXT("loin"), 1.0f, 0.12f},   {TEXT("waist"), 1.5f, 0.10f},  {TEXT("chest"), 2.0f, 0.07f},
		{TEXT("neck_1"), 2.0f, 0.04f}, {TEXT("neck_2"), 2.0f, 0.02f}, {TEXT("head"), 3.5f, 0.0f},
	};
	static constexpr float AllDegrees = 12.0f;
	static constexpr float MostDegrees = 30.0f;

	static constexpr float LeanDegreesEach = 3.2f;
	static constexpr float LeanLaterSeconds = 0.06f;
	static constexpr float MostLeanDegrees = 8.0f;

	/** How slowly the measured turning is followed, or it would jerk at each change of the way: 4 fifths of a change within 0.1 s. */
	static constexpr float FollowsSeconds = 0.06f;
	/** How long bending comes up and goes away, as one movement changes into the next. */
	static constexpr float ComesUpSeconds = 0.14f;

	/** In each frame: which way the creature looks now, and whether what it plays is one that bends. */
	void Watch(float YawDegrees, float Seconds, bool bBends)
	{
		if (Seconds <= UE_SMALL_NUMBER)
		{
			return;
		}
		// AFTER A PAUSE IT BEGINS ANEW. Nobody calls this while the creature stands or bites and no bend is left to be seen, and how far it turned in
		// all that time is not one frame's turn: its back would whip aside as it runs on.
		if (Share <= 0.0f)
		{
			bWatching = false;
			Rate = 0.0f;
			Were.Reset();
		}
		const float Turns = bWatching ? FMath::FindDeltaAngleDegrees(LastYaw, YawDegrees) / Seconds : 0.0f;
		bWatching = true;
		LastYaw = YawDegrees;
		Share = FMath::Clamp(Share + (bBends ? Seconds : -Seconds) / ComesUpSeconds, 0.0f, 1.0f);
		Rate += (Turns - Rate) * (1.0f - FMath::Exp(-Seconds / FollowsSeconds));
		Clock += Seconds;
		Were.Add({Clock, Rate});
		// ONE OLDER THAN THE LATEST BONE ASKS FOR is kept, to work out what lay between.
		while (Were.Num() > 2 && Were[1].X < Clock - Parts[0].LaterSeconds)
		{
			Were.RemoveAt(0, EAllowShrinking::No);
		}
	}

	bool IsSeen() const { return Share > 0.0f && Were.Num() > 0; }

	/** How far a bone is turned over the one above it, in degrees; above nought to its right, as the game's yaw. */
	float Degrees(int32 Part) const
	{
		const float Most = MostDegrees * Parts[Part].Degrees / AllDegrees;
		return Share * FMath::Clamp(Parts[Part].Degrees * RateAgo(Parts[Part].LaterSeconds) / 100.0f, -Most, Most);
	}

	/** How far the whole creature leans over the floor under it, in degrees; above nought to its right. */
	float LeanDegrees() const
	{
		return Share * FMath::Clamp(LeanDegreesEach * RateAgo(LeanLaterSeconds) / 100.0f, -MostLeanDegrees, MostLeanDegrees);
	}

private:
	/** How fast it turned so many seconds ago, in degrees a second. */
	float RateAgo(float Seconds) const
	{
		const double Then = Clock - Seconds;
		for (int32 Index = Were.Num() - 1; Index > 0; --Index)
		{
			if (Were[Index - 1].X <= Then)
			{
				const double Between = FMath::Clamp((Then - Were[Index - 1].X) / FMath::Max(Were[Index].X - Were[Index - 1].X, UE_SMALL_NUMBER), 0.0, 1.0);
				return static_cast<float>(FMath::Lerp(Were[Index - 1].Y, Were[Index].Y, Between));
			}
		}
		return Were.Num() ? static_cast<float>(Were[0].Y) : 0.0f;
	}

	/** The second and how fast it turned then. */
	TArray<FVector2d, TInlineAllocator<16>> Were;
	double Clock = 0.0;
	float Rate = 0.0f;
	float LastYaw = 0.0f;
	float Share = 0.0f;
	bool bWatching = false;
};
