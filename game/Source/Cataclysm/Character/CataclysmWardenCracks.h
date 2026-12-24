// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"

/**
 * The rules of the cracks the Abyssal Warden leaves in the floor as a boss: how many lie open, which of them a roar breaks
 * open, and whether a roar leaves the player a way out. `docs/Cataclysm_GDD_v2.md`, "The bosses of the last floors",
 * 2026-12-23. Plain arithmetic on the floor plane, so a test can ask it about many random layouts without a world.
 */
struct CATACLYSM_API FCataclysmWardenCracks
{
	/** A fifth closes the oldest. */
	static constexpr int32 MostOpen = 4;

	/** What a roar strikes round each crack it breaks open. */
	static constexpr float RadiusCm = 300.0f;

	/** The slowest class's walk, and the time the telegraph rule gives a player to notice a warning. */
	static constexpr float SlowestWalkCmPerSecond = 350.0f;
	static constexpr float NoticeSeconds = 0.4f;

	/** A way out is looked for in this many directions, a step at a time. */
	static constexpr int32 Directions = 16;
	static constexpr float StepCm = 50.0f;

	/** Kept between the player's body and the edge of a circle, so a way out is not one of a centimetre. */
	static constexpr float MarginCm = 5.0f;

	/** A roar about to be let loose, and who has to get away from it. */
	struct FRoar
	{
		FVector2D Ring = FVector2D::ZeroVector;
		float RingRadiusCm = 0.0f;
		float WarningSeconds = 0.0f;
		FVector2D Player = FVector2D::ZeroVector;
		float PlayerRadiusCm = 0.0f;

		/** Nobody walks through the one that roars. */
		float RoarersRadiusCm = 0.0f;
	};

	/** How far the slowest class walks in a warning of that length. */
	static float WalkCm(float WarningSeconds);

	/**
	 * Whether the player can walk straight to a place outside the ring and outside every one of these cracks' circles before
	 * the roar lands. `bIsFloor` answers for a point of the floor plane; the player's whole body is kept on floor.
	 */
	static bool HasAWayOut(const FRoar& Roar, const TArray<FVector2D>& Cracks, TFunctionRef<bool(const FVector2D&)> bIsFloor);

	/**
	 * Which cracks the roar breaks open: all of them, less those that would close the last way out, the nearest to the player
	 * first. Unset where the ring alone leaves no way out, and then it must not roar.
	 */
	static TOptional<TArray<int32>> ThatBreakOpen(const FRoar& Roar, const TArray<FVector2D>& Cracks,
												  TFunctionRef<bool(const FVector2D&)> bIsFloor);
};
