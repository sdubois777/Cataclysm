// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Character/CataclysmWarCreatureCharacter.h"
#include "CataclysmCenturionCharacter.generated.h"

class ACataclysmProjectile;

/**
 * The Centurion: the leader of a War squad, worn by Paragon's Kwang. Slice 1b of the War creatures plan, 2026-12-10;
 * `docs/Proposal_War_Creatures.md`, where it is named the Champion ("Kwang, all grey | Champion | The leader, behind
 * the shield line"). The coordinating session renamed it on 2026-12-10, because "Champions" is already a dungeon
 * modifier.
 *
 * THREE ATTACKS, in priority order:
 * - **Return to the Sword** (Movement, 5 s): offered only while a sword it threw stands in the ground. It marks a
 *   circle 2.0 m round the sword for 0.97 s, appears at the sword, and strikes everything in the circle at 100%.
 *   Kwang's `Ability_Q_Catch`.
 * - **Sword Throw** (Special, Projectile, 10 s): offered only while it holds its sword. Lobbed onto a circle 2.0 m in
 *   radius marked where the player stood, at 150%; the sword stays in the ground where it lands for 8 s. Kwang's
 *   `Ability_Q_Throw`.
 * - **Greatsword Swing** (Basic): `PrimaryAttack_A_Slow` to `_D_Slow` in turn, one target at contact, unmarked.
 * The squad's orders are a later slice.
 *
 * BUILT FROM PARTS THE GAME ALREADY HAS, inside this class and nowhere else (the coordinating session's condition of
 * 2026-12-10): the lob is `ACataclysmProjectile::Fire` with a flight time, as the Corrupted Sentinel's mortar; the sword
 * in the ground is a point and a deadline kept here; the appearance is the engine's `TeleportTo`, asked first of
 * `MayMoveItselfTo` and followed by `UCataclysmMovement::NoteRelocatedInstantly`, as the Phasewalker's step; the circle
 * round the sword is drawn by this creature (`MarkUntilTheStrike`), because its brain would aim a Movement ability down
 * a charge's lane. No sword is drawn in the ground: the proposal's prop needs a mesh nobody has chosen.
 *
 * EVERY FIGURE IS THE SIMULATION'S (`ARCHETYPES["Centurion"]`, `ABILITIES["Centurion"]`), each a judgement accepted as a
 * tuning constant; `tools/tests/test_war_creatures_match_the_model.py` holds the two together.
 *
 * ITS SKIN IS A GUESS at the owner's "Kwang - all grey": the `Kwang_Manbun_Zombie` skin's mesh, `KwangFrostwalker`, whose
 * saved thumbnail is grey and silver. Accepted as a labelled guess by the coordinating session on 2026-12-10.
 */
UCLASS()
class CATACLYSM_API ACataclysmCenturionCharacter : public ACataclysmWarCreatureCharacter
{
	GENERATED_BODY()

public:
	ACataclysmCenturionCharacter();

	virtual void AttackTarget(AActor* Target) override;
	virtual float DesignedSecondsBetweenAttacks() const override;
	virtual TArray<FCataclysmEnemyAbility> EnemyAbilities() const override;
	virtual void BeginEnemyAbilityWindUp(int32 Index, AActor* Target) override;
	virtual void UseEnemyAbility(int32 Index, AActor* Target, const FVector& AimedAt) override;

	/**
	 * "Champion" at the Boss rung, where it stands as a War floor's boss, and its row's name, Centurion, below it, where it
	 * leads a squad. War creature squads slice S2, ruling Q7 (2026-12-12): the proposal calls the boss floor's leader the
	 * Champion, and a guard's own Centurion stands beside it.
	 */
	virtual FString NameInsteadOfItsRow() const override { return IsBoss() ? FString(ChampionName) : FString(); }

	/** What it is called at the Boss rung. */
	static const TCHAR* ChampionName;

	/** ORDER IS PRIORITY: the return, when there is a sword to return to, then the throw; the greatsword is `AttackTarget`. */
	enum : int32 { ReturnAbility = 0, ThrowAbility = 1 };

	// ---- Its figures, the model's; the archetype row `Centurion` sets its health, damage and armour ------------------

	static constexpr float DesignedAttackIntervalSeconds = 1.6f;

	/**
	 * WHEN EACH SWING CONNECTS, in seconds into its clip at its authored speed: when the sword is fastest, 1,365 to 1,887 cm/s,
	 * by the rules of `tools/measure_attack_impact.py` on the clips' own files, 2026-12-23. The sword is furthest out 0.07 to
	 * 0.17 seconds later in three of the four; the fastest moment is the one used, as for the Legionary. Until then each blow
	 * landed as its swing began.
	 */
	static constexpr float GreatswordAStrikeSeconds = 0.215f;
	static constexpr float GreatswordBStrikeSeconds = 0.195f;
	static constexpr float GreatswordCStrikeSeconds = 0.174f;
	static constexpr float GreatswordDStrikeSeconds = 0.189f;
	static constexpr float DesignedResistancePercent = 25.0f;
	static constexpr float DesignedCritChancePercent = 5.0f;
	static constexpr float DesignedCritMultiplierPercent = 150.0f;
	static constexpr float DesignedEvasionPercent = 0.0f;
	static constexpr float DesignedEnergyShieldFraction = 0.0f;
	/** The fastest class's 4.6 m/s, so it cannot be walked away from, as the Shieldbearer. See the model's comment. */
	static constexpr float DesignedWalkSpeedCmPerSecond = 460.0f;
	static constexpr float DesignedTurnRateDegreesPerSecond = 480.0f;

	/** Contact, the model's `ATTACK_REACH["Centurion"]`: under the one metre floor, so its swing is unmarked. */
	static constexpr float DesignedMeleeReachCm = 90.0f;

	/** The model's body radius, 0.48 m. The height is the Succubus's, a judgement: Kwang's mesh was not measured. */
	static constexpr float CenturionCapsuleRadius = 48.0f;
	static constexpr float CenturionCapsuleHalfHeight = 90.4f;
	static constexpr float CenturionNoticeRadiusCm = 1000.0f;
	static constexpr float CenturionRoamRadiusCm = 600.0f;

	// ---- Greatsword ----------------------------------------------------------------------------------------------------

	/** The longest of its four swings, `PrimaryAttack_D_Slow`, read from SequenceLength 2026-12-10. */
	static constexpr float LongestGreatswordSwingSeconds = 1.467f;
	static_assert(LongestGreatswordSwingSeconds <= DesignedAttackIntervalSeconds,
				  "A swing is longer than the interval, so it would be played faster than authored.");

	// ---- Sword Throw ---------------------------------------------------------------------------------------------------

	static constexpr float ThrowRangeCm = 1000.0f;
	static constexpr float ThrowRadiusCm = 200.0f;
	static constexpr float ThrowCooldownSeconds = 10.0f;
	/** 0.4 + 2.0 / 3.5, from the wind-up rule. */
	static constexpr float ThrowWindUpSeconds = 0.9714f;
	/** The model's `Arc`: the Brimstone Mortar's quarter of the distance. */
	static constexpr float ThrowApexFraction = 0.25f;
	/**
	 * THE NEAREST IT THROWS: the circle's radius and its own body, 2.0 + 0.48 m, so the circle never covers the ground it
	 * stands on (`lob_minimum_range` in the model).
	 */
	static constexpr float ThrowMinimumRangeCm = ThrowRadiusCm + CenturionCapsuleRadius;
	/** The Special slot's figure for a thrown sword, a judgement: 150%. */
	static constexpr float ThrowDamagePercent = 150.0f;
	/**
	 * Seconds into `Ability_Q_Throw` (2.500 s) at which the sword leaves its hand. MEASURED 2026-12-21, from the clip's own
	 * file: the sword's peak speed and furthest reach agree (`game/docs/enemy-source-assets.md`, "War's measured strikes").
	 * It replaced 1.25, half the clip, a judgement.
	 */
	static constexpr float ThrowReleaseSeconds = 0.443f;
	static const TCHAR* ThrowTags;

	/** How long a thrown sword stays in the ground once it lands, if it is never returned to. A judgement. */
	static constexpr float SwordStaysSeconds = 8.0f;

	// ---- Return to the Sword -------------------------------------------------------------------------------------------

	/** The model's `Range`: it returns to a sword only while the player is within the throw's reach of it. */
	static constexpr float ReturnRangeCm = 1000.0f;
	static constexpr float ReturnRadiusCm = 200.0f;
	static constexpr float ReturnCooldownSeconds = 5.0f;
	/** 0.4 + 2.0 / 3.5, from the wind-up rule. */
	static constexpr float ReturnWindUpSeconds = 0.9714f;
	/** The Movement slot's 100%. */
	static constexpr float ReturnDamagePercent = 100.0f;
	/**
	 * Seconds into `Ability_Q_Catch` (1.167 s) at which it is taken to arrive: the frame its sword is back in its hand.
	 * MEASURED 2026-12-21, as the throw's. It replaced 0.583, half the clip, a judgement.
	 */
	static constexpr float ReturnReleaseSeconds = 0.333f;
	static const TCHAR* ReturnTags;

	// ---- The sword it threw ----------------------------------------------------------------------------------------------

	/** Where its thrown sword comes down, on the floor; meaningful only while one is out. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Cataclysm|Enemy")
	FVector SwordAt = FVector::ZeroVector;

	/** The world time the thrown sword lands, and the time it is gone; both zero while it holds its sword. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Cataclysm|Enemy")
	float SwordLandsAtSeconds = 0.0f;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Cataclysm|Enemy")
	float SwordGoneAtSeconds = 0.0f;

	/** Whether a sword it threw is in the air or in the ground: it has no sword in hand to throw. */
	bool IsSwordOut() const;

	/** Whether a sword it threw has landed and is still in the ground: there is a sword to return to. */
	bool IsSwordInTheGround() const;

	/** The last sword it threw, in flight. For the tests. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Cataclysm|Enemy")
	TObjectPtr<ACataclysmProjectile> LastSwordThrown;

	/** How many the last return struck. For the tests. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Cataclysm|Enemy")
	int32 LastReturnCaught = 0;

	virtual float AttackReachCm() const override { return DesignedMeleeReachCm; }
	virtual float RoamRadiusCm() const override { return CenturionRoamRadiusCm; }

	static const TCHAR* BodyMeshPathInUse;
	static const TCHAR* AnimationFolderPath;

protected:
	/** Lobs a sword onto that place, and answers the seconds until it lands. What becomes of the sword is the caller's. */
	float LobASwordOnto(const FVector& AimedAt);

	float Now() const;

private:
	void ThrowTheSword(const FVector& AimedAt);
	void ReturnToTheSword();
};
