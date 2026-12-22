// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Character/CataclysmDressedCreatureCharacter.h"
#include "CataclysmRiftDuelistCharacter.generated.h"

/** How far a Rift Duelist's Twin Cut has got. */
enum class ERiftDuelistTwinCut : uint8
{
	/** None is under way. */
	None,
	/** Its circle is marked, and it has not left the ground it stood on. */
	AboutToRoll,
	/** It has set off, or had no ground to cover, and its first sword is not yet coming down. */
	Rolled,
	/** Its first sword is coming down: the wind-up's end is that cut. */
	FirstCutComing,
	/** The first cut has landed and the second is still to come, in the same circle. */
	SecondCutComing,
	/** Both have landed and it stands: the player's opening. */
	Standing,
};

/**
 * The Rift Duelist: the Void's first creature of its own, worn by the art pack `Alien5Remake`, a thin figure with a
 * sword in each hand. Step 5a of the Void plan, which the project owner approved on 2026-12-21: "Circles to your side,
 * rolls in and strikes twice". Void dungeons have it where the others have the Hellhound
 * (`FCataclysmFloorPopulator::PackKindsFor`).
 *
 * WHAT IT DOES:
 * - **It runs round to its target's side first.** With its Twin Cut ready and its target within 6 m and facing it, it
 *   runs round them, 4 m out, toward the side it is nearer to. It stops circling at 70 degrees from the way they face,
 *   or 2.0 s after it began, whichever comes first, and attacks from there: a player who keeps turning to it is
 *   attacked from in front, never left alone.
 * - **Twin Cut** (Movement, 6 s): a circle 2.0 m in radius is marked where the target stood. It rolls to within 1.0 m of
 *   the middle, harming nobody on the way, and cuts everything in the circle as the wind-up ends, 0.97 s after the
 *   circle appeared, and again half a second later, each for 60%. Then it stands for half a second.
 * - **Quick Cut** (Basic): a cut of one sword and a low spinning kick in turn, one target, unmarked.
 *
 * THE CIRCLE IS DRAWN HERE, NOT BY ITS BRAIN, which would mark a charge's lane for a Movement ability: `bDrawsNoMarker`
 * and `MarkUntilTheStrike`, as the Diver's dive. IT IS DRAWN AGAIN AT THE FIRST CUT for the half second to the second,
 * so its fill says when that one lands too. One point, kept once: where the circle is, both cuts land (issue #471).
 *
 * IT CUTS ONLY WHAT IT HAS REACHED. The roll is a charge that harms nobody (`BeginCharge` with no damage and no shove),
 * so a pin, a pit or a wall stops it as it stops any charge; if it is then outside its own circle when the wind-up ends,
 * neither cut happens and the circle goes. Swords do not cut from where their holder is not.
 *
 * WHAT STOPS IT: anything that stops a wind-up (a stun, fear, death) before the first cut; the same three between the
 * cuts take the second one, its circle and its clip, and so does being outside its circle when the second is due (a
 * shove or a pull).
 *
 * EVERY FIGURE IS THE SIMULATION'S (`ARCHETYPES["Rift Duelist"]`, `ABILITIES["Rift Duelist"]`) or, for the circling and
 * the timing inside the attack, only here; each is a judgement, to be moved by play (`docs/DECISIONS.md`, 2026-12-21).
 * `tools/tests/test_the_rift_duelist_matches_the_model.py` holds the two together.
 */
UCLASS()
class CATACLYSM_API ACataclysmRiftDuelistCharacter : public ACataclysmDressedCreatureCharacter
{
	GENERATED_BODY()

public:
	ACataclysmRiftDuelistCharacter();

	virtual void AttackTarget(AActor* Target) override;
	virtual float DesignedSecondsBetweenAttacks() const override;
	virtual TArray<FCataclysmEnemyAbility> EnemyAbilities() const override;
	virtual void BeginEnemyAbilityWindUp(int32 Index, AActor* Target) override;
	virtual void UseEnemyAbility(int32 Index, AActor* Target, const FVector& AimedAt) override;
	virtual bool CirclePlaceFor(const AActor* Target, FVector& OutPlace) override;

	/** Its death ends its Twin Cut where it has got to; the shared class takes the circle away and Super stops its roll. */
	virtual void HandleDeath() override;

	/** Between its cuts and while it stands after them, its brain starts nothing and leaves it where it is. */
	virtual bool IsChannellingItsOwnAttack() const override
	{
		return TwinCut == ERiftDuelistTwinCut::SecondCutComing || TwinCut == ERiftDuelistTwinCut::Standing;
	}

	/** Its one ability beside the Quick Cut, which is `AttackTarget`. */
	enum : int32 { TwinCutAbility = 0 };

	// ---- Its figures, the model's; the archetype row `Rift_Duelist` sets its health, damage and armour ---------------

	static constexpr float DesignedAttackIntervalSeconds = 1.2f;
	static constexpr float DesignedResistancePercent = 10.0f;
	static constexpr float DesignedCritChancePercent = 10.0f;
	static constexpr float DesignedCritMultiplierPercent = 175.0f;
	static constexpr float DesignedEvasionPercent = 15.0f;
	static constexpr float DesignedEnergyShieldFraction = 0.0f;
	static constexpr float DesignedWalkSpeedCmPerSecond = 500.0f;
	static constexpr float DesignedTurnRateDegreesPerSecond = 480.0f;

	/** A sword's reach: the model's `ATTACK_REACH["Rift Duelist"]` and the Quick Cut's radius, 1.2 m. */
	static constexpr float DesignedMeleeReachCm = 120.0f;

	/** The model's body radius, 0.48 m, and half the height of its mesh, 187.6 cm, read from the asset 2026-12-21. */
	static constexpr float RiftDuelistCapsuleRadius = 48.0f;
	static constexpr float RiftDuelistCapsuleHalfHeight = 93.8f;
	static constexpr float RiftDuelistNoticeRadiusCm = 1000.0f;
	static constexpr float RiftDuelistRoamRadiusCm = 600.0f;

	// ---- Quick Cut -----------------------------------------------------------------------------------------------------

	/** `Attack3`, 0.400 s: its left sword strikes at 0.394 s, read from the clip 2026-12-21. */
	static constexpr float QuickCutStrikeSeconds = 0.394f;
	/** `Kick`, 0.967 s, a low spinning kick: its left foot strikes at 0.202 s, read from the clip 2026-12-21. */
	static constexpr float KickStrikeSeconds = 0.202f;
	static constexpr float LongestQuickCutSeconds = 0.967f;

	// ---- Twin Cut ------------------------------------------------------------------------------------------------------

	static constexpr float TwinCutRangeCm = 600.0f;
	/** The circle both cuts land in. */
	static constexpr float TwinCutRadiusCm = 200.0f;
	static constexpr float TwinCutCooldownSeconds = 6.0f;
	/** 0.4 + 2.0 / 3.5, from the wind-up rule. The first cut lands as it ends. */
	static constexpr float TwinCutWindUpSeconds = 0.9714f;
	/** Each cut's, so 120% for what stands in both, against the Movement slot's 100% for one blow. A judgement. */
	static constexpr float TwinCutDamagePercent = 60.0f;
	/** The second cut after the first: the model's `Interval`. */
	static constexpr float SecondsBetweenTheCuts = 0.5f;
	/** How long it stands after the second cut, the player's opening. A judgement. */
	static constexpr float StandsAfterTheCutsSeconds = 0.5f;
	static const TCHAR* TwinCutTags;

	/**
	 * THE ROLL. `Roll` is 1.967 s and is played across the whole wind-up, 2.02 times its authored speed. In it the body
	 * dives from 0.33 s, is on its back at about 1.1 s and on its feet again from about 1.4 s, so at that speed it leaves
	 * the ground at about 0.16 s and is up again at about 0.70 s. The clip does not move the root, so the body is moved
	 * between those two times.
	 */
	static constexpr float RollClipSeconds = 1.967f;
	static constexpr float RollLeavesAtSeconds = 0.15f;
	static constexpr float RollArrivesAtSeconds = 0.70f;
	/** Where it stops, short of the circle's middle: two bodies touch at 0.90 m, so it ends beside its target. */
	static constexpr float RollStopsShortCm = 100.0f;

	/** `Attack1`'s right sword strikes at 0.568 s; at 2.5 times its speed, the ceiling, it takes 0.227 s. */
	static constexpr float FirstCutStrikeSeconds = 0.568f;
	static constexpr float FirstCutPlayRate = MaximumPlayRate;
	/** When `Attack1` starts, into the wind-up, for its cut to land as the wind-up ends. */
	static constexpr float FirstCutClipAtSeconds = TwinCutWindUpSeconds - FirstCutStrikeSeconds / FirstCutPlayRate;
	/** `Attack2` starts from the pose `Attack1` ends in; its left sword strikes at 0.318 s. */
	static constexpr float SecondCutStrikeSeconds = 0.318f;
	/** When `Attack2` starts after the first cut, at its authored speed. */
	static constexpr float SecondCutClipAfterSeconds = SecondsBetweenTheCuts - SecondCutStrikeSeconds;

	static_assert(RollArrivesAtSeconds < FirstCutClipAtSeconds, "It would raise its sword while still rolling.");
	static_assert(SecondCutClipAfterSeconds > 0.0f, "The second cut's clip would have to start before the first lands.");
	static_assert(RollStopsShortCm < TwinCutRadiusCm, "It would roll to a stop outside the circle it cuts.");

	/** Where the Twin Cut under way, or the last one, strikes, on the floor: the middle of its circle. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Cataclysm|Enemy")
	FVector TwinCutCentre = FVector::ZeroVector;

	/** How far its Twin Cut has got. */
	ERiftDuelistTwinCut TwinCut = ERiftDuelistTwinCut::None;

	/** How many the last Twin Cut's two cuts struck; -1 for a cut that did not happen. For the tests. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Cataclysm|Enemy")
	int32 FirstCutCaught = -1;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Cataclysm|Enemy")
	int32 SecondCutCaught = -1;

	/** The clips of its two cuts, which no list of the shared class names: its one ability's clip is the roll. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Cataclysm|Enemy")
	TObjectPtr<UAnimSequence> FirstCutAnimation;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Cataclysm|Enemy")
	TObjectPtr<UAnimSequence> SecondCutAnimation;

	// ---- Running round to its target's side --------------------------------------------------------------------------

	/** How far from its target it runs. A judgement: outside every melee reach, inside its own roll. */
	static constexpr float CircleRadiusCm = 400.0f;
	/** From this many degrees off the way its target faces, it is at their side and attacks. A judgement. */
	static constexpr float AtTheSideDegrees = 70.0f;
	/** Each pass it is sent this much further round, and never beyond a right angle. */
	static constexpr float CircleStepDegrees = 40.0f;
	static constexpr float CircleGoalDegrees = 90.0f;
	/** The longest it circles before it attacks from wherever it has got to. A judgement; the sources are in
	 *  `docs/DECISIONS.md`. A quarter of that circle takes it 1.26 s. */
	static constexpr float LongestCircleSeconds = 2.0f;

	/** A phase no fight reaches: the Twin Cut has it while it is held back (the Death boss's `PhaseNeverReached`). */
	static constexpr int32 PhaseNeverReached = 1000;

	/** Whom it is running round, or has finished running round and not yet attacked. */
	TWeakObjectPtr<const AActor> CircledTarget;

	/** When it began, and which way it goes: 1 toward its target's right, -1 toward their left. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Cataclysm|Enemy")
	float CircleBeganAtSeconds = 0.0f;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Cataclysm|Enemy")
	float CircleSide = 1.0f;

	/** The angle from the way `Target` faces to `Where`, -180 to 180, positive toward their right. */
	static float DegreesRound(const AActor& Target, const FVector& Where);

	virtual float AttackReachCm() const override { return DesignedMeleeReachCm; }
	virtual float RoamRadiusCm() const override { return RiftDuelistRoamRadiusCm; }

	static const TCHAR* BodyMeshPathInUse;
	static const TCHAR* AnimationFolderPath;

protected:
	virtual void StepItsOwnRules() override;
	virtual void LoadItsOtherClips() override;
	virtual bool StillStrikesInItsOwnMarkers() const override
	{
		return TwinCut == ERiftDuelistTwinCut::SecondCutComing;
	}

private:
	/** Whether something holds its body where it is, so a roll would go nowhere: a pin, or standing in a pit. */
	bool CannotRoll() const;

	/** Whether its Twin Cut waits: for it to get round to `Target`'s side, or for it to be able to roll. */
	bool HoldsTheTwinCutBack(const AActor& Target) const;

	/** Where it runs next to get round `Target`, and which way; false when it is not to circle, or no longer. */
	bool FindsAPlaceRound(const AActor& Target, FVector& OutPlace, float& OutSide) const;

	/** Sets the body moving toward the circle's middle, to arrive when the roll's clip has it on its feet. */
	void RollIn(float WindUpElapsedSeconds);

	/** One cut of everything in the circle; how many it struck. */
	int32 CutTheCircle();

	/** Ends the Twin Cut where it has got to: no further cut, its circle gone, its second cut's clip stopped. */
	void EndTheTwinCut();

	/** When its wind-up began, and when its first cut landed. */
	float TwinCutBeganAtSeconds = 0.0f;
	float FirstCutLandedAtSeconds = 0.0f;

	/** Whether `Attack2` has been started for the second cut to come. */
	bool bSecondCutClipStarted = false;
};
