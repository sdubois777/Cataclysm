// Copyright Stephen Dubois. All Rights Reserved.

#include "Dungeon/CataclysmIslandGround.h"

#include "Dungeon/CataclysmFloorGenerator.h"

namespace CataclysmIslandGround
{
	/** How thick the ground is drawn. */
	constexpr float SlabCm = 40.0f;

	/** Kept free round a thing inside its cells. */
	constexpr float InsetCm = 25.0f;

	/** How far past the grid the lava is drawn: as far as the aiming surface reaches. */
	constexpr float LavaMarginCm = ACataclysmOpenGround::AimSurfaceMarginCm;

	const FIntPoint Steps[4] = {FIntPoint(1, 0), FIntPoint(-1, 0), FIntPoint(0, 1), FIntPoint(0, -1)};

	/** How high a thing is. WHAT IS HIGH STANDS ONLY WHERE NO WALKED GROUND LIES STRAIGHT BEHIND IT: the plan sees to that. */
	float HighOf(ECataclysmIslandCell Kind)
	{
		switch (Kind)
		{
		case ECataclysmIslandCell::Furnace: return 480.0f;
		case ECataclysmIslandCell::Cage: return 270.0f;
		case ECataclysmIslandCell::House: return 300.0f;
		case ECataclysmIslandCell::Crag: return 420.0f;
		case ECataclysmIslandCell::Anvil: return 80.0f;
		case ECataclysmIslandCell::Rubble: return 65.0f;
		default: return ACataclysmOpenGround::LowCm;
		}
	}
}

TConstArrayView<FCataclysmGroundPieceKind> ACataclysmIslandGround::Kinds() const
{
	// THE GREYS SAY WHAT ONE CAN WALK ON: the lava is the darkest, the rim and an iron road are lighter than the ground.
	// NOTHING GLOWS, and nothing on the ground will when it has its look.
	static const FCataclysmGroundPieceKind Pieces[] = {
		{12, 11, false, 0.20f},	 // Ground: 1,452 triangles
		{4, 10, false, 0.30f},	 // Cobble: 1,200
		{3, 3, false, 0.50f},	 // Rim: 108
		{6, 7, false, 0.09f},	 // Shore: 588
		{3, 9, false, 0.26f},	 // RoadStone: 972
		{4, 3, true, 0.42f},	 // Plate: 108
		{2, 3, false, 0.10f},	 // Beam: 108
		{1, 1, false, 0.03f},	 // Lava: 12
		{4, 5, false, 0.06f},	 // Crust: 300
		{1, 30, true, 0.13f},	 // Furnace: 10,800, in three parts
		{2, 4, true, 0.10f},	 // CageBar: 192
		{1, 5, true, 0.12f},	 // CagePlate: 300
		{1, 12, true, 0.08f},	 // Anvil: 1,728
		{3, 5, true, 0.16f},	 // Spike: 300
		{4, 10, true, 0.34f},	 // Wall: 1,200
		{1, 14, true, 0.38f},	 // Well: 2,352
		{1, 12, true, 0.30f},	 // Cart: 1,728
		{4, 14, true, 0.12f},	 // Crag: 2,352
		{4, 8, true, 0.15f},	 // Rubble: 768
		{6, 4, false, 0.15f},	 // Clod: 192
	};
	static_assert(UE_ARRAY_COUNT(Pieces) == static_cast<int32>(ECataclysmIslandPiece::Count),
				  "every kind of piece needs its models");
	return Pieces;
}

FVector ACataclysmIslandGround::Shaped(int32 Kind, int32 Form, const FVector& At) const
{
	const FVector Asked = At * 4.0 + FVector(Form * 17.3 + 0.5, Kind * 9.1 + 0.5, 0.5);
	const double Rough = FMath::PerlinNoise3D(Asked);
	const double Fine = FMath::PerlinNoise3D(Asked * 3.0);
	const double Up = At.Z + 0.5;
	switch (static_cast<ECataclysmIslandPiece>(Kind))
	{
	case ECataclysmIslandPiece::Shore:
		// ITS OPEN SIDE, +Y, IS ROUGH AND LEANS OUT TOWARD THE LAVA; its top is level and its ends meet the next.
		return FVector(At.X, At.Y + (At.Y > 0.0 ? (1.0 - Up) * (0.9 + 0.8 * Rough) + 0.1 * Fine * (1.0 - Up) : 0.0), At.Z);
	case ECataclysmIslandPiece::Crag:
		return FVector(At.X * (1.0 - 0.75 * Up) + 0.12 * Up * Rough, At.Y * (1.0 - 0.75 * Up) + 0.1 * Fine,
					   At.Z * (1.0 + 0.1 * Rough));
	case ECataclysmIslandPiece::Spike:
		return FVector(At.X * (1.0 - 0.9 * Up), At.Y * (1.0 - 0.9 * Up), At.Z);
	case ECataclysmIslandPiece::Well:
	case ECataclysmIslandPiece::Crust:
	{
		// THE SQUARE DRAWN IN TO A CIRCLE, and a crust's rim broken.
		const double Square = FMath::Max(FMath::Abs(At.X), FMath::Abs(At.Y));
		const double Round = FMath::Max(FMath::Sqrt(At.X * At.X + At.Y * At.Y), UE_DOUBLE_SMALL_NUMBER);
		const double In = Square / Round * (static_cast<ECataclysmIslandPiece>(Kind) == ECataclysmIslandPiece::Crust ? 0.85 + 0.6 * Rough : 1.0);
		return FVector(At.X * In, At.Y * In, At.Z);
	}
	case ECataclysmIslandPiece::Furnace:
		return FVector(At.X * (1.0 - 0.25 * Up), At.Y * (1.0 - 0.25 * Up), At.Z) * (1.0 + 0.05 * Fine);
	case ECataclysmIslandPiece::Anvil:
		// NARROW IN THE MIDDLE.
		return FVector(At.X, At.Y * (At.Z < 0.1 && At.Z > -0.4 ? 0.5 : 1.0), At.Z);
	case ECataclysmIslandPiece::Wall:
		// ITS TOP IS BROKEN OFF.
		return FVector(At.X, At.Y, At.Z - Up * 0.55 * FMath::Clamp(0.5 + 1.4 * Rough, 0.0, 1.0));
	case ECataclysmIslandPiece::Rubble:
	case ECataclysmIslandPiece::Clod:
		return At * (0.85 + 0.45 * Rough + 0.15 * Fine) * FVector(1.0, 1.0, 1.0 - 0.1 * Up);
	default:
		return At;
	}
}

TArray<FCataclysmIslandSolid> ACataclysmIslandGround::SolidsOf(const FCataclysmFloorPlan& Plan)
{
	using namespace CataclysmIslandGround;
	TArray<FCataclysmIslandSolid> Found;
	const float Cell = FCataclysmFloorGenerator::CellSizeCm;
	for (const FCataclysmIslandThing& Thing : Plan.Islands.Things)
	{
		FCataclysmIslandSolid Solid;
		Solid.Kind = Thing.Kind;
		Solid.bLow = FCataclysmIslandPlan::IsLow(Thing.Kind) || HidesWalkedGround(Plan, Thing.Cells);
		Solid.Foot = FromTheMiddle(Plan, (Thing.Cells.Min.X + Thing.Cells.Max.X) * 0.5,
								   (Thing.Cells.Min.Y + Thing.Cells.Max.Y) * 0.5);
		Solid.Size = FVector(Thing.Cells.Width() * Cell - 2.0f * InsetCm, Thing.Cells.Height() * Cell - 2.0f * InsetCm,
							 Solid.bLow ? FMath::Min(LowCm, HighOf(Thing.Kind)) : HighOf(Thing.Kind));
		Found.Add(Solid);
	}
	return Found;
}

void ACataclysmIslandGround::Place(const FCataclysmFloorPlan& Plan, FPlaces& Places) const
{
	using namespace CataclysmIslandGround;
	using EPiece = ECataclysmIslandPiece;
	const FCataclysmIslandPlan& Islands = Plan.Islands;
	const float Cell = FCataclysmFloorGenerator::CellSizeCm;
	FRandomStream& Stream = Places.Stream;
	const auto Put = [&Places](EPiece Kind, const FVector& Middle, const FVector& Size, double Turned = 0.0)
	{
		Places.Put(static_cast<int32>(Kind), Middle, Size, FPlaces::Yaw(Turned));
	};
	const auto Up = [](double Cm) { return FVector(0.0, 0.0, Cm); };

	// WHICH ROAD CELLS ARE OF IRON.
	TSet<FIntPoint> Iron;
	for (const FCataclysmIslandRoad& Road : Islands.Roads)
	{
		for (int32 Y = Road.Cells.Min.Y; Road.bIron && Y < Road.Cells.Max.Y; ++Y)
		{
			for (int32 X = Road.Cells.Min.X; X < Road.Cells.Max.X; ++X)
			{
				Iron.Add(FIntPoint(X, Y));
			}
		}
	}
	const auto KindAt = [&Plan, &Islands](const FIntPoint& At)
	{
		const int32 Index = Plan.IndexOf(At);
		return Index == INDEX_NONE ? ECataclysmIslandCell::Lava : Islands.Cells[Index];
	};
	const auto IsIron = [&](const FIntPoint& At) { return KindAt(At) == ECataclysmIslandCell::Road && Iron.Contains(At); };

	// THE GROUND, THE ROADS AND THEIR EDGES.
	TArray<FIntPoint> Rock;
	for (int32 Index = 0; Index < Islands.Cells.Num(); ++Index)
	{
		const FIntPoint Here = Plan.CellAt(Index);
		const ECataclysmIslandCell Kind = Islands.Cells[Index];
		if (Kind == ECataclysmIslandCell::Lava)
		{
			continue;
		}
		const FVector Middle = FromTheMiddle(Plan, Here.X + 0.5, Here.Y + 0.5);
		const bool bIron = IsIron(Here);
		if (bIron)
		{
			// FOUR PLATES WITH GAPS BETWEEN THEM on two beams.
			const float Side = Cell * 0.5f;
			for (int32 Plate = 0; Plate < PlatesOnACell; ++Plate)
			{
				const FVector Off((Plate % 2 ? 0.5 : -0.5) * Side, (Plate / 2 ? 0.5 : -0.5) * Side, -6.0);
				Put(EPiece::Plate, Middle + Off, FVector(Side - 14.0f, Side - 14.0f, 14.0f), Stream.FRandRange(-1.0f, 1.0f));
			}
			for (const double Off : {-120.0, 120.0})
			{
				Put(EPiece::Beam, Middle + FVector(Off, 0.0, -30.0), FVector(26.0f, Cell, 30.0f));
				Put(EPiece::Beam, Middle + FVector(0.0, Off, -31.0), FVector(Cell, 26.0f, 28.0f));
			}
		}
		else
		{
			Put(Kind == ECataclysmIslandCell::Road ? EPiece::RoadStone
					: Kind == ECataclysmIslandCell::Cobble ? EPiece::Cobble
														   : EPiece::Ground,
				Middle + Up(-SlabCm * 0.5), FVector(Cell, Cell, SlabCm));
			if (Kind == ECataclysmIslandCell::Rock)
			{
				Rock.Add(Here);
			}
		}
		for (const FIntPoint& Step : Steps)
		{
			const FVector Out(Step.X, Step.Y, 0.0);
			const double Turned = Out.Rotation().Yaw - 90.0;
			const bool bLavaBeside = KindAt(Here + Step) == ECataclysmIslandCell::Lava;
			if (!bIron && (bLavaBeside || IsIron(Here + Step)))
			{
				constexpr float Thick = 40.0f;
				Put(EPiece::Shore,
					Middle + Out * (Cell * 0.5f - Thick * 0.5f) + Up(-(SlabCm + LavaBelowCm + 20.0) * 0.5),
					FVector(Cell, Thick, LavaBelowCm + 20.0f - SlabCm), Turned);
			}
			if (Plan.IsFloor(Here) && bLavaBeside)
			{
				// THE RIM LIES ON THE GROUND ITSELF, 5 cm high, and ends where the ground does.
				Put(EPiece::Rim, Middle + Out * ((Cell - RimWideCm) * 0.5f) + Up(1.0), FVector(Cell, RimWideCm, 8.0f), Turned);
			}
		}
	}

	// WHAT IS SOLID: a block that stops, and what is drawn of it.
	for (const FCataclysmIslandSolid& Thing : SolidsOf(Plan))
	{
		Places.Stop(Thing);
		const FVector& Foot = Thing.Foot;
		const FVector& Size = Thing.Size;
		const FVector Middle = Foot + Up(Size.Z * 0.5);
		switch (Thing.Kind)
		{
		case ECataclysmIslandCell::Furnace:
			// ITS BODY, its chimney at the back, and the lip of its mouth toward the player, -X.
			Put(EPiece::Furnace, Foot + FVector(40.0, 0.0, Size.Z * 0.33), FVector(Size.X - 80.0, Size.Y, Size.Z * 0.66));
			Put(EPiece::Furnace, Foot + FVector(Size.X * 0.2, 0.0, Size.Z * 0.5), FVector(Size.X * 0.45, Size.Y * 0.35, Size.Z));
			Put(EPiece::Furnace, Foot + FVector(-Size.X * 0.5 + 60.0, 0.0, 45.0), FVector(120.0f, Size.Y * 0.45, 90.0f));
			break;
		case ECataclysmIslandCell::Cage:
		{
			Put(EPiece::CagePlate, Foot + Up(8.0), FVector(Size.X, Size.Y, 16.0f));
			Put(EPiece::CagePlate, Foot + Up(Size.Z - 8.0), FVector(Size.X, Size.Y, 16.0f));
			constexpr int32 AlongEach = 7;
			for (int32 Bar = 0; Bar < AlongEach * 4; ++Bar)
			{
				const double Part = (Bar % AlongEach) / static_cast<double>(AlongEach) - 0.5;
				const int32 Side = Bar / AlongEach;
				const double Sign = Side % 2 ? 1.0 : -1.0;
				const FVector Off = Side < 2 ? FVector(Sign * 0.48, -Sign * Part * 0.96, 0.0) : FVector(Sign * Part * 0.96, Sign * 0.48, 0.0);
				Put(EPiece::CageBar, Middle + FVector(Off.X * Size.X, Off.Y * Size.Y, 0.0), FVector(12.0f, 12.0f, Size.Z - 20.0f));
			}
			break;
		}
		case ECataclysmIslandCell::Anvil:
			Put(EPiece::Anvil, Middle, FVector(110.0f, 200.0f, Size.Z));
			break;
		case ECataclysmIslandCell::Spikes:
		{
			// THEY LEAN TOWARD THE LAND THE PLAYER COMES FROM.
			constexpr int32 Many = 10;
			for (int32 Spike = 0; Spike < Many; ++Spike)
			{
				const double Along = ((Spike + 0.5) / Many - 0.5) * Size.Y;
				Places.Put(static_cast<int32>(EPiece::Spike), Middle + FVector(Stream.FRandRange(-60.0f, 60.0f), Along, -6.0),
						   FVector(34.0f, 34.0f, Size.Z), FRotator(Stream.FRandRange(18.0f, 30.0f), 0.0, 0.0));
			}
			break;
		}
		case ECataclysmIslandCell::House:
		{
			// THREE WALLS: the back one, and two sides whose front ends have fallen.
			constexpr float Thick = 45.0f;
			Put(EPiece::Wall, Middle + FVector(Size.X * 0.5 - Thick * 0.5, 0.0, 0.0), FVector(Size.Y, Thick, Size.Z), 90.0);
			for (const double Side : {-1.0, 1.0})
			{
				Put(EPiece::Wall, Foot + FVector(Size.X * 0.12, Side * (Size.Y * 0.5 - Thick * 0.5), Size.Z * 0.35),
					FVector(Size.X * 0.76, Thick, Size.Z * 0.7));
			}
			Put(EPiece::Rubble, Foot + Up(20.0), FVector(Size.X * 0.6, Size.Y * 0.6, 40.0f), Stream.FRandRange(0.0f, 360.0f));
			break;
		}
		case ECataclysmIslandCell::Well:
			Put(EPiece::Well, Middle, FVector(210.0f, 210.0f, Size.Z));
			break;
		case ECataclysmIslandCell::Cart:
			Put(EPiece::Cart, Middle + Up(10.0), FVector(Size.X * 0.7, Size.Y * 0.7, Size.Z - 25.0), Stream.FRandRange(-12.0f, 12.0f));
			break;
		case ECataclysmIslandCell::Crag:
			Put(EPiece::Crag, Middle, Size, Stream.FRandRange(-8.0f, 8.0f));
			break;
		default:
			Put(EPiece::Rubble, Middle, Size);
			break;
		}
	}

	// CLODS on the ground.
	constexpr int32 Clods = 350;
	for (int32 Clod = 0; Clod < Clods && !Rock.IsEmpty(); ++Clod)
	{
		const FIntPoint At = Rock[Stream.RandRange(0, Rock.Num() - 1)];
		const float Wide = Stream.FRandRange(25.0f, 80.0f);
		Put(EPiece::Clod,
			FromTheMiddle(Plan, At.X + Stream.FRandRange(0.15f, 0.85f), At.Y + Stream.FRandRange(0.15f, 0.85f)),
			FVector(Wide, Wide, FMath::Min(Wide * 0.5f, MostOnWalkedGroundCm)), Stream.FRandRange(0.0f, 360.0f));
	}

	// THE LAVA, ONE PLATE UNDER EVERYTHING, and crusts that lie on it.
	const FVector Whole(Plan.Width * Cell + 2.0f * LavaMarginCm, Plan.Height * Cell + 2.0f * LavaMarginCm, 10.0f);
	Put(EPiece::Lava, Up(-LavaBelowCm - 5.0), Whole);
	constexpr int32 Crusts = 700;
	for (int32 Crust = 0; Crust < Crusts; ++Crust)
	{
		const float Wide = Stream.FRandRange(250.0f, 900.0f);
		Put(EPiece::Crust,
			FVector(Stream.FRandRange(-0.5f, 0.5f) * Whole.X, Stream.FRandRange(-0.5f, 0.5f) * Whole.Y, -LavaBelowCm),
			FVector(Wide, Wide * Stream.FRandRange(0.5f, 1.0f), 16.0f), Stream.FRandRange(0.0f, 360.0f));
	}
}
