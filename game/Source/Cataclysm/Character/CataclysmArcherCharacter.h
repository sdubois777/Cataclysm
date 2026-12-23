// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Character/CataclysmWarCreatureCharacter.h"
#include "CataclysmArcherCharacter.generated.h"

/**
 * The Archer: War's ranged creature, worn by Paragon's Sparrow. Slice 1a of the War creatures plan, 2026-12-10;
 * `docs/Proposal_War_Creatures.md` ("Sparrow, black cloak | Archer | Behind the shield line").
 *
 * ONE ATTACK IN SLICE 1A: **Arrow** (Basic, Projectile), a quick cast every second from 10 m, with no marker, as the
 * Succubus's Soulfire and the Lich's Grave Bolt. Sparrow's `Primary_Fire_Fast`. The Archers' volley is an order the
 * leader calls, and comes with the orders slice.
 *
 * EVERY FIGURE IS THE SIMULATION'S (`ARCHETYPES["Archer"]`, `ABILITIES["Archer"]`), each a judgement accepted as a
 * tuning constant; `tools/tests/test_war_creatures_match_the_model.py` holds the two together.
 *
 * ITS SKIN IS A GUESS UNTIL THE OWNER CONFIRMS IT: the owner asked for "Sparrow - black cloak skin", and `Rogue` has a
 * material named for its cloak (`M_Sparrow_Rogue_Cloak`); `Raven` is the other candidate.
 */
UCLASS()
class CATACLYSM_API ACataclysmArcherCharacter : public ACataclysmWarCreatureCharacter
{
	GENERATED_BODY()

public:
	ACataclysmArcherCharacter();

	virtual void AttackTarget(AActor* Target) override;
	virtual float DesignedSecondsBetweenAttacks() const override;
	virtual TArray<FCataclysmEnemyAbility> EnemyAbilities() const override;
	virtual void UseEnemyAbility(int32 Index, AActor* Target, const FVector& AimedAt) override;

	enum : int32 { ArrowAbility = 0 };

	// ---- Where it fights: it holds at its arrow's range, as the Succubus holds at Soulfire's -------------------------

	virtual float AttackReachCm() const override { return ArrowRangeCm; }
	virtual bool AttackReachIsAContactReach() const override { return false; }
	virtual float RoamRadiusCm() const override { return ArcherRoamRadiusCm; }

	// ---- Its figures, the model's; the archetype row `Archer` sets its health, damage and armour ---------------------

	static constexpr float DesignedAttackIntervalSeconds = 1.0f;
	static constexpr float DesignedResistancePercent = 10.0f;
	static constexpr float DesignedCritChancePercent = 5.0f;
	static constexpr float DesignedCritMultiplierPercent = 150.0f;
	static constexpr float DesignedEvasionPercent = 15.0f;
	static constexpr float DesignedEnergyShieldFraction = 0.0f;
	static constexpr float DesignedWalkSpeedCmPerSecond = 400.0f;
	static constexpr float DesignedTurnRateDegreesPerSecond = 480.0f;

	/** The model's body radius, 0.48 m. The height is the Succubus's, a judgement: Sparrow's mesh was not measured. */
	static constexpr float ArcherCapsuleRadius = 48.0f;
	static constexpr float ArcherCapsuleHalfHeight = 90.4f;
	/** At least its arrow's range, so there is no distance at which it sees the player and can do nothing. */
	static constexpr float ArcherNoticeRadiusCm = 1200.0f;
	static constexpr float ArcherRoamRadiusCm = 600.0f;

	// ---- Arrow ---------------------------------------------------------------------------------------------------------

	static constexpr float ArrowRangeCm = 1000.0f;
	static_assert(ArcherNoticeRadiusCm >= ArrowRangeCm, "It would see the player only from inside its own range.");
	/** The projectile's standard 40 cm body: an arrow does not burst where it stops. */
	static constexpr float ArrowRadiusCm = 40.0f;
	static constexpr float ArrowSpeedCmPerSecond = 1500.0f;
	static constexpr float ArrowWindUpSeconds = 0.5f;
	static_assert(ArrowWindUpSeconds == FCataclysmEnemyAbility::QuickCastSeconds,
				  "The arrow is a quick cast and its wind-up is not the quick cast's.");
	static constexpr float ArrowDamagePercent = 100.0f;
	/**
	 * `Primary_Fire_Fast` BEGINS WITH THE BOW DRAWN: read from the file on 2026-12-21, its string is let go within its first
	 * 0.033 s and drawn again from 0.267 to 0.40 s. So it is begun where she starts to draw, and the arrow leaves at its end,
	 * as it goes on from its beginning with the string let go. Until 2026-12-23 it was begun at its beginning and the arrow
	 * left at 0.3 s, while she drew the next one.
	 */
	static constexpr float ArrowClipSeconds = 0.6f;
	static constexpr float ArrowDrawBeginsSeconds = 0.267f;
	static constexpr float ArrowReleaseSeconds = ArrowClipSeconds - ArrowDrawBeginsSeconds;
	static const TCHAR* ArrowTags;

	/** The arrow last loosed. For the tests. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Cataclysm|Enemy")
	TObjectPtr<class ACataclysmProjectile> LastShotFired;

	static const TCHAR* BodyMeshPathInUse;
	static const TCHAR* AnimationFolderPath;
};
