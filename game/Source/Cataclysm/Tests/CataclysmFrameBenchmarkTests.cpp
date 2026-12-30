// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmGameplayAbility.h"
#include "Dungeon/CataclysmColosseumShape.h"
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

	TestEqual(TEXT("a weapon changes on a key beat"), ChangeFrame % FramesPerKeyBeat, 0);
	TestTrue(TEXT("without a change the player always strikes"), StrikesOn(ChangeFrame, false, 240));
	TestTrue(TEXT("and strikes before one"), StrikesOn(ChangeFrame - 1, true, 240));
	TestFalse(TEXT("rests from the change"), StrikesOn(ChangeFrame, true, 240));
	TestFalse(TEXT("to the end of the rest"), StrikesOn(ChangeFrame + 239, true, 240));
	TestTrue(TEXT("and strikes again after it"), StrikesOn(ChangeFrame + 240, true, 240));
	TestTrue(TEXT("a change without a rest leaves none out"), StrikesOn(ChangeFrame, true, 0));
	return true;
}

/**
 * THE SCENE `boss` (2026-12-30) plays the owner's fight against War's last boss by itself. What decides something in
 * it, without a game: when the boss changes life, which keys are down, where the player walks, what the log says he
 * began, and what the last line holds.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmFrameBenchmarkBossLivesAndKeys,
	"Cataclysm.FrameBenchmark.TheBossSceneChangesHisLifeWhenTheOwnersDidHoldsThreeKeysAndTurnsEachAuraOnOnce",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmFrameBenchmarkBossLivesAndKeys::RunTest(const FString& Parameters)
{
	using namespace CataclysmFrameBenchmark;
	TestEqual(TEXT("**his first life is at full health**"), BossHealthShareAt(0.0f), 1.0f);
	TestEqual(TEXT("to the last moment before 18 s"), BossHealthShareAt(17.99f), 1.0f);
	TestEqual(TEXT("**at 18 s his health is put under his 66%, which begins Reforged**"), BossHealthShareAt(18.0f), 0.65f);
	TestEqual(TEXT("**at 63 s under his 33%, which begins it again**"), BossHealthShareAt(63.0f), 0.32f);
	TestEqual(TEXT("and stays there"), BossHealthShareAt(89.0f), 0.32f);
	TestTrue(TEXT("**filled again a tenth under each, he never falls into the next life by a hit, nor dies**"),
			 BossSecondLifeHealthShare - BossHealthBandShare > 0.33f && BossThirdLifeHealthShare - BossHealthBandShare > 0.0f
				 && 1.0f - BossHealthBandShare > 0.66f);
	TestTrue(TEXT("a round is long enough for the second Reforged to end: 63 s and 5.667 s of leap and stone"),
			 BossRoundSeconds > BossThirdLifeAtSeconds + 5.667f);

	const int32 TenMinutes = 36000;
	const auto Presses = [](ECataclysmAbilitySlot Slot, int32 Frames)
	{
		int32 Count = 0;
		for (int32 Frame = 0; Frame < Frames; ++Frame)
		{
			Count += IsBossKeyDown(Slot, Frame) && !IsBossKeyDown(Slot, Frame - 1) ? 1 : 0;
		}
		return Count;
	};
	const auto FramesDown = [](ECataclysmAbilitySlot Slot, int32 Frames)
	{
		int32 Count = 0;
		for (int32 Frame = 0; Frame < Frames; ++Frame)
		{
			Count += IsBossKeyDown(Slot, Frame) ? 1 : 0;
		}
		return Count;
	};
	for (const ECataclysmAbilitySlot Aura : {ECataclysmAbilitySlot::Special, ECataclysmAbilitySlot::Support, ECataclysmAbilitySlot::Aura})
	{
		TestEqual(TEXT("**an aura's key goes down once in ten minutes: a second press would put it out**"), Presses(Aura, TenMinutes), 1);
	}
	for (const ECataclysmAbilitySlot Held : {ECataclysmAbilitySlot::Heavy, ECataclysmAbilitySlot::Ultimate, ECataclysmAbilitySlot::Movement})
	{
		TestTrue(TEXT("**a skill's key is held for nearly all of it, so the skill is used as soon as it is ready**"),
				 FramesDown(Held, TenMinutes) > TenMinutes - 120 - 2 * 61);
		TestTrue(TEXT("and let go and pressed again about every ten seconds"), Presses(Held, TenMinutes) >= 59 && Presses(Held, TenMinutes) <= 61);
	}
	TestFalse(TEXT("no key is down before the fight"), IsBossKeyDown(ECataclysmAbilitySlot::Heavy, -1));
	TestFalse(TEXT("the basic attack has no key here: it is swung on a beat"), IsBossKeyDown(ECataclysmAbilitySlot::BasicAttack, 500));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmFrameBenchmarkBossWalk,
	"Cataclysm.FrameBenchmark.TheBossScenesPlayerWalksTowardHimAwayAcrossTheCentreStoneAndRoundHimAndNeverIntoTheWall",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmFrameBenchmarkBossWalk::RunTest(const FString& Parameters)
{
	using namespace CataclysmFrameBenchmark;
	FCataclysmColosseumShape Shape;
	Shape.Centre = FVector(1000.0, -500.0, 40.0);
	const FVector Boss = Shape.Centre + FVector(600.0, 0.0, 90.0);
	const FVector Player = Shape.Centre + FVector(-200.0, 0.0, 90.0);

	const FVector Toward = BossWalkGoal(0, Player, Boss, Shape);
	TestEqual(TEXT("**leg 0 goes to 2.5 m from him, on the player's side**"), FVector::Dist2D(Toward, Boss), 250.0, 0.1);
	TestTrue(TEXT("on the line between them"), Toward.X < Boss.X && FMath::IsNearlyEqual(Toward.Y, Boss.Y, 0.1));
	const FVector Away = BossWalkGoal(1, Player, Boss, Shape);
	TestEqual(TEXT("**leg 1 goes to 10 m from him**"), FVector::Dist2D(Away, Boss), 1000.0, 0.1);
	const FVector Across = BossWalkGoal(2, Player, Boss, Shape);
	TestEqual(TEXT("**leg 2 goes 7 m beyond the centre**"), FVector::Dist2D(Across, Shape.Centre), 700.0, 0.1);
	TestTrue(TEXT("**on the far side of it, so the way there crosses the centre stone**"),
			 ((Across - Shape.Centre) | (Player - Shape.Centre)) < 0.0);
	const FVector Round = BossWalkGoal(3, Player, Boss, Shape);
	TestEqual(TEXT("**leg 3 goes 6 m from him**"), FVector::Dist2D(Round, Boss), 600.0, 0.1);
	TestEqual(TEXT("**a quarter turn round him**"), static_cast<float>((Round - Boss).GetSafeNormal2D() | (Player - Boss).GetSafeNormal2D()),
			  0.0f, 0.001f);
	TestEqual(TEXT("leg 4 is leg 0 again"), FVector::Dist(BossWalkGoal(4, Player, Boss, Shape), Toward), 0.0, 0.01);
	TestEqual(TEXT("the goal is at the player's own height"), Toward.Z, Player.Z, 0.001);

	// HE STANDS AT THE WALL and the player beyond him: away from him would be through it.
	const FVector AtTheWall = Shape.Centre + FVector(Shape.HalfLengthCm - 100.0, 0.0, 90.0);
	const FVector Outward = BossWalkGoal(1, AtTheWall + FVector(50.0, 0.0, 0.0), AtTheWall, Shape);
	TestEqual(TEXT("**never nearer the wall than a fifth of the way from the centre to it**"), FVector::Dist2D(Outward, Shape.Centre),
			  0.8 * Shape.HalfLengthCm, 0.5);
	// ON TOP OF HIM, and on the centre: no way is undecided.
	TestEqual(TEXT("standing in him, leg 0 still goes 2.5 m from him"), FVector::Dist2D(BossWalkGoal(0, Boss, Boss, Shape), Boss), 250.0, 0.1);
	TestEqual(TEXT("from the middle of the stone, leg 2 still goes 7 m from it"),
			  FVector::Dist2D(BossWalkGoal(2, Shape.Centre, Boss, Shape), Shape.Centre), 700.0, 0.1);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmFrameBenchmarkBossLastLine,
	"Cataclysm.FrameBenchmark.TheBossScenesLastLineCountsWhatTheBossBeganAndSnatchAndTheFirstFiveOutOfPlaceLines",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmFrameBenchmarkBossLastLine::RunTest(const FString& Parameters)
{
	using namespace CataclysmFrameBenchmark;
	// THE LINES AS THE OWNER'S LOG OF THAT FIGHT HOLDS THEM.
	FString Ability;
	TestTrue(TEXT("**a boss beginning an ability is read**"),
			 BossAbilityBegun(TEXT("ABILITY: CataclysmWarlordCharacter_2146553130 (Boss) began Shield Charge on "
								   "CataclysmPlayerCharacter_2146553902, landing in 1.10 s"), Ability));
	TestEqual(TEXT("**with its whole name**"), Ability, FString(TEXT("Shield Charge")));
	TestTrue(TEXT("one that lands at once too"),
			 BossAbilityBegun(TEXT("ABILITY: CataclysmWarlordCharacter_2146553130 (Boss) began Deflect on "
								   "CataclysmPlayerCharacter_2146553902, at once"), Ability));
	TestEqual(TEXT("with its name"), Ability, FString(TEXT("Deflect")));
	TestTrue(TEXT("**a last boss too, whose line names it a Cataclysm Boss**"),
			 BossAbilityBegun(TEXT("ABILITY: CataclysmWarlordCharacter_0 (Cataclysm Boss) began Make Way on "
								   "CataclysmPlayerCharacter_0, landing in 0.60 s"), Ability));
	TestEqual(TEXT("with its name"), Ability, FString(TEXT("Make Way")));
	TestFalse(TEXT("**a creature below a boss is not counted**"),
			  BossAbilityBegun(TEXT("ABILITY: CataclysmArcherCharacter_3 (Elite) began Volley on CataclysmPlayerCharacter_1, at once"), Ability));
	TestFalse(TEXT("nor a blow on a boss"),
			  BossAbilityBegun(TEXT("HIT OUT: Snatch on CataclysmWarlordCharacter_2146553130 (Boss): sent 1349, landed 1655"), Ability));
	TestFalse(TEXT("nor a line cut off after the name"), BossAbilityBegun(TEXT("ABILITY: X (Boss) began Volley"), Ability));

	// A ROUND IS KNOWN BY ITS BOSS. The played fight of 2026-12-30 stood for nine minutes after its first round: the
	// practice fight begun again builds on the same floor, and the round waited for another one.
	TestEqual(TEXT("**a living boss that is not the one before, on a built colosseum: the round begins**"),
			  BossRoundWaitsFor(true, true, true, false), FString());
	TestEqual(TEXT("**the boss of the round before is not the next round's**"), BossRoundWaitsFor(true, true, true, true),
			  FString(TEXT("the only boss on the colosseum is the one of the round before")));
	TestEqual(TEXT("no boss yet"), BossRoundWaitsFor(true, true, false, false), FString(TEXT("no living boss stands on the colosseum")));
	TestEqual(TEXT("another floor"), BossRoundWaitsFor(true, false, true, false), FString(TEXT("the floor is not a colosseum")));
	TestEqual(TEXT("no floor"), BossRoundWaitsFor(false, true, true, false), FString(TEXT("no floor is built")));
	TestEqual(TEXT("**and that is waited for 30 s of real time, not 15 minutes**"), BossRoundWaitSeconds, 30.0f);

	// AND THE RUN FAILS WHEN HE IS LOST FROM SIGHT.
	TestTrue(TEXT("**not drawn for 2.5 s after 3 s within the screen: lost**"), IsBossLostFromSight(2.5f, 3.0f, false));
	TestFalse(TEXT("**beyond the screen's edge he is not lost, however long he was not drawn**"), IsBossLostFromSight(40.0f, 0.0f, false));
	TestFalse(TEXT("nor when he has just come into it"), IsBossLostFromSight(40.0f, 1.5f, false));
	TestFalse(TEXT("nor hidden on purpose"), IsBossLostFromSight(2.5f, 3.0f, true));
	TestFalse(TEXT("two seconds are not yet lost"), IsBossLostFromSight(BossLostSeconds, BossLostSeconds, false));

	FBossFightCount Count;
	Count.GameSeconds = 300.0f;
	Count.RealSeconds = 212.4f;
	Count.Rounds = 4;
	Count.Reforged = 7;
	Count.BossAbilities.Add(TEXT("Volley"), 12);
	Count.BossAbilities.Add(TEXT("Shield Charge"), 21);
	Count.PlayerSkills.Add(TEXT("Many Arms"), 20);
	Count.Pictures = 388;
	const FString None = BossFightSummary(Count);
	AddInfo(None);
	TestTrue(TEXT("**how long it ran, in game time and in real time**"), None.Contains(TEXT("ran 300 s of game time in 212 s")));
	TestTrue(TEXT("**each of the boss's abilities with its count, in the order of their names**"),
			 None.Contains(TEXT("The boss began: Shield Charge 21, Volley 12.")));
	TestTrue(TEXT("**Snatch is named though it was never used, so that is seen**"),
			 None.Contains(TEXT("The player used: Many Arms 20, Snatch 0.")));
	TestTrue(TEXT("**how many out-of-place lines: none**"), None.Contains(TEXT("BOSS BODY (out of place) lines: 0. 388 pictures taken.")));
	TestFalse(TEXT("**the side finding is not named when it did not show**"), None.Contains(TEXT("Side finding")));
	TestFalse(TEXT("it is one line"), None.Contains(TEXT("\n")));

	Count.PlayerSkills.Add(TEXT("Snatch"), 240);
	Count.OutOfPlaceLines = 7;
	for (int32 Index = 1; Index <= 5; ++Index)
	{
		Count.FirstOutOfPlace.Add(FString::Printf(TEXT("BOSS BODY (out of place): line %d"), Index));
	}
	Count.UsageFlagLines = 2;
	Count.FirstUsageFlagLine = TEXT("Material M_X missing usage flag bUsedWithClothing!");
	const FString Some = BossFightSummary(Count);
	TestTrue(TEXT("**Snatch with its count**"), Some.Contains(TEXT("Snatch 240")));
	TestTrue(TEXT("**seven lines, and the first five of them**"),
			 Some.Contains(TEXT("lines: 7. The first: 1) BOSS BODY (out of place): line 1 | 2) BOSS BODY (out of place): line 2"))
				 && Some.Contains(TEXT("| 5) BOSS BODY (out of place): line 5. 388 pictures taken.")));
	TestTrue(TEXT("**the side finding when it showed, with how often and its first line**"),
			 Some.Contains(TEXT("Side finding: 2 lines")) && Some.Contains(TEXT("Material M_X missing usage flag bUsedWithClothing!")));
	return true;
}

#endif // WITH_AUTOMATION_TESTS
