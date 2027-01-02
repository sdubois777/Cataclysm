// Copyright Stephen Dubois. All Rights Reserved.

#include "Dungeon/CataclysmFieldSoil.h"

#include "Async/ParallelFor.h"
#include "Math/RandomStream.h"

namespace CataclysmFieldSoil
{
	/** A share from 0 to 1, straight and with soft ends. */
	float Fit(float X, float A, float B)
	{
		return FMath::Clamp((X - A) / (B - A), 0.0f, 1.0f);
	}

	float Soft(float X, float A, float B)
	{
		const float T = Fit(X, A, B);
		return T * T * (3.0f - 2.0f * T);
	}

	/** Lumps about `Size` wide, mostly within 0.7 of nothing. Each `Which` is another. */
	float Lumps(const FVector2f& At, float Size, int32 Which)
	{
		// TURNED, so that the noise's own squares do not lie along the cells.
		const float X = 0.83f * At.X - 0.56f * At.Y, Y = 0.56f * At.X + 0.83f * At.Y;
		return 1.35f * static_cast<float>(FMath::PerlinNoise2D(FVector2D(X / Size + 17.31 * (Which % 97) + 0.37, Y / Size + 9.73 * (Which % 89) + 0.61)));
	}

	float Lumps(float At, float Size, int32 Which)
	{
		return Lumps(FVector2f(0.83f * At, -0.56f * At), Size, Which);
	}

	/**
	 * The cut of a trench and its bank: how far behind the near brim, and how high.
	 *
	 * IT LEAVES ROOM FOR THE TRENCH'S PIECES: the far boards stand at 255, so the earth behind them is never nearer than 262, and the near earth reaches over the near
	 * boards at 17, whose tops lie 9 cm down. Both sides wander only away from their boards (`Wanders`). Baskets and stakes stand on the bank's crest at 322.
	 */
	constexpr float CutCorners[][2] = {{-100.0f, 0.0f}, {-30.0f, 0.0f}, {-10.0f, -0.5f}, {10.0f, -1.5f}, {23.0f, -4.0f}, {29.0f, -14.0f}, {31.0f, -60.0f}, {33.0f, -150.0f}, {35.0f, -235.0f},
									   {60.0f, -239.0f}, {140.0f, -241.0f}, {240.0f, -238.0f}, {265.0f, -235.0f}, {266.0f, -150.0f}, {268.0f, -60.0f}, {271.0f, -16.0f}, {277.0f, 2.0f},
									   {287.0f, 20.0f}, {301.0f, 36.0f}, {322.0f, 43.0f}, {346.0f, 40.0f}, {366.0f, 27.0f}, {384.0f, 11.0f}, {400.0f, 2.0f}, {425.0f, 0.0f}, {500.0f, 0.0f}};

	/** The cut with round corners, its points equally far apart along it, and the rows of the model: close where it bends, never more than 40 cm apart. */
	struct FCut
	{
		static constexpr float Apart = 1.0f;
		TArray<FVector2f> Line;
		TArray<float> Rows;
		float Long = 0.0f;

		/** Where along the cut the trench's middle lies: what is before it belongs to the near brim. */
		float Middle = 0.0f;

		FVector2f At(float Run) const
		{
			const float Place = FMath::Clamp(Run / Apart, 0.0f, static_cast<float>(Line.Num()) - 1.001f);
			const int32 Before = static_cast<int32>(Place);
			return Line[Before] + (Line[Before + 1] - Line[Before]) * (Place - static_cast<float>(Before));
		}

		/** The run at which the cut is this far behind the brim. */
		float RunAt(float Behind) const
		{
			int32 Low = 0, High = Line.Num() - 1;
			while (High - Low > 1)
			{
				const int32 Mid = (Low + High) / 2;
				(Line[Mid].X <= Behind ? Low : High) = Mid;
			}
			const float Step = Line[High].X - Line[Low].X;
			return (static_cast<float>(Low) + (Step > 0.001f ? FMath::Clamp((Behind - Line[Low].X) / Step, 0.0f, 1.0f) : 0.0f)) * Apart;
		}

		FCut()
		{
			TArray<FVector2f> Sharp;
			for (int32 Corner = 0; Corner + 1 < static_cast<int32>(UE_ARRAY_COUNT(CutCorners)); ++Corner)
			{
				const FVector2f A(CutCorners[Corner][0], CutCorners[Corner][1]), B(CutCorners[Corner + 1][0], CutCorners[Corner + 1][1]);
				const int32 Parts = FMath::Max(1, FMath::RoundToInt32((B - A).Size() / Apart));
				for (int32 Part = 0; Part < Parts; ++Part)
				{
					Sharp.Add(A + (B - A) * (static_cast<float>(Part) / static_cast<float>(Parts)));
				}
			}
			Sharp.Add(FVector2f(CutCorners[UE_ARRAY_COUNT(CutCorners) - 1][0], CutCorners[UE_ARRAY_COUNT(CutCorners) - 1][1]));
			constexpr int32 Reach = 10;
			for (int32 Point = 0; Point < Sharp.Num(); ++Point)
			{
				FVector2f Sum = FVector2f::ZeroVector;
				float Weights = 0.0f;
				const int32 Near = FMath::Min(Reach, FMath::Min(Point, Sharp.Num() - 1 - Point));
				for (int32 Other = -Near; Other <= Near; ++Other)
				{
					const float Weight = FMath::Exp(-static_cast<float>(Other * Other) / 32.0f);
					Sum += Sharp[Point + Other] * Weight;
					Weights += Weight;
				}
				Line.Add(Sum / Weights);
			}
			Long = static_cast<float>(Line.Num() - 1) * Apart;
			Middle = RunAt(140.0f);
			// THE ROWS: the piece that is furthest from its row's straight line is cut next, until none is more than two centimetres and a half off.
			TArray<int32> At = {0, Line.Num() - 1};
			for (int32 Time = 0; Time < 64; ++Time)
			{
				float Worst = 2.5f;
				int32 Where = INDEX_NONE, Behind = 0;
				for (int32 Row = 0; Row + 1 < At.Num(); ++Row)
				{
					const FVector2f A = Line[At[Row]], Way = (Line[At[Row + 1]] - A).GetSafeNormal();
					const bool bLong = (At[Row + 1] - At[Row]) * Apart > 40.0f;
					float Most = bLong ? 2.6f : 0.0f;
					int32 Here = (At[Row] + At[Row + 1]) / 2;
					for (int32 Point = At[Row] + 1; Point < At[Row + 1]; ++Point)
					{
						const FVector2f To = Line[Point] - A;
						const float Off = FMath::Abs(To.X * Way.Y - To.Y * Way.X);
						if (Off > Most)
						{
							Most = Off;
							Here = Point;
						}
					}
					if (Most > Worst)
					{
						Worst = Most;
						Where = Here;
						Behind = Row + 1;
					}
				}
				if (Where == INDEX_NONE)
				{
					break;
				}
				At.Insert(Where, Behind);
			}
			for (const int32 Point : At)
			{
				Rows.Add(static_cast<float>(Point) * Apart);
			}
		}
	};

	const FCut& Cut()
	{
		static const FCut Made;
		return Made;
	}

	/** How much of a trench is there at this place along it: nothing at a way that is filled up and past its ends. */
	float OpenAt(const FCataclysmFieldMarks::FTrench& Trench, float Y, float Over)
	{
		float Least = FMath::Min(Y - Trench.From, Trench.To - Y);
		for (const FVector2f& Way : Trench.Filled)
		{
			Least = FMath::Min(Least, FMath::Max(Way.X - Y, Y - Way.Y));
		}
		return Soft(Least, 0.0f, Over);
	}

	/** And how much of its bank, which stops at a way of boards too. */
	float HeapedAt(const FCataclysmFieldMarks::FTrench& Trench, float Y)
	{
		constexpr float Over = 90.0f;
		float Least = Over;
		for (const FVector2f& Way : Trench.Boarded)
		{
			Least = FMath::Min(Least, FMath::Max(Way.X - Y, Y - Way.Y));
		}
		return FMath::Min(OpenAt(Trench, Y, Over), Soft(Least, 0.0f, Over));
	}

	/** Farther from a way than anything asks. */
	constexpr float FarFromAnyWay = 330.0f;

	/** A smooth line through points, its own points `Apart` from each other. */
	TArray<FVector2f> SmoothLine(const TArray<FVector2f>& Points, float Apart)
	{
		TArray<FVector2f> Fine;
		const int32 Last = Points.Num() - 1;
		for (int32 Leg = 0; Leg < Last; ++Leg)
		{
			const FVector2f B = Points[Leg], C = Points[Leg + 1];
			const FVector2f A = Leg > 0 ? Points[Leg - 1] : B * 2.0f - C, D = Leg + 2 <= Last ? Points[Leg + 2] : C * 2.0f - B;
			const int32 Parts = FMath::Max(2, FMath::CeilToInt32((C - B).Size() / 10.0f));
			for (int32 Part = 0; Part < Parts; ++Part)
			{
				const float F = static_cast<float>(Part) / static_cast<float>(Parts);
				Fine.Add((B * 2.0f + (C - A) * F + (A * 2.0f - B * 5.0f + C * 4.0f - D) * (F * F) + (B * 3.0f - A - C * 3.0f + D) * (F * F * F)) * 0.5f);
			}
		}
		TArray<FVector2f> Made;
		if (Last < 1)
		{
			return Made;
		}
		Fine.Add(Points[Last]);
		float Left = 0.0f;
		for (int32 Leg = 0; Leg + 1 < Fine.Num(); ++Leg)
		{
			const FVector2f Way = Fine[Leg + 1] - Fine[Leg];
			const float Size = Way.Size();
			while (Left <= Size && Size > 0.0f)
			{
				Made.Add(Fine[Leg] + Way * (Left / Size));
				Left += Apart;
			}
			Left -= Size;
		}
		return Made;
	}
}

FCataclysmFieldSoil FCataclysmFieldSoil::Of(const FCataclysmFieldMarks& Marks)
{
	FCataclysmFieldSoil Made;
	Made.Marks = Marks;
	Made.Wide = FMath::CeilToInt32(Marks.Size.X / StepCm - 0.01f) + 1;
	Made.Deep = FMath::CeilToInt32(Marks.Size.Y / StepCm - 0.01f) + 1;
	Made.PrintsWide = FMath::CeilToInt32(Marks.Size.X / PrintCm);
	Made.PrintsDeep = FMath::CeilToInt32(Marks.Size.Y / PrintCm);
	Made.LayTracks();
	Made.FillFields();
	Made.LaySteps();
	return Made;
}

float FCataclysmFieldSoil::Rolling(const FVector2f& Place) const
{
	using namespace CataclysmFieldSoil;
	// IT SINKS AND NEVER RISES: a red warning's lowest piece lies 1.6 cm over the floor and must not go under.
	return FMath::Min(HighestWalkedCm, -2.4f + 2.8f * Lumps(Place, 420.0f, Marks.Seed + 11) + 1.5f * Lumps(Place, 150.0f, Marks.Seed + 12));
}

float FCataclysmFieldSoil::Wanders(float Y, bool bFar) const
{
	using namespace CataclysmFieldSoil;
	// NEVER BACK: a brim that wandered the other way would stand in its boards.
	const int32 Which = Marks.Seed + (bFar ? 31 : 21);
	const float Made = 9.0f + 9.0f * Lumps(Y, 190.0f, Which) + 5.0f * Lumps(Y, 58.0f, Which + 1) + 2.0f * Lumps(Y, 19.0f, Which + 2);
	return FMath::Clamp(Made, 0.0f, 20.0f);
}

float FCataclysmFieldSoil::Crater(const FVector2f& Place, float& Inside, float& Thrown, float& Surface) const
{
	using namespace CataclysmFieldSoil;
	float Height = 0.0f;
	Inside = Thrown = 0.0f;
	for (const FCataclysmFieldMarks::FCrater& Each : Marks.Craters)
	{
		const FVector2f To = Place - Each.At;
		const float Far = To.Size();
		if (Far > 2.0f * Each.RadiusCm)
		{
			continue;
		}
		const float Angle = FMath::Atan2(To.Y, To.X);
		const float Q = Far / (Each.RadiusCm * (1.0f + 0.10f * FMath::Sin(3.0f * Angle + 1.0f) + 0.06f * FMath::Sin(7.0f * Angle + 2.0f)))
			* (1.0f + 0.10f * Lumps(Place, 40.0f, Marks.Seed + 24) + 0.05f * Lumps(Place, 15.0f, Marks.Seed + 25));
		const float Rim = (Q - 1.16f) / 0.21f, Wide2 = (Q - 1.2f) / 0.34f;
		Height += -Each.DeepCm * FMath::Clamp(1.0f - FMath::Pow(Q, 2.2f), 0.0f, 1.0f)
			+ FMath::Min(HighestRimCm, 0.26f * Each.DeepCm * FMath::Exp(-Rim * Rim) * (1.0f + 0.45f * FMath::Sin(5.0f * Angle + 2.0f)) * (1.0f + 0.5f * Lumps(Place, 30.0f, Marks.Seed + 26)));
		const float Here = Soft(Q, 1.06f, 0.98f);
		if (Here > Inside)
		{
			Inside = Here;
			Surface = -Each.WaterCm;
		}
		Thrown = FMath::Max(Thrown, FMath::Exp(-Wide2 * Wide2));
	}
	return Height;
}

float FCataclysmFieldSoil::HeapedUp(const FVector2f& Place) const
{
	using namespace CataclysmFieldSoil;
	for (const FCataclysmFieldMarks::FRing& Each : Marks.Rings)
	{
		const FVector2f To = Place - Each.At;
		if (FMath::Abs(To.X) >= Each.HalfCm || FMath::Abs(To.Y) >= Each.HalfCm)
		{
			continue;
		}
		// FROM THE OUTER SIDE INWARD, the corners round. Its foot wanders by a hand, which a body that stops at the square's side does not see.
		constexpr float Round = 260.0f;
		const float PastX = FMath::Max(0.0f, FMath::Abs(To.X) - Each.HalfCm + Round), PastY = FMath::Max(0.0f, FMath::Abs(To.Y) - Each.HalfCm + Round);
		const float In = Round - FVector2f(PastX, PastY).Size() + 9.0f * Lumps(Place, 130.0f, Marks.Seed + 45);
		float Bank = Soft(In, 2.0f, 0.40f * Each.ThickCm) * Soft(In, Each.ThickCm, 0.55f * Each.ThickCm);
		if (Each.GapCm > 0.0f && To.X < Each.ThickCm - Each.HalfCm)
		{
			// ITS TWO ENDS slope down beside the gap, which bodies pass.
			Bank *= Soft(FMath::Abs(To.Y) + 10.0f * Lumps(Place, 90.0f, Marks.Seed + 48), 0.5f * Each.GapCm - 20.0f, 0.5f * Each.GapCm + 75.0f);
		}
		return Each.HighCm * Bank * FMath::Clamp(0.95f + 0.30f * Lumps(Place, 190.0f, Marks.Seed + 46) + 0.13f * Lumps(Place, 52.0f, Marks.Seed + 47), 0.6f, 1.25f);
	}
	for (const FCataclysmFieldMarks::FBank& Each : Marks.Banks)
	{
		const float ToX = FMath::Min(Place.X - Each.Low.X, Each.High.X - Place.X), ToY = FMath::Min(Place.Y - Each.Low.Y, Each.High.Y - Place.Y);
		if (ToX > 0.0f && ToY > 0.0f)
		{
			// ITS CORNERS ROUND, and its foot in and out like earth that was thrown there with spades.
			constexpr float Round = 110.0f;
			const float In = Round - FVector2f(FMath::Max(0.0f, Round - ToX), FMath::Max(0.0f, Round - ToY)).Size() + FMath::Max(0.0f, FMath::Min(ToX, ToY) - Round);
			const float Wandering = In - 24.0f + 34.0f * Lumps(Place, 150.0f, Marks.Seed + 91) + 14.0f * Lumps(Place, 55.0f, Marks.Seed + 94);
			return Each.HighCm * Soft(Wandering, 0.0f, Each.SlopeCm) * FMath::Clamp(0.95f + 0.50f * Lumps(Place, 170.0f, Marks.Seed + 92) + 0.20f * Lumps(Place, 60.0f, Marks.Seed + 93), 0.5f, 1.25f) * Soft(FMath::Min(ToX, ToY), 0.0f, 12.0f);
		}
	}
	return 0.0f;
}

float FCataclysmFieldSoil::Falls(const FVector2f& Place) const
{
	using namespace CataclysmFieldSoil;
	const float Past = Place.X - Marks.FallsAt;
	if (Past <= 0.0f)
	{
		return 0.0f;
	}
	// A BROKEN BANK: its edge wanders out and in along the brow, never nearer than where the walked ground ends, and lies a hand or two lower than that.
	const float Edge = FMath::Clamp(75.0f + 85.0f * Lumps(Place.Y, 330.0f, Marks.Seed + 48) + 30.0f * Lumps(Place.Y, 110.0f, Marks.Seed + 49), 8.0f, 150.0f);
	const float Lip = FMath::Clamp(13.0f + 17.0f * Lumps(Place, 260.0f, Marks.Seed + 50), 0.0f, 26.0f) * Soft(Past, 0.0f, 60.0f);
	// THEN STEEPER THAN ANYONE LOOKS DOWN. The camera stands 783 over the walked ground and 400 before whoever it looks at, so it sees 63 degrees down at the
	// nearest: a fall of 53 degrees was seen from above, this one of 74 is not.
	const float Beyond = FMath::Max(0.0f, Past - Edge);
	// UNEVEN BY ABOUT HALF A METRE and no more, however deep. The small lumps end where the squares become large.
	const float Rough = 43.0f * Lumps(Place, 210.0f, Marks.Seed + 51) * Soft(Beyond, 0.0f, 100.0f)
		+ 14.0f * Lumps(Place, 65.0f, Marks.Seed + 52) * Soft(Beyond, 0.0f, 40.0f) * Soft(Past, BrowCm, 0.6f * BrowCm);
	return FMath::Min(0.0f, Rough - Lip - 3.5f * (FMath::Sqrt(Beyond * Beyond + 4900.0f) - 70.0f));
}

FVector3f FCataclysmFieldSoil::PointOf(float Run, float Y, const FCataclysmFieldMarks::FTrench* Trench, bool bWithWater) const
{
	using namespace CataclysmFieldSoil;
	FVector3f Made(Run, Y, 0.0f);
	float Calm = 0.0f;
	// NO WATER, and no number a fall below the brow could reach: at -1000 the slope became a level floor there, ten metres down and seen from above.
	float Surface = -1.0e6f;
	if (Trench)
	{
		const FCut& Line = Cut();
		const FVector2f Here = Line.At(Run);
		const float Open = OpenAt(*Trench, Y, 22.0f), Heaped = HeapedAt(*Trench, Y);
		const float Inside = Soft(Run, 20.0f, 70.0f) * Soft(Line.Long - Run, 20.0f, 70.0f);
		// THE BRIM WANDERS, and here and there a piece of it has slid down.
		// Only the walls and brims do: the bottom lies still, and the bank's crest stays under its baskets.
		const float Wandering = Here.X < 140.0f ? Soft(Here.X, 90.0f, 36.0f) * Inside : Soft(Here.X, 200.0f, 262.0f) * Soft(Here.X, 322.0f, 284.0f);
		Made.X = Trench->At + Here.X + Wanders(Y, Run >= Line.Middle) * Wandering * Open;
		const FVector2f Place(Made.X, Y);
		if (Here.Y > 0.0f)
		{
			const float Beaten = FMath::Clamp(0.95f + 0.42f * Lumps(Y, 260.0f, Marks.Seed + 41) + 0.16f * Lumps(Y, 70.0f, Marks.Seed + 42), 0.5f, 1.35f);
			const float Lumpy = 4.5f * Lumps(Place, 48.0f, Marks.Seed + 43) + 2.5f * Lumps(Place, 21.0f, Marks.Seed + 44);
			Made.Z = (Here.Y * Beaten + Lumpy * Fit(Here.Y, 0.0f, 25.0f)) * Heaped;
		}
		else
		{
			Made.Z = Here.Y * Open;
		}
		Calm = 0.6f * Inside * Open;
		if (Here.Y < -TrenchWaterCm)
		{
			Surface = -TrenchWaterCm * Open;
		}
	}
	const FVector2f Place(Made.X, Y);
	Made.Z += Rolling(Place) * (1.0f - Calm);
	float Inside = 0.0f, Thrown = 0.0f;
	Made.Z += Crater(Place, Inside, Thrown, Surface) + HeapedUp(Place) + Falls(Place);
	if (bWithWater)
	{
		Made.Z = FMath::Max(Made.Z, Surface);
	}
	return Made;
}

float FCataclysmFieldSoil::HeightAt(const FVector2f& Place) const
{
	using namespace CataclysmFieldSoil;
	for (const FCataclysmFieldMarks::FTrench& Each : Marks.Trenches)
	{
		const float Behind = Place.X - Each.At;
		if (Behind > -BandBeforeCm && Behind < BandBehindCm)
		{
			const FCut& Line = Cut();
			float Run = Line.RunAt(Behind);
			Run = Line.RunAt(Behind - (PointOf(Run, Place.Y, &Each, false).X - Place.X));
			return PointOf(Run, Place.Y, &Each, false).Z;
		}
	}
	return PointOf(Place.X, Place.Y, nullptr, false).Z;
}

void FCataclysmFieldSoil::LayTracks()
{
	using namespace CataclysmFieldSoil;
	for (int32 Lay = 0; Lay < RutLays; ++Lay)
	{
		Ruts[Lay].SetNum(Wide * Deep);
	}
	Filled.SetNumZeroed(Wide * Deep);
	TArray<float> Nearest;
	for (int32 Lay = 0; Lay < RutLays; ++Lay)
	{
		Nearest.Init(1.0e6f, Wide * Deep);
		for (int32 Number = 0; Number < Marks.Tracks.Num(); ++Number)
		{
			const FCataclysmFieldMarks::FTrack& Track = Marks.Tracks[Number];
			if (Track.Lay != Lay)
			{
				continue;
			}
			constexpr float Apart = 8.0f;
			// FARTHER THAN ITS STRENGTH REACHES by a square's diagonal: between a point of this groove and one of none the picture would sweep over a middle that is not there.
			constexpr float Splat = 76.0f;
			const TArray<FVector2f> Line = SmoothLine(Track.Points, Apart);
			// NO GROOVE WHERE BOARDS LIE over a trench.
			TArray<float> Solid;
			for (const FVector2f& At : Line)
			{
				float Here = 1.0f;
				for (const FCataclysmFieldMarks::FTrench& Trench : Marks.Trenches)
				{
					const float Behind = At.X - Trench.At;
					if (Behind > -60.0f && Behind < 340.0f)
					{
						Here = FMath::Min(Here, 1.0f - OpenAt(Trench, At.Y, 22.0f) * Soft(Behind, -60.0f, 0.0f) * Soft(Behind, 340.0f, 280.0f));
					}
				}
				Solid.Add(Here);
			}
			for (const float Wheel : {-74.0f, 74.0f})
			{
				const int32 Which = Marks.Seed + 60 + 7 * Number + (Wheel > 0.0f ? 3 : 0);
				TArray<FVector2f> Ran;
				TArray<float> Sides;
				float Before = 0.0f;
				for (int32 Point = 0; Point < Line.Num(); ++Point)
				{
					const FVector2f Way = (Line[FMath::Min(Point + 1, Line.Num() - 1)] - Line[FMath::Max(Point - 1, 0)]).GetSafeNormal();
					// THE SIDE to the right of who drives there. As an angle from the right of the screen toward its top, and without a jump along one way.
					const FVector2f Side(-Way.Y, Way.X);
					float Angle = FMath::Atan2(Side.X, Side.Y);
					if (Point > 0)
					{
						Angle += UE_TWO_PI * FMath::RoundToFloat((Before - Angle) / UE_TWO_PI);
					}
					Before = Angle;
					Sides.Add(Angle);
					Ran.Add(Line[Point] + Side * (Wheel + 5.0f * Lumps(static_cast<float>(Point) * Apart, 300.0f, Which)));
				}
				const float Whole = static_cast<float>(Line.Num()) * Apart;
				for (int32 Point = 0; Point < Ran.Num(); ++Point)
				{
					const FVector2f At = Ran[Point], Side(FMath::Sin(Sides[Point]), FMath::Cos(Sides[Point])), Way(Side.Y, -Side.X);
					const int32 FromX = FMath::Max(0, FMath::CeilToInt32((At.X - Splat) / StepCm)), ToX = FMath::Min(Wide - 1, FMath::FloorToInt32((At.X + Splat) / StepCm));
					const int32 FromY = FMath::Max(0, FMath::CeilToInt32((At.Y - Splat) / StepCm)), ToY = FMath::Min(Deep - 1, FMath::FloorToInt32((At.Y + Splat) / StepCm));
					for (int32 Y = FromY; Y <= ToY; ++Y)
					{
						for (int32 X = FromX; X <= ToX; ++X)
						{
							const FVector2f To = PlaceOf(X, Y) - At;
							const float Far = To.SizeSquared();
							const int32 Index = IndexOf(X, Y);
							if (Far >= Nearest[Index] || Far > Splat * Splat)
							{
								continue;
							}
							Nearest[Index] = Far;
							const float Along = static_cast<float>(Point) * Apart + (To | Way);
							const float Ends = Fit(FMath::Min(Along, Whole - Along), 0.0f, 120.0f);
							const float Strong = Track.Strong * Solid[Point] * Ends * Soft(FMath::Sqrt(Far), 51.0f, 43.0f) * FMath::Clamp(0.95f + 0.4f * Lumps(Along, 260.0f, Which + 1), 0.45f, 1.2f)
								// HERE AND THERE it runs out, or feet have trodden it flat.
								* Soft(0.5f + 0.6f * Lumps(Along, 520.0f, Which + 3), 0.06f, 0.26f);
							const float Turn = UE_TWO_PI * Along / 1024.0f;
							Ruts[Lay][Index] = {FMath::Clamp(To | Side, -60.0f, 60.0f), Sides[Point], Strong * FMath::Cos(Turn), Strong * FMath::Sin(Turn)};
							// WATER STANDS IN STRETCHES of one to four metres, the rest of a groove is only damp.
							const float Stretch = 0.5f + 0.62f * Lumps(Along, 330.0f, Which + 2);
							Filled[Index] = FMath::Max(Filled[Index], Soft(Stretch, 1.0f - Track.Wet, 1.18f - Track.Wet) * FMath::Min(1.0f, 1.5f * Strong));
						}
					}
				}
			}
		}
	}
}

TArray<float> FCataclysmFieldSoil::NearWays() const
{
	using namespace CataclysmFieldSoil;
	TArray<float> Near;
	Near.Init(FarFromAnyWay * FarFromAnyWay, Wide * Deep);
	const auto Along = [&](const TArray<FVector2f>& Points)
	{
		for (const FVector2f& At : SmoothLine(Points, 40.0f))
		{
			const int32 FromX = FMath::Max(0, FMath::CeilToInt32((At.X - FarFromAnyWay) / StepCm)), ToX = FMath::Min(Wide - 1, FMath::FloorToInt32((At.X + FarFromAnyWay) / StepCm));
			const int32 FromY = FMath::Max(0, FMath::CeilToInt32((At.Y - FarFromAnyWay) / StepCm)), ToY = FMath::Min(Deep - 1, FMath::FloorToInt32((At.Y + FarFromAnyWay) / StepCm));
			for (int32 Y = FromY; Y <= ToY; ++Y)
			{
				for (int32 X = FromX; X <= ToX; ++X)
				{
					float& Here = Near[IndexOf(X, Y)];
					Here = FMath::Min(Here, FVector2f::DistSquared(At, PlaceOf(X, Y)));
				}
			}
		}
	};
	for (const FCataclysmFieldMarks::FWalk& Walk : Marks.Walks)
	{
		if (Walk.People >= 4)
		{
			Along(Walk.Points);
		}
	}
	for (const FCataclysmFieldMarks::FTrack& Track : Marks.Tracks)
	{
		Along(Track.Points);
	}
	for (float& Here : Near)
	{
		Here = FMath::Sqrt(Here);
	}
	return Near;
}

void FCataclysmFieldSoil::FillFields()
{
	using namespace CataclysmFieldSoil;
	for (TArray<float>* const Field : {&Water, &Wet, &Fresh, &Burnt, &Firm, &Smooth, &Raised})
	{
		Field->SetNumZeroed(Wide * Deep);
	}
	// EACH KIND OF MUD HAS A REASON: trodden where many walk, dry on what lies higher, dark and wet in the hollows and beside water, smooth on the open ground between. THE
	// KINDS FADE INTO ONE ANOTHER over one to two metres; where they fade, the relief of the higher one wins (the material).
	const TArray<float> NearAWay = NearWays();
	ParallelFor(Deep, [&](int32 Y)
	{
		for (int32 X = 0; X < Wide; ++X)
		{
			const int32 Index = IndexOf(X, Y);
			const FVector2f Place = PlaceOf(X, Y);
			const float Near = NearAWay[Index];
			// HOW HIGH THE GROUND LIES, in the eye alone: a body's feet are on a level floor. Rises and hollows of 25 metres with smaller ones in them, down to three.
			const float Rise = 0.85f * Lumps(Place, 2400.0f, Marks.Seed + 57) + 0.42f * Lumps(Place, 1050.0f, Marks.Seed + 58) + 0.26f * Lumps(Place, 430.0f, Marks.Seed + 60);
			const float Strays = Lumps(Place, 380.0f, Marks.Seed + 59) + 0.45f * Lumps(Place, 120.0f, Marks.Seed + 61);
			float Trodden = Near < FarFromAnyWay ? Soft(Near + 110.0f * Strays, FarFromAnyWay - 60.0f, 110.0f) * Soft(Near, FarFromAnyWay, FarFromAnyWay - 90.0f) : 0.0f;
			for (const FCataclysmFieldMarks::FWorn& Each : Marks.Worn)
			{
				const float Far = FVector2f::Distance(Each.At, Place) + 130.0f * Strays;
				Trodden = FMath::Max(Trodden, Soft(Far, Each.RadiusCm - 20.0f, Each.RadiusCm - 320.0f));
			}
			for (const FCataclysmFieldMarks::FStood& Each : Marks.Stood)
			{
				const FVector2f Off(FMath::Abs(Place.X - Each.At.X) - Each.Half.X, FMath::Abs(Place.Y - Each.At.Y) - Each.Half.Y);
				Trodden = FMath::Max(Trodden, Soft(FVector2f(FMath::Max(Off.X, 0.0f), FMath::Max(Off.Y, 0.0f)).Size() + FMath::Min(0.0f, FMath::Max(Off.X, Off.Y)) + 90.0f * Strays, 190.0f, -90.0f));
			}
			float Height = PointOf(Place.X, Place.Y, nullptr, false).Z, Bank = 0.0f, Dug = 0.0f;
			const float Uncut = Height;
			for (const FCataclysmFieldMarks::FTrench& Each : Marks.Trenches)
			{
				const float Behind = Place.X - Each.At;
				if (Behind > -BandBeforeCm && Behind < BandBehindCm)
				{
					const float Open = OpenAt(Each, Place.Y, 22.0f), Heaped = HeapedAt(Each, Place.Y);
					const float There = HeightAt(Place);
					Bank = Soft(There, 7.0f, 24.0f) * Heaped * (Behind > 200.0f ? 1.0f : 0.0f);
					Dug = Open * Soft(Behind, -14.0f, 6.0f) * Soft(Behind, 425.0f, 385.0f);
					Height = FMath::Lerp(Height, There, Dug);
				}
				// UP THE FRONT OF THE BANK its picture climbs with it, and comes back to the ground's far behind it.
				// Eight centimetres and more also say that the ground falls into a trench here, and not into a crater.
				Raised[Index] = FMath::Max3(Raised[Index], 8.0f * Dug, 46.0f * HeapedAt(Each, Place.Y) * Soft(Behind, 258.0f, 322.0f) * Soft(Behind, 720.0f, 330.0f));
				// ALONG ITS BRIM and behind its bank everybody went.
				if (Place.Y > Each.From && Place.Y < Each.To)
				{
					Trodden = FMath::Max(Trodden, Behind < 0.0f ? Soft(-Behind + 90.0f * Strays, 370.0f, 90.0f) : Soft(Behind + 90.0f * Strays, 760.0f, 480.0f) * Soft(Behind, 380.0f, 440.0f));
				}
			}
			float Inside = 0.0f, Thrown = 0.0f, Surface = 0.0f;
			Crater(Place, Inside, Thrown, Surface);
			Bank = FMath::Max(Bank, Soft(HeapedUp(Place), 5.0f, 22.0f));
			// WATER GATHERS IN LOW PLACES, which the floor names; where many pass, the ground is pressed a little lower.
			float Level = -10.4f + 1.5f * Lumps(Place, 420.0f, Marks.Seed + 51) + 0.8f * Soft(Near, 170.0f, 40.0f), Damp = 0.0f;
			for (const FCataclysmFieldMarks::FPool& Each : Marks.Pools)
			{
				// Its shore wanders, but never to four times its radius; and noise for every pool at every point would be most of the time.
				if (FVector2f::DistSquared(Each.At, Place) > 16.0f * Each.RadiusCm * Each.RadiusCm)
				{
					continue;
				}
				const float Far = FVector2f::Distance(Each.At, Place) / Each.RadiusCm * (1.0f + 0.35f * Lumps(Place, 95.0f, Marks.Seed + 52) + 0.18f * Lumps(Place, 34.0f, Marks.Seed + 53));
				Level += Each.RiseCm * Soft(Far, 1.25f, 0.35f);
				Damp = FMath::Max(Damp, Soft(Far, 2.3f, 0.9f));
			}
			// FROM THE GROUND AS IT WAS before a trench was cut: taken from the cut itself, the trench's end walls would stand two metres under water.
			Level = Inside > 0.5f ? Surface - Height : Level - Uncut;
			Water[Index] = FMath::Clamp(FMath::Lerp(Level, DriestCm, FMath::Max(Dug, Bank)), DriestCm, DeepestCm);
			Wet[Index] = FMath::Clamp(0.20f - 0.46f * Rise + 0.30f * Lumps(Place, 430.0f, Marks.Seed + 54) + 0.14f * Soft(Near, 200.0f, 60.0f) + 0.55f * Damp + 0.35f * Filled[Index] + 0.5f * Inside - 0.5f * Bank, 0.0f, 1.0f);
			Fresh[Index] = FMath::Clamp(FMath::Max(Bank, 0.95f * Thrown), 0.0f, 1.0f);
			for (const FCataclysmFieldMarks::FBurnt& Each : Marks.Burnt)
			{
				if (FVector2f::DistSquared(Each.At, Place) > 4.5f * Each.RadiusCm * Each.RadiusCm)
				{
					continue;
				}
				Burnt[Index] = FMath::Max(Burnt[Index], FMath::Clamp(1.15f - FVector2f::Distance(Each.At, Place) / Each.RadiusCm + 0.45f * Lumps(Place, 110.0f, Marks.Seed + 55) + 0.2f * Lumps(Place, 36.0f, Marks.Seed + 56), 0.0f, 1.0f));
			}
			Firm[Index] = FMath::Clamp(1.0f - 1.1f * Fresh[Index], 0.0f, 1.0f) * (1.0f - Dug) * (1.0f - Inside);
			const float Dried = Soft(Rise, -0.10f, 0.24f) * (1.0f - Soft(Wet[Index], 0.45f, 0.80f)) * (1.0f - Inside);
			Smooth[Index] = (1.0f - Trodden) * (0.5f + 0.5f * Dried);
			Wet[Index] = FMath::Clamp(Wet[Index] - 0.20f * Dried * (1.0f - Trodden), 0.0f, 1.0f);
		}
	});
}

void FCataclysmFieldSoil::LaySteps()
{
	using namespace CataclysmFieldSoil;
	Steps.SetNum(PrintsWide * PrintsDeep * PrintLays);
	FRandomStream Dice(Marks.Seed * 7919 + 101);
	/** How long ago somebody stepped there, as the picture of the prints has them. */
	enum EAge : int32 { Fresh_, Squeezed, HalfFilled, Dent };
	/** One print: `Angle` from the right of the screen toward its top, into the first lay that has room. The older, the deeper under the others. */
	const auto Put = [&](const FVector2f& At, float Angle, float Deep_, bool bLeft, EAge Age)
	{
		const int32 X = FMath::FloorToInt32(At.X / PrintCm), Y = FMath::FloorToInt32(At.Y / PrintCm);
		if (X < 0 || Y < 0 || X >= PrintsWide || Y >= PrintsDeep)
		{
			return;
		}
		const int32 Way = ((FMath::RoundToInt32(Angle / UE_TWO_PI * 16.0f) % 16) + 16) % 16;
		constexpr int32 Lays[4][PrintLays] = {{2, 3, 1, 0}, {3, 2, 1, 0}, {1, 2, 0, 3}, {0, 1, 2, 3}};
		for (const int32 Lay : Lays[Age])
		{
			FPrint& Print = Steps[PrintAt(X, Y, Lay)];
			if (Print.Deep <= 0.0f)
			{
				Print = {At.Y / PrintCm - static_cast<float>(Y), At.X / PrintCm - static_cast<float>(X), static_cast<uint8>(Way + (bLeft ? 16 : 0) + 32 * Age), Deep_};
				return;
			}
		}
	};
	const auto Spread = [&Dice](float By)
	{
		// The sum of three throws is near enough to a bell.
		return By * 1.15f * (Dice.FRandRange(-1.0f, 1.0f) + Dice.FRandRange(-1.0f, 1.0f) + Dice.FRandRange(-1.0f, 1.0f)) * 0.87f;
	};
	for (const FCataclysmFieldMarks::FWalk& Walk : Marks.Walks)
	{
		for (int32 Person = 0; Person < Walk.People; ++Person)
		{
			const FVector2f Aside(Spread(Walk.SpreadCm), Spread(Walk.SpreadCm));
			TArray<FVector2f> Own;
			for (const FVector2f& Point : Walk.Points)
			{
				Own.Add(Point + Aside + FVector2f(Spread(0.35f * Walk.SpreadCm), Spread(0.35f * Walk.SpreadCm)));
			}
			// OLD TRACKS have slumped and are hardly seen: every third.
			const bool bOld = Walk.People > 1 && Dice.FRand() < 0.34f, bBack = Dice.FRand() < Walk.Back;
			const TArray<FVector2f> Line = SmoothLine(Own, 72.0f);
			for (int32 Step = 0; Step < Line.Num(); ++Step)
			{
				const FVector2f Way = (Line[FMath::Min(Step + 1, Line.Num() - 1)] - Line[FMath::Max(Step - 1, 0)]).GetSafeNormal() * (bBack ? -1.0f : 1.0f);
				const bool bLeft = (Step % 2) == 1;
				const float Side = bLeft ? -1.0f : 1.0f;
				const FVector2f At = Line[Step] + FVector2f(-Way.Y, Way.X) * (Side * Dice.FRandRange(7.0f, 12.0f)) + FVector2f(Spread(4.0f), Spread(4.0f));
				Put(At, FMath::Atan2(Way.X, Way.Y) - Side * 0.14f + Spread(0.13f), Dice.FRandRange(0.6f, 1.0f), bLeft, bOld ? HalfFilled : Dice.FRand() < 0.3f ? Squeezed : Fresh_);
			}
		}
	}
	// WHERE A SQUAD STOOD: close, all turned one way, shuffled on the spot.
	for (const FCataclysmFieldMarks::FStood& Each : Marks.Stood)
	{
		for (int32 Step = 0; Step < Each.Steps; ++Step)
		{
			const FVector2f At = Each.At + FVector2f(Spread(0.55f * Each.Half.X), Spread(0.55f * Each.Half.Y));
			const float Turned = UE_HALF_PI - FMath::DegreesToRadians(Each.Degrees) + Spread(0.8f), Deep_ = Dice.FRandRange(0.5f, 1.0f);
			const bool bLeft = Dice.FRand() < 0.5f;
			Put(At, Turned, Deep_, bLeft, static_cast<EAge>(Dice.RandRange(Fresh_, HalfFilled)));
		}
	}
	// THOUSANDS WENT HERE before them, every way and over one another: 15 to 20 prints on a square metre where many pass, a few old ones elsewhere.
	// IN ROWS OF SQUARES, each with its own dice: a print asks and changes its own square only, so the rows can be made at once.
	const int32 Thrown = FMath::RoundToInt32(Marks.Size.X * PrintCm / 330.0f);
	ParallelFor(PrintsDeep, [&](int32 Row)
	{
	FRandomStream Own(Marks.Seed * 7919 + 1009 * Row + 211);
	for (int32 Step = 0; Step < Thrown; ++Step)
	{
		const float Right = (static_cast<float>(Row) + 0.999f * Own.FRand()) * PrintCm;
		const FVector2f At(Own.FRandRange(0.0f, Marks.Size.X), Right);
		const int32 Point = IndexOf(FMath::Clamp(FMath::RoundToInt32(At.X / StepCm), 0, Wide - 1), FMath::Clamp(FMath::RoundToInt32(At.Y / StepCm), 0, Deep - 1));
		const float Busy = FMath::Lerp(FMath::Clamp(0.09f + 0.14f * Lumps(At, 260.0f, Marks.Seed + 71), 0.01f, 0.28f), FMath::Clamp(0.60f + 0.35f * Lumps(At, 170.0f, Marks.Seed + 72), 0.32f, 0.95f), FMath::Clamp(1.0f - 2.2f * Smooth[Point], 0.0f, 1.0f));
		const float Turned = Own.FRandRange(0.0f, UE_TWO_PI), Deep_ = Own.FRandRange(0.55f, 1.0f), Age = Own.FRand();
		const bool bLeft = Own.FRand() < 0.5f, bBusy = Smooth[Point] < 0.23f;
		if (Own.FRand() < Busy)
		{
			Put(At, Turned, Deep_, bLeft, Age < 0.45f ? Dent : Age < 0.78f || !bBusy ? HalfFilled : Age < 0.90f ? Squeezed : Fresh_);
		}
	}
	});
}

void FCataclysmFieldSoil::Lay(FSheet& Sheet, const FPatch& Patch) const
{
	using namespace CataclysmFieldSoil;
	const TArray<float>& Rows = Patch.Rows;
	const TArray<float>& Columns = Patch.Columns;
	const FCataclysmFieldMarks::FTrench* const Trench = Patch.Trench;
	const int32 First = Sheet.Points.Num(), RowCount = Rows.Num(), ColumnCount = Columns.Num();
	const auto Point = [&](int32 Row, int32 Column) { return PointOf(Rows[Row], Columns[Column], Trench, true); };
	for (int32 Row = 0; Row < RowCount; ++Row)
	{
		for (int32 Column = 0; Column < ColumnCount; ++Column)
		{
			FVector3f At = Point(Row, Column);
			// WHERE SMALL SQUARES MEET LARGE ONES the points between lie on the large one's side, or one would look through between them.
			if (Patch.bFine && (Row == 0 || Row == RowCount - 1) && Column % FineInASquare != 0)
			{
				const int32 Before = Column - Column % FineInASquare, Behind = FMath::Min(Before + FineInASquare, ColumnCount - 1);
				At = FMath::Lerp(Point(Row, Before), Point(Row, Behind), static_cast<float>(Column % FineInASquare) / static_cast<float>(Behind - Before));
			}
			if (Patch.bFineRows && (Column == 0 || Column == ColumnCount - 1) && Row % FineInASquare != 0)
			{
				const int32 Before = Row - Row % FineInASquare, Behind = FMath::Min(Before + FineInASquare, RowCount - 1);
				At = FMath::Lerp(Point(Before, Column), Point(Behind, Column), static_cast<float>(Row % FineInASquare) / static_cast<float>(Behind - Before));
			}
			if (Trench && ((Patch.bMeetsLeft && Column == 0) || (Patch.bMeetsRight && Column == ColumnCount - 1)))
			{
				// NO TRENCH ANY MORE AT THIS COLUMN, and large squares beside it: its points lie on their sides.
				const float From = Trench->At - BandBeforeCm, Square = FMath::Clamp(FMath::FloorToFloat((At.X - From) / SquareCm), 0.0f, (BandBeforeCm + BandBehindCm) / SquareCm - 1.0f);
				const FVector3f Before = PointOf(From + Square * SquareCm, Columns[Column], nullptr, true), Behind = PointOf(From + (Square + 1.0f) * SquareCm, Columns[Column], nullptr, true);
				At = FMath::Lerp(Before, Behind, FMath::Clamp((At.X - Before.X) / SquareCm, 0.0f, 1.0f));
			}
			constexpr float Near = 2.5f;
			const FVector3f Up = PointOf(Rows[Row] + Near, Columns[Column], Trench, true) - PointOf(Rows[Row] - Near, Columns[Column], Trench, true);
			const FVector3f Right = PointOf(Rows[Row], Columns[Column] + Near, Trench, true) - PointOf(Rows[Row], Columns[Column] - Near, Trench, true);
			Sheet.Points.Add(At);
			Sheet.Normals.Add(FVector3f::CrossProduct(Up, Right).GetSafeNormal());
		}
	}
	for (int32 Row = 0; Row + 1 < RowCount; ++Row)
	{
		for (int32 Column = 0; Column + 1 < ColumnCount; ++Column)
		{
			const FVector2f Middle((Rows[Row] + Rows[Row + 1]) / 2.0f, (Columns[Column] + Columns[Column + 1]) / 2.0f);
			if (Patch.Without.FindByPredicate([&Middle](const FBox2f& Hole) { return Hole.IsInside(Middle); }))
			{
				continue;
			}
			const int32 A = First + Column + Row * ColumnCount, B = A + 1, C = B + ColumnCount, D = A + ColumnCount;
			// ACROSS THE SHORTER WAY, so that a brim that wanders is not broken into teeth.
			if (FVector3f::DistSquared(Sheet.Points[A], Sheet.Points[C]) <= FVector3f::DistSquared(Sheet.Points[B], Sheet.Points[D]))
			{
				Sheet.Corners.Append({A, B, C, A, C, D});
			}
			else
			{
				Sheet.Corners.Append({A, B, D, B, C, D});
			}
		}
	}
}

void FCataclysmFieldSoil::MakeSheets(TArray<FSheet>& Sheets) const
{
	using namespace CataclysmFieldSoil;
	constexpr float Part = 1600.0f;
	struct FTask
	{
		TArray<FPatch> Patches;
		bool bCastsShadow = true;
	};
	TArray<FTask> Tasks;
	const auto Line = [](float From, float To, float Apart)
	{
		TArray<float> Made;
		const int32 Parts = FMath::Max(1, FMath::RoundToInt32((To - From) / Apart));
		for (int32 Point = 0; Point <= Parts; ++Point)
		{
			Made.Add(From + (To - From) * static_cast<float>(Point) / static_cast<float>(Parts));
		}
		return Made;
	};
	// THE CRATERS' AND BANKS' own squares, on the lines of the large ones.
	TArray<FBox2f> Holes;
	for (const FCataclysmFieldMarks::FCrater& Each : Marks.Craters)
	{
		const auto Down = [](float At) { return SquareCm * FMath::FloorToFloat(At / SquareCm); };
		const float Reach = 1.85f * Each.RadiusCm;
		FBox2f Hole(FVector2f(FMath::Max(0.0f, Down(Each.At.X - Reach)), FMath::Max(0.0f, Down(Each.At.Y - Reach))),
					FVector2f(FMath::Min(Marks.Size.X, Down(Each.At.X + Reach) + SquareCm), FMath::Min(Marks.Size.Y, Down(Each.At.Y + Reach) + SquareCm)));
		for (const FCataclysmFieldMarks::FTrench& Trench : Marks.Trenches)
		{
			if (Each.At.X < Trench.At)
			{
				Hole.Max.X = FMath::Min(Hole.Max.X, Trench.At - BandBeforeCm);
			}
			else
			{
				Hole.Min.X = FMath::Max(Hole.Min.X, Trench.At + BandBehindCm);
			}
		}
		Hole.Max.X = FMath::Min(Hole.Max.X, Marks.FallsAt);
		Holes.Add(Hole);
	}
	const auto AddBank = [&](const FVector2f& Low, const FVector2f& High)
	{
		FBox2f Hole(Low, High);
		const float Middle = 0.5f * (Low.X + High.X);
		for (const FCataclysmFieldMarks::FTrench& Trench : Marks.Trenches)
		{
			if (Middle < Trench.At)
			{
				Hole.Max.X = FMath::Min(Hole.Max.X, Trench.At - BandBeforeCm);
			}
			else
			{
				Hole.Min.X = FMath::Max(Hole.Min.X, Trench.At + BandBehindCm);
			}
		}
		Holes.Add(Hole);
	};
	for (const FCataclysmFieldMarks::FRing& Each : Marks.Rings)
	{
		AddBank(Each.At - FVector2f(Each.HalfCm, Each.HalfCm), Each.At + FVector2f(Each.HalfCm, Each.HalfCm));
	}
	for (const FCataclysmFieldMarks::FBank& Each : Marks.Banks)
	{
		AddBank(Each.Low, Each.High);
	}
	for (const FBox2f& Hole : Holes)
	{
		FPatch Patch;
		Patch.Rows = Line(Hole.Min.X, Hole.Max.X, StepCm);
		Patch.Columns = Line(Hole.Min.Y, Hole.Max.Y, StepCm);
		Patch.bFine = Patch.bFineRows = true;
		Tasks.AddDefaulted_GetRef().Patches.Add(Patch);
	}
	// THE EDGE OF THE BROW in small squares: in large ones it would be a row of straight pieces a metre long.
	for (float Right = 0.0f; Marks.FallsAt + BrowCm < Marks.Size.X && Right < Marks.Size.Y; Right += Part)
	{
		const FBox2f Hole(FVector2f(Marks.FallsAt, Right), FVector2f(Marks.FallsAt + BrowCm, FMath::Min(Right + Part, Marks.Size.Y)));
		Holes.Add(Hole);
		FPatch Patch;
		Patch.Rows = Line(Hole.Min.X, Hole.Max.X, StepCm);
		Patch.Columns = Line(Hole.Min.Y, Hole.Max.Y, StepCm);
		Patch.bFine = Patch.bFineRows = true;
		FTask& Task = Tasks.AddDefaulted_GetRef();
		Task.Patches.Add(Patch);
		Task.bCastsShadow = false;
	}
	TArray<float> Bands;
	for (const FCataclysmFieldMarks::FTrench& Each : Marks.Trenches)
	{
		Bands.Add(Each.At);
	}
	Bands.Sort();
	for (float Right = 0.0f; Right < Marks.Size.Y; Right += Part)
	{
		const float RightEnd = FMath::Min(Right + Part, Marks.Size.Y);
		float Up = 0.0f;
		for (int32 Band = 0; Band <= Bands.Num(); ++Band)
		{
			const float UpEnd = Band < Bands.Num() ? Bands[Band] - BandBeforeCm : Marks.Size.X;
			for (float From = Up; From < UpEnd - 1.0f; From += Part)
			{
				FPatch Level;
				Level.Rows = Line(From, FMath::Min(From + Part, UpEnd), SquareCm);
				Level.Columns = Line(Right, RightEnd, SquareCm);
				const FBox2f Own(FVector2f(From, Right), FVector2f(FMath::Min(From + Part, UpEnd), RightEnd));
				for (const FBox2f& Hole : Holes)
				{
					if (Hole.Intersect(Own))
					{
						Level.Without.Add(Hole);
					}
				}
				FTask& Task = Tasks.AddDefaulted_GetRef();
				Task.Patches.Add(Level);
				Task.bCastsShadow = false;
			}
			if (Band < Bands.Num())
			{
				const FCataclysmFieldMarks::FTrench* const Its = Marks.Trenches.FindByPredicate([&](const FCataclysmFieldMarks::FTrench& One) { return FMath::IsNearlyEqual(One.At, Bands[Band]); });
				// FINE ONLY WHERE THERE IS A TRENCH: large squares past its ends and over the ways that are filled up.
				FTask& Task = Tasks.AddDefaulted_GetRef();
				TArray<FVector2f> Level = Its->Filled;
				Level.Add(FVector2f(0.0f, Its->From));
				Level.Add(FVector2f(Its->To, Marks.Size.Y));
				float Here = Right;
				while (Here < RightEnd - 1.0f)
				{
					const FVector2f* const Over = Level.FindByPredicate([Here](const FVector2f& One) { return Here > One.X - 1.0f && Here < One.Y - 1.0f; });
					float Next = Over ? FMath::Min(Over->Y, RightEnd) : RightEnd;
					bool bMeets = false;
					if (!Over)
					{
						for (const FVector2f& One : Level)
						{
							bMeets |= One.X > Here && One.X <= Next;
							Next = One.X > Here ? FMath::Min(Next, One.X) : Next;
						}
					}
					FPatch Patch;
					Patch.Columns = Line(Here, Next, Over ? SquareCm : StepCm);
					if (Over)
					{
						Patch.Rows = Line(Bands[Band] - BandBeforeCm, Bands[Band] + BandBehindCm, SquareCm);
					}
					else
					{
						Patch.Rows = Cut().Rows;
						Patch.Trench = Its;
						Patch.bFine = true;
						Patch.bMeetsRight = bMeets;
						Patch.bMeetsLeft = Level.ContainsByPredicate([Here](const FVector2f& One) { return FMath::Abs(One.Y - Here) < 1.0f; });
					}
					Task.Patches.Add(Patch);
					Here = Next;
				}
				Up = Bands[Band] + BandBehindCm;
			}
		}
	}
	const int32 First = Sheets.Num();
	Sheets.SetNum(First + Tasks.Num());
	ParallelFor(Tasks.Num(), [&](int32 Which)
	{
		Sheets[First + Which].bCastsShadow = Tasks[Which].bCastsShadow;
		for (const FPatch& Patch : Tasks[Which].Patches)
		{
			Lay(Sheets[First + Which], Patch);
		}
	});
}
