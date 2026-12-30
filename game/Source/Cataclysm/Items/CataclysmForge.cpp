// Copyright Stephen Dubois. All Rights Reserved.

#include "Items/CataclysmForge.h"

#include "Cataclysm.h"
#include "AbilitySystem/CataclysmWeaponSkills.h"
#include "Data/CataclysmDataRows.h"
#include "Data/CataclysmHeldTable.h"
#include "Empire/CataclysmSeedMix.h"
#include "Engine/DataTable.h"
#include "Items/CataclysmDropRoll.h"
// A gold amount as a player reads it, "2,055 gold", issue #2830.
#include "Items/CataclysmDroppedItem.h"
// A socket's type and a gem's name, issue #46 slice G4.
#include "Items/CataclysmGems.h"
#include "Items/CataclysmWearing.h"
#include "Misc/Crc.h"

const TCHAR* UCataclysmForge::SettingAgentRow = TEXT("Material_Jeweler_s_Setting_Agent");
const TCHAR* UCataclysmForge::OperationsTableAssetPath = TEXT("/Game/Data/DT_ForgeOperations.DT_ForgeOperations");
const TCHAR* UCataclysmForge::UpgradeOperationRow = TEXT("Operation_Upgrade_Item_Level_1_Tier");
const TCHAR* UCataclysmForge::SocketGemOperationRow = TEXT("Operation_Socket_Gem");
const TCHAR* UCataclysmForge::UnsocketGemOperationRow = TEXT("Operation_Unsocket_Gem");
const TCHAR* UCataclysmForge::CombineOperationRow = TEXT("Operation_Combine");
const TCHAR* UCataclysmForge::DismantlingDustRow = TEXT("Material_Dismantling_Dust");
const TCHAR* UCataclysmForge::ShatteredCoreRow = TEXT("Material_Shattered_Core");
const TCHAR* UCataclysmForge::FocusingLensRow = TEXT("Material_Focusing_Lens");
const TCHAR* UCataclysmForge::AddSocketOperationRow = TEXT("Operation_Add_Socket");
const TCHAR* UCataclysmForge::ChangeSocketTypeOperationRow = TEXT("Operation_Change_Socket_Type");
const TCHAR* UCataclysmForge::AetherialShardRow = TEXT("Material_Aetherial_Shard");
const TCHAR* UCataclysmForge::RegretEssenceRow = TEXT("Material_Regret_Essence");
const TCHAR* UCataclysmForge::ImprintOperationRow = TEXT("Operation_Imprint_Enchantment");
const TCHAR* UCataclysmForge::ChosenEnchantmentOperationRow = TEXT("Operation_Chosen_Enchantment");
const TCHAR* UCataclysmForge::ChangeNegativeOperationRow = TEXT("Operation_Change_Enchantment_Negative");
const TCHAR* UCataclysmForge::CorruptedMoteRow = TEXT("Material_Corrupted_Mote");
const TCHAR* UCataclysmForge::PrimalSparkRow = TEXT("Material_Primal_Spark");
const TCHAR* UCataclysmForge::PotencyCrystalRow = TEXT("Material_Potency_Crystal");
const TCHAR* UCataclysmForge::RerollAffixValueOperationRow = TEXT("Operation_Reroll_Affix_Value");
const TCHAR* UCataclysmForge::PerfectRollOperationRow = TEXT("Operation_Perfect_Roll_Attempt");
const TCHAR* UCataclysmForge::UpgradeAffixTierOperationRow = TEXT("Operation_Upgrade_Affix_Tier");
const TCHAR* UCataclysmForge::SchematicFragmentsRow = TEXT("Material_Schematic_Fragments");
const TCHAR* UCataclysmForge::CrystalOfInstabilityRow = TEXT("Material_Crystal_of_Instability");
const TCHAR* UCataclysmForge::DeterministicAffixOperationRow = TEXT("Operation_Deterministic_Affix");
const TCHAR* UCataclysmForge::AffixShiftingOperationRow = TEXT("Operation_Affix_Shifting_Stat_Type");
const TCHAR* UCataclysmForge::ElementalCinderRow = TEXT("Material_Elemental_Cinder");
const TCHAR* UCataclysmForge::SovereignIngotRow = TEXT("Material_Sovereign_Ingot");
const TCHAR* UCataclysmForge::PrismaticCatalystRow = TEXT("Material_Prismatic_Catalyst");
const TCHAR* UCataclysmForge::InfuseRandomDamageTypeOperationRow = TEXT("Operation_Infuse_Random_Damage_Type");
const TCHAR* UCataclysmForge::InfuseSpecificDamageTypeOperationRow = TEXT("Operation_Infuse_Specific_Damage_Type");
const TCHAR* UCataclysmForge::ChangeDamageTypeOperationRow = TEXT("Operation_Change_Damage_Type");
const TCHAR* UCataclysmForge::ChangeBaseOperationRow = TEXT("Operation_Change_Base");
const TCHAR* UCataclysmForge::ChaosStabilizerRow = TEXT("Material_Chaos_Stabilizer");
const TCHAR* UCataclysmForge::TaintedShardRow = TEXT("Material_Tainted_Shard");
const TCHAR* UCataclysmForge::PurifiedEssenceRow = TEXT("Material_Purified_Essence");
const TCHAR* UCataclysmForge::ReduceResidueGainOperationRow = TEXT("Operation_Reduce_CR_Gain_1_Craft");
const TCHAR* UCataclysmForge::AccelerateCraftOperationRow = TEXT("Operation_Accelerate_Craft");
const TCHAR* UCataclysmForge::CleanseOperationRow = TEXT("Operation_CR_Cleanse_Partial");
const TCHAR* UCataclysmForge::CreationWeaponRefusal =
	TEXT("The weapon made at creation keeps the damage type chosen for the character; the forge changes only a type it "
		 "added.");

namespace
{
	/** Whether an affix row may roll on a slot: its comma separated `AllowedSlots`, as `CandidatesFor` reads it. */
	bool ForgeAffixAllowedOn(const FCataclysmAffixRow& Row, const FString& Slot)
	{
		TArray<FString> Allowed;
		Row.AllowedSlots.ParseIntoArray(Allowed, TEXT(","), true);
		for (const FString& Each : Allowed)
		{
			if (Each.TrimStartAndEnd().Equals(Slot, ESearchCase::IgnoreCase))
			{
				return true;
			}
		}
		return false;
	}

	/** A resistance family covering some of the eight damage types, which chooses which when it rolls. */
	bool ForgeChoosesDamageTypes(const FCataclysmAffixRow& Row)
	{
		return Row.AffixKind.Equals(TEXT("Resistance"), ESearchCase::IgnoreCase) && Row.Breadth > 0
			&& Row.Breadth < UCataclysmItemModifiers::DamageTypeNames().Num();
	}

	/** The damage types whose resistance group the item does not hold, in the design's order. */
	TArray<FName> ForgeUnheldDamageTypes(const UDataTable* AffixTable, const FCataclysmAffixRow& Row,
										 const TSet<FString>& Held)
	{
		TArray<FName> Out;
		for (const FName& Type : UCataclysmItemModifiers::DamageTypeNames())
		{
			TSet<FString> Groups;
			UCataclysmDropRoll::GroupsOf(AffixTable, Row, {Type}, Groups);
			if (Groups.Intersect(Held).Num() == 0)
			{
				Out.Add(Type);
			}
		}
		return Out;
	}
}

FName UCataclysmForge::StoneFor(int32 Level)
{
	// THE ROW KEYS OF `game/Data/CraftingMaterials.csv`: a stone is named for the level it takes an item to.
	if (Level < 1 || Level > HighestStone)
	{
		return NAME_None;
	}
	return FName(*FString::Printf(TEXT("Material_Upgrade_Stone_%d"), Level));
}

int32 UCataclysmForge::BaseGoldFor(int32 BaseDays)
{
	return GoldPerCraftDay * FMath::Max(1, BaseDays);
}

int64 UCataclysmForge::GoldFor(int32 BaseGold, float Residue, int32 DifficultyTier)
{
	// THE SHEET'S MULTIPLIER, NOT ROUNDED, on the residue the item carries as the craft begins, as the time penalty
	// reads it. A residue below nothing is read as nothing.
	const double Multiplier = static_cast<double>(FMath::Max(0.0f, Residue)) / ResiduePerGoldStep + 1.0;
	const double Gold = static_cast<double>(BaseGold) * UCataclysmDropRoll::GoldScaleFor(DifficultyTier) * Multiplier;
	return FMath::Max<int64>(1, static_cast<int64>(FMath::RoundToDouble(Gold)));
}

// ---- #47 slice F6a: the forge's gold after the empire tree's forge gold nodes. ----

int32 FCataclysmForgePricing::TierOf(FName Material) const
{
	return MaterialTable != nullptr && !Material.IsNone() ? UCataclysmDropRoll::MaterialTierOf(MaterialTable, Material) : 0;
}

float FCataclysmForgePricing::FactorFor(FName Material) const
{
	return Factors[FMath::Clamp(TierOf(Material), 0, MaxMaterialTier)];
}

int64 FCataclysmForgePricing::Apply(int64 Gold, FName Material) const
{
	const float Multiplier = FactorFor(Material);
	if (Gold <= 0 || Multiplier == 1.0f)
	{
		return Gold;
	}
	return FMath::Max<int64>(1, static_cast<int64>(FMath::RoundToDouble(static_cast<double>(Gold) * Multiplier)));
}

int32 FCataclysmForgePricing::PercentOffFor(FName Material) const
{
	return FMath::RoundToInt((1.0f - FactorFor(Material)) * 100.0f);
}

int32 UCataclysmForge::ForgeUpgradesSeed(const FCataclysmItem& Item, int32 WalkSeedMask, int32 Day)
{
	return AffixCraftSeed(Item, ForgeUpgradesSalt, 0, WalkSeedMask, Day);
}

int32 UCataclysmForge::CombineForgeUpgradesSeed(int32 Rung, int32 WalkSeedMask, int32 Day)
{
	return CataclysmSeedMix::Mix(CataclysmSeedMix::Mix(WalkSeedMask, ForgeUpgradesSalt, Day), Rung, 0);
}

bool UCataclysmForge::ForgeUpgradesTenthOff(float Chance, int32 Seed)
{
	if (Chance <= 0.0f)
	{
		return false;
	}
	FRandomStream Stream(Seed);
	return Stream.GetFraction() < Chance;
}

FString FCataclysmForgeKeeping::NodeFor(FName Material) const
{
	if (Material.IsNone())
	{
		return FString();
	}
	if (bAllReturned)
	{
		return TEXT("Tempting Fate"); // Every material, whatever its tier (N4: it names itself alone).
	}
	const int32 Tier = MaterialTable != nullptr ? UCataclysmDropRoll::MaterialTierOf(MaterialTable, Material) : 0;
	if (Tier <= 0)
	{
		return FString(); // Not a crafting material (N2) or not in the table.
	}
	if (Tier <= UCataclysmForge::MaterialConservationHighestTier)
	{
		return bLowTierKept ? TEXT("Material Conservation") : FString();
	}
	return bRareKept ? TEXT("Resource Management") : FString();
}

TArray<FCataclysmForgeMaterialTake> FCataclysmForgeKeeping::KeptOf(const TArray<FCataclysmForgeMaterialTake>& Materials) const
{
	TArray<FCataclysmForgeMaterialTake> Kept;
	for (const FCataclysmForgeMaterialTake& Take : Materials)
	{
		if (Take.Count > 0 && !NodeFor(Take.Material).IsEmpty())
		{
			Kept.Add(Take); // WHOLE (Q12): a node keeps all of its materials or none.
		}
	}
	return Kept;
}

FString FCataclysmForgeKeeping::KeptPartsOf(const TArray<FCataclysmForgeMaterialTake>& Materials) const
{
	TArray<FString> Parts;
	for (const FCataclysmForgeMaterialTake& Take : KeptOf(Materials))
	{
		const FString Name = UCataclysmDropRoll::MaterialNameOf(MaterialTable, Take.Material);
		Parts.Add(FString::Printf(TEXT("%d %s (%s)"), Take.Count, Name.IsEmpty() ? *Take.Material.ToString() : *Name,
								  *NodeFor(Take.Material)));
	}
	return FString::Join(Parts, TEXT(", "));
}

FCataclysmForgeKeeping UCataclysmForge::KeepingOn(const FCataclysmItem& Item, float LowTierChance, float RareChance,
												  float ReturnAllChance, int32 WalkSeedMask, int32 Day,
												  const UDataTable* MaterialTable)
{
	// EACH ON ITS OWN SEED (Q16), and a chance of nought draws nothing, so a player holding none of the three draws as
	// before this slice.
	const auto Lands = [&Item, WalkSeedMask, Day](float Chance, int32 Salt)
	{
		if (Chance <= 0.0f)
		{
			return false;
		}
		FRandomStream Stream(AffixCraftSeed(Item, Salt, 0, WalkSeedMask, Day));
		return Stream.GetFraction() < Chance;
	};
	FCataclysmForgeKeeping Out;
	Out.MaterialTable = MaterialTable;
	Out.bLowTierKept = Lands(LowTierChance, MaterialConservationSalt);
	Out.bRareKept = Lands(RareChance, ResourceManagementSalt);
	// THE RESIDUE BEFORE THE CRAFT (Q15), MORE THAN 500 (N5).
	Out.bAllReturned = Item.Residue > TemptingFateResidueAbove && Lands(ReturnAllChance, TemptingFateSalt);
	return Out;
}

FString UCataclysmForge::KeptText(const FCataclysmForgeKeeping& Keeping, const TArray<FCataclysmForgeMaterialTake>& Materials)
{
	const FString Parts = Keeping.KeptPartsOf(Materials);
	return Parts.IsEmpty() ? FString() : FString::Printf(TEXT(" The empire tree keeps %s."), *Parts);
}

bool UCataclysmForge::ResidueResetLands(const FCataclysmItem& Item, float ChancePerStep, int32 WalkSeedMask, int32 Day)
{
	// WHOLE STEPS OF THE RESIDUE BEFORE THE CRAFT (C3's whole steps, Q15's "before").
	const float Chance = ChancePerStep * FMath::FloorToFloat(FMath::Max(0.0f, Item.Residue) / MastersTouchResidueStep);
	if (Chance <= 0.0f)
	{
		return false;
	}
	FRandomStream Stream(AffixCraftSeed(Item, MastersTouchSalt, 0, WalkSeedMask, Day));
	return Stream.GetFraction() < Chance;
}

int32 UCataclysmForge::TreeDaysFor(int32 Days, const FCataclysmForgeCosts& Costs)
{
	if (Days <= 0)
	{
		return 0; // A CRAFT OF NO DAY STAYS AT NONE.
	}
	// THE MULTIPLIERS, THEN THE DAYS OFF, THEN ROUNDED (the city upgrade's order), AND AT LEAST ONE DAY.
	const float Taken = static_cast<float>(Days) * FMath::Max(0.0f, Costs.DaysFactor) - FMath::Max(0.0f, Costs.DaysOff);
	return FMath::Max(1, FMath::RoundToInt(Taken));
}

int32 UCataclysmForge::RunDaysFor(int32 ForgeDays)
{
	if (ForgeDays <= 0)
	{
		return 0; // A CRAFT OF NO DAY STAYS AT NONE.
	}
	return FMath::Max(1, FMath::RoundToInt(static_cast<float>(ForgeDays) * ForgeDaysFactor));
}

namespace CataclysmForgeCostsText
{
	/** A residue as the screen says it, as `OptionsQuestion` does: whole when whole, else to one place. */
	FString ResidueWords(float Value)
	{
		return FMath::IsNearlyEqual(Value, FMath::RoundToFloat(Value), 0.01f)
			? FString::Printf(TEXT("%d"), FMath::RoundToInt(Value))
			: FString::Printf(TEXT("%.1f"), Value);
	}

	FString Sentence(float ResidueBefore, float ResidueAfter, float ResidueWithout, bool bReset, int32 Days, int32 DaysWithout)
	{
		TArray<FString> Parts;
		if (!FMath::IsNearlyEqual(ResidueAfter, ResidueWithout, 0.01f))
		{
			Parts.Add(FString::Printf(TEXT("residue %s to %s, not %s"), *ResidueWords(ResidueBefore),
									  *ResidueWords(ResidueAfter), *ResidueWords(ResidueWithout)));
		}
		if (Days != DaysWithout)
		{
			Parts.Add(FString::Printf(TEXT("%d day%s, not %d"), Days, Days == 1 ? TEXT("") : TEXT("s"), DaysWithout));
		}
		if (Parts.IsEmpty())
		{
			return FString();
		}
		return FString::Printf(TEXT(" %s: %s."), bReset ? TEXT("Master's Touch and the empire tree's crafting nodes")
														: TEXT("The empire tree's crafting nodes"),
							   *FString::Join(Parts, TEXT("; ")));
	}
}

FString UCataclysmForge::CostsText(const FCataclysmForgeOptionEffect& Effect, float ResidueBefore)
{
	return CataclysmForgeCostsText::Sentence(ResidueBefore, Effect.ResidueAfter, Effect.OptionsResidueAfter,
											 Effect.bResidueReset, Effect.DaysBeforeTheShards,
											 RunDaysFor(Effect.OptionsDays));
}

FString UCataclysmForge::CleanseCostsText(const FCataclysmForgeCleanse& Plan)
{
	const float Halved = FMath::Max(0.0f, Plan.ResidueBefore) * CleansedResidueShare;
	return CataclysmForgeCostsText::Sentence(Plan.ResidueBefore, Plan.ResidueAfter, Halved, Plan.bResidueReset, Plan.Days,
											 RunDaysFor(Plan.DaysBeforeTheTree));
}

bool FCataclysmForgeRolls::TopTenthLands(int32 Seed) const
{
	if (TopTenthChance <= 0.0f)
	{
		return false;
	}
	// ITS OWN STREAM, from the roll's seed and its salt, so the roll's own draws land where they did before this slice.
	FRandomStream Stream(CataclysmSeedMix::Mix(Seed, UCataclysmForge::PrecisionCraftingSalt, 0));
	return Stream.GetFraction() < TopTenthChance;
}

float FCataclysmForgeRolls::Shape(float Draw, int32 Seed) const
{
	// THE HIGHER OF THE TWO FLOORS (the coordinating session, 2026-11-25), and the draw spread from it up to 1.
	float Low = FMath::Clamp(Floor, 0.0f, 1.0f);
	if (TopTenthLands(Seed))
	{
		Low = FMath::Max(Low, UCataclysmForge::TopTenthFloor);
	}
	return Low + (1.0f - Low) * Draw;
}

namespace CataclysmForgeAffixNodes
{
	/** "a 40%" for a chance, held inside 0 to 100. */
	int32 PercentOf(float Chance)
	{
		return FMath::RoundToInt(FMath::Clamp(Chance, 0.0f, 1.0f) * 100.0f);
	}

	/** Whether a node's draw lands for a craft on `Before`: its chance above nought and a draw on its stream below it. */
	bool Lands(float Chance, FRandomStream& Stream)
	{
		return Chance > 0.0f && Stream.GetFraction() < Chance;
	}

	/**
	 * Rough Draft's affix for `Item`, on `Stream`: a side at random, then one of that side's candidates for the slot
	 * that is of no stat group the item holds, evenly; the other side when the first has none. False when the piece
	 * already has its Rough Draft affix or nothing can be added. Empire tree slices 6 and 7: the affix goes into its
	 * own slot beside the four, so the four's sides and count do not limit it ("5th" names the slot; the coordinating
	 * session, 2026-12-17).
	 */
	bool RoughDraftAffixFor(const FCataclysmItem& Item, FRandomStream& Stream, const UDataTable* AffixTable,
							const UDataTable* BaseTable, FCataclysmAffixCandidate& OutDrawn)
	{
		if (AffixTable == nullptr || Item.HasRoughDraftAffix())
		{
			return false; // ONE ROUGH DRAFT AFFIX A PIECE, in its own slot.
		}
		const FString Slot = UCataclysmForge::SlotOf(Item, BaseTable);
		if (Slot.IsEmpty())
		{
			return false;
		}
		TArray<FString> Sides = { TEXT("prefix"), TEXT("suffix") };
		// A SIDE AT RANDOM, as a drop picks the side of an odd affix (`SplitForADrop`).
		if (Stream.RandRange(0, 1) == 1)
		{
			Sides.Swap(0, 1);
		}
		TSet<FString> Held;
		UCataclysmForge::HeldGroupsOf(Item, AffixTable, Held);
		for (const FString& Side : Sides)
		{
			TArray<FCataclysmAffixCandidate> Candidates;
			UCataclysmDropRoll::CandidatesFor(AffixTable, Slot, Side, Stream, Candidates);
			TArray<FCataclysmAffixCandidate> Open;
			for (const FCataclysmAffixCandidate& Candidate : Candidates)
			{
				const FCataclysmAffixRow* Row = AffixTable->FindRow<FCataclysmAffixRow>(
					Candidate.Affix, TEXT("CataclysmForgeAffixNodes::RoughDraftAffixFor"), /*bWarnIfMissing=*/false);
				if (Row == nullptr)
				{
					continue;
				}
				TSet<FString> Groups;
				UCataclysmDropRoll::GroupsOf(AffixTable, *Row, Candidate.DamageTypes, Groups);
				if (Groups.Intersect(Held).Num() == 0)
				{
					Open.Add(Candidate);
				}
			}
			if (!Open.IsEmpty())
			{
				OutDrawn = Open[Stream.RandRange(0, Open.Num() - 1)];
				return true;
			}
		}
		return false;
	}
}

FCataclysmForgeAffixNodesDone UCataclysmForge::AffixNodesOn(FCataclysmItem& Changed, const FCataclysmItem& Before,
															 const FCataclysmForgeAffixNodes& Nodes, int32 WalkSeedMask,
															 int32 Day, const UDataTable* AffixTable,
															 const UDataTable* BaseTable, int32 DifficultyTier)
{
	FCataclysmForgeAffixNodesDone Done;

	// ROUGH DRAFT FIRST (D1): the piece's Rough Draft affix, in its own slot, at the drop's best tier for the run (D2),
	// its roll a plain draw as a drop's is (empire tree slices 6 and 7). The four affixes, and so the rarity, are
	// untouched.
	{
		const int32 Seed = AffixCraftSeed(Before, RoughDraftSalt, 0, WalkSeedMask, Day);
		FRandomStream Stream(Seed);
		FCataclysmAffixCandidate Drawn;
		if (CataclysmForgeAffixNodes::Lands(Nodes.AddedChance, Stream)
			&& CataclysmForgeAffixNodes::RoughDraftAffixFor(Changed, Stream, AffixTable, BaseTable, Drawn))
		{
			FCataclysmRolledAffix Added;
			Added.Affix = Drawn.Affix;
			// AND A HYBRID AT TIER 3 AT THE LEAST, as a drop's is (issue #2915): a tier 1 run's best is tier 2.
			Added.Tier = FMath::Max(UCataclysmDropRoll::MaxAffixTierOnADrop(DifficultyTier),
									UCataclysmItemValues::LowestTierOf(AffixTable->FindRow<FCataclysmAffixRow>(
										Drawn.Affix, TEXT("UCataclysmForge::AffixNodesOn"), /*bWarnIfMissing=*/false)));
			Added.Roll = Stream.FRand();
			Added.DamageTypes = Drawn.DamageTypes;
			Changed.RoughDraftAffix = Added;
			Done.bRoughDraft = true;
			Done.AddedRow = Added.Affix;
			Done.AddedTier = Added.Tier;
		}
	}

	// THEN APPRENTICE SMITH: one regular affix below tier 7, a tier up, its roll kept as the tier upgrade keeps it.
	{
		FRandomStream Stream(AffixCraftSeed(Before, ApprenticeSmithSalt, 0, WalkSeedMask, Day));
		if (CataclysmForgeAffixNodes::Lands(Nodes.TierRaisedChance, Stream))
		{
			TArray<int32> Below;
			for (int32 Index = 0; Index < Changed.Affixes.Num(); ++Index)
			{
				if (Changed.Affixes[Index].Tier < UCataclysmItemValues::MaxAffixTier)
				{
					Below.Add(Index);
				}
			}
			if (!Below.IsEmpty())
			{
				const int32 Index = Below[Stream.RandRange(0, Below.Num() - 1)];
				Done.Raised = Index;
				Done.RaisedRow = Changed.Affixes[Index].Affix;
				Done.RaisedFromTier = Changed.Affixes[Index].Tier;
				Changed.Affixes[Index].Tier += 1;
			}
		}
	}

	// THEN QUALITY MATERIALS: one regular affix's roll below the top, made the top. NOT ON AN EXALTED PIECE, which reads
	// every affix above its best roll whatever the roll, so the words never claim a change nobody can see.
	{
		FRandomStream Stream(AffixCraftSeed(Before, QualityMaterialsSalt, 0, WalkSeedMask, Day));
		if (!Changed.bExalted && CataclysmForgeAffixNodes::Lands(Nodes.RollMaxedChance, Stream))
		{
			TArray<int32> Below;
			for (int32 Index = 0; Index < Changed.Affixes.Num(); ++Index)
			{
				if (Changed.Affixes[Index].Roll < 1.0f)
				{
					Below.Add(Index);
				}
			}
			if (!Below.IsEmpty())
			{
				const int32 Index = Below[Stream.RandRange(0, Below.Num() - 1)];
				Done.Maxed = Index;
				Done.MaxedRow = Changed.Affixes[Index].Affix;
				Done.MaxedFromRoll = Changed.Affixes[Index].Roll;
				Changed.Affixes[Index].Roll = 1.0f;
			}
		}
	}

	// LAST, EXALTED (empire tree slices 6 and 7): a piece that is not Exalted becomes Exalted, so every affix on it,
	// the Rough Draft affix included, reads its tier's maximum times 1.5 (`UCataclysmItemValues::ExaltedWhole`).
	{
		FRandomStream Stream(AffixCraftSeed(Before, ExaltedSalt, 0, WalkSeedMask, Day));
		if (!Changed.bExalted && CataclysmForgeAffixNodes::Lands(Nodes.ExaltedChance, Stream))
		{
			Changed.bExalted = true;
			Done.bExalted = true;
		}
	}
	return Done;
}

FString UCataclysmForge::AffixNodesChanceText(const FCataclysmForgeAffixNodes& Nodes)
{
	TArray<FString> Parts;
	if (Nodes.AddedChance > 0.0f)
	{
		Parts.Add(FString::Printf(TEXT("a %d%% chance of a Rough Draft affix, which no craft can change"),
								  CataclysmForgeAffixNodes::PercentOf(Nodes.AddedChance)));
	}
	if (Nodes.TierRaisedChance > 0.0f)
	{
		Parts.Add(FString::Printf(TEXT("a %d%% chance one affix rises a tier"),
								  CataclysmForgeAffixNodes::PercentOf(Nodes.TierRaisedChance)));
	}
	if (Nodes.RollMaxedChance > 0.0f)
	{
		Parts.Add(FString::Printf(TEXT("a %d%% chance one affix's roll is made its best"),
								  CataclysmForgeAffixNodes::PercentOf(Nodes.RollMaxedChance)));
	}
	if (Nodes.ExaltedChance > 0.0f)
	{
		Parts.Add(FString::Printf(TEXT("a %d%% chance the piece becomes Exalted"),
								  CataclysmForgeAffixNodes::PercentOf(Nodes.ExaltedChance)));
	}
	if (Parts.IsEmpty())
	{
		return FString();
	}
	return FString::Printf(TEXT(" The empire tree's affix nodes: %s."), *FString::Join(Parts, TEXT("; ")));
}

FString UCataclysmForge::RollsText(const FCataclysmForgeRolls& Rolls)
{
	const int32 Floor = CataclysmForgeAffixNodes::PercentOf(Rolls.Floor);
	const int32 Top = CataclysmForgeAffixNodes::PercentOf(Rolls.TopTenthChance);
	const int32 TopFloor = CataclysmForgeAffixNodes::PercentOf(TopTenthFloor);
	if (Floor > 0 && Top > 0)
	{
		return FString::Printf(TEXT(" Its roll is drawn from %d percent up, with a %d%% chance from %d percent up."),
							   Floor, Top, TopFloor);
	}
	if (Floor > 0)
	{
		return FString::Printf(TEXT(" Its roll is drawn from %d percent up."), Floor);
	}
	if (Top > 0)
	{
		return FString::Printf(TEXT(" Its roll has a %d%% chance to be drawn from %d percent up."), Top, TopFloor);
	}
	return FString();
}

FString UCataclysmForge::AffixNodesDoneText(const FCataclysmForgeAffixNodesDone& Done, const UDataTable* AffixTable)
{
	TArray<FString> Parts;
	if (Done.bRoughDraft)
	{
		Parts.Add(FString::Printf(TEXT("added %s at tier %d as its Rough Draft affix, which no craft can change"),
								  *AffixNameOf(Done.AddedRow, AffixTable), Done.AddedTier));
	}
	if (Done.Raised != INDEX_NONE)
	{
		Parts.Add(FString::Printf(TEXT("raised %s from tier %d to tier %d"), *AffixNameOf(Done.RaisedRow, AffixTable),
								  Done.RaisedFromTier, Done.RaisedFromTier + 1));
	}
	if (Done.Maxed != INDEX_NONE)
	{
		Parts.Add(FString::Printf(TEXT("made %s's roll its best, %d to 100 percent"),
								  *AffixNameOf(Done.MaxedRow, AffixTable), RollPercent(Done.MaxedFromRoll)));
	}
	if (Done.bExalted)
	{
		Parts.Add(FString::Printf(TEXT("made the piece Exalted, every affix %d%% above its maximum"),
								  UCataclysmItemValues::ExaltedPercentAbove));
	}
	return FString::Join(Parts, TEXT("; "));
}

FString UCataclysmForge::DiscountText(const FCataclysmForgePricing& Pricing, FName Material)
{
	const int32 Off = Pricing.PercentOffFor(Material);
	if (Off <= 0)
	{
		return FString();
	}
	return FString::Printf(TEXT(" The empire tree's forge nodes take %d%% off its gold.%s"), Off,
						   Pricing.bTenthOff ? TEXT(" Forge Upgrades' tenth is in it.") : TEXT(""));
}

int64 UCataclysmForge::CombineGoldFor(int32 Rung, int32 DifficultyTier)
{
	// DOUBLED FOR EACH RUNG, as each rung is two of the one below; held inside the eight rarities and ten stones.
	const double AtTheRung = static_cast<double>(BaseGoldOf(CombineOperationRow, CombineGoldAtTheLowestRung))
		* FMath::Pow(2.0, FMath::Clamp(Rung, 0, 9));
	return FMath::Max<int64>(
		1, static_cast<int64>(FMath::RoundToDouble(AtTheRung * UCataclysmDropRoll::GoldScaleFor(DifficultyTier))));
}

const UDataTable* UCataclysmForge::LoadOperationsTable()
{
	const UDataTable* Table = CataclysmHeldTable::Load(OperationsTableAssetPath);
	if (Table == nullptr)
	{
		UE_LOG(LogCataclysm, Error,
			   TEXT("Could not load %s. It is produced by tools/generate_datatable_assets.py from game/Data/"
					"ForgeOperations.csv, which tools/generate_datatables.py produces from the Crafting sheet's "
					"operations table in docs/All_Things_Cataclysm.xlsx."),
			   OperationsTableAssetPath);
	}
	return Table;
}

int32 UCataclysmForge::BaseGoldOf(const TCHAR* Operation, int32 IfMissing)
{
	const UDataTable* Table = LoadOperationsTable();
	const FCataclysmForgeOperationRow* Row = Table != nullptr
		? Table->FindRow<FCataclysmForgeOperationRow>(FName(Operation), TEXT("UCataclysmForge::BaseGoldOf"),
													  /*bWarnIfMissing=*/false)
		: nullptr;
	if (Row == nullptr)
	{
		UE_LOG(LogCataclysm, Error, TEXT("The forge's operations table has no row %s, so it costs %d gold, the constant the "
									"sheet's figure mirrors."),
			   Operation, IfMissing);
		return IfMissing;
	}
	return FMath::RoundToInt(Row->BaseGold);
}

FString UCataclysmForge::GoldRefusal(const FString& What, int64 Gold, int64 Held)
{
	return FString::Printf(TEXT("%s takes %s; %s held."), *What, *ACataclysmDroppedItem::GoldName(Gold),
						   *ACataclysmDroppedItem::GoldName(FMath::Max<int64>(0, Held)));
}

FCataclysmForgeUpgrade UCataclysmForge::UpgradeOf(const FCataclysmItem& Item, int32 StonesOfTheNextLevelHeld,
												  int32 DifficultyTier, int64 GoldHeld,
	const FCataclysmForgePricing& Pricing)
{
	FCataclysmForgeUpgrade Out;
	Out.FromLevel = Item.GearLevel;
	Out.ToLevel = Item.GearLevel + 1;
	Out.StonesHeld = FMath::Max(0, StonesOfTheNextLevelHeld);
	Out.ResidueBefore = Item.Residue;
	Out.GoldHeld = FMath::Max<int64>(0, GoldHeld);

	if (Item.Base.IsNone())
	{
		Out.Refusal = TEXT("There is nothing there to upgrade.");
		return Out;
	}

	// SEQUENTIAL, AND +10 IS THE TOP: "Upgrades are sequential -- you cannot skip levels".
	if (Item.GearLevel >= UCataclysmItemValues::MaxGearLevel)
	{
		Out.ToLevel = Item.GearLevel;
		Out.Refusal = FString::Printf(TEXT("This is +%d, the highest an item can be raised to."), Item.GearLevel);
		return Out;
	}

	Out.Stone = StoneFor(Out.ToLevel);
	Out.StonesNeeded = StonesPerUpgrade;
	Out.ResidueAfter = Item.Residue + ResiduePerLevel;
	// THE LEVEL IT REACHES IN BASE DAYS, AND ITS GOLD BY THEM: the owner's ruling of 2026-11-21 and #2830.
	Out.Days = DaysFor(Item.Residue, Out.ToLevel);
	// THE SHEET'S BASE GOLD FOR A LEVEL, ONCE FOR EACH LEVEL REACHED, as its days are "per tier".
	Out.Gold = GoldFor(BaseGoldOf(UpgradeOperationRow, GoldPerCraftDay) * Out.ToLevel, Item.Residue, DifficultyTier);
	Out.Gold = Pricing.Apply(Out.Gold, Out.Stone); // #47 slice F6a: the empire tree's forge gold nodes.

	if (Out.StonesHeld < Out.StonesNeeded)
	{
		Out.Refusal = FString::Printf(TEXT("Raising it to +%d takes two +%d upgrade stones; %d held."), Out.ToLevel,
									  Out.ToLevel, Out.StonesHeld);
		return Out;
	}
	if (Out.GoldHeld < Out.Gold)
	{
		Out.Refusal = GoldRefusal(FString::Printf(TEXT("Raising it to +%d"), Out.ToLevel), Out.Gold, Out.GoldHeld);
		return Out;
	}

	Out.bPossible = true;
	return Out;
}

FCataclysmForgeCombine UCataclysmForge::CombineOf(int32 Level, int32 StonesOfThisLevelHeld, int32 DifficultyTier,
												  int64 GoldHeld,
	const FCataclysmForgePricing& Pricing)
{
	FCataclysmForgeCombine Out;
	Out.FromLevel = Level;
	Out.IntoLevel = Level + 1;
	Out.StonesHeld = FMath::Max(0, StonesOfThisLevelHeld);
	Out.StonesNeeded = StonesPerCombine;
	Out.GoldHeld = FMath::Max<int64>(0, GoldHeld);

	if (Level < 1 || Level >= HighestStone)
	{
		Out.Refusal = Level == HighestStone
			? FString::Printf(TEXT("A +%d stone is the highest; there is none above it to make."), HighestStone)
			: FString::Printf(TEXT("There is no +%d upgrade stone."), Level);
		return Out;
	}

	Out.From = StoneFor(Level);
	Out.Into = StoneFor(Level + 1);
	// A +1 STONE IS THE LOWEST RUNG (#2830).
	Out.Gold = CombineGoldFor(Level - 1, DifficultyTier);
	Out.Gold = Pricing.Apply(Out.Gold, Out.From); // #47 slice F6a: the empire tree's forge gold nodes.
	if (Out.StonesHeld < Out.StonesNeeded)
	{
		Out.Refusal = FString::Printf(TEXT("Combining takes two +%d upgrade stones; %d held."), Level, Out.StonesHeld);
		return Out;
	}
	if (Out.GoldHeld < Out.Gold)
	{
		Out.Refusal = GoldRefusal(FString::Printf(TEXT("Combining two +%d upgrade stones"), Level), Out.Gold,
								  Out.GoldHeld);
		return Out;
	}

	Out.bPossible = true;
	return Out;
}

FCataclysmForgeGemCombine UCataclysmForge::GemCombineOf(FName Gem, ECataclysmRarity Rarity, int32 HeldOfThis,
														int32 DifficultyTier, int64 GoldHeld,
	const FCataclysmForgePricing& Pricing)
{
	FCataclysmForgeGemCombine Out;
	Out.Gem = Gem;
	Out.From = Rarity;
	Out.Into = Rarity;
	Out.GemsHeld = FMath::Max(0, HeldOfThis);
	Out.GemsNeeded = GemsPerCombine;
	Out.GoldHeld = FMath::Max<int64>(0, GoldHeld);

	if (Gem.IsNone())
	{
		Out.Refusal = TEXT("There is no gem to combine.");
		return Out;
	}
	const FString Name = UCataclysmGems::NameOf(Gem);
	if (Rarity == ECataclysmRarity::Cataclysmic)
	{
		Out.Refusal = TEXT("A Cataclysmic gem is the highest; there is none above it to make.");
		return Out;
	}

	Out.Into = static_cast<ECataclysmRarity>(static_cast<uint8>(Rarity) + 1);
	// THE STONE COMBINE'S GOLD, AT THE RARITY'S RUNG: an Everyday gem is the lowest (#2830).
	Out.Gold = CombineGoldFor(static_cast<int32>(Rarity), DifficultyTier);
	Out.Gold = Pricing.Apply(Out.Gold, NAME_None); // #47 slice F6a: the empire tree's forge gold nodes.
	if (Out.GemsHeld < Out.GemsNeeded)
	{
		Out.Refusal = FString::Printf(TEXT("Combining takes two %s (%s); %d held."), *Name,
									  *UCataclysmGems::RarityName(Rarity), Out.GemsHeld);
		return Out;
	}
	if (Out.GoldHeld < Out.Gold)
	{
		Out.Refusal = GoldRefusal(FString::Printf(TEXT("Combining two %s (%s)"), *Name,
												  *UCataclysmGems::RarityName(Rarity)),
								  Out.Gold, Out.GoldHeld);
		return Out;
	}

	Out.bPossible = true;
	return Out;
}

FString UCataclysmForge::UpgradeQuestion(const FCataclysmForgeUpgrade& Upgrade)
{
	return FString::Printf(TEXT("Press again to upgrade to +%d: two +%d stones, %s, residue %d to %d, %d day%s of the run."),
						   Upgrade.ToLevel, Upgrade.ToLevel, *ACataclysmDroppedItem::GoldName(Upgrade.Gold),
						   FMath::RoundToInt(Upgrade.ResidueBefore), FMath::RoundToInt(Upgrade.ResidueAfter),
						   RunDaysFor(Upgrade.Days), RunDaysFor(Upgrade.Days) == 1 ? TEXT("") : TEXT("s"));
}

FString UCataclysmForge::ThresholdQuestion(const FString& ItemName, float WornResidueAfter, float Threshold)
{
	// THE EQUIP'S WORDS, with the verb of this action, and its consequence in the design's words
	// (`UCataclysmWearing::ThresholdConsequence`).
	return FString::Printf(
		TEXT("Upgrading %s brings your Worn Residue to %d, past this tier's Consumption Threshold of %d. %s"),
		ItemName.IsEmpty() ? TEXT("this") : *ItemName, FMath::RoundToInt(WornResidueAfter),
		FMath::RoundToInt(Threshold), UCataclysmWearing::ThresholdConsequence);
}

int32 UCataclysmForge::DaysFor(float Residue, int32 BaseDays)
{
	return BaseDays + FMath::FloorToInt(FMath::Max(0.0f, Residue) / ResiduePerPenaltyDay);
}

FCataclysmForgeSocketing UCataclysmForge::SocketGemOf(const FCataclysmItem& Item, int32 Socket, FName Gem,
													  ECataclysmRarity Rarity, const FString& GemType, int32 GemsHeld,
													  int32 AgentsHeld, int32 DifficultyTier, int64 GoldHeld,
	const FCataclysmForgePricing& Pricing)
{
	FCataclysmForgeSocketing Out;
	Out.Socket = Socket;
	Out.Gem = Gem;
	Out.Rarity = Rarity;
	Out.Material = FName(SettingAgentRow);
	Out.MaterialHeld = FMath::Max(0, AgentsHeld);
	Out.ResidueBefore = Item.Residue;
	Out.ResidueAfter = Item.Residue + SocketGemResidue;
	Out.Days = DaysFor(Item.Residue, SocketGemBaseDays);
	Out.Gold = GoldFor(BaseGoldOf(SocketGemOperationRow, BaseGoldFor(SocketGemBaseDays)), Item.Residue, DifficultyTier);
	Out.Gold = Pricing.Apply(Out.Gold, Out.Material); // #47 slice F6a: the empire tree's forge gold nodes.
	Out.GoldHeld = FMath::Max<int64>(0, GoldHeld);

	if (Item.Base.IsNone())
	{
		Out.Refusal = TEXT("There is nothing there to socket.");
		return Out;
	}
	if (!Item.Sockets.IsValidIndex(Socket))
	{
		Out.Refusal = FString::Printf(TEXT("That piece has no socket %d."), Socket + 1);
		return Out;
	}
	const FCataclysmSocket& Into = Item.Sockets[Socket];
	Out.SocketType = Into.Type;
	if (!Into.Gem.IsNone())
	{
		Out.Refusal = FString::Printf(TEXT("That socket already holds %s; unsocket it first."),
									  *UCataclysmGems::NameOf(Into.Gem));
		return Out;
	}
	if (Gem.IsNone() || GemsHeld <= 0)
	{
		Out.Refusal = FString::Printf(TEXT("No %s (%s) is carried."), *UCataclysmGems::NameOf(Gem),
									  *UCataclysmGems::RarityName(Rarity));
		return Out;
	}
	// A GEM FITS A SOCKET OF ITS OWN TYPE, OR ONE FOR ANY GEM. Ruled 2026-11-21. OR ANY SOCKET OF A PIECE WHOSE
	// ENCHANTMENT SAYS ITS SOCKETS FIT ANY GEM TYPE, read off the piece now and never written into the socket (slice G10,
	// Q1 of 2026-11-22). The refusal below still names the socket's own type, which the enchantment does not change.
	if (!UCataclysmGems::GemFitsIn(Item, Socket, GemType, UCataclysmItemModifiers::LoadEnchantmentEffectTable()))
	{
		// "AN" BEFORE A VOWEL SOUND: an Attack gem, a Defense socket, a Utility socket.
		const auto Article = [](const FString& Word)
		{
			return Word.StartsWith(TEXT("A")) || Word.StartsWith(TEXT("E")) || Word.StartsWith(TEXT("I"))
					|| Word.StartsWith(TEXT("O"))
				? TEXT("an")
				: TEXT("a");
		};
		// NOT NAMED `Gem`, which is this function's parameter: hiding it is an error in this build (C4457).
		const FString GemTypeWord = GemType.TrimStartAndEnd();
		const FString Type = UCataclysmGems::SocketTypeName(Into.Type);
		Out.Refusal = FString::Printf(TEXT("%s %s gem does not fit %s %s socket."),
									  FCString::Strcmp(Article(GemTypeWord), TEXT("an")) == 0 ? TEXT("An") : TEXT("A"),
									  *GemTypeWord, Article(Type), *Type);
		return Out;
	}
	if (Out.MaterialHeld < 1)
	{
		Out.Refusal = TEXT("Socketing a gem takes a Jeweler's Setting Agent; 0 held.");
		return Out;
	}
	if (Out.GoldHeld < Out.Gold)
	{
		Out.Refusal = GoldRefusal(TEXT("Socketing a gem"), Out.Gold, Out.GoldHeld);
		return Out;
	}
	Out.bPossible = true;
	return Out;
}

FCataclysmForgeSocketing UCataclysmForge::UnsocketGemOf(const FCataclysmItem& Item, int32 Socket, int32 DustHeld,
														bool bRoomForTheGem, int32 DifficultyTier, int64 GoldHeld,
	const FCataclysmForgePricing& Pricing)
{
	FCataclysmForgeSocketing Out;
	Out.bUnsocket = true;
	Out.Socket = Socket;
	Out.Material = FName(DismantlingDustRow);
	Out.MaterialHeld = FMath::Max(0, DustHeld);
	Out.ResidueBefore = Item.Residue;
	Out.ResidueAfter = Item.Residue + UnsocketGemResidue;
	Out.Days = DaysFor(Item.Residue, UnsocketGemBaseDays);
	Out.Gold = GoldFor(BaseGoldOf(UnsocketGemOperationRow, BaseGoldFor(UnsocketGemBaseDays)), Item.Residue,
					   DifficultyTier);
	Out.Gold = Pricing.Apply(Out.Gold, Out.Material); // #47 slice F6a: the empire tree's forge gold nodes.
	Out.GoldHeld = FMath::Max<int64>(0, GoldHeld);

	if (Item.Base.IsNone())
	{
		Out.Refusal = TEXT("There is nothing there to unsocket.");
		return Out;
	}
	if (!Item.Sockets.IsValidIndex(Socket))
	{
		Out.Refusal = FString::Printf(TEXT("That piece has no socket %d."), Socket + 1);
		return Out;
	}
	const FCataclysmSocket& From = Item.Sockets[Socket];
	Out.SocketType = From.Type;
	Out.Gem = From.Gem;
	Out.Rarity = From.GemRarity;
	if (From.Gem.IsNone())
	{
		Out.Refusal = TEXT("That socket holds no gem.");
		return Out;
	}
	// NO FREE REMOVAL: only Dismantling Dust takes a gem out, and it comes back whole. Ruled 2026-11-21.
	if (Out.MaterialHeld < 1)
	{
		Out.Refusal = TEXT("Unsocketing a gem takes Dismantling Dust; 0 held.");
		return Out;
	}
	if (!bRoomForTheGem)
	{
		Out.Refusal = TEXT("The bag has no free cell for the gem.");
		return Out;
	}
	if (Out.GoldHeld < Out.Gold)
	{
		Out.Refusal = GoldRefusal(TEXT("Unsocketing a gem"), Out.Gold, Out.GoldHeld);
		return Out;
	}
	Out.bPossible = true;
	return Out;
}

FString UCataclysmForge::SocketingQuestion(const FCataclysmForgeSocketing& Plan)
{
	const FString Gem = FString::Printf(TEXT("%s (%s)"), *UCataclysmGems::NameOf(Plan.Gem),
										*UCataclysmGems::RarityName(Plan.Rarity));
	const FString Cost = FString::Printf(TEXT("%s, residue %d to %d, %d day%s of the run"),
										 *ACataclysmDroppedItem::GoldName(Plan.Gold), FMath::RoundToInt(Plan.ResidueBefore),
										 FMath::RoundToInt(Plan.ResidueAfter), RunDaysFor(Plan.Days),
										 RunDaysFor(Plan.Days) == 1 ? TEXT("") : TEXT("s"));
	if (Plan.bUnsocket)
	{
		return FString::Printf(TEXT("Press again to unsocket %s: one Dismantling Dust, %s; the gem goes back to the bag."),
							   *Gem, *Cost);
	}
	const FString Into = Plan.SocketType == ECataclysmSocketType::Any
		? FString(TEXT("the socket for any gem"))
		: FString::Printf(TEXT("the %s socket"), *UCataclysmGems::SocketTypeName(Plan.SocketType));
	return FString::Printf(TEXT("Press again to socket %s into %s: one Jeweler's Setting Agent, %s."), *Gem, *Into,
						   *Cost);
}

FCataclysmForgeSocketWork UCataclysmForge::AddSocketOf(const FCataclysmItem& Item, int32 MaxSockets, int32 CoresHeld,
														int32 DifficultyTier, int64 GoldHeld,
	const FCataclysmForgePricing& Pricing)
{
	FCataclysmForgeSocketWork Out;
	Out.bAdd = true;
	Out.Socket = Item.Sockets.Num();
	Out.MaxSockets = MaxSockets;
	Out.Material = FName(ShatteredCoreRow);
	Out.MaterialHeld = FMath::Max(0, CoresHeld);
	Out.ResidueBefore = Item.Residue;
	Out.ResidueAfter = Item.Residue + AddSocketResidue;
	Out.Days = DaysFor(Item.Residue, AddSocketBaseDays);
	Out.Gold = GoldFor(BaseGoldOf(AddSocketOperationRow, BaseGoldFor(AddSocketBaseDays)), Item.Residue, DifficultyTier);
	Out.Gold = Pricing.Apply(Out.Gold, Out.Material); // #47 slice F6a: the empire tree's forge gold nodes.
	Out.GoldHeld = FMath::Max<int64>(0, GoldHeld);

	if (Item.Base.IsNone())
	{
		Out.Refusal = TEXT("There is nothing there to add a socket to.");
		return Out;
	}
	if (MaxSockets < 0)
	{
		Out.Refusal = TEXT("How many sockets that piece can take is not known.");
		return Out;
	}
	// THE SLOT'S MAXIMUM, `game/Data/ItemSockets.csv`: the design's table "is a MAXIMUM". Ruled 2026-11-22 (Q3).
	if (Item.Sockets.Num() >= MaxSockets)
	{
		Out.Refusal = FString::Printf(TEXT("That piece holds its most sockets, %d."), MaxSockets);
		return Out;
	}
	if (Out.MaterialHeld < 1)
	{
		Out.Refusal = TEXT("Adding a socket takes a Shattered Core; 0 held.");
		return Out;
	}
	if (Out.GoldHeld < Out.Gold)
	{
		Out.Refusal = GoldRefusal(TEXT("Adding a socket"), Out.Gold, Out.GoldHeld);
		return Out;
	}
	Out.bPossible = true;
	return Out;
}

FCataclysmForgeSocketWork UCataclysmForge::ChangeSocketTypeOf(const FCataclysmItem& Item, int32 Socket,
															   ECataclysmSocketType NewType, int32 LensesHeld,
															   int32 DifficultyTier, int64 GoldHeld,
	const FCataclysmForgePricing& Pricing)
{
	FCataclysmForgeSocketWork Out;
	Out.Socket = Socket;
	Out.ToType = NewType;
	Out.Material = FName(FocusingLensRow);
	Out.MaterialHeld = FMath::Max(0, LensesHeld);
	Out.ResidueBefore = Item.Residue;
	Out.ResidueAfter = Item.Residue + ChangeSocketTypeResidue;
	Out.Days = DaysFor(Item.Residue, ChangeSocketTypeBaseDays);
	Out.Gold = GoldFor(BaseGoldOf(ChangeSocketTypeOperationRow, BaseGoldFor(ChangeSocketTypeBaseDays)), Item.Residue,
					   DifficultyTier);
	Out.Gold = Pricing.Apply(Out.Gold, Out.Material); // #47 slice F6a: the empire tree's forge gold nodes.
	Out.GoldHeld = FMath::Max<int64>(0, GoldHeld);

	if (Item.Base.IsNone())
	{
		Out.Refusal = TEXT("There is nothing there to change.");
		return Out;
	}
	if (!Item.Sockets.IsValidIndex(Socket))
	{
		Out.Refusal = FString::Printf(TEXT("That piece has no socket %d."), Socket + 1);
		return Out;
	}
	const FCataclysmSocket& Changed = Item.Sockets[Socket];
	Out.FromType = Changed.Type;
	// A SOCKET FOR ANY GEM IS NOT CHANGED: it fits every gem, so a change could only narrow it. Ruled 2026-11-22 (Q5).
	if (Changed.Type == ECataclysmSocketType::Any)
	{
		Out.Refusal = TEXT("That socket fits any gem already.");
		return Out;
	}
	// NO FREE REMOVAL: a gem comes out only with Dismantling Dust. Ruled 2026-11-22 (Q4).
	if (!Changed.Gem.IsNone())
	{
		Out.Refusal = TEXT("Unsocket the gem first.");
		return Out;
	}
	if (NewType == ECataclysmSocketType::Any)
	{
		Out.Refusal = TEXT("A socket can be made Attack, Defense or Utility, not one for any gem.");
		return Out;
	}
	if (NewType == Changed.Type)
	{
		Out.Refusal = FString::Printf(TEXT("That socket is a %s socket already."), *UCataclysmGems::SocketTypeName(NewType));
		return Out;
	}
	if (Out.MaterialHeld < 1)
	{
		Out.Refusal = TEXT("Changing a socket's type takes a Focusing Lens; 0 held.");
		return Out;
	}
	if (Out.GoldHeld < Out.Gold)
	{
		Out.Refusal = GoldRefusal(TEXT("Changing a socket's type"), Out.Gold, Out.GoldHeld);
		return Out;
	}
	Out.bPossible = true;
	return Out;
}

FString UCataclysmForge::ItemSeedText(const FCataclysmItem& Item)
{
	const auto Names = [](const TArray<FName>& List)
	{
		TArray<FString> Words;
		for (const FName& Each : List)
		{
			Words.Add(Each.ToString());
		}
		return FString::Join(Words, TEXT("+"));
	};
	TArray<FString> Affixes;
	for (const FCataclysmRolledAffix& Affix : Item.Affixes)
	{
		Affixes.Add(FString::Printf(TEXT("%s,%d,%.6f,%s"), *Affix.Affix.ToString(), Affix.Tier,
									static_cast<double>(Affix.Roll), *Names(Affix.DamageTypes)));
	}
	TArray<FString> Enchantments;
	for (const FCataclysmRolledEnchantment& Enchantment : Item.Enchantments)
	{
		Enchantments.Add(FString::Printf(TEXT("%s,%s,%.6f,%.6f"), *Enchantment.Positive.ToString(),
										 *Enchantment.Negative.ToString(), static_cast<double>(Enchantment.PositiveRoll),
										 static_cast<double>(Enchantment.NegativeRoll)));
	}
	TArray<FString> Sockets;
	for (const FCataclysmSocket& Socket : Item.Sockets)
	{
		Sockets.Add(FString::Printf(TEXT("%s,%s,%d"), *UCataclysmGems::SocketTypeName(Socket.Type),
									*Socket.Gem.ToString(), static_cast<int32>(Socket.GemRarity)));
	}
	const FString Text = FString::Printf(
		TEXT("Base=%s;Level=%d;Types=%s;Affixes=%s;Enchantments=%d:%s;Sockets=%s;Residue=%.6f;Kills=%d;Made=%d"),
		*Item.Base.ToString(), Item.GearLevel, *Names(Item.DamageTypes), *FString::Join(Affixes, TEXT("|")),
		Item.EnchantmentCount, *FString::Join(Enchantments, TEXT("|")), *FString::Join(Sockets, TEXT("|")),
		static_cast<double>(Item.Residue), Item.Kills, Item.bMadeAtCreation ? 1 : 0);
	// WHERE IT ARRIVED (#2848, slice S2), WRITTEN ONLY WHEN KNOWN: an item holding the two fields' defaults, -1 and 0,
	// writes the text it wrote before they existed, so no seed a test pins moves, and two dropped items that differ only
	// in them still draw apart.
	FString Out = Item.GearLevelAtDrop == -1 && Item.TierAtDrop == 0
		? Text
		: Text + FString::Printf(TEXT(";AtDrop=%d:%d"), Item.GearLevelAtDrop, Item.TierAtDrop);
	// THE ROUGH DRAFT AFFIX AND THE EXALTED MARK (empire tree slices 6 and 7), WRITTEN ONLY WHEN SET, by the same rule:
	// an item with neither writes the text it wrote before they existed.
	if (Item.HasRoughDraftAffix())
	{
		const FCataclysmRolledAffix& Rough = Item.RoughDraftAffix;
		Out += FString::Printf(TEXT(";Rough=%s,%d,%.6f,%s"), *Rough.Affix.ToString(), Rough.Tier,
							   static_cast<double>(Rough.Roll), *Names(Rough.DamageTypes));
	}
	if (Item.bExalted)
	{
		Out += TEXT(";Exalted=1");
	}
	return Out;
}

int32 UCataclysmForge::AddedSocketSeed(const FCataclysmItem& Item, int32 WalkSeedMask, int32 Day)
{
	// TWO MIXES, so all four inputs go in: the run's mask, the salt and the day; then the item's text and its count.
	const int32 OfTheRunAndDay = CataclysmSeedMix::Mix(WalkSeedMask, AddedSocketSalt, Day);
	const uint32 Crc = FCrc::StrCrc32(*ItemSeedText(Item));
	return CataclysmSeedMix::Mix(OfTheRunAndDay, static_cast<int32>(Crc), Item.Sockets.Num());
}

ECataclysmSocketType UCataclysmForge::AddedSocketType(const FCataclysmItem& Item, int32 WalkSeedMask, int32 Day)
{
	FRandomStream Stream(AddedSocketSeed(Item, WalkSeedMask, Day));
	return UCataclysmGems::RollSocketType(Stream);
}

FString UCataclysmForge::SocketWorkQuestion(const FCataclysmForgeSocketWork& Plan)
{
	const FString Cost = FString::Printf(TEXT("%s, residue %d to %d, %d day%s of the run"),
										 *ACataclysmDroppedItem::GoldName(Plan.Gold), FMath::RoundToInt(Plan.ResidueBefore),
										 FMath::RoundToInt(Plan.ResidueAfter), RunDaysFor(Plan.Days),
										 RunDaysFor(Plan.Days) == 1 ? TEXT("") : TEXT("s"));
	if (Plan.bAdd)
	{
		return FString::Printf(TEXT("Press again to add a socket: one Shattered Core, %s; its type is rolled."), *Cost);
	}
	return FString::Printf(TEXT("Press again to make socket %d a %s socket: one Focusing Lens, %s."), Plan.Socket + 1,
						   *UCataclysmGems::SocketTypeName(Plan.ToType), *Cost);
}

FName UCataclysmForge::MaterialFor(ECataclysmForgeAffixCraft Craft)
{
	switch (Craft)
	{
	case ECataclysmForgeAffixCraft::PerfectRoll:	return FName(PrimalSparkRow);
	case ECataclysmForgeAffixCraft::UpgradeTier:	return FName(PotencyCrystalRow);
	case ECataclysmForgeAffixCraft::RerollValue:
	default:										return FName(CorruptedMoteRow);
	}
}

FCataclysmForgeAffixWork UCataclysmForge::AffixWorkOf(const FCataclysmItem& Item, ECataclysmForgeAffixCraft Craft,
													   int32 Affix, int32 MaterialHeld, int32 DifficultyTier,
													   int64 GoldHeld,
	const FCataclysmForgePricing& Pricing, int32 KnownTier)
{
	FCataclysmForgeAffixWork Out;
	Out.Craft = Craft;
	Out.Affix = Affix;
	Out.Material = MaterialFor(Craft);
	Out.MaterialHeld = FMath::Max(0, MaterialHeld);
	Out.ResidueBefore = Item.Residue;
	Out.GoldHeld = FMath::Max<int64>(0, GoldHeld);

	if (Item.Base.IsNone())
	{
		Out.Refusal = TEXT("There is nothing there to craft.");
		return Out;
	}
	if (!Item.Affixes.IsValidIndex(Affix))
	{
		Out.Refusal = FString::Printf(TEXT("That piece has no affix %d."), Affix + 1);
		return Out;
	}
	const FCataclysmRolledAffix& Rolled = Item.Affixes[Affix];
	Out.AffixRow = Rolled.Affix;
	Out.FromTier = Rolled.Tier;
	Out.ToTier = Rolled.Tier;
	Out.FromRoll = Rolled.Roll;
	Out.ToRoll = Rolled.Roll;

	// EACH CRAFT'S ROW: its residue, its base days and its Base Gold, falling back on the constant the sheet's figure
	// mirrors. An upgrade's residue is the affix's tier before it, "10 CR*(Current affix tier)", and its Base Gold the
	// sheet's flat 250 (Q13). ITS DAYS ARE THE TIER IT REACHES (crafting slice 3, issue #2919, the coordinating session's
	// answer to the owner on 2026-12-16): 1 + 2 + ... + 7 = 28 base days for one affix from nothing to tier 7, the shape
	// of the item level's 55.
	float Added = 0.0f;
	int32 BaseDays = 0;
	int32 BaseGold = 0;
	FString Doing;
	switch (Craft)
	{
	case ECataclysmForgeAffixCraft::PerfectRoll:
		Added = PerfectRollResidue;
		BaseDays = PerfectRollBaseDays;
		BaseGold = BaseGoldOf(PerfectRollOperationRow, BaseGoldFor(PerfectRollBaseDays));
		Doing = TEXT("Perfecting an affix's roll");
		Out.ToRoll = 1.0f;
		break;
	case ECataclysmForgeAffixCraft::UpgradeTier:
		Added = UpgradeAffixTierResiduePerTier * static_cast<float>(Rolled.Tier);
		BaseDays = Rolled.Tier + 1;
		BaseGold = BaseGoldOf(UpgradeAffixTierOperationRow, GoldPerCraftDay);
		Doing = TEXT("Raising an affix's tier");
		Out.ToTier = Rolled.Tier + 1;
		break;
	case ECataclysmForgeAffixCraft::RerollValue:
	default:
		Added = RerollAffixValueResidue;
		BaseDays = RerollAffixValueBaseDays;
		BaseGold = BaseGoldOf(RerollAffixValueOperationRow, BaseGoldFor(RerollAffixValueBaseDays));
		Doing = TEXT("Rerolling an affix's value");
		break;
	}
	Out.ResidueAfter = Item.Residue + Added;
	Out.Days = DaysFor(Item.Residue, BaseDays);
	Out.Gold = GoldFor(BaseGold, Item.Residue, DifficultyTier);
	Out.Gold = Pricing.Apply(Out.Gold, Out.Material); // #47 slice F6a: the empire tree's forge gold nodes.

	// AN EXALTED PIECE READS EVERY AFFIX AT ITS TIER'S MAXIMUM TIMES 1.5 WHATEVER ITS ROLL, so a reroll or a perfecting
	// would spend a material and change nothing anyone can see. Empire tree slices 6 and 7, ruled by the coordinating
	// session on 2026-12-17 on the owner's text "all rolls to +50 of their max values". Raising a tier still changes
	// the value.
	if (Item.bExalted
		&& (Craft == ECataclysmForgeAffixCraft::RerollValue || Craft == ECataclysmForgeAffixCraft::PerfectRoll))
	{
		Out.Refusal = FString::Printf(
			TEXT("An Exalted piece shows every affix at %d%% above its maximum; %s it would change nothing."),
			UCataclysmItemValues::ExaltedPercentAbove,
			Craft == ECataclysmForgeAffixCraft::RerollValue ? TEXT("rerolling") : TEXT("perfecting"));
		return Out;
	}
	// A PERFECTING OF A ROLL AT THE TOP WOULD SPEND A PRIMAL SPARK FOR NOTHING. A JUDGEMENT of this slice, as a socket's
	// change to its own type is refused.
	if (Craft == ECataclysmForgeAffixCraft::PerfectRoll && Rolled.Roll >= 1.0f)
	{
		Out.Refusal = TEXT("That affix's roll is the top of its tier already.");
		return Out;
	}
	// TIER 7 IS THE TOP: "Raises an affix by one tier, to a maximum of 7".
	if (Craft == ECataclysmForgeAffixCraft::UpgradeTier && Rolled.Tier >= UCataclysmItemValues::MaxAffixTier)
	{
		Out.ToTier = Rolled.Tier;
		Out.Refusal = FString::Printf(TEXT("That affix is tier %d, the highest."), Rolled.Tier);
		return Out;
	}
	// NEVER PAST THE TIER LEARNED (crafting slice 3, issue #2919, the owner's ruling of 2026-12-16): "The recipes allow you
	// to craft up to whatever tier you've unlocked". A dropped affix above it keeps its tier and is refused here too.
	const int32 Known = FMath::Clamp(KnownTier, 0, UCataclysmItemValues::MaxAffixTier);
	if (Craft == ECataclysmForgeAffixCraft::UpgradeTier && Rolled.Tier + 1 > Known)
	{
		Out.Refusal = Known < 1
			? FString::Printf(TEXT("Raising that affix to tier %d needs tier %d learned, and it is not learned. Dismantling "
								   "a piece that has it teaches it."),
							  Rolled.Tier + 1, Rolled.Tier + 1)
			: FString::Printf(TEXT("Raising that affix to tier %d needs tier %d learned; you know it to tier %d. "
								   "Dismantling a piece that has it teaches one more tier."),
							  Rolled.Tier + 1, Rolled.Tier + 1, Known);
		return Out;
	}
	if (Out.MaterialHeld < 1)
	{
		const TCHAR* Material = Craft == ECataclysmForgeAffixCraft::PerfectRoll ? TEXT("a Primal Spark")
			: Craft == ECataclysmForgeAffixCraft::UpgradeTier					 ? TEXT("a Potency Crystal")
																				 : TEXT("a Corrupted Mote");
		Out.Refusal = FString::Printf(TEXT("%s takes %s; 0 held."), *Doing, Material);
		return Out;
	}
	if (Out.GoldHeld < Out.Gold)
	{
		Out.Refusal = GoldRefusal(Doing, Out.Gold, Out.GoldHeld);
		return Out;
	}
	Out.bPossible = true;
	return Out;
}

int32 UCataclysmForge::RerolledAffixSeed(const FCataclysmItem& Item, int32 Affix, int32 WalkSeedMask, int32 Day)
{
	// AN ADDED SOCKET'S TWO MIXES, with this craft's salt and the affix's place for the socket count.
	const int32 OfTheRunAndDay = CataclysmSeedMix::Mix(WalkSeedMask, RerolledAffixSalt, Day);
	const uint32 Crc = FCrc::StrCrc32(*ItemSeedText(Item));
	return CataclysmSeedMix::Mix(OfTheRunAndDay, static_cast<int32>(Crc), Affix);
}

float UCataclysmForge::RerolledAffixRoll(const FCataclysmItem& Item, int32 Affix, int32 WalkSeedMask, int32 Day,
										const FCataclysmForgeRolls& Rolls)
{
	// EVENLY FROM 0 UP TO 1, AS A DROP DRAWS AN AFFIX'S ROLL (`UCataclysmDropRoll`, `Rolled.Roll = Stream.FRand()`), then
	// placed by the empire tree's roll nodes (#2741's crafting slice C3), whose own draw is on another stream.
	const int32 Seed = RerolledAffixSeed(Item, Affix, WalkSeedMask, Day);
	const FRandomStream Stream(Seed);
	return Rolls.Shape(Stream.FRand(), Seed);
}

int32 UCataclysmForge::RollPercent(float Roll)
{
	return FMath::RoundToInt(FMath::Clamp(Roll, 0.0f, 1.0f) * 100.0f);
}

FString UCataclysmForge::AffixWorkQuestion(const FCataclysmForgeAffixWork& Plan)
{
	const FString Cost = FString::Printf(TEXT("%s, residue %d to %d, %d day%s of the run"),
										 *ACataclysmDroppedItem::GoldName(Plan.Gold), FMath::RoundToInt(Plan.ResidueBefore),
										 FMath::RoundToInt(Plan.ResidueAfter), RunDaysFor(Plan.Days),
										 RunDaysFor(Plan.Days) == 1 ? TEXT("") : TEXT("s"));
	switch (Plan.Craft)
	{
	case ECataclysmForgeAffixCraft::PerfectRoll:
		return FString::Printf(TEXT("Press again to perfect affix %d, from %d to 100 percent of tier %d's range: one Primal "
									"Spark, %s."),
							   Plan.Affix + 1, RollPercent(Plan.FromRoll), Plan.FromTier, *Cost);
	case ECataclysmForgeAffixCraft::UpgradeTier:
		return FString::Printf(TEXT("Press again to raise affix %d from tier %d to tier %d, its roll kept at %d percent: one "
									"Potency Crystal, %s."),
							   Plan.Affix + 1, Plan.FromTier, Plan.ToTier, RollPercent(Plan.FromRoll), *Cost);
	case ECataclysmForgeAffixCraft::RerollValue:
	default:
		return FString::Printf(TEXT("Press again to reroll affix %d: one Corrupted Mote, %s; its roll, now %d percent of tier "
									"%d's range, is drawn again and can fall."),
							   Plan.Affix + 1, *Cost, RollPercent(Plan.FromRoll), Plan.FromTier);
	}
}

FString UCataclysmForge::SlotOf(const FCataclysmItem& Item, const UDataTable* BaseTable)
{
	const FCataclysmItemBaseRow* Row = BaseTable != nullptr && !Item.Base.IsNone()
		? BaseTable->FindRow<FCataclysmItemBaseRow>(Item.Base, TEXT("UCataclysmForge::SlotOf"), /*bWarnIfMissing=*/false)
		: nullptr;
	return Row != nullptr ? Row->Slot : FString();
}

void UCataclysmForge::HeldGroupsOf(const FCataclysmItem& Item, const UDataTable* AffixTable, TSet<FString>& OutGroups)
{
	OutGroups.Reset();
	// THE ROUGH DRAFT AFFIX TOO (empire tree slices 6 and 7), so no craft adds or shifts in a second affix of its
	// group.
	for (const FCataclysmRolledAffix& Rolled : Item.AffixesThatCount())
	{
		const FCataclysmAffixRow* Row = AffixTable != nullptr
			? AffixTable->FindRow<FCataclysmAffixRow>(Rolled.Affix, TEXT("UCataclysmForge::HeldGroupsOf"),
													  /*bWarnIfMissing=*/false)
			: nullptr;
		if (Row != nullptr)
		{
			TSet<FString> Groups;
			UCataclysmDropRoll::GroupsOf(AffixTable, *Row, Rolled.DamageTypes, Groups);
			OutGroups.Append(Groups);
		}
	}
}

TArray<FName> UCataclysmForge::AddableAffixesFor(const FCataclysmItem& Item, const UDataTable* AffixTable,
												 const UDataTable* BaseTable)
{
	TArray<FName> Out;
	const FString Slot = SlotOf(Item, BaseTable);
	if (Slot.IsEmpty() || AffixTable == nullptr)
	{
		return Out;
	}
	TSet<FString> Held;
	HeldGroupsOf(Item, AffixTable, Held);
	AffixTable->ForeachRow<FCataclysmAffixRow>(TEXT("UCataclysmForge::AddableAffixesFor"),
		[&](const FName& Key, const FCataclysmAffixRow& Row)
		{
			// A DROP'S POOL FOR THE SLOT, PREFIX OR SUFFIX (Q10), as `CandidatesFor` reads it.
			if (!ForgeAffixAllowedOn(Row, Slot))
			{
				return;
			}
			// NEVER A STAT GROUP THE PIECE HOLDS, the drop's rule: a resistance family covering some types while enough
			// types are free, any other while its own groups are.
			if (ForgeChoosesDamageTypes(Row))
			{
				if (ForgeUnheldDamageTypes(AffixTable, Row, Held).Num() >= Row.Breadth)
				{
					Out.Add(Key);
				}
				return;
			}
			TSet<FString> Groups;
			UCataclysmDropRoll::GroupsOf(AffixTable, Row, {}, Groups);
			if (Groups.Intersect(Held).Num() == 0)
			{
				Out.Add(Key);
			}
		});
	return Out;
}

int32 UCataclysmForge::AffixCraftSeed(const FCataclysmItem& Item, int32 Salt, int32 Index, int32 WalkSeedMask, int32 Day)
{
	// A REROLL'S TWO MIXES (`RerolledAffixSeed`), with the craft's salt and its index.
	const int32 OfTheRunAndDay = CataclysmSeedMix::Mix(WalkSeedMask, Salt, Day);
	const uint32 Crc = FCrc::StrCrc32(*ItemSeedText(Item));
	return CataclysmSeedMix::Mix(OfTheRunAndDay, static_cast<int32>(Crc), Index);
}

FCataclysmForgeAffixChange UCataclysmForge::DeterministicAffixOf(const FCataclysmItem& Item, FName AffixRow, int32 Seed,
																  const UDataTable* AffixTable, const UDataTable* BaseTable,
																  int32 FragmentsHeld, int32 DifficultyTier, int64 GoldHeld,
																  int32 KnownTier,
	const FCataclysmForgePricing& Pricing, const FCataclysmForgeRolls& Rolls, int32 PotencyCrystalsHeld)
{
	const FCataclysmAffixRow* Row = AffixTable != nullptr && !AffixRow.IsNone()
		? AffixTable->FindRow<FCataclysmAffixRow>(AffixRow, TEXT("UCataclysmForge::DeterministicAffixOf"),
												  /*bWarnIfMissing=*/false)
		: nullptr;
	FCataclysmForgeAffixChange Out;
	Out.Affix = Item.Affixes.Num();
	Out.ToRow = AffixRow;
	// ALWAYS AT ITS LOWEST TIER: 1 (crafting slice 3, issue #2919, the owner's ruling of 2026-12-16), and 3 for a hybrid,
	// which has no tier 1 or 2, with a Potency Crystal for each of the two raises that would have led there (issue #2915).
	Out.Tier = UCataclysmItemValues::LowestTierOf(Row);
	Out.PotencyCrystals = Out.Tier - 1;
	Out.PotencyCrystalsHeld = FMath::Max(0, PotencyCrystalsHeld);
	Out.Material = FName(SchematicFragmentsRow);
	Out.MaterialHeld = FMath::Max(0, FragmentsHeld);
	Out.ResidueBefore = Item.Residue;
	Out.GoldHeld = FMath::Max<int64>(0, GoldHeld);
	Out.bHadRarity = UCataclysmItemValues::RarityOf(Item.EnchantmentCount, Item.Affixes.Num(), Out.FromRarity);

	if (Item.Base.IsNone())
	{
		Out.Refusal = TEXT("There is nothing there to craft.");
		return Out;
	}
	if (SlotOf(Item, BaseTable).IsEmpty())
	{
		Out.Refusal = TEXT("What that piece is cannot be found.");
		return Out;
	}
	// A FREE AFFIX SLOT OF THE FOUR. Enchantments have slots of their own (the owner's ruling of 2026-12-09), so a
	// Legendary made before it, with three affixes, takes a fourth and stays Legendary.
	if (Item.Affixes.Num() >= UCataclysmItemValues::AffixSlotsPerPiece)
	{
		Out.Refusal = TEXT("That piece holds four affixes.");
		return Out;
	}
	if (Row == nullptr || !AddableAffixesFor(Item, AffixTable, BaseTable).Contains(AffixRow))
	{
		Out.Refusal = FString::Printf(TEXT("%s cannot be added to that piece."), *AffixNameOf(AffixRow, AffixTable));
		return Out;
	}

	// ADDING AN AFFIX PROMOTES A PIECE WITH NO ENCHANTMENT, by the definition of rarity; with one, the enchantment count
	// decides and the rarity stays.
	UCataclysmItemValues::RarityOf(Item.EnchantmentCount, Item.Affixes.Num() + 1, Out.ToRarity);
	float Added = DeterministicAffixResidue;
	int32 BaseDays = DeterministicAffixBaseDays;
	Out.Gold = GoldFor(BaseGoldOf(DeterministicAffixOperationRow, GoldPerCraftDay), Item.Residue, DifficultyTier);
	Out.Gold = Pricing.Apply(Out.Gold, Out.Material); // #47 slice F6a: the empire tree's forge gold nodes.
	// AND FOR A HYBRID THE RAISES FROM 1 TO 2 AND FROM 2 TO 3, as `AffixWorkOf` charges each, on the residue this one craft
	// begins with (issue #2915).
	for (int32 FromTier = 1; FromTier < Out.Tier; ++FromTier)
	{
		Added += UpgradeAffixTierResiduePerTier * static_cast<float>(FromTier);
		BaseDays += FromTier + 1;
		Out.Gold += Pricing.Apply(GoldFor(BaseGoldOf(UpgradeAffixTierOperationRow, GoldPerCraftDay), Item.Residue, DifficultyTier),
								  FName(PotencyCrystalRow));
	}
	Out.ResidueAfter = Item.Residue + Added;
	Out.Days = DaysFor(Item.Residue, BaseDays);

	// THE DRAW: a resistance family's damage types among those the piece does not hold, as `CandidatesFor` draws them,
	// then the roll in the tier, as a drop draws it (Q11).
	FRandomStream Stream(Seed);
	if (ForgeChoosesDamageTypes(*Row))
	{
		TSet<FString> Held;
		HeldGroupsOf(Item, AffixTable, Held);
		TArray<FName> Pool = ForgeUnheldDamageTypes(AffixTable, *Row, Held);
		for (int32 Taken = 0; Taken < Row->Breadth && Taken < Pool.Num(); ++Taken)
		{
			const int32 Index = Stream.RandRange(Taken, Pool.Num() - 1);
			Pool.Swap(Taken, Index);
			Out.ToDamageTypes.Add(Pool[Taken]);
		}
	}
	Out.Roll = Rolls.Shape(Stream.FRand(), Seed); // #2741's crafting slice C3: the empire tree's roll nodes.

	// ONLY A LEARNED AFFIX (crafting slice 3, issue #2919, the owner's ruling of 2026-12-16): "The chosen-affix craft
	// offers learned affixes only, and adds them at tier 1". A learned hybrid is learned to tier 3 at the least, since no
	// piece holds one below it.
	if (KnownTier < Out.Tier)
	{
		Out.Refusal = FString::Printf(TEXT("You have not learned %s. Dismantling a piece that has it teaches it."),
									  *AffixNameOf(AffixRow, AffixTable));
		return Out;
	}
	if (Out.MaterialHeld < 1)
	{
		Out.Refusal = TEXT("Adding an affix takes Schematic Fragments; 0 held.");
		return Out;
	}
	if (Out.PotencyCrystalsHeld < Out.PotencyCrystals)
	{
		Out.Refusal = FString::Printf(TEXT("%s starts at tier %d, so adding it takes %d Potency Crystals; %d held."),
									  *AffixNameOf(AffixRow, AffixTable), Out.Tier, Out.PotencyCrystals,
									  Out.PotencyCrystalsHeld);
		return Out;
	}
	if (Out.GoldHeld < Out.Gold)
	{
		Out.Refusal = GoldRefusal(TEXT("Adding an affix"), Out.Gold, Out.GoldHeld);
		return Out;
	}
	Out.bPossible = true;
	return Out;
}

TArray<FCataclysmForgeMaterialTake> UCataclysmForge::CrystalsOf(const FCataclysmForgeAffixChange& Plan)
{
	TArray<FCataclysmForgeMaterialTake> Out;
	if (Plan.PotencyCrystals > 0)
	{
		Out.Add({FName(PotencyCrystalRow), Plan.PotencyCrystals});
	}
	return Out;
}

FCataclysmForgeAffixChange UCataclysmForge::AffixShiftOf(const FCataclysmItem& Item, int32 Affix, int32 Seed,
														  const UDataTable* AffixTable, const UDataTable* BaseTable,
														  int32 CrystalsHeld, int32 DifficultyTier, int64 GoldHeld,
	const FCataclysmForgePricing& Pricing)
{
	FCataclysmForgeAffixChange Out;
	Out.bShift = true;
	Out.Affix = Affix;
	Out.Material = FName(CrystalOfInstabilityRow);
	Out.MaterialHeld = FMath::Max(0, CrystalsHeld);
	Out.ResidueBefore = Item.Residue;
	Out.GoldHeld = FMath::Max<int64>(0, GoldHeld);
	Out.bHadRarity = UCataclysmItemValues::RarityOf(Item.EnchantmentCount, Item.Affixes.Num(), Out.FromRarity);
	Out.ToRarity = Out.FromRarity;

	if (Item.Base.IsNone())
	{
		Out.Refusal = TEXT("There is nothing there to craft.");
		return Out;
	}
	const FString Slot = SlotOf(Item, BaseTable);
	if (Slot.IsEmpty())
	{
		Out.Refusal = TEXT("What that piece is cannot be found.");
		return Out;
	}
	if (!Item.Affixes.IsValidIndex(Affix))
	{
		Out.Refusal = FString::Printf(TEXT("That piece has no affix %d."), Affix + 1);
		return Out;
	}
	const FCataclysmRolledAffix& Rolled = Item.Affixes[Affix];
	Out.FromRow = Rolled.Affix;
	Out.ToRow = Rolled.Affix;
	Out.ToDamageTypes = Rolled.DamageTypes;
	// THE TIER AND THE ROLL ARE KEPT (Q4): "Rerolls the stat type, not its value".
	Out.Tier = Rolled.Tier;
	Out.Roll = Rolled.Roll;
	Out.ResidueAfter = Item.Residue + AffixShiftingResidue;
	Out.Days = DaysFor(Item.Residue, AffixShiftingBaseDays);
	Out.Gold = GoldFor(BaseGoldOf(AffixShiftingOperationRow, BaseGoldFor(AffixShiftingBaseDays)), Item.Residue,
					   DifficultyTier);
	Out.Gold = Pricing.Apply(Out.Gold, Out.Material); // #47 slice F6a: the empire tree's forge gold nodes.

	const FCataclysmAffixRow* FromRow = AffixTable != nullptr
		? AffixTable->FindRow<FCataclysmAffixRow>(Rolled.Affix, TEXT("UCataclysmForge::AffixShiftOf"),
												  /*bWarnIfMissing=*/false)
		: nullptr;
	if (FromRow == nullptr)
	{
		Out.Refusal = TEXT("That affix is not in the affix table.");
		return Out;
	}

	// THE DRAW: the drop's pool for the slot and the affix's own position, its resistance types drawn as a drop draws
	// them, less the affix's own row, any whose lowest tier is above the tier kept -- a hybrid, for an affix below tier 3
	// (issue #2915) -- and any candidate of a stat group the piece holds, the affix's own groups among them (Q3); then one
	// of what is left, evenly.
	FRandomStream Stream(Seed);
	TArray<FCataclysmAffixCandidate> Candidates;
	UCataclysmDropRoll::CandidatesFor(AffixTable, Slot, FromRow->Position, Stream, Candidates);
	TSet<FString> Held;
	HeldGroupsOf(Item, AffixTable, Held);
	TArray<FCataclysmAffixCandidate> Open;
	for (const FCataclysmAffixCandidate& Candidate : Candidates)
	{
		const FCataclysmAffixRow* Row = Candidate.Affix == Rolled.Affix
			? nullptr
			: AffixTable->FindRow<FCataclysmAffixRow>(Candidate.Affix, TEXT("UCataclysmForge::AffixShiftOf"),
													  /*bWarnIfMissing=*/false);
		if (Row == nullptr || UCataclysmItemValues::LowestTierOf(Row) > Rolled.Tier)
		{
			continue;
		}
		TSet<FString> Groups;
		UCataclysmDropRoll::GroupsOf(AffixTable, *Row, Candidate.DamageTypes, Groups);
		if (Groups.Intersect(Held).Num() == 0)
		{
			Open.Add(Candidate);
		}
	}
	if (Open.IsEmpty())
	{
		Out.Refusal = TEXT("No other affix can take that one's place on that piece.");
		return Out;
	}
	const FCataclysmAffixCandidate& Drawn = Open[Stream.RandRange(0, Open.Num() - 1)];
	Out.ToRow = Drawn.Affix;
	Out.ToDamageTypes = Drawn.DamageTypes;

	if (Out.MaterialHeld < 1)
	{
		Out.Refusal = TEXT("Shifting an affix takes a Crystal of Instability; 0 held.");
		return Out;
	}
	if (Out.GoldHeld < Out.Gold)
	{
		Out.Refusal = GoldRefusal(TEXT("Shifting an affix"), Out.Gold, Out.GoldHeld);
		return Out;
	}
	Out.bPossible = true;
	return Out;
}

FString UCataclysmForge::AffixNameOf(FName AffixRow, const UDataTable* AffixTable)
{
	const FCataclysmAffixRow* Row = AffixTable != nullptr && !AffixRow.IsNone()
		? AffixTable->FindRow<FCataclysmAffixRow>(AffixRow, TEXT("UCataclysmForge::AffixNameOf"), /*bWarnIfMissing=*/false)
		: nullptr;
	return Row != nullptr && !Row->AffixName.IsEmpty() ? Row->AffixName : AffixRow.ToString();
}

FString UCataclysmForge::AffixChangeQuestion(const FCataclysmForgeAffixChange& Plan, const UDataTable* AffixTable)
{
	const FString Cost = FString::Printf(TEXT("%s, residue %d to %d, %d day%s of the run"),
										 *ACataclysmDroppedItem::GoldName(Plan.Gold), FMath::RoundToInt(Plan.ResidueBefore),
										 FMath::RoundToInt(Plan.ResidueAfter), RunDaysFor(Plan.Days),
										 RunDaysFor(Plan.Days) == 1 ? TEXT("") : TEXT("s"));
	if (Plan.bShift)
	{
		// WHAT IT CANNOT DRAW IS SAID, so nobody spends crystals waiting for it (issue #2915).
		const FString NoHybrid = Plan.Tier < UCataclysmItemValues::LowestHybridTier
			? FString::Printf(TEXT(", never a hybrid: those start at tier %d"), UCataclysmItemValues::LowestHybridTier)
			: FString();
		return FString::Printf(TEXT("Press again to shift affix %d, %s, to another stat, keeping tier %d and its roll: one "
									"Crystal of Instability, %s; the new stat is drawn%s."),
							   Plan.Affix + 1, *AffixNameOf(Plan.FromRow, AffixTable), Plan.Tier, *Cost, *NoHybrid);
	}
	const FString Crystals = Plan.PotencyCrystals > 0
		? FString::Printf(TEXT(" and %d Potency Crystals"), Plan.PotencyCrystals)
		: FString();
	return FString::Printf(TEXT("Press again to add %s at tier %d as affix %d, making the piece %s: Schematic Fragments%s, "
								"%s; its roll is drawn in the tier."),
						   *AffixNameOf(Plan.ToRow, AffixTable), Plan.Tier, Plan.Affix + 1,
						   *UCataclysmGems::RarityName(Plan.ToRarity), *Crystals, *Cost);
}

FName UCataclysmForge::MaterialFor(ECataclysmForgeDamageTypeCraft Craft)
{
	switch (Craft)
	{
	case ECataclysmForgeDamageTypeCraft::InfuseSpecific:	return FName(SovereignIngotRow);
	case ECataclysmForgeDamageTypeCraft::Change:			return FName(PrismaticCatalystRow);
	case ECataclysmForgeDamageTypeCraft::InfuseRandom:
	default:												return FName(ElementalCinderRow);
	}
}

bool UCataclysmForge::CarriesDamageTypes(const FCataclysmItem& Item, const UDataTable* BaseTable)
{
	const FCataclysmItemBaseRow* Row = BaseTable != nullptr && !Item.Base.IsNone()
		? BaseTable->FindRow<FCataclysmItemBaseRow>(Item.Base, TEXT("UCataclysmForge::CarriesDamageTypes"),
													/*bWarnIfMissing=*/false)
		: nullptr;
	return Row != nullptr && Row->MaxDamageTypes > 0 && !Row->WeaponType.IsEmpty();
}

TArray<FName> UCataclysmForge::DamageTypesOpenTo(const FCataclysmItem& Item, const UDataTable* WeaponSkillTable,
												 const UDataTable* BaseTable)
{
	TArray<FName> Open;
	const FCataclysmItemBaseRow* Row = BaseTable != nullptr && !Item.Base.IsNone()
		? BaseTable->FindRow<FCataclysmItemBaseRow>(Item.Base, TEXT("UCataclysmForge::DamageTypesOpenTo"),
													/*bWarnIfMissing=*/false)
		: nullptr;
	if (Row == nullptr || Row->MaxDamageTypes <= 0)
	{
		return Open;
	}
	// THE DROP'S POOL, the types with a skill for the weapon's type, less those it carries.
	for (const FName& Type : UCataclysmDropRoll::DamageTypesAvailableTo(WeaponSkillTable, Row->WeaponType))
	{
		if (!Item.DamageTypes.Contains(Type))
		{
			Open.Add(Type);
		}
	}
	return Open;
}

int32 UCataclysmForge::MaxDamageTypesOf(const FCataclysmItem& Item, const UDataTable* WeaponSkillTable,
										const UDataTable* BaseTable)
{
	const FCataclysmItemBaseRow* Row = BaseTable != nullptr && !Item.Base.IsNone()
		? BaseTable->FindRow<FCataclysmItemBaseRow>(Item.Base, TEXT("UCataclysmForge::MaxDamageTypesOf"),
													/*bWarnIfMissing=*/false)
		: nullptr;
	// WHAT IT CARRIES AND WHAT IT CAN STILL TAKE, as `UCataclysmDropRoll::TopUpDamageTypes` counts them: a weapon that
	// dropped with a type that has no skill for it keeps that type, so its most is never below what it carries.
	return Row != nullptr
		? UCataclysmDropRoll::MaxDamageTypesFor(
			  *Row, Item.DamageTypes.Num() + DamageTypesOpenTo(Item, WeaponSkillTable, BaseTable).Num())
		: 0;
}

FCataclysmForgeDamageTypeWork UCataclysmForge::DamageTypeWorkOf(const FCataclysmItem& Item,
																 ECataclysmForgeDamageTypeCraft Craft, FName Chosen,
																 int32 Seed, const UDataTable* WeaponSkillTable,
																 const UDataTable* BaseTable, int32 MaterialHeld,
																 int32 DifficultyTier, int64 GoldHeld,
	const FCataclysmForgePricing& Pricing)
{
	FCataclysmForgeDamageTypeWork Out;
	Out.Craft = Craft;
	Out.Material = MaterialFor(Craft);
	Out.MaterialHeld = FMath::Max(0, MaterialHeld);
	Out.ResidueBefore = Item.Residue;
	Out.GoldHeld = FMath::Max<int64>(0, GoldHeld);
	Out.TypesHeld = Item.DamageTypes.Num();

	// EACH CRAFT'S ROW: its residue, its base days and its Base Gold, falling back on the constant the sheet mirrors.
	float Added = 0.0f;
	int32 BaseDays = 0;
	FString Doing;
	switch (Craft)
	{
	case ECataclysmForgeDamageTypeCraft::InfuseSpecific:
		Added = InfuseSpecificDamageTypeResidue;
		BaseDays = InfuseSpecificDamageTypeBaseDays;
		Out.Gold = GoldFor(BaseGoldOf(InfuseSpecificDamageTypeOperationRow, BaseGoldFor(InfuseSpecificDamageTypeBaseDays)),
						   Item.Residue, DifficultyTier);
		Doing = TEXT("Infusing a chosen damage type");
		break;
	case ECataclysmForgeDamageTypeCraft::Change:
		Added = ChangeDamageTypeResidue;
		BaseDays = ChangeDamageTypeBaseDays;
		Out.Gold = GoldFor(BaseGoldOf(ChangeDamageTypeOperationRow, BaseGoldFor(ChangeDamageTypeBaseDays)), Item.Residue,
						   DifficultyTier);
		Doing = TEXT("Changing a damage type");
		break;
	case ECataclysmForgeDamageTypeCraft::InfuseRandom:
	default:
		Added = InfuseRandomDamageTypeResidue;
		BaseDays = InfuseRandomDamageTypeBaseDays;
		Out.Gold = GoldFor(BaseGoldOf(InfuseRandomDamageTypeOperationRow, BaseGoldFor(InfuseRandomDamageTypeBaseDays)),
						   Item.Residue, DifficultyTier);
		Doing = TEXT("Infusing a random damage type");
		break;
	}
	Out.Gold = Pricing.Apply(Out.Gold, Out.Material); // #47 slice F6a: the empire tree's forge gold nodes.
	Out.ResidueAfter = Item.Residue + Added;
	Out.Days = DaysFor(Item.Residue, BaseDays);

	if (Item.Base.IsNone())
	{
		Out.Refusal = TEXT("There is nothing there to craft.");
		return Out;
	}
	const FCataclysmItemBaseRow* Row = BaseTable != nullptr
		? BaseTable->FindRow<FCataclysmItemBaseRow>(Item.Base, TEXT("UCataclysmForge::DamageTypeWorkOf"),
													/*bWarnIfMissing=*/false)
		: nullptr;
	if (Row == nullptr)
	{
		Out.Refusal = TEXT("What that piece is cannot be found.");
		return Out;
	}
	// WEAPONS ONLY (Q19).
	if (!CarriesDamageTypes(Item, BaseTable))
	{
		Out.Refusal = TEXT("Only a weapon carries damage types.");
		return Out;
	}
	Out.MaxTypes = MaxDamageTypesOf(Item, WeaponSkillTable, BaseTable);
	const TArray<FName> Open = DamageTypesOpenTo(Item, WeaponSkillTable, BaseTable);

	if (Craft == ECataclysmForgeDamageTypeCraft::Change)
	{
		// THE TYPE REPLACED IS THE PLAYER'S CHOICE; THE NEW ONE IS DRAWN AMONG THOSE THE WEAPON LACKS (Q22). A change
		// works at the maximum, since it leaves the count as it is.
		Out.FromType = Chosen;
		if (!Item.DamageTypes.Contains(Chosen))
		{
			Out.Refusal = FString::Printf(TEXT("That weapon does not carry %s."), *Chosen.ToString());
			return Out;
		}
		// THE WEAPON MADE AT CREATION KEEPS ITS FIRST TYPE, the one chosen for the character. Issue #2845, option (b),
		// ruled 2026-12-09: the forge may infuse this weapon and change a type it added, and never the chosen one, which
		// `UCataclysmEquipmentComponent::CarryCreationDamageType` keeps first on every load. Until then the forge
		// refused this weapon outright (option (a)), because that load set its list back to the chosen type alone.
		// NOT EMPTY FIRST, although the check above already returned for a list without `Chosen`: an empty list is never
		// read past its end, and is never refused as the chosen type.
		if (Item.bMadeAtCreation && !Item.DamageTypes.IsEmpty() && Item.DamageTypes[0] == Chosen)
		{
			Out.Refusal = CreationWeaponRefusal;
			return Out;
		}
	}
	else if (Item.DamageTypes.Num() >= Out.MaxTypes)
	{
		// AT THE DROP'S MAXIMUM AN INFUSION IS REFUSED, saying the maximum (Q20, Q21).
		Out.Refusal = FString::Printf(TEXT("That weapon carries its most damage types, %d."), Out.MaxTypes);
		return Out;
	}
	if (Open.IsEmpty())
	{
		Out.Refusal = TEXT("No other damage type has skills for that weapon.");
		return Out;
	}
	if (Craft == ECataclysmForgeDamageTypeCraft::InfuseSpecific)
	{
		Out.ToType = Chosen;
		if (Item.DamageTypes.Contains(Chosen))
		{
			Out.Refusal = FString::Printf(TEXT("That weapon carries %s already."), *Chosen.ToString());
			return Out;
		}
		if (!Open.Contains(Chosen))
		{
			Out.Refusal = FString::Printf(TEXT("That weapon cannot carry %s."), *Chosen.ToString());
			return Out;
		}
	}
	else
	{
		// THE DRAW, evenly among the types the weapon can take and does not carry, as the drop draws one.
		const FRandomStream Stream(Seed);
		Out.ToType = Open[Stream.RandRange(0, Open.Num() - 1)];
	}

	if (Out.MaterialHeld < 1)
	{
		const TCHAR* Material = Craft == ECataclysmForgeDamageTypeCraft::InfuseSpecific ? TEXT("a Sovereign Ingot")
			: Craft == ECataclysmForgeDamageTypeCraft::Change							 ? TEXT("a Prismatic Catalyst")
																						 : TEXT("an Elemental Cinder");
		Out.Refusal = FString::Printf(TEXT("%s takes %s; 0 held."), *Doing, Material);
		return Out;
	}
	if (Out.GoldHeld < Out.Gold)
	{
		Out.Refusal = GoldRefusal(Doing, Out.Gold, Out.GoldHeld);
		return Out;
	}
	Out.bPossible = true;
	return Out;
}

FString UCataclysmForge::DamageTypeQuestion(const FCataclysmForgeDamageTypeWork& Plan)
{
	const FString Cost = FString::Printf(TEXT("%s, residue %d to %d, %d day%s of the run"),
										 *ACataclysmDroppedItem::GoldName(Plan.Gold), FMath::RoundToInt(Plan.ResidueBefore),
										 FMath::RoundToInt(Plan.ResidueAfter), RunDaysFor(Plan.Days),
										 RunDaysFor(Plan.Days) == 1 ? TEXT("") : TEXT("s"));
	switch (Plan.Craft)
	{
	case ECataclysmForgeDamageTypeCraft::InfuseSpecific:
		return FString::Printf(TEXT("Press again to infuse %s: one Sovereign Ingot, %s."), *Plan.ToType.ToString(), *Cost);
	case ECataclysmForgeDamageTypeCraft::Change:
		return FString::Printf(TEXT("Press again to change %s to another damage type: one Prismatic Catalyst, %s; the new "
									"type is drawn among those the weapon lacks."),
							   *Plan.FromType.ToString(), *Cost);
	case ECataclysmForgeDamageTypeCraft::InfuseRandom:
	default:
		return FString::Printf(TEXT("Press again to infuse a random damage type: one Elemental Cinder, %s; the type is drawn "
									"among those the weapon can take."),
							   *Cost);
	}
}

FCataclysmForgeBaseChange UCataclysmForge::ChangeBaseOf(const FCataclysmItem& Item, FName ToBase,
														 const UDataTable* BaseTable, int32 DifficultyTier, int64 GoldHeld,
	const FCataclysmForgePricing& Pricing)
{
	FCataclysmForgeBaseChange Out;
	Out.FromBase = Item.Base;
	Out.ToBase = ToBase;
	Out.FromName = Item.Base.ToString();
	Out.ToName = ToBase.ToString();
	Out.ResidueBefore = Item.Residue;
	Out.ResidueAfter = Item.Residue + ChangeBaseResidue;
	Out.Days = DaysFor(Item.Residue, ChangeBaseBaseDays);
	Out.GoldHeld = FMath::Max<int64>(0, GoldHeld);
	Out.Gold = GoldFor(BaseGoldOf(ChangeBaseOperationRow, BaseGoldFor(ChangeBaseBaseDays)), Item.Residue, DifficultyTier);
	// THE EMPIRE TREE'S FORGE GOLD NODES, as on every craft. NO MATERIAL, so the price is read at material tier 0's factor.
	Out.Gold = Pricing.Apply(Out.Gold, NAME_None);

	if (Item.Base.IsNone())
	{
		Out.Refusal = TEXT("There is nothing there to craft.");
		return Out;
	}
	const TCHAR* Context = TEXT("UCataclysmForge::ChangeBaseOf");
	const FCataclysmItemBaseRow* From = BaseTable != nullptr
		? BaseTable->FindRow<FCataclysmItemBaseRow>(Item.Base, Context, /*bWarnIfMissing=*/false)
		: nullptr;
	if (From == nullptr)
	{
		Out.Refusal = TEXT("What that piece is cannot be found.");
		return Out;
	}
	Out.FromName = From->BaseName;
	const FCataclysmItemBaseRow* To = ToBase.IsNone()
		? nullptr
		: BaseTable->FindRow<FCataclysmItemBaseRow>(ToBase, Context, /*bWarnIfMissing=*/false);
	if (To == nullptr)
	{
		Out.Refusal = TEXT("That base cannot be found.");
		return Out;
	}
	Out.ToName = To->BaseName;
	if (ToBase == Item.Base)
	{
		Out.Refusal = FString::Printf(TEXT("Its base is %s already."), *Out.FromName);
		return Out;
	}
	if (!UCataclysmItemModifiers::AreBasesOfOneKind(BaseTable, Item.Base, ToBase))
	{
		Out.Refusal = FString::Printf(TEXT("%s cannot change into %s: a piece changes into another base of its slot, a "
										   "weapon into another of its weapon type."),
									  *Out.FromName, *Out.ToName);
		return Out;
	}
	if (Out.GoldHeld < Out.Gold)
	{
		Out.Refusal = GoldRefusal(TEXT("Changing the base"), Out.Gold, Out.GoldHeld);
		return Out;
	}
	Out.bPossible = true;
	return Out;
}

FString UCataclysmForge::ChangeBaseQuestion(const FCataclysmForgeBaseChange& Plan)
{
	return FString::Printf(TEXT("Press again to change its base from %s to %s: %s, residue %d to %d, %d day%s of the run. "
								"Everything else on the piece is kept."),
						   *Plan.FromName, *Plan.ToName, *ACataclysmDroppedItem::GoldName(Plan.Gold),
						   FMath::RoundToInt(Plan.ResidueBefore), FMath::RoundToInt(Plan.ResidueAfter), RunDaysFor(Plan.Days),
						   RunDaysFor(Plan.Days) == 1 ? TEXT("") : TEXT("s"));
}

FString UCataclysmForge::ChangeBaseDoneText(const FCataclysmForgeBaseChange& Done)
{
	return FString::Printf(TEXT("Its base is %s now, from %s. It cost %s and %d day%s of the run."), *Done.ToName,
						   *Done.FromName, *ACataclysmDroppedItem::GoldName(Done.Gold), Done.Days,
						   Done.Days == 1 ? TEXT("") : TEXT("s"));
}

namespace CataclysmForgeImprintPieces
{
	/**
	 * WHICH PIECES TAKE AN IMPRINT, random or chosen: the one check `ImprintOf` and `ChosenEnchantmentOf` both call, so
	 * the two crafts cannot take different pieces (the coordinating session, 2026-12-17, crafting slice 4). Fills the
	 * rarity before and after and the gear level needed; false with `Out.Refusal` set for a piece refused.
	 */
	bool PieceTakesAnImprint(const FCataclysmItem& Item, const UDataTable* GearRarityTable,
							 FCataclysmForgeEnchantmentWork& Out);
}

FCataclysmForgeEnchantmentWork UCataclysmForge::ImprintOf(const FCataclysmItem& Item, int32 ShardsHeld,
														  const UDataTable* GearRarityTable, int32 DifficultyTier,
														  int64 GoldHeld,
	const FCataclysmForgePricing& Pricing)
{
	FCataclysmForgeEnchantmentWork Out;
	Out.bImprint = true;
	Out.Material = FName(AetherialShardRow);
	Out.MaterialHeld = FMath::Max(0, ShardsHeld);
	Out.ResidueBefore = Item.Residue;
	Out.ResidueAfter = Item.Residue + ImprintResidue;
	Out.Days = DaysFor(Item.Residue, ImprintBaseDays);
	Out.Gold = GoldFor(BaseGoldOf(ImprintOperationRow, BaseGoldFor(ImprintBaseDays)), Item.Residue, DifficultyTier);
	Out.Gold = Pricing.Apply(Out.Gold, Out.Material); // #47 slice F6a: the empire tree's forge gold nodes.
	Out.GoldHeld = FMath::Max<int64>(0, GoldHeld);

	if (!CataclysmForgeImprintPieces::PieceTakesAnImprint(Item, GearRarityTable, Out))
	{
		return Out;
	}
	if (Out.MaterialHeld < 1)
	{
		Out.Refusal = TEXT("Imprinting an enchantment takes an Aetherial Shard; 0 held.");
		return Out;
	}
	if (Out.GoldHeld < Out.Gold)
	{
		Out.Refusal = GoldRefusal(TEXT("Imprinting an enchantment"), Out.Gold, Out.GoldHeld);
		return Out;
	}
	Out.bPossible = true;
	return Out;
}

bool CataclysmForgeImprintPieces::PieceTakesAnImprint(const FCataclysmItem& Item, const UDataTable* GearRarityTable,
													  FCataclysmForgeEnchantmentWork& Out)
{
	if (Item.Base.IsNone())
	{
		Out.Refusal = TEXT("There is nothing there to imprint.");
		return false;
	}
	// FOUR AFFIXES, MASTERFUL AND UP (Q16, kept by the coordinating session's ruling of 2026-12-09, option D2): the
	// enchantment goes in a slot of its own and nothing is given up, but only a piece holding all four affixes takes
	// one. A Legendary made before 4+4, with three, takes its fourth affix first. The starting weapon has no rarity.
	if (!UCataclysmItemValues::RarityOf(Item.EnchantmentCount, Item.Affixes.Num(), Out.RarityBefore)
		|| Item.Affixes.Num() < UCataclysmItemValues::AffixSlotsPerPiece)
	{
		Out.Refusal = TEXT("Only a piece with four affixes, Masterful or better, takes an imprint.");
		return false;
	}
	if (Item.EnchantmentCount >= UCataclysmItemValues::EnchantmentSlotsPerPiece)
	{
		Out.Refusal = TEXT("That piece holds four enchantments.");
		return false;
	}
	if (!UCataclysmItemValues::RarityOf(Item.EnchantmentCount + 1, Item.Affixes.Num(), Out.RarityAfter))
	{
		Out.Refusal = TEXT("That piece cannot take another enchantment.");
		return false;
	}
	// THE RARITY AFTER MUST BE ONE THE PIECE'S GEAR LEVEL REACHES: "Legendary ... Requires gear level 4+", the design's
	// rarity table. A table that cannot be read refuses rather than reading as no gate.
	if (GearRarityTable == nullptr)
	{
		Out.Refusal = TEXT("The gear rarity table could not be read, so the gear level an imprint needs is not known.");
		return false;
	}
	Out.GearLevelNeeded = UCataclysmDropRoll::GearLevelGateFor(GearRarityTable, Out.RarityAfter);
	if (Item.GearLevel < Out.GearLevelNeeded)
	{
		Out.Refusal = FString::Printf(TEXT("A %s piece needs gear level %d, and that piece is +%d. Upgrade it first."),
									  *UCataclysmGems::RarityName(Out.RarityAfter), Out.GearLevelNeeded, Item.GearLevel);
		return false;
	}
	return true;
}

FCataclysmForgeEnchantmentWork UCataclysmForge::ChangeNegativeOf(const FCataclysmItem& Item, int32 Pair,
																 int32 EssencesHeld, const UDataTable* PositiveTable,
																 int32 DifficultyTier, int64 GoldHeld,
	const FCataclysmForgePricing& Pricing)
{
	FCataclysmForgeEnchantmentWork Out;
	Out.Pair = Pair;
	Out.Material = FName(RegretEssenceRow);
	Out.MaterialHeld = FMath::Max(0, EssencesHeld);
	Out.ResidueBefore = Item.Residue;
	Out.ResidueAfter = Item.Residue + ChangeNegativeResidue;
	Out.Days = DaysFor(Item.Residue, ChangeNegativeBaseDays);
	Out.Gold = GoldFor(BaseGoldOf(ChangeNegativeOperationRow, BaseGoldFor(ChangeNegativeBaseDays)), Item.Residue,
					   DifficultyTier);
	Out.Gold = Pricing.Apply(Out.Gold, Out.Material); // #47 slice F6a: the empire tree's forge gold nodes.
	Out.GoldHeld = FMath::Max<int64>(0, GoldHeld);

	if (Item.Base.IsNone())
	{
		Out.Refusal = TEXT("There is nothing there to change.");
		return Out;
	}
	if (!Item.Enchantments.IsValidIndex(Pair))
	{
		Out.Refusal = FString::Printf(TEXT("That piece has no enchantment %d."), Pair + 1);
		return Out;
	}
	Out.Before = Item.Enchantments[Pair];
	const FCataclysmEnchantmentRow* Positive = PositiveTable != nullptr
		? PositiveTable->FindRow<FCataclysmEnchantmentRow>(Out.Before.Positive, TEXT("UCataclysmForge::ChangeNegativeOf"),
														   /*bWarnIfMissing=*/false)
		: nullptr;
	if (Positive == nullptr)
	{
		Out.Refusal = TEXT("That enchantment is not in the enchantment table, so its drawback cannot be redrawn.");
		return Out;
	}
	// A SET'S DRAWBACK IS THE SET'S OWN, "paired and guaranteed", never drawn.
	if (UCataclysmDropRoll::EnchantmentSetId(*Positive) > 0)
	{
		Out.Refusal = TEXT("A set's drawback is part of the set; it is not changed.");
		return Out;
	}
	if (Out.MaterialHeld < 1)
	{
		Out.Refusal = TEXT("Changing an enchantment's drawback takes a Regret Essence; 0 held.");
		return Out;
	}
	if (Out.GoldHeld < Out.Gold)
	{
		Out.Refusal = GoldRefusal(TEXT("Changing an enchantment's drawback"), Out.Gold, Out.GoldHeld);
		return Out;
	}
	Out.bPossible = true;
	return Out;
}

bool UCataclysmForge::ApplyImprint(const FCataclysmItem& Item, const FCataclysmRolledEnchantment& Pair,
								   const UDataTable* BaseTable, const UDataTable* WeaponSkillTable,
								   const UDataTable* EnchantmentEffectTable, FRandomStream& Stream,
								   FCataclysmItem& OutItem)
{
	if (Pair.Positive.IsNone() || Pair.Negative.IsNone())
	{
		return false;
	}
	// THE ENCHANTMENT IS ADDED IN A SLOT OF ITS OWN and every affix stays (option D2, 2026-12-09).
	FCataclysmItem Changed = Item;
	Changed.Enchantments.Add(Pair);
	// THE TWO "MUST AGREE" (`FCataclysmItem`), so the count is the pairs held.
	Changed.EnchantmentCount = Changed.Enchantments.Num();
	ECataclysmRarity After = ECataclysmRarity::Everyday;
	if (!UCataclysmItemValues::RarityOf(Changed.EnchantmentCount, Changed.Affixes.Num(), After))
	{
		return false;
	}
	// THE DAMAGE TYPES AN ENCHANTMENT ADDS, topped up as `UCataclysmDropRoll::RollItem` tops them up after its
	// enchantments: "This weapon has 2-4 damage types". A pair that adds none draws nothing more.
	const int32 Carried = UCataclysmDropRoll::DamageTypesCarriedBy(Changed.Enchantments, EnchantmentEffectTable);
	if (Carried > Changed.DamageTypes.Num() && WeaponSkillTable != nullptr)
	{
		const FCataclysmItemBaseRow* BaseRow = BaseTable != nullptr
			? BaseTable->FindRow<FCataclysmItemBaseRow>(Changed.Base, TEXT("UCataclysmForge::ApplyImprint"),
														/*bWarnIfMissing=*/false)
			: nullptr;
		if (BaseRow != nullptr)
		{
			UCataclysmDropRoll::TopUpDamageTypes(WeaponSkillTable, *BaseRow, Carried, Stream, Changed.DamageTypes);
		}
	}
	OutItem = MoveTemp(Changed);
	return true;
}

bool UCataclysmForge::DrawImprint(const FCataclysmItem& Item, const UDataTable* BaseTable,
								  const UDataTable* PositiveTable, const UDataTable* NegativeTable, int32 WalkSeedMask,
								  int32 Day, FCataclysmRolledEnchantment& OutPair, FRandomStream& OutStream,
								  const TArray<FCataclysmWeaponCarrying>* CrafterWeapons)
{
	// SLICE F2'S SLOT AND SEED, its index the pairs the item holds before the craft.
	const FString Slot = SlotOf(Item, BaseTable);
	if (Slot.IsEmpty())
	{
		return false;
	}
	// WHAT THE ITEM FAVOURS, as `UCataclysmDropRoll::RollItem` asks it: a weapon its own skills, a ring the crafter's
	// held weapons' (issue #2882).
	const FCataclysmItemBaseRow* BaseRow =
		BaseTable->FindRow<FCataclysmItemBaseRow>(Item.Base, TEXT("UCataclysmForge::DrawImprint"), /*bWarnIfMissing=*/false);
	const TArray<FCataclysmWeaponCarrying> Favoured = UCataclysmDropRoll::FavouredWeaponsFor(
		Slot, BaseRow != nullptr ? BaseRow->WeaponType : FString(), Item.DamageTypes, CrafterWeapons);
	FRandomStream Stream(AffixCraftSeed(Item, ImprintSalt, Item.Enchantments.Num(), WalkSeedMask, Day));
	TArray<FCataclysmRolledEnchantment> Rolled;
	if (!UCataclysmDropRoll::RollEnchantments(PositiveTable, NegativeTable, Slot, 1, Stream, Rolled,
											  &Item.Enchantments, &Favoured)
		|| Rolled.Num() != 1)
	{
		return false;
	}
	OutPair = Rolled[0];
	OutStream = Stream;
	return true;
}

TArray<FName> UCataclysmForge::ChosenEnchantmentCandidatesFor(const FCataclysmItem& Item, const TArray<FName>& Learned,
															   const UDataTable* BaseTable, const UDataTable* PositiveTable,
															   const TArray<FCataclysmWeaponCarrying>* CrafterWeapons)
{
	TArray<FName> Out;
	const FString Slot = SlotOf(Item, BaseTable);
	if (Slot.IsEmpty() || PositiveTable == nullptr)
	{
		return Out;
	}
	// WHAT THE ITEM FAVOURS, as `DrawImprint` asks it: a weapon its own skills, a ring the crafter's held weapons'.
	const FCataclysmItemBaseRow* BaseRow = BaseTable->FindRow<FCataclysmItemBaseRow>(
		Item.Base, TEXT("UCataclysmForge::ChosenEnchantmentCandidatesFor"), /*bWarnIfMissing=*/false);
	const TArray<FCataclysmWeaponCarrying> Favoured = UCataclysmDropRoll::FavouredWeaponsFor(
		Slot, BaseRow != nullptr ? BaseRow->WeaponType : FString(), Item.DamageTypes, CrafterWeapons);
	TArray<FName> Rows = Learned;
	Rows.Sort(FNameLexicalLess());
	for (const FName Row : Rows)
	{
		const FCataclysmEnchantmentRow* Enchantment = PositiveTable->FindRow<FCataclysmEnchantmentRow>(
			Row, TEXT("UCataclysmForge::ChosenEnchantmentCandidatesFor"), /*bWarnIfMissing=*/false);
		// LEARNABLE, NOT ON THE PIECE ALREADY, AND ONE A DROP ON THIS PIECE COULD ROLL (weight above 0 here).
		if (Enchantment == nullptr || !IsLearnableEnchantment(Row, PositiveTable) || Out.Contains(Row)
			|| Item.Enchantments.ContainsByPredicate([Row](const FCataclysmRolledEnchantment& Pair)
													 { return Pair.Positive == Row; })
			|| UCataclysmDropRoll::EnchantmentRowWeightOn(*Enchantment, Slot, &Favoured) <= 0.0f)
		{
			continue;
		}
		Out.Add(Row);
	}
	return Out;
}

FCataclysmForgeEnchantmentWork UCataclysmForge::ChosenEnchantmentOf(const FCataclysmItem& Item, FName Positive,
																	const TArray<FName>& Learned,
																	const TArray<FName>& Offered, int32 ShardsHeld,
																	const UDataTable* GearRarityTable,
																	int32 DifficultyTier, int64 GoldHeld,
	const FCataclysmForgePricing& Pricing)
{
	FCataclysmForgeEnchantmentWork Out;
	Out.bImprint = true;
	Out.bChosen = true;
	Out.Chosen = Positive;
	Out.Material = FName(AetherialShardRow);
	Out.MaterialHeld = FMath::Max(0, ShardsHeld);
	Out.ResidueBefore = Item.Residue;
	Out.ResidueAfter = Item.Residue + ChosenEnchantmentResidue;
	Out.Days = DaysFor(Item.Residue, ChosenEnchantmentBaseDays);
	Out.Gold = GoldFor(BaseGoldOf(ChosenEnchantmentOperationRow, BaseGoldFor(ChosenEnchantmentBaseDays)), Item.Residue,
					   DifficultyTier);
	Out.Gold = Pricing.Apply(Out.Gold, Out.Material); // #47 slice F6a: the empire tree's forge gold nodes.
	Out.GoldHeld = FMath::Max<int64>(0, GoldHeld);

	// THE PIECES IMPRINT TAKES, BY THE SAME CHECK (the coordinating session, 2026-12-17).
	if (!CataclysmForgeImprintPieces::PieceTakesAnImprint(Item, GearRarityTable, Out))
	{
		return Out;
	}
	if (Positive.IsNone() || !Learned.Contains(Positive))
	{
		Out.Refusal = TEXT("That enchantment is not learned. Dismantle a piece that has it.");
		return Out;
	}
	if (!Offered.Contains(Positive))
	{
		Out.Refusal = TEXT("That piece cannot take that enchantment.");
		return Out;
	}
	if (Out.MaterialHeld < 1)
	{
		Out.Refusal = TEXT("Imprinting a chosen enchantment takes an Aetherial Shard; 0 held.");
		return Out;
	}
	if (Out.GoldHeld < Out.Gold)
	{
		Out.Refusal = GoldRefusal(TEXT("Imprinting a chosen enchantment"), Out.Gold, Out.GoldHeld);
		return Out;
	}
	Out.bPossible = true;
	return Out;
}

bool UCataclysmForge::DrawChosenEnchantment(const FCataclysmItem& Item, FName Positive, const UDataTable* BaseTable,
											const UDataTable* PositiveTable, const UDataTable* NegativeTable,
											int32 WalkSeedMask, int32 Day, FCataclysmRolledEnchantment& OutPair,
											FRandomStream& OutStream)
{
	// SLICE F2'S SLOT AND SEED, its index the pairs the item holds before the craft, as an imprint's.
	const FString Slot = SlotOf(Item, BaseTable);
	if (Slot.IsEmpty())
	{
		return false;
	}
	FRandomStream Stream(AffixCraftSeed(Item, ChosenEnchantmentSalt, Item.Enchantments.Num(), WalkSeedMask, Day));
	if (!UCataclysmDropRoll::DrawChosenPair(PositiveTable, NegativeTable, Positive, Slot, Item.Enchantments, Stream,
											OutPair))
	{
		return false;
	}
	OutStream = Stream;
	return true;
}

bool UCataclysmForge::DrawChangedNegative(const FCataclysmItem& Item, int32 Pair, const UDataTable* BaseTable,
										  const UDataTable* PositiveTable, const UDataTable* NegativeTable,
										  int32 WalkSeedMask, int32 Day, FCataclysmRolledEnchantment& OutPair)
{
	// SLICE F2'S SLOT AND SEED, its index the pair changed.
	const FString Slot = SlotOf(Item, BaseTable);
	if (Slot.IsEmpty())
	{
		return false;
	}
	FRandomStream Stream(AffixCraftSeed(Item, ChangeNegativeSalt, Pair, WalkSeedMask, Day));
	return UCataclysmDropRoll::DrawReplacementNegative(PositiveTable, NegativeTable, Slot, Item.Enchantments, Pair,
													   Stream, OutPair);
}

FString UCataclysmForge::EnchantmentWorkQuestion(const FCataclysmForgeEnchantmentWork& Plan, const FString& Named)
{
	const FString Cost = FString::Printf(TEXT("%s, residue %d to %d, %d day%s of the run"),
										 *ACataclysmDroppedItem::GoldName(Plan.Gold), FMath::RoundToInt(Plan.ResidueBefore),
										 FMath::RoundToInt(Plan.ResidueAfter), RunDaysFor(Plan.Days),
										 RunDaysFor(Plan.Days) == 1 ? TEXT("") : TEXT("s"));
	if (Plan.bImprint && Plan.bChosen)
	{
		// THE CHOSEN ENCHANTMENT, named (crafting slice 4, issue #2919); its drawback is drawn, or is the set's own.
		return FString::Printf(TEXT("Press again to imprint \"%s\": one Aetherial Shard, %s; the piece becomes %s, keeps "
									"its four affixes, and %s."),
							   *Named, *Cost, *UCataclysmGems::RarityName(Plan.RarityAfter),
							   Plan.bSetsDrawback ? TEXT("takes the set's own drawback") : TEXT("the drawback is drawn at random"));
	}
	if (Plan.bImprint)
	{
		return FString::Printf(TEXT("Press again to imprint an enchantment: one Aetherial Shard, %s; the piece becomes "
									"%s, keeps its four affixes, and the enchantment is drawn at random."),
							   *Cost, *UCataclysmGems::RarityName(Plan.RarityAfter));
	}
	return FString::Printf(TEXT("Press again to change the drawback of %s: one Regret Essence, %s; a different drawback "
								"is drawn at random."),
						   *Named, *Cost);
}

int32 UCataclysmForge::SoulForgeLevels(const FCataclysmItem& Item, int32 ToLevel, float Chance, int32 WalkSeedMask,
									   int32 Day)
{
	// AT +9 THE DRAW IS NOT MADE (R7): "up to the maximum of 10".
	if (Chance <= 0.0f || ToLevel >= UCataclysmItemValues::MaxGearLevel)
	{
		return 1;
	}
	FRandomStream Stream(AffixCraftSeed(Item, SoulForgeSalt, Item.GearLevel, WalkSeedMask, Day));
	return Stream.GetFraction() < Chance ? 2 : 1;
}

bool UCataclysmForge::EnchantCritical(const FCataclysmItem& Item, int32 Index, float Chance, int32 WalkSeedMask,
									  int32 Day, FRandomStream& OutStream)
{
	OutStream = FRandomStream(AffixCraftSeed(Item, EnchantCriticalSalt, Index, WalkSeedMask, Day));
	if (Chance <= 0.0f)
	{
		return false;
	}
	return OutStream.GetFraction() < Chance;
}

FCataclysmRolledEnchantment UCataclysmForge::LuckyRolls(const FCataclysmRolledEnchantment& Drawn, bool bPositiveToo,
														FRandomStream& Stream)
{
	// THE HIGHER POSITIVE AND THE LOWER NEGATIVE (R1). The two draws are made in that order whether or not the positive
	// is kept, so a change's negative is drawn from the same place in the stream as an imprint's.
	FCataclysmRolledEnchantment Out = Drawn;
	const float SecondPositive = Stream.GetFraction();
	const float SecondNegative = Stream.GetFraction();
	if (bPositiveToo)
	{
		Out.PositiveRoll = FMath::Max(Drawn.PositiveRoll, SecondPositive);
	}
	Out.NegativeRoll = FMath::Min(Drawn.NegativeRoll, SecondNegative);
	return Out;
}

FString UCataclysmForge::MilestoneChanceText(float Chance, bool bUpgrade)
{
	if (Chance <= 0.0f)
	{
		return FString();
	}
	const int32 Percent = FMath::RoundToInt(Chance * 100.0f);
	return bUpgrade
		? FString::Printf(TEXT(" The Soul Forge: a %d%% chance it rises two levels instead of one."), Percent)
		: FString::Printf(TEXT(" The Master Tinkerer: a %d%% chance of a critical success, its rolls drawn twice with the "
							   "better kept, taking no days."),
						  Percent);
}

int32 UCataclysmForge::PenaltyDaysFor(float Residue)
{
	return FMath::FloorToInt(FMath::Max(0.0f, Residue) / ResiduePerPenaltyDay);
}

FCataclysmForgeOptionEffect UCataclysmForge::OptionsOn(float ResidueBefore, float ResidueAfter, int32 Days, int64 CraftGold,
													   const FCataclysmForgeCraftOptions& Options, int32 StabilizersHeld,
													   int32 ShardsHeld, int32 DifficultyTier, int64 GoldHeld,
	const FCataclysmForgePricing& Pricing, const FCataclysmForgeCosts& Costs)
{
	FCataclysmForgeOptionEffect Out;
	Out.ResidueAfter = ResidueAfter;
	Out.Days = Days;
	const float Added = ResidueAfter - ResidueBefore;
	// THE EMPIRE TREE'S RESIDUE NODES ON WHAT THE CRAFT ADDS (slice C1), applied with the options' below and said apart.
	const float TreeShare = Added > 0.0f ? FMath::Max(0.0f, Costs.ResidueFactor) : 1.0f;

	// A CHAOS STABILIZER HALVES WHAT THE CRAFT ADDS, CERTAINLY (Q27). The days and the craft's gold are read from the
	// residue before the craft, so they do not change.
	if (Options.bChaosStabilizer)
	{
		if (StabilizersHeld < 1)
		{
			Out.bPossible = false;
			Out.Refusal = TEXT("A Chaos Stabilizer is asked for; 0 held.");
			return Out;
		}
		if (Added <= 0.0f)
		{
			Out.bPossible = false;
			Out.Refusal = TEXT("This craft adds no residue for a Chaos Stabilizer to halve.");
			return Out;
		}
		Out.bStabilizerUsed = true;
		Out.ResidueAfter = ResidueBefore + Added * StabilizedResidueShare;
		Out.ResidueSaved = ResidueAfter - Out.ResidueAfter;
		// STABLE COMPOUNDS (slice C1): "reduces CR gain by an additional 2.5% per point", off the Stabilizer's share.
		if (Costs.StabilizerShareReduced > 0.0f)
		{
			Out.ResidueAfter =
				ResidueBefore + Added * FMath::Max(0.0f, StabilizedResidueShare - Costs.StabilizerShareReduced);
			Out.ResidueSaved = ResidueAfter - Out.ResidueAfter;
		}
		// ITS ROW'S BASE GOLD THROUGH `GoldFor`, ONCE (G1).
		const int64 GoldBeforeTheStabilizer = Out.Gold;
		Out.Gold += GoldFor(BaseGoldOf(ReduceResidueGainOperationRow, BaseGoldFor(0)), ResidueBefore, DifficultyTier);
		// #47 SLICE F6a, RULING B: discounted at the Chaos Stabilizer's own tier, with the craft's Forge Upgrades roll.
		Out.Gold = GoldBeforeTheStabilizer
			+ Pricing.Apply(Out.Gold - GoldBeforeTheStabilizer, FName(ChaosStabilizerRow));
		Out.Materials.Add({FName(ChaosStabilizerRow), 1});
	}

	// EACH TAINTED SHARD REMOVES ONE DAY OF THE RUN, after `RunDaysFor` below, and never below one day (the coordinating
	// session's ruling of 2026-12-20, under the consistency rule: a shard is never spent for nothing). Only a craft whose
	// residue carries a penalty day may take one, as before (Q24, G2).
	const int32 Shards = FMath::Max(0, Options.TaintedShards);
	if (Shards > 0)
	{
		const int32 Penalty = PenaltyDaysFor(ResidueBefore);
		if (ShardsHeld < Shards)
		{
			Out.bPossible = false;
			Out.Refusal = FString::Printf(TEXT("%d Tainted Shard%s asked for; %d held."), Shards, Shards == 1 ? TEXT(" is") : TEXT("s are"),
										  FMath::Max(0, ShardsHeld));
			return Out;
		}
		if (Penalty <= 0)
		{
			Out.bPossible = false;
			Out.Refusal = TEXT("This craft has no day of the residue's penalty for a Tainted Shard to remove.");
			return Out;
		}
		Out.ShardsUsed = Shards;
		// ITS ROW'S BASE GOLD THROUGH `GoldFor`, ONCE PER SHARD (G1).
		const int64 GoldBeforeTheShards = Out.Gold;
		Out.Gold += GoldFor(BaseGoldOf(AccelerateCraftOperationRow, BaseGoldFor(0)), ResidueBefore, DifficultyTier) * Shards;
		// #47 SLICE F6a, RULING B: discounted at the Tainted Shard's own tier, with the craft's Forge Upgrades roll.
		Out.Gold = GoldBeforeTheShards + Pricing.Apply(Out.Gold - GoldBeforeTheShards, FName(TaintedShardRow));
		Out.Materials.Add({FName(TaintedShardRow), Shards});
	}

	// THE EMPIRE TREE'S CRAFTING NODES, AFTER THE OPTIONS (slices C1 and C2): what the options alone give is kept for
	// their sentences, then the residue they leave is taken down by the tree's factor (multiplied: D9), Master's Touch
	// leaves it at 0, and the forge days take the day nodes, before the fifth and the Tainted Shards.
	Out.OptionsResidueAfter = Out.ResidueAfter;
	Out.OptionsDays = Out.Days;
	Out.ResidueAfter = ResidueBefore + (Out.ResidueAfter - ResidueBefore) * TreeShare;
	if (Costs.bResidueReset)
	{
		Out.ResidueAfter = 0.0f;
		Out.bResidueReset = true;
	}
	Out.Days = TreeDaysFor(Out.Days, Costs);
	// THE RUN'S DAYS, A FIFTH OF THE FORGE DAYS, AT LEAST ONE (the owner's ruling of 2026-12-20, `RunDaysFor`).
	Out.Days = RunDaysFor(Out.Days);
	Out.DaysBeforeTheShards = Out.Days;

	// THE TAINTED SHARDS' DAYS OF THE RUN: at most down to one day; a craft at one day takes none.
	if (Shards > 0)
	{
		const int32 Most = FMath::Max(0, Out.Days - 1) / DaysPerTaintedShard;
		if (Most <= 0)
		{
			Out.bPossible = false;
			Out.Refusal = TEXT("This craft takes 1 day of the run, the fewest a craft can take, so a Tainted Shard has no "
							   "day to remove.");
			return Out;
		}
		if (Shards > Most)
		{
			Out.bPossible = false;
			Out.Refusal = FString::Printf(TEXT("This craft takes %d days of the run and cannot take fewer than 1, so at most "
											   "%d Tainted Shard%s can be used."),
										  Out.Days, Most, Most == 1 ? TEXT("") : TEXT("s"));
			return Out;
		}
		Out.DaysSaved = Shards * DaysPerTaintedShard;
		Out.Days -= Out.DaysSaved;
	}

	// THE GOLD, THE CRAFT'S AND THE OPTIONS' TOGETHER.
	if (Out.Gold > 0 && FMath::Max<int64>(0, GoldHeld) < CraftGold + Out.Gold)
	{
		Out.bPossible = false;
		Out.Refusal = GoldRefusal(TEXT("The craft with its options"), CraftGold + Out.Gold, GoldHeld);
	}
	return Out;
}

FString UCataclysmForge::OptionsQuestion(const FCataclysmForgeOptionEffect& Effect, float ResidueBefore,
										 float PlanResidueAfter, int32 PlanDays)
{
	// A RESIDUE AS THE SCREEN SAYS IT: whole when it is whole, else to one place, since a halved craft can add a half.
	const auto Residue = [](float Value)
	{
		return FMath::IsNearlyEqual(Value, FMath::RoundToFloat(Value), 0.01f)
			? FString::Printf(TEXT("%d"), FMath::RoundToInt(Value))
			: FString::Printf(TEXT("%.1f"), Value);
	};
	FString Out;
	if (Effect.bStabilizerUsed)
	{
		Out += FString::Printf(TEXT(" With a Chaos Stabilizer: residue %s to %s, not %s."), *Residue(ResidueBefore),
							   *Residue(Effect.OptionsResidueAfter), *Residue(PlanResidueAfter));
	}
	if (Effect.ShardsUsed > 0)
	{
		// DAYS OF THE RUN on both sides, after the empire tree's day nodes: the shards act last (2026-12-20).
		Out += FString::Printf(TEXT(" With %d Tainted Shard%s: %d day%s, not %d."), Effect.ShardsUsed,
							   Effect.ShardsUsed == 1 ? TEXT("") : TEXT("s"), Effect.Days,
							   Effect.Days == 1 ? TEXT("") : TEXT("s"), Effect.DaysBeforeTheShards);
	}
	if (Effect.Gold > 0)
	{
		Out += FString::Printf(TEXT(" The options cost %s more."), *ACataclysmDroppedItem::GoldName(Effect.Gold));
	}
	return Out;
}

FCataclysmForgeCleanse UCataclysmForge::CleanseOf(const FCataclysmItem& Item, int32 EssenceHeld, int32 DifficultyTier,
												  int64 GoldHeld,
	const FCataclysmForgePricing& Pricing, const FCataclysmForgeCosts& Costs)
{
	FCataclysmForgeCleanse Out;
	Out.Material = FName(PurifiedEssenceRow);
	Out.MaterialHeld = FMath::Max(0, EssenceHeld);
	Out.ResidueBefore = Item.Residue;
	Out.ResidueAfter = FMath::Max(0.0f, Item.Residue) * CleansedResidueShare;
	// "1 day per 500 CR", A PART COUNTING AS A DAY, AND AT LEAST ONE (Q25).
	Out.Days = FMath::Max(1, FMath::CeilToInt(FMath::Max(0.0f, Item.Residue) / ResiduePerCleanseDay));
	// THE EMPIRE TREE'S CRAFTING NODES (slices C1, C2): the cleanse adds no residue for the residue nodes to take, but
	// Master's Touch can leave it at 0 and the day nodes take its days, as every forge item craft's (G1, G2).
	Out.DaysBeforeTheTree = Out.Days;
	Out.Days = TreeDaysFor(Out.Days, Costs);
	// THE RUN'S DAYS, A FIFTH OF THE FORGE DAYS, AT LEAST ONE (the owner's ruling of 2026-12-20, `RunDaysFor`).
	Out.Days = RunDaysFor(Out.Days);
	if (Costs.bResidueReset)
	{
		Out.ResidueAfter = 0.0f;
		Out.bResidueReset = true;
	}
	Out.Gold = GoldFor(BaseGoldOf(CleanseOperationRow, BaseGoldFor(1)), Item.Residue, DifficultyTier);
	Out.Gold = Pricing.Apply(Out.Gold, Out.Material); // #47 slice F6a: the empire tree's forge gold nodes.
	Out.GoldHeld = FMath::Max<int64>(0, GoldHeld);

	if (Item.Base.IsNone())
	{
		Out.Refusal = TEXT("There is nothing there to cleanse.");
		return Out;
	}
	if (Item.Residue <= 0.0f)
	{
		Out.Refusal = TEXT("That piece carries no residue.");
		return Out;
	}
	if (Out.MaterialHeld < 1)
	{
		Out.Refusal = TEXT("Cleansing takes a Purified Essence; 0 held.");
		return Out;
	}
	if (Out.GoldHeld < Out.Gold)
	{
		Out.Refusal = GoldRefusal(TEXT("Cleansing"), Out.Gold, Out.GoldHeld);
		return Out;
	}
	Out.bPossible = true;
	return Out;
}

FString UCataclysmForge::CleanseQuestion(const FCataclysmForgeCleanse& Plan)
{
	return FString::Printf(TEXT("Press again to cleanse half the residue: one Purified Essence, %s, residue %d to %d, %d day%s "
								"of the run."),
						   *ACataclysmDroppedItem::GoldName(Plan.Gold), FMath::RoundToInt(Plan.ResidueBefore),
						   FMath::RoundToInt(Plan.ResidueAfter), Plan.Days, Plan.Days == 1 ? TEXT("") : TEXT("s"));
}

float UCataclysmForge::DismantleFragmentsFor(ECataclysmRarity Rarity)
{
	// N4, RULED 2026-11-22: flat for the four ordinary rungs, so the fragments' share of material drops stays at about 25%
	// at every tier, rising only from Legendary.
	switch (Rarity)
	{
	case ECataclysmRarity::Legendary:	return 0.1f;
	case ECataclysmRarity::Mythical:	return 0.2f;
	case ECataclysmRarity::Ascendant:	return 0.4f;
	case ECataclysmRarity::Cataclysmic:	return 0.8f;
	default:							return 0.06f;
	}
}

float UCataclysmForge::DismantleStonesFor(ECataclysmRarity Rarity)
{
	// SECTION 8 (a), RULED 2026-11-22: about +48%, +39% and +27% of stone income at tiers 1, 4 and 8 if every gear drop
	// is dismantled, and days stay the limit on levelling at every tier.
	switch (Rarity)
	{
	case ECataclysmRarity::Legendary:	return 0.05f;
	case ECataclysmRarity::Mythical:	return 0.1f;
	case ECataclysmRarity::Ascendant:	return 0.2f;
	case ECataclysmRarity::Cataclysmic:	return 0.4f;
	default:							return 0.025f;
	}
}

float UCataclysmForge::DismantleIncreaseFor(ECataclysmRarity Rarity, float SalvageIncrease, float DisassemblyIncrease)
{
	const bool bMasterfulOrAbove = static_cast<uint8>(Rarity) >= static_cast<uint8>(DisassemblyExpertLowestRarity);
	return FMath::Max(0.0f, SalvageIncrease) + (bMasterfulOrAbove ? FMath::Max(0.0f, DisassemblyIncrease) : 0.0f);
}

FCataclysmForgeDismantle UCataclysmForge::DismantleOf(const FCataclysmItem& Item, float SalvageIncrease,
													  float DisassemblyIncrease, const UDataTable* GearRarityTable)
{
	FCataclysmForgeDismantle Out;
	if (Item.Base.IsNone())
	{
		Out.Refusal = TEXT("There is nothing there to dismantle.");
		return Out;
	}
	if (Item.bMadeAtCreation)
	{
		Out.Refusal = TEXT("The weapon made at creation is the character's own; the forge does not dismantle it.");
		return Out;
	}
	if (!UCataclysmItemValues::RarityOf(Item.EnchantmentCount, Item.Affixes.Num(), Out.Rarity))
	{
		Out.Refusal = TEXT("That piece has no rarity, so there is nothing to dismantle it into.");
		return Out;
	}
	if (GearRarityTable == nullptr)
	{
		Out.Refusal = TEXT("The gear rarity table could not be read, so what the piece was raised through is not known.");
		return Out;
	}

	// THE DRAWN YIELDS' CHANCES, each raised by the two nodes (N6, N7); the refund is not (ruled 2026-11-22).
	Out.Increase = DismantleIncreaseFor(Out.Rarity, SalvageIncrease, DisassemblyIncrease);
	const float Raised = 1.0f + Out.Increase;
	Out.FragmentsExpected = DismantleFragmentsFor(Out.Rarity) * Raised;
	Out.DustExpected = DismantleDustPerSocket * static_cast<float>(Item.Sockets.Num()) * Raised;
	Out.StonesExpected = DismantleStonesFor(Out.Rarity) * Raised;

	// THE REFUND: one stone of each level raised through, from where the piece arrived. A piece saved before
	// `GearLevelAtDrop` existed reads the gate of its present rarity, so it never refunds more than was spent.
	Out.RefundFromLevel = Item.GearLevelAtDrop >= 0
		? Item.GearLevelAtDrop
		: UCataclysmDropRoll::GearLevelGateFor(GearRarityTable, Out.Rarity);
	for (int32 Level = Out.RefundFromLevel + 1; Level <= Item.GearLevel; ++Level)
	{
		const FName Stone = StoneFor(Level);
		if (!Stone.IsNone())
		{
			Out.RefundStones.Add(Stone);
		}
	}

	// THE SOCKETED GEMS, back to the bag.
	for (const FCataclysmSocket& Socket : Item.Sockets)
	{
		if (!Socket.Gem.IsNone())
		{
			Out.Gems.Add(TPair<FName, ECataclysmRarity>(Socket.Gem, Socket.GemRarity));
		}
	}
	Out.bPossible = true;
	return Out;
}

int32 UCataclysmForge::DrawWholeAndFraction(float Expected, FRandomStream& Stream)
{
	const float Clamped = FMath::Max(0.0f, Expected);
	const int32 Whole = FMath::FloorToInt(Clamped);
	// ONE DRAW ALWAYS, so the stream moves by the same amount whatever the yield and a later draw does not depend on it.
	const float Roll = Stream.FRand();
	return Whole + (Roll < Clamped - static_cast<float>(Whole) ? 1 : 0);
}

int32 UCataclysmForge::DismantleStoneTier(const FCataclysmItem& Item, int32 RunTier)
{
	return Item.TierAtDrop > 0 ? Item.TierAtDrop : FMath::Max(1, RunTier);
}

FString UCataclysmForge::TaughtText(const TArray<FCataclysmAffixTaught>& Taught, const UDataTable* AffixTable)
{
	TArray<FString> Parts;
	for (const FCataclysmAffixTaught& Each : Taught)
	{
		Parts.Add(FString::Printf(TEXT("%s to tier %d"), *AffixNameOf(Each.Affix, AffixTable), Each.ToTier));
	}
	return FString::Join(Parts, TEXT(", "));
}

int32 UCataclysmForge::KnownTierIn(const TMap<FName, int32>& Learned, FName Affix)
{
	const int32* Known = Learned.Find(Affix);
	return Known != nullptr ? FMath::Clamp(*Known, 0, UCataclysmItemValues::MaxAffixTier) : 0;
}

int32 UCataclysmForge::TierTaughtByDismantling(int32 KnownTier, int32 AffixTier)
{
	// "known tier = max(known + 1, the affix's tier), at most 7" (#2919, recorded 2026-12-17).
	const int32 Known = FMath::Clamp(KnownTier, 0, UCataclysmItemValues::MaxAffixTier);
	return FMath::Min(UCataclysmItemValues::MaxAffixTier, FMath::Max(Known + 1, AffixTier));
}

TArray<FCataclysmAffixTaught> UCataclysmForge::TaughtByDismantling(const FCataclysmItem& Item,
																	const TMap<FName, int32>& Learned)
{
	TArray<FCataclysmAffixTaught> Out;
	TMap<FName, int32> Now = Learned;
	// EVERY AFFIX ON THE PIECE, DROPPED OR CRAFTED ALIKE, since a player cannot tell them apart (the coordinating session,
	// 2026-12-16, under the owner's rule that players must not have to discover exceptions by testing). The Rough Draft
	// affix too, last, by the same rule (empire tree slices 6 and 7).
	for (const FCataclysmRolledAffix& Rolled : Item.AffixesThatCount())
	{
		if (Rolled.Affix.IsNone())
		{
			continue;
		}
		const int32 From = KnownTierIn(Now, Rolled.Affix);
		const int32 To = TierTaughtByDismantling(From, Rolled.Tier);
		if (To > From)
		{
			Now.Add(Rolled.Affix, To);
			FCataclysmAffixTaught& Taught = Out.AddDefaulted_GetRef();
			Taught.Affix = Rolled.Affix;
			Taught.FromTier = From;
			Taught.ToTier = To;
		}
	}
	return Out;
}

bool UCataclysmForge::IsLearnableEnchantment(FName Positive, const UDataTable* PositiveTable)
{
	const FCataclysmEnchantmentRow* Row = PositiveTable != nullptr && !Positive.IsNone()
		? PositiveTable->FindRow<FCataclysmEnchantmentRow>(Positive, TEXT("UCataclysmForge::IsLearnableEnchantment"),
														   /*bWarnIfMissing=*/false)
		: nullptr;
	// ONE WHOSE PICTURE IS NOT IN THE GAME YET (2026-12-23) is not taught, not listed and not offered
	// (`ChosenEnchantmentCandidatesFor` asks here too).
	if (Row == nullptr || Row->WaitsForItsLook)
	{
		return false;
	}
	// A SET BY THE ONE ROW A PIECE OF IT HOLDS, since 2026-12-30.
	return UCataclysmDropRoll::EnchantmentSetId(*Row) == 0
		|| UCataclysmDropRoll::IsTheRowASetIsHeldBy(Positive, PositiveTable);
}

TArray<FName> UCataclysmForge::EnchantmentsTaughtByDismantling(const FCataclysmItem& Item, const TArray<FName>& Learned,
																const UDataTable* PositiveTable)
{
	TArray<FName> Out;
	// EVERY ENCHANTMENT ON THE PIECE, BY ITS BENEFIT ROW; THE DRAWBACK IS NOT LEARNED (#2919, recorded 2026-12-17).
	for (const FCataclysmRolledEnchantment& Pair : Item.Enchantments)
	{
		if (IsLearnableEnchantment(Pair.Positive, PositiveTable) && !Learned.Contains(Pair.Positive)
			&& !Out.Contains(Pair.Positive))
		{
			Out.Add(Pair.Positive);
		}
	}
	return Out;
}

FString UCataclysmForge::EnchantmentTextOf(FName Positive, const UDataTable* PositiveTable)
{
	const FCataclysmEnchantmentRow* Row = PositiveTable != nullptr && !Positive.IsNone()
		? PositiveTable->FindRow<FCataclysmEnchantmentRow>(Positive, TEXT("UCataclysmForge::EnchantmentTextOf"),
														   /*bWarnIfMissing=*/false)
		: nullptr;
	return Row != nullptr ? Row->Effect : Positive.ToString();
}

FString UCataclysmForge::TaughtText(const TArray<FCataclysmAffixTaught>& Taught, const UDataTable* AffixTable,
									const TArray<FName>& Enchantments, const UDataTable* PositiveTable)
{
	TArray<FString> Parts;
	const FString Affixes = TaughtText(Taught, AffixTable);
	if (!Affixes.IsEmpty())
	{
		Parts.Add(Affixes);
	}
	for (const FName Positive : Enchantments)
	{
		Parts.Add(FString::Printf(TEXT("the enchantment \"%s\""), *EnchantmentTextOf(Positive, PositiveTable)));
	}
	return FString::Join(Parts, TEXT("; "));
}

void UCataclysmForge::DrawDismantle(FCataclysmForgeDismantle& Plan, const UDataTable* MaterialTierTable, float MagicFind,
								   int32 StoneTier, FRandomStream& Stream)
{
	Plan.Fragments = DrawWholeAndFraction(Plan.FragmentsExpected, Stream);
	Plan.Dust = DrawWholeAndFraction(Plan.DustExpected, Stream);
	const int32 Stones = DrawWholeAndFraction(Plan.StonesExpected, Stream);
	// EACH BASE STONE AS A MATERIAL DROP ROLLS ONE: its material tier, then one of that tier's two stones evenly, held at
	// the best stone that can drop at the piece's tier (section 8). Tier t holds stones +(2t - 1) and +2t
	// (`game/Data/CraftingMaterials.csv`).
	const int32 Cap = UCataclysmDropRoll::MaxUpgradeStoneOnADrop(StoneTier);
	Plan.BaseStones.Reset();
	for (int32 Each = 0; Each < Stones; ++Each)
	{
		const int32 MaterialTier = FMath::Clamp(
			UCataclysmDropRoll::RollMaterialTier(MaterialTierTable, MagicFind, Stream), 1, (HighestStone + 1) / 2);
		const int32 Level = 2 * MaterialTier - 1 + Stream.RandRange(0, 1);
		const FName Stone = StoneFor(FMath::Min(Level, Cap));
		if (!Stone.IsNone())
		{
			Plan.BaseStones.Add(Stone);
		}
	}
	Plan.bDrawn = true;
}

namespace
{
	/** A stone's level from its row key, `Material_Upgrade_Stone_<level>`; 0 for any other row. */
	int32 DismantleStoneLevel(FName Stone)
	{
		FString Text = Stone.ToString();
		return Text.RemoveFromStart(TEXT("Material_Upgrade_Stone_")) ? FCString::Atoi(*Text) : 0;
	}

	/** "4 upgrade stones (+1 to +4)", or "1 upgrade stone (+3)", for stones each of one level. */
	FString DismantleStoneWords(const TArray<FName>& Stones)
	{
		TArray<int32> Levels;
		for (const FName& Stone : Stones)
		{
			Levels.Add(DismantleStoneLevel(Stone));
		}
		Levels.Sort();
		const FString Count = FString::Printf(TEXT("%d upgrade stone%s"), Levels.Num(), Levels.Num() == 1 ? TEXT("") : TEXT("s"));
		if (Levels.Num() == 0)
		{
			return Count;
		}
		TArray<FString> Each;
		for (const int32 Level : Levels)
		{
			Each.Add(FString::Printf(TEXT("+%d"), Level));
		}
		return FString::Printf(TEXT("%s (%s)"), *Count, *FString::Join(Each, TEXT(", ")));
	}
}

FString UCataclysmForge::DismantleQuestion(const FCataclysmForgeDismantle& Plan, const FString& Named)
{
	TArray<FString> Certain;
	if (Plan.Gems.Num() > 0)
	{
		Certain.Add(FString::Printf(TEXT("%d gem%s"), Plan.Gems.Num(), Plan.Gems.Num() == 1 ? TEXT("") : TEXT("s")));
	}
	if (Plan.RefundStones.Num() > 0)
	{
		Certain.Add(DismantleStoneWords(Plan.RefundStones));
	}
	const FString Back = Certain.Num() > 0
		? FString::Printf(TEXT("gives back %s, and "), *FString::Join(Certain, TEXT(" and ")))
		: FString(TEXT("gives "));
	return FString::Printf(TEXT("Press again to dismantle %s: it is destroyed, and %sabout %.2f Schematic Fragments, %.2f "
								"Dismantling Dust and %.2f upgrade stones drawn at random. No gold, no days."),
						   *Named, *Back, Plan.FragmentsExpected, Plan.DustExpected, Plan.StonesExpected);
}

FString UCataclysmForge::DismantleGiven(const FCataclysmForgeDismantle& Done)
{
	TArray<FString> Parts;
	if (Done.Fragments > 0)
	{
		Parts.Add(FString::Printf(TEXT("%d Schematic Fragment%s"), Done.Fragments, Done.Fragments == 1 ? TEXT("") : TEXT("s")));
	}
	if (Done.Dust > 0)
	{
		Parts.Add(FString::Printf(TEXT("%d Dismantling Dust"), Done.Dust));
	}
	TArray<FName> Stones = Done.RefundStones;
	Stones.Append(Done.BaseStones);
	if (Stones.Num() > 0)
	{
		Parts.Add(DismantleStoneWords(Stones));
	}
	for (const TPair<FName, ECataclysmRarity>& Gem : Done.Gems)
	{
		Parts.Add(FString::Printf(TEXT("%s (%s)"), *UCataclysmGems::NameOf(Gem.Key), *UCataclysmGems::RarityName(Gem.Value)));
	}
	return Parts.Num() > 0 ? FString::Join(Parts, TEXT(", ")) : FString(TEXT("nothing"));
}

FString UCataclysmForge::NameOf(const FCataclysmItem& Item, const UDataTable* BaseTable, const UDataTable* AffixTable)
{
	// ITS WHOLE NAME, AND ELSE ITS BASE'S NAME: `UCataclysmItemName::NameOf` names only an item with a rarity, and a
	// piece with no affix and no enchantment -- the starting weapon -- has none, so its inventory cell calls it by its
	// base's `BaseName`, "Greataxe", and so does this. The row key only for a base the table does not hold.
	FString Name = UCataclysmItemName::NameOf(Item, BaseTable, AffixTable);
	if (Name.IsEmpty() && BaseTable)
	{
		if (const FCataclysmItemBaseRow* Row = BaseTable->FindRow<FCataclysmItemBaseRow>(
				Item.Base, TEXT("UCataclysmForge::NameOf"), /*bWarnIfMissing=*/false))
		{
			Name = Row->BaseName;
		}
	}
	return Name.IsEmpty() ? Item.Base.ToString() : Name;
}
