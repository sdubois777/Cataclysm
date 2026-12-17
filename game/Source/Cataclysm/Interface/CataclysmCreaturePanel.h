// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "Math/Box2D.h"
#include "CataclysmCreaturePanel.generated.h"

class AActor;
class UDataTable;

/**
 * Everything the panel at the top of the screen decides, and none of the
 * drawing.
 *
 * WHAT IT IS FOR. The word over a creature's head says WHICH creature in a pack
 * is worth looking at. It has no room to say WHAT that creature is, and the
 * thing a player most needs is exactly what will not fit: the design gives an
 * enemy one modifier per rung above Common, up to five for a Cataclysm Boss, and
 * those are mechanical effects -- a burning aura, a charm on being hit -- that
 * change how the creature must be fought. This panel is where they go. Issue
 * #740, and `docs/DECISIONS.md` carries the genre sources.
 *
 * NOTHING ASSIGNS A CREATURE A MODIFIER YET, so in play the modifier lines are
 * empty for every creature until one is typed into a placed enemy by hand.
 * That is issue #742, and it is stated here rather than discovered: a panel
 * that never shows the thing it was built for reads as broken.
 *
 * WHY IT IS A SEPARATE CLASS FROM UCataclysmCombatOverlay. That class is the
 * combat readability layer: what happens to a creature while it is being fought,
 * which is a bar, a number and a word. This is a description of one creature the
 * player deliberately pointed at, and it has its own switch, its own colours and
 * its own layout. Keeping them apart is what lets the panel be turned off
 * without losing the damage numbers, and the other way round.
 *
 * THE SPLIT BETWEEN JUDGEMENT AND DRAWING IS THE SAME ONE, and for the same
 * reason: the automation test command in `tools/unreal_build.py` passes -nullrhi
 * and AHUD::PostRender checks FApp::CanEverRender() before calling DrawHUD, so
 * no test in this project can watch anything reach the screen. Every judgement
 * here is therefore a static function over plain values, needing no world, no
 * canvas and no rendering device, and ACataclysmHUD::DrawCreaturePanel is
 * measurement and draw calls with no decisions in it.
 *
 * WHAT IS NOT DECIDED HERE. Which creature the cursor is over. That needs a
 * physics trace from a player controller and cannot be tested at all, so it is
 * ACataclysmHUD::CreatureUnderCursor and it is deliberately three lines long.
 */
UCLASS()
class CATACLYSM_API UCataclysmCreaturePanel : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	/** Whether the panel is drawn at all. Its own switch, not the bars'. */
	static bool CreaturePanelEnabled();

	/**
	 * Whether a creature the cursor is over gets a panel.
	 *
	 * EVERY RUNG, INCLUDING COMMON, and that is the opposite of the rule the
	 * word over the head follows. `UCataclysmCombatOverlay::ShouldShowRarityNameFor`
	 * refuses a Common because a word over 60% of what spawns is a word over most
	 * of the screen. Nothing is cluttered by this: the player pointed at one
	 * creature, and "Common Brute" is the answer to the question they asked.
	 *
	 * NOTHING OVER A CORPSE, the same rule and the same reason
	 * `UCataclysmCombatOverlay::ShouldShowBarFor` gives: an enemy destroys itself
	 * on the tick after it dies, so without this the panel would flash for one
	 * frame at the end of every fight.
	 *
	 * NOT THE PLAYER'S OWN PAWN. Their health is already on the frame, and
	 * `IsOverheadBarCandidate` is what answers that so there is one rule for it
	 * rather than two.
	 */
	static bool ShouldShowFor(const AActor* Creature,
							  const AActor* LocalPlayerPawn, float Health,
							  float MaxHealth);

	/**
	 * Whether the boss strip stands in for this panel: it shows (`bBossBarShows`), and `Creature` is `Boss` or one
	 * the fight raised (`UCataclysmBossBar::RaisedByTheFight`). The panel is then not drawn for it.
	 *
	 * THE OWNER, 2026-12-05, after playing the Psyker: the boss bar and this panel under it "Basically blocks a third
	 * of the arena from view". The strip carries the boss's name, health and modifier names; each raised creature
	 * carries a bar over it from the moment it stands. Any other creature is described here as before, under the
	 * strip. The coordinating session's judgement; `docs/DECISIONS.md` carries it.
	 */
	static bool SuppressedBy(bool bBossBarShows, const AActor* Creature, const AActor* Boss);

	/**
	 * Whether what the panel does this frame differs from what the fight log last said it did: it describes another
	 * creature (`Now` is not `Last`), or the same one is shown where it was hidden under the boss strip, or hidden where
	 * it was shown. The HUD writes `LogLineFor` only then, so a creature held on screen writes one line, not one a frame.
	 *
	 * ADDED AFTER THE OWNER'S SEVENTH PLAY OF THE PSYKER, 2026-12-06. The owner saw a health bar at the top of the
	 * screen refill during a Psychic Nova, while the log has the boss's health falling. This panel stands directly under
	 * the boss strip and describes the last creature the cursor was on, so a full-health creature described there is
	 * one explanation; the coordinating session asked for the line so the next fight's log can say.
	 */
	static bool LogsAChange(const AActor* Last, bool bLastHidden, const AActor* Now, bool bNowHidden);

	/**
	 * The fight-log line for that change: the creature's name, its health and maximum, whether it is the boss, and
	 * whether the panel is now describing it or hidden for it because the boss strip stands in (`SuppressedBy`).
	 */
	static FString LogLineFor(const FString& Name, float Health, float MaxHealth, bool bIsTheBoss,
							  bool bHiddenUnderTheBossStrip);

	/**
	 * Whether a creature is still described this long after the cursor last
	 * pointed at it.
	 *
	 * IT DOES NOT GO THE MOMENT THE CURSOR DOES. Pointing at a creature in a
	 * pack means putting the cursor on a body that is moving, being fought
	 * around, and often smaller than the cursor travels in one flick of the
	 * hand. A panel that vanished on the frame the cursor slipped off would be
	 * unreadable for exactly the creature it matters most for, which is one in
	 * a crowd. The project owner asked for this on 2026-08-19 after playing the
	 * first version.
	 *
	 * THE CREATURE IS STILL ASKED ABOUT WHILE IT LINGERS. Its health is read
	 * again every frame, so the bar keeps moving if it is being hit; and
	 * ShouldShowFor still refuses a corpse, so a creature killed during the
	 * linger takes its panel with it rather than leaving one over nothing.
	 *
	 * NO FADE, AND THAT IS DELIBERATE. Every contrast figure on this class is
	 * measured at full opacity, and text fading out passes through every ratio
	 * below the one that was measured on its way to nothing. A panel that is
	 * either there or not there is the readable answer.
	 *
	 * @param SecondsSincePointedAt  zero while the cursor is on the creature,
	 *        and rising once it has left
	 */
	static bool StillDescribed(float SecondsSincePointedAt);

	/** The enemy archetype table, loaded once. Null when it cannot be read. */
	static const UDataTable* LoadEnemyArchetypeTable();

	/** The enemy modifier table, loaded once. Null when it cannot be read. */
	static const UDataTable* LoadEnemyModifierTable();

	/**
	 * What an archetype row is called, as a person reads it.
	 *
	 * FROM THE TABLE RATHER THAN FROM THE CLASS NAME. `game/Data/EnemyArchetypes.csv`
	 * carries "Abyssal Warden" for the row `Abyssal_Warden`, and it is generated
	 * from the design workbook, so a creature renamed in the design is renamed on
	 * screen without anybody editing C++.
	 *
	 * @return an empty string for a row the table does not hold, and for a
	 *         creature that names no row at all
	 */
	static FString ArchetypeNameForRow(const UDataTable* EnemyArchetypeTable,
									   FName Row);

	/**
	 * What a creature is called on screen: its own name where it has one (`NameInsteadOfItsRow`), and its archetype
	 * row's otherwise. The panel's title and the boss bar both read it, so the Psyker is the Psyker in both. Issue
	 * #3037, slice S4.
	 */
	static FString NameOf(const class ACataclysmEnemyCharacter* Creature, const UDataTable* EnemyArchetypeTable);

	/**
	 * What a modifier row is called. The name only, not its description.
	 *
	 * THE NAME AND NOT THE SENTENCE. `game/Data/EnemyModifiers.csv` carries a
	 * full description for each -- "Emits a burning aura that deals constant fire
	 * damage to nearby players" -- and five of those at the top of the screen
	 * during a fight is a wall of text over the thing the player is fighting.
	 * Path of Exile shows short modifier names for the same reason and its
	 * players learn them. The descriptions stay in the table for a fuller view
	 * later; `docs/DECISIONS.md` records the trade.
	 *
	 * @return an empty string for a row the table does not hold
	 */
	static FString ModifierNameForRow(const UDataTable* EnemyModifierTable,
									  FName Row);

	/**
	 * Every named modifier a creature carries, in the order it carries them.
	 *
	 * A ROW THE TABLE DOES NOT HOLD IS DROPPED rather than drawn as a blank
	 * line. A blank line in the middle of a panel reads as a fault in the panel;
	 * a missing line reads as a creature with fewer modifiers, which is at least
	 * true of what could be found.
	 */
	static void ModifierNamesFor(const UDataTable* EnemyModifierTable,
								 const TArray<FName>& Rows,
								 TArray<FString>& OutNames);

	/**
	 * Every line the panel draws under the health bar, in the order it draws them.
	 * Issue #1997.
	 *
	 * `FloorsCommanderLine` FIRST, WHEN THIS CREATURE IS THE FLOOR'S COMMANDER, then the
	 * modifier names unchanged. The dungeon floor rule `War_March_of_Progress` pays the
	 * player for killing one chosen creature a floor, and nothing else in play says which
	 * one it is; this line is how a player finds it, by pointing at it. First, because it
	 * says why this creature matters on this floor, which a modifier does not. Ruled under
	 * the project owner's delegation, as are the two choices beside it: no colour or art
	 * of its own, and no line for a Commander that has been killed (the caller answers
	 * false for one, and the panel is not drawn for a corpse anyway).
	 *
	 * A FUNCTION OF PLAIN VALUES, so a test can read the lines. Whether a creature IS the
	 * floor's Commander is `ACataclysmDungeonGameMode::IsTheFloorsCommanderIn`, which the
	 * heads-up display asks and no automation test can reach; see its comment.
	 */
	static void LinesUnderTheHealthBar(bool bIsTheFloorsCommander,
									   const TArray<FString>& ModifierNames,
									   TArray<FString>& OutLines);

	/**
	 * What the panel says about the floor's Commander.
	 *
	 * THE WORDS THE FLOOR PANEL ALREADY USES for the same creature -- "<name>, this
	 * floor's Commander, alive" -- so the two panels name it the same way. The word
	 * "Commander" means three things in this game; `docs/DECISIONS.md` (2026-09-18,
	 * "Every elite creature buffs the allies beside it") records which is which, and this
	 * line is the War March of Progress one.
	 */
	static const TCHAR* FloorsCommanderLine;

	/**
	 * The panel's first line: which rung, then which creature.
	 *
	 * ONE LINE RATHER THAN TWO, because "Elite Brute" is how a player says it and
	 * two lines would put the rarity and the name at different sizes for no
	 * reason. The rarity comes first for the same reason it does in speech.
	 *
	 * A CREATURE WITH NO ARCHETYPE STILL GETS A TITLE. The sandbox's training
	 * dummies are the base enemy class with no archetype row, and issue #39 is
	 * what gives every creature one. Until then they are named by
	 * UnnamedCreature rather than leaving the panel headed by a rarity on its
	 * own, which would read as the name having gone missing.
	 */
	static FString TitleFor(const FString& ArchetypeName,
							const FString& RarityName);

	/**
	 * Where the whole panel goes, given how much is inside it.
	 *
	 * THE TOP CENTRE OF THE SCREEN. That is where the project owner asked for
	 * it, and it is where Last Epoch puts the same information. It is also the
	 * one part of the screen that is free: the player's own bars are in the
	 * bottom left corner and the creature being described is under the cursor,
	 * which is nowhere near the top edge in a top-down game.
	 *
	 * A FLOOR ON THE WIDTH, WHICH IS WHAT STOPS IT JITTERING. Health is redrawn
	 * every frame and its figures change width as the digits do, so a panel
	 * sized only to its contents would breathe in and out through a fight. Below
	 * the floor the panel is a fixed size; above it, a long modifier name still
	 * fits rather than being cut off.
	 *
	 * @param Viewport       the whole drawable area, in pixels
	 * @param ContentWidth   the widest thing that has to fit, without padding
	 * @param ContentHeight  everything stacked up, without padding
	 * @param TopPx          where its top is: `TopMarginPx`, or under the boss bar while that shows
	 *                       (`UCataclysmBossBar::CreaturePanelTopBelow`, issue #3037), already scaled
	 * @param Scale          the heads-up display's scale, which the padding is multiplied by; the width's floor is a
	 *                       share of the screen and keeps it
	 */
	static FBox2D PanelBoxFor(const FVector2D& Viewport, float ContentWidth,
							  float ContentHeight, float TopPx = TopMarginPx, float Scale = 1.0f);

	//~ Layout, in pixels at an unscaled viewport. None of this can be seen by a
	//~ test; every figure is a starting point and only play settles it.

	/**
	 * How long the panel stays after the cursor has left the creature, in
	 * seconds.
	 *
	 * ONE SECOND IS THE PROJECT OWNER'S OWN FIGURE, asked for on 2026-08-19
	 * after playing a build with no hold at all. It is long enough to finish
	 * reading five modifier lines after the cursor has moved, and short enough
	 * that pointing at a second creature does not feel like waiting -- and
	 * pointing at a second creature does not wait anyway, because a new
	 * creature replaces the old one on the frame it is pointed at.
	 */
	static constexpr float LingerSeconds = 1.0f;

	/** Clear space between the top of the screen and the panel. */
	static constexpr float TopMarginPx = 24.0f;

	/** Clear space between the panel's edge and everything inside it. */
	static constexpr float PaddingPx = 14.0f;

	/** Clear space between one line inside the panel and the next. */
	static constexpr float LineGapPx = 6.0f;

	/**
	 * The narrowest the panel is drawn, as a share of the viewport's width.
	 *
	 * 0.28 IS 538 PIXELS AT 1920 WIDE, which holds "Cataclysm Boss Abyssal
	 * Warden" and every modifier name in `game/Data/EnemyModifiers.csv` without
	 * the panel having to grow for them.
	 */
	static constexpr float MinimumWidthShare = 0.28f;

	/** How tall the health bar inside the panel is. */
	static constexpr float HealthBarHeightPx = 16.0f;

	/**
	 * How thick the outline around that bar is.
	 *
	 * THE BAR HAS AN OUTLINE RATHER THAN A TRACK BEHIND IT, and that is a
	 * measurement rather than a preference. A bar drawn the ordinary way -- a
	 * grey track with a red fill over part of it -- needs three colours to be
	 * separable from each other, and there is no grey that works: to clear 3:1
	 * against this panel a track has to reach about 14% relative luminance, and
	 * the health red is already at 14.3%. `#606B78` measures 3.21:1 against the
	 * panel and **1.00:1 against the health fill**, so the filled part and the
	 * empty part would be one flat block to anybody who cannot separate the
	 * hues. An outline avoids the three-way problem: the bar's full extent is
	 * shown by the line, and the filled share is red against the panel itself,
	 * which measures 3.20:1.
	 */
	static constexpr float BarOutlinePx = 1.0f;

	/** The title's size, relative to a damage number. */
	static constexpr float TitleScale = 1.0f;

	/** A modifier line's size, relative to a damage number. Quieter than the
	 *  title, because the title is what the player looked for. */
	static constexpr float LineScale = 0.7f;

	/** How thick the panel's own edge is. */
	static constexpr float EdgePx = 2.0f;

	//~ Colours, as six-digit sRGB hex, the same form UCataclysmCombatOverlay and
	//~ UCataclysmInventoryScreen use.

	/**
	 * The panel behind the text.
	 *
	 * THE SAME NEAR-BLACK THE INVENTORY SCREEN USES, so the game has one panel
	 * rather than two that nearly match. It is a separate constant because the
	 * two panels differ in the thing that matters here -- how much of the world
	 * they hide -- and sharing the value is not a reason to share the decision.
	 */
	static const TCHAR* PanelHex;

	/**
	 * How much of the world the panel hides.
	 *
	 * LOWER THAN THE INVENTORY SCREEN'S 0.94, WHICH IS THE WHOLE DIFFERENCE
	 * BETWEEN THEM. That screen stops the player looking at the dungeon. This
	 * one is read while the fight is still happening, at the top of the screen,
	 * where something can walk into the strip it covers. Ten per cent of the
	 * world showing through is enough to see that happen and not enough to hurt
	 * the text: `tools/tests/test_the_creature_panel_is_readable.py` measures the
	 * ink against this panel composited over the brightest world surface the
	 * design allows, rather than against the panel colour on its own.
	 */
	static constexpr float PanelOpacity = 0.90f;

	/**
	 * The panel's own edge, and the outline around the health bar inside it.
	 *
	 * THE EDGE IS THE ONLY THING THAT MAKES THE PANEL A SHAPE, and that is a
	 * measured claim rather than a stylistic one. The design caps a world
	 * surface at 30% brightness, and this panel over a surface at that cap
	 * measures **1.86:1** -- so on a pale stone floor the fill alone is very
	 * nearly invisible, however opaque it is made. Nothing about the opacity
	 * fixes that; the panel is near-black on purpose, because that is what keeps
	 * the text readable.
	 *
	 * SO THIS COLOUR HAS TO CLEAR 3:1 AGAINST BOTH SIDES OF ITSELF: against the
	 * panel within, and against the brightest floor the design permits without.
	 * It measures 5.98:1 and 3.21:1. That is what forced it lighter than the
	 * inventory screen's edge, which only ever has to be seen against its own
	 * panel and sits at 2.43:1.
	 *
	 * `tools/tests/test_the_creature_panel_is_readable.py` measures all of it.
	 */
	static const TCHAR* EdgeHex;

	/**
	 * The colour every piece of text on the panel is drawn in.
	 *
	 * ONE INK FOR THE WHOLE PANEL, which is the answer issue #734 reached for
	 * the inventory screen: one colour is one contrast ratio to keep above the
	 * threshold rather than one per rung. Measured at 13.75:1 against this panel
	 * over the brightest world surface the design allows.
	 */
	static const TCHAR* InkHex;

	/**
	 * What a creature with no archetype is called.
	 *
	 * IT IS NOT A GUESS AT THE CREATURE'S NAME. Nothing in the game reads
	 * `game/Data/EnemyArchetypes.csv` to build a creature yet -- that is issue
	 * #39 -- so the two enemies that exist name their own row and the sandbox's
	 * training dummies, which are not an archetype at all, name none. This is
	 * what the panel says for those.
	 */
	static const TCHAR* UnnamedCreature;
};
