// Copyright Stephen Dubois. All Rights Reserved.

#include "Dungeon/CataclysmIslandShore.h"

#include "Dungeon/CataclysmFloorGenerator.h"
#include "Dungeon/CataclysmFloorPlan.h"
#include "Dungeon/CataclysmOpenGround.h"
#include "StaticMeshAttributes.h"

namespace CataclysmIslandShore
{
	/** The four sides of a cell, walked against the clock: the ground lies on the left, `Out` on the right. */
	struct FSideOfACell
	{
		FIntPoint Out;
		FIntPoint From;
		FIntPoint To;
	};
	const FSideOfACell SidesOfACell[4] = {{FIntPoint(1, 0), FIntPoint(1, 0), FIntPoint(1, 1)},
										  {FIntPoint(0, 1), FIntPoint(1, 1), FIntPoint(0, 1)},
										  {FIntPoint(-1, 0), FIntPoint(0, 1), FIntPoint(0, 0)},
										  {FIntPoint(0, -1), FIntPoint(0, 0), FIntPoint(1, 0)}};

	struct FBit
	{
		FIntPoint From;
		FIntPoint To;
		FIntPoint Out;
		bool bUnderIron = false;
		bool bTaken = false;
	};

	/** The rock's stones: how one differs from the next. */
	struct FStoneOfAShore
	{
		double Start = 0.0;
		double Lift = 0.0;
		double Tone = 0.5;
		double Ash = 0.5;
		double Push[4] = {};
	};
}

TArray<TArray<FCataclysmShorePoint>> FCataclysmIslandShore::LinesOf(const FCataclysmFloorPlan& Plan)
{
	using namespace CataclysmIslandShore;
	const FCataclysmIslandPlan& Islands = Plan.Islands;
	const double Cell = FCataclysmFloorGenerator::CellSizeCm;

	TArray<bool> Iron;
	Iron.Init(false, Islands.Cells.Num());
	for (const FCataclysmIslandRoad& Road : Islands.Roads)
	{
		for (int32 Y = Road.Cells.Min.Y; Road.bIron && Y < Road.Cells.Max.Y; ++Y)
		{
			for (int32 X = Road.Cells.Min.X; X < Road.Cells.Max.X; ++X)
			{
				const int32 Index = Plan.IndexOf(FIntPoint(X, Y));
				if (Index != INDEX_NONE && Islands.Cells[Index] == ECataclysmIslandCell::Road)
				{
					Iron[Index] = true;
				}
			}
		}
	}
	const auto IsRock = [&](const FIntPoint& At)
	{
		const int32 Index = Plan.IndexOf(At);
		return Index != INDEX_NONE && Islands.Cells[Index] != ECataclysmIslandCell::Lava && !Iron[Index];
	};

	// EVERY SIDE WHERE ROCK ENDS, found again by the corner it starts at.
	TArray<FBit> Bits;
	TMultiMap<FIntPoint, int32> Starting;
	for (int32 Index = 0; Index < Islands.Cells.Num(); ++Index)
	{
		const FIntPoint Here = Plan.CellAt(Index);
		for (const FSideOfACell& Side : SidesOfACell)
		{
			if (IsRock(Here) && !IsRock(Here + Side.Out))
			{
				const int32 Beside = Plan.IndexOf(Here + Side.Out);
				Starting.Add(Here + Side.From, Bits.Num());
				Bits.Add({Here + Side.From, Here + Side.To, Side.Out, Beside != INDEX_NONE && Iron[Beside]});
			}
		}
	}

	TArray<TArray<FCataclysmShorePoint>> Lines;
	const int32 PerSide = FMath::RoundToInt32(Cell / StepCm);
	for (int32 First = 0; First < Bits.Num(); ++First)
	{
		if (Bits[First].bTaken)
		{
			continue;
		}
		TArray<int32> Way;
		for (int32 Now = First; Now != INDEX_NONE && !Bits[Now].bTaken;)
		{
			Bits[Now].bTaken = true;
			Way.Add(Now);
			TArray<int32> Next;
			Starting.MultiFind(Bits[Now].To, Next);
			int32 Chosen = INDEX_NONE;
			for (const int32 Each : Next)
			{
				// WHERE TWO ROCKS TOUCH AT A CORNER the line stays with the one it came round: it turns left.
				const FIntPoint Ahead = Bits[Now].To - Bits[Now].From;
				const FIntPoint After = Bits[Each].To - Bits[Each].From;
				if (!Bits[Each].bTaken && (Chosen == INDEX_NONE || Ahead.X * After.Y - Ahead.Y * After.X > 0))
				{
					Chosen = Each;
				}
			}
			Now = Chosen;
		}

		TArray<FCataclysmShorePoint>& Line = Lines.AddDefaulted_GetRef();
		Line.Reserve(Way.Num() * PerSide);
		for (const int32 Each : Way)
		{
			const FVector From = ACataclysmOpenGround::FromTheMiddle(Plan, Bits[Each].From.X, Bits[Each].From.Y);
			const FVector To = ACataclysmOpenGround::FromTheMiddle(Plan, Bits[Each].To.X, Bits[Each].To.Y);
			for (int32 Part = 0; Part < PerSide; ++Part)
			{
				FCataclysmShorePoint& Point = Line.AddDefaulted_GetRef();
				Point.Ground = FVector2D(FMath::Lerp(From, To, static_cast<double>(Part) / PerSide));
				Point.bUnderIron = Bits[Each].bUnderIron;
				Point.Along = (Line.Num() - 1) * StepCm;
			}
		}

		// ITS CORNERS ROUNDED: every place moves to the middle of what lies within 1.75 metres of it along the shore.
		constexpr int32 Reach = 7;
		const int32 Many = Line.Num();
		TArray<FVector2D> Soft;
		Soft.SetNumZeroed(Many);
		for (int32 At = 0; At < Many; ++At)
		{
			double Whole = 0.0;
			for (int32 By = -Reach; By <= Reach; ++By)
			{
				const double Weight = Reach + 1 - FMath::Abs(By);
				Soft[At] += Line[(At + By + Many) % Many].Ground * Weight;
				Whole += Weight;
			}
			Soft[At] /= Whole;
		}
		for (int32 At = 0; At < Many; ++At)
		{
			FCataclysmShorePoint& Point = Line[At];
			const FVector2D Ahead = (Soft[(At + 2) % Many] - Soft[(At + Many - 2) % Many]).GetSafeNormal();
			Point.Out = FVector2D(Ahead.Y, -Ahead.X);
			// THE SAME PLACE ALWAYS HAS THE SAME SHORE: the noise is asked by the place.
			const double Uneven = 26.0 * FMath::PerlinNoise2D(Soft[At] / 330.0) + 16.0 * FMath::PerlinNoise2D(Soft[At] / 90.0 + FVector2D(7.3, 1.9));
			double Past = Point.bUnderIron ? 8.0 : FMath::Clamp(26.0 + Uneven, 6.0, 60.0);
			const auto IsPastTheGround = [&](double By)
			{
				const FVector2D There = Soft[At] + Point.Out * (By - LeastPastTheGroundCm);
				const FVector Corner = ACataclysmOpenGround::FromTheMiddle(Plan, 0.0, 0.0);
				return !IsRock(FIntPoint(FMath::FloorToInt32((There.X - Corner.X) / Cell), FMath::FloorToInt32((There.Y - Corner.Y) / Cell)));
			};
			while (Past < MostPastTheGroundCm && !IsPastTheGround(Past))
			{
				Past += 4.0;
			}
			Point.Brink = Soft[At] + Point.Out * Past;
		}
	}
	return Lines;
}

UStaticMesh* FCataclysmIslandShore::MakeModel(UObject* Owner, const TArray<FCataclysmShorePoint>& Line, float LavaBelowCm,
											  int32 Seed, UMaterialInterface* Material)
{
	using namespace CataclysmIslandShore;
	const int32 Many = Line.Num();
	if (Many < 8)
	{
		return nullptr;
	}

	// ITS STONES, 50 to 150 cm long: each lies a little higher or lower and further in or out than the next.
	FRandomStream Stream(Seed);
	TArray<FStoneOfAShore> Stones;
	const double Whole = Many * StepCm;
	for (double Start = 0.0; Start < Whole - 40.0; Start += Stream.FRandRange(50.0f, 150.0f))
	{
		FStoneOfAShore& Stone = Stones.AddDefaulted_GetRef();
		Stone.Start = Start;
		Stone.Lift = Stream.FRandRange(-1.4f, 2.2f);
		Stone.Tone = Stream.FRandRange(0.42f, 0.62f);
		Stone.Ash = Stream.FRandRange(0.25f, 0.8f);
		for (double& Push : Stone.Push)
		{
			Push = Stream.FRandRange(-9.0f, 20.0f);
		}
	}

	// THE ROCK FROM THE GROUND TO THE LAVA, in bands. Each band has corners of its own, so the brink stays sharp.
	struct FRow
	{
		double OutCm;
		double Up;
		int32 Push;
	};
	const double Deep = LavaBelowCm;
	const FRow Rows[] = {{0.0, 1.0, INDEX_NONE}, {0.0, 0.0, INDEX_NONE}, {3.0, -10.0, INDEX_NONE}, {4.0, -0.30 * Deep, 0},
						 {8.0, -0.55 * Deep, 1}, {20.0, -0.80 * Deep, 2}, {48.0, -Deep - 12.0, 3}};
	constexpr int32 Bands = UE_ARRAY_COUNT(Rows) + 1;

	TArray<FVector> Points[Bands + 1];
	for (TArray<FVector>& Row : Points)
	{
		Row.SetNumUninitialized(Many);
	}
	TArray<int32> StoneAt;
	StoneAt.SetNumUninitialized(Many);
	for (int32 At = 0, Stone = 0; At < Many; ++At)
	{
		const FCataclysmShorePoint& Point = Line[At];
		while (Stones.IsValidIndex(Stone + 1) && Point.Along >= Stones[Stone + 1].Start)
		{
			++Stone;
		}
		StoneAt[At] = Stone;
		const FStoneOfAShore& Own = Stones[Stone];
		const FVector Out(Point.Out, 0.0);
		const FVector Brink(Point.Brink, 0.0);
		// UNDER AN IRON ROAD the rock keeps below the plates.
		const double Top = Point.bUnderIron ? -9.0 : 3.0 + Own.Lift;
		const double Inward = 14.0 + 13.0 * (1.0 + FMath::PerlinNoise1D(static_cast<float>(Point.Along / 55.0 + Seed % 97)));
		const FVector Inner = Brink - Out * (FVector2D::Distance(Point.Brink, Point.Ground) + Inward);
		Points[0][At] = Inner + FVector(0.0, 0.0, Point.bUnderIron ? -14.0 : -1.5);
		Points[1][At] = Inner + Out * 5.0 + FVector(0.0, 0.0, Top);
		const double Chip = 3.0 * FMath::PerlinNoise1D(static_cast<float>(Point.Along / 31.0 + 0.5));
		for (int32 Row = 0; Row < UE_ARRAY_COUNT(Rows); ++Row)
		{
			const FRow& Each = Rows[Row];
			const double Push = Each.Push == INDEX_NONE ? Chip : Own.Push[Each.Push] + 3.0 * Chip;
			// THE FIRST ROW LIES A LITTLE INSIDE THE BRINK: between it and the second the edge is worn round.
			Points[Row + 2][At] = Row == 0
				? Brink - Out * 6.0 + FVector(0.0, 0.0, Top)
				: Brink + Out * (Each.OutCm + Push) + FVector(0.0, 0.0, Each.Up + (Row < 3 ? Top - 3.0 : 0.0));
		}
	}

	FMeshDescription Shape;
	FStaticMeshAttributes Attributes(Shape);
	Attributes.Register();
	const int32 Corners = Bands * 2 * (Many + 1);
	Shape.ReserveNewVertices(Corners);
	Shape.ReserveNewVertexInstances(Corners);
	Shape.ReserveNewTriangles(Bands * 2 * Many);
	const FPolygonGroupID Group = Shape.CreatePolygonGroup();
	Attributes.GetPolygonGroupMaterialSlotNames()[Group] = ACataclysmOpenGround::MaterialSlot;
	TVertexAttributesRef<FVector3f> Positions = Attributes.GetVertexPositions();
	TVertexInstanceAttributesRef<FVector3f> Normals = Attributes.GetVertexInstanceNormals();
	TVertexInstanceAttributesRef<FVector3f> Tangents = Attributes.GetVertexInstanceTangents();
	TVertexInstanceAttributesRef<float> Signs = Attributes.GetVertexInstanceBinormalSigns();
	TVertexInstanceAttributesRef<FVector2f> UVs = Attributes.GetVertexInstanceUVs();
	TVertexInstanceAttributesRef<FVector4f> Colors = Attributes.GetVertexInstanceColors();

	constexpr double PictureCm = 200.0;
	double Down = 0.0;
	for (int32 Band = 0; Band < Bands; ++Band)
	{
		const double High = FVector::Distance(Points[Band][0], Points[Band + 1][0]);
		TArray<FVertexInstanceID> Made[2];
		for (int32 Row = 0; Row < 2; ++Row)
		{
			Made[Row].Reserve(Many + 1);
			for (int32 Each = 0; Each <= Many; ++Each)
			{
				const int32 At = Each % Many;
				const FVector Ahead = (Points[Band + Row][(At + 1) % Many] - Points[Band + Row][(At + Many - 1) % Many]).GetSafeNormal();
				const FVector Across = Points[Band + 1][At] - Points[Band][At];
				const FVector Normal = FVector::CrossProduct(Ahead, Across).GetSafeNormal(UE_SMALL_NUMBER, FVector::UpVector);
				const FVertexID Vertex = Shape.CreateVertex();
				Positions[Vertex] = FVector3f(Points[Band + Row][At]);
				const FVertexInstanceID Corner = Shape.CreateVertexInstance(Vertex);
				// THE LAVA LIES ON THE RIGHT, so ahead times across looks down and in; the rock looks the other way.
				Normals[Corner] = FVector3f(-Normal);
				Tangents[Corner] = FVector3f(Ahead);
				Signs[Corner] = -1.0f;
				UVs.Set(Corner, 0, FVector2f(static_cast<float>(Each * StepCm / PictureCm), static_cast<float>((Down + Row * High) / PictureCm)));
				const FStoneOfAShore& Own = Stones[StoneAt[At]];
				const float Light = Band < 3 ? 1.0f : Band == 3 ? 0.9f - 0.2f * Row : 0.7f - 0.1f * (Band - 4 + Row);
				const float Ash = Band < 3 ? static_cast<float>(Own.Ash) : 0.0f;
				// THE ENGINE WRITES A CORNER'S COLOUR as a picture for the eye; the material reads the number as it is written.
				Colors[Corner] = FVector4f(FLinearColor(FColor(FMath::RoundToInt32(Own.Tone * 255.0), FMath::RoundToInt32(Light * 255.0f),
															   FMath::RoundToInt32(Ash * 255.0f), 255)));
				Made[Row].Add(Corner);
			}
		}
		for (int32 At = 0; At < Many; ++At)
		{
			Shape.CreateTriangle(Group, MakeArrayView<const FVertexInstanceID>({Made[0][At], Made[0][At + 1], Made[1][At]}));
			Shape.CreateTriangle(Group, MakeArrayView<const FVertexInstanceID>({Made[0][At + 1], Made[1][At + 1], Made[1][At]}));
		}
		Down += High;
	}
	return ACataclysmOpenGround::BuildModel(Owner, Shape, Material);
}
