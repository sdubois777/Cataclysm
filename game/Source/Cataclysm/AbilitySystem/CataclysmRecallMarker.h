// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"

#include "CataclysmRecallMarker.generated.h"

class UMaterialInterface;
class UStaticMesh;
class UStaticMeshComponent;

/**
 * The mark a return skill (`Mode=Recall`) holds, drawn on the floor where it is, for as long as it can be returned to.
 * The Demonic Dagger's Echo: "Leave a burning after-image where you stand. For 8 seconds you may return to it from
 * anywhere within 14 meters".
 *
 * UNTIL 2026-12-12 NOTHING DREW THE MARK. It was a point and a deadline on the skill (`UCataclysmMovementSkill::MarkedAt`
 * and `HasMark`), read by the skill alone, so the player had to remember where they had stood. Drawn now for every
 * mark, with or without a row, by the coordinating session's ruling of 2026-12-12 for Echo's skill enchantment
 * (DEM-DAG-S-4, "Echo places its after-image where you aim, up to 10 meters away, instead of where you stand"), which
 * puts the mark where the player is not standing. The owner's rule that every system has a basic display.
 *
 * A PLACEHOLDER, as the remains disc is (`ACataclysmRemainsMarker`): the engine's cylinder, flattened, drawn whole in the
 * marker material (`/Game/Effects/M_TelegraphMarker`) in Demonic orange. NOTHING TICKS AND NOTHING COLLIDES. It goes
 * when its lifespan, the mark's window, ends, or when the return spends the mark (`UCataclysmMovementSkill` destroys it).
 */
UCLASS(NotBlueprintable)
class CATACLYSM_API ACataclysmRecallMarker : public AActor
{
	GENERATED_BODY()

public:
	ACataclysmRecallMarker();

	/** How wide the drawn disc is: a metre, about a character's footprint. A judgement. */
	static constexpr float DiscWidthCm = 100.0f;

	/** How thick it is. Enough to show on the floor without standing up as an object. */
	static constexpr float DiscHeightCm = 4.0f;

	/** Its colour, Demonic orange, sRGB #FF7A1A. */
	static FLinearColor DiscColour();

	/**
	 * A marker at `Where`, the mark's place, drawn `FloorBelowCm` below it (a mark is held at the height of the middle of
	 * the character who left it) and gone after `Seconds`. Null with no world or no time.
	 */
	static ACataclysmRecallMarker* DrawAt(UWorld* World, AActor* LeftBy, const FVector& Where, float FloorBelowCm,
										  float Seconds);

	/** The drawn disc. Read by tests. */
	UPROPERTY(VisibleAnywhere, Category = "Cataclysm|Recall")
	TObjectPtr<UStaticMeshComponent> Disc;

private:
	UPROPERTY()
	TObjectPtr<UStaticMesh> DiscMesh;

	UPROPERTY()
	TObjectPtr<UMaterialInterface> DiscMaterial;

	/** Lay the disc on the floor `FloorBelowCm` below the actor and paint it. */
	void ShowDisc(float FloorBelowCm);
};
