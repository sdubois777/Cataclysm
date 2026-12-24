// Copyright Stephen Dubois. All Rights Reserved.

#include "Dungeon/CataclysmFieldGround.h"

#include "Dungeon/CataclysmFloorGenerator.h"

namespace CataclysmFieldGround
{
	/** How high things are, in centimetres, where the camera's view allows it. */
	constexpr float PalisadeHighCm = 300.0f;
	constexpr float TentHighCm = 260.0f;
	constexpr float WeaponHighCm = 180.0f;
	constexpr float BankHighCm = 75.0f;

	constexpr float TentInsetCm = 40.0f;
	constexpr float BankThickCm = 130.0f;
	constexpr float StakesDeepCm = 120.0f;
	constexpr float PalisadeThickCm = 45.0f;

	/** How far below the field the plain lies. */
	constexpr float PlainBelowCm = 3000.0f;

	const FIntPoint Steps[4] = {FIntPoint(1, 0), FIntPoint(-1, 0), FIntPoint(0, 1), FIntPoint(0, -1)};
}

TConstArrayView<FCataclysmGroundPieceKind> ACataclysmFieldGround::Kinds() const
{
	// THE PLAN'S EXPECTATION OF THE FINISHED FIELD: about 55 models, 300,000 to 500,000 triangles in view. THE GREYS SAY
	// WHAT ONE CAN WALK ON: the trench is the darkest, its rim and the boards over it are lighter than the ground.
	static const FCataclysmGroundPieceKind Pieces[] = {
		{12, 11, false, 0.20f},	 // Ground: 1,452 triangles
		{3, 3, false, 0.50f},	 // Rim: 108
		{6, 7, false, 0.09f},	 // TrenchSide: 588
		{4, 4, false, 0.04f},	 // TrenchFloor: 192
		{4, 3, true, 0.42f},	 // Board: 108
		{2, 7, false, 0.30f},	 // Filled: 588
		{4, 10, true, 0.26f},	 // Palisade: 1,200
		{3, 8, true, 0.30f},	 // Stakes: 768
		{3, 10, true, 0.15f},	 // Bank: 1,200
		{3, 36, true, 0.12f},	 // Weapon: 15,552
		{3, 16, true, 0.34f},	 // Tent: 3,072
		{3, 7, true, 0.24f},	 // Basket: 588
		{6, 4, false, 0.15f},	 // Clod: 192
		{1, 20, true, 0.62f},	 // Sword: 4,800, in three parts
		{1, 1, false, 0.03f},	 // Plain: 12
		{2, 8, false, 0.05f},	 // City: 768
	};
	static_assert(UE_ARRAY_COUNT(Pieces) == static_cast<int32>(ECataclysmFieldPiece::Count),
				  "every kind of piece needs its models");
	return Pieces;
}

FVector ACataclysmFieldGround::Shaped(int32 Kind, int32 Form, const FVector& At) const
{
	const FVector Asked = At * 4.0 + FVector(Form * 17.3 + 0.5, Kind * 9.1 + 0.5, 0.5);
	const double Rough = FMath::PerlinNoise3D(Asked);
	const double Fine = FMath::PerlinNoise3D(Asked * 3.0);
	const double Up = At.Z + 0.5;
	switch (static_cast<ECataclysmFieldPiece>(Kind))
	{
	case ECataclysmFieldPiece::TrenchSide:
		// ITS OPEN SIDE, +Y, IS ROUGH; its top is level and its ends meet the next.
		return FVector(At.X, At.Y + (At.Y > 0.0 ? 0.35 * Rough + 0.1 * Fine : 0.0), At.Z);
	case ECataclysmFieldPiece::Bank:
		return FVector(At.X * (1.0 - 0.12 * Up), At.Y * (1.0 - 0.45 * Up) + 0.05 * Rough, At.Z * (1.0 + 0.12 * Rough));
	case ECataclysmFieldPiece::Tent:
		return FVector(At.X, At.Y * (1.0 - 0.8 * Up) + 0.02 * Fine, At.Z);
	case ECataclysmFieldPiece::Basket:
	{
		// THE SQUARE DRAWN IN TO A CIRCLE.
		const double Square = FMath::Max(FMath::Abs(At.X), FMath::Abs(At.Y));
		const double Round = FMath::Max(FMath::Sqrt(At.X * At.X + At.Y * At.Y), UE_DOUBLE_SMALL_NUMBER);
		return FVector(At.X * Square / Round, At.Y * Square / Round, At.Z);
	}
	case ECataclysmFieldPiece::Clod:
		return At * (0.85 + 0.45 * Rough + 0.15 * Fine);
	case ECataclysmFieldPiece::Stakes:
		return FVector(At.X * (1.0 - 0.6 * Up) + 0.05 * Fine, At.Y, At.Z * (1.0 + 0.25 * Rough));
	case ECataclysmFieldPiece::Palisade:
		return FVector(At.X, At.Y + 0.1 * Fine, At.Z + (At.Z > 0.4 ? 0.05 * FMath::Abs(Fine) : 0.0));
	case ECataclysmFieldPiece::Weapon:
		return At * (1.0 + 0.06 * Fine);
	default:
		return At;
	}
}

TArray<FCataclysmFieldSolid> ACataclysmFieldGround::SolidsOf(const FCataclysmFloorPlan& Plan)
{
	using namespace CataclysmFieldGround;
	TArray<FCataclysmFieldSolid> Found;
	const FCataclysmFieldPlan& Field = Plan.Field;
	if (Field.Cells.Num() != Plan.Cells.Num())
	{
		return Found;
	}
	const float Cell = FCataclysmFloorGenerator::CellSizeCm;
	const auto MiddleOf = [&Plan](const FIntRect& Cells)
	{
		return FromTheMiddle(Plan, (Cells.Min.X + Cells.Max.X) * 0.5, (Cells.Min.Y + Cells.Max.Y) * 0.5);
	};

	for (const FIntRect& Pit : Field.Pits)
	{
		FCataclysmFieldSolid Bank;
		Bank.Kind = ECataclysmFieldCell::Pit;
		Bank.bLow = HidesWalkedGround(Plan, Pit);
		Bank.Foot = MiddleOf(Pit);
		Bank.Size = FVector(Pit.Width() * Cell, Pit.Height() * Cell, BankHighCm);
		Found.Add(Bank);
		// ITS WEAPON POINTS AT THE CITY, along +X.
		FCataclysmFieldSolid Weapon = Bank;
		Weapon.bWeapon = true;
		Weapon.Size = FVector(560.0f, 230.0f, Bank.bLow ? LowCm : WeaponHighCm);
		Found.Add(Weapon);
	}
	for (const FIntRect& Tent : Field.Tents)
	{
		FCataclysmFieldSolid Solid;
		Solid.Kind = ECataclysmFieldCell::Tent;
		Solid.bLow = HidesWalkedGround(Plan, Tent);
		Solid.Foot = MiddleOf(Tent);
		Solid.Size = FVector(Tent.Width() * Cell - 2.0f * TentInsetCm, Tent.Height() * Cell - 2.0f * TentInsetCm,
							 Solid.bLow ? LowCm : TentHighCm);
		Found.Add(Solid);
	}
	for (int32 Index = 0; Index < Field.Cells.Num(); ++Index)
	{
		const ECataclysmFieldCell Kind = Field.Cells[Index];
		if (Kind != ECataclysmFieldCell::Stakes && Kind != ECataclysmFieldCell::Palisade)
		{
			continue;
		}
		const FIntPoint Here = Plan.CellAt(Index);
		const FIntRect One(Here, Here + FIntPoint(1, 1));
		FCataclysmFieldSolid Solid;
		Solid.Kind = Kind;
		Solid.bLow = HidesWalkedGround(Plan, One);
		Solid.Foot = MiddleOf(One);
		Solid.Size = Kind == ECataclysmFieldCell::Stakes
			? FVector(StakesDeepCm, Cell, LowCm)
			: FVector(Cell, Cell, Solid.bLow ? LowCm : PalisadeHighCm);
		Found.Add(Solid);
	}
	return Found;
}

void ACataclysmFieldGround::Place(const FCataclysmFloorPlan& Plan, FPlaces& Places) const
{
	using namespace CataclysmFieldGround;
	const FCataclysmFieldPlan& Field = Plan.Field;
	const float Cell = FCataclysmFloorGenerator::CellSizeCm;
	FRandomStream& Stream = Places.Stream;
	const auto Put = [&Places](ECataclysmFieldPiece Kind, const FVector& Middle, const FVector& Size, double Turned = 0.0)
	{
		Places.Put(static_cast<int32>(Kind), Middle, Size, FPlaces::Yaw(Turned));
	};
	const auto KindAt = [&Plan, &Field](const FIntPoint& At)
	{
		const int32 Index = Plan.IndexOf(At);
		return Index == INDEX_NONE ? ECataclysmFieldCell::Plain : Field.Cells[Index];
	};
	const auto Down = [](double Cm) { return FVector(0.0, 0.0, -Cm); };

	// THE GROUND, THE TRENCHES AND WHAT LIES OVER THEM.
	TArray<FIntPoint> Closed;
	TArray<FIntPoint> Solid;
	for (int32 Index = 0; Index < Field.Cells.Num(); ++Index)
	{
		const FIntPoint Here = Plan.CellAt(Index);
		const ECataclysmFieldCell Kind = Field.Cells[Index];
		if (Kind == ECataclysmFieldCell::Plain)
		{
			continue;
		}
		const FVector Middle = FromTheMiddle(Plan, Here.X + 0.5, Here.Y + 0.5);
		const bool bHollow = Kind == ECataclysmFieldCell::Trench || Kind == ECataclysmFieldCell::Boards;
		if (bHollow)
		{
			Put(ECataclysmFieldPiece::TrenchFloor, Middle + Down(TrenchDeepCm + 10.0), FVector(Cell, Cell, 20.0f));
		}
		else
		{
			constexpr float Slab = 40.0f;
			Put(Kind == ECataclysmFieldCell::Filled ? ECataclysmFieldPiece::Filled : ECataclysmFieldPiece::Ground,
				Middle + Down(Slab * 0.5f), FVector(Cell, Cell, Slab));
			Solid.Add(Here);
			if (Kind == ECataclysmFieldCell::Palisade || Kind == ECataclysmFieldCell::Tent)
			{
				Closed.Add(Here);
			}
		}
		if (Kind == ECataclysmFieldCell::Boards)
		{
			// EIGHT BOARDS WITH GAPS BETWEEN THEM, across the way.
			constexpr int32 Boards = 8;
			for (int32 Board = 0; Board < Boards; ++Board)
			{
				const float Off = (Board + 0.5f) / Boards * Cell - Cell * 0.5f;
				Put(ECataclysmFieldPiece::Board, Middle + FVector(Off, Stream.FRandRange(-12.0f, 12.0f), -3.0),
					FVector(Cell / Boards - 6.0f, Cell - 26.0f, 12.0f), Stream.FRandRange(-1.5f, 1.5f));
			}
		}
		for (const FIntPoint& Step : Steps)
		{
			const FVector Out(Step.X, Step.Y, 0.0);
			const double Turned = Out.Rotation().Yaw - 90.0;
			const ECataclysmFieldCell Beside = KindAt(Here + Step);
			if (!bHollow && (Beside == ECataclysmFieldCell::Trench || Beside == ECataclysmFieldCell::Boards))
			{
				// THE EARTH'S SIDE, whose rough face looks into the trench. Its bumps stand out by some centimetres past the ground's edge.
				constexpr float Thick = 40.0f;
				Put(ECataclysmFieldPiece::TrenchSide,
					Middle + Out * (Cell * 0.5f - Thick * 0.5f) + Down(40.0 + (TrenchDeepCm - 40.0f) * 0.5f),
					FVector(Cell, Thick, TrenchDeepCm - 40.0f), Turned);
			}
			if (Plan.IsFloor(Here) && FCataclysmFieldPlan::IsDrop(Beside))
			{
				// THE RIM LIES ON THE GROUND ITSELF, 5 cm high, and ends where the ground does.
				Put(ECataclysmFieldPiece::Rim, Middle + Out * ((Cell - RimWideCm) * 0.5f) + FVector(0.0, 0.0, 1.0),
					FVector(Cell, RimWideCm, 8.0f), Turned);
			}
		}
	}

	// WHAT IS SOLID: a block that stops, and what is drawn of it.
	for (const FCataclysmFieldSolid& Thing : SolidsOf(Plan))
	{
		Places.Stop(Thing);
		const FVector Middle = Thing.Foot + FVector(0.0, 0.0, Thing.Size.Z * 0.5);
		switch (Thing.Kind)
		{
		case ECataclysmFieldCell::Stakes:
			Put(ECataclysmFieldPiece::Stakes, Middle, Thing.Size);
			break;
		case ECataclysmFieldCell::Tent:
			Put(ECataclysmFieldPiece::Tent, Middle, Thing.Size);
			break;
		case ECataclysmFieldCell::Pit:
			if (!Thing.bWeapon)
			{
				// THE BANK ROUND THE PIT, open to the back, where the crew goes in: two sides, and baskets before the gun.
				const FVector Half = Thing.Size * 0.5;
				for (const double Side : {-1.0, 1.0})
				{
					Put(ECataclysmFieldPiece::Bank, Middle + FVector(0.0, Side * (Half.Y - BankThickCm * 0.5), 0.0),
						FVector(Thing.Size.X, BankThickCm, Thing.Size.Z));
				}
				constexpr int32 Baskets = 9;
				for (int32 Basket = 0; Basket < Baskets; ++Basket)
				{
					const double Along = (Basket + 0.5) / Baskets * (Thing.Size.Y - 2.0 * BankThickCm)
						- (Half.Y - BankThickCm);
					Put(ECataclysmFieldPiece::Basket,
						Thing.Foot + FVector(Half.X - 60.0 + Stream.FRandRange(-8.0f, 8.0f), Along, 40.0),
						FVector(92.0f, 92.0f, 80.0f), Stream.FRandRange(0.0f, 360.0f));
				}
			}
			else
			{
				Put(ECataclysmFieldPiece::Weapon, Middle, Thing.Size);
			}
			break;
		default:
		{
			// THE PALISADE STANDS AT THE SIDE THE FIELD IS ON, which a corner of the ring has none of.
			const FIntPoint Here(FMath::FloorToInt32(Thing.Foot.X / Cell + Plan.Width * 0.5),
								 FMath::FloorToInt32(Thing.Foot.Y / Cell + Plan.Height * 0.5));
			for (const FIntPoint& Step : Steps)
			{
				const ECataclysmFieldCell Beside = KindAt(Here + Step);
				if (Beside != ECataclysmFieldCell::Palisade && Beside != ECataclysmFieldCell::Plain)
				{
					const FVector Out(Step.X, Step.Y, 0.0);
					Put(ECataclysmFieldPiece::Palisade, Middle + Out * (Cell * 0.5f - PalisadeThickCm * 0.5f),
						FVector(Cell, PalisadeThickCm, Thing.Size.Z), Out.Rotation().Yaw - 90.0);
				}
			}
			break;
		}
		}
	}

	// THE GREAT SWORD, FLAT IN THE MUD over its filled way and along it: its blade, its guard and its grip. NOT HIGHER THAN
	// A STEP, so one walks over it; the city is at its point.
	if (Field.HasSword())
	{
		const FVector Middle = FromTheMiddle(Plan, (Field.Sword.Min.X + Field.Sword.Max.X) * 0.5,
											 (Field.Sword.Min.Y + Field.Sword.Max.Y) * 0.5);
		Put(ECataclysmFieldPiece::Sword, Middle + FVector(220.0, 0.0, 1.0), FVector(1500.0f, 190.0f, 14.0f));
		Put(ECataclysmFieldPiece::Sword, Middle + FVector(-560.0, 0.0, 2.0), FVector(60.0f, 520.0f, 18.0f));
		Put(ECataclysmFieldPiece::Sword, Middle + FVector(-760.0, 0.0, 1.0), FVector(340.0f, 60.0f, 14.0f));
	}

	// BASKETS on closed cells only, against the palisade and round the tents.
	constexpr int32 MoreBaskets = 90;
	for (int32 Basket = 0; Basket < MoreBaskets && !Closed.IsEmpty(); ++Basket)
	{
		const FIntPoint At = Closed[Stream.RandRange(0, Closed.Num() - 1)];
		const float High = Stream.FRandRange(60.0f, 80.0f);
		Put(ECataclysmFieldPiece::Basket,
			FromTheMiddle(Plan, At.X + Stream.FRandRange(0.2f, 0.8f), At.Y + Stream.FRandRange(0.2f, 0.8f))
				+ FVector(0.0, 0.0, High * 0.5f),
			FVector(90.0f, 90.0f, High), Stream.FRandRange(0.0f, 360.0f));
	}

	// HEAPS OF CLODS everywhere there is ground.
	constexpr int32 Clods = 400;
	for (int32 Clod = 0; Clod < Clods && !Solid.IsEmpty(); ++Clod)
	{
		const FIntPoint At = Solid[Stream.RandRange(0, Solid.Num() - 1)];
		const float Wide = Stream.FRandRange(25.0f, 80.0f);
		Put(ECataclysmFieldPiece::Clod,
			FromTheMiddle(Plan, At.X + Stream.FRandRange(0.15f, 0.85f), At.Y + Stream.FRandRange(0.15f, 0.85f)),
			FVector(Wide, Wide, FMath::Min(Wide * 0.5f, MostOnWalkedGroundCm)), Stream.FRandRange(0.0f, 360.0f));
	}

	// AND FAR BELOW THE BROW: the plain, and the city on it, past the field's far end.
	const FVector FarEnd = FromTheMiddle(Plan, Plan.Width, Plan.Height * 0.5);
	Put(ECataclysmFieldPiece::Plain, Down(PlainBelowCm), FVector(Plan.Width * Cell * 3.0f, Plan.Height * Cell * 4.0f, 10.0f));
	constexpr int32 Houses = 60;
	for (int32 House = 0; House < Houses; ++House)
	{
		const float High = Stream.FRandRange(600.0f, 1800.0f);
		const float Wide = Stream.FRandRange(700.0f, 1600.0f);
		Put(ECataclysmFieldPiece::City,
			FarEnd + FVector(Stream.FRandRange(2500.0f, 9000.0f), Stream.FRandRange(-9000.0f, 9000.0f), 0.0)
				+ Down(PlainBelowCm - High * 0.5f),
			FVector(Wide, Wide, High), Stream.FRandRange(0.0f, 90.0f));
	}
}
