// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "CataclysmOpenGroundFixture.h"
#include "Dungeon/CataclysmFloorGenerator.h"
#include "Dungeon/CataclysmTownGround.h"
#include "Dungeon/CataclysmTownSoil.h"
#include "Dungeon/CataclysmTownSown.h"
#include "Engine/StaticMesh.h"
#include "MeshDescription.h"
#include "StaticMeshAttributes.h"
#include "StaticMeshResources.h"

/**
 * The ground of the Void's town as shapes and numbers: how far it reaches, that it has no hole but its cracks, and that its sides look outward.
 *
 * WHAT THESE CANNOT SAY. Nothing is drawn here: whether it looks like old paving over a depth is for the pictures of `tools/void_town_floor.py`.
 */
namespace CataclysmTownSoilTest
{
	FCataclysmTownLayout LayoutOf(int32 Seed)
	{
		return FCataclysmTownLayout::Of(CataclysmOpenGroundFixture::Made(ECataclysmFloorLayout::VoidTown, Seed));
	}

	/** Whether a point lies on a plate that hangs beside the town: nobody walks there and no limit holds. */
	bool IsAdrift(const FCataclysmTownSoil& Soil, int32 Index)
	{
		return Soil.Whose[Index] != 0 && Soil.Laid[Soil.Whose[Index] - 1].bAdrift;
	}

	float NearestLine(const FCataclysmTownSoil& Soil, const FVector2f& Place)
	{
		const FVector2f At = (Place - Soil.PlaceOf(0, 0)) / FCataclysmTownSoil::StepCm;
		return Soil.Line[Soil.IndexOf(FMath::Clamp(FMath::RoundToInt32(At.X), 0, Soil.PointsWide() - 1), FMath::Clamp(FMath::RoundToInt32(At.Y), 0, Soil.PointsDeep() - 1))];
	}

	float LineBetween(const FCataclysmTownSoil& Soil, const FVector2f& Place)
	{
		const FVector2f At = (Place - Soil.PlaceOf(0, 0)) / FCataclysmTownSoil::StepCm;
		const int32 X = FMath::Clamp(FMath::FloorToInt32(At.X), 0, Soil.PointsWide() - 2), Y = FMath::Clamp(FMath::FloorToInt32(At.Y), 0, Soil.PointsDeep() - 2);
		const auto Of = [&](int32 AddX, int32 AddY) { return Soil.Line[Soil.IndexOf(X + AddX, Y + AddY)]; };
		return FMath::Lerp(FMath::Lerp(Of(0, 0), Of(1, 0), At.X - X), FMath::Lerp(Of(0, 1), Of(1, 1), At.X - X), At.Y - Y);
	}

	/** Every triangle of the models as the engine will draw it. */
	void EachTriangle(const TArray<UStaticMesh*>& Models, TFunctionRef<void(const FVector3f&, const FVector3f&, const FVector3f&)> Told)
	{
		for (const UStaticMesh* const Model : Models)
		{
			const FStaticMeshLODResources& Drawn = Model->GetRenderData()->LODResources[0];
			const FIndexArrayView Order = Drawn.IndexBuffer.GetArrayView();
			const FPositionVertexBuffer& Points = Drawn.VertexBuffers.PositionVertexBuffer;
			for (int32 First = 0; First + 2 < Order.Num(); First += 3)
			{
				Told(Points.VertexPosition(Order[First]), Points.VertexPosition(Order[First + 1]), Points.VertexPosition(Order[First + 2]));
			}
		}
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmTownSoilLimitsTest,
	"Cataclysm.TownSoil.TheGroundReachesPastEveryWalkedSideAndNeverTooFar",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Two hundred floors as they are played. Wherever a body can stand and up to 10 cm past it there is ground, except in a crack; a crack is at most 30 cm wide; nothing is drawn
 * more than 150 cm past the line where a body is stopped, no paving more than 60 cm past it, and what lies beyond 60 cm has sunk by 13 cm or more.
 */
bool FCataclysmTownSoilLimitsTest::RunTest(const FString&)
{
	using namespace CataclysmTownSoilTest;
	int32 Short = 0, Far = 0, Level = 0, Sunk = 0, Paved = 0, Cracks = 0, Edge = 0, PlatesNear = 0, Plates = 0;
	for (int32 Seed = 1; Seed <= 200; ++Seed)
	{
		const FCataclysmTownLayout Layout = LayoutOf(Seed);
		const FCataclysmTownSoil Soil = FCataclysmTownSoil::Of(Layout);
		for (int32 Index = 0; Index < Soil.Line.Num(); ++Index)
		{
			if (IsAdrift(Soil, Index))
			{
				continue;
			}
			const bool bDrawn = Soil.Line[Index] > 0.0f;
			const float Past = Soil.Past[Index];
			// A crack's side is broken by up to 7 cm into it.
			const bool bInACrack = Soil.Crack[Index] < 4.5f;
			Short += !bDrawn && Past <= 10.0f && !bInACrack ? 1 : 0;
			Cracks += !bDrawn && Past <= 0.0f ? 1 : 0;
			Edge += bDrawn && Past > 0.0f ? 1 : 0;
			Far += bDrawn && Past > FCataclysmTownSoil::MostPastCm ? 1 : 0;
			Level += bDrawn && Past > FCataclysmTownSoil::MostPavedCm && Soil.Height[Index] > -13.0f ? 1 : 0;
			Sunk += Past <= 0.0f && Soil.Height[Index] < 0.0f ? 1 : 0;
			// A stone lies where its middle does, and is up to 9 cm longer than that.
			Paved += Soil.Reach[Index] + 9.0f > FCataclysmTownSoil::MostPavedCm + 0.01f ? 1 : 0;
		}
		// EVERY PLATE keeps away from every cell of ground, by more than a leap.
		for (int32 Index = 0; Index < Soil.Line.Num(); ++Index)
		{
			if (Soil.Line[Index] <= 0.0f || !IsAdrift(Soil, Index))
			{
				continue;
			}
			++Plates;
			const FVector2f At = Soil.PlaceOf(Index % Soil.PointsWide(), Index / Soil.PointsWide()) / FCataclysmTownSoil::CellCm;
			for (int32 Y = FMath::Max(0, FMath::FloorToInt32(At.Y) - 1); Y <= FMath::Min(Layout.Deep - 1, FMath::FloorToInt32(At.Y) + 1); ++Y)
			{
				for (int32 X = FMath::Max(0, FMath::FloorToInt32(At.X) - 1); X <= FMath::Min(Layout.Wide - 1, FMath::FloorToInt32(At.X) + 1); ++X)
				{
					const FVector2f Off(FMath::Max3(X - At.X, At.X - X - 1.0f, 0.0f), FMath::Max3(Y - At.Y, At.Y - Y - 1.0f, 0.0f));
					PlatesNear += Layout.Cells[X + Y * Layout.Wide] != FCataclysmTownLayout::Depth && Off.Size() * FCataclysmTownSoil::CellCm < FCataclysmTownSoil::PlatesAwayCm ? 1 : 0;
				}
			}
		}
	}
	AddInfo(FString::Printf(TEXT("%d points of ground past the line where a body is stopped, %d points of a crack inside it"), Edge, Cracks));
	TestEqual(TEXT("Places nearer than 10 cm past the line with no ground and no crack"), Short, 0);
	TestEqual(TEXT("Places of ground more than 150 cm past the line"), Far, 0);
	TestEqual(TEXT("Places more than 60 cm past the line that have not sunk by 13 cm"), Level, 0);
	TestEqual(TEXT("Places under a body's feet that have sunk"), Sunk, 0);
	TestEqual(TEXT("Places where paving may reach more than 60 cm past the line"), Paved, 0);
	TestEqual(TEXT("Places of a plate less than three metres from the ground"), PlatesNear, 0);
	TestTrue(TEXT("Plates hang there"), Plates > 1000);
	TestTrue(TEXT("Ground is drawn past the line"), Edge > 1000);
	TestTrue(TEXT("There are cracks"), Cracks > 100);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmTownSoilShapeTest,
	"Cataclysm.TownSoil.TheGroundIsWholeAndItsTornSideLooksOutward",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** The models of four floors: every triangle of ground is seen from above, an edge with one triangle lies at the torn line, and the torn side looks out. */
bool FCataclysmTownSoilShapeTest::RunTest(const FString&)
{
	using namespace CataclysmTownSoilTest;
	for (int32 Seed = 1; Seed <= 4; ++Seed)
	{
		const FCataclysmTownSoil Soil = FCataclysmTownSoil::Of(LayoutOf(Seed));
		TArray<TUniquePtr<FMeshDescription>> Level, Hanging;
		Soil.MakeGround(Level);
		Soil.MakeTorn(Hanging);
		TArray<UStaticMesh*> Ground, Torn;
		ACataclysmOpenGround::BuildModels(GetTransientPackage(), Level, nullptr, Ground);
		ACataclysmOpenGround::BuildModels(GetTransientPackage(), Hanging, nullptr, Torn);
		if (!TestTrue(TEXT("There is ground"), !Ground.IsEmpty()) || !TestTrue(TEXT("There is a torn side"), !Torn.IsEmpty()))
		{
			return false;
		}
		int32 Under = 0, Holes = 0, Open = 0;
		double Area = 0.0, Counted = 0.0;
		TMap<TPair<FIntPoint, FIntPoint>, int32> Edges;
		const auto Near = [](const FVector3f& At) { return FIntPoint(FMath::RoundToInt32(At.X * 50.0f), FMath::RoundToInt32(At.Y * 50.0f)); };
		EachTriangle(Ground, [&](const FVector3f& A, const FVector3f& B, const FVector3f& C)
		{
			const float Up = ((C - A) ^ (B - A)).Z;
			Under += Up < -0.01f ? 1 : 0;
			Area += 0.5 * Up;
			const FIntPoint Round[] = {Near(A), Near(B), Near(C)};
			for (int32 K = 0; K < 3; ++K)
			{
				FIntPoint From = Round[K], To = Round[(K + 1) % 3];
				if (To.X < From.X || (To.X == From.X && To.Y < From.Y))
				{
					Swap(From, To);
				}
				if (From != To)
				{
					++Edges.FindOrAdd(TPair<FIntPoint, FIntPoint>(From, To));
				}
			}
		});
		for (const TPair<TPair<FIntPoint, FIntPoint>, int32>& Edge : Edges)
		{
			if (Edge.Value != 1)
			{
				continue;
			}
			++Open;
			// An edge of the torn line has a point of the depth within a step; one inside the ground is a hole the width of a hair.
			const FVector2f Middle = FVector2f(Edge.Key.Key + Edge.Key.Value) / 100.0f;
			bool bAtTheLine = false;
			for (const FVector2f& Off : {FVector2f(-8.32f, -8.32f), FVector2f(8.32f, -8.32f), FVector2f(-8.32f, 8.32f), FVector2f(8.32f, 8.32f)})
			{
				bAtTheLine |= NearestLine(Soil, Middle + Off) <= 0.4f;
			}
			Holes += bAtTheLine ? 0 : 1;
		}
		for (const float Line : Soil.Line)
		{
			Counted += Line > 0.0f ? FMath::Square(FCataclysmTownSoil::StepCm) : 0.0f;
		}
		int32 Sides = 0, Inward = 0;
		EachTriangle(Torn, [&](const FVector3f& A, const FVector3f& B, const FVector3f& C)
		{
			const FVector3f Looks = ((C - A) ^ (B - A)).GetSafeNormal();
			const FVector3f Middle = (A + B + C) / 3.0f;
			const FVector2f Flat(Looks.X, Looks.Y);
			if (Middle.Z > -12.0f && Flat.Size() > 0.5f)
			{
				++Sides;
				const FVector2f At(Middle.X, Middle.Y), Step = Flat.GetSafeNormal() * 6.0f;
				Inward += LineBetween(Soil, At + Step) > LineBetween(Soil, At - Step) ? 1 : 0;
			}
		});
		const FString Which = FString::Printf(TEXT("floor %d: "), Seed);
		AddInfo(Which + FString::Printf(TEXT("%.1f square metres of ground, %d open edges, %d triangles at the top of the torn side, %d of them look inward"), Area / 10000.0, Open, Sides, Inward));
		TestEqual(Which + TEXT("triangles of ground seen from below"), Under, 0);
		TestEqual(Which + TEXT("open edges away from the torn line"), Holes, 0);
		TestTrue(Which + TEXT("the ground covers what the line says"), FMath::Abs(Area - Counted) < 0.02 * Counted);
		TestTrue(Which + TEXT("the top of the torn side is there"), Sides > 200);
		TestTrue(Which + TEXT("the torn side looks outward, but for a tooth here and there"), Inward < Sides / 20);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmTownSoilPaleRingsTest,
	"Cataclysm.TownSoil.APaleRingLiesBetweenTwoRows",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** Each pale ring moves less than half a row and the rings stay in their order; every place names a part that is there, and another one across a border. */
bool FCataclysmTownSoilPaleRingsTest::RunTest(const FString&)
{
	using namespace CataclysmTownSoilTest;
	int32 Rings = 0, Moved = 0, Crossed = 0, Wrong = 0, Borders = 0;
	for (int32 Seed = 1; Seed <= 8; ++Seed)
	{
		const FCataclysmTownLayout Layout = LayoutOf(Seed);
		const FCataclysmTownSoil Soil = FCataclysmTownSoil::Of(Layout);
		for (int32 Part = 0; Part < Layout.Parts.Num(); ++Part)
		{
			if (Layout.Parts[Part].Kind != ECataclysmTownLaying::Ring)
			{
				continue;
			}
			++Rings;
			const FVector3f& Laid = Soil.Laid[Part].PaleCm;
			Moved += (Laid - Layout.Parts[Part].PaleCm).GetAbsMax() > 9.0f ? 1 : 0;
			Crossed += (Laid.Y > 0.0f && Laid.Y <= Laid.X) || (Laid.Z > 0.0f && Laid.Z <= Laid.Y) ? 1 : 0;
		}
		for (int32 Index = 0; Index < Soil.Whose.Num(); ++Index)
		{
			const int32 Own = Soil.Whose[Index], Other = Soil.Next[Index];
			Borders += Other != 0 ? 1 : 0;
			Wrong += Own > Soil.Laid.Num() || Other > Soil.Laid.Num() || (Own != 0 && Own == Other) ? 1 : 0;
		}
	}
	TestTrue(TEXT("There are rings"), Rings > 0);
	TestEqual(TEXT("Rings whose pale stones moved by more than half a row"), Moved, 0);
	TestEqual(TEXT("Rings whose pale stones are out of their order"), Crossed, 0);
	TestEqual(TEXT("Places that name a part that is not there, or themselves across a border"), Wrong, 0);
	TestTrue(TEXT("There are borders"), Borders > 1000);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmTownSownLimitsTest,
	"Cataclysm.TownSoil.WhatIsSownIsLowAndWhatDriftsKeepsAwayFromTheWalkedGround",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Twenty floors, every corner of every shape where it stands. On walked ground nothing is higher than 22 cm; no clod of the torn side comes up over walked ground or
 * reaches far past it; what drifts stays 15 cm away from where a body can be and under 20 cm, its drift included; the dust lies below the ground.
 */
bool FCataclysmTownSownLimitsTest::RunTest(const FString&)
{
	using namespace CataclysmTownSoilTest;
	TArray<TArray<TArray<FVector>>> Corners;
	for (int32 Kind = 0; Kind < FCataclysmTownSown::Kinds; ++Kind)
	{
		TArray<TArray<FVector>>& Forms = Corners.AddDefaulted_GetRef();
		for (int32 Form = 0; Form < FCataclysmTownSown::FormsOf(static_cast<ECataclysmTownSown>(Kind)); ++Form)
		{
			FMeshDescription Shape;
			FCataclysmTownSown::Shape(static_cast<ECataclysmTownSown>(Kind), Form, Shape);
			FStaticMeshConstAttributes Attributes(Shape);
			TArray<FVector>& Own = Forms.AddDefaulted_GetRef();
			for (const FVertexID Vertex : Shape.Vertices().GetElementIDs())
			{
				Own.Add(FVector(Attributes.GetVertexPositions()[Vertex]));
			}
			TestTrue(TEXT("every form has a shape"), Own.Num() > 3 && Shape.Triangles().Num() > 1);
		}
	}
	int32 TooHigh = 0, ClodsOver = 0, ClodsFar = 0, TooNear = 0, DriftsHigh = 0, DustHigh = 0;
	TArray<int64> Counted;
	Counted.Init(0, FCataclysmTownSown::Kinds);
	for (int32 Seed = 1; Seed <= 20; ++Seed)
	{
		const FCataclysmFloorPlan Plan = CataclysmOpenGroundFixture::Made(ECataclysmFloorLayout::VoidTown, Seed);
		const FCataclysmTownLayout Layout = FCataclysmTownLayout::Of(Plan);
		const FCataclysmTownSoil Soil = FCataclysmTownSoil::Of(Layout);
		const FVector Corner = FVector(-0.5 * Plan.Width, -0.5 * Plan.Height, 0.0) * FCataclysmFloorGenerator::CellSizeCm;
		const FCataclysmTownSown Sown = FCataclysmTownSown::Of(Layout, Soil, ACataclysmTownGround::SolidsOf(Plan), Corner);
		for (int32 Kind = 0; Kind < FCataclysmTownSown::Kinds; ++Kind)
		{
			const ECataclysmTownSown What = static_cast<ECataclysmTownSown>(Kind);
			Counted[Kind] += Sown.CountOf(What);
			for (int32 Form = 0; Form < Sown.Places[Kind].Num(); ++Form)
			{
				for (const FTransform& Place : Sown.Places[Kind][Form])
				{
					for (const FVector& Own : Corners[Kind][Form])
					{
						const FVector At = Place.TransformPosition(Own);
						const FVector2f In = (FVector2f(At.X, At.Y) - Soil.PlaceOf(0, 0)) / FCataclysmTownSoil::StepCm;
						const int32 Index = Soil.IndexOf(FMath::Clamp(FMath::RoundToInt32(In.X), 0, Soil.PointsWide() - 1), FMath::Clamp(FMath::RoundToInt32(In.Y), 0, Soil.PointsDeep() - 1));
						const bool bWalked = Soil.Past[Index] <= 0.0f;
						const float Over = static_cast<float>(At.Z) - Soil.Height[Index];
						switch (What)
						{
						case ECataclysmTownSown::Clod:
							ClodsOver += bWalked && Soil.Line[Index] > 0.0f && Over > 0.5f ? 1 : 0;
							ClodsFar += Soil.Past[Index] > FCataclysmTownSoil::MostPastCm + 60.0f ? 1 : 0;
							break;
						case ECataclysmTownSown::Drifting:
							TooNear += Soil.Past[Index] < FCataclysmTownSown::DriftsPastCm + FCataclysmTownSown::DriftCm ? 1 : 0;
							DriftsHigh += At.Z + FCataclysmTownSown::DriftCm > FCataclysmTownSown::DriftsToCm + 0.1f ? 1 : 0;
							break;
						case ECataclysmTownSown::Dust:
							DustHigh += At.Z > -25.0 ? 1 : 0;
							break;
						default:
							TooHigh += bWalked && Over > FCataclysmTownSown::HighestCm ? 1 : 0;
							break;
						}
					}
				}
			}
		}
	}
	TestEqual(TEXT("**points higher than 22 cm over walked ground**"), TooHigh, 0);
	TestEqual(TEXT("points of clods over walked ground"), ClodsOver, 0);
	TestEqual(TEXT("points of clods far past the line where a body is stopped"), ClodsFar, 0);
	TestEqual(TEXT("**points of drifting stones where a body can be**"), TooNear, 0);
	TestEqual(TEXT("points of drifting stones higher than 20 cm"), DriftsHigh, 0);
	TestEqual(TEXT("points of dust near the ground's height"), DustHigh, 0);
	for (int32 Kind = 0; Kind < FCataclysmTownSown::Kinds; ++Kind)
	{
		TestTrue(FString::Printf(TEXT("there is some of kind %d on a floor"), Kind), Counted[Kind] / 20 > 50);
	}
	AddInfo(FString::Printf(TEXT("TOWN SOWN: on a floor %lld tufts, %lld stones, %lld loose, %lld slates, %lld clods, %lld drifting, %lld of dust"), Counted[0] / 20, Counted[1] / 20, Counted[2] / 20, Counted[3] / 20, Counted[4] / 20, Counted[5] / 20, Counted[6] / 20));
	return true;
}

#endif // WITH_AUTOMATION_TESTS
