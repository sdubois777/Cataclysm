// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "Dungeon/CataclysmDungeonGameMode.h"
#include "Dungeon/CataclysmOpenDungeon.h"
#include "Empire/CataclysmDungeonKind.h"
#include "Empire/CataclysmEmpireRun.h"
#include "Empire/CataclysmRoster.h"
#include "Empire/CataclysmSurge.h"
#include "Engine/World.h"
#include "Interface/CataclysmWalkFromTheScreen.h"
#include "Misc/ScopeExit.h"
#include "Player/CataclysmGameInstance.h"
#include "Tests/CataclysmTestWorld.h"

/**
 * The console line `Cataclysm.OpenDungeon`, which walks a dungeon of one Cataclysm at any difficulty tier. Step 5a of the
 * Void plan, 2026-12-21; `FCataclysmOpenDungeon`'s header says why it exists.
 *
 * `Cataclysm.VoidDungeon.` IS A NEW GROUP, shared with the Rift Duelist's tests (`CataclysmRiftDuelistTests.cpp`), and
 * selects those two files' tests and nothing else.
 *
 * WHAT NO TEST HERE CAN DO IS TYPE. Each calls `FCataclysmOpenDungeon::Open` with the words, which is all the registered
 * command does. NOR TRAVEL: a press in the capital opens a level, which no automation test does.
 */
namespace CataclysmOpenDungeonTest
{
	using FLine = FCataclysmOpenDungeon;

	/** A test world with a game instance to hold the run and a dungeon game mode walking nothing. */
	struct FScene
	{
		UWorld* World = nullptr;
		UCataclysmGameInstance* Instance = nullptr;
		ACataclysmDungeonGameMode* Mode = nullptr;

		bool IsWhole() const { return World && Instance && Mode; }
	};

	FScene MakeSceneForTheLine()
	{
		FScene Out;
		Out.World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (Out.World)
		{
			Out.Instance = NewObject<UCataclysmGameInstance>();
			Out.World->SetGameInstance(Out.Instance);
			Out.Mode = Out.World->SpawnActor<ACataclysmDungeonGameMode>();
		}
		return Out;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmOpenDungeonReadTest,
	"Cataclysm.VoidDungeon.TheConsoleLineIsReadWholeOrRefusedWithAReason",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The words of the line. Every Cataclysm's name is known in either case. The first number is the tier and the second the
 * seed, wherever `boss` and `yes` stand among them. A line that is not understood is refused, with a reason that names the
 * word: no name, a name that is no Cataclysm, tiers 0 and 9, a word of no meaning, a negative number and a third number.
 */
bool FCataclysmOpenDungeonReadTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmOpenDungeonTest;

	FLine::FRequest Read;
	for (const ECataclysmType Cataclysm : UCataclysmRoster::All())
	{
		const FString Name = UCataclysmRoster::NameFor(Cataclysm).ToString();
		TestEqual(FString::Printf(TEXT("%s is read"), *Name), FLine::Read({Name.ToLower()}, Read), FString());
		TestEqual(FString::Printf(TEXT("as %s"), *Name), static_cast<int32>(Read.Cataclysm), static_cast<int32>(Cataclysm));
	}

	TestEqual(TEXT("a name alone is a whole line"), FLine::Read({TEXT("void")}, Read), FString());
	TestEqual(TEXT("it names no tier"), Read.Tier, 0);
	TestFalse(TEXT("nor a seed"), Read.Seed.IsSet());
	TestFalse(TEXT("nor the boss"), Read.bBoss);
	TestFalse(TEXT("and does not say the run may go"), Read.bMayThrowTheRunAway);

	TestEqual(TEXT("a full line is read"), FLine::Read({TEXT("Void"), TEXT("yes"), TEXT("8"), TEXT("BOSS"), TEXT("77")}, Read),
			  FString());
	TestEqual(TEXT("its first number is the tier"), Read.Tier, 8);
	TestEqual(TEXT("and its second the seed"), Read.Seed.Get(-1), 77);
	TestTrue(TEXT("it asks for the boss"), Read.bBoss);
	TestTrue(TEXT("and says the run may go"), Read.bMayThrowTheRunAway);

	struct FRefused
	{
		TArray<FString> Words;
		const TCHAR* Names;
	};
	const FRefused RefusedLines[] = {
		{{}, TEXT("Cataclysm.OpenDungeon")},
		{{TEXT("Viod"), TEXT("3"), TEXT("yes")}, TEXT("Viod")},
		{{TEXT("void"), TEXT("0"), TEXT("yes")}, TEXT("0")},
		{{TEXT("void"), TEXT("9"), TEXT("yes")}, TEXT("9")},
		{{TEXT("void"), TEXT("3"), TEXT("please")}, TEXT("please")},
		{{TEXT("void"), TEXT("-1"), TEXT("yes")}, TEXT("-1")},
		{{TEXT("void"), TEXT("3"), TEXT("77"), TEXT("5"), TEXT("yes")}, TEXT("5")},
	};
	for (const FRefused& Line : RefusedLines)
	{
		const FString Why = FLine::Read(Line.Words, Read);
		TestTrue(FString::Printf(TEXT("\"%s\" is refused, and the reason names %s: %s"), *FString::Join(Line.Words, TEXT(" ")),
								 Line.Names, *Why),
				 Why.Contains(Line.Names, ESearchCase::CaseSensitive));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmOpenDungeonWalkTest,
	"Cataclysm.VoidDungeon.TheConsoleLineWalksADungeonOfARunThatFacesOnlyTheVoidAtItsTier",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * With a run in progress, "void 5 1234" changes nothing and says which run would go. With `yes` it begins a tier 5 run
 * that faces only the Void and keeps the replaced run's escalation and lethality, and walks the shallowest ordinary
 * dungeon that run sent: the Void's, carrying five modifiers. A second line while that is being walked is refused, and the
 * run stays. Prints "OPEN DUNGEON".
 */
bool FCataclysmOpenDungeonWalkTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmOpenDungeonTest;

	const FScene Scene = MakeSceneForTheLine();
	if (!TestTrue(TEXT("set-up: a world, a game instance and a dungeon game mode"), Scene.IsWhole()))
	{
		return false;
	}
	ON_SCOPE_EXIT { Scene.World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	const UCataclysmEmpireRun* Before =
		Scene.Instance->BeginEmpireRun(/*Seed=*/7, ECataclysmSurgeMode::Accelerating, /*LethalityRung=*/2, /*Tier=*/1);
	if (!TestNotNull(TEXT("set-up: a run is in progress"), Before)
		|| !TestFalse(TEXT("set-up: and it does not face the Void"), Before->ActiveCataclysms.Contains(ECataclysmType::Void)))
	{
		return false;
	}

	// WITHOUT THE WORD, NOTHING.
	const FString Asked = FLine::Open(Scene.World, {TEXT("void"), TEXT("5"), TEXT("1234")});
	AddInfo(FString::Printf(TEXT("OPEN DUNGEON: without yes: %s"), *Asked));
	TestTrue(TEXT("without yes it says the run in progress would go"), Asked.Contains(TEXT("throw away the run in progress")));
	TestTrue(TEXT("and which run that is"),
			 Asked.Contains(UCataclysmRoster::NameFor(Before->ActiveCataclysms[0]).ToString()));
	TestTrue(TEXT("and leaves that run in progress"),
			 UCataclysmGameInstance::EmpireRunFor(Scene.World, /*bStartIfNone=*/false) == Before);
	TestEqual(TEXT("and walks nothing"), Scene.Mode->EmpireDungeonId, static_cast<int32>(INDEX_NONE));

	// WITH IT, THE VOID AT TIER 5.
	const FString Opened = FLine::Open(Scene.World, {TEXT("void"), TEXT("5"), TEXT("1234"), TEXT("yes")});
	AddInfo(FString::Printf(TEXT("OPEN DUNGEON: with yes: %s"), *Opened));
	const UCataclysmEmpireRun* Run = UCataclysmGameInstance::EmpireRunFor(Scene.World, /*bStartIfNone=*/false);
	if (!TestTrue(TEXT("with yes there is a fresh run"), Run != nullptr && Run != Before))
	{
		return false;
	}
	TestEqual(TEXT("it faces one Cataclysm"), Run->ActiveCataclysms.Num(), 1);
	TestTrue(TEXT("the Void"), Run->ActiveCataclysms.Contains(ECataclysmType::Void));
	TestEqual(TEXT("at difficulty tier 5"), Run->DifficultyTier, 5);
	TestTrue(TEXT("with the replaced run's escalation"), Run->Surges && Run->Surges->Mode == ECataclysmSurgeMode::Accelerating);
	TestEqual(TEXT("and its lethality"), Run->Surges ? Run->Surges->LethalityRung : -1, 2);

	const FCataclysmDungeon* Walked = Run->FindDungeon(Scene.Mode->EmpireDungeonId);
	if (!TestNotNull(TEXT("and one of its dungeons is being walked"), Walked))
	{
		return false;
	}
	TestTrue(TEXT("which the Void sent"), Walked->Cataclysm == ECataclysmType::Void);
	TestTrue(TEXT("so the level's creatures are the Void's"), Scene.Mode->DungeonCataclysm == ECataclysmType::Void);
	TestTrue(TEXT("an ordinary one, with no sub-type"),
			 Walked->Type == ECataclysmDungeonType::Basic && Walked->SubType == ECataclysmDungeonSubType::None);
	int32 Shallower = 0;
	for (const FCataclysmDungeon& Standing : Run->Dungeons)
	{
		Shallower += Standing.Type == ECataclysmDungeonType::Basic && Standing.SubType == ECataclysmDungeonSubType::None
				&& Standing.Floors < Walked->Floors
			? 1
			: 0;
	}
	TestEqual(TEXT("and no shallower one of that kind stands"), Shallower, 0);
	TestEqual(TEXT("with tier 5's five modifiers"), Walked->Modifiers.Num(), 5);
	TestTrue(TEXT("and the line says which dungeon it is"),
			 Opened.Contains(FString::Printf(TEXT("dungeon %d on "), Walked->DungeonId)));

	// AND NOT MID-WALK.
	const int32 Walking = Scene.Mode->EmpireDungeonId;
	TestEqual(TEXT("a second line mid-walk is refused as every way out is"),
			  FLine::Open(Scene.World, {TEXT("void"), TEXT("8"), TEXT("yes")}),
			  FCataclysmWalkFromTheScreen::NoLeavingEarlyText(Walking));
	TestTrue(TEXT("and the run it began is still in progress"),
			 UCataclysmGameInstance::EmpireRunFor(Scene.World, /*bStartIfNone=*/false) == Run);
	TestEqual(TEXT("with the same dungeon walked"), Scene.Mode->EmpireDungeonId, Walking);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmOpenDungeonBossTest,
	"Cataclysm.VoidDungeon.TheConsoleLineWithBossWalksTheVoidsBossDungeonOfARunThatHasClearedNothing",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * With no run in progress there is nothing to ask about, so "void 2 boss" needs no `yes`. It walks the Void's own boss
 * dungeon, one arena, one floor, in a run that has cleared nothing and is not won. The run then opens no second one, and
 * none for a Cataclysm it does not face. Prints "OPEN BOSS DUNGEON".
 */
bool FCataclysmOpenDungeonBossTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmOpenDungeonTest;

	const FScene Scene = MakeSceneForTheLine();
	if (!TestTrue(TEXT("set-up: a world, a game instance and a dungeon game mode"), Scene.IsWhole()))
	{
		return false;
	}
	ON_SCOPE_EXIT { Scene.World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	if (!TestNull(TEXT("set-up: no run is in progress"),
				  UCataclysmGameInstance::EmpireRunFor(Scene.World, /*bStartIfNone=*/false)))
	{
		return false;
	}

	const FString Opened = FLine::Open(Scene.World, {TEXT("void"), TEXT("2"), TEXT("boss")});
	AddInfo(FString::Printf(TEXT("OPEN BOSS DUNGEON: %s"), *Opened));
	UCataclysmEmpireRun* Run = UCataclysmGameInstance::EmpireRunFor(Scene.World, /*bStartIfNone=*/false);
	if (!TestNotNull(TEXT("the line begins a run without being told yes, since there was none to lose"), Run))
	{
		return false;
	}
	const FCataclysmDungeon* Walked = Run->FindDungeon(Scene.Mode->EmpireDungeonId);
	if (!TestNotNull(TEXT("and one of its dungeons is being walked"), Walked))
	{
		return false;
	}
	TestTrue(TEXT("its Cataclysm boss dungeon"), Walked->Type == ECataclysmDungeonType::Cataclysm);
	TestEqual(TEXT("with one arena"), Walked->Arenas.Num(), 1);
	TestTrue(TEXT("the Void's"), Walked->Arenas.Contains(ECataclysmType::Void));
	TestEqual(TEXT("walked as one floor"), Scene.Mode->TotalFloors, 1);
	TestTrue(TEXT("and the line says so"), Opened.Contains(TEXT("its boss dungeon")));

	TestEqual(TEXT("the run has cleared nothing"), Run->DungeonsCleared, 0);
	TestFalse(TEXT("and is not won"), Run->bWon);
	TestEqual(TEXT("its total of quest objectives is the Void's count"), Run->QuestObjectives,
			  Run->QuestObjectivesFor(ECataclysmType::Void));

	const int32 Standing = Run->DungeonCount();
	TestEqual(TEXT("a second boss for the Void is not opened"), Run->OpenTheBossDungeonOf(ECataclysmType::Void),
			  static_cast<int32>(INDEX_NONE));
	TestEqual(TEXT("nor one for a Cataclysm the run does not face"), Run->OpenTheBossDungeonOf(ECataclysmType::War),
			  static_cast<int32>(INDEX_NONE));
	TestEqual(TEXT("and no dungeon was added by either"), Run->DungeonCount(), Standing);
	return true;
}

#endif // WITH_AUTOMATION_TESTS
