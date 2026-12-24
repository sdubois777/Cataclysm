// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "Math/Box2D.h"
#include "CataclysmBossBar.generated.h"

class AActor;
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
 * ONE THIN STRIP, since the owner played the Psyker fight on 2026-12-05: "all of the information at the top about
 * the boss like it's health and then the little ads health under it takes up way too much space. Basically blocks a
 * third of the arena from view". One line of text (the name, how many of the fight's creatures still stand, and as
 * many of its modifier names as fit, at the left; the health figures at the right) over a bar the strip's full width,
 * its bottom edge at most `TargetBottomPx` from the top of the screen. The creature panel is not drawn for the boss or
 * for anything its fight raised while this shows (`UCataclysmCreaturePanel::SuppressedBy`), and those creatures carry
 * a bar over them from the moment they stand (`UCataclysmCombatOverlay::ShouldShowBarFor`). The coordinating
 * session's judgement, 2026-12-05; `docs/DECISIONS.md` carries it and the genre sources.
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
	 * down, and as tall as its contents and padding. The margin and the padding are multiplied by `Scale`, the heads-up
	 * display's scale; the width is a share of the screen and keeps it.
	 */
	static FBox2D BoxFor(const FVector2D& Viewport, float ContentHeight, float Scale = 1.0f);

	/** Where on the screen the mark for `Fraction` is, across a bar running from `BarLeft` for `BarWidth`. */
	static float MarkXFor(float BarLeft, float BarWidth, float Fraction);

	/** The top of the creature panel while the bar shows: under the bar's panel, by `GapToCreaturePanelPx`. */
	static float CreaturePanelTopBelow(const FBox2D& BossBox);

	/**
	 * How tall the strip's contents are, without its padding, for a line of text `TextHeight` tall at `StripTextScale`: the
	 * line, `LineGapPx`, then the bar. Hand it to `BoxFor`. The bar's phase marks stand `MarkOverhangPx` into the gap
	 * above and the padding below, so they add nothing. The gap and the bar are multiplied by `Scale`, the heads-up
	 * display's scale; `TextHeight` is measured at it already.
	 */
	static float ContentHeightFor(float TextHeight, float Scale = 1.0f);

	/**
	 * Whether a creature is one a boss fight raised: a Soul Anchor, a Psychic Conduit, one of the Psyker's split
	 * bodies, a Risen of the Death arena, an eye the Watcher dropped, or one of its active headstones. Read by the class, so the bosses' own files
	 * need no change.
	 */
	static bool RaisedByTheFight(const AActor* Creature);

	/** Whether a creature is one of the Death arena's headstones and active. */
	static bool IsAnActiveHeadstone(const AActor* Creature);

	/**
	 * How many of the creatures the fight raised still stand, as the strip says it after the name: "3 anchors", "1
	 * conduit", "2 anchors, 1 body", and in the Death arena "2 Souls, 2 active headstones, 5 Risen": the Death boss's
	 * Souls first, as what the player is fighting to take away. Empty when none stands, so the name stands alone.
	 * AND THE WAR BOSS'S GUARD, "Guard 3", after the rest (2026-12-11): a count in words, as the Psyker's anchors are,
	 * until the owner asks for drawn marks.
	 */
	static FString StandingCountText(int32 SoulAnchors, int32 PsychicConduits, int32 SplitBodies,
									 int32 ActiveHeadstones = 0, int32 GraveRisen = 0, int32 Souls = 0, int32 Guard = 0);

	/**
	 * How long until the Void Nexus's Devour hits, in the same place: "Devour in 12", in whole seconds, rounded up so that
	 * it never reads 0 while there is time left. Empty for a time below nought, which is none coming.
	 */
	static FString DevourCountText(float Seconds);

	/** The strip's left text before any modifier names: the name, then `Separator` and the count when there is one. */
	static FString NameLineFor(const FString& Name, const FString& StandingCount);

	/**
	 * How many of the boss's modifier names, in order, fit after the name line: each costs `SeparatorWidth` and its own
	 * width, and the total must fit in `Room`. The rest are not drawn. A boss's modifiers had the creature panel to
	 * themselves until the strip; a name cut part-way would read as a different modifier, so a name either fits whole or
	 * is left off.
	 */
	static int32 ModifiersThatFit(const TArray<float>& ModifierWidths, float SeparatorWidth, float Room);

	/** Between the name, the count and each modifier name on the strip's line. */
	static const TCHAR* Separator;

	//~ Layout, in pixels at an unscaled viewport. Starting points; only play settles them.

	/**
	 * THE CREATURE PANEL'S NARROWEST, `UCataclysmCreaturePanel::MinimumWidthShare`, AND NO WIDER, so the empire status
	 * line at the top left, which shrinks to stay clear of that panel at its narrowest, stays clear of this too.
	 */
	static const float WidthShare;

	/**
	 * THE MOST THE STRIP MAY REACH DOWN THE SCREEN, its bottom edge in pixels from the top: 56, 5.2% of a screen 1080
	 * tall. The coordinating session's target, 2026-12-05. `Cataclysm.BossStrip.*` holds the strip to it with the real
	 * font.
	 */
	static constexpr float TargetBottomPx = 56.0f;

	/** Its own margin above it: less than the creature panel's 24, because every pixel here is arena hidden. */
	static constexpr float TopMarginPx = 10.0f;

	static constexpr float PaddingPx = 4.0f;

	/** Between the line of text and the bar under it. */
	static constexpr float LineGapPx = 3.0f;

	/** Between the left text and the figures at the right, so the two never touch. */
	static constexpr float ItemGapPx = 16.0f;

	/** Thinner than the creature panel's 16; the bar runs the strip's full width, so its length carries it. */
	static constexpr float BarHeightPx = 10.0f;

	/** A phase mark: a line this wide across the whole bar's height and this far above and below it. */
	static constexpr float MarkWidthPx = 3.0f;
	static constexpr float MarkOverhangPx = 2.0f;

	static constexpr float GapToCreaturePanelPx = 8.0f;

	/**
	 * The strip's one line of text, relative to a damage number: 0.7, the size the old boss bar's figures and the
	 * creature panel's lines are drawn at, so it is a size the owner has already read in this HUD rather than a new
	 * smaller one. Measured with the real font, a line is 18 px and the strip's bottom edge 49 px. The coordinating
	 * session's judgement, 2026-12-05; 0.45 measured 12 px.
	 */
	static constexpr float StripTextScale = 0.7f;

	/** The mark's colour, as six-digit sRGB hex: the panel's ink, so it reads against the red fill and the panel. */
	static const TCHAR* MarkHex;
};
