// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#include "Blueprint/UserWidget.h"

#if WITH_AUTOMATION_TESTS

#include "Character/CataclysmPlayerCharacter.h"
#include "DayClock/CataclysmDayClock.h"
#include "Empire/CataclysmEmpireMap.h"
#include "Empire/CataclysmEmpireRun.h"
#include "Empire/CataclysmSurge.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Interface/CataclysmEmpireMapLayout.h"
#include "Interface/CataclysmEmpireMapWidget.h"
#include "Interface/CataclysmCraftActionRow.h"
#include "Interface/CataclysmCraftLine.h"
#include "Interface/CataclysmCraftingLook.h"
#include "Interface/CataclysmForgeLayout.h"
#include "Interface/CataclysmForgeWidget.h"
#include "Items/CataclysmEquipmentComponent.h"
#include "Items/CataclysmDropRoll.h"
#include "Items/CataclysmDroppedItem.h"
#include "Items/CataclysmForge.h"
#include "Items/CataclysmInventoryComponent.h"
#include "Misc/ScopeExit.h"
#include "Player/CataclysmForgeCraft.h"
#include "Player/CataclysmGameInstance.h"
#include "Player/CataclysmPlayerState.h"
#include "Save/CataclysmSavePartition.h"
#include "Tests/CataclysmTestWorld.h"
#include "Tests/CataclysmTestRun.h"

/**
 * The Cataclysmic Forge's screen and the empire map's "Forge" button: the owner's ruling of 2026-11-19 and the
 * coordinating session's rulings g and h. The screen is made with no Blueprint, as every screen test here is: the
 * automation command passes `-nullrhi`, so the lists and lines are read off the widget's own state.
 */
namespace CataclysmForgeScreenTest
{
	struct FScreenScene
	{
		UWorld* World = nullptr;
		UCataclysmGameInstance* Instance = nullptr;
		ACataclysmPlayerCharacter* Character = nullptr;
		UCataclysmEmpireRun* Run = nullptr;

		bool IsUsable() const
		{
			return World && Instance && Character && Character->GetInventory() && Character->GetEquipment() && Run
				&& Run->Clock;
		}
	};

	FCataclysmItem PlainOf(const TCHAR* Base, int32 GearLevel, float Residue)
	{
		FCataclysmItem Item;
		Item.Base = FName(Base);
		Item.GearLevel = GearLevel;
		Item.Residue = Residue;
		return Item;
	}

	/** A world with this project's game instance, a possessed player and a run; nothing carried and nothing worn. */
	FScreenScene MakeScene()
	{
		FScreenScene Out;
		Out.World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Out.World)
		{
			return Out;
		}
		Out.Instance = NewObject<UCataclysmGameInstance>();
		Out.World->SetGameInstance(Out.Instance);

		ACataclysmPlayerState* State = Out.World->SpawnActor<ACataclysmPlayerState>();
		APlayerController* Controller = Out.World->SpawnActor<APlayerController>();
		Out.Character = Out.World->SpawnActor<ACataclysmPlayerCharacter>(FVector::ZeroVector, FRotator::ZeroRotator);
		if (State && Controller && Out.Character)
		{
			Controller->SetPlayerState(State);
			Controller->Possess(Out.Character);
			FCataclysmCharacterPartition Partition;
			Partition.Lethality = ECataclysmLethality::Standard;
			Partition.Population = ECataclysmPopulation::Offline;
			// SOLO SELF-FOUND, WITH GOLD OF ITS OWN, so every craft can pay (#2830) and no account record is written.
			Partition.bSoloSelfFound = true;
			State->SetIdentity(TEXT("Smith"), Partition);
			State->SetOwnGold(1000000);
		}

		Out.Run = NewObject<UCataclysmEmpireRun>(Out.Instance);
		const CataclysmTestRun::FBuiltAsWritten BuiltAsWritten1; // Issue #2928: the Cataclysms this run faces are named.
		Out.Run->Begin(/* InSeed */ 2766, ECataclysmSurgeMode::Static, /* LethalityRung */ 0);
		Out.Instance->EmpireRun = Out.Run;

		if (Out.Character && Out.Character->GetInventory() && Out.Character->GetEquipment())
		{
			Out.Character->GetInventory()->RemoveEverything();
			Out.Character->GetEquipment()->RestoreWornGear({});
		}
		return Out;
	}

	UCataclysmForgeWidget* MakeScreen(const FScreenScene& Scene)
	{
		UCataclysmForgeWidget* Screen = NewObject<UCataclysmForgeWidget>();
		if (Screen)
		{
			Screen->SetWorldContextForTests(Scene.World);
			Screen->RefreshDisplay();
		}
		return Screen;
	}
}

/**
 * The screen lists what is worn, in gear slot order, then what is carried, in cell order, each by the slot or the bag
 * and the name the player sees; the stones held, every level that has any; and a Combine for each of those levels
 * below +10. A material's cell is not a piece. Prints "LISTED".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmForgeScreenListTest,
	"Cataclysm.ForgeScreen.TheScreenListsWornThenCarriedPiecesAndTheStonesHeld",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmForgeScreenListTest::RunTest(const FString&)
{
	using namespace CataclysmForgeScreenTest;

	FScreenScene Scene = MakeScene();
	if (!TestTrue(TEXT("set-up: the scene was built"), Scene.IsUsable()))
	{
		if (Scene.World)
		{
			Scene.World->DestroyWorld(false);
		}
		return false;
	}
	ON_SCOPE_EXIT { Scene.World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	FCataclysmItem First;
	FCataclysmItem Second;
	ECataclysmGearSlot Went = ECataclysmGearSlot::Count;
	Scene.Character->GetEquipment()->Equip(PlainOf(TEXT("Weapon_Greataxe"), 0, 40.0f), First, Second, Went);
	Scene.Character->GetEquipment()->Equip(PlainOf(TEXT("Head_Helm"), 2, 60.0f), First, Second, Went);
	UCataclysmInventoryComponent* Bag = Scene.Character->GetInventory();
	Bag->AddMaterial(UCataclysmForge::StoneFor(1), 16);
	Bag->AddItem(PlainOf(TEXT("Gloves_Handwraps"), 0, 50.0f));
	Bag->AddMaterial(UCataclysmForge::StoneFor(3), 5);

	UCataclysmForgeWidget* Screen = MakeScreen(Scene);
	if (!TestNotNull(TEXT("set-up: the screen"), Screen))
	{
		return false;
	}

	TArray<FString> Labels;
	for (const FCataclysmForgeEntry& Entry : Screen->Entries())
	{
		Labels.Add(Entry.Label);
	}
	AddInfo(FString::Printf(TEXT("LISTED: %s; %s"), *FString::Join(Labels, TEXT(" | ")), *Screen->StonesText()));

	const TArray<FString> Expected = {
		FString::Printf(TEXT("Worn, %s: Helm +2"), *UCataclysmGearSlots::DisplayName(ECataclysmGearSlot::Head)),
		FString::Printf(TEXT("Worn, %s: Greataxe +0"), *UCataclysmGearSlots::DisplayName(ECataclysmGearSlot::Weapon1)),
		FString(TEXT("Carried: Handwraps +0")),
	};
	TestEqual(TEXT("worn in slot order, then carried, by the names the player sees"), Labels, Expected);
	TestEqual(TEXT("the stones held"), Screen->StonesText(), FString(TEXT("Upgrade stones held: +1 x16, +3 x5")));
	TestEqual(TEXT("a combine for each level held"), Screen->CombineLevels(), TArray<int32>{1, 3});
	TestFalse(TEXT("nothing is chosen yet"), Screen->HasChosen());
	return true;
}

/**
 * An upgrade takes two presses: the first says what it costs and changes nothing, another press cancels it, and two
 * presses in a row raise the piece and say what it cost. During a walk the first press says the walk refusal and asks
 * for no second. Prints "TWO PRESSES".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmForgeScreenTwoPressesTest,
	"Cataclysm.ForgeScreen.AnUpgradeTakesTwoPressesAndAnyOtherPressCancels",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmForgeScreenTwoPressesTest::RunTest(const FString&)
{
	using namespace CataclysmForgeScreenTest;

	FScreenScene Scene = MakeScene();
	if (!TestTrue(TEXT("set-up: the scene was built"), Scene.IsUsable()))
	{
		if (Scene.World)
		{
			Scene.World->DestroyWorld(false);
		}
		return false;
	}
	ON_SCOPE_EXIT { Scene.World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	UCataclysmInventoryComponent* Bag = Scene.Character->GetInventory();
	const int32 Gloves = Bag->AddItem(PlainOf(TEXT("Gloves_Handwraps"), 0, 50.0f));
	const int32 Boots = Bag->AddItem(PlainOf(TEXT("Boots_Treads"), 0, 50.0f));
	Bag->AddMaterial(UCataclysmForge::StoneFor(1), 4);
	const FName GlovesButton = UCataclysmForgeLayout::ButtonNameFor(FCataclysmForgeTarget::Carried(Gloves));
	const FName BootsButton = UCataclysmForgeLayout::ButtonNameFor(FCataclysmForgeTarget::Carried(Boots));

	UCataclysmForgeWidget* Screen = MakeScreen(Scene);
	if (!TestNotNull(TEXT("set-up: the screen"), Screen))
	{
		return false;
	}

	// THE FIRST PRESS ASKS AND CHANGES NOTHING.
	Screen->ClickPieceForTests(GlovesButton);
	TestTrue(TEXT("the gloves are chosen"), Screen->HasChosen());
	TestEqual(TEXT("the button says where to"), Screen->UpgradeText(), FString(TEXT("Upgrade to +1")));
	Screen->ClickUpgradeForTests();
	const FString Asked = Screen->MessageText();
	TestTrue(TEXT("the first press says what it costs"), Asked.StartsWith(TEXT("Press again to upgrade to +1")));
	TestEqual(TEXT("and changes nothing"), Bag->ItemAt(Gloves)->GearLevel, 0);

	// ANOTHER PRESS CANCELS IT: choosing the boots, then the gloves again, needs two presses again.
	Screen->ClickPieceForTests(BootsButton);
	Screen->ClickPieceForTests(GlovesButton);
	Screen->ClickUpgradeForTests();
	TestEqual(TEXT("after another press the next is a first press again"), Bag->ItemAt(Gloves)->GearLevel, 0);

	// TWO IN A ROW RAISE IT.
	const int32 DayBefore = Scene.Run->Day();
	Screen->ClickUpgradeForTests();
	const FString Done = Screen->MessageText();
	TestEqual(TEXT("two presses in a row raise the gloves"), Bag->ItemAt(Gloves)->GearLevel, 1);
	// THEN WHAT ITS DAY DID, when it did anything (#2857): this scene's board starts empty, and an empty board can bring
	// a surge. `Cataclysm.ForgeScreen.TheFirstPressNamesTheTimersItsDaysRunOutAndTheSecondWhatTheyDid` holds those words.
	const FString Account = UCataclysmGameInstance::CapitalDaysAccountIn(Scene.World);
	TestEqual(TEXT("and say what it cost"), Done,
			  FString(TEXT("Raised to +1. It cost 500 gold and 1 day of the run."))
				  + (Account.IsEmpty() ? FString() : TEXT(" ") + Account));
	TestEqual(TEXT("a day passed"), Scene.Run->Day(), DayBefore + 1);
	TestTrue(TEXT("the detail now reads +1"), Screen->DetailText().Contains(TEXT(", +1, residue 75.")));

	// DURING A WALK THE FIRST PRESS SAYS THE REFUSAL AND ASKS FOR NO SECOND.
	Scene.Run->Clock->EnterDungeon(/*DungeonId*/ 7);
	Screen->ClickPieceForTests(BootsButton);
	Screen->ClickUpgradeForTests();
	const FString InTheWalk = Screen->MessageText();
	Screen->ClickUpgradeForTests();
	TestEqual(TEXT("during a walk the press says the walk refusal"), InTheWalk,
			  FString(UCataclysmForgeCraft::WalkRefusal));
	TestEqual(TEXT("and a second press raises nothing"), Bag->ItemAt(Boots)->GearLevel, 0);
	AddInfo(FString::Printf(TEXT("TWO PRESSES: asked '%s'; done '%s'; in a walk '%s'"), *Asked, *Done, *InTheWalk));
	return true;
}

namespace CataclysmForgeScreenTest
{
	/**
	 * The run's opening wave fired, ONE ORDINARY DUNGEON on a standing city -- not a bonus dungeon, and not a Void
	 * dungeon, whose hit takes no defence -- set to run out after `Days` days, and every other timer pushed to 60. The
	 * dungeon, or INDEX_NONE when the wave stood none. Issue #2857.
	 */
	int32 ScreenDungeonDueIn(UCataclysmEmpireRun& Run, float Days)
	{
		Run.FireOpeningSurge();
		int32 Due = INDEX_NONE;
		for (const FCataclysmDungeon& Dungeon : Run.Dungeons)
		{
			const FCataclysmCity* City = Run.Map != nullptr ? Run.Map->Find(Dungeon.CityId) : nullptr;
			if (Dungeon.Type == ECataclysmDungeonType::Basic && !Dungeon.bBonus && !Dungeon.AddsVoidStacks()
				&& City != nullptr && !City->bFallen)
			{
				Due = Dungeon.DungeonId;
				break;
			}
		}
		if (Due != INDEX_NONE && Run.Clock != nullptr)
		{
			for (FCataclysmDungeonTimer& Timer : Run.Clock->Timers)
			{
				Timer.DaysUntilResolve = Timer.DungeonId == Due ? Days : 60.0f;
			}
		}
		return Due;
	}
}

/**
 * Issue #2857, the owner's ruling of 2026-11-22. Before an upgrade, the first press says which dungeons' timers run out
 * within the days it costs, the city each would hit and the day; an upgrade that ends before any timer asks the plain
 * question. The press that does it then says what its days did: the dungeon resolved and the city it hit. One ordinary
 * dungeon is due in three days and every other timer in 60; the gloves' upgrade costs one day and the boots', carrying
 * 250 residue, three. Prints "FORGE TIMERS".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmForgeScreenTimersTest,
	"Cataclysm.ForgeScreen.TheFirstPressNamesTheTimersItsDaysRunOutAndTheSecondWhatTheyDid",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmForgeScreenTimersTest::RunTest(const FString&)
{
	using namespace CataclysmForgeScreenTest;

	FScreenScene Scene = MakeScene();
	if (!TestTrue(TEXT("set-up: the scene was built"), Scene.IsUsable()))
	{
		if (Scene.World)
		{
			Scene.World->DestroyWorld(false);
		}
		return false;
	}
	ON_SCOPE_EXIT { Scene.World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	const int32 Due = ScreenDungeonDueIn(*Scene.Run, 2.0f);
	const FCataclysmDungeon* Dungeon = Due != INDEX_NONE ? Scene.Run->FindDungeon(Due) : nullptr;
	const FCataclysmCity* City = Dungeon != nullptr ? Scene.Run->Map->Find(Dungeon->CityId) : nullptr;
	if (!TestNotNull(TEXT("set-up: the opening wave stood an ordinary dungeon on a standing city"), City))
	{
		return false;
	}
	const FString DueName = Scene.Run->NameOfDungeon(Due);
	const FString CityName = City->Name;
	const int32 Today = Scene.Run->Day();

	UCataclysmInventoryComponent* Bag = Scene.Character->GetInventory();
	const int32 Gloves = Bag->AddItem(PlainOf(TEXT("Gloves_Handwraps"), 0, 0.0f));
	// THE BOOTS AT 750 RESIDUE: a level day and seven penalty days, eight forge days, two days of the run (2026-12-20).
	const int32 Boots = Bag->AddItem(PlainOf(TEXT("Boots_Treads"), 0, 750.0f));
	Bag->AddMaterial(UCataclysmForge::StoneFor(1), 4);
	UCataclysmForgeWidget* Screen = MakeScreen(Scene);
	if (!TestNotNull(TEXT("set-up: the screen"), Screen))
	{
		return false;
	}

	// AN UPGRADE THAT ENDS BEFORE ANY TIMER: one day, and the plain question.
	Screen->ClickPieceForTests(UCataclysmForgeLayout::ButtonNameFor(FCataclysmForgeTarget::Carried(Gloves)));
	Screen->ClickUpgradeForTests();
	const FString Short = Screen->MessageText();
	const FCataclysmForgeUpgrade ShortPlan = UCataclysmForgeCraft::PlanFor(Scene.World, FCataclysmForgeTarget::Carried(Gloves));

	// AN UPGRADE WHOSE TWO DAYS RUN THE DUNGEON'S TIMER OUT: the question names it.
	Screen->ClickPieceForTests(UCataclysmForgeLayout::ButtonNameFor(FCataclysmForgeTarget::Carried(Boots)));
	Screen->ClickUpgradeForTests();
	const FString Warned = Screen->MessageText();
	const int32 DayAfterAsking = Scene.Run->Day();

	// AND THE PRESS THAT DOES IT SAYS WHAT THE DAYS DID.
	Screen->ClickUpgradeForTests();
	const FString Done = Screen->MessageText();

	const FString Warning = FString::Printf(TEXT(" Within 2 days, 1 dungeon's timer runs out: dungeon %d (%s) hits %s on day %d."),
											Due, *DueName, *CityName, Today + 2);
	AddInfo(FString::Printf(TEXT("FORGE TIMERS: dungeon %d (%s) due in 2 on %s; one day: '%s'; two days: '%s'; done: '%s'"),
							Due, *DueName, *CityName, *Short, *Warned, *Done));

	TestEqual(TEXT("set-up: the gloves' upgrade costs one day"), ShortPlan.Days, 1);
	TestEqual(TEXT("an upgrade that ends before any timer asks the plain question, naming no dungeon"), Short,
			  UCataclysmForge::UpgradeQuestion(ShortPlan));
	TestTrue(TEXT("an upgrade whose days run a timer out asks the question"),
			 Warned.StartsWith(TEXT("Press again to upgrade to +1")));
	TestTrue(TEXT("and ends naming the dungeon, the city it hits and the day"), Warned.EndsWith(Warning));
	TestEqual(TEXT("asking passes no day"), DayAfterAsking, Today);
	TestEqual(TEXT("the second press raises the boots"), Bag->ItemAt(Boots)->GearLevel, 1);
	TestTrue(TEXT("and says what it cost"), Done.StartsWith(TEXT("Raised to +1. It cost ")));
	TestTrue(TEXT("then what the days did: the dungeon resolved, by its number and name, which only that part says"),
			 Done.Contains(FString::Printf(TEXT(" Meanwhile, days %d to %d: dungeons resolved: "), Today, Today + 2))
				 && Done.Contains(FString::Printf(TEXT("%d (%s)"), Due, *DueName)));
	TestTrue(TEXT("and the city it hit"), Done.Contains(FString::Printf(TEXT("%s lost "), *CityName)));
	TestNull(TEXT("CONTROL: the dungeon is gone from the run"), Scene.Run->FindDungeon(Due));
	return true;
}

/**
 * The map's "Forge" button is one city in size and sits under the empire upgrade tree's, against the right margin, as
 * the boss dungeon's Walk box sits under its marker: inside the panel, and covering no city, the marker, the Walk box
 * or the tree's button, on the panels the tree button's test uses. Prints "FORGE BUTTON".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmForgeScreenMapButtonPlaceTest,
	"Cataclysm.ForgeScreen.TheMapButtonSitsUnderTheTreeButton",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmForgeScreenMapButtonPlaceTest::RunTest(const FString&)
{
	// AT A SCALE OF ONE ON A 1600 BY 900 PANEL: one city, 172 by 48, its centre 24 + 86 in from the right and 24 + 48 + 4
	// + 24 down.
	const FVector2D AtOne = UCataclysmEmpireMapLayout::ForgeButtonPosition(1.0f, FVector2D(1600.0, 900.0));
	const FVector2D SizeAtOne = UCataclysmEmpireMapLayout::ForgeButtonSize(1.0f);
	TestEqual(TEXT("at a scale of one it is one city wide"), SizeAtOne.X, UCataclysmEmpireMapLayout::CitySize(1.0f).X,
			  0.01);
	TestEqual(TEXT("and one line high"), SizeAtOne.Y, 48.0, 0.01);
	TestEqual(TEXT("its centre is a margin and half its width from the right"), AtOne.X,
			  1600.0 - UCataclysmEmpireMapLayout::FitMarginPx - SizeAtOne.X * 0.5, 0.01);
	TestEqual(TEXT("and under the tree's button, a gap below it"), AtOne.Y,
			  UCataclysmEmpireMapLayout::FitMarginPx + UCataclysmEmpireMapLayout::EmpireTreeButtonSize(1.0f).Y
				  + UCataclysmEmpireMapLayout::CataclysmDungeonWalkGapPx + SizeAtOne.Y * 0.5,
			  0.01);

	UCataclysmEmpireMap* Map = NewObject<UCataclysmEmpireMap>();
	Map->Build();

	const FVector2D Panels[] = {
		UCataclysmEmpireMapLayout::DiamondSize()
			+ FVector2D(2.0 * UCataclysmEmpireMapLayout::FitMarginPx, 2.0 * UCataclysmEmpireMapLayout::FitMarginPx),
		FVector2D(1600.0, 900.0),
		FVector2D(700.0, 1200.0),
		FVector2D(1852.0, 528.0),
	};

	auto Clear = [](const FVector2D& AtA, const FVector2D& SizeA, const FVector2D& AtB, const FVector2D& SizeB)
	{
		const FVector2D Gap = (AtA - AtB).GetAbs();
		return Gap.X >= (SizeA.X + SizeB.X) * 0.5 - 0.01 || Gap.Y >= (SizeA.Y + SizeB.Y) * 0.5 - 0.01;
	};

	int32 Checked = 0;
	for (const FVector2D& Panel : Panels)
	{
		const float Scale = UCataclysmEmpireMapLayout::ScaleToFit(Panel);
		const FVector2D Box = UCataclysmEmpireMapLayout::CitySize(Scale);
		const FVector2D Button = UCataclysmEmpireMapLayout::ForgeButtonSize(Scale);
		const FVector2D At = UCataclysmEmpireMapLayout::ForgeButtonPosition(Scale, Panel);

		TestTrue(FString::Printf(TEXT("on a %.0f by %.0f panel the button is inside the panel"), Panel.X, Panel.Y),
				 At.X - Button.X * 0.5 >= -0.01 && At.Y - Button.Y * 0.5 >= -0.01
					 && At.X + Button.X * 0.5 <= Panel.X + 0.01 && At.Y + Button.Y * 0.5 <= Panel.Y + 0.01);

		for (const FCataclysmCity& City : Map->Cities)
		{
			TestTrue(FString::Printf(TEXT("on a %.0f by %.0f panel the button covers no part of %s"), Panel.X, Panel.Y,
									 *City.Name),
					 Clear(UCataclysmEmpireMapLayout::PositionFor(City.R, City.C, Scale, Panel), Box, At, Button));
			++Checked;
		}

		TestTrue(FString::Printf(TEXT("on a %.0f by %.0f panel it covers no part of the boss marker"), Panel.X, Panel.Y),
				 Clear(UCataclysmEmpireMapLayout::CataclysmDungeonMarkerPosition(Scale),
					   UCataclysmEmpireMapLayout::CataclysmDungeonMarkerSize(Scale), At, Button));
		TestTrue(FString::Printf(TEXT("on a %.0f by %.0f panel nor of the Walk box"), Panel.X, Panel.Y),
				 Clear(UCataclysmEmpireMapLayout::CataclysmDungeonWalkPosition(Scale),
					   UCataclysmEmpireMapLayout::CataclysmDungeonWalkSize(Scale), At, Button));
		TestTrue(FString::Printf(TEXT("on a %.0f by %.0f panel nor of the tree's button"), Panel.X, Panel.Y),
				 Clear(UCataclysmEmpireMapLayout::EmpireTreeButtonPosition(Scale, Panel),
					   UCataclysmEmpireMapLayout::EmpireTreeButtonSize(Scale), At, Button));
	}
	AddInfo(FString::Printf(TEXT("FORGE BUTTON: %d city placements checked against the button"), Checked));
	TestEqual(TEXT("twenty-five cities on each of four panels"), Checked, 100);
	return true;
}

/**
 * A press of the map's "Forge" button asks for the forge's screen -- counted, because a headless test has no player
 * controller to open it -- and is no city's press and no tree's. Its words are "Forge". Prints "FORGE BUTTON PRESS".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmForgeScreenMapButtonPressTest,
	"Cataclysm.ForgeScreen.TheMapButtonAsksForTheForgeAndIsNoCity",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmForgeScreenMapButtonPressTest::RunTest(const FString&)
{
	TestEqual(TEXT("the button's words"), UCataclysmEmpireMapLayout::ForgeButtonText(), FString(TEXT("Forge")));

	UCataclysmEmpireMapWidget* Screen = NewObject<UCataclysmEmpireMapWidget>();
	UCataclysmEmpireRun* Run = NewObject<UCataclysmEmpireRun>();
	if (!TestNotNull(TEXT("set-up: the map screen was created"), Screen)
		|| !TestNotNull(TEXT("set-up: and a run"), Run))
	{
		return false;
	}
	const CataclysmTestRun::FBuiltAsWritten BuiltAsWritten2; // Issue #2928: the Cataclysms this run faces are named.
	Run->Begin(3);
	Screen->SetRunForTests(Run);

	const int32 Before = Screen->ForgeRequestCount();
	Screen->ClickForgeForTests();
	const int32 AfterTheButton = Screen->ForgeRequestCount();
	const int32 TreeAfterTheButton = Screen->EmpireTreeRequestCount();
	const int32 CityAfterTheButton = Screen->LastClickedCityId();
	Screen->ClickCityForTests(0);
	const int32 AfterACity = Screen->ForgeRequestCount();

	AddInfo(FString::Printf(TEXT("FORGE BUTTON PRESS: requests %d, then %d after the button (tree %d, city %d), %d after "
								 "city 0"),
							Before, AfterTheButton, TreeAfterTheButton, CityAfterTheButton, AfterACity));
	TestEqual(TEXT("no request before the button is pressed"), Before, 0);
	TestEqual(TEXT("one when it is"), AfterTheButton, 1);
	TestEqual(TEXT("and no tree was asked for"), TreeAfterTheButton, 0);
	TestEqual(TEXT("and no city was clicked"), CityAfterTheButton, static_cast<int32>(INDEX_NONE));
	TestEqual(TEXT("a city's press asks for no forge"), AfterACity, 1);
	return true;
}

namespace CataclysmForgeScreenTest
{
	/** The action rows the screen shows now: neither a heading nor a greyed reason. Crafting slice 1. */
	TArray<FName> ActionRowsShown(const UCataclysmForgeWidget& Screen)
	{
		TArray<FName> Out;
		for (const FCataclysmCraftRow& Row : Screen.RowsShown())
		{
			if (!Row.bHeading && Row.bAvailable)
			{
				Out.Add(Row.ButtonName);
			}
		}
		return Out;
	}

	/** The action rows a tab shows on its opening view. */
	TArray<FName> ActionRowsOn(UCataclysmForgeWidget& Screen, ECataclysmCraftTab Tab)
	{
		Screen.SelectTabForTests(Tab);
		return ActionRowsShown(Screen);
	}

	/** Every action the screen offers for the piece chosen, from its lists, as before tabs existed. */
	TArray<FName> EveryActionOffered(const UCataclysmForgeWidget& Screen)
	{
		TArray<FName> Out;
		if (Screen.HasChosen())
		{
			Out.Add(UCataclysmForgeLayout::UpgradeButtonName());
		}
		for (const auto& Each : Screen.SocketActionsShown()) { Out.Add(Each.ButtonName); }
		for (const auto& Each : Screen.SocketWorkActionsShown()) { Out.Add(Each.ButtonName); }
		for (const auto& Each : Screen.AffixActionsShown()) { Out.Add(Each.ButtonName); }
		for (const auto& Each : Screen.AffixChangeActionsShown()) { Out.Add(Each.ButtonName); }
		for (const auto& Each : Screen.DamageTypeActionsShown()) { Out.Add(Each.ButtonName); }
		// EVERY BASE THE PIECE CAN BECOME (Change Base, 2026-12-30); the one it has is a line of words, no action.
		for (const auto& Each : Screen.BaseActionsShown())
		{
			if (!Each.bToday)
			{
				Out.Add(Each.ButtonName);
			}
		}
		for (const auto& Each : Screen.EnchantmentActionsShown()) { Out.Add(Each.ButtonName); }
		for (const auto& Each : Screen.OptionActionsShown()) { Out.Add(Each.ButtonName); }
		for (const auto& Each : Screen.DismantleActionsShown()) { Out.Add(Each.ButtonName); }
		for (const int32 Level : Screen.CombineLevels()) { Out.Add(UCataclysmForgeLayout::CombineButtonNameFor(Level)); }
		for (const auto& Each : Screen.GemCombinesShown()) { Out.Add(Each.ButtonName); }
		return Out;
	}
}

/**
 * Crafting slice 1, issue #2919: the tabs between them show every action the screen offers, each on exactly one
 * tab, and the tab the mocks put it on -- the upgrade and the affixes on the Forge, the combines on the Jeweler. A
 * carried helm with two affixes, and upgrade stones to combine. Prints "TABS".
 *
 * THE PROGRESSIVE VIEWS (the owner, 2026-12-18): an affix's reroll, perfect, raise and shift are no longer on the Forge
 * tab's opening view but on the view of that affix, which pressing it on the card opens; so the views are counted with
 * the tabs, each affix's once, and every action is still in exactly one place. The residue options an affix's view
 * repeats under "RESIDUE OPTION" are the opening view's own rows by design and are not counted again (none is held
 * here).
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmForgeScreenTabsHoldEveryActionOnceTest,
	"Cataclysm.ForgeScreen.TheTabsShowEveryActionOnceAndWhereTheMocksPutIt",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmForgeScreenTabsHoldEveryActionOnceTest::RunTest(const FString&)
{
	using namespace CataclysmForgeScreenTest;

	FScreenScene Scene = MakeScene();
	if (!TestTrue(TEXT("set-up: the scene was built"), Scene.IsUsable()))
	{
		if (Scene.World)
		{
			Scene.World->DestroyWorld(false);
		}
		return false;
	}
	ON_SCOPE_EXIT { Scene.World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	UCataclysmInventoryComponent* Bag = Scene.Character->GetInventory();
	// THE AFFIX TESTS' HELM: flat evasion at tier 2 and flat armour at tier 4.
	FCataclysmItem Helm = PlainOf(TEXT("Head_Helm"), 3, 40.0f);
	for (const TPair<const TCHAR*, int32>& Each :
		 {TPair<const TCHAR*, int32>(TEXT("Stat_Flat_evasion"), 2), TPair<const TCHAR*, int32>(TEXT("Stat_Flat_armor"), 4)})
	{
		FCataclysmRolledAffix Affix;
		Affix.Affix = FName(Each.Key);
		Affix.Tier = Each.Value;
		Affix.Roll = 0.5f;
		Helm.Affixes.Add(Affix);
	}
	const int32 Cell = Bag->AddItem(Helm);
	Bag->AddMaterial(UCataclysmForge::StoneFor(1), 4);

	UCataclysmForgeWidget* Screen = MakeScreen(Scene);
	if (!TestNotNull(TEXT("set-up: the screen"), Screen))
	{
		return false;
	}
	TestEqual(TEXT("the Forge tab is shown first"), Screen->Tab(), ECataclysmCraftTab::Forge);
	Screen->ClickPieceForTests(UCataclysmForgeLayout::ButtonNameFor(FCataclysmForgeTarget::Carried(Cell)));

	const TArray<FName> Offered = EveryActionOffered(*Screen);
	TestTrue(TEXT("set-up: the helm offers affix crafts"), Screen->AffixActionsShown().Num() > 0);
	TestTrue(TEXT("set-up: the stones offer a combine"), Screen->CombineLevels().Num() > 0);

	TMap<FName, ECataclysmCraftTab> TabOfAction;
	int32 Shown = 0;
	const auto Count = [this, &TabOfAction, &Shown](const TArray<FName>& Names, ECataclysmCraftTab Tab)
	{
		for (const FName Name : Names)
		{
			if (Name == UCataclysmForgeLayout::StabilizerButtonName() || Name == UCataclysmForgeLayout::ShardsButtonName())
			{
				if (TabOfAction.Contains(Name))
				{
					continue;
				}
			}
			++Shown;
			TestFalse(FString::Printf(TEXT("%s is in one place only"), *Name.ToString()), TabOfAction.Contains(Name));
			TabOfAction.Add(Name, Tab);
		}
	};
	for (const ECataclysmCraftTab Tab : UCataclysmForgeLayout::CraftTabs())
	{
		Count(ActionRowsOn(*Screen, Tab), Tab);
	}
	// EACH AFFIX'S VIEW ON THE FORGE TAB, opened by pressing the affix on the card.
	Screen->SelectTabForTests(ECataclysmCraftTab::Forge);
	const TArray<FName> Opening = ActionRowsShown(*Screen);
	for (const FCataclysmForgeAffixAction& Action : Screen->AffixActionsShown())
	{
		TestFalse(FString::Printf(TEXT("%s is not on the opening view"), *Action.ButtonName.ToString()),
				  Opening.Contains(Action.ButtonName));
	}
	for (int32 Affix = 0; Affix < Helm.Affixes.Num(); ++Affix)
	{
		Screen->ClickCardRowForTests(UCataclysmForgeLayout::CardAffixButtonNameFor(Affix));
		TestEqual(FString::Printf(TEXT("affix %d is selected"), Affix), Screen->SelectedAffixForTests(), Affix);
		Count(ActionRowsShown(*Screen), ECataclysmCraftTab::Forge);
	}
	Screen->ClickActionForTests(UCataclysmForgeLayout::ViewBackButtonName());
	TestEqual(TEXT("the tabs show as many actions as the screen offers"), Shown, Offered.Num());
	for (const FName Name : Offered)
	{
		TestTrue(FString::Printf(TEXT("%s is on a tab"), *Name.ToString()), TabOfAction.Contains(Name));
	}
	const ECataclysmCraftTab* UpgradeTab = TabOfAction.Find(UCataclysmForgeLayout::UpgradeButtonName());
	TestTrue(TEXT("the upgrade is on the Forge"), UpgradeTab && *UpgradeTab == ECataclysmCraftTab::Forge);
	const ECataclysmCraftTab* AffixTab = TabOfAction.Find(Screen->AffixActionsShown()[0].ButtonName);
	TestTrue(TEXT("an affix craft is on the Forge"), AffixTab && *AffixTab == ECataclysmCraftTab::Forge);
	const ECataclysmCraftTab* CombineTab =
		TabOfAction.Find(UCataclysmForgeLayout::CombineButtonNameFor(Screen->CombineLevels()[0]));
	TestTrue(TEXT("a combine is on the Jeweler"), CombineTab && *CombineTab == ECataclysmCraftTab::Jeweler);
	AddInfo(FString::Printf(TEXT("TABS: %d actions offered, %d shown across the tabs"), Offered.Num(), Shown));
	return true;
}

/**
 * Crafting slice 1, the coordinating session's addition of 2026-12-17: a tab with nothing to offer still shows each of
 * its headings with the reason, greyed, never an empty column. With no piece chosen and nothing held, every family's
 * reason row is there, and the piece families say to choose a piece; with the gloves chosen and no stones held, the
 * Jeweler's combine says why. Prints "GREYED".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmForgeScreenGreyedReasonsTest,
	"Cataclysm.ForgeScreen.AFamilyWithNothingToOfferShowsItsHeadingAndTheReasonGreyed",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmForgeScreenGreyedReasonsTest::RunTest(const FString&)
{
	using namespace CataclysmForgeScreenTest;

	FScreenScene Scene = MakeScene();
	if (!TestTrue(TEXT("set-up: the scene was built"), Scene.IsUsable()))
	{
		if (Scene.World)
		{
			Scene.World->DestroyWorld(false);
		}
		return false;
	}
	ON_SCOPE_EXIT { Scene.World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	UCataclysmInventoryComponent* Bag = Scene.Character->GetInventory();
	const int32 Cell = Bag->AddItem(PlainOf(TEXT("Gloves_Handwraps"), 0, 50.0f));

	UCataclysmForgeWidget* Screen = MakeScreen(Scene);
	if (!TestNotNull(TEXT("set-up: the screen"), Screen))
	{
		return false;
	}

	FString Seen;
	for (const ECataclysmCraftTab Tab : UCataclysmForgeLayout::CraftTabs())
	{
		Screen->SelectTabForTests(Tab);
		const TArray<FCataclysmCraftRow>& Rows = Screen->RowsShown();
		for (const ECataclysmCraftFamily Family : UCataclysmForgeLayout::FamiliesOn(Tab))
		{
			const int32 Heading = Rows.IndexOfByPredicate(
				[Family](const FCataclysmCraftRow& Row) { return Row.bHeading && Row.Family == Family; });
			const FString Name = UCataclysmForgeLayout::FamilyHeading(Family);
			if (!TestTrue(FString::Printf(TEXT("%s shows its heading"), *Name), Heading != INDEX_NONE)
				|| !TestTrue(FString::Printf(TEXT("%s has a row under it"), *Name), Rows.IsValidIndex(Heading + 1)))
			{
				continue;
			}
			const FCataclysmCraftRow& Under = Rows[Heading + 1];
			TestFalse(FString::Printf(TEXT("%s's row is greyed"), *Name), Under.bAvailable);
			// THE LEARNED TAB'S ENCHANTMENTS, nothing learned: one greyed line counting those of the slot listed, and how
			// they are learned. Its reason is for a slot with none to learn.
			const int32 OnSlot = UCataclysmForgeLayout::LearnedEnchantmentsOn(
				UCataclysmForgeCraft::LearnedEnchantmentListFor(Scene.World), Screen->LearnedSlot()).Num();
			TestEqual(FString::Printf(TEXT("%s's row says why"), *Name), Under.Label,
					  Family == ECataclysmCraftFamily::Learned && OnSlot > 0
						  ? UCataclysmForgeLayout::UnlearnedEnchantmentsLine(OnSlot)
						  : UCataclysmForgeLayout::UnavailableReasonFor(Family, /*bHasChosen*/ false, /*bWorn*/ false));
			Seen += FString::Printf(TEXT(" [%s: %s]"), *Name, *Under.Label);
		}
	}
	TestEqual(TEXT("a piece family with none chosen says to choose one"),
			  UCataclysmForgeLayout::UnavailableReasonFor(ECataclysmCraftFamily::Sockets, false, false),
			  FString(TEXT("Choose a piece on the left first.")));

	// WITH THE GLOVES CHOSEN AND NO STONES HELD, the Jeweler's combine says there is nothing to combine.
	Screen->ClickPieceForTests(UCataclysmForgeLayout::ButtonNameFor(FCataclysmForgeTarget::Carried(Cell)));
	Screen->SelectTabForTests(ECataclysmCraftTab::Jeweler);
	const FCataclysmCraftRow* Combine = Screen->RowsShown().FindByPredicate(
		[](const FCataclysmCraftRow& Row) { return !Row.bHeading && Row.Family == ECataclysmCraftFamily::Combine; });
	TestTrue(TEXT("the combine family has a row"), Combine != nullptr);
	if (Combine != nullptr)
	{
		TestFalse(TEXT("greyed"), Combine->bAvailable);
		TestEqual(TEXT("saying nothing is held to combine"), Combine->Label,
				  FString(TEXT("You hold no upgrade stones or gems the forge can combine.")));
	}
	AddInfo(TEXT("GREYED:") + Seen);
	return true;
}

/**
 * Crafting slice 1, the coordinating session's rulings of 2026-12-17: the confirm button is the second press, and its
 * words name the action and what it will charge before it is pressed -- the same gold and days the craft then says it
 * cost. A tab's press and Cancel each cancel a craft waiting on it, as any other press does (ruling h). Prints
 * "CONFIRM".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmForgeScreenConfirmTest,
	"Cataclysm.ForgeScreen.TheConfirmButtonNamesTheCostAndIsTheSecondPress",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmForgeScreenConfirmTest::RunTest(const FString&)
{
	using namespace CataclysmForgeScreenTest;

	FScreenScene Scene = MakeScene();
	if (!TestTrue(TEXT("set-up: the scene was built"), Scene.IsUsable()))
	{
		if (Scene.World)
		{
			Scene.World->DestroyWorld(false);
		}
		return false;
	}
	ON_SCOPE_EXIT { Scene.World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	UCataclysmInventoryComponent* Bag = Scene.Character->GetInventory();
	const int32 Gloves = Bag->AddItem(PlainOf(TEXT("Gloves_Handwraps"), 0, 50.0f));
	Bag->AddMaterial(UCataclysmForge::StoneFor(1), 4);
	const FName GlovesButton = UCataclysmForgeLayout::ButtonNameFor(FCataclysmForgeTarget::Carried(Gloves));

	UCataclysmForgeWidget* Screen = MakeScreen(Scene);
	if (!TestNotNull(TEXT("set-up: the screen"), Screen))
	{
		return false;
	}
	Screen->ClickPieceForTests(GlovesButton);
	TestFalse(TEXT("nothing waits before a press"), Screen->IsConfirmWaiting());
	TestEqual(TEXT("and the confirm says to choose"), Screen->ConfirmText(),
			  FString(UCataclysmForgeLayout::ConfirmIdleText));

	// A TAB'S PRESS CANCELS: the next confirm does nothing.
	Screen->ClickUpgradeForTests();
	TestTrue(TEXT("the first press waits on the confirm"), Screen->IsConfirmWaiting());
	Screen->SelectTabForTests(ECataclysmCraftTab::Jeweler);
	TestFalse(TEXT("a tab's press cancels it"), Screen->IsConfirmWaiting());
	Screen->ConfirmForTests();
	TestEqual(TEXT("and the confirm then raises nothing"), Bag->ItemAt(Gloves)->GearLevel, 0);

	// CANCEL CANCELS.
	Screen->SelectTabForTests(ECataclysmCraftTab::Forge);
	Screen->ClickUpgradeForTests();
	Screen->CancelForTests();
	TestFalse(TEXT("Cancel cancels it"), Screen->IsConfirmWaiting());
	Screen->ConfirmForTests();
	TestEqual(TEXT("and the confirm then raises nothing"), Bag->ItemAt(Gloves)->GearLevel, 0);

	// THE CONFIRM NAMES THE ACTION AND ITS COST, THEN DOES IT, for the cost it named.
	Screen->ClickUpgradeForTests();
	const FString Words = Screen->ConfirmText();
	TestEqual(TEXT("the confirm names the upgrade and its cost"), Words, FString(TEXT("Upgrade to +1: 500 gold, 1 day")));
	Screen->ConfirmForTests();
	TestEqual(TEXT("the confirm raises the gloves"), Bag->ItemAt(Gloves)->GearLevel, 1);
	TestTrue(TEXT("for the gold and days it named"),
			 Screen->MessageText().StartsWith(TEXT("Raised to +1. It cost 500 gold and 1 day of the run.")));
	TestFalse(TEXT("and nothing waits after it"), Screen->IsConfirmWaiting());
	AddInfo(FString::Printf(TEXT("CONFIRM: '%s'; then '%s'"), *Words, *Screen->MessageText()));
	return true;
}

/**
 * THE LEARNED TAB, FILLED (`5_learned.png`), read back from the generated `WBP_CraftingScreen` after the Solo Self-Found
 * character is taught two affixes and three enchantments: the item slots in the pieces column, the first chosen; the
 * chosen slot's affixes in the card's place, a learned one with its known tier as seven pips and one not learned greyed
 * with how it is learned; the enchantments for that slot at the right under a heading with their count, each learned one
 * in the enchantment colour and one greyed line for the rest, never one that names only other slots; where what is
 * learned is kept, under the columns; and no card frame, confirm or Cancel. Pressing another slot lists its affixes,
 * and the Forge tab gets its card and buttons back. Replaces `TheLearnedTabIsShownEmptyWithItsReason`, the empty tab's
 * test. The coordinating session's acceptance of the plan, 2026-12-17. Prints "LEARNED".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmForgeScreenLearnedTabTest,
	"Cataclysm.ForgeScreen.TheLearnedTabListsTheAffixesWithTheirKnownTiers",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmForgeScreenLearnedTabTest::RunTest(const FString&)
{
	using namespace CataclysmForgeScreenTest;

	const TSubclassOf<UCataclysmForgeWidget> ScreenClass = TSoftClassPtr<UCataclysmForgeWidget>(
		FSoftObjectPath(TEXT("/Game/Interface/WBP_CraftingScreen.WBP_CraftingScreen_C"))).LoadSynchronous();
	if (!TestNotNull(TEXT("set-up: WBP_CraftingScreen loads; tools/generate_crafting_screen_assets.py makes it"),
					 ScreenClass.Get()))
	{
		return false;
	}

	FScreenScene Scene = MakeScene();
	if (!TestTrue(TEXT("set-up: the scene was built"), Scene.IsUsable()))
	{
		if (Scene.World)
		{
			Scene.World->DestroyWorld(false);
		}
		return false;
	}
	ON_SCOPE_EXIT { Scene.World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	ACataclysmPlayerState* State = Scene.Character->GetPlayerState<ACataclysmPlayerState>();
	if (!TestNotNull(TEXT("set-up: the character's player state"), State)
		|| !TestTrue(TEXT("set-up: a Solo Self-Found character, which keeps what it learns in its own record"),
					 State->GetPartition().bSoloSelfFound))
	{
		return false;
	}

	// THE FIRST SLOT'S FIRST TWO AFFIXES TAUGHT, AT TIERS 4 AND 1; every other affix on that slot not learned.
	const TArray<FCataclysmLearnedAffix> Every = UCataclysmForgeCraft::LearnedAffixesFor(Scene.World);
	const TArray<FString> Slots = UCataclysmForgeLayout::LearnedSlotsFor(Every);
	if (!TestTrue(TEXT("set-up: the affix table names at least two item slots"), Slots.Num() >= 2))
	{
		return false;
	}
	TArray<FName> OnFirst;
	for (const FCataclysmLearnedAffix& Each : Every)
	{
		if (Each.Slots.Contains(Slots[0]))
		{
			OnFirst.Add(Each.Affix);
		}
	}
	if (!TestTrue(TEXT("set-up: at least three affixes may appear on the first slot"), OnFirst.Num() >= 3))
	{
		return false;
	}
	TMap<FName, int32> Taught;
	Taught.Add(OnFirst[0], 4);
	Taught.Add(OnFirst[1], 1);
	State->SetOwnLearnedAffixTiers(Taught);

	// TWO ENCHANTMENTS THAT MAY BE ON ONE SLOT TAUGHT, AND ONE THAT NAMES ONLY OTHER SLOTS: the right-hand column lists
	// the first two for that slot and never the third. THE SLOT IS THE FIRST THAT SOME ENCHANTMENT CANNOT BE ON, so the
	// test holds whatever the slot order: since slot-specific enchantments (2026-12-17) almost every row names its slots,
	// and on 2026-12-17 the first was Belt, with 226 of 498 rows on it.
	const TArray<FCataclysmLearnedEnchantment> EveryEnchantment = UCataclysmForgeCraft::LearnedEnchantmentListFor(Scene.World);
	// ON A SLOT BY THE DROP'S OWN RULE, as the tab lists it (`LearnedEnchantmentsOn`, since 2026-12-17): its slot tags,
	// and a skill or aura row on weapons and rings only.
	const auto IsOn = [](const FCataclysmLearnedEnchantment& Each, const FString& Slot)
	{
		return UCataclysmForgeLayout::LearnedEnchantmentsOn({Each}, Slot).Num() == 1;
	};
	// WHAT THE RUN SAW, printed before any set-up check can stop the test: the slots in their order, and every
	// enchantment that names slots.
	{
		TArray<FString> Naming;
		for (const FCataclysmLearnedEnchantment& Each : EveryEnchantment)
		{
			if (!Each.SlotTags.IsEmpty())
			{
				Naming.Add(FString::Printf(TEXT("%s (%s)"), *Each.Positive.ToString(), *FString::Join(Each.SlotTags, TEXT("+"))));
			}
		}
		AddInfo(FString::Printf(TEXT("LEARNED SLOTS IN ORDER: %s; ENCHANTMENTS THAT NAME SLOTS (%d of %d): %s"),
								*FString::Join(Slots, TEXT(", ")), Naming.Num(), EveryEnchantment.Num(),
								*FString::Join(Naming, TEXT(", "))));
	}
	const FString* Found = Slots.FindByPredicate([&EveryEnchantment, &IsOn](const FString& Slot)
		{
			return EveryEnchantment.ContainsByPredicate(
				[&IsOn, &Slot](const FCataclysmLearnedEnchantment& Each) { return !IsOn(Each, Slot); });
		});
	if (!TestNotNull(TEXT("set-up: some enchantment does not name some slot"), Found))
	{
		return false;
	}
	const FString EnchantmentSlot = *Found;
	// THE TWO ON THE SLOT ARE COUNTED APART FROM THE ONE ELSEWHERE: the table's first row names only Weapon, and when
	// it counted toward the two, only one row on the slot was ever taught.
	TArray<FName> TaughtEnchantments;
	int32 TaughtOnSlot = 0;
	FString ElsewhereText;
	for (const FCataclysmLearnedEnchantment& Each : EveryEnchantment)
	{
		if (IsOn(Each, EnchantmentSlot) && TaughtOnSlot < 2)
		{
			TaughtEnchantments.Add(Each.Positive);
			++TaughtOnSlot;
		}
		else if (!IsOn(Each, EnchantmentSlot) && ElsewhereText.IsEmpty())
		{
			TaughtEnchantments.Add(Each.Positive);
			ElsewhereText = Each.Text;
		}
	}
	if (!TestEqual(TEXT("set-up: two enchantments on that slot and one that names only other slots"),
				   TaughtEnchantments.Num(), 3))
	{
		return false;
	}
	State->SetOwnLearnedEnchantments(TaughtEnchantments);

	UCataclysmForgeWidget* Screen = CreateWidget<UCataclysmForgeWidget>(Scene.World, ScreenClass);
	if (!TestNotNull(TEXT("set-up: the screen was made from the asset"), Screen))
	{
		return false;
	}
	Screen->SetWorldContextForTests(Scene.World);
	Screen->RefreshDisplay();
	TestTrue(TEXT("on the Forge tab the card is drawn in its frame"), Screen->IsCardFrameShownForTests());
	TestTrue(TEXT("and the confirm and Cancel are shown"), Screen->AreConfirmButtonsShownForTests());

	// WHAT A SLOT'S AFFIXES MUST READ, from the table and what was taught: the heading, then each affix on the slot in
	// the table's order, a learned one with its tier's pips filled, one not learned greyed with how it is learned.
	const auto CheckTheAffixesOf = [this, &Every, &Taught, Screen](const FString& Slot)
	{
		const TArray<FCataclysmCraftLine> Drawn = Screen->CardLinesForTests();
		TArray<const FCataclysmLearnedAffix*> OnSlot;
		for (const FCataclysmLearnedAffix& Each : Every)
		{
			if (Each.Slots.Contains(Slot))
			{
				OnSlot.Add(&Each);
			}
		}
		if (!TestEqual(FString::Printf(TEXT("%s: a heading and one line per affix on it"), *Slot), Drawn.Num(),
					   1 + OnSlot.Num()))
		{
			return;
		}
		TestEqual(TEXT("the heading's kind"), static_cast<int32>(Drawn[0].Kind),
				  static_cast<int32>(ECataclysmCraftLineKind::Heading));
		TestEqual(TEXT("the heading's words"), Drawn[0].Left, FString(TEXT("AFFIXES (KNOWN TIER OF 7)")));
		for (int32 Index = 0; Index < OnSlot.Num(); ++Index)
		{
			const FCataclysmCraftLine& Line = Drawn[Index + 1];
			const int32 Known = Taught.FindRef(OnSlot[Index]->Affix);
			const FString What = FString::Printf(TEXT("%s, %s"), *Slot, *OnSlot[Index]->Name);
			TestEqual(What + TEXT(": its name"), Line.Left, OnSlot[Index]->Name);
			TestEqual(What + TEXT(": its pips filled, its known tier"), Line.Tier, Known);
			TestEqual(What + TEXT(": its kind"), static_cast<int32>(Line.Kind),
					  static_cast<int32>(Known > 0 ? ECataclysmCraftLineKind::Tier : ECataclysmCraftLineKind::Unlearned));
			TestEqual(What + TEXT(": its note"), Line.Right, Known > 0 ? FString() : FString(TEXT("dismantle a piece that has it")));
			TestEqual(What + TEXT(": its words' colour"), Screen->CardLineLeftColourForTests(Index + 1),
					  Known > 0 ? CataclysmCraftingLook::Ink() : CataclysmCraftingLook::Greyed());
		}
	};

	Screen->SelectTabForTests(ECataclysmCraftTab::Learned);

	// THE ITEM SLOTS AT THE LEFT, under their heading, the first chosen.
	const auto ExpectedList = [&Slots](int32 Chosen)
	{
		TArray<FString> Out = {TEXT("SHOW AFFIXES FOR")};
		for (int32 Index = 0; Index < Slots.Num(); ++Index)
		{
			Out.Add(FString::Printf(TEXT("%s | %s"), *Slots[Index], Index == Chosen ? TEXT(" | chosen") : TEXT("")));
		}
		return FString::Join(Out, TEXT(" / "));
	};
	TestEqual(TEXT("the item slots, the first chosen"), FString::Join(Screen->PieceListForTests(), TEXT(" / ")),
			  ExpectedList(0));
	TestEqual(TEXT("the slot listed"), Screen->LearnedSlot(), Slots[0]);

	// ITS AFFIXES IN THE CARD'S PLACE, AND THE TWO TAUGHT BY NAME: four pips, then one, then a greyed line.
	CheckTheAffixesOf(Slots[0]);
	const TArray<FCataclysmCraftLine> First = Screen->CardLinesForTests();
	if (TestTrue(TEXT("set-up: three affix lines to read"), First.Num() >= 4))
	{
		TestEqual(TEXT("**the affix taught at tier 4 shows four pips filled**"), First[1].Tier, 4);
		TestEqual(TEXT("**the affix taught at tier 1 shows one**"), First[2].Tier, 1);
		TestEqual(TEXT("**the next is not learned**"), static_cast<int32>(First[3].Kind),
				  static_cast<int32>(ECataclysmCraftLineKind::Unlearned));
	}
	TestFalse(TEXT("no card frame on the Learned tab"), Screen->IsCardFrameShownForTests());
	TestEqual(TEXT("and no card name"), Screen->CardNameForTests(), FString());
	TestFalse(TEXT("no confirm or Cancel on the Learned tab"), Screen->AreConfirmButtonsShownForTests());
	TestEqual(TEXT("where what is learned is kept, under the columns"), Screen->MessageShownForTests(),
			  FString(TEXT("What you learn is kept for this lethality mode. A Solo Self-Found character keeps its own.")));

	// THE ENCHANTMENTS AT THE RIGHT, for the slot listed: the heading with its count, each learned one in the table's
	// order in the enchantment colour, then one greyed line for the rest. Computed here from the list and what was taught.
	// EACH ENCHANTMENT ROW AT THE ROW SIZE WITH ITS RULE UNDER IT, as `5_learned.png` draws every row of the column, the
	// line for the rest included (the coordinating session moved it to crafting screen slice 2b, 2026-12-17).
	const auto CheckTheRowSize = [this, Screen](int32 Index, const TCHAR* What)
	{
		const UCataclysmCraftLine* Line = Screen->ActionLineForTests(Index);
		if (!TestNotNull(FString::Printf(TEXT("**%s: drawn as a line**"), What), Line))
		{
			return;
		}
		TestTrue(FString::Printf(TEXT("**%s: its rule under it**"), What), Line->IsRuleShown());
		TestEqual(FString::Printf(TEXT("**%s: at the row size**"), What), Line->LeftFontPointsShown(),
				  CataclysmCraftingLook::Points(CataclysmCraftingLook::RowFontPx));
	};
	const auto CheckTheEnchantmentsOf = [this, &EveryEnchantment, &TaughtEnchantments, &IsOn, Screen, &CheckTheRowSize](
											const FString& Slot)
	{
		TArray<FString> Learned;
		int32 OnSlot = 0;
		for (const FCataclysmLearnedEnchantment& Each : EveryEnchantment)
		{
			if (IsOn(Each, Slot))
			{
				++OnSlot;
				if (TaughtEnchantments.Contains(Each.Positive))
				{
					Learned.Add(Each.Text);
				}
			}
		}
		const TArray<FCataclysmCraftRow> Rows = Screen->RowsShown();
		const int32 Expected = 1 + Learned.Num() + (OnSlot > Learned.Num() ? 1 : 0);
		if (!TestEqual(FString::Printf(TEXT("%s: the right column, a heading, %d learned and the rest's line"), *Slot,
									   Learned.Num()),
					   Rows.Num(), Expected))
		{
			return;
		}
		TestTrue(TEXT("a heading"), Rows[0].bHeading);
		TestEqual(TEXT("**its words carry the count for the slot**"), Rows[0].Label,
				  FString::Printf(TEXT("ENCHANTMENTS LEARNED (%d OF %d)"), Learned.Num(), OnSlot));
		for (int32 Index = 0; Index < Learned.Num(); ++Index)
		{
			const FCataclysmCraftRow& Row = Rows[Index + 1];
			TestEqual(FString::Printf(TEXT("**learned %d: its words**"), Index + 1), Row.Label, Learned[Index]);
			TestTrue(TEXT("listed, not an action"), Row.bListed && !Row.bAvailable);
			TestEqual(TEXT("**in the enchantment colour**"), Screen->ActionTextColourForTests(Index + 1),
					  CataclysmCraftingLook::Enchantment());
			CheckTheRowSize(Index + 1, TEXT("learned"));
		}
		const FCataclysmCraftRow& Rest = Rows.Last();
		TestEqual(TEXT("**the rest, counted, and how they are learned**"), Rest.Label,
				  FString::Printf(TEXT("%d not learned: dismantle a piece that has one"), OnSlot - Learned.Num()));
		TestFalse(TEXT("the rest's line is not listed as learned"), Rest.bListed);
		TestEqual(TEXT("and greyed"), Screen->ActionTextColourForTests(Rows.Num() - 1), CataclysmCraftingLook::Greyed());
		CheckTheRowSize(Rows.Num() - 1, TEXT("the rest's line"));
	};
	CheckTheEnchantmentsOf(Slots[0]);

	// THE SLOT THE ENCHANTMENTS WERE TAUGHT FOR: its two listed, and the one that names only other slots not.
	Screen->ClickPieceForTests(UCataclysmForgeLayout::LearnedSlotButtonNameFor(EnchantmentSlot));
	TestEqual(TEXT("the enchantments' slot is listed"), Screen->LearnedSlot(), EnchantmentSlot);
	CheckTheEnchantmentsOf(EnchantmentSlot);
	TestTrue(TEXT("**its two learned enchantments are listed**"),
			 Screen->RowsShown().FilterByPredicate([](const FCataclysmCraftRow& Row) { return Row.bListed; }).Num() == 2);
	TestFalse(TEXT("**the enchantment that names only other slots is not listed**"),
			  Screen->RowsShown().ContainsByPredicate([&ElsewhereText](const FCataclysmCraftRow& Row)
													  { return Row.Label == ElsewhereText; }));
	Screen->ClickPieceForTests(UCataclysmForgeLayout::LearnedSlotButtonNameFor(Slots[0]));

	// ANOTHER SLOT PRESSED: its affixes listed, and it chosen.
	Screen->ClickPieceForTests(UCataclysmForgeLayout::LearnedSlotButtonNameFor(Slots[1]));
	TestEqual(TEXT("the second slot is listed"), Screen->LearnedSlot(), Slots[1]);
	TestEqual(TEXT("and chosen at the left"), FString::Join(Screen->PieceListForTests(), TEXT(" / ")), ExpectedList(1));
	CheckTheAffixesOf(Slots[1]);
	CheckTheEnchantmentsOf(Slots[1]);
	TestFalse(TEXT("a slot is not a piece: none chosen"), Screen->HasChosen());

	// THE FORGE TAB GETS ITS CARD AND BUTTONS BACK.
	Screen->SelectTabForTests(ECataclysmCraftTab::Forge);
	TestTrue(TEXT("the card's frame is back"), Screen->IsCardFrameShownForTests());
	TestTrue(TEXT("and the confirm and Cancel"), Screen->AreConfirmButtonsShownForTests());
	TestNotEqual(TEXT("and the words under the columns are not the Learned tab's"), Screen->MessageShownForTests(),
				 UCataclysmForgeLayout::LearnedFooter());

	AddInfo(FString::Printf(TEXT("LEARNED: %d slots, %s first with %d affixes (tiers 4, 1, then not learned); %s second; "
								 "%d enchantments can be learned; two taught for %s"),
							Slots.Num(), *Slots[0], OnFirst.Num(), *Slots[1], EveryEnchantment.Num(), *EnchantmentSlot));
	return true;
}

/**
 * The generated `WBP_CraftingScreen` (crafting screen slice 1) holds the widgets its class binds, and the class fills
 * them: the five tabs in the tab row, the shown one alone underlined, and the confirm's words on the confirm button's
 * label. Every other test here makes the class with `NewObject`, which has no bound widgets, so this is the one that
 * reads them. It opens the asset `tools/generate_crafting_screen_assets.py` builds, at the path the player
 * controller opens. Prints "GENERATED".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmForgeScreenGeneratedAssetTest,
	"Cataclysm.ForgeScreen.TheGeneratedScreenFillsItsBoundWidgets",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmForgeScreenGeneratedAssetTest::RunTest(const FString&)
{
	using namespace CataclysmForgeScreenTest;

	const TSubclassOf<UCataclysmForgeWidget> ScreenClass = TSoftClassPtr<UCataclysmForgeWidget>(
		FSoftObjectPath(TEXT("/Game/Interface/WBP_CraftingScreen.WBP_CraftingScreen_C"))).LoadSynchronous();
	if (!TestNotNull(TEXT("set-up: WBP_CraftingScreen loads; tools/generate_crafting_screen_assets.py makes it"),
					 ScreenClass.Get()))
	{
		return false;
	}

	FScreenScene Scene = MakeScene();
	if (!TestTrue(TEXT("set-up: the scene was built"), Scene.IsUsable()))
	{
		if (Scene.World)
		{
			Scene.World->DestroyWorld(false);
		}
		return false;
	}
	ON_SCOPE_EXIT { Scene.World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	UCataclysmInventoryComponent* Bag = Scene.Character->GetInventory();
	const int32 Gloves = Bag->AddItem(PlainOf(TEXT("Gloves_Handwraps"), 0, 50.0f));
	Bag->AddMaterial(UCataclysmForge::StoneFor(1), 4);

	UCataclysmForgeWidget* Screen = CreateWidget<UCataclysmForgeWidget>(Scene.World, ScreenClass);
	if (!TestNotNull(TEXT("set-up: the screen was made from the asset"), Screen))
	{
		return false;
	}
	Screen->SetWorldContextForTests(Scene.World);
	Screen->RefreshDisplay();

	TestEqual(TEXT("the tab row holds the five tabs"), Screen->TabsInTheRowForTests(),
			  UCataclysmForgeLayout::CraftTabs().Num());
	TestEqual(TEXT("the Forge tab, shown first, alone is underlined"), Screen->UnderlinedTabForTests(), 0);
	Screen->SelectTabForTests(ECataclysmCraftTab::Jeweler);
	TestEqual(TEXT("after the Jeweler is pressed, it alone is underlined"), Screen->UnderlinedTabForTests(),
			  UCataclysmForgeLayout::CraftTabs().IndexOfByKey(ECataclysmCraftTab::Jeweler));
	Screen->SelectTabForTests(ECataclysmCraftTab::Forge);

	Screen->ClickPieceForTests(UCataclysmForgeLayout::ButtonNameFor(FCataclysmForgeTarget::Carried(Gloves)));
	TestEqual(TEXT("before a press, the label says to choose"), Screen->ConfirmLabelTextForTests().ToString(),
			  FString(UCataclysmForgeLayout::ConfirmIdleText));
	Screen->ClickUpgradeForTests();
	const FString Words = Screen->ConfirmLabelTextForTests().ToString();
	TestEqual(TEXT("after the upgrade's first press, the label names it and its cost"), Words,
			  FString(TEXT("Upgrade to +1: 500 gold, 1 day")));
	AddInfo(FString::Printf(TEXT("GENERATED: %d tabs; the confirm's label reads '%s'"),
							Screen->TabsInTheRowForTests(), *Words));
	return true;
}

/**
 * CRAFTING SCREEN SLICE 2b: every action row shows what its press asks. On the generated screen, the upgrade's row shows
 * the stone it takes with the count held, the gold and the days, read from the same quote the press uses: the first
 * press asks for that gold and those days, and lifts the row's ground. With no stone held the row is greyed with its
 * refusal under it, and the press gives the same refusal. An Exalted piece's Reroll and Perfect rows, on its affix's
 * view since the progressive views (2026-12-18), are greyed with the press's own refusal. The column header shows over a tab with actions and not over the Learned tab's. Prints
 * "ACTION ROWS".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmForgeScreenActionRowsTest,
	"Cataclysm.ForgeScreen.EveryActionRowShowsTheCostItsPressAsks",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmForgeScreenActionRowsTest::RunTest(const FString&)
{
	using namespace CataclysmForgeScreenTest;
	namespace Look = CataclysmCraftingLook;

	const TSubclassOf<UCataclysmForgeWidget> ScreenClass = TSoftClassPtr<UCataclysmForgeWidget>(
		FSoftObjectPath(TEXT("/Game/Interface/WBP_CraftingScreen.WBP_CraftingScreen_C"))).LoadSynchronous();
	if (!TestNotNull(TEXT("set-up: WBP_CraftingScreen loads; tools/generate_crafting_screen_assets.py makes it"),
					 ScreenClass.Get()))
	{
		return false;
	}

	FScreenScene Scene = MakeScene();
	if (!TestTrue(TEXT("set-up: the scene was built"), Scene.IsUsable()))
	{
		if (Scene.World)
		{
			Scene.World->DestroyWorld(false);
		}
		return false;
	}
	ON_SCOPE_EXIT { Scene.World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	UCataclysmInventoryComponent* Bag = Scene.Character->GetInventory();
	const int32 Gloves = Bag->AddItem(PlainOf(TEXT("Gloves_Handwraps"), 0, 50.0f));
	const FName Stone = UCataclysmForge::StoneFor(1);
	Bag->AddMaterial(Stone, 4);

	UCataclysmForgeWidget* Screen = CreateWidget<UCataclysmForgeWidget>(Scene.World, ScreenClass);
	if (!TestNotNull(TEXT("set-up: the screen was made from the asset"), Screen))
	{
		return false;
	}
	Screen->SetWorldContextForTests(Scene.World);
	Screen->RefreshDisplay();
	Screen->ClickPieceForTests(UCataclysmForgeLayout::ButtonNameFor(FCataclysmForgeTarget::Carried(Gloves)));

	const FName Upgrade = UCataclysmForgeLayout::UpgradeButtonName();
	const FCataclysmCraftRow* Row = Screen->RowsShown().FindByPredicate(
		[Upgrade](const FCataclysmCraftRow& Each) { return Each.ButtonName == Upgrade; });
	const UCataclysmCraftActionRow* Drawn = Screen->ActionRowForTests(Upgrade);
	if (!TestNotNull(TEXT("set-up: the Forge tab lists the upgrade"), Row)
		|| !TestNotNull(TEXT("set-up: and draws it as an action row"), Drawn))
	{
		return false;
	}

	// THE ROW'S COST, AND ITS COLUMNS' WORDS.
	TestTrue(TEXT("the upgrade's row is costed"), Row->Cost.bCosted);
	TestTrue(TEXT("and can be done"), Row->Cost.bPossible);
	TestEqual(TEXT("it takes the +1 stone"), Row->Cost.Material, Stone);
	TestEqual(TEXT("of which four are held"), Row->Cost.MaterialHeld, 4);
	TestEqual(TEXT("the material column says so"), Drawn->MaterialShown(), UCataclysmForgeLayout::RowMaterialText(Row->Cost));
	TestTrue(TEXT("ending with the count held"), Drawn->MaterialShown().EndsWith(TEXT("(4)")));
	TestEqual(TEXT("the gold column"), Drawn->GoldShown(), UCataclysmForgeLayout::RowGoldText(Row->Cost));
	TestEqual(TEXT("the days column"), Drawn->DaysShown(), UCataclysmForgeLayout::RowDaysText(Row->Cost));
	TestFalse(TEXT("no reason shows under it"), Drawn->IsReasonShown());
	TestEqual(TEXT("its words are the ink"), Drawn->ActionColourShown(), Look::Ink());
	TestFalse(TEXT("and no ground before a press"), Drawn->IsGroundShown());
	TestTrue(TEXT("the column header shows over the Forge tab"), Screen->IsActionHeaderShownForTests());
	const FCataclysmForgeRowCost Quoted = Row->Cost;
	const FString MaterialWords = Drawn->MaterialShown();

	// THE FIRST PRESS ASKS FOR THE ROW'S GOLD AND DAYS, and lifts its ground.
	Screen->ClickUpgradeForTests();
	const FString Words = Screen->ConfirmLabelTextForTests().ToString();
	// `Cataclysm.ForgeScreen.TheGeneratedScreenFillsItsBoundWidgets` reads the same words off the same press.
	TestEqual(TEXT("the confirm asks for 500 gold and 1 day"), Words, FString(TEXT("Upgrade to +1: 500 gold, 1 day")));
	TestEqual(TEXT("which is the row's gold"), Quoted.Gold, static_cast<int64>(500));
	TestEqual(TEXT("and the row's days"), Quoted.Days, 1);
	const UCataclysmCraftActionRow* Waiting = Screen->ActionRowForTests(Upgrade);
	TestTrue(TEXT("the waiting row shows its ground"), Waiting != nullptr && Waiting->IsGroundShown());
	Screen->CancelForTests();

	// THE STONE COMBINE'S ROW, "2 x Stone +1 into one +2": the +1 stones held, and the gold the combine's own plan
	// charges, with no day. On the Jeweler tab, which holds the combines.
	Screen->SelectTabForTests(ECataclysmCraftTab::Jeweler);
	const FName CombineOne = UCataclysmForgeLayout::CombineButtonNameFor(1);
	const FCataclysmCraftRow* Combine = Screen->RowsShown().FindByPredicate(
		[CombineOne](const FCataclysmCraftRow& Each) { return Each.ButtonName == CombineOne; });
	if (TestNotNull(TEXT("the +1 combine is listed"), Combine))
	{
		const FCataclysmForgeCombine Plan = UCataclysmForgeCraft::CombinePlanFor(Scene.World, 1);
		TestEqual(TEXT("its words"), Combine->Label, FString(TEXT("2 x Stone +1 into one +2")));
		TestTrue(TEXT("it is costed and can be done"), Combine->Cost.bCosted && Combine->Cost.bPossible);
		TestEqual(TEXT("it takes the +1 stones"), Combine->Cost.Material, Stone);
		TestEqual(TEXT("four held"), Combine->Cost.MaterialHeld, 4);
		TestEqual(TEXT("the plan's gold"), Combine->Cost.Gold, Plan.Gold);
		TestTrue(TEXT("which is above nothing"), Plan.Gold > 0);
		TestEqual(TEXT("and no day"), Combine->Cost.Days, 0);
	}
	Screen->SelectTabForTests(ECataclysmCraftTab::Forge);

	// WITH NO STONE HELD, THE ROW IS GREYED WITH ITS REFUSAL, and the press gives the same refusal.
	Bag->RemoveMaterial(Stone, 4);
	Screen->RefreshDisplay();
	const FCataclysmCraftRow* Refused = Screen->RowsShown().FindByPredicate(
		[Upgrade](const FCataclysmCraftRow& Each) { return Each.ButtonName == Upgrade; });
	const UCataclysmCraftActionRow* Greyed = Screen->ActionRowForTests(Upgrade);
	if (!TestNotNull(TEXT("set-up: the upgrade is still listed"), Refused)
		|| !TestNotNull(TEXT("set-up: and drawn"), Greyed))
	{
		return false;
	}
	TestFalse(TEXT("with no stone the upgrade cannot be done"), Refused->Cost.bPossible);
	TestFalse(TEXT("and says why"), Refused->Cost.Refusal.IsEmpty());
	TestTrue(TEXT("its reason shows under it"), Greyed->IsReasonShown());
	TestEqual(TEXT("the reason is the refusal"), Greyed->ReasonShown(), Refused->Cost.Refusal);
	TestEqual(TEXT("its words are greyed"), Greyed->ActionColourShown(), Look::Greyed());
	TestTrue(TEXT("the held count reads nought"), Greyed->MaterialShown().EndsWith(TEXT("(0)")));
	const FString Reason = Greyed->ReasonShown();
	Screen->ClickUpgradeForTests();
	TestEqual(TEXT("the press gives the row's refusal"), Screen->MessageText(), Reason);
	TestFalse(TEXT("and asks for no second press"), Screen->IsConfirmWaiting());

	// AN EXALTED PIECE'S REROLL AND PERFECT ROWS ARE GREYED WITH THE PRESS'S OWN REFUSAL (empire tree slices 6 and 7):
	// every affix on it reads at its maximum times 1.5 whatever its roll, so the plan refuses both; a raise is not refused
	// for it. Flat armour at tier 4, rolled half way, so both are offered.
	FCataclysmItem Exalted = PlainOf(TEXT("Head_Helm"), 3, 40.0f);
	FCataclysmRolledAffix Armour;
	Armour.Affix = FName(TEXT("Stat_Flat_armor"));
	Armour.Tier = 4;
	Armour.Roll = 0.5f;
	Exalted.Affixes.Add(Armour);
	Exalted.bExalted = true;
	const int32 ExaltedCell = Bag->AddItem(Exalted);
	Screen->ClickPieceForTests(UCataclysmForgeLayout::ButtonNameFor(FCataclysmForgeTarget::Carried(ExaltedCell)));
	// THE AFFIX'S ROWS ARE ON ITS OWN VIEW, opened by pressing it on the card (the progressive views, 2026-12-18).
	Screen->ClickCardRowForTests(UCataclysmForgeLayout::CardAffixButtonNameFor(0));
	TestEqual(TEXT("set-up: the Exalted piece's affix is selected"), Screen->SelectedAffixForTests(), 0);
	FString ExaltedReasons;
	for (const FCataclysmForgeAffixAction& Action : UCataclysmForgeLayout::AffixActionsFor(Exalted))
	{
		if (Action.Craft != ECataclysmForgeAffixCraft::RerollValue && Action.Craft != ECataclysmForgeAffixCraft::PerfectRoll)
		{
			continue;
		}
		const UCataclysmCraftActionRow* ExaltedRow = Screen->ActionRowForTests(Action.ButtonName);
		if (!TestNotNull(FString::Printf(TEXT("set-up: '%s' is drawn as an action row"), *Action.Label), ExaltedRow))
		{
			continue;
		}
		const FString Said = ExaltedRow->ReasonShown();
		TestTrue(FString::Printf(TEXT("**'%s' shows its reason**"), *Action.Label), ExaltedRow->IsReasonShown());
		TestTrue(FString::Printf(TEXT("**'%s' says the piece is Exalted**"), *Action.Label),
				 Said.StartsWith(TEXT("An Exalted piece")));
		TestEqual(FString::Printf(TEXT("'%s' is greyed"), *Action.Label), ExaltedRow->ActionColourShown(), Look::Greyed());
		Screen->ClickAffixActionForTests(Action.ButtonName);
		TestEqual(FString::Printf(TEXT("**the press of '%s' gives the row's refusal**"), *Action.Label),
				  Screen->MessageText(), Said);
		TestFalse(TEXT("and asks for no second press"), Screen->IsConfirmWaiting());
		ExaltedReasons += FString::Printf(TEXT(" [%s: %s]"), *Action.Label, *Said);
	}
	TestFalse(TEXT("set-up: a reroll or perfecting was offered on the Exalted piece"), ExaltedReasons.IsEmpty());

	// THE LEARNED TAB OFFERS NO ACTION, so no header shows over it.
	Screen->SelectTabForTests(ECataclysmCraftTab::Learned);
	TestFalse(TEXT("no column header over the Learned tab"), Screen->IsActionHeaderShownForTests());

	AddInfo(FString::Printf(TEXT("ACTION ROWS: '%s' | %s | %s | %s; asked '%s'; refused '%s'; Exalted:%s"),
							*Upgrade.ToString(), *MaterialWords, *UCataclysmForgeLayout::RowGoldText(Quoted),
							*UCataclysmForgeLayout::RowDaysText(Quoted), *Words, *Reason, *ExaltedReasons));
	return true;
}

/**
 * CRAFTING SCREEN SLICE 2a: the generated screen's item list and item card, read back from their widgets. The list
 * opens with the CARRIED heading, then one row per piece with its name and its slot and level, and marks the piece
 * chosen by its ground; the card shows the chosen piece's name in its rarity's colour, a grey line, and exactly the
 * lines `UCataclysmForgeLayout::CardFor` makes, affixes with their tier and roll, an empty socket marked empty. Prints
 * "LIST AND CARD".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmForgeScreenListAndCardTest,
	"Cataclysm.ForgeScreen.TheGeneratedScreenListsThePiecesAndDrawsTheCard",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmForgeScreenListAndCardTest::RunTest(const FString&)
{
	using namespace CataclysmForgeScreenTest;

	const TSubclassOf<UCataclysmForgeWidget> ScreenClass = TSoftClassPtr<UCataclysmForgeWidget>(
		FSoftObjectPath(TEXT("/Game/Interface/WBP_CraftingScreen.WBP_CraftingScreen_C"))).LoadSynchronous();
	if (!TestNotNull(TEXT("set-up: WBP_CraftingScreen loads; tools/generate_crafting_screen_assets.py makes it"),
					 ScreenClass.Get()))
	{
		return false;
	}

	FScreenScene Scene = MakeScene();
	if (!TestTrue(TEXT("set-up: the scene was built"), Scene.IsUsable()))
	{
		if (Scene.World)
		{
			Scene.World->DestroyWorld(false);
		}
		return false;
	}
	ON_SCOPE_EXIT { Scene.World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	// A HELM WITH TWO AFFIXES AND ONE EMPTY ATTACK SOCKET, and plain gloves after it.
	UCataclysmInventoryComponent* Bag = Scene.Character->GetInventory();
	FCataclysmItem Helm = PlainOf(TEXT("Head_Helm"), 3, 40.0f);
	for (const TPair<const TCHAR*, int32>& Each :
		 {TPair<const TCHAR*, int32>(TEXT("Stat_Flat_evasion"), 2), TPair<const TCHAR*, int32>(TEXT("Stat_Flat_armor"), 4)})
	{
		FCataclysmRolledAffix Affix;
		Affix.Affix = FName(Each.Key);
		Affix.Tier = Each.Value;
		Affix.Roll = 0.5f;
		Helm.Affixes.Add(Affix);
	}
	FCataclysmSocket Socket;
	Socket.Type = ECataclysmSocketType::Attack;
	Helm.Sockets.Add(Socket);
	const int32 HelmCell = Bag->AddItem(Helm);
	Bag->AddItem(PlainOf(TEXT("Gloves_Handwraps"), 0, 0.0f));

	UCataclysmForgeWidget* Screen = CreateWidget<UCataclysmForgeWidget>(Scene.World, ScreenClass);
	if (!TestNotNull(TEXT("set-up: the screen was made from the asset"), Screen))
	{
		return false;
	}
	Screen->SetWorldContextForTests(Scene.World);
	Screen->RefreshDisplay();
	// A COPY, NOT A REFERENCE: pressing a piece below refreshes the screen, which rebuilds the list `Entries()` returns,
	// so a reference into it would read freed memory after the press.
	const TArray<FCataclysmForgeEntry> Entries = Screen->Entries();
	if (!TestEqual(TEXT("set-up: two pieces are listed"), Entries.Num(), 2))
	{
		return false;
	}

	const int32 HelmAt = Entries.IndexOfByPredicate(
		[HelmCell](const FCataclysmForgeEntry& Entry) { return !Entry.Target.bWorn && Entry.Target.CarriedSlot == HelmCell; });
	if (!TestTrue(TEXT("set-up: the helm is listed"), HelmAt != INDEX_NONE))
	{
		return false;
	}
	const FCataclysmForgeEntry& HelmEntry = Entries[HelmAt];
	const FCataclysmForgeEntry& GlovesEntry = Entries[1 - HelmAt];
	const auto Joined = [](const TArray<FString>& Rows) { return FString::Join(Rows, TEXT(" / ")); };

	// THE LIST: the heading, then each piece's name and its slot and level, nothing chosen yet.
	TArray<FString> Expected = {UCataclysmForgeLayout::PieceHeading(/*bWorn*/ false)};
	for (const FCataclysmForgeEntry& Entry : Entries)
	{
		Expected.Add(FString::Printf(TEXT("%s | %s"), *Entry.Name, *Entry.Where));
	}
	TestEqual(TEXT("the list is the CARRIED heading and one row per piece"), Joined(Screen->PieceListForTests()),
			  Joined(Expected));
	TestEqual(TEXT("the helm's row names its slot and level"), HelmEntry.Where, FString(TEXT("Head +3")));
	TestEqual(TEXT("the gloves' row names the slot their base goes in"), GlovesEntry.Where, FString(TEXT("Gloves +0")));

	ECataclysmRarity Rarity = ECataclysmRarity::Everyday;
	UCataclysmItemValues::RarityOf(Helm.EnchantmentCount, Helm.Affixes.Num(), Rarity);
	const FLinearColor RarityColour =
		UCataclysmDropSpawner::ColourFor(UCataclysmDropRoll::LoadGearRarityTable(), Rarity);
	TestEqual(TEXT("the helm's name is drawn in its rarity's colour"), Screen->PieceNameColourForTests(1 + HelmAt),
			  RarityColour);

	// CHOSEN: its row shows its ground, and the card fills.
	Screen->ClickPieceForTests(UCataclysmForgeLayout::ButtonNameFor(FCataclysmForgeTarget::Carried(HelmCell)));
	Expected[1 + HelmAt] += TEXT(" | chosen");
	TestEqual(TEXT("the chosen piece's row shows its ground, and only its"), Joined(Screen->PieceListForTests()),
			  Joined(Expected));

	TestEqual(TEXT("the card names the piece and its level"), Screen->CardNameForTests(),
			  FString::Printf(TEXT("%s +3"), *HelmEntry.Name));
	TestEqual(TEXT("the card's name is in the rarity's colour"), Screen->CardNameColourForTests(), RarityColour);
	TestTrue(TEXT("the card's grey line names the residue"), Screen->CardSubForTests().Contains(TEXT("residue 40")));

	const TArray<FCataclysmCraftLine> Drawn = Screen->CardLinesForTests();
	const TArray<FCataclysmCraftLine>& Made = Screen->Card().Lines;
	TestEqual(TEXT("the card draws one line widget per line CardFor made"), Drawn.Num(), Made.Num());
	for (int32 Index = 0; Index < FMath::Min(Drawn.Num(), Made.Num()); ++Index)
	{
		TestEqual(FString::Printf(TEXT("line %d's words"), Index), Drawn[Index].Left, Made[Index].Left);
		TestEqual(FString::Printf(TEXT("line %d's note"), Index), Drawn[Index].Right, Made[Index].Right);
		TestTrue(FString::Printf(TEXT("line %d's kind"), Index), Drawn[Index].Kind == Made[Index].Kind);
	}
	// AND WHAT CardFor MADE IS THE MOCKS' SHAPE: affixes with tier and roll, the empty socket marked empty.
	if (TestEqual(TEXT("headings and lines: affixes (1 + 2), sockets (1 + 1)"), Made.Num(), 5))
	{
		TestTrue(TEXT("the first heading is the affixes'"), Made[0].Kind == ECataclysmCraftLineKind::Heading
				 && Made[0].Left.StartsWith(TEXT("AFFIXES")));
		TestEqual(TEXT("the first affix's note"), Made[1].Right, FString(TEXT("tier 2, roll 50%")));
		TestEqual(TEXT("the second affix's note"), Made[2].Right, FString(TEXT("tier 4, roll 50%")));
		TestFalse(TEXT("an affix's words do not repeat its tier"), Made[1].Left.Contains(TEXT("(tier")));
		TestEqual(TEXT("the sockets' heading"), Made[3].Left, FString(TEXT("SOCKETS")));
		TestEqual(TEXT("the empty socket is marked empty"), Made[4].Right, FString(TEXT("empty")));
	}
	AddInfo(FString::Printf(TEXT("LIST AND CARD: %d list rows; card '%s' with %d lines; '%s'"),
							Screen->PieceListForTests().Num(), *Screen->CardNameForTests(), Drawn.Num(),
							Drawn.Num() > 1 ? *Drawn[1].Left : TEXT("")));
	return true;
}

#endif // WITH_AUTOMATION_TESTS
