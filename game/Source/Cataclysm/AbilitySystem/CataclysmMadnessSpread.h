// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "CataclysmMadnessSpread.generated.h"

class ACataclysmEnemyCharacter;
class UCataclysmAbilitySystemComponent;
struct FCataclysmHitNotice;

/** What a character's madness that spreads or comes without a roll remembers. Kept on the character's own ability system. */
struct FCataclysmMadnessSpreadState
{
	/** One hit of this frame, until the next frame looks at all of them together. */
	struct FHit
	{
		TWeakObjectPtr<AActor> Struck;

		/** Which use of a skill dealt it, or nought: then those the same actor dealt in this frame belong together. */
		int32 Use = 0;
		TWeakObjectPtr<const AActor> DealtBy;

		/** What it sent before the struck one's defences, a critical strike's multiplier included. */
		float Sent = 0.0f;
		FName SkillRow;

		/** The character had never hit this enemy before. A tick or an aura's pulse is no hit. */
		bool bFirst = false;

		/** It could go mad, or gain a stack, as the hit landed. */
		bool bCould = false;

		/** It was mad, or frightened, as the hit landed. */
		bool bWasMad = false;
		bool bWasFrightened = false;
		bool bCritical = false;
	};
	TArray<FHit> Hits;
	bool bSettleIsDue = false;

	/** When Steady Voice, The Voices and Look Too Long act again. */
	float SteadyAgainAtSeconds = -1.0f;
	float VoicesAgainAtSeconds = -1.0f;
	float LookAgainAtSeconds = -1.0f;

	/** The two of Folie à Deux, and until when. */
	TWeakObjectPtr<AActor> PairOne;
	TWeakObjectPtr<AActor> PairOther;
	float PairEndsAtSeconds = -1.0f;
};

/**
 * MADNESS THAT SPREADS, AND MADNESS THAT NEEDS NO ROLL: the Avatar of Madness, step 3 (the tree the owner approved on
 * 2026-12-22). What a madness is, who caused it and what it pays stay `UCataclysmMadness`'s.
 *
 * "THE STRONGEST" is the highest rarity, then the most health now, then the nearest, as everywhere in the game. With Broken Mind
 * or Laughing Last a Boss is chosen before it, when it can gain a stack.
 */
UCLASS()
class CATACLYSM_API UCataclysmMadnessSpread : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	/** Delirium: at full Fervour a madness also reaches so many of the nearest enemies within `DeliriumWithinMetres`. */
	static const TCHAR* DeliriumStat;
	static constexpr float DeliriumWithinMetres = 4.0f;

	/** Contagious: when a mad enemy dies, the nearest within so many metres that can be maddened goes mad. */
	static const TCHAR* ContagiousMetresStat;

	/** Shared Nightmare: what a hit on a mad enemy deals to every other one within `NightmareWithinMetres` of it, in percent. */
	static const TCHAR* NightmarePercentStat;
	static constexpr float NightmareWithinMetres = 8.0f;
	static constexpr float NightmareEverySeconds = 1.0f;

	/** The Voices: every so many seconds the strongest enemy within `VoicesWithinMetres` goes mad. */
	static const TCHAR* VoicesSecondsStat;
	static constexpr float VoicesWithinMetres = 10.0f;

	/** Look Too Long: an enemy that hits the character goes mad, at most one every so many seconds. */
	static const TCHAR* LookSecondsStat;

	/** First Glance: above nought while the strongest of the enemies hit for the first time goes mad. */
	static const TCHAR* FirstGlanceStat;

	/** Steady Voice: every so many seconds a hit maddens the strongest it strikes, and no hit maddens by chance. */
	static const TCHAR* SteadySecondsStat;

	/** Folie à Deux: the nearest enemy within so many metres goes mad with the one maddened, for `PairSeconds`. */
	static const TCHAR* PairWithinMetresStat;
	static constexpr float PairSeconds = 10.0f;

	/** Nobody Spared: after `PassesOnAfterSeconds` a madness passes to every enemy within so many metres. */
	static const TCHAR* PassesOnMetresStat;
	static constexpr float PassesOnAfterSeconds = 1.0f;

	/** Laughing Last: so many stacks are enough, and enemies inside the 5 seconds gain them as a Boss does. */
	static const TCHAR* StacksForAllStat;

	static const TArray<const TCHAR*>& Stats();

	/** Whether this character's hits madden by chance. Not with Steady Voice. */
	static bool HitsMaddenByChance(const UCataclysmAbilitySystemComponent* Author);

	/** How many stacks make an enemy strike itself, or nought when a madness it refuses gives it none. */
	static int32 StacksNeeded(const UCataclysmAbilitySystemComponent* Author, const ACataclysmEnemyCharacter* Enemy);

	/** `Author` has just maddened `Enemy`. `bAtFullFervour` as it was before that paid. */
	static void NoteMaddened(UCataclysmAbilitySystemComponent* Author, AActor* Enemy, bool bAtFullFervour);

	/** `Hitter`'s hit has landed. Told of what raises `hit_dealt`, before the damage is written. */
	static void NoteHit(UCataclysmAbilitySystemComponent* Hitter, const FCataclysmHitNotice& Notice);

	/** An enemy's hit has landed on this character. */
	static void NoteHitTaken(UCataclysmAbilitySystemComponent* Struck, AActor* Striker);

	/** This enemy has just died. */
	static void NoteDeath(AActor* Enemy);

	/** A step of the character's regeneration, which is The Voices' clock. */
	static void Step(AActor* Character);

	/** The other of the two of Folie à Deux, which this one attacks and nobody else, or null. */
	static AActor* OpponentOf(const AActor* Enemy);

private:
	static float StatOf(const UCataclysmAbilitySystemComponent* Author, const TCHAR* Stat, const AActor* Enemy = nullptr);
	static bool CanGainAStack(const UCataclysmAbilitySystemComponent* Author, const AActor* Enemy);
	static bool Could(const UCataclysmAbilitySystemComponent* Author, const AActor* Enemy);
	static bool Madden(UCataclysmAbilitySystemComponent* Author, AActor* Enemy, FName SkillRow, float Seconds = 0.0f);
	static AActor* Strongest(const UCataclysmAbilitySystemComponent* Author, const TArray<AActor*>& Among);
	static AActor* NearestThatCan(const UCataclysmAbilitySystemComponent* Author, const AActor* Of, float Metres);
	static void SettleNextFrame(UCataclysmAbilitySystemComponent* Hitter);
	static void Settle(UCataclysmAbilitySystemComponent* Hitter);

	/** The enemy that a certain hit maddens instead of those it killed: the strongest of them that has one near decides. */
	static AActor* NearestToTheKilled(const UCataclysmAbilitySystemComponent* Hitter, TArray<AActor*> Killed);
	static void ShareTheNightmare(UCataclysmAbilitySystemComponent* Hitter, const FCataclysmMadnessSpreadState::FHit& Hit,
								  float Percent);
	static void Pair(UCataclysmAbilitySystemComponent* Author, AActor* Enemy);
	static void PassOnLater(UCataclysmAbilitySystemComponent* Author, AActor* Enemy);
};
