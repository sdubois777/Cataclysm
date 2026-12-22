// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "CataclysmOffScreenArrow.generated.h"

class ACataclysmHeadstoneCharacter;
class ACataclysmDungeonGameMode;

/** Where an arrow at the screen's edge is drawn, in screen pixels, and whether it is drawn at all. */
struct CATACLYSM_API FCataclysmEdgeArrow
{
	/** False while what it points at is on screen. */
	bool bShown = false;
	/** The arrow's point, on the rectangle `UCataclysmOffScreenArrow::InsetPx` inside the screen's edge. */
	FVector2D Tip = FVector2D::ZeroVector;
	/** The way it points, as a unit vector in screen space (X right, Y down). */
	FVector2D Direction = FVector2D(1.0, 0.0);
};

/**
 * AN ARROW AT THE EDGE OF THE SCREEN FOR AN ACTIVE HEADSTONE THAT IS OFF SCREEN. Row 11 of the attack table in
 * `docs/Proposal_Death_Cataclysm_Boss.md`: "an arrow at the edge of the screen when it is off screen". The coordinating
 * session accepted the plan and ruled on 2026-12-10 that it shows from the moment of activation (D3).
 *
 * AND ONE FOR THE LIGHT NEAREST TO A PLAYER WHOM VOIDLINGS CLING TO, since 2026-12-21 (step 5b of the Void plan): light is
 * what takes them off, and it may be off screen.
 *
 * WHAT IT POINTS AT: every active headstone not yet broken, while the Death boss stands (`HeadstonesToPointAt`), and that
 * one light (`LightToPointAt`). WHEN: while the top of the stone, or the light's middle, projects outside the screen, or
 * behind the camera. WHERE: on the line from the screen's centre to that point, where it crosses a rectangle `InsetPx`
 * inside the screen's edge, pointing outward (`ArrowFor`).
 *
 * EVERY JUDGEMENT IS HERE AND NOT IN THE HUD, which only draws (`ACataclysmHUD::DrawHeadstoneArrows` and
 * `DrawLightArrow`), because DrawHUD never runs under the automation tests' -nullrhi. The sizes and the inset are this
 * slice's judgements. The edge-clamp is the common shape for such an arrow; no shipped game was researched for it, as it
 * is not a game rule.
 */
UCLASS()
class CATACLYSM_API UCataclysmOffScreenArrow : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	/** A JUDGEMENT: from the arrow's point back to its base, in pixels. */
	static constexpr float LengthPx = 24.0f;
	/** A JUDGEMENT: across its base, in pixels. */
	static constexpr float WidthPx = 18.0f;
	/** A JUDGEMENT: how far inside the screen's edge its point sits. */
	static constexpr float InsetPx = 40.0f;
	/** A JUDGEMENT: what it points at on a headstone, this far above the headstone actor's location. */
	static constexpr float AnchorHeightCm = 150.0f;

	/** Whether the arrows are drawn at all: `Cataclysm.Overlay.HeadstoneArrows`, on by default. */
	static bool Enabled();

	/**
	 * The arrow for a point projected to the screen as `AHUD::Project(Location, false)` gives it: X and Y in pixels and
	 * a depth that is 0 or less behind the camera. Not shown while X and Y lie on a screen of `ScreenSize` and the point
	 * is in front of the camera. A point behind the camera comes back from the projection reversed through the screen's
	 * centre, as dividing by a negative depth reverses both axes, so its direction is reversed back.
	 */
	static FCataclysmEdgeArrow ArrowFor(const FVector& Projected, const FVector2D& ScreenSize, float Scale = 1.0f);

	/**
	 * The arrow's three corners: its point, and the two ends of its base. Its length and width, and the inset from the
	 * screen's edge `ArrowFor` holds it at, are multiplied by `Scale`, the heads-up display's scale.
	 */
	static void CornersOf(const FCataclysmEdgeArrow& Arrow, FVector2D& Point, FVector2D& BaseLeft, FVector2D& BaseRight,
						  float Scale = 1.0f);

	/**
	 * The headstones the arrows point at, of the headstones `Mode` holds: every active one not broken, while the boss
	 * stands. Empty with no game mode, and on every floor but the Death arena, which alone has headstones. A broken one
	 * is taken off the floor on the game mode's next beat; it is left out from its death.
	 */
	static TArray<ACataclysmHeadstoneCharacter*> HeadstonesToPointAt(const ACataclysmDungeonGameMode* Mode);

	/**
	 * The middle of the light zone nearest to `From` in a straight line, while any voidling clings to the player: of every
	 * light of the floor, of either kind (`ACataclysmDungeonGameMode::LightsOfThisFloor`). False, leaving `OutLight` alone,
	 * with no game mode, while none clings, and on a floor without a light. NEAREST IN A STRAIGHT LINE and not by walking,
	 * a judgement: an arrow points in a straight line too.
	 */
	static bool LightToPointAt(const ACataclysmDungeonGameMode* Mode, const FVector& From, FVector& OutLight);
};
