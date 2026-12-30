// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "AbilitySystem/CataclysmGameplayAbility.h"
#include "AbilitySystem/CataclysmStatPipeline.h"
#include "InputCoreTypes.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "CataclysmSkillBar.generated.h"

/**
 * What one box of the skill bar shows.
 *
 * READ FROM THE CHARACTER, NOT AUTHORED. Every field here is answered by the
 * ability system: which ability is granted into the slot, what it costs, whether
 * it is waiting to be used again. Nothing about a slot is configured anywhere.
 */
USTRUCT(BlueprintType)
struct CATACLYSM_API FCataclysmSkillBarSlot
{
	GENERATED_BODY()

	/** Which of the player's slots this box is. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Interface")
	ECataclysmAbilitySlot Slot = ECataclysmAbilitySlot::None;

	/**
	 * What to write in the box.
	 *
	 * The granted skill's own name when it has one, and the slot's name when it
	 * does not -- a box reading "Special" is more use than an empty box, because
	 * it says the slot exists and is empty rather than leaving the player to
	 * wonder whether the bar is broken.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Interface")
	FString Name;

	/**
	 * The granted skill's written description, from its row's `SkillDescription`, for the pop-up shown while the cursor
	 * is over the box. Empty for a box with no skill. Issue #1193.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Interface")
	FString Description;

	/**
	 * The skill's tags in words, "Tags: Demonic, Heavy, Melee" (`FCataclysmTagWords`), the pop-up's last line: the tags it
	 * has now, with what worn gear changes. Empty for a box with no skill. The owner, 2026-12-27.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Interface")
	FString TagsLine;

	/**
	 * The ailments the skill lays by its own sentence, with the chance and the strength this character lays them at now
	 * (`UCataclysmSkillBar::AilmentLineFor`), for the pop-up. Empty for a skill that lays none. The owner, 2026-12-28.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Interface")
	FString AilmentText;

	/**
	 * The key that fires it, short enough to fit in the box.
	 *
	 * READ FROM THE KEYS ACTUALLY BOUND rather than written down here, and that
	 * is not fussiness. The Support slot is on **W** under mouse movement and on
	 * **1** under keyboard movement, because keyboard movement needs W for
	 * walking forward -- `tools/generate_input_assets.py` says so where it builds
	 * the two mapping contexts. A label written into the interface would be wrong
	 * for half of the players.
	 *
	 * Empty when nothing is bound, or when there is no local player to ask.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Interface")
	FString Key;

	/**
	 * Where the skill's picture lies (`FCataclysmSkillPictures`), or empty for a skill without one, whose box looks as every
	 * box did before there were pictures. A slot converted into a skill gadget or a skill trap keeps its skill's. The
	 * display empties it while the picture is still loading. 2026-12-24.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Interface")
	FString PicturePath;

	/** Whether an ability is granted into this slot at all. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Interface")
	bool bFilled = false;

	/** Seconds until it can be used again. Zero when it is ready. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Interface")
	float CooldownRemaining = 0.0f;

	/**
	 * How long the wait was in total, so the sweep across the box can show how
	 * much of it is done rather than only how much is left.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Interface")
	float CooldownDuration = 0.0f;

	/**
	 * Uses held now and the most it can hold. Issue #1833, skill charges. A
	 * skill with a second charge can be used while its cooldown runs, so the
	 * sweep alone would tell the player a usable skill was waiting.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Interface")
	int32 Charges = 1;

	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Interface")
	int32 MaxCharges = 1;

	/**
	 * The wisps a Soul Snare holds now and the most it may hold, for a skill whose rows bank them (DTH-WND-P-7): the
	 * count the ruling of 2026-12-13 requires beside the skill's icon. `BankedMost` is nought for every other skill, and
	 * then nothing is drawn.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Interface")
	int32 Banked = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Interface")
	int32 BankedMost = 0;

	/** Mana one use costs this character, at their level. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Interface")
	float ManaCost = 0.0f;

	/**
	 * Whether that cost is paid from health rather than mana (`UCataclysmGameplayAbility::CostPool`), so the pop-up names
	 * the right pool. Issue #2801.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Interface")
	bool bCostPaidFromHealth = false;

	/**
	 * The share of current health a use takes instead of mana, or 0 (`ManaCostPaidAsHealthPercent`). Issue #2801.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Interface")
	float HealthCostPercent = 0.0f;

	/**
	 * How long a use puts the skill on cooldown, after this character's reductions, or 0 for none: the length
	 * `UCataclysmGameplayAbility::ApplyCooldown` works out, without a next-spell charge, which has its own line. Not
	 * `CooldownDuration` above, which is the wait running now and 0 when the skill is ready. Issue #2801.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Interface")
	float CooldownLength = 0.0f;

	/**
	 * Seconds one use of a skill with no cooldown takes now, after this character's attack speed, or 0: a Heavy since
	 * 2026-12-16, whose use time is its wait ("No cooldown, slower swing (Recommended)"). Shown where a cooldown would
	 * be. Set by the skill bar (`UCataclysmSkillBar::Read`) and by the skill assignment screen
	 * (`UCataclysmSkillAssignmentWidget::CostLineFor`), both through `UCataclysmSkillBar::UseTimeSecondsFor`.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Interface")
	float UseTimeSeconds = 0.0f;

	/**
	 * What one thing the skill makes reserves of the pool now, at its level and after the character's reductions
	 * (`UCataclysmSummonSkill::FervourReserveOfOne`), or 0 for a skill that makes nothing that reserves. Issue #2802.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Interface")
	float ReserveEach = 0.0f;

	/** What that thing is called in the pop-up: "thrall" for a skill that takes creatures, else its minion's type. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Interface")
	FString ReserveNoun;

	/**
	 * Maximum mana (health, under Water to Blood) a toggled aura holds while it is on, at its level and after the
	 * character's reductions (`UCataclysmGameplayAbility::ManaReservationFor`), or 0 for any other skill. Ruled
	 * 2026-11-27 under the owner's choice "Reserve, don't drain". The box is greyed out, as an unaffordable one is,
	 * while the aura is off and does not fit.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Interface")
	float AuraReserves = 0.0f;

	/**
	 * Whether this box's skill is an aura, or a buff held as one, that is ON. Its box then has a border and a glow
	 * (`UCataclysmSkillBar::AuraBorderFor`). The owner, 2026-12-24: "Aura should have a border or something that shows when
	 * they're active as well." Of the skill and not of the key, so it goes with the skill to another key. False for every
	 * other skill, a buff that runs for its time included.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Interface")
	bool bAuraOn = false;

	/** The colour of that border: `UCataclysmSkillBar::AuraBorderColour` of the skill's damage type. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Interface")
	FLinearColor AuraColour = FLinearColor::White;

	/**
	 * Whether a press of this box places a gadget, so the gadget rule applies (V5g, 2026-11-25): a skill gadget's slot,
	 * or a War deployable whose set holds a gadget. The pop-up then says the rule (`UCataclysmSkillBar::GadgetPressRule`).
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Interface")
	bool bPressPlacesAGadget = false;

	/**
	 * The skill's level, or 0 for a box whose skill does not level: an empty box, or a skill that is not the player's.
	 * The bar has no box for the basic attack (`SlotsShown`), which does not level. Issue #2764: the box shows its level
	 * in its corner, with a thin bar of the experience into it along its foot.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Interface")
	int32 SkillLevel = 0;

	/** How full the skill's level bar is, from 0 to 1 (`UCataclysmSkillLevels::FractionFor`). Issue #2764. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Interface")
	float SkillLevelFraction = 0.0f;

	/** The skill's level in words for the pop-up, "Level 3: 45.2%" (`UCataclysmSkillLevels::TextFor`). Issue #2764. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Interface")
	FString SkillLevelText;

	/**
	 * Whether the character has the mana for it.
	 *
	 * THIS IS THE ONE THAT ALREADY COST SOMEBODY AN EVENING. Issue #653 was
	 * reported as "sometimes all of my abilities just become disabled", and what
	 * was happening was an empty mana pool with nothing on screen saying so. The
	 * mana bar was added for that. A skill bar that did not also show which
	 * skills are unaffordable would put the player back to guessing which of
	 * their six is the one they cannot pay for.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Interface")
	bool bAffordable = true;

	/** Fervour one use costs this character. Issue #1478: 50 for the Ultimate. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Interface")
	float FervourCost = 0.0f;

	/**
	 * How much of that Fervour is missing and would be paid for with health by a use now, in Fervour: Sanguine Ledger, the
	 * Masochist tree edit of 2026-12-21 (`UCataclysmGameplayAbility::FervourShortfallPaidFromHealth`). Above nought the
	 * box is not short of Fervour, and the pop-up's cost line says what it takes instead.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Interface")
	float FervourPaidFromHealth = 0.0f;

	/**
	 * Whether the character holds less Fervour than one use costs, and may not
	 * pay for the rest with health (`FervourPaidFromHealth`). Issue #1478.
	 *
	 * A SECOND REASON FOR `bAffordable` TO BE FALSE, KEPT APART SO IT CAN BE
	 * NAMED. A War character has no Fervour bar on screen at all, because
	 * nothing fills it yet, so a grey Ultimate box with no words would leave
	 * the player guessing at a mana pool that is full.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Interface")
	bool bShortOfFervour = false;

	/**
	 * Whether a lock is refusing this skill right now.
	 *
	 * THE SECOND REASON A BOX CANNOT BE USED, and it is the one the player had no
	 * way of learning. Issue #1810. `UCataclysmSkillTemplate::CanActivateAbility`
	 * refuses every slot but the basic attack while `UCataclysmSkillSlots::
	 * LockedStat` is above zero, and returns before the engine's own checks on
	 * purpose so the player is not told the wrong reason. Nothing put the right
	 * one in its place, so the outcome was a key that did nothing.
	 *
	 * READ PER BOX AND NOT ONCE FOR THE BAR, which is the difference between this
	 * and `bAffordable` above. Mana is one number for the character, so every box
	 * asks the same question; a lock is scoped by the asking skill's own tags, so
	 * an enchantment that locks only the Movement slot and a dungeon rule that
	 * locks everything have to look different. `UCataclysmSkillBar::Read` passes
	 * each skill's `SkillTags`, the same container the refusal passes.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Interface")
	bool bLocked = false;

	/**
	 * Whether this slot is converted into a skill gadget. Ruled 2026-10-16 (S14): the box then reads
	 * `UCataclysmSkillBar::SkillGadgetName` and its sweep is the gadget's clock, not the player's cooldown, which
	 * never runs because the player no longer casts the skill. Placing costs nothing, so the box is never drawn as
	 * unaffordable. A lock still greys it, because the lock refuses the gadget's cast.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Interface")
	bool bIsASkillGadget = false;

	/** Whether that gadget can never cast the skill the slot holds: a shapeless one, or one no row may cast (S10). */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Interface")
	bool bSkillGadgetCastsNothing = false;

	/**
	 * Whether this slot is converted into a skill trap. Ruled 2026-10-19 (M7, T12): the box then reads
	 * `UCataclysmSkillBar::SkillTrapName`, and its sweep is THE PLAYER'S OWN COOLDOWN, which the press starts (T5), so
	 * it is read as any box's; its cost and its lock are read as any box's too, because the press pays and is refused
	 * as the skill is. A slot converted both ways is a trap's (T17).
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Interface")
	bool bIsASkillTrap = false;

	/** Whether that trap can never cast the skill the slot holds, so it is placed and never triggers (T8). */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Interface")
	bool bSkillTrapCastsNothing = false;

	/**
	 * The player's skill traps standing, across every converted slot. No most: issue #2787 removed T6's cap of five,
	 * and the class resource's reserve is the only limit.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Interface")
	int32 SkillTrapsStanding = 0;
};

/**
 * MEASURES A PIECE OF TEXT: its width and height in pixels when drawn at a relative scale. The heads-up display passes
 * `ACataclysmHUD::MeasureTextCentred`, which measures the font it draws with; a headless test passes the same font
 * measured without a canvas. Every placement below is worked out from what this answers and from nothing guessed.
 */
using FCataclysmMeasureText = TFunctionRef<FVector2D(const FString& Text, float Scale)>;

/** How a placed piece of text sits across the place it is given. */
enum class ECataclysmTextAlign : uint8
{
	Left,
	Centre,
	Right,
};

/** A piece of text placed on the screen: what it says, its top left corner, its measured size, and its scale. */
struct CATACLYSM_API FCataclysmPlacedText
{
	FString Text;
	FVector2D TopLeft = FVector2D::ZeroVector;
	FVector2D Size = FVector2D::ZeroVector;
	float Scale = 0.0f;

	/** Whether there is anything to draw. */
	bool IsShown() const { return !Text.IsEmpty(); }

	/** The rectangle the text fills. */
	FBox2D Box() const { return FBox2D(TopLeft, TopLeft + Size); }
};

/**
 * THE TEXT ON AND UNDER ONE SKILL BOX, each piece in a place of its own (2026-12-16): the key along the top, the
 * seconds left in the middle, the skill's level in the bottom left corner, the uses held in the bottom right, and the
 * skill's name in up to two lines under the box.
 */
struct CATACLYSM_API FCataclysmSkillBoxText
{
	FCataclysmPlacedText Key;
	FCataclysmPlacedText Wait;
	FCataclysmPlacedText Level;
	FCataclysmPlacedText Uses;
	TArray<FCataclysmPlacedText> Name;
};

/** One strip of the border or the glow of an aura's box, and how strong it is drawn. See `UCataclysmSkillBar::AuraBorderFor`. */
struct CATACLYSM_API FCataclysmBoxGlowPart
{
	FBox2D Where = FBox2D(ForceInit);
	float Strength = 0.0f;
};

/**
 * THE SMALL LOCK ON A LOCKED SKILL'S PICTURE, as rectangles, because the canvas draws those without a picture of its own:
 * its bow, its body, and the dark hole in it.
 */
struct CATACLYSM_API FCataclysmSkillBoxLock
{
	TArray<FBox2D, TInlineAllocator<4>> Iron;
	FBox2D Hole = FBox2D(ForceInit);
};

/** The text on one potion box: its key small in the top left corner, the drinks it holds larger below. */
struct CATACLYSM_API FCataclysmPotionBoxText
{
	FCataclysmPlacedText Key;
	FCataclysmPlacedText Drinks;
};

/**
 * The player's skill bar: which abilities are in which slots, and whether each
 * one can be used right now.
 *
 * WHY THIS IS A SEPARATE CLASS FROM THE THING THAT DRAWS IT. `ACataclysmHUD`
 * draws with the canvas, and `DrawHUD` never runs under test: the automation
 * command passes `-nullrhi`, so there is no canvas at all. Every decision that
 * leads up to the drawing therefore lives here, as functions a headless test can
 * call. `UCataclysmCombatOverlay` next door is split the same way and says the
 * same thing; this is the skill bar's half of that arrangement.
 *
 * WHAT WAS MISSING BEFORE IT. The heads-up display drew health, mana and energy
 * shield and nothing else. Six abilities were granted by the equipped weapon,
 * each with a cooldown and a mana cost, and **nothing on screen said which of
 * them could be used**. Issue #49 lists "active skill slots with cooldown
 * indicators" as part of the heads-up display; this is that part.
 */
UCLASS()
class CATACLYSM_API UCataclysmSkillBar : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	// ----------------------------------------------------------------------
	// Which slots the bar shows
	// ----------------------------------------------------------------------

	/**
	 * The slots that get a box, in the order they are drawn.
	 *
	 * SIX OF THE SEVEN, AND THE BASIC ATTACK IS THE ONE LEFT OUT. It has no key,
	 * because the design makes it automatic -- "There is no button to press and
	 * no rotation to perform" -- and it has no cooldown, because attack speed
	 * sets its rate instead. `UCataclysmSkillSlots::CooldownTag` returns an
	 * invalid tag for it and says the same. A box for it would show a skill the
	 * player cannot press and a wait that never happens.
	 *
	 * THE ORDER IS THE DESIGN DOCUMENT'S ORDER, which is also the order the keys
	 * sit in on a keyboard: Heavy on the right mouse button, then Special,
	 * Support, Aura and Ultimate across the row, then Movement.
	 */
	static TArray<ECataclysmAbilitySlot> SlotsShown();

	// ----------------------------------------------------------------------
	// Where the boxes go
	// ----------------------------------------------------------------------

	/** How wide and tall one box is, in pixels. */
	static constexpr float BoxSizePx = 56.0f;

	/** How much space between two boxes, in pixels. */
	static constexpr float BoxGapPx = 8.0f;

	/**
	 * How far the bottom of the bar sits above the bottom of the screen.
	 *
	 * 44 AND NOT 26, SINCE 2026-12-16: the skill's name is drawn in up to two lines under its box, and at 26 one line
	 * of it already ran off the bottom of a 1080 pixel screen. `Cataclysm.SkillBar.NothingOnTheBarIsDrawnOffTheScreen`
	 * measures the two lines against it.
	 */
	static constexpr float BottomMarginPx = 44.0f;

	/**
	 * The narrowest viewport the layout is checked against.
	 *
	 * NOT A LIMIT THE CODE ENFORCES. It is the width the test uses when it
	 * checks that the bar does not run into the health and mana bars in the
	 * bottom left corner, and it is here so that number lives beside the layout
	 * it constrains rather than only inside a test.
	 */
	static constexpr float NarrowestCheckedViewportPx = 1024.0f;

	/**
	 * The top left corner of one box.
	 *
	 * THE BAR IS CENTRED ALONG THE BOTTOM, which is where every game in this
	 * genre puts it and, more usefully, is the one part of the screen the
	 * existing heads-up display does not already use: the health, mana and
	 * energy shield bars stack upward from the bottom LEFT corner.
	 *
	 * @param Index          which box, counted from 0
	 * @param Count          how many boxes there are altogether
	 * @param ViewportWidth  how wide the screen is, in pixels
	 * @param ViewportHeight how tall
	 * @param Scale          how much larger than designed the bar is drawn: see `ScaleFor`
	 */
	static FVector2D BoxOriginFor(int32 Index, int32 Count,
								  float ViewportWidth, float ViewportHeight, float Scale = 1.0f);

	/** How wide the whole bar is, in pixels, for a given number of boxes, at `Scale`. */
	static float BarWidthFor(int32 Count, float Scale = 1.0f);

	/**
	 * HOW MUCH LARGER THAN DESIGNED THE BAR IS DRAWN ON A SCREEN OF THIS SIZE: the heads-up display's scale,
	 * `UCataclysmHudScale::For`, which is the screen's shorter side over 1080 times the player's Interface size. Every
	 * size on the bar -- a box, the gap, the margin below, the text -- is multiplied by it, and the drawing and the click
	 * on a box (`ACataclysmPlayerController::SkillBoxKeyAt`) both ask it, so they always agree on where a box is. It
	 * returned 1 on every screen until the heads-up display scaling's second slice (the coordinating session,
	 * 2026-12-16).
	 */
	static float ScaleFor(float ViewportWidth, float ViewportHeight);

	// ----------------------------------------------------------------------
	// The pop-up over a box. Issue #1193.
	// ----------------------------------------------------------------------

	/**
	 * Which box a point on the screen lies in, or `INDEX_NONE`.
	 *
	 * HALF-OPEN: a box's left and top edges are inside it and its right and bottom edges are not, so a point on the line
	 * between two touching boxes would belong to exactly one. The boxes have a gap between them, so a point on a right
	 * edge lies in no box.
	 */
	static int32 BoxUnder(const FVector2D& Point, int32 Count, float ViewportWidth, float ViewportHeight,
						  float Scale = 1.0f);

	/**
	 * The key of the box a point lies in, `BasicAttack` included, or `None` for a point in no box. Issue #837 slice 2,
	 * the owner's Q3 of 2026-11-24: a click on a skill box opens the skill screen with that key selected, as Diablo II
	 * and Last Epoch open their choice from the bar. `BoxUnder` decides which box.
	 */
	static ECataclysmAbilitySlot KeyUnder(const TArray<FCataclysmSkillBarSlot>& Slots, const FVector2D& Point,
										  float ViewportWidth, float ViewportHeight, float Scale = 1.0f);

	/**
	 * The line drawn beside the bar naming the key that opens the skill screen. Issue #837 slice 2 (the owner's Q3):
	 * the plan found no on-screen text naming K, and the owner's logs held no skill chosen in five days. K is the key
	 * `tools/generate_input_assets.py` binds to `IA_ToggleSkillAssignment`, which a Python check holds this to.
	 */
	static const TCHAR* OpenScreenHint;

	/** How many characters a pop-up line holds before it wraps. Issue #1193, ruled 2026-11-01: a fixed width. */
	static constexpr int32 PopupWrapChars = 48;

	/**
	 * The pop-up's lines: the box's name, then its description, then its tags, both wrapped at `PopupWrapChars`. Issue
	 * #1193; the tags are the owner's request of 2026-12-27.
	 *
	 * THE WRAPPING RULE: words are kept whole and separated by single spaces; a line takes the next word while the line
	 * with it is no longer than `PopupWrapChars`; a word longer than that is put on a line of its own, unbroken. A box
	 * with no description shows its name alone, and a box with no name shows nothing.
	 */
	static TArray<FString> PopupLinesFor(const FCataclysmSkillBarSlot& Slot);

	// ----------------------------------------------------------------------
	// What a box says
	// ----------------------------------------------------------------------

	/**
	 * How much of the wait is still to go, from 1 at the moment it starts to 0
	 * when it is over.
	 *
	 * DRAWN AS A DARK SWEEP OVER THE BOX, so the box uncovers itself as the wait
	 * runs down. A duration of zero or less answers 0, because a wait with no
	 * length is a wait that is over.
	 */
	static float CooldownFractionFor(float Remaining, float Duration);

	/**
	 * The wait written as a number, or nothing at all when there is no wait.
	 *
	 * ONE DECIMAL BELOW A HUNDRED SECONDS AND WHOLE SECONDS, ROUNDED UP, ABOVE IT.
	 * A whole number spends its last second reading "1" and then jumps to nothing,
	 * so the player cannot tell a wait that is nearly done from one that has just
	 * under a second to go. The bound was ten seconds until issue #3011: a 14.2 s
	 * wait then read "15", and a cooldown shortened by an enchantment looked
	 * unchanged. "99.9" is four characters, the most the box holds.
	 */
	static FString CooldownTextFor(float Remaining);

	/**
	 * The uses held, written for the corner of the box, or nothing for a skill
	 * that can hold only one. Issue #1833, skill charges. "x2" rather than
	 * "2/3", because the held count is what decides whether pressing the key
	 * does anything, and the box is small.
	 */
	static FString ChargesTextFor(int32 Held, int32 Maximum);

	/** The count of wisps held beside a slot's icon, "3/6", or nothing for a slot that banks none (`Most` nought). */
	static FString BankedTextFor(int32 Held, int32 Most);

	/**
	 * Whether this character can pay this cost from `Pool`, by the rule the cast
	 * itself uses. Issue #1910.
	 *
	 * `Pool` IS `UCataclysmGameplayAbility::CostPool`, asked once for the whole
	 * bar: health for a character whose mana pool became health, mana for
	 * everyone else. Comparing raw mana drew every skill with a cost as
	 * unaffordable for a Masochist holding Water to Blood, who has no mana and
	 * casts from health.
	 *
	 * `UCataclysmGameplayAbility::PoolCovers` DECIDES IT, so equal is enough for
	 * mana, and health has its two limits, exactly as `CheckCost` asks.
	 * A bar that greyed out a skill the character could actually cast would be
	 * worse than no bar.
	 *
	 * A COST OF NOTHING IS ALWAYS PAYABLE, as `CheckCost` returns early for it.
	 *
	 * AND SO IS ANY COST WHILE THERE IS NO POOL TO READ. For some frames after a
	 * pawn appears it has no ability system, or one without the attribute set
	 * holding the pool, and a pool that cannot be read reads as zero. Greying
	 * out every skill for those frames would look like the fault issue #653 was
	 * reported as.
	 */
	static bool CanAfford(const UAbilitySystemComponent* AbilitySystem,
						  const FGameplayAttribute& Pool, float ManaCost);

	/**
	 * Whether a skill that answered this lock value is refused.
	 *
	 * ABOVE ZERO, WHICH IS THE WHOLE TEST, and it is deliberately the same
	 * comparison `UCataclysmSkillTemplate::CanActivateAbility` makes rather than
	 * a second opinion about it. A bar that decided this differently from the
	 * refusal would tell the player something the game does not do.
	 */
	static bool IsLocked(float LockValue);

	/**
	 * Whether to say in words that every skill is locked.
	 *
	 * ONLY WHEN EVERY BOX HOLDING A SKILL IS LOCKED, never when some are. Issue
	 * #1810. A single-slot lock is the bar's business: `game/Data/
	 * EnchantmentEffects.csv` holds two rows that lock one slot under a condition
	 * the player sets off themselves, and a line of text across the screen for
	 * one greyed box would be noise. The case this exists for is the dungeon rule
	 * `Celestial_Edict_of_Silence`, which locks every slot for fifteen seconds on
	 * a clock the player does not control, and which reads as the game having
	 * stopped working rather than as a rule doing what its row says.
	 *
	 * AN EMPTY BOX IS NOT A LOCKED ONE AND IS NOT COUNTED EITHER. It holds no
	 * skill, so there is nothing to refuse; counting it as unlocked would silence
	 * this for any character with a slot spare, and counting it as locked would
	 * say every skill is locked to a character who has none. So the question is
	 * asked of the boxes that hold a skill, and answered false when there are
	 * none.
	 */
	static bool EverySkillIsLocked(const TArray<FCataclysmSkillBarSlot>& Slots);

	/**
	 * The words shown while that is true.
	 *
	 * IT MUST NOT SAY THE PLAYER CANNOT ACT, because that is false and the design
	 * says so. `UCataclysmSkillTemplate::CanActivateAbility` exempts the basic
	 * attack slot unconditionally, and `Celestial_Edict_of_Silence`'s row is
	 * "Only basic attacks function during this period". A player told they can do
	 * nothing would stop trying the one thing that still works.
	 *
	 * AND IT SAYS NO DURATION. The lock is a stat value, not a time:
	 * `UCataclysmAbilitySystemComponent::StatForSkill` answers how much, not how
	 * long, so a countdown here would be invented rather than read.
	 */
	static FString LockedNotice();

	/**
	 * The words over a box whose skill the character cannot pay Fervour for,
	 * such as "Ultimate needs 50 Fervour", or empty. Issue #1478, worded as
	 * ruled on 2026-09-27.
	 */
	static FString FervourTextFor(const FCataclysmSkillBarSlot& Slot);

	/**
	 * What a press of the box's skill costs, for its pop-up: "Costs 30 Fervour and 14 mana. 20 s cooldown." Empty for
	 * an empty box. A skill gadget's placing costs nothing, so its line is what each gadget reserves and the gadget rule
	 * (V5g, ruled G6); a War deployable placing a gadget says the rule after its costs. Issue #2801: the owner, 2026-11-21, of Subjugate's
	 * cost, "that's all the description tells you". Read from the box's own figures, which are the press checks'
	 * (`FervourCostFor`, `ManaCostFor`, `CooldownAfterReduction`) after the character's reductions, so the words cannot
	 * disagree with a refusal. Whole Fervour and mana are rounded up, as `FervourTextFor` does; seconds to one decimal,
	 * a whole number without it. More than one charge is named.
	 */
	static FString CostLineFor(const FCataclysmSkillBarSlot& Slot);

	/**
	 * What `Skill` lays by its own sentence when the character `Abilities` belongs to uses it: "Void Splinter: 145% chance,
	 * 1.45x strength" for a certain one with 45% chance from gear, "Bleed: 75% chance" for a 30% one, several parted by a
	 * semicolon; empty for none. THE SUM AND THE STRENGTH ARE `UCataclysmAilments::StatedApplication`'S, which is what lays
	 * it, asked with the skill's tags and no enemy in hand, so a row that asks about the enemy is not in it. One function
	 * for the skill bar and the skill assignment screen, as the cost line is.
	 */
	static FString AilmentLineFor(const class UCataclysmSkillTemplate& Skill, const class UAbilitySystemComponent* Abilities);

	/**
	 * How long a use puts `Ability` on cooldown for the character `Abilities` belongs to, or 0 for none: the base after the
	 * character's rows and reductions, and none for a buff a row holds as an aura (`ReservesAsAnAura`), which starts none.
	 * One function for the skill bar and the skill assignment screen, as `UseTimeSecondsFor` is, and like it answers for a
	 * skill object nobody holds.
	 */
	static float CooldownLengthFor(const class UCataclysmGameplayAbility& Ability,
								   const class UAbilitySystemComponent* Abilities);

	/**
	 * What `Ability` holds reserved while it is on, or 0: a toggled aura's, and that of a buff a row holds as an aura. The
	 * skill bar's and the skill assignment screen's one figure.
	 */
	static float AuraReserveFor(const class UCataclysmGameplayAbility& Ability,
								const class UAbilitySystemComponent* Abilities);

	/**
	 * Seconds one use of `Ability` takes now, for a cost line, or 0. A skill with a cooldown after the character's
	 * reductions (`CooldownLength` above 0) shows that instead, and the basic attack, an aura and a buff held as one show neither. Otherwise
	 * the holder's swing with the skill's tags times its Use Time, as `UCataclysmSkillTemplate::SecondsOfTheWholeSwing`
	 * times a use: a Heavy since 2026-12-16. One function, so the skill bar and the skill assignment screen cannot state
	 * different figures for one skill.
	 */
	static float UseTimeSecondsFor(const class UCataclysmGameplayAbility& Ability,
								   const class UAbilitySystemComponent* Abilities, float CooldownLength);

	/**
	 * THE GADGET RULE IN THE GAME'S OWN WORDS, said once where the game describes a gadget press (V5g, ruled G6): "Press
	 * again to place another while you can pay for it and your Fervour can hold it; otherwise every gadget moves to where
	 * you aim, at no cost." The cost and "at no cost" since G3 was revised after window war2-w1.
	 */
	static const TCHAR* const GadgetPressRule;

	/** What one thing `Skill` makes is called in a cost line: "thrall" for a skill that takes creatures, else its minion's
	 *  type in lower case, else "minion". Issue #2802; shared with the skill-assignment tooltip (#2804). */
	static FString ReserveNounFor(const class UCataclysmSummonSkill& Skill);

	/**
	 * Say in `Box` what each thing `Making` makes reserves, what it is called, and whether a press places a gadget, for the
	 * cost line. Nothing for a skill that makes nothing. ONE FUNCTION FOR THE SKILL BAR AND THE SKILL SCREEN since 2026-12-23:
	 * the screen had its own and named no reservation for War's machines.
	 *
	 * @param For  for whom, or null for the skill's own holder. The screen's skill has none.
	 */
	static void StateWhatEachReserves(FCataclysmSkillBarSlot& Box, const class UCataclysmGameplayAbility* Making,
									  const AActor* For = nullptr);

	/** What a box converted into a skill gadget reads, "Gadget". Ruled 2026-10-16 (S14). */
	static FString SkillGadgetName();

	/**
	 * The words over a box converted into a skill gadget that can never cast its slot's skill, "Gadget casts
	 * nothing", or empty. Ruled 2026-10-16 (S10). THE BAR HAS NO TOOLTIP: nowhere in it describes a skill to the
	 * player, so the words go over the box, where the Fervour line goes, which a gadget box never shows.
	 */
	static FString SkillGadgetTextFor(const FCataclysmSkillBarSlot& Slot);

	/** What a box converted into a skill trap reads, "Trap". Ruled 2026-10-19 (M7). */
	static FString SkillTrapName();

	/**
	 * The words over a box converted into a skill trap, or empty for any other box: "Trap casts nothing" when its trap
	 * can never cast the slot's skill (T8), and otherwise the traps standing, "Traps 2" (M7; no most since #2787). Drawn where
	 * the Fervour line goes, above it when that line is drawn too, because a trap's press may be short of Fervour.
	 */
	static FString SkillTrapTextFor(const FCataclysmSkillBarSlot& Slot);

	/**
	 * The line above the bar for the basic attack's gadget, or empty while the basic attack is not converted. Ruled
	 * 2026-10-16 (skill gadgets stack 2, item 6): THE BAR DRAWS NO BOX FOR THE BASIC ATTACK (`SlotsShown`), and a
	 * seventh box would change its width, so the gadget is one entry of the line above it. "Basic gadget 0.4s", its
	 * seconds to the next cast written as a box writes its wait (`CooldownTextFor`); "Basic gadget ready" when it may
	 * cast now; "Basic gadget: click an enemy to place" while none stands; and "Basic gadget casts nothing" when the
	 * held weapon's basic attack can never be cast by it, a Shield's, or the player never swings (S10).
	 */
	static FString BasicGadgetTextFor(bool bConverted, bool bCastsNothing, bool bPlaced, float RemainingSeconds);

	/** `BasicGadgetTextFor`, read off a player as `Read` reads the boxes. Empty for anything but a converted player. */
	static FString BasicGadgetTextOf(const AActor* Player);

	/**
	 * The line above the bar for the basic attack's TRAP, or empty while the basic attack is not converted into one.
	 * Ruled 2026-10-21 (traps layer 2, L2: "swept on the box"), the basic gadget's line made over for a trap, because the
	 * bar draws no box for the basic attack: "Basic trap 0.4s, traps 1", the seconds until the next click may place one
	 * written as a box writes its wait (`CooldownTextFor`), which is the sweep; "Basic trap ready, traps 1" when it
	 * may; and "Basic trap casts nothing" when the held weapon's basic attack can never be cast by a trap, or the player
	 * never swings and so never places one (T8). The traps are every slot's, as a box counts them, with no most (#2787).
	 */
	static FString BasicTrapTextFor(bool bConverted, bool bCastsNothing, float RemainingSeconds, int32 TrapsStanding);

	/** `BasicTrapTextFor`, read off a player. Empty for anything but a player whose basic attack is a trap's. */
	static FString BasicTrapTextOf(const AActor* Player);

	/**
	 * The line above the bar naming the next-use charges held, or empty when
	 * none are. Issue #1833, phase 2: the owner's rule that every system ships
	 * with a basic interface, so a held charge can be seen in play.
	 *
	 * ONE ENTRY PER KIND, with what the held charges are worth together and,
	 * when more than one is held, how many: "Next skill +60%   Next attack
	 * +40% (2)". Whole percentages, because an enchantment rolls anywhere in
	 * its range and a decimal would be noise on a line read mid-fight.
	 *
	 * PURE, so a test can read the exact words the HUD draws.
	 */
	//
	// AND, SINCE ISSUE #1833'S TIMED GRANTS, an effectiveness charge ("Next
	// skill 300% effectiveness") and one entry per enchantment holding own
	// stacks, each already worded by `OwnStacksEntry`. The seven own-stack
	// enchantments of #2083 shipped with nothing on screen; this is where they
	// show.
	static FString NextUseLine(float SkillPercent, int32 SkillCount,
							  float AttackPercent, int32 AttackCount,
							  float EffectivenessPercent = 0.0f,
							  const TArray<FString>& OwnStacks = TArray<FString>());

	/**
	 * One enchantment's own stacks as the line names them: its stats and the
	 * count against the cap, "armor 2/10". Issue #1833.
	 *
	 * NAMED BY THE STATS, not by the enchantment. Its row name is a key cut
	 * from its sentence ("Positive_Every_10_seconds_gain_a_stack_of_momentum_
	 * granti") and not readable. Attack and spell damage together, which is
	 * how every damage sentence is written, read "attack/spell damage"; any
	 * other stats are joined with a slash, underscores read as spaces.
	 *
	 * A COUNT OF HITS IN A ROW ON ONE ENEMY says so after the count, "attack/
	 * spell damage 3/8 (hits in a row)". Issue #1833, phase 2: without it the
	 * entry would read exactly as a timed stack of the same stats does.
	 *
	 * A ROW WITH NO CAP (a `Cap` of nought) shows its count alone, "attack/spell
	 * damage 6". Traps layer 3, ruled 2026-10-21 (M4 (a)).
	 */
	static FString OwnStacksEntry(const TArray<FName>& Stats, int32 Held, int32 Cap,
								  bool bConsecutiveHits = false);

	/**
	 * One worn "every Nth" row's count against N, as the line names it: "Hit
	 * taken 4/5", "Spell 2/3" or "Attack 9/10". Issue #1833, phase 2: so the
	 * player sees the Nth coming. Empty for a row of no kind.
	 */
	static FString NthEntry(ECataclysmEveryNth Kind, int32 Count, int32 EveryNth);

	/**
	 * What Nothing Wasted holds for the next melee blow, such as "Next melee
	 * +340", or empty while nothing is stored. Issue #1515. Joined to the line
	 * above by the same three spaces, so the two never draw over each other.
	 * A store below one point says 1, since "+0" would read as nothing held.
	 */
	static FString StoredDamageLine(float Stored);

	/**
	 * What a store of absorbed damage holds for the next attack, such as "Next
	 * attack +340 (shield)" or "Next attack +120 (spell)", or empty while
	 * nothing is stored. Ruled 2026-10-07. `From` says which store, since two
	 * may be held at once and each is spent under its own cap. Rounded and
	 * floored at one as the line above is.
	 */
	static FString StoredAttackDamageLine(float Stored, const TCHAR* From);

	/**
	 * What the held next-spell cooldown charges take off the next spell's
	 * cooldown, such as "Next spell cooldown -1.5s", or empty while none is
	 * held. Issue #1833, the cooldown reduction action. One decimal place,
	 * because the rows roll in tenths of a second. Joined to the line above by
	 * the same three spaces.
	 */
	static FString NextSpellCooldownLine(float Seconds);

	/**
	 * How long until Follow Through can repeat an attack again, such as "Follow
	 * Through 2s", or empty when it can now. Issue #1515, approved 2026-09-24.
	 * Whole seconds rounded up, so the last fraction of a second still says 1
	 * rather than 0. Joined to the line above by the same three spaces.
	 */
	static FString FollowThroughLine(float SecondsLeft);

	/**
	 * A key written short enough to fit in a box.
	 *
	 * `FKey` CARRIES TWO NAMES AND THIS TAKES THE SHORT ONE. The long name is
	 * "Right Mouse Button", "Space Bar" and "One"; the short one is "RMB",
	 * "Space" and "1", and only the second kind fits a 56 pixel box.
	 *
	 * A HAND-WRITTEN TABLE OF SPELLINGS WAS TRIED FIRST AND DELETED, because
	 * breaking it changed no test: the engine's short names already were the
	 * spellings this interface wanted.
	 */
	static FString KeyTextFor(const FKey& Key);

	/** What a slot with nothing granted into it is called. */
	static FString NameForEmptySlot(ECataclysmAbilitySlot Slot);

	// ----------------------------------------------------------------------
	// Where each piece of text on and around the bar goes. 2026-12-16.
	//
	// ONE RULE FOR ALL OF IT: every piece of text has a place of its own, and is drawn at its designed size or, when
	// its measured text would not fit that place, at the largest size that does. Nothing is placed by a pixel offset
	// guessed against the font. Until this, every piece was: a name under each box allowed eleven characters, which
	// measure about 115 pixels against boxes 64 pixels apart; the skill's level was drawn on the key's line; and
	// "Ultimate needs 50 Fervour" sat 14 pixels above a box, less than one line of text, over the keys. The heads-up
	// display draws in screen pixels and nothing in it scales with the resolution, so these places are the same at
	// 1280x720, 1920x1080 and 2560x1440; only the screen's width differs, and the tests check the narrowest.
	// ----------------------------------------------------------------------

	/** How far every piece of text on a box is kept inside the box's edge. */
	static constexpr float TextInsetPx = 2.0f;

	/** How tall the skill's level bar along a box's foot is. Issue #2764. Text on the box stays above it. */
	static constexpr float LevelBarPx = 3.0f;

	/**
	 * The share of a box's height, above its level bar, that its top line (the key) and its bottom line (the level
	 * and the uses held) each take. The seconds left have the middle. A judgement, for play to settle.
	 */
	static constexpr float EdgeLineShare = 0.3f;

	/** The largest the key, the level and the uses are drawn. */
	static constexpr float EdgeScaleMost = 1.0f;

	/**
	 * THE SECONDS LEFT ARE DRAWN AS LARGE AS THE MIDDLE OF THE BOX ALLOWS, its full inner width and the height between
	 * the key and the corners: the coordinating session's ruling of 2026-12-16, because they are read in a fight. This
	 * cap is far above anything a box's middle allows, so the middle decides the size and the cap never does.
	 */
	static constexpr float WaitScaleMost = 8.0f;

	/**
	 * THE TEXT EACH KIND OF FIGURE IS SIZED BY, so every box draws its key, its level and its seconds at one size
	 * rather than "Q" larger than "Space": the widest key the game binds, the highest skill level, the widest wait and
	 * the widest count of uses.
	 */
	static const TCHAR* KeyReference;
	static const TCHAR* LevelReference;
	static const TCHAR* WaitReference;
	static const TCHAR* UsesReference;

	/** The largest a skill's name under its box is drawn, and the gap between the box and the name. */
	static constexpr float NameScaleMost = 0.7f;
	static constexpr float NameGapPx = 4.0f;

	/** Kept clear between the names of two neighbouring boxes, on each side. */
	static constexpr float NameSideClearPx = 2.0f;

	/** The most lines a name is drawn in. A name that needs more is shortened, with a full stop to say so. */
	static constexpr int32 NameLinesMost = 2;

	/**
	 * THE TEXT A NAME'S SIZE IS SET BY: nine characters, the first nine of a real skill's name. Names are drawn at the
	 * largest size, up to `NameScaleMost`, at which this fits one box's share of the bar. The coordinating session's
	 * ruling of 2026-12-16: about eight to ten characters a line.
	 */
	static const TCHAR* NameReference;

	/** How wide one line of a name may be at `Scale`: a box and its gap, less the clear space on both sides. */
	static float NameWidthPx(float Scale = 1.0f);

	/** The size names are drawn at on a bar drawn at `Scale`, measured: see `NameReference`. */
	static float NameScaleFor(FCataclysmMeasureText Measure, float Scale = 1.0f);

	/**
	 * A NAME IN UP TO `NameLinesMost` LINES, EACH NO WIDER THAN `Width` at `Scale`: broken at spaces, as many words to
	 * a line as fit. A word too wide for a line on its own, or the words left over when the lines run out, are cut and
	 * marked with a full stop. Cut and marked rather than cut silently, because a name that stops mid-word with nothing
	 * to say so reads as the skill's actual name. The whole name is in the pop-up over the box.
	 */
	static TArray<FString> NameLinesFor(const FString& Name, float Width, float Scale, FCataclysmMeasureText Measure);

	/** `Text` cut and ended with a full stop until it is no wider than `Width` at `Scale`; unchanged when it fits. */
	static FString ShortenToFit(const FString& Text, float Width, float Scale, FCataclysmMeasureText Measure);

	/**
	 * `Text` placed in `Place`, centred down it and aligned across it as `Across` says, at `ScaleMost` or at the
	 * largest size at which both `Text` and `Reference` fit. Empty text is placed nowhere.
	 */
	static FCataclysmPlacedText PlaceIn(const FString& Text, const FString& Reference, float ScaleMost,
										const FBox2D& Place, ECataclysmTextAlign Across, FCataclysmMeasureText Measure);

	/**
	 * Whether the skill's name is written under its box: for a skill without a picture, and for a slot converted into a
	 * skill gadget or a skill trap, whose picture shows the skill and not that a press places something. Every other box
	 * has its name in the pop-up over it. 2026-12-24.
	 */
	static bool NameIsWritten(const FCataclysmSkillBarSlot& Box);

	/** Whether the lock is drawn: on a locked skill's picture. A box without a picture shows the lock by its colour. */
	static bool LockIsDrawn(const FCataclysmSkillBarSlot& Box);

	/**
	 * Where the lock is drawn on the box at `Origin`: in the bottom left corner, in place of the skill's level, which the
	 * pop-up says. So it covers neither the key, nor the seconds left, nor the uses held.
	 */
	static FCataclysmSkillBoxLock LockFor(const FVector2D& Origin, float Scale = 1.0f);

	/** The border round the box of an aura that is on, just outside its picture, and the glow from its edge inward. */
	static constexpr float AuraBorderPx = 3.0f;
	static constexpr float AuraGlowPx = 6.0f;
	/** The dark line outside that border, which parts it from a light floor. With it two such boxes side by side just touch. */
	static constexpr float AuraEdgePx = 1.0f;
	/** The border and its glow go slowly between these shares of their strength, once there and back in this many seconds. */
	static constexpr float AuraBreathLeast = 0.75f;
	static constexpr float AuraBreathSeconds = 2.0f;
	/** The least light the border's colour has, of white's 1, so that a dark damage type's is seen on every floor. */
	static constexpr float AuraColourLeastLight = 0.5f;

	/** Four strips closed round the box at `Origin` and then six rings of four, weaker inward. No two cover one another. */
	static TArray<FCataclysmBoxGlowPart> AuraBorderFor(const FVector2D& Origin, float Scale, double Seconds);

	/** The share of its strength the border has at `Seconds`. */
	static float AuraBreathAt(double Seconds);

	/** `Primary` with white mixed in until it has `AuraColourLeastLight`. */
	static FLinearColor AuraBorderColour(const FLinearColor& Primary);

	/** Everything written on and under the box at `Origin`, on a bar drawn at `Scale`. */
	static FCataclysmSkillBoxText BoxTextFor(const FCataclysmSkillBarSlot& Box, const FVector2D& Origin,
											 FCataclysmMeasureText Measure, float Scale = 1.0f);

	/**
	 * WHAT THE BOXES NEED, IN ONE LINE: each box's "needs Fervour", skill gadget and skill trap words, each after its
	 * box's key ("R: Ultimate needs 50 Fervour   Q: Traps 3"), so that one line can say which box it is about. Until
	 * 2026-12-16 each was centred over its own box and spread over the boxes beside it. Empty when no box needs
	 * anything.
	 */
	static FString BoxNoticesLine(const TArray<FCataclysmSkillBarSlot>& Slots);

	/**
	 * The space between two lines stacked above the bar, and between the lowest line and the top of the boxes: more
	 * than the 2 pixels the boxes' dark edge is drawn wider than them (`ACataclysmHUD::BarBackingInsetPx`).
	 */
	static constexpr float StackGapPx = 4.0f;

	/**
	 * LINES STACKED ABOVE THE BAR, the first nearest the boxes, each one its own measured height above the one below
	 * it, centred on `CentreX`. An empty line takes no room; its entry is returned empty so the caller's colours stay
	 * matched to its lines. Each line's own scale, and the gap, are multiplied by `Scale`.
	 */
	static TArray<FCataclysmPlacedText> StackAbove(const TArray<TPair<FString, float>>& LinesFromTheBarUp, float CentreX,
												   float BarTop, FCataclysmMeasureText Measure, float Scale = 1.0f);

	/**
	 * NOTHING IS STACKED ABOVE THE BAR WHILE THE TAB FLOOR MAP IS DRAWN: what the boxes need, the locked notice and the
	 * next-use line are left out, and `StackAbove`'s lines return when the map closes. The coordinating session's
	 * ruling of 2026-12-16: the player is reading the map, the owner wants the overlay uncluttered, and at 1080 pixels
	 * high two or three of these lines reach into the bottom of the map's square. The boxes, their keys, seconds and
	 * names are still drawn.
	 */
	static TArray<FCataclysmPlacedText> StackAboveUnlessTheMapIsDrawn(bool bTheFloorMapIsDrawn,
																	  const TArray<TPair<FString, float>>& LinesFromTheBarUp,
																	  float CentreX, float BarTop,
																	  FCataclysmMeasureText Measure, float Scale = 1.0f);

	/** The size "K: skills" is drawn at, and the gap between it and the last box's dark edge. */
	static constexpr float ScreenHintScale = 1.0f;
	static constexpr float ScreenHintGapPx = 8.0f;

	/**
	 * WHERE "K: skills" GOES: to the right of the bar, centred on the boxes' height, since 2026-12-16. Above the bar
	 * it sat among the lines stacked there. Not to the left: at the narrowest width checked, 1024 pixels, the bar
	 * starts 16 pixels to the right of the health and mana bars, and there is about 100 pixels between it and the
	 * potion boxes on the right.
	 */
	static FCataclysmPlacedText ScreenHintFor(int32 Count, float ViewportWidth, float ViewportHeight,
											  FCataclysmMeasureText Measure, float Scale = 1.0f);

	/** The share of a potion box's height its key takes along the top; the drinks held have the rest. */
	static constexpr float PotionKeyShare = 0.3f;

	/** The largest the drinks held are drawn. */
	static constexpr float PotionDrinksScaleMost = 1.4f;

	/**
	 * The text on the potion box at `Origin`, `Size` wide: its key small in the top left corner, and the drinks it
	 * holds centred below. Until 2026-12-16 both were the same size, one above the other, touching, and read as a
	 * fraction.
	 */
	static FCataclysmPotionBoxText PotionTextFor(const FString& KeyText, const FString& DrinksText, const FVector2D& Origin,
												 float Size, FCataclysmMeasureText Measure, float Scale = 1.0f);

	/**
	 * The least room left between the bar's right end -- "K: skills", or the last box's dark edge when the hint is not
	 * shown -- and the first potion box's dark edge, in pixels at the scale. A judgement, the same 4 as the floor map's
	 * `UCataclysmFloorMap::ClearOfTheBarPx`.
	 */
	static constexpr float PotionsClearOfTheBarPx = 4.0f;

	/**
	 * THE SCALE THE POTION ROW IS DRAWN AT: the heads-up display's `Scale`, unless at it the row would meet the bar of
	 * `Count` boxes, and then the largest scale that keeps `PotionsClearOfTheBarPx` between them. The bar sits in the
	 * middle and the row in the bottom-right corner, and both grow with the scale, so only a narrow screen at a large
	 * Interface size reaches this: 1024x768 at 150%, where the row at the display's scale overlapped "K: skills" by 18
	 * pixels (2026-12-17, the coordinator's ruling under the floor map's). No 16:9 screen at 150% or less is shrunk.
	 * A `Count` of 0, no bar drawn, gives `Scale`.
	 */
	static float PotionScaleFor(int32 Count, float ViewportWidth, float ViewportHeight, FCataclysmMeasureText Measure,
								float Scale = 1.0f);

	// ----------------------------------------------------------------------
	// Colours
	// ----------------------------------------------------------------------
	//
	// HEXADECIMAL STRINGS, matching `UCataclysmCombatOverlay`'s colours and for
	// the reason recorded there: `FColor::FromHex` is what parses them, so the
	// value in the source is the value a designer would type.

	/** A box holding a skill that can be used right now. */
	static const TCHAR* ReadyHex;

	/** The sweep drawn over a box that is waiting to be used again. */
	static const TCHAR* CoolingHex;

	/** A box holding a skill the character cannot pay for. */
	static const TCHAR* UnaffordableHex;

	/** A box holding a skill a lock is refusing. */
	static const TCHAR* LockedHex;

	/** What the picture of a skill the character cannot pay for is multiplied by: half as bright, and dark blue. */
	static const TCHAR* UnaffordablePictureHex;

	/** How bright the grey picture of a locked skill is, as a share of the picture. */
	static constexpr float LockedPictureShare = 1.0f / 3.0f;

	/** The iron of the lock on a locked skill's picture. */
	static const TCHAR* LockIronHex;

	/** The words saying every skill is locked. Read against a dark box. */
	static const TCHAR* LockedNoticeInkHex;

	/** A box with nothing granted into it. */
	static const TCHAR* EmptyHex;

	/** The outline every box is drawn inside. */
	static const TCHAR* BoxEdgeHex;

	/** What colour a box is drawn, given what is in it. */
	static FLinearColor TintFor(const FCataclysmSkillBarSlot& Slot);

	/**
	 * What the picture of the skill in a box is multiplied by, in the order `TintFor` asks: locked, then unaffordable, then
	 * ready, which leaves it as it is. A locked one is also drawn in grey (`LockIsDrawn`), and the engine multiplies a grey
	 * picture after it has made it ready for the screen, so its share is that of the brightness seen.
	 */
	static FLinearColor PictureTintFor(const FCataclysmSkillBarSlot& Slot);

	// ----------------------------------------------------------------------
	// Whether it is shown at all
	// ----------------------------------------------------------------------

	/**
	 * Whether the skill bar is drawn.
	 *
	 * A CONSOLE VARIABLE, the same as the damage numbers, the overhead bars and
	 * the player's own vitals, so a person judging one part of the interface can
	 * turn the others off. `Cataclysm.ShowSkillBar`.
	 */
	static bool Enabled();

	// ----------------------------------------------------------------------
	// Reading the character
	// ----------------------------------------------------------------------

	/**
	 * What the bar should show for this character, one entry per slot.
	 *
	 * ALWAYS ONE ENTRY PER SLOT IN `SlotsShown`, even when nothing is granted
	 * into it, so the bar does not change width as a weapon is swapped and the
	 * key under a given box never moves.
	 *
	 * @param Player the pawn whose bar this is. Null answers an empty list.
	 * @param bWithThePopupsFacts whether to read what only `PopupLinesFor` and `CostLineFor` say as well: the
	 *        description, the level in words, what the cost is paid from, the cooldown's or the use's length and what
	 *        each thing made reserves. The display leaves them out in a frame without a pop-up. Issue #3032.
	 */
	static TArray<FCataclysmSkillBarSlot> Read(const AActor* Player, bool bWithThePopupsFacts = true);
};
