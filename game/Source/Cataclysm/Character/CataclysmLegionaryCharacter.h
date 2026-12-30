// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Character/CataclysmWarCreatureCharacter.h"
#include "CataclysmLegionaryCharacter.generated.h"

/**
 * The Legionary: War's flanker, worn by Paragon's Feng Mao. Slice 1a of the War creatures plan, 2026-12-10;
 * `docs/Proposal_War_Creatures.md` ("Feng Mao, golden armor | Legionary | A flanker at either end of the line").
 *
 * TWO ATTACKS IN SLICE 1A, in priority order:
 * - **Lunge** (Movement, Charge, 6 s): 6 m along a marked lane 1 m wide, onto the player, one hit at 100% on what it
 *   crosses and no shove. Feng Mao's `Dash_Attack`. In slice 1a it is an ordinary gap-closer; the proposal's trigger,
 *   a player standing still in front of the line, needs squads and comes with them.
 * - **Sword Cut** (Basic): `Melee_A_Fast`, `_B_Fast` and `_C_Fast` in turn, one target at 1.2 m, unmarked.
 *
 * EVERY FIGURE IS THE SIMULATION'S (`ARCHETYPES["Legionary"]`, `ABILITIES["Legionary"]`), each a judgement accepted as
 * a tuning constant; `tools/tests/test_war_creatures_match_the_model.py` holds the two together.
 *
 * ITS SKIN IS A GUESS UNTIL THE OWNER CONFIRMS IT: the owner asked for "feng mao - golden armor skin", and the pack has
 * RoyalGuard, Winter2016 and InnerFire. `RoyalGuard` is worn until then; `Winter2016` is the other candidate.
 */
UCLASS()
class CATACLYSM_API ACataclysmLegionaryCharacter : public ACataclysmWarCreatureCharacter
{
	GENERATED_BODY()

public:
	ACataclysmLegionaryCharacter();

	virtual void AttackTarget(AActor* Target) override;
	virtual float DesignedSecondsBetweenAttacks() const override;
	virtual TArray<FCataclysmEnemyAbility> EnemyAbilities() const override;
	virtual void UseEnemyAbility(int32 Index, AActor* Target, const FVector& AimedAt) override;

	/** ORDER IS PRIORITY: the lunge, on a cooldown, is its only entry; the sword cut is `AttackTarget`. */
	enum : int32 { LungeAbility = 0 };

	// ---- Its figures, the model's; the archetype row `Legionary` sets its health, damage and armour ------------------

	static constexpr float DesignedAttackIntervalSeconds = 1.0f;
	static constexpr float DesignedResistancePercent = 10.0f;
	static constexpr float DesignedCritChancePercent = 5.0f;
	static constexpr float DesignedCritMultiplierPercent = 150.0f;
	static constexpr float DesignedEvasionPercent = 15.0f;
	static constexpr float DesignedEnergyShieldFraction = 0.0f;
	static constexpr float DesignedWalkSpeedCmPerSecond = 500.0f;
	/** How fast `Jog_Fwd` carries its feet, within about 40 cm/s: measured on 2026-12-24 from pictures of a walk (game/docs/enemy-source-assets.md). */
	static constexpr float MeasuredJogCmPerSecond = 410.0f;
	static constexpr float DesignedTurnRateDegreesPerSecond = 480.0f;

	/** A sword's reach: the model's `ATTACK_REACH["Legionary"]` and the Sword Cut's radius, 1.2 m. */
	static constexpr float DesignedMeleeReachCm = 120.0f;

	/** The model's body radius, 0.48 m. The height is the Succubus's, a judgement: Feng Mao's mesh was not measured. */
	static constexpr float LegionaryCapsuleRadius = 48.0f;
	static constexpr float LegionaryCapsuleHalfHeight = 90.4f;
	static constexpr float LegionaryNoticeRadiusCm = 1000.0f;
	static constexpr float LegionaryRoamRadiusCm = 600.0f;

	// ---- Sword Cut -----------------------------------------------------------------------------------------------------

	/**
	 * WHEN EACH CUT CONNECTS, in seconds into its clip at its authored speed: measured 2026-12-10 by
	 * `tools/measure_attack_impact.py`, the peak speed and furthest reach of Feng Mao's blade agreeing, his idle the
	 * control at 13 cm/s against cuts of 10,792 to 18,698 cm/s (`game/docs/enemy-source-assets.md`).
	 */
	static constexpr float SwordCutAStrikeSeconds = 0.126f;
	static constexpr float SwordCutBStrikeSeconds = 0.271f;
	static constexpr float SwordCutCStrikeSeconds = 0.120f;

	/** The longest of its three cuts, `Melee_C_Fast`, read from SequenceLength 2026-12-10. */
	static constexpr float LongestSwordCutSeconds = 0.767f;
	static_assert(LongestSwordCutSeconds <= DesignedAttackIntervalSeconds,
				  "A cut is longer than the interval, so it would be played faster than authored.");

	// ---- Lunge ---------------------------------------------------------------------------------------------------------

	static constexpr float LungeRangeCm = 600.0f;
	static constexpr float LungeRadiusCm = 100.0f;
	static constexpr float LungeCooldownSeconds = 6.0f;
	/** 0.4 + 1.0 / 3.5, from the wind-up rule. */
	static constexpr float LungeWindUpSeconds = 0.6857f;
	/** The Movement slot's 100%. */
	static constexpr float LungeDamagePercent = 100.0f;
	/** The 6 m run in 0.7 s, the time the Wraith's and the Hellhound's charges take: 600 / 0.7. */
	static constexpr float LungeSpeedCmPerSecond = 857.14f;
	static_assert(LungeSpeedCmPerSecond > DesignedWalkSpeedCmPerSecond, "A lunge slower than its walk is no lunge.");
	/**
	 * THE SHORTEST LUNGE WORTH HAVING: the ground it would cover on foot during the wind-up, 500 x 0.6857. Closer than
	 * this it walks, as the Hellhound's rule for Hellrush has it.
	 */
	static constexpr float LungeMinimumRangeCm = DesignedWalkSpeedCmPerSecond * LungeWindUpSeconds;
	static_assert(LungeMinimumRangeCm < LungeRangeCm, "The lunge's shortest use is beyond its range.");
	/**
	 * Seconds into `Dash_Attack` (1.067 s) at which the lunge strikes: MEASURED 2026-12-10, peak speed and furthest
	 * reach agreeing. It replaced 0.5 s, about half the clip, the placeholder rule slice 1a used until it was read.
	 */
	static constexpr float LungeReleaseSeconds = 0.242f;

	virtual float AttackReachCm() const override { return DesignedMeleeReachCm; }
	virtual float RoamRadiusCm() const override { return LegionaryRoamRadiusCm; }

	static const TCHAR* BodyMeshPathInUse;
	static const TCHAR* AnimationFolderPath;
};
