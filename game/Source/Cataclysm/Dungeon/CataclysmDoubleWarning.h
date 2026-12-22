// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"

/**
 * The words that warn a player of their corrupted double, and when each is said. Issue #2693: being killed by the double
 * ends the run, so the player is told so before it arrives, on the screen and not only in the floor panel.
 *
 * THREE NOTICES A HUNTED FLOOR, each up for `Seconds`: as the floor is entered, `SecondsBefore` seconds before the double
 * arrives, and as it arrives. Accepted by the coordinating session on 2026-12-21. The arrival times are not this class's:
 * the double comes when `UCataclysmDungeonModifierEffects::CorruptedStalkerIsDue` says.
 *
 * NO STATE. `ACataclysmDungeonGameMode::StepTheConsumptionDouble` says them, `ACataclysmPlayerCharacter` holds the one
 * that is up, and the heads-up display draws it.
 */
struct CATACLYSM_API FCataclysmDoubleWarning
{
	/** How long each notice stays up, the skill pool notice's six seconds. */
	static constexpr float Seconds = 6.0f;

	/** How long before the double arrives the second notice is said. */
	static constexpr float SecondsBefore = 10.0f;

	/** What a kill by the double costs, the sentence every one of the three ends with. */
	static const TCHAR* Consequence;

	/** As a hunted floor is entered: "Your corrupted double hunts this floor. If it kills you, the run is lost." */
	static FString HuntsThisFloor();

	/** Before it arrives: "Your corrupted double arrives in 10 seconds. If it kills you, the run is lost." */
	static FString ArrivesIn(float SecondsLeft);

	/** As it arrives: "Your corrupted double is on this floor. If it kills you, the run is lost." */
	static FString IsOnThisFloor();

	/**
	 * The notice for one step of the wait, or an empty string for a step that says nothing.
	 *
	 * @param LeftBefore  seconds until the double arrives before the step, and
	 * @param LeftNow     after it
	 * @param bFirstStep  whether nothing has been said on this floor yet. The first step always says something: the hunt,
	 *                    or the seconds left when a load puts the player back with `SecondsBefore` or fewer to go.
	 */
	static FString ForAStep(float LeftBefore, float LeftNow, bool bFirstStep);
};
