// Copyright Stephen Dubois. All Rights Reserved.

#include "Dungeon/CataclysmTownSown.h"

#include "Async/ParallelFor.h"
#include "Dungeon/CataclysmGroundShape.h"
#include "Dungeon/CataclysmTownGround.h"
#include "Dungeon/CataclysmTownSoil.h"

namespace CataclysmTownSown
{
	using namespace CataclysmGroundShape;

	/** How large the picture of stone lies on a shape, in centimetres. */
	constexpr float SownPictureCm = 110.0f;

	/** One chance from a place and a number: the same on every thread. */
	float Chance(int32 X, int32 Y, int32 What)
	{
		uint32 H = static_cast<uint32>(X) * 374761393u + static_cast<uint32>(Y) * 668265263u + static_cast<uint32>(What) * 2246822519u;
		H = (H ^ (H >> 13)) * 1274126177u;
		H = (H ^ (H >> 15)) * 2654435761u;
		return static_cast<float>((H ^ (H >> 16)) & 0xFFFFFFu) / 16777216.0f;
	}

	/** Slow clouds of chance, about -1 to 1. */
	float Clouds(const FVector2f& At, float Size)
	{
		return 0.5f * (FMath::Sin(At.X / Size * 2.1f + 1.7f * FMath::Sin(At.Y / Size * 1.3f)) + FMath::Sin(At.Y / Size * 1.9f + 1.5f * FMath::Sin(At.X / Size * 1.1f + 2.0f)));
	}

	/** A sheet of dust, its middle at its place. */
	void Sheet(FMeshDescription& Into)
	{
		FShape Made(Into);
		FVertexInstanceID In[4];
		for (int32 K = 0; K < 4; ++K)
		{
			const FVector2f At(K % 2 ? 1.0f : 0.0f, K / 2 ? 1.0f : 0.0f);
			In[K] = Made.Corner(Made.Point(FVector3f(At.X - 0.5f, At.Y - 0.5f, 0.0f) * 100.0f), FVector3f(0, 0, 1), FVector3f(1, 0, 0), At);
		}
		Made.Triangle(In[0], In[2], In[1]);
		Made.Triangle(In[1], In[2], In[3]);
	}
}

int32 FCataclysmTownSown::FormsOf(ECataclysmTownSown Kind)
{
	return Kind == ECataclysmTownSown::Dust ? 1 : Kind == ECataclysmTownSown::Slate || Kind == ECataclysmTownSown::Loose ? 4 : 6;
}

void FCataclysmTownSown::Shape(ECataclysmTownSown Kind, int32 Form, FMeshDescription& Into)
{
	using namespace CataclysmTownSown;
	switch (Kind)
	{
	case ECataclysmTownSown::Tuft:
		Grass(Into, Form);
		break;
	case ECataclysmTownSown::Stone:
		Stone(Into, Form, FVector3f(10.0f, 7.5f, 5.5f), 7, 0.70f, 1, SownPictureCm);
		break;
	case ECataclysmTownSown::Loose:
		Stone(Into, Form + 20, FVector3f(13.0f, 9.0f, 6.0f), 5, 0.88f, 2, SownPictureCm);
		break;
	case ECataclysmTownSown::Slate:
		Stone(Into, Form + 40, FVector3f(17.0f, 12.0f, 1.0f), 4, 0.72f, 2, SownPictureCm);
		break;
	case ECataclysmTownSown::Clod:
		Stone(Into, Form + 60, FVector3f(50.0f, 40.0f, 30.0f), 14, 0.66f, 2, SownPictureCm);
		break;
	case ECataclysmTownSown::Drifting:
		Stone(Into, Form + 80, FVector3f(10.5f, 7.0f, 5.5f), 6, 0.62f, 2, SownPictureCm);
		break;
	default:
		Sheet(Into);
		break;
	}
}

int32 FCataclysmTownSown::CountOf(ECataclysmTownSown Kind) const
{
	int32 Sum = 0;
	for (const TArray<FTransform>& Form : Places[static_cast<int32>(Kind)])
	{
		Sum += Form.Num();
	}
	return Sum;
}

FCataclysmTownSown FCataclysmTownSown::Of(const FCataclysmTownLayout& Layout, const FCataclysmTownSoil& Soil, const TArray<FCataclysmTownSolid>& Solids, const FVector& SolidsFrom)
{
	using namespace CataclysmTownSown;
	FCataclysmTownSown Made;
	for (int32 Kind = 0; Kind < Kinds; ++Kind)
	{
		Made.Places[Kind].SetNum(FormsOf(static_cast<ECataclysmTownSown>(Kind)));
	}
	const int32 Wide = Soil.PointsWide(), Deep = Soil.PointsDeep();
	constexpr float Step = FCataclysmTownSoil::StepCm;
	const auto CellAt = [&Layout](const FVector2f& At)
	{
		const int32 X = FMath::FloorToInt32(At.X / FCataclysmTownSoil::CellCm), Y = FMath::FloorToInt32(At.Y / FCataclysmTownSoil::CellCm);
		return X >= 0 && Y >= 0 && X < Layout.Wide && Y < Layout.Deep ? Layout.Cells[X + Y * Layout.Wide] : static_cast<uint8>(FCataclysmTownLayout::Depth);
	};
	// EACH ROW OF POINTS FOR ITSELF on several threads, and the rows put together in their order.
	struct FOne
	{
		ECataclysmTownSown Kind;
		int32 Form;
		FTransform Place;
	};
	// WEEDS GROW IN RUINS AND BETWEEN LOW WALLS too, and under no roof.
	constexpr double UnderARoofCm = 543.0;
	TArray<bool> Roofed;
	Roofed.Init(false, Layout.Wide * Layout.Deep);
	for (const FCataclysmTownSolid& House : Solids)
	{
		if (House.Kind != ECataclysmTownCell::Fountain && (House.Kind != ECataclysmTownCell::House || House.Size.Z < UnderARoofCm))
		{
			continue;
		}
		const FVector Foot = House.Foot - SolidsFrom;
		for (int32 Index = 0; Index < Roofed.Num(); ++Index)
		{
			const FVector In = FRotator(0.0, -House.YawDegrees, 0.0).RotateVector(FVector((Index % Layout.Wide + 0.5) * FCataclysmTownSoil::CellCm, (Index / Layout.Wide + 0.5) * FCataclysmTownSoil::CellCm, 0.0) - Foot);
			Roofed[Index] |= FMath::Abs(In.X) < 0.5 * House.Size.X && FMath::Abs(In.Y) < 0.5 * House.Size.Y;
		}
	}
	const auto IsRoofed = [&](const FVector2f& At)
	{
		const int32 X = FMath::FloorToInt32(At.X / FCataclysmTownSoil::CellCm), Y = FMath::FloorToInt32(At.Y / FCataclysmTownSoil::CellCm);
		return X >= 0 && Y >= 0 && X < Layout.Wide && Y < Layout.Deep && Roofed[X + Y * Layout.Wide];
	};
	TArray<TArray<FOne>> Rows;
	Rows.SetNum(Deep);
	ParallelFor(Deep, [&](int32 Y)
	{
		if (Y < 1 || Y + 1 >= Deep)
		{
			return;
		}
		TArray<FOne>& Row = Rows[Y];
		const auto Put = [&Row](ECataclysmTownSown Kind, float Form, const FVector3f& At, const FRotator& Turn, const FVector3f& Size)
		{
			Row.Add({Kind, FMath::Min(FormsOf(Kind) - 1, FMath::FloorToInt32(Form * FormsOf(Kind))), FTransform(Turn, FVector(At), FVector(Size))});
		};
		for (int32 X = 1; X + 1 < Wide; ++X)
		{
			const int32 Index = Soil.IndexOf(X, Y);
			const float Line = Soil.Line[Index];
			const auto Luck = [&](int32 What) { return Chance(X, Y, What + 1000 * (Soil.Seed & 0xFFFF)); };
			const FVector2f At = Soil.PlaceOf(X, Y) + FVector2f(Luck(1) - 0.5f, Luck(2) - 0.5f) * Step;
			const float Turn = 360.0f * Luck(3);
			const bool bPlate = Soil.Whose[Index] != 0 && Soil.Laid[Soil.Whose[Index] - 1].bAdrift;
			if (Line > 0.0f)
			{
				const float Gone = Soil.Gone[Index], Worn = Soil.Worn[Index];
				const float Bare = FMath::Clamp((Gone - 0.35f) / 0.35f, 0.0f, 1.0f), Dirty = FMath::Clamp(-Worn * 1.25f, 0.0f, 1.0f), Edge = FMath::Clamp(1.0f - FMath::Abs(Line - 45.0f) / 60.0f, 0.0f, 1.0f);
				const float Heap = FMath::Clamp(0.5f + 0.9f * Clouds(At, 150.0f) + 0.4f * Clouds(At, 47.0f), 0.0f, 1.0f);
				const bool bFree = bPlate || !IsRoofed(At);
				// THINNER BETWEEN WALLS AND IN RUINS, and nothing green in what the Void's growth has drained.
				const float Green = Worn < -1.02f ? 0.0f : bPlate || CellAt(At) == FCataclysmTownLayout::Open ? 1.0f : 0.45f;
				// A POINT IS A SIXTH OF A METRE: one in 36 is one for a square metre.
				if (bFree && Line > 14.0f && Luck(4) < 0.26f * Green * Heap * FMath::Clamp(0.75f * Bare + 0.55f * Dirty + 0.75f * Edge - 0.15f - 0.5f * FMath::Max(Worn, 0.0f), 0.0f, 1.0f))
				{
					// LOWER WHERE THE GROUND FALLS AWAY under it, as on the tilted slabs in the depth: its height counts from the lowest ground it hangs over.
					const auto HeightBeside = [&](int32 AsideX, int32 AsideY) { return Soil.Height[Soil.IndexOf(FMath::Clamp(X + AsideX, 0, Wide - 1), FMath::Clamp(Y + AsideY, 0, Deep - 1))]; };
					const float Fall = Soil.Height[Index] - FMath::Min(FMath::Min3(HeightBeside(-2, -2), HeightBeside(2, -2), HeightBeside(-2, 2)), HeightBeside(2, 2));
					const float Size = FMath::Min(0.70f + 0.40f * Luck(5), FMath::Max(0.45f, (HighestCm - 1.0f - FMath::Max(Fall, 0.0f)) / HighestTuftCm)), Broad = Size * (1.05f + 0.45f * Luck(17));
					Put(ECataclysmTownSown::Tuft, Luck(6), FVector3f(At, Soil.Height[Index] - 0.5f), FRotator(0.0, Turn, 0.0), FVector3f(Broad, Broad, Size));
				}
				if (bFree && Line > 6.0f && Luck(7) < 0.006f + 0.085f * Heap * FMath::Clamp(0.5f * Bare + 0.25f * Dirty + 0.9f * Edge, 0.0f, 1.0f))
				{
					const float Size = 0.22f + 0.75f * FMath::Square(Luck(8));
					Put(ECataclysmTownSown::Stone, Luck(9), FVector3f(At, Soil.Height[Index] + 2.0f * Size), FRotator(24.0 * Luck(10) - 12.0, Turn, 24.0 * Luck(11) - 12.0), FVector3f(Size));
				}
				if (bFree && Line > 15.0f && Luck(12) < 0.002f + 0.030f * FMath::Clamp(0.45f * Bare * Heap + 1.1f * Edge * Heap, 0.0f, 1.0f))
				{
					const float Size = 0.75f + 0.35f * Luck(13);
					Put(ECataclysmTownSown::Loose, Luck(14), FVector3f(At, Soil.Height[Index] + 2.5f), FRotator(44.0 * Luck(15) - 22.0, Turn, 44.0 * Luck(16) - 22.0), FVector3f(Size));
				}
			}
			// THE TORN SIDE: where the line runs between this point and one beside it.
			const float ToRight = Soil.Line[Index + 1], ToUp = Soil.Line[Index + Wide];
			if (!bPlate && ((Line > 0.0f) != (ToRight > 0.0f) || (Line > 0.0f) != (ToUp > 0.0f)))
			{
				const FVector2f Way = FVector2f(Soil.Line[Index - 1] - ToRight, Soil.Line[Index - Wide] - ToUp).GetSafeNormal();
				const float Crack = Soil.Crack[Index], Top = FMath::Min3(Soil.Height[Index], Soil.Height[Index + 1], Soil.Height[Index + Wide]);
				for (int32 Shelf = 0; Shelf < 3 && Crack > 60.0f; ++Shelf)
				{
					const int32 What = 30 + 20 * Shelf;
					const float Often[] = {0.20f, 0.15f, 0.10f};
					if (Luck(What) >= Often[Shelf])
					{
						continue;
					}
					// NO SHELF REACHES FARTHER THAN THE GROUND ITSELF MAY: it would look like ground to stand on.
					const float Flat = Shelf == 0 ? 1.34f : Shelf == 1 ? 1.16f : 1.0f, Room = FCataclysmTownSoil::MostPastCm + 15.0f - Soil.Past[Index];
					const float Size = FMath::Min((0.34f + 0.55f * Luck(What + 1)) * (1.0f + 0.35f * Shelf), (Room + 20.0f) / (73.0f * Flat)), Down = (Shelf == 0 ? 12.0f : Shelf == 1 ? 46.0f : 105.0f) + (18.0f + 30.0f * Shelf) * Luck(What + 2);
					// THE UPPER ONES ARE SHELVES OF EARTH, broad and flat, the lower ones lumps. So much of each stands out as it is large, and its highest point
					// stays under the ground beside it.
					const float Out = FMath::Min(Size * (22.0f * Luck(What + 3) - 8.0f) - 10.0f * Shelf, Room - 73.0f * Flat * Size);
					const FVector2f Hangs = At + Way * Out;
					Put(ECataclysmTownSown::Clod, Luck(What + 4), FVector3f(Hangs, FMath::Min(Top - Down, Top - 4.0f - 36.0f * Size)), FRotator((30.0 * Luck(What + 5) - 15.0) / Flat, 360.0 * Luck(What + 6), (30.0 * Luck(What + 7) - 15.0) / Flat),
						FVector3f(Size * Flat * (0.9f + 0.4f * Luck(What + 8)), Size * Flat, Size * (0.65f + 0.4f * Luck(What + 9)) / FMath::Square(Flat)));
				}
			}
			// WHAT HANGS OVER THE DEPTH, most of it near the ground and small.
			const float Past = Soil.Past[Index];
			if (Line <= 0.0f && !bPlate && Past > 60.0f)
			{
				// MOST PLACES HOLD NOTHING, however near they lie: those are not looked at any farther.
				const bool bMay = Luck(90) < 0.046f * 1.65f;
				float Far = Past;
				if (bMay && Past >= FCataclysmTownSoil::CellCm - 1.0f)
				{
					// FARTHER THAN THE FIELD KNOWS: counted in cells.
					int32 Cells = 5;
					for (int32 Off = 0; Off < 81; ++Off)
					{
						const int32 OffX = Off % 9 - 4, OffY = Off / 9 - 4;
						Cells = CellAt(At + FVector2f(OffX, OffY) * FCataclysmTownSoil::CellCm) != FCataclysmTownLayout::Depth ? FMath::Min(Cells, FMath::Max(FMath::Abs(OffX), FMath::Abs(OffY))) : Cells;
					}
					Far = FMath::Max(FCataclysmTownSoil::CellCm, Cells * FCataclysmTownSoil::CellCm);
				}
				if (bMay && Far < 1900.0f && Luck(90) < 0.046f * FMath::Exp(-Far / 620.0f) * (0.35f + 1.3f * FMath::Clamp(0.5f + 0.8f * Clouds(At, 260.0f), 0.0f, 1.0f)))
				{
					const float Small = Luck(91), Size = 0.24f + 1.05f * Small * Small + 1.55f * FMath::Pow(Small, 24.0f), Round = 14.0f * Size;
					const float Least = Round + 1.5f * DriftCm + DriftsPastCm;
					if (Past > Least && Line < -Round)
					{
						const float Down = Round + DriftCm - DriftsToCm + 330.0f * FMath::Square(Luck(92));
						Put(ECataclysmTownSown::Drifting, Luck(93), FVector3f(At, -Down), FRotator(360.0 * Luck(94), Turn, 360.0 * Luck(95)), FVector3f(Size));
					}
				}
				if (Past > 90.0f && Past < 260.0f && Luck(96) < 0.0030f)
				{
					const float Size = 4.5f + 4.0f * Luck(97);
					Put(ECataclysmTownSown::Dust, 0.0f, FVector3f(At, -34.0f - 70.0f * Luck(98)), FRotator(0.0, Turn, 0.0), FVector3f(Size, Size * 0.62f, 1.0f));
				}
			}
		}
	});
	for (const TArray<FOne>& Row : Rows)
	{
		for (const FOne& One : Row)
		{
			Made.Places[static_cast<int32>(One.Kind)][One.Form].Add(One.Place);
		}
	}
	// SLATES LIE BELOW THE EAVES, in heaps along two or three sides of each house that has any, and a few farther out.
	FRandomStream Luck(Soil.Seed + 4177);
	const auto HeightAt = [&](const FVector2f& At, float& Line)
	{
		const FVector2f In = (At - Soil.PlaceOf(0, 0)) / Step;
		const int32 Index = Soil.IndexOf(FMath::Clamp(FMath::RoundToInt32(In.X), 0, Wide - 1), FMath::Clamp(FMath::RoundToInt32(In.Y), 0, Deep - 1));
		Line = Soil.Line[Index];
		return Soil.Height[Index];
	};
	for (const FCataclysmTownSolid& House : Solids)
	{
		if (House.Kind != ECataclysmTownCell::House)
		{
			continue;
		}
		const FVector Foot = House.Foot - SolidsFrom;
		for (int32 Side = 0; Side < 4; ++Side)
		{
			if (Luck.FRand() < 0.35f)
			{
				continue;
			}
			const FVector2f Way(Side == 0 ? 1.0f : Side == 1 ? -1.0f : 0.0f, Side == 2 ? 1.0f : Side == 3 ? -1.0f : 0.0f), Along(-Way.Y, Way.X);
			const float HalfOut = 0.5f * (Side < 2 ? House.Size.X : House.Size.Y), HalfLong = 0.5f * (Side < 2 ? House.Size.Y : House.Size.X);
			const float Heap = HalfLong * 1.6f * (Luck.FRand() - 0.5f), Spread = 60.0f + 110.0f * Luck.FRand();
			const int32 Many = 10 + FMath::FloorToInt32(18.0f * Luck.FRand());
			for (int32 Slate = 0; Slate < Many; ++Slate)
			{
				const float Off = Luck.FRand() + Luck.FRand() - 1.0f, Out = Luck.FRand() * Luck.FRand();
				const FVector2f In = Way * (HalfOut + 12.0f + 125.0f * Out) + Along * (Heap + Spread * Off);
				const FVector Turned = FRotator(0.0, House.YawDegrees, 0.0).RotateVector(FVector(In.X, In.Y, 0.0));
				const FVector2f At(Foot.X + Turned.X, Foot.Y + Turned.Y);
				float Line = 0.0f;
				const float Height = HeightAt(At, Line), Turn = 360.0f * Luck.FRand(), Size = 0.72f + 0.45f * Luck.FRand(), Lean = 16.0f * Luck.FRand() * (1.0f - Out), Lean2 = 24.0f * Luck.FRand() - 12.0f;
				const int32 Form = Luck.RandHelper(FormsOf(ECataclysmTownSown::Slate));
				if (Line < 20.0f)
				{
					continue;
				}
				Made.Places[static_cast<int32>(ECataclysmTownSown::Slate)][Form].Add(FTransform(FRotator(Lean, Turn, Lean2 * (1.0f - Out)), FVector(At.X, At.Y, Height + 1.0f + 5.0f * (1.0f - Out) * (Slate % 3) * 0.5f), FVector(Size)));
			}
		}
	}
	return Made;
}
