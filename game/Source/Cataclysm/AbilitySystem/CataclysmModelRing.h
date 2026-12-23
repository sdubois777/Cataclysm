// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "CataclysmModelRing.generated.h"

class USceneComponent;

/**
 * A LOOK ON THE FLOOR ROUND A BODY THAT WALKS: what an aura calls out of the ground. One look tied to the body would slide over the floor with it,
 * so this shows new ones where the body is by then, again and again, and each stays where it came up until its own short time is over. It draws
 * nothing itself.
 *
 * IT ENDS when it is told to, when the body dies or is destroyed, and with the floor when it was at a place. What it showed last goes by itself.
 */
UCLASS(NotBlueprintable)
class CATACLYSM_API ACataclysmModelRing : public AActor
{
	GENERATED_BODY()

public:
	/**
	 * @param On     the body it goes with, or null for one that stays at `At`
	 * @param ShowAt shows the next ones round this place. Called at once and then every `EverySeconds`. It must keep hold of nothing that may go.
	 */
	static ACataclysmModelRing* Begin(UWorld& World, USceneComponent* On, const FVector& At, float EverySeconds, TFunction<void(const FVector& At)> ShowAt);

	/** No more of them. */
	void End();

	/** Whether it goes with a body that is still there. */
	bool GoesWithABody() const { return Follows.IsValid(); }

private:
	void Again();

	TWeakObjectPtr<USceneComponent> Follows;
	bool bFollows = false;
	TFunction<void(const FVector&)> Shows;
	FTimerHandle Timer;
};
