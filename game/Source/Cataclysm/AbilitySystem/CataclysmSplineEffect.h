// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "CataclysmSplineEffect.generated.h"

class UNiagaraComponent;
class USplineComponent;

/**
 * A looping effect drawn along a straight line from a point, which its owner turns as it likes.
 *
 * WHAT ASKS FOR IT. The Death boss's Soul Siphon. The owner played it on 2026-12-12 and ruled: "I think we need to lower
 * the damage on that attack and give it an actual visual effect if possible. Yes the long narrow cone shows on the
 * ground, but it hits you so hard so fast that you can't get out of it anyways." The coordinating session asked for an
 * effect from the boss along the cone, following it as it turns, in the boss's damage type's colour, while it channels.
 *
 * THE _SplineVFX PACK'S GROUND EFFECTS ARE DRAWN ALONG A SPLINE, AND READ IT FROM WHAT THEY ARE ATTACHED TO. Their
 * Niagara spline data interface is in its default source mode, which looks for the first spline component on the
 * attach parent (`ENDISpline_SourceMode::Default`, NiagaraDataInterfaceSpline.h), and samples it in world space. So this
 * actor's root is a spline of two points, and the effect is attached to it.
 *
 * IT IS TURNED BY MOVING THE SPLINE'S POINTS, NOT BY TURNING THE ACTOR (2026-12-12). Turned by its actor, it drew in the
 * packaged game where it was first cast and did not turn: the owner, "it stays pointing where he initially casts it
 * instead of moving with his rotation". Every emitter of `NS_Spline_MiasmaBoil`, the system it drew then, reads the
 * spline only as a particle is born (`SampleSplinePositionByUnitDistanceWS` in its spawn script alone), so a particle
 * already drawn stays where it was born; and nothing showed that a newly born one saw the turn. The engine's spline reader source is not in this
 * install, so why is a guess: the reader keeps its own copy of the spline, keyed by the curves' version, and its GPU copy
 * may not follow a moved component. Moving the points changes the curves themselves. NOT YET SEEN TO WORK.
 *
 * `User.Progress` IS HOW FAR ALONG THE SPLINE IT IS DRAWN. The pack's own blueprint drives it from 0 to 1 with a timeline
 * to make the effect grow; this sets it to 1, so the whole line is drawn from the first frame.
 *
 * IT IS `NS_Spline_ElectricLightning`, IN THE PACK'S OWN COLOUR (2026-12-12). The owner, of `NS_Spline_MiasmaBoil` turned
 * by its points: "It doesn't read as a beam but like a weird fog that he spreads kinda?" The coordinating session ruled
 * the lightning, untinted: the owner's complaint is the shape, and the ground cone carries the damage colour. It is the
 * one system of the pack's ten drawn mainly as ribbons along the spline, and it samples the spline in its update script
 * as well as its spawn script, so its particles are moved along a moved line rather than left where they were born. It
 * has no `User.Tint`.
 *
 * WIDER, AND ITS HUE WRITTEN (2026-12-12). The owner saw the lightning turn and ruled "Wider, shifted colour
 * (Recommended)", having said "lightning for the death boss is kinda weird. And its super thin" and "It was blue". The
 * coordinating session ruled `User._Width` 32 against the pack's 8, a judgement against "super thin", and `User._ColorHue`
 * 0: the pack's blue is already near Death's pale blue, so the hue is written as a named figure that a later change
 * moves in one place. `User._Brightness` is left as the pack set it. The spawn script multiplies by `User._Width` and the
 * update script divides it by 8; `User._ColorHue` feeds a hue shift.
 *
 * NO TEST IN THIS PROJECT CAN SEE A NIAGARA COMPONENT RUN: the automation command passes `-nullrhi` (issue #559). The
 * actor, its spline and what it asked for are what a test can read, and `bAskedForTheSystem` says the system was loaded
 * and handed to the component. The pack is gitignored, so in a worktree the system is absent and the line is empty.
 */
UCLASS()
class CATACLYSM_API ACataclysmSplineEffect : public AActor
{
	GENERATED_BODY()

public:
	ACataclysmSplineEffect();

	/** The Soul Siphon's effect: `NS_Spline_ElectricLightning`, the pack's ribbon beam. The coordinating session's ruling. */
	static const TCHAR* const SiphonSystemPath;

	/** The user parameters written. Bare names: Niagara adds `User.` itself. */
	static const FName ProgressParameter;
	static const FName WidthParameter;
	static const FName HueParameter;

	/** The Soul Siphon beam's `User._Width`: 32, four times the pack's 8. The coordinating session's judgement against the
	 *  owner's "super thin", 2026-12-12. */
	static constexpr float SiphonBeamWidth = 32.0f;

	/** The Soul Siphon beam's `User._ColorHue`: 0, the pack's own blue, near Death's pale blue. Written so that a later
	 *  change of colour is this one figure. The coordinating session's ruling, 2026-12-12. */
	static constexpr float SiphonBeamHue = 0.0f;

	/**
	 * Draw `SystemPath` from `From` along `Facing` (flattened) for `LengthCm`, for `DamageType`'s attack. Returns the
	 * actor even when the system cannot be loaded, so a caller can turn and remove it the same way either way; null only
	 * when there is no world or the line has no length or direction.
	 */
	static ACataclysmSplineEffect* Draw(AActor* Owner, const TCHAR* SystemPath, const FVector& From,
										const FVector& Facing, float LengthCm, FName DamageType);

	/** Put its two points at `From` and along `Facing` (flattened), keeping its length, in world space. */
	void Follow(const FVector& From, const FVector& Facing);

	/** Which way its line points across the ground, read from its two points in world space. Read by tests. */
	FVector Pointing() const;

	/** Where its line starts, in world space. Read by tests. */
	FVector Start() const;

	/** How long the line is, in centimetres, measured from its spline. */
	float LengthCm() const;

	/** The damage type of the attack it was drawn for. No colour is taken from it (see the class comment). */
	FName DamageType() const { return AskedDamageType; }

	/** True when the system loaded and was handed to the effect component. */
	bool bAskedForTheSystem = false;

	/** How many have been drawn since the editor started. Read by tests. */
	static int32 TimesDrawn;

private:
	UPROPERTY()
	TObjectPtr<USplineComponent> Line;

	UPROPERTY()
	TObjectPtr<UNiagaraComponent> Effect;

	FName AskedDamageType;
};
