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
	// IT TICKS WHILE IT FLASHES and at no other time.
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;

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
			// DRAWN WHOLE, or the material's band test draws it transparent once the world clock runs.
			ACataclysmTelegraphMarker::DrawWhole(Made);
			Seal->Drawn->SetMaterial(Section, Made);
		}
	}
	Seal->Draw();
	return Seal;
}

void ACataclysmNexusSeal::Draw()
{
	const float Glow = !bLit ? 0.0f
		: Warns == EWarning::Flashing ? FlashAt(FlashedFor)
		: Warns == EWarning::Bright ? BrightOpacity
									: GlowOpacity;
	for (const int32 Section : {GlowSection, LinesSection})
	{
		if (UMaterialInstanceDynamic* Made = Cast<UMaterialInstanceDynamic>(Drawn->GetMaterial(Section)))
		{
			Made->SetScalarParameterValue(TEXT("Opacity"),
										  Section == GlowSection ? Glow : (bLit ? 1.0f : DarkLinesOpacity));
		}
	}
	Drawn->SetMeshSectionVisible(GlowSection, bLit);
}

float ACataclysmNexusSeal::FlashAt(float Seconds)
{
	const float Swell = 0.5f - 0.5f * FMath::Cos(UE_TWO_PI * FlashesPerSecond * Seconds);
	return FMath::Lerp(GlowOpacity, BrightOpacity, Swell);
}

void ACataclysmNexusSeal::SetLit(bool bNowLit)
{
	bLit = bNowLit;
	Draw();
}

void ACataclysmNexusSeal::Warn(EWarning Now)
{
	Warns = Now;
	FlashedFor = 0.0f;
	SetActorTickEnabled(Now == EWarning::Flashing);
	Draw();
}

void ACataclysmNexusSeal::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	FlashedFor += DeltaSeconds;
	Draw();
}

TArray<ACataclysmNexusSeal*> ACataclysmNexusSeal::AllIn(const UWorld* World)
{
	TArray<ACataclysmNexusSeal*> Seals;
	if (World)
	{
		for (TActorIterator<ACataclysmNexusSeal> It(World); It; ++It)
		{
			Seals.Add(*It);
		}
	}
	Seals.Sort([](const ACataclysmNexusSeal& One, const ACataclysmNexusSeal& Other) { return One.Index < Other.Index; });
	return Seals;
}

ACataclysmNexusSeal* ACataclysmNexusSeal::Nearest(const TArray<ACataclysmNexusSeal*>& Seals, const FVector& Where)
{
	ACataclysmNexusSeal* Best = nullptr;
	double BestAway = 0.0;
	for (ACataclysmNexusSeal* Seal : Seals)
	{
		const double Away = FVector::DistSquared2D(Seal->GetActorLocation(), Where);
		if (!Best || Away < BestAway)
		{
			Best = Seal;
			BestAway = Away;
		}
	}
	return Best;
}

ACataclysmNexusSeal* ACataclysmNexusSeal::Under(const UWorld* World, const FVector& Where)
{
	// NO TWO SEALS TOUCH, so the nearest is the only one that can hold it.
	ACataclysmNexusSeal* Seal = Nearest(AllIn(World), Where);
	return Seal && FVector::DistSquared2D(Seal->GetActorLocation(), Where) <= FMath::Square(RadiusCm) ? Seal : nullptr;
}

bool ACataclysmNexusSeal::IsSafe(const UWorld* World, const FVector& Where)
{
	const ACataclysmNexusSeal* Seal = Under(World, Where);
	return Seal && Seal->IsLit();
}
