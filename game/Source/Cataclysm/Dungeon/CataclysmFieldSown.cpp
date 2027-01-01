// Copyright Stephen Dubois. All Rights Reserved.

#include "Dungeon/CataclysmFieldSown.h"

#include "Async/ParallelFor.h"
#include "Dungeon/CataclysmFieldSoil.h"
#include "Dungeon/CataclysmFieldStanding.h"
#include "Dungeon/CataclysmFieldTraces.h"
#include "Dungeon/CataclysmFloorPlan.h"
#include "Math/RandomStream.h"

namespace CataclysmFieldSown
{
	constexpr float CellCm = 400.0f;

	struct FOne
	{
		ECataclysmFieldSown Kind = ECataclysmFieldSown::Clod;
		int32 Form = 0;
		FTransform Place;
	};

	/** One chance from a place and a number: the same on every thread. */
	float Chance(int32 X, int32 Y, int32 What)
	{
		uint32 H = static_cast<uint32>(X) * 374761393u + static_cast<uint32>(Y) * 668265263u + static_cast<uint32>(What) * 2246822519u;
		H = (H ^ (H >> 13)) * 1274126177u;
		H = (H ^ (H >> 15)) * 2654435761u;
		return static_cast<float>((H ^ (H >> 16)) & 0xFFFFFFu) / 16777216.0f;
	}

	float Cloud(const FVector2f& At, float Size, int32 Seed)
	{
		return FMath::PerlinNoise2D(FVector2D(At.X / Size + 0.37 * (Seed % 251), At.Y / Size + 0.53 * (Seed % 241)));
	}

	float Share(float Value)
	{
		return FMath::Clamp(Value, 0.0f, 1.0f);
	}

	class FSower
	{
	public:
		FSower(const FCataclysmFieldSoil& InSoil, const FCataclysmFieldMarks& InMarks, const FCataclysmFloorPlan& InPlan, const FCataclysmFieldStanding& InStanding)
			: Soil(InSoil), Marks(InMarks), Plan(InPlan), Standing(InStanding)
		{
		}

		/** What comes from the ground itself: lumps of what was dug, grass where it has stayed in peace, a few stones in the crust. */
		void SowARow(int32 Y, TArray<FOne>& Row) const
		{
			for (int32 X = 1; X + 1 < Soil.Wide; ++X)
			{
				const int32 Index = Soil.IndexOf(X, Y);
				const auto Luck = [&](int32 What) { return Chance(X, Y, What + 1000 * (Marks.Seed & 0xFFFF)); };
				const float First = Luck(1), Fresh = Soil.Fresh[Index], Kind = Soil.Smooth[Index];
				// MOST PLACES HOLD NOTHING, and those are not looked at any farther.
				if (First > 0.95f || Soil.Water[Index] > -1.5f)
				{
					continue;
				}
				const FVector2f At = Soil.PlaceOf(X, Y) + FVector2f(Luck(2) - 0.5f, Luck(3) - 0.5f) * FCataclysmFieldSoil::StepCm;
				const float Trench = AtATrench(At);
				if (Trench < 0.0f)
				{
					continue;
				}
				const float Turn = 360.0f * Luck(4), Dug = FMath::Max(Trench * Trench, Fresh * Fresh);
				// A POINT IS A SIXTH OF A METRE: one in 36 is one for a square metre.
				if (Dug > 0.02f && First < 0.95f * Dug * FMath::Max(0.18f, Share(0.62f + 0.9f * Cloud(At, 120.0f, Marks.Seed + 5) + 0.6f * Cloud(At, 43.0f, Marks.Seed + 6))))
				{
					// FEW ARE LARGE, and those lie near to where they were dug.
					const float Size = FMath::Max(0.5f, (0.5f + 1.0f * FMath::Pow(Luck(5), 1.5f)) * FMath::Lerp(0.66f, 1.0f, Dug)), Flat = 0.75f + 0.45f * Luck(6);
					const int32 Form = Size > 1.0f ? FMath::FloorToInt32(Luck(7) * FCataclysmFieldSown::FineClods) : FCataclysmFieldSown::FineClods + FMath::FloorToInt32(Luck(7) * (FCataclysmFieldSown::Forms - FCataclysmFieldSown::FineClods));
					Put(Row, ECataclysmFieldSown::Clod, Form, At, 1.7f * Size, 4.4f * Size, FRotator(40.0 * Luck(8) - 20.0, Turn, 40.0 * Luck(9) - 20.0), FVector3f(Size, Size * (0.85f + 0.15f * Luck(10)), FMath::Min(Size * Flat, 1.05f * Size)));
					continue;
				}
				if (Dug > 0.05f || Soil.Burnt[Index] > 0.2f || Kind < 0.25f || Standing.IsBlocked(CellOf(At)))
				{
					continue;
				}
				if (First < 0.11f)
				{
					// IN CLUMPS, and most of the field has none.
					const float Green = Share(2.6f * Cloud(At, 310.0f, Marks.Seed + 7) - 0.62f) * Share(0.5f + 1.2f * Cloud(At, 70.0f, Marks.Seed + 8));
					if (First < 0.11f * Share((Kind - 0.25f) / 0.25f) * Green)
					{
						const float Size = 0.6f + 0.42f * Luck(11), Broad = Size * (1.0f + 0.5f * Luck(12));
						Put(Row, ECataclysmFieldSown::Tuft, FormOf(Luck(13)), At, -0.5f, 19.5f * Size, FRotator(0.0, Turn, 0.0), FVector3f(Broad, Broad, Size));
						continue;
					}
				}
				if (Kind > 0.6f && Luck(14) < 0.13f * Share((Kind - 0.6f) / 0.3f) * Share(3.0f * Cloud(At, 150.0f, Marks.Seed + 9) - 0.7f))
				{
					const float Size = 0.24f + 0.6f * FMath::Square(Luck(15));
					Put(Row, ECataclysmFieldSown::Stone, FormOf(Luck(16)), At, 1.5f * Size, 7.5f * Size, FRotator(24.0 * Luck(17) - 12.0, Turn, 24.0 * Luck(18) - 12.0), FVector3f(Size));
				}
			}
		}

		/** What people brought and broke, beside what it belongs to. */
		void HeapUp(TArray<FOne>& Into, TArray<FVector2f>& Middles) const
		{
			FRandomStream Luck(Marks.Seed + 7411);
			const auto AtTheFootOf = [&Luck](const FIntRect& Cells)
			{
				const FVector2f Low = FVector2f(static_cast<float>(Cells.Min.X), static_cast<float>(Cells.Min.Y)) * CellCm + FVector2f(FCataclysmFieldTraces::BeyondCm, FCataclysmFieldTraces::BeyondCm);
				const FVector2f High = FVector2f(static_cast<float>(Cells.Max.X), static_cast<float>(Cells.Max.Y)) * CellCm + FVector2f(FCataclysmFieldTraces::BeyondCm, FCataclysmFieldTraces::BeyondCm);
				// MOSTLY ON THE SIDE THE CAMERA SEES.
				const float Side = Luck.FRand(), X = FMath::Lerp(Low.X, High.X, Luck.FRand()), Y = FMath::Lerp(Low.Y, High.Y, Luck.FRand());
				return Side < 0.5f ? FVector2f(Low.X - 70.0f, Y) : Side < 0.75f ? FVector2f(X, Low.Y - 70.0f) : FVector2f(X, High.Y + 70.0f);
			};
			for (const FCataclysmFieldPlaced& Group : Standing.Groups)
			{
				switch (Group.Kind)
				{
				case ECataclysmFieldGroup::Camp:
				case ECataclysmFieldGroup::Stores:
				case ECataclysmFieldGroup::FallenCart:
					Heap(ECataclysmFieldSown::Straw, AtTheFootOf(Group.Cells), 46, Luck, Into, Middles);
					break;
				case ECataclysmFieldGroup::Stones:
					Heap(ECataclysmFieldSown::Stone, AtTheFootOf(Group.Cells), 40, Luck, Into, Middles);
					break;
				case ECataclysmFieldGroup::Wreck:
				case ECataclysmFieldGroup::FallenEngine:
					Heap(ECataclysmFieldSown::Splinter, AtTheFootOf(Group.Cells), 44, Luck, Into, Middles);
					break;
				case ECataclysmFieldGroup::Standard:
				case ECataclysmFieldGroup::FallenStandard:
				case ECataclysmFieldGroup::Shields:
					Heap(ECataclysmFieldSown::Arrow, AtTheFootOf(Group.Cells), 16, Luck, Into, Middles);
					break;
				default:
					break;
				}
			}
			for (const FIntRect& Tent : Plan.Field.Tents)
			{
				Heap(ECataclysmFieldSown::Straw, AtTheFootOf(Tent), 50, Luck, Into, Middles);
			}
			for (const FCataclysmFieldMarks::FBurnt& Each : Marks.Burnt)
			{
				Heap(ECataclysmFieldSown::Splinter, Each.At, 30, Luck, Into, Middles);
			}
			for (const FCataclysmFieldMarks::FStood& Each : Marks.Stood)
			{
				const float Right = Luck.FRand(), Up = Luck.FRand();
				Heap(ECataclysmFieldSown::Arrow, Each.At + FVector2f((Up - 0.5f) * 2.0f * Each.Half.X, (Right - 0.5f) * 2.0f * Each.Half.Y), 9 + Luck.RandRange(0, 8), Luck, Into, Middles);
			}
		}

	private:
		static int32 FormOf(float Luck)
		{
			return FMath::Min(FCataclysmFieldSown::Forms - 1, FMath::FloorToInt32(Luck * FCataclysmFieldSown::Forms));
		}

		static FIntPoint CellOf(const FVector2f& At)
		{
			return FIntPoint(FMath::FloorToInt32((At.X - FCataclysmFieldTraces::BeyondCm) / CellCm), FMath::FloorToInt32((At.Y - FCataclysmFieldTraces::BeyondCm) / CellCm));
		}

		/** Whether a body may stand there. */
		bool IsWalked(const FVector2f& At) const { return Plan.IsFloor(CellOf(At)) && !Standing.IsBlocked(CellOf(At)); }

		/** NOTHING IS SOWN UNDER A GROUP, whether it stands or lies: a blade would grow through it. A crater full of water is the ground's own, and what was thrown out of it lies round it. */
		bool IsUnderAGroup(const FVector2f& At) const
		{
			const FIntPoint Cell = CellOf(At);
			return Standing.Groups.ContainsByPredicate([&Cell](const FCataclysmFieldPlaced& Each) { return Each.Kind != ECataclysmFieldGroup::FullCrater && Each.Cells.Contains(Cell); });
		}

		/** 1 at a trench's brim, less before it and on its bank, 0 away from it; below 0 where nothing may lie: in it, on its boards and bridges, and where it is filled. */
		float AtATrench(const FVector2f& At) const
		{
			for (const FCataclysmFieldMarks::FTrench& Each : Marks.Trenches)
			{
				const float Behind = At.X - Each.At;
				if (Behind < -110.0f || Behind > 430.0f || At.Y < Each.From || At.Y > Each.To)
				{
					continue;
				}
				const auto HasIt = [&At](const FVector2f& Way) { return At.Y > Way.X - 20.0f && At.Y < Way.Y + 20.0f; };
				if (Each.Filled.ContainsByPredicate(HasIt) || Each.Boarded.ContainsByPredicate(HasIt))
				{
					return -1.0f;
				}
				if (Behind <= 0.0f)
				{
					return Behind > -9.0f ? -1.0f : Share(1.0f + (Behind + 9.0f) / 100.0f);
				}
				return Behind < 332.0f ? -1.0f : 0.5f;
			}
			return 0.0f;
		}

		/**
		 * Sets one down, its middle `Middle` over the ground and its highest point `High` over its middle. ON WALKED GROUND its top stays under the limit: it sinks in by
		 * up to a half of itself, and is left out where that is not enough.
		 */
		void Put(TArray<FOne>& Into, ECataclysmFieldSown Kind, int32 Form, const FVector2f& At, float Middle, float High, const FRotator& Turn, const FVector3f& Size) const
		{
			const float Ground = Soil.HeightAt(At);
			if (Ground < -12.0f || IsUnderAGroup(At))
			{
				return;
			}
			float Lies = Ground + Middle;
			if (IsWalked(At))
			{
				const float Over = Lies + High - (FCataclysmFieldSown::HighestCm - 0.5f);
				if (Over > 0.5f * High)
				{
					return;
				}
				Lies -= FMath::Max(Over, 0.0f);
			}
			Into.Add({Kind, Form, FTransform(Turn, FVector(At.X, At.Y, Lies), FVector(Size.X, Size.Y, Size.Z))});
		}

		/** So many of a kind round one place, the most of them in its middle. */
		void Heap(ECataclysmFieldSown Kind, const FVector2f& Middle, int32 Many, FRandomStream& Luck, TArray<FOne>& Into, TArray<FVector2f>& Middles) const
		{
			Middles.Add(Middle);
			// THEY CAME FROM ONE SIDE, so most lie much the same way.
			const float Mostly = 360.0f * Luck.FRand(), Long = 0.55f + 0.45f * Luck.FRand();
			const FVector2f Ahead(FMath::Cos(FMath::DegreesToRadians(Mostly)), FMath::Sin(FMath::DegreesToRadians(Mostly)));
			for (int32 Each = 0; Each < Many; ++Each)
			{
				const float Round = 2.0f * PI * Luck.FRand(), Far = FCataclysmFieldSown::HeapCm * FMath::Pow(Luck.FRand(), 0.8f);
				const FVector2f At = Middle + Ahead * (Far * FMath::Cos(Round)) + FVector2f(-Ahead.Y, Ahead.X) * (Long * Far * FMath::Sin(Round));
				const float Aside = Luck.FRand() + Luck.FRand() - 1.0f, Turn = Mostly + 70.0f * Aside + (Luck.FRand() < 0.15f ? 180.0f : 0.0f);
				const int32 Form = FormOf(Luck.FRand());
				const float One = Luck.FRand(), Two = Luck.FRand(), Three = Luck.FRand();
				if (At.X < 0.0f || At.Y < 0.0f || At.X > Marks.Size.X || At.Y > Marks.Size.Y || AtATrench(At) < 0.0f || Soil.Water[PointAt(At)] > 1.5f)
				{
					continue;
				}
				switch (Kind)
				{
				case ECataclysmFieldSown::Straw:
					Put(Into, Kind, Form, At, 0.3f, 2.5f, FRotator(0.0, 360.0 * One, 0.0), FVector3f(0.75f + 0.6f * Two, 0.75f + 0.6f * Three, 1.0f));
					break;
				case ECataclysmFieldSown::Arrow:
					if (One < 0.35f)
					{
						// IT STICKS IN THE MUD, flat enough to stay under the limit: 76 cm at 9 to 15 degrees. Its point is at -X, so its other end rises.
						Put(Into, Kind, Form, At, 7.5f, 11.5f, FRotator(9.0 + 6.0 * Two, Turn, 360.0 * Three), FVector3f(1.0f));
					}
					else
					{
						Put(Into, Kind, Form, At, 1.0f, 3.5f, FRotator(2.0 * Two - 1.0, Turn, 360.0 * Three), FVector3f(1.0f));
					}
					break;
				case ECataclysmFieldSown::Splinter:
				{
					const float Size = 0.35f + 0.9f * One * One;
					Put(Into, Kind, Form, At, 1.2f, 3.0f + 5.0f * Size, FRotator(10.0 * Two - 5.0, Turn, 50.0 * Three - 25.0), FVector3f(Size, 0.7f + 0.5f * Two, 0.8f + 0.4f * Three));
					break;
				}
				default:
				{
					const float Size = 0.25f + 0.75f * One * One;
					Put(Into, Kind, Form, At, 1.5f * Size, 7.5f * Size, FRotator(24.0 * Two - 12.0, Turn, 24.0 * Three - 12.0), FVector3f(Size));
				}
				}
			}
		}

		int32 PointAt(const FVector2f& At) const
		{
			return Soil.IndexOf(FMath::Clamp(FMath::RoundToInt32(At.X / FCataclysmFieldSoil::StepCm), 0, Soil.Wide - 1), FMath::Clamp(FMath::RoundToInt32(At.Y / FCataclysmFieldSoil::StepCm), 0, Soil.Deep - 1));
		}

		const FCataclysmFieldSoil& Soil;
		const FCataclysmFieldMarks& Marks;
		const FCataclysmFloorPlan& Plan;
		const FCataclysmFieldStanding& Standing;
	};
}

int32 FCataclysmFieldSown::CountOf(ECataclysmFieldSown Kind) const
{
	int32 Sum = 0;
	for (const TArray<FTransform>& Form : Places[static_cast<int32>(Kind)])
	{
		Sum += Form.Num();
	}
	return Sum;
}

FCataclysmFieldSown FCataclysmFieldSown::Of(const FCataclysmFieldSoil& Soil, const FCataclysmFieldMarks& Marks, const FCataclysmFloorPlan& Plan, const FCataclysmFieldStanding& Standing)
{
	using namespace CataclysmFieldSown;
	FCataclysmFieldSown Made;
	for (TArray<TArray<FTransform>>& Kind : Made.Places)
	{
		Kind.SetNum(Forms);
	}
	const FSower Sower(Soil, Marks, Plan, Standing);
	// EACH ROW OF POINTS FOR ITSELF on several threads, and the rows put together in their order.
	TArray<TArray<FOne>> Rows;
	Rows.SetNum(Soil.Deep + 1);
	ParallelFor(Soil.Deep - 2, [&](int32 Y) { Sower.SowARow(Y + 1, Rows[Y + 1]); });
	Sower.HeapUp(Rows[Soil.Deep], Made.Heaps);
	for (const TArray<FOne>& Row : Rows)
	{
		for (const FOne& One : Row)
		{
			Made.Places[static_cast<int32>(One.Kind)][One.Form].Add(One.Place);
		}
	}
	return Made;
}
