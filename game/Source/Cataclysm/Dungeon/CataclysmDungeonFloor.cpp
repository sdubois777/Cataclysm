// Copyright Stephen Dubois. All Rights Reserved.

#include "Dungeon/CataclysmDungeonFloor.h"

#include "AbilitySystem/CataclysmEffectPlacement.h"
#include "AbilitySystem/CataclysmParticleEffect.h"
#include "AbilitySystem/CataclysmTelegraphMarker.h"
#include "AI/NavigationSystemBase.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Particles/ParticleSystemComponent.h"
#include "TimerManager.h"
#include "UObject/SoftObjectPath.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Dungeon/CataclysmArenaGate.h"
#include "Dungeon/CataclysmArenaStands.h"
#include "Dungeon/CataclysmBreakablePillar.h"
#include "Dungeon/CataclysmFloorGenerator.h"
#include "Dungeon/CataclysmNexusSeal.h"
#include "Dungeon/CataclysmRoundMesh.h"
#include "Dungeon/CataclysmOpenGround.h"
#include "Interface/CataclysmFloorMap.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "ProceduralMeshComponent.h"
#include "UObject/ConstructorHelpers.h"

const TCHAR* ACataclysmDungeonFloor::BlockMeshPath = TEXT("/Engine/BasicShapes/Cube.Cube");
const TCHAR* ACataclysmDungeonFloor::GroundStonePath = TEXT("/Game/Models/Dungeon/M_Dungeon_Floor.M_Dungeon_Floor");
const TCHAR* ACataclysmDungeonFloor::WallStonePath = TEXT("/Game/Models/Dungeon/M_Dungeon_Wall.M_Dungeon_Wall");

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

	// THE COLOSSEUM'S MARKS LIE UNDER WHATEVER IS DRAWN ON THE FLOOR (2026-12-30): see `FloorMarksStayUnderCm`.
	static_assert(ACataclysmDungeonFloor::ColosseumCentreStoneHeightCm < CataclysmEffectPlacement::FloorMarksStayUnderCm,
				  "The centre stone's top must lie under every drawing on the floor, or the two flicker.");
	static_assert(ACataclysmDungeonFloor::ColosseumPathHeightCm < ACataclysmDungeonFloor::ColosseumCentreStoneHeightCm,
				  "The paths must lie under the centre stone's top.");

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

	// THE GRAVEYARD'S SIZE AGAINST ITS PLAN'S, on each axis. Three figures held together: the furthest walkable cell
	// centre is at least 2 m inside the wall, the next cell out would not be (so the reach is the LAST cell the rule
	// allows), and the outside of the wall is inside the floor's stated extent.
	constexpr float GraveyardCell = FCataclysmFloorGenerator::CellSizeCm;
	static_assert(FCataclysmFloorGenerator::CataclysmGraveyardReachCellsX * GraveyardCell + 200.0f
					  <= ACataclysmDungeonFloor::GraveyardInnerHalfLengthCm
				  && (FCataclysmFloorGenerator::CataclysmGraveyardReachCellsX + 1) * GraveyardCell + 200.0f
					  > ACataclysmDungeonFloor::GraveyardInnerHalfLengthCm,
				  "the graveyard's walkable cells along X must be every cell centre at least 2 m inside the wall");
	static_assert(FCataclysmFloorGenerator::CataclysmGraveyardReachCellsY * GraveyardCell + 200.0f
					  <= ACataclysmDungeonFloor::GraveyardInnerHalfWidthCm
				  && (FCataclysmFloorGenerator::CataclysmGraveyardReachCellsY + 1) * GraveyardCell + 200.0f
					  > ACataclysmDungeonFloor::GraveyardInnerHalfWidthCm,
				  "the graveyard's walkable cells along Y must be every cell centre at least 2 m inside the wall");
	static_assert(ACataclysmDungeonFloor::GraveyardInnerHalfLengthCm + ACataclysmDungeonFloor::WallThicknessCm
					  <= FCataclysmFloorGenerator::CataclysmGraveyardWidth * GraveyardCell * 0.5f
				  && ACataclysmDungeonFloor::GraveyardInnerHalfWidthCm + ACataclysmDungeonFloor::WallThicknessCm
					  <= FCataclysmFloorGenerator::CataclysmGraveyardHeight * GraveyardCell * 0.5f,
				  "the graveyard's wall must be inside the floor's extent");
	static_assert(FCataclysmFloorGenerator::CataclysmGraveyardReachCellsX * GraveyardCell + GraveyardCell * 0.5f
					  <= ACataclysmDungeonFloor::GraveyardInnerHalfLengthCm
						  - ACataclysmDungeonFloor::GraveyardMausoleumDepthCm,
				  "the graveyard's mausoleum must cover no walkable cell");

	// THE COLOSSEUM'S SIZE AGAINST ITS PLAN'S, on each axis: the walkable ellipse is the wall's inner face less 2 m, the
	// reach is the last cell whose centre is inside that ellipse on the axis, the outside of the wall is inside the
	// floor's stated extent, and the centre stone lies inside the walkable ellipse.
	constexpr float ColosseumCell = FCataclysmFloorGenerator::CellSizeCm;
	static_assert(FCataclysmFloorGenerator::CataclysmColosseumWalkHalfLengthCm + 200.0f
						  == ACataclysmDungeonFloor::ColosseumInnerHalfLengthCm
					  && FCataclysmFloorGenerator::CataclysmColosseumWalkHalfWidthCm + 200.0f
						  == ACataclysmDungeonFloor::ColosseumInnerHalfWidthCm,
				  "the colosseum's walkable ellipse must be its wall's inner face less 2 m on each axis");
	static_assert(FCataclysmFloorGenerator::CataclysmColosseumReachCellsX * ColosseumCell
						  <= FCataclysmFloorGenerator::CataclysmColosseumWalkHalfLengthCm
					  && (FCataclysmFloorGenerator::CataclysmColosseumReachCellsX + 1) * ColosseumCell
						  > FCataclysmFloorGenerator::CataclysmColosseumWalkHalfLengthCm,
				  "the colosseum's reach along X must be the last cell centre inside the walkable ellipse");
	static_assert(FCataclysmFloorGenerator::CataclysmColosseumReachCellsY * ColosseumCell
						  <= FCataclysmFloorGenerator::CataclysmColosseumWalkHalfWidthCm
					  && (FCataclysmFloorGenerator::CataclysmColosseumReachCellsY + 1) * ColosseumCell
						  > FCataclysmFloorGenerator::CataclysmColosseumWalkHalfWidthCm,
				  "the colosseum's reach along Y must be the last cell centre inside the walkable ellipse");
	static_assert(ACataclysmDungeonFloor::ColosseumInnerHalfLengthCm + ACataclysmDungeonFloor::WallThicknessCm
						  <= FCataclysmFloorGenerator::CataclysmColosseumWidth * ColosseumCell * 0.5f
					  && ACataclysmDungeonFloor::ColosseumInnerHalfWidthCm + ACataclysmDungeonFloor::WallThicknessCm
						  <= FCataclysmFloorGenerator::CataclysmColosseumHeight * ColosseumCell * 0.5f,
				  "the colosseum's wall must be inside the floor's extent");
	static_assert(ACataclysmDungeonFloor::ColosseumCentreStoneRadiusCm
					  < FCataclysmFloorGenerator::CataclysmColosseumWalkHalfWidthCm,
				  "the colosseum's centre stone must lie inside its walkable ellipse");

	// THE NEXUS ROOM'S SIZE AGAINST ITS PLAN'S: the furthest walkable cell centre is at least 2 m inside the wall, the
	// next one out would not be, the outside of the wall is inside the floor's stated extent, and a seal's rim is inside
	// the wall and beyond the rings that are drawn round the middle.
	constexpr float NexusRoomCell = FCataclysmFloorGenerator::CellSizeCm;
	static_assert(FCataclysmFloorGenerator::CataclysmNexusRoomRadiusCells * NexusRoomCell + 200.0f
						  <= ACataclysmDungeonFloor::NexusRoomWallRadiusCm
					  && (FCataclysmFloorGenerator::CataclysmNexusRoomRadiusCells + 1) * NexusRoomCell + 200.0f
						  > ACataclysmDungeonFloor::NexusRoomWallRadiusCm,
				  "the Nexus room's walkable cells must be every cell centre at least 2 m inside the wall");
	static_assert(ACataclysmDungeonFloor::NexusRoomWallRadiusCm + ACataclysmDungeonFloor::WallThicknessCm
					  <= FCataclysmFloorGenerator::CataclysmNexusRoomSide * NexusRoomCell * 0.5f,
				  "the Nexus room's wall must be inside the floor's extent");
	static_assert(ACataclysmDungeonFloor::NexusSealFromMiddleCm + ACataclysmNexusSeal::RadiusCm
						  < ACataclysmDungeonFloor::NexusRoomWallRadiusCm
					  && ACataclysmDungeonFloor::NexusSealFromMiddleCm - ACataclysmNexusSeal::RadiusCm
						  > ACataclysmDungeonFloor::NexusOuterRingRadiusCm,
				  "a seal must lie inside the Nexus room's wall and outside the rings round its middle");
}

const TCHAR* const ACataclysmDungeonFloor::GraveyardFrontPath =
	TEXT("/Game/HallowedDepths/Meshes/Modules/SM_Door_Open_Crypt_Var_01.SM_Door_Open_Crypt_Var_01");
const TCHAR* const ACataclysmDungeonFloor::GraveyardStepsPath =
	TEXT("/Game/MysticDungeon/Meshes/Stairs/SM_Stairs_Short_A_300.SM_Stairs_Short_A_300");
const TCHAR* const ACataclysmDungeonFloor::GraveyardBierPath =
	TEXT("/Game/ParagonSevarog/Characters/Maps/BackGroundAssets/SM_AssetPlatform.SM_AssetPlatform");
const TCHAR* const ACataclysmDungeonFloor::GraveyardDoorwayGlowPath =
	TEXT("/Game/RPGEnvironmentVFX/VFX/Niagara/NS_MagicalGlowRays.NS_MagicalGlowRays");

const TCHAR* const ACataclysmDungeonFloor::NexusFloorColourHex = TEXT("06040A");
const TCHAR* const ACataclysmDungeonFloor::NexusWallColourHex = TEXT("140A20");
const TCHAR* const ACataclysmDungeonFloor::NexusLineColourHex = TEXT("B978F5");

namespace
{
	/**
	 * Puts `Mesh` in `Into`, turned `YawDegrees` and scaled `Scale`, so that its bounds' box, as turned and scaled, has
	 * its foot at `Foot.Z`, its middle across Y at `Foot.Y`, and its side towards minus X at `Foot.X` when `bByFront`, or
	 * its middle across X there otherwise. NAMED FOR THIS FILE: an anonymous namespace is shared in a unity build.
	 */
	void CataclysmFloorPlaceDressing(UStaticMeshComponent& Into, UStaticMesh& Mesh, const FVector& Foot,
									 float YawDegrees, const FVector& Scale, bool bByFront)
	{
		const FRotator Turn(0.0f, YawDegrees, 0.0f);
		const FBox Box = Mesh.GetBoundingBox().TransformBy(FTransform(Turn, FVector::ZeroVector, Scale));
		const double AtX = bByFront ? Box.Min.X : Box.GetCenter().X;
		Into.SetStaticMesh(&Mesh);
		Into.SetRelativeRotation(Turn);
		Into.SetRelativeScale3D(Scale);
		Into.SetRelativeLocation(FVector(Foot.X - AtX, Foot.Y - Box.GetCenter().Y, Foot.Z - Box.Min.Z));
		Into.SetVisibility(true);
	}
}

ACataclysmDungeonFloor::ACataclysmDungeonFloor()
{
	// NOTHING TO TICK. The floor is built once and does not change until the
	// player takes the stairs, at which point it is built again.
	PrimaryActorTick.bCanEverTick = false;

	USceneComponent* Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);

	// THE GRAVEYARD'S DRESSING: drawn, never collided with nor seen by the navigation system, and hidden until a
	// graveyard is built.
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cylinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	if (Cylinder.Succeeded())
	{
		BierFallbackMesh = Cylinder.Object;
	}
	for (TObjectPtr<UStaticMeshComponent>* Piece : {&GraveyardFront, &GraveyardSteps, &GraveyardBier})
	{
		const TCHAR* Name = Piece == &GraveyardFront ? TEXT("GraveyardFront")
							: Piece == &GraveyardSteps ? TEXT("GraveyardSteps") : TEXT("GraveyardBier");
		*Piece = CreateDefaultSubobject<UStaticMeshComponent>(Name);
		(*Piece)->SetupAttachment(Root);
		(*Piece)->SetMobility(EComponentMobility::Movable);
		(*Piece)->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		(*Piece)->SetGenerateOverlapEvents(false);
		(*Piece)->SetCanEverAffectNavigation(false);
		(*Piece)->SetVisibility(false);
	}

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

	// OUR OWN STONE ON ALL FOUR. The round rooms, the pillars, the gates and the stands ask these components for their material, so they
	// wear it too.
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> GroundStone(GroundStonePath);
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> WallStone(WallStonePath);
	if (GroundStone.Succeeded() && WallStone.Succeeded())
	{
		Ground->SetMaterial(0, GroundStone.Object);
		ChamberGround->SetMaterial(0, GroundStone.Object);
		Walls->SetMaterial(0, WallStone.Object);
		ChamberWalls->SetMaterial(0, WallStone.Object);
	}

	for (int32 Kind = 0; Kind < WallTopKinds; ++Kind)
	{
		UInstancedStaticMeshComponent* Tops = CreateDefaultSubobject<UInstancedStaticMeshComponent>(*FString::Printf(TEXT("WallTops%d"), Kind));
		Tops->SetupAttachment(Root);
		Tops->SetMobility(EComponentMobility::Movable);
		Tops->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Tops->SetGenerateOverlapEvents(false);
		Tops->SetCanEverAffectNavigation(false);
		// THE BLOCK UNDER A PIECE CASTS THE WALL'S SHADOW and throws back its light. Shadows of the pieces' own cost 0.13 to 0.27 ms of the
		// graphics card in each view and were hardly seen (2026-12-23).
		Tops->SetCastShadow(false);
		Tops->bAffectDynamicIndirectLighting = false;
		Tops->bAffectDistanceFieldLighting = false;
		const ConstructorHelpers::FObjectFinder<UStaticMesh> Model(*WallTopPath(Kind));
		if (Model.Succeeded())
		{
			Tops->SetStaticMesh(Model.Object);
		}
		WallTops.Add(Tops);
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
	// FILLED UNDERNEATH FOR THE NAVIGATION MESH. The wall ring is a hollow shell with no bottom face, standing on the
	// round floor, so without this Recast finds the floor inside it with 4 m of open space above it and builds
	// walkable islands inside the wall. This rasterises every triangle as a column down to the bottom of the navigation
	// heightfield (RC_PROJECT_TO_BOTTOM), so the wall is solid to the navigation system. The floor's top stays
	// walkable: only what lies below it is filled. The pillars, actors of their own since P4 of the Psyker's fight, are
	// taken off the mesh by their own navigation modifiers (`ACataclysmBreakablePillar`).
	RoundRoom->bFillCollisionUnderneathForNavmesh = true;
	// THE NEXUS ROOM'S LINES ARE DRAWN BEFORE THE ATTACKS' MARKERS, which are translucent as they are. Nothing else drawn
	// by this component is translucent, so nothing else is sorted by it.
	RoundRoom->SetTranslucentSortPriority(ACataclysmNexusSeal::DrawnBeforeMarkers);

	static ConstructorHelpers::FObjectFinder<UMaterialInterface> Stone(
		TEXT("/Game/Effects/M_WarlordStone.M_WarlordStone"));
	if (Stone.Succeeded())
	{
		NexusStone = Stone.Object;
	}
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> Marker(
		TEXT("/Game/Effects/M_TelegraphMarker.M_TelegraphMarker"));
	if (Marker.Succeeded())
	{
		NexusLinePaint = Marker.Object;
	}
}

int32 ACataclysmDungeonFloor::WallPiecesFor(const FCataclysmFloorPlan& InPlan)
{
	// A BOSS ROOM'S WALL AND PILLARS ARE ROUND AND ARE NOT BUILT FROM PIECES. Issue #3037.
	if (InPlan.Layout == ECataclysmFloorLayout::CataclysmBossRoom)
	{
		return 0;
	}
	// NOR ARE THE COLOSSEUM'S OVAL WALL AND CENTRE STONE, NOR THE NEXUS ROOM'S WALL.
	if (InPlan.Layout == ECataclysmFloorLayout::CataclysmColosseum
		|| InPlan.Layout == ECataclysmFloorLayout::CataclysmNexusRoom)
	{
		return 0;
	}
	// NOR HAS A TOWN OR A WAR FIELD: the pieces are its unseen edge.
	if (InPlan.HasOpenEdge())
	{
		return 0;
	}
	// THE GRAVEYARD'S ARE ITS FOUR WALLS AND ITS MAUSOLEUM, each one block at its exact size.
	if (InPlan.Layout == ECataclysmFloorLayout::CataclysmGraveyard)
	{
		return GraveyardWallBlocks;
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

bool ACataclysmDungeonFloor::IsGroundThatStays(const UPrimitiveComponent* Piece) const
{
	return Piece && (Piece == Ground.Get() || Piece == RoundRoom.Get());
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
	ClearTheWallTops();

	// THE LAST FLOOR'S ROUND ROOM GOES TOO, and the navigation system is told, so a floor built after a boss room is
	// not walked on the boss room's navigation mesh. Issue #3037. Its pillars with it, the colosseum's gates and stands,
	// and the Nexus room's seals.
	if (RoundRoom && RoundRoom->GetNumSections() > 0)
	{
		RoundRoom->ClearAllMeshSections();
		FNavigationSystem::UpdateComponentData(*RoundRoom);
	}
	DestroyRoundRoomPillars();
	DestroyColosseumGates();
	DestroyColosseumStands();
	DestroyNexusSeals();
	HideTheGraveyardDressing();
	// AND A TOWN'S OR A WAR FIELD'S PIECES. When a floor with an open edge follows, `Raise` below keeps or replaces them.
	if (PastTheGround && !HasOpenEdge())
	{
		PastTheGround->Destroy();
		PastTheGround = nullptr;
	}
	if (Ground)
	{
		// SUCH A FLOOR DRAWS ITS OWN GROUND over these blocks, which stay what is stood on.
		Ground->SetVisibility(!HasOpenEdge());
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
	// face. Each pillar stands on the middle of its cell, as wide as the cell and as tall as a wall, and is an actor of
	// its own that can break (P4 of the Psyker's fight).
	if (IsRoundRoom())
	{
		if (!RoundRoom)
		{
			return false;
		}

		const double Outer = RoundRoomWallRadiusCm + WallThicknessCm;
		FCataclysmRoundMesh Disc;
		CataclysmRoundMesh::AddCylinder(Disc, FVector::ZeroVector, Outer, -GroundThicknessCm, 0.0, RoundRoomSides,
										/*bUnderside=*/true);
		const FCataclysmRoundMesh Ring =
			CataclysmRoundMesh::Ring(RoundRoomWallRadiusCm, Outer, 0.0, WallHeightCm, RoundRoomSides);
		const TArray<FColor> NoColours;
		const TArray<FProcMeshTangent> NoTangents;
		RoundRoom->CreateMeshSection(RoundRoomFloorSection, Disc.Positions, Disc.Triangles, Disc.Normals, Disc.UVs,
									 NoColours, NoTangents, /*bCreateCollision=*/true);
		RoundRoom->CreateMeshSection(RoundRoomWallSection, Ring.Positions, Ring.Triangles, Ring.Normals, Ring.UVs,
									 NoColours, NoTangents, /*bCreateCollision=*/true);

		// THE CUBES' OWN MATERIALS, read from the two components that draw them, so the round room is drawn as the
		// rest of the dungeon is: the floor as the ground, the wall and the pillars as the walls.
		RoundRoom->SetMaterial(RoundRoomFloorSection, Ground->GetMaterial(0));
		RoundRoom->SetMaterial(RoundRoomWallSection, Walls->GetMaterial(0));

		// THE PILLARS, one actor each on the plan's pillar spots, which the generator made Solid.
		for (const FIntPoint& Spot : Plan.PillarSpots)
		{
			if (ACataclysmBreakablePillar* Pillar =
					ACataclysmBreakablePillar::Raise(GetWorld(), *this, Spot, Walls->GetMaterial(0)))
			{
				RoundRoomPillars.Add(Pillar);
			}
		}

		FNavigationSystem::UpdateComponentData(*Ground);
		FNavigationSystem::UpdateComponentData(*Walls);
		FNavigationSystem::UpdateComponentData(*RoundRoom);
		return IsBuilt();
	}

	// THE WAR CATACLYSM'S COLOSSEUM IS ONE OVAL FLOOR, ONE OVAL WALL, A CENTRE STONE AND TWO PATHS, four sections of
	// `RoundRoom`, its four gates, and no block (`docs/Proposal_War_Cataclysm_Boss.md`, slices W1, W2 and W3). The
	// floor's top is at the actor's height and it reaches under the wall to the wall's outer face. The wall's inner face
	// is the true ellipse of 24 m by 18 m and the wall is 2 m thick square to it everywhere. The centre stone lies on the
	// plan's centre cell, where the boss and the stairs stand, and is made with no collision: it is a mark on the floor
	// and nothing more, as the paths are.
	if (IsColosseum())
	{
		if (!RoundRoom)
		{
			return false;
		}

		FCataclysmRoundMesh Oval;
		CataclysmRoundMesh::AddOval(Oval, FVector::ZeroVector, ColosseumInnerHalfLengthCm, ColosseumInnerHalfWidthCm,
									WallThicknessCm, -GroundThicknessCm, 0.0, ColosseumSides, /*bUnderside=*/true);
		const FCataclysmRoundMesh Ring = CataclysmRoundMesh::OvalRing(
			ColosseumInnerHalfLengthCm, ColosseumInnerHalfWidthCm, WallThicknessCm, 0.0, WallHeightCm, ColosseumSides);
		FCataclysmRoundMesh Stone;
		CataclysmRoundMesh::AddCylinder(Stone, WorldOfCell(Plan.Exit) - GetActorLocation(), ColosseumCentreStoneRadiusCm,
										0.0, ColosseumCentreStoneHeightCm, ColosseumSides, /*bUnderside=*/false);
		const TArray<FColor> NoColours;
		const TArray<FProcMeshTangent> NoTangents;
		RoundRoom->CreateMeshSection(ColosseumFloorSection, Oval.Positions, Oval.Triangles, Oval.Normals, Oval.UVs,
									 NoColours, NoTangents, /*bCreateCollision=*/true);
		RoundRoom->CreateMeshSection(ColosseumWallSection, Ring.Positions, Ring.Triangles, Ring.Normals, Ring.UVs,
									 NoColours, NoTangents, /*bCreateCollision=*/true);
		RoundRoom->CreateMeshSection(ColosseumCentreStoneSection, Stone.Positions, Stone.Triangles, Stone.Normals,
									 Stone.UVs, NoColours, NoTangents, /*bCreateCollision=*/false);

		// THE TWO PATHS (slice W3), gate to gate along each axis to the wall's inner face, crossing under the centre
		// stone, with no collision. Each is centred on the floor actor, where the centre cell's centre is.
		FCataclysmRoundMesh Paths;
		const double PathHalfTall = ColosseumPathHeightCm * 0.5;
		CataclysmRoundMesh::AddBox(Paths, FVector(0.0, 0.0, PathHalfTall),
								   FVector(ColosseumInnerHalfLengthCm, ColosseumPathHalfWidthCm, PathHalfTall));
		CataclysmRoundMesh::AddBox(Paths, FVector(0.0, 0.0, PathHalfTall),
								   FVector(ColosseumPathHalfWidthCm, ColosseumInnerHalfWidthCm, PathHalfTall));
		RoundRoom->CreateMeshSection(ColosseumPathsSection, Paths.Positions, Paths.Triangles, Paths.Normals, Paths.UVs,
									 NoColours, NoTangents, /*bCreateCollision=*/false);

		// THE CUBES' OWN MATERIALS, as the round room's: the floor as the ground, the wall as the walls, and the centre
		// stone in the walls' stone, so it reads as a stone laid on the arena's ground. A judgement of this branch.
		RoundRoom->SetMaterial(ColosseumFloorSection, Ground->GetMaterial(0));
		RoundRoom->SetMaterial(ColosseumWallSection, Walls->GetMaterial(0));
		RoundRoom->SetMaterial(ColosseumCentreStoneSection, Walls->GetMaterial(0));
		RoundRoom->SetMaterial(ColosseumPathsSection, Walls->GetMaterial(0));

		// THE FOUR GATES (slice W3), each an actor of its own on the wall's inner face, as the round room's pillars are.
		for (const ECataclysmArenaGate Which : {ECataclysmArenaGate::East, ECataclysmArenaGate::West,
												ECataclysmArenaGate::North, ECataclysmArenaGate::South})
		{
			if (ACataclysmArenaGate* Gate = ACataclysmArenaGate::Raise(GetWorld(), *this, Which, Walls->GetMaterial(0)))
			{
				ColosseumGates.Add(Gate);
			}
		}

		// THE FOUR SECTIONS OF STANDS (slice L2), outside the wall, one over each quarter, in the walls' material.
		for (const ECataclysmArenaQuarter Over : {ECataclysmArenaQuarter::EastNorth, ECataclysmArenaQuarter::EastSouth,
												  ECataclysmArenaQuarter::WestNorth, ECataclysmArenaQuarter::WestSouth})
		{
			if (ACataclysmArenaStands* Section = ACataclysmArenaStands::Raise(GetWorld(), *this, Over, Walls->GetMaterial(0)))
			{
				ColosseumStands.Add(Section);
			}
		}

		FNavigationSystem::UpdateComponentData(*Ground);
		FNavigationSystem::UpdateComponentData(*Walls);
		FNavigationSystem::UpdateComponentData(*RoundRoom);
		return IsBuilt();
	}

	// THE VOID CATACLYSM'S NEXUS ROOM IS A ROUND BLACK FLOOR, A ROUND BLACK WALL, THE LINES ON THE FLOOR AND FIVE SEALS.
	if (IsNexusRoom())
	{
		return BuildTheNexusRoom();
	}

	// THE DEATH CATACLYSM'S GRAVEYARD IS ONE GROUND BLOCK, FOUR WALLS AND A MAUSOLEUM, each a cube scaled to its exact
	// size (`docs/Proposal_Death_Cataclysm_Boss.md`). The ground's top is at the actor's height and it reaches under the
	// wall to the wall's outer faces, 44 m by 34 m. The walls at plus and minus X span the whole outer width, corners
	// included; the walls at plus and minus Y fill between them. The mausoleum stands against the wall at plus X.
	if (IsGraveyard())
	{
		const double Unit = DungeonFloorUnitCubeSizeCm;
		const double HalfLength = GraveyardInnerHalfLengthCm;
		const double HalfWidth = GraveyardInnerHalfWidthCm;
		const double Thick = WallThicknessCm;
		const auto Block = [Unit](UInstancedStaticMeshComponent& Into, const FVector& Centre, const FVector& Size)
		{
			Into.AddInstance(FTransform(FRotator::ZeroRotator, Centre, Size / Unit));
		};
		const double UpToTheMiddle = WallHeightCm * 0.5;
		Block(*Ground, FVector(0.0, 0.0, -GroundThicknessCm * 0.5),
			  FVector(2.0 * (HalfLength + Thick), 2.0 * (HalfWidth + Thick), GroundThicknessCm));
		for (const double Side : {-1.0, 1.0})
		{
			Block(*Walls, FVector(Side * (HalfLength + Thick * 0.5), 0.0, UpToTheMiddle),
				  FVector(Thick, 2.0 * (HalfWidth + Thick), WallHeightCm));
			Block(*Walls, FVector(0.0, Side * (HalfWidth + Thick * 0.5), UpToTheMiddle),
				  FVector(2.0 * HalfLength, Thick, WallHeightCm));
		}
		Block(*Walls, FVector(HalfLength - GraveyardMausoleumDepthCm * 0.5, 0.0, UpToTheMiddle),
			  FVector(GraveyardMausoleumDepthCm, 2.0 * GraveyardMausoleumHalfWidthCm, WallHeightCm));
		DressTheGraveyard();
		LayTheWallTops();

		FNavigationSystem::UpdateComponentData(*Ground);
		FNavigationSystem::UpdateComponentData(*Walls);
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

	// AT AN OPEN EDGE STANDS NO WALL but the same pieces unseen, which stop bodies and let shots pass.
	UInstancedStaticMeshComponent* Sides = Walls;
	if (HasOpenEdge())
	{
		PastTheGround = ACataclysmOpenGround::Raise(GetWorld(), *this, PastTheGround);
		if (!PastTheGround)
		{
			return false;
		}
		Sides = PastTheGround->Edge;
	}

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

			Sides->AddInstance(FTransform(FRotator::ZeroRotator,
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
			Sides->AddInstance(FTransform(FRotator::ZeroRotator,
				Middle + Out + Up, FVector(ThickScale, ThickScale, TallScale)));
		}
	}

	LayTheWallTops();
	if (PastTheGround)
	{
		// THE PLAIN CUBE'S MATERIAL AND NOT OUR STONE: the greys of a town or a field are a colour given to it.
		PastTheGround->Fill(*this, Ground->GetStaticMesh() ? Ground->GetStaticMesh()->GetMaterial(0) : nullptr);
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

bool ACataclysmDungeonFloor::BuildTheNexusRoom()
{
	if (!RoundRoom)
	{
		return false;
	}

	// THE FLOOR AND THE WALL, as the round boss room's are: the floor's top at the actor's height, reaching under the wall
	// to its outer face.
	const double Outer = NexusRoomWallRadiusCm + WallThicknessCm;
	FCataclysmRoundMesh Disc;
	CataclysmRoundMesh::AddCylinder(Disc, FVector::ZeroVector, Outer, -GroundThicknessCm, 0.0, NexusRoomSides,
									/*bUnderside=*/true);
	const FCataclysmRoundMesh Ring =
		CataclysmRoundMesh::Ring(NexusRoomWallRadiusCm, Outer, 0.0, WallHeightCm, NexusRoomSides);

	// THE LINES: the two rings round the middle, the one at the wall's foot, and for each seal the arc to the next one and
	// the straight line to it from the middle, each stopping at a seal's rim.
	FCataclysmRoundMesh Lines;
	const double Half = NexusLineWidthCm * 0.5;
	const double Lift = NexusLineHeightCm;
	for (const double Radius : {NexusInnerRingRadiusCm, NexusOuterRingRadiusCm})
	{
		CataclysmRoundMesh::AddFlatArc(Lines, Radius - Half, Radius + Half, 0.0, 360.0, Lift, NexusRoomSides);
	}
	CataclysmRoundMesh::AddFlatArc(Lines, NexusRoomWallRadiusCm - NexusLineWidthCm, NexusRoomWallRadiusCm, 0.0, 360.0,
								   Lift, NexusRoomSides);
	const double SealHalfTurn =
		FMath::RadiansToDegrees(2.0 * FMath::Asin(ACataclysmNexusSeal::RadiusCm / (2.0 * NexusSealFromMiddleCm)));
	for (int32 Which = 0; Which < NexusSealCount; ++Which)
	{
		CataclysmRoundMesh::AddFlatArc(Lines, NexusSealFromMiddleCm - Half, NexusSealFromMiddleCm + Half,
									   NexusSealBearingDegrees(Which) + SealHalfTurn,
									   NexusSealBearingDegrees(Which + 1) - SealHalfTurn, Lift,
									   NexusRoomSides / NexusSealCount);
		const FVector ToTheSeal = NexusSealMiddle(Which) - GetActorLocation();
		CataclysmRoundMesh::AddFlatLine(Lines, FVector::ZeroVector,
										ToTheSeal.GetSafeNormal2D() * (NexusSealFromMiddleCm - ACataclysmNexusSeal::RadiusCm),
										NexusLineWidthCm, Lift);
	}

	const TArray<FColor> NoColours;
	const TArray<FProcMeshTangent> NoTangents;
	RoundRoom->CreateMeshSection(NexusFloorSection, Disc.Positions, Disc.Triangles, Disc.Normals, Disc.UVs, NoColours,
								 NoTangents, /*bCreateCollision=*/true);
	RoundRoom->CreateMeshSection(NexusWallSection, Ring.Positions, Ring.Triangles, Ring.Normals, Ring.UVs, NoColours,
								 NoTangents, /*bCreateCollision=*/true);
	RoundRoom->CreateMeshSection(NexusLinesSection, Lines.Positions, Lines.Triangles, Lines.Normals, Lines.UVs, NoColours,
								 NoTangents, /*bCreateCollision=*/false);

	// BLACK, IN COLOURS OF ITS OWN rather than the cubes' materials the other rooms are drawn with.
	const auto InStone = [this](int32 Section, const TCHAR* ColourHex)
	{
		if (UMaterialInstanceDynamic* Made = NexusStone ? UMaterialInstanceDynamic::Create(NexusStone, this) : nullptr)
		{
			Made->SetVectorParameterValue(TEXT("Color"), FLinearColor(FColor::FromHex(ColourHex)));
			RoundRoom->SetMaterial(Section, Made);
		}
	};
	InStone(NexusFloorSection, NexusFloorColourHex);
	InStone(NexusWallSection, NexusWallColourHex);
	if (UMaterialInstanceDynamic* Dim = NexusLinePaint ? UMaterialInstanceDynamic::Create(NexusLinePaint, this) : nullptr)
	{
		Dim->SetVectorParameterValue(TEXT("Colour"), FLinearColor(FColor::FromHex(NexusLineColourHex)));
		Dim->SetScalarParameterValue(TEXT("Opacity"), NexusLineOpacity);
		// DRAWN WHOLE, or the material's band test draws them transparent once the world clock runs.
		ACataclysmTelegraphMarker::DrawWhole(Dim);
		RoundRoom->SetMaterial(NexusLinesSection, Dim);
	}

	for (int32 Which = 0; Which < NexusSealCount; ++Which)
	{
		if (ACataclysmNexusSeal* Seal = ACataclysmNexusSeal::Raise(GetWorld(), *this, Which))
		{
			NexusSeals.Add(Seal);
		}
	}

	FNavigationSystem::UpdateComponentData(*Ground);
	FNavigationSystem::UpdateComponentData(*Walls);
	FNavigationSystem::UpdateComponentData(*RoundRoom);
	return IsBuilt();
}

FVector ACataclysmDungeonFloor::NexusSealMiddle(int32 Which) const
{
	const double Bearing = FMath::DegreesToRadians(NexusSealBearingDegrees(Which));
	return GetActorLocation()
		+ FVector(FMath::Cos(Bearing), FMath::Sin(Bearing), 0.0) * static_cast<double>(NexusSealFromMiddleCm);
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

bool ACataclysmDungeonFloor::OpenPillarCell(FIntPoint Cell)
{
	if (!Plan.PillarSpots.Contains(Cell) || !Plan.Contains(Cell) || Plan.IsFloor(Cell))
	{
		return false;
	}
	Plan.Carve(Cell);
	return true;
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

	LayTheWallTops();

	// AND THE NAVIGATION SYSTEM IS TOLD, as `Build` tells it, because instances added to a registered component are
	// not noticed.
	FNavigationSystem::UpdateComponentData(*ChamberGround);
	FNavigationSystem::UpdateComponentData(*ChamberWalls);
	ShowHiddenChamber(!HasOpenEdge());
	return true;
}

void ACataclysmDungeonFloor::ShowHiddenChamber(bool bShown)
{
	for (UInstancedStaticMeshComponent* Part : {ChamberGround.Get(), ChamberWalls.Get()})
	{
		if (Part)
		{
			Part->SetVisibility(bShown);
		}
	}
}

bool ACataclysmDungeonFloor::HiddenChamberIsShown() const
{
	return !ChamberCells.IsEmpty() && ChamberGround && ChamberGround->IsVisible();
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
	LayTheWallTops();
}

FString ACataclysmDungeonFloor::WallTopPath(int32 Kind)
{
	const FString Name = Kind < LongWallTops ? FString::Printf(TEXT("SM_Dungeon_cap_%d"), Kind + 1)
											 : FString::Printf(TEXT("SM_Dungeon_corner_%d"), Kind - LongWallTops + 1);
	return FString::Printf(TEXT("/Game/Models/Dungeon/%s.%s"), *Name, *Name);
}

int32 ACataclysmDungeonFloor::WallTopCount() const
{
	int32 Many = 0;
	for (const UInstancedStaticMeshComponent* Tops : WallTops)
	{
		Many += Tops ? Tops->GetInstanceCount() : 0;
	}
	return Many;
}

void ACataclysmDungeonFloor::ClearTheWallTops()
{
	for (UInstancedStaticMeshComponent* Tops : WallTops)
	{
		if (Tops && Tops->GetInstanceCount() > 0)
		{
			Tops->ClearInstances();
		}
	}
}

void ACataclysmDungeonFloor::LayTheWallTops()
{
	ClearTheWallTops();
	if (WallTops.Num() != WallTopKinds)
	{
		return;
	}

	TArray<FTransform> Places[WallTopKinds];
	for (const UInstancedStaticMeshComponent* Blocks : {Walls.Get(), ChamberWalls.Get()})
	{
		for (int32 Index = 0; Blocks && Index < Blocks->GetInstanceCount(); ++Index)
		{
			FTransform Block;
			Blocks->GetInstanceTransform(Index, Block, /*bWorldSpace=*/false);
			for (const FWallTop& Piece : WallTopsOver(Block.GetLocation(), Block.GetScale3D() * DungeonFloorUnitCubeSizeCm))
			{
				Places[Piece.Kind].Add(Piece.Lies);
			}
		}
	}
	for (int32 Kind = 0; Kind < WallTopKinds; ++Kind)
	{
		if (WallTops[Kind] && !Places[Kind].IsEmpty())
		{
			WallTops[Kind]->AddInstances(Places[Kind], /*bShouldReturnIndices=*/false, /*bWorldSpace=*/false);
		}
	}
}

TArray<ACataclysmDungeonFloor::FWallTop> ACataclysmDungeonFloor::WallTopsOver(const FVector& Middle, const FVector& Size)
{
	TArray<FWallTop> Pieces;
	const bool bAlongY = Size.Y > Size.X;
	const double Long = FMath::Max(Size.X, Size.Y);
	const double Wide = FMath::Min(Size.X, Size.Y);

	// ONE PIECE ON AN ORDINARY BLOCK. The graveyard's walls are one block each, so theirs lie in a row, with a short one at the end
	// where 4 m do not fit, and are stretched by what is left over.
	const int32 Whole = FMath::FloorToInt32((Long + 1.0) / LongWallTopCm);
	const int32 Short = Whole == 0 || Long - Whole * LongWallTopCm >= ShortWallTopCm * 0.5 ? 1 : 0;
	const int32 Rows = FMath::Max(1, FMath::RoundToInt32(Wide / ShortWallTopCm));
	const FVector Stretch(Long / (Whole * LongWallTopCm + Short * ShortWallTopCm), Wide / (Rows * ShortWallTopCm), 1.0);
	for (int32 Row = 0; Row < Rows; ++Row)
	{
		double From = -Long * 0.5;
		for (int32 Piece = 0; Piece < Whole + Short; ++Piece)
		{
			const bool bShort = Piece == Whole;
			const double Covers = (bShort ? ShortWallTopCm : LongWallTopCm) * Stretch.X;
			const FVector2D Along(From + Covers * 0.5, (Row + 0.5) * Wide / Rows - Wide * 0.5);
			From += Covers;
			const FVector At = Middle + FVector(bAlongY ? Along.Y : Along.X, bAlongY ? Along.X : Along.Y, Size.Z * 0.5);

			// WHICH MODEL AND WHICH WAY ROUND comes from the place alone, so a floor looks the same whenever it is built.
			const FRandomStream Chance(GetTypeHash(FIntVector(At)));
			const int32 Kind = bShort ? LongWallTops + Chance.RandHelper(WallTopKinds - LongWallTops) : Chance.RandHelper(LongWallTops);
			const double Yaw = 180.0 * Chance.RandHelper(2) + (bAlongY ? 90.0 : 0.0);
			Pieces.Add({Kind, FTransform(FRotator(0.0, Yaw, 0.0), At, Stretch)});
		}
	}
	return Pieces;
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
	// AND THE COLOSSEUM'S IS ITS OVAL FLOOR.
	if (IsColosseum())
	{
		return Plan.IsBuilt() && RoundRoomSectionCount() == ColosseumSectionsBuilt;
	}
	// AND THE NEXUS ROOM'S IS ITS ROUND FLOOR.
	if (IsNexusRoom())
	{
		return Plan.IsBuilt() && RoundRoomSectionCount() == NexusSectionsBuilt;
	}
	return Plan.IsBuilt()
		&& (IsRoundRoom() ? RoundRoomSectionCount() == RoundRoomSectionsBuilt : GroundBlockCount() > 0);
}

int32 ACataclysmDungeonFloor::RoundRoomSectionCount() const
{
	return RoundRoom ? RoundRoom->GetNumSections() : 0;
}

bool ACataclysmDungeonFloor::RoundRoomSectionCollides(int32 Section) const
{
	const FProcMeshSection* Built = RoundRoom ? RoundRoom->GetProcMeshSection(Section) : nullptr;
	return Built != nullptr && Built->bEnableCollision;
}

TArray<ACataclysmBreakablePillar*> ACataclysmDungeonFloor::StandingPillars() const
{
	TArray<ACataclysmBreakablePillar*> Standing;
	for (const TWeakObjectPtr<ACataclysmBreakablePillar>& Pillar : RoundRoomPillars)
	{
		ACataclysmBreakablePillar* One = Pillar.Get();
		if (IsValid(One) && !One->IsBroken())
		{
			Standing.Add(One);
		}
	}
	return Standing;
}

FCataclysmColosseumShape ACataclysmDungeonFloor::ColosseumShape() const
{
	FCataclysmColosseumShape Shape;
	Shape.Centre = GetActorLocation();
	Shape.HalfLengthCm = ColosseumInnerHalfLengthCm;
	Shape.HalfWidthCm = ColosseumInnerHalfWidthCm;
	return Shape;
}

UMaterialInterface* ACataclysmDungeonFloor::WallStoneIn(const UWorld* World)
{
	if (World)
	{
		for (TActorIterator<ACataclysmDungeonFloor> It(World); It; ++It)
		{
			UMaterialInterface* const Stone = IsValid(*It) && It->IsBuilt() && It->Walls ? It->Walls->GetMaterial(0) : nullptr;
			if (Stone)
			{
				return Stone;
			}
		}
	}
	return nullptr;
}

ACataclysmDungeonFloor* ACataclysmDungeonFloor::FindColosseum(const UWorld* World)
{
	if (World)
	{
		for (TActorIterator<ACataclysmDungeonFloor> It(World); It; ++It)
		{
			if (IsValid(*It) && It->IsColosseum() && It->IsBuilt())
			{
				return *It;
			}
		}
	}
	return nullptr;
}

TArray<ACataclysmArenaGate*> ACataclysmDungeonFloor::Gates() const
{
	TArray<ACataclysmArenaGate*> Raised;
	for (const TWeakObjectPtr<ACataclysmArenaGate>& Gate : ColosseumGates)
	{
		if (ACataclysmArenaGate* One = Gate.Get(); IsValid(One))
		{
			Raised.Add(One);
		}
	}
	return Raised;
}

void ACataclysmDungeonFloor::DestroyColosseumGates()
{
	for (const TWeakObjectPtr<ACataclysmArenaGate>& Gate : ColosseumGates)
	{
		if (ACataclysmArenaGate* Raised = Gate.Get())
		{
			Raised->Destroy();
		}
	}
	ColosseumGates.Reset();
}

TArray<ACataclysmArenaStands*> ACataclysmDungeonFloor::Stands() const
{
	TArray<ACataclysmArenaStands*> Raised;
	for (const TWeakObjectPtr<ACataclysmArenaStands>& Section : ColosseumStands)
	{
		if (ACataclysmArenaStands* One = Section.Get(); IsValid(One))
		{
			Raised.Add(One);
		}
	}
	return Raised;
}

ACataclysmArenaStands* ACataclysmDungeonFloor::StandsOver(ECataclysmArenaQuarter Quarter) const
{
	for (ACataclysmArenaStands* Section : Stands())
	{
		if (Section->Over() == Quarter)
		{
			return Section;
		}
	}
	return nullptr;
}

void ACataclysmDungeonFloor::DestroyColosseumStands()
{
	for (const TWeakObjectPtr<ACataclysmArenaStands>& Section : ColosseumStands)
	{
		if (ACataclysmArenaStands* Raised = Section.Get())
		{
			Raised->Destroy();
		}
	}
	ColosseumStands.Reset();
}

TArray<ACataclysmNexusSeal*> ACataclysmDungeonFloor::Seals() const
{
	TArray<ACataclysmNexusSeal*> Raised;
	for (const TWeakObjectPtr<ACataclysmNexusSeal>& Seal : NexusSeals)
	{
		if (ACataclysmNexusSeal* One = Seal.Get(); IsValid(One))
		{
			Raised.Add(One);
		}
	}
	return Raised;
}

void ACataclysmDungeonFloor::DestroyNexusSeals()
{
	for (const TWeakObjectPtr<ACataclysmNexusSeal>& Seal : NexusSeals)
	{
		if (ACataclysmNexusSeal* Raised = Seal.Get())
		{
			Raised->Destroy();
		}
	}
	NexusSeals.Reset();
}

void ACataclysmDungeonFloor::DestroyRoundRoomPillars()
{
	for (const TWeakObjectPtr<ACataclysmBreakablePillar>& Pillar : RoundRoomPillars)
	{
		if (ACataclysmBreakablePillar* Standing = Pillar.Get())
		{
			Standing->Destroy();
		}
	}
	RoundRoomPillars.Reset();
}

void ACataclysmDungeonFloor::HideTheGraveyardDressing()
{
	for (UStaticMeshComponent* Piece : {GraveyardFront.Get(), GraveyardSteps.Get(), GraveyardBier.Get()})
	{
		if (Piece)
		{
			Piece->SetVisibility(false);
		}
	}
	PutOutTheMausoleumDoorway();
}

void ACataclysmDungeonFloor::DressTheGraveyard()
{
	const double Face = GraveyardInnerHalfLengthCm - GraveyardMausoleumDepthCm;

	// THE ARCH ON THE MAUSOLEUM'S FACE, its front just proud of it and the rest inside the block, scaled to the wall's
	// height (the arch is 501 cm tall as made, the wall 400), centred across the face.
	if (UStaticMesh* Front = GraveyardFront ? Cast<UStaticMesh>(FSoftObjectPath(GraveyardFrontPath).TryLoad()) : nullptr)
	{
		const double Tall = Front->GetBoundingBox().GetSize().Z;
		const FVector Scale(Tall > 0.0 ? WallHeightCm / Tall : 1.0);
		CataclysmFloorPlaceDressing(*GraveyardFront, *Front, FVector(Face - GraveyardFrontProudCm, 0.0, 0.0),
									GraveyardFrontYawDegrees, Scale, /*bByFront=*/true);
	}

	// THE STEPS BEFORE IT, 3 m deep from the face to the Reaping's place (R6), at their made size, climbing to the door.
	if (UStaticMesh* Steps = GraveyardSteps ? Cast<UStaticMesh>(FSoftObjectPath(GraveyardStepsPath).TryLoad()) : nullptr)
	{
		CataclysmFloorPlaceDressing(*GraveyardSteps, *Steps, FVector(Face - GraveyardStepsDepthCm * 0.5, 0.0, 0.0),
									GraveyardStepsYawDegrees, FVector::OneVector, /*bByFront=*/false);
	}

	// THE BIER, 4 m across on its cell: Sevarog's platform, or the engine's cylinder; EITHER WAY OF THE WALLS' STONE. The platform was made to
	// show a figure on, and is plain white: until 2027-01-02 the boss of corpses stood on a white disc in the packaged game alone.
	if (GraveyardBier)
	{
		const FVector Bier = WorldOfCell(Plan.Exit) - GetActorLocation();
		const FVector Foot(Bier.X, Bier.Y, 0.0);
		if (UStaticMesh* Platform = Cast<UStaticMesh>(FSoftObjectPath(GraveyardBierPath).TryLoad()))
		{
			const FVector Size = Platform->GetBoundingBox().GetSize();
			const double Across = FMath::Max(Size.X, Size.Y);
			const double Scale = Across > 0.0 ? GraveyardBierAcrossCm / Across : 1.0;
			CataclysmFloorPlaceDressing(*GraveyardBier, *Platform, Foot, 0.0f, FVector(Scale, Scale, 1.0),
										/*bByFront=*/false);
		}
		else if (BierFallbackMesh)
		{
			const double Unit = DungeonFloorUnitCubeSizeCm;
			CataclysmFloorPlaceDressing(*GraveyardBier, *BierFallbackMesh, Foot, 0.0f,
										FVector(GraveyardBierAcrossCm / Unit, GraveyardBierAcrossCm / Unit,
												GraveyardBierFallbackHeightCm / Unit),
										/*bByFront=*/false);
		}
		for (int32 Slot = 0; Walls && Slot < GraveyardBier->GetNumMaterials(); ++Slot)
		{
			GraveyardBier->SetMaterial(Slot, Walls->GetMaterial(0));
		}
	}
}

bool ACataclysmDungeonFloor::LightTheMausoleumDoorway(float Seconds)
{
	UWorld* World = GetWorld();
	if (!World || !IsGraveyard())
	{
		return false;
	}
	// ASKED, WHETHER OR NOT A GLOW CAN BE MADE, and put out after `Seconds` either way.
	bDoorwayAskedToBeLit = true;
	World->GetTimerManager().SetTimer(DoorwayGlowTimer, this, &ACataclysmDungeonFloor::PutOutTheMausoleumDoorway,
									  FMath::Max(Seconds, UE_KINDA_SMALL_NUMBER), /*bLoop=*/false);
	// IN THE DOORWAY: on the mausoleum's face at Y = 0, as the Reaping's lit rectangle stands (R6), standing on the steps'
	// landing, where the steps would otherwise hide it.
	const FVector At(GraveyardInnerHalfLengthCm - GraveyardMausoleumDepthCm - GraveyardFrontProudCm, 0.0,
					 DoorwayGlowHeightCm());
	if (!DoorwayGlow)
	{
		DoorwayGlow = FCataclysmParticleEffect::Attach(GetRootComponent(), GraveyardDoorwayGlowPath, At,
													   GraveyardDoorwayGlowScale, false);
	}
	if (!DoorwayGlow)
	{
		return false;
	}
	DoorwayGlow->SetRelativeLocation(At);
	DoorwayGlow->Activate(/*bReset=*/true);
	return true;
}

double ACataclysmDungeonFloor::DoorwayGlowHeightCm() const
{
	if (!GraveyardSteps || !GraveyardSteps->IsVisible() || !GraveyardSteps->GetStaticMesh())
	{
		return 0.0;
	}
	return FMath::Max(0.0, GraveyardSteps->Bounds.GetBox().Max.Z - GetActorLocation().Z);
}

void ACataclysmDungeonFloor::PutOutTheMausoleumDoorway()
{
	bDoorwayAskedToBeLit = false;
	if (DoorwayGlow)
	{
		DoorwayGlow->Deactivate();
	}
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(DoorwayGlowTimer);
	}
}

bool ACataclysmDungeonFloor::IsMausoleumDoorwayLit() const
{
	return DoorwayGlow && DoorwayGlow->IsActive();
}

void ACataclysmDungeonFloor::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	// THE PILLARS ARE THE FLOOR'S, so they go when it is destroyed rather than standing with no floor under them. Not
	// when its world is torn down, which takes every actor with it and is no time to destroy one.
	if (EndPlayReason == EEndPlayReason::Destroyed)
	{
		DestroyRoundRoomPillars();
		DestroyColosseumGates();
		DestroyColosseumStands();
		DestroyNexusSeals();
		if (PastTheGround)
		{
			PastTheGround->Destroy();
			PastTheGround = nullptr;
		}
	}
	Super::EndPlay(EndPlayReason);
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
	return WorldOfCellPosition(FVector2D(Cell));
}

FVector ACataclysmDungeonFloor::WorldOfCellPosition(FVector2D CellPosition) const
{
	const float Size = DungeonFloorCellSize();
	const float MiddleX = (Plan.Width - 1) * 0.5f;
	const float MiddleY = (Plan.Height - 1) * 0.5f;

	return GetActorLocation()
		+ FVector((CellPosition.X - MiddleX) * Size, (CellPosition.Y - MiddleY) * Size, 0.0f);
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

float ACataclysmDungeonFloor::FloorAlong(const UWorld* World, const FVector& From, const FVector& Way, float MostCm)
{
	const TActorIterator<ACataclysmDungeonFloor> Found(World);
	const ACataclysmDungeonFloor* Floor = Found ? *Found : nullptr;
	if (!Floor || !Floor->IsBuilt())
	{
		return MostCm;
	}
	constexpr float StepCm = 25.0f;
	const FVector Along = Way.GetSafeNormal2D();
	float Gone = 0.0f;
	while (Gone < MostCm)
	{
		const float Next = FMath::Min(Gone + StepCm, MostCm);
		if (!Floor->GetPlan().IsFloor(Floor->CellOfWorld(From + Along * Next)))
		{
			break;
		}
		Gone = Next;
	}
	return Gone;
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

FVector ACataclysmDungeonFloor::OutOfTheRock(const FVector& World) const
{
	const bool bCarvedFromItsSeed = Plan.Layout == ECataclysmFloorLayout::Halls
		|| Plan.Layout == ECataclysmFloorLayout::Caverns || Plan.Layout == ECataclysmFloorLayout::Arena || HasOpenEdge();
	const FIntPoint Here = CellOfWorld(World);
	if (!bCarvedFromItsSeed || Plan.IsFloor(Here) || IsAHiddenChamberCell(Here))
	{
		return World;
	}
	FVector Nearest = World;
	double NearestCm = TNumericLimits<double>::Max();
	for (int32 Index = 0; Index < Plan.Cells.Num(); ++Index)
	{
		if (Plan.Cells[Index] != ECataclysmFloorCell::Floor)
		{
			continue;
		}
		const FVector Middle = WorldOfCell(Plan.CellAt(Index));
		const double Cm = FVector::Dist2D(Middle, World);
		if (Cm < NearestCm)
		{
			NearestCm = Cm;
			Nearest = FVector(Middle.X, Middle.Y, World.Z);
		}
	}
	return Nearest;
}

const ACataclysmDungeonFloor* ACataclysmDungeonFloor::FindWithAnOpenEdge(const UWorld* World)
{
	if (World)
	{
		for (TActorIterator<ACataclysmDungeonFloor> It(World); It; ++It)
		{
			if (IsValid(*It) && It->HasOpenEdge() && It->IsBuilt())
			{
				return *It;
			}
		}
	}
	return nullptr;
}

bool ACataclysmDungeonFloor::HasGroundUnder(const FVector& World, float InsideCm) const
{
	if (!HasOpenEdge())
	{
		return true;
	}
	const FIntPoint Here = CellOfWorld(World);
	if (IsAHiddenChamberCell(Here))
	{
		return true;
	}
	if (!Plan.IsFloor(Here))
	{
		return false;
	}
	// ONLY TOWARD THE SIDES WHERE THE GROUND ENDS: two cells side by side are one ground.
	const FVector Off = World - WorldOfCell(Here);
	const float Free = DungeonFloorCellSize() * 0.5f - InsideCm;
	return (FMath::Abs(Off.X) <= Free || Plan.IsFloor(Here + FIntPoint(Off.X > 0.0 ? 1 : -1, 0)))
		&& (FMath::Abs(Off.Y) <= Free || Plan.IsFloor(Here + FIntPoint(0, Off.Y > 0.0 ? 1 : -1)));
}

FVector ACataclysmDungeonFloor::NearestGroundTo(const FVector& World, float InsideCm, const FVector* From,
												  float ReachCm) const
{
	if (HasGroundUnder(World, InsideCm))
	{
		return World;
	}
	const float Free = FMath::Max(0.0f, DungeonFloorCellSize() * 0.5f - InsideCm);
	FVector Nearest = From ? FVector(From->X, From->Y, World.Z) : World;
	double NearestCm = TNumericLimits<double>::Max();
	for (int32 Index = 0; Index < Plan.Cells.Num(); ++Index)
	{
		if (Plan.Cells[Index] != ECataclysmFloorCell::Floor)
		{
			continue;
		}
		const FVector Middle = WorldOfCell(Plan.CellAt(Index));
		const FVector Inside(FMath::Clamp(World.X, Middle.X - Free, Middle.X + Free),
							 FMath::Clamp(World.Y, Middle.Y - Free, Middle.Y + Free), World.Z);
		const double Cm = FVector::DistSquared2D(Inside, World);
		if (Cm < NearestCm && (!From || FVector::Dist2D(Inside, *From) <= ReachCm))
		{
			NearestCm = Cm;
			Nearest = Inside;
		}
	}
	return Nearest;
}

bool ACataclysmDungeonFloor::IsASolidCell(FIntPoint Cell) const
{
	// THE CHAMBER LAST, asked only of a cell that is solid in the plan: a line across a floor asks this of every step.
	return Plan.HasASolidOn(Cell) && !IsAHiddenChamberCell(Cell);
}

bool ACataclysmDungeonFloor::IsOverTheDepth(const FVector& World, float InsideCm) const
{
	if (!HasOpenEdge())
	{
		return false;
	}
	const auto Deep = [this](FIntPoint Cell)
	{
		return !Plan.IsFloor(Cell) && !IsAHiddenChamberCell(Cell) && !IsASolidCell(Cell);
	};
	const FIntPoint Here = CellOfWorld(World);
	if (!Plan.IsFloor(Here))
	{
		return Deep(Here);
	}
	const FVector Off = World - WorldOfCell(Here);
	const float Free = DungeonFloorCellSize() * 0.5f - InsideCm;
	return (FMath::Abs(Off.X) > Free && Deep(Here + FIntPoint(Off.X > 0.0 ? 1 : -1, 0)))
		|| (FMath::Abs(Off.Y) > Free && Deep(Here + FIntPoint(0, Off.Y > 0.0 ? 1 : -1)));
}

FVector ACataclysmDungeonFloor::NearestGroundInTheOpen(const FVector& World, float InsideCm,
														   const FVector& CameFrom) const
{
	if (HasGroundUnder(World, InsideCm))
	{
		return World;
	}
	const float Half = DungeonFloorCellSize() * 0.5f;
	const auto IntoTheCell = [this, &World](FIntPoint Cell, float Free)
	{
		const FVector Middle = WorldOfCell(Cell);
		return FVector(FMath::Clamp(World.X, Middle.X - Free, Middle.X + Free),
					   FMath::Clamp(World.Y, Middle.Y - Free, Middle.Y + Free), World.Z);
	};

	// A HOUSE STANDS A LITTLE INSIDE ITS CELLS, so a body it stopped can be over one of them. The line is then drawn from
	// the nearest point outside every solid cell, which is on the side the body is on. LOOKED FOR FOUR CELLS ROUND: no body
	// is that deep inside a solid thing.
	FVector Open = World;
	const FIntPoint Here = CellOfWorld(World);
	if (IsASolidCell(Here))
	{
		double OpenCm = TNumericLimits<double>::Max();
		for (int32 Y = -4; Y <= 4; ++Y)
		{
			for (int32 X = -4; X <= 4; ++X)
			{
				const FIntPoint Cell = Here + FIntPoint(X, Y);
				const FVector Point = IntoTheCell(Cell, Half - 1.0f);
				const double Cm = FVector::DistSquared2D(Point, World);
				if (Cm < OpenCm && !IsASolidCell(Cell))
				{
					OpenCm = Cm;
					Open = Point;
				}
			}
		}
	}

	const auto ASolidStandsBefore = [this, &Open](const FVector& Place)
	{
		constexpr double EveryCm = 10.0;
		const int32 Steps = FMath::CeilToInt32(FVector::Dist2D(Open, Place) / EveryCm);
		for (int32 Step = 1; Step < Steps; ++Step)
		{
			if (IsASolidCell(CellOfWorld(FMath::Lerp(Open, Place, static_cast<double>(Step) / Steps))))
			{
				return true;
			}
		}
		return false;
	};

	// THE NEAREST FIRST, and the first with nothing solid before it is the answer: the line costs the most, and the way the
	// body came is free, so few are drawn. A heap gives them in that order without sorting those never asked for. Two
	// equally near are taken in the plan's order.
	const float Free = FMath::Max(0.0f, Half - InsideCm);
	using FPlace = TPair<double, int32>;
	TArray<FPlace> Places;
	Places.Reserve(Plan.Cells.Num());
	for (int32 Index = 0; Index < Plan.Cells.Num(); ++Index)
	{
		if (Plan.Cells[Index] == ECataclysmFloorCell::Floor)
		{
			Places.Emplace(FVector::DistSquared2D(IntoTheCell(Plan.CellAt(Index), Free), World), Index);
		}
	}
	const auto Nearer = [](const FPlace& One, const FPlace& Other)
	{
		return One.Key != Other.Key ? One.Key < Other.Key : One.Value < Other.Value;
	};
	Places.Heapify(Nearer);
	while (!Places.IsEmpty())
	{
		FPlace Next;
		Places.HeapPop(Next, Nearer, EAllowShrinking::No);
		const FVector Inside = IntoTheCell(Plan.CellAt(Next.Value), Free);
		if (!ASolidStandsBefore(Inside))
		{
			return Inside;
		}
	}
	return HasGroundUnder(CameFrom) ? FVector(CameFrom.X, CameFrom.Y, World.Z) : NearestGroundTo(World, InsideCm);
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
