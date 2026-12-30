// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Character/CataclysmCharacterBase.h"
// For the slot a skill gadget casts. Ruled 2026-10-16.
#include "AbilitySystem/CataclysmGameplayAbility.h"
// For the row a W8 trap holds whole, `SkillTrapOwnRow` (issue #2972, slice WS3). It includes nothing of this file's.
#include "AbilitySystem/CataclysmWeaponSkills.h"
#include "AbilitySystem/CataclysmStruckOnce.h"
#include "CataclysmMinion.generated.h"

struct FCataclysmHitDelivery;

class ACataclysmGroundZone;
class UCataclysmAbilitySystemComponent;
class UCataclysmVitalAttributeSet;
class UCataclysmSummonSkill;
class UStaticMeshComponent;

/**
 * A summoned imp: it chases the nearest enemy, hits it, and expires.
 *
 * A CHARACTER, WHICH IT WAS NOT. It used to be a bare AActor with an ability
 * system component and nothing else, and that had two consequences that were not
 * obvious from reading it. An AActor whose components are all non-scene
 * components gets no root component, and an actor with no root component reports
 * its location as the world origin however it was spawned -- so an imp searched
 * for targets around (0,0,0) rather than around itself. It also had no collision
 * of any kind, so nothing could find it: the class comment claimed it was "a
 * thing the world can damage and kill" and no sphere overlap could return it.
 * Both are fixed by it being a character, which brings a capsule. Issue #163.
 *
 * IT SHARES ITS BRAIN WITH A MONSTER. ACataclysmEnemyController possesses this
 * and ACataclysmEnemyCharacter alike; the only difference is which side it is
 * on and what its attacks are worth. Its side is copied from its summoner, so
 * everything the summoner is hostile to, it is hostile to.
 */
/** One extra bolt of a machine's shot: what its blow is multiplied by, against the main bolt's. Ballista's fan,
 * WAR-SPR-S-1, 2026-12-10. See `ACataclysmMinion::ExtraBoltsOfAShot`. */
struct FCataclysmMachineExtraBolt
{
	float DamageFactor = 1.0f;
};

/** WHAT A BLOW CARRIES FROM THE MOMENT IT WAS FIRED: the minion's own blow, with a scrap trap's multiplier and Bolted
 * Together's "more" as they stood then, and its critical strike chance and multiplier, in per cent. Everything else is
 * read when it lands, against the enemy it strikes. Ruled by the coordinating session 2026-12-10, replacing its earlier
 * "price everything at firing". See `ACataclysmMinion::BlowFiguresNow` and `PriceBlowAgainst`. */
struct FCataclysmMinionBlowFigures
{
	float OwnBlow = 0.0f;
	float CritChancePercent = 0.0f;
	float CritMultiplierPercent = 0.0f;
};

/** What a minion's charge (`ACataclysmMinion::BeginMinionCharge`) does to each enemy its body meets, once a charge. */
enum class ECataclysmMinionChargeLays : uint8
{
	/** The summoning skill's own named effects: Barrow Guard's Cripple (DTH-GS-U-4). */
	TheSummonsEffects,
	/** The minion's own blow, `DeliverBlowTo`: a Wailing Host shade's (DTH-GS-S-5). */
	ItsOwnBlow,
};

UCLASS()
class CATACLYSM_API ACataclysmMinion : public ACataclysmCharacterBase
{
	GENERATED_BODY()

public:
	ACataclysmMinion();

	/** ONLY AT ITS CAPSULE. What a minion wears is a picture that nothing finds, with bones or without (`FCataclysmMinionBodies`). */
	virtual bool BodyPartsCanBeStruck() const override { return false; }

	/**
	 * How far it can reach, in centimetres, when its type states nothing.
	 *
	 * A DEFAULT NOW, NOT THE ANSWER. Every minion type in
	 * `game/Data/MinionTypes.csv` states its own reach -- 2 m for an imp, 10 m
	 * for a bolt turret, 15 m for a ballista -- and `Spawn` applies it. This is
	 * what a minion spawned without naming a type gets. Issue #340 asked for
	 * this and issue #622 is what needed it.
	 */
	static constexpr float DefaultReachCm = 300.0f;

	/**
	 * How far it notices something to chase, in centimetres, when its type
	 * states nothing.
	 *
	 * A DEFAULT NOW, NOT THE ANSWER, for the same reason as the reach above:
	 * every minion type states its own, from 2 m for a spike trap to 15 m for a
	 * ballista. Fifteen metres remains the fallback because that is what issue
	 * #163 settled for an imp summoned across a room.
	 */
	static constexpr float DefaultNoticeRadiusCm = 1500.0f;

	/**
	 * Seconds between its attacks, when its type states nothing.
	 *
	 * THE COMMENT HERE USED TO CITE A RULE THE DESIGN HAS REVERSED. It said the
	 * design "states one attack per second for every minion in the game". Issue
	 * #209 reversed that: `docs/Cataclysm_GDD_v2.md` now states "Every minion
	 * type has its own stats. A minion is not a percentage of its summoner." The
	 * table gives five different intervals, from 1.0 s for a mote to 3.1 s for a
	 * spike trap, and `Spawn` applies them.
	 */
	static constexpr float DefaultAttackIntervalSeconds = 1.0f;

	/**
	 * WHAT A MINION'S BLOW NO LONGER TAKES FROM ITS SUMMONER. Issue #1515.
	 *
	 * A constant lived here until 2026-09-17: 30% of the summoner's weapon
	 * damage, which a minion with no type row dealt. Issue #209 had already
	 * made it a fallback rather than the rule, and the project owner then
	 * ruled the fallback itself a bug -- a minion's blow carries the minion's
	 * own numbers -- so it is gone. `AttackTarget` deals nothing without a
	 * type row, and `tools/generate_datatables.py` refuses a summoning row
	 * that names no minion type.
	 *
	 * THE ATTRIBUTE CHANNEL IS BUILT, the third of the three routes the
	 * design allows from a summoner to its minion. Issue #340.
	 * `game/Data/MinionScaling.csv` states it -- spirit for creatures,
	 * agility for machines, one percent of damage per point -- and
	 * `UCataclysmPlayerClassStats::ApplyTo` records each row as a tag-scoped
	 * increase on the summoner's `minion_damage` line, which `AttackTarget`
	 * and `Explode` read with this minion's type tags.
	 * `test_the_attribute_channel_is_built` in
	 * `tools/tests/test_minion_damage.py` keeps it from going back quietly.
	 */

	/**
	 * Put one in the world.
	 *
	 * @param Summoner       whose skill made it; its damage and its side are theirs
	 * @param Location       where it appears
	 * @param Lifetime       seconds before it goes away on its own
	 * @param bBurns         whether what it hits is set alight
	 * @param TypeName       a row of game/Data/MinionTypes.csv, such as "Ballista".
	 *                       Empty spawns one carrying the defaults above, which is
	 *                       what every caller did before issue #622
	 * @param HealthPercent  percent of its type's own health to give it, or 0 for
	 *                       that type's health unchanged. Iron Fortress states 150
	 */
	static ACataclysmMinion* Spawn(AActor* Summoner, const FVector& Location,
								   float Lifetime, bool bBurns,
								   const FString& TypeName = FString(),
								   float HealthPercent = 0.0f);

	/**
	 * WHAT THE PLAYER SUMMONS STRIKES FOR THE FIRST TIME WHEN IT HAS FINISHED RISING OR UNFOLDING, and its time begins then.
	 * Ruled by the coordinating session, 2026-12-23. Until then its brain neither walks nor strikes, a machine fires no volley,
	 * and no rule can order it to strike. ITS LIFE IS LONGER BY AS MUCH, so nothing is lost by it.
	 *
	 * These are the seconds for a row of game/Data/MinionTypes.csv: Death's four servants, the Ballista, the Bolt Turret and the
	 * Imp, which climbs out of the ground, and nought for every other type, which does not rise. A RULE'S HUSK OR IMP, one that
	 * `HasRisen` was told of, is up sooner. The bodies
	 * rise and unfold in the same seconds, and `Cataclysm.MinionBodies.ABodyIsUpWhenTheRuleSaysItIs` holds the two together.
	 */
	static float SecondsToRise(const FString& TypeName, bool bRaisedByARule = false);

	/** Whether it is still rising or unfolding. False for one put back by a save, which does not rise. */
	bool IsStillRising() const;

	/** World seconds from which it acts. */
	float ActsFromSeconds() const { return ActsFrom; }

	/** It rose by a rule, now: "Risen" is shown over it, and it is up as soon as one a rule raised is. */
	void HasRisen();

	/** It stands ready at once and its life is not longer for it, as one put back by a save. */
	void StandsReady();

	/**
	 * THE BLOW THAT PLACES IT FALLS ONLY IN SO MANY SECONDS, and it does nothing before: no machine shoots out of the bare floor while its player still
	 * swings the spear down on it. Ruled by the coordinating session, 2026-12-30. ON TOP OF its rising or unfolding, which begins with that blow; its life
	 * is longer by as much.
	 */
	void WaitsForTheBlow(float Seconds);

	/** Whether this skill row's own text says that what it places is ready at once: Iron Fortress's "fully armed immediately". */
	static bool RowPlacesItReady(FName SkillRow) { return SkillRow == FName(TEXT("War_Spear_Ultimate")); }

	/**
	 * The imported minion type table, or null with the reason logged.
	 *
	 * Loads the DataTable ASSET rather than the CSV, which is what makes it work
	 * in a packaged build: game/Data/ is reviewable output and is not cooked.
	 */
	static const UDataTable* LoadTypeTable();

	/** The row for a type name, or null when the table has no such row. */
	static const struct FCataclysmMinionTypeRow* FindType(const UDataTable* Table,
														  const FString& TypeName);

	/**
	 * The level a minion's own base figures are raised by when `Summoner` makes it: a player's character level, an
	 * enemy summoner's tier reference level, a minion summoner's own summoner's. What `Spawn` reads. Issue #2868: a
	 * thrall's figures are raised by the same level, its commander's, read the same way.
	 */
	static int32 LevelOfSummonerFor(const AActor* Summoner);

	/**
	 * One type row's health and damage per hit at a summoner level, before any minion modifier: `Base + PerLevel x
	 * Level`, the arithmetic `Spawn` raises a minion's own figures by. Issue #2868: a thrall's figures are a multiple of
	 * the Imp row's at its commander's level, so the two are read by the one function.
	 */
	static void TypeFiguresAtLevel(const struct FCataclysmMinionTypeRow& Type, int32 Level, float& OutHealth,
								   float& OutDamagePerHit);

	/**
	 * A type row's Tags column as tags, which `Spawn` gives a new minion as its
	 * `TypeTags`. Empty when the table has no such row. Issue #2787: a kind's
	 * reserve is asked with these BEFORE the spawn, because the pool must have
	 * room before anything is made, so they cannot be read off the minion.
	 */
	static FGameplayTagContainer TagsOfType(const FString& TypeName);

	/** Which row of the minion type table this one was made from. Empty if none. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Minion")
	FString TypeName;

	/**
	 * The order this one was spawned in, among every minion this process has
	 * made; a larger number is younger. Issue #1479.
	 *
	 * WHAT "THE OLDEST" MEANS ONCE TWO SOURCES SHARE ONE CAP. Summon Imp's list
	 * held its own imps in order, and a risen imp is in no skill's list, so
	 * `UCataclysmCommand::MinionsOfTypeCommandedBy` sorts by this. A spawn time
	 * would not do: two made in one frame share it, and every test makes its
	 * imps in one frame.
	 */
	int64 SpawnOrder = 0;

	/**
	 * What chooses among several bodies that fit it alike (`FCataclysmMinionBodies::For`): its `SpawnOrder` when it was FIRST made.
	 * A load makes it anew with another order and gives it this number back, so that it wears the body it wore.
	 */
	int64 BodyNumber = 0;

	/**
	 * World time this one rose from a cursed enemy's death, or a negative number
	 * if it never did. Issue #1479: the Ritualist's starting node raises "a
	 * lesser imp that fights for you" and the status line says "Risen" over it
	 * for `RisenLabelSeconds`.
	 */
	float RisenAtSeconds = -1.0f;

	/**
	 * Its type row's Tags, such as `Type.Minion, Type.Deployable,
	 * Minion.Machine`. Issue #1833, deployable Part 1. Empty for a minion with
	 * no type row.
	 *
	 * WHAT A SUMMONER'S ROW IS ASKED WITH, so a row scoped to `Type.Deployable`
	 * reaches a ballista and not an imp. Until this the type row's Tags column
	 * was imported and read by nothing, and every summoner lookup passed no tags.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Minion")
	FGameplayTagContainer TypeTags;

	/** Whether this minion is a placed machine: its type carries `Type.Deployable`. */
	bool IsDeployable() const;

	/**
	 * Whether this machine is a trap: a placed machine whose type also carries
	 * `Type.Trap`. Ruled 2026-10-07.
	 *
	 * ONLY THE TAG. The owner decided on 2026-10-07 that of the trap feature
	 * only the tag is added now, and the ruling of 2026-09-11, "traps are a
	 * separate feature, for later", holds for the rest. A trap does not arm,
	 * trigger, re-arm or expire differently. It swings as any machine does.
	 *
	 * WHAT READS IT: the two counts `traps_active` and `gadgets_active`, and the
	 * armour its blow ignores (`AttackTarget`). A minion carrying `Type.Trap`
	 * without `Type.Deployable` is not a trap; no type row is written that way.
	 */
	bool IsTrap() const;

	/**
	 * Whether this machine is a gadget: a placed machine that is not a trap. A Bolt Turret and a Ballista are; a
	 * Spike Trap, which carries `Type.Trap`, is a trap and not a gadget (ruled 2026-10-07).
	 *
	 * THE TEST THE COUNT `gadgets_active` MAKES, stated once so the two cannot differ:
	 * `UCataclysmAbilitySystemComponent::CurrentConditions` counts a gadget by calling this. Every behaviour a
	 * summoner's row gives "your gadgets" asks it too.
	 */
	bool IsGadget() const;

	/**
	 * The flag by which a summoner's gadgets choose the enemy with the most health. Ruled 2026-10-13 by the
	 * coordinating session under the owner's delegation, for "Your gadgets prioritize the highest HP enemy within
	 * their range instead of the nearest". A row sets it at a flat 1, scoped to `Type.Deployable`, and it is read
	 * as above nought. No gameplay attribute and no base.
	 */
	static const TCHAR* GadgetsTargetMostHealthStat;

	/**
	 * What one stat of this gadget's summoner stands at for this gadget, or nought.
	 *
	 * NOUGHT FOR EVERYTHING THAT IS NOT A GADGET, before the summoner is asked anything: an imp, a mote, a Spike
	 * Trap and a minion with no type row. So a row that says "your gadgets" reaches the Bolt Turret and the
	 * Ballista and nothing else, whatever tags the row requires.
	 *
	 * ASKED WITH THIS GADGET'S OWN TYPE TAGS, as `UCataclysmCommand::SummonerMultiplierFor` asks a multiplier, so
	 * a row scoped to `Type.Deployable` matches. `StatForSkill` and not a multiplier, because these stats are
	 * flat figures with no base: a flag at 1, or a number of seconds or a percent.
	 *
	 * NOUGHT FOR A SUMMONER WITH NO STAT LINE, which is every enemy summoner, and for a summoner that is gone.
	 */
	float SummonersGadgetStat(const TCHAR* Stat) const;

	/**
	 * THE WAR TREES' WINDOW 2 (2026-11-28), A GADGET'S OWN READINGS AND STATE. `FillGadgetReadings` writes this gadget's
	 * health share, its empowered and overclocked Fervour, the seconds since it fell below a quarter of its health and
	 * whether Jury Rigged saved it into `State`; its summoner's ability system calls it while this gadget's stat is asked.
	 */
	void FillGadgetReadings(struct FCataclysmStatConditions& State) const;

	/**
	 * Empower this gadget with `NominalFervour` (Overcharge): this gadget reserves it, less `gadget_empower_cost_less`,
	 * or nothing when `bFree`, while it stands (`UCataclysmCommand::HoldExtraReserve`), and counts the whole nominal
	 * figure (a judgement: the reserve is what Rapid Deployment lowers, not the bonus). Its maximum health and health
	 * are raised by `HealthPercentPerFervour` for each Fervour counted.
	 *
	 * RESERVED, NOT SPENT, since the Saboteur rework's slice (b), 2026-12-03 (the owner's ruling that nodes which drained
	 * or spent Fervour reserve it instead). WITH NO ROOM FOR THE RESERVE NOTHING IS EMPOWERED, and the gadget stands
	 * as placed (the coordinating session's ruling, as Steady Power's extra).
	 *
	 * Returns what was reserved; nought when nothing was empowered, or when it was free.
	 */
	float Empower(float NominalFervour, float HealthPercentPerFervour, bool bFree);

	/**
	 * Overclock this gadget with `NominalFervour`: reserved as `Empower` reserves, and counted whole at once in
	 * `OverclockFervourDrained`, so the attack speed it buys is there from the placing. Until slice (b) it was drained
	 * from the pool over 10 seconds and counted as it was drained. With no room, nothing is overclocked.
	 *
	 * Returns what was reserved, as `Empower` does.
	 */
	float BeginOverclock(float NominalFervour, bool bFree);

	/**
	 * What `Empower` and `BeginOverclock` reserve for `NominalFervour`, held on this gadget and named `Why` in the
	 * Fervour log: the figure less Rapid Deployment's `gadget_empower_cost_less`, never below nought, or nought when
	 * `bFree`. Returns what was reserved, or -1 when nothing could be: no figure, no summoner, or no room.
	 */
	float ReserveForEmpowerment(float NominalFervour, bool bFree, const TCHAR* Why);

	/**
	 * Jury Rigged's save, asked where a blow would destroy this gadget: when its summoner holds
	 * `gadget_survives_lethal_once` and it has not been saved this placing, it is now, and the blow leaves it 1 HP.
	 */
	bool TryJuryRig();

	/**
	 * Steady Power, "Each active gadget reserves 2 more Fervour while it stands" (the Saboteur rework's slice (b),
	 * 2026-12-03): this gadget holds its summoner's `gadget_extra_reserve` on top of its own reserve, when it fits.
	 * With no room it stands with its own reserve only. Called where a gadget is placed, after its own reserve is held
	 * and before `gadget_placed` is raised. Returns what was held.
	 */
	float HoldGadgetExtraReserve();

	/** The stats window 2 reads off the summoner for its gadgets, by name. */
	static const TCHAR* GadgetExtraReserveStat;
	static const TCHAR* GadgetEmpowerCostLessStat;
	static const TCHAR* GadgetEmpowerFreeEverySecondsStat;
	static const TCHAR* GadgetSurvivesLethalOnceStat;
	static const TCHAR* GadgetRegenPercentAboveHalfStat;
	static const TCHAR* GadgetIgnoreHitChanceStat;
	static const TCHAR* CoordinatedStrikeAllGadgetsStat;
	static const TCHAR* GadgetPowerSurgeStat;

	/**
	 * MECHANICAL FAMILIAR, "Your gadgets evade hits with your own evasion chance. A hit that one of them evades counts as one
	 * you evaded, no more than once a second" (the owner's approval of 2026-12-21, line 3). `gadgets_evade_with_your_evasion`
	 * above nought is held. See `EvaderOf` in CataclysmDamageCalculation.cpp, and
	 * `UCataclysmAbilitySystemComponent::NoteEvadedByAGadget`.
	 */
	static const TCHAR* GadgetsEvadeWithYourEvasionStat;

	/**
	 * The ability system of the player whose evasion meets a blow on this gadget, or null: for anything that is no gadget,
	 * for a player who does not hold the row, and for one who is gone or dead, as a dead summoner's armour and resistance
	 * reach no minion either (`InheritedDefencesOf`).
	 */
	class UCataclysmAbilitySystemComponent* PlayerItEvadesAs() const;

	/**
	 * THE ARMY OF ONE, "When one of your gadgets hits an enemy, you also strike the enemy nearest to you, within 10 metres,
	 * for 25% of that hit's damage, no more than once a second for each gadget. This strike sets off no other effect" (the
	 * owner's approval of 2026-12-21, line 4). `strike_with_gadgets_percent` is the per cent, flat; nought is no strike.
	 */
	static const TCHAR* StrikeWithGadgetsPercentStat;
	static constexpr float StrikeWithGadgetsReachCm = 1000.0f;
	static constexpr float StrikeWithGadgetsEverySeconds = 1.0f;

	/**
	 * A hit of this gadget's has landed on an enemy, struck for `Struck` (`FCataclysmDamageResult::Struck`): its player
	 * strikes the living enemy nearest to them for their share of it, through
	 * `UCataclysmAbilitySystemComponent::StrikeSettingOffNothing`. Called where a gadget's landed hit earns its player
	 * Fervour, for a machine's own blow and for the cast of an enchantment's gadget alike.
	 *
	 * THE SECOND IS THIS GADGET'S, and a gadget others are bolted onto is one gadget. IT STARTS ONLY WHEN THE PLAYER STRUCK:
	 * with no enemy within 10 metres of them the next hit may be answered at once. Returns whether the player struck. Const,
	 * with the time of the last strike `mutable`, because a cast's blow knows its gadget as const, as a trap's does.
	 */
	bool StrikeWithItsPlayer(float Struck) const;

	/** When this gadget's player last struck with it, in world seconds; below nought for never. */
	mutable double LastStruckWithItsPlayerAtSeconds = -1.0;

	/**
	 * COMBAT ENGINEER AT 5 POINTS, "Your gadgets' shots pass through walls" (the owner's approval of 2026-12-21, line 23).
	 * `gadget_shots_pass_through_walls` above nought is held. A gadget chose its enemy without looking for a wall before
	 * this too (`UCataclysmTargetCandidates::NearestHostile`), and since 2026-12-14 the wall stopped the bolt. Nobody's for a
	 * trap, an imp or a bone: `SummonersGadgetStat` answers for gadgets alone.
	 */
	static const TCHAR* GadgetShotsPassThroughWallsStat;
	bool ShotsPassThroughWalls() const;

	/**
	 * Redundant Systems: whether this gadget ignores the hit in hand, rolled against its summoner's
	 * `gadget_ignore_hit_chance` (the roll pinned by `Cataclysm.GadgetIgnoreRoll`). An ignored hit raises
	 * `gadget_ignored_hit` on the summoner, naming this gadget. Window 2 (2026-11-28).
	 */
	bool RollToIgnoreAHit();

	/**
	 * Power Surge (window 2): a charge every `PowerSurgeStackSeconds`, and at `PowerSurgeMostStacks` a discharge, on every
	 * gadget that has an attack (a Bolt Turret and a Ballista since 2026-12-21).
	 */
	static constexpr float PowerSurgeStackSeconds = 5.0f;
	static constexpr int32 PowerSurgeMostStacks = 5;
	static constexpr float PowerSurgeDischargeShare = 0.4f;
	float PowerSurgeSeconds = 0.0f;
	int32 PowerSurgeStacks = 0;

	/**
	 * THE TRAPS OF WINDOW 2 (2026-11-28), read off the player by name. Scattershot's chance to place a second trap
	 * (`trap_copy_on_place_chance`); Reinforced Housing's reserve for a trap it keeps, less a point's worth, and its
	 * "more" for each earlier trigger (`trap_reuse_fervour_cost`, `trap_reuse_fervour_cost_less`,
	 * `trap_reuse_more_percent`, at most `TrapReuseMostMorePercent`); Precision Placement's limit (`trap_most_active`);
	 * Concealed's stun (`trap_first_trigger_stun_seconds`, R20); and Calculated Chaos's drain for a trap placed with no room
	 * (`trap_unreserved_drain_per_second`). AND SINCE 2026-12-21 Overwhelming Presence's "more" for a trap the oldest ones
	 * made room for, which also says that they do (`trap_replaces_oldest_more_percent`). See `RoomForTraps`.
	 */
	static const TCHAR* TrapCopyOnPlaceChanceStat;
	static const TCHAR* TrapReuseFervourCostStat;
	static const TCHAR* TrapReuseFervourCostLessStat;
	static const TCHAR* TrapReuseMorePercentStat;
	static const TCHAR* TrapMostActiveStat;
	static const TCHAR* TrapFirstTriggerStunSecondsStat;
	static const TCHAR* TrapUnreservedDrainPerSecondStat;
	static const TCHAR* TrapReplacesOldestMorePercentStat;

	/**
	 * REINFORCED HOUSING, "Each earlier trigger gives it 20% more damage, up to 100% more" (the owner's approval of the
	 * Saboteur's changes, 2026-12-21, line 13): the earlier triggers ADD, and no more of them count past this many per cent.
	 * Read by `UCataclysmAbilitySystemComponent::TrapDamageNamingTrap`. Until then they multiplied without a limit.
	 */
	static constexpr float TrapReuseMostMorePercent = 100.0f;

	/** Scattershot's second trap lands this far from the first, a judgement of window 2. */
	static constexpr float ScattershotNearestCm = 150.0f;
	static constexpr float ScattershotFarthestCm = 300.0f;

	/** Placed by Calculated Chaos with no room: it reserves nothing, drains its player, and goes off at 0 Fervour. */
	bool bSkillTrapUnreserved = false;

	/**
	 * The per cent more this trap deals because the oldest traps made room for it as it was placed: Overwhelming Presence,
	 * "the new trap deals 50% more damage". Fixed at the placing (`FTrapRoom::MorePercent`), on every blow of its cast and
	 * the ground it leaves (`UCataclysmAbilitySystemComponent::TrapDamageNamingTrap`), a late one included, and on a spike
	 * trap's own blow (`BlowFiguresNow`). Nought for every other trap, a copy included.
	 */
	float MadeRoomMorePercent = 0.0f;

	/** Whether this trap is a copy (`PlaceSkillTrapCopy`), which its player did not place. */
	bool bIsATrapCopy = false;

	/** Calculated Chaos's drain for this trap's step, and, at 0 Fervour, every such trap of its player set off. */
	void StepUnreservedSkillTrap(float StepSeconds);

	/**
	 * THE READERS OF WINDOW 2'S PLAYER STATS, each asked where the behaviour runs and each measured by its probe in
	 * `CataclysmStatExemptionTests.cpp`: Precision Placement's limit, Scattershot's chance, Concealed's stun, Calculated
	 * Chaos's drain, Reinforced Housing's cost for a later triggering (-1 when not held, else the cost less the cut,
	 * never below nought), Coordinated Strike's every-gadget switch and Power Surge's switch. And Overwhelming Presence's
	 * "more" for a trap the oldest made room for, nought when it is not held (2026-12-21).
	 */
	static float TrapReplacesOldestMorePercentFor(const AActor* Player);
	static float TrapsMostActiveFor(const AActor* Player);
	static float ScattershotChanceFor(const AActor* Player);
	static float ConcealedStunSecondsFor(const AActor* Player);
	static float UnreservedTrapDrainPerSecondFor(const AActor* Player);
	static float ReinforcedHousingCostFor(const AActor* Player);
	static bool CoordinatedStrikeReachesEveryGadgetFor(const AActor* Player);
	static bool PowerSurgeFor(const AActor* Player);

	/** The fall below a quarter, Power Surge and Persistent Systems' regeneration, run by `GadgetStep`. */
	void StepGadgetReadings(float StepSeconds);

	/** Overcharge's Fervour. Of two gadgets bolted together the larger figure stays: see `AbsorbGadget`. */
	float EmpoweredFervour = 0.0f;
	/**
	 * Overclock's Fervour, reserved whole at the placing since slice (b); the name kept from when it was drained. The
	 * larger of two when bolted, as above.
	 */
	float OverclockFervourDrained = 0.0f;
	float FellBelowQuarterAtSeconds = -1.0f;
	bool bWasBelowQuarter = false;
	bool bJuryRigged = false;

	/**
	 * How far past its reach a body may measure and still be within it, in centimetres. A body placed at exactly
	 * the reach can measure a hair beyond it in floating point; this is far inside the 2 cm the brain already
	 * allows a creature in contact (`ACataclysmEnemyController::ContactToleranceCm`).
	 */
	static constexpr float ReachAllowanceCm = 0.01f;

	/**
	 * Every living character this minion is hostile to within its reach, nearest first.
	 *
	 * "WITHIN ITS REACH" IS THE BRAIN'S OWN MEASURE: the distance along the floor between the two actors, centre
	 * to centre, no more than `ReachCm`. `ACataclysmEnemyController::Think` attacks a target at that distance and
	 * walks toward one beyond it, and a gadget does not walk. The search itself is the sphere `AttackOnce` uses,
	 * which also finds a body whose edge reaches in while its centre is outside; those are dropped here, or a
	 * gadget could choose a target it then never fires at.
	 */
	TArray<AActor*> HostilesWithinReach() const;

	/**
	 * The enemy within this gadget's reach holding the most health now, or null. Null for everything that is not
	 * a gadget of a summoner holding `GadgetsTargetMostHealthStat`, and null when nothing is within reach.
	 *
	 * CURRENT HEALTH, AS A FIGURE AND NOT AS A SHARE, ruled 2026-10-13. Two holding the same: the nearer, a
	 * judgement of the writing session.
	 *
	 * CALLED BY `ACataclysmEnemyController::ChooseTarget` ON EVERY PASS, after the Quarry mark and before the
	 * search for the nearest, so the choice is made again each time the gadget picks a target.
	 */
	AActor* MostHealthWithinReach() const;

	/**
	 * Whether this minion's type row says `Furthest`, which today is the Ballista's alone. Read by `Spawn` from
	 * `FCataclysmMinionTypeRow::TargetMode`; anything else, an empty column included, is nearest, as every minion
	 * chose before the column was read. Issues #2397 and #1712.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Minion")
	bool bTargetsTheFurthest = false;

	/**
	 * How fast this minion's ordinary shot flies as a bolt, in centimetres a second, from its type row
	 * (`FCataclysmMinionTypeRow::BoltSpeedCmPerSecond`); nought for a blow that lands at once, which is every minion
	 * but the Ballista, the Bolt Turret and the Skeletal Mage. Ballista's fan (WAR-SPR-S-1), 2026-12-10; the Skeletal
	 * Mage, the first creature with one, 2026-12-16. Public so a test can set it on a hand-made minion.
	 */
	float BoltSpeedCmPerSecond = 0.0f;

	/**
	 * Whether this minion's type row states a threat of nought, which today is the Spike Trap's and the Skill Trap's.
	 * Read by `Spawn` from `FCataclysmMinionTypeRow::ThreatPercent`. While it is set, NO CREATURE'S SEARCH FOR THE
	 * NEAREST SEEKS THIS MINION: `UCataclysmTargetCandidates::NearestHostile` passes over it. Area blows still hurt it.
	 * The owner's decision of 2026-11-01, issue #2553: "Nearest; threat 0 untargeted".
	 *
	 * ONLY NOUGHT, AND NOT "LOW". A turret and a Ballista at 5 are sought by distance alone, as every minion was
	 * before; a threat above nought is read only by Behind the Veil (`UCataclysmCommand::MinionDrawingEnemyFrom`).
	 *
	 * FALSE FOR A MINION SUMMONED WITHOUT A TYPE, which has no row to state a threat, so it stays sought as before.
	 * Public so a test can clear it by hand for a control, as `bTargetsTheFurthest` is.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Minion")
	bool bDrawsNoAttention = false;

	/**
	 * The enemy within this minion's reach standing furthest from it, or null. Null for a minion whose row does not
	 * say `Furthest`, and null when nothing is within reach.
	 *
	 * "FURTHEST" IS MEASURED ON `HostilesWithinReach`, ruled 2026-10-27: centre to centre along the floor, within
	 * `ReachCm` as `minion_range` lengthened it, alive, and sight not asked. It is the measure the brain fires by, so
	 * the Ballista cannot choose a target it never fires at. NOT the candidates of the nearest search, which admits a
	 * body whose capsule edge reaches into its sphere while its centre stands beyond the reach. Two at the same
	 * distance: the earlier in that list.
	 *
	 * CALLED BY `ACataclysmEnemyController::ChooseTarget` ON EVERY PASS, after the taunt, the Quarry mark and the
	 * most-health row and before the search for the nearest.
	 */
	AActor* FurthestWithinReach() const;

	/**
	 * How many seconds apart a summoner's gadgets fire at every enemy within their reach. Ruled 2026-10-13 by the
	 * coordinating session under the owner's delegation, for "Gadgets fire at all enemies within range
	 * simultaneously once every 5-8 seconds". A row states it flat, scoped to `Type.Deployable`; nought or less is
	 * no such rule. No gameplay attribute and no base.
	 *
	 * THE ROW ROLLS DOWN: 5 is its best figure, by the owner's rule of 2026-10-05 that a better roll gives the
	 * better outcome.
	 */
	static const TCHAR* GadgetVolleyEverySecondsStat;

	/**
	 * The seconds between this gadget's volleys, or nought for none: the SHORTEST figure among its summoner's flat
	 * rows on `GadgetVolleyEverySecondsStat` that match this gadget's type tags.
	 *
	 * THE SHORTEST AND NOT THE SUM, ruled 2026-10-13. The stat pipeline adds flat rows together, which for two
	 * rows of 5 and 8 seconds would make a volley every 13; so this reads the rows themselves and not
	 * `StatForSkill`. A row that is not flat, or that states nought or less, is passed over. A condition on a row
	 * is judged with nothing known and so refused; the generator refuses such a row.
	 *
	 * NOT SHORTENED BY `minion_attack_speed`, ruled the same day: "Gadgets fire 20%-40% faster" is the time
	 * between a gadget's ordinary shots and is not read here.
	 *
	 * NOUGHT FOR EVERYTHING THAT IS NOT A GADGET, as `SummonersGadgetStat` is.
	 */
	float VolleyEverySeconds() const;

	/**
	 * What a gadget does because time passed. Called by `ACataclysmCharacterBase::RegenerationStep` for every
	 * character, every quarter of a second; it does nothing for a character that is not a minion, for a minion
	 * that is not a gadget, and for a dead one.
	 *
	 * THE VOLLEY'S CLOCK IS STEPPED HERE, AND IT IS THE GADGET'S OWN. THE FIRST VOLLEY COMES ON THE FIRST STEP
	 * THAT FINDS AN ENEMY WITHIN THE GADGET'S REACH, the coordinating session's judgement of 2026-10-13; after
	 * it, one each time the row's seconds have passed. The seconds run from the first volley and the beat is
	 * kept from it: the gadget's age is compared with the age at which the clock last came round, and a volley
	 * that fires late does not make the next one later. What was first built waited the row's whole seconds
	 * from the placing, under which a Bolt Turret, which stands 5 seconds, fired at most once as it left.
	 *
	 * A STEP THAT FINDS NOBODY WITHIN REACH BEFORE THE FIRST VOLLEY COSTS NOTHING: it fires nothing and starts
	 * no clock. A GADGET THAT CANNOT ACT, stunned or knocked down, DOES NOT LOSE ITS FIRST VOLLEY: it comes on
	 * the first step that finds an enemy within reach while the gadget can act. A gadget that comes to hold the
	 * row late is under the same rule.
	 *
	 * A VOLLEY CAN FIRE UP TO A QUARTER OF A SECOND LATE, because this is where the clock is looked at and this
	 * runs four times a second.
	 *
	 * AFTER THE FIRST, the clock does not wait for anything: a volley that comes round while the gadget cannot
	 * act is lost, and one that comes round with nobody within reach is fired at nobody.
	 *
	 * AND BEFORE THE VOLLEY, `StepNoDamageAndDrain`, since the layer that built it. `Spawn` also calls this once
	 * as it places a minion, so a gadget's first step is at an age of nought.
	 */
	static void GadgetStep(AActor* Character);

	/**
	 * Deal this minion's ordinary blow, `AttackTarget`, to every enemy within its reach, now. Each is a single
	 * blow that can be evaded, and each raises `deployable_hit`. No limit on how many. In addition to its
	 * ordinary fire: the brain's own time between shots is not read and not moved.
	 *
	 * AN ENEMY THAT DIES BEFORE ITS TURN IS PASSED OVER, and a gadget that dies part way through, to the
	 * retaliation its own blow provoked, strikes nobody after that.
	 *
	 * A GADGET THAT CASTS ONE OF ITS PLAYER'S SKILLS CASTS IT, AT FULL DAMAGE, AT EVERY ENEMY WITHIN THAT SKILL'S REACH, one
	 * cast for each enemy that no earlier cast of the same volley has struck; its own casting clock is not moved. AND AN
	 * ENEMY TAKES DAMAGE FROM ONLY ONE CAST OF A VOLLEY, the first whose blow lands on it (`FCataclysmVolley`): the shots
	 * of the others fly on through it, and their blasts and curses leave it out. Both ruled by the coordinating session on
	 * 2026-12-21; until then such a gadget dealt nothing in a volley, because its own blow is nought. No limit on how many
	 * enemies, because the sentence states none. A skill with no reach to aim by, a self buff among them, is not cast.
	 *
	 * THE ATTACKS BOLTED ONTO A GADGET FIRE AT EACH ENEMY TOO, as they do with its ordinary attack, and each keeps a record
	 * of its own, so two gadgets bolted together strike an enemy with both.
	 *
	 * A VOLLEY THAT CASTS A SKILL WAITS WHILE ITS PLAYER'S ABILITY LIST IS LOCKED and is fired as the activation that
	 * locked it ends: Phalanx Stance calls for its volley inside its own activation, where every cast is refused (#2472).
	 *
	 * @return how many attacks it made, one for each enemy fired at and none for an enemy an earlier cast had struck;
	 *         nought for a volley that waits
	 */
	int32 FireVolley();

	/**
	 * Whom a volley of this gadget is fired at, nearest first: everybody within its reach, or within its skill's reach for a
	 * gadget that casts one of its player's skills (`SkillGadgetReachCm`). Nobody for one whose skill has no reach to aim by
	 * or may not be cast by a gadget, so its volley's clock never starts. None behind a wall for a skill that strikes one
	 * enemy in turn.
	 */
	TArray<AActor*> VolleyTargets() const;

	/** Whether a volley of this gadget casts a skill of its player's: its own, or one bolted onto it. */
	bool VolleyCastsASkill() const;

	/**
	 * Which cast of a volley the use numbered `UseNumber`, now beginning and cast by this minion, is: of the volley it is
	 * casting for now, by that number; or, for a trap a cast of a volley placed, that same cast. No volley for every other
	 * use. Asked by `UCataclysmSkillTemplate::BeginANewUse`.
	 */
	FCataclysmCastOfAVolley CastOfAVolleyFor(int32 UseNumber) const;

	/** The volley whose cast is starting now, or null: set by `CastSlotSkillFromHere` for as long as the cast starts. */
	TSharedPtr<FCataclysmVolley> CastsVolley;

	/** For a trap a cast of a gadget's volley placed: that cast. Set by `UCataclysmSkillTemplate::PutInItsVolley`. */
	FCataclysmCastOfAVolley PlacedByACastOfAVolley;

	/**
	 * The second trap Scattershot placed beside this one, a trap that holds its own row (`PlaceRowTrap`), or null. The cast
	 * that placed this one placed it too, so `UCataclysmSkillTemplate::PutInItsVolley` puts both in the volley: "the traps
	 * of one volley share one record" (2026-12-21) holds for the second as well.
	 */
	TWeakObjectPtr<ACataclysmMinion> ScattershotsSecond;

	/** How many volleys it has fired. Read by tests. */
	int32 VolleysFired = 0;

	/** Whether it has fired its first volley. Until it has, its clock is not running. */
	bool bHasFiredAVolley = false;

	/** The age, in seconds since it was placed, at which its volley clock last came round. Nought until it has. */
	float LastVolleyAtAgeSeconds = 0.0f;

	/**
	 * The flag by which a summoner's gadgets cast a copy of the last skill their summoner used, at their own target,
	 * every `SecondsBetweenSkillCopies`. Ruled 2026-10-14: the owner's "the WHOLE skill is cast from the gadget (not
	 * hits only)", and the coordinating session's rulings on the enchantment session's plan, for "Gadgets copy the
	 * last skill you used and fire it at their target once every 2 seconds". A row sets it at a flat 1, scoped to
	 * `Type.Deployable`, and it is read through `SummonersGadgetStat` as above nought. No gameplay attribute and no
	 * base.
	 */
	static const TCHAR* GadgetsCopyYourLastSkillStat;

	/**
	 * The seconds between a gadget's copies. THE SENTENCE'S OWN 2, AS A FIGURE OF THE ENGINE AND NOT OF THE ROW: the
	 * row is a flag, flat 1 to 1, as the other gadget flags are, and the sentence states one figure and no range to
	 * roll. NOT SHORTENED BY "Gadgets fire faster", ruled: that is the time between a gadget's ordinary shots.
	 */
	static constexpr float SecondsBetweenSkillCopies = 2.0f;

	/**
	 * What this gadget's step does for the flag above. Called by `GadgetStep` after the drain and before the volley,
	 * every quarter of a second; nothing for a gadget whose summoner holds no such row, which is every gadget until
	 * the row is written, and nothing for anything that is not a gadget.
	 *
	 * THE CLOCK IS THE GADGET'S OWN, KEPT AS THE VOLLEY'S IS, by the gadget's age. Ruled 2026-10-14. THE FIRST COPY
	 * COMES ON THE FIRST STEP THAT CASTS ONE: a step that finds no target within reach, no skill on record or a
	 * gadget that cannot act casts nothing and starts no clock. After it, one copy each time 2 seconds have passed,
	 * the beat kept from the first, and a beat that comes round and casts nothing is passed over: the clock does not
	 * wait for it. IN ADDITION TO THE GADGET'S ORDINARY SHOT and to its volley; neither is read or moved.
	 *
	 * THE CLOCK STARTS ON A COPY THAT STARTED, and not on a step that only found a target and a record: a copy can
	 * still be refused, and the one `Spawn`'s own step asks for always is, because it runs inside the summoner's
	 * deploying skill, where the engine defers a grant. A judgement of the writing session; the option not taken
	 * started the clock on the step that found everything, which would have lost the first copy of every gadget.
	 *
	 * @return whether a copy started on this step
	 */
	bool StepSkillCopy();

	/**
	 * Cast one copy of the last skill this gadget's summoner used, now, at this gadget's target. Ruled 2026-10-14.
	 *
	 * THE CAST IS THE SUMMONER'S. The summoner's own row, granted to the summoner for one use by
	 * `UCataclysmTriggeredSkill::Trigger`, started FREE from this gadget's place and aimed at its target's location:
	 * the summoner's weapon, stats, rows, level and tags at the moment of the copy, and nothing run on this gadget's
	 * own ability system. Its hits are the summoner's, as a repeated cast's are. It costs nothing and waits for and
	 * starts no cooldown, and it sends no skill-used notice, so it raises no `skill_use` and no `attack_use`.
	 *
	 * THE TARGET IS THE ONE THIS GADGET'S BRAIN CHOOSES, `ACataclysmEnemyController::ChooseTarget`, while it stands
	 * within this gadget's reach AND THE SKILL REACHES IT FROM HERE; otherwise one the skill does reach, and none is no cast
	 * (`SkillCopyTargetFor`, 2026-12-23). THE SKILL IS THE SUMMONER'S RECORD,
	 * `UCataclysmAbilitySystemComponent::SkillGadgetsCopy`, the row AS IT WAS USED, cast whether or not the summoner
	 * still holds it: the coordinating session's ruling of 2026-10-14. So after a change of weapon the copy is the
	 * skill of the weapon held before, at the numbers of the weapon held now.
	 *
	 * @return whether a copy started. False, casting nothing, for anything that is not a gadget, for a gadget that
	 *         cannot act, for a summoner that is gone or dead, with no record or no target, and
	 *         when the skill refuses itself or the engine defers its grant.
	 */
	bool CopySummonersLastSkill();

	/**
	 * Cast `Skill` once from this gadget at its own target, free, at the whole of its damage: the cast
	 * `CopySummonersLastSkill` makes, for a skill handed over rather than the recorded one. Refused, as that cast is,
	 * for a gadget that cannot act, a summoner gone or dead, no target within reach, and a skill no row may cast again
	 * (`UCataclysmTriggeredSkill::RepeatsFromARow`). Magnum Opus (the War vow options' fourth slice, second half, V4b,
	 * 2026-11-25) calls it on the eldest gadget for each skill its summoner uses.
	 */
	bool CastSkillCopy(const FCataclysmWeaponSkill& Skill);

	/**
	 * Magnum Opus, V4b, 2026-11-25: "The gadget you have had standing longest uses every skill you use, at its own target
	 * and with your full damage. When it is gone, the next longest-standing takes its place." A flag on the summoner,
	 * flat 1, with no gameplay attribute, asked with no tags by `EldestGadgetCastsEverySkillFor`.
	 */
	static const TCHAR* EldestGadgetCastsEverySkillStat;

	/** Whether `Player` holds `EldestGadgetCastsEverySkillStat`. The one place the stat is read. */
	static bool EldestGadgetCastsEverySkillFor(const AActor* Player);

	/**
	 * The gadget `Player` has had standing longest: of every living gadget it commands, skill gadgets and War gadgets
	 * alike, the earliest placed (the lowest `SpawnOrder`, which moving a skill gadget does not change), or null. Ruled
	 * 2026-11-25 (Q10). The next longest-standing takes its place by itself when it is gone.
	 */
	static ACataclysmMinion* EldestGadgetOf(const AActor* Player);

	/** The enemy this gadget's brain has chosen, while it stands within this gadget's own reach, or null. */
	AActor* SkillCopyTarget() const;

	/**
	 * The enemy a copy of `Skill` is aimed at now, or null for no cast. Ruled 2026-12-23 by the coordinating session, "a
	 * gadget chooses only whom its skill reaches": its brain's choice where the skill reaches it from here, or else
	 * `EnemyToCastAt` of the skill's reach. Until then a sword's 2.5 m swing was copied at an enemy 15 m away.
	 */
	AActor* SkillCopyTargetFor(const FCataclysmWeaponSkill& Skill) const;

	/** Whom a skill of this reach is cast at from here: `MostHealthWithin` it, or else the nearest; null for nobody. */
	AActor* EnemyToCastAt(float SkillReachCm, bool bOnlyInSight) const;

	/** How many copies of its summoner's skill it has cast. Read by tests. */
	int32 SkillCopiesMade = 0;

	/** Whether it has cast its first copy. Until it has, its copy clock is not running. */
	bool bHasCopiedASkill = false;

	/** The age, in seconds since it was placed, at which its copy clock last came round. Nought until it has. */
	float LastSkillCopyAtAgeSeconds = 0.0f;

	/**
	 * THE SKILL GADGET. Ruled 2026-10-16 by the coordinating session (S1-S14), for the four rows "Your heavy attack /
	 * special ability / support ability / ultimate ability is converted into a deployable gadget that fires (or
	 * activates) your ... once per ... cooldown ... Scales off gadget damage." The owner's words: pressing a converted
	 * slot's key PLACES its gadget where the player stands, and the player no longer casts that skill. One gadget per
	 * slot, a new press moving it, was the rule until V5g (2026-11-25): a press now places another while the pool can
	 * hold it, and with no room moves every gadget (`UCataclysmAbilitySystemComponent::PressOfASkillGadgetSlot`).
	 *
	 * A GADGET OF ITS OWN TYPE ROW, `SkillGadgetTypeName`, as many to a slot as the pool holds. It has no lifespan: the floor
	 * being cleared destroys it as every deployable is destroyed (`UCataclysmFloorContents::ClearTheFloor`), and it
	 * can be struck and killed as any gadget can. EVERY OTHER GADGET ROW REACHES IT, because it is a gadget (S9).
	 *
	 * WHICH SLOT IT IS RECORDED HERE AND ON ITS PLAYER'S ABILITY SYSTEM, keyed by slot, so the basic attack's gadget
	 * of the second stack is one more key and not another field. Nothing here assumes the basic slot cannot be one.
	 */
	static const TCHAR* SkillGadgetTypeName;

	/**
	 * How near the player must stand to a support gadget for its self buff to be granted, in centimetres: 8 m. S13,
	 * a number under the owner's delegation of unstated numbers. Measured along the floor, gadget to player.
	 */
	static constexpr float SkillGadgetSelfBuffReachCm = 800.0f;

	/**
	 * The Fervour one skill gadget reserves while it stands, before Crowned. Issue #2787, a number under the owner's
	 * delegation of unstated numbers: half a thrall's 30, because it stands as long as a thrall does (until the floor
	 * is cleared or it is killed) but stays where it was put and casts one skill. Each gadget placed reserves it; a press
	 * with no room for another moves every gadget (V5g) and reserves nothing more.
	 */
	static constexpr float SkillGadgetFervourReserve = 15.0f;

	/**
	 * What a skill gadget for `Player`'s `Slot` reserves: `SkillGadgetFervourReserve` times the cost factor of the
	 * level of the skill in that slot (`UCataclysmSkillLevels::CostFactorOfSlot`), then the commander's reductions
	 * (`UCataclysmCommand::ReserveFor`). Issue #2802: the slot's skill makes the gadget, so its level lowers the
	 * reserve as a summon's level lowers its minions'. Asked at the placing and again when that skill levels.
	 */
	static float SkillGadgetReserveFor(const AActor* Player, ECataclysmAbilitySlot Slot);

	/**
	 * Place a skill gadget for `Player`'s `Slot` at `Location`, or null with the reason logged.
	 *
	 * NULL, AND NOTHING LEFT STANDING, WHEN THE TYPE ROW IS MISSING: `Spawn` would otherwise make a minion carrying
	 * the defaults, which is no gadget and would expire, walk and fight. The row is the enchantment session's to
	 * author, so an older DataTable asset is the one way to reach this.
	 */
	static ACataclysmMinion* PlaceSkillGadget(AActor* Player, ECataclysmAbilitySlot Slot, const FVector& Location);

	/** Which of its player's slots this gadget casts, or `None` for every minion that is not a skill gadget. */
	ECataclysmAbilitySlot SkillGadgetSlot = ECataclysmAbilitySlot::None;

	/** Whether this is a skill gadget: a gadget placed for a slot. */
	bool IsSkillGadget() const;

	/**
	 * Move this gadget to `Location`, as a press with no room for another does (V5g, ruled G7: the old skill-gadget move,
	 * generalised to any gadget). ITS HEALTH AND ITS CLOCK ARE KEPT, so pressing again and again cannot force a cast;
	 * nothing is destroyed and no `gadget_destroyed` is raised. A skill gadget's standing-still clock starts again.
	 */
	void MoveGadgetTo(const FVector& Location);

	/**
	 * THE GADGET RULE, V5g, 2026-11-25 (the owner's second message and rulings G1, G2, G7): when a gadget press has no room
	 * for another gadget's reserve, EVERY gadget `Player` commands moves to `Point`, skill gadgets and War machines alike,
	 * and nothing new is placed. Traps never move. Keyed on what a machine is (`IsGadget`, `DevicesOf`), never on a
	 * machine by name, so a gadget of any damage type moves the same way.
	 *
	 * WHERE THEY LAND (G2): one gadget on `Point`; two or more on a ring of `GadgetMoveRingRadiusCm` around it, in placing
	 * order, the first due east of the point and the rest at equal angles. Returns how many moved.
	 */
	static int32 MoveEveryGadgetOf(AActor* Player, const FVector& Point);

	/**
	 * Move every gadget `Player` commands EXCEPT `Placed` to a ring of `GadgetMoveRingRadiusCm` around `Placed`, in placing
	 * order, the first due east: Forward Operating Base's "When you deploy a gadget, all other active gadgets are pulled to
	 * the most recent gadget" (the War trees' window 2, 2026-11-28). Each keeps its health and clock, as a move does.
	 * Returns how many moved.
	 */
	static int32 PullOtherGadgetsTo(AActor* Player, ACataclysmMinion* Placed);

	/** The ring moved gadgets land on, in centimetres from the point. Ruled G2. */
	static constexpr float GadgetMoveRingRadiusCm = 150.0f;

	/** Whether a machine of the minion type `TypeName` is a gadget: deployable and not a trap, read off its type's tags. */
	static bool TypeIsAGadget(const FString& TypeName);

	/** Seconds since this skill gadget was placed or last moved; its own measure of standing still. */
	float SecondsSinceSkillGadgetPlaced() const;

	/**
	 * The row of the skill this gadget casts: what its player holds in its slot NOW, copied into `Out`, so a change
	 * of weapon changes what the gadget casts. False for a player holding nothing in the slot.
	 */
	bool SkillGadgetsSkill(FCataclysmWeaponSkill& Out) const;

	/**
	 * The seconds between this gadget's casts of `Skill` (S2, S3): the row's own cooldown when it states one, else
	 * its slot table's, through `UCataclysmGameplayAbility::CooldownAfterReduction` with the skill's tags, then
	 * shortened by the player's `minion_attack_speed` rows that reach this gadget, as an interval is shortened:
	 * divided by one plus the increases. NEVER `GetBaseCooldown`, whose Mana Weaver nought must not reach it.
	 * FOR THE BASIC ATTACK, the player's swing interval in place of the cooldown, and nought for "never" (stack 2).
	 * FOR A SKILL WITH NO COOLDOWN, a Heavy since 2026-12-16, the player's swing with the skill's tags times its Use
	 * Time: "once per heavy attack use time" (Enchantments Positive row 68). An aura's nought stays "never".
	 */
	float SkillGadgetSecondsBetweenCasts(const FCataclysmWeaponSkill& Skill) const;

	/**
	 * How far from this gadget `Skill` is sure to reach, in centimetres (S4), as `AsThisGadgetCasts` gives it: a Strike's
	 * radius or the length of its line, a Projectile's or a Debuff's range, less what shortens it for the player
	 * (`UCataclysmSkillTemplate::SurelyReachesCm`). Nought for a shape with no reach to aim by. ASKED WITH THE PLAYER'S OWN
	 * ROW, never with what `AsThisGadgetCasts` answered, which is lengthened already.
	 */
	float SkillGadgetReachCm(const FCataclysmWeaponSkill& Skill) const;

	/** Whether `Skill` cast from here is sure to reach `Enemy`, along the floor. */
	bool SkillGadgetReaches(const FCataclysmWeaponSkill& Skill, const AActor* Enemy) const;

	/**
	 * `AsADeviceCasts`, and as much longer as the player's `minion_range` rows that reach this gadget say ("Gadgets have
	 * 20%-40% increased attack range"). Ruled 2026-12-23: more attack range lengthens the reach of the skill a gadget casts.
	 */
	FCataclysmWeaponSkill AsThisGadgetCasts(const FCataclysmWeaponSkill& Skill) const;

	/** Make a strike cast from here reach at least this far (`FCataclysmSkillShapeParams::LeastReachCm`). Not a line. */
	static void ReachAtLeast(FCataclysmWeaponSkill& Skill, float ReachCm);

	/**
	 * `Skill` as a trap, a gadget or a Tyrant's Minion casts it. The same row for every skill but the Ultimates that hold or
	 * move their user, which none of them could cast until 2026-12-23:
	 *
	 * - A SPIN that is a channel (Pyroclasm, Annihilator, Pandemic) is cast without `Type.Channel`, so the player does not
	 *   count as channelling. It strikes round the place it is cast from.
	 * - A FLICKER (Everywhere at Once, Danse Macabre) moves nobody: a Strike that hits the enemies within the flicker's range
	 *   one after another, as often and as long. A death adds no time to it.
	 * - A CHARGE (Pale Rider) moves nobody: one Strike along the line it would have run, for the Ultimate slot's own figure.
	 *
	 * A copy that strikes many times deals the slot's figure in all: `UCataclysmSkillTemplate::ShareWhenMadeForItsUser`.
	 *
	 * AND ECHO, the one Special that leaves a mark to return to (2026-12-23): the burst of its image alone, a Strike round the
	 * place it is cast from with the image's burning ground. Nobody returns to anything. Its skill enchantments do nothing for
	 * it, for the reason below.
	 *
	 * THREE SKILL ENCHANTMENTS DO NOTHING FOR SUCH A COPY, because only a movement skill reads them and a copy moves nobody:
	 * `flicker_arrives_nearest_aim`, `movement_arrival_brings_a_minion` and `charge_extends_per_kill_metres`.
	 */
	static FCataclysmWeaponSkill AsADeviceCasts(const FCataclysmWeaponSkill& Skill);

	/**
	 * Whether no item turns this skill into a trap or a gadget: Trade Places and Under Its Skin, whose whole effect is where
	 * the player themself is put. The press casts them as always and the item's text says so. Ruled 2026-12-23. Asked of the
	 * skill a slot holds by `UCataclysmAbilitySystemComponent::SlotIsASkillGadget` and `SlotIsASkillTrap`.
	 */
	static bool StaysAnOrdinarySkill(const FCataclysmWeaponSkill& Skill);

	//~ Specials as auras. The owner, 2026-12-23: "Maybe for specials that get turned into traps/gadgets they become more of an
	//~ aura on that gadget?" Ruled the same day by the coordinating session. Path of Exile's Rejuvenation Totem is the form's
	//~ source: a totem with an aura round it for its owner.
	//~
	//~ A GADGET holds three skills as an aura for as long as it stands (`HeldAsAnAura`):
	//~ - ECHO: a burning image of the player stands there and the ground round it burns, 3 m. Each second the ground deals what
	//~   one use of Echo deals in all, its burst and its ground's four seconds, divided by the seconds between two uses.
	//~ - SLIPSTREAM and UNBROKEN: the player has the buff while they are within 8 m, and loses it when they leave. Unbroken's
	//~   5% a second then stops at what a whole use of the skill gives, and a step costs nothing.
	//~ TOUCH OFF is cast once in each of the gadget's intervals, when an enemy burns within its reach, which is drawn.
	//~
	//~ A TRAP goes off once: Echo's burst on the enemy that set it off, Touch Off at a burning enemy alone, and the two buffs
	//~ for their 8 and 10 seconds wherever the player is.

	/** Whether a gadget holds this skill as an aura round itself in place of casting it by its clock. */
	static bool HeldAsAnAura(const FCataclysmWeaponSkill& Skill);

	/** `Skill`, one of those, as this gadget holds it: Echo's ground alone, or the buff with no end of its own. */
	FCataclysmWeaponSkill AsItsAura(const FCataclysmWeaponSkill& Skill) const;

	/** Whether this gadget holds `Who`, its player, in its aura of the skill `SkillRow` now. */
	bool HoldsInItsAura(const AActor* Who, FName SkillRow) const;

	/** The patch an aura's use just laid, which goes on where the one before it was. Called by that use. */
	void TakeItsAurasGround(ACataclysmGroundZone* Laid);

	/** The ground of its aura, the image of its player, and the ring that shows how far a reach of 8 m goes. Read by tests. */
	TWeakObjectPtr<ACataclysmGroundZone> AurasGround;
	TWeakObjectPtr<class ACataclysmRecallMarker> AurasImage;
	TWeakObjectPtr<class ACataclysmTelegraphMarker> AurasRing;

	/** What its damage type draws in place of that ring (`ECataclysmVisualMoment::DeviceHolds`), and whether it was begun. Read by tests. */
	TArray<TWeakObjectPtr<UObject>> AurasLooks;
	bool bAurasLooksBegun = false;

	/** The skill they were made for: with another in the slot they are taken away and made anew. */
	FName AurasRow;

	/** How long a patch outlasts the gadget's interval, so the ground never lies bare between two of them. */
	static constexpr float AurasGroundOverlapSeconds = 0.5f;

	/** How far a gadget may move before the ground of its aura is laid again under it. */
	static constexpr float AurasGroundFollowsAtCm = 100.0f;

	/**
	 * Whether a skill gadget may ever cast `Skill`, as `AsADeviceCasts` gives it: it has a shape (S10), and the rule a row
	 * repeats a skill by lets it through, LESS THAT RULE'S REFUSAL OF A SELF BUFF, for this caller only (S13), and since
	 * 2026-12-23 OF A `Requires`, which the copy meets round the place it is cast from. So a movement skill that is no
	 * Ultimate and not Echo, an aura, a summon or deployable, a held skill, a planted weapon and a health cost are left out, as
	 * `UCataclysmTriggeredSkill::RepeatsFromARow` leaves them out. The skill bar asks it to say "casts nothing".
	 */
	static bool SkillGadgetMayCast(const FCataclysmWeaponSkill& Skill);

	/**
	 * What this gadget does for its slot on its step, called by `GadgetStep` after the copy and before the volley.
	 * Nothing for a minion that is not a skill gadget.
	 *
	 * ONCE PER ITS CLOCK, AS A COOLDOWN RUNS: the first cast on the first step that casts one, and each later cast on
	 * the first step at least `SkillGadgetSecondsBetweenCasts` after the last that started. A step that casts nothing,
	 * for want of a target or of a living player, starts nothing and waits. A CAST CAN COME UP TO A QUARTER OF A
	 * SECOND LATE, because this is where the clock is looked at and this runs four times a second.
	 * THE BASIC ATTACK'S GADGET KEEPS ITS BEAT INSTEAD, and never casts on an interval of nought (stack 2, below).
	 *
	 * @return whether a cast started on this step
	 */
	bool StepSkillGadget();

	/**
	 * Cast the player's skill of this gadget's slot once, now, from this gadget's place. S1, S4, S5, S10, S11, S13.
	 *
	 * A FREE START, `UCataclysmTriggeredSkill::Trigger` with this gadget as the actor cast by, of the player's own
	 * row with `Type.Deployable` added to its tags, so the rows that raise gadget damage reach it. A SELF BUFF is
	 * granted to the player while the player stands within `SkillGadgetSelfBuffReachCm`, and not while one this
	 * gadget granted still runs; EVERY OTHER SHAPE is aimed at the nearest enemy within `SkillGadgetReachCm`, or at
	 * `MostHealthWithin` that reach when the player holds the highest-health row (stack 2).
	 *
	 * @return whether it started. False, casting nothing, for a gadget that cannot act, a player gone or dead, a
	 *         slot holding no skill or a shapeless one, a skill no row may cast (a movement skill, a summon, a held
	 *         or channelled skill, one with a health cost), no target, or the skill refusing itself
	 *         (a lock of its slot).
	 *
	 * @param bEvenForADeadPlayer  true for the one cast a player's death makes (`FireForItsSummonersDeath`): a dead
	 *        player is then not refused, and every other refusal stands. False, the default, for the clock's cast.
	 * @param AimedAt  since traps layer 6, the enemy a trap's row names (`FireSkillGadgetAtTrapEnemy`): aimed at it where
	 *        the skill reaches it from here (2026-12-23; until then at any distance). Null, the default, is the clock's own
	 *        choice above.
	 * @param ShotDamageMultiplier  since traps layer 6, a "more" on the whole of this one cast, the free start's damage
	 *        share (`UCataclysmTriggeredSkill::Trigger`). One, the default, is the whole of its damage.
	 * @param OfAVolley  since 2026-12-21, the records of the volley this cast is one of (`FireVolley`): this gadget's own
	 *        cast is noted in the first, and each attack bolted onto it in its own. Null, the default, for every other cast.
	 */
	bool CastPlayersSkillFromHere(bool bEvenForADeadPlayer = false, AActor* AimedAt = nullptr,
								  float ShotDamageMultiplier = 1.0f,
								  const FCataclysmVolleyRecords* OfAVolley = nullptr);

	/**
	 * The part of `CastPlayersSkillFromHere` after its own refusals, for any `Slot`: the slot must still be converted
	 * into a gadget, and it casts the skill the player holds in it, from here. Out of that function for Bolted Together
	 * (V5c), whose bolted gadget casts every slot it holds. Counts nothing and fires no bolted attack.
	 *
	 * AS A CAST OF `OfAVolley`, WHEN GIVEN (2026-12-21): refused at an enemy an earlier cast of that volley struck.
	 *
	 * NOT AT AN `AimedAt` THE SKILL DOES NOT REACH FROM HERE (2026-12-23), nor, for a skill that strikes one enemy in turn, at
	 * one a wall hides: it chooses one it can strike, or casts nothing when there is none or when it is a volley's. A scrap
	 * trap's cast is left as it is, and reaches as far as its trigger radius.
	 */
	bool CastSlotSkillFromHere(ECataclysmAbilitySlot Slot, bool bEvenForADeadPlayer, AActor* AimedAt,
							   float ShotDamageMultiplier, const TSharedPtr<FCataclysmVolley>& OfAVolley = nullptr);

	/**
	 * A PLAYER'S DEATH FIRES ITS GADGETS. Ruled 2026-10-19 by the coordinating session (C1-C5), for "When you die, all
	 * your active traps and gadgets immediately trigger simultaneously": the gadget half, reached by the row action
	 * `gadgets_cast_now` on `player_death` (`UCataclysmAbilitySystemComponent::GadgetsCastNowAction`). The trap half
	 * is not built, and joins when traps are. SINCE TRAPS LAYER 5 (2026-10-22) THE TRAP HALF IS BUILT, as
	 * `trigger_traps_nearby` on `player_death` (`UCataclysmAbilitySystemComponent::TriggerTrapsNearbyAction`).
	 * SINCE ISSUE #3201 (2026-12-09) the row is "When your health falls below 25%, all your active traps and gadgets
	 * immediately trigger. (1 minute cd)", and both halves hang on `health_falls_below` at 25 with a trigger cooldown
	 * of 60 seconds. This is still the call that fires them, `Dying` being the player whose health fell, alive or, after
	 * a killing blow from above the line, already dead.
	 *
	 * EVERY SKILL GADGET `Dying` COMMANDS, TAKEN ONCE, FIRES ONCE, ALL INSIDE THIS ONE CALL (C3): `UCataclysmCommand::
	 * ThingsCommandedBy`, which leaves out the dead, less every minion that is not a skill gadget (an imp, a mote, a
	 * trap, and War's gadgets, which this action does not fire, by the no-War mandate: ruled 2026-10-19, J2).
	 * WHAT A DEATH LEAVES STANDING: everything, when `player_death` is raised. The skill gadget stays and casts nothing by
	 * its clock while the player is dead (S11 of 2026-10-16); inside a dungeon of the empire the respawn's leaving of the
	 * dungeon ends everything the player commands (`ACataclysmDungeonGameMode::EndEveryPlayersFollowers`).
	 *
	 * @return how many gadgets fired
	 */
	static int32 FireEveryGadgetAtTheDeathOf(AActor* Dying);

	/**
	 * Fire this gadget once, now, for its summoner's death. See `FireEveryGadgetAtTheDeathOf`.
	 *
	 * A SKILL GADGET CASTS ITS PLAYER'S SKILL ONCE (C2) by the path its clock casts by, `CastPlayersSkillFromHere`,
	 * less only that path's refusal of a dead player: at the target its clock would choose, at the whole of its damage,
	 * with every other refusal standing (no target within its reach, a slot no longer converted, a shapeless skill, a
	 * lock). ITS CLOCK IS LEFT AS IT WAS (C4): `bSkillGadgetHasCast` and `LastSkillGadgetCastAtAgeSeconds` are not
	 * touched, so the death cast is one more and moves no later cast.
	 *
	 * NOTHING for a minion that is not a skill gadget (War's gadgets included, J2), a dead one or one that cannot act.
	 *
	 * @return whether it fired
	 */
	bool FireForItsSummonersDeath();

	/** How many casts it has made for its summoner's death. Read by tests. Each is counted in `SkillGadgetCastsMade` too. */
	int32 SkillGadgetDeathCastsMade = 0;

	/** Seconds until this gadget may cast again and the length of its clock, both nought before its first cast. */
	void SkillGadgetClock(float& OutRemaining, float& OutDuration) const;

	/**
	 * The skill gadget whose cast `Skill` is, or null: the template's `FreeRepeatCastBy`, when that is a skill
	 * gadget. A gadget's copy of its summoner's last skill is not one. Read by the overload taking a delivery, below,
	 * which `UCataclysmSkillEffects::ApplyHit` calls, and by `UCataclysmSkillTemplate::LeaveZoneAlong` (stack 2).
	 */
	static const ACataclysmMinion* SkillGadgetCasting(const class UGameplayAbility* Skill);

	/** How many casts it has made for its slot. Read by tests. */
	int32 SkillGadgetCastsMade = 0;

	/** Whether it has cast for its slot. Until it has, its clock is not running. */
	bool bSkillGadgetHasCast = false;

	/** Its age when its last cast for its slot started. */
	float LastSkillGadgetCastAtAgeSeconds = 0.0f;

	/** World time at which it was placed or last moved. */
	float SkillGadgetPlacedAtSeconds = 0.0f;

	/**
	 * SKILL GADGETS, STACK 2. Ruled 2026-10-16 by the coordinating session ("Stack 2 rulings", items 1-7 and P1-P9),
	 * for "Your basic attack is converted into a deployable gadget that fires your basic attack at the nearest enemy
	 * within range, once per basic attack cooldown. Scales off gadget damage."
	 *
	 * THE BASIC ATTACK'S GADGET is the same skill gadget, for `ECataclysmAbilitySlot::BasicAttack`: placed by a left
	 * click on an enemy (`ACataclysmPlayerController::PressOnAnEnemy`), and cast by `StepSkillGadget`. Two things
	 * differ from the keyed slots. ITS CLOCK IS THE PLAYER'S SWING INTERVAL, `UCataclysmBasicAttack::
	 * SecondsBetweenSwingsFor`, shortened by "Gadgets fire 20%-40% faster" (`SkillGadgetSecondsBetweenCasts`); an
	 * interval of nought or less, which is "never swing", NEVER CASTS. AND IT KEEPS ITS BEAT (P1): each cast after the
	 * first is due one interval after the last one was DUE, not after the step that made it, and a beat more than one
	 * interval behind is brought to now. So the average rate is the interval's, though the step that looks at the
	 * clock runs four times a second. IT CANNOT CAST MORE THAN FOUR TIMES A SECOND, whatever the interval: the step
	 * is a quarter of a second and casts once at most. A step that casts nothing, for want of a target, moves nothing,
	 * as the keyed clock waits. The keyed slots' clock is unchanged.
	 */

	/**
	 * Every living character this minion is hostile to within `Reach` of it, nearest first, by the brain's measure
	 * along the floor: `HostilesWithinReach` for any reach. Stack 2, item 4: a skill gadget aims by its skill's reach
	 * and not by its type row's.
	 */
	TArray<AActor*> HostilesWithin(float Reach) const;

	/** Those of `HostilesWithin` no wall hides from here: whom a cast of a skill that strikes one enemy in turn can strike. */
	TArray<AActor*> HostilesInSightWithin(float Reach) const;

	/**
	 * The enemy within `Reach` holding the most health now, or null: `MostHealthWithinReach` for any reach. Null for
	 * everything that is not a gadget of a summoner holding `GadgetsTargetMostHealthStat`. CURRENT HEALTH, AS A
	 * FIGURE, and of two holding the same the nearer, as there. `CastPlayersSkillFromHere` aims at it first, by the
	 * skill's reach, so "Your gadgets prioritize the highest HP enemy within their range instead of the nearest"
	 * reaches a skill gadget's cast (stack 1's judgement f, reversed). With `bOnlyInSight`, of those no wall hides.
	 */
	AActor* MostHealthWithin(float Reach, bool bOnlyInSight = false) const;

	/**
	 * The skill gadget whose cast `Delivery` is a blow of, or null. THE GADGET THE DELIVERY CARRIES FIRST,
	 * `FCataclysmHitDelivery::CastBy`, when that is a skill gadget; ELSE the delivery's skill, as the overload above
	 * reads it. Stack 2, item 3: a blow that lands after its one-use grant has ended (the last axes of a rack, a
	 * buried axe's later leap, anything in flight when its use is cancelled) has lost its skill, because the grant's
	 * end clears `FreeRepeatCastBy` and the engine marks the instance for removal, so only what it carries can say.
	 * A GADGET DESTROYED BEFORE ITS BLOW LANDS is no gadget, and the blow is priced as the player's.
	 * Read by `UCataclysmSkillEffects::ApplyHit`.
	 */
	static const ACataclysmMinion* SkillGadgetCasting(const struct FCataclysmHitDelivery& Delivery);

	/**
	 * The flag by which a summoner's gadget that kills an enemy with a blow of its own strikes once more. Ruled
	 * 2026-10-13 by the coordinating session under the owner's delegation, for "When a gadget kills an enemy, it
	 * fires an additional burst at the nearest enemy within its range". A row sets it at a flat 1, scoped to
	 * `Type.Deployable`, and it is read as above nought. No gameplay attribute and no base.
	 *
	 * READ AT THE END OF `AttackTarget`, WHICH IS WHERE THE BURST IS. The burst is one ordinary blow, at once, at
	 * the nearest enemy within the gadget's reach, or nothing if there is none. It is `AttackTarget` again, so a
	 * kill by a burst fires another.
	 *
	 * WHAT COUNTS AS THE GADGET'S KILL: a blow dealt by `AttackTarget` that reached the enemy's health and left
	 * it dead, where the record of the last blow on that enemy names this gadget as what dealt it and is not a
	 * tick. That is the gadget's ordinary shot, a blow of a volley and a burst. It is not a burn the gadget set,
	 * which is a tick; not its death explosion, which is not `AttackTarget`; and not a row its hit fired, which
	 * the summoner deals. Under Conduit the kill is credited to the summoner and the record still names the
	 * gadget as what dealt it, so it counts.
	 *
	 * NO ROW EVENT IS RAISED FOR THE KILL, ruled: the action is kept on the gadget.
	 */
	static const TCHAR* GadgetsBurstOnKillStat;

	/** How many bursts it has fired on a kill. Read by tests. */
	int32 BurstsFired = 0;

	/**
	 * The two stats of "Your gadgets are invincible but lose 5% of their maximum HP per second passively". Ruled
	 * 2026-10-13 by the coordinating session under the owner's delegation. Both are asked of the summoner with
	 * the gadget's type tags, both are flat, and neither has a gameplay attribute or a base.
	 *
	 * THE FIRST IS A FLAG: at a flat 1 the summoner's gadgets take no damage from any blow. THE SECOND IS A
	 * PERCENT: that share of the gadget's maximum health AS IT WAS PLACED is lost each second, as a direct loss
	 * that no defence and no immunity meets. Each works without the other; the one sentence states both, as two
	 * rows of one enchantment.
	 */
	static const TCHAR* GadgetsTakeNoDamageStat;
	static const TCHAR* GadgetHealthLostPercentPerSecondStat;

	/**
	 * How long the no-damage window is opened for each time a holder's gadget is stepped, in seconds. The step
	 * comes every quarter of a second, so the window is renewed four times before it could lapse; and a gadget
	 * whose summoner stops holding the flag can be hurt again a second after its last renewal at the latest.
	 */
	static constexpr float NoDamageRenewalSeconds = 1.0f;

	/**
	 * The share of its maximum health as placed below which the drain's next step ends a gadget, as a fraction.
	 * Twenty steps of a twentieth each do not add up to exactly the whole in floating point; this is the
	 * allowance for that, a ten-thousandth of the maximum.
	 */
	static constexpr float DrainedToNothingShare = 0.0001f;

	/**
	 * Keep this gadget's no-damage window open if its summoner's row says so, and take what the drain owes for
	 * the time since the last step. Called by `GadgetStep`, first of its jobs.
	 *
	 * NO DAMAGE IS THE WINDOW EVERY CHARACTER ALREADY HAS, `UCataclysmAbilitySystemComponent::GrantDamageImmunity`
	 * on the gadget's own ability system, renewed on each step while the flag is held. It was chosen as the least
	 * change: `UCataclysmVitalAttributeSet::PostGameplayEffectExecute` already empties every blow and every tick
	 * inside it, and nothing in that file is touched. The window empties DAMAGE and nothing else: a stun, a
	 * knockback and an enemy choosing it as a target do not read it.
	 *
	 * THE DRAIN IS A DIRECT WRITE OF HEALTH, as the delayed share of damage taken is drained
	 * (`UCataclysmDelayedDamage::DrainStep`), so the window above does not stop it. It is counted by the gadget's
	 * age, so a step that arrives late takes what the late time owes, and no time before the first step is
	 * charged. THE MAXIMUM IS THE ONE THE GADGET WAS PLACED WITH, read at its first step, which `Spawn` takes as
	 * it places it; what raises or lowers the maximum afterwards does not move the drain.
	 *
	 * A GADGET THE DRAIN EMPTIES DIES AS DESTROYED: its health is written to nought and `HandleDeath` is called,
	 * so `gadget_destroyed` is raised and everything a minion's death sets off is set off. KILLED BY NOBODY: the
	 * record of the last blow on it is emptied first, as the Sacrificial Ward empties it, or the death would name
	 * whoever last hurt it before the row was held.
	 *
	 * @return whether the gadget is still standing
	 */
	bool StepNoDamageAndDrain();

	/**
	 * Its maximum health as it was placed, which the drain takes its percent of. Nought until its first step.
	 * AFTER `minion_health`, which `Spawn` applies before the first step: "Gadgets have 40%-70% increased HP" makes
	 * this larger and the drain larger with it, so the gadget is emptied in the same time.
	 */
	float SpawnedMaxHealth = 0.0f;

	/** The age, in seconds since it was placed, at which the drain was last counted. */
	float LastDrainAtAgeSeconds = 0.0f;

	/**
	 * Percent of its type's own health the skill that deployed it asked for, or
	 * zero for that type's health unchanged.
	 *
	 * READ THROUGH `DeployedHealthShare`, by `Spawn` and by the live re-read (`UCataclysmNecromancerArmy::HealthStep`),
	 * since issue #2927 (2026-12-21); until then it was recorded and applied by nothing. Iron Fortress is the only skill
	 * that states one, at 150. Not saved: a load reads it again from the row of the skill that placed the machine.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Minion")
	float DeployedHealthPercent = 0.0f;

	/** What `DeployedHealthPercent` multiplies its type's own health by: 1.5 for 150, and 1 when no skill stated one. */
	float DeployedHealthShare() const { return DeployedHealthPercent > 0.0f ? DeployedHealthPercent / 100.0f : 1.0f; }

	/**
	 * Whose it is. Its side is this actor's and its blows are dealt in this
	 * actor's name, but credit for what it hits and kills is the MINION'S
	 * unless this actor holds the Conduit keystone -- see
	 * `HitsCountAsTheSummoners`. Its DAMAGE is its own, from its type row --
	 * see `AttackTarget`.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Minion")
	TObjectPtr<AActor> Summoner;

	/**
	 * Whether this minion's hits and kills are credited to its summoner.
	 *
	 * FALSE UNLESS THE SUMMONER HOLDS THE CONDUIT KEYSTONE, which is the
	 * Ritualist node `Ritualist_keystone_spine_003`: "Damage dealt by your
	 * minions counts as damage you dealt, for every effect of yours that asks."
	 * The project owner ruled on 2026-09-17 that a minion's blow carries only
	 * the minion's own stats and minion affixes, and that this keystone is what
	 * turns the summoner's on-hit and on-kill effects, kill credit and damage
	 * bonuses back on for it.
	 *
	 * IT IS A FLAG AND NOT A MULTIPLIER, so the stat
	 * `minion_hits_count_as_yours` is read for whether it stands above zero, in
	 * the same way `minion_explodes_on_death` is.
	 *
	 * THE ANSWER IS `UCataclysmCommand::BlowsCountAsTheCommanders`, which a
	 * thrall's blow asks too; the game itself asks it through
	 * `UCataclysmCommand::CommanderCountedFor`, from
	 * `UCataclysmCombatEvents::AttackerOf`, where a blow is turned into a notice
	 * and a record of who last hit whom. Everything that asks "was this mine"
	 * reads what that decided.
	 *
	 * EVERY ON-HIT AND ON-KILL EFFECT, since the project owner's rulings of
	 * 2026-12-20: "any on kill effects you have should be triggered by conduit",
	 * and "what the player expects is what we should be building". Under the
	 * keystone a follower's blow is the summoner's hit for every row and effect
	 * of the summoner's, matched by what the blow physically is
	 * (`UCataclysmCombatEvents::FollowerBlowTags`); its ailment chances ride the
	 * minion's roll, priced as the summoner's (`UCataclysmAilments::
	 * RollForAFollowersBlow`); and the summoner's life and energy shield leech
	 * heal the minion, never the summoner (`UCataclysmLeech::NoteMinionHit`).
	 *
	 * WHAT THIS STILL DOES NOT TOUCH: a minion never critically strikes with the
	 * summoner's own chance (only Master's Edge's), penetrates, leeches into its
	 * summoner, or carries a weapon sub-type, with or without the keystone. Those
	 * are the flags on `FCataclysmHitDelivery` that `MinionDelivery` sets.
	 */
	static bool HitsCountAsTheSummoners(const ACataclysmMinion* Minion);

	/**
	 * How a blow dealt by `Follower` in its own name is delivered: a single-
	 * target blow with every flag a minion's own swing carries -- no critical
	 * strike, no penetration, no leech, no weapon sub-type, no ailment chance.
	 * For a blow something other than the minion's own swing makes it deal,
	 * which is Chorus's repeat (issue #1515), so it cannot drift from the swing.
	 * A subjugated enemy is given the same, since it too is "your minion".
	 */
	static FCataclysmHitDelivery OwnBlowDelivery(AActor* Follower);

	/**
	 * Whether it is a deployable machine rather than a creature: its type row's
	 * Family is Machine. A Second Self is never one (issue #1515): "the minion
	 * you have held" is a creature summoned or an enemy taken.
	 */
	bool bIsMachine = false;

	/** Whether what it hits is set alight. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Minion")
	bool bBurnsWhatItHits = false;

	/** How many times it has attacked. Read by tests. An extra strike (`bStrikingAgain`) is not counted. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Minion")
	int32 AttacksMade = 0;

	/**
	 * True while `DeliverBlowTo` deals one of the extra strikes its commander's `hits_strike_again` asks for under
	 * Conduit (Flurry of the Dead, Final Cut's third option; ruled by the coordinating session 2026-12-20). The blow is
	 * then marked an extra strike and a row's answer to an event, as `UCataclysmShadowImages::StrikeAgain` marks a
	 * character's, so it strikes nothing again and chains nothing.
	 */
	bool bStrikingAgain = false;

	/**
	 * True while `UCataclysmNecromancerArmy::StrikeWithYou` has this minion strike an enemy its summoner hit (Strength in
	 * Numbers, 2026-12-21). `DeliverBlowTo` marks the blow `bIsAStrikeWithTheSummoner`; it is this minion's own in all else.
	 */
	bool bStrikingWithItsSummoner = false;

	/**
	 * What one of this minion's own blows is worth, settled when it was
	 * summoned. Issue #340.
	 *
	 * ITS OWN, NOT A SHARE OF ITS SUMMONER'S. The design of 2026-08-06 says a
	 * minion reaches its summoner through three channels and nothing else, and
	 * one of them is "the type's own base, raised by the summoner's level".
	 * A percentage of the summoner's weapon is a fourth channel however it is
	 * written, which is why this is a flat figure.
	 *
	 * SET AT SPAWN rather than read on every blow, which would cost a table
	 * lookup for every swing of every minion in a Horde wave. A minion's
	 * damage rises with the summoner's LEVEL, and a permanent minion outlives
	 * a level, so since the minion gear slice's step 3 (2026-12-20) the army's
	 * step multiplies it by the row's blow at the new level over the old
	 * (`UCataclysmNecromancerArmy::FiguresStep`).
	 *
	 * ZERO MEANS NO TYPE WAS NAMED, and `AttackTarget` then falls back to the
	 * old share of the summoner. That is reachable in the game rather than
	 * only in tests: `CataclysmSkillTemplates.cpp:3260` produces an empty type
	 * name whenever a summoning skill's shape parameters name no minion kind.
	 * No shipped skill row leaves it empty today.
	 */
	float OwnDamagePerHit = 0.0f;

	/** A stand-in body, so an imp is visible before there is any art. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Cataclysm|Placeholder")
	TObjectPtr<UStaticMeshComponent> PlaceholderBody;

	/**
	 * Blow up, hurting everything within the radius it was told, then be
	 * destroyed.
	 *
	 * NO FIGURES PASSED IN, SINCE ISSUE #1515. The radius is the summoning
	 * skill's, told at the summoning, and the damage is this minion's own:
	 * its blow times the share its type row states. Until then the caller
	 * passed the skill's damage percentage, which was read against the
	 * SUMMONER'S weapon -- the rule the owner corrected.
	 *
	 * ITS BLOW AS DEALT, SINCE ISSUE #340: the summoner's minion damage for this
	 * minion's type tags, read once with no target, multiplies it. Ruled
	 * 2026-11-02; the definition has the reasoning.
	 *
	 * IT CREDITS NO SKILL, AND IS SIZED BY THE SUMMONING SKILL'S LEVEL. Every
	 * explosion a passive sets off -- `minion_explodes_on_death`, a death blast
	 * -- is damage the passive adds on top, which credits nothing (issue #2764,
	 * judgement 2). Summon Imp's own cap explosion, "Summoning a fourth destroys
	 * the oldest, which explodes", credited the skill until issue #2787 removed
	 * the cap and that sentence with it (the owner's ruling of 2026-11-20, "Drop
	 * it with the cap"). The figure, a share of this minion's own blow, still
	 * takes the factor the blow takes (#2764, slice 2b, Q-B).
	 */
	UFUNCTION(BlueprintCallable, Category = "Cataclysm|Minion")
	void Explode();

	/**
	 * `Explode`, as one burst of a group whose bursts strike each enemy once (`FCataclysmStruckOnce`, the shotgun stat
	 * ruled 2026-12-05): an enemy another burst of `OncePerTarget` struck is not struck, nor burned, by this one, and an
	 * enemy this burst's blow lands on is noted. Grave Mouth's collapse (`CollapseBursts=1`) bursts its wisps through
	 * this. Null is `Explode`. Not a `UFUNCTION`, because the record is not a reflected type.
	 */
	void ExplodeAsOneOf(struct FCataclysmStruckOnce* OncePerTarget);

	/**
	 * This minion's own explosion, its blow times the share its type row states, with `DamageMultiplier` on what it
	 * deals and `AreaMultiplier` on its radius, then destroyed. What `Explode` and `ExplodeAsOneOf` do with neither, and
	 * a detonation with no skill does with the detonation's own two and Mass Grave's share (`ExplodeSetOffBy`). The
	 * Necromancer tree edit's change 7, 2026-12-21.
	 *
	 * Answers what the burst was worth before any defender, as `ExplodeSetOffBy` does: the largest it sent, or with
	 * nothing caught what it would have sent. Nought when it had no radius or no blow.
	 */
	float BurstOfItsOwn(float DamageMultiplier, float AreaMultiplier, struct FCataclysmStruckOnce* OncePerTarget);

	/**
	 * Blow up as `SetOffBy`'s area hit, then be destroyed: what a skill stating `Detonates=1` does to its caster's
	 * minions (`UCataclysmSkillTemplate::DetonateOwnMinionsWhere`). Ruled by the coordinating session on 2026-11-26,
	 * after the owner's play-test ("the minion pop from open grave seems to be doing barely any damage").
	 *
	 * `DetonatedPercentOfWeaponDamage` of the CASTER'S weapon damage, through `UCataclysmSkillEffects::ApplyHit` with the
	 * skill named, so the skill's tags, its level factor and the caster's damage modifiers apply; times the summoner's
	 * `minion_explosion_damage` multiplier, as every explosion takes; to every enemy within this minion's explosion
	 * radius, centred on it. Not this minion's own blow, and no rider of this minion's (an imp's burn): the blast is the
	 * skill's. With no skill, or no caster, it is the minion's own explosion instead (`BurstOfItsOwn`).
	 *
	 * AND A DETONATION'S OWN TWO, since the finishing of the Death Cataclysm, slice C (2026-11-26): the summoner's
	 * `minion_detonation_damage` and `minion_detonation_area` (`UCataclysmDetonation`), and `ShareOfFigure` of the whole,
	 * which Mass Grave's chain passes as 0.4. Answers the figure the blast was worth before any defender, for Lingering
	 * Rot's share: the largest it sent, or with nothing caught what it would have sent, both before the skill's level,
	 * which the rot's ground counts itself (issue #3497). Every detonation goes through `UCataclysmDetonation::Detonate`,
	 * which calls this.
	 *
	 * ALL OF THAT WITH NO SKILL AS WELL, since the Necromancer tree edit's change 7 (2026-12-21). Until then a minion no
	 * summon skill raised -- a husk risen from a kill, Death Rattle's, a wisp of Soul Snare's -- fell back to `Explode`:
	 * no detonation node reached it, Mass Grave's 40% was 100%, and it gave Lingering Rot no figure. No sentence said so.
	 *
	 * ONE BLAST OF ITS SKILL'S GROUP, since the shotgun stat (ruled 2026-12-05): an enemy another blast of
	 * `SetOffBy->DetonationsStruck` struck is not struck by this one. With no group open, every enemy in reach is.
	 * `Together`, when given, is the group instead: the releases that make one follower's room, whatever raised each.
	 */
	float ExplodeSetOffBy(class UCataclysmSkillTemplate* SetOffBy, float ShareOfFigure = 1.0f,
						  struct FCataclysmStruckOnce* Together = nullptr);

	/**
	 * What a skill's detonation of a minion deals, as a percentage of the caster's weapon damage, before the skill's
	 * level factor and the caster's modifiers. A judgement of 2026-11-26: Last Epoch's Sacrifice, a player skill, is
	 * reported by players at 200% added damage effectiveness; Path of Exile's Detonate Dead is a player spell too.
	 */
	static constexpr float DetonatedPercentOfWeaponDamage = 200.0f;

	/**
	 * The share of the dying creature's own maximum health its death deals,
	 * and the radius in metres it reaches. Issue #1515, the Third Pact's option
	 * Shared Ruin: "When a minion of yours dies, everything within 4 metres
	 * takes damage equal to 20% of that minion's maximum health." Read off the
	 * COMMANDER, since the node is the commander's; both must be above zero.
	 */
	static const TCHAR* DeathBlastPercentOfMaximumHealthStat;
	static const TCHAR* DeathBlastRadiusMetresStat;

	/**
	 * Shared Ruin: `Lost`, a minion or thrall of `Commander` that has just died,
	 * damages every enemy within the commander's stated radius by the stated
	 * share of its own maximum health. Answers how many it struck.
	 *
	 * CALLED BEFORE THE DEATH IS HANDLED, because a minion whose death is an
	 * explosion is destroyed inside `HandleDeath` and its body is what the
	 * blast is measured from and dealt by.
	 *
	 * A SECOND BLAST, NOT A CHANGE TO THE FIRST. Ruled on 2026-09-23 under the
	 * owner's delegation: with Every One Bursts held, a minion's death is both
	 * its explosion and this, each at its own figures.
	 *
	 * THE DYING CREATURE DEALS IT, as a minion's explosion is its own: the
	 * owner ruled on 2026-09-17 that a minion's hits are the minion's, and the
	 * Conduit keystone is what makes them count as the summoner's.
	 */
	static int32 DeathBlast(AActor* Lost, const AActor* Commander);

	/**
	 * Every One Bursts for a thrall. Issue #2540, ruled 2026-10-28 by the coordinating session under the owner's
	 * delegation: the owner's decision of 2026-09-16 makes the Ritualist tree's "minion" mean imps and thralls, so
	 * "Every minion explodes when it dies" reaches a thrall. Subjugate states no radius, so it takes the 3 m Summon
	 * Imp states, the only minion explosion radius a Ritualist skill states.
	 */
	static constexpr float ThrallExplosionRadiusCm = 300.0f;

	/**
	 * The owner's figure of 2026-09-17: "An explosion is worth three of that minion's own blows", 300 for every kind
	 * `MinionTypes.csv` states. A thrall has no row there, so it is stated here.
	 */
	static constexpr float ThrallExplosionPercentOfOwnDamage = 300.0f;

	/**
	 * What a thrall's explosion is worth before the enemies' defences: 300% of its own blow, raised by its
	 * commander's `minion_explosion_damage` (Volatile). Nought when `Lost` is no thrall of `Commander`'s, or when
	 * the commander does not hold `minion_explodes_on_death`.
	 *
	 * ITS OWN BLOW IS A JUDGEMENT, approved 2026-10-28: its attack damage at death times its commander's increased
	 * minion damage without a target. The part of minion damage conditioned on the enemy struck cannot apply, since an
	 * explosion has no single target. Asked as a `Minion.Creature` since issue #340, so Spirit reaches it.
	 */
	static float ThrallExplosionDamage(const AActor* Lost, const AActor* Commander);

	/**
	 * `Lost`, a thrall of `Commander` that has just died, explodes: every enemy within `ThrallExplosionRadiusCm` takes
	 * `ThrallExplosionDamage`. Answers how many it struck. Does nothing for an `ACataclysmMinion`, which explodes
	 * through its own `HandleDeath`, and nothing without the commander's `minion_explodes_on_death`.
	 *
	 * AREA OF EFFECT DOES NOT ENLARGE IT, as it does not an imp's (#2116); A Second Self's multiplier does, for the
	 * follower it chooses. CALLED BEFORE THE DEATH IS HANDLED, beside `DeathBlast` and for its reason.
	 */
	static int32 ThrallBurst(AActor* Lost, const AActor* Commander);

	/**
	 * Tyrant's Chains' six-piece bonus: "When a pet or minion dies, it explodes, dealing 50% of its maximum health
	 * as Death damage to all nearby enemies. Additionally, a new, powerful Tyrant's Minion is summoned to fight for
	 * you for a short duration". Owner's ruling #3 of 2026-10-17 and the coordinating session's rulings of
	 * 2026-10-18 (Q1-Q5); `docs/DECISIONS.md` carries both.
	 *
	 * THE BLAST IS SHARED RUIN'S, ON ITS TWO STATS, AND THIS FLAG MAKES IT DEATH DAMAGE (Q1). Above nought on the
	 * commander, `DeathBlast` delivers its blow typed Death; at nought the blow carries the dying creature's own
	 * type, as Shared Ruin's always has. A flag, a flat 1. No gameplay attribute and no base.
	 */
	static const TCHAR* DeathBlastDealsDeathStat;

	/**
	 * The seconds a Tyrant's Minion lasts, read off the commander when a minion or thrall of its dies (Q2: 10 s, a
	 * number under the owner's delegation, stated by the row). Nought means none is summoned. No gameplay attribute
	 * and no base.
	 */
	static const TCHAR* TyrantsMinionSecondsStat;

	/**
	 * The minion type a Tyrant's Minion is made from: its own row, `TyrantsMinion` in `game/Data/MinionTypes.csv`,
	 * from the design workbook's Minion Types sheet. Ruled 2026-10-18 under the owner's delegation: twice the
	 * Ballista's health and the Ballista's damage a second as one melee hit a second, every other cell the Imp's.
	 */
	static const TCHAR* TyrantsMinionTypeName;

	/**
	 * The Fervour one Tyrant's Minion reserves while it stands, before Crowned. Issue #2787, a number under the
	 * owner's delegation: an imp's 10, for a creature that lasts half an imp's time and hits about three times as
	 * hard. Each one summoned reserves it; several may stand (#2787).
	 */
	static constexpr float TyrantsMinionFervourReserve = 10.0f;

	/**
	 * True for a Tyrant's Minion. WHAT TELLS IT FROM AN IMP, since it is made from the Imp's row: its own death
	 * summons none (ruling #3), and the re-summon `ScheduleResummon` is not asked at its death (Q4). Press-Ganged's
	 * replacement `ReplaceLost` was not asked either, until the owner's Ritualist tree edit of 2026-12-20 removed it.
	 */
	bool bIsTyrantsMinion = false;

	/** A Tyrant's Minion `Commander` has standing, alive, the nearest of any, or null. Several may stand (#2787). */
	static ACataclysmMinion* TyrantsMinionOf(const AActor* Commander);

	/**
	 * Summon a Tyrant's Minion for `Commander` at `Where`, where a minion or thrall of its has just died. Called by the commander's death hook, `UCataclysmVitalAttributeSet::
	 * NotifyIfHealthReachedZero`, after the death is handled, so for exactly the deaths `DeathBlast` fires for (Q3).
	 *
	 * NOTHING WHEN THE LOST ONE WAS A TYRANT'S MINION (ruling #3: it explodes but summons none), when the
	 * commander's `TyrantsMinionSecondsStat` is nought, or when the commander is dead.
	 *
	 * A NEW ONE EVERY TIME, BESIDE ANY STANDING, AND NOTHING WHEN THE POOL CANNOT HOLD ITS RESERVE. Issue #2787: the
	 * owner's ruling of 2026-11-20 removed every count cap on what reserves the class resource, which replaced ruling
	 * #3's "one at most" and its refresh (Q5). It is in no summon skill's list.
	 *
	 * @return the one summoned, or null
	 */
	static ACataclysmMinion* SummonTyrantsMinion(AActor* Commander, bool bLostWasTyrantsMinion,
												 const FVector& Where);

	/**
	 * Warlord's Will's six-piece bonus: "When you take damage, you have a 10% chance to summon a "Warhound" to fight for
	 * you for a short duration. The Warhound taunts enemies and deals damage based on your armor". Owner's ruling #6 of
	 * 2026-10-17 and the coordinating session's rulings of 2026-10-18 (Q1-Q6); `docs/DECISIONS.md` carries both.
	 *
	 * FOUR STATS, EACH READ OFF THE WEARER WITH NO TAGS AND NO GAMEPLAY ATTRIBUTE OR BASE: the percent chance a blow
	 * taken summons one (Q4: 10), the seconds it lasts (Q3: 10), the percent of the wearer's armour each of its hits
	 * deals (Q5: 20), and the seconds each hit taunts the enemy struck (#6: 3). The two 10s and the 20 are numbers under
	 * the owner's delegation. Any of the first two at nought summons nothing.
	 */
	static const TCHAR* WarhoundChanceStat;
	static const TCHAR* WarhoundSecondsStat;
	static const TCHAR* WarhoundArmourPercentStat;
	static const TCHAR* WarhoundTauntSecondsStat;

	/**
	 * The minion type a Warhound is made from: its own row, `Warhound` in `game/Data/MinionTypes.csv`, from the design
	 * workbook's Minion Types sheet. Ruled 2026-10-18 (A) under the owner's delegation: twice the Imp's health, no
	 * damage of its own (its blow is a share of its summoner's armour), every other cell the Imp's.
	 */
	static const TCHAR* WarhoundTypeName;

	/**
	 * The Fervour one Warhound reserves while it stands, before Crowned. Issue #2787, a number under the owner's
	 * delegation: half an imp's 10, for a creature that lasts half an imp's time and comes from a chance on a blow
	 * taken rather than a choice. Each one summoned reserves it; several may stand (#2787).
	 */
	static constexpr float WarhoundFervourReserve = 5.0f;

	/**
	 * FOUL WAKE'S DECOY, the seventh kind no skill row makes (`UCataclysmMovementSkill::BlinkLeavesADecoySecondsStat`,
	 * DEM-WND-M-1, accepted by the coordinating session 2026-12-19). The Fervour one reserves while it stands, before
	 * Crowned: 5, a judgement, the skill trap's and the Effigy's figure, for a decoy that stands 3 seconds. IT RESERVES
	 * LIKE ANY MINION (ruled 2026-12-19): with no room, no decoy is left, and the blink still happens. The reserve is
	 * released when the decoy goes, as every follower's is (`UCataclysmCommand::ReservedFervourOf` counts the living).
	 */
	static constexpr float FoulWakeDecoyFervourReserve = 5.0f;

	/**
	 * A decoy's health, 300, fixed and not raised by level or by the summoner's `minion_health`: a judgement of the
	 * proposal. Its type row states the same, 300 with nothing per level; `LeaveFoulWakeDecoy` sets it after `Spawn`.
	 */
	static constexpr float FoulWakeDecoyHealth = 300.0f;

	/**
	 * The type row a decoy is made from: `FoulWakeDecoy`, ITS OWN ROW in `game/Data/MinionTypes.csv`, from the design
	 * workbook's Minion Types sheet (`tools/apply_foul_wake_decoy_type_2026_12_19.py`). Ruled by the coordinating
	 * session, 2026-12-19: anything the player or a log names must say what it is, so a decoy is not made from the
	 * Effigy's row and named an Effigy. A machine that does not move and deals nothing, tagged `Type.Minion` and
	 * `Minion.Machine` only: not `Type.Deployable` or `Type.Gadget`, so no gadget, trap or device count (`IsGadget`,
	 * `DevicesOf`, Counterfire) sees it, and its reserve is asked with its row's tags.
	 */
	static const TCHAR* FoulWakeDecoyTypeName;

	/** True for Foul Wake's decoy: it stands, taunts and attacks nothing (`AttackTarget`). */
	bool bIsFoulWakeDecoy = false;

	/** True once this decoy has burst, at its seconds or at its death, so it bursts once. */
	bool bFoulWakeDecoyHasBurst = false;

	/**
	 * Leave Foul Wake's decoy for `Summoner` at `Where`, standing `Seconds` (its burst is its skill's, which removes it):
	 * reserving `FoulWakeDecoyFervourReserve` through `UCataclysmCommand::ReserveFor`, and taunting every enemy within
	 * `TauntRadiusCm` every `TauntEverySeconds`. Null, with nothing made, when the summoner is dead or its pool has no
	 * room for the reserve.
	 */
	static ACataclysmMinion* LeaveFoulWakeDecoy(AActor* Summoner, const FVector& Where, float Seconds,
												float TauntRadiusCm, float TauntEverySeconds);

	/**
	 * How long after a blow summons or refreshes a Warhound the next blow may not (Q4: "with its 0.25 s trigger
	 * cooldown"). The quarter second every hit-fired row waits, `DEFAULT_TRIGGER_COOLDOWN` in
	 * `tools/generate_datatables.py`; `tools/tests/test_warlords_will_six_rows.py` compares the two.
	 */
	static constexpr float WarhoundSummonCooldownSeconds = 0.25f;

	/**
	 * True for a Warhound. WHAT TELLS IT FROM AN IMP, since it is made from the Imp's row: its blow is a share of its
	 * summoner's armour and taunts what it strikes (`AttackTarget`), and the replacement paths are not asked at its
	 * death (Q3).
	 */
	bool bIsWarhound = false;

	/** A Warhound `Summoner` has standing, alive, the nearest of any, or null. Several may stand (#2787). */
	static ACataclysmMinion* WarhoundOf(const AActor* Summoner);

	/**
	 * Summon a Warhound beside `Summoner`, for the summoner's `WarhoundSecondsStat` raised by `minion_duration`: a new
	 * one every time, beside any standing, since issue #2787 removed Q3's "at most one" and its refresh. Nothing for a
	 * summoner that is dead, holds the seconds at nought, or whose pool cannot hold the Warhound's reserve.
	 *
	 * @return the one summoned, or null
	 */
	static ACataclysmMinion* SummonWarhound(AActor* Summoner);

	/**
	 * A blow `Struck` has taken may summon its Warhound (Q4): called by `UCataclysmAbilitySystemComponent::
	 * NoteHitTaken`, beside the event `hit_taken`, for a landed blow that is not a tick of damage over time. Rolls the
	 * struck character's `WarhoundChanceStat`; a summon or a refresh starts `WarhoundSummonCooldownSeconds`, within
	 * which no blow rolls. A roll that fails starts no wait. `Cataclysm.WarhoundRoll` pins the roll for tests.
	 *
	 * @return the one summoned or refreshed, or null
	 */
	static ACataclysmMinion* RollForWarhoundOnHitTaken(AActor* Struck);

	/**
	 * What one of this Warhound's hits is worth: its summoner's armour, asked as the armour nova asks it, times the
	 * summoner's `WarhoundArmourPercentStat` (Q5). Nought for a minion that is not a Warhound and for a summoner with
	 * no ability system.
	 */
	float WarhoundBlow() const;

	/**
	 * A MINION ITS ROW TELLS TO TAUNT: `Taunts=1` on a Summon or a Deployable row. Issue #2885, the Death Crossbow
	 * draft's C3, approved by the owner on 2026-11-24 for the Greataxe's Shallow Graves ("Every enemy within 4 meters
	 * of a husk turns on it and attacks it until it falls; Bosses are not fooled"), and ruled the same day for the
	 * Greatsword's Barrow Guards.
	 *
	 * A BEAT TAUNTS EVERY ENEMY WITHIN `TauntRadiusCm` OF THIS MINION, AS ITS TAUNTER, for `RowTauntSeconds`, through
	 * `UCataclysmTaunt::ApplyTaunt`, which refuses a boss, an enemy another taunter holds and the rest, and ends the
	 * taunt the moment this minion dies or goes. The first beat is as it appears (`BeginTaunting`); the next is
	 * `TauntEverySeconds` after the last, looked at four times a second on the regeneration step (`RowTauntStep`), as
	 * Brute's Heart's taunt aura (`UCataclysmTauntAura`) is looked at. So an enemy within the radius is taunted again
	 * each beat and stays on this minion while it stands, and one that leaves is let go when its seconds run out.
	 *
	 * THE RADIUS IS THE ROW'S OWN `Radius`, NOT WIDENED BY AREA OF EFFECT, as the explosion radius a summon records on
	 * its minion is the row's own (`RecordExplosionRadius`). A judgement of 2026-11-24, as the Effigy's 8 m is its row's.
	 *
	 * NOUGHT FOR EVERY MINION NO SUCH ROW MADE, which is every minion before issue #2885: such a minion never beats.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Minion")
	float TauntRadiusCm = 0.0f;

	/** The seconds from one beat to the next: the row's `Interval` for a placed machine, else `RowTauntEverySeconds`. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Minion")
	float TauntEverySeconds = 0.0f;

	/**
	 * The seconds each beat taunts for, 3: the figure Brute's Heart's six-piece aura taunts for each second it beats,
	 * and the Warhound's taunt on each hit, so the three taunts in the game agree. A judgement of 2026-11-24 (issue
	 * #2885): longer than the beat, so a minion that stands keeps an enemy in reach taunted without a gap.
	 */
	static constexpr float RowTauntSeconds = 3.0f;

	/** A summoned minion's beat, once a second: C3's "when they rise and once a second after". */
	static constexpr float RowTauntEverySeconds = 1.0f;

	/** World time of this minion's last beat, or a negative number before its first. */
	float LastTauntBeatAtSeconds = -1.0f;

	/**
	 * True when this machine's placer's Siphon reaches the enemies around it too: set by
	 * `UCataclysmDeployableSkill::DeployOne` for a row stating `SiphonsAround=1` (the Effigy), and read by
	 * `FCataclysmSiphon::Step`, which takes in every enemy within the placer's Siphon radius of each of its living
	 * machines marked so. The Death finish slice A (2026-11-26).
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Minion")
	bool bWidensSummonersSiphon = false;

	/** How many taunts this minion's beats have landed, placed or restarted. Read by tests. */
	int32 TauntsLanded = 0;

	/**
	 * Make this minion taunt the enemies within `RadiusCm` of it, every `EverySeconds` (`RowTauntEverySeconds` when
	 * nought or less), and beat at once. Called by `UCataclysmSummonSkill::SummonOne` and `SummonReplacementAt`, and by
	 * `UCataclysmDeployableSkill::DeployOne`, for a row stating `Taunts=1`. Nothing for a radius of nought.
	 *
	 * @return how many taunts the first beat landed
	 */
	int32 BeginTaunting(float RadiusCm, float EverySeconds);

	/**
	 * Beat `Character`'s taunt if it is a minion told to taunt, alive, and due. Run by the regeneration step; a test
	 * moves the world's clock by hand and calls this directly, as for `UCataclysmTauntAura::Step`. A step that comes up
	 * to `UCataclysmTauntAura::BeatAllowanceSeconds` early still takes the beat.
	 *
	 * @return how many taunts the beat landed: nought when it did not beat or landed none
	 */
	static int32 RowTauntStep(AActor* Character);

	/**
	 * Tyrant's Chains' ten-piece bonus: "Your Tyrant's Minion now casts your ultimate ability every 3 seconds". The
	 * coordinating session's ruling #7 of 2026-10-17 (a FREE START, as the skill gadget's) and its rulings T1-T7 of
	 * 2026-10-18; `docs/DECISIONS.md` carries both.
	 *
	 * ONE STAT, THE SECONDS BETWEEN CASTS, READ OFF THE COMMANDER WITH NO TAGS (T6: 3, the sentence's own number). No
	 * gameplay attribute and no base. Nought means the Tyrant's Minion casts nothing (T7).
	 */
	static const TCHAR* TyrantsMinionCastsUltimateEverySecondsStat;

	/** The seconds between this Tyrant's Minion's casts: its commander's stat above. Nought for any other minion. */
	float TyrantsUltimateSecondsBetweenCasts() const;

	/**
	 * What a Tyrant's Minion does for the ten-piece on the step every character takes four times a second, called by
	 * `ACataclysmCharacterBase` beside `GadgetStep`. Nothing for anything that is not a Tyrant's Minion, and nothing
	 * for one whose commander holds the stat at nought.
	 *
	 * THE KEYED SKILL GADGET'S CLOCK (T6), at the row's seconds, FIXED: the first cast on the first step that casts one,
	 * each later cast on the first step at least the seconds after the last that started, and a step that casts
	 * nothing starts nothing and waits. NOT SHORTENED by an Ultimate cooldown row or `minion_attack_speed`: neither is
	 * read. A cast can come up to a quarter of a second late, as a skill gadget's can.
	 *
	 * @return whether a cast started on this step
	 */
	static bool TyrantsMinionStep(AActor* Character);

	/**
	 * Cast the commander's Ultimate once, now, from this Tyrant's Minion's place. T1-T5, T7.
	 *
	 * THE SKILL IS WHAT THE COMMANDER HOLDS IN `ECataclysmAbilitySlot::Ultimate` NOW (T2), refused as
	 * `SkillGadgetMayCast` refuses (a shapeless skill, a movement skill that is no Ultimate, an aura, a summon or
	 * deployable, a held skill, a planted weapon, a health cost), and cast as `AsADeviceCasts` gives it. AN
	 * ULTIMATE CONVERTED INTO A SKILL GADGET IS
	 * STILL CAST (T3). A SELF BUFF follows the skill gadget's S13 (T4): granted only while the commander stands within
	 * `SkillGadgetSelfBuffReachCm` of this minion, and not while one this minion granted still runs. EVERY OTHER SHAPE
	 * is aimed at the nearest living enemy within `SkillGadgetReachCm` of this minion (T5); no target, no cast.
	 *
	 * THE COMMANDER'S OWN ROW AT THE COMMANDER'S NUMBERS (T1): no tag is added, so no gadget or minion row reaches it,
	 * and `SkillGadgetCasting` answers null for it, because this minion is no skill gadget. A free start through
	 * `StartPlayersSkillFromHere`, the skill gadget's own path: no cost, no cooldown, no `skill_use` or `attack_use`.
	 *
	 * @return whether it started. False, casting nothing, for anything that is not a Tyrant's Minion, one dead or
	 *         unable to act, a commander gone or dead, a slot holding no skill or one refused above, no target, or the
	 *         skill refusing itself.
	 */
	bool CastPlayersUltimateFromHere();

	/**
	 * THE PART OF A CAST FROM THIS MINION'S PLACE THAT A SKILL GADGET AND A TYRANT'S MINION SHARE, factored out of
	 * `CastPlayersSkillFromHere` for the ten-piece: `Skill`, which the caller has chosen and refused, started for
	 * `Player` free from here. A self buff is granted only while `Player` stands within `SkillGadgetSelfBuffReachCm`
	 * and not while one this minion granted still runs; every other shape is aimed at `MostHealthWithin(SkillReachCm)` (a
	 * skill gadget's highest-health row; null for anything that is not a gadget) or else the nearest enemy within
	 * `SkillReachCm`. A reach of nought casts nothing. The caller adds any tag; this adds none.
	 *
	 * WIDENED FOR THE SKILL TRAP (ruled 2026-10-19, M5): `AimedAt`, when given, is the target, and no search is made and
	 * no reach is asked; `CastFromPlace`, when given, is where the skill is cast from, and with no target it is also where
	 * the skill is aimed (T11). Both null, as every caller before the trap passes, is the search above from here. A self
	 * buff's 8 m is measured from this minion either way.
	 *
	 * WIDENED FOR TRAPS LAYER 6 (ruled 2026-10-22, J6): `ShotDamageMultiplier` is the free start's damage share, a
	 * "more" on the whole of this one cast; one, the default every earlier caller passes, is the whole of its damage.
	 * AND FOR THE WAY A TRAP POINTS (2026-12-23): `Facing`, for a cast aimed at the place it is cast from.
	 *
	 * @return whether `UCataclysmTriggeredSkill::Trigger` started it
	 */
	bool StartPlayersSkillFromHere(AActor* Player, const FCataclysmWeaponSkill& Skill, float SkillReachCm,
								   AActor* AimedAt = nullptr, const FVector* CastFromPlace = nullptr,
								   float ShotDamageMultiplier = 1.0f, const FVector* Facing = nullptr);

	/** How many Ultimates this Tyrant's Minion has cast for the ten-piece. Read by tests. */
	int32 TyrantsUltimateCastsMade = 0;

	/** Whether it has cast for the ten-piece. Until it has, its clock is not running. */
	bool bTyrantsUltimateHasCast = false;

	/** Its age when its last cast for the ten-piece started. */
	float LastTyrantsUltimateCastAtAgeSeconds = 0.0f;

	/**
	 * THE SKILL TRAP. Ruled 2026-10-19 by the coordinating session (T1-T19), for the rows "Your heavy attack / special
	 * ability / ultimate ability is converted into a placeable trap. When triggered, it fires your ... at (or centered
	 * on) the triggering enemy. Scales off trap damage. All placed copies share the ... cooldown." The shape copies the
	 * skill gadget's: a converted slot's press PLACES the trap at the player's feet (T3), PAYING THE SKILL'S COST AND
	 * STARTING ITS COOLDOWN (T5); the press is the skill use and the trap's cast is not (T19).
	 *
	 * A MACHINE OF ITS OWN TYPE ROW, `SkillTrapTypeName`, whose tags make it a trap (`IsTrap`) and not a gadget: so no
	 * gadget behaviour reaches it, the skill gadget's step and pricing included. It ARMS after `SkillTrapArmSeconds`
	 * (T1), TRIGGERS on the first enemy within `SkillTrapTriggerRadiusCm` (T2) on the quarter-second step, CASTS the
	 * player's skill held in its slot once, free (M5), and is USED UP: destroyed, with no explosion and no
	 * `gadget_destroyed` (T14). It lasts `SkillTrapSeconds` and A TRAP THAT EXPIRES DOES NOT TRIGGER (T4). HOW MANY STAND
	 * IS LIMITED BY THE RESERVE ALONE, since issue #2787 removed T6's cap of five (the owner's ruling of 2026-11-20 on
	 * count caps). 1.0 s, 3 m, 20 s and the row's health of 40 are numbers under the owner's delegation of unstated
	 * numbers.
	 *
	 * ITS TYPE ROW IS THE ENCHANTMENT SESSION'S, `SkillTrap` in `game/Data/MinionTypes.csv`. Without it a press places
	 * nothing and logs why, as a skill gadget's does. NOTHING HERE IS FOR IRON FORTRESS'S `SpikeTrap` (T15): every rule
	 * below asks `IsSkillTrap`, which a Spike Trap never is.
	 */
	static const TCHAR* SkillTrapTypeName;

	/** Seconds from placing to armed, before `TrapArmingSpeedStat` (T1). */
	static constexpr float SkillTrapArmSeconds = 1.0f;

	/** How near an enemy must stand for an armed trap to trigger, in centimetres, before `TrapTriggerRadiusStat` (T2). */
	static constexpr float SkillTrapTriggerRadiusCm = 300.0f;

	/** Seconds a trap lasts, before the summoner's `minion_duration` rows that name its tags (T4). */
	static constexpr float SkillTrapSeconds = 20.0f;

	/**
	 * The Fervour one skill trap reserves while it stands, before Crowned. Issue #2787, a number under the owner's
	 * delegation: the War gadgets' 5, for a machine that lasts 20 s and is used up by one cast. It is the only limit on
	 * how many stand (#2787).
	 */
	static constexpr float SkillTrapFervourReserve = 5.0f;

	/** `SkillGadgetReserveFor`'s counterpart for a skill trap, from `SkillTrapFervourReserve`. Issue #2802. */
	static float SkillTrapReserveFor(const AActor* Player, ECataclysmAbilitySlot Slot);

	/**
	 * "Traps arm 30%-60% faster" and "Traps have 30%-50% increased trigger radius": two increased stats of the player,
	 * asked with the trap's type tags when it is placed and on each step. No gameplay attribute and no base. Read here
	 * from this layer; their rows are a later layer's.
	 */
	static const TCHAR* TrapArmingSpeedStat;
	static const TCHAR* TrapTriggerRadiusStat;

	/**
	 * `trap_blast_grows_metres_per_second`: "Your Impaler's spike circle grows by 0.5 meters for each second it waits armed,
	 * up to 5 meters" (Impaler's skill enchantment, WAR-SPR-H-2, accepted by the coordinating session 2026-12-21). Flat, in
	 * metres a second, asked of the trap's player with THE TAGS OF THE SKILL IT CASTS as it goes off, so the row names
	 * Impaler; rows from several items ADD. Above nought, the radius the trap's cast is given is the skill's own plus this
	 * for every second the trap has stood armed, counted continuously, never past `TrapBlastGrowsToCm` and never below the
	 * skill's own (`GrownBlastRadiusCm`). THE CIRCLE IT STRIKES, NOT THE ONE THAT SETS IT OFF: how near an enemy must come
	 * is unchanged. Area of effect widens the grown circle, as it widens the skill's own. A trap that is armed again waits
	 * again from nought. A TRAP LOADED FROM A SAVE counts from the load: a save keeps whether it was armed and not since
	 * when. No gameplay attribute and no base.
	 */
	static const TCHAR* TrapBlastGrowsMetresPerSecondStat;

	/** "Up to 5 meters", in centimetres, before area of effect. */
	static constexpr float TrapBlastGrowsToCm = 500.0f;

	/** What `TrapBlastGrowsMetresPerSecondStat` comes to for `Player`'s skill of `SkillTags`, in centimetres a second. */
	static float TrapBlastGrowsCmPerSecondFor(const AActor* Player, const FGameplayTagContainer& SkillTags);

	/** Seconds this skill trap has stood armed since it was last armed; nought while it is arming, and for no skill trap. */
	float SecondsWaitedArmed() const;

	/** `RadiusCm`, the radius of the skill of `SkillTags` this trap casts, grown by the seconds it has waited armed. */
	float GrownBlastRadiusCm(float RadiusCm, const FGameplayTagContainer& SkillTags) const;

	/**
	 * THE SABOTEUR'S EXTRA ARMING SECOND, ruled by the coordinating session on 2026-11-25 (the C1 plan): seconds added to
	 * `SkillTrapArmSeconds` before arming speed divides it (Delayed Fuse, "a 1 second additional arming delay"). A figure of
	 * the player's, asked with the trap's type tags by `SkillTrapArmingSecondsFor`. No gameplay attribute and no base.
	 *
	 * TWO FIGURES STOOD BESIDE IT UNTIL THE OWNER'S APPROVAL OF 2026-12-21: a flag that armed a trap at once and beat this
	 * second (Hair Trigger, which gives arming speed now, so the second counts beside it), and seconds less for each other
	 * trap standing (Volatile Casing, which gives trap damage now).
	 */
	static const TCHAR* TrapArmingSecondsAddedStat;

	/**
	 * A TRAP THAT STAYS AFTER A TRIGGER WAITS THIS LONG BEFORE IT CAN TRIGGER AGAIN: Reinforced Housing's "It can trigger
	 * again only after 3 seconds", approved by the owner on 2026-12-21 (line 13 of the Saboteur's changes), and the same for
	 * a trap the rearm row keeps. NOTHING SHORTENS IT: no arming speed, and nothing that arms a trap or sets it off
	 * (`WaitsAfterATrigger`). Until then a kept trap waited its ordinary arming time, which Hair Trigger made nought.
	 */
	static constexpr float SkillTrapKeptSeconds = 3.0f;

	/**
	 * Seconds from placing to armed for `Player`'s trap of `TrapTags`, and not from a trigger to armed again, which is
	 * `SkillTrapKeptSeconds` since 2026-12-21: `SkillTrapArmSeconds`, or what the row of the trap `Self` states for its own
	 * trap, plus `TrapArmingSecondsAddedStat`, divided by one plus the arming-speed increases.
	 */
	static float SkillTrapArmingSecondsFor(const AActor* Player, const FGameplayTagContainer& TrapTags,
										   const ACataclysmMinion* Self = nullptr);

	/**
	 * `SkillTrapTriggerRadiusCm` for `Player`'s trap of `TrapTags`, times one plus the trigger-radius increases. `BaseCm` in
	 * place of that constant for a W8 trap whose row states its own radius (`SkillTrapBaseTriggerRadiusCm`, issue #2972),
	 * changed by the same rows.
	 */
	static float SkillTrapTriggerRadiusCmFor(const AActor* Player, const FGameplayTagContainer& TrapTags,
											 float BaseCm = SkillTrapTriggerRadiusCm);

	/**
	 * THE ROOM THE RESERVE OF A NEW TRAP NEEDS, and which standing traps go so that it fits. Worked out by `RoomForTraps`
	 * and carried out by `ClearTheWay`, so whether a trap can be placed and the placing itself ask one question.
	 */
	struct FTrapRoom
	{
		/** Whether the reserve fits the pool once every trap in `Going` is gone. */
		bool bFits = false;

		/** The per cent more the new trap deals because the oldest made room for it; nought when none had to. */
		float MorePercent = 0.0f;

		/** The standing traps that go as the new one is placed, the oldest first. */
		TArray<ACataclysmMinion*> Going;

		/** Take them away. NOT A DEATH, NOT A TRIGGER AND NOT AN EXPIRY, so nothing answers it. */
		void ClearTheWay() const;
	};

	/**
	 * The room for `TrapsPlaced` traps that reserve `Reserve` in all, with the gadgets of their set where a set holds some.
	 * Two rules of the Saboteur's, as the owner approved them on 2026-12-21:
	 * - PRECISION PLACEMENT (`trap_most_active`), "Only one trap you placed can stand at a time; placing another removes
	 *   it": the oldest PLACED traps past the limit go, whether or not there is room. A spike trap was placed; a copy and
	 *   the trap Scrap Mines leaves were not, and stay. Until then a copy and a scrap trap went and a spike trap stayed.
	 * - OVERWHELMING PRESENCE (`trap_replaces_oldest_more_percent`), "When your Fervour has no room for a trap you place,
	 *   your oldest traps that reserve Fervour disappear until it fits, and the new trap deals 50% more damage. If that
	 *   would not make enough room, none of them disappears": strictly by age, copies and worn traps included (a
	 *   judgement). Asked only where the room is still missing after the first rule.
	 *
	 * @param TrapsPlaced  how many traps the set holds. Nought for gadgets alone, for which no trap goes
	 * @param Beside       the trap Scattershot's second one is placed beside, or none. It never goes for its second
	 */
	static FTrapRoom RoomForTraps(const AActor* Player, float Reserve, int32 TrapsPlaced = 1,
								  const ACataclysmMinion* Beside = nullptr);

	/** Every living trap `Player` commands, a spike trap and a scrap trap included, the oldest first by `SpawnOrder`. */
	static TArray<ACataclysmMinion*> TrapsStandingOf(const AActor* Player);

	/**
	 * Place a skill trap for `Player`'s `Slot` at `Location`, or null with the reason logged. NULL, AND NOTHING LEFT
	 * STANDING AND NOTHING DESTROYED, WHEN THE POOL CANNOT HOLD ITS RESERVE (`RoomForTraps`), as `PlaceSkillGadget`
	 * refuses, or when the type row is missing. No count cap: T6's five went in issue #2787. Raises `trap_placed` on the
	 * player with the trap's type tags. Free: the press that calls this is what pays.
	 *
	 * @param Beside  the trap this one is Scattershot's second to, or none for the first. A second brings no third
	 * @param Facing  the way the player is aiming, or none for the way the player faces: see `SkillTrapFacing`
	 */
	static ACataclysmMinion* PlaceSkillTrap(AActor* Player, ECataclysmAbilitySlot Slot, const FVector& Location,
											const ACataclysmMinion* Beside = nullptr, const FVector* Facing = nullptr);

	/**
	 * A COPY OF A TRAP, not placed by the player: what Saturation, Trail of Wire and Where They Fall leave of "the last
	 * trap you placed" (`UCataclysmAbilitySystemComponent::QueueLastTrapCopy`; V5a, 2026-11-25, ruled W3, and the owner's
	 * approval of 2026-12-21, by which a trap that holds its own row is copied too). Armed at once. It reserves `Reserve`
	 * Fervour and is refused when the pool cannot hold that, also while Calculated Chaos is held; it lasts exactly
	 * `LifetimeSeconds` (neither stretched by `minion_duration` nor made permanent by "Traps do not expire"); it takes no
	 * older trap away; and it raises no `trap_placed` or `device_placed`, earns no placement Fervour and is not
	 * recorded as the last trap placed. Null too for a trap whose skill does not count (`CountsForScattershotAndCopies`). A
	 * COPY OF A WORN TRAP STANDS ON THE GROUND (a judgement).
	 */
	static ACataclysmMinion* PlaceSkillTrapCopy(AActor* Player, const FCataclysmPlacedTrap& Of, const FVector& Location,
												float Reserve, float LifetimeSeconds);

	/** What this skill trap casts, as `PlaceSkillTrapCopy` needs it to lay another of it. */
	FCataclysmPlacedTrap WhatItCasts() const;

	/** Make this trap cast that: its slot, and the row it holds, with `PlacesTrap` taken off. */
	void CastAs(const FCataclysmPlacedTrap& Trap);

	/**
	 * Whether Scattershot brings `Trap` a second one, and whether it is one the copies are made of: "Traps from Ultimates
	 * and Movement skills do not count" (the owner's approval of 2026-12-21, lines 1, 6, 7 and 8). BY THE SLOT ITS SKILL
	 * WAS MADE FOR, wherever the player has put it; for a trap of a converted slot, whose skill is what the slot holds
	 * now, asked again each time a copy is laid, so a slot given an Ultimate since leaves none (a judgement). By the slot
	 * itself where no skill is found.
	 */
	static bool CountsForScattershotAndCopies(const AActor* Player, const FCataclysmPlacedTrap& Trap);

	/**
	 * Scattershot, "When you place a trap, you have a 10% chance per point to place a second one nearby, which reserves
	 * Fervour as any trap does. Traps from Ultimates and Movement skills do not count": whether the trap `Placed` brings one
	 * now, and where. Rolled once for each trap placed. None while Precision Placement's limit is held: the limit wins (a
	 * judgement of window 2, kept by the approved text). ON THE GROUND beside a worn trap too (a judgement).
	 */
	static bool ScattershotBringsASecondTrap(const AActor* Player, const ACataclysmMinion* Placed, FVector& OutWhere);

	/**
	 * What follows every placing of a skill trap, once it stands and holds its reserve: Precision Placement's reading, for
	 * a trap reserving `ReserveOfOne`; "the last trap you placed", where it counts; `trap_placed` and `device_placed`; and
	 * the Saboteur's Fervour for it.
	 */
	static void TellOfATrapPlaced(AActor* Player, const ACataclysmMinion* Placed, float ReserveOfOne);

	/**
	 * W8, A TRAP THAT CASTS ITS OWN ROW (the War weapon skills, issue #2972, slice WS3; the plan's "reuses the skill-trap
	 * machinery, but casts the row instead of the slot"). A use of a row stating `PlacesTrap=1` calls this
	 * (`UCataclysmSkillTemplate::PlaceItsTrapInstead`), and the trap it places is an ordinary skill trap of
	 * `SkillTrapTypeName` -- so `IsSkillTrap`, `SkillTrapsOf`, the step, the trigger, the trap rows' pricing and events,
	 * every set-off of the trap tree and, since 2026-12-21, Scattershot and the copies of "the last trap you placed" reach
	 * it -- with three differences:
	 * - IT HOLDS `Row` WHOLE (`SkillTrapOwnRow`) and casts that, with `PlacesTrap` taken off, whatever its slot holds
	 *   later, and whether or not that slot is converted into a trap (`SkillTrapStillCasts`);
	 * - ITS ARMING TIME AND TRIGGER RADIUS ARE THE ROW'S `ArmingSeconds` and `TriggerRadius` when it states them, in place
	 *   of `SkillTrapArmSeconds` and `SkillTrapTriggerRadiusCm`, and the player's rows change them as they change those;
	 * - IT RESERVES `SkillTrapReserveFor` ITS SLOT, as a skill trap does, when `bReservesFervour` (a trap skill's own
	 *   trap). The Saboteur rework's slice (a), approved 2026-12-02, reversed this list's judgement of 2026-11-29 that it
	 *   reserved nothing and that the row's cost and cooldown limited it: the owner ruled the trap skills cheap and fast,
	 *   so the reserve is now the limit. With no room it is placed reserving nothing under Calculated Chaos, as
	 *   `PlaceSkillTrap`'s is, and otherwise nothing is placed (`RowTrapCanBePlaced` refuses the press first). A LEFT TRAP
	 *   (`UCataclysmSkillTemplate::LeaveTrapAt`: Vanishing Trap, Grapple, Artillery Barrage) passes false and reserves
	 *   nothing, after the ruled "Mines from this ability reserve no Fervour".
	 * `RoomForTraps` holds for it, as for any skill trap. Raises `trap_placed` and `device_placed` and earns the placement
	 * Fervour, as `PlaceSkillTrap` does. Null, with nothing placed, for a player gone, a row with no slot or no
	 * `PlacesTrap`, a missing type row, or a reserve that does not fit. `Beside` and `Facing` as `PlaceSkillTrap`'s.
	 */
	static ACataclysmMinion* PlaceRowTrap(AActor* Player, const FCataclysmWeaponSkill& Row, const FVector& Location,
										  bool bReservesFervour = true, const ACataclysmMinion* Beside = nullptr,
										  const FVector* Facing = nullptr);

	/**
	 * Whether a trap skill's trap for `Player`'s `Slot` can be placed now: its reserve (`SkillTrapReserveFor`) fits the
	 * pool, by itself or once the traps `RoomForTraps` names are gone, or Calculated Chaos places it reserving nothing.
	 * Asked by `UCataclysmSkillTemplate::CanActivateAbility` so a press that would place nothing is refused before it is
	 * paid for. The Saboteur rework's slice (a), approved 2026-12-02.
	 */
	static bool RowTrapCanBePlaced(const AActor* Player, ECataclysmAbilitySlot Slot);

	/** Whether this trap casts a row it holds (W8), rather than what its player's slot holds. */
	bool bSkillTrapCastsItsOwnRow = false;

	/** The row a W8 trap casts, with `PlacesTrap` taken off. Empty for every other trap. */
	FCataclysmWeaponSkill SkillTrapOwnRow;

	/**
	 * Whether this skill trap may still go off for `Theirs`, its player: a W8 trap always; a trap of a converted slot
	 * only while that slot is still converted (`SlotIsASkillTrap`), as its step and the set-off have always asked.
	 */
	bool SkillTrapStillCasts(const UCataclysmAbilitySystemComponent* Theirs) const;

	/** This trap's trigger radius before the player's rows: its row's `TriggerRadius` for a W8 trap stating one, else 3 m. */
	float SkillTrapBaseTriggerRadiusCm() const;

	/**
	 * W8: whether the row's trap casts it FROM THE TRIGGERING ENEMY'S PLACE. Every shape but a Projectile: a strike is
	 * centred on the enemy that set the trap off, so a trigger radius widened past the strike's own radius still strikes
	 * that enemy (a judgement, the Special trap's ruled "centered on the triggering enemy" made every W8 trap's). A
	 * Projectile flies FROM THE TRAP at that enemy, as Bolt Trap "fires a bolt at the first enemy"; cast from the enemy's
	 * place it would have nowhere to fly.
	 *
	 * AND A ROW WHOSE `ForcedMovement` NAMES Pull OR Drag CASTS FROM THE TRAP TOO (ruled 2026-11-28, Snare Line): its
	 * pull goes toward where the cast is made, so cast from its enemy it would haul that enemy to itself. The definition
	 * carries the reason in full. No other row is changed.
	 */
	static bool RowTrapCastsFromItsEnemy(const FCataclysmWeaponSkill& Row,
										 const UCataclysmAbilitySystemComponent* Owner = nullptr);

	/**
	 * Every living trap and gadget `Player` commands, skill and War alike, each once: the machines the Saboteur's
	 * device options count and answer with ("every machine carrying Type.Trap or Type.Gadget", ruled 2026-11-25).
	 * V5a, 2026-11-25, out of Counterfire's search.
	 */
	static TArray<ACataclysmMinion*> DevicesOf(const AActor* Player);

	/**
	 * Creeping Mines, V5a, 2026-11-25: "Your armed traps creep toward the nearest enemy within 10 metres of them, at 3
	 * metres a second." The speed and the reach are flat stats of the summoner's, with no gameplay attribute, read by
	 * `TrapCreepCmPerSecondFor` and `TrapCreepReachCmFor`.
	 */
	static const TCHAR* TrapCreepMetresPerSecondStat;
	static const TCHAR* TrapCreepReachMetresStat;
	static float TrapCreepCmPerSecondFor(const AActor* Player);
	static float TrapCreepReachCmFor(const AActor* Player);

	/**
	 * Cat's Cradle, V5b2, 2026-11-25: "Each of your traps and gadgets is joined by a wire to every other one within 10
	 * metres. An enemy crossing a wire is pinned for 1 second, no more than once every 4 seconds, and the nearer end
	 * answers: a trap goes off, a gadget fires at it." The reach, the pin's seconds and the seconds an enemy waits before
	 * it can be pinned again are flat stats of the player's, with no gameplay attribute. Nought reach is no wires.
	 * `UCataclysmAbilitySystemComponent::StepCatsCradle` reads them.
	 */
	static const TCHAR* DeviceWireReachMetresStat;
	static const TCHAR* DeviceWirePinSecondsStat;
	static const TCHAR* DeviceWireRepinSecondsStat;
	static float DeviceWireReachCmFor(const AActor* Player);
	static float DeviceWirePinSecondsFor(const AActor* Player);
	static float DeviceWireRepinSecondsFor(const AActor* Player);

	/**
	 * Walking Arsenal, V5b3, 2026-11-25: "Your gadgets walk after you, staying within 8 metres of you, and keep firing as
	 * they move." The 8 is a flat stat of the player's, with no gameplay attribute; nought is no following. See
	 * `WalkAfterSummoner`.
	 */
	static const TCHAR* GadgetFollowWithinMetresStat;
	static float GadgetFollowWithinCmFor(const AActor* Player);

	/**
	 * Whether this machine follows its summoner: it is a gadget, and its summoner holds a reach above nought in
	 * `GadgetFollowWithinMetresStat`. THE ONE TEST, so the two readers cannot differ: `WalkAfterSummoner` walks only
	 * a machine this answers true for, and `UCataclysmFloorContents::ClearTheFloor` carries such a gadget down the
	 * stairs rather than destroying it with the floor. The owner ruled the second on 2026-12-04, choosing
	 * "Following ones come (Recommended)": "A gadget that follows you (through the follow passive) goes down the
	 * stairs with you. A gadget left standing where you placed it is still destroyed." A trap never follows.
	 */
	bool FollowsItsSummoner() const;

	/**
	 * BOLTED TOGETHER, V5c, 2026-11-25: "A gadget you place within 4 metres of another of yours is bolted onto it: one
	 * gadget, with their health added together, that fires all their attacks with 10% more damage for each gadget in
	 * it." The 4 and the 10 are flat stats of the player's, with no gameplay attribute; nought reach is no bolting.
	 * Rulings B1 and BT1-BT4 of 2026-11-25. KEYED ON WHAT A MACHINE IS (`IsGadget`, `DevicesOf`, its slot and its own blow
	 * figure), never on a machine by name.
	 */
	static const TCHAR* GadgetBoltReachMetresStat;
	static const TCHAR* BoltedMorePercentPerGadgetStat;
	static float GadgetBoltReachCmFor(const AActor* Player);
	static float BoltedMorePercentPerGadgetFor(const AActor* Player);

	/**
	 * ONE ATTACK A BOLTED GADGET HOLDS, from a gadget it absorbed (ruled BT3): an attack that gadget made, keyed
	 * generically -- a slot's cast (`Slot` set, the slot that gadget cast) or a brain attack with its own blow figure
	 * (`BlowFigure` above nought, the absorbed gadget's `OwnDamagePerHit`). Never a machine class by name. WITH THE PIN AND THE
	 * DAMAGE OVER TIME THAT ATTACK LAID (`PinSecondsItsBlowsLay`, `DamageOverTimeTagsItsBlowsLay`), so Ballista's bolts pin and
	 * Bolt Turret's bleed from whatever gadget fires them, and neither gives its own to an attack bolted onto it (2026-12-23).
	 */
	struct FBoltedAttack
	{
		ECataclysmAbilitySlot Slot = ECataclysmAbilitySlot::None;
		float BlowFigure = 0.0f;
		float PinSeconds = 0.0f;
		TArray<FGameplayTag> DamageOverTimeTags;
	};

	/** The attacks this gadget holds from those bolted onto it, in the order they were absorbed. Empty for most. */
	TArray<FBoltedAttack> BoltedAttacks;

	/** How many gadgets this one is, itself counted: 1 until another is bolted onto it. */
	int32 GadgetsBoltedIn = 1;

	/**
	 * The "more" on every attack this gadget fires: one plus the player's percent for each gadget in it, when it holds
	 * two or more ("10% more damage for each gadget in it": two bolted deal 20% more); one otherwise.
	 */
	float BoltedMoreMultiplier() const;

	/**
	 * Bolt `Absorbed` onto this gadget (ruled B1, BT4): its attacks, and those it held, join this one's list; its count
	 * joins this one's; this one's maximum and current health each gain its; its reserve moves here, so this one holds
	 * both until it dies; this one's life becomes the later of the two, and one that never expires stays so; and
	 * `Absorbed` is destroyed, which raises no `gadget_destroyed` (only a death does), so it leaves no scrap trap.
	 * OVERCHARGE'S AND OVERCLOCK'S FERVOUR ARE NOT ADDED (2026-12-21): the larger of the two figures stays.
	 */
	void AbsorbGadget(ACataclysmMinion* Absorbed);

	/**
	 * At placing (ruled BT2): the nearest other gadget of `Placed`'s player within the bolt reach, the earlier placed of
	 * two at one distance, absorbs `Placed`, and is returned; null, with nothing done, for a trap, for a player with no
	 * reach, or with no gadget within it.
	 */
	static ACataclysmMinion* BoltOnPlacing(ACataclysmMinion* Placed);

	/**
	 * After a move (V5g; ruled BT2): `Moved`, in placing order, each absorbed into the nearest gadget already standing
	 * from the same list within the bolt reach of `Player`. So the 1.5 m ring merges into the first placed. Returns how
	 * many were absorbed.
	 */
	static int32 BoltAfterMove(AActor* Player, const TArray<ACataclysmMinion*>& Moved);

	/**
	 * Every attack this gadget holds from bolting, fired at `Target` (ruled BT3), each at `BoltedMoreMultiplier`, and at
	 * `AskedShotMultiplier` while a row's shot is made: a slot cast through `CastSlotSkillFromHere`, a brain attack through
	 * `AttackTarget` with its own blow figure. Nothing while already firing them, so none of them fires the list again.
	 * Returns how many fired.
	 *
	 * IN A VOLLEY EACH SLOT CAST IS NOTED IN ITS OWN RECORD of `OfAVolley` (2026-12-21): the second for the first attack
	 * bolted on, and so on; the first is this gadget's own cast's. Null, the default, outside one.
	 */
	int32 FireBoltedAttacksAt(AActor* Target, const FCataclysmVolleyRecords* OfAVolley = nullptr);

	/** Whether this gadget is firing its bolted attacks now. */
	bool bFiringBoltedAttacks = false;

	/** The enemy `StartPlayersSkillFromHere` last aimed at, or null: the target a cast's bolted attacks fire at. */
	TWeakObjectPtr<AActor> LastSkillStartedAt;

	/**
	 * One step of Walking Arsenal for this gadget, `Seconds` long, on the coordinating session's rulings A1 and A2: a
	 * gadget, skill or War alike (never a trap, a scrap trap included), farther along the floor from its summoner than
	 * `GadgetFollowWithinCmFor` starts walking, by the speed its summoner's other followers walk
	 * (`UCataclysmCommand::CommandedWalkSpeedShareOfCommander` of the summoner's walking speed now) times `Seconds`, and
	 * walks until it is within `GadgetRingArriveWithinCm` of its own place on a ring round the summoner
	 * (`GadgetRingPlaceFor`). In every frame, by `Tick`; its step of a quarter of a second only chooses whether it sets off
	 * (`ChooseWhetherToFollow`).
	 *
	 * TO ITS OWN PLACE, AND NOT STRAIGHT AT THE SUMMONER, since 2026-12-03, on the owner's report that with Walking Arsenal
	 * and Cat's Cradle "there's never enough space inbetween the gadgets for the tripwire to actually matter". Walking
	 * straight at the summoner and stopping at the reach, every follower ended at one point behind it, and every wire
	 * between them had next to no length. A gadget within the reach and not walking stays where it was put, so a player
	 * standing still keeps the gadgets where they were placed. It is still not bolted while it walks: only a move
	 * (`MoveEveryGadgetOf`, `PullOtherGadgetsTo`) calls `BoltAfterMove`. Each frame's way ends with it stood on the floor under
	 * it (`StandGadgetOnTheFloor`), searched for from the summoner's height.
	 *
	 * IT KEEPS FIRING AS IT MOVES BECAUSE NOTHING ABOUT ITS FIRING CHANGES. It still `StaysWhereItIsPut`, so its brain
	 * still fires at an enemy in reach on its attack interval, from wherever the step has put it, and a skill gadget still
	 * casts from its own step. A gadget that cannot act does not walk. Returns whether it moved.
	 */
	bool WalkAfterSummoner(float Seconds);
	void ChooseWhetherToFollow();

	/** Whether this gadget is walking to its ring place: set when it is found beyond the reach, cleared on arriving. */
	bool bWalkingToRingPlace = false;

	/** The smallest ring a following gadget walks to, whatever the count: 4 metres. A judgement of 2026-12-03. */
	static constexpr float GadgetRingSmallestRadiusCm = 400.0f;

	/**
	 * The least distance between two neighbours on the ring: 3 metres, a judgement of 2026-12-03. A wire catches within
	 * `DeviceWireCrossingCm` (50 cm) either side of it, a band a metre wide; 3 m gives a creature three times that to
	 * cross, and more than twice the widest body in the dungeon (the Brute's chest sphere, 82.1 cm).
	 */
	static constexpr float GadgetRingNeighbourGapCm = 300.0f;

	/** How near its ring place a following gadget stops: 50 cm, a judgement of 2026-12-03. */
	static constexpr float GadgetRingArriveWithinCm = 50.0f;

	/**
	 * The ring's radius for `Count` following gadgets, in centimetres: the larger of 4 m and the radius that puts
	 * neighbours `GadgetRingNeighbourGapCm` apart, 3 m / (2 sin(pi / Count)), and never above `CapCm` (the follow reach).
	 * One gadget, or none, is at 4 m. With an 8 m reach the cap is first reached at 17 gadgets; past it the gadgets are
	 * spread evenly on the capped ring and neighbours are nearer than 3 m.
	 */
	static float GadgetRingRadiusCm(int32 Count, float CapCm);

	/**
	 * This gadget's place on the ring round `Player`: gadget k of the N living gadgets `Player` has, by placing order, at
	 * the angle 2 pi k / N, fixed in the world so the ring does not turn as the player turns, at `GadgetRingRadiusCm(N,
	 * CapCm)`. DRAWN BACK FROM A WALL: a trace on world-static geometry from the player to the place that hits something
	 * puts the place at the hit, less this gadget's capsule radius, on the player's side. The worlds the tests build have
	 * no navigation mesh, so the place is not projected onto one; and the walk itself is not swept, so a gadget already
	 * beyond a wall still crosses it, as it did before.
	 */
	FVector GadgetRingPlaceFor(const AActor* Player, float CapCm) const;

	/**
	 * Stands `Gadget` on the walking surface under it (`CataclysmEffectPlacement::FloorSurfaceUnder`), searched for from
	 * `SearchFromZ`: its capsule's bottom is put at the surface. Nothing for a minion that is not a gadget, so a trap and a
	 * walking summon are never moved by it, and nothing where no surface is found (every test world that builds no
	 * geometry). Called at a gadget's placing (`Spawn`), from the height it was placed at, and with `bWalking` in every
	 * frame of Walking Arsenal's walk, from its summoner's height: then it goes on without a jump. Returns whether it moved it.
	 *
	 * 2026-12-03, the owner's report "My gadgets are now floating below the floor". Read from the code and not reproduced
	 * on the owner's floor: a placing is held at the caster's height (`UCataclysmSkillTemplate::AimedPointWithin`), which
	 * is inside ground raised above the caster's feet; and a following gadget never changed its height as it walked.
	 */
	static bool StandGadgetOnTheFloor(ACataclysmMinion* Gadget, float SearchFromZ, bool bWalking = false);

	/** The seconds between two device steps: `ACataclysmCharacterBase` steps every device every quarter second. */
	static constexpr float DeviceStepSeconds = 0.25f;

	/**
	 * Creeping Mines for this trap: an armed trap (a War trap is always armed) with no enemy inside its trigger radius moves
	 * toward the nearest enemy within the reach, no further than that enemy. `ChooseWhatToCreepTo` says which, on its step
	 * of a quarter of a second, and `CreepTowardNearestEnemy` moves it by the speed times `Seconds`, in every frame, and
	 * returns whether it moved. Nothing for a trap whose player holds no speed, nor for a worn one.
	 */
	void ChooseWhatToCreepTo();
	bool CreepTowardNearestEnemy(float Seconds);

	/** What this trap creeps to until its next step: an enemy, or with none left the ground beside a depth it stands over. */
	TWeakObjectPtr<AActor> CreepsTo;
	TOptional<FVector> CreepsToGround;
	float CreepCmPerSecond = 0.0f;

	/** Ticks while it has somewhere to go: a minion that walks, a worn trap, a gadget that follows, a trap that creeps. */
	void TickWhileItMoves();

	/**
	 * Scrap Mines, the War vow options' fifth slice, second half, first part, V5b1, 2026-11-25: "When one of your gadgets
	 * expires or is destroyed, it leaves a trap where it stood. The trap fires that gadget's attack once, at double
	 * damage, at the first enemy to come within 3 metres." THE SCRAP TRAP IS A COPY OF THE GONE GADGET'S OWN TYPE, made
	 * inert and marked a trap (`Type.Trap` added to its tags), at half size, reserving nothing (ruled 2026-11-25). So
	 * every rule that counts traps counts it: Creeping Mines moves it, and Counterfire and Lightning Rod can set it off.
	 * It arms after the ordinary arming time, fires once at `ShotMultiplier` of its gadget's attack (a War machine's own
	 * blow, or a skill gadget's slot skill) at the nearest enemy within `TriggerRadiusCm`, and is used up. It lasts the
	 * ordinary 20 s. Generic: it keys on what the gone gadget is (`IsGadget`), never on a machine by name.
	 */
	static ACataclysmMinion* LeaveScrapTrapOf(const ACataclysmMinion* Gone, float ShotMultiplier, float TriggerRadiusCm);

	/** Whether this machine is a scrap trap. See `LeaveScrapTrapOf`. */
	bool IsScrapTrap() const { return bIsScrapTrap; }

	/** A scrap trap's step: armed at its time, it fires at the first enemy within its radius and is used up. */
	bool StepScrapTrap();

	/** A scrap trap's one shot at `Enemy`, at its multiplier, and then it is used up. Returns whether it fired. */
	bool FireScrapTrapAt(AActor* Enemy);

	bool bIsScrapTrap = false;
	float ScrapShotMultiplier = 1.0f;
	float ScrapTriggerRadiusCm = 0.0f;
	float ScrapArmsAtAgeSeconds = 0.0f;
	/** Held while a scrap trap's one shot is made, the only time its `AttackTarget` deals anything. */
	bool bScrapTrapFiring = false;

	/** Every living skill trap `Player` commands, the oldest first by `SpawnOrder`. */
	static TArray<ACataclysmMinion*> SkillTrapsOf(const AActor* Player);

	/** Which of its player's slots this trap casts, or `None` for every minion that is not a skill trap. */
	ECataclysmAbilitySlot SkillTrapSlot = ECataclysmAbilitySlot::None;

	/**
	 * The way its player was aiming when it was placed, along the floor: the way its cast points when it goes off with no
	 * enemy near. Ruled 2026-12-23; until then the way the player faced as it went off.
	 */
	FVector SkillTrapFacing = FVector::ZeroVector;

	/** Whether this trap is a wire that an enemy sets off by crossing it (`FCataclysmSkillShapeParams::bTrapIsAWire`). */
	bool IsAWire() const;

	/**
	 * The two ends of a wire reaching `HalfCm` to each side of this trap, across the way its player aimed when it was
	 * placed. Along the ground, at the trap's own height.
	 */
	void WireEnds(float HalfCm, FVector& OutFrom, FVector& OutTo) const;

	/**
	 * The living enemies that would set this trap off now, the nearest first: everyone within `TriggerCm`, or for a wire
	 * (`IsAWire`), whose half length `TriggerCm` is, everyone standing on it or gone over it since the last step.
	 *
	 * STANDING ON IT is the enemy's middle within `WireTouchCm` of the line, or within its own body's radius when that is
	 * more: the 50 cm the Saboteur's wire between two devices is crossed at (`DeviceWireCrossingCm`). GONE OVER IT is the
	 * straight way from where it stood at the last step crossing the line, so a runner is not missed between two steps a
	 * quarter of a second apart. `StepSkillTrap` keeps where each stood.
	 */
	TArray<AActor*> HostilesThatWouldSetItOff(float TriggerCm) const;

	static constexpr float WireTouchCm = 50.0f;

	/** How far past a wire's reach enemies are watched, so one that runs over it was seen on its near side. */
	static constexpr float WireWatchesPastItCm = 400.0f;

	/** Whether this is a skill trap: a trap placed for a slot. Never a Spike Trap (T15). */
	bool IsSkillTrap() const;

	/**
	 * Whether a trap of `Slot` casts its skill FROM the triggering enemy's place, "centered on the triggering enemy":
	 * the Special, the Support and the Ultimate. The Heavy and the basic attack "fire ... at the nearest enemy", and are
	 * cast from the trap at the nearest living enemy when it triggers (`SkillTrapFiresAtTheNearestEnemy`).
	 */
	static bool SkillTrapCastsAroundItsEnemy(ECataclysmAbilitySlot Slot);

	/** The row of the skill this trap casts: what its player holds in its slot NOW, as `SkillGadgetsSkill` reads it. */
	bool SkillTrapsSkill(FCataclysmWeaponSkill& Out) const;

	/** The damage type of the skill in this trap, whose colours what the trap itself does is drawn in. None without a skill. */
	FName TypeItsTrapIsDrawnAs() const;

	/**
	 * What this trap does on the quarter-second step, called by `GadgetStep` before its refusal of anything that is not
	 * a gadget. ARMED once its age reaches `SkillTrapArmsAtAgeSeconds`; then, on the first step finding an enemy within
	 * `SkillTrapTriggerRadiusCmFor`, the nearest is the triggering enemy and `TriggerSkillTrap` is called. A trap that
	 * cannot act, of a player gone or dead, or whose slot is no longer converted, does nothing. Up to a quarter of a
	 * second late, as every gadget clock is.
	 *
	 * @return whether the trap triggered on this step
	 */
	bool StepSkillTrap();

	/**
	 * Trigger this trap now at `TriggeringEnemy` (T13), or at its own place when that is null (T11): cast its player's
	 * skill once, free, by `StartPlayersSkillFromHere` with `Type.Trap` and not `Type.Deployable` added to its tags; at
	 * the nearest living enemy from here for the Heavy and the basic attack (`SkillTrapNearestEnemyTo`, ruled
	 * 2026-10-21), from the enemy's place for `SkillTrapCastsAroundItsEnemy`. A SKILL THAT CANNOT
	 * BE CAST NEVER TRIGGERS (T8): the trap stays armed and is not used up. A cast that starts raises `trap_triggered`
	 * on the player with the trap's type tags and the enemy, and THEN the trap is used up: destroyed, with no explosion
	 * and no `gadget_destroyed`; or, since traps layer 4, it rearms instead when its player's rearm chance rolls
	 * (`SkillTrapRollsToRearm`). A TRAP STILL WAITING AFTER A TRIGGER THAT KEPT IT IS REFUSED (`WaitsAfterATrigger`),
	 * whatever asks: here, so every way of setting a trap off keeps the one rule.
	 *
	 * @param bEvenForADeadPlayer  true for the traps a player's death sets off (traps layer 5, H8), as the skill gadget's
	 *        death cast is let through (`CastPlayersSkillFromHere`): a dead player is then not refused. False otherwise.
	 * @param bEvenWhileItWaits  true for `GoOffWhereItStands` alone, which spends the trap. False otherwise.
	 * @return whether the cast started, the trap then used up or rearmed
	 */
	bool TriggerSkillTrap(AActor* TriggeringEnemy, bool bEvenForADeadPlayer = false, bool bEvenWhileItWaits = false);

	/**
	 * Whether this trap has gone off, was kept, and has not yet stood out its wait: "It can trigger again only after 3
	 * seconds", the owner's approval of 2026-12-21. While it is, nothing arms it (`ArmSkillTrapsNear`) and nothing sets it
	 * off (`TriggerSkillTrap`, `SetOffSkillTrapsNear`, Counterfire's choice of who answers), so Chain Reaction, Synchronized,
	 * Lightning Rod, Cat's Cradle, Counterfire, Cavalry Charge and every enchantment wait as an enemy does. READ FROM THE
	 * TIME ITS WAIT ENDS and not from whether it is armed yet, so it ends on time wherever the arming timer has not run. A
	 * WORN TRAP'S OWN "once every 3 seconds" is this wait too, a judgement of that day: one rule for every kept trap. Never
	 * true of a trap that has not gone off, nor of one that strikes each enemy once (Vanishing Trap's blades), whose own
	 * text says when it strikes.
	 */
	bool WaitsAfterATrigger() const;

	/**
	 * THE WAR WEAPON SKILLS' SLICE WS4c (issue #2972, the WS4 plan's P16): whether this is a W8 trap whose row says it
	 * strikes each enemy once and is not used up (`TrapStrikesEach=1`, copied by `UCataclysmSkillTemplate::
	 * RowForALeftTrap`). Its step sets it off for every enemy within its trigger radius it has not yet struck, each once;
	 * a triggering by an enemy leaves it standing and armed, the enemy kept in `SkillTrapEnemiesStruck`; it ends when its
	 * life does. Vanishing Trap's blade trap.
	 */
	bool SkillTrapStrikesEachEnemyOnce() const;

	/** The enemies a trap that strikes each once has struck, each once (P16). Empty for every other trap. Read by tests. */
	TArray<TWeakObjectPtr<AActor>> SkillTrapEnemiesStruck;

	/** Whether this trap has already struck `Enemy` (P16), or the group it goes off with has (`WentOffTogetherWith`). */
	bool SkillTrapHasStruck(const AActor* Enemy) const;

	/**
	 * Keep this trap standing for every enemy once, instead of being used up by the first: Gut Wire's skill enchantment
	 * (`UCataclysmSkillTemplate::TrapCutsEachForSecondsStat`, WAR-DAG-H-2, 2026-12-21). Its row strikes each enemy once from
	 * now on (`SkillTrapStrikesEachEnemyOnce`), and every blow it lands is kept in a record of its own
	 * (`WentOffTogetherWith`), so an enemy it cut beside the one that set it off is not cut again. NOT LIFTED BY
	 * `can_shotgun`: "once each" is the sentence. Its life is the caller's. CALLED BY `CastAs`, so Scattershot's second wire
	 * and every copy of one keep such a record too (2026-12-22), and by a load.
	 */
	void StayForEachEnemyOnce();

	/** Whether `StayForEachEnemyOnce` was called on it. Saved, because its own row does not say it. */
	bool bSkillTrapStaysForEach = false;

	/**
	 * THE WAR WEAPON SKILLS' SLICE WS4c (issue #2972, P20): set this skill trap off where it stands, with no enemy
	 * setting it off (`TriggerSkillTrap` with none, which casts at the trap's own place, T11), and make sure it is gone
	 * afterwards: a trap a rearm chance or Reinforced Housing would keep standing is destroyed here, because "any remaining
	 * mines detonate" spends them (a judgement). A trap whose cast cannot start (its player dead, its skill uncastable)
	 * is left standing, as a trap that cannot cast is everywhere else. Called by `UCataclysmSelfBuffSkill::EndAbility` for
	 * Death by a Thousand Cuts' mines; public so a test can drive it. A MINE STILL WAITING AFTER A TRIGGER GOES OFF TOO, the
	 * one exception to `WaitsAfterATrigger`: "any remaining mines detonate", and it is spent (2026-12-21).
	 *
	 * @return whether the cast started
	 */
	bool GoOffWhereItStands();

	/** Its age at which it arms, set when it is placed. */
	float SkillTrapArmsAtAgeSeconds = 0.0f;

	/**
	 * Whether `SkillTrapOwnRow` is the blast a move or a volley leaves (`UCataclysmSkillTemplate::RowForALeftTrap`) and
	 * not the trap skill's own row (`RowForItsTrap`). Set by `PlaceRowTrap`, whose only caller placing a left trap
	 * reserves no Fervour, and carried to a copy. Read by a save, which rebuilds the row from the held skill at the load
	 * (2026-12-04).
	 */
	bool bSkillTrapOwnRowIsALeftTrap = false;

	/**
	 * Begin this skill trap's arming, at placing and after a trigger that kept it: unarmed, to arm `Seconds` from now.
	 * ARMED AT THAT EXACT TIME, by a one-shot timer that arms it and runs `StepSkillTrap` (so it looks for an enemy then),
	 * and not at the next quarter-second step, which held every arming time between two steps to the later one: until
	 * 2026-11-25 an arming-speed bonus below a third armed at the full second (the C1 plan's finding, ruled). `Seconds` of
	 * nought arms it now and looks for an enemy on the next tick, so nothing is set off inside the press that placed it.
	 */
	void BeginSkillTrapArming(float Seconds);

	/**
	 * Makes this skill trap WORN by `Wearer`: from now on it keeps its place on the wearer (`KeepOnItsWearer`, each tick
	 * and before each step), and each time it goes off it is armed again `RearmSeconds` later instead of being used up.
	 * Snare Line's skill enchantment, WAR-WHP-S-2, accepted 2026-12-13: "Your Snare Line is worn instead of placed: it
	 * follows you and lashes out at the first enemy to come within 4 meters of you, once every 3 seconds". ITS LIFE AND
	 * ITS RESERVE ARE THE PLACED TRAP'S (ruled Q2 of batch 7: "worn 20 s, still reserving 5 Fervour"). Nothing for a
	 * trap that is not a skill trap, or for `RearmSeconds` of nought or less.
	 */
	void WearOn(AActor* Wearer, float RearmSeconds);

	/** Whether this trap is worn (`WearOn`). */
	bool IsWorn() const { return WornRearmSeconds > 0.0f && WornBy.IsValid(); }

	/**
	 * Moves a worn trap to its wearer's place, at the height it was put on at relative to the wearer. Answers whether it
	 * moved. Nothing for a trap that is not worn.
	 */
	bool KeepOnItsWearer();

	/**
	 * Takes off (destroys) every worn skill trap `Player` has on `Slot`, releasing what each reserves as any trap taken
	 * away does. Ruled Q3 of batch 7, 2026-12-13: "a new press replaces the worn trap". Answers how many it took off.
	 */
	static int32 TakeOffWornTrapsOf(const AActor* Player, ECataclysmAbilitySlot Slot);

	/** The seconds a worn trap waits after each lash before it is armed again; nought for a trap that is not worn. */
	float WornRearmSeconds = 0.0f;

	/** Who wears it. */
	TWeakObjectPtr<AActor> WornBy;

	/** How far above the wearer's place it stood when it was put on, kept as the wearer moves up or down. */
	float WornHeightAboveWearerCm = 0.0f;

	/** The arming timer's call: arm this trap, then run its step. See `BeginSkillTrapArming`. */
	void SkillTrapArmingTimeReached();

	/**
	 * Tell this trap's player it has armed: `trap_armed`, with the trap's tags, naming the trap. The War vow options'
	 * fourth slice, V4a, 2026-11-25, ruled: raised wherever a skill trap becomes armed (its timer, its step, an arming
	 * action and an arming time of nought), and by a War machine trap when it is placed, since it has no arming step.
	 * RAISED AT DEPTH NOUGHT: an arming inside a row's action (`arm_traps_nearby`, Trail of Wire's copy) would be dropped
	 * by `ActOnEvent`'s depth of one, so it waits for the next tick then. Nothing for a trap with no player.
	 */
	void AnnounceTrapArmed();

	/** The one-shot timer `BeginSkillTrapArming` sets. */
	FTimerHandle SkillTrapArmingTimer;

	/** Whether it is armed. */
	bool bSkillTrapArmed = false;

	/**
	 * How many times it has triggered, the one under way included: once before it is used up, or more for a trap that is
	 * kept. Read by `TrapDamageNamingTrap` for the blow's own triggering, and by `WaitsAfterATrigger`.
	 */
	int32 SkillTrapTriggersMade = 0;

	/** Whether Reinforced Housing's reserve is held on this trap, from the trigger that first found room for it. */
	bool bReinforcedHousingHeld = false;

	/**
	 * The skill trap whose cast `Delivery` is a blow of, or null, read as `SkillGadgetCasting` reads a gadget: the actor
	 * the delivery carries, then its skill's `FreeRepeatCastBy`. Read by `UCataclysmSkillEffects::ApplyHit` to price
	 * the blow with the player's `Type.Trap` `minion_damage` rows (T10). A TRAP IS USED UP AS ITS CAST STARTS, so a
	 * blow landing after that (a shot in flight) finds no trap here; since traps layer 3b (#2462) `ApplyHit` then finds
	 * the used-up trap on its player by identity (`UCataclysmAbilitySystemComponent::SpentSkillTrapNamed`) and prices
	 * the blow as the trap's all the same.
	 */
	static const ACataclysmMinion* SkillTrapCasting(const struct FCataclysmHitDelivery& Delivery);
	static const ACataclysmMinion* SkillTrapCasting(const class UGameplayAbility* Skill);

	/**
	 * WHAT THE PLAYER SEES OF IT (T12): its stand-in body DIM WHILE ARMING AND LIT WHEN ARMED, through the engine basic
	 * shape material's `Color` parameter. Its trigger radius is not drawn. The colour each state is drawn in, and the
	 * one this trap was last given, which tests read because a test world draws nothing.
	 */
	static FLinearColor SkillTrapTintFor(bool bArmed);
	FLinearColor SkillTrapTintShown = FLinearColor::Black;

	/** Give the stand-in body the colour of the state this trap is in now. */
	void ShowSkillTrapTint();

	/**
	 * TRAPS LAYER 2 (ruled 2026-10-21, L3, and the heavy trap's aim on the same day): whether a trap of `Slot` FIRES AT
	 * THE NEAREST LIVING ENEMY WHEN IT TRIGGERS. "When triggered, it fires your basic attack at the nearest enemy" and
	 * "When triggered, it fires your heavy attack at the nearest enemy": the same words, the same reading, so the basic
	 * attack and the Heavy. The Special, the Support and the Ultimate stay on the triggering enemy, "centered on the
	 * triggering enemy" (`SkillTrapCastsAroundItsEnemy`).
	 */
	static bool SkillTrapFiresAtTheNearestEnemy(ECataclysmAbilitySlot Slot);

	/**
	 * The nearest living enemy to this trap now, for a trap set off by `TriggeringEnemy`, nearest first as
	 * `HostilesWithin` answers. SEARCHED NO FARTHER THAN THAT ENEMY STANDS: anything nearer stands within that distance.
	 * Through `StepSkillTrap` the two are always one enemy, since the step's triggering enemy is already the nearest within
	 * the trigger radius; they differ only for a trap set off by an enemy named some other way. THE TRIGGERING ENEMY
	 * ITSELF when the search finds nothing living, and null for null (T11).
	 */
	AActor* SkillTrapNearestEnemyTo(AActor* TriggeringEnemy) const;

	/**
	 * TRAPS LAYER 3 (ruled 2026-10-21, M2): "Traps do not expire, they remain armed until triggered" is
	 * `TrapsDoNotExpireStat`, a flag: A TRAP PLACED WHILE IT IS HELD HAS NO LIFE SPAN (M2 (a)), taken at placing. It is
	 * the player's, asked with `Type.Trap` alone, so a row requiring nothing or `Type.Trap` reaches it. No gameplay
	 * attribute and no base. M1's "+1-6 to max trap count" went with the cap in issue #2787 and became "Your traps
	 * reserve 5%-25% reduced Fervour", read by `UCataclysmCommand::ReserveFor`.
	 */
	static const TCHAR* TrapsDoNotExpireStat;

	/**
	 * DELAYED FUSE, "cannot be accidentally triggered by you or your gadgets during the arming period", ruled by the
	 * coordinating session on 2026-11-25 (the C1 plan): a flag of the player's, asked with `Type.Trap`, under which
	 * `SetOffSkillTrapsNear` passes over a trap not yet armed. Neither the player nor a gadget ever sets off a trap by
	 * standing near it; a row action does (a gadget destroyed, a trap triggered, the player's death), and those all come
	 * through there. No gameplay attribute and no base.
	 */
	static const TCHAR* TrapsNotSetOffWhileArmingStat;

	/** Whether a skill trap `Player` places now has no life span: the no-expire flag, read as above nought. */
	static bool SkillTrapsDoNotExpireFor(const AActor* Player);

	/**
	 * WHAT THIS TRAP'S CAST TOOK FROM THE ENEMY THAT SET IT OFF, for the slow's ailment rule. The owner, 2026-10-21:
	 * "Follow the tenth rule" — "The slow lands only if the trap's cast then hits that same enemy for at least a tenth of
	 * its maximum health." SINCE THE OWNER'S RULING OF 2026-11-26 the rule is a blow that dealt more than nought, its
	 * shield's part counted, and no longer a tenth. `TriggerSkillTrap` names the enemy and clears the figure before the cast starts;
	 * `UCataclysmSkillEffects::ApplyHit` keeps the largest blow's `DealtToHealth` on that enemy while the cast is the
	 * trap's (`NoteSkillTrapBlowOn`); `trap_triggered` then carries it as its amount. A blow landing after the trap is
	 * used up (a shot in flight) is not counted here: it is judged at its own blow, by
	 * `UCataclysmAbilitySystemComponent::LayALateSkillTrapSlow` (brief 60c; traps layer 3b).
	 */
	TWeakObjectPtr<AActor> SkillTrapTriggeringEnemy;
	mutable float SkillTrapTookFromItsEnemy = 0.0f;

	/**
	 * The record of whom the traps set off together with this one have struck, while they go off: a ring a self buff left
	 * and sets off as it ends (`UCataclysmSelfBuffSkill::SetOffTheRing`, Death by a Thousand Cuts' "When the frenzy ends,
	 * any remaining mines detonate simultaneously"). `UCataclysmSkillTemplate::HitTargets` asks it for the blows of this
	 * trap's cast, so an enemy in reach of several of the ring's traps is struck by the first (`FCataclysmStruckOnce`, the
	 * shotgun stat ruled 2026-12-05). Null for a trap an enemy sets off on its own, whenever it comes, and for a ring
	 * whose skill can shotgun. BUT ONE THAT STAYS FOR EACH ENEMY ONCE HAS A RECORD OF ITS OWN (`StayForEachEnemyOnce`).
	 */
	TSharedPtr<FCataclysmStruckOnce> WentOffTogetherWith;

	/** Keep `DealtToHealth` if `Struck` is the enemy that set this trap off and the blow is the largest on it so far. */
	void NoteSkillTrapBlowOn(const AActor* Struck, float DealtToHealth) const;

	/**
	 * TRAPS LAYER 4 (ruled 2026-10-21 by the coordinating session, F1 to F12): four hooks on a trap's own blow, each a
	 * stat of the player asked with `Type.Trap` alone, as layer 3's reads are, so a row requiring nothing or `Type.Trap`
	 * reaches it. No gameplay attribute and no base.
	 *
	 * "Triggered traps have a 25%-50% chance to reset and rearm after 3 seconds instead of being consumed" is
	 * `TrapRearmChanceStat`, a chance in per cent ROLLED AT EVERY TRIGGER (F2). A trap that passes STAYS where it is,
	 * unarmed, and ARMS AGAIN after `SkillTrapKeptSeconds`, as every trap that is kept does since 2026-12-21 (the ordinary
	 * arming time until then), so it cannot trigger twice on one step; its life span runs on from its placing and it still
	 * counts among its player's traps (F1). Its `trap_triggered` is raised as at every trigger, and it is not kept among its
	 * player's used-up traps, since it is not used up (F3).
	 *
	 * "Traps deal 100%-200% increased damage to the first enemy that triggers them" is `TrapDamageToTriggeringEnemyStat`,
	 * an increase joined to the trap rows' increases on every blow of a trigger's cast on THE ENEMY THAT SET THAT TRIGGER
	 * OFF, and on no other enemy the cast strikes; a late blow of the cast included (F4, T13).
	 *
	 * "Traps deal bonus damage equal to 5%-10% of the triggering enemy's maximum HP" is
	 * `TrapTriggeringEnemyMaxHealthDamageStat`, a share in per cent of that enemy's maximum health ADDED FLAT BEFORE THE
	 * INCREASES (F5, as the skill gadget's S5 d), ONCE PER TRIGGER, on the first blow of its cast on that enemy (F6), and
	 * in full against a boss (F7).
	 *
	 * "Traps deal 30%-50% of their damage as a DoT over 3 seconds to triggered enemies" is `TrapDamageOverTimeShareStat`:
	 * AN EXTRA DAMAGE OVER TIME ON TOP OF THE BLOW, which is unchanged (F8), worth the share of what the blow took from
	 * health, over `SkillTrapDamageOverTimeSeconds`. ONLY ON THE ENEMY THAT SET THE TRAP OFF; a generic damage over time,
	 * not an ailment; refreshed, not stacked; and ONLY WHEN THE BLOW MEETS THE AILMENT RULE (F9: the owner holds that rule
	 * for every lasting effect a trap lays on an enemy): since the owner's ruling of 2026-11-26 a blow that dealt more
	 * than nought, its shield's part counted; until then a tenth of that enemy's maximum health (#917).
	 *
	 * The fifth sentence, "Enemies killed by traps explode", is an action on `kill`:
	 * `UCataclysmAbilitySystemComponent::ExplodeVictimForKillingBlowAction`.
	 */
	static const TCHAR* TrapRearmChanceStat;
	static const TCHAR* TrapDamageToTriggeringEnemyStat;
	static const TCHAR* TrapTriggeringEnemyMaxHealthDamageStat;
	static const TCHAR* TrapDamageOverTimeShareStat;

	/** The 3 seconds of "as a DoT over 3 seconds", the sentence's own number. */
	static constexpr float SkillTrapDamageOverTimeSeconds = 3.0f;

	/** `Player`'s chance in per cent that a trap of its rearms when it triggers, or nought. */
	static float SkillTrapRearmChanceFor(const AActor* Player);

	/** Whether a trap of `Player`'s triggering now rearms: its chance rolled, where 100 is always and nought never. */
	static bool SkillTrapRollsToRearm(const AActor* Player);

	/** `Player`'s increases, as a fraction, of a trap's blows on the enemy that set the trap off, or nought. */
	static float SkillTrapIncreaseOnItsEnemyFor(const AActor* Player);

	/** `Player`'s share in per cent of the triggering enemy's maximum health a trigger's first blow on it adds, or nought. */
	static float SkillTrapShareOfItsEnemysHealthFor(const AActor* Player);

	/** `Player`'s share in per cent of a trap's blow on the enemy that set it off laid on it over time, or nought. */
	static float SkillTrapShareAsDamageOverTimeFor(const AActor* Player);

	/**
	 * Lay `Player`'s share of `DealtToHealth`, what a blow of its trap's cast took from `Struck`, the enemy that set the
	 * trap off, on `Struck` as a generic damage over time over `SkillTrapDamageOverTimeSeconds`, when the blow dealt
	 * more than nought (`Landed`, its shield's part included, when given; the owner's ruling of 2026-11-26, a tenth of
	 * its maximum health until then). Whether anything was laid or refreshed. Asked by `UCataclysmSkillEffects::ApplyHit`.
	 */
	static bool LaySkillTrapsDamageOverTime(AActor* Player, AActor* Struck, float DealtToHealth,
											FName SkillRow = NAME_None, float Landed = -1.0f);

	/** Whether this trigger's share of its enemy's maximum health has been added, by its first blow on it. */
	mutable bool bSkillTrapGaveItsEnemysHealthShare = false;

	/**
	 * TRAPS LAYER 5 (ruled 2026-10-22 by the coordinating session, H1 to H11, and by the owner on H5): what two row
	 * actions do to the player's OTHER traps. `UCataclysmAbilitySystemComponent::ArmTrapsNearbyAction` and
	 * `TriggerTrapsNearbyAction` call these. ONLY THE PLAYER'S OWN SKILL TRAPS (H1), as `SkillTrapsOf` finds them: never
	 * a Spike Trap (T15) and never another player's. MEASURED ALONG THE FLOOR FROM `Place` (H3): where the trap that
	 * triggered stood, or the gadget destroyed; `Except`, the trap that triggered, is never one of them. "NEAREST" IS ONE
	 * TRAP, by that distance, the older of two at one distance (the lower `SpawnOrder`).
	 *
	 * "Arms instantly" ARMS A STANDING, UNARMED TRAP NOW, as if its arming time had passed, and drawn armed (H2): it does
	 * not set it off, raises no `trap_placed`, and changes nothing of its life span or the cap. An armed trap is left
	 * alone, and since 2026-12-21 so is one waiting after a trigger (`WaitsAfterATrigger`): neither is counted, so "the
	 * nearest" is the nearest that can be armed. How many were armed.
	 */
	static int32 ArmSkillTrapsNear(const AActor* Player, const FVector& Place, float RadiusCm, bool bNearestOnly,
								   const AActor* Except);

	/**
	 * RECORDS THE PLAYER'S STANDING TRAPS TO SET OFF within `RadiusCm` of `Place`, or every one when `Place` is null (the
	 * player's death, H8): armed and unarmed alike (H4). The player's outermost drain,
	 * `UCataclysmAbilitySystemComponent::DrainQueuedSkillTrapSetOffs`, sets each off at depth nought by its ordinary
	 * `TriggerSkillTrap`, at its own triggering enemy, `SkillTrapEnemyForAForcedTrigger` (H6): a whole trigger, every
	 * event of it answered (G-1 (a)). THE CHAIN GUARD (H5 (b), the owner's): a trap in the player's
	 * `SkillTrapsSetOffThisChain` is never chosen, and each trap is added to it WHEN RECORDED, so each trap goes off at most
	 * once in a chain. The list is taken once. A trap that cannot act, or whose slot is no longer converted, is not
	 * chosen, as its own step does nothing then. Nor is one waiting after a trigger (`WaitsAfterATrigger`, 2026-12-21),
	 * nor, for a player holding `TrapsNotSetOffWhileArmingStat` (Delayed Fuse, 2026-11-25), one not yet armed.
	 * `bEvenForADeadPlayer` for the player's death alone. How many recorded.
	 */
	static int32 SetOffSkillTrapsNear(AActor* Player, const FVector* Place, float RadiusCm, bool bNearestOnly,
									  const AActor* Except, bool bEvenForADeadPlayer, float SeenLaterSeconds = 0.0f);

	/**
	 * HOW MUCH LATER THAN ITS BLOWS ITS NEXT GOING OFF IS SEEN: for a trap set off by a body that is still seen in the air above it (Cavalry Charge
	 * throws its load down on it). A picture's figure; no rule reads it, and it is nought again once the trap has gone off.
	 */
	float NextSetOffIsSeenLaterSeconds = 0.0f;

	/**
	 * THE TRIGGERING ENEMY OF A TRAP SET OFF BY A ROW (H6 (a)): the nearest living enemy within this trap's own trigger
	 * radius, as its step would find it, or null, and then it casts at its own place with no triggering enemy (T11).
	 */
	AActor* SkillTrapEnemyForAForcedTrigger() const;

	/**
	 * TRAPS LAYER 6 (ruled 2026-10-22 by the coordinating session, J1 to J10, J2 changed): a nearby gadget fires at a
	 * trap's enemy, and a trap pulls enemies into its blast.
	 *
	 * "When a trap is triggered near an active gadget, the gadget fires an immediate bonus shot at the triggering enemy, no
	 * more than once a second" and "For every 3 traps triggered, your nearest gadget fires a massive overcharged shot dealing 200%-400% of its
	 * normal damage" are the row action `UCataclysmAbilitySystemComponent::GadgetFiresAtTrapEnemyAction`, which chooses
	 * the gadget by `GadgetThatCanFireNearestTo` and has it fire, once the acting row has finished, by
	 * `FireSkillGadgetAtTrapEnemy` or, for a machine, by `AnswerWithItsOwnBlow`. EVERY GADGET SINCE 2026-12-21, by the
	 * owner's approval of the Saboteur's changes (line 5): a Bolt Turret and a Ballista fire too. Until then only a gadget
	 * an enchantment makes did (J2, under a mandate that kept War's gadgets out and no longer holds).
	 *
	 * WHETHER THIS GADGET CAN FIRE A SHOT A ROW ASKS OF IT: a gadget standing and able to act, with an attack to make. A
	 * skill gadget's is its skill, while its slot is still converted. A machine's is its own blow, or one bolted onto it,
	 * so an Effigy, which has none, is passed over for the next nearest (a judgement of 2026-12-21).
	 */
	bool CanFireAShot() const;

	/**
	 * Whether that shot reaches `Enemy` from here: a skill gadget's by its skill's reach, a machine's by its own, or by a
	 * bolted skill's. Ruled 2026-12-23, for the gadget a row chooses.
	 */
	bool CanFireAShotAt(const AActor* Enemy) const;

	/**
	 * The wearer's gadget nearest `Place` along the floor that can fire a shot (`CanFireAShot`), within `RadiusCm` of it,
	 * or at any distance for a radius of nought (J1, J5); the older of two at one distance (the lower `SpawnOrder`). Null
	 * for none. WITH AN `Enemy`, only one whose shot reaches it (`CanFireAShotAt`, 2026-12-23).
	 */
	static ACataclysmMinion* GadgetThatCanFireNearestTo(const AActor* Player, const FVector& Place, float RadiusCm,
														const AActor* Enemy = nullptr);

	/**
	 * This machine's own blow at `Enemy`, now, for a row that asks it to answer: Counterfire's and Cat's Cradle's at the
	 * whole of it, and since 2026-12-21 Coordinated Strike's, Synchronized's, Power Surge's and the two enchantments' shots
	 * at `DamageMultiplier` of it. AT ONCE AND NOT AS A BOLT, as ruled 2026-12-10 for every blow its brain does not
	 * choose, so neither a wall nor its reach stops it. ITS CLOCK IS LEFT AS IT WAS. Nothing for an enemy gone or dead, or
	 * a machine dead or unable to act. Whether it struck.
	 */
	bool AnswerWithItsOwnBlow(AActor* Enemy, float DamageMultiplier);

	/**
	 * The "more" on the shot a row asks of this gadget, 1 for every attack of its own choosing. On its own blow
	 * (`BlowFiguresNow`) and on every attack bolted onto it (`FireBoltedAttacksAt`), so a shot of a gadget made of several
	 * is at the row's damage as a whole: Power Surge's discharge at 40% strikes with each bolted attack at 40% too (a
	 * judgement of 2026-12-21; until then the bolted ones struck whole).
	 */
	float AskedShotMultiplier = 1.0f;

	/**
	 * This skill gadget fires once, now, at `Enemy` (J2, J3): it casts its player's skill by the path its clock casts by,
	 * `CastPlayersSkillFromHere`, aimed at `Enemy` where the skill reaches it from here (2026-12-23), free, priced and announced as its clock's
	 * cast (its gadget rows, its `deployable_hit`, its kills), with `ShotDamageMultiplier` a "more" on the whole of that
	 * one cast (J6). ITS CLOCK IS LEFT AS IT WAS: `bSkillGadgetHasCast` and `LastSkillGadgetCastAtAgeSeconds` are not
	 * touched. Nothing for an enemy gone or dead, or a gadget that is no skill gadget, dead or unable to act. Whether it
	 * fired; each counted in `SkillGadgetTrapShotsMade` and in `SkillGadgetCastsMade`.
	 */
	bool FireSkillGadgetAtTrapEnemy(AActor* Enemy, float ShotDamageMultiplier);

	/** How many shots it has fired at a trap's enemy. Read by tests. Each is counted in `SkillGadgetCastsMade` too. */
	int32 SkillGadgetTrapShotsMade = 0;

	/**
	 * "When a trap triggers, all enemies within 4-6 meters are pulled toward the blast center" is `TrapPullRadiusStat`, a
	 * flat figure in metres of the player's, asked with `Type.Trap` alone as layer 3's reads are (J7). Read in
	 * `TriggerSkillTrap` BEFORE THE CAST, by `PullEnemiesToThisSkillTrap`, so the pulled are in the blast. No gameplay
	 * attribute and no base.
	 */
	static const TCHAR* TrapPullRadiusStat;

	/** How near the trap a pull brings each enemy, in centimetres: 1 m (J8), a number under the owner's delegation. */
	static constexpr float SkillTrapPullsToCm = 100.0f;

	/** `Player`'s pull radius in centimetres, or nought with no row. */
	static float SkillTrapPullRadiusCmFor(const AActor* Player);

	/**
	 * Pull every living enemy within `SkillTrapPullRadiusCmFor(Player)` of this trap along the floor toward it, each to
	 * `SkillTrapPullsToCm` from it (J8), by `UCataclysmSkillEffects::ApplyPullFrom` with `Player` as the instigator and
	 * its rules unchanged: the instigator's health ceiling, a running skill's immunity, crowd control resistance, the
	 * halving of a second displacement within 5 s, the swept move and the stagger. A BOSS IS PULLED, as every
	 * displacement moves one. One already within the 1 m is not moved. How many were pulled.
	 */
	int32 PullEnemiesToThisSkillTrap(AActor* Player);

	/**
	 * The chaos pool a killed minion leaves, where its commander carries `minions_leave_chaos_pools`: its radius in
	 * centimetres, how long it lasts in seconds, and the percent of the dead minion's own blow a sweep deals. Ruled
	 * 2026-10-06 by the coordinating session under the owner's delegation; the row's sentence states none of them.
	 *
	 * 3 METRES IS Summon Imp's `Radius`. 4 SECONDS IS the commonest `GroundDuration` among the rows that leave
	 * ground. 10 IS the share a row's zone deals, `UCataclysmSkillTemplate::RowZonePercentPerSweep`, which is the
	 * smallest an authored row states.
	 */
	static constexpr float ChaosPoolRadiusCm = 300.0f;
	static constexpr float ChaosPoolSeconds = 4.0f;
	static constexpr float ChaosPoolPercentOfOwnBlow = 10.0f;

	/**
	 * Leave this minion's chaos pool where it stands, if its commander's row says so and it is a minion by its
	 * type's tags. Called by `HandleDeath`, which is the one way a minion is killed.
	 *
	 * NOT CALLED FOR A MINION THAT IS REMOVED WITHOUT BEING KILLED. One whose time ran out and one a closing rift
	 * took are destroyed without `HandleDeath`, and leave nothing.
	 *
	 * THE POOL IS ITS COMMANDER'S, so every row of the commander's that a zone reads reaches it, asked with the
	 * dead minion's type tags. It deals Chaos damage.
	 *
	 * @return the pool, or null when none was left
	 */
	ACataclysmGroundZone* LeaveChaosPool();

	/**
	 * Remember what the skill that summoned this one states its explosion is,
	 * so a death can use them.
	 *
	 * TOLD AT THE SUMMONING RATHER THAN READ AT THE DEATH. The radius and the
	 * damage are the skill row's, and a dying minion has no way back to the
	 * ability that made it. `Ritualist_keystone_b_kB` Every One Bursts says
	 * "with the radius and damage of the skill that brought it", so the two
	 * figures have to travel with the minion. Issue #1515.
	 *
	 * A MINION NOBODY TOLD KEEPS ZEROES AND NEVER EXPLODES ON ITS DEATH, which
	 * is the deployable shape's case: `UCataclysmDeployableSkill` states no
	 * explosion radius, so a ballista dying leaves a body exactly as it does
	 * now.
	 *
	 * ONLY THE RADIUS COMES FROM THE SKILL, SINCE ISSUE #1515. What the
	 * explosion is worth is the minion's own, taken from its type row at the
	 * summoning, so nothing about a minion's blow reads the summoner's weapon.
	 */
	UFUNCTION(BlueprintCallable, Category = "Cataclysm|Minion")
	void RecordExplosionRadius(float RadiusCm);

	/** Hit the nearest enemy in reach. Called by tests. */
	UFUNCTION(BlueprintCallable, Category = "Cataclysm|Minion")
	void AttackOnce();

	virtual UAbilitySystemComponent* GetAbilitySystemComponent() const override;

	/**
	 * This one's own numbers, taken from its type's row when it was given one.
	 *
	 * PER INSTANCE RATHER THAN PER CLASS, WHICH IS THE WHOLE POINT. A ballista
	 * and a spike trap are both this class and must not share a reach or a
	 * firing rate. They start at the defaults above so a minion spawned without
	 * a type behaves exactly as every minion did before issue #622.
	 *
	 * REACH AND NOTICE RADIUS FOLLOW THE SUMMONER'S `minion_range` LIVE, re-read
	 * by the army's step since step 3 (2026-12-20).
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Minion")
	float ReachCm = DefaultReachCm;

	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Minion")
	float NoticeRadiusCm = DefaultNoticeRadiusCm;

	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Minion")
	float AttackIntervalSeconds = DefaultAttackIntervalSeconds;

	/** See `ActsFromSeconds`. */
	float ActsFrom = 0.0f;

	/**
	 * What this one's death explodes: how wide, and what it is worth.
	 *
	 * THE RADIUS IS THE SUMMONING SKILL'S and arrives through
	 * `RecordExplosionRadius`; the share is this kind's own, read from
	 * `game/Data/MinionTypes.csv` at the summoning. Both are zero until
	 * something says otherwise, and a zero in either refuses the explosion
	 * rather than making a silent one of no size.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Minion")
	float ExplosionRadiusCm = 0.0f;

	/**
	 * Set as this minion's own blast begins, which ends in its destruction, so nothing sets it off again from inside it:
	 * a blast's kill can raise the Abomination, which releases minions, and under Made Room each release is a detonation
	 * (2026-12-21). `UCataclysmDetonation`'s `MayDetonate` reads it.
	 */
	bool bGoingOff = false;

	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Minion")
	float ExplosionPercentOfOwnDamage = 0.0f;

	/**
	 * Whether it goes to its target or stays where it was put.
	 *
	 * READ OFF THE TYPE'S MOVE SPEED RATHER THAN SET BY THE SKILL. A bolt
	 * turret, a ballista and a spike trap all state a move speed of zero in
	 * `game/Data/MinionTypes.csv`, which is what makes a deployable a thing that
	 * stays put; an imp states 4.4 and a mote 5.5. So the difference between the
	 * Summon shape and the Deployable shape is where the thing is placed, and
	 * whether it then walks is a property of what was placed.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Minion")
	bool bStaysWhereItIsPut = false;

	//~ Driven by ACataclysmEnemyController
	/**
	 * `ReachCm`, CUT TO CONTACT FOR A LIVING BOMB (the Second Rite's option 2, slice C of the Death Cataclysm's finishing,
	 * 2026-11-26): "Your minions run at the nearest enemy and detonate on contact". See
	 * `UCataclysmDetonation::AttackReachCmFor`.
	 */
	virtual float AttackReachCm() const override;
	virtual float SightRadiusCm() const override { return NoticeRadiusCm; }
	virtual float SecondsBetweenAttacks() const override { return AttackIntervalSeconds; }

	/**
	 * A DEPLOYED GADGET NEVER WALKS, AND THIS IS WHAT SAYS SO TO THE BRAIN.
	 * `bStaysWhereItIsPut` was computed by `Spawn` from the type's move speed
	 * and read by nothing at all until issue #1517 gave a minion something to
	 * walk toward.
	 */
	virtual bool StaysWhereItIsPut() const override { return bStaysWhereItIsPut; }

	/**
	 * Walk at 1.25 times its summoner's walking speed now, or at `UncommandedWalkSpeedCmPerSecond` when there is no
	 * summoner to read. Nothing for a minion that stays where it is put. Issue #2793, the owner's ruling of 2026-11-20:
	 * "Your minions movespeed should be equal to 1.25 of your own. That way they actually keep up." Beside a summoner that
	 * is walking, its summoner's own speed (`UCataclysmCommand::HeldToTheCommandersPace`, issue #3023).
	 *
	 * NO HASTE OR SLOW OF ITS OWN IS APPLIED, because none ever was: until this a summoned minion walked at its type's
	 * speed, written once at the summoning. A thrall's own do apply; see `ACataclysmEnemyCharacter::RefreshWalkSpeed`.
	 *
	 * RUN EVERY FRAME BY `Tick` for a minion that walks, which is what makes it follow its summoner's buffs and slows.
	 * PUBLIC SO A TEST CAN DRIVE IT WITHOUT TICKING A WORLD.
	 */
	void RefreshWalkSpeed();

	/** What moves or changes with every frame. Only a minion with somewhere to go ticks at all (`TickWhileItMoves`). Issue #2793. */
	virtual void Tick(float DeltaSeconds) override;

	/**
	 * What it walks at with no summoner to read, in centimetres a second: its type row's move speed, written by
	 * `Spawn`, or the class default for a minion spawned with no type. Issue #2793.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Minion")
	float UncommandedWalkSpeedCmPerSecond = 0.0f;
	virtual void AttackTarget(AActor* Target) override;

	/**
	 * `AttackTarget`, whose whole body this is, as one shot of a volley when `OfAVolley` is given (`FireVolley`,
	 * 2026-12-21): the attacks bolted onto this gadget are then cast with the volley's records.
	 */
	void AttackTargetInAVolley(AActor* Target, const FCataclysmVolleyRecords* OfAVolley);

	/**
	 * One blow of this minion's on `Target`, priced and landed, with everything a landed blow does: the events it raises,
	 * War Fervour on a machine's landed blow, the burn, the effects and damage over time it lays, its ailment chances,
	 * and the burst on a kill. `DamageFactor` multiplies the figure sent: 1 for a direct blow and for a ballista's main
	 * bolt, less for an extra bolt of a fan. Split out of `AttackTarget` for Ballista's fan (2026-12-10), which calls it
	 * with 1; Bolted Together's attacks and a living bomb's detonation stay there, once a shot.
	 *
	 * @param Carried the figures a bolt took when it was fired (`BlowFiguresNow`); null, the default, takes them now
	 */
	void DeliverBlowTo(AActor* Target, float DamageFactor, const FCataclysmMinionBlowFigures* Carried = nullptr);

	/**
	 * The part of a blow fixed when it is fired: the own blow, with a scrap trap's multiplier and Bolted Together's
	 * "more" as they stand now, and the critical strike chance and multiplier. A bolt carries these
	 * (`FireShotOfBolts`), so a blow fired under Bolted Together's guard keeps the guarded figure after the guard ends.
	 */
	FCataclysmMinionBlowFigures BlowFiguresNow() const;

	/**
	 * The figure one blow sends at `Target`, before the enemy's defences: `Figures`' own blow, the creature level factor
	 * against `Target`, the summoner's rows that name machines, the summoner's minion damage and this minion's own
	 * modifiers, each read now against `Target`, and a critical strike rolled now at `Figures`' chance. Nought for an own
	 * blow of nought. A bolt calls it when it lands, against the enemy it struck, so the summoner's modifiers and the
	 * firer's conditions are read then, up to 0.75 s after the firing (ruled by the coordinating session 2026-12-10).
	 * `bOutCritical`, when given, says whether that roll struck critically, so the blow can be reported as a critical
	 * strike at `Figures.CritMultiplierPercent` without being multiplied again (Master's Edge, 2026-12-20).
	 */
	float PriceBlowAgainst(AActor* Target, const FCataclysmMinionBlowFigures& Figures, bool* bOutCritical = nullptr);

	/**
	 * The attack its brain chose: a SHOT OF BOLTS for a minion with a bolt speed (`BoltSpeedCmPerSecond`), and
	 * `AttackTarget`'s blow at once for every other minion. Ruled by the coordinating session 2026-12-10: ONLY THIS
	 * ATTACK FIRES A BOLT. Every other caller of `AttackTarget` -- Counterfire's answer, the burst on a kill, Bolted
	 * Together's attacks, a gadget's volley, `AttackOnce` -- lands its blow at once, as before. So only an ordinary shot
	 * fans.
	 */
	virtual void AttackChosenByItsBrain(AActor* Target) override;

	/**
	 * THE ONE PLACE A SHOT'S EXTRA BOLTS ARE COUNTED. Ballista's fan (WAR-SPR-S-1), 2026-12-10: `MachineExtraBoltsStat`
	 * bolts, each at `1 - MachineExtraBoltLessPercentStat / 100`, both asked of the summoner with this machine's type
	 * tags and its placing skill's row tags (`TypeAndPlacingSkillTags`). Empty for a machine with no bolt speed, which
	 * has no bolt to fan.
	 *
	 * AND ONE MORE, AT THE WHOLE BLOW, FOR EACH OF THE SUMMONER'S `projectile_count`, for a machine placed by a skill tagged
	 * `Type.Projectile`: Ballista's and Bolt Turret's (issue #3267; the owner, 2026-12-10, "Add machine bolts"). Not Iron
	 * Fortress's ballistas, whose skill carries no such tag, nor a creature that shoots.
	 */
	TArray<FCataclysmMachineExtraBolt> ExtraBoltsOfAShot() const;

	/**
	 * Fire one shot of bolts at `Target`: the main bolt, which turns toward `Target` as it flies and strikes nothing
	 * else, and one more bolt for each entry of `Extra`, laid out to either side of it (`ExtraBoltDegrees`), each
	 * flying straight and striking the first enemy it meets. Every bolt carries the figures fixed now (`BlowFiguresNow`)
	 * and is priced when it lands, against the enemy it strikes, times its own factor (`PriceBlowAgainst`). No enemy is
	 * struck by two bolts of one shot. Bolted Together's
	 * attacks fire once, now, at `Target`. Returns the bolts fired, nought when none could be.
	 *
	 * PUBLIC so a test can hand it a list of its own.
	 */
	int32 FireShotOfBolts(AActor* Target, const TArray<FCataclysmMachineExtraBolt>& Extra);

	/**
	 * Where the extra bolt at `Index` of a shot flies, in degrees from the main bolt's heading: -10, +10, -20, +20, and
	 * on, `UCataclysmProjectileSkill::FanDegreesBetweenProjectiles` apart, pairs to either side. With two or four extra
	 * bolts this is the fan `UCataclysmProjectileSkill::FanDegreesFor` lays with the main bolt in the middle; with an
	 * odd number the last goes to the left, because no place is free in the middle.
	 */
	static float ExtraBoltDegrees(int32 Index);

	/** The bolts the last shot fired, the main bolt first. Read by tests. */
	TArray<TWeakObjectPtr<class ACataclysmProjectile>> BoltsOfTheLastShot;

	/**
	 * `deployable_shoots_weapon_percent`: "Your Effigy looses a bolt at the nearest enemy within 14 meters every second
	 * for 40%-60% weapon damage" (Effigy's skill enchantment, DTH-XB-S-2, accepted by the coordinating session
	 * 2026-12-18). Flat percent, asked of the summoner with `TypeAndPlacingSkillTags` at every attack the machine's brain
	 * chooses, so a row written on the Effigy's tags reaches the Effigy and no other machine. Above nought, every such
	 * attack also looses one bolt at its target when the target is within `WeaponBoltReachCm`: a shot of the SUMMONER'S,
	 * fired from the machine, priced as that percent of the summoner's weapon damage with the placing skill's tags, as a
	 * shot of the player's skill is priced (`ACataclysmProjectile::Fire`). So every row and chance scoped to the placing
	 * skill reaches each bolt. EACH BOLT IS FIRED ALONE: one bolt a shot, and a later shot may strike an enemy an earlier
	 * one struck, as each shot of the Bolt Turret may (`FireShotOfBolts` keeps a record a shot) -- a machine firing on a
	 * frequency is a persistent effect (ruled by the coordinating session 2026-12-18). The machine's own blow is
	 * unchanged. No gameplay attribute.
	 */
	static const TCHAR* DeployableShootsWeaponPercentStat;

	/** The percent of the summoner's weapon damage `DeployableShootsWeaponPercentStat` gives this machine's bolt now: 0 without one. */
	float ShootsWeaponPercent() const;

	/**
	 * Loose one bolt of the summoner's at `Target`, for `Percent`, when it stands within `WeaponBoltReachCm`. Public so a
	 * test can drive it. @return the bolt, or null when none was loosed
	 */
	class ACataclysmProjectile* LooseAWeaponBoltAt(AActor* Target, float Percent);

	/**
	 * How far the bolt reaches: the placing skill's range when it was placed, recorded by `UCataclysmDeployableSkill::
	 * DeployOne` (the Effigy's 14 m); the machine's own reach for a machine placed before a load, which records none.
	 */
	float WeaponBoltReachCm() const;

	/** The placing skill's range, recorded at the placing. Nought until then, and after a load. NOT SAVED. */
	float PlacingSkillRangeCm = 0.0f;

	/** The skill that placed this machine, recorded at the placing; null after a load. The bolt's firing skill. NOT SAVED. */
	TWeakObjectPtr<const class UGameplayAbility> PlacedBySkill;

	/** How fast the bolt flies, and how far past its enemy it goes. JUDGEMENTS, as Parting Shot's bolt's. */
	static constexpr float WeaponBoltSpeedCmPerSecond = 3000.0f;
	static constexpr float WeaponBoltReachPastCm = 200.0f;

	/** The bolts `LooseAWeaponBoltAt` has loosed, oldest first. Read by tests. */
	TArray<TWeakObjectPtr<class ACataclysmProjectile>> WeaponBoltsLoosed;

	/** The stat for how many more bolts each shot fires. Ballista's fan, WAR-SPR-S-1. */
	static const TCHAR* MachineExtraBoltsStat;

	/** The stat for how much less each extra bolt deals than the main bolt, in percent. */
	static const TCHAR* MachineExtraBoltLessPercentStat;

	/** The stat for how much less EVERY bolt of a shot deals, the main bolt among them, in percent. The Bolt Turret's
	 * fan, WAR-XB-S-1 (ruled by the coordinating session on 2026-12-14): "Your Bolt Turret fires 3 bolts in a fan each
	 * volley, each bolt dealing 40% less damage". `MachineExtraBoltLessPercentStat` lowers the extra bolts only, which
	 * would leave the main bolt at its whole blow against "each bolt". */
	static const TCHAR* MachineEveryBoltLessPercentStat;

	/**
	 * WHAT EVERY BOLT OF THIS MACHINE'S SHOT IS MULTIPLIED BY: `1 - MachineEveryBoltLessPercentStat / 100`, the percent
	 * held between 0 and 100, asked of the summoner with this machine's type tags and its placing skill's row tags
	 * (`TypeAndPlacingSkillTags`), as `ExtraBoltsOfAShot` asks. 1 with no summoner or no row. `FireShotOfBolts` gives it
	 * to the main bolt and multiplies each extra bolt's own factor by it, so the two "less" figures multiply, as two
	 * "more" multipliers of the damage pipeline do. PUBLIC so a probe can read it.
	 */
	float EveryBoltDamageFactor() const;

	/**
	 * How much further than its reach a main bolt may fly before it is spent: twice its reach, so a target that moves
	 * away while the bolt flies is still reached (J2, the plan's homing), and one that has outrun it is not chased
	 * forever. A labelled judgement of Ballista's fan, 2026-12-10.
	 */
	static constexpr float MainBoltRangeReachMultiple = 2.0f;

	/**
	 * Record that this minion has died. Issue #1518.
	 *
	 * WITHOUT THIS A MINION WAS NEVER RECORDED AS DEAD AT ALL.
	 * `ACataclysmCharacterBase::HandleDeath` is empty, the enemy and player
	 * classes override it, and this one did not -- so a minion whose health
	 * reached zero ran the inert base, never took the Dead tag, and stayed in
	 * every list that asks whether it is alive.
	 *
	 * WHAT THAT BROKE, WHICH IS WHY IT IS FIXED HERE. Both halves of the
	 * Ritualist's generator ask about the minions a character commands, and
	 * `UCataclysmCommand::ThingsCommandedBy` drops a follower by asking
	 * `UCataclysmSkillEffects::IsDead`. An imp at zero health answered "alive",
	 * so it went on generating Fervour, and
	 * `UCataclysmVitalAttributeSet::NotifyIfHealthReachedZero` -- which uses
	 * the same tag to run a death once -- would have granted the death bonus
	 * again on every later write to a corpse's health.
	 *
	 * AND IT TAKES THE BODY AWAY. Issue #1528. A minion that explodes is
	 * destroyed by the explosion, as before. One that dies quietly, a gadget
	 * included, stops its movement and its collision at once and is
	 * removed `DeadBodySeconds` later. Only the first death does any of this;
	 * a second call returns at once.
	 */
	virtual void HandleDeath() override;

	/**
	 * The end of its time: removed, as every actor is, UNLESS ITS SUMMONER HOLDS REKINDLED, which keeps it for its whole
	 * lifetime again. The Ritualist keystone since the demonic tree rework of 2026-11-24: "When one of your minions
	 * reaches the end of its time, it stays for that long again, no more than once every 5 seconds."
	 *
	 * ONLY A LIVING MINION THAT IS NOT A PLACED MACHINE. A dead one's body is removed by this same call
	 * `DeadBodySeconds` after its death, and must go; a deployable is a machine and the Ritualist tree's "minion"
	 * means its imps and thralls (the owner, 2026-09-16). A thrall has no lifetime to end.
	 *
	 * REACHES A RISEN IMP, whose summoner is its curser, so it works for a Wand Ritualist, the owner's answer of
	 * 2026-11-24. "No more than once every 5 seconds" is per summoner: the clock is on its ability system, so ten imps
	 * expiring together keep one.
	 */
	virtual void LifeSpanExpired() override;

	/** What its aura put into the world goes with it. 2026-12-23. */
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	/** Whether this gadget stands, can act, and its living player's slot is still converted: what any aura of it asks. */
	bool AuraStands() const;

	/** One step of an aura: what is missing of it is put there. @return whether anything was started. */
	bool StepItsAura(const FCataclysmWeaponSkill& Skill);

	/** Its aura's ground, image and ring are taken away. The buffs end themselves (`HoldsInItsAura`). */
	void EndItsAura();

	/** The player's burning image stands at this gadget. */
	void ShowAurasImage(const FCataclysmWeaponSkill& Skill);

	/** What the skill's damage type draws round a gadget that holds one, `WithinCm` wide; a plain ring in its colour for a type that has nothing. */
	void ShowAurasRing(const FCataclysmWeaponSkill& Skill, float WithinCm);

	/** Whether an enemy within `WithinCm` of this minion burns now. */
	bool AnEnemyBurnsWithin(float WithinCm) const;

	/** Whether this device would refuse `Skill` now because it is Touch Off and nobody in its reach burns. */
	bool WaitsForAFire(const FCataclysmWeaponSkill& Skill) const;

	/**
	 * Whether a self buff cast from here would be granted now: the player within 8 m (S13), wherever they are for a trap that
	 * holds Slipstream or Unbroken, and no copy running that this minion granted, or, of those two, that anything granted:
	 * two of them at once would each add their own bonus.
	 */
	bool MayGiveTheBuff(const AActor* Player, const UCataclysmAbilitySystemComponent& Theirs,
						const FCataclysmWeaponSkill& Skill) const;

public:

	/**
	 * Rekindled's stat: the seconds between two lifetimes renewed, read off the summoner with no tags. Above nought IS
	 * the keystone being held. No gameplay attribute.
	 */
	static const TCHAR* LifetimeRenewedEverySecondsStat;

	/**
	 * Keep this minion for `GrantedLifetimeSeconds` again, if Rekindled allows it now, and answer whether it did. What
	 * `LifeSpanExpired` asks first. PUBLIC SO A TEST CAN ASK WITHOUT WAITING FOR A TIMER.
	 */
	bool RenewLifetimeIfRekindled();

	/**
	 * The lifetime this minion was given when it was made, after its summoner's `minion_duration`: what Rekindled
	 * gives it again. Nought for one with no lifetime. Written by `Spawn`, and scaled with the time left when the
	 * summoner's `minion_duration` moves (`UCataclysmNecromancerArmy::FiguresStep`, step 3, 2026-12-20).
	 */
	float GrantedLifetimeSeconds = 0.0f;

	/** How many times Rekindled has kept this minion. Read by tests. */
	int32 TimesLifetimeRenewed = 0;

	/**
	 * How long a minion that died without exploding stays before it is
	 * removed. Issue #1528, ruled 2026-09-30. A judgement: long enough for the
	 * killing blow's impact and damage number to be drawn on it.
	 */
	static constexpr float DeadBodySeconds = 0.5f;

	/**
	 * Whether this minion's death will be an explosion. Issue #1515.
	 *
	 * THE SAME TEST `HandleDeath` MAKES, stated once so a caller can ask it
	 * BEFORE the death, since an exploded minion has been destroyed by the time
	 * `HandleDeath` returns. The death hook asked it for Press-Ganged's and
	 * Rekindled's replacement, until the owner's Ritualist tree edit of
	 * 2026-12-20 removed the last of them; tests ask it now.
	 */
	bool ExplodesOnDeath() const;

	/**
	 * The summon skill that made this minion, or null. Issue #1515.
	 *
	 * A RE-SUMMON IS THE KIND THIS SKILL MAKES: the wait to summon a lost minion
	 * again summons what the summon skill that made it summons, as Press-Ganged's
	 * replacement did (ruled 2026-09-23) until the owner's Ritualist tree edit of
	 * 2026-12-20 removed it. Weak, because the skill belongs to the summoner and
	 * can go before the minion does.
	 */
	TWeakObjectPtr<UCataclysmSummonSkill> SummonedBy;

	/**
	 * The row of `game/Data/WeaponSkills.csv` of the summon skill that made this minion, read when it was made, or None.
	 * Issue #2764, slice 2b, by the owner's ruling of 2026-11-19 ("Yes, they scale too"): a minion a levelling skill
	 * summons credits that skill with what its blows take from a creature (`FCataclysmHitDelivery::SkillRowToCredit`),
	 * as a ground zone credits the skill that left it. KEPT AS A ROW, NOT READ OFF `SummonedBy`, because the skill can go
	 * before the minion does. None for a minion no skill made -- a risen imp, a Warhound, Tyrant's Minion -- which
	 * credits nothing (the coordinating session's judgement 3, accepted 2026-11-19). None too for a converted slot's
	 * skill gadget or skill trap, and a trap skill's trap: each credits through the skill it casts, not its own blow.
	 *
	 * AND THE DEPLOYABLE SKILL THAT PLACED A WAR MACHINE, since the Saboteur rework's slice (a) (2026-12-02):
	 * `UCataclysmDeployableSkill::DeployOne` records it, on the owner's report "Bolt turret isn't gaining experience".
	 */
	FName SummoningSkillRow;

	/**
	 * THE ROW TAGS OF THE DEPLOYABLE SKILL THAT PLACED THIS MACHINE, or none. Ballista's fan (WAR-SPR-S-1), 2026-12-10:
	 * a row must be able to reach one machine skill, and the machine's own `TypeTags` cannot tell them apart -- Ballista's
	 * ballista and Iron Fortress's ballistas are one MinionTypes row, and Bolt Turret's Tags cell is the same as theirs.
	 * The placing skill's row tags can: Ballista is `Item.Weapon.Spear` and `Slot.Special`, Iron Fortress
	 * `Item.Weapon.Spear` and `Slot.Ultimate`, Bolt Turret `Item.Weapon.Crossbow`.
	 *
	 * ITS ROW TAGS, NOT ITS EFFECTIVE ONES, because rows are matched against row tags (the owner, 2026-12-09).
	 *
	 * READ ONLY BY THE STATS THAT NAME IT, through `TypeAndPlacingSkillTags`. Every older reader of a machine's stats
	 * asks with `TypeTags` alone, so a row written on, say, `Item.Weapon.Spear` does not begin reaching a machine's blow.
	 *
	 * Written by `UCataclysmDeployableSkill::DeployOne`. NOT SAVED: a load reads it again from the weapon-skills row named
	 * by the saved `SummoningSkillRow` (`FCataclysmSaveApply::MinionInto`). None for a minion no Deployable skill placed.
	 */
	FGameplayTagContainer SummoningSkillTags;

	/** `TypeTags` and `SummoningSkillTags` together: what a stat that names a machine skill is asked with. */
	FGameplayTagContainer TypeAndPlacingSkillTags() const
	{
		FGameplayTagContainer Both = TypeTags;
		Both.AppendTags(SummoningSkillTags);
		return Both;
	}

	/**
	 * What this minion's own blow is multiplied by on a creature: its summoning skill's level factor
	 * (`UCataclysmSkillLevels::DamageFactor`). Issue #2764, slice 2b, by judgement 4 (accepted 2026-11-19), read once when
	 * it was made, as a ground zone's is when it is laid; since step 3 (2026-12-20) the army's step re-reads it from
	 * the skill's level now (`UCataclysmNecromancerArmy::FiguresStep`). 1 for a minion no levelling skill made.
	 */
	float LevelFactorOnCreatures = 1.0f;

	/**
	 * The named effects this minion's blows lay, told by the summon skill that made it when its row states
	 * `MinionsLayEffect=1`, each beside the seconds it lasts (`EffectSecondsItsBlowsLay`, the same index). Issue #2885,
	 * the Death draft's N11: Bone Choir's Skeletal Mages, "every bolt they throw Cripple what they hit, 20% slower for
	 * 2 seconds". READ ONCE, WHEN IT WAS MADE, as `LevelFactorOnCreatures` is. Empty for every other minion.
	 *
	 * LAID BY A BLOW THAT LANDED, after it (`AttackTarget`): not an evaded one (#1156) and not one the enemy refused as
	 * immune to its attacker, as the Warhound's taunt asks; THE MINION LAYS IT, as it sets the fire its row's `Burn=1`
	 * gives it (ruled 2026-09-17). Its explosion lays none: the row names its bolts.
	 */
	TArray<FGameplayTag> EffectTagsItsBlowsLay;

	/** The seconds each of `EffectTagsItsBlowsLay` lasts, by the same index. */
	TArray<float> EffectSecondsItsBlowsLay;

	/** The size the row states for those effects, `EffectMagnitude`, or nought for each effect's own. */
	float EffectMagnitudeItsBlowsLay = 0.0f;

	/** The summoning skill's damage type, which a Shred among those effects cuts the resistance of. */
	FName EffectDamageTypeItsBlowsLay = NAME_None;

	/**
	 * The damage over time this minion's blows lay, told by the skill that made it (`TeachTheRowsEffectsTo`): the Bolt
	 * Turret's Bleed, "applying bleed on each hit", the Saboteur rework's slice (a), 2026-12-02. Empty for every other
	 * minion. LAID AS A SUMMONED IMP LAYS ITS BURN (`bBurnsWhatItHits`), a judgement of that slice: the Status Effects
	 * table's figure, not scaled by the minion's stats, multiplied on a creature by `LevelFactorOnCreatures`, dealt by the
	 * minion and crediting `SummoningSkillRow`; by a blow that landed, as `EffectTagsItsBlowsLay`'s are.
	 */
	TArray<FGameplayTag> DamageOverTimeTagsItsBlowsLay;

	/**
	 * The seconds this machine's blows pin what they strike, told by the skill that placed it from its row's
	 * `ForcedMovement=Pin` (`TeachTheRowsEffectsTo`): Ballista's "pinning struck enemies in place for 1 second", 2026-12-23.
	 * By a blow that landed, as `EffectTagsItsBlowsLay`'s are, and by every bolt that strikes, a fan's included. Nought for
	 * every other minion, Iron Fortress's ballistas among them: its sentence promises none.
	 */
	float PinSecondsItsBlowsLay = 0.0f;

	/**
	 * Lay every effect in `EffectTagsItsBlowsLay` on `Target`; answers how many were laid. Called by `AttackTarget` for
	 * a blow that landed. Public so a test can lay them without a swing.
	 */
	int32 LayTheEffectsItsBlowsLay(AActor* Target);

	/**
	 * A MINION'S CHARGE, the one mechanism Barrow Guard's skill enchantment (DTH-GS-U-4, "Your Barrow Guards charge the
	 * farthest enemy within 12 meters as they rise, with 100% Cripple chance against everything in their path") and
	 * Wailing Host's (DTH-GS-S-5, "Shades of your Wailing Host pass through enemies, striking each one they pass") share,
	 * as the coordinating session ruled 2026-12-19. Before it nothing in the project moved a minion over time: Summon
	 * Imp's throw only chooses where it rises, and a knockback is one move.
	 *
	 * The body walks straight toward `ToPoint` at `SpeedCmPerSecond`, in steps of at most `LongestMinionChargeStepCm`,
	 * each a `UCataclysmMovement::MoveWithoutSticking`, so a wall or pillar stops it. Through enemies' bodies when
	 * `bThroughBodies`, as a charge that passes through enemies goes; it is put out of any body it ends in. THROUGH THE
	 * BODIES OF THE PLAYER'S OTHER MINIONS AND THRALLS ON EVERY STEP, which otherwise block one another (#2861): Barrow
	 * Guard's guards and Wailing Host's shades rise on one spot, and the charge is a ruled straight run, so a fellow
	 * minion must not push it sideways or up (ruled 2026-12-19); walking keeps the blocking. At its end it steps out of
	 * any such body it stands inside, as it does out of an enemy's, so two guards side by side do not end inside each
	 * other (ruled 2026-12-19). Each enemy its
	 * body touches on a step, for the first time this charge, gets what `Lays` says, once. While it runs the brain's
	 * attacks are refused (`AttackChosenByItsBrain`) and its walk is stopped each step, so the brain does not steer it.
	 * It ends at `ToPoint`, at a wall, or when the minion is stunned, knocked down or pinned.
	 *
	 * ON THE MINION, NOT ON THE SKILL THAT RAISED IT: Barrow Guard's use has ended by the time its guards charge.
	 */
	void BeginMinionCharge(const FVector& ToPoint, float SpeedCmPerSecond, ECataclysmMinionChargeLays Lays,
						   bool bThroughBodies);

	/**
	 * Wailing Host's passes (DTH-GS-S-5). From now until it is gone, the minion makes charges through enemies' bodies:
	 * each runs through the nearest living enemy within its notice radius to `BeyondCm` past that enemy's centre,
	 * striking each enemy it passes through with its own blow, and when one ends the next sets out toward the enemy then
	 * nearest. EACH PASS STRIKES: an enemy met again on a later pass is struck again (ruled 2026-12-19: a lasting
	 * minion). Its brain's attacks are refused for good, because the passes are how it attacks.
	 */
	void BeginPassesThroughEnemies(float SpeedCmPerSecond, float BeyondCm);

	/**
	 * One frame of the charge, and the start of the next pass when passes are on and none runs. Called by `Tick`.
	 * PUBLIC SO A TEST CAN DRIVE IT WITHOUT TICKING A WORLD, as `ACataclysmEnemyCharacter::AdvanceCharge` is.
	 */
	void AdvanceMinionCharge(float DeltaSeconds);

	/** Whether a charge is running now. */
	bool IsMinionCharging() const { return bMinionCharging; }

	/** Whether this minion makes Wailing Host's passes (`BeginPassesThroughEnemies`). */
	bool MakesPasses() const { return bMakesPasses; }

	/** How far the running or last charge has walked, in centimetres. Read by tests. */
	float MinionChargeTravelledCm = 0.0f;

	/** How many charges this minion has begun, passes included. Read by tests. */
	int32 MinionChargesBegun = 0;

	/** The enemies the running or last charge has met, in the order it met them. Read by tests. */
	TArray<TWeakObjectPtr<AActor>> MetThisCharge;

	/** The longest single step of a minion's charge, so a fast charge cannot step past a body it should meet. */
	static constexpr float LongestMinionChargeStepCm = 25.0f;

	/**
	 * Less than this left of a frame's distance is not stepped. A shade's pass at 1500 cm/s covers 25.000002 cm in a
	 * sixtieth of a second in floating point: a 25 cm step and then one of 0.000002 cm, which the engine does not move
	 * at all. Found 2026-12-19; until then that leftover step ended every such frame's charge as if a wall had.
	 */
	static constexpr float SmallestMinionChargeStepCm = 0.1f;

	/** A step shorter than this is never read as stopped by a wall, however little it moved. */
	static constexpr float ShortestStepAWallStopsCm = 1.0f;

	/** How far past its own body's edge a charge looks for bodies to meet: wider than the widest enemy's radius. */
	static constexpr float MeetsBodiesWithinCm = 200.0f;
	//~ End

protected:
	virtual void BeginPlay() override;

	/** One step of the charge, of at most `StepCm`. See `BeginMinionCharge`. */
	void StepMinionCharge(float StepCm);

	/** The charge stops where it is; out of any enemy's body when it went through bodies, and out of any fellow's. */
	void EndMinionCharge();

	/**
	 * Back along the line toward `MinionChargeStart`, in steps of 10 cm and never past it, to the first point where
	 * this body overlaps no living enemy (only when the charge went through bodies) and no other body its summoner
	 * commands; unswept. Answers whether it moved.
	 */
	bool StepOutOfBodiesAfterACharge();

	/** The next of `BeginPassesThroughEnemies`' passes, toward the nearest living enemy; false with none in reach. */
	bool BeginNextPass();

	/** Keep where every enemy near this wire stands now, for `HostilesThatWouldSetItOff` at the next step. */
	void RememberWhoIsNearTheWire(float TriggerCm);

	/** Where each enemy near this wire stood at its last step, and when that step was. Not saved: a loaded wire looks anew. */
	TMap<TWeakObjectPtr<const AActor>, FVector> WireSawEachAt;
	double WireLastLookedAtSeconds = -1.0;

	bool bMinionCharging = false;

	/** What it shows while it charges, from the skill that raised it (`UCataclysmSummonSkill::ShowACharge`). */
	TArray<TWeakObjectPtr<UObject>> ChargeLooks;
	bool bMakesPasses = false;
	bool bMinionChargeThroughBodies = false;
	ECataclysmMinionChargeLays MinionChargeLays = ECataclysmMinionChargeLays::TheSummonsEffects;
	FVector MinionChargeEnd = FVector::ZeroVector;
	FVector MinionChargeStart = FVector::ZeroVector;
	float MinionChargeSpeedCmPerSecond = 0.0f;
	float PassSpeedCmPerSecond = 0.0f;
	float PassBeyondCm = 0.0f;

	UPROPERTY(VisibleAnywhere, Category = "Cataclysm|Minion")
	TObjectPtr<UCataclysmAbilitySystemComponent> AbilitySystemComponent;

	UPROPERTY()
	TObjectPtr<UCataclysmVitalAttributeSet> VitalAttributes;
};
