// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"

class AActor;

/**
 * AN ENEMY THAT A RULE PUSHES, PULLS OR DRAGS IS SEEN TO GO THERE (ruled by the coordinating session, 2026-12-23).
 *
 * The rules put it at its new place at once: damage, reach, aiming and warnings are there from the first moment. ONLY ITS DRAWN BODY FOLLOWS, fast at first
 * and slowing at the end. A second push on the way begins where the body is seen, and one that dies stays where it is seen.
 *
 * NOT for an exchange of places, a teleport or an enemy's own blink: those go through `UCataclysmMovement::NoteRelocatedInstantly`, which ends a slide.
 * NOT for what moves an enemy a little in every frame or a few times a second (`MoveSteadily`): that is seen as it is.
 *
 * It costs nothing while nothing slides. It moves the body by what it has moved it before, so that others who move the same body keep what they did; the one
 * that LEANS it, `FCataclysmKneel`, asks for `OffsetNow` first.
 */
struct CATACLYSM_API FCataclysmBodySlide
{
	/** So long whatever the way, so much more for each metre, and never longer than that. */
	static constexpr float LeastSeconds = 0.1f;
	static constexpr float SecondsPerMetre = 0.025f;
	static constexpr float MostSeconds = 0.3f;

	/** A shorter way than this is not worth a look. */
	static constexpr float ShortestCm = 5.0f;

	/** The actor has just been moved and stood at `Before`. Does nothing for anything that is no enemy. */
	static void From(AActor* Moved, const FVector& Before);

	/** The body stands where the actor stands, at once. */
	static void End(AActor* Moved);

	/** How far the drawn body is moved by a slide now, in the space of the actor. FOR WHATEVER IS DRAWN TO AN ENEMY without hanging on its body, such as an arm or
	 *  a chain that pulls it: `Moved->GetActorTransform().TransformVector(OffsetNow(Moved))` is how far from its place the enemy is SEEN. */
	static FVector OffsetNow(const AActor* Moved);

	static float SecondsFor(double WayCm);
};
