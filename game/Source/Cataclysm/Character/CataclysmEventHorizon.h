// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "CataclysmEventHorizon.generated.h"

class ACataclysmDroppedItem;
class ACataclysmTelegraphMarker;
class USceneComponent;

/**
 * The hole the enemy modifier Event Horizon leaves where its creature died. 2026-12-22. It deals no damage. Everything
 * lying on the floor within its radius is drawn into it, reaches its middle as it closes, and is destroyed then; whatever
 * the player picks up first is theirs. Its figures are `FCataclysmVoidModifiers`'.
 *
 * WHAT IT TAKES IS SETTLED ON ITS FIRST STEP, the frame after the death, when that creature's own drops have been made.
 * So every drop gives the player the same five seconds, and what a later kill drops there is left alone.
 *
 * IT TAKES EVERY DROP, the pieces a boss always leaves included: the owner's answer, 2026-12-22 ("Yes, as written").
 * AND NOTHING THAT IS NOT A DROP, so never what a player needs to go on: the stairs, chests, shrines and what a floor's
 * rule waits for are actors of their own classes, which it never looks for.
 *
 * It is not saved: a floor restored from a save has its drops and no hole.
 */
UCLASS(NotBlueprintable)
class CATACLYSM_API ACataclysmEventHorizon : public AActor
{
	GENERATED_BODY()

public:
	ACataclysmEventHorizon();

	/** Opens one at `Where`. Null with no world. */
	static ACataclysmEventHorizon* Open(UWorld* World, const FVector& Where);

	virtual void Tick(float DeltaSeconds) override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	/**
	 * Moves everything it took by `Seconds`, and closes at the end of its time.
	 *
	 * @return whether it still stands. Public because a test world is never ticked
	 */
	bool Step(float Seconds);

	/** How many drops it took on its first step, and how many it has destroyed. Read by tests. */
	int32 DropsTaken() const { return Drawn.Num(); }
	int32 DropsDestroyed() const { return Destroyed; }

private:
	struct FDrawnDrop
	{
		TWeakObjectPtr<ACataclysmDroppedItem> Drop;
		FVector From = FVector::ZeroVector;
	};

	UPROPERTY(VisibleAnywhere, Category = "Cataclysm|Event Horizon")
	TObjectPtr<USceneComponent> Anchor;

	TArray<FDrawnDrop> Drawn;
	TWeakObjectPtr<ACataclysmTelegraphMarker> Ring;
	float SecondsOpen = 0.0f;
	int32 Destroyed = 0;
	bool bLooked = false;
	bool bClosed = false;
};
