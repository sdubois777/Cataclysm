// Copyright Stephen Dubois. All Rights Reserved.

#include "Dungeon/CataclysmGraveSoulShard.h"

#include "AbilitySystem/CataclysmDeviceWire.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmTelegraphMarker.h"
#include "Cataclysm.h"
#include "Character/CataclysmGraveGatekeeperCharacter.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Dungeon/CataclysmGraveyardHeadstones.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
	/**
	 * The engine's sphere, 100 cm across, and the telegraph markers' unlit material, found by path so no asset is added.
	 * NAMED FOR THIS FILE: an anonymous namespace is shared by every file of a unity build.
	 */
	const TCHAR* SoulShardMeshPath = TEXT("/Engine/BasicShapes/Sphere.Sphere");
	const TCHAR* SoulShardMaterialPath = TEXT("/Game/Effects/M_TelegraphMarker.M_TelegraphMarker");
	constexpr float SoulShardSphereCm = 100.0f;
}

const TCHAR* ACataclysmGraveSoulShard::NameText = TEXT("Soul shard");
const TCHAR* const ACataclysmGraveSoulShard::ColourHex = TEXT("C8A0FF");

FLinearColor ACataclysmGraveSoulShard::NameColour()
{
	return FLinearColor(FColor::FromHex(ColourHex));
}

ACataclysmGraveSoulShard::ACataclysmGraveSoulShard()
{
	PrimaryActorTick.bCanEverTick = true;

	USceneComponent* Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	Root->SetMobility(EComponentMobility::Movable);
	RootComponent = Root;

	static ConstructorHelpers::FObjectFinder<UStaticMesh> FoundMesh(SoulShardMeshPath);
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> FoundMaterial(SoulShardMaterialPath);
	if (FoundMaterial.Succeeded())
	{
		OrbMaterial = FoundMaterial.Object;
	}

	// NOTHING COLLIDES: the player takes it by distance, as a Reaper Soul is taken, and it flies over everything.
	Orb = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Orb"));
	Orb->SetupAttachment(Root);
	Orb->SetMobility(EComponentMobility::Movable);
	Orb->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Orb->SetGenerateOverlapEvents(false);
	Orb->SetCanEverAffectNavigation(false);
	Orb->SetCastShadow(false);
	Orb->SetRelativeScale3D(FVector(FCataclysmSoulShard::OrbCm / SoulShardSphereCm));
	if (FoundMesh.Succeeded())
	{
		Orb->SetStaticMesh(FoundMesh.Object);
	}
}

ACataclysmGraveSoulShard* ACataclysmGraveSoulShard::KnockOut(ACataclysmGraveGatekeeperCharacter* Boss,
															 const FVector& From, const FVector& Landing)
{
	UWorld* World = IsValid(Boss) ? Boss->GetWorld() : nullptr;
	if (!World)
	{
		return nullptr;
	}
	FActorSpawnParameters Parameters;
	Parameters.Owner = Boss;
	Parameters.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	ACataclysmGraveSoulShard* Shard =
		World->SpawnActor<ACataclysmGraveSoulShard>(From, FRotator::ZeroRotator, Parameters);
	if (!Shard)
	{
		return nullptr;
	}
	Shard->Boss = Boss;
	Shard->From = From;
	Shard->Landing = Landing;
	if (Shard->OrbMaterial)
	{
		if (UMaterialInstanceDynamic* Paint = Shard->Orb->CreateDynamicMaterialInstance(0, Shard->OrbMaterial))
		{
			Paint->SetVectorParameterValue(TEXT("Colour"), NameColour());
			Paint->SetScalarParameterValue(TEXT("Opacity"), 1.0f);
			// DRAWN WHOLE, or the material's band test draws it transparent once the world clock runs.
			ACataclysmTelegraphMarker::DrawWhole(Paint);
		}
	}
	Shard->Wire = ACataclysmDeviceWire::Stretch(World, Shard, From, Boss->GetActorLocation(), ColourHex);
	UE_LOG(LogCataclysm, Log, TEXT("%s knocked a Soul shard out at %s, to land at %s"), *Boss->GetName(),
		   *From.ToCompactString(), *Landing.ToCompactString());
	return Shard;
}

void ACataclysmGraveSoulShard::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Step(DeltaSeconds);
}

void ACataclysmGraveSoulShard::Step(float DeltaSeconds)
{
	using Rule = FCataclysmSoulShard;
	ACataclysmGraveGatekeeperCharacter* ItsBoss = Boss.Get();
	if (!IsValid(ItsBoss) || UCataclysmSkillEffects::IsDead(ItsBoss))
	{
		// ITS BOSS IS GONE: nothing for it to become.
		Destroy();
		return;
	}
	StageSeconds += FMath::Max(0.0f, DeltaSeconds);

	switch (Stage)
	{
	case ECataclysmSoulShardStage::Arcing:
	{
		const float Alpha = FMath::Clamp(StageSeconds / Rule::ArcSeconds, 0.0f, 1.0f);
		SetActorLocation(FMath::Lerp(From, Landing, Alpha) + FVector(0.0f, 0.0f, Rule::ArcHeightAt(Alpha)));
		if (Alpha >= 1.0f)
		{
			// LANDED: the ring under it, whose fill grows over the 3 s it lies (J5), and which goes by itself after them.
			SetActorLocation(Landing);
			Stage = ECataclysmSoulShardStage::Lying;
			StageSeconds = 0.0f;
			Ring = ACataclysmTelegraphMarker::ShowCircle(ItsBoss, Landing, Rule::ReachCm, Rule::LieSeconds);
		}
		break;
	}
	case ECataclysmSoulShardStage::Lying:
		if (StageSeconds >= Rule::LieSeconds)
		{
			if (ACataclysmTelegraphMarker* Lying = Ring.Get())
			{
				Lying->Destroy();
			}
			Stage = ECataclysmSoulShardStage::Flying;
			StageSeconds = 0.0f;
		}
		break;
	case ECataclysmSoulShardStage::Flying:
	{
		// AT THE BOSS AS IT IS NOW, across the ground and at its own height.
		const FVector Now = FCataclysmGraveHarvest::MovedTowards(GetActorLocation(), ItsBoss->GetActorLocation(),
																  Rule::FlyCmPerSecond, DeltaSeconds);
		SetActorLocation(Now);
		if (FVector::Dist2D(Now, ItsBoss->GetActorLocation()) <= Rule::ArrivalCm)
		{
			// IT BECOMES A SOUL, held to four by `SetSouls`.
			const int32 Before = ItsBoss->SoulsHeld();
			ItsBoss->SetSouls(Before + 1);
			UE_LOG(LogCataclysm, Log, TEXT("A Soul shard reached %s: Souls %d to %d"), *ItsBoss->GetName(), Before,
				   ItsBoss->SoulsHeld());
			Destroy();
			return;
		}
		break;
	}
	}
	SpanTheWire();
}

void ACataclysmGraveSoulShard::SpanTheWire()
{
	ACataclysmDeviceWire* Line = Wire.Get();
	const ACataclysmGraveGatekeeperCharacter* ItsBoss = Boss.Get();
	if (Line && ItsBoss)
	{
		Line->Span(GetActorLocation(), ItsBoss->GetActorLocation());
	}
}

void ACataclysmGraveSoulShard::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (ACataclysmDeviceWire* Line = Wire.Get())
	{
		Line->Destroy();
	}
	if (ACataclysmTelegraphMarker* Lying = Ring.Get())
	{
		Lying->Destroy();
	}
	Super::EndPlay(EndPlayReason);
}

int32 ACataclysmGraveSoulShard::TakeShardsNear(AActor* Taker)
{
	UWorld* Around = IsValid(Taker) ? Taker->GetWorld() : nullptr;
	if (!Around || UCataclysmSkillEffects::IsDead(Taker))
	{
		return 0;
	}
	// GATHERED BEFORE ANY IS TAKEN, as the Reaper Soul's are: taking one destroys it.
	const FVector Standing = Taker->GetActorLocation();
	TArray<ACataclysmGraveSoulShard*> Reached;
	for (TActorIterator<ACataclysmGraveSoulShard> It(Around); It; ++It)
	{
		ACataclysmGraveSoulShard* Shard = *It;
		if (IsValid(Shard) && Shard->Stage != ECataclysmSoulShardStage::Arcing
			&& FVector::Dist2D(Shard->GetActorLocation(), Standing) <= FCataclysmSoulShard::ReachCm)
		{
			Reached.Add(Shard);
		}
	}
	for (ACataclysmGraveSoulShard* Shard : Reached)
	{
		UE_LOG(LogCataclysm, Log, TEXT("%s took a Soul shard back"), *Taker->GetName());
		Shard->Destroy();
	}
	return Reached.Num();
}

void ACataclysmGraveSoulShard::ShardsIn(const UWorld* World, const ACataclysmGraveGatekeeperCharacter* Boss,
										TArray<ACataclysmGraveSoulShard*>& Out)
{
	Out.Reset();
	if (!World)
	{
		return;
	}
	for (TActorIterator<ACataclysmGraveSoulShard> It(World); It; ++It)
	{
		ACataclysmGraveSoulShard* Shard = *It;
		if (IsValid(Shard) && (!Boss || Shard->Boss.Get() == Boss))
		{
			Out.Add(Shard);
		}
	}
}
