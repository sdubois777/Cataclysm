// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"

class ACataclysmPlayerState;

/** Which of the character's two builds a respec gives back. */
enum class ECataclysmBuildRespec : uint8
{
	/** Every class passive point, and every capstone choice with them, across every tree. */
	ClassPassives,

	/** Every attribute point. */
	AttributePoints,
};

/**
 * A respec of the class passives, or of the attribute points, paid for in days of the run. 2026-12-21.
 *
 * THE EMPIRE UPGRADE TREE'S RESPEC IS THE PATTERN (`UCataclysmGameInstance::RespecEmpireTree`): the same days, the same
 * two presses, refused during a walk and with no run, and the same account of what the days did. The coordinating
 * session's ruling of 2026-12-21. Until this only two console commands gave the points back, for nothing.
 *
 * GIVING BACK THE LAST POINT OF A CLASS FREES THE CHOICE OF CLASS, with nothing here to do it: which class a damage type
 * has is read from the points spent (`UCataclysmPassiveTree::ClassChosenFor`).
 */
struct CATACLYSM_API FCataclysmBuildRespec
{
	/** What either respec costs in days: the empire upgrade tree's price (`UCataclysmEmpireTree::RespecDays`), 5, 10 or
	 *  15 by the run's lethality mode. 0 with no run. */
	static int32 DaysFor(const ACataclysmPlayerState* State);

	/**
	 * Why this respec is refused now, or empty when it can be done: nobody playing, a dungeon being walked, nothing
	 * spent, no run to take the days from, or a second two-handed weapon the bag has no room for
	 * (`ACataclysmPlayerState::RefusalForGivingBackPassivePoints`).
	 */
	static FString RefusalFor(const ACataclysmPlayerState* State, ECataclysmBuildRespec What);

	/**
	 * Pass the days, give every point back, say what both did, and save the run and the character.
	 *
	 * THE DAYS PASS FIRST. Giving passive points back can put a weapon in the bag, which writes both records at once; had
	 * the days not passed by then, a crash after that write would keep the points and not the days.
	 *
	 * @return false, changing nothing, when `RefusalFor` refuses it; `OutReason` then says why
	 */
	static bool Respec(ACataclysmPlayerState* State, ECataclysmBuildRespec What, int32& OutPointsReturned,
					   int32& OutDays, FString& OutReason);
};

/**
 * The two presses of a Respec button: the class tree screen's and the character sheet's. The first press asks, naming the
 * dungeons whose timers run out within the days; the second respecs. The screen calls `Cancel` for any other press.
 *
 * A SECOND PRESS ON ANOTHER DAY OF THE RUN ASKS AGAIN, because the timers the first one named are not the ones the days
 * would run out now. Another screen can pass days while this one waits: both respec screens can be open together.
 */
struct CATACLYSM_API FCataclysmRespecButton
{
	explicit FCataclysmRespecButton(ECataclysmBuildRespec InWhat) : What(InWhat) {}

	/**
	 * Press it. `OutSaid` is what the screen says under the button's answer: the refusal, the timers the days run out, or
	 * what the days did; empty when there is nothing to say.
	 *
	 * @return true only on the press that respecced
	 */
	bool Press(ACataclysmPlayerState* State, FString& OutSaid);

	/** Any other press was made: the next press of the button asks again. */
	void Cancel() { bAwaitingTheSecondPress = false; }

	bool IsAwaitingTheSecondPress() const { return bAwaitingTheSecondPress; }

	/** "Respec: 5 days of the run", or "Press again to respec: 5 days of the run" while the second press is awaited. */
	FText Label(const ACataclysmPlayerState* State) const;

private:
	ECataclysmBuildRespec What;
	bool bAwaitingTheSecondPress = false;

	/** The run's day when the first press asked. */
	int32 AskedOnDay = INDEX_NONE;
};
