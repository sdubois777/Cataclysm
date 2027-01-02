// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "Interface/CataclysmCombatOverlay.h"
#include "Interface/CataclysmEmpireStatusBar.h"
#include "Interface/CataclysmFloorMap.h"
#include "Interface/CataclysmSkillBar.h"
#include "Interface/CataclysmStatusLines.h"
#include "Interface/CataclysmTextSizes.h"
#include "Interface/CataclysmTextStretch.h"
#include "Math/Box2D.h"
#include "CataclysmHUD.generated.h"

class ACataclysmCharacterBase;
class ACataclysmDroppedItem;
class ACataclysmFloorObject;
class ACataclysmEnemyCharacter;
class UFont;

/**
 * Everything the player can see about a fight while it is happening.
 *
 * IT BEGAN AS THREE THINGS, which was the whole of issue #518: a bar over
 * every creature that has been hurt, a number where each blow lands, and the
 * player's own health in the corner -- the smallest thing that makes a combat
 * figure judgeable by playing it, which is how this project settles combat
 * constants. The designed heads-up display is issue #49, and two of its lines
 * are drawn here now: the skill slots with their cooldowns (`DrawSkillBar`) and
 * the empire status bar (`DrawEmpireStatusBar`). The minimap is not built.
 *
 * IT DRAWS ON THE CANVAS RATHER THAN THROUGH UMG, and the reasoning is on
 * UCataclysmCombatOverlay. In short: no module dependency, no widget Blueprint
 * and no content asset of any kind, at the cost of no layout and no
 * localisation. Issue #650 is the port.
 *
 * NOTHING HERE DECIDES ANYTHING. Every judgement -- whether a bar draws, what a
 * number says, what colour, how far above a head, how fast it fades -- is a
 * static function on UCataclysmCombatOverlay, because no automation test can
 * watch anything reach the screen. AHUD::PostRender checks FApp::CanEverRender()
 * before it calls DrawHUD, and the test command in tools/unreal_build.py passes
 * -nullrhi, so DrawHUD never runs under test at all. The same wall issue #559
 * records for the impact particle. Keeping this class to arithmetic and draw
 * calls is what leaves the rest covered.
 *
 * bShowHUD, which AHUD already has, is what the design's Heretic lethality mode
 * needs: it hides the heads-up display entirely, and Hardcore shows the map
 * overlay only. Neither mode exists yet.
 */
UCLASS()
class CATACLYSM_API ACataclysmHUD : public AHUD
{
	GENERATED_BODY()

public:
	ACataclysmHUD();

	virtual void DrawHUD() override;

	/**
	 * THE HEADS-UP DISPLAY'S SCALE ON THE LAST FRAME DRAWN: `UCataclysmHudScale::For` of the canvas, which is the
	 * screen's shorter side over 1080 times the player's Interface size. Every size, gap, margin and text size this
	 * class draws is multiplied by it (`Px`, and inside `MeasureTextCentred` and `DrawOutlinedText`); a position given
	 * as a share of the screen keeps its share. 1 before the first frame. The heads-up display scaling's second slice,
	 * 2026-12-17; the play-in-editor window reads it during play.
	 */
	float HudScaleDrawn() const { return HudScale; }

	/**
	 * WHERE THE WORDS OVER A CREATURE GO, from the height of its anchor on the screen, which is where its bar starts: the
	 * top of its name, above the bar, and the top of its status line, under it. `LineHeight` is how tall the font makes
	 * a line at this `Scale`, the display's.
	 */
	static float OverheadNameTop(float AnchorY, float LineHeight, float Scale);
	static float OverheadStatusTop(float AnchorY, float Scale);

	/** How far above or below the anchor any of it is drawn, the words' outline included. */
	static float OverheadReach(float LineHeight, float Scale);

	/** The health bar as last drawn, and the text placed on it: for the window that measures them with the real font. */
	const FBox2D& HealthBarDrawn() const { return HealthBarLast; }
	const TArray<FCataclysmPlacedText>& HealthTextDrawn() const { return HealthTextLast; }

	/**
	 * WHERE A PLAYER BAR'S WORDS GO, EACH INSIDE ITS BAR WITH ITS OUTLINE. The heads-up display scaling's second slice,
	 * from the skill bar's screenshots of 2026-12-16: the figures were drawn at one size two pixels below the bar's top,
	 * taller than the bar, so they ran over its edges and their outline read as a second copy.
	 *
	 * The figures go in the part of the bar the fill can reach and the reserved label in the dark band (`BandShare`
	 * of the bar, at its right-hand end), each shrunk to fit its part (`UCataclysmSkillBar::PlaceIn`) inside an inset
	 * of the outline's spread at the largest size, `OutlineSpreadFor`. When either would be drawn below
	 * `PoolTextSplitLeast` of the size the figures get across the whole bar, the two are joined into one line across the
	 * whole bar instead. With no label, the figures take the whole bar.
	 *
	 * @param ScaleMost the largest the words may be: `PoolTextScaleMost` times the display's scale, a size as
	 *                  `UCataclysmSkillBar::PlaceIn` takes one
	 * @param Measure   the size of a text at a size, as `MeasureTextCentred` gives it at a display scale of 1
	 */
	static TArray<FCataclysmPlacedText> PoolTextOnBar(const FString& Figures, const FString& Reserved, const FBox2D& Bar,
													  float BandShare, float ScaleMost, FCataclysmMeasureText Measure);

	/** How far `DrawOutlinedText` spreads the outline around text drawn at this size times `TextScale`, in pixels. */
	static float OutlineSpreadFor(float Sized);

	/** The largest a player bar's words are drawn, before the display's scale: the size they were drawn at until 2026-12-17. */
	static constexpr float PoolTextScaleMost = 1.0f;

	/** Below this share of their whole-bar size, a bar's figures and its reserved label are joined into one line. A judgement. */
	static constexpr float PoolTextSplitLeast = 0.6f;

	/**
	 * Takes a number to draw. Called from the attribute set that resolved the
	 * hit, through UCataclysmCombatOverlay::Record.
	 *
	 * DROPS THE OLDEST WHEN FULL rather than refusing the newest. An area skill
	 * landing on twenty enemies produces twenty numbers in one frame, and the
	 * ones worth keeping are the ones that just arrived.
	 */
	void AddDamageNumber(const FCataclysmDamageNumber& Number);

	/** How many numbers are waiting to be drawn. For tests. */
	int32 NumbersWaiting() const { return Numbers.Num(); }

	/**
	 * The numbers waiting to be drawn, oldest first. For tests.
	 *
	 * COUNTING THEM IS NOT ENOUGH TO CHECK THE CEILING. Whether the oldest or
	 * the newest are dropped is the whole of the rule, and both answers leave
	 * the same count behind.
	 */
	const TArray<FCataclysmDamageNumber>& NumbersWaitingList() const
	{
		return Numbers;
	}

	/** Removes every number that has outlived its lifetime, given the time now. */
	void DropExpired(float WorldSeconds);

	/**
	 * The drop whose drawn name covers this point on screen, or nullptr.
	 *
	 * WHY THE HEADS-UP DISPLAY ANSWERS THIS. The name is what a player
	 * clicks, and where a name IS on screen is only known by whatever
	 * drew it: it depends on the projection, the font, the text scale and
	 * the length of the item's own name. So the draw records the rectangle
	 * it filled and this reads it back.
	 *
	 * THE RECTANGLES ARE ONE FRAME OLD AT MOST. Input is processed before
	 * the frame is drawn, so a click is tested against where the names were
	 * last drawn. A drop does not move, and the camera cannot travel far in
	 * a frame, so the error is smaller than the name itself.
	 *
	 * A DROP FURTHER THAN TEN METRES AWAY IS NOT FOUND HERE AT ALL, since
	 * issue #1116. DrawDropNames stopped naming those, and no name means no
	 * rectangle. The project owner chose that on 2026-08-31: it also ends the
	 * walk-and-collect that a click from beyond arm's reach used to start,
	 * which is what Path of Exile and Last Epoch do.
	 *
	 * EMPTY WHEN NOTHING HAS BEEN DRAWN, which is every automation test:
	 * AHUD::PostRender checks FApp::CanEverRender() and the test command
	 * passes -nullrhi, so DrawHUD never runs. The judgement this makes is
	 * therefore tested through UCataclysmDropPickup::IndexOfNameUnderPoint
	 * rather than through this.
	 */
	ACataclysmDroppedItem* DropUnderPoint(const FVector2D& Point) const;

	/**
	 * The floor object whose name tag is under this screen point, or null: the same test `DropUnderPoint` makes, on
	 * the tags `DrawFloorObjectNames` drew this frame. Issues #1820 and #41, the choice screen.
	 */
	ACataclysmFloorObject* FloorObjectUnderPoint(const FVector2D& Point) const;

private:
	/**
	 * The player's own health and mana, and its energy shield when it has one. Under them, nearest the corner, the
	 * level and the experience into it (`UCataclysmExperienceBar`, issue #2744). Above them, the list of what is
	 * affecting the player that `UCataclysmPlayerEffects` builds: debuffs in red, then buffs in white. Issue #1591.
	 */
	void DrawPlayerVitals();

	/**
	 * One of the player's own pools: a bar in the corner, with its figures.
	 * `Reserved` is drawn as a dark band at the bar's right-hand end, under the
	 * figures, in `ReservedHex` (health's shade when null). Health (issue #1833)
	 * and Fervour (issue #1160) have one; only Fervour's is labelled.
	 * `Maximum` is always the whole maximum, reserved part included.
	 * `Counted`, for health and Fervour, is what the character counts as having, which the figures name when it is not
	 * `Current`. When it is less, the fill above it is drawn as owed (Deficit, 2026-12-21).
	 */
	void DrawPlayerPool(float Top, float Current, float Maximum,
						const TCHAR* FillHex, float Reserved = 0.0f,
						const TCHAR* ReservedHex = nullptr,
						bool bLabelReserved = false, float Counted = -1.0f);

	/**
	 * The player's six ability slots, along the bottom middle of the screen.
	 *
	 * WHAT IT DECIDES IS NOTHING. `UCataclysmSkillBar` answers what each box
	 * holds, where it goes, what colour it is and what the wait on it reads as;
	 * this turns those answers into rectangles and text. The split is there
	 * because `DrawHUD` never runs under test -- the automation command passes
	 * `-nullrhi`, so there is no canvas at all -- and it is the same split this
	 * class already has with `UCataclysmCombatOverlay` for everything else.
	 */
	void DrawSkillBar();

	/**
	 * The map of the current floor, when the player has it shown. Issue #2805. Every judgement is a static on
	 * `UCataclysmFloorMap`; this draws: the seen floor as one rectangle a run, clipped to the map's square, the stairs
	 * once seen or after five minutes on the floor, what still holds them and the direction arrow (the owner's request
	 * of 2026-12-16), Legendary drops and the player at the centre. Nothing marks the square itself: no backdrop, no
	 * edge line and no legend (the owner, 2026-12-16 and 2026-12-17). Nothing is drawn while a full screen is open.
	 */
	void DrawFloorMap();

	/**
	 * Whether the floor map is drawn this frame: `UCataclysmFloorMap::ShouldDraw` asked with the controller's Tab
	 * state, whether there is a built floor and a body, and whether a full screen is open. `DrawFloorMap` draws only
	 * when it is true and `DrawSkillBar` leaves out the lines above the bar when it is, so the two cannot disagree.
	 */
	bool IsTheFloorMapDrawn() const;

	/** The runs last worked out, which floor and which change they are for. Rebuilt only on a change. */
	TArray<FCataclysmFloorMapRun> FloorMapRuns;
	TArray<FCataclysmFloorMapRun> FloorMapHouseRuns;
	TWeakObjectPtr<class ACataclysmDungeonFloor> FloorMapRunsFloor;
	int32 FloorMapRunsChange = -1;

	/** The pop-up over one box: its name and description, above the box. Issue #1193. */
	void DrawSkillPopup(const struct FCataclysmSkillBarSlot& Slot, const FVector2D& BoxOrigin);

	/**
	 * A pop-up of `Lines` on the skill box's backing, above the point `Origin` and held inside the screen: what
	 * `DrawSkillPopup` draws, for any caller. The shield bar's absorb pop-up is the second (issue #3035).
	 */
	void DrawPopupLinesAbove(const TArray<FString>& Lines, const FVector2D& Origin);

	/**
	 * The empire status bar, one line in the top left corner: dungeons standing, the next surge, cities at risk.
	 * Issue #49. Nothing while no empire run is bound. `UCataclysmEmpireStatusBar` decides what it says, where it goes
	 * and how small it may be shrunk; this measures the line and draws it.
	 */
	void DrawEmpireStatusBar();

	/**
	 * The four potion slots, in the bottom-right corner. Issue #806. Each box
	 * shows its key, a bar of its charges filled from the bottom, and the drinks
	 * it holds; a box holding too few charges for a drink is dimmed.
	 * `UCataclysmPotions` owns the layout and the numbers, for the reason the
	 * skill bar's helpers give.
	 */
	void DrawPotions();

	/**
	 * What the player's last death in a dungeon of the empire cost, centred on the screen in two lines, while
	 * `ACataclysmPlayerCharacter::DeathCostNoticeIsUpAt` says it is up: for `DeathCostNoticeSeconds` after standing
	 * back up. Issue #41, ruled 2026-11-02. Another caller of `DrawTextCentred`; no banner system is started.
	 */
	void DrawDeathCostNotice();

	/**
	 * The notice saying what a new weapon added to the skill pool, while `ACataclysmPlayerCharacter::SkillPoolNoticeIsUpAt`
	 * says it is up. Issue #837 slice 2. One line, centred, shrunk to fit; above the death cost's, which it never meets.
	 */
	void DrawSkillPoolNotice();

	/**
	 * The warning of the player's corrupted double, while `ACataclysmPlayerCharacter::DoubleWarningIsUpAt` says one is up.
	 * Issue #2693. One line, centred, shrunk to fit, between the skill pool's notice and the death cost's, so none of the
	 * three is drawn over another.
	 */
	void DrawDoubleWarning();

	/** A Timed dungeon's clock while it runs: the time left, centred at the top, red once little is left; and under it how
	 *  many items the last floor's boss would drop now. */
	void DrawTimedClock();

	/** A Hollow's seals: how many are shut, a bar for the one being held, and what to do. 2026-12-23. */
	void DrawTheHollowsSeals();

	/** War's siege: how much of its army has fallen or how many of its weapons, with a bar for the army. 2027-01-01. */
	void DrawTheSiege();

	/**
	 * "Press any key or button to resume", centred, while the player's controller says a resumed walk is held
	 * (`ACataclysmPlayerController::IsHeldUntilFirstInput`). Issue #2970. The heads-up display is drawn while the game
	 * is paused, which is when this line is up.
	 */
	void DrawResumeHoldLine();

	/** A character something can be drawn over this frame, and the point on the screen that all of it is placed by. */
	struct FOverhead
	{
		const ACataclysmCharacterBase* Character = nullptr;
		FVector2D At = FVector2D::ZeroVector;
	};

	/**
	 * Every character whose bar, name or status line can reach the screen (`UCataclysmCombatOverlay::CanReachTheScreen`).
	 *
	 * FOUND ONCE A FRAME FOR ALL THREE. Each of them went over every character in the world by itself, and asked where
	 * the creature is on the screen only after its words were written. A floor holds up to about three hundred creatures
	 * and the screen shows a few of them. Used in the frame it was found in and kept nowhere.
	 *
	 * EVERY CHARACTER RATHER THAN EVERY ENEMY. ACataclysmCharacterBase covers the enemy branch, both its subclasses, and
	 * a minion, which is a separate branch off the same base. A minion is the player's rather than an opponent, and a bar
	 * over one is the same answer to the same question: something with health has been hurt. Last Epoch treats minions
	 * the same way, with their own toggle beside enemies and players.
	 */
	TArray<FOverhead> FindOverheads();

	/** A bar over every creature that has been hurt and is not the player. */
	void DrawOverheadBars(const TArray<FOverhead>& Overheads);

	/**
	 * The rarity of every enemy that is not Common, said in a word over it.
	 *
	 * ITS OWN PASS RATHER THAN A LINE INSIDE DrawOverheadBars, because the two
	 * answer different questions and appear at different times. A bar says how a
	 * fight is going and waits for the creature to be hurt; a word says whether
	 * to start one and has to be there before anything is hit. Sharing a loop
	 * would mean sharing a condition, and the whole point is that they differ.
	 *
	 * NOTHING HERE DECIDES ANYTHING. Whether a word is drawn at all is
	 * UCataclysmCombatOverlay::ShouldShowRarityNameFor and what it says is
	 * UCataclysmEnemyRarity::RarityNameForStep, for the reason this class's
	 * header gives.
	 */
	void DrawRarityNames(const TArray<FOverhead>& Overheads);

	/** The status line under a creature's bar -- "Armor -20%", "Slowed -15%"
	 *  -- while either holds. Issue #1515. */
	void DrawStatusLines(const TArray<FOverhead>& Overheads);

	/**
	 * The panel at the top of the screen describing the creature under the
	 * cursor.
	 *
	 * WHAT IT IS FOR, WHICH IS NOT WHAT THE WORD OVER THE HEAD IS FOR. The word
	 * says which creature in a pack to look at. This says what that one
	 * creature is, and it is the only place a creature's MODIFIERS can ever
	 * appear -- one per rung above Common, five for a Cataclysm Boss, and they
	 * are mechanical effects that change how it has to be fought. Issue #740.
	 *
	 * NOTHING HERE DECIDES ANYTHING, for the reason this class's header gives.
	 * Whether a panel is drawn is UCataclysmCreaturePanel::ShouldShowFor, what
	 * its first line says is UCataclysmCreaturePanel::TitleFor, and where it
	 * goes is UCataclysmCreaturePanel::PanelBoxFor. This measures, lays out and
	 * draws.
	 *
	 * MEASURED IN FULL BEFORE ANYTHING IS DRAWN, the same two-pass shape
	 * DrawDropNames uses and for a sharper version of its reason: the panel is
	 * as wide as the widest line inside it, so the first line cannot be printed
	 * until the last one has been measured.
	 */
	void DrawCreaturePanel();

	/**
	 * The Cataclysm Boss's bar at the top of the screen, while one stands: its name, its health and a mark where each
	 * of its phases begins. Every judgement is `UCataclysmBossBar`'s. Issue #3037, slice S4.
	 *
	 * DRAWN BEFORE THE CREATURE PANEL, which reads `BossBarBottomPx` to stand under it.
	 */
	void DrawBossBar();

	/**
	 * The arrows at the edge of the screen in the two boss fights that have them: at each active headstone in the Death
	 * arena, row 11, and at each lit seal in the Void Nexus's room. Every judgement is `UCataclysmOffScreenArrow`'s.
	 */
	void DrawBossFightArrows();

	/**
	 * An arrow at the edge of the screen for the light nearest to a player whom voidlings cling to, while it is off
	 * screen. Step 5b of the Void plan, 2026-12-21. Which light is `UCataclysmOffScreenArrow::LightToPointAt`'s.
	 */
	void DrawLightArrow();

	/** One such arrow for a point of the world, filled with `Fill`; nothing while the point is on screen. */
	void DrawEdgeArrowTo(const FVector& Where, const FLinearColor& Fill);

	/** The bottom of the boss bar's panel this frame, or a negative number when it was not drawn. */
	float BossBarBottomPx = -1.0f;

	/**
	 * The creature the cursor is pointing at, or nullptr.
	 *
	 * AN OBJECT QUERY FOR PAWNS, NOT A TRACE ON THE VISIBILITY CHANNEL, and
	 * that is the one thing about this worth knowing. The engine's stock `Pawn`
	 * collision profile sets `Visibility` to Ignore and its `CharacterMesh`
	 * profile does the same, so the visibility trace
	 * ACataclysmPlayerController::UpdateCachedDestination uses passes straight
	 * through every creature in the game and lands on the floor behind it --
	 * which is exactly why clicking an enemy walks to it rather than doing
	 * something else. Asking for Pawn OBJECTS instead is what finds the
	 * creature, and it is the same channel UCataclysmTargeting already uses to
	 * find things to hit.
	 *
	 * A CURSOR OVER AN OPEN SCREEN POINTS AT NOTHING. Without that test a
	 * cursor resting on an inventory cell would describe whatever creature
	 * happens to stand behind the panel, which is the same fault issue #731
	 * fixed for clicks.
	 *
	 * NOT TESTABLE, AND DELIBERATELY SHORT BECAUSE OF IT. It needs a player
	 * controller, a mouse and a physics scene; the automation command in
	 * tools/unreal_build.py passes -nullrhi. Everything it feeds is testable
	 * and lives on UCataclysmCreaturePanel, and whether a capsule or a body part
	 * is nearer is UCataclysmBodyParts::NearerOf, which has a test.
	 */
	const ACataclysmEnemyCharacter* CreatureUnderCursor() const;

	/** Every floating number that has not yet faded. */
	void DrawDamageNumbers();

	/** The name of every item lying on the floor within ten metres of the
	 *  character, over where it lies. Issue #1116. */
	void DrawDropNames();

	/** The name tags of the floor objects near the character, drawn and recorded as the drops' are. */
	void DrawFloorObjectNames();

	/**
	 * The tag "Soul" over every Soul near the character, in its one colour, drawn as a floor object's tag is: Reaper's
	 * Embrace's six-piece, ruled 2026-10-18 (R8). Not recorded for a click, since a Soul is taken by walking over it.
	 */
	void DrawReaperSoulNames();

	/**
	 * The tag "Remains" over every remains of the local player's own near the character, in their one colour, drawn
	 * as a Soul's tag is: the Death finish's slice D (2026-11-26), Bone Fuse's "a small marker where each one fell ...
	 * which only you see". With Grave Robber a rarer creature's say so, "Elite remains" (`UCataclysmRemains::TagOf`,
	 * 2026-12-21). Only the viewer's own: another player's remains are not drawn. Not recorded for a click;
	 * remains are used by summon skills, weapon skills and the Bone Colossus, never picked up.
	 */
	void DrawRemainsNames();

	/**
	 * The tag "Demonic soul" over every soul Soul Harvest released that is still floating near the character, in its
	 * one colour, drawn as a Reaper's Soul's tag is, so a player sees a soul travel to the creature it will feed. Issue
	 * #1671. Not recorded for a click: nothing can take one.
	 */
	void DrawHarvestedSoulNames();

	/**
	 * The tag "Soul shard" over every shard the Death boss knocked out of the player that is still lying or flying near
	 * the character, so the player sees where to go back for it. Slice 3b of the Death boss. Not recorded for a click:
	 * a shard is taken by walking within 1.5 m of it.
	 */
	void DrawSoulShardNames();

	/**
	 * Tags of one text and one colour, each `HeightCm` over a point in the world, measured first and separated so two
	 * do not print over each other, with a plain border. What the two souls' tags share.
	 */
	void DrawPlainTags(const TArray<FVector>& Over, float HeightCm, const FString& Words, const FLinearColor& Ink);

	/** The same with a text of its own for each point, `Words[Index]` over `Over[Index]`: the remains' tags. */
	void DrawPlainTags(const TArray<FVector>& Over, float HeightCm, const TArray<FString>& Words, const FLinearColor& Ink);

	/** One bar: a dark backing, then the filled share of it. */
	void DrawBar(float ScreenX, float ScreenY, float Width, float Height,
				 float Fraction, const FLinearColor& Fill, float Opacity);

	/**
	 * Draws text centred on a point rather than starting at it.
	 *
	 * A NUMBER MUST SIT OVER WHAT IT DESCRIBES, and DrawText places the LEFT
	 * edge at the coordinate given, so a four figure number would sit noticeably
	 * further right than a one figure one over the same creature.
	 *
	 * @return the rectangle the text filled, so a caller that needs the
	 *         text to be clickable knows where it landed. A drop's name
	 *         is the only such caller today.
	 */
	FBox2D DrawTextCentred(const FString& Text, const FLinearColor& Colour,
						   float CentreX, float TopY, float Scale);

	/**
	 * Where a piece of text WOULD be drawn, without drawing it.
	 *
	 * SEPARATE FROM THE DRAW so that several pieces of text can be laid out
	 * against each other before any of them is committed to the screen. That is
	 * what DrawDropNames does: it measures every drop's name, moves the ones
	 * that would overlap, and draws them afterwards.
	 */
	FBox2D MeasureTextCentred(const FString& Text, float CentreX, float TopY,
							  float Scale);

	/**
	 * Draws text with its black outline, with its top left corner at a point.
	 *
	 * EVERY PIECE OF TEXT THIS CLASS DRAWS GOES THROUGH HERE. DrawTextCentred is
	 * a measure followed by a call to this, and the drop names are a measure,
	 * a layout pass and then a call to this. The outline lives here for that
	 * reason, and `tools/tests/test_the_heads_up_display_outlines_its_text.py`
	 * reads this function's body.
	 */
	void DrawOutlinedText(const FString& Text, const FLinearColor& Colour,
						  float Left, float Top, float Scale);

	/** A piece of text `UCataclysmSkillBar` has placed, drawn where and at the size it says; nothing when empty. */
	void DrawPlaced(const FCataclysmPlacedText& Placed, const FLinearColor& Colour);

	/**
	 * A text's size at a size that already carries the display's scale, as `UCataclysmSkillBar`'s measured layouts
	 * take one: their sizes are their own times the scale they are handed, which is `HudScale`.
	 */
	FVector2D MeasureAtSize(const FString& Text, float Sized);

	/** A player bar's words, placed by `PoolTextOnBar` and drawn, and kept as `PoolBarLast` and `PoolTextLast`. */
	void DrawPoolText(const FString& Figures, const FString& Reserved, const FBox2D& Bar, float BandShare);

	/**
	 * Draws a hollow rectangle of a given thickness, inside a box.
	 *
	 * FOUR FILLED RECTANGLES, because the canvas has no outline primitive. The
	 * thickness is drawn INWARD from the box's edge, so the box is the outer
	 * extent and a caller that laid two boxes out so they do not overlap gets
	 * two borders that do not overlap either.
	 *
	 * WITH A BLACK EDGE ON BOTH SIDES OF IT, one pixel each, for the reason
	 * DrawOutlinedText gives: the design guarantees a world surface stays under
	 * 30% brightness, which says nothing about a few pixels seen against Demonic
	 * lava. This border is what tells a colour-blind player which rarity they
	 * are looking at, so it washing out is worse than a damage number washing
	 * out.
	 */
	void DrawBorder(const FBox2D& Around, float Thickness,
					const FLinearColor& Colour);

	/** The font every draw here uses. The engine's, so no asset is needed. */
	UFont* OverlayFont() const;

	/** Waiting to be drawn, oldest first. */
	TArray<FCataclysmDamageNumber> Numbers;

	/**
	 * Where each drop's name was drawn last frame, and which drop it was.
	 *
	 * TWO PARALLEL ARRAYS RATHER THAN ONE OF PAIRS, so that the judgement
	 * -- which rectangle a point falls in -- takes nothing but rectangles
	 * and can be tested without a world, an actor or a renderer.
	 * UCataclysmDropPickup::IndexOfNameUnderPoint is that function.
	 *
	 * WEAK POINTERS, because a drop is destroyed the moment it is picked
	 * up and these outlive that by up to a frame.
	 */
	TArray<FBox2D> DropNameRects;
	TArray<TWeakObjectPtr<ACataclysmDroppedItem>> DropsNamed;

	/** The floor objects' tags drawn this frame and the objects they name, index for index, as the drops' are. */
	TArray<FBox2D> ObjectNameRects;
	TArray<TWeakObjectPtr<ACataclysmFloorObject>> ObjectsNamed;

	/**
	 * The creature the panel is describing, which may be one the cursor has
	 * already left.
	 *
	 * WEAK, because a creature is destroyed on the tick after it dies and this
	 * deliberately outlives the cursor pointing at it. A raw pointer would
	 * outlive the creature as well, and the panel would then read health off
	 * freed memory for up to a second.
	 */
	TWeakObjectPtr<const ACataclysmEnemyCharacter> Described;

	/** The world's time in seconds when the cursor last pointed at it. */
	float DescribedAt = 0.0f;

	/**
	 * The creature the fight log last said the creature panel described or was hidden for, and which of the two
	 * (`UCataclysmCreaturePanel::LogsAChange`). Weak for the reason `Described` is.
	 */
	TWeakObjectPtr<const AActor> PanelLogged;
	bool bPanelLoggedHidden = false;

	/**
	 * The empire status bar's line as last written, the figures it was written from and its width at
	 * `UCataclysmEmpireStatusBar::BaseScale`. `DrawEmpireStatusBar` writes and measures the line again only when the
	 * figures differ (`FCataclysmEmpireStatusFacts::HasTheSameFiguresAs`); empty until a run is first bound.
	 */
	FString EmpireStatusLine;
	FCataclysmEmpireStatusFacts EmpireStatusFactsDrawn;
	float EmpireStatusWidthAtBase = 0.0f;

	/** The display's scale the empire line and the death-cost notice were last measured at: a new one measures again. */
	float EmpireStatusMeasuredAtHudScale = 0.0f;
	float DeathCostNoticeMeasuredAtHudScale = 0.0f;

	/** The size of every text `MeasureTextCentred` has measured. Issue #3032. */
	FCataclysmTextSizes TextSizes;

	/** The names, status words and damage numbers of a frame, for which the room is reserved once. Issue #3032. */
	FCataclysmTextStretch LongStretch;

	/** What `DrawStatusLines` says under each creature near the screen, as last asked for. Issue #3032. */
	FCataclysmStatusLines StatusLinesKept;

	/** `HudScaleDrawn`: set at the top of every `DrawHUD`. */
	float HudScale = 1.0f;

	/** A size in pixels at a display scale of 1, at this frame's scale. THE ONE HELPER every canvas size goes through. */
	float Px(float Size) const { return Size * HudScale; }

	/** The last player bar `DrawPlayerPool` drew and its words, and the health bar's, kept for `HealthBarDrawn`. */
	FBox2D PoolBarLast = FBox2D(ForceInit);
	TArray<FCataclysmPlacedText> PoolTextLast;
	FBox2D HealthBarLast = FBox2D(ForceInit);
	TArray<FCataclysmPlacedText> HealthTextLast;

	/**
	 * The death-cost notice as last laid out: its lines, the world's time the notice was posted at, and the widest
	 * line's width at `DeathCostNoticeScale`. `DrawDeathCostNotice` copies, splits and measures the notice again only
	 * when the posting differs, which is once a death and not sixty times a second -- the form `DrawEmpireStatusBar`
	 * keeps its line in. Empty until a notice is first drawn. Issue #41.
	 */
	TArray<FString> DeathCostNoticeLines;
	float DeathCostNoticeLinesPostedAt = -1.0f;
	float DeathCostNoticeWidestAtScale = 0.0f;

	//~ Layout, in pixels at an unscaled viewport.

public:
	/**
	 * The player's own bars, measured in from the bottom left corner.
	 *
	 * PUBLIC BECAUSE THE SKILL BAR HAS TO STAY CLEAR OF THEM.
	 * `Cataclysm.SkillBar.TheBarDoesNotRunIntoTheHealthAndManaBars` works out
	 * where these end and checks the bar starts further right. Writing the same
	 * two numbers into that test instead would make it pass while the bars moved.
	 */
	static constexpr float PlayerBarMarginPx = 28.0f;
	static constexpr float PlayerBarWidthPx = 280.0f;

private:
	static constexpr float PlayerBarHeightPx = 20.0f;

	/** Clear space between one of the player's bars and the next. */
	static constexpr float PlayerBarGapPx = 6.0f;

	/** A bar over a creature's head. */
	static constexpr float OverheadBarWidthPx = 74.0f;
	static constexpr float OverheadBarHeightPx = 7.0f;

	/** How thick the dark backing sticks out past the fill, on every side. */
	static constexpr float BarBackingInsetPx = 2.0f;

	// -- The skill bar's text ----------------------------------------------
	//
	// WHERE EACH PIECE OF TEXT ON AND AROUND THE BAR GOES, AND ITS SIZE, IS `UCataclysmSkillBar`'s, since 2026-12-16:
	// measured places rather than the pixel offsets that were here, which a line of text was taller than.

	/** The size of the skill pop-up's text. */
	static constexpr float SkillBarNameScale = 1.0f;

	/** The skill pop-up's padding inside its backing, the space between its lines, and how far above the box it sits. */
	static constexpr float SkillPopupPaddingPx = 6.0f;
	static constexpr float SkillPopupLineGapPx = 2.0f;
	static constexpr float SkillPopupGapAboveBoxPx = 30.0f;

	/**
	 * How much larger than a skill's key the words saying every skill is locked are drawn. Issue #1810. Where they go
	 * is `UCataclysmSkillBar::StackAbove`.
	 *
	 * BIGGER THAN THE NAMES UNDER THE BOXES, because this is read by a player who
	 * is not looking at the bar. It is the only line of text this display draws
	 * that is about the player's own state rather than about a thing in the
	 * world.
	 */
	static constexpr float SkillBarLockedNoticeScale = 1.4f;

	/** The next-use line's size, stacked above the locked notice. Issue #1833, phase 2. */
	static constexpr float SkillBarNextUseScale = 1.1f;

	/**
	 * The death-cost notice: its text size, how far down the screen its first line sits as a share of the height,
	 * how much of the width it may fill before it is shrunk, and the space between its two lines. Issue #41,
	 * 2026-11-02. Judgements of the session that built it, for play to settle.
	 */
	static constexpr float DeathCostNoticeScale = 1.0f;
	static constexpr float DeathCostNoticeTopShare = 0.3f;
	static constexpr float DeathCostNoticeWidthShare = 0.9f;
	static constexpr float DeathCostNoticeLineGapPx = 4.0f;

	/** The skill pool's notice: its text size, how far down the screen its top sits, and the widest it may be. #837. */
	static constexpr float SkillPoolNoticeScale = 1.0f;
	static constexpr float SkillPoolNoticeTopShare = 0.22f;
	static constexpr float SkillPoolNoticeWidthShare = 0.9f;

	/** The corrupted double's warning: the same three figures, a little under the skill pool's notice. Issue #2693. */
	static constexpr float DoubleWarningScale = 1.0f;
	static constexpr float DoubleWarningTopShare = 0.26f;
	static constexpr float DoubleWarningWidthShare = 0.9f;

	/** A Timed dungeon's clock: its text size and how far down the screen it sits, above every notice. */
	static constexpr float TimedClockScale = 1.6f;
	static constexpr float TimedClockTopShare = 0.12f;

	/** The text size of the line under it. */
	static constexpr float TimedLootLineScale = 0.9f;

	/**
	 * The line asking for a key while a resumed walk is held: its text size and how far down the screen it sits, below
	 * the death cost's first line. Issue #2970. Judgements, for play to settle.
	 */
	static constexpr float ResumeHoldLineScale = 1.5f;
	static constexpr float ResumeHoldLineTopShare = 0.45f;

public:
	/**
	 * What every piece of text this draws is scaled by, on top of its own size.
	 *
	 * A BASE SIZE RATHER THAN A SIZE PER CALLER. It multiplies the floating
	 * damage numbers and the player's own health and mana figures together,
	 * because the project owner's complaint after playing was that the font is
	 * "too small in general" rather than about one of them. Issue #668.
	 *
	 * PUBLIC SO A TEST CAN READ IT. Nothing here can be judged by drawing: the
	 * automation tests run with -nullrhi and AHUD::PostRender checks
	 * FApp::CanEverRender() before calling DrawHUD, so every test in
	 * CataclysmCombatOverlayTests.cpp is a static function over plain numbers.
	 *
	 * IT IS A PLACEHOLDER AND ONLY PLAY SETTLES IT, the same as the bar sizes
	 * above. Two figures have now been measured against a real fight and reported
	 * as too small: 1.0, and then 1.6 against the engine's medium font.
	 *
	 * THE FONT CHANGED UNDERNEATH IT AT THE SAME TIME. `OverlayFont` now asks for
	 * the engine's large face rather than its medium one, so this multiplies a
	 * bigger starting size than the 1.6 did. Issue #671.
	 */
	static constexpr float TextScale = 1.8f;
};
