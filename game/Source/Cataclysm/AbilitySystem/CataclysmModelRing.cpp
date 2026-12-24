// Copyright Stephen Dubois. All Rights Reserved.

#include "AbilitySystem/CataclysmModelRing.h"

#include "AbilitySystem/CataclysmSkillEffects.h"
#include "Components/SceneComponent.h"
#include "Engine/World.h"
#include "TimerManager.h"

ACataclysmModelRing* ACataclysmModelRing::Begin(UWorld& World, USceneComponent* On, const FVector& At, float EverySeconds,
												TFunction<void(const FVector& At)> ShowAt)
{
	FActorSpawnParameters Parameters;
	Parameters.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	ACataclysmModelRing* Made = World.SpawnActor<ACataclysmModelRing>(StaticClass(), FTransform(At), Parameters);
	if (!Made)
	{
		return nullptr;
	}
	if (!Made->GetRootComponent())
	{
		// A PLACE TO STAND AT: an actor without a component is always at the middle of the world.
		USceneComponent* Root = NewObject<USceneComponent>(Made);
		Made->SetRootComponent(Root);
		Root->RegisterComponent();
		Root->SetWorldLocation(At);
	}
	Made->Follows = On;
	Made->bFollows = On != nullptr;
	Made->Shows = MoveTemp(ShowAt);
	World.GetTimerManager().SetTimer(Made->Timer, Made, &ACataclysmModelRing::Again, FMath::Max(EverySeconds, 0.05f), /*bLoop=*/true);
	Made->Again();
	return Made;
}

void ACataclysmModelRing::Again()
{
	const USceneComponent* On = Follows.Get();
	if (bFollows && (!On || !IsValid(On->GetOwner()) || UCataclysmSkillEffects::IsDead(On->GetOwner())))
	{
		End();
		return;
	}
	Shows(On ? On->GetComponentLocation() : GetActorLocation());
}

void ACataclysmModelRing::End()
{
	GetWorldTimerManager().ClearTimer(Timer);
	Destroy();
}
