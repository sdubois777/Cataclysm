// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "AbilitySystem/CataclysmDeathSign.h"

class ACharacter;
class UStaticMeshComponent;

/**
 * WHAT DEATH'S STAFF AND SWORD BRING FROM BELOW: arms of the dead, a lance of bone, the wraith's empty cloth and a blade's icicles (`docs/Skill_Looks.md`, "Death";
 * approved by the owner on 2026-12-23). As `FCataclysmDeathStones`: each function shows one, answers null while its files are not here yet, and NOUGHT SECONDS
 * STAYS until it is closed.
 */
struct CATACLYSM_API FCataclysmDeathBelow
{
	/**
	 * Arms of the dead shoot up all over a circle, each leaning toward the nearest of these legs; with nobody there toward its middle. FROM THE GAME'S CAMERA AN ARM
	 * THAT STANDS UPRIGHT SHOWS ONLY ITS HAND.
	 */
	static ACataclysmModelLook* ArmsReach(const AActor& User, const FVector& Middle, float RadiusCm, float Seconds, TConstArrayView<FVector> Legs = {});
	static constexpr float LeansAtLeastDegrees = 35.0f;
	static constexpr float LeansAtMostDegrees = 50.0f;
	/** How many a circle of this size has. */
	static int32 ArmsFor(float RadiusCm);
	static constexpr int32 MostArms = 24;

	/** Hands closed round an enemy's legs, `Hands` of them. They go with it. */
	static ACataclysmModelLook* HandsRoundTheLegs(const AActor& User, const ACharacter& Enemy);
	static constexpr int32 Hands = 3;

	/** How long each arm of a row is, where nobody asks for another length: the player's skill and the Walking Grave. */
	static constexpr float ArmsHighCm = 68.0f;

	/**
	 * A row of arms from one place to another, each of which swings over toward the next as what it holds comes by. `HighCm` is how long
	 * each arm is: a lane a player is fought in asks for less than the 68 cm of the player's own.
	 */
	static ACataclysmModelLook* ArmsPassOn(const AActor& User, const FVector& From, const FVector& To, float OverSeconds, float HighCm = ArmsHighCm);

	/** One length of the lance, out of the floor from `From` to `To`: three bones as thick as this, and thin ones out to the sides as far as it strikes. */
	static ACataclysmModelLook* LengthOfLance(const AActor& User, const FVector& From, const FVector& To, float StrikesToEachSideCm, float ThickCm, float Seconds);

	/** The black cloth in the shape of a wearer, hung on a body that goes along. `Speed` from 0 to 1. It falls where it is closed. */
	static ACataclysmModelLook* WraithOn(const AActor& User, USceneComponent& On, float HighCm, float Speed);

	/** Small graves tear open one after another from one place to another, within so many seconds, and shut again. */
	static ACataclysmModelLook* GravesRun(const AActor& User, const FVector& From, const FVector& To, float OverSeconds);

	/** A small black mouth of torn earth on a thing that is held, which looks along `Out`. For as long as it is not closed. */
	static ACataclysmModelLook* MouthOn(const AActor& User, USceneComponent& On, const FVector& At, const FVector& Along, const FVector& Out, float LongCm);

	/** Icicles along the blade that this body holds: rooted in the steel, they hang to the floor in every pose. `HangIcicles` says how many and how long. */
	static ACataclysmModelLook* IciclesOn(const ACharacter& Holder, UStaticMeshComponent& Blade);
	static void HangIcicles(ACataclysmModelLook& Row, int32 MoreOfThem, float NewestAtSeconds, float LongPercent);
	/** The first six are there at once; the model has room for so many more. */
	static constexpr int32 MostMoreIcicles = 6;

	/** The parameter of the icicles' material that `HangIcicles` sets. */
	static const FName More;
};
