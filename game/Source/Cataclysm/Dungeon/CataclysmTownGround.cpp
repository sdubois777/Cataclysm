// Copyright Stephen Dubois. All Rights Reserved.

#include "Dungeon/CataclysmTownGround.h"

#include "Dungeon/CataclysmFloorGenerator.h"

namespace CataclysmTownGround
{
	/** How high things are, in centimetres, where the camera's view allows it. */
	constexpr float HouseHighCm = 550.0f;
	constexpr float BrokenHouseHighCm = 280.0f;
	constexpr float WallHighCm = 400.0f;
	constexpr float ColumnHighCm = 400.0f;
	constexpr float TombHighCm = 80.0f;
	constexpr float RuinHighCm = 75.0f;
	constexpr float FountainHighCm = 80.0f;

	/** What `FCataclysmTownMaker` leaves free on each side of a house's cells: its houses are turned within that. */
	constexpr float HouseInsetCm = 30.0f;
}

TConstArrayView<FCataclysmGroundPieceKind> ACataclysmTownGround::Kinds() const
{
	// THE PLAN'S EXPECTATION OF THE FINISHED TOWN, part 4 of the plan the owner's floor is built from: 82 models. The
	// triangles are the middle or the upper end of what it names for each.
	static const FCataclysmGroundPieceKind Pieces[] = {
		{12, 11, false, 0.20f},	// Ground: 1,452 triangles
		{10, 11, false, 0.13f},	// TornEdge: 1,452
		{6, 41, true, 0.30f},		// House: 20,172
		{8, 16, true, 0.26f},		// Masonry: 3,072
		{5, 29, true, 0.05f},		// Arm: 10,092
		{4, 6, false, 0.60f},		// Eye: 432
		{12, 11, true, 0.22f},		// Thing: 1,452
		{10, 6, false, 0.16f},		// Rubble: 432
		{6, 10, false, 0.10f},		// Drift: 1,200
		{8, 36, true, 0.32f},		// Large: 15,552
		{1, 1, false, 0.03f},		// CityBelow: 12
	};
	static_assert(UE_ARRAY_COUNT(Pieces) == static_cast<int32>(ECataclysmTownPiece::Count),
				  "every kind of piece needs its models");
	return Pieces;
}

FVector ACataclysmTownGround::Shaped(int32 Kind, int32 Form, const FVector& At) const
{
	const FVector Asked = At * 4.0 + FVector(Form * 17.3 + 0.5, Kind * 9.1 + 0.5, 0.5);
	const double Rough = FMath::PerlinNoise3D(Asked);
	const double Fine = FMath::PerlinNoise3D(Asked * 3.0);
	switch (static_cast<ECataclysmTownPiece>(Kind))
	{
	case ECataclysmTownPiece::TornEdge:
	{
		// ITS OUTER SIDE, +Y, IS TORN AND HANGS INWARDS; its top is level.
		const double Out = FMath::Max(0.0, At.Y + 0.5);
		const double Below = 0.5 - At.Z;
		return FVector(At.X, At.Y - Out * (0.22 + 0.45 * Rough + 0.15 * Fine + 0.45 * Below * Below),
					   At.Z - (At.Z < 0.0 ? 0.35 * Rough : 0.0));
	}
	case ECataclysmTownPiece::Arm:
	{
		// THICK AT ITS FOOT, THIN AT ITS TOP, AND BENT.
		const double Up = At.Z + 0.5;
		const double Thick = 1.0 - 0.75 * Up;
		const double Bend = FMath::Sin(Up * 2.6 + Form) * 0.6 * Up;
		return FVector(At.X * Thick + Bend + 0.08 * Fine, At.Y * Thick + Bend * 0.5 + 0.08 * Rough, At.Z);
	}
	case ECataclysmTownPiece::Drift:
	case ECataclysmTownPiece::Rubble:
	case ECataclysmTownPiece::Eye:
		return At * (0.85 + 0.45 * Rough + 0.15 * Fine);
	case ECataclysmTownPiece::Ground:
	case ECataclysmTownPiece::CityBelow:
		return At;
	default:
		return At * (1.0 + 0.03 * Fine);
	}
}

TArray<FCataclysmTownSolid> ACataclysmTownGround::SolidsOf(const FCataclysmFloorPlan& Plan)
{
	using namespace CataclysmTownGround;
	TArray<FCataclysmTownSolid> Found;
	const FCataclysmTownPlan& Town = Plan.Town;
	if (Town.Cells.Num() != Plan.Cells.Num())
	{
		return Found;
	}
	const float Cell = FCataclysmFloorGenerator::CellSizeCm;

	for (const FCataclysmTownHouse& House : Town.Houses)
	{
		FCataclysmTownSolid Solid;
		Solid.Kind = ECataclysmTownCell::House;
		Solid.bLow = HidesWalkedGround(Plan, House.Cells);
		Solid.Foot = FromTheMiddle(Plan, House.MiddleCm.X / static_cast<double>(Cell),
								   House.MiddleCm.Y / static_cast<double>(Cell));
		Solid.Size = FVector(House.Cells.Width() * Cell - 2.0f * HouseInsetCm,
							 House.Cells.Height() * Cell - 2.0f * HouseInsetCm,
							 Solid.bLow ? LowCm : House.bBroken ? BrokenHouseHighCm : HouseHighCm);
		Solid.YawDegrees = House.TurnDegrees;
		Found.Add(Solid);
	}

	for (int32 Index = 0; Index < Town.Cells.Num(); ++Index)
	{
		const FIntPoint Here = Plan.CellAt(Index);
		FCataclysmTownSolid Solid;
		Solid.Kind = Town.Cells[Index];
		Solid.bLow = HidesWalkedGround(Plan, FIntRect(Here, Here + FIntPoint(1, 1)));
		Solid.Foot = FromTheMiddle(Plan, Here.X + 0.5, Here.Y + 0.5);
		switch (Solid.Kind)
		{
		case ECataclysmTownCell::Wall:
			Solid.Size = FVector(Cell, Cell, Solid.bLow ? LowCm : WallHighCm);
			break;
		case ECataclysmTownCell::Column:
			Solid.Size = FVector(110.0f, 110.0f, Solid.bLow ? LowCm : ColumnHighCm);
			break;
		case ECataclysmTownCell::Tomb:
			Solid.Size = FVector(230.0f, 120.0f, TombHighCm);
			break;
		case ECataclysmTownCell::Ruin:
			Solid.Size = FVector(330.0f, 330.0f, RuinHighCm);
			break;
		case ECataclysmTownCell::Fountain:
			// ONE BASIN ON ITS FOUR CELLS, put up at the first of them.
			if (Here != Town.Fountain)
			{
				continue;
			}
			Solid.Foot = FromTheMiddle(Plan, Here.X + 1.0, Here.Y + 1.0);
			Solid.Size = FVector(2.0f * Cell - 80.0f, 2.0f * Cell - 80.0f, FountainHighCm);
			break;
		default:
			// A HOUSE'S CELLS ARE ITS HOUSE'S, above, and the rest is walked on or is the depth.
			continue;
		}
		Found.Add(Solid);
	}
	return Found;
}

void ACataclysmTownGround::Place(const FCataclysmFloorPlan& Plan, FPlaces& Places) const
{
	using namespace CataclysmTownGround;
	const float Cell = FCataclysmFloorGenerator::CellSizeCm;
	FRandomStream& Stream = Places.Stream;
	const auto Put = [&Places](ECataclysmTownPiece Kind, const FVector& Middle, const FVector& Size, const FRotator& Turn)
	{
		Places.Put(static_cast<int32>(Kind), Middle, Size, Turn);
	};
	const auto Yaw = [](double Degrees) { return FPlaces::Yaw(Degrees); };

	// THE GROUND, under everything that is not the depth, and its torn side wherever the depth begins.
	TArray<FIntPoint> Rim;
	TArray<FIntPoint> Closed;
	const FIntPoint Steps[4] = {FIntPoint(1, 0), FIntPoint(-1, 0), FIntPoint(0, 1), FIntPoint(0, -1)};
	const auto IsDepth = [&Plan](const FIntPoint& At)
	{
		const int32 Index = Plan.IndexOf(At);
		return Index == INDEX_NONE || Plan.Town.Cells[Index] == ECataclysmTownCell::Depth;
	};
	for (int32 Index = 0; Index < Plan.Town.Cells.Num(); ++Index)
	{
		const FIntPoint Here = Plan.CellAt(Index);
		if (IsDepth(Here))
		{
			continue;
		}
		const FVector Middle = FromTheMiddle(Plan, Here.X + 0.5, Here.Y + 0.5);
		constexpr float Slab = 40.0f;
		Put(ECataclysmTownPiece::Ground, Middle - FVector(0.0, 0.0, Slab * 0.5), FVector(Cell, Cell, Slab),
			FRotator::ZeroRotator);
		if (!Plan.IsFloor(Here))
		{
			Closed.Add(Here);
		}
		for (const FIntPoint& Step : Steps)
		{
			if (!IsDepth(Here + Step))
			{
				continue;
			}
			Rim.AddUnique(Here);
			// ITS TORN SIDE LOOKS OUT and reaches at most `TornReachCm` past the ground; 5 cm lower, so the two are never
			// drawn at one height.
			constexpr float Deep = 160.0f;
			const float High = Stream.FRandRange(180.0f, 340.0f);
			const FVector Out(Step.X, Step.Y, 0.0);
			Put(ECataclysmTownPiece::TornEdge,
				Middle + Out * (Cell * 0.5f + TornReachCm - Deep * 0.5f) - FVector(0.0, 0.0, 5.0f + High * 0.5f),
				FVector(Cell, Deep, High), Yaw(Out.Rotation().Yaw - 90.0));
		}
	}

	// WHAT IS SOLID: a block that stops, and what is drawn of it.
	const TArray<FCataclysmTownSolid> Standing = SolidsOf(Plan);
	for (const FCataclysmTownSolid& Solid : Standing)
	{
		const FVector Middle = Solid.Foot + FVector(0.0, 0.0, Solid.Size.Z * 0.5);
		Places.Stop(Solid);
		Put(Solid.Kind == ECataclysmTownCell::House		? ECataclysmTownPiece::House
				: Solid.Kind == ECataclysmTownCell::Fountain ? ECataclysmTownPiece::Large
															 : ECataclysmTownPiece::Masonry,
			Middle, Solid.Size, Yaw(Solid.YawDegrees));
	}

	// THE CHAPEL'S CORNERS, higher than its walls, where the camera sees past them.
	const FIntRect& Room = Plan.Town.ChapelRoom;
	for (const FIntPoint& Corner : {FIntPoint(Room.Min.X - 1, Room.Min.Y - 1), FIntPoint(Room.Max.X, Room.Min.Y - 1),
									FIntPoint(Room.Min.X - 1, Room.Max.Y), FIntPoint(Room.Max.X, Room.Max.Y)})
	{
		const int32 Index = Plan.IndexOf(Corner);
		if (Index != INDEX_NONE && Plan.Town.Cells[Index] == ECataclysmTownCell::Wall
			&& !HidesWalkedGround(Plan, FIntRect(Corner, Corner + FIntPoint(1, 1))))
		{
			constexpr float High = 650.0f;
			Put(ECataclysmTownPiece::Large, FromTheMiddle(Plan, Corner.X + 0.5, Corner.Y + 0.5) + FVector(0, 0, High * 0.5),
				FVector(Cell * 0.8f, Cell * 0.8f, High), FRotator::ZeroRotator);
		}
	}

	// THE ARMS, out of the depth beside the ground, and eyes on them. None rises where it would hide walked ground.
	constexpr int32 Arms = 30;
	constexpr int32 EyesOnAnArm = 5;
	for (int32 Arm = 0; Arm < Arms && !Rim.IsEmpty(); ++Arm)
	{
		const FIntPoint At = Rim[Stream.RandRange(0, Rim.Num() - 1)];
		const FIntPoint Step = Steps[Stream.RandRange(0, 3)];
		const FIntPoint Beside = IsDepth(At + Step) ? At + Step : At;
		const bool bLow = !IsDepth(Beside) || HidesWalkedGround(Plan, FIntRect(Beside, Beside + FIntPoint(1, 1)));
		const float Top = bLow ? -30.0f : Stream.FRandRange(120.0f, 420.0f);
		constexpr float Long = 1400.0f;
		const FVector Middle = FromTheMiddle(Plan, Beside.X + 0.5, Beside.Y + 0.5) + FVector(0.0, 0.0, Top - Long * 0.5f);
		Put(ECataclysmTownPiece::Arm, Middle, FVector(190.0f, 190.0f, Long), Yaw(Stream.FRandRange(0.0f, 360.0f)));
		for (int32 Eye = 0; Eye < EyesOnAnArm; ++Eye)
		{
			const FVector Off(Stream.FRandRange(-90.0f, 90.0f), Stream.FRandRange(-90.0f, 90.0f),
							  Stream.FRandRange(-Long * 0.5f, Long * 0.5f));
			Put(ECataclysmTownPiece::Eye, Middle + Off, FVector(Stream.FRandRange(18.0f, 40.0f)), FRotator::ZeroRotator);
		}
	}

	// THINGS stand on closed cells only, beside what is there, so nothing drawn on walked ground is higher than a step.
	constexpr int32 Things = 200;
	for (int32 Thing = 0; Thing < Things && !Closed.IsEmpty(); ++Thing)
	{
		const FIntPoint At = Closed[Stream.RandRange(0, Closed.Num() - 1)];
		const FIntPoint Side = Steps[Stream.RandRange(0, 3)];
		const float High = Stream.FRandRange(40.0f, 80.0f);
		const FVector Along(Side.Y, Side.X, 0.0);
		const FVector Where = FromTheMiddle(Plan, At.X + 0.5, At.Y + 0.5) + FVector(Side.X, Side.Y, 0.0) * (Cell * 0.5f - 45.0f)
			+ Along * Stream.FRandRange(-120.0f, 120.0f);
		Put(ECataclysmTownPiece::Thing, Where + FVector(0.0, 0.0, High * 0.5f),
			FVector(Stream.FRandRange(50.0f, 85.0f), Stream.FRandRange(50.0f, 85.0f), High),
			Yaw(Stream.FRandRange(0.0f, 360.0f)));
	}
	constexpr int32 Stones = 1200;
	for (int32 Stone = 0; Stone < Stones; ++Stone)
	{
		const FIntPoint At(Stream.RandRange(0, Plan.Width - 1), Stream.RandRange(0, Plan.Height - 1));
		if (IsDepth(At))
		{
			continue;
		}
		const float Wide = Stream.FRandRange(12.0f, 55.0f);
		Put(ECataclysmTownPiece::Rubble,
			FromTheMiddle(Plan, At.X + Stream.FRandRange(0.1f, 0.9f), At.Y + Stream.FRandRange(0.1f, 0.9f)),
			FVector(Wide, Wide, FMath::Min(Wide, 22.0f)), Yaw(Stream.FRandRange(0.0f, 360.0f)));
	}

	// AND IN THE DEPTH: drifting pieces, and far below them one flat piece for the city.
	constexpr int32 Drifting = 80;
	for (int32 Piece = 0; Piece < Drifting; ++Piece)
	{
		const FIntPoint At(Stream.RandRange(-3, Plan.Width + 2), Stream.RandRange(-3, Plan.Height + 2));
		if (!IsDepth(At))
		{
			continue;
		}
		const float Wide = Stream.FRandRange(80.0f, 320.0f);
		Put(ECataclysmTownPiece::Drift,
			FromTheMiddle(Plan, At.X + 0.5, At.Y + 0.5) - FVector(0.0, 0.0, Stream.FRandRange(300.0f, 1500.0f)),
			FVector(Wide, Wide, Wide * 0.6f), Yaw(Stream.FRandRange(0.0f, 360.0f)));
	}
	constexpr float CityBelowCm = 6000.0f;
	Put(ECataclysmTownPiece::CityBelow, FVector(0.0, 0.0, -CityBelowCm),
		FVector(Plan.Width * Cell * 2.0f, Plan.Height * Cell * 2.0f, 10.0f), FRotator::ZeroRotator);
}
