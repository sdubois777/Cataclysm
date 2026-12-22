// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"

class AActor;
class ACataclysmEnemyCharacter;
class ACataclysmGroundZone;
class ACataclysmTelegraphMarker;

/** What a ground zone is when one of the Void's enemy modifiers left it. `None` for every other zone. */
enum class ECataclysmVoidGround : uint8
{
	None,
	/** Void Rift: it deals heavy damage and nothing more. */
	Rift,
	/** Corrupted: it deals a little, and only the basic attack can be used in it. */
	Corrupted,
};

/** Why a player can use only the basic attack because of the Void's enemy modifiers, or `None`. */
enum class ECataclysmVoidLock : uint8
{
	None,
	NullificationField,
	CorruptedGround,
	/** Maddened with no living minion to turn on them. */
	Madness,
};

/** One blow Echoes of the Void still owes to whoever dealt the damage. */
struct FCataclysmVoidEcho
{
	/** The creature that lost the health. The echo is lost with it. */
	TWeakObjectPtr<ACataclysmEnemyCharacter> From;
	float Damage = 0.0f;
	float SecondsLeft = 0.0f;
};

/**
 * What the Void's enemy modifiers keep on the creature that carries them. OF THIS A SAVE KEEPS THE SPLIT ALONE
 * (`bHasSplit`, `bIsASplitHalf`, `AddedMaxHealth`), because it is once in a creature's life. The clocks are not saved, as
 * the Death and War modifiers' own are not: a creature restored from a save starts them again.
 */
struct FCataclysmVoidModifierState
{
	/** Void Twin: whether a blow heavy enough has landed and the split is still to be made; whether it has split. */
	bool bSplitWaits = false;
	bool bHasSplit = false;
	/** Whether this creature is the second half of one that split. */
	bool bIsASplitHalf = false;
	/** Maximum health added so that a second half can hold what it was given. See `ApplyStartingAttributes`. */
	float AddedMaxHealth = 0.0f;

	/** Void Rift: its clock, and a circle drawn and not yet opened. */
	float SecondsSinceRift = 0.0f;
	float RiftOpensInSeconds = 0.0f;
	FVector RiftAt = FVector::ZeroVector;
	TWeakObjectPtr<ACataclysmTelegraphMarker> RiftMarker;

	/** Nullification Field: its clock, whether it stands now, and its ring. */
	float FieldClockSeconds = 0.0f;
	bool bFieldStands = false;
	TWeakObjectPtr<ACataclysmTelegraphMarker> FieldRing;

	/** Corrupted: its clock. */
	float SecondsSinceCorruptedPatch = 0.0f;

	/** Every rift and patch it left that may still lie there. The floor's from its death or its taking on. */
	TArray<TWeakObjectPtr<ACataclysmGroundZone>> Ground;
};

/** What the Void's enemy modifiers are doing to a character. Written every quarter second. NOT SAVED. */
struct FCataclysmVoidEffectsOnACharacter
{
	/** A player only: standing in a Nullification Field, on corrupted ground, in a rift. */
	bool bInANullificationField = false;
	bool bOnCorruptedGround = false;
	bool bInAVoidRift = false;
	/** Every echo still on its way to this character. */
	TArray<FCataclysmVoidEcho> Echoes;
};

/**
 * The Void's eight enemy modifiers beside Touch of Nothing: Void Twin, Void Rift, Nullification Field, Crawling Insanity,
 * Echoes of the Void, All Consuming, Corrupted and Event Horizon. 2026-12-22; `docs/DECISIONS.md` holds the entry with
 * where each figure comes from.
 *
 * RULES THAT HOLD FOR ALL EIGHT:
 * - A creature that takes no hostile action does none of them (the medic's rule, #1680).
 * - They are a creature's own. A player wearing a dead creature's modifiers (#2899) is not lent them, as War's are not.
 * - What goes on from the creature itself ends when it dies or is taken as a thrall: its field, a circle no rift has
 *   opened in yet, and its echoes. THE GROUND IT LEFT STAYS FOR ITS OWN TIME, a rift and a corrupted patch, as Lingering
 *   Decay's zones and Funeral Pyre's pyres do. The Event Horizon is the one thing that begins then.
 *
 * EACH FIGURE IS WRITTEN HERE AND NOWHERE ELSE, and `tools/tests/test_void_enemy_modifiers_match_their_rows.py` holds it
 * against the sentence the player reads.
 */
struct CATACLYSM_API FCataclysmVoidModifiers
{
	/** The row keys in `game/Data/EnemyModifiers.csv`. */
	static const TCHAR* VoidTwinRow;
	static const TCHAR* VoidRiftRow;
	static const TCHAR* NullificationFieldRow;
	static const TCHAR* CrawlingInsanityRow;
	static const TCHAR* EchoesOfTheVoidRow;
	static const TCHAR* AllConsumingRow;
	static const TCHAR* CorruptedRow;
	static const TCHAR* EventHorizonRow;

	/** The damage type of what the eight deal. */
	static const FName VoidType;

	/** Void Rift and Corrupted act only with a player this near: Artillery Barrage's reach. */
	static constexpr float ReachCm = 2000.0f;

	// -- Void Twin: "The first time one hit takes more than 10% of its health, it splits in two." ---------------------
	static constexpr float SplitAtShareOfMaxHealth = 0.10f;
	/** "Each has half of the health that was left." */
	static constexpr float SplitHalfShare = 0.5f;

	// -- Void Rift ----------------------------------------------------------------------------------------------------
	static constexpr float RiftIntervalSeconds = 6.0f;
	static constexpr float RiftWarningSeconds = 1.0f;
	static constexpr float RiftRadiusCm = 200.0f;
	static constexpr float RiftSeconds = 5.0f;
	/** Of one of the creature's hits, each second. */
	static constexpr float RiftHitsPerSecond = 0.5f;

	// -- Nullification Field: "Every 8 seconds a field stands around it for 4 seconds." -------------------------------
	/** Up for four, gone for four: the owner's answer, 2026-12-22 ("Yes, as written"). */
	static constexpr float FieldStandsSeconds = 4.0f;
	static constexpr float FieldGoneSeconds = 4.0f;
	static constexpr float FieldRadiusCm = 400.0f;

	// -- Crawling Insanity: "Its attacks inflict madness for 3 seconds" -----------------------------------------------
	static constexpr float CrawlingInsanitySeconds = 3.0f;

	// -- Echoes of the Void: "25% of the health you take from it is dealt back to you after 3 seconds." ---------------
	/** AND AN ECHO CANNOT KILL THE PLAYER: the owner's answer, 2026-12-22 ("Yes, as written"). */
	static constexpr float EchoShareOfHealthLost = 0.25f;
	static constexpr float EchoDelaySeconds = 3.0f;

	// -- All Consuming: "Its attacks inflict 2 stacks of void splinter" -----------------------------------------------
	/** One application at the strength of two, because an effect runs once on a target. The seconds are the row's. */
	static constexpr float AllConsumingStacks = 2.0f;

	// -- Corrupted ----------------------------------------------------------------------------------------------------
	static constexpr float CorruptedIntervalSeconds = 5.0f;
	static constexpr float CorruptedRadiusCm = 300.0f;
	static constexpr float CorruptedSeconds = 10.0f;
	/** Of one of the creature's hits, each second. */
	static constexpr float CorruptedHitsPerSecond = 0.1f;

	// -- Event Horizon: "it leaves a small black hole that lasts 5 seconds" -------------------------------------------
	static constexpr float EventHorizonSeconds = 5.0f;
	static constexpr float EventHorizonRadiusCm = 600.0f;

	/** Whether the field stands `ClockSeconds` into its turn. It begins gone, so nobody walks into one unwarned. */
	static bool FieldStandsAt(float ClockSeconds);

	/**
	 * A quarter-second step for one living character: what the modifiers are doing to it, and what its own do. Called by
	 * `UCataclysmEnemyModifiers::TimedStep`.
	 *
	 * @return how many things happened. Read by tests
	 */
	static int32 Step(AActor* Character, float StepSeconds);

	/** A hit of `Attacker`'s took health from `Target`: Crawling Insanity and All Consuming. */
	static void OnHit(AActor* Attacker, AActor* Target);

	/**
	 * `Struck` lost `HealthLost` to `Striker`. Echoes of the Void answers every loss, a tick's as a hit's; Void Twin
	 * answers one hit, which is `bAHit`.
	 */
	static void OnHealthLost(AActor* Struck, AActor* Striker, float HealthLost, bool bAHit);

	/** A creature died: it lets go of what it put down, and an Event Horizon opens. */
	static void OnDeath(ACataclysmEnemyCharacter* Fallen);

	/**
	 * A creature died or was taken as a thrall. Its rifts and patches become the floor's, so they hurt the player's side
	 * as before until their own time is up; everything else it put down ends. THE FLOOR'S, because a zone whose owner is
	 * gone deals nothing, and a zone a thrall owns hurts the thrall's enemies. Safe to call twice.
	 */
	static void LetGoOfWhatItPutDown(ACataclysmEnemyCharacter* Creature);

	/** A creature left the world without dying: everything it still holds goes with it. Safe to call twice. */
	static void EndWhatItPutDown(ACataclysmEnemyCharacter* Creature);

	/**
	 * Why `Who` can use only the basic attack because of the Void, or `None`. ASKED BY EVERY PLACE THAT ASKS
	 * `UCataclysmSkillSlots::LockedStat`, beside that question, so the skill bar and a refused press agree. None for
	 * anybody but a living player.
	 */
	static ECataclysmVoidLock LockOn(const AActor* Who);

	static bool OnlyTheBasicAttackFor(const AActor* Who) { return LockOn(Who) != ECataclysmVoidLock::None; }

	/** Whether a living minion of this player's stands, summons and deployables alike. */
	static bool HasALivingMinion(const AActor* Player);

	/**
	 * Makes a freshly placed Common the second half of `Original`: marked, paying nothing, never splitting again, and
	 * each of the two with half of the health `Original` had left.
	 */
	static void ShareHealthWithASecondHalf(ACataclysmEnemyCharacter& Original, ACataclysmEnemyCharacter& Half);
};
