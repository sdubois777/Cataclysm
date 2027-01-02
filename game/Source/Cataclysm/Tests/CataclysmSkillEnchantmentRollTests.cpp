// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmWeaponSkills.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "Data/CataclysmDataRows.h"
#include "Engine/DataTable.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "Items/CataclysmDropRoll.h"
#include "Items/CataclysmDroppedItem.h"
#include "Items/CataclysmEquipmentComponent.h"
#include "Items/CataclysmForge.h"
#include "Items/CataclysmItem.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Misc/ScopeExit.h"
#include "Player/CataclysmPlayerState.h"
#include "Tests/CataclysmTestWorld.h"
#include "UObject/Package.h"

/**
 * Tests for which skill-specific enchantments an item may roll. Issue #2882.
 *
 * THE RULE, the owner's: a weapon rolls skill-specific enchantments only for the skills of its own weapon type and the
 * damage types it carries, and favours them; a ring favours the skills of the weapons held when it drops, and can roll
 * any other skill's at a lower chance; generic enchantments still roll on both; nothing else rolls a skill-specific one.
 * `docs/Skill_Enchantments.md`, "Read this first", item 1, has the owner's words.
 *
 * EVERY DRAW IS SEEDED. A sampling test states its tolerance and the gap it tells apart in multiples of it.
 */

namespace CataclysmSkillEnchantmentRollTest
{
	using FDrop = UCataclysmDropRoll;

	/** Loads a generated table from `game/Data`, so tests read the real data, not a fixture. */
	template <typename RowType>
	UDataTable* LoadTable(const TCHAR* FileName)
	{
		FString Contents;
		const FString Path = FPaths::ProjectDir() / TEXT("Data") / FileName;
		if (!FFileHelper::LoadFileToString(Contents, *Path))
		{
			return nullptr;
		}
		UDataTable* Table = NewObject<UDataTable>();
		Table->RowStruct = RowType::StaticStruct();
		if (Table->CreateTableFromCSVString(Contents).Num() > 0)
		{
			return nullptr;
		}
		return Table;
	}

	/**
	 * THE DRAWS DEVELOPMENT MADE, before the skill-specific roll existed. Taken from a run of this test on the commit
	 * that added it, whose code is `origin/development` `b89283e31` with nothing changed but this file; the run printed
	 * each line below as a "GOLDEN" line. One line per pair: slot, seed, pair index, positive row, negative row.
	 *
	 * RECORDED 2026-12-04, from that run (commit `7f4deed27`). Between `b89283e31` and `ad2175131`, the development the
	 * roll was merged with, nothing changed in the eight CSVs this test loads or in `game/Source/Cataclysm/Items/`, so
	 * these are still development's draws. Emptied, the test prints the lines again and fails.
	 *
	 * SIX NEGATIVES REPLACED 2026-12-09, for issue #3201: pairs 4, 8, 16, 20, 28 and 32. That issue renamed two
	 * negative rows (`Negative_On_death_all_nearby_enemies_are_healed_for_10_2` and
	 * `Negative_When_you_die_all_your_buffs_are_removed` became `Negative_When_your_health_falls_below_50_...`), and
	 * `EnchantmentCandidatesFor` sorts the candidates by name, so the same seed lands on a different negative row.
	 * Each replacement is the line that issue's run of this test printed as the value it drew; every positive row,
	 * and every other pair and chest, is unchanged.
	 *
	 * AND 21 PAIRS RE-PINNED ON 2026-12-16, for the Heavy cooldown rows: five positive rows were renamed, and two of
	 * them moved in name order ("Your heavy attack cooldown is reduced..." became "Critical strikes grant your heavy
	 * attack...", and "Hitting a staggered enemy resets..." became "Your heavy attack deals 25% more damage..."). No
	 * weight or tag changed. Each replacement is the line the run on c7d49eb8a printed as the value it drew: it keeps
	 * its slot, seed, index and negative row, and its positive row is one that sorts before the one it replaces. The
	 * chests and the other 15 pairs are unchanged.
	 *
	 * ALL 36 PAIRS RE-PINNED ON 2026-12-18, for slot-specific enchantments: every enchantment row now names the slots it
	 * rolls on, so a chest, a weapon and a belt each draw from their own rows, and every draw a seed makes moved. Each
	 * line is the value the run on d61fce76f printed as the one it drew. The three chests are unchanged.
	 *
	 * FOUR NEGATIVES RE-RECORDED 2026-12-18, for the eight data-only drawbacks (`apply_data_only_drawbacks_2026_12_18`):
	 * pairs 3, 11, 21 and 27. Those rows joined the drawback pools of the chest, the weapon and the belt, so the same seed
	 * lands on a different drawback in a longer list; pair 27 now draws one of them, "Hits you take drain 10%-20% of your
	 * current mana". Each line is the value the narrow run on `4980a3316` printed as the one it drew. Every positive row,
	 * the other 32 pairs and the three chests are unchanged.
	 *
	 * FIVE POSITIVES RE-RECORDED 2026-12-18, for the four rows of Demonic's second delivery batch
	 * (`apply_code_built_rows_batch7_2026_12_18`): pairs 2, 4, 19, 33 and 34. None of those rows is a candidate here; each
	 * is scoped to one skill. But a row's draw weight is its band's frequency shared over every row the whole table
	 * writes at that band (`EnchantmentRowsPerBand`), and the four add two rows at weight 2 and two at weight 3, so every
	 * weight 2 and 3 benefit weighs a little less and the same seed lands on a different benefit. Each line is the value
	 * the whole run on `73cea8f19` printed as the one it drew. Every negative, the other 31 pairs and the three chests are
	 * unchanged.
	 *
	 * FOUR POSITIVES RE-RECORDED 2026-12-18 AGAIN, for Molten Cleave's forward-line row (DEM-GAX-H-1, weight 4,
	 * `apply_molten_cleave_line_across_arc_2026_12_18`): pairs 2, 4, 19 and 33, the same cause, one more weight 4 row
	 * sharing that band's frequency. RECORDED FROM THE RUN, NOT PREDICTED: each line is the value the narrow run on
	 * `28091b5bd` printed as the one it drew. All four drew what they drew before the batch above; pair 34 kept the value
	 * that batch recorded. Every negative, the other 32 pairs and the three chests are unchanged.
	 *
	 * PAIR 2 RE-RECORDED 2026-12-19, for Pale Vault's fissure row (DTH-SPR-M-5, weight 2,
	 * `apply_pale_vault_fissure_2026_12_19`): the same cause, one more weight 2 row sharing that band's frequency.
	 * RECORDED FROM THE RUN, NOT PREDICTED: the line is the value the narrow run on `2a613577e` printed as the one it
	 * drew. No other pair moved.
	 *
	 * SEVEN POSITIVES RE-RECORDED 2026-12-19, for Demonic's fifth delivery batch (DEM-HAM-U-4, DEM-FST-S-5 and
	 * DEM-WND-M-1 at weight 2, DEM-GS-H-5 and DEM-FST-P-3 at weight 3, `apply_code_built_rows_batch8_2026_12_19`): pairs
	 * 4, 15, 19, 20, 21, 22 and 33, the same cause, five more rows sharing those bands' frequencies. RECORDED FROM THE RUN,
	 * NOT PREDICTED: each line is the value the narrow run on `4291c6d4f` printed as the one it drew. Every negative, the
	 * other 29 pairs and the three chests are unchanged.
	 *
	 * FIVE POSITIVES RE-RECORDED 2026-12-19, for Demonic's fourth delivery batch (DEM-SW-S-6, DEM-DAG-U-1 and DEM-STF-U-5
	 * at weight 3, DEM-DAG-H-2 and DEM-GAX-P-5 at weight 1, `apply_code_built_rows_batch9_2026_12_19`): pairs 3, 16, 23,
	 * 28 and 31, the same cause, five more rows sharing those bands' frequencies. RECORDED FROM THE RUN, NOT PREDICTED:
	 * each line is the value the narrow run on `707db14d5` printed as the one it drew. Every negative, the other 31 pairs
	 * and the three chests are unchanged.
	 *
	 * TWELVE PAIRS RE-RECORDED 2026-12-19, for the workbook rows of thirty-three skill enchantments built in code
	 * (`apply_code_built_rows_batch10_2026_12_19`, War, Death and Demonic at weights 2 and 3): pairs 7, 11, 14, 15, 19, 20, 22, 26, 30, 31, 34 and 35,
	 * the same cause, thirty-three more rows sharing those bands' frequencies. Ten changed their positive only; pairs 34
	 * and 35 changed their negative too. RECORDED FROM THE RUN, NOT PREDICTED:
	 * each line is the value the narrow run on `b06e19434` printed as the one it drew. The other 24 pairs and the three
	 * chests are unchanged.
	 *
	 * FIVE POSITIVES RE-RECORDED 2026-12-20, for the workbook rows of War's and Death's fifth delivery batches
	 * (`apply_code_built_rows_batch11_2026_12_20`, seven rows at weights 1, 2 and 3): pairs 10, 16, 18, 23 and 27, the
	 * same cause, seven more rows sharing those bands' frequencies. RECORDED FROM THE RUN, NOT PREDICTED: each line is
	 * the value the narrow run on `1aaa455ee` printed as the one it drew. Every negative, the other 31 pairs and the
	 * three chests are unchanged.
	 *
	 * 5 POSITIVE(S) RE-RECORDED 2026-12-21, for the workbook rows of the skills that had no enchantment
	 * (`apply_code_built_rows_batch12_2026_12_21`, fourteen enchantments): pairs 12, 15, 19, 21, 31.
	 * The same cause: more rows share those bands' frequencies. RECORDED FROM THE RUN, NOT PREDICTED: each line is
	 * the value the narrow run on `ca7d0a5c8` printed as the one it drew. Every negative, the other
	 * 31 pairs and the three chests are unchanged.
	 *
	 * THREE POSITIVES CHANGED 2026-12-21, for the seven rows of `apply_code_built_rows_batch13_2026_12_21`: pairs 7, 12
	 * and 22. The same cause: more rows share those bands' frequencies. THESE THREE WERE WORKED OUT with a copy of the
	 * draw in Python, not read from a run. Every negative and the other 33 pairs are unchanged.
	 *
	 * 4 POSITIVE(S) RE-RECORDED 2026-12-22, for a second enchantment for ten Heavy skills that had one
	 * (`apply_code_built_rows_batch14_2026_12_22`, ten enchantments): pairs 3, 12, 15, 20.
	 * The same cause: more rows share those bands' frequencies. RECORDED FROM THE RUN, NOT PREDICTED: each line is
	 * the value the whole run on `2e7f20fea` printed as the one it drew. Every negative, the other 32 pairs and
	 * the three chests are unchanged.
	 *
	 * 10 PAIRS RE-RECORDED 2027-01-01, because 24 of the Void's 59 rows have their looks and roll from now on: pairs 7, 8,
	 * 13, 14, 16, 19, 22, 23, 31 and 32. The Void aura's two rows are candidates on every slot, like those of the other auras,
	 * and a weapon whose type the draw is not told has all of them. RECORDED FROM THE RUN, NOT PREDICTED: each line is what the
	 * whole run on `283e35b22` printed as the one it drew. The other 26 pairs and the three chests are unchanged.
	 *
	 * 3 PAIRS RE-RECORDED 2027-01-02, because 22 more of the Void's 59 rows have their looks and roll from now on: pairs
	 * 15, 20 and 31. RECORDED FROM THE RUN, NOT PREDICTED. The other 33 pairs are unchanged, and the three chests too.
	 */
	const TArray<FString>& GoldenPairs()
	{
		static const TArray<FString> Lines = {
			TEXT("Chest|2882|0|Positive_Your_maximum_HP_is_increased_by_1_5_permanentl|Negative_DoTs_on_you_tick_twice_as_fast_while_moving"),
			TEXT("Chest|2882|1|Positive_While_moving_your_evasion_chance_is_increased_b|Negative_Your_minions_have_20_50_less_hp"),
			TEXT("Chest|2882|2|Positive_Healing_skills_also_restore_10_20_of_the_heale|Negative_Your_auras_reserve_50_100_increased_mana"),
			TEXT("Chest|2882|3|Positive_Regenerate_1_3_of_your_maximum_HP_per_second|Negative_Every_hit_you_take_deals_an_additional_5_10_of"),
			TEXT("Chest|20261204|0|Positive_Each_melee_hit_you_take_reduces_the_attacker_s_d|Negative_Your_auras_reserve_50_100_increased_mana"),
			TEXT("Chest|20261204|1|Positive_Your_spells_cost_10_20_less_mana|Negative_Debuffs_applied_to_you_last_30_50_longer"),
			// RE-RECORDED 2026-12-18 by Fervour slice A, from that window's draw. It drew "When your class resource is
			// above 75%..." until the row was renamed "When your Fervour is above...". The draw sorts its candidates
			// by name (`OutCandidates.Sort(FNameLexicalLess())`), and the new name sorts after "When your energy
			// shield..." where the old one sorted before it, so the same random number lands on the energy shield row.
			TEXT("Chest|20261204|2|Positive_When_your_energy_shield_fully_recharges_release|Negative_Melee_attacks_that_hit_you_reduce_your_armor_by"),
			TEXT("Chest|20261204|3|Positive_Absorbed_spell_damage_is_converted_to_bonus_dama|Negative_You_take_20_35_increased_damage_from_melee_att"),
			TEXT("Chest|7331|0|Positive_Dodging_an_attack_restores_5_10_of_your_maximu|Negative_Each_spell_cast_reduces_your_armor_by_2_4_for"),
			TEXT("Chest|7331|1|Positive_Melee_kills_restore_3_6_of_your_maximum_HP|Negative_Dodging_an_attack_drains_5_10_of_your_Fervour"),
			TEXT("Chest|7331|2|Positive_Critical_strikes_restore_2_4_of_your_maximum_H|Negative_You_have_10_20_less_chance_to_evade"),
			TEXT("Chest|7331|3|Positive_Each_resource_or_charge_consumed_restores_1_3|Negative_Staggered_enemies_deal_15_30_increased_damage"),
			TEXT("Weapon|2882|0|Positive_Your_special_ability_is_converted_into_a_deploya|Negative_Lose_5_15_attack_speed"),
			TEXT("Weapon|2882|1|Positive_Your_aura_radius_is_increased_by_30_60|Negative_Your_persistent_AOE_zones_apply_their_effects_to"),
			TEXT("Weapon|2882|2|Positive_Ranged_skills_have_30_60_increased_projectile|Negative_Your_melee_attacks_deal_10_30_less_damage"),
			TEXT("Weapon|2882|3|Positive_Spells_have_a_10_20_chance_to_cast_a_second_ti|Negative_Each_consecutive_hit_against_the_same_enemy_deal"),
			TEXT("Weapon|20261204|0|Positive_Gadgets_deal_20_40_increased_damage|Negative_Your_melee_attacks_deal_10_30_less_damage"),
			TEXT("Weapon|20261204|1|Positive_Your_support_ability_affects_all_allies_within_1|Negative_Every_10th_attack_deals_no_damage"),
			TEXT("Weapon|20261204|2|Positive_While_stationary_your_damage_is_increased_by_20|Negative_Projectiles_deal_10_30_less_damage"),
			TEXT("Weapon|20261204|3|Positive_Bleeding_enemies_move_5_10_slower|Negative_You_cannot_move_while_channeling_any_skill"),
			TEXT("Weapon|7331|0|Positive_Diseased_enemies_healing_regeneration_and_leec|Negative_Persistent_AOE_zones_also_damage_you_if_you_stan"),
			TEXT("Weapon|7331|1|Positive_Traps_apply_a_20_35_slow_to_triggered_enemies|Negative_Every_10th_attack_deals_no_damage"),
			TEXT("Weapon|7331|2|Positive_Critical_strikes_grant_a_stack_of_power_increasi|Negative_Taking_a_hit_reduces_your_damage_by_5_10_for_3"),
			TEXT("Weapon|7331|3|Positive_Gadgets_fire_20_40_faster|Negative_Projectiles_deal_20_35_less_damage_on_each_sub"),
			TEXT("Belt|2882|0|Positive_Your_spells_cost_10_20_less_mana|Negative_DoTs_on_you_tick_twice_as_fast_while_moving"),
			TEXT("Belt|2882|1|Positive_You_take_5_20_less_damage_from_melee_attacks|Negative_Your_minions_have_20_50_less_hp"),
			TEXT("Belt|2882|2|Positive_Each_resource_or_charge_consumed_restores_1_3|Negative_Your_auras_reserve_50_100_increased_mana"),
			TEXT("Belt|2882|3|Positive_Regenerate_1_3_of_your_maximum_HP_per_second|Negative_Hits_you_take_drain_10_20_of_your_current_mana"),
			TEXT("Belt|20261204|0|Positive_Consecutive_blocks_within_3_seconds_each_block_5|Negative_Your_auras_reserve_50_100_increased_mana"),
			TEXT("Belt|20261204|1|Positive_Your_support_ability_cooldown_is_reduced_by_20|Negative_Critical_strikes_have_a_20_35_chance_to_trigge"),
			TEXT("Belt|20261204|2|Positive_When_your_Fervour_is_above_75_all_skills_cost|Negative_Point_blank_AOE_skills_have_30_50_increased_co"),
			TEXT("Belt|20261204|3|Positive_While_stationary_you_take_15_30_less_damage|Negative_You_cannot_regenerate_HP_above_50_of_your_maxim"),
			TEXT("Belt|7331|0|Positive_Blocking_an_attack_generates_5_10_of_your_Ferv|Negative_Each_spell_cast_reduces_your_armor_by_2_4_for"),
			TEXT("Belt|7331|1|Positive_HP_regeneration_is_doubled_while_out_of_combat|Negative_Debuffs_applied_to_you_last_30_50_longer"),
			TEXT("Belt|7331|2|Positive_Absorbed_spell_damage_is_converted_to_bonus_dama|Negative_You_cannot_be_healed_above_75_of_your_maximum_H"),
			TEXT("Belt|7331|3|Positive_Critical_strikes_restore_2_4_of_your_maximum_H|Negative_Spell_damage_ignores_20_40_of_your_armor"),
		};
		return Lines;
	}

	/**
	 * The same for whole chest items: seed, base, gear level, counts, then each pair's positive and negative. THE 71 BASES
	 * ADDED ON 2026-12-30 CHANGED WHAT A CHEST WITH NO BASE NAMED DRAWS: seed 7331 gave a Cuirass until then.
	 */
	const TArray<FString>& GoldenChests()
	{
		static const TArray<FString> Lines = {
			TEXT("2882|Chest_Vestment|level 0|3 affixes|0 enchantments"),
			TEXT("20261204|Chest_Cuirass|level 0|1 affixes|0 enchantments"),
			TEXT("7331|Chest_Carapace|level 0|1 affixes|0 enchantments"),
		};
		return Lines;
	}

	/** One line describing a draw, in the form the golden lists hold. */
	FString PairLine(const FString& Slot, int32 Seed, int32 Pair, const FCataclysmRolledEnchantment& Rolled)
	{
		return FString::Printf(TEXT("%s|%d|%d|%s|%s"), *Slot, Seed, Pair, *Rolled.Positive.ToString(),
							   *Rolled.Negative.ToString());
	}

	/** The literal weights the tests below expect, written out rather than read from the header they test. */
	constexpr float ExpectFavoured = 4.0f;
	constexpr float ExpectUnheld = 0.03125f;

	/** One weapon and the damage types it carries. */
	FCataclysmWeaponCarrying Carrying(const TCHAR* WeaponType, const TArray<FString>& DamageTypes)
	{
		FCataclysmWeaponCarrying Made;
		Made.WeaponType = WeaponType;
		Made.DamageTypes = DamageTypes;
		return Made;
	}

	/** An enchantment row with these tags at weight 4, made here so no live row has to stay as it is. */
	FCataclysmEnchantmentRow RowTagged(const TCHAR* Tags)
	{
		FCataclysmEnchantmentRow Made;
		Made.Effect = Tags;
		Made.EnchantmentType = TEXT("Generic");
		Made.Weight = 4.0f;
		Made.Tags = Tags;
		return Made;
	}

	/** One line of a made enchantment table, in the columns `game/Data/EnchantmentsPositive.csv` has. */
	FString TableLine(const FString& Name, int32 Weight, const TCHAR* Tags, bool bNegative = false,
					  bool bWaitsForItsLook = false)
	{
		return FString::Printf(TEXT("%s,%s,Generic,%d.0,\"%s\",%s,,0,%s"), *Name, *Name, Weight, Tags,
							   bNegative ? TEXT("True") : TEXT("False"), bWaitsForItsLook ? TEXT("True") : TEXT("False"));
	}

	/** A table made from those lines, or null with the problems reported. */
	UDataTable* MadeTable(FAutomationTestBase& Test, const TArray<FString>& Lines)
	{
		FString Csv = TEXT("Name,Effect,EnchantmentType,Weight,Tags,IsNegative,RollsDown,SetId,WaitsForItsLook\n");
		for (const FString& Line : Lines)
		{
			Csv += Line + TEXT("\n");
		}
		UDataTable* Table = NewObject<UDataTable>(GetTransientPackage());
		Table->RowStruct = FCataclysmEnchantmentRow::StaticStruct();
		const TArray<FString> Problems = Table->CreateTableFromCSVString(Csv);
		if (!Test.TestEqual(TEXT("set-up: a made enchantment table reads with no problem"), Problems.Num(), 0))
		{
			for (const FString& Problem : Problems)
			{
				Test.AddInfo(Problem);
			}
			return nullptr;
		}
		return Table;
	}

	/** Eight generic weight 4 benefits, the band's ordinary rows in every sampled test. */
	void AddEightGeneric(TArray<FString>& Lines)
	{
		for (int32 Index = 1; Index <= 8; ++Index)
		{
			Lines.Add(TableLine(FString::Printf(TEXT("Generic%02d"), Index), 4, TEXT("Stat.Offense.Crit")));
		}
	}

	/** One generic weight 4 drawback, which pairs with every benefit above. */
	UDataTable* OneDrawback(FAutomationTestBase& Test)
	{
		return MadeTable(Test, {TableLine(TEXT("Drawback"), 4, TEXT("Stat.Defense.Life"), /*bNegative=*/true)});
	}

	/**
	 * How often each benefit is drawn as one item's one pair, `Draws` times from one seeded stream. Every draw is the
	 * same each run, so a share below is a measurement of this seed and not a matter of luck.
	 */
	TMap<FName, int32> DrawOnePairEach(FAutomationTestBase& Test, const UDataTable* Positives,
									   const UDataTable* Negatives, const FString& Slot,
									   const TArray<FCataclysmWeaponCarrying>* Favouring, int32 Seed, int32 Draws)
	{
		TMap<FName, int32> Counts;
		FRandomStream Stream(Seed);
		int32 Failed = 0;
		for (int32 Draw = 0; Draw < Draws; ++Draw)
		{
			TArray<FCataclysmRolledEnchantment> Rolled;
			if (UCataclysmDropRoll::RollEnchantments(Positives, Negatives, Slot, 1, Stream, Rolled,
													 /*AlreadyOn=*/nullptr, Favouring)
				&& Rolled.Num() == 1)
			{
				++Counts.FindOrAdd(Rolled[0].Positive);
			}
			else
			{
				++Failed;
			}
		}
		Test.TestEqual(TEXT("set-up: every draw drew one pair"), Failed, 0);
		return Counts;
	}

	/** The count of one row, 0 when it was never drawn. */
	int32 CountOf(const TMap<FName, int32>& Counts, const TCHAR* Row)
	{
		const int32* Found = Counts.Find(FName(Row));
		return Found ? *Found : 0;
	}

	/**
	 * A share within a stated tolerance of what the weights give. The message carries the measured share, so the run
	 * shows how far inside the tolerance it landed.
	 */
	void TestShare(FAutomationTestBase& Test, const FString& What, int32 Count, int32 Draws, double Expected,
				   double Tolerance)
	{
		const double Share = static_cast<double>(Count) / static_cast<double>(Draws);
		Test.TestTrue(FString::Printf(TEXT("%s: %d of %d, a share of %.4f against %.4f, tolerance %.4f"), *What, Count,
									  Draws, Share, Expected, Tolerance),
					  FMath::Abs(Share - Expected) <= Tolerance);
	}
}

// ---------------------------------------------------------------------------------------------------------------------
// WHILE NO SKILL ROW IS A CANDIDATE, A SEED DRAWS WHAT IT DREW BEFORE.
//
// A chest and a belt may never roll a skill-specific enchantment, and a weapon whose type the draw is not told has no
// skills of its own, so none of the three has a skill row among its candidates. For them the skill-specific roll must
// change nothing: the same seed must draw the same pairs it drew on development. The whole chest item is checked too,
// so nothing else in `RollItem` moved.
//
// A RING IS NOT HERE ON PURPOSE. Every skill row is a candidate on a ring, at the lower chance, so a ring's draws are
// meant to change.
// ---------------------------------------------------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSkillEnchantmentGoldenDrawsTest,
	"Cataclysm.SkillEnchantmentRoll.WhileNoSkillRowIsACandidateASeedDrawsWhatItDrewBefore",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmSkillEnchantmentGoldenDrawsTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmSkillEnchantmentRollTest;

	UDataTable* Positive = LoadTable<FCataclysmEnchantmentRow>(TEXT("EnchantmentsPositive.csv"));
	UDataTable* Negative = LoadTable<FCataclysmEnchantmentRow>(TEXT("EnchantmentsNegative.csv"));
	UDataTable* Bases = LoadTable<FCataclysmItemBaseRow>(TEXT("ItemBases.csv"));
	UDataTable* Affixes = LoadTable<FCataclysmAffixRow>(TEXT("Affixes.csv"));
	UDataTable* Rarities = LoadTable<FCataclysmGearRarityRow>(TEXT("GearRarity.csv"));
	UDataTable* Sockets = LoadTable<FCataclysmItemSocketRow>(TEXT("ItemSockets.csv"));
	UDataTable* AffixTiers = LoadTable<FCataclysmAffixTierRow>(TEXT("AffixTiers.csv"));
	UDataTable* WeaponSkills = LoadTable<FCataclysmWeaponSkillRow>(TEXT("WeaponSkills.csv"));
	if (!TestTrue(TEXT("set-up: every table loaded"),
				  Positive && Negative && Bases && Affixes && Rarities && Sockets && AffixTiers && WeaponSkills))
	{
		return false;
	}

	const TArray<FString> Slots = {TEXT("Chest"), TEXT("Weapon"), TEXT("Belt")};
	const TArray<int32> Seeds = {2882, 20261204, 7331};
	constexpr int32 PairsPerItem = 4;

	TArray<FString> Pairs;
	for (const FString& Slot : Slots)
	{
		for (const int32 Seed : Seeds)
		{
			FRandomStream Stream(Seed);
			TArray<FCataclysmRolledEnchantment> Rolled;
			if (!TestTrue(FString::Printf(TEXT("a %s drew %d pairs from seed %d"), *Slot, PairsPerItem, Seed),
						  FDrop::RollEnchantments(Positive, Negative, Slot, PairsPerItem, Stream, Rolled)))
			{
				return false;
			}
			for (int32 Pair = 0; Pair < Rolled.Num(); ++Pair)
			{
				Pairs.Add(PairLine(Slot, Seed, Pair, Rolled[Pair]));
			}
		}
	}

	TArray<FString> Chests;
	for (const int32 Seed : Seeds)
	{
		FRandomStream Stream(Seed);
		FCataclysmItem Item;
		if (!TestTrue(FString::Printf(TEXT("a chest rolled from seed %d"), Seed),
					  FDrop::RollItem(Bases, Affixes, Rarities, Sockets, AffixTiers, WeaponSkills, Positive, Negative,
									  TEXT("Chest"), /*DifficultyTier=*/3, /*MagicFind=*/0.0f, Stream, Item)))
		{
			return false;
		}
		FString Line = FString::Printf(TEXT("%d|%s|level %d|%d affixes|%d enchantments"), Seed, *Item.Base.ToString(),
									   Item.GearLevel, Item.Affixes.Num(), Item.EnchantmentCount);
		for (const FCataclysmRolledEnchantment& Each : Item.Enchantments)
		{
			Line += FString::Printf(TEXT("|%s|%s"), *Each.Positive.ToString(), *Each.Negative.ToString());
		}
		Chests.Add(Line);
	}

	// NO GOLDEN LINES YET: print what this build draws, in the form the lists hold, and fail.
	if (GoldenPairs().IsEmpty() || GoldenChests().IsEmpty())
	{
		for (const FString& Line : Pairs)
		{
			AddInfo(FString::Printf(TEXT("GOLDEN PAIR %s"), *Line));
		}
		for (const FString& Line : Chests)
		{
			AddInfo(FString::Printf(TEXT("GOLDEN CHEST %s"), *Line));
		}
		AddError(TEXT("No golden draws are recorded. Take them from this run's GOLDEN lines on the commit that added "
					  "this test, which is development's code."));
		return false;
	}

	TestEqual(TEXT("as many pairs as development drew"), Pairs.Num(), GoldenPairs().Num());
	for (int32 Index = 0; Index < FMath::Min(Pairs.Num(), GoldenPairs().Num()); ++Index)
	{
		TestEqual(FString::Printf(TEXT("pair %d"), Index), Pairs[Index], GoldenPairs()[Index]);
	}
	TestEqual(TEXT("as many chests as development rolled"), Chests.Num(), GoldenChests().Num());
	for (int32 Index = 0; Index < FMath::Min(Chests.Num(), GoldenChests().Num()); ++Index)
	{
		TestEqual(FString::Printf(TEXT("chest %d"), Index), Chests[Index], GoldenChests()[Index]);
	}
	return true;
}

// ---------------------------------------------------------------------------------------------------------------------
// THE WEIGHT OF ONE ROW ON ONE ITEM, EXACTLY.
//
// Every expected weight is a literal: 4 (favoured), 1/32 (a ring's skill not held), 1 (generic) or 0 (not a candidate).
// No sampling, so nothing here can pass or fail on a draw.
// ---------------------------------------------------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSkillEnchantmentRowWeightTest,
	"Cataclysm.SkillEnchantmentRoll.ARowWeighsWhatTheItemFavours",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmSkillEnchantmentRowWeightTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmSkillEnchantmentRollTest;
	using FDrop = UCataclysmDropRoll;

	const FCataclysmEnchantmentRow Generic = RowTagged(TEXT("Stat.Offense.Crit"));
	const FCataclysmEnchantmentRow WarAxe = RowTagged(TEXT("Item.Weapon.Axe, Element.War, Slot.Ultimate"));
	const FCataclysmEnchantmentRow WarAxeOnAKill =
		RowTagged(TEXT("Item.Weapon.Axe, Element.War, Slot.Ultimate, Trigger.Kill"));
	const FCataclysmEnchantmentRow WarCrossbow2H = RowTagged(TEXT("Item.Weapon.2HCrossbow, Element.War, Slot.Special"));
	const FCataclysmEnchantmentRow WarAura = RowTagged(TEXT("Element.War, Slot.Aura"));
	const FCataclysmEnchantmentRow AnyAura = RowTagged(TEXT("Slot.Aura"));
	const FCataclysmEnchantmentRow TwoElements =
		RowTagged(TEXT("Item.Weapon.Axe, Element.War, Element.Demonic, Slot.Ultimate"));
	const FCataclysmEnchantmentRow WarAxeForWeaponsOnly =
		RowTagged(TEXT("Item.Slot.Weapon, Item.Weapon.Axe, Element.War, Slot.Ultimate"));
	const FCataclysmEnchantmentRow GenericForWeaponsOnly = RowTagged(TEXT("Item.Slot.Weapon, Stat.Offense.Global"));

	const TArray<FCataclysmWeaponCarrying> AxeOfWar = {Carrying(TEXT("Axe"), {TEXT("War")})};
	const TArray<FCataclysmWeaponCarrying> AxeOfDemonic = {Carrying(TEXT("Axe"), {TEXT("Demonic")})};
	const TArray<FCataclysmWeaponCarrying> SwordOfWar = {Carrying(TEXT("Sword"), {TEXT("War")})};
	const TArray<FCataclysmWeaponCarrying> SwordOfDemonic = {Carrying(TEXT("Sword"), {TEXT("Demonic")})};
	const TArray<FCataclysmWeaponCarrying> SwordOfDemonicThenAxeOfWar = {Carrying(TEXT("Sword"), {TEXT("Demonic")}),
																	   Carrying(TEXT("Axe"), {TEXT("War")})};
	const TArray<FCataclysmWeaponCarrying> AxeOfDemonicAndSwordOfWar = {Carrying(TEXT("Axe"), {TEXT("Demonic")}),
																	   Carrying(TEXT("Sword"), {TEXT("War")})};
	const TArray<FCataclysmWeaponCarrying> AxeOfWarAndDemonic = {Carrying(TEXT("Axe"), {TEXT("Demonic"), TEXT("War")})};
	const TArray<FCataclysmWeaponCarrying> TwoHandedCrossbowOfWar = {Carrying(TEXT("2H Crossbow"), {TEXT("War")})};
	const TArray<FCataclysmWeaponCarrying> CrossbowOfWar = {Carrying(TEXT("Crossbow"), {TEXT("War")})};
	const TArray<FCataclysmWeaponCarrying> Nothing;

	auto Expect = [this](const TCHAR* What, const FCataclysmEnchantmentRow& Row, const TCHAR* Slot,
						 const TArray<FCataclysmWeaponCarrying>* Favouring, float Expected)
	{
		// EXACT: a tolerance of 0. Every expected weight is a power of two, which a float holds exactly.
		TestEqual(What, FDrop::EnchantmentRowWeightOn(Row, Slot, Favouring), Expected, 0.0f);
	};

	// WHAT A ROW IS, from its own tags.
	FString WeaponTag;
	FString DamageType;
	TestTrue(TEXT("a row with one weapon tag, one element and one skill slot is one skill's"),
			 FDrop::EnchantmentScopeOf(WarAxe, WeaponTag, DamageType) == ECataclysmEnchantmentScope::Skill);
	TestEqual(TEXT("its weapon tag"), WeaponTag, FString(TEXT("Item.Weapon.Axe")));
	TestEqual(TEXT("its damage type"), DamageType, FString(TEXT("War")));
	TestTrue(TEXT("a trigger tag beside them leaves it one skill's"),
			 FDrop::EnchantmentScopeOf(WarAxeOnAKill, WeaponTag, DamageType) == ECataclysmEnchantmentScope::Skill);
	TestTrue(TEXT("an element and the aura slot, with no weapon tag, is one aura's"),
			 FDrop::EnchantmentScopeOf(WarAura, WeaponTag, DamageType) == ECataclysmEnchantmentScope::Aura);
	TestEqual(TEXT("whose damage type is War"), DamageType, FString(TEXT("War")));
	TestTrue(TEXT("**the aura slot with no element is generic, as every aura enchantment written before #2882 is**"),
			 FDrop::EnchantmentScopeOf(AnyAura, WeaponTag, DamageType) == ECataclysmEnchantmentScope::Generic);
	TestTrue(TEXT("two elements is generic"),
			 FDrop::EnchantmentScopeOf(TwoElements, WeaponTag, DamageType) == ECataclysmEnchantmentScope::Generic);
	TestTrue(TEXT("a slot tag and a stat tag is generic"),
			 FDrop::EnchantmentScopeOf(GenericForWeaponsOnly, WeaponTag, DamageType)
				 == ECataclysmEnchantmentScope::Generic);

	// A GENERIC ROW WEIGHS 1 WHEREVER ITS SLOT TAG ALLOWS IT.
	for (const TCHAR* Slot : {TEXT("Chest"), TEXT("Weapon"), TEXT("Ring"), TEXT("Belt"), TEXT("Necklace")})
	{
		Expect(*FString::Printf(TEXT("a generic row on a %s"), Slot), Generic, Slot, &AxeOfWar, 1.0f);
	}
	Expect(TEXT("the aura slot with no element, on a belt"), AnyAura, TEXT("Belt"), nullptr, 1.0f);
	Expect(TEXT("the aura slot with no element, on a ring with no weapon held"), AnyAura, TEXT("Ring"), nullptr, 1.0f);
	Expect(TEXT("two elements, on a weapon of neither"), TwoElements, TEXT("Weapon"), &SwordOfDemonic, 1.0f);
	Expect(TEXT("a generic row bound to weapons, on a weapon"), GenericForWeaponsOnly, TEXT("Weapon"), nullptr, 1.0f);
	Expect(TEXT("a generic row bound to weapons, on a ring"), GenericForWeaponsOnly, TEXT("Ring"), nullptr, 0.0f);

	// ON NOTHING BUT A WEAPON OR A RING, A SKILL ROW IS NOT A CANDIDATE, EVEN WITH ITS OWN WEAPON GIVEN.
	for (const TCHAR* Slot : {TEXT("Chest"), TEXT("Head"), TEXT("Belt"), TEXT("Necklace"), TEXT("Relic")})
	{
		Expect(*FString::Printf(TEXT("the War Axe's row on a %s"), Slot), WarAxe, Slot, &AxeOfWar, 0.0f);
		Expect(*FString::Printf(TEXT("the War aura's row on a %s"), Slot), WarAura, Slot, &AxeOfWar, 0.0f);
	}

	// A WEAPON: ITS OWN SKILLS AT 4, EVERY OTHER SKILL'S AT 0.
	Expect(TEXT("**the War Axe's row on an Axe carrying War**"), WarAxe, TEXT("Weapon"), &AxeOfWar, ExpectFavoured);
	Expect(TEXT("with a trigger tag too"), WarAxeOnAKill, TEXT("Weapon"), &AxeOfWar, ExpectFavoured);
	Expect(TEXT("on an Axe carrying War among others"), WarAxe, TEXT("Weapon"), &AxeOfWarAndDemonic, ExpectFavoured);
	Expect(TEXT("**on an Axe carrying Demonic: another damage type's skill**"), WarAxe, TEXT("Weapon"), &AxeOfDemonic,
		   0.0f);
	Expect(TEXT("**on a Sword carrying War: another weapon type's skill**"), WarAxe, TEXT("Weapon"), &SwordOfWar, 0.0f);
	Expect(TEXT("on a weapon the draw is told nothing of"), WarAxe, TEXT("Weapon"), nullptr, 0.0f);
	Expect(TEXT("on a weapon told of no weapon"), WarAxe, TEXT("Weapon"), &Nothing, 0.0f);
	Expect(TEXT("the War aura's row on an Axe carrying War"), WarAura, TEXT("Weapon"), &AxeOfWar, ExpectFavoured);
	Expect(TEXT("the War aura's row on an Axe carrying Demonic"), WarAura, TEXT("Weapon"), &AxeOfDemonic, 0.0f);
	Expect(TEXT("a two-handed crossbow's row on a 2H Crossbow: the type's space is not in the tag"), WarCrossbow2H,
		   TEXT("Weapon"), &TwoHandedCrossbowOfWar, ExpectFavoured);
	Expect(TEXT("and not on a one-handed Crossbow"), WarCrossbow2H, TEXT("Weapon"), &CrossbowOfWar, 0.0f);
	Expect(TEXT("a War Axe row bound to weapons, on an Axe carrying War"), WarAxeForWeaponsOnly, TEXT("Weapon"),
		   &AxeOfWar, ExpectFavoured);

	// A RING: THE HELD WEAPONS' SKILLS AT 4, EVERY OTHER SKILL'S AT 1/32.
	Expect(TEXT("**the War Axe's row on a ring, a War Axe held**"), WarAxe, TEXT("Ring"), &AxeOfWar, ExpectFavoured);
	Expect(TEXT("**on a ring, a Demonic Sword held**"), WarAxe, TEXT("Ring"), &SwordOfDemonic, ExpectUnheld);
	Expect(TEXT("**on a ring, no weapon held**"), WarAxe, TEXT("Ring"), nullptr, ExpectUnheld);
	Expect(TEXT("on a ring, an empty list held"), WarAxe, TEXT("Ring"), &Nothing, ExpectUnheld);
	Expect(TEXT("on a ring, the War Axe held second"), WarAxe, TEXT("Ring"), &SwordOfDemonicThenAxeOfWar,
		   ExpectFavoured);
	Expect(TEXT("**on a ring, a Demonic Axe and a War Sword held: each weapon its own types, so no War Axe**"), WarAxe,
		   TEXT("Ring"), &AxeOfDemonicAndSwordOfWar, ExpectUnheld);
	Expect(TEXT("the War aura's row on a ring, a War Sword held"), WarAura, TEXT("Ring"), &SwordOfWar, ExpectFavoured);
	Expect(TEXT("the War aura's row on a ring, a Demonic Axe held"), WarAura, TEXT("Ring"), &AxeOfDemonic, ExpectUnheld);
	Expect(TEXT("the War aura's row on a ring, no weapon held"), WarAura, TEXT("Ring"), nullptr, ExpectUnheld);
	Expect(TEXT("**a War Axe row bound to weapons, on a ring with a War Axe held: the slot tag comes first**"),
		   WarAxeForWeaponsOnly, TEXT("Ring"), &AxeOfWar, 0.0f);
	return true;
}

// ---------------------------------------------------------------------------------------------------------------------
// WHICH WEAPONS AN ITEM FAVOURS.
// ---------------------------------------------------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSkillEnchantmentFavouredWeaponsTest,
	"Cataclysm.SkillEnchantmentRoll.AWeaponFavoursItselfAndARingTheWeaponsHeld",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmSkillEnchantmentFavouredWeaponsTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmSkillEnchantmentRollTest;
	using FDrop = UCataclysmDropRoll;

	const TArray<FCataclysmWeaponCarrying> Held = {Carrying(TEXT("Sword"), {TEXT("Demonic")}),
												  Carrying(TEXT("Whip"), {TEXT("War")})};
	auto Describe = [](const TArray<FCataclysmWeaponCarrying>& Weapons)
	{
		return FString::JoinBy(Weapons, TEXT("; "), [](const FCataclysmWeaponCarrying& Each)
		{
			return FString::Printf(TEXT("%s of %s"), *Each.WeaponType, *FString::Join(Each.DamageTypes, TEXT("+")));
		});
	};

	TestEqual(TEXT("an Axe carrying War and Demonic favours itself, with both"),
			  Describe(FDrop::FavouredWeaponsFor(TEXT("Weapon"), TEXT("Axe"),
												 {FName(TEXT("War")), FName(TEXT("Demonic"))}, nullptr)),
			  FString(TEXT("Axe of War+Demonic")));
	TestEqual(TEXT("**a weapon favours itself and not the weapons held**"),
			  Describe(FDrop::FavouredWeaponsFor(TEXT("Weapon"), TEXT("Axe"), {FName(TEXT("War"))}, &Held)),
			  FString(TEXT("Axe of War")));
	TestEqual(TEXT("a damage type named twice is favoured once"),
			  Describe(FDrop::FavouredWeaponsFor(TEXT("Weapon"), TEXT("Axe"),
												 {FName(TEXT("War")), FName(TEXT("War"))}, nullptr)),
			  FString(TEXT("Axe of War")));
	TestEqual(TEXT("a weapon slot item with no weapon type favours nothing"),
			  FDrop::FavouredWeaponsFor(TEXT("Weapon"), FString(), {FName(TEXT("War"))}, &Held).Num(), 0);
	TestEqual(TEXT("**a ring favours the weapons held, each with its own types**"),
			  Describe(FDrop::FavouredWeaponsFor(TEXT("Ring"), FString(), {}, &Held)),
			  FString(TEXT("Sword of Demonic; Whip of War")));
	TestEqual(TEXT("a ring with no weapon held favours nothing"),
			  FDrop::FavouredWeaponsFor(TEXT("Ring"), FString(), {}, nullptr).Num(), 0);
	TestEqual(TEXT("a chest favours nothing, whatever is held"),
			  FDrop::FavouredWeaponsFor(TEXT("Chest"), FString(), {}, &Held).Num(), 0);
	return true;
}

// ---------------------------------------------------------------------------------------------------------------------
// THE DRAW, SAMPLED ON MADE TABLES.
//
// Each table holds weight 4 rows only, so every draw is from one band and a row's share is its weight over the band's
// total. Each test draws from one fixed seed, so it draws the same every run; the tolerance is about four standard
// deviations of the share at that many draws, and each test states the alternative it tells apart in multiples of it.
// ---------------------------------------------------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSkillEnchantmentWeaponDrawTest,
	"Cataclysm.SkillEnchantmentRoll.AWeaponDrawsItsOwnSkillsRowsFourTimesAsOftenAndNoOtherSkills",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * An Axe carrying War, from eight generic rows, the War Axe's row, the War aura's, and three rows it may not roll: the
 * War Sword's, the Demonic Axe's and the Demonic aura's. Its own two weigh 4 each against 8, so each is drawn 4 in 16.
 *
 * TOLERANCE 0.02 on 10,000 draws, about 4.6 standard deviations of a share of 0.25. THE GAP TOLD APART: a favour of 2
 * gives 2 in 12, 0.167, 4.2 tolerances away; no favour gives 1 in 10, 7.5 tolerances away. The three rows it may not
 * roll are exactly 0, which no seed can change.
 */
bool FCataclysmSkillEnchantmentWeaponDrawTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmSkillEnchantmentRollTest;

	TArray<FString> Lines;
	AddEightGeneric(Lines);
	Lines.Add(TableLine(TEXT("WarAxe"), 4, TEXT("Item.Weapon.Axe, Element.War, Slot.Ultimate")));
	Lines.Add(TableLine(TEXT("WarAura"), 4, TEXT("Element.War, Slot.Aura")));
	Lines.Add(TableLine(TEXT("WarSword"), 4, TEXT("Item.Weapon.Sword, Element.War, Slot.Movement")));
	Lines.Add(TableLine(TEXT("DemonicAxe"), 4, TEXT("Item.Weapon.Axe, Element.Demonic, Slot.Ultimate")));
	Lines.Add(TableLine(TEXT("DemonicAura"), 4, TEXT("Element.Demonic, Slot.Aura")));
	const UDataTable* Positives = MadeTable(*this, Lines);
	const UDataTable* Negatives = OneDrawback(*this);
	if (!Positives || !Negatives)
	{
		return false;
	}

	constexpr int32 Draws = 10000;
	const TArray<FCataclysmWeaponCarrying> Itself = {Carrying(TEXT("Axe"), {TEXT("War")})};
	const TMap<FName, int32> Counts = DrawOnePairEach(*this, Positives, Negatives, TEXT("Weapon"), &Itself, 2882, Draws);

	TestShare(*this, TEXT("**the War Axe's row**"), CountOf(Counts, TEXT("WarAxe")), Draws, 4.0 / 16.0, 0.02);
	TestShare(*this, TEXT("**the War aura's row**"), CountOf(Counts, TEXT("WarAura")), Draws, 4.0 / 16.0, 0.02);
	TestEqual(TEXT("**the War Sword's row is never drawn on an Axe**"), CountOf(Counts, TEXT("WarSword")), 0);
	TestEqual(TEXT("**the Demonic Axe's row is never drawn on an Axe carrying only War**"),
			  CountOf(Counts, TEXT("DemonicAxe")), 0);
	TestEqual(TEXT("the Demonic aura's row is never drawn on it either"), CountOf(Counts, TEXT("DemonicAura")), 0);

	// CONTROL: TOLD NOTHING OF THE WEAPON, THE SAME DRAW ROLLS NO SKILL ROW AT ALL, AND EVERY GENERIC ROW EQUALLY.
	const TMap<FName, int32> Untold = DrawOnePairEach(*this, Positives, Negatives, TEXT("Weapon"), nullptr, 2882, Draws);
	TestEqual(TEXT("control: told nothing, no skill row"),
			  CountOf(Untold, TEXT("WarAxe")) + CountOf(Untold, TEXT("WarAura")) + CountOf(Untold, TEXT("WarSword"))
				  + CountOf(Untold, TEXT("DemonicAxe")) + CountOf(Untold, TEXT("DemonicAura")),
			  0);
	TestShare(*this, TEXT("control: told nothing, one generic row"), CountOf(Untold, TEXT("Generic01")), Draws,
			  1.0 / 8.0, 0.015);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSkillEnchantmentRingDrawTest,
	"Cataclysm.SkillEnchantmentRoll.ARingFavoursTheHeldSkillsAndDrawsTheRestAtOneInThirtyTwo",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * A ring, a War Axe held, from eight generic rows, the War Axe's row and thirty-two rows of a skill not held. Their
 * weights are 8 x 1, 4 and 32 x 1/32 = 1, thirteen in all: the held row 4 in 13, the thirty-two together 1 in 13.
 *
 * THE HELD ROW: tolerance 0.02 on 10,000 draws, about 4.3 standard deviations of 0.308. No favour gives 1 in 10, 10.4
 * tolerances away.
 *
 * THE ROWS NOT HELD, together: tolerance 0.012, about 4.5 standard deviations of 0.077. Never drawn (a weight of 0) is
 * 6.4 tolerances away; a weight of 1/16 gives 2 in 14, 0.143, 5.5 away; as likely as a generic row gives 32 in 44,
 * 54 away.
 */
bool FCataclysmSkillEnchantmentRingDrawTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmSkillEnchantmentRollTest;

	TArray<FString> Lines;
	AddEightGeneric(Lines);
	Lines.Add(TableLine(TEXT("WarAxe"), 4, TEXT("Item.Weapon.Axe, Element.War, Slot.Ultimate")));
	for (int32 Index = 1; Index <= 32; ++Index)
	{
		Lines.Add(TableLine(FString::Printf(TEXT("NotHeld%02d"), Index), 4,
							TEXT("Item.Weapon.Sword, Element.Demonic, Slot.Movement")));
	}
	const UDataTable* Positives = MadeTable(*this, Lines);
	const UDataTable* Negatives = OneDrawback(*this);
	if (!Positives || !Negatives)
	{
		return false;
	}

	constexpr int32 Draws = 10000;
	const TArray<FCataclysmWeaponCarrying> Held = {Carrying(TEXT("Axe"), {TEXT("War")})};
	const TMap<FName, int32> Counts = DrawOnePairEach(*this, Positives, Negatives, TEXT("Ring"), &Held, 20261204, Draws);

	int32 NotHeld = 0;
	for (int32 Index = 1; Index <= 32; ++Index)
	{
		NotHeld += CountOf(Counts, *FString::Printf(TEXT("NotHeld%02d"), Index));
	}
	TestShare(*this, TEXT("**the held War Axe's row**"), CountOf(Counts, TEXT("WarAxe")), Draws, 4.0 / 13.0, 0.02);
	TestShare(*this, TEXT("**the thirty-two rows of a skill not held, together**"), NotHeld, Draws, 1.0 / 13.0, 0.012);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSkillEnchantmentTwoHeldDrawTest,
	"Cataclysm.SkillEnchantmentRoll.ARingFavoursBothHeldWeaponsEachWithItsOwnTypes",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * A ring, a War Axe and a Demonic Sword held, from eight generic rows, the War Axe's row, the Demonic Sword's, and the
 * War Sword's, which neither weapon gives: weights 8, 4, 4 and 1/32, 16.03 in all.
 *
 * EACH HELD ROW: tolerance 0.02 on 10,000 draws, about 4.6 standard deviations of 0.2495. Only the first weapon
 * counting would leave the Demonic Sword's at 1/32 in 12.06, 0.003, 12.3 tolerances away.
 *
 * THE WAR SWORD'S: tolerance 0.004, about 9 standard deviations of 0.002. Pooling every held type with every held
 * weapon would favour it, 4 in 20, 49 tolerances away.
 */
bool FCataclysmSkillEnchantmentTwoHeldDrawTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmSkillEnchantmentRollTest;

	TArray<FString> Lines;
	AddEightGeneric(Lines);
	Lines.Add(TableLine(TEXT("WarAxe"), 4, TEXT("Item.Weapon.Axe, Element.War, Slot.Ultimate")));
	Lines.Add(TableLine(TEXT("DemonicSword"), 4, TEXT("Item.Weapon.Sword, Element.Demonic, Slot.Heavy")));
	Lines.Add(TableLine(TEXT("WarSword"), 4, TEXT("Item.Weapon.Sword, Element.War, Slot.Movement")));
	const UDataTable* Positives = MadeTable(*this, Lines);
	const UDataTable* Negatives = OneDrawback(*this);
	if (!Positives || !Negatives)
	{
		return false;
	}

	constexpr int32 Draws = 10000;
	const TArray<FCataclysmWeaponCarrying> Held = {Carrying(TEXT("Axe"), {TEXT("War")}),
												  Carrying(TEXT("Sword"), {TEXT("Demonic")})};
	const TMap<FName, int32> Counts = DrawOnePairEach(*this, Positives, Negatives, TEXT("Ring"), &Held, 7331, Draws);

	constexpr double Total = 8.0 + 4.0 + 4.0 + 1.0 / 32.0;
	TestShare(*this, TEXT("**the War Axe's row**"), CountOf(Counts, TEXT("WarAxe")), Draws, 4.0 / Total, 0.02);
	TestShare(*this, TEXT("**the Demonic Sword's row**"), CountOf(Counts, TEXT("DemonicSword")), Draws, 4.0 / Total,
			  0.02);
	TestShare(*this, TEXT("**the War Sword's row, which neither weapon gives**"), CountOf(Counts, TEXT("WarSword")),
			  Draws, (1.0 / 32.0) / Total, 0.004);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSkillEnchantmentNoWeaponDrawTest,
	"Cataclysm.SkillEnchantmentRoll.ARingWithNoWeaponHeldDrawsEverySkillRowAtTheLowerChance",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * A ring, no weapon held, from eight generic rows and four skill and aura rows of two weapons and two damage types:
 * each skill row weighs 1/32, so the four together are 0.125 in 8.125, 0.0154.
 *
 * TOLERANCE 0.004 on 20,000 draws, about 4.6 standard deviations. Never drawn is 3.8 tolerances away; favoured, 16 in
 * 24, is 163 away; as likely as a generic row, 4 in 12, is 79 away. THE COORDINATING SESSION'S READING, 2026-12-04:
 * with no weapon held every skill row is a skill not held, so none is favoured over another.
 */
bool FCataclysmSkillEnchantmentNoWeaponDrawTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmSkillEnchantmentRollTest;

	TArray<FString> Lines;
	AddEightGeneric(Lines);
	Lines.Add(TableLine(TEXT("WarAxe"), 4, TEXT("Item.Weapon.Axe, Element.War, Slot.Ultimate")));
	Lines.Add(TableLine(TEXT("DemonicSword"), 4, TEXT("Item.Weapon.Sword, Element.Demonic, Slot.Heavy")));
	Lines.Add(TableLine(TEXT("WarAura"), 4, TEXT("Element.War, Slot.Aura")));
	Lines.Add(TableLine(TEXT("DemonicAura"), 4, TEXT("Element.Demonic, Slot.Aura")));
	const UDataTable* Positives = MadeTable(*this, Lines);
	const UDataTable* Negatives = OneDrawback(*this);
	if (!Positives || !Negatives)
	{
		return false;
	}

	constexpr int32 Draws = 20000;
	const TMap<FName, int32> Counts = DrawOnePairEach(*this, Positives, Negatives, TEXT("Ring"), nullptr, 2882, Draws);
	const int32 Skill = CountOf(Counts, TEXT("WarAxe")) + CountOf(Counts, TEXT("DemonicSword"))
		+ CountOf(Counts, TEXT("WarAura")) + CountOf(Counts, TEXT("DemonicAura"));
	TestShare(*this, TEXT("**the four skill and aura rows together**"), Skill, Draws, 0.125 / 8.125, 0.004);
	return true;
}

// ---------------------------------------------------------------------------------------------------------------------
// THE REAL TABLE: NOTHING BUT A WEAPON OR A RING EVER ROLLS A SKILL ROW.
// ---------------------------------------------------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSkillEnchantmentRealTableSlotsTest,
	"Cataclysm.SkillEnchantmentRoll.NoArmourNecklaceOrRelicHasASkillRowAmongItsCandidates",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Every skill and aura row of `game/Data/EnchantmentsPositive.csv`, asked of every slot the item bases table names but
 * Weapon and Ring, with its OWN weapon held, so the slot is the only reason it is refused. And the same rows on a weapon
 * of their own type and damage type, and on a ring with that weapon held, as the control that they are candidates
 * somewhere.
 */
bool FCataclysmSkillEnchantmentRealTableSlotsTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmSkillEnchantmentRollTest;
	using FDrop = UCataclysmDropRoll;

	const UDataTable* Positives = LoadTable<FCataclysmEnchantmentRow>(TEXT("EnchantmentsPositive.csv"));
	if (!TestNotNull(TEXT("set-up: the positive enchantment table"), Positives))
	{
		return false;
	}

	const TArray<FString> NotWeaponOrRing = {TEXT("Belt"), TEXT("Boots"), TEXT("Chest"), TEXT("Gloves"), TEXT("Head"),
											 TEXT("Necklace"), TEXT("Pants"), TEXT("Relic"), TEXT("Shoulders")};
	int32 Scoped = 0;
	int32 Refused = 0;
	int32 OnTheirOwn = 0;
	Positives->ForeachRow<FCataclysmEnchantmentRow>(TEXT("SkillEnchantmentRoll"),
		[&](const FName& Key, const FCataclysmEnchantmentRow& Row)
		{
			FString WeaponTag;
			FString DamageType;
			const ECataclysmEnchantmentScope Scope = FDrop::EnchantmentScopeOf(Row, WeaponTag, DamageType);
			if (Scope == ECataclysmEnchantmentScope::Generic)
			{
				return;
			}
			++Scoped;
			// ITS OWN WEAPON: the tag's type, which has no spaces and so matches itself, or any type for an aura.
			const FString WeaponType =
				Scope == ECataclysmEnchantmentScope::Skill ? WeaponTag.RightChop(12) : FString(TEXT("Sword"));
			const TArray<FCataclysmWeaponCarrying> Own = {Carrying(*WeaponType, {DamageType})};
			for (const FString& Slot : NotWeaponOrRing)
			{
				const float Weight = FDrop::EnchantmentRowWeightOn(Row, Slot, &Own);
				Refused += Weight == 0.0f ? 1 : 0;
				if (Weight != 0.0f)
				{
					AddError(FString::Printf(TEXT("%s weighs %f on a %s"), *Key.ToString(), Weight, *Slot));
				}
			}
			OnTheirOwn += FDrop::EnchantmentRowWeightOn(Row, TEXT("Weapon"), &Own) == ExpectFavoured
				&& FDrop::EnchantmentRowWeightOn(Row, TEXT("Ring"), &Own) == ExpectFavoured ? 1 : 0;
		});

	AddInfo(FString::Printf(TEXT("SKILL ROWS: %d skill and aura rows, refused on %d slots each"), Scoped,
							NotWeaponOrRing.Num()));
	TestTrue(TEXT("control: the table holds at least one skill or aura row"), Scoped > 0);
	TestEqual(TEXT("**every one is refused on every slot but a weapon or a ring**"), Refused,
			  Scoped * NotWeaponOrRing.Num());
	TestEqual(TEXT("control: every one is favoured on its own weapon, and on a ring with it held"), OnTheirOwn, Scoped);
	return true;
}

// ---------------------------------------------------------------------------------------------------------------------
// THE DROP ITSELF: A RING ROLLED WITH WEAPONS HELD, AND A WEAPON ROLLED ON ITS OWN.
// ---------------------------------------------------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSkillEnchantmentRollItemTest,
	"Cataclysm.SkillEnchantmentRoll.ARolledRingFavoursTheHeldWeaponsAndARolledWeaponOnlyItsOwnSkills",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * `RollItem` with the real bases and made enchantment tables, every item Legendary so it carries one pair.
 *
 * RINGS: eight generic rows and the War Axe's. With a War Axe held the row weighs 4 in 12, 0.333: tolerance 0.04 on
 * 2,000 rings, about 3.8 standard deviations; the lower chance's 0.004 is 8.2 tolerances away. With none held, 1/32 in
 * 8.03, 0.004: tolerance 0.01, about 7 standard deviations; as likely as a generic row, 1 in 9, is 10.7 away.
 *
 * WEAPONS: a row for every weapon type with War and with Demonic. Each weapon's drawn skill row must be its own type and
 * one of the damage types it rolled; that is exact, whatever the seed. The control counts how many it drew.
 */
bool FCataclysmSkillEnchantmentRollItemTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmSkillEnchantmentRollTest;
	using FDrop = UCataclysmDropRoll;

	UDataTable* Bases = LoadTable<FCataclysmItemBaseRow>(TEXT("ItemBases.csv"));
	UDataTable* Affixes = LoadTable<FCataclysmAffixRow>(TEXT("Affixes.csv"));
	UDataTable* Rarities = LoadTable<FCataclysmGearRarityRow>(TEXT("GearRarity.csv"));
	UDataTable* Sockets = LoadTable<FCataclysmItemSocketRow>(TEXT("ItemSockets.csv"));
	UDataTable* AffixTiers = LoadTable<FCataclysmAffixTierRow>(TEXT("AffixTiers.csv"));
	UDataTable* WeaponSkills = LoadTable<FCataclysmWeaponSkillRow>(TEXT("WeaponSkills.csv"));
	if (!TestTrue(TEXT("set-up: every real table loaded"),
				  Bases && Affixes && Rarities && Sockets && AffixTiers && WeaponSkills))
	{
		return false;
	}

	auto Roll = [&](const UDataTable* Positives, const UDataTable* Negatives, const TCHAR* Slot, int32 Seed,
					const TArray<FCataclysmWeaponCarrying>* Held, FCataclysmItem& OutItem)
	{
		FRandomStream Stream(Seed);
		return FDrop::RollItem(Bases, Affixes, Rarities, Sockets, AffixTiers, WeaponSkills, Positives, Negatives, Slot,
							   /*DifficultyTier=*/8, /*MagicFind=*/0.0f, Stream, OutItem, /*bChaoticTiers=*/false,
							   /*EnchantmentEffectTable=*/nullptr, ECataclysmRarity::Legendary, ECataclysmRarity::Legendary,
							   /*RarityTier=*/0, Held)
			&& OutItem.Enchantments.Num() == 1;
	};

	// RINGS.
	{
		TArray<FString> Lines;
		AddEightGeneric(Lines);
		Lines.Add(TableLine(TEXT("WarAxe"), 4, TEXT("Item.Weapon.Axe, Element.War, Slot.Ultimate")));
		const UDataTable* Positives = MadeTable(*this, Lines);
		const UDataTable* Negatives = OneDrawback(*this);
		if (!Positives || !Negatives)
		{
			return false;
		}
		constexpr int32 Rings = 2000;
		const TArray<FCataclysmWeaponCarrying> Held = {Carrying(TEXT("Axe"), {TEXT("War")})};
		int32 HeldDrew = 0;
		int32 NoneDrew = 0;
		int32 Failed = 0;
		for (int32 Seed = 1; Seed <= Rings; ++Seed)
		{
			FCataclysmItem WithHeld;
			FCataclysmItem WithNone;
			if (!Roll(Positives, Negatives, TEXT("Ring"), Seed, &Held, WithHeld)
				|| !Roll(Positives, Negatives, TEXT("Ring"), Seed, nullptr, WithNone))
			{
				++Failed;
				continue;
			}
			HeldDrew += WithHeld.Enchantments[0].Positive == FName(TEXT("WarAxe")) ? 1 : 0;
			NoneDrew += WithNone.Enchantments[0].Positive == FName(TEXT("WarAxe")) ? 1 : 0;
		}
		TestEqual(TEXT("set-up: every ring rolled Legendary, with one pair"), Failed, 0);
		TestShare(*this, TEXT("**a War Axe held: the War Axe's row**"), HeldDrew, Rings, 4.0 / 12.0, 0.04);
		TestShare(*this, TEXT("**none held: the War Axe's row**"), NoneDrew, Rings, (1.0 / 32.0) / (8.0 + 1.0 / 32.0),
				  0.01);
	}

	// WEAPONS.
	{
		TArray<FString> Lines;
		AddEightGeneric(Lines);
		TSet<FString> WeaponTypes;
		Bases->ForeachRow<FCataclysmItemBaseRow>(TEXT("SkillEnchantmentRoll"),
			[&WeaponTypes](const FName&, const FCataclysmItemBaseRow& Row)
			{
				if (!Row.WeaponType.IsEmpty())
				{
					WeaponTypes.Add(Row.WeaponType.Replace(TEXT(" "), TEXT("")));
				}
			});
		for (const FString& Type : WeaponTypes)
		{
			for (const TCHAR* Element : {TEXT("War"), TEXT("Demonic")})
			{
				Lines.Add(TableLine(FString::Printf(TEXT("%s%s"), Element, *Type), 4,
									*FString::Printf(TEXT("Item.Weapon.%s, Element.%s, Slot.Special"), *Type,
													 Element)));
			}
		}
		const UDataTable* Positives = MadeTable(*this, Lines);
		const UDataTable* Negatives = OneDrawback(*this);
		if (!Positives || !Negatives)
		{
			return false;
		}
		constexpr int32 Weapons = 2000;
		int32 Own = 0;
		int32 NotOwn = 0;
		int32 Failed = 0;
		const TArray<FCataclysmWeaponCarrying> HeldElsewhere = {Carrying(TEXT("Whip"), {TEXT("War"), TEXT("Demonic")})};
		for (int32 Seed = 1; Seed <= Weapons; ++Seed)
		{
			FCataclysmItem Item;
			// A WHIP OF BOTH TYPES HELD, which a weapon must ignore.
			if (!Roll(Positives, Negatives, TEXT("Weapon"), Seed, &HeldElsewhere, Item))
			{
				++Failed;
				continue;
			}
			const FCataclysmEnchantmentRow* Drawn =
				Positives->FindRow<FCataclysmEnchantmentRow>(Item.Enchantments[0].Positive, TEXT("SkillEnchantmentRoll"));
			const FCataclysmItemBaseRow* Base = Bases->FindRow<FCataclysmItemBaseRow>(Item.Base, TEXT("SkillEnchantmentRoll"));
			FString WeaponTag;
			FString DamageType;
			if (!Drawn || !Base
				|| UCataclysmDropRoll::EnchantmentScopeOf(*Drawn, WeaponTag, DamageType)
					   == ECataclysmEnchantmentScope::Generic)
			{
				continue;
			}
			const bool bOwnType = WeaponTag.Equals(TEXT("Item.Weapon.") + Base->WeaponType.Replace(TEXT(" "), TEXT("")));
			const bool bOwnDamage = Item.DamageTypes.Contains(FName(*DamageType));
			if (bOwnType && bOwnDamage)
			{
				++Own;
			}
			else
			{
				++NotOwn;
				AddError(FString::Printf(TEXT("a %s carrying %s drew %s"), *Base->WeaponType,
										 *FString::JoinBy(Item.DamageTypes, TEXT("+"),
														  [](const FName& Type) { return Type.ToString(); }),
										 *Item.Enchantments[0].Positive.ToString()));
			}
		}
		TestEqual(TEXT("set-up: every weapon rolled Legendary, with one pair"), Failed, 0);
		AddInfo(FString::Printf(TEXT("WEAPONS: %d of %d drew a row of their own skills"), Own, Weapons));
		TestTrue(TEXT("control: some weapon drew a row of its own skills"), Own > 0);
		TestEqual(TEXT("**no weapon drew another weapon type's or another damage type's row**"), NotOwn, 0);
	}
	return true;
}

// ---------------------------------------------------------------------------------------------------------------------
// WHICH WEAPONS THE PLAYER HOLDS.
// ---------------------------------------------------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSkillEnchantmentHeldWeaponsTest,
	"Cataclysm.SkillEnchantmentRoll.TheHeldWeaponsAreTheWornOnesEachWithItsOwnTypes",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * `UCataclysmDropSpawner::HeldWeaponsOf` and `PlayerHeldWeapons`, which a kill's drops and the forge's imprint read:
 * nothing worn is nothing held; a War Axe worn is a War Axe held; a Demonic Sword beside it is both, each with its own
 * type. The player is the world's first player controller's pawn, as a kill's drops find it.
 */
bool FCataclysmSkillEnchantmentHeldWeaponsTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmSkillEnchantmentRollTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("set-up: a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	ACataclysmPlayerState* State = World->SpawnActor<ACataclysmPlayerState>();
	APlayerController* Controller = World->SpawnActor<APlayerController>();
	ACataclysmPlayerCharacter* Character =
		World->SpawnActor<ACataclysmPlayerCharacter>(FVector::ZeroVector, FRotator::ZeroRotator);
	if (!TestTrue(TEXT("set-up: a player state, a controller and a character"), State && Controller && Character))
	{
		return false;
	}
	Controller->SetPlayerState(State);
	Controller->Possess(Character);
	UCataclysmEquipmentComponent* Equipment = Character->GetEquipment();
	if (!TestNotNull(TEXT("set-up: its equipment"), Equipment)
		|| !TestTrue(TEXT("set-up: it is the world's first player controller's pawn"),
					 World->GetFirstPlayerController() == Controller && Controller->GetPawn() == Character))
	{
		return false;
	}
	Equipment->UnequipEverything();

	auto Describe = [](const TArray<FCataclysmWeaponCarrying>& Weapons)
	{
		return FString::JoinBy(Weapons, TEXT("; "), [](const FCataclysmWeaponCarrying& Each)
		{
			return FString::Printf(TEXT("%s of %s"), *Each.WeaponType, *FString::Join(Each.DamageTypes, TEXT("+")));
		});
	};
	auto Wear = [this, Equipment](const TCHAR* Base, FName Type, ECataclysmGearSlot Slot)
	{
		FCataclysmItem Item;
		Item.Base = FName(Base);
		Item.DamageTypes = {Type};
		FCataclysmItem Removed;
		FCataclysmItem AlsoRemoved;
		const ECataclysmEquipResult Result = Equipment->EquipInto(Item, Slot, Removed, AlsoRemoved);
		return TestTrue(*FString::Printf(TEXT("set-up: %s goes on"), Base),
						Result == ECataclysmEquipResult::Equipped || Result == ECataclysmEquipResult::Swapped);
	};

	TestEqual(TEXT("nothing worn, nothing held"), UCataclysmDropSpawner::HeldWeaponsOf(Character).Num(), 0);
	TestEqual(TEXT("no character, nothing held"), UCataclysmDropSpawner::HeldWeaponsOf(nullptr).Num(), 0);

	if (!Wear(TEXT("Weapon_Axe"), FName(TEXT("War")), ECataclysmGearSlot::Weapon1))
	{
		return false;
	}
	TestEqual(TEXT("**a War Axe worn is a War Axe held**"), Describe(UCataclysmDropSpawner::HeldWeaponsOf(Character)),
			  FString(TEXT("Axe of War")));

	if (!Wear(TEXT("Weapon_Sword"), FName(TEXT("Demonic")), ECataclysmGearSlot::Weapon2))
	{
		return false;
	}
	TestEqual(TEXT("**and a Demonic Sword beside it, both, each with its own type**"),
			  Describe(UCataclysmDropSpawner::HeldWeaponsOf(Character)), FString(TEXT("Axe of War; Sword of Demonic")));
	TestEqual(TEXT("**the kill's drops read the same from the world**"),
			  Describe(UCataclysmDropSpawner::PlayerHeldWeapons(World)), FString(TEXT("Axe of War; Sword of Demonic")));
	TestEqual(TEXT("no world, nothing held"), UCataclysmDropSpawner::PlayerHeldWeapons(nullptr).Num(), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSkillEnchantmentKillDropsTest,
	"Cataclysm.SkillEnchantmentRoll.AKillsRingsReadTheWeaponsThePlayerHolds",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * THE LIVE PATH: `UCataclysmDropSpawner::SpawnDropsFor`, the same kills from the same seed, once with the player
 * holding a Sword carrying War and Demonic and once holding nothing. The Sword's skills (Lunge, Flashpoint and Quench
 * among the built rows) are favoured on a ring only when the drop reads what the player holds, so the two runs'
 * drops differ, and THE FIRST ITEM THAT DIFFERS IS A RING: a weapon favours its own skills whatever is held, and nothing
 * else rolls a skill row, so every item before it is the same. (After it the two streams may part, because a set drawn
 * in place of an ordinary row draws no drawback, so the items after it are not compared.)
 *
 * NOT A SAMPLED SHARE: every kill draws from one fixed seed, so the two runs part at the same item every time. The run
 * prints where.
 */
bool FCataclysmSkillEnchantmentKillDropsTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmSkillEnchantmentRollTest;

	const CataclysmTestWorld::FScopedDifficultyTier Scoped(8);
	auto DropsFrom = [this](bool bHoldTheSword, TArray<FString>& OutDrops)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!TestNotNull(TEXT("set-up: a world"), World))
		{
			return false;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(false); };
		ACataclysmPlayerState* State = World->SpawnActor<ACataclysmPlayerState>();
		APlayerController* Controller = World->SpawnActor<APlayerController>();
		ACataclysmPlayerCharacter* Character =
			World->SpawnActor<ACataclysmPlayerCharacter>(FVector::ZeroVector, FRotator::ZeroRotator);
		if (!TestTrue(TEXT("set-up: a player"), State && Controller && Character && Character->GetEquipment()))
		{
			return false;
		}
		Controller->SetPlayerState(State);
		Controller->Possess(Character);
		Character->GetEquipment()->UnequipEverything();
		if (bHoldTheSword)
		{
			FCataclysmItem Sword;
			Sword.Base = FName(TEXT("Weapon_Sword"));
			Sword.DamageTypes = {FName(TEXT("War")), FName(TEXT("Demonic"))};
			FCataclysmItem Removed;
			FCataclysmItem AlsoRemoved;
			const ECataclysmEquipResult Result =
				Character->GetEquipment()->EquipInto(Sword, ECataclysmGearSlot::Weapon1, Removed, AlsoRemoved);
			if (!TestTrue(TEXT("set-up: the Sword goes on"),
						  Result == ECataclysmEquipResult::Equipped || Result == ECataclysmEquipResult::Swapped))
			{
				return false;
			}
		}
		if (!TestEqual(TEXT("set-up: the drop reads what the test put on"),
					   UCataclysmDropSpawner::PlayerHeldWeapons(World).Num(), bHoldTheSword ? 1 : 0))
		{
			return false;
		}

		FRandomStream Stream(2882);
		for (int32 Kill = 0; Kill < 60; ++Kill)
		{
			UCataclysmDropSpawner::SpawnDropsFor(World, /*EnemyRarityStep=*/0, /*MagicFind=*/0.0f,
												 UCataclysmDropRoll::BaselineLootQuantity,
												 FVector(Kill * 400.0f, 0.0f, 40.0f), Stream, /*bMarked=*/false,
												 /*bInfested=*/false, /*GearCountGiven=*/20, /*MaterialCountGiven=*/0,
												 /*LowTierMaterialExtraChance=*/0.0f, ECataclysmRarity::Mythical);
		}
		for (TActorIterator<ACataclysmDroppedItem> It(World); It; ++It)
		{
			const FCataclysmItem& Item = It->Item;
			FString Line = Item.Base.ToString();
			for (const FCataclysmRolledEnchantment& Pair : Item.Enchantments)
			{
				Line += FString::Printf(TEXT("|%s|%s"), *Pair.Positive.ToString(), *Pair.Negative.ToString());
			}
			OutDrops.Add(Line);
		}
		return true;
	};

	TArray<FString> Held;
	TArray<FString> None;
	if (!DropsFrom(true, Held) || !DropsFrom(false, None))
	{
		return false;
	}
	if (!TestEqual(TEXT("set-up: as many drops either way"), Held.Num(), None.Num())
		|| !TestTrue(TEXT("set-up: some gear dropped"), Held.Num() > 0))
	{
		return false;
	}
	int32 Rings = 0;
	for (const FString& Line : None)
	{
		Rings += Line.StartsWith(TEXT("Ring_")) ? 1 : 0;
	}
	int32 FirstDiffering = INDEX_NONE;
	for (int32 Index = 0; Index < Held.Num() && FirstDiffering == INDEX_NONE; ++Index)
	{
		FirstDiffering = Held[Index] != None[Index] ? Index : INDEX_NONE;
	}
	AddInfo(FString::Printf(TEXT("KILL DROPS: %d items, %d rings; the first to differ is item %d: %s against %s"),
							Held.Num(), Rings, FirstDiffering,
							FirstDiffering == INDEX_NONE ? TEXT("none") : *Held[FirstDiffering],
							FirstDiffering == INDEX_NONE ? TEXT("none") : *None[FirstDiffering]));
	if (!TestTrue(TEXT("**the drops differ with the Sword held**"), FirstDiffering != INDEX_NONE))
	{
		return false;
	}
	TestTrue(TEXT("**and the first that differs is a ring**"), None[FirstDiffering].StartsWith(TEXT("Ring_"))
			 && Held[FirstDiffering].StartsWith(TEXT("Ring_")));
	return true;
}

// ---------------------------------------------------------------------------------------------------------------------
// THE FORGE'S IMPRINT FOLLOWS THE DROP'S RULE.
// ---------------------------------------------------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSkillEnchantmentImprintTest,
	"Cataclysm.SkillEnchantmentRoll.AnImprintFavoursAsADropDoes",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * `UCataclysmForge::DrawImprint` on a ring and on an Axe, over 2,000 days of one run, from eight generic rows and the
 * War Axe's. THE COORDINATING SESSION'S JUDGEMENT, 2026-12-04: a weapon reads the item itself, a ring reads the
 * crafter's held weapons.
 *
 * A RING, a War Axe held: 4 in 12, 0.333, tolerance 0.04 on 2,000 days, about 3.8 standard deviations; the lower
 * chance is 8.2 tolerances away. None held: 1/32 in 8.03, 0.004, tolerance 0.01, about 7 standard deviations; as likely
 * as a generic row, 1 in 9, is 10.7 away. AN AXE CARRYING WAR, nothing held: 4 in 12, by the item itself, as the ring
 * held. AN AXE CARRYING DEMONIC, a War Axe held: never, exactly.
 */
bool FCataclysmSkillEnchantmentImprintTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmSkillEnchantmentRollTest;

	const UDataTable* Bases = LoadTable<FCataclysmItemBaseRow>(TEXT("ItemBases.csv"));
	TArray<FString> Lines;
	AddEightGeneric(Lines);
	Lines.Add(TableLine(TEXT("WarAxe"), 4, TEXT("Item.Weapon.Axe, Element.War, Slot.Ultimate")));
	const UDataTable* Positives = MadeTable(*this, Lines);
	const UDataTable* Negatives = OneDrawback(*this);
	if (!TestNotNull(TEXT("set-up: the item bases"), Bases) || !Positives || !Negatives)
	{
		return false;
	}

	FCataclysmItem Ring;
	Ring.Base = FName(TEXT("Ring_Band"));
	FCataclysmItem WarAxe;
	WarAxe.Base = FName(TEXT("Weapon_Axe"));
	WarAxe.DamageTypes = {FName(TEXT("War"))};
	FCataclysmItem DemonicAxe;
	DemonicAxe.Base = FName(TEXT("Weapon_Axe"));
	DemonicAxe.DamageTypes = {FName(TEXT("Demonic"))};
	const TArray<FCataclysmWeaponCarrying> Held = {Carrying(TEXT("Axe"), {TEXT("War")})};

	constexpr int32 Days = 2000;
	constexpr int32 Mask = 2882;
	int32 RingHeld = 0;
	int32 RingNone = 0;
	int32 AxeItself = 0;
	int32 OtherAxe = 0;
	int32 Failed = 0;
	for (int32 Day = 1; Day <= Days; ++Day)
	{
		FCataclysmRolledEnchantment Pair;
		FRandomStream Unused;
		auto Draws = [&](const FCataclysmItem& Item, const TArray<FCataclysmWeaponCarrying>* Crafter)
		{
			if (!UCataclysmForge::DrawImprint(Item, Bases, Positives, Negatives, Mask, Day, Pair, Unused, Crafter))
			{
				++Failed;
				return 0;
			}
			return Pair.Positive == FName(TEXT("WarAxe")) ? 1 : 0;
		};
		RingHeld += Draws(Ring, &Held);
		RingNone += Draws(Ring, nullptr);
		AxeItself += Draws(WarAxe, nullptr);
		OtherAxe += Draws(DemonicAxe, &Held);
	}
	TestEqual(TEXT("set-up: every imprint drew"), Failed, 0);
	TestShare(*this, TEXT("**a ring, a War Axe held**"), RingHeld, Days, 4.0 / 12.0, 0.04);
	TestShare(*this, TEXT("**a ring, none held**"), RingNone, Days, (1.0 / 32.0) / (8.0 + 1.0 / 32.0), 0.01);
	TestShare(*this, TEXT("**an Axe carrying War, by itself**"), AxeItself, Days, 4.0 / 12.0, 0.04);
	TestEqual(TEXT("**an Axe carrying Demonic never draws the War Axe's row, whatever is held**"), OtherAxe, 0);
	return true;
}

#endif // WITH_AUTOMATION_TESTS
