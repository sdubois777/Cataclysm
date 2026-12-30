// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "AbilitySystem/CataclysmStruckArea.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "CataclysmAreaStrikes.generated.h"

class ACataclysmCharacterBase;
class ACataclysmProjectile;
class UCataclysmAbilitySystemComponent;
class UCataclysmSkillTemplate;
struct FCataclysmAsAnEarlierUse;
struct FGameplayTagContainer;

/** Where a strike lands and how far it reaches, before anybody is looked for. */
struct FCataclysmStrikeReach
{
	FVector Centre = FVector::ZeroVector;
	float ReachCm = 0.0f;

	/** Its middle line and its width, for a sweep in front of its user. 360 and more is all round. */
	FVector Facing = FVector::ZeroVector;
	float Degrees = 360.0f;

	/** Whether it reaches an enemy's near edge, as a swing from the player's own body does. */
	bool bToTheBodyEdge = false;

	/** Everybody it reaches at `Times` its reach, the nearest first. */
	TArray<AActor*> EnemiesAt(AActor* Striker, float Times) const;
};

/**
 * How an area skill strikes, for a holder of the Singularity's nodes that change it: the tree the owner approved on 2026-12-21,
 * stage 3 (2026-12-22). Collapsing Star, Lasting Pull, Binary, Fixed Star, Black Star and Satellite.
 *
 * "AREA SKILL" IS A SKILL WITH THE AREA TAG, and "strikes" means that the skill hits (the owner's page). A STRIKE IS A CIRCLE
 * OR A SWEEP with a centre: an aura's pulse, a beam and a charge's path have none and are left as they are. See
 * `UCataclysmSkillTemplate::StrikesAnArea`.
 */
UCLASS()
class CATACLYSM_API UCataclysmAreaStrikes : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	/** Collapsing Star: more damage for each Fervour spent, in percent. Above nought, the node is held. */
	static const TCHAR* CollapseMorePerFervourStat;
	static constexpr float CollapseWidth = 2.0f;

	/** Lasting Pull: how fast the ground goes on drawing, in metres a second. */
	static const TCHAR* KeepsDrawingStat;
	static constexpr float KeepsDrawingSeconds = 2.0f;

	/** Binary: how far from the first centre the second may be, in metres, and what each strike keeps of its damage. */
	static const TCHAR* SecondCentreMetresStat;
	static constexpr float DamageKeptAtTwoCentres = 0.65f;

	/** Black Star, a switch. */
	static const TCHAR* HalfAsWideStat;
	static constexpr float HalfWidth = 0.5f;
	static constexpr float HalfWidthDamage = 2.0f;
	/** How far inside the edge an enemy pulled into the smaller area is brought. */
	static constexpr float InsideTheEdgeCm = 10.0f;

	/** Satellite: the share of the skill's damage each later strike deals, in percent. */
	static const TCHAR* CirclesYouPercentStat;
	static constexpr float CircleMetres = 5.0f;
	static constexpr int32 CircleStrikes = 4;
	static constexpr float CircleEverySeconds = 1.0f;

	/** Fixed Star: how fast a player standing still draws the enemies near them, in metres a second. */
	static const TCHAR* StandingDrawsStat;
	static constexpr float StandingDrawsWithinMetres = 10.0f;

	/** What `Striker`'s nodes say of a skill with these tags, never below nought. */
	static float StatOf(const AActor* Striker, const TCHAR* Stat, const FGameplayTagContainer& Tags);

	/**
	 * Pull enemies to where a strike is about to land.
	 *
	 * @param bCollapses   Collapsing Star: everybody in an area twice as wide, the whole way to the centre
	 * @param bHalfAsWide  Black Star, `Reach` being the smaller area already: everybody in the part it gave up, to just inside
	 *                     its edge. With both, the first measures from the width the skill had before the second halved it
	 * @param DamageType   the skill's, whose colours the pull is drawn in; none for the striker's weapon's
	 * @return where the strike lands: `Reach.Centre`, or where the strongest enemy stands for a holder of Heaviest Body
	 */
	static FVector Gather(AActor* Striker, const FCataclysmStrikeReach& Reach, bool bCollapses, bool bHalfAsWide,
						  FName DamageType = NAME_None);

	/** The enemy within the stat's metres of `Centre` with the most others within 2 metres of it, the nearest of equals. Null without one. */
	static AActor* MostCrowdedNear(const AActor* Striker, const FVector& Centre, float Metres);

	/** Lay Lasting Pull's ground over what was struck. */
	static void KeepDrawing(AActor* Striker, const FCataclysmStrikeReach& Reach, float MetresPerSecond);

	/**
	 * Fixed Star: keep ground that draws enemies under a player who stands still, and take it away from one who moves. Called
	 * on the quarter-second step, after that step has judged whether the character moved.
	 */
	static void StandingStillDraws(ACataclysmCharacterBase* Player);
};

/**
 * One strike of an area, from just before its first blow to just after its last. It names the area to every blow
 * (`UCataclysmSkillTemplate::StrikingArea`), and for a strike that `StrikesAnArea` it does what the Singularity's tree does to
 * one: Black Star's double damage; Binary's share, and the second strike when the first is over; Lasting Pull's ground at each
 * centre; and the first of Satellite's strikes.
 *
 * PUT IT ON THE STACK round the calls that deal the blows, where a guard on `StrikingArea` alone stood before. The last three
 * happen as it leaves the scope, after the strike's own blows.
 */
class FCataclysmAreaStrike
{
public:
	/**
	 * @param Percent       the damage of the strike, for the second centre and for Satellite; below nought the skill's own
	 * @param MostEnemies   how many enemies one strike may take, 0 for no limit
	 * @param bAnArea       whether the tree's nodes act on it, when the caller asked before it changed the skill's tags
	 */
	FCataclysmAreaStrike(UCataclysmSkillTemplate& InSkill, const TOptional<FCataclysmStruckArea>& Area, float InPercent = -1.0f,
						 int32 InMostEnemies = 0, TOptional<bool> bAnArea = TOptional<bool>());
	~FCataclysmAreaStrike();

	FCataclysmAreaStrike(const FCataclysmAreaStrike&) = delete;
	FCataclysmAreaStrike& operator=(const FCataclysmAreaStrike&) = delete;

	/** It is a sweep in front of its user and not a circle, which only Lasting Pull's ground has to know. */
	void Sweeps(const FVector& Facing, float Degrees);

	/** Whom the second strike may not strike, beside what the skill itself refuses. */
	TFunction<bool(AActor*)> MayNotStrike;

private:
	void StrikeTheSecondCentre();

	UCataclysmSkillTemplate& Skill;
	TOptional<FCataclysmStruckArea> AreaBefore;
	TOptional<FCataclysmStruckArea> Struck;
	FCataclysmStrikeReach Shape;
	float MoreBefore = 1.0f;
	float Percent = -1.0f;
	int32 MostEnemies = 0;
	/** How many of the places on struck enemies each centre needs, at most half of them. */
	int32 PlacesForTheFirst = 0;
	int32 PlacesForTheSecond = 0;
	bool bActs = false;
	TWeakObjectPtr<AActor> Second;
	FVector SecondStoodAt = FVector::ZeroVector;
	bool bHasSecond = false;
};

/**
 * The same for the burst of a shot that flew, which lands after the use that fired it: it makes the pulls first, and holds the
 * firing skill to that use's figures for as long as the burst goes on. A SHOT WHOSE SKILL HAS GONE, as a used-up trap's has,
 * still pulls and deals Black Star's double damage; there is no skill left to strike a second centre or to circle its user.
 */
class FCataclysmShotsBurst
{
public:
	FCataclysmShotsBurst(ACataclysmProjectile& InShot, AActor* Firer, float RadiusCm);
	~FCataclysmShotsBurst();

	FCataclysmShotsBurst(const FCataclysmShotsBurst&) = delete;
	FCataclysmShotsBurst& operator=(const FCataclysmShotsBurst&) = delete;

	FVector BurstsAt() const { return Where; }
	float MoreMultiplier() const { return More; }

private:
	UCataclysmSkillTemplate* Skill = nullptr;
	FVector Where = FVector::ZeroVector;
	float More = 1.0f;
	int32 UseBefore = 0;
	float IncreaseBefore = 0.0f;
	float MoreBefore = 1.0f;
	/**
	 * Everything else the firing use held for its blows, when the skill is on a later use by now: the health it paid, the
	 * Fervour it spent, where it started from (`FCataclysmAsAnEarlierUse`, the owner's rule of 2026-12-30). Taken before
	 * the three figures above and given back after them.
	 */
	TUniquePtr<FCataclysmAsAnEarlierUse> AsItsOwnUse;
	TOptional<FCataclysmAreaStrike> Strike;
};
