// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmCombatAttributeSet.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "AbilitySystemComponent.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "Character/CataclysmImpCharacter.h"
#include "Character/CataclysmPassiveTree.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "DayClock/CataclysmDayClock.h"
#include "Dungeon/CataclysmDungeonFloor.h"
#include "Dungeon/CataclysmDungeonGameMode.h"
#include "Dungeon/CataclysmDungeonModifierEffects.h"
#include "Dungeon/CataclysmDungeonModifierTable.h"
#include "Dungeon/CataclysmEnemyScore.h"
#include "Dungeon/CataclysmFloorBrief.h"
#include "Dungeon/CataclysmFloorGenerator.h"
#include "Dungeon/CataclysmFloorPlan.h"
#include "Dungeon/CataclysmFloorPopulation.h"
#include "Empire/CataclysmCityUpgrade.h"
#include "Empire/CataclysmEmpireMap.h"
#include "Empire/CataclysmEmpireRun.h"
#include "Engine/DataTable.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "Interface/CataclysmFloorMap.h"
#include "Items/CataclysmDroppedItem.h"
#include "Items/CataclysmItem.h"
#include "Misc/ScopeExit.h"
#include "Player/CataclysmEmpireTree.h"
#include "Player/CataclysmPlayerState.h"
#include "Save/CataclysmSaveApply.h"
#include "Save/CataclysmSaveGather.h"
#include "Save/CataclysmSaveRecords.h"
#include "Tests/CataclysmTestRun.h"
#include "Tests/CataclysmTestWorld.h"

/**
 * The owner's new passives and the three city upgrades that changed with them, 2027-01-01 (`docs/DECISIONS.md`): fourteen
 * nodes of the empire tree that gave or took floors, or put a stash in a dungeon, and now change what one meets there.
 *
 * `Cataclysm.NewPassives.` IS A NEW GROUP and selects these and nothing else. The words each figure is written in are
 * checked against the node's text by `tools/tests/test_the_new_passives.py`.
 */
namespace CataclysmNewPassivesTest
{
	using Tree = UCataclysmEmpireTree;
	using Vital = UCataclysmVitalAttributeSet;

	/** A run begun on this seed, its first day spent and its board emptied. */
	UCataclysmEmpireRun* NewPassivesRun(int32 Seed = 2741)
	{
		UCataclysmEmpireRun* Run = NewObject<UCataclysmEmpireRun>();
		const CataclysmTestRun::FBuiltAsWritten BuiltAsWritten1; // Issue #2928: the Cataclysms this run faces are named.
		Run->Begin(Seed);
		Run->AdvanceDay();
		Run->Dungeons.Empty();
		Run->Clock->Timers.Empty();
		return Run;
	}

	/** A dungeon of this many floors on this city of the run, with a timer of this many days. Answers its id. */
	int32 NewPassivesDungeon(UCataclysmEmpireRun& Run, const FCataclysmCity& City, int32 Floors, float ResolveDays = 40.0f)
	{
		FCataclysmDungeon Dungeon;
		Dungeon.DungeonId = Run.NextDungeonId;
		Dungeon.Type = ECataclysmDungeonType::Basic;
		Dungeon.CityId = City.CityId;
		Dungeon.CityTier = City.Tier;
		Dungeon.Floors = Floors;
		Dungeon.Bosses = 1;
		Dungeon.ResolveDays = ResolveDays;
		Dungeon.SpawnedDay = Run.Day();
		Run.NextDungeonId = Dungeon.DungeonId + 1;
		Run.Dungeons.Add(Dungeon);
		Run.Clock->AddDungeon(Dungeon.DungeonId, Dungeon.Floors);
		Run.Clock->SetResolveDays(Dungeon.DungeonId, Dungeon.ResolveDays);
		return Dungeon.DungeonId;
	}

	FCataclysmCityUpgrade NewPassivesUpgrade(ECataclysmCityUpgradeEffect Effect, float Value)
	{
		FCataclysmCityUpgrade Upgrade;
		Upgrade.RowName = FName(*FString::Printf(TEXT("Test_%d"), static_cast<int32>(Effect)));
		Upgrade.Effect = Effect;
		Upgrade.Value = Value;
		return Upgrade;
	}

	/** A world with a player in it, walking a dungeon of the empire with these bonuses. */
	struct FNewPassivesWalk
	{
		FNewPassivesWalk(FAutomationTestBase& Test, const FCataclysmEmpireTreePlayerBonuses& Bonuses, int32 Floors,
						 const TArray<FCataclysmCityUpgrade>& Upgrades = {})
		{
			World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
			if (!Test.TestNotNull(TEXT("set-up: a test world"), World))
			{
				return;
			}
			ACataclysmPlayerState* State = World->SpawnActor<ACataclysmPlayerState>();
			APlayerController* Controller = World->SpawnActor<APlayerController>(APlayerController::StaticClass());
			Player = World->SpawnActor<ACataclysmPlayerCharacter>(FVector::ZeroVector, FRotator::ZeroRotator);
			Mode = World->SpawnActor<ACataclysmDungeonGameMode>();
			if (!Test.TestTrue(TEXT("set-up: a player and the dungeon game mode"), State && Controller && Player && Mode))
			{
				return;
			}
			Controller->SetPlayerState(State);
			Controller->Possess(Player);
			Mode->StartPlay();
			Run = NewPassivesRun();
			Run->Map->Cities[0].Upgrades = Upgrades;
			Mode->SetEmpireRunForTests(Run);
			Mode->SetEmpireTreePlayerBonusesForTests(Bonuses);
			DungeonId = NewPassivesDungeon(*Run, Run->Map->Cities[0], Floors);
			bWalking = Test.TestTrue(TEXT("set-up: the dungeon was entered"), Mode->EnterEmpireDungeon(DungeonId));
		}

		~FNewPassivesWalk()
		{
			if (World)
			{
				World->DestroyWorld(/*bInformEngineOfWorld=*/false);
			}
		}

		/** An Imp at this rank with little health, on the floor's list. */
		ACataclysmEnemyCharacter* Imp(int32 Rung, const FVector& Away = FVector(400.0f, 0.0f, 0.0f)) const
		{
			FActorSpawnParameters Spawn;
			Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;
			ACataclysmEnemyCharacter* Made = World->SpawnActor<ACataclysmImpCharacter>(
				ACataclysmImpCharacter::StaticClass(), Player->GetActorLocation() + Away, FRotator::ZeroRotator, Spawn);
			if (Made)
			{
				Made->SetRarityStep(Rung);
				Mode->FloorEnemies.Add(Made);
			}
			return Made;
		}

		/** The player's blow, which kills whatever it strikes: no modifier's second life, no dodge and no shield. */
		bool Kills(ACataclysmEnemyCharacter* Victim) const
		{
			Victim->ModifierRows.Reset();
			if (UAbilitySystemComponent* System = Victim->GetAbilitySystemComponent())
			{
				System->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetEvasionAttribute(), 0.0f);
				System->SetNumericAttributeBase(Vital::GetEnergyShieldAttribute(), 0.0f);
				System->SetNumericAttributeBase(Vital::GetHealthAttribute(), 10.0f);
			}
			FCataclysmHitDelivery Certain;
			Certain.bCannotBeEvaded = true;
			UCataclysmSkillEffects::ApplyHit(Player, Victim, 1.0e7f, FGameplayTagContainer(), Certain);
			return UCataclysmSkillEffects::IsDead(Victim);
		}

		/** Every gear item lying in the world. */
		TArray<const ACataclysmDroppedItem*> Gear() const
		{
			TArray<const ACataclysmDroppedItem*> Found;
			for (TActorIterator<ACataclysmDroppedItem> It(World); It; ++It)
			{
				if (IsValid(*It) && !It->IsMaterial() && !It->Item.Base.IsNone())
				{
					Found.Add(*It);
				}
			}
			return Found;
		}

		/** The floor's clock put at this many seconds, as a load puts it. */
		void PutTheFloorsClockAt(float Seconds) const
		{
			FCataclysmSavedFloorRuleState State = Mode->FloorRuleStateNow();
			State.FloorSecondsOnThisFloor = Seconds;
			Mode->RestoreFloorRuleState(State);
		}

		UWorld* World = nullptr;
		ACataclysmPlayerCharacter* Player = nullptr;
		ACataclysmDungeonGameMode* Mode = nullptr;
		UCataclysmEmpireRun* Run = nullptr;
		int32 DungeonId = INDEX_NONE;
		bool bWalking = false;
	};

	FCataclysmDungeonIdentity NewPassivesIdentity(int32 Seed, int32 Floors, float Chance)
	{
		FCataclysmDungeonIdentity Dungeon;
		Dungeon.DungeonSeed = Seed;
		Dungeon.TotalFloors = Floors;
		Dungeon.FloorBossChance = Chance;
		return Dungeon;
	}
}

#define CATACLYSM_NEW_PASSIVES_TEST(TestClass, TestName) \
	IMPLEMENT_SIMPLE_AUTOMATION_TEST(TestClass, TestName, \
		EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter) \
	bool TestClass::RunTest(const FString& Parameters)

// ---------------------------------------------------------------------------
// What the nodes add up to
// ---------------------------------------------------------------------------

CATACLYSM_NEW_PASSIVES_TEST(FCataclysmNewPassivesRowsTest, "Cataclysm.NewPassives.TheFourteenNodesGiveWhatTheirTextsSay")
{
	using namespace CataclysmNewPassivesTest;

	const UDataTable* Nodes = Tree::LoadNodeTable();
	const UDataTable* Effects = Tree::LoadEffectTable();
	if (!TestNotNull(TEXT("set-up: the node table"), Nodes) || !TestNotNull(TEXT("set-up: the effect table"), Effects))
	{
		return false;
	}
	const auto Held = [Nodes, Effects](const TCHAR* Node, int32 Points, int32 Option = 0)
	{
		FCataclysmPassiveAllocation Bought;
		Bought.Add(FName(Node), Points);
		if (Option > 0)
		{
			Bought.SetChosenOption(FName(Node), Option);
		}
		return Bought;
	};
	const auto Here = [Nodes, Effects](const FCataclysmPassiveAllocation& Bought)
	{ return Tree::PlayerBonusesFor(Nodes, Effects, Bought); };
	const auto OnTheMap = [Nodes, Effects](const FCataclysmPassiveAllocation& Bought)
	{ return Tree::CityBonusesFor(Nodes, Effects, Bought); };

	TestEqual(TEXT("Crowded Halls, 10 points: 20% more enemies"), Here(Held(TEXT("basic_0000002g"), 10)).EnemiesMore, 0.20f,
			  0.0001f);
	TestEqual(TEXT("Architectural Insight, 10: 10% an upgrade"),
			  Here(Held(TEXT("basic_expl_t2g"), 10)).LootQuantityPerCityUpgrade, 0.10f, 0.0001f);
	TestEqual(TEXT("Opportunist, 5: 5 days"), OnTheMap(Held(TEXT("basic_expl_t1e"), 5)).DaysTheOthersWaitAtAClear, 5.0f,
			  0.0001f);
	const FCataclysmEmpireTreePlayerBonuses March = Here(Held(TEXT("keystone_0000002d"), 1));
	TestEqual(TEXT("Double Time: 10% a floor"), March.LootQuantityPerQuickFloor, 0.10f, 0.0001f);
	TestEqual(TEXT("to 100%"), March.QuickFloorCap, 1.0f, 0.0001f);
	TestEqual(TEXT("Marked Prey: 2 items"), Here(Held(TEXT("keystone_0000002c"), 1)).MarkedPreyItems, 2);
	TestEqual(TEXT("Lessons of War, 10: 30% a modifier"), Here(Held(TEXT("basic_0000002f"), 10)).ExperiencePerEnemyModifier,
			  0.30f, 0.0001f);
	const FCataclysmEmpireTreePlayerBonuses Quality = Here(Held(TEXT("keystone_0000002j"), 1));
	TestEqual(TEXT("Quality over Quantity: 25% fewer"), Quality.EnemiesTimes, 0.75f, 0.0001f);
	TestEqual(TEXT("60% more experience"), Quality.EnemyExperienceMore, 0.60f, 0.0001f);
	TestEqual(TEXT("60% more loot"), Quality.EnemyLootMore, 0.60f, 0.0001f);
	TestEqual(TEXT("Clean Sweep: at 80%"), Here(Held(TEXT("keystone_0000002n"), 1)).CleanSweepShare, 0.80f, 0.0001f);
	const FCataclysmPassiveAllocation Decree = Held(TEXT("capstone_0000000n"), 1, 2);
	TestEqual(TEXT("The Collector's Decree: one more modifier"), OnTheMap(Decree).ModifiersMore, 1);
	TestEqual(TEXT("and twice the last boss's items"), Here(Decree).LastBossItemsTimes, 2);
	const FCataclysmPassiveAllocation Greed = Held(TEXT("basic_0000002l"), 20);
	TestEqual(TEXT("Architect of Greed, 20: 40% of a tier"), OnTheMap(Greed).DungeonsStrongerByTierShare, 0.40f, 0.0001f);
	TestEqual(TEXT("and 60% more loot"), Here(Greed).EnemyLootMore, 0.60f, 0.0001f);
	TestTrue(TEXT("The High Roller"), Here(Held(TEXT("keystone_0000002p"), 1)).bBossDropsGambled);
	TestTrue(TEXT("Surveyor's Map"), Here(Held(TEXT("keystone_0000002t"), 1)).bStairsShown);
	TestEqual(TEXT("Lords of the Deep, 25: 50%"), Here(Held(TEXT("basic_expl_t4f"), 25)).FloorBossChance, 0.50f, 0.0001f);
	const FCataclysmEmpireTreePlayerBonuses Ranks = Here(Held(TEXT("basic_expl_t4c"), 10));
	TestEqual(TEXT("Endless Ranks, 10 points, 2 types: 10%"), Tree::RisesAgainChanceFor(Ranks, 2), 0.10f, 0.0001f);
	TestEqual(TEXT("and 8 types: held at 30%"), Tree::RisesAgainChanceFor(Ranks, 8), 0.30f, 0.0001f);

	// CONTROL: none of it with nothing bought.
	const FCataclysmEmpireTreePlayerBonuses None = Here(FCataclysmPassiveAllocation());
	TestEqual(TEXT("nothing bought: nothing"),
			  None.EnemiesMore + None.LootQuantityPerCityUpgrade + None.LootQuantityPerQuickFloor + None.EnemyLootMore
				  + None.EnemyExperienceMore + None.CleanSweepShare + None.FloorBossChance + None.RisesAgainPerActiveType,
			  0.0f);
	TestEqual(TEXT("and a last boss's items once"), None.LastBossItemsTimes, 1);
	TestEqual(TEXT("and as many enemies"), None.EnemiesTimes, 1.0f);
	return true;
}

// ---------------------------------------------------------------------------
// How many enemies, and how strong
// ---------------------------------------------------------------------------

CATACLYSM_NEW_PASSIVES_TEST(FCataclysmNewPassivesEnemiesTest, "Cataclysm.NewPassives.MoreEnemiesAddUpAndAQuarterComesOffBetweenHalfAndHalfAgain")
{
	using namespace CataclysmNewPassivesTest;

	FCataclysmEmpireTreePlayerBonuses Bonuses;
	Bonuses.EnemiesMore = 0.20f;
	Bonuses.EnemiesTimes = 0.75f;
	TestEqual(TEXT("**Crowded Halls, and Quality over Quantity after it: 1.20 x 0.75**"), Tree::EnemiesTimesFor(Bonuses, 0.0f),
			  0.90f, 0.0001f);
	TestEqual(TEXT("**and a city's 30%: 1.50 x 0.75**"), Tree::EnemiesTimesFor(Bonuses, 0.30f), 1.125f, 0.0001f);
	Bonuses.EnemiesTimes = 1.0f;
	Bonuses.EnemiesMore = 0.90f;
	TestEqual(TEXT("at most half again"), Tree::EnemiesTimesFor(Bonuses, 0.0f), 1.5f, 0.0001f);
	Bonuses.EnemiesMore = -0.90f;
	TestEqual(TEXT("at least half"), Tree::EnemiesTimesFor(Bonuses, 0.0f), 0.5f, 0.0001f);

	// THE FLOOR ITSELF, twelve of them, laid three times each from the same plan.
	int32 Plain = 0;
	int32 More = 0;
	int32 Fewer = 0;
	for (int32 Seed = 1; Seed <= 12; ++Seed)
	{
		FCataclysmFloorRequest Request;
		Request.DungeonSeed = Seed;
		const FCataclysmFloorPlan Plan = FCataclysmFloorGenerator::Generate(Request);
		FCataclysmFloorBrief Brief;
		Plain += FCataclysmFloorPopulator::Populate(Plan, 1.0f, Brief).Enemies.Num();
		Brief.EnemiesTimes = 1.5f;
		More += FCataclysmFloorPopulator::Populate(Plan, 1.0f, Brief).Enemies.Num();
		Brief.EnemiesTimes = 0.5f;
		Fewer += FCataclysmFloorPopulator::Populate(Plan, 1.0f, Brief).Enemies.Num();
	}
	AddInfo(FString::Printf(TEXT("ENEMIES: %d on twelve floors, %d at half again, %d at half"), Plain, More, Fewer));
	TestTrue(TEXT("set-up: the floors hold enemies"), Plain > 0);
	TestEqual(TEXT("**half again as many are placed**"), static_cast<float>(More) / FMath::Max(1, Plain), 1.5f, 0.1f);
	TestEqual(TEXT("**and half**"), static_cast<float>(Fewer) / FMath::Max(1, Plain), 0.5f, 0.1f);
	return true;
}

CATACLYSM_NEW_PASSIVES_TEST(FCataclysmNewPassivesCityTest, "Cataclysm.NewPassives.ACitysUpgradesReachTheDungeonsOnIt")
{
	using namespace CataclysmNewPassivesTest;

	const auto HealthAndNumber = [this](const TArray<FCataclysmCityUpgrade>& Upgrades, double& OutHealth, int32& OutNumber)
	{
		const FNewPassivesWalk Walk(*this, FCataclysmEmpireTreePlayerBonuses(), 5, Upgrades);
		OutHealth = 0.0;
		OutNumber = 0;
		if (!Walk.bWalking)
		{
			return;
		}
		OutNumber = Walk.Mode->FloorEnemies.Num();
		for (const ACataclysmEnemyCharacter* Enemy : Walk.Mode->FloorEnemies)
		{
			OutHealth += Enemy ? Enemy->GetStartingMaxHealth() : 0.0f;
		}
	};
	double Plain = 0.0;
	double Weaker = 0.0;
	double Crowded = 0.0;
	int32 PlainNumber = 0;
	int32 WeakerNumber = 0;
	int32 CrowdedNumber = 0;
	HealthAndNumber({}, Plain, PlainNumber);
	HealthAndNumber({NewPassivesUpgrade(ECataclysmCityUpgradeEffect::DungeonEnemyHealthLess, 0.10f)}, Weaker, WeakerNumber);
	HealthAndNumber({NewPassivesUpgrade(ECataclysmCityUpgradeEffect::DungeonEnemiesMore, 0.30f)}, Crowded, CrowdedNumber);
	AddInfo(FString::Printf(TEXT("CITY: %d enemies of %.0f health; with 10%% less health %d of %.0f; with 30%% more enemies %d"),
							PlainNumber, Plain, WeakerNumber, Weaker, CrowdedNumber));
	TestTrue(TEXT("set-up: the floor holds enemies"), PlainNumber > 0 && Plain > 0.0);
	TestEqual(TEXT("the same enemies"), WeakerNumber, PlainNumber);
	TestEqual(TEXT("**with a tenth less health**"), static_cast<float>(Weaker / FMath::Max(1.0, Plain)), 0.90f, 0.005f);
	TestEqual(TEXT("**and three tenths more of them**"),
			  static_cast<float>(CrowdedNumber) / static_cast<float>(FMath::Max(1, PlainNumber)), 1.30f, 0.1f);

	// "WAIT 3 DAYS LONGER", on the run's own figure, and not on another city.
	UCataclysmEmpireRun* Run = NewPassivesRun();
	Run->Map->Cities[0].Upgrades = {NewPassivesUpgrade(ECataclysmCityUpgradeEffect::DungeonsWaitLonger, 3.0f)};
	const int32 Here = NewPassivesDungeon(*Run, Run->Map->Cities[0], 20);
	const int32 Elsewhere = NewPassivesDungeon(*Run, Run->Map->Cities[1], 20);
	TestEqual(TEXT("**3 days longer on the city**"), Run->ResolveBonusDaysFor(Here), 3.0f, 0.0001f);
	TestEqual(TEXT("and none on another"), Run->ResolveBonusDaysFor(Elsewhere), 0.0f, 0.0001f);
	return true;
}

CATACLYSM_NEW_PASSIVES_TEST(FCataclysmNewPassivesStrongerTest, "Cataclysm.NewPassives.AShareOfATierIsAddedToEveryRanksScore")
{
	using namespace CataclysmNewPassivesTest;

	FCataclysmScoredFloor Floor;
	Floor.DifficultyTier = 3;
	Floor.TotalFloors = 30;
	Floor.FloorNumber = 10;
	FCataclysmScoredFloor Stronger = Floor;
	Stronger.StrongerByTierShare = 0.40f;
	const int32 Points = FMath::RoundToInt32(0.40 * UCataclysmEnemyScore::TierWidth(3));
	TestTrue(TEXT("set-up: the tier has a width"), Points > 0);
	for (int32 Rung = 0; Rung <= 4; ++Rung)
	{
		TestTrue(FString::Printf(TEXT("**rank %d: %d points more**"), Rung, Points),
				 FMath::Abs(UCataclysmEnemyScore::ScoreFor(Stronger, Rung) - UCataclysmEnemyScore::ScoreFor(Floor, Rung)
							- Points) <= 1);
	}
	TestTrue(TEXT("**and the dungeon's shown score with them**"),
			 UCataclysmEnemyScore::DungeonScoreFor(Stronger) > UCataclysmEnemyScore::DungeonScoreFor(Floor));

	// THE RUN'S FIGURE REACHES THE FLOOR BEING WALKED, and none does without a dungeon of the empire. ASKED OF THE GAME MODE
	// (`FloorFor`), which is what `FloorIn` asks of the world's own: nothing in an automation run makes this one the world's.
	FNewPassivesWalk Walk(*this, FCataclysmEmpireTreePlayerBonuses(), 5);
	if (!Walk.bWalking)
	{
		return false;
	}
	Walk.Run->TreeBonuses.DungeonsStrongerByTierShare = 0.40f;
	TestEqual(TEXT("the walked floor reads it"),
			  UCataclysmEnemyScore::FloorFor(Walk.Mode, Floor.DifficultyTier).StrongerByTierShare, 0.40f, 0.0001f);
	FCataclysmScoredFloor OnTheMap;
	if (TestTrue(TEXT("and so does the map's"), UCataclysmEnemyScore::FloorOfDungeon(Walk.Run, Walk.DungeonId, OnTheMap)))
	{
		TestEqual(TEXT("with the same figure"), OnTheMap.StrongerByTierShare, 0.40f, 0.0001f);
	}
	return true;
}

// ---------------------------------------------------------------------------
// Loot and experience
// ---------------------------------------------------------------------------

CATACLYSM_NEW_PASSIVES_TEST(FCataclysmNewPassivesLootTest, "Cataclysm.NewPassives.LootAndExperienceAddUpAsTheTextsSay")
{
	using namespace CataclysmNewPassivesTest;

	FCataclysmEmpireTreeDungeonState State;
	State.DefaultWalkDays = 20.0f;
	State.WalkDays = 20.0f;
	FCataclysmEmpireTreePlayerBonuses Bonuses;
	Bonuses.LootQuantityPerCityUpgrade = 0.10f;
	State.DungeonCityUpgrades = 3;
	TestEqual(TEXT("Architectural Insight, 3 upgrades: 30"), Tree::LootQuantityFor(Bonuses, State), 30.0f, 0.001f);

	Bonuses.LootQuantityPerQuickFloor = 0.10f;
	Bonuses.QuickFloorCap = 1.0f;
	State.QuickFloors = 4;
	TestEqual(TEXT("and Double Time, 4 floors: 40 more"), Tree::LootQuantityFor(Bonuses, State), 70.0f, 0.001f);
	State.QuickFloors = 25;
	TestEqual(TEXT("25 floors: held at 100"), Tree::DoubleTimeFor(Bonuses, State), 100.0f, 0.001f);

	Bonuses.EnemyLootMore = 1.20f;
	TestEqual(TEXT("Quality over Quantity and Architect of Greed: 2.2 times the loot"),
			  Tree::DropRulesFor(Bonuses, State).LootMore, 2.20f, 0.0001f);
	Bonuses.EnemyExperienceMore = 0.60f;
	Bonuses.ExperiencePerEnemyModifier = 0.30f;
	TestEqual(TEXT("an enemy of 2 modifiers: 2.2 times the experience"), Tree::EnemyExperienceTimes(Bonuses, 2), 2.20f,
			  0.0001f);

	// THE UPGRADES A CITY HOLDS ARE COUNTED BY THE RUN, a fallen city's not.
	UCataclysmEmpireRun* Run = NewPassivesRun();
	Run->Map->Cities[0].Upgrades = {NewPassivesUpgrade(ECataclysmCityUpgradeEffect::DungeonsWaitLonger, 3.0f),
									NewPassivesUpgrade(ECataclysmCityUpgradeEffect::DungeonEnemiesMore, 0.1f)};
	const FCataclysmDungeon Dungeon = *Run->FindDungeon(NewPassivesDungeon(*Run, Run->Map->Cities[0], 20));
	TestEqual(TEXT("two finished upgrades"), Tree::DungeonStateFor(*Run, Dungeon, {}, 1).DungeonCityUpgrades, 2);
	Run->Map->Cities[0].bFallen = true;
	TestEqual(TEXT("none on a fallen city"), Tree::DungeonStateFor(*Run, Dungeon, {}, 1).DungeonCityUpgrades, 0);
	return true;
}

CATACLYSM_NEW_PASSIVES_TEST(FCataclysmNewPassivesMarchTest, "Cataclysm.NewPassives.DoubleTimeCountsAFloorLeftWithinNinetySeconds")
{
	using namespace CataclysmNewPassivesTest;

	FCataclysmEmpireTreePlayerBonuses Bonuses;
	Bonuses.LootQuantityPerQuickFloor = 0.10f;
	Bonuses.QuickFloorCap = 1.0f;
	FNewPassivesWalk Walk(*this, Bonuses, 6);
	if (!Walk.bWalking)
	{
		return false;
	}
	const auto LootQuantity = [&Walk]()
	{
		return Walk.Player->GetAbilitySystemComponent()->GetNumericAttribute(
			UCataclysmCombatAttributeSet::GetLootQuantityAttribute());
	};
	const float Plain = LootQuantity();
	TestEqual(TEXT("none at the start"), Walk.Mode->QuickFloorsSoFar(), 0);
	if (!TestTrue(TEXT("set-up: down one floor"), Walk.Mode->GoDownOneFloor(Walk.Player)))
	{
		return false;
	}
	TestEqual(TEXT("**one floor left in time**"), Walk.Mode->QuickFloorsSoFar(), 1);
	const float OneFloor = LootQuantity() - Plain;
	TestEqual(TEXT("**and the player has 10% more Loot Quantity**"), OneFloor, 10.0f, 0.01f);
	Walk.PutTheFloorsClockAt(Tree::DoubleTimeSeconds + 1.0f);
	TestTrue(TEXT("set-up: down another"), Walk.Mode->GoDownOneFloor(Walk.Player));
	TestEqual(TEXT("**91 seconds on it: not counted**"), Walk.Mode->QuickFloorsSoFar(), 1);

	// A SAVE KEEPS THE COUNT, and another dungeon begins with none.
	const FCataclysmSavedWalk Saved = Walk.Mode->WalkStateNow();
	TestEqual(TEXT("the save holds it"), Saved.QuickFloors, 1);
	FCataclysmSavedWalk Three = Saved;
	Three.QuickFloors = 3;
	Walk.Mode->RestoreWalkState(Three);
	TestEqual(TEXT("and a load puts it back"), Walk.Mode->QuickFloorsSoFar(), 3);
	TestEqual(TEXT("**and the player has its Loot Quantity again**"), LootQuantity() - Plain, 3.0f * OneFloor, 0.01f);
	Walk.Mode->LeaveEmpireDungeon();
	const int32 Next = NewPassivesDungeon(*Walk.Run, Walk.Run->Map->Cities[1], 6);
	TestTrue(TEXT("set-up: another dungeon"), Walk.Mode->EnterEmpireDungeon(Next));
	TestEqual(TEXT("**which starts at none**"), Walk.Mode->QuickFloorsSoFar(), 0);
	return true;
}

// ---------------------------------------------------------------------------
// The map
// ---------------------------------------------------------------------------

CATACLYSM_NEW_PASSIVES_TEST(FCataclysmNewPassivesStairsTest, "Cataclysm.NewPassives.SurveyorsMapShowsTheStairsFromTheFirstSecond")
{
	using namespace CataclysmNewPassivesTest;

	TestFalse(TEXT("unseen in the first second"), UCataclysmFloorMap::ShowsTheStairs(true, false, 0.0f));
	TestTrue(TEXT("with the node, shown"), UCataclysmFloorMap::ShowsTheStairs(true, false, 0.0f, true));
	TestFalse(TEXT("but not before they stand"), UCataclysmFloorMap::ShowsTheStairs(false, false, 0.0f, true));

	for (const bool bHeld : {false, true})
	{
		FCataclysmEmpireTreePlayerBonuses Bonuses;
		Bonuses.bStairsShown = bHeld;
		const FNewPassivesWalk Walk(*this, Bonuses, 5);
		if (!Walk.bWalking)
		{
			return false;
		}
		TestEqual(bHeld ? TEXT("**shown on the walked floor**") : TEXT("CONTROL: not without the node"),
				  UCataclysmFloorMap::StairsToMark(*Walk.Mode).bShown, bHeld);
	}
	return true;
}

CATACLYSM_NEW_PASSIVES_TEST(FCataclysmNewPassivesPreyTest, "Cataclysm.NewPassives.EveryFloorHasOneMarkedLegendaryThatDropsTwoMoreItems")
{
	using namespace CataclysmNewPassivesTest;

	FCataclysmEmpireTreePlayerBonuses Bonuses;
	Bonuses.MarkedPreyItems = 2;
	FNewPassivesWalk Walk(*this, Bonuses, 5);
	if (!Walk.bWalking)
	{
		return false;
	}
	int32 Marked = 0;
	for (const ACataclysmEnemyCharacter* Enemy : Walk.Mode->FloorEnemies)
	{
		Marked += Enemy && Enemy->bIsMarkedPrey ? 1 : 0;
	}
	TestEqual(TEXT("**one is marked**"), Marked, 1);
	ACataclysmEnemyCharacter* Prey = Walk.Mode->MarkedPreyNow();
	FVector2D Where;
	if (!TestNotNull(TEXT("and stands"), Prey)
		|| !TestTrue(TEXT("**and the map marks it**"), UCataclysmFloorMap::MarkedPreyToMark(*Walk.Mode, Where)))
	{
		return false;
	}
	TestEqual(TEXT("**of the rank Legendary**"), Prey->RarityStep, ACataclysmDungeonGameMode::MarkedPreyRung);
	TestTrue(TEXT("with that rank's modifiers"), Prey->ModifierRows.Num() > 0);

	// THE SAME ONE WHEN THE FLOOR IS LAID AGAIN.
	const FVector First = Prey->GetActorLocation();
	Walk.Mode->LeaveEmpireDungeon();
	TestTrue(TEXT("set-up: entered again"), Walk.Mode->EnterEmpireDungeon(Walk.DungeonId));
	Prey = Walk.Mode->MarkedPreyNow();
	if (!TestNotNull(TEXT("marked again"), Prey))
	{
		return false;
	}
	TestTrue(TEXT("**the same one**"), FVector::Dist2D(First, Prey->GetActorLocation()) < 1.0);

	// ITS TWO ITEMS, asked for alone, and none for another enemy.
	const int32 Before = Walk.Gear().Num();
	TestEqual(TEXT("**two items**"),
			  ACataclysmDungeonGameMode::DropTheMarkedPreysItemsIn(Walk.World, *Prey, 0.0f, 0.0f), 2);
	TestEqual(TEXT("lie on the floor"), Walk.Gear().Num() - Before, 2);
	ACataclysmEnemyCharacter* Other = Walk.Imp(2);
	TestEqual(TEXT("CONTROL: another Legendary drops none of them"),
			  Other ? ACataclysmDungeonGameMode::DropTheMarkedPreysItemsIn(Walk.World, *Other, 0.0f, 0.0f) : -1, 0);
	TestTrue(TEXT("set-up: it was killed"), Walk.Kills(Prey));
	TestFalse(TEXT("**and the map marks nothing once it is dead**"), UCataclysmFloorMap::MarkedPreyToMark(*Walk.Mode, Where));
	TestTrue(TEXT("**a real kill drops them as well**"), Walk.Gear().Num() - Before >= 4);
	return true;
}

CATACLYSM_NEW_PASSIVES_TEST(FCataclysmNewPassivesPreyLoadTest, "Cataclysm.NewPassives.AMarkedLegendaryIsStillMarkedAfterALoad")
{
	using namespace CataclysmNewPassivesTest;

	FCataclysmEmpireTreePlayerBonuses Bonuses;
	Bonuses.MarkedPreyItems = 2;
	FNewPassivesWalk Walk(*this, Bonuses, 5);
	ACataclysmEnemyCharacter* Prey = Walk.bWalking ? Walk.Mode->MarkedPreyNow() : nullptr;
	if (!TestNotNull(TEXT("set-up: the floor's marked one"), Prey))
	{
		return false;
	}

	// WHAT A SAVE WRITES OF IT, AND WHAT A LOAD DOES: the rebuilt floor's own enemies go, each saved one is put back, and
	// its role is given back to it.
	FCataclysmSavedCreature Record = FCataclysmSaveGather::CreatureFrom(*Prey);
	Walk.Mode->CreatureRolesInto(*Prey, Record);
	Walk.Mode->ClearFloorEnemies();
	TestNull(TEXT("set-up: none is marked with the floor emptied"), Walk.Mode->MarkedPreyNow());
	ACataclysmEnemyCharacter* Back = FCataclysmSaveApply::CreatureInto(*Walk.World, Record);
	if (!TestNotNull(TEXT("set-up: it was put back"), Back))
	{
		return false;
	}
	Walk.Mode->FloorEnemies.Add(Back);
	Walk.Mode->RestoreCreatureRoles(*Back, Record);
	TestTrue(TEXT("**it is the marked one**"), Walk.Mode->MarkedPreyNow() == Back);
	TestEqual(TEXT("**and a Legendary**"), Back->RarityStep, ACataclysmDungeonGameMode::MarkedPreyRung);
	const int32 Before = Walk.Gear().Num();
	TestEqual(TEXT("**which drops its two items**"),
			  ACataclysmDungeonGameMode::DropTheMarkedPreysItemsIn(Walk.World, *Back, 0.0f, 0.0f), 2);
	TestEqual(TEXT("on the floor"), Walk.Gear().Num() - Before, 2);
	return true;
}

CATACLYSM_NEW_PASSIVES_TEST(FCataclysmNewPassivesSweepTest, "Cataclysm.NewPassives.CleanSweepShowsTheRestAtFourFifthsAndPaysOnceWhenNoneIsLeft")
{
	using namespace CataclysmNewPassivesTest;

	FCataclysmEmpireTreePlayerBonuses Bonuses;
	Bonuses.CleanSweepShare = 0.80f;
	FNewPassivesWalk Walk(*this, Bonuses, 5);
	if (!Walk.bWalking)
	{
		return false;
	}
	const TArray<const ACataclysmEnemyCharacter*> Floor = Walk.Mode->FloorEnemiesStanding();
	const int32 Started = Floor.Num();
	const int32 MayStand = FMath::FloorToInt32(0.2 * Started + 0.0001);
	if (!TestTrue(TEXT("set-up: enough enemies to sweep"), Started >= 5))
	{
		return false;
	}
	// A WHOLE BEAT EACH TIME: the game mode counts the floor every `SecondsBetweenWaveChecks` and not every frame.
	int32 Standing = Started;
	for (const ACataclysmEnemyCharacter* Enemy : Floor)
	{
		if (Standing == MayStand)
		{
			break;
		}
		if (Standing == MayStand + 1)
		{
			Walk.Mode->Tick(ACataclysmDungeonGameMode::SecondsBetweenWaveChecks);
			TestFalse(TEXT("**one short of four fifths: the map shows none**"), Walk.Mode->CleanSweepShowsTheRest());
			TestEqual(TEXT("and marks none"), UCataclysmFloorMap::TheRestToMark(*Walk.Mode).Num(), 0);
		}
		if (!TestTrue(TEXT("set-up: it was killed"), Walk.Kills(const_cast<ACataclysmEnemyCharacter*>(Enemy))))
		{
			return false;
		}
		--Standing;
	}
	Walk.Mode->Tick(ACataclysmDungeonGameMode::SecondsBetweenWaveChecks);
	TestTrue(TEXT("**four fifths dead: the map shows the rest**"), Walk.Mode->CleanSweepShowsTheRest());
	TestEqual(TEXT("**each of them**"), UCataclysmFloorMap::TheRestToMark(*Walk.Mode).Num(), Standing);
	TestFalse(TEXT("and nothing is paid yet"), Walk.Mode->FloorRuleStateNow().bCleanSweepPaid);

	for (const ACataclysmEnemyCharacter* Enemy : Walk.Mode->FloorEnemiesStanding())
	{
		Walk.Kills(const_cast<ACataclysmEnemyCharacter*>(Enemy));
	}
	const int32 Before = Walk.Gear().Num();
	Walk.Mode->Tick(ACataclysmDungeonGameMode::SecondsBetweenWaveChecks);
	const TArray<const ACataclysmDroppedItem*> After = Walk.Gear();
	TestTrue(TEXT("**all dead: it is paid**"), Walk.Mode->FloorRuleStateNow().bCleanSweepPaid);
	if (TestEqual(TEXT("**one item**"), After.Num() - Before, 1))
	{
		// NO ENEMY'S DROP IS IN THE DIFFERENCE, so the last one found is not asked for: every new item is looked at.
		int32 SuperbOrBetter = 0;
		for (const ACataclysmDroppedItem* Dropped : After)
		{
			ECataclysmRarity Rarity = ECataclysmRarity::Everyday;
			UCataclysmItemValues::RarityOf(Dropped->Item.Enchantments.Num(), Dropped->Item.Affixes.Num(), Rarity);
			SuperbOrBetter += Rarity >= ECataclysmRarity::Superb ? 1 : 0;
		}
		TestTrue(TEXT("and one of Superb quality or better lies there"), SuperbOrBetter >= 1);
	}
	Walk.Mode->Tick(ACataclysmDungeonGameMode::SecondsBetweenWaveChecks);
	TestEqual(TEXT("**once a floor**"), Walk.Gear().Num(), After.Num());
	return true;
}

// ---------------------------------------------------------------------------
// Bosses
// ---------------------------------------------------------------------------

CATACLYSM_NEW_PASSIVES_TEST(FCataclysmNewPassivesLordsTest, "Cataclysm.NewPassives.LordsOfTheDeepEndsAFloorWithABossByItsChance")
{
	using namespace CataclysmNewPassivesTest;
	using Rules = FCataclysmDungeonFloorRules;

	int32 AtHalf = 0;
	bool bSameAgain = true;
	for (int32 Seed = 1; Seed <= 200; ++Seed)
	{
		const FCataclysmDungeonIdentity Half = NewPassivesIdentity(Seed, 11, 0.50f);
		for (int32 Floor = 1; Floor <= 10; ++Floor)
		{
			const bool bBoss = Rules::BossAtTheExit(Half, Floor);
			AtHalf += bBoss ? 1 : 0;
			bSameAgain = bSameAgain && bBoss == Rules::BossAtTheExit(Half, Floor);
		}
	}
	AddInfo(FString::Printf(TEXT("LORDS OF THE DEEP: %d of 2000 floors at a half"), AtHalf));
	TestTrue(TEXT("**about half of 2000 floors**"), FMath::Abs(AtHalf - 1000) < 100);
	TestTrue(TEXT("and the same floors when asked again"), bSameAgain);

	const auto Floors = [](FCataclysmDungeonIdentity Dungeon)
	{
		int32 Found = 0;
		for (int32 Floor = 1; Floor <= 10; ++Floor)
		{
			Found += Rules::BossAtTheExit(Dungeon, Floor) ? 1 : 0;
		}
		return Found;
	};
	FCataclysmDungeonIdentity Certain = NewPassivesIdentity(7, 11, 1.0f);
	TestEqual(TEXT("a certain chance: every floor"), Floors(Certain), 10);
	TestEqual(TEXT("CONTROL: no chance, none but those it had"), Floors(NewPassivesIdentity(7, 11, 0.0f)), 0);
	FCataclysmDungeonIdentity Quest = Certain;
	Quest.bQuest = true;
	TestEqual(TEXT("**never in a Quest dungeon**"), Floors(Quest), 0);
	FCataclysmDungeonIdentity Horde = Certain;
	Horde.SubType = ECataclysmDungeonSubType::Horde;
	TestEqual(TEXT("**nor in a Horde**"), Floors(Horde), 0);
	return true;
}

CATACLYSM_NEW_PASSIVES_TEST(FCataclysmNewPassivesLordsWalkTest, "Cataclysm.NewPassives.LordsOfTheDeepsBossStandsAtTheStairsOfAWalkedFloor")
{
	using namespace CataclysmNewPassivesTest;

	{
		const FNewPassivesWalk Plain(*this, FCataclysmEmpireTreePlayerBonuses(), 5);
		TestTrue(TEXT("CONTROL: without the node the first floor has no boss"),
				 Plain.bWalking && Plain.Mode->FloorBossNow() == nullptr);
	}
	FCataclysmEmpireTreePlayerBonuses Bonuses;
	Bonuses.FloorBossChance = 1.0f;
	FNewPassivesWalk Walk(*this, Bonuses, 5);
	if (!Walk.bWalking)
	{
		return false;
	}
	ACataclysmEnemyCharacter* Boss = Walk.Mode->FloorBossNow();
	if (!TestNotNull(TEXT("**the first of five floors ends with a boss**"), Boss))
	{
		return false;
	}
	TestTrue(TEXT("of a boss's rank"), Boss->IsBoss());
	TestTrue(TEXT("**which seals the stairs**"), Walk.Mode->FloorBossSealsTheStairs());
	TestTrue(TEXT("set-up: it was killed"), Walk.Kills(Boss));
	TestFalse(TEXT("**until it is dead**"), Walk.Mode->FloorBossSealsTheStairs());
	TestTrue(TEXT("set-up: down one floor"), Walk.Mode->GoDownOneFloor(Walk.Player));
	TestNotNull(TEXT("**and so does the second**"), Walk.Mode->FloorBossNow());
	return true;
}

CATACLYSM_NEW_PASSIVES_TEST(FCataclysmNewPassivesRollerTest, "Cataclysm.NewPassives.TheHighRollerPaysOneBossInThreeNothingAndTheOthersTwice")
{
	using namespace CataclysmNewPassivesTest;

	FCataclysmEmpireTreePlayerBonuses Bonuses;
	Bonuses.bBossDropsGambled = true;
	FNewPassivesWalk Walk(*this, Bonuses, 5);
	if (!Walk.bWalking)
	{
		return false;
	}
	int32 Nothing = 0;
	int32 Twice = 0;
	constexpr int32 Bosses = 300;
	for (int32 Index = 0; Index < Bosses; ++Index)
	{
		ACataclysmEnemyCharacter* Boss = Walk.Imp(UCataclysmDropSpawner::FirstBossRarityStep);
		if (!Boss)
		{
			return TestTrue(TEXT("set-up: a boss"), false);
		}
		const int32 Times = Walk.Mode->BossPayOf(*Boss).Times;
		Nothing += Times == 0 ? 1 : 0;
		Twice += Times == 2 ? 1 : 0;
		if (Walk.Mode->BossPayOf(*Boss).Times != Times)
		{
			AddError(TEXT("a boss asked twice answered differently"));
		}
		Walk.Mode->FloorEnemies.Remove(Boss);
		Boss->Destroy();
	}
	AddInfo(FString::Printf(TEXT("HIGH ROLLER: %d of %d nothing, %d twice"), Nothing, Bosses, Twice));
	TestEqual(TEXT("every boss is one or the other"), Nothing + Twice, Bosses);
	TestTrue(TEXT("**about one in three drops nothing**"), FMath::Abs(Nothing - 100) < 35);
	ACataclysmEnemyCharacter* Legendary = Walk.Imp(2);
	TestEqual(TEXT("CONTROL: a Legendary pays what it pays"), Legendary ? Walk.Mode->BossPayOf(*Legendary).Times : -1, 1);

	// WHAT IT MEANS FOR WHAT LIES ON THE FLOOR: a boss that pays nothing leaves no gear, one that pays twice leaves some.
	for (const int32 Times : {0, 2})
	{
		ACataclysmEnemyCharacter* Boss = Walk.Imp(UCataclysmDropSpawner::FirstBossRarityStep);
		if (!Boss)
		{
			continue;
		}
		Boss->BossPayDrawn = FIntPoint(Times, 1);
		const int32 Before = Walk.Gear().Num();
		TestTrue(TEXT("set-up: the boss was killed"), Walk.Kills(Boss));
		const int32 Dropped = Walk.Gear().Num() - Before;
		TestTrue(Times == 0 ? TEXT("**nothing**") : TEXT("**and something**"), Times == 0 ? Dropped == 0 : Dropped > 0);
	}
	return true;
}

// ---------------------------------------------------------------------------
// Rising again
// ---------------------------------------------------------------------------

CATACLYSM_NEW_PASSIVES_TEST(FCataclysmNewPassivesRanksTest, "Cataclysm.NewPassives.AKilledEnemyRisesOnceOneRankHigherAtFullHealth")
{
	using namespace CataclysmNewPassivesTest;

	FCataclysmEmpireTreePlayerBonuses Bonuses;
	Bonuses.RisesAgainPerActiveType = 1.0f;
	Bonuses.RisesAgainCap = 1.0f;
	FNewPassivesWalk Walk(*this, Bonuses, 5);
	if (!Walk.bWalking || !TestTrue(TEXT("set-up: a Cataclysm is active"), Walk.Run->ActiveCataclysms.Num() > 0))
	{
		return false;
	}
	Walk.Mode->ClearFloorEnemies();

	const auto Rises = [this, &Walk](int32 From) -> ACataclysmEnemyCharacter*
	{
		ACataclysmEnemyCharacter* Fallen = Walk.Imp(From);
		if (!TestNotNull(TEXT("set-up: an enemy"), Fallen))
		{
			return nullptr;
		}
		const FVector At = Fallen->GetActorLocation();
		constexpr int32 FallenSection = 1;
		Fallen->FloorSection = FallenSection;
		if (!TestTrue(TEXT("set-up: it was killed"), Walk.Kills(Fallen)))
		{
			return nullptr;
		}
		TestEqual(TEXT("it lies and waits"), Walk.Mode->WaitingToRise(), 1);
		TestEqual(TEXT("**and the floor is not cleared meanwhile**"), Walk.Mode->LivingFloorEnemies(), 1);
		TestEqual(TEXT("**nor do Lightforged Walls open**"), Walk.Mode->LightforgedWallsStanding(), 1);
		TestEqual(TEXT("**nor its section's**"), Walk.Mode->StandingInSection(FallenSection), 1);
		TestEqual(TEXT("one stands up"), Walk.Mode->StandTheWaitingUpForTests(), 1);
		for (ACataclysmEnemyCharacter* Enemy : Walk.Mode->FloorEnemies)
		{
			if (IsValid(Enemy) && Enemy->bRoseOneRankHigher && !UCataclysmSkillEffects::IsDead(Enemy))
			{
				TestTrue(TEXT("**where it fell**"), FVector::Dist2D(At, Enemy->GetActorLocation()) < 1.0);
				return Enemy;
			}
		}
		AddError(TEXT("nothing stands"));
		return nullptr;
	};

	ACataclysmEnemyCharacter* Risen = Rises(0);
	if (!Risen)
	{
		return false;
	}
	TestEqual(TEXT("**a Common rises an Elite**"), Risen->RarityStep, 1);
	TestTrue(TEXT("and pays for its death"), Risen->PaysForItsDeath());
	const UAbilitySystemComponent* System = Risen->GetAbilitySystemComponent();
	TestEqual(TEXT("**at full health**"), System->GetNumericAttribute(Vital::GetHealthAttribute()),
			  System->GetNumericAttribute(Vital::GetMaxHealthAttribute()), 0.5f);
	TestTrue(TEXT("set-up: it was killed again"), Walk.Kills(Risen));
	TestEqual(TEXT("**once only**"), Walk.Mode->WaitingToRise(), 0);

	ACataclysmEnemyCharacter* Herald = Rises(3);
	TestEqual(TEXT("**a Herald rises a Herald**"), Herald ? Herald->RarityStep : -1, 3);
	if (Herald)
	{
		Walk.Kills(Herald);
	}

	ACataclysmEnemyCharacter* Boss = Walk.Imp(UCataclysmDropSpawner::FirstBossRarityStep);
	TestTrue(TEXT("set-up: a boss was killed"), Boss && Walk.Kills(Boss));
	TestEqual(TEXT("**never a boss**"), Walk.Mode->WaitingToRise(), 0);
	ACataclysmEnemyCharacter* Summoned = Walk.Imp(0);
	if (Summoned)
	{
		Summoned->bRaisedByARule = true;
		Walk.Kills(Summoned);
	}
	TestEqual(TEXT("**nor one a rule raised**"), Walk.Mode->WaitingToRise(), 0);

	// NO ILLUSION RISES, ON A FLOOR WHERE ONE ENEMY IN FOUR IS PLACED AS ONE.
	Walk.Mode->ClearFloorEnemies();
	Walk.Mode->FloorBrief.Modifiers.Add(FName(UCataclysmDungeonModifierEffects::IllusoryEnemiesKey));
	int32 Illusions = 0;
	for (int32 Index = 0; Index < 24; ++Index)
	{
		if (ACataclysmEnemyCharacter* Real = Rises(0))
		{
			Illusions += Real->IsAnIllusion() ? 1 : 0;
			Walk.Kills(Real);
		}
	}
	TestEqual(TEXT("**none of 24 rose as an illusion**"), Illusions, 0);

	// CONTROL: without the node nothing rises.
	Walk.Mode->SetEmpireTreePlayerBonusesForTests(FCataclysmEmpireTreePlayerBonuses());
	ACataclysmEnemyCharacter* Plain = Walk.Imp(0);
	TestTrue(TEXT("set-up: a plain one was killed"), Plain && Walk.Kills(Plain));
	TestEqual(TEXT("CONTROL: none without the node"), Walk.Mode->WaitingToRise(), 0);
	return true;
}

CATACLYSM_NEW_PASSIVES_TEST(FCataclysmNewPassivesRanksWaveTest, "Cataclysm.NewPassives.AHordesWaveIsNotClearedWhileOneOfItIsToRise")
{
	using namespace CataclysmNewPassivesTest;

	FCataclysmEmpireTreePlayerBonuses Bonuses;
	Bonuses.RisesAgainPerActiveType = 1.0f;
	Bonuses.RisesAgainCap = 1.0f;
	FNewPassivesWalk Walk(*this, Bonuses, 5);
	if (!Walk.bWalking)
	{
		return false;
	}
	// A HORDE'S LAST WAVE, emptied, and one enemy put in it. The sub-type is set after entering, which writes it.
	Walk.Mode->DungeonSubType = ECataclysmDungeonSubType::Horde;
	if (!TestTrue(TEXT("set-up: the last wave"), Walk.Mode->GoToFloor(5))
		|| !TestTrue(TEXT("set-up: it walks in"), Walk.Mode->FloorBrief.bWaveWalksIn && Walk.Mode->IsOnTheLastFloor()))
	{
		return false;
	}
	Walk.Mode->ClearFloorEnemies();
	ACataclysmEnemyCharacter* Last = Walk.Imp(0);
	if (!TestNotNull(TEXT("set-up: its last enemy"), Last))
	{
		return false;
	}
	Walk.Mode->CurrentWave.Add(Last);
	Walk.Mode->WaveSpawned = 1;
	TestTrue(TEXT("set-up: it was killed"), Walk.Kills(Last));
	TestEqual(TEXT("**it waits to rise and counts as standing**"), Walk.Mode->WaveStillAlive(), 1);
	TestFalse(TEXT("**so the wave is not cleared**"), Walk.Mode->ShouldTheNextWaveArrive());
	TestEqual(TEXT("set-up: it stands"), Walk.Mode->StandTheWaitingUpForTests(), 1);
	ACataclysmEnemyCharacter* Risen = Walk.Mode->CurrentWave.Num() > 0 ? Walk.Mode->CurrentWave.Last().Get() : nullptr;
	if (!TestTrue(TEXT("**and is one of the wave**"), Risen && Risen->bRoseOneRankHigher))
	{
		return false;
	}
	TestEqual(TEXT("the one that stands"), Walk.Mode->WaveStillAlive(), 1);
	TestFalse(TEXT("**which is still not cleared**"), Walk.Mode->ShouldTheNextWaveArrive());
	TestTrue(TEXT("set-up: it was killed again"), Walk.Kills(Risen));
	TestEqual(TEXT("**and then none is left**"), Walk.Mode->WaveStillAlive(), 0);
	TestTrue(TEXT("**and the wave is cleared**"), Walk.Mode->ShouldTheNextWaveArrive());

	// CONTROL: one that fell outside the wave, left from the wave before it, holds nothing.
	ACataclysmEnemyCharacter* Older = Walk.Imp(0);
	TestTrue(TEXT("set-up: an older one was killed"), Older && Walk.Kills(Older));
	TestEqual(TEXT("set-up: and waits"), Walk.Mode->WaitingToRise(), 1);
	TestEqual(TEXT("CONTROL: it is not counted in this wave"), Walk.Mode->WaveStillAlive(), 0);

	// EACH WAVE DRAWS ITS OWN LUCK, though all of them stand on one arena: who of 24 rises, at a chance of a half.
	Bonuses.RisesAgainPerActiveType = 0.5f / static_cast<float>(FMath::Max(1, Walk.Run->ActiveCataclysms.Num()));
	Walk.Mode->SetEmpireTreePlayerBonusesForTests(Bonuses);
	const auto WhoRises = [&Walk](int32 Wave)
	{
		Walk.Mode->ClearFloorEnemies();
		FCataclysmSavedFloorRuleState State = Walk.Mode->FloorRuleStateNow();
		State.EndlessRanksAsked = 0;
		Walk.Mode->RestoreFloorRuleState(State);
		const TGuardValue<int32> ThatWave(Walk.Mode->FloorNumber, Wave);
		FString Who;
		for (int32 Index = 0; Index < 24; ++Index)
		{
			const int32 Before = Walk.Mode->WaitingToRise();
			if (ACataclysmEnemyCharacter* One = Walk.Imp(0))
			{
				Walk.Kills(One);
			}
			Who += Walk.Mode->WaitingToRise() > Before ? TEXT("1") : TEXT("0");
		}
		return Who;
	};
	const FString Second = WhoRises(2);
	const FString SecondAgain = WhoRises(2);
	const FString Third = WhoRises(3);
	AddInfo(FString::Printf(TEXT("LUCK: wave 2 %s, wave 3 %s"), *Second, *Third));
	TestEqual(TEXT("CONTROL: the same wave draws the same"), Second, SecondAgain);
	TestTrue(TEXT("**and another wave another**"), Second != Third);
	return true;
}

CATACLYSM_NEW_PASSIVES_TEST(FCataclysmNewPassivesRanksResurgenceTest, "Cataclysm.NewPassives.DivineResurgenceBringsARisenEnemyBackOnce")
{
	using namespace CataclysmNewPassivesTest;

	FCataclysmEmpireTreePlayerBonuses Bonuses;
	Bonuses.RisesAgainPerActiveType = 1.0f;
	Bonuses.RisesAgainCap = 1.0f;
	FNewPassivesWalk Walk(*this, Bonuses, 5);
	if (!Walk.bWalking)
	{
		return false;
	}
	Walk.Mode->ClearFloorEnemies();
	Walk.Mode->FloorBrief.Modifiers = {FName(UCataclysmDungeonModifierEffects::DivineResurgenceKey)};

	// FOUR ON THE FLOOR, so the revival comes at the second that has fallen for good.
	TArray<ACataclysmEnemyCharacter*> Four;
	for (int32 Index = 0; Index < 4; ++Index)
	{
		Four.Add(Walk.Imp(0, FVector(400.0f + 200.0f * Index, 0.0f, 0.0f)));
	}
	if (!TestTrue(TEXT("set-up: four enemies"), !Four.Contains(nullptr))
		|| !TestEqual(TEXT("set-up: all counted"), Walk.Mode->DivineResurgencePlacedCount(), 4))
	{
		return false;
	}
	for (int32 Index = 0; Index < 2; ++Index)
	{
		TestTrue(TEXT("set-up: one was killed"), Walk.Kills(Four[Index]));
		TestEqual(TEXT("**one that is to rise has not fallen**"), Walk.Mode->DivineResurgenceFallenCount(), Index);
		TestEqual(TEXT("**and is still one of the four**"), Walk.Mode->DivineResurgencePlacedCount(), 4);
		TestEqual(TEXT("set-up: it stands"), Walk.Mode->StandTheWaitingUpForTests(), 1);
		TestEqual(TEXT("four still"), Walk.Mode->DivineResurgencePlacedCount(), 4);
		ACataclysmEnemyCharacter* Risen = Walk.Mode->FloorEnemies.Last();
		if (!TestTrue(TEXT("set-up: the risen one"), IsValid(Risen) && Risen->bRoseOneRankHigher))
		{
			return false;
		}
		TestEqual(TEXT("set-up: no revival yet"), Walk.Mode->DivineResurgenceRisenCount(), 0);
		TestTrue(TEXT("set-up: it was killed again"), Walk.Kills(Risen));
		TestEqual(TEXT("**it is counted now, once**"), Walk.Mode->DivineResurgenceFallenCount(), Index + 1);
	}
	TestEqual(TEXT("**two fell and two come back**"), Walk.Mode->DivineResurgenceRisenCount(), 2);
	return true;
}

// ---------------------------------------------------------------------------
// The map of the empire
// ---------------------------------------------------------------------------

CATACLYSM_NEW_PASSIVES_TEST(FCataclysmNewPassivesOpportunistTest, "Cataclysm.NewPassives.AClearMakesTheCitysOtherDungeonsWait")
{
	using namespace CataclysmNewPassivesTest;

	UCataclysmEmpireRun* Run = NewPassivesRun();
	Run->TreeBonuses.DaysTheOthersWaitAtAClear = 5.0f;
	const FCataclysmCity& City = Run->Map->Cities[0];
	const int32 Cleared = NewPassivesDungeon(*Run, City, 20);
	const int32 Other = NewPassivesDungeon(*Run, City, 20, 30.0f);
	const int32 Third = NewPassivesDungeon(*Run, City, 20, 12.0f);
	const int32 Elsewhere = NewPassivesDungeon(*Run, Run->Map->Cities[1], 20, 30.0f);
	const float Before = Run->Clock->DaysUntilResolveFor(Other);
	const float ThirdBefore = Run->Clock->DaysUntilResolveFor(Third);
	const float AwayBefore = Run->Clock->DaysUntilResolveFor(Elsewhere);
	TestTrue(TEXT("set-up: cleared"), Run->ClearDungeon(Cleared));
	TestEqual(TEXT("**the other waits 5 days longer**"), Run->Clock->DaysUntilResolveFor(Other) - Before, 5.0f, 0.001f);
	TestEqual(TEXT("**and the third**"), Run->Clock->DaysUntilResolveFor(Third) - ThirdBefore, 5.0f, 0.001f);
	TestEqual(TEXT("which the run counts"), Run->LastClearMadeWait, 2);
	TestEqual(TEXT("one on another city does not"), Run->Clock->DaysUntilResolveFor(Elsewhere), AwayBefore, 0.001f);
	return true;
}

CATACLYSM_NEW_PASSIVES_TEST(FCataclysmNewPassivesDecreeTest, "Cataclysm.NewPassives.TheDecreeAddsOneModifierAndTheLastBossDropsTwice")
{
	using namespace CataclysmNewPassivesTest;

	UCataclysmEmpireRun* Run = NewPassivesRun();
	Run->ModifierPool = UCataclysmDungeonModifierTable::LoadPool();
	if (!TestTrue(TEXT("set-up: there are modifiers"), Run->ModifierPool.Num() > 0))
	{
		return false;
	}
	const int32 DungeonId = NewPassivesDungeon(*Run, Run->Map->Cities[0], 20);
	const TArray<FName> Own = Run->ModifiersCarriedBy(DungeonId);
	const float OwnScore = Run->ModifierScoreCarriedBy(DungeonId);
	Run->TreeBonuses.ModifiersMore = 1;
	const TArray<FName> More = Run->ModifiersCarriedBy(DungeonId);
	TestEqual(TEXT("**one more modifier**"), More.Num(), Own.Num() + 1);
	TestTrue(TEXT("with its danger in the score"), Run->ModifierScoreCarriedBy(DungeonId) > OwnScore);
	TestTrue(TEXT("**the same one when asked again**"), Run->ModifiersCarriedBy(DungeonId) == More);

	// THE LAST BOSS, and no other.
	FCataclysmEmpireTreePlayerBonuses Bonuses;
	Bonuses.LastBossItemsTimes = 2;
	FNewPassivesWalk Walk(*this, Bonuses, 1);
	if (!Walk.bWalking)
	{
		return false;
	}
	ACataclysmEnemyCharacter* Last = Walk.Mode->FloorBossNow();
	if (TestNotNull(TEXT("set-up: the last floor's boss"), Last))
	{
		TestEqual(TEXT("**its items twice**"), Walk.Mode->BossPayOf(*Last).ItemsTimes, 2);
	}
	ACataclysmEnemyCharacter* Other = Walk.Imp(UCataclysmDropSpawner::FirstBossRarityStep);
	TestEqual(TEXT("CONTROL: another boss's once"), Other ? Walk.Mode->BossPayOf(*Other).ItemsTimes : -1, 1);
	return true;
}

#endif // WITH_AUTOMATION_TESTS
