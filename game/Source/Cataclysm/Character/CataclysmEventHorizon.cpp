// Copyright Stephen Dubois. All Rights Reserved.

#include "Character/CataclysmEventHorizon.h"

#include "AbilitySystem/CataclysmMovement.h"
#include "AbilitySystem/CataclysmElementVisuals.h"
#include "AbilitySystem/CataclysmParticleEffect.h"
#include "AbilitySystem/CataclysmTelegraphMarker.h"
#include "Cataclysm.h"
#include "Character/CataclysmVoidModifiers.h"
#include "Components/SceneComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Items/CataclysmDroppedItem.h"

namespace CataclysmEventHorizonParts
{
	/** From the owned pack AbsorbtionFX, whose folder's name is spelled so. Where it is absent the ring alone is drawn. */
	const TCHAR* const HoleEffectPath = TEXT("/Game/AbsorbtionFX/FX/NS_Absorption_Black.NS_Absorption_Black");
	const FVector HoleEffectAbove(0.0f, 0.0f, 60.0f);

	const TCHAR* const HoleRingFallbackHex = TEXT("9B30FF");
}

ACataclysmEventHorizon::ACataclysmEventHorizon()
{
	PrimaryActorTick.bCanEverTick = true;
	Anchor = CreateDefaultSubobject<USceneComponent>(TEXT("Anchor"));
	SetRootComponent(Anchor);
}

ACataclysmEventHorizon* ACataclysmEventHorizon::Open(UWorld* World, const FVector& Where)
{
	using namespace CataclysmEventHorizonParts;

	if (!World)
	{
		return nullptr;
	}
	FActorSpawnParameters Spawn;
	Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	ACataclysmEventHorizon* Hole = World->SpawnActor<ACataclysmEventHorizon>(
		ACataclysmEventHorizon::StaticClass(), Where, FRotator::ZeroRotator, Spawn);
	if (!Hole)
	{
		return nullptr;
	}
	// THE RING IS HOW FAR IT REACHES, drawn whether or not the effect is there.
	FLinearColor Primary;
	FLinearColor Secondary;
	const FString Hex = UCataclysmElementVisuals::ColoursFor(FCataclysmVoidModifiers::VoidType, Primary, Secondary)
		? Primary.ToFColor(/*bSRGB=*/true).ToHex() : FString(HoleRingFallbackHex);
	Hole->Ring = ACataclysmTelegraphMarker::ShowAuraRing(Hole, Where, FCataclysmVoidModifiers::EventHorizonRadiusCm,
														 *Hex);
	FCataclysmParticleEffect::Attach(Hole->Anchor, HoleEffectPath, HoleEffectAbove);
	return Hole;
}

void ACataclysmEventHorizon::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Step(DeltaSeconds);
}

bool ACataclysmEventHorizon::Step(float Seconds)
{
	if (bClosed)
	{
		return false;
	}
	const FVector Middle = GetActorLocation();
	if (!bLooked)
	{
		bLooked = true;
		for (TActorIterator<ACataclysmDroppedItem> It(GetWorld()); It; ++It)
		{
			if (IsValid(*It)
				&& FVector::Dist2D(It->GetActorLocation(), Middle) <= FCataclysmVoidModifiers::EventHorizonRadiusCm)
			{
				Drawn.Add({*It, It->GetActorLocation()});
			}
		}
	}

	SecondsOpen += FMath::Max(0.0f, Seconds);
	const float Share = FMath::Clamp(SecondsOpen / FCataclysmVoidModifiers::EventHorizonSeconds, 0.0f, 1.0f);
	const bool bCloses = Share >= 1.0f;
	for (const FDrawnDrop& One : Drawn)
	{
		ACataclysmDroppedItem* Drop = One.Drop.Get();
		if (!Drop)
		{
			// THE PLAYER HAS IT.
			continue;
		}
		if (bCloses)
		{
			UE_LOG(LogCataclysm, Log, TEXT("Event Horizon destroyed %s."), *Drop->DisplayName);
			Drop->Destroy();
			++Destroyed;
			continue;
		}
		// ALONG THE FLOOR, at the height it lay at.
		Drop->SetActorLocation(FVector(FMath::Lerp(One.From.X, Middle.X, static_cast<double>(Share)),
									   FMath::Lerp(One.From.Y, Middle.Y, static_cast<double>(Share)), One.From.Z));
	}
	if (bCloses)
	{
		bClosed = true;
		Destroy();
		return false;
	}
	return true;
}

void ACataclysmEventHorizon::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (ACataclysmTelegraphMarker* Drawing = Ring.Get())
	{
		Drawing->Dismiss();
	}
	Ring.Reset();
	// ENDED BEFORE IT CLOSED, WHAT IT WAS DRAWING LIES WHERE IT GOT TO, and never over a town's depth.
	if (!bClosed && EndPlayReason == EEndPlayReason::Destroyed)
	{
		for (const FDrawnDrop& One : Drawn)
		{
			if (ACataclysmDroppedItem* Drop = One.Drop.Get())
			{
				Drop->SetActorLocation(UCataclysmMovement::NearestGround(GetWorld(), Drop->GetActorLocation(), 40.0f));
			}
		}
	}
	Super::EndPlay(EndPlayReason);
}
