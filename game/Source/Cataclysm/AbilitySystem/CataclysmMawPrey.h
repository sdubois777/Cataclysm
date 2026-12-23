// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "CataclysmMawPrey.generated.h"

class UCataclysmAbilitySystemComponent;

/**
 * An enemy one of this character's skills has pulled: until when it is eaten without a hit, at any distance. EVERY MOMENT HERE IS A
 * DOUBLE, as the world's clock is.
 */
struct FCataclysmPulledPrey
{
	TWeakObjectPtr<AActor> Enemy;
	double UntilSeconds = 0.0;
};

/** A mouth in the ground: where it is, until when it eats, and until when it is drawn. */
struct FCataclysmGroundMouth
{
	FVector Centre = FVector::ZeroVector;
	double UntilSeconds = 0.0;
	double DrawnUntilSeconds = 0.0;
};

/** What this character has taken off one Boss, and how many pieces it has bitten off it. */
struct FCataclysmBossBites
{
	TWeakObjectPtr<const AActor> Boss;
	float Taken = 0.0f;
	int32 Bites = 0;
};

/** A harmful effect that eating removed, and until when this character cannot suffer it again. */
struct FCataclysmRefusedEffect
{
	FGameplayTag Effect;
	double UntilSeconds = 0.0;
};

/** What the rest of The Maw's keystones and choices remember. One on each ability system, empty for everyone else. */
struct FCataclysmMawPreyState
{
	TArray<FCataclysmPulledPrey> Pulled;
	TArray<FCataclysmGroundMouth> Mouths;
	TArray<FCataclysmBossBites> Bosses;
	TArray<FCataclysmRefusedEffect> Refused;

	/** Five Courses: enemies eaten since every skill was last made ready. */
	int32 EatenTowardReady = 0;

	/** Bite Off More: the bar has been full, and the next hit on large prey spends it. */
	bool bBiteReady = false;

	/** And another rule of the same attack has just spent the bar, so the bite has been paid for already. */
	bool bBitePaid = false;

	/** Lean: whether this character walks through enemies now because of it. */
	bool bWalksThrough = false;

	/** Whose hit was last turned aside, and when: what else that hit lays on this character does nothing either. */
	TWeakObjectPtr<const AActor> TurnedHitOf;
	double TurnedAtSeconds = -1.0;
};

/**
 * THE REST OF THE MAW'S KEYSTONES AND CHOICES: large prey, movement and defence (step 3 of the tree the project owner approved
 * on 2026-12-22). `UCataclysmEating` says what eating is, and `UCataclysmBelly` what becomes of it.
 *
 * EVERY STAT BELOW IS NOUGHT WITHOUT ITS NODE, and every function here does nothing then.
 */
UCLASS()
class CATACLYSM_API UCataclysmMawPrey : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	/**
	 * Long Tongue (`TheMaw_keystone`): for how many seconds an enemy a skill has pulled is eaten as soon as it is below the
	 * limit, at any distance and without a hit. "A single pull counts for 1 second"; a steady one begins again each frame.
	 */
	static const TCHAR* PulledIsEatenSecondsStat;

	/** Carrion: from how far away, in metres, an enemy that dies is eaten, whatever killed it. */
	static const TCHAR* EatsTheDeadStat;

	/** Five Courses: how many enemies eaten make every skill but the Ultimate ready. */
	static const TCHAR* EatenPerReadyStat;

	/** Iron Stomach: for how many seconds the harmful effect that eating removed cannot be suffered again. */
	static const TCHAR* RefusesTheRemovedSecondsStat;

	/** Bite Through: the per cent of a Boss's maximum health that must be taken for each piece bitten off it. */
	static const TCHAR* BossPercentPerBiteStat;

	/** Gnaw: the per cent of its maximum health a hit on large prey also takes; no more than the weapon damage. */
	static const TCHAR* GnawPercentStat;
	static constexpr float GnawMostWeaponPercent = 100.0f;
	static constexpr float GnawEverySeconds = 1.0f;

	/** Gnaw's and Bite Off More's distance: "within 3 metres". */
	static constexpr float LargePreyMetres = 3.0f;

	/** They Watched: for how many seconds the others are held when an Elite or stronger enemy is eaten; and how near. */
	static const TCHAR* HoldsTheOthersSecondsStat;
	static constexpr float HoldsTheOthersMetres = 8.0f;

	/** Jaws First: how near, in metres, everything is eaten where a Movement skill ends; and how much higher the limit is. */
	static const TCHAR* EatsWhereAMoveEndsStat;
	static constexpr float MoveEndLimitMore = 15.0f;

	/** Lean: a switch, asked under `belly_empty`. "Nothing can lower your Movement Speed" is a row of its own. */
	static const TCHAR* WalksThroughEnemiesStat;

	/** Eat the Hand: how near, in metres, an enemy below the limit is eaten for hitting this character. */
	static const TCHAR* EatsWhoHitsStat;

	/** Something in the Way: how many seconds apart a meal can stop a hit; and how large the hit must be. */
	static const TCHAR* MealStopsAHitEverySecondsStat;
	static constexpr float StoppedHitMostHealthPercent = 10.0f;

	/** Mouth in the Ground: how many seconds a mouth stays open where an area skill strikes; and how wide it eats. */
	static const TCHAR* MouthSecondsStat;
	static constexpr float MouthMetres = 2.0f;

	/** Bite Off More: per cent of weapon damage a Boss takes instead of being eaten. */
	static const TCHAR* FullBarBiteStat;

	/** Swallowed Pain: the per cent of each hit that is taken over `SwallowedSeconds` instead of at once. */
	static const TCHAR* SwallowedPercentStat;
	static constexpr float SwallowedSeconds = 4.0f;

	/** `Puller`'s skill has pulled `Enemy`: Long Tongue's second begins again. Not a push. */
	static void NotePulled(AActor* Puller, AActor* Enemy);

	/** Whether `Enemy` is one of those now. `UCataclysmEating::WouldEat` then asks for no distance. */
	static bool IsPulled(const UCataclysmAbilitySystemComponent* Eater, const AActor* Enemy);

	/** Whether this death is eaten by Carrion: a hostile creature that is no Boss, near enough. */
	static bool EatsTheDead(const UCataclysmAbilitySystemComponent* Eater, const AActor* Dead);

	/**
	 * `Damage` of this character's has reached the health of `Struck`: each share of a Boss's maximum health is a piece bitten
	 * off it, which counts as eating an Elite, twenty at the most for one Boss. Damage over time counts, because the sentence
	 * says "taken", and damage past a floor its fight holds its health at does not, because none of that is taken. BEFORE THE
	 * HEALTH IS WRITTEN. Answers how many pieces.
	 */
	static int32 NoteHealthTaken(UCataclysmAbilitySystemComponent* Eater, const AActor* Struck, float Damage);

	/**
	 * A hit of this character's lands on `Struck` and is about to take `ToHealth` from its health: Bite Off More and Gnaw. After
	 * `UCataclysmEating::AskToEat`.
	 */
	static void NoteHit(UCataclysmAbilitySystemComponent* Eater, AActor* Struck, float ToHealth,
						const FGameplayTagContainer* SkillTags);

	/** This character has eaten `Enemy`: They Watched, Iron Stomach, Swallowed Pain and Five Courses. */
	static void NoteEaten(UCataclysmAbilitySystemComponent* Eater, const AActor* Enemy);

	/** A Movement skill of this character's has ended here: Jaws First. Answers how many were eaten. */
	static int32 NoteMovementSkillEnded(UCataclysmAbilitySystemComponent* Eater);

	/** An area skill has struck at these places: open a mouth at each. */
	static void OpenMouths(AActor* Striker, const TArray<FVector>& Centres, const FGameplayTagContainer& SkillTags);

	/** One step of time: what is pulled, what stands in a mouth, and whether this character walks through enemies. */
	static void Step(UCataclysmAbilitySystemComponent* Eater);

	/**
	 * A hit is about to take `WouldTake` from this character. Whether it does nothing instead: Eat the Hand, which eats
	 * `Attacker`, and then Something in the Way, which destroys the newest meal. IT DOES WHAT IT ANSWERS, so ask it once and
	 * of nothing that some other rule has already stopped.
	 */
	static bool TurnsTheHitAside(UCataclysmAbilitySystemComponent* Struck, AActor* Attacker, float WouldTake,
								 float MaximumHealth);

	/**
	 * Whether a hit of `Attacker`'s on `Who` was turned aside AT THIS MOMENT. "The hit does nothing": the stun, the shove or the
	 * debuff an attack lays beside its damage is laid in the same moment, and each asks this. An ailment needs no such question,
	 * because a hit that dealt nothing carries none.
	 */
	static bool TurnedAHitOf(const AActor* Who, const AActor* Attacker);

	/** Whether Iron Stomach keeps this harmful effect off `Who` now. */
	static bool RefusesTheEffect(const AActor* Who, const FGameplayTag& Effect);

	/** How much of a hit that would take `ToHealth` is taken later. */
	static float ShareSwallowed(const UCataclysmAbilitySystemComponent* Struck, float ToHealth);

	/** The bar has become full: Bite Off More is ready until a hit uses it, as Berserking is. */
	static void NoteFervourFull(UCataclysmAbilitySystemComponent* Eater);

	/** Berserking has spent the bar for the attack being made now, so a bite in the same attack needs no Fervour of its own. */
	static void NoteFervourSpentByTheAttack(UCataclysmAbilitySystemComponent* Eater, float Spent);

	/** That attack is over. A bite its Fervour paid for and no hit took is gone with it. */
	static void NoteAttackEnded(UCataclysmAbilitySystemComponent* Eater);

	/** "Bite ready" beside the belly while it is, or nothing. */
	static FString DisplayLine(const UCataclysmAbilitySystemComponent* Holder);

	/** Forget everything, as a death does. */
	static void Clear(UCataclysmAbilitySystemComponent* Eater);
};
