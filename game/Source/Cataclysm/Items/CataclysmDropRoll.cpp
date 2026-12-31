// Copyright Stephen Dubois. All Rights Reserved.

#include "Items/CataclysmDropRoll.h"
#include "AbilitySystem/CataclysmWeaponSkills.h"
#include "Cataclysm.h"
#include "Data/CataclysmDataRows.h"
#include "Data/CataclysmHeldTable.h"
#include "Dungeon/CataclysmEnemyScore.h"
#include "Engine/DataTable.h"
// A socket's type, issue #46 slice G3, from a stream seeded through the seed mix.
#include "Empire/CataclysmSeedMix.h"
#include "Items/CataclysmGems.h"

namespace
{
	/** The slot name the Item Sockets sheet uses for a weapon. */
	const TCHAR* WeaponSlot = TEXT("Weapon");

	/**
	 * One rarity as an index into the ladder, 0 for Everyday and 7 for
	 * Cataclysmic, clamped so an out-of-range enum cannot read past the table.
	 */
	int32 LadderIndex(ECataclysmRarity Rarity)
	{
		return FMath::Clamp(static_cast<int32>(Rarity), 0,
							UCataclysmDropRoll::RarityCount - 1);
	}

	ECataclysmRarity RarityAt(int32 Index)
	{
		return static_cast<ECataclysmRarity>(
			FMath::Clamp(Index, 0, UCataclysmDropRoll::RarityCount - 1));
	}

	/**
	 * The table this project's tables are loaded with: by path, with the reason
	 * spelt out when it is not there.
	 *
	 * NAMES BOTH SCRIPTS, because the two failures look the same from here: the
	 * workbook never produced the CSV, or the CSV was never imported as an
	 * asset. UCataclysmItemModifiers::LoadBaseTable says the same thing.
	 */
	const UDataTable* LoadTableAt(const TCHAR* Path, const TCHAR* CsvName,
								  const TCHAR* SheetName)
	{
		const UDataTable* Table = CataclysmHeldTable::Load(Path);
		if (!Table)
		{
			UE_LOG(LogCataclysm, Error,
				TEXT("Could not load %s. It is produced by "
					 "tools/generate_datatable_assets.py from game/Data/%s, "
					 "which tools/generate_datatables.py produces from the %s "
					 "sheet of docs/All_Things_Cataclysm.xlsx."),
				Path, CsvName, SheetName);
		}
		return Table;
	}

	/**
	 * One rung's chance in a weighted cascade, given that the cascade reached it.
	 *
	 * THE RUNG'S WEIGHT AS A SHARE OF EVERYTHING AT OR BELOW IT. Used by the
	 * crafting material tier roll; `_cascade_step_chance` in
	 * `sim/cataclysm_sim/loot.py` is the same function on the other side.
	 *
	 * IT TAKES NO MAGIC FIND, AND IT USED TO. It multiplied this share by magic
	 * find and capped it at 1, so at +500% the Uncommon rung reached certainty
	 * and a Cataclysm Boss dropped no Common materials. Issue #891. Magic find is
	 * inside the weights passed in now, as it has been for gear since #890, and
	 * a share of the weight at or below a rung is never above one.
	 *
	 * @param Index  ONE-BASED, so it lines up with a difficulty tier.
	 */
	float CascadeStepChance(const TArray<float>& Weights, int32 Index)
	{
		if (Index < 1 || Index > Weights.Num())
		{
			return 0.0f;
		}

		float AtOrBelow = 0.0f;
		for (int32 Rung = 0; Rung < Index; ++Rung)
		{
			AtOrBelow += Weights[Rung];
		}
		if (AtOrBelow <= 0.0f)
		{
			return 0.0f;
		}

		return Weights[Index - 1] / AtOrBelow;
	}

	/**
	 * The material tier weights, weakest first, or empty, with magic find
	 * multiplied in. At no magic find they are the table's own figures.
	 */
	TArray<float> MaterialTierWeights(const UDataTable* MaterialTierTable,
									  float MagicFind)
	{
		TArray<float> Weights;
		if (!MaterialTierTable)
		{
			return Weights;
		}

		MaterialTierTable->ForeachRow<FCataclysmMaterialTierRow>(
			TEXT("MaterialTierWeights"),
			[&](const FName&, const FCataclysmMaterialTierRow& Row)
			{
				if (Row.Tier < 1)
				{
					return;
				}
				if (Row.Tier > Weights.Num())
				{
					Weights.SetNumZeroed(Row.Tier);
				}
				Weights[Row.Tier - 1] = Row.DropWeight;
			});

		// MAGIC FIND MULTIPLIES THE WEIGHTS, ONCE EVERY ROW IS READ, because a
		// tier's share of the exponent depends on how many tiers there are.
		for (int32 Index = 0; Index < Weights.Num(); ++Index)
		{
			Weights[Index] *= UCataclysmDropRoll::MaterialMagicFindMultiplier(
				Index + 1, Weights.Num(), MagicFind);
		}
		return Weights;
	}

	/**
	 * The weight of every rung from Everyday up to and including this one.
	 *
	 * AT A DIFFICULTY TIER, since issue #886, because the weights themselves
	 * move with it. Reads through UCataclysmDropRoll::DropWeightAt rather than
	 * the row's own DropWeight, which is the tier 1 figure.
	 *
	 * Returns 0 when nothing on the way up has a weight, which the caller has to
	 * treat as "there is nothing to choose between" rather than dividing by it.
	 */
	float WeightAtOrBelow(const UDataTable* GearRarityTable,
						  ECataclysmRarity Rarity, int32 DifficultyTier,
						  float MagicFind)
	{
		float Total = 0.0f;
		for (int32 Rung = 0; Rung <= LadderIndex(Rarity); ++Rung)
		{
			Total += UCataclysmDropRoll::DropWeightAt(
				GearRarityTable, RarityAt(Rung), DifficultyTier, MagicFind);
		}
		return Total;
	}

	/**
	 * The ordinary segment's weights added up at a difficulty tier.
	 *
	 * THE ARITHMETIC IS WRITTEN OUT HERE RATHER THAN GOING THROUGH DropWeightAt,
	 * and that is not duplication for its own sake: DropWeightAt asks this
	 * function for the enchanted rungs, so calling it back would recurse.
	 */
	float OrdinaryWeightTotal(const UDataTable* GearRarityTable,
							  int32 DifficultyTier)
	{
		const float Change = UCataclysmDropRoll::OrdinaryFallAt(DifficultyTier)
			/ UCataclysmDropRoll::OrdinaryFallAtTierOne;

		float Total = 0.0f;
		for (int32 Rung = 0; Rung < UCataclysmDropRoll::OrdinaryRarities; ++Rung)
		{
			if (const FCataclysmGearRarityRow* Row =
					UCataclysmDropRoll::RarityRow(GearRarityTable, RarityAt(Rung)))
			{
				const float Below = static_cast<float>(
					UCataclysmDropRoll::OrdinaryRarities - 1 - Rung);
				Total += Row->DropWeight * FMath::Pow(Change, Below);
			}
		}
		return Total;
	}
}

// ---------------------------------------------------------------------------
// The tables
// ---------------------------------------------------------------------------

const TCHAR* UCataclysmDropRoll::GearRarityTableAssetPath =
	TEXT("/Game/Data/DT_GearRarity.DT_GearRarity");
const TCHAR* UCataclysmDropRoll::ItemSocketTableAssetPath =
	TEXT("/Game/Data/DT_ItemSockets.DT_ItemSockets");
const TCHAR* UCataclysmDropRoll::AffixTierTableAssetPath =
	TEXT("/Game/Data/DT_AffixTiers.DT_AffixTiers");

const UDataTable* UCataclysmDropRoll::LoadGearRarityTable()
{
	return LoadTableAt(GearRarityTableAssetPath, TEXT("GearRarity.csv"),
					   TEXT("Gear Rarity"));
}

const UDataTable* UCataclysmDropRoll::LoadItemSocketTable()
{
	return LoadTableAt(ItemSocketTableAssetPath, TEXT("ItemSockets.csv"),
					   TEXT("Item Sockets"));
}

const UDataTable* UCataclysmDropRoll::LoadAffixTierTable()
{
	return LoadTableAt(AffixTierTableAssetPath, TEXT("AffixTiers.csv"),
					   TEXT("Affix Tiers"));
}

const UDataTable* UCataclysmDropRoll::LoadAffixTable()
{
	return LoadTableAt(TEXT("/Game/Data/DT_Affixes.DT_Affixes"),
					   TEXT("Affixes.csv"), TEXT("Affixes"));
}

const TCHAR* UCataclysmDropRoll::PositiveEnchantmentTableAssetPath =
	TEXT("/Game/Data/DT_EnchantmentsPositive.DT_EnchantmentsPositive");
const TCHAR* UCataclysmDropRoll::NegativeEnchantmentTableAssetPath =
	TEXT("/Game/Data/DT_EnchantmentsNegative.DT_EnchantmentsNegative");

const UDataTable* UCataclysmDropRoll::LoadPositiveEnchantmentTable()
{
	return LoadTableAt(PositiveEnchantmentTableAssetPath,
					   TEXT("EnchantmentsPositive.csv"), TEXT("Enchantments"));
}

const UDataTable* UCataclysmDropRoll::LoadNegativeEnchantmentTable()
{
	return LoadTableAt(NegativeEnchantmentTableAssetPath,
					   TEXT("EnchantmentsNegative.csv"), TEXT("Enchantments"));
}

FName UCataclysmDropRoll::RowNameFor(ECataclysmRarity Rarity)
{
	// THE ENUM'S OWN ENTRY NAME, not its UMETA display name. The generator keys
	// each row on the rarity as the workbook spells it, and the enum entries are
	// spelt the same way; a Python test compares the two lists so this cannot
	// drift. GetNameStringByValue returns the entry name rather than the
	// display name, which is what makes the two agree by construction on the
	// C++ side even if a display name is ever changed for the interface.
	const UEnum* Enum = StaticEnum<ECataclysmRarity>();
	if (!Enum)
	{
		return NAME_None;
	}
	return FName(*Enum->GetNameStringByValue(
		static_cast<int64>(LadderIndex(Rarity))));
}

const FCataclysmGearRarityRow* UCataclysmDropRoll::RarityRow(
	const UDataTable* GearRarityTable, ECataclysmRarity Rarity)
{
	if (!GearRarityTable)
	{
		return nullptr;
	}
	return GearRarityTable->FindRow<FCataclysmGearRarityRow>(
		RowNameFor(Rarity), TEXT("UCataclysmDropRoll::RarityRow"),
		/*bWarnIfMissing=*/false);
}

// ---------------------------------------------------------------------------
// Which rarity a drop rolls
// ---------------------------------------------------------------------------

ECataclysmRarity UCataclysmDropRoll::HighestUnpenalisedRarity(
	int32 DifficultyTier)
{
	const int32 Tier = FMath::Clamp(DifficultyTier, 1, DifficultyTiers);

	// The tier is one-based and the ladder is zero-based, so tier 1 alone
	// reaches Everyday and Quality unpenalised: index (1 - 1) + 1.
	return RarityAt(Tier - 1 + RaritiesAboveDifficulty);
}

ECataclysmRarity UCataclysmDropRoll::TierBestRarity(int32 DifficultyTier)
{
	// TWO RUNGS ABOVE THE TIER'S OWN REACH, STOPPING AT THE TOP. The cap of issue #2853 until 2026-12-16.
	const int32 Reach = LadderIndex(HighestUnpenalisedRarity(DifficultyTier));
	return RarityAt(FMath::Min(RarityCount - 1, Reach + BestRarityAboveTheReach));
}

int32 UCataclysmDropRoll::ArrivalGearLevel(const UDataTable* GearRarityTable, ECataclysmRarity Rarity,
										   int32 RarityTier)
{
	// THE SMALLER OF THE RARITY'S GATE AND THE TIER'S BEST RARITY'S GATE. The owner's ruling of 2026-12-16, rule C.
	return FMath::Min(GearLevelGateFor(GearRarityTable, Rarity),
					  GearLevelGateFor(GearRarityTable, TierBestRarity(RarityTier)));
}

ECataclysmRarity UCataclysmDropRoll::CataclysmBossPieceRarity(int32 DifficultyTier)
{
	// THE NEXT TIER'S BEST, the owner's own words for it, and the last tier's own at the last tier. Issue #2853.
	const int32 Tier = FMath::Clamp(DifficultyTier, 1, DifficultyTiers);
	return TierBestRarity(FMath::Min(Tier + 1, DifficultyTiers));
}

int32 UCataclysmDropRoll::RarityTierFor(int32 DifficultyTier, ECataclysmDungeonSubType SubType)
{
	// THE NEXT TIER'S CHANCES ON A COW LEVEL, AND THE LAST TIER'S OWN AT THE LAST. The owner's ruling of 2026-12-04.
	const int32 Tier = FMath::Clamp(DifficultyTier, 1, DifficultyTiers);
	return SubType == ECataclysmDungeonSubType::CowLevel ? FMath::Min(Tier + 1, DifficultyTiers) : Tier;
}

int32 UCataclysmDropRoll::GearRollsFor(ECataclysmDungeonSubType SubType)
{
	// TWICE THE GEAR ON A COW LEVEL, at every tier. The owner's choice of 2026-12-04.
	return SubType == ECataclysmDungeonSubType::CowLevel ? CowLevelGearRolls : 1;
}

float UCataclysmDropRoll::PenaltyAboveTheTier(ECataclysmRarity Rarity,
											  int32 DifficultyTier)
{
	const int32 Above = LadderIndex(Rarity)
		- LadderIndex(HighestUnpenalisedRarity(DifficultyTier));
	if (Above <= 0)
	{
		return 1.0f;
	}

	// AND ONCE MORE PER RUNG ABOVE THE TIER'S BEST, the owner's choice of 2026-12-16 ("Keep tiers 2-4, cut above
	// (Recommended)"). Zero rungs at or below the best, so nothing the cap of 2026-11-24 allowed moves.
	const int32 AboveTheBest =
		FMath::Max(0, LadderIndex(Rarity) - LadderIndex(TierBestRarity(DifficultyTier)));
	return FMath::Pow(RarityPenaltyAboveTheTier, static_cast<float>(Above))
		* FMath::Pow(RarityPenaltyAboveTheTiersBest, static_cast<float>(AboveTheBest));
}

int32 UCataclysmDropRoll::GearLevelGateFor(const UDataTable* GearRarityTable,
										   ECataclysmRarity Rarity)
{
	const FCataclysmGearRarityRow* Row = RarityRow(GearRarityTable, Rarity);
	return Row ? Row->GearLevelGate : 0;
}

bool UCataclysmDropRoll::ResidueBandFor(const UDataTable* GearRarityTable,
										ECataclysmRarity Rarity,
										float& OutLowest, float& OutHighest)
{
	const FCataclysmGearRarityRow* Row = RarityRow(GearRarityTable, Rarity);
	if (!Row)
	{
		OutLowest = 0.0f;
		OutHighest = 0.0f;
		return false;
	}
	OutLowest = Row->ResidueOnDropLowest;
	OutHighest = Row->ResidueOnDropHighest;
	return true;
}

float UCataclysmDropRoll::RollResidue(const UDataTable* GearRarityTable,
									  ECataclysmRarity Rarity,
									  FRandomStream& Stream)
{
	float Lowest = 0.0f;
	float Highest = 0.0f;
	if (!ResidueBandFor(GearRarityTable, Rarity, Lowest, Highest))
	{
		return 0.0f;
	}

	// RandRange is inclusive at both ends, which is what randint is.
	return static_cast<float>(Stream.RandRange(FMath::TruncToInt(Lowest),
											   FMath::TruncToInt(Highest)));
}

float UCataclysmDropRoll::OrdinaryFallAt(int32 DifficultyTier)
{
	const int32 Tier = FMath::Clamp(DifficultyTier, 1, DifficultyTiers);
	const float Span = static_cast<float>(DifficultyTiers - 1);

	return OrdinaryFallAtTierOne
		* FMath::Pow(OrdinaryFallAtDeepest / OrdinaryFallAtTierOne,
					 static_cast<float>(Tier - 1) / Span);
}

float UCataclysmDropRoll::EffectiveMagicFind(float MagicFind)
{
	const float Carried = FMath::Max(0.0f, MagicFind);
	if (Carried <= 0.0f)
	{
		return 0.0f;
	}

	return Carried * MagicFindCeiling / (Carried + MagicFindCeiling);
}

float UCataclysmDropRoll::MagicFindMultiplier(ECataclysmRarity Rarity,
											  float MagicFind)
{
	const float Effective = EffectiveMagicFind(MagicFind);
	if (Effective <= 0.0f)
	{
		return 1.0f;
	}

	const float Rungs = static_cast<float>(RarityCount - 1);
	const float Share =
		static_cast<float>(LadderIndex(Rarity)) / Rungs * MagicFindReach;
	return FMath::Pow(1.0f + Effective / 100.0f, Share);
}

float UCataclysmDropRoll::DropWeightAt(const UDataTable* GearRarityTable,
									   ECataclysmRarity Rarity,
									   int32 DifficultyTier,
									   float MagicFind)
{
	const FCataclysmGearRarityRow* Row = RarityRow(GearRarityTable, Rarity);
	if (!Row)
	{
		return 0.0f;
	}

	const int32 Rung = LadderIndex(Rarity);
	const float Change = OrdinaryFallAt(DifficultyTier) / OrdinaryFallAtTierOne;
	// MAGIC FIND MULTIPLIES AND THE ABOVE-THE-TIER PENALTY DIVIDES. Neither
	// touches OrdinaryWeightTotal below, which is the shaped weight only, so
	// the enchanted rungs cannot receive either of them twice.
	const float Lucky = MagicFindMultiplier(Rarity, MagicFind)
		/ PenaltyAboveTheTier(Rarity, DifficultyTier);

	if (Rung < OrdinaryRarities)
	{
		// MASTERFUL IS THE ANCHOR AND DOES NOT MOVE. It sits at rung
		// OrdinaryRarities - 1, so its exponent is zero and everything below it
		// is multiplied by the change once per rung of distance.
		const float Below = static_cast<float>(OrdinaryRarities - 1 - Rung);
		return Row->DropWeight * Lucky * FMath::Pow(Change, Below);
	}

	// THE ENCHANTED FOUR FOLLOW THE ORDINARY SEGMENT'S TOTAL, which is what
	// keeps their share of the ladder fixed at every difficulty tier. At tier 1
	// the two totals are equal and this is a multiplication by one, so the
	// table's own figures come straight through.
	//
	// THAT TOTAL IS TAKEN WITHOUT MAGIC FIND ON PURPOSE. It exists to undo the
	// per-tier flattening, which magic find has nothing to do with; folding
	// magic find in here as well would apply it to these rungs twice.
	const float AtTierOne = OrdinaryWeightTotal(GearRarityTable, 1);
	if (AtTierOne <= 0.0f)
	{
		return 0.0f;
	}

	return Row->DropWeight * Lucky
		* OrdinaryWeightTotal(GearRarityTable, DifficultyTier) / AtTierOne;
}

float UCataclysmDropRoll::RarityStepChance(const UDataTable* GearRarityTable,
										   ECataclysmRarity Rarity,
										   int32 DifficultyTier,
										   float MagicFind)
{
	const FCataclysmGearRarityRow* Row = RarityRow(GearRarityTable, Rarity);
	if (!Row)
	{
		return 0.0f;
	}

	const float AtOrBelow =
		WeightAtOrBelow(GearRarityTable, Rarity, DifficultyTier, MagicFind);
	if (AtOrBelow <= 0.0f)
	{
		// Every rung up to here weighs nothing, so there is no share to take.
		// Reported rather than silently zero, because a table that loaded and
		// weighs nothing is a data fault and every drop would be Everyday.
		UE_LOG(LogCataclysm, Warning,
			TEXT("Every gear rarity up to %s has a drop weight of zero, so the "
				 "cascade has nothing to choose between and every drop will be "
				 "the floor. Check game/Data/GearRarity.csv."),
			*RowNameFor(Rarity).ToString());
		return 0.0f;
	}

	// MAGIC FIND IS INSIDE THE WEIGHTS AND IS NOT APPLIED AGAIN HERE. Issue
	// #890, and the absence of a multiplier on this line is the whole of the
	// fix rather than an omission. Multiplying this chance is what let a rung
	// reach 1 and wipe out every rarity below it; a weight cannot, because a
	// rung's share of the weight at or below it is always under one.
	return FMath::Min(1.0f,
		DropWeightAt(GearRarityTable, Rarity, DifficultyTier, MagicFind)
			/ AtOrBelow);
}

// ---------------------------------------------------------------------------
// What a kill drops
// ---------------------------------------------------------------------------

const TCHAR* UCataclysmDropRoll::EnemyDropTableAssetPath =
	TEXT("/Game/Data/DT_EnemyDrops.DT_EnemyDrops");
const TCHAR* UCataclysmDropRoll::MaterialTierTableAssetPath =
	TEXT("/Game/Data/DT_MaterialTiers.DT_MaterialTiers");
const TCHAR* UCataclysmDropRoll::CraftingMaterialTableAssetPath =
	TEXT("/Game/Data/DT_CraftingMaterials.DT_CraftingMaterials");

const UDataTable* UCataclysmDropRoll::LoadEnemyDropTable()
{
	return LoadTableAt(EnemyDropTableAssetPath, TEXT("EnemyDrops.csv"),
					   TEXT("Enemy Drops"));
}

const UDataTable* UCataclysmDropRoll::LoadMaterialTierTable()
{
	return LoadTableAt(MaterialTierTableAssetPath, TEXT("MaterialTiers.csv"),
					   TEXT("Material Tiers"));
}

const FCataclysmEnemyDropRow* UCataclysmDropRoll::EnemyDropRow(
	const UDataTable* EnemyDropTable, FName EnemyRarity)
{
	if (!EnemyDropTable)
	{
		return nullptr;
	}
	return EnemyDropTable->FindRow<FCataclysmEnemyDropRow>(
		EnemyRarity, TEXT("UCataclysmDropRoll::EnemyDropRow"),
		/*bWarnIfMissing=*/false);
}

namespace
{
	/** Loot quantity applied to a rate. Shared by the two Expected* functions
	 *  so neither can forget the baseline of 100. */
	float ScaledByLootQuantity(float Rate, float LootQuantity)
	{
		return Rate * FMath::Max(0.0f, LootQuantity)
			/ UCataclysmDropRoll::BaselineLootQuantity;
	}
}

float UCataclysmDropRoll::ExpectedGearDrops(const UDataTable* EnemyDropTable,
											FName EnemyRarity,
											float LootQuantity)
{
	const FCataclysmEnemyDropRow* Row = EnemyDropRow(EnemyDropTable, EnemyRarity);
	return Row ? ScaledByLootQuantity(Row->GearDrops, LootQuantity) : 0.0f;
}

float UCataclysmDropRoll::ExpectedMaterialDrops(const UDataTable* EnemyDropTable,
												FName EnemyRarity,
												float LootQuantity)
{
	const FCataclysmEnemyDropRow* Row = EnemyDropRow(EnemyDropTable, EnemyRarity);
	return Row ? ScaledByLootQuantity(Row->MaterialDrops, LootQuantity) : 0.0f;
}

float UCataclysmDropRoll::ExpectedGemDrops(const UDataTable* EnemyDropTable, FName EnemyRarity, float LootQuantity,
											int32 DifficultyTier)
{
	const FCataclysmEnemyDropRow* Row = EnemyDropRow(EnemyDropTable, EnemyRarity);
	return Row ? ScaledByLootQuantity(Row->GemDrops * GemDropShareAt(DifficultyTier), LootQuantity) : 0.0f;
}

float UCataclysmDropRoll::GemDropShareAt(int32 DifficultyTier)
{
	const int32 Tier = FMath::Clamp(DifficultyTier, 1, DifficultyTiers);
	float Share = 1.0f;
	for (int32 Below = Tier; Below < DifficultyTiers; ++Below)
	{
		Share *= GemDropShareATierDown;
	}
	return Share;
}

float UCataclysmDropRoll::MagicFindFrom(const UDataTable* EnemyDropTable,
										FName EnemyRarity)
{
	const FCataclysmEnemyDropRow* Row = EnemyDropRow(EnemyDropTable, EnemyRarity);
	return Row ? Row->MagicFind : 0.0f;
}

// ---------------------------------------------------------------------------
// Gold. Issue #2742.
// ---------------------------------------------------------------------------

const TCHAR* UCataclysmDropRoll::GoldTableAssetPath = TEXT("/Game/Data/DT_Gold.DT_Gold");

const UDataTable* UCataclysmDropRoll::LoadGoldTable()
{
	return LoadTableAt(GoldTableAssetPath, TEXT("Gold.csv"), TEXT("Gold"));
}

float UCataclysmDropRoll::ExpectedGoldDrops(const UDataTable* EnemyDropTable, FName EnemyRarity)
{
	// NOT SCALED BY LOOT QUANTITY: ruled 2026-11-18 (G2). See the header.
	const FCataclysmEnemyDropRow* Row = EnemyDropRow(EnemyDropTable, EnemyRarity);
	return Row ? FMath::Max(0.0f, Row->GoldDrops) : 0.0f;
}

double UCataclysmDropRoll::GoldScaleFor(int32 DifficultyTier)
{
	const UDataTable* GoldTable = LoadGoldTable();
	const FCataclysmGoldRow* AtTier = GoldRow(GoldTable, DifficultyTier);
	const FCataclysmGoldRow* AtTierOne = GoldRow(GoldTable, 1);
	if (AtTier == nullptr || AtTierOne == nullptr || AtTierOne->GoldPerPile <= 0.0f || AtTier->GoldPerPile <= 0.0f)
	{
		return 1.0;
	}
	return static_cast<double>(AtTier->GoldPerPile) / static_cast<double>(AtTierOne->GoldPerPile);
}

const FCataclysmGoldRow* UCataclysmDropRoll::GoldRow(const UDataTable* GoldTable, int32 DifficultyTier)
{
	if (!GoldTable)
	{
		return nullptr;
	}

	// HELD INSIDE THE EIGHT TIERS, as `UCataclysmEnemyScore::ScoreFor` holds its own: the tier reaches here from a
	// console variable that can say anything, and the nearest tier's pile is a better answer than none.
	const int32 Tier = FMath::Clamp(DifficultyTier, UCataclysmEnemyScore::LowestDifficultyTier,
									UCataclysmEnemyScore::HighestDifficultyTier);
	const FCataclysmGoldRow* Found = nullptr;
	GoldTable->ForeachRow<FCataclysmGoldRow>(
		TEXT("UCataclysmDropRoll::GoldRow"),
		[&](const FName& /*Key*/, const FCataclysmGoldRow& Row)
		{
			if (Found == nullptr && Row.DifficultyTier == Tier)
			{
				Found = &Row;
			}
		});
	return Found;
}

float UCataclysmDropRoll::GoldPileMean(const UDataTable* GoldTable, int32 DifficultyTier, int32 Floor)
{
	const FCataclysmGoldRow* Row = GoldRow(GoldTable, DifficultyTier);
	if (Row == nullptr)
	{
		return 0.0f;
	}

	// LINEAR IN THE FLOOR, so floor 26 holds twice floor 1 at +4% a floor: a deeper dungeon pays more, as depth and
	// reward are one axis in this design. Floor 0 or below is "no dungeon", which is floor 1.
	const int32 Deeper = FMath::Max(1, Floor) - 1;
	return FMath::Max(0.0f, Row->GoldPerPile) * (1.0f + FMath::Max(0.0f, Row->MorePerFloor) * static_cast<float>(Deeper));
}

int32 UCataclysmDropRoll::RollGoldPile(const UDataTable* GoldTable, int32 DifficultyTier, int32 Floor,
									   FRandomStream& Stream)
{
	const float Mean = GoldPileMean(GoldTable, DifficultyTier, Floor);
	if (Mean <= 0.0f)
	{
		return 0;
	}

	const float Spread = Stream.FRandRange(GoldPileSpreadLowest, GoldPileSpreadHighest);
	return FMath::Max(1, FMath::RoundToInt(Mean * Spread));
}

int32 UCataclysmDropRoll::RollDropCount(float Expected, FRandomStream& Stream)
{
	if (Expected <= 0.0f)
	{
		return 0;
	}

	// KNUTH'S POISSON METHOD. See the header for why the count is drawn from a
	// distribution rather than being the whole part plus a fractional chance.
	const double Limit = FMath::Exp(-static_cast<double>(Expected));

	int32 Count = 0;
	double Product = 1.0;
	while (true)
	{
		++Count;
		Product *= static_cast<double>(Stream.FRand());
		if (Product <= Limit)
		{
			return Count - 1;
		}
	}
}

void UCataclysmDropRoll::MaterialTierDistribution(
	const UDataTable* MaterialTierTable, float MagicFind,
	TArray<float>& OutShares)
{
	// MAGIC FIND IS INSIDE THE WEIGHTS AND NOT APPLIED TO THE STEPS. Issue #891.
	const TArray<float> Weights =
		MaterialTierWeights(MaterialTierTable, MagicFind);
	OutShares.Init(0.0f, Weights.Num());
	if (Weights.Num() == 0)
	{
		return;
	}

	float Left = 1.0f;
	for (int32 Rung = Weights.Num(); Rung >= 2; --Rung)
	{
		const float Chance = CascadeStepChance(Weights, Rung);
		OutShares[Rung - 1] = Left * Chance;
		Left *= 1.0f - Chance;
	}

	// WHATEVER FELL THROUGH EVERY RUNG IS THE COMMONEST TIER, which is what
	// makes this a cascade rather than a table of weights that has to sum to
	// one by hand.
	OutShares[0] = Left;
}

const UDataTable* UCataclysmDropRoll::LoadCraftingMaterialTable()
{
	return LoadTableAt(CraftingMaterialTableAssetPath,
					   TEXT("CraftingMaterials.csv"), TEXT("Crafting"));
}

int32 UCataclysmDropRoll::MaxUpgradeStoneOnADrop(int32 DifficultyTier)
{
	const int32 Tier = FMath::Clamp(DifficultyTier, 1, DifficultyTiers);
	return FMath::Min(UCataclysmItemValues::MaxGearLevel,
					  Tier + UpgradeLevelsAboveDifficulty);
}

FName UCataclysmDropRoll::RollMaterial(const UDataTable* CraftingMaterialTable,
									   int32 MaterialTier, int32 DifficultyTier,
									   FRandomStream& Stream)
{
	if (!CraftingMaterialTable || MaterialTier <= 0)
	{
		return NAME_None;
	}

	const int32 BestStone = MaxUpgradeStoneOnADrop(DifficultyTier);

	// GATHERED RATHER THAN COUNTED THEN INDEXED, because a DataTable is a map
	// and walking it twice is not guaranteed to walk it in the same order.
	TArray<FName> InTier;
	int32 StonesTooGood = 0;
	CraftingMaterialTable->ForeachRow<FCataclysmCraftingMaterialRow>(
		TEXT("UCataclysmDropRoll::RollMaterial"),
		[&](const FName& Key, const FCataclysmCraftingMaterialRow& Row)
		{
			if (Row.Tier != MaterialTier)
			{
				return;
			}

			// AN UPGRADE STONE IS CAPPED BY THE DIFFICULTY TIER, issue #863, and
			// UpgradeLevel is 0 for everything that is not one, so this leaves
			// every other material alone.
			if (Row.UpgradeLevel > BestStone)
			{
				++StonesTooGood;
				return;
			}

			InTier.Add(Key);
		});

	if (InTier.Num() == 0)
	{
		// TWO DIFFERENT FAULTS, SAID DIFFERENTLY. An empty band is a data fault;
		// a band emptied by the cap would be a design fault, and no band can be,
		// because each keeps at least three materials that are not stones.
		if (StonesTooGood > 0)
		{
			UE_LOG(LogCataclysm, Warning,
				TEXT("Material tier %d holds nothing but upgrade stones above "
					 "+%d, which is the most difficulty tier %d may drop, so "
					 "the roll produced nothing. A tier needs a material that "
					 "is not an upgrade stone. Check "
					 "game/Data/CraftingMaterials.csv."),
				MaterialTier, BestStone, DifficultyTier);
			return NAME_None;
		}

		UE_LOG(LogCataclysm, Warning,
			TEXT("No crafting material is in tier %d, so a material that "
				 "rolled that tier cannot become anything. Check "
				 "game/Data/CraftingMaterials.csv."), MaterialTier);
		return NAME_None;
	}

	// SORTED SO THE ROLL IS REPRODUCIBLE FROM ITS SEED. Without this the same
	// seed could give a different material between runs, because the order the
	// table hands its rows over is not part of the data.
	InTier.Sort(FNameLexicalLess());

	return InTier[Stream.RandRange(0, InTier.Num() - 1)];
}

FString UCataclysmDropRoll::MaterialNameOf(
	const UDataTable* CraftingMaterialTable, FName Material)
{
	if (!CraftingMaterialTable || Material.IsNone())
	{
		return FString();
	}

	const FCataclysmCraftingMaterialRow* Row =
		CraftingMaterialTable->FindRow<FCataclysmCraftingMaterialRow>(
			Material, TEXT("MaterialNameOf"), /*bWarnIfMissing=*/false);
	return Row ? Row->MaterialName : FString();
}

int32 UCataclysmDropRoll::MaterialTierOf(
	const UDataTable* CraftingMaterialTable, FName Material)
{
	if (!CraftingMaterialTable || Material.IsNone())
	{
		return 0;
	}

	const FCataclysmCraftingMaterialRow* Row =
		CraftingMaterialTable->FindRow<FCataclysmCraftingMaterialRow>(
			Material, TEXT("MaterialTierOf"), /*bWarnIfMissing=*/false);
	return Row ? Row->Tier : 0;
}

FLinearColor UCataclysmDropRoll::MaterialColourFor(
	const UDataTable* MaterialTierTable, int32 Tier)
{
	if (!MaterialTierTable)
	{
		return FLinearColor::White;
	}

	FLinearColor Found = FLinearColor::White;
	MaterialTierTable->ForeachRow<FCataclysmMaterialTierRow>(
		TEXT("UCataclysmDropRoll::MaterialColourFor"),
		[&](const FName& Key, const FCataclysmMaterialTierRow& Row)
		{
			if (Row.Tier == Tier)
			{
				Found = Row.Colour;
			}
		});
	return Found;
}

int32 UCataclysmDropRoll::RollMaterialTier(const UDataTable* MaterialTierTable,
										   float MagicFind,
										   FRandomStream& Stream)
{
	const TArray<float> Weights =
		MaterialTierWeights(MaterialTierTable, MagicFind);
	if (Weights.Num() == 0)
	{
		UE_LOG(LogCataclysm, Warning,
			TEXT("No crafting material tier has a drop weight, so no material "
				 "can roll a tier. Check game/Data/MaterialTiers.csv."));
		return 0;
	}

	for (int32 Rung = Weights.Num(); Rung >= 2; --Rung)
	{
		if (Stream.FRand() < CascadeStepChance(Weights, Rung))
		{
			return Rung;
		}
	}
	return 1;
}

float UCataclysmDropRoll::MaterialMagicFindMultiplier(int32 Tier,
													  int32 TierCount,
													  float MagicFind)
{
	const float Effective = EffectiveMagicFind(MagicFind);
	if (Effective <= 0.0f || TierCount < 2)
	{
		return 1.0f;
	}

	const int32 Rung = FMath::Clamp(Tier, 1, TierCount) - 1;
	const float Share = static_cast<float>(Rung)
		/ static_cast<float>(TierCount - 1) * MaterialMagicFindReach;
	return FMath::Pow(1.0f + Effective / 100.0f, Share);
}


void UCataclysmDropRoll::RarityDistribution(const UDataTable* GearRarityTable,
											int32 DifficultyTier, float MagicFind,
											TArray<float>& OutShares)
{
	OutShares.Init(0.0f, RarityCount);

	// THE WHOLE LADDER, every rung above 0 at every tier. The hard cap of issue
	// #2853 gave the rungs above it a step chance of 0; the owner reversed it on
	// 2026-12-16.
	float Left = 1.0f;
	for (int32 Rung = RarityCount - 1; Rung >= 1; --Rung)
	{
		const float Chance = RarityStepChance(GearRarityTable, RarityAt(Rung),
											  DifficultyTier, MagicFind);
		OutShares[Rung] = Left * Chance;
		Left *= 1.0f - Chance;
	}

	// WHATEVER FELL THROUGH EVERY RUNG IS THE FLOOR, which is what makes this a
	// cascade rather than a table of weights that has to sum to one by hand.
	OutShares[0] = Left;
}

ECataclysmRarity UCataclysmDropRoll::RollRarity(const UDataTable* GearRarityTable,
												int32 DifficultyTier,
												float MagicFind,
												FRandomStream& Stream)
{
	// THE WHOLE LADDER, ONE DRAW A RUNG. Under the hard cap of issue #2853 a rung
	// above it had a step chance of 0 and its draw always failed; since the cap
	// was reversed on 2026-12-16 every rung can succeed. No draw was added or
	// removed by either change.
	for (int32 Rung = RarityCount - 1; Rung >= 1; --Rung)
	{
		if (Stream.FRand() < RarityStepChance(GearRarityTable, RarityAt(Rung),
											  DifficultyTier, MagicFind))
		{
			return RarityAt(Rung);
		}
	}
	return ECataclysmRarity::Everyday;
}

ECataclysmRarity UCataclysmDropRoll::RollRarityAtLeast(const UDataTable* GearRarityTable,
													   int32 DifficultyTier,
													   float MagicFind,
													   ECataclysmRarity Lowest,
													   FRandomStream& Stream,
													   ECataclysmRarity Highest)
{
	const int32 From = LadderIndex(Lowest);
	const bool bNoLimit = Highest == ECataclysmRarity::Cataclysmic;
	if (From <= 0 && bNoLimit)
	{
		return RollRarity(GearRarityTable, DifficultyTier, MagicFind, Stream);
	}

	// THE ORDINARY ROLL'S SHARES, FROM `Lowest` UP, renormalized: the roll conditioned on reaching `Lowest`. Issue #2741
	// slice 5b (D6).
	TArray<float> Shares;
	RarityDistribution(GearRarityTable, DifficultyTier, MagicFind, Shares);
	// AND UP TO `Highest`, issue #3047: the rungs above it are cut off as the rungs below `Lowest` are.
	const int32 Through = FMath::Min(Shares.Num() - 1, FMath::Max(FMath::Max(0, From), LadderIndex(Highest)));
	float Reachable = 0.0f;
	for (int32 Rung = FMath::Max(0, From); Rung <= Through; ++Rung)
	{
		Reachable += Shares[Rung];
	}
	// EVERY RUNG HAS A SHARE ABOVE 0, so `Reachable` does too. Under the hard cap of issue #2853 a `Lowest` above the
	// tier's cap had none, and the High Roller's Legendary at tiers 1 and 2 was given exactly, the owner's exception of
	// 2026-11-24 "Exception: exactly Legendary (Recommended)". That exception lapsed with the cap on 2026-12-16 (the
	// coordinating session's ruling): the node rolls Legendary or rarer at every tier.

	// ONE DRAW, rarest last: the rung whose running share first passes it.
	const float Draw = Stream.FRand() * Reachable;
	float Running = 0.0f;
	for (int32 Rung = FMath::Max(0, From); Rung <= Through; ++Rung)
	{
		Running += Shares[Rung];
		if (Draw < Running)
		{
			return RarityAt(Rung);
		}
	}
	return RarityAt(Through);
}

// ---------------------------------------------------------------------------
// How many sockets it has
// ---------------------------------------------------------------------------

int32 UCataclysmDropRoll::MaxSocketsFor(const UDataTable* SocketTable,
										const FCataclysmItemBaseRow& Base)
{
	if (!SocketTable)
	{
		return -1;
	}

	// A WEAPON IS MATCHED ON ITS HAND COUNT TOO, because that is what decides
	// its maximum: three for a one-hander and six for a two-hander, so two
	// one-handed weapons match one two-hander. Everything else is one row with
	// a hand count of 0, which is also how the item base table writes it.
	const bool bIsWeapon = Base.Slot.Equals(WeaponSlot, ESearchCase::IgnoreCase);

	int32 Found = -1;
	SocketTable->ForeachRow<FCataclysmItemSocketRow>(
		TEXT("UCataclysmDropRoll::MaxSocketsFor"),
		[&](const FName&, const FCataclysmItemSocketRow& Row)
		{
			if (Found >= 0
				|| !Row.Slot.Equals(Base.Slot, ESearchCase::IgnoreCase))
			{
				return;
			}
			if (bIsWeapon && Row.Hands != Base.Hands)
			{
				return;
			}
			Found = Row.MaxSockets;
		});

	if (Found < 0)
	{
		UE_LOG(LogCataclysm, Warning,
			TEXT("The %s base %s is in slot '%s' with %d hand(s), and "
				 "game/Data/ItemSockets.csv states no socket maximum for it, so "
				 "it will drop with none."),
			*Base.Slot, *Base.BaseName, *Base.Slot, Base.Hands);
	}
	return Found;
}

int32 UCataclysmDropRoll::RollSockets(const UDataTable* SocketTable,
									  const FCataclysmItemBaseRow& Base,
									  FRandomStream& Stream)
{
	const int32 Maximum = MaxSocketsFor(SocketTable, Base);
	if (Maximum <= 0)
	{
		// A base with no stated maximum drops plain rather than crashing. The
		// warning is in MaxSocketsFor, and the generator refuses a maximum
		// below one, so reaching here means the table itself is missing.
		return 0;
	}
	return Stream.RandRange(0, Maximum);
}

// ---------------------------------------------------------------------------
// What tier its affixes roll at
// ---------------------------------------------------------------------------

int32 UCataclysmDropRoll::MaxAffixTierOnADrop(int32 DifficultyTier)
{
	const int32 Tier = FMath::Clamp(DifficultyTier, 1, DifficultyTiers);
	return FMath::Min(UCataclysmItemValues::MaxAffixTier,
					  Tier + AffixTiersAboveDifficulty);
}

int32 UCataclysmDropRoll::RollChaoticAffixTier(int32 DifficultyTier, FRandomStream& Stream)
{
	return Stream.RandRange(1, MaxAffixTierOnADrop(DifficultyTier));
}

int32 UCataclysmDropRoll::RollAffixTier(const UDataTable* AffixTierTable,
										int32 DifficultyTier,
										FRandomStream& Stream)
{
	const int32 Cap = MaxAffixTierOnADrop(DifficultyTier);
	if (!AffixTierTable)
	{
		return 1;
	}

	// THE WEIGHT OF EVERY TIER AT OR BELOW THE CAP, read into a small array
	// first so the draw is a single pass over a running total rather than a
	// second walk of the table.
	TArray<float> Weights;
	Weights.Init(0.0f, Cap);
	float Total = 0.0f;
	AffixTierTable->ForeachRow<FCataclysmAffixTierRow>(
		TEXT("UCataclysmDropRoll::RollAffixTier"),
		[&](const FName&, const FCataclysmAffixTierRow& Row)
		{
			if (Row.Tier < 1 || Row.Tier > Cap)
			{
				return;
			}
			Weights[Row.Tier - 1] = Row.DropWeight;
			Total += Row.DropWeight;
		});

	if (Total <= 0.0f)
	{
		UE_LOG(LogCataclysm, Warning,
			TEXT("No affix tier at or below T%d has a drop weight, so every "
				 "affix will roll at T1. Check game/Data/AffixTiers.csv."), Cap);
		return 1;
	}

	float Drawn = Stream.FRand() * Total;
	for (int32 Index = 0; Index < Cap; ++Index)
	{
		Drawn -= Weights[Index];
		if (Drawn < 0.0f)
		{
			return Index + 1;
		}
	}

	// Only reachable when floating point rounding leaves a sliver at the top.
	return Cap;
}

// ---------------------------------------------------------------------------
// Rolling a whole item
// ---------------------------------------------------------------------------

namespace
{
	/** The group one stat affix occupies: "<stat>.<flat or increased>". */
	FString StatGroup(const FString& Stat, const FString& ValueKind)
	{
		return FString::Printf(TEXT("%s.%s"), *Stat, *ValueKind);
	}

	/** Whether this affix row is a resistance family. */
	bool IsResistanceFamily(const FCataclysmAffixRow& Row)
	{
		return Row.AffixKind.Equals(TEXT("Resistance"), ESearchCase::IgnoreCase);
	}
}

void UCataclysmDropRoll::GroupsOf(const UDataTable* AffixTable,
								  const FCataclysmAffixRow& Affix,
								  const TArray<FName>& DamageTypes,
								  TSet<FString>& OutGroups)
{
	OutGroups.Reset();

	if (IsResistanceFamily(Affix))
	{
		// AN EMPTY LIST MEANS ALL EIGHT, which is the convention
		// FCataclysmRolledAffix already uses: a family covering every damage
		// type has no choice to make, so nothing is stored.
		const TArray<FName>& Covered = DamageTypes.Num() > 0
			? DamageTypes : UCataclysmItemModifiers::DamageTypeNames();
		for (const FName& Type : Covered)
		{
			OutGroups.Add(StatGroup(
				UCataclysmItemModifiers::ResistanceStatFor(Type).ToString(),
				TEXT("flat")));
		}
		return;
	}

	if (Affix.AffixKind.Equals(TEXT("Ailment"), ESearchCase::IgnoreCase))
	{
		// AN AILMENT AFFIX GRANTS NO STAT, so it cannot use a stat group. What
		// it grants is a chance at one named effect, and two rolls of the same
		// chance on one piece is the duplicate the rule exists to stop.
		OutGroups.Add(FString::Printf(TEXT("ailment.%s"), *Affix.Ailment));
		return;
	}

	if (Affix.AffixKind.Equals(TEXT("Hybrid"), ESearchCase::IgnoreCase))
	{
		for (const FString& PartName : { Affix.HybridPart1, Affix.HybridPart2 })
		{
			const FCataclysmAffixRow* Part = UCataclysmItemModifiers::AffixNamed(AffixTable, PartName);
			if (Part)
			{
				OutGroups.Add(StatGroup(Part->Stat, Part->ValueKind));
			}
			else if (!PartName.IsEmpty())
			{
				UE_LOG(LogCataclysm, Warning,
					TEXT("The hybrid affix '%s' names a part '%s' that is not "
						 "in the Affixes table, so the group rule cannot see "
						 "it and two affixes granting that stat could land on "
						 "one item."), *Affix.AffixName, *PartName);
			}
		}
		return;
	}

	OutGroups.Add(StatGroup(Affix.Stat, Affix.ValueKind));
}

bool UCataclysmDropRoll::RollsOnADropAt(const FCataclysmAffixRow& Row, int32 DifficultyTier)
{
	// THE ALL-RESISTANCES FAMILY IS THE RESISTANCE FAMILY COVERING EVERY DAMAGE TYPE, the convention `CandidatesFor`
	// reads to give it all eight without drawing any.
	const bool bAllResistances = IsResistanceFamily(Row)
		&& Row.Breadth >= UCataclysmItemModifiers::DamageTypeNames().Num();
	return !bAllResistances || DifficultyTier >= AllResistancesLowestDropTier;
}

void UCataclysmDropRoll::CandidatesFor(
	const UDataTable* AffixTable, const FString& Slot, const FString& Position,
	FRandomStream& Stream, TArray<FCataclysmAffixCandidate>& OutCandidates)
{
	OutCandidates.Reset();
	if (!AffixTable)
	{
		return;
	}

	const TArray<FName>& AllTypes = UCataclysmItemModifiers::DamageTypeNames();

	AffixTable->ForeachRow<FCataclysmAffixRow>(TEXT("CandidatesFor"),
		[&](const FName& Key, const FCataclysmAffixRow& Row)
		{
			if (!Row.Position.Equals(Position, ESearchCase::IgnoreCase))
			{
				return;
			}

			// THE SLOT LIST IS COMMA SEPARATED and every entry is checked at
			// generation time against the slots the item bases occupy, so a
			// misspelling here would already have failed the build.
			TArray<FString> Allowed;
			Row.AllowedSlots.ParseIntoArray(Allowed, TEXT(","), true);
			bool bAllowed = false;
			for (FString Each : Allowed)
			{
				if (Each.TrimStartAndEnd().Equals(Slot, ESearchCase::IgnoreCase))
				{
					bAllowed = true;
					break;
				}
			}
			if (!bAllowed)
			{
				return;
			}

			FCataclysmAffixCandidate Candidate;
			Candidate.Affix = Key;

			// A RESISTANCE FAMILY DRAWS ITS DAMAGE TYPES NOW, before the affix
			// draw, because the draw has to know which groups it would occupy.
			// A family covering all eight stores none, by the convention above.
			if (IsResistanceFamily(Row) && Row.Breadth > 0
				&& Row.Breadth < AllTypes.Num())
			{
				TArray<FName> Pool = AllTypes;
				for (int32 Taken = 0; Taken < Row.Breadth; ++Taken)
				{
					const int32 Index = Stream.RandRange(Taken, Pool.Num() - 1);
					Pool.Swap(Taken, Index);
					Candidate.DamageTypes.Add(Pool[Taken]);
				}
			}

			OutCandidates.Add(MoveTemp(Candidate));
		});
}

bool UCataclysmDropRoll::DrawWithoutRepeatingAGroup(
	const UDataTable* AffixTable,
	const TArray<FCataclysmAffixCandidate>& Candidates, int32 Count,
	FRandomStream& Stream, TArray<FCataclysmAffixCandidate>& OutDrawn)
{
	OutDrawn.Reset();
	if (Count <= 0)
	{
		return Count == 0;
	}
	if (!AffixTable)
	{
		return false;
	}

	// SHUFFLED AND THEN TAKEN IN ORDER, which is draw-without-replacement with
	// a whole group treated as drawn once any of its members is.
	TArray<FCataclysmAffixCandidate> Order = Candidates;
	for (int32 Index = Order.Num() - 1; Index > 0; --Index)
	{
		Order.Swap(Index, Stream.RandRange(0, Index));
	}

	TSet<FString> Taken;
	TSet<FString> Groups;
	for (const FCataclysmAffixCandidate& Candidate : Order)
	{
		if (OutDrawn.Num() == Count)
		{
			break;
		}

		const FCataclysmAffixRow* Row = AffixTable->FindRow<FCataclysmAffixRow>(
			Candidate.Affix, TEXT("DrawWithoutRepeatingAGroup"),
			/*bWarnIfMissing=*/false);
		if (!Row)
		{
			continue;
		}

		GroupsOf(AffixTable, *Row, Candidate.DamageTypes, Groups);
		if (Groups.Intersect(Taken).Num() > 0)
		{
			continue;
		}
		Taken.Append(Groups);
		OutDrawn.Add(Candidate);
	}

	if (OutDrawn.Num() < Count)
	{
		UE_LOG(LogCataclysm, Warning,
			TEXT("Asked for %d affixes and the %d candidates supply only %d "
				 "distinct stat groups. That is a fault in the affix pool "
				 "rather than an unlucky roll."),
			Count, Order.Num(), OutDrawn.Num());
		return false;
	}
	return true;
}

void UCataclysmDropRoll::SplitForADrop(int32 Slots, FRandomStream& Stream,
									   int32& OutPrefixes, int32& OutSuffixes)
{
	UCataclysmItemValues::PrefixSuffixSplit(Slots, OutPrefixes, OutSuffixes);
	if (OutPrefixes != OutSuffixes && Stream.FRand() < 0.5f)
	{
		Swap(OutPrefixes, OutSuffixes);
	}
}

FString UCataclysmDropRoll::RollSlot(const UDataTable* BaseTable,
									 FRandomStream& Stream)
{
	if (!BaseTable)
	{
		return FString();
	}

	// READ OFF THE ITEM BASES rather than held as a list here, so adding a slot
	// to the design needs no change in this file.
	TArray<FString> Slots;
	BaseTable->ForeachRow<FCataclysmItemBaseRow>(TEXT("RollSlot"),
		[&](const FName&, const FCataclysmItemBaseRow& Row)
		{
			if (!Row.Slot.IsEmpty())
			{
				Slots.AddUnique(Row.Slot);
			}
		});
	if (Slots.Num() == 0)
	{
		return FString();
	}

	// SORTED SO THE DRAW IS REPRODUCIBLE. A DataTable is a map and its row
	// order is not guaranteed, so an unsorted list would make one seed give
	// different slots on different runs.
	Slots.Sort();
	return Slots[Stream.RandRange(0, Slots.Num() - 1)];
}

FName UCataclysmDropRoll::RollBase(const UDataTable* BaseTable,
								   const FString& Slot, FRandomStream& Stream,
								   const FString& WeaponType)
{
	if (!BaseTable || Slot.IsEmpty())
	{
		return NAME_None;
	}

	// EVERY BASE OF A SLOT, OR OF A WEAPON TYPE, IS EQUALLY LIKELY, decided by the project owner on 2026-08-18. They are
	// alternatives rather than a ladder -- one grants armour, another evasion, another energy shield -- so none of them
	// is the good one to hold out for, and every one drops from tier 1.
	struct FOfTheSlot
	{
		FName Key;
		FString WeaponType;
	};
	TArray<FOfTheSlot> InTheSlot;
	TArray<FString> Types;
	BaseTable->ForeachRow<FCataclysmItemBaseRow>(TEXT("RollBase"),
		[&](const FName& Key, const FCataclysmItemBaseRow& Row)
		{
			// AND OF THE WEAPON TYPE ASKED FOR, when one is (the hoard's upgrade for a weapon slot, issue #3037 S6). No
			// draw is spent on that filter.
			if (Row.Slot.Equals(Slot, ESearchCase::IgnoreCase)
				&& (WeaponType.IsEmpty() || Row.WeaponType.Equals(WeaponType, ESearchCase::IgnoreCase)))
			{
				InTheSlot.Add(FOfTheSlot{Key, Row.WeaponType});
				if (!Row.WeaponType.IsEmpty())
				{
					Types.AddUnique(Row.WeaponType);
				}
			}
		});
	if (InTheSlot.Num() == 0)
	{
		return NAME_None;
	}

	// THE WEAPON TYPE FIRST, WHERE THERE IS ONE TO CHOOSE: an even pick among the types, so a type with more bases than
	// another is no more common than it (the owner's page of 2026-12-30, decision 4). Sorted, as the bases are below,
	// because the order a table hands its rows over is not part of the data.
	FString Chosen;
	if (Types.Num() > 1)
	{
		Types.Sort();
		Chosen = Types[Stream.RandRange(0, Types.Num() - 1)];
	}

	TArray<FName> Bases;
	for (const FOfTheSlot& Each : InTheSlot)
	{
		if (Chosen.IsEmpty() || Each.WeaponType.Equals(Chosen, ESearchCase::IgnoreCase))
		{
			Bases.Add(Each.Key);
		}
	}
	Bases.Sort(FNameLexicalLess());
	return Bases[Stream.RandRange(0, Bases.Num() - 1)];
}

// ---------------------------------------------------------------------------
// What damage types a dropped weapon carries
// ---------------------------------------------------------------------------

TArray<FName> UCataclysmDropRoll::DamageTypesAvailableTo(
	const UDataTable* WeaponSkillTable, const FString& WeaponType)
{
	TArray<FName> Available;
	if (!WeaponSkillTable || WeaponType.IsEmpty())
	{
		return Available;
	}

	// ONLY A PAIR WITH A SKILL WRITTEN FOR IT, the rule character creation offers
	// by. THE TWO TESTS ON THE ROW ARE `UCataclysmWeaponSkills::SkillsFor`'s OWN, a
	// name and a slot the game has, so a type is listed exactly when that gives at
	// least one skill; `Cataclysm.WrittenDamageTypes.` compares the two over every
	// pair. NOT ONE CALL OF IT PER TYPE, which would build every skill only to count
	// them, and a weapon's tool tip asks this whenever what is carried changes.
	//
	// ROWS NAMING UCataclysmWeaponSkills::WeaponIndependent ARE NOT COUNTED.
	// Those are the auras, whose WeaponType is "All" because they apply
	// whatever is held. Counting them would make every damage type available
	// to every weapon and erase the table this function exists to read.
	TSet<FString> Present;
	for (const TPair<FName, uint8*>& Each : WeaponSkillTable->GetRowMap())
	{
		const FCataclysmWeaponSkillRow* Row =
			reinterpret_cast<const FCataclysmWeaponSkillRow*>(Each.Value);
		if (Row && Row->WeaponType == WeaponType && !Row->SkillName.IsEmpty()
			&& UCataclysmWeaponSkills::SlotFromName(Row->Slot) != ECataclysmAbilitySlot::None)
		{
			Present.Add(Row->DamageType);
		}
	}

	for (const FName& Candidate : UCataclysmItemModifiers::DamageTypeNames())
	{
		if (Present.Contains(Candidate.ToString()))
		{
			Available.Add(Candidate);
		}
	}
	return Available;
}

int32 UCataclysmDropRoll::MaxDamageTypesFor(const FCataclysmItemBaseRow& BaseRow,
											int32 AvailableCount)
{
	// NO TIER TERM, by the project owner's ruling of 2026-10-25. See the header.
	return FMath::Max(0, FMath::Min(BaseRow.MaxDamageTypes, AvailableCount));
}

TArray<FName> UCataclysmDropRoll::RollDamageTypes(
	const UDataTable* WeaponSkillTable, const FCataclysmItemBaseRow& BaseRow,
	int32 DifficultyTier, FRandomStream& Stream)
{
	TArray<FName> Rolled;
	if (BaseRow.MaxDamageTypes <= 0)
	{
		// Everything that is not a weapon. game/Data/ItemBases.csv gives every
		// non-weapon base a MaxDamageTypes of 0, so this is the ordinary path
		// for ten of the eleven slots rather than a failure.
		return Rolled;
	}

	TArray<FName> Pool = DamageTypesAvailableTo(WeaponSkillTable,
												BaseRow.WeaponType);
	const int32 Most = MaxDamageTypesFor(BaseRow, Pool.Num());
	if (Most <= 0)
	{
		UE_LOG(LogCataclysm, Warning,
			TEXT("A '%s' can hold at most %d damage types and has skills for %d, "
				 "so a drop at tier %d carries none."),
			*BaseRow.WeaponType, BaseRow.MaxDamageTypes, Pool.Num(),
			DifficultyTier);
		return Rolled;
	}

	// FROM ONE, NOT FROM ZERO. The design says a weapon rolls "from one damage
	// type up to" its cap, so a weapon carrying none is not a drop that can
	// happen.
	const int32 Count = Stream.RandRange(1, Most);

	// WHICH TYPES IS UNIFORM, AND THE DESIGN SAYS IT SHOULD NOT BE. Section IV
	// says loot is biased toward the Cataclysm being fought. Nothing in this
	// module knows which Cataclysm that is and no other part of a drop is
	// biased either, so uniform is the honest stand-in rather than a bias
	// invented here.
	for (int32 Taken = 0; Taken < Count; ++Taken)
	{
		const int32 Index = Stream.RandRange(0, Pool.Num() - 1);
		Rolled.Add(Pool[Index]);
		Pool.RemoveAt(Index);
	}
	return Rolled;
}

const TCHAR* UCataclysmDropRoll::DamageTypesCarriedStat = TEXT("damage_types_carried");

int32 UCataclysmDropRoll::DamageTypesCarriedBy(
	const TArray<FCataclysmRolledEnchantment>& Enchantments,
	const UDataTable* EnchantmentEffectTable)
{
	if (!EnchantmentEffectTable || Enchantments.Num() == 0)
	{
		return 0;
	}

	int32 Most = 0;
	const auto Read = [EnchantmentEffectTable, &Most](FName Half, float Roll)
	{
		if (Half.IsNone())
		{
			return;
		}
		const FString Named = Half.ToString();
		for (const TPair<FName, uint8*>& Row : EnchantmentEffectTable->GetRowMap())
		{
			const FCataclysmEnchantmentEffectRow* Effect =
				reinterpret_cast<const FCataclysmEnchantmentEffectRow*>(Row.Value);
			if (!Effect || Effect->Enchantment != Named
				|| !Effect->Stat.Equals(DamageTypesCarriedStat, ESearchCase::IgnoreCase))
			{
				continue;
			}
			// THE SAME ROUNDING AS THE DEPLOYABLE CAP'S "+1-3". Ruled 2026-10-25 (Q-D2).
			Most = FMath::Max(Most, FMath::RoundToInt(UCataclysmItemValues::EnchantmentValue(
				Effect->ValueLow, Effect->ValueHigh, Roll)));
		}
	};
	for (const FCataclysmRolledEnchantment& Rolled : Enchantments)
	{
		Read(Rolled.Positive, Rolled.PositiveRoll);
		Read(Rolled.Negative, Rolled.NegativeRoll);
	}
	return Most;
}

void UCataclysmDropRoll::TopUpDamageTypes(const UDataTable* WeaponSkillTable,
										  const FCataclysmItemBaseRow& BaseRow, int32 Count,
										  FRandomStream& Stream, TArray<FName>& InOutDamageTypes)
{
	if (Count <= InOutDamageTypes.Num() || BaseRow.MaxDamageTypes <= 0)
	{
		return;
	}

	TArray<FName> Pool = DamageTypesAvailableTo(WeaponSkillTable, BaseRow.WeaponType);
	Pool.RemoveAll([&InOutDamageTypes](const FName& Type)
	{
		return InOutDamageTypes.Contains(Type);
	});

	// WHAT IT HOLDS AND WHAT IT CAN STILL TAKE, rather than the pool alone: a weapon
	// that dropped before 2026-12-21 can hold a type with no skill, which is in no
	// pool, and it keeps that one and takes the others beside it.
	const int32 Ceiling = MaxDamageTypesFor(BaseRow, InOutDamageTypes.Num() + Pool.Num());
	const int32 Wanted = FMath::Min(Count, Ceiling);
	while (InOutDamageTypes.Num() < Wanted && Pool.Num() > 0)
	{
		const int32 Index = Stream.RandRange(0, Pool.Num() - 1);
		InOutDamageTypes.Add(Pool[Index]);
		Pool.RemoveAt(Index);
	}
}

float UCataclysmDropRoll::EnchantmentDrawWeight(float SheetWeight)
{
	// THE SHEET'S NUMBER MUST BE A WHOLE ONE FROM 1 TO 4. Anything else is a row
	// this draw cannot price: 0 is an ordinary row retired from the draw, and any
	// other number is a fault in the data, which a zero takes out of the draw
	// instead of pricing it wrongly. Until issue #1443 a set row carried its set
	// number, 5 to 18, here; it now carries an ordinary weight and its number is
	// `SetId`.
	const float Rounded = FMath::RoundToFloat(SheetWeight);
	if (!FMath::IsNearlyEqual(Rounded, SheetWeight)
		|| Rounded < LowestEnchantmentWeight
		|| Rounded > HighestEnchantmentWeight)
	{
		return 0.0f;
	}

	// INVERTED: weight 1 is the rarest, so it gets the smallest frequency.
	// Weight 1 -> step^0 = 1, weight 4 -> step^3 = 64. This is the frequency of
	// the whole BAND rather than of one row in it; RollEnchantments picks a band
	// with these and then draws inside it uniformly.
	return FMath::Pow(EnchantmentWeightStep, Rounded - LowestEnchantmentWeight);
}

bool UCataclysmDropRoll::EnchantmentSuitsSlot(const FCataclysmEnchantmentRow& Row,
											  const FString& Slot)
{
	// A SET ROW USED TO BE REFUSED HERE AND IS NOT ANY MORE. The refusal read
	// "paired and guaranteed" as meaning some other mechanism hands out a whole
	// set, and no such mechanism was ever written, so 55 authored rows could not
	// appear in the game. The project owner ruled on 2026-09-08 that a set IS an
	// enchantment. A set row still never reaches the ordinary pool --
	// EnchantmentCandidatesFor leaves out every row typed `Set` -- but it honours
	// a slot tag the same way every other row does, so that a set written for
	// weapons only would bind. None carries one today.

	// A SLOT TAG BINDS; EVERY OTHER TAG DESCRIBES WHAT THE ENCHANTMENT AFFECTS.
	// Since slot-specific enchantments (the owner's request of 2026-12-17) every ordinary row carries them:
	// `tools/enchantment_slots.py` derives each row's slots from the affix that changes the same thing, and the
	// generator appends them. A few rows name their own in the workbook ("Your hits cannot be evaded": the weapon and
	// the gloves). A row with none may appear anywhere: a set row, and a skill or aura row, which
	// `EnchantmentRowWeightOn` holds to weapons and rings on its own. The generator refuses any other row it cannot place.
	static const FString SlotTagPrefix = TEXT("Item.Slot.");

	TArray<FString> Tags;
	Row.Tags.ParseIntoArray(Tags, TEXT(","), true);

	bool bHasSlotTag = false;
	for (FString Each : Tags)
	{
		Each.TrimStartAndEndInline();
		if (!Each.StartsWith(SlotTagPrefix, ESearchCase::IgnoreCase))
		{
			continue;
		}
		bHasSlotTag = true;
		if (Each.RightChop(SlotTagPrefix.Len()).Equals(Slot,
													   ESearchCase::IgnoreCase))
		{
			return true;
		}
	}

	return !bHasSlotTag;
}

ECataclysmEnchantmentScope UCataclysmDropRoll::EnchantmentScopeOf(const FCataclysmEnchantmentRow& Row,
																  FString& OutWeaponTag, FString& OutDamageType)
{
	OutWeaponTag.Reset();
	OutDamageType.Reset();

	static const FString WeaponPrefix = TEXT("Item.Weapon.");
	static const FString ElementPrefix = TEXT("Element.");
	static const FString SlotPrefix = TEXT("Slot.");
	static const FString AuraSlot = TEXT("Slot.Aura");

	TArray<FString> Tags;
	Row.Tags.ParseIntoArray(Tags, TEXT(","), /*InCullEmpty=*/true);
	int32 Weapons = 0;
	int32 Elements = 0;
	int32 Slots = 0;
	bool bAura = false;
	FString Weapon;
	FString Element;
	for (FString& Each : Tags)
	{
		Each.TrimStartAndEndInline();
		if (Each.StartsWith(WeaponPrefix))
		{
			++Weapons;
			Weapon = Each;
		}
		else if (Each.StartsWith(ElementPrefix))
		{
			++Elements;
			Element = Each.RightChop(ElementPrefix.Len());
		}
		else if (Each.StartsWith(SlotPrefix))
		{
			// `Item.Slot.Weapon` starts with "Item.", so it is never counted here: it says which gear slot a row may
			// sit on, not which skill slot it reaches.
			++Slots;
			bAura = bAura || Each.Equals(AuraSlot, ESearchCase::IgnoreCase);
		}
	}

	// EXACTLY ONE OF EACH, OR IT IS NOT ONE SKILL. A row naming two elements or two skill slots reaches more than one
	// skill and is generic; `tools/tests/test_skill_enchantment_rows.py` refuses one written that way.
	if (Elements != 1 || Slots != 1)
	{
		return ECataclysmEnchantmentScope::Generic;
	}
	if (Weapons == 1 && !bAura)
	{
		OutWeaponTag = Weapon;
		OutDamageType = Element;
		return ECataclysmEnchantmentScope::Skill;
	}
	if (Weapons == 0 && bAura)
	{
		OutDamageType = Element;
		return ECataclysmEnchantmentScope::Aura;
	}
	return ECataclysmEnchantmentScope::Generic;
}

bool UCataclysmDropRoll::EnchantmentCanBeOnSlot(const FCataclysmEnchantmentRow& Row, const FString& Slot)
{
	if (!EnchantmentSuitsSlot(Row, Slot))
	{
		return false;
	}
	FString WeaponTag;
	FString DamageType;
	if (EnchantmentScopeOf(Row, WeaponTag, DamageType) == ECataclysmEnchantmentScope::Generic)
	{
		return true;
	}
	// ON WEAPONS AND RINGS AND ON NOTHING ELSE: "skill specific enchantments on weapons and rings" (the owner,
	// 2026-12-03).
	return Slot.Equals(TEXT("Weapon"), ESearchCase::IgnoreCase) || Slot.Equals(TEXT("Ring"), ESearchCase::IgnoreCase);
}

float UCataclysmDropRoll::EnchantmentRowWeightOn(const FCataclysmEnchantmentRow& Row, const FString& Slot,
												 const TArray<FCataclysmWeaponCarrying>* Favoured)
{
	if (!EnchantmentCanBeOnSlot(Row, Slot))
	{
		return 0.0f;
	}

	FString WeaponTag;
	FString DamageType;
	const ECataclysmEnchantmentScope Scope = EnchantmentScopeOf(Row, WeaponTag, DamageType);
	if (Scope == ECataclysmEnchantmentScope::Generic)
	{
		return 1.0f;
	}
	const bool bRing = Slot.Equals(TEXT("Ring"), ESearchCase::IgnoreCase);

	if (Favoured)
	{
		for (const FCataclysmWeaponCarrying& Weapon : *Favoured)
		{
			const bool bCarriesTheType = Weapon.DamageTypes.ContainsByPredicate(
				[&DamageType](const FString& Each) { return Each.Equals(DamageType, ESearchCase::IgnoreCase); });
			if (!bCarriesTheType)
			{
				continue;
			}
			// THE WEAPON TAG IS THE BASE'S WEAPON TYPE WITHOUT ITS SPACES: "2H Crossbow" is `Item.Weapon.2HCrossbow`.
			// `tools/tests/test_skill_enchantment_rows.py` holds that for every skill row of WeaponSkills.csv that
			// carries a weapon tag.
			if (Scope == ECataclysmEnchantmentScope::Aura
				|| (TEXT("Item.Weapon.") + Weapon.WeaponType.Replace(TEXT(" "), TEXT("")))
					   .Equals(WeaponTag, ESearchCase::IgnoreCase))
			{
				return FavouredSkillEnchantmentWeight;
			}
		}
	}

	// A WEAPON ROLLS NO OTHER SKILL'S ROW (#2882's first ruling); A RING ROLLS ANY OTHER AT THE LOWER CHANCE.
	return bRing ? UnheldSkillEnchantmentWeight : 0.0f;
}

TArray<FCataclysmWeaponCarrying> UCataclysmDropRoll::FavouredWeaponsFor(
	const FString& Slot, const FString& WeaponType, const TArray<FName>& DamageTypes,
	const TArray<FCataclysmWeaponCarrying>* HeldWeapons)
{
	TArray<FCataclysmWeaponCarrying> Favoured;
	if (Slot.Equals(TEXT("Weapon"), ESearchCase::IgnoreCase))
	{
		if (!WeaponType.IsEmpty())
		{
			FCataclysmWeaponCarrying& Itself = Favoured.AddDefaulted_GetRef();
			Itself.WeaponType = WeaponType;
			for (const FName& Type : DamageTypes)
			{
				if (!Type.IsNone())
				{
					Itself.DamageTypes.AddUnique(Type.ToString());
				}
			}
		}
	}
	else if (Slot.Equals(TEXT("Ring"), ESearchCase::IgnoreCase) && HeldWeapons)
	{
		Favoured = *HeldWeapons;
	}
	return Favoured;
}

void UCataclysmDropRoll::EnchantmentCandidatesFor(const UDataTable* Table,
												  const FString& Slot,
												  TArray<FName>& OutCandidates,
												  const TArray<FCataclysmWeaponCarrying>* Favoured)
{
	OutCandidates.Reset();
	if (!Table)
	{
		return;
	}

	Table->ForeachRow<FCataclysmEnchantmentRow>(TEXT("EnchantmentCandidatesFor"),
		[&](const FName& Key, const FCataclysmEnchantmentRow& Row)
		{
			// A SET ROW IS NEVER AN ORDINARY CANDIDATE, asked by its type. Until
			// issue #1443 its weight of 5 to 18 kept it out, priced at zero; it now
			// carries an ordinary weight of 1, so the type is what keeps it out.
			// A set reaches an item through the set draw in RollEnchantments.
			if (Row.EnchantmentType.Equals(TEXT("Set"), ESearchCase::IgnoreCase))
			{
				return;
			}
			// NOR IS ONE WHOSE PICTURE IS NOT IN THE GAME YET. See `FCataclysmEnchantmentRow::WaitsForItsLook`.
			if (Row.WaitsForItsLook)
			{
				return;
			}
			// THE SLOT'S RULE AND, SINCE #2882, WHAT THE ITEM FAVOURS: a skill-specific row this item may not roll
			// weighs 0 and is not a candidate at all, so a band holding only such rows is empty, as a band with no rows
			// written is.
			if (EnchantmentRowWeightOn(Row, Slot, Favoured) > 0.0f
				&& EnchantmentDrawWeight(Row.Weight) > 0.0f)
			{
				OutCandidates.Add(Key);
			}
		});

	// SORTED SO THE ROLL IS REPRODUCIBLE FROM ITS SEED. Without this the same
	// seed could give a different enchantment between runs, because the order
	// the table hands its rows over is not part of the data. RollBase and
	// RollMaterialTier have said exactly this since they were written; this
	// function was missing it, so two of the three draws in this file were
	// reproducible and the third was not.
	OutCandidates.Sort(FNameLexicalLess());
}

int32 UCataclysmDropRoll::EnchantmentSetId(const FCataclysmEnchantmentRow& Row)
{
	if (!Row.EnchantmentType.Equals(TEXT("Set"), ESearchCase::IgnoreCase))
	{
		return 0;
	}

	// THE SET'S OWN COLUMN, `SetId`, since issue #1443 (the project owner's
	// ruling of 2026-09-07). Until then the Weight column held the number on a
	// set row, 5 to 18, and meant two things. A set row with no number answers
	// 0, a row in no set; `tools/generate_datatables.py` refuses such a row, so
	// this is never a set that lost its number in silence.
	return Row.SetId > 0 ? Row.SetId : 0;
}

namespace
{
	/**
	 * A fixed number mixed into the seed of the stream that rolls where each
	 * enchantment lands inside its range. Any fixed number would do; this one
	 * only keeps that stream from starting where the item's own stream stands.
	 */
	constexpr uint32 EnchantmentValueStreamSalt = 0x6E63A11Du;

	/**
	 * How many pieces a set row's own text says it needs, or MAX_int32.
	 *
	 * READ FROM THE EFFECT because that is where it is written: every one of
	 * the 42 set positive rows states its threshold as "(N-Piece Bonus)", and
	 * all 42 parse, measured 2026-09-08. It is only used to order a set's rows
	 * so the lowest threshold can be the one an item records, so a row that
	 * does not parse sorts last rather than breaking the draw.
	 */
	int32 SetPieceThreshold(const FString& Effect)
	{
		int32 Open = INDEX_NONE;
		if (!Effect.FindChar(TEXT('('), Open))
		{
			return MAX_int32;
		}

		// EVERY '(' IN THE ROW, not just the first, because a set's text can
		// carry more than one -- "(10s cd)" follows the threshold on several.
		for (int32 At = Open; At != INDEX_NONE;
			 At = Effect.Find(TEXT("("), ESearchCase::CaseSensitive,
							  ESearchDir::FromStart, At + 1))
		{
			int32 Digits = At + 1;
			while (Digits < Effect.Len() && FChar::IsDigit(Effect[Digits]))
			{
				++Digits;
			}
			if (Digits > At + 1
				&& Effect.Mid(Digits).StartsWith(TEXT("-Piece Bonus"),
												 ESearchCase::IgnoreCase))
			{
				return FCString::Atoi(*Effect.Mid(At + 1, Digits - At - 1));
			}
		}
		return MAX_int32;
	}
}

/**
 * Every named set whose rows `Allowed` accepts, sorted by identifier.
 *
 * THE BODY OF BOTH EnchantmentSetsFor, which asks about one gear slot, and
 * EveryEnchantmentSet, which asks about none. Issue #45. One body is what keeps
 * the drop and the worn-piece count agreeing about what a set is.
 */
static void GatherEnchantmentSets(
	const UDataTable* PositiveTable, const UDataTable* NegativeTable,
	TFunctionRef<bool(const FCataclysmEnchantmentRow&)> Allowed,
	TArray<FCataclysmEnchantmentSet>& OutSets)
{
	OutSets.Reset();
	if (!PositiveTable || !NegativeTable)
	{
		return;
	}

	// GATHERED BY IDENTIFIER FIRST AND JUDGED COMPLETE AFTERWARDS, so that a
	// set missing a half is reported for what it is rather than silently
	// half-offered.
	TMap<int32, TArray<TPair<int32, FName>>> PositivesBySet;
	TMap<int32, TArray<FName>> NegativesBySet;

	PositiveTable->ForeachRow<FCataclysmEnchantmentRow>(TEXT("EnchantmentSetsFor"),
		[&](const FName& Key, const FCataclysmEnchantmentRow& Row)
		{
			const int32 SetId = UCataclysmDropRoll::EnchantmentSetId(Row);
			if (SetId > 0 && Allowed(Row))
			{
				PositivesBySet.FindOrAdd(SetId).Add(
					TPair<int32, FName>(SetPieceThreshold(Row.Effect), Key));
			}
		});

	NegativeTable->ForeachRow<FCataclysmEnchantmentRow>(TEXT("EnchantmentSetsFor"),
		[&](const FName& Key, const FCataclysmEnchantmentRow& Row)
		{
			const int32 SetId = UCataclysmDropRoll::EnchantmentSetId(Row);
			if (SetId > 0 && Allowed(Row))
			{
				NegativesBySet.FindOrAdd(SetId).Add(Key);
			}
		});

	TArray<int32> SetIds;
	PositivesBySet.GetKeys(SetIds);
	SetIds.Sort();

	for (const int32 SetId : SetIds)
	{
		TArray<TPair<int32, FName>>& Rows = PositivesBySet[SetId];
		TArray<FName>* Negatives = NegativesBySet.Find(SetId);

		if (!Negatives || Negatives->Num() == 0)
		{
			// NAMED BY IDENTIFIER RATHER THAN BY SET NAME, because the name is
			// only inside the effect text. NO SET IS IN THIS STATE TODAY: set
			// 15, Shard of Anarchy, was until the owner wrote its drawback on
			// 2026-09-08, which closed issue #1494. This stays because the next
			// set written will have a gap between its positives landing and its
			// drawback landing, and a set half-offered in that window would be
			// a bonus with no cost.
			//
			// ONCE PER SET PER RUN, NOT ONCE PER DROP. This function runs for
			// every item that rolls enchantments. Unguarded, it wrote 214,442
			// identical lines during one automation run and would write one per
			// drop in the game, which buries the log it is trying to inform.
			// A duplicate line if two threads ever reach this together is a
			// better outcome than a lock on a drop roll.
			static TSet<int32> AlreadyWarnedMissing;
			if (!AlreadyWarnedMissing.Contains(SetId))
			{
				AlreadyWarnedMissing.Add(SetId);
				UE_LOG(LogCataclysm, Warning,
					TEXT("Set %d has %d positive rows and no negative row, so "
						 "it cannot be paired and guaranteed. It is left out of "
						 "the draw, and worn pieces of it grant nothing. Write "
						 "one negative row carrying that set number (its SetId) "
						 "in game/Data/EnchantmentsNegative.csv. This is said once "
						 "per run."),
					SetId, Rows.Num());
			}
			continue;
		}
		if (Negatives->Num() > 1)
		{
			Negatives->Sort(FNameLexicalLess());

			// ONCE PER SET PER RUN, for the reason above. No set has a second
			// negative row today, so this has never fired; it is guarded so
			// that the day one does, the log says so rather than drowning.
			static TSet<int32> AlreadyWarnedExtra;
			if (!AlreadyWarnedExtra.Contains(SetId))
			{
				AlreadyWarnedExtra.Add(SetId);
				UE_LOG(LogCataclysm, Warning,
					TEXT("Set %d has %d negative rows and a set carries one, so "
						 "'%s' is used and the rest are ignored. This is said "
						 "once per run."),
					SetId, Negatives->Num(), *(*Negatives)[0].ToString());
			}
		}

		// BY THRESHOLD, THEN BY NAME. The threshold is what the player meets
		// them in; the name breaks a tie so two rows that failed to parse still
		// come out in the same order on every run.
		Rows.Sort([](const TPair<int32, FName>& A, const TPair<int32, FName>& B)
		{
			return A.Key != B.Key ? A.Key < B.Key
								  : FNameLexicalLess()(A.Value, B.Value);
		});

		FCataclysmEnchantmentSet Set;
		Set.SetId = SetId;
		Set.Negative = (*Negatives)[0];
		for (const TPair<int32, FName>& Each : Rows)
		{
			Set.Positives.Add(Each.Value);
			Set.Thresholds.Add(Each.Key);
		}
		Set.Representative = Set.Positives[0];
		OutSets.Add(MoveTemp(Set));
	}
}

void UCataclysmDropRoll::EnchantmentSetsFor(
	const UDataTable* PositiveTable, const UDataTable* NegativeTable,
	const FString& Slot, TArray<FCataclysmEnchantmentSet>& OutSets)
{
	GatherEnchantmentSets(PositiveTable, NegativeTable,
		[&Slot](const FCataclysmEnchantmentRow& Row)
		{
			return EnchantmentSuitsSlot(Row, Slot);
		},
		OutSets);
}

void UCataclysmDropRoll::EveryEnchantmentSet(
	const UDataTable* PositiveTable, const UDataTable* NegativeTable,
	TArray<FCataclysmEnchantmentSet>& OutSets)
{
	GatherEnchantmentSets(PositiveTable, NegativeTable,
		[](const FCataclysmEnchantmentRow&) { return true; }, OutSets);
}

bool UCataclysmDropRoll::IsTheRowASetIsHeldBy(FName Positive, const UDataTable* PositiveTable)
{
	const FCataclysmEnchantmentRow* Asked = PositiveTable != nullptr && !Positive.IsNone()
		? PositiveTable->FindRow<FCataclysmEnchantmentRow>(Positive, TEXT("UCataclysmDropRoll::IsTheRowASetIsHeldBy"),
														   /*bWarnIfMissing=*/false)
		: nullptr;
	const int32 SetId = Asked != nullptr ? EnchantmentSetId(*Asked) : 0;
	if (SetId <= 0)
	{
		return false;
	}
	// `GatherEnchantmentSets`' ORDER: by the pieces a row needs, then by name. This row is the set's when none comes before.
	const int32 Threshold = SetPieceThreshold(Asked->Effect);
	bool bFirst = true;
	PositiveTable->ForeachRow<FCataclysmEnchantmentRow>(TEXT("UCataclysmDropRoll::IsTheRowASetIsHeldBy"),
		[&](const FName& Key, const FCataclysmEnchantmentRow& Row)
		{
			if (!bFirst || Key == Positive || EnchantmentSetId(Row) != SetId)
			{
				return;
			}
			const int32 Other = SetPieceThreshold(Row.Effect);
			bFirst = Other != Threshold ? Other > Threshold : !FNameLexicalLess()(Key, Positive);
		});
	return bFirst;
}

FName UCataclysmDropRoll::SetDrawbackFor(FName Positive, const UDataTable* PositiveTable,
										 const UDataTable* NegativeTable)
{
	if (!IsTheRowASetIsHeldBy(Positive, PositiveTable))
	{
		return NAME_None;
	}
	TArray<FCataclysmEnchantmentSet> Sets;
	EveryEnchantmentSet(PositiveTable, NegativeTable, Sets);
	const FCataclysmEnchantmentSet* Set = Sets.FindByPredicate(
		[Positive](const FCataclysmEnchantmentSet& Each) { return Each.Representative == Positive; });
	return Set != nullptr ? Set->Negative : FName(NAME_None);
}

void UCataclysmDropRoll::EnchantmentCandidatesByWeight(
	const UDataTable* Table, const FString& Slot,
	TArray<TArray<FName>>& OutByWeight,
	const TArray<FCataclysmWeaponCarrying>* Favoured)
{
	// ALWAYS FOUR BANDS, EVEN WHEN A BAND IS EMPTY. A caller that has to check
	// whether a band exists as well as whether it holds anything gets the check
	// wrong; an empty array answers both questions at once.
	OutByWeight.Reset();
	OutByWeight.SetNum(EnchantmentWeightCount);
	if (!Table)
	{
		return;
	}

	TArray<FName> Candidates;
	EnchantmentCandidatesFor(Table, Slot, Candidates, Favoured);

	for (const FName& Candidate : Candidates)
	{
		const FCataclysmEnchantmentRow* Row =
			Table->FindRow<FCataclysmEnchantmentRow>(
				Candidate, TEXT("EnchantmentCandidatesByWeight"),
				/*bWarnIfMissing=*/false);
		if (!Row)
		{
			continue;
		}

		// EnchantmentCandidatesFor has already dropped anything that does not
		// price, so the weight here is a whole 1 to 4 and the index is in range.
		const int32 Band = FMath::RoundToInt(Row->Weight)
			- static_cast<int32>(LowestEnchantmentWeight);
		if (OutByWeight.IsValidIndex(Band))
		{
			OutByWeight[Band].Add(Candidate);
		}
	}
}

void UCataclysmDropRoll::EnchantmentRowsPerBand(const UDataTable* Table, int32 SetOptions,
												 TArray<int32>& OutRowsPerBand)
{
	OutRowsPerBand.Init(0, EnchantmentWeightCount);
	OutRowsPerBand[0] = FMath::Max(0, SetOptions);
	if (!Table)
	{
		return;
	}
	Table->ForeachRow<FCataclysmEnchantmentRow>(TEXT("EnchantmentRowsPerBand"),
		[&OutRowsPerBand](const FName&, const FCataclysmEnchantmentRow& Row)
		{
			// THE ROWS A DRAW CAN PRICE, as `EnchantmentCandidatesFor` reads them: not a set's, not one that waits for its
			// look, and a whole 1 to 4.
			if (Row.EnchantmentType.Equals(TEXT("Set"), ESearchCase::IgnoreCase) || Row.WaitsForItsLook
				|| EnchantmentDrawWeight(Row.Weight) <= 0.0f)
			{
				return;
			}
			const int32 Band = FMath::RoundToInt(Row.Weight) - static_cast<int32>(LowestEnchantmentWeight);
			if (OutRowsPerBand.IsValidIndex(Band))
			{
				++OutRowsPerBand[Band];
			}
		});
}

float UCataclysmDropRoll::EnchantmentRowDrawWeight(const FCataclysmEnchantmentRow& Row, const FString& Slot,
												   const TArray<int32>& RowsPerBand,
												   const TArray<FCataclysmWeaponCarrying>* Favoured)
{
	const float BandFrequency = EnchantmentDrawWeight(Row.Weight);
	if (BandFrequency <= 0.0f || Row.EnchantmentType.Equals(TEXT("Set"), ESearchCase::IgnoreCase))
	{
		return 0.0f;
	}
	const int32 Band = FMath::RoundToInt(Row.Weight) - static_cast<int32>(LowestEnchantmentWeight);
	if (!RowsPerBand.IsValidIndex(Band) || RowsPerBand[Band] <= 0)
	{
		return 0.0f;
	}
	return BandFrequency / static_cast<float>(RowsPerBand[Band]) * EnchantmentRowWeightOn(Row, Slot, Favoured);
}

namespace CataclysmDropRollRowWeights
{
	/**
	 * One index into `Count` options weighted by `WeightAt`, by one `FRand`; INDEX_NONE when no option weighs anything.
	 */
	template <typename WeightAtType>
	int32 WeightedIndex(int32 Count, WeightAtType WeightAt, FRandomStream& Stream)
	{
		float Total = 0.0f;
		for (int32 Index = 0; Index < Count; ++Index)
		{
			Total += WeightAt(Index);
		}
		if (Total <= 0.0f)
		{
			return INDEX_NONE;
		}
		float Landed = Stream.FRand() * Total;
		for (int32 Index = 0; Index < Count; ++Index)
		{
			const float Weight = WeightAt(Index);
			if (Weight <= 0.0f)
			{
				continue;
			}
			Landed -= Weight;
			if (Landed <= 0.0f)
			{
				return Index;
			}
		}
		// FLOATING POINT LANDED PAST THE END. The running total and the sum are the same additions in the same order, so
		// this is rare rather than impossible; the last option with a weight is the honest answer.
		for (int32 Index = Count - 1; Index >= 0; --Index)
		{
			if (WeightAt(Index) > 0.0f)
			{
				return Index;
			}
		}
		return INDEX_NONE;
	}

	/** Each candidate's draw weight on `Slot` (`EnchantmentRowDrawWeight`), for every row in `ByWeight`. */
	TMap<FName, float> WeighCandidates(const UDataTable* Table, const TArray<TArray<FName>>& ByWeight,
									   const FString& Slot, const TArray<int32>& RowsPerBand,
									   const TArray<FCataclysmWeaponCarrying>* Favoured)
	{
		TMap<FName, float> Weights;
		for (const TArray<FName>& Band : ByWeight)
		{
			for (const FName& Candidate : Band)
			{
				const FCataclysmEnchantmentRow* Row = Table->FindRow<FCataclysmEnchantmentRow>(
					Candidate, TEXT("WeighCandidates"), /*bWarnIfMissing=*/false);
				Weights.Add(Candidate,
							Row ? UCataclysmDropRoll::EnchantmentRowDrawWeight(*Row, Slot, RowsPerBand, Favoured) : 0.0f);
			}
		}
		return Weights;
	}
}

FName UCataclysmDropRoll::DrawDrawbackFor(int32 BenefitWeight, const TArray<TArray<FName>>& NegativesByWeight,
										  const TMap<FName, float>& Weights, const TSet<FName>& Taken,
										  const FString& Slot, FRandomStream& Stream)
{
	const int32 BenefitBand = BenefitWeight - static_cast<int32>(LowestEnchantmentWeight);
	auto WeightOf = [&Weights](const FName& Row)
	{
		const float* Found = Weights.Find(Row);
		return Found ? *Found : 0.0f;
	};
	auto UntakenIn = [&](int32 FromBand, int32 ToBand, TArray<FName>& Out)
	{
		for (int32 Band = FMath::Max(0, FromBand); Band <= ToBand && NegativesByWeight.IsValidIndex(Band); ++Band)
		{
			for (const FName& Row : NegativesByWeight[Band])
			{
				if (!Taken.Contains(Row) && WeightOf(Row) > 0.0f)
				{
					Out.Add(Row);
				}
			}
		}
	};

	// FROM WEIGHT 1 UP TO THE BENEFIT'S WEIGHT, AND NO FURTHER. This is the floor the project owner chose on
	// 2026-09-07: "A NEGATIVE IS NEVER MILDER THAN THE POSITIVE IT IS PAIRED WITH". It has no exception: when none is
	// left there, nothing is drawn, and `RollEnchantments` never offers a benefit that would come to that.
	TArray<FName> Options;
	UntakenIn(0, BenefitBand, Options);

	const int32 Picked = CataclysmDropRollRowWeights::WeightedIndex(
		Options.Num(), [&](int32 Index) { return WeightOf(Options[Index]); }, Stream);
	return Picked == INDEX_NONE ? NAME_None : Options[Picked];
}

bool UCataclysmDropRoll::RollEnchantments(
	const UDataTable* PositiveTable, const UDataTable* NegativeTable,
	const FString& Slot, int32 Count, FRandomStream& Stream,
	TArray<FCataclysmRolledEnchantment>& OutRolled,
	const TArray<FCataclysmRolledEnchantment>* AlreadyOn,
	const TArray<FCataclysmWeaponCarrying>* Favoured)
{
	OutRolled.Reset();
	if (Count <= 0)
	{
		return Count == 0;
	}
	if (!PositiveTable || !NegativeTable)
	{
		return false;
	}
	return RollEnchantmentsFrom(EnchantmentPoolFor(PositiveTable, NegativeTable, Slot, Favoured), Count, Stream,
								OutRolled, AlreadyOn);
}

FCataclysmEnchantmentPool UCataclysmDropRoll::EnchantmentPoolFor(const UDataTable* PositiveTable,
																 const UDataTable* NegativeTable, const FString& Slot,
																 const TArray<FCataclysmWeaponCarrying>* Favoured)
{
	FCataclysmEnchantmentPool Pool;
	Pool.Slot = Slot;
	if (!PositiveTable || !NegativeTable)
	{
		return Pool;
	}

	EnchantmentCandidatesByWeight(PositiveTable, Slot, Pool.PositivesByWeight, Favoured);
	EnchantmentCandidatesByWeight(NegativeTable, Slot, Pool.NegativesByWeight, Favoured);

	EnchantmentSetsFor(PositiveTable, NegativeTable, Slot, Pool.Sets);

	// EACH ROW BY ITS OWN WEIGHT (slot-specific enchantments, 2026-12-17): its band's frequency shared over the rows the
	// whole table writes at that band, times what this item gives it (`EnchantmentRowDrawWeight`).
	//
	// A SET WEIGHS WHAT ONE WEIGHT 1 ROW DOES. The project owner ruled on 2026-09-08 that sets "should all probably be in
	// the same bucket as t1 enchantments as they're pretty strong", so every set counts as one more weight 1 row in the
	// table's count and is weighed as one. The count is of every set in the table (`EveryEnchantmentSet`) and not the
	// sets this slot is offered, so that it is one figure for every slot; no set row names a slot today, so the two are
	// the same.
	TArray<FCataclysmEnchantmentSet> EverySet;
	EveryEnchantmentSet(PositiveTable, NegativeTable, EverySet);
	TArray<int32> PositiveRowsPerBand;
	TArray<int32> NegativeRowsPerBand;
	EnchantmentRowsPerBand(PositiveTable, EverySet.Num(), PositiveRowsPerBand);
	EnchantmentRowsPerBand(NegativeTable, 0, NegativeRowsPerBand);
	Pool.PositiveWeights = CataclysmDropRollRowWeights::WeighCandidates(
		PositiveTable, Pool.PositivesByWeight, Slot, PositiveRowsPerBand, Favoured);
	Pool.NegativeWeights = CataclysmDropRollRowWeights::WeighCandidates(
		NegativeTable, Pool.NegativesByWeight, Slot, NegativeRowsPerBand, Favoured);
	Pool.SetWeight = PositiveRowsPerBand[0] > 0
		? EnchantmentDrawWeight(LowestEnchantmentWeight) / static_cast<float>(PositiveRowsPerBand[0])
		: 0.0f;
	return Pool;
}

bool UCataclysmDropRoll::RollEnchantmentsFrom(const FCataclysmEnchantmentPool& Pool, int32 Count, FRandomStream& Stream,
											  TArray<FCataclysmRolledEnchantment>& OutRolled,
											  const TArray<FCataclysmRolledEnchantment>* AlreadyOn)
{
	OutRolled.Reset();
	if (Count <= 0)
	{
		return Count == 0;
	}

	// NEITHER HALF REPEATS ON ONE PIECE, tracked separately because a positive
	// and a negative are drawn from different tables and cannot collide.
	TSet<FName> TakenPositives;
	TSet<FName> TakenNegatives;

	// AND THE PAIRS THE PIECE ALREADY HOLDS, for an imprint (issue #47, slice
	// F3). Read without drawing, so a drop, which passes none, draws what it
	// drew before.
	if (AlreadyOn)
	{
		for (const FCataclysmRolledEnchantment& Held : *AlreadyOn)
		{
			TakenPositives.Add(Held.Positive);
			TakenNegatives.Add(Held.Negative);
		}
	}

	for (int32 Filled = 0; Filled < Count; ++Filled)
	{
		// AN ORDINARY BENEFIT NEEDS A DRAWBACK AT OR BELOW ITS WEIGHT LEFT TO PAY FOR IT, the floor `DrawDrawbackFor`
		// keeps. Asked pair by pair, because the four pairs on a Cataclysmic item draw from the same pools and empty them
		// as they go. The lowest band with an untaken drawback is the lowest benefit weight that can be offered: with the
		// weight 1 drawbacks all taken, a weight 1 benefit is not offered and the pair comes from weights 2 to 4. Every
		// slot holds at least four weight 1 drawbacks, as many as a piece holds pairs, except Weapon, which holds three
		// (the coordinating session, 2026-12-17): only a weapon holding three weight 1 pairs reaches that
		// (`tools/tests/test_enchantment_weight_row_counts.py` holds the counts).
		int32 LowestDrawbackBand = INDEX_NONE;
		for (int32 Band = 0; Band < Pool.NegativesByWeight.Num() && LowestDrawbackBand == INDEX_NONE; ++Band)
		{
			for (const FName& Row : Pool.NegativesByWeight[Band])
			{
				if (!TakenNegatives.Contains(Row) && Pool.NegativeWeights.FindRef(Row) > 0.0f)
				{
					LowestDrawbackBand = Band;
					break;
				}
			}
		}

		// EVERY UNTAKEN BENEFIT THAT CAN BE PAID FOR AND EVERY UNTAKEN SET IS ONE OPTION, and one draw is taken across
		// them all. A set brings its own drawback, "paired and guaranteed", so it is offered when no ordinary drawback is
		// left.
		TArray<FName> Options;
		TArray<float> OptionWeights;
		TArray<int32> OptionBands;
		TArray<const FCataclysmEnchantmentSet*> OptionSets;
		if (LowestDrawbackBand != INDEX_NONE)
		{
			for (int32 Band = LowestDrawbackBand; Band < Pool.PositivesByWeight.Num(); ++Band)
			{
				for (const FName& Row : Pool.PositivesByWeight[Band])
				{
					const float Weight = Pool.PositiveWeights.FindRef(Row);
					if (!TakenPositives.Contains(Row) && Weight > 0.0f)
					{
						Options.Add(Row);
						OptionWeights.Add(Weight);
						OptionBands.Add(Band);
						OptionSets.Add(nullptr);
					}
				}
			}
		}
		for (const FCataclysmEnchantmentSet& Each : Pool.Sets)
		{
			if (!TakenPositives.Contains(Each.Representative) && Pool.SetWeight > 0.0f)
			{
				Options.Add(Each.Representative);
				OptionWeights.Add(Pool.SetWeight);
				OptionBands.Add(0);
				OptionSets.Add(&Each);
			}
		}

		const int32 Picked = CataclysmDropRollRowWeights::WeightedIndex(
			Options.Num(), [&OptionWeights](int32 Index) { return OptionWeights[Index]; }, Stream);
		if (Picked == INDEX_NONE)
		{
			UE_LOG(LogCataclysm, Warning,
				TEXT("Asked for %d enchantments on a '%s' and no benefit is left that a drawback can pay for, so only "
					 "%d could be drawn. That is a fault in the enchantment pool rather than an unlucky roll."),
				Count, *Pool.Slot, Filled);
			OutRolled.Reset();
			return false;
		}

		const int32 BenefitWeight = OptionBands[Picked] + static_cast<int32>(LowestEnchantmentWeight);
		const FCataclysmEnchantmentSet* DrawnSet = OptionSets[Picked];
		FCataclysmRolledEnchantment Rolled;
		Rolled.Positive = Options[Picked];

		if (DrawnSet)
		{
			// GUARANTEED, NOT DRAWN. A set carries its own drawback, so it
			// skips the draw below entirely rather than being priced against
			// the negative pool. This is the whole of "paired and guaranteed":
			// the two halves of a set arrive together and are never a random
			// pairing. The set's other threshold rows are not handed out here
			// -- they are 6-piece and 10-piece bonuses, and they turn on where
			// the worn pieces are counted, in
			// UCataclysmItemModifiers::AccumulateEnchantmentsInto.
			Rolled.Negative = DrawnSet->Negative;
		}
		else
		{
			Rolled.Negative = DrawDrawbackFor(BenefitWeight, Pool.NegativesByWeight, Pool.NegativeWeights,
											  TakenNegatives, Pool.Slot, Stream);
		}

		// BOTH ARE SET, because a benefit weight was only offered once a
		// drawback at or below it was left. Checked anyway: a future change
		// that breaks that would otherwise write NAME_None onto an item and the
		// player would meet it as a blank line on a tool tip.
		if (Rolled.Positive.IsNone() || Rolled.Negative.IsNone())
		{
			UE_LOG(LogCataclysm, Error,
				TEXT("A weight %d benefit was chosen for a '%s' and then could "
					 "not be paired. The check that offered that weight and the "
					 "draw that followed it disagree about what the bands "
					 "hold."),
				BenefitWeight, *Pool.Slot);
			OutRolled.Reset();
			return false;
		}

		// WHERE IN EACH HALF'S RANGE THIS ITEM LANDS, FROM A STREAM OF ITS OWN.
		// The project owner ruled on 2026-09-11 that an enchantment "rolls a
		// value evenly inside its range and keeps it". The two rolls come from a
		// second stream seeded from where the item's stream has got to, and not
		// from the item's stream itself. Drawing them from the item's stream would
		// move every draw after this one: the next enchantment pair on this item,
		// and every later gear item the same kill drops, because
		// CataclysmDroppedItem.cpp rolls all of a kill's gear from one stream.
		// RollItem's last two draws follow the rule that a new draw must not
		// change what an existing seed produces, and this keeps it.
		//
		// NO TEST CHECKS THIS. A guard proof on 2026-09-11 drew the benefit's roll
		// from the item's stream instead, and all 1,570 automation tests still
		// passed. `UCataclysmItemValues::EnchantmentValue` turns each roll into its
		// number.
		FRandomStream Values(static_cast<int32>(HashCombineFast(
			static_cast<uint32>(Stream.GetCurrentSeed()),
			EnchantmentValueStreamSalt)));
		Rolled.PositiveRoll = Values.GetFraction();
		Rolled.NegativeRoll = Values.GetFraction();

		TakenPositives.Add(Rolled.Positive);
		TakenNegatives.Add(Rolled.Negative);
		OutRolled.Add(MoveTemp(Rolled));
	}

	return true;
}

bool UCataclysmDropRoll::DrawReplacementNegative(const UDataTable* PositiveTable, const UDataTable* NegativeTable,
												 const FString& Slot,
												 const TArray<FCataclysmRolledEnchantment>& OnThePiece, int32 Pair,
												 FRandomStream& Stream, FCataclysmRolledEnchantment& OutPair)
{
	if (!PositiveTable || !NegativeTable || !OnThePiece.IsValidIndex(Pair))
	{
		return false;
	}
	const FCataclysmRolledEnchantment& Kept = OnThePiece[Pair];
	// THE RULE IS `DrawNegativeFor`'S, which the chosen-enchantment craft shares (crafting slice 4, issue #2919).
	const FName Negative = DrawNegativeFor(PositiveTable, NegativeTable, Kept.Positive, Slot, OnThePiece, Stream);
	if (Negative.IsNone())
	{
		return false;
	}

	// A NEW ROLL, FROM A STREAM OF ITS OWN, as `RollEnchantments` rolls each half's place in its range.
	FRandomStream Values(static_cast<int32>(HashCombineFast(static_cast<uint32>(Stream.GetCurrentSeed()),
															EnchantmentValueStreamSalt)));
	OutPair = Kept;
	OutPair.Negative = Negative;
	OutPair.NegativeRoll = Values.GetFraction();
	return true;
}

FName UCataclysmDropRoll::DrawNegativeFor(const UDataTable* PositiveTable, const UDataTable* NegativeTable,
										  FName PositiveRow, const FString& Slot,
										  const TArray<FCataclysmRolledEnchantment>& OnThePiece, FRandomStream& Stream)
{
	if (!PositiveTable || !NegativeTable || PositiveRow.IsNone())
	{
		return NAME_None;
	}
	const FCataclysmEnchantmentRow* Positive = PositiveTable->FindRow<FCataclysmEnchantmentRow>(
		PositiveRow, TEXT("UCataclysmDropRoll::DrawNegativeFor"), /*bWarnIfMissing=*/false);
	// A SET'S PAIR NEVER DRAWS A NEGATIVE: its negative is the set's own. And a positive whose weight is not a whole 1 to
	// 4 is one the drop could never have drawn, so there is no band to measure the floor against.
	if (Positive == nullptr || EnchantmentSetId(*Positive) > 0 || EnchantmentDrawWeight(Positive->Weight) <= 0.0f)
	{
		return NAME_None;
	}
	TArray<TArray<FName>> NegativesByWeight;
	EnchantmentCandidatesByWeight(NegativeTable, Slot, NegativesByWeight);
	TArray<int32> NegativeRowsPerBand;
	EnchantmentRowsPerBand(NegativeTable, 0, NegativeRowsPerBand);
	const TMap<FName, float> Weights = CataclysmDropRollRowWeights::WeighCandidates(
		NegativeTable, NegativesByWeight, Slot, NegativeRowsPerBand, nullptr);

	// EVERY NEGATIVE ON THE PIECE IS TAKEN, the one replaced included: never the same one again (Q18), and never one
	// the piece carries on another pair.
	TSet<FName> Taken;
	for (const FCataclysmRolledEnchantment& Held : OnThePiece)
	{
		Taken.Add(Held.Negative);
	}

	// THE RULE `RollEnchantments` KEEPS: from weight 1 up to the positive's weight, and no further.
	const int32 PositiveWeight = FMath::RoundToInt(Positive->Weight);
	const FName Negative = DrawDrawbackFor(PositiveWeight, NegativesByWeight, Weights, Taken, Slot, Stream);
	if (Negative.IsNone())
	{
		UE_LOG(LogCataclysm, Warning,
			   TEXT("No negative at or below weight %d is left for '%s' on a '%s' that holds %d pairs, so no negative can "
					"be drawn for it."),
			   PositiveWeight, *PositiveRow.ToString(), *Slot, OnThePiece.Num());
	}
	return Negative;
}

bool UCataclysmDropRoll::DrawChosenPair(const UDataTable* PositiveTable, const UDataTable* NegativeTable,
										FName Positive, const FString& Slot,
										const TArray<FCataclysmRolledEnchantment>& OnThePiece, FRandomStream& Stream,
										FCataclysmRolledEnchantment& OutPair)
{
	// A SET'S OWN DRAWBACK, never a drawn one, so an imprinted piece of a set is the piece that would have dropped.
	const FName SetsOwn = SetDrawbackFor(Positive, PositiveTable, NegativeTable);
	const FName Negative =
		!SetsOwn.IsNone() ? SetsOwn : DrawNegativeFor(PositiveTable, NegativeTable, Positive, Slot, OnThePiece, Stream);
	if (Negative.IsNone())
	{
		return false;
	}
	// BOTH HALVES' PLACES IN THEIR RANGES, FROM A STREAM OF THEIR OWN, in `RollEnchantments`' order: benefit, then drawback.
	FRandomStream Values(static_cast<int32>(HashCombineFast(static_cast<uint32>(Stream.GetCurrentSeed()),
															EnchantmentValueStreamSalt)));
	OutPair = FCataclysmRolledEnchantment();
	OutPair.Positive = Positive;
	OutPair.Negative = Negative;
	OutPair.PositiveRoll = Values.GetFraction();
	OutPair.NegativeRoll = Values.GetFraction();
	return true;
}

bool UCataclysmDropRoll::RollItem(const UDataTable* BaseTable,
								  const UDataTable* AffixTable,
								  const UDataTable* GearRarityTable,
								  const UDataTable* SocketTable,
								  const UDataTable* AffixTierTable,
								  const UDataTable* WeaponSkillTable,
								  const UDataTable* PositiveEnchantmentTable,
								  const UDataTable* NegativeEnchantmentTable,
								  const FString& Slot, int32 DifficultyTier,
								  float MagicFind, FRandomStream& Stream,
								  FCataclysmItem& OutItem, bool bChaoticTiers,
								  const UDataTable* EnchantmentEffectTable,
								  ECataclysmRarity LowestRarity,
								  ECataclysmRarity HighestRarity,
								  int32 RarityTier,
								  const TArray<FCataclysmWeaponCarrying>* HeldWeapons,
								  const FString& WeaponType)
{
	OutItem = FCataclysmItem();

	const FName Base = RollBase(BaseTable, Slot, Stream, WeaponType);
	if (Base.IsNone())
	{
		UE_LOG(LogCataclysm, Warning,
			TEXT("No item base is in slot '%s'%s%s, so nothing can drop for it."),
			*Slot, WeaponType.IsEmpty() ? TEXT("") : TEXT(" of weapon type "), *WeaponType);
		return false;
	}
	const FCataclysmItemBaseRow* BaseRow =
		BaseTable->FindRow<FCataclysmItemBaseRow>(
			Base, TEXT("RollItem"), /*bWarnIfMissing=*/false);
	if (!BaseRow)
	{
		return false;
	}

	// THE RARITY IS ROLLED FIRST AND THE CONTENTS FOLLOW FROM IT. From a lowest rarity when one is given, which only The
	// High Roller's extra item gives (issue #2741 slice 5b); everything after takes the rarity as it does for any drop.
	//
	// AT THE RARITY TIER, which is the difficulty tier unless one is given: the next tier's on a Cow Level
	// (`RarityTierFor`, the owner's ruling of 2026-12-04). Nothing below this line reads it; the affix cap and
	// `TierAtDrop` stay on the difficulty tier.
	const int32 RollsRarityAt = RarityTier > 0 ? RarityTier : DifficultyTier;
	const ECataclysmRarity Rarity =
		(LowestRarity == ECataclysmRarity::Everyday && HighestRarity == ECataclysmRarity::Cataclysmic)
		? RollRarity(GearRarityTable, RollsRarityAt, MagicFind, Stream)
		: RollRarityAtLeast(GearRarityTable, RollsRarityAt, MagicFind, LowestRarity, Stream, HighestRarity);

	OutItem.Base = Base;
	// THE ARRIVAL LEVEL FOLLOWS THE TIER THE RARITY WAS ROLLED AT, not the rarity: the owner's ruling of 2026-12-16
	// (`ArrivalGearLevel`). A RARITY GIVEN EXACTLY ARRIVES AT ITS OWN GATE, as `loot.roll_item` does with a rarity
	// given: that is the Cataclysm Boss's piece, left as ruled on 2026-11-24 when the cap went, and a placed Boss's
	// guaranteed items and the hoard, which are never above the tier's best and so arrive at their gate either way.
	OutItem.GearLevel = LowestRarity == HighestRarity
		? GearLevelGateFor(GearRarityTable, Rarity)
		: ArrivalGearLevel(GearRarityTable, Rarity, RollsRarityAt);
	// WHERE IT ARRIVED, for a dismantle's refund and its base stone's cap (#2848, slice S2): no draw, so no seeded drop
	// moves.
	OutItem.GearLevelAtDrop = OutItem.GearLevel;
	OutItem.TierAtDrop = FMath::Max(1, DifficultyTier);
	OutItem.EnchantmentCount = UCataclysmItemValues::EnchantmentsFor(Rarity);
	// HOW MANY SOCKETS FROM THE DROP'S STREAM, AS BEFORE, AND THEIR TYPES FROM A STREAM OF THEIR OWN. Issue #46, slice
	// G3: each socket's type is rolled evenly among the three. The second stream is seeded from the first without
	// drawing from it, so no roll after this one moves: a seeded drop rolls the same residue, affixes and enchantments
	// it rolled before sockets had types. THROUGH `CataclysmSeedMix::Mix` and not by XOR, which makes a stream related
	// to the one it came from (issue #2749's placement seeding slice).
	const int32 SocketCount = RollSockets(SocketTable, *BaseRow, Stream);
	FRandomStream TypeStream(CataclysmSeedMix::Mix(Stream.GetCurrentSeed(), /*Salt=*/0x50C4E7, /*Index=*/0));
	OutItem.Sockets.Reset(SocketCount);
	for (int32 Index = 0; Index < SocketCount; ++Index)
	{
		FCataclysmSocket& Socket = OutItem.Sockets.AddDefaulted_GetRef();
		Socket.Type = UCataclysmGems::RollSocketType(TypeStream);
	}
	OutItem.Residue = RollResidue(GearRarityTable, Rarity, Stream);

	int32 Prefixes = 0;
	int32 Suffixes = 0;
	SplitForADrop(UCataclysmItemValues::AffixSlotsFor(Rarity), Stream,
				  Prefixes, Suffixes);

	const TPair<const TCHAR*, int32> Positions[] = {
		{ TEXT("prefix"), Prefixes }, { TEXT("suffix"), Suffixes } };

	for (const TPair<const TCHAR*, int32>& Each : Positions)
	{
		if (Each.Value == 0)
		{
			continue;
		}

		TArray<FCataclysmAffixCandidate> Candidates;
		CandidatesFor(AffixTable, Slot, Each.Key, Stream, Candidates);

		// THE ALL-RESISTANCES FAMILY DOES NOT ROLL ON A TIER 1 DROP, ruled by the project owner on 2026-11-24 (issue
		// #2853); another affix takes the place, as the draw already does for one it cannot use. Taken out AFTER the
		// candidates are built, as `loot.roll_item` takes it out, so their damage types are drawn as before.
		Candidates.RemoveAll([AffixTable, DifficultyTier](const FCataclysmAffixCandidate& Candidate)
		{
			const FCataclysmAffixRow* Row = AffixTable != nullptr
				? AffixTable->FindRow<FCataclysmAffixRow>(Candidate.Affix, TEXT("RollItem"), /*bWarnIfMissing=*/false)
				: nullptr;
			return Row != nullptr && !UCataclysmDropRoll::RollsOnADropAt(*Row, DifficultyTier);
		});

		TArray<FCataclysmAffixCandidate> Drawn;
		if (!DrawWithoutRepeatingAGroup(AffixTable, Candidates, Each.Value,
										Stream, Drawn))
		{
			return false;
		}

		for (const FCataclysmAffixCandidate& Candidate : Drawn)
		{
			FCataclysmRolledAffix Rolled;
			Rolled.Affix = Candidate.Affix;
			// A CHAOTIC FLOOR'S DROP DRAWS ITS TIER EVENLY UP TO THE SAME CAP, and nothing
			// else about the item changes: its base, rarity, affix count and values are
			// drawn exactly as they are anywhere. `Chaos_Chaotic_Loot`.
			Rolled.Tier = bChaoticTiers ? RollChaoticAffixTier(DifficultyTier, Stream)
										: RollAffixTier(AffixTierTable, DifficultyTier, Stream);
			// A HYBRID ROLLS TIERS 3 TO 7 ONLY, since issue #2883 (D6 of the approved
			// proposal): at tier N it grants each half at that half's tier N - 2, and there
			// is no tier below 1. Raised after the draw rather than drawn from a smaller
			// range, so no extra number is taken from the stream and every seeded drop keeps
			// its base, its affixes and their rolls. `loot.roll_item` does the same.
			const FCataclysmAffixRow* Row = AffixTable != nullptr
				? AffixTable->FindRow<FCataclysmAffixRow>(Candidate.Affix, TEXT("RollItem"), /*bWarnIfMissing=*/false)
				: nullptr;
			Rolled.Tier = FMath::Max(Rolled.Tier, UCataclysmItemValues::LowestTierOf(Row));
			Rolled.Roll = Stream.FRand();
			Rolled.DamageTypes = Candidate.DamageTypes;
			OutItem.Affixes.Add(MoveTemp(Rolled));
		}
	}

	// LAST, AFTER THE AFFIXES, AND THE ORDER IS DELIBERATE. Every draw moves
	// the stream on, so rolling this earlier would shift every affix draw that
	// follows it and change what an existing seed produces. Adding it at the
	// end leaves every seeded expectation in the tests describing the same
	// item it described before.
	OutItem.DamageTypes = RollDamageTypes(WeaponSkillTable, *BaseRow,
										  DifficultyTier, Stream);

	// AFTER THE DAMAGE TYPES, FOR THE SAME REASON THEY COME AFTER THE AFFIXES.
	// This was the newest draw when it was added, so it goes on the end.
	//
	// AND AFTER THEM BECAUSE A WEAPON'S SKILL-SPECIFIC ROWS ARE THE SKILLS OF THE DAMAGE TYPES IT CARRIES (issue #2882).
	// A damage type an enchantment adds below, "This weapon has 2-4 damage types", is drawn after this and does not
	// count for this draw.
	const TArray<FCataclysmWeaponCarrying> Favoured =
		FavouredWeaponsFor(Slot, BaseRow->WeaponType, OutItem.DamageTypes, HeldWeapons);
	if (!RollEnchantments(PositiveEnchantmentTable, NegativeEnchantmentTable,
						  Slot, OutItem.EnchantmentCount, Stream,
						  OutItem.Enchantments, /*AlreadyOn=*/nullptr, &Favoured))
	{
		return false;
	}

	// AND LAST OF ALL, THE DAMAGE TYPES AN ENCHANTMENT ADDS: "This weapon has 2-4
	// damage types". Ruled 2026-10-25 (Q-D2 to Q-D6). After the enchantments,
	// because it reads what they drew, and on the end for the reason above: a
	// drop without such a row draws nothing more, so it is today's item.
	const int32 Carried = DamageTypesCarriedBy(OutItem.Enchantments, EnchantmentEffectTable);
	if (Carried > 0)
	{
		TopUpDamageTypes(WeaponSkillTable, *BaseRow, Carried, Stream, OutItem.DamageTypes);
	}

	return true;
}

// ---------------------------------------------------------------------------
// What it is called
// ---------------------------------------------------------------------------

FString UCataclysmItemName::RarityWord(ECataclysmRarity Rarity)
{
	return UCataclysmDropRoll::RowNameFor(Rarity).ToString();
}

FString UCataclysmItemName::WordFor(const UDataTable* AffixTable, FName Affix)
{
	if (!AffixTable)
	{
		return FString();
	}
	const FCataclysmAffixRow* Row = AffixTable->FindRow<FCataclysmAffixRow>(
		Affix, TEXT("UCataclysmItemName::WordFor"), /*bWarnIfMissing=*/false);
	return Row ? Row->NameWord : FString();
}

bool UCataclysmItemName::StrongestSuffix(const FCataclysmItem& Item,
										 const UDataTable* AffixTable,
										 FCataclysmRolledAffix& OutAffix)
{
	bool bFound = false;
	for (const FCataclysmRolledAffix& Rolled : Item.Affixes)
	{
		// A PREFIX IS SKIPPED BY HAVING NO WORD rather than by reading its
		// Position column. The two say the same thing -- the generator refuses
		// a prefix that carries a word -- and asking for the word is asking the
		// question the name actually has.
		if (WordFor(AffixTable, Rolled.Affix).IsEmpty())
		{
			continue;
		}

		// STRICTLY GREATER, so the first of two equals wins and the same item is
		// called the same thing on every run.
		const bool bBetter = !bFound
			|| Rolled.Tier > OutAffix.Tier
			|| (Rolled.Tier == OutAffix.Tier && Rolled.Roll > OutAffix.Roll);
		if (bBetter)
		{
			OutAffix = Rolled;
			bFound = true;
		}
	}
	return bFound;
}

FString UCataclysmItemName::NameOf(const FCataclysmItem& Item,
								   const UDataTable* BaseTable,
								   const UDataTable* AffixTable)
{
	const FCataclysmItemBaseRow* Base = BaseTable
		? BaseTable->FindRow<FCataclysmItemBaseRow>(
			Item.Base, TEXT("UCataclysmItemName::NameOf"),
			/*bWarnIfMissing=*/false)
		: nullptr;
	if (!Base)
	{
		return FString();
	}

	ECataclysmRarity Rarity = ECataclysmRarity::Everyday;
	if (!UCataclysmItemModifiers::RarityOfItem(Item, Rarity))
	{
		// The contents are not any rarity, which means the item is malformed
		// rather than plain: RarityOf accepts eight combinations and rejects
		// every other. Naming it Everyday would hide that.
		return FString();
	}

	const FString Stem = FString::Printf(TEXT("%s %s"),
										 *RarityWord(Rarity), *Base->BaseName);

	FCataclysmRolledAffix Strongest;
	if (!StrongestSuffix(Item, AffixTable, Strongest))
	{
		return Stem;
	}
	return FString::Printf(TEXT("%s of %s"), *Stem,
						   *WordFor(AffixTable, Strongest.Affix));
}
