// Copyright Stephen Dubois. All Rights Reserved.

#include "Character/CataclysmOneOnOneArena.h"
#include "AbilitySystem/CataclysmEffectPlacement.h"
#include "AbilitySystem/CataclysmElementVisuals.h"
#include "Cataclysm.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/SceneComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "UObject/ConstructorHelpers.h"

const FName ACataclysmOneOnOneArena::PaintedAsType(TEXT("War"));

namespace CataclysmOneOnOneArenaParts
{
	/** The engine's cube, which `ACataclysmTerrain`'s wall is made of too: 100 cm a side. */
	const TCHAR* const OneOnOneSegmentMeshPath = TEXT("/Engine/BasicShapes/Cube.Cube");

	/** The engine's material for its basic shapes, which has the vector parameter "Color". The cube's own has none. */
	const TCHAR* const OneOnOnePaintedMaterialPath = TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial");
	constexpr float OneOnOneCubeSideCm = 100.0f;

	/**
	 * HOW FAR BELOW THE FLOOR A SEGMENT STARTS. A segment standing exactly on the floor leaves the seam between them
	 * for a capsule to catch on, and where no floor is found (a test world has none) the ring stands from the centre's
	 * own height, which is a character's middle; half a metre down covers the lower half of any capsule either way.
	 */
	constexpr float OneOnOneSegmentSinksCm = 50.0f;
}

ACataclysmOneOnOneArena::ACataclysmOneOnOneArena()
{
	PrimaryActorTick.bCanEverTick = false;

	Anchor = CreateDefaultSubobject<USceneComponent>(TEXT("Anchor"));
	SetRootComponent(Anchor);

	Segments = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("Segments"));
	Segments->SetupAttachment(Anchor);
	Segments->SetMobility(EComponentMobility::Movable);

	// BODIES AND NOTHING ELSE. Every channel ignored, then the pawn channel blocked: a character's capsule is a pawn,
	// and a projectile, a spell's trace and the cursor's are not. See the class comment.
	Segments->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	Segments->SetCollisionObjectType(ECC_WorldDynamic);
	Segments->SetCollisionResponseToAllChannels(ECR_Ignore);
	Segments->SetCollisionResponseToChannel(ECC_Pawn, ECR_Block);
	Segments->SetCanEverAffectNavigation(false);

	// `ConstructorHelpers::FObjectFinder` and not `LoadObject`, for the reason `ACataclysmTerrain` records.
	static ConstructorHelpers::FObjectFinder<UStaticMesh> SegmentMesh(
		CataclysmOneOnOneArenaParts::OneOnOneSegmentMeshPath);
	if (SegmentMesh.Succeeded())
	{
		Segments->SetStaticMesh(SegmentMesh.Object);
	}
	// A MATERIAL THAT TAKES A COLOUR, in place of the cube's own grey checker: see `PaintedAsType`.
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> Painted(
		CataclysmOneOnOneArenaParts::OneOnOnePaintedMaterialPath);
	if (Painted.Succeeded())
	{
		Segments->SetMaterial(0, Painted.Object);
	}
}

ACataclysmOneOnOneArena* ACataclysmOneOnOneArena::Raise(AActor* InCarrier, AActor* InPlayer, const FVector& InCentre,
														 float InRadiusCm)
{
	UWorld* World = InCarrier ? InCarrier->GetWorld() : nullptr;
	if (!World || InRadiusCm <= 0.0f)
	{
		return nullptr;
	}

	FActorSpawnParameters Spawn;
	Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	Spawn.Owner = InCarrier;
	ACataclysmOneOnOneArena* Arena = World->SpawnActor<ACataclysmOneOnOneArena>(
		ACataclysmOneOnOneArena::StaticClass(), InCentre, FRotator::ZeroRotator, Spawn);
	if (!Arena)
	{
		return nullptr;
	}
	Arena->Carrier = InCarrier;
	Arena->Player = InPlayer;
	Arena->Centre = InCentre;
	Arena->RadiusCm = InRadiusCm;
	Arena->BuildRing();

	UE_LOG(LogCataclysm, Display, TEXT("%s raised a 1 On 1 arena of %.0f m round (%.0f, %.0f, %.0f) with %s."),
		   *GetNameSafe(InCarrier), InRadiusCm / 100.0f, InCentre.X, InCentre.Y, InCentre.Z, *GetNameSafe(InPlayer));
	return Arena;
}

void ACataclysmOneOnOneArena::BuildRing()
{
	using namespace CataclysmOneOnOneArenaParts;
	if (!Segments || !Segments->GetStaticMesh())
	{
		UE_LOG(LogCataclysm, Warning, TEXT("A 1 On 1 arena could not be raised: the cube at '%s' did not load."),
			   OneOnOneSegmentMeshPath);
		return;
	}

	// ON THE FLOOR UNDER THE CENTRE, and at the centre's own height where none is found.
	const FVector Floor = CataclysmEffectPlacement::OnTheFloor(this, Centre);
	const float BaseZ = Floor.Z - OneOnOneSegmentSinksCm;
	const float HeightCm = SegmentHeightCm + OneOnOneSegmentSinksCm;

	// EACH SEGMENT A CHORD OF THE CIRCLE, a little longer than the chord so neighbours overlap and no seam opens.
	const float Step = 2.0f * PI / SegmentCount;
	const float ChordCm = 2.0f * RadiusCm * FMath::Sin(Step * 0.5f) + SegmentThicknessCm;
	for (int32 Index = 0; Index < SegmentCount; ++Index)
	{
		const float Angle = Step * Index;
		const FVector Out(FMath::Cos(Angle), FMath::Sin(Angle), 0.0f);
		const FVector Middle(Centre.X + Out.X * RadiusCm, Centre.Y + Out.Y * RadiusCm, BaseZ + HeightCm * 0.5f);
		// THE SEGMENT LIES ALONG THE TANGENT, so its long side is the chord.
		const FRotator Facing(0.0f, FMath::RadiansToDegrees(Angle) + 90.0f, 0.0f);
		const FVector Scale(ChordCm / OneOnOneCubeSideCm, SegmentThicknessCm / OneOnOneCubeSideCm,
							HeightCm / OneOnOneCubeSideCm);
		Segments->AddInstance(FTransform(Facing, Middle, Scale), /*bWorldSpace=*/true);
	}

	// IN WAR'S COLOUR, through the table every element's effects read.
	FLinearColor Primary;
	FLinearColor Secondary;
	if (UCataclysmElementVisuals::ColoursFor(PaintedAsType, Primary, Secondary))
	{
		if (UMaterialInstanceDynamic* const Paint = Segments->CreateDynamicMaterialInstance(0))
		{
			Paint->SetVectorParameterValue(TEXT("Color"), Primary);
		}
	}
}

ACataclysmOneOnOneArena* ACataclysmOneOnOneArena::Holding(const AActor* Character)
{
	UWorld* World = Character ? Character->GetWorld() : nullptr;
	if (!World)
	{
		return nullptr;
	}
	for (TActorIterator<ACataclysmOneOnOneArena> It(World); It; ++It)
	{
		ACataclysmOneOnOneArena* Arena = *It;
		if (IsValid(Arena) && (Arena->Carrier.Get() == Character || Arena->Player.Get() == Character))
		{
			return Arena;
		}
	}
	return nullptr;
}

bool ACataclysmOneOnOneArena::IsInside(const FVector& Point) const
{
	return FVector::Dist2D(Point, Centre) <= RadiusCm;
}

bool ACataclysmOneOnOneArena::WouldBeLeft(const AActor* Character, const FVector& Point)
{
	UWorld* World = Character ? Character->GetWorld() : nullptr;
	if (!World)
	{
		return false;
	}
	for (TActorIterator<ACataclysmOneOnOneArena> It(World); It; ++It)
	{
		const ACataclysmOneOnOneArena* Arena = *It;
		if (IsValid(Arena) && (Arena->Carrier.Get() == Character || Arena->Player.Get() == Character)
			&& Arena->IsInside(Character->GetActorLocation()) && !Arena->IsInside(Point))
		{
			return true;
		}
	}
	return false;
}

void ACataclysmOneOnOneArena::Lower()
{
	if (IsValid(this) && !IsActorBeingDestroyed())
	{
		UE_LOG(LogCataclysm, Display, TEXT("The 1 On 1 arena of %s came down."), *GetNameSafe(Carrier.Get()));
		Destroy();
	}
}
