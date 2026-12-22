// Copyright Stephen Dubois. All Rights Reserved.

#include "Dungeon/CataclysmBreakablePillar.h"

#include "Cataclysm.h"
#include "Dungeon/CataclysmDungeonFloor.h"
#include "Dungeon/CataclysmDungeonLook.h"
#include "Dungeon/CataclysmRoundMesh.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "NavAreas/NavArea_Null.h"
#include "NavModifierComponent.h"
#include "ProceduralMeshComponent.h"
#include "UObject/ConstructorHelpers.h"

ACataclysmBreakablePillar::ACataclysmBreakablePillar()
{
	PrimaryActorTick.bCanEverTick = false;

	// SET UP AS THE ROUND ROOM'S OWN MESH IS (`ACataclysmDungeonFloor`'s constructor): movable, its triangles its
	// collision, BlockAll, cooked at once so a block thrown the moment the room is built stops on it. EXCEPT THAT IT
	// DOES NOT AFFECT NAVIGATION: the modifier made in `Raise` does that, as an obstacle's does.
	Drawn = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("Shape"));
	RootComponent = Drawn;
	Drawn->SetMobility(EComponentMobility::Movable);
	Drawn->bUseComplexAsSimpleCollision = true;
	Drawn->bUseAsyncCooking = false;
	Drawn->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	Drawn->SetCollisionProfileName(TEXT("BlockAll"));
	Drawn->SetCanEverAffectNavigation(false);

	static ConstructorHelpers::FObjectFinder<UMaterialInterface> Basic(
		TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	if (Basic.Succeeded())
	{
		CrackedMaterial = Basic.Object;
	}
}

ACataclysmBreakablePillar* ACataclysmBreakablePillar::Raise(UWorld* World, ACataclysmDungeonFloor& Floor,
															FIntPoint Cell, UMaterialInterface* Material)
{
	if (!World)
	{
		return nullptr;
	}

	FActorSpawnParameters Spawn;
	Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	ACataclysmBreakablePillar* Pillar = World->SpawnActor<ACataclysmBreakablePillar>(
		ACataclysmBreakablePillar::StaticClass(), Floor.WorldOfCell(Cell), FRotator::ZeroRotator, Spawn);
	if (!Pillar)
	{
		return nullptr;
	}
	Pillar->Floor = &Floor;
	Pillar->Cell = Cell;

	// THE ROOM'S PILLAR, as the room built it before each pillar had an actor of its own: `RoundRoomPillarRadiusCm` in
	// radius (1 m since 2026-12-06, 2 m before), as tall as a wall, standing on the floor with no underside, 128 sides.
	// In its own space, so its middle is the actor.
	const float Tall = ACataclysmDungeonFloor::WallHeightCm;
	FCataclysmRoundMesh Mesh;
	CataclysmRoundMesh::AddCylinder(Mesh, FVector::ZeroVector, ACataclysmDungeonFloor::RoundRoomPillarRadiusCm, 0.0,
									Tall, ACataclysmDungeonFloor::RoundRoomSides, /*bUnderside=*/false);
	const TArray<FColor> NoColours;
	const TArray<FProcMeshTangent> NoTangents;
	Pillar->Drawn->CreateMeshSection(0, Mesh.Positions, Mesh.Triangles, Mesh.Normals, Mesh.UVs, NoColours, NoTangents,
									 /*bCreateCollision=*/true);
	Pillar->Drawn->SetMaterial(0, Material);

	// OFF THE NAVIGATION MESH: the square that holds the round pillar, and half the wall height up and down from the
	// floor, which holds the walking surface at the floor's height. The square's corners round it are off the mesh too.
	// It was the pillar's whole 4 m cell until the pillars were halved on 2026-12-06; it is now 2 m across, so the
	// ground of the cell round the pillar can be walked, and a player can stand close behind it for shelter.
	const float Half = ACataclysmDungeonFloor::RoundRoomPillarRadiusCm;
	Pillar->NavBlock = NewObject<UNavModifierComponent>(Pillar, TEXT("PillarNavigationBlock"));
	Pillar->NavBlock->FailsafeExtent = FVector(Half, Half, Tall * 0.5f);
	Pillar->NavBlock->SetAreaClass(UNavArea_Null::StaticClass());
	Pillar->AddInstanceComponent(Pillar->NavBlock);
	Pillar->NavBlock->RegisterComponent();
	return Pillar;
}

bool ACataclysmBreakablePillar::TakeABlock()
{
	if (bBroken)
	{
		return false;
	}
	++Blocks;
	if (Blocks < BlocksToBreak)
	{
		UE_LOG(LogCataclysm, Display, TEXT("%s"), *BlockLine(this, Blocks, /*bBroke=*/false));
		DarkenTo(Blocks == 1 ? BrightnessAfterOneBlock : BrightnessAfterTwoBlocks);
		return false;
	}
	UE_LOG(LogCataclysm, Display, TEXT("%s"), *BlockLine(this, Blocks, /*bBroke=*/true));

	// BROKEN: its cell open in the plan, then the actor gone, which takes its collision and its navigation modifier
	// with it. Collision is turned off first so nothing traced in the rest of this frame stops on it.
	bBroken = true;
	Drawn->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	if (ACataclysmDungeonFloor* Standing = Floor.Get())
	{
		Standing->OpenPillarCell(Cell);
	}
	Destroy();
	return true;
}

FString ACataclysmBreakablePillar::BlockLine(const AActor* Pillar, int32 BlocksTaken, bool bBroke)
{
	const FVector Where = Pillar ? Pillar->GetActorLocation() : FVector::ZeroVector;
	const FString Head = FString::Printf(TEXT("PILLAR %s at X=%.0f Y=%.0f"), *GetNameSafe(Pillar), Where.X, Where.Y);
	if (bBroke)
	{
		return FString::Printf(TEXT("%s broke on its block %d of %d"), *Head, BlocksTaken, BlocksToBreak);
	}
	return FString::Printf(TEXT("%s took a block: %d of %d left"), *Head, FMath::Max(0, BlocksToBreak - BlocksTaken),
						   BlocksToBreak);
}

void ACataclysmBreakablePillar::DarkenTo(float InBrightness)
{
	Brightness = InBrightness;
	if (UMaterialInstanceDynamic* Worn = FCataclysmDungeonLooks::Darkened(Drawn->GetMaterial(0), this, InBrightness))
	{
		Drawn->SetMaterial(0, Worn);
		return;
	}
	if (!CrackedMaterial)
	{
		return;
	}
	if (UMaterialInstanceDynamic* Paint = UMaterialInstanceDynamic::Create(CrackedMaterial, this))
	{
		Paint->SetVectorParameterValue(TEXT("Color"), FLinearColor(InBrightness, InBrightness, InBrightness, 1.0f));
		Drawn->SetMaterial(0, Paint);
	}
}
