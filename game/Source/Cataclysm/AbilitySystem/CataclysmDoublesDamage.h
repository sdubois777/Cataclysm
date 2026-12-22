// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"

class AActor;
class UAbilitySystemComponent;
class UCataclysmAbilitySystemComponent;
struct FGameplayEffectContextHandle;
struct FGameplayEffectSpec;

/** Who is taking health from a player's character at this moment. See `FCataclysmHealthTakenBy`. */
enum class ECataclysmHealthTaker : uint8
{
	/** Nobody else: the character's own cost or debt, or nothing at all. */
	Nobody,
	/** The player's corrupted double. */
	TheDouble,
	/** Any other character or floor rule. */
	SomebodyElse
};

/**
 * Whether the damage a player's character is taking is its corrupted double's. Issue #2693: "If the double kills the
 * player, the character is consumed. The run ends" (`docs/Cataclysm_GDD_v2.md`, "What crossing it does").
 *
 * THE RULE, SO THAT NO EXCEPTION IS LEFT TO FIND BY TESTING. A death is the double's when the damage that took the last
 * of the health was the double's, however late it arrived:
 *
 * - its blows, its skills, an execute, and the blows of anything it commands;
 * - its damage over time, on the floor it stands on and on the next one, where the double itself is gone;
 * - its damage that the character's own rules spread over time: The Breaking Point's bleed
 *   (`UCataclysmDamageConversion`) and a worn row's delayed damage (`UCataclysmDelayedDamage`). When one step of the
 *   delayed damage takes some of the double's and some of another's together, the step is the double's.
 *
 * AND A CHARACTER'S OWN DEBT OR COST THAT FINISHES IT, WITHIN `OwnDebtSeconds` OF THE DOUBLE TAKING HEALTH FROM IT. The
 * Reckoning bleeds its owner out over at most those seconds once a blow leaves the health under the debt, so without
 * this nearly every death of that build at the double's hands would be the debt's and not the double's.
 *
 * AND A DEATH SENTENCE, which an item gives in place of a killing blow, is whoever's blow that was.
 *
 * WHY A STAMP ON THE EFFECT and not the effect's instigator alone: a floor change destroys the double while the bleeding
 * it left on the player goes on ticking, and an effect holds its instigator weakly.
 *
 * NOT ASKED HERE: whether the character is still marked. Killing the double clears the mark, and nothing a dead double
 * left behind loses the run; `ACataclysmDungeonGameMode::NoteThePlayerKilledByTheDouble` asks that.
 */
struct CATACLYSM_API FCataclysmDoublesDamage
{
	/** The name of the effect stamp that says a blow or a tick is the double's. A plain name and no gameplay tag. */
	static const TCHAR* DataName;

	/** How long after the double took health a character's own debt still counts as the double's: the debt's bleed-out. */
	static const float OwnDebtSeconds;

	/** Whether an actor is a corrupted double or answers to one, at any depth of its chain of command. */
	static bool IsTheDoubles(const AActor* Actor);

	/** Whether an effect was dealt by a corrupted double or by something that answers to one, by its context. */
	static bool IsTheDoubles(const FGameplayEffectContextHandle& Context);

	/** The same for an applied effect: its stamp, or its context while the double stands. */
	static bool IsTheDoubles(const FGameplayEffectSpec& Spec);

	/** Mark an effect as the double's, so its later ticks are known after the double is gone. */
	static void Stamp(FGameplayEffectSpec& Spec);

	/**
	 * Stamp a damage effect about to be applied to `Defender` when it is the double's. ONLY ON A PLAYER'S CHARACTER.
	 *
	 * @param bIsConvertedDamage the character's own bleed made from a blow it is taking now: the double's when the blow is
	 */
	static void StampIfTheDoubles(FGameplayEffectSpec& Spec, const UAbilitySystemComponent* Defender,
								  bool bIsConvertedDamage);

	/** Whether the health being taken from this character now, which has just reached nought, is the double's. */
	static bool IsKilling(const UCataclysmAbilitySystemComponent& Dying);
};

/**
 * Says, for as long as it lives, who is taking health from a character: put round each write that takes health, because a
 * player's death runs inside the write that empties its health. On leaving it puts back what was there, so a blow dealt
 * from inside another does not answer for the outer one, and it notes the time when the double's damage took health.
 *
 * DOES NOTHING FOR A CHARACTER THAT IS NOT A PLAYER'S, before asking anything of the blow.
 */
struct CATACLYSM_API FCataclysmHealthTakenBy
{
	/** A blow or a tick, by its effect. */
	FCataclysmHealthTakenBy(UAbilitySystemComponent* Struck, const FGameplayEffectSpec& Spec);

	/**
	 * A direct loss in an actor's name. THE CHARACTER'S OWN NAME IS SOMEBODY ELSE'S: the floor rules that drain health
	 * (Forced March, Mortal Decay, Suffering Aura, Leech Spores) name the character because nobody dealt it. A debt or a
	 * cost is written straight to the health and opens none of these, so it stays `Nobody`.
	 */
	FCataclysmHealthTakenBy(UAbilitySystemComponent* Struck, const AActor* Instigator);

	/** A loss whose taker the caller knows. */
	FCataclysmHealthTakenBy(UAbilitySystemComponent* Struck, ECataclysmHealthTaker Taker);

	~FCataclysmHealthTakenBy();

	FCataclysmHealthTakenBy(const FCataclysmHealthTakenBy&) = delete;
	FCataclysmHealthTakenBy& operator=(const FCataclysmHealthTakenBy&) = delete;

private:
	void Begin(ECataclysmHealthTaker Taker);

	TWeakObjectPtr<UCataclysmAbilitySystemComponent> Of;
	ECataclysmHealthTaker Before = ECataclysmHealthTaker::Nobody;
	float HealthBefore = 0.0f;
};
