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
 * instead of moving with his rotation". Every emitter of `NS_Spline_MiasmaBoil` reads the spline only as a particle is
 * born (`SampleSplinePositionByUnitDistanceWS` in its spawn script alone), so a particle already drawn stays where it was
 * born; and nothing showed that a newly born one saw the turn. The engine's spline reader source is not in this
 * install, so why is a guess: the reader keeps its own copy of the spline, keyed by the curves' version, and its GPU copy
 * may not follow a moved component. Moving the points changes the curves themselves. NOT YET SEEN TO WORK.
 *
 * `User.Progress` IS HOW FAR ALONG THE SPLINE IT IS DRAWN. The pack's own blueprint drives it from 0 to 1 with a timeline
 * to make the effect grow; this sets it to 1, so the whole line is drawn from the first frame. `User.Tint` is the colour.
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

	/** The Soul Siphon's effect: `NS_Spline_MiasmaBoil`, the pack's ground effect that takes a tint. A judgement. */
	static const TCHAR* const SiphonSystemPath;

	/** The two user parameters written. Bare names: Niagara adds `User.` itself. */
	static const FName ProgressParameter;
	static const FName TintParameter;

	/**
	 * Draw `SystemPath` from `From` along `Facing` (flattened) for `LengthCm`, coloured as `DamageType` is. Returns the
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

	/** The damage type whose colour it was asked for. */
	FName DamageType() const { return AskedDamageType; }

	/** True when the system loaded and was handed to the effect component. */
	bool bAskedForTheSystem = false;

	/** True when the damage type has a colour; it is written to the effect as `User.Tint` when the system loaded. */
	bool bTinted = false;

	/** That colour, the damage type's primary. */
	FLinearColor Tint = FLinearColor::White;

	/** How many have been drawn since the editor started. Read by tests. */
	static int32 TimesDrawn;

private:
	UPROPERTY()
	TObjectPtr<USplineComponent> Line;

	UPROPERTY()
	TObjectPtr<UNiagaraComponent> Effect;

	FName AskedDamageType;
};
