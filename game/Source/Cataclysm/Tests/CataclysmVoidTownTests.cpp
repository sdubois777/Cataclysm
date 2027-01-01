// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmMinion.h"
#include "AbilitySystem/CataclysmMovement.h"
#include "AbilitySystem/CataclysmSkillShape.h"
#include "AbilitySystem/CataclysmSkillSlots.h"
#include "AbilitySystem/CataclysmSkillTemplates.h"
#include "AbilitySystem/CataclysmTargeting.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/LightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/PostProcessComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Dungeon/CataclysmDungeonFloor.h"
#include "Dungeon/CataclysmDungeonGameMode.h"
#include "Dungeon/CataclysmDungeonStairs.h"
#include "Dungeon/CataclysmFieldPieces.h"
#include "Dungeon/CataclysmFloorBrief.h"
#include "Dungeon/CataclysmFloorGenerator.h"
#include "Dungeon/CataclysmFloorPlan.h"
#include "Dungeon/CataclysmFloorPopulation.h"
#include "Dungeon/CataclysmOpenDungeon.h"
#include "Dungeon/CataclysmOpenGround.h"
#include "Dungeon/CataclysmTownGround.h"
#include "Dungeon/CataclysmTownPieces.h"
#include "Dungeon/CataclysmTownPlan.h"
#include "Empire/CataclysmEmpireRun.h"
#include "Empire/CataclysmRoster.h"
#include "Empire/CataclysmSurge.h"
#include "Engine/DirectionalLight.h"
#include "Engine/ExponentialHeightFog.h"
#include "Engine/SkyLight.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Interface/CataclysmFloorMap.h"
#include "Items/CataclysmDroppedItem.h"
#include "Misc/ScopeExit.h"
#include "Player/CataclysmGameInstance.h"
#include "Player/CataclysmPlayerController.h"
#include "Player/CataclysmPlayerState.h"
#include "Save/CataclysmSaveRecords.h"
#include "Save/CataclysmSaveStorage.h"
#include "Tests/CataclysmOpenGroundFixture.h"
#include "Tests/CataclysmSaveFixtures.h"
#include "Tests/CataclysmTestWorld.h"

/**
 * The Void's town, step 1 of 4: a floor over a depth (`docs/DECISIONS.md`, 2026-12-23). The plan over 200 seeds, what is
 * put up from it, the edge that stops bodies and lets shots and leaps over, and the console line `Cataclysm.VoidTown`.
 *
 * WHAT THESE CANNOT SAY. The harness draws nothing, so whether a town reads as one is for a picture and for the owner's
 * walk. That a character can walk one from end to end on the navigation mesh is the editor module's
 * `Cataclysm.DungeonFloor.ACharacterCanPathFromTheArrivalPointToTheStairs`, which asks every layout.
 */
namespace CataclysmVoidTownTest
{
	using namespace CataclysmOpenGroundFixture;

	FCataclysmFloorPlan Town(int32 Seed, int32 FloorNumber = 1, bool bBossRoom = false)
	{
		return Made(ECataclysmFloorLayout::VoidTown, Seed, FloorNumber, bBossRoom);
	}

	/** Whether two blocks share a street for two cells or more. */
	bool SideBySide(const FIntRect& A, const FIntRect& B)
	{
		const int32 GapX = FMath::Max(A.Min.X, B.Min.X) - FMath::Min(A.Max.X, B.Max.X);
		const int32 GapY = FMath::Max(A.Min.Y, B.Min.Y) - FMath::Min(A.Max.Y, B.Max.Y);
		return (GapX <= 4 && GapY <= -2) || (GapY <= 4 && GapX <= -2);
	}

	/** The longest unbroken part of the straight line between two places that lies in solid cells, in cm. */
	int32 SolidCmBetween(const ACataclysmDungeonFloor& Floor, const FVector& From, const FVector& To)
	{
		const int32 Steps = FMath::Max(1, FMath::CeilToInt32(FVector::Dist2D(From, To)));
		int32 Longest = 0;
		int32 Running = 0;
		for (int32 Step = 0; Step <= Steps; ++Step)
		{
			const FIntPoint Cell = Floor.CellOfWorld(FMath::Lerp(From, To, static_cast<double>(Step) / Steps));
			Running = Floor.GetPlan().HasASolidOn(Cell) ? Running + 1 : 0;
			Longest = FMath::Max(Longest, Running);
		}
		return Longest;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmVoidTownPlanTest,
	"Cataclysm.VoidTown.TwoHundredSeedsGiveTownsThatKeepEveryRule",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The rules of the plan over 200 seeds, one floor in four with a boss room: every walked cell reached from the arrival,
 * no passage under two cells, the stairs inside the chapel, no two places of one kind side by side, at least ten places on
 * a ridge and twelve on the others, 600 cells or more, at most 420 m to the stairs, no corner farther than 75 cells from
 * the opposite one, and room for twenty groups. Over the 200, the middle town has 920 to 1,020 walked cells. Prints
 * "TOWNS".
 */
bool FCataclysmVoidTownPlanTest::RunTest(const FString&)
{
	using namespace CataclysmVoidTownTest;

	constexpr int32 Seeds = 200;
	TArray<int32> Cells;
	TArray<int32> Walks;
	TArray<int32> Places;
	int32 ByOutline[static_cast<int32>(ECataclysmTownOutline::Count)] = {};
	for (int32 Seed = 1; Seed <= Seeds; ++Seed)
	{
		const FCataclysmFloorPlan Plan = Town(Seed, 1, Seed % 4 == 0);
		const FString Which = FString::Printf(TEXT("town %d"), Seed);
		if (!TestTrue(Which + TEXT(" is made"), Plan.IsBuilt() && !Plan.Town.IsEmpty()))
		{
			return false;
		}
		const TArray<int32> Distance = CataclysmFloorDistancesFrom(Plan, Plan.Entrance);
		int32 Unreached = 0;
		int32 Narrow = 0;
		for (int32 Index = 0; Index < Plan.Cells.Num(); ++Index)
		{
			const FIntPoint Cell = Plan.CellAt(Index);
			if (!Plan.IsFloor(Cell))
			{
				continue;
			}
			Unreached += Distance[Index] == INDEX_NONE ? 1 : 0;
			Narrow += TwoWideAt(Plan, Cell) || TwoWideAt(Plan, Cell - FIntPoint(1, 0))
				|| TwoWideAt(Plan, Cell - FIntPoint(0, 1)) || TwoWideAt(Plan, Cell - FIntPoint(1, 1)) ? 0 : 1;
		}
		int32 Alike = 0;
		for (int32 A = 0; A < Plan.Town.Blocks.Num(); ++A)
		{
			for (int32 B = 0; B < A; ++B)
			{
				Alike += Plan.Town.Blocks[A].Kind == Plan.Town.Blocks[B].Kind
					&& SideBySide(Plan.Town.Blocks[A].Rect, Plan.Town.Blocks[B].Rect) ? 1 : 0;
			}
		}
		TArray<FIntPoint> Sites;
		for (int32 Index = 0; Index < Plan.Cells.Num(); ++Index)
		{
			const FIntPoint Cell = Plan.CellAt(Index);
			const bool bFar = !Sites.ContainsByPredicate([&Cell](const FIntPoint& Other)
				{ return FMath::Abs(Other.X - Cell.X) + FMath::Abs(Other.Y - Cell.Y) < 4; });
			if (bFar && Distance[Index] >= FCataclysmFloorPopulator::LeastCellsFromEntrance && HasRoomForAFight(Plan, Cell)
				&& !Plan.IsInBossRoomOrItsWall(Cell))
			{
				Sites.Add(Cell);
			}
		}
		const int32 Walk = Distance[Plan.IndexOf(Plan.Exit)];
		TestEqual(Which + TEXT(": walked cells not reached from the arrival"), Unreached, 0);
		TestEqual(Which + TEXT(": walked cells in no square of two by two"), Narrow, 0);
		TestEqual(Which + TEXT(": places cut off by a passage under two cells"), TwoWideCutOff(Plan), 0);
		TestTrue(Which + TEXT(": the stairs are inside the chapel"), Plan.Town.ChapelRoom.Contains(Plan.Exit));
		TestEqual(Which + TEXT(": places of one kind side by side"), Alike, 0);
		TestTrue(Which + TEXT(": enough places"),
				 Plan.Town.PlacesReached() >= (Plan.Town.Outline == ECataclysmTownOutline::Ridge ? 10 : 12));
		TestTrue(Which + TEXT(": 600 walked cells or more"), Plan.FloorCount() >= 600);
		TestTrue(Which + FString::Printf(TEXT(": at most 420 m to the stairs (%d cells)"), Walk), Walk > 0 && Walk <= 105);
		TestTrue(Which + TEXT(": 75 cells or fewer from corner to corner"),
				 Plan.Width * Plan.Width + Plan.Height * Plan.Height <= 75 * 75);
		TestTrue(Which + FString::Printf(TEXT(": room for twenty groups (%d)"), Sites.Num()), Sites.Num() >= 20);
		Cells.Add(Plan.FloorCount());
		Walks.Add(Walk * 4);
		Places.Add(Plan.Town.PlacesReached());
		++ByOutline[static_cast<int32>(Plan.Town.Outline)];
		if (HasAnyErrors())
		{
			return false;
		}
	}
	Cells.Sort();
	Walks.Sort();
	Places.Sort();
	AddInfo(FString::Printf(TEXT("TOWNS: %d seeds; walked cells %d, middle %d, %d; to the stairs %d m, middle %d, %d; places "
								 "%d, middle %d, %d; whole %d, torn %d, round a hole %d, ridge %d"),
							Seeds, Cells[0], Cells[Seeds / 2], Cells.Last(), Walks[0], Walks[Seeds / 2], Walks.Last(),
							Places[0], Places[Seeds / 2], Places.Last(), ByOutline[0], ByOutline[1], ByOutline[2],
							ByOutline[3]));
	TestTrue(TEXT("**the middle town has 920 to 1,020 walked cells**"),
			 Cells[Seeds / 2] >= 920 && Cells[Seeds / 2] <= 1020);
	for (const int32 Count : ByOutline)
	{
		TestTrue(TEXT("each of the four outlines is among them"), Count > 0);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmVoidTownUnchangedTest,
	"Cataclysm.VoidTown.TwoHundredTownsAreTheOnesFromBeforeWarsField",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * War's field took over one of the town's checks on 2026-12-23, and no town may change by that: every cell and both ends of
 * 200 towns, in one number. The number was printed by a stand-alone build of the generator whose 200 towns were the same,
 * character for character, as those of the code before. CHANGE IT ONLY WITH A CHANGE THAT IS MEANT TO CHANGE TOWNS.
 */
bool FCataclysmVoidTownUnchangedTest::RunTest(const FString&)
{
	uint32 Sum = 2166136261u;
	const auto Add = [&Sum](int32 Value) { Sum = (Sum ^ static_cast<uint32>(Value)) * 16777619u; };
	for (int32 Seed = 1; Seed <= 200; ++Seed)
	{
		const FCataclysmFloorPlan Plan = CataclysmVoidTownTest::Town(Seed, 1, Seed % 4 == 0);
		for (const int32 Value : {Plan.Width, Plan.Height, Plan.Entrance.X, Plan.Entrance.Y, Plan.Exit.X, Plan.Exit.Y})
		{
			Add(Value);
		}
		for (const ECataclysmTownCell Cell : Plan.Town.Cells)
		{
			Add(static_cast<int32>(Cell));
		}
	}
	TestEqual(TEXT("**the 200 towns, in one number**"), static_cast<int64>(Sum), static_cast<int64>(2061729085));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmVoidTownFollowingFloorsTest,
	"Cataclysm.VoidTown.TwoFollowingFloorsNeverHaveTheSameOutline",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** Thirty dungeons, ten floors down each: the outline of a floor is not the one above it, and the floor is as told. */
bool FCataclysmVoidTownFollowingFloorsTest::RunTest(const FString&)
{
	using namespace CataclysmVoidTownTest;

	int32 Same = 0;
	int32 NotAsTold = 0;
	for (int32 Seed = 1; Seed <= 30; ++Seed)
	{
		for (int32 Floor = 1; Floor <= 10; ++Floor)
		{
			const ECataclysmTownOutline Here = FCataclysmTownMaker::OutlineOf(Seed, Floor);
			Same += Here == FCataclysmTownMaker::OutlineOf(Seed, Floor + 1) ? 1 : 0;
			// THE FIRST TWO FLOORS ARE MADE, so the rule asked above is the one the floors are made by.
			NotAsTold += Floor <= 2 && Town(Seed, Floor).Town.Outline != Here ? 1 : 0;
		}
	}
	TestEqual(TEXT("**two following floors with the same outline**"), Same, 0);
	TestEqual(TEXT("floors made with another outline than the rule's"), NotAsTold, 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmVoidTownGroupsTest,
	"Cataclysm.VoidTown.ABigGroupHasAFreeCircleAndAStreetHoldsThreeAtMost",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Sixty towns with the Void's creatures: no group whose middle has no free circle of 12 m has more than three creatures
 * and the one that may join it, and the towns hold what their area asks for as today's floors do. THE CONTROL: some group
 * of more than four stands in each town, so the rule is not kept by placing none.
 */
bool FCataclysmVoidTownGroupsTest::RunTest(const FString&)
{
	using namespace CataclysmVoidTownTest;

	int32 TooManyInAStreet = 0;
	int32 TownsWithNoBigGroup = 0;
	int32 Wanted = 0;
	int32 Placed = 0;
	int32 InTheChapel = 0;
	float Worst = 1.0f;
	FCataclysmFloorBrief Brief;
	Brief.Cataclysm = ECataclysmType::Void;
	// THE GROUPS OF MORE THAN FOUR ARE THE IMPS, and with the Gorge and the Splinterer placed the Void has none: the rule is
	// asked with the two switched off, and how full the towns are in both ways.
	float WorstAsPlayed = 1.0f;
	float SharesAsPlayed = 0.0f;
	constexpr int32 Towns = 60;
	for (int32 Seed = 1; Seed <= Towns; ++Seed)
	{
		const FCataclysmFloorPlan Plan = Town(Seed, 1, /*bBossRoom=*/true);
		const FCataclysmFloorPopulation AsPlayed = FCataclysmFloorPopulator::Populate(Plan, 1.0f, Brief);
		const float Share = static_cast<float>(AsPlayed.Enemies.Num()) / FMath::Max(1, AsPlayed.Wanted);
		WorstAsPlayed = FMath::Min(WorstAsPlayed, Share);
		SharesAsPlayed += Share / Towns;
		const TGuardValue<bool> NoGorge(FCataclysmFloorPopulator::bTheGorgeIsPlaced, false);
		const TGuardValue<bool> NoSplinterer(FCataclysmFloorPopulator::bTheSplintererIsPlaced, false);
		const FCataclysmFloorPopulation People = FCataclysmFloorPopulator::Populate(Plan, 1.0f, Brief);
		TArray<int32> InGroup;
		InGroup.SetNumZeroed(People.PackSites.Num());
		for (const FCataclysmEnemyPlacement& Enemy : People.Enemies)
		{
			if (InGroup.IsValidIndex(Enemy.Pack))
			{
				++InGroup[Enemy.Pack];
			}
			InTheChapel += Plan.IsInBossRoomOrItsWall(Enemy.Cell) ? 1 : 0;
		}
		bool bABigGroup = false;
		for (int32 Group = 0; Group < InGroup.Num(); ++Group)
		{
			bABigGroup |= InGroup[Group] > 4;
			TooManyInAStreet += InGroup[Group] > 4 && !HasRoomForAFight(Plan, People.PackSites[Group]) ? 1 : 0;
		}
		TownsWithNoBigGroup += bABigGroup ? 0 : 1;
		Wanted += People.Wanted;
		Placed += People.Enemies.Num();
		Worst = FMath::Min(Worst, static_cast<float>(People.Enemies.Num()) / FMath::Max(1, People.Wanted));
	}
	AddInfo(FString::Printf(TEXT("TOWN GROUPS: 60 towns, wanted %d, placed %d, the emptiest %.2f of its number; %d with no "
								 "group of more than four"),
							Wanted, Placed, Worst, TownsWithNoBigGroup));
	AddInfo(FString::Printf(TEXT("TOWN GROUPS AS PLAYED: with the Gorge and the Splinterer the emptiest of %d towns holds %.3f of its "
								 "number and the average town %.3f"), Towns, WorstAsPlayed, SharesAsPlayed));
	TestEqual(TEXT("**groups of more than four where there is no free circle**"), TooManyInAStreet, 0);
	TestTrue(TEXT("control: most towns have a group of more than four"), TownsWithNoBigGroup <= 6);
	TestEqual(TEXT("nothing waits in a chapel kept for a boss"), InTheChapel, 0);
	TestTrue(TEXT("**the emptiest holds three quarters of its number**"), Worst >= 0.75f);
	// LESS THAN THAT IN THE EMPTIEST, because the two stand alone or in pairs where a group of six stood (ruled 2026-12-30).
	TestTrue(FString::Printf(TEXT("**with the Gorge and the Splinterer placed the emptiest holds 0.70: %.3f**"), WorstAsPlayed), WorstAsPlayed >= 0.70f);
	TestTrue(FString::Printf(TEXT("**and the average town 0.80: %.3f**"), SharesAsPlayed), SharesAsPlayed >= 0.80f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmVoidTownPiecesTest,
	"Cataclysm.VoidTown.ItsPiecesStandOnlyOnATownsFloor",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * A floor actor built as a town, as another town, and as Halls. The town's actor is there for the two towns, the same one,
 * and gone for the Halls; its edge has a piece for every side and corner where walked ground ends; nothing of it may move
 * or is told to the navigation but what stops a body; the floor's own ground is hidden in a town and drawn in the Halls;
 * and a thing with walked ground straight behind it, as the camera sees it, is low. Prints "TOWN PIECES".
 */
bool FCataclysmVoidTownPiecesTest::RunTest(const FString&)
{
	using namespace CataclysmVoidTownTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	ACataclysmDungeonFloor* Floor =
		World->SpawnActor<ACataclysmDungeonFloor>(FVector::ZeroVector, FRotator::ZeroRotator);
	if (!TestNotNull(TEXT("a floor"), Floor))
	{
		return false;
	}
	const auto TownActors = [World]()
	{
		int32 Found = 0;
		for (TActorIterator<ACataclysmTownGround> It(World); It; ++It)
		{
			Found += IsValid(*It) ? 1 : 0;
		}
		return Found;
	};

	const FCataclysmFloorPlan First = Town(1);
	if (!TestTrue(TEXT("a town is built"), Floor->Build(First) && Floor->OpenGround() != nullptr))
	{
		return false;
	}
	const ACataclysmOpenGround* Pieces = Floor->OpenGround();
	TestTrue(TEXT("they are the town's"), Pieces->IsA<ACataclysmTownGround>());
	// THE SAME CELLS AS ANOTHER LAYOUT need this many pieces of wall.
	FCataclysmFloorPlan AsHalls = First;
	AsHalls.Layout = ECataclysmFloorLayout::Halls;
	TestEqual(TEXT("**its edge has a piece for every side and corner where walked ground ends**"),
			  Pieces->Edge->GetInstanceCount(), ACataclysmDungeonFloor::WallPiecesFor(AsHalls));
	TestEqual(TEXT("and there is no wall of the floor's own"), Floor->WallBlockCount(), 0);
	TestFalse(TEXT("the floor's own ground is not drawn"), Floor->Ground->IsVisible());
	TestEqual(TEXT("and is still there to walk on, a block a cell"), Floor->GroundBlockCount(), First.FloorCount());
	TestFalse(TEXT("the aiming surface is not told to the navigation"), Pieces->AimSurface->CanEverAffectNavigation());
	int32 MayMove = 0;
	TInlineComponentArray<UPrimitiveComponent*> Parts(Pieces);
	for (const UPrimitiveComponent* Part : Parts)
	{
		MayMove += Part->Mobility == EComponentMobility::Static ? 0 : 1;
	}
	TestEqual(TEXT("**none of its pieces may move**"), MayMove, 0);
	// THE REAL PIECES: each one the plan asks for is there, and what stops a body where one walks is known to the navigation. Where they stand
	// and that none hides a way is `Cataclysm.TownStanding.`, over two hundred floors.
	const ACataclysmTownGround* const TownPieces = Cast<ACataclysmTownGround>(Pieces);
	const FCataclysmTownStanding& Standing = TownPieces->GetStanding();
	TestTrue(TEXT("set-up: there are houses, a chapel and arms"), Standing.Pieces.Num() > 100);
	TestEqual(TEXT("**every piece stands with its own model**"), TownPieces->PiecesUp(), Standing.Pieces.Num());
	int32 High = 0, Low = 0, Far = 0;
	for (const FCataclysmTownSolid& Solid : Standing.Blocked)
	{
		const bool bLow = Solid.Size.Z < FCataclysmTownSolid::ShotsPassBelowCm;
		Low += bLow ? 1 : 0;
		High += !bLow && Solid.bOnWalkedGround ? 1 : 0;
		Far += !bLow && !Solid.bOnWalkedGround ? 1 : 0;
	}
	TestEqual(TEXT("**what is low stops a body**"), TownPieces->LowStops->GetInstanceCount(), Low);
	TestEqual(TEXT("**and what is high on walked ground, a body and a shot**"), TownPieces->HighStops->GetInstanceCount(), High);
	TestEqual(TEXT("and houses and walls beside it, a shot"), Pieces->Solids->GetInstanceCount(), Far);
	TestTrue(TEXT("set-up: there is some of each"), Low > 0 && High > 0 && Far > 0);
	TestTrue(TEXT("**the navigation knows them**"), TownPieces->LowStops->CanEverAffectNavigation() && TownPieces->HighStops->CanEverAffectNavigation());
	TestEqual(TEXT("a body is stopped by a low wall"), TownPieces->LowStops->GetCollisionResponseToChannel(ECC_Pawn), ECR_Block);
	AddInfo(FString::Printf(TEXT("TOWN PIECES: %d of the edge, %d beside the ways, %d high and %d low on them, %d pieces, %lld triangles"),
							Pieces->Edge->GetInstanceCount(), Far, High, Low, TownPieces->PiecesUp(), Pieces->TriangleCount()));

	const FCataclysmFloorPlan Second = Town(2);
	Floor->Build(Second);
	TestTrue(TEXT("a following town keeps the actor and its models"), Floor->OpenGround() == Pieces);
	FCataclysmFloorPlan SecondAsHalls = Second;
	SecondAsHalls.Layout = ECataclysmFloorLayout::Halls;
	TestEqual(TEXT("with its own edge and nothing of the first"), Pieces->Edge->GetInstanceCount(),
			  ACataclysmDungeonFloor::WallPiecesFor(SecondAsHalls));

	FCataclysmFloorRequest Request;
	Request.DungeonSeed = 3;
	Request.FloorNumber = 1;
	Request.Layout = ECataclysmFloorLayout::Halls;
	Floor->Build(FCataclysmFloorGenerator::Generate(Request));
	TestNull(TEXT("**Halls have no town**"), Floor->OpenGround());
	TestEqual(TEXT("and none is left in the world"), TownActors(), 0);
	TestTrue(TEXT("their ground is drawn"), Floor->Ground->IsVisible());
	TestTrue(TEXT("and their walls stand"), Floor->WallBlockCount() > 0);
	TestNull(TEXT("and the world has no floor with a depth"), ACataclysmDungeonFloor::FindWithAnOpenEdge(World));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmVoidTownPickersTest,
	"Cataclysm.VoidTown.WhoeverARuleBringsInIsNotPutIntoAGroup",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The three places the modifiers take a cell from for a creature that comes in later, on three first floors and a last one: none of them names a cell something stands in, and
 * each still finds one, the wave round a flower from every walked cell.
 */
bool FCataclysmVoidTownPickersTest::RunTest(const FString&)
{
	using namespace CataclysmVoidTownTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	ACataclysmDungeonFloor* const Floor = World->SpawnActor<ACataclysmDungeonFloor>(FVector::ZeroVector, FRotator::ZeroRotator);
	if (!TestNotNull(TEXT("a floor"), Floor))
	{
		return false;
	}
	int32 Barred = 0, EdgeBarred = 0, InAGroup[3] = {0, 0, 0}, None[3] = {0, 0, 0};
	for (int32 Seed = 1; Seed <= 4; ++Seed)
	{
		if (!TestTrue(TEXT("a town is built"), Floor->Build(Seed < 4 ? Town(Seed) : Town(Seed, 10, true))))
		{
			return false;
		}
		const FCataclysmFloorPlan& Plan = Floor->GetPlan();
		const auto Count = [&Plan, &InAGroup, &None](int32 Which, const TArray<FIntPoint>& Cells)
		{
			None[Which] += Cells.IsEmpty() ? 1 : 0;
			for (const FIntPoint& Cell : Cells)
			{
				InAGroup[Which] += Plan.BarredCells.Contains(Cell) ? 1 : 0;
			}
		};
		Barred += Plan.BarredCells.Num();
		for (const FIntPoint& Cell : Plan.BarredCells)
		{
			EdgeBarred += !Plan.IsFloor(Cell + FIntPoint(1, 0)) || !Plan.IsFloor(Cell + FIntPoint(-1, 0)) || !Plan.IsFloor(Cell + FIntPoint(0, 1)) || !Plan.IsFloor(Cell + FIntPoint(0, -1)) ? 1 : 0;
		}
		Count(0, ACataclysmDungeonGameMode::ConvergenceArrivalCells(Plan, Plan.Entrance, Plan.Cells.Num()));
		for (int32 Index = 0; Index < Plan.Cells.Num(); ++Index)
		{
			const FIntPoint From = Plan.CellAt(Index);
			if (!Plan.IsFloor(From))
			{
				continue;
			}
			Count(2, ACataclysmDungeonGameMode::NecroticBloomWaveCells(*Floor, Floor->WorldOfCell(From)));
			if (Index % 7 == 0)
			{
				const FIntPoint Farthest = ACataclysmDungeonGameMode::FarthestWalkableCellFrom(Plan, From);
				Count(1, Farthest == From ? TArray<FIntPoint>() : TArray<FIntPoint>{Farthest});
			}
		}
	}
	TestTrue(TEXT("CONTROL: things stand on these floors, some of them at an edge"), Barred > 100 && EdgeBarred > 0);
	const TCHAR* const Names[] = {TEXT("a horde at the edge"), TEXT("a hunter at the far end"), TEXT("a wave round a flower")};
	for (int32 Which = 0; Which < 3; ++Which)
	{
		TestEqual(FString::Printf(TEXT("**%s: cells something stands in**"), Names[Which]), InAGroup[Which], 0);
		TestEqual(FString::Printf(TEXT("%s: times no cell was found"), Names[Which]), None[Which], 0);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmVoidTownLowThingsTest,
	"Cataclysm.VoidTown.WhoWalksAgainstASackIsStoppedAndNotLifted",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Somebody walks against things lower than the 45 cm a body steps up, from wherever two metres before one are free: he is stopped by it and his feet stay on the ground.
 * CONTROL: he did walk, and he reached it.
 */
bool FCataclysmVoidTownLowThingsTest::RunTest(const FString&)
{
	using namespace CataclysmVoidTownTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	// THE ENGINE LETS NOBODY FALL IN A WORLD'S FIRST SECOND IN THE EDITOR.
	CataclysmTestWorld::RunClock(World, 1.1f);
	ACataclysmDungeonFloor* const Floor = World->SpawnActor<ACataclysmDungeonFloor>(FVector::ZeroVector, FRotator::ZeroRotator);
	if (!TestTrue(TEXT("a town is built"), Floor && Floor->Build(Town(1)) && Floor->OpenGround()))
	{
		return false;
	}
	const ACataclysmTownGround* const Ground = Cast<ACataclysmTownGround>(Floor->OpenGround());
	FActorSpawnParameters How;
	How.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	ACataclysmEnemyCharacter* const Body = World->SpawnActor<ACataclysmEnemyCharacter>(ACataclysmEnemyCharacter::StaticClass(), Floor->EntranceWorld() + FVector(0.0, 0.0, 300.0), FRotator::ZeroRotator, How);
	if (!TestTrue(TEXT("set-up: a town's ground and somebody to walk on it"), Ground && Body && Body->GetCharacterMovement()))
	{
		return false;
	}
	UCharacterMovementComponent* const Movement = Body->GetCharacterMovement();
	Movement->bRunPhysicsWithNoController = true;
	const double Half = Body->GetCapsuleComponent()->GetScaledCapsuleHalfHeight(), Radius = Body->GetCapsuleComponent()->GetScaledCapsuleRadius();
	const auto Frames = [Movement](int32 Count, const FVector& Toward)
	{
		for (int32 Frame = 0; Frame < Count; ++Frame)
		{
			++GFrameCounter;
			Movement->AddInputVector(Toward, /*bForce=*/true);
			Movement->TickComponent(1.0f / 60.0f, LEVELTICK_All, nullptr);
		}
	};
	const TArray<FCataclysmTownSolid>& Blocked = Ground->GetStanding().Blocked;
	// How far a place is from what a solid stops, along the ground.
	const auto FarFrom = [](const FCataclysmTownSolid& Solid, const FVector& Place)
	{
		const FVector Turned = FRotator(0.0, -Solid.YawDegrees, 0.0).RotateVector(Place - Solid.Foot);
		return FVector2D(FMath::Max(0.0, FMath::Abs(Turned.X) - Solid.Size.X * 0.5), FMath::Max(0.0, FMath::Abs(Turned.Y) - Solid.Size.Y * 0.5)).Size();
	};
	int32 Tried = 0, Reached = 0, Inside = 0, Covered = 0, Pointed = 0;
	double Highest = 0.0;
	for (int32 Index = 0; Index < Blocked.Num() && Tried < 12; ++Index)
	{
		const FCataclysmTownSolid& Low = Blocked[Index];
		if (Low.Size.Z >= 45.0 || !Low.bOnWalkedGround)
		{
			continue;
		}
		for (const FVector& Side : {FVector(-1.0, 0.0, 0.0), FVector(0.0, 1.0, 0.0), FVector(0.0, -1.0, 0.0), FVector(1.0, 0.0, 0.0)})
		{
			const double Start = FMath::Max(Low.Size.X, Low.Size.Y) * 0.5 + Radius + 110.0;
			bool bFree = true;
			for (double Far = Start; Far > 40.0 && bFree; Far -= 20.0)
			{
				const FVector Here = FVector(Low.Foot.X, Low.Foot.Y, 0.0) + Side * Far;
				bFree = Floor->GetPlan().IsFloor(Floor->CellOfWorld(Ground->GetActorTransform().TransformPosition(Here)));
				for (int32 Other = 0; Other < Blocked.Num() && bFree; ++Other)
				{
					bFree = Other == Index || FarFrom(Blocked[Other], FVector(Here.X, Here.Y, Blocked[Other].Foot.Z)) > Radius + 12.0;
				}
			}
			if (!bFree)
			{
				continue;
			}
			++Tried;
			Movement->StopMovementImmediately();
			Body->SetActorLocation(Ground->GetActorTransform().TransformPosition(FVector(Low.Foot.X, Low.Foot.Y, 0.0) + Side * Start) + FVector(0.0, 0.0, Half + 2.0));
			Movement->SetMovementMode(MOVE_Walking);
			Frames(3, FVector::ZeroVector);
			const double Feet = Body->GetActorLocation().Z;
			// POINTED AT FROM THE OTHER SIDE OF THE THING, low through its block: he is found, and the old question, for whatever stops a body, finds the block.
			const FVector Chest = Body->GetActorLocation(), Beyond = FVector(Chest.X, Chest.Y, Feet - Half + 60.0) - Side * (2.0 * Start);
			const FVector Shins(Chest.X, Chest.Y, Beyond.Z);
			FHitResult Before;
			Covered += World->LineTraceSingleByChannel(Before, Beyond, Shins, ECC_Pawn) && Before.GetActor() != Body ? 1 : 0;
			Pointed += ACataclysmPlayerController::FirstBodyAlong(*World, Beyond, Shins) == Body ? 1 : 0;
			Frames(90, -Side);
			const FVector Ends = Ground->GetActorTransform().InverseTransformPosition(Body->GetActorLocation());
			const double Away = FarFrom(Low, FVector(Ends.X, Ends.Y, Low.Foot.Z));
			Reached += Away < Radius + 12.0 ? 1 : 0;
			Inside += Away < Radius - 6.0 ? 1 : 0;
			Highest = FMath::Max(Highest, FMath::Abs(Body->GetActorLocation().Z - Feet));
			break;
		}
	}
	AddInfo(FString::Printf(TEXT("TOWN LOW THINGS: walked against %d, reached %d, feet moved %.1f cm up or down at most"), Tried, Reached, Highest));
	TestTrue(TEXT("CONTROL: there are low things with free ground before them, and most were reached"), Tried >= 4 && Reached * 2 > Tried);
	TestEqual(TEXT("**times he came to stand on or in one**"), Inside, 0);
	TestEqual(TEXT("CONTROL: every one of them covers him from a trace for what stops a body"), Covered, Tried);
	TestEqual(TEXT("**and he is found behind each when he is pointed at**"), Pointed, Tried);
	TestTrue(FString::Printf(TEXT("**and his feet stay on the ground (%.1f cm)**"), Highest), Highest < 5.0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmVoidTownLightTest,
	"Cataclysm.VoidTown.ItsLightAndItsGroundGoWithIt",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** The level's sun and sky are the town's while it stands, over two towns, and the level's own again after it; each floor has one ground and one depth. */
bool FCataclysmVoidTownLightTest::RunTest(const FString&)
{
	using namespace CataclysmVoidTownTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	ADirectionalLight* const Sun = World->SpawnActor<ADirectionalLight>(FVector::ZeroVector, FRotator(-40.0, 15.0, 0.0));
	ASkyLight* const Sky = World->SpawnActor<ASkyLight>();
	ACataclysmDungeonFloor* const Floor = World->SpawnActor<ACataclysmDungeonFloor>(FVector::ZeroVector, FRotator::ZeroRotator);
	if (!TestNotNull(TEXT("a sun"), Sun) || !TestNotNull(TEXT("a sky"), Sky) || !TestNotNull(TEXT("a floor"), Floor))
	{
		return false;
	}
	Sun->GetLightComponent()->SetMobility(EComponentMobility::Movable);
	Sun->GetLightComponent()->SetIntensity(3.5f);
	Sky->GetLightComponent()->SetMobility(EComponentMobility::Movable);
	Sky->GetLightComponent()->SetIntensity(1.25f);
	AExponentialHeightFog* const Fog = World->SpawnActor<AExponentialHeightFog>();
	if (!TestNotNull(TEXT("a fog"), Fog))
	{
		return false;
	}
	Sun->GetLightComponent()->SetLightColor(FLinearColor(1.0f, 0.5f, 0.25f));
	Sky->GetLightComponent()->SetLightColor(FLinearColor(0.25f, 1.0f, 0.5f));
	const FLinearColor SunColour = Sun->GetLightComponent()->GetLightColor(), SkyColour = Sky->GetLightComponent()->GetLightColor();
	const FRotator Turn = Sun->GetActorRotation();
	for (const int32 Seed : {1, 2})
	{
		Floor->Build(Town(Seed));
		const ACataclysmTownGround* const Stands = Cast<ACataclysmTownGround>(Floor->OpenGround());
		if (!TestNotNull(TEXT("a town"), Stands))
		{
			return false;
		}
		const FCataclysmTownLight Light;
		TestEqual(TEXT("**its sun**"), Sun->GetLightComponent()->Intensity, Light.Sun);
		TestEqual(TEXT("**its sky**"), Sky->GetLightComponent()->Intensity, Light.Sky);
		TestEqual(TEXT("one bottom of the depth"), Stands->DepthParts().Num(), 1);
		TInlineComponentArray<UStaticMeshComponent*> Parts(Stands);
		int32 Made = 0;
		for (const UStaticMeshComponent* const Part : Parts)
		{
			Made += !Part->IsA<UInstancedStaticMeshComponent>() && Part->GetStaticMesh() && Part->GetStaticMesh()->GetOuter() == Stands ? 1 : 0;
		}
		TestEqual(TEXT("**and no ground but this floor's**"), Made, Stands->GroundParts().Num() + Stands->SideParts().Num());
		TestTrue(TEXT("there is ground"), Stands->GroundParts().Num() > 0 && Stands->SideParts().Num() > 0);
		TInlineComponentArray<UInstancedStaticMeshComponent*> Groups(Stands);
		int32 Sown = 0, Stops = 0;
		for (const UInstancedStaticMeshComponent* const Group : Groups)
		{
			if (Stands->IsSown(*Group))
			{
				++Sown;
				Stops += Group->GetCollisionEnabled() != ECollisionEnabled::NoCollision || Group->CanEverAffectNavigation() ? 1 : 0;
			}
		}
		// 33 shapes in seven kinds; where a material is missing its kind is not put up.
		TestTrue(TEXT("things are sown on it, and none of an earlier floor is left"), Sown > 0 && Sown <= 33);
		TestEqual(TEXT("**and none of them stops anybody**"), Stops, 0);
		AddInfo(FString::Printf(TEXT("TOWN GROUND: seed %d raised in %.0f ms"), Seed, Stands->RaisedInMs()));
	}
	TestFalse(TEXT("the level's fog stands back"), Fog->GetComponent()->IsVisible());
	const AActor* const Ground = Floor->OpenGround();
	TestNotNull(TEXT("the town gives a share of the sky back beside its walls"), Ground ? Ground->FindComponentByClass<UPostProcessComponent>() : nullptr);
	// A SECOND TOWN IN THE SAME LEVEL remembers the level's light and not the first town's, and keeps the town's until it goes too.
	ACataclysmDungeonFloor* const Second = World->SpawnActor<ACataclysmDungeonFloor>(FVector(90000.0, 0.0, 0.0), FRotator::ZeroRotator);
	if (!TestNotNull(TEXT("a second floor"), Second))
	{
		return false;
	}
	Second->Build(Town(4));
	FCataclysmFloorRequest Request;
	Request.DungeonSeed = 3;
	Request.Layout = ECataclysmFloorLayout::Halls;
	Floor->Build(FCataclysmFloorGenerator::Generate(Request));
	TestEqual(TEXT("**the second town still has its sun**"), Sun->GetLightComponent()->Intensity, FCataclysmTownLight().Sun);
	Second->Build(FCataclysmFloorGenerator::Generate(Request));
	TestEqual(TEXT("**the level's own sun is back**"), Sun->GetLightComponent()->Intensity, 3.5f);
	TestEqual(TEXT("**and its sky**"), Sky->GetLightComponent()->Intensity, 1.25f);
	TestTrue(TEXT("**and it shines the way it did**"), Sun->GetActorRotation().Equals(Turn, 0.01));
	TestTrue(TEXT("**in its own colour**"), Sun->GetLightComponent()->GetLightColor().Equals(SunColour, 0.01f));
	TestTrue(TEXT("**the sky too**"), Sky->GetLightComponent()->GetLightColor().Equals(SkyColour, 0.01f));
	TestTrue(TEXT("**and its fog is seen again**"), Fog->GetComponent()->IsVisible());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmVoidTownEdgeTest,
	"Cataclysm.VoidTown.TheEdgeStopsAWalkAndAPushAndLetsAShotAndALeapOver",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** Across a break two cells wide: everything `CataclysmOpenGroundFixture::TheEdgeHolds` asks. */
bool FCataclysmVoidTownEdgeTest::RunTest(const FString&)
{
	using namespace CataclysmVoidTownTest;

	const FBrokenGround Break(ECataclysmFloorLayout::VoidTown);
	if (!TestTrue(TEXT("set-up: a town with ground on both sides of two cells of depth"), Break.bFound))
	{
		return false;
	}
	TheEdgeHolds(*this, Break);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmVoidTownHouseTest,
	"Cataclysm.VoidTown.AHouseStopsALeapAsAWallDoesAndNoLeapEndsBehindOne",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * A LEAP AIMED AT A HOUSE FROM BESIDE IT IS PAID FOR AND ENDS AT ITS WALL, through a real press. ONE AIMED AT A HOUSE ACROSS
 * THE DEPTH ends on ground with nothing solid between. And over the towns of ten seeds, for every ground cell with one to four
 * cells of depth and then a solid one straight ahead, the ground a body stopped there is put on has nothing solid before it.
 * The nearest ground, which it was put on before 2026-12-23, is behind something solid for some of them, or this would prove
 * nothing.
 */
bool FCataclysmVoidTownHouseTest::RunTest(const FString&)
{
	using namespace CataclysmVoidTownTest;

	const FIntPoint Steps[4] = {FIntPoint(1, 0), FIntPoint(-1, 0), FIntPoint(0, 1), FIntPoint(0, -1)};
	FBrokenGround Break(ECataclysmFloorLayout::VoidTown);
	if (!TestTrue(TEXT("set-up: a town"), Break.bFound))
	{
		return false;
	}
	const FLeapingPlayer Player(Break.World, Break.At(Break.Near, 100.0f));
	if (!TestTrue(TEXT("set-up: a player with a leap"), Player.IsUsable()))
	{
		return false;
	}
	ACataclysmDungeonFloor* Floor = Break.Floor;
	const auto IsHouse = [](const FCataclysmFloorPlan& Plan, FIntPoint Cell)
	{
		const int32 Index = Plan.IndexOf(Cell);
		return Index != INDEX_NONE && Plan.Town.Cells[Index] == ECataclysmTownCell::House;
	};

	bool bBesideTried = false;
	bool bAcrossTried = false;
	int32 Tried = 0;
	int32 BehindBefore = 0;
	int32 BehindNow = 0;
	int32 OffTheGround = 0;
	double LongestMicroseconds = 0.0;
	double AllMicroseconds = 0.0;
	for (int32 Seed = 1; Seed <= 10; ++Seed)
	{
		const FCataclysmFloorPlan Plan = Town(Seed);
		if (!TestTrue(TEXT("set-up: the town is built"), Floor->Build(Plan)))
		{
			return false;
		}
		for (int32 Index = 0; Index < Plan.Cells.Num(); ++Index)
		{
			const FIntPoint Cell = Plan.CellAt(Index);
			for (const FIntPoint& Step : Steps)
			{
				const FIntPoint Across(Step.Y, Step.X);
				const FVector Way(Step.X, Step.Y, 0.0);
				if (!Plan.IsFloor(Cell))
				{
					continue;
				}
				// HOW FAR AHEAD THE FIRST CELL IS THAT IS NOT DEPTH, and whether something solid stands on it.
				int32 Ahead = 1;
				while (Ahead <= 4 && Deep(Plan, Cell + Step * Ahead))
				{
					++Ahead;
				}
				const bool bSolidOverTheDepth = Ahead > 1 && Plan.HasASolidOn(Cell + Step * Ahead);
				if (bSolidOverTheDepth)
				{
					// JUST BEFORE THE SOLID CELL, and a little inside it, where a house that stands inside its cells stops a body.
					for (const float Past : {-40.0f, 30.0f})
					{
						const FVector Last = Break.At(Cell + Step * (Ahead - 1), 100.0f);
						const FVector Stopped = Last + Way * (200.0f + Past);
						const FVector Outside = Last + Way * FMath::Min(200.0f + Past, 199.0f);
						const FVector CameFrom = Break.At(Cell, 100.0f);
						const double Began = FPlatformTime::Seconds();
						const FVector Now = Floor->NearestGroundInTheOpen(Stopped, 36.0f, CameFrom);
						const double Took = (FPlatformTime::Seconds() - Began) * 1000000.0;
						LongestMicroseconds = FMath::Max(LongestMicroseconds, Took);
						AllMicroseconds += Took;
						++Tried;
						// 10 CM OF SLACK: the line is looked at every 10 cm, so a corner narrower than that may be cut.
						BehindNow += SolidCmBetween(*Floor, Outside, Now) > 10 ? 1 : 0;
						BehindBefore += SolidCmBetween(*Floor, Outside, Floor->NearestGroundTo(Stopped, 36.0f)) > 10 ? 1 : 0;
						OffTheGround += Floor->HasGroundUnder(Now, 35.0f) ? 0 : 1;
					}
				}
				if (!FBrokenGround::Wide(Plan, Cell, Across))
				{
					continue;
				}
				if (!bBesideTried && IsHouse(Plan, Cell + Step) && IsHouse(Plan, Cell + Step + Across)
					&& IsHouse(Plan, Cell + Step - Across))
				{
					bBesideTried = true;
					Break.Stand(Player.Body, Cell);
					UCataclysmMovement::MoveWithoutSticking(Player.Body, Way * 400.0f);
					const FVector AtTheHouse = Player.Body->GetActorLocation();
					const float ManaWas = Player.Mana();
					Player.PressAt(Break.At(Cell + Step, 0.0f));
					const FVector Ended = Player.Body->GetActorLocation();
					AddInfo(FString::Printf(TEXT("TOWN HOUSE: seed %d, from %s toward %s: ended %.1f cm away; mana %.1f, then %.1f"),
											Seed, *Cell.ToString(), *(Cell + Step).ToString(),
											FVector::Dist2D(AtTheHouse, Ended), ManaWas, Player.Mana()));
					TestTrue(TEXT("**a leap aimed at a house from beside it is not refused: its mana is paid**"),
							 Player.Mana() < ManaWas);
					TestTrue(TEXT("and its cooldown runs"), Player.IsOnCooldown());
					TestTrue(TEXT("**and it ends at the house's wall**"), FVector::Dist2D(AtTheHouse, Ended) < 80.0);
					TestTrue(TEXT("on ground"), Floor->HasGroundUnder(Ended, 30.0f));
					FVector Lands = Break.At(Cell + Step, AtTheHouse.Z);
					const FVector Asked = Lands;
					TestTrue(TEXT("and where it is aimed is left alone"),
							 UCataclysmMovement::LandingInReach(Player.Body, AtTheHouse, 1000.0f, Lands)
								 && Lands.Equals(Asked, 0.1));
				}
				if (!bAcrossTried && bSolidOverTheDepth && IsHouse(Plan, Cell + Step * Ahead))
				{
					bAcrossTried = true;
					const FVector From = Break.Stand(Player.Body, Cell);
					const float ReachCm = Ahead * 400.0f;
					FVector Lands = From + Way * ReachCm;
					const FVector Asked = Lands;
					TestTrue(TEXT("a leap aimed at a house across the depth is not turned"),
							 UCataclysmMovement::LandingInReach(Player.Body, From, ReachCm, Lands)
								 && Lands.Equals(Asked, 0.1));
					TestTrue(TEXT("**the house stops it**"),
							 UCataclysmMovement::LeapWithoutSticking(Player.Body, Lands - From));
					const FVector Ended = Player.Body->GetActorLocation();
					AddInfo(FString::Printf(TEXT("TOWN HOUSE: seed %d, from %s over the depth toward %s: ended on %s"), Seed,
											*Cell.ToString(), *(Cell + Step * Ahead).ToString(),
											*Floor->CellOfWorld(Ended).ToString()));
					TestTrue(TEXT("**and it ends on ground**"), Floor->HasGroundUnder(Ended, 30.0f));
					TestTrue(TEXT("**with nothing solid between the house's wall and there**"),
							 SolidCmBetween(*Floor, Break.At(Cell + Step * (Ahead - 1), 100.0f) + Way * 199.0f, Ended)
								 <= 10);
				}
			}
		}
	}
	TestTrue(TEXT("set-up: a house beside ground was found"), bBesideTried);
	TestTrue(TEXT("set-up: a house across the depth was found"), bAcrossTried);
	AddInfo(FString::Printf(TEXT("TOWN HOUSE: %d places before a solid thing over the depth; the nearest ground is behind it for "
								 "%d, the ground a stopped body is put on for %d; the longest question took %.1f microseconds, the "
								 "average %.1f"),
							Tried, BehindBefore, BehindNow, LongestMicroseconds, AllMicroseconds / FMath::Max(1, Tried)));
	TestTrue(TEXT("set-up: for some places the nearest ground is behind a solid thing"), BehindBefore > 0);
	TestEqual(TEXT("**a stopped body is never put behind one**"), BehindNow, 0);
	TestEqual(TEXT("and always on ground"), OffTheGround, 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmVoidTownRefusedLeapTest,
	"Cataclysm.VoidTown.ALeapWithNoGroundInReachCostsNothingAndAShortClickOverTheDepthWalksToGround",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** Everything `CataclysmOpenGroundFixture::ALeapWithNoGroundCostsNothing` asks, in a town. */
bool FCataclysmVoidTownRefusedLeapTest::RunTest(const FString&)
{
	using namespace CataclysmVoidTownTest;

	const FBrokenGround Break(ECataclysmFloorLayout::VoidTown);
	if (!TestTrue(TEXT("set-up: a town with ground on both sides of two cells of depth"), Break.bFound))
	{
		return false;
	}
	ALeapWithNoGroundCostsNothing(*this, Break);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmVoidTownThingsTest,
	"Cataclysm.VoidTown.WhatIsDroppedOrSummonedOverTheDepthLiesOnGround",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** Everything `CataclysmOpenGroundFixture::WhatIsDroppedLiesOnGround` asks, in a town. */
bool FCataclysmVoidTownThingsTest::RunTest(const FString&)
{
	using namespace CataclysmVoidTownTest;

	const FBrokenGround Break(ECataclysmFloorLayout::VoidTown);
	if (!TestTrue(TEXT("set-up: a town with ground on both sides of two cells of depth"), Break.bFound))
	{
		return false;
	}
	WhatIsDroppedLiesOnGround(*this, Break);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmVoidTownLineTest,
	"Cataclysm.VoidTown.TheConsoleLineWalksATownAndAnyOtherVoidDungeonIsWhatItsSeedSays",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * "2 77" begins a run that faces only the Void and walks a dungeon of it whose every floor is a town, with creatures on
 * the floor; the dungeon itself carries the mark, so a save does. "Cataclysm.OpenDungeon void 2 77" walks one that is
 * what its own seed says, a town or carved. A line that is not understood is answered with how this one is written. Prints "TOWN LINE".
 */
bool FCataclysmVoidTownLineTest::RunTest(const FString&)
{
	for (const bool bAsked : {true, false})
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!TestNotNull(TEXT("set-up: a world"), World))
		{
			return false;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(false); };
		UCataclysmGameInstance* Instance = NewObject<UCataclysmGameInstance>();
		World->SetGameInstance(Instance);
		ACataclysmDungeonGameMode* Mode = World->SpawnActor<ACataclysmDungeonGameMode>();
		if (!TestNotNull(TEXT("set-up: a dungeon game mode"), Mode))
		{
			return false;
		}
		if (bAsked)
		{
			const FString Why = FCataclysmOpenDungeon::OpenAPlace(World, ECataclysmDungeonPlace::VoidTown, {TEXT("nine")});
			TestTrue(FString::Printf(TEXT("a word it does not know is named, and how the line is written: %s"), *Why),
					 Why.Contains(TEXT("nine"))
						 && Why.Contains(FCataclysmOpenDungeon::PlaceUsageText(ECataclysmDungeonPlace::VoidTown)));
		}
		const FString Said = bAsked
			? FCataclysmOpenDungeon::OpenAPlace(World, ECataclysmDungeonPlace::VoidTown, {TEXT("2"), TEXT("77")})
			: FCataclysmOpenDungeon::Open(World, {TEXT("void"), TEXT("2"), TEXT("77")});
		const UCataclysmEmpireRun* Run = UCataclysmGameInstance::EmpireRunFor(World, /*bStartIfNone=*/false);
		const FCataclysmDungeon* Walked = Run ? Run->FindDungeon(Mode->EmpireDungeonId) : nullptr;
		if (!TestNotNull(TEXT("a dungeon is walked"), Walked))
		{
			return false;
		}
		TestTrue(TEXT("the Void sent it"), Walked->Cataclysm == ECataclysmType::Void);
		const bool bTown = bAsked || Walked->PlaceItIsMadeAs(Run->WalkSeedMask) == ECataclysmDungeonPlace::VoidTown;
		TestEqual(TEXT("**the dungeon is marked as a town when the line asked for one, and otherwise when its seed says so**"),
				  Walked->Place == ECataclysmDungeonPlace::VoidTown, bTown);
		int32 Towns = 0;
		for (int32 Floor = 1; Floor <= Walked->Floors; ++Floor)
		{
			Towns += FCataclysmDungeonFloorRules::BriefFor(Mode->DungeonIdentity(), Floor).Layout
				== ECataclysmFloorLayout::VoidTown ? 1 : 0;
		}
		TestEqual(TEXT("**every floor of it is a town, or none is**"), Towns, bTown ? Walked->Floors : 0);
		const ACataclysmDungeonFloor* Built = ACataclysmDungeonFloor::FindWithAnOpenEdge(World);
		TestEqual(TEXT("and so is the floor that was built"), Built != nullptr, bTown);
		int32 Creatures = 0;
		int32 OffTheGround = 0;
		for (TActorIterator<ACataclysmEnemyCharacter> It(World); It; ++It)
		{
			++Creatures;
			OffTheGround += Built && !Built->HasGroundUnder(It->GetActorLocation()) ? 1 : 0;
		}
		AddInfo(FString::Printf(TEXT("TOWN LINE: %s | %d creatures"), *Said, Creatures));
		TestTrue(TEXT("with creatures on it"), Creatures > 0);
		TestEqual(TEXT("**none of them over the depth**"), OffTheGround, 0);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmVoidTownSavedTest,
	"Cataclysm.VoidTown.ASavedTownIsLoadedAsATownAndAnOlderFileHasNone",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The place is on the dungeon and in the run's file, so a walk saved in a town or on War's field is loaded in one; with the
 * dungeon's seed the same floor is made, which `Cataclysm.Dungeon.TheSameSeedGivesTheSameFloor` asks of every layout. A file from before
 * 2026-12-23 has no such line: it loads, and its dungeon is no town. No save version was raised.
 */
bool FCataclysmVoidTownSavedTest::RunTest(const FString&)
{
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
	const auto PlaceIn = [this](const FString& File, const TCHAR* What) -> TOptional<ECataclysmDungeonPlace>
	{
		ECataclysmSaveLoadResult Result = ECataclysmSaveLoadResult::NotValidJson;
		FString Message;
		const UCataclysmRunSave* Read = Cast<UCataclysmRunSave>(FCataclysmSaveStorage::FromJson(
			File, UCataclysmRunSave::StaticClass(), GetTransientPackage(), Result, Message));
		if (!TestTrue(FString::Printf(TEXT("%s loads with its dungeon: %s"), What, *Message),
					  Read != nullptr && Read->Dungeons.Num() > 0))
		{
			return {};
		}
		return Read->Dungeons[0].Place;
	};
	const auto With = [&Text, &Line](const TCHAR* Place)
	{
		return Text.Replace(*Line, *FString::Printf(TEXT(",\n\t\t\t\"Place\": \"%s\""), Place));
	};
	// EACH CONTROLLED BY ANOTHER ANSWER when nothing was read, so a file that did not load passes none.
	TestTrue(TEXT("**a town is loaded as one**"),
			 PlaceIn(With(TEXT("VoidTown")), TEXT("a run with a town")).Get(ECataclysmDungeonPlace::Carved)
				 == ECataclysmDungeonPlace::VoidTown);
	TestTrue(TEXT("**and a battlefield as one**"),
			 PlaceIn(With(TEXT("WarField")), TEXT("a run with a battlefield")).Get(ECataclysmDungeonPlace::Carved)
				 == ECataclysmDungeonPlace::WarField);
	TestTrue(TEXT("**and islands as islands**"),
			 PlaceIn(With(TEXT("LavaIslands")), TEXT("a run with lava islands")).Get(ECataclysmDungeonPlace::Carved)
				 == ECataclysmDungeonPlace::LavaIslands);
	TestTrue(TEXT("**a file without the line has neither**"),
			 PlaceIn(Text.Replace(*Line, TEXT("")), TEXT("an older run")).Get(ECataclysmDungeonPlace::VoidTown)
				 == ECataclysmDungeonPlace::Carved);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmVoidTownWhichTest,
	"Cataclysm.VoidTown.TwoInThreeOfTheVoidsOrdinaryDungeonsAreTheTownAndAFloorComesBackTheSame",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Of 3,000 ordinary dungeons of the Void about two in three are the town; a Hollow and any other Quest dungeon, a Horde, a fallen city, the
 * Cataclysm's own dungeon and another Cataclysm's dungeons never are. A dungeon that stands in a run keeps the place it has. A FLOOR
 * COMES FROM THE DUNGEON'S SEED AND THE FLOOR'S NUMBER ALONE, so a run loaded again, whose dungeon keeps both, stands on the same floor:
 * the same cells, houses, start and stairs. Prints "TOWN OF".
 */
bool FCataclysmVoidTownWhichTest::RunTest(const FString&)
{
	using namespace CataclysmVoidTownTest;

	constexpr int32 Many = 3000;
	constexpr int32 Mask = 0x2A5F31C7;
	constexpr ECataclysmDungeonPlace AsATown = ECataclysmDungeonPlace::VoidTown;
	FCataclysmDungeon Dungeon;
	Dungeon.Cataclysm = ECataclysmType::Void;
	int32 AreTowns = 0;
	int32 Changed = 0;
	int32 Wrong = 0;
	for (int32 Id = 0; Id < Many; ++Id)
	{
		Dungeon.DungeonId = Id;
		Dungeon.Type = ECataclysmDungeonType::Basic;
		Dungeon.SubType = ECataclysmDungeonSubType::None;
		const ECataclysmDungeonPlace Place = Dungeon.PlaceItIsMadeAs(Mask);
		AreTowns += Place == AsATown ? 1 : 0;
		Wrong += Place != AsATown && Place != ECataclysmDungeonPlace::Carved ? 1 : 0;
		Changed += Dungeon.PlaceItIsMadeAs(Mask) != Place ? 1 : 0;
		Dungeon.SubType = ECataclysmDungeonSubType::Horde;
		Wrong += Dungeon.PlaceItIsMadeAs(Mask) == AsATown ? 1 : 0;
		Dungeon.SubType = ECataclysmDungeonSubType::Hollow;
		for (const ECataclysmDungeonType Type : {ECataclysmDungeonType::Quest, ECataclysmDungeonType::FallenCity, ECataclysmDungeonType::Cataclysm})
		{
			Dungeon.Type = Type;
			Wrong += Dungeon.PlaceItIsMadeAs(Mask) == AsATown ? 1 : 0;
		}
		Dungeon.Type = ECataclysmDungeonType::Basic;
		Dungeon.SubType = ECataclysmDungeonSubType::None;
		for (const ECataclysmType Sender : {ECataclysmType::None, ECataclysmType::Demonic, ECataclysmType::War, ECataclysmType::Death})
		{
			Dungeon.Cataclysm = Sender;
			Wrong += Dungeon.PlaceItIsMadeAs(Mask) == AsATown ? 1 : 0;
		}
		Dungeon.Cataclysm = ECataclysmType::Void;
	}
	AddInfo(FString::Printf(TEXT("TOWN OF %d ordinary dungeons of the Void: %d"), Many, AreTowns));
	TestTrue(TEXT("**about two in three are the town**"), FMath::Abs(AreTowns - Many * 2 / 3) < Many / 25);
	TestEqual(TEXT("the same when asked again"), Changed, 0);
	TestEqual(TEXT("**none of another kind or another Cataclysm, and no other place for the Void**"), Wrong, 0);

	// A FLOOR MADE AGAIN.
	int32 Another = 0;
	int32 SameAsTheNext = 0;
	for (int32 Seed = 1; Seed <= 12; ++Seed)
	{
		const bool bBoss = Seed % 3 == 0;
		const FCataclysmFloorPlan First = Town(Seed, 3, bBoss);
		const FCataclysmFloorPlan Next = Town(Seed, 4, bBoss);
		const FCataclysmFloorPlan Again = Town(Seed, 3, bBoss);
		bool bSame = First.Seed == Again.Seed && First.Cells == Again.Cells && First.Town.Cells == Again.Town.Cells && First.Entrance == Again.Entrance
			&& First.Exit == Again.Exit && First.BossSpot == Again.BossSpot && First.Town.Houses.Num() == Again.Town.Houses.Num();
		for (int32 House = 0; bSame && House < First.Town.Houses.Num(); ++House)
		{
			bSame = First.Town.Houses[House].MiddleCm == Again.Town.Houses[House].MiddleCm
				&& First.Town.Houses[House].TurnDegrees == Again.Town.Houses[House].TurnDegrees;
		}
		Another += bSame ? 0 : 1;
		SameAsTheNext += First.Cells == Next.Cells ? 1 : 0;
	}
	TestEqual(TEXT("**floors that came out otherwise when they were made again**"), Another, 0);
	TestEqual(TEXT("CONTROL: the next floor is another one"), SameAsTheNext, 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmVoidTownFloorsTest,
	"Cataclysm.VoidTown.SixtyFloorsHoldTheirCreaturesOnWalkedGroundAndReachTheirStairs",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Sixty floors as they are played, floors 1 to 10 of six dungeons, each tenth the last with its boss: every creature stands on ground that is walked to
 * from the start and none in a house, in a wall or over the depth; the stairs are reached; the boss stands on them in the chapel with a free place of 16 m.
 * A TOWN HOLDS WHAT A FLOOR OF HALLS DOES, WITHOUT A FACTOR: it has as many walked cells (968 on a floor of halls, the mean of 200 seeds), so what is
 * planned for it lies within a tenth of theirs. Prints "TOWN CREATURES".
 */
bool FCataclysmVoidTownFloorsTest::RunTest(const FString&)
{
	using namespace CataclysmVoidTownTest;

	constexpr int32 Dungeons = 6;
	constexpr int32 FloorsEach = 10;
	constexpr float CellsOfHalls = 968.0f;
	int32 Ground = 0;
	int32 Wanted = 0;
	int32 Placed = 0;
	int32 OffTheGround = 0;
	int32 NotReached = 0;
	int32 NoStairs = 0;
	int32 NoBoss = 0;
	float Worst = 1.0f;
	FString Emptiest;
	for (int32 Number = 0; Number < Dungeons * FloorsEach; ++Number)
	{
		const int32 Seed = 500 + Number / FloorsEach;
		FCataclysmFloorBrief Brief;
		Brief.Cataclysm = ECataclysmType::Void;
		Brief.FloorNumber = 1 + Number % FloorsEach;
		Brief.bBossAtTheExit = Brief.FloorNumber == FloorsEach;
		const FCataclysmFloorPlan Plan = Town(Seed, Brief.FloorNumber, Brief.bBossAtTheExit);
		const FString Which = FString::Printf(TEXT("dungeon %d floor %d"), Seed, Brief.FloorNumber);
		if (!TestTrue(Which + TEXT(" is made"), Plan.IsBuilt() && !Plan.Town.IsEmpty()))
		{
			continue;
		}
		const TArray<int32> Far = CataclysmFloorDistancesFrom(Plan, Plan.Entrance);
		NoStairs += Plan.IsFloor(Plan.Exit) && Far[Plan.IndexOf(Plan.Exit)] > 0 ? 0 : 1;
		const FCataclysmFloorPopulation People = FCataclysmFloorPopulator::Populate(Plan, 1.0f, Brief);
		int32 Bosses = 0;
		int32 Ordinary = 0;
		for (const FCataclysmEnemyPlacement& Enemy : People.Enemies)
		{
			const int32 At = Plan.IndexOf(Enemy.Cell);
			OffTheGround += Plan.IsFloor(Enemy.Cell) && !Plan.HasASolidOn(Enemy.Cell) ? 0 : 1;
			NotReached += At != INDEX_NONE && Far[At] >= 0 ? 0 : 1;
			Bosses += Enemy.bFloorBoss ? 1 : 0;
			Ordinary += Enemy.bFloorBoss ? 0 : 1;
			NoBoss += Enemy.bFloorBoss && Enemy.Cell != Plan.Exit ? 1 : 0;
		}
		if (Brief.bBossAtTheExit)
		{
			// FOUR CELLS EACH WAY WITH THE BOSS IN THEM, all of it ground.
			bool bPlace = false;
			for (int32 Corner = 0; Corner < 16 && !bPlace; ++Corner)
			{
				const FIntPoint From = Plan.BossSpot - FIntPoint(Corner % 4, Corner / 4);
				bPlace = true;
				for (int32 Cell = 0; Cell < 16; ++Cell)
				{
					const FIntPoint At = From + FIntPoint(Cell % 4, Cell / 4);
					bPlace &= Plan.IsFloor(At) && Plan.IsInBossRoom(At);
				}
			}
			NoBoss += bPlace && Bosses == 1 ? 0 : 1;
		}
		Ground += Plan.FloorCount();
		Wanted += People.Wanted;
		Placed += Ordinary;
		const float Share = static_cast<float>(Ordinary) / FMath::Max(1, People.Wanted);
		if (Share < Worst)
		{
			Worst = Share;
			Emptiest = Which;
		}
	}
	constexpr int32 Floors = Dungeons * FloorsEach;
	const float Mean = static_cast<float>(Placed) / FMath::Max(1, Wanted);
	const float Planned = static_cast<float>(Wanted) / Floors;
	const float OfHalls = CellsOfHalls * FCataclysmFloorPopulator::EnemiesPerWalkableCell;
	AddInfo(FString::Printf(TEXT("TOWN CREATURES: %d floors, %.1f cells of ground a floor; planned %.1f a floor (halls %.1f), placed %.1f, %.3f of the "
								 "planned; the emptiest %.3f (%s)"),
							Floors, static_cast<float>(Ground) / Floors, Planned, OfHalls, static_cast<float>(Placed) / Floors, Mean, Worst, *Emptiest));
	TestTrue(TEXT("CONTROL: creatures were planned and placed"), Wanted > 0 && Placed > 0);
	TestEqual(TEXT("**creatures in a house, in a wall or over the depth**"), OffTheGround, 0);
	TestEqual(TEXT("**creatures that cannot be walked to**"), NotReached, 0);
	TestEqual(TEXT("**floors whose stairs are not reached**"), NoStairs, 0);
	TestEqual(TEXT("**last floors without one boss at the stairs with 16 m of room**"), NoBoss, 0);
	TestTrue(FString::Printf(TEXT("**as many are planned as for halls (%.1f and %.1f)**"), Planned, OfHalls), FMath::Abs(Planned - OfHalls) <= OfHalls * 0.1f);
	TestTrue(FString::Printf(TEXT("**the floors hold 0.85 of the planned on average (%.3f)**"), Mean), Mean >= 0.85f);
	TestTrue(FString::Printf(TEXT("**and none under 0.70 (%.3f, %s)**"), Worst, *Emptiest), Worst >= 0.70f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmVoidTownStairsTest,
	"Cataclysm.VoidTown.AFloorIsLeftByItsStairsAndTheLastOneHasItsBossInTheChapel",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * A dungeon of three floors whose floors are towns, with nothing of the empire in it: the stairs stand on the ground where the plan has them, taking them
 * leads to floor 2, which is another town, and one town stands, not two. The last floor has one creature in its chapel, the boss. HALLS AFTER IT have no town.
 * Prints "TOWN STAIRS".
 */
bool FCataclysmVoidTownStairsTest::RunTest(const FString&)
{
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("set-up: a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const auto TownsStanding = [World]()
	{
		int32 Standing = 0;
		for (TActorIterator<ACataclysmTownGround> It(World); It; ++It)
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
	Mode->Layout = ECataclysmFloorLayout::VoidTown;
	Mode->DungeonSeed = 77;
	Mode->TotalFloors = 3;
	Mode->GoToFloor(1);
	const ACataclysmDungeonFloor* First = Mode->CurrentFloor;
	if (!TestTrue(TEXT("**the first floor is a town**"), First && First->GetPlan().Layout == ECataclysmFloorLayout::VoidTown && First->IsBuilt()))
	{
		return false;
	}
	const int32 FirstSeed = First->GetPlan().Seed;
	const TArray<ECataclysmFloorCell> FirstCells = First->GetPlan().Cells;
	TestEqual(TEXT("one town stands"), TownsStanding(), 1);
	TestTrue(TEXT("**the stairs stand where the plan has them, on ground**"),
			 Mode->Stairs && First->GetPlan().IsFloor(First->GetPlan().Exit) && FVector::Dist2D(Mode->Stairs->GetActorLocation(), First->ExitWorld()) < 1.0);

	// NO CHASM, PILLAR OR PIT COMES UP IN A GROUP: whoever puts one asks this list.
	const TSet<FIntPoint> Holds = Mode->CellsTheFloorHolds();
	int32 NotHeld = 0;
	for (const FIntPoint& Barred : First->GetPlan().BarredCells)
	{
		NotHeld += Holds.Contains(Barred) ? 0 : 1;
	}
	TestTrue(TEXT("CONTROL: groups stand on this floor"), First->GetPlan().TakenCells.Num() > 0 && First->GetPlan().BarredCells.Num() > First->GetPlan().TakenCells.Num());
	TestEqual(TEXT("**cells something stands in that the floor does not hold**"), NotHeld, 0);

	// DOWN THE STAIRS.
	const TArray<FName> Sealed = Mode->StairsSealedBy();
	TestTrue(FString::Printf(TEXT("nothing seals the stairs (%s)"), Sealed.IsEmpty() ? TEXT("nothing") : *Sealed[0].ToString()), Sealed.IsEmpty());
	Mode->HandleStairsTaken();
	TestEqual(TEXT("**taking the stairs leads to floor 2**"), Mode->FloorNumber, 2);
	TestEqual(TEXT("**as one floor descended**"), Mode->FloorsDescended, 1);
	const ACataclysmDungeonFloor* Second = Mode->CurrentFloor;
	TestTrue(TEXT("**which is another town**"),
			 Second && Second->GetPlan().Layout == ECataclysmFloorLayout::VoidTown && Second->GetPlan().Cells != FirstCells);
	TestEqual(TEXT("**and one town stands, not two**"), TownsStanding(), 1);

	// THE LAST FLOOR.
	Mode->GoToFloor(3);
	const ACataclysmDungeonFloor* Last = Mode->CurrentFloor;
	if (TestTrue(TEXT("**the last floor is a town with a place for its boss**"),
				 Last && Last->GetPlan().Layout == ECataclysmFloorLayout::VoidTown && Last->GetPlan().HasBossRoom()))
	{
		int32 InTheChapel = 0;
		for (TActorIterator<ACataclysmEnemyCharacter> It(World); It; ++It)
		{
			InTheChapel += IsValid(*It) && Last->GetPlan().IsInBossRoom(Last->CellOfWorld(It->GetActorLocation())) ? 1 : 0;
		}
		TestEqual(TEXT("**one creature waits in the chapel: the boss**"), InTheChapel, 1);
	}

	// HALLS AFTER IT.
	Mode->Layout = ECataclysmFloorLayout::Halls;
	Mode->GoToFloor(2);
	const ACataclysmDungeonFloor* Halls = Mode->CurrentFloor;
	TestTrue(TEXT("set-up: the next floor is halls"), Halls && Halls->GetPlan().Layout == ECataclysmFloorLayout::Halls);
	TestEqual(TEXT("**no town stands over halls**"), TownsStanding(), 0);
	AddInfo(FString::Printf(TEXT("TOWN STAIRS: floor 1 of seed %d, down its stairs to another town, the last with its boss, then halls"), FirstSeed));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmVoidTownReadyTest,
	"Cataclysm.VoidTown.ItsFilesAreAskedForEarlyAndItsMapDrawsHousesDarkAndNoDepth",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * What a town's first floor reads from the disk is named for its place, each file is there, and a carved dungeon names nothing. THE FLOOR'S MAP: on a town seen whole
 * every walked cell is in the pale runs, every house, wall and fountain in the dark ones, and the depth in neither. Halls have no dark runs.
 */
bool FCataclysmVoidTownReadyTest::RunTest(const FString&)
{
	using namespace CataclysmVoidTownTest;

	TArray<FString> Files = ACataclysmOpenGround::FilesOf(ECataclysmDungeonPlace::VoidTown);
	// THE PIECES ARE MOST OF WHAT A FIRST FLOOR WAITS FOR; their pictures come with the materials they wear.
	int32 Unnamed = 0;
	for (const FCataclysmTownPieceRow& Row : CataclysmTownPieces::All())
	{
		Unnamed += Row.Kind == ECataclysmTownPieceKind::Plate || Files.ContainsByPredicate([&Row](const FString& File) { return File.EndsWith(FString::Printf(TEXT(".SM_Void_%s"), Row.Name)); }) ? 0 : 1;
	}
	const TArray<FString> OfTheField = ACataclysmOpenGround::FilesOf(ECataclysmDungeonPlace::WarField);
	for (const FCataclysmFieldPieceRow& Row : CataclysmFieldPieces::All())
	{
		Unnamed += OfTheField.ContainsByPredicate([&Row](const FString& File) { return File.EndsWith(FString::Printf(TEXT(".SM_War_%s"), Row.Name)); }) ? 0 : 1;
	}
	Files.Append(OfTheField);
	int32 Missing = 0;
	for (const FString& File : Files)
	{
		Missing += LoadObject<UObject>(nullptr, *File) ? 0 : 1;
	}
	TestTrue(TEXT("**the town and the field name their files**"), Files.Num() > OfTheField.Num() && !OfTheField.IsEmpty());
	TestEqual(TEXT("**pieces that a first floor would have to wait for**"), Unnamed, 0);
	TestEqual(TEXT("files that are not there"), Missing, 0);
	TestEqual(TEXT("a carved dungeon names none"), ACataclysmOpenGround::FilesOf(ECataclysmDungeonPlace::Carved).Num(), 0);

	const FCataclysmFloorPlan Plan = Town(5);
	TBitArray<> Seen(true, Plan.Width * Plan.Height);
	TMap<FIntPoint, int32> Drawn;
	constexpr int32 Pale = 1;
	constexpr int32 Dark = 100;
	const auto Mark = [&Drawn](const TArray<FCataclysmFloorMapRun>& Runs, int32 As)
	{
		for (const FCataclysmFloorMapRun& Run : Runs)
		{
			for (int32 Y = Run.FirstY; Y <= Run.LastY; ++Y)
			{
				Drawn.FindOrAdd(FIntPoint(Run.X, Y)) += As;
			}
		}
	};
	Mark(UCataclysmFloorMap::RunsOf(Plan, Seen), Pale);
	Mark(UCataclysmFloorMap::HouseRunsOf(Plan, Seen), Dark);
	int32 Wrong = 0;
	int32 Solid = 0;
	int32 Depth = 0;
	for (int32 Index = 0; Index < Plan.Cells.Num(); ++Index)
	{
		const FIntPoint Cell = Plan.CellAt(Index);
		const bool bDepth = Plan.Town.Cells[Index] == ECataclysmTownCell::Depth;
		const int32 Expected = Plan.IsFloor(Cell) ? Pale : bDepth ? 0 : Dark;
		Solid += Expected == Dark ? 1 : 0;
		Depth += bDepth ? 1 : 0;
		Wrong += Drawn.FindRef(Cell) == Expected ? 0 : 1;
	}
	TestTrue(TEXT("CONTROL: the town has solid cells and depth"), Solid > 0 && Depth > 0);
	TestEqual(TEXT("**cells drawn as something else than they are**"), Wrong, 0);
	TestEqual(TEXT("nothing of a town that was not seen"), UCataclysmFloorMap::HouseRunsOf(Plan, TBitArray<>()).Num(), 0);
	const FCataclysmFloorPlan Halls = Made(ECataclysmFloorLayout::Halls, 5);
	TestEqual(TEXT("**halls have no dark runs**"), UCataclysmFloorMap::HouseRunsOf(Halls, TBitArray<>(true, Halls.Width * Halls.Height)).Num(), 0);
	return true;
}

#endif // WITH_AUTOMATION_TESTS
