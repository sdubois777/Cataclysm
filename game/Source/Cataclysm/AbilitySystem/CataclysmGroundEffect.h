// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "CataclysmGroundEffect.generated.h"

class AActor;
class UNiagaraComponent;

/**
 * What a patch of burning ground looks like.
 *
 * WHAT THIS FILLS, AND IT DREW NOTHING WHATSOEVER. `ACataclysmGroundZone`'s own
 * header said so plainly: "NO MESH AND NO PARTICLE EFFECT. This project has no
 * art content at all... so the zone is invisible and its effect is the only
 * evidence it is there." That was written before any effect existed and it has
 * been true ever since. Eight of the sixteen designed Demonic skills leave one
 * of these -- Molten Cleave drags a line of molten slag, Infernal Plunge leaves
 * a pool of lava, Pyroclasm sets the ground burning -- and a player could stand
 * in any of them and see nothing at all.
 *
 * IT IS ALSO WHAT A STOMP IS. The project owner said on 2026-08-22 that "the
 * big stomps and ring aoes are still nothing". A round zone drawn with an
 * expanding ring at its edge is the stomp; the ring is `NS_Impact_Ground`'s
 * primary shape and it stops exactly where the damage stops. Issue #811.
 *
 * A ZONE IS A CAPSULE AND NOT ALWAYS A CIRCLE, which is why this takes two
 * ends. `ACataclysmGroundZone::IsLong` is true when they differ, and a long one
 * is drawn as a row of copies along the segment rather than as one circle at
 * the middle. A circle at the middle of Emberhurl's twelve metre flight path
 * would tell the player the safe ground is dangerous and the dangerous ground is
 * safe, which is worse than drawing nothing.
 */
UCLASS()
class CATACLYSM_API UCataclysmGroundEffect : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	/** The system built for this, answering issue #811. */
	static const TCHAR* SystemAssetPath;

	/**
	 * The effect of its own that ground of this damage type is drawn with, or null for `SystemAssetPath`. Demonic ground
	 * since 2026-12-22: small flames that burn for as long as it does, where the shared one shows a wave as it begins and
	 * then nothing. The other types follow with their Cataclysm.
	 */
	static const TCHAR* OwnSystemPathFor(FName DamageType);

	/** The radius those are made for, in centimetres. */
	static constexpr float OwnRadiusCm = 200.0f;

	/**
	 * The user parameters this class writes. Bare names without the `User.`
	 * prefix, which Niagara adds itself, and taken from
	 * CataclysmEffectParameterNames so there is one spelling of each in the
	 * whole project.
	 *
	 * A PARAMETER THE SYSTEM DOES NOT EXPOSE IS IGNORED IN SILENCE -- no
	 * warning, no error, no effect.
	 * `Cataclysm.Effects.GroundZoneExposesTheStandardParameterBlock` is what
	 * notices.
	 */
	static const FName ElementColourParameter;
	static const FName ElementColourDarkParameter;
	static const FName ScaleParameter;
	static const FName DurationParameter;

	/**
	 * What `User.Scale` is set to for a zone of this radius.
	 *
	 * THE RING MESH REACHES ONE METRE AT SCALE ONE, measured from its own
	 * bounds: `SM_VFX_Cyl_In_Out_Floor_01` is a flat disc 200 centimetres
	 * across. So dividing the radius by 100 makes the drawn ring stop exactly
	 * where the damage stops, which is the whole job of this effect -- a player
	 * decides where to stand by looking at it.
	 *
	 * CLAMPED AT BOTH ENDS, AND THE BOUNDS ARE GUARDS RATHER THAN DESIGN, as
	 * `UCataclysmStrikeEffect::ScaleFor`'s are and with its upper figure. It was
	 * 12 metres until 2026-12-21, and the Carrion Feast altar's 15 metre circle
	 * was drawn at 12.
	 *
	 * SEPARATE AND STATIC SO A TEST CAN REACH IT, because issue #559 records
	 * that no test here can observe the spawn itself.
	 */
	static float ScaleFor(float RadiusCm);

	/** The smallest and largest `User.Scale` a zone may ask for. */
	static constexpr float MinimumScale = 0.5f;
	static constexpr float MaximumScale = 100.0f;

	/**
	 * How many copies cover a zone of this length end to end.
	 *
	 * ONE FOR A ROUND ZONE. A length of zero is a circle and needs a single
	 * copy at its centre.
	 *
	 * ENOUGH THAT NEIGHBOURS OVERLAP FOR A LONG ONE. Copies are spread evenly
	 * from one end to the other, so `Count - 1` gaps span the length and each
	 * gap must be no wider than the diameter or the drawn patch has holes in it
	 * that still deal damage.
	 *
	 * CAPPED, AND THE CAP IS A COST DECISION RATHER THAN A DESIGN ONE. Each copy
	 * is a Niagara component with a mesh renderer, and nothing has measured what
	 * they cost -- issue #547. `MostCopies` is what stops a very long, very
	 * narrow zone from asking for dozens. A zone that hits the cap is drawn with
	 * gaps, which is why the cap is high enough that no designed zone reaches
	 * it. The test's example is a twelve metre line one metre in radius, which
	 * asks for four; it is an example and not any one skill's figure.
	 */
	static int32 HowManyAlong(float LengthCm, float RadiusCm);

	/** The most copies one zone may draw. */
	static constexpr int32 MostCopies = 8;

	/**
	 * Which of the eight damage types to draw a skill's own ground in, or None.
	 * Issue #818.
	 *
	 * THE OWNER FIRST, THEN THE SKILL, which is the shape
	 * `UCataclysmStrikeEffect::DamageTypeFor` established and
	 * `UCataclysmProjectileEffect::DamageTypeFor` and
	 * `UCataclysmCastEffect::DamageTypeFor` followed. An enemy's own type is what
	 * its hits are resisted as, so a creature casting a player's skill -- the
	 * Corrupted Stalker holding a player's build -- still has its ground drawn in
	 * its own type, as before. A player's hits carry no type at all, so the
	 * skill's own `Element.*` tag is what colours a player's ground.
	 *
	 * ONLY THE COLOUR. The answer goes to `ACataclysmGroundZone::DrawnAsType` and
	 * never to `ACataclysmGroundZone::DamageType`: "only an enemy's damage is
	 * typed" (2026-08-12, `UCataclysmSkillEffects::DamageTypeOf`) is unchanged, so
	 * a player's ground still deals untyped damage.
	 *
	 * @param Owner         who leaves the ground
	 * @param SkillElement  the skill's own `Element.*` tag, from
	 *                      `UCataclysmSkillTemplate::ElementTag()`. An invalid
	 *                      tag means the skill names no damage type.
	 */
	static FName DamageTypeFor(const AActor* Owner, const FGameplayTag& SkillElement);

	/**
	 * How many times a zone has asked to be drawn since the editor started.
	 *
	 * IT EXISTS BECAUSE NO TEST IN THIS PROJECT CAN SEE A NIAGARA SPAWN. The
	 * automation command passes `-nullrhi` and Niagara refuses to create a
	 * component when `FApp::CanEverRender()` is false, so `PlayFor` can spawn
	 * nothing and there is nothing to assert about. Issue #559.
	 *
	 * WITHOUT IT THE WHOLE THING COULD BE DELETED FROM THE CALL CHAIN AND THE
	 * SUITE WOULD STAY GREEN. `Cataclysm.Effects.EveryGroundZoneAsksToBeDrawn`
	 * spawns a real zone and reads this.
	 */
	static int32 TimesAsked;

	/**
	 * What the last ask was given, recorded beside the counter above.
	 *
	 * A COUNTER CANNOT TELL A DRAWN ZONE FROM ONE ASKED FOR WITH EVERY NUMBER
	 * ZEROED, and issue #1153 was exactly that: every patch of burning ground in
	 * the game asked to be drawn with a radius of zero, a far end at the world
	 * origin and no duration, because `ACataclysmGroundZone::SpawnAlong` set
	 * those properties on the lines after `SpawnActor`, which runs `BeginPlay`
	 * before it returns. `TimesAsked` went up every time and no test could see
	 * anything wrong.
	 *
	 * FOR THE SAME REASON `TimesAsked` EXISTS. Under `-nullrhi` no Niagara
	 * component is created, so what the caller asked for is the only thing left
	 * to look at. Issue #559.
	 *
	 * `Cataclysm.Effects.AGroundZoneIsDrawnWithItsOwnSizeAndDuration` reads
	 * these. They are for tests and nothing in the game reads them.
	 */
	static FVector LastStart;
	static FVector LastFarEnd;
	static float LastRadiusCm;
	static float LastDuration;

	/**
	 * Where the last drawing's first and last copies were put, which since issue
	 * #2863 is not where they were asked for. Each copy is put on the floor under
	 * it by `CataclysmEffectPlacement::OnTheFloor`: a zone placed at a character's
	 * capsule centre had its ring drawn at waist height, and one placed under the
	 * exit stairs, or at a creature's floor under a target standing higher, had
	 * it drawn inside the ground.
	 *
	 * SEPARATE FROM `LastStart` AND `LastFarEnd` ABOVE, which keep meaning what was
	 * ASKED for: several tests compare those with the zone's own location, and the
	 * zone's location did not move.
	 *
	 * WORKED OUT BEFORE THE SYSTEM IS LOADED, AND THE SPAWNS USE THE SAME FIGURES.
	 * Under `-nullrhi` nothing is spawned, and a worktree without Git LFS has no
	 * asset to load, so a figure recorded after either would never be recorded in
	 * a test. Recorded from the same array the spawns read, so the figure a test
	 * reads is the place a copy is drawn. With one copy, both are that copy.
	 * `Cataclysm.EffectPlacement.AGroundZoneIsDrawnOnTheFloorUnderIt` reads these.
	 */
	static FVector LastDrawnStart;
	static FVector LastDrawnFarEnd;

	/**
	 * Which element's colours the last drawing was asked for. Issues #1820 and
	 * #41.
	 *
	 * THE FIFTH OF THESE AND ADDED FOR THE SAME REASON AS THE OTHER FOUR. The
	 * automation command passes `-nullrhi`, so no Niagara component is ever made
	 * and nothing about a drawing is observable except what was asked for. Until
	 * this existed a patch's colour was the one thing `PlayFor` is told that no
	 * test could read back, so a rule drawing two kinds of patch in one colour
	 * would pass every test there was.
	 *
	 * NAMED AFTER THE TWO THAT ALREADY EXIST RATHER THAN AFTER THE FOUR BESIDE
	 * IT. `UCataclysmCastEffect` and `UCataclysmImpactEffect` have each carried a
	 * `LastDamageTypeAsked` since issue #803 and its comment gives this same
	 * reason in the same words. One idea under two names would mean a reader
	 * grepping for either found two of the three places.
	 *
	 * SET IT BACK TO NAME_None BEFORE THE ACT YOU MEAN TO MEASURE.
	 * `CataclysmEffectColourTests.cpp` does that with its sibling, and without it
	 * a test reads whatever ran before it and can pass having measured nothing.
	 */
	static FName LastDamageTypeAsked;

	/**
	 * Draws a zone.
	 *
	 * @param WorldContextObject anything with a world. The zone itself, normally.
	 * @param Start        the near end, which is the zone actor's own location.
	 * @param FarEnd       the far end. Equal to Start for a round zone.
	 * @param RadiusCm     the radius when round, the half width when long.
	 * @param Duration     how many seconds the zone burns for.
	 * @param DamageType   the leaf of the owner's `Element.*` tag, or NAME_None.
	 *
	 * Returns the components it spawned, which is empty in every automation
	 * test and whenever the effect type's scalability refuses them.
	 *
	 * IT RETURNED A COUNT UNTIL ISSUE #1660, and a count is not enough to end
	 * them with. A caller cut short rather than finishing its own life has to
	 * be able to say which drawings were its own.
	 *
	 * THE COMPONENTS ARE NOT ATTACHED TO THE ZONE and they clean themselves up.
	 * A ground zone ends by `SetLifeSpan` destroying the actor, and a component
	 * attached to it would be destroyed at the same instant -- the fire would
	 * vanish rather than burn out. They are spawned unattached with
	 * `bAutoDestroy` so each finishes its own life.
	 */
	static TArray<TWeakObjectPtr<UNiagaraComponent>> PlayFor(
		const UObject* WorldContextObject, const FVector& Start,
		const FVector& FarEnd, float RadiusCm, float Duration,
		FName DamageType, const TCHAR* InPlaceOfItsOwn = nullptr);

	/**
	 * End drawings a caller asked for, before they would end themselves.
	 *
	 * WHY THIS EXISTS AT ALL. The components above are spawned unattached and
	 * destroy themselves after the time they were given, which is right for a
	 * patch that finishes its own life -- the fire burns out rather than
	 * vanishing. It is wrong for a patch cut short, because the components do
	 * not know that happened and go on drawing where the patch used to be. On a
	 * floor change that is a place with nothing in it. Issue #1660.
	 *
	 * IT TAKES WEAK POINTERS BECAUSE THE CALLER DOES NOT OWN THEM. The engine
	 * outers each component to the world settings actor and each destroys
	 * itself, so one may already be gone. That is the ordinary case rather than
	 * an error, and a raw pointer would dangle every time a drawing finished on
	 * its own schedule.
	 *
	 * @return how many were still there to end
	 */
	static int32 EndFor(const TArray<TWeakObjectPtr<UNiagaraComponent>>& Drawings);

	/**
	 * How many times a caller has asked for its drawings to end.
	 *
	 * FOR THE REASON `TimesAsked` EXISTS, AND IT IS THE SAME REASON. No test
	 * here can see a Niagara component, so it cannot see one end either. What a
	 * test can see is that the ask was made, and **the ask is the part that was
	 * missing**: before issue #1660 nothing ever decided to end these.
	 *
	 * COUNTED BEFORE ANYTHING CAN REFUSE, so an empty list still records that a
	 * caller decided to end its drawings. Under the automation run's -nullrhi
	 * the list is always empty, and the decision is still the thing under test.
	 */
	static int32 TimesEndAsked;

	/** How many drawings the last ask covered. Read by tests. */
	static int32 LastEndCount;
};
