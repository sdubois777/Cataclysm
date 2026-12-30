// Copyright Stephen Dubois. All Rights Reserved.

#include "Dungeon/CataclysmFloorObstacle.h"

#include "AbilitySystem/CataclysmElementVisuals.h"
#include "Components/BoxComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Dungeon/CataclysmDungeonFloor.h"
#include "Dungeon/CataclysmFloorGenerator.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "NavAreas/NavArea_Null.h"
#include "NavModifierComponent.h"
#include "UObject/ConstructorHelpers.h"

const FName ACataclysmFloorObstacle::PillarProfile(TEXT("BlockAll"));
const FName ACataclysmFloorObstacle::PitProfile(TEXT("InvisibleWall"));
const TCHAR* ACataclysmFloorObstacle::PaintedMaterialPath = TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial");

namespace CataclysmFloorObstacle
{
	/** The engine cube's side, which every scale below divides by. */
	constexpr float UnitCubeCm = 100.0f;
}

ACataclysmFloorObstacle::ACataclysmFloorObstacle()
{
	PrimaryActorTick.bCanEverTick = false;

	// NOTHING THIS ACTOR DRAWS OR COLLIDES WITH AFFECTS NAVIGATION. The navigation modifier made in `Raise` is the one
	// thing that changes the navigation mesh, which is the method measured on 2026-10-02: a mesh that did would put
	// walkable polygons on a pillar's top, and the measurement found every blocked cell still on the mesh that way.
	Drawn = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Shape"));
	RootComponent = Drawn;
	Drawn->SetMobility(EComponentMobility::Movable);
	Drawn->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Drawn->SetCanEverAffectNavigation(false);

	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(ACataclysmDungeonFloor::BlockMeshPath);
	if (Cube.Succeeded())
	{
		Drawn->SetStaticMesh(Cube.Object);
	}

	// A MATERIAL THAT TAKES A COLOUR, in place of the cube's own grey checker: see `PaintedMaterialPath`.
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> Painted(PaintedMaterialPath);
	if (Painted.Succeeded())
	{
		Drawn->SetMaterial(0, Painted.Object);
	}
}

ACataclysmFloorObstacle* ACataclysmFloorObstacle::Place(UWorld* World, const ACataclysmDungeonFloor& Floor,
														const TArray<FIntPoint>& InCells, ECataclysmObstacleKind InKind,
														FName InRowKey, FName InCataclysmType)
{
	if (!World || InCells.IsEmpty())
	{
		return nullptr;
	}

	// IN THE MIDDLE OF ITS CELLS, at the floor's own height: the average of their centres is a cell's centre for one
	// and the shared corner for two by two.
	FVector Middle = FVector::ZeroVector;
	for (const FIntPoint& Cell : InCells)
	{
		Middle += Floor.WorldOfCell(Cell);
	}
	Middle /= static_cast<double>(InCells.Num());

	FActorSpawnParameters Spawn;
	Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	ACataclysmFloorObstacle* Obstacle =
		World->SpawnActor<ACataclysmFloorObstacle>(ACataclysmFloorObstacle::StaticClass(), Middle,
												   FRotator::ZeroRotator, Spawn);
	if (!Obstacle)
	{
		return nullptr;
	}
	Obstacle->Cells = InCells;
	Obstacle->Kind = InKind;
	Obstacle->Row = InRowKey;
	Obstacle->ObstacleType = InCataclysmType;
	Obstacle->FloorZ = Middle.Z;
	Obstacle->OnFloor = const_cast<ACataclysmDungeonFloor*>(&Floor);
	Obstacle->HalfWidth = FMath::Sqrt(static_cast<float>(InCells.Num())) * FCataclysmFloorGenerator::CellSizeCm * 0.5f;
	Obstacle->DrawAs(/*bFullHeight=*/false, /*Brightness=*/1.0f);
	return Obstacle;
}

void ACataclysmFloorObstacle::Raise()
{
	if (bRaised)
	{
		return;
	}
	bRaised = true;
	const float Tall = ACataclysmDungeonFloor::WallHeightCm;

	if (Kind == ECataclysmObstacleKind::Pillar)
	{
		// A PILLAR IS SOLID: its own mesh, to the wall height, blocks movement and shots alike.
		DrawAs(/*bFullHeight=*/true, /*Brightness=*/1.0f);
		WearTheWalls();
		Drawn->SetCollisionProfileName(PillarProfile);
		Drawn->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	}
	else
	{
		// A PIT IS DRAWN AS A DARK PLATE and blocked by a box no one sees: full height, so the Warden's charge meets it,
		// and "InvisibleWall", so a shot's Visibility trace passes over.
		// FLUSH AND DARK SINCE ISSUE #2989: level with the floor and near black, a hole rather than a platform.
		DrawAs(/*bFullHeight=*/false, PitBrightness, /*bSunk=*/true);
		Blocker = NewObject<UBoxComponent>(this, TEXT("PitBlocker"));
		Blocker->SetCanEverAffectNavigation(false);
		Blocker->SetMobility(EComponentMobility::Movable);
		// NOT ATTACHED TO THE DRAWN PLATE, which is scaled flat: attached, the box would be scaled with it. The obstacle
		// never moves, so a box placed once in the world is where it stays.
		Blocker->SetWorldLocationAndRotation(FVector(GetActorLocation().X, GetActorLocation().Y, FloorZ + Tall * 0.5f),
											 FRotator::ZeroRotator);
		Blocker->SetBoxExtent(FVector(HalfWidth, HalfWidth, Tall * 0.5f), /*bUpdateOverlaps=*/false);
		Blocker->SetCollisionProfileName(PitProfile);
		AddInstanceComponent(Blocker);
		Blocker->RegisterComponent();
	}

	// AND OFF THE NAVIGATION MESH. Half its width each way and half the wall height up and down from the floor, which
	// holds the walking surface at the floor's height.
	NavBlock = NewObject<UNavModifierComponent>(this, TEXT("ObstacleNavigationBlock"));
	NavBlock->FailsafeExtent = FVector(HalfWidth, HalfWidth, Tall * 0.5f);
	NavBlock->SetAreaClass(UNavArea_Null::StaticClass());
	AddInstanceComponent(NavBlock);
	NavBlock->RegisterComponent();
}

float ACataclysmFloorObstacle::DrawnTopZ() const
{
	return Drawn ? static_cast<float>(Drawn->Bounds.Origin.Z + Drawn->Bounds.BoxExtent.Z) : FloorZ;
}

void ACataclysmFloorObstacle::DrawAs(bool bFullHeight, float Brightness, bool bSunk)
{
	using namespace CataclysmFloorObstacle;
	const float Tall = bFullHeight ? ACataclysmDungeonFloor::WallHeightCm : PlateThicknessCm;
	const float Side = HalfWidth * 2.0f;
	Drawn->SetWorldScale3D(FVector(Side / UnitCubeCm, Side / UnitCubeCm, Tall / UnitCubeCm));

	// THE ENGINE CUBE IS CENTRED ON ITS ORIGIN, and the root is the cube, so the actor stands half its height up for
	// the shape to rest on the floor rather than half in it.
	FVector Where = GetActorLocation();
	Where.Z = bSunk ? FloorZ + PitTopAboveFloorCm - Tall * 0.5f : FloorZ + Tall * 0.5f;
	SetActorLocation(Where, /*bSweep=*/false);

	// COLOURED BY THE ROW'S TYPE, through the same table every element's effects read, so a Celestial warning and a
	// Death pit are the colours of their Cataclysms. The engine's basic shape material, which the constructor puts on
	// the cube, carries the vector parameter; a type with no colour leaves it as it is. A raised pillar then wears the
	// walls' stone over this (`WearTheWalls`).
	FLinearColor Primary;
	FLinearColor Secondary;
	if (UCataclysmElementVisuals::ColoursFor(ObstacleType, Primary, Secondary))
	{
		if (UMaterialInstanceDynamic* Paint = Drawn->CreateDynamicMaterialInstance(0))
		{
			Paint->SetVectorParameterValue(TEXT("Color"), Primary * Brightness);
		}
	}
}

void ACataclysmFloorObstacle::WearTheWalls()
{
	const ACataclysmDungeonFloor* const Floor = OnFloor.Get();
	UMaterialInterface* const Stone = Floor && Floor->Walls ? Floor->Walls->GetMaterial(0) : nullptr;
	if (!Stone)
	{
		return;
	}
	// THE STONE IS LAID BY THE PLACE IN THE WORLD, so a cube of any size wears it as the walls beside it do.
	Drawn->SetMaterial(0, Stone);

	// AND THE WALLS' BROKEN TOPS. NOT ATTACHED TO THE CUBE, which is scaled: attached, each piece would be scaled with
	// it. The obstacle never moves, and the pieces go when it does. Only to be looked at, as the floor's own are.
	const FVector Size(HalfWidth * 2.0f, HalfWidth * 2.0f, ACataclysmDungeonFloor::WallHeightCm);
	for (const ACataclysmDungeonFloor::FWallTop& Piece : ACataclysmDungeonFloor::WallTopsOver(Drawn->GetComponentLocation(), Size))
	{
		const UInstancedStaticMeshComponent* const Tops =
			Floor->WallTops.IsValidIndex(Piece.Kind) ? Floor->WallTops[Piece.Kind].Get() : nullptr;
		UStaticMesh* const Model = Tops ? Tops->GetStaticMesh() : nullptr;
		if (!Model)
		{
			continue;
		}
		UStaticMeshComponent* const Cap = NewObject<UStaticMeshComponent>(this);
		Cap->SetMobility(EComponentMobility::Movable);
		Cap->SetStaticMesh(Model);
		for (int32 Slot = 0; Slot < Tops->GetNumMaterials(); ++Slot)
		{
			Cap->SetMaterial(Slot, Tops->GetMaterial(Slot));
		}
		Cap->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Cap->SetGenerateOverlapEvents(false);
		Cap->SetCanEverAffectNavigation(false);
		Cap->SetCastShadow(false);
		Cap->SetWorldTransform(Piece.Lies);
		AddInstanceComponent(Cap);
		Cap->RegisterComponent();
		Caps.Add(Cap);
	}
}
