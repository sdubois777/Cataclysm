// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Character/CataclysmGatekeeperCharacter.h"
#include "CataclysmPsykerCharacter.generated.h"

class ACataclysmDeviceWire;
class ACataclysmEnemyCharacter;
class ACataclysmGroundZone;
class ACataclysmProjectile;
class ACataclysmTelegraphMarker;
class ACataclysmPsykerBodyCharacter;
class UAnimSequence;

/**
 * The Psyker, the Demonic Cataclysm's boss. Issue #3037, slice S4, pull request P1 of four: the fight on the ground.
 *
 * THE DESIGN is `docs/Proposal_Psyker_Boss_Fight.md`, ruled by the project owner on 2026-12-04, and the subsection
 * "The Psyker, the Demonic Cataclysm's boss" of `docs/Cataclysm_GDD_v2.md`. Its three phases begin at full health, at
 * 65% and when it falls. Pull request P1 built what it does on the ground:
 *
 * - **Mind Lash**, its ordinary attack: a 120 degree cone 3 m out, drawn as a cone.
 * - **Hurled Ruin**: a block thrown flat, bursting 1.5 m where it stops, which stops on anything solid in its way.
 * - **Psychic Echo**: the path its target walked in the last 3 seconds glows for 1.5 seconds and then erupts, and
 *   burns for 5 seconds.
 * - **Soul Anchors**: three at the fight's start, tied to it by drawn tethers; while any stands it takes less damage,
 *   75% times the share still standing, as one "less" multiplier.
 *
 * Pull request P2 builds its air phase, the second:
 *
 * - **Ascension**: at 65% it rises (its mesh, not its capsule) and three Psychic Conduits rise around it; while any
 *   stands it takes 50% less damage. Its ground attacks stop and its air attacks begin.
 * - **The 31% floor**: until it falls its health cannot be brought below 31%, so the conduits cannot be skipped.
 * - **Dive**: it flies along a 4 m wide line and strikes everything on it.
 * - **Mind Rain**: three 2.5 m circles burst under where its target stood in the last few seconds.
 * - **The Fall**: when the last conduit breaks it comes down, takes 50% more damage for 6 seconds, and its third phase
 *   begins on the ground with its ground attacks. **The third phase begins on the conduits, not on health.**
 *
 * Pull request P3 builds its finale, in the third phase:
 *
 * - **Mirror Split**: at 20% it becomes three bodies (`ACataclysmPsykerBodyCharacter`), each holding a third of its
 *   health, which jump to three points spread across the room and hold them. After 20 seconds, or when one is left,
 *   those still standing join again with their health added back together. Killing all three kills it.
 * - **Psychic Collapse**: a ring at its feet, cast as the bodies join and every 20 seconds after, weaker and slower
 *   to cast for each body the player killed, and its full size whatever the kills (the owner, 2026-12-06).
 *
 * NOT YET: pillars that break (P4).
 *
 * IT IS A GATEKEEPER TO THE GAME MODE, which is why it derives from that class: the game mode knows the boss by that
 * class when it records the Cataclysm Boss, seals the stairs, puts it on its rung, saves it and loads it, and the
 * Psyker is the boss in every one of those. It reads the Gatekeeper's archetype row (ruled 2026-12-04: "until there is
 * a reason for its own"), and none of the Gatekeeper's four attacks: `EnemyAbilities` is its own.
 *
 * WHICH CLIP PLAYS WHICH ATTACK WAS CHOSEN FROM THE MEASURED STRIKE TIMES (2026-12-04), PROVISIONAL UNTIL THE OWNER
 * HAS SEEN IT PLAY. The pack, `PsykerEpic`, is not in git and exists only in the main checkout.
 */
UCLASS()
class CATACLYSM_API ACataclysmPsykerCharacter : public ACataclysmGatekeeperCharacter
{
	GENERATED_BODY()

public:
	ACataclysmPsykerCharacter();

	virtual void Tick(float DeltaSeconds) override;

	/** Takes Psychic Pressure's ring away with it: the ring is an actor of its own with no lifespan, and a Psyker
	 *  removed before a frame of its own saw it dead would otherwise leave it on the floor. */
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	/**
	 * Its death, and everything it drew ends with it: every telegraph marker and tether it owns (`TakeAwayWhatItDrew`).
	 * HERE AND NOT IN TICK, because the death switches its Tick off (`ACataclysmEnemyCharacter::HandleDeath`), so a
	 * frame of its own never sees it dead. Issue #3199: the finale's danger area kept sweeping after the Psyker died.
	 */
	virtual void HandleDeath() override;

	virtual TArray<FCataclysmEnemyAbility> EnemyAbilities() const override;
	virtual void UseEnemyAbility(int32 Index, AActor* Target, const FVector& AimedAt) override;
	/** Its Psychic Bolt, low enough to strike a player whatever size it stands at (`PsychicBoltHeightCm`). */
	virtual FVector ShotLeavesFrom(const FVector& AimedAt) const override;
	virtual void BeginEnemyAbilityWindUp(int32 Index, AActor* Target) override;
	virtual void PlayPhaseChangeClip(float Seconds) override;
	virtual bool ResolveBody(bool bIncludeAnimation = true) override;

	/** Mind Lash's reach on the ground. IN THE AIR, THE ROOM'S, so its brain holds it still and turns it to its target
	 *  rather than walking after it: it moves in the air only by diving. */
	virtual float AttackReachCm() const override { return bAirborne ? PsykerAirReachCm : MindLashRadiusCm; }

	/** ITS OWN ATTACK INTERVAL, `PsykerAttackIntervalSeconds`, and not the Gatekeeper's 3.0 (which the Gatekeeper
	 *  keeps): the coordinating session's ruling of 2026-12-05 after the owner's sixth fight. */
	virtual float DesignedSecondsBetweenAttacks() const override { return PsykerAttackIntervalSeconds; }

	/** Rises when its health puts it in phase 2, after its parent has moved it there. */
	virtual void HealthChanged() override;

	/** While it is split apart it attacks nothing (P3): its bodies fight for it. */
	virtual bool TakesNoHostileAction() const override;

	/** While it is split apart nothing finds it and no blow lands on it (P3): its bodies hold its health. */
	virtual bool IsNeverATarget() const override;

	/** 31% of its maximum health until it falls, and nought after it falls or in phase 3. */
	virtual float HealthItCannotFallBelow() const override;

	/** "The Psyker", in the design's own words, rather than the Gatekeeper row's name it reads. */
	virtual FString NameInsteadOfItsRow() const override { return PsykerName; }
	static const TCHAR* PsykerName;

	/** Its own share of a blow: the phase change's, times the Soul Anchors', times the Psychic Conduits'. Never nought. */
	virtual float DamageTakenShareFromItsOwnMechanics() const override;

	/** Which entry of `EnemyAbilities` is which. Order is priority. The ground's three come first, the basic attack
	 *  last of them, and the air's two after, so P1's indices did not move. Only one set can be chosen at a time.
	 *  PSYCHIC BOLT LAST (2026-12-05), after Psychic Collapse, so no index moved and nothing is chosen before it but
	 *  what was chosen before it already. PSYCHIC NOVA AFTER IT (2026-12-05), for the same reason: it is chosen only
	 *  while it is due, and then nothing else is (`EnemyAbilities`). */
	enum : int32
	{
		PsychicEchoAbility = 0,
		HurledRuinAbility = 1,
		MindLashAbility = 2,
		MindRainAbility = 3,
		DiveAbility = 4,
		PsychicCollapseAbility = 5,
		PsychicBoltAbility = 6,
		PsychicNovaAbility = 7,
	};

	// ----------------------------------------------------------------------
	// Phases
	// ----------------------------------------------------------------------

	/** "1, Grounded | 100% to 65%", "2, Ascended | 65% to 30%", "3, Unbound | 30% to 0%". */
	static constexpr float PsykerSecondPhaseHealthFraction = 0.65f;
	static constexpr float PsykerThirdPhaseHealthFraction = 0.30f;

	// ----------------------------------------------------------------------
	// Its pace and the walk-out rule, the coordinating session's rulings of 2026-12-05 after the owner's sixth fight:
	// "I'm not sure what it is, maybe its abilities need shorter cooldowns or something to make it interesting. I
	// think we can assume a player at the end of t1 will have a higher movespeed like I do."
	// ----------------------------------------------------------------------

	/**
	 * 1.5 seconds between its attacks, against the Gatekeeper's 3.0. In the sixth fight the gap from one attack landing
	 * to the next being begun was 3.0 to 3.3 s almost every time: the interval, not the cooldowns, set its pace, 10.3
	 * casts a minute and a threatening one every 8.4 s. 1.5 s is Path of Exile's Sirus's attack time (poedb.tw). Its
	 * brain counts it from the moment an attack LANDS (`ACataclysmEnemyController::LastAttackTime`), so a cycle is the
	 * wind-up and then this; `docs/DECISIONS.md` has the rest.
	 */
	static constexpr float PsykerAttackIntervalSeconds = 1.5f;

	/**
	 * THE WALK-OUT RULE'S SPEED: 5.92 m a second, the owner's character at the end of the first tier, measured by the
	 * fight-start line of the sixth fight ("moves at 592 cm/s"). An area centred on the player has a radius of this
	 * speed times its warning less `WalkOutReactionSeconds`, rounded down to the 10 cm, so a player at this speed
	 * standing at its middle walks out with nothing to spare. 4 m a second, the base walking speed, until the sixth
	 * fight.
	 */
	static constexpr float WalkOutSpeedCmPerSecond = 592.0f;
	static constexpr float WalkOutReactionSeconds = 0.3f;

	/** Every area on the player is warned this long: 1.1 s, which the rule makes 4.7 m at 5.92 m a second. */
	static constexpr float WalkOutWarningSeconds = 1.1f;

	// ----------------------------------------------------------------------
	// Its body, from the PsykerEpic mesh's measured bounds (`tools/measure_psyker_clips.py`, 2026-12-04)
	// ----------------------------------------------------------------------

	/** `SK_PsykerEpic` is 285.6 cm tall, so half of that. Ruled 2026-12-04, provisional until the owner has seen it. */
	static constexpr float PsykerCapsuleHalfHeight = 142.8f;

	/** About the mesh's half depth (68.4 cm): wide enough for the body, narrow enough to path. Its wings, 261 cm
	 *  across, are drawn outside it and take no space. The coordinating session's judgement, 2026-12-04. */
	static constexpr float PsykerCapsuleRadius = 70.0f;

	// ----------------------------------------------------------------------
	// Mind Lash: "Its ordinary attack: a 120 degree cone, 3 m out", warned by "The cone marker, 1.26 s (the rule at
	// 3 m)".
	// ----------------------------------------------------------------------

	static constexpr float MindLashRadiusCm = 300.0f;
	static constexpr float MindLashAngleDegrees = 120.0f;

	/** The design document's rule, `wind-up = 0.4 + radius / 3.5` seconds, at 3 m. */
	static constexpr float MindLashWindUpSeconds = 0.4f + 3.0f / 3.5f;

	/** 150% of a hit: the coordinating session's ruling after the owner's sixth play, 2026-12-05, on the owner's "the
	 *  smaller attacks should probably do more damage". 100%, the basic attack's slot as Dread Cleave's is, until then. */
	static constexpr float MindLashDamagePercent = 150.0f;

	/** THE MARKER ON THE GROUND FOR AT MOST HALF ITS CYCLE. Its brain counts the interval from the landing, so a cycle
	 *  is the wind-up and then `PsykerAttackIntervalSeconds`, and the wind-up is at most half of that when it is no
	 *  longer than the interval. Until 2026-12-05 this compared twice the wind-up with the Gatekeeper's 3.0 s. */
	static_assert(MindLashWindUpSeconds <= PsykerAttackIntervalSeconds,
		"Mind Lash's telegraph would be on the ground for more than half of the cycle its brain runs.");

	// ----------------------------------------------------------------------
	// Hurled Ruin: "Tears a block of floor up and throws it; the block is a projectile that bursts 4.4 m where it
	// stops". Since 2026-12-05 a circle of the burst is drawn where its target stood as the lift began, for the lift
	// and the flight together, 1.4 s; until then it drew no ground marker.
	// ----------------------------------------------------------------------

	/** 4.7 m: 5.92 m/s x (1.1 s - 0.3 s), its lift and its flight, rounded down to the 10 cm (`WalkOutSpeedCmPerSecond`).
	 *  THE RULE OF 2026-12-05, after the owner's third fight ("a player with any decent amount of movespeed is never
	 *  going to get hit by the telegraphed attacks"): an area centred on the player has a radius of the walk-out speed
	 *  times its warning less a 0.3 s reaction, so a player at that speed standing at its middle walks out with nothing
	 *  to spare. The speed was 4 m a second until the sixth fight, when this was 4.4 m over 1.4 s. It was 1.5 m, then
	 *  3 m from the owner's "Bigger, same warning" earlier that day. */
	static constexpr float HurledRuinRadiusCm = 470.0f;

	/** Judgement: Soulfall's 14 m, the Gatekeeper's own reach at range. */
	static constexpr float HurledRuinRangeCm = 1400.0f;

	/** Not at its own feet: the burst, its body and a margin, so it never throws into the ground it stands on. */
	static constexpr float HurledRuinMinimumRangeCm = HurledRuinRadiusCm + PsykerCapsuleRadius + 100.0f;

	/** The lift before the throw: 0.7 s (1.0 s until 2026-12-05). Judgement: kept longer than the clip's 0.672 s
	 *  strike, so the clip still plays at its authored speed; when the warning became 1.1 s after the sixth fight, the
	 *  flight was shortened and the lift kept. */
	static constexpr float HurledRuinWindUpSeconds = 0.7f;

	/** The flight, from the throw to the burst, wherever it is aimed: its speed is fitted to the distance
	 *  (`HurledRuinSpeedFor`), so the block lands as its circle's 1.1 s run out. 0.7 s until the sixth fight of
	 *  2026-12-05; it flew at 12 m a second until earlier that day, so a far throw landed well after a near one. */
	static constexpr float HurledRuinFlightSeconds = 0.4f;

	/** Its speed thrown at its full range. */
	static constexpr float HurledRuinSpeedCmPerSecond = HurledRuinRangeCm / HurledRuinFlightSeconds;

	/** The speed that carries a block `DistanceCm` in `HurledRuinFlightSeconds`. */
	static float HurledRuinSpeedFor(float DistanceCm);

	/** 6 seconds, 8 until the sixth fight of 2026-12-05 (the coordinating session's ruling), so one block is in the air
	 *  at a time and a pillar is not spent in a moment. A split body's own timer is this cooldown too. */
	static constexpr float HurledRuinCooldownSeconds = 6.0f;

	/** 450% of a hit, three times the special slot's 150% it had until then. The coordinating session's ruling,
	 *  2026-12-05, on the owner's "it's ok if they get hit by stuff. This is a gear check as well as a boss fight". */
	static constexpr float HurledRuinDamagePercent = 450.0f;

	// ----------------------------------------------------------------------
	// Psychic Echo: "Marks the path the player has walked in the last 3 s; that path erupts", "The path glows for
	// 1.5 s", leaving "burning ground on the path for 5 s".
	// ----------------------------------------------------------------------

	static constexpr float PsychicEchoPathSeconds = 3.0f;

	/** Ruled 2026-12-04 as a judgement against the 0.61 s the rule gives the proposal's 0.75 m half-width: the path follows the player's
	 *  own past, so they need the time to step off it. */
	static constexpr float PsychicEchoGlowSeconds = 1.5f;

	/** A path 4 m wide, twice the 1 m half-width it was until 2026-12-05, by the owner's "Bigger, same warning". The
	 *  glow is unchanged, so the slowest class has 3.85 m of walking after the reaction for the 2 m out. Judgement:
	 *  the proposal's own figure was 0.75 m, and the 1 m it was built at was the narrowest marker drawn
	 *  (`ACataclysmTelegraphMarker::SmallestUsefulRadiusCm`). */
	static constexpr float PsychicEchoHalfWidthCm = 200.0f;

	/** 250% of a hit, ruled after the owner's sixth play, 2026-12-05, as Mind Lash's 150%; the special slot's 150%
	 *  until then. Its burning ground, `PsychicEchoGroundPercent`, is unchanged. */
	static constexpr float PsychicEchoDamagePercent = 250.0f;

	static constexpr float PsychicEchoGroundSeconds = 5.0f;

	/** Judgement: Soulfall's burning ground, 10% of a hit each second. */
	static constexpr float PsychicEchoGroundPercent = 10.0f;

	/** 8 seconds, 12 until the sixth fight of 2026-12-05 (the coordinating session's ruling), so its 5 s of burning
	 *  ground is still gone before the next. */
	static constexpr float PsychicEchoCooldownSeconds = 8.0f;

	/** How often the path is sampled, and the shortest piece of it marked as one lane. */
	static constexpr float PsychicEchoSampleSeconds = 0.1f;
	static constexpr float PsychicEchoSegmentCm = 200.0f;

	static_assert(PsychicEchoHalfWidthCm >= 100.0f, "A narrower path would not be drawn.");

	/**
	 * The line it says once, the first time it takes a player as its target: how fast that player moves (its movement
	 * component's walk speed, which follows the movement speed stat) and the energy shield and health it holds, so a
	 * play's log can tell an attack outrun from one absorbed. The coordinating session's ruling, 2026-12-05, after the
	 * owner's third fight against it logged neither. PUBLIC FOR TESTS.
	 */
	static FString FightStartLine(const AActor* Player);

	/** Whether it has said `FightStartLine`. */
	bool bSaidTheFightStart = false;

	// ----------------------------------------------------------------------
	// Its steady damage, which is meant to land. The owner, 2026-12-05, verbatim: "Also, make sure that boss actually does damage. Not everything needs to be some slow wind up ability the player can dodge, it's ok if they get hit by stuff. This is a gear check as well as a boss fight".
	// Three sources, and none of them a telegraph: a quick cast, an aura held on while it lives, and shots from its
	// pillars. Every percentage is of its own hit, and PROVISIONAL: set from the design's "two hits kill" figure
	// for a Cataclysm boss, until a play of the fight measures one of its hits against the owner's character.
	// ----------------------------------------------------------------------

	/** Psychic Bolt: a flat bolt with no marker, the design's quick cast, in the shape of the Corrupted Sentinel's Siege
	 *  Bolt: half a metre wide, at 14 m a second, cast in `FCataclysmEnemyAbility::QuickCastSeconds`. */
	static constexpr float PsychicBoltRadiusCm = 50.0f;
	static constexpr float PsychicBoltSpeedCmPerSecond = 1400.0f;

	/** How far above the floor under it the bolt starts: a metre, as the Void Nexus's Black Shot. FROM THE FLOOR AND NOT FROM
	 *  ITS MIDDLE: at a Cataclysm Boss's size, 2.48832 times, its middle is 3.55 m up and a flat bolt keeps its height, so every
	 *  bolt passed about 1.1 m over the head of a player, who is 1.92 m tall. Ruled 2026-12-21. */
	static constexpr float PsychicBoltHeightCm = 100.0f;

	/** Beyond Mind Lash's reach, so a target within it is lashed and one beyond it is shot. */
	static constexpr float PsychicBoltMinimumRangeCm = MindLashRadiusCm;

	/** 60% of a hit, ruled after the owner's sixth play, 2026-12-05, as Mind Lash's 150%; 30% until then. Its attack
	 *  interval spaces every attack it starts, this one included, so it fires at most once in each 1.5 seconds and
	 *  only when nothing before it in the order is ready. */
	static constexpr float PsychicBoltDamagePercent = 60.0f;

	static_assert(FCataclysmEnemyAbility::QuickCastSeconds + PsychicBoltMinimumRangeCm / PsychicBoltSpeedCmPerSecond
			>= 0.4f + (PsychicBoltRadiusCm / 100.0f + 0.42f) / 3.5f,
		"A Psychic Bolt fired at its nearest could not be stepped around in flight, which the quick cast rule requires.");

	/** Psychic Pressure: everything hostile within 6 m of its middle, struck once a second for as long as it lives.
	 *  "An aura held on for as long as the creature lives" is the cap's one exemption, and 6 m is under the cap
	 *  besides. Judgement: where a player who fights it at arm's length stands. */
	static constexpr float PsychicPressureRadiusCm = 600.0f;

	/** 40% of a hit each second, what standing at it costs, ruled after the owner's sixth play, 2026-12-05. 10% until
	 *  then, and 5% until the owner's second fight that day, where a 2% beam landed about 2.2 health on a
	 *  2734-health character whose defences let 29% through; see `docs/DECISIONS.md`. It still applies none of the
	 *  Psyker's on-hit modifiers (issue #2874). */
	static constexpr float PsychicPressurePercentPerSecond = 40.0f;

	/**
	 * The pillars' shots: each Soul Anchor and Psychic Conduit still standing fires a shot toward where the player
	 * stands, which the player sees in flight and can step out of, so leaving the pillars standing costs health
	 * as well as time. Ruled by the coordinating session on 2026-12-05, replacing a beam that struck once a second, could not be
	 * seen to land and could not be moved out of. The owner, that day: "the beams from the pillars are instant,
	 * undodgeable, an have no projectile you can even see". Shipped games give the same shape to things that must be
	 * broken while they harass: see `docs/DECISIONS.md`.
	 *
	 * Every 6 seconds at 30% of a hit, ruled after the owner's sixth play, 2026-12-05 (every 2 seconds at 10% until
	 * then). Since then a shot that lands applies the Psyker's on-hit modifiers, Infernal Brand's stack among them:
	 * the owner, verbatim, "The pillars' fireballs can probably contribute to infernal brand stacks now since they're
	 * projectiles you can see and dodge". At 6 seconds three pillars standing lay a brand's five stacks in 10 seconds
	 * on a player who never steps aside, and six (anchors and conduits together) in 5 seconds.
	 */
	static constexpr float PillarShotIntervalSeconds = 6.0f;
	static constexpr float PillarShotDamagePercent = 30.0f;

	/** Judgement: half a metre across its radius, as Psychic Bolt is, and slower than it at 10 m a second, as the
	 *  slow shots of a shipped game's harassing adds are. */
	static constexpr float PillarShotRadiusCm = 50.0f;
	static constexpr float PillarShotSpeedCmPerSecond = 1000.0f;

	/** How far past the pillar's own body and the shot's own radius a shot starts, so it starts clear of the pillar. */
	static constexpr float PillarShotClearanceCm = 10.0f;

	/**
	 * How far a pillar shot and a Psychic Bolt fly: ON PAST WHERE THE PLAYER STOOD, to the round boss room's width,
	 * twice `ACataclysmDungeonFloor::RoundRoomWallRadiusCm`, unless a wall, a stone pillar or a blow stops them first.
	 * Ruled by the coordinating session after the owner's seventh play, 2026-12-06. The owner, verbatim: "I think we
	 * need to increase the range of the pillar fireballs". Until then each stopped at the point it was aimed at, so a
	 * player who kept moving had always left that point: in the seventh fight none of about 29 pillar shots and none
	 * of 21 Psychic Bolts struck the player. Still aimed at where the player stood, so a step across the line
	 * dodges it; flying on, it catches a player who backs away along the line, at 10 or 14 m a second against
	 * 5.92. See `docs/DECISIONS.md`.
	 */
	static float SteadyShotReachCm();

	/**
	 * Where a pillar shot or a Psychic Bolt fired from `From` toward `Aim` is sent: on along that line, flat, to
	 * `SteadyShotReachCm` from `From`. `Aim` itself when it is straight above or below `From`, so a shot aimed at its
	 * own feet is refused by `ACataclysmProjectile::Fire` as it was before. PUBLIC FOR TESTS.
	 */
	static FVector OnPastTheAim(const FVector& From, const FVector& Aim);

	/** How often its steady damage lands. */
	static constexpr float SteadyDamageIntervalSeconds = 1.0f;

	/**
	 * Its steady damage at `NowSeconds`, when a pulse is due: the first call only starts the clock, so the first pulse is
	 * a second after it, and one each second after that. Nothing while it takes no hostile action. Called from `Tick`
	 * with the world's time. PUBLIC SO A TEST CAN STEP IT THROUGH TIME.
	 *
	 * @return whether it pulsed
	 */
	bool StepSteadyDamage(float NowSeconds);

	/** One pulse now: Psychic Pressure on everything hostile within its radius. The pillars fire on their own clock
	 *  (`StepPillarShots`). PUBLIC FOR TESTS. @return how many blows it struck */
	int32 PulseSteadyDamage();

	/**
	 * Its pillars' shots at `NowSeconds`, when a volley is due: the first call only starts the clock, so the first
	 * volley is `PillarShotIntervalSeconds` after it, and one each interval after that. Nothing while it takes no
	 * hostile action. Called from `Tick` with the world's time. PUBLIC SO A TEST CAN STEP IT THROUGH TIME.
	 *
	 * @return whether a volley was due and fired
	 */
	bool StepPillarShots(float NowSeconds);

	/**
	 * One volley now: a shot from each pillar still standing, from the pillar's edge toward where `PillarShotTarget`
	 * stands, flat. Each shot applies none of its on-hit modifiers, as the beam it replaces did not. Kept in
	 * `LastPillarShots`. PUBLIC FOR TESTS. @return how many shots it fired
	 */
	int32 FirePillarShots();

	/** Its Soul Anchors and Psychic Conduits still standing, anchors first. */
	TArray<ACataclysmEnemyCharacter*> PillarsStanding() const;

	/** Whom its pillars' shots are fired at: the nearest living player character, or null when there is none. */
	AActor* PillarShotTarget() const;

	/** When its next pulse is due, in world seconds; below nought until the first call starts the clock. */
	float NextSteadyDamageAtSeconds = -1.0f;

	/** When its pillars' next volley is due, in world seconds; below nought until the first call starts the clock. */
	float NextPillarShotAtSeconds = -1.0f;

	/** The shots of its last volley, one a pillar that fired. Read by tests. */
	UPROPERTY(VisibleAnywhere, Category = "Cataclysm|Enemy")
	TArray<TWeakObjectPtr<ACataclysmProjectile>> LastPillarShots;

	/**
	 * Psychic Pressure's edge: a ring on the floor at its 6 m, drawn for as long as it lives and moved with it each
	 * frame (`SpanPressureRing`). Ruled by the coordinating session on 2026-12-05: the aura drew nothing, so the player could not see
	 * where it stopped. Read by tests.
	 */
	UPROPERTY(VisibleAnywhere, Category = "Cataclysm|Enemy")
	TWeakObjectPtr<ACataclysmTelegraphMarker> PressureRing;

	/** The ability whose strike its own markers wait for (`MarkersAwaitAbility`), and how many it holds. Read by tests. */
	int32 AbilityItsMarkersAwait() const { return MarkersAwaitAbility; }
	int32 MarkersItHoldsForTheStrike() const { return MarkersAwaitingTheStrike.Num(); }

	/** The ring's middle colour, sRGB hex: violet, apart from the telegraph's red, which means an attack about to
	 *  land. The colour the pillars' beams were drawn in. */
	static const TCHAR* PsychicPressureRingColourHex;

	/** Draws Psychic Pressure's ring under it, or moves the one drawn to under it. PUBLIC FOR TESTS. */
	void SpanPressureRing();

	/** The last bolt it fired. Read by tests. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Cataclysm|Enemy")
	TObjectPtr<ACataclysmProjectile> LastBoltFired;

	static const TCHAR* PsychicBoltTags;
	static const TCHAR* PsychicPressureTags;
	static const TCHAR* PillarShotTags;

	// ----------------------------------------------------------------------
	// Soul Anchors: "three anchors stand at the room's edge, each tied to the Psyker by a visible tether. While any
	// stands, the Psyker takes less damage: 75% less with every anchor standing, and that share of 75% for fewer".
	// ----------------------------------------------------------------------

	static constexpr int32 SoulAnchorCount = 3;
	static constexpr float SoulAnchorsMostLessFraction = 0.75f;

	/** Judgement: 12 m from where it stands when they rise, a third of the way round from each other. The smallest
	 *  boss room is 40 m across, and the arena of slice S3 will place them on its own edge. */
	static constexpr float SoulAnchorRingRadiusCm = 1200.0f;

	/** Judgement, ruled by the coordinating session on 2026-12-05 under the owner's delegation: each holds 30% of the
	 *  Psyker's own maximum health. It was 5%, and the owner found "the things that spawn that you have to destroy
	 *  need a lot more health as well. They died in seconds", and chose "About 10 seconds each". 30% is about ten
	 *  seconds each for the owner's level 18 character, measured at about 8,000 a second on an unarmoured pillar; a
	 *  different build breaks them faster or slower. The alternative held back until play, giving the pillars the
	 *  Psyker's own armour at a smaller share, is recorded in `docs/DECISIONS.md`. */
	static constexpr float SoulAnchorHealthFraction = 0.30f;

	/**
	 * Raises the three Soul Anchors and their tethers, once. Called from `Tick` the first time it has a maximum health
	 * (a spawner sets it after `BeginPlay`). PUBLIC SO A TEST CAN RAISE THEM ITSELF.
	 *
	 * @return how many it raised
	 */
	int32 RaiseSoulAnchors();

	/** How many of its Soul Anchors still stand. */
	int32 SoulAnchorsStanding() const;

	/** The share of a blow its anchors let through: 1 - 0.75 x standing / raised. */
	float SoulAnchorsDamageTakenShare() const;

	UPROPERTY(VisibleAnywhere, Category = "Cataclysm|Enemy")
	TArray<TWeakObjectPtr<ACataclysmEnemyCharacter>> SoulAnchors;

	UPROPERTY(VisibleAnywhere, Category = "Cataclysm|Enemy")
	TArray<TWeakObjectPtr<ACataclysmDeviceWire>> SoulAnchorTethers;

	/** How many it raised: three, once. Zero until then. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Cataclysm|Enemy")
	int32 SoulAnchorsRaised = 0;

	/**
	 * Set the first time it has a maximum health when its health is then at or below 65%: a fight loaded past phase 1
	 * raises no anchors, which belong to phase 1. The coordinating session's ruling, 2026-12-04.
	 */
	bool bSoulAnchorsPassedOver = false;

	// ----------------------------------------------------------------------
	// The air phase, P2: "It plays FlyingUP and hovers. Ground attacks stop; air attacks begin" (the phases table).
	// ----------------------------------------------------------------------

	/**
	 * "While it is in the air its health cannot fall below 31%; damage past that is lost" (the owner's answer of
	 * 2026-12-04: "Keep ban + 31% floor").
	 *
	 * HELD FROM THE FIGHT'S START UNTIL THE FALL, not only in the air. A judgement: the blow that carries it past 65% is
	 * written before it rises, so a floor held only in the air would let one large blow take it from 66% to 10% and
	 * skip the conduits, which "a player cannot skip the conduits by dealing damage" forbids. On the ground in phase 1
	 * its health is above 65%, so no blow but that one ever reaches the floor.
	 */
	static constexpr float PsykerAirHealthFloorFraction = 0.31f;

	static_assert(PsykerAirHealthFloorFraction > PsykerThirdPhaseHealthFraction,
		"A floor at or below the third phase's threshold would let damage end the air phase, which the conduits end.");

	/** "Three Psychic Conduits rise around the room. While any conduit stands, it takes 50% less damage: 50% with one
	 *  conduit or with all of them, not 50% for each". */
	static constexpr int32 PsychicConduitCount = 3;
	static constexpr float PsychicConduitsLessFraction = 0.5f;

	/** Judgement, the anchors' figure: each holds 30% of the Psyker's own maximum health (5% until 2026-12-05). */
	static constexpr float PsychicConduitHealthFraction = 0.30f;

	/** Judgement: the anchors' 12 m ring, turned 60 degrees so that a conduit never rises on an anchor. */
	static constexpr float PsychicConduitRingRadiusCm = 1200.0f;
	static constexpr float PsychicConduitRingTurnDegrees = 60.0f;

	/**
	 * Judgement: how far its body rises while it flies, IN THE WORLD, whatever its size. "Animation and a raised mesh
	 * only, with the capsule left on the floor, so every skill still reaches it". 300 cm of its mesh's own space until
	 * 2026-12-05, which the Cataclysm Boss rung's 2.48832 scale made 746 cm: seen from the camera's 60 degrees, a
	 * body that high is drawn about 4.3 m beyond where it stands (746 / tan 60), past the wall it has dived to. The owner: "he's just flying way
	 * too high. You can only see his shadow". `Ascend` divides by its scale.
	 */
	static constexpr float PsykerHoverHeightCm = 150.0f;

	/** Its reach in the air: further than any room, so its brain never walks it. */
	static constexpr float PsykerAirReachCm = 10000.0f;

	/** The phase given to an attack it cannot use where it is now, the ground's in the air and the air's on the ground:
	 *  a phase no fight reaches, so `ACataclysmEnemyController::ChooseAbility` skips it. */
	static constexpr int32 PhaseNeverReached = 1000;

	// Dive: "Flies across the room along a line and strikes everything on it, then hovers at the far end", warned by
	// "The line marker, 9.4 m wide (radius 4.7 m); proposed 1.1 s". "Heavy hit". 4 m wide, then 8 m, until the
	// owner's third fight on 2026-12-05, then 9.6 m over 1.5 s until the sixth: 4.7 m is 5.92 m/s x (1.1 s - 0.3 s),
	// rounded down to the 10 cm, the rule for an area centred on the player, so a player at that speed on the line's
	// middle steps off with nothing to spare. Since the third fight the line runs to the round room's wall, the room's
	// length when it dives from the middle; it draws the line itself.

	static constexpr float DiveHalfWidthCm = 470.0f;
	static constexpr float DiveWindUpSeconds = 1.1f;

	/** Judgement: Hurled Ruin's 14 m, the Gatekeeper's reach at range. The line's length where there is no round room
	 *  to run to the wall of (`DiveLaneEndFor`). Until the sixth fight of 2026-12-05 it was also how far it chose Dive
	 *  from, and a player more than 14 m from it in the air was never dived at; it chooses from `PsykerAirReachCm`
	 *  since. */
	static constexpr float DiveLengthCm = 1400.0f;

	/** Judgement: 20 m a second, so the 14 m are crossed in 0.7 s, the Warden's Stampede's run. */
	static constexpr float DiveSpeedCmPerSecond = 2000.0f;

	/** 600% of a hit, three times the 200% it had until then: the coordinating session's ruling, 2026-12-05, with
	 *  Hurled Ruin's. */
	static constexpr float DiveDamagePercent = 600.0f;

	/** Judgement: Hurled Ruin's 8 seconds. */
	static constexpr float DiveCooldownSeconds = 8.0f;

	// Mind Rain: "Marks three circles of 4.7 m, one every 0.7 s, each where the player stands as it is placed; each
	// bursts", "Each circle, proposed 1.1 s". 2.5 m, then 4 m on the player's recent positions, until the owner's third
	// fight on 2026-12-05: circles on where the player had been never struck a player who kept moving. 4.4 m over
	// 1.4 s until the sixth fight; 4.7 m is 5.92 m/s x (1.1 s - 0.3 s), rounded down to the 10 cm, the rule for an
	// area centred on the player.

	static constexpr int32 MindRainCircleCount = 3;
	static constexpr float MindRainRadiusCm = 470.0f;
	static constexpr float MindRainWindUpSeconds = 1.1f;

	/** Judgement: one circle placed every 0.7 s, less than its warning, so two are on the ground at once. */
	static constexpr float MindRainSpacingSeconds = 0.7f;

	/** 450% of a hit for each circle, three times the special slot's 150% it had until then: the coordinating
	 *  session's ruling, 2026-12-05, with Hurled Ruin's. */
	static constexpr float MindRainDamagePercent = 450.0f;

	/** 4 seconds, 6 until the sixth fight of 2026-12-05 (the coordinating session's ruling), so it rains between
	 *  dives. */
	static constexpr float MindRainCooldownSeconds = 4.0f;

	/** THE THREE AREAS ON THE PLAYER FOLLOW THE WALK-OUT RULE: each warned `WalkOutWarningSeconds`, and each no wider than
	 *  the rule allows and within 10 cm of it. */
	static constexpr float WalkOutRadiusCm = WalkOutSpeedCmPerSecond * (WalkOutWarningSeconds - WalkOutReactionSeconds);
	static_assert(HurledRuinWindUpSeconds + HurledRuinFlightSeconds > WalkOutWarningSeconds - 0.001f
		&& HurledRuinWindUpSeconds + HurledRuinFlightSeconds < WalkOutWarningSeconds + 0.001f
		&& MindRainWindUpSeconds == WalkOutWarningSeconds && DiveWindUpSeconds == WalkOutWarningSeconds,
		"Hurled Ruin's lift and flight, Mind Rain's wind-up and Dive's are each the walk-out warning.");
	static_assert(HurledRuinRadiusCm <= WalkOutRadiusCm && HurledRuinRadiusCm > WalkOutRadiusCm - 10.0f
		&& MindRainRadiusCm <= WalkOutRadiusCm && MindRainRadiusCm > WalkOutRadiusCm - 10.0f
		&& DiveHalfWidthCm <= WalkOutRadiusCm && DiveHalfWidthCm > WalkOutRadiusCm - 10.0f,
		"Hurled Ruin's burst, Mind Rain's circles and Dive's line each follow the walk-out rule.");

	// The Fall: "The last conduit breaks; it falls, lands and takes 50% more damage for 6 seconds", "FlyingDN, then a
	// ring at its feet showing the window".

	static constexpr float TheFallDamageTakenMultiplier = 1.5f;
	static constexpr float TheFallSeconds = 6.0f;

	/** Judgement: Mind Lash's 3 m, the ground it strikes, so standing in the ring is standing where it hits. */
	static constexpr float TheFallRingRadiusCm = 300.0f;

	/** Whether it is in the air: from Ascension until The Fall. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Cataclysm|Enemy")
	bool bAirborne = false;

	/** Whether it has fallen. Once, and never back up. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Cataclysm|Enemy")
	bool bHasFallen = false;

	/**
	 * Rises: raises its mesh, plays FlyingUP, raises the Psychic Conduits, and changes which attacks it can choose.
	 * Once. Called when it reaches phase 2, from `HealthChanged` and from `Tick` (a loaded fight). PUBLIC FOR TESTS.
	 *
	 * @return whether it rose
	 */
	bool Ascend();

	/**
	 * ITS DIVE PASSES OVER ITS ROOM'S STONE PILLARS. The owner's ruling on issue #3198, 2026-12-06, "Flies over pillars
	 * (Recommended)": the dive passes over the pillars to the end of its line; the pillars still shelter the player from
	 * the finale and still block the player. While it is in the air every standing `ACataclysmBreakablePillar` is added,
	 * and its only charge, there or anywhere, is the Dive. See `ACataclysmEnemyCharacter::AddWhatItsChargePassesOver`.
	 */
	virtual void AddWhatItsChargePassesOver(FCollisionQueryParams& Params) const override;

	/**
	 * Falls: lowers its mesh, plays FlyingDN, takes 50% more for 6 seconds, draws the ring, and begins phase 3 on the
	 * ground. Once. Called from `Tick` when no conduit stands. PUBLIC FOR TESTS.
	 *
	 * NO PHASE CHANGE BEGINS: a judgement. The fall is this phase's change, and 90% less for its first 2 seconds would
	 * take a third of the window the design gives as the reward for breaking the conduits.
	 *
	 * @return whether it fell
	 */
	bool BeginTheFall();

	/** Raises the three Psychic Conduits, once, as `RaiseSoulAnchors` raises the anchors. @return how many it raised */
	int32 RaisePsychicConduits();

	/** How many of its Psychic Conduits still stand. */
	int32 PsychicConduitsStanding() const;

	/** The share of a blow its conduits let through: a half while it is in the air and any stands, else the whole. */
	float PsychicConduitsDamageTakenShare() const;

	UPROPERTY(VisibleAnywhere, Category = "Cataclysm|Enemy")
	TArray<TWeakObjectPtr<ACataclysmEnemyCharacter>> PsychicConduits;

	UPROPERTY(VisibleAnywhere, Category = "Cataclysm|Enemy")
	TArray<TWeakObjectPtr<ACataclysmDeviceWire>> PsychicConduitTethers;

	/** How many it raised: three, once. Zero until then. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Cataclysm|Enemy")
	int32 PsychicConduitsRaised = 0;

	/**
	 * Mind Rain's course at `NowSeconds`: places each circle still to come whose time has come, where its target
	 * stands then, and bursts each circle whose warning has run out. Each frame from `Tick`, and as its wind-up ends.
	 * PUBLIC FOR TESTS, which step it at the times they choose.
	 */
	void StepTheRain(float NowSeconds);

	/** The circles placed and not yet burst, and when each bursts, in world seconds. Read by tests. */
	TArray<FVector> MindRainCircles;
	TArray<float> MindRainBurstAtSeconds;

	/** How many circles this rain has placed, and how many have burst. Read by tests. */
	int32 MindRainCirclesPlaced = 0;
	int32 MindRainCirclesBurst = 0;

	/**
	 * Where Dive's line ends from `Start` along `Facing`: at the round room's wall, less its body, when `bHasRoom` and
	 * `Start` is inside it; `DiveLengthCm` along `Facing` otherwise. PUBLIC FOR TESTS.
	 */
	static FVector DiveLaneEndFor(const FVector& Start, const FVector& Facing, bool bHasRoom, const FVector& RoomCentre,
								  float WallRadiusCm, float BodyRadiusCm = PsykerCapsuleRadius);

	/** `Where`, moved in along the floor until its body of `BodyRadiusCm` is inside a round room's wall: unmoved when it
	 *  already is. PUBLIC FOR TESTS. */
	static FVector KeptInsideTheWall(const FVector& Where, const FVector& RoomCentre, float WallRadiusCm,
									 float BodyRadiusCm);

	/** How far its body rises in the world while it flies: `PsykerHoverHeightCm`, at any size. Read by tests. */
	float HoverRiseInTheWorldCm() const;

	/** What strikes it in the air is drawn on the body up there, and not at the capsule it left on the floor. */
	virtual float SeenRisenCm() const override { return HoverRiseInTheWorldCm(); }

	/** How far its mesh's feet stand above the floor under its capsule, measured from the two components as they are
	 *  now: about `PsykerHoverHeightCm` while it flies, about nought on the ground. PUBLIC FOR TESTS. */
	float FeetAboveTheFloorCm() const;

	/**
	 * The line it says as it reaches its hover: how high its feet stand above the floor, against the designed
	 * `PsykerHoverHeightCm`, and where. The coordinating session's ruling, 2026-12-05: the owner's sixth fight could not
	 * say how high it flew. Said by `Ascend`, which raises it in one step. PUBLIC FOR TESTS.
	 */
	static FString HoverLine(const AActor* Psyker, float FeetAboveTheFloorCm);

	/**
	 * The round boss room it fights in: its centre on the floor and its wall's radius. False where there is none, as in
	 * a test world with no floor built.
	 */
	bool FindItsRoom(FVector& OutCentre, float& OutWallRadiusCm) const;

	/** The end of the line Dive drew as its wind-up began, which it runs to; and that line's length. */
	FVector DiveLaneEnd = FVector::ZeroVector;
	bool bDiveLaneDrawn = false;
	float DiveLaneLengthCm = DiveLengthCm;

	/** When Dive's clip reaches its lowest point, measured by `tools/measure_psyker_clips.py` on 2026-12-04
	 *  (`game/docs/enemy-source-assets.md`): put at the middle of the dive, so it is lowest where the line is crossed. */
	static constexpr float DiveLowestPointSeconds = 1.125f;
	static constexpr float DiveClipSeconds = 2.5f;

	/** The wait from the start of Dive's wind-up to the start of its clip, for a line of `DiveLengthCm`, and for a line
	 *  of `LaneLengthCm`. */
	static float DiveDelaySeconds();
	static float DiveDelaySecondsFor(float LaneLengthCm);

	// ----------------------------------------------------------------------
	// Mirror Split, P3: "It becomes three bodies, each holding a third of its remaining health, which jump to three
	// points 22.5 m apart around the room and hold them" (the attacks table, row 9).
	// ----------------------------------------------------------------------

	/** "Once, when the Psyker's health reaches 20%, in phase 3". */
	static constexpr float MirrorSplitHealthFraction = 0.20f;

	/** "It becomes three bodies, each holding a third of its remaining health". */
	static constexpr int32 MirrorSplitBodyCount = 3;

	/** EACH BODY HOLDS 2.5 TIMES ITS THIRD, ruled after the owner's sixth play, 2026-12-05: in that fight the bodies
	 *  were struck from the split onward, through the 3.25 second dodge and jump, and took 45,714 in 12.2 seconds, so
	 *  they died before they acted. A multiplier on the share, so it scales with the rung and the contributions
	 *  as the share does. */
	static constexpr float MirrorSplitBodyHealthMultiplier = 2.5f;

	/** ITS OWN HEALTH WHILE IT IS SPLIT AND WHEN ITS BODIES JOIN: what its living bodies have left, divided by
	 *  `MirrorSplitBodyHealthMultiplier`. Ruled by the coordinating session, 2026-12-05, so the split adds no health
	 *  and takes none away: with nothing dealt it joins with the health it split at, and a blow on a body counts
	 *  1/2.5 of itself against the whole. The per-frame step and `FinishTheJoin` both call it, so the boss bar and
	 *  the joined Psyker cannot read two scales, and a save made while it is split stores at most its split health,
	 *  so a load splits again at once. */
	static constexpr float HealthFromItsBodies(float LeftInItsLivingBodies)
	{
		return LeftInItsLivingBodies / MirrorSplitBodyHealthMultiplier;
	}

	/** "Three points on a circle of 13 m radius around the room's centre, 120 degrees apart, so each pair is 22.5 m
	 *  apart". */
	static constexpr float MirrorSplitCircleRadiusCm = 1300.0f;

	/** "After 20 seconds (counted from the landing), or at once when only one body is left". */
	static constexpr float MirrorSplitHoldSeconds = 20.0f;

	/** "Dodge, 1.208 s, then Jump, 2.042 s": the bodies leave together in the jump and land on their markers. */
	static constexpr float MirrorSplitDodgeSeconds = 1.208f;
	static constexpr float MirrorSplitJumpSeconds = 2.042f;

	/** The ring at each landing point: the smallest a marker is drawn at. The coordinating session's judgement,
	 *  2026-12-04: the landing does no damage, so the ring is information and not a telegraph. */
	static constexpr float MirrorSplitLandingRingRadiusCm = 100.0f;

	static_assert(MirrorSplitHealthFraction < PsykerThirdPhaseHealthFraction, "The split is in the third phase.");

	/** Where the split is in its course. */
	enum class EMirrorSplit : uint8
	{
		NotYet,
		/** Its bodies are on their way out to their points. */
		JumpingOut,
		/** Its bodies hold their points. */
		Holding,
		/** Those still standing are on their way back to the middle. */
		Joining,
		/** One again, casting Psychic Collapse. */
		Joined,
		/** Every body was killed, and so was it. */
		AllKilled,
	};

	EMirrorSplit MirrorSplit = EMirrorSplit::NotYet;

	/** From the split until the bodies have joined or all died: it is hidden, holds their health and is no target. */
	bool IsSplitApart() const
	{
		return MirrorSplit == EMirrorSplit::JumpingOut || MirrorSplit == EMirrorSplit::Holding
			|| MirrorSplit == EMirrorSplit::Joining;
	}

	/** Whether it should split now: in phase 3, on the ground, alive, at or below 20%, and not split before. */
	bool ShouldSplit() const;

	/**
	 * Splits: three bodies, each a third of its health and carrying what it carries (`TakeTheStatsOf`), jump to their
	 * points while it hides. Once. Called from `Tick`. PUBLIC FOR TESTS.
	 *
	 * @return whether it split
	 */
	bool BeginMirrorSplit();

	/**
	 * The split's course at `NowSeconds`: its health kept equal to its bodies', the landing, the join after 20 seconds
	 * or at one body left, and its death when none is left. Called from `Tick` with the world's time. PUBLIC SO A TEST
	 * CAN STEP IT THROUGH TIME.
	 */
	void StepMirrorSplit(float NowSeconds);

	/**
	 * Where its bodies land: `MirrorSplitBodyCount` points on the 13 m circle round `Centre`, turned so `Player` is
	 * half way between two of them, each moved off a pillar or wall it would land in to the nearest open floor along
	 * the line to the centre, and onto the navigation mesh where there is one. PUBLIC FOR TESTS.
	 */
	TArray<FVector> MirrorSplitLandingPoints(const FVector& Centre, const FVector& Player) const;

	/** Its bodies, in the order they were raised. */
	UPROPERTY(VisibleAnywhere, Category = "Cataclysm|Enemy")
	TArray<TWeakObjectPtr<ACataclysmPsykerBodyCharacter>> SplitBodies;

	/** How many of its bodies still stand. */
	int32 SplitBodiesStanding() const;

	/** How many the player killed before the join, which sets Psychic Collapse. Read at the join. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Cataclysm|Enemy")
	int32 BodiesKilledAtTheJoin = 0;

	/**
	 * The middle of its fight: where it stood the first time it had a maximum health. The coordinating session's
	 * judgement, 2026-12-04: the split's circle is centred here and the bodies join here, not where it has been walked
	 * to by 20%. In a boss room it starts at the centre. A fight loaded from a save takes where it stands at the load.
	 */
	FVector FightCentre = FVector::ZeroVector;
	bool bHasFightCentre = false;

	/** When the split's present stage began, in world seconds. */
	float MirrorSplitStageBeganAtSeconds = 0.0f;

	/**
	 * EACH BODY THROWS HURLED RUIN ON ITS OWN COOLDOWN (`HurledRuinCooldownSeconds`), its first this long after it
	 * lands: as it lands, 0.3 s after and 0.6 s after for the first, second and third body raised, so the three throws
	 * are spread rather than together. The coordinating session's ruling, 2026-12-05, after the owner: "When he splits
	 * into his mirrors they just mostly stand around for a long time doing nothing? Youd expect them to launch their
	 * big fireball attacks and try to kill you from range". 1 s, 3.5 s and 6 s until the sixth fight that day, in which
	 * the first body killed died about 1.6 s after it landed, before its first throw landed.
	 */
	static constexpr float MirrorSplitFirstRuinSecondsFirst = 0.0f;
	static constexpr float MirrorSplitFirstRuinSecondsSecond = 0.3f;
	static constexpr float MirrorSplitFirstRuinSecondsThird = 0.6f;

	/** The first throw of the body raised `BodyIndex`-th, from 0, in seconds after it lands; the third's for any later
	 *  one. */
	static float MirrorSplitFirstRuinSecondsFor(int32 BodyIndex);

	/** A body's seconds between attacks: 2.0, so its Psychic Bolt is cast from range between its throws. The
	 *  coordinating session's ruling, 2026-12-05, when the Psyker's own was 3.0; it is 1.5 since the sixth fight. */
	static constexpr float MirrorSplitBodyAttackIntervalSeconds = 2.0f;

	// ----------------------------------------------------------------------
	// Psychic Collapse, P3: "a ring at its feet, cast as the bodies join and every 20 seconds after. Its size and damage
	// depend on how many bodies the player killed" (the attacks table, row 10).
	// ----------------------------------------------------------------------

	/**
	 * ITS RADIUS, WHATEVER BODIES ARE KILLED: 22 m, so from the room's middle it reaches the round room's 22 m wall and
	 * only cover escapes it. The project owner, 2026-12-06: "For the finale attack, I think we should keep it at it's
	 * full size regardless of how many of them you kill. Killing the mirrors only lowers damage and cast speed."
	 * Until then it shrank by a third a kill, 14.7 m with one killed and 7.3 m with two (the coordinating session's
	 * table of 2026-12-05, from the owner's "shrink by 33% per one killed").
	 */
	static constexpr float PsychicCollapseRadiusCm = 2200.0f;

	/**
	 * ITS DAMAGE AND WIND-UP WITH 0, 1 AND 2 BODIES KILLED: 100%, 67% and 33% of its damage and of its cast speed, so
	 * its wind-up is 3.1 s divided by that. The project owner, 2026-12-05: "For the finale, it should be bigger if all
	 * 3 of the mirrors remain alive, and shrink by 33% per one killed. Probably can do the same sort of thing for the
	 * damage and cast speed of it too". The figures are the coordinating session's ruling the same day. The size part of
	 * that was replaced on 2026-12-06 (`PsychicCollapseRadiusCm`). Until 2026-12-05 it was a ring at its feet, the
	 * 2-second cap for its body (7.76 m at the Cataclysm Boss rung), at 400% less a third a kill: the owner, "The finale
	 * is a pretty small circle".
	 */
	static constexpr float PsychicCollapseDamagePercentNoneKilled = 2600.0f;
	static constexpr float PsychicCollapseDamagePercentOneKilled = 1740.0f;
	static constexpr float PsychicCollapseDamagePercentTwoKilled = 860.0f;
	static constexpr float PsychicCollapseWindUpNoneKilledSeconds = 3.1f;
	static constexpr float PsychicCollapseWindUpOneKilledSeconds = 4.6f;
	static constexpr float PsychicCollapseWindUpTwoKilledSeconds = 9.3f;

	/** "Cast as the bodies join and every 20 seconds after". */
	static constexpr float PsychicCollapseCooldownSeconds = 20.0f;

	/** Its clip, `Attack5` (3.0 s), strikes at 0.994 s (`game/docs/enemy-source-assets.md`, "The Psyker"). */
	static constexpr float PsychicCollapseStrikeSeconds = 0.994f;
	static constexpr float PsychicCollapseClipSeconds = 3.0f;

	static_assert(PsychicCollapseStrikeSeconds < PsychicCollapseClipSeconds, "A clip's strike is inside the clip.");

	/** Its damage and wind-up with `Killed` bodies killed; more than two, which only four bodies reach, takes the
	 *  two-killed figures. Its radius does not depend on the bodies killed: `PsychicCollapseRadiusCm`. */
	static float PsychicCollapseDamagePercentFor(int32 Killed);
	static float PsychicCollapseWindUpFor(int32 Killed);

	/**
	 * Strikes everything hostile within its radius of its room's middle that the cover trace reaches
	 * (`PsychicNovaShelterFor`), so only walls and stone pillars shelter from it, as from the Nova. IT WEARS NO PILLAR:
	 * only the Nova and Hurled Ruin do (the coordinating session's ruling, 2026-12-05). Says one line in the log. Its
	 * brain calls it as the wind-up lands. PUBLIC FOR TESTS. @return how many it struck
	 */
	int32 StrikeWithPsychicCollapse();

	/** How many Psychic Collapses have struck, and the last one's count of those struck and those sheltered. */
	int32 PsychicCollapsesCast = 0;
	int32 LastCollapseStruck = 0;
	int32 LastCollapseSheltered = 0;

	/** When it may cast Psychic Collapse next, in world seconds; the join sets it to the join. */
	float NextPsychicCollapseAtSeconds = 0.0f;

	// ----------------------------------------------------------------------
	// Psychic Nova, every phase: it jumps to the room's middle and strikes the whole room from there, and only what a
	// wall or a stone pillar stands in front of is spared. The coordinating session's ruling, 2026-12-05, after the
	// owner's third fight. COVER WORKS AS A PROJECTILE'S LINE DOES, on the owner's direction the same day: "The easiest
	// way to do the cover part is by making those big attacks behave like projectiles I think. That way they can hit
	// walls and such but wont just go around them." ITS OWN SOUL ANCHORS AND PSYCHIC CONDUITS NEVER BLOCK IT: "The
	// bosses soul anchors and conduits shouldn't be blocking its own attacks by the way". The research is in
	// `docs/DECISIONS.md`; every figure here is a judgement.
	// ----------------------------------------------------------------------

	/** "Jump to the centre": the Jump clip Mirror Split's bodies leave on, at its own length. */
	static constexpr float PsychicNovaJumpSeconds = MirrorSplitJumpSeconds;

	/** "A 2.0 s channel" once it has landed. */
	static constexpr float PsychicNovaChannelSeconds = 2.0f;

	/** The whole warning, the room marked from the jump to the strike: about 4 seconds, as ruled ("Hold the ~4 s
	 *  total warning"). The worst-placed player, at the wall halfway between two pillars, is 13.5 m from shelter:
	 *  3.4 s at 4 m a second, since the stone pillars were halved to 2 m across on 2026-12-06 (11.2 m and 2.8 s
	 *  before). */
	static constexpr float PsychicNovaWindUpSeconds = PsychicNovaJumpSeconds + PsychicNovaChannelSeconds;

	/** 1200% of a hit, three times the 400% it was built with: the coordinating session's ruling, 2026-12-05, with
	 *  Hurled Ruin's. It is escaped by cover, not by walking, so a player in the open is meant to feel it. */
	static constexpr float PsychicNovaDamagePercent = 1200.0f;

	/** Every 20 s, in all phases: counted from the fight's start, then from each Nova's wind-up. The proposal's "every
	 *  25 s" until the owner's sixth fight of 2026-12-05; the coordinating session's ruling then, the low end of the
	 *  20 to 32 s cooldowns of Path of Exile's Sirus's large mechanics. The room's four pillars hold twelve shelters, so
	 *  a player sheltering from every Nova keeps cover for about four minutes. */
	static constexpr float PsychicNovaIntervalSeconds = 20.0f;

	/** "The source is the room's centre at a fixed height", the height it hovers at. Where the Nova is said to come
	 *  from; its cover is traced lower (`PsychicNovaTraceHeightCm`). */
	static constexpr float PsychicNovaSourceHeightCm = PsykerHoverHeightCm;

	static_assert(PsychicNovaWindUpSeconds > 4.0f && PsychicNovaWindUpSeconds < 4.1f, "About 4 s of warning, as ruled.");

	/** How far above its room's floor its cover is traced: over the 60 cm stairs in the room's middle
	 *  (`ACataclysmDungeonStairs`), and under the top of every wall and pillar. A judgement. */
	static constexpr float PsychicNovaTraceHeightCm = 100.0f;

	/** How many rays its danger area is drawn from: one each half degree, 19 cm apart at the 22 m wall. */
	static constexpr int32 PsychicNovaRays = 720;

	/** How often its danger area is traced again while it is up, so a pillar broken in the channel stops sheltering on
	 *  the floor as it stops sheltering from the strike. */
	static constexpr float PsychicNovaRedrawSeconds = 0.25f;

	/** How far past its room's wall its rays are traced, so the wall and not the range is what stops them, and a
	 *  doorway's gap is marked as far as the strike reaches. */
	static constexpr float PsychicNovaTracePastTheWallCm = 400.0f;

	/**
	 * THE ONE FUNCTION THAT DECIDES COVER, for the strike and for the drawn danger area alike: how far a straight line
	 * from `From` toward `Toward`, level at `From`'s height, reaches before something solid stops it, up to `MaxCm`.
	 * Traced on the Visibility channel, the one a projectile's flight stops on (`ACataclysmProjectile::TraceStep`), and
	 * STOPPED ONLY BY STATIC WORLD GEOMETRY: a part whose object type is WorldStatic, as the room's walls, floor and
	 * stone pillars are (the "BlockAll" profile). NO PAWN MEETS IT IN PLAY: a player, a minion, a turret, a deployed
	 * trap (a minion), a creature, and the Soul Anchors and Psychic Conduits, which are creatures, are pawns, and the
	 * engine's Pawn and CharacterMesh profiles their capsules and meshes take both ignore Visibility. A PAWN THAT DID
	 * BLOCK IT IS PASSED THROUGH and the line traced on; the object-type check would pass it as well, since a
	 * capsule's type is Pawn, and both are kept. So is any other part that is not static geometry, the coordinating
	 * session's requirement of
	 * 2026-12-05: "Make sure nothing else that is not room geometry blocks it". `Ignore` is passed through as well.
	 * PUBLIC FOR TESTS.
	 * @param OutCover  what stopped it, or null when nothing did
	 */
	static float ReachAlongCm(const UWorld* World, const FVector& From, const FVector& Toward, float MaxCm,
							  const AActor* Ignore, AActor** OutCover = nullptr);

	/** Where its cover is traced from: its room's middle, `PsychicNovaTraceHeightCm` above the floor. */
	FVector PsychicNovaTraceOrigin() const;

	/** How far its rays and its strike reach: its room's wall and `PsychicNovaTracePastTheWallCm` past it. */
	float PsychicNovaTraceRangeCm() const;

	/** What stops a Nova before `Where`, or null when it reaches it: `ReachAlongCm` from `PsychicNovaTraceOrigin`. */
	AActor* PsychicNovaShelterFor(const FVector& Where) const;

	/** The reach of each of its `PsychicNovaRays` rays from `PsychicNovaTraceOrigin`, ray `i` at i/N of a turn from +X,
	 *  traced no further than `MaxCm` (its whole range when 0 or less): `ReachAlongCm` again, so the drawn area is the
	 *  strike's own answer. */
	TArray<float> PsychicNovaReachByRay(float MaxCm = 0.0f) const;

	/** Where a Nova comes from: its room's middle at `PsychicNovaSourceHeightCm`, or the middle of its fight with no
	 *  round room found. */
	FVector PsychicNovaSource() const;

	/** Whether a Nova is due at `NowSeconds`: never before its fight has a middle, nor with no round room. */
	bool IsPsychicNovaDue(float NowSeconds) const;

	/** Strikes everything hostile its trace reaches. Its brain calls it as the wind-up lands. PUBLIC FOR TESTS.
	 *  @return how many it struck */
	int32 StrikeWithPsychicNova();

	/** When the next Nova is due, in world seconds: unset (never) until its fight has a middle. */
	float NextPsychicNovaAtSeconds = TNumericLimits<float>::Max();

	/** The round room it fights in, found once (`FindItsRoom`). */
	bool bHasNovaRoom = false;
	FVector NovaRoomCentre = FVector::ZeroVector;
	float NovaWallRadiusCm = 0.0f;

	/** The danger area drawn for the Nova or the Psychic Collapse being wound up (`ACataclysmTelegraphMarker::ShowReach`).
	 *  Read by tests. */
	TWeakObjectPtr<ACataclysmTelegraphMarker> NovaDangerArea;

	/** How far that area's rays are traced: no further than a Psychic Collapse's radius, or the Nova's whole range when
	 *  this is 0 or less. */
	float NovaDangerReachCm = 0.0f;

	/** When `NovaDangerArea` was last traced, in world seconds. */
	float NovaDangerTracedAtSeconds = 0.0f;

	/** Traces the danger area again once `PsychicNovaRedrawSeconds` have passed since it was last traced, and redraws it
	 *  if any ray's reach moved. Each frame, from `Tick`; PUBLIC FOR TESTS, which pass the time. @return whether it
	 *  redrew */
	bool RedrawNovaDangerArea(float NowSeconds);

	/** How many Novas have struck, and the last one's count of those struck and those sheltered. Read by tests. */
	int32 PsychicNovasCast = 0;
	int32 LastNovaStruck = 0;
	int32 LastNovaSheltered = 0;

	/** How many stone pillars the last Nova took a block from: each that sheltered a player, once whatever it
	 *  sheltered. Read by tests. */
	int32 LastNovaPillarsWorn = 0;

	/** How many stone pillars still stood after the last Nova's blocks, and how many blocks they had left between them.
	 *  Said on its line. Read by tests. */
	int32 LastNovaPillarsStanding = 0;
	int32 LastNovaBlocksLeft = 0;

	/** The stone pillars standing in its world now, and the blocks they have left between them. */
	int32 BreakablePillarsStanding(int32& OutBlocksLeft) const;

	// ----------------------------------------------------------------------
	// Its jump: Mirror Split's bodies to their points, and the Psyker to its room's middle for a Nova
	// ----------------------------------------------------------------------

	/**
	 * Jumps to `To`: stands still for `WaitSeconds` playing the Dodge clip, then flies there over `JumpSeconds` playing
	 * the Jump clip, and lands. From `NowSeconds`, in world seconds. With no wait it plays the Jump clip at once. On the
	 * split body until 2026-12-05, when the Nova needed it on the Psyker.
	 */
	void BeginJump(const FVector& To, float WaitSeconds, float JumpSeconds, float NowSeconds);

	/** The jump's course at `NowSeconds`. Called each frame; public so a test can step it. */
	void StepTheJump(float NowSeconds);

	/** Ends a jump at once, down on the floor under where it is: as it dies, and as it splits. */
	void StopTheJump();

	/** Between `BeginJump` and the landing. */
	bool bJumping = false;

	/** How high the jump's arc rises at its middle. A look, nothing reads it. */
	static constexpr float JumpArcHeightCm = 300.0f;

	// ----------------------------------------------------------------------
	// The path it remembers, and what it leaves
	// ----------------------------------------------------------------------

	/** Where its target stood, sampled every `PsychicEchoSampleSeconds`, oldest first; kept for
	 *  `PsychicEchoPathSeconds`. PUBLIC SO A TEST CAN WRITE A PATH. */
	TArray<FVector> RememberedPath;
	TArray<float> RememberedPathTimes;

	/** Adds one point of its target's path at `AtSeconds` and forgets what is older than the echo reaches. */
	void RememberPathPoint(const FVector& Where, float AtSeconds);

	/** The path the echo will erupt along, as lanes of at least `PsychicEchoSegmentCm`, frozen when its glow
	 *  begins. Read by tests. */
	TArray<TPair<FVector, FVector>> EchoLanes;

	/** The ground each lane left burning. Read by tests. */
	UPROPERTY(VisibleAnywhere, Category = "Cataclysm|Enemy")
	TArray<TObjectPtr<ACataclysmGroundZone>> EchoGroundLeftBurning;

	/** The last block it threw. Read by tests. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Cataclysm|Enemy")
	TObjectPtr<ACataclysmProjectile> LastRuinHurled;

	/** What its attacks are, as gameplay tags. */
	static const TCHAR* MindLashTags;
	static const TCHAR* HurledRuinTags;
	static const TCHAR* PsychicEchoTags;

	// ----------------------------------------------------------------------
	// Its art, PROVISIONAL until the editor run
	// ----------------------------------------------------------------------

	static const TCHAR* PsykerMeshPath;
	static const TCHAR* PsykerAnimationFolder;
	static const TCHAR* PsykerIdleName;
	static const TCHAR* PsykerWalkName;
	static const TCHAR* MindLashClipName;
	static const TCHAR* HurledRuinClipName;
	static const TCHAR* PsychicEchoClipName;
	static const TCHAR* PhaseChangeClipName;
	static const TCHAR* PsykerDeathClipName;
	static const TCHAR* AscensionClipName;
	static const TCHAR* TheFallClipName;
	static const TCHAR* HoverClipName;
	static const TCHAR* DiveClipName;
	static const TCHAR* MindRainClipName;
	static const TCHAR* MindRainTags;
	static const TCHAR* MirrorSplitDodgeClipName;
	static const TCHAR* MirrorSplitJumpClipName;
	static const TCHAR* PsychicCollapseClipName;
	static const TCHAR* PsychicCollapseTags;
	static const TCHAR* PsychicNovaTags;

	/**
	 * WHEN EACH CLIP STRIKES, AT ITS AUTHORED SPEED, measured by `tools/measure_psyker_clips.py` on 2026-12-04 (the
	 * three rules of `tools/measure_attack_impact.py`; the idle's control peaked at 10 cm/s against the attacks' 1,200
	 * to 2,200). Recorded in `game/docs/enemy-source-assets.md`. Each clip is played so its strike arrives as the
	 * attack lands, as Dread Cleave's is: started late where it strikes early, never slowed.
	 *
	 * Mind Lash, `Attack6` (1.625 s): peak speed and furthest reach agree at about 0.518 s.
	 * Hurled Ruin, `Attack1` (2.5 s): peak speed and lowest point agree at about 0.672 s, the throw at the end of the
	 * lift. NOT `Attack2`, the proposal's: its fastest motion is at 0.15 s, which no 1 s lift fits.
	 */
	static constexpr float MindLashStrikeSeconds = 0.518f;
	static constexpr float MindLashClipSeconds = 1.625f;
	static constexpr float HurledRuinStrikeSeconds = 0.672f;
	static constexpr float HurledRuinClipSeconds = 2.5f;

	static_assert(MindLashStrikeSeconds < MindLashClipSeconds && HurledRuinStrikeSeconds < HurledRuinClipSeconds,
		"A clip's strike is inside the clip.");
	static_assert(HurledRuinWindUpSeconds >= HurledRuinStrikeSeconds,
		"A lift shorter than Attack1's strike would play its clip faster than it was made.");

	/** The rate and the wait that put each strike at the end of its wind-up (`StrikeAlignedPlayRate` and
	 *  `StrikeAlignedDelaySeconds`, the rule Dread Cleave and the Brute use). */
	static float MindLashPlayRate();
	static float MindLashDelaySeconds();
	static float HurledRuinPlayRate();
	static float HurledRuinDelaySeconds();

	/** The attack whose clip waits to start, and when its wind-up began; `INDEX_NONE` when none waits. */
	int32 PsykerPendingClip = INDEX_NONE;
	float PsykerWindUpBeganAtSeconds = 0.0f;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Cataclysm|Enemy")
	TObjectPtr<UAnimSequence> MindLashAnimation;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Cataclysm|Enemy")
	TObjectPtr<UAnimSequence> HurledRuinAnimation;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Cataclysm|Enemy")
	TObjectPtr<UAnimSequence> PsychicEchoAnimation;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Cataclysm|Enemy")
	TObjectPtr<UAnimSequence> PhaseChangeAnimation;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Cataclysm|Enemy")
	TObjectPtr<UAnimSequence> AscensionAnimation;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Cataclysm|Enemy")
	TObjectPtr<UAnimSequence> TheFallAnimation;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Cataclysm|Enemy")
	TObjectPtr<UAnimSequence> HoverAnimation;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Cataclysm|Enemy")
	TObjectPtr<UAnimSequence> DiveAnimation;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Cataclysm|Enemy")
	TObjectPtr<UAnimSequence> MindRainAnimation;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Cataclysm|Enemy")
	TObjectPtr<UAnimSequence> MirrorSplitDodgeAnimation;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Cataclysm|Enemy")
	TObjectPtr<UAnimSequence> MirrorSplitJumpAnimation;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Cataclysm|Enemy")
	TObjectPtr<UAnimSequence> PsychicCollapseAnimation;

	/** Its idle and walk on the ground, kept while it flies on `HoverAnimation`. */
	UPROPERTY()
	TObjectPtr<UAnimSequence> GroundIdleAnimation;

	UPROPERTY()
	TObjectPtr<UAnimSequence> GroundWalkAnimation;

protected:
	/** Starts the clip of an attack that waits so its strike arrives as its wind-up ends. Each frame, from `Tick`; a
	 *  body calls it too. */
	void PlayThePendingClip();

	/**
	 * A thrown block has stopped. One that stopped on a round boss room's pillar counts against it
	 * (`ACataclysmBreakablePillar::TakeABlock`), after its burst: "Each pillar breaks after three blocks". Issue #3037,
	 * P4. Only its own blocks are counted this way, so no other shot wears a pillar down.
	 */
	void HurledRuinStopped(ACataclysmProjectile* Block);

	/**
	 * The markers it drew itself for the wind-up of `MarkersAwaitAbility`, which its brain does not take away when the
	 * wind-up is abandoned (`ACataclysmEnemyController::CancelWindUp` dismisses only the marker it drew). Taken away by
	 * `DropAbandonedMarkers` when that wind-up is no longer running and its strike never came; let go when it strikes.
	 */
	TArray<TWeakObjectPtr<ACataclysmTelegraphMarker>> MarkersAwaitingTheStrike;
	int32 MarkersAwaitAbility = INDEX_NONE;

	/**
	 * The markers let go because their strike came. KEPT AT ITS DEATH (`TakeAwayWhatItDrew`): Hurled Ruin's circle
	 * lasts the block's flight, and a block already thrown still lands after its thrower dies, so its warning stays
	 * until it lands. Each goes at the end of its own time, which is the strike's end.
	 */
	TArray<TWeakObjectPtr<ACataclysmTelegraphMarker>> MarkersOfAStrikeThatCame;

	/** Holds `Marker` until `Ability` strikes or is abandoned. Safe on null. */
	void AwaitTheStrike(int32 Ability, ACataclysmTelegraphMarker* Marker);

	/** Takes away the markers of a wind-up abandoned before its strike. Each frame; a body calls it too. */
	void DropAbandonedMarkers();

private:
	/** When the path was last sampled, in world seconds. */
	float LastPathSampleSeconds = -1.0f;

	/** Hides it, with no body and no movement, or shows it again where it is. */
	void HideWhileSplit(bool bHide);

	/** Takes Psychic Pressure's ring away: while it is dead, and while it is split into bodies, which strike with
	 *  no pressure. */
	void ClearPressureRing();

	/**
	 * Takes away everything it drew: Psychic Pressure's ring, the markers awaiting a strike, and every other
	 * `ACataclysmTelegraphMarker` and `ACataclysmDeviceWire` it owns (Mind Rain's circles, The Fall's ring, Mirror
	 * Split's rings and lines, Psychic Echo's glows, the tethers), except the markers of a strike that already came
	 * (`MarkersOfAStrikeThatCame`). Called at its death and when it is destroyed. The
	 * coordinating session, 2026-12-06, under the owner's report that the area "should go away if the boss is dead":
	 * everything the Psyker draws ends at its death.
	 */
	void TakeAwayWhatItDrew();

	/** Sends the bodies still standing back to the middle. */
	void BeginTheJoin(float NowSeconds);

	/** One again: where the bodies joined, with their health, ready to cast Psychic Collapse. */
	void FinishTheJoin(float NowSeconds);

	/** Every body killed: it shows where the last fell and dies there, credited to whoever killed that one. */
	void DieWithItsLastBody();

	/** Where the last body to fall fell, and who killed it, kept as each falls. */
	FVector LastBodyFellAt = FVector::ZeroVector;
	TWeakObjectPtr<AActor> LastBodyKilledBy;
	TArray<bool> SplitBodySeenDead;

	/** Moves each tether to run from the Psyker to its anchor, and takes down the tether of a broken one. */
	void SpanSoulAnchorTethers();

	/** Moves each of `Tethers` to run from the Psyker to its one of `Sources`, and takes down a broken one's. */
	void SpanTethers(const TArray<TWeakObjectPtr<ACataclysmEnemyCharacter>>& Sources,
					 TArray<TWeakObjectPtr<ACataclysmDeviceWire>>& Tethers);

	/**
	 * Raises `Count` floor sources of `SourceClass` in a ring of `RadiusCm` around it, the first at `FirstAngleDegrees`,
	 * each holding `HealthFraction` of its maximum health, into `Into`. The anchors and the conduits share it.
	 *
	 * @return how many it raised
	 */
	int32 RaiseRing(TSubclassOf<ACataclysmEnemyCharacter> SourceClass, int32 Count, float RadiusCm,
					float FirstAngleDegrees, float HealthFraction, TArray<TWeakObjectPtr<ACataclysmEnemyCharacter>>& Into);

	/** Begins Mind Rain: its first circle where `Target` stands, and the rest to come every `MindRainSpacingSeconds`. */
	void MarkTheRain(const AActor* Target, float NowSeconds);

	/** Draws one circle at `Centre` and holds it until it bursts. */
	void PlaceRainCircle(const FVector& Centre, float NowSeconds);

	/** Hits what stands in the circle at `Centre`, once. */
	void BurstRainCircle(const FVector& Centre);

	/** The rain's target, the circles still to place, and when the next is placed. */
	TWeakObjectPtr<const AActor> MindRainTarget;
	int32 MindRainCirclesToPlace = 0;
	float MindRainNextPlaceAtSeconds = 0.0f;

	/** The mesh's height on the ground, kept while it is raised. */
	float GroundMeshZ = 0.0f;

	/** The jump's course (`BeginJump`). */
	FVector JumpFrom = FVector::ZeroVector;
	FVector JumpTo = FVector::ZeroVector;
	float JumpBeganAtSeconds = 0.0f;
	float JumpWaitSeconds = 0.0f;
	float JumpLengthSeconds = 0.0f;
	bool bJumpClipStarted = false;

	/** Draws the glowing path and freezes the lanes it will erupt along. */
	void MarkTheEcho();

	/** Hits what stands on the lanes and leaves them burning. */
	void EruptTheEcho();
};
