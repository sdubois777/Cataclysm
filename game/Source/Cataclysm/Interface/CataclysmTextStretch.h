// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "Containers/StringView.h"
#include "CoreTypes.h"

/**
 * HOW MUCH ROOM THE DISPLAY'S LONGEST STRETCH OF TEXTS NEEDS, so that it is reserved once in a frame. Issue #3032.
 *
 * Texts drawn one after another with no box between them go into one buffer of the engine's. It reserves room for the first
 * of them only, and moves everything to a larger buffer each time it is full. The names, the status words and the damage
 * numbers are such a stretch, more than seventy texts in a fight. This counts their letters in one frame and says in the
 * next how much room as many will need.
 *
 * WHAT IS DRAWN DOES NOT DEPEND ON IT. Too little room and the buffer grows as it did before; too much and the rest stays
 * empty.
 */
class CATACLYSM_API FCataclysmTextStretch
{
public:
	/** The stretch starts: the texts counted from here to `End` belong to it. */
	void Begin();

	/** The stretch ends, and its letters are what the next frame's is expected to have. */
	void End();

	/** Count a text about to be drawn. Outside a stretch it counts nothing. */
	void Count(FStringView Text);

	/** The corners to reserve room for now, or 0: in a stretch, until `Reserved` is called, and only when the last one had letters. */
	int32 CornersToReserve() const;

	/** The room has been reserved, so this stretch asks for no more. */
	void Reserved() { bReserved = true; }

	/** A letter is drawn nine times, eight for its outline, and each time it has four corners. */
	static constexpr int32 CornersForALetter = 9 * 4;

	/** ROOM FOR A QUARTER MORE LETTERS than the last frame had, since a new damage number would otherwise move them all. */
	static constexpr int32 PartMore = 4;

private:
	int32 LettersNow = 0;
	int32 LettersLastFrame = 0;
	bool bInside = false;
	bool bReserved = false;
};
