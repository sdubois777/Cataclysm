// Copyright Stephen Dubois. All Rights Reserved.

#include "Dungeon/CataclysmGraveGraspHand.h"

#include "Character/CataclysmAbominationLooks.h"
#include "Character/CataclysmGraveGatekeeperCharacter.h"
#include "Components/SceneComponent.h"
#include "Engine/World.h"
#include "NiagaraComponent.h"

ACataclysmGraveGraspHand::ACataclysmGraveGraspHand()
{
	PrimaryActorTick.bCanEverTick = false;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent->SetMobility(EComponentMobility::Movable);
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
	if (Hand)
	{
		Hand->Runs = FCataclysmAbominationLooks::Begin(*Hand, FCataclysmAbominationLooks::Runs, At);
	}
	return Hand;
}

void ACataclysmGraveGraspHand::MoveTo(const FVector& At)
{
	SetActorLocation(At);
	FCataclysmAbominationLooks::Move(Runs, At);
}

void ACataclysmGraveGraspHand::EndPlay(const EEndPlayReason::Type Reason)
{
	FCataclysmAbominationLooks::LetGo(Runs);
	Super::EndPlay(Reason);
}
