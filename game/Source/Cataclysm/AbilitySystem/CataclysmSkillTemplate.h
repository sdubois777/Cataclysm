// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "AbilitySystem/CataclysmEnemyMoves.h"
#include "AbilitySystem/CataclysmGameplayAbility.h"
#include "AbilitySystem/CataclysmSkillShape.h"
#include "AbilitySystem/CataclysmStruckArea.h"
#include "AbilitySystem/CataclysmStruckOnce.h"
#include "CataclysmSkillTemplate.generated.h"

enum class ECataclysmMovementPart : uint8;
enum class ECataclysmVisualMoment : uint8;
class FCataclysmAreaStrike;
struct FCataclysmStrikeReach;

class UCataclysmAbilitySystemComponent;
class UCataclysmSkillTemplate;
// The row a W8 trap is given, `RowForItsTrap` (issue #2972, slice WS3).
struct FCataclysmWeaponSkill;
// The figures a blow travels with, `ActOnALandedBlow` (2026-12-21).
struct FCataclysmHitDelivery;
struct FCataclysmAilmentKind;

class ACataclysmGroundZone;
struct FCataclysmOneCastsSweeps;
// The trap a row leaves, `LeaveTrapAt` (issue #2972, slice WS3).
class ACataclysmMinion;
class ACataclysmTerrain;

/**
 * WHERE A USE STARTS WHEN THAT IS NOT ITS USER'S OWN BODY: the body it starts from, and where that stood when it was chosen.
 * Unset for a use that starts from its user. See `UCataclysmSkillTemplate::StartsFrom`.
 */
struct FCataclysmUseStart
{
	TWeakObjectPtr<AActor> Body;
	TOptional<FVector> At;

	bool IsSet() const { return At.IsSet(); }

	/** Where the body stands now, or, once it is gone, where it stood when it was chosen. */
	FVector Place() const;
};

/**
 * WHAT A RUNNING USE OF A SKILL HAS UNDER WAY, by name: what will end it, and what only runs beside that. Filled by
 * `UCataclysmSkillTemplate::TellWhatRuns`.
 */
struct FCataclysmWhatRuns
{
	explicit FCataclysmWhatRuns(const UWorld& InWorld) : World(InWorld) {}

	/** A timer after which the use ends, or goes on to what ends it. Nothing when it does not run. */
	void EndsIt(const TCHAR* Name, const FTimerHandle& Timer);
	/** Anything else the use will end by. Nothing when `bSo` is false. */
	void EndsIt(const TCHAR* Name, bool bSo);
	/** A timer that repeats until something else ends the use. */
	void AlsoRuns(const TCHAR* Name, const FTimerHandle& Timer);

	const UWorld& World;
	TArray<FString> EndingIt;
	TArray<FString> Beside;
	/** Shots of the use that have not stopped. */
	int32 ShotsInTheAir = 0;
};

/**
 * WHAT ONE USE OF A SKILL HOLDS FOR EVERY BLOW IT DEALS, kept for a blow of that same use which lands after the use has
 * ended: the second blow of a strike stating `StrikesAgainAfter`, the Void Warhammer's Fault (2026-12-21).
 *
 * WHY IT IS COPIED. The second blow is started through `UCataclysmTriggeredSkill::Trigger`, as a trap's or a gadget's
 * cast is, because the skill's own instance ends with its swing and may be on its next use before the second blow lands.
 * A free start is no use of the player's, so on its own it carries none of these figures, and "the same blow lands again"
 * would be a weaker blow for a player whose first one was paid for by a next-use charge or a health cost.
 *
 * Taken by `UCataclysmSkillTemplate::FiguresOfThisUse`, given back by `TakeTheFiguresOf`.
 */
struct FCataclysmUseFigures
{
	/** `UseNumber`: "Each of your skills hits at most one enemy per use" holds both blows to the one enemy. */
	int32 UseNumber = 0;

	/** `LastNextUseIncreasePercent` and `LastNextUseMoreMultiplier`: what the use's charges and shares bought. */
	float IncreasePercent = 0.0f;
	float MoreMultiplier = 1.0f;

	/** `bThisUseDealsNoDamage`: a worn row made the use deal none, so its later blow deals none and leaves no ailment. */
	bool bDealsNoDamage = false;

	/** `LastMetresMovedBeforeUse` and `LastHealthCostPercentOfMaximum`; -1 for each not known. */
	float MetresMoved = -1.0f;
	float HealthCostPercent = -1.0f;

	/** `ThisUseHitsAllWithinCm` and `FervourSpentByThisUse`, which widen the area. */
	float HitsAllWithinCm = 0.0f;
	float FervourSpent = 0.0f;

	/** Whether the first blow reached to an enemy's near edge, as a swing from the player's own body does. */
	bool bReachesToTheBodyEdge = false;

	/** `HowFullItsBlowIs` of the first: how strong it was drawn. */
	float HowFullItWas = 1.0f;

	/** Who the use was cast by when that was not the player: a trap or a gadget (`FreeRepeatCastBy`). */
	TWeakObjectPtr<AActor> CastBy;

	/** `StartsFrom`: the later blow lands where the first did and does not detonate the body it started from either. */
	FCataclysmUseStart Start;
};

/**
 * FOR AS LONG AS IT LIVES, A SKILL HOLDS THE FIGURES OF AN EARLIER USE OF IT, and afterwards those of the use that runs
 * again. The owner's rule of 2026-12-30: a player's skill can be used again as soon as its own swing is over, so what
 * an earlier use sent out (a shot in the air, a wave, an eruption) is often still at work while the next use winds up
 * or has been made. "Each use is its own": what such a thing asks of its skill as it lands, it is answered with the
 * figures of the use that sent it (`FCataclysmUseFigures`), and it changes none of the use that runs by then.
 *
 * NOTHING WHEN THE SKILL STILL HOLDS THAT USE, by its number: then what is written meanwhile is that use's own and stays.
 * AND NOTHING IS GIVEN BACK WHEN THE SKILL BEGAN A NEW USE MEANWHILE, by its number too: that use keeps its own figures.
 * And nothing for a skill that is gone, or that is no template.
 */
struct CATACLYSM_API FCataclysmAsAnEarlierUse
{
	FCataclysmAsAnEarlierUse(const UGameplayAbility* Skill, const FCataclysmUseFigures& Earlier);
	~FCataclysmAsAnEarlierUse();
	FCataclysmAsAnEarlierUse(const FCataclysmAsAnEarlierUse&) = delete;
	FCataclysmAsAnEarlierUse& operator=(const FCataclysmAsAnEarlierUse&) = delete;

private:
	TWeakObjectPtr<UCataclysmSkillTemplate> Skill;
	FCataclysmUseFigures UseThatRuns;
	/** The number of the earlier use, which the skill holds until this ends or a new use begins. */
	int32 NumberPutIn = 0;
};

/** What a worn row changes about a blow that lands later (Fault's two enchantments, 2026-12-23). Read at the first blow. */
struct FCataclysmLaterBlow
{
	/** It lands where its user stands by then; one cast from a trap or a gadget, where that stands, or stood last. */
	bool bWhereTheUserStands = false;

	/** Just before it, every enemy within `DragsWithinCm` of its place is dragged `DragsCm` toward it. None for nought. */
	float DragsWithinCm = 0.0f;
	float DragsCm = 0.0f;
};

/**
 * What every shape template shares: its designed identity and its numbers.
 *
 * ONE CLASS PER SHAPE, NOT ONE PER SKILL. Issue #37 asks for this directly:
 * "Build these 18 abilities from shared templates, not as one-off
 * implementations. The full matrix is 558 rows. If the first 18 each need
 * bespoke work, the remaining 540 are unaffordable." The matrix is 398 rows
 * after issue #23 cut it, and the point stands.
 *
 * A SKILL IS A ROW, NOT A CLASS. The name, the description, the shape and the
 * shape's numbers all arrive from game/Data/WeaponSkills.csv when the weapon is
 * equipped, stamped onto the granted instance by
 * UCataclysmWeaponSlotsComponent. So adding a skill of an existing shape is a
 * workbook edit and needs no C++ at all, which is the acceptance criterion the
 * issue names second.
 */
UCLASS(Abstract)
class CATACLYSM_API UCataclysmSkillTemplate : public UCataclysmGameplayAbility
{
	GENERATED_BODY()

	/** One strike of an area, put round the blows by the places that deal them. See `CataclysmAreaStrikes.h`. */
	friend class FCataclysmAreaStrike;

public:
	UCataclysmSkillTemplate();

	/** The designed skill's name, from the weapon skill matrix. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill")
	FString SkillName;

	/**
	 * The level a skill NOT GRANTED is priced at, for a screen showing what it would cost: its holder's level of its row,
	 * 1 for one never used. 0, the default, for every granted skill, whose level is its holder's. Read first by
	 * `UCataclysmSkillLevels::LevelPricedAt`. Issue #2804: the skill-assignment tooltip prices a skill through a transient
	 * template stamped from its row, which no player holds.
	 */
	int32 PreviewSkillLevel = 0;

	/**
	 * The row of `game/Data/WeaponSkills.csv` this skill was made from, which its experience and level are kept under
	 * (`ACataclysmPlayerState::GetSkillExperience`). None on a skill no row stamped. Issue #2764.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill")
	FName SkillRow;

	/** The name a basic attack's own effects and movements stand under. See `FCataclysmWeaponSkill::LooksName`. */
	FName LooksName;

	/**
	 * `Row` made the blast a trap it leaves casts, as `RowForALeftTrap` makes this skill's. Static and public so a
	 * save's load can rebuild a standing left trap's row from the weapon-skills table when the skill that left it is
	 * not held (`FCataclysmSaveApply::MinionInto`, 2026-12-04). ONE FUNCTION, so the two cannot drift apart. Its tags are
	 * the row's without the delivery tags (`WithoutDeliveryTags`, issue #3260).
	 */
	static FCataclysmWeaponSkill LeftTrapRowFrom(FCataclysmWeaponSkill Row);

	/**
	 * Where Follow Through's free repeat is aimed: the nearest living enemy in
	 * reach when it was made. Issue #1515. `AimPoint` answers this instead of
	 * the cursor while `bFreeRepeat` is set, ruled 2026-09-24, so the repeat
	 * never goes where the mouse happens to be.
	 */
	FVector FreeRepeatAim = FVector::ZeroVector;

	/**
	 * Where a free start is cast FROM, when that is not its avatar's own place: `FreeRepeatOrigin`, read while
	 * `bFreeRepeatHasOrigin` is set. Ruled 2026-10-14, for "Gadgets copy the last skill you used and fire it at their
	 * target once every 2 seconds": the copy is the summoner's own skill, started from the gadget's place. SET ONLY
	 * BY `UCataclysmTriggeredSkill::Trigger` WHEN ITS CALLER GIVES A PLACE, which `ACataclysmMinion` alone does (in
	 * `CopySummonersLastSkill` and `StartPlayersSkillFromHere`), on a one-use grant whose instance nothing else holds. The Corrupted
	 * Stalker gave its own place from 2026-10-25 until issue #2811 (2026-11-21), and so swung no clip and waited for no
	 * swing; it now gives none. Cleared when the use ends.
	 *
	 * EVERY READ OF THE CASTER'S PLACE ON THE THREE SHAPES A ROW MAY CAST AGAIN asks `CastOrigin`, which answers this
	 * when it is set and the avatar's location otherwise; `docs/DECISIONS.md`, 2026-10-14, lists each read and each
	 * read that was left. AND WITH A PLACE SET, `CommitAndBegin` turns nobody, plays no attack clip and draws no cast
	 * burst, and the summoner's wind-up is not waited for: the summoner did not swing.
	 */
	bool bFreeRepeatHasOrigin = false;
	FVector FreeRepeatOrigin = FVector::ZeroVector;

	/**
	 * Whether a figure of embers makes this use's movement: the copy a dungeon's Echo Chamber makes of a skill that has effects of its own
	 * (2026-12-23). It is cast from the place where the player stood (`bFreeRepeatHasOrigin`), and its blow waits until the figure strikes
	 * (`FCataclysmSkillBodies::GhostStrikesInSeconds`). Set by `UCataclysmTriggeredSkill::Trigger`, cleared when the use ends.
	 */
	bool bMadeByAFigure = false;

	/** How long that figure has, when less than `GhostSeconds`; nought otherwise. */
	float FigureWithinSeconds = 0.0f;

	/** The glow this use laid on the weapon in the hand, kept until the use ends so that it takes off that one and no other. */
	UPROPERTY(Transient)
	TObjectPtr<class UMaterialInstanceDynamic> WeaponGlow;

	/** What shows where this use's strike will fall, from the beginning of its swing until then. See `ECataclysmVisualMoment::Cast`. */
	TArray<TWeakObjectPtr<UObject>> StrikeToCome;

	/** Whether this use holds its user's body in a movement of its own. See `HoldItsMovement`. */
	bool bHoldsAMovement = false;

	/**
	 * Lets go of that movement, once. `End` follows when the body was seen in it, or in any case with `bAlways`: a blow that the hold ends with
	 * needs its movement also when another clip is playing at that moment. Not for a use that was given up.
	 */
	void LetGoOfItsMovement(bool bGivenUp, bool bAlways = false);

	/** How long until the weapon in the hand is at its hottest, for a skill that heats it: until its blow, or for as long as it is held back. */
	virtual float SecondsItsWeaponHeats() const { return SecondsUntilTheSwingConnects(); }

	/**
	 * How strong its blow is drawn, from 0 to 1 (`FCataclysmVisualPlace::Strength`), for a skill whose blow grows with something: with the time
	 * it was held or stood in the ground, with the blows taken, with the way run. 1 for every other.
	 */
	virtual float HowFullItsBlowIs() const { return 1.0f; }

	/**
	 * How strong the look on an enemy in heavy armor is (`ECataclysmVisualMoment::OnHeavyArmour`), from 0 to 1: a third for a blow like every other,
	 * and up to 1 where that enemy takes for several what the blow would have done to them.
	 */
	virtual float HowMuchTheArmourTakes() const { return 1.0f / 3.0f; }

	/** Shows on an enemy that this skill pins what holds it there, for a skill that has a look for that, for as long as it is pinned. */
	void ShowWhatPins(AActor& Struck, const FVector& StruckFrom, bool bFromADevice) const;

	/** Whether this use will still strike with its user's own body: its swing has not connected, or its leap has not landed. */
	virtual bool ItsBodysBlowIsToCome() const { return !bFreeRepeatHasOrigin && IsWaitingForTheSwingToConnect(); }

	/**
	 * The way a free start points when it is aimed at the very place it is cast from: a trap's cast round the enemy that set
	 * it off, or at its own place with nobody near. Ruled by the coordinating session 2026-12-23: from the trap through the
	 * enemy, or, with no enemy, the way the player was aiming when the trap was placed. Read by `AimDirection` alone; zero, for
	 * every other free start, leaves the user's own facing. Cleared when the use ends.
	 */
	FVector FreeRepeatFacing = FVector::ZeroVector;

	/**
	 * The share of its skill's use time a free start takes: its movement, the wait for its blow and the time the body faces
	 * its aim. One, for every start but what follows a use (`UCataclysmAbilitySystemComponent::CastAfterTheUse`), takes the
	 * whole. Cleared when the use ends.
	 */
	float FreeRepeatTimeShare = 1.0f;

	/**
	 * What "applies its effect twice" adds to this use when the skill makes it itself: the share of its damage a repeat of this
	 * use would deal, and nought for every other use. Taken from the repeat a row asked for as the use begins, which then asks
	 * for no second use. Ruled by the coordinating session 2026-12-23; until then the row did nothing for these eleven.
	 */
	float MadeTwiceShare = 0.0f;

	/**
	 * Whether this skill makes a repeat of itself part of the use. AN ULTIMATE NO ROW MAY CAST A SECOND TIME, because it holds
	 * or moves its user (`UCataclysmTriggeredSkill::RepeatsFromARow`), AND THAT STRIKES:
	 *   - one that strikes on an interval for a time strikes twice as often in the same time, and its closing blow lands twice:
	 *     Pyroclasm, Pandemic, Annihilator, Everywhere at Once, Danse Macabre, and Living Pyre's pulses;
	 *   - one held or delayed before a single blow strikes a second time without being held again: The Whole Weight, Warlord's
	 *     Decree, Skull Splitter, Worldbreaker;
	 *   - a charge strikes the way it went a second time: Pale Rider.
	 */
	bool MakesItsRepeatItself() const;

	/**
	 * The seconds between two strikes of a use that lasts `Seconds` and strikes every `Stated` seconds: `Stated`, and for a
	 * use made twice what fits the strikes of both into the same time. `bOneAtOnce`: one strike more as the use begins.
	 */
	float IntervalWhenMadeTwice(float Stated, float Seconds, bool bOneAtOnce) const;

	/** How long after the first blow the second one lands, for a use made twice that has one blow. A judgement. */
	static constexpr float SecondsToASecondBlow = 0.5f;

	/**
	 * `Again` strikes from `Where` toward `Aim` in `Seconds` as a later blow of this use, at `Figures`. Held by the ability
	 * system, because this use has ended by then; a user who died in between lands nothing, and neither does one who left the
	 * floor (`FCataclysmUntilOver`). Fault's second blow and those of a use made twice. `How` is what worn rows change about it.
	 */
	void StrikeOnceMoreLater(const FCataclysmWeaponSkill& Again, const FCataclysmUseFigures& Figures, const FVector& Where,
							 const FVector& Aim, float Seconds, const FCataclysmLaterBlow& How = FCataclysmLaterBlow()) const;

	/** The least time one of several repeats takes, in seconds. A judgement of 2026-12-23: shorter, no movement is seen. */
	static constexpr float LeastSecondsOfARepeat = 0.15f;

	/** `GetUseTime`, and for a free start its share of it, in swings. */
	float UseTimeOfThisStart() const;

	/**
	 * THE BODY THIS USE STARTS FROM, when that is not the player's own. Chosen by `ChooseWhereItStarts` for:
	 *
	 * - A row of the skill's own that names one: Compel's skill enchantment, "Compel can be cast through a creature you
	 *   command: the lance starts from the one nearest your aim and reaches 14 meters from where it stands" (DEM-STF-H-6,
	 *   approved by the coordinating session 2026-12-18), and Armor Piercing Bolt's gadget (2026-12-21).
	 * - Gathering Dark, "Your Heavy skills start from you or from a minion of yours within 15 metres, whichever is nearest
	 *   to where you aim, and do not detonate that minion" (the owner's Necromancer tree edit of 2026-12-21). See
	 *   `UCataclysmNecromancerArmy::MinionASkillStartsFrom`.
	 *
	 * And set by `UCataclysmStrikeSkill::SwingOnce` for a blow Mercy Stroke's enchantment has a minion deal.
	 *
	 * `CastOrigin` answers its place, after a free start's, so everything measured from where the use is cast starts there:
	 * the aim's direction, the reach, the pull, the push, "from behind", the ground it leaves and the trap it places. A body
	 * that dies before the blow lands leaves the blow where the body stood when it was chosen. NO USE DETONATES THE BODY IT
	 * STARTS FROM, whichever rule chose it. The player's own use is still the player's: unlike a free start it turns, swings
	 * and pays as before. Kept until the next use of this instance begins (`CommitAndBegin`).
	 */
	FCataclysmUseStart StartsFrom;

	/**
	 * Where the last use of this instance that was no repeat started; not set until there was one. A repeat on the same
	 * instance, which Follow Through alone makes, starts there again.
	 */
	TOptional<FCataclysmUseStart> LastStart;

	/** Where a repeat of the last use starts, which is where Follow Through looks for its enemy: see `LastStart`. */
	FVector WhereARepeatStarts() const;

	/**
	 * A line this skill's knockback shoves away from, sideways, instead of away from the caster: set while Cinder Rush's
	 * wave flies (DEM-FST-M-4, accepted by the coordinating session 2026-12-13), "a 10 meter wave of fire that knocks
	 * aside everything it passes", and cleared when it finishes (`UCataclysmMovementSkill::SendTheWave`). Each enemy the
	 * wave lands on is pushed `Knockback` away from the nearest point of the line, through
	 * `UCataclysmSkillEffects::ApplyPushAside`, as Shoulder Through pushes aside. See `ApplyKnockbackTo`.
	 */
	bool bKnocksAsideFromALine = false;
	FVector KnockAsideLineFrom = FVector::ZeroVector;
	FVector KnockAsideLineTo = FVector::ZeroVector;

	/**
	 * And the knock aside clears the charger's lane: set with `bKnocksAsideFromALine` by a charge with a `Knockback`
	 * (`UCataclysmMovementSkill::KnockAsideAlong`), the owner's ruling of 2026-12-13, "yes" to a charge pushing enemies
	 * out to the side of its path so it keeps going. The push is the row's `Knockback`, or as far as it takes to put the
	 * enemy's capsule `LaneClearanceCm` clear of the charger's beside the line, whichever is further: a judgement, so a
	 * one metre push still clears a large body standing on the line. A wave does not set it: it has no charger in the
	 * lane.
	 */
	bool bKnockAsideClearsTheLane = false;

	/** How far clear of the charger's capsule a knock aside puts an enemy's, beside the line: 10 cm. */
	static constexpr float LaneClearanceCm = 10.0f;

	/**
	 * The actor a free start is cast FROM, when its caller names one: the gadget whose copy this use is. Ruled
	 * 2026-10-15 by the coordinating session, for "Your AOE skills deal 50%-75% of their damage to nearby allies as
	 * well as enemies": THE CASTING GADGET IS EXCLUDED from the allies a point-blank skill's share strikes, beside the
	 * wearer; see `ShareTheBlowWithAllies`. THE ACTOR ITSELF AND NOT ITS PLACE, so another ally standing on the same
	 * point is still struck. Set by `UCataclysmTriggeredSkill::Trigger` beside `FreeRepeatOrigin`, and cleared when
	 * the use ends. Weak, so it keeps no gadget alive.
	 */
	TWeakObjectPtr<AActor> FreeRepeatCastBy;

	/**
	 * Whether this use is a skill gadget's copy whose gadget no longer stands: "only a gadget destroyed in the middle ends
	 * its copy", ruled by the coordinating session 2026-12-23. A trap is used up by the trigger that casts, so its copy runs on.
	 */
	bool ItsGadgetIsGone() const;

	/** Whether a skill gadget cast this use. Written as it starts. */
	bool bCastByASkillGadget = false;

	/**
	 * SET ON A FREE START THAT IS A LATER BLOW OF A USE ALREADY MADE, with that use's figures: Fault's second blow
	 * (2026-12-21). Set by `UCataclysmTriggeredSkill::Trigger` when its caller gives the figures, and cleared when the
	 * use ends. Two things read it. `CommitAndBegin` puts the figures in place of a free start's own. And
	 * `CanActivateAbility` refuses it for nothing the player suffers in between -- a stun, a lock, a weapon left in the
	 * ground -- because the player acted when the first blow fell; a dead player's second blow is dropped by its caller.
	 */
	bool bLaterBlowOfAUse = false;
	FCataclysmUseFigures FirstBlowsFigures;

	/**
	 * Set on the free start that makes a use a second time because a row "applies its effect twice" (`UCataclysmTriggeredSkill::MakePendingRepeat`).
	 * ONLY WHAT IS DRAWN READS IT (`FCataclysmVisualPlace::bLaterBlow`): the start's figures are its own, as every free start's are.
	 */
	bool bRepeatsTheUse = false;

	/** This use's figures for a later blow of it. See `FCataclysmUseFigures`. */
	FCataclysmUseFigures FiguresOfThisUse() const;

	/** Put a use's figures in place of this start's own. Called by `CommitAndBegin` while `bLaterBlowOfAUse` is set. */
	void TakeTheFiguresOf(const FCataclysmUseFigures& First);

	/**
	 * Whether this use is a player's own: made by a player's press, not started in anybody's name (`bFreeRepeat`: a
	 * trap's, a gadget's, a copy's, an afterimage's) and not a creature's or a minion's. The test `CommitAndBegin` makes
	 * before it keeps the other skills waiting for a swing.
	 */
	bool IsAPlayersOwnUse() const;

	/**
	 * The enemy a click swung this use at: the basic attack's alone. Ruled 2026-10-16 by the coordinating session
	 * (P7-b, brief 38): "A CLICK ATTACK ON AN ENEMY AIMS AT THAT ENEMY, NOT AT THE CURSOR". `AimPoint` answers its
	 * place while it is set and the enemy is still an actor, after a free start's aim. SET BY
	 * `UCataclysmBasicAttack::Swing` WHEN ITS CALLER NAMES ONE, which `ACataclysmPlayerController::TrySwingAt` alone
	 * does, just before the activation; cleared when the use ends, and by `Swing` when the activation is refused. AND FOR
	 * THE LENGTH OF ONE SWING by a strike a row has carried to an enemy (Searing Hook's skill enchantment, DEM-FST-H-1,
	 * 2026-12-21, `UCataclysmStrikeSkill::SwingOnce`). Weak, so it keeps no enemy alive.
	 */
	TWeakObjectPtr<const AActor> ClickedTarget;

	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill")
	FString SkillDescription;

	/** The designed name, for anything showing the player their own abilities. */
	virtual FString DisplayedName() const override { return SkillName; }

	/** The designed description, for the skill bar's pop-up. Issue #1193. */
	virtual FString DisplayedDescription() const override { return SkillDescription; }

	/**
	 * This skill's numbers, parsed from its Shape Params cell, and DURING A USE as the player's rows change them.
	 *
	 * REBUILT AT THE START OF EVERY USE by `PreActivate`, from what was stamped and the shape-parameter rows the player
	 * holds then (`UCataclysmShapeParamRows::ParamsFor`, issue #3098). So everything a use reads from here sees the
	 * rows. A reader deciding something OUTSIDE a use asks `CurrentParams` instead, since this holds the last use's.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill")
	FCataclysmSkillShapeParams Params;

	/**
	 * This skill's parameters as the player's rows change them NOW, for a reader that decides outside a use: whether
	 * the skill may start, a re-summon, a burst on a death, a shot landing after its use ended. Issue #3098.
	 * `ActorInfo` is the owner to ask; null asks this instance's own. Stores nothing.
	 */
	FCataclysmSkillShapeParams CurrentParams(const FGameplayAbilityActorInfo* ActorInfo = nullptr) const;

	/**
	 * The parameters as stamped, before any row. `Params` itself when something other than `PreActivate` wrote it
	 * last: a fresh stamp, or a test setting it by hand. A copy that applies the rows later (a trap's row) holds this,
	 * so the rows are not applied twice.
	 */
	FCataclysmSkillShapeParams StampedParamsOf() const;

	/**
	 * `Params` during a use, and `CurrentParams` outside one: for code that runs both inside a use and after it ended,
	 * such as a shot's contact. Issue #3098.
	 */
	FCataclysmSkillShapeParams ParamsNow() const { return IsActive() ? Params : CurrentParams(); }

	/**
	 * This skill's own tags, from its Tags cell.
	 *
	 * WHICH OF THE CHARACTER'S MODIFIERS REACH THIS SKILL. Every hit is
	 * evaluated against them: a stat modifier requiring Element.Demonic applies
	 * to a skill carrying that tag and to no other. Empty means only modifiers
	 * that require nothing, and those tagged Scope.Global, apply.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill")
	FGameplayTagContainer SkillTags;

	/**
	 * THE TAGS ITS ROW GAVE IT, kept apart from `SkillTags` once a worn tag row may change those. Ruled by the owner
	 * 2026-12-09: a tag-change row matches the skill's ROW tags only, and modifiers gather against the EFFECTIVE tags,
	 * which `SkillTags` holds. Written by `UCataclysmWeaponSkills::StampOnto`.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill")
	FGameplayTagContainer StampedSkillTags;

	/** Whether `StampedSkillTags` was written. See `ApplySkillTagChanges`. */
	bool bSkillTagsStamped = false;

	/**
	 * Makes `SkillTags` the effective tags again: the row tags changed by every worn tag row that reaches them
	 * (`UCataclysmStatPipeline::EffectiveSkillTags`).
	 *
	 * KEEPS `Use.SpentFervour` WHEN IT IS ON, so a refresh in the middle of a use does not take that use's mark off.
	 *
	 * A TEMPLATE NEVER STAMPED (a test that wrote `SkillTags` by hand) TAKES WHAT IT HOLDS AS ITS ROW TAGS the first time,
	 * so a refresh gives back what was written rather than nothing.
	 */
	void ApplySkillTagChanges(const TArray<FCataclysmSkillTagChange>& Changes);

	/**
	 * The tags above are what a stat asked for this skill is scoped by.
	 * Issue #1815.
	 *
	 * WITHOUT THIS OVERRIDE A COST LOOKUP ON THE BASE CLASS WOULD SEE NONE OF
	 * THEM, and "Your spells cost 10%-20% less mana" would reach every skill.
	 * `UCataclysmGameplayAbility::ManaCostFor` is what asks.
	 */
	virtual const FGameplayTagContainer& SkillTagsForStats() const override
	{
		return SkillTags;
	}

	/**
	 * `Tags` without the delivery tags: `Type.Melee`, `Type.Ranged`, `Type.Projectile`, `Type.Spell` and
	 * `Type.Strike`. So a row scoped to a delivery tag does not reach what is priced with them, and a spell's spell
	 * damage is not added (`UCataclysmSkillEffects::IsSpell` reads `Type.Spell`).
	 *
	 * THE OWNER'S RULE OF 2026-12-09: "If it's something you can apply/inflict/etc then increasing your damage should
	 * also increase the damage of that thing". An increase with no type restriction reaches everything you cause; a
	 * melee, ranged or spell increase reaches only its own type. A skill's ground (`LeaveZoneAlong`) and a summon's
	 * arrival blow (`UCataclysmSummonSkill::ArrivalBlowTags`) are priced with these.
	 */
	static FGameplayTagContainer WithoutDeliveryTags(const FGameplayTagContainer& Tags);

	/**
	 * This skill's radius after the caster's area of effect. Issue #895.
	 *
	 * NOTHING READ THE AreaOfEffect ATTRIBUTE AT ALL until that issue. It
	 * existed, was clamped, was replicated, was given 100 by the shared Default
	 * class line, and every skill in the game used the radius its data stated.
	 *
	 * ANYTHING CARRYING AN AREA TAG, which is the project owner's rule of
	 * 2026-08-24. `Type.AOE` is the parent of `Type.AOE.PointBlank`,
	 * `Type.AOE.Aura` and `Type.AOE.Persistent`, and a tag query against a
	 * parent matches every child, so one check covers all three: 63 of the skill
	 * rows carry one.
	 *
	 * A RADIUS ON A SKILL WITH NO AREA TAG IS LEFT ALONE. It is a reach or a
	 * projectile's body, and enlarging those would make a sword swing longer and
	 * a bolt fatter, which is not what "increased area of effect" means to a
	 * player.
	 *
	 * ADDITIVE RATHER THAN MULTIPLICATIVE, and the design says why: "Area of
	 * effect at +2% per point stays additive, because a larger radius has no
	 * runaway." Its baseline is 100, meaning unchanged.
	 */
	UFUNCTION(BlueprintPure, Category = "Cataclysm|Skill")
	float ScaledRadiusCm() const;

	/** Which movement a use begins with: `Start`, or for a widened strike `Wide` or `Round` when the skill has one. */
	virtual ECataclysmMovementPart BeginsWithMovement() const;

	/** And which one is the blow of a use that was held, when it is let go. */
	virtual ECataclysmMovementPart EndsWithMovement() const;

	/**
	 * Whether this skill's radius is an area though the skill has no area tag, so that it grows with area of effect AND NOT
	 * WITH ATTACK RANGE, as a tagged one's does: an enchantment makes the strike a full circle, lobs the shot or turns the
	 * charge into a leap onto a crowd, Warcry's cry reaches everyone round it, and Held Fast sets every pinned enemy round
	 * it alight. Ruled by the coordinating session on 2026-12-23; see `FCataclysmRowAreas`.
	 * THE SIZE ALONE: the blow is no area damage by this, and Black Star does not halve it.
	 */
	virtual bool RadiusIsAnAreaWithoutItsTag() const { return false; }

	/**
	 * Whether starting this skill only switches it on: an aura that reserves mana, with no duration, no cooldown and no price
	 * of its own. THAT IS NO USE OF A SKILL, for any row, node or dungeon modifier (the coordinating session, 2026-12-23):
	 * otherwise "each skill use generates 1%-3% of your maximum Fervour" pays for every second press of the aura's key, at
	 * no cost and with no wait. So it raises no use event, spends no charge kept for the next use, pays no health a row asks
	 * of every skill, opens no window and is not the last skill used. `CommitAndBegin` asks it. The sound, the effect and the
	 * experience a skill earns are as before.
	 */
	virtual bool OnlySwitchesOn() const { return false; }

	/**
	 * How far `Skill` is sure to reach from where `User` has it cast: its row's figure, less whatever shortens it for this user
	 * ("30%-50% less area", "50-100 centimetres less far", Black Star's half width). WHAT LENGTHENS IT IS NOT COUNTED, so a
	 * gadget that chooses an enemy by this never chooses one its skill falls short of. 2026-12-23. Nought for a shape that
	 * reaches out to nobody.
	 */
	static float SurelyReachesCm(const AActor* User, const FCataclysmWeaponSkill& Skill);

	/**
	 * The flat reach a STRIKE gains from `melee_reach_metres` and
	 * `melee_reach_centimetres` together, in centimetres, or nothing. Issue #1515: `Ravager_keystone_b_kC` Overreach, "Your melee
	 * attacks reach 2 metres further". The rest of its sentence is `MeleePullToWithinCm`.
	 *
	 * IT MAY BE BELOW NOTHING since the new-code drawbacks' slice 6 (2026-12-18): "Your melee skills reach 50-100
	 * centimetres less far" (D3-2) is the centimetres stat at -50 to -100. Nothing adds it alone: every reader goes
	 * through `WithMeleeReachBonusCm`, which holds a shortened reach to its floor.
	 *
	 * STRIKES ONLY, ruled 2026-09-23 under the owner's delegation: a Strike's
	 * radius is how far it reaches, while a Charge's is the width of its path and
	 * a Flicker has no reach. Asked with the skill's own tags, so the row's
	 * `Type.Melee` scope decides which strikes it reaches, the basic attack among
	 * them.
	 *
	 * ADDED AFTER EVERY MULTIPLIER, by the same ruling: `ScaledRadiusCm` and
	 * `UCataclysmBasicAttack::ReachCmOf` both add it last, so the final reach is
	 * exactly this much longer whatever area of effect or range increase does.
	 */
	float MeleeReachBonusCm() const;

	/**
	 * `ReachBeforeBonusCm`, a strike's reach after every multiplier, with `MeleeReachBonusCm` added: THE ONE PLACE THE
	 * BONUS IS ADDED, so the swing (`ScaledRadiusCm`) and the walk that stops within reach of it
	 * (`UCataclysmBasicAttack::ReachCmOf`) cannot disagree.
	 *
	 * A SHORTENED REACH HAS A FLOOR (D3-2, ruled 2026-12-18, Q13 and F5): when the bonus is below nothing, the result is
	 * never below `MeleeReachFloorShare` of the skill's stated radius. Nor does the floor raise a reach something else
	 * set lower: when `ReachBeforeBonusCm` is already below the floor, it is the floor. So an area reduction on a melee
	 * area strike (Backswing) keeps what it did. A bonus of nothing or more is added as it always was.
	 */
	float WithMeleeReachBonusCm(float ReachBeforeBonusCm) const;

	/**
	 * The share of a strike's stated radius a shortened reach is held to, D3-2's floor: "Your melee skills reach 50-100
	 * centimetres less far". Ruled 2026-12-18 (Q13, F5). The shortest melee reach in the data is 1.5 m, so the floor is
	 * at least 75 cm, which reaches an enemy standing against the player (a strike from the player's own body reaches the
	 * near edge of the enemy's).
	 */
	static constexpr float MeleeReachFloorShare = 0.5f;

	/** The stat Overreach grants: flat metres of reach on a melee strike. */
	static const TCHAR* MeleeReachMetresStat;

	/**
	 * The stat the reach enchantment grants: flat centimetres of reach on a melee
	 * strike, "Your melee skills have +50-100 centimetres reach". A second stat
	 * rather than a rename of the first, so the enchantment rolls whole numbers
	 * (issue #2883, D8) while Overreach keeps its 2 metres. Ruled by the
	 * coordinating session on 2026-11-25. MeleeReachBonusCm reads both.
	 */
	static const TCHAR* MeleeReachCentimetresStat;

	/**
	 * `melee_hits_pull_to_within_metres`: how near every landed blow of this skill pulls its target, in metres from the
	 * skill's user. Overreach (`Ravager_keystone_b_kC`), the owner's Ravager tree edit of 2026-12-21: "Your melee attacks
	 * reach 2 metres further and pull each enemy they hit to within 2 metres of you. Attacks that already move enemies get
	 * only the reach, and Movement skills get neither." Asked with the skill's tags, so the row's `Type.Melee` scope decides
	 * which skills it reaches. No gameplay attribute; in `UCataclysmPlayerClassStats::StatsWithNoAttribute()`.
	 */
	static const TCHAR* MeleeHitsPullToWithinMetresStat;

	/**
	 * The centimetres `MeleeHitsPullToWithinMetresStat` gives this skill: nought with no row, for a Movement skill, and for
	 * a skill whose own cells move what it strikes (a `Knockback`, or a `ForcedMovement` of Pull, Drag or Launch). What
	 * `LayTheLandedBlowsHolds` reads, and what the stat's exemption probe observes.
	 */
	float MeleePullToWithinCm() const;

	/**
	 * The stats that lengthen what a skill itself sets going. Issue #1833,
	 * ruled 2026-09-30 under the owner's delegation. `skill_duration` is every
	 * duration a skill sets -- a buff's, an effect's, a mark's, a terrain's --
	 * asked with the skill's tags, so "Your support ability duration is
	 * increased by 50%-100%" is it scoped to `Slot.Support`. `buff_duration` is
	 * a self-buff skill's buff alone, "Buff effects you apply last 30%-60%
	 * longer". Neither has a gameplay attribute; both are in
	 * `UCataclysmPlayerClassStats::StatsWithNoAttribute()`.
	 */
	static const TCHAR* SkillDurationStat;
	static const TCHAR* BuffDurationStat;

	/**
	 * What this skill's own durations are multiplied by: one plus the caster's
	 * increases to `skill_duration`, and to `buff_duration` too when the
	 * duration is a buff's, asked with this skill's tags. Floored at nought, so
	 * a reduction past -100% ends a buff rather than reversing it. One when
	 * the caster's ability system is not this project's.
	 */
	float OwnDurationMultiplier(bool bIsBuff) const;

	/**
	 * The stats that lengthen a skill's range and quicken its projectiles.
	 * Issue #1833, ruled 2026-09-30 under the owner's delegation.
	 * `skill_range` is "Your ranged skills have 20%-40% increased range", asked
	 * with the skill's tags so the row's `Type.Ranged` scope decides which
	 * skills it reaches. `projectile_speed` is "Ranged skills have 30%-60%
	 * increased projectile speed" and its two negatives. Neither has a gameplay
	 * attribute; both are in `UCataclysmPlayerClassStats::StatsWithNoAttribute()`.
	 */
	static const TCHAR* SkillRangeStat;
	static const TCHAR* ProjectileSpeedStat;

	/**
	 * `pull_toward_aim_metres`: metres every landed blow of this skill drags its target toward the point the use was
	 * cast on (`PullTowardAimPoint`: the aim clamped to the skill's range, since 2026-12-05). The first of Death's shared enchantment mechanisms, "pull toward a point", for rows such
	 * as DTH-GAX-P-4 "Death Rattle drags every enemy it rattles 2 meters toward the point you cast it on". Asked with
	 * the skill's tags, so a row scoped to one skill's three tags reaches that skill alone. Flat, nought or less is no
	 * pull. No gameplay attribute; in `UCataclysmPlayerClassStats::StatsWithNoAttribute()`.
	 *
	 * THE OTHER POINTS FOLLOW THIS NAME: `pull_toward_blow_centre_metres`, `pull_toward_struck_enemy_metres`,
	 * `pull_toward_minion_metres` and `pull_toward_leap_start_metres`. Ruled by the coordinating session 2026-12-04.
	 */
	static const TCHAR* PullTowardAimMetresStat;

	/**
	 * The centimetres `pull_toward_aim_metres` gives this skill, asked with its tags: nought with no row, or with no
	 * character holding the skill. What `LayTheLandedBlowsHolds` reads, and what the stat's exemption probe observes.
	 */
	float PullTowardAimCm() const;

	/**
	 * `gathers_at_aim_within_metres`: "The Gathering gathers the heap at the aimed point up to 12 meters away instead of
	 * at your feet" (The Gathering's skill enchantment, DEM-WHP-U-2, 2026-12-21). Flat metres, asked with the skill's
	 * tags; nought or less is no row. Above nought, every landed blow of this skill drags its target THE WHOLE WAY to the
	 * aimed point, held to these metres from where the use is cast (`AimedPointWithin`), in place of the skill's own
	 * Knockback, Pull, Drag and Launch and of `pull_toward_aim_metres`. Its holds and its stun still apply, there. Its
	 * own stat and not a long `pull_toward_aim_metres`: The Gathering states no range, so that pull's point is the aim
	 * itself, however far. No gameplay attribute; in `UCataclysmPlayerClassStats::StatsWithNoAttribute()`.
	 */
	static const TCHAR* GathersAtAimWithinMetresStat;

	/** The centimetres `GathersAtAimWithinMetresStat` gives this skill, asked with its tags: nought with no row. */
	float GathersAtAimWithinCm() const;

	/**
	 * `trap_thrown_metres`: how far a use of a row stating `PlacesTrap=1` throws its trap toward the aim, in metres.
	 * Proximity Mine's skill enchantment, WAR-DAG-S-3, ruled by the coordinating session 2026-12-09: "Your Proximity
	 * Mine can be thrown up to 10 metres instead of planted at your feet". Asked with the skill's tags, so a row scoped to one
	 * skill's tags reaches that skill alone. Flat; nought or less places the trap at the feet, as before. No gameplay
	 * attribute; in `UCataclysmPlayerClassStats::StatsWithNoAttribute()`.
	 */
	static const TCHAR* TrapThrownMetresStat;

	/**
	 * The centimetres `trap_thrown_metres` gives this skill, asked with its tags: nought with no row, or with no
	 * character holding the skill. What `PlaceItsTrapInstead` reads, and what the stat's exemption probe observes.
	 */
	float TrapThrownCm() const;

	/**
	 * `trap_worn_rearm_seconds`: Snare Line's skill enchantment, WAR-WHP-S-2, accepted by the coordinating session
	 * 2026-12-13: "Your Snare Line is worn instead of placed: it follows you and lashes out at the first enemy to come
	 * within 4 meters of you, once every 3 seconds". Asked with the skill's tags. Above nought, a use of a row stating
	 * `PlacesTrap=1` places its trap ON THE PLAYER, the trap goes where the player goes, and it is armed again that many
	 * seconds after each lash instead of being used up (`ACataclysmMinion::WearOn`). A new press takes off the trap the
	 * same key already has worn (ruled Q3 of batch 7). Flat; no gameplay attribute; in
	 * `UCataclysmPlayerClassStats::StatsWithNoAttribute()`.
	 */
	static const TCHAR* TrapWornRearmSecondsStat;

	/** The seconds `trap_worn_rearm_seconds` gives this skill, asked with its tags: nought for a trap that is placed. */
	float TrapWornRearmSeconds() const;

	/**
	 * `trap_burning_patch_seconds`: how many seconds the burning patch of a trap that goes off stays (Volatile Mixture at 5
	 * points; the Saboteur tree edit, 2026-12-21). Asked with the tags of the trap's cast by `LeaveTheTrapsBurningPatch`.
	 * Nought is no patch. Flat; no gameplay attribute; in `UCataclysmPlayerClassStats::StatsWithNoAttribute()`.
	 */
	static const TCHAR* TrapBurningPatchSecondsStat;

	/**
	 * `trap_cuts_each_for_seconds`: "Your Gut Wire is not used up: it cuts each enemy that crosses it, once each, for 5
	 * seconds" (Gut Wire's skill enchantment, WAR-DAG-H-2, accepted by the coordinating session 2026-12-21). Asked with the
	 * skill's tags; flat; rows from several items ADD. Above nought, a use of a row stating `PlacesTrap=1` places a trap
	 * that stands for that many seconds, goes off for every enemy within its trigger radius it has not struck yet, and is
	 * not used up: `TrapLifeSeconds` and `TrapStrikesEach`, which Vanishing Trap's blade trap has from its row. So, as that
	 * one's, its life is lengthened by the player's rows on how long traps last and is not made endless by "Traps do not
	 * expire". ONCE EACH FOR AS LONG AS IT STANDS (`ACataclysmMinion::StayForEachEnemyOnce`): an enemy cut beside the one
	 * that set the wire off, by a row widening its cut, is not cut again when it crosses. No gameplay attribute.
	 */
	static const TCHAR* TrapCutsEachForSecondsStat;

	/** The seconds `trap_cuts_each_for_seconds` gives this skill, asked with its tags: nought for a trap used up once. */
	float TrapCutsEachForSeconds() const;

	/**
	 * `terrain_wall_ring_metres`: the radius of a ring of wall a skill whose row raises a wall raises round the caster
	 * instead of a wall along a line, Upthrust's skill enchantment (DEM-HAM-S-2, accepted by the coordinating session
	 * 2026-12-13), "Upthrust raises a 5 meter ring of rock around you instead of a line". Read by `LeaveTerrainAlong`,
	 * which raises the ring (`ACataclysmTerrain::SpawnWallRing`), and by the strike's search for its targets, which then
	 * strikes only what stands on the ring: every enemy from `WallRingBandCm` inside the radius to as far outside it
	 * (ruled Q10), and no enemy inside it (Q12). Flat; no gameplay attribute; in
	 * `UCataclysmPlayerClassStats::StatsWithNoAttribute()`.
	 */
	static const TCHAR* TerrainWallRingMetresStat;

	/** How far inside and outside the ring's radius an enemy stands to be struck as it rises: the 4 to 6 metres of Q10. */
	static constexpr float WallRingBandCm = 100.0f;

	/**
	 * The ring's radius in centimetres for this skill: `terrain_wall_ring_metres` asked with its tags, widened by area
	 * of effect as a wall along a line is lengthened by it. Nought for a skill whose row raises no wall, and with no row.
	 */
	float WallRingCm() const;

	/**
	 * `wall_bends_into_half_ring_metres`: "Your Shield Wall is 8 meters long and bends around you in a half circle"
	 * (Shield Wall's skill enchantment, WAR-SHD-S-3, approved by the coordinating session 2026-12-19). Flat, the wall's
	 * length along its bend in metres, asked with the skill's tags. Above nought, `LeaveTerrainAlong` raises the wall as
	 * half a ring round its first point, its middle toward its second, of the radius that makes the bend that long
	 * (`ACataclysmTerrain::SpawnWallRing` with `HalfRingDegrees`), instead of a wall along a line. Shield Wall's self
	 * buff passes the caster and a point toward its aim, so the half ring stands round the caster, facing the aim, open
	 * behind. NOT WIDENED BY AREA OF EFFECT, as a wall's length never is. Upthrust's whole ring
	 * (`TerrainWallRingMetresStat`) wins when a skill has both. No gameplay attribute.
	 */
	static const TCHAR* WallBendsIntoHalfRingMetresStat;

	/** How much of the circle a bent wall stands on: half. */
	static constexpr float HalfRingDegrees = 180.0f;

	/** The bent wall's length along its bend, in centimetres, for this skill; nought with no row or no wall. */
	float WallHalfRingLengthCm() const;

	/**
	 * `buff_ground_thrown_metres`: how far a self buff whose row lays ground throws that ground toward the aim, in metres,
	 * and the caster blinks after it. Smoke Bomb's skill enchantment, WAR-DAG-P-4, accepted by the coordinating session
	 * 2026-12-10: "Your Smoke Bomb is thrown up to 10 metres and you blink into the cloud". Asked with the skill's tags,
	 * so a row scoped to one skill's tags reaches that skill alone. Flat; nought or less lays the ground at the feet, as
	 * before. No gameplay attribute; in `UCataclysmPlayerClassStats::StatsWithNoAttribute()`.
	 */
	static const TCHAR* BuffGroundThrownMetresStat;

	/**
	 * The centimetres `buff_ground_thrown_metres` gives this skill, asked with its tags: nought with no row, or with no
	 * character holding the skill. What `UCataclysmSelfBuffSkill::ActivateAbility` reads, and what the stat's exemption
	 * probe observes.
	 */
	float BuffGroundThrownCm() const;

	/**
	 * The point `pull_toward_aim_metres` drags a target toward: THE SKILL'S CAST POINT, the aim clamped to the range it
	 * states (`AimedPointWithin`), and the aim itself for a skill that states no range. Ruled by the coordinating
	 * session 2026-12-05 as a judgement, recorded in `docs/DECISIONS.md`: Death Rattle's row reads "toward the point
	 * you cast it on", and its own sentence names that point, "a point up to 12 meters away". The first enemy, which a
	 * Debuff centres its circle on, cannot be the point: a lone enemy would be its own centre and never move.
	 *
	 * NO RANGE, NO CLAMP: `AimedPointWithin(0)` is the caster's own place, which would turn every pull of a skill
	 * stating no range (The Gathering, a Strike) into a pull to the caster. Virtual for the projectile with no speed,
	 * whose seize is centred on the point it stored at the press.
	 *
	 * AND THE POINT A ROW'S OWN `Pull` DRAWS TOWARD when it states `PullsToLandingPoint=1` (2026-12-21), which only a
	 * projectile with no speed may.
	 */
	virtual FVector PullTowardAimPoint() const;

	/**
	 * The range this skill states, after the caster's increases to
	 * `skill_range` asked with this skill's tags, floored at nought. EVERY READ
	 * OF THE STATED RANGE GOES THROUGH THIS, so a ranged skill aims, searches,
	 * glances and judges its reach at the same distance.
	 *
	 * NOT the on-death reach (`OnDeathRangeCm`): a judgement of the same
	 * ruling, "range" is the skill's stated Range and not the reach of what
	 * happens when its target dies.
	 *
	 * THE STATED RANGE WHEN THIS SKILL HAS NO OWNER YET -- a template a test
	 * builds directly, or one not yet given to an ability system. It asks
	 * `GetCurrentActorInfo` and not `GetAbilitySystemComponentFromActorInfo`,
	 * which raises an ensure when there is no actor information.
	 */
	float ScaledRangeCm() const;

	/**
	 * The speed this skill states for its projectile, after the caster's
	 * increases to `projectile_speed` asked with this skill's tags.
	 *
	 * FLOORED AT A TENTH OF THE STATED SPEED, a judgement of the same ruling: a
	 * projectile's speed of nought means it arrives at once, like a beam, so a
	 * floor of nought would make enough "slower" into instant. The worst
	 * shipped combination, -50% and -35%, leaves 0.15, so no shipped roll meets
	 * the floor. A stated speed of nought -- Compel, a beam -- stays nought.
	 */
	float ScaledProjectileSpeed() const;

	/**
	 * The radius of the ground this skill leaves, after area of effect.
	 *
	 * ALWAYS SCALED, unlike the radius above, because a zone's damage IS area
	 * damage whatever the skill that left it was. The design: "A zone's own
	 * damage is area damage, decided where the zone deals it."
	 */
	UFUNCTION(BlueprintPure, Category = "Cataclysm|Skill")
	float ScaledGroundRadiusCm() const;

	/**
	 * The caster's area of effect as a plain multiplier, or 1.0 for a caster
	 * with none.
	 */
	float AreaOfEffectMultiplier() const;

	/**
	 * This skill's own base critical strike chance, or -1 to take the default.
	 *
	 * ON THE GRANTED INSTANCE AND NOT ON THE CLASS, for the same reason
	 * `SkillTags` and `Params` are: one class stands for every skill of that
	 * shape, so two characters holding different Projectile skills share
	 * `UCataclysmProjectileSkill` and differ only in what is stamped here.
	 *
	 * WHY IT IS NOT WRITTEN ONTO THE CHARACTER. A character holds six skills at
	 * once and the ability system has one `CritChance` attribute, so writing this
	 * onto the character would mean the last skill granted decided the chance for
	 * all six. Instead each hit carries the chance of the skill that dealt it, as
	 * a set-by-caller magnitude on the damage effect, and the character's
	 * attribute holds the default for every skill that states nothing. Issue
	 * #657.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill")
	float CritChancePercent = -1.0f;

	/**
	 * What this skill cost the last time it was used, as a percentage of the
	 * character's maximum health. Issue #983.
	 *
	 * WRITTEN BY `PayHealthCost` (and by `PayTheCostMovedOntoHealth`, for the two
	 * starts that pay and are no use) AND READ WHEN A BLOW IS DEALT. The Masochist's
	 * Grand Tithe node asks about "a skill whose health cost is above 10% of
	 * your maximum health", and nothing anywhere recorded what a skill had cost.
	 *
	 * WHAT WAS REALLY CHARGED, NOT WHAT THE SKILL ROW STATES. The total is a mana
	 * cost this character pays from health, plus the skill's own share of CURRENT
	 * health, plus the character's added share of MAXIMUM health, so it depends on where the character's health stood at the
	 * moment of the cast and on how many points are in Deeper Cuts. Neither is
	 * knowable from the skill row alone.
	 *
	 * MEASURED AGAINST MAXIMUM HEALTH, because that is what the node asks about,
	 * even though half the total was a share of current health.
	 *
	 * IT OUTLIVES THE CAST THAT WROTE IT, because an ability is instanced per
	 * actor. That is correct rather than a leak: it belongs to this skill, and
	 * every blow this skill deals should read it, including one from a
	 * projectile that lands seconds later. `PayHealthCost` writes it on every
	 * use rather than only on a use that charged something, so a skill that cost
	 * nothing records a real zero instead of keeping the last cast's figure.
	 *
	 * -1 MEANS THE SKILL HAS NOT BEEN USED YET, or that maximum health could not
	 * be read. Zero means it was used and cost nothing, which is every skill in
	 * the game except Blood Pyre for a character with no point in Deeper Cuts.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill")
	float LastHealthCostPercentOfMaximum = -1.0f;

	/**
	 * The damage percent this use drew, for a skill stating `DamageRollMin` and `DamageRollMax`; -1 before its first
	 * use and for every skill stating none. Issue #2580, [N3]. Drawn once per use in `CommitAndBegin`, so every blow
	 * of one use deals the same figure, and read back by `GetDamagePercent`.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill")
	float RolledDamagePercent = -1.0f;

	/**
	 * The name `Effect=` writes on a self buff that draws one buff from the game's random-buff pool,
	 * `UCataclysmAbilitySystemComponent::RandomBuffTable`. Issue #2580, [N5]. `RANDOM_BUFF_EFFECT` in
	 * `tools/generate_datatables.py` holds the same name; it names no row of the Status Effects sheet.
	 */
	static const TCHAR* RandomBuffEffect;

	/** Whether this skill's `Effect=` cell is `RandomBuffEffect`. */
	bool DrawsARandomBuff() const;

	/**
	 * Lay on one target what a landed contact of this skill's FIRED PROJECTILE carries beyond its damage, its burn and
	 * its stated ailment: the shove, the stun, the forced movement and the knockdown `HitTargets` lays on every landed
	 * blow (`LayTheLandedBlowsHolds`), then the named effects (`ApplyNamedEffectsTo`). Ruled by the coordinating
	 * session 2026-11-17, issue #2580: a projectile with a speed hits through `ACataclysmProjectile::HitOne`, which
	 * never passed through `HitTargets`, so none of them reached what it touched. The same code, not a copy.
	 *
	 * AND, LAST, A NAIL for a row stating `CritChanceAgainst`: issue #2885, the Death Crossbow draft's C1, slice DS5, the
	 * Crossbow's Coffin Nail (`UCataclysmCoffinNails::DriveInto`), in the firer's name.
	 *
	 * @param BurstsAt  the middle of the burst that struck it, for a shot fired with `PullsToWhereItBurstsStat`; otherwise unset
	 * @return whether the contact pinned the target, for a line `OnDeath=Release` binds when the shot finishes
	 */
	bool LayWhatALandedShotCarries(AActor* Firer, AActor* Target, float Dealt, bool bCritical = false,
								   const TOptional<FVector>& BurstsAt = TOptional<FVector>()) const;

	/**
	 * For a row stating `PullsNeighboursWithin`: draw every enemy but `Struck` within that distance of `Where`, widened by
	 * area of effect, to `Where` by the row's `ForcedMovementDistance`, in `Puller`'s name, and answer how many moved. For
	 * each enemy a self buff's blows strike (the Void Warhammer's Weight) and each enemy a flying shot lands on (the Void
	 * Spear's Anchor), whether or not the blow killed it. Every pull rule applies, the halving inside 5 seconds included.
	 */
	int32 DrawTheNeighboursTo(AActor* Puller, const AActor* Struck, const FVector& Where) const;

	/**
	 * Pay this slot's mana on hit into `AbilitySystem`: what `ApplyManaOnHit` pays its own caster, for a contact that
	 * never passes through `HitTargets`. Issue #2722, approved by the coordinating session on 2026-11-19: a ranged basic
	 * attack's shot lands through `ACataclysmProjectile::HitOne`, so the design's "returns 6 mana each time it lands"
	 * paid nothing for a Wand, Crossbow, Staff or Two-Handed Crossbow. THE FIRER'S ABILITY SYSTEM IS PASSED IN, as the
	 * Fervour beside the call reads it, because a shot lands after its use has ended. Nothing for a slot with no mana on
	 * hit, which is every slot but the basic attack, and nothing while mana on hit is removed.
	 */
	void PayManaOnHitTo(UAbilitySystemComponent* AbilitySystem) const;

	/**
	 * Pay `Firer` the Fervour this skill's row states for one enemy a flying shot of its landed on, held to the row's cap
	 * a cast, and answer what arrived. Issue #2885, the Death draft's N19, slice DS5: the Spear's Soul Lance, `HitFervour=1;
	 * HitFervourPerCast=4`, "each enemy it hits gives you 1 Fervour, at most 4 a throw". CALLED FROM
	 * `ACataclysmProjectile::HitOne`, at a contact that landed and carried damage, beside `LayWhatALandedShotCarries`.
	 *
	 * THE CAP COUNTS THE ROW'S OWN FIGURES, a judgement of slice DS5: what each contact offered, before the generation
	 * rate and whether a full pool took it, so "at most 4 a throw" is four enemies' worth however the pool stood. EACH
	 * CONTACT IS ITS OWN LANDING, as `fervour_per_enemy_hit`'s are (ruled 2026-09-16): a return pass pays again, under the
	 * same cap. PAID TO THE FIRER'S OWN ABILITY SYSTEM, as that Fervour is, because a shot lands after its use has ended.
	 *
	 * @param StatedPaidThisUse  the row's figures this use has already paid, which this adds to: the record the use's
	 *                           projectiles share (`ACataclysmProjectile::HitFervourStatedInItsUse`)
	 * @return the Fervour that arrived: nought for a row stating none, for a use at its cap, and for a full pool
	 */
	float PayHitFervourFor(AActor* Firer, float& StatedPaidThisUse) const;

	/**
	 * How far the character had moved on foot since its own last melee attack when
	 * this skill was last used, in metres. Issue #41, slice 2.
	 *
	 * WHAT IT IS FOR. Headlong, option 3 of the Ravager capstone at 25 points:
	 * "Each melee attack reaches 1 metre further for every 2 metres you have moved
	 * on foot since your last one, up to 5 metres" (2026-12-22). That asks about
	 * the attack rather than about this instant, so the distance is measured when
	 * the skill is paid for. `MeleeReachBonusCm` reads it while the attack runs.
	 *
	 * IT OUTLIVES THE CAST THAT WROTE IT, for the reason the health cost does: an
	 * ability is instanced per actor, and a projectile that lands seconds later
	 * should read what its own cast measured. `CommitAndBegin` writes it on every
	 * use, so a use that followed no movement records a real zero rather than
	 * keeping the last one's figure.
	 *
	 * -1 MEANS THE SKILL HAS NOT BEEN USED YET, or that there was no ability
	 * system component of this project's own to ask. Zero means it was used and
	 * the character had not moved since its own last melee attack.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill")
	float LastMetresMovedBeforeUse = -1.0f;

	/**
	 * THIS SKILL'S LATEST USE, as `UCataclysmAbilitySystemComponent::BeginAUse` numbered it, for "Each of your skills
	 * hits at most one enemy per use" (D1-1, the new-code drawbacks' slice 1, 2026-12-18). 0 before the first use, and
	 * for a skill whose user has no ability system of this project's own. Written by `BeginANewUse`.
	 *
	 * EVERY BLOW THE SKILL BUILDS CARRIES IT (`FCataclysmHitDelivery::UseNumber`), and a projectile copies it when it is
	 * fired (`ACataclysmProjectile::UseNumber`), because the next use writes this before an earlier shot lands. A blow
	 * of something the use leaves behind -- a ground zone, a trap, a planted weapon, a minion -- carries none, so the
	 * row does not reach it.
	 */
	int32 UseNumber = 0;

	/**
	 * The angle, in degrees, this use's aim is turned by: "Your skills fire up to 15-30 degrees away from where you
	 * aim, at random" (D3-4, the same slice). Drawn once a use by `DrawThisUsesAimOffset`, so every shot and every
	 * reading of the aim one use makes is turned alike. Positive turns the aim as a positive yaw does, from +X toward
	 * +Y. 0 for a character without the row.
	 */
	float ThisUseAimOffsetDegrees = 0.0f;

	/**
	 * Draw this use's aim offset: a uniform angle between minus and plus the user's `aim_offset_degrees`, held to
	 * 0-180. 0 for the basic attack (Q1: the basic attack is not one of "your skills"). The console variable
	 * `Cataclysm.AimOffsetRoll` pins the draw for tests: from 0, the most clockwise, to 100, the most anticlockwise.
	 */
	void DrawThisUsesAimOffset();

	/** The most degrees `DrawThisUsesAimOffset` may turn a use, either way, 0-180. 0 for the basic attack. */
	float MostAimOffsetDegrees() const;

	/**
	 * Begin a new use of this skill: a new `UseNumber` and a new aim offset. Called by `CommitAndBegin` for every use,
	 * and by `UCataclysmAuraSkill` for each pulse, because each pulse is one use (Q4).
	 */
	void BeginANewUse();

	/** Whether this use is a cast of a gadget's volley (`FCataclysmVolley`, 2026-12-21). */
	bool IsACastOfAVolley() const;

	/**
	 * Take out of `Found` everyone another cast of this use's volley has struck; then, with `AtMost` above nought, all but
	 * the first `AtMost` of them. Nothing for a use that is no cast of a volley.
	 *
	 * ASKED OF WHAT A SEARCH FOUND, BEFORE THE USE DOES ANYTHING WITH IT, so an enemy left out is not counted among the
	 * enemies struck together, its burn is not consumed and nothing is laid on it. A search that takes the nearest few is
	 * made without its limit in a volley, and the limit is given here, so it takes the nearest it may still strike.
	 */
	void LeaveOutWhomAnotherCastStruck(TArray<AActor*>& Found, int32 AtMost = 0) const;

	/** Give a trap this use placed the use's cast of a volley, for the blasts it will make. Nothing with no volley. */
	void PutInItsVolley(ACataclysmMinion* Trap) const;

	/**
	 * Whether "You cannot use the same skill twice in a row" (D1-2) refuses this skill now: the user holds
	 * `same_skill_twice_refused` for its tags and it is the last skill the user used. Never for the basic attack (Q1).
	 * Asked by `CanActivateAbility`, by `PressRefusalLine` and by `UCataclysmSkillBar`, so the refusal and what the bar
	 * draws cannot disagree.
	 */
	bool RefusedAsTheSameSkillTwice(const UAbilitySystemComponent* AbilitySystem,
									FGameplayAbilitySpecHandle Handle) const;

	/**
	 * How far a charge has gone, for the blow it is dealing at this moment, in
	 * metres; and the range it used. Ruled 2026-10-08.
	 *
	 * NOT THE FIELD ABOVE. That is the walk BEFORE the press and is written once
	 * when the skill is paid for. These two are the ground the skill covered
	 * AFTER the press, and they hold a figure ONLY WHILE A CHARGE IS DEALING ITS
	 * OWN BLOW: `UCataclysmMovementSkill::HitScaledAsACharge` writes them, calls
	 * `HitScaled`, and puts back what they held. `HitTargets` copies them onto
	 * the delivery of every blow it deals, so at any other moment, and for every
	 * other skill shape, a blow is told -1 and -1.
	 *
	 * THEY DO NOT OUTLIVE THE BLOW, unlike the field above, and that is the
	 * point: a walked charge strikes what it passes as it passes it, and each
	 * of those blows is told the walk so far.
	 */
	float BlowMetresCharged = -1.0f;
	float BlowChargeRangeMetres = -1.0f;

	/**
	 * The next-use charges the last use spent, as increased damage. Issue #1833,
	 * phase 2: "your next skill deals 30%-60% increased damage".
	 *
	 * SPENT WHEN THE USE IS PAID FOR, AND CARRIED BY EVERYTHING THAT USE DEALS
	 * ITSELF: its hits, the projectiles it fires and the ground it leaves. Ruled
	 * 2026-09-24, after this project's Headlong rule, which measures its attack
	 * the same way. NOT ITS DAMAGE OVER TIME: "increased damage" in this game is
	 * attack and spell damage, the owner's decision of 2026-08-25.
	 *
	 * IT OUTLIVES THE CAST, for the reason `LastMetresMovedBeforeUse` gives; each
	 * use writes it, a use that spent nothing writing nought.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill")
	float LastNextUseIncreasePercent = 0.0f;

	/**
	 * What the effectiveness charges the last use spent multiply its damage by:
	 * 3 for "your next skill is cast at 300% effectiveness", 1 for none. Issue
	 * #1833, timed grants. A "more" on what the use deals itself, carried the
	 * way `LastNextUseIncreasePercent` is, and not to its damage over time.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill")
	float LastNextUseMoreMultiplier = 1.0f;

	/**
	 * Set, the last use was the Nth of a worn "every Nth attack" row and deals
	 * no damage. Issue #1833, phase 2, ruled 2026-09-24: none at all, its burn
	 * included. Its hits carry a multiplier of nought, so none resolves and
	 * nothing "on hit" fires; `UCataclysmSkillEffects::ApplyDamageOverTime`
	 * reads this and applies nothing for the skill. Written by every use.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill")
	bool bThisUseDealsNoDamage = false;

	/**
	 * How far THIS use hits every enemy around its user, in centimetres; nought, which is every use no row rolled
	 * for, leaves the skill's own shape alone. Ruled 2026-10-06: "Melee skills have a 10%-20% chance to hit all
	 * enemies within 3 meters". Written by every use; read by `UCataclysmStrikeSkill::SwingOnce`, and by no other
	 * shape.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill")
	float ThisUseHitsAllWithinCm = 0.0f;

	/**
	 * How many commanded creatures this skill's last order sent onto its target.
	 *
	 * TWO ROWS ORDER ANY: the Staff's Compel, "everything you command strikes that same enemy at once", a projectile,
	 * and since 2026-11-24 the Greatsword's Gravebell, a strike (issue #2885, the Death draft's N4). Zero for every
	 * other skill, and for one cast by a character commanding nothing. ON THE BASE CLASS SINCE THAT DAY, as the order
	 * is (`OrderEveryCommandedStrikeOn`); it was the projectile template's alone.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill")
	int32 CommandedStrikes = 0;

	/**
	 * How many of the caster's minions this skill's last detonation exploded. Issue #2885, the Death draft's N3
	 * (`Detonates=1`). Zero for every skill that states none. Read by tests.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill")
	int32 MinionsDetonated = 0;

	/**
	 * Where each minion this skill's last detonation set off stood, in the order they were found: those in the skill's
	 * area, one an earlier one's blast set off first (Mass Grave) included, and not one that ring reached outside the
	 * area. Read by Marrow Lance's skill enchantment (`UCataclysmProjectileSkill::DetonatedMinionsLanceMetresStat`),
	 * which empties it. 2026-12-21.
	 */
	TArray<FVector> DetonatedAt;

	/**
	 * Which enemies the detonations of this skill's open group have struck, so each enemy is struck by one blast of the
	 * group (`FCataclysmStruckOnce`, the shotgun stat ruled 2026-12-05). Null while no group is open, and always null for
	 * a skill that can shotgun (`CanShotgun`).
	 *
	 * OPENED BY `DetonateOwnMinionsWhere` FOR ITS OWN CALL when nothing has opened one, so one landing's minions and
	 * remains are one group. OPENED WIDER BY A CALLER whose instances are one group across several calls: a movement
	 * skill's start and end, a scattered throw's points, and the projectiles of one fanned use or one throw (each
	 * projectile carries its use's record, `ACataclysmProjectile::DetonationsOfItsUse`). READ BY THE BLASTS:
	 * `ACataclysmMinion::ExplodeSetOffBy` for a minion, Mass Grave's chain included, and `UCataclysmRemains::Detonate`
	 * for remains.
	 */
	TSharedPtr<FCataclysmStruckOnce> DetonationsStruck;

	/**
	 * The Fervour this skill's last use spent when its row states `SpendsAllFervour=1`: its own cost and every point
	 * held beside it. Nought for every other skill and for a free start that pays nothing. Issue #2885, the Death
	 * draft's N13, slice DS4: what `ScalingSource=FervourSpent` counts, the Wand's Requiem, "1% more for every Fervour
	 * spent". Written by `UCataclysmStrikeSkill::ActivateAbility` when the use is paid for, read at the blow.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill")
	float FervourSpentThisUse = 0.0f;

	/**
	 * Every Fervour this skill's last use spent, whatever spent it: its cost (an Ultimate's 50, Borrowed Step's use on
	 * cooldown), Soul Fuel's spend (`SoulFuelSpentThisUse`) and a `SpendsAllFervour=1` row's rest (Requiem). Nought for a
	 * use that spent none. The Death finish slice A (2026-11-26): what "skills that spend Fervour" reads. Written by
	 * `CommitAndBegin` and by Requiem's spend; read by `AreaOfEffectMultiplier` for Pyre's "for every 5 Fervour they
	 * spend", and above nought it puts `SpentFervourTag` on this skill's tags for the use (`MarkTheUseAsSpendingFervour`).
	 * IT OUTLIVES THE CAST, as `LastNextUseIncreasePercent` does: each use writes it.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill")
	float FervourSpentByThisUse = 0.0f;

	/**
	 * The Fervour Soul Fuel spent on this skill's last use: "Your skills that have a cooldown, other than movement
	 * skills, spend up to 10 Fervour when you use them" (`SoulCollector_basic_spine_009`), at most the character's
	 * `SkillFervourSpendStat` (10, and Deeper Draw's 1 a point) and at most what it holds. Nought for a skill Soul Fuel
	 * does not reach (`SoulFuelReaches`). The Death finish slice A, issue #2937.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill")
	float SoulFuelSpentThisUse = 0.0f;

	/**
	 * The Fervour Soul Barrage spent on this skill's last use: "spend 50% of your current Fervour to add an additional
	 * projectile per 10 Fervour spent" (the Final Vow's third option, the owner's answer 7 of 2026-12-19). Nought for a
	 * skill it does not reach (`SoulBarrageReaches`) and for a use that spent none. The Soul Collector tree's slice 7
	 * (2026-12-20). Read by `UCataclysmProjectileSkill::ExtraProjectilesWithRows`.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill")
	float SoulBarrageSpentThisUse = 0.0f;

	/**
	 * The percent of the Fervour held that Soul Barrage spends on a use of a skill it reaches: 50 from its one row. Asked
	 * with the skill's tags. No attribute.
	 */
	static const TCHAR* SoulBarrageSpendPercentStat;

	/** How much Soul Barrage's spend buys one added projectile with: "per 10 Fervour spent", whole tens only. */
	static constexpr float FervourPerSoulBarrageProjectile = 10.0f;

	/**
	 * The Fervour Reap Again spent on this skill's last use to reset its cooldown: "When you use an Ultimate, spend 50
	 * Fervour, if able, to reset the cooldown" (the First Vow's third option). Nought for a use that spent none. The
	 * Soul Collector tree's slice 5 (2026-12-20).
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill")
	float ReapAgainSpentThisUse = 0.0f;

	/**
	 * The Fervour Reap Again spends to reset an Ultimate's cooldown: 50 from its one row. Above nought, a paid use of a
	 * skill made for the Ultimate slot spends it when the pool holds that much, and clears the cooldown that use started.
	 * Asked with the skill's tags. No attribute.
	 */
	static const TCHAR* UltimateCooldownResetFervourCostStat;

	/**
	 * The most Fervour Soul Fuel spends on one use: Soul Fuel's 10 (one row from its first point) and Deeper Draw's 1 a
	 * point ("up to 20 Fervour a skill", which its tenth point reaches). Asked with the skill's tags. No attribute.
	 */
	static const TCHAR* SkillFervourSpendStat;

	/**
	 * The increased damage, in percent, a use deals for each whole Fervour Soul Fuel spent on it: "+1% increased damage
	 * for every 4 points for each Fervour they spend", one row at each of 4, 8 and 12 points. Added to what the use deals
	 * itself through `LastNextUseIncreasePercent`. No attribute.
	 */
	static const TCHAR* DamagePerSoulFuelFervourStat;

	/**
	 * Soul Snare's skill enchantment (DTH-WND-P-7, accepted by the coordinating session 2026-12-13): "Your Soul Snare
	 * holds up to 6 of the wisps it frees instead of letting them loose; using Soul Snare again releases every held wisp
	 * at once where you aim". Flat, the most held; above nought, what dies under the rising curse a use of this skill
	 * lays is held rather than let loose. Asked with the skill's tags when the curse is laid, and given to the mark
	 * (`UCataclysmRisingCurse::BanksUpTo`). No attribute; it is in `UCataclysmPlayerClassStats::StatsWithNoAttribute()`.
	 * What the bank does is `UCataclysmWispBank`.
	 */
	static const TCHAR* SnareBankedWispsMostStat;

	/** What `SnareBankedWispsMostStat` holds for this skill now, rounded down, never below nought. */
	int32 SnareBanksUpTo() const;

	/**
	 * The increased area of effect, in percent, for every whole 5 Fervour a use spent: Pyre's "+1% increased Area of
	 * Effect per point for every 5 Fervour they spend". Read by `AreaOfEffectMultiplier` with `FervourSpentByThisUse`.
	 * No attribute.
	 */
	static const TCHAR* AreaPerFiveFervourSpentStat;

	/**
	 * `Use.SpentFervour`: put on this skill's tags for a use that spent Fervour, and taken off for one that spent none,
	 * so a passive row scoped to it ("Skills that spend Fervour": Soul Shatter's critical strike chance, Final Rites'
	 * damage against Elite and stronger) reaches every blow of that use: its hits, the projectiles it fires (which copy
	 * the tags) and the ground it leaves. Invalid before the tag table loads, and then nothing is marked.
	 */
	static FGameplayTag SpentFervourTag();

	/**
	 * Whether Soul Fuel reaches this skill. "Your skills that have a cooldown, other than movement skills": a skill with
	 * a cooldown, not made for the movement slot. AND NOT AN ULTIMATE (the coordinating session's ruling 1 of
	 * 2026-11-25: every Ultimate costs 50 and Soul Fuel adds nothing to one). AND NOT A SKILL WHOSE OWN ROW ALREADY SPENDS
	 * OR HOLDS FERVOUR (ruling 2, issue #2937): the Sword's Cold Blood (`HoldsFervour=1`, its purpose is holding Fervour)
	 * and the Wand's Requiem (`SpendsAllFervour=1`, it already spends all of it). The rule is the two keys, not the two
	 * names, so a later row stating either is skipped too.
	 */
	bool SoulFuelReaches() const;

	/**
	 * Soul Fuel's spend for this use: take at most `SkillFervourSpendStat` and at most what is held, record it as a spend
	 * (the clock, `fervour_spent` with this skill's tags, `resource_consumed`, the War count, as `ApplyCost` records a
	 * cost), and answer it. Nought for a skill it does not reach, a character without the node, or an empty pool.
	 */
	float SpendSoulFuel(UCataclysmAbilitySystemComponent* AbilitySystem);

	/**
	 * Whether Soul Barrage reaches this skill: no skill here; a projectile skill that added projectiles reach says so
	 * (`UCataclysmProjectileSkill::SoulBarrageReaches`). "A melee skill spends nothing", the coordinator's ruling of
	 * 2026-12-20.
	 */
	virtual bool SoulBarrageReaches() const { return false; }

	/**
	 * Soul Barrage's spend for this use: `SoulBarrageSpendPercentStat` percent of the Fervour held, recorded as a spend
	 * as Soul Fuel records its own (`fervour_spent` with this skill's tags, `resource_consumed`, the War count), and
	 * answered. TAKEN AFTER THE SKILL'S COST AND SOUL FUEL'S SPEND, so "your current Fervour" is what is left once every
	 * earlier charge is paid. THE WHOLE SHARE EVEN WHEN IT BUYS NO PROJECTILE (under 20 held), as the owner's sentence
	 * states no exception. Only the pool: Fervour counted as held beside it cannot be spent. Nought for a skill it does
	 * not reach, a character without the row, or an empty pool. The Soul Collector tree's slice 7 (2026-12-20).
	 */
	float SpendSoulBarrage(UCataclysmAbilitySystemComponent* AbilitySystem);

	/**
	 * Reap Again for this use: for a skill made for the Ultimate slot, when the pool holds at least
	 * `UltimateCooldownResetFervourCostStat`, spend exactly that, record it as a spend as Soul Fuel records its own, and
	 * clear the cooldown of the skills made for the Ultimate slot, refilling their charges. Called after the commit, so
	 * the cooldown this use started is there to clear, and "if able" is judged once the Ultimate's own cost is paid: an
	 * Ultimate costing 50 needs 100 held (owner answer 6, 2026-12-19). Answers the Fervour spent; nought for any other
	 * skill, a character without the row, or a pool holding too little, which spends nothing. The Soul Collector tree's
	 * slice 5 (2026-12-20).
	 */
	float SpendReapAgain(UCataclysmAbilitySystemComponent* AbilitySystem);

	/**
	 * The increased damage, in percent, a use buys with `Spent` Fervour of Soul Fuel's: `DamagePerSoulFuelFervourStat`,
	 * asked with this skill's tags, for each WHOLE Fervour spent. Nought for a character without the rows, and floored
	 * at nought. `CommitAndBegin` adds it to `LastNextUseIncreasePercent` for a use that deals damage itself.
	 */
	float SoulFuelIncreasePercent(const UCataclysmAbilitySystemComponent* AbilitySystem, float Spent) const;

	/**
	 * Put `SpentFervourTag` on this skill's tags when `FervourSpentByThisUse` is above nought, and take it off when it is
	 * not. Called by `CommitAndBegin` for every use and by Requiem's spend.
	 */
	void MarkTheUseAsSpendingFervour();

	/**
	 * How many of its caster's Poisons, Bleeds and Necroses this skill's last swing cashed in. Issue #2885, the Death
	 * draft's N15 (`CashInRadius`). Zero for every skill that states none. Read by tests.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill")
	int32 AilmentsCashedIn = 0;

	/**
	 * What the ailments this skill's last swing cashed in took from every enemy together, health and energy shield. Written
	 * by `CashInOwnAilmentsAround`; read for a row of `UCataclysmStrikeSkill::CashInDealtToStruckPercentStat` (Quietus's
	 * skill enchantment, DTH-FST-U-1, 2026-12-21) and by tests.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill")
	float DamageCashedIn = 0.0f;

	/**
	 * Every Poison, Bleed and Necrosis this skill's caster laid on an enemy within the row's `CashInRadius` of `Centre`
	 * deals all the damage it had left, at once, and ends; answers how many, and records it in `AilmentsCashedIn`.
	 * Issue #2885, the Death draft's N15, slice DS4: the Fist's Quietus. THE PRECEDENT'S OWN CALL, the enchantment row
	 * "all active DoTs on nearby enemies instantly deal their remaining damage"
	 * (`UCataclysmSkillEffects::DealRemainingDamageOverTime` at 100% with each one ended), narrowed to the three
	 * ailments the sentence names. THE CASTER'S OWN: a minion's ailment is the minion's (ruled 2026-09-17), and
	 * another's is not cashed. Public so a test can drive it.
	 */
	int32 CashInOwnAilmentsAround(const FVector& Centre);

	/** Each enemy the last cash-in took something from, and where it stood: the cash-in may have killed it. For its picture. */
	TArray<TPair<TWeakObjectPtr<AActor>, FVector>> CashedInAt;

	/**
	 * Set, the use now running was counted as a channelled skill on its
	 * character's ability system, and `EndAbility` owes that system one
	 * `NoteChannelEnded`. Ruled 2026-10-08.
	 *
	 * WRITTEN IN `CommitAndBegin` AND CLEARED IN `EndAbility`, AND NOWHERE ELSE.
	 * It is what makes the count exact: a use the cost or the cooldown refused
	 * returns before it is set, so its `EndAbility` takes nothing away, and a
	 * second `EndAbility` on a use that has ended finds it clear.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Skill")
	bool bThisUseCountedAsChannel = false;

	//~ The skill-use slow. The owner's ruling of 2026-12-06: 30% less movement speed while a skill is in use
	//~ (`ACataclysmPlayerCharacter::SkillUseMovementSpeedShare`).

	/**
	 * Whether a press of this skill slows its user: a skill on the basic attack, Heavy, Special or Ultimate slot, unless
	 * it is an aura, a movement skill, a self buff, a summon or a deployable. A support never slows either. So only an
	 * attack, a curse and a projectile skill slow: the owner's answer on issue #3197, 2026-12-06, "Yes, none of them
	 * slow (Recommended)", for gadgets, summons and self buffs. AND NONE OF THOSE THAT PLACES OR LEAVES A TRAP since
	 * 2026-12-21, for every character: the owner's approval of the Saboteur's changes, question 2, "No, none of them".
	 */
	bool SlowsWhileInUse() const;

	/** Whether this is a movement skill, by its shape or by its slot. A press of one ends the skill-use slow. */
	bool IsAMovementSkill() const;

	/** Whether this is a melee attack that no Movement skill makes: a strike carrying `Type.Melee`. Headlong, 2026-12-22. */
	bool IsAMeleeAttackOnFoot() const;

	/**
	 * Whether a press of this skill is never kept waiting by another skill in use: a movement skill, or an aura. The
	 * owner, 2026-12-12: "Movement and aura (Recommended)". Every other skill waits (`UCataclysmAbilitySystemComponent::
	 * ASkillInUseBlocks`), but for one that places a gadget in the hands of a player who holds Field Engineer's fourth
	 * point, which that function answers.
	 * NOT ONE MADE FOR THE ULTIMATE SLOT, whatever its shape: since 2026-12-21 every Ultimate waits, but
	 * for such a gadget.
	 */
	bool NeverWaitsForAnotherSkill() const;

	/**
	 * Whether only a key that has JUST GONE DOWN is a press of this skill, so that a held key neither starts nor ends it. An
	 * aura, and a buff a row holds as an aura: a press switches one on or off, and the binding presses again on every frame
	 * the key is held. The owner, 2026-12-24: "you can't toggle the auras on/off". Every other skill may be cast again and
	 * again by a held key. Asked by `UCataclysmAbilitySystemComponent::ProcessAbilityInput` of `AbilitySystem`'s own skill.
	 */
	virtual bool AnswersOnlyAFreshPress(const UAbilitySystemComponent* AbilitySystem) const { return false; }

	/** Whether a use of this skill places a gadget. No skill does but one that places machines, which answers for its row. */
	virtual bool PlacesAGadget() const { return false; }

	/**
	 * What one enemy that takes every strike of one use takes in all, in percent of weapon damage, by the skill's own row:
	 * a spin's or a flicker's strikes at no extra attack speed, and its closing blow. One strike for every other skill.
	 */
	float PercentOneEnemyTakesInAll() const;

	/**
	 * What share of its damage an Ultimate deals when a trap, a gadget or an enchantment makes it for the player. The
	 * owner, 2026-12-21: an Ultimate that keeps its user from attacking deals 450% for every second it lasts, and "when a
	 * trap, a gadget or an enchantment uses such an Ultimate for you, you stay free to attack. That copy deals about 400%
	 * in all." So the Ultimate slot's own figure over `PercentOneEnemyTakesInAll`, and never above 1. 1 for every skill
	 * that is not made for the Ultimate slot, and for an Ultimate whose use leaves its user free
	 * (`ItsWholeRunBlocksOtherSkills`).
	 */
	float ShareWhenMadeForItsUser() const;

	/**
	 * Whether this skill keeps the player's other skills waiting for as long as its ability runs, and not only for its
	 * swing: a channel, a held charge-up, a repeating spin, a cast the caster stands still for, a walked charge or a
	 * repeated teleport. The per-skill table the coordinating session accepted on 2026-12-12. A rack of throws is not
	 * one: it keeps them waiting for its swing only, while its slow lasts until its last throw.
	 */
	bool ItsWholeRunBlocksOtherSkills() const;

	/**
	 * The length of this use's whole swing, which is the least time the slow lasts: the time between swings that attack
	 * speed sets (`UCataclysmBasicAttack::SecondsBetweenSwingsFor`), or the wait until the blow lands when that is
	 * longer, as a row's cast delay makes it. Attack speed is what shortens it; the game has no cast speed stat.
	 * THE SWING TIMES THIS SKILL'S USE TIME since 2026-12-16 (`GetUseTime`): a Heavy's use takes 1.2 to 2.2 swings.
	 *
	 * THE WHOLE SWING AND NOT UNTIL THE BLOW, the coordinating session's ruling of 2026-12-06: a held basic attack
	 * swings again as the last swing ends, so the slow does not lift between two swings.
	 */
	float SecondsOfTheWholeSwing() const;

	/**
	 * Seconds the slow is held past the end of a swing's time, so a held basic attack never reads the whole speed
	 * between two swings. The next swing is asked for on the first frame after the last one's time has passed, which is
	 * up to a frame after the swing's timer has fired; without this the speed would be whole for that frame. The
	 * coordinating session's ruling of 2026-12-06: a named grace of 0.05 s, about three frames at 60 a second.
	 */
	static constexpr float SkillUseSlowGraceSeconds = 0.05f;

	/** Whether this use is slowing its user now. Public so a test can ask. */
	bool IsSlowingItsUser() const
	{
		return bThisUseSlows;
	}

	/**
	 * Record that the act this use performs is over: its last shot has left, or its rack, spin, channel or hold has
	 * ended. The slow ends once the swing's time is over too.
	 *
	 * CALLED BY `EndAbility` FOR EVERY USE, and earlier by two shapes whose skill runs on after the act: a projectile
	 * skill once its shots have left, because the skill stays active while they fly, and a strike that plants its weapon.
	 */
	void NoteTheActIsOver();

	/** Begin this use's slow. Called from `CommitAndBegin` after the swing's clip is chosen, for a press that slows. */
	void BeginTheUseSlow();

	/** The swing's time has passed. Called by `SlowSwingTimer`. */
	void SwingTimeOfTheSlowIsUp();

	/** End the slow once both the swing's time and the act are over. */
	void ReleaseTheUseSlowIfDone();

	/** End this use's slow now, whatever is left of it: a use cancelled while its act was going on. */
	void EndTheUseSlow();

	/** Set from the press of a use that slows until its slow ends. */
	bool bThisUseSlows = false;

	/** Set while the swing's time (`SecondsOfTheWholeSwing`) has not yet passed. */
	bool bSlowSwingTimeLeft = false;

	/** Set while the act is going on (`NoteTheActIsOver`). */
	bool bSlowActGoing = false;

	/** The ability system's epoch when this use's slow was counted (`UCataclysmAbilitySystemComponent::NoteSlowedUseBegan`).
	 */
	int32 SlowEpoch = 0;

	/**
	 * Ends the swing's time. BOUND TO THE ABILITY SYSTEM AND NOT TO THIS SKILL, because the engine's `EndAbility` clears
	 * every timer bound to the skill, and a strike ends at its blow while its swing goes on.
	 */
	FTimerHandle SlowSwingTimer;

	/**
	 * Whether a hit landing on this skill's user would cut it short right now.
	 * Ruled 2026-10-08, for `hit_taken_cancels_skills`: "Taking a hit interrupts
	 * any skill currently being used".
	 *
	 * ASKED OF EVERY RUNNING SKILL BY ONE CALLER,
	 * `UCataclysmAbilitySystemComponent::NoteHitTaken`, before it asks whether a
	 * row of the character's reaches this skill's tags. It says nothing about
	 * rows; a character with no such row is never interrupted whatever this
	 * answers.
	 *
	 * HERE: WHILE THE SKILL IS RUNNING. A strike or a curse waiting for its swing
	 * to connect, a spin between swings, a rack between throws, a walk under way,
	 * a rift still spawning, a swing held back. Three classes answer otherwise,
	 * each at its own override: a self buff in its duration and an aura that is
	 * on are never interrupted, a strike whose weapon stands in the ground is not,
	 * and a projectile skill whose one shot is already in the air has nothing
	 * left to lose.
	 */
	virtual bool CanBeInterruptedByAHit() const { return IsActive(); }

	/**
	 * Whether a use of this skill delivers damage itself, through its own hits
	 * or ground, and so spends next-use charges. Issue #1833, phase 2.
	 *
	 * A CHECK ON WHAT THE USE DOES, NOT A LIST OF NAMES, ruled 2026-09-24. Here:
	 * a figure of damage or of ground above nought. Summons and deployables
	 * count ground alone, because their damage figure is their creature's; an
	 * aura never spends, because its damage is a pulse repeated for as long as
	 * it runs.
	 */
	virtual bool DeliversDamageItself() const;

	/**
	 * Spend the charges this use takes from the character, record what they
	 * were worth in `LastNextUseIncreasePercent`, and answer it. Nought, and
	 * nothing spent, for a use that does not deliver damage itself. Issue #1833,
	 * phase 2. `CommitAndBegin` calls it once per paid use.
	 */
	float SpendHeldNextUseCharges(UCataclysmAbilitySystemComponent* AbilitySystem);

	/**
	 * The targets that evaded the last set of blows this skill sent.
	 *
	 * READ THROUGH `BlowLandedOn`, which is where the reasoning is. Kept as the
	 * ones that evaded rather than the ones that were struck, so that a target
	 * this skill never sent a blow at answers "landed" -- which is what keeps a
	 * Support skill dealing no damage able to curse and to shove.
	 *
	 * WEAK POINTERS, because a blow can kill what it struck and the caller reads
	 * this afterwards. A dead target compares equal to nothing and is simply not
	 * found, which is the right answer: it is not still evading.
	 */
	UPROPERTY()
	TArray<TWeakObjectPtr<const AActor>> EvadedLastBlow;

	/**
	 * Whether this skill put the fire on `Target` out for the blow it is about to land on it, and forget that fire, so one
	 * fire answers for one blow. `ConsumeBurnFrom` records each fire it takes and forgets those of the blows before. FOR
	 * ASHEN EDGE'S SKILL ENCHANTMENT (DEM-SW-P-1, 2026-12-21), "every third hit you land on a burning enemy": Quench,
	 * Flashpoint, Touch Off and Extinction take the fire off before their blow lands, and the enemy burned when the skill
	 * struck it, so that blow is a hit on a burning enemy as any other skill's would be.
	 */
	bool SpendAFireTakenFrom(const AActor* Target) const;

	/** See `SpendAFireTakenFrom`. Weak. Mutable, because a blow carries its skill as a pointer to const. */
	mutable TArray<TWeakObjectPtr<const AActor>> FiresTakenForTheBlow;

	/**
	 * Whether a blow of this swing landed from behind: sent, not evaded, carrying damage (where `NoteBlowLanded` is
	 * told), its side asked before the blow. Emptied by `UCataclysmStrikeSkill::SwingOnce` as each swing begins. For
	 * Emberpierce's skill enchantment, DEM-DAG-H-2 (`UCataclysmStrikeSkill::RearHitMovesBehindNextMetresStat`).
	 */
	bool bRearBlowLandedThisSwing = false;

	/** Every enemy this swing sent a blow at, landed or not, emptied with the flag above. For DEM-DAG-H-2. */
	TArray<TWeakObjectPtr<const AActor>> StruckThisSwing;

	/** Which shape this class implements. Every subclass answers. */
	virtual ECataclysmSkillShape Shape() const PURE_VIRTUAL(UCataclysmSkillTemplate::Shape, return ECataclysmSkillShape::None;);

	/**
	 * Percent of weapon damage one use deals.
	 *
	 * THE SKILL'S OWN FIGURE, AND ITS SLOT'S ONLY WHEN IT STATES NONE. It
	 * was called GetSlotDamagePercent until 2026-08-22 and answered the
	 * slot's alone, which was true while a skill could only sit in the slot
	 * it was designed for. A slot is now a key and any skill may go in any
	 * slot, so the name would have become a lie. Issue #836.
	 *
	 * AND NOUGHT FOR AN AURA THAT STATES NONE, never its slot's figure. Ruled 2026-11-24, issue #2875: an aura deals
	 * damage only if its description says so.
	 */
	UFUNCTION(BlueprintPure, Category = "Cataclysm|Skill")
	float GetDamagePercent() const;

	/**
	 * This skill's damage type, as its `Element.*` tag, or an invalid tag.
	 *
	 * Every row of the Weapon Skills sheet carries exactly one, because the
	 * sheet is a matrix of weapon type against damage type and the damage type
	 * is one of its two axes. A self buff's increase and an aura's ally bonus
	 * were scoped to it until 2026-10-25, when the owner's "Make them generic"
	 * made both raise all damage (Q-P2, Q-B1).
	 */
	UFUNCTION(BlueprintPure, Category = "Cataclysm|Skill")
	FGameplayTag ElementTag() const;

	/** The name this skill's own effects and movements stand under: its row, or a basic attack's `LooksName`. */
	FName LooksAs() const { return SkillRow.IsNone() ? LooksName : SkillRow; }

	/** Whether this skill draws effects of its own in place of the burst and the swing every skill draws. */
	bool DrawsItsOwnEffects() const;

	/**
	 * Draws this skill's own effects of one moment, from `At` toward `Toward`, on `Body` when one is given. Nothing for
	 * a skill with none. See `FCataclysmSkillVisuals`. `Seconds` is how long what it tells of lasts, for a moment that has a time.
	 */
	void DrawItsOwnEffects(ECataclysmVisualMoment Moment, const FVector& At, const FVector& Toward,
						   const AActor* Body = nullptr, bool bByItself = false, float Seconds = 0.0f) const;

	/**
	 * Makes a movement of this skill's own, fitted to `FitSeconds` or as fast as it was made for nought. Nothing for a skill
	 * with none, and for anybody but a player. See `FCataclysmSkillMovements`.
	 */
	void MakeItsOwnMovement(ECataclysmMovementPart Part, float FitSeconds = 0.0f) const;

	/**
	 * Whether the user's body is free for a movement that comes LATE in this use, after others may have begun: a rack's next throw, or the
	 * catch of what comes back. False while another skill is in use, whose movement it would cut short, and for a trap's or a gadget's cast.
	 */
	bool ItsBodyIsFree() const;

	/** Keeps the user's body in this skill's `ECataclysmMovementPart::Held` until the use ends. Nothing for a skill without one. */
	void HoldItsMovement();

	/**
	 * Shows this skill on what a shot of its landed on: the blow, and the wound on the side the shot came from. Asked by the shot
	 * (`ACataclysmProjectile::HitOne`), which may outlive the use, and so says itself whether a trap or a gadget threw it.
	 * AT MOST TWELVE IN ONE FRAME, as a blow's (`DrawOnTheStruck`). A shot's blast strikes the nearest first, so those are the ones.
	 * `Bounces`: how often the shot had glanced before this blow, which is drawn larger for it; none for one that cannot glance.
	 */
	void DrawWhatAShotStruck(AActor* Struck, const FVector& CameFrom, bool bFromADevice, int32 Bounces = INDEX_NONE) const;
	mutable double ShotsDrawnAtSeconds = -1.0;
	mutable int32 ShotsDrawnThen = 0;

	/** Shows that this skill's blow finished an enemy (`Eaten`), ONCE FOR EACH: a blow may finish it, and so may what the blow left it with. */
	void DrawAsEaten(AActor& Finished) const;
	mutable double EatenAtSeconds = -1.0;
	mutable TArray<TWeakObjectPtr<AActor>> EatenThen;

	/** Keeps which of these stand below the share of health the skill kills at (`KillsBelowPercent`), ASKED BEFORE THE BLOW FALLS. For how a death by it looks. */
	void NoteTheNearlyDead(TConstArrayView<AActor*> Struck);
	TArray<TWeakObjectPtr<AActor>> NearlyDeadBefore;

	/**
	 * Shows a strike that an enchantment adds to this skill, as far as it reaches: all round `At`, or along the line to `Toward`. The skill's
	 * own look for it, or the one any strike of its damage type has. Nothing for a skill without effects of its own.
	 */
	void DrawAnAddedStrike(const FVector& At, const FVector& Toward, float RadiusCm, bool bAlongALine) const;

	/**
	 * And whom that landed on, with this skill's own `Hit`, or with the mark any strike of its damage type leaves. Whoever deals it keeps the
	 * general burst off them, but only when `ShowsWhomItStrikes` says that one of the two is there.
	 */
	void DrawWhomAnAddedStrikeHit(TConstArrayView<AActor*> Struck, const FVector& At) const;

	/** What an enemy still had to suffer has just been paid at once: the skill's own look for it (Flaying Lash). False without one. */
	bool DrawWhatBurstOut(const AActor& Struck, const FVector& Stood) const;

	/**
	 * A row of this skill's has just pushed this enemy, which stood at `Stood`: its body follows once the user's is there (`SecondsUntilTheBodyIsThere`), dust
	 * behind it, and is off its feet for a skill that kicks (`FCataclysmSkillBodies::KicksOffTheirFeet`).
	 */
	void ShowWhomARowPushed(AActor& Pushed, const FVector& Stood) const;

	/** How long the user's drawn body still needs to where the character stands already, for a blink that is seen to swing there. */
	virtual float SecondsUntilTheBodyIsThere() const { return 0.0f; }

	/**
	 * SHOWS SOMETHING SO MANY SECONDS FROM NOW, ALSO WHEN THE USE IS OVER BY THEN. The end of a use clears every timer that is bound to the skill
	 * (`UGameplayAbility::EndAbility`), and a strike and a blink end in the call that struck: this one is bound to the user's body. Nothing is shown for a
	 * skill, or a body, that is gone.
	 */
	FTimerHandle ShowLater(float InSeconds, TFunction<void()>&& Shows) const;

	/** Where the blade breaks off that reaches whom an added strike strikes, told where the user stands (Whirlwind of Steel). */
	virtual FVector WhereItReachesOutFrom(const FVector& User) const { return User; }

	/**
	 * Whether whom a blow of this skill lands on shows that without the general burst: by the skill's own `Hit`, or by the mark of its damage
	 * type. A SKILL WITH OTHER LOOKS AND NEITHER OF THESE KEEPS THE GENERAL BURST (Held Fast's rings alone hid whom they struck, 2026-12-23).
	 */
	bool ShowsWhomItStrikes() const;

	/** Leaves the mark any strike of this skill's damage type has on an enemy. False, and nothing, for a skill with a `Hit` of its own. */
	bool DrawAMarkOn(const AActor& Struck) const;

	/** Shows that a creature of the user's has landed the blow this skill ordered, from it to the enemy struck (`StrikesByOrderOf`). */
	void DrawAnObeyedBlow(const AActor& Striker, const AActor& Struck) const;

	/** Shows a step that an enchantment adds to this skill, from `From` to where the user is now, and its blow on this enemy. */
	void DrawAnAddedStep(const FVector& From, const AActor& Struck) const;

	/**
	 * What this skill's blows may leave on an enemy, as the tags it then carries: its burn, its stated ailment, its named effects. The effect
	 * on a wound goes on for as long as one of them does.
	 */
	TArray<FGameplayTag> WhatItsBlowsLeave() const;

	/** This skill's own blow has just set `Enemy` alight, or made the fire on it last longer. For a skill that shows its own fire on whom it burns. */
	virtual void NoteSetAlight(AActor& Enemy) {}

	/** From how far an enemy has to be moved for a pull to be drawn, in cm: less is not seen. */
	static constexpr double SeenAsDraggedCm = 30.0;

	/** From how far a skill has to put its user for the way there to be drawn, in cm: less is a step the body makes anyway. */
	static constexpr double SeenAsAStepCm = 100.0;

	/** How far past where two enemies met the look of their meeting points, in cm: it only has to give a direction. */
	static constexpr double SeenPastTheMeetingCm = 100.0;

	/** `UCataclysmSkillEffects::ApplyPullFrom`, with the way it moved the enemy drawn (`ECataclysmVisualMoment::Dragged`). */
	bool PullAndShowIt(AActor* Puller, AActor* Pulled, const FVector& Centre, float DistanceCm, const FCataclysmPullRules& Rules) const;

	/** The same for what a use leaves behind, which is over by then: `LooksAs` and `Type` are that use's. Nothing for less than `SeenAsDraggedCm`. */
	static void DrawTheWayItWasDragged(const AActor& User, FName LooksAs, FName Type, const FVector& Stood, const AActor& Moved);

	/**
	 * Shows this skill's curse on an enemy that has just been given it, by the skill or by whoever passed it on, until it is gone: `Seconds`
	 * later at the latest, or after as long as the skill lays it for when none is given. ANOTHER SKILL'S CURSE OF THE SAME KIND KEEPS IT NO LONGER.
	 */
	void DrawItsCurseOn(AActor* Cursed, float Seconds = 0.0f) const;

	/** The seconds the longest of this skill's named effects lasts, nought for none. */
	float LongestAppliedEffectSeconds() const;

	/**
	 * The same for a copy that a death has just passed on to `Next`: what the design gives the effect, whatever this skill states. LONGER FOR
	 * ONE THAT CARRIED THIS SKILL'S CURSE ALREADY, which stands on: what is left of that, and never more than this skill lays.
	 */
	float SecondsOfACopyOn(const AActor* Next) const;

	/** Shows what this skill's blow leaves on an enemy: until its curse is over for a skill with a look for that, else for as long as it is carried. */
	void DrawItsWoundOn(AActor& Struck, const FVector& StruckFrom, bool bFromADevice = false) const;

	/** Where a blow of this use comes from, for what is drawn on the side it strikes: the trap or the gadget that casts it, a copy's place, or the user's. */
	FVector WhereItsBlowComesFrom() const;

	/**
	 * What this use's blow leaves on `Struck`, to be shown on it now or later: its wound (`DrawItsWoundOn`) and what pins it (`ShowWhatPins`). EVERYTHING IT
	 * NEEDS IS TAKEN AS IT IS MADE, so it can be shown when this skill is gone: what a trap casts is taken from its player as its cast ends. Empty without a user.
	 */
	TFunction<void(AActor&)> WhatItsBlowLeavesOn(const AActor& Struck, const FVector& StruckFrom, bool bFromADevice, bool bItsWound = true,
												 bool bWhatPins = true) const;

	/**
	 * The hand that threw is empty while `Flies` is in the air, for a skill whose shot is the weapon in that hand (`FCataclysmEmptyHand`, the owner,
	 * 2026-12-30). Nothing for a throw by a trap, a gadget or a copy, and nothing for a skill that throws another weapon than the hand's.
	 */
	void EmptyTheHandThatThrew(const AActor* Flies) const;

	/** The same for an ailment that a ROW laid by this use on enemies it does not strike (Blood Frenzy's skill enchantment): on those that carry it now, the
	 *  nearest twelve. */
	void DrawWhatARowLaid(TConstArrayView<AActor*> On, const FGameplayTag& Ailment) const;

	/** Shows this skill taking the fire of these enemies, the nearest first and no more than `Most` (`ECataclysmVisualMoment::FireTaken`). */
	void DrawTheFireTaken(TConstArrayView<AActor*> From, int32 Most) const;

	/** Shows this skill's fire leaping from `From` to this enemy (`ECataclysmVisualMoment::FireLeaps`). */
	void DrawFireLeaping(const FVector& From, const AActor& To) const;

	/** Shows a minion, a trap or a gadget of this skill's arriving, and what it wears while it stands. `bByItself`: nobody pressed for it. */
	void DrawWhatRose(AActor* Rose, bool bByItself = false) const;

	/** The damage type this skill's effects take their colour from. */
	FName TypeItsEffectsAreDrawnAs() const;

	/**
	 * Whether a blow is waiting for its swing to connect: `WhenTheSwingConnects`
	 * set its timer, and the timer has neither run nor been cleared.
	 *
	 * Public so a test can ask. A test world never runs its timers, but the
	 * timer manager still reports one that is set, including one that has not
	 * started counting. Issue #1535.
	 */
	UFUNCTION(BlueprintPure, Category = "Cataclysm|Skill")
	bool IsWaitingForTheSwingToConnect() const;

	/**
	 * THE ONE QUESTION EVERY HELD USE ANSWERS: whether its user holds it back, so that its blow is still to come. A swing drawn
	 * back, shards that gather, and a stay inside an enemy, over a point or under the floor, Barrow Leap's among them. What
	 * follows the use waits for its end (`UCataclysmAbilitySystemComponent::CastAfterTheUse`), and is dropped when the use is
	 * broken off. Ruled by the coordinating session 2026-12-23.
	 */
	bool HoldsItsBlowBack() const { return bHoldsItsBlowBack; }

	/** Turn the avatar's body to this use's aim, on the floor's plane. Nothing with no avatar. */
	void FaceTheAim();

	/**
	 * The stat a worn row lengthens a skill's wind-up with, in seconds. Ruled
	 * 2026-10-08, for "Point blank AOE skills have a 0.75-1.5 second cast delay
	 * before firing". Nought for a character with no such row.
	 *
	 * ASKED AT ONE PLACE, `SecondsUntilTheSwingConnects`, with the skill's own
	 * tags, so the row's Required Tags decide which skills it reaches.
	 *
	 * IT REACHES ONLY A SKILL THAT WAITS BEFORE A BLOW: a strike, a projectile
	 * skill and a curse, through `WhenTheSwingConnects`. A summon waits there
	 * too since 2026-12-23, for its body and not for such a row. A movement
	 * skill, a self buff, a deployable, an aura and a strike that is held never
	 * ask, so a row naming one of them delays nothing.
	 *
	 * THE COST AND THE COOLDOWN ARE PAID AT THE PRESS, before the delay, because
	 * `CommitAndBegin` has returned before the wait is asked for.
	 *
	 * NOTHING NEW STOPS THE CHARACTER WALKING. It is a longer wind-up and no more.
	 *
	 * THE SKILL IS RUNNING FOR THE WHOLE DELAY, so everything that asks whether
	 * a skill is running sees the longer time: a hit that cancels a skill in
	 * use, the channelling state of a skill tagged `Type.Channel`, and an
	 * immunity a skill's row states while it runs.
	 */
	static const TCHAR* BlowDelaySecondsStat;

	/**
	 * `cast_delay_does_not_hold`, a flag: above nought, a row stating `HoldsDuringDelay=1` no longer holds its caster
	 * through its `CastDelay`, so the caster walks and uses other skills while the cast waits. Worldbreaker's skill
	 * enchantment (WAR-HAM-U-3, ruled by the coordinating session 2026-12-14), "Your Worldbreaker no longer holds you, but
	 * its blast deals 60% less damage" (the 60% less is a second row, `attack_damage`). Asked with the skill's tags by
	 * `CastDelayHoldsItsCaster`. A death still loses the cast (`UCataclysmProjectileSkill::ChannelledCastOn`), and the
	 * skill stays out of `repeat_skill` and Wild Magic, which read the row's own `HoldsDuringDelay` (ruled the same day).
	 * No gameplay attribute; it is in `UCataclysmPlayerClassStats::StatsWithNoAttribute()`.
	 */
	static const TCHAR* CastDelayDoesNotHoldStat;

	/** Whether this skill's row holds its caster through its `CastDelay`, and no row of `CastDelayDoesNotHoldStat` frees it. */
	bool CastDelayHoldsItsCaster() const;

	/**
	 * `strike_knockback_toward_aim_degrees`: "Your Haymaker knocks the target toward your cursor instead of straight away
	 * from you, up to 90 degrees off" (WAR-FST-H-4, approved by the coordinating session 2026-12-14). Flat, in degrees,
	 * asked with the skill's tags. Above nought, a knockback goes from the target toward the aimed point, turned no more
	 * than that many degrees from straight away; an aim on the target itself knocks straight away (ruled). Through
	 * `UCataclysmSkillEffects::ApplyKnockbackFrom`, so a target that cannot be knocked back is still not moved (ruled),
	 * and the wall impact is struck as before. No gameplay attribute.
	 */
	static const TCHAR* KnockbackTowardAimDegreesStat;

	/** Which way a knockback from this skill sends `Target`, along the floor, unit length; zero for straight away. */
	FVector KnockbackTowardAimDirection(const AActor* Self, const AActor* Target) const;

	/**
	 * `knockback_throws_into_others_percent`: "Enemies Molten Crush knocks back are thrown into one another: each one
	 * they land on takes 50% of the hit and is knocked back as well" (Molten Crush's skill enchantment, DEM-HAM-H-1,
	 * accepted by the coordinating session 2026-12-18). Flat, a percent, asked with the skill's tags. Above nought, a
	 * knockback the skill's blow lays (`LayTheLandedBlowsHolds`) is followed along the path the target actually moved,
	 * from where it stood to where it stopped, so a shove a wall or a body cut short, or the five-second halving shortened,
	 * is the path used. Each other living enemy that path's body touches takes one hit of this percent of what the shoving
	 * blow sent (`ThrowIntoOthers`), and is then knocked back by the skill's own `Knockback` away from the body that
	 * landed on it, through `UCataclysmSkillEffects::ApplyKnockbackFrom`, so immunity, resistance and the halving apply;
	 * that move is followed the same way, so the chain goes on. ONCE PER TARGET PER USE: an enemy this use's blow struck,
	 * or the chain has struck, is neither struck nor moved by the chain again. Diablo 4's Kick, upgrade Collide, has the
	 * first link ("Kicked enemies deal 20% damage to enemies they collide with"); the chain is this game's own. No
	 * gameplay attribute.
	 */
	static const TCHAR* KnockbackThrowsIntoOthersPercentStat;

	/** What `KnockbackThrowsIntoOthersPercentStat` comes to for this skill: nought with no row, never below. */
	float ThrowsIntoOthersPercent() const;

	/**
	 * `consumed_into_one_enemy`, a flag: "Extinction puts every fire out into one enemy: the burning enemy with the most
	 * health takes the hit of every burn consumed, and the others take none" (Extinction's skill enchantment,
	 * DEM-SW-U-5, accepted by the coordinating session 2026-12-18). Asked with the skill's tags in `HitScaled`. Above
	 * nought, for a skill whose `ScalingSource` counts the use (Extinction's `Consumed`) and a use that consumed at least
	 * one burn: every burn in reach is put out as before, and then ONE enemy, the consumed one with the most current
	 * health (`ConsumedEnemyToHitAlone`), takes ONE hit of the use's scaled percent times the number consumed, which is
	 * the sum of the hits the consumed enemies would each have taken; nobody else is struck. One hit and not several, so
	 * it rolls one critical strike and keeps once per target per use. Its burn follows that hit, so only it is set alight
	 * again. Gathering an area's fire into one enemy is this game's own: Path of Exile's Flame Pillar consumes ignites on
	 * the enemies hit and gathers nothing. No gameplay attribute.
	 */
	static const TCHAR* ConsumedIntoOneEnemyStat;

	/** Whether this skill's user holds `ConsumedIntoOneEnemyStat` for it. */
	bool PutsConsumedIntoOneEnemy() const;

	/**
	 * Of `Consumed`, the living one with the most current health, ties to the one nearest where the use is cast from;
	 * null when none is living. For `ConsumedIntoOneEnemyStat`. Public for tests.
	 */
	AActor* ConsumedEnemyToHitAlone(const TArray<AActor*>& Consumed) const;

	/**
	 * `consume_spread_cone_metres`: "Touch Off's bursts are thrown away from you: each one fires a 6 meter cone pointing
	 * away from you instead of a 3 meter circle" (Touch Off's skill enchantment, DEM-SW-S-6, accepted by the coordinating
	 * session 2026-12-19, the pool sentence verbatim). Flat, in metres, asked with the skill's tags. Above nought, the
	 * area a consume burst reaches is a cone from the burst (`BurstIsACone`, `EnemiesTheConeReaches`), pointing away from
	 * where the use is cast (`CastOrigin`) along the floor, `ConsumeSpreadConeDegrees` wide and this many metres long
	 * times the area multiplier, IN PLACE OF the circle of the skill's own `ConsumeRadius`. `EnemiesTheBurstReaches`
	 * returns the cone when the row is held, so each burst's 150% hit and the fire it lays follow the cone, once per
	 * enemy per use unless the skill can shotgun (`EnemiesTheBurstsStrike`). Ashen Edge's 4 m fire is its own circle
	 * (`IgniteAroundConsumed`) and does not follow the cone. Judgements of the
	 * proposal: the 60 degrees of Warcry's built cone (WAR-HAM-P-2); the circle replaced rather than kept beside it. A
	 * cone thrown from a burst is this game's own: Path of Exile's Volatile Dead bursts in a circle. No gameplay
	 * attribute.
	 */
	static const TCHAR* ConsumeSpreadConeMetresStat;

	/** What `ConsumeSpreadConeMetresStat` comes to for this skill, in centimetres: nought with no row, never below. */
	float ConsumeSpreadConeCmWithRows() const;

	/** How wide the cone of `ConsumeSpreadConeMetresStat` is, in degrees, its whole width: Warcry's built cone's 60. */
	static constexpr float ConsumeSpreadConeDegrees = 60.0f;

	/**
	 * Whether a burst of this skill's consume is a cone: whether its user holds `ConsumeSpreadConeMetresStat` above
	 * nought with the skill's tags. `EnemiesTheBurstReaches`, the one answer to "who does a consume burst reach", asks
	 * this and returns `EnemiesTheConeReaches` when it is true, and its circle otherwise. Public for tests.
	 */
	bool BurstIsACone() const;

	/**
	 * For `ConsumeSpreadConeMetresStat`: every living enemy in a `ConsumeSpreadConeDegrees` cone from `BurstFrom`, an
	 * enemy whose fire this use put out, `BurstFrom` itself included. It points along the floor from
	 * `CastOrigin` to `BurstFrom`, along the user's facing when the two stand in one place, and is the row's metres
	 * long times the area multiplier. NO HELD SPREAD IS ADDED: Ashen Edge's 4 m is its own circle round a consumed
	 * enemy, never added to a burst (ruled 2026-12-19). Empty with no row. Called by `EnemiesTheBurstReaches`. Public
	 * for tests.
	 */
	TArray<AActor*> EnemiesTheConeReaches(const AActor* BurstFrom) const;

	/**
	 * `can_shotgun`, a flag: above nought, every instance of a group this skill makes may strike the same enemy. The
	 * owner, 2026-12-05: "There's a word for that in the arpg community. It's called "shotgunning" and it's incredibly
	 * powerful and sought after. I think we can default them to not shotgun, and then add some generic t1 enchantments
	 * that are things like, "all of your projectile attacks can now shotgun"". Asked with the skill's tags by
	 * `CanShotgun`, wherever a group's record is made (`FCataclysmStruckOnce`). No base, no attribute.
	 */
	static const TCHAR* CanShotgunStat;

	/**
	 * Whether this skill's groups may strike one enemy with each instance: `can_shotgun` above nought, asked with the
	 * skill's tags. False for a skill no character holds.
	 */
	bool CanShotgun() const;

	/** A new record for a group of this skill's, or null when the skill can shotgun. */
	TSharedPtr<FCataclysmStruckOnce> NewGroupRecord() const;

	/**
	 * The wait before a blow: the wind-up the animation gave, and the seconds a
	 * row adds to it. Ruled 2026-10-08.
	 *
	 * ADDED, never in place of the wind-up. A row figure below nought adds
	 * nothing, so the answer is never shorter than the wind-up.
	 *
	 * Static and public so a test can ask without a character that animates;
	 * `SecondsUntilTheSwingConnects` is its one caller in the game.
	 */
	static float SwingWaitWithDelay(float WindUpSeconds, float RowDelaySeconds);

	/**
	 * The stat saying this character's skills cost no health at all.
	 * Issue #1051. Zero for no.
	 *
	 * A FLAG AND NOT A REDUCTION, because
	 * `UCataclysmStatPipeline::LessMultiplierFloor` clamps a Less multiplier
	 * to -99 on purpose and ninety-nine per cent less is not none.
	 */
	static const TCHAR* HealthCostSuppressedStat;

	/**
	 * Whether this character's skills cost no health right now.
	 * Issue #1051.
	 *
	 * ASKED FOR RATHER THAN READ, because The Last Drop's row carries a
	 * health condition and a conditional bonus is never folded into a
	 * gameplay attribute. The answer therefore differs between two calls a
	 * moment apart, which is the whole point: the option applies while the
	 * character is below a fifth of its health and not otherwise.
	 *
	 * False for every character without that capstone option, and false for
	 * any ability system with no class resource attribute set, which is every
	 * enemy.
	 */
	static bool HealthCostIsSuppressed(
		const UAbilitySystemComponent* AbilitySystem);

	/**
	 * The stat saying this character has traded its mana pool for health.
	 * As `game/Data/PassiveEffects.csv` spells it. Issue #1067.
	 */
	static const TCHAR* ManaPoolBecomesHealthStat;

	/**
	 * Whether this character pays with health where others pay with mana.
	 *
	 * THE MASOCHIST'S Water to Blood, the first option of its first capstone:
	 * "You no longer have a mana pool. All maximum mana is converted into added
	 * maximum health, and every ability costs health instead of mana."
	 *
	 * IT LIVES BESIDE `HealthCostIsSuppressed` BECAUSE BOTH ANSWER "WHAT DOES A
	 * SKILL COST THIS CHARACTER", and a reader looking for one will look here
	 * for the other. They are not opposites: that one says a health cost is not
	 * taken, and this one says a MANA cost is taken out of health instead.
	 *
	 * READ IN TWO PLACES AND FOR TWO DIFFERENT REASONS.
	 * `UCataclysmPlayerClassStats::ApplyTo` reads it once, when the stat line is
	 * written, to move the resolved maximum mana onto maximum health and write
	 * the mana maximum down to zero. `UCataclysmGameplayAbility::CheckCost` and
	 * `ApplyCost` read it on every activation, to take the cost out of the right
	 * pool.
	 *
	 * False for every character without that option, and false for any ability
	 * system with no class resource attribute set, which is every enemy.
	 */
	static bool ManaPoolBecomesHealth(
		const UAbilitySystemComponent* AbilitySystem);

	/**
	 * Ends the skill, and drops a blow that was waiting for the swing.
	 *
	 * PUBLIC BECAUSE THE BASE IS. `UGameplayAbility::EndAbility` is public, and
	 * an override in a protected section narrows it, which stops every existing
	 * caller compiling.
	 *
	 * IT ONLY DROPS THE BLOW WHEN THE SKILL WAS CANCELLED. Issue #1133 requires
	 * that moving damage later must not let a cancelled skill still deal it, and
	 * this is where that holds. An ordinary end happens from inside the blow
	 * itself, after it has landed, so clearing the wait then would be clearing a
	 * timer that has already fired.
	 */
	virtual void EndAbility(const FGameplayAbilitySpecHandle Handle,
							const FGameplayAbilityActorInfo* ActorInfo,
							const FGameplayAbilityActivationInfo ActivationInfo,
							bool bReplicateEndAbility,
							bool bWasCancelled) override;

	/**
	 * Rebuilds `Params` from the stamp and the player's shape-parameter rows, before the use begins. Issue #3098.
	 *
	 * HERE AND NOT IN `ActivateAbility`, because the engine calls this on every path into a use, the subclasses'
	 * own `ActivateAbility` overrides included, and before any of them reads `Params`.
	 */
	virtual void PreActivate(const FGameplayAbilitySpecHandle Handle,
							 const FGameplayAbilityActorInfo* ActorInfo,
							 const FGameplayAbilityActivationInfo ActivationInfo,
							 FOnGameplayAbilityEnded::FDelegate* OnGameplayAbilityEndedDelegate,
							 const FGameplayEventData* TriggerEventData = nullptr) override;

	/**
	 * Refuses the skill when a condition its `Requires` names does not hold.
	 *
	 * HERE AND NOT IN `ActivateAbility`, so a refused skill costs nothing. The
	 * engine calls this before the cost and the cooldown are checked, and the
	 * skill bar calls it to decide whether a button is usable, so a Flashpoint
	 * with nothing alight nearby reads as unavailable rather than as spending
	 * mana on nothing.
	 *
	 * PUBLIC BECAUSE THE BASE IS, exactly as for `EndAbility` above.
	 */
	virtual bool CanActivateAbility(
		const FGameplayAbilitySpecHandle Handle,
		const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayTagContainer* SourceTags = nullptr,
		const FGameplayTagContainer* TargetTags = nullptr,
		FGameplayTagContainer* OptionalRelevantTags = nullptr) const override;

	/**
	 * One line naming every figure a press of this skill is judged on, for the log when a press is refused. Issue #2801:
	 * the project owner reported "subjugate constantly says I can't use it even when I have enough resources and it's
	 * off cd", and no check that refuses a press wrote anything at any level, so the play log could not say which one
	 * did. `UCataclysmAbilitySystemComponent::ProcessAbilityInput` logs it at `Log` when a fresh press is refused.
	 *
	 * EVERY CHECK `CanActivateAbility` AND `CheckCost` AND `CheckCooldown` MAKE, each as its figures rather than as a
	 * verdict, so one line answers whichever refused: the Fervour against its cost, with the spendable ceiling and what
	 * holds the rest back (`FervourFiguresFor`); the pool the cost is paid from against the cost; the charges held; the
	 * lock; whether it cannot act, is feared, or has a weapon planted.
	 */
	FString PressRefusalLine(const UAbilitySystemComponent* AbilitySystem) const;

	/**
	 * Says what this use has under way. EVERY SHAPE NAMES EVERY WAY ITS USE STAYS OPEN: a way nobody names here is taken for
	 * a use that will never end, and the next press after a second ends it (`NothingWillEndThisUse`).
	 */
	virtual void TellWhatRuns(FCataclysmWhatRuns& Runs) const;

	/**
	 * Whether this use has run for more than a second with nothing left that will end it, so that every press of its key
	 * would do nothing until the weapon is taken off. The owner, 2026-12-24: "sometimes my heavy attack will stop working
	 * until I unequip/requip my weapon". Asked by `UCataclysmAbilitySystemComponent::EndAUseNothingWillEnd`.
	 *
	 * BY WHAT RUNS AND NOT BY THE ROW'S SECONDS, because deaths and worn rows lengthen a use past them.
	 */
	bool NothingWillEndThisUse() const;

	/** The seconds since this use began. Nought when it does not run. */
	float SecondsOfThisUse() const;

	/** "Compel in Slot.Heavy has run 12.3 s and nothing is left that will end it (beside it: none; shots in the air: 0)". */
	FString PressUnansweredLine() const;

	/**
	 * "Fervour 40.0 of 50 (ceiling 40 of 100; reserved 60: 2 thralls 60, 0 Imp 0)": the class resource held against
	 * `Cost`, the most it can be filled to now (`UCataclysmClassResourceAttributeSet::MaximumClassResourceAsked`), the
	 * pool's maximum, and `ReservedFervourByKindText`. Issue #2801. Static and given the commander, so a test reads it
	 * without granting a skill.
	 */
	static FString FervourFiguresFor(const UAbilitySystemComponent* AbilitySystem, const AActor* Commander, float Cost);

	/**
	 * What everything `Commander` commands holds back of its class resource, by kind: "reserved 60: 2 thralls 60, 0 Imp
	 * 0". A thrall is anything commanded that is not a minion; a minion is counted under its type's name, and an Imp is
	 * always named, with its count even at nought. The total is `UCataclysmCommand::ReservedFervourOf`'s, and a part of
	 * it no single holder carries -- the chosen thrall's second share -- is named last. Issue #2801.
	 */
	static FString ReservedFervourByKindText(const AActor* Commander);

	/**
	 * Tell this character's running skills that it killed something.
	 *
	 * ONE SKILL LISTENS TODAY: the Axe's Butcher's Heat, "every enemy you kill
	 * while it lasts grants 1% more damage and adds another second to the heat".
	 * A buff whose `ScalingSource` is not `Kill` ignores it.
	 *
	 * AND A SECOND SINCE ISSUE #2885 SLICE DS3: the Sword's Danse Macabre, a
	 * flicker stating `ScalingSource=Kill`, "every enemy that dies during the
	 * dance gives you 5 Fervour and adds half a second to it"
	 * (`UCataclysmMovementSkill::NoteADeathWhileItRuns`). A move counting nothing
	 * is not told and not counted below.
	 *
	 * CALLED FROM `ACataclysmEnemyCharacter::HandleDeath`, beside the three
	 * things a kill already does there -- granting experience, clearing a health
	 * debt and building a Carnage stack. That file's comment already calls
	 * itself "the one place a kill is known about at all", and this is a fourth
	 * reader of the same event rather than a second source of it.
	 *
	 * IT CREDITS WHOEVER THAT FILE CREDITS, which is the first player
	 * controller's pawn. That is a simplification already in place for the other
	 * three and is not made worse here.
	 *
	 * @return how many running self buffs were told, whether or not each one
	 *         counts kills, and how many running flickers took the death in
	 *
	 * @param Victim  the enemy that died, handed to each running self buff for Butcher's Heat's cuts (DEM-AXE-P-6,
	 *                2026-12-18): a kill with that row drops a cut where it died. Null for a caller with no body in hand,
	 *                whose kill a buff with the row counts as it would without it.
	 */
	static int32 NoteKill(AActor* Killer, const AActor* Victim = nullptr);

	/**
	 * The Fervour this character counts as holding now (`UCataclysmAbilitySystemComponent::FervourCountedAsHeld`): the
	 * pool, and since 2026-12-21 what counts beside it, or nought for a character with no
	 * pool. Issue #2885, the Death draft's N7, slice DS3: what `ScalingSource=Fervour` counts, for a Strike's blow
	 * (`ScalingUnits`, the Greataxe's Grim Swath) and a self buff's bonus (`UCataclysmSelfBuffSkill::ScalingCount`, the
	 * Sword's Cold Blood). What is held, not the pool's maximum: a reservation lowers what may be held, and a Fervour
	 * cost paid before the blow has already left.
	 */
	static float FervourHeldBy(const AActor* Who);

	/**
	 * Have every running self buff that counts the Fervour held count it again. Run on the regeneration step, because
	 * what counts as held can move with no change to the pool a buff would hear of: Low Life's second count comes and goes
	 * with health, Chained Souls' share with what followers hold back. The owner's Masochist tree edit, 2026-12-21.
	 */
	static void RecountFervourHeld(const AActor* Who);

	/**
	 * Whether a self buff running on this character holds its Fervour from decaying: one stating `HoldsFervour=1`.
	 * Issue #2885, the Death draft's N8, slice DS3, the Sword's Cold Blood. Asked by `UCataclysmFervour::DecayStep`.
	 * ASKED OF THE RUNNING ABILITIES RATHER THAN HELD AS STATE, as `NoteKill` above asks them: a buff that lasts is an
	 * active ability for as long as it lasts, so nothing is left behind when it ends, is cancelled, or its owner dies.
	 */
	static bool ARunningBuffHoldsFervour(const AActor* Who);

	/**
	 * How much further a self buff this character is holding makes its blows
	 * reach, as a percentage.
	 *
	 * THE WHIP'S COIL OF EMBERS AND NOTHING ELSE TODAY: "wind burning coils about
	 * yourself for 10 seconds. Your attack range is increased by 30%." Its
	 * `RangeIncrease=30` was parsed and read by nothing at all until 2026-09-02.
	 *
	 * READ FROM THE RUNNING ABILITY, exactly as `HeldConsumeSpreadRadiusCm`
	 * above is, and for the same reason: a buff that lasts is an active ability
	 * while it lasts, so nothing has to be written onto the character and
	 * nothing has to be cleared when it ends.
	 *
	 * NOT AN ATTRIBUTE, WHICH IS THE OTHER PLACE IT COULD HAVE GONE. An
	 * attribute would let gear and passive nodes grant attack range too, and
	 * nothing in the game wants to today: no affix, no node and no enemy modifier
	 * mentions reach. Adding one now would be a stat with a single writer and
	 * three test files to keep in step with it.
	 *
	 * THE LARGEST RATHER THAN THE SUM, because the design gives every
	 * player-applied effect a single stack, so two copies of one buff are one
	 * buff.
	 *
	 * Zero for a character holding no such buff, which is the ordinary case.
	 */
	static float HeldRangeIncreasePercent(const AActor* Self);

	/**
	 * The flat melee reach a self buff this character is holding adds, in centimetres: the largest `MeleeReachCm` of its
	 * running self buffs, or nought. Issue #2885, the Death draft's N21, slice DS4: the Spear's Grim Reach, "your attacks
	 * reach 3 meters farther". The same walk as `HeldRangeIncreasePercent` above, for the same reasons, and THE LARGEST
	 * RATHER THAN THE SUM for its reason. Read by `MeleeReachBonusCm`, for a melee strike.
	 */
	static float HeldMeleeReachCm(const AActor* Self);

	/**
	 * Whether any skill this character is running makes it immune to an effect.
	 *
	 * SEVEN ROWS ACROSS FOUR WEAPONS STATE ONE and none had a parameter until
	 * 2026-09-02. Section VI of `docs/Cataclysm_GDD_v2.md` sanctions it outright:
	 * "outright immunity to displacement still exists, as a skill effect rather
	 * than as a rule", and it names five of the seven.
	 *
	 * ASKED OF THE RUNNING ABILITIES, which is the shape
	 * `HeldConsumeSpreadRadiusCm` and `HeldRangeIncreasePercent` already use: a
	 * skill that lasts IS an active ability while it lasts, so its own numbers
	 * are the answer and nothing has to be cleared when it ends, is cancelled, or
	 * its owner dies.
	 *
	 * EVERY RUNNING SKILL AND NOT ONLY SELF BUFFS, unlike those two. Unbroken is
	 * a self buff and Inexorable is a Movement skill that runs for three seconds,
	 * so narrowing this to one shape would have covered one of the two rows it
	 * was written for.
	 *
	 * `CrowdControl` IN A ROW ANSWERS TRUE FOR EVERY EFFECT, because that is
	 * what "immune to all crowd control" says and listing each of them to mean
	 * all is how a row loses one of them in a later edit.
	 *
	 * 100 OR MORE CROWD CONTROL RESISTANCE ANSWERS TRUE TOO, since the Ravager's tree edit of 2026-12-21, for every effect
	 * but `Stagger`, which resistance does not shorten, and `Slow`, which is no crowd control.
	 *
	 * WHO ASKS. A function that applies crowd control asks for its own effect and tells the character what its immunity
	 * refused (`UCataclysmSkillEffects::NoteCrowdControlReceived`); a silence and Madness ask since the Necromancer's tree
	 * edit of 2026-12-21. `UCataclysmMovementSkill::CanBeRelocatedByARow` and the steady pull of `ACataclysmGroundZone`
	 * ask for `Displacement` and tell nobody. `Slow` is asked by the code that works out a walking speed, since
	 * 2026-11-25: an actor immune to Slow ignores every movement reduction
	 * (`ACataclysmPlayerCharacter::RefreshMovementSpeed`, `ACataclysmEnemyCharacter::WalkSpeedMultiplierWithSlows`).
	 *
	 * @param Who     the character that might be immune
	 * @param Effect  one of `Stun`, `Knockdown`, `Stagger`, `Displacement`, `Pin`, `Fear`, `Taunt`, `Silence`, `Madness` or
	 *                `Slow`
	 */
	UFUNCTION(BlueprintPure, Category = "Cataclysm|Skill")
	static bool IsImmuneTo(const AActor* Who, const FString& Effect);

	/**
	 * Tell this character's running skills that a blow landed ON it, and who
	 * threw it.
	 *
	 * THE MIRROR OF `NoteBlowLanded` BELOW, AND THE MISSING HALF OF THE PAIR.
	 * That one says "you hit something"; this says "something hit you". Until
	 * 2026-09-02 only the first existed, which is why the Greataxe's Burning
	 * Wrath had carried `Burn=1` since it was written and had never set anything
	 * alight: "while it lasts, any enemy that strikes you in melee is set alight"
	 * is a sentence about a blow TAKEN, and nothing recorded one. Issue #1157.
	 *
	 * CALLED FROM `UCataclysmVitalAttributeSet::PostGameplayEffectExecute`, which
	 * is where every incoming blow in the game is resolved, and from the same
	 * branch retaliation already answers from. That branch is reached only when
	 * something got through, so a swing that was evaded, or that armour and
	 * resistance stopped completely, tells nobody anything -- which is the same
	 * rule `NoteBlowLanded` follows for the attacking side.
	 *
	 * IT IS TOLD ABOUT DAMAGE OVER TIME TICKS AS WELL, and the buff decides. A
	 * burn ticking on the holder is a blow taken by any honest reading, and
	 * Burning Wrath refuses it further down because "strikes you in MELEE" does
	 * not describe a fire already burning. A future row that wanted to count
	 * every tick would be able to.
	 *
	 * THREE KINDS OF RUNNING SKILL ARE TOLD, NOT ONE.
	 *
	 *   A SELF BUFF, which is what this was written for. The Greataxe's Burning
	 *   Wrath sets alight whatever struck its holder in melee.
	 *   A STRIKE WITH ITS SWING DRAWN BACK. The Greatsword's The Whole Weight:
	 *   "every hit you take during the wind-up adds 8% more damage to what
	 *   follows". Issue #1141.
	 *   AN AURA THAT IS RUNNING. The Fist's Living Pyre: "every hit you take
	 *   raises the pyre's fire damage by 8% with no cap, and returns health
	 *   equal to 25% of the damage that hit dealt". Issue #1162.
	 *
	 * The last two count every blow, including a tick, because their rows state
	 * no qualification. Burning Wrath refuses the ones its own row excludes,
	 * which is why the arguments travel this far rather than being judged here.
	 *
	 * HOW MUCH THE BLOW DEALT TRAVELS TOO, AND ONLY ONE ROW READS IT SO FAR.
	 * Living Pyre's "25% of the damage that hit dealt" cannot be answered from
	 * anything else the defender can see afterwards: the health has already
	 * moved by the time a skill could look. It is what reached HEALTH, after
	 * evasion, armour, resistance and the energy shield, which is the same
	 * figure the design defines leech against -- "the damage the target really
	 * took, not the damage that was sent".
	 *
	 * @param Defender  who was hit. Its running skills are the ones told
	 * @param Striker   what hit it, or null when the blow has no causer -- a
	 *                  patch of burning ground whose caster has left the level
	 * @param bWasMelee whether the blow carried the melee tag
	 * @param bWasDamageOverTime  whether it was a tick rather than a blow
	 * @param DealtToHealth  how much of it reached the defender's health
	 * @return how many running skills were told, whether or not each one does
	 *         anything with it
	 */
	static int32 NoteBlowTaken(AActor* Defender, AActor* Striker,
							   bool bWasMelee, bool bWasDamageOverTime,
							   float DealtToHealth);

	/**
	 * Whether this granted ability is a skill that is running now.
	 *
	 * THE RULE `NoteBlowTaken` USED, MOVED HERE so it is written once. Since 2026-12-04, for the condition "this skill is
	 * running" the skill enchantments need. A skill is running when its ability is active and it is one of:
	 *
	 *   A SELF BUFF. A buff that lasts is an active ability for as long as it lasts.
	 *   AN AURA. The same.
	 *   A STRIKE WITH ITS SWING DRAWN BACK (`IsHoldingASwing`): Backswing and The Whole Weight.
	 *   A STRIKE THAT REPEATS, while its repeats run, but ONLY WHEN `bARepeatingStrikeCounts`: an active Strike whose
	 *   row states both `Duration` and `Interval`, Annihilator and Pyroclasm among them.
	 *
	 * ANY OTHER ABILITY IS NOT RUNNING, active or not: a Strike that swings once is over in the frame it starts.
	 *
	 * THE REPEATING STRIKE IS A FLAG BECAUSE THE TWO CALLERS ASK DIFFERENT QUESTIONS. The coordinating session's
	 * judgement, 2026-12-04. `NoteBlowTaken` asks which skills should be told about a blow, and no row asks a spinning
	 * Strike to hear one, so it passes false and tells exactly the skills it told before. The condition asks whether a
	 * skill is running, and "during Annihilator" (WAR-GAX-U-6) means while it spins, so it passes true.
	 *
	 * @param Spec  one of a character's granted abilities
	 * @param bARepeatingStrikeCounts  whether a Strike that is repeating counts as running
	 */
	static bool IsRunning(const FGameplayAbilitySpec& Spec, bool bARepeatingStrikeCounts);

	/**
	 * Every skill of this character's that `IsRunning` says is running now, in the order its abilities were granted.
	 * Empty for an actor with no ability system.
	 */
	static TArray<UGameplayAbility*> RunningSkillsOf(const AActor* Who, bool bARepeatingStrikeCounts);

	/**
	 * Tell this character's running skills that one of its blows landed, and
	 * where.
	 *
	 * THREE SKILLS LISTEN. The Warhammer's Groundbreaker, "for 10 seconds every
	 * blow you land cracks the ground beneath what it hits, leaving a fissure
	 * that knocks down the next enemy to cross it"; the Dagger's Slipstream,
	 * "for 8 seconds every enemy you strike from behind returns your movement
	 * skill to you at once. Blows landed from the front do nothing for it."; and
	 * the Fist's Martyr's Ember, "each hit you land spends part of the store as
	 * bonus fire damage until it is empty". A buff that states none of `Terrain`,
	 * `Requires=RearHit` or `StoreSpentPerHit` ignores it.
	 *
	 * WHAT WAS HIT TRAVELS AS WELL AS WHERE IT WAS STANDING, and the two are not
	 * interchangeable. Groundbreaker cracks the floor at a position and does not
	 * care what stood there; Martyr's Ember adds damage to the thing itself, so
	 * it needs the actor. Issue #1162.
	 *
	 * CALLED FROM `HitTargets` AND FROM THE THREE ROUTES THAT DEAL A BLOW
	 * WITHOUT IT: `ACataclysmProjectile::HitOne`, the rack's no-speed fallback in
	 * `UCataclysmProjectileSkill::ThrowOne`, and `UCataclysmBuriedWeapon` tearing
	 * free. So a fissure opens under a strike, a projectile, an aura pulse or a
	 * leap alike -- which is what "every blow you land" says. Issue #1938: until
	 * 2026-09-24 only `HitTargets` called it, and a projectile told nothing.
	 *
	 * ONLY FOR A BLOW THAT ACTUALLY DEALT DAMAGE. "Every blow you land" is not
	 * every swing: one that was evaded, or that armour and resistance stopped
	 * completely, did not land. That is the same test the mana-on-hit rider makes
	 * and the opposite of the knockback rider, which pushes whether or not it
	 * hurt.
	 *
	 * @param Target what was hit, which is what a store adds its bonus to
	 * @param Where  the position of what was hit, which is where the ground
	 *               cracks. "Beneath what it hits", not beneath the attacker
	 * @param bFromBehind  whether the attacker was inside the cone behind what
	 *               it struck. Decided by the caller rather than here, because
	 *               `RearHits=1` lets a row declare it outright and only the
	 *               skill knows whether its own row says so
	 * @param BlowStates  the ailment the blow's row states, for a blow whose skill may be gone (a buried weapon's leap, a
	 *               slow shot): a buff laying the same one with every blow is in that one's sum and lays none apart
	 * @return how many running self buffs were told, whether or not each one
	 *         does anything with it
	 */
	static int32 NoteBlowLanded(AActor* Attacker, AActor* Target,
								const FVector& Where, bool bFromBehind = false, bool bCritical = false,
								const UGameplayAbility* BySkill = nullptr, int32 ByUse = 0,
								const FString& BlowStates = FString());

	/**
	 * The targets of the blow `HitTargets` is dealing now, for the length of that call, else null: what one blow of a
	 * use strikes together, which Martyr's Ember's echo counts struck before the first of them spends
	 * (`UCataclysmSelfBuffSkill::StoreSpendStrikesNearestOtherMetresStat`, DEM-FST-P-3, 2026-12-19).
	 */
	const TArray<AActor*>* TargetsBeingStruck = nullptr;

	/**
	 * Tell this character's running buffs that one of its blows was a critical strike, once that blow is wholly
	 * resolved. Issue #2885, the Death Crossbow draft's C2, slice DS5: the Crossbow's Carrion Crows, "each time you land
	 * a critical strike, a crow dives at the enemy you struck". A buff stating no `StrikesOnCritical` is not told.
	 *
	 * CALLED FROM `UCataclysmSkillEffects::ApplyHit`, after `ApplyDirectDamage` returns, for a blow the striker landed
	 * that critically struck -- the one place every skill blow, basic attack, flying shot's contact and path hit of a
	 * player is dealt -- so the struck creature's health is written and its death marked by then. That function says
	 * which blows count.
	 *
	 * @param Struck   what the critical strike landed on, dead or alive
	 * @param BySkill  the skill whose blow it was, so a buff's own strike calls no other; null for one no skill dealt
	 * @return how many running buffs were told
	 */
	static int32 NoteCriticalStrikeLanded(AActor* Striker, AActor* Struck, const UGameplayAbility* BySkill);

	/**
	 * The reach a `Requires` condition is judged over, in centimetres.
	 *
	 * Shared by the gate and by the Movement template, so the enemy a skill was
	 * allowed to activate for is the same one it then travels to. PUBLIC since
	 * issue #1515, because Follow Through's repeat looks for its enemy within
	 * the killing skill's own reach (`UCataclysmFollowThrough::MakePendingRepeat`).
	 */
	float RequirementReachCm() const;

protected:
	/** Say that this use's player holds its blow back from now on. See `HoldsItsBlowBack`. */
	void HoldTheBlowBack() { bHoldsItsBlowBack = true; }

	/** Say that the held blow has been let go and has struck, for a use that may go on after it. `EndAbility` says it for the others. */
	void TheHeldBlowIsOut();

	/** See `HoldsItsBlowBack`. */
	bool bHoldsItsBlowBack = false;

	/**
	 * Spend the cost, start the cooldown, and say whether the skill may run.
	 *
	 * EVERY TEMPLATE CALLS THIS FIRST AND NOTHING CALLED IT BEFORE. Issue #155
	 * built CheckCost, ApplyCost, CheckCooldown and ApplyCooldown on
	 * UCataclysmGameplayAbility, and the engine only invokes the two Apply
	 * halves from CommitAbility -- which no ability in the project called. So a
	 * skill's mana was checked and never spent and its cooldown was checked and
	 * never started, and every ability could be used continuously. The only
	 * ability that existed was the placeholder that does nothing, so nothing
	 * showed it. Cataclysm.Skills.UsingASkillSpendsManaAndStartsItsCooldown now
	 * fails if this is removed.
	 */
	bool CommitAndBegin(const FGameplayAbilitySpecHandle Handle,
						const FGameplayAbilityActorInfo* ActorInfo,
						const FGameplayAbilityActivationInfo ActivationInfo);

	/**
	 * Run `Blow` at the moment the swing started by CommitAndBegin connects.
	 *
	 * WHY. Issue #1133. Damage, the swing arc and every other effect used to
	 * fire in the frame the ability activated, while the animation played for
	 * one to nearly two seconds beside it, so an enemy was hurt while the weapon
	 * was still going backwards.
	 *
	 * CALL IT STRAIGHT AFTER CommitAndBegin RETURNS TRUE. It reads the figure
	 * that `PlayAttackAnimation` just worked out and left on the character, and
	 * nothing else refreshes that figure.
	 *
	 * IT RUNS `Blow` IMMEDIATELY WHEN THERE IS NOTHING TO WAIT FOR, and that is
	 * the case that keeps the game working rather than an edge case. A character
	 * that played no animation reports zero. That covers every enemy, which
	 * animates from its own class; a checkout with no animation assets; and
	 * every automation test, whose world is never ticked and so could never
	 * reach a later moment at all. In all of those the behaviour is exactly what
	 * it was before issue #1133.
	 *
	 * WHATEVER ENDS THE ABILITY BELONGS INSIDE `Blow`, NOT AFTER THIS CALL.
	 * Calling EndAbility on the next line cancels the wait and the blow is never
	 * struck. `UCataclysmStrikeSkill::ActivateAbility` shows the shape.
	 *
	 * A CANCELLED SKILL STRIKES NOTHING. EndAbility with bWasCancelled clears
	 * the wait, which is what stops a skill that was interrupted from still
	 * dealing its damage a second later.
	 */
	void WhenTheSwingConnects(TFunction<void()> Blow);

	/** Whether this use turns a living player's body to its aim for its swing and its blow. Ruled 2026-12-22. */
	bool TurnsItsPlayerToTheBlow() const;

	/**
	 * How long until the swing connects, from the character that is swinging.
	 *
	 * Zero when the avatar is not a Cataclysm character, or played no animation.
	 * Separated from WhenTheSwingConnects so a test can ask without waiting.
	 *
	 * AND THE SECONDS A WORN ROW ADDS, since 2026-10-08: `BlowDelaySecondsStat`,
	 * asked with this skill's tags and added through `SwingWaitWithDelay`. So
	 * the answer is above nought for a wearer of such a row whatever animated.
	 */
	float SecondsUntilTheSwingConnects() const;

	/** The actor doing the hitting: the avatar, not the player state. */
	AActor* Avatar() const;

	/**
	 * Where this use is cast from: `FreeRepeatOrigin` while `bFreeRepeatHasOrigin` is set (ruled 2026-10-14), then the place
	 * of the body it starts from when it has one (`StartsFrom`), and the avatar's own location otherwise, or the world
	 * origin with no avatar.
	 */
	FVector CastOrigin() const;

	/** Whether that is another place than the avatar's own. */
	bool StartsElsewhere() const { return bFreeRepeatHasOrigin || StartsFrom.IsSet(); }

	/** The trap or gadget, or other minion, that casts this use, or null: then the user's own body shows nothing of it (2026-12-23). */
	const ACataclysmMinion* CastingDevice() const;

	/** Have this use start from `Body`, or from the avatar for null. See `StartsFrom`. */
	void StartFrom(AActor* Body);

	/**
	 * Choose the body this use starts from, once it is paid for and before anything asks `CastOrigin`: `NamedByARow` when a
	 * row of the skill's own names one, otherwise what Gathering Dark answers. Called by the strike and the projectile, the
	 * two shapes every Heavy row has. A held swing calls it when it is let go, because the player aims until then.
	 *
	 * NOTHING FOR A COPY, which was given its place or its caster. A REPEAT ON THE SAME INSTANCE STARTS WHERE THE USE BEFORE
	 * IT DID (`LastStart`), unless it has been `bAimedAnew`: a swing that has gone to an enemy of its own since the press
	 * (Searing Hook's skill enchantment) starts from whoever stands nearest to that enemy, a repeat's too.
	 */
	void ChooseWhereItStarts(AActor* NamedByARow = nullptr, bool bAimedAnew = false);

	/**
	 * W8, A TRAP THAT CASTS ITS OWN ROW (the War weapon skills, issue #2972, slice WS3). For a row stating
	 * `PlacesTrap=1`: place its trap where this use is cast from (`CastOrigin`: for a press the caster's feet, T3, or those
	 * of the minion it starts from) by `ACataclysmMinion::PlaceRowTrap`, or, while `TrapThrownCm` is above nought, at the
	 * aim clamped to that reach (`AimedPointWithin`) and moved up or down by the difference between the floor under that
	 * point and the floor under the cast origin (WAR-DAG-S-3, 2026-12-09); then end the ability, and answer true, so the
	 * shape's own body -- the swing or the throw -- does not run. Called by `UCataclysmStrikeSkill` and
	 * `UCataclysmProjectileSkill` right after `CommitAndBegin`, so the use has been paid for, its cooldown started and its
	 * `skill_use` raised, as the press of a converted slot is the skill use (T19). False, with nothing done, for every
	 * other row. The trap's own cast never reaches here: it holds the row with the flag off.
	 */
	bool PlaceItsTrapInstead();

	// PUBLIC SO A TEST CAN READ THE ROW A HELD SKILL GIVES ITS TRAP: `Cataclysm.SaveLoad.ATrapCastingItsSkillsRow...`
	// compares it with the row a load rebuilds from the table (`FCataclysmSaveApply::MinionInto`). Both only read.
public:
	/** The row this skill was stamped from, rebuilt from what `UCataclysmWeaponSkills::StampOnto` wrote: a W8 trap's. */
	FCataclysmWeaponSkill RowForItsTrap() const;

	/**
	 * THE ROW A TRAP THIS SKILL LEAVES CASTS (the War weapon skills, issue #2972, slice WS3: Grapple's trip mine at its
	 * departure point, Artillery Barrage's mine where each bolt lands). `RowForItsTrap` -- this skill's name, tags, slot
	 * and figures, so the mine is this skill's and is priced and scoped as it is -- made a Strike whose only numbers are
	 * the trap's: `TrapBlastRadius` all round (Angle 360, centred on the enemy that sets it off, as every W8 Strike trap's
	 * is), and W8's `TriggerRadius` and `ArmingSeconds` when the row states them. `PlacesTrap` is set so
	 * `ACataclysmMinion::PlaceRowTrap` takes it; the trap holds it with the flag taken off, as it holds every W8 row.
	 * SINCE SLICE WS4c also the trap's own `TrapLifeSeconds` and `TrapStrikesEach` (one target a strike when set), and
	 * `TrapAilment` at `TrapAilmentMagnitude` as the blast's `Ailment` and `AilmentMagnitude`.
	 */
	FCataclysmWeaponSkill RowForALeftTrap() const;

protected:
	/**
	 * Place the trap this skill leaves (`RowForALeftTrap`) at `Where`, for its avatar, through
	 * `ACataclysmMinion::PlaceRowTrap`, reserving no Fervour (W8's judgement, after the ruled "Mines from this ability
	 * reserve no Fervour", kept when the Saboteur rework of 2026-12-02 gave a trap skill's own trap a reserve). Null,
	 * with nothing placed, for a row that leaves no trap or no avatar.
	 */
	ACataclysmMinion* LeaveTrapAt(const FVector& Where);

	/**
	 * Where the player is pointing, or the avatar's location if unknown, turned about the user by this use's
	 * `ThisUseAimOffsetDegrees` (D3-4). Every direction a skill fires in is read from this.
	 */
	FVector AimPoint() const;

	/** Where the player is pointing, or the avatar's location if unknown, before any turn. */
	FVector AimPointAsAimed() const;

	/**
	 * The direction the skill is aimed in, on the ground plane.
	 *
	 * FALLS BACK TO THE CASTER'S FACING RATHER THAN TO NOTHING, and that matters
	 * for more than tidiness. Anything with no cursor -- an enemy, a summoned
	 * minion, an automation test -- aims at its own feet through AimPoint, and a
	 * projectile aimed at its own feet has a flight path of zero length and hits
	 * nobody. It fires forward instead.
	 */
	FVector AimDirection() const;

	/**
	 * A point RangeCm away in the aimed direction, or nearer if the aim is nearer.
	 *
	 * Where a projectile lands, where a blink arrives, where a rift is torn.
	 *
	 * AN AIM OF NO LENGTH is the whole range along the facing for a player's own use, and THE PLACE ITSELF for a use given a
	 * place to be cast from (`bFreeRepeatHasOrigin`), as a trap's cast round its enemy is. Ruled by the coordinating session
	 * 2026-12-23. Whoever needs a direction and not a place asks `AimDirection`, which is never zero.
	 */
	FVector AimedPointWithin(float RangeCm) const;

	/**
	 * Where something thrown up to `ReachCm` toward the aim lands: `AimedPointWithin(ReachCm)`, at the cast origin's
	 * height, then moved up or down by as much as the floor under it differs from the floor under the cast origin, so it
	 * stands as high above the ground it lands on as one left at the feet stands above the caster's. Left at the cast
	 * origin's height where either floor is not found: a point out over the void, and every test world with no geometry.
	 * NO WALL CHECK: a throw goes over what stands between. Shared by the thrown trap (WAR-DAG-S-3, ruled 2026-12-09)
	 * and the thrown self-buff ground (WAR-DAG-P-4, accepted 2026-12-10).
	 */
	FVector ThrownLandingWithin(float ReachCm) const;

	/**
	 * Where something laid `Cm` along `Way` from `From` goes: `LaidShortOfAWallCm` short of a wall that stands nearer than
	 * that, and as high above its floor as `From` is above its own. Gut Wire's place "directly in front of you"
	 * (`FCataclysmSkillShapeParams::TrapLaidAheadCm`) and Iron Fortress's places round its user (`RingRadiusCm`), 2026-12-23.
	 */
	FVector LaidFrom(const FVector& From, const FVector& Way, float Cm) const;

	/** How far short of a wall `LaidFrom` stops, in centimetres. */
	static constexpr float LaidShortOfAWallCm = 20.0f;

	/** `Landing` moved up or down by as much as the floor under it differs from the floor under `Origin`. */
	FVector OnTheFloorAsAt(const FVector& Origin, FVector Landing) const;

	/**
	 * Deal one hit to each target and set them alight if the skill says so.
	 *
	 * @param DamagePercent  negative takes the slot's figure
	 * @return how much damage was sent, summed, before mitigation
	 *
	 * WHETHER THIS IS AREA DAMAGE IS NOT AN ARGUMENT, and it was briefly. The
	 * skill's own tags already say -- `Type.AOE.PointBlank` and `Type.AOE.Aura`
	 * are on 37 designed skills -- and `SkillTags` is passed through to
	 * `UCataclysmSkillEffects::ApplyHit`, which reads them. Deciding it here from
	 * the shape instead treated every Strike as area damage, which would have
	 * made Cinderslash, one sword blow tagged `Type.Strike, Type.Melee`,
	 * impossible to evade. Issue #513.
	 */
	float HitTargets(const TArray<AActor*>& Targets, float DamagePercent = -1.0f);

	/**
	 * `HitTargets`'s blows, to every one of `Targets`. `HitTargets` calls it with the enemies a trap's ring has not yet
	 * struck, when this use is the cast of a trap of a ring set off together (`ACataclysmMinion::WentOffTogetherWith`,
	 * the shotgun stat ruled 2026-12-05); with those no other cast of its volley has struck, when it is a cast of a
	 * gadget's volley (`FCataclysmVolley`, 2026-12-21); and with every target otherwise.
	 */
	float HitEveryTarget(const TArray<AActor*>& Targets, float DamagePercent);

	/**
	 * True while this skill deals hits that come AFTER its cast rather than as
	 * part of it -- an aura's pulses and a rift's collapse. `HitTargets` does not
	 * let the caster's minions repeat those under Chorus, whose sentence is
	 * "each skill you cast". Set around the call with `TGuardValue`. Issue #1515.
	 */
	bool bHitsAfterTheCast = false;

	/**
	 * True while this skill's blows move nothing: no knockback, no row's pull toward a point, no Pull, Drag or Launch,
	 * and nothing thrown into others. The holds, a knockdown, a pin and a stun still apply. Set around the call with
	 * `TGuardValue` by Hive Mind's copies of an aura around the player's minions (the owner's Ritualist tree edit of
	 * 2026-12-20): pushes and pulls come once, from the player's own ring, as ruled that day.
	 */
	bool bDisplacesNothing = false;

	/**
	 * How many enemies the attack whose blows are being dealt struck together,
	 * or -1 while no attack is in progress. Issue #1515.
	 *
	 * ONE ATTACK IS ONE GROUP OF BLOWS DEALT TOGETHER BY ONE USE, ruled on
	 * 2026-09-16. `HitScaled` begins the attack for its whole group, so both
	 * halves of a Consume split share one count; `HitTargets` begins one for
	 * its own targets only when none is in progress. Every blow of the attack
	 * carries the count on `FCataclysmHitDelivery::EnemiesStruckTogether`.
	 *
	 * COUNTED BEFORE ANY BLOW RESOLVES, after the skill's own target cap, so an
	 * enemy that then evades still counts.
	 */
	int32 AttackEnemiesStruckTogether = -1;

	/**
	 * The increased damage, in percent, the attack in progress bought with
	 * Fervour, or zero. Issue #1515. See
	 * `UCataclysmFervour::BuyDamageForEnemiesStruckTogether`.
	 */
	float AttackIncreasedDamageBoughtPercent = 0.0f;

	/**
	 * Begin an attack on this group of targets unless one is already in
	 * progress: count the enemies it struck, and pay once for any damage Bought
	 * With Ruin buys. Issue #1515.
	 *
	 * @return whether THIS call began the attack, so that the caller that began
	 *         it is the one that ends it
	 */
	bool BeginAttackOn(const TArray<AActor*>& Targets);

	/** End the attack in progress. Issue #1515. */
	void EndAttack();

	/**
	 * Whether the last blow this skill sent at that target connected.
	 *
	 * WHY A CALLER NEEDS TO ASK. Issue #1156. Nothing an attack carries should
	 * arrive on a target that evaded it, and `HitTargets` returns one summed
	 * figure covering every target at once -- so a caller doing something per
	 * target afterwards, which is how `UCataclysmStrikeSkill::SwingOnce` lays
	 * its named curses, has no other way to tell which of them the swing
	 * actually touched.
	 *
	 * FILLED AND CLEARED BY `HitTargets`, so it always describes the most recent
	 * set of blows and never an older one.
	 *
	 * TRUE FOR A TARGET THAT WAS NEVER STRUCK AT ALL, which is deliberate and is
	 * what keeps a Support skill working. A skill whose damage is zero by design
	 * sends no blow, so nothing was evaded, so its curse and its shove still
	 * land. Only an actual evasion answers false -- and the Nth attack of a
	 * worn "every Nth attack" row, which lands no hit (issue #1833, phase 2).
	 *
	 * AND FALSE FOR ONE `HitTargets` LEFT OUT because another trap of its ring or another cast of its volley had struck it
	 * (2026-12-21): the blow was kept from it, so what the blow carries is too.
	 */
	bool BlowLandedOn(const AActor* Target) const;

	/**
	 * Returns this slot's mana on hit to the caster.
	 *
	 * CALLED BY HitTargets ONLY WHEN THE SKILL DEALT SOMETHING, which is what
	 * the design means by "each time it lands". Inert for every slot but the
	 * basic attack, because that is the only row in SkillSlots.csv with a
	 * mana-on-hit figure.
	 */
	void ApplyManaOnHit() const;

	/**
	 * Push one target away from the caster by this skill's `Knockback`, if it
	 * states one. Does nothing when it does not.
	 *
	 * CALLED FROM HitTargets, WHICH IS WHAT MAKES KNOCKBACK A RIDER. It used to
	 * be written inline in UCataclysmStrikeSkill::SwingOnce, so only a Strike
	 * could shove. Issue #626 moved it here, because displacement is not
	 * specific to one kind of skill: a strike, a leap, a charge and an enemy
	 * slam can all do it, and Shockwave Leap knocked back in its prose while its
	 * Movement shape had no way to say so.
	 *
	 * A REPEATING SHAPE SHOVES ON EVERY TICK. An Aura pulses through HitTargets
	 * once per Interval, so an Aura stating a Knockback would push on each pulse.
	 * No designed skill states one, and what bounds it is the design's own limit
	 * on repeated displacement -- each one inside 5 seconds moves half as far as
	 * the one before, decided on issue #302 and implemented on #628 inside
	 * `UCataclysmSkillEffects::ApplyKnockback`. That rule now covers a pull, a
	 * drag and a launch as well, because all four share one displacement body.
	 *
	 * @return whether something solid stopped the shove short of its distance
	 *         (`UCataclysmSkillEffects::ApplyKnockbackFrom`'s `bOutStoppedShort`),
	 *         which is what `WallImpactPercent` strikes on. False with no
	 *         knockback stated. Since 2026-11-28, issue #2972.
	 */
	bool ApplyKnockbackTo(AActor* Self, AActor* Target) const;

	/**
	 * The War Fist's Haymaker (issue #2972): "If the target hits a wall or obstacle they take an additional 100% weapon
	 * damage from the impact." One hit of `WallImpactPercent` per cent of weapon damage on `Target`, dealt by `ApplyHit`
	 * as `movement_path_damage_percent`'s hit is, so it carries none of what the row states -- no second shove, no stun,
	 * no ailment -- and names this skill. Called by `LayTheLandedBlowsHolds` when the blow's own knockback was stopped
	 * short. Nothing for a row stating no `WallImpactPercent`, or a target missing or already dead.
	 *
	 * @return the damage the impact sent, before the target's mitigation; nought when none was struck
	 */
	float StrikeTheWallImpact(AActor* Self, AActor* Target, const FVector* StoodAt = nullptr) const;

	/** An enemy this skill has just knocked away from `Stood`, for as long as it is seen to slide. Nothing for a skill without `Pushed`. */
	void DrawItsPush(const AActor& Pushed, const FVector& Stood) const;

	/**
	 * Hold one target still for this skill's `StunSeconds`, if it states one.
	 * Does nothing when it does not.
	 *
	 * A RIDER BESIDE THE KNOCKBACK ABOVE AND FOR THE SAME REASON. The four
	 * rows that state a stun duration are spread over two shapes -- the
	 * Shield's Shield Bash is a Strike, and the Warhammer's Shockwave Leap,
	 * the Sword's Lunge and the Whip's Whip Swing are all Movement -- so
	 * writing it into one template would mean writing it into two. Issue
	 * #1195: the parameter was parsed, stored and read by nothing, so no
	 * player skill in the game stunned anything.
	 *
	 * THE THREE ANTI-STUN-LOCK RULES ARE NOT HERE. A damage threshold, five
	 * seconds of immunity after a stun lands, and bosses immune outright all
	 * live in `UCataclysmSkillEffects::ApplyStun`, which is why
	 * `NamedEffectTags` refuses to grant `Status.Debuff.Stun` as a plain tag.
	 * This hands that function the duration and lets it decide.
	 *
	 * THE DAMAGE IS HANDED OVER EVEN THOUGH ALL FOUR ROWS SKIP THE
	 * THRESHOLD, because whether they skip it is asked of the row rather
	 * than assumed. See StatesStunAsItsEffect below.
	 */
	void ApplyStunTo(AActor* Self, AActor* Target, float DamageDealt, bool bCritical = false) const;

	/** Whether this use's stated stun reaches `Target`, whom its blow struck. Everyone, but for a move stating `StunRadius`. */
	virtual bool StunReaches(const AActor* Target) const { return true; }

public:  // THE STATED AILMENT AND THE WAR WEAPON SKILLS' MARKS, public so `Cataclysm.WarSkills.` can lay them (issue #2972).
	/**
	 * How many wall impacts this skill has struck, for tests. Counted by `StrikeTheWallImpact`. PUBLIC because
	 * `Cataclysm.WarSkills.HaymakerStrikesItsImpactOnlyWhenAWallStopsItsKnockback` reads it: declared protected, it
	 * stopped window ws2-w1's first build (C2248).
	 */
	mutable int32 WallImpactsStruck = 0;

	/**
	 * How many chained hits `ThrowIntoOthers` has struck, over the skill's life, for tests. Counted per enemy struck by
	 * the chain (`KnockbackThrowsIntoOthersPercentStat`).
	 */
	mutable int32 ThrownIntoOthersStruck = 0;

	/** What the last blow that threw a body sent, and the chained hit it gave each body it was thrown into. For tests. */
	mutable float LastThrowingBlowSent = 0.0f;
	mutable float LastThrownIntoOthersHit = 0.0f;

	/** How many single hits `ConsumedIntoOneEnemyStat` has dealt, over the skill's life, for tests. */
	int32 ConsumedIntoOneHits = 0;

	/** The enemy the last such hit was dealt to, for tests; null before the first. */
	TWeakObjectPtr<AActor> ConsumedIntoOneLastTarget;

	/**
	 * The chain of `KnockbackThrowsIntoOthersPercentStat` for one moved body: `Thrown` was moved from `ThrownFrom` to where
	 * it stands by this skill's blow, which sent `Sent` before the target's mitigation. Each other living enemy the path
	 * touched is struck and moved in turn, breadth first, at most `MostThrownIntoOthersPerUse` for one blow. Nothing with no row,
	 * no `Knockback`, or nothing sent. Called by `LayTheLandedBlowsHolds` after the blow's knockback.
	 */
	void ThrowIntoOthers(AActor* Self, AActor* Thrown, const FVector& ThrownFrom, float Sent) const;

	/**
	 * The other living enemies hostile to `Self` whose bodies `Mover`'s body touched on its way from `From` to where it
	 * stands: within the two bodies' radii and `ThrownTouchToleranceCm` of the path, and AHEAD of where it began (a body
	 * moving away does not land on one behind it). Nearest along the path first. Public for tests.
	 *
	 * @param OutStruckFrom  if given, filled in the same order with where `Mover`'s middle stood as it first touched each
	 *                       one, which is what that one is knocked back away from: the moment the two met, whether the
	 *                       sweep then stopped at it or carried on past.
	 */
	static TArray<AActor*> EnemiesAMoveLandedOn(const AActor* Self, const AActor* Mover, const FVector& From,
												TArray<FVector>* OutStruckFrom = nullptr);

	/** How far past touching a moved body still lands on another, for floating point and a body stopped by a sweep. */
	static constexpr float ThrownTouchToleranceCm = 10.0f;

	/**
	 * At most this many enemies one blow's chain strikes. The once-per-target rule already ends every chain; this
	 * is a guard against a fault in it, never a figure a fight should reach.
	 */
	static constexpr int32 MostThrownIntoOthersPerUse = 64;

	/** Whether the chain of this use has already struck `Enemy`, or this use's blow struck it. See `ThrowIntoOthers`. */
	bool WasThrownIntoThisUse(const AActor* Enemy) const;

	/**
	 * Note this use's blow's own targets as struck for the chain, before the first blow: an enemy the hammer is about to
	 * strike is not also struck by the chain of a body thrown into it. Nothing with no row. Called by `HitEveryTarget`.
	 */
	void NoteThrownIntoOthersTargets(const TArray<AActor*>& Targets) const;

private:
	/** The enemies struck in the chain's use `ThrownIntoUseNumber`, its blow's own targets included. */
	mutable TSet<TWeakObjectPtr<const AActor>> ThrownIntoThisUse;

	/** The use `ThrownIntoThisUse` belongs to; a blow of another use empties it first. */
	mutable int32 ThrownIntoUseNumber = -1;

	/** Empty `ThrownIntoThisUse` when this skill's use is not the one it was kept for. */
	void KeepThrownIntoOthersForThisUse() const;

public:

	/**
	 * Apply the ailment this skill's `Ailment=` names to one target, at the row's chance and strength with the character's
	 * own chance added, through `UCataclysmAilments::LayStated`. Issue #2580, [N1]. Nothing for a skill naming none. A
	 * rider on HitTargets beside the burn, the knockback and the stun, asked only for a blow that landed.
	 *
	 * A NON-CRITICAL BLOW OF A HOLDER OF "Non-critical hits cannot inflict ailments" APPLIES NOTHING, and its chance is
	 * drawn twice for a holder of "Chance rolls on your hits are made twice and the worse result kept": every caller is
	 * a blow of `Self`'s. The new-code drawbacks' slice 5, 2026-12-18 (D2-4, D2-5).
	 *
	 * @param bCritical  whether the blow was a critical strike
	 * @param InTheBlowOf  for a buff that lays its ailment with every blow, the skill that struck, whose tags the
	 *                   character's own chance is asked with; null for a skill's own blow
	 * @return whether the ailment was applied
	 */
	bool ApplyStatedAilmentTo(AActor* Self, AActor* Target, float DealtToHealth = -1.0f, bool bCritical = false,
							  const UCataclysmSkillTemplate* InTheBlowOf = nullptr) const;

	/**
	 * Which ailments are laid with a blow of `By`'s outside its own roll, for `FCataclysmHitDelivery::AilmentsItsSkillLays`:
	 * burn where the skill burns, the ailment its row states, and those of `By`'s running buffs that lay one with every blow.
	 */
	static int32 AilmentsABlowLays(const AActor* By, bool bBurns, const FString& Stated);

	/** The chance `By`'s running buffs that lay this ailment with every blow state for it, summed; nought with none. */
	static float EveryBlowChanceOf(const AActor* By, const FCataclysmAilmentKind& Kind);

	/**
	 * The War weapon skills' marks on a landed blow (slice WS1, issue #2972): the armour removed (W3), the damage taken
	 * increased (W4), each a placed stack on `Target` keyed by this skill, and the Staggered state (W5). Nothing for a
	 * row stating none, or a target missing or dead. Laid wherever the stated ailment is.
	 *
	 * AND SINCE SLICE WS4a, the stagger gated on `StaggerAbovePercent`, judged on `HealthShareBeforeBlow` (the target's
	 * health as a percent of its maximum before the blow; below nought asks it now), and last the execute,
	 * `KillsBelowPercent`, judged on what the blow left. Executioner's Arc.
	 */
	void ApplyStatedHitMarksTo(AActor* Self, AActor* Target, float HealthShareBeforeBlow = -1.0f) const;

	/**
	 * Whether a blow's roll of a row's `AilmentChance` lands: true at 100 or more, otherwise a draw below the chance, the
	 * draw pinned by `Cataclysm.SkillAilmentRoll` for tests. The one roll `ApplyStatedAilmentTo` makes, public so a fired
	 * projectile, which lands after its skill's use, rolls the same (issue #3098).
	 */
	static bool StatedAilmentChanceLands(float ChancePercent, const AActor* HitOf = nullptr);

	/**
	 * `Who`'s health over its maximum health, in percent from 0 to 100, or below nought when it cannot be read. The share a
	 * gated stagger (`StaggerAbovePercent`) is judged on, asked before a blow. Public for a fired projectile (issue #3098).
	 */
	static float HealthShareOf(const AActor* Who);
protected:

	/**
	 * The riders `HitTargets` lays on every LANDED blow beyond its damage, its burn and its stated ailment: the
	 * knockback, the stun, the forced movement and a knockdown the caster's rows carry, in that order. Moved out of
	 * `HitTargets` on 2026-11-17 (issue #2580) so a fired projectile's contact reaches the same code. The caller has
	 * already refused an evaded blow.
	 *
	 * A ROW'S PULL TOWARD THE AIM COMES FIRST, AND REPLACES THE SKILL'S OWN DISPLACEMENTS. When `PullTowardAimCm` is
	 * above nought the target is dragged toward `PullTowardAimPoint`, and the skill's own Knockback, Pull, Drag and
	 * Launch are skipped on that blow; its holds (Knockdown, Pin) and its stun still apply, after the pull. Ruled by the
	 * coordinating session 2026-12-04; `docs/DECISIONS.md` has the sentences.
	 *
	 * A PULL TOWARD THE USER (`MeleePullToWithinCm`, Overreach) is laid on a blow that nothing else moved, before the stun
	 * and the holds.
	 *
	 * @return whether the blow pinned the target
	 */
	bool LayTheLandedBlowsHolds(AActor* Self, AActor* Target, float Dealt, bool bCritical = false) const;

	/** Draw this use's damage percent between `DamageRollMin` and `DamageRollMax`. See `RolledDamagePercent`. */
	float DrawDamageRoll() const;

	/**
	 * Whether this skill names stunning as its effect, rather than merely
	 * stating a duration.
	 *
	 * THIS IS WHAT EXEMPTS A SKILL FROM THE DAMAGE THRESHOLD, and the design
	 * says so in those words. The Stun row of the Status Effects sheet: "A
	 * hit must take at least 10% of the target maximum health to stun,
	 * unless the skill states stunning as its effect." All four rows that
	 * state a `StunSeconds` also write `Effect=Stun`, so all four are
	 * exempt; asking the row rather than assuming it is what makes that
	 * sentence true of the game rather than true by coincidence.
	 */
	bool StatesStunAsItsEffect() const;

	/**
	 * Do to one target whatever this skill's `ForcedMovement` names, if it names
	 * anything. Does nothing when it does not.
	 *
	 * A RIDER BESIDE THE KNOCKBACK ABOVE AND FOR THE SAME REASON. Nine rows
	 * across three weapons state one of the five verbs, and they are spread over
	 * three different shapes: the Spear's Impale is a Strike, its Nail Down a
	 * Movement and its Skewer a Projectile. Anything written into one template
	 * would have to be written into the other two.
	 *
	 * MORE THAN ONE VERB MAY BE NAMED, comma separated, and the Whip's The
	 * Gathering is the row that needs it: `ForcedMovement=Pull, Knockdown` hauls
	 * its catch to the caster's feet and then puts it on the floor. They are
	 * applied in the order written here -- displacements first, then holds --
	 * so a target is moved before it is held rather than being pinned where it
	 * stood and then dragged out of its own pin.
	 *
	 * DRAG AND PULL ARE ONE DISPLACEMENT APPLIED AT DIFFERENT MOMENTS, which is
	 * worth stating because the sheet gives them two names. Both haul a target
	 * toward the caster, or toward the point the use landed at for a row stating
	 * `PullsToLandingPoint=1`; the difference is that a Movement shape has already
	 * moved the caster by the time this runs, so `Drag` on the Whip's Reel
	 * carries its catch along the whole run and dumps it at the destination,
	 * while `Pull` on The Gathering hauls to a caster that never moved.
	 *
	 * A KNOCKDOWN FROM A ROW THAT STATES ONE IS ALWAYS A DESIGNED KNOCKDOWN, so
	 * it skips the damage threshold. Every row here means to knock down; the
	 * threshold exists to stop small incidental hits interrupting, and there is
	 * nothing incidental about a parameter.
	 *
	 * @param DamageDealt  what this blow actually did, after mitigation, which
	 *                     only an undesigned knockdown would weigh
	 * @param bDisplacementsReplaced  true when a row's pull toward a point has
	 *                     already moved the target on this blow
	 *                     (`LayTheLandedBlowsHolds`): Pull, Drag and Launch
	 *                     are skipped, and Knockdown and Pin still apply
	 * @return whether the target was pinned, which is what `OnDeath=Release`
	 *         needs to know to bind a line together afterwards
	 */
	bool ApplyForcedMovementTo(AActor* Self, AActor* Target,
							   float DamageDealt, bool bDisplacementsReplaced = false) const;

	/**
	 * Set while a blow's `Pull` and `Drag` must move nothing, because a row moves the user instead: Soul Lash's skill
	 * enchantment (`UCataclysmStrikeSkill::StrikePullsYouToFarthestStat`, DTH-WHP-H-2, 2026-12-14); or because the
	 * swing drags them itself once it has struck them all, for a row stating `PullsToFarthest=1` (the Void Whip's Crack
	 * Together, 2026-12-21). Read by `ApplyForcedMovementTo`; the holds and a `Launch` are unaffected.
	 */
	bool bLeavesItsPullOut = false;

	/** How far the blow being laid throws its target in place of its pull (`ThrowsTheNearCm`): nought for every other. */
	mutable float ThrowsThisBlowCm = 0.0f;

	/** How far this blow knocks back: the skill's own `Knockback`, or what a row throws a near enemy, when that is further. */
	float KnockbackOfThisBlowCm() const { return FMath::Max(Params.KnockbackCm, ThrowsThisBlowCm); }

	/**
	 * WHERE A BLOW'S `Pull` AND `Drag` DRAW WHAT THEY MOVE when that is neither the user nor where the use landed: the
	 * point a blink began at, for a row stating `PullsToStart=1` (the Void Spear's Vanishing Point, 2026-12-21). Set only
	 * while the blows that pull there land, and unset otherwise. Asked before every other point by
	 * `ApplyForcedMovementTo`, and the enemy so pulled passes the user's own body, which can stand on its way.
	 */
	TOptional<FVector> PullsThisUseToward;

	/** The middle of the burst whose blow is being laid now, WHEN THAT BURST PULLS TO IT (`PullsToWhereItBurstsStat`), and unset
	 *  otherwise. Set by `LayWhatALandedShotCarries`, which changes nothing of the skill, and by `StrikeRoundAPoint`. Read by
	 *  `ApplyForcedMovementTo`. */
	mutable TOptional<FVector> ItsShotBurstsAt;

	/**
	 * Whether what this use's `Drag` takes along passes every other body on the way: a charge that runs on past the one enemy
	 * it carries (Nail Down, 2026-12-23), so an enemy standing further along the run does not stop the carried one. Set only
	 * while that blow lands. What it ends inside of, it is put beside.
	 */
	bool bCarriesPastOtherBodies = false;

	/** Where such a run puts down one it carries. Its user's own place for every skill that carries nobody (`UCataclysmMovementSkill`). */
	virtual FVector WhereTheRunLaysDown(const AActor& Carried) const { return CastOrigin(); }

	/**
	 * THE AREA THE BLOWS BEING DEALT STRIKE, set around the call that deals them by each place that strikes a circle or a
	 * sweep, and unset otherwise. `HitEveryTarget` puts it on every blow (`FCataclysmHitDelivery::StruckArea`), so a row can ask
	 * where in the area an enemy stands. The Singularity's tree, stage 2 (2026-12-21). A CIRCLE THAT CAN TAKE ONE
	 * ENEMY ONLY IS NO AREA (`AreaFor`), a judgement of the building session: such a blow is aimed at that enemy. A sweep
	 * from the player always is one, as the owner's page says of the basic attack.
	 */
	TOptional<FCataclysmStruckArea> StrikingArea;

	/** An area round one place, or none for a strike limited to one enemy. */
	static TOptional<FCataclysmStruckArea> AreaFor(const FVector& Centre, float RadiusCm, int32 MostTargets = 0)
	{
		return MostTargets == 1 ? TOptional<FCataclysmStruckArea>()
								: TOptional<FCataclysmStruckArea>(FCataclysmStruckArea(Centre, RadiusCm));
	}

	/**
	 * Whether this use has already put `Target` where it means it to be, so the blow's own `Pull` and `Drag` leave it
	 * there. Nobody, but for two: an enemy a leap carried (Soul Herd's skill enchantment, DTH-WHP-M-1, 2026-12-14,
	 * `UCataclysmMovementSkill::StaysWhereARowPutIt`), and everybody once a use has made its pull as its cast delay began
	 * (Fallen Moon, 2026-12-21, `UCataclysmProjectileSkill::StaysWhereARowPutIt`). Read by `ApplyForcedMovementTo`; the
	 * holds and a `Launch` are unaffected.
	 */
	virtual bool StaysWhereARowPutIt(const AActor* Target) const { return false; }

	/**
	 * Whether a row has this use lay no `Pin` on `Target`. Nobody but a strike that tears its weapon out of an enemy already
	 * pinned (Impale's skill enchantment, DEM-SPR-H-4, 2026-12-21, `UCataclysmStrikeSkill::LeavesThePinOff`). Read by
	 * `ApplyForcedMovementTo`; every other movement and hold is unaffected.
	 */
	virtual bool LeavesThePinOff(const AActor* Target) const { return false; }

	/**
	 * Whether a row has this use leave `Target` where it is instead of knocking it back. Nobody but a strike that finds an
	 * enemy on the floor (Molten Crush's skill enchantment, DEM-HAM-H-5, 2026-12-21,
	 * `UCataclysmStrikeSkill::LeavesTheKnockbackOff`). Read by `LayTheLandedBlowsHolds`, which then neither shoves it nor
	 * throws it into others; every other movement and hold is unaffected.
	 */
	virtual bool LeavesTheKnockbackOff(const AActor* Target) const { return false; }

	/**
	 * What a row multiplies this skill's blow on `Target` by, beside the two the skill's own row may state
	 * (`MoreDamageFromBehind`, `MoreAgainstHeavilyArmoured`): 1 for everybody but the enemies two strikes' rows speak of
	 * (`UCataclysmStrikeSkill::MoreDamageMultiplierAgainst`, 2026-12-21). Read by `HitEveryTarget` for each enemy it strikes.
	 */
	virtual float MoreDamageMultiplierAgainst(const AActor* Target) const { return 1.0f; }

	/**
	 * Told of each of this skill's own blows that landed, once for each enemy, after its damage and BEFORE THE BURN AND THE
	 * AILMENT IT CARRIES ARE LAID: the percent of weapon damage it was dealt at, what it dealt, whether it was a critical
	 * strike, and the figures it travelled with. Two strikes' rows act on it (`UCataclysmStrikeSkill::ActOnALandedBlow`,
	 * 2026-12-21) and nothing else does. Called by `HitEveryTarget`, never for an evaded blow.
	 */
	virtual void ActOnALandedBlow(AActor* Target, float PercentThisBlow, float Dealt, bool bCritical,
								  const FCataclysmHitDelivery& Delivery) {}

	/**
	 * Whether this skill pulls before it strikes, by its own sentence: the pulls that Inversion leaves pulls and after which
	 * Heaviest Body strikes where the strongest stands (the Singularity's tree, 2026-12-22).
	 */
	bool PullsBeforeItStrikes() const;

	/** What a pull this skill's blow makes is told about the attack it is part of. */
	FCataclysmPullRules PullRules() const;

	/**
	 * A DRAG THAT A ROW ADDS TO A SKILL, beside whatever the skill's own blow does (the Void's enchantments, 2026-12-23):
	 * every enemy within `WithinCm` of `Toward` is pulled `MostCm` toward it, or the whole way for nought. It is an ordinary
	 * pull: walls, bodies, crowd control resistance and the rule that halves a second pull within five seconds all hold for
	 * it. Whoever `LeavesOut` answers yes for is not moved.
	 *
	 * @param bBeforeTheStrike  the skill then strikes there, so Inversion leaves it a pull ("except when a skill pulls before
	 *                          it strikes", the Singularity's tree)
	 * @param bOutsideTheHalving  earlier drags do not shorten this one, and it does not shorten later ones: for a sentence that
	 *                          says where the enemy ends, which the halving would make false (Weight, ruled 2026-12-23)
	 * @param Moved  told of each it asked to move, and where that stood, so that whoever asks can show it
	 * @return whom it asked to move, nearest first
	 */
	static TArray<AActor*> DragTowardFor(AActor* Self, const FVector& Toward, float WithinCm, float MostCm, bool bBeforeTheStrike,
										 TFunctionRef<bool(const AActor*)> LeavesOut, bool bOutsideTheHalving,
										 TFunctionRef<void(const FVector& Stood, AActor& One)> Moved);

	/** `DragTowardFor` this skill's user, with the way each was moved drawn (`ECataclysmVisualMoment::Dragged`). */
	TArray<AActor*> DragToward(const FVector& Toward, float WithinCm, float MostCm, bool bBeforeTheStrike,
							   TFunctionRef<bool(const AActor*)> LeavesOut, bool bOutsideTheHalving = false) const;

	/**
	 * HEAVIEST BODY: "an area skill that pulls before it strikes then strikes there" (2026-12-22). Pulls everyone in `Caught`
	 * toward the strongest enemy near `Centre` before anything is struck, and answers where that enemy stands, which is
	 * where the caller then strikes. The blows of this use make no Pull of their own after it (`bPulledFirst`). Unset, with
	 * nothing moved, for a player without the choice, with no such enemy, and when it alone was caught.
	 */
	TOptional<FVector> PullToTheStrongestFirst(const FVector& Centre, const TArray<AActor*>& Caught);

	/** Whether this strike has made its pull already. Each strike that asks `PullToTheStrongestFirst` clears it first. */
	bool bPulledFirst = false;

public:
	/** What the rows its user wears give this skill on `Stat`, asked with the skill's own tags. Never below nought. */
	float FromWornRows(const TCHAR* Stat) const;

	/**
	 * The metres that the rows its user wears give this skill on `Stat`, in centimetres, as wide as they are now: an area grows
	 * with the character's area of effect, whether the skill has the area tag or not, and every other length stays as written.
	 * `FCataclysmRowAreas` says which is which, with the ruling.
	 */
	float AreaFromWornRowsCm(const TCHAR* Stat) const;

	/**
	 * How a blow lands that a use deals after it has ended, or beside its own: as an area's, with what the use spent, and with
	 * what it bought when `bWithWhatItBought`, struck from the place the use was made from. Ruled 2026-12-23.
	 */
	FCataclysmHitDelivery LaterBlowOfThisUse(bool bWithWhatItBought) const;

	/**
	 * `ground_draws_metres_per_second`: "Dent's ground slopes inward: enemies in it are drawn to its middle at 1 meter a
	 * second" (VOI-HAM-S-1, approved by the owner 2026-12-23). Added to what the skill's own row states (`GroundPullSpeed`),
	 * for the ground the skill itself leaves. No gameplay attribute.
	 */
	static const TCHAR* GroundDrawsMetresPerSecondStat;

	/**
	 * `strike_own_ground_widens_metres` and `strike_own_ground_widest_metres`: "Using Dent inside your own dent makes that dent
	 * 1 meter wider, up to 8 meters, and starts its 5 seconds again" (VOI-HAM-S-2, approved by the owner 2026-12-23). For
	 * the ground the skill itself leaves, where it merges into a patch an earlier use left (`LiveZoneToMergeInto`): as wide as
	 * that patch and the row's metres, up to the row's widest, and never narrower than merging makes it without the row, nor
	 * than it was. THE NEW BLOW STRIKES AS WIDE (`UCataclysmStrikeSkill::SwingReachCm`). No gameplay attribute.
	 */
	static const TCHAR* StrikeOwnGroundWidensMetresStat;
	static const TCHAR* StrikeOwnGroundWidestMetresStat;

	/** How wide ground of the skill's own laid from `Start` to `End`, `LaidCm` wide by itself, becomes with the two above: nought
	 *  with no row, and where it would merge into no patch. */
	float OwnGroundWidensToCm(const FVector& Start, const FVector& End, float LaidCm) const;

	/**
	 * `ground_follows_aim_metres_per_second`: "Gravity Well follows your aim at 3 meters a second" (VOI-STF-P-1, approved by the
	 * owner 2026-12-23), for the ground the skill itself leaves, as far from its user as the skill reaches
	 * (`ACataclysmGroundZone::FollowTheAimAt`). What it draws, it draws to where it then is. No gameplay attribute.
	 */
	static const TCHAR* GroundFollowsAimStat;

	/**
	 * `ground_closes_within_metres` and `ground_closes_percent`: "When Gravity Well ends, it closes: every enemy within 2
	 * meters of its center takes 150% weapon damage" (VOI-STF-P-2, approved by the owner 2026-12-23). Diablo III's Black Hole
	 * explodes at its end. A HIT OF THE SKILL'S, priced as it lands, with none of what its row states. See
	 * `ACataclysmGroundZone::AsItEnds` for when. No gameplay attribute.
	 */
	static const TCHAR* GroundClosesWithinMetresStat;
	static const TCHAR* GroundClosesPercentStat;

	/**
	 * `pin_flies_on_within_metres` and `pin_flies_on_times`: "When the enemy Anchor holds dies, the spear flies on to the nearest
	 * enemy within 8 meters and holds it for 2 seconds, up to 3 more times" (VOI-SPR-S-2, approved by the owner 2026-12-23). For a
	 * shot that pins: the next enemy is held as long as the row's own pin holds, and is neither struck nor drawn to. AN ENEMY THE
	 * THROW ITSELF KILLS SENDS IT ON TOO, though it never held that one (a judgement). One that cannot be held is passed over.
	 * It ends when the hold ends with the enemy alive. No gameplay attribute.
	 */
	static const TCHAR* PinFliesOnWithinMetresStat;
	static const TCHAR* PinFliesOnTimesStat;

	/** Send the spear on from `Held` for the two above, once that enemy dies. `Self` threw it. */
	void SendThePinOnFrom(AActor* Self, AActor* Held) const;

	/**
	 * `strike_throws_the_near_within_metres` and `strike_throws_the_near_metres`: "Used on an enemy within 2 meters of you, Beckon
	 * throws it 5 meters toward your aim instead. Each enemy it lands on takes 50% of the hit and is knocked back as well"
	 * (VOI-FST-H-1, approved by the owner 2026-12-23). In place of the blow's pull, on an enemy whose near edge is that near where
	 * the use is cast from. THE AIM AND THE THROW INTO OTHERS ARE ROWS OF THEIR OWN (`KnockbackTowardAimDegreesStat`,
	 * `KnockbackThrowsIntoOthersPercentStat`), and those it lands on are knocked back as far. No gameplay attribute.
	 */
	static const TCHAR* StrikeThrowsTheNearWithinMetresStat;
	static const TCHAR* StrikeThrowsTheNearMetresStat;

	/** How far this blow throws `Target` for the two above, in centimetres: nought with no row, and for one further away. */
	float ThrowsTheNearCm(const AActor* Target) const;

	/**
	 * `leaves_a_hole_seconds`, `hole_draws_within_metres` and `hole_draws_metres_per_second`: "Collapse leaves a hole at your
	 * feet for 4 seconds that draws every enemy within 8 meters toward it at 2 meters a second" (VOI-GS-U-1, approved by the
	 * owner 2026-12-23). A hole is ground that only draws (`ACataclysmGroundZone::SpawnPull`): it deals no damage and is none
	 * of its owner's persistent areas. All three above nought, or there is none. No gameplay attribute.
	 */
	static const TCHAR* LeavesAHoleSecondsStat;
	static const TCHAR* HoleDrawsWithinMetresStat;
	static const TCHAR* HoleDrawsMetresPerSecondStat;

	/**
	 * `kill_below_passes_health_within_metres`: "When Appetite kills an enemy, the health it still had is dealt as damage to the
	 * nearest other enemy within 4 meters" (VOI-FST-P-1, approved by the owner 2026-12-23). For a skill stating
	 * `KillsBelowPercent`, when that is what killed. Measured from the one killed. NOT A HIT, as the approved page says, so the
	 * damage never sets off the same kill again and nothing can go round in a circle. No gameplay attribute.
	 */
	static const TCHAR* KillBelowPassesHealthWithinMetresStat;

	/**
	 * `fear_draws_to_its_user`, 1 or absent: "Enemies struck by Dread Whisper come to you instead of running away: for 3 seconds
	 * they walk toward you and do not attack" (VOI-WND-S-1, approved by the owner 2026-12-23). For a skill stating `FearSeconds`:
	 * the same fear, walked the other way (`UCataclysmFear::ApplyFear`). To the user wherever they go, or to where a gadget's or
	 * a trap's copy was cast. No gameplay attribute.
	 */
	static const TCHAR* FearDrawsToItsUserStat;

	/** Make this running use last `Seconds` longer for a death in the user's aura, at most `MostSeconds` in all for each use
	 *  (`UCataclysmAuraSkill::LengthenRunningSupport`). */
	void LengthenedByADeath(float Seconds, float MostSeconds);

	/**
	 * WHERE A SKILL'S OWN PULL GOES INSTEAD, three stats that are 1 or absent, approved by the owner 2026-12-23. Each changes
	 * the place alone; who is pulled is the skill's. No gameplay attribute.
	 *
	 * `pulls_to_where_it_bursts`: "Dark Star drags enemies to its own center instead of toward you" (VOI-GS-S-1), for a shot
	 * that flies. THE WHOLE WAY: the 3 metres of its own row are "toward you", which this replaces.
	 */
	static const TCHAR* PullsToWhereItBurstsStat;

	/** `pulls_to_its_user`: "The arms of Snatch bring what they seize to your feet instead of to the point" (VOI-WHP-S-1), for a
	 *  row stating `PullsToLandingPoint=1`: to where the use is cast from, which for a gadget's copy is the gadget. */
	static const TCHAR* PullsToItsUserStat;

	/** Leave such a hole at `Where`. Null, with nothing left, for a user without the rows. */
	ACataclysmGroundZone* LeaveAHoleAt(const FVector& Where) const;

	/**
	 * Whether this skill's strikes are those of an area skill: it has the area tag, its blow deals damage, and what it strikes
	 * is a circle or a sweep. The Singularity's tree, stage 3 (2026-12-22): "Area skill: a skill with the area tag. 'Strikes'
	 * means that the skill hits. Gravity Well and auras do not hit." An aura's pulse and a buff's blows have no place they land,
	 * and neither has a beam (`UCataclysmProjectileSkill`) or a charge's path (`UCataclysmMovementSkill`).
	 */
	virtual bool StrikesAnArea() const;

	/**
	 * Whether the player aims where the strike lands, away from themselves: "an area skill you aim" (Satellite). A sweep in
	 * front of the player is aimed too, but its centre is the player.
	 */
	virtual bool AimsItsArea() const { return false; }

	/**
	 * Pull enemies to where this strike is about to land, for a holder of Collapsing Star or Black Star, and answer where it
	 * then lands (`UCataclysmAreaStrikes::Gather`). Called by every place that strikes an area, before it looks for whom it
	 * strikes. Nothing is moved and `Reach.Centre` answered for everybody else.
	 */
	FVector GatherBeforeTheStrike(const FCataclysmStrikeReach& Reach);

	/** Whether it would move anybody now. */
	bool GathersFirst() const { return StrikesAnArea() && (bCollapseIsDue || StrikesHalfAsWide()); }

	/** The same for a circle round `Centre` as wide as this skill's own. */
	FVector GatherBeforeTheStrike(const FVector& Centre);

	/** COLLAPSING STAR'S ONE PULL OF A USE that spent a full bar, until its first strike makes it. A shot in flight takes it along. */
	bool bCollapseIsDue = false;

	/** Whether this skill's strikes are half as wide: Black Star, for a skill that `StrikesAnArea`. */
	bool StrikesHalfAsWide() const;

protected:

	/** Whether this use will spend a full bar for Collapsing Star. Asked before the use pays anything. */
	bool WillCollapse() const;

	/** Spend the rest of the bar for it, once the use has been paid for and its multiplier is set. */
	void SpendTheFullBar();

	/** What Collapsing Star took from the bar beside this use's own cost, and what of it Berserking has still to count. */
	float CollapseSpentThisUse = 0.0f;
	float CollapseSpentForBerserking = 0.0f;

	/**
	 * Strike everybody within an area once more, with the skill's blow and the effects its row names: Binary's second strike
	 * and each of Satellite's. What the skill leaves or makes besides its blow it leaves at its first strike only.
	 */
	void StrikeRoundAPoint(const FCataclysmStruckArea& Area, float DamagePercent, int32 MostEnemies,
						   const TFunction<bool(AActor*)>& MayNotStrike);

	/** Set while Binary's second strike is made, which has no second of its own. */
	bool bStrikesTheSecondCentre = false;

	/**
	 * How many of the places on struck enemies Binary's other centre needs, at most half of them, and when: both strike in one frame, and
	 * the first may be drawn after the second. See `DrawOnTheStruck`.
	 */
	int32 PlacesKeptForAnotherCentre = 0;
	double PlacesKeptAtSeconds = -1.0;

	/** What the attack of the last area strike had bought with Fervour, which its second strike keeps. */
	float BoughtByTheLastStrike = 0.0f;

	/** Satellite: begin this use's later strikes, if it has none yet and its area is aimed. */
	void BeginToCircle(const FCataclysmStruckArea& Struck, float DamagePercent, int32 MostEnemies);
	void CircleOnce(FCataclysmUseFigures Figures, FVector FirstWay, float RadiusCm, float DamagePercent, int32 MostEnemies,
					int32 Which);

	/** The uses whose later strikes have begun, the last few, and whether one of those strikes is being made. */
	TArray<int32> UsesThatCircle;
	bool bCirclesYou = false;

	/**
	 * Whether this skill's `ForcedMovement` names one particular verb.
	 *
	 * The same shape as `RequiresCondition` above, over a different comma
	 * separated column. Kept separate rather than made generic over both,
	 * because the two are read at completely different moments -- one gates a
	 * cast and one rides a blow -- and a shared helper would be a parameter
	 * saying which column, which is longer than the four lines it saves.
	 *
	 * READ FROM `ParamsNow` since issue #3098, so a shot landing after its use ended lays what the player's rows give
	 * the skill at that moment.
	 */
	bool ForcedMovementNames(const TCHAR* Verb) const;

	/**
	 * Whether every condition this skill's `Requires` names holds right now.
	 *
	 * CHECKED BEFORE ANYTHING IS SPENT, from `CanActivateAbility`, so a skill
	 * whose condition fails costs no mana and starts no cooldown. Six Demonic
	 * skills name a condition and nothing read the column, so Flashpoint could
	 * be darted into empty air and Touch Off used with nothing alight.
	 *
	 * THE FOUR CONDITIONS, as `REQUIREMENTS` in `tools/generate_datatables.py`
	 * closes the list:
	 *
	 *   `Burning`     an enemy carrying the burn tag is within reach
	 *   `Target`      any enemy at all is within reach
	 *   `Stationary`  the caster is not moving
	 *   `RearHit`     see below -- not an activation condition
	 *
	 * `RearHit` IS NOT A GATE AND THIS ANSWERS TRUE FOR IT. The Dagger's
	 * Slipstream reads "every enemy you strike from behind returns your movement
	 * skill to you", which is a condition on what the buff reacts to while it
	 * runs, not on whether it may be cast. Treating it as a gate would make a
	 * support skill uncastable until the player was already behind something.
	 *
	 * REACH IS `RangeCm` WHEN THE SKILL STATES ONE AND `RadiusCm` OTHERWISE,
	 * because a skill that reaches out states a range and one that hits around
	 * itself states a radius. Asking about the wrong one would let Touch Off be
	 * used on an enemy fourteen metres away that its eight metre ring cannot
	 * touch.
	 *
	 * @param ActorInfo  whose conditions to judge, or null for this instance's
	 *                   own. `CanActivateAbility` is handed one and must use it:
	 *                   the engine calls that before an ability is active, when
	 *                   the instance's own cached information may not be set.
	 */
	bool RequirementsAreMet(
		const FGameplayAbilityActorInfo* ActorInfo = nullptr) const;

	/**
	 * Whether this skill's `Requires` names one particular condition.
	 *
	 * Separated so a shape can act on a condition as well as gate on it. The
	 * Movement template asks about `Burning` to decide WHERE it arrives, which
	 * is Flashpoint's "only something already alight can be reached".
	 */
	bool RequiresCondition(const TCHAR* Condition) const;

public:  // `FPinThatFliesOn` in `CataclysmSkillTemplate.cpp` asks it too.
	/**
	 * Whether this creature's health has run out.
	 *
	 * ASKED BESIDE `UCataclysmSkillEffects::IsDead` RATHER THAN INSTEAD OF
	 * IT. That one reads a tag written by a character's own death path, and
	 * whether that path has run by the time a blow returns depends on the
	 * character class. A creature at no health has been killed either way,
	 * and the Axe's Emberhaul asks whether its arrival killed.
	 *
	 * False for anything with no health attribute at all, which is every
	 * actor that is not a fighter.
	 */
	static bool AtNoHealth(const AActor* Actor);

protected:

	/** Make what is left of this running use last `Seconds` longer. Nothing for a shape that runs for no time of its own. */
	virtual void LengthenWhatIsLeft(float Seconds) {}

	/** What an aura's deaths have added to this activation (`LengthenedByADeath`), every pulse of it together. */
	float SecondsAddedByDeaths = 0.0f;

	/** Deal the health `Killed` still had to the nearest other enemy, for `KillBelowPassesHealthWithinMetresStat`. */
	void PassTheHealthLeftOn(AActor* Self, const AActor* Killed, const FVector& Where, float Health) const;

	/**
	 * Return a cooldown, if this skill's `RefundsCooldown` names one.
	 *
	 * TWO SKILLS ASK FOR IT and they ask for different cooldowns. The Axe's
	 * Emberhaul writes `Self`: "if the arrival kills them, the axe comes back
	 * ready to throw again". The Dagger's Slipstream writes `Movement`: "every
	 * enemy you strike from behind returns your movement skill to you at once".
	 * `REFUND_TARGETS` in `tools/generate_datatables.py` closes the list at
	 * those two.
	 *
	 * A COOLDOWN IS A DURATION EFFECT GRANTING THE SLOT'S TAG, which
	 * `UCataclysmGameplayAbility::ApplyCooldown` builds, so returning one is
	 * taking that effect off. It is per slot rather than per skill, so returning
	 * the Movement cooldown returns it for whatever skill is in that slot --
	 * which is what Slipstream's sentence describes.
	 *
	 * WHEN IT HAPPENS IS THE CALLER'S BUSINESS. This says what to return, not
	 * when: Emberhaul's condition is that its own arrival killed something, and
	 * only the Movement template knows that.
	 *
	 * @return whether a cooldown was actually taken off
	 */
	bool RefundCooldown();

	/**
	 * The status effects this skill's `Effect` cell names, as tags.
	 *
	 * A LIST RATHER THAN ONE NAME, because the Wand's Anathema writes
	 * `Effect=Shred, Madness` -- "laying every curse you know on it". Until
	 * 2026-09-01 the cell was read as a single name, so that row named an effect
	 * called "Shred, Madness" which no sheet has and which granted nothing.
	 *
	 * A NAME NO SHEET CARRIES IS SKIPPED rather than failing the skill, on the
	 * same reasoning `TagsFromCell` gives: `tools/generate_datatables.py` already
	 * refuses an unknown effect, so a name arriving here means the table was
	 * edited in the editor rather than generated.
	 */
	TArray<FGameplayTag> NamedEffectTags() const;

	/**
	 * How many seconds an applied effect lasts.
	 *
	 * `EffectDuration` WHEN THE SKILL STATES ONE, AND THE EFFECT'S OWN DESIGNED
	 * DURATION OTHERWISE. Not `Duration`, which is the skill's own length: the
	 * two were one key until the sheet split them on 2026-09-01, and every
	 * Debuff-shaped row in the game now states `EffectDuration` and no
	 * `Duration`. Reading the wrong one is why all three of them applied a curse
	 * for zero seconds, which `ApplyTagForDuration` refuses outright.
	 *
	 * THE FALLBACK IS THE SHEET AND NOT A NUMBER IN C++. Foul Wake states
	 * `Effect=Shred` and no duration at all, and the Status Effects sheet gives
	 * Shred six seconds, which is exactly what that row's own sentence says its
	 * ground does.
	 */
	float AppliedEffectSeconds(const FGameplayTag& EffectTag) const;

	/**
	 * Teach `Minion` the effects this skill's row names, for its blows to lay: each named effect beside the seconds it
	 * lasts, as `NamedEffectTags` and `AppliedEffectSeconds` give them, and each damage over time the row names, which
	 * `NamedEffectTags` leaves out, into `DamageOverTimeTagsItsBlowsLay`. Read now, once, as a minion's row and level
	 * factor are. ONE FUNCTION FOR BOTH MAKERS, a summon skill whose row states `MinionsLayEffect=1` and a Deployable skill
	 * whose row states an `Effect`, so the two cannot drift apart again: the Saboteur rework's slice (a), 2026-12-02,
	 * found the Bolt Turret's `Effect=Bleed` taught to nothing, because only the summon path taught a minion anything.
	 */
	void TeachTheRowsEffectsTo(ACataclysmMinion* Minion) const;

public:
	/** The seconds a machine placed by a row of these figures pins what it strikes: `ForcedMovement=Pin`'s, or nought. */
	static float PinSecondsStatedBy(const FCataclysmSkillShapeParams& Row);

protected:

	/**
	 * Apply every effect this skill names to one target.
	 *
	 * @param DurationScale  multiplies the duration. The Debuff template passes
	 *                       two for a target already alight, which is Whisper of
	 *                       Madness's "lasts twice as long in a mind that is
	 *                       already burning".
	 * @param BlowWasCritical  whether the blow these effects follow was a critical strike, for "Non-critical hits
	 *                       cannot inflict ailments" (D2-4), when the caller holds the blow's result. Unset, it is read
	 *                       from the record of this use's blow on `Target`
	 *                       (`UCataclysmAbilitySystemComponent::BlowOfUseWasCritical`), and a record that does not
	 *                       match counts as not critical.
	 * @return how many effects were applied
	 */
	int32 ApplyNamedEffectsTo(AActor* Target, float DurationScale = 1.0f,
							  const TOptional<bool>& BlowWasCritical = TOptional<bool>()) const;

	/**
	 * Explode every minion of the caster's that `IsInside` accepts, when the row states `Detonates=1` or the caster
	 * holds Lit Fuse (`DetonatesOwnMinions`); answers how many, and records it in `MinionsDetonated`. Issue #2885, the
	 * Death draft's N3: Gravebell, Barrow Leap, Open Grave, Marrow Lance and Grave Return.
	 *
	 * CALLED BY EVERY LANDING THAT HAS AN AREA, since the finishing of the Death Cataclysm (2026-11-26): a strike's cone,
	 * a shot's line or landing circle, a movement skill's path or ends. The key is asked here, around the minions, and
	 * not at those call sites, so a landing reaches this whatever its row says (slice D's remains are detonated here
	 * too). EACH MINION GOES THROUGH `UCataclysmDetonation::Detonate`.
	 *
	 * WHICH MINIONS. Every creature the caster raised -- an `ACataclysmMinion` it commands whose `Summoner` it is --
	 * whatever kind it is: the owner ruled on 2026-11-24 that "pop minion" is a playstyle and not a distinction, so a
	 * Barrow Guard in the area explodes as a shade does. NOT A MACHINE, a judgement of slice DS2: a turret, a gadget or
	 * a trap is placed rather than raised, and no Death sentence names one. NOT A THRALL, the same judgement: a thrall
	 * is an enemy taken, has no `Explode`, and bursts only through Every One Bursts. Found through
	 * `UCataclysmCommand::ThingsCommandedBy`, whose it is, and not through a side, which Madness can turn.
	 *
	 * `IsInside` IS THE SKILL'S AREA, measured as its enemy search measures an enemy: the two wrappers below for a
	 * sphere and a line, and a strike's cone at its call.
	 *
	 * `StartedFrom` IS NOT DETONATED: the body the use started from (`StartsFrom`), "and do not detonate that minion"
	 * (Gathering Dark, 2026-12-21). Handed over rather than read here, because a shot finishes after its use has ended and
	 * carries its own.
	 *
	 * AN EXPLOSION AND NOT A DEATH: `ACataclysmMinion::Explode`, which deals the minion's own blast with the radius
	 * its summoning row told it and destroys it, freeing its reserve at once. So nothing a minion's death raises --
	 * a re-summon, Shared Ruin, Fervour for a lost minion -- is raised by a detonation, a judgement of
	 * slice DS2 recorded in `docs/DECISIONS.md`.
	 */
	int32 DetonateOwnMinionsWhere(TFunctionRef<bool(const AActor&)> IsInside, const AActor* StartedFrom);

	/**
	 * Whether this use detonates the caster's minions in its area: its row states `Detonates=1`, or it is a weapon skill
	 * the caster uses itself while holding Lit Fuse (`Necromancer_basic_ch_stem0`, the finishing of the Death Cataclysm,
	 * slice C, 2026-11-26). NOT A COPY ANOTHER ACTOR CASTS (`FreeRepeatCastBy`), WHICHEVER OF THE TWO WOULD GIVE IT:
	 * "A copy detonates none of your minions" (The Horde Ascendant, the owner's tree edit of 2026-12-21). AND NOT THE BASIC
	 * ATTACK UNDER LIT FUSE, a judgement the definition gives.
	 */
	bool DetonatesOwnMinions() const;

	/**
	 * `DetonateOwnMinionsWhere` for a sphere: every minion of the caster's whose body reaches within `RadiusCm` of
	 * `Centre` along the ground, as a sphere's overlap finds an enemy's capsule.
	 */
	int32 DetonateOwnMinionsAround(const FVector& Centre, float RadiusCm);

	/**
	 * `DetonateOwnMinionsWhere` for a line: every minion of the caster's within `HalfWidthCm` of the segment from
	 * `Start` to `End`, measured as `UCataclysmTargeting::FindEnemiesInLine` measures an enemy.
	 */
	int32 DetonateOwnMinionsAlong(const FVector& Start, const FVector& End, float HalfWidthCm);

	/**
	 * `DetonateOwnMinionsWhere` for a path with corners: every minion of the caster's within `HalfWidthCm` of any stretch
	 * of `Path`, each once. What a finished shot sets off along `ACataclysmProjectile::PathFlown`. Issue #3250. The shot
	 * hands over the body it started from, `ACataclysmProjectile::StartedFrom`.
	 */
	int32 DetonateOwnMinionsAlongPath(const TArray<FVector>& Path, float HalfWidthCm, const AActor* StartedFrom);

	/**
	 * Order everything the caster commands to strike `Target` at once, wherever each is standing; answers how many
	 * were ordered, and records it in `CommandedStrikes`.
	 *
	 * THE STAFF'S COMPEL'S ORDER, MOVED HERE FROM `UCataclysmProjectileSkill::Land` ON 2026-11-24 so a strike can give
	 * it too: issue #2885, the Death draft's N4, the Greatsword's Gravebell, "every other creature you command strikes
	 * the first enemy the arc hit, wherever it is standing". The body is Compel's, unchanged: a stunned, knocked-down
	 * or feared creature is not ordered (#2560), a thrall strikes as a rule orders it (#783), and nothing measures a
	 * distance. Null or a target already gone orders nobody.
	 */
	int32 OrderEveryCommandedStrikeOn(AActor* Target);

	/**
	 * `OrderEveryCommandedStrikeOn` with the creatures dealt out among several enemies: the first ordered strikes the first
	 * of them, the second the second, and so on round again. One that has died before its turn is passed over while
	 * another of them stands. For Compel's skill enchantment (`UCataclysmProjectileSkill::ProjectileArcsOnToStat`),
	 * "your minions split their strike between all of them", 2026-12-21. Nobody among them orders nobody.
	 */
	int32 OrderEveryCommandedStrikeAmong(const TArray<AActor*>& Targets);

	/**
	 * This skill's damage type as the name the resistance slots are keyed by,
	 * or none for a skill carrying no element tag.
	 *
	 * WHY IT IS NEEDED SEPARATELY FROM `ElementTag`. A Shred cuts the resistance
	 * matching the attacker's own type, and the resistance attributes are keyed
	 * by the plain name -- `Demonic` -- while a stat modifier scopes by the tag.
	 * `UCataclysmDamageCalculation` owns both and the conversion between them.
	 */
	FName DamageTypeName() const;

	/**
	 * Put out the fire on every one of these targets that carries it.
	 *
	 * THE SWORD'S WHOLE VERB. `docs/DECISIONS.md` gives each Demonic weapon one
	 * mechanical verb no other weapon may use, and the Sword's is consuming
	 * burn. All five of its skills state `ConsumeBurn` and nothing read it, so
	 * every one of them applied burn like any other weapon and put none out.
	 *
	 * IT RUNS BEFORE THE BLOW, and the order is required rather than tidy:
	 * Quench gives an enemy whose fire was just put out 50% more damage, and
	 * Extinction's damage rises with how many fires went out at once, so the
	 * blow cannot be sized until this has run.
	 *
	 * IT DOES NOT DAMAGE ANYTHING ITSELF. What consumption is worth is decided
	 * by the skill that consumed -- as a damage figure through
	 * `ScaledDamagePercent`, as bursts that are the skill's own hits
	 * (`BurstsAreItsHits`, Touch Off), and as spreading fire through
	 * `IgniteAroundConsumed`.
	 *
	 * @return the targets whose fire was put out, in the order they were given
	 */
	TArray<AActor*> ConsumeBurnFrom(const TArray<AActor*>& Targets);

	/**
	 * Set alight everything standing near an enemy whose fire was just consumed,
	 * WHILE A SELF BUFF THE CASTER HOLDS STATES A SPREAD: the Sword's Ashen Edge,
	 * "consuming the burn from an enemy also sets alight everything within 4
	 * meters of them, so the fire you spend is never wholly lost". A circle of
	 * that radius, widened by area of effect, for whatever skill consumed.
	 *
	 * ONLY THE BUFF'S RADIUS, SINCE 2026-12-19. It used to add the consuming
	 * skill's own `ConsumeRadius` to the buff's (3 + 4 = 7 m for Touch Off under
	 * Ashen Edge). Touch Off's three metres are now its bursts, which are its
	 * hits and set alight through its own burn rider (`BurstsAreItsHits`), and
	 * Ashen Edge's sentence says it sets alight a circle of its own around the
	 * consumed enemy, not that it widens a burst. Ruled from the two sentences
	 * by the coordinating session on 2026-12-19: `docs/DECISIONS.md`. The sum was
	 * an unruled choice made with issue #1143.
	 *
	 * IT SETS ALIGHT AND DEALS NO DAMAGE OF ITS OWN, which is what Ashen Edge's
	 * sentence says.
	 *
	 * THE CONSUMED ENEMY IS NOT SET ALIGHT AGAIN BY ITS OWN SPREAD. Its fire was
	 * just spent, and relighting it here would make consuming it free.
	 *
	 * @return how many enemies were set alight
	 */
	int32 IgniteAroundConsumed(const TArray<AActor*>& Consumed);

	/**
	 * The spread itself: set alight every enemy within `RadiusCm` of each of `Consumed` but not one of them, as burns of
	 * this skill sized by `HitDamage`. `IgniteAroundConsumed` calls it for a skill that consumed, and
	 * `UCataclysmSelfBuffSkill::NoteBurningHitLanded` for a hit that did (DEM-SW-P-1, 2026-12-21).
	 *
	 * @return how many enemies were set alight
	 */
	int32 SetAlightAround(const TArray<AActor*>& Consumed, float RadiusCm, float HitDamage);

	// PUBLIC FROM HERE TO `LastBurstBlows`, because the tests under
	// `Cataclysm.TouchOffBursts.` read them; protected again after.
public:
	/**
	 * Whether this skill's hits are bursts around the enemies whose fire it
	 * consumed, rather than blows to everything its own area holds: a skill that
	 * states `ConsumeBurn` and a `ConsumeRadius` of its own. Touch Off alone
	 * (`Radius=8; ...; ConsumeBurn=1; ConsumeRadius=3`): "Touch off every burning
	 * enemy within 8 meters at once. Each one's fire is consumed for a burst of
	 * damage in a 3 meter radius around them, and those bursts set alight
	 * anything they catch."
	 *
	 * RULED 2026-12-19 BY THE COORDINATING SESSION, THE LITERAL DESIGN. The
	 * skill's own area chooses which burning enemies are touched off and deals
	 * nothing itself; each burst is the skill's hit at its own Damage Percent,
	 * carrying every rider a hit of the skill carries (its `Burn=1` is what sets
	 * alight what a burst catches); an enemy is struck by at most one burst a use
	 * unless the skill can shotgun (`CanShotgun`). Ashen Edge states a
	 * `ConsumeRadius` and no `ConsumeBurn`, so it is not one.
	 */
	bool BurstsAreItsHits() const;

	/**
	 * The living enemies a burst centred on `BurstFrom` reaches, `BurstFrom`
	 * itself included: a circle of the skill's own `ConsumeRadius`, widened by
	 * area of effect, OR, while the user holds Touch Off's cone row (DEM-SW-S-6,
	 * `BurstIsACone`), the cone `EnemiesTheConeReaches` returns, pointing away
	 * from `CastOrigin`, so a burst's damage and the fire its burn rider lays
	 * follow the cone together. The signature was ruled by the coordinating
	 * session on 2026-12-19.
	 */
	TArray<AActor*> EnemiesTheBurstReaches(const AActor* BurstFrom) const;

	/**
	 * Every blow this use's bursts deal, in order: for each of `Consumed`, every
	 * enemy `EnemiesTheBurstReaches` returns, AN ENEMY AN EARLIER BURST OF THE USE
	 * HAS ALREADY TAKEN LEFT OUT UNLESS THE SKILL CAN SHOTGUN. So an enemy appears
	 * once, or once for each burst that reaches it when the skill can shotgun.
	 */
	TArray<AActor*> EnemiesTheBurstsStrike(const TArray<AActor*>& Consumed) const;

	/** How many blows the last use's bursts dealt, duplicates counted; nought until one is dealt. Read by tests. */
	int32 LastBurstBlows = 0;

protected:
	/**
	 * Set alight everything standing near one target, if that target already
	 * carries what this skill's `SpreadWhen` names.
	 *
	 * ONE ROW STATES IT: the Wand's Hex of Cinders, "hexing an enemy that is
	 * already burning also sets alight everything within 4 meters of them".
	 *
	 * THE OPPOSITE OF `IgniteAroundConsumed` ABOVE IN ONE RESPECT, AND THAT IS
	 * THE WHOLE DIFFERENCE. Consuming takes the fire OUT of the target and
	 * spends it, so the target is deliberately not relit. This leaves the target
	 * burning and lights its neighbours as well, so the target is skipped only
	 * because it is already alight rather than because relighting it would be
	 * wrong. Issue #1146 records the choice between the two shapes.
	 *
	 * A TARGET THAT DOES NOT MEET THE CONDITION SPREADS NOTHING, and the skill
	 * around it still worked. A hex laid on an enemy that is not burning is a
	 * working cast; it just lights nobody.
	 *
	 * IT SETS ALIGHT AND DEALS NO DAMAGE OF ITS OWN, which is what "sets alight
	 * everything within 4 meters" says and what the consuming spread above also
	 * does.
	 *
	 * @return how many enemies were set alight
	 */
	int32 SpreadFireAround(AActor* From);

	/**
	 * How far a self buff this character is holding spreads a consumed fire.
	 *
	 * THE SWORD'S ASHEN EDGE AND NOTHING ELSE TODAY. It states a `ConsumeRadius`
	 * and consumes nothing itself, which is the only way a skill row can say
	 * "while this is up, what OTHER skills consume also spreads".
	 *
	 * READ FROM THE RUNNING ABILITY RATHER THAN FROM STATE KEPT BESIDE IT. A
	 * buff that lasts is an active ability for as long as it lasts, so its own
	 * numbers are already the answer, and there is nothing extra to clear when
	 * it ends, is cancelled, or its owner dies.
	 *
	 * Zero for a character holding no such buff, which is the ordinary case.
	 */
	static float HeldConsumeSpreadRadiusCm(const AActor* Self);

	/**
	 * How many units of this skill's `ScalingSource` apply to one blow.
	 *
	 * SIX SOURCES ARE COUNTED HERE AND ELEVEN EXIST. `SCALING_SOURCES` in
	 * `tools/generate_datatables.py` closes the list; a source this does not
	 * know answers zero, so a skill naming one scales by nothing rather than
	 * counting the wrong thing.
	 *
	 *   `HealthMissing`  percentage points of maximum health the caster lacks.
	 *                    The Fist's Searing Hook: "1% increased damage for every
	 *                    1% of your maximum health you are currently missing".
	 *   `Meter`          metres a lasting charge has already walked. The
	 *                    Greatsword's Inexorable: "the further you charged, the
	 *                    harder it hits".
	 *   `Second`         seconds a planted weapon has stood in the ground. The
	 *                    Greatsword's Buried Fire: "damage that rises with how
	 *                    long you left it".
	 *   `HitTaken`       blows landed on the caster while a swing was drawn
	 *                    back. The Greatsword's The Whole Weight: "every hit you
	 *                    take during the wind-up adds 8% more damage".
	 *   `Consumed`       how many OTHER enemies had their fire put out by the
	 *                    same use. The Sword's Extinction: "rising by 15% for
	 *                    every other enemy consumed in the same instant".
	 *   `Consume`        one when this target's own fire was put out, zero
	 *                    otherwise. The Sword's Quench: "any enemy already
	 *                    alight has their fire consumed and takes 50% more
	 *                    damage for it".
	 *
	 * THREE OF THE SIX BELONG TO ONE SHAPE EACH and are read through a cast
	 * rather than a virtual: `Meter` asks the Movement skill that did the
	 * walking, `Second` asks the sword that did the standing, and `HitTaken`
	 * asks the Strike that was drawn back. Naming one of them on any other shape
	 * answers zero.
	 *
	 * `Burning` IS NOT HERE AND IS NOT MISSING. `UCataclysmSelfBuffSkill` counts
	 * it for itself, because a buff counts once when it goes up and this is
	 * asked once per blow. The same is true of that class's own `Second` and its
	 * own count of blows taken.
	 *
	 * @param ConsumedCount        how many enemies this use put out
	 * @param bThisTargetConsumed  whether the target being priced was one of them
	 */
	float ScalingUnits(int32 ConsumedCount, bool bThisTargetConsumed) const;

	/**
	 * The units one source counts, for `ScalingUnits`, which sums them over every source the skill's `ScalingSource`
	 * lists. A LIST since issue #3098: the coordinating session's provisional judgement of 2026-12-05, "units add
	 * before the one per-unit figure", so a row adding `Kill` to a skill scaling by `Bleeding` counts both.
	 */
	float UnitsFromOneSource(const FString& Source, int32 ConsumedCount, bool bThisTargetConsumed) const;

	/**
	 * This skill's damage percent after its own scaling and its own ceiling.
	 *
	 * WHAT THESE PARAMETERS MOVE IS THE SKILL'S OWN PERCENT, not the character's
	 * increases sum, and that reading is taken from what the rows themselves
	 * say. Every Demonic row using them describes the result as a percentage of
	 * weapon damage -- Extinction "350% weapon damage, rising by 15% ... to a
	 * maximum of 500%", Backswing "175% weapon damage at once, rising to 350%"
	 * -- and `MaxDamagePercent` is documented in that same unit. A bonus put
	 * into the character's sum instead could not be capped in percent of weapon
	 * damage at all, so the ceiling those rows state would never bind.
	 *
	 * THE TWO BUCKETS STILL DIFFER FROM ONE ANOTHER, which is the part of the
	 * vocabulary that matters. `IncreasedDamagePer` is summed and applied once
	 * and `MoreDamagePer` multiplies separately, so a skill stating both is not
	 * the same as one stating their total. `docs/DECISIONS.md` records why the
	 * bucket is written into the parameter name.
	 *
	 * A SELF BUFF DOES NOT COME THROUGH HERE. `UCataclysmSelfBuffSkill` turns
	 * its `MoreDamagePer` into a stat modifier on the caster instead, because a
	 * buff grants something that lasts and reaches every skill it is scoped to,
	 * while this sizes one blow. Both use the same words for the same buckets.
	 *
	 * `MinDamagePercent` IS STILL NOT READ HERE, AND THAT IS NOW A DIVISION OF
	 * LABOUR RATHER THAN A GAP. It is the floor of a swing released early, which
	 * only a held skill has, so `UCataclysmStrikeSkill::ChargedDamagePercent`
	 * reads it and calls this one for the rows that do not state a floor. Two
	 * rows in the sheet are held and only Backswing states a floor. Issue #1141.
	 */
	float ScaledDamagePercent(float Units) const;

	/**
	 * Deal this skill's blow, giving each target whatever its own consumption is
	 * worth.
	 *
	 * TWO GROUPS AND TWO FIGURES WHEN THE SOURCE IS PER-TARGET, one when it is
	 * not. Quench's `ScalingSource=Consume` asks about the enemy in front of it,
	 * so enemies whose fire went out are priced apart from ones that were never
	 * alight. Extinction's `Consumed` counts the whole use, so every target
	 * takes the same figure.
	 *
	 * @return how much damage was sent, summed, before mitigation
	 */
	float HitScaled(const TArray<AActor*>& Targets,
					const TArray<AActor*>& Consumed);

	/**
	 * "Your AOE skills deal 50%-75% of their damage to nearby allies as well as enemies". Ruled 2026-10-15 by the
	 * coordinating session, R1 to R10 in the entry of that date in `docs/DECISIONS.md`; the stat and the searches are
	 * `UCataclysmAreaShareOnAllies`.
	 *
	 * THE PERCENT THIS SKILL'S USER HOLDS FOR IT, asked with this skill's own tags: nought for a skill whose tags the
	 * row does not require, and for a user without the row. A site searches for allies only when this is above nought.
	 */
	float AreaShareOnAlliesPercent() const;

	/**
	 * `HitTargets` and `HitScaled`, and then each of `Allies` struck for its share, ALL AS ONE ATTACK: the attack is
	 * begun on `Targets` before the first blow and ended after the last share, so a share is priced with the count of
	 * enemies the swing struck and any damage it bought, exactly as an enemy's blow of the same swing is, and nothing
	 * is paid twice. With no allies these are exactly `HitTargets` and `HitScaled`.
	 *
	 * The four places a point-blank skill's own blow is dealt call these (R2): `UCataclysmStrikeSkill::SwingOnce`,
	 * `UCataclysmStrikeSkill::PullTheWeaponFree`, and the Charge and the Leap and Recall in
	 * `UCataclysmMovementSkill::ActivateAbility`.
	 *
	 * @return what was sent to `Targets`, summed, before mitigation; the shares are not in it
	 */
	float HitTargetsSharingWithAllies(const TArray<AActor*>& Targets, float DamagePercent,
									  const TArray<AActor*>& Allies);
	float HitScaledSharingWithAllies(const TArray<AActor*>& Targets, const TArray<AActor*>& Consumed,
									 const TArray<AActor*>& Allies);

	/**
	 * Strike each of `Allies` for its share of this skill's blow of `DamagePercent` (R3, R4, R5): the blow
	 * `UCataclysmSkillEffects::ApplyHit` prices for that ally as for an enemy standing there, with the delivery
	 * `HitTargets` builds, times `AreaShareOnAlliesPercent`. Once each, nearest first. DAMAGE ONLY: no rider
	 * `HitTargets` applies in its loop is applied, because a share is not dealt through it; and
	 * `UCataclysmAreaShareOnAllies::MarkAsShare` takes the critical strike, the ailment chances, the leech and the
	 * retaliation off, and keeps the weapon sub-type but for its blunt stun (ruled 2026-10-16). An ally that has died
	 * since it was found is skipped.
	 *
	 * @return what was sent, summed, before the allies' defences
	 */
	float ShareTheBlowWithAllies(const TArray<AActor*>& Allies, float DamagePercent);

	/**
	 * The percent `HitScaled` gives a target that was not consumed, which every ally is: no ally's burn is put out by
	 * the wearer's skill. `ScaledDamagePercent(0)` for a skill that scales with nothing, as `HitScaled`'s first branch
	 * gives, and otherwise the figure its other two branches give an unconsumed target.
	 */
	float PercentHitScaledGivesAnAlly(const TArray<AActor*>& Consumed) const;

	/**
	 * "Your deployables and traps deal full damage to you if you are within their blast radius", the deployable half.
	 * Ruled 2026-10-19 by the coordinating session, B1 to B6 in the entry of that date in `docs/DECISIONS.md`; the flag
	 * and the searches are `UCataclysmDeployableSelfBlast`.
	 *
	 * Strike `Wearer`, this use's user, with this skill's blow of `DamagePercent`: THE DELIVERY `HitTargets` BUILDS FOR
	 * AN ENEMY, FIELD FOR FIELD AND IN ITS ORDER, with the skill's more damage from behind measured from the wearer's
	 * place, so it is priced as an enemy standing there would be (B3). Called inside the attack the enemies' blows are
	 * dealt in, after them, by `UCataclysmStrikeSkill::SwingOnce` and `UCataclysmProjectileSkill::Land`, and only for a
	 * wearer `UCataclysmDeployableSelfBlast` found inside the area of a use its deployable cast.
	 *
	 * @return what was sent, before the wearer's defences
	 */
	float StrikeTheWearerInItsDeployablesBlast(AActor* Wearer, float DamagePercent);

	/**
	 * Leave a burning patch of ground, if this skill's numbers say to.
	 *
	 * Eight of the sixteen designed Demonic skills do, on top of whatever else
	 * they are, which is why this is here and not a shape of its own.
	 */
	ACataclysmGroundZone* LeaveGroundAt(const FVector& Location);

	/**
	 * Leave burning ground along a path rather than at a point.
	 *
	 * For the skills whose text says the path itself burns. Emberhurl leaves
	 * "its flight path burning for 4 seconds"; Cinder Rush "leaves a trail of
	 * fire behind you". Before this both left one patch at the far end, so an
	 * enemy standing halfway along stood on ground that was not burning.
	 * Issue #167.
	 *
	 * The skill's GroundRadius becomes the half-width of the path.
	 */
	ACataclysmGroundZone* LeaveGroundAlong(const FVector& Start, const FVector& End);

	/**
	 * Leave burning ground along a path with corners: `LeaveGroundAlong` for each stretch of it. Issue #3250.
	 *
	 * THE STRETCHES ARE ONE CAST'S PATCHES, as Earthquake's fissures are (K2 to K4, 2026-12-10): an enemy standing where
	 * two of them meet is damaged once a second between them, none merges into another, and none ends another under "You
	 * can only have 1 persistent AOE effect active at a time". Two points are a straight line, which is laid as it always
	 * was, by `LeaveGroundAlong` alone.
	 */
	void LeaveGroundAlongPath(const TArray<FVector>& Path);

	/**
	 * Open fissures that run outward from `Centre` in a star, if a worn row says how many and how long, and return them.
	 * Earthquake's star, WAR-HAM-H-1: "Your Earthquake opens 3 fissures that run 8 meters outward in a star". Accepted
	 * by the coordinating session on 2026-12-10 (judgements K1 to K7, `docs/DECISIONS.md`).
	 *
	 * ASKED WITH THE SKILL'S TAGS: `ground_star_fissures`, rounded to a whole number, and `ground_star_length_metres`.
	 * Nothing with either at or below nought, and nothing for a skill that leaves no ground of its own.
	 *
	 * EACH FISSURE IS THE SKILL'S OWN GROUND ALONG A LINE (`LeaveGroundAlong`), from `Centre` outward: as wide as the
	 * ground radius, dealing the ground's percent each second for the ground's duration. Spaced evenly round the circle,
	 * the first along `Ahead` flattened to the ground. AREA OF EFFECT MAKES THEM WIDER AND NEVER LONGER, ruled
	 * 2026-12-23 in place of K5. A free start's radius share does shorten them, so Colossus's Earthquake opens its star
	 * at the share of length its radius share gives (K6).
	 *
	 * THE CENTRE CIRCLE STAYS (K1): `CentreZone` is the patch the skill already left at `Centre`, or null. It and the
	 * fissures share one `FCataclysmOneCastsSweeps`, so an enemy standing in several is damaged once a second between
	 * them (K2), none of them merges into another (K3), and none ends another under "You can only have 1 persistent AOE
	 * effect active at a time" (K4).
	 */
	TArray<ACataclysmGroundZone*> LeaveGroundStarAt(const FVector& Centre, const FVector& Ahead,
													ACataclysmGroundZone* CentreZone);

	/**
	 * The radius, in centimetres before area of effect, of the zone a row gives a skill that states no ground, and
	 * the percent of the skill's hit it deals each sweep. Ruled 2026-10-06 by the coordinating session under the
	 * owner's delegation.
	 *
	 * BOTH ARE THE SMALLEST FIGURE AN AUTHORED ROW STATES: Emberhaul's `GroundRadius=1.5` and Buried Fire's
	 * `GroundPercent=10.0`. The row's own sentence states neither.
	 *
	 * THE SHARE IS NOT 100 DIVIDED BY THE DURATION, which is what every authored row's is (issue #361: standing in
	 * a skill's ground for its whole time costs one hit of the skill). That candidate was rejected: it would make
	 * a zone the row gives for 2 seconds deal 50 of a hit a sweep, on top of the skill's own hit.
	 */
	static constexpr float RowZoneRadiusCm = 150.0f;
	static constexpr float RowZonePercentPerSweep = 10.0f;

	/**
	 * Leave the zone a ROW gives this skill, at a point, if a row gives one. Ruled 2026-10-06.
	 *
	 * `SecondsStat` IS ONE OF THE TWO STATS in `UCataclysmDamageCalculation` that say how long the zone lasts, or
	 * `TrapBurningPatchSecondsStat`, asked with this skill's own tags. Nought, which is every character with no such
	 * row, leaves nothing.
	 *
	 * A SKILL THAT STATES GROUND OF ITS OWN KEEPS IT AND GETS NONE FROM A ROW, whatever the row says.
	 *
	 * THE ZONE IS PRICED AND LEFT AS A SKILL'S OWN GROUND IS, by `LeaveZoneAlong`, so the duration row, the
	 * only-one row and every row a zone reads reach it. It carries the skill's own damage type. It does not carry
	 * the skill's curse or heal its owner: those are what one skill's designed ground does.
	 *
	 * `AtLeastCm` widens it: the zone is that wide in radius where that is more than a row's zone is.
	 */
	ACataclysmGroundZone* LeaveRowZoneAt(const TCHAR* SecondsStat, const FVector& Location, float AtLeastCm = 0.0f,
										 const FVector& CameAlong = FVector::ZeroVector);

	/** This zone is seen as this skill's look for ground it leaves behind (`ECataclysmVisualMoment::LeftBehind`), as wide as it is by now. `CameAlong` is the
	 *  way a weapon came that stands in it, or nought. */
	void ShowTheZoneAsItsOwn(ACataclysmGroundZone& Zone, const FVector& CameAlong) const;

	/**
	 * Leave the burning patch of the trap that casts this use, if a row of its player's gives one: "Trap explosions leave a
	 * burning patch for 2 seconds dealing 10% of their damage per second" (Volatile Mixture at 5 points; the Saboteur tree
	 * edit, 2026-12-21). Called once, as a use begins, and nothing for every use that no trap casts.
	 *
	 * ONE EACH TIME A TRAP GOES OFF, WHATEVER IT CASTS: where a strike is centred, and otherwise where the cast is aimed,
	 * which is the enemy that set the trap off, or the trap itself when none did. AS WIDE AS THE STRIKE, and never narrower
	 * than a row's other zones. The rest is `LeaveRowZoneAt`'s: a skill that states ground of its own keeps that ground
	 * instead. A TRAP THAT NOTHING SETS OFF LEAVES NONE: Iron Fortress's spike trap, which strikes by a clock, and the one
	 * Scrap Mines leaves, which fires a gadget's shot. Judgements, in `docs/DECISIONS.md`.
	 */
	void LeaveTheTrapsBurningPatch();

	/**
	 * What `LeaveGroundAlong` and `LeaveRowZoneAt` both do once each has decided there is a zone to leave: price a
	 * sweep, end the earlier areas if the character may hold one, spawn the zone and tell it what the rows add.
	 *
	 * `bTheSkillsOwnGround` is true for ground the skill's own row states. Only that ground carries the skill's
	 * curse and heals its owner, and only a row's zone is handed the skill's damage type by name: a skill's own
	 * ground is left without one, as it always was, and deals its owner's.
	 *
	 * `Source` says what laid the zone, for which patches it merges with (ruled 2026-12-06): `OwnGroundSource` for the
	 * skill's own ground, or the zone stat a row grants for a row's zone. With the skill's row it makes the zone's
	 * `ACataclysmGroundZone::MergesAs` key, so two rows' zones on one skill never merge into each other.
	 */
	ACataclysmGroundZone* LeaveZoneAlong(const FVector& Start, const FVector& End, float RadiusCm, float Seconds,
										 float PercentPerSweep, bool bTheSkillsOwnGround, FName Source);

	/** The `Source` of a skill's own ground, in its merge key. */
	static const FName OwnGroundSource;

	/**
	 * The record of the cast `LeaveGroundStarAt` is laying fissures for, or `LeaveGroundAlongPath` stretches, which
	 * `LeaveZoneAlong` hands each zone it leaves meanwhile, or none. Earthquake's star (WAR-HAM-H-1), 2026-12-10. Set and
	 * cleared inside that one call.
	 */
	TSharedPtr<FCataclysmOneCastsSweeps> LayingForOneCast;

public:
	/**
	 * The key a zone this skill leaves merges by: the skill's row, or its name where it has no row, and what laid the
	 * zone. Ruled 2026-12-06: "the key is owner + skill row + source (the enchantment row counts as a source)". The
	 * owner is compared on the zone itself.
	 */
	FName MergeKeyFor(FName Source) const;

	/** The merge keys of the two zones that belong to no one skill: one each per owner. Ruled 2026-12-06. */
	static const FName LingeringRotMergeKey;
	static const FName ChaosPoolMergeKey;

	/**
	 * Leave a ground zone for `ZoneOwner` and tell it everything its owner's rows add to a zone. What `LeaveZoneAlong`
	 * does once a sweep is priced, and static so that something that is not a skill can leave a zone the same way:
	 * a minion that dies leaves its commander a pool through this. Ruled 2026-10-06.
	 *
	 * IT ENDS THE OWNER'S EARLIER AREAS FIRST when the owner may hold only one, scales `Seconds` by the owner's
	 * duration row, and reads each zone row -- more for each enemy inside, the slow, the stagger on entry, the
	 * ailment, the two that reach the owner, the following and the first sweep -- with `SkillTags`.
	 *
	 * `HandedDamageType` is what the zone's sweeps deal as; none leaves it to deal its owner's.
	 * `AilmentOfType` is the damage type whose ailment the zone lays where the ailment row is worn.
	 * `LeftBy` is the skill that left it, kept on the zone as `ACataclysmGroundZone::SkillThatLeftIt` so every sweep
	 * names it (issue #1585), or null for a zone no skill left: a minion's chaos pool. When it is given, the zone also
	 * keeps `SkillTags` as `ACataclysmGroundZone::SkillTagsItWasLeftWith` (issue #2683).
	 * `DrawnAsType` is which element's colours the zone is drawn in, `ACataclysmGroundZone::DrawnAsType`, and nothing
	 * else: it never types the damage. Given only for a skill's own ground (issue #818); none for every other caller,
	 * which leaves the zone drawn as before, in its damage type or its owner's.
	 * `OneCast` is the record the patches of one cast share, or none: Earthquake's star (WAR-HAM-H-1), 2026-12-10. With
	 * one, the zone keeps it (`ACataclysmGroundZone::OneCastsSweeps`), merges into no patch of that cast, and ends none
	 * of them under the only-one row.
	 * `MergesAs` is the key by which the zone merges into a live one of the same owner and key that holds its centre,
	 * and grows it, rather than stacking on it: ruled 2026-12-06 (`ACataclysmGroundZone::TakeOverFrom`). None, the
	 * default, never merges.
	 */
	static ACataclysmGroundZone* LeaveAZoneFor(AActor* ZoneOwner, const FVector& Start, const FVector& End,
											   float RadiusCm, float Seconds, float PerSweep,
											   const FGameplayTagContainer& SkillTags, FName HandedDamageType,
											   FName AilmentOfType, const UGameplayAbility* LeftBy,
											   FName DrawnAsType = NAME_None, FName MergesAs = NAME_None,
											   TSharedPtr<FCataclysmOneCastsSweeps> OneCast = nullptr);

	/**
	 * Take from health what the last commit moved onto it, the mana cost health pays for and an Ultimate's missing Fervour,
	 * AND NOTHING ELSE A USE'S HEALTH COST HOLDS. For the two starts that pay a skill's cost and are no use of it, so that
	 * never reach `PayHealthCost`: a free start that pays (`bFreeRepeatPaysCost`) and a skill trap's press. Public for the
	 * press, which `UCataclysmAbilitySystemComponent` makes. The owner's Masochist tree edit of 2026-12-21, changes 11, 15.
	 */
	void PayTheCostMovedOntoHealth(UAbilitySystemComponent* AbilitySystem);

protected:

	/**
	 * Leave persistent terrain, if this skill's `Terrain` cell names a kind.
	 *
	 * A SECOND RIDER BESIDE THE BURNING GROUND, AND NOT THE SAME THING. The
	 * parameter header draws the line: burning ground is a damage patch and
	 * terrain "changes where a fight can happen -- one burns you for standing
	 * there, the other decides where 'there' is". Five rows across the Spear and
	 * the Warhammer state one, and three of those five state burning ground as
	 * well, so a skill can leave both and they do not interfere.
	 *
	 * THE HOLD IT APPLIES COMES FROM `ForcedMovementDuration`, which four of the
	 * five rows state. That is deliberate rather than a shortcut: Thicket pins
	 * for 6 seconds whether a creature was caught by the cast or walked into the
	 * spears afterwards, and reading one number for both is what keeps those two
	 * the same. Groundbreaker states none, so its fissures take the default on
	 * `ACataclysmTerrain`.
	 *
	 * @param Start  the near end. A pit, fissure or thicket puts both ends here
	 * @param End    the far end, which a wall uses, and a crack (`UCataclysmSelfBuffSkill::TerrainCrackMetresStat`)
	 * @param SizeFraction  what share of the row's size a round kind's radius is: 1 but for a crack, which is narrower
	 */
	ACataclysmTerrain* LeaveTerrainAlong(const FVector& Start, const FVector& End, float SizeFraction = 1.0f);

	/**
	 * `DrawItsOwnEffects` with `Hit` on each of these, the nearest to the strike first, because only so many show it at once
	 * (`CataclysmSkillVisualRows::StruckAtOnce`).
	 *
	 * @param StrikesAt  where the strike happens, which is not the player's place for a device's, a copy's or a second centre's
	 * @param Past       which way the effect goes on past each, or nought for away from the user
	 */
	void DrawOnTheStruck(TConstArrayView<AActor*> Struck, const FVector& StrikesAt, const FVector& Past = FVector::ZeroVector) const;

	/** The same on those of them that the blow just struck did land on. For a blow that lays nothing else on whom it landed on. */
	void DrawOnWhomItLanded(TConstArrayView<AActor*> Struck, const FVector& StrikesAt) const;

	/**
	 * THE SWEEP OF A STRIKE THAT AN ENCHANTMENT OR A NODE HAS WIDENED, as far as it reaches: half a circle toward `Toward`, or a whole one
	 * round `At`. The skill's own look for it, or the one any strike has (`FCataclysmSkillVisuals::AnyStrike`).
	 */
	void DrawASweep(const FVector& At, const FVector& Toward, float RadiusCm, bool bAllRound) const;

	/** Draws a moment that is the skill's own when it has a look for it, and otherwise the one any strike of its damage type has. */
	void DrawAsAnyStrike(ECataclysmVisualMoment Moment, const FVector& At, const FVector& Toward, float RadiusCm,
						 const AActor* Body = nullptr) const;

	/**
	 * THE SKILL'S STRIKE AT A PLACE THE USE ITSELF DID NOT GO TO, `RadiusCm` wide: Binary's second centre, Satellite's four, and where
	 * Heaviest Body moves one. What bursts out of the ground and the ground itself for a while, or what a landing draws, or a whole sweep.
	 * Only the look. False, and nothing drawn, for a skill without effects of its own.
	 */
	bool DrawTheStrikeAt(const FVector& At, float RadiusCm) const;

	/** The seconds a worn row puts before this blow (`BlowDelaySecondsStat`), nought for a later blow of a use. */
	float SecondsARowDelaysTheBlow() const;

	/**
	 * Terrain this use has left that `only_one_persistent_area` must not end when the same use leaves more: Break the
	 * World's bowls (`UCataclysmStrikeSkill::SlamOpensBowlsInALineStat`), which count as ONE area (ruled 2026-12-19).
	 * Empty for every other use, so every earlier terrain ends as before. Filled and emptied by the use that keeps them.
	 */
	TArray<TWeakObjectPtr<AActor>> TerrainKeptByThisUse;

	/** Whom the blow just made threw up, for the wall about to rise under them. See `ACataclysmTerrain::SetBesideTheWall`. */
	mutable TArray<TWeakObjectPtr<AActor>> ThrownByThisBlow;

	/**
	 * Take the health this cast costs, and generate Fervour from it.
	 *
	 * TWO COSTS, MEASURED AGAINST DIFFERENT THINGS, AND THAT IS DELIBERATE.
	 * Issue #970. AND BEFORE BOTH, a mana cost this character pays from health,
	 * an amount (`ManaCostMovedOntoHealthThisCast`), since 2026-12-21.
	 *
	 *   the SKILL's own `HealthCostPercent` is a share of CURRENT health, which
	 *   is what makes it self-limiting: each cast costs less than the last, so
	 *   it cannot kill. Only Blood Pyre states one.
	 *
	 *   the CHARACTER's `added_health_cost` is a share of MAXIMUM health, which
	 *   means it CAN kill. The Masochist's Deeper Cuts node is its only source,
	 *   and `docs/DECISIONS.md` records the project owner drawing exactly that
	 *   distinction between the two shapes.
	 *
	 * IT RUNS FOR EVERY SKILL, not only for one that states a cost of its own,
	 * because the character's added cost applies to all of them.
	 *
	 * AND IT MAY CHARGE NOTHING AT ALL. Issue #1051. The Masochist's The Last
	 * Drop reads "While below 20% health your skills cost no health", and
	 * `HealthCostSuppressedStat` below is the flag that says so. It suppresses
	 * the WHOLE cost, both halves above, so nothing is taken, nothing is
	 * deferred, and no Fervour is generated from a cost that was not paid.
	 *
	 * IT ALSO GRANTS FERVOUR FOR THE CAST ITSELF, which is that option's other
	 * clause and is why this function does something for a skill that costs
	 * nothing.
	 */
	void PayHealthCost();

	/**
	 * Take `Cost` from health, or owe the part this character owes, and tell every rule that asks about a health cost.
	 * WHAT EVERY PAYER OF A HEALTH COST ENDS IN: `PayHealthCost` for a use, `PayTheCostMovedOntoHealth`, and each later
	 * throw of a held rack (`UCataclysmProjectileSkill::PayForAHeldThrow`). One call is one payment.
	 */
	void TakeHealthCost(UAbilitySystemComponent* AbilitySystem, float Cost);

	/**
	 * What the last commit moved onto health of the mana cost (`ManaCostMovedOntoHealthThisCast`), and `Percent` of the
	 * current health that leaves. NEITHER TAKES THE LAST HEALTH: see `LeastHealthAfterCurrentHealthCost`.
	 */
	float CostFromCurrentHealth(const UAbilitySystemComponent* AbilitySystem, float Percent) const;

	/**
	 * What this character adds to every skill's health cost, as a percentage of
	 * maximum health.
	 *
	 * Zero for a character with no point in Deeper Cuts, and zero for any
	 * ability system without the class resource attribute set -- which is every
	 * enemy, and an enemy using a skill goes through the same function.
	 * Issue #970.
	 *
	 * TAKES THE SKILL'S TAGS BECAUSE THE STAT IS ASKED FOR RATHER THAN READ.
	 * Issue #947. The attribute is worked out with no skill in hand, so a
	 * modifier requiring a tag is missing from it and rows such as "Melee skills
	 * cost 5%-10% of your maximum HP to use" were dropped in silence.
	 *
	 * THE PARAMETER IS REQUIRED RATHER THAN DEFAULTED. There is one caller, and
	 * a default of no tags would let a future one get unscoped behaviour without
	 * deciding to.
	 */
	static float AddedHealthCostPercent(
		const UAbilitySystemComponent* AbilitySystem,
		const FGameplayTagContainer& SkillTags);

	/**
	 * What this character adds to every skill's health cost, as a percentage of
	 * CURRENT health. Issue #986.
	 *
	 * A SEPARATE FIGURE FROM THE ONE ABOVE BECAUSE IT IS MEASURED AGAINST A
	 * DIFFERENT THING, and the design draws that line itself: a share of current
	 * health cannot kill, because each cast costs less than the last, while a
	 * share of maximum health can. The Masochist's Exsanguinate keystone is this
	 * one's only source, at 15%.
	 *
	 * Zero for a character without that keystone, and zero for any ability
	 * system with no class resource attribute set, which is every enemy.
	 *
	 * TAKES THE SKILL'S TAGS FOR THE REASON THE ONE ABOVE GIVES. "Strike skills
	 * cost 5%-10% of your current HP to use" is the row that needs it.
	 */
	static float AddedHealthCostOfCurrentPercent(
		const UAbilitySystemComponent* AbilitySystem,
		const FGameplayTagContainer& SkillTags);

	/**
	 * The least health a cost taken from CURRENT health may leave behind.
	 *
	 * THE DESIGN STATES IT OUTRIGHT. Exsanguinate: "A cost taken from current
	 * health cannot reduce it below 1." Issue #986.
	 *
	 * IT IS NEARLY TRUE OF THE ARITHMETIC ALREADY, and the floor is here anyway.
	 * A share of current health approaches zero without reaching it, so no
	 * number of casts empties the bar in exact arithmetic. A float does reach
	 * zero, and a rule that holds in algebra and fails in single precision is
	 * not a rule.
	 *
	 * IT DOES NOT APPLY TO THE SHARE TAKEN FROM MAXIMUM HEALTH, which the design
	 * allows to kill. See `AddedHealthCostPercent` above.
	 */
	static constexpr float LeastHealthAfterCurrentHealthCost = 1.0f;

	/**
	 * The wait between a swing starting and its blow landing. Issue #1133.
	 *
	 * ARMED BY WhenTheSwingConnects AND CLEARED BY A CANCELLED EndAbility.
	 * It stays unset for every skill whose character played no animation,
	 * because those strike immediately and never arm a timer at all.
	 */
	FTimerHandle SwingTimer;

private:
	/** The world's time when this use began. */
	double UseBeganAtSeconds = 0.0;

	/**
	 * The parameters as stamped, and what `PreActivate` last wrote into `Params`. Issue #3098.
	 *
	 * `Params` IS STILL WHAT A STAMP OR A TEST WRITES, so neither has to know about the rows. `PreActivate` tells a
	 * fresh write from its own last rebuild by comparing `Params` with `LastRebuiltParams`: equal means nothing wrote
	 * since, and the stamp is `StampedParams`; different means something did, and `Params` is the new stamp.
	 */
	FCataclysmSkillShapeParams StampedParams;
	FCataclysmSkillShapeParams LastRebuiltParams;
	bool bParamsRebuilt = false;
};
