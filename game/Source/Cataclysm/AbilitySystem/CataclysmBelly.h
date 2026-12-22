// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "CataclysmBelly.generated.h"

class UCataclysmAbilitySystemComponent;

/** One meal: how much longer it stays, and whether the enemy it was is Elite or stronger. */
struct FCataclysmMeal
{
	float SecondsLeft = 0.0f;
	bool bOfAnElite = false;
};

/** What The Maw's belly holds. One on each ability system, empty for every character without The Maw's starting node. */
struct FCataclysmBellyState
{
	/** The oldest first. */
	TArray<FCataclysmMeal> Meals;

	/** Meals digested that nothing has been paid for yet. See `UCataclysmBelly::NoteDigested`. */
	int32 DigestsWaiting = 0;

	/** While they are being worked off, so that only the outermost call does. */
	bool bDraining = false;

	/** When this character last digested a meal, in world seconds; negative means never. A DOUBLE, as the world's clock is. */
	double LastDigestedAtSeconds = -1.0;

	/** How many meals the last use of an Ultimate digested first: Everything at Once. */
	int32 DigestedByUltimate = 0;

	/** Jaws of the Abyss's and Ouroboros's seconds, counted toward the next whole one. */
	float SecondsTowardJaws = 0.0f;
	float SecondsTowardHungerDigest = 0.0f;

	/** Whether Drawn Breath's next frame is asked for already. */
	bool bDrawsNextFrame = false;
};

/**
 * THE BELLY: the second store of The Maw (the tree the project owner approved on 2026-12-22, step 2). "An enemy you eat stays
 * in your belly as a meal for 10 seconds, and there is room for 10 meals. When a meal's time is over, or when there is no
 * room for a new one, it is digested; the oldest goes first."
 *
 * EACH MEAL HAS ITS OWN TIME, counted down in the steps of `ACataclysmCharacterBase::RegenerationStep`, a quarter of a second.
 * Counted down and not compared with the clock, because Slow Stomach stops it.
 *
 * DIGESTING raises the event `meal_digested` once for each meal, after whatever is being acted on now, so no meal is passed
 * over and a meal that Bile's own kill pushes out waits its turn. A MEAL SPAT OUT OR DESTROYED IS NOT DIGESTED.
 */
UCLASS()
class CATACLYSM_API UCataclysmBelly : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	/** "There is room for 10 meals." */
	static constexpr int32 MostMeals = 10;

	/** How long a meal stays, in seconds: the starting node's 10, Lying Heavy's halves and Fast Stomach's 7 fewer. */
	static const TCHAR* MealSecondsStat;

	/** How many meals the enemy eaten becomes: the starting node's 1, and Rich Meat's by its rarity. */
	static const TCHAR* MealsPerEnemyEatenStat;

	/** Slow Stomach (`TheMaw_keystone_b_kB`): how near an enemy must be, in metres, for the meals' time to run. */
	static const TCHAR* TimeRunsNearEnemiesMetresStat;

	/** Bile (`TheMaw_keystone_b_kA`): per cent of weapon damage each meal digested deals around the character. Not a hit. */
	static const TCHAR* DigestDamageStat;
	static constexpr float DigestDamageMetres = 4.0f;

	/** Fast Stomach (the choice at 50 points): "everything that happens when you digest a meal happens twice". A switch. */
	static const TCHAR* DigestsTwiceStat;

	/** Drawn Breath (25 points): how fast prey is drawn, in metres per second, 0.5 for each meal; and from how far. */
	static const TCHAR* DrawsPreyStat;
	static constexpr float DrawsPreyWithinMetres = 8.0f;

	/** Spit It Out (25 points): per cent of weapon damage the newest meal deals when a Heavy skill is used. */
	static const TCHAR* SpitDamageStat;
	static constexpr float SpitReachMetres = 10.0f;
	static constexpr float SpitSplashMetres = 2.0f;
	/** "Or 300% when the meal was an Elite or stronger": twice as much. */
	static constexpr float SpitEliteTimes = 2.0f;

	/** First Bite (25 points): from how far away, in metres, an enemy is eaten while the belly is empty. */
	static const TCHAR* EmptyBellyReachStat;

	/** Everything at Once (100 points): an Ultimate digests every meal first. A switch; its damage is a row. */
	static const TCHAR* UltimateDigestsStat;

	/** Jaws of the Abyss (200 points): how near, in metres, prey is eaten each second without a hit. */
	static const TCHAR* EatsWithoutAHitStat;

	/** All of It (200 points): per cent of weapon damage each of the ten meals deals when all are spat out at once. */
	static const TCHAR* SpitsAllDamageStat;
	static constexpr float SpitsAllReachMetres = 12.0f;
	static constexpr int32 SpitsAllMostOnOneEnemy = 3;

	/** How many meals are in the belly now. */
	static int32 MealsHeld(const UCataclysmAbilitySystemComponent* Eater);

	/** `Enemy` has been eaten: its meals go in, and the oldest that find no room any more are digested. */
	static void TakeIn(UCataclysmAbilitySystemComponent* Eater, const AActor* Enemy);

	/** One step of time: count every meal down and digest those whose time is over. Answers how many were. */
	static int32 Step(UCataclysmAbilitySystemComponent* Eater, float SecondsInStep);

	/** Digest up to `Count` meals now, the oldest first. Answers how many. */
	static int32 DigestOldest(UCataclysmAbilitySystemComponent* Eater, int32 Count);

	/** Take the newest meal out without digesting it. False when the belly is empty. */
	static bool TakeNewest(UCataclysmAbilitySystemComponent* Eater, FCataclysmMeal& OutMeal);

	/**
	 * `Meals` have been digested: note the time and pay for each, at once or, inside another event, right after it. A meal
	 * need not have been in the belly.
	 */
	static void NoteDigested(UCataclysmAbilitySystemComponent* Eater, int32 Meals);

	/** A skill is being used, before it does anything: Everything at Once, and Spit It Out. */
	static void NoteSkillUse(UCataclysmAbilitySystemComponent* Eater, const FGameplayTagContainer* SkillTags);

	/** What a character does by itself with its belly and its limit, each step: All of It, Jaws of the Abyss, Drawn Breath. */
	static void ActStep(UCataclysmAbilitySystemComponent* Eater, float SecondsInStep);

	/** Jaws of the Abyss: eat everything below the limit within its reach. Answers how many. */
	static int32 EatAroundWithoutAHit(UCataclysmAbilitySystemComponent* Eater);

	/** All of It: with a full belly and an enemy in reach, spit every meal out. Answers how many hits landed. */
	static int32 SpitAll(UCataclysmAbilitySystemComponent* Eater);

	/** Drawn Breath: draw what is below the limit nearer, for this many seconds of movement. Answers how many moved. */
	static int32 DrawPrey(UCataclysmAbilitySystemComponent* Eater, float Seconds);

	/** Draw on the next frame, and on each after it for as long as there is a meal and a speed. */
	static void DrawOnNextFrame(UCataclysmAbilitySystemComponent* Eater);

	/** Ouroboros's seconds of hunger: every whole one counts as a meal digested. */
	static void NoteHungerTookHealth(UCataclysmAbilitySystemComponent* Eater, float Seconds);

	/** Bile's damage for one meal, to every enemy within `DigestDamageMetres`. Nothing without that keystone. */
	static void DealDigestDamage(const UCataclysmAbilitySystemComponent* Eater);

	/** Seconds since this character last digested a meal, or -1 for never. */
	static float SecondsSinceDigested(const UCataclysmAbilitySystemComponent* Eater);

	/** "Belly: 4 of 10", and the seconds until the next is digested. Empty for a character that puts nothing in it. */
	static FString DisplayLine(const UCataclysmAbilitySystemComponent* Holder);
};
