// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "CataclysmEnemyMoves.generated.h"

class ACataclysmGroundZone;
class UCataclysmAbilitySystemComponent;
struct FGameplayTagContainer;

/** What a pull asks for besides its place and its distance. */
struct FCataclysmPullRules
{
	/**
	 * "Earlier pulls and pushes do not shorten this pull, and it does not shorten later ones": it neither takes nor adds to
	 * the target's share (`TakeNextDisplacementShare`). The pulls the Singularity's nodes make themselves. Walls, other
	 * bodies and crowd control resistance still shorten it.
	 */
	bool bOutsideTheHalving = false;

	/** The pull is one a skill makes before it strikes, which Inversion does not turn round. */
	bool bStaysAPull = false;

	/** A drag of an enemy along with its user (`Drag`), which is no pull toward a place: nothing turns or redirects it. */
	bool bCarriedAlong = false;

	/** The same pull catches other enemies too, so Heaviest Body leaves the strongest where it stands. */
	bool bCatchesOthers = false;

	/**
	 * Whose body stands at the point pulled to, if anybody's: a pull that ends against that body has gone its full
	 * distance. Left empty, the puller's own when it stands there.
	 */
	const AActor* EndsAgainst = nullptr;
};

/** One pull or push of one enemy, as it ended. A step of a steady pull is one too. */
struct FCataclysmEnemyMove
{
	TWeakObjectPtr<AActor> Enemy;

	/** How far it would have gone if nothing had shortened it, and how far it went, along the floor. */
	float FullCm = 0.0f;
	float WentCm = 0.0f;

	/** A push, and not a pull. */
	bool bPush = false;

	/** A step of a steady pull or push, which never falls short and pays half. */
	bool bSteady = false;

	/** The strongest enemy that a pull goes toward (Heaviest Body), which "counts as pulled but stays where it is". */
	bool bStoodAsTheHeaviest = false;

	/** It stopped against a wall or against another enemy of the mover's. */
	bool bAgainstAWallOrAnEnemy = false;
};

/** The damage that an enemy takes at most once a second from one character's moves. */
enum class ECataclysmMoveDamage : uint8
{
	/** Crushed Together: for each enemy near where it stopped. */
	Crushed,
	/** Spent Distance: for each metre it fell short. */
	FellShort,
	/** Inversion: for being pushed into a wall or into another enemy. */
	PushedInto,
	Count
};

/** What the Singularity's tree remembers between two moves of its holder. One on each ability system. */
struct FCataclysmEnemyMoveState
{
	/** One second of one kind of damage to one enemy: when it began and how much of the whole has been paid in it. */
	struct FSecond
	{
		float BeganAtSeconds = -1.0f;
		float Paid = 0.0f;
	};
	struct FSeconds
	{
		FSecond Of[static_cast<int32>(ECataclysmMoveDamage::Count)];
	};
	TMap<TWeakObjectPtr<const AActor>, FSeconds> PaidSeconds;

	/** The moves of this frame, settled together on the next. */
	TArray<FCataclysmEnemyMove> Waiting;

	/** Where this character's kills of this frame fell. */
	TArray<FVector> Fallen;

	/** The strongest enemies pulls have been turned toward, one for each centre pulled to in the last second. */
	struct FHeaviest
	{
		FVector Centre = FVector::ZeroVector;
		TWeakObjectPtr<AActor> Enemy;
		float AtSeconds = -1.0f;
	};
	TArray<FHeaviest> Heaviest;

	/** The enemy that Mutual Attraction pulls toward: of those hit in this frame the one nearest the strike's centre. */
	TWeakObjectPtr<AActor> Attractor;
	FVector AttractorAt = FVector::ZeroVector;
	float AttractorFromCentreCm = -1.0f;

	/** The enemies this frame's basic attack has hit and is to pull, and since when each has not to be pulled again. */
	TArray<TWeakObjectPtr<AActor>> StruckToPull;
	TMap<TWeakObjectPtr<const AActor>, float> PulledAtSeconds;

	float AttractsAgainAtSeconds = -1.0f;
	float FallingShortPaysAgainAtSeconds = -1.0f;

	/** The ground that draws enemies to this character while it stands still: Fixed Star (`UCataclysmAreaStrikes`). */
	TWeakObjectPtr<ACataclysmGroundZone> StandingPull;

	bool bSettleIsDue = false;
	bool bSettling = false;
};

/**
 * WHAT A MOVE OF AN ENEMY DOES: the Singularity's tree, stage 2 (the tree the owner approved on 2026-12-21). A move is a
 * pull, a push or a knockdown; `UCataclysmSkillEffects` makes them and tells this class.
 *
 * EVERYTHING HERE HAPPENS ON THE NEXT FRAME, once. Skills move their targets one after another, and "once all the enemies
 * of that pull or push have stopped" is only then. It also keeps damage that can kill out of the loops that are still going
 * through those targets. The pulls that nodes make go first and their own moves are settled with the others.
 *
 * NONE OF ITS DAMAGE IS A HIT (`FCataclysmHitDelivery::NotAHit`), and an enemy killed by it is the mover's kill.
 */
UCLASS()
class CATACLYSM_API UCataclysmEnemyMoves : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	/** Pulled Short (`Singularity_basic_c_a0`): Fervour when a pull or push falls short, at most once a second. */
	static const TCHAR* FervourOnFallingShortStat;

	/** Spent Distance (`Singularity_keystone_c_kA`): per cent of weapon damage for each metre a pull or push fell short. */
	static const TCHAR* DamagePerMetreShortStat;

	/** Crushed Together (`Singularity_keystone_a_kA`): per cent of weapon damage for each enemy near where it stopped. */
	static const TCHAR* DamagePerNeighbourStat;
	static constexpr int32 MostNeighboursCounted = 10;

	/** Heavy Landing (`Singularity_keystone_c_kC`): the seconds of its knockdown, and the figures its sentence states. */
	static const TCHAR* LandingKnockdownSecondsStat;
	static constexpr float HeavyLandingMetres = 3.0f;
	static constexpr float HeavyLandingOnABossPercent = 10.0f;
	static constexpr float HeavyLandingOnABossSeconds = 3.0f;

	/** Mutual Attraction (`Singularity_keystone_spine_001`): how far, in metres, a hit pulls those near the enemy hit. */
	static const TCHAR* HitPullsNeighboursMetresStat;
	static constexpr float AttractionReachMetres = 4.0f;
	static constexpr float AttractionEverySeconds = 2.0f;

	/**
	 * The starting node, Fervour (`Singularity_basic_spine_000`): how far, in metres, a hit pulls the enemy it struck toward
	 * the hitter. Asked with the hit's own tags, and its row is for the basic attack alone. The owner, 2026-12-22: "Yes, pull".
	 */
	static const TCHAR* HitPullsTheStruckMetresStat;
	static constexpr float PullsTheStruckEverySeconds = 2.0f;

	/** Infall (`Singularity_keystone_b_kB`): how near, in metres, an enemy must be to a kill to be pulled to its place. */
	static const TCHAR* KillPullsWithinMetresStat;

	/** Long Horizon (`Singularity_keystone_spine_002`): how much slower, in per cent, a moved enemy walks. */
	static const TCHAR* MovedEnemiesSlowedPercentStat;
	static constexpr float LongHorizonSeconds = 3.0f;

	/** Dense Matter (`Singularity_keystone_d_kA`): above nought while its holder cannot be pulled, pushed or knocked down. */
	static const TCHAR* CannotBeMovedStat;

	/** Inversion (`Singularity_capstone_100`, the first choice): a switch, and per cent of weapon damage. */
	static const TCHAR* PullsPushAwayStat;
	static const TCHAR* DamageOnPushedIntoStat;
	static constexpr float PushedIntoStunSeconds = 1.0f;

	/** Whether this character's pulls push away instead. Asked by the two places that make every pull. */
	static bool TurnsPullsRound(const AActor* Puller);

	/** Heaviest Body (`Singularity_capstone_25`, the second choice): above nought for its holder. */
	static const TCHAR* PullsGoToTheStrongestStat;
	static constexpr float HeaviestWithinMetres = 6.0f;

	/**
	 * The enemy that a pull of `Puller`'s toward `Centre` goes to instead, or null: "the strongest enemy within 6 metres of
	 * their centre", by the rule of every other "strongest enemy" in the game (`UCataclysmDebuffs::EnemiesStrongestFirstAt`).
	 *
	 * ONE PULL HAS ONE. The enemies of a pull are moved one after another and blows land between them, so what was answered
	 * for a centre stands for the rest of that frame. A STEADY PULL KEEPS ITS OWN while that enemy lives, is near enough and
	 * is of the highest rank there, or two alike would take turns as the centre with each blow.
	 */
	static AActor* HeaviestNear(AActor* Puller, const FVector& Centre);

	/** What a steady pull or push pays of one second's damage. */
	static constexpr float SteadyShare = 0.5f;

	/** One pull or push of `Mover`'s has ended, or one step of a steady one. */
	static void NoteMove(UCataclysmAbilitySystemComponent* Mover, const FCataclysmEnemyMove& Move);

	/** Every move, knockdowns included, however often: Long Horizon. */
	static void SlowAMovedEnemy(const UCataclysmAbilitySystemComponent* Mover, AActor* Enemy);

	/** `Hitter`'s hit with these tags has landed on `Struck`: the basic attack's pull, and Mutual Attraction. */
	static void NoteHit(UCataclysmAbilitySystemComponent* Hitter, AActor* Struck, const FGameplayTagContainer& HitTags);

	/** A kill of `Killer`'s fell at `Where`: Infall. */
	static void NoteKill(UCataclysmAbilitySystemComponent* Killer, const FVector& Where);

	/**
	 * How much of the whole one second's damage of this kind `Wanted` still has to pay on this enemy, and count it as paid.
	 * "At most once a second. A steady pull deals half as much, and another pull or push in the same second adds the other
	 * half." The second begins with the first of them that pays.
	 */
	static float ClaimShare(UCataclysmAbilitySystemComponent* Mover, const AActor* Enemy, ECataclysmMoveDamage Kind,
							float Wanted);

private:
	static float StatOf(const UCataclysmAbilitySystemComponent* System, const TCHAR* Stat);
	static void SettleNextFrame(UCataclysmAbilitySystemComponent* Mover);
	static void Settle(UCataclysmAbilitySystemComponent* Mover);
	static void SettleOne(UCataclysmAbilitySystemComponent* Mover, AActor* MoverActor, const FCataclysmEnemyMove& Move);
	static void PullTheStruck(UCataclysmAbilitySystemComponent* Mover, AActor* MoverActor);
	static void PullAllNear(AActor* Puller, const FVector& Where, float WithinMetres, float DistanceCm,
							const AActor* EndsAgainst);
};
