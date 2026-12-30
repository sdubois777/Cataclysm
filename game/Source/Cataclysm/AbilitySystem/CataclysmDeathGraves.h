// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "AbilitySystem/CataclysmDeathSign.h"

class UDecalComponent;

/**
 * THOSE OF DEATH'S SIGNS THAT ARE MANY PIECES OR HANG ON A BODY: what comes out of a grave, and what grows over one (`docs/Skill_Looks.md`, Death's
 * Greataxe; approved by the owner on 2026-12-23). Each function shows one, and answers null while its files are not here yet. NOUGHT SECONDS STAYS
 * until it is closed.
 */
struct CATACLYSM_API FCataclysmDeathGraves
{
	/** Large old bones round the neck. Pulled tight, they fly toward `PulledTo`. */
	static ACataclysmModelLook* StringRound(const AActor& User, const AActor& Wearer, float Seconds, const FVector* PulledTo = nullptr);

	/** A field of dead grass from the feet of whoever stands at `At` as far as a swing reaches, `HalfDegrees` to each side of `Toward`. It shoots up, unless it
	 *  stands already. */
	static ACataclysmModelLook* GrassBefore(const AActor& User, const FVector& At, const FVector& Toward, float ReachCm, float HalfDegrees, float TallCm, float Seconds,
											bool bStandsAlready = false);
	/** The same all round a place, for a stubble. */
	static ACataclysmModelLook* GrassOn(const AActor& User, const FVector& At, float RadiusCm, float TallCm, float Seconds, const FCataclysmModelHold& Holds = {});
	/** The axe goes through it from now on, from the right to the left. */
	static void Mow(ACataclysmModelLook& Grass);

	/** A rusted chain out of a grave to a hand. */
	static ACataclysmModelLook* ChainFrom(const AActor& User, const FVector& Grave, const FVector& Hand, float Seconds);
	/** A chain or a grey rope from a body to the hand that drags it, with a bone hook in that body. It is hauled `HauledCm` toward the hand from
	 *  0.26 to 0.8 seconds, as the chain out of a grave is. */
	static ACataclysmModelLook* HookedOn(const AActor& User, const FVector& Body, const FVector& Hand, float Seconds, bool bRope);
	/** How far the material hauls a chain or a rope. */
	static constexpr float HauledCm = 46.0f;

	/** Coffins that lean out of the walls of a pit this wide, toward its middle, and broken lids at its edge. */
	static ACataclysmModelLook* CoffinsRound(const AActor& User, const FVector& Middle, float RadiusCm, float Seconds, const FCataclysmModelHold& Holds = {});

	/** A rusted bell at the throat. */
	static ACataclysmModelLook* BellOn(const AActor& User, USkeletalMeshComponent& Body, float Seconds);

	/** Torn black earth on the floor, longer toward `Toward`: a grave, WITHOUT DEPTH. `bFrozen` is ground frozen black, round. `bBrokeOpen` has a crumbled edge and no straight side. */
	static ACataclysmModelLook* Earth(const AActor& User, const FVector& At, const FVector& Toward, float LongCm, float WideCm, bool bFrozen, float Seconds,
									  const FCataclysmModelHold& Holds = {}, bool bBrokeOpen = false);

	/** A round patch frozen black without rime, a pale light deep in its cracks: ground that rots whoever stands on it and slows nobody.
	 *  `bWide` for one of six meters and more: other cracks, which do not repeat, and half the light. */
	static ACataclysmModelLook* DeadEarth(const AActor& User, const FVector& At, float WideCm, float Seconds, bool bWide = false);

	/**
	 * Broken black earth along the edge of a pit that HAS depth, some of it out over the pit, and nothing in the middle. `LongCm` and `WideCm` are the pit's
	 * own (`tools/death_ground_pictures.py`): as wide as long is round.
	 */
	static ACataclysmModelLook* BrokenRim(const AActor& User, const FVector& At, const FVector& Toward, float LongCm, float WideCm, float Seconds,
										  const FCataclysmModelHold& Holds = {});

	/** A small heap of black earth. It falls flat as it ends. */
	static ACataclysmModelLook* Heap(const AActor& User, const FVector& At, float WideCm, float Seconds, const FCataclysmModelHold& Holds = {});

	/** A torn grey banner on a rusted spear behind the shoulders of whoever carries it. */
	static ACataclysmModelLook* BannerOn(const AActor& User, const AActor& Carrier, float Seconds);

	/**
	 * THE FLOOR LOSES ITS COLOUR this far round a body, and goes along with it; round `At` when there is none. A decal so thin that it lies on the
	 * floor and not on whoever stands there. Null without its material. `LetTheFloorBe` lets it go and removes it.
	 */
	static UDecalComponent* GreyFloor(UWorld& World, USceneComponent* Under, const FVector& At, float RadiusCm);
	static void LetTheFloorBe(UDecalComponent& Floor);
	/** Half the decal's width for a radius of 1. The material is told the same number. */
	static constexpr float FloorReach = 1.05f;

	/** How long the axe takes from one side of the grass to the other. `NS_Death_Swath` runs as fast. */
	static constexpr float MowsInSeconds = 0.12f;
	/** Never more tufts than this at once in one field. */
	static constexpr int32 MostTufts = 150;
	/** How many tufts a field of so many square metres has. */
	static int32 TuftsFor(double SquareMetres);
	static constexpr float StubbleCm = 9.0f;
	/** The colour parameter of the grass that says when the axe begins, and how high the stubble stands. */
	static const FName Mown;
};
