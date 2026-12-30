// Copyright Stephen Dubois. All Rights Reserved.

#include "Dungeon/CataclysmFloorObstacle.h"

#include "AI/Navigation/NavigationRelevantData.h"
#include "AI/NavigationModifier.h"
#include "AbilitySystem/CataclysmElementVisuals.h"
#include "AbilitySystem/CataclysmEnemyVisuals.h"
#include "AbilitySystem/CataclysmGroundLook.h"
#include "AbilitySystem/CataclysmReadyAssets.h"
#include "Components/DecalComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Dungeon/CataclysmDungeonFloor.h"
#include "Dungeon/CataclysmFloorGenerator.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "NavAreas/NavArea_Null.h"
#include "NiagaraComponent.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"
#include "ProceduralMeshComponent.h"
#include "UObject/ConstructorHelpers.h"

const FName ACataclysmFloorObstacle::PillarProfile(TEXT("BlockAll"));
const FName ACataclysmFloorObstacle::PitProfile(TEXT("InvisibleWall"));
const TCHAR* ACataclysmFloorObstacle::PaintedMaterialPath = TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial");
const TCHAR* const ACataclysmFloorObstacle::PitMaterialPath = TEXT("/Game/Effects/Materials/M_Death_BonePit.M_Death_BonePit");
const TCHAR* const ACataclysmFloorObstacle::PitDustPath = TEXT("/Game/Effects/Systems/Skills/NS_Death_Collapse.NS_Death_Collapse");

TArray<FString> ACataclysmFloorObstacle::PitFiles()
{
	return {PitMaterialPath, PitDustPath};
}

void UCataclysmPitNavigationBlock::GetNavigationData(FNavigationRelevantData& Data) const
{
	const AActor* const Its = GetOwner();
	if (!Its || Corners.Num() < 3)
	{
		Super::GetNavigationData(Data);
		return;
	}
	TArray<FVector> Points;
	for (const FVector2D& Corner : Corners)
	{
		for (const double Up : {-FailsafeExtent.Z, FailsafeExtent.Z})
		{
			Points.Add(FVector(Corner, Its->GetActorLocation().Z + Up));
		}
	}
	FAreaNavModifier Hole(Points, ENavigationCoordSystem::Unreal, FTransform::Identity, AreaClass);
	Hole.SetIncludeAgentHeight(bIncludeAgentHeight);
	Data.Modifiers.Add(Hole);
}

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
	if (InKind == ECataclysmObstacleKind::Pit)
	{
		Obstacle->Drawn->SetVisibility(false);
		Obstacle->WarnedAt = static_cast<float>(World->GetTimeSeconds());
		Obstacle->QuarterTurns = FMath::RandHelper(4);
		Obstacle->DrawThePit();
	}
	else
	{
		Obstacle->DrawAs(/*bFullHeight=*/false);
	}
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
		DrawAs(/*bFullHeight=*/true);
		WearTheWalls();
		Drawn->SetCollisionProfileName(PillarProfile);
		Drawn->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	}
	else
	{
		OpenThePit();
	}

	// AND OFF THE NAVIGATION MESH. Half its width each way and half the wall height up and down from the floor, which
	// holds the walking surface at the floor's height.
	if (!NavBlock)
	{
		NavBlock = NewObject<UNavModifierComponent>(this, TEXT("ObstacleNavigationBlock"));
	}
	NavBlock->FailsafeExtent = FVector(HalfWidth, HalfWidth, Tall * 0.5f);
	NavBlock->SetAreaClass(UNavArea_Null::StaticClass());
	AddInstanceComponent(NavBlock);
	NavBlock->RegisterComponent();
}

void ACataclysmFloorObstacle::OpenThePit()
{
	FellAt = static_cast<float>(GetWorld()->GetTimeSeconds());
	DrawThePit();
	RaiseTheDust();

	TArray<FVector2D> Corners;
	for (const FVector2D& One : {FVector2D(1.0, PitCornerShare), FVector2D(PitCornerShare, 1.0), FVector2D(-PitCornerShare, 1.0), FVector2D(-1.0, PitCornerShare),
								 FVector2D(-1.0, -PitCornerShare), FVector2D(-PitCornerShare, -1.0), FVector2D(PitCornerShare, -1.0), FVector2D(1.0, -PitCornerShare)})
	{
		Corners.Add(One * HalfWidth);
	}

	// WHAT NO ONE SEES STOPS A STEP AT ITS RIM: as high as a wall, so the Warden's charge meets it, and "InvisibleWall", so a
	// shot's Visibility trace passes over. ONE CONVEX BODY AND NOT SEVERAL THAT CROSS: `UWorld::FindTeleportSpot`, which takes
	// a user to its shot and a pulled enemy to its place, adds up the ways out of every body it lies in, and tries that once.
	// AS DEEP AS IT IS HIGH, so that the shortest way out of it leads aside and never down through the floor.
	TArray<FVector> Points;
	for (const FVector2D& Corner : Corners)
	{
		Points.Add(FVector(Corner, -ACataclysmDungeonFloor::WallHeightCm));
		Points.Add(FVector(Corner, ACataclysmDungeonFloor::WallHeightCm));
	}
	Blocker = NewObject<UProceduralMeshComponent>(this, TEXT("PitBlocker"));
	Blocker->bUseComplexAsSimpleCollision = false;
	Blocker->SetCanEverAffectNavigation(false);
	Blocker->SetMobility(EComponentMobility::Movable);
	Blocker->SetHiddenInGame(true);
	// THE OBSTACLE NEVER MOVES, so a body placed once in the world is where it stays.
	Blocker->SetWorldLocation(FVector(GetActorLocation().X, GetActorLocation().Y, FloorZ));
	Blocker->SetCollisionProfileName(PitProfile);
	Blocker->AddCollisionConvexMesh(Points);
	AddInstanceComponent(Blocker);
	Blocker->RegisterComponent();

	UCataclysmPitNavigationBlock* const Hole = NewObject<UCataclysmPitNavigationBlock>(this, TEXT("ObstacleNavigationBlock"));
	for (const FVector2D& Corner : Corners)
	{
		Hole->Corners.Add(FVector2D(GetActorLocation()) + Corner);
	}
	NavBlock = Hole;
}

void ACataclysmFloorObstacle::RaiseTheDust()
{
	const FVector Middle(GetActorLocation().X, GetActorLocation().Y, FloorZ);
	DustRose = {Middle};
	// NOT IN LINE WITH ITS SIDES, nor the same way twice.
	const float Turned = FMath::FRandRange(0.0f, 90.0f);
	for (int32 Each = 0; Each < 4; ++Each)
	{
		DustRose.Add(Middle + FRotator(0.0f, Turned + 90.0f * Each, 0.0f).Vector() * PitDustAsideCm);
	}
	UNiagaraSystem* const System = FCataclysmReadyAssets::Get<UNiagaraSystem>(PitDustPath);
	for (const FVector& Where : DustRose)
	{
		UNiagaraComponent* const Dust = System ? UNiagaraFunctionLibrary::SpawnSystemAtLocation(
			GetWorld(), System, Where, FRotator::ZeroRotator, FVector(PitDustRadiusCm / PitDustMadeForCm), /*bAutoDestroy=*/true,
			/*bAutoActivate=*/false) : nullptr;
		if (Dust)
		{
			// THE EFFECT IS TOLD HOW FAR BELOW IT THE FLOOR LIES, and it starts on it.
			Dust->SetVariableFloat(TEXT("Floor"), 0.0f);
			Dust->Activate(/*bReset=*/true);
		}
	}
}

bool ACataclysmFloorObstacle::IsInThePit(const FVector& Where, float BeyondCm) const
{
	const double Aside = FMath::Abs(Where.X - GetActorLocation().X);
	const double Along = FMath::Abs(Where.Y - GetActorLocation().Y);
	return Kind == ECataclysmObstacleKind::Pit && FMath::Max(Aside, Along) < HalfWidth + BeyondCm
		&& (Aside + Along - HalfWidth * (1.0f + PitCornerShare)) * UE_INV_SQRT_2 < BeyondCm;
}

void ACataclysmFloorObstacle::DrawThePit()
{
	if (Kind != ECataclysmObstacleKind::Pit)
	{
		return;
	}
	if (!PitPicture)
	{
		UMaterialInterface* const Look = FCataclysmReadyAssets::Get<UMaterialInterface>(PitMaterialPath);
		if (!Look)
		{
			return;
		}
		const float Turned = 90.0f * QuarterTurns;
		PitPicture = NewObject<UDecalComponent>(this, TEXT("Pit"));
		PitPicture->SetupAttachment(GetRootComponent());
		// WHERE A SKILL OPENS THE GROUND: over ground that hurts, under every warning and whoever stands beside it.
		PitPicture->SortOrder = FCataclysmEnemyVisuals::BurningGround + 1;
		const float Reach = HalfWidth * ACataclysmGroundLook::PictureReach;
		PitPicture->DecalSize = FVector(ACataclysmGroundLook::HalfThicknessCm, Reach, Reach);
		PitPicture->SetRelativeLocationAndRotation(FVector(0.0, 0.0, FloorZ - GetActorLocation().Z), FRotator(-90.0f, Turned, 0.0f));
		UMaterialInstanceDynamic* const Paint = UMaterialInstanceDynamic::Create(Look, this);
		Paint->SetScalarParameterValue(TEXT("DepthCm"), PitDepthCm);
		Paint->SetScalarParameterValue(TEXT("RadiusCm"), HalfWidth);
		Paint->SetScalarParameterValue(TEXT("Turn"), FMath::DegreesToRadians(Turned));
		Paint->SetScalarParameterValue(TEXT("WarnsAt"), WarnedAt);
		FLinearColor Pale;
		FLinearColor Dark;
		if (UCataclysmElementVisuals::ColoursFor(ObstacleType, /*bOfAnEnemy=*/true, Pale, Dark))
		{
			Paint->SetVectorParameterValue(TEXT("Pale"), Pale);
		}
		PitPicture->SetDecalMaterial(Paint);
		AddInstanceComponent(PitPicture);
		PitPicture->RegisterComponent();
	}
	if (UMaterialInstanceDynamic* const Paint = bRaised ? Cast<UMaterialInstanceDynamic>(PitPicture->GetDecalMaterial()) : nullptr)
	{
		Paint->SetScalarParameterValue(TEXT("BornAt"), FellAt);
	}
}

void ACataclysmFloorObstacle::DrawAs(bool bFullHeight)
{
	using namespace CataclysmFloorObstacle;
	const float Tall = bFullHeight ? ACataclysmDungeonFloor::WallHeightCm : PlateThicknessCm;
	const float Side = HalfWidth * 2.0f;
	Drawn->SetWorldScale3D(FVector(Side / UnitCubeCm, Side / UnitCubeCm, Tall / UnitCubeCm));

	// THE ENGINE CUBE IS CENTRED ON ITS ORIGIN, and the root is the cube, so the actor stands half its height up for
	// the shape to rest on the floor rather than half in it.
	FVector Where = GetActorLocation();
	Where.Z = FloorZ + Tall * 0.5f;
	SetActorLocation(Where, /*bSweep=*/false);

	// COLOURED BY THE ROW'S TYPE, through the same table every element's effects read, so a Celestial pillar's warning
	// is the colour of its Cataclysm. The engine's basic shape material, which the constructor puts on the cube,
	// carries the vector parameter; a type with no colour leaves it as it is. A raised pillar then wears the walls'
	// stone over this (`WearTheWalls`). A pit's cube is hidden: `DrawThePit` draws a pit.
	FLinearColor Primary;
	FLinearColor Secondary;
	if (UCataclysmElementVisuals::ColoursFor(ObstacleType, Primary, Secondary))
	{
		if (UMaterialInstanceDynamic* Paint = Drawn->CreateDynamicMaterialInstance(0))
		{
			Paint->SetVectorParameterValue(TEXT("Color"), Primary);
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
