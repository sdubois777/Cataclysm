// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"

class AActor;
class USceneComponent;

/**
 * AN ENEMY THAT A RULE PUSHES, PULLS OR DRAGS IS SEEN TO GO THERE (ruled by the coordinating session, 2026-12-23).
 *
 * The rules put it at its new place at once: damage, reach, aiming and warnings are there from the first moment. ONLY ITS DRAWN BODY FOLLOWS, fast at first
 * and slowing at the end. A second push on the way begins where the body is seen. EVERY SLIDE RUNS TO ITS END, DEAD OR ALIVE (ruled 2026-12-24): one that dies of
 * the push falls while it flies, and nobody who raises, bursts or wakes the dead later finds a body that lies beside its place.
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

	/** Where it is SEEN, in the world: its place, and as far off it as a slide has its body now. For a blow, a sign, a bar or a number at a body. */
	static FVector SeenAt(const AActor& One);

	/** How long until the sliding body is seen to pass `Where`, which lies on its way. Nought for one that does not slide or is past it. */
	static float SecondsUntilSeenAt(const AActor* Moved, const FVector& Where);

	/** The slide that has just begun begins so much later, and the body stays where it is seen until then. For one that another body has yet to reach. */
	static void Wait(const AActor* Moved, float Seconds);

	/**
	 * OFF ITS FEET: this enemy, which has just begun to slide, falls over backward as it does, slides on its back and gets up at the end, for a kick (Whip
	 * Swing's enchantment). Does nothing for one that does not slide. Answers in how many seconds it stands again. A picture and nothing else: it can be
	 * struck, aimed at and warned of as ever, and it acts when the rules let it.
	 *
	 * @param Stood  where it stood when it was struck, for the way it falls.
	 */
	static float Tip(AActor* Moved, const FVector& Stood);
	static constexpr float FallsOverSeconds = 0.1f;
	static constexpr float LiesOnSeconds = 0.25f;
	static constexpr float GetsUpSeconds = 0.35f;
	static constexpr float FallsOverDegrees = 84.0f;

	/**
	 * ON A SPEAR THAT RUNS ON WITH IT (Nail Down, Cavalry Charge, 2026-12-24): the rules move this enemy where the run ends, and its drawn body is taken there
	 * during the run. It is reached after `After` seconds, goes `By` from there on as evenly as the runner goes, within `Seconds`, leaning back with its feet
	 * dragging, and hangs there until the rules move it. With `HeavesCm` that move is then seen as a heave so high and a slam (`HeaveSeconds`); without, it stays
	 * where it is nailed. SLAMMED DOWN IT LIES ON ITS BACK for `LiesSlammedSeconds` and then gets up, as one that is kicked over does (the owner's order of
	 * 2026-12-30: "At the end the enemy lies ON ITS BACK"). A picture and nothing else, as `Tip` is. Does nothing for anything that is no enemy.
	 */
	static void HangOnASpear(AActor* Carried, const FVector& By, float After, float Seconds, float HeavesCm = 0.0f);

	/** The spear lets go of one that nothing moved, or whose run was cut short: its body slides back to where it stands. Nothing for one that hangs on none. */
	static void LetGo(AActor* Carried);
	static bool HangsOnASpear(const AActor* One);
	static constexpr float HeaveSeconds = 0.16f;
	static constexpr float HeaveHighCm = 110.0f;
	static constexpr float LiesSlammedSeconds = 0.5f;
	/** Put down farther from the spear than this, it was not carried all the way, and slides there. */
	static constexpr float HeavedNoFartherCm = 300.0f;
	static constexpr float HangsLeaningShare = 0.3f;

	/**
	 * DRAGGED BY SOMETHING THAT HOLDS ITS CHEST (the Angler's pull, 2026-12-24): what is drawn of the player or of a minion tips over its feet toward
	 * `Toward`, chest first, stays so for `Seconds` and stands up again. Its place, its capsule and the camera are not touched. NOT for an enemy, which has a
	 * slide and a fall of its own.
	 */
	static void Lean(AActor* Dragged, const FVector& Toward, float Seconds);
	/** It stands up from now on. Nothing for one that does not lean. */
	static void EndLean(const AActor* Dragged);
	static constexpr float LeansWithinSeconds = 0.08f;
	static constexpr float StandsUpSeconds = 0.2f;
	static constexpr float LeansDegrees = 35.0f;
	/** Where its chest is SEEN now, leaning or not, in the world. */
	static FVector ChestSeenAt(const AActor& One);

	/** How the drawn body is moved now by a slide, by falling over and by leaning, in the space of the actor: for whoever leans it (`FCataclysmKneel`). */
	static FTransform TransformNow(const AActor* Moved);

	/**
	 * Where the model of a character stands by the RULES, in the world: where it is drawn, without what a slide, a fall or a spear does to the picture. For
	 * whoever asks of a drawn body where it can be STRUCK (`FCataclysmBodyShapes`): that is at its new place from the first moment, limbs and all.
	 */
	static FTransform StandsByTheRules(const USceneComponent& Body);

	/**
	 * What a look hangs on that goes with a whole enemy and with none of its bones: a plain part of it that goes with its SEEN body, made when it is first asked
	 * for. The root of anything that never slides.
	 */
	static USceneComponent* HangsOn(const AActor& One);

	static float SecondsFor(double WayCm);
};
