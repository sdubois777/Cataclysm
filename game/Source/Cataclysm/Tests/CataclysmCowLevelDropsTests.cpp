// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "CataclysmTestWorld.h"
#include "Data/CataclysmDataRows.h"
#include "Dungeon/CataclysmDungeonGameMode.h"
#include "Empire/CataclysmDungeonKind.h"
#include "Engine/DataTable.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "HAL/IConsoleManager.h"
#include "Items/CataclysmDropRoll.h"
#include "Items/CataclysmDroppedItem.h"
#include "Items/CataclysmItem.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Misc/ScopeExit.h"
#include "Player/CataclysmGameMode.h"

/**
 * A Cow Level's drops: gear and gems roll their rarity at the next difficulty tier's chances, and a kill takes its
 * rolled gear count twice. Everything else a drop reads the tier for stays on the tier being played.
 *
 * THE PROJECT OWNER'S RULING OF 2026-12-04, verbatim: "cow levels should drop gear from a rarity or two higher than
 * what your current tier drops. Maybe give them the drop rates from the next tier up so that way there's a benefit to
 * run them." And to two questions the same day: "Yes, 2x item drops (Recommended)" and "Gems too". At the last tier
 * there is no next one, so the rarity is the last tier's own and the 2x still holds (the coordinating session's
 * ruling, as a judgement). See `docs/DECISIONS.md`.
 *
 * EVERY CONTROL IS AN ORDINARY DUNGEON ON THE SAME TIER, rolling from the same seed. A test world has no authority
 * game mode, so the live tests give `SpawnDropsFor` and `SpawnGemsFor` what the kill site asks the world for
 * (`RarityTierFor`, `GearRollsFor`); `ACowLevelDungeonGameModeAnswersTheNextTierAndTwice` checks the game mode's own
 * answers.
 */

namespace CataclysmCowLevelDropsTest
{
	using FDrop = UCataclysmDropRoll;

	/** A table read from game/Data, so the tests read the shipped data rather than a fixture. */
	template <typename RowType>
	UDataTable* CowLevelTable(const TCHAR* FileName)
	{
		FString Contents;
		if (!FFileHelper::LoadFileToString(Contents, *(FPaths::ProjectDir() / TEXT("Data") / FileName)))
		{
			return nullptr;
		}
		UDataTable* Table = NewObject<UDataTable>();
		Table->RowStruct = RowType::StaticStruct();
		return Table->CreateTableFromCSVString(Contents).Num() > 0 ? nullptr : Table;
	}

	/** Every sub-type there is, None to Ascendant. */
	constexpr int32 CowLevelSubTypeCount = 10;

	ECataclysmDungeonSubType CowLevelSubTypeAt(int32 Index)
	{
		return static_cast<ECataclysmDungeonSubType>(Index);
	}

	FString CowLevelSubTypeName(ECataclysmDungeonSubType SubType)
	{
		const UEnum* Enum = StaticEnum<ECataclysmDungeonSubType>();
		return Enum ? Enum->GetNameStringByValue(static_cast<int64>(SubType)) : FString::FromInt(static_cast<int32>(SubType));
	}

	/** A console string held at console priority for as long as it is in scope. */
	struct FCowLevelScopedConsoleString
	{
		FCowLevelScopedConsoleString(const TCHAR* Name, const TCHAR* Value)
		{
			Variable = IConsoleManager::Get().FindConsoleVariable(Name);
			if (Variable)
			{
				Previous = Variable->GetString();
				Variable->Set(Value, ECVF_SetByConsole);
			}
		}

		~FCowLevelScopedConsoleString()
		{
			if (Variable)
			{
				Variable->Set(*Previous, ECVF_SetByConsole);
			}
		}

		IConsoleVariable* Variable = nullptr;
		FString Previous;
	};

	/** What one set of kills left on the floor, counted by kind. */
	struct FCowLevelFloor
	{
		int32 Gear = 0;
		int32 Materials = 0;
		int32 Gems = 0;
		int32 RarestGear = -1;
		int32 RarestGem = -1;
		int32 GearAtTheWrongTier = 0;
		int32 AffixesAboveTheCap = 0;
		int32 Unreadable = 0;
	};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmCowLevelRarityTierTest,
	"Cataclysm.CowLevelDrops.ACowLevelRollsRarityAtTheNextTierAndNoOtherSubTypeDoes",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * CL1. `RarityTierFor` at every tier and every sub-type: a Cow Level is the next tier up, and the last tier's own at
 * the last; every other sub-type is the tier itself (the control). Written out rather than computed, so a change to
 * the rule cannot pass by moving its own expectation.
 */
bool FCataclysmCowLevelRarityTierTest::RunTest(const FString&)
{
	using namespace CataclysmCowLevelDropsTest;

	const int32 CowLevelExpected[] = {2, 3, 4, 5, 6, 7, 8, 8};
	for (int32 Tier = 1; Tier <= FDrop::DifficultyTiers; ++Tier)
	{
		for (int32 Index = 0; Index < CowLevelSubTypeCount; ++Index)
		{
			const ECataclysmDungeonSubType SubType = CowLevelSubTypeAt(Index);
			const bool bCow = SubType == ECataclysmDungeonSubType::CowLevel;
			TestEqual(*FString::Printf(TEXT("%s at tier %d rolls rarity at tier %d"), *CowLevelSubTypeName(SubType),
									   Tier, bCow ? CowLevelExpected[Tier - 1] : Tier),
					  FDrop::RarityTierFor(Tier, SubType), bCow ? CowLevelExpected[Tier - 1] : Tier);
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmCowLevelGearRollsTest,
	"Cataclysm.CowLevelDrops.ACowLevelTakesItsRolledGearTwiceAndNoOtherSubTypeDoes",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** CL2. `GearRollsFor`: 2 on a Cow Level, 1 on every other sub-type (the control), and the constant is 2. */
bool FCataclysmCowLevelGearRollsTest::RunTest(const FString&)
{
	using namespace CataclysmCowLevelDropsTest;

	TestEqual(TEXT("the owner's 2x"), FDrop::CowLevelGearRolls, 2);
	for (int32 Index = 0; Index < CowLevelSubTypeCount; ++Index)
	{
		const ECataclysmDungeonSubType SubType = CowLevelSubTypeAt(Index);
		const int32 Expected = SubType == ECataclysmDungeonSubType::CowLevel ? 2 : 1;
		TestEqual(*FString::Printf(TEXT("%s takes its rolled gear %d time(s)"), *CowLevelSubTypeName(SubType), Expected),
				  FDrop::GearRollsFor(SubType), Expected);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmCowLevelItemSharesTest,
	"Cataclysm.CowLevelDrops.ACowLevelItemAtTierThreeRollsTierFoursRarityShares",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * CL3. 20,000 whole items through `RollItem` at difficulty tier 3, with the rarity tier `RarityTierFor(3, CowLevel)`,
 * and 20,000 more with none (the control, an ordinary dungeon on tier 3), from the same seed. Each item's rarity is
 * read back from what it carries. Every rung with an expected count of 20 or more lands within five standard
 * deviations of `RarityDistribution` at tier 4 for the Cow Level and at tier 3 for the control. Everyday is 49.1% at
 * tier 3 and 42.3% at tier 4 (`sim/cataclysm_sim/loot.py`), about 19 standard deviations apart at 20,000 items, so
 * neither can pass for the other.
 *
 * NOTHING ELSE MOVES: every item of both keeps `TierAtDrop` 3, and no affix is above tier 3's affix cap.
 */
bool FCataclysmCowLevelItemSharesTest::RunTest(const FString&)
{
	using namespace CataclysmCowLevelDropsTest;

	UDataTable* Bases = CowLevelTable<FCataclysmItemBaseRow>(TEXT("ItemBases.csv"));
	UDataTable* Affixes = CowLevelTable<FCataclysmAffixRow>(TEXT("Affixes.csv"));
	UDataTable* Rarities = CowLevelTable<FCataclysmGearRarityRow>(TEXT("GearRarity.csv"));
	UDataTable* Sockets = CowLevelTable<FCataclysmItemSocketRow>(TEXT("ItemSockets.csv"));
	UDataTable* AffixTiers = CowLevelTable<FCataclysmAffixTierRow>(TEXT("AffixTiers.csv"));
	UDataTable* WeaponSkills = CowLevelTable<FCataclysmWeaponSkillRow>(TEXT("WeaponSkills.csv"));
	UDataTable* Positive = CowLevelTable<FCataclysmEnchantmentRow>(TEXT("EnchantmentsPositive.csv"));
	UDataTable* Negative = CowLevelTable<FCataclysmEnchantmentRow>(TEXT("EnchantmentsNegative.csv"));
	if (!TestTrue(TEXT("every table loads"),
				  Bases && Affixes && Rarities && Sockets && AffixTiers && WeaponSkills && Positive && Negative))
	{
		return false;
	}

	constexpr int32 Played = 3;
	constexpr int32 Rolls = 20000;
	const int32 AffixCap = FDrop::MaxAffixTierOnADrop(Played);
	for (const bool bCow : {true, false})
	{
		const int32 RarityTier = bCow ? FDrop::RarityTierFor(Played, ECataclysmDungeonSubType::CowLevel) : 0;
		const int32 ExpectedTier = bCow ? 4 : Played;
		const TCHAR* What = bCow ? TEXT("Cow Level") : TEXT("ordinary dungeon (control)");

		TArray<int32> Counts;
		Counts.Init(0, FDrop::RarityCount);
		int32 Failed = 0;
		int32 Unreadable = 0;
		int32 WrongTier = 0;
		int32 AboveTheCap = 0;
		FRandomStream Stream(20261204);
		for (int32 Roll = 0; Roll < Rolls; ++Roll)
		{
			const FString Slot = FDrop::RollSlot(Bases, Stream);
			FCataclysmItem Item;
			if (!FDrop::RollItem(Bases, Affixes, Rarities, Sockets, AffixTiers, WeaponSkills, Positive, Negative, Slot,
								 Played, /*MagicFind=*/0.0f, Stream, Item, /*bChaoticTiers=*/false,
								 /*EnchantmentEffectTable=*/nullptr, ECataclysmRarity::Everyday,
								 ECataclysmRarity::Cataclysmic, RarityTier))
			{
				++Failed;
				continue;
			}
			WrongTier += Item.TierAtDrop == Played ? 0 : 1;
			for (const FCataclysmRolledAffix& Affix : Item.Affixes)
			{
				AboveTheCap += Affix.Tier > AffixCap ? 1 : 0;
			}
			ECataclysmRarity Rarity = ECataclysmRarity::Everyday;
			if (!UCataclysmItemModifiers::RarityOfItem(Item, Rarity))
			{
				++Unreadable;
				continue;
			}
			++Counts[static_cast<int32>(Rarity)];
		}

		TArray<float> Shares;
		FDrop::RarityDistribution(Rarities, ExpectedTier, /*MagicFind=*/0.0f, Shares);
		const int32 Counted = Rolls - Failed - Unreadable;
		AddInfo(FString::Printf(TEXT("COW LEVEL SHARES, %s, rarity tier %d, %d items: %d %d %d %d %d %d %d %d "
									 "(expected at tier %d: %.0f %.0f %.0f %.0f)"),
								What, RarityTier, Counted, Counts[0], Counts[1], Counts[2], Counts[3], Counts[4],
								Counts[5], Counts[6], Counts[7], ExpectedTier, Shares[0] * Counted,
								Shares[1] * Counted, Shares[2] * Counted, Shares[3] * Counted));
		TestEqual(*FString::Printf(TEXT("%s: every item rolled"), What), Failed, 0);
		TestEqual(*FString::Printf(TEXT("%s: every item's rarity can be read back"), What), Unreadable, 0);
		TestEqual(*FString::Printf(TEXT("%s: every item keeps TierAtDrop %d"), What, Played), WrongTier, 0);
		TestEqual(*FString::Printf(TEXT("%s: no affix above tier %d's cap of %d"), What, Played, AffixCap),
				  AboveTheCap, 0);
		for (int32 Index = 0; Index < FDrop::RarityCount; ++Index)
		{
			const double Expected = static_cast<double>(Shares[Index]) * Counted;
			if (Expected < 20.0)
			{
				continue;
			}
			const double Sigma = FMath::Sqrt(Expected * (1.0 - Shares[Index]));
			TestTrue(*FString::Printf(TEXT("%s: %s, %d against tier %d's %.0f, within five sigma (%.1f)"), What,
									  *FDrop::RowNameFor(static_cast<ECataclysmRarity>(Index)).ToString(),
									  Counts[Index], ExpectedTier, Expected, Sigma),
					 FMath::Abs(Counts[Index] - Expected) <= 5.0 * Sigma);
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmCowLevelLiveKillsTest,
	"Cataclysm.CowLevelDrops.ACowLevelKillDropsTwiceTheGearAtTheNextTiersRarity",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * CL4. The live path, at tier 3: twenty Boss kills through `SpawnDropsFor` and `SpawnGemsFor`, given what the kill
 * site asks a Cow Level for, and the same twenty kills from the same seed given nothing (the control, an ordinary
 * dungeon on tier 3). At a magic find no character reaches, so each floor shows its cap, and at 40 times the loot
 * quantity for gear and 50,000 times for gems: about 2,000 ordinary gear items and 8,300 gems a world, because tier
 * 4's Ascendant share is 0.28% at that magic find (`sim/cataclysm_sim/loot.py`), about 11 expected among the Cow
 * Level's 4,000 gear items and 23 among its gems.
 *
 * - The Cow Level's gear is EXACTLY TWICE the control's, and the control's is above 0.
 * - The materials are the same count: both counts are rolled before anything spawns, from the same draws.
 * - Gear and gems: nothing in the control is above tier 3's cap (Mythical); the Cow Level's include something above
 *   it, which only tier 4's chances allow.
 * - Every Cow Level gear item keeps `TierAtDrop` 3 and no affix above tier 3's cap.
 */
bool FCataclysmCowLevelLiveKillsTest::RunTest(const FString&)
{
	using namespace CataclysmCowLevelDropsTest;

	constexpr int32 Played = 3;
	const int32 AffixCap = FDrop::MaxAffixTierOnADrop(Played);
	const auto KillTwenty = [this, AffixCap](bool bCow, FCowLevelFloor& Out) -> bool
	{
		const CataclysmTestWorld::FScopedDifficultyTier Scoped(Played);
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!World)
		{
			return false;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(false); };

		const int32 RarityTier = bCow ? FDrop::RarityTierFor(Played, ECataclysmDungeonSubType::CowLevel) : 0;
		const int32 GearRolls = bCow ? FDrop::GearRollsFor(ECataclysmDungeonSubType::CowLevel) : 1;
		constexpr int32 BossStep = 4;
		for (int32 Kill = 0; Kill < 20; ++Kill)
		{
			// A STREAM OF THE KILL'S OWN, as the game seeds each kill (`ACataclysmEnemyCharacter`). With one stream for
			// all twenty, the Cow Level's extra items would move every later kill's counts to other draws.
			FRandomStream Stream(20261205 + Kill);
			UCataclysmDropSpawner::SpawnDropsFor(
				World, BossStep, /*MagicFind=*/100000.0f, UCataclysmDropRoll::BaselineLootQuantity * 40.0f,
				FVector(Kill * 400.0f, 0.0f, 40.0f), Stream, /*bMarked=*/false, /*bInfested=*/false,
				/*GearCountGiven=*/-1, /*MaterialCountGiven=*/-1, /*LowTierMaterialExtraChance=*/0.0f,
				ECataclysmRarity::Everyday, /*MaterialsMore=*/1.0f, /*bTheCataclysmBossesPiece=*/false,
				/*GearMore=*/1.0f, ECataclysmRarity::Cataclysmic, /*bAPlacedBossesGuaranteedItem=*/false, GearRolls,
				RarityTier);
			UCataclysmDropSpawner::SpawnGemsFor(World, BossStep, /*MagicFind=*/100000.0f,
												UCataclysmDropRoll::BaselineLootQuantity * 50000.0f,
												FVector(Kill * 400.0f, 800.0f, 40.0f), Stream, /*bMarked=*/false,
												RarityTier);
		}

		for (TActorIterator<ACataclysmDroppedItem> It(World); It; ++It)
		{
			const ACataclysmDroppedItem* Drop = *It;
			if (!Drop)
			{
				continue;
			}
			if (Drop->IsGem())
			{
				++Out.Gems;
				Out.RarestGem = FMath::Max(Out.RarestGem, static_cast<int32>(Drop->GemRarity));
				continue;
			}
			if (Drop->Item.Base.IsNone())
			{
				++Out.Materials;
				continue;
			}
			++Out.Gear;
			Out.GearAtTheWrongTier += Drop->Item.TierAtDrop == Played ? 0 : 1;
			for (const FCataclysmRolledAffix& Affix : Drop->Item.Affixes)
			{
				Out.AffixesAboveTheCap += Affix.Tier > AffixCap ? 1 : 0;
			}
			ECataclysmRarity Rarity = ECataclysmRarity::Everyday;
			if (UCataclysmItemModifiers::RarityOfItem(Drop->Item, Rarity))
			{
				Out.RarestGear = FMath::Max(Out.RarestGear, static_cast<int32>(Rarity));
			}
			else
			{
				++Out.Unreadable;
			}
		}
		return true;
	};

	FCowLevelFloor Cow;
	FCowLevelFloor Ordinary;
	if (!TestTrue(TEXT("both worlds were made"), KillTwenty(true, Cow) && KillTwenty(false, Ordinary)))
	{
		return false;
	}

	const int32 Cap = static_cast<int32>(FDrop::HighestDroppableRarity(Played));
	AddInfo(FString::Printf(TEXT("COW LEVEL LIVE, tier %d: gear %d against %d, materials %d against %d, gems %d "
								 "against %d; rarest gear %d against %d, rarest gem %d against %d (tier %d's cap %d)"),
							Played, Cow.Gear, Ordinary.Gear, Cow.Materials, Ordinary.Materials, Cow.Gems,
							Ordinary.Gems, Cow.RarestGear, Ordinary.RarestGear, Cow.RarestGem, Ordinary.RarestGem,
							Played, Cap));

	TestTrue(*FString::Printf(TEXT("set-up: the ordinary kills dropped gear (%d)"), Ordinary.Gear), Ordinary.Gear > 0);
	TestEqual(TEXT("**a Cow Level kill drops exactly twice the gear of the same ordinary kill**"), Cow.Gear,
			  2 * Ordinary.Gear);
	TestEqual(TEXT("and the same materials"), Cow.Materials, Ordinary.Materials);
	TestTrue(*FString::Printf(TEXT("set-up: the ordinary kills dropped gems (%d)"), Ordinary.Gems), Ordinary.Gems > 0);
	TestEqual(TEXT("every gear item's rarity can be read back"), Cow.Unreadable + Ordinary.Unreadable, 0);

	TestTrue(*FString::Printf(TEXT("control: no ordinary gear above tier %d's cap (rarest %d)"), Played,
							  Ordinary.RarestGear),
			 Ordinary.RarestGear >= 0 && Ordinary.RarestGear <= Cap);
	TestTrue(*FString::Printf(TEXT("control: no ordinary gem above tier %d's cap (rarest %d)"), Played,
							  Ordinary.RarestGem),
			 Ordinary.RarestGem >= 0 && Ordinary.RarestGem <= Cap);
	TestTrue(*FString::Printf(TEXT("**Cow Level gear above tier %d's cap, at tier 4's chances (rarest %d)**"), Played,
							  Cow.RarestGear),
			 Cow.RarestGear > Cap);
	TestTrue(*FString::Printf(TEXT("**Cow Level gems above tier %d's cap, at tier 4's chances (rarest %d)**"), Played,
							  Cow.RarestGem),
			 Cow.RarestGem > Cap);

	TestEqual(TEXT("every Cow Level gear item keeps TierAtDrop 3"), Cow.GearAtTheWrongTier, 0);
	TestEqual(TEXT("no Cow Level affix above tier 3's affix cap"), Cow.AffixesAboveTheCap, 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmCowLevelGameModeTest,
	"Cataclysm.CowLevelDrops.ACowLevelDungeonGameModeAnswersTheNextTierAndTwice",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * CL5. What the kill site asks, from a spawned dungeon game mode: `GearRarityTierFor` and `GearRollsFor`. At tier 3,
 * a Cow Level answers 4 and 2, and a Horde (the control) 3 and 1; at tier 8 a Cow Level answers 8 and still 2. With
 * no mode, the tier and 1. The console's tier and sub-type are cleared for the test, so the mode's own fields decide.
 */
bool FCataclysmCowLevelGameModeTest::RunTest(const FString&)
{
	using namespace CataclysmCowLevelDropsTest;

	const CataclysmTestWorld::FScopedDifficultyTier NoConsoleTier(0);
	const FCowLevelScopedConsoleString NoConsoleSubType(TEXT("Cataclysm.DungeonSubType"), TEXT(""));
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	ACataclysmDungeonGameMode* Mode = World->SpawnActor<ACataclysmDungeonGameMode>();
	if (!TestNotNull(TEXT("the dungeon game mode spawned"), Mode))
	{
		return false;
	}

	Mode->DifficultyTier = 3;
	Mode->DungeonSubType = ECataclysmDungeonSubType::CowLevel;
	TestEqual(TEXT("**a Cow Level at tier 3 rolls rarity at tier 4**"), ACataclysmGameMode::GearRarityTierFor(Mode), 4);
	TestEqual(TEXT("**and takes its rolled gear twice**"), ACataclysmGameMode::GearRollsFor(Mode), 2);

	Mode->DungeonSubType = ECataclysmDungeonSubType::Horde;
	TestEqual(TEXT("control: a Horde at tier 3 rolls rarity at tier 3"), ACataclysmGameMode::GearRarityTierFor(Mode), 3);
	TestEqual(TEXT("control: and takes its rolled gear once"), ACataclysmGameMode::GearRollsFor(Mode), 1);

	Mode->DifficultyTier = 8;
	Mode->DungeonSubType = ECataclysmDungeonSubType::CowLevel;
	TestEqual(TEXT("a Cow Level at tier 8 rolls rarity at tier 8, the last"), ACataclysmGameMode::GearRarityTierFor(Mode),
			  8);
	TestEqual(TEXT("and still takes its rolled gear twice"), ACataclysmGameMode::GearRollsFor(Mode), 2);

	TestEqual(TEXT("with no mode, tier 1"), ACataclysmGameMode::GearRarityTierFor(nullptr), 1);
	TestEqual(TEXT("with no mode, once"), ACataclysmGameMode::GearRollsFor(nullptr), 1);
	return true;
}

#endif // WITH_AUTOMATION_TESTS
