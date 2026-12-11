// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "CataclysmGraveGraspHand.generated.h"

class ACataclysmGraveGatekeeperCharacter;
class UMaterialInterface;
class UStaticMeshComponent;

/**
 * What the player sees of the Death boss's Grave Grasp as it runs: an orb 1 m across, the engine's sphere in the telegraph
 * material, moved along the lane by the boss (`ACataclysmGraveGatekeeperCharacter::StepTheGrasp`). Slice 3e; ruled
 * 2026-12-10 (G10). The proposal's `P_GhostHand` effect is not attached: its path cannot be read where the art is absent.
 *
 * IT DOES NOTHING OF ITS OWN. It has no collision, no tick and no blow: the boss decides what the hand reaches and moves
 * this to show where it is.
 */
UCLASS()
class CATACLYSM_API ACataclysmGraveGraspHand : public AActor
{
	GENERATED_BODY()

public:
	ACataclysmGraveGraspHand();

	/** The orb's width, in centimetres. */
	static constexpr float OrbCm = 100.0f;

	/** The colour it is drawn in, as hex. */
	static const TCHAR* const ColourHex;

	/** Spawns one at `At` for `Boss`, or null with no world. */
	static ACataclysmGraveGraspHand* Spawn(ACataclysmGraveGatekeeperCharacter* Boss, const FVector& At);

protected:
	UPROPERTY(VisibleAnywhere, Category = "Cataclysm|Grave Grasp")
	TObjectPtr<UStaticMeshComponent> Orb;

	UPROPERTY()
	TObjectPtr<UMaterialInterface> OrbMaterial;
};
