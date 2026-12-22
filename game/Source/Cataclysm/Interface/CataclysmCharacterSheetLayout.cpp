// Copyright Stephen Dubois. All Rights Reserved.

#include "Interface/CataclysmCharacterSheetLayout.h"

#include "AbilitySystemComponent.h"
#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmAllResistanceAttributeSet.h"
#include "AbilitySystem/CataclysmClassResourceAttributeSet.h"
#include "AbilitySystem/CataclysmCombatAttributeSet.h"
#include "AbilitySystem/CataclysmDamageCalculation.h"
#include "AbilitySystem/CataclysmRegeneration.h"
// The pipeline the attribute tooltip evaluates a stat through, with and without the attribute. Issue #2815.
#include "AbilitySystem/CataclysmStatPipeline.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "Character/CataclysmPassiveTree.h"
#include "Character/CataclysmPlayerClassStats.h"
// The rows the attribute tooltip is written from. Issue #2815.
#include "Data/CataclysmDataRows.h"
#include "Engine/DataTable.h"
#include "Items/CataclysmItem.h"
#include "Items/CataclysmEquipmentComponent.h"
#include "Items/CataclysmDropRoll.h"
#include "Items/CataclysmDroppedItem.h"
#include "Items/CataclysmGems.h"
#include "Player/CataclysmEmpireTree.h"
#include "Player/CataclysmPowerScore.h"

namespace
{
	using FVital = UCataclysmVitalAttributeSet;
	using FCombat = UCataclysmCombatAttributeSet;
	using FResource = UCataclysmClassResourceAttributeSet;

	/** One attribute off a component, or zero when it has no such set. */
	float Read(const UAbilitySystemComponent* ASC,
			   const FGameplayAttribute& Attribute)
	{
		if (ASC == nullptr || !Attribute.IsValid()
			|| !ASC->HasAttributeSetForAttribute(Attribute))
		{
			return 0.0f;
		}

		return ASC->GetNumericAttribute(Attribute);
	}

	/**
	 * One sheet stat off a component, by the name the class tables use.
	 *
	 * THROUGH `StatToAttribute` AND NOT THROUGH A SECOND LIST. That map is
	 * already the one place a stat name is paired with its attribute -- the
	 * class stat lines, the affixes and the passive effects all go through it --
	 * and a copy here is how the sheet would come to read a different attribute
	 * from the one gear writes.
	 */
	float ReadStat(const UAbilitySystemComponent* ASC, const FString& Stat)
	{
		const TMap<FString, FGameplayAttribute>& Map =
			UCataclysmPlayerClassStats::StatToAttribute();

		if (const FGameplayAttribute* Found = Map.Find(Stat))
		{
			// AND WHAT THE STAT REFRESH COULD NOT FOLD INTO THE ATTRIBUTE: a row scaled or conditioned on the
			// character's state now, such as armour per floor cleared. Issue #2183. The attribute stays the starting
			// point, so a Shred or another debuff on it is kept, as the resistance lines keep it (2026-10-18).
			const float Attribute = Read(ASC, *Found);
			const UCataclysmAbilitySystemComponent* Cataclysm = Cast<UCataclysmAbilitySystemComponent>(ASC);
			return Cataclysm ? Cataclysm->AttributeWithWhatWasNotFolded(FName(*Stat), Attribute) : Attribute;
		}

		return 0.0f;
	}

	/**
	 * The share of a cooldown that `Points` of cooldown reduction take off, as a percentage: 10.7 for 12 points.
	 *
	 * THE STAT HOLDS PERCENTAGE POINTS AND `DisplayedCooldownReduction` WANTS A FRACTION, so it is divided by a hundred
	 * here, as `UCataclysmGameplayAbility::CooldownAfterReduction` divides it for a real cooldown. Until 2026-12-21 the
	 * sheet handed the points over as they were, so a character with one 12% affix read 92.3% where its cooldowns were
	 * 10.7% shorter. Found by reading while the sheet's stat sources were written.
	 */
	float ShownCooldownReduction(float Points)
	{
		return FCombat::DisplayedCooldownReduction(Points / 100.0f);
	}

	/** "412 of 606": what is in the pool, and the maximum `FigureFor` reads. */
	FString PoolValue(const UAbilitySystemComponent* ASC,
					  const FGameplayAttribute& Current,
					  const FString& MaximumStat)
	{
		return FString::Printf(
			TEXT("%s of %s"),
			*UCataclysmCharacterSheetLayout::Number(Read(ASC, Current)),
			*UCataclysmCharacterSheetLayout::Number(
				UCataclysmCharacterSheetLayout::FigureFor(MaximumStat, ASC)));
	}

	const FString ResistancePrefix = TEXT("resistance_");
	const FString DamageVsPrefix = TEXT("damage_vs_");

	/** "resistance_war" becomes "War"; empty when it is not one of the eight. */
	FName DamageTypeFromStat(const FString& Stat, const FString& Prefix)
	{
		if (!Stat.StartsWith(Prefix))
		{
			return NAME_None;
		}

		const FString Tail = Stat.RightChop(Prefix.Len());
		for (const FName& Type : UCataclysmItemModifiers::DamageTypeNames())
		{
			if (Type.ToString().ToLower() == Tail)
			{
				return Type;
			}
		}

		return NAME_None;
	}
}

FString FCataclysmStatLine::AsLine() const
{
	return Note.IsEmpty()
		? FString::Printf(TEXT("%s: %s"), *Name, *Value)
		: FString::Printf(TEXT("%s: %s (%s)"), *Name, *Value, *Note);
}

// ---------------------------------------------------------------------------
// The groups and what is in them
// ---------------------------------------------------------------------------

const TArray<ECataclysmSheetGroup>& UCataclysmCharacterSheetLayout::Groups()
{
	static const TArray<ECataclysmSheetGroup> All = {
		ECataclysmSheetGroup::Resource,
		ECataclysmSheetGroup::Recovery,
		ECataclysmSheetGroup::Defence,
		ECataclysmSheetGroup::Offence,
		ECataclysmSheetGroup::Utility,
	};

	return All;
}

FString UCataclysmCharacterSheetLayout::HeadingFor(ECataclysmSheetGroup Group)
{
	switch (Group)
	{
	case ECataclysmSheetGroup::Resource:	return TEXT("Pools");
	case ECataclysmSheetGroup::Recovery:	return TEXT("Recovery");
	case ECataclysmSheetGroup::Defence:		return TEXT("Defence");
	case ECataclysmSheetGroup::Offence:		return TEXT("Offence");
	case ECataclysmSheetGroup::Utility:		return TEXT("Utility");
	}

	return FString();
}

FString UCataclysmCharacterSheetLayout::ModelGroupName(ECataclysmSheetGroup Group)
{
	switch (Group)
	{
	case ECataclysmSheetGroup::Resource:	return TEXT("Resource");
	case ECataclysmSheetGroup::Recovery:	return TEXT("Recovery");
	case ECataclysmSheetGroup::Defence:		return TEXT("Defense");
	case ECataclysmSheetGroup::Offence:		return TEXT("Offense");
	case ECataclysmSheetGroup::Utility:		return TEXT("Utility");
	}

	return FString();
}

const TArray<FString>& UCataclysmCharacterSheetLayout::StatsIn(
	ECataclysmSheetGroup Group)
{
	// THE SAME FIVE LISTS AS `STAT_GROUPS` IN `sim/cataclysm_sim/character.py`,
	// in the same order, down to which group a stat sits in.
	// `tools/tests/test_the_character_sheet_shows_the_model_stats.py` reads both
	// and fails if they ever disagree, so this is a copy that cannot drift
	// quietly rather than a copy nobody checks.
	static const TArray<FString> ResourceStats = {
		TEXT("max_health"), TEXT("max_mana"), TEXT("max_energy_shield"),
		TEXT("class_resource"),
	};

	static const TArray<FString> RecoveryStats = {
		TEXT("health_regen"), TEXT("mana_regen"), TEXT("energy_shield_regen"),
		TEXT("life_leech"), TEXT("mana_leech"), TEXT("energy_shield_leech"),
	};

	static const TArray<FString> DefenceStats = {
		TEXT("armor"), TEXT("evasion"), TEXT("block_chance"),
		TEXT("damage_reduction"), TEXT("retaliation"),
		TEXT("crowd_control_resistance"),
		TEXT("resistance_war"), TEXT("resistance_demonic"),
		TEXT("resistance_death"), TEXT("resistance_pestilence"),
		TEXT("resistance_famine"), TEXT("resistance_celestial"),
		TEXT("resistance_chaos"), TEXT("resistance_void"),
	};

	static const TArray<FString> OffenceStats = {
		TEXT("crit_chance"), TEXT("crit_multiplier"), TEXT("attack_speed"),
		TEXT("area_of_effect"), TEXT("dot_damage"), TEXT("dot_frequency"),
		TEXT("dot_duration"), TEXT("penetration"), TEXT("armor_penetration"),
		TEXT("spell_damage"),
		TEXT("damage_vs_war"), TEXT("damage_vs_demonic"),
		TEXT("damage_vs_death"), TEXT("damage_vs_pestilence"),
		TEXT("damage_vs_famine"), TEXT("damage_vs_celestial"),
		TEXT("damage_vs_chaos"), TEXT("damage_vs_void"),
	};

	static const TArray<FString> UtilityStats = {
		TEXT("movement_speed"), TEXT("cooldown_reduction"),
		TEXT("magic_find"), TEXT("loot_quantity"),
	};

	static const TArray<FString> Nothing;

	switch (Group)
	{
	case ECataclysmSheetGroup::Resource:	return ResourceStats;
	case ECataclysmSheetGroup::Recovery:	return RecoveryStats;
	case ECataclysmSheetGroup::Defence:		return DefenceStats;
	case ECataclysmSheetGroup::Offence:		return OffenceStats;
	case ECataclysmSheetGroup::Utility:		return UtilityStats;
	}

	return Nothing;
}

const TArray<FString>& UCataclysmCharacterSheetLayout::SheetStats()
{
	static const TArray<FString> All = []
	{
		TArray<FString> Built;
		for (const ECataclysmSheetGroup Group : Groups())
		{
			Built.Append(StatsIn(Group));
		}
		return Built;
	}();

	return All;
}

TArray<FString> UCataclysmCharacterSheetLayout::RowsIn(ECataclysmSheetGroup Group)
{
	TArray<FString> Rows = StatsIn(Group);
	if (Group == ECataclysmSheetGroup::Offence)
	{
		Rows.Add(UCataclysmItemModifiers::AttackDamageStat);
	}
	return Rows;
}

FString UCataclysmCharacterSheetLayout::KillsLine(int32 RunKills, int32 LifetimeKills)
{
	return FString::Printf(TEXT("Kills this run %d   Kills %d"), RunKills, LifetimeKills);
}

FString UCataclysmCharacterSheetLayout::ConsumptionMarkLine(bool bMarked)
{
	return bMarked ? FString(TEXT("Marked: crossed the Consumption Threshold")) : FString();
}

FString UCataclysmCharacterSheetLayout::WornResidueLine(float WornResidue, int32 DifficultyTier, float IgnoredShare)
{
	const int32 Tier = FMath::Clamp(DifficultyTier, 1, 8);
	const FString Line = FString::Printf(TEXT("Worn Residue %d of %d (tier %d)"), FMath::RoundToInt(WornResidue),
										 FMath::RoundToInt(UCataclysmEquipmentComponent::ConsumptionThresholdFor(Tier)), Tier);
	// RESIDUE PROTOCOLS (#2741's crafting slice C6): `WornResidue` is what the threshold counts, and the line says so.
	const int32 Ignored = FMath::RoundToInt(FMath::Clamp(IgnoredShare, 0.0f, 1.0f) * 100.0f);
	return Ignored > 0 ? FString::Printf(TEXT("%s, %d%% ignored by Residue Protocols"), *Line, Ignored) : Line;
}

int32 UCataclysmCharacterSheetLayout::SheetStatCount()
{
	return SheetStats().Num();
}

// ---------------------------------------------------------------------------
// What a player calls each one
// ---------------------------------------------------------------------------

FString UCataclysmCharacterSheetLayout::NameFor(const FString& Stat)
{
	// THE EIGHT RESISTANCES AND THE EIGHT DAMAGE BONUSES ARE BUILT FROM THE
	// DAMAGE TYPE LIST rather than written out twice more. There is one list of
	// damage types in this project and it is `DamageTypeNames`.
	if (const FName Type = DamageTypeFromStat(Stat, ResistancePrefix);
		Type != NAME_None)
	{
		return FString::Printf(TEXT("%s resistance"), *Type.ToString());
	}

	if (const FName Type = DamageTypeFromStat(Stat, DamageVsPrefix);
		Type != NAME_None)
	{
		return FString::Printf(TEXT("Damage against %s"), *Type.ToString());
	}

	static const TMap<FString, FString> Names = {
		{TEXT("max_health"), TEXT("Health")},
		{TEXT("max_mana"), TEXT("Mana")},
		{TEXT("max_energy_shield"), TEXT("Energy shield")},
		// "FERVOUR", THE RESOURCE'S NAME ON ITS BAR AND IN THE DESIGN DOCUMENT. Ruled by the coordinating session on
		// 2026-12-17 under the owner's request: every player-visible "class resource" says Fervour. The stat keeps its
		// identifier; only the words a player reads change.
		{TEXT("class_resource"), TEXT("Fervour")},

		{TEXT("health_regen"), TEXT("Health regeneration")},
		{TEXT("mana_regen"), TEXT("Mana regeneration")},
		{TEXT("energy_shield_regen"), TEXT("Energy shield regeneration")},
		{TEXT("life_leech"), TEXT("Life leech")},
		{TEXT("mana_leech"), TEXT("Mana leech")},
		{TEXT("energy_shield_leech"), TEXT("Energy shield leech")},

		{TEXT("armor"), TEXT("Armour")},
		{TEXT("evasion"), TEXT("Evasion")},
		{TEXT("block_chance"), TEXT("Block chance")},
		{TEXT("damage_reduction"), TEXT("Damage reduction")},
		{TEXT("retaliation"), TEXT("Retaliation")},
		{TEXT("crowd_control_resistance"), TEXT("Crowd control resistance")},

		{TEXT("crit_chance"), TEXT("Critical strike chance")},
		{TEXT("crit_multiplier"), TEXT("Critical strike multiplier")},
		{TEXT("attack_speed"), TEXT("Attack speed")},
		{TEXT("area_of_effect"), TEXT("Area of effect")},
		{TEXT("dot_damage"), TEXT("Damage over time, per tick")},
		{TEXT("dot_frequency"), TEXT("Damage over time, ticks per second")},
		{TEXT("dot_duration"), TEXT("Damage over time, duration")},
		{TEXT("penetration"), TEXT("Resistance penetration")},
		{TEXT("armor_penetration"), TEXT("Armour penetration")},
		{TEXT("spell_damage"), TEXT("Spell damage")},
		{UCataclysmItemModifiers::AttackDamageStat, TEXT("Attack damage")},

		{TEXT("movement_speed"), TEXT("Movement speed")},
		{TEXT("cooldown_reduction"), TEXT("Cooldown reduction")},
		{TEXT("magic_find"), TEXT("Magic find")},
		{TEXT("loot_quantity"), TEXT("Loot quantity")},
	};

	if (const FString* Found = Names.Find(Stat))
	{
		return *Found;
	}

	// THE STAT'S OWN NAME RATHER THAN NOTHING. A sheet stat added to the model
	// and not named here should show up as an ugly row, not as a missing one.
	return Stat;
}

bool UCataclysmCharacterSheetLayout::IsPercentage(const FString& Stat)
{
	// EVERY ENTRY HERE HAS EVIDENCE BEHIND IT, and the ones left out are left
	// out because they do not: the attribute set headers say evasion and block
	// are chances, that area of effect and the three damage-over-time levers are
	// percentages where 100 is unchanged, that resistance penetration is in
	// percentage points off a target's resistance and armour penetration is a
	// share of its armour ignored; `DEFAULT_STAT_LINE` in
	// `sim/cataclysm_sim/character.py` gives the critical strike multiplier a
	// base of 150 and movement speed a base of 4 metres per second; the class
	// stat table in `docs/Cataclysm_GDD_v2.md` gives the Masochist 15.8%
	// retaliation; and the three leeches each say "percentage of damage dealt".
	//
	// ARMOUR AND SPELL DAMAGE ARE DELIBERATELY NOT HERE. Armour runs through a
	// curve rather than being a percentage of anything, and nothing in the code
	// or the model states a unit for spell damage, so neither gets a percent
	// sign it has not earned.
	static const TSet<FString> Percentages = []
	{
		TSet<FString> Built = {
			TEXT("life_leech"), TEXT("mana_leech"), TEXT("energy_shield_leech"),
			TEXT("evasion"), TEXT("block_chance"), TEXT("damage_reduction"),
			TEXT("retaliation"), TEXT("crowd_control_resistance"),
			TEXT("crit_chance"), TEXT("crit_multiplier"),
			TEXT("area_of_effect"), TEXT("dot_damage"), TEXT("dot_frequency"),
			TEXT("dot_duration"), TEXT("penetration"), TEXT("armor_penetration"),
			TEXT("cooldown_reduction"), TEXT("magic_find"),
			TEXT("loot_quantity"),
		};

		for (const FName& Type : UCataclysmItemModifiers::DamageTypeNames())
		{
			const FString Lower = Type.ToString().ToLower();
			Built.Add(ResistancePrefix + Lower);
			Built.Add(DamageVsPrefix + Lower);
		}

		return Built;
	}();

	return Percentages.Contains(Stat);
}

// ---------------------------------------------------------------------------
// Figures
// ---------------------------------------------------------------------------

FString UCataclysmCharacterSheetLayout::Number(float Value)
{
	// A DECIMAL PLACE ONLY WHEN IT SAYS SOMETHING. A health pool of 606 reads
	// worse as "606.0", and a health regeneration of 1.15 reads as "1" without
	// one. The test is whether the value is a whole number, not how large it is.
	if (FMath::IsNearlyEqual(Value, FMath::RoundToFloat(Value), 0.05f))
	{
		return FString::Printf(TEXT("%.0f"), Value);
	}

	return FString::Printf(TEXT("%.1f"), Value);
}

FString UCataclysmCharacterSheetLayout::Percent(float Value)
{
	return Number(Value) + TEXT("%");
}

FString UCataclysmCharacterSheetLayout::TemporaryAbsorbNote(float Held)
{
	return Held > 0.0f
		? FString::Printf(TEXT("%s temporary absorb, taken before the shield."), *Number(Held))
		: FString();
}

// ---------------------------------------------------------------------------
// One row
// ---------------------------------------------------------------------------

FCataclysmStatLine UCataclysmCharacterSheetLayout::LineFor(
	const FString& Stat, const UAbilitySystemComponent* ASC,
	int32 DifficultyTier)
{
	const FString Name = NameFor(Stat);

	// -- the four pools, which show what is in them as well as how big they are
	if (Stat == TEXT("max_health"))
	{
		// AND WHAT IS RESERVED, said beside the pool rather than as a line of its
		// own. Issue #1833, ruled 2026-09-30: a system needs a visible part. The
		// sheet's lines are the simulation's list, so a new one would be a model
		// change; a note is not.
		const UCataclysmAbilitySystemComponent* Reserving =
			Cast<UCataclysmAbilitySystemComponent>(ASC);
		const float Reserved = Reserving ? Reserving->HealthReserved() : 0.0f;
		return FCataclysmStatLine(Name, PoolValue(ASC, FVital::GetHealthAttribute(), Stat),
								  Reserved > 0.0f
									  ? FString::Printf(TEXT("%s reserved."), *Number(Reserved))
									  : FString());
	}

	if (Stat == TEXT("max_mana"))
	{
		return FCataclysmStatLine(Name, PoolValue(ASC, FVital::GetManaAttribute(), Stat));
	}

	if (Stat == TEXT("max_energy_shield"))
	{
		// AND THE TEMPORARY ABSORB, said beside the shield and not as part of it.
		// The project owner, 2026-10-07: it is separate from the energy shield.
		const UCataclysmAbilitySystemComponent* Absorbing =
			Cast<UCataclysmAbilitySystemComponent>(ASC);
		return FCataclysmStatLine(
			Name, PoolValue(ASC, FVital::GetEnergyShieldAttribute(), Stat),
			TemporaryAbsorbNote(Absorbing ? Absorbing->TemporaryAbsorbHeld() : 0.0f));
	}

	if (Stat == TEXT("class_resource"))
	{
		return FCataclysmStatLine(
			Name, PoolValue(ASC, FResource::GetClassResourceAttribute(), Stat));
	}

	// -- the eight resistances, which show three numbers rather than one
	if (const FName Type = DamageTypeFromStat(Stat, ResistancePrefix);
		Type != NAME_None)
	{
		// THE GENERIC SHARE AND THE TYPE'S OWN, AS `FigureFor` READS THEM, which
		// says why both.
		const float Held = FigureFor(Stat, ASC);
		const float Penalty =
			UCataclysmDamageCalculation::ResistancePenaltyAt(DifficultyTier);
		// UNDER THE CHARACTER'S OWN CAP, the one `Resolve` holds a hit to.
		// Issue #1833.
		const float Met = UCataclysmDamageCalculation::EffectiveResistanceUnderCap(
			Held - Penalty, /*Penetration=*/0.0f,
			UCataclysmDamageCalculation::ResistanceCapOf(ASC));

		// WORKED OUT THE WAY `Resolve` WORKS IT OUT: the total less the penalty,
		// then bounded by the cap. Showing the first figure alone is what issue
		// #1233 refuses, because a player at 70 on a tier 8 character is at 0
		// once the penalty lands and the sheet would say they were at the cap.
		return FCataclysmStatLine(
			Name, Percent(Held),
			FString::Printf(
				TEXT("Difficulty tier %d takes %s off, leaving %s. A hit meets %s."),
				DifficultyTier, *Percent(Penalty), *Percent(Held - Penalty),
				*Percent(Met)));
	}

	if (const FName Type = DamageTypeFromStat(Stat, DamageVsPrefix);
		Type != NAME_None)
	{
		return FCataclysmStatLine(
			Name, Percent(ReadStat(ASC, Stat)),
			FString::Printf(TEXT("Against an enemy of the %s Cataclysm only."),
							*Type.ToString()));
	}

	// -- the stats whose figure does not say what it does
	if (Stat == TEXT("armor"))
	{
		const float Armor = ReadStat(ASC, Stat);
		const float Stops =
			UCataclysmDamageCalculation::ArmorReduction(Armor, DifficultyTier);

		FString Note = FString::Printf(
			TEXT("Stops %s of a hit at difficulty tier %d."), *Percent(Stops),
			DifficultyTier);

		if (Stops >= UCataclysmDamageCalculation::ArmorReductionCap - 0.05f)
		{
			Note += FString::Printf(TEXT(" That is the %s cap."),
									*Percent(UCataclysmDamageCalculation::ArmorReductionCap));
		}

		return FCataclysmStatLine(Name, Number(Armor), Note);
	}

	// THE HELD FIGURE, AND IN THE NOTE THE CHANCE A HIT MEETS, as the resistance lines above show theirs. Evasion is
	// capped at 60 for every character, after Overwhelm (ruled by the project owner on 2026-12-16), and the attribute
	// is not clamped, so the held figure can be above the chance. `EvasionChanceMet` is what `Resolve` compares its roll
	// with; it is given no Overwhelm here, because the sheet has no blow.
	//
	// "AREA DAMAGE ALWAYS LANDS" WAS UNTRUE for a character holding Ever Moving while moving, whose evasion also
	// applies to area damage at half its value. The note now says a worn row can change it.
	if (Stat == TEXT("evasion"))
	{
		const float Held = ReadStat(ASC, Stat);
		return FCataclysmStatLine(
			Name, Percent(Held),
			FString::Printf(TEXT("A direct hit is evaded %s of the time; the cap is %s. Area damage lands unless a worn "
								 "row says otherwise."),
							*Percent(UCataclysmDamageCalculation::EvasionChanceMet(Held, /*Overwhelm=*/0.0f)),
							*Percent(FCombat::EvasionCap)));
	}

	if (Stat == TEXT("block_chance"))
	{
		return FCataclysmStatLine(
			Name, Percent(ReadStat(ASC, Stat)),
			// THE CHARACTER'S OWN SHARE, since issue #1833 group E part 2 made it a
			// stat: 50 unless a worn row raises it, and never above 85.
			FString::Printf(TEXT("A block removes %s of a hit, not all of it."),
							*Percent(UCataclysmDamageCalculation::BlockShareOf(
								ASC, FCataclysmBlowContext()))));
	}

	if (Stat == TEXT("damage_reduction"))
	{
		const float Held = ReadStat(ASC, Stat);
		const float Applied =
			UCataclysmDamageCalculation::EffectiveDamageReduction(Held);

		return FCataclysmStatLine(
			Name, Percent(Held),
			FString::Printf(TEXT("Takes %s off a hit. The cap is %s."),
							*Percent(Applied),
							*Percent(UCataclysmDamageCalculation::DamageReductionCap)));
	}

	if (Stat == TEXT("retaliation"))
	{
		return FCataclysmStatLine(
			Name, Percent(ReadStat(ASC, Stat)),
			TEXT("Damage dealt back to whatever lands a hit."));
	}

	if (Stat == TEXT("crit_chance"))
	{
		const float Ceiling = Read(ASC, FCombat::GetMaxCritChanceAttribute());

		return FCataclysmStatLine(
			Name, Percent(ReadStat(ASC, Stat)),
			Ceiling > 0.0f
				? FString::Printf(TEXT("Capped at %s."), *Percent(Ceiling))
				: FString());
	}

	// ONE FIGURE FOR BOTH HANDS, AND THAT IS WHAT EVERY SKILL USES: the game adds the two weapons' damage into this one
	// stat, and a skill deals its percentage of it (`UCataclysmSkillEffects::WeaponDamageOf`). No skill reads one hand's.
	if (Stat == UCataclysmItemModifiers::AttackDamageStat)
	{
		return FCataclysmStatLine(
			Name, Number(ReadStat(ASC, Stat)),
			TEXT("Every skill deals a percentage of this. Two weapons count together, whichever skill you use."));
	}

	if (Stat == TEXT("attack_speed"))
	{
		return FCataclysmStatLine(
			Name, Number(ReadStat(ASC, Stat)) + TEXT(" per second"),
			TEXT("From the equipped weapon rather than from the character."));
	}

	if (Stat == TEXT("movement_speed"))
	{
		return FCataclysmStatLine(
			Name, Number(ReadStat(ASC, Stat)) + TEXT(" metres per second"));
	}

	if (Stat == TEXT("cooldown_reduction"))
	{
		// THE ATTRIBUTE IS THE ACCUMULATED SUM AND NOT THE PERCENTAGE A COOLDOWN
		// LOSES. A skill's cooldown is its base divided by one plus a hundredth of
		// this, so showing the raw attribute would say 100% reduction to a
		// character whose cooldowns had merely halved.
		//
		// IN PERCENTAGE POINTS, 12 for a 12% affix. This line multiplied it by a
		// hundred until 2026-12-21; see `ShownCooldownReduction`.
		const float Points = ReadStat(ASC, Stat);

		return FCataclysmStatLine(
			Name,
			Percent(FigureFor(Stat, ASC)),
			FString::Printf(TEXT("From increases totalling %s. It never reaches "
								 "100%%."),
						   *Percent(Points)));
	}

	if (Stat == TEXT("penetration"))
	{
		return FCataclysmStatLine(
			Name, Percent(ReadStat(ASC, Stat)),
			TEXT("Percentage points taken off a target's resistance."));
	}

	if (Stat == TEXT("armor_penetration"))
	{
		return FCataclysmStatLine(Name, Percent(ReadStat(ASC, Stat)),
								  TEXT("Of a target's armour, ignored."));
	}

	if (Stat == TEXT("life_leech") || Stat == TEXT("mana_leech")
		|| Stat == TEXT("energy_shield_leech"))
	{
		return FCataclysmStatLine(Name, Percent(ReadStat(ASC, Stat)),
								  TEXT("Of damage dealt."));
	}

	// HEALTH REGENERATION COUNTS A BORROWED RELENTLESS, the share of maximum health Wearer of the Dead lends while it is
	// worn (`UCataclysmRegeneration::WornRelentlessRatePerSecond`, which the regeneration step adds to the rate). A
	// judgement of 2026-12-16 under the owner's consistency rule: until that day the vow lent a flat 2 a second through
	// `health_regen` itself, which this line counted while it was worn, and the line should not stop showing it.
	// AND FLESH OATH'S, which the same step adds (`MitigationRegenerationRatePerSecond`), 2026-12-21.
	if (Stat == TEXT("health_regen"))
	{
		return FCataclysmStatLine(
			Name, Number(ReadStat(ASC, Stat) + UCataclysmRegeneration::WornRelentlessRatePerSecond(ASC)
						 + UCataclysmRegeneration::MitigationRegenerationRatePerSecond(ASC))
				+ TEXT(" per second"));
	}

	if (Stat == TEXT("mana_regen") || Stat == TEXT("energy_shield_regen"))
	{
		return FCataclysmStatLine(
			Name, Number(ReadStat(ASC, Stat)) + TEXT(" per second"));
	}

	if (Stat == TEXT("area_of_effect") || Stat == TEXT("dot_damage")
		|| Stat == TEXT("dot_frequency") || Stat == TEXT("dot_duration"))
	{
		return FCataclysmStatLine(Name, Percent(ReadStat(ASC, Stat)),
								  TEXT("100% is unchanged."));
	}

	// -- everything else: the figure and nothing else to say about it
	return FCataclysmStatLine(Name, FigureText(Stat, FigureFor(Stat, ASC)));
}

float UCataclysmCharacterSheetLayout::FigureFor(const FString& Stat,
											   const UAbilitySystemComponent* ASC)
{
	// -- the four pools: the maximum, which is what gear moves
	if (Stat == TEXT("max_health"))
	{
		return Read(ASC, FVital::GetMaxHealthAttribute());
	}
	if (Stat == TEXT("max_mana"))
	{
		return Read(ASC, FVital::GetMaxManaAttribute());
	}
	if (Stat == TEXT("max_energy_shield"))
	{
		return Read(ASC, FVital::GetMaxEnergyShieldAttribute());
	}
	if (Stat == TEXT("class_resource"))
	{
		return Read(ASC, FResource::GetMaxClassResourceAttribute());
	}

	// -- a resistance: the generic share and the type's own
	if (const FName Type = DamageTypeFromStat(Stat, ResistancePrefix);
		Type != NAME_None)
	{
		// THE GENERIC FIGURE IS PART OF WHAT THE CHARACTER HOLDS, exactly as
		// `Cataclysm.ShowResistances` treats it: All Resistance applies to every
		// type by definition, so a per-type row that left it out would disagree
		// with what the player takes.
		float Generic = 0.0f;
		if (ASC)
		{
			if (const UCataclysmAllResistanceAttributeSet* All =
					ASC->GetSet<UCataclysmAllResistanceAttributeSet>())
			{
				Generic = All->GetAllResistance();
			}
		}

		// THROUGH `TypedResistanceOf`, AS A BLOW READS IT, since 2026-10-12: a
		// resistance a worn row is holding at nought shows as nought here for as
		// long as it is held, which is the visible part of that row.
		return Generic + UCataclysmDamageCalculation::TypedResistanceOf(ASC, Type);
	}

	// -- cooldown reduction: the percentage shown, not the sum the attribute holds
	if (Stat == TEXT("cooldown_reduction"))
	{
		return ShownCooldownReduction(ReadStat(ASC, Stat));
	}

	return ReadStat(ASC, Stat);
}

FString UCataclysmCharacterSheetLayout::FigureText(const FString& Stat, float Figure)
{
	return IsPercentage(Stat) ? Percent(Figure) : Number(Figure);
}

TArray<FCataclysmStatLine> UCataclysmCharacterSheetLayout::LinesIn(
	ECataclysmSheetGroup Group, const UAbilitySystemComponent* ASC,
	int32 DifficultyTier)
{
	TArray<FCataclysmStatLine> Lines;

	for (const FString& Stat : RowsIn(Group))
	{
		Lines.Add(LineFor(Stat, ASC, DifficultyTier));
	}

	return Lines;
}

// ---------------------------------------------------------------------------
// The eight attributes
// ---------------------------------------------------------------------------

TArray<FCataclysmStatLine> UCataclysmCharacterSheetLayout::AttributeLines(
	const FCataclysmAttributePoints& Points)
{
	TArray<FCataclysmStatLine> Lines;

	for (const FString& Attribute : FCataclysmAttributePoints::Names())
	{
		Lines.Add(FCataclysmStatLine(
			Attribute, FString::FromInt(Points.PointsIn(Attribute))));
	}

	return Lines;
}

// ---------------------------------------------------------------------------
// What hovering an attribute says. Issue #2815.
// ---------------------------------------------------------------------------

const TCHAR* UCataclysmCharacterSheetLayout::AttributeIncreaseSentence =
	TEXT("An increase is a share of what your class, weapon and items already give, added to your items' own "
		 "increases. A stat you have none of gains nothing.");

namespace
{
	/** A number as a tooltip writes it: up to two decimal places, none it does not need. "2", "0.5", "0.01". */
	FString TooltipNumber(float Value)
	{
		FString Text = FString::Printf(TEXT("%.2f"), Value);
		while (Text.Contains(TEXT(".")) && (Text.EndsWith(TEXT("0")) || Text.EndsWith(TEXT("."))))
		{
			Text.LeftChopInline(1);
		}
		return Text;
	}

	/** The same, with a percent sign. */
	FString TooltipPercent(float Value)
	{
		return TooltipNumber(Value) + TEXT("%");
	}

	/** "a", "a and b", "a, b and c". */
	FString JoinedWithAnd(const TArray<FString>& Parts)
	{
		if (Parts.Num() <= 1)
		{
			return Parts.IsEmpty() ? FString() : Parts[0];
		}
		return FString::Join(TArrayView<const FString>(Parts.GetData(), Parts.Num() - 1), TEXT(", "))
			+ TEXT(" and ") + Parts.Last();
	}

	/** "Spirit". */
	FString Capitalised(const FString& Word)
	{
		return Word.IsEmpty() ? Word : Word.Left(1).ToUpper() + Word.Mid(1);
	}

	/** What a minion scaling row's tag is called in words: the two families the design names. */
	FString MinionFamilyWords(const FString& RequiresTag)
	{
		if (RequiresTag.Equals(TEXT("Minion.Creature"), ESearchCase::IgnoreCase))
		{
			return TEXT("summoned creatures");
		}
		if (RequiresTag.Equals(TEXT("Minion.Machine"), ESearchCase::IgnoreCase))
		{
			return TEXT("deployed machines");
		}
		return FString::Printf(TEXT("minions tagged %s"), *RequiresTag);
	}

	/** Every row of `Table` for `Attribute`, in the table's order. */
	template <typename RowType>
	TArray<const RowType*> RowsFor(const UDataTable* Table, const FString& Attribute)
	{
		TArray<const RowType*> Rows;
		if (Table)
		{
			for (const TPair<FName, uint8*>& Pair : Table->GetRowMap())
			{
				const RowType* Row = reinterpret_cast<const RowType*>(Pair.Value);
				if (Row->Attribute.Equals(Attribute, ESearchCase::IgnoreCase))
				{
					Rows.Add(Row);
				}
			}
		}
		return Rows;
	}
}

FString UCataclysmCharacterSheetLayout::AttributeStatWords(const FString& Stat)
{
	if (Stat == TEXT("dot_frequency"))
	{
		return TEXT("damage over time tick rate");
	}
	return NameFor(Stat).ToLower();
}

FString UCataclysmCharacterSheetLayout::AttributePerPointText(const FString& Attribute)
{
	TArray<FString> Parts;
	for (const FCataclysmAttributeEffectRow* Row :
		 RowsFor<FCataclysmAttributeEffectRow>(UCataclysmPlayerClassStats::LoadAttributeTable(), Attribute))
	{
		Parts.Add(FString::Printf(TEXT("%s increased %s"), *TooltipPercent(Row->PercentPerPoint),
								  *AttributeStatWords(Row->Stat)));
	}
	FString Text = FString::Printf(TEXT("Each point: %s."), *JoinedWithAnd(Parts));
	for (const FCataclysmMinionScalingRow* Row :
		 RowsFor<FCataclysmMinionScalingRow>(UCataclysmPlayerClassStats::LoadMinionScalingTable(), Attribute))
	{
		Text += Row->Stat == TEXT("damage")
			? FString::Printf(TEXT(" Your %s deal %s increased damage."), *MinionFamilyWords(Row->RequiresTag),
							  *TooltipPercent(Row->PercentPerPoint))
			: FString::Printf(TEXT(" Your %s have %s increased %s."), *MinionFamilyWords(Row->RequiresTag),
							  *TooltipPercent(Row->PercentPerPoint), *AttributeStatWords(Row->Stat));
	}
	return Text;
}

FString UCataclysmCharacterSheetLayout::AttributeTooltipFor(const FString& Attribute,
															 const UAbilitySystemComponent* ASC, int32 SpentPoints)
{
	const FString Name = Capitalised(Attribute);
	TArray<FString> Lines;
	Lines.Add(Name);
	Lines.Add(AttributePerPointText(Attribute));
	Lines.Add(AttributeIncreaseSentence);

	// WHAT THE STATS READ IS THE ATTRIBUTE'S VALUE, rounded and raised by items, not the points spent.
	const int32 Value = FMath::RoundToInt(ReadStat(ASC, Attribute));
	if (Value <= 0)
	{
		Lines.Add(FString::Printf(TEXT("Now: no %s."), *Name));
		return FString::Join(Lines, TEXT("\n"));
	}
	Lines.Add(Value != SpentPoints
		? FString::Printf(TEXT("Now, at %d %s (%d spent, %d from items):"), Value, *Name, SpentPoints,
						  Value - SpentPoints)
		: FString::Printf(TEXT("Now, at %d %s:"), Value, *Name));

	const UCataclysmAbilitySystemComponent* Cataclysm = Cast<UCataclysmAbilitySystemComponent>(ASC);
	for (const FCataclysmAttributeEffectRow* Row :
		 RowsFor<FCataclysmAttributeEffectRow>(UCataclysmPlayerClassStats::LoadAttributeTable(), Attribute))
	{
		const FString Stat = Row->Stat;
		const FCataclysmStatInputs* Inputs = Cataclysm ? Cataclysm->GetStatInputs(FName(*Stat)) : nullptr;
		TArray<FCataclysmStatModifier> Without;
		float FromAttribute = 0.0f;
		if (Inputs)
		{
			for (const FCataclysmStatModifier& Modifier : Inputs->Modifiers)
			{
				if (Modifier.Source == ECataclysmModifierSource::Attribute)
				{
					FromAttribute += Modifier.Value;
				}
				else
				{
					Without.Add(Modifier);
				}
			}
		}
		const FCataclysmStatBreakdown WithIt = Inputs
			? UCataclysmStatPipeline::Evaluate(Inputs->Base, Inputs->Modifiers, FGameplayTagContainer())
			: FCataclysmStatBreakdown();
		const FString StatName = NameFor(Stat);

		// NOTHING TO INCREASE: no base and no flat amount, so the increase multiplies nothing. Ruled by the owner on
		// 2026-11-21, "Keep it, just explain it". A stat with nothing recorded is read from the sheet's figure. A gem's
		// tooltip asks the same of `UCataclysmGems::AmountToIncreaseFor` (issue #2835), which reads the attribute where
		// this reads the figure; the coordinating session ruled on 2026-11-22 that the sheet stays as it is.
		const float Underlying = Inputs ? WithIt.Base + WithIt.Flat : FigureFor(Stat, ASC);
		if (Underlying <= 0.0f)
		{
			Lines.Add(FString::Printf(TEXT("%s: you have none, from your class or your items, so %s does nothing to it yet."),
									  *StatName, *Name));
			continue;
		}

		// THE "TO" FIGURE IS THE SHEET'S, AND THE "FROM" IS IT SCALED BY WHAT THE PIPELINE GIVES WITHOUT THE
		// ATTRIBUTE, so the line shows the same figure the sheet row beside it shows.
		const float WithoutFinal = Inputs
			? UCataclysmStatPipeline::Evaluate(Inputs->Base, Without, FGameplayTagContainer()).Final
			: WithIt.Final;
		const float Share = Inputs && WithIt.Final != 0.0f ? WithoutFinal / WithIt.Final : 1.0f;
		const float To = FigureFor(Stat, ASC);
		const float From = Stat == TEXT("cooldown_reduction")
			? ShownCooldownReduction(ReadStat(ASC, Stat) * Share)
			: To * Share;
		Lines.Add(FString::Printf(TEXT("%s: %s to %s (%s increased from %s)"), *StatName, *FigureText(Stat, From),
								  *FigureText(Stat, To), *TooltipPercent(FromAttribute), *Name));
	}

	for (const FCataclysmMinionScalingRow* Row :
		 RowsFor<FCataclysmMinionScalingRow>(UCataclysmPlayerClassStats::LoadMinionScalingTable(), Attribute))
	{
		Lines.Add(FString::Printf(TEXT("%s: %s increased %s from %s"), *Capitalised(MinionFamilyWords(Row->RequiresTag)),
								  *TooltipPercent(Row->PercentPerPoint * Value), *AttributeStatWords(Row->Stat), *Name));
	}
	return FString::Join(Lines, TEXT("\n"));
}

// ---------------------------------------------------------------------------
// What hovering a stat says. 2026-12-21.
// ---------------------------------------------------------------------------

namespace
{
	/** The most lines the list of modifiers left out of the figure may hold; the text counts the rest. */
	constexpr int32 LeftOutLinesShown = 8;

	/** "Helm +5": the worn item a modifier is on, or "an item" when nothing says which. */
	FString ItemWords(const FCataclysmStatModifier& Modifier)
	{
		const UDataTable* Bases = UCataclysmItemModifiers::LoadBaseTable();
		const FCataclysmItemBaseRow* Base = Bases && !Modifier.OnItem.IsNone()
			? Bases->FindRow<FCataclysmItemBaseRow>(Modifier.OnItem, TEXT("ItemWords"), /*bWarnIfMissing=*/false)
			: nullptr;
		if (!Base)
		{
			return TEXT("an item");
		}
		return Modifier.OnItemLevel > 0
			? FString::Printf(TEXT("your %s +%d"), *Base->BaseName, Modifier.OnItemLevel)
			: FString::Printf(TEXT("your %s"), *Base->BaseName);
	}

	/** The sentence of the enchantment `Name`, a benefit's or a drawback's, or empty. */
	FString EnchantmentSentence(FName Name)
	{
		for (const UDataTable* Table :
			 {UCataclysmDropRoll::LoadPositiveEnchantmentTable(), UCataclysmDropRoll::LoadNegativeEnchantmentTable()})
		{
			if (const FCataclysmEnchantmentRow* Row = Table && !Name.IsNone()
					? Table->FindRow<FCataclysmEnchantmentRow>(Name, TEXT("EnchantmentSentence"), /*bWarnIfMissing=*/false)
					: nullptr)
			{
				return Row->Effect;
			}
		}
		return FString();
	}

	/** A size in the stat's own unit: "120", or "5%" for a stat the sheet writes as a percentage. */
	FString InStatUnit(const FString& Stat, float Value)
	{
		return UCataclysmCharacterSheetLayout::IsPercentage(Stat) ? TooltipPercent(Value) : TooltipNumber(Value);
	}

	/** What a modifier gives, by its bucket: "+120", "15% increased", "x1.2", "none at all". */
	FString AmountWords(const FString& Stat, ECataclysmStatBucket Bucket, float Value)
	{
		switch (Bucket)
		{
		case ECataclysmStatBucket::Flat:
			return (Value < 0.0f ? TEXT("") : TEXT("+")) + InStatUnit(Stat, Value);
		case ECataclysmStatBucket::Increased:
			return Value < 0.0f ? TooltipPercent(-Value) + TEXT(" reduced") : TooltipPercent(Value) + TEXT(" increased");
		case ECataclysmStatBucket::More:
			return TEXT("x") + TooltipNumber(1.0f + FMath::Max(Value, UCataclysmStatPipeline::LessMultiplierFloor) / 100.0f);
		default:
			return TEXT("none at all");
		}
	}

	/** One modifier's line: what it gives, what gives it, and what an item's upgrades added to it. */
	FString SourceLine(const FString& Stat, const FCataclysmStatModifier& Modifier, float Value)
	{
		FString Line = FString::Printf(TEXT("  %s from %s"), *AmountWords(Stat, Modifier.Bucket, Value),
									   *UCataclysmCharacterSheetLayout::SourceWords(Stat, Modifier));
		const bool bUpgradesRaiseIt = Modifier.Source == ECataclysmModifierSource::GearAffix
			|| Modifier.Source == ECataclysmModifierSource::GearImplicit;
		if (bUpgradesRaiseIt && Modifier.OnItemLevel > 0)
		{
			Line += FString::Printf(TEXT(" (%s before its upgrades)"),
									*AmountWords(Stat, Modifier.Bucket, Modifier.ValueAtLevelNought));
		}
		if (Modifier.Scale != ECataclysmStatScale::Fixed)
		{
			Line += TEXT(" (changes as you play)");
		}
		return Line;
	}

	/** The lines, each different one once: a line two sources share, as two equal rings do, says how many times it counts. */
	void AddEachOnce(TArray<FString>& Out, const TArray<FString>& Lines)
	{
		TArray<FString> Different;
		TArray<int32> Times;
		for (const FString& Line : Lines)
		{
			const int32 At = Different.IndexOfByKey(Line);
			if (At == INDEX_NONE)
			{
				Different.Add(Line);
				Times.Add(1);
			}
			else
			{
				++Times[At];
			}
		}
		for (int32 Index = 0; Index < Different.Num(); ++Index)
		{
			Out.Add(Times[Index] > 1 ? FString::Printf(TEXT("%s, %d times"), *Different[Index], Times[Index])
									 : Different[Index]);
		}
	}

	/** "Base: 100 from your class and level". What gives a stat's base. */
	FString BaseLine(const FString& Stat, float Base)
	{
		if (FMath::IsNearlyZero(Base))
		{
			return TEXT("Base: none");
		}
		// THE TWO NO CLASS GIVES (`UCataclysmEquipmentComponent::StatBasesFromWeapons`). Critical strike chance is the
		// skill's, the same figure for every skill, and a character holding no weapon has none. ATTACK DAMAGE HAS A BASE
		// ONLY WHILE THE WEAPON STANDS IN THE GROUND: a weapon's damage is an amount added, and no class gives any.
		const TCHAR* From = Stat == UCataclysmItemModifiers::AttackSpeedStat ? TEXT("your weapon")
			: Stat == UCataclysmItemModifiers::CritChanceStat				   ? TEXT("the skill you use")
			: Stat == UCataclysmItemModifiers::AttackDamageStat				   ? TEXT("your bare hands")
																			   : TEXT("your class and level");
		return FString::Printf(TEXT("Base: %s from %s"), *InStatUnit(Stat, Base), From);
	}
}

FString UCataclysmCharacterSheetLayout::SourceWords(const FString& Stat, const FCataclysmStatModifier& Modifier)
{
	switch (Modifier.Source)
	{
	case ECataclysmModifierSource::GearImplicit:
		return ItemWords(Modifier);

	case ECataclysmModifierSource::GearAffix:
	{
		const UDataTable* Affixes = UCataclysmDropRoll::LoadAffixTable();
		const FCataclysmAffixRow* Affix = Affixes && !Modifier.GivenBy.IsNone()
			? Affixes->FindRow<FCataclysmAffixRow>(Modifier.GivenBy, TEXT("SourceWords"), /*bWarnIfMissing=*/false)
			: nullptr;
		return Affix ? FString::Printf(TEXT("the affix \"%s\" on %s"), *Affix->AffixName, *ItemWords(Modifier))
					 : ItemWords(Modifier);
	}

	case ECataclysmModifierSource::Gem:
		return Modifier.GivenBy.IsNone()
			? FString(TEXT("a gem"))
			: FString::Printf(TEXT("the gem %s in %s"), *UCataclysmGems::NameOf(Modifier.GivenBy), *ItemWords(Modifier));

	case ECataclysmModifierSource::Attribute:
		// EACH STAT IS RAISED BY ONE ATTRIBUTE AT MOST, so the table names it.
		if (const UDataTable* Table = UCataclysmPlayerClassStats::LoadAttributeTable())
		{
			for (const TPair<FName, uint8*>& Pair : Table->GetRowMap())
			{
				const auto* Row = reinterpret_cast<const FCataclysmAttributeEffectRow*>(Pair.Value);
				if (Row->Stat.Equals(Stat, ESearchCase::IgnoreCase))
				{
					return TEXT("your ") + Capitalised(Row->Attribute);
				}
			}
		}
		return TEXT("an attribute");

	case ECataclysmModifierSource::PassiveKeystone:
	case ECataclysmModifierSource::Enchantment:
	{
		// A PASSIVE NODE'S ROW MAY BE BUILT AS AN ENCHANTMENT'S (`UCataclysmPassiveTree::IsBuiltAsAnEnchantmentRow`), so its
		// name decides and not the source.
		const FString Node =
			UCataclysmPassiveTree::PlayerNameFor(Modifier.GivenBy, UCataclysmPassiveTree::LoadNodeTable());
		if (!Node.IsEmpty())
		{
			return TEXT("the passive ") + Node;
		}
		if (Modifier.Source == ECataclysmModifierSource::PassiveKeystone)
		{
			return TEXT("a passive node");
		}
		FString Buff = Modifier.GivenBy.ToString();
		if (Buff.RemoveFromStart(UCataclysmAbilitySystemComponent::RandomBuffEnchantmentName(TEXT(""))))
		{
			return TEXT("the random buff ") + Buff;
		}
		const FString Sentence = EnchantmentSentence(Modifier.GivenBy);
		return Sentence.IsEmpty() ? FString(TEXT("an enchantment"))
								  : FString::Printf(TEXT("the enchantment \"%s\""), *Sentence);
	}

	case ECataclysmModifierSource::SkillBuff:
		return TEXT("a skill running on you");
	case ECataclysmModifierSource::DungeonRule:
		return TEXT("a rule of this dungeon floor");
	case ECataclysmModifierSource::EmpireTree:
		return TEXT("your empire upgrade tree");
	}
	return TEXT("an unnamed source");
}

FString UCataclysmCharacterSheetLayout::SourcesTooltipFor(const FString& Stat, const UAbilitySystemComponent* ASC)
{
	const UCataclysmAbilitySystemComponent* Cataclysm = Cast<UCataclysmAbilitySystemComponent>(ASC);
	const FCataclysmStatInputs* Inputs = Cataclysm ? Cataclysm->GetStatInputs(FName(*Stat)) : nullptr;
	const float Figure = FigureFor(Stat, ASC);

	// WHAT THE REGENERATION STEP ADDS TO THE HEALTH RATE BESIDE THE STAT, which the sheet's row counts.
	const float AddedAfter = Stat == TEXT("health_regen")
		? UCataclysmRegeneration::WornRelentlessRatePerSecond(ASC)
			+ UCataclysmRegeneration::MitigationRegenerationRatePerSecond(ASC)
		: 0.0f;

	TArray<FString> Lines;
	Lines.Add(FString::Printf(TEXT("%s: %s"), *NameFor(Stat), *FigureText(Stat, Figure + AddedAfter)));

	// THE MOMENT THE ROW'S FIGURE IS FOR: `FigureFor` reads the mana, energy shield and class resource maxima as the last
	// refresh left them, worked out with no moment in hand. Maximum health is written again with the character as it is now
	// (`RefreshLiveMaximumHealth`), and every other stat is read so.
	const bool bPool =
		Stat == TEXT("max_mana") || Stat == TEXT("max_energy_shield") || Stat == TEXT("class_resource");
	const FCataclysmStatConditions State =
		Cataclysm && Inputs && !bPool ? Cataclysm->CurrentConditions() : FCataclysmStatConditions();

	FCataclysmStatBreakdown Sum;
	bool bFromTheEmpireTree = false;
	TArray<FString> LeftOut;
	if (Inputs)
	{
		Sum = UCataclysmStatPipeline::Evaluate(Inputs->Base, Inputs->Modifiers, FGameplayTagContainer(), State);
		TMap<ECataclysmStatBucket, TArray<FString>> Counted;
		for (const FCataclysmStatModifier& Modifier : Inputs->Modifiers)
		{
			if (UCataclysmStatPipeline::ModifierApplies(Modifier, FGameplayTagContainer(), State))
			{
				Counted.FindOrAdd(Modifier.Bucket)
					.Add(SourceLine(Stat, Modifier, UCataclysmStatPipeline::ScaledValue(Modifier, State)));
				bFromTheEmpireTree |= Modifier.Source == ECataclysmModifierSource::EmpireTree;
				continue;
			}
			// WHY IT IS LEFT OUT: with its skill tags taken off it applies, or it does not.
			FCataclysmStatModifier ForAnySkill = Modifier;
			ForAnySkill.RequiredTags.Reset();
			LeftOut.Add(SourceLine(Stat, Modifier, Modifier.Value)
						+ (UCataclysmStatPipeline::ModifierApplies(ForAnySkill, FGameplayTagContainer(), State)
							   ? TEXT(", for certain skills only")
							   : TEXT(", at certain moments only")));
		}

		Lines.Add(BaseLine(Stat, Inputs->Base));
		struct FHeading
		{
			ECataclysmStatBucket Bucket;
			const TCHAR* Words;
		};
		const FHeading Headings[] = {{ECataclysmStatBucket::Flat, TEXT("Added:")},
									 {ECataclysmStatBucket::Increased, TEXT("Increased, added together:")},
									 {ECataclysmStatBucket::More, TEXT("Multiplied, each by itself:")},
									 {ECataclysmStatBucket::Removed, TEXT("Taken away:")}};
		for (const FHeading& Heading : Headings)
		{
			if (const TArray<FString>* Found = Counted.Find(Heading.Bucket))
			{
				Lines.Add(Heading.Words);
				AddEachOnce(Lines, *Found);
			}
		}

		// THE SUM, WRITTEN AS THE PIPELINE WORKS IT OUT, each step only when it changes something.
		FString Written = TooltipNumber(Sum.Base);
		if (!FMath::IsNearlyZero(Sum.Flat))
		{
			Written = FString::Printf(TEXT("(%s %s %s)"), *Written, Sum.Flat < 0.0f ? TEXT("-") : TEXT("+"),
									  *TooltipNumber(FMath::Abs(Sum.Flat)));
		}
		if (!FMath::IsNearlyZero(Sum.SumOfIncreases))
		{
			Written += TEXT(" x ") + TooltipNumber(1.0f + Sum.SumOfIncreases / 100.0f);
		}
		if (!FMath::IsNearlyEqual(Sum.MoreMultiplier, 1.0f))
		{
			Written += TEXT(" x ") + TooltipNumber(Sum.MoreMultiplier);
		}
		if (Sum.RemovedCount > 0)
		{
			Written += TEXT(" x 0");
		}
		Lines.Add(FString::Printf(TEXT("Sum: %s = %s"), *Written, *InStatUnit(Stat, Sum.Final)));
	}
	else
	{
		// NO MODIFIER, SO THE REFRESH RECORDED NOTHING AND WROTE THE BASE ONTO THE ATTRIBUTE.
		const FGameplayAttribute* Attribute = UCataclysmPlayerClassStats::StatToAttribute().Find(Stat);
		Sum.Final = ASC && Attribute && ASC->HasAttributeSetForAttribute(*Attribute)
			? ASC->GetNumericAttributeBase(*Attribute)
			: 0.0f;
		Lines.Add(BaseLine(Stat, Sum.Final));
		Lines.Add(TEXT("Nothing else changes it."));
	}

	// AND WHAT HAPPENS AFTER THE SUM.
	const bool bCooldown = Stat == TEXT("cooldown_reduction");
	const float Held = bCooldown ? ReadStat(ASC, Stat) : Figure;
	if (!FMath::IsNearlyEqual(Held, Sum.Final, FMath::Max(0.05f, 0.001f * FMath::Abs(Sum.Final))))
	{
		Lines.Add(FString::Printf(TEXT("You have %s: a limit or an effect on you acts after this."), *InStatUnit(Stat, Held)));
	}
	if (bCooldown && Held > 0.0f)
	{
		Lines.Add(FString::Printf(TEXT("%s takes %s off a cooldown: a cooldown is divided by %s."), *TooltipPercent(Held),
								  *Percent(Figure), *TooltipNumber(1.0f + Held / 100.0f)));
	}
	if (AddedAfter > 0.0f)
	{
		Lines.Add(FString::Printf(TEXT("And %s per second from Relentless or Flesh Oath, added after this."),
								  *TooltipNumber(AddedAfter)));
	}

	if (!LeftOut.IsEmpty())
	{
		Lines.Add(TEXT("Not counted in this figure:"));
		TArray<FString> Different;
		AddEachOnce(Different, LeftOut);
		for (int32 Index = 0; Index < FMath::Min(Different.Num(), LeftOutLinesShown); ++Index)
		{
			Lines.Add(Different[Index]);
		}
		if (Different.Num() > LeftOutLinesShown)
		{
			Lines.Add(FString::Printf(TEXT("  and %d more"), Different.Num() - LeftOutLinesShown));
		}
	}

	if (!bFromTheEmpireTree && UCataclysmEmpireTree::PlayerStats().Contains(FName(*Stat)))
	{
		Lines.Add(TEXT("The empire upgrade tree can raise this, and only while you are inside a dungeon."));
	}
	return FString::Join(Lines, TEXT("\n"));
}

FString UCataclysmCharacterSheetLayout::UnspentPointsText(int32 Unspent)
{
	if (Unspent <= 0)
	{
		return TEXT("No points to spend.");
	}

	return FString::Printf(TEXT("%d point%s to spend."), Unspent,
						   Unspent == 1 ? TEXT("") : TEXT("s"));
}

FString UCataclysmCharacterSheetLayout::PowerScoreLine(int32 Score)
{
	return FString::Printf(TEXT("Power Score %s"), *ACataclysmDroppedItem::GoldAmountText(FMath::Max(0, Score)));
}

FString UCataclysmCharacterSheetLayout::PowerScoreTooltip(const FCataclysmPowerBreakdown& Breakdown)
{
	const auto Whole = [](double Value)
	{
		return ACataclysmDroppedItem::GoldAmountText(static_cast<int64>(FMath::FloorToDouble(FMath::Max(0.0, Value) + 0.5)));
	};
	const TArray<int32>& Anchors = UCataclysmPowerScore::TierAnchors();
	const int32 Top = Anchors.Num() - 1;
	FString Range;
	if (Breakdown.Total > Anchors[Top])
	{
		Range = FString::Printf(TEXT("above tier %d's range, which ends at %s."), Top, *Whole(Anchors[Top]));
	}
	else
	{
		int32 Tier = 1;
		while (Tier < Top && Breakdown.Total > Anchors[Tier])
		{
			++Tier;
		}
		// TIER 1 FROM 0; EVERY OTHER FROM ONE ABOVE THE TIER BELOW'S END, as section XII's table reads.
		const int32 From = Tier == 1 ? 0 : Anchors[Tier - 1] + 1;
		Range = FString::Printf(TEXT("in tier %d's range of %s to %s."), Tier, *Whole(From), *Whole(Anchors[Tier]));
	}
	// AND EACH TERM'S WEIGHT BESIDE IT, as plain numbers a player can add up: the owner's ruling of 2026-11-24 (issue
	// #2853), which asked why a level was worth 6.3 points. Read from `UCataclysmPowerScore`, never written out here, so
	// the line cannot show a weight the score does not use.
	const auto Plain = [](float Value)
	{
		const int32 Rounded = FMath::RoundToInt32(Value);
		return FMath::IsNearlyEqual(Value, static_cast<float>(Rounded)) ? FString::FromInt(Rounded)
																		 : FString::SanitizeFloat(Value);
	};
	const float Upgrade = UCataclysmPowerScore::UpgradeFactor();
	const FString PerGearLevel = FMath::IsNearlyEqual(Upgrade, 1.0f)
		? FString(TEXT("its gear level"))
		: FString::Printf(TEXT("%s x its gear level"), *Plain(Upgrade));
	return FString::Printf(TEXT("Power Score %s, %s\n"
								"From level: %s (%s a level)\n"
								"From gear: %s (%s a rarity step of each piece, times 1 + %s)\n"
								"From gems: %s (%s a rarity step of each socketed gem)\n"
								"From resistances: %s (%s a resistance percent, up to %s)"),
						   *Whole(Breakdown.Total), *Range, *Whole(Breakdown.FromLevel),
						   *Plain(UCataclysmPowerScore::LevelWeight()), *Whole(Breakdown.FromGear),
						   *Plain(UCataclysmPowerScore::GearWeight()), *PerGearLevel, *Whole(Breakdown.FromGems),
						   *Plain(UCataclysmPowerScore::GemWeight()), *Whole(Breakdown.FromResistances),
						   *Plain(UCataclysmPowerScore::ResistanceWeight()), *Plain(UCataclysmPowerScore::ResistanceCap));
}
