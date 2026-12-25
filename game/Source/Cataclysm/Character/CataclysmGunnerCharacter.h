// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Character/CataclysmWarCreatureCharacter.h"
#include "CataclysmGunnerCharacter.generated.h"

class ACataclysmProjectile;

/**
 * The Gunner: War's gun behind the shield line, worn by Paragon's Murdock. Slice 1b of the War creatures plan,
 * 2026-12-10; `docs/Proposal_War_Creatures.md` ("Murdock, all black | Gunner | Behind the shield line, at its centre").
 *
 * TWO ATTACKS IN SLICE 1B, in priority order:
 * - **The Eleven** (Heavy, Projectile, 8 s): a long shot down a lane 14 m long and 1 m in radius, marked for 0.80 s,
 *   at 200%. Murdock's `TheEleven`.
 * - **Spread Shot** (Basic, Projectile): three pellets in a fan, a quick cast with no marker, each at 40%. Murdock's
 *   `SpreadShot`.
 * Its barrier (Murdock's `Shield`) is NOT here: it needs a new actor that has health, stops shots from either side and
 * is walked round, and the coordinating session gave it a slice of its own on 2026-12-10.
 *
 * EVERY FIGURE IS THE SIMULATION'S (`ARCHETYPES["Gunner"]`, `ABILITIES["Gunner"]`), each a judgement accepted as a
 * tuning constant; `tools/tests/test_war_creatures_match_the_model.py` holds the two together.
 *
 * ITS SKIN IS A GUESS at the owner's "Murdock - all black": `CS_MatteBlack`'s mesh, `Murdock_SF`, whose saved
 * thumbnail is black and dark grey and whose materials are named `_Black`. Accepted as a labelled guess by the
 * coordinating session on 2026-12-10, until the owner confirms it.
 */
UCLASS()
class CATACLYSM_API ACataclysmGunnerCharacter : public ACataclysmWarCreatureCharacter
{
	GENERATED_BODY()

public:
	ACataclysmGunnerCharacter();

	virtual void AttackTarget(AActor* Target) override;
	virtual float DesignedSecondsBetweenAttacks() const override;
	virtual TArray<FCataclysmEnemyAbility> EnemyAbilities() const override;
	virtual void UseEnemyAbility(int32 Index, AActor* Target, const FVector& AimedAt) override;

	/** ORDER IS PRIORITY: the long shot, on its cooldown, before the spread shot, which is its basic attack. */
	enum : int32 { TheElevenAbility = 0, SpreadShotAbility = 1 };

	// ---- Where it fights: it holds at its spread shot's range, as the Archer holds at its arrow's ---------------------

	virtual float AttackReachCm() const override { return SpreadShotRangeCm; }
	virtual bool AttackReachIsAContactReach() const override { return false; }
	virtual float RoamRadiusCm() const override { return GunnerRoamRadiusCm; }

	// ---- Its figures, the model's; the archetype row `Gunner` sets its health, damage and armour ---------------------

	static constexpr float DesignedAttackIntervalSeconds = 1.5f;
	static constexpr float DesignedResistancePercent = 15.0f;
	static constexpr float DesignedCritChancePercent = 5.0f;
	static constexpr float DesignedCritMultiplierPercent = 150.0f;
	static constexpr float DesignedEvasionPercent = 0.0f;
	static constexpr float DesignedEnergyShieldFraction = 0.0f;
	static constexpr float DesignedWalkSpeedCmPerSecond = 300.0f;
	/** How fast `Jog_Fwd` carries its feet, within about 20 cm/s: measured on 2026-12-24 from pictures of a walk (game/docs/enemy-source-assets.md). */
	static constexpr float MeasuredJogCmPerSecond = 375.0f;
	static constexpr float DesignedTurnRateDegreesPerSecond = 480.0f;

	/** The model's body radius, 0.48 m. The height is the Succubus's, a judgement: Murdock's mesh was not measured. */
	static constexpr float GunnerCapsuleRadius = 48.0f;
	static constexpr float GunnerCapsuleHalfHeight = 90.4f;
	/** At least its long shot's range, so there is no distance at which it sees the player and can do nothing. */
	static constexpr float GunnerNoticeRadiusCm = 1400.0f;
	static constexpr float GunnerRoamRadiusCm = 600.0f;

	// ---- Spread Shot ---------------------------------------------------------------------------------------------------

	static constexpr float SpreadShotRangeCm = 600.0f;
	/** The projectile's standard 40 cm body: a pellet does not burst where it stops. */
	static constexpr float SpreadShotRadiusCm = 40.0f;
	static constexpr float SpreadShotSpeedCmPerSecond = 1500.0f;
	static constexpr float SpreadShotWindUpSeconds = 0.5f;
	static_assert(SpreadShotWindUpSeconds == FCataclysmEnemyAbility::QuickCastSeconds,
				  "The spread shot is a quick cast and its wind-up is not the quick cast's.");
	/** The model's `Count`. */
	static constexpr int32 SpreadShotPellets = 3;
	/**
	 * THE ANGLE BETWEEN NEIGHBOURING PELLETS, a judgement the model does not state: 15 degrees, so the fan is 30 degrees
	 * wide. At 2 metres the outer pellets pass 54 cm either side of the middle one, inside the 82 cm a player's 42 cm
	 * radius and a pellet's 40 cm add to, so all three hit; at 6 metres they pass 1.61 m either side, and only the
	 * middle one does.
	 */
	static constexpr float SpreadShotDegreesBetweenPellets = 15.0f;
	/** EACH PELLET'S SHARE, a judgement: 40%, so all three together are the Basic slot's 100% and a fifth more. */
	static constexpr float SpreadShotDamagePercent = 40.0f;
	/**
	 * Seconds into `SpreadShot` (1.233 s) at which it fires. MEASURED 2026-12-21, as The Eleven's: the frame its shotgun is
	 * level, before the shot throws it up. It replaced 0.617, half the clip, a judgement.
	 */
	static constexpr float SpreadShotReleaseSeconds = 0.167f;
	static const TCHAR* SpreadShotTags;

	/** The pellets the last spread shot fired. For the tests. */
	TArray<TWeakObjectPtr<ACataclysmProjectile>> LastPelletsFired;

	// ---- The Eleven ----------------------------------------------------------------------------------------------------

	static constexpr float TheElevenRangeCm = 1400.0f;
	static_assert(GunnerNoticeRadiusCm >= TheElevenRangeCm, "It would see the player only from inside its own range.");
	/** The lane's half width and the shot's body: the smallest marker the telegraph rules allow. */
	static constexpr float TheElevenRadiusCm = 100.0f;
	/**
	 * IT PIERCES, A JUDGEMENT the model does not state, so the lane its brain marks is the ground it hits: a piercing
	 * projectile's radius is the half width of the line it hits along and its body (`ACataclysmProjectile::RadiusCm`),
	 * where a shot that does not pierce strikes with a 40 cm body and bursts where it stops. Two, so it passes through
	 * a minion in front of the player and goes on.
	 */
	static constexpr int32 TheElevenPierce = 2;
	static constexpr float TheElevenSpeedCmPerSecond = 3000.0f;
	static constexpr float TheElevenCooldownSeconds = 8.0f;
	/**
	 * Seconds into `TheEleven` (3.433 s) at which it fires. MEASURED 2026-12-21, from the clip's own file: the last moment
	 * its gun stands still. By 0.833 s the shot has thrown it 34 cm back (`game/docs/enemy-source-assets.md`, "War's measured
	 * strikes"). It replaced 1.717, half the clip, a judgement.
	 */
	static constexpr float TheElevenReleaseSeconds = 0.8f;
	/**
	 * AS LONG AS THE ANIMATION THAT SHOWS IT, to the shot. The design's rule of 2026-12-21: a wind-up is at least as long as
	 * the animation that shows it. It was 0.6857 until then, what the marker's own rule gives a 1 m lane (0.4 + 1.0 / 3.5),
	 * and the clip was played at 2.5 times its speed.
	 */
	static constexpr float TheElevenWindUpSeconds = 0.8f;
	static_assert(TheElevenWindUpSeconds >= TheElevenReleaseSeconds, "Its clip would be played faster than it was made.");
	/** The Heavy slot's 200%, as the Shieldbearer's wide swing. */
	static constexpr float TheElevenDamagePercent = 200.0f;
	static const TCHAR* TheElevenTags;

	/** The last long shot it fired. For the tests. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Cataclysm|Enemy")
	TObjectPtr<ACataclysmProjectile> LastLongShotFired;

	static const TCHAR* BodyMeshPathInUse;
	static const TCHAR* AnimationFolderPath;
};
