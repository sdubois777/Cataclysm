// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Math/RandomStream.h"

class ACataclysmProjectile;
class AActor;
class UStaticMesh;

/**
 * The arrow a falling bolt or arrow is drawn as: the Medieval Weapons pack's projectile arrow, ruled by the coordinating
 * session on 2026-12-14 because its folder is already packaged (`DirectoriesToAlwaysCook`).
 *
 * NOT IN `ACataclysmProjectile`, which every projectile skill fires through and so may name no art-pack content
 * (tools/tests/test_projectile_art.py, `test_no_mesh_is_baked_into_the_generic_projectile`). A caller that wants the
 * arrow asks for it here and passes it to `ACataclysmProjectile::FallOnto`.
 */
struct CATACLYSM_API FCataclysmFallingArrow
{
	static const TCHAR* MeshPath;

	/** `MeshPath` loaded, or null where the pack is absent (every worktree): the shot's glow is then drawn alone. */
	static UStaticMesh* Mesh();

	// ---- MASSED VOLLEYS (falling projectiles, part 2 of 3) ----
	//
	// HOW MANY ARROWS EACH VOLLEY DRAWS: judgements of the approved plan of 2026-12-14 (ruling d), for the owner's eyes
	// in the package. A FIXED NUMBER, NOT ONE PER SHOOTER: what is drawn says where it lands, and the damage is each
	// attack's own, dealt by its own timer as before.

	/** The War squad's Volley: over its one 4 m circle. */
	static constexpr int32 SquadVolleyArrows = 8;

	/** The Warlord's Volley: over each of its two quarters of the sand. */
	static constexpr int32 WarlordVolleyArrowsPerQuarter = 16;

	/** A Siege Standard salvo: over each of its two quarters. */
	static constexpr int32 SalvoArrowsPerQuarter = 12;

	/** Kingsfall: over all the sand off the centre stone, a quarter of them over each quarter. */
	static constexpr int32 KingsfallArrows = 32;

	/**
	 * AT MOST THIS MANY FALLING ARROWS PER CASTER AT ONCE, the plan's own cap (section D): the Warlord's Volley, two
	 * quarters of sixteen, is the most any one caster draws. `Rain` drops the points past it.
	 */
	static constexpr int32 MostFallingPerCaster = 32;

	static_assert(SquadVolleyArrows <= MostFallingPerCaster && 2 * WarlordVolleyArrowsPerQuarter <= MostFallingPerCaster
					  && 2 * SalvoArrowsPerQuarter <= MostFallingPerCaster && KingsfallArrows <= MostFallingPerCaster,
				  "no one volley may be clipped by the per-caster cap on its own");
	static_assert(KingsfallArrows % 4 == 0, "Kingsfall's arrows are shared evenly over the four quarters");

	/** How big a volley's arrow is drawn: the width the model is scaled to (`ACataclysmProjectile::FallOnto`). */
	static constexpr float VolleyArrowDrawnRadiusCm = 60.0f;

	/**
	 * ONE ARROW FALLING ONTO EACH OF `Points`, landing in `Seconds`: the model alone, no glow (`FallOnto`'s `bGlows`),
	 * pointing along its fall, owned by `Source`. Each starts on the side of its point toward `FromWhere`, where it is
	 * shot from. STRIKES NOTHING: the volley deals its own damage when it lands.
	 *
	 * CAPPED: no more than `MostFallingPerCaster` of `Source`'s falling shots at once, counting those already falling
	 * (`FallingOwnedBy`); the points past the cap are dropped, the last first.
	 *
	 * @param OutFalling the shots, added to; a caller holds them to take them away if its attack is called off
	 * @return how many were made
	 */
	static int32 Rain(AActor* Source, const TArray<FVector>& Points, const FVector& FromWhere, float Seconds,
					  TArray<TWeakObjectPtr<ACataclysmProjectile>>& OutFalling);

	/** How many shots that are only seen `Caster` owns that have not yet landed. */
	static int32 FallingOwnedBy(const AActor* Caster);

	/** Destroys each of `Falling` that is still there, and empties it: an attack called off before it lands. */
	static void TakeAway(TArray<TWeakObjectPtr<ACataclysmProjectile>>& Falling);

	/**
	 * `Count` POINTS SPREAD OVER A CIRCLE of `RadiusCm` round `Centre`, each `SpreadPoint` scaled to it. The same every
	 * time, so a test can be exact.
	 */
	static TArray<FVector> SpreadInCircle(const FVector& Centre, float RadiusCm, int32 Count);

	/**
	 * POINT `Index` OF `Count` IN A CIRCLE OF RADIUS ONE: the sunflower spread, the golden angle times `Index` round and
	 * `sqrt((Index + 0.5) / Count)` out, so it covers the circle evenly with no rows; then moved a little by `Stream`
	 * (`SpreadJitterOfAShare`, `SpreadJitterRadians`), so it does not look laid out by hand. Never past the rim.
	 */
	static FVector2D SpreadPoint(int32 Index, int32 Count, FRandomStream& Stream);

	/**
	 * THE SPREAD'S SEED: every spread starts its stream here, so the same volley lands its arrows in the same places
	 * every time and a test can be exact. A judgement of the coordinating session, 2026-12-14: a seeded jitter rather
	 * than a perfectly even spread.
	 */
	static constexpr int32 SpreadSeed = 20261214;

	/** How far a point may move out or in: this share of the step between one point and the next, either way. */
	static constexpr float SpreadJitterOfAShare = 0.4f;

	/** How far a point may turn round the centre, either way, in radians: about 14 degrees. */
	static constexpr float SpreadJitterRadians = 0.25f;
};
