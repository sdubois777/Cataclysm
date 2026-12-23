// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Character/CataclysmWarCreatureCharacter.h"
#include "CataclysmDiverCharacter.generated.h"

/**
 * The Diver: War's winged flanker, worn by Paragon's Serath. Slice 1b of the War creatures plan, 2026-12-10;
 * `docs/Proposal_War_Creatures.md` ("Serath, mostly grey | Diver | A flanker, held back").
 *
 * THREE ATTACKS, in priority order:
 * - **Dive** (Movement, 8 s): it rises, hovers over a circle 2.5 m in radius marked where the player stood, and dives
 *   onto it 1.11 s later, hitting everything in the circle at 100%. **While it is in the air it cannot be hit**
 *   (ruled 2026-12-06, "No, only after it lands"). Serath's `RMB_Rise` for the wind-up and `RMB_Land` for the landing.
 * - **Wing Flap** (Special, Strike, 8 s): a circle 2.0 m round it, marked for 0.97 s, that hits at 100% and pushes
 *   what it hits 4 m away (ruled 2026-12-06, "Yes, both push"). A target immune to being knocked back is hit and not
 *   moved, as every shove in the game is refused (`UCataclysmSkillEffects::ApplyKnockbackFrom`). Serath's
 *   `E_Ability_Wing_Flap`.
 * - **Blade Cut** (Basic): `Primary_Attack_A_Fast` and `_B_Fast` in turn, one target, unmarked.
 *
 * THE DIVE DRAWS ITS OWN CIRCLE. Its brain aims a Movement ability at the far end of a charge's lane
 * (`ACataclysmEnemyController::AimPointFor`), and a dive lands where the player stood, so the dive sets
 * `bDrawsNoMarker` and marks its landing itself, through `MarkUntilTheStrike`, as the Psyker marks Hurled Ruin. The
 * point marked is the point it lands on and the point it strikes round: one point, kept once (issue #471's rule).
 *
 * WHAT IS NOT HERE: the proposal's trigger, "it dives on a spot where the player has stood still", needs squads and
 * comes with them; today it dives on a player beyond the ground it could walk during the wind-up, as the Legionary
 * lunges. `RMB_Hover_Loop` and `RMB_Dive` are not played: the wind-up is 1.11 s and `RMB_Rise` alone is 1.0 s.
 *
 * EVERY FIGURE IS THE SIMULATION'S (`ARCHETYPES["Diver"]`, `ABILITIES["Diver"]`), each a judgement accepted as a tuning
 * constant; `tools/tests/test_war_creatures_match_the_model.py` holds the two together.
 *
 * ITS SKIN IS A GUESS at the owner's "Serath - mostly grey": `Serath_Future`, whose saved thumbnail is grey with an
 * orange cloth. Accepted as a labelled guess by the coordinating session on 2026-12-10.
 */
UCLASS()
class CATACLYSM_API ACataclysmDiverCharacter : public ACataclysmWarCreatureCharacter
{
	GENERATED_BODY()

public:
	ACataclysmDiverCharacter();

	virtual void AttackTarget(AActor* Target) override;
	virtual float DesignedSecondsBetweenAttacks() const override;
	virtual TArray<FCataclysmEnemyAbility> EnemyAbilities() const override;
	virtual void BeginEnemyAbilityWindUp(int32 Index, AActor* Target) override;
	virtual void UseEnemyAbility(int32 Index, AActor* Target, const FVector& AimedAt) override;

	/** ORDER IS PRIORITY: the dive, then the wing flap; the blade cut is `AttackTarget`. */
	enum : int32 { DiveAbility = 0, WingFlapAbility = 1 };

	// ---- Its figures, the model's; the archetype row `Diver` sets its health, damage and armour ----------------------

	static constexpr float DesignedAttackIntervalSeconds = 1.1f;

	/**
	 * WHEN EACH CUT CONNECTS, in seconds into its clip at its authored speed: when the blade is fastest, 2,176 and 2,490 cm/s,
	 * by the rules of `tools/measure_attack_impact.py` on the clips' own files, 2026-12-23. In the second cut it is
	 * furthest out within 0.03 seconds of that, in the first 0.08 seconds later. Until then each blow landed as its cut began.
	 */
	static constexpr float BladeCutAStrikeSeconds = 0.391f;
	static constexpr float BladeCutBStrikeSeconds = 0.321f;
	static constexpr float DesignedResistancePercent = 10.0f;
	static constexpr float DesignedCritChancePercent = 5.0f;
	static constexpr float DesignedCritMultiplierPercent = 150.0f;
	static constexpr float DesignedEvasionPercent = 20.0f;
	static constexpr float DesignedEnergyShieldFraction = 0.0f;
	static constexpr float DesignedWalkSpeedCmPerSecond = 500.0f;
	static constexpr float DesignedTurnRateDegreesPerSecond = 480.0f;

	/** A blade's reach: the model's `ATTACK_REACH["Diver"]` and the Blade Cut's radius, 1.2 m. */
	static constexpr float DesignedMeleeReachCm = 120.0f;

	/** The model's body radius, 0.48 m. The height is the Succubus's, a judgement: Serath's mesh was not measured. */
	static constexpr float DiverCapsuleRadius = 48.0f;
	static constexpr float DiverCapsuleHalfHeight = 90.4f;
	static constexpr float DiverNoticeRadiusCm = 1000.0f;
	static constexpr float DiverRoamRadiusCm = 600.0f;

	// ---- Blade Cut -----------------------------------------------------------------------------------------------------

	/** Its two cuts, `Primary_Attack_A_Fast` and `_B_Fast`, 1.400 s each, read from SequenceLength 2026-12-10. */
	static constexpr float LongestBladeCutSeconds = 1.4f;

	// ---- Dive ----------------------------------------------------------------------------------------------------------

	static constexpr float DiveRangeCm = 800.0f;
	/** The circle it lands in, and strikes. */
	static constexpr float DiveRadiusCm = 250.0f;
	static constexpr float DiveCooldownSeconds = 8.0f;
	/** 0.4 + 2.5 / 3.5, from the wind-up rule. It is also the time it is in the air. */
	static constexpr float DiveWindUpSeconds = 1.1143f;
	/** The Movement slot's 100%. */
	static constexpr float DiveDamagePercent = 100.0f;
	/**
	 * THE SHORTEST DIVE WORTH HAVING: the ground it would cover on foot during the wind-up, 500 x 1.1143. Closer than
	 * this it walks, as the Legionary's rule for its lunge has it.
	 */
	static constexpr float DiveMinimumRangeCm = DesignedWalkSpeedCmPerSecond * DiveWindUpSeconds;
	static_assert(DiveMinimumRangeCm < DiveRangeCm, "The dive's shortest use is beyond its range.");
	static_assert(DiveMinimumRangeCm > DiveRadiusCm + DiverCapsuleRadius,
				  "A dive could mark a circle round the ground it takes off from.");
	/** `RMB_Rise` (1.000 s) is the wind-up's clip, and it is taken to leave the ground as it ends. */
	static constexpr float DiveReleaseSeconds = 1.0f;
	static const TCHAR* DiveTags;

	/** Where the dive under way will land, on the floor: the centre of its circle. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Cataclysm|Enemy")
	FVector DiveLandsAt = FVector::ZeroVector;

	/** Whether a wind-up has fixed `DiveLandsAt` for the dive under way. False again once it lands. */
	bool bDiveLandingIsFixed = false;

	/** How many the last dive struck. For the tests. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Cataclysm|Enemy")
	int32 LastDiveCaught = 0;

	/** The clip it plays as it lands. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Cataclysm|Enemy")
	TObjectPtr<UAnimSequence> DiveLandingAnimation;

	/**
	 * Where a dive at `Target` from `From` lands: the target's feet, or, when the target is beyond the dive's range,
	 * the point at that range on the way to them.
	 */
	static FVector DiveLandingFor(const FVector& From, const FVector& TargetFeet);

	// ---- Wing Flap -----------------------------------------------------------------------------------------------------

	static constexpr float WingFlapRadiusCm = 200.0f;
	static constexpr float WingFlapCooldownSeconds = 8.0f;
	/** 0.4 + 2.0 / 3.5, from the wind-up rule. */
	static constexpr float WingFlapWindUpSeconds = 0.9714f;
	/** A shove of 4 m, the Abyssal Warden's. */
	static constexpr float WingFlapKnockbackCm = 400.0f;
	/** The Special slot's figure for a strike whose point is the shove: 100%, a judgement. */
	static constexpr float WingFlapDamagePercent = 100.0f;
	/**
	 * Seconds into `E_Ability_Wing_Flap` (1.933 s) at which the wings beat. MEASURED 2026-12-21, from the clip's own file:
	 * the wings' peak speed and lowest point agree (`game/docs/enemy-source-assets.md`, "War's measured strikes"). It
	 * replaced 0.967, half the clip, a judgement.
	 */
	static constexpr float WingFlapReleaseSeconds = 0.278f;
	static const TCHAR* WingFlapTags;

	/** How many the last wing flap struck, and how many of those it moved. For the tests. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Cataclysm|Enemy")
	int32 LastWingFlapCaught = 0;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Cataclysm|Enemy")
	int32 LastWingFlapShoved = 0;

	virtual float AttackReachCm() const override { return DesignedMeleeReachCm; }
	virtual float RoamRadiusCm() const override { return DiverRoamRadiusCm; }

	static const TCHAR* BodyMeshPathInUse;
	static const TCHAR* AnimationFolderPath;

private:
	void LandTheDive();
	void FlapTheWings();
};
