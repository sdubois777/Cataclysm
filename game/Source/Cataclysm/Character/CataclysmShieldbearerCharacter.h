// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Character/CataclysmWarCreatureCharacter.h"
#include "CataclysmShieldbearerCharacter.generated.h"

/**
 * The Shieldbearer: War's shield line, worn by Paragon's Terra. Slice 1a of the War creatures plan, 2026-12-10;
 * `docs/Proposal_War_Creatures.md` ("Terra, silver | Shieldbearer | The front line").
 *
 * TWO ATTACKS IN SLICE 1A, in priority order:
 * - **Wide Swing** (Heavy, Strike, 8 s): a half circle 2.5 m deep in front of it, marked for 1.11 s, at 200%. Terra's
 *   `Q_swing_B`.
 * - **Axe Swing** (Basic, contact): `Primary_Melee_A_slow` to `_C_slow` in turn, one target, unmarked. `_D_slow` is
 *   not played: its hit could not be measured (the three rules disagree by 0.178 s), and the coordinating session
 *   chose on 2026-12-10 to drop it rather than judge it by eye.
 * Hold the line and Advance, its leader's orders, are built in `ACataclysmWarCreatureCharacter` (slice S4b, 2026-12-13).
 *
 * EVERY FIGURE IS THE SIMULATION'S (`ARCHETYPES["Shieldbearer"]`, `ABILITIES["Shieldbearer"]`), each a judgement
 * accepted as a tuning constant; `tools/tests/test_war_creatures_match_the_model.py` holds the two together.
 *
 * ITS SKIN IS TERRA'S DEFAULT MESH, `Heroes/Terra/Meshes/Terra`: the owner asked for "Terra - silver skin", and
 * the pack's saved thumbnail shows the default mesh in silver armour. The two skin folders, GryphonKnight and
 * MountainForge, are both blue-steel. The coordinating session chose the default mesh on 2026-12-10.
 */
UCLASS()
class CATACLYSM_API ACataclysmShieldbearerCharacter : public ACataclysmWarCreatureCharacter
{
	GENERATED_BODY()

public:
	ACataclysmShieldbearerCharacter();

	virtual void AttackTarget(AActor* Target) override;
	virtual float DesignedSecondsBetweenAttacks() const override;
	virtual TArray<FCataclysmEnemyAbility> EnemyAbilities() const override;
	virtual void UseEnemyAbility(int32 Index, AActor* Target, const FVector& AimedAt) override;

	/** ORDER IS PRIORITY: the wide swing, on a cooldown, is its only entry; the axe swing is `AttackTarget`. */
	enum : int32 { WideSwingAbility = 0 };

	// ---- Its figures, the model's; the archetype row `Shieldbearer` sets its health, damage and armour ---------------

	static constexpr float DesignedAttackIntervalSeconds = 1.4f;
	static constexpr float DesignedResistancePercent = 20.0f;
	static constexpr float DesignedCritChancePercent = 5.0f;
	static constexpr float DesignedCritMultiplierPercent = 150.0f;
	static constexpr float DesignedEvasionPercent = 0.0f;
	static constexpr float DesignedEnergyShieldFraction = 0.0f;
	/** The fastest class's 4.6 m/s, so it cannot be walked away from. A judgement; see the model's comment. */
	static constexpr float DesignedWalkSpeedCmPerSecond = 460.0f;
	static constexpr float DesignedTurnRateDegreesPerSecond = 480.0f;

	/** Contact: the player's 0.42 m and its own 0.48 m, as the Brute's. */
	static constexpr float DesignedMeleeReachCm = 90.0f;

	/** The model's body radius, 0.48 m. The height is the Succubus's, a judgement: Terra's mesh was not measured. */
	static constexpr float ShieldbearerCapsuleRadius = 48.0f;
	static constexpr float ShieldbearerCapsuleHalfHeight = 90.4f;
	static constexpr float ShieldbearerNoticeRadiusCm = 1000.0f;
	static constexpr float ShieldbearerRoamRadiusCm = 600.0f;

	// ---- Axe Swing -----------------------------------------------------------------------------------------------------

	/**
	 * WHEN EACH SWING CONNECTS, in seconds into its clip at its authored speed: measured 2026-12-10 by
	 * `tools/measure_attack_impact.py`, the peak speed and furthest reach of Terra's weapon agreeing, Terra's idle the
	 * control at 29 cm/s against swings of 2,423 to 2,865 cm/s (`game/docs/enemy-source-assets.md`).
	 */
	static constexpr float AxeSwingAStrikeSeconds = 0.509f;
	static constexpr float AxeSwingBStrikeSeconds = 0.381f;
	static constexpr float AxeSwingCStrikeSeconds = 0.394f;

	/** The longest of its three swings, `Primary_Melee_B_slow`, read from SequenceLength 2026-12-10. */
	static constexpr float LongestAxeSwingSeconds = 1.333f;
	static_assert(LongestAxeSwingSeconds <= DesignedAttackIntervalSeconds,
				  "A swing is longer than the interval, so it would be played faster than authored.");

	// ---- Wide Swing ----------------------------------------------------------------------------------------------------

	static constexpr float WideSwingRadiusCm = 250.0f;
	static constexpr float WideSwingAngleDegrees = 180.0f;
	static constexpr float WideSwingCooldownSeconds = 8.0f;
	/** 0.4 + 2.5 / 3.5, from the wind-up rule. */
	static constexpr float WideSwingWindUpSeconds = 1.1143f;
	/** The Heavy slot's 200%, a judgement. */
	static constexpr float WideSwingDamagePercent = 200.0f;
	/**
	 * Seconds into `Q_swing_B` (3.100 s) at which the axe lands: MEASURED 2026-12-10, peak speed and furthest reach
	 * agreeing. It replaced 1.55 s, half the clip, the placeholder rule slice 1a used until the clip was read.
	 */
	static constexpr float WideSwingReleaseSeconds = 0.355f;
	static const TCHAR* WideSwingTags;

	/** How many the last wide swing caught. For the tests. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Cataclysm|Enemy")
	int32 LastWideSwingCaught = 0;

	virtual float AttackReachCm() const override { return DesignedMeleeReachCm; }
	virtual float RoamRadiusCm() const override { return ShieldbearerRoamRadiusCm; }

	// ---- One of the eight of the Siege Commander's Forward -------------------------------------------------------------

	/**
	 * From here on it is moved by the line and not by its brain: it begins no attack, and nothing but its death takes it out of
	 * its place. It passes through its own side, whose men stand aside for the line.
	 */
	void JoinALine();

	/** Its place in the line now, on the floor, facing down the field (-X). `SpeedCmPerSecond` 0: it stands and waits. */
	void WalkInTheLine(const FVector& OnTheFloor, float SpeedCmPerSecond);

	/** An ordinary soldier again, of no squad. */
	void LeaveTheLine();

	bool IsInALine() const { return bInALine; }
	virtual bool IsChannellingItsOwnAttack() const override { return bInALine || Super::IsChannellingItsOwnAttack(); }
	virtual FVector GetVelocity() const override;

	static const TCHAR* BodyMeshPathInUse;
	static const TCHAR* AnimationFolderPath;

private:
	void StandAsideForIt(bool bStandAside);

	bool bInALine = false;
	FVector LineVelocity = FVector::ZeroVector;
	TArray<TWeakObjectPtr<ACataclysmEnemyCharacter>> StoodAside;
};
