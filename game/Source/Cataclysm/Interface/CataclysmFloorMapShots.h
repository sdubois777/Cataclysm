// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Engine/TimerHandle.h"

#if !UE_BUILD_SHIPPING

class FOutputDevice;
class UWorld;

/**
 * `Cataclysm.FloorMapShots <seconds> [<seconds> ...]`: opens the Tab map and captures the screen, with the heads-up
 * display drawn on it, that many seconds of game time later, once for each number. DEVELOPMENT ONLY, never in a shipped
 * build. Written 2026-12-16 so the floor map can be photographed on a real floor with nobody at the keyboard, the
 * captures the owner's "make sure it looks good and works" is judged on.
 *
 * EACH CAPTURE IS WHAT "shot showui" TAKES: `FScreenshotRequest::RequestScreenshot` with the interface shown, written to
 * `Saved/Screenshots`. And each writes one log line, "FLOOR MAP SHOT n", with the floor's clock and what the map's own
 * judgements decided for that frame, so an image can be checked against what the code says it shows.
 */
namespace CataclysmFloorMapShots
{
	/**
	 * The seconds asked for, in order. Refuses the whole command, naming the piece, when any is not a number above
	 * nought, or when none is given: a capture at nought would be taken before the map has drawn once.
	 */
	CATACLYSM_API bool SecondsFrom(const TArray<FString>& Args, TArray<float>& OutSeconds, FString& OutRefused);

	/**
	 * Opens the first player's floor map if it is hidden and sets one world timer for each capture. Answers how many
	 * were set: none without a Cataclysm player controller, which it says on `Ar`.
	 */
	CATACLYSM_API int32 TakeShotsAfter(UWorld* World, const TArray<float>& Seconds, FOutputDevice& Ar);

	/** The timers the last command set, for a test to read back. */
	CATACLYSM_API const TArray<FTimerHandle>& LastTimersForTests();
}

#endif // !UE_BUILD_SHIPPING
