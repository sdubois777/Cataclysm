// Copyright Stephen Dubois. All Rights Reserved.

#include "Dungeon/CataclysmTownSoil.h"

#include "Async/ParallelFor.h"
#include "Cataclysm.h"
#include "Dungeon/CataclysmFloorPlan.h"
#include "Dungeon/CataclysmOpenGround.h"
#include "Dungeon/CataclysmTownShape.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "MaterialDomain.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "MeshDescription.h"
#include "PhysicsEngine/BodySetup.h"
#include "StaticMeshAttributes.h"
#include "StaticMeshResources.h"
#include "TextureResource.h"

namespace CataclysmTownSoil
{
	/** THE SIDES OF THE ROWS OF SETTS in the paving's picture, as `tools/models/void_ground.py` draws it: `tools/tests/test_void_town.py` compares them. */
	constexpr float RowSides[] = {0.000f, 12.902f, 27.100f, 40.719f, 51.715f, 63.069f, 77.154f, 87.104f, 100.940f, 114.660f, 126.813f,
									  138.181f, 149.431f, 160.569f, 172.613f, 184.941f, 197.502f, 212.168f, 225.868f, 238.755f, 253.390f, 264.340f,
									  275.027f, 287.869f, 298.002f, 308.096f, 320.473f, 332.618f, 346.911f, 359.832f, 372.205f, 384.496f, 395.599f,
									  405.579f, 416.420f, 429.640f, 440.520f, 452.204f, 462.146f, 476.024f, 486.684f, 497.883f, 512.000f};
	constexpr float PictureCm = 512.0f;

	/** How far from a border between two parts a place still says which the other one is. */
	constexpr float NextWithinCm = 50.0f;
	constexpr float FarInsideCm = 60.0f;

	/** The line is broken only so near to it: pieces of broken stone cost 27 looks each, and nothing farther in knows of them. */
	constexpr float BrokenWithinCm = 300.0f;

	uint32 Mixed(uint32 H)
	{
		H = (H ^ (H >> 13)) * 1274126177u;
		return H;
	}

	float Share(uint32 H)
	{
		return static_cast<float>((H ^ (H >> 16)) & 0xFFFFu) / 65535.0f;
	}

	/** `noise` of `tools/models/field.py` on the level: smooth, between -1 and 1, its lumps about `Size` wide. */
	float Noise(const FVector2f& At, float Size, int32 Seed)
	{
		const FVector2f Q(At.Y / Size, At.X / Size);
		const int32 I = FMath::FloorToInt32(Q.X), J = FMath::FloorToInt32(Q.Y);
		const auto Eased = [](float F) { return F * F * F * (F * (F * 6.0f - 15.0f) + 10.0f); };
		const float F = Eased(Q.X - I), G = Eased(Q.Y - J);
		const auto Value = [&](int32 X, int32 Y)
		{
			return Share(Mixed(static_cast<uint32>(X) * 374761393u + static_cast<uint32>(Y) * 668265263u + static_cast<uint32>(Seed) * 1274126177u)) * 2.0f - 1.0f;
		};
		return FMath::Lerp(FMath::Lerp(Value(I, J), Value(I + 1, J), F), FMath::Lerp(Value(I, J + 1), Value(I + 1, J + 1), F), G);
	}

	/** `shards` of the same file: how far the face of the broken piece at a place stands out, about -1 to 1. */
	float Shard(const FVector3f& At, float Size, int32 Seed)
	{
		const FVector3f Q = At / Size;
		const int32 Home[3] = {FMath::FloorToInt32(Q.X), FMath::FloorToInt32(Q.Y), FMath::FloorToInt32(Q.Z)};
		float Nearest = MAX_flt, Face = 0.0f;
		for (int32 Corner = 0; Corner < 27; ++Corner)
		{
			const int32 X = Home[0] + Corner % 3 - 1, Y = Home[1] + Corner / 3 % 3 - 1, Z = Home[2] + Corner / 9 - 1;
			uint32 H = static_cast<uint32>(X) * 374761393u + static_cast<uint32>(Y) * 668265263u + static_cast<uint32>(Z) * 2147483647u + static_cast<uint32>(Seed) * 1274126177u;
			float Luck[7];
			for (float& One : Luck)
			{
				H = Mixed(H) + 12345u;
				One = Share(H);
			}
			const FVector3f Gap = Q - FVector3f(X, Y, Z) - FVector3f(0.1f) - 0.8f * FVector3f(Luck[0], Luck[1], Luck[2]);
			const float Far = Gap.SizeSquared();
			if (Far < Nearest)
			{
				Nearest = Far;
				Face = (Luck[3] - 0.5f) * 1.1f + 2.0f * (Gap.X * (Luck[4] - 0.5f) + Gap.Y * (Luck[5] - 0.5f) + Gap.Z * (Luck[6] - 0.5f));
			}
		}
		return Face;
	}

	/** The script counts x to the right of the screen and y up it; the game's camera looks along +X. */
	FVector3f InTheScript(const FVector2f& At, float Z)
	{
		return FVector3f(At.Y, At.X, Z);
	}

	float Fit(float X, float A, float B)
	{
		const float T = FMath::Clamp((X - A) / (B - A), 0.0f, 1.0f);
		return T * T * (3.0f - 2.0f * T);
	}

	/** A town's cell as the ground has it: nothing, open, or with something upright on it. */
	uint8 GroundOf(ECataclysmTownCell Cell)
	{
		switch (Cell)
		{
		case ECataclysmTownCell::Depth:
			return FCataclysmTownLayout::Depth;
		case ECataclysmTownCell::Street:
		case ECataclysmTownCell::Ground:
			return FCataclysmTownLayout::Open;
		default:
			return FCataclysmTownLayout::Under;
		}
	}

	/** How far across a street's middle line a place lies. */
	float AcrossOf(const FCataclysmTownPart& Part, const FVector2f& Place)
	{
		const float Turn = FMath::DegreesToRadians(Part.TurnDegrees);
		return (Place - FVector2f(Part.At)) | FVector2f(FMath::Cos(Turn), FMath::Sin(Turn));
	}

	/** Takes the shapes nothing was put into out of the list, and counts the triangles of the others. */
	int64 Tidied(TArray<TUniquePtr<FMeshDescription>>& Made, TArray<TUniquePtr<FMeshDescription>>& Shapes)
	{
		int64 Triangles = 0;
		for (TUniquePtr<FMeshDescription>& One : Made)
		{
			if (One->Triangles().Num() > 0)
			{
				Triangles += One->Triangles().Num();
				Shapes.Add(MoveTemp(One));
			}
		}
		return Triangles;
	}

	/** How a street's stones may look, so that no two that meet are alike: how large, how light, how warm, how much is gone. */
	constexpr float StreetLooks[][4] = {{1.00f, 1.00f, 0.00f, 0.02f}, {1.42f, 0.84f, -0.25f, 0.10f}, {1.14f, 1.10f, 0.35f, -0.08f},
										{1.00f, 0.80f, 0.20f, 0.22f}, {1.28f, 1.04f, -0.35f, 0.00f}, {1.06f, 0.92f, 0.45f, 0.14f}};
}

FCataclysmTownLayout FCataclysmTownLayout::Of(const FCataclysmFloorPlan& Plan)
{
	using namespace CataclysmTownSoil;
	FCataclysmTownLayout Made;
	Made.Wide = Plan.Width;
	Made.Deep = Plan.Height;
	Made.Seed = Plan.Seed;
	const int32 Across = Made.Wide, Along = Made.Deep, Count = Across * Along;
	const FCataclysmTownPlan& Town = Plan.Town;
	Made.Cells.SetNumZeroed(Count);
	Made.PartOf.SetNumZeroed(Count);
	if (Town.Cells.Num() != Count)
	{
		return Made;
	}
	for (int32 Index = 0; Index < Count; ++Index)
	{
		Made.Cells[Index] = GroundOf(Town.Cells[Index]);
	}
	FRandomStream Luck(Plan.Seed + 4001);
	const auto Between = [&Luck](float Low, float High) { return Low + (High - Low) * Luck.FRand(); };
	const auto IsStreet = [&](int32 X, int32 Y) { return X >= 0 && Y >= 0 && X < Across && Y < Along && Town.Cells[X + Y * Across] == ECataclysmTownCell::Street; };

	// WHICH WAY A STREET RUNS at a cell: where more of it lies within six cells, in a strip of three. 1 along X, 2 along Y.
	TArray<uint8> Way;
	Way.SetNumZeroed(Count);
	for (int32 Index = 0; Index < Count; ++Index)
	{
		const int32 X = Index % Across, Y = Index / Across;
		if (!IsStreet(X, Y))
		{
			continue;
		}
		int32 More = 0;
		for (int32 Far = -6; Far <= 6; ++Far)
		{
			for (int32 Side = -1; Side <= 1; ++Side)
			{
				More += (IsStreet(X + Far, Y + Side) ? 1 : 0) - (IsStreet(X + Side, Y + Far) ? 1 : 0);
			}
		}
		Way[Index] = More >= 0 ? 1 : 2;
	}

	// EACH STREET IN ONE PIECE, and a new piece where it bends away from its own line: rows lie across a street, whichever way it goes.
	int32 Look = Luck.RandHelper(UE_ARRAY_COUNT(StreetLooks));
	TArray<uint8> Seen;
	Seen.SetNumZeroed(Count);
	for (int32 First = 0; First < Count; ++First)
	{
		if (Way[First] == 0 || Seen[First])
		{
			continue;
		}
		const bool bAlongX = Way[First] == 1;
		TArray<int32> Own;
		Own.Add(First);
		Seen[First] = 1;
		for (int32 At = 0; At < Own.Num(); ++At)
		{
			const int32 X = Own[At] % Across, Y = Own[At] / Across;
			const FIntPoint Beside[] = {{X - 1, Y}, {X + 1, Y}, {X, Y - 1}, {X, Y + 1}};
			for (const FIntPoint& Next : Beside)
			{
				const int32 Index = Next.X + Next.Y * Across;
				if (IsStreet(Next.X, Next.Y) && Way[Index] == Way[First] && !Seen[Index])
				{
					Seen[Index] = 1;
					Own.Add(Index);
				}
			}
		}
		if (Own.Num() < 9)
		{
			continue;
		}
		// Slices across it: how many cells, and the middle of them.
		const int32 Slices = bAlongX ? Across : Along;
		TArray<int32> Many;
		TArray<float> Middle;
		Many.SetNumZeroed(Slices);
		Middle.SetNumZeroed(Slices);
		for (const int32 Cell : Own)
		{
			const int32 Slice = bAlongX ? Cell % Across : Cell / Across;
			++Many[Slice];
			Middle[Slice] += (bAlongX ? Cell / Across : Cell % Across) + 0.5f;
		}
		Look = (Look + 1 + Luck.RandHelper(3)) % UE_ARRAY_COUNT(StreetLooks);
		const bool bKerbs = Luck.FRand() < 0.7f;
		const float KerbIn = Between(125.0f, 190.0f);
		TArray<int32> PieceOf;
		PieceOf.SetNumZeroed(Slices);
		float SumN = 0.0f, SumA = 0.0f, SumB = 0.0f, SumAA = 0.0f, SumAB = 0.0f, Cells = 0.0f;
		float Crossing = 0.0f, Slope = 0.0f;
		const auto Finish = [&]()
		{
			if (SumN <= 0.0f || Made.Parts.Num() >= 200)
			{
				return;
			}
			FCataclysmTownPart& Part = Made.Parts.AddDefaulted_GetRef();
			const float At = SumA / SumN, Off = Crossing + Slope * At;
			Part.At = bAlongX ? FVector2D(At, Off) * FCataclysmTownSoil::CellCm : FVector2D(Off, At) * FCataclysmTownSoil::CellCm;
			Part.TurnDegrees = bAlongX ? 90.0f + FMath::RadiansToDegrees(FMath::Atan2(Slope, 1.0f)) : -FMath::RadiansToDegrees(FMath::Atan2(Slope, 1.0f));
			Part.HalfWideCm = 0.5f * FCataclysmTownSoil::CellCm * Cells / SumN;
			Part.KerbCm = bKerbs && Part.HalfWideCm >= 500.0f ? Part.HalfWideCm - KerbIn : 0.0f;
			Part.Scale = StreetLooks[Look][0];
			Part.Tone = StreetLooks[Look][1];
			Part.Warm = StreetLooks[Look][2];
			Part.Bare = StreetLooks[Look][3];
		};
		for (int32 Slice = 0; Slice < Slices; ++Slice)
		{
			if (Many[Slice] == 0)
			{
				continue;
			}
			const float A = Slice + 0.5f, B = Middle[Slice] / Many[Slice];
			if (SumN >= 5.0f && FMath::Abs(B - Crossing - Slope * A) > 1.1f)
			{
				Finish();
				SumN = SumA = SumB = SumAA = SumAB = Cells = 0.0f;
			}
			SumN += 1.0f;
			SumA += A;
			SumB += B;
			SumAA += A * A;
			SumAB += A * B;
			Cells += Many[Slice];
			const float Spread = SumN * SumAA - SumA * SumA;
			Slope = SumN >= 4.0f && Spread > 0.0f ? FMath::Clamp((SumN * SumAB - SumA * SumB) / Spread, -0.4f, 0.4f) : 0.0f;
			Crossing = (SumB - Slope * SumA) / SumN;
			PieceOf[Slice] = Made.Parts.Num() + 1;
		}
		Finish();
		for (const int32 Cell : Own)
		{
			Made.PartOf[Cell] = static_cast<uint8>(FMath::Min(PieceOf[bAlongX ? Cell % Across : Cell / Across], Made.Parts.Num()));
		}
	}

	// A PART FOR EACH BLOCK that is open anywhere.
	for (int32 Block = 0; Block < Town.Blocks.Num() && Made.Parts.Num() < 200; ++Block)
	{
		const ECataclysmTownPlace Kind = Town.Blocks[Block].Kind;
		FVector2D Sum = FVector2D::ZeroVector;
		int32 Open = 0;
		FIntPoint Low(MAX_int32, MAX_int32), High(-1, -1);
		for (int32 Index = 0; Index < Count; ++Index)
		{
			if (Town.BlockOf[Index] == Block && Town.Cells[Index] == ECataclysmTownCell::Ground)
			{
				const FIntPoint Cell(Index % Across, Index / Across);
				Sum += FVector2D(Cell.X + 0.5, Cell.Y + 0.5);
				++Open;
				Low = FIntPoint(FMath::Min(Low.X, Cell.X), FMath::Min(Low.Y, Cell.Y));
				High = FIntPoint(FMath::Max(High.X, Cell.X), FMath::Max(High.Y, Cell.Y));
			}
		}
		if (Open == 0)
		{
			continue;
		}
		FCataclysmTownPart Part;
		Part.At = Sum / Open * FCataclysmTownSoil::CellCm;
		// ALONG ITS LONGER SIDE, and never quite in line with the next one.
		Part.TurnDegrees = (High.X - Low.X >= High.Y - Low.Y ? 90.0f : 0.0f) + Between(-5.0f, 5.0f);
		Part.Tone = Between(0.84f, 1.10f);
		Part.Warm = Between(-0.3f, 0.5f);
		switch (Kind)
		{
		case ECataclysmTownPlace::Square:
			if (Town.Fountain.X >= 0 && Town.BlockOf[Town.Fountain.X + Town.Fountain.Y * Across] == Block)
			{
				Part.Kind = ECataclysmTownLaying::Ring;
				Part.At = FVector2D(Town.Fountain.X + 1, Town.Fountain.Y + 1) * FCataclysmTownSoil::CellCm;
				Part.PaleCm = FVector3f(520.0f, 860.0f, 1290.0f);
				Part.Tone = 1.0f;
				Part.Warm = 0.1f;
				Part.Bare = -0.05f;
			}
			else
			{
				Part.TurnDegrees += 38.0f;
				Part.Scale = 1.5f;
				Part.Bare = 0.05f;
			}
			break;
		case ECataclysmTownPlace::Chapel:
			Part.Kind = ECataclysmTownLaying::Slabs;
			Part.At = FVector2D(Town.ChapelRoom.Min.X, Town.ChapelRoom.Min.Y) * FCataclysmTownSoil::CellCm;
			Part.TurnDegrees = 0.0f;
			// ITS SLABS ARE PALER STONE than the streets' and it lies open to the sun: at full tone it was the brightest place of the town.
			Part.Tone = 0.68f;
			Part.Warm = 0.0f;
			Part.Bare = -0.12f;
			break;
		case ECataclysmTownPlace::Garden:
			Part.Bare = 0.62f;
			break;
		case ECataclysmTownPlace::Yard:
			Part.Bare = 0.24f;
			Part.Scale = 1.2f;
			break;
		case ECataclysmTownPlace::Bridge:
			Part.Bare = 0.30f;
			break;
		case ECataclysmTownPlace::Gate:
			Part.Scale = 1.32f;
			Part.Bare = 0.04f;
			break;
		default:
			Part.Bare = 0.14f;
			break;
		}
		Made.Parts.Add(Part);
		for (int32 Index = 0; Index < Count; ++Index)
		{
			if (Town.BlockOf[Index] == Block && Made.Cells[Index] != Depth && Town.Cells[Index] != ECataclysmTownCell::Street && Town.Cells[Index] != ECataclysmTownCell::House)
			{
				Made.PartOf[Index] = static_cast<uint8>(Made.Parts.Num());
			}
		}
	}

	// WHAT NO PART HAS TAKEN goes with the one it has most sides in common with. Three times: that is as far as anybody sees under a house.
	for (int32 Time = 0; Time < 3; ++Time)
	{
		TArray<uint8> Before = Made.PartOf;
		for (int32 Index = 0; Index < Count; ++Index)
		{
			if (Made.Cells[Index] == Depth || Before[Index] != 0)
			{
				continue;
			}
			const int32 X = Index % Across, Y = Index / Across;
			int32 Best = 0, Most = 0;
			for (int32 Side = 0; Side < 9; ++Side)
			{
				const int32 OtherX = X + Side % 3 - 1, OtherY = Y + Side / 3 - 1;
				const int32 One = OtherX >= 0 && OtherY >= 0 && OtherX < Across && OtherY < Along ? Before[OtherX + OtherY * Across] : 0;
				int32 Often = 0;
				for (int32 Again = 0; One != 0 && Again < 9; ++Again)
				{
					const int32 X2 = X + Again % 3 - 1, Y2 = Y + Again / 3 - 1;
					Often += X2 >= 0 && Y2 >= 0 && X2 < Across && Y2 < Along && Before[X2 + Y2 * Across] == One ? (Again % 2 == 1 ? 2 : 1) : 0;
				}
				if (Often > Most)
				{
					Most = Often;
					Best = One;
				}
			}
			Made.PartOf[Index] = static_cast<uint8>(Best);
		}
	}
	return Made;
}

FCataclysmTownSoil FCataclysmTownSoil::Of(const FCataclysmTownLayout& Layout)
{
	using namespace CataclysmTownSoil;
	FCataclysmTownSoil Made;
	Made.Seed = Layout.Seed;
	Made.Wide = (Layout.Wide + 2 * Room) * PerCell + 1;
	Made.Deep = (Layout.Deep + 2 * Room) * PerCell + 1;
	const int32 Count = Made.Wide * Made.Deep;
	// FAR FROM ALL GROUND nothing is worked out: what stands here is the depth's.
	struct FBegins
	{
		TArray<float>* Field;
		float As;
	};
	const FBegins Begins[] = {{&Made.Past, 400.0f}, {&Made.Line, -190.0f}, {&Made.Gone, 1.0f}, {&Made.Reach, 0.0f}, {&Made.Height, 0.0f}, {&Made.Crack, 200.0f}, {&Made.Worn, 0.0f}, {&Made.Washed, 0.0f}, {&Made.Inside, 60.0f}};
	ParallelFor(UE_ARRAY_COUNT(Begins), [&](int32 Which) { Begins[Which].Field->Init(Begins[Which].As, Count); });
	Made.Whose.SetNumZeroed(Count);
	Made.Next.SetNumZeroed(Count);

	// A PALE RING LIES BETWEEN TWO ROWS: its radius is moved to the nearest side of a row, or stones would be cut along it.
	Made.Laid = Layout.Parts;
	for (FCataclysmTownPart& Part : Made.Laid)
	{
		for (int32 Ring = 0; Part.Kind == ECataclysmTownLaying::Ring && Ring < 3; ++Ring)
		{
			if (Part.PaleCm[Ring] <= 0.0f)
			{
				continue;
			}
			const float Wanted = Part.PaleCm[Ring] - Ring * KerbWideCm, Pictures = FMath::FloorToFloat(Wanted / PictureCm) * PictureCm;
			float Best = MAX_flt;
			for (const float Side : RowSides)
			{
				Best = FMath::Abs(Pictures + Side - Wanted) < FMath::Abs(Best - Wanted) ? Pictures + Side : Best;
			}
			Part.PaleCm[Ring] = Best + Ring * KerbWideCm;
		}
	}
	Made.Soften(Layout);
	Made.CrackIn(Layout);
	Made.BreakTheLine(Layout);
	Made.Hang(Layout);
	Made.CloseGaps();
	return Made;
}

void FCataclysmTownSoil::ForEachCell(TFunctionRef<void(int32, int32)> Do) const
{
	const int32 CellsWide = (Wide - 1) / PerCell, CellsDeep = (Deep - 1) / PerCell;
	ParallelFor(CellsWide * CellsDeep, [&](int32 Index) { Do(Index % CellsWide - Room, Index / CellsWide - Room); });
}

void FCataclysmTownSoil::Soften(const FCataclysmTownLayout& Layout)
{
	using namespace CataclysmTownSoil;
	// HOW SOFT A CELL'S SIDE IS: a square seen through a bell of 1.5 m is the product of two sums of it. For each point of a cell, the cell before it,
	// its own and the one behind it: what lies farther adds less than half a hundredth.
	float Soft[PerCell][3];
	const auto Sum = [](float X)
	{
		// The bell's sum, as Abramowitz and Stegun give it (7.1.25 there), to three parts in a hundred thousand.
		const float Z = FMath::Abs(X) / (150.0f * 1.4142136f), T = 1.0f / (1.0f + 0.47047f * Z);
		const float E = 1.0f - (0.3480242f * T - 0.0958798f * T * T + 0.7478556f * T * T * T) * FMath::Exp(-Z * Z);
		return 0.5f + 0.5f * (X < 0.0f ? -E : E);
	};
	for (int32 Point = 0; Point < PerCell; ++Point)
	{
		for (int32 Cell = 0; Cell < 3; ++Cell)
		{
			Soft[Point][Cell] = Sum(Point * StepCm - (Cell - 1) * CellCm) - Sum(Point * StepCm - Cell * CellCm);
		}
	}
	ForEachCell([&](int32 CellX, int32 CellY)
	{
		// The nine cells round it: what each is and whose.
		uint8 Is[9], Of[9];
		int32 Grounds = 0;
		for (int32 K = 0; K < 9; ++K)
		{
			const int32 X = CellX + K % 3 - 1, Y = CellY + K / 3 - 1;
			const bool bIn = X >= 0 && Y >= 0 && X < Layout.Wide && Y < Layout.Deep;
			Is[K] = bIn ? Layout.Cells[X + Y * Layout.Wide] : static_cast<uint8>(FCataclysmTownLayout::Depth);
			Of[K] = bIn && Is[K] != FCataclysmTownLayout::Depth ? Layout.PartOf[X + Y * Layout.Wide] : 0;
			Grounds += Is[K] != FCataclysmTownLayout::Depth ? 1 : 0;
		}
		if (Grounds == 0)
		{
			return;
		}
		for (int32 InY = 0; InY < PerCell; ++InY)
		{
			for (int32 InX = 0; InX < PerCell; ++InX)
			{
				const int32 Index = IndexOf((CellX + Room) * PerCell + InX, (CellY + Room) * PerCell + InY);
				const FVector2f In(InX * StepCm, InY * StepCm), Place = FVector2f(CellX, CellY) * CellCm + In;
				// A POINT ON A CELL'S SIDE belongs to the ground when one of the cells beside it does.
				const bool bOver = Is[4] != 0 || (InX == 0 && Is[3] != 0) || (InY == 0 && Is[1] != 0) || (InX == 0 && InY == 0 && Is[0] != 0);
				float Nearest = CellCm, Clear = CellCm, Sure = 0.0f;
				uint8 Names[9];
				float Shares[9];
				int32 Named = 0;
				for (int32 K = 0; K < 9; ++K)
				{
					const float FromX = (K % 3 - 1) * CellCm, FromY = (K / 3 - 1) * CellCm;
					const float OffX = FMath::Max3(FromX - In.X, In.X - FromX - CellCm, 0.0f), OffY = FMath::Max3(FromY - In.Y, In.Y - FromY - CellCm, 0.0f);
					const float Far = FMath::Sqrt(OffX * OffX + OffY * OffY);
					if ((Is[K] != 0) != bOver)
					{
						Nearest = FMath::Min(Nearest, Far);
					}
					if (Is[K] == FCataclysmTownLayout::Under)
					{
						Clear = FMath::Min(Clear, Far);
					}
					if (Is[K] != 0)
					{
						const float Share = Soft[InX][K % 3] * Soft[InY][K / 3];
						Sure += Share;
						int32 Known = 0;
						while (Known < Named && Names[Known] != Of[K])
						{
							++Known;
						}
						if (Known == Named)
						{
							Names[Named] = Of[K];
							Shares[Named++] = 0.0f;
						}
						Shares[Known] += Share;
					}
				}
				// WHOSE PLACE: the part that fills most of the bell, and the one with the next most of it where that is near.
				int32 First = 0, Second = INDEX_NONE;
				for (int32 K = 1; K < Named; ++K)
				{
					if (Shares[K] > Shares[First])
					{
						Second = First;
						First = K;
					}
					else if (Second == INDEX_NONE || Shares[K] > Shares[Second])
					{
						Second = K;
					}
				}
				// Half a bell more on one side is 188 cm of way for a straight border.
				const float Within = Second == INDEX_NONE ? FarInsideCm : FMath::Min(FarInsideCm, 188.0f * (Shares[First] - Shares[Second]) / FMath::Max(Sure, 0.05f));
				Past[Index] = bOver ? -Nearest : Nearest;
				Line[Index] = (Sure - 0.34f) * 560.0f;
				Whose[Index] = Names[First];
				Next[Index] = Second != INDEX_NONE && Within < NextWithinCm ? Names[Second] : 0;
				Inside[Index] = Names[First] == 0 ? 0.0f : Within;

				// WHAT FEET AND RAIN HAVE DONE. A street's middle and the open middle of a place are worn pale; dirt and moss lie along walls and kerbs.
				const FCataclysmTownPart* const Part = Names[First] > 0 ? &Laid[Names[First] - 1] : nullptr;
				const float Wide9 = Noise(Place, 880.0f, Seed + 51), Wide3 = Noise(Place, 330.0f, Seed + 52), Small = Noise(Place, 120.0f, Seed + 53);
				float Trodden = Fit(Clear, 210.0f, 390.0f), Dirty = 1.0f - Fit(Clear + 60.0f * Small, 30.0f, 210.0f);
				if (Part && Part->HalfWideCm > 0.0f)
				{
					const float Side = FMath::Abs(AcrossOf(*Part, Place) + 70.0f * Wide3);
					Trodden = 1.0f - Fit(Side / Part->HalfWideCm, 0.22f, 0.72f);
					Dirty = FMath::Max(Dirty, Part->KerbCm > 0.0f ? 0.8f * (1.0f - Fit(FMath::Abs(FMath::Abs(AcrossOf(*Part, Place)) - Part->KerbCm) + 20.0f * Small, 14.0f, 75.0f)) : 0.0f);
				}
				const float Shore = 0.55f * (1.0f - Fit(-Past[Index] + 90.0f * Wide3, 30.0f, 260.0f));
				Dirty = FMath::Max3(Dirty, bOver ? Shore : 0.55f, 0.9f * Fit(Wide9 + 0.45f * Wide3, 0.34f, 0.70f));
				Trodden *= FMath::Clamp(0.80f - 0.75f * Wide9 + 0.45f * Wide3, 0.0f, 1.0f);
				Worn[Index] = FMath::Clamp(Trodden - 1.25f * Dirty, -1.0f, 1.0f);
				for (const FVector3f& Spot : Layout.Dark)
				{
					const float Far = FVector2f::Distance(Place, FVector2f(Spot.X, Spot.Y));
					if (Far < Spot.Z)
					{
						Worn[Index] = FMath::Lerp(Worn[Index], -1.5f, 1.0f - Fit(Far + 45.0f * Small, 0.35f * Spot.Z, Spot.Z));
					}
				}
				Washed[Index] = FMath::Clamp(Fit(Noise(Place, 610.0f, Seed + 54) + 0.40f * Noise(Place, 170.0f, Seed + 55) + 0.12f * Small, 0.30f, 0.72f) + 0.35f * Dirty * Fit(Wide3, -0.2f, 0.5f), 0.0f, 1.0f);
				Gone[Index] = Noise(Place, 290.0f, Seed + 41) + 0.45f * Noise(Place, 85.0f, Seed + 42) + (Part ? Part->Bare : 0.5f) - 0.22f * FMath::Max(0.0f, Worn[Index]) + 0.10f * Dirty;
			}
		}
	});
}

void FCataclysmTownSoil::CrackIn(const FCataclysmTownLayout& Layout)
{
	// CRACKS begin at the line where a body is stopped and run in, fork and grow thin. One that has grown thinner than a hand ends: a thinner one would
	// be drawn as a row of holes.
	constexpr float ThinnestCm = 7.0f, ApartCm = 520.0f;
	struct FLeg
	{
		FVector2f From, To;
		float WideFrom, WideTo;
	};
	struct FWalker
	{
		FVector2f At;
		float Angle, WideCm, LongCm;
	};
	TArray<FLeg> Legs;
	FRandomStream Luck(Seed + 77);
	const auto Between = [&Luck](float Low, float High) { return Low + (High - Low) * Luck.FRand(); };
	const auto Bell = [&Luck](float Much) { return Much * (Luck.FRand() + Luck.FRand() + Luck.FRand() + Luck.FRand() - 2.0f) * 1.7320508f; };
	const auto IsGround = [&Layout](int32 X, int32 Y) { return X >= 0 && Y >= 0 && X < Layout.Wide && Y < Layout.Deep && Layout.Cells[X + Y * Layout.Wide] != FCataclysmTownLayout::Depth; };
	TArray<FVector2f> Starts;
	for (int32 Cell = 0; Cell < Layout.Wide * Layout.Deep; ++Cell)
	{
		const int32 CellX = Cell % Layout.Wide, CellY = Cell / Layout.Wide;
		const FIntPoint Ways[] = {{-1, 0}, {1, 0}, {0, -1}, {0, 1}};
		for (const FIntPoint& Way : Ways)
		{
			if (!IsGround(CellX, CellY) || IsGround(CellX + Way.X, CellY + Way.Y) || Luck.FRand() > 0.75f)
			{
				continue;
			}
			const FVector2f Out(Way.X, Way.Y), Side(-Way.Y, Way.X);
			const FVector2f At = FVector2f(CellX + 0.5f, CellY + 0.5f) * CellCm + Out * (CellCm / 2.0f + 15.0f) + Side * Between(-170.0f, 170.0f);
			if (Starts.ContainsByPredicate([&At](const FVector2f& Old) { return FVector2f::DistSquared(Old, At) < ApartCm * ApartCm; }))
			{
				continue;
			}
			Starts.Add(At);
			TArray<FWalker> Walkers;
			Walkers.Add({At, FMath::Atan2(-Out.Y, -Out.X) + Bell(0.5f), Between(0.72f, 1.0f) * (WidestCrackCm / 2.0f - 1.0f), Between(90.0f, 330.0f)});
			while (!Walkers.IsEmpty())
			{
				FWalker One = Walkers.Pop();
				for (float Went = 0.0f; Went < One.LongCm;)
				{
					One.Angle += Bell(0.42f);
					const float Leg = Between(12.0f, 34.0f);
					const FVector2f To = One.At + FVector2f(FMath::Cos(One.Angle), FMath::Sin(One.Angle)) * Leg;
					const auto WideAt = [&One](float Far) { return One.WideCm * (1.0f - Far / (One.LongCm + 34.0f)); };
					if (WideAt(Went + Leg) < ThinnestCm)
					{
						break;
					}
					Legs.Add({One.At, To, WideAt(Went), WideAt(Went + Leg)});
					One.At = To;
					Went += Leg;
					if (Luck.FRand() < 0.13f && One.LongCm - Went > 60.0f)
					{
						Walkers.Add({One.At, One.Angle + (Luck.FRand() < 0.5f ? -1.0f : 1.0f) * Between(0.5f, 1.1f), One.WideCm * (1.0f - Went / One.LongCm) * 0.9f, (One.LongCm - Went) * 0.6f});
					}
				}
			}
		}
	}
	for (const FLeg& Leg : Legs)
	{
		const auto PointOf = [](float Cm) { return (Cm + Room * CellCm) / StepCm; };
		const FVector2f Way = Leg.To - Leg.From;
		const int32 ToY = FMath::Min(Deep - 1, FMath::CeilToInt32(PointOf(FMath::Max(Leg.From.Y, Leg.To.Y) + 50.0f)));
		const int32 ToX = FMath::Min(Wide - 1, FMath::CeilToInt32(PointOf(FMath::Max(Leg.From.X, Leg.To.X) + 50.0f)));
		for (int32 Y = FMath::Max(0, FMath::FloorToInt32(PointOf(FMath::Min(Leg.From.Y, Leg.To.Y) - 50.0f))); Y <= ToY; ++Y)
		{
			for (int32 X = FMath::Max(0, FMath::FloorToInt32(PointOf(FMath::Min(Leg.From.X, Leg.To.X) - 50.0f))); X <= ToX; ++X)
			{
				const FVector2f Off = PlaceOf(X, Y) - Leg.From;
				const float Part = FMath::Clamp((Off | Way) / Way.SizeSquared(), 0.0f, 1.0f);
				float& Here = Crack[IndexOf(X, Y)];
				Here = FMath::Min(Here, (Off - Way * Part).Size() - FMath::Lerp(Leg.WideFrom, Leg.WideTo, Part));
			}
		}
	}
}

void FCataclysmTownSoil::BreakTheLine(const FCataclysmTownLayout& Layout)
{
	using namespace CataclysmTownSoil;
	ForEachCell([&](int32 CellX, int32 CellY)
	{
		const int32 FromX = (CellX + Room) * PerCell, FromY = (CellY + Room) * PerCell;
		for (int32 Y = FromY; Y < FromY + PerCell; ++Y)
		{
			for (int32 X = FromX; X < FromX + PerCell; ++X)
			{
				const int32 Index = IndexOf(X, Y);
				const float Out = Past[Index];
				if (FMath::Abs(Out) >= BrokenWithinCm)
				{
					continue;
				}
				const FVector2f Place = PlaceOf(X, Y);
				const float A = Shard(InTheScript(Place, 0.0f) + FVector3f(147.0f), 310.0f, Seed + 21);
				const float B = Shard(InTheScript(Place, 0.0f) + FVector3f(154.0f), 105.0f, Seed + 22);
				const float C = Shard(InTheScript(Place, 0.0f) + FVector3f(161.0f), 36.0f, Seed + 23);
				const float Broken = Line[Index] + 80.0f * A + 66.0f * B + 24.0f * C + 25.0f * Noise(Place, 300.0f, Seed + 24);
				const float Most = MostPastCm - FMath::Max(0.0f, 30.0f - 50.0f * B - 20.0f * C);
				const float Least = FMath::Max(LeastPastCm, 24.0f + 20.0f * B + 12.0f * C + 6.0f * Noise(Place, 60.0f, Seed + 25));
				float& Here = Line[Index];
				Here = FMath::Clamp(Broken, Least - Out, FMath::Max(Most, Least) - Out);
				Here = FMath::Min(Here, Crack[Index] + FMath::Clamp(11.0f * B + 13.0f * C, -4.0f, 7.0f));
				Gone[Index] += 0.40f * FMath::Clamp(1.0f - Here / 170.0f, 0.0f, 1.0f);
				Reach[Index] = FMath::Min(20.0f + 40.0f * FMath::Min(Noise(Place, 110.0f, Seed + 27), 0.6f) + 26.0f * B, MostPavedCm - 9.0f);
				// PAST THE LINE WHERE ONE IS STOPPED the ground has sunk in plates; under a body's feet it never has.
				const float Sunk = Fit(Out + FMath::Clamp(26.0f * B + 10.0f * C, -20.0f, 20.0f), 22.0f, 33.0f);
				Height[Index] = Sunk <= 0.0f ? 0.0f
					: FMath::Min(0.0f, -Sunk * FMath::Max(17.0f, 20.0f + 0.20f * FMath::Clamp(Out, 0.0f, 200.0f) + 26.0f * (B + 0.45f) + 9.0f * C) + Sunk * 3.0f * Noise(Place, 30.0f, Seed + 26));
			}
		}
	});
}

void FCataclysmTownSoil::Hang(const FCataclysmTownLayout& Layout)
{
	using namespace CataclysmTownSoil;
	// PLATES THAT HAVE BROKEN OFF hang beside the town, lower than it and a little tilted, the larger the lower.
	constexpr int32 MostPlates = 26;
	FRandomStream Luck(Seed + 91);
	const auto Between = [&Luck](float Low, float High) { return Low + (High - Low) * Luck.FRand(); };
	const auto FarFromGround = [&Layout](const FVector2f& At)
	{
		float Nearest = MAX_flt;
		const int32 X = FMath::FloorToInt32(At.X / CellCm), Y = FMath::FloorToInt32(At.Y / CellCm);
		for (int32 CellY = FMath::Max(0, Y - 4); CellY <= FMath::Min(Layout.Deep - 1, Y + 4); ++CellY)
		{
			for (int32 CellX = FMath::Max(0, X - 4); CellX <= FMath::Min(Layout.Wide - 1, X + 4); ++CellX)
			{
				if (Layout.Cells[CellX + CellY * Layout.Wide] != FCataclysmTownLayout::Depth)
				{
					const FVector2f Off(FMath::Max3(CellX * CellCm - At.X, At.X - (CellX + 1) * CellCm, 0.0f), FMath::Max3(CellY * CellCm - At.Y, At.Y - (CellY + 1) * CellCm, 0.0f));
					Nearest = FMath::Min(Nearest, Off.Size());
				}
			}
		}
		return Nearest;
	};
	TArray<FPlate> Plates;
	for (int32 Try = 0; Try < 900 && Plates.Num() < MostPlates && Laid.Num() < 240; ++Try)
	{
		FPlate One;
		One.RoundCm = 110.0f + 300.0f * FMath::Square(Luck.FRand());
		const float Edge = One.RoundCm * 1.35f + 60.0f - Room * CellCm;
		One.At = FVector2f(Between(Edge, Layout.Wide * CellCm - Edge), Between(Edge, Layout.Deep * CellCm - Edge));
		One.HeightCm = -FMath::Min(DeepestPlateCm - 60.0f, 150.0f + One.RoundCm * Between(0.5f, 1.3f));
		One.Tilt = FVector2f(Between(-0.16f, 0.16f), Between(-0.16f, 0.16f));
		// ITS WIDEST POINT KEEPS AWAY from the farthest the ground reaches.
		const float Far = FarFromGround(One.At) - One.RoundCm * 1.35f - MostPastCm;
		if (Far < PlatesAwayCm || Far > 900.0f || Plates.ContainsByPredicate([&One](const FPlate& Old) { return FVector2f::Distance(Old.At, One.At) < 1.35f * (Old.RoundCm + One.RoundCm) + 130.0f; }))
		{
			continue;
		}
		Plates.Add(One);
		FCataclysmTownPart& Part = Laid.AddDefaulted_GetRef();
		Part.At = FVector2D(One.At);
		Part.TurnDegrees = Between(0.0f, 180.0f);
		Part.Scale = Between(1.0f, 1.3f);
		Part.Tone = Between(0.8f, 1.0f);
		Part.bAdrift = true;
	}
	const int32 FirstPart = Laid.Num() - Plates.Num() + 1;
	ParallelFor(Plates.Num(), [&](int32 Which)
	{
		const FPlate& One = Plates[Which];
		const auto PointOf = [](float Cm) { return (Cm + Room * CellCm) / StepCm; };
		const float Most = One.RoundCm * 1.35f + 2.0f * StepCm;
		for (int32 Y = FMath::Max(0, FMath::FloorToInt32(PointOf(One.At.Y - Most))); Y <= FMath::Min(Deep - 1, FMath::CeilToInt32(PointOf(One.At.Y + Most))); ++Y)
		{
			for (int32 X = FMath::Max(0, FMath::FloorToInt32(PointOf(One.At.X - Most))); X <= FMath::Min(Wide - 1, FMath::CeilToInt32(PointOf(One.At.X + Most))); ++X)
			{
				const int32 Index = IndexOf(X, Y);
				const FVector2f Place = PlaceOf(X, Y), Off = Place - One.At;
				const float A = Shard(InTheScript(Place, 0.0f) + FVector3f(147.0f), 240.0f, Seed + 31), B = Shard(InTheScript(Place, 0.0f) + FVector3f(154.0f), 90.0f, Seed + 32), C = Shard(InTheScript(Place, 0.0f) + FVector3f(161.0f), 34.0f, Seed + 33);
				const float Reaches = One.RoundCm * FMath::Clamp(1.0f + 0.30f * A + 0.16f * B, 0.55f, 1.28f) + 9.0f * C;
				Line[Index] = Reaches - Off.Size();
				const bool bOn = Line[Index] > 0.0f;
				Past[Index] = bOn ? -CellCm : CellCm;
				Height[Index] = One.HeightCm + (Off | One.Tilt);
				Whose[Index] = static_cast<uint8>(FirstPart + Which);
				Next[Index] = 0;
				Inside[Index] = FarInsideCm;
				Worn[Index] = -0.35f;
				Washed[Index] = 0.5f + 0.5f * Noise(Place, 260.0f, Seed + 34);
				Gone[Index] = 0.42f + 0.7f * Noise(Place, 240.0f, Seed + 35) + 0.4f * Noise(Place, 80.0f, Seed + 36) + 0.40f * FMath::Clamp(1.0f - Line[Index] / 120.0f, 0.0f, 1.0f);
			}
		}
	});
}

void FCataclysmTownSoil::CloseGaps()
{
	// WHAT IS JOINED TO THE DEPTH OUTSIDE, and what is joined to the ground, found from both sides of the strip where the line can lie. A gap in between
	// that is joined to nothing outside would be a hole with nothing behind it; a scrap would float beside the edge.
	const auto IsIn = [this](int32 Index) { return Cut(Index % Wide, Index / Wide) > 0.0f; };
	// Grown far enough to hold every place of the strip once; most are never used.
	TArray<uint8> Joined;
	Joined.SetNumZeroed(Wide * Deep);
	TArray<int32> Open, Strip;
	TArray<TArray<int32>> Rows, Firsts;
	Rows.SetNum(Deep);
	Firsts.SetNum(Deep);
	ParallelFor(Deep, [&](int32 Y)
	{
		for (int32 X = 0; X < Wide; ++X)
		{
			const int32 Index = IndexOf(X, Y);
			const float Out = Past[Index];
			if (Out > -CellCm + 1.0f && Out < CellCm - 1.0f)
			{
				Rows[Y].Add(Index);
				if ((Out > MostPastCm && !IsIn(Index)) || (Out < -CellCm + 2.0f * StepCm + 1.0f && IsIn(Index)))
				{
					Joined[Index] = 1;
					Firsts[Y].Add(Index);
				}
			}
			else
			{
				Joined[Index] = 1;
				// Ground a long way in is joined to itself; its neighbours in the strip begin here.
				if (X > 0 && Y > 0 && X + 1 < Wide && Y + 1 < Deep && (FMath::Abs(Past[Index - 1]) < CellCm - 1.0f || FMath::Abs(Past[Index + 1]) < CellCm - 1.0f || FMath::Abs(Past[Index - Wide]) < CellCm - 1.0f || FMath::Abs(Past[Index + Wide]) < CellCm - 1.0f))
				{
					Firsts[Y].Add(Index);
				}
			}
		}
	});
	for (const TArray<int32>& Row : Firsts)
	{
		Open.Append(Row);
	}
	while (!Open.IsEmpty())
	{
		const int32 Index = Open.Pop(EAllowShrinking::No);
		const int32 X = Index % Wide, Y = Index / Wide;
		const bool bIn = IsIn(Index);
		const int32 Beside[] = {X > 0 ? Index - 1 : Index, X + 1 < Wide ? Index + 1 : Index, Y > 0 ? Index - Wide : Index, Y + 1 < Deep ? Index + Wide : Index};
		for (const int32 Other : Beside)
		{
			if (!Joined[Other] && IsIn(Other) == bIn)
			{
				Joined[Other] = 1;
				Open.Add(Other);
			}
		}
	}
	Closed = TakenAway = 0;
	for (const TArray<int32>& Row : Rows)
	{
		for (const int32 Index : Row)
		{
			if (Joined[Index])
			{
				continue;
			}
			if (IsIn(Index))
			{
				// GROUND THAT HAS TO BE THERE stays, joined or not: a narrow neck of it may be less than a step wide.
				if (Past[Index] > LeastPastCm)
				{
					Line[Index] = -3.0f;
					++TakenAway;
				}
			}
			else
			{
				Line[Index] = 3.0f;
				++Closed;
			}
		}
	}
}

float FCataclysmTownSoil::Read(const TArray<float>& Field, FVector2f At) const
{
	const float U = FMath::Clamp((At.X + Room * CellCm) / StepCm, 0.0f, Wide - 1.001f), V = FMath::Clamp((At.Y + Room * CellCm) / StepCm, 0.0f, Deep - 1.001f);
	const int32 X = FMath::FloorToInt32(U), Y = FMath::FloorToInt32(V), Index = X + Y * Wide;
	return FMath::Lerp(FMath::Lerp(Field[Index], Field[Index + 1], U - X), FMath::Lerp(Field[Index + Wide], Field[Index + Wide + 1], U - X), V - Y);
}

float FCataclysmTownSoil::HeightAt(const FVector2f& Place) const
{
	return Read(Height, Place);
}

float FCataclysmTownSoil::Cut(int32 X, int32 Y) const
{
	// Never exactly on the line, or a corner would be made twice.
	const float Here = Line[IndexOf(X, Y)];
	return FMath::Abs(Here) < 0.4f ? 0.4f : Here;
}

FVector2f FCataclysmTownSoil::CornerAt(int32 Number) const
{
	const int32 Which = Number % 3, X = Number / 3 % Wide, Y = Number / 3 / Wide;
	const float A = Cut(X, Y);
	const FVector2f Off = Which == 0 ? FVector2f::ZeroVector : Which == 1 ? FVector2f(A / (A - Cut(X + 1, Y)), 0.0f) : FVector2f(0.0f, A / (A - Cut(X, Y + 1)));
	return (FVector2f(X, Y) + Off) * StepCm - FVector2f(Room * CellCm);
}

void FCataclysmTownSoil::MakeGround(TArray<TUniquePtr<FMeshDescription>>& Shapes) const
{
	using namespace CataclysmTownSoil;
	// SQUARES OF LEVEL GROUND ARE ONE, four by four points and then three by three of those: nothing but the edge needs the fine ones.
	constexpr int32 Small = 4, Large = 3;
	static_assert(PerCell % (Small * Large) == 0, "a cell holds a whole number of large squares");
	const int32 SmallsWide = (Wide - 1) / Small, SmallsDeep = (Deep - 1) / Small;
	/** 0 fine, 1 a small square, 2 part of a large one. */
	TArray<uint8> Level;
	Level.SetNumZeroed(SmallsWide * SmallsDeep);
	ParallelFor(SmallsDeep / Large, [&](int32 Row)
	{
		for (int32 SmallY = Row * Large; SmallY < (Row + 1) * Large; ++SmallY)
		{
			for (int32 SmallX = 0; SmallX < SmallsWide; ++SmallX)
			{
				const int32 X0 = SmallX * Small, Y0 = SmallY * Small;
				const float H00 = Height[IndexOf(X0, Y0)], ByX = (Height[IndexOf(X0 + Small, Y0)] - H00) / Small, ByY = (Height[IndexOf(X0, Y0 + Small)] - H00) / Small;
				bool bLevel = true;
				for (int32 Y = 0; Y <= Small && bLevel; ++Y)
				{
					for (int32 X = 0; X <= Small && bLevel; ++X)
					{
						bLevel = Cut(X0 + X, Y0 + Y) > 0.0f && FMath::Abs(Height[IndexOf(X0 + X, Y0 + Y)] - H00 - ByX * X - ByY * Y) < 0.05f;
					}
				}
				Level[SmallX + SmallY * SmallsWide] = bLevel ? 1 : 0;
			}
		}
		for (int32 SmallX = 0; SmallX < SmallsWide; SmallX += Large)
		{
			const int32 First = SmallX + Row * Large * SmallsWide;
			bool bAll = true;
			for (int32 K = 0; K < Large * Large && bAll; ++K)
			{
				bAll = Level[First + K % Large + K / Large * SmallsWide] == 1;
			}
			// A plate is tilted, and its small squares need not lie in one plane with each other by the last half millimetre.
			for (int32 K = 0; K < Large * Large && bAll; ++K)
			{
				Level[First + K % Large + K / Large * SmallsWide] = 2;
			}
		}
	});
	const auto LevelAt = [&](int32 X, int32 Y) { return X >= 0 && Y >= 0 && X < SmallsWide && Y < SmallsDeep ? Level[X + Y * SmallsWide] : static_cast<uint8>(0); };

	// EIGHT CELLS BY EIGHT to a piece.
	constexpr int32 PieceSmalls = 8 * PerCell / Small, PiecePoints = PieceSmalls * Small;
	const int32 PiecesWide = FMath::DivideAndRoundUp(SmallsWide, PieceSmalls), PiecesDeep = FMath::DivideAndRoundUp(SmallsDeep, PieceSmalls);
	TArray<TUniquePtr<FMeshDescription>> Made;
	TArray<TArray<FIntPoint>> Edges;
	Edges.SetNum(PiecesWide * PiecesDeep);
	for (int32 Piece = 0; Piece < PiecesWide * PiecesDeep; ++Piece)
	{
		Made.Add(MakeUnique<FMeshDescription>());
	}
	ParallelFor(Made.Num(), [&](int32 Piece)
	{
		const int32 FirstX = Piece % PiecesWide * PieceSmalls, FirstY = Piece / PiecesWide * PieceSmalls;
		const int32 LastX = FMath::Min(SmallsWide, FirstX + PieceSmalls), LastY = FMath::Min(SmallsDeep, FirstY + PieceSmalls);
		FShape Shape(*Made[Piece]);
		TArray<int32> Known;
		Known.Init(INDEX_NONE, (PiecePoints + 1) * (PiecePoints + 1) * 3);
		const auto At = [&](const FVector2f& Place)
		{
			const float E = StepCm;
			const FVector3f Normal = FVector3f(HeightAt(Place - FVector2f(E, 0.0f)) - HeightAt(Place + FVector2f(E, 0.0f)), HeightAt(Place - FVector2f(0.0f, E)) - HeightAt(Place + FVector2f(0.0f, E)), 2.0f * E).GetSafeNormal();
			return Shape.Corner(Shape.Point(FVector3f(Place, HeightAt(Place))), Normal, FVector3f::XAxisVector, Place / 400.0f);
		};
		const auto Number = [&](int32 X, int32 Y, int32 Which) { return IndexOf(X, Y) * 3 + Which; };
		const auto Corner = [&](int32 Which)
		{
			int32& Old = Known[((Which / 3 % Wide - FirstX * Small) + (Which / 3 / Wide - FirstY * Small) * (PiecePoints + 1)) * 3 + Which % 3];
			if (Old == INDEX_NONE)
			{
				Old = At(CornerAt(Which)).GetValue();
			}
			return FVertexInstanceID(Old);
		};
		TArray<int32> Face;
		const auto Fan = [&]()
		{
			for (int32 K = 1; K + 1 < Face.Num(); ++K)
			{
				Shape.Triangle(Corner(Face[0]), Corner(Face[K]), Corner(Face[K + 1]));
			}
		};
		// A LEVEL SQUARE. Where a finer neighbour lies its points are this square's too: a point on a longer side without one would let the depth shine through.
		const auto Square = [&](int32 SmallX, int32 SmallY, int32 Side)
		{
			Face.Reset();
			// From a corner along one side: `Beside` is the row or the column of small squares across it.
			const auto Run = [&](int32 X, int32 Y, int32 ByX, int32 ByY, int32 Beside)
			{
				const auto Across = [&](int32 Part)
				{
					return ByX == 0 ? LevelAt(Beside, ByY > 0 ? Y + Part : Y - Part - 1) : LevelAt(ByX > 0 ? X + Part : X - Part - 1, Beside);
				};
				for (int32 Part = 0; Part < Side; ++Part)
				{
					if (Part == 0 || Across(Part) != 2 || Across(Part - 1) != 2)
					{
						Face.Add(Number((X + ByX * Part) * Small, (Y + ByY * Part) * Small, 0));
					}
					for (int32 Step = 1; Across(Part) == 0 && Step < Small; ++Step)
					{
						Face.Add(Number((X + ByX * Part) * Small + ByX * Step, (Y + ByY * Part) * Small + ByY * Step, 0));
					}
				}
			};
			// Along Y first, then along X: the order in which the engine draws the upper side.
			Run(SmallX, SmallY, 0, 1, SmallX - 1);
			Run(SmallX, SmallY + Side, 1, 0, SmallY + Side);
			Run(SmallX + Side, SmallY + Side, 0, -1, SmallX + Side);
			Run(SmallX + Side, SmallY, -1, 0, SmallY - 1);
			if (Face.Num() == 4)
			{
				Fan();
				return;
			}
			const FVertexInstanceID Middle = At((FVector2f(SmallX, SmallY) + FVector2f(Side * 0.5f)) * (Small * StepCm) - FVector2f(Room * CellCm));
			for (int32 K = 0; K < Face.Num(); ++K)
			{
				Shape.Triangle(Middle, Corner(Face[K]), Corner(Face[(K + 1) % Face.Num()]));
			}
		};
		for (int32 SmallY = FirstY; SmallY < LastY; ++SmallY)
		{
			for (int32 SmallX = FirstX; SmallX < LastX; ++SmallX)
			{
				const uint8 Is = LevelAt(SmallX, SmallY);
				if (Is == 2)
				{
					if (SmallX % Large == 0 && SmallY % Large == 0)
					{
						Square(SmallX, SmallY, Large);
					}
					continue;
				}
				if (Is == 1)
				{
					Square(SmallX, SmallY, 1);
					continue;
				}
				for (int32 Y = SmallY * Small; Y < (SmallY + 1) * Small; ++Y)
				{
					for (int32 X = SmallX * Small; X < (SmallX + 1) * Small; ++X)
					{
						// The four corners and, behind each, the side that leads to the next, along Y first.
						const bool bIn[4] = {Cut(X, Y) > 0.0f, Cut(X, Y + 1) > 0.0f, Cut(X + 1, Y + 1) > 0.0f, Cut(X + 1, Y) > 0.0f};
						const int32 Many = bIn[0] + bIn[1] + bIn[2] + bIn[3];
						if (Many == 0)
						{
							continue;
						}
						const int32 Round[4] = {Number(X, Y, 0), Number(X, Y + 1, 0), Number(X + 1, Y + 1, 0), Number(X + 1, Y, 0)};
						const int32 Sides[4] = {Number(X, Y, 2), Number(X, Y + 1, 1), Number(X + 1, Y, 2), Number(X, Y, 1)};
						if (Many == 2 && bIn[0] == bIn[2])
						{
							// TWO CORNERS ACROSS FROM EACH OTHER: two pieces, never a bridge.
							for (int32 K = 0; K < 4; ++K)
							{
								if (bIn[K])
								{
									const int32 Before = Sides[(K + 3) % 4], Behind = Sides[K];
									Shape.Triangle(Corner(Before), Corner(Round[K]), Corner(Behind));
									Edges[Piece].Add(FIntPoint(Behind, Before));
								}
							}
							continue;
						}
						Face.Reset();
						int32 Leave = INDEX_NONE, Enter = INDEX_NONE;
						for (int32 K = 0; K < 4; ++K)
						{
							if (bIn[K])
							{
								Face.Add(Round[K]);
							}
							if (bIn[K] != bIn[(K + 1) % 4])
							{
								Face.Add(Sides[K]);
								(bIn[K] ? Leave : Enter) = Sides[K];
							}
						}
						if (Leave != INDEX_NONE)
						{
							Edges[Piece].Add(FIntPoint(Leave, Enter));
						}
						Fan();
					}
				}
			}
		}
	});
	Torn.Reset();
	for (const TArray<FIntPoint>& Own : Edges)
	{
		Torn.Append(Own);
	}
	GroundTriangles = Tidied(Made, Shapes);
}

void FCataclysmTownSoil::MakeTorn(TArray<TUniquePtr<FMeshDescription>>& Shapes) const
{
	using namespace CataclysmTownSoil;
	/** How deep each ring of corners lies under the line, and how far back under the ground it goes. */
	constexpr float Down[] = {0.0f, 8.0f, 26.0f, 55.0f, 105.0f, 190.0f, 320.0f, TornDeepCm};
	constexpr float Back[] = {1.5f, -1.5f, 6.0f, 13.0f, 8.0f, 26.0f, 74.0f, 190.0f};
	constexpr int32 Rings = UE_ARRAY_COUNT(Down), ChunkCorners = 260;
	/** A corner is left out when the line without it runs nowhere farther than this beside it: where the side would stand away from the ground the depth
	 *  would be seen between them. */
	constexpr float BesideCm = 1.6f, LongestCm = 46.0f;
	struct FLoop
	{
		TArray<FVector2f> Flat, Way;
		TArray<float> Far;
		TArray<FVector3f> Points;
		float Whole = 0.0f;
		float Times = 1.0f;
		bool bAdrift = false;
	};
	TArray<FLoop> Loops;
	{
		TMap<int32, int32> After;
		After.Reserve(Torn.Num());
		for (const FIntPoint& Pair : Torn)
		{
			After.Add(Pair.X, Pair.Y);
		}
		for (const FIntPoint& Start : Torn)
		{
			int32 Here = Start.X;
			TArray<FVector2f> All;
			// EACH CORNER IS TAKEN OUT AS IT IS PASSED, so none is passed twice.
			while (int32* const Following = After.Find(Here))
			{
				All.Add(CornerAt(Here));
				const int32 Then = *Following;
				After.Remove(Here);
				Here = Then;
			}
			FLoop Loop;
			for (int32 K = 0, Kept = 0; K < All.Num(); ++K)
			{
				bool bNeeded = K == 0 || K + 1 == All.Num() || FVector2f::Distance(All[Kept], All[K + 1]) > LongestCm;
				for (int32 Left = Kept + 1; !bNeeded && Left <= K; ++Left)
				{
					const FVector2f Line2 = (All[K + 1] - All[Kept]).GetSafeNormal(), Off = All[Left] - All[Kept];
					bNeeded = FMath::Abs(Off.X * Line2.Y - Off.Y * Line2.X) > BesideCm;
				}
				if (bNeeded)
				{
					Loop.Flat.Add(All[K]);
					Kept = K;
				}
			}
			if (Loop.Flat.Num() >= 6)
			{
				Loops.Add(MoveTemp(Loop));
			}
		}
	}
	struct FChunk
	{
		int32 Loop, From, To;
	};
	TArray<FChunk> Chunks;
	for (int32 Which = 0; Which < Loops.Num(); ++Which)
	{
		FLoop& Loop = Loops[Which];
		const int32 Count = Loop.Flat.Num();
		for (int32 K = 0; K < Count; ++K)
		{
			Loop.Way.Add(Loop.Flat[(K + 1) % Count] - Loop.Flat[(K + Count - 1) % Count]);
			Loop.Far.Add(Loop.Whole);
			Loop.Whole += FVector2f::Distance(Loop.Flat[K], Loop.Flat[(K + 1) % Count]);
		}
		// THE PICTURE COMES AGAIN A WHOLE NUMBER OF TIMES round each loop.
		Loop.Times = FMath::Max(1.0f, FMath::RoundToFloat(Loop.Whole / PictureCm)) / Loop.Whole;
		Loop.bAdrift = HeightAt(Loop.Flat[0]) < -110.0f;
		Loop.Points.SetNumUninitialized(Count * Rings);
		for (int32 From = 0; From < Count; From += ChunkCorners)
		{
			Chunks.Add({Which, From, FMath::Min(Count, From + ChunkCorners)});
		}
	}
	const auto MeanOf = [](const TArray<FVector2f>& Values, int32 K, int32 Reach)
	{
		const int32 Count = Values.Num();
		FVector2f Sum = FVector2f::ZeroVector;
		for (int32 Off = -Reach; Off <= Reach; ++Off)
		{
			Sum += Values[((K + Off) % Count + Count) % Count];
		}
		return Sum / static_cast<float>(2 * Reach + 1);
	};
	// WHERE EACH CORNER LIES.
	ParallelFor(Chunks.Num(), [&](int32 Which)
	{
		FLoop& Loop = Loops[Chunks[Which].Loop];
		const int32 Count = Loop.Flat.Num();
		const auto Around = [Count](int32 K) { return (K % Count + Count) % Count; };
		// A CRACK'S SIDES GO DOWN A METRE and no farther: deeper ones would hang under the ground as thin sheets and show from beside it. A place is in a
		// crack when there is ground again within half a metre of it.
		const int32 From = Chunks[Which].From, To = Chunks[Which].To;
		TArray<float> Narrow;
		for (int32 K = From - 4; K < To + 4; ++K)
		{
			const FVector2f Along = MeanOf(Loop.Way, K, 1).GetSafeNormal(), Out(-Along.Y, Along.X), At = Loop.Flat[Around(K)];
			Narrow.Add(Read(Line, At + Out * 20.0f) > 0.0f || Read(Line, At + Out * 35.0f) > 0.0f || Read(Line, At + Out * 50.0f) > 0.0f ? 1.0f : 0.0f);
		}
		for (int32 K = From; K < To; ++K)
		{
			float Cracked = 0.0f;
			for (int32 Off = 0; Off < 9; ++Off)
			{
				Cracked += Narrow[K - From + Off] / 9.0f;
			}
			const float Top = HeightAt(Loop.Flat[K]), Share = Loop.bAdrift ? FMath::Clamp(Loop.Whole / 2600.0f, 0.3f, 0.9f) : FMath::Lerp(1.0f, 0.2f, Fit(Cracked, 0.0f, 0.6f));
			for (int32 Ring = 0; Ring < Rings; ++Ring)
			{
				// THE DEEPER, THE LESS IT KNOWS OF THE LINE'S SMALL TEETH.
				const int32 Reach = FMath::Min(1 + FMath::FloorToInt32(Down[Ring] / 45.0f), (Count - 1) / 3);
				const FVector2f Smooth = MeanOf(Loop.Way, K, Reach).GetSafeNormal();
				const FVector2f At = Down[Ring] > 30.0f ? MeanOf(Loop.Flat, K, Reach / 2) : Loop.Flat[K];
				FVector3f Place(At, Top - Down[Ring] * Share - (Ring == 0 ? 0.3f : 0.0f));
				// THE GROUND LIES ON THE LEFT for one who looks at the floor from below: toward it is (Y, -X) here.
				const FVector2f Inward(Smooth.Y, -Smooth.X);
				const FVector3f Spot = InTheScript(At, Place.Z);
				float Rough = 17.0f * Shard(FVector3f(Spot.X, Spot.Y, Spot.Z * 0.8f), 88.0f, 11) + 6.0f * Shard(Spot, 30.0f, 12);
				Rough = FMath::Min(1.0f, Down[Ring] / 60.0f) * (Rough + (Down[Ring] > 95.0f ? 18.0f * Noise(At + FVector2f(FMath::FloorToFloat(Down[Ring] / 52.0f) * 911.0f), 210.0f, 9) : 0.0f));
				// ROUND A TIP OF GROUND the way back is shorter than the tip is round, or the side would fold through itself and stick out as fins.
				const FVector2f Before = MeanOf(Loop.Way, K - Reach, Reach), Behind = MeanOf(Loop.Way, K + Reach, Reach);
				const float Turn = FMath::Atan2(Before.Y * Behind.X - Before.X * Behind.Y, Before | Behind);
				const float Arc = FMath::Fmod(Loop.Far[Around(K + Reach)] - Loop.Far[Around(K - Reach)] + Loop.Whole, Loop.Whole);
				const float Most = Turn > 0.05f ? 0.6f * Arc / Turn : MAX_flt;
				// A PLATE GROWS NARROW DOWNWARD, like what is left of a hill.
				const float Under = Loop.bAdrift ? 0.11f * Loop.Whole * (Down[Ring] / TornDeepCm) : Back[Ring];
				Place += FVector3f(Inward * FMath::Min(Share * (Under + Rough), Most), 0.0f);
				Loop.Points[Ring * Count + K] = Place;
			}
		}
	});
	TArray<TUniquePtr<FMeshDescription>> Made;
	for (int32 Which = 0; Which < Chunks.Num(); ++Which)
	{
		Made.Add(MakeUnique<FMeshDescription>());
	}
	ParallelFor(Chunks.Num(), [&](int32 Which)
	{
		const FLoop& Loop = Loops[Chunks[Which].Loop];
		const int32 Count = Loop.Flat.Num(), From = Chunks[Which].From, Long = Chunks[Which].To - From;
		const auto PointAt = [&](int32 Ring, int32 K) { return Loop.Points[Ring * Count + (K % Count + Count) % Count]; };
		FShape Shape(*Made[Which]);
		// AWAY FROM THE GROUND: the line runs with the ground on one side and the corners run down from it, so the order says which way that is. One row of
		// faces more at both ends, for the corners' normals.
		TArray<FVector3f> Faces;
		Faces.SetNumUninitialized((Rings - 1) * (Long + 2));
		for (int32 Ring = 0; Ring + 1 < Rings; ++Ring)
		{
			for (int32 K = -1; K <= Long; ++K)
			{
				const FVector3f Falls = PointAt(Ring + 1, From + K + 1) - PointAt(Ring, From + K), Rises = PointAt(Ring, From + K + 1) - PointAt(Ring + 1, From + K);
				Faces[Ring * (Long + 2) + K + 1] = (Rises ^ Falls).GetSafeNormal();
			}
		}
		TArray<FVertexID> Vertices;
		Vertices.Init(FVertexID(INDEX_NONE), Rings * (Long + 1));
		const auto Vertex = [&](int32 Ring, int32 K)
		{
			FVertexID& Known = Vertices[Ring * (Long + 1) + K];
			if (Known.GetValue() == INDEX_NONE)
			{
				Known = Shape.Point(PointAt(Ring, From + K));
			}
			return Known;
		};
		for (int32 K = 0; K < Long; ++K)
		{
			// ONE THAT LOOKS STRAIGHT AWAY FROM THE CAMERA, which looks along +X, is never seen: the ground above hides it. At the sides of the screen the
			// camera sees past a corner, so what looks only half away stays.
			if (MeanOf(Loop.Way, From + K, 2).GetSafeNormal().Y <= -0.90f)
			{
				continue;
			}
			const FVector3f Along = FVector3f(Loop.Way[From + K], 0.0f).GetSafeNormal();
			for (int32 Ring = 0; Ring + 1 < Rings; ++Ring)
			{
				const FVector3f Own = Faces[Ring * (Long + 2) + K + 1];
				// SOFT WHERE TWO SIDES MEET AT LESS THAN FIFTY DEGREES, sharp elsewhere: broken stone.
				const auto Corner = [&](int32 CornerRing, int32 CornerK)
				{
					FVector3f Sum = FVector3f::ZeroVector;
					for (int32 R = FMath::Max(0, CornerRing - 1); R <= FMath::Min(Rings - 2, CornerRing); ++R)
					{
						for (int32 C = CornerK - 1; C <= CornerK; ++C)
						{
							const FVector3f& One = Faces[R * (Long + 2) + C + 1];
							Sum += (One | Own) > 0.64f ? One : FVector3f::ZeroVector;
						}
					}
					// The corner after the last is the first one with the picture run on.
					const float U = (From + CornerK < Count ? Loop.Far[From + CornerK] : Loop.Whole) * Loop.Times;
					return Shape.Corner(Vertex(CornerRing, CornerK), Sum.IsNearlyZero() ? Own : Sum.GetSafeNormal(), Along, FVector2f(U, FMath::Min(Down[CornerRing], 505.0f) / PictureCm));
				};
				const FVertexInstanceID A = Corner(Ring, K), B = Corner(Ring + 1, K), C = Corner(Ring + 1, K + 1), D = Corner(Ring, K + 1);
				// THE ENGINE DRAWS THE SIDE FROM WHICH THE CORNERS RUN CLOCKWISE: the order that is right for the normal is taken.
				const FVector3f Runs = (PointAt(Ring + 1, From + K) - PointAt(Ring, From + K)) ^ (PointAt(Ring + 1, From + K + 1) - PointAt(Ring, From + K));
				if ((Runs | Own) < 0.0f)
				{
					Shape.Triangle(A, B, C);
					Shape.Triangle(A, C, D);
				}
				else
				{
					Shape.Triangle(A, C, B);
					Shape.Triangle(A, D, C);
				}
			}
		}
	});
	TornTriangles = Tidied(Made, Shapes);
}

// WHAT FOLLOWS IS THE ENGINE'S: models and pictures.
namespace CataclysmTownSoil
{
	uint8 InAByte(float Part)
	{
		return static_cast<uint8>(FMath::Clamp(FMath::RoundToInt32(Part * 255.0f), 0, 255));
	}

	/** A picture of the floor that is not a colour, one point for each place, never mixed beyond its sides. */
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
		ParallelFor(Deep, [&](int32 Row)
		{
			for (int32 Index = Row * Wide; Index < (Row + 1) * Wide; ++Index)
			{
				Into[Index] = Written(Index);
			}
		});
		Mip.BulkData.Unlock();
		Made->UpdateResource();
		return Made;
	}
}

void FCataclysmTownSoil::Build(UObject* Owner, TConstArrayView<TUniquePtr<FMeshDescription>> Shapes, UMaterialInterface* Look, TArray<UStaticMesh*>& Models)
{
	// THE ENGINE'S OWN `UStaticMesh::BuildFromMeshDescriptions`, its fast way, in three parts: what belongs to the game's thread, what each shape needs for
	// itself, which is nearly all of the time and reads nothing but the shape, and the game's thread again.
	const int32 First = Models.Num();
	TArray<FMeshUVChannelInfo> Densities;
	Densities.SetNum(Shapes.Num());
	for (int32 Which = 0; Which < Shapes.Num(); ++Which)
	{
		UStaticMesh* const Model = NewObject<UStaticMesh>(Owner, NAME_None, RF_Transient);
		FStaticMaterial& Surface = Model->GetStaticMaterials().Emplace_GetRef(Look, ACataclysmOpenGround::MaterialSlot);
#if WITH_EDITORONLY_DATA
		Surface.ImportedMaterialSlotName = ACataclysmOpenGround::MaterialSlot;
#else
		(void)Surface;
#endif
		Model->bSupportRayTracing = false;
		Model->NeverStream = true;
		Model->bDoFastBuild = true;
		Model->SetRenderData(MakeUnique<FStaticMeshRenderData>());
		Model->GetRenderData()->AllocateLODResources(1);
		Model->GetRenderData()->LODResources[0].IndexBuffer.TrySetAllowCPUAccess(false);
		Models.Add(Model);
	}
	ParallelFor(Shapes.Num(), [&](int32 Which)
	{
		UStaticMesh* const Model = Models[First + Which];
		Model->BuildFromMeshDescription(*Shapes[Which], Model->GetRenderData()->LODResources[0]);
		Densities[Which] = ACataclysmOpenGround::DensityOf(*Shapes[Which], ACataclysmOpenGround::MaterialSlot);
	});
	for (int32 Which = 0; Which < Shapes.Num(); ++Which)
	{
		UStaticMesh* const Model = Models[First + Which];
		Model->GetStaticMaterials()[0].UVChannelData = Densities[Which];
		Model->InitResources();
		Model->GetRenderData()->Bounds = Shapes[Which]->GetBounds();
		Model->CalculateExtendedBounds();
		Model->GetRenderData()->ScreenSize[0].Default = 1.0f;
		Model->CreateBodySetup();
		if (Model->GetBodySetup())
		{
			Model->GetBodySetup()->InvalidatePhysicsData();
		}
#if WITH_EDITOR
		const FStaticMeshLODResources& Level = Model->GetRenderData()->LODResources[0];
		for (int32 Section = 0; Section < Level.Sections.Num(); ++Section)
		{
			FMeshSectionInfo Info;
			Info.MaterialIndex = Level.Sections[Section].MaterialIndex;
			Info.bEnableCollision = Level.Sections[Section].bEnableCollision;
			Info.bCastShadow = Level.Sections[Section].bCastShadow;
			Model->GetSectionInfoMap().Set(0, Section, Info);
		}
#endif
	}
}

void FCataclysmTownSoil::Dress(UMaterialInstanceDynamic& Look, const FVector& Origin) const
{
	using namespace CataclysmTownSoil;
	// HOW EACH NUMBER IS HELD, the ground's words in `tools/generate_void_town.py` undo.
	UTexture2D* const Fields = PictureOf(Wide, Deep, [this](int32 Index)
	{
		return FColor(InAByte((Line[Index] + 25.0f) / 100.0f), InAByte((Gone[Index] + 1.2f) / 3.0f), InAByte((Past[Index] - Reach[Index] + 50.0f) / 100.0f), InAByte(Inside[Index] / FarInsideCm));
	});
	UTexture2D* const Parts = PictureOf(Wide, Deep, [this](int32 Index) { return FColor(Whose[Index], Next[Index], InAByte((1.5f + Worn[Index]) / 2.5f), InAByte(Washed[Index])); });
	UTexture2D* const Layings = UTexture2D::CreateTransient(FMath::Max(1, Laid.Num()), 3, PF_A32B32G32R32F);
	if (!Fields || !Parts || !Layings || !Layings->GetPlatformData())
	{
		UE_LOG(LogCataclysm, Error, TEXT("The Void's town: the pictures of its ground could not be made"));
		return;
	}
	Layings->SRGB = false;
	Layings->Filter = TF_Nearest;
	Layings->AddressX = TA_Clamp;
	Layings->AddressY = TA_Clamp;
	FTexture2DMipMap& Mip = Layings->GetPlatformData()->Mips[0];
	FLinearColor* const Into = static_cast<FLinearColor*>(Mip.BulkData.Lock(LOCK_READ_WRITE));
	for (int32 Part = 0; Part < Laid.Num(); ++Part)
	{
		const FCataclysmTownPart& One = Laid[Part];
		// The fields' first point lies half a point inside their picture, and `At` is told from that picture's corner.
		const FVector2f At = FVector2f(One.At) + FVector2f(Room * CellCm + 0.5f * StepCm);
		Into[Part] = FLinearColor(static_cast<float>(One.Kind), At.X, At.Y, FMath::DegreesToRadians(One.TurnDegrees));
		Into[Part + Laid.Num()] = FLinearColor(One.Kind == ECataclysmTownLaying::Rows ? One.KerbCm : 0.0f, One.PaleCm.X, One.PaleCm.Y, One.PaleCm.Z);
		Into[Part + 2 * Laid.Num()] = FLinearColor(One.Scale, One.Tone, One.Warm, 0.0f);
	}
	Mip.BulkData.Unlock();
	Layings->UpdateResource();
	Look.SetTextureParameterValue(TEXT("Fields"), Fields);
	Look.SetTextureParameterValue(TEXT("Whose"), Parts);
	Look.SetTextureParameterValue(TEXT("Layings"), Layings);
	Look.SetScalarParameterValue(TEXT("FromX"), static_cast<float>(Origin.X) - Room * CellCm - 0.5f * StepCm);
	Look.SetScalarParameterValue(TEXT("FromY"), static_cast<float>(Origin.Y) - Room * CellCm - 0.5f * StepCm);
	Look.SetScalarParameterValue(TEXT("SpanX"), Wide * StepCm);
	Look.SetScalarParameterValue(TEXT("SpanY"), Deep * StepCm);
	Look.SetScalarParameterValue(TEXT("FloorAt"), static_cast<float>(Origin.Z));
	// A NUMBER THE MATERIAL CAN HOLD EXACTLY.
	Look.SetScalarParameterValue(TEXT("Seed"), static_cast<float>(Seed & 0xFFFF));
}
