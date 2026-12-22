// Copyright Stephen Dubois. All Rights Reserved.

#include "AbilitySystem/CataclysmGameplayAbility.h"
// A skill's level raises its mana cost (issue #3021) and lowers its Fervour cost and its reserves (issue #2802).
#include "Character/CataclysmSkillLevels.h"
// For asking what a stat is worth with the character's own state in hand,
// rather than reading a gameplay attribute that is zero by design. Issue #973.
#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmBasicAttack.h"
#include "AbilitySystem/CataclysmClassResourceAttributeSet.h"
// For an aura's mana reserve, the Fervour reserve's arithmetic. Ruled 2026-11-27.
#include "AbilitySystem/CataclysmCommand.h"
#include "AbilitySystem/CataclysmWarFervour.h"
#include "AbilitySystem/CataclysmCombatAttributeSet.h"
// A cost paid from health is refused when it would take the last of it at once, and part of it may be owed instead.
#include "AbilitySystem/CataclysmHealthDebt.h"
#include "AbilitySystem/CataclysmNecromancerArmy.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmSkillSlots.h"
// For the flag saying this character pays with health where others pay with
// mana. Issue #1067.
#include "AbilitySystem/CataclysmSkillTemplate.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "AbilitySystem/CataclysmRegeneration.h"
// For the cooldown skip roll, drawn below 100. Issue #2201.
#include "AbilitySystem/CataclysmPercentDraw.h"
// For the character's level, which a skill's mana cost is figured at. Issue #2749.
#include "Player/CataclysmPlayerState.h"
#include "AbilitySystemComponent.h"
#include "Cataclysm.h"
#include "GameplayEffect.h"
#include "GameplayEffectComponents/TargetTagsGameplayEffectComponent.h"
#include "GameplayEffectTypes.h"
#include "GameplayTagsManager.h"
#include "HAL/IConsoleManager.h"

/**
 * Pins the roll that decides whether a skill skips its cooldown. Issue #973.
 *
 * THE SAME SHAPE AS `Cataclysm.CritRoll` AND FOR THE SAME REASON. A test that
 * asserted a skill did or did not go on cooldown would otherwise pass most of
 * the time and fail the rest, which is worse than failing outright.
 *
 * -1, the default, rolls normally. 0 always skips when the character has any
 * chance at all, because every chance above zero beats it. 100 never skips,
 * because the comparison is strictly less than.
 *
 * IT IS ALSO USEFUL AT THE KEYBOARD, for watching what a character with the
 * Masochist's The Catalyst node feels like without waiting on the dice.
 */
static TAutoConsoleVariable<float> CVarCooldownSkipRoll(
	TEXT("Cataclysm.CooldownSkipRoll"),
	-1.0f,
	TEXT("Pins the roll deciding whether a skill skips its cooldown, 0-100. "
		 "-1 rolls normally. 0 always skips for a character with any chance; "
		 "100 never skips."),
	ECVF_Default);

namespace CataclysmAbilitySlots
{
	namespace
	{
		/**
		 * The seven slots and the tag name each one carries, in the order the
		 * design document's control table lists them.
		 *
		 * The names must match the Slot.* rows of the generated tag list exactly.
		 * They are requested by name rather than declared as native tags on
		 * purpose: a native tag declaration would create a second definition of
		 * the tag that exists whether or not the workbook still lists it, which
		 * would hide precisely the disagreement this table is meant to expose.
		 */
		struct FSlotTagName
		{
			ECataclysmAbilitySlot Slot;
			const TCHAR* TagName;
		};

		constexpr FSlotTagName SlotTagNames[] = {
			{ ECataclysmAbilitySlot::BasicAttack, TEXT("Slot.Basic")     },
			{ ECataclysmAbilitySlot::Heavy,       TEXT("Slot.Heavy")     },
			{ ECataclysmAbilitySlot::Special,     TEXT("Slot.Special")   },
			{ ECataclysmAbilitySlot::Support,     TEXT("Slot.Support")   },
			{ ECataclysmAbilitySlot::Aura,        TEXT("Slot.Aura")      },
			{ ECataclysmAbilitySlot::Ultimate,    TEXT("Slot.Ultimate")  },
			{ ECataclysmAbilitySlot::Movement,    TEXT("Slot.Movement")  },
		};
	}

	TArrayView<const ECataclysmAbilitySlot> All()
	{
		// Built once from the table above so the two cannot disagree about which
		// slots exist, which they could if this were a second hand-written list.
		static const TArray<ECataclysmAbilitySlot> Slots = []
		{
			TArray<ECataclysmAbilitySlot> Result;
			Result.Reserve(UE_ARRAY_COUNT(SlotTagNames));
			for (const FSlotTagName& Entry : SlotTagNames)
			{
				Result.Add(Entry.Slot);
			}
			return Result;
		}();

		return Slots;
	}

	FGameplayTag Tag(ECataclysmAbilitySlot Slot)
	{
		if (Slot == ECataclysmAbilitySlot::None)
		{
			return FGameplayTag();
		}

		for (const FSlotTagName& Entry : SlotTagNames)
		{
			if (Entry.Slot == Slot)
			{
				// ErrorIfNotFound is false because a missing tag is a condition
				// the test reports clearly; the engine's own error would fire
				// during startup with no indication of which slot caused it.
				return UGameplayTagsManager::Get().RequestGameplayTag(
					FName(Entry.TagName), /*ErrorIfNotFound=*/false);
			}
		}

		return FGameplayTag();
	}
}

UCataclysmGameplayAbility::UCataclysmGameplayAbility()
{
	InstancingPolicy = EGameplayAbilityInstancingPolicy::InstancedPerActor;

	// Abilities run on the server and the result replicates. The alternative,
	// LocalPredicted, is worth adopting per-ability later for responsiveness,
	// but it requires prediction keys to be handled correctly and is not a
	// sensible default to start from.
	NetExecutionPolicy = EGameplayAbilityNetExecutionPolicy::ServerInitiated;
}

void UCataclysmGameplayAbility::OnAvatarSet(const FGameplayAbilityActorInfo* ActorInfo,
											const FGameplayAbilitySpec& Spec)
{
	Super::OnAvatarSet(ActorInfo, Spec);

	if (bActivateOnGranted && ActorInfo && ActorInfo->AbilitySystemComponent.IsValid())
	{
		ActorInfo->AbilitySystemComponent->TryActivateAbility(Spec.Handle, /*bAllowRemoteActivation=*/false);
	}
}

// --------------------------------------------------------------------------
// What an ability waits and what it costs. Issue #155.
//
// Both come from the slot rather than from the ability, because no designed
// skill states either one. An ability may still override, which is what a skill
// that differs from its slot would do.
// --------------------------------------------------------------------------

void UCataclysmGameplayAbility::EnsureSlotNumbersLoaded() const
{
	if (bSlotNumbersLoaded)
	{
		return;
	}
	bSlotNumbersLoaded = true;

	// THE DESIGNED SLOT'S NUMBERS AND NOT THE KEY'S, ruled 2026-10-25 (Q7): a skill moved to another key keeps what it
	// was made to cost and wait. Issue #837 layer 3. The same slot as before for every ability nothing moved.
	const UDataTable* Table = UCataclysmSkillSlots::LoadGeneratedTable();
	const FCataclysmSkillSlotNumbers Numbers =
		UCataclysmSkillSlots::NumbersFor(Table, GetDesignedSlot());

	if (!Numbers.bFound)
	{
		// Not fatal, and deliberately not silent. An ability whose slot has no
		// row costs nothing and waits for nothing, which is exactly the state
		// issue #155 was about, so it has to be visible.
		UE_LOG(LogCataclysm, Warning,
			TEXT("%s is in slot %d, which has no row in the skill slot table. "
				 "It will cost nothing and have no cooldown."),
			*GetName(), static_cast<int32>(GetDesignedSlot()));
		return;
	}

	SlotCooldown = Numbers.Cooldown;
	SlotManaCostAtLevel100 = Numbers.ManaCostAtLevel100;
	SlotManaOnHitAtLevel100 = Numbers.ManaOnHitAtLevel100;
	SlotFervourCost = Numbers.FervourCost;
	SlotManaReserved = Numbers.ManaReserved;
	SlotUseTime = Numbers.UseTime;
}

float UCataclysmGameplayAbility::GetUseTime() const
{
	// THE SKILL'S OWN WHEN IT STATES ONE, THE DESIGNED SLOT'S WHEN IT DOES NOT, as the cooldown and the cost are read.
	if (UseTimeOverride > 0.0f)
	{
		return UseTimeOverride;
	}
	EnsureSlotNumbersLoaded();
	return SlotUseTime > 0.0f ? SlotUseTime : 1.0f;
}

float UCataclysmGameplayAbility::RefundManaPaidThisUse()
{
	const float Refund = LastManaTakenFromManaPool;
	LastManaTakenFromManaPool = 0.0f;
	UAbilitySystemComponent* AbilitySystem =
		CurrentActorInfo ? CurrentActorInfo->AbilitySystemComponent.Get() : nullptr;
	if (Refund <= 0.0f || !AbilitySystem)
	{
		return 0.0f;
	}
	AbilitySystem->ApplyModToAttribute(UCataclysmVitalAttributeSet::GetManaAttribute(), EGameplayModOp::Additive,
									   Refund);
	return Refund;
}

FString UCataclysmGameplayAbility::DisplayedName() const
{
	// NOTHING, RATHER THAN THE CLASS NAME. A box on the skill bar reading
	// "CataclysmUndesignedSkill_C" would be worse than one reading "Special",
	// and the caller is the one that knows which slot it is asking about.
	return FString();
}

FString UCataclysmGameplayAbility::DisplayedDescription() const
{
	return FString();
}

float UCataclysmGameplayAbility::GetBaseCooldown() const
{
	// NO COOLDOWN FOR THE ULTIMATE OF A CHARACTER HOLDING MANA WEAVER'S TEN-PIECE BONUS, ruled 2026-10-14: "Your
	// ultimate ability no longer has a cooldown." Here, the one place the base is read, so the check, the start, the
	// charges and the skill-used notice all agree. ABOVE THE OVERRIDE, so a skill stating a cooldown of its own has
	// none in that slot either. The character is the one this instance was granted to: `CurrentActorInfo`, read as
	// the member because `GetCurrentActorInfo` ensures on a class default object, which has none and keeps its
	// slot's figure.
	if (GetDesignedSlot() == ECataclysmAbilitySlot::Ultimate && CurrentActorInfo
		&& UltimateCostDoublesByARow(CurrentActorInfo->AbilitySystemComponent.Get()))
	{
		return 0.0f;
	}
	// A WORN ROW'S FIGURE REPLACES THE SKILL'S OWN AND THE SLOT'S: Gallows Chain's skill enchantment, DTH-WHP-S-6, ruled
	// 2026-12-13, "but its cooldown is 4 seconds". Read here, the one place the base is read, so the check, the start,
	// the charges and recovery all work from it. See `SkillCooldownSecondsStat`.
	if (const float SetByARow = CooldownSetByARow(); SetByARow > 0.0f)
	{
		return SetByARow;
	}
	if (CooldownOverride >= 0.0f)
	{
		return CooldownOverride;
	}
	EnsureSlotNumbersLoaded();
	return SlotCooldown;
}

const TCHAR* UCataclysmGameplayAbility::SkillCooldownSecondsStat = TEXT("skill_cooldown_seconds");

float UCataclysmGameplayAbility::CooldownSetByARow() const
{
	// THE MEMBER AND NOT `GetCurrentActorInfo`, for the reason `GetBaseCooldown` gives: a class default object has none.
	// ASKED ONLY WHEN SOME ROW STATES THE STAT AT ALL, since this is on the path of every press and of the skill bar.
	const UCataclysmAbilitySystemComponent* Mine = CurrentActorInfo
		? Cast<UCataclysmAbilitySystemComponent>(CurrentActorInfo->AbilitySystemComponent.Get())
		: nullptr;
	if (!Mine || !Mine->GetStatInputs(FName(SkillCooldownSecondsStat)))
	{
		return 0.0f;
	}
	return FMath::Max(0.0f, Mine->StatForSkill(FName(SkillCooldownSecondsStat), SkillTagsForStats(), 0.0f));
}

const TCHAR* UCataclysmGameplayAbility::UltimateCostDoublesInsteadOfCooldownStat =
	TEXT("ultimate_cost_doubles_instead_of_cooldown");

bool UCataclysmGameplayAbility::UltimateCostDoublesByARow(const UAbilitySystemComponent* AbilitySystem) const
{
	// THE SLOT FIRST, so no other skill asks the stat line at all: this is on the path of every press.
	if (GetDesignedSlot() != ECataclysmAbilitySlot::Ultimate)
	{
		return false;
	}
	const UCataclysmAbilitySystemComponent* Cataclysm = Cast<const UCataclysmAbilitySystemComponent>(AbilitySystem);
	return Cataclysm
		&& Cataclysm->StatForSkill(FName(UltimateCostDoublesInsteadOfCooldownStat), FGameplayTagContainer(), 0.0f)
			> 0.0f;
}

float UCataclysmGameplayAbility::UltimateCostDoublingFactor(const UAbilitySystemComponent* AbilitySystem) const
{
	if (!UltimateCostDoublesByARow(AbilitySystem))
	{
		return 1.0f;
	}
	// READ BEFORE THE PAYMENT, AND THE COUNT ADVANCES AFTER IT, as the Nth spell's is, so the first paid use costs
	// the cost as it is, the second twice it, the third four times it. Held to the cap by the component.
	const int32 Doublings = FMath::Clamp(
		Cast<const UCataclysmAbilitySystemComponent>(AbilitySystem)->UltimateCostDoublingsHeld(), 0,
		UCataclysmAbilitySystemComponent::MostUltimateCostDoublings);
	return static_cast<float>(1 << Doublings);
}

int32 UCataclysmGameplayAbility::LevelForCosts(const UAbilitySystemComponent* AbilitySystem, int32 AbilityLevel)
{
	// THE PLAYER'S ABILITY SYSTEM BELONGS TO ITS PLAYER STATE, which holds the
	// character's level; a creature's belongs to the creature. See the header.
	const ACataclysmPlayerState* Holder =
		AbilitySystem ? Cast<const ACataclysmPlayerState>(AbilitySystem->GetOwner()) : nullptr;
	return Holder ? Holder->GetCharacterLevel() : AbilityLevel;
}

const UAbilitySystemComponent* UCataclysmGameplayAbility::HoldersAbilitySystem() const
{
	return IsInstantiated() && CurrentActorInfo ? CurrentActorInfo->AbilitySystemComponent.Get() : nullptr;
}

float UCataclysmGameplayAbility::GetManaCost() const
{
	return ManaCostAtTheHoldersLevel(HoldersAbilitySystem());
}

float UCataclysmGameplayAbility::ManaCostAtTheHoldersLevel(const UAbilitySystemComponent* AbilitySystem) const
{
	const float AtLevel100 = [this]
	{
		if (ManaCostOverride >= 0.0f)
		{
			return ManaCostOverride;
		}
		EnsureSlotNumbersLoaded();
		return SlotManaCostAtLevel100;
	}();

	// THE CHARACTER'S LEVEL, NOT THE ABILITY'S, since issue #2749. This said
	// "GAS's ability level is this project's character level: the weapon slots
	// component grants each skill at the character's level", and neither half
	// was true: `UCataclysmWeaponSlotsComponent` grants every skill at ability
	// level 1 and nothing raised it, so every character paid the level 1 cost
	// at every level. `LevelForCosts` reads the level the holder has now.
	// AND THE SKILL'S OWN LEVEL RAISES IT, slowly, where it lowers the Fervour below: the owner, 2026-12-21, issue #3021.
	// Until then it lowered both.
	return UCataclysmSkillSlots::ManaCostAtLevel(AtLevel100, LevelForCosts(AbilitySystem, GetAbilityLevel()))
		* static_cast<float>(UCataclysmSkillLevels::ManaCostFactorOf(this));
}

const FGameplayTagContainer& UCataclysmGameplayAbility::SkillTagsForStats() const
{
	// NONE HERE, AND THE ONE SHARED EMPTY CONTAINER rather than a local, because
	// this hands back a reference. `UCataclysmSkillTemplate` overrides it with the
	// skill's own tags; an enemy's C++ ability has none and keeps this.
	return FGameplayTagContainer::EmptyContainer;
}

float UCataclysmGameplayAbility::ManaCostFor(
	const UAbilitySystemComponent* AbilitySystem, bool bForAUse) const
{
	// AT THE LEVEL OF THE CHARACTER ASKED ABOUT, which is `AbilitySystem`'s
	// holder, so a skill bar asking from a default object gets the same answer
	// as the ability charging the cost. Issue #2749.
	const float Base = ManaCostAtTheHoldersLevel(AbilitySystem);
	const UCataclysmAbilitySystemComponent* Cataclysm =
		Cast<const UCataclysmAbilitySystemComponent>(AbilitySystem);

	// "YOUR NEXT ABILITY COSTS NO MANA", AND NOTHING AT ALL, BEFORE ANY SHARE IS ADDED. Ruled 2026-10-17 (O8): while a
	// worn row's kept stacks hold their cap, a use of any slot but the basic attack is free, and the use spends them in
	// `UCataclysmSkillTemplate::CommitAndBegin`. Asked here, the one cost function, so the check, the payment and the
	// bar agree. Not for a call that says it is no use (`bForAUse` false), nor for a free start, which spends no stack.
	if (bForAUse && !bFreeRepeat && GetDesignedSlot() != ECataclysmAbilitySlot::BasicAttack && Cataclysm
		&& Cataclysm->NextAbilityIsFree())
	{
		return 0.0f;
	}

	// A PRICE A WORN ROW STATES IN PLACE OF THE ROW'S (DEM-AXE-U-5, 2026-12-13): see `ManaCostInPlaceOfTheRows`.
	if (const float Instead = ManaCostInPlaceOfTheRows(AbilitySystem); Instead >= 0.0f)
	{
		return Instead;
	}

	// THE Nth SPELL OF A WORN "EVERY Nth SPELL" ROW ADDS A SHARE OF THE MANA
	// HELD, on top of whatever the cost comes to below. Issue #1833, phase 2,
	// ruled 2026-09-24: PLUS rather than instead, because "instead" would make
	// the Nth cast cheaper whenever that share is below the normal cost. Asked
	// here, before the cast is paid for, because the count advances after. A
	// free spell pays the share too.
	const float NthSpellExtra = Cataclysm && UCataclysmSkillEffects::IsSpell(SkillTagsForStats())
		? Cataclysm->NthSpellExtraManaPercent() / 100.0f
			* Cataclysm->GetNumericAttribute(UCataclysmVitalAttributeSet::GetManaAttribute())
		: 0.0f;

	// AND A SHARE OF THE MAXIMUM MANA, ON TOP IN THE SAME WAY. Issue #1833,
	// ruled 2026-09-30: "Movement abilities cost 20%-50% of your maximum
	// mana" is `mana_cost_as_maximum_mana_percent` scoped to Slot.Movement,
	// PLUS the skill's own cost for the reason above: "instead" would make a
	// drawback cheaper whenever the share is below the normal cost. Asked with
	// this skill's tags, so the scope decides which skills pay it.
	const float MaximumManaShare = Cataclysm
		? FMath::Max(0.0f, Cataclysm->StatForSkill(FName(ManaCostAsMaximumManaPercentStat),
												  SkillTagsForStats(), 0.0f)) / 100.0f
			* Cataclysm->GetNumericAttribute(UCataclysmVitalAttributeSet::GetMaxManaAttribute())
		: 0.0f;

	const float Extra = NthSpellExtra + MaximumManaShare;

	// AND MANA WEAVER'S TEN-PIECE BONUS DOUBLES THE WHOLE OF IT, for the Ultimate slot only. Ruled 2026-10-14: the
	// full cost as worked out here, after the `mana_cost` rows and the two shares above, times 2 for each paid use
	// counted in the dungeon being walked. One for every other skill and every other character.
	const float Doubling = UltimateCostDoublingFactor(AbilitySystem);

	if (Base <= 0.0f)
	{
		// NOTHING TO SCALE. The Basic Attack and the Aura's activation are free,
		// and a stat cannot make a free skill cost something: every row in the
		// data reduces a cost or takes it away.
		return (Base + Extra) * Doubling;
	}

	if (!Cataclysm)
	{
		// An ability system this project did not make carries no stat line, so it
		// pays the skill's own cost. An enemy's abilities come through here too.
		return Base;
	}

	// THE SKILL'S OWN COST AS THE BASE, so the three buckets do the work: a More
	// multiplier below zero is "less mana", one above is "more mana", and the
	// removal kind of issue #1791 is "costs no mana".
	//
	// `StatAppliedTo` AND NOT `StatForSkill`, AND THE DIFFERENCE IS THE WHOLE
	// READING. `StatForSkill` takes its third argument as a FALLBACK for a
	// character with no row and otherwise runs the pipeline on the recorded
	// line's base, which for a stat with no attribute is zero -- so it answered
	// zero for every character that had a row at all. Four tests and a probe
	// caught it on 2026-09-17.
	//
	// WITH THE SKILL'S TAGS, which is what scopes "Your spells cost 10%-20% less
	// mana" to spells, and with the caster's current conditions, which is what
	// lets "while standing still" be judged as the cost is asked.
	const float Asked = Cataclysm->StatAppliedTo(
		FName(UCataclysmSkillSlots::ManaCostStat), SkillTagsForStats(), Base);

	// NEVER BELOW ZERO. A Less multiplier stops at -99%, so it cannot get here,
	// but a negative flat row could, and a cost below zero would pay a character
	// for casting.
	return (FMath::Max(0.0f, Asked) + Extra) * Doubling;
}

float UCataclysmGameplayAbility::FervourCostFor(
	const UAbilitySystemComponent* AbilitySystem) const
{
	if (!AbilitySystem || !AbilitySystem->HasAttributeSetForAttribute(
			UCataclysmClassResourceAttributeSet::GetClassResourceAttribute()))
	{
		return 0.0f;
	}
	// THE SKILL'S OWN FIGURE FIRST, AND THE SLOT'S WHEN IT STATES NONE. Issue #2801: Subjugate costs 30, every other
	// Ultimate its slot's 50. Every caller reads the cost here -- `CheckCost`, `ApplyCost`, the skill bar and the
	// refused press's line -- so they cannot disagree.
	// AND THE SKILL'S LEVEL LOWERS EITHER, here and nowhere else. Issue #2802: Subjugate's 30 is level 1's figure.
	const float LevelCost = static_cast<float>(UCataclysmSkillLevels::CostFactorOf(this));
	float Cost = 0.0f;
	if (FervourCostOverride >= 0.0f)
	{
		Cost = FervourCostOverride * LevelCost;
	}
	else
	{
		EnsureSlotNumbersLoaded();
		Cost = FMath::Max(0.0f, SlotFervourCost) * LevelCost;
	}

	// AND WHAT A ROW TAKES OFF IT, LAST, FLOORED AT NOUGHT. The Ravager tree rework of 2026-11-24, Thronged: "Your
	// Ultimate costs 5 less Fervour for each enemy within 4 metres of you when you use it". ASKED, with this skill's
	// tags and the character's state, because the row is scaled by the enemies standing near and a scaled row is never
	// folded into an attribute; the count is taken at the moment the cost is read, which is when it is checked and
	// when it is paid. A fallback of nought, so a character with no such row pays exactly what it paid before. Taken
	// off AFTER the level's factor, because the sentence states Fervour and not a share of the cost. A cost of nought
	// is not reduced, so nothing is asked for a skill with no Fervour cost.
	const UCataclysmAbilitySystemComponent* Cataclysm = Cast<const UCataclysmAbilitySystemComponent>(AbilitySystem);
	if (Cataclysm && Cost > 0.0f)
	{
		const float Less = Cataclysm->StatForSkill(FName(UltimateFervourCostReductionStat), SkillTagsForStats(), 0.0f);
		Cost = FMath::Max(0.0f, Cost - FMath::Max(0.0f, Less));
	}

	// AND NOTHING AT ALL FOR A SKILL THAT RAISES PERMANENT MINIONS WHEN TOO MUCH OF THE POOL IS RESERVED TO PAY FOR IT,
	// for a character with Reforged (the owner's Necromancer tree edit, 2026-12-21). Last, so the cost it judges is the
	// one that would be paid.
	return UCataclysmNecromancerArmy::CostsNoFervourForWantOfRoom(AbilitySystem->GetAvatarActor(), this, Cost) ? 0.0f
																											   : Cost;
}

float UCataclysmGameplayAbility::ManaReservationFor(const UAbilitySystemComponent* AbilitySystem) const
{
	EnsureSlotNumbersLoaded();
	// THE AURA SLOT'S FIGURE FOR A SKILL A ROW HOLDS AS AN AURA, whatever slot it was designed for: Burning Wrath's skill
	// enchantment, DEM-GAX-P-5, ruled by the coordinating session 2026-12-19, "Burning Wrath reserves the Aura slot's
	// figure". Asked here, where every reservation is priced, so a reprice (`RepriceAuraReservations`) keeps it rather
	// than asking the Support slot's nought. Read from the slot table, as the slot's own figure is.
	float SlotFigure = SlotManaReserved;
	if (ReservesAsAnAura(AbilitySystem))
	{
		const FCataclysmSkillSlotNumbers AuraSlot =
			UCataclysmSkillSlots::NumbersFor(UCataclysmSkillSlots::LoadGeneratedTable(), ECataclysmAbilitySlot::Aura);
		SlotFigure = AuraSlot.bFound ? AuraSlot.ManaReserved : 0.0f;
	}
	if (SlotFigure <= 0.0f)
	{
		return 0.0f;
	}
	// THE SKILL'S LEVEL AND MANA WEAVER'S DOUBLING ON THE STATED FIGURE, before the holder's reductions, as the
	// Fervour reserve takes its level's factor before `ReserveFor`. The doubling is one for every skill not designed
	// for the Ultimate slot, which is every toggled aura (the 2026-10-25 ruling Q7 keeps a skill's designed numbers on
	// any key).
	const float Stated = SlotFigure * static_cast<float>(UCataclysmSkillLevels::CostFactorOf(this))
		* UltimateCostDoublingFactor(AbilitySystem);
	return UCataclysmCommand::ManaReserveFor(AbilitySystem, Stated, SkillTagsForStats());
}

bool UCataclysmGameplayAbility::FervourCovers(
	const UAbilitySystemComponent* AbilitySystem, float Cost)
{
	if (Cost <= 0.0f)
	{
		return true;
	}
	return AbilitySystem
		&& AbilitySystem->GetNumericAttribute(
			   UCataclysmClassResourceAttributeSet::GetClassResourceAttribute()) >= Cost;
}

const TCHAR* UCataclysmGameplayAbility::FervourShortfallPaidFromHealthStat =
	TEXT("ultimate_fervour_shortfall_paid_from_health");

float UCataclysmGameplayAbility::FervourShortfallPaidFromHealth(
	const UAbilitySystemComponent* AbilitySystem, float Cost) const
{
	// "YOUR ULTIMATE" IS A SKILL MADE FOR THE ULTIMATE SLOT, on whichever key it sits, as the Fervour cost itself is.
	const UCataclysmAbilitySystemComponent* Cataclysm = Cast<const UCataclysmAbilitySystemComponent>(AbilitySystem);
	if (!Cataclysm || GetDesignedSlot() != ECataclysmAbilitySlot::Ultimate || FervourCovers(AbilitySystem, Cost)
		|| Cataclysm->TriggerCoolingDown(FName(FervourShortfallPaidFromHealthStat))
		|| Cataclysm->StatForSkill(FName(FervourShortfallPaidFromHealthStat), FGameplayTagContainer(), 0.0f) <= 0.0f)
	{
		return 0.0f;
	}
	return Cost - FMath::Max(0.0f, AbilitySystem->GetNumericAttribute(
									   UCataclysmClassResourceAttributeSet::GetClassResourceAttribute()));
}

const TCHAR* UCataclysmGameplayAbility::ManaCostAsCurrentHealthPercentStat =
	TEXT("mana_cost_as_current_health_percent");
const TCHAR* UCataclysmGameplayAbility::ManaCostAsMaximumManaPercentStat =
	TEXT("mana_cost_as_maximum_mana_percent");
const TCHAR* UCataclysmGameplayAbility::UltimateFervourCostReductionStat =
	TEXT("ultimate_fervour_cost_reduction");
const TCHAR* UCataclysmGameplayAbility::ManaCostAlsoTakenFromHealthPercentStat =
	TEXT("mana_cost_also_taken_from_health_percent");

float UCataclysmGameplayAbility::ManaCostPaidAsHealthPercent(
	const UAbilitySystemComponent* AbilitySystem) const
{
	const UCataclysmAbilitySystemComponent* Cataclysm =
		Cast<const UCataclysmAbilitySystemComponent>(AbilitySystem);
	if (!Cataclysm)
	{
		// AN ENEMY, OR ANY ABILITY SYSTEM WITH NO STAT LINE, pays as it always has.
		return 0.0f;
	}

	// ONLY A CAST THAT WOULD HAVE TAKEN MANA. See the declaration: the pool must
	// be mana, and the cost after this character's reductions must be above
	// nothing. The basic attack has no mana cost, so it never reaches the stat.
	if (CostPool(AbilitySystem) != UCataclysmVitalAttributeSet::GetManaAttribute()
		|| ManaCostFor(AbilitySystem) <= 0.0f)
	{
		return 0.0f;
	}

	// WITH THE SKILL'S TAGS AND THE CHARACTER'S CURRENT CONDITIONS, which is what
	// judges `mana_below` against the mana in hand now. A fallback of nothing, so
	// a character carrying no such row pays exactly as before.
	return FMath::Max(0.0f,
					  Cataclysm->StatForSkill(FName(ManaCostAsCurrentHealthPercentStat),
											  SkillTagsForStats(), 0.0f));
}

float UCataclysmGameplayAbility::GetManaOnHit() const
{
	// NO OVERRIDE PROPERTY, UNLIKE THE COST AND THE COOLDOWN. Those two exist
	// because a designed skill can differ from its slot; mana on hit belongs to
	// the basic attack alone, and the basic attack has no row of its own to
	// differ in -- it comes from the weapon, not from the skill matrix. One
	// would be a knob nothing could turn.
	EnsureSlotNumbersLoaded();
	// AT THE CHARACTER'S LEVEL, as the cost is, since issue #2749.
	return UCataclysmSkillSlots::ManaOnHitAtLevel(SlotManaOnHitAtLevel100,
												  LevelForCosts(HoldersAbilitySystem(), GetAbilityLevel()));
}

FGameplayAttribute UCataclysmGameplayAbility::CostPool(
	const UAbilitySystemComponent* AbilitySystem)
{
	// OUT OF HEALTH FOR A CHARACTER THAT TRADED ITS MANA POOL FOR ONE. Issue
	// #1067. The Masochist's Water to Blood: "every ability costs health instead
	// of mana."
	//
	// THE SAME NUMBER OUT OF A DIFFERENT POOL. The option converts the pool, not
	// the price, so a skill that cost 40 mana costs 40 health.
	if (UCataclysmSkillTemplate::ManaPoolBecomesHealth(AbilitySystem))
	{
		return UCataclysmVitalAttributeSet::GetHealthAttribute();
	}

	// AND FOR A CHARACTER WHOSE COST MOVED AND WHOSE POOL DID NOT. Issue #2228.
	// See `CostPaidFromHealthStat`. Asked with the character's state, so "while
	// below 50% HP" is judged now.
	const UCataclysmAbilitySystemComponent* Cataclysm =
		Cast<const UCataclysmAbilitySystemComponent>(AbilitySystem);
	return Cataclysm
			&& Cataclysm->StatForSkill(FName(CostPaidFromHealthStat),
									   FGameplayTagContainer(), 0.0f) > 0.0f
		? UCataclysmVitalAttributeSet::GetHealthAttribute()
		: UCataclysmVitalAttributeSet::GetManaAttribute();
}

const TCHAR* UCataclysmGameplayAbility::CostPaidFromHealthStat =
	TEXT("skill_cost_paid_from_health");

bool UCataclysmGameplayAbility::PoolCovers(
	const UAbilitySystemComponent* AbilitySystem, const FGameplayAttribute& Pool,
	float Cost)
{
	if (!AbilitySystem)
	{
		return false;
	}

	const float Held = AbilitySystem->GetNumericAttribute(Pool);
	if (Pool != UCataclysmVitalAttributeSet::GetHealthAttribute())
	{
		return Held >= Cost;
	}

	// NOTHING IS REFUSED WHILE HEALTH COSTS ARE NOTHING, which is The Last Drop below 20% health.
	if (UCataclysmSkillTemplate::HealthCostIsSuppressed(AbilitySystem))
	{
		return true;
	}

	// STRICTLY LESS THAN HEALTH CAN GIVE, WHERE MANA ASKS FOR AT LEAST: a cost that took a character to exactly zero
	// health would kill it, and no skill should be able to do that by being paid for. AND NEVER MORE THAN MAXIMUM HEALTH,
	// though the whole of it could be owed: Mana Weaver's ten-piece bonus doubles a cost up to thirty times, and what is
	// owed has no other ceiling.
	return Cost <= AbilitySystem->GetNumericAttribute(UCataclysmVitalAttributeSet::GetMaxHealthAttribute())
		&& Cost < UCataclysmHealthDebt::LargestCostTakenFrom(AbilitySystem, Held);
}

const TCHAR* UCataclysmGameplayAbility::CostPaidFromHealthWhenShortStat =
	TEXT("skill_cost_paid_from_health_when_short");

FGameplayAttribute UCataclysmGameplayAbility::PoolPaying(
	const UAbilitySystemComponent* AbilitySystem, float Cost, float* OutAmount)
{
	if (OutAmount)
	{
		*OutAmount = Cost;
	}
	const FGameplayAttribute Pool = CostPool(AbilitySystem);
	if (PoolCovers(AbilitySystem, Pool, Cost))
	{
		return Pool;
	}

	const UCataclysmAbilitySystemComponent* Cataclysm =
		Cast<const UCataclysmAbilitySystemComponent>(AbilitySystem);
	const FGameplayAttribute Shield = UCataclysmVitalAttributeSet::GetEnergyShieldAttribute();

	// A SHIELD THAT PROTECTS MANA PAYS WITH IT. "Your energy shield protects your mana instead of your health" (D1-5,
	// the new-code drawbacks' slice 4, 2026-12-18; H1 ruled by the coordinating session): the shield pays what it
	// holds and mana the rest, so a mana cost is covered when the two together cover it. Still mana's cost:
	// `ApplyCost` takes it through `UCataclysmRegeneration::LoseMana`, the shield first.
	if (Pool == UCataclysmVitalAttributeSet::GetManaAttribute()
		&& UCataclysmRegeneration::EnergyShieldProtectsMana(AbilitySystem)
		&& AbilitySystem->GetNumericAttribute(Shield) + AbilitySystem->GetNumericAttribute(Pool) >= Cost)
	{
		return Pool;
	}

	// AND HEALTH, AT THE ROW'S PRICE, WHEN MANA IS SHORT. Ruled 2026-10-06. See
	// `CostPaidFromHealthWhenShortStat`. Only for a cost that was mana's to pay,
	// and only when health stays above what is taken.
	const FGameplayAttribute Health = UCataclysmVitalAttributeSet::GetHealthAttribute();
	const float HealthForEachMana =
		Cataclysm && Pool == UCataclysmVitalAttributeSet::GetManaAttribute()
			? Cataclysm->StatForSkill(FName(CostPaidFromHealthWhenShortStat),
									  FGameplayTagContainer(), 0.0f)
			: 0.0f;
	if (HealthForEachMana > 0.0f && PoolCovers(AbilitySystem, Health, Cost * HealthForEachMana))
	{
		if (OutAmount)
		{
			*OutAmount = Cost * HealthForEachMana;
		}
		return Health;
	}
	return FGameplayAttribute();
}

bool UCataclysmGameplayAbility::CheckCost(
	const FGameplayAbilitySpecHandle Handle,
	const FGameplayAbilityActorInfo* ActorInfo,
	FGameplayTagContainer* OptionalRelevantTags) const
{
	// FOLLOW THROUGH'S REPEAT IS "AT NO COST". See `bFreeRepeat`. A free start that pays is asked as a press is.
	if (bFreeRepeat && !bFreeRepeatPaysCost)
	{
		return true;
	}

	if (!Super::CheckCost(Handle, ActorInfo, OptionalRelevantTags))
	{
		return false;
	}

	const UAbilitySystemComponent* AbilitySystem =
		ActorInfo ? ActorInfo->AbilitySystemComponent.Get() : nullptr;

	// FERVOUR FIRST, BEFORE ANY OF THE MANA ANSWERS BELOW RETURN. Issue #1478:
	// the Ultimate slot costs 50 Fervour, and that is a slot cost rather than a
	// mana cost, so a cast whose mana is free or paid in health still pays it.
	//
	// OR WHAT IS MISSING OF IT IS PAID WITH HEALTH, for the holder of Sanguine Ledger. See `FervourShortfallPaidFromHealth`.
	const float Fervour = FervourCostFor(AbilitySystem);
	if (!FervourCovers(AbilitySystem, Fervour) && FervourShortfallPaidFromHealth(AbilitySystem, Fervour) <= 0.0f)
	{
		return false;
	}

	// WHAT IT COSTS THIS CHARACTER, NOT WHAT THE SLOT STATES. Issue #1815. The
	// same function answers the payment below and the skill bar, so a cast this refuses is one the character really cannot pay for.
	const float Cost = ManaCostFor(AbilitySystem);
	if (Cost <= 0.0f)
	{
		// FREE IS ALLOWED WITH NO POOL AT ALL, which is what "your skills cost no
		// mana" has to mean: a character at nothing left still casts.
		return true;
	}

	if (!AbilitySystem)
	{
		return false;
	}

	// AND A CAST PAID IN HEALTH INSTEAD IS ALWAYS AFFORDABLE. Issues #1820 and #41.
	// It takes a share of CURRENT health, and `UCataclysmSkillTemplate::
	// PayHealthCost` stops that share at the last point of health, so there is no
	// amount of health too small to pay it from.
	if (ManaCostPaidAsHealthPercent(AbilitySystem) > 0.0f)
	{
		return true;
	}

	// OUT OF WHICHEVER POOL THIS CHARACTER PAYS FROM, asked of the function above
	// so that every payer asks exactly the same question. Issues
	// #1067 and #1901.
	return PoolPaying(AbilitySystem, Cost).IsValid();
}

void UCataclysmGameplayAbility::ApplyCost(
	const FGameplayAbilitySpecHandle Handle,
	const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo) const
{
	Super::ApplyCost(Handle, ActorInfo, ActivationInfo);

	UAbilitySystemComponent* AbilitySystem =
		ActorInfo ? ActorInfo->AbilitySystemComponent.Get() : nullptr;

	// THE SAME FIGURE `CheckCost` ALLOWED THE CAST ON. Issue #1815. Asking
	// `GetManaCost` here instead would charge the slot's number while the check
	// above used the character's, so a free cast would still empty a pool.
	// WHAT THIS CAST PAYS IN HEALTH INSTEAD, DECIDED HERE AND ONLY HERE. Issues
	// #1820 and #41. See `ManaCostPaidAsHealthPercentThisCast`: asked after the
	// mana below were taken, the answer could change with the mana it took.
	// Cleared first, so a cast that pays in mana never carries the last one's.
	LastManaCostPaidAsHealthPercent = ManaCostPaidAsHealthPercent(AbilitySystem);

	// AND WHAT THE EDICT OF ABSTINENCE TAKES FROM HEALTH BESIDE THE MANA, CLEARED HERE BEFORE ANY RETURN BELOW and set
	// only once mana has been taken. 2026-10-23, G7c. See `ManaAlsoTakenAsHealthThisCast`.
	LastManaAlsoTakenAsHealth = 0.0f;

	// AND WHAT THIS USE TAKES FROM THE MANA POOL, for `RefundManaPaidThisUse`: cleared here, set below once taken.
	LastManaTakenFromManaPool = 0.0f;

	// AND WHAT OF THE MANA COST HEALTH PAYS, AND OF THE FERVOUR, both taken by `UCataclysmSkillTemplate::PayHealthCost`.
	LastManaCostMovedOntoHealth = 0.0f;
	const float FervourAsked = FervourCostFor(AbilitySystem);
	LastFervourShortfall = FervourShortfallPaidFromHealth(AbilitySystem, FervourAsked);
	if (LastFervourShortfall > 0.0f)
	{
		if (UCataclysmAbilitySystemComponent* Waiting = Cast<UCataclysmAbilitySystemComponent>(AbilitySystem))
		{
			Waiting->StartWait(FName(FervourShortfallPaidFromHealthStat), FervourShortfallEverySeconds);
		}
	}

	// THE FERVOUR `CheckCost` ASKED FOR, TAKEN BEFORE THE MANA ANSWERS RETURN.
	// Issue #1478. See `FervourCostFor`. LESS WHAT HEALTH PAYS FOR, so what is spent is what was held.
	const float Fervour = FervourAsked - LastFervourShortfall;
	if (AbilitySystem && Fervour > 0.0f)
	{
		const FCataclysmFervourSource FervourLogSource(AbilitySystem, TEXT("skill cost"));
		AbilitySystem->ApplyModToAttribute(
			UCataclysmClassResourceAttributeSet::GetClassResourceAttribute(),
			EGameplayModOp::Additive, -Fervour);
		FervourPaidThisCommit += Fervour;

		// A CLASS-RESOURCE COST PAID IS A RESOURCE CONSUMED, once per payment
		// whatever its size. Issue #1833 group D part 5, ruled 2026-10-01. The mana
		// below is not: mana is every class's pool, and counting it would fire on
		// every cast.
		if (UCataclysmAbilitySystemComponent* Paying =
				Cast<UCataclysmAbilitySystemComponent>(AbilitySystem))
		{
			Paying->NoteResourceConsumed(Fervour, &SkillTagsForStats());

			// AND FERVOUR SPENT, with the amount and the skill's tags: the Death trees' slice C3a (2026-11-25).
			// `resource_consumed` also fires for a next-use charge spent, so it cannot stand for Fervour.
			Paying->NoteFervourSpent(Fervour, &SkillTagsForStats());

			// AND A SPEND, for Crimson Tide's heal for every 10 Fervour spent or drained (2026-11-25).
			FCataclysmWarFervour::NoteFervourSpentOrDrained(Paying, Fervour);
		}
	}

	const float Cost = ManaCostFor(AbilitySystem);
	if (Cost <= 0.0f)
	{
		return;
	}

	if (!AbilitySystem)
	{
		return;
	}

	// INSTEAD OF MANA MEANS NO MANA IS TAKEN. The health is taken by
	// `UCataclysmSkillTemplate::PayHealthCost`, beside every other health cost.
	if (LastManaCostPaidAsHealthPercent > 0.0f)
	{
		return;
	}

	// Applied directly rather than through a Gameplay Effect asset. There is no
	// authored asset per slot to carry a magnitude that comes from a generated
	// table, and an effect built at runtime for every activation would allocate
	// on every button press. When enchantments that change a skill's mana cost
	// are built -- four of them exist in the data -- this is where they hook in.
	//
	// OUT OF WHICHEVER POOL THIS CHARACTER PAYS FROM, and `CheckCost` above has
	// already refused the cast if no pool could cover it. Issue #1067.
	//
	// A COST PAID FROM THE SHIELD IS NOT DAMAGE, ruled on 2026-09-24 under the
	// owner's delegation, issue #1515. Written straight onto the attribute, it
	// passes none of the damage path: the shield's refill wait, which restarts
	// only on damage taken, does not restart, and emptying the shield this way
	// is not "breaking" it, so Sacrificial Ward and anything else that answers a
	// break never hears of it.
	//
	// WHAT IS TAKEN IS WHAT `PoolPaying` SAYS, which is the cost for every pool
	// but health paid because mana was short. Ruled 2026-10-06.
	float Charged = Cost;
	const FGameplayAttribute Pool = PoolPaying(AbilitySystem, Cost, &Charged);
	if (Pool.IsValid())
	{
		const FCataclysmFervourSource FervourLogSource(AbilitySystem, TEXT("skill cost"));

		// A MANA COST GOES THROUGH THE ONE HELPER THAT TAKES MANA, which takes it from the shield first for a
		// character whose shield protects its mana (D1-5, 2026-12-18) and from mana alone for everyone else. What
		// mana itself paid is what the two records below are of: "mana cost" is the mana actually taken from the mana
		// pool (2026-10-23), so the shield's part owes nothing.
		if (Pool == UCataclysmVitalAttributeSet::GetManaAttribute())
		{
			Charged = UCataclysmRegeneration::LoseMana(*AbilitySystem, Charged);
		}
		else
		{
			// HEALTH IS NOT TAKEN HERE. It is a health cost like every other since the owner's Masochist tree edit of
			// 2026-12-21, so `UCataclysmSkillTemplate::PayHealthCost` takes it, whole and before the rest.
			LastManaCostMovedOntoHealth = Charged;
		}

		// THE EDICT OF ABSTINENCE: A SHARE OF THE MANA JUST TAKEN, RECORDED AS AN AMOUNT, ONLY WHEN THE POOL PAYING WAS
		// MANA. 2026-10-23, G7c. "Mana cost" is the mana actually taken from the mana pool, ruled 2026-10-23, so a cost
		// paid from health or the energy shield owes nothing. `UCataclysmSkillTemplate::PayHealthCost` takes it, beside
		// every other health cost. Asked with the skill's tags, as Desperate Measures' share is; a fallback of nothing.
		const UCataclysmAbilitySystemComponent* Cataclysm = Cast<const UCataclysmAbilitySystemComponent>(AbilitySystem);
		if (Pool == UCataclysmVitalAttributeSet::GetManaAttribute())
		{
			LastManaTakenFromManaPool = Charged;
		}
		if (Cataclysm && Pool == UCataclysmVitalAttributeSet::GetManaAttribute())
		{
			LastManaAlsoTakenAsHealth = Charged
				* FMath::Max(0.0f, Cataclysm->StatForSkill(FName(ManaCostAlsoTakenFromHealthPercentStat),
													 SkillTagsForStats(), 0.0f))
				/ 100.0f;
		}
	}
}

bool UCataclysmGameplayAbility::CheckCooldown(
	const FGameplayAbilitySpecHandle Handle,
	const FGameplayAbilityActorInfo* ActorInfo,
	FGameplayTagContainer* OptionalRelevantTags) const
{
	// NOR DOES IT WAIT FOR THE COOLDOWN THE KILLING USE STARTED, which is still
	// running when the repeat is made. See `bFreeRepeat`.
	if (bFreeRepeat)
	{
		return true;
	}

	// THE KEY'S TAG AND THE KEY'S CHARGES, AND THE DESIGNED SLOT'S LENGTH. Issue #837 layer 3. The owner, 2026-10-25:
	// "Each skill its own cooldown". A key holds one skill, so keying the tag and the charges by the key keeps two
	// skills made for one slot apart; `GetBaseCooldown` reads the length from `GetDesignedSlot`, so an Ultimate on the
	// Heavy key waits 20 seconds under `Cooldown.Heavy`, and a Heavy skill on the Aura key 1.5 seconds under
	// `Cooldown.Aura` (Q-L3a). An aura's own length is nought, so it returns just below, waiting for nothing, whatever its key's tag.
	const FGameplayTag Tag = UCataclysmSkillSlots::CooldownTag(Slot);
	if (!Tag.IsValid() || GetBaseCooldown() <= 0.0f)
	{
		// No cooldown at all. True for the Basic Attack, which is automatic, and
		// the Aura, which is a toggle.
		return true;
	}

	const UAbilitySystemComponent* AbilitySystem =
		ActorInfo ? ActorInfo->AbilitySystemComponent.Get() : nullptr;
	if (!AbilitySystem)
	{
		return false;
	}

	// THE DELAY BETWEEN TWO USES OF A SKILL WITH CHARGES IS NOT ASKED HERE but where a key's press is passed on,
	// `UCataclysmAbilitySystemComponent::ProcessAbilityInput`: the owner's words are "between presses", and a use that
	// no key made (a test, a triggered skill) is not a press.
	const UCataclysmAbilitySystemComponent* Cataclysm =
		Cast<const UCataclysmAbilitySystemComponent>(AbilitySystem);

	// REFUSED ONLY WHEN NO CHARGE IS LEFT. Issue #1833, skill charges. A skill
	// holds one use unless a row adds more, and a running cooldown with no
	// charge recorded counts as that one spent, so a skill with no row is
	// refused exactly while its cooldown tag is held, as it always was.
	const bool bRefused = Cataclysm
		? Cataclysm->SkillChargesHeld(Slot, SkillTagsForStats()) <= 0
		: AbilitySystem->HasMatchingGameplayTag(Tag);
	if (bRefused)
	{
		// BORROWED STEP: a movement skill with no charge left may still be used, while the Fervour it costs is held.
		// The Death trees' slice C3c (2026-11-25). `ApplyCooldown` takes the Fervour and leaves the cooldown running.
		const float Borrowed = FervourToUseOnCooldown(AbilitySystem);
		const FGameplayAttribute Pool = UCataclysmClassResourceAttributeSet::GetClassResourceAttribute();
		if (Borrowed > 0.0f && AbilitySystem->HasAttributeSetForAttribute(Pool)
			&& AbilitySystem->GetNumericAttribute(Pool) >= Borrowed)
		{
			return true;
		}
		if (OptionalRelevantTags)
		{
			OptionalRelevantTags->AddTag(Tag);
		}
		return false;
	}
	return true;
}

const TCHAR* UCataclysmGameplayAbility::MovementOnCooldownFervourCostStat = TEXT("movement_on_cooldown_fervour_cost");

float UCataclysmGameplayAbility::FervourToUseOnCooldown(const UAbilitySystemComponent* AbilitySystem) const
{
	const UCataclysmAbilitySystemComponent* Cataclysm = Cast<const UCataclysmAbilitySystemComponent>(AbilitySystem);
	if (!Cataclysm || GetDesignedSlot() != ECataclysmAbilitySlot::Movement)
	{
		return 0.0f;
	}
	return FMath::Max(0.0f, Cataclysm->StatForSkill(FName(MovementOnCooldownFervourCostStat), SkillTagsForStats(), 0.0f));
}

float UCataclysmGameplayAbility::CooldownAfterReduction(
	const UAbilitySystemComponent* AbilitySystem, float BaseCooldown,
	const FGameplayTagContainer& SkillTags)
{
	const FGameplayAttribute Reduction =
		UCataclysmCombatAttributeSet::GetCooldownReductionAttribute();
	if (!AbilitySystem || !AbilitySystem->HasAttributeSetForAttribute(Reduction))
	{
		return BaseCooldown;
	}

	// THE REDUCTION IS ASKED FOR, AND THEN IT DIVIDES -- THE SAME TWO STEPS THE
	// ATTRIBUTE ROUTE ALWAYS TOOK. Issue #2000. The first attempt at this, in
	// issue #1981, worked the whole interval out in one go through
	// `UCataclysmStatPipeline::EvaluateRate` (deleted by issue #2004), whose
	// divisor was built from the INCREASES bucket. The game's data puts cooldown reduction in the FLAT
	// bucket -- the `Haste` affix is `ValueKind` flat -- so the gear was read as
	// nothing and the Efficacy attribute, which exists only to SCALE a base
	// something else supplied, was read as the reduction itself.
	//
	// `StatForSkill` AND NOT `StatAppliedTo`, and the difference matters here in
	// the opposite direction from usual. The third argument is a FALLBACK used
	// only when nothing was recorded, so a character with rows is evaluated on
	// its own recorded base -- which for this stat is nought, because no class
	// line names it, and the flat rows ARE the value. A figure handed in as the
	// base would be added to them.
	//
	// THE ATTRIBUTE IS THE FALLBACK, so an ability system with no recorded stat
	// line -- every enemy, and a player before its first refresh -- reads exactly
	// what it read before any of this.
	//
	// AND THE FLOOR COMES WITH `FinalCooldown`. `CooldownDivisor` clamps the
	// increases at nought, so a negative reduction lengthens nothing. Issue
	// #1995 wanted that guaranteed on both routes; routing through here is what
	// guarantees it, rather than a second floor written somewhere else.
	const UCataclysmAbilitySystemComponent* Cataclysm =
		Cast<const UCataclysmAbilitySystemComponent>(AbilitySystem);
	const float ReductionPercent = Cataclysm
		? Cataclysm->StatForSkill(FName(TEXT("cooldown_reduction")), SkillTags,
								  AbilitySystem->GetNumericAttribute(Reduction))
		: AbilitySystem->GetNumericAttribute(Reduction);

	// A HEAVY'S AND A SPECIAL'S INCREASED ATTACK SPEED, ADDED INTO THE SAME SUM. Ruled by the owner on 2026-12-13:
	// "It also shortens Heavy and Special cooldowns, added into the same bucket as cooldown reduction so the two do not
	// multiply." Percentage points, as the reduction is, so +50% attack speed and 50 reduction are worth the same. The
	// slot is the skill's own `Slot.*` tag; a scoped attack speed row reaches only the skills its tags name. The sum is
	// clamped at nought by `FinalCooldown` below, so a reduced attack speed cancels reduction and lengthens nothing.
	const bool bHeavyOrSpecial =
		SkillTags.HasTagExact(CataclysmAbilitySlots::Tag(ECataclysmAbilitySlot::Heavy))
		|| SkillTags.HasTagExact(CataclysmAbilitySlots::Tag(ECataclysmAbilitySlot::Special));
	const float AttackSpeedPercent = bHeavyOrSpecial
		? UCataclysmBasicAttack::AttackSpeedIncreasesFor(Cataclysm, SkillTags) * 100.0f
		: 0.0f;
	const float Percent = ReductionPercent + AttackSpeedPercent;

	// AND HOW MUCH FASTER IT RECOVERS, A DIVISOR OF ITS OWN. Issues #1820 and #41, ruled 2026-10-08 for the dungeon
	// rule Fragmented Reality. `cooldown_recovery` is `FinalCooldown`'s more multiplier, which nothing fed until
	// this: 50 divides the cooldown by 1.5 whatever the reduction above is, where 50 more reduction would divide by
	// 1.5 only for a character holding none. Asked with the skill's tags, as the reduction is. The fallback is
	// nought: the stat has no attribute. FLOORED AT NOUGHT, so a negative sum lengthens nothing.
	const float Recovery = Cataclysm
		? Cataclysm->StatForSkill(
			  FName(UCataclysmSkillSlots::CooldownRecoveryStat), SkillTags, 0.0f)
		: 0.0f;

	// A PERCENTAGE BECOMES A FRACTION HERE. The stat holds 12 for a 12% affix
	// and FinalCooldown wants 0.12, and this is the only place the two meet.
	const float Reduced = UCataclysmCombatAttributeSet::FinalCooldown(
		BaseCooldown, Percent / 100.0f, 1.0f + FMath::Max(Recovery, 0.0f) / 100.0f);

	// AND THEN IT IS LENGTHENED, BY A SEPARATE STAT. Issue #1994, ruled
	// 2026-09-23: Base x (1 + lengthening) / divisor, two factors. Five drawback
	// sentences need it, "Ultimate cooldowns increased by 100%-500%" among
	// them. Asked with the skill's tags for the reason the reduction is, so a
	// row scoped to a slot lengthens only that slot. The fallback is nought:
	// the stat has no attribute, so a character with nothing recorded -- every
	// enemy, and a player before its first refresh -- is lengthened by nothing.
	const float Lengthening = Cataclysm
		? Cataclysm->StatForSkill(
			  FName(UCataclysmSkillSlots::CooldownLengtheningStat), SkillTags, 0.0f)
		: 0.0f;
	return Reduced
		* UCataclysmCombatAttributeSet::CooldownLengthFactor(Lengthening / 100.0f);
}

bool UCataclysmGameplayAbility::CooldownIsSkipped(
	const UAbilitySystemComponent* AbilitySystem) const
{
	const UCataclysmAbilitySystemComponent* Cataclysm =
		Cast<const UCataclysmAbilitySystemComponent>(AbilitySystem);
	if (!Cataclysm)
	{
		// An ability system this project did not make carries no stat line, so
		// it has no chance to skip anything. An enemy's abilities come through
		// here too.
		return false;
	}

	// ASKED FOR, NOT READ. Issue #973. The only source of this stat is a passive
	// node carrying a health condition, so the gameplay attribute holds zero at
	// all times by design and reading it would find the node doing nothing.
	// `StatForSkill` runs the pipeline again with the character's health in hand.
	//
	// AN EMPTY TAG CONTAINER, AND THAT IS HONEST RATHER THAN LAZY. A skill's
	// tags live on `UCataclysmSkillTemplate::SkillTags`, which is a subclass of
	// this one, and an enemy's C++ ability has none at all -- so this function
	// has no tags it can truthfully supply. Empty means every unscoped modifier
	// applies, which is every source this stat has. A node that scoped it to
	// some skills would need the tags threaded here first, and would not work
	// silently in the meantime: it would simply not apply.
	const float Chance = Cataclysm->StatForSkill(
		FName(TEXT("cooldown_skip_chance")), FGameplayTagContainer(),
		/*Fallback=*/0.0f);
	if (Chance <= 0.0f)
	{
		// NO ROLL AT ALL FOR A CHARACTER WITH NO CHANCE, which is every
		// character in the game that has not spent a point on that node. This is
		// on the path of every skill use, and a roll nobody can win is waste.
		return false;
	}

	// PINNED BY A CONSOLE VARIABLE WHEN ONE IS SET, the same way the critical
	// strike roll is and for the same reason: a test asserting that a skill did
	// or did not go on cooldown would otherwise pass most of the time and fail
	// the rest, which is worse than failing.
	const float Pinned = CVarCooldownSkipRoll.GetValueOnAnyThread();
	const float Roll = Pinned >= 0.0f ? Pinned : CataclysmPercentDraw::Draw();

	// STRICTLY LESS THAN, so a roll of 100 never skips and a chance of 0 never
	// does either. The critical strike roll reads the same way.
	// SINCE #2201 the roll is drawn by `CataclysmPercentDraw::Draw`, which is
	// below 100, so a roll of 100 comes only from the pin and a chance of 100
	// skips on every drawn roll.
	return Roll < Chance;
}

void UCataclysmGameplayAbility::ApplyCooldown(
	const FGameplayAbilitySpecHandle Handle,
	const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo) const
{
	// THE KEY'S TAG, AS `CheckCooldown` WAITS FOR IT, and the designed slot's length. See there. Issue #837 layer 3.
	const FGameplayTag Tag = UCataclysmSkillSlots::CooldownTag(Slot);
	if (GetBaseCooldown() <= 0.0f || !Tag.IsValid())
	{
		return;
	}

	UAbilitySystemComponent* AbilitySystem =
		ActorInfo ? ActorInfo->AbilitySystemComponent.Get() : nullptr;
	if (!AbilitySystem)
	{
		return;
	}

	// BORROWED STEP'S USE: a movement skill used with no charge left, which `CheckCooldown` let through on the Fervour
	// held. The Death trees' slice C3c (2026-11-25). Its cooldown RUNS ON AS IT WAS, a judgement of that slice: the use
	// borrowed is not a use that starts another. The Fervour is taken here, where the use is known to be one, and is a
	// spend like any cost: `resource_consumed` and `fervour_spent`, as `ApplyCost` raises them. A skill with no such
	// cost, or a use with a charge in hand, goes on below exactly as before.
	if (UCataclysmAbilitySystemComponent* Borrowing = Cast<UCataclysmAbilitySystemComponent>(AbilitySystem))
	{
		const float Borrowed = FervourToUseOnCooldown(Borrowing);
		const FGameplayAttribute Pool = UCataclysmClassResourceAttributeSet::GetClassResourceAttribute();
		if (Borrowed > 0.0f && Borrowing->SkillChargesHeld(Slot, SkillTagsForStats()) <= 0
			&& Borrowing->HasAttributeSetForAttribute(Pool) && Borrowing->GetNumericAttribute(Pool) >= Borrowed)
		{
			const FCataclysmFervourSource FervourLogSource(Borrowing, TEXT("cooldown borrowed"));
			Borrowing->ApplyModToAttribute(Pool, EGameplayModOp::Additive, -Borrowed);
			FervourPaidThisCommit += Borrowed;
			Borrowing->NoteResourceConsumed(Borrowed, &SkillTagsForStats());
			Borrowing->NoteFervourSpent(Borrowed, &SkillTagsForStats());
			// A BORROWED USE IS SPACED AS A CHARGE IS, so a held key cannot borrow on every frame. See `CheckCooldown`.
			Borrowing->NoteSkillChargeUsed(Slot);
			return;
		}

		// A USE OF A SKILL HOLDING MORE THAN ONE CHARGE STARTS THE DELAY BEFORE THE NEXT, whether or not a cooldown is
		// then skipped or worked out to nothing below. AND SO DOES A USE OF ONE THAT MAY BORROW A USE ON FERVOUR, whose
		// next use may come on the next frame by borrowing. A skill of one charge that cannot borrow is spaced by its
		// cooldown, as before.
		if (Borrowing->SkillChargesMaximum(SkillTagsForStats()) > 1 || Borrowed > 0.0f)
		{
			Borrowing->NoteSkillChargeUsed(Slot);
		}
	}

	// AND THE CHANCE THE SKILL DOES NOT GO ON COOLDOWN AT ALL. Issue #973. The
	// Masochist's The Catalyst node: "While at or below 5% health, your skills
	// have a 5% chance per point not to go on cooldown."
	//
	// BEFORE THE LENGTH IS WORKED OUT, because a cooldown that does not happen
	// has no length. Everything below this line builds and applies the effect.
	if (CooldownIsSkipped(AbilitySystem))
	{
		return;
	}

	// THE CHARACTER'S COOLDOWN REDUCTION, AND UNTIL ISSUE #895 THIS WAS THE BASE
	// LENGTH. UCataclysmCombatAttributeSet::FinalCooldown was written,
	// documented and tested, and nothing called it, so every cooldown in the
	// game waited its full time however much reduction the player was wearing.
	float Seconds = CooldownAfterReduction(
		AbilitySystem, GetBaseCooldown(), SkillTagsForStats());

	// AND A SPELL SPENDS ITS NEXT-SPELL COOLDOWN CHARGES, AFTER THE REDUCTION.
	// Issue #1833, the cooldown reduction action: "Each spell cast reduces your
	// next spell cooldown by 0.5-1.5 seconds". Seconds off the figure, floored
	// at nothing. The cast that granted a charge has already been through here:
	// `CommitAndBegin` commits the cooldown before it notes the spell cast.
	const FGameplayTag SpellTag = FGameplayTag::RequestGameplayTag(
		FName(TEXT("Type.Spell")), /*ErrorIfNotFound=*/false);
	if (SpellTag.IsValid() && SkillTagsForStats().HasTag(SpellTag))
	{
		if (UCataclysmAbilitySystemComponent* Cataclysm =
				Cast<UCataclysmAbilitySystemComponent>(AbilitySystem))
		{
			Seconds = FMath::Max(0.0f, Seconds - Cataclysm->SpendNextSpellCooldownSeconds());
		}
	}
	if (Seconds <= 0.0f)
	{
		return;
	}

	// ONE CHARGE SPENT, AND ITS RECHARGE STARTED ONLY IF NONE IS RUNNING.
	// Issue #1833, skill charges: charges recover one at a time, ruled
	// 2026-09-25 under the owner's delegation, so a second use while the first
	// recharges joins the queue rather than starting a second clock. A skill
	// with one charge spends it and starts its cooldown here, as before.
	if (UCataclysmAbilitySystemComponent* Cataclysm =
			Cast<UCataclysmAbilitySystemComponent>(AbilitySystem))
	{
		Cataclysm->SpendSkillCharge(Slot, SkillTagsForStats(), Seconds);
		return;
	}
	ApplyCooldownEffect(AbilitySystem, Tag, Seconds);
}

void UCataclysmGameplayAbility::ApplyCooldownEffect(
	UAbilitySystemComponent* AbilitySystem, const FGameplayTag& Tag, float Seconds)
{
	if (!AbilitySystem || !Tag.IsValid() || Seconds <= 0.0f)
	{
		return;
	}

	// A duration effect that grants the slot's cooldown tag and nothing else.
	// Built here rather than authored as an asset for the same reason as the
	// cost: the duration comes from a generated table, and there is no asset per
	// slot to put it in.
	//
	// ONE NAME PER COOLDOWN APPLIED, RATHER THAN ONE PER SLOT. Issue #1501.
	// This built every cooldown under `Cooldown_<tag>`, and asking Unreal for an
	// object whose name is already taken does not give a second object: it
	// destroys the existing one in place and constructs the new one at its
	// address. Two characters using the same skill, or one character whose
	// cooldown was reapplied, each destroyed an effect that was still running on
	// somebody.
	//
	// THIS ONE COULD NOT CRASH THE WAY THE STATUS EFFECTS IN
	// `UCataclysmSkillEffects` DID, because it carries no attribute modifiers
	// and so leaves no raw pointers in anyone's attribute aggregator. The object
	// lifetime was wrong for the same reason and is corrected the same way.
	UObject* EffectOuter = GetTransientPackage();
	UGameplayEffect* Effect = NewObject<UGameplayEffect>(
		EffectOuter,
		MakeUniqueObjectName(
			EffectOuter, UGameplayEffect::StaticClass(),
			FName(*FString::Printf(TEXT("Cooldown_%s"), *Tag.ToString()))));
	Effect->DurationPolicy = EGameplayEffectDurationType::HasDuration;
	Effect->DurationMagnitude = FGameplayEffectModifierMagnitude(FScalableFloat(Seconds));

	UTargetTagsGameplayEffectComponent& TagsComponent =
		Effect->FindOrAddComponent<UTargetTagsGameplayEffectComponent>();
	FInheritedTagContainer Granted;
	Granted.Added.AddTag(Tag);
	TagsComponent.SetAndApplyTargetTagChanges(Granted);

	AbilitySystem->ApplyGameplayEffectToSelf(
		Effect, /*Level=*/1.0f, AbilitySystem->MakeEffectContext());
}
