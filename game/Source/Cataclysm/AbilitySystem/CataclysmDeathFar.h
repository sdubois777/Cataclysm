// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "AbilitySystem/CataclysmDeathSign.h"

class ACataclysmDeathShown;
class UStaticMeshComponent;

/**
 * WHAT DEATH'S SPEAR AND CROSSBOW STRIKE WITH FROM FAR: a spearhead on vertebrae, a blade of bone, coffin nails and bolts, grave candles and frost (`docs/Skill_Looks.md`,
 * "Death"; approved by the owner on 2026-12-23). As `FCataclysmDeathGrips`: each function shows one, answers null while its files are not here yet, and NOUGHT SECONDS
 * STAYS until it is closed.
 */
struct CATACLYSM_API FCataclysmDeathFar
{
	/** Old vertebrae push out of the end of a held spear, with a spearhead at their own end. As far from that spear's point as `LongCm`, or shorter for the stump of the short grip. */
	static ACataclysmModelLook* ReachOutOf(const AActor& User, UStaticMeshComponent& Spear, float LongCm);

	/**
	 * The blade mows once over the arc before a place, its point as far as `ReachCm`.
	 *
	 * @param HalfDegrees  half the angle it goes through, from the right to the left; 180 is once round
	 */
	static ACataclysmModelLook* ReaperMows(const AActor& User, const FVector& At, const FVector& Toward, float ReachCm, float HalfDegrees);
	static constexpr float ReaperSeconds = 0.95f;

	/** A nail in an enemy from the side of `From`, and with the first and the third of them a broken coffin board. It stays until it is closed, and then falls. */
	static ACataclysmModelLook* NailIn(const AActor& User, const AActor& Enemy, const FVector& From, int32 Which);

	/** What flies on a shot: a black bolt, or a coffin nail. Its own way round is the shot's. */
	static ACataclysmModelLook* BoltOn(const AActor& User, USceneComponent& Shot, bool bNail);

	/** So many grave candles in uneven groups round a place, no farther from it than 260 cm. THEY STAND ON THE FLOOR and turn with nobody. */
	static ACataclysmModelLook* CandlesRound(const AActor& User, const FVector& Middle, int32 HowMany);
	/** So many of them are out, and the last went now. */
	static void CandlesOut(ACataclysmModelLook& Candles, int32 HowMany);
	/** Where one of them stands, on the floor's own height as `Middle` has it, and how high its flame is. */
	static FVector CandleStands(const FVector& Middle, int32 Which, int32 HowMany);
	static constexpr int32 MostCandles = 24;

	/** Dirty frost in crooked streaks outward from a place. */
	static ACataclysmModelLook* FrostFrom(const AActor& User, const FVector& Middle, float RadiusCm, float Seconds);
	/** One jagged seam of it from one place to another. */
	static ACataclysmModelLook* SeamOf(const AActor& User, const FVector& From, const FVector& To, float WideCm, float Seconds);

	/** Old ribs snap up out of the floor along a line, to each side of it by turns. */
	static ACataclysmModelLook* RibsAlong(const AActor& User, const FVector& From, const FVector& To, float ToEachSideCm, float Seconds);

	/** A copy of the held spear stands slanting in the floor at a place, its butt toward `Back`, for as long as `Shown` lives. Null with no weapon in the hand. */
	static UStaticMeshComponent* SpearStandsIn(ACataclysmDeathShown& Shown, const UStaticMeshComponent& Held, const FVector& At, const FVector& Back);

	/** The parameter that `CandlesOut` sets. */
	static const FName Out;
};
