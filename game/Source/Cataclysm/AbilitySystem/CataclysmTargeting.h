// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GenericTeamAgentInterface.h"
#include "CataclysmTargeting.generated.h"

class UAbilitySystemComponent;
class UWorld;

/**
 * Finding what a skill hits.
 *
 * NOTHING IN THIS PROJECT COULD DO THIS BEFORE. There was no trace, no overlap
 * and no target selection anywhere in game/Source/, so every ability could spend
 * mana and start a cooldown and could not touch anything. That is why issue #37
 * is not "sixteen ActivateAbility bodies": the layer they all stand on had to be
 * built first, and building it once is what makes the templates shared.
 *
 * THE GEOMETRY IS SEPARATE FROM THE WORLD QUERY, deliberately. IsInCone and
 * IsInLine take numbers and can be tested exhaustively without spawning
 * anything; the Find functions do a world overlap and then filter with them. It
 * is the same split as UCataclysmDamageCalculation, and for the same reason: the
 * part most likely to be subtly wrong is the arithmetic.
 *
 * WHAT COUNTS AS AN ENEMY IS THREE SEPARATE QUESTIONS, and keeping them apart is
 * the point. First, can this actor hold damage at all -- does it have an ability
 * system component? That is what makes scenery not a target. Second, is it
 * already dead? Third, which side is it on? `UCataclysmTeams` answers the last
 * and nothing here duplicates it, so an ally is found by asking for a different
 * attitude rather than by a second copy of the search.
 *
 * THE DEAD QUESTION WAS ADDED LAST, by issue #570, and it was measured rather
 * than anticipated: a play session recorded fifty-six attacks landing on a
 * player already at zero health, each dealing exactly nothing, because nothing
 * a creature could ask told it the target was finished.
 */
UCLASS()
class CATACLYSM_API UCataclysmTargeting : public UObject
{
	GENERATED_BODY()

public:
	/**
	 * Whether a point falls inside a cone standing at Origin and facing Forward.
	 *
	 * AngleDegrees is the FULL width, not the half-angle, because that is how
	 * the design writes it: Molten Cleave's "wide cone" is 120 degrees across,
	 * meaning 60 either side. An angle of 360 or more is a ring and every point
	 * within the radius is inside it.
	 *
	 * The test is done in the horizontal plane only. Every skill in this design
	 * is aimed by a top-down cursor on ground the character stands on, so
	 * including height would make a cone miss an enemy standing on a step.
	 */
	UFUNCTION(BlueprintPure, Category = "Cataclysm|Targeting")
	static bool IsInCone(const FVector& Origin, const FVector& Forward,
						 const FVector& Point, float RadiusCm, float AngleDegrees);

	/**
	 * Whether a body of `BodyRadiusCm` standing at `Point` is inside the cone: its centre within `RadiusCm` of the apex,
	 * and some part of it inside the cone's angle. Issue #2870.
	 *
	 * WHAT IT FIXES. `IsInCone` asks about the centre alone, and a narrow cone is narrow at its apex: the Whip's 3 m,
	 * 45 degree basic attack is 41 cm wide one metre out, so an enemy standing a metre ahead and half a metre to one
	 * side, its 48 cm body squarely in the swing, was missed, while the same half metre at 3 m was inside. The owner
	 * saw it as "it only hits them if they're on the edge". Here the body counts: it is inside when its circle
	 * overlaps the cone's angle, the circle's nearest point to the nearer of the cone's two edges no further than its
	 * radius, and it is inside when the apex stands within it.
	 *
	 * THE REACH IS MEASURED TO THE CENTRE unless `bToTheBodyEdge` is given, so for every creature's cone a body whose
	 * centre is beyond `RadiusCm` is outside however much of it is within (ruling P7-c of 2026-10-16, "Reach is
	 * measured between the two actors' origins", which still holds for them).
	 *
	 * GIVEN `bToTheBodyEdge`, THE REACH IS MEASURED TO THE BODY'S NEAR EDGE: inside when any part of the body is within
	 * `RadiusCm` and inside the angle. ONLY A STRIKE FROM THE PLAYER'S OWN BODY ASKS FOR IT, not a trap's, a gadget's or
	 * a shadow image's copy of the player's skill (`CataclysmStrikeSkillReach::StrikesFromThePlayersOwnBody`). The owner ruled it on 2026-12-09,
	 * reversing P7-c for the player: "Count their body", told "only for your attacks; enemies' attacks unchanged". A
	 * Cataclysm Boss's body is 119.4 cm, wider than a dagger's 150 cm past the player's own 42, so measured to its
	 * centre a dagger could never strike one. `UCataclysmBasicAttack::TargetIsInReach` measures the same way, so a
	 * click's walk stops where the swing reaches.
	 *
	 * EVERYTHING `IsInCone` CALLS INSIDE STAYS INSIDE, so it is never narrower than the centre's test. A body radius
	 * of nought is exactly `IsInCone`.
	 */
	UFUNCTION(BlueprintPure, Category = "Cataclysm|Targeting")
	static bool IsBodyInCone(const FVector& Origin, const FVector& Forward, const FVector& Point,
							 float BodyRadiusCm, float RadiusCm, float AngleDegrees, bool bToTheBodyEdge = false);

	/**
	 * How far a body's near edge is, given how far its centre is: the centre's distance less the body's radius, and
	 * nought for a body the measuring point stands inside. THE ONE MEASURE OF A REACH TO A BODY'S EDGE, asked by
	 * `IsBodyInCone` given `bToTheBodyEdge` and by `UCataclysmBasicAttack::TargetIsInReach`, so the walk and the swing
	 * cannot disagree. Ruled by the owner on 2026-12-09 for the player's own strikes.
	 */
	static float DistanceToTheBodyEdgeCm(float CentreDistanceCm, float BodyRadiusCm);

	/**
	 * The radius a cone measures an actor's body with: its simple collision cylinder's, which is a character's capsule
	 * (48 cm for an ordinary creature, 42 for the player), or nought for an actor with no collision. Issue #2870.
	 */
	static float BodyRadiusOf(const AActor* Actor);

	/** The same of what is long and not round, toward whoever stands at `From`: a weapon of War's siege. `BodyRadiusOf` for everybody else. */
	static float BodyRadiusToward(const AActor* Actor, const FVector& From);

	/**
	 * `IsBodyInCone` for an actor, at its location and with `BodyRadiusOf` its body. THE ONE TEST EVERY CONE SEARCH
	 * USES: `FindEnemiesInCone`, `UCataclysmAreaShareOnAllies::AlliesInCone` and
	 * `UCataclysmDeployableSelfBlast::WearerInCone`, so an ally or a wearer is inside a cone exactly when an enemy
	 * standing there would be. Issue #2870.
	 */
	static bool IsActorInCone(const FVector& Origin, const FVector& Forward, const AActor* Actor,
							  float RadiusCm, float AngleDegrees, bool bToTheBodyEdge = false);

	/**
	 * Whether a point falls within HalfWidthCm of the segment Start to End.
	 *
	 * Used for the skills written as lines rather than cones: Infernal Lance
	 * pierces "every enemy in a 12 meter line", and Cinder Rush hits "any
	 * enemies in your path". A point beyond either end is outside, so a charge
	 * does not hit something it stopped short of.
	 */
	UFUNCTION(BlueprintPure, Category = "Cataclysm|Targeting")
	static bool IsInLine(const FVector& Start, const FVector& End,
						 const FVector& Point, float HalfWidthCm);

	/**
	 * Metres between two actors, or -1 when either is missing.
	 *
	 * HERE RATHER THAN IN EITHER CALLER, AND THAT IS THE WHOLE POINT. Two places
	 * ask how far apart the two sides of one blow stood:
	 * `UCataclysmCombatEvents` reports it to every listener, and
	 * `UCataclysmVitalAttributeSet` puts it on the hit so a passive row can read
	 * it. If they held separate copies they could drift, and a node and the
	 * combat log would then disagree about one strike.
	 *
	 * THAT IS NOT A HYPOTHETICAL. Issue #1581 was exactly this fault one layer
	 * up: the passive tree kept its own list of condition names beside the stat
	 * pipeline's, nothing held the two equal, and four names drifted out of one
	 * of them unnoticed. One definition is the answer there and here.
	 *
	 * -1 RATHER THAN ZERO FOR "NOT KNOWN", the convention
	 * `FCataclysmStatConditions::SkillHealthCostPercent` uses. Zero is a real
	 * reading -- two characters can stand on the same spot -- so it cannot also
	 * mean "no answer". Every predicate that reads a distance refuses a negative
	 * one.
	 *
	 * MEASURED IN THREE DIMENSIONS, which is what the callers already did before
	 * this was shared, so moving it changed no number. `IsInCone` and `IsInLine`
	 * above work in the horizontal plane only, and say why; this does not, and
	 * the difference is deliberate rather than an oversight.
	 */
	UFUNCTION(BlueprintPure, Category = "Cataclysm|Targeting")
	static float MetresBetween(const AActor* From, const AActor* To);

	/**
	 * Every enemy within RadiusCm of Origin, nearest first.
	 *
	 * @param MaxTargets  zero means no limit
	 */
	static TArray<AActor*> FindEnemiesInSphere(const UWorld* World,
											   const AActor* Instigator,
											   const FVector& Origin,
											   float RadiusCm,
											   int32 MaxTargets = 0);

	/**
	 * Every enemy inside the cone, nearest first. See `IsActorInCone` for the shape: since issue #2870 an enemy whose
	 * body overlaps the cone's angle is inside, and its centre must still be within the cone's radius -- unless
	 * `bToTheBodyEdge` is given, which only a strike from the player's own body gives (the owner's ruling of 2026-12-09), and then
	 * its near edge must be.
	 */
	static TArray<AActor*> FindEnemiesInCone(const UWorld* World,
											 const AActor* Instigator,
											 const FVector& Origin,
											 const FVector& Forward,
											 float RadiusCm,
											 float AngleDegrees,
											 int32 MaxTargets = 0,
											 bool bToTheBodyEdge = false);

	/** Every enemy along the segment, nearest to Start first. */
	static TArray<AActor*> FindEnemiesInLine(const UWorld* World,
											 const AActor* Instigator,
											 const FVector& Start,
											 const FVector& End,
											 float HalfWidthCm,
											 int32 MaxTargets = 0);

	/**
	 * Every enemy whose middle stands in the lane that `ACataclysmTelegraphMarker::ShowLine` and `ShowNarrowLine` draw from
	 * Start to End, nearest to Start first. `FindEnemiesInLine` measures past an end from that end, which adds half a circle
	 * at either; a creature that marks a lane strikes only what it marked. Ruled 2026-12-24.
	 */
	static TArray<AActor*> FindEnemiesInMarkedLane(const UWorld* World,
												   const AActor* Instigator,
												   const FVector& Start,
												   const FVector& End,
												   float HalfWidthCm);

	/**
	 * Every ally within RadiusCm of Origin, nearest first. Excludes the
	 * instigator itself.
	 *
	 * FOR THE ALLY HALF OF AN AURA, which finds who to apply it to; before there
	 * were sides there was no way to ask who those were. Five auras state "allies
	 * within it deal 8% increased damage" (`AllyIncreasedDamage`), and since
	 * 2026-11-25 the three damage-type auras each do a different thing (the
	 * owner's "avoid making all of the aura's kinda samey"): Pall of Ending's 10%
	 * more damage and Blood and Iron's speed and slow immunity reach allies found
	 * here AND the caster, which `UCataclysmAuraSkill` adds itself because this
	 * excludes it; Conflagration's ally half was replaced by a burn passing on.
	 *
	 * @param MaxTargets  zero means no limit
	 */
	/**
	 * Everything in a lane that can hold damage, whichever side it is on, and
	 * including the actor the lane belongs to.
	 *
	 * THE ONLY SEARCH IN THIS FILE THAT DOES NOT TAKE A SIDE, and there is
	 * exactly one thing in the design that needs it: the Hellhound's Hellrush
	 * leaves a burning lane, and `ABILITIES['Hellhound']` in
	 * `sim/cataclysm_sim/enemy_abilities.py` says "The fire burns other enemies
	 * and the Hellhound itself". The roster in `docs/Cataclysm_GDD_v2.md` says
	 * the same of no other creature.
	 *
	 * IT STILL REFUSES SCENERY AND THE DEAD. Something that cannot hold damage
	 * is not in a search of any kind, and a corpse is not either -- both for the
	 * reasons `MatchesAttitude` records. What it drops is the question of sides
	 * and nothing else.
	 *
	 * @param Origin  the actor the lane belongs to. **It is a legal result**,
	 *                which is the whole point and is the opposite of every
	 *                other search here.
	 */
	static TArray<AActor*> FindEveryoneInLine(const UWorld* World,
											  const AActor* Origin,
											  const FVector& Start, const FVector& End,
											  float HalfWidthCm);

	static TArray<AActor*> FindAlliesInSphere(const UWorld* World,
											  const AActor* Instigator,
											  const FVector& Origin,
											  float RadiusCm,
											  int32 MaxTargets = 0);

	/** Whether this actor is something the instigator's skills may hit. */
	static bool IsHostileTo(const AActor* Actor, const AActor* Instigator);

	/**
	 * Whether this actor is on the instigator's side and can be helped.
	 *
	 * NOT SIMPLY THE OPPOSITE OF IsHostileTo. An actor with no ability system
	 * is neither: scenery is not an enemy, and it is not an ally that an aura
	 * can buff either. The instigator is not its own ally, for the same reason
	 * it is not its own enemy -- a search that returns the caster would make
	 * "allies within it" include the person casting it, which the design writes
	 * as a separate clause where it means it.
	 */
	static bool IsFriendlyTo(const AActor* Actor, const AActor* Instigator);

	/**
	 * Whether this actor is nobody's target, which no search here returns on any side: a character answering
	 * `ACataclysmCharacterBase::IsNeverATarget`, which is Demonic Guide's guide. Issue #2860.
	 *
	 * A FOURTH QUESTION BESIDE THE THREE THIS CLASS'S COMMENT NAMES, asked with them in `MatchesAttitude` and in the
	 * side-less search, so a minion, a thrall, a skill, a click and a floor rule's sweep all pass the guide over
	 * through one line. False for null and for anything that is not one of this project's characters.
	 */
	static bool IsNeverATarget(const AActor* Actor);

	/** The actor's ability system component, or null if it has none. */
	static UAbilitySystemComponent* AbilitySystemOf(const AActor* Actor);

private:
	/**
	 * Whether an actor is a legal result for a search of the given attitude.
	 *
	 * The one place the two questions -- can it hold damage, and which side is
	 * it on -- are asked together. IsHostileTo and IsFriendlyTo are this with
	 * the attitude fixed.
	 */
	static bool MatchesAttitude(const AActor* Actor, const AActor* Instigator,
								ETeamAttitude::Type Wanted);

	/**
	 * The shared body of the four Find functions: overlap a sphere, keep what
	 * has the wanted attitude and what Predicate accepts, sort by distance, then
	 * cut to MaxTargets.
	 *
	 * SORTED BEFORE CUTTING, and that ordering is the point. A cap applied to
	 * the raw overlap result would keep whichever actors the physics scene
	 * happened to return first, so Searing Hook's single target would be an
	 * arbitrary enemy in front of the player rather than the closest one.
	 */
	/**
	 * @param bEveryone  ignore `Wanted` and the instigator's own exclusion, and
	 *                   keep anything that can hold damage. One caller,
	 *                   `FindEveryoneInLine`. It is a parameter rather than a
	 *                   second copy of this body because the two differ in
	 *                   exactly two lines, and a copy would be the place a fix
	 *                   to one of them failed to reach.
	 */
	static TArray<AActor*> Gather(const UWorld* World, const AActor* Instigator,
								  const FVector& Origin, float SearchRadiusCm,
								  int32 MaxTargets, ETeamAttitude::Type Wanted,
								  TFunctionRef<bool(const FVector&)> Predicate,
								  bool bEveryone = false);
};
