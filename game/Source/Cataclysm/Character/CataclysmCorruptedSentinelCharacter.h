// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "Character/CataclysmHeldMovements.h"
#include "CataclysmCorruptedSentinelCharacter.generated.h"

/**
 * The Corrupted Sentinel: a slow walker that plants to shoot. It walks toward the player, stops where it has a clear
 * shot within its bolt's range, and fires; it walks again when the player breaks its line or leaves its range.
 *
 * THE OWNER, 2026-11-27, after a Horde quest dungeon: "same thing with corrupted sentinels. I thought we decided they
 * should be able to move", and asked to choose, "Walk everywhere". That replaced the design's "The Corrupted Sentinel
 * never moves at any rarity" and "Stationary ranged. Forces the player to stay mobile". It walks at 2.5 m/s, slower
 * than every class (`DesignedWalkSpeedCmPerSecond`), and never retreats. It wears a body of its own since 2026-12-23, a
 * low four-legged beast whose tail is a siege gun. It fires only planted: the brain stops it before any wind-up (`UseAbilitiesOn`), and without a clear shot
 * (`HasAClearShotAt`) it uses no ability at all and closes on the player instead.
 *
 * WHAT IS BELOW WAS WRITTEN WHEN IT COULD NOT WALK, and the arguments for its reach and its mortar still hold: its
 * 14 metre bolt and its lobbed mortar are unchanged. Where a comment below says it cannot move, read "could not, until
 * 2026-11-27".
 *
 * WHAT IT DOES, from `ABILITIES['Corrupted Sentinel']` in
 * `sim/cataclysm_sim/enemy_abilities.py`:
 *
 *   Siege Bolt        Projectile  Basic    a flat 14 metre bolt, a quick cast
 *   Brimstone Mortar  Projectile  Special  a lobbed shell bursting 3 m in radius
 *
 * **IT IS THE ONLY CREATURE IN THE ROSTER THAT CANNOT MOVE.** `move_speed` is
 * 0.0 and so is `chase_speed`. The design's one line about it is "Stationary
 * ranged. Forces the player to stay mobile", and everything else about the
 * creature follows: it has no roam radius, and the whole of its threat is that
 * the ground it covers is ground you cannot stand on.
 *
 * **UNLESS THE PLAYER HAS TAKEN IT**, since issue #2793. The owner's ruling of
 * 2026-11-20 gives every minion 1.25 times the player's walking speed, a thrall
 * included, so a Sentinel taken by Subjugate follows its commander. Nobody's Sentinel walks too since 2026-11-27, at its own 2.5 m/s.
 *
 * **ITS BASIC ATTACK IS AN ENTRY IN `EnemyAbilities`, WHICH IS NEW HERE.** Every
 * other creature's basic attack is `MeleeReachCm` plus `AttackIntervalSeconds`
 * and reaches the target through `AttackTarget`. That path has no wind-up and
 * draws no marker, and this creature's basic attack was TELEGRAPHED -- Siege
 * Bolt marked a lane for a full second before it fired. Since issue #2808 it is
 * a quick cast that marks nothing and fires after half a second, and it is still
 * an entry in `EnemyAbilities`, which is what gives it a wind-up at all.
 *
 * NO NEW MACHINERY WAS NEEDED FOR THAT, and it is worth saying exactly why,
 * because the obvious conclusion is that some was.
 * `ACataclysmEnemyController::UseAbilitiesOn` gates every ability by the
 * creature's own `SecondsBetweenAttacks()` as well as by the ability's own
 * cooldown, and it stamps that interval when a wind-up LANDS. So an ability with
 * a cooldown of zero fires exactly on the attack interval, which is what a basic
 * attack is, and gets a marker and a wind-up for nothing. `AttackTarget` is
 * overridden here to do nothing at all.
 *
 * THREE OF THE SEVEN HAVE A TELEGRAPHED BASIC ATTACK, not one. The design
 * document says in the Gatekeeper's section that its Dread Cleave is the only
 * one; the Corrupted Sentinel's Siege Bolt and the Succubus's Soulfire are the
 * others, and the same document says so about the Succubus a few pages earlier.
 * Issue #763.
 *
 * WHY THE MORTAR IS LISTED FIRST. `ChooseAbility` takes the first entry whose
 * range and cooldown fit and never looks at the shape. Siege Bolt has a cooldown
 * of zero and the same 14 metre range, so listing it first would make it the
 * only thing this creature ever does and the mortar would never fire at all.
 * That is issue #491 on the Abyssal Warden, which is the same defect with the
 * numbers changed.
 */
UCLASS()
class CATACLYSM_API ACataclysmCorruptedSentinelCharacter
	: public ACataclysmEnemyCharacter
{
	GENERATED_BODY()

public:
	ACataclysmCorruptedSentinelCharacter();

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	virtual void AttackTarget(AActor* Target) override;

	//~ Flinching when hit. Issue #745; see ACataclysmEnemyCharacter::FlinchFrom.
	virtual bool IsPlayingAOneShot() const override;
	virtual float PlayFlinchClip(class UAnimSequence* Clip) override;

	/**
	 * Seconds between its attacks, BEFORE any buff.
	 *
	 * NOT `SecondsBetweenAttacks`, WHICH IS `final` ON THE ENEMY BASE. That
	 * one divides this by whatever the creature's buffs are worth, and a
	 * creature that overrode it instead would ignore every buff in the game
	 * without a word. See ACataclysmEnemyCharacter::CommanderMultiplier.
	 */
	virtual float DesignedSecondsBetweenAttacks() const override;

	virtual TArray<FCataclysmEnemyAbility> EnemyAbilities() const override;
	virtual void UseEnemyAbility(int32 Index, AActor* Target,
								 const FVector& AimedAt) override;
	virtual void BeginEnemyAbilityWindUp(int32 Index, AActor* Target) override;

	//~ What is seen of it.
	virtual void HandleDeath() override;
	virtual float SeenHeightCm() const override;

	/**
	 * Which entry of EnemyAbilities is which.
	 *
	 * THE ORDER IS THE PRIORITY AND IT IS NOT THE DESIGN'S ORDER. The model
	 * lists Siege Bolt first because it is the Basic; this array lists the
	 * mortar first because a zero-cooldown ability at the front crowds out
	 * everything behind it. See the class comment.
	 */
	enum : int32 { BrimstoneMortarAbility = 0, SiegeBoltAbility = 1 };

	/**
	 * What the two shots ARE, as gameplay tags. Issue #666.
	 *
	 * BOTH ARE PROJECTILES FIRED FROM RANGE, written the way a skill row's Tags
	 * cell is and parsed by the same code, as the Brute's thrown rock is. Until
	 * issue #666 both were fired with no tags at all, so a hit from this creature
	 * could not say it came from range, and "you take 10%-30% more damage from
	 * ranged attacks" never reached it.
	 */
	static const TCHAR* SiegeBoltTags;
	static const TCHAR* BrimstoneMortarTags;

	virtual float AttackReachCm() const override { return SiegeBoltRangeCm; }
	/** A RANGE, Siege Bolt's, and not a contact reach: a bigger body does not carry a bolt further. Issue #2706. */
	virtual bool AttackReachIsAContactReach() const override { return false; }
	virtual float SightRadiusCm() const override { return SentinelNoticeRadiusCm; }
	virtual float RoamRadiusCm() const override { return SentinelRoamRadiusCm; }

	/**
	 * Nothing solid between its middle and the target's, on the visibility channel, both bodies left out: the trace
	 * `UCataclysmCommand::ThingsCommandedInSightOf` and a projectile's flight make. Pawns do not block that channel, so
	 * another creature is never cover. The owner's "Walk everywhere", 2026-11-27.
	 */
	virtual bool HasAClearShotAt(const AActor* Target) const override;

	// ----------------------------------------------------------------------
	// The designed stat block
	//
	// EVERY ONE OF THESE IS A COPY, and `sim/cataclysm_sim/enemy_stats.py` is
	// the original. `tools/tests/test_sentinel_matches_the_model.py` holds each
	// of them to that file. Continuous integration never builds this file, so
	// that Python test is the only thing checking these on a pull request.
	// ----------------------------------------------------------------------

	/** Seconds between shots. `attack_interval` is 1.0: a bolt every second, the
	 *  owner's requirement of 2026-11-21 (issue #2808). It was 2.0; its
	 *  `damage_share` fell with it, so its damage per second is as it was. */
	static constexpr float DesignedAttackIntervalSeconds = 1.0f;

	/** Percent of all incoming damage resisted. `resistance` is 20.0, the second
	 *  highest in the slice behind the Gatekeeper's 30. */
	static constexpr float DesignedResistancePercent = 20.0f;

	/** `crit_chance` 5.0 and `crit_multiplier` 150.0, the archetype baseline for
	 *  both. A turret does not need to land big hits; it needs to land them
	 *  wherever you are standing. */
	static constexpr float DesignedCritChancePercent = 5.0f;
	static constexpr float DesignedCritMultiplierPercent = 150.0f;

	/** `evasion` is 0.0. It cannot dodge, which is what a thing bolted to the
	 *  ground should not be able to do. Written out rather than left to the
	 *  base's default so the zero is visibly designed. */
	static constexpr float DesignedEvasionPercent = 0.0f;

	/**
	 * What fraction of its health is an energy shield. `energy_shield_fraction`
	 * is 0.35.
	 *
	 * **THE FIRST CREATURE BUILT THAT HAS ONE.** The Brute, the Abyssal Warden,
	 * the Hellhound and the Imp are all 0.0. An energy shield sits in front of
	 * health and is not reduced by armour, so it changes what killing this
	 * creature costs rather than only how much: damage over time and area damage
	 * go through armour differently from a direct hit, and
	 * `UCataclysmDamageCalculation::Resolve` takes the shield before health in
	 * that order.
	 */
	static constexpr float DesignedEnergyShieldFraction = 0.35f;

	/**
	 * How fast it moves: 2.5 m/s since the owner's "Walk everywhere" of 2026-11-27, `move_speed` in
	 * `sim/cataclysm_sim/enemy_stats.py`, which is the data `game/Data/EnemyArchetypes.csv` is made from;
	 * `chase_speed` is 0, so it chases at the same pace. A JUDGEMENT stated to the owner: slower than every class
	 * (3.5, 4.0, 4.6), so a player can always walk away from one. Until then it was 0, and what follows is the
	 * reasoning of that time.
	 *
	 * **ZERO, AND IT IS THE ONLY ZERO IN THE ROSTER.** This is not a creature
	 * that happens to be slow. `ACataclysmEnemyCharacter` never sets
	 * MaxWalkSpeed, so an enemy that forgets to moves at Unreal's default 600 --
	 * which for this creature would turn a turret into a slow melee enemy
	 * without anything saying so, and would remove the one thing it is for.
	 *
	 * IT IS STILL ORDERED TO CHASE A PLAYER FURTHER AWAY THAN IT CAN SHOOT, and
	 * nothing comes of it. `ACataclysmEnemyController::Think` asks for an
	 * ability first, and beyond 14 metres neither is in range, so the ordinary
	 * chase runs and the movement component moves the pawn at zero. That is
	 * wasted work rather than a defect, and it is the honest outcome: the
	 * creature wants to close and cannot.
	 *
	 * A SENTINEL THE PLAYER HAS TAKEN IS NOT HELD TO IT. Its walking speed is
	 * then 1.25 times its commander's (`UCataclysmCommand::
	 * CommandedWalkSpeedCmPerSecond`), written by `RefreshWalkSpeed`; until issue
	 * #2793 that function refused every creature designed at nought, so a taken
	 * Sentinel was ordered to follow and moved nowhere. This figure stays nought.
	 */
	static constexpr float DesignedWalkSpeedCmPerSecond = 250.0f;

	/** How fast it turns. `turn_rate_degrees` is the archetype default of 480.
	 *  **It can turn even though it cannot walk**, which is what lets a rooted
	 *  creature track a player who circles it. */
	static constexpr float DesignedTurnRateDegreesPerSecond = 480.0f;

	// ----------------------------------------------------------------------
	// Its body
	// ----------------------------------------------------------------------

	/**
	 * The capsule's radius, in centimetres: half the width of its body, which
	 * stands on four legs, 139 cm across the paws. `body_radius` is 0.70.
	 *
	 * IT WAS 48, the archetype default, UNTIL 2026-12-23, when it was given a
	 * body of its own. Ruled by the coordinating session that day: what the
	 * player walks against is as wide as what they see.
	 */
	static constexpr float SentinelCapsuleRadius = 70.0f;

	/**
	 * Half the capsule's height, in centimetres.
	 *
	 * FROM THE BODY IT WORE UNTIL 2026-12-23, an art pack's of 196.2 cm. Its own
	 * is 1.55 m high at the back and 2.25 m at its barrel's mouth, and the
	 * height stayed. `ResolveBody` drops the mesh by this.
	 */
	static constexpr float SentinelCapsuleHalfHeight = 98.1f;

	/**
	 * How far behind the capsule's middle the middle between its paws lies.
	 *
	 * SO THE CAPSULE STANDS UNDER ITS CHEST AND FORELEGS: the head is then at
	 * most 55 cm out in front of it, where a player who stands against it is,
	 * and the tail 160 cm behind. Ruled 2026-12-23: no second blocking shape.
	 */
	static constexpr float BodyLiesBackCm = 40.0f;

	/**
	 * The free floor it needs behind its middle: 160 cm for its tail, and 5 to spare. With less behind it, it walks on towards its
	 * target before it fires. Ruled 2026-12-24.
	 */
	static constexpr float SentinelNeedsRoomBehindCm = 165.0f;

	/** Its height for its health bar, which hangs `UCataclysmCombatOverlay::AnchorMarginCm` above it: 2.45 m over the floor. */
	static constexpr float BarHangsOverCm = 215.0f;

	/**
	 * How far away it notices somebody, in centimetres.
	 *
	 * **TWO METRES BEYOND WHAT IT CAN SHOOT, the Succubus's margin** (it notices at 10 metres and shoots 8). Since the
	 * owner's "Walk everywhere" of 2026-11-27 it walks toward a player it has noticed, so it has to notice one beyond its
	 * range to walk in at all; at its range alone it noticed only a player it could already shoot. Ruled by the
	 * coordinating session that day: 16 metres, not the 17.5 the Succubus's ratio gives, because groups stand
	 * `FCataclysmFloorPopulator::LeastCellsBetweenPacks` cells apart (1600 cm) and must stand further apart than this
	 * creature notices, or walking into one group pulls the next. It was 14 metres, its range, while it could not walk.
	 */
	static constexpr float SentinelNoticeRadiusCm = 1600.0f;

	/** How far from where it started it wanders. **Zero: it does not wander.** It walks only toward a player it has
	 *  noticed (2026-11-27), and with nobody to fight it walks back to where it started. Every other creature roams
	 *  600 cm. */
	static constexpr float SentinelRoamRadiusCm = 0.0f;

	// ----------------------------------------------------------------------
	// Siege Bolt, the basic attack: a quick cast since issue #2808
	//
	// EVERY NUMBER HERE IS A COPY of `ABILITIES['Corrupted Sentinel']`.
	// ----------------------------------------------------------------------

	/** How far it shoots, in centimetres. `Range` is 14 metres, the longest
	 *  reach in the slice and the same range the mortar has. */
	static constexpr float SiegeBoltRangeCm = 1400.0f;

	/** The BLAST where the bolt stops, as Soulfire's is: the bolt does not
	 *  pierce, so it flies with a 40 cm body and goes off where it stops,
	 *  hitting everything within this. `Radius` is 0.5 metres. **IT WAS 2.1
	 *  UNTIL ISSUE #2808**, the half-width of the lane it marked. At 0.5 the
	 *  slowest class can step clear from 2.28 metres out
	 *  (`quick_cast_dodge_distance` in the model). */
	static constexpr float SiegeBoltRadiusCm = 50.0f;

	/** How fast the bolt travels. `Speed` is 1400 cm/s, so it crosses its whole
	 *  range in exactly one second. */
	static constexpr float SiegeBoltSpeedCmPerSecond = 1400.0f;

	/** Seconds before it may be used again. **Zero, which is what makes it the
	 *  basic attack.** The creature's 1.0 second attack interval (2.0 until issue #2808) is the only
	 *  thing spacing it out, which is what an interval means. */
	static constexpr float SiegeBoltCooldownSeconds = 0.0f;

	/**
	 * How long after the decision the bolt leaves. A QUICK CAST, issue #2808,
	 * as the Succubus's Soulfire is: no lane is drawn (`bDrawsNoMarker`) and the
	 * bolt in flight is the warning.
	 *
	 * **IT WAS 1.0 UNTIL THEN**, derived from a 2.1 metre lane by the walk-out
	 * rule `0.4 + Radius / 3.5`.
	 *
	 * ITS BARREL IS SEEN TO FIRE AT THIS MOMENT since it has movements of its
	 * own, 2026-12-23 (`BoltLeavesAtSeconds`); the art pack's was never
	 * measured, which was issue #478.
	 */
	static constexpr float SiegeBoltWindUpSeconds = 0.5f;

	static_assert(
		SiegeBoltWindUpSeconds == FCataclysmEnemyAbility::QuickCastSeconds,
		"Siege Bolt is a quick cast and its wind-up is not the quick cast's. "
		"QUICK_CAST_SECONDS in sim/cataclysm_sim/enemy_abilities.py is the "
		"one figure; change it there and in FCataclysmEnemyAbility.");

	static_assert(
		SiegeBoltWindUpSeconds < DesignedAttackIntervalSeconds,
		"Siege Bolt's wind-up is at least as long as the interval between "
		"shots, so the creature would begin warning about the next shot before "
		"this one had landed and the marker would never leave the ground.");

	/** What one bolt is worth, as a percentage of an ordinary hit. The Basic row
	 *  of `game/Data/SkillSlots.csv` is 100%, and the design's note on that row
	 *  is why: a basic attack IS weapon damage. */
	static constexpr float SiegeBoltDamagePercent = 100.0f;

	/** How many things it passes through. `Pierce` is 0, so it stops at the
	 *  first thing it hits. */
	static constexpr int32 SiegeBoltPierce = 0;

	// ----------------------------------------------------------------------
	// Brimstone Mortar, the lobbed shell
	// ----------------------------------------------------------------------

	/** How far it lobs, in centimetres. `Range` is 14 metres, the same as the
	 *  bolt's. */
	static constexpr float BrimstoneMortarRangeCm = 1400.0f;

	/** How wide it bursts. `Radius` is 3.0 metres, so the circle it marks is 6
	 *  metres across -- nearly the Abyssal Warden's 6.5 metre ring. */
	static constexpr float BrimstoneMortarRadiusCm = 300.0f;

	/**
	 * The shortest distance worth lobbing at, in centimetres.
	 *
	 * DERIVED, NOT CHOSEN, and it is the Brute's rule applied to a second
	 * creature. Below `marker radius + own body radius` the circle the shell
	 * marks covers the ground the creature is standing on, which is a melee
	 * attack wearing a thrown attack's telegraph. Issue #475 is where that was
	 * found, on the Brute, and the project owner reported it as the creature
	 * throwing rocks at point blank.
	 *
	 * WRITTEN OUT AS A NUMBER AND HELD TO THE SUM BY THE ASSERT BELOW, which is
	 * the arrangement `ACataclysmBruteCharacter::RockThrowMinimumRangeCm` uses
	 * and for the same reason: `tools/tests/test_sentinel_matches_the_model.py`
	 * reads these constants out of the source text, and it cannot evaluate an
	 * expression. A figure spelled as a sum is one the Python guard cannot see.
	 *
	 * THE COMMON FIGURE. A rarer Sentinel is bigger, and its minimum is this
	 * plus `BodyGrowthCm()`, so the circle clears its body as it stands: 384
	 * at Elite, 474.18 at the Cataclysm Boss rung. Issue #2716.
	 */
	static constexpr float BrimstoneMortarMinimumRangeCm = 370.0f;

	static_assert(
		BrimstoneMortarMinimumRangeCm
			== BrimstoneMortarRadiusCm + SentinelCapsuleRadius,
		"Brimstone Mortar's minimum range has drifted from the marked radius "
		"plus the creature's body radius that it is supposed to be. Below that "
		"sum the circle the shell marks covers the ground the creature is "
		"standing on. Issue #475 records it happening on the Brute.");

	/** Seconds before it may be used again. `cooldown` is 8.0. */
	static constexpr float BrimstoneMortarCooldownSeconds = 8.0f;

	/**
	 * How long the landing circle is marked before the shell arrives.
	 *
	 * The same `0.4 + Radius / 3.5` rule. 0.4 + 3.0 / 3.5 is 1.2571.
	 *
	 * **ITS RADIUS IS LARGER THAN THE BASIC ATTACK'S ALLOWANCE, AND THAT IS
	 * LEGAL.** A marker's radius is bounded by half the CYCLE the ability runs
	 * on, not by the creature's attack interval. Siege Bolt runs on the 2.0
	 * second interval, so its allowance is 2.1 metres and it uses all of it;
	 * this one runs on its own 8 second cooldown, so its allowance is far larger
	 * and 3.0 metres is well inside it. Both are also under
	 * `telegraph_cap_metres`, which is 6.50 metres for a creature with a
	 * 0.48 m body and more for this one. `fits_its_cycle` in `enemy_abilities.py` checks both
	 * conditions and both abilities pass, confirmed 2026-08-20.
	 */
	static constexpr float BrimstoneMortarWindUpSeconds = 1.2571f;

	static_assert(
		BrimstoneMortarWindUpSeconds
			> 0.4f + BrimstoneMortarRadiusCm / 100.0f / 3.5f - 0.002f
		&& BrimstoneMortarWindUpSeconds
			< 0.4f + BrimstoneMortarRadiusCm / 100.0f / 3.5f + 0.002f,
		"Brimstone Mortar's wind-up has drifted from the radius it is derived "
		"from. The rule is 0.4 + Radius / 3.5 seconds.");

	/** What one shell is worth, as a percentage of an ordinary hit.
	 *
	 *  **300, TWICE THE SPECIAL ROW'S 150% IN `game/Data/SkillSlots.csv`, SO THE
	 *  SHELL IS WORTH WHAT IT WAS.** Issue #2808 halved the creature's ordinary
	 *  hit to fire it every second at the same damage per second (`damage_share`
	 *  1.10 to 0.55), and this is a percentage of that hit. Ruled by the
	 *  coordinating session on 2026-11-21. */
	static constexpr float BrimstoneMortarDamagePercent = 300.0f;

	/**
	 * How far the shell sags below its own chord, as a fraction of the distance
	 * lobbed. `Arc` is 0.25, exactly the Brute's.
	 *
	 * A FRACTION RATHER THAN A TIME, for the reason issue #474 records on the
	 * Brute: a stated flight time fixes the whole vertical part of the
	 * trajectory whatever the distance, which makes every short lob a
	 * near-vertical mortar. A parabola sags `g * t * t / 8` below its chord, so a
	 * sag of `Arc x range` is in the air for `sqrt(8 x Arc x range / g)`.
	 */
	static constexpr float BrimstoneMortarApexFraction = 0.25f;

	/** How many things the shell passes through. `Pierce` is 0. */
	static constexpr int32 BrimstoneMortarPierce = 0;

	/** The figures really in use, which are the console overrides when they are
	 *  set and the designed ones otherwise. */
	static float AttackIntervalSecondsInUse();
	static float BrimstoneMortarCooldownSecondsInUse();

	/** How long a shell lobbed to `LandsAt` spends in the air. Zero when it
	 *  would go nowhere. */
	float BrimstoneMortarFlightSecondsFor(const FVector& LandsAt) const;

	// ----------------------------------------------------------------------
	// Its body and its movements, our own: `tools/models/sentinel_models.py`
	// and `sentinel_clips.py`
	// ----------------------------------------------------------------------

	static const TCHAR* BodyMeshPath;
	static const TCHAR* AnimationFolder;

	/** Every movement, by its name in the folder. */
	static const TCHAR* WaitName;
	static const TCHAR* WalkName;
	static const TCHAR* AfraidName;
	static const TCHAR* BoltName;
	static const TCHAR* MortarName;

	/** Its body and all its movements: what is loaded ahead and kept, so that no Sentinel that comes stops the game. */
	static TArray<FString> Files();

	/** Faster than this across the ground, in centimetres a second, and it is
	 *  walking. The Imp's figure. Issue #2793. */
	static constexpr float WalkingThresholdCmPerSecond = 10.0f;

	/** The ground speed its walk was made for, its designed one: 1.90 m in 0.76 s. */
	static constexpr float AuthoredWalkSpeedCmPerSecond = 250.0f;

	/** The rate its walk is played at for its designed speed: 1. */
	static constexpr float WalkPlayRate = DesignedWalkSpeedCmPerSecond / AuthoredWalkSpeedCmPerSecond;

	/**
	 * When the bolt and the shell leave the barrel in its two movements, in
	 * seconds from their beginning: they were made for the two wind-ups, so
	 * both are played as they are.
	 */
	static constexpr float BoltLeavesAtSeconds = 0.5f;
	static constexpr float MortarLeavesAtSeconds = 1.2571f;
	static_assert(BoltLeavesAtSeconds == SiegeBoltWindUpSeconds && MortarLeavesAtSeconds == BrimstoneMortarWindUpSeconds,
		"A shot of the Corrupted Sentinel no longer leaves its barrel when it is seen to fire. Its movements are made by "
		"tools/models/sentinel_clips.py for the two wind-ups.");

	/** How long the bolt's movement runs, in seconds: the interval between two. */
	static constexpr float BoltAnimationSeconds = 1.0f;
	static_assert(BoltAnimationSeconds <= DesignedAttackIntervalSeconds,
		"The Corrupted Sentinel's bolt is seen for longer than the interval between two, so one would still be playing when "
		"the next began.");

	/** The barrel's mouth, a bone. ITS PLACE ONLY: which way a shot flies is the game's own. */
	static const FName MuzzleBone;

	/** Its head gives way; its barrel bursts; it falls on its side. Each dies one of them, chosen as it dies. */
	static constexpr int32 DeathAnimationCount = 3;
	static const TCHAR* DeathAnimationNames[DeathAnimationCount];

	/** Play rate floor and ceiling, the same two figures every other creature clamps to. */
	static constexpr float MinimumPlayRate = 0.2f;
	static constexpr float MaximumPlayRate = 2.5f;

	/** How long a change between two of its loops takes, and out of a shot into its walk. It is heavy. */
	static constexpr float BlendSeconds = 0.2f;

	// ----------------------------------------------------------------------
	// The warning of its mortar: the cracks in its body light up from the belly
	// up the tail into the barrel while it loads. A picture and no rule.
	// ----------------------------------------------------------------------

	/** The two numbers of its materials: how far the light has come, 0 to 1, and how much of it is left after the shot, 1 to 0. */
	static const FName WarningNumber;
	static const FName WarningLeftNumber;

	/** After the shot the light stays for the first, then dies over the second. Without a shot it goes back over the third. */
	static constexpr float WarningStaysSeconds = 0.05f;
	static constexpr float WarningDiesSeconds = 0.8f;
	static constexpr float WarningGoesBackSeconds = 0.2f;

	/**
	 * THE DEATH IN WHICH ITS BARREL BURSTS, by its place in `DeathAnimationNames`: this long after it began the barrel bursts, the
	 * light stands in it and runs back down the tail over the second. The burst itself is an effect of its own.
	 */
	static constexpr int32 BackfiresDeath = 1;
	static constexpr float BurstsAfterSeconds = 0.55f;
	static constexpr float BurstRunsBackSeconds = 0.85f;

	/** Puts the light where it belongs now. Asked every frame while it loads and until the light is gone. PUBLIC FOR TESTS. */
	void ShowTheWarning();

	// ----------------------------------------------------------------------
	// What it is wearing and playing
	// ----------------------------------------------------------------------

	/**
	 * Puts its body and its movements on, if their files are there.
	 *
	 * PUBLIC SO A TEST CAN CALL IT, the same reason every other creature's is.
	 *
	 * @return whether the mesh was found and worn
	 */
	bool ResolveBody(bool bIncludeAnimation = true);

	/** Puts the right loop on, or leaves a one-shot alone to finish. PUBLIC SO A
	 *  TEST CAN DRIVE IT WITHOUT TICKING A WORLD. */
	void UpdateLoopingAnimation();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Cataclysm|Enemy")
	TObjectPtr<class UAnimSequence> IdleAnimation;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Cataclysm|Enemy")
	TObjectPtr<class UAnimSequence> JogAnimation;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Cataclysm|Enemy")
	TObjectPtr<class UAnimSequence> BoltAnimation;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Cataclysm|Enemy")
	TObjectPtr<class UAnimSequence> MortarAnimation;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Cataclysm|Enemy")
	TObjectPtr<class UAnimSequence> CurrentLoopingAnimation;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Cataclysm|Enemy")
	TObjectPtr<class UAnimSequence> LastPlayedAnimation;

	/** When the clip a one-shot started will finish, in world seconds. Zero
	 *  means nothing is playing. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Cataclysm|Enemy")
	float OneShotEndsAtSeconds = 0.0f;

	/** Whether an animation Blueprint took the mesh. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Cataclysm|Enemy")
	bool bAnimationBlueprintBound = false;

	/** The last thing either ability fired. Read by tests, which have nothing
	 *  else to look at. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Cataclysm|Enemy")
	TObjectPtr<class ACataclysmProjectile> LastShotFired;

private:
	/**
	 * Plays one clip once and records it: at the pace it was made for, or faster when it is longer than `WithinSeconds`, which is
	 * nought for no limit. Returns how long it will take.
	 */
	float PlayOneShot(class UAnimSequence* Animation, float WithinSeconds = 0.0f);

	/** Shows it stunned or knocked down. True while it is, and then nothing else says what loops. */
	bool ShowItHeld();
	virtual bool ShowsItsOwnStun() const override { return bDressed && Held.Stunned; }

	/** Whether its brain is in a wind-up, of its mortar alone or of either shot. */
	bool IsLoading(bool bTheMortar) const;

	UPROPERTY(Transient)
	FCataclysmHeldMovements Held;

	UPROPERTY(Transient)
	TObjectPtr<class UAnimSequence> AfraidClip;

	/** Whether its own body is on. */
	bool bDressed = false;

	/** Whether a shot it began to load has not left yet: loading no longer and still owing it, it was stopped. */
	bool bOwesAShot = false;

	/** When its mortar began to load, in world seconds, or before nought while no warning is seen; when the shell left; when it was
	 *  stopped instead, and how far the light had come then. */
	double WarningBeganAt = -1.0;
	double ShellLeftAt = -1.0;
	double WarningStoppedAt = -1.0;
	float WarningIs = 0.0f;
	/** When the barrel of a dying one bursts, in world seconds, or before nought. */
	double BarrelBurstsAt = -1.0;
	FTimerHandle WarningAfterDeath;
};
