// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmGameplayAbility.h"
#include "Dungeon/CataclysmFloorPlan.h"
#include "Dungeon/CataclysmFrameBenchmark.h"

/**
 * The parts of the frame benchmark that decide something, without a game that draws. Issue #3032.
 *
 * WHAT CANNOT BE TESTED HERE is the run itself: the automation command draws nothing, so there is no frame to time.
 * `tools/frame_benchmark.py` runs it in a game that draws.
 */

/** An ordinary start of the game asks for no benchmark, so nobody meets it in play. */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmFrameBenchmarkOnlyOnItsSwitch,
	"Cataclysm.FrameBenchmark.OnlyItsOwnSwitchAsksForIt",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmFrameBenchmarkOnlyOnItsSwitch::RunTest(const FString& Parameters)
{
	FString Scene;
	TestFalse(TEXT("no command line at all asks for nothing"), CataclysmFrameBenchmark::IsAskedFor(TEXT(""), Scene));
	TestFalse(TEXT("an ordinary start asks for nothing"),
			  CataclysmFrameBenchmark::IsAskedFor(TEXT("/Game/Maps/L_Dungeon -windowed -log"), Scene));
	TestFalse(TEXT("the folder switch on its own asks for nothing"),
			  CataclysmFrameBenchmark::IsAskedFor(TEXT("-CataclysmBenchmarkOut=C:/x"), Scene));
	TestTrue(TEXT("its switch asks for it"),
			 CataclysmFrameBenchmark::IsAskedFor(TEXT("/Game/Maps/L_Dungeon -CataclysmBenchmark=fight -log"), Scene));
	TestEqual(TEXT("and names the scene"), Scene, FString(TEXT("fight")));
	return true;
}

/** The fight is where the creatures are, on a cell with floor all round it. */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmFrameBenchmarkCrowdedCell,
	"Cataclysm.FrameBenchmark.TheFightIsWhereTheMostCreaturesAreAndTheFloorIsOpen",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmFrameBenchmarkCrowdedCell::RunTest(const FString& Parameters)
{
	FCataclysmFloorPlan Plan;
	Plan.Reset(20, 9);
	TestEqual(TEXT("a plan with no floor has no such cell"),
			  CataclysmFrameBenchmark::MostCrowdedCell(Plan, {}, 2), FIntPoint(-1, -1));

	// TWO ROOMS, five cells square, and a corridor one cell wide between them.
	for (int32 Y = 2; Y <= 6; ++Y)
	{
		for (int32 X = 2; X <= 6; ++X)
		{
			Plan.Carve(FIntPoint(X, Y));
			Plan.Carve(FIntPoint(X + 10, Y));
		}
	}
	for (int32 X = 7; X <= 11; ++X)
	{
		Plan.Carve(FIntPoint(X, 4));
	}

	// ONE IN THE FIRST ROOM, TWO IN THE SECOND, AND THREE IN THE CORRIDOR, which is the most and is too narrow.
	const TArray<FIntPoint> Creatures = {FIntPoint(4, 4), FIntPoint(14, 4), FIntPoint(15, 5),
										 FIntPoint(9, 4), FIntPoint(9, 4), FIntPoint(9, 4)};
	const FIntPoint Spot = CataclysmFrameBenchmark::MostCrowdedCell(Plan, Creatures, 1);
	TestTrue(TEXT("the spot is in the second room"), Spot.X >= 13 && Spot.X <= 15 && Spot.Y >= 3 && Spot.Y <= 5);
	return true;
}

/** A group comes in on consecutive frames, and as many come in as die, so the pack neither grows nor runs out. */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmFrameBenchmarkGroups,
	"Cataclysm.FrameBenchmark.AGroupComesInTogetherAndAsManyComeInAsDie",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmFrameBenchmarkGroups::RunTest(const FString& Parameters)
{
	using namespace CataclysmFrameBenchmark;
	int32 Standing = PackSize;
	int32 Fewest = PackSize;
	int32 Most = PackSize;
	int32 Together = 0;
	int32 MostTogether = 0;
	for (int32 Frame = 0; Frame < WarmUpFrames + MeasuredFrames; ++Frame)
	{
		Standing -= Frame % FramesPerDeath == FramesPerDeath - 1 ? 1 : 0;
		Together = ArrivesOn(Frame) ? Together + 1 : 0;
		Standing += ArrivesOn(Frame) ? 1 : 0;
		MostTogether = FMath::Max(MostTogether, Together);
		Fewest = FMath::Min(Fewest, Standing);
		Most = FMath::Max(Most, Standing);
	}
	TestEqual(TEXT("a group is this many frames in a row"), MostTogether, GroupSize);
	TestEqual(TEXT("the pack is never larger than it began"), Most, PackSize);
	TestEqual(TEXT("and never more than one group short"), Fewest, PackSize - GroupSize);
	return true;
}

/** The keys go down on their beat, the aura's once, and the movement key never. */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmFrameBenchmarkKeys,
	"Cataclysm.FrameBenchmark.TheAuraIsPressedOnceTheMovementKeyNeverAndTheOthersEveryBeat",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmFrameBenchmarkKeys::RunTest(const FString& Parameters)
{
	using namespace CataclysmFrameBenchmark;
	const int32 Beats = 5;
	const auto Presses = [](ECataclysmAbilitySlot Slot)
	{
		int32 Count = 0;
		for (int32 Frame = 0; Frame < Beats * FramesPerKeyBeat; ++Frame)
		{
			Count += IsKeyDown(Slot, Frame) && !IsKeyDown(Slot, Frame - 1) ? 1 : 0;
		}
		return Count;
	};
	TestEqual(TEXT("the heavy key goes down every beat"), Presses(ECataclysmAbilitySlot::Heavy), Beats);
	TestEqual(TEXT("so does the special key"), Presses(ECataclysmAbilitySlot::Special), Beats);
	TestEqual(TEXT("so does the support key"), Presses(ECataclysmAbilitySlot::Support), Beats);
	TestEqual(TEXT("so does the ultimate key"), Presses(ECataclysmAbilitySlot::Ultimate), Beats);
	TestEqual(TEXT("the aura key goes down once"), Presses(ECataclysmAbilitySlot::Aura), 1);
	TestEqual(TEXT("the movement key never does"), Presses(ECataclysmAbilitySlot::Movement), 0);

	// HALF A SECOND APART: the aura strikes once a second from the frame its key goes down in.
	for (int32 Frame = 0; Frame < Beats * FramesPerKeyBeat; ++Frame)
	{
		if (IsKeyDown(ECataclysmAbilitySlot::Heavy, Frame) && !IsKeyDown(ECataclysmAbilitySlot::Heavy, Frame - 1))
		{
			TestEqual(TEXT("a key goes down half a second after the aura's beat"), Frame % FramesPerKeyBeat,
					  FramesPerKeyBeat / 2);
		}
	}

	TestTrue(TEXT("a weapon changes in a frame the keys go down in"),
			 IsKeyDown(ECataclysmAbilitySlot::Heavy, ChangeFrame) && !IsKeyDown(ECataclysmAbilitySlot::Heavy, ChangeFrame - 1));
	TestTrue(TEXT("without a change the player always strikes"), StrikesOn(ChangeFrame, false, 240));
	TestTrue(TEXT("and strikes before one"), StrikesOn(ChangeFrame - 1, true, 240));
	TestFalse(TEXT("rests from the change"), StrikesOn(ChangeFrame, true, 240));
	TestFalse(TEXT("to the end of the rest"), StrikesOn(ChangeFrame + 239, true, 240));
	TestTrue(TEXT("and strikes again after it"), StrikesOn(ChangeFrame + 240, true, 240));
	TestTrue(TEXT("a change without a rest leaves none out"), StrikesOn(ChangeFrame, true, 0));
	return true;
}

#endif // WITH_AUTOMATION_TESTS
