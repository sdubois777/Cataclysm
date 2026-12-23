// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "CataclysmMadnessFear.generated.h"

class UAbilitySystemComponent;
class UCataclysmAbilitySystemComponent;
struct FCataclysmMadnessSpreadState;

/** What a character's fear, and Falling Further In, remember. Kept on the character's own ability system. */
struct FCataclysmMadnessFearState
{
	/** One enemy this character frightened, until its fear is over. */
	struct FFrightened
	{
		TWeakObjectPtr<AActor> Enemy;

		/** When Run hurts it next. */
		float HurtsAgainAtSeconds = -1.0f;
	};
	TArray<FFrightened> Frightened;

	/** Falling Further In: when the fall began, or below nought while there is none, and what it has taken. */
	float FallBeganAtSeconds = -1.0f;
	float FallHasTaken = 0.0f;
};

/**
 * FEAR THAT AN AVATAR OF MADNESS CAUSES, AND THE TWO CHOICES THAT CHANGE HOW MADNESS SHOWS: step 4 of the tree the owner approved
 * on 2026-12-22. Paranoia, Terror, Fight, Not Flight, Slip Away, Falling Further In, Run and One of Them. What a fear is stays
 * `UCataclysmFear`'s, and what a madness is `UCataclysmMadness`'s.
 *
 * NO GEAR LENGTHENS A FEAR THAT TAKES ITS SECONDS FROM ANOTHER ONE OR FROM A MADNESS: "for the time its own fear has left" and
 * "for as long" each name the seconds.
 */
UCLASS()
class CATACLYSM_API UCataclysmMadnessFear : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	/** Paranoia: a frightened enemy frightens every other one within so many metres, for the time its own fear has left. */
	static const TCHAR* ParanoiaMetresStat;

	/** Terror: a critical strike on a mad enemy frightens every other one within `TerrorWithinMetres` for so many seconds. */
	static const TCHAR* TerrorSecondsStat;
	static constexpr float TerrorWithinMetres = 3.0f;

	/** Fight, Not Flight: above nought while a hit turns a fear into a madness for the time the fear had left. */
	static const TCHAR* FearBecomesMadnessStat;

	/** Slip Away: the Movement skill frightens every enemy within `SlipAwayWithinMetres` of the place left, for so many seconds. */
	static const TCHAR* SlipAwaySecondsStat;
	static constexpr float SlipAwayWithinMetres = 4.0f;

	/** Falling Further In: what a full bar loses in the first second. Each later second takes `FallGrowsBy` more. */
	static const TCHAR* FallPerSecondStat;
	static constexpr float FallGrowsBy = 5.0f;
	static constexpr float FallMaddensWithinMetres = 10.0f;

	/** How long the madness of the fall lasts on an enemy that has gone out of its reach. It is renewed while it is inside. */
	static constexpr float FallHoldsSeconds = 0.5f;

	/** Run: whoever would be maddened is frightened instead, and an enemy the character frightens takes so much a second. */
	static const TCHAR* RunWeaponPercentStat;

	/** Run's damage comes in the middle of each second of the fear, so a fear of 3 seconds is hurt 3 times. */
	static constexpr float RunHurtsFirstAfterSeconds = 0.5f;

	/** One of Them: an enemy not hit for so many seconds does not attack the character while a mad enemy is near. */
	static const TCHAR* UnnoticedSecondsStat;

	static const TArray<const TCHAR*>& Stats();

	/** Told where a fear of this character's, or of one of its minions', has started. */
	static void NoteFrightened(UCataclysmAbilitySystemComponent* Author, AActor* Enemy);

	/** Told where a use of the Movement skill has been paid for, before the character has moved. */
	static void NoteMovementSkill(UCataclysmAbilitySystemComponent* Author);

	/** Whether the character's hits must be remembered until the next frame for Terror or Fight, Not Flight. */
	static bool HearsHits(const UCataclysmAbilitySystemComponent* Hitter);

	/** The hits of one frame, on the next: first each fear that was hit becomes a madness, then Terror frightens. */
	static void AfterHits(UCataclysmAbilitySystemComponent* Hitter, const FCataclysmMadnessSpreadState& State);

	/** A step of the character's regeneration: Paranoia, Run's damage and the fall. */
	static void Step(AActor* Character);

	/** Whether a full bar falls for this character: Falling Further In. */
	static bool Falls(const UCataclysmAbilitySystemComponent* Author);

	/** Told of each gain of Fervour and asked each step: a bar that is full begins to fall, so a cost paid at once stops nothing. */
	static void FallsOnceFull(UCataclysmAbilitySystemComponent* Author);

	/** Whether the character's Fervour falls now. It gains none until it is empty. */
	static bool IsFalling(const UAbilitySystemComponent* System);

	/**
	 * Run: frighten this enemy where a madness was about to start on it.
	 *
	 * @param bOutFrightened  whether the fear took hold
	 * @return whether the madness is replaced. False without Run, and for everybody who is no enemy of the character's.
	 */
	static bool FrightensInstead(AActor* Instigator, AActor* Target, float Seconds, bool& bOutFrightened);

	/** One of Them: this enemy does not attack `Candidate` now. */
	static bool DoesNotNotice(const AActor* Enemy, const AActor* Candidate);

private:
	static bool FrightenForExactly(AActor* Self, AActor* Enemy, float Seconds, const FVector& From, bool bDrawsIn = false,
								   const AActor* DrawnTo = nullptr);
	static float FearLeftOn(const AActor* Enemy);
	static void FearSpreadsAndHurts(UCataclysmAbilitySystemComponent* Author);
	static void Fall(UCataclysmAbilitySystemComponent* Author);
	static float FallTakesIn(float PerSecond, float Seconds);
};
