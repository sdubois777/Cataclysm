// Copyright Stephen Dubois. All Rights Reserved.

#include "AbilitySystem/CataclysmRecallMarker.h"

// For `DrawWhole`, which every mesh drawn with the marker material needs.
#include "AbilitySystem/CataclysmTelegraphMarker.h"
#include "Character/CataclysmCharacterBase.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
	/** Engine content and the marker material, found by path as `ACataclysmRemainsMarker` finds its own. Named for this
	 *  file: a unity build joins `.cpp` files, so a name in an anonymous namespace must be unique to the module. */
	const TCHAR* RecallMarkerDiscMeshPath = TEXT("/Engine/BasicShapes/Cylinder.Cylinder");
	const TCHAR* RecallMarkerMaterialPath = TEXT("/Game/Effects/M_TelegraphMarker.M_TelegraphMarker");
	const TCHAR* RecallMarkerColourParameter = TEXT("Colour");
	const TCHAR* RecallMarkerOpacityParameter = TEXT("Opacity");
}

FLinearColor ACataclysmRecallMarker::DiscColour()
{
	return FLinearColor::FromSRGBColor(FColor(0xFF, 0x7A, 0x1A));
}

ACataclysmRecallMarker::ACataclysmRecallMarker()
{
	PrimaryActorTick.bCanEverTick = false;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));

	Disc = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Disc"));
	Disc->SetupAttachment(RootComponent);
	Disc->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Disc->SetCastShadow(false);

	static ConstructorHelpers::FObjectFinder<UStaticMesh> FoundDisc(RecallMarkerDiscMeshPath);
	if (FoundDisc.Succeeded())
	{
		DiscMesh = FoundDisc.Object;
		Disc->SetStaticMesh(DiscMesh);
	}
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> FoundMaterial(RecallMarkerMaterialPath);
	if (FoundMaterial.Succeeded())
	{
		DiscMaterial = FoundMaterial.Object;
	}
	Disc->SetRelativeScale3D(FVector(DiscWidthCm / ACataclysmCharacterBase::BasicShapeSize,
									 DiscWidthCm / ACataclysmCharacterBase::BasicShapeSize,
									 DiscHeightCm / ACataclysmCharacterBase::BasicShapeSize));
}

ACataclysmRecallMarker* ACataclysmRecallMarker::DrawAt(UWorld* World, AActor* LeftBy, const FVector& Where,
													   float FloorBelowCm, float Seconds)
{
	if (!World || Seconds <= 0.0f)
	{
		return nullptr;
	}
	FActorSpawnParameters Parameters;
	Parameters.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	Parameters.Owner = LeftBy;
	ACataclysmRecallMarker* Drawn = World->SpawnActor<ACataclysmRecallMarker>(Where, FRotator::ZeroRotator, Parameters);
	if (!Drawn)
	{
		return nullptr;
	}
	Drawn->ShowDisc(FloorBelowCm);
	Drawn->SetLifeSpan(Seconds);
	return Drawn;
}

void ACataclysmRecallMarker::ShowDisc(float FloorBelowCm)
{
	if (!Disc)
	{
		return;
	}
	Disc->SetRelativeLocation(FVector(0.0f, 0.0f, -FloorBelowCm + DiscHeightCm * 0.5f));
	if (DiscMaterial)
	{
		if (UMaterialInstanceDynamic* Paint = Disc->CreateDynamicMaterialInstance(0, DiscMaterial))
		{
			Paint->SetVectorParameterValue(RecallMarkerColourParameter, DiscColour());
			Paint->SetScalarParameterValue(RecallMarkerOpacityParameter, 1.0f);
			// DRAWN WHOLE: told only a colour and an opacity, the marker material's band test draws the disc fully
			// transparent once the world clock passes a ten-thousandth of a second. See `DrawWhole`.
			ACataclysmTelegraphMarker::DrawWhole(Paint);
		}
	}
}
