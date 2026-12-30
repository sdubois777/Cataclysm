// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "CataclysmOneOnOneArena.generated.h"

class UInstancedStaticMeshComponent;
class USceneComponent;

/**
 * The ring War's 1 On 1 raises round a carrier and one player. 2026-12-03, the owner's rulings in `docs/DECISIONS.md`
 * ("1 On 1 is ruled").
 *
 * A WALL THAT STOPS BODIES AND NOTHING ELSE. Its segments block the pawn channel and ignore every other, so walking and
 * every movement skill that sweeps stop at it, both ways and for every character, while projectiles, spells and the
 * cursor pass through. The owner: "Trapped in the arena unless you have a movement ability that lets you move through
 * walls". A move that places its character without a sweep -- trading places with a minion, the grave swap, Shadow Step
 * behind a creature -- crosses it, as it crosses any wall. NO LIST OF SKILLS: every move answers by how it already moves.
 *
 * BUT A MOVE THE PLAYER DID NOT CHOOSE NEVER TAKES THEM OUT, ruled by the coordinating session on 2026-12-21: one that
 * places its character without a sweep asks `WouldBeLeft` first (`UCataclysmMovement::AutomaticMoveMayEndAt`, which names
 * them). Until then a kill's or a stab's step beside or behind a creature, a row's random teleport and Phylactery's
 * revival crossed it.
 *
 * NO MOVE-IGNORE BIT ON ITS SEGMENTS. A charge that passes through enemies sets the hostile-body bit in its capsule's
 * move-ignore mask (`ACataclysmCharacterBase::SetMovesThroughHostiles`), which only a body carrying that bit answers;
 * these carry none, so such a charge stops here too.
 *
 * NOT ON THE NAVIGATION MESH (`SetCanEverAffectNavigation(false)`): a random teleport's point is a navigation point,
 * and the ring stands for seconds.
 *
 * It holds who it was raised for and where; `UCataclysmEnemyModifiers` decides when it stands and when it ends.
 */
UCLASS(NotBlueprintable)
class CATACLYSM_API ACataclysmOneOnOneArena : public AActor
{
	GENERATED_BODY()

public:
	ACataclysmOneOnOneArena();

	/**
	 * Raises a ring of `RadiusCm` round `Centre`, on the floor at the centre's height, for `Carrier` and `Player`.
	 * Null with no world or no carrier.
	 */
	static ACataclysmOneOnOneArena* Raise(AActor* Carrier, AActor* Player, const FVector& Centre, float RadiusCm);

	/** The arena standing that holds `Character`, as its carrier or as its player; null when none does. */
	static ACataclysmOneOnOneArena* Holding(const AActor* Character);

	/** Whether `Point` is inside the ring, measured along the floor from its centre. */
	bool IsInside(const FVector& Point) const;

	/**
	 * Whether going to `Point` would take `Character` out of an arena that holds it and that it is inside: every arena
	 * standing is asked, since two carriers can each have raised one. Asked by a move the player did not choose
	 * (`UCataclysmMovement::AutomaticMoveMayEndAt`), 2026-12-21; no move the player presses a button for asks it.
	 */
	static bool WouldBeLeft(const AActor* Character, const FVector& Point);

	/** Takes the ring away. Safe to call twice. */
	void Lower();

	/** How many segments make the ring, and their size. The segments overlap at their ends, so no gap opens. */
	static constexpr int32 SegmentCount = 32;
	static constexpr float SegmentThicknessCm = 30.0f;
	static constexpr float SegmentHeightCm = 250.0f;

	/**
	 * What the ring is painted as: War's colour, on a material that takes one. NOT THE STONE OF THE FLOOR'S WALLS, which
	 * a pillar a rule raises wears: shots and spells pass through this ring, and stone would say they do not. Its own
	 * look, crossed pikes, is approved and not built. Until 2026-12-30 it wore the cube's own material, the engine's
	 * grey checker.
	 */
	static const FName PaintedAsType;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Cataclysm|One On One")
	TObjectPtr<USceneComponent> Anchor;

	/** The ring's segments: one stretched cube each, as `ACataclysmTerrain`'s wall is one. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Cataclysm|One On One")
	TObjectPtr<UInstancedStaticMeshComponent> Segments;

	TWeakObjectPtr<AActor> Carrier;
	TWeakObjectPtr<AActor> Player;
	FVector Centre = FVector::ZeroVector;
	float RadiusCm = 0.0f;

private:
	void BuildRing();
};
