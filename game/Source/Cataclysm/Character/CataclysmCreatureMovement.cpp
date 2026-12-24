// Copyright Stephen Dubois. All Rights Reserved.

#include "Character/CataclysmCreatureMovement.h"

#include "Components/CapsuleComponent.h"
#include "Components/PrimitiveComponent.h"
#include "Dungeon/CataclysmDungeonFloor.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "HAL/IConsoleManager.h"

static TAutoConsoleVariable<int32> CVarKeepTheGroundFound(
	TEXT("Cataclysm.KeepTheGroundFound"), 1,
	TEXT("1: a creature standing still on the dungeon floor keeps the ground it found. 0: it searches in every frame, as "
		 "the engine does. For measuring, issue #3032."),
	ECVF_Default);

namespace
{
	/** The dungeon floor this piece belongs to, when it is one of the pieces of it that never move. */
	const ACataclysmDungeonFloor* FloorOfGroundThatStays(const UPrimitiveComponent* Piece)
	{
		const ACataclysmDungeonFloor* Floor = Piece ? Cast<ACataclysmDungeonFloor>(Piece->GetOwner()) : nullptr;
		return Floor && Floor->IsGroundThatStays(Piece) ? Floor : nullptr;
	}

	FVector2f SizeOfCapsule(const ACharacter* Character)
	{
		FVector2f Size = FVector2f::ZeroVector;
		if (const UCapsuleComponent* Capsule = Character ? Character->GetCapsuleComponent() : nullptr)
		{
			Capsule->GetScaledCapsuleSize(Size.X, Size.Y);
		}
		return Size;
	}
}

void UCataclysmCreatureMovement::FindFloor(const FVector& CapsuleLocation, FFindFloorResult& OutFloorResult,
										   bool bCanUseCachedLocation, const FHitResult* DownwardSweepResult) const
{
	// THE ENGINE SAYS WHETHER THE CREATURE STAYED WHERE IT WAS: `bCanUseCachedLocation` is false for any step it took, and
	// `bForceNextFloorCheck` is set when something else moved it since its last update (`PerformMovement`).
	if (bCanUseCachedLocation && MayKeepTheGroundFound())
	{
		OutFloorResult = CurrentFloor;
		return;
	}

	Super::FindFloor(CapsuleLocation, OutFloorResult, bCanUseCachedLocation, DownwardSweepResult);
	++GroundSearches;

	// ONLY A SEARCH FOR THE GROUND IT STANDS ON. The engine also asks about places it might step to.
	if (&OutFloorResult == &CurrentFloor)
	{
		NoteTheGroundFound();
	}
}

bool UCataclysmCreatureMovement::MayKeepTheGroundFound() const
{
	const UWorld* World = GetWorld();
	if (!World || !HasValidData() || !UpdatedComponent->IsQueryCollisionEnabled() || !IsMovingOnGround()
		|| bForceNextFloorCheck || bJustTeleported || !CurrentFloor.IsWalkableFloor()
		|| World->GetTimeSeconds() >= SearchAgainAtSeconds || CVarKeepTheGroundFound.GetValueOnGameThread() == 0)
	{
		return false;
	}

	const UPrimitiveComponent* Piece = CurrentFloor.HitResult.Component.Get();
	const ACataclysmDungeonFloor* Floor = FloorOfGroundThatStays(Piece);
	return Floor && Piece == FoundOn.Get() && Piece->IsRegistered() && Floor->BuildGeneration() == FoundOnBuild
		&& Piece->GetComponentLocation() == FoundOnStoodAt && Piece->IsQueryCollisionEnabled()
		&& Piece->GetCollisionResponseToChannel(UpdatedComponent->GetCollisionObjectType()) == ECR_Block
		&& SizeOfCapsule(CharacterOwner) == FoundWithSize;
}

void UCataclysmCreatureMovement::NoteTheGroundFound() const
{
	const UPrimitiveComponent* Piece = CurrentFloor.HitResult.Component.Get();
	const ACataclysmDungeonFloor* Floor = FloorOfGroundThatStays(Piece);
	FoundOn = Floor ? Piece : nullptr;
	if (!Floor)
	{
		return;
	}
	FoundOnBuild = Floor->BuildGeneration();
	FoundOnStoodAt = Piece->GetComponentLocation();
	FoundWithSize = SizeOfCapsule(CharacterOwner);

	// EACH CREATURE'S OWN WAIT, from its object number, so those that appeared together spread out.
	const double Share = 0.5 + 0.5 * FMath::Frac(GetUniqueID() * 0.6180339887498949);
	const UWorld* World = GetWorld();
	SearchAgainAtSeconds = (World ? World->GetTimeSeconds() : 0.0) + LongestWithoutASearchSeconds * Share;
}
