// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "CataclysmTelegraphMarker.generated.h"

class UMaterialInstanceDynamic;
class UMaterialInterface;
class UStaticMesh;
class UStaticMeshComponent;

/**
 * The patch of ground an enemy's attack is about to land on, drawn while it
 * winds up and taken away when it lands.
 *
 * WHAT IT IS FOR. The design's wind-up rule is
 *
 *     Wind-up seconds = 0.4 + Radius / 3.5
 *
 * where 0.4 is a reaction allowance and 3.5 metres per second is the slowest
 * class's walk speed. That formula is a promise that the player can see an area
 * and walk out of it in time. Until this existed nothing in the project drew any
 * area at all, so the promise was being kept on the timing side and broken on
 * the seeing side: the player had to judge a three and a half metre radius from
 * an animation. Issue #396.
 *
 * IT IS DRAWN FROM THE ABILITY'S OWN NUMBERS AND NEVER AUTHORED SEPARATELY.
 * FCataclysmEnemyAbility carries the radius the marker uses and the ability's
 * own code uses the same figure, so the two cannot disagree. A marker that
 * showed a different circle from the one that hurts would be worse than no
 * marker, because the player would have learnt to trust it.
 *
 * TWO SHAPES, BECAUSE THE DESIGN HAS TWO. A Strike marks a circle around the
 * creature. A Projectile marks the lane it will fly down: a rectangle of width
 * twice the projectile's radius, running from the creature to where the shot
 * was aimed. Aura and Movement are also telegraphed shapes in
 * sim/cataclysm_sim/enemy_abilities.py and no enemy in the project has either
 * yet, so neither is built here.
 *
 * THE SHAPES ARE ENGINE CONTENT, THE MATERIAL IS OURS. The meshes are
 * /Engine/BasicShapes, exactly as the placeholder bodies on the player, the
 * enemies and the projectiles are: a flattened cylinder for a circle and a
 * flattened cube for a lane. The material is `/Game/Effects/M_TelegraphMarker`,
 * built by `tools/generate_telegraph_material.py`.
 *
 * IT IS UNLIT, AND THAT IS THE POINT OF HAVING ONE. Until issue #539 there was
 * no material at all, so both shapes took the engine default, which is lit. A
 * lit warning gets darker exactly when the world does, and the design commits to
 * a deliberately dark world in which the player has to see and dodge these
 * shapes. Section XIII of docs/Cataclysm_GDD_v2.md states the telegraph's
 * contrast against each of the eight Cataclysm themes, and those figures are
 * only true of the game if the shape's brightness comes from its own material.
 *
 * An earlier version of this comment said a material would be the repository's
 * first authored art asset and argued against one on that basis. That stopped
 * being true: game/Content already holds animation and DataTable assets, and
 * .gitattributes already routes .uasset to Git LFS.
 *
 * FOUR COLOURS, BECAUSE NO ONE COLOUR SURVIVES BOTH EXTREMES. Death and Void are
 * built on black and Celestial is gold and white, so a colour bright enough to
 * read on the first disappears into the second. Three opaque rings carry it
 * between them: the red ring carries the dark environments, the near-black rim
 * carries the bright ones, and the light inner line carries War's mid grey and
 * Demonic's lava. Measured across all eight themes the worst case is 3.92:1,
 * above the 3:1 accessibility threshold. The fourth colour is the see-through
 * fill, which carries none of that.
 *
 * An earlier version of this comment described a cyan fill, said there were two
 * tones, and quoted 3.22:1. All three were left behind by issue #543, which
 * replaced the cyan with red #FF3020 and added the third ring.
 *
 * THE FILL SWEEPS, AND THAT IS WHAT IT IS FOR. The design calls a telegraph "a
 * hard-edged geometric shape ... with a fill that sweeps as the wind-up runs
 * out", so the interior is how a player reads time-to-impact without watching
 * the creature. It grows from the middle of a circle, or from the caster's end
 * of a lane, and reaches the edge as the attack lands. Issue #544.
 *
 * NO PER-FRAME WORK IS DONE FOR IT. The marker sets a start time and a duration
 * on the fill's material once, when it is created, and the material works out
 * how far through the wind-up it is. See tools/generate_telegraph_material.py
 * for the arithmetic.
 */
UCLASS()
class CATACLYSM_API ACataclysmTelegraphMarker : public AActor
{
	GENERATED_BODY()

public:
	ACataclysmTelegraphMarker();

	/**
	 * A marker smaller than this is not drawn at all, in centimetres.
	 *
	 * ONE METRE, AND IT IS A DESIGN RULE RATHER THAN A TIDINESS ONE. The Attack
	 * Telegraphs subsection of the design document says a marker smaller than a
	 * metre "is smaller than the creature standing in it, so there is nowhere to
	 * walk". SMALLEST_USEFUL_MARKER_METRES in
	 * sim/cataclysm_sim/enemy_abilities.py holds the same figure and
	 * tools/tests/test_telegraph_markers.py pins the two together.
	 *
	 * The Brute's ordinary slam is the case this exists for: it reaches 0.9
	 * metres, so it draws nothing and is read off the creature instead.
	 */
	static constexpr float SmallestUsefulRadiusCm = 100.0f;

	/** How thick the drawn patch is, in centimetres. Enough to be visible on the
	 *  floor without standing up far enough to read as an object. */
	static constexpr float MarkerThicknessCm = 4.0f;

	/** How many steps under the fill a circle's lowest band lies: its dark edge (`BuildCircleBand`). */
	static constexpr int32 LowestBandStepsDown = 3;

	/**
	 * How high over the floor the top of a marker's lowest piece is: a circle's dark edge, 1.6 cm. A marker stands
	 * `CataclysmEffectPlacement::LiftCm` over the floor, a band is `MarkerThicknessCm` thick round its own middle,
	 * and each step down lowers it by a fifth of that. A cone's and a reach area's flat pieces lie at the lift
	 * itself. What the floor draws as a mark stays under `CataclysmEffectPlacement::FloorMarksStayUnderCm`.
	 */
	static constexpr float LowestPieceOverTheFloorCm =
		2.0f + MarkerThicknessCm * 0.5f - MarkerThicknessCm * 0.2f * LowestBandStepsDown;

	/**
	 * The three ring widths, in centimetres, outermost first. Their sum is how
	 * far the marker's decoration extends past the area that actually hurts.
	 *
	 * WHY THERE ARE THREE RINGS AND NOT ONE. No single colour stays readable
	 * against all eight Cataclysm environments, because Death and Void are built
	 * on black while Celestial is gold and white. Measured against the extreme of
	 * each theme, the red ring alone reaches only 2.47:1 at worst and the
	 * near-black rim alone is worse; **together with a light inner line the worst
	 * case is 3.92:1**, above the 3:1 accessibility threshold for a graphical
	 * object that is not text.
	 *
	 * Which ring is doing the work changes with the ground. The near-black rim
	 * carries Celestial and Chaos, the light line carries War's mid grey and
	 * Demonic's lava, and the red ring carries the dark environments.
	 *
	 * THE WIDTHS ARE A JUDGEMENT, not a derivation. They total 18 cm against a
	 * smallest drawn marker of one metre radius. They are deliberately not scaled
	 * with the marker: a ring is meant to be seen at a constant thickness, and
	 * one that grew with the shape would be a band rather than an edge on a
	 * boss's six metre circle.
	 */
	static constexpr float RimDarkCm = 6.0f;
	static constexpr float RimBrightCm = 8.0f;
	static constexpr float RimLightCm = 4.0f;

	/** How far the rings reach past the area that hurts, in centimetres. */
	static constexpr float OutlineThicknessCm = RimDarkCm + RimBrightCm + RimLightCm;

	/**
	 * The four colours, as sRGB hex, matching section XIII of
	 * docs/Cataclysm_GDD_v2.md.
	 *
	 * KEPT AS HEX RATHER THAN AS LINEAR FLOATS so they can be read against the
	 * design document without conversion. FLinearColor::FromSRGBColor does the
	 * conversion where they are used, because a material parameter is linear.
	 *
	 * tools/tests/test_every_cataclysm_has_a_visual_theme.py holds the same
	 * values against the design document, so a change in one place that is not
	 * made in the other fails rather than going unnoticed.
	 */
	static const TCHAR* const DesignedOutlineHex;
	static const TCHAR* const DesignedRingHex;
	static const TCHAR* const DesignedInnerHex;

	/** The innermost band, which covers exactly the ground that hurts. The same
	 *  colour as the ring, drawn see-through. */
	static const TCHAR* const DesignedFillHex;

	/**
	 * How opaque the moving band is.
	 *
	 * WHY IT IS NOT 1. The project owner reported on 2026-08-13 that a fully
	 * opaque marker "is really solid", so the marked ground is tinted rather
	 * than covered and the floor still reads through it.
	 *
	 * IT IS BACK AT 0.35 AFTER A BRIEF 0.6, and the reason is worth keeping.
	 * The floor's texture disappearing under a marker was never caused by this
	 * figure. It was caused by the light line below being a solid disc rather
	 * than a line, which covered the whole marked area opaquely; see the
	 * comment on DrawAsRing. With that fixed, 0.35 tints real floor.
	 *
	 *     Cataclysm.Telegraph.FillOpacity 0.5
	 *
	 * IT CARRIES NONE OF THE READABILITY, and that is why it is free to be
	 * light. A translucent band's contrast against the ground beneath it falls
	 * toward 1:1 as it fades -- at 0.25 over War's steel grey it is 1.54:1 -- so
	 * it could never have been the thing the guarantee rested on. The three
	 * opaque rings carry it.
	 */
	static constexpr float DesignedFillOpacity = 0.35f;

	/**
	 * How much of the shape the fill covers behind the sweep's leading edge, as
	 * a fraction. 1 is everything, so the fill is a disc that grows.
	 *
	 * IT WAS BRIEFLY A NARROW BAND and the project owner rejected that on
	 * 2026-08-14: "we already had it before with the previous version, you had
	 * the expanding fill". A growing disc says how much ground is already
	 * committed; a band only says where the edge is.
	 */
	static constexpr float FillCoversEverythingBehindTheEdge = 1.0f;

	/**
	 * Draw a circle on the ground and take it away after Seconds.
	 *
	 * @param Caster    whose attack it warns of; becomes the actor's owner
	 * @param Centre    the middle of the circle. Drawn on the floor under it,
	 *   found by `CataclysmEffectPlacement::OnTheFloor`, and at its own height
	 *   only where no floor is found; the same for a lane's middle. Issue #2863:
	 *   this said "at the height it is drawn at" until a reading of the code
	 *   found that a centre under raised ground, such as the exit stairs, was
	 *   drawn inside it
	 * @param RadiusCm  the ability's own radius
	 * @param Seconds   the ability's wind-up
	 * @param bWarnsOfAnAttack  false for a circle that shows something else, the Psyker's window of extra damage for
	 *   example: it is drawn the same and announces no warning, so it makes no warning sound
	 * @return the marker, or null if it was refused. It is refused for a radius
	 *   below SmallestUsefulRadiusCm, for a wind-up that is not positive, and
	 *   for no caster or no world -- all of which mean there is nothing useful
	 *   to draw rather than that something failed.
	 */
	static ACataclysmTelegraphMarker* ShowCircle(AActor* Caster,
												 const FVector& Centre,
												 float RadiusCm, float Seconds,
												 bool bWarnsOfAnAttack = true);

	/**
	 * Draw the lane from Start to End and take it away after Seconds.
	 *
	 * IT RUNS TO WHERE THE SHOT WAS AIMED, NOT TO THE ABILITY'S MAXIMUM RANGE.
	 * ACataclysmProjectile::Fire sets RemainingRangeCm from the distance between
	 * the two points it is given, so a projectile stops where it was aimed. A
	 * marker drawn out to the ability's full range would cover ground that
	 * nothing is going to happen on, which teaches the player to distrust it.
	 *
	 * @param HalfWidthCm  the projectile's own radius, so the lane is exactly as
	 *   wide as the thing that will travel down it
	 * @param bWarnsOfAnAttack  as `ShowCircle`'s
	 */
	static ACataclysmTelegraphMarker* ShowLine(AActor* Caster,
											   const FVector& Start,
											   const FVector& End,
											   float HalfWidthCm, float Seconds,
											   bool bWarnsOfAnAttack = true);

	/** The narrowest lane `ShowNarrowLine` draws, to either side of its middle: 80 cm in all. */
	static constexpr float SmallestLaneHalfWidthCm = 40.0f;

	/**
	 * The same for a lane that is narrower than two metres on purpose, for an attack that draws its own warning. THE RULE OF
	 * ONE METRE IS ABOUT GROUND WITH NOWHERE TO WALK, a small circle round a creature; out of a narrow lane one steps aside.
	 * `ShowLine` keeps that rule, because a brain relies on it to draw nothing for a small shot. 2026-12-24.
	 */
	static ACataclysmTelegraphMarker* ShowNarrowLine(AActor* Caster, const FVector& Start, const FVector& End, float HalfWidthCm,
													 float Seconds, bool bWarnsOfAnAttack = true);

	/**
	 * Draw a cone: the ground a sweep of `AngleDegrees` and `RadiusCm` covers, from `Apex` toward `Facing`, and take it
	 * away after `Seconds`. **A cone is drawn as a cone**, so the player is not told to leave ground nothing strikes:
	 * a 120 degree sweep drawn as a full circle marks two thirds more ground than it hits. Issue #3037, slice S4, for
	 * the Psyker's Mind Lash. Refused as `ShowCircle` is, and for an angle not between 0 and 360 or no facing.
	 *
	 * @param Facing  the direction the sweep's middle points; only its floor-plane part is read
	 */
	static ACataclysmTelegraphMarker* ShowCone(AActor* Caster, const FVector& Apex, const FVector& Facing,
											   float RadiusCm, float AngleDegrees, float Seconds);

	/**
	 * Draw a ring of `RadiusCm` on the floor under `Centre` that stays until it is taken away: the edge of an aura that
	 * is always on, not a wind-up. Its outline and inner line are the telegraph's, so it keeps their contrast on every
	 * ground; its middle ring is `ColourHex` rather than the telegraph's red, so it is not read as an attack about to
	 * land; and it has no fill, so the ground inside it is left alone. No lifespan: the caller moves it with
	 * `SetActorLocation` and takes it away with `Dismiss`. Refused as `ShowCircle` is, below one metre. Ruled by the coordinating session on 2026-12-05
	 * for the Psyker's Psychic Pressure, which drew nothing.
	 *
	 * @param ColourHex  sRGB hex, no leading hash, for the middle ring
	 */
	static ACataclysmTelegraphMarker* ShowAuraRing(AActor* Caster, const FVector& Centre, float RadiusCm,
												   const TCHAR* ColourHex);

	/**
	 * Draw ground that is hurting now, and keep it drawn until it is taken away: a circle of `RadiusCm` round `Start`
	 * when `End` is `Start`, otherwise a lane `RadiusCm` either side of the line from `Start` to `End`. It is drawn
	 * with `M_HazardGround` in `Colour` and nothing else: no outline, no ring, no smoke (see `HazardIntensity`); where
	 * that material is missing, its outline and inner line are the telegraph's,
	 * its middle ring is `Colour`, and its fill is `Colour` at `DesignedFillOpacity`, drawn whole from the first frame
	 * rather than swept, because the damage is already there. No lifespan: `ACataclysmGroundZone` shows one for each zone that can hurt the player and takes it
	 * away when the zone ends. Ruled by the coordinating session on 2026-12-12, after the owner found the Death boss's
	 * Soulfall ground drew nothing they could see in the packaged game: "There's no effect in place showing that I
	 * shouldn't stand somewhere."
	 *
	 * NOT REFUSED BELOW `SmallestUsefulRadiusCm`, unlike a wind-up's marker: ground that hurts is drawn whatever its size.
	 * Refused for a radius that is not positive, and for no owner or no world.
	 *
	 * @param Owner   the zone it marks, so nothing that clears a creature's own markers takes it away
	 * @param Colour  the zone's damage type's primary colour, linear, from `UCataclysmElementVisuals::ColoursFor`
	 */
	static ACataclysmTelegraphMarker* ShowGroundHazard(AActor* Owner, const FVector& Start, const FVector& End,
													   float RadiusCm, const FLinearColor& Colour);

	/**
	 * The same for a wedge of ground: `AngleDegrees` wide and `RadiusCm` long from `Apex` toward `Facing`. Built for the
	 * Void Nexus's Erase, 2026-12-21. Refused where `ShowCone` refuses, which draws the warning before it.
	 */
	static ACataclysmTelegraphMarker* ShowWedgeHazard(AActor* Owner, const FVector& Apex, const FVector& Facing,
													  float RadiusCm, float AngleDegrees, const FLinearColor& Colour);

	/**
	 * Draw the ground an attack from `Centre` reaches, and nothing beyond it: ray `i` of the N in `ReachByRayCm` runs
	 * at i/N of a turn from +X and ends `ReachByRayCm[i]` out, so the floor a wall or a pillar shelters is left
	 * unmarked. Built for the Psyker's Psychic Nova, 2026-12-05, on the owner's ruling that a telegraph must not
	 * cover floor the attack cannot hit. Its three outline bands are strips along its edge, drawn whole from the first
	 * frame; its fill sweeps out from the middle over `Seconds`. Refused for fewer than 3 rays or no ray as long as
	 * `SmallestUsefulRadiusCm`.
	 *
	 * @param InnerRadiusCm  ground within this of `Centre` is left unmarked, and an outline drawn round it: the Warlord's
	 *                       Kingsfall, whose army does not fire on the centre stone (slice L4, ruling K4). Nought, the
	 *                       default, marks from the middle, as every reach area did before it.
	 */
	static ACataclysmTelegraphMarker* ShowReach(AActor* Caster, const FVector& Centre, const TArray<float>& ReachByRayCm,
												float Seconds, float InnerRadiusCm = 0.0f);

	/** Redraws a reach area with new distances, the same number of rays, as when a pillar breaks. @return whether it
	 *  redrew */
	bool SetReach(const TArray<float>& NewReachByRayCm);

	/** Whether `Where` lies inside the reach area as drawn: within the distance the two rays either side of it give,
	 *  interpolated by angle, and not inside its inner radius. Read by tests. */
	bool ReachAreaCovers(const FVector& Where) const;

	/**
	 * THE MOMENT THE ATTACK IT WARNED OF LANDS, for a reach area or a cone: ITS FILL GOES AT ONCE, the bright line of
	 * its edge is painted in `ColourHex`, and it is taken away `Seconds` from now. What the blow does to the ground is
	 * the caller's to show (the Warlord throws up stone chips and dust).
	 *
	 * UNTIL 2026-12-30 THE FILL WAS PAINTED WHOLE in that colour at 70% for 0.4 s: two quarters of the Warlord's arena
	 * turned flat pale yellow, over floor, burning ground and pits alike, like paper laid on them. The owner,
	 * 2026-12-27, of that fight: "the telegraph textures were tearing and weird looking".
	 *
	 * @return false, and nothing changed, for any other marker, for a time that is not positive, for no colour, or
	 *         with no material to paint with
	 */
	bool ShowItLanded(const TCHAR* ColourHex, float Seconds);

	/** The colour `ShowItLanded` painted the edge's bright line in, sRGB hex; empty until it lands. Read by tests. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Telegraph")
	FString LandedColourHex;

	/** Whether its fill is drawn: not once it has landed. Read by tests. */
	bool IsFillShown() const;

	/**
	 * Repaints a plain circle's middle ring and its sweeping fill in `Colour`. Its dark outline and light inner line
	 * keep the telegraph's colours, so the circle keeps their contrast on every floor. Built for a bone pyre's blast,
	 * drawn in its damage type's colour: the coordinating session's ruling of 2026-12-12, after the owner died to a
	 * Funeral Pyre explosion that had drawn nothing. SINCE 2026-12-24 ONLY FOR A PYRE THAT IS NOT AN ENEMY'S: a circle
	 * that says an enemy's blow lands here is red everywhere.
	 *
	 * THE FILL'S SWEEP STARTS AGAIN FROM NOW and runs for the wind-up the circle was drawn with, so call it in the
	 * frame `ShowCircle` drew the circle, or the fill will still be sweeping when the marker's lifespan ends.
	 *
	 * @return false, and nothing changed, for any marker but a plain circle, or with no material to paint with
	 */
	bool PaintWarningIn(const FLinearColor& Colour);

	/**
	 * Draws this marker under whatever is drawn on the floor at a higher sort priority than `SortPriority`; every marker is
	 * drawn at 0 until this moves it. Built for the Void Nexus's Devour, 2026-12-21, whose mark covers the whole floor of
	 * its room and must not cover the lit seals, where it hits nobody.
	 */
	void DrawAtPriority(int32 SortPriority);

	/** How strongly its inside is filled, as a share of every other warning's: of several that strike in turn, the next is the strongest. Its edge stays. */
	void FillAtShare(float Share);
	float FilledAtShare = 1.0f;

	/** The floor under it burns instead (`ACataclysmBurningFloor`): nothing of the marker itself is seen any more, and it goes on marking the ground. */
	void LeaveItToTheFire();

	/** What ground that hurts is drawn with; null for every other marker. Read by tests. */
	const class UDecalComponent* GetHazardPicture() const { return HazardPicture; }

	/** A reach area's distance along each ray; empty for every other marker. Read by tests. */
	TArray<float> ReachByRayCm;

	/** A reach area's unmarked middle, `ShowReach`'s `InnerRadiusCm`; nought for every other. Read by tests. */
	float ReachInnerRadiusCm = 0.0f;

	/** Whether this marks a reach area (`ShowReach`). */
	bool IsReachArea() const { return ReachByRayCm.Num() > 0; }

	/** Whether this is an aura's permanent ring (`ShowAuraRing`). Read by tests. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Telegraph")
	bool bIsAuraRing = false;

	/**
	 * Whether this warns of an attack that has not landed yet. False for an aura's ring, for ground that is hurting now, and
	 * for a circle or a lane drawn with `bWarnsOfAnAttack` false. Read by `AnAttackOfIsMarked`.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Telegraph")
	bool bIsAnAttacksWarning = false;

	/**
	 * Whether a warning of an attack of `Creature`'s own is on the ground now, whoever drew it: its brain, the creature
	 * itself or a modifier it carries. For Never Lets Go (2026-12-22), "unless it is preparing an attack marked on the
	 * ground". A lobbed shot's circle stays until the shot lands, so it answers true until then.
	 */
	static bool AnAttackOfIsMarked(const AActor* Creature);

	/** An aura ring's middle colour, sRGB hex; empty for every other marker. Read by tests. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Telegraph")
	FString AuraColourHex;

	/** Whether this marks ground that is hurting now (`ShowGroundHazard`). Read by tests. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Telegraph")
	bool bIsGroundHazard = false;

	/** A ground hazard's middle ring and fill colour, linear; black for every other marker. Read by tests. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Telegraph")
	FLinearColor HazardColour = FLinearColor::Black;

	/**
	 * THE GROUND HAZARD'S LOOK, AND EVERY NUMBER IN IT IN THIS ONE BLOCK, so the owner's feedback moves each in one
	 * edit. Ruled by the coordinating session on 2026-12-12, after the owner played the flat fill and said ".... well
	 * it looks awful. They're just blue circles on the ground, no effects or anything.": the fill is replaced by
	 * `M_HazardGround` (built by tools/generate_hazard_ground_material.py), a pattern scrolling in two directions and
	 * faded toward the edge.
	 *
	 * CHANGED THE SAME DAY after the owner played that first build, which also had a thin bright ring in the material,
	 * the telegraph's dark outline band round it, and a tinted smoke: "These look a little better, but I think we can
	 * get rid of the rings on the outside and make them a bit easier to see". In the owner's screenshot the pale blue
	 * pattern was faint on the light grey graveyard floor and strong on a darker band of floor, and the smoke was beige.
	 * So the ring and the outline band are gone, the pattern is stronger and holds to within a tenth of the edge, the
	 * colour is darker and more saturated where the pattern is dim, and the smoke is gone: the smoke system's colour is
	 * a curve the game cannot retint in a packaged build (docs/DECISIONS.md). Each reason below is a judgement, labelled as one.
	 *
	 * CHANGED ON 2026-12-23: the pattern was a bought pack's flames and is now our own. AND ON 2026-12-24, by the coordinating
	 * session after the first pictures, in which it was a flat film of colour: the STONE ITSELF is burnt, frozen or rotten and
	 * broken into pieces that do not lie equally high; the glow is only deep in the cracks; the outer edge is broken off
	 * unevenly and closed all round; and Demonic's is dark orange, never the red of the warnings.
	 *
	 * Material (its parameters are documented in the generator):
	 *   HazardIntensity 1.3     the type's colour times so much as emissive where a crack is hottest. Unlit and above one, so
	 *                           the cracks glow on a dark floor whatever the room's light. At 4 they were white.
	 *                           ElementVisuals' EmissiveMultiplier is 1 in every row and still unread.
	 *   HazardDimIntensity 0.3  how brightly the broken stone is drawn. BELOW ONE ON PURPOSE: it darkens a light floor
	 *                           rather than lightening it, which is what a pale colour on a light floor needs to be seen.
	 *   HazardSaturation 1.5    the colour pushed half as far again from its own grey, before its glow is made paler again
	 *                           where it is hottest.
	 *   HazardOpacity 0.96      how much of the floor the broken stone hides. The first build's 0.45 was faint and the 0.75
	 *                           after it let the floor's own joints through, so that it looked like a film.
	 *   HazardFloor 0.45        the least the heat in a crack can fall to, as a fraction of its most, before it is squared. How bright a crack
	 *                           shines follows from it: about a third shines, the rest is dark and some run out.
	 *   HazardGain 3            pushes the product of the two sliding noises, which is mostly dark, up to full heat in about a third.
	 *   HazardPanSpeed 0.08     widths of the picture a second: the heat wanders in the cracks, which stand still.
	 *   HazardTileCm 200        the picture covers 2 m of floor, so a 1 m patch shows a few plates and a 7 m one many. Its
	 *                           cracks are then 2 to 4 cm wide.
	 *   HazardUnevenCm 28       how far inside the true edge the stone can be broken off, and never more than a fifth of the
	 *                           way to the middle. NEVER OUTSIDE IT. A wedge of ground is not broken off.
	 */
	static constexpr float HazardIntensity = 1.3f;
	static constexpr float HazardDimIntensity = 0.3f;
	static constexpr float HazardSaturation = 1.5f;
	static constexpr float HazardOpacity = 0.96f;
	static constexpr float HazardFloor = 0.45f;
	static constexpr float HazardGain = 3.0f;
	static constexpr float HazardPanSpeed = 0.08f;
	static constexpr float HazardTileCm = 200.0f;
	static constexpr float HazardUnevenCm = 28.0f;
	/** Thin, so that it lies on the floor and not on legs. */
	static constexpr float HazardHalfThicknessCm = 10.0f;

	/** The material the look is drawn with. It can be pointed elsewhere for one session with
	 *  `Cataclysm.HazardGround.Material`, which is how a test makes it missing. */
	static const TCHAR* const HazardMaterialPath;
	/** The same look as a picture on the floor, which is what is seen. The other is for a game in which this one is not ready. */
	static const TCHAR* const HazardFloorMaterialPath;

	/**
	 * Whether this ground hazard is drawn with `M_HazardGround`. FALSE WHEN THE MATERIAL COULD NOT BE LOADED, and then
	 * it is drawn as it was before the look existed -- the outline, the type's ring, the inner line and the flat fill
	 * -- and the log names the missing asset once. False for every other marker. Read by tests.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Telegraph")
	bool bHazardDrawnWithItsOwnMaterial = false;

	/** The degrees of arc one triangle of a cone covers. 24 triangles for a 120 degree cone. */
	static constexpr float ConeDegreesPerTriangle = 5.0f;

	/**
	 * Take it away now.
	 *
	 * Called when the attack lands and when a wind-up is abandoned. Safe on a
	 * marker that has already gone.
	 */
	void Dismiss();

	/**
	 * Sets `Paint`, an instance of `/Game/Effects/M_TelegraphMarker`, to draw its whole mesh at the opacity it is
	 * given, whatever the world clock reads. Safe on null.
	 *
	 * EVERY MESH DRAWN WITH THE MARKER MATERIAL THAT IS NOT A SWEEPING FILL NEEDS THIS. Since issue #552 the material
	 * multiplies the opacity by a band test, drawn only where `Where >= Progress - SweepBand`
	 * (`tools/generate_telegraph_material.py`). Left at its defaults -- no sweep, no band, a start time of nought --
	 * `Progress` is 1 once the world clock passes a ten-thousandth of a second and `Where` is 0, so the test fails and
	 * the mesh is drawn fully transparent. An automation test's world clock reads nought, which is why a test that
	 * counted a mesh as shown passed while the game drew nothing: Demonic Guide's footprints, which the owner never
	 * saw (2026-12-02). A band of 2, past the whole of `Where`'s range of 0 to 1, keeps the test clear of rounding.
	 */
	static void DrawWhole(UMaterialInstanceDynamic* Paint);

	/**
	 * Sets `Band` to draw only the outermost `WidthCm` of a disc of `BandRadiusCm` on the engine's cylinder: a ring,
	 * shown from the first frame, whatever the world clock reads. The rings of a circle's warning are drawn this way,
	 * so the ground inside them is left alone: drawn whole, a disc under the see-through fill covered the floor's
	 * texture (issue #544).
	 * Safe on null, and does nothing for a radius or width that is not positive.
	 */
	static void DrawAsRing(UMaterialInstanceDynamic* Band, float BandRadiusCm, float WidthCm);

	/** How wide it is, in centimetres. Its radius when round, half its width
	 *  when it is a lane. Read by tests. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Telegraph")
	float RadiusCm = 0.0f;

	/** How long the lane is, in centimetres. Zero for a circle, which is what
	 *  tells the two apart. Read by tests. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Telegraph")
	float LengthCm = 0.0f;

	/**
	 * The wind-up this marker was drawn for, in seconds. How long the fill has
	 * to sweep from the middle to the edge.
	 *
	 * HELD RATHER THAN READ BACK OFF THE ACTOR'S LIFESPAN, which is set to the
	 * same figure. The lifespan is a second guarantee that a marker goes away
	 * even if nothing dismisses it, so it is free to change independently; the
	 * sweep needs the ability's stated wind-up and should not silently start
	 * following a safety net instead.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Telegraph")
	float WindUpSeconds = 0.0f;

	/** Whether this marks a lane rather than a circle. Read by tests. */
	UFUNCTION(BlueprintPure, Category = "Cataclysm|Telegraph")
	bool IsLane() const { return LengthCm > 0.0f; }

	/** The cone's whole angle in degrees; zero for a circle or a lane, which is what tells a cone apart. Read by
	 *  tests. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Telegraph")
	float AngleDegrees = 0.0f;

	/** Whether this marks a cone. Read by tests. */
	UFUNCTION(BlueprintPure, Category = "Cataclysm|Telegraph")
	bool IsCone() const { return AngleDegrees > 0.0f; }

	/** The cone's fill, a fan of triangles in centimetres around the apex; empty unless this is a cone. Read by
	 *  tests. */
	class UProceduralMeshComponent* GetConePatch() const { return ConePatch; }

	/** The innermost band, covering the ground that hurts. Read by tests, which
	 *  check what it is coloured with, how opaque it is, and that the material
	 *  it uses is unlit. */
	UStaticMeshComponent* GetPatch() const { return Patch; }

	/**
	 * The three outline bands this marker's shape is drawn with, outermost first: near-black, bright, light. A circle's
	 * are its hollowed discs, the three below; a lane's, a cone's and a reach area's are strips along their edge. Read
	 * by tests.
	 */
	TArray<class UMeshComponent*> GetOutlineBands() const;

	/** A circle's outermost, near-black ring. Read by tests. */
	UStaticMeshComponent* GetEdge() const { return Edge; }

	/** A circle's bright ring between the two. Read by tests. */
	UStaticMeshComponent* GetRing() const { return Ring; }

	/** A circle's light line just outside the fill. Read by tests. */
	UStaticMeshComponent* GetInner() const { return Inner; }

protected:
	/**
	 * The drawn patch.
	 *
	 * NO COLLISION, and that is not an optimisation. A marker is a warning about
	 * what is going to happen, not a thing in the world: one that blocked
	 * movement would stop the player walking out of the very area it is telling
	 * them to leave, and one that swept for overlaps could be hit by the attack
	 * it is warning about.
	 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Cataclysm|Telegraph")
	TObjectPtr<UStaticMeshComponent> Patch;

	/**
	 * The near-black rim, drawn as the same shape a little larger and a little
	 * lower so the fill sits on top of it.
	 *
	 * A SECOND MESH RATHER THAN A RING IN THE MATERIAL. Drawing the rim in the
	 * material means reading the shape's own texture coordinates, and the two
	 * meshes here map theirs differently -- a cylinder's cap is radial, a cube's
	 * face is not -- so one material could not draw a rim on both without a
	 * branch per shape. A second component costs one draw call and works on
	 * anything.
	 *
	 * NO COLLISION, for the reason the fill has none.
	 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Cataclysm|Telegraph")
	TObjectPtr<UStaticMeshComponent> Edge;

	/** The bright ring, inside the near-black one. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Cataclysm|Telegraph")
	TObjectPtr<UStaticMeshComponent> Ring;

	/** The light line, inside the bright ring and immediately outside the fill.
	 *  It is what keeps the marker readable on mid-grey and on lava, where the
	 *  other two rings are both close to the ground's own brightness. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Cataclysm|Telegraph")
	TObjectPtr<UStaticMeshComponent> Inner;

	/**
	 * The unlit material both components are drawn with, found in the
	 * constructor.
	 *
	 * A missing material is not fatal, and is handled the way a missing mesh is:
	 * the marker still spawns, still measures and still goes away on time. It
	 * falls back to the engine default, which is lit -- so it is visible in the
	 * editor and wrong in exactly the way issue #539 describes, rather than
	 * invisible.
	 */
	UPROPERTY()
	TObjectPtr<UMaterialInterface> MarkerMaterial;

	/**
	 * Give one ring its mesh, its size and its height.
	 *
	 * @param BandRadiusCm  the ring's outer radius. What shows of it is the
	 *   difference between this and the next ring in, because each smaller disc
	 *   sits on top of it.
	 * @param StepsDown  how many steps below the fill this sits, so the four
	 *   discs stack in the right order rather than fighting over one depth.
	 */
	void BuildCircleBand(UStaticMeshComponent* Component, float BandRadiusCm,
						 int32 StepsDown);

	/** Whether the outline is drawn as strips along the edge, as it is for every shape but a circle. */
	bool OutlineIsStrips() const { return IsLane() || IsCone() || IsReachArea(); }

	/**
	 * The corners of a lane's or a cone's edge moved out by `GrowByCm` on every side, in centimetres around the marker
	 * and in the order of a growing angle. A cone's first corner is its apex, moved back so its straight sides move
	 * out by that much too. Empty for any other shape.
	 */
	TArray<FVector2D> EdgeGrownBy(float GrowByCm) const;

	/** Builds a lane's or a cone's three outline bands as strips round `EdgeGrownBy`, flat at `HeightCm` above the
	 *  marker. */
	void BuildOutlineStrips(float HeightCm) const;

	/** The fill sized to a circle of `InRadiusCm` and the three bands round it. Sets `RadiusCm`; does not colour. */
	void ShapeAsCircle(float InRadiusCm);

	/** Paints a ground hazard with `M_HazardGround`, or returns false, having painted nothing, if it is missing. */
	bool PaintTheHazard();

	/** What ground that hurts is drawn with: laid ON the floor, so that whatever a skill opens or burns there lies over it. */
	UPROPERTY()
	TObjectPtr<class UDecalComponent> HazardPicture;

	/** The mesh this marker's ground is drawn with: a cone's and a reach area's is their own fan. */
	class UMeshComponent* FillMesh() const;

	/** The fill sized to a lane `InLengthCm` long and `HalfWidthCm` either side, and the three bands round it, on a
	 *  marker already rotated along the lane and placed at its middle. Sets `RadiusCm` and `LengthCm`; does not
	 *  colour. */
	void ShapeAsLane(float InLengthCm, float HalfWidthCm);

	/** Set the colour and opacity on all four bands. Called once per marker,
	 *  after the meshes and scales are set. */
	void ApplyColours();

	/**
	 * Tell the fill's material where the sweep starts, how far it has to go,
	 * when it began and how long it has. Called once, by ApplyColours.
	 *
	 * ON THE FILL AND ON NOTHING ELSE. The three rings say where the danger is
	 * and have to be visible from the first frame; only the interior says how
	 * much time is left. A circle's rings are given `DrawAsRing` and every other
	 * shape's strips `DrawWhole`; a mesh given neither is drawn fully transparent
	 * once the world clock runs.
	 */
	void ApplySweep(UMaterialInstanceDynamic* Fill) const;

	/**
	 * The two engine shapes a marker is drawn with, found in the constructor.
	 *
	 * BOTH FOUND THERE AND NEITHER LATER, and that is a constraint of the engine
	 * rather than a preference. ConstructorHelpers::FObjectFinderOptional::Get
	 * calls CheckIfIsInConstructor, so reaching for the lane mesh from inside the
	 * static ShowLine below would assert. Held as members instead, so the lookup
	 * happens once when the class default object is built.
	 *
	 * A missing mesh is not fatal. The marker still spawns, still measures, and
	 * still goes away on time; it is simply invisible, exactly as the placeholder
	 * bodies elsewhere in this project handle the same case.
	 */
	UPROPERTY()
	TObjectPtr<UStaticMesh> CircleMesh;

	UPROPERTY()
	TObjectPtr<UStaticMesh> LaneMesh;

	/** A cone's or a reach area's fill; then the three outline bands of every shape but a circle, in the order of the
	 *  circle's. */
	UPROPERTY(VisibleAnywhere, Category = "Cataclysm|Telegraph")
	TObjectPtr<class UProceduralMeshComponent> ConePatch;

	UPROPERTY(VisibleAnywhere, Category = "Cataclysm|Telegraph")
	TObjectPtr<class UProceduralMeshComponent> ConeEdge;

	UPROPERTY(VisibleAnywhere, Category = "Cataclysm|Telegraph")
	TObjectPtr<class UProceduralMeshComponent> ConeRing;

	UPROPERTY(VisibleAnywhere, Category = "Cataclysm|Telegraph")
	TObjectPtr<class UProceduralMeshComponent> ConeInner;

	/** Fills `ConePatch` with a fan of triangles: this marker's cone, from its apex. */
	void BuildConeFill() const;

	/**
	 * Fills `Component` with a part of a reach area, at the marker's own height: the whole fan from the middle out to
	 * each ray's reach when `bWholeFan`, or else the outline band from `FromCm` to `ToCm` past each ray's reach, and as
	 * far inside an unmarked middle's edge.
	 */
	void BuildReachBand(class UProceduralMeshComponent* Component, float FromCm, float ToCm, bool bWholeFan) const;
};
