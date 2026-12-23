// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "CataclysmMadness.generated.h"

class ACataclysmCharacterBase;
class UCataclysmAbilitySystemComponent;
struct FCataclysmDamageResult;
struct FCataclysmIncomingHit;
struct FGameplayEffectSpec;

/**
 * What the Avatar of Madness' tree remembers. One on each ability system: the first part is used on the enemy that is mad or
 * frightened, the second on the character whose doing it is.
 */
struct FCataclysmMadnessState
{
	// ---- on an enemy

	/** Whose doing its madness is, and the skill whose hit caused it. Read only while it is mad. */
	TWeakObjectPtr<UCataclysmAbilitySystemComponent> MaddenedBy;
	FName SkillRow;

	/** Whose doing its fear is. Read only while it is frightened. */
	TWeakObjectPtr<UCataclysmAbilitySystemComponent> FrightenedBy;

	/**
	 * When each character last HIT it: a blow or a projectile of a skill or of the basic attack, as the tree's page says "hit". No
	 * tick, no pulse of an aura, and no blow returned for a blow taken unless Reciprocity makes it strike as a hit.
	 */
	struct FHitBy
	{
		float LastAtSeconds = -1.0f;

		/** That hit was that character's first on it, and First Glance has not asked yet. */
		bool bWasTheFirst = false;
	};
	TMap<TWeakObjectPtr<const UCataclysmAbilitySystemComponent>, FHitBy> HitBy;

	/** When its last madness or fear ended, and when a blow between enemies last hit it. Below nought is never. */
	float EndedAtSeconds = -1.0f;
	float StruckByAnEnemyAtSeconds = -1.0f;

	/** The stacks it holds, who gave them, the skill whose hit gave the last one, and when. */
	int32 Stacks = 0;
	TWeakObjectPtr<UCataclysmAbilitySystemComponent> StacksBy;
	FName StacksSkillRow;
	float LastStackAtSeconds = -1.0f;

	/** How many of its next attacks also strike it: one for every full count of stacks. */
	int32 AttacksThatStrikeItself = 0;

	/** What its own blows took from other enemies while it was mad: Sweet Relief takes a share of it when the madness ends. */
	float DealtToOthers = 0.0f;

	/** The mad enemy that Mob Rule makes it attack, and since when. */
	TWeakObjectPtr<AActor> DrawnTo;
	float DrawnAtSeconds = -1.0f;

	/** The enemy a skill has set it upon, and until when. Read by `UCataclysmMadness::VictimOf`. */
	TWeakObjectPtr<AActor> SetUpon;
	double SetUponUntilSeconds = 0.0;

	/** Where a skill makes it walk while it has nobody it is set upon, and until when. `UCataclysmMadness::WalksWhereItIsSent`. */
	FVector SentTo = FVector::ZeroVector;
	double SentUntilSeconds = 0.0;

	/** When a blow of its own last struck the enemies near it as well (Flailing). */
	float LastFlailedAtSeconds = -1.0f;

	/** Whether the end of its madness and fear is watched. Once for each ability system. */
	bool bEndIsWatched = false;

	// ---- on the character whose doing it is

	/** When this character last maddened or frightened an enemy, a stack included. */
	float LastMaddenedAtSeconds = -1.0f;

	/** For each enemy that strikes others: when its next blow pays Fervour again, and when it restores health again. */
	struct FPaysAgain
	{
		float FervourAtSeconds = -1.0f;
		float HealthAtSeconds = -1.0f;
	};
	TMap<TWeakObjectPtr<const AActor>, FPaysAgain> PaysAgain;

	/** When an enemy's hit takes Fervour again. */
	float FervourTakenAgainAtSeconds = -1.0f;

	/** When Shared Nightmare may hurt this enemy again. */
	float NightmareAgainAtSeconds = -1.0f;

	/** The last enemy this character hit: Point the Finger sends the mad ones at it. */
	TWeakObjectPtr<AActor> LastEnemyHit;
};

/** One blow between enemies while the struck enemy's attribute set works it out. Empty for every other damage. */
struct FCataclysmMadnessBlow
{
	/** Whose doing the madness is. Not set: this is no blow between enemies. */
	TWeakObjectPtr<UCataclysmAbilitySystemComponent> By;
	FName SkillRow;
	TWeakObjectPtr<AActor> Striker;
	TWeakObjectPtr<AActor> Struck;

	/** The most health it may still take, or below nought for no limit: a Boss that strikes itself. */
	float HealthLimit = -1.0f;

	/** It is the damage a node adds to such a blow, which belongs to the blow and pays nothing of its own. */
	bool bAdded = false;

	/** It landed and took something, from health or from a pool. */
	bool bLanded = false;

	/** It is no blow but what the end of a madness takes (Sweet Relief): it pays nothing, and is never raised. */
	bool bIsRelief = false;

	/** Flailing dealt it: nothing is added to it, and it does not flail or madden. */
	bool bIsAFlail = false;

	/** Whose doing the striker's own madness is, when it is mad and struck somebody else, the character included. */
	TWeakObjectPtr<UCataclysmAbilitySystemComponent> StrikersMadnessBy;

	/** What the blow was worth before anything of this tree or of the struck one's defences changed it. */
	float OwnDamage = 0.0f;

	/** What it took from the energy shield and from health together, which is what `HealthLimit` counts. */
	float Took = 0.0f;
};

/** What a stat line asks about the enemy in hand. */
struct FCataclysmMadnessReading
{
	bool bMad = false;
	bool bFrightened = false;
	float SecondsSinceStruckByAnEnemy = -1.0f;
	float SecondsSinceEnded = -1.0f;
	int32 Stacks = 0;
};

/**
 * Names the skill whose hit is about to madden, for as long as it stands. The owner's answer of 2026-12-22: "what an enemy
 * loses to a blow between enemies counts for the skill whose hit caused the madness".
 */
struct CATACLYSM_API FCataclysmMadnessCause
{
	explicit FCataclysmMadnessCause(FName SkillRow);
	~FCataclysmMadnessCause();
	FCataclysmMadnessCause(const FCataclysmMadnessCause&) = delete;
	FCataclysmMadnessCause& operator=(const FCataclysmMadnessCause&) = delete;

private:
	FName Before;
};

/**
 * MADNESS AND FEAR THAT A CHARACTER CAUSED, AND THE BLOWS THAT ENEMIES THEN LAND ON EACH OTHER: the Avatar of Madness, step 1
 * (the tree the owner approved on 2026-12-22).
 *
 * "YOU MADDEN AN ENEMY" IS A MADNESS THAT STARTS ON IT BY YOUR DOING OR YOUR MINIONS', whichever skill or node laid it.
 *
 * A BLOW BETWEEN ENEMIES is a hit of one enemy on another, or of an enemy on itself, "while one of the two is mad because of
 * you". A tick is none, and neither is an aura's pulse or damage that is not a hit. What `enemy_blow_weapon_percent` adds
 * belongs to the blow: the striking enemy deals it, so the enemy that dies from it is no more the player's kill than one
 * that dies from the blow itself.
 */
UCLASS()
class CATACLYSM_API UCataclysmMadness : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	/** The first node (`AvatarofMadness_basic_spine_000`): Fervour for each enemy maddened or frightened, and for each stack. */
	static const TCHAR* FervourPerMaddenedStat;

	/** The first node: Fervour for each blow between enemies, at most once a second for each enemy that strikes. */
	static const TCHAR* FervourPerBlowStat;

	/** The first node: Fervour an enemy's hit takes away, at most once a second. */
	static const TCHAR* FervourLostPerHitStat;

	/** The first node: how far from an enemy killed by a hit that would have maddened it the next one may stand, in metres. */
	static const TCHAR* KillMaddensWithinMetresStat;

	/** Straight to the Head: added to the chance to madden when the hit is a critical strike, in percent. */
	static const TCHAR* ChanceOnCriticalStrikesStat;

	/** Borrowed Calm: percent of maximum mana restored for each enemy maddened or frightened. */
	static const TCHAR* ManaPerMaddenedStat;

	/** Good to Watch: percent of maximum health restored by a blow between enemies near the character. */
	static const TCHAR* HealthPerBlowStat;
	static constexpr float BlowRestoresHealthWithinMetres = 10.0f;

	/** One Fewer: Fervour for each enemy that dies from a blow between enemies. */
	static const TCHAR* FervourPerDeathStat;

	/** Bad Blood and Drag Them Down: how much more a blow between enemies deals. */
	static const TCHAR* BlowDamageStat;

	/** Lent Strength: percent of the character's weapon damage that each blow between enemies also deals. */
	static const TCHAR* BlowWeaponPercentStat;

	/** Short Tempers: how much faster the enemies that are mad because of the character attack. */
	static const TCHAR* AttackSpeedStat;

	/** Empty Stare: how much more damage, from anybody, an enemy takes that is mad or frightened because of the character. */
	static const TCHAR* DamageTakenStat;

	/** Broken Mind (`AvatarofMadness_keystone_spine_001`): a Boss gains a stack where another enemy would go mad. */
	static const TCHAR* BossStacksStat;
	static constexpr int32 StacksToStrikeItself = 5;
	static constexpr float SecondsBetweenStacks = 1.0f;
	static constexpr float StrikesItselfTimes = 3.0f;
	static constexpr float StrikesItselfForAtMostPercentOfMaximumHealth = 5.0f;

	/** Sweet Relief: how much of what its blows dealt to other enemies an enemy takes when its madness ends, in percent. */
	static const TCHAR* ReliefPercentStat;

	/** Mob Rule: an enemy that a mad one strikes, and those within so many metres of it, attack the mad one. */
	static const TCHAR* MobWithinMetresStat;

	/** Not You: enemies mad because of the character do not attack it. */
	static const TCHAR* LeavesYouAloneStat;

	/** Catching: the chance of each blow of a mad enemy to madden the enemy it strikes, in percent. */
	static const TCHAR* CatchingChanceStat;

	/** Point the Finger: mad enemies within so many metres of the character attack the last enemy it hit. */
	static const TCHAR* PointsWithinMetresStat;

	/** Flailing: what a blow of a mad enemy also deals to everybody else within `FlailsWithinMetres` of it, in percent. */
	static const TCHAR* FlailingPercentStat;
	static constexpr float FlailsWithinMetres = 2.5f;

	/** Turned Inward: mad enemies strike themselves instead of anyone else. */
	static const TCHAR* TurnedInwardStat;

	/** Whose Kill: an enemy that dies from a blow between enemies counts as the character's kill. */
	static const TCHAR* KillsAreYoursStat;

	/** Every stat above, none of which has a gameplay attribute. */
	static const TArray<const TCHAR*>& Stats();

	/** The distance of every sentence that asks for a mad enemy near the character. */
	static constexpr float MadEnemiesNearMetres = 10.0f;

	static bool IsMadOrFrightened(const AActor* Actor);

	/** Whether a madness can start on this enemy now: not a Boss, outside the 5 seconds, not immune, alive. */
	static bool CanBeMaddened(const AActor* Enemy);

	/** How many enemies near `Character` are mad. */
	static int32 MadEnemiesNear(const AActor* Character);

	static FCataclysmMadnessReading ReadingOf(const AActor* Enemy);

	/** How long ago this character last maddened or frightened an enemy, or below nought for never. */
	static float SecondsSinceMaddened(const UCataclysmAbilitySystemComponent* System);

	/** Told by `ApplyNamedEffect` and `ApplyFear` when one has started on `Target`. */
	static void NoteMaddened(AActor* Instigator, AActor* Target);
	static void NoteFrightened(AActor* Instigator, AActor* Target);

	/** Told by `ApplyNamedEffect` when a Boss, or an enemy inside the 5 seconds, refused a madness. */
	static void NoteRefused(AActor* Instigator, AActor* Enemy);

	/** How fast this enemy attacks because of who maddened it: 1 for every other. */
	static float AttackSpeedMultiplierOf(const AActor* Enemy);

	/** What damage to this enemy is multiplied by because of who maddened or frightened it: 1 for every other. */
	static float DamageTakenMultiplierOf(const AActor* Enemy);

	/**
	 * An attack of this enemy connects, whether or not it hits anybody. If stacks asked for it, it strikes itself as well.
	 *
	 * @param DamagePercent  what one blow of the attack is worth, in percent of the enemy's damage; nought is no attack
	 */
	static void NoteAttackConnects(AActor* Attacker, float DamagePercent);

	/** Whether this damage is a blow between enemies. Raises the hit by what the character's nodes add to it. */
	static FCataclysmMadnessBlow ReadABlow(AActor* Struck, const FGameplayEffectSpec& Spec, FCataclysmIncomingHit& Hit);

	/** Holds the blow to its limit, once what it takes is known and before anything is taken. */
	static void LimitABlow(const FCataclysmMadnessBlow& Blow, FCataclysmDamageResult& Resolved);

	/**
	 * Credits the skill, and with Whose Kill the character, before the struck enemy's health is written: a death inside the
	 * write is then the character's kill for everything that asks. The record then names no skill and no kind of attack,
	 * because the character made none: such a kill is no melee, ranged or spell kill.
	 *
	 * @param bKills  the write empties the enemy's health
	 */
	static void BeforeTheHealthIsWritten(FCataclysmMadnessBlow& Blow, const FCataclysmDamageResult& Outcome, bool bKills);

	/** Pays One Fewer when the write killed. */
	static void AfterTheHealthIsWritten(const FCataclysmMadnessBlow& Blow);

	/** Pays for the blow and adds what nodes add to it, once everything else about it is done. */
	static void AfterABlow(FCataclysmMadnessBlow& Blow);

	/** A hit (see `FCataclysmMadnessState::FHitBy`) got through to `Struck`: it is the last enemy that whoever struck it hit. */
	static void NoteEnemyHit(AActor* Striker, AActor* Struck);

	/** How long ago `By` last hit this enemy, or below nought for never. */
	static float SecondsSinceHitBy(const AActor* Enemy, const UCataclysmAbilitySystemComponent* By);

	/** Whether the hit that has just landed was the first `By` ever landed on this enemy. Answers yes once for each hit. */
	static bool TakeTheFirstHit(AActor* Enemy, const UCataclysmAbilitySystemComponent* By);

	/** Turned Inward: this enemy is mad and strikes only itself. */
	static bool StrikesOnlyItself(const AActor* Enemy);

	/** This enemy does not attack `Candidate`: Not You for one that is mad because of it, One of Them for one that is not. */
	static bool PassesOver(const AActor* Enemy, const AActor* Candidate);

	/** Not You: this enemy is mad because of a character it does not attack. With nobody else to attack it stands still. */
	static bool LeavesItsAuthorAlone(const AActor* Enemy);

	/**
	 * Whom this enemy attacks whatever stands nearer, or null for its own choice: the other of the two of Folie à Deux, which
	 * outranks a taunt; for a mad one whom Point the Finger names; for one that is not mad the enemy a skill has set it upon,
	 * and then the mad enemy Mob Rule draws it to.
	 */
	static AActor* TargetForcedOn(const ACataclysmCharacterBase* Enemy);

	/**
	 * Set `Enemy` upon another enemy for so many seconds: it attacks that one, and while it does the two are enemies of each
	 * other, so its blows land and the other may fight back. Two skill enchantments of the Void's daggers (2026-12-23): Trade
	 * Places' ("every enemy within 8 meters of the place you left attacks the enemy that now stands there") and Under Its
	 * Skin's. NOT A BOSS, and not one that is mad or that something else makes attack somebody already.
	 *
	 * @return whether it is set upon it now
	 */
	static bool SetUpon(AActor* Enemy, AActor* Victim, float Seconds);

	/** Whom a skill has set `Enemy` upon now, or null. */
	static AActor* VictimOf(const AActor* Enemy);

	/** Send `Enemy` to walk to a place, for so many seconds, when nobody is there to attack. Under Its Skin's. Not a Boss. */
	static void SendTo(AActor* Enemy, const FVector& Where, float Seconds);

	/** Whether it is sent somewhere now and has nobody it is set upon, and where. */
	static bool WalksWhereItIsSent(const AActor* Enemy, FVector& OutWhere);

	/** An enemy's hit has landed on this character: it may take Fervour. */
	static void NoteHitTaken(UCataclysmAbilitySystemComponent* Struck, const AActor* Striker);

	static float StatOf(const UCataclysmAbilitySystemComponent* System, const TCHAR* Stat, const AActor* Enemy = nullptr);

	/** Whose doing something is that this actor did: the top of its chain of command, or itself. A player, or nobody. */
	static UCataclysmAbilitySystemComponent* AuthorOf(AActor* Instigator);

private:
	static void WatchTheEnd(UCataclysmAbilitySystemComponent* Theirs);
	static void Relieve(UCataclysmAbilitySystemComponent* Theirs);
	static void AddWeaponDamage(FCataclysmMadnessBlow& Blow);
	static void PayForABlow(const FCataclysmMadnessBlow& Blow);
	static void DrawTheMob(const FCataclysmMadnessBlow& Blow);
	static void Flail(const FCataclysmMadnessBlow& Blow);
	static void PayForMaddening(UCataclysmAbilitySystemComponent* Author, AActor* Enemy);
};
