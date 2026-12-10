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

#endif // WITH_AUTOMATION_TESTS
