// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Engine/TimerHandle.h"
#include "GameplayTagContainer.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "CataclysmNeighbourHits.generated.h"

class UCataclysmAbilitySystemComponent;
struct FCataclysmHitNotice;

/** What the Singularity's nodes about the enemies near a struck one remember between hits. One on each ability system. */
struct FCataclysmNeighbourHitState
{
	/** One hit of this frame, with what stood near the enemy as it landed. */
	struct FHit
	{
		TWeakObjectPtr<AActor> Struck;
		TArray<TWeakObjectPtr<AActor>> Near;

		/** Which use dealt it. Below nought for hits that belong to no use: see `UseOf`. */
		int32 Use = 0;

		/** What it sent, before the target's defences, and the multiplier in per cent it was a critical strike at, or nought. */
		float Sent = 0.0f;
		float CriticalPercent = 0.0f;

		bool bArea = false;
		bool bIsMelee = false;
		bool bIsRanged = false;
		bool bIsSpell = false;

		/** It only repeats an earlier hit, so One Body passes nothing of it on. */
		bool bRepeats = false;

		/** How many other enemies count as near for Quick in the Press, and nought without it. */
		int32 Crowd = 0;

		FGameplayTagContainer Tags;
		FName SkillRowToCredit;
	};
	TArray<FHit> Waiting;

	/** The enemies one use has struck, by itself or by One Body. The newest uses last. */
	struct FUse
	{
		int32 Number = 0;
		TSet<TWeakObjectPtr<const AActor>> Struck;
	};
	TArray<FUse> Uses;

	/** The numbers given in this frame to hits that belong to no use, by who dealt them. */
	TMap<TWeakObjectPtr<const AActor>, int32> OfNoUse;
	int32 LastOfNoUse = 0;

	/** The uses that have already taken their share off the other skills' cooldowns. */
	TArray<int32> UsesThatShortened;

	/** Slow Crush: what each crushed enemy's hit dealt, until when, and when the next second of it is due. */
	struct FCrush
	{
		float HitDamage = 0.0f;
		float EndsAtSeconds = 0.0f;
		float NextAtSeconds = 0.0f;
	};
	TMap<TWeakObjectPtr<AActor>, FCrush> Crushed;
	FTimerHandle CrushTimer;

	/** Pressed Too Close: when each enemy was last hit. */
	TMap<TWeakObjectPtr<const AActor>, float> HitAtSeconds;

	bool bSettleIsDue = false;
};

/**
 * WHAT THE ENEMIES NEAR A STRUCK ONE TAKE: the Singularity's tree, stage 3 (the tree the owner approved on 2026-12-21).
 *
 * WHAT A HIT DOES TO OTHERS HAPPENS ON THE NEXT FRAME, once. A blow strikes its own targets one after another, and One Body
 * strikes "none it struck itself", which is known only once it has struck them all. WHO STOOD NEAR is taken as the hit lands.
 *
 * "A HIT" IS WHAT RAISES `hit_dealt` for the player, the one place that calls `NoteHit`.
 */
UCLASS()
class CATACLYSM_API UCataclysmNeighbourHits : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	/** The most enemies a sentence of this page counts: "up to 10 enemies". */
	static constexpr int32 MostCounted = 10;

	/** One Body (`Singularity_capstone_200`, the third choice): above nought while a hit passes on. */
	static const TCHAR* HitsPassOnStat;

	/** Shared Burden (`Singularity_keystone_a_kB`): per cent of a hit's damage that those near the one enemy it struck take. */
	static const TCHAR* LoneHitSharedPercentStat;

	/** Slow Crush (`Singularity_capstone_100`, the third choice): per cent of the hit's damage a second for each neighbour. */
	static const TCHAR* CrushPercentPerNeighbourStat;
	static constexpr float CrushSeconds = 3.0f;
	static constexpr float CrushEverySeconds = 1.0f;

	/** Quick in the Press (`Singularity_capstone_50`, the third choice): per cent of the remaining cooldowns for each. */
	static const TCHAR* CooldownPercentPerNeighbourStat;

	/** Pressed Too Close (`Singularity_capstone_25`, the third choice): per cent chance for each neighbour of the attacker. */
	static const TCHAR* EnemyHitsStrayPercentStat;
	static constexpr float PressedSeconds = 3.0f;

	/** Common Fate (`Singularity_keystone_a_kC`): above nought while what holds one enemy holds those near it. */
	static const TCHAR* ControlsPassOnStat;

	/** `Hitter`'s hit has landed. With its tags, a follower's blow included. */
	static void NoteHit(UCataclysmAbilitySystemComponent* Hitter, const FCataclysmHitNotice& Notice,
						const FGameplayTagContainer& Tags);

	/**
	 * How many enemies an attack strikes, those One Body will pass it to included. `Counted` is what it strikes itself, and is
	 * the answer without One Body. For "hits that strike one enemy" (`enemies_hit_at_most`), priced before the hit lands.
	 */
	static int32 StruckTogether(const AActor* Attacker, const TArray<AActor*>& Targets, int32 Counted);

	/**
	 * Pressed Too Close: the enemy that `Attacker`'s hit on the holder strikes instead, or null. ROLLS, so it is asked once for
	 * each hit.
	 */
	static AActor* WhoIsStruckInstead(const UCataclysmAbilitySystemComponent* Holder, const AActor* Attacker);

	/**
	 * Common Fate: `Instigator` has just laid a control on `Target`; lay the same on every other enemy near it with `LayOn`.
	 * "This does not pass on again": nothing laid by `LayOn` comes back through here.
	 */
	static void PassTheControlOn(AActor* Instigator, const AActor* Target, TFunctionRef<void(AActor*)> LayOn);

private:
	static float StatOf(const UCataclysmAbilitySystemComponent* System, const TCHAR* Stat);
	static int32 UseOf(FCataclysmNeighbourHitState& State, const FCataclysmHitNotice& Notice);
	static TSet<TWeakObjectPtr<const AActor>>& StruckBy(FCataclysmNeighbourHitState& State, int32 Use);
	static void SettleNextFrame(UCataclysmAbilitySystemComponent* Hitter);
	static void Settle(UCataclysmAbilitySystemComponent* Hitter);
	static void ShortenCooldowns(UCataclysmAbilitySystemComponent* Hitter, const TArray<FCataclysmNeighbourHitState::FHit>& Hits);
	static void PassOn(UCataclysmAbilitySystemComponent* Hitter, AActor* Self, const FCataclysmNeighbourHitState::FHit& Hit);
	static void Share(UCataclysmAbilitySystemComponent* Hitter, AActor* Self,
					  const TArray<FCataclysmNeighbourHitState::FHit>& Hits, float Percent);
	static void Crush(UCataclysmAbilitySystemComponent* Hitter, AActor* Struck, float HitDamage);
	static void StepCrush(UCataclysmAbilitySystemComponent* Hitter);
	static void WaitForTheNextCrush(UCataclysmAbilitySystemComponent* Hitter);
};
