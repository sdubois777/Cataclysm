// Copyright Stephen Dubois. All Rights Reserved.

#include "Dungeon/CataclysmIslandTerrain.h"

#include "Async/ParallelFor.h"
#include "Dungeon/CataclysmFloorGenerator.h"
#include "Dungeon/CataclysmFloorPlan.h"
#include "Dungeon/CataclysmOpenGround.h"
#include "Engine/Texture2D.h"
#include "StaticMeshAttributes.h"

namespace CataclysmIslandTerrain
{
	constexpr float StepM = FCataclysmIslandTerrain::StepCm / 100.0f;
	constexpr int32 PerCell = 400 / FCataclysmIslandTerrain::StepCm;
	constexpr int32 Margin = FCataclysmIslandTerrain::MarginCm / FCataclysmIslandTerrain::StepCm;

	/** Farther off the land is drawn in squares of so many steps. */
	constexpr int32 Block = 4;

	float Soft(float From, float To, float X)
	{
		const float T = FMath::Clamp((X - From) / (To - From), 0.0f, 1.0f);
		return T * T * (3.0f - 2.0f * T);
	}

	/** A field of hills and dips of about `Size` metres, about -1 to 1, another one for each number. */
	float Waves(const FVector2D& AtM, double Size, int32 Number)
	{
		return 1.4f * FMath::PerlinNoise2D(AtM / Size + FVector2D((Number * 37) % 251 + 0.37, (Number * 91) % 241 + 0.61));
	}
	float Broken(const FVector2D& AtM, double Size, int32 Number)
	{
		return (Waves(AtM, Size, Number) + 0.5f * Waves(AtM, Size / 2.1, Number + 1) + 0.25f * Waves(AtM, Size / 4.3, Number + 2)) / 1.2f;
	}

	struct FGrid
	{
		int32 Wide;
		int32 Deep;

		/** Metres from each place to the nearest one that is asked for: along the rows, then by the lowest curve across them. */
		TArray<float> Far(TFunctionRef<bool(int32)> Wanted) const
		{
			constexpr float None = 1.0e8f;
			TArray<float> Rows, Found;
			Rows.SetNumUninitialized(Wide * Deep);
			Found.SetNumUninitialized(Wide * Deep);
			ParallelFor(Deep, [&](int32 Y)
			{
				float Since = 1.0e4f;
				for (int32 X = 0; X < Wide; ++X)
				{
					Since = Wanted(Y * Wide + X) ? 0.0f : Since + 1.0f;
					Rows[Y * Wide + X] = Since;
				}
				Since = 1.0e4f;
				for (int32 X = Wide - 1; X >= 0; --X)
				{
					Since = Rows[Y * Wide + X] == 0.0f ? 0.0f : Since + 1.0f;
					const float Least = FMath::Min(Rows[Y * Wide + X], Since);
					Rows[Y * Wide + X] = Least >= 1.0e4f ? None : Least * Least;
				}
			});
			ParallelFor(Wide, [&](int32 X)
			{
				TArray<int32, TInlineAllocator<700>> Low;
				TArray<float, TInlineAllocator<700>> From;
				for (int32 Y = 0; Y < Deep; ++Y)
				{
					const float Own = Rows[Y * Wide + X];
					float Meets = -1.0e9f;
					while (!Low.IsEmpty())
					{
						const int32 Last = Low.Last();
						Meets = ((Own + Y * Y) - (Rows[Last * Wide + X] + Last * Last)) / (2.0f * (Y - Last));
						if (Meets > From.Last())
						{
							break;
						}
						Low.Pop(EAllowShrinking::No);
						From.Pop(EAllowShrinking::No);
						Meets = -1.0e9f;
					}
					Low.Add(Y);
					From.Add(Meets);
				}
				for (int32 Y = 0, At = 0; Y < Deep; ++Y)
				{
					while (At + 1 < Low.Num() && From[At + 1] <= Y)
					{
						++At;
					}
					Found[Y * Wide + X] = FMath::Min(FMath::Sqrt(FMath::Square(static_cast<float>(Y - Low[At])) + Rows[Low[At] * Wide + X]) * StepM, 999.0f);
				}
			});
			return Found;
		}

		/** Each place becomes what `Join` makes of the places within `Reach` steps, along the rows and then across them. */
		template <typename TJoin>
		void Gather(TArray<float>& Field, int32 Reach, TJoin Join) const
		{
			for (const bool bAcross : {false, true})
			{
				const TArray<float> Was = Field;
				ParallelFor(Deep, [&](int32 Y)
				{
					for (int32 X = 0; X < Wide; ++X)
					{
						float Sum = Was[Y * Wide + X];
						for (int32 By = -Reach; By <= Reach; ++By)
						{
							const int32 AtX = bAcross ? X : FMath::Clamp(X + By, 0, Wide - 1);
							const int32 AtY = bAcross ? FMath::Clamp(Y + By, 0, Deep - 1) : Y;
							Sum = By == 0 ? Sum : Join(Sum, Was[AtY * Wide + AtX]);
						}
						Field[Y * Wide + X] = Sum;
					}
				});
			}
		}
		void Level(TArray<float>& Field, int32 Reach) const
		{
			Gather(Field, Reach, [](float A, float B) { return A + B; });
			const float Whole = FMath::Square(2.0f * Reach + 1.0f);
			for (float& Each : Field)
			{
				Each /= Whole;
			}
		}
	};
}

FIntPoint FCataclysmIslandTerrain::NearestTo(const FVector2D& At) const
{
	const FVector2D Steps = (At - Corner) / StepCm;
	return FIntPoint(FMath::Clamp(FMath::RoundToInt32(Steps.X), 0, Wide - 1), FMath::Clamp(FMath::RoundToInt32(Steps.Y), 0, Deep - 1));
}

float FCataclysmIslandTerrain::HeightAt(const FVector2D& At) const
{
	const FIntPoint Near = NearestTo(At);
	return Height[IndexOf(Near.X, Near.Y)];
}

float FCataclysmIslandTerrain::OutsideAt(const TArray<float>& Field, const FVector2D& At) const
{
	const FVector2D On = (At - Corner) / StepCm;
	const int32 X = FMath::Clamp(FMath::FloorToInt32(On.X), 0, Wide - 2);
	const int32 Y = FMath::Clamp(FMath::FloorToInt32(On.Y), 0, Deep - 2);
	return static_cast<float>(FMath::BiLerp(static_cast<double>(Field[IndexOf(X, Y)]), static_cast<double>(Field[IndexOf(X + 1, Y)]), static_cast<double>(Field[IndexOf(X, Y + 1)]),
											static_cast<double>(Field[IndexOf(X + 1, Y + 1)]), FMath::Clamp(On.X - X, 0.0, 1.0), FMath::Clamp(On.Y - Y, 0.0, 1.0)));
}

FCataclysmIslandTerrain FCataclysmIslandTerrain::Of(const FCataclysmFloorPlan& Plan, float LavaBelowCm)
{
	using namespace CataclysmIslandTerrain;
	const FCataclysmIslandPlan& Islands = Plan.Islands;
	FCataclysmIslandTerrain Land;
	Land.Wide = Plan.Width * PerCell + 2 * Margin + 1;
	Land.Deep = Plan.Height * PerCell + 2 * Margin + 1;
	Land.BelowCm = LavaBelowCm;
	const FVector Zero = ACataclysmOpenGround::FromTheMiddle(Plan, 0.0, 0.0);
	Land.Corner = FVector2D(Zero.X, Zero.Y) - FVector2D(MarginCm);
	const FGrid Grid{Land.Wide, Land.Deep};
	const int32 Many = Land.Wide * Land.Deep;
	const int32 Seed = Plan.Seed % 9973;
	FRandomStream Stream(Plan.Seed * 31 + 7);

	// WHAT THE CELLS SAY. A side belongs to the ground beside it, so the land begins level with it. A road of stone is ground too: it has banks.
	TArray<uint8> Ground, Iron, StoneRoad;
	Ground.SetNumZeroed(Many);
	Iron.SetNumZeroed(Many);
	StoneRoad.SetNumZeroed(Many);
	TArray<bool> IsIron;
	IsIron.Init(false, Islands.Cells.Num());
	for (const FCataclysmIslandRoad& Road : Islands.Roads)
	{
		for (int32 Y = Road.Cells.Min.Y; Road.bIron && Y < Road.Cells.Max.Y; ++Y)
		{
			for (int32 X = Road.Cells.Min.X; X < Road.Cells.Max.X; ++X)
			{
				const int32 Index = Plan.IndexOf(FIntPoint(X, Y));
				if (Index != INDEX_NONE && Islands.Cells[Index] == ECataclysmIslandCell::Road)
				{
					IsIron[Index] = true;
				}
			}
		}
	}
	for (int32 Index = 0; Index < Islands.Cells.Num(); ++Index)
	{
		const ECataclysmIslandCell Kind = Islands.Cells[Index];
		if (Kind == ECataclysmIslandCell::Lava)
		{
			continue;
		}
		const FIntPoint Cell = Plan.CellAt(Index);
		TArray<uint8>& Into = IsIron[Index] ? Iron : Kind == ECataclysmIslandCell::Road ? StoneRoad : Ground;
		for (int32 Y = 0; Y <= PerCell; ++Y)
		{
			for (int32 X = 0; X <= PerCell; ++X)
			{
				Into[Land.IndexOf(Margin + Cell.X * PerCell + X, Margin + Cell.Y * PerCell + Y)] = 1;
			}
		}
	}
	const auto IsGround = [&](int32 Index) { return Ground[Index] || StoneRoad[Index]; };
	const TArray<float> D = Grid.Far(IsGround);
	const TArray<float> Inside = Grid.Far([&](int32 Index) { return !IsGround(Index); });
	const TArray<float> ToIron = Grid.Far([&](int32 Index) { return Iron[Index] != 0; });
	const TArray<float> ToStone = Grid.Far([&](int32 Index) { return StoneRoad[Index] != 0; });

	// WHERE THE LAVA HAS TO LIE, below nothing: under a road, at both sides of a stone one, at a short cut, before the fallen statue, in the lakes.
	struct FRoundLake
	{
		FVector2D At;
		float Radius;
		float Uneven;
	};
	TArray<FRoundLake> Lakes;
	const auto InM = [&](double CellsX, double CellsY) { return (FVector2D(CellsX, CellsY) * PerCell + FVector2D(Margin)) * StepM; };
	for (const FCataclysmIslandShortCut& Cut : Islands.ShortCuts)
	{
		Lakes.Add({InM((Cut.Here.X + Cut.There.X + 1) * 0.5, (Cut.Here.Y + Cut.There.Y + 1) * 0.5), 5.0f, 0.0f});
	}
	const FIntPoint Statue = FCataclysmIslandMaker::StatueShoreOf(Plan);
	if (Statue.X >= 0)
	{
		Lakes.Add({InM(Statue.X + 1.7, Statue.Y + 0.5), 8.0f, 0.1f});
	}
	// ONE OR TWO LAKES where the plan leaves room for them.
	constexpr int32 Tries = 600;
	for (int32 Lake = 0; Lake < 2; ++Lake)
	{
		FIntPoint Best(-1, -1);
		float Least = 99.0f;
		for (int32 Try = 0; Try < Tries; ++Try)
		{
			const FIntPoint At(Stream.RandRange(Margin + 8, Land.Wide - Margin - 9), Stream.RandRange(Margin + 8, Land.Deep - Margin - 9));
			const float Room = D[Land.IndexOf(At.X, At.Y)];
			const float Off = Room <= 0.0f ? 99.0f : FMath::Abs(Room - 9.5f) + Stream.FRandRange(0.0f, 5.0f);
			const FVector2D Here = FVector2D(At.X, At.Y) * StepM;
			const bool bApart = !Lakes.ContainsByPredicate([&Here](const FRoundLake& Each) { return Each.Uneven > 0.2f && FVector2D::Distance(Each.At, Here) < 60.0; });
			if (bApart && Off < Least)
			{
				Least = Off;
				Best = At;
			}
		}
		if (Best.X >= 0)
		{
			Lakes.Add({FVector2D(Best.X, Best.Y) * StepM, static_cast<float>(Stream.FRandRange(8.0f, 13.0f)), 0.25f});
		}
	}

	// THE DISTANCE LEVELLED over a few steps, so that the squares of the cells do not show in a shore; and how wide the gap between two islands is here.
	TArray<float> Rounded, Widest = D;
	Rounded.SetNumUninitialized(Many);
	for (int32 Index = 0; Index < Many; ++Index)
	{
		Rounded[Index] = D[Index] > 0.0f ? D[Index] : -FMath::Min(Inside[Index], 4.0f);
	}
	for (int32 Round = 0; Round < 3; ++Round)
	{
		Grid.Level(Rounded, 3);
	}
	Grid.Gather(Widest, 10, [](float A, float B) { return FMath::Max(A, B); });

	// BELOW NOTHING THERE IS LAVA: between the bank on this side and the one on the other, in rivers that lead away through the land, in the lakes.
	TArray<float> Lies;
	Lies.SetNumUninitialized(Many);
	ParallelFor(Land.Deep, [&](int32 Y)
	{
		for (int32 X = 0; X < Land.Wide; ++X)
		{
			const int32 Index = Land.IndexOf(X, Y);
			const FVector2D At = FVector2D(X, Y) * StepM;
			const float Want = FMath::Min(1.7f + Broken(At, 9.0, Seed + 1), 0.42f * Widest[Index]) + 0.55f * Waves(At, 5.0, Seed + 12) + 0.25f * Waves(At, 2.6, Seed + 2);
			const float Bank = FMath::Max(Want - Rounded[Index], (Widest[Index] < 2.9f ? 0.75f : 1.0f) - D[Index]);
			const float Dry = Broken(At, 21.0, Seed + 5) - 0.42f;
			const float Other = 8.2f + 2.0f * Broken(At, 17.0, Seed + 3) + 0.5f * Waves(At, 3.1, Seed + 4) - 60.0f * FMath::Max(Dry, 0.0f);
			const float River = FMath::Abs(Broken(At, 30.0, Seed + 7)) * 26.0f - 4.6f - Waves(At, 5.0, Seed + 8);
			float Must = FMath::Min(ToIron[Index] - 2.5f, ToStone[Index] - 4.5f);
			for (const FRoundLake& Lake : Lakes)
			{
				Must = FMath::Min(Must, static_cast<float>(FVector2D::Distance(At, Lake.At)) - Lake.Radius * (1.0f + Lake.Uneven * Broken(At, 9.0, Seed + 40)));
			}
			Lies[Index] = FMath::Max(Bank, FMath::Min3(D[Index] - Other, River, Must));
			// DRY AT THE GRID'S OWN EDGE, or a river would be drawn on in a straight line beyond it.
			constexpr int32 DryRows = 6;
			if (FMath::Min(FMath::Min(X, Land.Wide - 1 - X), FMath::Min(Y, Land.Deep - 1 - Y)) < DryRows)
			{
				Lies[Index] = 99.0f;
			}
		}
	});
	// POOLS in the land nobody walks on, round and uneven, each with room about it.
	{
		TArray<float> Clear = Grid.Far([&](int32 Index) { return Lies[Index] < 0.0f; });
		constexpr int32 PoolTries = 500;
		for (int32 Try = 0; Try < PoolTries; ++Try)
		{
			const FIntPoint Middle(Stream.RandRange(Margin / 2, Land.Wide - Margin / 2), Stream.RandRange(Margin / 2, Land.Deep - Margin / 2));
			const float Radius = Stream.FRandRange(3.2f, 6.0f);
			const int32 Heart = Land.IndexOf(Middle.X, Middle.Y);
			if (D[Heart] < Radius + 2.5f || Clear[Heart] < Radius + 3.5f)
			{
				continue;
			}
			const int32 Reach = FMath::CeilToInt32((Radius + 12.0f) / StepM);
			for (int32 Y = FMath::Max(Middle.Y - Reach, 0); Y <= FMath::Min(Middle.Y + Reach, Land.Deep - 1); ++Y)
			{
				for (int32 X = FMath::Max(Middle.X - Reach, 0); X <= FMath::Min(Middle.X + Reach, Land.Wide - 1); ++X)
				{
					const int32 Index = Land.IndexOf(X, Y);
					const float Off = FVector2f(FIntPoint(X, Y) - Middle).Size() * StepM;
					Lies[Index] = FMath::Min(Lies[Index], Off - Radius * (1.0f + 0.3f * Broken(FVector2D(X, Y) * StepM, 5.0, Seed + 13)));
					Clear[Index] = FMath::Min(Clear[Index], FMath::Max(Off - Radius - 4.0f, 0.0f));
				}
			}
		}
	}
	// NOTHING NARROWER THAN FOUR METRES is a river: it is closed to dry ground. The small pools in walked ground may be two metres wide.
	TArray<uint8> Lava;
	Lava.SetNumZeroed(Many);
	{
		const TArray<float> Dry = Grid.Far([&](int32 Index) { return Lies[Index] >= 0.0f || IsGround(Index); });
		const TArray<float> Broad = Grid.Far([&](int32 Index) { return Dry[Index] > 1.95f; });
		const TArray<float> Small = Grid.Far([&](int32 Index) { return Dry[Index] > 1.0f && Widest[Index] < 2.9f; });
		for (int32 Index = 0; Index < Many; ++Index)
		{
			Lava[Index] = !IsGround(Index) && (Broad[Index] <= 1.95f || Small[Index] <= 1.0f);
		}
	}
	const TArray<float> Away = Grid.Far([&](int32 Index) { return Lava[Index] != 0; });
	const TArray<float> Under = Grid.Far([&](int32 Index) { return Lava[Index] == 0; });

	// SINGLE HILLS AND STEPS OF ROCK, each where it has room, with flat burnt ground between them.
	TArray<float> Hills;
	Hills.SetNumZeroed(Many);
	{
		TArray<FVector3f> Taken;
		constexpr int32 HillTries = 1500;
		for (int32 Try = 0; Try < HillTries; ++Try)
		{
			const FIntPoint Middle(Stream.RandRange(2, Land.Wide - 3), Stream.RandRange(2, Land.Deep - 3));
			const int32 Heart = Land.IndexOf(Middle.X, Middle.Y);
			const float Most = Try < 400 ? 9.0f : Try < 900 ? 4.5f : 2.4f;
			const float Room = FMath::Min(Away[Heart], D[Heart]) / 1.3f - 0.8f;
			const float Radius = FMath::Min(Stream.FRandRange(0.45f, 1.0f) * Most, Room);
			const FVector2f At = FVector2f(static_cast<float>(Middle.X), static_cast<float>(Middle.Y)) * StepM;
			const bool bTall = Stream.FRand() < 0.45f;
			float Tall = FMath::Min(Stream.FRandRange(0.35f, 0.70f) * Radius, 4.0f);
			if (Radius < 1.1f || Taken.ContainsByPredicate([&](const FVector3f& Each) { return FVector2f::Distance(FVector2f(Each.X, Each.Y), At) < 0.75f * (Radius + Each.Z); }))
			{
				continue;
			}
			Taken.Add(FVector3f(At.X, At.Y, Radius));
			if (D[Heart] - Radius < NearWalkedGroundM + 1.0f)
			{
				Tall = Stream.FRandRange(0.34f, 0.58f);
			}
			// NOT ROUND: each is stretched its own way and its foot is uneven.
			const float Way = Stream.FRandRange(0.0f, UE_PI);
			const float Stretch = Stream.FRandRange(1.0f, 1.7f);
			const int32 Reach = FMath::CeilToInt32(Radius * 1.35f / StepM);
			for (int32 Y = FMath::Max(Middle.Y - Reach, 0); Y <= FMath::Min(Middle.Y + Reach, Land.Deep - 1); ++Y)
			{
				for (int32 X = FMath::Max(Middle.X - Reach, 0); X <= FMath::Min(Middle.X + Reach, Land.Wide - 1); ++X)
				{
					const FVector2f Off = FVector2f(FIntPoint(X, Y) - Middle) * StepM;
					const float Along = Off.X * FMath::Cos(Way) + Off.Y * FMath::Sin(Way);
					const float Beside = (Off.Y * FMath::Cos(Way) - Off.X * FMath::Sin(Way)) * Stretch;
					const float Share = FMath::Sqrt(Along * Along + Beside * Beside) / (Radius * (1.0f + 0.3f * Broken(FVector2D(X, Y) * StepM, 3.0, Seed + 14)));
					const float Body = bTall ? Soft(1.0f, 0.5f, Share) : 0.6f * Soft(1.0f, 0.84f, Share) + 0.4f * Soft(0.62f, 0.46f, Share);
					float& High = Hills[Land.IndexOf(X, Y)];
					High = FMath::Max(High, Body * Tall);
				}
			}
		}
	}

	// THE HEIGHTS. A bank falls 1.5 to 3 m far, never steeper than about 35 degrees, and goes on under the lava.
	Land.Height.SetNumUninitialized(Many);
	const float Level = -LavaBelowCm / 100.0f;
	ParallelFor(Land.Deep, [&](int32 Y)
	{
		for (int32 X = 0; X < Land.Wide; ++X)
		{
			const int32 Index = Land.IndexOf(X, Y);
			const FVector2D At = FVector2D(X, Y) * StepM;
			const float T = FMath::Clamp(Away[Index] / (2.15f + 0.6f * Waves(At, 7.0, Seed + 9)), 0.0f, 1.0f);
			const float Rise = Level * (1.0f - FMath::Clamp(T * (1.55f - 0.55f * T * T * T), 0.0f, 1.0f));
			const float Low = Soft(0.5f, 2.5f, FMath::Min(Away[Index], D[Index])) * 0.09f * (1.0f + Broken(At, 5.0, Seed + 11));
			Land.Height[Index] = Lava[Index] ? Level - 0.10f - 0.65f * Soft(0.0f, 2.2f, Under[Index]) : Rise + Hills[Index] + Low;
		}
	});
	const TArray<float> Sharp = Land.Height;
	Grid.Level(Land.Height, 1);
	for (int32 Index = 0; Index < Many; ++Index)
	{
		float& High = Land.Height[Index];
		// AT THE WALKED GROUND the levelling must not take half of the last bank's height away, so the first steps keep more of their own.
		High = FMath::Lerp(High, Sharp[Index], Soft(1.2f, 0.4f, D[Index]) * (D[Index] > 0.0f ? 1.0f : 0.0f)) * 100.0f;
		High = D[Index] < NearWalkedGroundM ? FMath::Min(High, MostNearWalkedGroundCm) : High;
		// THE LAND STAYS UNDER THE PLATES OF A ROAD.
		High = ToIron[Index] < 0.7f ? FMath::Min(High, -12.0f) : High;
		High = StoneRoad[Index] ? -4.0f : High;
		High = Ground[Index] ? 0.0f : High;
	}
	// FARTHER OFF IT IS DRAWN IN LARGE SQUARES: what lies along their sides is put onto them here, so that no gap opens beside a small one.
	for (int32 Y = 0; Y + Block < Land.Deep; Y += Block)
	{
		for (int32 X = 0; X + Block < Land.Wide; X += Block)
		{
			if (!Land.IsCoarse(D, X, Y))
			{
				continue;
			}
			const auto Straight = [&](const FIntPoint& From, const FIntPoint& Way)
			{
				const float First = Land.Height[Land.IndexOf(From.X, From.Y)];
				const float Last = Land.Height[Land.IndexOf(From.X + Way.X * Block, From.Y + Way.Y * Block)];
				for (int32 At = 1; At < Block; ++At)
				{
					Land.Height[Land.IndexOf(From.X + Way.X * At, From.Y + Way.Y * At)] = FMath::Lerp(First, Last, static_cast<float>(At) / Block);
				}
			};
			Straight(FIntPoint(X, Y), FIntPoint(1, 0));
			Straight(FIntPoint(X, Y), FIntPoint(0, 1));
			Straight(FIntPoint(X, Y + Block), FIntPoint(1, 0));
			Straight(FIntPoint(X + Block, Y), FIntPoint(0, 1));
		}
	}
	Land.FromGround = D;
	Land.FromIron = ToIron;
	Land.FromLava = Away;
	Land.LetItRun(Seed);
	return Land;
}

bool FCataclysmIslandTerrain::IsCoarse(const TArray<float>& Off, int32 X, int32 Y) const
{
	constexpr float FineWithinM = 14.0f;
	return Off[IndexOf(X, Y)] > FineWithinM && Off[IndexOf(X + CataclysmIslandTerrain::Block, Y + CataclysmIslandTerrain::Block)] > FineWithinM;
}

void FCataclysmIslandTerrain::LetItRun(int32 Seed)
{
	using namespace CataclysmIslandTerrain;
	const int32 Many = Wide * Deep;
	Run.Init(FVector2f::ZeroVector, Many);
	Stream.Init(0.0f, Many);
	const FGrid Grid{Wide, Deep};
	const TArray<float> Under = Grid.Far([this](int32 Index) { return !IsLava(Index); });
	const FIntPoint Ways[8] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}, {1, 1}, {-1, 1}, {1, -1}, {-1, -1}};
	constexpr float Unseen = 1.0e9f;
	TArray<float> Length;
	Length.Init(Unseen, Many);
	TArray<bool> Known;
	Known.Init(false, Many);
	/** How far it is to each place of one river from `First`, through the lava. Gives the farthest one back, and all of the river. */
	const auto Walk = [&](int32 First, TArray<int32>& River)
	{
		struct FOpen
		{
			float Length;
			int32 Index;
			bool operator<(const FOpen& Other) const { return Length < Other.Length; }
		};
		TArray<FOpen> Open;
		River.Reset();
		Length[First] = 0.0f;
		Open.HeapPush({0.0f, First});
		while (!Open.IsEmpty())
		{
			FOpen Here;
			Open.HeapPop(Here, EAllowShrinking::No);
			if (Here.Length > Length[Here.Index])
			{
				continue;
			}
			River.Add(Here.Index);
			for (const FIntPoint& Way : Ways)
			{
				const int32 X = Here.Index % Wide + Way.X;
				const int32 Y = Here.Index / Wide + Way.Y;
				const int32 Next = IndexOf(X, Y);
				const float There = Here.Length + (Way.X != 0 && Way.Y != 0 ? 1.41421f : 1.0f);
				if (X >= 0 && Y >= 0 && X < Wide && Y < Deep && IsLava(Next) && There < Length[Next])
				{
					Length[Next] = There;
					Open.HeapPush({There, Next});
				}
			}
		}
		return River.Last();
	};
	TArray<int32> River;
	for (int32 First = 0; First < Many; ++First)
	{
		if (Known[First] || !IsLava(First))
		{
			continue;
		}
		const int32 End = Walk(First, River);
		for (const int32 Each : River)
		{
			Length[Each] = Unseen;
			Known[Each] = true;
		}
		// TOWARD ITS FAR END. A pool of a few metres has none: it only turns.
		constexpr float LeastRiver = 40.0f;
		const bool bRiver = Length[Walk(End, River)] > LeastRiver;
		for (const int32 Each : River)
		{
			Stream[Each] = bRiver ? 1.0f : 0.0f;
			const auto Toward = [&](int32 By)
			{
				const float Back = Length[Each - By] < Unseen ? Length[Each - By] : Length[Each];
				const float Ahead = Length[Each + By] < Unseen ? Length[Each + By] : Length[Each];
				return Back - Ahead;
			};
			const int32 X = Each % Wide;
			const int32 Y = Each / Wide;
			if (bRiver && X > 0 && Y > 0 && X < Wide - 1 && Y < Deep - 1)
			{
				Run[Each] = FVector2f(Toward(1), Toward(Wide)).GetSafeNormal();
			}
		}
	}
	// LEVELLED among its neighbours, for the shortest way has corners. Then the banks hold it back, and wide places turn.
	TArray<float> X, Y;
	X.SetNumUninitialized(Many);
	Y.SetNumUninitialized(Many);
	for (int32 Index = 0; Index < Many; ++Index)
	{
		X[Index] = Run[Index].X;
		Y[Index] = Run[Index].Y;
	}
	for (int32 Round = 0; Round < 2; ++Round)
	{
		Grid.Level(X, 3);
		Grid.Level(Y, 3);
	}
	// ALONG THE BANKS: the shortest way knows eight directions only, so it says which way a river runs and the banks beside it say along which line. A line
	// has no front, so twice its angle is what is levelled.
	TArray<float> Cosine, Sine;
	Cosine.Init(0.0f, Many);
	Sine.Init(0.0f, Many);
	for (int32 Index = 0; Index < Many; ++Index)
	{
		const int32 AtX = Index % Wide;
		const int32 AtY = Index / Wide;
		if (IsLava(Index) && AtX > 0 && AtY > 0 && AtX < Wide - 1 && AtY < Deep - 1)
		{
			const FVector2f Off = FVector2f(Under[Index + 1] - Under[Index - 1], Under[Index + Wide] - Under[Index - Wide]).GetSafeNormal();
			Cosine[Index] = Off.Y * Off.Y - Off.X * Off.X;
			Sine[Index] = -2.0f * Off.X * Off.Y;
		}
	}
	for (int32 Round = 0; Round < 2; ++Round)
	{
		Grid.Level(Cosine, 3);
		Grid.Level(Sine, 3);
	}
	for (int32 Index = 0; Index < Many; ++Index)
	{
		const FVector2f Was(X[Index], Y[Index]);
		const float Angle = 0.5f * FMath::Atan2(Sine[Index], Cosine[Index]);
		const FVector2f Line(FMath::Cos(Angle), FMath::Sin(Angle));
		const float Sure = Soft(0.05f, 0.25f, FMath::Sqrt(FMath::Square(Sine[Index]) + FMath::Square(Cosine[Index])));
		const FVector2f Now = FMath::Lerp(Was, Line * (FVector2f::DotProduct(Was, Line) < 0.0f ? -Was.Size() : Was.Size()), Sure);
		X[Index] = Now.X;
		Y[Index] = Now.Y;
	}
	Grid.Level(X, 2);
	Grid.Level(Y, 2);
	// A RIVER IS OPEN IN ITS MIDDLE, and a lake is not. A lake is whatever lies near a place that is far from every bank. Where a river runs into one,
	// the stream spreads and the crust closes over it within a few metres.
	constexpr float LakeM = 4.4f;
	constexpr float ClosesM = 5.5f;
	const TArray<float> ToLake = Grid.Far([&](int32 Index) { return Under[Index] > LakeM; });
	const TArray<float> ToRiver = Grid.Far([&](int32 Index) { return Stream[Index] > 0.0f && Under[Index] > 0.8f && ToLake[Index] > LakeM + 0.4f; });
	// HOW NEAR ITS MIDDLE, whatever its width: the farthest from a bank within 2 m is a whole. Farther, and a wide place would close the narrow one beside it.
	TArray<float> Half = Under;
	Grid.Gather(Half, 4, [](float A, float B) { return FMath::Max(A, B); });
	Grid.Level(Half, 2);
	for (int32 Index = 0; Index < Many; ++Index)
	{
		Stream[Index] *= FMath::Clamp(Under[Index] / FMath::Max(Half[Index], 0.7f), 0.0f, 1.0f) * (1.0f - Soft(0.3f, ClosesM, ToRiver[Index]));
	}
	CloseShortOnes();
	ParallelFor(Many, [&](int32 Index)
	{
		if (!IsLava(Index))
		{
			Run[Index] = FVector2f::ZeroVector;
			return;
		}
		const FVector2D At = FVector2D(Index % Wide, Index / Wide) * StepM;
		constexpr double By = 0.4;
		const auto Turns = [&](double DX, double DY) { return Waves(At + FVector2D(DX, DY), 6.0, Seed + 51); };
		const FVector2f Turn(static_cast<float>((Turns(0.0, By) - Turns(0.0, -By)) / (2.0 * By)), static_cast<float>(-(Turns(By, 0.0) - Turns(-By, 0.0)) / (2.0 * By)));
		const float Middle = Soft(0.0f, 2.2f, Under[Index]);
		FVector2f& Here = Run[Index];
		Here = FVector2f(X[Index], Y[Index]);
		Here = Here.GetSafeNormal() * FMath::Min(1.0f, 1.6f * Here.Size()) * (12.0f + 48.0f * Middle) + Turn * 60.0f * Middle * Soft(1.0f, ClosesM, ToRiver[Index]);
		Here = Here.GetClampedToMaxSize(MostSpeedCm);
	});
}

void FCataclysmIslandTerrain::CloseShortOnes()
{
	constexpr float OpenFrom = 0.3f;
	constexpr int32 LeastSteps = 24;
	TArray<bool> Seen;
	Seen.Init(false, Stream.Num());
	TArray<int32> Piece;
	for (int32 First = 0; First < Stream.Num(); ++First)
	{
		if (Seen[First] || Stream[First] < OpenFrom)
		{
			continue;
		}
		Piece.Reset();
		Piece.Add(First);
		Seen[First] = true;
		FIntRect Box(FIntPoint(First % Wide, First / Wide), FIntPoint(First % Wide, First / Wide));
		for (int32 At = 0; At < Piece.Num(); ++At)
		{
			const FIntPoint Here(Piece[At] % Wide, Piece[At] / Wide);
			Box.Include(Here);
			for (const FIntPoint& Way : {FIntPoint(1, 0), FIntPoint(-1, 0), FIntPoint(0, 1), FIntPoint(0, -1)})
			{
				const FIntPoint Next = Here + Way;
				if (Next.X < 0 || Next.Y < 0 || Next.X >= Wide || Next.Y >= Deep)
				{
					continue;
				}
				const int32 There = IndexOf(Next.X, Next.Y);
				if (!Seen[There] && Stream[There] >= OpenFrom)
				{
					Seen[There] = true;
					Piece.Add(There);
				}
			}
		}
		if (FMath::Max(Box.Width(), Box.Height()) < LeastSteps)
		{
			for (const int32 Each : Piece)
			{
				Stream[Each] = 0.0f;
			}
		}
	}
}

void FCataclysmIslandTerrain::RunRound(const TArray<FVector3f>& Stones)
{
	for (const FVector3f& Stone : Stones)
	{
		// AS A RIVER RUNS ROUND A POST: still at its front and its back, quicker at its sides.
		const float Radius = FMath::Max(Stone.Z, 0.9f * StepCm);
		const int32 Reach = FMath::CeilToInt32(3.0f * Radius / StepCm);
		const FIntPoint Near = NearestTo(FVector2D(Stone.X, Stone.Y));
		const FVector2f Middle(Stone.X, Stone.Y);
		const FVector2f Comes = Run[IndexOf(Near.X, Near.Y)];
		for (int32 Y = FMath::Max(Near.Y - Reach, 0); Y <= FMath::Min(Near.Y + Reach, Deep - 1); ++Y)
		{
			for (int32 X = FMath::Max(Near.X - Reach, 0); X <= FMath::Min(Near.X + Reach, Wide - 1); ++X)
			{
				FVector2f& Here = Run[IndexOf(X, Y)];
				const FVector2f Off = FVector2f(PlaceOf(X, Y)) - Middle;
				const float Away = Off.Size();
				if (!IsLava(IndexOf(X, Y)))
				{
					continue;
				}
				if (Away <= Radius)
				{
					Here = FVector2f::ZeroVector;
					continue;
				}
				const FVector2f Out = Off / Away;
				Here = (Here + (Comes - Out * (2.0f * FVector2f::DotProduct(Comes, Out))) * FMath::Square(Radius / Away)).GetClampedToMaxSize(MostSpeedCm);
			}
		}
	}
}

namespace
{
	/** A picture of the grid that is not a colour, one point for each place. */
	UTexture2D* PictureOf(int32 Wide, int32 Deep, TFunctionRef<FColor(int32)> Written)
	{
		UTexture2D* const Made = UTexture2D::CreateTransient(Wide, Deep, PF_B8G8R8A8);
		if (!Made || !Made->GetPlatformData() || Made->GetPlatformData()->Mips.IsEmpty())
		{
			return nullptr;
		}
		Made->SRGB = false;
		Made->CompressionSettings = TC_VectorDisplacementmap;
		Made->Filter = TF_Bilinear;
		Made->AddressX = TA_Clamp;
		Made->AddressY = TA_Clamp;
		FTexture2DMipMap& Mip = Made->GetPlatformData()->Mips[0];
		FColor* const Into = static_cast<FColor*>(Mip.BulkData.Lock(LOCK_READ_WRITE));
		for (int32 Index = 0; Index < Wide * Deep; ++Index)
		{
			Into[Index] = Written(Index);
		}
		Mip.BulkData.Unlock();
		Made->UpdateResource();
		return Made;
	}

	uint8 InAByte(float Share)
	{
		return static_cast<uint8>(FMath::Clamp(FMath::RoundToInt32(Share * 255.0f), 0, 255));
	}
}

UTexture2D* FCataclysmIslandTerrain::Picture() const
{
	return PictureOf(Wide, Deep,
					 [this](int32 Index)
					 {
						 const FVector2f Share = Run[Index] / (2.0f * MostSpeedCm) + FVector2f(0.5f);
						 return FColor(InAByte(Share.X), InAByte(Share.Y), InAByte((Height[Index] - LowestCm) / 255.0f), InAByte(Stream[Index]));
					 });
}

UTexture2D* FCataclysmIslandTerrain::Lands(TConstArrayView<FVector2D> Ashy) const
{
	TArray<float> Ash;
	Ash.SetNumZeroed(Wide * Deep);
	const int32 Reach = FMath::CeilToInt32(AshyWithinCm / StepCm);
	for (const FVector2D& At : Ashy)
	{
		const FIntPoint Middle = NearestTo(At);
		for (int32 Y = FMath::Max(0, Middle.Y - Reach); Y <= FMath::Min(Deep - 1, Middle.Y + Reach); ++Y)
		{
			for (int32 X = FMath::Max(0, Middle.X - Reach); X <= FMath::Min(Wide - 1, Middle.X + Reach); ++X)
			{
				float& Here = Ash[IndexOf(X, Y)];
				Here = FMath::Max(Here, 1.0f - static_cast<float>(FVector2D::Distance(PlaceOf(X, Y), At)) / AshyWithinCm);
			}
		}
	}
	const auto IsInside = [this](int32 Index)
	{
		const int32 X = Index % Wide;
		const int32 Y = Index / Wide;
		const auto IsGround = [&](int32 AtX, int32 AtY) { return FromGround[IndexOf(FMath::Clamp(AtX, 0, Wide - 1), FMath::Clamp(AtY, 0, Deep - 1))] <= 0.0f; };
		return IsGround(X, Y) && IsGround(X - 1, Y) && IsGround(X + 1, Y) && IsGround(X, Y - 1) && IsGround(X, Y + 1);
	};
	return PictureOf(Wide, Deep, [&](int32 Index)
					 {
						 const float Off = FromGround[Index] + (IsInside(Index) ? -InsideM : 0.0f) + InsideM;
						 return FColor(InAByte(FromLava[Index] / FarthestM), InAByte(Off / FarthestM), InAByte(Ash[Index]), InAByte(FMath::Min(Off, FromIron[Index] + InsideM) / FarthestM));
					 });
}

void FCataclysmIslandTerrain::MakeModels(UObject* Owner, const FCataclysmFloorPlan& Plan, UMaterialInterface* Look, TArray<UStaticMesh*>& Models) const
{
	using namespace CataclysmIslandTerrain;
	constexpr int32 Part = 128;
	const auto HasGroundOfItsOwn = [&](int32 X, int32 Y)
	{
		const FIntPoint Cell(FMath::FloorToInt32(static_cast<float>(X - Margin) / PerCell), FMath::FloorToInt32(static_cast<float>(Y - Margin) / PerCell));
		const int32 Index = Plan.IndexOf(Cell);
		return Index != INDEX_NONE && Plan.Islands.Cells[Index] != ECataclysmIslandCell::Lava && Plan.Islands.Cells[Index] != ECataclysmIslandCell::Road;
	};
	// ALL PARTS ARE FILLED AT ONCE, each by a thread of its own. The models themselves only the game's thread may make.
	TArray<FIntPoint> Firsts;
	for (int32 FirstY = 0; FirstY + Block < Deep; FirstY += Part)
	{
		for (int32 FirstX = 0; FirstX + Block < Wide; FirstX += Part)
		{
			Firsts.Add(FIntPoint(FirstX, FirstY));
		}
	}
	TArray<FMeshDescription> Shapes;
	Shapes.SetNum(Firsts.Num());
	ParallelFor(Firsts.Num(), [&](int32 Which)
	{
		{
			const int32 FirstX = Firsts[Which].X;
			const int32 FirstY = Firsts[Which].Y;
			FMeshDescription& Shape = Shapes[Which];
			TArray<FVertexInstanceID> Known;
			Known.Init(FVertexInstanceID(INDEX_NONE), (Part + 1) * (Part + 1));
			FStaticMeshAttributes Attributes(Shape);
			Attributes.Register();
			const FPolygonGroupID Group = Shape.CreatePolygonGroup();
			Attributes.GetPolygonGroupMaterialSlotNames()[Group] = ACataclysmOpenGround::MaterialSlot;
			TVertexAttributesRef<FVector3f> Positions = Attributes.GetVertexPositions();
			TVertexInstanceAttributesRef<FVector3f> Normals = Attributes.GetVertexInstanceNormals();
			TVertexInstanceAttributesRef<FVector3f> Tangents = Attributes.GetVertexInstanceTangents();
			TVertexInstanceAttributesRef<float> Signs = Attributes.GetVertexInstanceBinormalSigns();
			TVertexInstanceAttributesRef<FVector2f> UVs = Attributes.GetVertexInstanceUVs();
			const auto Make = [&](const FVector3f& At, const FVector3f& Normal)
			{
				const FVertexID Vertex = Shape.CreateVertex();
				Positions[Vertex] = At;
				const FVertexInstanceID Placed = Shape.CreateVertexInstance(Vertex);
				Normals[Placed] = Normal;
				Tangents[Placed] = FVector3f(Normal.Z, 0.0f, -Normal.X).GetSafeNormal();
				Signs[Placed] = 1.0f;
				UVs.Set(Placed, 0, FVector2f(At.X, At.Y) / 400.0f);
				return Placed;
			};
			const auto At = [&](int32 X, int32 Y)
			{
				const int32 Index = IndexOf(X, Y);
				FVertexInstanceID& Mine = Known[(Y - FirstY) * (Part + 1) + X - FirstX];
				if (Mine.GetValue() == INDEX_NONE)
				{
					const auto Of = [&](int32 AtX, int32 AtY) { return Height[IndexOf(FMath::Clamp(AtX, 0, Wide - 1), FMath::Clamp(AtY, 0, Deep - 1))]; };
					// LEVEL WHERE THE WALKED GROUND BEGINS, as that is, or a line would be seen between them.
					const FVector3f Normal = FromGround[Index] <= 0.0f
						? FVector3f::UpVector
						: FVector3f(Of(X - 1, Y) - Of(X + 1, Y), Of(X, Y - 1) - Of(X, Y + 1), 2.0f * StepCm).GetSafeNormal();
					Mine = Make(FVector3f(FVector2f(PlaceOf(X, Y)), Height[Index]), Normal);
				}
				return Mine;
			};
			const auto Square = [&](FVertexInstanceID A, FVertexInstanceID B, FVertexInstanceID C, FVertexInstanceID D, bool bOther)
			{
				// A along X to B, A along Y to D, seen from above.
				if (bOther)
				{
					Shape.CreateTriangle(Group, MakeArrayView<const FVertexInstanceID>({A, D, B}));
					Shape.CreateTriangle(Group, MakeArrayView<const FVertexInstanceID>({B, D, C}));
				}
				else
				{
					Shape.CreateTriangle(Group, MakeArrayView<const FVertexInstanceID>({A, C, B}));
					Shape.CreateTriangle(Group, MakeArrayView<const FVertexInstanceID>({A, D, C}));
				}
			};
			for (int32 Y = FirstY; Y < FMath::Min(FirstY + Part, Deep - 1); Y += Block)
			{
				for (int32 X = FirstX; X < FMath::Min(FirstX + Part, Wide - 1); X += Block)
				{
					const int32 Step = IsCoarse(FromGround, X, Y) ? Block : 1;
					for (int32 InY = Y; InY < Y + Block; InY += Step)
					{
						for (int32 InX = X; InX < X + Block; InX += Step)
						{
							if (HasGroundOfItsOwn(InX, InY))
							{
								continue;
							}
							// THE SHORTER FOLD OF THE TWO, so that a bank has no teeth.
							const bool bOther = FMath::Abs(Height[IndexOf(InX, InY)] - Height[IndexOf(InX + Step, InY + Step)])
								> FMath::Abs(Height[IndexOf(InX + Step, InY)] - Height[IndexOf(InX, InY + Step)]);
							Square(At(InX, InY), At(InX + Step, InY), At(InX + Step, InY + Step), At(InX, InY + Step), bOther);
						}
					}
				}
			}
			// AND FAR OUT, one strip more on every side.
			const auto Outward = [&](int32 X, int32 Y, int32 ByX, int32 ByY)
			{
				return Make(FVector3f(FVector2f(PlaceOf(X, Y)) + FVector2f(ByX, ByY) * SkirtCm, Height[IndexOf(X, Y)]), FVector3f::UpVector);
			};
			for (int32 X = FirstX; X < FMath::Min(FirstX + Part, Wide - 1); X += Block)
			{
				const int32 Left = X == 0 ? -1 : 0;
				const int32 Right = X + Block == Wide - 1 ? 1 : 0;
				if (FirstY == 0)
				{
					Square(Outward(X, 0, Left, -1), Outward(X + Block, 0, Right, -1), At(X + Block, 0), At(X, 0), false);
				}
				if (FirstY + Part >= Deep - 1)
				{
					Square(At(X, Deep - 1), At(X + Block, Deep - 1), Outward(X + Block, Deep - 1, Right, 1), Outward(X, Deep - 1, Left, 1), false);
				}
			}
			for (int32 Y = FirstY; Y < FMath::Min(FirstY + Part, Deep - 1); Y += Block)
			{
				const int32 Near = Y == 0 ? -1 : 0;
				const int32 Far = Y + Block == Deep - 1 ? 1 : 0;
				if (FirstX == 0)
				{
					Square(Outward(0, Y, -1, Near), At(0, Y), At(0, Y + Block), Outward(0, Y + Block, -1, Far), false);
				}
				if (FirstX + Part >= Wide - 1)
				{
					Square(At(Wide - 1, Y), Outward(Wide - 1, Y, 1, Near), Outward(Wide - 1, Y + Block, 1, Far), At(Wide - 1, Y + Block), false);
				}
			}
		}
	});
	for (const FMeshDescription& Shape : Shapes)
	{
		if (Shape.Triangles().Num() > 0)
		{
			if (UStaticMesh* const Model = ACataclysmOpenGround::BuildModel(Owner, Shape, Look, nullptr))
			{
				Models.Add(Model);
			}
		}
	}
}
