// Copyright Stephen Dubois. All Rights Reserved.

#include "Player/CataclysmEmpireTree.h"
#include "Data/CataclysmCityUpgradeMapping.h"
#include "Data/CataclysmDataRows.h"
#include "DayClock/CataclysmDayClock.h"
#include "Empire/CataclysmCityUpgrade.h"
#include "Empire/CataclysmEmpireRun.h"
#include "Empire/CataclysmSurge.h"
#include "Engine/DataTable.h"

const FString UCataclysmEmpireTree::CentreBranch = TEXT("Centre");
const FString UCataclysmEmpireTree::BasicKind = TEXT("basic");
const FString UCataclysmEmpireTree::KeystoneKind = TEXT("keystone");
const FString UCataclysmEmpireTree::CapstoneKind = TEXT("capstone");
const FString UCataclysmEmpireTree::TreasurerBranch = TEXT("Treasurer");

// A NAMED NAMESPACE AND NOT AN UNNAMED ONE. `CataclysmPassiveTree.cpp` has helpers of the same names in its unnamed
// namespace, and a unity build may compile both files as one, where two unnamed namespaces are one namespace and the
// helpers would be defined twice.
namespace CataclysmEmpireTreeTables
{
	const TCHAR* NodeAssetPath = TEXT("/Game/Data/DT_EmpireTreeNodes.DT_EmpireTreeNodes");
	const TCHAR* EdgeAssetPath = TEXT("/Game/Data/DT_EmpireTreeEdges.DT_EmpireTreeEdges");
	const TCHAR* EffectAssetPath = TEXT("/Game/Data/DT_EmpireTreeEffects.DT_EmpireTreeEffects");
	const TCHAR* DecorationAssetPath = TEXT("/Game/Data/DT_EmpireTreeDecorations.DT_EmpireTreeDecorations");

	/**
	 * Kept alive deliberately, as `UCataclysmPassiveTree` keeps its tables: nothing else references the asset, so
	 * garbage collection would otherwise take it back and the next question would pay the load again.
	 */
	TWeakObjectPtr<const UDataTable> CachedNodes;
	TWeakObjectPtr<const UDataTable> CachedEdges;
	TWeakObjectPtr<const UDataTable> CachedEffects;
	TWeakObjectPtr<const UDataTable> CachedDecorations;

	const UDataTable* LoadAndKeep(const TCHAR* Path, TWeakObjectPtr<const UDataTable>& Cache)
	{
		if (Cache.IsValid())
		{
			return Cache.Get();
		}

		const UDataTable* Table = LoadObject<UDataTable>(nullptr, Path);
		if (Table)
		{
			const_cast<UDataTable*>(Table)->AddToRoot();
			Cache = Table;
		}
		return Table;
	}

	void ForEachNode(const UDataTable* Table,
					 const TFunctionRef<void(FName, const FCataclysmEmpireTreeNodeRow&)>& Visit)
	{
		if (!Table)
		{
			return;
		}

		for (const TPair<FName, uint8*>& Pair : Table->GetRowMap())
		{
			if (const FCataclysmEmpireTreeNodeRow* Row = reinterpret_cast<const FCataclysmEmpireTreeNodeRow*>(Pair.Value))
			{
				Visit(Pair.Key, *Row);
			}
		}
	}

	void ForEachEdge(const UDataTable* Table, const TFunctionRef<void(const FCataclysmEmpireTreeEdgeRow&)>& Visit)
	{
		if (!Table)
		{
			return;
		}

		for (const TPair<FName, uint8*>& Pair : Table->GetRowMap())
		{
			if (const FCataclysmEmpireTreeEdgeRow* Row = reinterpret_cast<const FCataclysmEmpireTreeEdgeRow*>(Pair.Value))
			{
				Visit(*Row);
			}
		}
	}

	/** One of a row's three option fields, by option number 1 to 3; empty for any other number. */
	const FString& OptionField(const FCataclysmEmpireTreeNodeRow& Row, int32 Option, bool bWaitsOn)
	{
		static const FString Nothing;
		switch (Option)
		{
		case 1: return bWaitsOn ? Row.Option1WaitsOn : Row.Option1Name;
		case 2: return bWaitsOn ? Row.Option2WaitsOn : Row.Option2Name;
		case 3: return bWaitsOn ? Row.Option3WaitsOn : Row.Option3Name;
		default: return Nothing;
		}
	}

	bool IsCentreCapstone(const FCataclysmEmpireTreeNodeRow& Row)
	{
		return Row.Kind == UCataclysmEmpireTree::CapstoneKind && Row.Branch == UCataclysmEmpireTree::CentreBranch;
	}
}

// EVERY HELPER IS NAMED WITH ITS NAMESPACE BELOW, AND THERE IS NO `using namespace`. In a unity build a using
// directive here would reach the files compiled after this one and make their own helpers of the same names ambiguous.

// ---------------------------------------------------------------------------
// Reading the tables
// ---------------------------------------------------------------------------

const UDataTable* UCataclysmEmpireTree::LoadNodeTable()
{
	return CataclysmEmpireTreeTables::LoadAndKeep(CataclysmEmpireTreeTables::NodeAssetPath,
												  CataclysmEmpireTreeTables::CachedNodes);
}

const UDataTable* UCataclysmEmpireTree::LoadEdgeTable()
{
	return CataclysmEmpireTreeTables::LoadAndKeep(CataclysmEmpireTreeTables::EdgeAssetPath,
												  CataclysmEmpireTreeTables::CachedEdges);
}

const UDataTable* UCataclysmEmpireTree::LoadDecorationTable()
{
	return CataclysmEmpireTreeTables::LoadAndKeep(CataclysmEmpireTreeTables::DecorationAssetPath,
												  CataclysmEmpireTreeTables::CachedDecorations);
}

const UDataTable* UCataclysmEmpireTree::LoadEffectTable()
{
	return CataclysmEmpireTreeTables::LoadAndKeep(CataclysmEmpireTreeTables::EffectAssetPath,
												  CataclysmEmpireTreeTables::CachedEffects);
}

// ---------------------------------------------------------------------------
// What the city nodes add up to -- issue #2741 slice 3a
// ---------------------------------------------------------------------------

// WHAT ONE ROW OF THE EFFECT TABLE IS WORTH, read the same way by `CityBonusesFor` and `PlayerBonusesFor`. A named
// namespace for the unity build's sake, as the one above.
namespace CataclysmEmpireTreeEffectRows
{
	/** A node's points, or one for an option that is chosen, or taken as the extra option (Imperial Prowess, issue
	 *  #2741 slice 8), and whose capstone's point is bought. */
	int32 PointsFor(const FCataclysmEmpireTreeEffectRow& Row, const FCataclysmPassiveAllocation& Allocation)
	{
		const FName Node(*Row.Node);
		const int32 Held = Allocation.PointsIn(Node);
		if (Row.Option == 0)
		{
			return Held;
		}
		const bool bTaken = Allocation.ChosenOptionIn(Node) == Row.Option || Allocation.ExtraOptionIn(Node) == Row.Option;
		return Held > 0 && bTaken ? 1 : 0;
	}

	/** The total, for an effect that adds: per point, times whole steps of another branch where it counts them (C3),
	 *  held at the cap where there is one. */
	float TotalFor(const UDataTable* NodeTable, const FCataclysmEmpireTreeEffectRow& Row,
				   const FCataclysmPassiveAllocation& Allocation, int32 Points)
	{
		float Total = Row.PerPoint * static_cast<float>(Points);
		if (Row.StepPoints > 0)
		{
			Total *= static_cast<float>(
				UCataclysmEmpireTree::SpentInBranch(NodeTable, Allocation, Row.StepBranch) / Row.StepPoints);
		}
		if (Row.Cap > 0.0f)
		{
			Total = FMath::Min(Total, Row.Cap);
		}
		return Total;
	}
}

FCataclysmEmpireTreeBonuses UCataclysmEmpireTree::CityBonusesFor(const UDataTable* NodeTable,
																 const UDataTable* EffectTable,
																 const FCataclysmPassiveAllocation& Allocation)
{
	FCataclysmEmpireTreeBonuses Bonuses;
	if (!NodeTable || !EffectTable)
	{
		return Bonuses;
	}

	for (const TPair<FName, uint8*>& Pair : EffectTable->GetRowMap())
	{
		const FCataclysmEmpireTreeEffectRow* Row = reinterpret_cast<const FCataclysmEmpireTreeEffectRow*>(Pair.Value);
		if (!Row)
		{
			continue;
		}

		const int32 Points = CataclysmEmpireTreeEffectRows::PointsFor(*Row, Allocation);
		if (Points <= 0)
		{
			continue;
		}

		// A COMPOUNDED EFFECT BELOW READS `PerPoint` AND `Points` RATHER THAN THE TOTAL.
		const float Total = CataclysmEmpireTreeEffectRows::TotalFor(NodeTable, *Row, Allocation, Points);
		const float Kept = FMath::Pow(FMath::Max(0.0f, 1.0f - Row->PerPoint), static_cast<float>(Points));

		switch (Row->Effect)
		{
		case ECataclysmEmpireTreeEffect::MaxDefenceAll:
			Bonuses.MaxDefenceAll += Total;
			break;
		case ECataclysmEmpireTreeEffect::MaxDefenceOutposts:
			Bonuses.MaxDefenceOutposts += Total;
			break;
		case ECataclysmEmpireTreeEffect::MaxDefenceBulwarksAndSanctuaries:
			Bonuses.MaxDefenceBulwarks += Total;
			Bonuses.MaxDefenceSanctuaries += Total;
			break;
		case ECataclysmEmpireTreeEffect::MaxDefenceSanctuaries:
			Bonuses.MaxDefenceSanctuaries += Total;
			break;
		case ECataclysmEmpireTreeEffect::MaxDefenceNearPillar:
			Bonuses.MaxDefenceNearPillar += Total;
			break;
		case ECataclysmEmpireTreeEffect::MaxDefencePerDefendedCity:
			Bonuses.MaxDefencePerDefendedCity += Total;
			break;
		case ECataclysmEmpireTreeEffect::BasePopulationAll:
			Bonuses.BasePopulationAll += Total;
			break;
		case ECataclysmEmpireTreeEffect::BasePopulationOutposts:
			Bonuses.BasePopulationOutposts += Total;
			break;
		case ECataclysmEmpireTreeEffect::BasePopulationBulwarks:
			Bonuses.BasePopulationBulwarks += Total;
			break;
		case ECataclysmEmpireTreeEffect::TotalPopulationCompounded:
			Bonuses.TotalPopulationFactor *= FMath::Pow(1.0f + Row->PerPoint, static_cast<float>(Points));
			break;
		case ECataclysmEmpireTreeEffect::TotalPopulationPerBranchStep:
			Bonuses.TotalPopulationFactor *= 1.0f + Total;
			break;
		case ECataclysmEmpireTreeEffect::DamageTakenCompounded:
			Bonuses.DamageTaken *= Kept;
			break;
		case ECataclysmEmpireTreeEffect::PopulationDamageTakenCompounded:
			Bonuses.PopulationDamageTaken *= Kept;
			break;
		case ECataclysmEmpireTreeEffect::DamageTakenAdjacentToPillarCompounded:
			Bonuses.DamageTakenAdjacentToPillar *= Kept;
			break;
		case ECataclysmEmpireTreeEffect::PopulationDamageTakenNearPillarCompounded:
			Bonuses.PopulationDamageTakenNearPillar *= Kept;
			break;
		case ECataclysmEmpireTreeEffect::DamageTakenPerActiveTypeCompounded:
			Bonuses.DamageTakenPerActiveType *= Kept;
			break;
		case ECataclysmEmpireTreeEffect::DamageTakenByLivingShare:
			Bonuses.LivingShareReductionPerPoint = Row->PerPoint;
			Bonuses.LivingSharePoints += Points;
			break;
		// IMPERIAL COMMAND'S TWO MORE UPGRADE SLOTS, the owner's text of 2026-12-17 (F10).
		case ECataclysmEmpireTreeEffect::UpgradeSlotsMore:
			Bonuses.UpgradeSlotsMore += FMath::RoundToInt(Total);
			break;
		case ECataclysmEmpireTreeEffect::DamageTakenFromCommonestType:
			Bonuses.DamageTakenFromCommonestType *= Kept;
			break;
		case ECataclysmEmpireTreeEffect::ResolveDaysAll:
		case ECataclysmEmpireTreeEffect::ResolveDaysPerBranchStep:
			Bonuses.ResolveDaysAll += Total;
			break;
		case ECataclysmEmpireTreeEffect::ResolveDaysOutposts:
			Bonuses.ResolveDaysOutposts += Total;
			break;
		case ECataclysmEmpireTreeEffect::ResolveDaysBelowTenPercent:
			Bonuses.ResolveDaysBelowTenPercent += Total;
			break;
		case ECataclysmEmpireTreeEffect::SurgeGapDays:
			Bonuses.SurgeGapDays += Total;
			break;

		// SLICE 3B, the rules that act at an event. A rule read where its event happens holds its figure here, and the
		// two counted reductions their per-clear figure, points and cap apart, because the cap is on the whole and not
		// on a point's share of it (Q1, Q2).
		case ECataclysmEmpireTreeEffect::RetakeFraction:
			Bonuses.RetakeFraction = FMath::Max(Bonuses.RetakeFraction, Row->PerPoint);
			break;
		case ECataclysmEmpireTreeEffect::OutpostDefenceRegeneration:
			Bonuses.OutpostRegeneration += Total;
			break;
		case ECataclysmEmpireTreeEffect::LowestCityRestoresDefence:
			Bonuses.LowestCityDefenceRestored += Total;
			break;
		case ECataclysmEmpireTreeEffect::LowestCityRestoresPopulation:
			Bonuses.LowestCityPopulationRestored += Total;
			break;
		// TREASURY GUARD'S RESTORE, the owner's text of 2026-12-17 (R4).
		case ECataclysmEmpireTreeEffect::LowestDefenceRestoredEveryThirtyDays:
			Bonuses.TreasuryGuardDefenceRestored += Total;
			break;
		// SLICE 9: Civic Pride, each population restore 5% larger a point (V11).
		case ECataclysmEmpireTreeEffect::PopulationRestoreIncrease:
			Bonuses.PopulationRestoreIncrease += Total;
			break;
		// SLICE 9: Economic Bailout, held or not; the run asks it where a city's defence reaches 0 (V6 to V10).
		case ECataclysmEmpireTreeEffect::CityBailout:
			Bonuses.CityBailoutPoints += Points;
			break;
		// SLICE 9: Scout Parties, the chance a clear discovers a bonus dungeon (V15).
		case ECataclysmEmpireTreeEffect::BonusDungeonChance:
			Bonuses.BonusDungeonChance += Total;
			break;
		case ECataclysmEmpireTreeEffect::DamageTakenPerClearThisSurge:
			Bonuses.ReductionPerClear = Row->PerPoint;
			Bonuses.ClearPoints += Points;
			Bonuses.ClearReductionCap = Row->Cap;
			break;
		case ECataclysmEmpireTreeEffect::DamageTakenPerCityReclaimed:
			Bonuses.ReductionPerReclaim = Row->PerPoint;
			Bonuses.ReclaimPoints += Points;
			Bonuses.ReclaimReductionCap = Row->Cap;
			break;

		// SLICE 6C. Imperial Reserve, compounded per point for each whole 100,000 tier 1 gold held (B7).
		case ECataclysmEmpireTreeEffect::DamageTakenPerHundredThousandGold:
			Bonuses.ReductionPerGoldStep = Row->PerPoint;
			Bonuses.GoldStepPoints += Points;
			Bonuses.GoldReductionCap = Row->Cap;
			break;

		// SLICE 6D. The same for each whole 50,000, held at its own cap (D9): The Gilded Path since the owner's text of
		// 2026-12-17, Treasury Guard's until then.
		case ECataclysmEmpireTreeEffect::DamageTakenPerFiftyThousandGold:
			Bonuses.ReductionPerHeldGoldStep = Row->PerPoint;
			Bonuses.HeldGoldStepPoints += Points;
			Bonuses.HeldGoldReductionCap = Row->Cap;
			break;
		case ECataclysmEmpireTreeEffect::SanctuarySurvivesAt:
			Bonuses.SanctuarySurvivesAt = FMath::Max(Bonuses.SanctuarySurvivesAt, Row->PerPoint);
			break;
		case ECataclysmEmpireTreeEffect::UpgradeEffectAfterDays:
			Bonuses.UpgradeStrengthAfterDays += Total;
			break;

		// SLICE 4, a dungeon's walk: shares of the whole, added up. Half is the most, held where the walk is read.
		case ECataclysmEmpireTreeEffect::RunTimeRemoved:
			Bonuses.RunTimeRemoved += Total;
			break;
		case ECataclysmEmpireTreeEffect::RunTimeRemovedOnFallenCities:
			Bonuses.RunTimeRemovedOnFallenCities += Total;
			break;
		// THE OWNER'S NEW PASSIVES, 2027-01-01: the three the run reads.
		case ECataclysmEmpireTreeEffect::DaysTheOthersWaitAtAClear:
			Bonuses.DaysTheOthersWaitAtAClear += Total;
			break;
		case ECataclysmEmpireTreeEffect::DungeonsStrongerByTierShare:
			Bonuses.DungeonsStrongerByTierShare += Total;
			break;
		case ECataclysmEmpireTreeEffect::ModifiersMore:
			Bonuses.ModifiersMore += FMath::RoundToInt(Total);
			break;
		case ECataclysmEmpireTreeEffect::WalkOneDayWithinDaysOfFalling:
			Bonuses.OneDayWalkWithinDaysOfFalling = FMath::RoundToInt(Row->PerPoint);
			break;
		case ECataclysmEmpireTreeEffect::RemoveAnotherDungeonChance:
			Bonuses.RemoveAnotherDungeonChance = FMath::Max(Bonuses.RemoveAnotherDungeonChance, Row->PerPoint);
			break;
		case ECataclysmEmpireTreeEffect::EmpirePointsFromClears:
			Bonuses.EmpirePointsIncrease += Total;
			break;
		default:
			break;
		}
	}
	return Bonuses;
}

FCataclysmEmpireTreePlayerBonuses UCataclysmEmpireTree::PlayerBonusesFor(const UDataTable* NodeTable,
																	   const UDataTable* EffectTable,
																	   const FCataclysmPassiveAllocation& Allocation)
{
	FCataclysmEmpireTreePlayerBonuses Bonuses;
	if (!NodeTable || !EffectTable)
	{
		return Bonuses;
	}

	for (const TPair<FName, uint8*>& Pair : EffectTable->GetRowMap())
	{
		const FCataclysmEmpireTreeEffectRow* Row = reinterpret_cast<const FCataclysmEmpireTreeEffectRow*>(Pair.Value);
		if (!Row)
		{
			continue;
		}
		const int32 Points = CataclysmEmpireTreeEffectRows::PointsFor(*Row, Allocation);
		if (Points <= 0)
		{
			continue;
		}
		const float Total = CataclysmEmpireTreeEffectRows::TotalFor(NodeTable, *Row, Allocation, Points);

		// THE EXPLORER BRANCH'S FLAT FIGURES APART FROM EVERY OTHER'S, for One-Day Specialist. Read from the node table
		// rather than named: The Hoarder is a centre capstone's option, and that is why it is not doubled.
		const bool bExplorer = BranchOf(NodeTable, FName(*Row->Node)) == TEXT("Explorer");

		switch (Row->Effect)
		{
		case ECataclysmEmpireTreeEffect::MagicFindAdded:
			(bExplorer ? Bonuses.ExplorerMagicFind : Bonuses.MagicFind) += Total;
			break;
		case ECataclysmEmpireTreeEffect::LootQuantityIncreased:
		case ECataclysmEmpireTreeEffect::LootQuantityPerBranchStep:
			(bExplorer ? Bonuses.ExplorerLootQuantity : Bonuses.LootQuantity) += Total;
			break;
		case ECataclysmEmpireTreeEffect::MovementSpeedInDungeons:
			Bonuses.MovementSpeed += Total;
			break;
		case ECataclysmEmpireTreeEffect::LootQuantityPerActiveType:
			Bonuses.LootQuantityPerActiveType += Total;
			break;

		case ECataclysmEmpireTreeEffect::LootQuantityPerPercentRunTimeRemoved:
			Bonuses.LootQuantityPerPercentRunTimeRemoved += Total;
			break;

		// THE CHARACTER'S EXPERIENCE (the owner's text of 2026-12-17).
		case ECataclysmEmpireTreeEffect::ExperiencePerActiveType:
			Bonuses.ExperiencePerActiveType += Total;
			break;
		case ECataclysmEmpireTreeEffect::MagicFindPerModifierActive:
			Bonuses.MagicFindPerModifierActive += Total;
			break;
		case ECataclysmEmpireTreeEffect::MagicFindPerFloorCleared:
			Bonuses.MagicFindPerFloorCleared += Total;
			break;
		// A DISMANTLE'S TWO NODES (#2848, slice S2), read at the forge by `UCataclysmForgeCraft::DismantlePlanFor`.
		case ECataclysmEmpireTreeEffect::DismantleMaterialsIncreased:
			Bonuses.DismantleMaterialsIncreased += Total;
			break;
		case ECataclysmEmpireTreeEffect::DismantleMaterialsIncreasedMasterfulAndAbove:
			Bonuses.DismantleMaterialsIncreasedMasterfulAndAbove += Total;
			break;
		case ECataclysmEmpireTreeEffect::MagicFindPerFiveClears:
			Bonuses.MagicFindPerFiveClears += Total;
			break;
		case ECataclysmEmpireTreeEffect::LootQuantityPerExplorerCity:
			Bonuses.LootQuantityPerExplorerCity += Total;
			break;
		case ECataclysmEmpireTreeEffect::MagicFindPerExplorerCity:
			Bonuses.MagicFindPerExplorerCity += Total;
			break;
		case ECataclysmEmpireTreeEffect::ExplorerLootDoubledAtMinimumWalk:
			Bonuses.ExplorerLootDoubledAtMinimumWalk = FMath::RoundToInt(Row->PerPoint);
			break;
		case ECataclysmEmpireTreeEffect::DamagePerKindDefeated:
			Bonuses.DamagePerKindDefeated += Total;
			break;

		// SLICE 5B. Relentless Pursuit's cap is on what the clears bring, so it is held beside the figure (D5).
		case ECataclysmEmpireTreeEffect::LootQuantityPerCleanClear:
			Bonuses.LootQuantityPerCleanClear += Row->PerPoint * static_cast<float>(Points);
			Bonuses.CleanClearCap = Row->Cap;
			break;
		case ECataclysmEmpireTreeEffect::EliteExtraItemChance:
			Bonuses.EliteExtraItemChance += Total;
			break;
		// HUNTING GROUNDS, 2026-12-30: the share of a dungeon's Commons rolled as a higher rank.
		case ECataclysmEmpireTreeEffect::CommonEnemiesRaised:
			Bonuses.CommonEnemiesRaised += Total;
			break;
		case ECataclysmEmpireTreeEffect::ExtraMaterialChance:
			Bonuses.ExtraMaterialChance += Total;
			break;
		case ECataclysmEmpireTreeEffect::LowTierMaterialExtraChance:
			Bonuses.LowTierMaterialExtraChance += Total;
			break;

		// THE OWNER'S NEW PASSIVES, 2027-01-01. A cap is on what the floors or the types bring, so it is held beside the
		// figure, as Speed Runner's is.
		case ECataclysmEmpireTreeEffect::EnemiesMore:
			Bonuses.EnemiesMore += Total;
			break;
		case ECataclysmEmpireTreeEffect::EnemiesFewer:
			Bonuses.EnemiesTimes *= 1.0f - Total;
			break;
		case ECataclysmEmpireTreeEffect::LootQuantityPerCityUpgrade:
			Bonuses.LootQuantityPerCityUpgrade += Total;
			break;
		case ECataclysmEmpireTreeEffect::LootQuantityPerQuickFloor:
			Bonuses.LootQuantityPerQuickFloor += Row->PerPoint * static_cast<float>(Points);
			Bonuses.QuickFloorCap = Row->Cap;
			break;
		case ECataclysmEmpireTreeEffect::MarkedPreyItems:
			Bonuses.MarkedPreyItems += FMath::RoundToInt(Total);
			break;
		case ECataclysmEmpireTreeEffect::ExperiencePerEnemyModifier:
			Bonuses.ExperiencePerEnemyModifier += Total;
			break;
		case ECataclysmEmpireTreeEffect::EnemyExperienceMore:
			Bonuses.EnemyExperienceMore += Total;
			break;
		case ECataclysmEmpireTreeEffect::EnemyLootMore:
			Bonuses.EnemyLootMore += Total;
			break;
		case ECataclysmEmpireTreeEffect::CleanSweepShare:
			Bonuses.CleanSweepShare = Total;
			break;
		case ECataclysmEmpireTreeEffect::LastBossItemsTimes:
			Bonuses.LastBossItemsTimes = FMath::Max(1, FMath::RoundToInt(Total));
			break;
		case ECataclysmEmpireTreeEffect::BossDropsGambled:
			Bonuses.bBossDropsGambled = true;
			break;
		case ECataclysmEmpireTreeEffect::StairsShown:
			Bonuses.bStairsShown = true;
			break;
		case ECataclysmEmpireTreeEffect::FloorBossChance:
			Bonuses.FloorBossChance += Total;
			break;
		case ECataclysmEmpireTreeEffect::RisesAgainPerActiveType:
			Bonuses.RisesAgainPerActiveType += Row->PerPoint * static_cast<float>(Points);
			Bonuses.RisesAgainCap = Row->Cap;
			break;

		// SLICE 6A. The gold a kill drops (G1 to G3) and a city upgrade's price (P1, P2).
		case ECataclysmEmpireTreeEffect::GoldIncreased:
			Bonuses.GoldIncreased += Total;
			break;
		case ECataclysmEmpireTreeEffect::GoldMore:
			Bonuses.GoldMore += Total;
			break;
		case ECataclysmEmpireTreeEffect::GoldPerStandingCity:
			Bonuses.GoldPerStandingCity += Total;
			break;
		case ECataclysmEmpireTreeEffect::GoldPerActiveType:
			Bonuses.GoldPerActiveType += Total;
			break;
		case ECataclysmEmpireTreeEffect::GoldPerFallenCity:
			Bonuses.GoldPerFallenCity += Total;
			break;
		case ECataclysmEmpireTreeEffect::GoldPerTenThousandCitizens:
			Bonuses.GoldPerTenThousandCitizens += Total;
			break;
		case ECataclysmEmpireTreeEffect::GoldPerFiveCityUpgrades:
			Bonuses.GoldPerFiveCityUpgrades += Total;
			break;
		case ECataclysmEmpireTreeEffect::UpgradePriceReduced:
			Bonuses.UpgradePriceReduced += Total;
			break;
		case ECataclysmEmpireTreeEffect::FirstUpgradePriceReduced:
			Bonuses.FirstUpgradePriceReduced += Total;
			break;

		// SLICE 6B. The run record's five (B1 to B5).
		case ECataclysmEmpireTreeEffect::SurgeDamagedCityUpgradePriceReduced:
			Bonuses.SurgeDamagedCityUpgradePriceReduced += Total;
			break;
		case ECataclysmEmpireTreeEffect::GoldDoubledBelowHalfPopulation:
			Bonuses.GoldDoubledBelowHalfPopulation += Total;
			break;
		case ECataclysmEmpireTreeEffect::UnpickedGoldShareAtClear:
			Bonuses.UnpickedGoldShareAtClear += Total;
			break;
		case ECataclysmEmpireTreeEffect::GoldPerFloorAtClear:
			Bonuses.GoldPerFloorAtClear += Total;
			break;
		case ECataclysmEmpireTreeEffect::ClearPayoutIncreased:
			Bonuses.ClearPayoutIncreased += Total;
			break;

		// SLICE 6C. The gold held (B6) and the day's income (B8).
		case ECataclysmEmpireTreeEffect::MagicFindPerFiftyThousandGoldHeld:
			Bonuses.MagicFindPerFiftyThousandGoldHeld += Row->PerPoint * static_cast<float>(Points);
			Bonuses.MagicFindFromGoldCap = Row->Cap;
			break;
		case ECataclysmEmpireTreeEffect::GoldPerThousandCitizensDaily:
			Bonuses.GoldPerThousandCitizensDaily += Total;
			break;
		case ECataclysmEmpireTreeEffect::GoldInterestEveryTwentyDays:
			Bonuses.GoldInterestEveryTwentyDays += Row->PerPoint * static_cast<float>(Points);
			Bonuses.GoldInterestCap = Row->Cap;
			break;

		// SLICE 6D. Tax Collection (D8).
		case ECataclysmEmpireTreeEffect::GoldShareOfPopulationEveryTwentyDays:
			Bonuses.GoldShareOfPopulationEveryTwentyDays += Total;
			break;

		// SLICE 6E. Global Credit and Sovereign Loans (D2, D4).
		case ECataclysmEmpireTreeEffect::UpgradeShortfallAllowed:
			Bonuses.UpgradeShortfallAllowed += Total;
			break;
		case ECataclysmEmpireTreeEffect::UpgradeShortfallAllowedRepaidDaily:
			Bonuses.UpgradeShortfallAllowedRepaidDaily += Total;
			break;

		// SLICE 7. The four nodes that read a Treasurer city (T1 to T4, ruled 2026-11-21).
		case ECataclysmEmpireTreeEffect::GoldIncreasedOnTreasurerCity:
			Bonuses.GoldIncreasedOnTreasurerCity += Total;
			break;
		case ECataclysmEmpireTreeEffect::GoldMoreFromTreasurerCities:
			Bonuses.GoldMoreFromTreasurerCities += Total;
			break;
		case ECataclysmEmpireTreeEffect::GoldEveryTwentyDaysPerTreasurerCity:
			Bonuses.GoldEveryTwentyDaysPerTreasurerCity += Total;
			break;
		case ECataclysmEmpireTreeEffect::GoldAndMaterialsPerTreasurerCity:
			Bonuses.GoldAndMaterialsPerTreasurerCity += Total;
			break;

		// SLICE 8. Imperial Prowess: how many extra options (J2: one).
		case ECataclysmEmpireTreeEffect::ExtraEarlierMilestoneOption:
			Bonuses.ExtraEarlierMilestoneOptions += FMath::RoundToInt(Total);
			break;
		// #47 SLICE F6: two chances, each the larger held, as The Warlord's `RemoveAnotherDungeonChance` is.
		case ECataclysmEmpireTreeEffect::UpgradeExtraLevelChance:
			Bonuses.UpgradeExtraLevelChance = FMath::Max(Bonuses.UpgradeExtraLevelChance, Row->PerPoint);
			break;
		case ECataclysmEmpireTreeEffect::EnchantCriticalChance:
			Bonuses.EnchantCriticalChance = FMath::Max(Bonuses.EnchantCriticalChance, Row->PerPoint);
			break;
		// #47 SLICE F6a: the forge's gold. Architectural Synergy's per-step total adds to Workshop Upgrades', as Temporal
		// Efficiency's adds to the loot figure; Treasury Synergy keeps its cap beside its figure, as Reinvestment does.
		case ECataclysmEmpireTreeEffect::CraftGoldReduced:
		case ECataclysmEmpireTreeEffect::CraftGoldReducedPerBranchStep:
			Bonuses.CraftGoldReduced += Total;
			break;
		case ECataclysmEmpireTreeEffect::LowTierCraftGoldReduced:
			Bonuses.LowTierCraftGoldReduced += Total;
			break;
		case ECataclysmEmpireTreeEffect::CraftGoldReducedPerSpendingStep:
			Bonuses.CraftGoldReducedPerSpendingStep += Total;
			Bonuses.CraftGoldSpendingCap = FMath::Max(Bonuses.CraftGoldSpendingCap, Row->Cap);
			break;
		case ECataclysmEmpireTreeEffect::CraftGoldTenthOffChance:
			Bonuses.CraftGoldTenthOffChance += Total;
			break;
		// EMPIRE TREE SLICES 6 AND 7: the Exalted chance. Residue Mastery keeps its cap beside its figure, as Treasury Synergy does.
		case ECataclysmEmpireTreeEffect::ExaltedChance:
			Bonuses.ExaltedChance += Total;
			break;
		case ECataclysmEmpireTreeEffect::ExaltedChancePerResidueStep:
			Bonuses.ExaltedChancePerResidueStep += Total;
			Bonuses.ExaltedResidueCap = FMath::Max(Bonuses.ExaltedResidueCap, Row->Cap);
			break;
		// AUTO-LOOT'S TWO OPTIONS, issue #2846: one is chosen, so at most one of these is met.
		case ECataclysmEmpireTreeEffect::HiddenDropsSold:
			Bonuses.HiddenDropsSoldShare += Total;
			break;
		case ECataclysmEmpireTreeEffect::HiddenDropsDismantled:
			Bonuses.bHiddenDropsDismantled |= Total > 0.0f;
			break;
		// #47 SLICE F6b: the forge's materials, three chances drawn once a craft (`UCataclysmForge::KeepingOn`).
		case ECataclysmEmpireTreeEffect::LowTierMaterialKeptChance:
			Bonuses.LowTierMaterialKeptChance += Total;
			break;
		case ECataclysmEmpireTreeEffect::RareMaterialKeptChance:
			Bonuses.RareMaterialKeptChance += Total;
			break;
		case ECataclysmEmpireTreeEffect::HighResidueMaterialsReturnedChance:
			Bonuses.HighResidueMaterialsReturnedChance += Total;
			break;
		// #2741's CRAFTING GROUP, SLICES C1 AND C2: a forge craft's residue and days. The three "(multiplicative)" nodes
		// compound per point: what is left is multiplied by one less the share, once for each point.
		case ECataclysmEmpireTreeEffect::CraftResidueKept:
			Bonuses.CraftResidueFactor *= FMath::Pow(FMath::Max(0.0f, 1.0f - Row->PerPoint), static_cast<float>(Points));
			break;
		case ECataclysmEmpireTreeEffect::LowLevelCraftResidueKept:
			Bonuses.LowLevelCraftResidueFactor *=
				FMath::Pow(FMath::Max(0.0f, 1.0f - Row->PerPoint), static_cast<float>(Points));
			break;
		case ECataclysmEmpireTreeEffect::RareMaterialCraftResidueKept:
			Bonuses.RareMaterialCraftResidueFactor *=
				FMath::Pow(FMath::Max(0.0f, 1.0f - Row->PerPoint), static_cast<float>(Points));
			break;
		case ECataclysmEmpireTreeEffect::StabilizerShareReduced:
			Bonuses.StabilizerShareReduced += Total;
			break;
		case ECataclysmEmpireTreeEffect::ResidueResetChancePerHundred:
			Bonuses.ResidueResetChancePerHundred += Total;
			break;
		case ECataclysmEmpireTreeEffect::CraftDaysOff:
			Bonuses.CraftDaysOff += Total;
			break;
		case ECataclysmEmpireTreeEffect::CraftDaysReduced:
			Bonuses.CraftDaysReduced += Total;
			break;
		case ECataclysmEmpireTreeEffect::CraftDaysReducedMore:
			Bonuses.CraftDaysReducedMore += Total;
			break;
		// #2741's CRAFTING GROUP, SLICES C3 AND C4: a forge craft's affixes.
		case ECataclysmEmpireTreeEffect::AffixRollTopTenthChance:
			Bonuses.AffixRollTopTenthChance += Total;
			break;
		case ECataclysmEmpireTreeEffect::AffixRollFloor:
			Bonuses.AffixRollFloor += Total;
			break;
		case ECataclysmEmpireTreeEffect::AffixRollMaxedChance:
			Bonuses.AffixRollMaxedChance += Total;
			break;
		case ECataclysmEmpireTreeEffect::AffixTierRaisedChance:
			Bonuses.AffixTierRaisedChance += Total;
			break;
		case ECataclysmEmpireTreeEffect::AffixAddedChance:
			Bonuses.AffixAddedChance += Total;
			break;
		// #2741's CRAFTING GROUP, SLICE C6: Ancient Techniques and Residue Protocols.
		case ECataclysmEmpireTreeEffect::CraftDaysOffOnFullItems:
			Bonuses.CraftDaysOffOnFullItems += Total;
			break;
		case ECataclysmEmpireTreeEffect::WornResidueIgnored:
			Bonuses.WornResidueIgnored += Total;
			break;

		// THE THREE BUILD NODES, issue #2832.
		case ECataclysmEmpireTreeEffect::UpgradePriceLess:
			Bonuses.UpgradePriceLess += Total;
			break;
		case ECataclysmEmpireTreeEffect::UpgradeBuildDaysMultiplied:
			Bonuses.UpgradeBuildDaysMultiplied += Total;
			break;
		case ECataclysmEmpireTreeEffect::UpgradeBuildDaysFewer:
			Bonuses.UpgradeBuildDaysFewer += Total;
			break;
		case ECataclysmEmpireTreeEffect::UpgradeRushPriceShare:
			Bonuses.UpgradeRushPriceShare += Total;
			break;
		// SLICE 9: Reinvestment, the step and its own cap apart, because the cap is on the whole (V3).
		case ECataclysmEmpireTreeEffect::EmpirePointsPerSpendingStep:
			Bonuses.EmpirePointsPerSpendingStep += Total;
			Bonuses.EmpirePointsSpendingCap = FMath::Max(Bonuses.EmpirePointsSpendingCap, Row->Cap);
			break;
		// SLICE 9: Bribery, held or not; `FCataclysmDungeonBribe` asks it (V12 to V14).
		case ECataclysmEmpireTreeEffect::DungeonBribe:
			Bonuses.DungeonBribePoints += Points;
			break;
		default:
			break;
		}
	}
	return Bonuses;
}

FCataclysmEmpireTreeDungeonState UCataclysmEmpireTree::DungeonStateFor(const UCataclysmEmpireRun& Run,
																	   const FCataclysmDungeon& Dungeon,
																	   const TArray<FName>& FloorModifiers,
																	   int32 FloorNumber)
{
	// THE RUN-WIDE PART FIRST: the active types, slice 6a's counts and slice 6b's flag (`EmpireStateFor`).
	FCataclysmEmpireTreeDungeonState State = EmpireStateFor(Run);

	// THE DEFAULT WALK IS THE STARTING RATE, ONE FLOOR A DAY, and a Cow Level's double, which nothing reduces. The walk is
	// what the game charges. A HORDE'S FLOORS, two waves each, not its waves.
	const bool bCowLevel = Dungeon.SubType == ECataclysmDungeonSubType::CowLevel;
	State.DefaultWalkDays = static_cast<float>(FMath::Max(1, Dungeon.Floors))
		* (bCowLevel ? UCataclysmSurgeScheduler::CowLevelWalkMultiplier : 1.0f);
	State.WalkDays = Run.EffectiveWalkDaysFor(Dungeon);
	State.RunTimeRemoved = Run.RunTimeRemovedFrom(Dungeon);
	State.MinimumWalkDays = Dungeon.MinimumWalkDays();

	TSet<FName> Distinct;
	Distinct.Append(FloorModifiers);
	State.ModifiersActive = Distinct.Num();
	State.FloorsCleared = FMath::Max(0, FloorNumber - 1);
	State.DungeonsCleared = Run.DungeonsCleared;

	// AND THE CLEARS SINCE THE LAST DEATH, which Relentless Pursuit counts (slice 5b, D5).
	State.ClearsSinceLastDeath = Run.ClearsSinceLastDeath;

	// THE FOUR KINDS: three counted where a clear is counted, and the Fallen City clears as what is left over of every
	// clear. `bWon` is the boss's, and a won run is followed by the next run at once.
	const int32 Won = Run.bWon ? 1 : 0;
	// LESS THE SCOUT PARTIES BONUS CLEARS, which are no Fallen City clear and add no kind (V17, V19). Slice 9.
	const int32 FallenCityClears =
		Run.DungeonsCleared - Run.BasicDungeonsCleared - Run.QuestObjectives - Won - Run.BonusDungeonsCleared;
	State.KindsDefeated = (Run.BasicDungeonsCleared > 0 ? 1 : 0) + (Run.QuestObjectives > 0 ? 1 : 0)
		+ (FallenCityClears > 0 ? 1 : 0) + Won;

	if (Run.Map)
	{
		for (const FCataclysmCity& City : Run.Map->Cities)
		{
			if (City.bFallen)
			{
				continue;
			}
			for (const FCataclysmCityUpgrade& Upgrade : City.Upgrades)
			{
				if (UCataclysmCityUpgradeMapping::BranchFor(Upgrade.RowName) == TEXT("Explorer"))
				{
					++State.ExplorerCities;
					break;
				}
			}
		}

		// AND WHETHER THE DUNGEON'S OWN CITY IS A TREASURER CITY (slice 7, T1): Commercial Hubs reads it, and Economic
		// Zones raises the gold of a dungeon standing on one. A fallen city is none (X1).
		const FCataclysmCity* DungeonCity = Run.Map->Find(Dungeon.CityId);
		State.bDungeonCityIsTreasurer = DungeonCity != nullptr && IsTreasurerCity(*DungeonCity);

		// AND HOW MANY FINISHED UPGRADES IT HOLDS, each once whatever its level; one still being built is in `Building`,
		// not here. A fallen city's give nothing (X1). Architectural Insight, 2027-01-01.
		State.DungeonCityUpgrades = DungeonCity != nullptr && !DungeonCity->bFallen ? DungeonCity->Upgrades.Num() : 0;
	}
	return State;
}

bool UCataclysmEmpireTree::DoublesExplorerLoot(const FCataclysmEmpireTreePlayerBonuses& Bonuses,
											   const FCataclysmEmpireTreeDungeonState& State)
{
	// "IF RUN TIME REDUCED TO HALF OF THE DUNGEONS FLOORS" (the owner's text of 2026-12-17; "1-Day minimum" until then):
	// the walk at its minimum, half the dungeon's floors in days, rounded up, from a default that was longer. A dungeon whose walk is already
	// its minimum with no reduction at all has not had its run time reduced.
	const float Minimum = State.MinimumWalkDays;
	return Bonuses.ExplorerLootDoubledAtMinimumWalk > 0
		&& State.WalkDays <= Minimum + KINDA_SMALL_NUMBER
		&& State.DefaultWalkDays > Minimum + KINDA_SMALL_NUMBER;
}

float UCataclysmEmpireTree::MagicFindFor(const FCataclysmEmpireTreePlayerBonuses& Bonuses,
										 const FCataclysmEmpireTreeDungeonState& State)
{
	const float Explorer = Bonuses.ExplorerMagicFind
		+ Bonuses.MagicFindPerModifierActive * static_cast<float>(State.ModifiersActive)
		+ Bonuses.MagicFindPerFloorCleared * static_cast<float>(State.FloorsCleared)
		+ Bonuses.MagicFindPerFiveClears * static_cast<float>(State.DungeonsCleared / DungeonLegendClearsAStep)
		+ Bonuses.MagicFindPerExplorerCity * static_cast<float>(State.ExplorerCities);
	const float Doubled = DoublesExplorerLoot(Bonuses, State) ? OneDaySpecialistFactor : 1.0f;

	// PERCENTAGE POINTS: a share of 0.05 is 5 magic find.
	return 100.0f * (Bonuses.MagicFind + Explorer * Doubled);
}

float UCataclysmEmpireTree::LootQuantityFor(const FCataclysmEmpireTreePlayerBonuses& Bonuses,
											const FCataclysmEmpireTreeDungeonState& State)
{
	// SPEED RUNNER AND EFFICIENCY PREMIUM PAY FOR EACH PERCENT OF THE RUN TIME REMOVED, which is half at the most: so +100%
	// at the most for the one and +50% for the other. FOR THE SHARE, AND NOT FOR THE WHOLE DAYS IT COMES TO, so that it does
	// not hang on the dungeon's roll for the part of a day left over. The Last Stand's one-day walk counts as the half.
	const float QuickerWalks = Bonuses.LootQuantityPerPercentRunTimeRemoved * 100.0f * State.RunTimeRemoved;

	// RELENTLESS PURSUIT, per clear since the last death, to its cap (slice 5b, D5). An Explorer figure, so it is doubled
	// below after its cap, as Speed Runner is.
	float RelentlessPursuit = Bonuses.LootQuantityPerCleanClear * static_cast<float>(State.ClearsSinceLastDeath);
	if (Bonuses.CleanClearCap > 0.0f)
	{
		RelentlessPursuit = FMath::Min(RelentlessPursuit, Bonuses.CleanClearCap);
	}

	const float Explorer = Bonuses.ExplorerLootQuantity
		+ Bonuses.LootQuantityPerActiveType * static_cast<float>(State.ActiveTypes)
		+ QuickerWalks
		+ Bonuses.LootQuantityPerExplorerCity * static_cast<float>(State.ExplorerCities)
		+ RelentlessPursuit
		+ Bonuses.LootQuantityPerCityUpgrade * static_cast<float>(State.DungeonCityUpgrades);
	const float Doubled = DoublesExplorerLoot(Bonuses, State) ? OneDaySpecialistFactor : 1.0f;
	return 100.0f * (Bonuses.LootQuantity + Explorer * Doubled) + DoubleTimeFor(Bonuses, State);
}

float UCataclysmEmpireTree::DoubleTimeFor(const FCataclysmEmpireTreePlayerBonuses& Bonuses,
										   const FCataclysmEmpireTreeDungeonState& State)
{
	// PER FLOOR OF THIS DUNGEON LEFT IN TIME, TO ITS CAP, and then doubled as the branch's other loot is. 2027-01-01.
	const float Share =
		FMath::Min(Bonuses.LootQuantityPerQuickFloor * static_cast<float>(State.QuickFloors), Bonuses.QuickFloorCap);
	return 100.0f * Share * (DoublesExplorerLoot(Bonuses, State) ? OneDaySpecialistFactor : 1.0f);
}

FCataclysmEmpireTreeDropRules UCataclysmEmpireTree::DropRulesFor(const FCataclysmEmpireTreePlayerBonuses& Bonuses,
																 const FCataclysmEmpireTreeDungeonState& State)
{
	// THE TWO EXPLORER CHANCES ARE THE BRANCH'S LOOT FIGURES, so One-Day Specialist doubles them where it doubles the
	// rest (D6); Scavenger is an Artisan node and is not doubled.
	const float Doubled = DoublesExplorerLoot(Bonuses, State) ? OneDaySpecialistFactor : 1.0f;

	// EVERY CHANCE HELD AT ONE: a chance is a share of kills, and no node says a kill drops two.
	FCataclysmEmpireTreeDropRules Rules;
	Rules.EliteExtraItemChance = FMath::Clamp(Bonuses.EliteExtraItemChance * Doubled, 0.0f, 1.0f);
	Rules.ExtraMaterialChance = FMath::Clamp(Bonuses.ExtraMaterialChance * Doubled, 0.0f, 1.0f);
	Rules.LowTierMaterialExtraChance = FMath::Clamp(Bonuses.LowTierMaterialExtraChance, 0.0f, 1.0f);

	// AND WHAT EVERY ENEMY'S LOOT IS MULTIPLIED BY: Quality over Quantity and Architect of Greed, added and then doubled as
	// the branch's other loot is. 2027-01-01.
	Rules.LootMore = 1.0f + FMath::Max(0.0f, Bonuses.EnemyLootMore) * Doubled;

	// AND WHAT THE KILL'S GOLD PILES ARE MULTIPLIED BY (slice 6a), which draws nothing.
	Rules.GoldMultiplier = GoldMultiplierFor(Bonuses, State);

	// AND THE MAGIC FIND THE GOLD HELD GIVES THE KILL (slice 6c, B6), which draws nothing either.
	Rules.MagicFindFromGold = MagicFindFromGoldFor(Bonuses, State);

	// AND THE GOLDEN TOUCH'S CRAFTING MATERIALS (slice 7, T4): the material roll's expected count is multiplied by one
	// plus its increase for each Treasurer city. Draws nothing: the kill multiplies a figure it already passes.
	Rules.MaterialsMultiplier = 1.0f + FMath::Max(0.0f, Bonuses.GoldAndMaterialsPerTreasurerCity)
		* static_cast<float>(FMath::Max(0, State.TreasurerCities));
	return Rules;
}

FCataclysmEmpireTreeDungeonState UCataclysmEmpireTree::EmpireStateFor(const UCataclysmEmpireRun& Run)
{
	FCataclysmEmpireTreeDungeonState State;
	State.ActiveTypes = Run.ActiveCataclysms.Num();

	// STIMULUS PACKAGE'S FLAG, the run's (slice 6b, B2).
	State.bPopulationBelowHalf = Run.bPopulationFellBelowHalf;

	// SLICE 6A'S COUNTS (G3): the cities not fallen, the fallen ones that can still be reclaimed, the citizens of the
	// standing cities as the map totals them, and the upgrades the standing cities hold.
	if (Run.Map)
	{
		State.Citizens = Run.Map->TotalPopulation();
		for (const FCataclysmCity& City : Run.Map->Cities)
		{
			if (City.bFallen)
			{
				State.FallenCitiesNotErased += City.bErased ? 0 : 1;
				continue;
			}
			++State.StandingCities;
			State.StandingCityUpgrades += City.Upgrades.Num();

			// SLICE 7'S COUNTS (T1, T3): the Treasurer cities and the citizens living in them.
			if (IsTreasurerCity(City))
			{
				++State.TreasurerCities;
				State.TreasurerCitizens += Run.Map->PopulationOf(City);
			}
		}
	}
	return State;
}

bool UCataclysmEmpireTree::IsTreasurerCity(const FCataclysmCity& City)
{
	if (City.bFallen)
	{
		return false;
	}
	for (const FCataclysmCityUpgrade& Upgrade : City.Upgrades)
	{
		if (UCataclysmCityUpgradeMapping::BranchFor(Upgrade.RowName) == TreasurerBranch)
		{
			return true;
		}
	}
	return false;
}

float UCataclysmEmpireTree::MagicFindFromGoldFor(const FCataclysmEmpireTreePlayerBonuses& Bonuses,
												 const FCataclysmEmpireTreeDungeonState& State)
{
	// IN TIER 1 GOLD (R10), IN WHOLE STEPS (B6), TO ITS TEXT'S 20%. Venture Capital alone since the owner's text of
	// 2026-12-17, which gave The Gilded Path a damage reduction in place of its magic find.
	const double AtTierOne = static_cast<double>(FMath::Max<int64>(0, State.GoldHeld)) / FMath::Max(1.0e-6, State.GoldScale);
	const float VentureSteps = static_cast<float>(FMath::FloorToDouble(AtTierOne / VentureCapitalGoldAStep));
	float Venture = FMath::Max(0.0f, Bonuses.MagicFindPerFiftyThousandGoldHeld) * VentureSteps;
	if (Bonuses.MagicFindFromGoldCap > 0.0f)
	{
		Venture = FMath::Min(Venture, Bonuses.MagicFindFromGoldCap);
	}
	return 100.0f * Venture;
}

FCataclysmEmpireTreeDailyIncome UCataclysmEmpireTree::DailyIncomeFor(const FCataclysmEmpireTreePlayerBonuses& Bonuses,
																	 const FCataclysmEmpireTreeDungeonState& State,
																	 int32 Day, int64 GoldHeld, double GoldScale)
{
	FCataclysmEmpireTreeDailyIncome Income;
	const double Scale = FMath::Max(0.0, GoldScale);

	// THE "ALL SOURCES" INCREASES G2 SENDS TO INCOME: Untouchable Wealth, Fiscal Policy, Prosperity Index.
	const float CitizenSteps = FMath::FloorToFloat(FMath::Max(0.0f, State.Citizens)
												   / static_cast<float>(ProsperityCitizensAStep));
	const float UpgradeSteps = static_cast<float>(FMath::Max(0, State.StandingCityUpgrades) / FiscalPolicyUpgradesAStep);
	const double Raised = 1.0 + FMath::Max(0.0f, Bonuses.GoldPerStandingCity * static_cast<float>(
		FMath::Max(0, State.StandingCities)) + Bonuses.GoldPerFiveCityUpgrades * UpgradeSteps
		+ Bonuses.GoldPerTenThousandCitizens * CitizenSteps);

	// ECONOMIC ZONES' "MORE" (slice 7, T2) raises the gold the Treasurer cities generate: all of Trade Routes', and of
	// Pax Imperialis' and Tax Collection's the share counted from the citizens living in Treasurer cities.
	const double Zones = FMath::Max(0.0, static_cast<double>(Bonuses.GoldMoreFromTreasurerCities));
	const double TreasurerShare = State.Citizens > 0.0f
		? FMath::Clamp(static_cast<double>(State.TreasurerCitizens) / static_cast<double>(State.Citizens), 0.0, 1.0)
		: 0.0;
	const double CitizensRaised = 1.0 + Zones * TreasurerShare;

	// PAX IMPERIALIS, EVERY DAY: its tier 1 gold for each whole 1,000 citizens of the standing cities.
	if (Bonuses.GoldPerThousandCitizensDaily > 0.0f)
	{
		const double Thousands = FMath::FloorToDouble(FMath::Max(0.0f, State.Citizens) / PaxCitizensAStep);
		Income.Pax = FMath::RoundToInt64(static_cast<double>(Bonuses.GoldPerThousandCitizensDaily) * Thousands * Scale
										 * Raised * CitizensRaised);
	}

	// WEALTH INTEREST, EVERY 20TH DAY: its share of the gold held, held at its tier 1 cap a payment, and then raised.
	if (Bonuses.GoldInterestEveryTwentyDays > 0.0f && Day > 0 && Day % WealthInterestDaysAStep == 0)
	{
		double Interest = static_cast<double>(Bonuses.GoldInterestEveryTwentyDays)
			* static_cast<double>(FMath::Max<int64>(0, GoldHeld));
		if (Bonuses.GoldInterestCap > 0.0f)
		{
			Interest = FMath::Min(Interest, static_cast<double>(Bonuses.GoldInterestCap) * Scale);
		}
		Income.Interest = FMath::RoundToInt64(Interest * Raised);
	}

	// TAX COLLECTION, EVERY 20TH DAY (slice 6d, D8; every 10th until the owner's text of 2026-12-17): its share of the standing cities' citizens, the count Pax
	// Imperialis reads, as tier 1 gold, and then raised as Pax is.
	if (Bonuses.GoldShareOfPopulationEveryTwentyDays > 0.0f && Day > 0 && Day % TaxCollectionDaysAStep == 0)
	{
		Income.Tax = FMath::RoundToInt64(static_cast<double>(Bonuses.GoldShareOfPopulationEveryTwentyDays)
										 * static_cast<double>(FMath::Max(0.0f, State.Citizens)) * Scale * Raised
										 * CitizensRaised);
	}

	// TRADE ROUTES, EVERY 20TH DAY (slice 7, T3): its tier 1 gold for each Treasurer city, raised as Pax is and wholly
	// by Economic Zones, because each Treasurer city generates all of it.
	if (Bonuses.GoldEveryTwentyDaysPerTreasurerCity > 0.0f && State.TreasurerCities > 0 && Day > 0
		&& Day % TradeRoutesDaysAStep == 0)
	{
		Income.Trade = FMath::RoundToInt64(static_cast<double>(Bonuses.GoldEveryTwentyDaysPerTreasurerCity)
										   * static_cast<double>(State.TreasurerCities) * Scale * Raised * (1.0 + Zones));
	}
	return Income;
}

float UCataclysmEmpireTree::GoldMultiplierFor(const FCataclysmEmpireTreePlayerBonuses& Bonuses,
											  const FCataclysmEmpireTreeDungeonState& State)
{
	// THE DESIGN'S PIPELINE (G1): every "+X% Gold" adds into one increase, and "more" is its own multiplier after it.
	// THE COUNTS ARE WHOLE STEPS (G3): each whole 10,000 citizens and each whole 5 upgrades.
	const float CitizenSteps = FMath::FloorToFloat(FMath::Max(0.0f, State.Citizens)
												   / static_cast<float>(ProsperityCitizensAStep));
	const float UpgradeSteps = static_cast<float>(FMath::Max(0, State.StandingCityUpgrades) / FiscalPolicyUpgradesAStep);
	const float Increased = Bonuses.GoldIncreased
		+ Bonuses.GoldPerStandingCity * static_cast<float>(FMath::Max(0, State.StandingCities))
		+ Bonuses.GoldPerActiveType * static_cast<float>(FMath::Max(0, State.ActiveTypes))
		+ Bonuses.GoldPerFallenCity * static_cast<float>(FMath::Max(0, State.FallenCitiesNotErased))
		+ Bonuses.GoldPerTenThousandCitizens * CitizenSteps
		+ Bonuses.GoldPerFiveCityUpgrades * UpgradeSteps
		// SLICE 7 (T1, T3): The Golden Touch's increase for each Treasurer city, and Commercial Hubs' while the dungeon's
		// city is one. Both texts say "increased", so both add into the one increase.
		+ Bonuses.GoldAndMaterialsPerTreasurerCity * static_cast<float>(FMath::Max(0, State.TreasurerCities))
		+ (State.bDungeonCityIsTreasurer ? Bonuses.GoldIncreasedOnTreasurerCity : 0.0f);
	// STIMULUS PACKAGE'S "DOUBLED" IS A "MORE" OF ITS OWN (G1, B2), while the run's population has fallen below half.
	const float Stimulus = State.bPopulationBelowHalf ? FMath::Max(0.0f, Bonuses.GoldDoubledBelowHalfPopulation) : 0.0f;
	// ECONOMIC ZONES' "MORE" IS ANOTHER (T2), while the dungeon's city is a Treasurer city: the design document names
	// it, "+5% more Gold from all sources per point", as a "more" that is correct as written.
	const float Zones = State.bDungeonCityIsTreasurer ? FMath::Max(0.0f, Bonuses.GoldMoreFromTreasurerCities) : 0.0f;
	return (1.0f + FMath::Max(0.0f, Increased)) * (1.0f + FMath::Max(0.0f, Bonuses.GoldMore)) * (1.0f + Stimulus)
		* (1.0f + Zones);
}

FCataclysmEmpireTreeClearPay UCataclysmEmpireTree::ClearPayFor(const FCataclysmEmpireTreePlayerBonuses& Bonuses,
															   const FCataclysmEmpireTreeDungeonState& State,
															   int32 Floors, double GoldScale, int64 GoldDropped,
															   int64 GoldPickedUp)
{
	FCataclysmEmpireTreeClearPay Pay;

	// SALVAGE RIGHTS (B4), RAISED BY INVESTMENT FUNDS (B5) AND THE INCREASES G2 SENDS TO A PAYOUT: those "from
	// dungeons" (Wartime Economy, Profiteering) and "from all sources" or "all Gold generation" (Untouchable Wealth,
	// Fiscal Policy, Prosperity Index). Not Coinage, Minting Rights, The Midas Touch or Stimulus Package: a kill's.
	if (Bonuses.GoldPerFloorAtClear > 0.0f && Floors > 0)
	{
		const float CitizenSteps = FMath::FloorToFloat(FMath::Max(0.0f, State.Citizens)
													   / static_cast<float>(ProsperityCitizensAStep));
		const float UpgradeSteps =
			static_cast<float>(FMath::Max(0, State.StandingCityUpgrades) / FiscalPolicyUpgradesAStep);
		const float Increased = Bonuses.ClearPayoutIncreased
			+ Bonuses.GoldPerActiveType * static_cast<float>(FMath::Max(0, State.ActiveTypes))
			+ Bonuses.GoldPerFallenCity * static_cast<float>(FMath::Max(0, State.FallenCitiesNotErased))
			+ Bonuses.GoldPerStandingCity * static_cast<float>(FMath::Max(0, State.StandingCities))
			+ Bonuses.GoldPerFiveCityUpgrades * UpgradeSteps
			+ Bonuses.GoldPerTenThousandCitizens * CitizenSteps;
		// AND ECONOMIC ZONES' "MORE" WHILE THE DUNGEON'S CITY IS A TREASURER CITY (slice 7, T2): the payout is gold that
		// city's dungeon generates.
		const double Zones = State.bDungeonCityIsTreasurer
			? FMath::Max(0.0, static_cast<double>(Bonuses.GoldMoreFromTreasurerCities)) : 0.0;
		Pay.Salvage = FMath::RoundToInt64(static_cast<double>(Bonuses.GoldPerFloorAtClear) * Floors
										  * FMath::Max(0.0, GoldScale) * (1.0 + FMath::Max(0.0f, Increased))
										  * (1.0 + Zones));
	}

	// CLEANUP CREW (B3): a tenth of the gold left lying, rounded down, and multiplied by nothing.
	if (Bonuses.UnpickedGoldShareAtClear > 0.0f)
	{
		const int64 LeftLying = FMath::Max<int64>(0, GoldDropped - GoldPickedUp);
		Pay.Cleanup = static_cast<int64>(
			FMath::FloorToDouble(static_cast<double>(LeftLying) * static_cast<double>(Bonuses.UnpickedGoldShareAtClear)));
	}
	return Pay;
}

float UCataclysmEmpireTree::UpgradePriceFactorFor(const FCataclysmEmpireTreePlayerBonuses& Bonuses,
												  const UCataclysmEmpireMap* Map, int32 CityId)
{
	const FCataclysmCity* City = Map ? Map->Find(CityId) : nullptr;
	if (!City)
	{
		return 1.0f;
	}

	// THE REDUCTIONS ADD (P1), as every "reduced" does in the design's pipeline. WAR FUNDING'S IS FOR A CITY HOLDING NO
	// UPGRADE (P2). Price Controls' "Cities that have taken Surge damage" is slice 6b's, from a saved flag: the reading
	// "below its maximum now" (P3) was withdrawn, because a maximum the tree raises leaves every full city below it.
	float Reduced = Bonuses.UpgradePriceReduced;
	// AN UPGRADE BEING BUILT IS THE CITY'S FIRST, since issue #2825: its slot is taken and it was paid for.
	if (City->Upgrades.Num() + City->Building.Num() == 0)
	{
		Reduced += Bonuses.FirstUpgradePriceReduced;
	}

	// PRICE CONTROLS (slice 6b, B1): a city a dungeon has damaged this run, by the mark `UCataclysmEmpireMap::Damage`
	// sets.
	if (City->bTookSurgeDamage)
	{
		Reduced += Bonuses.SurgeDamagedCityUpgradePriceReduced;
	}
	const float AfterTheReductions = 1.0f - FMath::Clamp(Reduced, 0.0f, UpgradePriceReductionCap);

	// SCAFFOLDING'S "50% LESS" (issue #2832): a multiplier of its own after the reductions are held at their cap, as
	// "less" multiplies where "reduced" adds in the design's pipeline. Exactly 1 with no node.
	return AfterTheReductions * (1.0f - FMath::Clamp(Bonuses.UpgradePriceLess, 0.0f, 1.0f));
}

int32 UCataclysmEmpireTree::UpgradeBuildDaysFor(const FCataclysmEmpireTreePlayerBonuses& Bonuses, int32 BaseDays,
												bool bRush)
{
	if (BaseDays <= 0)
	{
		return BaseDays;
	}
	// A RUSH WITH RAPID FUNDING HELD IS FINISHED AT ONCE: "Pay 150% of upgrade cost to instantly complete it", the
	// owner's text of 2026-12-17. Nought days, which the run finishes on the spot (`BuyCityUpgrade`). Until then it was 2
	// days fewer, taken off with the others below.
	if (bRush && CanRushUpgrades(Bonuses))
	{
		return 0;
	}
	// THE ORDER RULED ON 2026-11-21: Scaffolding's doubling first, then the days taken off, then the floor of a day.
	const float Multiplier = Bonuses.UpgradeBuildDaysMultiplied > 0.0f ? Bonuses.UpgradeBuildDaysMultiplied : 1.0f;
	const float Days = static_cast<float>(BaseDays) * Multiplier - Bonuses.UpgradeBuildDaysFewer;
	return FMath::Max(UCataclysmCityUpgradeRules::MinimumBuildDays, FMath::RoundToInt(Days));
}

bool UCataclysmEmpireTree::CanRushUpgrades(const FCataclysmEmpireTreePlayerBonuses& Bonuses)
{
	return Bonuses.UpgradeRushPriceShare > 0.0f;
}

int64 UCataclysmEmpireTree::BailoutFeeAtTierOneFor(ECataclysmCityTier Tier)
{
	switch (Tier)
	{
	case ECataclysmCityTier::Outpost:
		return 50000;
	case ECataclysmCityTier::Bulwark:
		return 100000;
	case ECataclysmCityTier::Sanctuary:
		return 150000;
	default:
		return 0; // The Pillar: losing it is the designed end of a run.
	}
}

float UCataclysmEmpireTree::EmpirePointsFromSpendingFor(const FCataclysmEmpireTreePlayerBonuses& Bonuses,
													   double GoldSpentAtTierOne)
{
	// REINVESTMENT: "Every 25,000 Gold spent on City Upgrades grants 1% permanent Empire XP modifier boost (Capped)."
	// Whole steps of tier 1 gold (V20), each the row's 1%, held at its own 30% (V3).
	if (Bonuses.EmpirePointsPerSpendingStep <= 0.0f || GoldSpentAtTierOne <= 0.0)
	{
		return 0.0f;
	}
	const float Steps = static_cast<float>(
		FMath::FloorToDouble(GoldSpentAtTierOne / static_cast<double>(ReinvestmentGoldAStep)));
	const float Share = Steps * Bonuses.EmpirePointsPerSpendingStep;
	return Bonuses.EmpirePointsSpendingCap > 0.0f ? FMath::Min(Share, Bonuses.EmpirePointsSpendingCap) : Share;
}

float UCataclysmEmpireTree::CraftGoldFromSpendingFor(const FCataclysmEmpireTreePlayerBonuses& Bonuses,
													 double GoldSpentAtTierOne)
{
	if (Bonuses.CraftGoldReducedPerSpendingStep <= 0.0f || GoldSpentAtTierOne <= 0.0)
	{
		return 0.0f;
	}
	const float Steps = static_cast<float>(
		FMath::FloorToDouble(GoldSpentAtTierOne / static_cast<double>(TreasurySynergyGoldAStep)));
	const float Share = Steps * Bonuses.CraftGoldReducedPerSpendingStep;
	return Bonuses.CraftGoldSpendingCap > 0.0f ? FMath::Min(Share, Bonuses.CraftGoldSpendingCap) : Share;
}

float UCataclysmEmpireTree::ExaltedChanceFromResidueFor(const FCataclysmEmpireTreePlayerBonuses& Bonuses,
														float WornResidue)
{
	if (Bonuses.ExaltedChancePerResidueStep <= 0.0f || WornResidue <= 0.0f)
	{
		return 0.0f;
	}
	const float Steps = FMath::FloorToFloat(WornResidue / ResidueMasteryResidueAStep);
	const float Share = Steps * Bonuses.ExaltedChancePerResidueStep;
	return Bonuses.ExaltedResidueCap > 0.0f ? FMath::Min(Share, Bonuses.ExaltedResidueCap) : Share;
}

float UCataclysmEmpireTree::CraftGoldFactorFor(const FCataclysmEmpireTreePlayerBonuses& Bonuses,
											   double CraftGoldSpentAtTierOne, int32 MaterialTier, bool bTenthOff)
{
	float Reduced = Bonuses.CraftGoldReduced + CraftGoldFromSpendingFor(Bonuses, CraftGoldSpentAtTierOne);
	// A CRAFT'S TIER IS ITS MATERIAL'S (Q3): tier 1 or 2. A gem combine has no material, tier 0, and takes none.
	if (MaterialTier >= 1 && MaterialTier <= LowTierCraftHighestTier)
	{
		Reduced += Bonuses.LowTierCraftGoldReduced;
	}
	const float AfterTheReductions = 1.0f - FMath::Clamp(Reduced, 0.0f, CraftGoldReductionCap);
	// FORGE UPGRADES' TENTH IS A MULTIPLIER OF ITS OWN, after the cap (Q9), as Scaffolding's is on a city upgrade.
	return bTenthOff ? AfterTheReductions * ForgeUpgradesFactor : AfterTheReductions;
}

int64 UCataclysmEmpireTree::UpgradeCreditFor(const FCataclysmEmpireTreePlayerBonuses& Bonuses, int64 Price)
{
	// THE TWO SHARES ADD (D2), as two "up to X% of the cost" of one price do; the price itself is the most one can be
	// short by.
	const double Share = static_cast<double>(FMath::Max(0.0f, Bonuses.UpgradeShortfallAllowed))
		+ static_cast<double>(FMath::Max(0.0f, Bonuses.UpgradeShortfallAllowedRepaidDaily));
	if (Price <= 0 || Share <= 0.0)
	{
		return 0;
	}
	return FMath::Min(Price, static_cast<int64>(FMath::FloorToDouble(static_cast<double>(Price) * Share)));
}

bool UCataclysmEmpireTree::AllowsUpgradeCredit(const FCataclysmEmpireTreePlayerBonuses& Bonuses)
{
	return Bonuses.UpgradeShortfallAllowed > 0.0f || Bonuses.UpgradeShortfallAllowedRepaidDaily > 0.0f;
}

bool UCataclysmEmpireTree::RepaidDailyFor(const FCataclysmEmpireTreePlayerBonuses& Bonuses)
{
	return Bonuses.UpgradeShortfallAllowedRepaidDaily > 0.0f;
}

float UCataclysmEmpireTree::MovementSpeedFor(const FCataclysmEmpireTreePlayerBonuses& Bonuses)
{
	return 100.0f * Bonuses.MovementSpeed;
}

float UCataclysmEmpireTree::ExperienceFor(const FCataclysmEmpireTreePlayerBonuses& Bonuses,
										  const FCataclysmEmpireTreeDungeonState& State)
{
	// "PER ACTIVE CATACLYSM", with no cap: its text names none (Q2).
	return 100.0f * Bonuses.ExperiencePerActiveType * static_cast<float>(FMath::Max(0, State.ActiveTypes));
}

float UCataclysmEmpireTree::EnemiesTimesFor(const FCataclysmEmpireTreePlayerBonuses& Bonuses, float CityEnemiesMore)
{
	return FMath::Clamp((1.0f + Bonuses.EnemiesMore + CityEnemiesMore) * Bonuses.EnemiesTimes, FewestEnemiesTimes,
						MostEnemiesTimes);
}

float UCataclysmEmpireTree::EnemyExperienceTimes(const FCataclysmEmpireTreePlayerBonuses& Bonuses,
												 int32 ModifiersCarried)
{
	return 1.0f + Bonuses.EnemyExperienceMore
		+ Bonuses.ExperiencePerEnemyModifier * static_cast<float>(FMath::Max(0, ModifiersCarried));
}

float UCataclysmEmpireTree::RisesAgainChanceFor(const FCataclysmEmpireTreePlayerBonuses& Bonuses, int32 ActiveTypes)
{
	return FMath::Clamp(Bonuses.RisesAgainPerActiveType * static_cast<float>(FMath::Max(0, ActiveTypes)), 0.0f,
						FMath::Min(1.0f, Bonuses.RisesAgainCap));
}

float UCataclysmEmpireTree::DamageFor(const FCataclysmEmpireTreePlayerBonuses& Bonuses,
									  const FCataclysmEmpireTreeDungeonState& State)
{
	// PER POINT AND PER KIND, NO CAP: the four kinds are its limit (D2).
	return 100.0f * Bonuses.DamagePerKindDefeated * static_cast<float>(State.KindsDefeated);
}

TMap<FName, TArray<FCataclysmStatModifier>> UCataclysmEmpireTree::PlayerStatModifiersFor(
	const FCataclysmEmpireTreePlayerBonuses& Bonuses, const FCataclysmEmpireTreeDungeonState& State)
{
	TMap<FName, TArray<FCataclysmStatModifier>> Modifiers;
	auto Add = [&Modifiers](const TCHAR* Stat, ECataclysmStatBucket Bucket, float Value)
	{
		if (FMath::IsNearlyZero(Value))
		{
			return;
		}
		FCataclysmStatModifier Modifier;
		Modifier.Bucket = Bucket;
		Modifier.Source = ECataclysmModifierSource::EmpireTree;
		Modifier.Value = Value;
		Modifiers.FindOrAdd(FName(Stat)).Add(Modifier);
	};

	Add(TEXT("magic_find"), ECataclysmStatBucket::Flat, MagicFindFor(Bonuses, State));
	Add(TEXT("loot_quantity"), ECataclysmStatBucket::Increased, LootQuantityFor(Bonuses, State));
	Add(TEXT("movement_speed"), ECataclysmStatBucket::Increased, MovementSpeedFor(Bonuses));
	const float Damage = DamageFor(Bonuses, State);
	Add(TEXT("attack_damage"), ECataclysmStatBucket::Increased, Damage);
	Add(TEXT("spell_damage"), ECataclysmStatBucket::Increased, Damage);

	// AND THE CHARACTER'S EXPERIENCE, an increase to the stat a kill's experience is multiplied by
	// (`ACataclysmPlayerState::ExperienceAfterGain`), so the skills' share rises with it (Q4).
	Add(TEXT("experience_gain"), ECataclysmStatBucket::Increased, ExperienceFor(Bonuses, State));
	return Modifiers;
}

const TArray<FName>& UCataclysmEmpireTree::PlayerStats()
{
	static const TArray<FName> Stats = {
		FName(TEXT("magic_find")), FName(TEXT("loot_quantity")), FName(TEXT("movement_speed")),
		FName(TEXT("attack_damage")), FName(TEXT("spell_damage")), FName(TEXT("experience_gain"))};
	return Stats;
}

TArray<FString> UCataclysmEmpireTree::BranchNames()
{
	// THE SOURCE FILE'S OWN ORDER: "Branches: Architect (NE), Explorer (SE), Treasury (SW), Artisan (NW)".
	return {TEXT("Architect"), TEXT("Explorer"), TEXT("Treasury"), TEXT("Artisan"), CentreBranch};
}

const FCataclysmEmpireTreeNodeRow* UCataclysmEmpireTree::FindNode(const UDataTable* NodeTable, FName Node)
{
	if (!NodeTable || Node.IsNone())
	{
		return nullptr;
	}
	return NodeTable->FindRow<FCataclysmEmpireTreeNodeRow>(Node, TEXT("UCataclysmEmpireTree::FindNode"),
														   /*bWarnIfMissing=*/false);
}

FString UCataclysmEmpireTree::BranchOf(const UDataTable* NodeTable, FName Node)
{
	const FCataclysmEmpireTreeNodeRow* Row = FindNode(NodeTable, Node);
	return Row ? Row->Branch : FString();
}

TArray<FName> UCataclysmEmpireTree::NodesIn(const UDataTable* NodeTable, const FString& Branch)
{
	TArray<TPair<FName, const FCataclysmEmpireTreeNodeRow*>> Found;
	CataclysmEmpireTreeTables::ForEachNode(NodeTable, [&](FName Key, const FCataclysmEmpireTreeNodeRow& Row)
	{
		if (Row.Branch == Branch)
		{
			Found.Add({Key, &Row});
		}
	});

	// A DATATABLE KEEPS ITS ROWS IN A TMAP, so without a sort the order would change between imports.
	Found.Sort([](const TPair<FName, const FCataclysmEmpireTreeNodeRow*>& Left,
				  const TPair<FName, const FCataclysmEmpireTreeNodeRow*>& Right)
	{
		if (Left.Value->PositionY != Right.Value->PositionY)
		{
			return Left.Value->PositionY < Right.Value->PositionY;
		}
		if (Left.Value->PositionX != Right.Value->PositionX)
		{
			return Left.Value->PositionX < Right.Value->PositionX;
		}
		return Left.Key.LexicalLess(Right.Key);
	});

	TArray<FName> Out;
	Out.Reserve(Found.Num());
	for (const TPair<FName, const FCataclysmEmpireTreeNodeRow*>& Each : Found)
	{
		Out.Add(Each.Key);
	}
	return Out;
}

int32 UCataclysmEmpireTree::SpentInBranch(const UDataTable* NodeTable, const FCataclysmPassiveAllocation& Allocation,
										  const FString& Branch)
{
	int32 Sum = 0;
	for (const FCataclysmSpentNode& Spent : Allocation.Nodes)
	{
		if (Spent.Points > 0 && BranchOf(NodeTable, Spent.Node) == Branch)
		{
			Sum += Spent.Points;
		}
	}
	return Sum;
}

// ---------------------------------------------------------------------------
// The circles: which nodes work in a run of which tier
// ---------------------------------------------------------------------------

int32 UCataclysmEmpireTree::WorksFromTier(const UDataTable* NodeTable, FName Node)
{
	const FCataclysmEmpireTreeNodeRow* Row = FindNode(NodeTable, Node);
	return Row ? FMath::Clamp(Row->WorksFromTier, 1, UCataclysmEmpireRun::EverythingOpenTier) : 1;
}

bool UCataclysmEmpireTree::IsAsleep(const UDataTable* NodeTable, FName Node, int32 OpenTier)
{
	return WorksFromTier(NodeTable, Node) > OpenTier;
}

FCataclysmPassiveAllocation UCataclysmEmpireTree::WakingAllocation(const UDataTable* NodeTable,
																   const UDataTable* EffectTable,
																   const FCataclysmPassiveAllocation& Allocation,
																   int32 OpenTier)
{
	FCataclysmPassiveAllocation Waking = Allocation;
	if (OpenTier >= UCataclysmEmpireRun::EverythingOpenTier)
	{
		return Waking;
	}

	Waking.Nodes.RemoveAll([NodeTable, OpenTier](const FCataclysmSpentNode& Spent)
	{
		return IsAsleep(NodeTable, Spent.Node, OpenTier);
	});

	if (Waking.ExtraOption > 0)
	{
		// THE EXTRA OPTION SLEEPS WITH THE MILESTONE IT IS ON, AND WITH THE MILESTONE THAT GRANTS IT. The second is read
		// from the effect row, as `RefusalForChoosingExtraOption` reads it: Imperial Prowess is an option of the last
		// milestone, which works from tier 4, and its pick sits on an earlier one that works sooner.
		bool bGranterAwake = false;
		if (EffectTable)
		{
			for (const TPair<FName, uint8*>& Pair : EffectTable->GetRowMap())
			{
				const FCataclysmEmpireTreeEffectRow* Row = reinterpret_cast<const FCataclysmEmpireTreeEffectRow*>(Pair.Value);
				if (Row && Row->Effect == ECataclysmEmpireTreeEffect::ExtraEarlierMilestoneOption)
				{
					bGranterAwake = !IsAsleep(NodeTable, FName(*Row->Node), OpenTier);
					break;
				}
			}
		}
		if (!bGranterAwake || IsAsleep(NodeTable, Waking.ExtraOptionNode, OpenTier))
		{
			Waking.SetExtraOption(NAME_None, 0);
		}
	}
	return Waking;
}

int32 UCataclysmEmpireTree::SpentAwake(const UDataTable* NodeTable, const FCataclysmPassiveAllocation& Allocation,
									   int32 OpenTier, const FString& InBranch)
{
	int32 Sum = 0;
	for (const FCataclysmSpentNode& Spent : Allocation.Nodes)
	{
		if (Spent.Points > 0 && !IsAsleep(NodeTable, Spent.Node, OpenTier)
			&& (InBranch.IsEmpty() || BranchOf(NodeTable, Spent.Node) == InBranch))
		{
			Sum += Spent.Points;
		}
	}
	return Sum;
}

FString UCataclysmEmpireTree::SleepingLine(const UDataTable* NodeTable, FName Node, int32 OpenTier)
{
	if (!IsAsleep(NodeTable, Node, OpenTier))
	{
		return FString();
	}
	return FString::Printf(TEXT("Works from tier %d. This run is in tier %d."), WorksFromTier(NodeTable, Node),
						   FMath::Max(1, OpenTier));
}

int32 UCataclysmEmpireTree::WholePointsIn(double Bank)
{
	return FMath::Max(0, static_cast<int32>(FMath::FloorToDouble(Bank + BankNoise)));
}

// ---------------------------------------------------------------------------
// What is open
// ---------------------------------------------------------------------------

bool UCataclysmEmpireTree::EdgesAllow(const UDataTable* NodeTable, const UDataTable* EdgeTable,
									  const FCataclysmPassiveAllocation& Allocation, FName Node)
{
	const FCataclysmEmpireTreeNodeRow* Row = FindNode(NodeTable, Node);
	if (!Row)
	{
		return false;
	}

	if (Row->Kind == CapstoneKind)
	{
		return true;
	}

	const FString Key = Node.ToString();
	bool bAnyEdge = false;
	bool bAnySatisfied = false;
	CataclysmEmpireTreeTables::ForEachEdge(EdgeTable, [&](const FCataclysmEmpireTreeEdgeRow& Edge)
	{
		if (Edge.Target != Key)
		{
			return;
		}

		bAnyEdge = true;
		if (Allocation.PointsIn(FName(*Edge.Source)) >= Edge.RequiredPoints)
		{
			bAnySatisfied = true;
		}
	});

	// NO EDGE MEANS OPEN: nineteen nodes start the tree since the moves of 2026-12-30, one or more at the inner edge of
	// each branch. ANY ONE SATISFIED EDGE OPENS IT: twenty nodes have two, and two edges into one node are two routes to
	// it (C2).
	return !bAnyEdge || bAnySatisfied;
}

bool UCataclysmEmpireTree::CapstoneThreshold(const UDataTable* NodeTable,
											 const FCataclysmPassiveAllocation& Allocation, FName Node,
											 int32& OutThreshold, int32& OutSpent, FString& OutWhere)
{
	const FCataclysmEmpireTreeNodeRow* Row = FindNode(NodeTable, Node);
	if (!Row || Row->Kind != CapstoneKind)
	{
		return false;
	}

	OutThreshold = Row->Threshold;
	if (Row->Branch == CentreBranch)
	{
		OutSpent = SpentInTree(Allocation);
		OutWhere = TEXT("the tree");
	}
	else
	{
		OutSpent = SpentInBranch(NodeTable, Allocation, Row->Branch);
		OutWhere = FString::Printf(TEXT("the %s branch"), *Row->Branch);
	}
	return true;
}

FString UCataclysmEmpireTree::WaitsOn(const UDataTable* NodeTable, FName Node)
{
	const FCataclysmEmpireTreeNodeRow* Row = FindNode(NodeTable, Node);
	return Row ? Row->WaitsOn : FString();
}

FString UCataclysmEmpireTree::OptionWaitsOn(const UDataTable* NodeTable, FName Node, int32 Option)
{
	const FCataclysmEmpireTreeNodeRow* Row = FindNode(NodeTable, Node);
	return Row ? CataclysmEmpireTreeTables::OptionField(*Row, Option, /*bWaitsOn=*/true) : FString();
}

// ---------------------------------------------------------------------------
// Spending
// ---------------------------------------------------------------------------

FString UCataclysmEmpireTree::RefusalForSpending(const UDataTable* NodeTable, const UDataTable* EdgeTable,
												 const FCataclysmPassiveAllocation& Allocation, FName Node,
												 double Bank)
{
	const FCataclysmEmpireTreeNodeRow* Row = FindNode(NodeTable, Node);
	if (!Row)
	{
		return FString::Printf(TEXT("%s is not a node of the empire upgrade tree."), *Node.ToString());
	}

	// A NODE NOT BUILT YET IS BOUGHT LIKE ANY OTHER, issue #3015: refused, it shut the path behind it. The owner: "make
	// it so you can still buy them even if they don't do anything"; the coordinating session chose that of the two. It
	// has no effect row, so it grants nothing; the screen marks it "not built yet".

	if (Allocation.PointsIn(Node) >= Row->MaxPoints)
	{
		return FString::Printf(TEXT("%s is full at %d point%s."), *Row->NodeName, Row->MaxPoints,
							   Row->MaxPoints == 1 ? TEXT("") : TEXT("s"));
	}

	if (WholePointsIn(Bank) < 1)
	{
		// NO FRACTION IN THE SENTENCE, issue #3012: the screen shows whole points only.
		return FString(TEXT("No empire upgrade point to spend: a node takes a whole point."));
	}

	int32 Threshold = 0;
	int32 Spent = 0;
	FString Where;
	if (CapstoneThreshold(NodeTable, Allocation, Node, Threshold, Spent, Where))
	{
		if (Spent < Threshold)
		{
			return FString::Printf(TEXT("%s opens at %d points spent in %s. %d so far."), *Row->NodeName, Threshold,
								   *Where, Spent);
		}

		if (CataclysmEmpireTreeTables::IsCentreCapstone(*Row) && Allocation.ChosenOptionIn(Node) <= 0)
		{
			return FString::Printf(TEXT("Choose one of %s's three options first."), *Row->NodeName);
		}

		return FString();
	}

	if (!EdgesAllow(NodeTable, EdgeTable, Allocation, Node))
	{
		return FString::Printf(TEXT("%s is shut. Nothing leading to it is invested in far enough."), *Row->NodeName);
	}

	return FString();
}

bool UCataclysmEmpireTree::Spend(const UDataTable* NodeTable, const UDataTable* EdgeTable,
								 FCataclysmPassiveAllocation& Allocation, FName Node, double& Bank,
								 FString& OutReason)
{
	OutReason = RefusalForSpending(NodeTable, EdgeTable, Allocation, Node, Bank);
	if (!OutReason.IsEmpty())
	{
		return false;
	}

	Allocation.Add(Node, 1);
	Bank = FMath::Max(0.0, Bank - PointCost);
	return true;
}

// ---------------------------------------------------------------------------
// The centre capstones' choices
// ---------------------------------------------------------------------------

TArray<FString> UCataclysmEmpireTree::OptionNamesOf(const FCataclysmEmpireTreeNodeRow& Row)
{
	return {Row.Option1Name, Row.Option2Name, Row.Option3Name};
}

TArray<FString> UCataclysmEmpireTree::OptionDescriptionsOf(const FCataclysmEmpireTreeNodeRow& Row)
{
	return {Row.Option1Description, Row.Option2Description, Row.Option3Description};
}

FString UCataclysmEmpireTree::RefusalForChoosingOption(const UDataTable* NodeTable,
													   const FCataclysmPassiveAllocation& Allocation, FName Node,
													   int32 Option)
{
	const FCataclysmEmpireTreeNodeRow* Row = FindNode(NodeTable, Node);
	if (!Row)
	{
		return FString::Printf(TEXT("%s is not a node of the empire upgrade tree."), *Node.ToString());
	}

	const bool bCapstone = CataclysmEmpireTreeTables::IsCentreCapstone(*Row);
	if (!bCapstone && Row->Option1Name.IsEmpty())
	{
		return FString::Printf(TEXT("%s offers no choice."), *Row->NodeName);
	}

	const FString& Name = CataclysmEmpireTreeTables::OptionField(*Row, Option, /*bWaitsOn=*/false);
	if (Name.IsEmpty())
	{
		return bCapstone ? FString::Printf(TEXT("Choose 1, 2 or 3, not %d."), Option)
						 : FString::Printf(TEXT("Choose 1 or 2, not %d."), Option);
	}

	const FString& Needs = CataclysmEmpireTreeTables::OptionField(*Row, Option, /*bWaitsOn=*/true);
	if (!Needs.IsEmpty())
	{
		return FString::Printf(TEXT("%s cannot be chosen yet: it needs %s."), *Name, *Needs);
	}

	// A KEYSTONE'S CHOICE IS OPEN WHILE ITS POINT IS HELD, one already made or not (`OffersAKeystoneChoice`).
	if (!bCapstone)
	{
		return Allocation.PointsIn(Node) > 0 ? FString() : FString::Printf(TEXT("Buy %s first."), *Row->NodeName);
	}

	// A CHOICE STANDS UNTIL A RESPEC, which clears all four (the coordinating session's Q3). Choosing again would be a
	// respec of one capstone for nothing.
	const int32 Already = Allocation.ChosenOptionIn(Node);
	if (Already > 0 && Already != Option)
	{
		return FString::Printf(TEXT("%s is already committed to %s. A respec of the empire tree frees the choice."),
							   *Row->NodeName, *CataclysmEmpireTreeTables::OptionField(*Row, Already, /*bWaitsOn=*/false));
	}

	// THE THRESHOLD IS ASKED HERE TOO, so a choice cannot run ahead of the tier: otherwise all four could be decided at
	// the first point and spent into later with nothing left to decide.
	int32 Threshold = 0;
	int32 Spent = 0;
	FString Where;
	CapstoneThreshold(NodeTable, Allocation, Node, Threshold, Spent, Where);
	if (Spent < Threshold)
	{
		return FString::Printf(TEXT("%s opens at %d points spent in %s. %d so far."), *Row->NodeName, Threshold, *Where,
							   Spent);
	}

	return FString();
}

bool UCataclysmEmpireTree::ChooseOption(const UDataTable* NodeTable, FCataclysmPassiveAllocation& Allocation,
										FName Node, int32 Option, FString& OutReason)
{
	OutReason = RefusalForChoosingOption(NodeTable, Allocation, Node, Option);
	if (!OutReason.IsEmpty())
	{
		return false;
	}

	Allocation.SetChosenOption(Node, Option);
	return true;
}

FString UCataclysmEmpireTree::ExtraOptionGranterName(const UDataTable* NodeTable, const UDataTable* EffectTable)
{
	if (!NodeTable || !EffectTable)
	{
		return FString();
	}
	for (const TPair<FName, uint8*>& Pair : EffectTable->GetRowMap())
	{
		const FCataclysmEmpireTreeEffectRow* Row = reinterpret_cast<const FCataclysmEmpireTreeEffectRow*>(Pair.Value);
		if (Row && Row->Effect == ECataclysmEmpireTreeEffect::ExtraEarlierMilestoneOption)
		{
			const FCataclysmEmpireTreeNodeRow* Node = FindNode(NodeTable, FName(*Row->Node));
			return Node ? CataclysmEmpireTreeTables::OptionField(*Node, Row->Option, /*bWaitsOn=*/false) : FString();
		}
	}
	return FString();
}

FString UCataclysmEmpireTree::RefusalForChoosingExtraOption(const UDataTable* NodeTable, const UDataTable* EffectTable,
															const FCataclysmPassiveAllocation& Allocation, FName Node,
															int32 Option)
{
	const FCataclysmEmpireTreeNodeRow* Row = FindNode(NodeTable, Node);
	if (!Row)
	{
		return FString::Printf(TEXT("%s is not a node of the empire upgrade tree."), *Node.ToString());
	}

	// THE MILESTONE THAT GRANTS THE PICK, AND ITS THRESHOLD: read from the effect row rather than named, as every other
	// node here is. No row, or the row's option not held, is no extra pick.
	const FCataclysmEmpireTreeEffectRow* Granting = nullptr;
	if (EffectTable)
	{
		for (const TPair<FName, uint8*>& Pair : EffectTable->GetRowMap())
		{
			const FCataclysmEmpireTreeEffectRow* Effect = reinterpret_cast<const FCataclysmEmpireTreeEffectRow*>(Pair.Value);
			if (Effect && Effect->Effect == ECataclysmEmpireTreeEffect::ExtraEarlierMilestoneOption)
			{
				Granting = Effect;
				break;
			}
		}
	}
	const FString Granter = ExtraOptionGranterName(NodeTable, EffectTable);
	const int32 Allowed = PlayerBonusesFor(NodeTable, EffectTable, Allocation).ExtraEarlierMilestoneOptions;
	if (!Granting || Allowed <= 0)
	{
		return FString::Printf(TEXT("A second option of %s can be taken only with %s, chosen and its point bought."),
							   *Row->NodeName, Granter.IsEmpty() ? TEXT("a node that grants one") : *Granter);
	}

	if (!CataclysmEmpireTreeTables::IsCentreCapstone(*Row))
	{
		return FString::Printf(TEXT("%s offers no choice."), *Row->NodeName);
	}

	const FString& Name = CataclysmEmpireTreeTables::OptionField(*Row, Option, /*bWaitsOn=*/false);
	if (Name.IsEmpty())
	{
		return FString::Printf(TEXT("Choose 1, 2 or 3, not %d."), Option);
	}

	// "FROM A PREVIOUS TIER": a milestone whose threshold is below the granting milestone's. The granting milestone
	// itself is not one.
	const FCataclysmEmpireTreeNodeRow* GrantingRow = FindNode(NodeTable, FName(*Granting->Node));
	if (!GrantingRow || Row->Threshold >= GrantingRow->Threshold)
	{
		return FString::Printf(TEXT("%s takes an option from a tier before %s, and %s is not one."), *Granter,
							   GrantingRow ? *GrantingRow->NodeName : TEXT("its own"), *Row->NodeName);
	}

	// J1: AN ADDITIONAL OPTION, BESIDE THE ONE ALREADY TAKEN THERE, so that one must be chosen and its point bought.
	const int32 Chosen = Allocation.ChosenOptionIn(Node);
	if (Chosen <= 0 || Allocation.PointsIn(Node) <= 0)
	{
		return FString::Printf(TEXT("%s's own option must be chosen and its point bought before %s can add another."),
							   *Row->NodeName, *Granter);
	}
	if (Chosen == Option)
	{
		return FString::Printf(TEXT("%s is already %s's choice."), *Name, *Row->NodeName);
	}

	// J4: AN OPTION WAITING ON A SYSTEM IS REFUSED HERE AS IT IS AS A CHOICE.
	const FString& Needs = CataclysmEmpireTreeTables::OptionField(*Row, Option, /*bWaitsOn=*/true);
	if (!Needs.IsEmpty())
	{
		return FString::Printf(TEXT("%s cannot be chosen yet: it needs %s."), *Name, *Needs);
	}

	// J2 AND J5: ONE EXTRA OPTION IN TOTAL, AND IT STANDS UNTIL A RESPEC.
	if (Allocation.ExtraOption > 0)
	{
		const FCataclysmEmpireTreeNodeRow* Taken = FindNode(NodeTable, Allocation.ExtraOptionNode);
		const FString TakenName = Taken
			? CataclysmEmpireTreeTables::OptionField(*Taken, Allocation.ExtraOption, /*bWaitsOn=*/false)
			: Allocation.ExtraOptionNode.ToString();
		return FString::Printf(TEXT("%s's extra option is already taken: %s. A respec of the empire tree frees it."),
							   *Granter, *TakenName);
	}

	return FString();
}

bool UCataclysmEmpireTree::ChooseExtraOption(const UDataTable* NodeTable, const UDataTable* EffectTable,
											 FCataclysmPassiveAllocation& Allocation, FName Node, int32 Option,
											 FString& OutReason)
{
	OutReason = RefusalForChoosingExtraOption(NodeTable, EffectTable, Allocation, Node, Option);
	if (!OutReason.IsEmpty())
	{
		return false;
	}

	Allocation.SetExtraOption(Node, Option);
	return true;
}

bool UCataclysmEmpireTree::OffersAnExtraOption(const UDataTable* NodeTable, const UDataTable* EffectTable,
											   const FCataclysmPassiveAllocation& Allocation, FName Node)
{
	for (int32 Option = 1; Option <= CapstoneOptions; ++Option)
	{
		if (RefusalForChoosingExtraOption(NodeTable, EffectTable, Allocation, Node, Option).IsEmpty())
		{
			return true;
		}
	}
	return false;
}

bool UCataclysmEmpireTree::IsCentreCapstone(const UDataTable* NodeTable, FName Node)
{
	const FCataclysmEmpireTreeNodeRow* Row = FindNode(NodeTable, Node);
	return Row && CataclysmEmpireTreeTables::IsCentreCapstone(*Row);
}

bool UCataclysmEmpireTree::OffersAKeystoneChoice(const UDataTable* NodeTable,
												 const FCataclysmPassiveAllocation& Allocation, FName Node)
{
	const FCataclysmEmpireTreeNodeRow* Row = FindNode(NodeTable, Node);
	return Row && !CataclysmEmpireTreeTables::IsCentreCapstone(*Row) && !Row->Option1Name.IsEmpty()
		&& Allocation.PointsIn(Node) > 0;
}

bool UCataclysmEmpireTree::AwaitsAnOptionChoice(const UDataTable* NodeTable,
												const FCataclysmPassiveAllocation& Allocation, FName Node)
{
	const FCataclysmEmpireTreeNodeRow* Row = FindNode(NodeTable, Node);
	if (!Row || !CataclysmEmpireTreeTables::IsCentreCapstone(*Row) || Allocation.ChosenOptionIn(Node) > 0)
	{
		return false;
	}

	int32 Threshold = 0;
	int32 Spent = 0;
	FString Where;
	CapstoneThreshold(NodeTable, Allocation, Node, Threshold, Spent, Where);
	if (Spent < Threshold)
	{
		return false;
	}

	for (int32 Option = 1; Option <= CapstoneOptions; ++Option)
	{
		if (RefusalForChoosingOption(NodeTable, Allocation, Node, Option).IsEmpty())
		{
			return true;
		}
	}
	return false;
}

// ---------------------------------------------------------------------------
// Respec
// ---------------------------------------------------------------------------

int32 UCataclysmEmpireTree::RespecDays(int32 LethalityRung)
{
	return UCataclysmDayClock::DeathDayCostFor(LethalityRung);
}

FString UCataclysmEmpireTree::RefusalForRespec(const FCataclysmPassiveAllocation& Allocation, bool bRunBeingPlayed)
{
	if (Allocation.Nodes.Num() == 0)
	{
		return TEXT("Nothing is spent or chosen in the empire upgrade tree, so there is nothing to respec.");
	}

	if (!bRunBeingPlayed)
	{
		return TEXT("A respec of the empire upgrade tree costs days of a run, and no run is being played.");
	}

	return FString();
}

int32 UCataclysmEmpireTree::Respec(FCataclysmPassiveAllocation& Allocation, double& Bank, bool bRunBeingPlayed,
								   FString& OutReason)
{
	OutReason = RefusalForRespec(Allocation, bRunBeingPlayed);
	if (!OutReason.IsEmpty())
	{
		return 0;
	}

	const int32 Returned = Allocation.Total();
	Bank += static_cast<double>(Returned) * PointCost;
	Allocation.Clear();
	return Returned;
}

int32 UCataclysmEmpireTree::ReturnPointsOfRetiredNodes(const UDataTable* NodeTable,
														FCataclysmPassiveAllocation& Allocation, double& Bank)
{
	// NO TABLE, OR A TABLE WITH NO ROWS: NOTHING IS RETURNED. Against an empty table every node would read as retired
	// and the player's whole empire allocation would be refunded on load. A table loads with no rows when its asset
	// fails to read them, and nothing in the load path stops that. The passive tree's refund has the same guard (the
	// Shadow tree's C++ slices, 2026-12-21); this is the "every point pays" batch's section D.
	if (NodeTable == nullptr || NodeTable->GetRowMap().Num() == 0)
	{
		return 0;
	}

	int32 Returned = 0;
	Allocation.Nodes.RemoveAll([NodeTable, &Returned](const FCataclysmSpentNode& Spent)
	{
		if (FindNode(NodeTable, Spent.Node) != nullptr)
		{
			return false;
		}
		Returned += Spent.Points;
		return true;
	});
	if (Allocation.ExtraOption > 0 && FindNode(NodeTable, Allocation.ExtraOptionNode) == nullptr)
	{
		Allocation.SetExtraOption(NAME_None, 0);
	}
	Bank += static_cast<double>(Returned) * PointCost;
	return Returned;
}

bool UCataclysmEmpireTree::GiveAFreeRespecForOlderNodes(int32& NodesMade, int32& FreeRespecs)
{
	if (NodesMade >= NodesMadeNow)
	{
		return false;
	}
	NodesMade = NodesMadeNow;
	FreeRespecs = FMath::Max(FreeRespecs, 1);
	return true;
}
