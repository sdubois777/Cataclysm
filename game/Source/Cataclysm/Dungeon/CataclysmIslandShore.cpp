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

		/** How wide its worn edge is where it begins and where it ends. */
		double RimCm[2] = {};
	};

	/** Every place moved to the middle of what lies within `Reach` places of it, the near ones counting more. */
	TArray<FVector2D> Smoothed(const TArray<FVector2D>& Line, int32 Reach)
	{
		const int32 Many = Line.Num();
		TArray<FVector2D> Soft;
		Soft.SetNumZeroed(Many);
		const double Whole = static_cast<double>(Reach + 1) * (Reach + 1);
		for (int32 At = 0; At < Many; ++At)
		{
			for (int32 By = -Reach; By <= Reach; ++By)
			{
				Soft[At] += Line[(At + By + Many * 8) % Many] * ((Reach + 1 - FMath::Abs(By)) / Whole);
			}
		}
		return Soft;
	}

	/**
	 * Where the drawn rock ends along one shore. THE SQUARES OF THE FLOOR MUST NOT BE SEEN IN IT, and it must cover all walked
	 * ground: so the line is smoothed again and again and pushed outward each time, never inside what must be covered and never
	 * farther than its place allows. In the squares' inner corners that leaves rock nobody can walk on.
	 */
	void RoundOff(const FCataclysmFloorPlan& Plan, TFunctionRef<bool(const FIntPoint&)> IsRock, TArray<FCataclysmShorePoint>& Line, int32 Seed)
	{
		constexpr int32 GroundReach = 14;
		constexpr int32 BrinkReach = 8;
		constexpr int32 TouchReach = 8;
		constexpr int32 Rounds = 6;
		constexpr double PushCm = 17.0;
		constexpr double MostCm = 150.0;
		const double Cell = FCataclysmFloorGenerator::CellSizeCm;
		const FVector Corner = ACataclysmOpenGround::FromTheMiddle(Plan, 0.0, 0.0);
		const int32 Many = Line.Num();
		TArray<FVector2D> Ground;
		Ground.Reserve(Many);
		for (const FCataclysmShorePoint& Point : Line)
		{
			Ground.Add(Point.Ground);
		}
		TArray<bool> Touches;
		for (int32 At = 0; At < Many; ++At)
		{
			bool bNear = false;
			for (int32 By = -TouchReach; By <= TouchReach; ++By)
			{
				bNear = bNear || Line[(At + By + Many * 8) % Many].bAtATouch;
			}
			Touches.Add(bNear);
		}
		const TArray<FVector2D> Soft = Smoothed(Ground, GroundReach);
		TArray<double> Least, Most, Past;
		for (int32 At = 0; At < Many; ++At)
		{
			FCataclysmShorePoint& Point = Line[At];
			const FVector2D Ahead = (Soft[(At + 2) % Many] - Soft[(At + Many - 2) % Many]).GetSafeNormal();
			Point.Out = FVector2D(Ahead.Y, -Ahead.X);
			const auto Covers = [&](double By)
			{
				const FVector2D There = Soft[At] + Point.Out * (By - FCataclysmIslandShore::LeastPastTheGroundCm);
				return !IsRock(FIntPoint(FMath::FloorToInt32((There.X - Corner.X) / Cell), FMath::FloorToInt32((There.Y - Corner.Y) / Cell)));
			};
			double Needed = 8.0;
			while (!Point.bAtATouch && Needed < MostCm && !Covers(Needed))
			{
				Needed += 4.0;
			}
			Point.bAtATouch = Touches[At];
			// THE SAME PLACE ALWAYS HAS THE SAME SHORE: the noise is asked by the place.
			const double Wide = 88.0 + 150.0 * FMath::PerlinNoise2D(Soft[At] / 520.0) + 50.0 * FMath::PerlinNoise2D(Soft[At] / 190.0 + FVector2D(3.1, 5.7));
			const double Allowed = Point.bUnderIron ? Needed : FMath::Max(Needed, Point.bAtATouch ? 12.0 : FMath::Clamp(Wide, 28.0, MostCm));
			Least.Add(Needed);
			Most.Add(Allowed);
			Past.Add(FMath::Clamp(60.0, Needed, Allowed));
		}
		for (int32 Round = 0; Round < Rounds; ++Round)
		{
			TArray<FVector2D> Brink;
			Brink.Reserve(Many);
			for (int32 At = 0; At < Many; ++At)
			{
				Brink.Add(Soft[At] + Line[At].Out * Past[At]);
			}
			Brink = Smoothed(Brink, BrinkReach);
			for (int32 At = 0; At < Many; ++At)
			{
				Past[At] = FMath::Clamp(FVector2D::DotProduct(Brink[At] - Soft[At], Line[At].Out) + PushCm, Least[At], Most[At]);
			}
		}
		for (int32 At = 0; At < Many; ++At)
		{
			FCataclysmShorePoint& Point = Line[At];
			if (!Point.bUnderIron && !Point.bAtATouch)
			{
				// WHERE ONE PIECE HAS BROKEN OFF and the next has not, the brink has a step, and each piece's own edge is slanted: a
				// smooth wave does not look like broken rock.
				const double Along = (At * FCataclysmIslandShore::StepCm + 70.0 * FMath::PerlinNoise2D(Soft[At] / 210.0)) / 135.0;
				const int32 Piece = FMath::FloorToInt32(Along);
				FRandomStream Broken(Seed * 977 + Piece * 131 + 7);
				const double Begins = Broken.FRandRange(0.0f, 42.0f);
				const double Ends = Broken.FRandRange(0.0f, 42.0f);
				Past[At] += FMath::Lerp(Begins, Ends, Along - Piece);
			}
			while (Past[At] > Least[At] && FVector2D::Distance(Soft[At] + Point.Out * Past[At], Point.Ground) > FCataclysmIslandShore::MostPastTheGroundCm)
			{
				Past[At] -= 4.0;
			}
			Point.Brink = Soft[At] + Point.Out * Past[At];
		}
	}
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
			TArray<int32> Here;
			Starting.MultiFind(Bits[Each].From, Here);
			const FVector From = ACataclysmOpenGround::FromTheMiddle(Plan, Bits[Each].From.X, Bits[Each].From.Y);
			const FVector To = ACataclysmOpenGround::FromTheMiddle(Plan, Bits[Each].To.X, Bits[Each].To.Y);
			for (int32 Part = 0; Part < PerSide; ++Part)
			{
				FCataclysmShorePoint& Point = Line.AddDefaulted_GetRef();
				Point.Ground = FVector2D(FMath::Lerp(From, To, static_cast<double>(Part) / PerSide));
				Point.bUnderIron = Bits[Each].bUnderIron;
				Point.bAtATouch = Part == 0 && Here.Num() > 1;
				Point.Along = (Line.Num() - 1) * StepCm;
			}
		}

		RoundOff(Plan, IsRock, Line, First);
	}
	return Lines;
}

UStaticMesh* FCataclysmIslandShore::MakeModel(UObject* Owner, const TArray<FCataclysmShorePoint>& Line, float LavaBelowCm,
											  int32 Seed, UMaterialInterface* Material, UMaterialInterface* Upper)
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
		Stone.Lift = Stream.FRandRange(-4.0f, 1.2f);
		Stone.Tone = Stream.FRandRange(0.42f, 0.62f);
		Stone.Ash = Stream.FRandRange(0.0f, 0.3f);
		// AS WIDE AS A FINGER OR AS A FOOT, and slanted.
		for (double& Rim : Stone.RimCm)
		{
			Rim = 3.0 + 27.0 * FMath::Square(Stream.FRand());
		}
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
	constexpr int32 Before = 3;
	constexpr int32 Bands = UE_ARRAY_COUNT(Rows) + Before - 1;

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
		const double Top = Point.bUnderIron ? -9.0 : 0.6;
		const double AtTheBrink = Point.bUnderIron ? -9.0 : 0.6 + Own.Lift;
		const double Inward = 14.0 + 13.0 * (1.0 + FMath::PerlinNoise1D(static_cast<float>(Point.Along / 55.0 + Seed % 97)));
		const FVector Inner = Brink - Out * (FVector2D::Distance(Point.Brink, Point.Ground) + Inward);
		Points[0][At] = Inner + FVector(0.0, 0.0, Point.bUnderIron ? -14.0 : -1.5);
		Points[1][At] = Inner + Out * 5.0 + FVector(0.0, 0.0, Top);
		// THE WORN EDGE: bare rock right at the brink, as wide as its stone says. All that lies behind it wears the ground's own look, so
		// the ground's cracks and ash run on over it.
		const double Ends = Stones.IsValidIndex(Stone + 1) ? Stones[Stone + 1].Start : Whole;
		const double Part = FMath::Clamp((Point.Along - Own.Start) / FMath::Max(Ends - Own.Start, 1.0), 0.0, 1.0);
		const double Widest = FVector2D::Distance(Point.Brink, Point.Ground) + Inward - 14.0;
		const double Rim = Point.bUnderIron ? 3.0 : FMath::Clamp(FMath::Lerp(Own.RimCm[0], Own.RimCm[1], Part), 3.0, FMath::Max(3.0, Widest));
		Points[2][At] = Brink - Out * (Rim + 6.0) + FVector(0.0, 0.0, Top);
		const double Chip = 3.0 * FMath::PerlinNoise1D(static_cast<float>(Point.Along / 31.0 + 0.5));
		for (int32 Row = 0; Row < UE_ARRAY_COUNT(Rows); ++Row)
		{
			const FRow& Each = Rows[Row];
			const double Push = Each.Push == INDEX_NONE ? Chip : Own.Push[Each.Push] + 3.0 * Chip;
			// THE FIRST ROW LIES A LITTLE INSIDE THE BRINK: between it and the second the edge is worn round.
			Points[Row + Before][At] = Row == 0
				? Brink - Out * Rim + FVector(0.0, 0.0, AtTheBrink)
				: Brink + Out * (Each.OutCm + Push) + FVector(0.0, 0.0, Each.Up + (Row < 3 ? AtTheBrink - 3.0 : 0.0));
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
	// ITS LEVEL TOP IS THE GROUND GOING ON: what lies inside the brink wears the ground's look.
	constexpr int32 LevelBands = 3;
	const FPolygonGroupID Level = Shape.CreatePolygonGroup();
	Attributes.GetPolygonGroupMaterialSlotNames()[Level] = ACataclysmOpenGround::UpperSlot;
	TVertexAttributesRef<FVector3f> Positions = Attributes.GetVertexPositions();
	TVertexInstanceAttributesRef<FVector3f> Normals = Attributes.GetVertexInstanceNormals();
	TVertexInstanceAttributesRef<FVector3f> Tangents = Attributes.GetVertexInstanceTangents();
	TVertexInstanceAttributesRef<float> Signs = Attributes.GetVertexInstanceBinormalSigns();
	TVertexInstanceAttributesRef<FVector2f> UVs = Attributes.GetVertexInstanceUVs();
	TVertexInstanceAttributesRef<FVector4f> Colors = Attributes.GetVertexInstanceColors();

	constexpr double PictureCm = 200.0;
	// THE EDGE IS ONLY A LITTLE LIGHTER THAN THE GROUND, and sooty in places. At its stones' full tone it was at 103 of 255 beside ground at 67, and
	// drew a line round every island.
	constexpr double EdgesShareOfTone = 0.55;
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
				const float Light = Band <= Before ? 1.0f : Band == Before + 1 ? 0.9f - 0.2f * Row : 0.7f - 0.1f * (Band - Before - 2 + Row);
				const float Ash = Band <= Before ? static_cast<float>(Own.Ash) : 0.0f;
				const double Soot = 0.45 * FMath::Max(0.0f, FMath::PerlinNoise1D(static_cast<float>(Line[At].Along / 70.0 + 0.3 + Seed % 89)));
				const double Tone = Own.Tone * (Band <= Before ? EdgesShareOfTone * (1.0 - Soot) : 1.0);
				// THE ENGINE WRITES A CORNER'S COLOUR as a picture for the eye; the material reads the number as it is written.
				Colors[Corner] = FVector4f(FLinearColor(FColor(FMath::RoundToInt32(Tone * 255.0), FMath::RoundToInt32(Light * 255.0f),
															   FMath::RoundToInt32(Ash * 255.0f), 255)));
				Made[Row].Add(Corner);
			}
		}
		for (int32 At = 0; At < Many; ++At)
		{
			Shape.CreateTriangle(Band < LevelBands ? Level : Group, MakeArrayView<const FVertexInstanceID>({Made[0][At], Made[0][At + 1], Made[1][At]}));
			Shape.CreateTriangle(Band < LevelBands ? Level : Group, MakeArrayView<const FVertexInstanceID>({Made[0][At + 1], Made[1][At + 1], Made[1][At]}));
		}
		Down += High;
	}
	return ACataclysmOpenGround::BuildModel(Owner, Shape, Material, Upper ? Upper : Material);
}
