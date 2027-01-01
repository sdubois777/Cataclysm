// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "GameplayTagContainer.h"

#include "CataclysmDeathWorn.generated.h"

/**
 * WHAT DEATH LEAVES ON ENEMIES FOR AS LONG AS SOMETHING IS TRUE OF THEM: rime, rot and ash on the body itself, and its own pale soul half out
 * of it. ONE OF THESE FOR A WHOLE WORLD, which asks now and then whether each is still to be there. It is made as the first sign is asked for and
 * stays, and draws nothing itself.
 *
 * NOTHING STANDS OUT FROM A BODY OR LIES ROUND ITS FEET since 2027-01-01. The strips of linen that stood for "deals less damage" were stiff and stuck
 * out, and the needles of hoarfrost round the feet of a slowed enemy looked like spurs of stone that grew out of it.
 */
UCLASS(NotBlueprintable, NotPlaceable, Transient)
class CATACLYSM_API ACataclysmDeathWorn : public AActor
{
	GENERATED_BODY()

public:
	ACataclysmDeathWorn();

	/** The one of this world, made when there is none. Null in a world that is going away. */
	static ACataclysmDeathWorn* In(UWorld* World);
	/** The same without making one. */
	static ACataclysmDeathWorn* Find(const UWorld* World);

	/**
	 * A sign that lies on the body itself, such as rime, rot or ash: it stays for as long as this enemy carries `Tag`, WHOEVER LAID THAT, and `AtTheEnd` is
	 * done once when it no longer does or has died. Not when the body is gone, which takes everything on it along. Asked for again under the same name
	 * it goes on: the newest `AtTheEnd` counts and the one before is dropped. AT MOST `Most` ENEMIES show one sign at once, because each is drawn over a
	 * whole body: with one more the oldest ends. NOUGHT IS TWELVE (`ACataclysmModelLook::MostEnemies`).
	 */
	void KeepWhile(const AActor& Enemy, FName Sign, const FGameplayTag& Tag, TFunction<void()> AtTheEnd, int32 Most = 0);
	bool IsKept(const AActor& Enemy, FName Sign) const;

private:
	/** One sign on a body, and what keeps it. */
	struct FKept
	{
		TWeakObjectPtr<const AActor> Body;
		FName Sign;
		FGameplayTag Tag;
		TFunction<void()> AtTheEnd;
	};
	void AskWhatIsKept();
	TArray<FKept> Kept;
	FTimerHandle Asking;
};
