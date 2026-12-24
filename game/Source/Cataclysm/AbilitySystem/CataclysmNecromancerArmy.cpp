// Copyright Stephen Dubois. All Rights Reserved.

#include "AbilitySystem/CataclysmNecromancerArmy.h"
#include "AbilitySystem/CataclysmNamedTag.h"

#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmBoneGiants.h"
#include "AbilitySystem/CataclysmClassResourceAttributeSet.h"
#include "AbilitySystem/CataclysmCombatAttributeSet.h"
#include "AbilitySystem/CataclysmCombatEvents.h"
#include "AbilitySystem/CataclysmCommand.h"
#include "AbilitySystem/CataclysmFear.h"
#include "AbilitySystem/CataclysmMinion.h"
#include "AbilitySystem/CataclysmRisingCurse.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmSkillShape.h"
#include "AbilitySystem/CataclysmSkillTemplates.h"
#include "AbilitySystem/CataclysmSkillVisuals.h"
#include "AbilitySystem/CataclysmStatPipeline.h"
#include "AbilitySystem/CataclysmShapeParamRows.h"
#include "AbilitySystem/CataclysmTargeting.h"
#include "AbilitySystem/CataclysmTeams.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "AbilitySystem/CataclysmWeaponSkills.h"
#include "Cataclysm.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "Character/CataclysmEnemyRarity.h"
#include "Character/CataclysmSkillLevels.h"
#include "Components/PrimitiveComponent.h"
#include "Data/CataclysmDataRows.h"
#include "Dungeon/CataclysmEnemyStrength.h"
#include "Player/CataclysmPlayerState.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "HAL/IConsoleManager.h"
#include "TimerManager.h"

/**
 * Pins every chance this file rolls, 0-100, for tests. -1 rolls for real. A chance succeeds when the roll is below it,
 * so 0 always succeeds where there is any chance and 100 never does.
 */
static TAutoConsoleVariable<float> CVarNecromancerArmyRoll(
	TEXT("Cataclysm.NecromancerArmyRoll"),
	-1.0f,
	TEXT("Pins the Necromancer army's chance rolls, 0-100. -1 rolls normally."),
	ECVF_Default);

const TCHAR* UCataclysmNecromancerArmy::ReforgedHealPercentStat = TEXT("summon_without_room_heals_permanent_percent");
const TCHAR* UCataclysmNecromancerArmy::CritShareOfYoursPercentStat = TEXT("minion_crit_share_of_yours_percent");
const TCHAR* UCataclysmNecromancerArmy::RisesAgainChanceStat = TEXT("minion_rises_again_chance");
const TCHAR* UCataclysmNecromancerArmy::RegenPercentPerSecondStat = TEXT("minion_health_regen_percent_per_second");
const TCHAR* UCataclysmNecromancerArmy::RegenPercentPerTenSecondsStat =
	TEXT("minion_health_regen_percent_per_ten_seconds");
const TCHAR* UCataclysmNecromancerArmy::MorePermanentRaisedStat = TEXT("summon_raises_more_permanent_minions");
const TCHAR* UCataclysmNecromancerArmy::RaisesASecondChanceStat = TEXT("permanent_minion_raises_a_second_chance");
const TCHAR* UCataclysmNecromancerArmy::PermanentKillRisesAsHuskChanceStat =
	TEXT("permanent_minion_kill_rises_as_husk_chance");
const TCHAR* UCataclysmNecromancerArmy::DeathRisesAsHuskStat = TEXT("minion_death_rises_as_husk");
const TCHAR* UCataclysmNecromancerArmy::KillRisesAsSkeletonChanceStat = TEXT("kill_rises_as_skeleton_chance");
const TCHAR* UCataclysmNecromancerArmy::MovementSwapsWithMinionStat = TEXT("movement_swaps_with_minion");
const TCHAR* UCataclysmNecromancerArmy::SkillsRaiseHusksSecondsStat =
	TEXT("skills_raise_husks_seconds_after_resource_full");
const TCHAR* UCataclysmNecromancerArmy::DamageSplitWithMinionsStat = TEXT("damage_taken_split_with_minions");
const TCHAR* UCataclysmNecromancerArmy::LoneRevenantHeldStat = TEXT("lone_revenant_held");
const TCHAR* UCataclysmNecromancerArmy::ReserveStat = TEXT("minion_reserve");
const TCHAR* UCataclysmNecromancerArmy::AnotherDiesForAPermanentOneStat =
	TEXT("another_minion_dies_for_a_permanent_one_restoring_percent");
const TCHAR* UCataclysmNecromancerArmy::StrikesWhatYouHitPercentStat = TEXT("minions_strike_what_you_hit_percent");
const TCHAR* UCataclysmNecromancerArmy::TakesHitsAbovePercentStat = TEXT("minion_takes_hits_above_health_percent");
const TCHAR* UCataclysmNecromancerArmy::HitsDividedStat = TEXT("minion_hits_divided_among_minions");
const TCHAR* UCataclysmNecromancerArmy::SkillStartsFromMinionMetresStat =
	TEXT("skill_starts_from_a_minion_within_metres");

namespace
{
	/**
	 * A minion's own critical strike multiplier, before Master's Edge: the game's default for every character, 150%
	 * (`UCataclysmCombatAttributeSet`'s initial `CritMultiplier`, and `Default_crit_multiplier` in ClassStats.csv). Path of
	 * Exile and Last Epoch both give a minion a multiplier of its own on the player's pattern; a minion's critical strike
	 * CHANCE of its own stays nought, "a minion never critically strikes", so with no row nothing changes.
	 */
	constexpr float MinionOwnCritMultiplierPercent = 150.0f;

	const UCataclysmAbilitySystemComponent* ArmySystemOf(const AActor* Actor)
	{
		return Cast<UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(Actor));
	}

	/** A stat of `Commander`'s, asked with `Tags`. Nought for a commander with no stat line. */
	float CommanderStat(const AActor* Commander, const TCHAR* Stat, const FGameplayTagContainer& Tags)
	{
		const UCataclysmAbilitySystemComponent* Theirs = ArmySystemOf(Commander);
		return Theirs ? Theirs->StatForSkill(FName(Stat), Tags, 0.0f) : 0.0f;
	}

	/** The tags a follower's own figures are asked with: its type's, or a thrall's. */
	FGameplayTagContainer TagsOfFollower(const AActor* Follower)
	{
		const ACataclysmMinion* Minion = Cast<ACataclysmMinion>(Follower);
		return Minion ? Minion->TypeTags : UCataclysmCommand::ThrallMinionTags();
	}

	bool IsAMachine(const AActor* Follower)
	{
		const ACataclysmMinion* Minion = Cast<ACataclysmMinion>(Follower);
		return Minion && Minion->IsDeployable();
	}

	/** A follower's maximum health, or nought when it has none. */
	float MaximumHealthOf(const AActor* Follower)
	{
		const UAbilitySystemComponent* System = UCataclysmTargeting::AbilitySystemOf(Follower);
		return System && System->HasAttributeSetForAttribute(UCataclysmVitalAttributeSet::GetMaxHealthAttribute())
			? System->GetNumericAttribute(UCataclysmVitalAttributeSet::GetMaxHealthAttribute())
			: 0.0f;
	}

	/** `Commander`'s living minions within reach, or everywhere for nought, nearest first; its placed machines are not. */
	TArray<AActor*> MinionsOf(const AActor* Commander, float WithinCm = 0.0f)
	{
		TArray<AActor*> Minions = UCataclysmCommand::ThingsCommandedBy(Commander, WithinCm);
		Minions.RemoveAll(&IsAMachine);
		return Minions;
	}

	/** Whether this many seconds have passed since `Since`, which is below nought for never. */
	bool HasRested(const UWorld* World, double Since, double Seconds)
	{
		// A TIME AHEAD OF THE CLOCK IS ANOTHER WORLD'S, whose clock began anew.
		const double Now = World->GetTimeSeconds();
		return Since < 0.0 || Since > Now || Now - Since >= Seconds;
	}

	/** How a hit is sent on to somebody it was not aimed at: it has reached its target already, and nobody answers it. */
	FCataclysmHitDelivery SentOn()
	{
		FCataclysmHitDelivery Taken;
		Taken.bCannotBeEvaded = true;
		Taken.bCannotBeRetaliatedAgainst = true;
		return Taken;
	}

	/** Keep `Added` of a thrall's own figure on `Attribute`, re-reading its own when something else rewrote it. */
	void KeepAdded(UAbilitySystemComponent& System, const FGameplayAttribute& Attribute, float Wanted, float& Added,
				   float& Written)
	{
		const float Now = System.GetNumericAttribute(Attribute);
		const float Own = FMath::IsNearlyEqual(Now, Written) ? Now - Added : Now;
		if (FMath::IsNearlyZero(Wanted) && FMath::IsNearlyZero(Added))
		{
			return;
		}
		const float Then = Own + Wanted;
		System.SetNumericAttributeBase(Attribute, Then);
		Added = Wanted;
		Written = System.GetNumericAttribute(Attribute);
	}
}

// ==========================================================================
// The mark
// ==========================================================================

UCataclysmArmyMark* UCataclysmArmyMark::On(AActor* Follower)
{
	if (!IsValid(Follower))
	{
		return nullptr;
	}
	UCataclysmArmyMark* Mark = Follower->FindComponentByClass<UCataclysmArmyMark>();
	if (!Mark)
	{
		Mark = NewObject<UCataclysmArmyMark>(Follower);
		if (Mark)
		{
			Mark->RegisterComponent();
		}
	}
	return Mark;
}

const UCataclysmArmyMark* UCataclysmArmyMark::Of(const AActor* Follower)
{
	return Follower ? Follower->FindComponentByClass<UCataclysmArmyMark>() : nullptr;
}

// ==========================================================================
// What a permanent minion is
// ==========================================================================

FGameplayTag UCataclysmNecromancerArmy::PermanentTag()
{
	static const FCataclysmNamedTag Named(TEXT("Minion.Permanent"));
	return Named.Get();
}

void UCataclysmNecromancerArmy::MakePermanent(ACataclysmMinion* Minion)
{
	if (!IsValid(Minion))
	{
		return;
	}

	// "STANDS UNTIL IT IS DESTROYED": the engine's `SetLifeSpan(0)` is "never expires", as a skill gadget's is.
	Minion->SetLifeSpan(0.0f);

	// AND THE TAG EVERY READ OF ITS FIGURES IS ASKED WITH, so a row requiring it reaches this minion's blow, its explosion,
	// the damage it takes, its reserve's kind and its health.
	const FGameplayTag Permanent = PermanentTag();
	if (Permanent.IsValid())
	{
		Minion->TypeTags.AddTag(Permanent);
	}

	// AND ITS HEALTH TAKEN AGAIN WITH THAT TAG, AS AT ITS SUMMONING. `Spawn` keeps every minion's health live since the
	// minions-update-live slice, step 3 (2026-12-20); a row requiring `Minion.Permanent` (Standing Army, Lone Revenant)
	// first reaches it here, and this is still the moment it is made, so a rise FILLS, as `Spawn`'s figure does. Every
	// later rise heals nothing, by the player's rule (`HealthStep`).
	HealthStep(Minion, /*bFillARise=*/true);
}

bool UCataclysmNecromancerArmy::IsPermanentMinion(const AActor* Follower)
{
	if (!IsValid(Follower) || UCataclysmSkillEffects::IsDead(Follower) || !UCataclysmCommand::CommanderOf(Follower))
	{
		return false;
	}
	const ACataclysmMinion* Minion = Cast<ACataclysmMinion>(Follower);
	if (!Minion)
	{
		// A THRALL: a taken creature stands until it is killed.
		return true;
	}
	return !Minion->IsDeployable() && Minion->TypeTags.HasTagExact(PermanentTag());
}

FGameplayTagContainer UCataclysmNecromancerArmy::TagsOfARaise(const FGameplayTagContainer& SkillTags,
															   bool bRaisesPermanent)
{
	FGameplayTagContainer Tags = SkillTags;
	const FGameplayTag Permanent = PermanentTag();
	if (bRaisesPermanent && Permanent.IsValid())
	{
		Tags.AddTag(Permanent);
	}
	return Tags;
}

float UCataclysmNecromancerArmy::ReserveMultiplier(const AActor* Commander, const FGameplayTagContainer& Tags)
{
	const UCataclysmAbilitySystemComponent* Theirs = ArmySystemOf(Commander);
	return Theirs ? FMath::Max(0.0f, Theirs->MultiplierForStatAgainst(FName(ReserveStat), Tags, nullptr)) : 1.0f;
}

bool UCataclysmNecromancerArmy::LoneRevenantHeld(const AActor* Commander)
{
	return CommanderStat(Commander, LoneRevenantHeldStat, FGameplayTagContainer()) > 0.0f;
}

void UCataclysmNecromancerArmy::NoteMadeBy(ACataclysmMinion* Minion, const FGameplayTagContainer& SkillTags)
{
	const FGameplayTag Death = FGameplayTag::RequestGameplayTag(FName(TEXT("Element.Death")), /*ErrorIfNotFound=*/false);
	if (Minion && Death.IsValid() && SkillTags.HasTagExact(Death))
	{
		if (UCataclysmArmyMark* Mark = UCataclysmArmyMark::On(Minion))
		{
			Mark->bRaisedFromTheDead = true;
		}
	}
}

bool UCataclysmNecromancerArmy::RoseFromTheDead(const AActor* Follower)
{
	const ACataclysmMinion* Minion = Cast<ACataclysmMinion>(Follower);
	const UCataclysmArmyMark* Mark = UCataclysmArmyMark::Of(Follower);
	return (Mark && Mark->bRaisedFromTheDead) || (Minion && Minion->RisenAtSeconds >= 0.0f);
}

// ==========================================================================
// The pipeline's state about one minion
// ==========================================================================

namespace CataclysmArmyLiveReRead
{
	/**
	 * What the live re-read shares across one commander's minions: the conditions its stat queries are judged in, and
	 * which of its permanent minions First Among the Dead names, judged at most once per build. Built again when the
	 * commander's count or level moves, or after `SharedConditionsSeconds`. The coordinating session's ruling of
	 * 2026-12-20: building the conditions walks every character in the world, and doing that for each minion was what
	 * the step's measured cost was.
	 */
	struct FShared
	{
		uint32 Count = 0;
		int32 Level = INDEX_NONE;
		double BuiltAtSeconds = -1.0;
		FCataclysmStatConditions Conditions;
		TWeakObjectPtr<const AActor> MostHealth;
		bool bMostHealthJudged = false;
	};

	TMap<TWeakObjectPtr<const AActor>, FShared> SharedByCommander;

	/** The shared state of the commander whose follower `Step` is re-reading, and that commander; null otherwise. */
	FShared* InUse = nullptr;
	const AActor* InUseCommander = nullptr;

	/** Hands out the quarter of the second a follower's once-a-second re-read falls in, so the army's are spread. */
	int32 NextStaggerSlot = 0;

	FShared* SharedFor(const AActor* Commander, const UCataclysmAbilitySystemComponent& Theirs, int32 Level)
	{
		// A COMMANDER GONE IS FORGOTTEN, checked only when the list has grown, so it costs nothing in play.
		if (SharedByCommander.Num() > 16)
		{
			for (auto It = SharedByCommander.CreateIterator(); It; ++It)
			{
				if (!It.Key().IsValid())
				{
					It.RemoveCurrent();
				}
			}
		}
		const UWorld* World = Commander->GetWorld();
		const double Now = World ? World->GetTimeSeconds() : 0.0;
		FShared& Shared = SharedByCommander.FindOrAdd(TWeakObjectPtr<const AActor>(Commander));
		if (Shared.BuiltAtSeconds < 0.0 || Shared.Count != Theirs.GetMinionFiguresCount() || Shared.Level != Level
			|| Now < Shared.BuiltAtSeconds || Now - Shared.BuiltAtSeconds >= UCataclysmNecromancerArmy::SharedConditionsSeconds)
		{
			Shared.Conditions = Theirs.CurrentConditions();
			Shared.Count = Theirs.GetMinionFiguresCount();
			Shared.Level = Level;
			Shared.BuiltAtSeconds = Now;
			Shared.MostHealth.Reset();
			Shared.bMostHealthJudged = false;
		}
		return &Shared;
	}
}

void UCataclysmNecromancerArmy::FillAskingMinionState(FCataclysmStatConditions& State, const AActor* Commander,
													  const AActor* AskingMinion)
{
	State.bAskingMinionHasTheMostMaximumHealth = false;
	const ACataclysmCharacterBase* Body = Cast<ACataclysmCharacterBase>(AskingMinion);
	if (!Body || !Commander)
	{
		return;
	}

	// OLD BONES' "EVERY FULL 30 SECONDS IT HAS STOOD": since it came under command, summoned or taken. Only when nothing
	// has said already (a machine's blow states its own age, `StatNamingTagAppliedTo`).
	const UWorld* World = Body->GetWorld();
	if (State.MinionSecondsActive < 0.0f && World && Body->CommandedSinceSeconds >= 0.0f)
	{
		State.MinionSecondsActive = FMath::Max(0.0f, World->GetTimeSeconds() - Body->CommandedSinceSeconds);
	}

	// JUDGED ONCE PER COMMANDER WHILE THE ARMY'S LIVE RE-READ SHARES ITS STATE (the coordinating session's ruling of
	// 2026-12-20), since the judgement walks every character in the world; for each asking minion at any other time.
	using namespace CataclysmArmyLiveReRead;
	if (InUse && InUseCommander == Commander)
	{
		if (!InUse->bMostHealthJudged)
		{
			InUse->MostHealth = PermanentMinionWithTheMostMaximumHealth(Commander);
			InUse->bMostHealthJudged = true;
		}
		State.bAskingMinionHasTheMostMaximumHealth =
			IsPermanentMinion(AskingMinion) && InUse->MostHealth.Get() == AskingMinion;
		return;
	}
	State.bAskingMinionHasTheMostMaximumHealth = HasTheMostMaximumHealth(Commander, AskingMinion);
}

const FCataclysmStatConditions* UCataclysmNecromancerArmy::SharedConditionsFor(const AActor* Commander)
{
	using namespace CataclysmArmyLiveReRead;
	return InUse && Commander && InUseCommander == Commander ? &InUse->Conditions : nullptr;
}

bool UCataclysmNecromancerArmy::HasTheMostMaximumHealth(const AActor* Commander, const AActor* Follower)
{
	if (!Commander || !IsPermanentMinion(Follower))
	{
		return false;
	}
	return PermanentMinionWithTheMostMaximumHealth(Commander) == Follower;
}

const AActor* UCataclysmNecromancerArmy::PermanentMinionWithTheMostMaximumHealth(const AActor* Commander)
{
	if (!Commander)
	{
		return nullptr;
	}
	const AActor* Best = nullptr;
	float BestHealth = -1.0f;
	float BestSince = 0.0f;
	int64 BestOrder = 0;
	for (const AActor* Each : UCataclysmCommand::ThingsCommandedBy(Commander))
	{
		if (!IsPermanentMinion(Each))
		{
			continue;
		}
		const float Health = MaximumHealthOf(Each);
		const ACataclysmCharacterBase* Body = Cast<ACataclysmCharacterBase>(Each);
		const float Since = Body && Body->CommandedSinceSeconds >= 0.0f ? Body->CommandedSinceSeconds : TNumericLimits<float>::Max();
		const ACataclysmMinion* Minion = Cast<ACataclysmMinion>(Each);
		const int64 Order = Minion ? Minion->SpawnOrder : TNumericLimits<int64>::Max();
		// THE MOST MAXIMUM HEALTH; A TIE TO THE ONE COMMANDED LONGEST, THEN THE EARLIER MADE. A judgement: nearly equal
		// figures are a tie, so two Barrow Guards raised together do not trade the bonus back and forth.
		const bool bMore = Health > BestHealth + KINDA_SMALL_NUMBER;
		const bool bTie = FMath::IsNearlyEqual(Health, BestHealth, 0.01f);
		if (!Best || bMore || (bTie && (Since < BestSince || (Since == BestSince && Order < BestOrder))))
		{
			Best = Each;
			BestHealth = Health;
			BestSince = Since;
			BestOrder = Order;
		}
	}
	return Best;
}

int32 UCataclysmNecromancerArmy::KindsBeyondTheFirst(const TArray<AActor*>& Commanded)
{
	// EVERY TYPE OF MINION IS ITS OWN KIND: each type row, and every thrall together as one kind, the sentence's own
	// list. A placed machine is a minion type too, as `minions_held` counts it, so a multiclass Saboteur's gadget is a
	// kind: a judgement, since the sentence calls this the multiclass node. A minion with no type row is "untyped".
	TSet<FString> Kinds;
	for (const AActor* Each : Commanded)
	{
		if (!IsValid(Each) || UCataclysmSkillEffects::IsDead(Each))
		{
			continue;
		}
		const ACataclysmMinion* Minion = Cast<ACataclysmMinion>(Each);
		Kinds.Add(Minion ? (Minion->TypeName.IsEmpty() ? FString(TEXT("untyped")) : Minion->TypeName.ToLower())
						 : FString(TEXT("thrall")));
	}
	return FMath::Max(0, Kinds.Num() - 1);
}

// ==========================================================================
// What time does
// ==========================================================================

void UCataclysmNecromancerArmy::Step(AActor* Character, float SecondsInStep)
{
	const AActor* Commander = UCataclysmCommand::CommanderOf(Character);
	if (!Commander || UCataclysmSkillEffects::IsDead(Character))
	{
		return;
	}

	// EVERY FOLLOWER'S FIGURES FOLLOW ITS COMMANDER LIVE, a placed machine's included: the owner's ruling of 2026-09-13
	// that minions update "anytime gear/passives/skills change", built by the minions-update-live slice, step 3
	// (2026-12-20). A minion's health, blow, reach, lifetime left and level factor; a thrall's take figures.
	// RE-READ WHEN SOMETHING MOVED, AND ONCE A SECOND ANYWAY, with the commander's conditions built once and shared: the
	// coordinating session's ruling of 2026-12-20, after a re-read at every step measured 1,468 microseconds added to a
	// step for 30 minions.
	if (!bLiveReReadSwitchedOffForTiming)
	{
		ACataclysmMinion* Minion = Cast<ACataclysmMinion>(Character);
		const AActor* Asked = Minion ? Minion->Summoner.Get() : Commander;
		if (IsValid(Asked) && ReReadIsDue(Character, Asked, SecondsInStep))
		{
			using namespace CataclysmArmyLiveReRead;
			const UCataclysmAbilitySystemComponent* Theirs =
				Cast<UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(Asked));
			TGuardValue<FShared*> SharedNow(
				InUse, Theirs ? SharedFor(Asked, *Theirs, ACataclysmMinion::LevelOfSummonerFor(Asked)) : nullptr);
			TGuardValue<const AActor*> SharedBy(InUseCommander, Asked);
			if (Minion)
			{
				HealthStep(Minion);
				FiguresStep(Minion);
			}
			else
			{
				ThrallStep(Character, Commander);
			}
		}
	}

	// A PLACED MACHINE THEN REGENERATES AND DOES NOTHING ELSE HERE: Master's Edge is a thrall's. Regeneration reached no
	// machine until 2026-12-19: the minion life regeneration affix says "minions", and the coordinating session ruled
	// under the owner's consistency rule that a player should not have to test whether a machine is one, as the damage
	// it takes already treats it.
	const bool bMachine = IsAMachine(Character);

	UAbilitySystemComponent* System = UCataclysmTargeting::AbilitySystemOf(Character);
	if (!System || !System->HasAttributeSetForAttribute(UCataclysmVitalAttributeSet::GetHealthAttribute()))
	{
		return;
	}
	const FGameplayTagContainer Tags = TagsOfFollower(Character);

	// MENDING DEAD: "regenerate 1% of their maximum health per second", asked with the follower's own tags so the row's
	// `Minion.Permanent` reaches only a permanent minion. Written straight onto health, as a thrall's heal at its take is.
	// AND THE MINION LIFE REGENERATION AFFIX, every ten seconds, as a tenth of it a second (2026-12-19).
	const float Percent = CommanderStat(Commander, RegenPercentPerSecondStat, Tags)
		+ CommanderStat(Commander, RegenPercentPerTenSecondsStat, Tags) / 10.0f;
	if (Percent > 0.0f && SecondsInStep > 0.0f)
	{
		const float Maximum = System->GetNumericAttribute(UCataclysmVitalAttributeSet::GetMaxHealthAttribute());
		const float Health = System->GetNumericAttribute(UCataclysmVitalAttributeSet::GetHealthAttribute());
		if (Health > 0.0f && Health < Maximum)
		{
			System->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetHealthAttribute(),
											FMath::Min(Maximum, Health + Maximum * Percent / 100.0f * SecondsInStep));
		}
	}

	if (bMachine)
	{
		return;
	}

	// MASTER'S EDGE ON A THRALL, whose blows read its own critical strike: the share of its commander's added to its
	// own figures and kept there, re-read when something else rewrote them (a raised minion's blow rolls its own in
	// `CriticalFactorForBlow`).
	if (!Character->IsA<ACataclysmMinion>()
		&& System->HasAttributeSetForAttribute(UCataclysmCombatAttributeSet::GetCritChanceAttribute()))
	{
		const UAbilitySystemComponent* Theirs = UCataclysmTargeting::AbilitySystemOf(Commander);
		const float Share = CommanderStat(Commander, CritShareOfYoursPercentStat, Tags);
		UCataclysmArmyMark* Mark = UCataclysmArmyMark::On(Character);
		if (Theirs && Mark && (Share > 0.0f || !FMath::IsNearlyZero(Mark->CritChanceAdded)
							   || !FMath::IsNearlyZero(Mark->CritMultiplierAdded))
			&& Theirs->HasAttributeSetForAttribute(UCataclysmCombatAttributeSet::GetCritChanceAttribute()))
		{
			const float Fraction = FMath::Max(0.0f, Share) / 100.0f;
			KeepAdded(*System, UCataclysmCombatAttributeSet::GetCritChanceAttribute(),
					  Theirs->GetNumericAttribute(UCataclysmCombatAttributeSet::GetCritChanceAttribute()) * Fraction,
					  Mark->CritChanceAdded, Mark->CritChanceWritten);
			KeepAdded(*System, UCataclysmCombatAttributeSet::GetCritMultiplierAttribute(),
					  Theirs->GetNumericAttribute(UCataclysmCombatAttributeSet::GetCritMultiplierAttribute()) * Fraction,
					  Mark->CritMultiplierAdded, Mark->CritMultiplierWritten);
		}
	}
}

bool UCataclysmNecromancerArmy::bLiveReReadSwitchedOffForTiming = false;

bool UCataclysmNecromancerArmy::ReReadIsDue(AActor* Follower, const AActor* Asked, float SecondsInStep)
{
	UCataclysmArmyMark* Mark = UCataclysmArmyMark::On(Follower);
	if (!Mark)
	{
		return true;
	}
	const UCataclysmAbilitySystemComponent* Theirs =
		Cast<UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(Asked));
	const uint32 Count = Theirs ? Theirs->GetMinionFiguresCount() : 0;
	const int32 Level = ACataclysmMinion::LevelOfSummonerFor(Asked);

	// SOMETHING SEEN TO MOVE: the count, which its stat line and a skill's level raise, or its level, compared here
	// rather than counted, so the console variable's starting level is seen too.
	bool bDue = Count != Mark->SeenMinionFiguresCount || Level != Mark->SeenLevel;
	Mark->SeenMinionFiguresCount = Count;
	Mark->SeenLevel = Level;

	// AND ONCE A SECOND ANYWAY, from a second to a second and three quarters after its first step, so an army's re-reads
	// fall in different steps. Its first step reads, since nothing was seen before it.
	if (Mark->SecondsToFullReRead < 0.0f)
	{
		Mark->SecondsToFullReRead =
			FullReReadSeconds * (1.0f + static_cast<float>(CataclysmArmyLiveReRead::NextStaggerSlot++ % 4) / 4.0f);
		return true;
	}
	Mark->SecondsToFullReRead -= FMath::Max(0.0f, SecondsInStep);
	if (Mark->SecondsToFullReRead <= 0.0f)
	{
		Mark->SecondsToFullReRead = FMath::Max(Mark->SecondsToFullReRead + FullReReadSeconds, 0.01f);
		bDue = true;
	}
	return bDue;
}

void UCataclysmNecromancerArmy::RecordLiveFigures(ACataclysmMinion* Minion, const FCataclysmMinionTypeRow& Type,
												  int32 Level, float RowHealth, float DurationMultiplier)
{
	UCataclysmArmyMark* Mark = UCataclysmArmyMark::On(Minion);
	if (!Mark)
	{
		return;
	}
	Mark->bRowFiguresKnown = true;
	Mark->TypeBaseHealth = Type.BaseHealth;
	Mark->TypeHealthPerLevel = Type.HealthPerLevel;
	Mark->TypeBaseDamage = Type.BaseDamage;
	Mark->TypeDamagePerLevel = Type.DamagePerLevel;
	Mark->TypeReachCm = Type.ReachCm;
	Mark->TypeNoticeRadiusCm = Type.NoticeRadiusCm;
	Mark->LiveLevel = Level;
	Mark->TypeHealth = Type.BaseHealth + Type.HealthPerLevel * static_cast<float>(Level);
	Mark->HealthFromRows = RowHealth;
	Mark->bHealthKeptLive = RowHealth > 0.0f && Mark->TypeHealth > 0.0f;
	if (DurationMultiplier > 0.0f)
	{
		Mark->DurationMultiplier = DurationMultiplier;
	}
}

void UCataclysmNecromancerArmy::StopFollowingTheRow(AActor* Minion)
{
	if (UCataclysmArmyMark* Mark = Minion ? Minion->FindComponentByClass<UCataclysmArmyMark>() : nullptr)
	{
		Mark->bHealthKeptLive = false;
	}
}

void UCataclysmNecromancerArmy::HealthStep(AActor* Character, bool bFillARise)
{
	ACataclysmMinion* Minion = Cast<ACataclysmMinion>(Character);
	UCataclysmArmyMark* Mark = Minion ? Minion->FindComponentByClass<UCataclysmArmyMark>() : nullptr;
	UAbilitySystemComponent* System = UCataclysmTargeting::AbilitySystemOf(Minion);
	if (!Mark || !Mark->bHealthKeptLive || !Mark->bRowFiguresKnown || !System || UCataclysmSkillEffects::IsDead(Minion)
		|| !IsValid(Minion->Summoner))
	{
		return;
	}

	// ITS TYPE'S HEALTH AT ITS SUMMONER'S LEVEL NOW, TIMES ITS SUMMONER'S `minion_health` NOW, asked with its own tags and
	// as the minion asking, so First Among the Dead's condition is judged for it.
	const float AtLevel = Mark->TypeBaseHealth
		+ Mark->TypeHealthPerLevel * static_cast<float>(ACataclysmMinion::LevelOfSummonerFor(Minion->Summoner));
	// AND TIMES THE SHARE THE SKILL THAT DEPLOYED IT STATES, as `ACataclysmMinion::Spawn` takes it (issue #2927).
	const float Wanted = AtLevel * Minion->DeployedHealthShare()
		* UCataclysmCommand::SummonerMultiplierFor(Minion->Summoner, TEXT("minion_health"), Minion->TypeTags, Minion);
	Mark->TypeHealth = AtLevel;
	if (Wanted <= 0.0f || FMath::IsNearlyEqual(Wanted, Mark->HealthFromRows, 0.01f))
	{
		return;
	}

	// ONLY THE DIFFERENCE IS WRITTEN, so what another rule added stays; at the share of its row a risen minion was raised
	// with.
	const FGameplayAttribute MaxHealth = UCataclysmVitalAttributeSet::GetMaxHealthAttribute();
	const FGameplayAttribute Health = UCataclysmVitalAttributeSet::GetHealthAttribute();
	const float Change = (Wanted - Mark->HealthFromRows) * Mark->HealthShare;
	const float OldMaximum = System->GetNumericAttribute(MaxHealth);
	const float NewMaximum = FMath::Max(1.0f, OldMaximum + Change);
	Mark->HealthFromRows = Wanted;
	System->SetNumericAttributeBase(MaxHealth, NewMaximum);

	// AND THE PLAYER'S RULE FOR A MAXIMUM THAT MOVES, every minion's alike (the coordinating session's ruling (a),
	// 2026-12-20): a rise heals nothing, and a fall takes what no longer fits. Until step 3 a permanent minion's rise was
	// added to its health as well, which made taking an item off and on again heal an army.
	const float Current = System->GetNumericAttribute(Health);
	const float NewHealth = bFillARise && NewMaximum > OldMaximum ? Current + (NewMaximum - OldMaximum)
																	: FMath::Min(Current, NewMaximum);
	System->SetNumericAttributeBase(Health, FMath::Clamp(NewHealth, 1.0f, NewMaximum));

	// AND A GADGET'S DRAIN, a percent of the maximum it was placed with, moves with it, for the reason that field gives:
	// a gadget with more health is emptied in the same time.
	if (Minion->SpawnedMaxHealth > 0.0f)
	{
		Minion->SpawnedMaxHealth = FMath::Max(1.0f, Minion->SpawnedMaxHealth + Change);
	}
}

void UCataclysmNecromancerArmy::FiguresStep(ACataclysmMinion* Minion)
{
	UCataclysmArmyMark* Mark = Minion ? Minion->FindComponentByClass<UCataclysmArmyMark>() : nullptr;
	if (!Mark || UCataclysmSkillEffects::IsDead(Minion) || !IsValid(Minion->Summoner))
	{
		return;
	}
	const AActor* Summoner = Minion->Summoner;

	if (Mark->bRowFiguresKnown)
	{
		// ITS BLOW, BY ITS TYPE ROW'S LEVEL PART: the difference between the row's blow at the summoner's level now and at
		// the level it was last kept at, added at the share of its row it was raised with.
		const int32 Level = ACataclysmMinion::LevelOfSummonerFor(Summoner);
		if (Mark->bHealthKeptLive && Mark->LiveLevel != INDEX_NONE && Level != Mark->LiveLevel)
		{
			const float Difference =
				Mark->TypeDamagePerLevel * static_cast<float>(Level - Mark->LiveLevel) * Mark->DamageShare;
			Minion->OwnDamagePerHit = FMath::Max(0.0f, Minion->OwnDamagePerHit + Difference);
		}
		Mark->LiveLevel = Level;

		// ITS REACH AND NOTICE RADIUS, its type row's times `minion_range` now, as `Spawn` takes them.
		if (Mark->bHealthKeptLive)
		{
			const float Range =
				UCataclysmCommand::SummonerMultiplierFor(Summoner, TEXT("minion_range"), Minion->TypeTags);
			const float Lengthened = Range > 0.0f ? Range : 1.0f;
			// THE REACH FROM ITS BODY'S EDGE, because it is measured centre to centre and a minion raised on a rarer creature's
			// remains has a bigger body (Grave Robber, 2026-12-21), as the Bone Colossus's is kept. Nothing for a body of its
			// type's size, and never shortened for a smaller one, as an enemy's is not.
			Minion->ReachCm = Mark->TypeReachCm * Lengthened
				+ FMath::Max(0.0f, ACataclysmEnemyCharacter::CapsuleGrowthCm(Minion->GetCapsuleComponent()));
			Minion->NoticeRadiusCm = Mark->TypeNoticeRadiusCm * Lengthened;
		}
	}

	// THE TIME IT HAS LEFT, scaled by `minion_duration` now over what it was last kept at, and what Rekindled gives again
	// with it. A lifespan of nought never runs out and stays nought.
	if (Mark->DurationMultiplier > 0.0f)
	{
		const float Duration = UCataclysmCommand::SummonerMultiplierFor(Summoner, TEXT("minion_duration"), Minion->TypeTags);
		const float Now = Duration > 0.0f ? Duration : 1.0f;
		if (!FMath::IsNearlyEqual(Now, Mark->DurationMultiplier, 0.0001f))
		{
			const float Left = Minion->GetLifeSpan();
			if (Left > 0.0f)
			{
				const float Scale = Now / Mark->DurationMultiplier;
				Minion->SetLifeSpan(Left * Scale);
				Minion->GrantedLifetimeSeconds *= Scale;
			}
			Mark->DurationMultiplier = Now;
		}
	}

	// AND ITS SUMMONING SKILL'S LEVEL FACTOR, the skill's level now, as `UCataclysmSkillLevels::LevelFactorOf` reads it at
	// the summoning.
	if (!Minion->SummoningSkillRow.IsNone())
	{
		if (const ACataclysmPlayerState* Holder = UCataclysmSkillLevels::PlayerOf(Summoner))
		{
			Minion->LevelFactorOnCreatures =
				static_cast<float>(UCataclysmSkillLevels::DamageFactor(Holder->SkillLevelOf(Minion->SummoningSkillRow)));
		}
	}
}

void UCataclysmNecromancerArmy::ThrallStep(AActor* Character, const AActor* Commander)
{
	ACataclysmEnemyCharacter* Thrall = Cast<ACataclysmEnemyCharacter>(Character);
	if (!Thrall || !IsValid(Commander) || UCataclysmSkillEffects::IsDead(Thrall))
	{
		return;
	}

	// AND IT SHOWS WHOSE IT IS when a skill with a look for that took it (Subjugate), now or in the game this save was made in. ONE TAKEN BY
	// DOMINION SHOWS NOTHING YET: its look belongs to the class trees' looks.
	FCataclysmSkillVisuals::BeginOnTheCommanded(*Commander, *Thrall);

	// ITS TAKING SKILL'S LEVEL FACTOR, as a minion's summoning skill's.
	if (!Thrall->TakenBySkillRow.IsNone())
	{
		if (const ACataclysmPlayerState* Holder = UCataclysmSkillLevels::PlayerOf(Commander))
		{
			Thrall->TakenLevelFactorOnCreatures =
				static_cast<float>(UCataclysmSkillLevels::DamageFactor(Holder->SkillLevelOf(Thrall->TakenBySkillRow)));
		}
	}

	// ITS TAKE'S FIGURES AT ITS COMMANDER'S LEVEL NOW, AND ITS `minion_health` NOW, asked as the take asks them
	// (`UCataclysmCommand`), and written only when one of the two moved, since the write rewrites every starting figure.
	UCataclysmArmyMark* Mark = UCataclysmArmyMark::On(Thrall);
	if (!Mark)
	{
		return;
	}
	const int32 Level = ACataclysmMinion::LevelOfSummonerFor(Commander);
	if (Mark->LiveLevel == INDEX_NONE)
	{
		Mark->LiveLevel = Level;
	}
	const float Multiplier = FMath::Max(0.0f, UCataclysmCommand::SummonerMultiplierFor(
												  Commander, TEXT("minion_health"), UCataclysmCommand::ThrallMinionTags()));
	const bool bLevelMoved = Level != Mark->LiveLevel;
	if (!bLevelMoved && FMath::IsNearlyEqual(Multiplier, Thrall->GetCommanderHealthMultiplier(), 0.0001f))
	{
		return;
	}
	FCataclysmStartingFigures AsAMinion;
	const bool bFigures = bLevelMoved && !Thrall->ArchetypeRow.IsNone()
		&& UCataclysmEnemyStrength::ThrallFiguresFor(
			UCataclysmEnemyRarity::LoadEnemyRarityTable(), UCataclysmEnemyStrength::LoadEnemyArchetypeTable(),
			ACataclysmMinion::LoadTypeTable(), Thrall->ArchetypeRow, Level, AsAMinion);
	Thrall->RewriteCommandedFiguresKeepingHealth(bFigures ? AsAMinion.Health : 0.0f,
												 bFigures ? AsAMinion.AttackDamage : -1.0f,
												 bFigures ? AsAMinion.Armour : -1.0f, Multiplier);
	Mark->LiveLevel = Level;
}

void UCataclysmNecromancerArmy::CriticalFiguresFor(const ACataclysmMinion* Minion, float& OutChance,
												   float& OutMultiplier)
{
	OutChance = 0.0f;
	OutMultiplier = MinionOwnCritMultiplierPercent;
	if (!Minion || !IsValid(Minion->Summoner) || Minion->IsDeployable())
	{
		return;
	}
	const float Share = CommanderStat(Minion->Summoner, CritShareOfYoursPercentStat, Minion->TypeTags);
	const UAbilitySystemComponent* Theirs = UCataclysmTargeting::AbilitySystemOf(Minion->Summoner);
	if (Share <= 0.0f || !Theirs
		|| !Theirs->HasAttributeSetForAttribute(UCataclysmCombatAttributeSet::GetCritChanceAttribute()))
	{
		return;
	}
	OutChance = FMath::Clamp(
		Theirs->GetNumericAttribute(UCataclysmCombatAttributeSet::GetCritChanceAttribute()) * Share / 100.0f, 0.0f, 100.0f);
	OutMultiplier += Theirs->GetNumericAttribute(UCataclysmCombatAttributeSet::GetCritMultiplierAttribute()) * Share / 100.0f;
}

float UCataclysmNecromancerArmy::CriticalFactorForBlow(const ACataclysmMinion* Minion, bool* bOutCritical)
{
	if (bOutCritical)
	{
		*bOutCritical = false;
	}
	float Chance = 0.0f;
	float Multiplier = MinionOwnCritMultiplierPercent;
	CriticalFiguresFor(Minion, Chance, Multiplier);
	return CriticalFactorFrom(Minion, Chance, Multiplier, bOutCritical);
}

float UCataclysmNecromancerArmy::CriticalFactorFrom(const ACataclysmMinion* Minion, float Chance, float Multiplier,
													bool* bOutCritical)
{
	if (bOutCritical)
	{
		*bOutCritical = false;
	}
	if (Chance <= 0.0f || Roll() >= Chance)
	{
		return 1.0f;
	}
	if (bOutCritical)
	{
		*bOutCritical = true;
	}
	UE_LOG(LogCataclysm, Verbose, TEXT("%s struck critically for %.0f%%, at a chance of %.1f%% (Master's Edge)."),
		   *GetNameSafe(Minion), Multiplier, Chance);
	return Multiplier / 100.0f;
}

// ==========================================================================
// Summoning
// ==========================================================================

AActor* UCataclysmNecromancerArmy::MostWoundedPermanentMinion(const AActor* Commander)
{
	AActor* Worst = nullptr;
	float WorstShare = 1.0f;
	for (AActor* Each : UCataclysmCommand::ThingsCommandedBy(Commander))
	{
		const UAbilitySystemComponent* System = UCataclysmTargeting::AbilitySystemOf(Each);
		const float Maximum = MaximumHealthOf(Each);
		if (!IsPermanentMinion(Each) || !System || Maximum <= 0.0f)
		{
			continue;
		}
		// THE LARGEST SHARE OF ITS MAXIMUM MISSING, a judgement: "most wounded" asks how hurt it is, and a share treats a
		// Barrow Guard and a Bone Reaper alike. One at full health is not wounded and is never chosen.
		const float Share = System->GetNumericAttribute(UCataclysmVitalAttributeSet::GetHealthAttribute()) / Maximum;
		if (Share < WorstShare)
		{
			Worst = Each;
			WorstShare = Share;
		}
	}
	return Worst;
}

bool UCataclysmNecromancerArmy::CostsNoFervourForWantOfRoom(const AActor* Commander,
															const UCataclysmGameplayAbility* Skill, float Cost)
{
	const UCataclysmSummonSkill* Summon = Cast<UCataclysmSummonSkill>(Skill);
	const UCataclysmAbilitySystemComponent* Theirs = ArmySystemOf(Commander);
	const UCataclysmClassResourceAttributeSet* Pool =
		Theirs ? Theirs->GetSet<UCataclysmClassResourceAttributeSet>() : nullptr;
	return Summon && Summon->Params.bPermanent && !Summon->Params.bPossess && Pool
		&& Cost > Pool->MaximumClassResourceAsked()
		&& CommanderStat(Commander, ReforgedHealPercentStat,
						 TagsOfARaise(Summon->SkillTags, /*bRaisesPermanent=*/true)) > 0.0f;
}

int32 UCataclysmNecromancerArmy::AfterASummon(AActor* Commander, UCataclysmSummonSkill* Skill, int32 Raised,
											  bool bRefusedForRoom)
{
	if (!IsValid(Commander) || !Skill || !Skill->Params.bPermanent || Skill->Params.bPossess)
	{
		return 0;
	}
	const FGameplayTagContainer Tags = TagsOfARaise(Skill->SkillTags, /*bRaisesPermanent=*/true);

	// BONE LORD: "raise 2 more permanent minions each time they raise any, if your Fervour has room for them". Each
	// through the press's own `SummonOne`, which asks the pool for room and refuses with nothing made.
	int32 More = 0;
	if (Raised > 0)
	{
		const int32 Extra = MorePermanentToRaise(Commander, Skill);
		for (int32 Index = 0; Index < Extra; ++Index)
		{
			if (Skill->SummonOne())
			{
				++More;
			}
		}
		if (More > 0)
		{
			UE_LOG(LogCataclysm, Log, TEXT("BONE LORD: '%s' raised %d more permanent minions for %s."),
				   *Skill->SkillName, More, *GetNameSafe(Commander));
		}
		return More;
	}

	// REFORGED: "With no room for another, it restores 10% per point of the maximum health of your most wounded permanent
	// minion." The use itself is free then (`CostsNoFervourForWantOfRoom`).
	const float Percent = CommanderStat(Commander, ReforgedHealPercentStat, Tags);
	if (bRefusedForRoom && Percent > 0.0f)
	{
		if (AActor* Wounded = MostWoundedPermanentMinion(Commander))
		{
			UAbilitySystemComponent* System = UCataclysmTargeting::AbilitySystemOf(Wounded);
			const float Maximum = MaximumHealthOf(Wounded);
			const float Health = System->GetNumericAttribute(UCataclysmVitalAttributeSet::GetHealthAttribute());
			System->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetHealthAttribute(),
											FMath::Min(Maximum, Health + Maximum * Percent / 100.0f));
			UE_LOG(LogCataclysm, Log, TEXT("REFORGED: '%s' had no room and restored %.0f%% of %s's health instead."),
				   *Skill->SkillName, Percent, *GetNameSafe(Wounded));
		}
	}
	return 0;
}

float UCataclysmNecromancerArmy::ChanceToRaiseASecond(const AActor* Commander, const UCataclysmSummonSkill* Skill)
{
	if (!Commander || !Skill || !Skill->Params.bPermanent || Skill->Params.bPossess)
	{
		return 0.0f;
	}
	return CommanderStat(Commander, RaisesASecondChanceStat, TagsOfARaise(Skill->SkillTags, /*bRaisesPermanent=*/true));
}

ACataclysmMinion* UCataclysmNecromancerArmy::RollToRaiseASecond(AActor* Commander, UCataclysmSummonSkill* Skill,
																 const ACataclysmMinion* Raised)
{
	const float Chance = ChanceToRaiseASecond(Commander, Skill);
	if (!IsValid(Raised) || Chance <= 0.0f || Roll() >= Chance)
	{
		return nullptr;
	}
	// BESIDE IT, a metre to its side, a judgement; and through the replacement path, which asks the pool for room ("if
	// your Fervour has room for it") and is not a press, so the second does not roll again.
	const FVector Beside = Raised->GetActorLocation() + Raised->GetActorRightVector() * SecondRisesBesideCm;
	ACataclysmMinion* Second = Skill->SummonReplacementAt(Beside, /*bBesideAPressedOne=*/true);
	if (Second)
	{
		UE_LOG(LogCataclysm, Log, TEXT("RISE TOGETHER: '%s' raised a second %s beside %s for %s."), *Skill->SkillName,
			   *Second->TypeName, *GetNameSafe(Raised), *GetNameSafe(Commander));
	}
	return Second;
}

int32 UCataclysmNecromancerArmy::MorePermanentToRaise(const AActor* Commander, const UCataclysmSummonSkill* Skill)
{
	if (!Commander || !Skill || !Skill->Params.bPermanent || Skill->Params.bPossess)
	{
		return 0;
	}
	const float More = CommanderStat(Commander, MorePermanentRaisedStat,
									 TagsOfARaise(Skill->SkillTags, /*bRaisesPermanent=*/true));
	return FMath::Max(0, FMath::FloorToInt32(More + 0.001f));
}

// ==========================================================================
// Deaths
// ==========================================================================

void UCataclysmNecromancerArmy::RaiseAtAShareOfItsRow(ACataclysmMinion* Risen, float HealthShare, float DamageShare)
{
	if (!Risen)
	{
		return;
	}
	// THE MAXIMUM FIRST AND THEN THE CURRENT, as `Spawn` writes them.
	if (UAbilitySystemComponent* System = UCataclysmTargeting::AbilitySystemOf(Risen))
	{
		if (HealthShare > 0.0f && !FMath::IsNearlyEqual(HealthShare, 1.0f))
		{
			const float Health = FMath::Max(1.0f, MaximumHealthOf(Risen) * HealthShare);
			System->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetMaxHealthAttribute(), Health);
			System->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetHealthAttribute(), Health);
		}
	}
	if (DamageShare >= 0.0f)
	{
		Risen->OwnDamagePerHit *= DamageShare;
	}
	// AND THE SHARES KEPT, so a later change to its row's figures reaches it at the share it was raised with; times what it
	// already had, as the two figures above are.
	if (UCataclysmArmyMark* Shares = UCataclysmArmyMark::On(Risen))
	{
		Shares->HealthShare *= HealthShare > 0.0f ? HealthShare : 1.0f;
		Shares->DamageShare *= DamageShare >= 0.0f ? DamageShare : 1.0f;
	}
}

ACataclysmMinion* UCataclysmNecromancerArmy::RaiseHusk(AActor* Commander, const FVector& Where, float HealthShare,
													   float DamageShare, bool bTaunts, const TCHAR* Why)
{
	if (!IsValid(Commander) || UCataclysmSkillEffects::IsDead(Commander))
	{
		return nullptr;
	}

	// SHALLOW GRAVES' HUSK, EVERY FIGURE OF IT, as Death Rattle's is.
	FCataclysmWeaponSkill Row;
	if (!UCataclysmRisingCurse::FindTheRowThatRaises(TEXT("Death"), TEXT("Husk"), Row))
	{
		UE_LOG(LogCataclysm, Warning, TEXT("%s: no Death Summon row raises a Husk with a Duration, so nothing rose."), Why);
		return nullptr;
	}

	// THE POOL MUST HOLD ITS RESERVE (issue #2787): "if your Fervour has room for it".
	const float Reserve = UCataclysmCommand::ReserveFor(Commander, Row.Params.FervourReserve, Row.Tags);
	if (!UCataclysmCommand::HasRoomToReserve(Commander, Reserve))
	{
		UE_LOG(LogCataclysm, Verbose, TEXT("%s: %s's pool has no room for a husk reserving %.0f Fervour."), Why,
			   *GetNameSafe(Commander), Reserve);
		return nullptr;
	}

	// FOR THE ROW'S SECONDS AS THE COMMANDER'S ROWS CHANGE THEM (issue #3098).
	ACataclysmMinion* Risen = ACataclysmMinion::Spawn(
		Commander, Where, UCataclysmShapeParamRows::SummonDurationFor(Row.Params.Duration, Row.Tags, Commander),
		Row.Params.bBurns, TEXT("Husk"));
	if (!Risen)
	{
		return nullptr;
	}

	Risen->RecordExplosionRadius(Row.Params.RadiusCm);
	Risen->HasRisen();
	if (UCataclysmArmyMark* Mark = UCataclysmArmyMark::On(Risen))
	{
		Mark->bRaisedFromTheDead = true;
	}

	// ITS SHARE OF A HUSK'S HEALTH AND BLOW.
	RaiseAtAShareOfItsRow(Risen, HealthShare, DamageShare);

	UCataclysmCommand::HoldReserve(Commander, Risen, Reserve);
	if (bTaunts && Row.Params.bTaunts)
	{
		Risen->BeginTaunting(Row.Params.RadiusCm, ACataclysmMinion::RowTauntEverySeconds);
	}
	UE_LOG(LogCataclysm, Display, TEXT("%s: a husk rose for %s, lasting %.1f s and reserving %.0f Fervour."), Why,
		   *GetNameSafe(Commander), Row.Params.Duration, Reserve);
	return Risen;
}

bool UCataclysmNecromancerArmy::AnotherDiesFor(AActor* Dying)
{
	const AActor* Commander = UCataclysmCommand::CommanderOf(Dying);
	UAbilitySystemComponent* Its = UCataclysmTargeting::AbilitySystemOf(Dying);
	const float Percent = Commander && Its && IsPermanentMinion(Dying)
		? CommanderStat(Commander, AnotherDiesForAPermanentOneStat, FGameplayTagContainer())
		: 0.0f;
	if (Percent <= 0.0f)
	{
		return false;
	}

	// THE NEAREST TO THE ONE DYING, not to the commander, whose own list is in the order of ITS distances.
	ACataclysmMinion* Instead = nullptr;
	float Nearest = AnotherDiesReachCm;
	for (AActor* Each : UCataclysmCommand::ThingsCommandedBy(Commander))
	{
		ACataclysmMinion* Minion = Cast<ACataclysmMinion>(Each);
		// A LIFESPAN OF NOUGHT NEVER EXPIRES: that is a permanent minion's and a giant's. AND NOT ONE GOING OFF OR AT NOUGHT
		// ALREADY, whose own end is under way.
		if (!Minion || Minion == Dying || IsAMachine(Minion) || Minion->GetLifeSpan() <= 0.0f
			|| UCataclysmBoneGiants::IsAGiant(Minion) || Minion->bGoingOff)
		{
			continue;
		}
		const UAbilitySystemComponent* Theirs = UCataclysmTargeting::AbilitySystemOf(Minion);
		const float Away = FVector::Dist(Minion->GetActorLocation(), Dying->GetActorLocation());
		if (Theirs && Theirs->GetNumericAttribute(UCataclysmVitalAttributeSet::GetHealthAttribute()) > 0.0f
			&& Away <= Nearest && (!Instead || Away < Nearest))
		{
			Instead = Minion;
			Nearest = Away;
		}
	}
	UCataclysmAbilitySystemComponent* Theirs =
		Cast<UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(Instead));
	if (!Theirs)
	{
		return false;
	}

	// THE ONE THAT STAYS IS RESTORED FIRST, so nothing the other's death sets off finds it at nought.
	const float Restored = MaximumHealthOf(Dying) * FMath::Min(Percent, 100.0f) / 100.0f;
	Its->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetHealthAttribute(), Restored);
	UE_LOG(LogCataclysm, Log, TEXT("GRAVE PACT: a %s %.1f m away dies in place of %s, which is restored to %.0f health."),
		   *Instead->TypeName, Nearest / 100.0f, *GetNameSafe(Dying), Restored);

	// AND THE OTHER DIES AS ANY DEATH DOES, KILLED BY NOBODY: a death written to health names whoever last struck the
	// dying creature, however long ago, so its record is emptied first, as Sacrificial Ward's is.
	Theirs->RecordLastBlow(FCataclysmLastBlow());
	Theirs->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetHealthAttribute(), 0.0f);
	return true;
}

int32 UCataclysmNecromancerArmy::FollowerDied(AActor* Follower, AActor* Commander)
{
	if (!IsValid(Follower) || !IsValid(Commander) || IsAMachine(Follower))
	{
		return NothingRose;
	}
	const FVector Where = Follower->GetActorLocation();
	const FGameplayTagContainer Tags = TagsOfFollower(Follower);

	// SECOND DEATH: "When one of your minions that was not raised from the dead dies, such as a thrall, an imp or a minion
	// an item gives you, it rises where it fell as a husk that lasts 8 seconds, as large as it was." AS LARGE AS IT WAS
	// is its maximum health and its blow, a judgement: a husk is a body, and its body is the one that fell. A husk is
	// raised from the dead, so one that rose this way does not rise again.
	if (!RoseFromTheDead(Follower)
		&& CommanderStat(Commander, DeathRisesAsHuskStat, FGameplayTagContainer()) > 0.0f)
	{
		const float Health = MaximumHealthOf(Follower);
		const ACataclysmMinion* Minion = Cast<ACataclysmMinion>(Follower);
		const UAbilitySystemComponent* Its = UCataclysmTargeting::AbilitySystemOf(Follower);
		const float Blow = Minion
			? Minion->OwnDamagePerHit
			: (Its && Its->HasAttributeSetForAttribute(UCataclysmCombatAttributeSet::GetAttackDamageAttribute())
				   ? Its->GetNumericAttribute(UCataclysmCombatAttributeSet::GetAttackDamageAttribute())
				   : 0.0f);
		if (ACataclysmMinion* Husk = RaiseHusk(Commander, Where, 1.0f, -1.0f, /*bTaunts=*/true, TEXT("SECOND DEATH")))
		{
			UAbilitySystemComponent* System = UCataclysmTargeting::AbilitySystemOf(Husk);
			if (System && Health > 0.0f)
			{
				System->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetMaxHealthAttribute(), Health);
				System->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetHealthAttribute(), Health);
			}
			if (Blow > 0.0f)
			{
				Husk->OwnDamagePerHit = Blow;
			}
			// A COPY OF THE DEAD FOLLOWER'S FIGURES, NOT A HUSK ROW'S, so they do not follow the husk row live.
			StopFollowingTheRow(Husk);
			Husk->SetActorScale3D(Follower->GetActorScale3D());
			return RoseAsAHusk;
		}
		return NothingRose;
	}

	// WILL NOT STAY DOWN: "Each of your permanent minions that dies has a 4% chance per point to rise again where it fell 3
	// seconds later, if your Fervour has room for it." A RAISED ONE, made again by the skill that made it, which asks the
	// pool then; a thrall is a creature that was taken rather than raised, and is not made again, a judgement.
	const ACataclysmMinion* Minion = Cast<ACataclysmMinion>(Follower);
	if (!Minion || !Minion->TypeTags.HasTagExact(PermanentTag()) || !Minion->SummonedBy.IsValid())
	{
		return NothingRose;
	}
	const float Chance = CommanderStat(Commander, RisesAgainChanceStat, Tags);
	if (Chance <= 0.0f || Roll() >= Chance)
	{
		return NothingRose;
	}
	UWorld* World = Follower->GetWorld();
	if (!World)
	{
		return NothingRose;
	}
	const TWeakObjectPtr<UCataclysmSummonSkill> Skill = Minion->SummonedBy;
	const TWeakObjectPtr<AActor> WeakCommander(Commander);
	FTimerHandle Handle;
	World->GetTimerManager().SetTimer(Handle, FTimerDelegate::CreateLambda([Skill, WeakCommander, Where]()
	{
		AActor* Raiser = WeakCommander.Get();
		if (Skill.IsValid() && IsValid(Raiser) && !UCataclysmSkillEffects::IsDead(Raiser))
		{
			if (ACataclysmMinion* Again = Skill->SummonReplacementAt(Where))
			{
				UE_LOG(LogCataclysm, Log, TEXT("WILL NOT STAY DOWN: %s rose again for %s."), *GetNameSafe(Again),
					   *GetNameSafe(Raiser));
			}
		}
	}), RisesAgainAfterSeconds, /*bLoop=*/false);
	return RisesAgainSoon;
}

ACataclysmMinion* UCataclysmNecromancerArmy::EnemyDied(AActor* Dying)
{
	const UCataclysmAbilitySystemComponent* Its = ArmySystemOf(Dying);
	if (!Its || !Its->GetLastBlow().IsOnRecord() || UCataclysmCommand::CommanderOf(Dying))
	{
		// No blow on record, or the dying one is somebody's follower and no enemy.
		return nullptr;
	}

	// WHO KILLED IT: the follower that dealt the last blow, or the attacker it is credited to.
	const FCataclysmLastBlow& Last = Its->GetLastBlow();
	AActor* Killer = Last.DealtBy.IsValid() ? Last.DealtBy.Get() : Last.Attacker.Get();
	if (!IsValid(Killer))
	{
		return nullptr;
	}
	AActor* Commander = UCataclysmCommand::CommanderOf(Killer);
	const bool bByAFollower = Commander != nullptr;
	if (!Commander)
	{
		Commander = Killer;
	}
	// THE SIDES COMPARED DIRECTLY, as `CataclysmKillFervour.cpp` and `CataclysmRisenImps.cpp` compare them: the enemy is
	// already marked dead when `HandleDeath` calls here, and `UCataclysmTargeting::IsHostileTo` answers false for any dead
	// actor, so this returned before every roll. Window dfb-w1 found it (Harvest of the Host, The Restless Dead).
	if (UCataclysmTeams::AttitudeBetween(Commander, Dying) != ETeamAttitude::Hostile)
	{
		return nullptr;
	}
	const FVector Where = Dying->GetActorLocation();

	// CARRION HOST AND HARVEST OF THE HOST: an enemy a permanent minion kills rises as a husk, at the row's chance.
	if (bByAFollower && IsPermanentMinion(Killer))
	{
		const float Chance = CommanderStat(Commander, PermanentKillRisesAsHuskChanceStat, FGameplayTagContainer());
		if (Chance > 0.0f && Roll() < Chance)
		{
			if (ACataclysmMinion* Husk = RaiseHusk(Commander, Where, 1.0f, 1.0f, /*bTaunts=*/true, TEXT("CARRION HOST")))
			{
				return Husk;
			}
		}
	}

	// THE RESTLESS DEAD: "Enemies you or your minions kill have a chance to rise on their own as weak skeletons for 8
	// seconds, each with a quarter of a husk's health and damage. Each reserves 3 Fervour." A HUSK'S BODY AT A QUARTER, A
	// JUDGEMENT: there is no skeleton type row, and the husk is the figure the sentence measures it by. It does not taunt:
	// turning enemies on itself is the husk's own rule.
	const float Chance = CommanderStat(Commander, KillRisesAsSkeletonChanceStat, FGameplayTagContainer());
	if (Chance > 0.0f && Roll() < Chance)
	{
		return RaiseHusk(Commander, Where, SkeletonShareOfAHusk, SkeletonShareOfAHusk, /*bTaunts=*/false,
						 TEXT("THE RESTLESS DEAD"));
	}
	return nullptr;
}

ACataclysmMinion* UCataclysmNecromancerArmy::RaiseLichHusk(AActor* Player, const FVector& Aim, bool bBasicAttack)
{
	const UCataclysmAbilitySystemComponent* Theirs = ArmySystemOf(Player);
	if (bBasicAttack || !Theirs)
	{
		return nullptr;
	}
	const float Seconds = Theirs->StatForSkill(FName(SkillsRaiseHusksSecondsStat), FGameplayTagContainer(), 0.0f);
	const float Since = Theirs->SecondsSinceClassResourceFull();
	if (Seconds <= 0.0f || Since < 0.0f || Since > Seconds)
	{
		return nullptr;
	}
	// WHERE IT LANDS: the point the skill was aimed at, a judgement; at the player's feet for a skill aimed nowhere.
	const FVector Where = Aim.IsNearlyZero() ? Player->GetActorLocation() : Aim;
	return RaiseHusk(Player, Where, 1.0f, 1.0f, /*bTaunts=*/true, TEXT("LICH FORM"));
}

// ==========================================================================
// Grave Swap
// ==========================================================================

bool UCataclysmNecromancerArmy::ChooseGraveSwapPartner(AActor* Self, const FVector& Aim, float RangeCm,
													   AActor*& OutPartner, FVector& OutSelfTo, FVector& OutPartnerTo)
{
	OutPartner = nullptr;
	UWorld* World = Self ? Self->GetWorld() : nullptr;
	UPrimitiveComponent* SelfBody = Self ? Cast<UPrimitiveComponent>(Self->GetRootComponent()) : nullptr;
	if (!World || !SelfBody || CommanderStat(Self, MovementSwapsWithMinionStat, FGameplayTagContainer()) <= 0.0f)
	{
		return false;
	}

	// THE MINIONS NEAREST THE AIMED POINT FIRST, within the skill's own range and in sight, as Vesselstep's are.
	TArray<AActor*> Candidates;
	for (AActor* Each : UCataclysmCommand::ThingsCommandedInSightOf(Self, RangeCm))
	{
		if (!IsAMachine(Each) && FVector::Dist2D(Each->GetActorLocation(), Aim) <= GraveSwapAimToleranceCm)
		{
			Candidates.Add(Each);
		}
	}
	Candidates.Sort([&Aim](const AActor& A, const AActor& B)
	{
		return FVector::DistSquared2D(A.GetActorLocation(), Aim) < FVector::DistSquared2D(B.GetActorLocation(), Aim);
	});

	const FVector Here = Self->GetActorLocation();
	for (AActor* Partner : Candidates)
	{
		UPrimitiveComponent* PartnerBody = Cast<UPrimitiveComponent>(Partner->GetRootComponent());
		if (!PartnerBody)
		{
			continue;
		}
		// EACH ONE'S FEET WHERE THE OTHER'S WERE, as Vesselstep's trade (`UCataclysmMovementSkill::ChooseTradePartner`).
		const FVector There = Partner->GetActorLocation();
		const double SelfHalf = SelfBody->GetCollisionShape().GetExtent().Z;
		const double PartnerHalf = PartnerBody->GetCollisionShape().GetExtent().Z;
		FVector SelfTo(There.X, There.Y, There.Z - PartnerHalf + SelfHalf);
		FVector PartnerTo(Here.X, Here.Y, Here.Z - SelfHalf + PartnerHalf);

		const bool bSelfIgnoredIt = SelfBody->GetMoveIgnoreActors().Contains(Partner);
		const bool bItIgnoredSelf = PartnerBody->GetMoveIgnoreActors().Contains(Self);
		SelfBody->IgnoreActorWhenMoving(Partner, true);
		PartnerBody->IgnoreActorWhenMoving(Self, true);
		const bool bBothFit = World->FindTeleportSpot(Self, SelfTo, Self->GetActorRotation())
			&& World->FindTeleportSpot(Partner, PartnerTo, Partner->GetActorRotation());
		if (!bSelfIgnoredIt)
		{
			SelfBody->IgnoreActorWhenMoving(Partner, false);
		}
		if (!bItIgnoredSelf)
		{
			PartnerBody->IgnoreActorWhenMoving(Self, false);
		}
		if (bBothFit)
		{
			OutPartner = Partner;
			OutSelfTo = SelfTo;
			OutPartnerTo = PartnerTo;
			return true;
		}
	}
	return false;
}

// ==========================================================================
// Shared Flesh
// ==========================================================================

float UCataclysmNecromancerArmy::SplitWithMinions(const UAbilitySystemComponent* Defender, AActor* Attacker,
												  float Damage, bool bIsDamageOverTime)
{
	const UCataclysmAbilitySystemComponent* Theirs = Cast<UCataclysmAbilitySystemComponent>(Defender);
	AActor* Self = Theirs ? Theirs->GetAvatarActor() : nullptr;
	// A HIT AND NEVER A TICK, a judgement on the genre's shape: Path of Exile 2's Romira's Requital and Diablo III's Life
	// Link share hits only, and a tick split among an army would be dozens of blows a second.
	if (!Self || !Attacker || Damage <= 0.0f || bIsDamageOverTime
		|| Theirs->StatForSkill(FName(DamageSplitWithMinionsStat), FGameplayTagContainer(), 0.0f) <= 0.0f)
	{
		return Damage;
	}

	// EVERY LIVING MINION, WHEREVER IT STANDS, AND NO PLACED MACHINE: "your minions", with no distance, as Bound Bones
	// counts them. A thrall is one (ruled 2026-09-16).
	TArray<AActor*> Sharing = MinionsOf(Self);
	Sharing.Remove(Attacker);
	if (Sharing.IsEmpty())
	{
		return Damage;
	}

	// SPLIT EVENLY, the defender one part among them. Each minion's part is sent from the attacker and meets its own
	// defences, as Interpose's whole hit does; it cannot be evaded, since the hit already reached its defender, and is
	// not retaliated against. A minion can die of its part; what it could not take is not passed back.
	const float Part = Damage / static_cast<float>(Sharing.Num() + 1);
	for (AActor* Each : Sharing)
	{
		UCataclysmSkillEffects::ApplyDirectDamage(Attacker, Each, Part, SentOn());
	}
	return Part;
}

// ==========================================================================
// Strength in Numbers
// ==========================================================================

void UCataclysmNecromancerArmy::NoteYourHit(AActor* Commander, AActor* Struck)
{
	UCataclysmAbilitySystemComponent* Theirs =
		Cast<UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(Commander));
	const UWorld* World = Theirs ? Commander->GetWorld() : nullptr;
	if (!World || CommanderStat(Commander, StrikesWhatYouHitPercentStat, FGameplayTagContainer()) <= 0.0f
		|| !UCataclysmTargeting::IsHostileTo(Struck, Commander))
	{
		return;
	}
	Theirs->StruckForItsMinions.AddUnique(Struck);
	World->GetTimerManager().SetTimerForNextTick(
		FTimerDelegate::CreateWeakLambda(Commander, [Commander]() { StrikeWithYou(Commander); }));
}

void UCataclysmNecromancerArmy::StrikeWithYou(AActor* Commander)
{
	UCataclysmAbilitySystemComponent* Theirs =
		Cast<UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(Commander));
	const UWorld* World = Theirs ? Commander->GetWorld() : nullptr;
	if (!World || Theirs->StruckForItsMinions.IsEmpty())
	{
		return;
	}
	const TArray<TWeakObjectPtr<AActor>> Struck = MoveTemp(Theirs->StruckForItsMinions);
	Theirs->StruckForItsMinions.Reset();
	const float Share = CommanderStat(Commander, StrikesWhatYouHitPercentStat, FGameplayTagContainer()) / 100.0f;
	if (Share <= 0.0f)
	{
		return;
	}

	for (AActor* Each : MinionsOf(Commander))
	{
		// ABLE TO, as `UCataclysmSkillTemplate::OrderEveryCommandedStrikeOn` asks a creature it orders.
		UCataclysmArmyMark* Mark = UCataclysmArmyMark::On(Each);
		const ACataclysmMinion* const Summoned = Cast<ACataclysmMinion>(Each);
		FVector FleeSource;
		if (!Mark || !HasRested(World, Mark->StruckWithYouAtSeconds, OneStrikesWithYouEverySeconds)
			|| UCataclysmSkillEffects::IsDead(Each) || UCataclysmSkillEffects::CannotAct(Each)
			|| UCataclysmFear::FleeSourceOf(Each, FleeSource) || (Summoned && Summoned->IsStillRising()))
		{
			continue;
		}
		AActor* Nearest = nullptr;
		double NearestSquared = FMath::Square(StrikesWithYouReachCm);
		for (const TWeakObjectPtr<AActor>& One : Struck)
		{
			AActor* Enemy = One.Get();
			const double Squared =
				Enemy ? FVector::DistSquared(Enemy->GetActorLocation(), Each->GetActorLocation()) : MAX_dbl;
			if (Squared <= NearestSquared && !UCataclysmSkillEffects::IsDead(Enemy))
			{
				Nearest = Enemy;
				NearestSquared = Squared;
			}
		}
		if (!Nearest)
		{
			continue;
		}

		// ITS BLOW, NOT ITS ATTACK: a Living Bomb's attack is its detonation, and a thrall's waits for a swing.
		Mark->StruckWithYouAtSeconds = World->GetTimeSeconds();
		if (ACataclysmMinion* Minion = Cast<ACataclysmMinion>(Each))
		{
			TGuardValue<bool> WithYou(Minion->bStrikingWithItsSummoner, true);
			Minion->DeliverBlowTo(Nearest, Share);
		}
		else if (Each->IsA<ACataclysmEnemyCharacter>())
		{
			FCataclysmHitDelivery WithYou;
			WithYou.bIsAStrikeWithTheSummoner = true;
			UCataclysmSkillEffects::ApplyHit(Each, Nearest, ACataclysmEnemyCharacter::AttackPercentOfOwnDamage * Share,
											 UCataclysmSkillShapes::TagsFromCell(ACataclysmEnemyCharacter::BasicAttackTags),
											 WithYou);
		}
	}
}

// ==========================================================================
// Bone Armour
// ==========================================================================

float UCataclysmNecromancerArmy::LeftAfterAMinionTakes(const UAbilitySystemComponent* Defender, AActor* Attacker,
													   float Damage)
{
	AActor* Self = Defender ? Defender->GetAvatarActor() : nullptr;
	const UWorld* World = Self ? Self->GetWorld() : nullptr;
	UCataclysmAbilitySystemComponent* Theirs =
		Cast<UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(Self));
	if (!World || !Theirs || !Attacker || Damage <= 0.0f)
	{
		return Damage;
	}
	const float Percent = CommanderStat(Self, TakesHitsAbovePercentStat, FGameplayTagContainer());
	if (Percent <= 0.0f || Damage <= MaximumHealthOf(Self) * Percent / 100.0f)
	{
		return Damage;
	}

	if (!HasRested(World, Theirs->MinionTookAHitAtSeconds, AllTakeAHitEverySeconds))
	{
		return Damage;
	}
	for (AActor* Each : MinionsOf(Self, TakesAHitReachCm))
	{
		UCataclysmArmyMark* Mark = Each != Attacker ? UCataclysmArmyMark::On(Each) : nullptr;
		if (Mark && HasRested(World, Mark->TookAHitAtSeconds, OneTakesAHitEverySeconds))
		{
			Mark->TookAHitAtSeconds = World->GetTimeSeconds();
			Theirs->MinionTookAHitAtSeconds = Mark->TookAHitAtSeconds;
			UE_LOG(LogCataclysm, Log, TEXT("TAKEN FOR YOU: %s takes a hit of %.0f for %s."), *Each->GetName(), Damage,
				   *Self->GetName());
			UCataclysmSkillEffects::ApplyDirectDamage(Attacker, Each, Damage, SentOn());
			return 0.0f;
		}
	}
	return Damage;
}

// ==========================================================================
// Bound Bones
// ==========================================================================

float UCataclysmNecromancerArmy::OwnPartOfADividedHit(AActor* Struck, AActor* Attacker, float Damage)
{
	AActor* Commander = UCataclysmCommand::CommanderOf(Struck);
	UCataclysmAbilitySystemComponent* Theirs =
		Commander ? Cast<UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(Commander)) : nullptr;
	const UWorld* World = Theirs ? Struck->GetWorld() : nullptr;
	const float Own = MaximumHealthOf(Struck);
	if (!World || Damage <= 0.0f || Own <= 0.0f || IsAMachine(Struck)
		|| CommanderStat(Commander, HitsDividedStat, FGameplayTagContainer()) <= 0.0f)
	{
		return Damage;
	}

	// THE SAME SHARE OF EVERY MINION'S MAXIMUM HEALTH: the hit, no larger than the struck one's, over the army's.
	float Whole = 0.0f;
	for (const AActor* Each : MinionsOf(Commander))
	{
		Whole += MaximumHealthOf(Each);
	}
	const float Share = FMath::Min(Damage, Own) / FMath::Max(Whole, Own);

	// THE OTHERS' PARTS WITH THE FRAME'S OTHER HITS. A timer for each hit: the first to run sends all, and no timer that
	// was lost with its world leaves a hit waiting for good.
	Theirs->DividedHits.Add({Attacker, Struck, Share});
	World->GetTimerManager().SetTimerForNextTick(
		FTimerDelegate::CreateWeakLambda(Commander, [Commander]() { SendDividedHits(Commander); }));
	return Share * Own;
}

void UCataclysmNecromancerArmy::SendDividedHits(AActor* Commander)
{
	UCataclysmAbilitySystemComponent* Theirs =
		Cast<UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(Commander));
	if (!Theirs || Theirs->DividedHits.IsEmpty())
	{
		return;
	}
	// TAKEN OFF FIRST: a part can kill, and what that death sets off can strike another minion.
	const TArray<UCataclysmAbilitySystemComponent::FDividedHit> Hits = MoveTemp(Theirs->DividedHits);
	Theirs->DividedHits.Reset();
	TArray<TWeakObjectPtr<AActor>> Attackers;
	for (const UCataclysmAbilitySystemComponent::FDividedHit& Hit : Hits)
	{
		Attackers.AddUnique(Hit.Attacker);
	}

	// THE HIT'S DAMAGE IS DIVIDED AND NOTHING ELSE OF IT, so what a creature's hits also lay stays with the one it struck.
	FCataclysmHitDelivery Part = SentOn();
	Part.bIsAPartOfADividedHit = true;
	Part.bAppliesNoOnHitModifiers = true;
	for (AActor* Each : MinionsOf(Commander))
	{
		for (const TWeakObjectPtr<AActor>& Attacker : Attackers)
		{
			float Share = 0.0f;
			for (const UCataclysmAbilitySystemComponent::FDividedHit& Hit : Hits)
			{
				Share += Hit.Attacker == Attacker && Hit.Struck != Each ? Hit.Share : 0.0f;
			}
			if (Share > 0.0f && IsValid(Each) && !UCataclysmSkillEffects::IsDead(Each))
			{
				// FROM THE MINION ITSELF WHEN ITS ATTACKER HAS LEFT THE WORLD, a creature that went off with its blow: a hit
				// needs somebody to deal it.
				UCataclysmSkillEffects::ApplyDirectDamage(Attacker.IsValid() ? Attacker.Get() : Each, Each,
														  Share * MaximumHealthOf(Each), Part);
			}
		}
	}
}

// ==========================================================================
// Gathering Dark
// ==========================================================================

AActor* UCataclysmNecromancerArmy::MinionASkillStartsFrom(AActor* User, const FGameplayTagContainer& SkillTags,
														  const FVector& Aim)
{
	const float ReachCm = User ? CommanderStat(User, SkillStartsFromMinionMetresStat, SkillTags) * 100.0f : 0.0f;
	if (ReachCm <= 0.0f)
	{
		return nullptr;
	}
	AActor* Nearest = nullptr;
	double NearestCm = FVector::DistSquared2D(User->GetActorLocation(), Aim);
	for (AActor* Each : MinionsOf(User, ReachCm))
	{
		const double Cm = FVector::DistSquared2D(Each->GetActorLocation(), Aim);
		if (Cm < NearestCm)
		{
			NearestCm = Cm;
			Nearest = Each;
		}
	}
	return Nearest;
}

// ==========================================================================
// Chance
// ==========================================================================

float UCataclysmNecromancerArmy::Roll()
{
	const float Pinned = CVarNecromancerArmyRoll.GetValueOnAnyThread();
	return Pinned >= 0.0f ? Pinned : FMath::FRandRange(0.0f, 100.0f);
}
