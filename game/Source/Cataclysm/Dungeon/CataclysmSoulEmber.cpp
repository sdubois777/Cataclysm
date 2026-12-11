// Copyright Stephen Dubois. All Rights Reserved.

#include "Dungeon/CataclysmSoulEmber.h"

#include "AbilitySystem/CataclysmParticleEffect.h"
#include "AbilitySystem/CataclysmTelegraphMarker.h"
#include "Particles/ParticleSystemComponent.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Dungeon/CataclysmGraveyardHeadstones.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
	/**
	 * The engine's sphere, 100 cm across, and the telegraph markers' unlit material, found by path so no asset is added,
	 * as the Grave Grasp hand's are. NAMED FOR THIS FILE: an anonymous namespace is shared by every file of a unity build.
	 */
	const TCHAR* SoulEmberMeshPath = TEXT("/Engine/BasicShapes/Sphere.Sphere");
	const TCHAR* SoulEmberMaterialPath = TEXT("/Game/Effects/M_TelegraphMarker.M_TelegraphMarker");
	constexpr float SoulEmberSphereCm = 100.0f;
}

const TCHAR* const ACataclysmSoulEmber::ColourHex = TEXT("9CF0C8");

const TCHAR* const ACataclysmSoulEmber::EffectPath =
	TEXT("/Game/ParagonSevarog/FX/Particles/Abilities/SoulStackPassive/FX/P_SoulStageEmbers.P_SoulStageEmbers");

ACataclysmSoulEmber::ACataclysmSoulEmber()
{
	PrimaryActorTick.bCanEverTick = true;

	USceneComponent* Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	Root->SetMobility(EComponentMobility::Movable);
	RootComponent = Root;

	static ConstructorHelpers::FObjectFinder<UStaticMesh> FoundMesh(SoulEmberMeshPath);
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> FoundMaterial(SoulEmberMaterialPath);
	if (FoundMaterial.Succeeded())
	{
		OrbMaterial = FoundMaterial.Object;
	}

	// NOTHING COLLIDES: it passes over the headstones and through everyone.
	Orb = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Orb"));
	Orb->SetupAttachment(Root);
	Orb->SetMobility(EComponentMobility::Movable);
	Orb->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Orb->SetGenerateOverlapEvents(false);
	Orb->SetCanEverAffectNavigation(false);
	Orb->SetCastShadow(false);
	Orb->SetRelativeScale3D(FVector(FCataclysmDeathBossAttacks::EmberOrbCm / SoulEmberSphereCm));
	if (FoundMesh.Succeeded())
	{
		Orb->SetStaticMesh(FoundMesh.Object);
	}
}

ACataclysmSoulEmber* ACataclysmSoulEmber::Spawn(AActor* Owner, const FVector& From, const FVector& To,
												 float FlightSeconds)
{
	UWorld* World = IsValid(Owner) ? Owner->GetWorld() : nullptr;
	if (!World)
	{
		return nullptr;
	}
	FActorSpawnParameters Parameters;
	Parameters.Owner = Owner;
	Parameters.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	ACataclysmSoulEmber* Ember = World->SpawnActor<ACataclysmSoulEmber>(From, FRotator::ZeroRotator, Parameters);
	if (!Ember)
	{
		return nullptr;
	}
	Ember->From = From;
	Ember->To = To;
	Ember->StartSeconds = World->GetTimeSeconds();
	Ember->FlightSeconds = FMath::Max(0.0f, FlightSeconds);
	if (Ember->OrbMaterial)
	{
		if (UMaterialInstanceDynamic* Paint = Ember->Orb->CreateDynamicMaterialInstance(0, Ember->OrbMaterial))
		{
			Paint->SetVectorParameterValue(TEXT("Colour"), FLinearColor(FColor::FromHex(ColourHex)));
			Paint->SetScalarParameterValue(TEXT("Opacity"), 1.0f);
			// DRAWN WHOLE, or the material's band test draws it transparent once the world clock runs.
			ACataclysmTelegraphMarker::DrawWhole(Paint);
		}
	}
	// THE PACK'S EMBERS, AND THE ORB HIDDEN UNDER THEM; without the pack, the orb.
	Ember->EmberEffect = FCataclysmParticleEffect::Attach(Ember->GetRootComponent(), EffectPath, FVector::ZeroVector);
	if (Ember->EmberEffect)
	{
		Ember->Orb->SetVisibility(false);
	}
	return Ember;
}

void ACataclysmSoulEmber::PlaceAt(double NowSeconds)
{
	const double Gone = NowSeconds - StartSeconds;
	if (FlightSeconds <= 0.0f || Gone >= FlightSeconds)
	{
		SetActorLocation(To);
		Destroy();
		return;
	}
	const float Share = static_cast<float>(FMath::Max(0.0, Gone) / FlightSeconds);
	SetActorLocation(FMath::Lerp(From, To, Share));
}

void ACataclysmSoulEmber::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (const UWorld* World = GetWorld())
	{
		PlaceAt(World->GetTimeSeconds());
	}
}
