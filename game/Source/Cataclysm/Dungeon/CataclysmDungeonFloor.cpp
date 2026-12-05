// Copyright Stephen Dubois. All Rights Reserved.

#include "Dungeon/CataclysmDungeonFloor.h"

#include "AI/NavigationSystemBase.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Dungeon/CataclysmFloorGenerator.h"
#include "Interface/CataclysmFloorMap.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"
#include "ProceduralMeshComponent.h"
#include "UObject/ConstructorHelpers.h"

const TCHAR* ACataclysmDungeonFloor::BlockMeshPath = TEXT("/Engine/BasicShapes/Cube.Cube");

namespace
{
	/** How wide one cell is, in centimetres. The generator owns the number. */
	float DungeonFloorCellSize()
	{
		return FCataclysmFloorGenerator::CellSizeCm;
	}

	/**
	 * The engine's unit cube is 100 cm on a side, so a scale of one is a metre.
	 *
	 * NAMED FOR THIS FILE. Unreal merges a module's `.cpp` files into one
	 * translation unit, so two files defining the same helper in an anonymous
	 * namespace collide -- and only once both are committed. See
	 * `tools/tests/test_no_two_files_share_an_anonymous_helper.py`.
	 */
	constexpr float DungeonFloorUnitCubeSizeCm = 100.0f;

	/** The four sides of a cell. Named for this file; see the note above. */
	const FIntPoint DungeonFloorSteps[4] = {
		FIntPoint(1, 0), FIntPoint(-1, 0), FIntPoint(0, 1), FIntPoint(0, -1)
	};

	/** Its four corners. */
	const FIntPoint DungeonFloorCorners[4] = {
		FIntPoint(1, 1), FIntPoint(1, -1), FIntPoint(-1, 1), FIntPoint(-1, -1)
	};

	// THE ROUND BOSS ROOM'S SIZE AGAINST THE PLAN'S. Issue #3037. Two separate figures held together: the furthest
	// walkable cell centre must be inside the wall, and the outside of the wall inside the floor's stated extent,
	// which is what a navigation bounds volume is sized from.
	static_assert(FCataclysmFloorGenerator::CataclysmBossRoomRadiusCells * FCataclysmFloorGenerator::CellSizeCm
					  < ACataclysmDungeonFloor::RoundRoomWallRadiusCm,
				  "every walkable cell centre of a Cataclysm boss room must be inside its round wall");
	static_assert(ACataclysmDungeonFloor::RoundRoomWallRadiusCm + ACataclysmDungeonFloor::WallThicknessCm
					  <= FCataclysmFloorGenerator::CataclysmBossRoomSide * FCataclysmFloorGenerator::CellSizeCm * 0.5f,
				  "a Cataclysm boss room's round wall must be inside the floor's extent");

	/** One section of the round room being built, in the actor's own space. */
	struct FDungeonFloorRoundMesh
	{
		TArray<FVector> Positions;
		TArray<FVector> Normals;
		TArray<FVector2D> UVs;
		TArray<int32> Triangles;

		int32 Add(const FVector& Position, const FVector& Normal, const FVector2D& UV)
		{
			Positions.Add(Position);
			Normals.Add(Normal);
			UVs.Add(UV);
			return Positions.Num() - 1;
		}

		/**
		 * A triangle whose front faces `Facing`, ordered here so no caller has to get the order right.
		 *
		 * THE ENGINE'S RULE, READ FROM ITS OWN BOX: `UKismetProceduralMeshLibrary::GenerateBoxMesh` makes its top
		 * face, normal +Z, from the triangles (0, 1, 3) and (1, 2, 3) of the corners (-X, +Y), (+X, +Y), (+X, -Y) and
		 * (-X, -Y). For (0, 1, 3), (C - A) x (B - A) points along +Z. So a triangle faces where (C - A) x (B - A)
		 * points.
		 */
		void AddFacing(int32 A, int32 B, int32 C, const FVector& Facing)
		{
			const FVector Front =
				FVector::CrossProduct(Positions[C] - Positions[A], Positions[B] - Positions[A]);
			Triangles.Add(A);
			if (FVector::DotProduct(Front, Facing) >= 0.0)
			{
				Triangles.Add(B);
				Triangles.Add(C);
			}
			else
			{
				Triangles.Add(C);
				Triangles.Add(B);
			}
		}

		/** Two triangles over four corners given in order round the quad, facing `Facing`. */
		void AddQuadFacing(int32 A, int32 B, int32 C, int32 D, const FVector& Facing)
		{
			AddFacing(A, B, C, Facing);
			AddFacing(A, C, D, Facing);
		}
	};

	/** The direction out from the centre at side boundary `Index` of `Sides`, in the horizontal plane. */
	FVector DungeonFloorRoundDirection(int32 Index, int32 Sides)
	{
		const double Angle = 2.0 * UE_DOUBLE_PI * static_cast<double>(Index) / static_cast<double>(Sides);
		return FVector(FMath::Cos(Angle), FMath::Sin(Angle), 0.0);
	}

	/**
	 * A solid cylinder of `Radius` round `Centre`, from `Bottom` to `Top`, added to `Mesh`: its top facing up, its
	 * underside facing down when `bUnderside`, and its side facing out. The round floor is a flat one; a pillar is a
	 * tall one with no underside, because it stands on the floor. Each ring has one vertex more than it has sides, the
	 * last at the first's place, so the texture coordinates do not jump at the seam.
	 */
	void DungeonFloorAddCylinder(FDungeonFloorRoundMesh& Mesh, const FVector& Centre, double Radius, double Bottom,
								 double Top, int32 Sides, bool bUnderside)
	{
		const FVector Up(0.0, 0.0, 1.0);
		const double UVSize = FCataclysmFloorGenerator::CellSizeCm;
		const double Round = 2.0 * UE_DOUBLE_PI * Radius;

		for (int32 Face = 0; Face < (bUnderside ? 2 : 1); ++Face)
		{
			const double Height = (Face == 0) ? Top : Bottom;
			const FVector Facing = (Face == 0) ? Up : -Up;
			const int32 Middle = Mesh.Add(Centre + FVector(0.0, 0.0, Height), Facing, FVector2D::ZeroVector);
			const int32 First = Mesh.Positions.Num();
			for (int32 Index = 0; Index <= Sides; ++Index)
			{
				const FVector Out = DungeonFloorRoundDirection(Index, Sides) * Radius;
				Mesh.Add(Centre + FVector(Out.X, Out.Y, Height), Facing, FVector2D(Out.X / UVSize, Out.Y / UVSize));
			}
			for (int32 Index = 0; Index < Sides; ++Index)
			{
				Mesh.AddFacing(Middle, First + Index, First + Index + 1, Facing);
			}
		}

		const int32 Edge = Mesh.Positions.Num();
		for (int32 Index = 0; Index <= Sides; ++Index)
		{
			const FVector Direction = DungeonFloorRoundDirection(Index, Sides);
			const FVector Out = Direction * Radius;
			const double Along = Round * Index / Sides / UVSize;
			Mesh.Add(Centre + FVector(Out.X, Out.Y, Top), Direction, FVector2D(Along, 0.0));
			Mesh.Add(Centre + FVector(Out.X, Out.Y, Bottom), Direction, FVector2D(Along, (Top - Bottom) / UVSize));
		}
		for (int32 Index = 0; Index < Sides; ++Index)
		{
			const int32 Here = Edge + Index * 2;
			const FVector Facing = DungeonFloorRoundDirection(Index, Sides) + DungeonFloorRoundDirection(Index + 1, Sides);
			Mesh.AddQuadFacing(Here, Here + 1, Here + 3, Here + 2, Facing);
		}
	}

	/**
	 * A hollow ring from `Inner` to `Outer` and from `Bottom` to `Top`: its inner face facing the centre, its outer face
	 * facing away and its top facing up. No underside: it stands on the round floor, which reaches under all of it.
	 */
	FDungeonFloorRoundMesh DungeonFloorRoundRing(double Inner, double Outer, double Bottom, double Top, int32 Sides)
	{
		FDungeonFloorRoundMesh Mesh;
		const double UVSize = FCataclysmFloorGenerator::CellSizeCm;

		// THE TWO CURVED FACES: the inner one faces in, -1, and the outer one out, +1.
		for (int32 Face = 0; Face < 2; ++Face)
		{
			const double Radius = (Face == 0) ? Inner : Outer;
			const double Side = (Face == 0) ? -1.0 : 1.0;
			const double Round = 2.0 * UE_DOUBLE_PI * Radius;
			const int32 First = Mesh.Positions.Num();
			for (int32 Index = 0; Index <= Sides; ++Index)
			{
				const FVector Direction = DungeonFloorRoundDirection(Index, Sides);
				const FVector Out = Direction * Radius;
				const double Along = Round * Index / Sides / UVSize;
				Mesh.Add(FVector(Out.X, Out.Y, Top), Direction * Side, FVector2D(Along, 0.0));
				Mesh.Add(FVector(Out.X, Out.Y, Bottom), Direction * Side, FVector2D(Along, (Top - Bottom) / UVSize));
			}
			for (int32 Index = 0; Index < Sides; ++Index)
			{
				const int32 Here = First + Index * 2;
				const FVector Facing =
					(DungeonFloorRoundDirection(Index, Sides) + DungeonFloorRoundDirection(Index + 1, Sides)) * Side;
				Mesh.AddQuadFacing(Here, Here + 1, Here + 3, Here + 2, Facing);
			}
		}

		// THE TOP, between the two curved faces.
		const FVector Up(0.0, 0.0, 1.0);
		const int32 First = Mesh.Positions.Num();
		for (int32 Index = 0; Index <= Sides; ++Index)
		{
			const FVector Direction = DungeonFloorRoundDirection(Index, Sides);
			const FVector In = Direction * Inner;
			const FVector Out = Direction * Outer;
			Mesh.Add(FVector(In.X, In.Y, Top), Up, FVector2D(In.X / UVSize, In.Y / UVSize));
			Mesh.Add(FVector(Out.X, Out.Y, Top), Up, FVector2D(Out.X / UVSize, Out.Y / UVSize));
		}
		for (int32 Index = 0; Index < Sides; ++Index)
		{
			const int32 Here = First + Index * 2;
			Mesh.AddQuadFacing(Here, Here + 1, Here + 3, Here + 2, Up);
		}
		return Mesh;
	}
}

ACataclysmDungeonFloor::ACataclysmDungeonFloor()
{
	// NOTHING TO TICK. The floor is built once and does not change until the
	// player takes the stairs, at which point it is built again.
	PrimaryActorTick.bCanEverTick = false;

	USceneComponent* Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);

	Ground = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("Ground"));
	Ground->SetupAttachment(Root);

	Walls = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("Walls"));
	Walls->SetupAttachment(Root);

	// MOVABLE, AND STATIC WAS TRIED FIRST AND WAS WRONG.
	//
	// `L_Sandbox`'s flat floor is static, and copying that looked obviously
	// right: a dungeon floor does not move once it is built either. It broke two
	// tests. Placing the actor and then building left every block at the world
	// origin while `GetActorLocation` reported the new position, because a static
	// component's transform does not follow its actor, so a floor placed anywhere
	// other than the origin had its geometry somewhere else entirely.
	//
	// THE SANDBOX'S FLOOR IS STATIC FOR A REASON THAT DOES NOT APPLY HERE. It is
	// authored into a saved map, where static mobility lets the engine
	// precompute against it. A floor that does not exist until the game runs
	// cannot be precomputed against at all, so static buys nothing and costs the
	// ability to place the floor.
	Ground->SetMobility(EComponentMobility::Movable);
	Walls->SetMobility(EComponentMobility::Movable);

	// COLLISION IS THE WHOLE POINT OF THE WALLS. The navigation mesh is built
	// from collision geometry, so a component set to no collision would produce
	// a floor a character walks straight through and an empty navigation mesh.
	Ground->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	Ground->SetCollisionProfileName(TEXT("BlockAll"));
	Walls->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	Walls->SetCollisionProfileName(TEXT("BlockAll"));

	// AND SAYING SO, BECAUSE COLLISION ALONE IS NOT ENOUGH AND THE DEFAULT IS NO.
	//
	// `UActorComponent::bCanEverAffectNavigation` is set to false in both
	// `UActorComponent`'s constructor and `UPrimitiveComponent`'s, and neither
	// `UStaticMeshComponent` nor `UInstancedStaticMeshComponent` turns it back
	// on. So a mesh component created in C++ is invisible to the navigation
	// system however solid it is, and `UPrimitiveComponent::IsNavigationRelevant`
	// returns false before it looks at collision at all.
	//
	// WITHOUT THIS A DUNGEON FLOOR COULD NEVER HAVE HAD A NAVIGATION MESH. It was
	// found by `Cataclysm.DungeonFloor.AGeneratedFloorGetsANavigationMeshOverIt`,
	// which reported the navigable world bounds as zero-sized while the floor's
	// own extent was 8,000 by 8,000 centimetres. Nothing else noticed, because
	// every other test asks where a block is rather than whether anything can
	// walk on it.
	Ground->SetCanEverAffectNavigation(true);
	Walls->SetCanEverAffectNavigation(true);

	// `ConstructorHelpers::FObjectFinder` RATHER THAN `LoadObject`, and it is not
	// a style preference. A constructor runs while the class default object is
	// being created, and a raw load during that pass can assert with "Illegal
	// call to StaticFindObject() while serializing object data". The finder is
	// the engine's own answer to loading an asset from a constructor and it
	// caches across every later construction of the same class.
	static ConstructorHelpers::FObjectFinder<UStaticMesh> BlockMesh(BlockMeshPath);
	if (BlockMesh.Succeeded())
	{
		Ground->SetStaticMesh(BlockMesh.Object);
		Walls->SetStaticMesh(BlockMesh.Object);
	}

	// THE HIDDEN CHAMBER'S OWN TWO COMPONENTS, EMPTY ON EVERY FLOOR THAT HAS NO CHAMBER. Issues #1820 and #41. Their
	// own, so the counts of the two above stay the plan's. Set up exactly as those two are, for the reasons given
	// above: movable, blocking, and seen by the navigation system.
	ChamberGround = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("ChamberGround"));
	ChamberGround->SetupAttachment(Root);
	ChamberGround->SetMobility(EComponentMobility::Movable);
	ChamberGround->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	ChamberGround->SetCollisionProfileName(TEXT("BlockAll"));
	ChamberGround->SetCanEverAffectNavigation(true);

	ChamberWalls = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("ChamberWalls"));
	ChamberWalls->SetupAttachment(Root);
	ChamberWalls->SetMobility(EComponentMobility::Movable);
	ChamberWalls->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	ChamberWalls->SetCollisionProfileName(TEXT("BlockAll"));
	ChamberWalls->SetCanEverAffectNavigation(true);

	if (BlockMesh.Succeeded())
	{
		ChamberGround->SetStaticMesh(BlockMesh.Object);
		ChamberWalls->SetStaticMesh(BlockMesh.Object);
	}

	// THE ROUND BOSS ROOM'S FLOOR AND WALL, EMPTY ON EVERY OTHER FLOOR. Issue #3037. Set up as the blocks are, for the
	// reasons given above: movable, blocking, and seen by the navigation system. Its own triangles are its collision,
	// which is the component's default and is set here so nothing depends on the default. Cooked at once rather than
	// on another thread, so the floor can be walked into the moment `Build` returns.
	RoundRoom = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("RoundRoom"));
	RoundRoom->SetupAttachment(Root);
	RoundRoom->SetMobility(EComponentMobility::Movable);
	RoundRoom->bUseComplexAsSimpleCollision = true;
	RoundRoom->bUseAsyncCooking = false;
	RoundRoom->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	RoundRoom->SetCollisionProfileName(TEXT("BlockAll"));
	RoundRoom->SetCanEverAffectNavigation(true);
	// FILLED UNDERNEATH FOR THE NAVIGATION MESH. The wall ring and the pillars are hollow shells with no bottom face,
	// standing on the round floor, so without this Recast finds the floor inside each one with 4 m of open space above
	// it and builds walkable islands inside the wall and inside every pillar. This rasterises every triangle as a
	// column down to the bottom of the navigation heightfield (RC_PROJECT_TO_BOTTOM), so the wall and the pillars are
	// solid to the navigation system. The floor's top stays walkable: only what lies below it is filled.
	RoundRoom->bFillCollisionUnderneathForNavmesh = true;
}

int32 ACataclysmDungeonFloor::WallPiecesFor(const FCataclysmFloorPlan& InPlan)
{
	// A BOSS ROOM'S WALL AND PILLARS ARE ROUND AND ARE NOT BUILT FROM PIECES. Issue #3037.
	if (InPlan.Layout == ECataclysmFloorLayout::CataclysmBossRoom)
	{
		return 0;
	}

	int32 Pieces = 0;

	for (int32 Index = 0; Index < InPlan.Cells.Num(); ++Index)
	{
		const FIntPoint Here = InPlan.CellAt(Index);
		if (!InPlan.IsFloor(Here))
		{
			continue;
		}

		for (const FIntPoint& Step : DungeonFloorSteps)
		{
			Pieces += InPlan.IsFloor(Here + Step) ? 0 : 1;
		}

		for (const FIntPoint& Corner : DungeonFloorCorners)
		{
			const bool bBothSidesAreRock =
				!InPlan.IsFloor(Here + FIntPoint(Corner.X, 0))
				&& !InPlan.IsFloor(Here + FIntPoint(0, Corner.Y));

			Pieces += bBothSidesAreRock ? 1 : 0;
		}
	}

	return Pieces;
}

bool ACataclysmDungeonFloor::Build(const FCataclysmFloorPlan& InPlan)
{
	Plan = InPlan;
	Blocked.Reset();

	// A NEW FLOOR HAS NOTHING SEEN, whether or not it builds. Issue #2805.
	Seen.Init(false, Plan.Width * Plan.Height);
	++SeenChanges;
	++Builds;

	// AND THE LAST FLOOR'S HIDDEN CHAMBER GOES WITH IT. A floor has none until one is asked for. Issues #1820 and #41.
	ClearHiddenChamber();

	if (Ground)
	{
		Ground->ClearInstances();
	}
	if (Walls)
	{
		Walls->ClearInstances();
	}

	// THE LAST FLOOR'S ROUND ROOM GOES TOO, and the navigation system is told, so a floor built after a boss room is
	// not walked on the boss room's navigation mesh. Issue #3037.
	if (RoundRoom && RoundRoom->GetNumSections() > 0)
	{
		RoundRoom->ClearAllMeshSections();
		FNavigationSystem::UpdateComponentData(*RoundRoom);
	}

	if (!Ground || !Walls || Plan.Cells.Num() <= 0)
	{
		return false;
	}

	const float Cell = DungeonFloorCellSize();
	const float BlockScale = Cell / DungeonFloorUnitCubeSizeCm;
	const float ThickScale = WallThicknessCm / DungeonFloorUnitCubeSizeCm;
	const float TallScale = WallHeightCm / DungeonFloorUnitCubeSizeCm;

	// A CATACLYSM BOSS ROOM IS ONE ROUND FLOOR, ONE ROUND WALL AND FOUR ROUND PILLARS, and no block. Issue #3037. The
	// floor's top is at the actor's height, as a ground block's is, and it reaches under the wall to the wall's outer
	// face. Each pillar stands on the middle of its cell, as wide as the cell and as tall as a wall.
	if (IsRoundRoom())
	{
		if (!RoundRoom)
		{
			return false;
		}

		const double Outer = RoundRoomWallRadiusCm + WallThicknessCm;
		FDungeonFloorRoundMesh Disc;
		DungeonFloorAddCylinder(Disc, FVector::ZeroVector, Outer, -GroundThicknessCm, 0.0, RoundRoomSides,
								/*bUnderside=*/true);
		const FDungeonFloorRoundMesh Ring =
			DungeonFloorRoundRing(RoundRoomWallRadiusCm, Outer, 0.0, WallHeightCm, RoundRoomSides);
		FDungeonFloorRoundMesh Pillars;
		for (const FIntPoint& Pillar : Plan.PillarSpots)
		{
			DungeonFloorAddCylinder(Pillars, WorldOfCell(Pillar) - GetActorLocation(), RoundRoomPillarRadiusCm, 0.0,
									WallHeightCm, RoundRoomSides, /*bUnderside=*/false);
		}
		const TArray<FColor> NoColours;
		const TArray<FProcMeshTangent> NoTangents;
		RoundRoom->CreateMeshSection(RoundRoomFloorSection, Disc.Positions, Disc.Triangles, Disc.Normals, Disc.UVs,
									 NoColours, NoTangents, /*bCreateCollision=*/true);
		RoundRoom->CreateMeshSection(RoundRoomWallSection, Ring.Positions, Ring.Triangles, Ring.Normals, Ring.UVs,
									 NoColours, NoTangents, /*bCreateCollision=*/true);
		RoundRoom->CreateMeshSection(RoundRoomPillarSection, Pillars.Positions, Pillars.Triangles, Pillars.Normals,
									 Pillars.UVs, NoColours, NoTangents, /*bCreateCollision=*/true);

		// THE CUBES' OWN MATERIALS, read from the two components that draw them, so the round room is drawn as the
		// rest of the dungeon is: the floor as the ground, the wall and the pillars as the walls.
		RoundRoom->SetMaterial(RoundRoomFloorSection, Ground->GetMaterial(0));
		RoundRoom->SetMaterial(RoundRoomWallSection, Walls->GetMaterial(0));
		RoundRoom->SetMaterial(RoundRoomPillarSection, Walls->GetMaterial(0));

		FNavigationSystem::UpdateComponentData(*Ground);
		FNavigationSystem::UpdateComponentData(*Walls);
		FNavigationSystem::UpdateComponentData(*RoundRoom);
		return IsBuilt();
	}

	// The ground block's top surface has to land at the actor's own height, so a
	// character put at `WorldOfCell` stands on the floor rather than in it. The
	// engine's cube is centred on its origin, so the block's middle sits half its
	// thickness below.
	const FVector GroundScale(BlockScale, BlockScale,
							  GroundThicknessCm / DungeonFloorUnitCubeSizeCm);

	// How far from a cell's middle a wall on its edge stands: to the edge, then
	// out by half the wall's thickness, so the wall sits against the ground
	// rather than over it.
	const float OutTo = Cell * 0.5f + WallThicknessCm * 0.5f;
	const FVector Up(0.0f, 0.0f, WallHeightCm * 0.5f);

	for (int32 Index = 0; Index < Plan.Cells.Num(); ++Index)
	{
		const FIntPoint Here = Plan.CellAt(Index);
		if (!Plan.IsFloor(Here))
		{
			continue;
		}

		const FVector Middle = WorldOfCell(Here) - GetActorLocation();

		Ground->AddInstance(FTransform(FRotator::ZeroRotator,
			Middle - FVector(0.0f, 0.0f, GroundThicknessCm * 0.5f), GroundScale));

		// A wall on each side where this cell's ground stops and rock begins. It
		// spans the full width of that side and is only as thick as a wall.
		for (const FIntPoint& Step : DungeonFloorSteps)
		{
			if (Plan.IsFloor(Here + Step))
			{
				continue;
			}

			const FVector Out(Step.X * OutTo, Step.Y * OutTo, 0.0f);
			const FVector Scale = (Step.X != 0)
				? FVector(ThickScale, BlockScale, TallScale)
				: FVector(BlockScale, ThickScale, TallScale);

			Walls->AddInstance(FTransform(FRotator::ZeroRotator,
										  Middle + Out + Up, Scale));
		}

		// And a piece in each corner where two of those walls meet at a right
		// angle. Neither of them covers it, because each spans only its own
		// cell's width, and the hole left is exactly a wall's thickness square.
		for (const FIntPoint& Corner : DungeonFloorCorners)
		{
			const bool bBothSidesAreRock =
				!Plan.IsFloor(Here + FIntPoint(Corner.X, 0))
				&& !Plan.IsFloor(Here + FIntPoint(0, Corner.Y));

			if (!bBothSidesAreRock)
			{
				continue;
			}

			const FVector Out(Corner.X * OutTo, Corner.Y * OutTo, 0.0f);
			Walls->AddInstance(FTransform(FRotator::ZeroRotator,
				Middle + Out + Up, FVector(ThickScale, ThickScale, TallScale)));
		}
	}

	// TELL THE NAVIGATION SYSTEM THE GEOMETRY CHANGED. It notices a component
	// being registered and a component moving; it does not notice instances
	// being added to one that is already registered and standing still. Taking
	// the stairs down rebuilds this actor in place, so without this the second
	// floor of a dungeon would be walked on the first floor's navigation mesh.
	FNavigationSystem::UpdateComponentData(*Ground);
	FNavigationSystem::UpdateComponentData(*Walls);

	return IsBuilt();
}

bool ACataclysmDungeonFloor::BlockCell(FIntPoint Cell)
{
	if (!Plan.IsFloor(Cell))
	{
		return false;
	}
	Plan.Cells[Plan.IndexOf(Cell)] = ECataclysmFloorCell::Solid;
	Blocked.Add(Cell);
	return true;
}

void ACataclysmDungeonFloor::UnblockCell(FIntPoint Cell)
{
	if (Blocked.Remove(Cell) > 0)
	{
		Plan.Carve(Cell);
	}
}

bool ACataclysmDungeonFloor::BuildHiddenChamber(FIntPoint Origin, int32 Side)
{
	ClearHiddenChamber();
	if (!IsBuilt() || !ChamberGround || !ChamberWalls || Side <= 0)
	{
		return false;
	}

	// OFF THE PLAN'S GRID, AND SO IS EVERY CELL TOUCHING IT, so no chamber wall stands in a cell the plan knows and no
	// question asked of the plan can answer for a chamber cell.
	for (int32 Y = -1; Y <= Side; ++Y)
	{
		for (int32 X = -1; X <= Side; ++X)
		{
			if (Plan.Contains(Origin + FIntPoint(X, Y)))
			{
				return false;
			}
		}
	}
	for (int32 Y = 0; Y < Side; ++Y)
	{
		for (int32 X = 0; X < Side; ++X)
		{
			ChamberCells.Add(Origin + FIntPoint(X, Y));
		}
	}

	// THE BLOCKS `Build` MAKES FOR A CELL, asking "is it another chamber cell" where `Build` asks "is it floor".
	const float CellSize = DungeonFloorCellSize();
	const float BlockScale = CellSize / DungeonFloorUnitCubeSizeCm;
	const float ThickScale = WallThicknessCm / DungeonFloorUnitCubeSizeCm;
	const float TallScale = WallHeightCm / DungeonFloorUnitCubeSizeCm;
	const FVector GroundScale(BlockScale, BlockScale, GroundThicknessCm / DungeonFloorUnitCubeSizeCm);
	const float OutTo = CellSize * 0.5f + WallThicknessCm * 0.5f;
	const FVector Up(0.0f, 0.0f, WallHeightCm * 0.5f);

	for (const FIntPoint& Here : ChamberCells)
	{
		const FVector Middle = WorldOfCell(Here) - GetActorLocation();

		ChamberGround->AddInstance(FTransform(FRotator::ZeroRotator,
			Middle - FVector(0.0f, 0.0f, GroundThicknessCm * 0.5f), GroundScale));

		for (const FIntPoint& Step : DungeonFloorSteps)
		{
			if (ChamberCells.Contains(Here + Step))
			{
				continue;
			}

			const FVector Out(Step.X * OutTo, Step.Y * OutTo, 0.0f);
			const FVector Scale = (Step.X != 0)
				? FVector(ThickScale, BlockScale, TallScale)
				: FVector(BlockScale, ThickScale, TallScale);

			ChamberWalls->AddInstance(FTransform(FRotator::ZeroRotator, Middle + Out + Up, Scale));
		}

		for (const FIntPoint& Corner : DungeonFloorCorners)
		{
			if (ChamberCells.Contains(Here + FIntPoint(Corner.X, 0))
				|| ChamberCells.Contains(Here + FIntPoint(0, Corner.Y)))
			{
				continue;
			}

			const FVector Out(Corner.X * OutTo, Corner.Y * OutTo, 0.0f);
			ChamberWalls->AddInstance(FTransform(FRotator::ZeroRotator,
				Middle + Out + Up, FVector(ThickScale, ThickScale, TallScale)));
		}
	}

	// AND THE NAVIGATION SYSTEM IS TOLD, as `Build` tells it, because instances added to a registered component are
	// not noticed.
	FNavigationSystem::UpdateComponentData(*ChamberGround);
	FNavigationSystem::UpdateComponentData(*ChamberWalls);
	return true;
}

void ACataclysmDungeonFloor::ClearHiddenChamber()
{
	ChamberCells.Reset();

	// NOTHING IS TOUCHED ON A FLOOR THAT HAD NONE, which is every floor but a few: no instance is cleared and the
	// navigation system is told nothing.
	if (HiddenChamberGroundBlockCount() <= 0 && HiddenChamberWallBlockCount() <= 0)
	{
		return;
	}
	if (ChamberGround)
	{
		ChamberGround->ClearInstances();
		FNavigationSystem::UpdateComponentData(*ChamberGround);
	}
	if (ChamberWalls)
	{
		ChamberWalls->ClearInstances();
		FNavigationSystem::UpdateComponentData(*ChamberWalls);
	}
}

int32 ACataclysmDungeonFloor::HiddenChamberGroundBlockCount() const
{
	return ChamberGround ? ChamberGround->GetInstanceCount() : 0;
}

int32 ACataclysmDungeonFloor::HiddenChamberWallBlockCount() const
{
	return ChamberWalls ? ChamberWalls->GetInstanceCount() : 0;
}

bool ACataclysmDungeonFloor::IsBuilt() const
{
	// A BOSS ROOM'S GROUND IS ITS ROUND FLOOR, which has no blocks. Issue #3037.
	return Plan.IsBuilt() && (IsRoundRoom() ? RoundRoomSectionCount() == 3 : GroundBlockCount() > 0);
}

int32 ACataclysmDungeonFloor::RoundRoomSectionCount() const
{
	return RoundRoom ? RoundRoom->GetNumSections() : 0;
}

void ACataclysmDungeonFloor::RoundRoomSection(int32 Section, TArray<FVector>& OutPositions,
											  TArray<FVector>& OutNormals, TArray<int32>& OutTriangles) const
{
	OutPositions.Reset();
	OutNormals.Reset();
	OutTriangles.Reset();
	const FProcMeshSection* Built = RoundRoom ? RoundRoom->GetProcMeshSection(Section) : nullptr;
	if (!Built)
	{
		return;
	}
	for (const FProcMeshVertex& Vertex : Built->ProcVertexBuffer)
	{
		OutPositions.Add(Vertex.Position);
		OutNormals.Add(Vertex.Normal);
	}
	for (const uint32 Index : Built->ProcIndexBuffer)
	{
		OutTriangles.Add(static_cast<int32>(Index));
	}
}

int32 ACataclysmDungeonFloor::GroundBlockCount() const
{
	return Ground ? Ground->GetInstanceCount() : 0;
}

int32 ACataclysmDungeonFloor::WallBlockCount() const
{
	return Walls ? Walls->GetInstanceCount() : 0;
}

FVector ACataclysmDungeonFloor::WorldOfCell(FIntPoint Cell) const
{
	const float Size = DungeonFloorCellSize();
	const float MiddleX = (Plan.Width - 1) * 0.5f;
	const float MiddleY = (Plan.Height - 1) * 0.5f;

	return GetActorLocation()
		+ FVector((Cell.X - MiddleX) * Size, (Cell.Y - MiddleY) * Size, 0.0f);
}

int32 ACataclysmDungeonFloor::RevealAround(FIntPoint Cell)
{
	const int32 Newly = UCataclysmFloorMap::RevealAround(Plan, Seen, Cell, UCataclysmFloorMap::RevealRadiusCells);
	if (Newly > 0)
	{
		++SeenChanges;
	}
	return Newly;
}

FVector2D ACataclysmDungeonFloor::CellPositionOfWorld(FVector World) const
{
	// `CellOfWorld` WITHOUT THE ROUNDING, and the same arithmetic, so the two cannot disagree about which cell.
	const float Size = DungeonFloorCellSize();
	if (Size <= 0.0f)
	{
		return FVector2D(-1.0, -1.0);
	}
	const FVector Offset = World - GetActorLocation();
	return FVector2D(Offset.X / Size + (Plan.Width - 1) * 0.5, Offset.Y / Size + (Plan.Height - 1) * 0.5);
}

FIntPoint ACataclysmDungeonFloor::CellOfWorld(FVector World) const
{
	const float Size = DungeonFloorCellSize();
	if (Size <= 0.0f)
	{
		return FIntPoint(-1, -1);
	}

	const FVector Offset = World - GetActorLocation();
	const float MiddleX = (Plan.Width - 1) * 0.5f;
	const float MiddleY = (Plan.Height - 1) * 0.5f;

	return FIntPoint(FMath::RoundToInt(Offset.X / Size + MiddleX),
					 FMath::RoundToInt(Offset.Y / Size + MiddleY));
}

FVector ACataclysmDungeonFloor::NextCellTowardTheExit(const FVector& From) const
{
	const FIntPoint Here = CellOfWorld(From);
	if (!Plan.IsFloor(Here) || Here == Plan.Exit)
	{
		return ExitWorld();
	}
	const TArray<int32> Distances = CataclysmFloorDistancesFrom(Plan, Plan.Exit);
	const int32 HereIndex = Plan.IndexOf(Here);
	if (!Distances.IsValidIndex(HereIndex) || Distances[HereIndex] < 0)
	{
		return ExitWorld();
	}
	const FIntPoint Steps[4] = {FIntPoint(1, 0), FIntPoint(-1, 0), FIntPoint(0, 1), FIntPoint(0, -1)};
	for (const FIntPoint& Step : Steps)
	{
		const FIntPoint Next = Here + Step;
		const int32 Index = Plan.IndexOf(Next);
		if (Plan.IsFloor(Next) && Distances.IsValidIndex(Index) && Distances[Index] >= 0
			&& Distances[Index] < Distances[HereIndex])
		{
			return WorldOfCell(Next);
		}
	}
	return ExitWorld();
}

FVector ACataclysmDungeonFloor::Extent() const
{
	const float Size = DungeonFloorCellSize();

	// X and Y: half the floor's width in centimetres. The outermost cell's block
	// reaches half a cell past that cell's middle, which is why this is the cell
	// count times the cell size rather than one less.
	//
	// Z IS THE WALL HEIGHT AND NOT HALF THE GEOMETRY'S SPAN, deliberately. The
	// geometry runs from the bottom of a ground block at -40 cm to the top of a
	// wall block at +400 cm, and that span is not centred on the actor. A true
	// half-extent of 220 cm about the actor's own height would cover -220 to
	// +220 and clip the top of every wall. Taking the wall height covers -400 to
	// +400, which contains all of it with room under the floor to spare.
	return FVector(Plan.Width * Size * 0.5f,
				   Plan.Height * Size * 0.5f,
				   WallHeightCm);
}
