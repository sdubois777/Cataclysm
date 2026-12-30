// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "Character/CataclysmHellhoundBodies.h"
#include "Character/CataclysmHeldMovements.h"
#include "CataclysmHellhoundCharacter.generated.h"

/**
 * The Hellhound: an aggressive charger that leaves fire trails.
 *
 * WHAT IT DOES, from `ABILITIES['Hellhound']` in
 * `sim/cataclysm_sim/enemy_abilities.py`:
 *
 *   Maul       Strike    Basic     a bite at whatever it is standing against
 *   Hellrush   Movement  Movement  a 10 m charge that leaves the lane burning
 *
 * **THE BURNING LANE USED TO BURN THIS CREATURE AND ITS ALLIES, AND NO
 * LONGER DOES.** Until 2026-08-20 it carried `GroundHitsAllies=1` and was
 * the one source of friendly fire in the game: other demons burned in it and
 * so did the Hellhound. The project owner then set a general rule -- **a
 * creature does not burn itself or its own side** -- and this creature is
 * the one that rule was written against.
 *
 * WHAT IT COST, WHICH IS WORTH KNOWING BEFORE ANYBODY PROPOSES IT AGAIN. The
 * old behaviour rewarded a player for reading the ground, because a Hellhound
 * whose return path crossed its own lane took its own fire. That is gone, and
 * the lane is now a place the player must not stand, like every other burning
 * ground in the game. `docs/DECISIONS.md` carries the reversal and says the
 * levers to reach for first if the trail needs something of its own: its
 * duration or its damage, not friendly fire.
 *
 * `ACataclysmGroundZone::bBurnsEveryone` still exists and has no callers.
 *
 * WHAT MAKES THIS CREATURE DIFFERENT FROM THE OTHER TWO THAT EXIST. It is the
 * fastest thing in the roster at 7.5 metres per second, against a Brute's 3.0
 * and an Abyssal Warden's 2.8, and against player classes at 3.5 to 4.6. **It is
 * designed to catch the player**, which is the opposite of the Abyssal Warden,
 * and it is the first creature in this project for which that is true. Issue
 * #417 records the Brute doing it by accident and treats it as a defect; here it
 * is the design.
 *
 * IT WEARS ONE OF FOUR BODIES OF OUR OWN since 2026-12-24 (`FCataclysmHellhoundBodies`), rolled once and kept over a save. Which of
 * them it is changes how it looks and nothing else. Until then it wore the Paragon pack of a goblin that rides a beast, rider and all.
 *
 * IT PROWLS UNTIL IT HAS NOTICED SOMEBODY, at 2.0 metres per second, and is in its gallop 0.40 seconds after it has. Ruled by the
 * coordinating session on 2026-12-24; until then it ran at its full speed while it roamed too.
 */
UCLASS()
class CATACLYSM_API ACataclysmHellhoundCharacter : public ACataclysmEnemyCharacter
{
	GENERATED_BODY()

public:
	ACataclysmHellhoundCharacter();

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void HandleDeath() override;
	virtual float SeenHeightCm() const override;
	virtual float DesignedSpeedNowCmPerSecond() const override;

	virtual void AttackTarget(AActor* Target) override;

	//~ Flinching when hit. Issue #745; see ACataclysmEnemyCharacter::FlinchFrom.
	virtual bool IsPlayingAOneShot() const override;
	virtual float PlayFlinchClip(class UAnimSequence* Clip) override;

	/**
	 * Seconds between its attacks, BEFORE any buff.
	 *
	 * NOT `SecondsBetweenAttacks`, WHICH IS `final` ON THE ENEMY BASE. That
	 * one divides this by whatever the creature's buffs are worth, and a
	 * creature that overrode it instead would ignore every buff in the game
	 * without a word. See ACataclysmEnemyCharacter::CommanderMultiplier.
	 */
	virtual float DesignedSecondsBetweenAttacks() const override;

	virtual TArray<FCataclysmEnemyAbility> EnemyAbilities() const override;
	virtual void UseEnemyAbility(int32 Index, AActor* Target,
								 const FVector& AimedAt) override;
	virtual void BeginEnemyAbilityWindUp(int32 Index, AActor* Target) override;

	/**
	 * Which entry of EnemyAbilities is which.
	 *
	 * ONE ABILITY, SO THERE IS NO PRIORITY TO GET WRONG. The Abyssal Warden has
	 * two and the order of its array is what decides which it reaches for; this
	 * creature has Hellrush and its bite, and a bite is not an entry here at
	 * all -- it is `MeleeReachCm` plus `AttackIntervalSeconds`.
	 */
	enum : int32 { HellrushAbility = 0 };

	virtual float AttackReachCm() const override { return DesignedMeleeReachCm; }
	virtual float SightRadiusCm() const override { return HellhoundNoticeRadiusCm; }
	virtual float RoamRadiusCm() const override { return HellhoundRoamRadiusCm; }

	// ----------------------------------------------------------------------
	// The designed stat block
	//
	// EVERY ONE OF THESE IS A COPY, and `sim/cataclysm_sim/enemy_stats.py` is
	// the original. `tools/tests/test_hellhound_matches_the_model.py` holds each
	// of them to that file, so when one of those fails the usual fix is to
	// change the C++ rather than the model. Continuous integration never builds
	// this file, so that Python test is the only thing checking these on a pull
	// request.
	// ----------------------------------------------------------------------

	/** Seconds between bites. `attack_interval` is 1.1. */
	static constexpr float DesignedAttackIntervalSeconds = 1.1f;

	/**
	 * How far it can bite from, centre to centre, in centimetres.
	 *
	 * MAUL'S OWN RADIUS, 0.9 metres, from `ABILITIES['Hellhound']`. The same
	 * figure the Abyssal Warden's reach is, and the model's note says why it is
	 * not telegraphed at that size: "a 1.1 second attack interval allows a 0.5
	 * metre marker, which is smaller than the animal standing in it".
	 */
	static constexpr float DesignedMeleeReachCm = 90.0f;

	/** Percent of all incoming damage resisted. `resistance` is 10.0. */
	static constexpr float DesignedResistancePercent = 10.0f;

	/** `crit_chance` 15.0 and `crit_multiplier` 175.0. The highest critical
	 *  strike chance in the slice, which suits a creature built to reach you. */
	static constexpr float DesignedCritChancePercent = 15.0f;
	static constexpr float DesignedCritMultiplierPercent = 175.0f;

	/**
	 * Percent of blows it avoids outright. `evasion` is 20.0.
	 *
	 * ITS DEFENCE IS NOT ARMOUR. `armor_share` is 0.30 against the Brute's 2.0,
	 * so this creature survives by not being hit rather than by absorbing.
	 * `enemy_stats.py` says so in as many words: evasion is the Imp's and the
	 * Hellhound's designed defence.
	 */
	static constexpr float DesignedEvasionPercent = 20.0f;

	/** `energy_shield_fraction` 0.0. Written out rather than left to the base's
	 *  default, so the zero is visibly designed rather than visibly forgotten. */
	static constexpr float DesignedEnergyShieldFraction = 0.0f;

	/**
	 * How fast it prowls while it has noticed nobody, on its way back after losing somebody too. `move_speed` is 2.0 metres per second.
	 *
	 * THE BASE CLASS DOES NOT SET MaxWalkSpeed AT ALL, so the constructor does, to this.
	 */
	static constexpr float DesignedWalkSpeedCmPerSecond = 200.0f;

	/**
	 * How fast it runs in everything else: chasing and fleeing above all. `chase_speed` is 7.5 metres per second.
	 *
	 * **THE FASTEST THING IN THE GAME.** Player classes run at 3.5, 4.0 and 4.6
	 * metres per second, so this creature closes on all of them and none of them
	 * outruns it. That is its design rather than an oversight: the roster calls
	 * it "an aggressive charger", and a charger that can be walked away from is
	 * not one.
	 */
	static constexpr float DesignedChaseSpeedCmPerSecond = 750.0f;

	/** How fast it turns. `turn_rate_degrees` is the archetype default of 480,
	 *  which is what `ACataclysmEnemyCharacter` constructs every enemy with. */
	static constexpr float DesignedTurnRateDegreesPerSecond = 480.0f;

	// ----------------------------------------------------------------------
	// Its body
	// ----------------------------------------------------------------------

	/**
	 * The capsule's radius, in centimetres.
	 *
	 * 48 IS THE ARCHETYPE DEFAULT (`body_radius` 0.48). The four bodies are 50 to 86 cm wide and far longer than that; they
	 * are set back over it (`FCataclysmHellhoundBodies::SetBackCm`) and no rule changed with them.
	 */
	static constexpr float HellhoundCapsuleRadius = 48.0f;

	/**
	 * Half the capsule's height, in centimetres.
	 *
	 * Taller than the bodies it wears, which stand 104 to 133 cm high: half the height of the pack's beast with its rider, and kept,
	 * because what strikes it is worked out with it. The health bar hangs at the body (`SeenHeightCm`).
	 */
	static constexpr float HellhoundCapsuleHalfHeight = 106.25f;

	/** How far away it notices somebody, in centimetres. The same 10 metres the
	 *  Abyssal Warden uses. **No enemy has a designed notice radius** and issue
	 *  #383 is that gap; this matches the creature nearest it in size. */
	static constexpr float HellhoundNoticeRadiusCm = 1000.0f;

	/** How far from where it started it wanders while it has seen nothing. */
	static constexpr float HellhoundRoamRadiusCm = 600.0f;

	// ----------------------------------------------------------------------
	// Hellrush, the charge that leaves a lane on fire
	//
	// EVERY NUMBER HERE IS A COPY of `ABILITIES['Hellhound']` in
	// `sim/cataclysm_sim/enemy_abilities.py`, except the speed, which that file
	// does not state and which is marked below as the judgement it is.
	// ----------------------------------------------------------------------

	/** How far it charges, in centimetres. `Range` is 10 metres. */
	static constexpr float HellrushRangeCm = 1000.0f;

	/** Half the lane's width. `Radius` is 1.5 metres, the same narrow corridor
	 *  the Abyssal Warden's charge draws: a lane to step out of rather than a
	 *  wall to be caught by. */
	static constexpr float HellrushRadiusCm = 150.0f;

	/** Seconds before it may be used again. `cooldown` is 5.0, which is also
	 *  the Movement slot's cooldown in `game/Data/SkillSlots.csv` and the
	 *  minimum the telegraph rules set for anything drawing a large marker. */
	static constexpr float HellrushCooldownSeconds = 5.0f;

	/**
	 * How long the lane is on the ground before the creature sets off.
	 *
	 * DERIVED FROM THE RADIUS. The rule is `0.4 + Radius / 3.5` seconds, from
	 * the Attack Telegraphs subsection of `docs/Cataclysm_GDD_v2.md` and
	 * `wind_up_seconds` in the model. 0.4 + 1.5 / 3.5 is 0.8286, which both
	 * round to 0.83. The same figure the Abyssal Warden's charge uses, because
	 * it draws a lane of the same width.
	 *
	 * ITS MOVEMENT, `Rush_WindUp`, WAS MADE FOR IT and is as long.
	 */
	static constexpr float HellrushWindUpSeconds = 0.83f;

	static_assert(
		HellrushWindUpSeconds > 0.4f + HellrushRadiusCm / 100.0f / 3.5f - 0.002f
		&& HellrushWindUpSeconds < 0.4f + HellrushRadiusCm / 100.0f / 3.5f + 0.002f,
		"Hellrush's wind-up has drifted from the radius it is derived from. The "
		"rule is 0.4 + Radius / 3.5 seconds, from the Attack Telegraphs "
		"subsection of docs/Cataclysm_GDD_v2.md. Change both or neither.");

	/**
	 * How fast it travels while charging, in centimetres per second.
	 *
	 * **CHOSEN, NOT DERIVED, AND IT IS THE ONE NUMBER ON THIS CREATURE THAT IS.**
	 * The Abyssal Warden's charge speed falls out of its clip: 800 cm over the
	 * 0.700 seconds `Stampede` runs for. This creature's own `Rush` was made
	 * after the number and for it: two rounds in 0.700 seconds.
	 *
	 * WHERE IT COMES FROM: the charge takes the same 0.700 seconds the Abyssal
	 * Warden's does, over this creature's longer 10 metres. A charge's DURATION
	 * is what a player reads once the marker has gone, so two charges that last
	 * the same time read the same, and 1000 / 0.7 is 1428.57.
	 *
	 * IT IS 1.9 TIMES THIS CREATURE'S OWN RUN, against the Abyssal Warden's
	 * 4.08. That is right rather than inconsistent: this creature already moves
	 * at 7.5 metres per second, so a charge does not have to be what makes it
	 * fast. **Only playing settles whether it is enough**, and the console
	 * variable below is what settles it without a rebuild.
	 */
	static constexpr float HellrushSpeedCmPerSecond = 1428.57f;

	/**
	 * The shortest distance worth charging, in centimetres.
	 *
	 * DERIVED, NOT CHOSEN. A charge that covers less ground than the creature
	 * could simply walk during its own wind-up is strictly worse than not
	 * winding up at all -- the design's own test, stated in this creature's own
	 * section. At 750 cm/s for 0.83 seconds that is 622.5 cm.
	 *
	 * **IT IS 62% OF THE RANGE, WHICH IS FAR NARROWER A BAND THAN THE ABYSSAL
	 * WARDEN'S 29%.** This creature walks so fast that most of its charge's
	 * reach is ground it could cover on foot anyway, so Hellrush is legal only
	 * between 6.2 and 10 metres. That follows from the design rather than from
	 * anything decided here, and it is worth knowing before somebody wonders
	 * why the creature rarely charges.
	 */
	static constexpr float HellrushMinimumRangeCm = 622.5f;

	static_assert(
		HellrushMinimumRangeCm
			> DesignedChaseSpeedCmPerSecond * HellrushWindUpSeconds - 0.01f
		&& HellrushMinimumRangeCm
			< DesignedChaseSpeedCmPerSecond * HellrushWindUpSeconds + 0.01f,
		"Hellrush's minimum range has drifted from the running speed and wind-up it "
		"is derived from. A charge shorter than the creature could walk during "
		"its own telegraph is worse than no charge.");

	static_assert(HellrushMinimumRangeCm < HellrushRangeCm,
		"Hellrush can never be used: the shortest distance worth charging is "
		"further than it can charge. Either the creature got faster, the wind-up "
		"got longer, or the range got shorter.");

	/** What one pass is worth, as a percentage of an ordinary hit. The Movement
	 *  row of `game/Data/SkillSlots.csv`, the same figure the Abyssal Warden's
	 *  charge uses. */
	static constexpr float HellrushDamagePercent = 100.0f;

	/** How far it shoves what it runs through. `Knockback` is 4 metres, and it
	 *  is the third of the three enemy abilities the design names as displacing
	 *  the player. Issue #625 built the other two and could not build this one,
	 *  because this creature had no class to put it on. */
	static constexpr float HellrushKnockbackCm = 400.0f;

	/** Half the width of the lane it leaves burning. `GroundRadius` is 1.5
	 *  metres, the same as the charge's own, so what burned you is what the
	 *  marker showed. */
	static constexpr float HellrushGroundRadiusCm = 150.0f;

	/** How long the lane burns. `GroundDuration` is 4 seconds. */
	static constexpr float HellrushGroundSeconds = 4.0f;

	/** What one second in the fire is worth, as a percentage of an ordinary
	 *  hit. `GroundPercent` is 25.0, so standing in the whole 4 seconds costs
	 *  the same as one pass of the charge itself. */
	static constexpr float HellrushGroundPercent = 25.0f;

	/** The Hellrush cooldown really in use, which is the console override when
	 *  one is set and the designed figure otherwise. */
	static float HellrushCooldownSecondsInUse();

	/** The charge speed really in use, same arrangement. This is the figure the
	 *  header labels a judgement, so it is the one most likely to move in a play
	 *  session. */
	static float HellrushSpeedCmPerSecondInUse();

	/** The lane this creature last left burning, or null. Read by tests, which
	 *  have nothing else to look at. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Cataclysm|Enemy")
	TObjectPtr<class ACataclysmGroundZone> LastLaneLeftBurning;

	// ----------------------------------------------------------------------
	// Its movements
	// ----------------------------------------------------------------------

	/** How long a bite is, in seconds: `Bite_Left` and `Bite_Right`. */
	static constexpr float MaulAnimationSeconds = FCataclysmHellhoundBodies::BiteSeconds;

	static_assert(MaulAnimationSeconds < DesignedAttackIntervalSeconds,
		"The Hellhound's bite is longer than the interval between bites, so one "
		"bite would still be playing when the next began.");

	/**
	 * When the bite connects, in seconds into its movement: where the teeth meet. Ruled by the coordinating session, 2026-12-23. It was
	 * nought until then, because the moment could not be measured on the art pack's clip. Issue #783.
	 */
	static constexpr float MaulStrikeSeconds = FCataclysmHellhoundBodies::BiteMeetsSeconds;

	/** The speed its gallop was made for. */
	static constexpr float AuthoredJogSpeedCmPerSecond = FCataclysmHellhoundBodies::RunCmPerSecond;

	/** Slower than this it is seen to prowl and faster to gallop, whatever makes it so slow or so fast. */
	static constexpr float ProwlsUpToCmPerSecond = 300.0f;

	/** Above this the creature is walking, below it is standing. A threshold
	 *  rather than zero, because a character's velocity is rarely exactly zero
	 *  while it settles against the floor, and a walk clip flickering on for a
	 *  frame at a time reads worse than either state does on its own. */
	static constexpr float WalkingThresholdCmPerSecond = 10.0f;

	/** Play rate floor and ceiling, the same two figures the Abyssal Warden and
	 *  the Brute clamp to. Below the floor an animation reads as frozen; above
	 *  the ceiling it reads as a blur. Its three gaits were made for its three
	 *  speeds, so nothing but a haste or a slow moves the rate off 1. */
	static constexpr float MinimumPlayRate = 0.2f;
	static constexpr float MaximumPlayRate = 2.5f;

	/** The rate its gallop plays at while it runs at its designed speed, so that a paw that carries does not slide. */
	static float JogPlayRate();

	/** The seconds between bites really in use, which is the console override
	 *  when one is set and the designed figure otherwise. */
	static float AttackIntervalSecondsInUse();

	// ----------------------------------------------------------------------
	// What it is wearing and playing
	// ----------------------------------------------------------------------

	/**
	 * Puts one of the four bodies and its movements on, if their files are there.
	 *
	 * PUBLIC SO A TEST CAN CALL IT, the same reason
	 * `ACataclysmAbyssalWardenCharacter::ResolveBody` is public: whether
	 * `BeginPlay` runs at all depends on how the world was built.
	 *
	 * @return whether the mesh was found and worn
	 */
	bool ResolveBody(bool bIncludeAnimation = true);

	/**
	 * Puts the right looping clip on, or leaves a one-shot alone to finish.
	 *
	 * PUBLIC SO A TEST CAN DRIVE IT WITHOUT TICKING A WORLD, which is what makes
	 * the standing-and-walking behaviour checkable at all.
	 */
	void UpdateLoopingAnimation();

	/** Names the body it wears and its movements; `ResolveBody` puts it on. Public for the tests. */
	void ChooseItsBody(int32 Which);

	/** The next bite's movement, to the left and to the right in turn. Public for the tests. */
	void PlayMaulAnimation();

	/** Asked at the beginning of each frame: whether it has just noticed somebody and starts into its gallop. Public for the tests. */
	void SeeWhetherItHasNoticedSomebody();

	/** How bright its fire is, from 0 at rest to 1 as it charges, when it is twice as bright. */
	float FireGrownShare = 0.0f;

	/** Lets the fire grow over the warning of its charge and go back after it. Asked each frame; public for the tests. */
	void LetTheFireGrow(float Seconds);

	/** In how many seconds the fire goes back after a charge, or after a warning that was broken off. */
	static constexpr float FireGoesBackSeconds = 0.4f;
	/** And in how many it is up if it charges without a warning of its own, as with a modifier's charge. */
	static constexpr float FireLeapsUpSeconds = 0.1f;

	/** Standing, galloping, prowling, charging and fleeing, once loaded: what repeats. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Cataclysm|Enemy")
	TObjectPtr<class UAnimSequence> IdleAnimation;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Cataclysm|Enemy")
	TObjectPtr<class UAnimSequence> JogAnimation;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Cataclysm|Enemy")
	TObjectPtr<class UAnimSequence> ProwlAnimation;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Cataclysm|Enemy")
	TObjectPtr<class UAnimSequence> RushAnimation;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Cataclysm|Enemy")
	TObjectPtr<class UAnimSequence> AfraidAnimation;

	/** The bite to its left and the one to its right, which it does in turn. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Cataclysm|Enemy")
	TArray<TObjectPtr<class UAnimSequence>> MaulAnimations;

	/** The start from the prowl into the gallop, once. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Cataclysm|Enemy")
	TObjectPtr<class UAnimSequence> NoticesAnimation;

	/** What plays while the lane is on the floor and the creature gathers itself, and how it brakes at the lane's end. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Cataclysm|Enemy")
	TObjectPtr<class UAnimSequence> HellrushAnimation;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Cataclysm|Enemy")
	TObjectPtr<class UAnimSequence> RushEndAnimation;

	/** How it dies: in the run, thrown on its side, or burning out. `HandleDeath` leaves of them what fits. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Cataclysm|Enemy")
	TObjectPtr<class UAnimSequence> DeathGoesOn;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Cataclysm|Enemy")
	TObjectPtr<class UAnimSequence> DeathThrown;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Cataclysm|Enemy")
	TObjectPtr<class UAnimSequence> DeathBurnsOut;

	/** Which looping clip is on now, or null while a one-shot has the mesh.
	 *  Read by tests, which cannot otherwise see what is playing. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Cataclysm|Enemy")
	TObjectPtr<class UAnimSequence> CurrentLoopingAnimation;

	/** The clip the last one-shot chose. Read by tests for the same reason. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Cataclysm|Enemy")
	TObjectPtr<class UAnimSequence> LastPlayedAnimation;

	/** The rate the last one-shot was played at, or zero when nothing played.
	 *  What the bite's strike is divided by once it is measured; issue #783.
	 *  The same name the Brute's and the Imp's records have. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Cataclysm|Enemy")
	float LastPlayedRate = 0.0f;

	/**
	 * When the clip a one-shot started will finish, in world seconds.
	 *
	 * THIS IS WHAT STOPS THE HELD FINAL FRAME. Without it nothing knows a bite
	 * has ended, so the mesh sits on the last pose until the next one begins.
	 * Zero means nothing is playing.
	 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Cataclysm|Enemy")
	float OneShotEndsAtSeconds = 0.0f;

	/** Whether an animation Blueprint took the mesh. When one has, nothing here
	 *  sets an animation, because two things driving one component fight. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Cataclysm|Enemy")
	bool bAnimationBlueprintBound = false;

protected:
	virtual bool ShowsItsOwnStun() const override { return bDressed && Held.Stunned; }

private:
	/**
	 * Plays one clip once and records it. Returns how long it will take, which
	 * is its length divided by whatever rate it needed. A window of zero means
	 * play it at its authored speed for as long as it is.
	 *
	 * `Under` is the loop that is seen as it ends, begun `UnderStartsAt` seconds into itself; without one the loop of before runs on. With
	 * `BlendOutSeconds` of nought it is seen to its last picture.
	 */
	float PlayOneShot(class UAnimSequence* Animation, float HoldSeconds = 0.0f, class UAnimSequence* Under = nullptr,
					  float UnderStartsAt = 0.0f, float BlendOutSeconds = 0.15f);

	/** The loop for what it does now, and how fast it goes. */
	class UAnimSequence* LoopNow(float& PlayRate) const;

	/** Shows it stunned or knocked down; whether it is. */
	bool ShowItHeld();

	void NameItsHitReactions(int32 ForBody);
	void LoadItsClips();

	/** Seconds since it noticed somebody while it starts into its gallop, and below nought when it does not. */
	float SecondsIntoItsStart() const;

	UPROPERTY(Transient)
	FCataclysmHeldMovements Held;

	/** Whether it wears a body and not the placeholder. */
	bool bDressed = false;
	/** Whether the next bite goes to its left. */
	bool bBitesLeft = true;
	/** Whether it had noticed nobody when it last looked. */
	bool bHasNoticedNobody = true;
	bool bWasCharging = false;
	/** When it noticed somebody, in world seconds. */
	float NoticedAtSeconds = -1000.0f;
	/** The number of its material at rest, which is set by eye there. */
	float GlowAtRest = 0.0f;
};
