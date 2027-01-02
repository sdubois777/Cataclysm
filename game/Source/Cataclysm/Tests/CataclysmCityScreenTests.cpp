// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "Character/CataclysmPassiveTree.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "Data/CataclysmCityUpgradeMapping.h"
#include "DayClock/CataclysmDayClock.h"
#include "Empire/CataclysmDungeonModifier.h"
#include "Empire/CataclysmEmpireRun.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Interface/CataclysmCityScreenLayout.h"
#include "Interface/CataclysmCityScreenWidget.h"
#include "Interface/CataclysmEmpireMapLayout.h"
#include "Interface/CataclysmEmpireMapWidget.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/ScopeExit.h"
#include "Player/CataclysmEmpireTree.h"
#include "Player/CataclysmGameInstance.h"
#include "Player/CataclysmPlayerState.h"
#include "Save/CataclysmSavePartition.h"
#include "Save/CataclysmSaveWriter.h"
#include "Tests/CataclysmTestWorld.h"
#include "Tests/CataclysmTestRun.h"

/**
 * Tests for the city screen, issue #42.
 *
 * WHAT THEY CANNOT CHECK, AND IT IS THE THING THAT MATTERS MOST. The automation
 * test command in `tools/unreal_build.py` passes `-nullrhi`, so nothing is drawn
 * and no test here can say whether the screen is legible, whether a player can
 * find the upgrade they came for, or whether the greyed rows read as
 * unfinished work rather than as a broken screen. **Somebody has to look.**
 *
 * WHICH IS WHY MOST OF THEM ARE ABOUT `UCataclysmCityScreenLayout` RATHER THAN
 * THE WIDGET, the same arrangement `CataclysmEmpireScreenTests.cpp` is in and
 * for the same reason: a widget in a headless test has no Widget Blueprint, so
 * every one of its `BindWidget` properties is null and it draws nothing at all.
 * Everything that can be decided without a screen is in the layout class so that
 * it can be covered.
 *
 * TWO THINGS ARE TESTED ON THE WIDGETS ANYWAY, because neither needs a drawn
 * child: pressing an upgrade buys it, and clicking a city on the empire overview
 * picks the right city.
 */

namespace CataclysmCityScreenTest
{
	UCataclysmEmpireRun* MakeRun(int32 LethalityRung = 0)
	{
		UCataclysmEmpireRun* Run = NewObject<UCataclysmEmpireRun>();
		const CataclysmTestRun::FBuiltAsWritten BuiltAsWritten1; // Issue #2928: the Cataclysms this run faces are named.
		Run->Begin(/* InSeed */ 4242, ECataclysmSurgeMode::Static,
				   LethalityRung);
		return Run;
	}

	/** Puts a dungeon on a city with a chosen timer, without waiting for a
	 *  surge to roll one. */
	void PlaceDungeon(UCataclysmEmpireRun& Run, int32 CityId, int32 DungeonId,
					  int32 Floors, float ResolveDays)
	{
		FCataclysmDungeon Dungeon;
		Dungeon.DungeonId = DungeonId;
		Dungeon.CityId = CityId;
		Dungeon.Floors = Floors;
		Dungeon.ResolveDays = ResolveDays;

		Run.Dungeons.Add(Dungeon);
		Run.Clock->AddDungeon(DungeonId, Floors);
		Run.Clock->SetResolveDays(DungeonId, ResolveDays);
	}

	/**
	 * Gold enough for any upgrade at any tier, so a test of another rule is not
	 * refused for gold. Since issue #2742's second slice an upgrade costs gold;
	 * `Cataclysm.CityUpgradePrice.` tests the price and what is missing.
	 */
	constexpr int64 PlentyOfGold = 100000000;

	/** The offers a city has, or an empty list, to a character holding plenty of gold. */
	TArray<FCataclysmCityUpgradeOffer> Offers(const UCataclysmEmpireRun* Run,
											  int32 CityId)
	{
		return UCataclysmCityScreenLayout::OffersFor(nullptr, Run, CityId, PlentyOfGold);
	}

	int32 CountBuyable(const TArray<FCataclysmCityUpgradeOffer>& List)
	{
		int32 Found = 0;
		for (const FCataclysmCityUpgradeOffer& Offer : List)
		{
			if (Offer.bCanBuy)
			{
				++Found;
			}
		}
		return Found;
	}

	/** The first upgrade the city could actually buy, or `NAME_None`. */
	FName FirstBuyable(const TArray<FCataclysmCityUpgradeOffer>& List)
	{
		for (const FCataclysmCityUpgradeOffer& Offer : List)
		{
			if (Offer.bCanBuy)
			{
				return Offer.RowName;
			}
		}
		return NAME_None;
	}

	/**
	 * A world whose character holds `Gold` in its lethality mode's account, with `Run` on its game instance: what a
	 * purchase needs since issue #2742's second slice, when an upgrade began to cost gold. A Standard offline
	 * character; the test's account slot (`_AutomationTest`) is deleted first, so no other test's gold is read.
	 */
	UWorld* MakeWorldHolding(int64 Gold, UCataclysmEmpireRun* Run)
	{
		FCataclysmCharacterPartition Partition;
		Partition.Lethality = ECataclysmLethality::Standard;
		Partition.Population = ECataclysmPopulation::Offline;
		const FString Slot = UCataclysmGameInstance::AccountSlotFor(Partition);
		if (UGameplayStatics::DoesSaveGameExist(Slot, UCataclysmSaveWriter::UserIndex))
		{
			UGameplayStatics::DeleteGameInSlot(Slot, UCataclysmSaveWriter::UserIndex);
		}

		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!World)
		{
			return nullptr;
		}
		UCataclysmGameInstance* Instance = NewObject<UCataclysmGameInstance>();
		World->SetGameInstance(Instance);
		Instance->EmpireRun = Run;

		ACataclysmPlayerState* State = World->SpawnActor<ACataclysmPlayerState>();
		APlayerController* Controller = World->SpawnActor<APlayerController>();
		ACataclysmPlayerCharacter* Character =
			World->SpawnActor<ACataclysmPlayerCharacter>(FVector::ZeroVector, FRotator::ZeroRotator);
		if (State && Controller && Character)
		{
			Controller->SetPlayerState(State);
			Controller->Possess(Character);
			State->SetIdentity(TEXT("Builder"), Partition);
		}
		Instance->BankGold(Partition, Gold);
		return World;
	}
}

// ---------------------------------------------------------------------------
// What the three labels say
// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmCityScreenStatusTest,
	"Cataclysm.CityScreen.TheHeadingAndStatusDescribeTheCity",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmCityScreenStatusTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmCityScreenTest;

	UCataclysmEmpireRun* Run = MakeRun();

	// CITY 0 IS ON THE RIM, so it is an Outpost and it is exposed. Both are
	// properties of the lattice rather than of this test.
	const FString Title = UCataclysmCityScreenLayout::TitleTextFor(Run, 0);
	const FString Status = UCataclysmCityScreenLayout::StatusTextFor(Run, 0);

	TestEqual(TEXT("the heading is the city's name"), Title,
			  Run->Map->Find(0)->Name);

	TestTrue(TEXT("the status names the tier"), Status.Contains(TEXT("Outpost")));
	TestTrue(TEXT("and how much defence is left"),
			 Status.Contains(TEXT("defence")));
	TestTrue(TEXT("and how many people"), Status.Contains(TEXT("people")));
	TestTrue(TEXT("and that a rim city is exposed"),
			 Status.Contains(TEXT("exposed")));

	// AN INTERIOR CITY IS SEALED. The Pillar is behind everything.
	const FString Sealed =
		UCataclysmCityScreenLayout::StatusTextFor(Run, Run->Map->PillarId);

	TestTrue(TEXT("the Pillar is sealed behind the frontier"),
			 Sealed.Contains(TEXT("sealed behind the frontier")));

	// WITH NO RUN IT SAYS WHY IT IS EMPTY rather than showing a blank panel,
	// which reads as broken.
	const FString NoRun = UCataclysmCityScreenLayout::TitleTextFor(nullptr, 0);

	TestTrue(TEXT("with no run the heading says how to start one"),
			 NoRun.Contains(TEXT("Cataclysm.EmpireBegin")));

	TestEqual(TEXT("and there is no status to give"),
			  UCataclysmCityScreenLayout::StatusTextFor(nullptr, 0), FString());

	// AND A CITY THAT DOES NOT EXIST IS THE SAME CASE.
	TestTrue(TEXT("city 99 says the same"),
			 UCataclysmCityScreenLayout::TitleTextFor(Run, 99)
				 .Contains(TEXT("No city")));

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmCityScreenFallenTest,
	"Cataclysm.CityScreen.AFallenCitySaysSoInsteadOfGivingNumbers",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmCityScreenFallenTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmCityScreenTest;

	UCataclysmEmpireRun* Run = MakeRun();

	Run->Map->Fall(0);

	const FString Status = UCataclysmCityScreenLayout::StatusTextFor(Run, 0);

	// A FALLEN CITY IS NOT A DESTROYED ONE. Saying it can be retaken is the
	// difference between a setback and a loss, and a defence figure of zero
	// would say neither.
	TestTrue(TEXT("it says the city has fallen"),
			 Status.Contains(TEXT("Fallen")));
	TestTrue(TEXT("and that it can be retaken"),
			 Status.Contains(TEXT("retaken")));
	TestFalse(TEXT("and gives no defence figure"),
			  Status.Contains(TEXT("defence")));

	// AND NOTHING CAN BE BOUGHT THERE.
	const TArray<FCataclysmCityUpgradeOffer> List = Offers(Run, 0);

	if (!TestEqual(TEXT("all twenty-four are still listed"), List.Num(), 24))
	{
		return false;
	}

	TestEqual(TEXT("and none of them can be bought"), CountBuyable(List), 0);

	TestTrue(TEXT("each says the city has fallen"),
			 List[0].Refusal.Contains(TEXT("fallen")));

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmCityScreenVoidStacksTest,
	"Cataclysm.CityScreen.AStandingCitysStatusCountsItsVoidStacksOutOfTen",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmCityScreenVoidStacksTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmCityScreenTest;

	UCataclysmEmpireRun* Run = MakeRun();

	// THE CONTROL FIRST: A CITY THE VOID HAS NOT TOUCHED NEVER MENTIONS IT.
	const FString Before = UCataclysmCityScreenLayout::StatusTextFor(Run, 0);
	TestFalse(TEXT("CONTROL: a city with no stacks never mentions the Void"),
			  Before.Contains(TEXT("Void")));

	TestFalse(TEXT("set-up: four stacks do not fell city 0"), Run->Map->AddVoidStacks(0, 4));

	const FString Status = UCataclysmCityScreenLayout::StatusTextFor(Run, 0);

	TestTrue(TEXT("the status counts its stacks out of ten"),
			 Status.Contains(TEXT("Void stacks 4 / 10")));

	// ONE PART ADDED AND NOTHING ELSE MOVED.
	TestEqual(TEXT("and is otherwise exactly what it was"),
			  Status.Replace(TEXT("   Void stacks 4 / 10"), TEXT("")), Before);

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmCityScreenFallenVoidStacksTest,
	"Cataclysm.CityScreen.AFallenCityNamesItsVoidStacksAndThatRetakingClearsThem",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmCityScreenFallenVoidStacksTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmCityScreenTest;

	UCataclysmEmpireRun* Run = MakeRun();

	if (!TestFalse(TEXT("set-up: four stacks do not fell city 0"), Run->Map->AddVoidStacks(0, 4))
		|| !TestTrue(TEXT("set-up: city 0 falls"), Run->Map->Fall(0))
		|| !TestTrue(TEXT("set-up: city 1 falls with no stacks"), Run->Map->Fall(1))
		|| !TestTrue(TEXT("set-up: ten stacks erase city 3"), Run->Map->AddVoidStacks(3, 10)))
	{
		return false;
	}

	const FString Status = UCataclysmCityScreenLayout::StatusTextFor(Run, 0);

	TestTrue(TEXT("it says the city has fallen"), Status.Contains(TEXT("Fallen")));
	TestTrue(TEXT("names the stacks it holds"), Status.Contains(TEXT("4 Void stacks")));
	TestTrue(TEXT("and that retaking it clears them"),
			 Status.Contains(TEXT("retaking it clears them")));
	TestFalse(TEXT("and still gives no defence figure"), Status.Contains(TEXT("defence")));

	// THE CONTROL: A CITY FALLEN WITH NO STACKS READS AS IT ALWAYS DID. AN ERASED ONE SAYS HOW MANY IT HAD, since
	// 2026-12-30, so a player who last saw it with fewer than ten can tell why.
	TestEqual(TEXT("CONTROL: a city fallen with no stacks reads as before"),
			  UCataclysmCityScreenLayout::StatusTextFor(Run, 1),
			  FString(TEXT("Fallen. Nothing can be built here until it is retaken.")));
	TestEqual(TEXT("an erased city names its ten stacks"),
			  UCataclysmCityScreenLayout::StatusTextFor(Run, 3),
			  FString(TEXT("Erased by the Void with 10 Void stacks. It can never be retaken.")));

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmCityScreenSlotsTest,
	"Cataclysm.CityScreen.TheSlotLineCountsWhatIsFilledOfWhatIsAvailable",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmCityScreenSlotsTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmCityScreenTest;

	UCataclysmEmpireRun* Standard = MakeRun(0);

	TestEqual(TEXT("a fresh city on Standard has none of three filled"),
			  UCataclysmCityScreenLayout::SlotsTextFor(Standard, 0),
			  TEXT("0 of 3 upgrade slots filled."));

	const FName First = FirstBuyable(Offers(Standard, 0));
	if (!TestNotEqual(TEXT("there is something to buy"), First, FName(NAME_None)))
	{
		return false;
	}

	Standard->BuyCityUpgrade(
		0, UCataclysmCityUpgradeMapping::MakeFromTable(First));

	TestEqual(TEXT("buying one fills a slot"),
			  UCataclysmCityScreenLayout::SlotsTextFor(Standard, 0),
			  TEXT("1 of 3 upgrade slots filled."));

	// HERETIC GIVES A CITY TWO SLOTS INSTEAD OF THREE, and the line has to say
	// two rather than three or a player would plan for a slot they do not have.
	UCataclysmEmpireRun* Heretic = MakeRun(2);

	TestEqual(TEXT("on Heretic a city has two"),
			  UCataclysmCityScreenLayout::SlotsTextFor(Heretic, 0),
			  TEXT("0 of 2 upgrade slots filled."));

	return true;
}

// ---------------------------------------------------------------------------
// What is standing on the city
// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmCityScreenDungeonsTest,
	"Cataclysm.CityScreen.DungeonsAreListedSoonestToBiteFirst",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmCityScreenDungeonsTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmCityScreenTest;

	UCataclysmEmpireRun* Run = MakeRun();

	const int32 CityId = Run->Map->PillarId;

	TestEqual(TEXT("nothing is standing on it to begin with"),
			  UCataclysmCityScreenLayout::DungeonLinesFor(Run, CityId).Num(), 0);

	TestEqual(TEXT("and the heading says so"),
			  UCataclysmCityScreenLayout::DungeonHeading(0),
			  TEXT("Nothing is standing on this city"));

	// PLACED OUT OF ORDER ON PURPOSE. The whole reason to open a city is to
	// decide whether it is about to be bitten and by what, so the most urgent
	// threat must not be buried under two that are weeks away.
	PlaceDungeon(*Run, CityId, /* DungeonId */ 700, /* Floors */ 30,
				 /* ResolveDays */ 40.0f);
	PlaceDungeon(*Run, CityId, /* DungeonId */ 701, /* Floors */ 12,
				 /* ResolveDays */ 9.0f);
	PlaceDungeon(*Run, CityId, /* DungeonId */ 702, /* Floors */ 20,
				 /* ResolveDays */ 25.0f);

	const TArray<FString> Lines =
		UCataclysmCityScreenLayout::DungeonLinesFor(Run, CityId);

	if (!TestEqual(TEXT("three dungeons are listed"), Lines.Num(), 3))
	{
		return false;
	}

	// THE ONE DUE IN NINE DAYS IS FIRST, and it is the 12 floor one, so the
	// order is checked by a fact that is not the number being sorted on.
	TestTrue(TEXT("the soonest to bite is first"),
			 Lines[0].Contains(TEXT("12 floors")));
	TestTrue(TEXT("and it says how long is left"),
			 Lines[0].Contains(TEXT("9 days until it bites")));

	TestTrue(TEXT("the one due in 25 days is second"),
			 Lines[1].Contains(TEXT("20 floors")));
	TestTrue(TEXT("and the one due in 40 days is last"),
			 Lines[2].Contains(TEXT("30 floors")));

	TestEqual(TEXT("the heading counts them"),
			  UCataclysmCityScreenLayout::DungeonHeading(3),
			  TEXT("3 dungeons are standing on this city"));

	TestEqual(TEXT("and says one rather than 1 dungeons"),
			  UCataclysmCityScreenLayout::DungeonHeading(1),
			  TEXT("1 dungeon is standing on this city"));

	return true;
}

// ---------------------------------------------------------------------------
// What the city can build
// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmCityScreenOffersTest,
	"Cataclysm.CityScreen.EveryUpgradeIsShownAndOnlyTheBuiltOnesCanBeBought",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmCityScreenOffersTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmCityScreenTest;

	UCataclysmEmpireRun* Run = MakeRun();

	const TArray<FCataclysmCityUpgradeOffer> List = Offers(Run, 0);

	// THE GUARD AGAINST THIS TEST BEING VACUOUS. Every count below is taken from
	// this list, so an empty one -- which is what a missing DataTable gives --
	// would make all of them pass while checking nothing.
	if (!TestEqual(TEXT("every upgrade in the table is shown"), List.Num(), 24))
	{
		return false;
	}

	// EVERY BUILT UPGRADE BUT THE CLEANSE, WHICH IS WHAT THE RULES SAY IS BUILT. Read from the rules as well
	// as written out, so the two cannot part company and neither can drift
	// unnoticed. The cleanse is built since issue #2838 and offered only from
	// difficulty tier 3; this run is at tier 1.
	TestEqual(TEXT("a fresh city at tier 1 can buy every built upgrade but the cleanse"),
			  CountBuyable(List),
			  UCataclysmCityUpgradeRules::BuiltEffectCount() - 1);

	TestEqual(TEXT("which is nineteen"), CountBuyable(List), 19);

	// AND THE OTHER FIVE SAY WHY NOT, in the same words the console command
	// and a refused purchase use: four not built, and the cleanse below its
	// difficulty tier.
	int32 NotBuilt = 0;
	int32 BelowItsTier = 0;

	for (const FCataclysmCityUpgradeOffer& Offer : List)
	{
		if (Offer.bCanBuy)
		{
			TestEqual(*FString::Printf(TEXT("%s has no refusal"),
									   *Offer.RowName.ToString()),
					  Offer.Refusal, FString());
			continue;
		}

		if (Offer.EffectKind == ECataclysmCityUpgradeEffect::CleanseEveryCity)
		{
			++BelowItsTier;
			TestEqual(TEXT("the cleanse says the difficulty tier it is offered from"), Offer.Refusal,
					  FString(TEXT("Available from difficulty tier 3.")));
			continue;
		}

		++NotBuilt;

		TestEqual(*FString::Printf(TEXT("%s says its effect is not built"),
								   *Offer.RowName.ToString()),
				  Offer.Refusal,
				  UCataclysmCityUpgradeRules::ResultText(
					  ECataclysmCityUpgradeResult::EffectNotBuiltYet));
	}

	TestEqual(TEXT("four do nothing yet"), NotBuilt, 4);
	TestEqual(TEXT("and the cleanse waits for difficulty tier 3"), BelowItsTier, 1);

	// NINETEEN, FOUR AND ONE ARE ALL TWENTY-FOUR. Without this a count could
	// drift in both directions at once and neither figure above would notice.
	TestEqual(TEXT("and the three counts are the whole sheet"),
			  CountBuyable(List) + NotBuilt + BelowItsTier, 24);

	// EVERY OFFER CARRIES THE SENTENCE A DESIGNER WROTE, rather than a
	// description this screen invented.
	for (const FCataclysmCityUpgradeOffer& Offer : List)
	{
		TestFalse(*FString::Printf(TEXT("%s has its effect text"),
								   *Offer.RowName.ToString()),
				  Offer.Effect.IsEmpty());
	}

	// AND THE HEADING OVER THE UNBUILT ONES COUNTS THEM AND SAYS WHY THEY ARE
	// THERE, because a block of greyed rows with no explanation reads as a
	// broken screen.
	const FString Heading = UCataclysmCityScreenLayout::NotBuiltHeading(5);

	TestTrue(TEXT("the heading counts them"), Heading.Contains(TEXT("5")));
	TestTrue(TEXT("and says they do nothing yet"),
			 Heading.Contains(TEXT("do nothing yet")));

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmCityScreenHeldTest,
	"Cataclysm.CityScreen.AnUpgradeAlreadyBoughtIsListedRatherThanOfferedAgain",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmCityScreenHeldTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmCityScreenTest;

	UCataclysmEmpireRun* Run = MakeRun();

	TestEqual(TEXT("a fresh city has bought nothing"),
			  UCataclysmCityScreenLayout::HeldLinesFor(Run, 0).Num(), 0);

	const FName Bought = FirstBuyable(Offers(Run, 0));
	if (!TestNotEqual(TEXT("there is something to buy"), Bought,
					  FName(NAME_None)))
	{
		return false;
	}

	Run->BuyCityUpgrade(0,
						UCataclysmCityUpgradeMapping::MakeFromTable(Bought));

	const TArray<FString> Held =
		UCataclysmCityScreenLayout::HeldLinesFor(Run, 0);

	if (!TestEqual(TEXT("it is listed under what the city has"), Held.Num(), 1))
	{
		return false;
	}

	// THE SENTENCE THE DESIGNER WROTE, not the row name and not the effect
	// enum's name.
	TestEqual(TEXT("described in the workbook's own words"), Held[0],
			  UCataclysmCityUpgradeMapping::EffectTextFor(Bought));

	// AND IT IS NOT OFFERED A SECOND TIME.
	const TArray<FCataclysmCityUpgradeOffer> After = Offers(Run, 0);

	TestEqual(TEXT("one fewer can be bought"), CountBuyable(After), 18);

	for (const FCataclysmCityUpgradeOffer& Offer : After)
	{
		if (Offer.RowName != Bought)
		{
			continue;
		}

		TestTrue(TEXT("the bought one is marked as held"), Offer.bHeld);
		TestFalse(TEXT("and cannot be bought again"), Offer.bCanBuy);
		TestEqual(TEXT("and says the city already has it"), Offer.Refusal,
				  UCataclysmCityUpgradeRules::ResultText(
					  ECataclysmCityUpgradeResult::AlreadyBought));
	}

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmCityScreenFullTest,
	"Cataclysm.CityScreen.AFullCityOffersNothingAndSaysWhy",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmCityScreenFullTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmCityScreenTest;

	UCataclysmEmpireRun* Run = MakeRun();

	// THREE PURCHASES FILL AN ORDINARY CITY.
	for (int32 Spent = 0; Spent < 3; ++Spent)
	{
		const FName Next = FirstBuyable(Offers(Run, 0));
		if (!TestNotEqual(TEXT("there is another upgrade to buy"), Next,
						  FName(NAME_None)))
		{
			return false;
		}

		TestEqual(TEXT("and buying it goes through"),
				  Run->BuyCityUpgrade(
					  0, UCataclysmCityUpgradeMapping::MakeFromTable(Next)),
				  ECataclysmCityUpgradeResult::Bought);
	}

	TestEqual(TEXT("the city is full"),
			  UCataclysmCityScreenLayout::SlotsTextFor(Run, 0),
			  TEXT("3 of 3 upgrade slots filled."));

	const TArray<FCataclysmCityUpgradeOffer> List = Offers(Run, 0);

	TestEqual(TEXT("nothing more can be bought"), CountBuyable(List), 0);

	// AND THE REASON IS THE SLOTS RATHER THAN THE EFFECT. An upgrade that IS
	// built and is not held has to say the slots are full, or a player would
	// think the game had run out of upgrades.
	int32 SaidFull = 0;

	for (const FCataclysmCityUpgradeOffer& Offer : List)
	{
		// THE CLEANSE IS SET ASIDE: at tier 1 it says its difficulty tier, which
		// is checked before the slots (issue #2838).
		if (Offer.bHeld
			|| !UCataclysmCityUpgradeRules::IsBuilt(Offer.EffectKind)
			|| Offer.EffectKind == ECataclysmCityUpgradeEffect::CleanseEveryCity)
		{
			continue;
		}

		++SaidFull;

		TestEqual(*FString::Printf(TEXT("%s says the slots are full"),
								   *Offer.RowName.ToString()),
				  Offer.Refusal,
				  UCataclysmCityUpgradeRules::ResultText(
					  ECataclysmCityUpgradeResult::NoSlotsLeft));
	}

	TestEqual(TEXT("the sixteen built upgrades it did not buy say so"), SaidFull,
			  16);

	return true;
}

/**
 * A besieged city's upgrades are greyed and say why. With a Siege dungeon on city 0, every built upgrade is refused
 * with the run's own sentence for a besieged city -- not "Refused.", which it fell to until issue #2742's second
 * slice -- on a greyed button; pressing one spends nothing and the screen's refusal line shows the same sentence. City
 * 1, with no Siege, can still buy every built upgrade. The coordinating session's request of 2026-11-18. Prints
 * "BESIEGED".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmCityScreenBesiegedTest,
	"Cataclysm.CityScreen.ABesiegedCitysUpgradesAreGreyedAndSayWhy",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmCityScreenBesiegedTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmCityScreenTest;

	UCataclysmEmpireRun* Run = MakeRun();
	PlaceDungeon(*Run, /* CityId */ 0, /* DungeonId */ 740, /* Floors */ 12, /* ResolveDays */ 20.0f);
	for (FCataclysmDungeon& Dungeon : Run->Dungeons)
	{
		if (Dungeon.DungeonId == 740)
		{
			Dungeon.SubType = ECataclysmDungeonSubType::Siege;
		}
	}
	if (!TestTrue(TEXT("set-up: city 0 is besieged"), Run->IsBesieged(0))
		|| !TestFalse(TEXT("set-up: and city 1 is not"), Run->IsBesieged(1)))
	{
		return false;
	}

	const FString Sentence =
		UCataclysmCityUpgradeRules::ResultText(ECataclysmCityUpgradeResult::CityIsBesieged);
	const TArray<FCataclysmCityUpgradeOffer> List = Offers(Run, 0);
	int32 Built = 0;
	int32 SaidBesieged = 0;
	FString Button;
	for (const FCataclysmCityUpgradeOffer& Offer : List)
	{
		// THE CLEANSE IS SET ASIDE: at tier 1 it says its difficulty tier, which is checked before the Siege
		// (issue #2838).
		if (!UCataclysmCityUpgradeRules::IsBuilt(Offer.EffectKind)
			|| Offer.EffectKind == ECataclysmCityUpgradeEffect::CleanseEveryCity)
		{
			continue;
		}
		++Built;
		SaidBesieged += Offer.bBesieged && !Offer.bCanBuy && Offer.Refusal == Sentence ? 1 : 0;
		if (Button.IsEmpty())
		{
			Button = UCataclysmCityScreenLayout::ButtonTextFor(Offer);
		}
	}

	// PRESSED ANYWAY, as a click on a button the city changed under: nothing is spent, and the refusal line says why.
	UCataclysmCityScreenWidget* Screen = NewObject<UCataclysmCityScreenWidget>();
	Screen->SetRunForTests(Run);
	Screen->SetCity(0);
	const FName Wanted = FirstBuyable(Offers(Run, 1));
	Screen->ClickOfferForTests(Wanted);

	AddInfo(FString::Printf(TEXT("BESIEGED: \"%s\"; %d of %d built upgrades say it; button \"%s\"; pressed, %d slot(s) "
								 "spent, the refusal line \"%s\"; city 1 can buy %d"),
							*Sentence, SaidBesieged, Built, *Button, Run->Map->Find(0)->Upgrades.Num(),
							*Screen->LastRefusal(), CountBuyable(Offers(Run, 1))));

	TestNotEqual(TEXT("a besieged city's refusal has words of its own"), Sentence, FString(TEXT("Refused.")));
	TestTrue(TEXT("naming the Siege"), Sentence.Contains(TEXT("Siege")));
	TestEqual(TEXT("set-up: the built upgrades but the cleanse"), Built, UCataclysmCityUpgradeRules::BuiltEffectCount() - 1);
	TestEqual(TEXT("every built upgrade is refused for the Siege, in that sentence"), SaidBesieged, Built);
	TestTrue(TEXT("on its button"), Button.EndsWith(TEXT("  --  ") + Sentence));
	TestEqual(TEXT("pressing one spends no slot"), Run->Map->Find(0)->Upgrades.Num(), 0);
	TestEqual(TEXT("and the screen's refusal line says why"), Screen->LastRefusal(), Sentence);
	TestEqual(TEXT("CONTROL: city 1, with no Siege, can buy every built upgrade but the cleanse"),
			  CountBuyable(Offers(Run, 1)), UCataclysmCityUpgradeRules::BuiltEffectCount() - 1);
	return true;
}

// ---------------------------------------------------------------------------
// The two things the widgets themselves can be asked
// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmCityScreenClickBuysTest,
	"Cataclysm.CityScreen.PressingAnUpgradeBuysItAndThenRefusesIt",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmCityScreenClickBuysTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmCityScreenTest;

	UCataclysmEmpireRun* Run = MakeRun();

	// IN A WORLD WHOSE CHARACTER HOLDS 25,000 GOLD, since issue #2742's second
	// slice: an upgrade costs 10,000 at tier 1, and pressing one with no gold
	// would be refused.
	UWorld* World = MakeWorldHolding(25000, Run);
	if (!TestNotNull(TEXT("set-up: a world whose character holds gold"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	// A WIDGET WITH NO WIDGET BLUEPRINT, its outer the world, so a purchase finds
	// the character's gold. Every `BindWidget` property is null, so nothing is
	// drawn and no label can be read -- but buying does not need a label, and
	// that is the half worth checking.
	UCataclysmCityScreenWidget* Screen =
		NewObject<UCataclysmCityScreenWidget>(World);

	Screen->SetRunForTests(Run);
	Screen->SetCity(0);

	TestEqual(TEXT("it is showing city 0"), Screen->ShownCityId(), 0);

	const FName Wanted = FirstBuyable(Offers(Run, 0));
	if (!TestNotEqual(TEXT("there is something to buy"), Wanted,
					  FName(NAME_None)))
	{
		return false;
	}

	TestEqual(TEXT("the city has bought nothing yet"),
			  Run->Map->Find(0)->Upgrades.Num(), 0);

	Screen->ClickOfferForTests(Wanted);

	// ON THE CITY'S BUILD LIST, since issue #2825: a purchase takes days to
	// build, so the slot is spent now and the upgrade is finished later.
	if (!TestEqual(TEXT("pressing it spends a slot"),
				   Run->Map->FreeUpgradeSlots(0), UCataclysmCityUpgradeRules::SlotsNormally - 1))
	{
		return false;
	}

	TestTrue(TEXT("on the upgrade that was pressed, now being built"),
			 Run->Map->Find(0)->IsBuilding(Wanted));

	int64 Left = -1;
	UCataclysmGameInstance::GoldHeldBy(World, Left);
	TestEqual(TEXT("and takes its 10,000 gold"), Left, static_cast<int64>(15000));

	// PRESSING IT AGAIN IS REFUSED AND THE REASON IS KEPT. Only a buyable
	// upgrade is given a button, so this can only happen when the city changed
	// underneath the screen -- but a player who presses something and sees
	// nothing happen would reasonably think the screen was broken.
	Screen->ClickOfferForTests(Wanted);

	TestEqual(TEXT("no second slot was spent"),
			  Run->Map->FreeUpgradeSlots(0), UCataclysmCityUpgradeRules::SlotsNormally - 1);

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmCityScreenMapClickTest,
	"Cataclysm.CityScreen.ClickingACityOnTheMapPicksThatCity",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmCityScreenMapClickTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmCityScreenTest;

	UCataclysmEmpireRun* Run = MakeRun();

	UCataclysmEmpireMapWidget* Map = NewObject<UCataclysmEmpireMapWidget>();
	Map->SetRunForTests(Run);
	Map->Refresh();

	TestEqual(TEXT("no city has been clicked yet"), Map->LastClickedCityId(),
			  INDEX_NONE);

	// THE PART OF A CLICK THAT CAN GO WRONG SILENTLY. Opening the screen needs a
	// player controller and a headless test has none, so what is checked here is
	// that a click on a particular box means a particular city -- which is what
	// `CityForButton` decides and what would send a player to the wrong city.
	Map->ClickCityForTests(7);

	TestEqual(TEXT("clicking city 7 picks city 7"), Map->LastClickedCityId(), 7);

	Map->ClickCityForTests(Run->Map->PillarId);

	TestEqual(TEXT("and clicking the Pillar picks the Pillar"),
			  Map->LastClickedCityId(), Run->Map->PillarId);

	// A CITY THAT DOES NOT EXIST CHANGES NOTHING, rather than sending the screen
	// to a city that is not there.
	Map->ClickCityForTests(99);

	TestEqual(TEXT("clicking nothing leaves the last choice alone"),
			  Map->LastClickedCityId(), Run->Map->PillarId);

	return true;
}

// ---------------------------------------------------------------------------
// What a dungeon does differently
// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmCityScreenDungeonSubTypeTest,
	"Cataclysm.CityScreen.ADungeonLineNamesItsSubType",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmCityScreenDungeonSubTypeTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmCityScreenTest;

	// **SINCE 2026-10-21 A QUEST DUNGEON'S SUB-TYPE SAYS WHICH CATACLYSM SENT
	// IT** -- a Death one is always a Horde, a Famine one always Sacrificial --
	// and a player choosing which dungeon to walk has to be able to see it. The
	// line leads with the sub-type in `SubTypeName`'s words.
	UCataclysmEmpireRun* Run = MakeRun();

	const int32 CityId = Run->Map->PillarId;

	PlaceDungeon(*Run, CityId, /* DungeonId */ 710, /* Floors */ 12,
				 /* ResolveDays */ 9.0f);
	PlaceDungeon(*Run, CityId, /* DungeonId */ 711, /* Floors */ 20,
				 /* ResolveDays */ 25.0f);
	PlaceDungeon(*Run, CityId, /* DungeonId */ 712, /* Floors */ 30,
				 /* ResolveDays */ 40.0f);

	// SET AFTER PLACING, on the run's own copies. `PlaceDungeon` leaves the
	// sub-type at `None`, which the third keeps.
	for (FCataclysmDungeon& Dungeon : Run->Dungeons)
	{
		if (Dungeon.DungeonId == 710)
		{
			Dungeon.SubType = ECataclysmDungeonSubType::Horde;
		}
		else if (Dungeon.DungeonId == 711)
		{
			Dungeon.SubType = ECataclysmDungeonSubType::CowLevel;
		}
	}

	const TArray<FString> Lines =
		UCataclysmCityScreenLayout::DungeonLinesFor(Run, CityId);

	if (!TestEqual(TEXT("three dungeons are listed"), Lines.Num(), 3))
	{
		return false;
	}

	TestEqual(TEXT("a Horde's line names it first"), Lines[0],
			  FString(TEXT("Horde, 12 floors, walk 12 days, 9 days until it bites")));

	// TWO WORDS, NOT THE IDENTIFIER, so the words are `SubTypeName`'s.
	TestEqual(TEXT("a Cow Level's line says Cow Level"), Lines[1],
			  FString(TEXT("Cow Level, 20 floors, walk 20 days, 25 days until it bites")));

	// THE CONTROL. A dungeon without a sub-type reads as every line did before
	// this layer, and does not say "None".
	TestEqual(TEXT("a dungeon with no sub-type adds nothing"), Lines[2],
			  FString(TEXT("30 floors, walk 30 days, 40 days until it bites")));

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmCityScreenHollowLinesTest,
	"Cataclysm.CityScreen.AHollowSaysWhatIsFinishedAndWhatItsNextHitAdds",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmCityScreenHollowLinesTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmCityScreenTest;

	// THE VOID'S QUEST DUNGEON IS A HOLLOW. Each hit adds more Void stacks than the
	// last. A player choosing which dungeon to walk has to see it.
	UCataclysmEmpireRun* Run = MakeRun();

	const int32 CityId = Run->Map->PillarId;

	// THREE HOLLOWS: one untouched; one that has hit once; one that has hit five
	// times. And a Horde, the control.
	PlaceDungeon(*Run, CityId, /* DungeonId */ 720, /* Floors */ 4,
				 /* ResolveDays */ 9.0f);
	PlaceDungeon(*Run, CityId, /* DungeonId */ 721, /* Floors */ 4,
				 /* ResolveDays */ 25.0f);
	PlaceDungeon(*Run, CityId, /* DungeonId */ 722, /* Floors */ 4,
				 /* ResolveDays */ 31.0f);
	PlaceDungeon(*Run, CityId, /* DungeonId */ 723, /* Floors */ 30,
				 /* ResolveDays */ 40.0f);

	for (FCataclysmDungeon& Dungeon : Run->Dungeons)
	{
		if (Dungeon.DungeonId < 720 || Dungeon.DungeonId > 723)
		{
			continue;
		}

		Dungeon.Type = ECataclysmDungeonType::Quest;
		Dungeon.SubType = (Dungeon.DungeonId == 723)
			? ECataclysmDungeonSubType::Horde
			: ECataclysmDungeonSubType::Hollow;
	}
	for (FCataclysmDungeonTimer& Timer : Run->Clock->Timers)
	{
		Timer.TimesResolved = Timer.DungeonId == 721 ? 1 : Timer.DungeonId == 722 ? 5 : 0;
	}

	const TArray<FString> Lines =
		UCataclysmCityScreenLayout::DungeonLinesFor(Run, CityId);

	if (!TestEqual(TEXT("four dungeons are listed"), Lines.Num(), 4))
	{
		return false;
	}

	TestEqual(TEXT("an untouched Hollow says its first hit adds one"), Lines[0],
			  FString(TEXT("Hollow Quest, 4 floors, walk 4 days, 9 days until it adds 1 Void stack")));
	TestEqual(TEXT("one that has hit once says its second hit adds two"), Lines[1],
			  FString(TEXT("Hollow Quest, 4 floors, walk 4 days, 25 days until it adds 2 Void stacks")));
	TestEqual(TEXT("one that has hit five times adds three"), Lines[2],
			  FString(TEXT("Hollow Quest, 4 floors, walk 4 days, 31 days until it adds 3 Void stacks")));

	// THE CONTROL. Any other dungeon's line is exactly as it was.
	TestEqual(TEXT("CONTROL: a Horde Quest dungeon's line has only its sub-type and kind"), Lines[3],
			  FString(TEXT("Horde Quest, 30 floors, walk 30 days, 40 days until it bites")));

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmCityScreenAscendantLinesTest,
	"Cataclysm.CityScreen.AnAscendantSaysHowManyEdictsItHoldsAndItsHeavenlyCore",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmCityScreenAscendantLinesTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmCityScreenTest;

	// **SINCE 2026-10-22 CELESTIAL'S QUEST DUNGEON IS AN ASCENDANT**, which adds an Edict a floor and has a Heavenly
	// Core on its last floor. Thirty floors deep it holds four Edicts there, the most there can be; one floor deep, one.
	UCataclysmEmpireRun* Run = MakeRun();
	const int32 CityId = Run->Map->PillarId;

	PlaceDungeon(*Run, CityId, /* DungeonId */ 730, /* Floors */ 30, /* ResolveDays */ 9.0f);
	PlaceDungeon(*Run, CityId, /* DungeonId */ 731, /* Floors */ 1, /* ResolveDays */ 25.0f);
	PlaceDungeon(*Run, CityId, /* DungeonId */ 732, /* Floors */ 30, /* ResolveDays */ 40.0f);

	for (FCataclysmDungeon& Dungeon : Run->Dungeons)
	{
		if (Dungeon.DungeonId < 730 || Dungeon.DungeonId > 732)
		{
			continue;
		}
		Dungeon.Type = ECataclysmDungeonType::Quest;
		Dungeon.SubType = (Dungeon.DungeonId == 732) ? ECataclysmDungeonSubType::Horde
													 : ECataclysmDungeonSubType::Ascendant;
	}

	const TArray<FString> Lines = UCataclysmCityScreenLayout::DungeonLinesFor(Run, CityId);
	if (!TestEqual(TEXT("three dungeons are listed"), Lines.Num(), 3))
	{
		return false;
	}

	const int32 Deepest = FMath::Min(UCataclysmDungeonModifierRules::AscendantMostEdicts,
									 UCataclysmDungeonModifierRules::EdictKeys().Num());
	TestEqual(TEXT("a deep Ascendant names as many Edicts as its last floor holds, and its Core"), Lines[0],
			  FString::Printf(TEXT("Ascendant Quest, 30 floors, %d Edicts by its last floor and a Heavenly Core, walk 30 days, "
								   "9 days until it bites"),
							  Deepest));
	TestEqual(TEXT("a one-floor Ascendant names one"), Lines[1],
			  FString(TEXT("Ascendant Quest, 1 floors, 1 Edict by its last floor and a Heavenly Core, walk 1 day, 25 days "
						   "until it bites")));

	// THE CONTROL. Any other dungeon's line is exactly as it was.
	TestEqual(TEXT("CONTROL: a Horde Quest dungeon's line has only its sub-type and kind"), Lines[2],
			  FString(TEXT("Horde Quest, 30 floors, walk 30 days, 40 days until it bites")));
	return true;
}

// EACH QUEST DUNGEON STANDING IS NAMED A QUEST DUNGEON WHERE THE PLAYER CHOOSES WHICH TO WALK. Issue #2800, from the
// owner's playtest of 2026-11-21, with two Elite Quest dungeons standing on two Outposts; ruled by the coordinating
// session the same day: "Elite Quest, 22 floors, 7 days until it bites", for a Quest dungeon only. The scene is the
// owner's: two Elite Quest dungeons, each on its own city, and an Elite Basic dungeon beside the second, the control.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmCityScreenQuestKindTest,
	"Cataclysm.CityScreen.EachQuestDungeonStandingIsNamedAQuestDungeon",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmCityScreenQuestKindTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmCityScreenTest;

	// TWO CITIES WITH NOTHING STANDING ON THEM YET, so each list holds only what this test places.
	UCataclysmEmpireRun* Run = MakeRun();
	TArray<int32> Empty;
	for (const FCataclysmCity& City : Run->Map->Cities)
	{
		if (Empty.Num() < 2 && Run->DungeonsOn(City.CityId).IsEmpty())
		{
			Empty.Add(City.CityId);
		}
	}
	if (!TestEqual(TEXT("set-up: two cities with nothing standing on them"), Empty.Num(), 2))
	{
		return false;
	}
	const int32 First = Empty[0];
	const int32 Second = Empty[1];

	PlaceDungeon(*Run, First, /* DungeonId */ 740, /* Floors */ 22, /* ResolveDays */ 7.0f);
	PlaceDungeon(*Run, Second, /* DungeonId */ 741, /* Floors */ 23, /* ResolveDays */ 15.0f);
	PlaceDungeon(*Run, Second, /* DungeonId */ 742, /* Floors */ 9, /* ResolveDays */ 30.0f);
	for (FCataclysmDungeon& Dungeon : Run->Dungeons)
	{
		if (Dungeon.DungeonId >= 740 && Dungeon.DungeonId <= 742)
		{
			Dungeon.Type = Dungeon.DungeonId == 742 ? ECataclysmDungeonType::Basic : ECataclysmDungeonType::Quest;
			Dungeon.SubType = ECataclysmDungeonSubType::Elite;
			// SENT BY DEATH, all but the first, which names nobody. Since 2026-12-23 a Quest dungeon's line ends with whose
			// last boss its clear weakens.
			Dungeon.Cataclysm = Dungeon.DungeonId == 740 ? ECataclysmType::None : ECataclysmType::Death;
		}
	}

	const TArray<FString> OnTheFirst = UCataclysmCityScreenLayout::DungeonLinesFor(Run, First);
	const TArray<FString> OnTheSecond = UCataclysmCityScreenLayout::DungeonLinesFor(Run, Second);
	if (!TestEqual(TEXT("set-up: one dungeon on the first city"), OnTheFirst.Num(), 1)
		|| !TestEqual(TEXT("set-up: two on the second, the Quest dungeon first, sooner to bite"), OnTheSecond.Num(), 2))
	{
		return false;
	}

	AddInfo(FString::Printf(TEXT("QUEST DUNGEON LINES: first city \"%s\"; second city \"%s\" and \"%s\""),
							*OnTheFirst[0], *OnTheSecond[0], *OnTheSecond[1]));
	TestEqual(TEXT("the Quest dungeon on the first city is named a Quest dungeon"), OnTheFirst[0],
			  FString(TEXT("Elite Quest, 22 floors, walk 22 days, 7 days until it bites")));
	TestEqual(TEXT("and so is the one on the second"), OnTheSecond[0],
			  FString(TEXT("Elite Quest, 23 floors, walk 23 days, 15 days until it bites, its Abomination of its base strength. Clearing it takes the strength of one "
						   "ordinary dungeon off the last boss of Death.")));
	TestEqual(TEXT("CONTROL: the Basic dungeon beside it names its sub-type only"), OnTheSecond[1],
			  FString(TEXT("Elite, 9 floors, walk 9 days, 30 days until it bites")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmCityScreenLeftEdictTest,
	"Cataclysm.CityScreen.ACitysStatusNamesTheEdictLeftOnItAndTheDaysLeft",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmCityScreenLeftEdictTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmCityScreenTest;

	UCataclysmEmpireRun* Run = MakeRun();
	const FName Silence(TEXT("Celestial_Edict_of_Silence"));
	const FName Tithe(TEXT("Celestial_Forced_Tithes"));

	// THE CONTROL FIRST: A CITY CARRYING NO EDICT NEVER MENTIONS ONE.
	const FString Before = UCataclysmCityScreenLayout::StatusTextFor(Run, 0);
	TestFalse(TEXT("CONTROL: a city carrying none never mentions an Edict"), Before.Contains(TEXT("Edict")));

	// LEFT TODAY: ALL THIRTY DAYS.
	TestTrue(TEXT("set-up: an Edict is left on city 0"), Run->Map->LeaveEdict(0, Silence, Run->Day()));
	const FString Status = UCataclysmCityScreenLayout::StatusTextFor(Run, 0);
	TestTrue(TEXT("the status names it and its days"), Status.Contains(TEXT("Edict of Silence, 30 days left")));
	TestEqual(TEXT("and is otherwise exactly what it was"),
			  Status.Replace(TEXT("   Edict of Silence, 30 days left"), TEXT("")), Before);

	// LEFT TWENTY-NINE DAYS AGO: ONE DAY.
	TestTrue(TEXT("set-up: another is left on city 1"), Run->Map->LeaveEdict(1, Tithe, Run->Day() - 29));
	TestTrue(TEXT("the Edict of Tithe with a day left"),
			 UCataclysmCityScreenLayout::StatusTextFor(Run, 1).Contains(TEXT("Edict of Tithe, 1 day left")));

	// LEFT THIRTY DAYS AGO: GONE.
	const FString Untouched = UCataclysmCityScreenLayout::StatusTextFor(Run, 2);
	TestTrue(TEXT("set-up: one is left on city 2 thirty days ago"), Run->Map->LeaveEdict(2, Silence, Run->Day() - 30));
	TestEqual(TEXT("once its days have run out the status says nothing of it"),
			  UCataclysmCityScreenLayout::StatusTextFor(Run, 2), Untouched);
	return true;
}

/**
 * The city screen's line for each dungeon names the days the run charges to walk it, as the empire map's does: the
 * owner, 2026-12-03, "Go ahead and add that line to the dungeons then", and the coordinating session's ASK 2 the same
 * day. An ordinary dungeon, a Hollow and an Ascendant, each storing its walk as a surge would, read with no tree
 * and with Pacing at 10 and Fleet Footed held, which leave 0.99^10 x 0.88 = 0.7959 of a walk (0.975^10 x 0.88 = 0.6832
 * until the owner set Pacing at 1% a point on 2026-12-17). None of the three reaches half its floors. Prints
 * "CITY WALK LINE".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmCityScreenWalkTest,
	"Cataclysm.CityScreen.EachDungeonLineOnTheCityScreenShowsTheWalkTheRunCharges",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmCityScreenWalkTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmCityScreenTest;

	UCataclysmEmpireRun* Run = MakeRun();
	const int32 CityId = Run->Map->PillarId;
	Run->Dungeons.Empty();
	Run->Clock->Timers.Empty();

	PlaceDungeon(*Run, CityId, /* DungeonId */ 750, /* Floors */ 22, /* ResolveDays */ 9.0f);
	PlaceDungeon(*Run, CityId, /* DungeonId */ 751, /* Floors */ 4, /* ResolveDays */ 25.0f);
	PlaceDungeon(*Run, CityId, /* DungeonId */ 752, /* Floors */ 30, /* ResolveDays */ 40.0f);
	for (FCataclysmDungeon& Dungeon : Run->Dungeons)
	{
		Dungeon.WalkDays = static_cast<float>(Dungeon.Floors);
		if (Dungeon.DungeonId == 751)
		{
			Dungeon.Type = ECataclysmDungeonType::Quest;
			Dungeon.SubType = ECataclysmDungeonSubType::Hollow;
		}
		else if (Dungeon.DungeonId == 752)
		{
			Dungeon.Type = ECataclysmDungeonType::Quest;
			Dungeon.SubType = ECataclysmDungeonSubType::Ascendant;
		}
	}

	auto Check = [this, Run, CityId](const TCHAR* State, const TArray<FString>& Walks)
	{
		const TArray<FString> Lines = UCataclysmCityScreenLayout::DungeonLinesFor(Run, CityId);
		if (!TestEqual(*FString::Printf(TEXT("%s: three dungeons are listed"), State), Lines.Num(), 3))
		{
			return;
		}
		const TArray<int32> Ids = { 750, 751, 752 };
		for (int32 Index = 0; Index < Ids.Num(); ++Index)
		{
			AddInfo(FString::Printf(TEXT("CITY WALK LINE (%s): \"%s\""), State, *Lines[Index]));
			TestTrue(*FString::Printf(TEXT("%s: dungeon %d shows \"%s\""), State, Ids[Index], *Walks[Index]),
					 Lines[Index].Contains(FString::Printf(TEXT(", %s, "), *Walks[Index])));
			TestEqual(*FString::Printf(TEXT("%s: dungeon %d's figure is what the run charges"), State, Ids[Index]),
					  Walks[Index],
					  UCataclysmEmpireMapLayout::WalkDaysShown(Run->EffectiveWalkDaysFor(*Run->FindDungeon(Ids[Index]))));
		}
		TestTrue(*FString::Printf(TEXT("%s: the Hollow's walk comes before the days"), State),
				 Lines[1].StartsWith(FString::Printf(TEXT("Hollow Quest, 4 floors, %s, 25 days until it adds 1 Void stack"),
													 *Walks[1])));
	};

	// NO TREE: the stored walk.
	Check(TEXT("no tree"), { TEXT("walk 22 days"), TEXT("walk 4 days"), TEXT("walk 30 days") });
	TestEqual(TEXT("the ordinary line in full"), UCataclysmCityScreenLayout::DungeonLinesFor(Run, CityId)[0],
			  FString(TEXT("22 floors, walk 22 days, 9 days until it bites")));

	// PACING AT 10 AND FLEET FOOTED, through the real tables.
	FCataclysmPassiveAllocation Tree;
	Tree.Add(FName(TEXT("basic_00000029")), 10); // Pacing
	Tree.Add(FName(TEXT("keystone_0000002b")), 1); // Fleet Footed
	const FCataclysmEmpireTreeBonuses Held = UCataclysmEmpireTree::CityBonusesFor(
		UCataclysmEmpireTree::LoadNodeTable(), UCataclysmEmpireTree::LoadEffectTable(), Tree);
	if (!TestEqual(TEXT("set-up: together they take a fifth of a walk away"), Held.RunTimeRemoved, 0.2f, 0.0001f))
	{
		return false;
	}
	Run->ChangeTreeBonuses(Held);
	// IN WHOLE DAYS: 17.6 and 3.2 are one of their two whole neighbours, as each dungeon rolled; 24 is whole.
	const auto Charged = [Run](int32 DungeonId) { return FMath::RoundToInt(Run->EffectiveWalkDaysFor(*Run->FindDungeon(DungeonId))); };
	TestTrue(TEXT("17.6 days are walked in 17 or 18"), Charged(750) == 17 || Charged(750) == 18);
	TestTrue(TEXT("and 3.2 in 3 or 4"), Charged(751) == 3 || Charged(751) == 4);
	Check(TEXT("Pacing and Fleet Footed"), { FString::Printf(TEXT("walk %d days"), Charged(750)),
											 FString::Printf(TEXT("walk %d days"), Charged(751)), TEXT("walk 24 days") });
	TestEqual(TEXT("the ordinary line in full, its days until it bites unmoved"),
			  UCataclysmCityScreenLayout::DungeonLinesFor(Run, CityId)[0],
			  FString::Printf(TEXT("22 floors, walk %d days, 9 days until it bites"), Charged(750)));
	return true;
}

#endif // WITH_AUTOMATION_TESTS
