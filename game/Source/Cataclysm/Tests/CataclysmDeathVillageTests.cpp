// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "Character/CataclysmEnemyCharacter.h"
#include "Components/BoxComponent.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Dungeon/CataclysmDungeonFloor.h"
#include "Dungeon/CataclysmDungeonGameMode.h"
#include "Dungeon/CataclysmDungeonStairs.h"
#include "Dungeon/CataclysmFloorBrief.h"
#include "Dungeon/CataclysmFloorGenerator.h"
#include "Dungeon/CataclysmFloorPlan.h"
#include "Dungeon/CataclysmFloorPopulation.h"
#include "Dungeon/CataclysmOpenDungeon.h"
#include "Dungeon/CataclysmVillageFile.h"
#include "Dungeon/CataclysmVillageGround.h"
#include "Dungeon/CataclysmVillagePlan.h"
#include "Empire/CataclysmEmpireRun.h"
#include "Empire/CataclysmRoster.h"
#include "Empire/CataclysmSurge.h"
#include "Engine/DirectionalLight.h"
#include "Engine/SkyLight.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/FileHelper.h"
#include "Misc/ScopeExit.h"
#include "Player/CataclysmGameInstance.h"
#include "Save/CataclysmSaveRecords.h"
#include "Save/CataclysmSaveStorage.h"
#include "Tests/CataclysmSaveFixtures.h"
#include "Tests/CataclysmTestSkip.h"
#include "Tests/CataclysmTestWorld.h"

namespace CataclysmDeathVillageTest
{
	/** The floor the first part committed, one of the baked floors now: the outline "hamlets", seed 41, floor 1. */
	bool TheFloor(FAutomationTestBase& Test, FCataclysmVillageFile& File)
	{
		const FString Path = FCataclysmVillageFile::FindForSeed(41);
		FString Why;
		if (!Test.TestFalse(TEXT("a floor is baked for the seed 41"), Path.IsEmpty()))
		{
			return false;
		}
		const bool bRead = FCataclysmVillageFile::Load(Path, File, Why);
		Test.TestTrue(FString::Printf(TEXT("the floor's file is read (%s)"), *Why), bRead);
		return bRead;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmDeathVillageFileTest,
	"Cataclysm.DeathVillage.TheBakedFloorIsReadWholeAndItsWalkedGroundIsFlat",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The floor that `tools/bake_village_floor.py` wrote is read as it was written: 68 cells of 4 m, 545 points of the land every
 * half metre, every grid as large as its head says, every piece a model the file names. THE WALKED GROUND IS FLAT AT NOUGHT,
 * which the unseen blocks under it rely on: a body would stand in the land or over it otherwise. The places the film stands at
 * are on walked ground, and the road reaches the place where the walk ends.
 */
bool FCataclysmDeathVillageFileTest::RunTest(const FString&)
{
	FCataclysmVillageFile File;
	if (!CataclysmDeathVillageTest::TheFloor(*this, File))
	{
		return false;
	}
	TestEqual(TEXT("the seed"), File.Seed, 41);
	TestTrue(TEXT("the outline is the hamlets'"), File.Outline == TEXT("hamlets"));
	TestEqual(TEXT("cells a side"), File.Cells, 68);
	TestEqual(TEXT("points of the land a side"), File.Points, 545);
	TestEqual(TEXT("the walked cells' grid"), File.Walked.Num(), File.Cells * File.Cells);
	TestEqual(TEXT("the built metres' grid"), File.Built.Num(), File.MetresASide() * File.MetresASide());
	TestEqual(TEXT("the heights' grid"), File.HighHalfCm.Num(), File.Points * File.Points);
	TestEqual(TEXT("the holes' grid"), File.Holes.Num(), (File.Points - 1) * (File.Points - 1));
	TestEqual(TEXT("the road's grid"), File.LaneAlongCm.Num(), File.Points * File.Points);
	for (const TCHAR* Layer : {TEXT("cold"), TEXT("worn"), TEXT("lee"), TEXT("dry"), TEXT("mud"), TEXT("fresh"), TEXT("soot"), TEXT("ice"), TEXT("on"), TEXT("churn")})
	{
		const FCataclysmVillageLayer* Found = File.Layers.Find(Layer);
		TestTrue(FString::Printf(TEXT("the layer %s is there and square"), Layer), Found && Found->Side >= 2 && Found->Values.Num() == Found->Side * Found->Side);
	}
	TestTrue(TEXT("pieces stand on it, and some stop a body"), File.Pieces.Num() > 500 && File.Stops.Num() > 10 && File.Names.Num() > 50);
	TestTrue(TEXT("the lit window and candles are in it"), File.Lamps.Num() >= 3);

	// WALKED GROUND IS FLAT. Every point of the land inside a walked cell, its rim included.
	int32 Walked = 0;
	int32 NotFlat = 0;
	float Lowest = 0.0f;
	const int32 PointsACell = FMath::RoundToInt32(File.CellM / File.StepM);
	for (int32 X = 0; X < File.Cells; ++X)
	{
		for (int32 Y = 0; Y < File.Cells; ++Y)
		{
			if (!File.IsWalkedCell(X, Y))
			{
				continue;
			}
			++Walked;
			for (int32 I = 0; I <= PointsACell; ++I)
			{
				for (int32 J = 0; J <= PointsACell; ++J)
				{
					NotFlat += File.HighHalfCm[(X * PointsACell + I) * File.Points + Y * PointsACell + J] != 0 ? 1 : 0;
				}
			}
		}
	}
	for (const int16 High : File.HighHalfCm)
	{
		Lowest = FMath::Min(Lowest, High / 200.0f);
	}
	TestTrue(TEXT("a good part of the floor is walked"), Walked > 400 && Walked < File.Cells * File.Cells);
	TestEqual(TEXT("no point of walked ground is higher or lower than nought"), NotFlat, 0);
	TestTrue(TEXT("CONTROL: the land off it is not flat, and breaks off deep"), Lowest < -5.0f);

	for (const TCHAR* View : {TEXT("gate"), TEXT("walk_ends"), TEXT("graves"), TEXT("court"), TEXT("gallows"), TEXT("makers"), TEXT("belt"), TEXT("place")})
	{
		const FVector2D* At = File.Views.Find(View);
		TestTrue(FString::Printf(TEXT("the film's place \"%s\" is on walked ground"), View), At && File.IsWalkedAt(*At));
	}
	TestTrue(TEXT("the whole village has a place to be looked at"), File.Views.Contains(TEXT("whole")));
	TestTrue(TEXT("the road begins on walked ground"), File.RoadM.Num() > 50 && File.IsWalkedAt(File.RoadM[0]));
	AddInfo(FString::Printf(TEXT("VILLAGE FILE %d walked cells, %d pieces of %d models, %d stops, %d lamps, %d squares of the land drawn, lowest %.2f m"), Walked,
							File.Pieces.Num(), File.Names.Num(), File.Stops.Num(), File.Lamps.Num(), File.SquaresDrawn(), Lowest));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmDeathVillageBrokenFileTest,
	"Cataclysm.DeathVillage.AFileThatIsNotAWholeFloorGivesNoneAndSaysWhy",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * New code reads its files so that a missing or damaged one is said and stops nothing. No bytes, other bytes, a floor cut off
 * in the middle, one whose packed part is damaged, and one that says it unpacks to more than any floor does: each gives no
 * floor and one sentence. CONTROL: the same bytes untouched are a floor. THE CUT AND THE DAMAGED FILE ARE REFUSED BY THE SUM in
 * the file's head, before anything is unpacked: the engine's unpacker logs an error of its own when it fails, which would fail
 * this test and stand in a player's log.
 */
bool FCataclysmDeathVillageBrokenFileTest::RunTest(const FString&)
{
	TArray<uint8> Whole;
	const FString Path = FCataclysmVillageFile::FindForSeed(41);
	if (!TestTrue(TEXT("the floor's bytes are loaded"), !Path.IsEmpty() && FFileHelper::LoadFileToArray(Whole, *Path) && Whole.Num() > 1000))
	{
		return false;
	}
	FCataclysmVillageFile File;
	FString Why;
	TestTrue(TEXT("CONTROL: untouched, it is a floor"), FCataclysmVillageFile::Read(Whole, File, Why) && Why.IsEmpty());

	const auto Refused = [this](const TCHAR* What, const TArray<uint8>& Bytes, const TCHAR* Word)
	{
		FCataclysmVillageFile None;
		FString Said;
		const bool bRead = FCataclysmVillageFile::Read(Bytes, None, Said);
		TestFalse(FString::Printf(TEXT("%s is no floor"), What), bRead);
		TestTrue(FString::Printf(TEXT("%s: it says why, with the word %s (%s)"), What, Word, *Said), Said.Contains(Word));
		TestEqual(FString::Printf(TEXT("%s: nothing of a floor is left standing"), What), None.Pieces.Num(), 0);
	};
	Refused(TEXT("no bytes"), TArray<uint8>(), TEXT("CVF1"));
	TArray<uint8> Other = Whole;
	Other[0] = 'X';
	Refused(TEXT("a file that begins otherwise"), Other, TEXT("CVF1"));
	TArray<uint8> Half = Whole;
	Half.SetNum(Whole.Num() / 2);
	Refused(TEXT("a file cut off in the middle"), Half, TEXT("the sum in its head"));
	TArray<uint8> Damaged = Whole;
	for (int32 Index = Whole.Num() / 3; Index < Whole.Num() / 3 + 64; ++Index)
	{
		Damaged[Index] ^= 0x5A;
	}
	Refused(TEXT("a file with damaged bytes"), Damaged, TEXT("the sum in its head"));
	TArray<uint8> Huge = Whole;
	Huge[7] = 0x7F;
	Refused(TEXT("a file whose length was changed"), Huge, TEXT("the sum in its head"));
	// WITH THE SUM MADE RIGHT AGAIN, so that it is the length that refuses it, before anything is unpacked.
	const uint32 Sum = FCataclysmVillageFile::SumOf(Huge);
	FMemory::Memcpy(Huge.GetData() + 8, &Sum, 4);
	Refused(TEXT("a file that says it unpacks to two gigabytes"), Huge, TEXT("unpacks to"));

	FString Missing;
	TestFalse(TEXT("a file that is not there is no floor"), FCataclysmVillageFile::Load(FCataclysmVillageFile::PathOf(TEXT("nowhere"), 1, 1), File, Missing));
	TestTrue(TEXT("and it says which file"), Missing.Contains(TEXT("nowhere_1_1.cvf")));
	TestTrue(TEXT("no floor is found for a seed nobody baked"), FCataclysmVillageFile::FindForSeed(987654).IsEmpty());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmDeathVillageBlocksTest,
	"Cataclysm.DeathVillage.TheUnseenBlocksLieUnderEveryWalkedCellAndAlongItsEdge",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Collision comes from the plan's walked cells. Under every walked cell lies exactly one block whose top is the walked ground,
 * and under no other cell; where a walked cell has a neighbour that is not walked, and only there, a thin block stands just
 * outside it; and everything the file says stops a body has a block as long, as wide and as high, turned as the piece is.
 */
bool FCataclysmDeathVillageBlocksTest::RunTest(const FString&)
{
	FCataclysmVillageFile File;
	if (!CataclysmDeathVillageTest::TheFloor(*this, File))
	{
		return false;
	}
	const double CellCm = File.CellM * 100.0;
	const auto Holds = [](const FTransform& Block, const FVector& Place)
	{
		const FVector In = Block.InverseTransformPosition(Place);
		return FMath::Abs(In.X) <= 50.0 && FMath::Abs(In.Y) <= 50.0 && FMath::Abs(In.Z) <= 50.0;
	};

	const TArray<FTransform> Under = ACataclysmVillageGround::GroundBlocksOf(File);
	int32 Wrong = 0;
	int32 Sides = 0;
	for (int32 X = 0; X < File.Cells; ++X)
	{
		for (int32 Y = 0; Y < File.Cells; ++Y)
		{
			// Just under the walked ground, in the cell's middle.
			const FVector Middle((X + 0.5) * CellCm, (Y + 0.5) * CellCm, -1.0);
			int32 Blocks = 0;
			for (const FTransform& Block : Under)
			{
				Blocks += Holds(Block, Middle) ? 1 : 0;
			}
			Wrong += Blocks != (File.IsWalkedCell(X, Y) ? 1 : 0) ? 1 : 0;
			for (const FIntPoint& Side : {FIntPoint(1, 0), FIntPoint(-1, 0), FIntPoint(0, 1), FIntPoint(0, -1)})
			{
				Sides += File.IsWalkedCell(X, Y) && !File.IsWalkedCell(X + Side.X, Y + Side.Y) ? 1 : 0;
			}
		}
	}
	TestEqual(TEXT("every walked cell has one block under it, and no other cell has any"), Wrong, 0);
	TestTrue(TEXT("every block's top is the walked ground"), !Under.ContainsByPredicate([](const FTransform& Block)
			 {
				 return !FMath::IsNearlyZero(Block.GetLocation().Z + 50.0 * Block.GetScale3D().Z, 0.001);
			 }));
	TestTrue(TEXT("CONTROL: runs of cells share a block"), Under.Num() > 0 && Under.Num() < File.Cells * File.Cells / 4);

	const TArray<FTransform> Along = ACataclysmVillageGround::EdgeBlocksOf(File);
	TestEqual(TEXT("one block along every side where walked ground ends"), Along.Num(), Sides);
	int32 Inside = 0;
	for (const FTransform& Block : Along)
	{
		const FVector At = Block.GetLocation();
		Inside += File.IsWalkedAt(FVector2D(At.X, At.Y) / 100.0) ? 1 : 0;
	}
	TestEqual(TEXT("and none of them on walked ground"), Inside, 0);

	const TArray<FTransform> Round = ACataclysmVillageGround::StopBlocksOf(File);
	TestEqual(TEXT("a block for everything that stops a body"), Round.Num(), File.Stops.Num());
	int32 Off = 0;
	for (int32 Index = 0; Index < Round.Num(); ++Index)
	{
		const FCataclysmVillageStop& Stop = File.Stops[Index];
		const FVector Size = Round[Index].GetScale3D();
		const FVector Wanted(2.0 * Stop.HalfM, Stop.ToM - Stop.FromM, Stop.HighM);
		Off += Size.Equals(Wanted, 0.001) && FMath::Abs(Round[Index].GetLocation().Z - Stop.HighM * 50.0) < 0.01 ? 0 : 1;
		// A PIECE'S OWN LENGTH RUNS ALONG THE MODEL'S Y: a point half way along it, set down as the piece is, is the block's middle.
		FCataclysmVillagePiece AsAPiece;
		AsAPiece.PlaceM = FVector(Stop.AtM.X, Stop.AtM.Y, 0.0);
		AsAPiece.TurnDegrees = Stop.TurnDegrees;
		const FVector Middle = ACataclysmVillageGround::PlaceOf(AsAPiece).TransformPosition(FVector(0.0, 50.0 * (Stop.FromM + Stop.ToM), Stop.HighM * 50.0));
		Off += Middle.Equals(Round[Index].GetLocation(), 0.5) ? 0 : 1;
	}
	TestEqual(TEXT("each as large as the file says and where its piece is set down"), Off, 0);
	AddInfo(FString::Printf(TEXT("VILLAGE BLOCKS %d under the ground, %d along its edge, %d round what stands"), Under.Num(), Along.Num(), Round.Num()));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmDeathVillageSownTest,
	"Cataclysm.DeathVillage.TuftsStandWhereGrassCanAndFewerWhereFeetWent",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The ground is to read as frozen grass with earth only where people walked (the order of 2026-12-30). Tufts and fine stones
 * are sown by a rule from the floor's layers: none where something is built, in an open grave, deep down, in mud, on churned
 * earth or on the road; off the walked ground 2.5 to 4.5 a square metre of the land they may stand on, on it at most six
 * tenths as many (half, and fewer the more feet wore the earth) and lower. The same floor gives the same tufts twice.
 */
bool FCataclysmDeathVillageSownTest::RunTest(const FString&)
{
	FCataclysmVillageFile File;
	if (!CataclysmDeathVillageTest::TheFloor(*this, File))
	{
		return false;
	}
	using AGround = ACataclysmVillageGround;
	const FCataclysmVillageSown Sown = AGround::Sow(File);
	const FCataclysmVillageSown Again = AGround::Sow(File);
	TestEqual(TEXT("pieces of 16 m"), Sown.PiecesASide, 17);
	TestTrue(TEXT("the same floor gives the same tufts"), Sown.TuftCount() == Again.TuftCount() && Sown.StoneCount() == Again.StoneCount()
			 && Sown.Tufts[40].Num() == Again.Tufts[40].Num() && (Sown.Tufts[40].IsEmpty() || Sown.Tufts[40][0].Equals(Again.Tufts[40][0])));

	int32 Forbidden = 0;
	int32 OutOfItsPiece = 0;
	int32 OnWalked = 0;
	double TallOn = 0.0;
	double TallOff = 0.0;
	for (int32 Piece = 0; Piece < Sown.Tufts.Num(); ++Piece)
	{
		for (const FTransform& Tuft : Sown.Tufts[Piece])
		{
			const FVector2D At(Tuft.GetLocation().X / 100.0, Tuft.GetLocation().Y / 100.0);
			const int32 Squares = File.Points - 1;
			const int32 Hole = FMath::Clamp(FMath::FloorToInt32(At.X / File.StepM), 0, Squares - 1) * Squares + FMath::Clamp(FMath::FloorToInt32(At.Y / File.StepM), 0, Squares - 1);
			Forbidden += File.IsBuiltAt(At) || File.Holes[Hole] != 0 || File.HighAt(At) <= AGround::NothingBelowM || File.LayerAt(TEXT("mud"), At) >= AGround::NoTuftInMud
				|| File.LayerAt(TEXT("churn"), At) >= AGround::NoTuftOnChurned || File.LayerAt(TEXT("on"), At) >= AGround::NoTuftOnTheRoad ? 1 : 0;
			OutOfItsPiece += FMath::FloorToInt32(At.X / AGround::SownPieceM) * Sown.PiecesASide + FMath::FloorToInt32(At.Y / AGround::SownPieceM) != Piece ? 1 : 0;
			const bool bWalked = File.IsWalkedAt(At);
			OnWalked += bWalked ? 1 : 0;
			(bWalked ? TallOn : TallOff) += Tuft.GetScale3D().Z;
		}
	}
	TestEqual(TEXT("no tuft where none can stand"), Forbidden, 0);
	TestEqual(TEXT("every tuft in the piece of the floor it stands in"), OutOfItsPiece, 0);

	// THE LAND THEY MAY STAND ON, by the square metre, walked and not: where the rule lets a tuft be at the metre's middle.
	int32 FreeOn = 0;
	int32 FreeOff = 0;
	for (int32 X = 0; X < File.MetresASide(); ++X)
	{
		for (int32 Y = 0; Y < File.MetresASide(); ++Y)
		{
			const FVector2D At(X + 0.5, Y + 0.5);
			if (File.IsBuiltAt(At) || File.HighAt(At) <= AGround::NothingBelowM || File.LayerAt(TEXT("mud"), At) >= AGround::NoTuftInMud
				|| File.LayerAt(TEXT("churn"), At) >= AGround::NoTuftOnChurned || File.LayerAt(TEXT("on"), At) >= AGround::NoTuftOnTheRoad)
			{
				continue;
			}
			++(File.IsWalkedAt(At) ? FreeOn : FreeOff);
		}
	}
	const int32 OffWalked = Sown.TuftCount() - OnWalked;
	const double ASquareMetreOff = static_cast<double>(OffWalked) / FMath::Max(FreeOff, 1);
	const double ASquareMetreOn = static_cast<double>(OnWalked) / FMath::Max(FreeOn, 1);
	TestTrue(FString::Printf(TEXT("off the walked ground 2.5 to 4.5 tufts a square metre (%.2f)"), ASquareMetreOff), ASquareMetreOff >= 2.5 && ASquareMetreOff <= 4.5);
	TestTrue(FString::Printf(TEXT("on it at most six tenths as many, and some (%.2f)"), ASquareMetreOn), ASquareMetreOn > 0.1 && ASquareMetreOn < 0.6 * ASquareMetreOff);
	TestTrue(TEXT("and lower"), OnWalked > 0 && OffWalked > 0 && TallOn / OnWalked < 0.75 * TallOff / OffWalked);
	TestTrue(TEXT("fine stones lie about, far fewer than tufts"), Sown.StoneCount() > 1000 && Sown.StoneCount() < Sown.TuftCount() / 10);
	AddInfo(FString::Printf(TEXT("VILLAGE SOWN %d tufts (%.2f a square metre off the walked ground, %.2f on it), %d stones"), Sown.TuftCount(), ASquareMetreOff,
							ASquareMetreOn, Sown.StoneCount()));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmDeathVillageRaisedTest,
	"Cataclysm.DeathVillage.RaisedItHasItsLandWithTheOpenGravesCutOutAndSaysWhatIsMissing",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The floor raised in a world. The land's parts together have two triangles for every square that is not an open grave's hole;
 * the unseen blocks are in the world, and a body's trace down on a walked cell meets the ground at nought. A MODEL OR MATERIAL
 * THAT IS MISSING IS NAMED AND LEFT OUT, and the floor stands without it: where `tools/generate_village.py` has not run, every
 * piece is missing and this test says it checked half. Where it has, every piece of the file stands.
 */
bool FCataclysmDeathVillageRaisedTest::RunTest(const FString&)
{
	FCataclysmVillageFile File;
	if (!CataclysmDeathVillageTest::TheFloor(*this, File))
	{
		return false;
	}
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const FVector Corner(1000.0, -2000.0, 300.0);
	FString Said;
	ACataclysmVillageGround* Village = ACataclysmVillageGround::Raise(World, File, Corner, Said);
	if (!TestNotNull(TEXT("the village is raised"), Village))
	{
		return false;
	}
	TestTrue(TEXT("it is the village of the world"), ACataclysmVillageGround::InWorld(World) == Village);
	int64 Triangles = 0;
	for (const UStaticMeshComponent* Part : Village->Land)
	{
		Triangles += Part && Part->GetStaticMesh() ? Part->GetStaticMesh()->GetNumTriangles(0) : 0;
	}
	TestEqual(TEXT("the land in 64 parts"), Village->Land.Num(), 64);
	TestEqual(TEXT("two triangles for every square of the land that is not a hole"), Triangles, static_cast<int64>(2 * File.SquaresDrawn()));
	TestTrue(TEXT("CONTROL: open graves do leave holes"), File.SquaresDrawn() < (File.Points - 1) * (File.Points - 1));
	TestEqual(TEXT("the blocks under the walked ground"), Village->Ground->GetInstanceCount(), ACataclysmVillageGround::GroundBlocksOf(File).Num());
	TestEqual(TEXT("the blocks along its edge"), Village->Edge->GetInstanceCount(), ACataclysmVillageGround::EdgeBlocksOf(File).Num());
	TestEqual(TEXT("the blocks round what stands"), Village->Stops->GetInstanceCount(), File.Stops.Num());
	TestEqual(TEXT("a light for every lamp of the file"), Village->Lamps.Num(), File.Lamps.Num());

	// A BODY'S TRACE DOWN, where the film stands in the open place: nothing stands there, and the ground is at the corner's height.
	const FVector2D* Place = File.Views.Find(TEXT("place"));
	if (TestNotNull(TEXT("the open place"), Place))
	{
		FHitResult Hit;
		const FVector Over = Village->WorldOf(*Place, 500.0);
		const bool bMet = World->LineTraceSingleByChannel(Hit, Over, Over - FVector(0.0, 0.0, 1500.0), ECC_Pawn);
		TestTrue(FString::Printf(TEXT("the ground is met at the walked ground's height (%.1f, wanted %.1f)"), bMet ? Hit.ImpactPoint.Z : -1.0, Corner.Z),
				 bMet && FMath::IsNearlyEqual(Hit.ImpactPoint.Z, Corner.Z, 0.5));
	}

	// THE CURSOR'S SURFACE LIES UNDER THE WHOLE FLOOR and not only round the corner the village stands at: a ray straight down, a
	// metre inside each of the floor's four corners, meets it. The engine does not move a registered component that is fixed in
	// place, so a box that is not movable stays round the first corner and three of these miss.
	const double SideM = File.SideM();
	for (const FVector2D& AtM : {FVector2D(1.0, 1.0), FVector2D(SideM - 1.0, 1.0), FVector2D(1.0, SideM - 1.0), FVector2D(SideM - 1.0, SideM - 1.0)})
	{
		FHitResult Under;
		const FVector Over = Village->WorldOf(AtM, 500.0);
		const bool bUnder = Village->AimSurface->LineTraceComponent(Under, Over, Over - FVector(0.0, 0.0, 1500.0), FCollisionQueryParams());
		TestTrue(FString::Printf(TEXT("the cursor's surface is under the floor at %.0f, %.0f m, just under the walked ground"), AtM.X, AtM.Y),
				 bUnder && Under.ImpactPoint.Z < Corner.Z && Under.ImpactPoint.Z > Corner.Z - 10.0);
	}

	const bool bMissing = Said.Contains(TEXT("MISSING"));
	if (bMissing)
	{
		TestTrue(TEXT("what is missing is named"), Said.Contains(TEXT("SM_Village_")) || Said.Contains(TEXT("M_Village_")));
		TestTrue(TEXT("and fewer pieces stand than the file has"), Village->PieceCount() < File.Pieces.Num() || !Said.Contains(TEXT("SM_Village_")));
		CataclysmTestSkip::ReportSkippedHalf(*this, TEXT("the village's models and materials are not all in this folder (tools/generate_village.py makes "
														 "them), so that every piece stands was not checked"));
	}
	else
	{
		TestEqual(TEXT("every piece of the file stands"), Village->PieceCount(), File.Pieces.Num());
		TestTrue(TEXT("and tufts and stones are sown"), Village->Sown.Num() > 100);
		// THE LAND'S MATERIAL IS ONE MADE FOR THIS FLOOR, asked by what it is and by the floor's own numbers in it. Its name says
		// nothing: the engine names a made instance after its parent.
		const UMaterialInstanceDynamic* Look = Village->Land[0] ? Cast<UMaterialInstanceDynamic>(Village->Land[0]->GetMaterial(0)) : nullptr;
		if (TestNotNull(TEXT("the land wears a material made for this floor"), Look))
		{
			float FromX = -1.0f;
			float Points = -1.0f;
			float Step = -1.0f;
			const bool bFrom = Look->GetScalarParameterValue(FName(TEXT("FromX")), FromX);
			const bool bPoints = Look->GetScalarParameterValue(FName(TEXT("Points")), Points);
			const bool bStep = Look->GetScalarParameterValue(FName(TEXT("Step")), Step);
			TestTrue(FString::Printf(TEXT("which knows where the floor begins (%.0f, wanted %.0f)"), FromX, Corner.X),
					 bFrom && FMath::IsNearlyEqual(FromX, static_cast<float>(Corner.X), 0.5f));
			TestTrue(FString::Printf(TEXT("how many points its land has each way (%.0f, wanted %d)"), Points, File.Points),
					 bPoints && FMath::IsNearlyEqual(Points, static_cast<float>(File.Points), 0.01f));
			TestTrue(FString::Printf(TEXT("and how far one is from the next (%.1f cm, wanted %.1f)"), Step, File.StepM * 100.0f),
					 bStep && FMath::IsNearlyEqual(Step, File.StepM * 100.0f, 0.01f));
		}
	}
	AddInfo(FString::Printf(TEXT("VILLAGE RAISED %s"), *Said));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmDeathVillageWhichTest,
	"Cataclysm.DeathVillage.TwoInThreeOfDeathsOrdinaryDungeonsAreTheVillageAndASavedOneComesBackToTheSameFloorAndTurn",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Of 3,000 ordinary dungeons of Death about two in three are the village; a Horde, a Quest dungeon, a fallen city, the Cataclysm's
 * own dungeon and another Cataclysm's dungeons never are. A SAVED RUN: the place is read back by its name, and the floor and its
 * turn come from the dungeon's seed and the floor's number alone, so the same floor in the same turn is made again. Never the
 * same floor twice in a row. Prints "VILLAGE OF".
 */
bool FCataclysmDeathVillageWhichTest::RunTest(const FString&)
{
	constexpr int32 Many = 3000;
	constexpr int32 Mask = 0x2A5F31C7;
	constexpr ECataclysmDungeonPlace Village = ECataclysmDungeonPlace::DeathVillage;
	FCataclysmDungeon Dungeon;
	Dungeon.Cataclysm = ECataclysmType::Death;
	int32 AreVillages = 0;
	int32 Changed = 0;
	int32 Wrong = 0;
	for (int32 Id = 0; Id < Many; ++Id)
	{
		Dungeon.DungeonId = Id;
		Dungeon.Type = ECataclysmDungeonType::Basic;
		Dungeon.SubType = ECataclysmDungeonSubType::None;
		const ECataclysmDungeonPlace Place = Dungeon.PlaceItIsMadeAs(Mask);
		AreVillages += Place == Village ? 1 : 0;
		Wrong += Place != Village && Place != ECataclysmDungeonPlace::Carved ? 1 : 0;
		Changed += Dungeon.PlaceItIsMadeAs(Mask) != Place ? 1 : 0;
		Dungeon.SubType = ECataclysmDungeonSubType::Horde;
		Wrong += Dungeon.PlaceItIsMadeAs(Mask) == Village ? 1 : 0;
		Dungeon.SubType = ECataclysmDungeonSubType::None;
		for (const ECataclysmDungeonType Type : {ECataclysmDungeonType::Quest, ECataclysmDungeonType::FallenCity, ECataclysmDungeonType::Cataclysm})
		{
			Dungeon.Type = Type;
			Wrong += Dungeon.PlaceItIsMadeAs(Mask) == Village ? 1 : 0;
		}
		Dungeon.Type = ECataclysmDungeonType::Basic;
		for (const ECataclysmType Sender : {ECataclysmType::None, ECataclysmType::Demonic, ECataclysmType::War, ECataclysmType::Void})
		{
			Dungeon.Cataclysm = Sender;
			Wrong += Dungeon.PlaceItIsMadeAs(Mask) == Village ? 1 : 0;
		}
		Dungeon.Cataclysm = ECataclysmType::Death;
	}
	AddInfo(FString::Printf(TEXT("VILLAGE OF %d ordinary dungeons of Death: %d"), Many, AreVillages));
	TestTrue(TEXT("**about two in three are the village**"), FMath::Abs(AreVillages - Many * 2 / 3) < Many / 25);
	TestEqual(TEXT("the same when asked again"), Changed, 0);
	TestEqual(TEXT("**none of another kind or another Cataclysm, and no other place for Death**"), Wrong, 0);
	FCataclysmDungeonIdentity Identity;
	Identity.Place = Village;
	TestTrue(TEXT("**and every floor of such a dungeon is the village**"),
			 FCataclysmDungeonFloorRules::LayoutFor(Identity, 1) == ECataclysmFloorLayout::DeathVillage);

	// THE SAVED RUN. Its place is a name in the file.
	FString Text;
	FString Reason;
	if (!CataclysmSaveFixtures::Read(TEXT("Run_v23.json"), Text, Reason))
	{
		AddError(Reason);
		return false;
	}
	Text.ReplaceInline(TEXT("\r\n"), TEXT("\n"));
	const FString Line = TEXT(",\n\t\t\t\"Place\": \"Carved\"");
	if (!TestTrue(TEXT("set-up: the example file has the line"), Text.Contains(Line)))
	{
		return false;
	}
	ECataclysmSaveLoadResult Result = ECataclysmSaveLoadResult::NotValidJson;
	FString Message;
	const UCataclysmRunSave* Read = Cast<UCataclysmRunSave>(FCataclysmSaveStorage::FromJson(
		Text.Replace(*Line, TEXT(",\n\t\t\t\"Place\": \"DeathVillage\"")), UCataclysmRunSave::StaticClass(), GetTransientPackage(), Result, Message));
	TestTrue(FString::Printf(TEXT("**a saved dungeon in the village is read back as one: %s**"), *Message),
			 Read != nullptr && Read->Dungeons.Num() > 0 && Read->Dungeons[0].Place == Village);

	// AND ITS FLOOR AND TURN ARE THE SEED'S AND THE FLOOR NUMBER'S.
	const TArray<FString> All = FCataclysmVillageFile::Floors();
	if (!TestTrue(FString::Printf(TEXT("set-up: more than one floor is baked (%d)"), All.Num()), All.Num() > 1))
	{
		return false;
	}
	int32 Twice = 0;
	int32 Other = 0;
	TSet<int32> Turns;
	TSet<int32> Used;
	for (int32 Seed = 1; Seed <= 200; ++Seed)
	{
		int32 Before = INDEX_NONE;
		for (int32 Floor = 1; Floor <= 12; ++Floor)
		{
			int32 Which = INDEX_NONE;
			int32 Quarters = INDEX_NONE;
			int32 WhichAgain = INDEX_NONE;
			int32 QuartersAgain = INDEX_NONE;
			FCataclysmVillageFile::ChoiceOf(Seed, Floor, All.Num(), Which, Quarters);
			FCataclysmVillageFile::ChoiceOf(Seed, Floor, All.Num(), WhichAgain, QuartersAgain);
			Other += Which != WhichAgain || Quarters != QuartersAgain || !All.IsValidIndex(Which) || Quarters < 0 || Quarters > 3 ? 1 : 0;
			Twice += Which == Before ? 1 : 0;
			Before = Which;
			Turns.Add(Quarters);
			Used.Add(Which);
		}
	}
	TestEqual(TEXT("**the same floor and turn when asked again**"), Other, 0);
	TestEqual(TEXT("**never the same floor twice in a row**"), Twice, 0);
	TestEqual(TEXT("every turn is used"), Turns.Num(), 4);
	TestEqual(TEXT("and every baked floor"), Used.Num(), All.Num());
	FCataclysmFloorPlan First;
	FCataclysmFloorPlan Again;
	FCataclysmFloorPlan Next;
	const bool bMade = FCataclysmVillageMaker::Make(First, 77, 3, /*bBossRoom=*/false) && FCataclysmVillageMaker::Make(Next, 77, 4, false)
		&& FCataclysmVillageMaker::Make(Again, 77, 3, false);
	if (TestTrue(TEXT("floors 3 and 4 of the dungeon 77 are made"), bMade))
	{
		TestTrue(TEXT("**floor 3 made again is the same floor in the same turn**"),
				 First.Village.File == Again.Village.File && First.Village.Quarters == Again.Village.Quarters && First.Cells == Again.Cells
					 && First.Entrance == Again.Entrance && First.Exit == Again.Exit);
		TestTrue(TEXT("CONTROL: floor 4 is another one"), First.Village.File != Next.Village.File);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmDeathVillageFloorsTest,
	"Cataclysm.DeathVillage.EveryBakedFloorIsAFloorOfTheGameAndHoldsMostOfTheCreaturesPlannedForIt",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Every baked floor, each in another turn: the game's plan of it has a start and stairs, every cell of its ground is reached from
 * the start, the last floor's boss has a free place of 16 m or more with the stairs on it, and a quarter turn four times gives the
 * floor back. WITH DEATH'S OWN CREATURES: none stands off the ground or on a cell where something stands, a Walking Grave has nothing
 * on any of the eight cells round it, and the floors hold
 * 0.80 of the number planned for them on average and none under 0.70 (the order of 2026-12-31). Prints "VILLAGE CREATURES".
 */
bool FCataclysmDeathVillageFloorsTest::RunTest(const FString&)
{
	const TArray<FString> All = FCataclysmVillageFile::Floors();
	if (!TestTrue(FString::Printf(TEXT("set-up: floors are baked (%d)"), All.Num()), All.Num() > 0))
	{
		return false;
	}
	FCataclysmFloorBrief Brief;
	Brief.Cataclysm = ECataclysmType::Death;
	int32 Wanted = 0;
	int32 Placed = 0;
	int32 Ground = 0;
	int32 OffTheGround = 0;
	int32 Unreached = 0;
	int32 NoBossPlace = 0;
	int32 NotTurnedBack = 0;
	int32 Barred = 0;
	int32 BarredWithNothingOnIt = 0;
	// AND FROM THE SECOND FLOOR DOWN THE WALKING GRAVE, up to 3.5 metres wide, on the nearest cell that has room for it.
	FCataclysmFloorBrief Deeper = Brief;
	Deeper.FloorNumber = FCataclysmFloorPopulator::WalkingGraveFromFloor;
	int32 Graves = 0;
	int32 GravesWithoutRoom = 0;
	float Worst = 1.0f;
	FString Emptiest;
	for (int32 Index = 0; Index < All.Num(); ++Index)
	{
		FString Why;
		const TSharedPtr<const FCataclysmVillageFile> File = FCataclysmVillageFile::Turned(All[Index], Index % 4, Why);
		if (!TestTrue(FString::Printf(TEXT("%s is read: %s"), *All[Index], *Why), File.IsValid()))
		{
			continue;
		}
		FCataclysmFloorPlan Plan;
		FCataclysmFloorPlan Last;
		if (!TestTrue(FString::Printf(TEXT("**%s gives a floor with a start and stairs**"), *All[Index]),
					  FCataclysmVillageMaker::MakeFrom(Plan, *File, All[Index], 1000 + Index, /*bBossRoom=*/false)
						  && FCataclysmVillageMaker::MakeFrom(Last, *File, All[Index], 1000 + Index, /*bBossRoom=*/true)))
		{
			continue;
		}
		const TArray<int32> Far = CataclysmFloorDistancesFrom(Plan, Plan.Entrance);
		for (int32 Cell = 0; Cell < Plan.Cells.Num(); ++Cell)
		{
			const bool bFloor = Plan.Cells[Cell] == ECataclysmFloorCell::Floor;
			Ground += bFloor ? 1 : 0;
			Unreached += bFloor && Far[Cell] < 0 ? 1 : 0;
		}
		// THE BOSS'S PLACE: four cells each way or more, all of it ground, the boss and the stairs on it.
		bool bPlace = Last.BossRoom.Width() >= 4 && Last.BossRoom.Height() >= 4 && Last.BossRoom.Contains(Last.BossSpot) && Last.Exit == Last.BossSpot;
		for (int32 Y = Last.BossRoom.Min.Y; bPlace && Y < Last.BossRoom.Max.Y; ++Y)
		{
			for (int32 X = Last.BossRoom.Min.X; X < Last.BossRoom.Max.X; ++X)
			{
				bPlace = bPlace && Last.IsFloor(FIntPoint(X, Y));
			}
		}
		NoBossPlace += bPlace ? 0 : 1;
		// FOUR QUARTERS ARE NO TURN.
		FCataclysmVillageFile Round = *File;
		Round.Turn(4 - Index % 4);
		const TSharedPtr<const FCataclysmVillageFile> Plain = FCataclysmVillageFile::Turned(All[Index], 0, Why);
		NotTurnedBack += Plain.IsValid() && Round.Kinds == Plain->Kinds && Round.Start == Plain->Start && Round.Stairs == Plain->Stairs
			&& Round.BossPlace == Plain->BossPlace && Round.HighHalfCm == Plain->HighHalfCm && Round.Stops.Num() == Plain->Stops.Num()
			&& (Round.Pieces.IsEmpty() || Round.Pieces[0].PlaceM.Equals(Plain->Pieces[0].PlaceM, 0.001)) ? 0 : 1;

		// WHAT STANDS THERE WAS TURNED WITH THE CELLS: a cell that stays ground with something on its middle has, in the turned
		// floor too, a box over its middle. A box's length runs along (sin, cos) of its turn (`ACataclysmVillageGround::StopBlocksOf`).
		for (int32 X = 0; X < File->Cells; ++X)
		{
			for (int32 Y = 0; Y < File->Cells; ++Y)
			{
				if (File->KindOf(X, Y) != FCataclysmVillageFile::Barred)
				{
					continue;
				}
				++Barred;
				const FVector2D Middle((X + 0.5) * File->CellM, (Y + 0.5) * File->CellM);
				const bool bCovered = File->Stops.ContainsByPredicate([&Middle](const FCataclysmVillageStop& Stop)
				{
					const double Sine = FMath::Sin(FMath::DegreesToRadians(Stop.TurnDegrees));
					const double Cosine = FMath::Cos(FMath::DegreesToRadians(Stop.TurnDegrees));
					const FVector2D Off = Middle - Stop.AtM;
					const double Along = Off.X * Sine + Off.Y * Cosine;
					const double Aside = Off.X * Cosine - Off.Y * Sine;
					return Along >= Stop.FromM - 0.76 && Along <= Stop.ToM + 0.76 && FMath::Abs(Aside) <= Stop.HalfM + 0.76;
				});
				BarredWithNothingOnIt += bCovered ? 0 : 1;
			}
		}

		const FCataclysmFloorPopulation People = FCataclysmFloorPopulator::Populate(Plan, 1.0f, Brief);
		for (const FCataclysmEnemyPlacement& Enemy : People.Enemies)
		{
			OffTheGround += Plan.IsFloor(Enemy.Cell) && Plan.Village.Cells[Plan.IndexOf(Enemy.Cell)] == ECataclysmVillageCell::Ground ? 0 : 1;
		}
		const FCataclysmFloorPopulation Below = FCataclysmFloorPopulator::Populate(Plan, 1.0f, Deeper);
		for (const FCataclysmEnemyPlacement& Enemy : Below.Enemies)
		{
			if (Enemy.Creature != ECataclysmDungeonCreature::WalkingGrave)
			{
				continue;
			}
			++Graves;
			bool bRoom = true;
			for (int32 Which = 0; Which < 9; ++Which)
			{
				const int32 Beside = Plan.IndexOf(Enemy.Cell + FIntPoint(Which % 3 - 1, Which / 3 - 1));
				bRoom &= Beside != INDEX_NONE && Plan.Cells[Beside] == ECataclysmFloorCell::Floor && !Plan.Village.IsBarredAt(Beside);
			}
			GravesWithoutRoom += bRoom ? 0 : 1;
		}
		Wanted += People.Wanted;
		Placed += People.Enemies.Num();
		const float Share = static_cast<float>(People.Enemies.Num()) / FMath::Max(1, People.Wanted);
		if (Share < Worst)
		{
			Worst = Share;
			Emptiest = All[Index];
		}
	}
	const float Mean = static_cast<float>(Placed) / FMath::Max(1, Wanted);
	AddInfo(FString::Printf(TEXT("VILLAGE CREATURES: %d floors, %.1f cells of ground a floor; planned %.1f a floor, placed %.1f, %.3f of the planned; the emptiest "
								 "%.3f (%s)"),
							All.Num(), static_cast<float>(Ground) / All.Num(), static_cast<float>(Wanted) / All.Num(), static_cast<float>(Placed) / All.Num(),
							Mean, Worst, *Emptiest));
	TestEqual(TEXT("**cells of ground that cannot be reached from the start**"), Unreached, 0);
	TestEqual(TEXT("**floors without a free place of 16 m for the last floor's boss**"), NoBossPlace, 0);
	TestEqual(TEXT("**floors that four quarter turns do not give back**"), NotTurnedBack, 0);
	TestTrue(TEXT("CONTROL: cells stay ground with something on their middle"), Barred > 0);
	TestEqual(TEXT("**such cells whose thing was not turned with them**"), BarredWithNothingOnIt, 0);
	TestEqual(TEXT("**creatures off the ground or where something stands**"), OffTheGround, 0);
	AddInfo(FString::Printf(TEXT("VILLAGE GRAVES: %d Walking Graves on the %d floors, %d without room"), Graves, All.Num(), GravesWithoutRoom));
	TestTrue(TEXT("CONTROL: Walking Graves stand in the village"), Graves > 0);
	TestEqual(TEXT("**Walking Graves beside a wall, a grave or a cart**"), GravesWithoutRoom, 0);
	TestTrue(TEXT("CONTROL: creatures were planned and placed"), Wanted > 0 && Placed > 0);
	TestTrue(FString::Printf(TEXT("**the floors hold 0.80 of the planned on average (%.3f)**"), Mean), Mean >= 0.80f);
	TestTrue(FString::Printf(TEXT("**and none under 0.70 (%.3f, %s)**"), Worst, *Emptiest), Worst >= 0.70f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmDeathVillageLineTest,
	"Cataclysm.DeathVillage.TheConsoleLineWalksADungeonOfDeathThroughTheVillage",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * "2 77" begins a run that faces only Death and walks a dungeon of it whose every floor is the village: the floor that is built
 * has the village standing on it and creatures on its ground, none where something stands, and the last floor has its boss's place.
 * A line that is not understood is answered with how this one is written. Prints "VILLAGE LINE".
 */
bool FCataclysmDeathVillageLineTest::RunTest(const FString&)
{
	constexpr ECataclysmDungeonPlace Place = ECataclysmDungeonPlace::DeathVillage;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("set-up: a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	World->SetGameInstance(NewObject<UCataclysmGameInstance>());
	ACataclysmDungeonGameMode* Mode = World->SpawnActor<ACataclysmDungeonGameMode>();
	if (!TestNotNull(TEXT("set-up: a dungeon game mode"), Mode))
	{
		return false;
	}
	const FString Why = FCataclysmOpenDungeon::OpenAPlace(World, Place, {TEXT("nine")});
	TestTrue(FString::Printf(TEXT("a word it does not know is named, and how the line is written: %s"), *Why),
			 Why.Contains(TEXT("nine")) && Why.Contains(TEXT("Cataclysm.SilentVillage")));
	const FString Said = FCataclysmOpenDungeon::OpenAPlace(World, Place, {TEXT("2"), TEXT("77")});
	const UCataclysmEmpireRun* Run = UCataclysmGameInstance::EmpireRunFor(World, /*bStartIfNone=*/false);
	const FCataclysmDungeon* Walked = Run ? Run->FindDungeon(Mode->EmpireDungeonId) : nullptr;
	if (!TestNotNull(TEXT("a dungeon is walked"), Walked))
	{
		return false;
	}
	TestTrue(TEXT("Death sent it"), Walked->Cataclysm == ECataclysmType::Death);
	TestTrue(TEXT("**the dungeon is marked as the village**"), Walked->Place == Place);
	int32 OfTheVillage = 0;
	for (int32 Floor = 1; Floor <= Walked->Floors; ++Floor)
	{
		OfTheVillage += FCataclysmDungeonFloorRules::BriefFor(Mode->DungeonIdentity(), Floor).Layout == ECataclysmFloorLayout::DeathVillage ? 1 : 0;
	}
	TestEqual(TEXT("**every floor of it is the village**"), OfTheVillage, Walked->Floors);
	const ACataclysmDungeonFloor* Built = ACataclysmDungeonFloor::FindWithAnOpenEdge(World);
	if (!TestNotNull(TEXT("and so is the floor that was built"), Built))
	{
		return false;
	}
	const FCataclysmFloorPlan& Plan = Built->GetPlan();
	TestTrue(FString::Printf(TEXT("**the floor is a village (%s)**"), CataclysmFloorLayoutName(Plan.Layout)), Plan.Layout == ECataclysmFloorLayout::DeathVillage);
	const ACataclysmVillagePlace* Standing = Cast<ACataclysmVillagePlace>(Built->OpenGround());
	TestTrue(TEXT("**with the village standing on it**"), Standing && Standing->GetVillage() && Standing->GetVillage()->TriangleCount() > 0);
	int32 Creatures = 0;
	int32 OffTheGround = 0;
	int32 WhereSomethingStands = 0;
	for (TActorIterator<ACataclysmEnemyCharacter> It(World); It; ++It)
	{
		++Creatures;
		OffTheGround += Built->HasGroundUnder(It->GetActorLocation()) ? 0 : 1;
		const FIntPoint Cell = Built->CellOfWorld(It->GetActorLocation());
		WhereSomethingStands += Plan.Village.Cells.IsValidIndex(Plan.IndexOf(Cell)) && Plan.Village.Cells[Plan.IndexOf(Cell)] == ECataclysmVillageCell::Ground ? 0 : 1;
	}
	AddInfo(FString::Printf(TEXT("VILLAGE LINE: %s | %s turned %d quarters | %d creatures"), *Said, *Plan.Village.File, Plan.Village.Quarters, Creatures));
	TestTrue(TEXT("with creatures on it"), Creatures > 0);
	TestEqual(TEXT("**none of them off the walked ground**"), OffTheGround, 0);
	TestEqual(TEXT("**and none on a cell where something stands**"), WhereSomethingStands, 0);

	// THE LAST FLOOR HAS ITS BOSS'S PLACE.
	TestTrue(TEXT("set-up: the dungeon has more than one floor"), Walked->Floors > 1);
	TestTrue(TEXT("the last floor is built"), Mode->GoToFloor(Walked->Floors));
	const ACataclysmDungeonFloor* AtTheEnd = ACataclysmDungeonFloor::FindWithAnOpenEdge(World);
	TestTrue(TEXT("**the last floor is a village with a place for its boss, 16 m or more each way**"),
			 AtTheEnd && AtTheEnd->GetPlan().Layout == ECataclysmFloorLayout::DeathVillage && AtTheEnd->GetPlan().BossRoom.Width() >= 4
				 && AtTheEnd->GetPlan().BossRoom.Height() >= 4);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmDeathVillageStairsTest,
	"Cataclysm.DeathVillage.AFloorIsLeftByItsStairsAndHallsAfterItHaveTheirOwnSunAgain",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * A dungeon whose floors are the village, with nothing of the empire in it: the stairs stand on the floor's ground where the plan
 * has them, taking them leads to floor 2, which is another baked floor, and one village stands, not two. THE NIGHT is the village's:
 * the level's sun is its moon, turned with the floor. A FLOOR OF HALLS AFTER IT has no village and the level's own sun and sky
 * light again, as strong, of the colour and from where they were. Prints "VILLAGE STAIRS".
 */
bool FCataclysmDeathVillageStairsTest::RunTest(const FString&)
{
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("set-up: a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	// THE LEVEL'S OWN LIGHT, with numbers no night has.
	const FRotator SunFrom(-52.0, 31.0, 0.0);
	const FLinearColor SunColour(1.0f, 0.9f, 0.8f);
	const FLinearColor SkysColour(0.5f, 0.6f, 0.7f);
	ADirectionalLight* Sun = World->SpawnActor<ADirectionalLight>(FVector::ZeroVector, SunFrom);
	ASkyLight* Sky = World->SpawnActor<ASkyLight>();
	if (!TestTrue(TEXT("set-up: a sun and a sky light"), Sun && Sky))
	{
		return false;
	}
	Sun->GetLightComponent()->SetMobility(EComponentMobility::Movable);
	// A NEW SUN IS TURNED 46 DEGREES DOWN BY THE ENGINE, and `SpawnActor` puts the turn it is given on top of that (`ADirectionalLight`, `AActor::PostSpawnInitialize`),
	// so the sun gets its turn once more. The first run of this test, 2026-12-31, failed for it: the game had put the sun back where it had been.
	Sun->SetActorRotation(SunFrom);
	Sun->GetLightComponent()->SetIntensity(3.5f);
	Sun->GetLightComponent()->SetLightColor(SunColour);
	Sky->GetLightComponent()->SetMobility(EComponentMobility::Movable);
	Sky->GetLightComponent()->SetIntensity(8.25f);
	Sky->GetLightComponent()->SetLightColor(SkysColour);
	const auto Villages = [World]()
	{
		int32 Standing = 0;
		for (TActorIterator<ACataclysmVillageGround> It(World); It; ++It)
		{
			Standing += IsValid(*It) && !It->IsActorBeingDestroyed() ? 1 : 0;
		}
		return Standing;
	};

	ACataclysmDungeonGameMode* Mode = World->SpawnActor<ACataclysmDungeonGameMode>();
	if (!TestNotNull(TEXT("set-up: a dungeon game mode"), Mode))
	{
		return false;
	}
	Mode->Layout = ECataclysmFloorLayout::DeathVillage;
	Mode->DungeonSeed = 77;
	Mode->GoToFloor(1);
	const ACataclysmDungeonFloor* First = Mode->CurrentFloor;
	if (!TestTrue(TEXT("**the first floor is the village**"), First && First->GetPlan().Layout == ECataclysmFloorLayout::DeathVillage))
	{
		return false;
	}
	const FString FirstFile = First->GetPlan().Village.File;
	const int32 Quarters = First->GetPlan().Village.Quarters;
	TestEqual(TEXT("one village stands"), Villages(), 1);
	TestTrue(TEXT("**the stairs stand on the floor's ground**"), First->GetPlan().IsFloor(First->GetPlan().Exit));
	TestTrue(TEXT("**where the plan has them**"), Mode->Stairs && FVector::Dist2D(Mode->Stairs->GetActorLocation(), First->ExitWorld()) < 1.0);
	TestTrue(FString::Printf(TEXT("**the sun is the village's moon (%.3f)**"), Sun->GetLightComponent()->Intensity),
			 FMath::IsNearlyEqual(Sun->GetLightComponent()->Intensity, ACataclysmVillageGround::MoonIntensity * ACataclysmVillageGround::LightScale(), 0.001f));
	TestTrue(TEXT("**turned with the floor**"),
			 Sun->GetActorForwardVector().Equals(ACataclysmVillageGround::MoonGoesOver(Quarters).GetSafeNormal(), 0.01));
	TestTrue(TEXT("and the sky light is the night's"),
			 FMath::IsNearlyEqual(Sky->GetLightComponent()->Intensity, ACataclysmVillageGround::SkyIntensity * ACataclysmVillageGround::LightScale(), 0.001f));

	// DOWN THE STAIRS.
	const TArray<FName> Sealed = Mode->StairsSealedBy();
	TestTrue(FString::Printf(TEXT("nothing seals the stairs (%s)"), Sealed.IsEmpty() ? TEXT("nothing") : *Sealed[0].ToString()), Sealed.IsEmpty());
	Mode->HandleStairsTaken();
	TestEqual(TEXT("**taking the stairs leads to floor 2**"), Mode->FloorNumber, 2);
	TestEqual(TEXT("**as one floor descended**"), Mode->FloorsDescended, 1);
	const ACataclysmDungeonFloor* Second = Mode->CurrentFloor;
	const bool bVillageAgain = Second && Second->GetPlan().Layout == ECataclysmFloorLayout::DeathVillage;
	TestTrue(TEXT("**which is the village too**"), bVillageAgain);
	const FString SecondFile = bVillageAgain ? Second->GetPlan().Village.File : FString();
	TestTrue(FString::Printf(TEXT("**another baked floor (%s, then %s)**"), *FirstFile, *SecondFile), bVillageAgain && SecondFile != FirstFile);
	TestEqual(TEXT("**and one village stands, not two**"), Villages(), 1);
	if (bVillageAgain)
	{
		TestTrue(TEXT("with the moon turned as this floor is"),
				 Sun->GetActorForwardVector().Equals(ACataclysmVillageGround::MoonGoesOver(Second->GetPlan().Village.Quarters).GetSafeNormal(), 0.01));
	}

	// HALLS AFTER IT.
	Mode->Layout = ECataclysmFloorLayout::Halls;
	Mode->GoToFloor(3);
	const ACataclysmDungeonFloor* Third = Mode->CurrentFloor;
	TestTrue(TEXT("set-up: the third floor is halls"), Third && Third->GetPlan().Layout == ECataclysmFloorLayout::Halls);
	TestEqual(TEXT("**no village stands over halls**"), Villages(), 0);
	TestTrue(FString::Printf(TEXT("**the sun is as strong as it was (%.3f)**"), Sun->GetLightComponent()->Intensity),
			 FMath::IsNearlyEqual(Sun->GetLightComponent()->Intensity, 3.5f, 0.001f));
	TestTrue(TEXT("**of its own colour**"), Sun->GetLightComponent()->GetLightColor().Equals(SunColour, 0.02f));
	TestTrue(TEXT("**and shines from where it did**"), Sun->GetActorRotation().Equals(SunFrom, 0.01));
	TestTrue(FString::Printf(TEXT("**the sky light is as strong as it was (%.3f)**"), Sky->GetLightComponent()->Intensity),
			 FMath::IsNearlyEqual(Sky->GetLightComponent()->Intensity, 8.25f, 0.001f));
	TestTrue(TEXT("**and of its own colour**"), Sky->GetLightComponent()->GetLightColor().Equals(SkysColour, 0.02f));
	AddInfo(FString::Printf(TEXT("VILLAGE STAIRS: %s turned %d quarters, then %s, then halls"), *FirstFile, Quarters, *SecondFile));
	return true;
}

#endif // WITH_AUTOMATION_TESTS
