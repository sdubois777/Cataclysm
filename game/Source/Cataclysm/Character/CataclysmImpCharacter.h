// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "Character/CataclysmHeldMovements.h"
#include "CataclysmImpCharacter.generated.h"

/**
 * The Imp: fast swarming melee, weak on its own.
 *
 * WHAT IT DOES, from `ABILITIES['Imp']` in
 * `sim/cataclysm_sim/enemy_abilities.py`:
 *
 *   Rend   Strike   Basic   a claw swipe at whatever it is standing next to
 *
 * AND THAT IS THE WHOLE LIST. **`EnemyAbilities` is not overridden here**, so
 * this creature offers none, which is the only creature in the slice that
 * offers none. It is the design rather than an omission, and
 * `docs/Cataclysm_GDD_v2.md` says so in as many words: "The Imp has one attack
 * and nothing else, and that is the design rather than an omission." Rend is
 * not an entry in that array either -- like every other basic attack in this
 * project it is `MeleeReachCm` plus `AttackIntervalSeconds`.
 *
 * IT CANNOT TELEGRAPH, AND NOTHING HERE DECIDES THAT. The telegraph rule caps a
 * marker at `3.5 x (attack interval / 2 - 0.4)` metres, and at a 0.9 second
 * interval that is 0.2 metres -- smaller than the creature standing in it. So
 * the exclusion falls out of the creature being fast. The same document's Twenty
 * Markers subsection is why that matters: the enemies that arrive in packs are
 * exactly the ones that produce no markers, so a pack cannot fill the screen
 * with them.
 *
 * WHAT MAKES THIS CREATURE DIFFERENT FROM THE THREE THAT EXIST. It is the first
 * that is designed to arrive in numbers. **A pack is ten**, which the design
 * states outright, and the sandbox spawns ten. Everything about its shape
 * follows from that: its reach is set by where the second rank of a crowd
 * stands, its defence is evasion rather than armour so that area damage answers
 * it and single-target damage does not, and it has no ability, because whatever
 * an Imp does is multiplied by ten.
 *
 * ITS REACH IS SET BY THE PACK, NOT BY THE CREATURE. See DesignedMeleeReachCm.
 */
UCLASS()
class CATACLYSM_API ACataclysmImpCharacter : public ACataclysmEnemyCharacter
{
	GENERATED_BODY()

public:
	ACataclysmImpCharacter();

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	virtual void AttackTarget(AActor* Target) override;

	//~ Flinching when hit. Issue #745; see ACataclysmEnemyCharacter::FlinchFrom.
	virtual bool IsPlayingAOneShot() const override;
	virtual float PlayFlinchClip(class UAnimSequence* Clip) override;

	virtual void HandleDeath() override;
	virtual float SeenHeightCm() const override;

	/**
	 * Seconds between its attacks, BEFORE any buff.
	 *
	 * NOT `SecondsBetweenAttacks`, WHICH IS `final` ON THE ENEMY BASE. That
	 * one divides this by whatever the creature's buffs are worth, and a
	 * creature that overrode it instead would ignore every buff in the game
	 * without a word. See ACataclysmEnemyCharacter::CommanderMultiplier.
	 */
	virtual float DesignedSecondsBetweenAttacks() const override;

	virtual float AttackReachCm() const override { return DesignedMeleeReachCm; }
	virtual float SightRadiusCm() const override { return ImpNoticeRadiusCm; }
	virtual float RoamRadiusCm() const override { return ImpRoamRadiusCm; }

	// ----------------------------------------------------------------------
	// The designed stat block
	//
	// EVERY ONE OF THESE IS A COPY, and `sim/cataclysm_sim/enemy_stats.py` is
	// the original. `tools/tests/test_imp_matches_the_model.py` holds each of
	// them to that file, so when one of those fails the usual fix is to change
	// the C++. Continuous integration never builds this file, so that Python
	// test is the only thing checking these on a pull request.
	// ----------------------------------------------------------------------

	/** Seconds between claw swipes. `attack_interval` is 0.9, the shortest in
	 *  the slice. */
	static constexpr float DesignedAttackIntervalSeconds = 0.9f;

	/**
	 * How far it can reach, centre to centre, in centimetres.
	 *
	 * **SET BY THE PACK, NOT BY THE CREATURE, AND THAT IS THE WHOLE POINT.**
	 * `Radius` in `ABILITIES['Imp']` is 1.32 metres, and the design derives it
	 * from crowd geometry rather than from the length of an arm. Bodies cannot
	 * overlap, so a swarm queues in rings around whatever it is attacking, and a
	 * body of radius `r` standing `D` from the centre covers `2 x arcsin(r / D)`
	 * of the circle. With the player's 0.42 m capsule and this creature's 0.30 m
	 * body that gives:
	 *
	 *     first rank    0.72 m out     7 fit      7 in total
	 *     second rank   1.32 m out    13 fit     20 in total
	 *     third rank    1.92 m out    20 fit     40 in total
	 *
	 * **1.32 metres is exactly the second rank.** The design document commits to
	 * ten Imps killing a geared character in 5.4 seconds and twenty in 2.7, and
	 * one rank is seven. A reach that let only the rank in contact swing would
	 * make both of those figures false, because the eighth Imp onward would be
	 * standing behind the first seven doing nothing.
	 *
	 * SO TWENTY IS THE MOST THAT CAN EVER HIT AT ONCE, and the geometry is the
	 * only thing enforcing it. There is no attack-token rule and the design says
	 * there deliberately will not be one.
	 */
	static constexpr float DesignedMeleeReachCm = 132.0f;

	/** Percent of all incoming damage resisted. `resistance` is 0.0. Written out
	 *  rather than left to the base's default, so the zero is visibly designed
	 *  rather than visibly forgotten. */
	static constexpr float DesignedResistancePercent = 0.0f;

	/** `crit_chance` 5.0 and `crit_multiplier` 150.0, which is the archetype
	 *  baseline for both. This creature is not the one that lands big hits. */
	static constexpr float DesignedCritChancePercent = 5.0f;
	static constexpr float DesignedCritMultiplierPercent = 150.0f;

	/**
	 * Percent of blows it avoids outright. `evasion` is 25.0, the highest in the
	 * slice.
	 *
	 * **ITS DEFENCE IS NOT ARMOUR, AND `armor_share` IS EXACTLY ZERO.** No other
	 * creature in the roster has none at all. `enemy_stats.py` says why in as
	 * many words: evasion is the Imp's and the Hellhound's designed defence.
	 *
	 * AND IT IS WHAT MAKES AREA DAMAGE THE ANSWER TO A PACK. Evasion avoids
	 * direct attacks only, so a single-target build fighting twenty of these
	 * misses a quarter of its swings and an area skill misses none. The design
	 * document's advice for this creature is one line: bring area damage.
	 */
	static constexpr float DesignedEvasionPercent = 25.0f;

	/** `energy_shield_fraction` 0.0. Written out for the same reason the
	 *  resistance above is. */
	static constexpr float DesignedEnergyShieldFraction = 0.0f;

	/**
	 * How fast it moves. `move_speed` is 6.5 metres per second.
	 *
	 * **THE SECOND FASTEST THING IN THE GAME**, behind the Hellhound's 7.5 and
	 * ahead of every player class at 3.5, 4.0 and 4.6. The design document is
	 * blunt about what that means: "Walking away from an Imp is never an
	 * escape", so a pack that has closed cannot be un-closed on foot and the
	 * Movement slot is what breaks it.
	 *
	 * IT HAS NO SEPARATE CHASE SPEED. `chase_speed` is 0.0, the same arrangement
	 * the Abyssal Warden and the Hellhound have and the opposite of the Brute's.
	 *
	 * THE BASE CLASS DOES NOT SET MaxWalkSpeed AT ALL. An enemy that forgets to
	 * set it moves at Unreal's default 600 cm/s, which for this creature would
	 * be a silent slowing.
	 */
	static constexpr float DesignedWalkSpeedCmPerSecond = 650.0f;

	/** How fast it turns. `turn_rate_degrees` is the archetype default of 480,
	 *  which is what `ACataclysmEnemyCharacter` constructs every enemy with. */
	static constexpr float DesignedTurnRateDegreesPerSecond = 480.0f;

	// ----------------------------------------------------------------------
	// Its body
	// ----------------------------------------------------------------------

	/**
	 * The capsule's radius, in centimetres.
	 *
	 * **THE ONLY MEASURED BODY RADIUS IN THE ROSTER.** `body_radius` is 0.30 for
	 * this creature and 0.48 -- the dataclass default -- for the other six, which
	 * is the gap issue #366 tracks. The design document says where the 0.30 came
	 * from: it is the lesser imp minion's capsule in
	 * `game/Source/Cataclysm/AbilitySystem/CataclysmMinion.cpp`, "because it is
	 * the same creature".
	 *
	 * IT IS LOAD-BEARING RATHER THAN DECORATIVE. The ring arithmetic under
	 * DesignedMeleeReachCm above is computed from this number and the player's,
	 * and the creature's reach is computed from that. Change this and the reach
	 * has to move with it.
	 *
	 * Its own bodies (`FCataclysmImpBodies`) were made for this width.
	 */
	static constexpr float ImpCapsuleRadius = 30.0f;

	/**
	 * Half the capsule's height, in centimetres.
	 *
	 * FROM THE BODY IT WORE UNTIL 2026-12-23, an art pack's of 175.9 cm. The
	 * bodies made for it stand 1.1 m high and the capsule stayed as it was, for
	 * what can be hit, walked round and stood on is a rule and not a picture.
	 * `ResolveBody` drops the mesh by this, which puts its feet on the
	 * capsule's bottom, and `SeenHeightCm` keeps the health bar at the body.
	 *
	 * **THE DESIGN DOES NOT STATE A HEIGHT FOR THIS CREATURE.**
	 */
	static constexpr float ImpCapsuleHalfHeight = 87.95f;

	/** How far away it notices somebody, in centimetres. The same 10 metres the
	 *  Brute and the Abyssal Warden use. **No enemy has a designed notice
	 *  radius** and issue #383 is that gap. */
	static constexpr float ImpNoticeRadiusCm = 1000.0f;

	/** How far from where it started it wanders while it has seen nothing. The
	 *  same 6 metres the other three creatures use. */
	static constexpr float ImpRoamRadiusCm = 600.0f;

	// ----------------------------------------------------------------------
	// Its movements
	// ----------------------------------------------------------------------

	/** How many claw swipes are drawn between and how many ways there are to
	 *  fall. `ResolveBody` builds its arrays by them. */
	static constexpr int32 RendAnimationCount = 5;
	static constexpr int32 DeathAnimationCount = 3;

	/**
	 * The movement each of the five swipes is drawn with, by its name in
	 * `tools/models/imp_rig.py`. THERE ARE THREE: the light hand, the heavy
	 * hand and both, whose blows fall at 0.242, 0.276 and 0.308 s. Which of the
	 * five is drawn and when its blow lands (`RendStrikeSecondsFor`) is a rule
	 * and older than these movements; each swipe takes the movement whose blow
	 * falls nearest to it.
	 */
	static const TCHAR* RendAnimationNames[RendAnimationCount];

	/** Burnt out, thrown on its back, crawling. */
	static const TCHAR* DeathAnimationNames[DeathAnimationCount];

	/** The size its body is worn at. The bodies were made in their game size,
	 *  1.04 to 1.12 m high, which answers issue #760. */
	static constexpr float ImpMeshScale = 1.0f;

	/** How long each claw swipe runs, in seconds: all three were made for it. */
	static constexpr float RendAnimationSeconds = 0.8f;

	static_assert(RendAnimationSeconds < DesignedAttackIntervalSeconds,
		"The Imp's claw swipe is longer than the interval between swipes, so one "
		"would still be playing when the next began. Either the clip changed or "
		"the designed interval did; see tools/models/imp_rig.py and "
		"sim/cataclysm_sim/enemy_stats.py.");

	/**
	 * When a claw swipe connects, in seconds into its movement. Issue #783.
	 *
	 * MEASURED ON 2026-08-21 on the art pack's swipes this creature had then,
	 * `Attack_A_SetA`, `Attack_D_SetA` and `Attack_E_SetA`, which the Voidling
	 * still wears (`game/docs/enemy-source-assets.md`,
	 * `tools/tests/test_attack_impact_is_recorded.py`). Its own movements were
	 * made for these moments.
	 */
	static constexpr float RendAStrikeSeconds = 0.242f;
	static constexpr float RendDStrikeSeconds = 0.278f;
	static constexpr float RendEStrikeSeconds = 0.308f;

	/**
	 * When the two swipes nobody could measure are taken to connect: the mean of
	 * the three that were, 0.276 seconds.
	 *
	 * **A JUDGEMENT, RULED 2026-11-02 BY THE COORDINATING SESSION, AND NOT A
	 * MEASUREMENT.** The three measured swipes connect within 0.066 seconds of
	 * one another, so the mean is at most 0.034 seconds from any of them; the
	 * alternative, landing those two at once, would leave two swipes in five
	 * with the very fault issue #783 is about. Re-measure B and C and this goes.
	 *
	 * DERIVED HERE RATHER THAN WRITTEN AS A NUMBER, so it cannot drift from the
	 * three it is the mean of.
	 */
	static constexpr float RendUnmeasuredStrikeSeconds =
		(RendAStrikeSeconds + RendDStrikeSeconds + RendEStrikeSeconds) / 3.0f;

	static_assert(RendAStrikeSeconds < RendAnimationSeconds
		&& RendDStrikeSeconds < RendAnimationSeconds
		&& RendEStrikeSeconds < RendAnimationSeconds,
		"An Imp swipe is recorded as connecting after its own clip has ended. "
		"See game/docs/enemy-source-assets.md.");

	/**
	 * When the swipe at `Index` in `RendAnimationNames` connects. Zero for an
	 * index that is not a swipe, which lands a blow at once.
	 */
	static float RendStrikeSecondsFor(int32 Index);

	/**
	 * The ground speed its run was made for, in centimetres per second: a bound
	 * of 2.73 m in 0.42 s (`tools/models/imp_rig.py`).
	 */
	static constexpr float AuthoredJogSpeedCmPerSecond = 650.0f;

	/** Above this the creature is walking, below it is standing. A threshold
	 *  rather than zero, because a character's velocity is rarely exactly zero
	 *  while it settles against the floor. */
	static constexpr float WalkingThresholdCmPerSecond = 10.0f;

	/** Play rate floor and ceiling, the same two figures every other creature
	 *  clamps to. This creature's run plays at 1. */
	static constexpr float MinimumPlayRate = 0.2f;
	static constexpr float MaximumPlayRate = 2.5f;

	static_assert(
		DesignedWalkSpeedCmPerSecond
			/ (AuthoredJogSpeedCmPerSecond * ImpMeshScale) <= MaximumPlayRate,
		"The Imp's designed speed now needs a play rate above the ceiling, so "
		"its walk would be clamped and its feet would slide. Either the speed "
		"rose, the clip changed, or the mesh was scaled down -- a smaller mesh "
		"takes a shorter stride and needs a HIGHER rate for the same ground "
		"speed. See ImpMeshScale.");

	/** The play rate the walk needs so its planted foot does not slide. */
	static float JogPlayRate();

	/** The seconds between swipes really in use, which is the console override
	 *  when one is set and the designed figure otherwise. */
	static float AttackIntervalSecondsInUse();

	// ----------------------------------------------------------------------
	// What it is wearing and playing
	// ----------------------------------------------------------------------

	/**
	 * Puts one of its ten bodies and its movements on, where their files are.
	 *
	 * PUBLIC SO A TEST CAN CALL IT, the same reason the other three creatures'
	 * are public: whether `BeginPlay` runs at all depends on how the world was
	 * built.
	 *
	 * @return whether the mesh was found and worn
	 */
	bool ResolveBody(bool bIncludeAnimation = true);

	/**
	 * Puts the right looping clip on, or leaves a one-shot alone to finish.
	 *
	 * PUBLIC SO A TEST CAN DRIVE IT WITHOUT TICKING A WORLD.
	 */
	void UpdateLoopingAnimation();

	// ----------------------------------------------------------------------
	// The bodies made for it alone (`FCataclysmImpBodies`)
	// ----------------------------------------------------------------------

	/** Names one of the ten bodies, which `ResolveBody` then puts on. It does so itself, each imp the next, unless one was named. */
	void ChooseItsBody(int32 Which);

	/**
	 * How long an Imp takes to claw its way out of the ground: its movement for it. The player's own takes as long
	 * (`ACataclysmMinion::SecondsToRise`).
	 */
	static constexpr float ClawsOutSeconds = 0.9f;

	/**
	 * It claws its way out of the ground at `FloorZ`, below where it stands: it does nothing hostile until it is out and can be
	 * struck meanwhile (`BeginTheClimb`). FOR WHAT IS SAID TO COME OUT OF THE GROUND, ruled 2026-12-23: the Gatekeeper's Call
	 * the Damned, Grave Tide and Cryptquake. Every other Imp that a rule brings stands there at once, as before.
	 */
	void ClawOutOfTheGround(double FloorZ);

	/** Which of the ten it wears, or `INDEX_NONE` before one was chosen. */
	int32 GetBody() const { return WhichBody; }

	/** Standing and walking, once loaded. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Cataclysm|Enemy")
	TObjectPtr<class UAnimSequence> IdleAnimation;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Cataclysm|Enemy")
	TObjectPtr<class UAnimSequence> JogAnimation;

	/**
	 * The five claw swipes, one of which is drawn per attack.
	 *
	 * **FIVE RATHER THAN ONE, BECAUSE THIS CREATURE ARRIVES IN TENS.** The
	 * Hellhound has one bite and says so: "one clip, not three... there is
	 * nothing to queue". That reasoning holds for a creature you meet alone.
	 * Ten of these swinging the same 0.8 second clip is the one place in this
	 * project where a single clip is visibly wrong. Its
	 * bodies have three movements, each for the one heavy arm and for the other.
	 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Cataclysm|Enemy")
	TArray<TObjectPtr<class UAnimSequence>> RendAnimations;

	/** Which looping clip is on now, or null while a one-shot has the mesh.
	 *  Read by tests, which cannot otherwise see what is playing. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Cataclysm|Enemy")
	TObjectPtr<class UAnimSequence> CurrentLoopingAnimation;

	/** The clip the last one-shot chose. Read by tests for the same reason. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Cataclysm|Enemy")
	TObjectPtr<class UAnimSequence> LastPlayedAnimation;

	/**
	 * The rate the last one-shot was played at, or zero when nothing played.
	 * Issue #783: a swipe's damage waits for its strike divided by this, so a
	 * swipe compressed by a short interval connects sooner and so does its
	 * damage. The same name the Brute's record has.
	 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Cataclysm|Enemy")
	float LastPlayedRate = 0.0f;

	/**
	 * Which of `RendAnimationNames` the last swipe drew, or `INDEX_NONE` before
	 * the first. Issue #783.
	 *
	 * DRAWN WITH OR WITHOUT THE ART, because the swipe decides when its damage
	 * lands and that moment must not depend on whether the clip could be shown.
	 * Read by tests, which cannot otherwise tell which strike time applies.
	 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Cataclysm|Enemy")
	int32 LastRendDrawn = INDEX_NONE;

	/**
	 * When the clip a one-shot started will finish, in world seconds.
	 *
	 * THIS IS WHAT STOPS THE HELD FINAL FRAME. Without it nothing knows a swipe
	 * has ended, so the mesh sits on the last pose until the next one begins.
	 * Zero means nothing is playing.
	 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Cataclysm|Enemy")
	float OneShotEndsAtSeconds = 0.0f;

	/** Whether an animation Blueprint took the mesh. When one has, nothing here
	 *  sets an animation, because two things driving one component fight. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Cataclysm|Enemy")
	bool bAnimationBlueprintBound = false;

	/**
	 * Salt for the stream that draws which claw swipe plays.
	 *
	 * SO IT IS NOT THE STREAM ANYTHING ELSE DRAWS FROM. The base class already
	 * keeps a `DeathDrawSalt` for exactly this reason: two draws seeded from the
	 * same creature at the same moment would agree with each other, which for a
	 * swipe and a death would mean the fifth clip always went with the fifth
	 * way of falling over.
	 */
	static constexpr int32 RendDrawSalt = 0x52454E44;

private:
	/** Plays one clip once and records it. Returns how long it will take, which
	 *  is its length divided by whatever rate it needed. A window of zero means
	 *  play it at its authored speed for as long as it is. */
	float PlayOneShot(class UAnimSequence* Animation, float HoldSeconds = 0.0f);

	/** Draws a swipe and plays it if the art is here. Returns the index drawn,
	 *  which is drawn either way; see `LastRendDrawn`. */
	int32 PlayRendAnimation();

	/** Names the hit reactions of one of the ten bodies. */
	void NameItsHitReactions(int32 ForBody);

	/** Loads every movement of its body. */
	void LoadItsClips();

	/** Shows it clawing its way out of the ground. True while it does. */
	bool ShowItClimb();

	/** Shows it stunned or knocked down. True while it is, and then nothing else says what loops. */
	bool ShowItHeld();
	virtual bool ShowsItsOwnStun() const override { return bDressed && Held.Stunned; }

	UPROPERTY(Transient)
	FCataclysmHeldMovements Held;

	/** Whether that body is on. */
	bool bDressed = false;

	UPROPERTY(Transient)
	TObjectPtr<class UAnimSequence> AfraidClip;
	UPROPERTY(Transient)
	TObjectPtr<class UAnimSequence> ClimbClip;
	/** Whether its climb has begun to be shown. */
	bool bClimbShown = false;
};
