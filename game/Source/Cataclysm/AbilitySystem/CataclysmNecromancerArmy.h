// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "GameplayTagContainer.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "CataclysmNecromancerArmy.generated.h"

class ACataclysmMinion;
class UAbilitySystemComponent;
class UCataclysmGameplayAbility;
class UCataclysmSummonSkill;
struct FCataclysmMinionTypeRow;
struct FCataclysmStatConditions;

/**
 * What one follower carries for the Necromancer's army nodes: the figures its live health is kept from, whether it rose
 * from the dead, and what Master's Edge last wrote on a thrall's own critical strike. The Death line's finishing slice B
 * (2026-11-26). A COMPONENT, added on demand, for the reason `UCataclysmRisingCurse` gives: it is destroyed with its
 * follower, so nothing has to be cleaned up when the follower dies or is released.
 */
UCLASS(ClassGroup = (Cataclysm), meta = (BlueprintSpawnableComponent))
class CATACLYSM_API UCataclysmArmyMark : public UActorComponent
{
	GENERATED_BODY()

public:
	/** The mark on `Follower`, made when it has none. Null for a null follower. */
	static UCataclysmArmyMark* On(AActor* Follower);

	/** The mark on `Follower`, or null when it has none. */
	static const UCataclysmArmyMark* Of(const AActor* Follower);

	/**
	 * Whether this follower rose from the dead: made by a Death summon skill, risen from a dying creature, or raised by
	 * one of this file's rules. Second Death raises nothing for one that did.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Necromancer")
	bool bRaisedFromTheDead = false;

	/**
	 * Whether its maximum health, its blow and its reach follow its summoner live (`HealthStep`, `FiguresStep`). Every
	 * minion `ACataclysmMinion::Spawn` makes from a type row since the minions-update-live slice, step 3 (2026-12-20);
	 * until then only a permanent one's health. Off for a body whose figures are not its type row's: a Foul Wake decoy,
	 * the bone giants, a husk that copies a dead follower (`StopFollowingTheRow`). The name is the one a save records.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Necromancer")
	bool bHealthKeptLive = false;

	/** Its type row's health at its summoner's level, before any summoner's row, as last kept. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Necromancer")
	float TypeHealth = 0.0f;

	/**
	 * `TypeHealth` times its summoner's `minion_health`, as last written: what the next change is measured against. Only
	 * the difference is written to its maximum, times `HealthShare`, so what any other rule added stays.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Necromancer")
	float HealthFromRows = 0.0f;

	/**
	 * The share of its type row's health and blow it was raised with: a husk raised at a share of a husk's figures
	 * (`RaiseHusk`), or what a summon skill raises at a share (`UCataclysmSummonSkill::SummonHealthAndDamageStat`), so a
	 * change reaches it at that share. One for every other minion. A save keeps both since 2026-12-21: a permanent
	 * minion raised at a share outlives a load, where a risen husk lasts seconds.
	 */
	float HealthShare = 1.0f;
	float DamageShare = 1.0f;

	/**
	 * The rung of the enemies' rarity it took from the remains it was raised on (Grave Robber, 2026-12-21,
	 * `UCataclysmRemains::RarityTakenFrom`); 0 for every other minion. Its reserve is priced by it, at the raise and again
	 * when its skill's level rises (`UCataclysmSummonSkill::FervourReserveOfOne`). A save keeps it.
	 */
	int32 RaisedAtRarityStep = 0;

	/** The world's time when it last took a hit for its summoner (Bone Armour, 2026-12-21); below nought for never. */
	double TookAHitAtSeconds = -1.0;

	/** The world's time when it last struck an enemy its summoner hit (Strength in Numbers); below nought for never. */
	double StruckWithYouAtSeconds = -1.0;

	/**
	 * Between how many minions the Fervour one of its skill's reserves was shared when it rose: two for each of the pair a
	 * row lets Exhume raise "for the Fervour of one" (`UCataclysmSummonSkill::SummonReserveSharedWithStat`), one for every
	 * other minion. A new level of the skill prices its reserve again by this (`UCataclysmSkillLevels::RepriceReservesOf`)
	 * and not by what is worn then. Saved, as the two shares above are. 2026-12-21.
	 */
	float ReserveSharedBetween = 1.0f;

	/** Whether the type row's figures below were recorded at the summoning. A save does not keep them: `Spawn` does. */
	bool bRowFiguresKnown = false;
	float TypeBaseHealth = 0.0f;
	float TypeHealthPerLevel = 0.0f;
	float TypeBaseDamage = 0.0f;
	float TypeDamagePerLevel = 0.0f;
	float TypeReachCm = 0.0f;
	float TypeNoticeRadiusCm = 0.0f;

	/** The summoner's level its blow (a minion) or its figures (a thrall) were last kept at. None before the first. */
	int32 LiveLevel = INDEX_NONE;

	/** The `minion_duration` multiplier its lifetime was last kept at; nought when nothing recorded one. */
	float DurationMultiplier = 0.0f;

	/**
	 * What its last live re-read saw: its commander's `GetMinionFiguresCount` and level. `UCataclysmNecromancerArmy::Step`
	 * re-reads when either differs. Nought and none before the first, so the first step reads.
	 */
	uint32 SeenMinionFiguresCount = 0;
	int32 SeenLevel = INDEX_NONE;

	/** Seconds of steps until its once-a-second re-read is due. Below nought until its first step sets it. */
	float SecondsToFullReRead = -1.0f;

	/** What Master's Edge last added to a thrall's critical strike chance and multiplier, and what the two then read. */
	float CritChanceAdded = 0.0f;
	float CritMultiplierAdded = 0.0f;
	float CritChanceWritten = -1.0f;
	float CritMultiplierWritten = -1.0f;
};

/**
 * The Necromancer's army: the Legion limb's permanent minions, the spine's husks raised on a kill, and four of its vow
 * options. The Death line's finishing slice B, 2026-11-26.
 *
 * A PERMANENT MINION stands until it is killed (the tree's own glossary, `Necromancer_tree_summary.md`): one a summon
 * row marks `Permanent=1` (Barrow Guard, Exhume's Bone Reaper, Bone Choir's mages), and every thrall. Such a minion
 * carries `Minion.Permanent` among its tags (`MakePermanent`, `UCataclysmCommand::ThrallMinionTags`), so a row
 * requiring the tag reaches it and nothing that lasts seconds. A placed machine is never one.
 *
 * A HUSK THAT LASTS 8 SECONDS is the Greataxe's Shallow Graves' husk, read from its Summon row as Death Rattle's is
 * (`UCataclysmRisingCurse::FindTheRowThatRaises`): its lifetime, its reserve, its taunt and its explosion's reach. Every
 * raise here asks the pool for room first, by the owner's ruling of 2026-11-20 (issue #2787).
 */
UCLASS()
class CATACLYSM_API UCataclysmNecromancerArmy : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	// ------------------------------------------------------------------ the stats, each read here and nowhere else

	/** Reforged: the per cent of its maximum health a summon with no room restores to the most wounded permanent minion. */
	static const TCHAR* ReforgedHealPercentStat;
	/** Master's Edge: the per cent of the commander's critical strike chance and multiplier a minion adds to its own. */
	static const TCHAR* CritShareOfYoursPercentStat;
	/** Will Not Stay Down: the chance a dying minion rises again where it fell, asked with its tags. */
	static const TCHAR* RisesAgainChanceStat;
	/** Mending Dead: the per cent of its maximum health a minion regenerates each second, asked with its tags. */
	static const TCHAR* RegenPercentPerSecondStat;
	/**
	 * The minion life regeneration affix: the per cent of its maximum health a minion regenerates every ten seconds,
	 * asked with its tags and added to `RegenPercentPerSecondStat` as a tenth. Ten seconds because an affix rolls whole
	 * numbers of at least 1 (issue #2883), and 0.2 to 1.5 per cent a second is not one. 2026-12-19.
	 */
	static const TCHAR* RegenPercentPerTenSecondsStat;
	/** Rise Together: the chance each permanent minion a summon skill raises raises a second one beside it. */
	static const TCHAR* RaisesASecondChanceStat;
	/** Bone Lord: how many more permanent minions a summon skill raises each time it raises any. */
	static const TCHAR* MorePermanentRaisedStat;
	/** Carrion Host and Harvest of the Host: the chance an enemy a permanent minion kills rises as a husk. */
	static const TCHAR* PermanentKillRisesAsHuskChanceStat;
	/** Second Death: a flag; a minion not raised from the dead rises as a husk when it dies. */
	static const TCHAR* DeathRisesAsHuskStat;
	/** The Restless Dead: the chance an enemy you or your minions kill rises as a weak skeleton. */
	static const TCHAR* KillRisesAsSkeletonChanceStat;
	/** Grave Swap: a flag; a movement skill aimed at one of your minions trades places with it. */
	static const TCHAR* MovementSwapsWithMinionStat;
	/** Lich Form: the seconds after the bar fills during which each skill raises a husk where it lands. */
	static const TCHAR* SkillsRaiseHusksSecondsStat;
	/** Shared Flesh: a flag; a hit you take is split evenly between you and your minions. */
	static const TCHAR* DamageSplitWithMinionsStat;
	/** Lone Revenant's flag, which the Abomination (the Final Rite's first option) reads through `LoneRevenantHeld`. */
	static const TCHAR* LoneRevenantHeldStat;
	/** The reserve's "more" bucket: Lone Revenant's "reserve 300% more Fervour". Read by `ReserveMultiplier`. */
	static const TCHAR* ReserveStat;
	/** Grave Pact: the per cent of its maximum health a permanent minion is restored to when another dies in its place. */
	static const TCHAR* AnotherDiesForAPermanentOneStat;
	/** Strength in Numbers: the per cent of its own blow a minion deals to an enemy near it that you hit. */
	static const TCHAR* StrikesWhatYouHitPercentStat;
	/** Bone Armour: the per cent of your maximum health a hit must be above for a minion to take it for you. */
	static const TCHAR* TakesHitsAbovePercentStat;
	/** Bound Bones: a flag; a hit one of your minions takes is divided among all of them. */
	static const TCHAR* HitsDividedStat;
	/** Gathering Dark: how many metres from you a minion may stand for a skill the row reaches to start from it. */
	static const TCHAR* SkillStartsFromMinionMetresStat;

	// ------------------------------------------------------------------ figures

	/** The Restless Dead's skeleton: a quarter of a husk's health and damage. The sentence's own figure. */
	static constexpr float SkeletonShareOfAHusk = 0.25f;
	/** Will Not Stay Down's "3 seconds later". The sentence's own figure. */
	static constexpr float RisesAgainAfterSeconds = 3.0f;
	/** Rise Together's "beside it": how far to the side of the first the second rises. A judgement, 1 m. */
	static constexpr float SecondRisesBesideCm = 100.0f;
	/** Grave Swap: how near the aimed point a minion must stand to be the one swapped with. A judgement, 2 m. */
	static constexpr float GraveSwapAimToleranceCm = 200.0f;
	/** Grave Pact's "within 8 metres", from the minion that would die. The sentence's own figure. */
	static constexpr float AnotherDiesReachCm = 800.0f;
	/** Strength in Numbers' two figures, the sentence's own: how near the enemy the minion stands, and how often one strikes. */
	static constexpr float StrikesWithYouReachCm = 1000.0f;
	static constexpr double OneStrikesWithYouEverySeconds = 1.0;
	/** Bone Armour's three figures, the sentence's own: how near the minion stands, and how long one and all of them rest. */
	static constexpr float TakesAHitReachCm = 600.0f;
	static constexpr double OneTakesAHitEverySeconds = 20.0;
	static constexpr double AllTakeAHitEverySeconds = 4.0;

	// ------------------------------------------------------------------ what a permanent minion is

	/** `Minion.Permanent`, or an invalid tag when the tag table does not have it. */
	static FGameplayTag PermanentTag();

	/**
	 * Make a just-summoned minion permanent: no lifespan, `Minion.Permanent` among its tags, and its maximum health kept
	 * live from its type row from now on (`HealthStep`), so the rows that reach a permanent minion reach its health at
	 * once. Called by `UCataclysmSummonSkill::RecordTheSkillOn` for a `Permanent=1` row.
	 */
	static void MakePermanent(ACataclysmMinion* Minion);

	/** Whether `Follower` is a living permanent minion of somebody's: a minion carrying the tag, or a thrall. */
	static bool IsPermanentMinion(const AActor* Follower);

	/**
	 * The tags a summon row's reserve is asked with: the row's own, with `Minion.Permanent` added when the row makes
	 * permanent minions or takes a thrall. So Lighter Bones' and Lone Revenant's reserve rows reach those and no other.
	 */
	static FGameplayTagContainer TagsOfARaise(const FGameplayTagContainer& SkillTags, bool bRaisesPermanent);

	/** What a reserve is multiplied by for its "more" rows (`ReserveStat`), asked with `Tags`. One with none. */
	static float ReserveMultiplier(const AActor* Commander, const FGameplayTagContainer& Tags);

	/** Whether `Commander` holds Lone Revenant. The one reader of `LoneRevenantHeldStat`. */
	static bool LoneRevenantHeld(const AActor* Commander);

	/** Note that `Minion` rose from the dead when the skill that made it carries `Element.Death`. */
	static void NoteMadeBy(ACataclysmMinion* Minion, const FGameplayTagContainer& SkillTags);

	/** Whether `Follower` rose from the dead (see `UCataclysmArmyMark::bRaisedFromTheDead`, and a risen minion). */
	static bool RoseFromTheDead(const AActor* Follower);

	// ------------------------------------------------------------------ the stat pipeline's state about one minion

	/**
	 * Fill what `State` knows about the minion whose figure is being asked: how long it has stood (`minion_seconds_active`,
	 * for Old Bones) and whether it is its commander's permanent minion with the most maximum health (First Among the
	 * Dead). Nothing for no minion. Called by `UCataclysmAbilitySystemComponent::MultiplierForStatAgainst`.
	 */
	static void FillAskingMinionState(FCataclysmStatConditions& State, const AActor* Commander,
									  const AActor* AskingMinion);

	/**
	 * Whether `Follower` is the permanent minion of `Commander` with the most maximum health. A tie goes to the one
	 * commanded longest, then the earlier made. False for anything that is not a permanent minion.
	 */
	static bool HasTheMostMaximumHealth(const AActor* Commander, const AActor* Follower);

	/** The permanent minion of `Commander`'s `HasTheMostMaximumHealth` names, or null when it has none. */
	static const AActor* PermanentMinionWithTheMostMaximumHealth(const AActor* Commander);

	/**
	 * The conditions `Commander`'s live re-read shares across its minions while `Step` re-reads one of them, or null at
	 * any other time. `UCataclysmCommand::SummonerMultiplierFor` passes it to the stat query, so the state is built once
	 * per commander rather than once per minion and stat.
	 */
	static const FCataclysmStatConditions* SharedConditionsFor(const AActor* Commander);

	/**
	 * How often a follower's figures are re-read with nothing seen to move, and how long the conditions shared across a
	 * commander's minions are kept before they are built again. The coordinating session's ruling of 2026-12-20: a full
	 * re-read once a second, staggered across minions, catches a row that depends on time (Old Bones, First Among the
	 * Dead when the army changes) and any source of change that does not raise the count.
	 */
	static constexpr float FullReReadSeconds = 1.0f;
	static constexpr float SharedConditionsSeconds = 1.0f;

	/** How many kinds of minion `Commanded` holds beyond the first (Motley Host). Each type row is a kind; every thrall is one kind. */
	static int32 KindsBeyondTheFirst(const TArray<AActor*>& Commanded);

	// ------------------------------------------------------------------ what time does

	/**
	 * A follower's quarter-second step: its live maximum health (Standing Army, First Among the Dead, Lone Revenant),
	 * Mending Dead's regeneration, and Master's Edge on a thrall's own critical strike. Called by
	 * `UCataclysmRegeneration`'s step for every character; nothing for one that follows nobody.
	 */
	static void Step(AActor* Character, float SecondsInStep);

	/**
	 * The live maximum health half of `Step`, for every minion kept live: its type row's health at its summoner's level
	 * now, times its summoner's `minion_health` now. THE PLAYER'S RULE FOR A MAXIMUM THAT MOVES: a rise heals nothing and
	 * a fall takes what no longer fits, unless `bFillARise`, which only the moment a minion is made asks for
	 * (`MakePermanent`). Public for tests.
	 */
	static void HealthStep(AActor* Character, bool bFillARise = false);

	/**
	 * The rest of the live re-read for one minion: its blow by its type row's level part, its reach and notice radius by
	 * `minion_range`, the lifetime it has LEFT by `minion_duration`, and its summoning skill's level factor. The
	 * minions-update-live slice, step 3 (2026-12-20). Public for tests.
	 */
	static void FiguresStep(ACataclysmMinion* Minion);

	/**
	 * A thrall's figures following its commander: the take's health, attack damage and armour at the commander's level
	 * now, its `minion_health` now, written without a refill, and its taking skill's level factor. Public for tests.
	 */
	static void ThrallStep(AActor* Thrall, const AActor* Commander);

	/** Record on a just-made minion what it follows live from. Called by `ACataclysmMinion::Spawn`. */
	static void RecordLiveFigures(ACataclysmMinion* Minion, const FCataclysmMinionTypeRow& Type, int32 Level,
								  float RowHealth, float DurationMultiplier);

	/** Its health, blow and reach stop following its summoner: a body whose figures are not its type row's. */
	static void StopFollowingTheRow(AActor* Minion);

	/**
	 * A TEST SWITCH, never set by the game: true makes `Step` skip the live re-read, so a test can time `Step` with and
	 * without it (the coordinating session's condition on the slice, 2026-12-20).
	 */
	static bool bLiveReReadSwitchedOffForTiming;

	/**
	 * Whether `Step` re-reads `Follower` now: when its commander's count or level differs from what its last re-read saw,
	 * or its once-a-second re-read is due. Records what it saw and moves that clock on by `SecondsInStep`. Public for
	 * tests.
	 */
	static bool ReReadIsDue(AActor* Follower, const AActor* Asked, float SecondsInStep);

	/**
	 * Master's Edge on a raised minion's blow: rolls its critical strike and answers what the blow is multiplied by.
	 * One for a minion whose commander holds no such row. Its own chance is nought and its own multiplier the game's
	 * default 150%; the row adds its share of its commander's to each.
	 */
	static float CriticalFactorForBlow(const ACataclysmMinion* Minion, bool* bOutCritical = nullptr);

	/**
	 * `CriticalFactorForBlow` with the figures given rather than read now: rolls once at `Chance` and answers
	 * `Multiplier` / 100 on a critical strike, 1 otherwise. A machine's bolt carries its figures from the firing and rolls
	 * here when it lands (Ballista's fan, 2026-12-10).
	 */
	static float CriticalFactorFrom(const ACataclysmMinion* Minion, float Chance, float Multiplier,
									bool* bOutCritical = nullptr);

	/** Master's Edge's figures for `Minion`: the critical strike chance and multiplier, in per cent, it strikes with. */
	static void CriticalFiguresFor(const ACataclysmMinion* Minion, float& OutChance, float& OutMultiplier);

	// ------------------------------------------------------------------ summoning

	/**
	 * Reforged: "A skill that raises permanent minions costs no Fervour when too much of your Fervour is reserved to pay
	 * for it." Whether that is so of `Skill` at `Cost`: it raises permanent minions and takes no creature, `Commander` has
	 * the node, and the pool could not hold the cost beside what it reserves. A pool that could hold it and is not full
	 * enough yet pays as ever.
	 *
	 * ASKED IN ONE PLACE, `UCataclysmGameplayAbility::FervourCostFor`, so the check, the payment and the skill bar agree.
	 * The owner's tree edit of 2026-12-21: such a skill costs as much Fervour as its raise reserves, so until then a pool
	 * with no room for a raise could not pay for the use either, and the heal in `AfterASummon` was never reached.
	 */
	static bool CostsNoFervourForWantOfRoom(const AActor* Commander, const UCataclysmGameplayAbility* Skill, float Cost);

	/**
	 * After a summon skill's press: Bone Lord's extra permanent minions when it raised any, and Reforged's heal when it
	 * raised none for want of room. Nothing for a row that does not make permanent minions.
	 *
	 * @param Raised  how many the press raised
	 * @param bRefusedForRoom  whether a raise was refused because the pool could not hold its reserve
	 * @return how many more it raised
	 */
	static int32 AfterASummon(AActor* Commander, UCataclysmSummonSkill* Skill, int32 Raised, bool bRefusedForRoom);

	/** Bone Lord's figure: how many more permanent minions `Skill`'s press raises for `Commander` when it raises any. */
	static int32 MorePermanentToRaise(const AActor* Commander, const UCataclysmSummonSkill* Skill);

	/** Rise Together's chance, in per cent, for one permanent minion `Skill` raises for `Commander`; nought otherwise. */
	static float ChanceToRaiseASecond(const AActor* Commander, const UCataclysmSummonSkill* Skill);

	/**
	 * Rise Together: "Each permanent minion you raise has a 4% chance per point to raise a second one beside it, if your
	 * Fervour has room for it." Rolled once for each permanent minion a summon skill's press raises (`SummonOne`, Bone
	 * Lord's extras included). The second rises through `UCataclysmSummonSkill::SummonReplacementAt`, which asks the
	 * pool for room, and does not roll again.
	 *
	 * @return the second, or null
	 */
	static ACataclysmMinion* RollToRaiseASecond(AActor* Commander, UCataclysmSummonSkill* Skill,
												const ACataclysmMinion* Raised);

	/** The permanent minion of `Commander` missing the largest share of its maximum health, or null. */
	static AActor* MostWoundedPermanentMinion(const AActor* Commander);

	// ------------------------------------------------------------------ deaths

	/**
	 * Grave Pact: "When damage would kill one of your permanent minions, the minion nearest to it that has a lifespan,
	 * within 8 metres, dies instead, and the permanent one is restored to 30% of its maximum health." The owner's
	 * Necromancer tree edit of 2026-12-21, for a keystone that gave your minions 30% less damage taken.
	 *
	 * ASKED BY `UCataclysmVitalAttributeSet::NotifyIfHealthReachedZero`, WHERE EVERY WRITE OF HEALTH AT NOUGHT BEGINS A
	 * DEATH, after Eternal Army, which keeps a minion at 1 health with nobody dying for it. So a minion Sacrificial Ward
	 * would spend is answered as one a hit would kill.
	 *
	 * WHAT DIES INSTEAD is a raised minion with a lifespan: not a thrall, a permanent minion or a giant, which have none, and
	 * not a machine. Its death is an ordinary one, so every node on a minion's death pays, and nobody's kill, as the
	 * minion Sacrificial Ward spends is.
	 *
	 * @return whether another died in place of `Dying`, which then stands
	 */
	static bool AnotherDiesFor(AActor* Dying);

	/** What `FollowerDied` did. */
	static constexpr int32 NothingRose = 0;
	static constexpr int32 RoseAsAHusk = 1;
	static constexpr int32 RisesAgainSoon = 2;

	/**
	 * A follower of `Commander` died: Second Death and Will Not Stay Down. Called by `UCataclysmVitalAttributeSet` where
	 * the commander is told one of its minions died, while the body still stands.
	 *
	 * @return `RoseAsAHusk` when Second Death raised one, `RisesAgainSoon` when Will Not Stay Down's return is waiting,
	 *         else `NothingRose`
	 */
	static int32 FollowerDied(AActor* Follower, AActor* Commander);

	/**
	 * An enemy died: Carrion Host and Harvest of the Host for a kill by a permanent minion, and The Restless Dead for a
	 * kill by its commander or any of its followers. At most one rises from a death, a husk before a skeleton. Called by
	 * `ACataclysmEnemyCharacter::HandleDeath`.
	 *
	 * @return what rose, or null
	 */
	static ACataclysmMinion* EnemyDied(AActor* Dying);

	/**
	 * Set what has just risen to a share of its type row's maximum health and of its own blow, full of health, and keep
	 * the two shares on its army mark, so a later change to its row's figures reaches it at the share it was raised with.
	 * `RaiseHusk`, `UCataclysmSummonSkill::RecordTheSkillOn` and `UCataclysmRemains::RaiseOn` call it as the body rises, and
	 * TWO SHARES MULTIPLY: Exhume's Reaper at 60%, raised on an Elite's remains, has 60% of 185%. A health share of nought
	 * or less, and a blow share below nought, leave that figure alone.
	 */
	static void RaiseAtAShareOfItsRow(ACataclysmMinion* Risen, float HealthShare, float DamageShare);

	/**
	 * Raise Shallow Graves' husk for `Commander` at `Where`, if its pool can hold the husk's reserve. Its health and blow
	 * are its own times the two shares, and it taunts as the husk does only when `bTaunts`.
	 *
	 * @param Why  for the log
	 * @return the risen husk, or null
	 */
	static ACataclysmMinion* RaiseHusk(AActor* Commander, const FVector& Where, float HealthShare, float DamageShare,
									   bool bTaunts, const TCHAR* Why);

	/**
	 * Lich Form: a skill `Player` uses within the row's seconds of its bar filling raises a husk where it lands, its aimed
	 * point. Called by `UCataclysmAbilitySystemComponent::ActOnSkillUse`; nothing for the basic attack.
	 */
	static ACataclysmMinion* RaiseLichHusk(AActor* Player, const FVector& Aim, bool bBasicAttack);

	// ------------------------------------------------------------------ Grave Swap

	/**
	 * The minion a movement skill aimed at `Aim` trades places with: of `Self`'s followers it can see within `RangeCm`,
	 * not a placed machine, the one standing nearest the aimed point and within `GraveSwapAimToleranceCm` of it, for
	 * which both bodies fit in the other's place. False when `Self` does not hold Grave Swap or no such minion stands.
	 */
	static bool ChooseGraveSwapPartner(AActor* Self, const FVector& Aim, float RangeCm, AActor*& OutPartner,
									   FVector& OutSelfTo, FVector& OutPartnerTo);

	// ------------------------------------------------------------------ Shared Flesh

	/**
	 * Shared Flesh: split a hit `Defender` takes evenly between it and its living minions (not its placed machines).
	 * Each minion is sent its share from `Attacker`, through its own defences; the share the defender keeps is answered.
	 * `Damage` unchanged for a defender without the row, one with no minion, a tick, or no attacker.
	 */
	static float SplitWithMinions(const UAbilitySystemComponent* Defender, AActor* Attacker, float Damage,
								  bool bIsDamageOverTime);

	// ------------------------------------------------------------------ Strength in Numbers

	/**
	 * STRENGTH IN NUMBERS, the owner's Necromancer tree edit of 2026-12-21: "When you hit an enemy, each of your minions
	 * within 10 metres of it strikes it too, at most once a second each, for 25% of the damage of that minion's own hits.
	 * These strikes count as the minions' own hits and kills and never set off more of them."
	 *
	 * REMEMBERS THE ENEMY, AND THE MINIONS STRIKE WHEN THE FRAME'S TIMERS NEXT RUN (`StrikeWithYou`). A hit is announced
	 * before its damage is written to its target's health, so a strike dealt inside the announcement could kill an enemy
	 * the hit itself is about to kill, and the kill would be the minion's.
	 *
	 * Called by `ACataclysmPlayerCharacter::OnSomethingWasHit` for every hit that raises `hit_dealt`, a follower's under
	 * Conduit included, except one of these strikes (`FCataclysmHitNotice::bStrikeWithTheSummoner`).
	 */
	static void NoteYourHit(AActor* Commander, AActor* Struck);

	/**
	 * Have each of `Commander`'s minions that is rested, can act and is not fleeing strike the enemy nearest to it of those
	 * hit since this last ran, from where it stands. An enemy that has died since is not struck, and uses nobody's turn. A
	 * placed machine does not strike. A thrall deals its blow at once, as a minion does, with no swing.
	 */
	static void StrikeWithYou(AActor* Commander);

	// ------------------------------------------------------------------ Bone Armour

	/**
	 * BONE ARMOUR, the owner's Necromancer tree edit of 2026-12-21: "A hit of more than 10% of your maximum health, counted
	 * before your defences, is taken for you by your nearest minion within 6 metres that can. Each minion can do this once
	 * every 20 seconds, all of them together once every 4 seconds." The whole hit, as sent, goes from `Attacker` to that
	 * minion, which meets it with its own defences. A thrall, the Abomination and the Bone Colossus can; a placed machine
	 * cannot. Called by `UCataclysmVitalAttributeSet` for a hit and never a tick, after Interpose's roll, so a hit Interpose
	 * takes uses nobody's turn.
	 *
	 * @return what is left for `Defender`: nought when a minion took it, else `Damage`
	 */
	static float LeftAfterAMinionTakes(const UAbilitySystemComponent* Defender, AActor* Attacker, float Damage);

	// ------------------------------------------------------------------ Bound Bones

	/**
	 * BOUND BONES, the same edit: "Each hit one of your minions takes, up to that minion's maximum health, is divided among
	 * all your minions in proportion to their maximum health. Damage over time is not divided." So each of them loses the
	 * same share of its maximum health, before its own defences. Thralls and the two giants are among them, wherever they
	 * stand; placed machines are not.
	 *
	 * THE STRUCK MINION'S OWN PART IS ANSWERED, and the others' are sent when the frame's timers next run, all of the
	 * frame's hits together (`SendDividedHits`). An area attack on 45 husks is then 90 blows and not 45 times 45.
	 * `Damage` unchanged for what is nobody's minion, and for a commander who does not hold the row. Called by
	 * `UCataclysmVitalAttributeSet` for a hit that is not itself such a part, or a hit would be divided without end.
	 */
	static float OwnPartOfADividedHit(AActor* Struck, AActor* Attacker, float Damage);

	/** Send `Commander`'s minions their parts of the hits divided since it last ran. See `OwnPartOfADividedHit`. */
	static void SendDividedHits(AActor* Commander);

	// ------------------------------------------------------------------ Gathering Dark

	/**
	 * GATHERING DARK, the same edit: "Your Heavy skills start from you or from a minion of yours within 15 metres, whichever
	 * is nearest to where you aim, and do not detonate that minion." The minion of `User`'s that a skill of these tags aimed
	 * at `Aim` starts from, or null for one that starts from the user. The row's required tag keeps it to Heavy skills. The
	 * 15 metres are from the user; "nearest" is along the ground, and a tie is the user's. Thralls and the two giants are
	 * among the minions; placed machines are not. Asked by `UCataclysmSkillTemplate::ChooseWhereItStarts`, and by the press
	 * of a Heavy key an item turned into a gadget or a trap, which is put down where the skill would have started.
	 */
	static AActor* MinionASkillStartsFrom(AActor* User, const FGameplayTagContainer& SkillTags, const FVector& Aim);

	// ------------------------------------------------------------------ chance

	/** A roll from 0 to 100, or the pinned figure of `Cataclysm.NecromancerArmyRoll` when it is 0 or more. */
	static float Roll();
};
