// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "CataclysmHudScale.generated.h"

/**
 * How much larger than its design size the interface is drawn: ONE NUMBER FOR THE CANVAS HUD AND THE WIDGETS.
 *
 * THE ENGINE'S OWN DPI SCALE FOR THE VIEWPORT, read rather than restated. The widgets (the inventory, the character
 * sheet, the empire screens) are laid out in Slate units, which the engine multiplies by this number, so a canvas
 * size multiplied by the same number grows exactly as the widgets beside it do. The project sets no rule of its own,
 * so the engine's default applies: the screen's shortest side against 1080 (`BaseEngine.ini`, `UIScaleRule=
 * ShortestSide`, the curve 720 -> 0.666, 1080 -> 1.0, 8640 -> 8.0). For a landscape screen that is its height against
 * 1080. A 2560x1080 screen, the owner's, gives exactly 1.0, so nothing on it changes until the player's Interface size
 * does.
 *
 * THE PLAYER'S INTERFACE SIZE IS THE ENGINE'S APPLICATION SCALE (`UUserInterfaceSettings::ApplicationScale`), which
 * the engine documents as a scale "on top of the custom scaling rules" for a game to expose. Holding it there, rather
 * than multiplying a second figure in here, is what makes the canvas and the widgets one number by construction.
 * `Cataclysm.HudScale.ThePlayersInterfaceSizeMultipliesTheScale` checks the engine multiplies it in.
 *
 * Owner, 2026-12-16, asked whether the HUD should scale with the screen's resolution: "Yes probably". Plan and rulings:
 * the coordinating session, 2026-12-16; `docs/DECISIONS.md`.
 */
UCLASS()
class CATACLYSM_API UCataclysmHudScale : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	/**
	 * The scale for a viewport of this size in physical pixels: the resolution rule times the player's Interface size.
	 * A viewport with no size, which a test world or a minimised window has, gives the player's Interface size alone.
	 */
	static float For(FIntPoint ViewportPx);
	static float For(float ViewportWidthPx, float ViewportHeightPx);

	/** The player's Interface size as a multiplier, 1.0 at 100%: the engine's application scale. */
	static float PlayerScale();

	/** Sets the player's Interface size as a multiplier. Every widget and the canvas HUD read it from the next frame. */
	static void SetPlayerScale(float Scale);
};
