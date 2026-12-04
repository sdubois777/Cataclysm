// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Character/CataclysmGatekeeperCharacter.h"
#include "CataclysmPsykerCharacter.generated.h"

class ACataclysmDeviceWire;
class ACataclysmEnemyCharacter;
class ACataclysmGroundZone;
class ACataclysmProjectile;
class UAnimSequence;

/**
 * The Psyker, the Demonic Cataclysm's boss. Issue #3037, slice S4, pull request P1 of four: the fight on the ground.
 *
 * THE DESIGN is `docs/Proposal_Psyker_Boss_Fight.md`, ruled by the project owner on 2026-12-04, and the subsection
 * "The Psyker, the Demonic Cataclysm's boss" of `docs/Cataclysm_GDD_v2.md`. Its three phases begin at full health, at
 * 65% and at 30%. This change builds what it does on the ground:
 *
 * - **Mind Lash**, its ordinary attack: a 120 degree cone 3 m out, drawn as a cone.
 * - **Hurled Ruin**: a block thrown flat, bursting 1.5 m where it stops, which stops on anything solid in its way.
 * - **Psychic Echo**: the path its target walked in the last 3 seconds glows for 1.5 seconds and then erupts, and
 *   burns for 5 seconds.
 * - **Soul Anchors**: three at the fight's start, tied to it by drawn tethers; while any stands it takes less damage,
 *   75% times the share still standing, as one "less" multiplier.
 *
 * NOT YET: the air phase (P2: Ascension, the conduits, the 31% floor, Dive, Mind Rain, The Fall), Mirror Split and
 * Psychic Collapse (P3), and pillars that break (P4). Until P2 its second phase fights as its first does.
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

	virtual TArray<FCataclysmEnemyAbility> EnemyAbilities() const override;
	virtual void UseEnemyAbility(int32 Index, AActor* Target, const FVector& AimedAt) override;
	virtual void BeginEnemyAbilityWindUp(int32 Index, AActor* Target) override;
	virtual void PlayPhaseChangeClip(float Seconds) override;
	virtual bool ResolveBody(bool bIncludeAnimation = true) override;

	virtual float AttackReachCm() const override { return MindLashRadiusCm; }

	/** "The Psyker", in the design's own words, rather than the Gatekeeper row's name it reads. */
	virtual FString NameInsteadOfItsRow() const override { return PsykerName; }
	static const TCHAR* PsykerName;

	/** Its own share of a blow: the phase change's, times the Soul Anchors'. Never nought. */
	virtual float DamageTakenShareFromItsOwnMechanics() const override;

	/** Which entry of `EnemyAbilities` is which. Order is priority, and the basic attack is last. */
	enum : int32
	{
		PsychicEchoAbility = 0,
		HurledRuinAbility = 1,
		MindLashAbility = 2,
	};

	// ----------------------------------------------------------------------
	// Phases
	// ----------------------------------------------------------------------

	/** "1, Grounded | 100% to 65%", "2, Ascended | 65% to 30%", "3, Unbound | 30% to 0%". */
	static constexpr float PsykerSecondPhaseHealthFraction = 0.65f;
	static constexpr float PsykerThirdPhaseHealthFraction = 0.30f;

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

	/** The basic attack's slot, as Dread Cleave's is: 100% of a hit. Judgement: the proposal says "One heavy hit". */
	static constexpr float MindLashDamagePercent = 100.0f;

	static_assert(MindLashWindUpSeconds * 2.0f <= DesignedAttackIntervalSeconds,
		"Mind Lash's telegraph no longer fits inside half the attack interval, the rule that keeps a marker walkable.");

	// ----------------------------------------------------------------------
	// Hurled Ruin: "Tears a block of floor up and throws it; the block is a projectile that bursts 1.5 m where it
	// stops", with "No ground marker: the block is seen lifting, then in flight, as the design's quick casts are".
	// ----------------------------------------------------------------------

	static constexpr float HurledRuinRadiusCm = 150.0f;

	/** Judgement: Soulfall's 14 m, the Gatekeeper's own reach at range. */
	static constexpr float HurledRuinRangeCm = 1400.0f;

	/** Not at its own feet: the burst, its body and a margin, so it never throws into the ground it stands on. */
	static constexpr float HurledRuinMinimumRangeCm = HurledRuinRadiusCm + PsykerCapsuleRadius + 100.0f;

	/** Judgement: the Succubus's quick cast flies at 12 m a second, and this is a slower, heavier thing seen lifting
	 *  for a second first. */
	static constexpr float HurledRuinSpeedCmPerSecond = 1200.0f;

	/** Judgement: the second the block is seen lifting before it is thrown. */
	static constexpr float HurledRuinWindUpSeconds = 1.0f;

	/** Judgement: 8 seconds, so one block is in the air at a time and a pillar is not spent in a moment. */
	static constexpr float HurledRuinCooldownSeconds = 8.0f;

	/** Judgement: the special slot's 150%, as Soulfall's; "Heavy damage". */
	static constexpr float HurledRuinDamagePercent = 150.0f;

	// ----------------------------------------------------------------------
	// Psychic Echo: "Marks the path the player has walked in the last 3 s; that path erupts", "The path glows for
	// 1.5 s", leaving "burning ground on the path for 5 s".
	// ----------------------------------------------------------------------

	static constexpr float PsychicEchoPathSeconds = 3.0f;

	/** Ruled 2026-12-04 as a judgement against the 0.61 s the rule gives the proposal's 0.75 m half-width: the path follows the player's
	 *  own past, so they need the time to step off it. */
	static constexpr float PsychicEchoGlowSeconds = 1.5f;

	/** Judgement against the proposal's 0.75 m: a marker narrower than 1 m is not drawn at all
	 *  (`ACataclysmTelegraphMarker::SmallestUsefulRadiusCm`), and a path that erupted unmarked would break the rule
	 *  that every telegraph is drawn. */
	static constexpr float PsychicEchoHalfWidthCm = 100.0f;

	/** Judgement: the special slot's 150%. */
	static constexpr float PsychicEchoDamagePercent = 150.0f;

	static constexpr float PsychicEchoGroundSeconds = 5.0f;

	/** Judgement: Soulfall's burning ground, 10% of a hit each second. */
	static constexpr float PsychicEchoGroundPercent = 10.0f;

	/** Judgement: 12 seconds, so its burning ground is gone well before the next. */
	static constexpr float PsychicEchoCooldownSeconds = 12.0f;

	/** How often the path is sampled, and the shortest piece of it marked as one lane. */
	static constexpr float PsychicEchoSampleSeconds = 0.1f;
	static constexpr float PsychicEchoSegmentCm = 200.0f;

	static_assert(PsychicEchoHalfWidthCm >= 100.0f, "A narrower path would not be drawn.");

	// ----------------------------------------------------------------------
	// Soul Anchors: "three anchors stand at the room's edge, each tied to the Psyker by a visible tether. While any
	// stands, the Psyker takes less damage: 75% less with every anchor standing, and that share of 75% for fewer".
	// ----------------------------------------------------------------------

	static constexpr int32 SoulAnchorCount = 3;
	static constexpr float SoulAnchorsMostLessFraction = 0.75f;

	/** Judgement: 12 m from where it stands when they rise, a third of the way round from each other. The smallest
	 *  boss room is 40 m across, and the arena of slice S3 will place them on its own edge. */
	static constexpr float SoulAnchorRingRadiusCm = 1200.0f;

	/** Judgement: each holds 5% of the Psyker's own maximum health, so breaking all three costs 15% of its bar where
	 *  taking phase 1's 35% through 75% less would cost the time of 140%. */
	static constexpr float SoulAnchorHealthFraction = 0.05f;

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

private:
	/** When the path was last sampled, in world seconds. */
	float LastPathSampleSeconds = -1.0f;

	/** Moves each tether to run from the Psyker to its anchor, and takes down the tether of a broken one. */
	void SpanSoulAnchorTethers();

	/** Draws the glowing path and freezes the lanes it will erupt along. */
	void MarkTheEcho();

	/** Hits what stands on the lanes and leaves them burning. */
	void EruptTheEcho();
};
