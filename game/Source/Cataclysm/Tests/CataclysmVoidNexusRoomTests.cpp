// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "AbilitySystemComponent.h"
#include "Character/CataclysmEnemyController.h"
#include "Character/CataclysmGatekeeperCharacter.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "Character/CataclysmVoidNexusCharacter.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Dungeon/CataclysmDungeonFloor.h"
#include "Dungeon/CataclysmDungeonGameMode.h"
#include "Dungeon/CataclysmFloorGenerator.h"
#include "Dungeon/CataclysmFloorPlan.h"
#include "Dungeon/CataclysmNexusSeal.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "MaterialTypes.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/ScopeExit.h"
#include "Player/CataclysmPlayerState.h"
#include "ProceduralMeshComponent.h"
#include "Tests/CataclysmTestSkip.h"
#include "Tests/CataclysmTestWorld.h"

/**
 * The Void Nexus's room and its body, slice 1 of the Void's Cataclysm boss (`docs/DECISIONS.md`, 2026-12-21): a round
 * black room with five seals, and a boss that stands in the middle, turns to the player, never walks, is moved by
 * nothing, and has no attack yet. How a practice fight opens it is `CataclysmPracticeBossTests.cpp`'s, and its navigation
 * mesh is in the editor module's `CataclysmDungeonNavigationTests.cpp`.
 *
 * WHAT THESE CANNOT SAY. The harness draws nothing, so whether the room reads as black, whether the seals read as lit and
 * whether the golem reads as black and purple are for a picture. The golem's mesh is in the ParagonMinions pack, which a
 * worktree does not have; the test that reads it reports a skipped half there.
 */
namespace CataclysmVoidNexusTest
{
	FCataclysmFloorPlan NexusPlan(int32 Seed, int32 FloorNumber,
								  ECataclysmFloorLayout Layout = ECataclysmFloorLayout::CataclysmNexusRoom)
	{
		FCataclysmFloorRequest Request;
		Request.DungeonSeed = Seed;
		Request.FloorNumber = FloorNumber;
		Request.Layout = Layout;
		return FCataclysmFloorGenerator::Generate(Request);
	}

	/** The room, built away from the origin in a world that has begun play. The world ends with it. */
	struct FNexusRoom
	{
		explicit FNexusRoom(FAutomationTestBase& Test)
		{
			World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
			ACataclysmDungeonFloor* Made =
				World ? World->SpawnActor<ACataclysmDungeonFloor>(FVector::ZeroVector, FRotator::ZeroRotator) : nullptr;
			if (!Test.TestNotNull(TEXT("set-up: a floor in a test world"), Made))
			{
				return;
			}
			Made->SetActorLocation(FVector(300.0, -700.0, 50.0));
			if (Test.TestTrue(TEXT("set-up: the room builds"), Made->Build(NexusPlan(1, 1))))
			{
				Floor = Made;
			}
		}

		~FNexusRoom()
		{
			if (World)
			{
				World->DestroyWorld(/*bInformEngineOfWorld=*/false);
			}
		}

		FNexusRoom(const FNexusRoom&) = delete;
		FNexusRoom& operator=(const FNexusRoom&) = delete;

		/** `Along` cm from the middle on a bearing in degrees, 0 along plus X, `Height` above the floor. */
		FVector At(double Bearing, double Along, double Height) const
		{
			const double Angle = FMath::DegreesToRadians(Bearing);
			return Floor->GetActorLocation() + FVector(FMath::Cos(Angle) * Along, FMath::Sin(Angle) * Along, Height);
		}

		UWorld* World = nullptr;
		ACataclysmDungeonFloor* Floor = nullptr;
	};

	/** The colour `Material` was given under `Parameter`, or white when it is not an instance made for its slot. */
	FLinearColor NexusTestColourOf(const UMaterialInterface* Material, const TCHAR* Parameter)
	{
		FLinearColor Seen = FLinearColor::White;
		const UMaterialInstanceDynamic* Made = Cast<UMaterialInstanceDynamic>(Material);
		return Made && Made->GetVectorParameterValue(FMaterialParameterInfo(Parameter), Seen) ? Seen : FLinearColor::White;
	}

	/** A possessed player standing where the room's player arrives, and whichever boss is asked for in its middle. */
	struct FNexusFight
	{
		explicit FNexusFight(FAutomationTestBase& Test) : Room(Test)
		{
			if (!Room.Floor)
			{
				return;
			}
			CataclysmTestWorld::SilenceCriticalStrikes();
			State = Room.World->SpawnActor<ACataclysmPlayerState>();
			APlayerController* Controller = Room.World->SpawnActor<APlayerController>();
			Player = Room.World->SpawnActor<ACataclysmPlayerCharacter>(FVector(30000.0, 0.0, 0.0), FRotator::ZeroRotator);
			if (!State || !Controller || !Player)
			{
				Test.AddError(TEXT("set-up: no player could be made"));
				Player = nullptr;
				return;
			}
			Controller->SetPlayerState(State);
			Controller->Possess(Player);
			Player->SetActorLocation(Standing(*Player, Room.Floor->EntranceWorld()));
		}

		/** Where `Character` stands with its feet on `Ground`, clear of the floor by the 2 cm a walker keeps. */
		static FVector Standing(const ACharacter& Character, const FVector& Ground)
		{
			return Ground + FVector(0.0, 0.0, Character.GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + 2.0);
		}

		/** A boss of class `T` at the Cataclysm Boss rung in the middle of the room, facing AWAY from the player. */
		template <typename T>
		T* Stand()
		{
			FActorSpawnParameters Spawn;
			Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			T* Boss = Room.World->SpawnActor<T>(T::StaticClass(), FVector(30000.0, 30000.0, 0.0), FRotator::ZeroRotator,
												Spawn);
			if (Boss)
			{
				Boss->SetRarityStep(ACataclysmDungeonGameMode::CataclysmBossRung);
				Boss->bIsACataclysmArenaBoss = true;
				Boss->SetActorLocation(Standing(*Boss, Room.Floor->ExitWorld()));
			}
			return Boss;
		}

		FNexusRoom Room;
		ACataclysmPlayerState* State = nullptr;
		ACataclysmPlayerCharacter* Player = nullptr;
	};
}

// ---------------------------------------------------------------------------
// The room
// ---------------------------------------------------------------------------

/**
 * The room as a plan: 11 by 11 cells of 4 m, 49 of them walkable, by row 1, 5, 7, 7, 9, 7, 7, 5, 1. A cell is walkable
 * exactly when its middle is 2 m or more inside the 18 m wall, measured to the wall and not read from the generator's own
 * rule. The boss and the stairs on the middle cell, the player 4 cells (16 m) towards minus X on the middle row, no
 * pillar, every cell reached from the arrival, and the same on another seed and floor. Prints "NEXUS PLAN".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmNexusPlanTest,
	"Cataclysm.VoidNexus.ItsRoomIs49CellsInACircleTheSameOnEverySeed",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmNexusPlanTest::RunTest(const FString&)
{
	using namespace CataclysmVoidNexusTest;

	const FCataclysmFloorPlan Plan = NexusPlan(1, 1);
	if (!TestTrue(TEXT("set-up: the room is planned"), Plan.IsBuilt()))
	{
		return false;
	}
	const FIntPoint Middle(5, 5);
	TestEqual(TEXT("it is 11 cells along X"), Plan.Width, 11);
	TestEqual(TEXT("and 11 along Y"), Plan.Height, 11);

	const double Cell = FCataclysmFloorGenerator::CellSizeCm;
	const double Wall = ACataclysmDungeonFloor::NexusRoomWallRadiusCm;
	double NearestWalkable = TNumericLimits<double>::Max();
	int32 Wrong = 0;
	TArray<int32> Rows;
	for (int32 Y = 0; Y < Plan.Height; ++Y)
	{
		int32 InRow = 0;
		for (int32 X = 0; X < Plan.Width; ++X)
		{
			const double FromTheWall = Wall - FVector2D(X - Middle.X, Y - Middle.Y).Size() * Cell;
			const bool bWalkable = Plan.IsFloor(FIntPoint(X, Y));
			Wrong += bWalkable == (FromTheWall >= 199.9) ? 0 : 1;
			if (bWalkable)
			{
				++InRow;
				NearestWalkable = FMath::Min(NearestWalkable, FromTheWall);
			}
		}
		if (InRow > 0)
		{
			Rows.Add(InRow);
		}
	}
	TestEqual(TEXT("**every cell whose middle is 2 m or more inside the 18 m wall is walkable, and no other**"), Wrong, 0);
	TestEqual(TEXT("**49 walkable cells**"), Plan.FloorCount(), 49);
	TestTrue(TEXT("**by row 1, 5, 7, 7, 9, 7, 7, 5, 1**"), Rows == TArray<int32>({1, 5, 7, 7, 9, 7, 7, 5, 1}));
	TestEqual(TEXT("**the nearest walkable middle is 2 m from the wall**"), NearestWalkable, 200.0, 0.1);
	TestEqual(TEXT("**the boss and the stairs are on the middle cell**"), Plan.Exit, Middle);
	TestEqual(TEXT("**the player arrives 4 cells, 16 m, towards minus X on the middle row**"), Plan.Entrance,
			  Middle - FIntPoint(4, 0));
	TestEqual(TEXT("**no pillar**"), Plan.PillarSpots.Num(), 0);
	TestFalse(TEXT("no doorway boss room is carved in it"), Plan.HasBossRoom());

	const TArray<int32> Distance = CataclysmFloorDistancesFrom(Plan, Plan.Entrance);
	int32 Unreached = 0;
	for (int32 Index = 0; Index < Plan.Cells.Num(); ++Index)
	{
		Unreached += Plan.Cells[Index] == ECataclysmFloorCell::Floor && Distance[Index] == INDEX_NONE ? 1 : 0;
	}
	TestEqual(TEXT("**every walkable cell can be walked to from the arrival**"), Unreached, 0);

	const FCataclysmFloorPlan Other = NexusPlan(77, 3);
	TestTrue(TEXT("**another seed and floor give the same cells**"), Other.Cells == Plan.Cells);
	TestTrue(TEXT("and the same ends"), Other.Entrance == Plan.Entrance && Other.Exit == Plan.Exit);
	AddInfo(FString::Printf(TEXT("NEXUS PLAN: %d by %d, %d walkable in %d rows, nearest walkable %.1f cm from the wall, "
								 "arrival (%d, %d), middle (%d, %d)"),
							Plan.Width, Plan.Height, Plan.FloorCount(), Rows.Num(), NearestWalkable, Plan.Entrance.X,
							Plan.Entrance.Y, Plan.Exit.X, Plan.Exit.Y));
	return true;
}

/**
 * The room as built: a round floor, a round wall and lines, in three sections of the round rooms' mesh, with no block and
 * no pillar. The wall's inner face is 18 m from the middle, its outer 20 m, and it is 4 m tall; the floor's top is at the
 * floor's height and reaches under the wall. The floor and the wall collide; the lines, 1 cm above the floor and inside
 * the wall, do not. The floor and the wall are drawn in the room's own two near-blacks. Prints "NEXUS ROOM BUILT".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmNexusRoomBuiltTest,
	"Cataclysm.VoidNexus.ItsRoomIsARoundBlackFloorARoundWallAndLinesThatBlockNothing",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmNexusRoomBuiltTest::RunTest(const FString&)
{
	using namespace CataclysmVoidNexusTest;

	const FNexusRoom Room(*this);
	const ACataclysmDungeonFloor* Floor = Room.Floor;
	if (!Floor)
	{
		return false;
	}
	TestTrue(TEXT("**it is the Nexus room**"), Floor->IsNexusRoom());
	TestFalse(TEXT("and not the round room, the graveyard or the colosseum"),
			  Floor->IsRoundRoom() || Floor->IsGraveyard() || Floor->IsColosseum());
	TestTrue(TEXT("the floor says it is built"), Floor->IsBuilt());
	TestEqual(TEXT("**three sections: the floor, the wall and the lines**"), Floor->RoundRoomSectionCount(), 3);
	TestEqual(TEXT("**no ground block**"), Floor->GroundBlockCount(), 0);
	TestEqual(TEXT("**no wall block**"), Floor->WallBlockCount(), 0);
	TestEqual(TEXT("which is what WallPiecesFor says it needs"), ACataclysmDungeonFloor::WallPiecesFor(Floor->GetPlan()),
			  0);
	TestEqual(TEXT("**no pillar**"), Floor->StandingPillars().Num(), 0);
	TestTrue(TEXT("**the floor and the wall collide**"),
			 Floor->RoundRoomSectionCollides(ACataclysmDungeonFloor::NexusFloorSection)
				 && Floor->RoundRoomSectionCollides(ACataclysmDungeonFloor::NexusWallSection));
	TestFalse(TEXT("**and the lines do not**"), Floor->RoundRoomSectionCollides(ACataclysmDungeonFloor::NexusLinesSection));

	// HOW FAR FROM THE MIDDLE EACH SECTION'S NEAREST AND FURTHEST POINTS LIE, AND ITS LOWEST AND HIGHEST.
	TArray<FVector> Positions;
	TArray<FVector> Normals;
	TArray<int32> Triangles;
	FString Said;
	const auto Measure = [&](int32 Section, double& OutNear, double& OutFar, double& OutTop)
	{
		Floor->RoundRoomSection(Section, Positions, Normals, Triangles);
		OutNear = TNumericLimits<double>::Max();
		OutFar = 0.0;
		OutTop = -TNumericLimits<double>::Max();
		for (const FVector& Position : Positions)
		{
			OutNear = FMath::Min(OutNear, Position.Size2D());
			OutFar = FMath::Max(OutFar, Position.Size2D());
			OutTop = FMath::Max(OutTop, Position.Z);
		}
		Said += FString::Printf(TEXT("; section %d from %.1f to %.1f cm, top %.1f"), Section, OutNear, OutFar, OutTop);
	};
	double Near = 0.0;
	double Far = 0.0;
	double Top = 0.0;
	Measure(ACataclysmDungeonFloor::NexusWallSection, Near, Far, Top);
	TestEqual(TEXT("**the wall's inner face is 18 m from the middle**"), Near, 1800.0, 0.01);
	TestEqual(TEXT("**and its outer face 20 m**"), Far, 2000.0, 0.01);
	TestEqual(TEXT("**the wall is 4 m tall**"), Top, 400.0, 0.01);
	Measure(ACataclysmDungeonFloor::NexusFloorSection, Near, Far, Top);
	TestEqual(TEXT("**the floor's top is at the floor's height**"), Top, 0.0, 0.01);
	TestEqual(TEXT("**and it reaches to the wall's outer face**"), Far, 2000.0, 0.01);
	Measure(ACataclysmDungeonFloor::NexusLinesSection, Near, Far, Top);
	TestEqual(TEXT("**the lines lie 1 cm above the floor**"), Top, 1.0, 0.01);
	TestTrue(TEXT("**and stay inside the wall**"), Far <= 1800.01);

	const FLinearColor Ground = NexusTestColourOf(Floor->RoundRoom->GetMaterial(ACataclysmDungeonFloor::NexusFloorSection),
												  TEXT("Color"));
	const FLinearColor Stone = NexusTestColourOf(Floor->RoundRoom->GetMaterial(ACataclysmDungeonFloor::NexusWallSection),
												 TEXT("Color"));
	TestTrue(TEXT("**the floor is drawn in its near-black**"),
			 Ground.Equals(FLinearColor(FColor::FromHex(ACataclysmDungeonFloor::NexusFloorColourHex)), 0.001f));
	TestTrue(TEXT("**and the wall in its own**"),
			 Stone.Equals(FLinearColor(FColor::FromHex(ACataclysmDungeonFloor::NexusWallColourHex)), 0.001f));
	AddInfo(FString::Printf(TEXT("NEXUS ROOM BUILT: %d sections%s; floor %s, wall %s"), Floor->RoundRoomSectionCount(),
							*Said, *Ground.ToString(), *Stone.ToString()));
	return true;
}

/**
 * The room's collision on 360 bearings, one a degree: floor to stand on 10 cm inside the wall, nothing 50 cm beyond the
 * wall's outer face, and a shot from the middle stopped at 18 m (a side of 128 is at most 0.54 cm nearer than the true
 * circle). And a walking capsule sent from the middle along each axis stops one radius short of the wall. Prints "NEXUS
 * ROOM COLLISION".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmNexusRoomWallTest,
	"Cataclysm.VoidNexus.ItsWallStopsAShotAndAWalkerAllTheWayRound",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmNexusRoomWallTest::RunTest(const FString&)
{
	using namespace CataclysmVoidNexusTest;

	const FNexusRoom Room(*this);
	if (!Room.Floor)
	{
		return false;
	}
	const UPrimitiveComponent* Mesh = Room.Floor->RoundRoom.Get();
	const double Ground = Room.Floor->GetActorLocation().Z;
	const double Wall = ACataclysmDungeonFloor::NexusRoomWallRadiusCm;
	const FCollisionQueryParams Query(SCENE_QUERY_STAT(NexusRoomWallTest), /*bTraceComplex=*/false);
	int32 NoFloorInside = 0;
	int32 SomethingBeyond = 0;
	int32 ShotWrong = 0;
	double WorstShot = 0.0;
	for (int32 Bearing = 0; Bearing < 360; ++Bearing)
	{
		FHitResult Hit;
		const bool bFloor = Room.World->LineTraceSingleByChannel(Hit, Room.At(Bearing, Wall - 10.0, 100.0),
																 Room.At(Bearing, Wall - 10.0, -100.0), ECC_Visibility,
																 Query);
		NoFloorInside +=
			bFloor && Hit.GetComponent() == Mesh && FMath::Abs(Hit.ImpactPoint.Z - Ground) <= 1.0 ? 0 : 1;

		const double Past = Wall + ACataclysmDungeonFloor::WallThicknessCm + 50.0;
		SomethingBeyond += Room.World->LineTraceSingleByChannel(Hit, Room.At(Bearing, Past, 100.0),
																Room.At(Bearing, Past, -500.0), ECC_Visibility, Query)
			? 1
			: 0;

		const bool bShot = Room.World->LineTraceSingleByChannel(Hit, Room.At(Bearing, 0.0, 100.0),
																Room.At(Bearing, 3000.0, 100.0), ECC_Visibility, Query);
		const double Along = bShot ? FVector::Dist2D(Hit.ImpactPoint, Room.Floor->GetActorLocation()) : -1.0;
		WorstShot = FMath::Max(WorstShot, FMath::Abs(Along - Wall));
		ShotWrong += bShot && Hit.GetComponent() == Mesh && FMath::Abs(Along - Wall) <= 1.0 ? 0 : 1;
	}
	TestEqual(TEXT("**floor 10 cm inside the wall on every bearing**"), NoFloorInside, 0);
	TestEqual(TEXT("**nothing beyond the wall on any bearing**"), SomethingBeyond, 0);
	TestEqual(TEXT("**a shot from the middle stops at the wall on every bearing**"), ShotWrong, 0);

	const float Radius = 34.0f;
	const float HalfHeight = 88.0f;
	FString Walkers;
	int32 WalkerWrong = 0;
	for (const double Bearing : {0.0, 90.0, 180.0, 270.0})
	{
		FHitResult Hit;
		const FVector From = Room.At(Bearing, 0.0, HalfHeight + 2.0);
		const bool bHit = Room.World->SweepSingleByChannel(Hit, From, Room.At(Bearing, 3000.0, HalfHeight + 2.0),
														   FQuat::Identity, ECC_Pawn,
														   FCollisionShape::MakeCapsule(Radius, HalfHeight), Query);
		const double Along = bHit ? FVector::Dist2D(Hit.Location, From) : -1.0;
		Walkers += FString::Printf(TEXT(" %.1f"), Along);
		WalkerWrong += bHit && Hit.GetComponent() == Mesh && FMath::Abs(Along - (Wall - Radius)) <= 2.0 ? 0 : 1;
	}
	TestEqual(TEXT("**a walker along each axis stops one radius short of the wall**"), WalkerWrong, 0);
	AddInfo(FString::Printf(TEXT("NEXUS ROOM COLLISION: floor missing on %d bearings, something beyond on %d, shots wrong on "
								 "%d (worst %.2f cm off); walkers stop at%s cm"),
							NoFloorInside, SomethingBeyond, ShotWrong, WorstShot, *Walkers));
	return true;
}

/**
 * The five seals: 72 degrees apart from plus X round, each middle 14.5 m from the room's, 3 m in radius, so its rim is
 * 50 cm inside the wall and no two touch; drawn 1 cm above the floor in the Void's purple with no collision, so a walker's
 * capsule crosses one unblocked; and the player does not arrive on one. A floor built again in the same actor as another
 * room has none, and they are gone from the world. Prints "NEXUS SEALS".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmNexusSealsTest,
	"Cataclysm.VoidNexus.FiveSealsLieInsideTheWallBlockNothingAndGoWithTheRoom",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmNexusSealsTest::RunTest(const FString&)
{
	using namespace CataclysmVoidNexusTest;

	const FNexusRoom Room(*this);
	if (!Room.Floor)
	{
		return false;
	}
	const TArray<ACataclysmNexusSeal*> Seals = Room.Floor->Seals();
	if (!TestEqual(TEXT("**five seals**"), Seals.Num(), 5))
	{
		return false;
	}
	const FCollisionQueryParams Query(SCENE_QUERY_STAT(NexusSealsTest), /*bTraceComplex=*/false);
	double NearestToTheArrival = TNumericLimits<double>::Max();
	double Furthest = 0.0;
	int32 Misplaced = 0;
	int32 Misdrawn = 0;
	int32 Blocking = 0;
	for (int32 Which = 0; Which < Seals.Num(); ++Which)
	{
		const ACataclysmNexusSeal* Seal = Seals[Which];
		const FVector Middle = Seal->GetActorLocation();
		Misplaced += Seal->Which() == Which && Middle.Equals(Room.At(72.0 * Which, 1450.0, 0.0), 0.1) ? 0 : 1;
		NearestToTheArrival = FMath::Min(NearestToTheArrival, FVector::Dist2D(Middle, Room.Floor->EntranceWorld()));

		double Rim = 0.0;
		bool bFlat = true;
		for (const int32 Section : {ACataclysmNexusSeal::GlowSection, ACataclysmNexusSeal::LinesSection})
		{
			const FProcMeshSection* Drawn = Seal->Shape()->GetProcMeshSection(Section);
			if (!Drawn || Drawn->ProcVertexBuffer.Num() == 0 || Drawn->bEnableCollision)
			{
				bFlat = false;
				continue;
			}
			for (const FProcMeshVertex& Vertex : Drawn->ProcVertexBuffer)
			{
				Rim = FMath::Max(Rim, Vertex.Position.Size2D());
				bFlat = bFlat && FMath::IsNearlyEqual(Vertex.Position.Z, 1.0, 0.01);
			}
			const FLinearColor Paint = NexusTestColourOf(Seal->Shape()->GetMaterial(Section), TEXT("Colour"));
			bFlat = bFlat && Paint.Equals(FLinearColor(FColor::FromHex(ACataclysmNexusSeal::ColourHex)), 0.001f);
		}
		Misdrawn += bFlat && FMath::IsNearlyEqual(Rim, 300.0, 0.1) ? 0 : 1;
		Furthest = FMath::Max(Furthest, FVector::Dist2D(Middle, Room.Floor->GetActorLocation()) + Rim);

		// A WALKER'S CAPSULE, ITS FOOT HALF A CENTIMETRE ABOVE THE FLOOR AND SO THROUGH WHAT THE SEAL DRAWS, right across it.
		FHitResult Hit;
		Blocking += Room.World->SweepSingleByChannel(Hit, Middle + FVector(0.0, -250.0, 88.5), Middle + FVector(0.0, 250.0, 88.5),
													 FQuat::Identity, ECC_Pawn, FCollisionShape::MakeCapsule(34.0f, 88.0f),
													 Query)
				|| Seal->Shape()->GetCollisionEnabled() != ECollisionEnabled::NoCollision
				|| Seal->Shape()->CanEverAffectNavigation()
			? 1
			: 0;
	}
	TestEqual(TEXT("**each lies 14.5 m from the middle, the first along plus X and the rest 72 degrees apart**"), Misplaced,
			  0);
	TestEqual(TEXT("**each is drawn 3 m in radius, 1 cm above the floor, in the Void's purple**"), Misdrawn, 0);
	TestEqual(TEXT("**none blocks a walker or takes part in navigation**"), Blocking, 0);
	TestEqual(TEXT("**the furthest rim is 50 cm inside the wall**"), Furthest, 1750.0, 0.2);
	TestTrue(TEXT("**neighbours do not touch**"),
			 FVector::Dist2D(Seals[0]->GetActorLocation(), Seals[1]->GetActorLocation()) > 600.0);
	TestTrue(TEXT("**the player does not arrive on one**"), NearestToTheArrival > 300.0);

	// THE SAME FLOOR ACTOR BUILT AGAIN AS ANOTHER ROOM.
	TestTrue(TEXT("set-up: the round boss room is built in its place"),
			 Room.Floor->Build(NexusPlan(1, 1, ECataclysmFloorLayout::CataclysmBossRoom)));
	int32 LeftInTheWorld = 0;
	for (TActorIterator<ACataclysmNexusSeal> It(Room.World); It; ++It)
	{
		LeftInTheWorld += IsValid(*It) ? 1 : 0;
	}
	TestEqual(TEXT("**another room has no seal**"), Room.Floor->Seals().Num(), 0);
	TestEqual(TEXT("**and none is left in the world**"), LeftInTheWorld, 0);
	AddInfo(FString::Printf(TEXT("NEXUS SEALS: %d; misplaced %d, misdrawn %d, blocking %d; furthest rim %.1f cm out; the "
								 "arrival is %.1f cm from the nearest middle; after another room %d left"),
							Seals.Num(), Misplaced, Misdrawn, Blocking, Furthest, NearestToTheArrival, LeftInTheWorld));
	return true;
}

// ---------------------------------------------------------------------------
// The body
// ---------------------------------------------------------------------------

/**
 * The Nexus in the middle of its room with the player 16 m away behind it, for ten seconds of its brain's timer, its tick
 * and its movement's: it turns to face the player, stays where it is, and the player loses no health. It has no ability
 * and no phase, and a floor rule asked whether it can be led somewhere is told it cannot. CONTROL: a Gatekeeper in the
 * same place does not answer that it is not attacking, and can be led. Prints "NEXUS STANDS".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmNexusStandsTest,
	"Cataclysm.VoidNexus.ItTurnsToThePlayerAndNeitherWalksNorAttacks",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmNexusStandsTest::RunTest(const FString&)
{
	using namespace CataclysmVoidNexusTest;

	FNexusFight Fight(*this);
	ACataclysmVoidNexusCharacter* Boss = Fight.Player ? Fight.Stand<ACataclysmVoidNexusCharacter>() : nullptr;
	ACataclysmEnemyController* Brain = Boss ? Cast<ACataclysmEnemyController>(Boss->GetController()) : nullptr;
	if (!TestNotNull(TEXT("set-up: the Nexus stands in its room, with its brain"), Brain))
	{
		return false;
	}
	TestEqual(TEXT("**it has no ability yet**"), Boss->EnemyAbilities().Num(), 0);
	TestEqual(TEXT("**and no phase**"), Boss->PhaseHealthFractions.Num(), 0);
	TestTrue(TEXT("**it takes no hostile action, its modifiers' included**"), Boss->TakesNoHostileAction());
	TestTrue(TEXT("**a floor rule is told it cannot be led anywhere**"),
			 ACataclysmDungeonGameMode::CreatureCannotMove(Boss));

	const FVector Stood = Boss->GetActorLocation();
	const float Before = Fight.Player->GetAbilitySystemComponent()->GetNumericAttribute(
		UCataclysmVitalAttributeSet::GetHealthAttribute());
	TestTrue(TEXT("set-up: the player has health to lose"), Before > 0.0f);
	int32 OtherAnswers = 0;
	const float Step = 0.05f;
	for (float Passed = 0.0f; Passed < 10.0f; Passed += Step)
	{
		CataclysmTestWorld::RunClock(Fight.Room.World, Step, Step);
		Boss->Tick(Step);
		Boss->GetCharacterMovement()->TickComponent(Step, LEVELTICK_All, nullptr);
		OtherAnswers += Brain->Think() == ECataclysmBrainAction::NotAttacking ? 0 : 1;
	}
	const float After = Fight.Player->GetAbilitySystemComponent()->GetNumericAttribute(
		UCataclysmVitalAttributeSet::GetHealthAttribute());
	const double Moved = FVector::Dist2D(Boss->GetActorLocation(), Stood);
	const double Wanted = (Fight.Player->GetActorLocation() - Boss->GetActorLocation()).Rotation().Yaw;
	const double Off = FMath::Abs(FRotator::NormalizeAxis(Boss->GetActorRotation().Yaw - Wanted));
	TestEqual(TEXT("**its brain answers that it is not attacking, every time it is asked**"), OtherAnswers, 0);
	TestTrue(TEXT("**its brain has the player as its target**"), Brain->CurrentTarget.Get() == Fight.Player);
	TestTrue(FString::Printf(TEXT("**in ten seconds it has not moved (%.2f cm)**"), Moved), Moved <= 0.1);
	TestTrue(FString::Printf(TEXT("**and it faces the player, who stood behind it (%.1f degrees off)**"), Off), Off <= 2.0);
	TestEqual(TEXT("**the player lost no health**"), After, Before);

	// THE CONTROL, IN THE SAME PLACE, once the Nexus has left it.
	Boss->Destroy();
	ACataclysmGatekeeperCharacter* Walker = Fight.Stand<ACataclysmGatekeeperCharacter>();
	ACataclysmEnemyController* WalkersBrain = Walker ? Cast<ACataclysmEnemyController>(Walker->GetController()) : nullptr;
	if (!TestNotNull(TEXT("set-up: a Gatekeeper in its place"), WalkersBrain))
	{
		return false;
	}
	TestNotEqual(TEXT("CONTROL: a Gatekeeper asked once does attack"), static_cast<int32>(WalkersBrain->Think()),
				 static_cast<int32>(ECataclysmBrainAction::NotAttacking));
	TestFalse(TEXT("CONTROL: and a floor rule is told it can be led"),
			  ACataclysmDungeonGameMode::CreatureCannotMove(Walker));
	AddInfo(FString::Printf(TEXT("NEXUS STANDS: moved %.2f cm, %.1f degrees off the player, other answers %d, the player's "
								 "health %.1f before and %.1f after"),
							Moved, Off, OtherAnswers, Before, After));
	return true;
}

/**
 * Nothing moves the Nexus: a knockback, a push aside, a pull and a launch of 4 m each leave it where it stood, and the
 * knockback does not say that a wall stopped it, so a skill that hurts who it knocks into one does not. CONTROL: a
 * Gatekeeper at the same rung, made anew for each so that the halving of repeated displacement plays no part, is moved by
 * every one. Prints "NEXUS SHOVED".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmNexusIsNotMovedTest,
	"Cataclysm.VoidNexus.NoKnockbackPushPullOrLaunchMovesIt",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmNexusIsNotMovedTest::RunTest(const FString&)
{
	using namespace CataclysmVoidNexusTest;

	FNexusFight Fight(*this);
	if (!Fight.Player)
	{
		return false;
	}
	bool bStoppedShort = false;
	struct FShove
	{
		const TCHAR* Name;
		TFunction<void(AActor*)> Do;
	};
	const TArray<FShove> Shoves = {
		{TEXT("knockback"),
		 [&](AActor* Boss) { UCataclysmSkillEffects::ApplyKnockback(Fight.Player, Boss, 400.0f, &bStoppedShort); }},
		{TEXT("push aside"),
		 [&](AActor* Boss) { UCataclysmSkillEffects::ApplyPushAside(Fight.Player, Boss, FVector::RightVector, 400.0f); }},
		{TEXT("pull"), [&](AActor* Boss) { UCataclysmSkillEffects::ApplyPull(Fight.Player, Boss, 400.0f); }},
		{TEXT("launch"), [&](AActor* Boss) { UCataclysmSkillEffects::ApplyLaunch(Fight.Player, Boss, 400.0f); }},
	};
	FString Said;
	for (const FShove& Shove : Shoves)
	{
		const auto MovedBy = [&](ACataclysmEnemyCharacter* Boss)
		{
			if (!Boss)
			{
				return -1.0;
			}
			const FVector Stood = Boss->GetActorLocation();
			bStoppedShort = false;
			Shove.Do(Boss);
			const double Moved = FVector::Dist(Boss->GetActorLocation(), Stood);
			Boss->Destroy();
			return Moved;
		};
		const double Walker = MovedBy(Fight.Stand<ACataclysmGatekeeperCharacter>());
		const bool bWalkerStopped = bStoppedShort;
		const double Nexus = MovedBy(Fight.Stand<ACataclysmVoidNexusCharacter>());
		Said += FString::Printf(TEXT("; %s: the Gatekeeper %.1f cm, the Nexus %.1f"), Shove.Name, Walker, Nexus);
		TestTrue(FString::Printf(TEXT("CONTROL: a %s moves a Gatekeeper (%.1f cm)"), Shove.Name, Walker), Walker > 50.0);
		TestEqual(FString::Printf(TEXT("**a %s does not move the Nexus**"), Shove.Name), Nexus, 0.0);
		if (FCString::Strcmp(Shove.Name, TEXT("knockback")) == 0)
		{
			TestFalse(TEXT("CONTROL: the Gatekeeper's knockback ran its whole way"), bWalkerStopped);
			TestFalse(TEXT("**nor does the Nexus's say that a wall stopped it**"), bStoppedShort);
		}
	}
	AddInfo(FString::Printf(TEXT("NEXUS SHOVED%s"), *Said));
	return true;
}

/**
 * What it is called, its capsule, and, where the pack is present, the golem it wears: the Prime Helix mesh at the size
 * written for it, the placeholder cylinder hidden, a material of its own on every slot, and each of its colours written to
 * at least one of them. Prints "NEXUS BODY".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmNexusBodyTest,
	"Cataclysm.VoidNexus.ItWearsTheGolemInBlackAndPurple",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmNexusBodyTest::RunTest(const FString&)
{
	using namespace CataclysmVoidNexusTest;
	using Nexus = ACataclysmVoidNexusCharacter;

	FNexusFight Fight(*this);
	Nexus* Boss = Fight.Player ? Fight.Stand<Nexus>() : nullptr;
	if (!TestNotNull(TEXT("set-up: the Nexus stands in its room"), Boss))
	{
		return false;
	}
	TestEqual(TEXT("**it is called the Void Nexus**"), Boss->NameInsteadOfItsRow(), FString(TEXT("The Void Nexus")));
	TestEqual(TEXT("**on the Gatekeeper's row of stats**"), Boss->ArchetypeRow, FName(TEXT("Gatekeeper")));
	TestEqual(TEXT("**its capsule is 1.74 m in radius at the Cataclysm Boss rung**"),
			  Boss->GetCapsuleComponent()->GetScaledCapsuleRadius(), 174.2f, 0.1f);
	TestEqual(TEXT("**and 7.17 m tall**"), 2.0f * Boss->GetCapsuleComponent()->GetScaledCapsuleHalfHeight(), 716.6f, 0.2f);

	const USkeletalMeshComponent* Mesh = Boss->GetMesh();
	const USkeletalMesh* Body = Mesh ? Mesh->GetSkeletalMeshAsset() : nullptr;
	if (!Body)
	{
		TestTrue(TEXT("with no golem it keeps the placeholder"),
				 Boss->PlaceholderBody && Boss->PlaceholderBody->IsVisible());
		CataclysmTestSkip::ReportSkippedHalf(*this, TEXT("the ParagonMinions pack is absent, so the golem it wears and its "
														  "colours are not checked"));
		return true;
	}
	TestEqual(TEXT("**it wears Prime Helix**"), Body->GetPathName(), FString(Nexus::NexusMeshPath));
	TestTrue(TEXT("**and the placeholder cylinder is hidden**"),
			 Boss->PlaceholderBody && !Boss->PlaceholderBody->IsVisible());
	const TArray<Nexus::FTint> Tints = Nexus::Tints();
	TArray<int32> SlotsWith;
	SlotsWith.Init(0, Tints.Num());
	int32 NotItsOwn = 0;
	for (int32 Slot = 0; Slot < Mesh->GetNumMaterials(); ++Slot)
	{
		const UMaterialInstanceDynamic* Own = Cast<UMaterialInstanceDynamic>(Mesh->GetMaterial(Slot));
		NotItsOwn += Own ? 0 : 1;
		for (int32 Index = 0; Own && Index < Tints.Num(); ++Index)
		{
			FLinearColor Seen;
			SlotsWith[Index] += Own->GetVectorParameterValue(FMaterialParameterInfo(Tints[Index].Parameter), Seen)
					&& Seen.Equals(Tints[Index].Colour, 0.001f)
				? 1
				: 0;
		}
	}
	FString Said;
	for (int32 Index = 0; Index < Tints.Num(); ++Index)
	{
		Said += FString::Printf(TEXT("; '%s' on %d"), Tints[Index].Parameter, SlotsWith[Index]);
		TestTrue(FString::Printf(TEXT("**its colour '%s' is on at least one slot**"), Tints[Index].Parameter),
				 SlotsWith[Index] > 0);
	}
	TestEqual(TEXT("**every slot has a material of its own**"), NotItsOwn, 0);
	const FBoxSphereBounds Drawn = Mesh->CalcBounds(Mesh->GetComponentTransform());
	AddInfo(FString::Printf(TEXT("NEXUS BODY: %d slots%s; its box as drawn is %.0f by %.0f by %.0f cm"), Mesh->GetNumMaterials(),
							*Said, 2.0 * Drawn.BoxExtent.X, 2.0 * Drawn.BoxExtent.Y, 2.0 * Drawn.BoxExtent.Z));
	return true;
}

#endif // WITH_AUTOMATION_TESTS
