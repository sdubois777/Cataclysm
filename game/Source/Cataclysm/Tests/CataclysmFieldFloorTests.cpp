// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "Dungeon/CataclysmFieldPieces.h"
#include "Dungeon/CataclysmFieldSoil.h"
#include "Dungeon/CataclysmFieldSown.h"
#include "Dungeon/CataclysmFieldStanding.h"
#include "Dungeon/CataclysmFieldTraces.h"
#include "Dungeon/CataclysmFloorPlan.h"

/**
 * WHOLE FLOORS OF WAR'S BATTLEFIELD AS NUMBERS: that no screen is empty while one walks and no way is shut, that carts go where a cart can, that the mud is of three
 * kinds, and that what lies about by the hundred lies in heaps, low, and where it belongs.
 *
 * WHAT THESE CANNOT SAY. Nothing is drawn here: how it looks is for the pictures of `tools/war_field_floor.py`.
 */
namespace CataclysmFieldFloorTest
{
	constexpr float CellCm = 400.0f;

	FCataclysmFloorPlan FieldOf(int32 Seed)
	{
		FCataclysmFloorPlan Plan;
		FCataclysmFieldMaker::Make(Plan, Seed, 1, /*bBossRoom=*/false);
		return Plan;
	}

	/** The cell of a place counted as the marks count. */
	FIntPoint CellOf(float X, float Y)
	{
		return FIntPoint(FMath::FloorToInt32((X - FCataclysmFieldTraces::BeyondCm) / CellCm), FMath::FloorToInt32((Y - FCataclysmFieldTraces::BeyondCm) / CellCm));
	}

	ECataclysmFieldCell KindAt(const FCataclysmFloorPlan& Plan, const FIntPoint& Cell)
	{
		const int32 Index = Plan.IndexOf(Cell);
		return Index == INDEX_NONE ? ECataclysmFieldCell::Plain : Plan.Field.Cells[Index];
	}

	bool IsSeen(const FIntRect& Cells, const FIntPoint& From)
	{
		return FCataclysmFieldStanding::IsOnTheScreen(FVector2f(Cells.Min.X * CellCm, Cells.Min.Y * CellCm), FVector2f(Cells.Max.X * CellCm, Cells.Max.Y * CellCm), From);
	}

	/**
	 * The walked cells to whose middle a body of 175 cm to each side does not come from the arrival, in steps of half a metre, though it has room there. It goes round every
	 * block of what stands and never nearer to a closed cell.
	 */
	int32 NotReachedByTheWidest(const FCataclysmFloorPlan& Plan, const FCataclysmFieldStanding& Standing)
	{
		constexpr float Apart = 50.0f, Round = 175.0f;
		constexpr int32 InACell = 8;
		const int32 Wide = Plan.Width * InACell, Deep = Plan.Height * InACell;
		TArray<bool> Shut;
		Shut.Init(false, Wide * Deep);
		const auto Bar = [&](const FVector& Foot, const FVector& Size, float Yaw)
		{
			const double Turned = FMath::DegreesToRadians(static_cast<double>(Yaw)), Cos = FMath::Cos(Turned), Sin = FMath::Sin(Turned);
			const double Reach = 0.5 * FMath::Sqrt(Size.X * Size.X + Size.Y * Size.Y) + Round;
			const double X0 = Foot.X + 0.5 * Plan.Width * CellCm, Y0 = Foot.Y + 0.5 * Plan.Height * CellCm;
			for (int32 Y = FMath::Max(0, FMath::FloorToInt32((Y0 - Reach) / Apart)); Y < FMath::Min(Deep, FMath::CeilToInt32((Y0 + Reach) / Apart) + 1); ++Y)
			{
				for (int32 X = FMath::Max(0, FMath::FloorToInt32((X0 - Reach) / Apart)); X < FMath::Min(Wide, FMath::CeilToInt32((X0 + Reach) / Apart) + 1); ++X)
				{
					const double ToX = X * Apart - X0, ToY = Y * Apart - Y0;
					const double AwayX = FMath::Max(0.0, FMath::Abs(ToX * Cos + ToY * Sin) - 0.5 * Size.X), AwayY = FMath::Max(0.0, FMath::Abs(ToY * Cos - ToX * Sin) - 0.5 * Size.Y);
					if (AwayX * AwayX + AwayY * AwayY < Round * Round)
					{
						Shut[Y * Wide + X] = true;
					}
				}
			}
		};
		for (int32 Index = 0; Index < Plan.Cells.Num(); ++Index)
		{
			const FIntPoint Cell = Plan.CellAt(Index);
			if (!Plan.IsFloor(Cell))
			{
				Bar(FVector((Cell.X + 0.5 - 0.5 * Plan.Width) * CellCm, (Cell.Y + 0.5 - 0.5 * Plan.Height) * CellCm, 0.0), FVector(CellCm, CellCm, 0.0), 0.0f);
			}
		}
		for (const FCataclysmFieldSolid& Solid : Standing.Blocked)
		{
			if (Solid.bOnWalkedGround)
			{
				Bar(Solid.Foot, Solid.Size, Solid.YawDegrees);
			}
		}
		const auto MiddleOf = [&](const FIntPoint& Cell) { return (Cell.Y * InACell + InACell / 2) * Wide + Cell.X * InACell + InACell / 2; };
		TArray<bool> Come;
		Come.Init(false, Wide * Deep);
		TArray<int32> Queue;
		Queue.Add(MiddleOf(Plan.Entrance));
		Come[Queue[0]] = true;
		for (int32 Read = 0; Read < Queue.Num(); ++Read)
		{
			const int32 Here = Queue[Read];
			for (const int32 Step : {1, -1, Wide, -Wide})
			{
				if (!Shut[Here + Step] && !Come[Here + Step])
				{
					Come[Here + Step] = true;
					Queue.Add(Here + Step);
				}
			}
		}
		int32 Not = 0;
		for (int32 Index = 0; Index < Plan.Cells.Num(); ++Index)
		{
			const FIntPoint Cell = Plan.CellAt(Index);
			Not += Plan.IsFloor(Cell) && !Shut[MiddleOf(Cell)] && !Come[MiddleOf(Cell)] ? 1 : 0;
		}
		return Not;
	}

	/** Cells free between two rectangles of them, the larger of both directions. */
	int32 Between(const FIntRect& A, const FIntRect& B)
	{
		return FMath::Max(FMath::Max(A.Min.X - B.Max.X, B.Min.X - A.Max.X), FMath::Max(A.Min.Y - B.Max.Y, B.Min.Y - A.Max.Y));
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmFieldNoEmptyScreenTest, "Cataclysm.FieldFloor.NoScreenIsEmptyAndMostShowSomethingHigh",
								 EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
/** On the shortest way from the arrival to the stairs of 200 fields. Prints "FIELD SCREENS". */
bool FCataclysmFieldNoEmptyScreenTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmFieldFloorTest;
	int32 Screens = 0, Empty = 0, Two = 0, High = 0;
	for (int32 Seed = 1; Seed <= 200; ++Seed)
	{
		const FCataclysmFloorPlan Plan = FieldOf(Seed);
		const FCataclysmFieldStanding Standing = FCataclysmFieldStanding::Of(Plan);
		for (const FIntPoint& From : Standing.Way)
		{
			// EACH KIND OF CELL AND OF GROUP ONCE: 16 places for the plan's, the last of them the great sword's, and the groups' behind them.
			uint32 Kinds = 0;
			bool bHigh = false;
			for (int32 Y = FMath::Max(0, From.Y - 5); Y < FMath::Min(Plan.Height, From.Y + 6); ++Y)
			{
				for (int32 X = FMath::Max(0, From.X - 2); X < FMath::Min(Plan.Width, From.X + 5); ++X)
				{
					const ECataclysmFieldCell Kind = KindAt(Plan, FIntPoint(X, Y));
					const bool bStands = Kind == ECataclysmFieldCell::Palisade || Kind == ECataclysmFieldCell::Pit || Kind == ECataclysmFieldCell::Tent;
					if ((bStands || Kind == ECataclysmFieldCell::Trench || Kind == ECataclysmFieldCell::Stakes) && IsSeen(FIntRect(X, Y, X + 1, Y + 1), From))
					{
						Kinds |= 1u << static_cast<uint32>(Kind);
						bHigh = bHigh || bStands;
					}
				}
			}
			for (const FCataclysmFieldPlaced& Group : Standing.Groups)
			{
				if (IsSeen(Group.Cells, From))
				{
					Kinds |= 1u << (16 + static_cast<uint32>(Group.Kind));
					bHigh = bHigh || FCataclysmFieldStanding::IsUpright(Group.Kind);
				}
			}
			for (const FCataclysmFieldStood& One : Standing.Pieces)
			{
				const FCataclysmFieldPieceRow& Row = CataclysmFieldPieces::All()[One.Row];
				if (Row.Kind == ECataclysmFieldPieceKind::GreatSword)
				{
					const FVector Foot = One.Place.GetLocation() + FVector(0.5 * Plan.Width * CellCm, 0.5 * Plan.Height * CellCm, 0.0);
					Kinds |= FCataclysmFieldStanding::IsOnTheScreen(FVector2f(FVector2D(Foot + Row.Low)), FVector2f(FVector2D(Foot + Row.High)), From) ? 1u << 15 : 0u;
				}
			}
			++Screens;
			Empty += Kinds == 0 ? 1 : 0;
			Two += (Kinds & (Kinds - 1)) != 0 ? 1 : 0;
			High += bHigh ? 1 : 0;
		}
	}
	AddInfo(FString::Printf(TEXT("FIELD SCREENS: %d of 200 fields; %d empty, %.1f of 100 with two kinds, %.1f with something higher than a metre"), Screens, Empty, 100.0 * Two / Screens, 100.0 * High / Screens));
	TestTrue(TEXT("set-up: there are screens"), Screens > 5000);
	TestEqual(TEXT("**empty screens**"), Empty, 0);
	TestTrue(TEXT("**80 of 100 show two kinds of thing**"), Two * 100 >= Screens * 80);
	TestTrue(TEXT("**60 of 100 show something higher than a metre**"), High * 100 >= Screens * 60);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmFieldWaysStayOpenTest, "Cataclysm.FieldFloor.WhatStandsShutsNoWayAndTakesLittleGround",
								 EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
/** 200 fields. Prints "FIELD GROUPS". */
bool FCataclysmFieldWaysStayOpenTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmFieldFloorTest;
	int32 Cells = 0, Taken = 0, TooMuch = 0, OffTheMud = 0, AtAWay = 0, TooNear = 0, CutOff = 0, Upright = 0, Lying = 0, Swords = 0, PastTheSword = 0;
	FString First;
	for (int32 Seed = 1; Seed <= 200; ++Seed)
	{
		const FCataclysmFloorPlan Plan = FieldOf(Seed);
		const FCataclysmFieldStanding Standing = FCataclysmFieldStanding::Of(Plan);
		int32 Floor = 0, Here = 0;
		for (int32 Index = 0; Index < Plan.Cells.Num(); ++Index)
		{
			const bool bFloor = Plan.IsFloor(Plan.CellAt(Index)), bBlocked = Standing.IsBlocked(Plan.CellAt(Index));
			Floor += bFloor ? 1 : 0;
			Here += bFloor && bBlocked ? 1 : 0;
		}
		Cells += Floor;
		Taken += Here;
		TooMuch += Here * 100 > Floor * FCataclysmFieldStanding::MostInAHundred ? 1 : 0;
		CutOff += NotReachedByTheWidest(Plan, Standing);
		if (Plan.Field.HasSword())
		{
			// SIEGE LINES may close the two other ways over the sword's trench: what is reached without the sword is reached past it too.
			FCataclysmFloorPlan Closed = Plan;
			for (const FCataclysmFieldTrench& Trench : Plan.Field.Trenches)
			{
				for (const int32 Way : Trench.Ways)
				{
					for (const FIntPoint& Lane : {FIntPoint(Trench.X, Way), FIntPoint(Trench.X, Way + 1)})
					{
						if (Trench.X >= Plan.Field.Sword.Min.X && Trench.X < Plan.Field.Sword.Max.X && !Plan.Field.Sword.Contains(FIntPoint(Trench.X, Way)))
						{
							Closed.Fill(Lane);
						}
					}
				}
			}
			++Swords;
			const int32 With = NotReachedByTheWidest(Closed, Standing), Without = NotReachedByTheWidest(Closed, FCataclysmFieldStanding());
			PastTheSword += With > Without ? 1 : 0;
			First = With > Without && First.IsEmpty() ? FString::Printf(TEXT("seed %d: %d cells and %d without what stands"), Seed, With, Without) : First;
		}
		for (int32 One = 0; One < Standing.Groups.Num(); ++One)
		{
			const FCataclysmFieldPlaced& Group = Standing.Groups[One];
			const bool bUpright = FCataclysmFieldStanding::IsUpright(Group.Kind);
			(bUpright ? Upright : Lying) += 1;
			for (int32 Y = Group.Cells.Min.Y; Y < Group.Cells.Max.Y; ++Y)
			{
				for (int32 X = Group.Cells.Min.X; X < Group.Cells.Max.X; ++X)
				{
					OffTheMud += KindAt(Plan, FIntPoint(X, Y)) == ECataclysmFieldCell::Mud ? 0 : 1;
				}
			}
			for (int32 Other = 0; Other < One; ++Other)
			{
				TooNear += Between(Group.Cells, Standing.Groups[Other].Cells) < FCataclysmFieldStanding::FreeBetween ? 1 : 0;
			}
			if (bUpright)
			{
				constexpr int32 Free = FCataclysmFieldStanding::FreeRoundAWay;
				for (const FIntPoint& End : {Plan.Entrance, Plan.Exit})
				{
					AtAWay += Between(Group.Cells, FIntRect(End, End + FIntPoint(1, 1))) < Free ? 1 : 0;
				}
				for (const FCataclysmFieldTrench& Trench : Plan.Field.Trenches)
				{
					for (const int32 Way : Trench.Ways)
					{
						AtAWay += Between(Group.Cells, FIntRect(Trench.X, Way, Trench.X + 1, Way + FCataclysmFieldMaker::WayWide)) < Free ? 1 : 0;
					}
				}
			}
		}
	}
	AddInfo(FString::Printf(TEXT("FIELD GROUPS: %.1f standing and %.1f lying on a field; %.2f of 100 walked cells are stood on"), Upright / 200.0, Lying / 200.0, 100.0 * Taken / Cells));
	TestTrue(TEXT("set-up: groups stand and lie"), Upright > 200 && Lying > 200);
	TestEqual(TEXT("**cells the widest body has room in and does not come to**"), CutOff, 0);
	TestTrue(TEXT("set-up: some fields have the great sword"), Swords > 50);
	TestEqual(FString::Printf(TEXT("**fields where the sword's way is not enough when it is the only one** (%s)"), *First), PastTheSword, 0);
	TestEqual(TEXT("**groups within three cells of a way over a trench, of the arrival or of the stairs**"), AtAWay, 0);
	TestEqual(TEXT("fields where more than five of a hundred cells are stood on"), TooMuch, 0);
	TestEqual(TEXT("cells of groups that are not open mud"), OffTheMud, 0);
	TestEqual(TEXT("groups with less than eight metres between them"), TooNear, 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmFieldPiecesStandTest, "Cataclysm.FieldFloor.ItsPiecesStandWhereTheyMayAndStopABodyAtWhatOneSees",
								 EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
/** 100 fields, every other one with a boss. Prints "FIELD PIECES STAND". */
bool FCataclysmFieldPiecesStandTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmFieldFloorTest;
	using EKind = ECataclysmFieldPieceKind;
	const TConstArrayView<FCataclysmFieldPieceRow> Rows = CataclysmFieldPieces::All();
	int32 Pieces = 0, Blocks = 0, WrongCount = 0, OnWalkedGround = 0, OutsideTaken = 0, Hides = 0, HighAndOpen = 0, TrebuchetNear = 0, Trebuchets = 0, Wrecks = 0, TwiceAWreck = 0, Tables = 0, BesideItsCells = 0, WayOverThem = 0;
	for (int32 Seed = 1; Seed <= 100; ++Seed)
	{
		FCataclysmFloorPlan Plan;
		FCataclysmFieldMaker::Make(Plan, Seed, 1, /*bBossRoom=*/Seed % 2 == 0);
		const FCataclysmFieldStanding Standing = FCataclysmFieldStanding::Of(Plan);
		const auto CellAt = [&Plan](double X, double Y) { return FIntPoint(FMath::FloorToInt32(X / CellCm + 0.5 * Plan.Width), FMath::FloorToInt32(Y / CellCm + 0.5 * Plan.Height)); };
		TArray<int32> Many;
		Many.Init(0, static_cast<int32>(EKind::Single) + 1);
		TArray<int32> Broken;
		for (const FCataclysmFieldStood& One : Standing.Pieces)
		{
			const FCataclysmFieldPieceRow& Row = Rows[One.Row];
			++Many[static_cast<int32>(Row.Kind)];
			++Pieces;
			const FVector Foot = One.Place.GetLocation();
			if (Row.Kind == EKind::EngineBroken)
			{
				++Wrecks;
				TwiceAWreck += Broken.Contains(One.Row) ? 1 : 0;
				Broken.Add(One.Row);
			}
			if (Row.High.Z > 600.0)
			{
				++Trebuchets;
				for (const FIntPoint& Cell : Standing.Way)
				{
					const FVector Here((Cell.X + 0.5 - 0.5 * Plan.Width) * CellCm, (Cell.Y + 0.5 - 0.5 * Plan.Height) * CellCm, 0.0);
					const double X = FMath::Max(0.0, FMath::Abs(Here.X - Foot.X - 0.5 * (Row.Low.X + Row.High.X)) - 0.5 * (Row.High.X - Row.Low.X)), Y = FMath::Max(0.0, FMath::Abs(Here.Y - Foot.Y - 0.5 * (Row.Low.Y + Row.High.Y)) - 0.5 * (Row.High.Y - Row.Low.Y));
					if (X * X + Y * Y < 599.0 * 599.0)
					{
						++TrebuchetNear;
						break;
					}
				}
			}
			// WHAT STOPS NOBODY where one walks is no higher than a step.
			if (Row.Stops.IsEmpty() && Row.High.Z > FCataclysmFieldStanding::HighestLyingCm && Row.Kind != EKind::FarEnd && Plan.IsFloor(CellAt(Foot.X, Foot.Y)))
			{
				++HighAndOpen;
			}
		}
		const auto Count = [&Many](EKind Kind) { return Many[static_cast<int32>(Kind)]; };
		int32 Boarded = 0, StakesCells = 0;
		for (const ECataclysmFieldCell Kind : Plan.Field.Cells)
		{
			Boarded += Kind == ECataclysmFieldCell::Boards ? 1 : 0;
			StakesCells += Kind == ECataclysmFieldCell::Stakes ? 1 : 0;
		}
		Tables += Count(EKind::Table);
		WrongCount += Standing.Engines.Num() == Plan.Field.Pits.Num() && !Standing.Engines.Contains(INDEX_NONE) && Count(EKind::Bridge) * 2 == Boarded * 3 && Count(EKind::GreatSword) == (Plan.Field.HasSword() ? 1 : 0)
			&& Count(EKind::FarEnd) == 1 && Count(EKind::Gate) == 1 && Count(EKind::PalisadeCornerLow) == 2 && Count(EKind::Stakes) >= StakesCells * 2 && Count(EKind::Table) == (Seed % 2 == 0 ? 1 : 0) ? 0 : 1;

		for (const FCataclysmFieldSolid& Solid : Standing.Blocked)
		{
			++Blocks;
			const double Turned = FMath::DegreesToRadians(static_cast<double>(Solid.YawDegrees)), Cos = FMath::Cos(Turned), Sin = FMath::Sin(Turned);
			double Farthest = -1.0e9;
			for (int32 Corner = 0; Corner < 4; ++Corner)
			{
				// 36 CM IN on walked ground, for a group that is a little turned reaches so far past its cells at most; elsewhere a centimetre.
				const double In = Solid.bOnWalkedGround ? 72.0 : 2.0;
				const double X = (Corner % 2 ? 0.5 : -0.5) * FMath::Max(0.0, Solid.Size.X - In), Y = (Corner / 2 ? 0.5 : -0.5) * FMath::Max(0.0, Solid.Size.Y - In);
				const double AtX = Solid.Foot.X + X * Cos - Y * Sin, AtY = Solid.Foot.Y + X * Sin + Y * Cos;
				const FIntPoint Cell = CellAt(AtX, AtY);
				OnWalkedGround += !Solid.bOnWalkedGround && Plan.IsFloor(Cell) ? 1 : 0;
				OutsideTaken += Solid.bOnWalkedGround && !Standing.IsBlocked(Cell) ? 1 : 0;
				Farthest = FMath::Max(Farthest, AtX);
			}
			// WHAT IT HIDES: walked ground more than 60 cm behind its cells, and for its turn as much again as above.
			const double Behind = Farthest + 0.5774 * Solid.Size.Z - FCataclysmFieldStanding::MostHiddenCm - 15.0;
			const FIntPoint Last = CellAt(Behind, Solid.Foot.Y);
			Hides += Solid.Size.Z > 90.0 && Plan.IsFloor(Last) && !Standing.IsBlocked(Last) ? 1 : 0;
		}
		for (const FIntPoint& Cell : Standing.Way)
		{
			WayOverThem += Standing.IsTaken(Cell) ? 1 : 0;
		}
		for (const FIntPoint& Cell : Standing.Taken)
		{
			BesideItsCells += Plan.IsFloor(Cell) ? 0 : 1;
		}
	}
	AddInfo(FString::Printf(TEXT("FIELD PIECES STAND: %d pieces and %d blocks a field; %d trebuchets, %d wrecks, %d tables in 100 fields"), Pieces / 100, Blocks / 100, Trebuchets, Wrecks, Tables));
	TestTrue(TEXT("set-up: pieces and blocks stand"), Pieces > 20000 && Blocks > 10000 && Trebuchets > 20 && Wrecks > 50);
	TestEqual(TEXT("**fields with a bridge, an engine, a gate, a sword, a table or a far end too few or too many**"), WrongCount, 0);
	TestEqual(TEXT("**corners of a block on walked ground that the plan closes nowhere**"), OnWalkedGround, 0);
	TestEqual(TEXT("**corners of a block outside the cells that are taken**"), OutsideTaken, 0);
	TestEqual(TEXT("cells taken that were never walked"), BesideItsCells, 0);
	TestEqual(TEXT("**cells of the way with something on them**"), WayOverThem, 0);
	TestEqual(TEXT("**blocks that hide walked ground behind their cells**"), Hides, 0);
	TestEqual(TEXT("**things higher than a step that one walks through**"), HighAndOpen, 0);
	TestEqual(TEXT("**trebuchets nearer than six metres to the way**"), TrebuchetNear, 0);
	TestEqual(TEXT("the same wreck twice on a field"), TwiceAWreck, 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmFieldCartsTest, "Cataclysm.FieldFloor.CartsGoRoundEverythingAndOverATrenchOnlyByItsWays",
								 EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
/** 100 fields, every 25 cm of every track. */
bool FCataclysmFieldCartsTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmFieldFloorTest;
	int32 Looked = 0, InATrench = 0, ThroughThings = 0, Without = 0, Unburnt = 0, NotWorn = 0;
	FString First;
	for (int32 Seed = 1; Seed <= 100; ++Seed)
	{
		const FCataclysmFloorPlan Plan = FieldOf(Seed);
		const FCataclysmFieldStanding Standing = FCataclysmFieldStanding::Of(Plan);
		const FCataclysmFieldMarks Marks = FCataclysmFieldTraces::Of(Plan, Standing);
		Without += Marks.Tracks.IsEmpty() ? 1 : 0;
		Unburnt += Marks.Burnt.Num() < Plan.Field.Pits.Num() ? 1 : 0;
		NotWorn += Marks.Worn.IsEmpty() ? 1 : 0;
		for (const FCataclysmFieldMarks::FTrack& Track : Marks.Tracks)
		{
			for (int32 Leg = 0; Leg + 1 < Track.Points.Num(); ++Leg)
			{
				const FVector2f Way = Track.Points[Leg + 1] - Track.Points[Leg];
				const int32 Parts = FMath::Max(1, FMath::CeilToInt32(Way.Size() / 25.0f));
				for (int32 Part = 0; Part < Parts; ++Part)
				{
					const FVector2f At = Track.Points[Leg] + Way * (static_cast<float>(Part) / Parts);
					const FIntPoint Cell = CellOf(At.X, At.Y);
					const ECataclysmFieldCell Kind = KindAt(Plan, Cell);
					const bool bTrench = Kind == ECataclysmFieldCell::Trench, bThing = Kind == ECataclysmFieldCell::Tent || Kind == ECataclysmFieldCell::Stakes || Kind == ECataclysmFieldCell::Palisade || Kind == ECataclysmFieldCell::Pit || Standing.IsBlocked(Cell);
					++Looked;
					InATrench += bTrench ? 1 : 0;
					ThroughThings += bThing ? 1 : 0;
					if ((bTrench || bThing) && First.IsEmpty())
					{
						First = FString::Printf(TEXT("the first: seed %d, cell (%d, %d)"), Seed, Cell.X, Cell.Y);
					}
				}
			}
		}
	}
	AddInfo(FString::Printf(TEXT("FIELD CARTS: %d places looked at. %s"), Looked, *First));
	TestTrue(TEXT("set-up: carts went somewhere"), Looked > 50000);
	TestEqual(TEXT("fields no cart drove over"), Without, 0);
	TestEqual(TEXT("**places where a cart drove into a trench**"), InATrench, 0);
	TestEqual(TEXT("**places where a cart drove through a tent, stakes, a palisade, a bank or what stands**"), ThroughThings, 0);
	TestEqual(TEXT("fields with an engine on unburnt earth"), Unburnt, 0);
	TestEqual(TEXT("fields nobody wore down"), NotWorn, 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmFieldWholeGroundTest, "Cataclysm.FieldFloor.TheWholeGroundHasNoHoleAndNothingOfItLiesTwice",
								 EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
/**
 * Three whole fields, with the brow, trenches with boarded and with filled ways, pits and stakes in them. Seen from above the triangles fill the field once, and where
 * two parts of the ground meet they meet at one height. Prints "FIELD WHOLE".
 */
bool FCataclysmFieldWholeGroundTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmFieldFloorTest;
	constexpr float SquareCm = 100.0f;
	int32 Boarded = 0, FilledUp = 0, Pits = 0, Stakes = 0;
	for (int32 Seed = 1; Seed <= 3; ++Seed)
	{
		const FCataclysmFloorPlan Plan = FieldOf(Seed);
		const FCataclysmFieldMarks Marks = FCataclysmFieldTraces::Of(Plan, FCataclysmFieldStanding::Of(Plan));
		for (const ECataclysmFieldCell Kind : Plan.Field.Cells)
		{
			Boarded += Kind == ECataclysmFieldCell::Boards ? 1 : 0;
			FilledUp += Kind == ECataclysmFieldCell::Filled ? 1 : 0;
		}
		Pits += Marks.Rings.Num();
		Stakes += Marks.Banks.Num();
		TArray<FCataclysmFieldSoil::FSheet> Sheets;
		FCataclysmFieldSoil::Of(Marks).MakeSheets(Sheets);

		// THE SUM from above, and the sides of triangles that have no neighbour in their own part, by the square of a metre they lie in.
		double Area = 0.0;
		int32 Folded = 0, Triangles = 0, Shadows = 0;
		const int32 Wide = FMath::CeilToInt32(Marks.Size.X / SquareCm) + 2, Deep = FMath::CeilToInt32(Marks.Size.Y / SquareCm) + 2;
		struct FSide
		{
			FVector3f A;
			FVector3f B;
			int32 Sheet = 0;
		};
		TArray<TArray<FSide>> Sides;
		Sides.SetNum(Wide * Deep);
		TArray<FSide> Ends;
		for (int32 Which = 0; Which < Sheets.Num(); ++Which)
		{
			const FCataclysmFieldSoil::FSheet& Sheet = Sheets[Which];
			Shadows += Sheet.bCastsShadow ? Sheet.Corners.Num() / 3 : 0;
			TArray<FIntPoint> Of;
			for (int32 Corner = 0; Corner + 2 < Sheet.Corners.Num(); Corner += 3)
			{
				const FVector3f A = Sheet.Points[Sheet.Corners[Corner]], B = Sheet.Points[Sheet.Corners[Corner + 1]], C = Sheet.Points[Sheet.Corners[Corner + 2]];
				const double Its = 0.5 * static_cast<double>((B.Y - A.Y) * (C.X - A.X) - (B.X - A.X) * (C.Y - A.Y));
				Area += Its;
				Folded += Its < -0.5 ? 1 : 0;
				++Triangles;
				for (int32 K = 0; K < 3; ++K)
				{
					const int32 From = Sheet.Corners[Corner + K], To = Sheet.Corners[Corner + (K + 1) % 3];
					Of.Add(FIntPoint(FMath::Min(From, To), FMath::Max(From, To)));
				}
			}
			Of.Sort([](const FIntPoint& One, const FIntPoint& Other) { return One.X != Other.X ? One.X < Other.X : One.Y < Other.Y; });
			for (int32 Index = 0; Index < Of.Num(); ++Index)
			{
				if ((Index > 0 && Of[Index] == Of[Index - 1]) || (Index + 1 < Of.Num() && Of[Index] == Of[Index + 1]))
				{
					continue;
				}
				const FSide Side = {Sheet.Points[Of[Index].X], Sheet.Points[Of[Index].Y], Which};
				Ends.Add(Side);
				for (int32 Y = FMath::Max(0, FMath::FloorToInt32((FMath::Min(Side.A.Y, Side.B.Y) - 1.0f) / SquareCm)); Y <= FMath::Min(Deep - 1, FMath::FloorToInt32((FMath::Max(Side.A.Y, Side.B.Y) + 1.0f) / SquareCm)); ++Y)
				{
					for (int32 X = FMath::Max(0, FMath::FloorToInt32((FMath::Min(Side.A.X, Side.B.X) - 1.0f) / SquareCm)); X <= FMath::Min(Wide - 1, FMath::FloorToInt32((FMath::Max(Side.A.X, Side.B.X) + 1.0f) / SquareCm)); ++X)
					{
						Sides[Y * Wide + X].Add(Side);
					}
				}
			}
		}
		const auto AtTheRim = [&Marks](const FVector3f& At) { return At.X < 1.0f || At.Y < 1.0f || At.X > Marks.Size.X - 1.0f || At.Y > Marks.Size.Y - 1.0f; };
		int32 Gaps = 0, Met = 0;
		float Widest = 0.0f;
		FVector3f Where = FVector3f::ZeroVector;
		for (const FSide& End : Ends)
		{
			const FVector3f At = (End.A + End.B) * 0.5f;
			if (AtTheRim(At))
			{
				continue;
			}
			// THE NEAREST PLACE of another part's side to the middle of this one.
			float Nearest = 1.0e6f;
			const int32 Square = FMath::Clamp(FMath::FloorToInt32(At.Y / SquareCm), 0, Deep - 1) * Wide + FMath::Clamp(FMath::FloorToInt32(At.X / SquareCm), 0, Wide - 1);
			for (const FSide& Other : Sides[Square])
			{
				if (Other.Sheet == End.Sheet && Other.A == End.A && Other.B == End.B)
				{
					continue;
				}
				const FVector3f Way = Other.B - Other.A, To = At - Other.A;
				const float Share = FMath::Clamp((To | Way) / FMath::Max(Way | Way, 0.01f), 0.0f, 1.0f);
				const FVector3f Off = To - Way * Share;
				Nearest = FMath::Min(Nearest, Off | Off);
			}
			++Met;
			Nearest = FMath::Sqrt(Nearest);
			Gaps += Nearest > 1.0f ? 1 : 0;
			if (Nearest > Widest)
			{
				Widest = Nearest;
				Where = At;
			}
		}
		AddInfo(FString::Printf(TEXT("FIELD WHOLE: field %d: %d triangles, %d of them cast a shadow; %d sides met, the widest gap %.2f cm at (%.0f, %.0f, %.0f)"), Seed, Triangles, Shadows, Met, Widest, Where.X, Where.Y, Where.Z));
		TestTrue(*FString::Printf(TEXT("**field %d: seen from above its triangles fill it once (%.5f)**"), Seed, Area / (static_cast<double>(Marks.Size.X) * Marks.Size.Y)), FMath::Abs(Area / (static_cast<double>(Marks.Size.X) * Marks.Size.Y) - 1.0) < 0.0005);
		TestEqual(*FString::Printf(TEXT("**field %d: triangles that lie upside down**"), Seed), Folded, 0);
		TestEqual(*FString::Printf(TEXT("**field %d: gaps wider than a centimetre between two parts**"), Seed), Gaps, 0);
		TestTrue(TEXT("set-up: parts meet"), Met > 1000);
	}
	TestTrue(TEXT("set-up: there were boarded ways, filled ways, pits and stakes"), Boarded > 0 && FilledUp > 0 && Pits > 0 && Stakes > 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmFieldSownTest, "Cataclysm.FieldFloor.ThreeKindsOfMudAndWhatIsSownLiesLowAndInHeaps",
								 EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
/** Three whole fields. Prints "FIELD SOWN". */
bool FCataclysmFieldSownTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmFieldFloorTest;
	for (int32 Seed = 1; Seed <= 3; ++Seed)
	{
		const FCataclysmFloorPlan Plan = FieldOf(Seed);
		const FCataclysmFieldStanding Standing = FCataclysmFieldStanding::Of(Plan);
		const FCataclysmFieldMarks Marks = FCataclysmFieldTraces::Of(Plan, Standing);
		const FCataclysmFieldSoil Soil = FCataclysmFieldSoil::Of(Marks);
		const FCataclysmFieldSown Sown = FCataclysmFieldSown::Of(Soil, Marks, Plan, Standing);
		const FString Which = FString::Printf(TEXT("field %d: "), Seed);

		// THE MUD'S KINDS, over walked ground.
		int32 Kinds[3] = {}, Points = 0, Dug = 0;
		for (int32 Y = 0; Y < Soil.Deep; ++Y)
		{
			for (int32 X = 0; X < Soil.Wide; ++X)
			{
				const FVector2f At = Soil.PlaceOf(X, Y);
				if (Plan.IsFloor(CellOf(At.X, At.Y)))
				{
					const float Kind = Soil.Smooth[Soil.IndexOf(X, Y)];
					++Kinds[Kind < 0.25f ? 0 : Kind < 0.75f ? 1 : 2];
					++Points;
				}
				Dug += Soil.Fresh[Soil.IndexOf(X, Y)] > 0.5f ? 1 : 0;
			}
		}
		const double Trodden = 100.0 * Kinds[0] / Points, Smooth = 100.0 * Kinds[1] / Points, Crust = 100.0 * Kinds[2] / Points;
		TestTrue(Which + TEXT("**30 to 50 of 100 are trodden, 30 to 50 smooth, 12 to 28 dry**"), Trodden > 30.0 && Trodden < 50.0 && Smooth > 30.0 && Smooth < 50.0 && Crust > 12.0 && Crust < 28.0);

		int32 OverATrench = 0, UnderThings = 0, Alone = 0, OnDug = 0;
		for (int32 Kind = 0; Kind < FCataclysmFieldSown::Kinds; ++Kind)
		{
			const ECataclysmFieldSown What = static_cast<ECataclysmFieldSown>(Kind);
			const bool bInHeaps = What != ECataclysmFieldSown::Clod && What != ECataclysmFieldSown::Tuft && What != ECataclysmFieldSown::Stone;
			for (const TArray<FTransform>& Form : Sown.Places[Kind])
			{
				for (const FTransform& One : Form)
				{
					const FVector2f At(static_cast<float>(One.GetLocation().X), static_cast<float>(One.GetLocation().Y));
					const FIntPoint Cell = CellOf(At.X, At.Y);
					const ECataclysmFieldCell There = KindAt(Plan, Cell);
					OverATrench += There == ECataclysmFieldCell::Boards ? 1 : 0;
					UnderThings += Standing.Groups.ContainsByPredicate([&Cell](const FCataclysmFieldPlaced& Each) { return Each.Kind != ECataclysmFieldGroup::FullCrater && Each.Cells.Contains(Cell); }) ? 1 : 0;
					UnderThings += Standing.IsBlocked(Cell) && What == ECataclysmFieldSown::Tuft ? 1 : 0;
					bool bAtAHeap = !bInHeaps;
					for (int32 Heap = 0; !bAtAHeap && Heap < Sown.Heaps.Num(); ++Heap)
					{
						bAtAHeap = (Sown.Heaps[Heap] - At).Size() < FCataclysmFieldSown::HeapCm + 1.0f;
					}
					Alone += bAtAHeap ? 0 : 1;
					if (What == ECataclysmFieldSown::Clod)
					{
						const int32 X = FMath::Clamp(FMath::RoundToInt32(At.X / FCataclysmFieldSoil::StepCm), 0, Soil.Wide - 1), Y = FMath::Clamp(FMath::RoundToInt32(At.Y / FCataclysmFieldSoil::StepCm), 0, Soil.Deep - 1);
						OnDug += Soil.Fresh[Soil.IndexOf(X, Y)] > 0.5f ? 1 : 0;
					}
				}
			}
		}
		const int32 Clods = Sown.CountOf(ECataclysmFieldSown::Clod);
		const double There = static_cast<double>(OnDug) / FMath::Max(1, Dug), Elsewhere = static_cast<double>(Clods - OnDug) / FMath::Max(1, Soil.Wide * Soil.Deep - Dug);
		AddInfo(FString::Printf(TEXT("FIELD SOWN: %smud trodden %.0f, smooth %.0f, dry %.0f of 100; %d clods, %.0f times as thick where somebody dug; %d stones, %d tufts, %d straw, %d splinters, %d arrows in %d heaps"), *Which, Trodden,
								Smooth, Crust, Clods, There / FMath::Max(1.0e-9, Elsewhere), Sown.CountOf(ECataclysmFieldSown::Stone), Sown.CountOf(ECataclysmFieldSown::Tuft), Sown.CountOf(ECataclysmFieldSown::Straw),
								Sown.CountOf(ECataclysmFieldSown::Splinter), Sown.CountOf(ECataclysmFieldSown::Arrow), Sown.Heaps.Num()));
		TestTrue(Which + TEXT("set-up: all kinds are there"), Clods > 2000 && Sown.CountOf(ECataclysmFieldSown::Stone) > 100 && Sown.CountOf(ECataclysmFieldSown::Tuft) > 300 && Sown.CountOf(ECataclysmFieldSown::Arrow) > 50);
		TestTrue(Which + TEXT("**clods lie ten times as thick where somebody dug**"), There > 10.0 * Elsewhere);
		TestEqual(Which + TEXT("things on the boards over a trench"), OverATrench, 0);
		TestEqual(Which + TEXT("**things sown under what stands or lies there**"), UnderThings, 0);
		TestEqual(Which + TEXT("**straw, splinters and arrows outside a heap**"), Alone, 0);
	}
	return true;
}

#endif // WITH_AUTOMATION_TESTS
