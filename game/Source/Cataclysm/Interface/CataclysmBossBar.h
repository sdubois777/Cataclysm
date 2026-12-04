// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "Math/Box2D.h"
#include "CataclysmBossBar.generated.h"

class ACataclysmEnemyCharacter;

/**
 * Everything the boss bar at the top of the screen decides, and none of the drawing. Issue #3037, slice S4.
 *
 * WHAT IT IS. While a Cataclysm Boss stands (`ACataclysmDungeonGameMode::CataclysmBossNow`), a bar across the top
 * middle of the screen gives its name, its health, and a mark on the bar at each health share where its next phase
 * begins. The Psyker and the Gatekeeper on the Cataclysm floor show it alike.
 *
 * THE TOP OF THE SCREEN, as the coordinating session asked on 2026-12-04 (addition B to the Psyker's plan). The top
 * centre is also where this game's creature panel already is; while the bar shows, that panel is drawn under it
 * rather than over it (`CreaturePanelTopBelow`). Its look is a judgement, settled by play.
 *
 * THE SAME SPLIT AS `UCataclysmCreaturePanel`, for the same reason: no automation test can watch anything reach the
 * screen under `-nullrhi`, so every judgement is a static function over plain values and `ACataclysmHUD::DrawBossBar`
 * is measurement and draw calls.
 */
UCLASS()
class CATACLYSM_API UCataclysmBossBar : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	/** Whether the bar is drawn at all: `Cataclysm.Overlay.BossBar`, on by default. */
	static bool Enabled();

	/**
	 * Whether `Boss` gets a bar: it is there, it is not dead, and it has a health to show a share of. The HUD passes
	 * the game mode's Cataclysm Boss, which is null on every other floor.
	 */
	static bool ShouldShowFor(const ACataclysmEnemyCharacter* Boss, float Health, float MaxHealth);

	/** The share of its health it has left, 0 to 1. */
	static float FillFor(float Health, float MaxHealth);

	/**
	 * The shares of its health at which a phase begins, highest first, each above 0 and below 1: the marks on the bar.
	 * Read from `ACataclysmEnemyCharacter::PhaseHealthFractions`, so a creature with no phases has none.
	 */
	static TArray<float> MarksFor(const TArray<float>& PhaseHealthFractions);

	/**
	 * Where the bar's panel is: centred, `WidthShare` of the screen wide (never wider than the screen), `TopMarginPx`
	 * down, and as tall as its contents and padding.
	 */
	static FBox2D BoxFor(const FVector2D& Viewport, float ContentHeight);

	/** Where on the screen the mark for `Fraction` is, across a bar running from `BarLeft` for `BarWidth`. */
	static float MarkXFor(float BarLeft, float BarWidth, float Fraction);

	/** The top of the creature panel while the bar shows: under the bar's panel, by `GapToCreaturePanelPx`. */
	static float CreaturePanelTopBelow(const FBox2D& BossBox);

	//~ Layout, in pixels at an unscaled viewport. Starting points; only play settles them.

	/**
	 * THE CREATURE PANEL'S NARROWEST, `UCataclysmCreaturePanel::MinimumWidthShare`, AND NO WIDER, so the empire status
	 * line at the top left, which shrinks to stay clear of that panel at its narrowest, stays clear of this too.
	 */
	static const float WidthShare;

	/** The creature panel's own margin above it, so the two line up. */
	static const float TopMarginPx;

	static constexpr float PaddingPx = 10.0f;
	static constexpr float LineGapPx = 6.0f;

	/** Taller than the creature panel's 16, because it is the one bar the fight is read from. */
	static constexpr float BarHeightPx = 20.0f;

	/** A phase mark: a line this wide across the whole bar's height and this far above and below it. */
	static constexpr float MarkWidthPx = 3.0f;
	static constexpr float MarkOverhangPx = 3.0f;

	static constexpr float GapToCreaturePanelPx = 8.0f;

	/** The name's size, relative to a damage number: the creature panel's title's. */
	static constexpr float NameScale = 1.0f;
	static constexpr float FiguresScale = 0.7f;

	/** The mark's colour, as six-digit sRGB hex: the panel's ink, so it reads against the red fill and the panel. */
	static const TCHAR* MarkHex;
};
