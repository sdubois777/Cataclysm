// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "CataclysmGraveGraspHand.generated.h"

class ACataclysmGraveGatekeeperCharacter;
class UNiagaraComponent;

/**
 * What the player sees of the Death boss's Grave Grasp as it runs: something below throws up the floor over it, moved along the lane by the boss
 * (`ACataclysmGraveGatekeeperCharacter::StepTheGrasp`). The dead hands that break out behind it are the boss's looks (`FCataclysmAbominationLooks`).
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

	/** Spawns one on the floor at `At` for `Boss`, or null with no world. */
	static ACataclysmGraveGraspHand* Spawn(ACataclysmGraveGatekeeperCharacter* Boss, const FVector& At);

	void MoveTo(const FVector& At);

	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

private:
	/** The world's and not its own, so that the earth still in the air falls when this is gone. */
	TWeakObjectPtr<UNiagaraComponent> Runs;
};
