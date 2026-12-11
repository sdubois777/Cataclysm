// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "Dungeon/CataclysmGraveyardHeadstones.h"
#include "Math/RandomStream.h"

/**
 * THE DEATH ARENA'S HEADSTONES AS A RULE WITH NO WORLD: where the 24 stand, the schedule of 16 activations, and the
 * draw with its two limits. `docs/Proposal_Death_Cataclysm_Boss.md`, slice 2. The world's side -- placing them, making
 * them active as the boss's health falls, saving them -- is in `CataclysmBossFloorTests.cpp`.
 */
namespace CataclysmGraveyardHeadstonesTest
{
	using Rule = FCataclysmGraveyardHeadstones;
	using EState = ECataclysmHeadstoneState;

	TArray<EState> AllInactive()
	{
		TArray<EState> States;
		States.Init(EState::Inactive, Rule::Count);
		return States;
	}

	/** How many seeds the fairness tests draw: a whole fight each. */
	constexpr int32 Fights = 1000;

	/**
	 * One fight, activation by activation, as `ActivateDue` makes them: the boss's health falls a hundredth at a time and
	 * after each step the player breaks each active headstone with a chance of `BreakChance`, from a second stream, so
	 * the draws meet broken headstones as a fight's would. Returns the headstone each activation took, in order.
	 */
	TArray<int32> FightOf(int32 Seed, float BreakChance)
	{
		FRandomStream Draws(Seed);
		FRandomStream Player(Seed ^ 0x5A5A);
		TArray<EState> States = AllInactive();
		int32 Made = 0;
		TArray<int32> Order;
		for (int32 Percent = 100; Percent >= 0; --Percent)
		{
			Order.Append(Rule::ActivateDue(Draws, States, Made, Percent / 100.0f));
			for (EState& State : States)
			{
				if (State == EState::Active && Player.FRand() < BreakChance)
				{
					State = EState::Broken;
				}
			}
		}
		return Order;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmGraveyardHeadstonesPlacesTest,
	"Cataclysm.DeathGraveyard.TheTwentyFourHeadstonesStandAtTheProposalsSixDistancesWithFourInsideTheHarvest",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmGraveyardHeadstonesPlacesTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmGraveyardHeadstonesTest;
	const TArray<FVector2D>& Places = Rule::Places();
	if (!TestEqual(TEXT("**24 headstones**"), Places.Num(), Rule::Count) || !TestEqual(TEXT("24"), Rule::Count, 24))
	{
		return false;
	}

	// FOUR AT EACH OF THE PROPOSAL'S SIX DISTANCES, in tenths of a metre.
	TMap<int32, int32> AtDistance;
	int32 Inside = 0;
	TArray<FVector2D> Distinct;
	for (int32 Index = 0; Index < Places.Num(); ++Index)
	{
		const FVector2D Place = Places[Index];
		++AtDistance.FindOrAdd(FMath::RoundToInt(Place.Size() / 10.0f));
		Inside += Rule::IsInsideTheHarvest(Index) ? 1 : 0;
		Distinct.AddUnique(Place);
		TestTrue(FString::Printf(TEXT("headstone %d inside the yard's walls and short of the mausoleum: (%.0f, %.0f)"),
								 Index, Place.X, Place.Y),
				 FMath::Abs(Place.X) < 1800.0f && FMath::Abs(Place.Y) < 1500.0f);
		TestTrue(FString::Printf(TEXT("headstone %d leaves the centre line clear: 6 m or more across"), Index),
				 FMath::Abs(Place.Y) >= 600.0f);
		TestEqual(FString::Printf(TEXT("headstone %d is inside the Harvest exactly when it is at 3 m along and 6 m across"),
								  Index),
				  Rule::IsInsideTheHarvest(Index),
				  FMath::IsNearlyEqual(FMath::Abs(Place.X), 300.0) && FMath::IsNearlyEqual(FMath::Abs(Place.Y), 600.0));
	}
	TestEqual(TEXT("**no two share a place**"), Distinct.Num(), 24);
	TestEqual(TEXT("**four inside the Harvest's 10 m**"), Inside, 4);
	FString Seen;
	for (const int32 Tenths : {67, 108, 124, 150, 162, 192})
	{
		const int32* Found = AtDistance.Find(Tenths);
		TestEqual(FString::Printf(TEXT("**four at %.1f m**"), Tenths / 10.0f), Found ? *Found : 0, 4);
		Seen += FString::Printf(TEXT("%s%.1f m x%d"), Seen.IsEmpty() ? TEXT("") : TEXT(", "), Tenths / 10.0f,
								Found ? *Found : 0);
	}
	TestEqual(TEXT("and no other distance"), AtDistance.Num(), 6);
	AddInfo(FString::Printf(TEXT("HEADSTONE PLACES: %s; %d inside the Harvest"), *Seen, Inside));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmGraveyardHeadstonesScheduleTest,
	"Cataclysm.DeathGraveyard.SixteenBecomeActiveAtTheProposalsSharesOfHealthTwoAtTheStart",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmGraveyardHeadstonesScheduleTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmGraveyardHeadstonesTest;
	int32 Sum = 0;
	for (const Rule::FStep& Step : Rule::Schedule())
	{
		Sum += Step.Activations;
	}
	TestEqual(TEXT("**the schedule makes 16**"), Sum, 16);
	TestEqual(TEXT("which is the owner's 16"), Rule::MostActive, 16);

	// THE PROPOSAL'S PHASE TABLE, as how many are due in all at each share.
	struct FDue
	{
		float Share;
		int32 Due;
	};
	const FDue Due[] = {
		{1.00f, 2}, {0.95f, 2}, {0.90f, 3}, {0.85f, 3}, {0.80f, 4}, {0.71f, 4}, {0.70f, 6}, {0.65f, 6}, {0.60f, 7},
		{0.50f, 8}, {0.40f, 9}, {0.36f, 9}, {0.35f, 12}, {0.28f, 13}, {0.21f, 14}, {0.14f, 15}, {0.08f, 15},
		{0.07f, 16}, {0.00f, 16}};
	FString Seen;
	for (const FDue& One : Due)
	{
		const int32 Got = Rule::ActivationsDueAt(One.Share);
		TestEqual(FString::Printf(TEXT("**%.0f%% of its health: %d due**"), One.Share * 100.0f, One.Due), Got, One.Due);
		Seen += FString::Printf(TEXT("%s%.0f%%=%d"), Seen.IsEmpty() ? TEXT("") : TEXT(" "), One.Share * 100.0f, Got);
	}

	// THE INNER DRAWS: the first activation at 70% (the fifth of the fight) and the first at 35% (the tenth).
	TArray<int32> Inner;
	for (int32 Activation = 0; Activation < Rule::MostActive; ++Activation)
	{
		if (Rule::IsAnInnerDraw(Activation))
		{
			Inner.Add(Activation);
		}
	}
	TestEqual(TEXT("**the inner draws are activations 4 and 9, counted from 0**"), Inner, TArray<int32>({4, 9}));
	AddInfo(FString::Printf(TEXT("HEADSTONE SCHEDULE: %s; inner draws at %s"), *Seen,
							*FString::JoinBy(Inner, TEXT(","), [](int32 V) { return FString::FromInt(V); })));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmGraveyardHeadstonesInnerLimitTest,
	"Cataclysm.DeathGraveyard.NoHeadstoneInsideTheHarvestBeforeSeventyPercentAndOneAtEachPhaseChange",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmGraveyardHeadstonesInnerLimitTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmGraveyardHeadstonesTest;
	int32 Wrong = 0;
	int32 Short = 0;
	TSet<int32> InnerSeenAt70;
	TSet<int32> InnerSeenAt35;
	for (const float BreakChance : {0.0f, 0.3f})
	{
		for (int32 Seed = 1; Seed <= Fights; ++Seed)
		{
			const TArray<int32> Order = FightOf(Seed, BreakChance);
			Short += Order.Num() != Rule::MostActive ? 1 : 0;
			for (int32 Activation = 0; Activation < Order.Num(); ++Activation)
			{
				const bool bInner = Rule::IsInsideTheHarvest(Order[Activation]);
				if (bInner != Rule::IsAnInnerDraw(Activation))
				{
					++Wrong;
				}
				if (bInner && Activation == 4)
				{
					InnerSeenAt70.Add(Order[Activation]);
				}
				if (bInner && Activation == 9)
				{
					InnerSeenAt35.Add(Order[Activation]);
				}
			}
		}
	}
	TestEqual(TEXT("**every fight makes all 16**"), Short, 0);
	TestEqual(TEXT("**no draw takes an inner headstone but the first at 70% and the first at 35%, and those always do**"),
			  Wrong, 0);
	TestEqual(TEXT("**the 70% draw takes each of the four in some fight: it is random**"), InnerSeenAt70.Num(), 4);
	TestEqual(TEXT("**and so does the 35% draw**"), InnerSeenAt35.Num(), 4);
	AddInfo(FString::Printf(TEXT("HEADSTONE LIMIT 1: %d fights, %d short, %d wrong; inner at 70%% took %d of 4, at 35%% %d of 4"),
							Fights * 2, Short, Wrong, InnerSeenAt70.Num(), InnerSeenAt35.Num()));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmGraveyardHeadstonesNeighbourLimitTest,
	"Cataclysm.DeathGraveyard.NoDrawTakesANeighbourOfAnActiveHeadstoneWhileAnotherChoiceIsLeft",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmGraveyardHeadstonesNeighbourLimitTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmGraveyardHeadstonesTest;

	// EVERY DRAW OF MANY FIGHTS, ONE AT A TIME, with half the active headstones broken after each step: a drawn headstone
	// beside an active one is allowed only when every headstone the draw could take was beside one too.
	int32 Draws = 0;
	int32 Beside = 0;
	int32 BesideWithAChoice = 0;
	int32 DifferentFromActivateDue = 0;
	for (int32 Seed = 1; Seed <= Fights; ++Seed)
	{
		FRandomStream Stream(Seed);
		FRandomStream Player(Seed ^ 0x5A5A);
		TArray<EState> States = AllInactive();
		TArray<int32> Order;
		int32 Made = 0;
		for (int32 Percent = 100; Percent >= 0; --Percent)
		{
			const int32 Due = Rule::ActivationsDueAt(Percent / 100.0f);
			while (Made < Due)
			{
				const int32 Index = Rule::Draw(Stream, States, Made);
				bool bAChoiceApart = false;
				for (int32 Other = 0; Other < Rule::Count; ++Other)
				{
					bAChoiceApart |= States[Other] == EState::Inactive
						&& Rule::IsInsideTheHarvest(Other) == Rule::IsAnInnerDraw(Made)
						&& !Rule::IsBesideAnActiveOne(Other, States);
				}
				++Draws;
				if (Index != INDEX_NONE && Rule::IsBesideAnActiveOne(Index, States))
				{
					++Beside;
					BesideWithAChoice += bAChoiceApart ? 1 : 0;
				}
				++Made;
				if (Index != INDEX_NONE)
				{
					States[Index] = EState::Active;
					Order.Add(Index);
				}
			}
			for (EState& State : States)
			{
				if (State == EState::Active && Player.FRand() < 0.5f)
				{
					State = EState::Broken;
				}
			}
		}
		DifferentFromActivateDue += Order != FightOf(Seed, 0.5f) ? 1 : 0;
	}
	TestEqual(TEXT("**no draw took a neighbour of an active headstone while another choice was left**"),
			  BesideWithAChoice, 0);
	TestEqual(TEXT("**and `ActivateDue` draws exactly these, one after another**"), DifferentFromActivateDue, 0);

	// NEIGHBOURS ARE 6 M APART IN A ROW OR A COLUMN, AND ONLY THOSE. The headstone at (900, 600): its row is X 900.
	const TArray<FVector2D>& Places = Rule::Places();
	const auto IndexOf = [&Places](float X, float Y) { return Places.IndexOfByKey(FVector2D(X, Y)); };
	const int32 Here = IndexOf(900.0f, 600.0f);
	TArray<EState> Board = AllInactive();
	for (const FVector2D& Active : {FVector2D(900.0f, 1200.0f), FVector2D(1500.0f, 600.0f), FVector2D(300.0f, 600.0f),
									FVector2D(900.0f, -600.0f), FVector2D(1500.0f, 1200.0f)})
	{
		Board = AllInactive();
		Board[IndexOf(Active.X, Active.Y)] = EState::Active;
		const bool bNeighbour = FMath::IsNearlyEqual(FVector2D::Distance(Active, FVector2D(900.0f, 600.0f)), 600.0);
		TestEqual(FString::Printf(TEXT("**(900, 600) is beside an active (%.0f, %.0f): %s**"), Active.X, Active.Y,
								  bNeighbour ? TEXT("yes") : TEXT("no")),
				  Rule::IsBesideAnActiveOne(Here, Board), bNeighbour);
	}

	// THE FALLBACK: when every headstone the draw may take is beside an active one, it takes one of them anyway.
	Board = AllInactive();
	for (int32 Index = 0; Index < Rule::Count; ++Index)
	{
		if (!Rule::IsInsideTheHarvest(Index) && Index != Here)
		{
			Board[Index] = EState::Broken;
		}
	}
	Board[IndexOf(1500.0f, 600.0f)] = EState::Active;
	FRandomStream Last(7);
	TestTrue(TEXT("set-up: the one headstone left beside an active one"), Rule::IsBesideAnActiveOne(Here, Board));
	TestEqual(TEXT("**with no other choice the draw takes the neighbour**"), Rule::Draw(Last, Board, 0), Here);
	Board[Here] = EState::Broken;
	TestEqual(TEXT("**and with none at all it takes nothing**"), Rule::Draw(Last, Board, 0), static_cast<int32>(INDEX_NONE));

	AddInfo(FString::Printf(TEXT("HEADSTONE LIMIT 2: %d draws in %d fights, %d beside an active one, %d of them with a "
								 "choice apart; %d fights differ from ActivateDue"),
							Draws, Fights, Beside, BesideWithAChoice, DifferentFromActivateDue));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmGraveyardHeadstonesOrderTest,
	"Cataclysm.DeathGraveyard.EachSeedDrawsItsOwnOrderAndAStreamSavedMidFightDrawsOnTheSame",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmGraveyardHeadstonesOrderTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmGraveyardHeadstonesTest;
	const TArray<int32> First = FightOf(11, 0.0f);
	TestEqual(TEXT("**the same seed draws the same order**"), FightOf(11, 0.0f), First);

	// RANDOM FROM FIGHT TO FIGHT: the owner's "so players can't memorize the order".
	TSet<int32> FirstHeadstones;
	int32 SameAsSeed11 = 0;
	for (int32 Seed = 1; Seed <= 100; ++Seed)
	{
		const TArray<int32> Order = FightOf(Seed, 0.0f);
		FirstHeadstones.Add(Order.Num() > 0 ? Order[0] : INDEX_NONE);
		SameAsSeed11 += Seed != 11 && Order == First ? 1 : 0;
	}
	TestEqual(TEXT("**no other of 100 seeds draws seed 11's order**"), SameAsSeed11, 0);
	TestTrue(FString::Printf(TEXT("**the first headstone differs between fights: %d different in 100**"),
							 FirstHeadstones.Num()),
			 FirstHeadstones.Num() >= 10);

	// SAVED AT 50%: the states, the activations made and the stream's current seed carry the rest of the fight.
	FRandomStream Whole(23);
	TArray<EState> States = AllInactive();
	int32 Made = 0;
	Rule::ActivateDue(Whole, States, Made, 0.5f);
	FRandomStream Loaded;
	Loaded.Initialize(Whole.GetCurrentSeed());
	TArray<EState> LoadedStates = States;
	int32 LoadedMade = Made;
	const TArray<int32> Rest = Rule::ActivateDue(Whole, States, Made, 0.0f);
	const TArray<int32> LoadedRest = Rule::ActivateDue(Loaded, LoadedStates, LoadedMade, 0.0f);
	TestEqual(TEXT("set-up: 8 made by 50%"), Made - Rest.Num(), 8);
	TestEqual(TEXT("**a load draws the rest of the fight as it would have been**"), LoadedRest, Rest);
	AddInfo(FString::Printf(TEXT("HEADSTONE ORDER: seed 11 draws %s; %d first headstones in 100 seeds; after a load at 50%% "
								 "the rest %s"),
							*FString::JoinBy(First, TEXT(","), [](int32 V) { return FString::FromInt(V); }),
							FirstHeadstones.Num(),
							*FString::JoinBy(LoadedRest, TEXT(","), [](int32 V) { return FString::FromInt(V); })));
	return true;
}

/**
 * THE RISEN'S CLOCKS, AS A RULE WITH NO WORLD: an active headstone raises its first Risen 4 s after it becomes active and
 * one every 8 s after; one inactive or broken raises none and its clock stops; while 12 stand a clock that comes due
 * waits at 0 and raises on the first step after one dies; and two due in the step that reaches 12 raise one, the lower
 * index. Each grave lies 2.5 m from its headstone towards the bier. Steps of a quarter of a second, the game mode's beat.
 * Slice 2b of the Death boss. Prints "RISEN CLOCKS".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmGraveRisenClocksTest,
	"Cataclysm.DeathGraveyard.AnActiveHeadstoneRaisesARisenAtFourSecondsThenEveryEightAndWaitsWhileTwelveStand",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmGraveRisenClocksTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmGraveyardHeadstonesTest;
	using Risen = FCataclysmGraveRisen;
	constexpr float Step = 0.25f;

	// ONE HEADSTONE MADE ACTIVE AT 0 S, NONE STANDING: ITS RAISES OVER 21 S.
	TArray<EState> States = AllInactive();
	TArray<float> Clocks;
	States[4] = EState::Active;
	TArray<float> RaisedAt;
	for (int32 Index = 0; Index <= 84; ++Index)
	{
		if (Risen::StepClocks(Clocks, States, Step, /*Standing=*/0).Contains(4))
		{
			RaisedAt.Add(Index * Step);
		}
	}
	TestEqual(TEXT("**an active headstone raised three in 21 s**"), RaisedAt.Num(), 3);
	TestEqual(TEXT("**its first 4 s after it became active**"), RaisedAt.IsValidIndex(0) ? RaisedAt[0] : -1.0f, 4.0f);
	TestEqual(TEXT("**its second 8 s later**"), RaisedAt.IsValidIndex(1) ? RaisedAt[1] : -1.0f, 12.0f);
	TestEqual(TEXT("**its third 8 s after that**"), RaisedAt.IsValidIndex(2) ? RaisedAt[2] : -1.0f, 20.0f);
	TestEqual(TEXT("CONTROL: an inactive headstone's clock does not count"), Clocks[5], Risen::NotCounting);

	// BROKEN: ITS CLOCK STOPS AND IT RAISES NOTHING, HOWEVER LONG.
	States[4] = EState::Broken;
	int32 BrokenRaised = 0;
	for (int32 Index = 0; Index < 80; ++Index)
	{
		BrokenRaised += Risen::StepClocks(Clocks, States, Step, 0).Num();
	}
	TestEqual(TEXT("**a broken headstone raises none in 20 s**"), BrokenRaised, 0);
	TestEqual(TEXT("**and its clock does not count**"), Clocks[4], Risen::NotCounting);

	// WHILE 12 STAND: TWO HEADSTONES COME DUE AND WAIT AT 0.
	States = AllInactive();
	Clocks.Reset();
	States[6] = EState::Active;
	States[7] = EState::Active;
	Risen::StepClocks(Clocks, States, Step, Risen::MostStanding);
	int32 AtTheCap = 0;
	for (int32 Index = 0; Index < 40; ++Index)
	{
		AtTheCap += Risen::StepClocks(Clocks, States, Step, Risen::MostStanding).Num();
	}
	TestEqual(TEXT("**while 12 stand, no headstone raises one in 10 s**"), AtTheCap, 0);
	TestTrue(TEXT("**and both clocks wait at 0**"), Clocks[6] == 0.0f && Clocks[7] == 0.0f);

	// ONE DIES: 11 STAND. THE NEXT STEP RAISES ONE, THE LOWER INDEX; THE OTHER WAITS.
	const TArray<int32> AfterADeath = Risen::StepClocks(Clocks, States, Step, Risen::MostStanding - 1);
	TestEqual(TEXT("**when one of the 12 dies, the next step raises exactly one**"), AfterADeath.Num(), 1);
	TestEqual(TEXT("and it is the lower index's"), AfterADeath.IsValidIndex(0) ? AfterADeath[0] : INDEX_NONE, 6);
	TestEqual(TEXT("**whose clock starts again at 8 s**"), Clocks[6], Risen::RaiseEverySeconds);
	TestEqual(TEXT("**the other still waits at 0**"), Clocks[7], 0.0f);
	const TArray<int32> Under = Risen::StepClocks(Clocks, States, Step, Risen::MostStanding - 2);
	TestTrue(TEXT("**with room for one more, the one waiting raises at once**"), Under == TArray<int32>({7}));

	// THE GRAVES: 2.5 M FROM EACH HEADSTONE TOWARDS THE BIER.
	int32 Graves = 0;
	for (int32 Index = 0; Index < Rule::Count; ++Index)
	{
		const FVector2D Stone = Rule::Places()[Index];
		const FVector2D Grave = Risen::GravePlace(Index);
		Graves += FMath::IsNearlyEqual(Stone.Size() - Grave.Size(), 250.0f, 0.5f)
			&& FMath::IsNearlyEqual(FVector2D::DistSquared(Stone, Grave), 250.0f * 250.0f, 1.0f) ? 1 : 0;
	}
	TestEqual(TEXT("**each of the 24 graves lies 2.5 m from its headstone, towards the bier**"), Graves, Rule::Count);
	AddInfo(FString::Printf(TEXT("RISEN CLOCKS: raised at %s s; broken raised %d; at 12 raised %d, after a death %d then %d; %d graves"),
							*FString::JoinBy(RaisedAt, TEXT(","), [](float Seconds) { return FString::SanitizeFloat(Seconds); }),
							BrokenRaised, AtTheCap, AfterADeath.Num(), Under.Num(), Graves));
	return true;
}

/**
 * THE DEATH BOSS'S SOULS AND ITS HARVEST, WITH NO WORLD: each Soul lets 15% less of a blow through, held to 0 to 4; a
 * blow gains one Soul for every four Risen it kills and costs one when it struck no player and killed fewer than four;
 * and the pull moves a point towards the bier at its speed, never past it. Prints "GRAVE SOULS". Slice 3a.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmGraveHarvestRuleTest,
	"Cataclysm.DeathGraveyard.EachSoulCutsTheBossesDamageTakenByFifteenPercentAndTheHarvestGainsOneForEveryFourRisenItKills",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmGraveHarvestRuleTest::RunTest(const FString& Parameters)
{
	using Rule = FCataclysmGraveHarvest;

	// THE SHARE OF A BLOW EACH COUNT OF SOULS LETS THROUGH.
	TestEqual(TEXT("**no Souls: the whole blow**"), Rule::DamageTakenShare(0), 1.0f, 0.0001f);
	TestEqual(TEXT("**two Souls, as it starts: 30% less**"), Rule::DamageTakenShare(2), 0.7f, 0.0001f);
	TestEqual(TEXT("**four Souls: 60% less**"), Rule::DamageTakenShare(4), 0.4f, 0.0001f);
	TestEqual(TEXT("held to four"), Rule::DamageTakenShare(9), 0.4f, 0.0001f);
	TestEqual(TEXT("held to none"), Rule::DamageTakenShare(-3), 1.0f, 0.0001f);
	TestEqual(TEXT("**with the phase change's 0.1, four Souls let 4% through**"), Rule::DamageTakenShare(4) * 0.1f,
			  0.04f, 0.0001f);
	TestEqual(TEXT("it starts with two"), Rule::StartingSouls, 2);

	// A BLOW'S SOULS.
	TestEqual(TEXT("**four Risen killed: one more**"), Rule::SoulsAfterTheBlow(2, 4, /*bStruckThePlayer=*/false), 3);
	TestEqual(TEXT("**eight: two more**"), Rule::SoulsAfterTheBlow(1, 8, false), 3);
	TestEqual(TEXT("**seven: still one more, the three left over gaining nothing**"), Rule::SoulsAfterTheBlow(1, 7, true), 2);
	TestEqual(TEXT("**held to four**"), Rule::SoulsAfterTheBlow(3, 12, false), 4);
	TestEqual(TEXT("**three killed and no player struck: one fewer**"), Rule::SoulsAfterTheBlow(2, 3, false), 1);
	TestEqual(TEXT("**none killed and no player struck: one fewer**"), Rule::SoulsAfterTheBlow(2, 0, false), 1);
	TestEqual(TEXT("**held to none**"), Rule::SoulsAfterTheBlow(0, 0, false), 0);
	TestEqual(TEXT("**the player struck, three killed: no change**"), Rule::SoulsAfterTheBlow(2, 3, true), 2);
	TestEqual(TEXT("**the player struck, four killed: one more**"), Rule::SoulsAfterTheBlow(2, 4, true), 3);
	TestTrue(TEXT("a miss is no player and fewer than four"), Rule::MissedWith(3, false));
	TestFalse(TEXT("four Risen is no miss"), Rule::MissedWith(4, false));
	TestFalse(TEXT("the player struck is no miss"), Rule::MissedWith(0, true));

	// THE PULL AND THE DRAW: ACROSS THE GROUND, AT THEIR SPEED, NEVER PAST THE BIER.
	const FVector Bier(1000.0, 2000.0, 50.0);
	const FVector Pulled = Rule::MovedTowards(Bier + FVector(800.0, 0.0, 100.0), Bier, Rule::PullCmPerSecond, 1.0f);
	TestEqual(TEXT("**the pull: 3.5 m in a second**"), FVector::Dist2D(Pulled, Bier), 450.0, 0.01);
	TestEqual(TEXT("its height kept"), Pulled.Z, 150.0, 0.01);
	const FVector Drawn = Rule::MovedTowards(Bier + FVector(0.0, 500.0, 0.0), Bier, Rule::DrawCmPerSecond, 1.0f);
	TestEqual(TEXT("**the draw, faster than the distance left, stops on the bier**"), FVector::Dist2D(Drawn, Bier), 0.0,
			  0.01);

	AddInfo(FString::Printf(TEXT("GRAVE SOULS: share 0 %.2f, 2 %.2f, 4 %.2f; 2 Souls + 4 killed %d, + 3 missed %d, "
								 "+ 3 with the player %d; pulled to %.0f cm"),
							Rule::DamageTakenShare(0), Rule::DamageTakenShare(2), Rule::DamageTakenShare(4),
							Rule::SoulsAfterTheBlow(2, 4, false), Rule::SoulsAfterTheBlow(2, 3, false),
							Rule::SoulsAfterTheBlow(2, 3, true), FVector::Dist2D(Pulled, Bier)));
	return true;
}

/**
 * WHERE A SOUL SHARD LANDS, WITH NO WORLD: 6 m from the player straight towards the bier; when that place is blocked,
 * the same 6 m turned 30 degrees one way and then the other, and so on to 90; then 4 m and 2 m straight towards the
 * bier; then the player's own place. A player on the bier throws it along +X. Its arc rises 1.5 m at its middle and lands
 * at nought. Prints "SOUL SHARD LANDS". Slice 3b.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSoulShardLandingTest,
	"Cataclysm.DeathGraveyard.ASoulShardLandsSixMetresTowardsTheBierAndTurnsAsideFromAnOpenGraveOrAHeadstone",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmSoulShardLandingTest::RunTest(const FString& Parameters)
{
	using Rule = FCataclysmSoulShard;
	const FVector Bier(0.0, 0.0, 90.0);
	const FVector Player(2000.0, 0.0, 90.0);
	const auto Nothing = [](const FVector&) { return false; };

	// STRAIGHT TOWARDS THE BIER.
	const FVector Straight = Rule::LandingPointFor(Player, Bier, Nothing);
	TestTrue(FString::Printf(TEXT("**unblocked, 6 m towards the bier: %s**"), *Straight.ToCompactString()),
			 Straight.Equals(FVector(1400.0, 0.0, 90.0), 0.01));

	// THE STRAIGHT PLACE BLOCKED: TURNED 30 DEGREES, THE FIRST WAY FIRST.
	const auto StraightBlocked = [&Straight](const FVector& Place) { return Place.Equals(Straight, 1.0); };
	const FVector Turned = Rule::LandingPointFor(Player, Bier, StraightBlocked);
	TestEqual(TEXT("**blocked straight ahead: still 6 m out**"), FVector::Dist2D(Turned, Player), 600.0, 0.01);
	const double TurnedBy = FMath::RadiansToDegrees(FMath::Acos(
		FVector::DotProduct((Turned - Player).GetSafeNormal2D(), (Bier - Player).GetSafeNormal2D())));
	TestEqual(TEXT("**and turned 30 degrees**"), TurnedBy, 30.0, 0.01);

	// EVERY TURN AT 6 M BLOCKED: 4 M STRAIGHT; THEN 2 M; THEN THE PLAYER'S OWN PLACE.
	const auto SixBlocked = [&Player](const FVector& Place)
	{
		return FMath::IsNearlyEqual(FVector::Dist2D(Place, Player), 600.0, 1.0);
	};
	const FVector Four = Rule::LandingPointFor(Player, Bier, SixBlocked);
	TestTrue(FString::Printf(TEXT("**every 6 m place blocked: 4 m straight, %s**"), *Four.ToCompactString()),
			 Four.Equals(FVector(1600.0, 0.0, 90.0), 0.01));
	const auto SixAndFourBlocked = [&Player](const FVector& Place)
	{
		return FVector::Dist2D(Place, Player) > 300.0;
	};
	TestTrue(TEXT("**then 2 m**"),
			 Rule::LandingPointFor(Player, Bier, SixAndFourBlocked).Equals(FVector(1800.0, 0.0, 90.0), 0.01));
	const auto Everywhere = [](const FVector&) { return true; };
	TestTrue(TEXT("**everywhere blocked: the player's own place**"),
			 Rule::LandingPointFor(Player, Bier, Everywhere).Equals(Player, 0.01));
	TestTrue(TEXT("**a player on the bier throws it along +X**"),
			 Rule::LandingPointFor(Bier, Bier, Nothing).Equals(Bier + FVector(600.0, 0.0, 0.0), 0.01));
	TestTrue(TEXT("a player 3 m from the bier throws it past the bier"),
			 Rule::LandingPointFor(FVector(300.0, 0.0, 90.0), Bier, Nothing).Equals(FVector(-300.0, 0.0, 90.0), 0.01));

	// THE ARC, AND THE FIGURES.
	TestEqual(TEXT("**the arc starts on the line**"), Rule::ArcHeightAt(0.0f), 0.0f, 0.001f);
	TestEqual(TEXT("**rises 1.5 m at its middle**"), Rule::ArcHeightAt(0.5f), 150.0f, 0.001f);
	TestEqual(TEXT("**and lands on it**"), Rule::ArcHeightAt(1.0f), 0.0f, 0.01f);
	TestEqual(TEXT("it lies 3 s"), Rule::LieSeconds, 3.0f);
	TestEqual(TEXT("it flies at 10 m a second"), Rule::FlyCmPerSecond, 1000.0f);
	TestEqual(TEXT("it is taken within 1.5 m"), Rule::ReachCm, 150.0f);

	AddInfo(FString::Printf(TEXT("SOUL SHARD LANDS: straight %s, blocked turned %.1f deg at %.0f cm, six blocked %s, "
								 "arc 0/0.5/1 %.1f/%.1f/%.1f cm"),
							*Straight.ToCompactString(), TurnedBy, FVector::Dist2D(Turned, Player),
							*Four.ToCompactString(), Rule::ArcHeightAt(0.0f), Rule::ArcHeightAt(0.5f),
							Rule::ArcHeightAt(1.0f)));
	return true;
}

/**
 * THE OPEN GRAVES WITH NO WORLD: one at each headstone's grave place, 3 m in radius; with all 24 open at once, the worst of
 * every draw, the yard's centre line keeps a gap 3.22 m wide from the gate to 5 m from the bier, which the proposal's
 * "at least 3 m clear" asks, read as a gap's width (G1, ruled 2026-12-10). CONTROL: one grave moved 1 m nearer the line
 * narrows it below 3 m. A climb starts 1.8 m down and rises evenly over 1.5 s. Prints "OPEN GRAVES WAY IN". Slice 3c.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmOpenGraveWayInTest,
	"Cataclysm.DeathGraveyard.EveryOpenGraveLeavesAWayInThreeMetresWideFromTheGateAndARisenClimbsOneAndAHalfSeconds",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmOpenGraveWayInTest::RunTest(const FString& Parameters)
{
	using Rule = FCataclysmOpenGrave;
	const TArray<FVector2D> Graves = Rule::EveryGrave();
	TestEqual(TEXT("**one grave for each of the 24 headstones**"), Graves.Num(), FCataclysmGraveyardHeadstones::Count);
	int32 AtTheirPlaces = 0;
	for (int32 Index = 0; Index < Graves.Num(); ++Index)
	{
		AtTheirPlaces += Graves[Index].Equals(FCataclysmGraveRisen::GravePlace(Index), 0.01) ? 1 : 0;
	}
	TestEqual(TEXT("**each at its headstone's grave place**"), AtTheirPlaces, Graves.Num());

	// THE WAY IN, EVERY GRAVE OPEN.
	const float WayIn = Rule::NarrowestWayInCm(Graves);
	TestEqual(TEXT("**every grave open leaves 3.22 m on the centre line**"), WayIn, 322.67f, 0.5f);
	TestTrue(TEXT("**at least the proposal's 3 m**"), WayIn >= Rule::WayInCm);

	// CONTROL: THE GRAVE OF THE HEADSTONE 9 M TOWARDS THE GATE AND 6 M ACROSS, MOVED 1 M NEARER THE LINE.
	TArray<FVector2D> Moved = Graves;
	int32 MovedOne = 0;
	for (FVector2D& Grave : Moved)
	{
		if (MovedOne == 0 && FMath::IsNearlyEqual(Grave.X, -692.0, 1.0) && Grave.Y > 0.0 && Grave.Y < 600.0)
		{
			Grave.Y -= 100.0;
			++MovedOne;
		}
	}
	const float Narrowed = Rule::NarrowestWayInCm(Moved);
	TestEqual(TEXT("set-up: one grave was moved"), MovedOne, 1);
	TestTrue(FString::Printf(TEXT("**CONTROL: moved 1 m nearer, the gap is %.1f cm, under 3 m**"), Narrowed),
			 Narrowed < Rule::WayInCm);
	TestEqual(TEXT("**CONTROL: a grave across the line, 10 m towards the gate, closes it**"),
			  Rule::NarrowestWayInCm({FVector2D(-1000.0, 0.0)}), 0.0f);

	// THE CLIMB, AND THE FIGURES.
	TestEqual(TEXT("**a climb starts 1.8 m down**"), Rule::ClimbDepthAt(0.0f), 180.0f, 0.01f);
	TestEqual(TEXT("**half way through, 0.9 m**"), Rule::ClimbDepthAt(0.75f), 90.0f, 0.01f);
	TestEqual(TEXT("**standing at 1.5 s**"), Rule::ClimbDepthAt(1.5f), 0.0f, 0.01f);
	TestEqual(TEXT("a grave is 3 m in radius"), Rule::RadiusCm, 300.0f);
	TestEqual(TEXT("it deals 40% of the boss's hit a second"), Rule::HitShareOfTheBossPerSecond, 0.40f);
	TestEqual(TEXT("it glows 1 s"), Rule::GlowSeconds, 1.0f);
	TestEqual(TEXT("its Risen climbs 1.5 s"), Rule::ClimbSeconds, 1.5f);
	AddInfo(FString::Printf(TEXT("OPEN GRAVES WAY IN: %d graves, way in %.2f cm, moved 1 m %.2f cm; climb 0/0.75/1.5 s "
								 "%.0f/%.0f/%.0f cm down"),
							Graves.Num(), WayIn, Narrowed, Rule::ClimbDepthAt(0.0f), Rule::ClimbDepthAt(0.75f),
							Rule::ClimbDepthAt(1.5f)));
	return true;
}

/**
 * SOULFALL'S ROW, WITH NO WORLD (slice 3d): its middle circle on the player, its three centres 6 m apart across the
 * ground, the row at right angles to the line from the boss to the player and at the player's height. A boss standing on
 * the player lays it across its own facing. Prints "SOULFALL ROW".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmDeathGraveyardSoulfallRowTest,
	"Cataclysm.DeathGraveyard.SoulfallsRowHasItsMiddleOnThePlayerAndItsCentresSixMetresApartAcrossTheLineFromTheBoss",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmDeathGraveyardSoulfallRowTest::RunTest(const FString& Parameters)
{
	using Attacks = FCataclysmDeathBossAttacks;
	const FVector Boss(0.0, 0.0, 0.0);

	// ALONG X: THE ROW RUNS ALONG Y.
	const FVector Player(1000.0, 0.0, 50.0);
	const TArray<FVector> Row = Attacks::SoulfallCentres(Boss, Player, FVector(0.0, 1.0, 0.0));
	if (!TestEqual(TEXT("**three circles**"), Row.Num(), Attacks::SoulfallCircles))
	{
		return false;
	}
	TestEqual(TEXT("**the middle one on the player, at their height**"), FVector::Dist(Row[0], Player), 0.0, 0.01);
	TestEqual(TEXT("**the second 6 m across**"), FVector::Dist(Row[1], FVector(1000.0, 600.0, 50.0)), 0.0, 0.01);
	TestEqual(TEXT("**the third 6 m the other way**"), FVector::Dist(Row[2], FVector(1000.0, -600.0, 50.0)), 0.0, 0.01);

	// ON A SLANT: STILL AT RIGHT ANGLES TO THE LINE, STILL 6 M APART.
	const FVector Slanted(300.0, 400.0, 0.0);
	const TArray<FVector> Across = Attacks::SoulfallCentres(Boss, Slanted, FVector(1.0, 0.0, 0.0));
	const FVector Step = Across[1] - Across[0];
	TestEqual(TEXT("**on a slant, the next centre is 6 m away**"), Step.Size(), 600.0, 0.01);
	TestEqual(TEXT("**at right angles to the line from the boss**"),
			  FVector::DotProduct(Step.GetSafeNormal(), (Slanted - Boss).GetSafeNormal2D()), 0.0, 0.0001);
	TestEqual(TEXT("**and the third opposite the second**"), FVector::Dist(Across[2], Across[0] - Step), 0.0, 0.01);

	// A BOSS ON THE PLAYER: ACROSS ITS OWN FACING.
	const FVector Forward(0.0, 1.0, 0.0);
	const TArray<FVector> OnIt = Attacks::SoulfallCentres(Boss, FVector(0.5, 0.0, 0.0), Forward);
	TestEqual(TEXT("**a boss within 1 cm of the player lays the row across its facing**"),
			  FVector::DotProduct((OnIt[1] - OnIt[0]).GetSafeNormal(), Forward), 0.0, 0.0001);
	TestEqual(TEXT("**still 6 m apart**"), FVector::Dist(OnIt[1], OnIt[0]), 600.0, 0.01);

	TestEqual(TEXT("each circle is 3 m in radius"), Attacks::SoulfallRadiusCm, 300.0f);
	AddInfo(FString::Printf(TEXT("SOULFALL ROW: along X %s %s %s; slant step %.2f cm, dot %.5f; on the player %s %s"),
							*Row[0].ToCompactString(), *Row[1].ToCompactString(), *Row[2].ToCompactString(), Step.Size(),
							FVector::DotProduct(Step.GetSafeNormal(), (Slanted - Boss).GetSafeNormal2D()),
							*OnIt[1].ToCompactString(), *OnIt[2].ToCompactString()));
	return true;
}

/**
 * GRAVE GRASP'S LANE, WITH NO WORLD (slice 3e): from the boss along the ground through its aim to the yard's wall, the
 * rectangle 20 m by 15 m each way round the bier, or the mausoleum's face 18 m out at plus X where the lane crosses it
 * within its 4 m each side; never stopped by a headstone, which this rule does not know of. At the aim's height. With no
 * bier, or a boss outside the yard, it is 15 m long; a boss standing on its aim sends it along its facing. Prints
 * "GRASP LANE".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmDeathGraveyardGraspLaneTest,
	"Cataclysm.DeathGraveyard.GraveGraspsLaneRunsFromTheBossThroughItsAimToTheYardsWall",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmDeathGraveyardGraspLaneTest::RunTest(const FString& Parameters)
{
	using Attacks = FCataclysmDeathBossAttacks;
	const FVector Bier(1000.0, 2000.0, 0.0);
	const FVector Forward(1.0, 0.0, 0.0);
	const auto End = [&](const FVector& Boss, const FVector& Aim, bool bHasBier = true)
	{
		return Attacks::GraspLaneEnd(Boss, Aim, Bier, bHasBier, Forward);
	};

	// TOWARDS THE MAUSOLEUM: ITS FACE, 18 M OUT, NOT THE WALL BEHIND IT AT 20 M.
	const FVector ToFace = End(Bier, Bier + FVector(900.0, 0.0, 0.0));
	TestEqual(TEXT("**towards the mausoleum it ends at its face, 18 m out**"),
			  FVector::Dist(ToFace, Bier + FVector(1800.0, 0.0, 0.0)), 0.0, 0.01);
	// BESIDE IT: THE YARD'S WALL AT 20 M.
	const FVector Beside = End(Bier + FVector(0.0, 600.0, 0.0), Bier + FVector(900.0, 600.0, 0.0));
	TestEqual(TEXT("**6 m to one side of the mausoleum it ends at the wall, 20 m out**"),
			  FVector::Dist(Beside, Bier + FVector(2000.0, 600.0, 0.0)), 0.0, 0.01);
	// ACROSS: THE SIDE WALL AT 15 M, PAST THE AIM.
	const FVector Across = End(Bier, Bier + FVector(0.0, -900.0, 0.0));
	TestEqual(TEXT("**across the yard it ends at the side wall, 15 m out, past its aim**"),
			  FVector::Dist(Across, Bier + FVector(0.0, -1500.0, 0.0)), 0.0, 0.01);
	// AT A SLANT: THE NEARER OF THE TWO WALLS IT IS HEADING FOR.
	const FVector Slant = End(Bier, Bier + FVector(-300.0, -300.0, 0.0));
	TestEqual(TEXT("**at a slant it ends at the nearer wall**"),
			  FVector::Dist(Slant, Bier + FVector(-1500.0, -1500.0, 0.0)), 0.0, 0.01);
	// FROM A BOSS AWAY FROM THE BIER: THROUGH THE AIM, AT THE AIM'S HEIGHT.
	const FVector Off = End(Bier + FVector(-1000.0, 1000.0, 90.0), Bier + FVector(-1000.0, 0.0, 30.0));
	TestEqual(TEXT("**from a boss away from the bier it runs through its aim to the far wall, at the aim's height**"),
			  FVector::Dist(Off, Bier + FVector(-1000.0, -1500.0, 30.0)), 0.0, 0.01);

	// NO YARD: 15 M.
	const FVector NoBier = End(Bier, Bier + FVector(0.0, 300.0, 0.0), false);
	TestEqual(TEXT("**with no bier it is 15 m long**"), FVector::Dist(NoBier, Bier + FVector(0.0, 1500.0, 0.0)), 0.0, 0.01);
	const FVector Outside = End(Bier + FVector(3000.0, 0.0, 0.0), Bier + FVector(3000.0, 300.0, 0.0));
	TestEqual(TEXT("**from a boss outside the yard it is 15 m long**"),
			  FVector::Dist(Outside, Bier + FVector(3000.0, 1500.0, 0.0)), 0.0, 0.01);
	// ON ITS AIM: ALONG ITS FACING.
	const FVector OnAim = End(Bier, Bier + FVector(0.0, 0.5, 0.0));
	TestEqual(TEXT("**a boss on its aim sends it along its facing**"),
			  FVector::Dist(OnAim, Bier + FVector(1800.0, 0.0, 0.0)), 0.0, 0.01);
	const FVector OnAimTurned = Attacks::GraspLaneEnd(Bier, Bier, Bier, true, FVector(0.0, 1.0, 0.0));
	TestEqual(TEXT("**turned, along its new facing**"), FVector::Dist(OnAimTurned, Bier + FVector(0.0, 1500.0, 0.0)), 0.0,
			  0.01);

	TestEqual(TEXT("its lane is 3 m wide"), 2.0f * Attacks::GraspHalfWidthCm, 300.0f);
	TestEqual(TEXT("its hand runs 15 m a second"), Attacks::GraspSpeedCmPerSecond, 1500.0f);
	TestEqual(TEXT("it strikes for 150%"), Attacks::GraspDamagePercent, 150.0f);
	TestEqual(TEXT("it leaves the player 3 m in front"), Attacks::GraspLeavesAtCm, 300.0f);
	AddInfo(FString::Printf(TEXT("GRASP LANE: face %s, beside %s, across %s, slant %s, off %s, no bier %s, outside %s, "
								 "on its aim %s / %s"),
							*ToFace.ToCompactString(), *Beside.ToCompactString(), *Across.ToCompactString(),
							*Slant.ToCompactString(), *Off.ToCompactString(), *NoBier.ToCompactString(),
							*Outside.ToCompactString(), *OnAim.ToCompactString(), *OnAimTurned.ToCompactString()));
	return true;
}

#endif // WITH_AUTOMATION_TESTS
