// Copyright Stephen Dubois. All Rights Reserved.

#include "AbilitySystem/CataclysmAilments.h"
#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmChanceRolls.h"
#include "AbilitySystem/CataclysmCombatEvents.h"
#include "AbilitySystem/CataclysmCommand.h"
#include "AbilitySystem/CataclysmCombatAttributeSet.h"
#include "AbilitySystem/CataclysmDamageCalculation.h"
#include "AbilitySystem/CataclysmGameplayAbility.h"
#include "AbilitySystem/CataclysmMadness.h"
#include "AbilitySystem/CataclysmMadnessSpread.h"
#include "AbilitySystem/CataclysmMinion.h"
#include "AbilitySystem/CataclysmMovement.h"
#include "AbilitySystem/CataclysmNeighbours.h"
#include "AbilitySystem/CataclysmRuntimeEffect.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmSkillTemplate.h"
#include "AbilitySystem/CataclysmTargeting.h"
#include "AbilitySystem/CataclysmTeams.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "AbilitySystemComponent.h"
#include "Cataclysm.h"
#include "Character/CataclysmSkillLevels.h"
#include "GameplayEffect.h"
#include "GameplayTagsManager.h"
#include "HAL/IConsoleManager.h"

/**
 * Forces the roll for every chance to apply an ailment, so it can be watched.
 * Issue #899.
 *
 * THE SAME SHAPE AS `Cataclysm.CritRoll` IN CataclysmVitalAttributeSet.cpp, and
 * for the same reason: a test asserting that a blow did or did not apply an
 * ailment would otherwise pass some of the time and fail the rest.
 *
 * -1, the default, rolls normally. 0 applies every ailment a blow carries any
 * chance of, because every chance above zero beats it. 100 applies no ailment
 * whose chance is below 100, because the comparison is strictly less than.
 *
 * A CHANCE OF 100 OR MORE IS NOT COMPARED WITH THE ROLL, so it applies whatever
 * value is pinned here, 100 included. Issue #2201. Until then this comment said
 * that 100 applies none, and a blow whose chance was 100 applied nothing at a
 * roll of exactly 100.
 *
 * ONE ROLL PER AILMENT, and the pin sets every one of them. A blunt weapon's
 * own chance to stun is among them, since it joined the chance to stun from gear
 * in one pool. Issue #1034 says that stun rule had no test because its roll
 * could not be pinned.
 */
static TAutoConsoleVariable<float> CVarAilmentRoll(
	TEXT("Cataclysm.AilmentRoll"),
	-1.0f,
	TEXT("Pins the roll for every chance to apply an ailment, 0-100. -1 rolls "
		 "normally. 0 applies every ailment a blow has any chance of; 100 applies "
		 "only an ailment whose chance is 100 or more."),
	ECVF_Default);

/**
 * Pins which ailment an enchantment row's random damage over time applies, by
 * its place in `UCataclysmAilments::RandomDamageOverTimePool`. Issue #1833 group
 * D. -1, the default, picks each equally likely; a test pins it so it can say
 * which ailment it expects.
 */
static TAutoConsoleVariable<int32> CVarRandomDotPick(
	TEXT("Cataclysm.RandomDotPick"),
	-1,
	TEXT("Pins the ailment a random damage over time applies, by its place in "
		 "the pool: 0 Bleed, 1 Poison, 2 Disease, 3 Necrosis, 4 Burn. -1 picks "
		 "at random."),
	ECVF_Default);

/**
 * Pins which debuff an enchantment row's random debuff applies, by its place in
 * `UCataclysmAilments::RandomDebuffPool`. Issue #1833 group E part 1. -1, the
 * default, picks each equally likely; a test pins it so it can say which debuff
 * it expects.
 */
static TAutoConsoleVariable<int32> CVarRandomDebuffPick(
	TEXT("Cataclysm.RandomDebuffPick"),
	-1,
	TEXT("Pins the debuff a random debuff applies, by its place in the pool: "
		 "0 Madness, 1 Cripple, 2 Weaken, 3 Shred, 4 Stun. -1 picks at random."),
	ECVF_Default);

namespace
{
	using Combat = UCataclysmCombatAttributeSet;
	using Vital = UCataclysmVitalAttributeSet;
	using EShape = ECataclysmAilmentShape;

	/**
	 * Every ailment, in the order `AILMENT_AFFIXES` lists them in
	 * `sim/cataclysm_sim/affixes.py`, so the two can be read side by side.
	 *
	 * THE TAGS ARE THE ONES THE REST OF THE GAME ALREADY READS. A damage over
	 * time effect grants a `Keyword.DoT.*` tag, which `UCataclysmDebuffs`
	 * counts. A named effect grants a `Status.Debuff.*` tag: `UCataclysmTeams`
	 * reads Madness's, and an enemy's speed reads Cripple's (issue #1152).
	 */
	const FCataclysmAilmentKind EveryKind[] = {
		{TEXT("Bleed"), TEXT("bleed_chance"),
		 TEXT("Cataclysm.AilmentChance.Bleed"),
		 TEXT("DoT_Bleed"), TEXT("Keyword.DoT.Bleed"),
		 &Combat::GetBleedChanceAttribute, nullptr, nullptr, EShape::DamageOverTime},
		{TEXT("Poison"), TEXT("poison_chance"),
		 TEXT("Cataclysm.AilmentChance.Poison"),
		 TEXT("DoT_Poison"), TEXT("Keyword.DoT.Poison"),
		 &Combat::GetPoisonChanceAttribute, nullptr, nullptr, EShape::DamageOverTime},
		{TEXT("Disease"), TEXT("disease_chance"),
		 TEXT("Cataclysm.AilmentChance.Disease"),
		 TEXT("DoT_Disease"), TEXT("Keyword.DoT.Disease"),
		 &Combat::GetDiseaseChanceAttribute, nullptr, nullptr, EShape::DamageOverTime},
		{TEXT("Void Splinter"), TEXT("void_splinter_chance"),
		 TEXT("Cataclysm.AilmentChance.VoidSplinter"),
		 TEXT("DoT_Void_Splinter"), TEXT("Keyword.DoT.VoidSplinter"),
		 &Combat::GetVoidSplinterChanceAttribute, nullptr, nullptr, EShape::ShareOfCurrentHealth},
		{TEXT("Necrosis"), TEXT("necrosis_chance"),
		 TEXT("Cataclysm.AilmentChance.Necrosis"),
		 TEXT("DoT_Necrosis"), TEXT("Keyword.DoT.Necrosis"),
		 &Combat::GetNecrosisChanceAttribute, nullptr, nullptr, EShape::DamageOverTime},
		{TEXT("Burn"), TEXT("burn_chance"),
		 TEXT("Cataclysm.AilmentChance.Burn"),
		 TEXT("DoT_Burn"), TEXT("Keyword.DoT.Burn"),
		 &Combat::GetBurnChanceAttribute, nullptr, nullptr, EShape::DamageOverTime},
		{TEXT("Madness"), TEXT("madness_chance"),
		 TEXT("Cataclysm.AilmentChance.Madness"),
		 TEXT("Debuff_Madness"), TEXT("Status.Debuff.Madness"),
		 &Combat::GetMadnessChanceAttribute, nullptr, nullptr, EShape::AtItsRowsDuration},
		{TEXT("Cripple"), TEXT("cripple_chance"),
		 TEXT("Cataclysm.AilmentChance.Cripple"),
		 TEXT("Debuff_Cripple"), TEXT("Status.Debuff.Cripple"),
		 &Combat::GetCrippleChanceAttribute,
		 TEXT("cripple_magnitude"),
		 &Combat::GetCrippleMagnitudeAttribute,
		 EShape::StrongerThenLongerWithMagnitude},
		{TEXT("Weaken"), TEXT("weaken_chance"),
		 TEXT("Cataclysm.AilmentChance.Weaken"),
		 TEXT("Debuff_Weaken"), TEXT("Status.Debuff.Weaken"),
		 &Combat::GetWeakenChanceAttribute,
		 TEXT("weaken_magnitude"),
		 &Combat::GetWeakenMagnitudeAttribute, EShape::StrongerThenLongerOnAStat},
		{TEXT("Shred"), TEXT("shred_chance"),
		 TEXT("Cataclysm.AilmentChance.Shred"),
		 TEXT("Debuff_Shred"), TEXT("Status.Debuff.Shred"),
		 &Combat::GetShredChanceAttribute, nullptr, nullptr, EShape::StrongerWithMagnitude},
		{TEXT("Stun"), TEXT("stun_chance"),
		 TEXT("Cataclysm.AilmentChance.Stun"),
		 TEXT("Debuff_Stun"), TEXT("State.Stunned"),
		 &Combat::GetStunChanceAttribute, nullptr, nullptr, EShape::Stun},
	};

	/**
	 * The name an ailment's magnitude stat travels under on a damage effect.
	 *
	 * DERIVED FROM THE CHANCE'S OWN NAME rather than a twelfth field on the
	 * kind, so the two cannot drift apart and a new ailment gaining a magnitude
	 * stat needs nothing here. Issue #1767.
	 */
	FString MagnitudeDataNameFor(const FCataclysmAilmentKind& Kind)
	{
		return FString(Kind.DataName) + TEXT(".Magnitude");
	}

	/** Whether Lethal Dose lends a critical strike's increases to this ailment: a Poison or a Bleed. */
	bool LethalDoseLendsTo(const FCataclysmAilmentKind& Kind)
	{
		return FCString::Strcmp(Kind.Ailment, TEXT("Poison")) == 0 || FCString::Strcmp(Kind.Ailment, TEXT("Bleed")) == 0;
	}

	/**
	 * The roll one chance is compared with: pinned, or drawn. Drawn a second time, the higher kept, for a hit of a
	 * holder of "Chance rolls on your hits are made twice and the worse result kept" (D2-5): an ailment lands when the
	 * roll is below its chance, so the higher draw is the worse one. `HitOf` is null for a roll that is no one's hit.
	 */
	float AilmentRoll(const AActor* HitOf)
	{
		const float Pinned = CVarAilmentRoll.GetValueOnAnyThread();
		return CataclysmChanceRolls::WorseOfTwo(HitOf, Pinned >= 0.0f ? Pinned : FMath::FRandRange(0.0f, 100.0f));
	}
}

TArrayView<const FCataclysmAilmentKind> UCataclysmAilments::Kinds()
{
	return MakeArrayView(EveryKind);
}

FName UCataclysmAilments::AilmentOfDamageType(FName DamageType)
{
	if (DamageType == FName(TEXT("Demonic")))
	{
		return FName(TEXT("Burn"));
	}
	if (DamageType == FName(TEXT("War")))
	{
		return FName(TEXT("Bleed"));
	}
	return NAME_None;
}

const FCataclysmAilmentKind* UCataclysmAilments::KindNamed(const FString& Ailment)
{
	const FString Wanted = Ailment.TrimStartAndEnd();
	for (const FCataclysmAilmentKind& Kind : EveryKind)
	{
		if (Wanted.Equals(Kind.Ailment, ESearchCase::IgnoreCase))
		{
			return &Kind;
		}
	}
	return nullptr;
}

const FCataclysmAilmentKind* UCataclysmAilments::KindNamedInASkillRow(const FString& Written)
{
	const FString Wanted = Written.Replace(TEXT(" "), TEXT(""));
	if (Wanted.IsEmpty())
	{
		return nullptr;
	}
	for (const FCataclysmAilmentKind& Kind : EveryKind)
	{
		if (Wanted.Equals(FString(Kind.Ailment).Replace(TEXT(" "), TEXT("")), ESearchCase::IgnoreCase))
		{
			return &Kind;
		}
	}
	return nullptr;
}

void UCataclysmAilments::Application(float TotalChance, float& OutChance,
									 float& OutMagnitude, float MagnitudePercent)
{
	const float Total = FMath::Max(TotalChance, 0.0f);
	OutChance = FMath::Min(Total, ChanceCap);
	OutMagnitude = FMath::Max(1.0f, Total / ChanceCap);

	// AND THE STAT SCALES WHATEVER THAT PRODUCED. Issue #1767. A hundred means
	// unchanged, which is why it is the default and why the two attributes
	// behind it start there -- the same shape `UCataclysmDebuffs::DurationOn`
	// uses, dividing by `NormalDuration` of 100.
	//
	// AFTER THE FLOOR OF ONE AND NOT BEFORE. The floor exists because a chance
	// at or below the cap is a normal application rather than a diminished one,
	// and a character investing in magnitude should scale a normal application
	// too. Multiplying first and flooring after would throw that investment
	// away for every character below 100% chance, which is most of them.
	//
	// NEGATIVE IS REFUSED RATHER THAN CLAMPED TO ONE. Nothing reduces these
	// stats today and a row that did would be stating a smaller ailment, which
	// is a legitimate future rule; below zero is not, because it would invert
	// the effect.
	OutMagnitude *= FMath::Max(0.0f, MagnitudePercent) / NormalMagnitude;
}

namespace
{
	/** Where the enemy a chance is asked against stands and whether it is staggered, asked once for all eleven. */
	struct FAskedAgainst
	{
		explicit FAskedAgainst(const UAbilitySystemComponent& Attacker, const AActor* InTarget)
			: Target(InTarget)
			, Metres(InTarget ? UCataclysmTargeting::MetresBetween(Attacker.GetAvatarActor(), InTarget) : -1.0f)
			, bStaggered(UCataclysmSkillEffects::IsStaggered(InTarget))
		{
		}
		const AActor* Target;
		float Metres;
		bool bStaggered;
	};

	/** What `Attacker`'s own rows give one ailment's chance with these tags. */
	float ChanceOfOne(const UAbilitySystemComponent& Attacker, const FCataclysmAilmentKind& Kind,
					  const FGameplayTagContainer& SkillTags, float SkillHealthCostPercent, const FAskedAgainst& Against)
	{
		const FGameplayAttribute Attribute = Kind.Attribute();
		if (!Attacker.HasAttributeSetForAttribute(Attribute))
		{
			return 0.0f;
		}
		// ASKED FOR RATHER THAN READ, the way `UCataclysmSkillEffects::SpellDamageOf`
		// asks for spell damage. The attribute was worked out with no skill in hand
		// and nothing known about the character, so a row requiring a tag or a
		// state is missing from it.
		const float FromAttribute = Attacker.GetNumericAttribute(Attribute);
		const UCataclysmAbilitySystemComponent* Cataclysm = Cast<const UCataclysmAbilitySystemComponent>(&Attacker);
		return Cataclysm
			? Cataclysm->StatForSkill(FName(Kind.Stat), SkillTags, FromAttribute, SkillHealthCostPercent,
									  FCataclysmBlowContext(), -1.0f, Against.Metres, Against.bStaggered, Against.Target)
			: FromAttribute;
	}
}

float UCataclysmAilments::OwnChance(const UAbilitySystemComponent* Attacker, const FCataclysmAilmentKind& Kind,
									const FGameplayTagContainer& SkillTags, float SkillHealthCostPercent,
									const AActor* Target)
{
	return Attacker
		? FMath::Max(0.0f, ChanceOfOne(*Attacker, Kind, SkillTags, SkillHealthCostPercent, FAskedAgainst(*Attacker, Target)))
		: 0.0f;
}

void UCataclysmAilments::StatedApplication(float RowChancePercent, float OwnChancePercent, float RowMagnitude,
										   float& OutChance, float& OutMagnitude)
{
	Application(FMath::Max(0.0f, RowChancePercent) + FMath::Max(0.0f, OwnChancePercent), OutChance, OutMagnitude);
	OutMagnitude = FMath::Max(0.0f, OutMagnitude + RowMagnitude - 1.0f);
}

int32 UCataclysmAilments::BitOf(const FCataclysmAilmentKind& Kind)
{
	return 1 << UE_PTRDIFF_TO_INT32(&Kind - &EveryKind[0]);
}

bool UCataclysmAilments::LayStated(AActor* By, AActor* Target, const FCataclysmAilmentKind& Kind,
								   const FCataclysmStatedAilment& Stated)
{
	if (!IsValid(By) || !IsValid(Target))
	{
		return false;
	}
	const FGameplayTagContainer NoTags;
	float Own = Stated.OwnChancePercent.IsSet()
		? Stated.OwnChancePercent.GetValue()
		: OwnChance(UCataclysmTargeting::AbilitySystemOf(By), Kind, Stated.SkillTags ? *Stated.SkillTags : NoTags,
					Stated.SkillHealthCostPercent, Target);

	// AND WHAT A SKILL SET ON THE ENEMY, for a blow, in the one sum: Hemlock's 100, or the floor of 100 Blade Echo sets,
	// which a chance already at 100 does not feel.
	if (Stated.bOfABlow)
	{
		TMap<FName, float> Sum;
		Sum.Add(FName(Kind.DataName), Stated.ChancePercent + Own);
		AddChancesSetOn(Target, Sum);
		Own = Sum.FindRef(FName(Kind.DataName)) - Stated.ChancePercent;
	}

	float Chance = 0.0f;
	float Magnitude = 1.0f;
	StatedApplication(Stated.ChancePercent, Own, Stated.Magnitude, Chance, Magnitude);
	if (!UCataclysmSkillTemplate::StatedAilmentChanceLands(Chance, By))
	{
		return false;
	}

	// LETHAL DOSE LENDS TO IT, as it does to one a chance rolled (`RollChancesOn`).
	UCataclysmAbilitySystemComponent* const Lender = Stated.bCritical && LethalDoseLendsTo(Kind)
		? Cast<UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(By))
		: nullptr;
	float Unlent = 0.0f;
	float& LentSlot = Lender ? Lender->AilmentIncreasePercentLentByCritical : Unlent;
	TGuardValue<float> LendsIt(LentSlot, Lender ? UCataclysmAbilitySystemComponent::LethalDoseLentBy(Lender) : 0.0f);
	return Apply(By, Target, Kind, Magnitude * Stated.Times, Stated.Skill, NAME_None, /*Seconds=*/0.0f,
				 Stated.SkillTagsWithNoSkill, Stated.SkillRowWithNoSkill);
}

TMap<FName, float> UCataclysmAilments::ChancesFor(
	const UAbilitySystemComponent* Attacker, const FGameplayTagContainer& SkillTags,
	float SkillHealthCostPercent, const AActor* Target)
{
	TMap<FName, float> Chances;
	if (!Attacker)
	{
		return Chances;
	}

	const UCataclysmAbilitySystemComponent* Cataclysm =
		Cast<const UCataclysmAbilitySystemComponent>(Attacker);
	const FAskedAgainst Against(*Attacker, Target);

	for (const FCataclysmAilmentKind& Kind : EveryKind)
	{
		const float Chance = ChanceOfOne(*Attacker, Kind, SkillTags, SkillHealthCostPercent, Against);

		if (Chance > 0.0f)
		{
			Chances.Add(FName(Kind.DataName), Chance);

			// AND THE MAGNITUDE STAT, FOR THE TWO AILMENTS THAT HAVE ONE. Issue
			// #1767. Resolved here rather than where the roll is made, for the
			// reason the chance above is: this is the only place holding the
			// skill's full tags, so a row scoped to melee counts only for a
			// melee skill. It travels on the same effect under its own name.
			//
			// ONLY WHEN THE CHANCE LANDED. A magnitude with no chance to scale
			// is nothing, and stamping it anyway would put a number on every
			// blow that nothing reads.
			if (Kind.MagnitudeStat && Kind.MagnitudeAttribute)
			{
				const FGameplayAttribute Scaling = Kind.MagnitudeAttribute();
				if (Attacker->HasAttributeSetForAttribute(Scaling))
				{
					const float Held = Attacker->GetNumericAttribute(Scaling);
					Chances.Add(FName(MagnitudeDataNameFor(Kind)),
						Cataclysm
							? Cataclysm->StatForSkill(FName(Kind.MagnitudeStat),
													  SkillTags, Held,
													  SkillHealthCostPercent)
							: Held);
				}
			}
		}
	}
	return Chances;
}

FString UCataclysmAilments::MinionStatFor(const TCHAR* PlayersStat)
{
	return FString(TEXT("minion_")) + PlayersStat;
}

TMap<FName, float> UCataclysmAilments::MinionChancesFor(const AActor* Summoner, const FGameplayTagContainer& MinionTags)
{
	TMap<FName, float> Chances;

	// THE SUMMONER'S STAT LINE, ASKED THROUGH `StatForSkill` with the minion's tags, as `ACataclysmMinion` asks its other
	// stats. These stats have no attribute (`UCataclysmPlayerClassStats::StatsWithNoAttribute`), so the line is the only
	// place a value exists, and nought is the answer with none.
	const UCataclysmAbilitySystemComponent* Theirs =
		Cast<UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(Summoner));
	if (!Theirs)
	{
		return Chances;
	}

	for (const FCataclysmAilmentKind& Kind : EveryKind)
	{
		const float Chance = Theirs->StatForSkill(FName(MinionStatFor(Kind.Stat)), MinionTags, 0.0f);
		if (Chance <= 0.0f)
		{
			continue;
		}
		Chances.Add(FName(Kind.DataName), Chance);

		// AND THE MAGNITUDE, beside a chance above nought, as `ChancesFor` adds one: `NormalMagnitude` with no row.
		if (Kind.MagnitudeStat)
		{
			Chances.Add(FName(MagnitudeDataNameFor(Kind)),
						Theirs->StatForSkill(FName(MinionStatFor(Kind.MagnitudeStat)), MinionTags, NormalMagnitude));
		}
	}
	return Chances;
}

void UCataclysmAilments::AddWhatTheTargetGives(const UAbilitySystemComponent* Attacker,
											   const FGameplayTagContainer& SkillTags, const AActor* Target,
											   TMap<FName, float>& Chances)
{
	const TMap<FName, float> With = ChancesFor(Attacker, SkillTags, -1.0f, Target);
	const TMap<FName, float> Without = ChancesFor(Attacker, SkillTags);
	for (const FCataclysmAilmentKind& Kind : EveryKind)
	{
		const FName Key(Kind.DataName);
		if (const float More = With.FindRef(Key) - Without.FindRef(Key); More > 0.0f)
		{
			Chances.FindOrAdd(Key) += More;
		}
	}
}

namespace
{
	/**
	 * "IF SUCH A HIT KILLS IT, THE NEAREST ENEMY WITHIN 6 METRES THAT CAN BE MADDENED GOES MAD INSTEAD": the first node of the
	 * Avatar of Madness. A dead enemy takes no ailment, so the chance to madden is rolled here, once, for a killing hit.
	 *
	 * @return whether an enemy went mad
	 */
	bool PassAKillingHitsMadnessOn(AActor* By, AActor* Killed, float Chance, bool bCritical, const AActor* HitOf)
	{
		const UCataclysmAbilitySystemComponent* const Theirs =
			Cast<UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(By));
		const FCataclysmAilmentKind* const Madness = UCataclysmAilments::KindNamed(TEXT("Madness"));
		const float Within = UCataclysmMadness::StatOf(Theirs, UCataclysmMadness::KillMaddensWithinMetresStat);
		// THE SIDES ASKED OF `UCataclysmTeams`: `UCataclysmTargeting::IsHostileTo` says no of everything dead.
		if (Within <= 0.0f || !Madness || !UCataclysmMadnessSpread::HitsMaddenByChance(Theirs)
			|| !UCataclysmSkillEffects::IsDead(Killed) || UCataclysmTeams::AttitudeBetween(By, Killed) != ETeamAttitude::Hostile)
		{
			return false;
		}
		if (bCritical)
		{
			Chance += UCataclysmMadness::StatOf(Theirs, UCataclysmMadness::ChanceOnCriticalStrikesStat, Killed);
		}
		if (Chance <= 0.0f || (Chance < UCataclysmAilments::ChanceCap && AilmentRoll(HitOf) >= Chance))
		{
			return false;
		}
		for (AActor* Near : UCataclysmNeighbours::Around(By, Killed, Within))
		{
			if (UCataclysmMadness::CanBeMaddened(Near) && UCataclysmMovement::CanSee(Killed, Near)
				&& UCataclysmAilments::Apply(By, Near, *Madness, /*Magnitude=*/1.0f))
			{
				return true;
			}
		}
		return false;
	}
}

bool UCataclysmAilments::MaddenByChance(AActor* By, AActor* Target, float Chance)
{
	const FCataclysmAilmentKind* const Madness = KindNamed(TEXT("Madness"));
	return By && Target && Madness && Chance > 0.0f && (Chance >= ChanceCap || AilmentRoll(/*HitOf=*/nullptr) < Chance)
		&& Apply(By, Target, *Madness, /*Magnitude=*/1.0f);
}

int32 UCataclysmAilments::RollForAFollowersBlow(AActor* Follower, AActor* Defender, float Landed, float DealtToHealth,
												bool bCritical, bool bEvadedOrRefused, const AActor* MinionChancesOf,
												const FGameplayTagContainer& MinionTags, bool bArea, float LevelFactor,
												FName SkillRowToCredit, bool bAddChancesSetOnTheDefender,
												bool bOnlyUnderConduit)
{
	if (!IsValid(Follower) || !IsValid(Defender) || bEvadedOrRefused)
	{
		return 0;
	}
	AActor* const Yours = UCataclysmCommand::CommanderCountedFor(Follower);
	// UNDER CONDUIT THE BLOW IS THE COMMANDER'S HIT, so its killing blow passes the commander's madness on as well.
	const bool bMayPassMadnessOn =
		Yours && Landed > 0.0f && CataclysmChanceRolls::HitMayInflictAilments(Yours, bCritical);
	const FCataclysmMadnessCause Because(SkillRowToCredit);
	if (!BlowCanCarryAnAilment(Defender, Landed))
	{
		if (bMayPassMadnessOn)
		{
			FGameplayTagContainer KillersTags = MinionTags;
			KillersTags.AppendTags(UCataclysmCombatEvents::FollowerBlowTags(Follower, bArea, /*bIsMelee=*/false,
																			 /*bIsRanged=*/false));
			PassAKillingHitsMadnessOn(Yours, Defender,
									  ChancesFor(UCataclysmTargeting::AbilitySystemOf(Yours), KillersTags, -1.0f, Defender)
										  .FindRef(FName(KindNamed(TEXT("Madness"))->DataName)),
									  bCritical, Yours);
		}
		return 0;
	}
	if (bOnlyUnderConduit && !Yours)
	{
		return 0;
	}
	TMap<FName, float> Chances = MinionChancesOf ? MinionChancesFor(MinionChancesOf, MinionTags) : TMap<FName, float>();
	if (Yours)
	{
		FGameplayTagContainer BlowTags = MinionTags;
		BlowTags.AppendTags(UCataclysmCombatEvents::FollowerBlowTags(Follower, bArea, /*bIsMelee=*/false,
																	  /*bIsRanged=*/false));
		const TMap<FName, float> Theirs =
			ChancesFor(UCataclysmTargeting::AbilitySystemOf(Yours), BlowTags, -1.0f, Defender);
		for (const FCataclysmAilmentKind& Kind : EveryKind)
		{
			const FName Key(Kind.DataName);
			const float* Chance = Theirs.Find(Key);
			if (!Chance)
			{
				continue;
			}
			if (Kind.MagnitudeStat)
			{
				// THE INCREASES ADD, NOT THE TWO WHOLE FIGURES: NormalMagnitude is 100, the figure of no investment.
				const FName MagnitudeKey(MagnitudeDataNameFor(Kind));
				const float TheirMagnitude = Theirs.Contains(MagnitudeKey) ? Theirs[MagnitudeKey] : NormalMagnitude;
				if (float* Held = Chances.Find(MagnitudeKey))
				{
					*Held += TheirMagnitude - NormalMagnitude;
				}
				else
				{
					Chances.Add(MagnitudeKey, TheirMagnitude);
				}
			}
			Chances.FindOrAdd(Key) += *Chance;
		}
	}
	// HEMLOCK'S CHANCE ON THE DEFENDER ONLY FOR A MINION WITH DAMAGE OF ITS OWN: `RollOnLandedBlow` rolls it for every
	// other blow, a thrall's and a thrall's burst included, and it must not be rolled twice.
	const ACataclysmMinion* AsMinion = Cast<ACataclysmMinion>(Follower);
	if (bAddChancesSetOnTheDefender && AsMinion && AsMinion->OwnDamagePerHit > 0.0f)
	{
		AddChancesSetOn(Defender, Chances);
	}
	if (Chances.IsEmpty() || (Yours && !CataclysmChanceRolls::HitMayInflictAilments(Yours, bCritical)))
	{
		return 0;
	}
	FCataclysmLaidByAMinion Pricing;
	Pricing.LevelFactor = LevelFactor;
	Pricing.SkillRowToCredit = SkillRowToCredit;
	Pricing.PricedAsTheirs = Yours;
	Pricing.DealtBy = Follower;
	return RollChancesOn(Chances, Follower, Defender, DealtToHealth, /*bIsBlunt=*/false, bCritical, /*Skill=*/nullptr,
						 &Pricing, /*RolledForAHitOf=*/Yours);
}

bool UCataclysmAilments::BlowCanCarryAnAilment(const AActor* Defender, float Landed)
{
	const UAbilitySystemComponent* Struck =
		UCataclysmTargeting::AbilitySystemOf(Defender);
	if (!Struck || !Struck->HasAttributeSetForAttribute(Vital::GetHealthAttribute()))
	{
		return false;
	}

	// A BLOW THAT DEALT SOMETHING, AND A TARGET STILL ALIVE TO CARRY IT. The owner's ruling of 2026-11-26 dropped the
	// tenth of maximum health #917 asked of these ailments (2026-09-02) and kept "the hit landed and dealt more than 0
	// damage"; what the shield absorbed counts as dealt. The second half matches `ApplyBurn`, which refuses to set a
	// corpse alight. The stun keeps its tenth, in `UCataclysmSkillEffects::ApplyStun`.
	const float Health = Struck->GetNumericAttribute(Vital::GetHealthAttribute());
	return Health > 0.0f && Landed > 0.0f;
}

bool UCataclysmAilments::BlowCanCarryABleed(const AActor* Defender, float DealtToHealth)
{
	const UAbilitySystemComponent* Struck = UCataclysmTargeting::AbilitySystemOf(Defender);
	if (!Struck || !Struck->HasAttributeSetForAttribute(Vital::GetHealthAttribute())
		|| Struck->GetNumericAttribute(Vital::GetHealthAttribute()) <= 0.0f)
	{
		return false;
	}
	// THE BLOW'S OWN FIGURE WHEN THE CALLER HAS IT; THE SHIELD'S STATE WHEN IT DOES NOT. A shield absorbs before health,
	// so a blow that reached health left it at nought.
	if (DealtToHealth >= 0.0f)
	{
		return DealtToHealth > 0.0f;
	}
	return !Struck->HasAttributeSetForAttribute(Vital::GetEnergyShieldAttribute())
		|| Struck->GetNumericAttribute(Vital::GetEnergyShieldAttribute()) <= 0.0f;
}

bool UCataclysmAilments::IsBleed(const FCataclysmAilmentKind& Kind)
{
	return FCString::Strcmp(Kind.Ailment, TEXT("Bleed")) == 0;
}

TArray<const FCataclysmAilmentKind*> UCataclysmAilments::RandomDamageOverTimePool()
{
	// BY NAME RATHER THAN BY SHAPE. Void Splinter has a damage-over-time shape
	// of its own kind, and the ruling of 2026-09-30 names the five.
	TArray<const FCataclysmAilmentKind*> Pool;
	for (const TCHAR* Name : {TEXT("Bleed"), TEXT("Poison"), TEXT("Disease"),
							  TEXT("Necrosis"), TEXT("Burn")})
	{
		if (const FCataclysmAilmentKind* Kind = KindNamed(Name))
		{
			Pool.Add(Kind);
		}
	}
	return Pool;
}

const FCataclysmAilmentKind* UCataclysmAilments::ApplyRandomDamageOverTime(
	AActor* Instigator, AActor* Target, bool bBleedMayBeChosen)
{
	const TArray<const FCataclysmAilmentKind*> Pool = RandomDamageOverTimePool();
	if (Pool.IsEmpty() || !Instigator || !Target)
	{
		return nullptr;
	}
	const int32 Pinned = CVarRandomDotPick.GetValueOnAnyThread();
	const int32 Pick = Pool.IsValidIndex(Pinned)
		? Pinned
		: FMath::RandRange(0, Pool.Num() - 1);
	// A BLEED DRAWN FOR A BLOW THAT DID NOT REACH HEALTH LAYS NOTHING: the owner's ruling of 2026-11-26, "bleed should be
	// the only ailment that doesn't apply against energy shield". The draw is kept as it is, so a pinned pick still names
	// the same kind.
	if (!bBleedMayBeChosen && IsBleed(*Pool[Pick]))
	{
		return nullptr;
	}
	// THE NORMAL MAGNITUDE, one, because the sentence states none.
	return Apply(Instigator, Target, *Pool[Pick], /*Magnitude=*/1.0f)
		? Pool[Pick]
		: nullptr;
}

TArray<const FCataclysmAilmentKind*> UCataclysmAilments::RandomDebuffPool()
{
	// BY NAME, in the order the cvar's help gives.
	TArray<const FCataclysmAilmentKind*> Pool;
	for (const TCHAR* Name : {TEXT("Madness"), TEXT("Cripple"), TEXT("Weaken"),
							  TEXT("Shred"), TEXT("Stun")})
	{
		if (const FCataclysmAilmentKind* Kind = KindNamed(Name))
		{
			Pool.Add(Kind);
		}
	}
	return Pool;
}

const FCataclysmAilmentKind* UCataclysmAilments::KindWithTag(const FGameplayTag& Tag)
{
	if (!Tag.IsValid())
	{
		return nullptr;
	}
	for (const FCataclysmAilmentKind& Kind : EveryKind)
	{
		if (Tag.GetTagName() == FName(Kind.TagName))
		{
			return &Kind;
		}
	}
	return nullptr;
}

const FCataclysmAilmentKind* UCataclysmAilments::ApplyRandomDebuff(
	AActor* Instigator, AActor* Target, float DealtToHealth, bool bWithoutABlow)
{
	const TArray<const FCataclysmAilmentKind*> Pool = RandomDebuffPool();
	if (Pool.IsEmpty() || !Instigator || !Target)
	{
		return nullptr;
	}
	const int32 Pinned = CVarRandomDebuffPick.GetValueOnAnyThread();
	const FCataclysmAilmentKind& Kind = *Pool[Pool.IsValidIndex(Pinned)
		? Pinned
		: FMath::RandRange(0, Pool.Num() - 1)];

	// A STUN IS NOT APPLIED BY `Apply`, which leaves it to the pool of a landed
	// blow. Its row's 0.75 seconds is what a stun at 100% chance lasts, and
	// `ApplyStun` is the one place its three rules are kept.
	if (Kind.Shape == EShape::Stun)
	{
		const FCataclysmStatusEffectNumbers Row =
			UCataclysmSkillEffects::StatusEffectNumbers(Kind.StatusRow, Kind.Ailment);
		return UCataclysmSkillEffects::ApplyStun(Instigator, Target,
				   Row.DurationSeconds, DealtToHealth, /*bStunIsDesigned=*/bWithoutABlow)
			? &Kind
			: nullptr;
	}
	return Apply(Instigator, Target, Kind, /*Magnitude=*/1.0f) ? &Kind : nullptr;
}

namespace
{
	/** One chance a skill set on an enemy (`UCataclysmAilments::SetChanceOn`). */
	struct FAilmentChanceSetOnAnEnemy
	{
		TWeakObjectPtr<AActor> Defender;
		TWeakObjectPtr<const UObject> By;
		FString Ailment;
		/** Above nought, the chance is raised to at least this (`SetChanceAtLeastOn`); else 100 is added. */
		float AtLeast = 0.0f;
	};

	/** Every chance set on an enemy and not yet cleared. A handful at most: one a running skill. */
	TArray<FAilmentChanceSetOnAnEnemy>& AilmentChancesSetOnEnemies()
	{
		static TArray<FAilmentChanceSetOnAnEnemy> All;
		return All;
	}
}

void UCataclysmAilments::SetChanceOn(AActor* Defender, const UObject* By, const FString& Ailment)
{
	ClearChanceSetBy(By);
	if (IsValid(Defender) && By && !Ailment.IsEmpty())
	{
		AilmentChancesSetOnEnemies().Add({Defender, By, Ailment});
	}
}

int32 UCataclysmAilments::LayBleedAndPoisonCertainly(AActor* Applier, AActor* Defender, float DealtToHealth,
													float Landed)
{
	if (!IsValid(Applier) || !CataclysmChanceRolls::HitMayInflictAilments(Applier, /*bCritical=*/false)
		|| !BlowCanCarryAnAilment(Defender, Landed))
	{
		return 0;
	}
	TMap<FName, float> Chances;
	for (const TCHAR* Ailment : {TEXT("Bleed"), TEXT("Poison")})
	{
		if (const FCataclysmAilmentKind* Kind = KindNamed(Ailment))
		{
			Chances.Add(FName(Kind->DataName), 100.0f);
		}
	}
	return RollChancesOn(Chances, Applier, Defender, DealtToHealth, /*bIsBlunt=*/false, /*bCritical=*/false,
						 /*Skill=*/nullptr, /*LaidByAMinion=*/nullptr, /*RolledForAHitOf=*/Applier);
}

void UCataclysmAilments::SetChanceAtLeastOn(AActor* Defender, const UObject* By, const FString& Ailment,
											float AtLeastPercent)
{
	ClearChanceSetBy(By);
	if (IsValid(Defender) && By && !Ailment.IsEmpty() && AtLeastPercent > 0.0f)
	{
		AilmentChancesSetOnEnemies().Add({Defender, By, Ailment, AtLeastPercent});
	}
}

void UCataclysmAilments::ClearChanceSetBy(const UObject* By)
{
	AilmentChancesSetOnEnemies().RemoveAll([By](const FAilmentChanceSetOnAnEnemy& One)
	{
		return !One.By.IsValid() || !One.Defender.IsValid() || One.By.Get() == By;
	});
}

void UCataclysmAilments::AddChancesSetOn(const AActor* Defender, TMap<FName, float>& Chances)
{
	if (!Defender)
	{
		return;
	}
	// THE CHANCES ADDED FIRST, THEN THE FLOORS, so a floor of 100 on a blow that Hemlock also raised by 100 leaves the
	// sum, and a floor never lowers what was added.
	for (const bool bFloors : {false, true})
	{
		for (const FAilmentChanceSetOnAnEnemy& One : AilmentChancesSetOnEnemies())
		{
			if (!One.By.IsValid() || One.Defender.Get() != Defender || (One.AtLeast > 0.0f) != bFloors)
			{
				continue;
			}
			for (const FCataclysmAilmentKind& Kind : EveryKind)
			{
				if (One.Ailment.Equals(Kind.Ailment, ESearchCase::IgnoreCase))
				{
					float& Chance = Chances.FindOrAdd(FName(Kind.DataName));
					Chance = bFloors ? FMath::Max(Chance, One.AtLeast) : Chance + ChanceSetOnAnEnemyPercent;
				}
			}
		}
	}
}

int32 UCataclysmAilments::RollOnLandedBlow(const FGameplayEffectSpec& Spec,
										   AActor* Defender, float DealtToHealth, float Landed,
										   bool bIsBlunt, bool bCritical, const AActor* HitOf)
{
	// "Non-critical hits cannot inflict ailments" (D2-4). The new-code drawbacks' slice 5, 2026-12-18.
	if (!CataclysmChanceRolls::HitMayInflictAilments(HitOf, bCritical))
	{
		return 0;
	}
	// THE SKILL THAT LEARNS FROM WHAT A MAD ENEMY'S BLOWS DO, as the blow itself names it.
	const UCataclysmRuntimeEffect* const Laid = Cast<UCataclysmRuntimeEffect>(Spec.Def.Get());
	const FCataclysmMadnessCause Because(Laid ? Laid->SkillRowToCredit : NAME_None);
	// WHAT LANDED, the shield's part included (the owner's ruling of 2026-11-26). The stun below still reads the
	// health figure against its own tenth, and a bleed asks for health of its own.
	if (!BlowCanCarryAnAilment(Defender, Landed))
	{
		if (Landed > 0.0f && IsValid(Defender))
		{
			PassAKillingHitsMadnessOn(Spec.GetContext().GetInstigator(), Defender,
									  Spec.GetSetByCallerMagnitude(FName(KindNamed(TEXT("Madness"))->DataName),
										  /*WarnIfNotFound=*/false, /*DefaultIfNotFound=*/0.0f),
									  bCritical, HitOf);
		}
		return 0;
	}

	// THE BLOW'S CHANCES, READ OFF ITS EFFECT into the map the shared roll takes. A magnitude the blow did not carry is
	// left out, and the roll reads it as `NormalMagnitude`, as reading the effect with that default did.
	TMap<FName, float> Chances;
	for (const FCataclysmAilmentKind& Kind : EveryKind)
	{
		Chances.Add(FName(Kind.DataName), Spec.GetSetByCallerMagnitude(FName(Kind.DataName),
			/*WarnIfNotFound=*/false, /*DefaultIfNotFound=*/0.0f));
		if (Kind.MagnitudeStat)
		{
			Chances.Add(FName(MagnitudeDataNameFor(Kind)), Spec.GetSetByCallerMagnitude(
				FName(MagnitudeDataNameFor(Kind)), /*WarnIfNotFound=*/false, /*DefaultIfNotFound=*/NormalMagnitude));
		}
	}
	// AND WHAT A SKILL SET ON THE DEFENDER (Hemlock, DTH-FST-P-3), EXCEPT FOR A MINION THAT ROLLS IT WITH ITS OWN
	// CHANCES: a minion with its own damage (`ACataclysmMinion::OwnDamagePerHit`) rolls it there, priced as those are,
	// and must not roll it twice. One with none, which falls back to a share of its summoner's, rolls it here.
	const ACataclysmMinion* ByAMinion = Cast<ACataclysmMinion>(Spec.GetContext().GetInstigator());
	if (!ByAMinion || ByAMinion->OwnDamagePerHit <= 0.0f)
	{
		AddChancesSetOn(Defender, Chances);
	}
	// BUT NOT THE ONES THIS BLOW'S SKILL LAYS BY ITS OWN SENTENCE: `LayStated` lays each once, with the character's own
	// chance in its sum, so a blow never lays two of one ailment. The owner's rule of 2026-12-03, from play 2026-12-28.
	const int32 LaidByItsSkill = FMath::RoundToInt32(Spec.GetSetByCallerMagnitude(
		FName(UCataclysmSkillEffects::AilmentsItsSkillLaysDataName), /*WarnIfNotFound=*/false, /*DefaultIfNotFound=*/0.0f));
	for (const FCataclysmAilmentKind& Kind : EveryKind)
	{
		if (LaidByItsSkill & BitOf(Kind))
		{
			Chances.Remove(FName(Kind.DataName));
		}
	}
	return RollChancesOn(Chances, Spec.GetContext().GetInstigator(), Defender, DealtToHealth, bIsBlunt, bCritical,
						 Spec.GetContext().GetAbilityInstance_NotReplicated(), /*LaidByAMinion=*/nullptr,
						 /*RolledForAHitOf=*/HitOf);
}

int32 UCataclysmAilments::RollChancesOn(const TMap<FName, float>& Chances, AActor* Applier, AActor* Defender,
										float DealtToHealth, bool bIsBlunt, bool bCritical,
										const UGameplayAbility* Skill, const FCataclysmLaidByAMinion* LaidByAMinion,
										const AActor* RolledForAHitOf)
{
	if (!IsValid(Defender))
	{
		return 0;
	}

	// UNDER CONDUIT A FOLLOWER'S AILMENTS ARE THE COMMANDER'S, applied in its name (`FCataclysmLaidByAMinion`).
	AActor* const AppliedBy = LaidByAMinion && LaidByAMinion->PricedAsTheirs ? LaidByAMinion->PricedAsTheirs : Applier;
	int32 Applied = 0;
	for (const FCataclysmAilmentKind& Kind : EveryKind)
	{
		float Total = Chances.FindRef(FName(Kind.DataName));

		if (Kind.Shape == EShape::Stun)
		{
			// ONE POOL WITH A BLUNT WEAPON'S OWN CHANCE, which the project owner
			// settled on 2026-08-16 (issue #298). `StunApplication` caps the
			// chance at 100 and turns the rest into a longer stun, up to three
			// seconds. `ApplyStun` enforces the immunity window, a boss's
			// immunity and the target's crowd control resistance.
			if (bIsBlunt)
			{
				Total += UCataclysmDamageCalculation::BluntStunChance;
			}

			float Chance = 0.0f;
			float Seconds = 0.0f;
			UCataclysmDamageCalculation::StunApplication(Total, Chance, Seconds);

			// A CHANCE AT THE CAP IS NOT ROLLED, for the reason given at the
			// roll for every other ailment below. Issue #2201. A chance of
			// nought still applies nothing, and a chance below the cap is
			// compared with the roll exactly as it was.
			const bool bStunIsCertain =
				Chance >= UCataclysmDamageCalculation::StunChanceCap;
			if (Chance > 0.0f && (bStunIsCertain || AilmentRoll(RolledForAHitOf) < Chance)
				&& UCataclysmSkillEffects::ApplyStun(AppliedBy, Defender, Seconds,
					DealtToHealth, /*bStunIsDesigned=*/false))
			{
				++Applied;
			}
			continue;
		}

		// STRAIGHT TO THE HEAD: a critical strike has more chance to madden. Asked here, because whether a hit is one is not
		// known where its chances are worked out. BEFORE A TOTAL OF NOUGHT IS LEFT OUT: it may be all the chance there is.
		if (bCritical && Kind.Shape == EShape::AtItsRowsDuration)
		{
			Total += UCataclysmMadness::StatOf(
				Cast<UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(AppliedBy)),
				UCataclysmMadness::ChanceOnCriticalStrikesStat, Defender);
		}
		// STEADY VOICE: "your hits no longer madden by chance", whatever gave the chance.
		if (Total <= 0.0f
			|| (Kind.Shape == EShape::AtItsRowsDuration
				&& !UCataclysmMadnessSpread::HitsMaddenByChance(
					Cast<UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(AppliedBy)))))
		{
			continue;
		}
		// A BLEED ONLY FROM A BLOW THAT REACHED HEALTH: "bleed should be the only ailment that doesn't apply against
		// energy shield" (the owner, 2026-11-26).
		if (IsBleed(Kind) && !BlowCanCarryABleed(Defender, DealtToHealth))
		{
			continue;
		}

		float Chance = 0.0f;
		float Magnitude = 1.0f;

		// THE MAGNITUDE STAT, IF THIS AILMENT HAS ONE AND THE BLOW CARRIED IT.
		// Issue #1767. `NormalMagnitude` when nothing stamped one, which is
		// every ailment but Cripple and Weaken and every attacker with no
		// investment -- so the arithmetic below is unchanged for them.
		const float* Stamped = Kind.MagnitudeStat ? Chances.Find(FName(MagnitudeDataNameFor(Kind))) : nullptr;
		const float MagnitudePercent = Stamped ? *Stamped : NormalMagnitude;

		Application(Total, Chance, Magnitude, MagnitudePercent);

		// A CHANCE AT THE CAP IS NOT ROLLED. Issue #2201. The roll is drawn
		// with `FMath::FRandRange(0.0f, 100.0f)`, which can return exactly 100,
		// and 100 is not below 100, so a blow whose chance was 100 applied
		// nothing on that one roll. `Application` cuts every total of 100 or
		// more to exactly the cap, so this is every such blow and not only one
		// whose rows sum to exactly 100. A chance below the cap is compared
		// with the roll exactly as it was: a roll equal to the chance fails.
		//
		// THE SKILL WHOSE BLOW ROLLED IT goes on the ailment too, so that
		// every tick of it names the skill. Issue #41, slice 4.
		// AND A POISON OR BLEED OF A CRITICAL STRIKE IS LENT HALF ITS CRITICAL STRIKE MULTIPLIER'S INCREASES, where the
		// applier holds Lethal Dose (the Death trees' slice C6e, 2026-11-25), as ruled (Q8): the increased bucket only,
		// added to `dot_damage`'s increases for this application alone.
		UCataclysmAbilitySystemComponent* Lender = nullptr;
		float Lent = 0.0f;
		if (bCritical && LethalDoseLendsTo(Kind))
		{
			Lender = Cast<UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(AppliedBy));
			Lent = UCataclysmAbilitySystemComponent::LethalDoseLentBy(Lender);
		}
		float Unlent = 0.0f;
		float& LentSlot = Lender ? Lender->AilmentIncreasePercentLentByCritical : Unlent;
		TGuardValue<float> LendsIt(LentSlot, Lent);
		// AND HOW A MINION'S OWN CHANCE IS PRICED, when it is one (issue #3098, Part 6); null for every other roll.
		if ((Chance >= ChanceCap || AilmentRoll(RolledForAHitOf) < Chance)
			&& Apply(AppliedBy, Defender, Kind, Magnitude, Skill, NAME_None, /*Seconds=*/0.0f,
					 /*SkillTagsWithNoSkill=*/nullptr, /*SkillRowWithNoSkill=*/NAME_None, LaidByAMinion))
		{
			++Applied;
		}
	}
	return Applied;
}

namespace
{
	/** What a capped effect's magnitude buys: a bigger figure, then a longer one. */
	struct FCapThenExtend
	{
		/** The strength to apply, never above the row's cap. */
		float Strength = 0.0f;

		/** What to multiply the row's duration by. 1 until the cap is reached. */
		float Longer = 1.0f;
	};

	/**
	 * The design's rule for an effect whose strength has a cap: the magnitude
	 * raises the strength until it reaches that cap, and the surplus extends the
	 * duration instead.
	 *
	 * `docs/Cataclysm_GDD_v2.md` states it generally -- "A strength with a cap,
	 * such as a slow: the strength up to that cap, then the duration instead" --
	 * and again for each effect that has one, Cripple "to a cap of 80%, then the
	 * duration" and Weaken the same.
	 *
	 * THE DIVISION AT THE CAP IS A JUDGEMENT THE DOCUMENT DOES NOT MAKE. It
	 * fixes that surplus becomes duration and not how much. The multiplier is
	 * split rather than a rate applied, so that the whole of it is spent and the
	 * two sides meet: `Scale / CapScale` is exactly 1 at the cap, which leaves
	 * the duration at the row's own figure there. `docs/DECISIONS.md` carries
	 * the reasoning and the alternative it was chosen over.
	 *
	 * IT NEEDS NO CONSTANT NOBODY HAS, which is the argument that decided it. A
	 * rate in seconds per surplus point would be a number the design states
	 * nowhere, and the project owner declined to invent one.
	 *
	 * ONE COPY FOR TWO EFFECTS. Cripple carries its figure on the tag and Weaken
	 * moves an attribute, so they end in different calls -- but the rule that
	 * decides the two numbers is one rule, and the design states it once.
	 *
	 * A ROW WITH NO CAP TAKES THE WHOLE MULTIPLIER INTO STRENGTH, which is the
	 * honest reading of an empty column rather than a special case: the
	 * generator's own comment says an empty cap means no NUMERIC cap.
	 */
	FCapThenExtend CapThenExtend(const FCataclysmStatusEffectNumbers& Row,
								 float Scale)
	{
		FCapThenExtend Out;

		Out.Strength = Row.StrengthCap > 0.0f
			? FMath::Min(Row.Strength * Scale, Row.StrengthCap)
			: Row.Strength * Scale;

		// HOW MUCH OF THE MULTIPLIER REACHED THE CAP, and the rest extends the
		// duration. Guarded on a strength of zero because that would divide by
		// nothing; such a row has no reduction to raise, so all of the
		// multiplier is surplus and the duration takes it.
		const float CapScale = (Row.StrengthCap > 0.0f && Row.Strength > 0.0f)
			? Row.StrengthCap / Row.Strength
			: 0.0f;

		Out.Longer = (CapScale > 0.0f && Scale > CapScale)
			? Scale / CapScale
			: 1.0f;

		return Out;
	}
}

const TCHAR* UCataclysmAilments::CrippleAndWeakenDurationStat =
	TEXT("cripple_and_weaken_duration");

namespace
{
	/**
	 * How much longer the applier makes a Cripple or a Weaken it applies.
	 * Issue #1515: `Ravager_basic_c_stem2` Deeper Hurt, "+3% increased duration
	 * of Cripple and Weaken you apply per point".
	 *
	 * ONE PLUS THE APPLIER'S INCREASES, FLOORED AT NOTHING, the shape a minion's
	 * stats take from its summoner. A floor of nothing is safe here, unlike a
	 * minion's lifetime: `ApplyTagForDuration` and `ApplyNamedEffect` refuse a
	 * duration of nothing, so a cut of a hundred per cent applies no debuff
	 * rather than a permanent one.
	 *
	 * ASKED WITH THE SKILL'S OWN TAGS, as `ChancesFor` asks the chances that
	 * rolled this ailment, so a row scoped to a keyword reaches the skills it
	 * names. No skill in hand, or one of the base class, gives no tags, and an
	 * unscoped row still applies.
	 *
	 * READ HERE AND NOWHERE ELSE, by a ruling of 2026-09-23 under the project
	 * owner's delegation. This is the one place a character CREATES a Cripple or
	 * a Weaken. A spread that copies one to another enemy -- `CopyDebuffsTo`,
	 * `UCataclysmContagion::SpreadOne` -- keeps the status row's duration: a copy
	 * is not a fresh application, those paths already ignore the applier's
	 * other Cripple and Weaken stats, and a read there would lengthen the debuff
	 * each time it spread.
	 */
	float AppliedDurationMultiplier(AActor* Instigator,
									const UGameplayAbility* Skill)
	{
		const UCataclysmAbilitySystemComponent* Applier =
			Cast<UCataclysmAbilitySystemComponent>(
				UCataclysmTargeting::AbilitySystemOf(Instigator));
		if (!Applier)
		{
			return 1.0f;
		}

		const UCataclysmGameplayAbility* Cataclysm =
			Cast<const UCataclysmGameplayAbility>(Skill);
		const FGameplayTagContainer NoTags;
		const FGameplayTagContainer& Tags =
			Cataclysm ? Cataclysm->SkillTagsForStats() : NoTags;

		return FMath::Max(0.0f, 1.0f + Applier->IncreasesForStat(
			FName(UCataclysmAilments::CrippleAndWeakenDurationStat), Tags));
	}
}

bool UCataclysmAilments::Apply(AActor* Instigator, AActor* Target,
							   const FCataclysmAilmentKind& Kind, float Magnitude,
							   const UGameplayAbility* Skill, FName DamageType,
							   float Seconds, const FGameplayTagContainer* SkillTagsWithNoSkill,
							   FName SkillRowWithNoSkill, const FCataclysmLaidByAMinion* LaidByAMinion)
{
	if (Kind.Shape == EShape::Stun)
	{
		return false;
	}

	const FGameplayTag Tag = UGameplayTagsManager::Get().RequestGameplayTag(
		FName(Kind.TagName), /*ErrorIfNotFound=*/false);
	if (!Tag.IsValid())
	{
		UE_LOG(LogCataclysm, Warning,
			TEXT("%s is not in the tag vocabulary, so nothing can apply %s."),
			Kind.TagName, Kind.Ailment);
		return false;
	}

	// THE ROW'S OWN FIGURES, which is what the design document means by the
	// effect being "defined in the status effect data". None of the eleven
	// affixes states a number of its own beyond its chance.
	const FCataclysmStatusEffectNumbers Row =
		UCataclysmSkillEffects::StatusEffectNumbers(Kind.StatusRow, Kind.Ailment);
	const float Scale = FMath::Max(1.0f, Magnitude);

	// A STATED DURATION REPLACES THE ROW'S for the four shapes that are not damage over time, and the magnitude
	// scales or extends it as it would the row's. Cripple's since issue #1833 group E part 1 ("a 2-4 second slow");
	// Weaken's, Madness's and Shred's since 2026-12-03, for Plague Pit's "for the time it had left", which passes
	// each the seconds its creature's ran on for. No other caller passes seconds for those three: a row's
	// `apply_status_seconds` and `apply_status_to_self_seconds` may name only Stagger, Cripple and Stun
	// (`APPLY_STATUSES_FOR_SECONDS` in `tools/generate_datatables.py`), so what they lay is as it was.
	const float Lasts = Seconds > 0.0f ? Seconds : Row.DurationSeconds;

	switch (Kind.Shape)
	{
	case EShape::DamageOverTime:
		// A MINION'S OWN CHANCE LAYS IT AS THE SUMMONED IMP SETS ITS BURN. Issue #3098, Part 6, ruled 2026-12-06: the
		// row's flat figure times the magnitude, not scaled by either side's damage over time stats
		// (`bScalesWithInstigator` false), times the summoning skill's level factor on a creature, dealt by the minion and
		// crediting the row that summoned it. See `FCataclysmLaidByAMinion`.
		// UNDER CONDUIT, PRICED AS THE COMMANDER'S OWN, who is `Instigator` here: its three damage over time stats, its
		// Withered Touch, and the summoning skill's level through the row credited, as a skill's own ailment is priced.
		// Dealt by the follower. Ruled by the coordinating session 2026-12-20.
		if (LaidByAMinion && LaidByAMinion->PricedAsTheirs)
		{
			return Row.bUsable
				&& UCataclysmSkillEffects::ApplyDamageOverTime(Instigator, Target, Row.FlatDamagePerTick * Scale,
					Row.DurationSeconds, Tag, /*bScalesWithInstigator=*/true, /*DealtBy=*/LaidByAMinion->DealtBy,
					/*Skill=*/nullptr, NAME_None, /*bIsConvertedDamage=*/false, /*SkillTagsWithNoSkill=*/nullptr,
					LaidByAMinion->SkillRowToCredit);
		}
		if (LaidByAMinion)
		{
			return Row.bUsable
				&& UCataclysmSkillEffects::ApplyDamageOverTime(Instigator, Target,
					Row.FlatDamagePerTick * Scale * FMath::Max(0.0f, LaidByAMinion->LevelFactor), Row.DurationSeconds,
					Tag, /*bScalesWithInstigator=*/false, /*DealtBy=*/Instigator, /*Skill=*/nullptr, NAME_None,
					/*bIsConvertedDamage=*/false, /*SkillTagsWithNoSkill=*/nullptr, LaidByAMinion->SkillRowToCredit);
		}
		// `bUsable` IS THE TABLE'S OWN ANSWER TO "IS THIS DAMAGE OVER TIME": a
		// duration and a per-tick amount. It scales with the attacker's three
		// damage over time stats, as every damage over time a character
		// applies does.
		return Row.bUsable
			&& UCataclysmSkillEffects::ApplyDamageOverTime(Instigator, Target,
				Row.FlatDamagePerTick * Scale, Row.DurationSeconds, Tag,
				/*bScalesWithInstigator=*/true,
				/*DealtBy=*/nullptr, Skill, DamageType,
				/*bIsConvertedDamage=*/false, SkillTagsWithNoSkill, SkillRowWithNoSkill);

	case EShape::StrongerWithMagnitude:
		// NO DAMAGE TYPE, so it cuts the one generic resistance an enemy holds,
		// which is the only resistance an enemy has. A player's hit carries no
		// damage type either. See `UCataclysmSkillEffects::ApplyNamedEffect`.
		return UCataclysmSkillEffects::ApplyNamedEffect(Instigator, Target, Tag,
			Lasts, Row.Strength * Scale, NAME_None);

	case EShape::AtItsRowsDuration:
	{
		// AND THE SKILL WHOSE HIT IT WAS, which learns from what the enemy's blows then do. The caller's own answer stands
		// where neither the skill nor a row is named here.
		const FName OfSkill = !SkillRowWithNoSkill.IsNone() ? SkillRowWithNoSkill
			: LaidByAMinion ? LaidByAMinion->SkillRowToCredit
							: UCataclysmSkillLevels::RowThatLevels(Skill);
		TOptional<FCataclysmMadnessCause> Because;
		if (!OfSkill.IsNone())
		{
			Because.Emplace(OfSkill);
		}
		return UCataclysmSkillEffects::ApplyNamedEffect(Instigator, Target, Tag, Lasts);
	}

	case EShape::StrongerThenLongerOnAStat:
	{
		// THE STAT AND THE OPERATION BOTH COME FROM THE ROW. Weaken's row names
		// `attack_damage` and says its strength is a proportion of it, so
		// `ApplyNamedEffect` puts a "more" multiplier of `1 - Strength/100` on
		// the attribute that every blow reads. Nothing here needs to know which
		// stat that is.
		//
		// NO DAMAGE TYPE, for the same reason Shred's call passes none: the
		// damage type exists to resolve `resistance_of_source_element`, and a
		// row naming an ordinary stat does not use it.
		const FCapThenExtend Split = CapThenExtend(Row, Scale);
		return UCataclysmSkillEffects::ApplyNamedEffect(Instigator, Target, Tag,
			Lasts * Split.Longer
				* AppliedDurationMultiplier(Instigator, Skill),
			Split.Strength, NAME_None);
	}

	case EShape::StrongerThenLongerWithMagnitude:
	{
		// THE CAP IS ON THE REDUCTION, NOT ON THE MULTIPLIER. `Strength` is the
		// slow in per cent -- 30 means 30% slower -- so `StrengthCap` of 80
		// means an 80% slow. `CrippleMultiplier` turns whichever figure it
		// receives into `1 - figure/100`.
		const FCapThenExtend Split = CapThenExtend(Row, Scale);

		// THE TAG CARRIES THE FIGURE, because no enemy attribute is read for
		// speed at all: an enemy's walk speed is
		// `DesignedWalkSpeedCmPerSecond * SpeedMultiplier()` and its attack
		// interval divides by the same, neither of which reads one. Issue #1256
		// records the measurement.
		//
		// WEAKEN IS THE OTHER HALF OF THAT SENTENCE AND GOES THE OTHER WAY. Its
		// reduction is a proportion too, and it does have an attribute to move,
		// so it uses `StrongerThenLongerOnAStat` above and the same
		// `CapThenExtend` rule. Which of the two an effect wants is decided by
		// whether a reader exists, not by the shape of its number.
		//
		// A STATED DURATION REPLACES THE ROW'S, and the strength stays the
		// row's. Issue #1833 group E part 1: "a 2-4 second slow" is Cripple's
		// own slow for those seconds, a judgement recorded in
		// `docs/DECISIONS.md`.
		return UCataclysmSkillEffects::ApplyTagForDuration(Instigator, Target,
			Tag,
			Lasts * Split.Longer
				* AppliedDurationMultiplier(Instigator, Skill),
			Split.Strength);
	}

	case EShape::ShareOfCurrentHealth:
		// THE ROW'S SHARE OF CURRENT HEALTH A TICK, TIMES THE MAGNITUDE, so 250%
		// takes 2.5% where the row says 1%. Issue #915. The design document's
		// table says magnitude scales Void Splinter's damage, and the owner's
		// answer on #915 keeps that. The row states a percent and the applier
		// takes a fraction.
		// AND THE SKILL AND ITS ROW, so each tick credits the skill that laid it. Issue #2764, slice 2a (F4).
		// A MINION'S OWN CHANCE LAYS IT UNSCALED BY THE MINION AND CREDITING ITS SUMMONING ROW, with no level factor: a
		// share of health takes none. Issue #3098, Part 6.
		return UCataclysmSkillEffects::ApplyShareOfHealthOverTime(Instigator, Target,
			Row.PercentOfCurrentHealth / 100.0f * Scale, Row.DurationSeconds, Tag,
			/*bScalesWithInstigator=*/LaidByAMinion == nullptr, Skill,
			LaidByAMinion ? LaidByAMinion->SkillRowToCredit : SkillRowWithNoSkill);

	default:
		return false;
	}
}

bool UCataclysmAilments::ApplySlowOfStrength(AActor* Instigator, AActor* Target, float StrengthPercent, float Seconds)
{
	// CRIPPLE'S OWN TAG AND CAP, so the slow is read where every Cripple is read and is cleansed as one. Ruled 2026-10-21
	// (traps layer 3, M3): the strength is the row's, which `Apply` cannot lay below Cripple's own 30.
	const FCataclysmAilmentKind* Cripple = KindNamed(TEXT("Cripple"));
	if (!Cripple || StrengthPercent <= 0.0f || Seconds <= 0.0f)
	{
		return false;
	}
	const FGameplayTag Tag = UGameplayTagsManager::Get().RequestGameplayTag(
		FName(Cripple->TagName), /*ErrorIfNotFound=*/false);
	if (!Tag.IsValid())
	{
		return false;
	}
	const FCataclysmStatusEffectNumbers Row =
		UCataclysmSkillEffects::StatusEffectNumbers(Cripple->StatusRow, Cripple->Ailment);
	const float Strength = Row.StrengthCap > 0.0f ? FMath::Min(StrengthPercent, Row.StrengthCap) : StrengthPercent;
	return UCataclysmSkillEffects::ApplyTagForDuration(Instigator, Target, Tag,
		Seconds * AppliedDurationMultiplier(Instigator, /*Skill=*/nullptr), Strength);
}
