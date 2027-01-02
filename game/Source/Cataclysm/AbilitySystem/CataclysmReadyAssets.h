// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"

/**
 * WHAT A SKILL SHOWS, FOUND WITHOUT WAITING FOR THE DISK. Ruled 2026-12-22: a use never waits for its picture. An effect,
 * a clip, a model or a material that is not loaded at the moment of use is left out of that use, whose blow, damage and
 * timing go on as usual, and loads in the background for the next one. Before, the first use of a skill stopped the game
 * for up to 0.4 seconds.
 *
 * Everything on the way of a use asks here and never calls `LoadObject` or `TryLoad` itself
 * (tools/tests/test_no_skill_waits_for_its_picture.py). What must be there from the first use on is asked for early with
 * `LoadAhead`.
 *
 * A GAME THAT DRAWS NOTHING LOADS AT ONCE, so an automation test finds the same assets every time.
 */
struct CATACLYSM_API FCataclysmReadyAssets
{
	/** The asset, kept from then on, or null when there is none or it is still on its way. */
	static UObject* Find(const TCHAR* Path);

	template <typename T>
	static T* Get(const TCHAR* Path)
	{
		return Cast<T>(Find(Path));
	}

	/**
	 * Begins to load what is not here yet. `bWait` holds the game until it is: only while no frame of the level has been
	 * played, when nobody sees a stop.
	 */
	static void LoadAhead(TConstArrayView<FString> Paths, bool bWait);

	/** How often a load has ended. While it stays the same, no `Get` that gave nothing gives anything now. */
	static int32 LoadsEnded();

	/** While one lives, a test's game goes by the rule too, as one that draws. */
	struct CATACLYSM_API FScopedDrawnGame
	{
		FScopedDrawnGame();
		~FScopedDrawnGame();
		FScopedDrawnGame(const FScopedDrawnGame&) = delete;
		FScopedDrawnGame& operator=(const FScopedDrawnGame&) = delete;

		/** Everything `LoadAhead` was asked for meanwhile, in memory already or not. */
		mutable TArray<FString> AskedAhead;

	private:
		FScopedDrawnGame* Before = nullptr;
	};
};
