// Copyright Stephen Dubois. All Rights Reserved.

#include "Empire/CataclysmCityUpgrade.h"

int32 UCataclysmCityUpgradeRules::SlotsFor(int32 LethalityRung)
{
	// RUNG 2 IS HERETIC, the same numbering `UCataclysmDayClock::DeathDayCostFor`
	// uses. Anything else gets the ordinary three, so an unrecognised rung is
	// the forgiving answer rather than zero slots.
	return LethalityRung == 2 ? SlotsOnHeretic : SlotsNormally;
}

int32 UCataclysmCityUpgradeRules::BuildDaysFor(int32 UpgradeTier)
{
	// THE ENDS OF THE LADDER, so a tier nothing can reach still reads a day count rather than none.
	if (UpgradeTier >= 3)
	{
		return BuildDaysTier3;
	}
	return UpgradeTier == 2 ? BuildDaysTier2 : BuildDaysTier1;
}

int32 UCataclysmCityUpgradeRules::OpenTierForLevel(int32 Level)
{
	return FMath::Clamp(Level, 1, HighestTier);
}

FString UCataclysmCityUpgradeRules::LevelOpensText(int32 Level)
{
	const int32 Shown = FMath::Clamp(Level, 1, HighestTier);
	return FString::Printf(TEXT("Level %d opens in tier %d."), Shown, OpenTierForLevel(Shown));
}

bool UCataclysmCityUpgradeRules::IsBuilt(ECataclysmCityUpgradeEffect Effect)
{
	switch (Effect)
	{
	// THE TEN ARCHITECT UPGRADES, all of which act on a city's own defence,
	// population, or the dungeons standing on it. Everything they need already
	// exists: the map owns the cities and the run owns the dungeons.
	case ECataclysmCityUpgradeEffect::MaxDefence:
	case ECataclysmCityUpgradeEffect::MaxPopulation:
	case ECataclysmCityUpgradeEffect::RemoveDungeons:
	case ECataclysmCityUpgradeEffect::RestoreDefence:
	case ECataclysmCityUpgradeEffect::RestorePopulation:
	case ECataclysmCityUpgradeEffect::ResistDefenceLoss:
	case ECataclysmCityUpgradeEffect::ResistPopulationLoss:
	case ECataclysmCityUpgradeEffect::HealDefenceEvery:
	case ECataclysmCityUpgradeEffect::RecoverPopulationEvery:
	case ECataclysmCityUpgradeEffect::RestoreDefenceOnClear:

	// AND THE FOUR EXPLORER UPGRADES ON THE DUNGEONS A CITY RECEIVES: the cap takes a full city out of the target list
	// so the wave lands elsewhere, and the three of 2027-01-01 make what stands here wait longer, hold more enemies and
	// have enemies with less health.
	case ECataclysmCityUpgradeEffect::DungeonCap:
	case ECataclysmCityUpgradeEffect::DungeonsWaitLonger:
	case ECataclysmCityUpgradeEffect::DungeonEnemiesMore:
	case ECataclysmCityUpgradeEffect::DungeonEnemyHealthLess:

	// AND THE FIVE THAT CHANGE WHAT A KILL THERE PAYS, issue #2781: the four
	// Treasurer upgrades and the Artisan one. A kill in a dungeon standing on the
	// city reads them through `DungeonRewardsOf`.
	case ECataclysmCityUpgradeEffect::DungeonExperience:
	case ECataclysmCityUpgradeEffect::DungeonMagicFind:
	case ECataclysmCityUpgradeEffect::DungeonGold:
	case ECataclysmCityUpgradeEffect::DungeonLoot:
	case ECataclysmCityUpgradeEffect::DungeonCraftingMaterials:

	// AND THE CLEANSE, since issue #2838: gated on the difficulty tier and bought once a run, both in
	// `UCataclysmEmpireRun::WouldBuyCityUpgrade`.
	case ECataclysmCityUpgradeEffect::CleanseEveryCity:
		return true;

	// EVERYTHING ELSE IS WAITING ON A SYSTEM THAT DOES NOT EXIST. Listed rather
	// than defaulted, so adding a value to the enum without deciding this is a
	// compiler warning rather than a silent "not built".

	case ECataclysmCityUpgradeEffect::SubTypeChanceHorde:
	case ECataclysmCityUpgradeEffect::SubTypeChanceElite:
	case ECataclysmCityUpgradeEffect::SubTypeChanceSacrificial:
	case ECataclysmCityUpgradeEffect::SubTypeChanceVolatile:
		// Issue #41. Nothing rolls a dungeon sub-type.
		return false;

	case ECataclysmCityUpgradeEffect::None:
	default:
		return false;
	}
}

TArray<ECataclysmCityUpgradeEffect> UCataclysmCityUpgradeRules::AllEffects()
{
	TArray<ECataclysmCityUpgradeEffect> Effects;

	// ONE PER ROW OF THE SHEET, and `None` is not one of them.
	//
	// TWO TESTS HOLD THE COUNT AT TWENTY-FOUR FROM OPPOSITE SIDES.
	// `Cataclysm.CityUpgrade.OnlyTheEffectsThatAreBuiltReportAsBuilt` checks
	// this list has 24 entries, and
	// `Cataclysm.CityUpgrade.EveryRowOfTheTableMapsToAnEffect` checks the
	// DataTable has 24 rows and that each maps to a distinct effect. So a row
	// added without a value, or a value added without a row, fails one of them.
	//
	// THE BOUND IS WRITTEN OUT RATHER THAN READ FROM THE REFLECTED ENUM. A
	// twenty-fifth value added here without a row would go unchecked by the
	// first test, which compares against this same literal -- but it cannot
	// reach a player, because an upgrade only enters the game through a table
	// row and a twenty-fifth row fails the second test loudly.
	//
	// 12 TO 14 LEFT THE SHEET ON 2027-01-01 AND 25 TO 27 STAND ON THEIR ROWS, so there are still 24.
	for (int32 Value = 1; Value <= static_cast<int32>(ECataclysmCityUpgradeEffect::DungeonEnemyHealthLess); ++Value)
	{
		if (Value < 12 || Value > 14) // No effect holds these numbers since 2027-01-01.
		{
			Effects.Add(static_cast<ECataclysmCityUpgradeEffect>(Value));
		}
	}

	return Effects;
}

FCataclysmCityDungeonRewards UCataclysmCityUpgradeRules::DungeonRewardsOf(const TArray<FCataclysmCityUpgrade>& Upgrades)
{
	// EACH UPGRADE AT ITS OWN FIGURE, the tier 1 one (ruling 3). EVERY "MORE" MULTIPLIES AND THE MAGIC FIND ADDS (ruling
	// 2): a percentage of 0.25 is 25% more, a multiplier of 2 is twice, and 0.10 of magic find is ten points.
	FCataclysmCityDungeonRewards Rewards;
	for (const FCataclysmCityUpgrade& Upgrade : Upgrades)
	{
		switch (Upgrade.Effect)
		{
		case ECataclysmCityUpgradeEffect::DungeonExperience:
			Rewards.ExperienceMore *= FMath::Max(0.0f, Upgrade.Value);
			break;
		case ECataclysmCityUpgradeEffect::DungeonMagicFind:
			Rewards.MagicFindIncreased += 100.0f * Upgrade.Value;
			break;
		case ECataclysmCityUpgradeEffect::DungeonGold:
			Rewards.GoldMore *= 1.0f + FMath::Max(0.0f, Upgrade.Value);
			break;
		case ECataclysmCityUpgradeEffect::DungeonLoot:
			Rewards.LootMore *= 1.0f + FMath::Max(0.0f, Upgrade.Value);
			break;
		case ECataclysmCityUpgradeEffect::DungeonCraftingMaterials:
			Rewards.MaterialsMore *= 1.0f + FMath::Max(0.0f, Upgrade.Value);
			break;
		default:
			break;
		}
	}
	return Rewards;
}

int32 UCataclysmCityUpgradeRules::BuiltEffectCount()
{
	int32 Built = 0;

	for (const ECataclysmCityUpgradeEffect Effect : AllEffects())
	{
		if (IsBuilt(Effect))
		{
			++Built;
		}
	}

	return Built;
}

FString UCataclysmCityUpgradeRules::EffectName(
	ECataclysmCityUpgradeEffect Effect)
{
	switch (Effect)
	{
	case ECataclysmCityUpgradeEffect::MaxDefence:				return TEXT("MaxDefence");
	case ECataclysmCityUpgradeEffect::MaxPopulation:				return TEXT("MaxPopulation");
	case ECataclysmCityUpgradeEffect::RemoveDungeons:			return TEXT("RemoveDungeons");
	case ECataclysmCityUpgradeEffect::RestoreDefence:			return TEXT("RestoreDefence");
	case ECataclysmCityUpgradeEffect::RestorePopulation:		return TEXT("RestorePopulation");
	case ECataclysmCityUpgradeEffect::ResistDefenceLoss:		return TEXT("ResistDefenceLoss");
	case ECataclysmCityUpgradeEffect::ResistPopulationLoss:		return TEXT("ResistPopulationLoss");
	case ECataclysmCityUpgradeEffect::HealDefenceEvery:			return TEXT("HealDefenceEvery");
	case ECataclysmCityUpgradeEffect::RecoverPopulationEvery:	return TEXT("RecoverPopulationEvery");
	case ECataclysmCityUpgradeEffect::RestoreDefenceOnClear:	return TEXT("RestoreDefenceOnClear");
	case ECataclysmCityUpgradeEffect::DungeonCap:				return TEXT("DungeonCap");
	case ECataclysmCityUpgradeEffect::SubTypeChanceHorde:		return TEXT("SubTypeChanceHorde");
	case ECataclysmCityUpgradeEffect::SubTypeChanceElite:		return TEXT("SubTypeChanceElite");
	case ECataclysmCityUpgradeEffect::SubTypeChanceSacrificial:	return TEXT("SubTypeChanceSacrificial");
	case ECataclysmCityUpgradeEffect::SubTypeChanceVolatile:	return TEXT("SubTypeChanceVolatile");
	case ECataclysmCityUpgradeEffect::DungeonExperience:		return TEXT("DungeonExperience");
	case ECataclysmCityUpgradeEffect::DungeonMagicFind:			return TEXT("DungeonMagicFind");
	case ECataclysmCityUpgradeEffect::DungeonGold:				return TEXT("DungeonGold");
	case ECataclysmCityUpgradeEffect::DungeonLoot:				return TEXT("DungeonLoot");
	case ECataclysmCityUpgradeEffect::DungeonCraftingMaterials:	return TEXT("DungeonCraftingMaterials");
	case ECataclysmCityUpgradeEffect::CleanseEveryCity:			return TEXT("CleanseEveryCity");
	case ECataclysmCityUpgradeEffect::DungeonsWaitLonger:		return TEXT("DungeonsWaitLonger");
	case ECataclysmCityUpgradeEffect::DungeonEnemiesMore:		return TEXT("DungeonEnemiesMore");
	case ECataclysmCityUpgradeEffect::DungeonEnemyHealthLess:	return TEXT("DungeonEnemyHealthLess");
	case ECataclysmCityUpgradeEffect::None:
	default:													return TEXT("None");
	}
}

FString UCataclysmCityUpgradeRules::ResultText(
	ECataclysmCityUpgradeResult Result)
{
	switch (Result)
	{
	case ECataclysmCityUpgradeResult::Bought:
		return TEXT("Bought.");
	case ECataclysmCityUpgradeResult::RunHasNotBegun:
		return TEXT("There is no run to buy anything in.");
	case ECataclysmCityUpgradeResult::NoSuchCity:
		return TEXT("There is no such city.");
	case ECataclysmCityUpgradeResult::CityHasFallen:
		return TEXT("This city has fallen. Retake it first.");
	case ECataclysmCityUpgradeResult::NoSlotsLeft:
		return TEXT("Every upgrade slot on this city is filled.");
	case ECataclysmCityUpgradeResult::AlreadyBought:
		return TEXT("This city already has that upgrade.");
	case ECataclysmCityUpgradeResult::EffectNotBuiltYet:
		return TEXT("That upgrade does nothing yet, so a slot cannot be spent "
					"on it.");
	case ECataclysmCityUpgradeResult::NotAnUpgrade:
		return TEXT("That is not an upgrade.");
	case ECataclysmCityUpgradeResult::CityIsBesieged:
		// WORDS OF ITS OWN SINCE ISSUE #2742's SECOND SLICE: until then it fell
		// to "Refused." below. Besieged is a Siege dungeon standing on the city
		// (`UCataclysmEmpireRun::IsBesieged`), and the owner's ruling of
		// 2026-09-05 keeps the effects of the upgrades it holds working.
		return TEXT("A Siege dungeon stands on this city, so it cannot be "
					"upgraded until that dungeon is gone. The upgrades it "
					"holds still work.");
	case ECataclysmCityUpgradeResult::BuildUnderWay:
		// ISSUE #2825: a city builds one upgrade at a time. The days left are on
		// the city screen's line for the build (`UCataclysmCityScreenLayout`).
		return TEXT("An upgrade is already being built on this city, and a "
					"city builds one at a time.");
	case ECataclysmCityUpgradeResult::NotEnoughGold:
		// THE AMOUNTS ARE NOT HERE: this module is not told them again. The city
		// screen says the price and how much more is needed
		// (`UCataclysmCityUpgradePurchase::RefusalText`).
		return TEXT("Not enough gold.");
	case ECataclysmCityUpgradeResult::RushNotHeld:
		// ISSUE #2832: said by `UCataclysmCityUpgradePurchase::Buy`, which reads the tree; the run never answers it.
		return TEXT("Rapid Funding, in the empire upgrade tree, is what lets an "
					"upgrade be rushed.");
	case ECataclysmCityUpgradeResult::BelowItsDifficultyTier:
		// ISSUE #2838: the words the coordinating session ruled on 2026-11-22. Only the cleanse has the gate.
		return FString::Printf(TEXT("Available from difficulty tier %d."),
							   UCataclysmCityUpgradeRules::CleanseLowestDifficultyTier);
	case ECataclysmCityUpgradeResult::AlreadyBoughtThisRun:
		// ISSUE #2838: the same ruling's words. Once a run, on any city.
		return TEXT("Already bought this run.");
	case ECataclysmCityUpgradeResult::AtTheTopTier:
		// ISSUE #1265: the words the coordinating session accepted on 2026-11-22. "LEVEL" SINCE 2026-12-30, the word the
		// city screen uses for a city upgrade everywhere; "tier" is the difficulty's.
		return FString::Printf(TEXT("Already at level %d."), UCataclysmCityUpgradeRules::HighestTier);
	case ECataclysmCityUpgradeResult::NotHeld:
		return TEXT("This city does not hold that upgrade, so there is nothing to raise.");
	case ECataclysmCityUpgradeResult::NoTierToRaiseTo:
		return TEXT("That upgrade has no level to raise it to.");
	case ECataclysmCityUpgradeResult::LevelNotOpenYet:
		// WITHOUT THE LEVEL, which this function is not told. The city screen says which, with `LevelOpensText`.
		return TEXT("That level opens in a higher tier.");
	default:
		return TEXT("Refused.");
	}
}
