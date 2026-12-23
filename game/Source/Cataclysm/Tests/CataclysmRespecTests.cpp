// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "Blueprint/WidgetBlueprintGeneratedClass.h"
#include "Blueprint/WidgetTree.h"
#include "Character/CataclysmPassiveTree.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "Components/Button.h"
#include "Components/TextBlock.h"
#include "Data/CataclysmDataRows.h"
#include "DayClock/CataclysmDayClock.h"
#include "Empire/CataclysmEmpireMap.h"
#include "Empire/CataclysmEmpireRun.h"
#include "Engine/DataTable.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "HAL/PlatformProcess.h"
#include "HAL/PlatformTime.h"
#include "Interface/CataclysmCharacterSheetWidget.h"
#include "Interface/CataclysmPassiveTreeWidget.h"
#include "Items/CataclysmEquipmentComponent.h"
#include "Items/CataclysmInventoryComponent.h"
#include "Items/CataclysmItem.h"
#include "Misc/ScopeExit.h"
#include "Player/CataclysmBuildRespec.h"
#include "Player/CataclysmGameInstance.h"
#include "Player/CataclysmPlayLoopLog.h"
#include "Player/CataclysmPlayerState.h"
#include "Save/CataclysmSavePartition.h"
#include "Save/CataclysmSaveRecords.h"
#include "Save/CataclysmSaveStorage.h"
#include "Save/CataclysmSaveTriggers.h"
#include "Save/CataclysmSaveWriter.h"
#include "Tests/CataclysmTestRun.h"
#include "Tests/CataclysmTestWorld.h"

/**
 * The respec of the class passives and of the attribute points, each paid for in days of the run: `FCataclysmBuildRespec`
 * and the Respec buttons of the class tree screen and the character sheet. 2026-12-21.
 *
 * WHAT NO TEST HERE CAN SEE: how either button looks, since the automation command passes `-nullrhi`, and a crash between
 * the write of the run record and the write of the character record.
 */
namespace CataclysmRespecTest
{
	const FName Fervour(TEXT("Masochist_basic_spine_000"));		  // the Masochist tree's root, 1 point
	const FName RavagerRoot(TEXT("Ravager_basic_spine_000"));	  // the Ravager tree's root, Demonic as Masochist is
	const FName BothHandsFull(TEXT("Ravager_capstone_200"));	  // option 2 allows a two-handed weapon in each hand
	const TCHAR* const Vitality = TEXT("vitality");

	/** A possessed player of one lethality mode, its state, its run and the world's save writer. */
	struct FRespecScene
	{
		UWorld* World = nullptr;
		ACataclysmPlayerState* State = nullptr;
		ACataclysmPlayerCharacter* Character = nullptr;
		UCataclysmSaveWriter* Writer = nullptr;

		bool IsUsable() const { return World && State && Character && Writer && Writer->IsWriting(); }

		UCataclysmEmpireRun* Run() const
		{
			return World ? UCataclysmGameInstance::EmpireRunFor(World, /*bStartIfNone*/ false) : nullptr;
		}

		void Destroy() const
		{
			if (World)
			{
				World->DestroyWorld(/*bInformEngineOfWorld=*/false);
			}
		}
	};

	/**
	 * The scene: a level 30 character holding the Greataxe it begins with, which carries Demonic; a run at the lethality
	 * mode's rung unless `bWithARun` is false; and the save writer writing, as play has it.
	 */
	FRespecScene MakeScene(ECataclysmLethality Lethality, bool bWithARun = true)
	{
		FRespecScene Out;
		Out.World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Out.World)
		{
			return Out;
		}
		UCataclysmGameInstance* Instance = NewObject<UCataclysmGameInstance>();
		Out.World->SetGameInstance(Instance);

		Out.State = Out.World->SpawnActor<ACataclysmPlayerState>();
		APlayerController* Controller = Out.World->SpawnActor<APlayerController>();
		Out.Character = Out.World->SpawnActor<ACataclysmPlayerCharacter>(FVector::ZeroVector, FRotator::ZeroRotator);
		if (!Out.State || !Controller || !Out.Character)
		{
			return Out;
		}
		Controller->SetPlayerState(Out.State);
		Controller->Possess(Out.Character);

		FCataclysmCharacterPartition Partition;
		Partition.Lethality = Lethality;
		Partition.Population = ECataclysmPopulation::Offline;
		Partition.bSoloSelfFound = false;
		Out.State->SetIdentity(TEXT("Respeccer"), Partition);
		Out.State->SetLevelAndExperience(30, 0); // Before the choice, which works the stats out at the level it finds.
		Out.State->SetCreationChoice(FName(TEXT("Greataxe")), FName(TEXT("Demonic")));

		if (bWithARun)
		{
			const CataclysmTestRun::FBuiltAsWritten BuiltAsWritten; // Issue #2928: the Cataclysms this run faces are named.
			Instance->BeginEmpireRun(/*Seed*/ 2741, ECataclysmSurgeMode::Static, static_cast<int32>(Lethality),
									 /*DifficultyTier*/ 1);
		}

		Out.Writer = UCataclysmSaveWriter::In(Out.World);
		if (Out.Writer)
		{
			Out.Writer->BeginRun(FGuid::NewGuid(), FGuid::NewGuid(), FName(TEXT("Sandbox")), 1);
		}
		return Out;
	}

	/** 25 points in the Masochist tree's basic nodes, each to its maximum in table order, handed to the character. */
	bool HoldTwentyFivePassives(const FRespecScene& Scene)
	{
		const UDataTable* NodeTable = UCataclysmPassiveTree::LoadNodeTable();
		if (!NodeTable)
		{
			return false;
		}
		FCataclysmPassiveAllocation Allocation;
		for (const TPair<FName, uint8*>& Pair : NodeTable->GetRowMap())
		{
			const FCataclysmPassiveNodeRow* Row = reinterpret_cast<const FCataclysmPassiveNodeRow*>(Pair.Value);
			const int32 Left = 25 - Allocation.Total();
			if (Left > 0 && Row && Row->Tree == TEXT("Masochist") && Row->Kind == TEXT("basic") && Row->MaxPoints > 0)
			{
				Allocation.Add(Pair.Key, FMath::Min(Row->MaxPoints, Left));
			}
		}
		Scene.State->SetPassiveAllocation(Allocation, TArray<FName>());
		return Scene.State->GetPassiveAllocation().Total() == 25;
	}

	/** Points spent in the build a respec gives back. */
	int32 SpentIn(const ACataclysmPlayerState& State, ECataclysmBuildRespec What)
	{
		return What == ECataclysmBuildRespec::ClassPassives ? State.GetPassiveAllocation().Total()
															: State.GetSpentAttributePoints().Total();
	}

	float MaxHealthOf(const ACataclysmPlayerState& State)
	{
		const UCataclysmAbilitySystemComponent* System = State.GetCataclysmAbilitySystemComponent();
		return System ? System->GetNumericAttribute(UCataclysmVitalAttributeSet::GetMaxHealthAttribute()) : 0.0f;
	}

	/** A record in a slot, read as the next session would read it once any write to it has finished, or null. */
	template <typename TRecord>
	const TRecord* ReadTheSlot(const FString& Slot)
	{
		const double GiveUpAt = FPlatformTime::Seconds() + 20.0;
		while (FCataclysmSaveStorage::HasAWriteInFlight(Slot) && FPlatformTime::Seconds() < GiveUpAt)
		{
			FPlatformProcess::Sleep(0.01f);
		}
		ECataclysmSaveLoadResult Result = ECataclysmSaveLoadResult::SlotIsEmpty;
		FString Message;
		return Cast<TRecord>(FCataclysmSaveStorage::ReadFromSlot(Slot, UCataclysmSaveWriter::UserIndex,
																 TRecord::StaticClass(), GetTransientPackage(), Result,
																 Message));
	}

	/**
	 * One ordinary dungeon on a standing city due in three days, inside every respec's days, and every other timer in 60,
	 * as the empire upgrade tree's respec test has it. Its number, or INDEX_NONE when the opening wave stood none.
	 */
	int32 MakeOneTimerDue(UCataclysmEmpireRun& Run)
	{
		int32 Due = INDEX_NONE;
		for (const FCataclysmDungeon& Dungeon : Run.Dungeons)
		{
			const FCataclysmCity* City = Run.Map->Find(Dungeon.CityId);
			if (Dungeon.Type == ECataclysmDungeonType::Basic && !Dungeon.bBonus && !Dungeon.AddsVoidStacks()
				&& City != nullptr && !City->bFallen)
			{
				Due = Dungeon.DungeonId;
				break;
			}
		}
		for (FCataclysmDungeonTimer& Timer : Run.Clock->Timers)
		{
			Timer.DaysUntilResolve = Timer.DungeonId == Due ? 3.0f : 60.0f;
		}
		return Due;
	}

	/** The PLAY LOOP lines said while it lives, in order, without their prefix. */
	struct FSaidLines : public FOutputDevice
	{
		TArray<FString> Lines;

		FSaidLines()
		{
			if (GLog)
			{
				GLog->AddOutputDevice(this);
			}
		}

		virtual ~FSaidLines() override
		{
			if (GLog)
			{
				GLog->RemoveOutputDevice(this);
			}
		}

		virtual void Serialize(const TCHAR* Text, ELogVerbosity::Type Verbosity, const FName& Category) override
		{
			const FString Line(Text);
			if (Category == FName(TEXT("LogCataclysm")) && Line.StartsWith(FCataclysmPlayLoopLog::Prefix))
			{
				Lines.Add(Line.RightChop(FCString::Strlen(FCataclysmPlayLoopLog::Prefix)));
			}
		}

		const TArray<FString>& Said()
		{
			if (GLog)
			{
				GLog->Flush();
			}
			return Lines;
		}
	};

	FString Words(const FText& Text) { return Text.ToString(); }
	FString Words(const FString& Text) { return Text; }

	/**
	 * What the Respec button of either screen does: refused with nothing spent; then a first press that asks, naming the
	 * days on the button and the dungeon whose timer they run out; cancelled by `AnotherPress` and by the screen being
	 * opened again; and two presses that give every point back, pass the mode's days, and say what the days did, on the
	 * screen and in the log.
	 */
	template <typename TScreen>
	void CheckTheTwoPresses(FAutomationTestBase& Test, const FRespecScene& Scene, TScreen& Screen,
							ECataclysmBuildRespec What, const TCHAR* Named, TFunctionRef<bool()> SpendAPoint,
							TFunctionRef<void()> AnotherPress)
	{
		UCataclysmEmpireRun* Run = Scene.Run();
		const int32 Due = Run && Run->Clock && Run->Map ? MakeOneTimerDue(*Run) : INDEX_NONE;
		const FCataclysmDungeon* Dungeon = Due != INDEX_NONE ? Run->FindDungeon(Due) : nullptr;
		const FCataclysmCity* City = Dungeon ? Run->Map->Find(Dungeon->CityId) : nullptr;
		if (!Test.TestNotNull(TEXT("set-up: the opening wave stood an ordinary dungeon on a standing city"), City))
		{
			return;
		}
		const FString DueName = Run->NameOfDungeon(Due);
		const FString CityName = City->Name;
		const int32 Today = Run->Day();
		const FString Asks(TEXT("Press again to respec: 5 days of the run"));
		const FString Rests(TEXT("Respec: 5 days of the run"));

		Test.TestFalse(TEXT("with nothing spent a press respecs nothing"), Screen.PressRespec());
		Test.TestFalse(TEXT("and asks for no second"), Screen.IsAwaitingTheSecondRespecPress());
		Test.TestTrue(TEXT("saying there is nothing to respec"),
					  Words(Screen.RefusalText()).Contains(TEXT("nothing to respec")));

		if (!Test.TestTrue(TEXT("set-up: a point is spent"), SpendAPoint()))
		{
			return;
		}
		Test.TestFalse(TEXT("a first press respecs nothing"), Screen.PressRespec());
		Test.TestTrue(TEXT("and waits for a second"), Screen.IsAwaitingTheSecondRespecPress());
		Test.TestEqual(TEXT("the button names the days"), Words(Screen.RespecText()), Asks);
		Test.TestEqual(TEXT("the screen names the dungeon whose timer they run out, the city it hits and the day"),
					   Words(Screen.RefusalText()),
					   FString::Printf(TEXT("Within 5 days, 1 dungeon's timer runs out: dungeon %d (%s) hits %s on day %d."),
									   Due, *DueName, *CityName, Today + 3));

		AnotherPress();
		Test.TestFalse(TEXT("another press cancels it"), Screen.IsAwaitingTheSecondRespecPress());
		Test.TestEqual(TEXT("and the button says so"), Words(Screen.RespecText()), Rests);

		Screen.PressRespec();
		Screen.NativeConstruct(); // What opening the screen again runs.
		Test.TestFalse(TEXT("opening the screen again cancels it"), Screen.IsAwaitingTheSecondRespecPress());
		Test.TestTrue(TEXT("and takes its warning away"), Words(Screen.RefusalText()).IsEmpty());

		const int32 Spent = SpentIn(*Scene.State, What);
		Test.TestTrue(TEXT("CONTROL: the points are still spent"), Spent > 0);
		Test.TestEqual(TEXT("CONTROL: and no day has passed"), Run->Day(), Today);

		FSaidLines Capture;
		Test.TestFalse(TEXT("of two presses, the first asks"), Screen.PressRespec());
		Test.TestTrue(TEXT("and the second respecs"), Screen.PressRespec());
		const TArray<FString> Said = Capture.Said();
		const FString Told = Words(Screen.RefusalText());
		Test.AddInfo(FString::Printf(TEXT("RESPEC PRESSES, %s: %d point(s) spent, day %d to %d; told \"%s\"; said: %s"), Named,
									 Spent, Today, Run->Day(), *Told, *FString::Join(Said, TEXT(" | "))));

		Test.TestEqual(TEXT("every point is back"), SpentIn(*Scene.State, What), 0);
		Test.TestEqual(TEXT("the days were taken off the run"), Run->Day(), Today + 5);
		Test.TestFalse(TEXT("it waits for nothing"), Screen.IsAwaitingTheSecondRespecPress());
		Test.TestEqual(TEXT("and the button rests"), Words(Screen.RespecText()), Rests);
		Test.TestTrue(TEXT("the screen says what the days did: the dungeon resolved"),
					  Told.StartsWith(FString::Printf(TEXT("Meanwhile, days %d to %d: "), Today, Today + 5))
						  && Told.Contains(FString::Printf(TEXT("%d (%s)"), Due, *DueName)));

		const int32 ToSpend = What == ECataclysmBuildRespec::ClassPassives ? Scene.State->PassivePointsUnspent()
																		   : Scene.State->AttributePointsUnspent();
		const int32 RespecAt = Said.IndexOfByKey(
			FCataclysmPlayLoopLog::BuildRespecLine(Named, Spent, ToSpend, 5, Today, Today + 5));
		const FString Lead = FString::Printf(TEXT("for the respec, days %d to %d: "), Today, Today + 5);
		const int32 AccountAt = Said.IndexOfByPredicate([&Lead](const FString& Line) { return Line.StartsWith(Lead); });
		Test.TestTrue(TEXT("the log says the respec and what it cost"), RespecAt != INDEX_NONE);
		Test.TestTrue(TEXT("and then what its days did"), AccountAt != INDEX_NONE && AccountAt > RespecAt);
	}
}

// `using namespace` inside each test, never at file scope: a unity build concatenates this file with others.

/**
 * Each respec gives every point back and passes the lethality mode's days: 5 for Standard, 10 for Hardcore, 15 for
 * Heretic. And with the class passives back, a point in another class of the same damage type is accepted.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmRespecPriceTest,
	"Cataclysm.Respec.EachRespecGivesEveryPointBackAndPassesTheModesDays",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmRespecPriceTest::RunTest(const FString&)
{
	using namespace CataclysmRespecTest;

	const TPair<ECataclysmLethality, int32> Modes[] = {
		{ ECataclysmLethality::Standard, 5 }, // A test's: the design's death cost for each mode.
		{ ECataclysmLethality::Hardcore, 10 },
		{ ECataclysmLethality::Heretic, 15 },
	};
	for (const TPair<ECataclysmLethality, int32>& Mode : Modes)
	{
		const FRespecScene Scene = MakeScene(Mode.Key);
		ON_SCOPE_EXIT { Scene.Destroy(); };
		UCataclysmEmpireRun* Run = Scene.Run();
		FString Reason;
		if (!TestTrue(TEXT("set-up: the scene, its writer and its run"), Scene.IsUsable() && Run != nullptr)
			|| !TestTrue(TEXT("set-up: 25 class passive points"), HoldTwentyFivePassives(Scene))
			|| !TestTrue(TEXT("set-up: 12 attribute points"), Scene.State->SpendAttributePoints(Vitality, 12, Reason)))
		{
			return false;
		}

		const int32 Start = Run->Day();
		int32 PassivesBack = 0;
		int32 PassiveDays = 0;
		const bool bPassives = FCataclysmBuildRespec::Respec(Scene.State, ECataclysmBuildRespec::ClassPassives,
															 PassivesBack, PassiveDays, Reason);
		const int32 Middle = Run->Day();
		const int32 AttributesLeft = Scene.State->GetSpentAttributePoints().Total();
		int32 AttributesBack = 0;
		int32 AttributeDays = 0;
		const bool bAttributes = FCataclysmBuildRespec::Respec(Scene.State, ECataclysmBuildRespec::AttributePoints,
															   AttributesBack, AttributeDays, Reason);
		AddInfo(FString::Printf(TEXT("RESPEC PRICE, mode %d: passives %s, %d back for %d day(s); attributes %s, %d back "
									 "for %d day(s); day %d to %d to %d; \"%s\""),
								static_cast<int32>(Mode.Key), bPassives ? TEXT("done") : TEXT("refused"), PassivesBack,
								PassiveDays, bAttributes ? TEXT("done") : TEXT("refused"), AttributesBack, AttributeDays,
								Start, Middle, Run->Day(), *Reason));

		const FString Where = FString::Printf(TEXT("%d days: "), Mode.Value);
		TestTrue(*(Where + TEXT("the class passives are respecced")), bPassives);
		TestEqual(*(Where + TEXT("all 25 points come back")), PassivesBack, 25);
		TestEqual(*(Where + TEXT("none is left spent")), Scene.State->GetPassiveAllocation().Total(), 0);
		TestEqual(*(Where + TEXT("it says the mode's days")), PassiveDays, Mode.Value);
		TestEqual(*(Where + TEXT("and the run passed them")), Middle, Start + Mode.Value);
		TestEqual(*(Where + TEXT("the attribute points were left alone")), AttributesLeft, 12);
		TestTrue(*(Where + TEXT("the attribute points are respecced")), bAttributes);
		TestEqual(*(Where + TEXT("all 12 points come back")), AttributesBack, 12);
		TestEqual(*(Where + TEXT("none is left spent")), Scene.State->GetSpentAttributePoints().Total(), 0);
		TestEqual(*(Where + TEXT("it says the mode's days")), AttributeDays, Mode.Value);
		TestEqual(*(Where + TEXT("and the run passed them")), Run->Day(), Middle + Mode.Value);
		TestTrue(*(Where + TEXT("the class is free to choose again: Ravager takes a point")),
				 Scene.State->SpendPassivePoint(RavagerRoot, Reason));
	}
	return true;
}

/**
 * The points and the days are saved together. The run record is written first in the respec's frame, as the clock's own
 * write could be; each respec still starts two writes, and the slots read back the day it reached and no point spent.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmRespecSavedTest,
	"Cataclysm.Respec.TheDaysAndThePointsAreWrittenEvenWhenTheRunWasWrittenThisFrame",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmRespecSavedTest::RunTest(const FString&)
{
	using namespace CataclysmRespecTest;

	for (const ECataclysmBuildRespec What : { ECataclysmBuildRespec::ClassPassives, ECataclysmBuildRespec::AttributePoints })
	{
		const FRespecScene Scene = MakeScene(ECataclysmLethality::Standard);
		ON_SCOPE_EXIT { Scene.Destroy(); };
		FString Reason;
		if (!TestTrue(TEXT("set-up: the scene, its writer and its run"), Scene.IsUsable() && Scene.Run() != nullptr)
			|| !TestTrue(TEXT("set-up: a class passive point"), Scene.State->SpendPassivePoint(Fervour, Reason))
			|| !TestTrue(TEXT("set-up: two attribute points"), Scene.State->SpendAttributePoints(Vitality, 2, Reason)))
		{
			return false;
		}

		const bool bWrittenFirst = Scene.Writer->NoteTrigger(ECataclysmSaveTrigger::Clock)
			|| Scene.Writer->WritesStarted() > 0; // The two spends above wrote the run record in this frame already.
		const int32 Before = Scene.Writer->WritesStarted();
		int32 Back = 0;
		int32 Days = 0;
		const bool bDone = FCataclysmBuildRespec::Respec(Scene.State, What, Back, Days, Reason);
		const int32 Writes = Scene.Writer->WritesStarted() - Before;

		const UCataclysmRunSave* RunRead = ReadTheSlot<UCataclysmRunSave>(Scene.Writer->RunSlotName());
		const UCataclysmCharacterSave* CharacterRead =
			ReadTheSlot<UCataclysmCharacterSave>(Scene.Writer->CharacterSlotName());
		const bool bPassives = What == ECataclysmBuildRespec::ClassPassives;
		const FString Where = bPassives ? TEXT("class passives: ") : TEXT("attribute points: ");
		AddInfo(FString::Printf(TEXT("RESPEC SAVED, %s%s with %d write(s), day %d; the slots hold day %d, %d passive and %d "
									 "attribute point(s)"),
								*Where, bDone ? TEXT("done") : TEXT("refused"), Writes, Scene.Run()->Day(),
								RunRead ? RunRead->Day : -1, CharacterRead ? CharacterRead->PassiveAllocation.Total() : -1,
								CharacterRead ? CharacterRead->SpentAttributePoints.Total() : -1));

		TestTrue(*(Where + TEXT("CONTROL: the run record was written earlier in this frame")), bWrittenFirst);
		TestTrue(*(Where + TEXT("the respec is done")), bDone);
		TestEqual(*(Where + TEXT("two writes started, the run record's and the character record's")), Writes, 2);
		TestTrue(*(Where + TEXT("the run record on disk holds the day the respec reached")),
				 RunRead != nullptr && RunRead->Day == Scene.Run()->Day() && RunRead->Day == 5);
		TestTrue(*(Where + TEXT("the character record on disk holds none of the points given back")),
				 CharacterRead != nullptr
					 && (bPassives ? CharacterRead->PassiveAllocation.Total()
								   : CharacterRead->SpentAttributePoints.Total()) == 0);
		TestTrue(*(Where + TEXT("and the other build as it was")),
				 CharacterRead != nullptr
					 && (bPassives ? CharacterRead->SpentAttributePoints.Total() == 2
								   : CharacterRead->PassiveAllocation.Total() == 1));
	}
	return true;
}

/** Refused, changing nothing: with nothing spent, during a walk, and with no run. Done once the walk has ended. */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmRespecRefusedTest,
	"Cataclysm.Respec.WithNothingSpentInAWalkOrWithNoRunItIsRefusedAndChangesNothing",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmRespecRefusedTest::RunTest(const FString&)
{
	using namespace CataclysmRespecTest;

	const FRespecScene Scene = MakeScene(ECataclysmLethality::Standard);
	const FRespecScene NoRun = MakeScene(ECataclysmLethality::Standard, /*bWithARun*/ false);
	ON_SCOPE_EXIT
	{
		Scene.Destroy();
		NoRun.Destroy();
	};
	UCataclysmEmpireRun* Run = Scene.Run();
	if (!TestTrue(TEXT("set-up: the two scenes"), Scene.IsUsable() && NoRun.IsUsable())
		|| !TestTrue(TEXT("set-up: one with a run and one with none"), Run != nullptr && NoRun.Run() == nullptr))
	{
		return false;
	}
	const int32 Start = Run->Day();
	int32 Back = 0;
	int32 Days = 0;

	for (const ECataclysmBuildRespec What : { ECataclysmBuildRespec::ClassPassives, ECataclysmBuildRespec::AttributePoints })
	{
		const bool bPassives = What == ECataclysmBuildRespec::ClassPassives;
		const FString Where = bPassives ? TEXT("class passives: ") : TEXT("attribute points: ");
		FString Empty;
		TestFalse(*(Where + TEXT("refused with nothing spent")),
				  FCataclysmBuildRespec::Respec(Scene.State, What, Back, Days, Empty));
		TestTrue(*(Where + TEXT("saying so")), Empty.Contains(TEXT("nothing to respec")));

		for (const FRespecScene* Each : { &Scene, &NoRun })
		{
			FString Reason;
			if (!TestTrue(*(Where + TEXT("set-up: a point is spent")),
						  bPassives ? Each->State->SpendPassivePoint(Fervour, Reason)
									: Each->State->SpendAttributePoints(Vitality, 1, Reason)))
			{
				return false;
			}
		}

		Run->Clock->EnterDungeon(/*DungeonId*/ 7);
		FString Walking;
		TestFalse(*(Where + TEXT("refused during a walk")),
				  FCataclysmBuildRespec::Respec(Scene.State, What, Back, Days, Walking));
		Run->Clock->LeaveDungeon();
		TestEqual(*(Where + TEXT("saying where it is done")), Walking,
				  FString(TEXT("A respec is done in the capital, not during a walk.")));
		TestEqual(*(Where + TEXT("the point stays spent")), SpentIn(*Scene.State, What), 1);
		TestEqual(*(Where + TEXT("no day has passed")), Run->Day(), Start);

		FString Runless;
		TestFalse(*(Where + TEXT("refused with no run")),
				  FCataclysmBuildRespec::Respec(NoRun.State, What, Back, Days, Runless));
		TestTrue(*(Where + TEXT("saying no run is being played")), Runless.Contains(TEXT("no run is being played")));
		TestEqual(*(Where + TEXT("and that point stays spent")), SpentIn(*NoRun.State, What), 1);
	}

	FString Reason;
	TestTrue(TEXT("CONTROL: with the walk over the same respec is done"),
			 FCataclysmBuildRespec::Respec(Scene.State, ECataclysmBuildRespec::ClassPassives, Back, Days, Reason));
	return true;
}

/**
 * Holding a two-handed weapon in each hand, which the class passives allow, with no room in the bag for the second: the
 * respec for days and the console's free one are refused before anything changes, naming the weapon. With room, the
 * respec is done and the second weapon is in the bag.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmRespecFullBagTest,
	"Cataclysm.Respec.WithTwoTwoHandedWeaponsAndAFullBagBothRespecsAreRefused",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmRespecFullBagTest::RunTest(const FString&)
{
	using namespace CataclysmRespecTest;

	const FRespecScene Scene = MakeScene(ECataclysmLethality::Standard);
	ON_SCOPE_EXIT { Scene.Destroy(); };
	UCataclysmEquipmentComponent* Equipment = Scene.Character ? Scene.Character->GetEquipment() : nullptr;
	UCataclysmInventoryComponent* Bag = Scene.Character ? Scene.Character->GetInventory() : nullptr;
	UCataclysmEmpireRun* Run = Scene.Run();
	if (!TestTrue(TEXT("set-up: the scene, its gear, its bag and its run"),
				  Scene.IsUsable() && Equipment != nullptr && Bag != nullptr && Run != nullptr))
	{
		return false;
	}

	const auto Of = [](const TCHAR* Base)
	{
		FCataclysmItem Item;
		Item.Base = FName(Base);
		return Item;
	};
	FCataclysmPassiveAllocation WithTheOption;
	WithTheOption.SetChosenOption(BothHandsFull, 2);
	WithTheOption.Add(BothHandsFull, 1);
	Equipment->UnequipEverything();
	Scene.State->SetPassiveAllocation(WithTheOption, TArray<FName>());
	FCataclysmItem Removed;
	FCataclysmItem AlsoRemoved;
	Equipment->EquipInto(Of(TEXT("Weapon_Greatsword")), ECataclysmGearSlot::Weapon1, Removed, AlsoRemoved);
	Equipment->EquipInto(Of(TEXT("Weapon_Greataxe")), ECataclysmGearSlot::Weapon2, Removed, AlsoRemoved);
	while (!Bag->IsFull())
	{
		Bag->AddItem(Of(TEXT("Boots_Sabatons")));
	}
	const auto SecondHand = [Equipment]()
	{
		const FCataclysmItem* Item = Equipment->EquippedAt(ECataclysmGearSlot::Weapon2);
		return Item ? Item->Base : FName(NAME_None);
	};
	if (!TestEqual(TEXT("set-up: a greataxe is in the second hand"), SecondHand(), FName(TEXT("Weapon_Greataxe"))))
	{
		return false;
	}

	const int32 Start = Run->Day();
	int32 Back = 0;
	int32 Days = 0;
	FString Paid;
	FString Free;
	const bool bPaid =
		FCataclysmBuildRespec::Respec(Scene.State, ECataclysmBuildRespec::ClassPassives, Back, Days, Paid);
	const bool bFree = Scene.State->ResetPassivePoints(Free);
	AddInfo(FString::Printf(TEXT("RESPEC FULL BAG: for days %s, \"%s\"; free %s, \"%s\""),
							bPaid ? TEXT("done") : TEXT("refused"), *Paid, bFree ? TEXT("done") : TEXT("refused"), *Free));
	TestFalse(TEXT("the respec for days is refused"), bPaid);
	TestTrue(TEXT("naming the weapon to make room for"), Paid.StartsWith(TEXT("Make room in your bag for Greataxe first")));
	TestFalse(TEXT("the free one is refused"), bFree);
	TestEqual(TEXT("in the same words"), Free, Paid);
	TestEqual(TEXT("the point stays spent"), Scene.State->GetPassiveAllocation().Total(), 1);
	TestEqual(TEXT("no day has passed"), Run->Day(), Start);
	TestEqual(TEXT("and the second hand still holds the greataxe"), SecondHand(), FName(TEXT("Weapon_Greataxe")));

	Bag->RemoveItemAt(0);
	const int32 CarriedBefore = Bag->NumItems();
	TestTrue(TEXT("with room in the bag it is done"),
			 FCataclysmBuildRespec::Respec(Scene.State, ECataclysmBuildRespec::ClassPassives, Back, Days, Paid));
	TestTrue(TEXT("the second hand is empty"), SecondHand().IsNone());
	TestEqual(TEXT("and the bag holds one more item"), Bag->NumItems(), CarriedBefore + 1);
	TestEqual(TEXT("for the mode's days"), Run->Day(), Start + 5);
	return true;
}

/** The class tree screen's Respec button. `CheckTheTwoPresses` says what is checked. */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmRespecTreeScreenTest,
	"Cataclysm.Respec.TheClassTreeScreensButtonTakesTwoPressesAndAnyOtherPressCancelsIt",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmRespecTreeScreenTest::RunTest(const FString&)
{
	using namespace CataclysmRespecTest;

	const FRespecScene Scene = MakeScene(ECataclysmLethality::Standard);
	ON_SCOPE_EXIT { Scene.Destroy(); };
	UCataclysmPassiveTreeWidget* Screen = NewObject<UCataclysmPassiveTreeWidget>();
	if (!TestTrue(TEXT("set-up: the scene and the screen"), Scene.IsUsable() && Screen != nullptr))
	{
		return false;
	}
	Screen->SetPlayerStateForTests(Scene.State);
	Screen->ShowTree(TEXT("Masochist"));
	CheckTheTwoPresses(
		*this, Scene, *Screen, ECataclysmBuildRespec::ClassPassives, TEXT("class passives"),
		[Screen]() { return Screen->SpendInto(Fervour); }, [Screen]() { Screen->ShowTree(TEXT("Masochist")); });
	return true;
}

/** The character sheet's Respec button. `CheckTheTwoPresses` says what is checked. */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmRespecSheetTest,
	"Cataclysm.Respec.TheCharacterSheetsButtonTakesTwoPressesAndSpendingAPointCancelsIt",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmRespecSheetTest::RunTest(const FString&)
{
	using namespace CataclysmRespecTest;

	const FRespecScene Scene = MakeScene(ECataclysmLethality::Standard);
	ON_SCOPE_EXIT { Scene.Destroy(); };
	UCataclysmCharacterSheetWidget* Sheet = NewObject<UCataclysmCharacterSheetWidget>();
	if (!TestTrue(TEXT("set-up: the scene and the sheet"), Scene.IsUsable() && Sheet != nullptr))
	{
		return false;
	}
	Sheet->SetPlayerStateForTests(Scene.State);
	CheckTheTwoPresses(
		*this, Scene, *Sheet, ECataclysmBuildRespec::AttributePoints, TEXT("attribute points"),
		[Sheet]() { return Sheet->SpendInto(Vitality); }, [Sheet]() { Sheet->SpendInto(Vitality); });
	return true;
}

/**
 * The first press on one day of the run and the next on a later one, as when another screen passed the days between: that
 * press spends nothing and asks again, naming the timer that has come within the respec's days. The next one respecs.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmRespecDaysBetweenTest,
	"Cataclysm.Respec.DaysThatPassBetweenTheTwoPressesMakeTheButtonAskAgain",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmRespecDaysBetweenTest::RunTest(const FString&)
{
	using namespace CataclysmRespecTest;

	for (const ECataclysmBuildRespec What : { ECataclysmBuildRespec::ClassPassives, ECataclysmBuildRespec::AttributePoints })
	{
		const bool bPassives = What == ECataclysmBuildRespec::ClassPassives;
		const FString Where = bPassives ? TEXT("class passives: ") : TEXT("attribute points: ");
		const FRespecScene Scene = MakeScene(ECataclysmLethality::Standard);
		ON_SCOPE_EXIT { Scene.Destroy(); };
		UCataclysmEmpireRun* Run = Scene.Run();
		FString Reason;
		if (!TestTrue(*(Where + TEXT("set-up: the scene and its run")), Scene.IsUsable() && Run != nullptr)
			|| !TestTrue(*(Where + TEXT("set-up: a point is spent")),
						 bPassives ? Scene.State->SpendPassivePoint(Fervour, Reason)
								   : Scene.State->SpendAttributePoints(Vitality, 1, Reason)))
		{
			return false;
		}
		const int32 Due = MakeOneTimerDue(*Run);
		if (!TestTrue(*(Where + TEXT("set-up: an ordinary dungeon stands on a standing city")), Due != INDEX_NONE))
		{
			return false;
		}
		for (FCataclysmDungeonTimer& Timer : Run->Clock->Timers)
		{
			Timer.DaysUntilResolve = Timer.DungeonId == Due ? 7.0f : 60.0f; // Outside the 5 days now, inside them later.
		}
		const FString Names = FString::Printf(TEXT("dungeon %d ("), Due);

		FCataclysmRespecButton Button(What);
		FString Said;
		TestFalse(*(Where + TEXT("the first press respecs nothing")), Button.Press(Scene.State, Said));
		TestTrue(*(Where + TEXT("and waits for a second")), Button.IsAwaitingTheSecondPress());
		TestFalse(*(Where + TEXT("CONTROL: the timer due in 7 days is not named")), Said.Contains(Names));

		Run->AdvanceDays(3);
		const int32 Later = Run->Day();
		TestFalse(*(Where + TEXT("THREE DAYS LATER THE NEXT PRESS RESPECS NOTHING")), Button.Press(Scene.State, Said));
		AddInfo(FString::Printf(TEXT("RESPEC LATER, %son day %d: \"%s\""), *Where, Later, *Said));
		TestTrue(*(Where + TEXT("it waits for another")), Button.IsAwaitingTheSecondPress());
		TestTrue(*(Where + TEXT("and names the timer now within its days")), Said.Contains(Names));
		TestEqual(*(Where + TEXT("the point stays spent")), SpentIn(*Scene.State, What), 1);
		TestEqual(*(Where + TEXT("no day is spent")), Run->Day(), Later);

		TestTrue(*(Where + TEXT("CONTROL: the press after it, on the same day, respecs")), Button.Press(Scene.State, Said));
		TestEqual(*(Where + TEXT("the point is back")), SpentIn(*Scene.State, What), 0);
		TestEqual(*(Where + TEXT("for the mode's days")), Run->Day(), Later + 5);
	}
	return true;
}

/**
 * A point spent on the character sheet moves the stat it scales at once, and a respec there takes it back at once. Until
 * 2026-12-21 the sheet's spend changed no stat until a passive point, a level or a change of gear worked the stats out.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmRespecSheetMovesStatsTest,
	"Cataclysm.Respec.APointSpentOnTheCharacterSheetMovesItsStatAtOnceAndTheRespecTakesItBack",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmRespecSheetMovesStatsTest::RunTest(const FString&)
{
	using namespace CataclysmRespecTest;

	const FRespecScene Scene = MakeScene(ECataclysmLethality::Standard);
	ON_SCOPE_EXIT { Scene.Destroy(); };
	UCataclysmCharacterSheetWidget* Sheet = NewObject<UCataclysmCharacterSheetWidget>();
	if (!TestTrue(TEXT("set-up: the scene, its run and the sheet"),
				  Scene.IsUsable() && Scene.Run() != nullptr && Sheet != nullptr))
	{
		return false;
	}
	Sheet->SetPlayerStateForTests(Scene.State);

	const float Before = MaxHealthOf(*Scene.State);
	const bool bSpent = Sheet->SpendInto(Vitality);
	const float Spent = MaxHealthOf(*Scene.State);
	Sheet->PressRespec();
	const bool bRespecced = Sheet->PressRespec();
	const float After = MaxHealthOf(*Scene.State);
	AddInfo(FString::Printf(TEXT("RESPEC STATS: maximum health %.2f, %.2f with a point in Vitality, %.2f after the respec"),
							Before, Spent, After));
	TestTrue(TEXT("set-up: the character has maximum health"), Before > 0.0f);
	TestTrue(TEXT("the point is spent"), bSpent);
	TestTrue(TEXT("AND MAXIMUM HEALTH IS HIGHER AT ONCE"), Spent > Before);
	TestTrue(TEXT("the respec is done"), bRespecced);
	TestEqual(TEXT("and maximum health is what it was"), After, Before, 0.01f);
	return true;
}

/** Both screens' assets hold the button and its label. Fails until `tools/generate_interface_assets.py` has remade them. */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmRespecAssetsTest,
	"Cataclysm.Respec.BothScreensAssetsHoldTheRespecButton",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmRespecAssetsTest::RunTest(const FString&)
{
	for (const TCHAR* Path : { TEXT("/Game/Interface/WBP_PassiveTree.WBP_PassiveTree_C"),
							   TEXT("/Game/Interface/WBP_CharacterSheet.WBP_CharacterSheet_C") })
	{
		const UWidgetBlueprintGeneratedClass* Generated =
			Cast<UWidgetBlueprintGeneratedClass>(LoadClass<UUserWidget>(nullptr, Path));
		const UWidgetTree* Tree = Generated ? Generated->GetWidgetTreeArchetype() : nullptr;
		if (!TestNotNull(*FString::Printf(TEXT("%s loads with a widget tree"), Path), Tree))
		{
			continue;
		}
		TestTrue(*FString::Printf(TEXT("%s holds RespecButton, a button"), Path),
				 Cast<UButton>(Tree->FindWidget(TEXT("RespecButton"))) != nullptr);
		TestTrue(*FString::Printf(TEXT("%s holds RespecLabel, a text block"), Path),
				 Cast<UTextBlock>(Tree->FindWidget(TEXT("RespecLabel"))) != nullptr);
	}
	return true;
}

#endif // WITH_AUTOMATION_TESTS
