// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "CataclysmEating.generated.h"

class UCataclysmAbilitySystemComponent;

/** What a hit asked of the enemy it struck: to be eaten by `By` if the hit leaves it below `BelowPercent` of its health. */
struct FCataclysmEatAsked
{
	TWeakObjectPtr<AActor> By;
	float BelowPercent = 0.0f;

	bool IsAsked() const { return By.IsValid() && BelowPercent > 0.0f; }
};

/** An enemy eaten that the event `enemy_eaten` has not been raised for yet, and the skill whose hit ate it. */
struct FCataclysmEatenWaiting
{
	TWeakObjectPtr<const AActor> Enemy;

	/** That skill's tags, for Eager Hands' "your other skills"; none for a hit that names no skill. */
	TOptional<FGameplayTagContainer> SkillTags;

	/** Where First Bite moves the character to: where the enemy stood. */
	TOptional<FVector> MoveTo;

	/** The rung it counts as, when that is not its own: a piece of a Boss counts as an Elite. */
	int32 CountsAsRung = -1;
};

/** What The Maw's rules remember. One on each ability system: the first half on whoever eats, the second on the enemy. */
struct FCataclysmEatingState
{
	/** When this character last ate an enemy, and an Elite or stronger one, in world seconds; negative means never. DOUBLES, AS THE
	 * WORLD'S CLOCK IS: kept as a float, the moment of eating itself reads as a little before or after it. */
	double LastEatenAtSeconds = -1.0;
	double LastEliteEatenAtSeconds = -1.0;

	/** In the order eaten. */
	TArray<FCataclysmEatenWaiting> Waiting;

	/** While they are being worked off, so that only the outermost call does. */
	bool bDraining = false;

	/** What the hit now being resolved asked of this character. See `UCataclysmEating::AskToEat`. */
	FCataclysmEatAsked Asked;

	/** While what eating `CountsAs` gives is worked out, the rung every row reads for it instead of its own; -1 for its own. */
	TWeakObjectPtr<const AActor> CountsAs;
	int32 CountsAsRung = -1;

	/** Who eats this character if it dies now. Set only while a hit's damage, or an execution after it, is written. */
	TWeakObjectPtr<AActor> EatenByIfItDies;
};

/**
 * EATING: the rule of The Maw's starting node (`TheMaw_basic_spine_000`; the project owner approved the tree on 2026-12-22).
 *
 * "You eat an enemy within 3 metres when your hit kills it or leaves it below your eating limit, which is 15% of its health
 * and never rises above 50%. A Boss cannot be eaten, and neither can an enemy that takes no damage at that moment."
 *
 * WHICH HITS: those that raise `hit_dealt`, because `ACataclysmPlayerCharacter::OnSomethingWasHit` asks there. So not damage
 * over time, nor damage that says it is not a hit, nor a minion's blow unless Conduit credits it to the character. Nor a blow
 * returned for a blow taken, unless Reciprocity makes it strike as the character's own hits do.
 *
 * HOW: the hit leaves a request on the enemy, as an execute and a cull do, and `UCataclysmVitalAttributeSet` acts on it once
 * the hit's damage is written. An enemy the hit killed outright is eaten as it dies. So is one that another effect of the hit
 * kills below its own share of health, since `KillIfLeftBelow` is the one way all of them kill.
 *
 * THE DISTANCE is `UCataclysmTargeting::MetresBetween`, from the character and not from the minion or the shot that struck.
 *
 * A CHARACTER WITHOUT THE STARTING NODE HAS A LIMIT OF NOUGHT AND NEVER EATS. Every stat below is nought without it.
 */
UCLASS()
class CATACLYSM_API UCataclysmEating : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	/** The eating limit, in per cent of the enemy's health: the starting node's 15 and everything added to it. */
	static const TCHAR* LimitPercentStat;

	/** "It never goes above 50%." The owner's answer of 2026-12-22. */
	static constexpr float MostLimitPercent = 50.0f;

	/** From how far away, in metres: the starting node's 3 and Stretched Neck's tenths. */
	static const TCHAR* ReachMetresStat;

	/** The rung from which an enemy is "Elite or stronger" (`game/Data/EnemyRarities.csv`). */
	static constexpr int32 EliteRung = 1;

	/**
	 * From how far away this character eats now, in metres, or nought when it does not eat. First Bite's 12 metres while the
	 * belly is empty, when that is further.
	 */
	static float ReachMetres(const UCataclysmAbilitySystemComponent* Eater);

	/**
	 * This character's eating limit against `Enemy` now, in per cent of its health, never above `MostLimitPercent`. The Void
	 * Fist's Appetite adds its own share while it runs: "Adds its 10% to the limit". NOUGHT WHEN THE CHARACTER HAS NO LIMIT OF
	 * ITS OWN, so Appetite alone lets nobody eat.
	 */
	static float LimitPercent(const UCataclysmAbilitySystemComponent* Eater, const AActor* Enemy);

	/** Whether this is an enemy that can be eaten at all: a creature, not a Boss, and not one that takes no damage now. */
	static bool CanBeEaten(const AActor* Enemy);

	/** Whether this character would eat `Enemy` where the two stand now, if it died of the character's hit. */
	static bool WouldEat(const UCataclysmAbilitySystemComponent* Eater, const AActor* Enemy);

	/** A hit of this character's landed on `Enemy`: leave the request on it, if it is near enough. */
	static void AskToEat(const UCataclysmAbilitySystemComponent* Eater, AActor* Enemy);

	/** Take the request off `Enemy`, leaving none. */
	static FCataclysmEatAsked TakeAsked(UCataclysmAbilitySystemComponent* Enemy);

	/**
	 * Eat `Enemy` if the hit left it alive and strictly below the share asked. Marked as an execute while it kills, so Reaper's
	 * Edge pays double for it, and not for an enemy the hit killed by itself. Answers whether it died.
	 */
	static bool EatIfLeftBelow(UCataclysmAbilitySystemComponent* Enemy, const FCataclysmEatAsked& Asked);

	/**
	 * Eat `Enemy` without a hit, if it can be eaten and is strictly below this character's limit, `LimitMore` added and still
	 * never above `MostLimitPercent`. How near it must be is the caller's to say. Answers whether it died.
	 */
	static bool EatOutright(UCataclysmAbilitySystemComponent* Eater, AActor* Enemy, float LimitMore = 0.0f);

	/** Whether `Enemy`, dying now of `Killer`'s doing, is eaten. Read where the death notice is built. */
	static bool IsBeingEatenBy(const UCataclysmAbilitySystemComponent* Enemy, const AActor* Killer);

	/**
	 * This character has eaten `Enemy`: the two clocks, the Fervour and the event. The event comes at once unless the
	 * character is acting on another, and then after that one, so no enemy eaten is passed over. `SkillTags` are those of the
	 * skill whose hit ate it, as the death notice names them, or null.
	 */
	static void NoteEaten(UCataclysmAbilitySystemComponent* Eater, const AActor* Enemy,
						  const FGameplayTagContainer* SkillTags = nullptr);

	/**
	 * A piece of `Enemy` has been bitten off, and that counts as eating an enemy of the rung `Rung`: everything `NoteEaten` does,
	 * worked out for that rung. First Bite moves nobody for it, because nothing was eaten from afar.
	 */
	static void NoteEatenAs(UCataclysmAbilitySystemComponent* Eater, const AActor* Enemy, int32 Rung);

	/** The rung `Enemy` counts as for this character now: its own, but inside `NoteEatenAs`. */
	static int32 RungCounted(const UCataclysmAbilitySystemComponent* Eater, const AActor* Enemy, int32 Own);

	/** First Bite: move the character to `Where`, or as near as it fits. */
	static void MoveToWhatWasEaten(UCataclysmAbilitySystemComponent* Eater, const FVector& Where);

	/** Seconds since this character last ate, and since it last ate an Elite or stronger enemy, or -1 for never. */
	static float SecondsSinceEaten(const UCataclysmAbilitySystemComponent* Eater);
	static float SecondsSinceEliteEaten(const UCataclysmAbilitySystemComponent* Eater);
};

/** While one stands, `Enemy` is eaten by `By` if it dies. Put back as it was afterwards, for a hit inside another. */
struct FCataclysmEatenIfItDies
{
	FCataclysmEatenIfItDies(UCataclysmAbilitySystemComponent* InEnemy, AActor* By);
	~FCataclysmEatenIfItDies();

	FCataclysmEatenIfItDies(const FCataclysmEatenIfItDies&) = delete;
	FCataclysmEatenIfItDies& operator=(const FCataclysmEatenIfItDies&) = delete;

private:
	TWeakObjectPtr<UCataclysmAbilitySystemComponent> Enemy;
	TWeakObjectPtr<AActor> Before;
};
