// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "Components/InstancedStaticMeshComponent.h"
#include "Dungeon/CataclysmDungeonFloor.h"
#include "Dungeon/CataclysmFloorGenerator.h"
#include "Dungeon/CataclysmFloorPlan.h"
#include "Dungeon/CataclysmOpenGround.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Materials/MaterialInstance.h"
#include "Materials/MaterialInterface.h"
#include "ProceduralMeshComponent.h"
#include "Tests/CataclysmTestWorld.h"

/**
 * The dungeons' own stone (`docs/DECISIONS.md`, 2026-12-23): what wears it, and that the pieces on top of the walls change nothing but the look.
 * Nothing here is drawn, so none of these tests can say how it looks.
 */
namespace CataclysmDungeonStoneTest
{
	struct FStanding
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		ACataclysmDungeonFloor* Floor = World ? World->SpawnActor<ACataclysmDungeonFloor>(FVector::ZeroVector, FRotator::ZeroRotator) : nullptr;

		~FStanding()
		{
			if (World)
			{
				World->DestroyWorld(false);
			}
		}

		bool Build(FAutomationTestBase& Test, ECataclysmFloorLayout Layout) const
		{
			FCataclysmFloorRequest Request;
			Request.DungeonSeed = 1;
			Request.FloorNumber = 1;
			Request.Layout = Layout;
			return Test.TestNotNull(TEXT("set-up: a floor"), Floor)
				&& Test.TestTrue(TEXT("set-up: it is built"), Floor->Build(FCataclysmFloorGenerator::Generate(Request)));
		}
	};

	/** How many square metres the tops of these blocks have, seen from above. */
	double TopsOf(const UInstancedStaticMeshComponent& Blocks)
	{
		double Whole = 0.0;
		for (int32 Index = 0; Index < Blocks.GetInstanceCount(); ++Index)
		{
			FTransform Block;
			Blocks.GetInstanceTransform(Index, Block, /*bWorldSpace=*/true);
			Whole += Block.GetScale3D().X * Block.GetScale3D().Y;
		}
		return Whole;
	}

	/** How many the pieces cover, and how far the worst of them lies from the height of the walls' tops. */
	double CoveredBy(const ACataclysmDungeonFloor& Floor, double& OutWorstHeight)
	{
		double Whole = 0.0;
		OutWorstHeight = 0.0;
		for (int32 Kind = 0; Kind < Floor.WallTops.Num(); ++Kind)
		{
			const double Long = Kind < ACataclysmDungeonFloor::LongWallTops ? 4.0 : 2.0;
			for (int32 Index = 0; Index < Floor.WallTops[Kind]->GetInstanceCount(); ++Index)
			{
				FTransform Piece;
				Floor.WallTops[Kind]->GetInstanceTransform(Index, Piece, /*bWorldSpace=*/true);
				Whole += Long * 2.0 * Piece.GetScale3D().X * Piece.GetScale3D().Y;
				OutWorstHeight = FMath::Max(OutWorstHeight, FMath::Abs(Piece.GetLocation().Z - ACataclysmDungeonFloor::WallHeightCm));
			}
		}
		return Whole;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmDungeonStoneIsWornTest, "Cataclysm.DungeonStone.TheFloorAndTheWallsWearOurOwnStoneAndTheNexusRoomItsOwn",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmDungeonStoneIsWornTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmDungeonStoneTest;
	const UMaterialInterface* GroundStone = LoadObject<UMaterialInterface>(nullptr, ACataclysmDungeonFloor::GroundStonePath);
	const UMaterialInterface* WallStone = LoadObject<UMaterialInterface>(nullptr, ACataclysmDungeonFloor::WallStonePath);
	const FStanding Standing;
	if (!TestNotNull(TEXT("the ground's stone is there"), GroundStone) || !TestNotNull(TEXT("the walls' stone is there"), WallStone)
		|| !Standing.Build(*this, ECataclysmFloorLayout::CataclysmBossRoom))
	{
		return false;
	}
	const ACataclysmDungeonFloor& Floor = *Standing.Floor;
	TestTrue(TEXT("the ground"), Floor.Ground->GetMaterial(0) == GroundStone);
	TestTrue(TEXT("the walls"), Floor.Walls->GetMaterial(0) == WallStone);
	TestTrue(TEXT("the hidden chamber's ground"), Floor.ChamberGround->GetMaterial(0) == GroundStone);
	TestTrue(TEXT("the hidden chamber's walls"), Floor.ChamberWalls->GetMaterial(0) == WallStone);
	TestTrue(TEXT("**a round boss room's floor**"), Floor.RoundRoom->GetMaterial(0) == GroundStone);
	TestTrue(TEXT("**and its wall**"), Floor.RoundRoom->GetMaterial(1) == WallStone);

	if (!Standing.Build(*this, ECataclysmFloorLayout::CataclysmNexusRoom))
	{
		return false;
	}
	for (int32 Section = 0; Section < Floor.RoundRoom->GetNumSections(); ++Section)
	{
		const UMaterialInterface* Worn = Floor.RoundRoom->GetMaterial(Section);
		TestTrue(FString::Printf(TEXT("**the Nexus room's part %d keeps its own**"), Section), Worn != GroundStone && Worn != WallStone);
	}

	// A TOWN, A FIELD AND ISLANDS colour the plain cube's material in greys of their own, which our stone would not take.
	for (const ECataclysmFloorLayout Open : {ECataclysmFloorLayout::VoidTown, ECataclysmFloorLayout::WarField,
											 ECataclysmFloorLayout::LavaIslands})
	{
		if (!Standing.Build(*this, Open) || !TestNotNull(TEXT("set-up: an open ground"), Floor.OpenGround()))
		{
			return false;
		}
		TArray<UInstancedStaticMeshComponent*> Pieces;
		Floor.OpenGround()->GetComponents(Pieces);
		int32 Greys = 0;
		for (const UInstancedStaticMeshComponent* Piece : Pieces)
		{
			const UMaterialInstance* Grey = Cast<UMaterialInstance>(Piece->GetMaterial(0));
			if (Grey && Grey->Parent)
			{
				++Greys;
				TestTrue(FString::Printf(TEXT("**%s keeps its grey**"), *Piece->GetName()), Grey->Parent != GroundStone && Grey->Parent != WallStone);
			}
		}
		TestTrue(TEXT("CONTROL: grey pieces were looked at"), Greys > 0);
		TestEqual(TEXT("**no piece lies on top of a wall there**"), Floor.WallTopCount(), 0);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmDungeonWallTopsLieOnEveryBlockTest, "Cataclysm.DungeonStone.PiecesCoverTheTopOfEveryWallBlockAndNoRoundWall",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmDungeonWallTopsLieOnEveryBlockTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmDungeonStoneTest;
	const FStanding Standing;
	for (uint8 Index = 0; Index < static_cast<uint8>(ECataclysmFloorLayout::Count); ++Index)
	{
		const ECataclysmFloorLayout Layout = static_cast<ECataclysmFloorLayout>(Index);
		// THE SAME ACTOR EACH TIME, as in play, so what a floor leaves lying is found on the next one.
		if (!Standing.Build(*this, Layout))
		{
			return false;
		}
		double WorstHeight = 0.0;
		const double Covered = CoveredBy(*Standing.Floor, WorstHeight);
		const TCHAR* Name = CataclysmFloorLayoutName(Layout);
		TestEqual(FString::Printf(TEXT("**%s: square metres covered are those of the blocks' tops**"), Name), Covered, TopsOf(*Standing.Floor->Walls), 0.1);
		TestTrue(FString::Printf(TEXT("%s: every piece lies at the walls' height"), Name), WorstHeight < 0.1);
		if (Layout != ECataclysmFloorLayout::CataclysmGraveyard)
		{
			TestEqual(FString::Printf(TEXT("%s: one piece for each block"), Name), Standing.Floor->WallTopCount(), Standing.Floor->WallBlockCount());
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmDungeonWallTopsAreOnlySeenTest, "Cataclysm.DungeonStone.NothingCollidesWithAPieceAndTheHiddenChamberTakesItsOwnAway",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmDungeonWallTopsAreOnlySeenTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmDungeonStoneTest;
	const FStanding Standing;
	if (!Standing.Build(*this, static_cast<ECataclysmFloorLayout>(0)))
	{
		return false;
	}
	ACataclysmDungeonFloor& Floor = *Standing.Floor;
	if (!TestEqual(TEXT("eight models"), Floor.WallTops.Num(), ACataclysmDungeonFloor::WallTopKinds))
	{
		return false;
	}
	for (const UInstancedStaticMeshComponent* Tops : Floor.WallTops)
	{
		TestNotNull(FString::Printf(TEXT("%s has its model"), *Tops->GetName()), Tops->GetStaticMesh().Get());
		TestTrue(TEXT("**nothing collides with it**"), Tops->GetCollisionEnabled() == ECollisionEnabled::NoCollision);
		TestFalse(TEXT("**the navigation system does not see it**"), Tops->CanEverAffectNavigation());
		TestFalse(TEXT("it casts no shadow"), Tops->CastShadow != 0);
	}

	const int32 Before = Floor.WallTopCount();
	TestTrue(TEXT("CONTROL: pieces lie on the walls"), Before > 0);
	if (!TestTrue(TEXT("set-up: a hidden chamber"), Floor.BuildHiddenChamber(FIntPoint(-20, -20), 3)))
	{
		return false;
	}
	TestEqual(TEXT("**the chamber's walls have theirs**"), Floor.WallTopCount(), Before + Floor.HiddenChamberWallBlockCount());
	Floor.ClearHiddenChamber();
	TestEqual(TEXT("**and they go with it**"), Floor.WallTopCount(), Before);
	return true;
}

#endif // WITH_AUTOMATION_TESTS
