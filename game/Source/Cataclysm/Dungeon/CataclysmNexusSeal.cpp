// Copyright Stephen Dubois. All Rights Reserved.

#include "Dungeon/CataclysmNexusSeal.h"

#include "AbilitySystem/CataclysmTelegraphMarker.h"
#include "Dungeon/CataclysmDungeonFloor.h"
#include "Dungeon/CataclysmRoundMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "ProceduralMeshComponent.h"
#include "UObject/ConstructorHelpers.h"

const TCHAR* const ACataclysmNexusSeal::LitColourHex = TEXT("EFE4FF");

ACataclysmNexusSeal::ACataclysmNexusSeal()
{
	PrimaryActorTick.bCanEverTick = false;

	Drawn = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("Seal"));
	RootComponent = Drawn;
	Drawn->SetMobility(EComponentMobility::Movable);
	Drawn->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Drawn->SetCollisionProfileName(TEXT("NoCollision"));
	Drawn->SetGenerateOverlapEvents(false);
	Drawn->SetCanEverAffectNavigation(false);
	Drawn->SetCastShadow(false);
	Drawn->SetTranslucentSortPriority(DrawnBeforeMarkers);

	static ConstructorHelpers::FObjectFinder<UMaterialInterface> Marker(
		TEXT("/Game/Effects/M_TelegraphMarker.M_TelegraphMarker"));
	if (Marker.Succeeded())
	{
		Paint = Marker.Object;
	}
}

ACataclysmNexusSeal* ACataclysmNexusSeal::Raise(UWorld* World, const ACataclysmDungeonFloor& Floor, int32 Which)
{
	if (!World)
	{
		return nullptr;
	}
	FActorSpawnParameters Spawn;
	Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	ACataclysmNexusSeal* Seal = World->SpawnActor<ACataclysmNexusSeal>(
		ACataclysmNexusSeal::StaticClass(), Floor.NexusSealMiddle(Which), FRotator::ZeroRotator, Spawn);
	if (!Seal)
	{
		return nullptr;
	}
	Seal->Index = Which;

	FCataclysmRoundMesh Glow;
	const int32 Sides = ACataclysmDungeonFloor::NexusRoomSides;
	CataclysmRoundMesh::AddFlatArc(Glow, 0.0, RadiusCm, 0.0, 360.0, DrawnHeightCm, Sides);
	FCataclysmRoundMesh Lines;
	CataclysmRoundMesh::AddFlatArc(Lines, RadiusCm - RimWidthCm, RadiusCm, 0.0, 360.0, DrawnHeightCm, Sides);
	CataclysmRoundMesh::AddFlatArc(Lines, RingRadiusCm - RingWidthCm, RingRadiusCm, 0.0, 360.0, DrawnHeightCm, Sides);
	CataclysmRoundMesh::AddFlatArc(Lines, 0.0, MiddleRadiusCm, 0.0, 360.0, DrawnHeightCm, Sides);

	const TArray<FColor> NoColours;
	const TArray<FProcMeshTangent> NoTangents;
	Seal->Drawn->CreateMeshSection(GlowSection, Glow.Positions, Glow.Triangles, Glow.Normals, Glow.UVs, NoColours,
								   NoTangents, /*bCreateCollision=*/false);
	Seal->Drawn->CreateMeshSection(LinesSection, Lines.Positions, Lines.Triangles, Lines.Normals, Lines.UVs, NoColours,
								   NoTangents, /*bCreateCollision=*/false);
	for (const int32 Section : {GlowSection, LinesSection})
	{
		UMaterialInstanceDynamic* Made = Seal->Paint ? UMaterialInstanceDynamic::Create(Seal->Paint, Seal) : nullptr;
		if (Made)
		{
			Made->SetVectorParameterValue(TEXT("Colour"), FLinearColor(FColor::FromHex(LitColourHex)));
			Made->SetScalarParameterValue(TEXT("Opacity"), Section == GlowSection ? GlowOpacity : 1.0f);
			// DRAWN WHOLE, or the material's band test draws it transparent once the world clock runs.
			ACataclysmTelegraphMarker::DrawWhole(Made);
			Seal->Drawn->SetMaterial(Section, Made);
		}
	}
	return Seal;
}

ACataclysmNexusSeal* ACataclysmNexusSeal::Under(const UWorld* World, const FVector& Where)
{
	if (World)
	{
		for (TActorIterator<ACataclysmNexusSeal> It(World); It; ++It)
		{
			if (FVector::DistSquared2D(It->GetActorLocation(), Where) <= FMath::Square(RadiusCm))
			{
				return *It;
			}
		}
	}
	return nullptr;
}
