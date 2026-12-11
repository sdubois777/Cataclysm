// Copyright Stephen Dubois. All Rights Reserved.

#include "Dungeon/CataclysmGraveGraspHand.h"

#include "AbilitySystem/CataclysmTelegraphMarker.h"
#include "Character/CataclysmGraveGatekeeperCharacter.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
	/**
	 * The engine's sphere, 100 cm across, and the telegraph markers' unlit material, found by path so no asset is added,
	 * as the Soul shard's orb is. NAMED FOR THIS FILE: an anonymous namespace is shared by every file of a unity build.
	 */
	const TCHAR* GraveGraspHandMeshPath = TEXT("/Engine/BasicShapes/Sphere.Sphere");
	const TCHAR* GraveGraspHandMaterialPath = TEXT("/Game/Effects/M_TelegraphMarker.M_TelegraphMarker");
	constexpr float GraveGraspHandSphereCm = 100.0f;
}

// A PALE GREEN, the yard's grave light, so it is not read as a Soul shard's violet.
const TCHAR* const ACataclysmGraveGraspHand::ColourHex = TEXT("9CF0C8");

ACataclysmGraveGraspHand::ACataclysmGraveGraspHand()
{
	PrimaryActorTick.bCanEverTick = false;

	USceneComponent* Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	Root->SetMobility(EComponentMobility::Movable);
	RootComponent = Root;

	static ConstructorHelpers::FObjectFinder<UStaticMesh> FoundMesh(GraveGraspHandMeshPath);
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> FoundMaterial(GraveGraspHandMaterialPath);
	if (FoundMaterial.Succeeded())
	{
		OrbMaterial = FoundMaterial.Object;
	}

	// NOTHING COLLIDES: the boss decides what the hand reaches, and it passes over the headstones.
	Orb = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Orb"));
	Orb->SetupAttachment(Root);
	Orb->SetMobility(EComponentMobility::Movable);
	Orb->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Orb->SetGenerateOverlapEvents(false);
	Orb->SetCanEverAffectNavigation(false);
	Orb->SetCastShadow(false);
	Orb->SetRelativeScale3D(FVector(OrbCm / GraveGraspHandSphereCm));
	if (FoundMesh.Succeeded())
	{
		Orb->SetStaticMesh(FoundMesh.Object);
	}
}

ACataclysmGraveGraspHand* ACataclysmGraveGraspHand::Spawn(ACataclysmGraveGatekeeperCharacter* Boss, const FVector& At)
{
	UWorld* World = IsValid(Boss) ? Boss->GetWorld() : nullptr;
	if (!World)
	{
		return nullptr;
	}
	FActorSpawnParameters Parameters;
	Parameters.Owner = Boss;
	Parameters.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	ACataclysmGraveGraspHand* Hand = World->SpawnActor<ACataclysmGraveGraspHand>(At, FRotator::ZeroRotator, Parameters);
	if (Hand && Hand->OrbMaterial)
	{
		if (UMaterialInstanceDynamic* Paint = Hand->Orb->CreateDynamicMaterialInstance(0, Hand->OrbMaterial))
		{
			Paint->SetVectorParameterValue(TEXT("Colour"), FLinearColor(FColor::FromHex(ColourHex)));
			Paint->SetScalarParameterValue(TEXT("Opacity"), 1.0f);
			// DRAWN WHOLE, or the material's band test draws it transparent once the world clock runs.
			ACataclysmTelegraphMarker::DrawWhole(Paint);
		}
	}
	return Hand;
}
