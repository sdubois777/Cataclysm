// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "CataclysmModelLookStore.generated.h"

class ACataclysmModelLook;
struct FCataclysmModelKind;

/**
 * WHERE LOOKS MADE OF MODELS GO WHEN THEY HAVE ENDED, so that the next of the same kind need not be made. 2026-12-23: one strike on twelve enemies
 * cost 1.2 to 1.8 ms of the game thread when each look was made new, most of it for the actor, its component and its material.
 *
 * WHO STILL HOLDS AN OLD ONE HOLDS NOTHING: a look that goes in here leaves every weak pointer to it empty, as if it had been destroyed, so an end
 * that was meant for it cannot reach what it shows next. NOTHING BUT A WEAK POINTER MAY BE KEPT TO A LOOK, as before.
 *
 * AND WHEN THERE IS NONE, at most `MostNewAtOnce` are drawn in the frame in which they are shown and the others in the frames after it, in the
 * order in which they were shown: the nearest enemy first.
 */
UCLASS()
class CATACLYSM_API UCataclysmModelLookStore : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	static constexpr int32 Most = 64;
	static constexpr int32 MostNewAtOnce = 4;

	/** One that was drawn with just these models, or null. */
	ACataclysmModelLook* Take(TConstArrayView<FCataclysmModelKind> Kinds);
	/** It is over. With `Most` in here already the oldest goes for good. */
	void Keep(ACataclysmModelLook& Look);

	/** Whether one more may be made in this moment. Asking counts as making it. */
	bool MayMakeNow();
	/** It is drawn as soon as its turn comes. */
	void MakeLater(ACataclysmModelLook& Look);

	/** The floor is left: all of them go for good. */
	void Empty();
	int32 Num() const { return Stored.Num(); }

private:
	void MakeWhatWaits();

	UPROPERTY()
	TArray<TObjectPtr<ACataclysmModelLook>> Stored;

	TArray<TWeakObjectPtr<ACataclysmModelLook>> Waiting;
	FTimerHandle NextFrame;
	double CountedAt = -1.0;
	int32 Counted = 0;
};
