// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "CataclysmCreatureMovement.generated.h"

/**
 * A creature's movement, which keeps the ground it found while the creature stands still. Issue #3032.
 *
 * THE ENGINE SEARCHES THE GROUND UNDER EVERY WALKING CHARACTER IN EVERY FRAME, standing or not. Its own way to stop
 * (`bAlwaysCheckFloor` off) works only on ground that is not movable, and the dungeon's ground is movable for a reason
 * its constructor states. So this asks what the engine's rule cannot: whether the ground is a piece of the dungeon floor
 * that never moves (`ACataclysmDungeonFloor::IsGroundThatStays`), and whether it is still what was found.
 *
 * THE GROUND IS SEARCHED IN THE SAME FRAME AS BEFORE whenever the creature moved or was moved, changed its size, or
 * stands on anything else, and whenever the floor was built again, moved, removed or stopped being solid.
 *
 * AND AT LEAST FIVE TIMES A SECOND ANYWAY, for what none of that announces: something solid raised where the creature
 * stands, which the search finds and the engine then pushes it out of. That is at most 0.2 seconds later than before.
 *
 * ONLY `ACataclysmEnemyCharacter` HAS IT. The player's character and a summoned minion keep the engine's own.
 */
UCLASS()
class CATACLYSM_API UCataclysmCreatureMovement : public UCharacterMovementComponent
{
	GENERATED_BODY()

public:
	/** The longest a standing creature goes without a search. Each creature's own wait is between half of it and all of it,
	 *  so creatures that appeared together do not all search in one frame. */
	static constexpr double LongestWithoutASearchSeconds = 0.2;

	virtual void FindFloor(const FVector& CapsuleLocation, FFindFloorResult& OutFloorResult, bool bCanUseCachedLocation,
						   const FHitResult* DownwardSweepResult = nullptr) const override;

	/** How many times the ground has been searched. For tests. */
	int32 GroundSearchCount() const { return GroundSearches; }

private:
	/** Whether the ground found last is certain to be what a search would find now. */
	bool MayKeepTheGroundFound() const;

	/** Remember what the ground found last depends on, to be compared by `MayKeepTheGroundFound`. */
	void NoteTheGroundFound() const;

	/** The piece found, how often its floor had been built, where it stood, and this creature's radius and half height. */
	mutable TWeakObjectPtr<const UPrimitiveComponent> FoundOn;
	mutable int32 FoundOnBuild = 0;
	mutable FVector FoundOnStoodAt = FVector::ZeroVector;
	mutable FVector2f FoundWithSize = FVector2f::ZeroVector;

	/** The world time from which it searches again whatever else holds. */
	mutable double SearchAgainAtSeconds = 0.0;

	mutable int32 GroundSearches = 0;
};
