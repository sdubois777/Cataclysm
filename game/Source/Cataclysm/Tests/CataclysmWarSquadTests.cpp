// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmTeams.h"
#include "Character/CataclysmCenturionCharacter.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "Character/CataclysmEnemyController.h"
#include "Character/CataclysmLegionaryCharacter.h"
#include "Character/CataclysmWarCreatureCharacter.h"
#include "Dungeon/CataclysmDungeonGameMode.h"
#include "Dungeon/CataclysmFloorBrief.h"
#include "Dungeon/CataclysmFloorGenerator.h"
#include "Dungeon/CataclysmFloorPlan.h"
#include "Dungeon/CataclysmFloorPopulation.h"
#include "Engine/World.h"
#include "Misc/ScopeExit.h"
#include "Tests/CataclysmTestWorld.h"

/**
 * WAR CREATURE SQUADS SLICE S1 (2026-12-12): every group on a floor of a dungeon War sent is a squad of War's creatures
 * led by a Centurion, the squad draws one rarity rung, its size and make-up follow from that rung, and its leader stands
 * one rung above it, held to Herald. The owner's rulings of 2026-12-06 and the coordinating session's Q1 to Q15 of
 * 2026-12-12, in `docs/DECISIONS.md`. No formation and no orders: those are slices S3 and S4.
 */
namespace CataclysmWarSquadTest
{
	using Populator_t = FCataclysmFloorPopulator;

	FCataclysmFloorPlan WarSquadTestFloor(int32 DungeonSeed, ECataclysmFloorLayout Layout)
	{
		FCataclysmFloorRequest Request;
		Request.DungeonSeed = DungeonSeed;
		Request.FloorNumber = 1;
		Request.Layout = Layout;
		return FCataclysmFloorGenerator::Generate(Request);
	}

	bool IsWarsOwn(ECataclysmDungeonCreature Creature)
	{
		return Creature == ECataclysmDungeonCreature::Shieldbearer || Creature == ECataclysmDungeonCreature::Archer
			|| Creature == ECataclysmDungeonCreature::Legionary || Creature == ECataclysmDungeonCreature::Gunner
			|| Creature == ECataclysmDungeonCreature::Diver || Creature == ECataclysmDungeonCreature::Centurion;
	}

	/** One squad as the population placed it, its members in the order placed. */
	struct FWarSquadSeen
	{
		TArray<ECataclysmDungeonCreature> Members;
		TArray<int32> Rungs;
	};

	TMap<int32, FWarSquadSeen> WarSquadsOf(const FCataclysmFloorPopulation& Population)
	{
		TMap<int32, FWarSquadSeen> Squads;
		for (const FCataclysmEnemyPlacement& Placement : Population.Enemies)
		{
			if (Placement.Pack == INDEX_NONE)
			{
				continue;
			}
			FWarSquadSeen& Squad = Squads.FindOrAdd(Placement.Pack);
			Squad.Members.Add(Placement.Creature);
			Squad.Rungs.Add(Placement.Rung);
		}
		return Squads;
	}
}

// --------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmWarSquadTheTable,
	"Cataclysm.WarSquad.TheSquadsAreTheProposalsTableLedByACenturionOneRungUpHeldToHerald",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmWarSquadTheTable::RunTest(const FString&)
{
	using namespace CataclysmWarSquadTest;
	using E = ECataclysmDungeonCreature;
	// "COMMON 9, ELITE 6, LEGENDARY 5, HERALD 4 MEMBERS, NOT COUNTING THE LEADER", and the proposal's split.
	const TArray<TArray<E>> Expected = {
		{ E::Centurion, E::Shieldbearer, E::Shieldbearer, E::Shieldbearer, E::Archer, E::Archer, E::Gunner, E::Legionary,
		  E::Legionary, E::Diver },
		{ E::Centurion, E::Shieldbearer, E::Shieldbearer, E::Archer, E::Archer, E::Gunner, E::Legionary },
		{ E::Centurion, E::Shieldbearer, E::Shieldbearer, E::Archer, E::Gunner, E::Legionary },
		{ E::Centurion, E::Shieldbearer, E::Archer, E::Gunner, E::Legionary },
	};
	TestEqual(TEXT("**Herald is the highest rung a squad stands on, the one below the first boss rung**"),
			  Populator_t::HighestWarSquadRung(), ACataclysmEnemyCharacter::FirstBossRarityStep - 1);
	for (int32 Rung = 0; Rung < Expected.Num(); ++Rung)
	{
		const TArray<E> Members = Populator_t::WarSquadMembers(Rung);
		TestEqual(FString::Printf(TEXT("**rung %d: %d members and its leader**"), Rung, Expected[Rung].Num() - 1),
				  Members.Num(), Expected[Rung].Num());
		for (int32 Index = 0; Index < FMath::Min(Members.Num(), Expected[Rung].Num()); ++Index)
		{
			TestEqual(FString::Printf(TEXT("**rung %d, place %d is %s**"), Rung, Index,
									  CataclysmDungeonCreatureName(Expected[Rung][Index])),
					  static_cast<int32>(Members[Index]), static_cast<int32>(Expected[Rung][Index]));
		}
	}
	TestEqual(TEXT("**a Common squad's leader is Elite**"), Populator_t::WarSquadLeaderRung(0), 1);
	TestEqual(TEXT("**an Elite squad's is Legendary**"), Populator_t::WarSquadLeaderRung(1), 2);
	TestEqual(TEXT("**a Legendary squad's is Herald**"), Populator_t::WarSquadLeaderRung(2), 3);
	TestEqual(TEXT("**and a Herald squad's is Herald, held there**"), Populator_t::WarSquadLeaderRung(3), 3);

	// A WAVE PLACES THE LEADER AND HALF THE MEMBERS, ROUNDED UP (ruling Q9).
	TestEqual(TEXT("**a wave places 6 of a Common squad's 10**"), Populator_t::WarSquadInAWave(10), 6);
	TestEqual(TEXT("**4 of an Elite's 7**"), Populator_t::WarSquadInAWave(7), 4);
	TestEqual(TEXT("**4 of a Legendary's 6**"), Populator_t::WarSquadInAWave(6), 4);
	TestEqual(TEXT("**3 of a Herald's 5**"), Populator_t::WarSquadInAWave(5), 3);
	TestEqual(TEXT("**and a leader alone stays one**"), Populator_t::WarSquadInAWave(1), 1);

	// WAR DRAWS NO DEMONIC GROUP: its roster of kinds is empty, and every other Cataclysm's is not.
	TestEqual(TEXT("**War's roster of kinds of group is empty**"), Populator_t::PackKindsFor(ECataclysmType::War).Num(), 0);
	TestTrue(TEXT("CONTROL: Demonic's is not"), Populator_t::PackKindsFor(ECataclysmType::Demonic).Num() > 0);
	return true;
}

// --------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmWarSquadTheFloor,
	"Cataclysm.WarSquad.AWarFloorHoldsOnlySquadsEachOnOneDrawnRungWithItsLeaderOneUpAndOtherFloorsStillDrawPerCreature",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmWarSquadTheFloor::RunTest(const FString&)
{
	using namespace CataclysmWarSquadTest;
	FCataclysmFloorBrief ByWar;
	ByWar.Cataclysm = ECataclysmType::War;
	int32 Floors = 0;
	int32 Squads = 0;
	int32 WholeSquads = 0;
	int32 NotWars = 0;
	int32 NotOneRung = 0;
	int32 WrongLeader = 0;
	int32 OutOfOrder = 0;
	TSet<int32> RungsSeen;
	int32 OthersWithARung = 0;
	int32 OthersPlaced = 0;
	for (const ECataclysmFloorLayout Layout :
		 { ECataclysmFloorLayout::Halls, ECataclysmFloorLayout::Caverns, ECataclysmFloorLayout::Arena })
	{
		for (int32 Seed = 1; Seed <= 30; ++Seed)
		{
			const FCataclysmFloorPlan Plan = WarSquadTestFloor(Seed, Layout);
			if (!Plan.IsBuilt())
			{
				continue;
			}
			const FCataclysmFloorPopulation Population = FCataclysmFloorPopulator::Populate(Plan, 1.0f, ByWar);
			if (Population.Enemies.IsEmpty())
			{
				continue;
			}
			++Floors;
			for (const FCataclysmEnemyPlacement& Placement : Population.Enemies)
			{
				NotWars += IsWarsOwn(Placement.Creature) ? 0 : 1;
			}
			for (const TPair<int32, FWarSquadSeen>& Pair : WarSquadsOf(Population))
			{
				const FWarSquadSeen& Squad = Pair.Value;
				++Squads;
				const int32 MemberRung = Squad.Rungs.Num() > 1 ? Squad.Rungs[1] : Squad.Rungs[0] - 1;
				RungsSeen.Add(MemberRung);
				const TArray<ECataclysmDungeonCreature> Full = FCataclysmFloorPopulator::WarSquadMembers(MemberRung);
				WholeSquads += Squad.Members.Num() == Full.Num() ? 1 : 0;
				for (int32 Index = 0; Index < Squad.Members.Num(); ++Index)
				{
					OutOfOrder += (!Full.IsValidIndex(Index) || Squad.Members[Index] != Full[Index]) ? 1 : 0;
					if (Index > 0)
					{
						NotOneRung += Squad.Rungs[Index] == MemberRung ? 0 : 1;
					}
				}
				WrongLeader += (Squad.Members[0] == ECataclysmDungeonCreature::Centurion
								&& (Squad.Rungs.Num() == 1
									|| Squad.Rungs[0] == FCataclysmFloorPopulator::WarSquadLeaderRung(MemberRung)))
					? 0
					: 1;
			}

			// THE SAME FLOOR SENT BY DEMONIC AND BY DEATH: every creature still draws its own rung as it spawns.
			for (const ECataclysmType Other : { ECataclysmType::Demonic, ECataclysmType::Death })
			{
				FCataclysmFloorBrief ByOther;
				ByOther.Cataclysm = Other;
				for (const FCataclysmEnemyPlacement& Placement :
					 FCataclysmFloorPopulator::Populate(Plan, 1.0f, ByOther).Enemies)
				{
					++OthersPlaced;
					OthersWithARung += Placement.Rung == INDEX_NONE ? 0 : 1;
				}
			}
		}
	}
	AddInfo(FString::Printf(TEXT("WAR SQUADS: %d floors, %d squads, %d whole, rungs seen %d"), Floors, Squads,
							WholeSquads, RungsSeen.Num()));
	TestTrue(TEXT("set-up: the sweep populated floors"), Floors > 0 && Squads > 0);
	TestEqual(TEXT("**a War floor holds only War's own creatures**"), NotWars, 0);
	TestEqual(TEXT("**every squad is led by a Centurion one rung above its members, held to Herald**"), WrongLeader, 0);
	TestEqual(TEXT("**every member stands on its squad's one rung**"), NotOneRung, 0);
	TestEqual(TEXT("**every squad is the front of its rung's list, in the trim order**"), OutOfOrder, 0);
	TestTrue(TEXT("**most squads are placed whole**"), WholeSquads * 2 > Squads);
	TestEqual(TEXT("**all four rungs are drawn for squads, and no boss rung**"), RungsSeen.Num(), 4);
	for (const int32 Rung : RungsSeen)
	{
		TestTrue(FString::Printf(TEXT("**rung %d is Common to Herald**"), Rung),
				 Rung >= 0 && Rung <= FCataclysmFloorPopulator::HighestWarSquadRung());
	}
	TestTrue(TEXT("set-up: the other Cataclysms' floors placed creatures"), OthersPlaced > 0);
	TestEqual(TEXT("**CONTROL: no creature on a Demonic or Death floor carries a rung: each draws its own**"),
			  OthersWithARung, 0);
	return true;
}

// --------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmWarSquadTheWave,
	"Cataclysm.WarSquad.AHordeWavePlacesEachSquadsLeaderAndHalfItsMembersRoundedUp",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmWarSquadTheWave::RunTest(const FString&)
{
	using namespace CataclysmWarSquadTest;
	FCataclysmFloorBrief Wave;
	Wave.Cataclysm = ECataclysmType::War;
	Wave.bWaveWalksIn = true;
	int32 Squads = 0;
	int32 AtTheWaveSize = 0;
	int32 TooBig = 0;
	int32 Leaderless = 0;
	for (int32 Seed = 1; Seed <= 20; ++Seed)
	{
		const FCataclysmFloorPlan Plan = WarSquadTestFloor(Seed, ECataclysmFloorLayout::Arena);
		if (!Plan.IsBuilt())
		{
			continue;
		}
		for (const TPair<int32, FWarSquadSeen>& Pair :
			 WarSquadsOf(FCataclysmFloorPopulator::Populate(Plan, 1.0f, Wave)))
		{
			const FWarSquadSeen& Squad = Pair.Value;
			++Squads;
			const int32 MemberRung = Squad.Rungs.Num() > 1 ? Squad.Rungs[1] : 0;
			const int32 WaveSize =
				FCataclysmFloorPopulator::WarSquadInAWave(FCataclysmFloorPopulator::WarSquadMembers(MemberRung).Num());
			TooBig += Squad.Members.Num() > WaveSize ? 1 : 0;
			AtTheWaveSize += Squad.Members.Num() == WaveSize ? 1 : 0;
			Leaderless += Squad.Members[0] == ECataclysmDungeonCreature::Centurion ? 0 : 1;
		}
	}
	AddInfo(FString::Printf(TEXT("WAR WAVE: %d squads, %d at the wave's size"), Squads, AtTheWaveSize));
	TestTrue(TEXT("set-up: the waves placed squads"), Squads > 0);
	TestEqual(TEXT("**no squad in a wave is bigger than its leader and half its members, rounded up**"), TooBig, 0);
	TestTrue(TEXT("**and squads come out at exactly that size, so the halving is not overdone**"), AtTheWaveSize > 0);
	TestEqual(TEXT("**every squad in a wave keeps its leader**"), Leaderless, 0);
	return true;
}

// --------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmWarSquadTheDungeon,
	"Cataclysm.WarSquad.ADungeonFloorWarSentSpawnsEachSquadOnItsOneRungAndADemonicOneStillMixesRungsInAGroup",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmWarSquadTheDungeon::RunTest(const FString&)
{
	using namespace CataclysmWarSquadTest;
	// THE SAME FLOOR SENT BY WAR AND BY DEMONIC, spawned by the dungeon as play spawns it.
	struct FGroupRungs
	{
		int32 Leader = INDEX_NONE;
		TSet<int32> Members;
	};
	const auto SpawnFloor = [this](ECataclysmType Sender, TMap<int32, FGroupRungs>& Groups, int32& NotWars,
								   bool& bDark) -> bool
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!TestNotNull(TEXT("set-up: a world"), World))
		{
			return false;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		ACataclysmDungeonGameMode* Mode = World->SpawnActor<ACataclysmDungeonGameMode>();
		if (!TestNotNull(TEXT("set-up: a dungeon game mode"), Mode))
		{
			return false;
		}
		Mode->DungeonCataclysm = Sender;
		Mode->DungeonSeed = 5150;
		Mode->TotalFloors = 3;
		Mode->EnemyScale = 0.3f;
		if (!TestTrue(TEXT("set-up: the first floor was reached"), Mode->GoToFloor(1)))
		{
			return false;
		}
		bDark = Mode->ThePlayerIsOnTheDarkFloor();
		for (const ACataclysmEnemyCharacter* Enemy : Mode->FloorEnemies)
		{
			if (!IsValid(Enemy) || Enemy->PackGroup == INDEX_NONE)
			{
				continue;
			}
			NotWars += Enemy->IsA<ACataclysmWarCreatureCharacter>() ? 0 : 1;
			FGroupRungs& Group = Groups.FindOrAdd(Enemy->PackGroup);
			if (Enemy->IsA<ACataclysmCenturionCharacter>())
			{
				Group.Leader = Enemy->RarityStep;
			}
			else
			{
				Group.Members.Add(Enemy->RarityStep);
			}
		}
		return true;
	};

	TMap<int32, FGroupRungs> WarGroups;
	int32 WarNotWars = 0;
	bool bWarDark = false;
	if (!SpawnFloor(ECataclysmType::War, WarGroups, WarNotWars, bWarDark)
		|| !TestFalse(TEXT("set-up: not the dark floor, which raises every creature a rung"), bWarDark)
		|| !TestTrue(TEXT("set-up: War's floor placed groups"), WarGroups.Num() > 0))
	{
		return false;
	}
	TestEqual(TEXT("**every creature in a group on War's floor is War's own**"), WarNotWars, 0);
	int32 Mixed = 0;
	int32 WrongLeader = 0;
	for (const TPair<int32, FGroupRungs>& Pair : WarGroups)
	{
		Mixed += Pair.Value.Members.Num() > 1 ? 1 : 0;
		const int32 MemberRung = Pair.Value.Members.IsEmpty() ? INDEX_NONE : *Pair.Value.Members.CreateConstIterator();
		WrongLeader += (MemberRung == INDEX_NONE
						|| Pair.Value.Leader == FCataclysmFloorPopulator::WarSquadLeaderRung(MemberRung))
			? 0
			: 1;
	}
	TestEqual(TEXT("**every War squad spawned on one rung**"), Mixed, 0);
	TestEqual(TEXT("**and its Centurion one above it, held to Herald**"), WrongLeader, 0);

	TMap<int32, FGroupRungs> DemonicGroups;
	int32 DemonicNotWars = 0;
	bool bDemonicDark = false;
	if (!SpawnFloor(ECataclysmType::Demonic, DemonicGroups, DemonicNotWars, bDemonicDark))
	{
		return false;
	}
	int32 DemonicMixed = 0;
	for (const TPair<int32, FGroupRungs>& Pair : DemonicGroups)
	{
		DemonicMixed += Pair.Value.Members.Num() > 1 ? 1 : 0;
	}
	TestTrue(TEXT("**CONTROL: a Demonic floor's groups still mix rungs, each creature drawing its own**"),
			 DemonicMixed > 0);
	return true;
}

// --------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmWarSquadTheAlert,
	"Cataclysm.WarSquad.AWarCreatureThatSeesNothingTakesWhatALivingSquadmateSees",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmWarSquadTheAlert::RunTest(const FString&)
{
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("set-up: a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	ACataclysmLegionaryCharacter* Seer = World->SpawnActor<ACataclysmLegionaryCharacter>(
		ACataclysmLegionaryCharacter::StaticClass(), FVector(0.0f, 0.0f, 100.0f), FRotator::ZeroRotator, Params);
	ACataclysmLegionaryCharacter* Blind = World->SpawnActor<ACataclysmLegionaryCharacter>(
		ACataclysmLegionaryCharacter::StaticClass(), FVector(6000.0f, 0.0f, 100.0f), FRotator::ZeroRotator, Params);
	ACataclysmEnemyCharacter* Player = World->SpawnActor<ACataclysmEnemyCharacter>(
		ACataclysmEnemyCharacter::StaticClass(), FVector(-300.0f, 0.0f, 100.0f), FRotator::ZeroRotator, Params);
	if (!TestNotNull(TEXT("set-up: the one that sees"), Seer) || !TestNotNull(TEXT("set-up: the one that cannot"), Blind)
		|| !TestNotNull(TEXT("set-up: the target"), Player))
	{
		return false;
	}
	Player->SetGenericTeamId(UCataclysmTeams::IdFor(ECataclysmTeam::Players));
	Player->SetHealth(100000.0f);
	ACataclysmEnemyController* BlindBrain = Cast<ACataclysmEnemyController>(Blind->GetController());
	ACataclysmEnemyController* SeerBrain = Cast<ACataclysmEnemyController>(Seer->GetController());
	if (!TestNotNull(TEXT("set-up: the blind one has a brain"), BlindBrain)
		|| !TestNotNull(TEXT("set-up: the seer has a brain"), SeerBrain))
	{
		return false;
	}
	const float FromBlind = FVector::Dist(Blind->GetActorLocation(), Player->GetActorLocation());
	if (!TestTrue(TEXT("set-up: the blind one cannot notice the target itself"), FromBlind > Blind->NoticesFromCm())
		|| !TestTrue(TEXT("set-up: the seer can"), SeerBrain->ChooseTarget() == Player))
	{
		return false;
	}

	// CONTROL: IN NO SQUAD, IT SEES NOTHING.
	TestNull(TEXT("CONTROL: in no squad the blind one chooses nothing"), BlindBrain->ChooseTarget());

	// IN ONE SQUAD, IT TAKES WHAT THE SEER SEES.
	Seer->PackGroup = 7;
	Blind->PackGroup = 7;
	TestTrue(TEXT("**in the seer's squad it takes the target the seer sees**"), BlindBrain->ChooseTarget() == Player);

	// CONTROL: IN ANOTHER SQUAD, NOTHING.
	Blind->PackGroup = 8;
	TestNull(TEXT("CONTROL: in another squad it chooses nothing"), BlindBrain->ChooseTarget());

	// CONTROL: A DEAD SQUADMATE SEES NOTHING FOR IT.
	Blind->PackGroup = 7;
	FCataclysmHitDelivery Killing;
	Killing.bCannotCriticallyStrike = true;
	Killing.bCannotBeEvaded = true;
	Killing.bCannotBeMitigated = true;
	UCataclysmSkillEffects::ApplyDirectDamage(Player, Seer, 1.0e9f, Killing);
	if (!TestTrue(TEXT("set-up: the seer is dead"), UCataclysmSkillEffects::IsDead(Seer)))
	{
		return false;
	}
	TestNull(TEXT("CONTROL: with its squadmate dead it chooses nothing"), BlindBrain->ChooseTarget());
	return true;
}

#endif // WITH_AUTOMATION_TESTS
