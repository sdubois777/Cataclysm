// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"

/**
 * One gameplay tag, known by its name, that is searched for in the tag list until it is found and then kept.
 *
 * WHY IT EXISTS. Issue #3032. In a recording of 2026-12-21 the game searched the tag list for a name about 14,000
 * times in each frame, nearly always from a small function that answers with one fixed tag, such as
 * `UCataclysmSkillEffects::StunnedTag`. Such a function keeps one of these in a static of its own:
 *
 *     static const FCataclysmNamedTag Named(TEXT("State.Stunned"));
 *     return Named.Get();
 *
 * THE TAG IS STILL ASKED FOR BY ITS NAME and is not declared here, for the reason `UCataclysmSkillEffects::BurnTag`
 * gives: a native declaration would create the tag whether or not the design still lists it.
 *
 * ONLY A TAG THAT WAS FOUND IS KEPT. One that is asked for before the tag list has loaded, or that is added while
 * the editor is open, is found by a later call. A plain `static const FGameplayTag` keeps the invalid answer of its
 * first call until the program ends. A tag taken out of the list while the editor is open is still answered until
 * the editor closes.
 *
 * THE NAME IS KEPT AS A POINTER, so it must be a text that lasts as long as the program, as a `TEXT("...")` does.
 */
class CATACLYSM_API FCataclysmNamedTag
{
public:
	explicit FCataclysmNamedTag(const TCHAR* InName)
		: Name(InName)
	{
	}

	/** The tag, or an invalid one while the tag list has no tag of this name. */
	FGameplayTag Get() const;

	/** How many times all of these together have searched the tag list, which one that has found its tag does no more. */
	static int32 SearchesForTests();

private:
	const TCHAR* Name;

	/** The tag once it has been found. Read and written on the game thread only: see `Get`. */
	mutable FGameplayTag Found;
};
