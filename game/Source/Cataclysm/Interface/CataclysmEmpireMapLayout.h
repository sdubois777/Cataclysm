// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Empire/CataclysmEmpireMap.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "CataclysmEmpireMapLayout.generated.h"

class UCataclysmEmpireRun;
struct FCataclysmTimerForecast;

/**
 * How a city should read at a glance.
 *
 * THREE STATES AND NOT TWO, because "cannot be attacked yet" is the empire's
 * whole structure. A player who cannot see which cities are exposed cannot make
 * the only decision the strategy layer asks of them.
 */
UENUM(BlueprintType)
enum class ECataclysmCityMark : uint8
{
	/** Behind a standing city. Nothing can reach it. */
	Sealed		= 0	UMETA(DisplayName = "Sealed"),

	/** On the frontier. The next wave can land here. */
	Exposed		= 1	UMETA(DisplayName = "Exposed"),

	/** Lost. The lane behind it is open. */
	Fallen		= 2	UMETA(DisplayName = "Fallen"),
};

/**
 * Where the empire's 25 cities go on screen, and how each one should read.
 *
 * WHY IT IS A SEPARATE CLASS FROM THE WIDGET, which is the reason
 * `UCataclysmPassiveTreeLayout` is separate from `UCataclysmPassiveTreeWidget`:
 * the automation test command in `tools/unreal_build.py` passes `-nullrhi`, so
 * nothing that reaches the screen can be watched by a test. Everything here is
 * arithmetic over plain values, so all of it is covered while the drawing itself
 * stays uncovered.
 *
 * MUCH SIMPLER THAN THE PASSIVE TREE'S, AND FOR A REAL REASON. A class tree is
 * authored on a canvas of its own in `C:\Projects\PassiveTreeCreator`, so it has
 * to be scaled, panned and zoomed to be read at all. The empire is 25 cities at
 * fixed lattice coordinates from -3 to 3 on each axis. There is no authored
 * layout, nothing to pan and nothing to zoom -- only fitting a diamond seven
 * cells across into whatever panel it is given.
 */
UCLASS()
class CATACLYSM_API UCataclysmEmpireMapLayout : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	// ----------------------------------------------------------------------
	// The shape of the drawing
	// ----------------------------------------------------------------------

	/**
	 * How far apart two neighbouring cities are, at a scale of one, in pixels.
	 *
	 * WIDER THAN IT IS TALL BECAUSE A CITY IS. A city is drawn as a box holding
	 * its tier and how much defence it has left, which is a wide shape, and the
	 * lattice would look like a squashed diamond if the spacing did not follow
	 * it.
	 */
	static constexpr float CellWidthPx = 188.0f;

	/**
	 * How far apart two rows are.
	 *
	 * IT DECIDES WHETHER THE WORDS FIT, WHICH IS NOT OBVIOUS. The diamond is
	 * seven rows tall and the panel it is given is much wider than it is tall
	 * once the screen's four labels have taken their lines, so the HEIGHT is
	 * what binds the scale -- and the words only fit their boxes at a scale of
	 * one. It was 92 until issue #1089, which put the scale at about 0.79 on the
	 * project owner's screen and cut every label short.
	 *
	 * WHY SCALING THE WORDS DOES NOT MAKE THIS UNNECESSARY. It helps and it is
	 * not enough: the button's own padding is a fixed number of pixels that does
	 * not scale, so it eats a growing share of a shrinking box, and a font at
	 * half the points is more than half as wide because of hinting. Measured on
	 * 2026-08-31, "Sanctuary 100%" needed 96 pixels in an 86 pixel box at a scale
	 * of a half. Below about a scale of one the words are cut and the line under
	 * the map is what carries them.
	 */
	static constexpr float CellHeightPx = 84.0f;

	/**
	 * How big one city is drawn, at a scale of one, in pixels.
	 *
	 * SMALLER THAN THE CELL, so two neighbouring cities have clear space between
	 * them. A diamond of touching boxes reads as a grid rather than as a map.
	 *
	 * WIDE ENOUGH FOR THE WIDEST LABEL AS MEASURED, and it was 128 until issue
	 * #1089.
	 *
	 * MEASURED, NOT ESTIMATED, AND THE DIFFERENCE IS WHY THE BUG EXISTED. The
	 * 128 was chosen against a guess that "Sanctuary 100%" -- the label with the
	 * most CHARACTERS -- would be the widest, at about 115 pixels. Slate says
	 * "Outpost 100%" is the widest at 132 pixels, because it has more wide
	 * letters and fewer narrow ones. Counting characters is not measuring text.
	 * `Cataclysm.EmpireScreen.EveryCityLabelMeasuresNarrowerThanItsBox` measures
	 * every label the screen can produce and fails if any of them stops fitting.
	 */
	static constexpr float CityWidthPx = 172.0f;
	/** As tall as three lines of `TwoLineLabelShare`'s size: the city, its dungeons, its Void stacks. 48 until 2027-01-01, for two. */
	static constexpr float CityHeightPx = 66.0f;

	/** How tall every other box of the map is, which holds one line. */
	static constexpr float OneLineBoxHeightPx = 48.0f;

	/**
	 * Clear space left around the diamond when it is fitted to a panel.
	 *
	 * WITHOUT IT THE OUTERMOST CITIES TOUCH THE EDGE, and a city is drawn
	 * centred on its position, so half of the Outpost at the top would be off
	 * the panel.
	 */
	static constexpr float FitMarginPx = 24.0f;

	/**
	 * How far the drawing may be scaled.
	 *
	 * THE CEILING IS ONE AND THAT IS DELIBERATE. The sizes above are the size a
	 * city is meant to be read at; drawing one larger gains nothing, because the
	 * words inside it are already fully visible. A panel with room to spare gets
	 * a centred diamond and empty space around it rather than a swollen one.
	 *
	 * THE FLOOR IS NOT A READABLE SIZE AND IS NOT MEANT TO BE. It is there so
	 * that a panel of almost no size cannot produce a scale of zero, which would
	 * put all 25 cities on one point.
	 */
	static constexpr float SmallestScale = 0.15f;
	static constexpr float LargestScale = 1.0f;

	/** How many cities the lattice is across at its widest. Seven. */
	UFUNCTION(BlueprintPure, Category = "Cataclysm|Empire")
	static int32 CellsAcross();

	/** How wide and tall the whole diamond is at a scale of one, in pixels. */
	UFUNCTION(BlueprintPure, Category = "Cataclysm|Empire")
	static FVector2D DiamondSize();

	/**
	 * The scale at which the whole diamond fits inside a panel of this size.
	 *
	 * THE SMALLER OF WHAT THE WIDTH AND THE HEIGHT ALLOW, so it fits both ways
	 * rather than one.
	 *
	 * @return the clamped scale. A panel smaller than the margins answers the
	 *         smallest scale rather than zero or a negative one.
	 */
	UFUNCTION(BlueprintPure, Category = "Cataclysm|Empire")
	static float ScaleToFit(FVector2D PanelSize);

	/**
	 * Where a city sits on the panel, as the CENTRE of the city.
	 *
	 * THE CENTRE AND NOT THE CORNER, because a city is placed on a canvas slot
	 * whose alignment is the middle, the same as a passive tree node.
	 *
	 * The lattice row grows downwards and the column rightwards, which is what
	 * turns the taxicab ball into the diamond the design document draws.
	 *
	 * In the middle of the panel across, and from its top edge down (`FitMarginPx`), so that a longer line under the
	 * map, which makes the panel less tall, does not move a map it leaves room for.
	 */
	UFUNCTION(BlueprintPure, Category = "Cataclysm|Empire")
	static FVector2D PositionFor(int32 R, int32 C, float Scale,
								 FVector2D PanelSize);

	/** How big one city is drawn at this scale. */
	UFUNCTION(BlueprintPure, Category = "Cataclysm|Empire")
	static FVector2D CitySize(float Scale);

	/** Keep a scale inside the range, whatever produced it. */
	UFUNCTION(BlueprintPure, Category = "Cataclysm|Empire")
	static float ClampScale(float Scale);

	// ----------------------------------------------------------------------
	// What a city says
	// ----------------------------------------------------------------------

	/**
	 * How a city should read: sealed, exposed or fallen.
	 *
	 * IT IS THE MAP'S OWN ANSWER AND NOT A SECOND OPINION. `IsExposed` is what
	 * decides where a surge can land, so a screen that decided differently would
	 * be showing the player a rule the game does not obey.
	 */
	UFUNCTION(BlueprintPure, Category = "Cataclysm|Empire")
	static ECataclysmCityMark MarkFor(const UCataclysmEmpireMap* Map,
									  int32 CityId);

	/**
	 * What one city's box says: its tier, and the share of its defence left.
	 *
	 * "Outpost 100%", "Bulwark 63%", "Sanctuary lost".
	 *
	 * THE SHARE AND NOT THE NUMBER. A Sanctuary has 8,000 defence and an Outpost
	 * 1,000, so the raw figures cannot be compared by eye, and what a player has
	 * to decide is which city is closest to falling.
	 */
	UFUNCTION(BlueprintPure, Category = "Cataclysm|Empire")
	static FString CityLabel(const UCataclysmEmpireMap* Map, int32 CityId);

	/**
	 * Whether a city's box opens its city screen when pressed: EVERY CITY ON THE MAP'S DOES, A FALLEN ONE'S INCLUDED.
	 * False only with no map or no such city.
	 *
	 * ISSUE #2866, the owner: "I'm unable to take it back, it won't let me attack it." A fallen city's box was made
	 * unavailable on 2026-08-31, before a fall left a Fallen City dungeon on its city, and an unavailable choice button
	 * cannot be pressed (`UCataclysmChoiceButton::Press`), so the city screen that lists that dungeon with its Walk
	 * button never opened and the city could not be retaken. The design, `docs/Cataclysm_GDD_v2.md` section VIII:
	 * "Dungeon Cities can be retaken." A fallen city is told apart by being dimmed instead (`IsCityDimmed`).
	 */
	static bool CityOpensItsScreen(const UCataclysmEmpireMap* Map, int32 CityId);

	/**
	 * Whether a city's box is drawn dimmed: a fallen city's, and no other. `UCataclysmChoiceButton::SetDimmed` draws it
	 * as unavailable while it can still be pressed (`CityOpensItsScreen`). Issue #2866.
	 */
	static bool IsCityDimmed(const UCataclysmEmpireMap* Map, int32 CityId);

	/**
	 * The Fallen City dungeon standing on a city, or `INDEX_NONE`: the dungeon a fallen city is retaken by walking and
	 * clearing (`UCataclysmEmpireRun::ClearDungeon` calls `UCataclysmEmpireMap::Retake`). Issue #2866.
	 */
	static int32 FallenCityDungeonOn(const UCataclysmEmpireRun* Run, int32 CityId);

	/**
	 * What the line under the map says of a fallen city after its name, when the cursor is on it: "fallen: walk its
	 * Fallen City dungeon to retake it (press the city, then Walk)" while its Fallen City dungeon stands on it; "erased
	 * by the Void, it can never be retaken" for an erased city; "fallen" for one with no such dungeon. Empty for a city
	 * standing, and with no run or no such city. Issue #2866: until then the line said "fallen" and nothing said how a
	 * city comes back.
	 */
	static FString FallenCityDetail(const UCataclysmEmpireRun* Run, int32 CityId);

	/**
	 * What a city's box adds when Rifts stand on it: ", Rift", or ", 2 Rifts"; nothing otherwise. The map widget puts
	 * it after `CityLabel`, so "Bulwark 80%, Rift" says where each Rift is without hovering. Issue #51 slice B2, "the
	 * map shows each Rift and its next spawn day": the next spawn day is on the city's detail line
	 * (`CityDetailDungeonLine`). Nothing for a run that has not begun.
	 */
	UFUNCTION(BlueprintPure, Category = "Cataclysm|Empire")
	static FString RiftMark(const UCataclysmEmpireRun* Run, int32 CityId);

	/**
	 * The second line of a standing city's box while it holds Void stacks: "\nVoid 4/10". Empty for every other city. On a
	 * line of its own because "Outpost 100%" already fills the box; see `CityLabelScale`. The owner, 2026-12-26: "I think
	 * cities are being "erased by the void" even if they have less than 10 void marks on them." None was, and no line of
	 * the map said how many a city held.
	 */
	static FString VoidMark(const UCataclysmEmpireMap* Map, int32 CityId);

	/**
	 * The second line of a standing city's box while dungeons stand on it: "\n5 dungeons, 13 days", how many there are and the
	 * days until the first of them hits. Empty for every other city. Since 2027-01-01, when a surge began to bring 24 dungeons in
	 * place of 8: which city to save is the choice they are there for, and until then every city had to be pointed at in turn.
	 */
	static FString DungeonsMark(const UCataclysmEmpireRun* Run, int32 CityId);

	/** The size a city's label is drawn at in a map drawn at `Scale`: smaller while it has more than one line, and for an
	 *  erased city, whose "Sanctuary erased" is wider than the box at the full size. */
	static float CityLabelScale(const UCataclysmEmpireRun* Run, int32 CityId, float Scale);

	/** What more than one line is drawn at, of one line's size: 12 points of 16, three lines of which fit the box's height. */
	static constexpr float TwoLineLabelShare = 0.75f;

	/** How many Void stacks a city is said to have: at most the ten that erase it. The last hit can take the count to 12. */
	static int32 VoidStacksShown(const FCataclysmCity& City);

	/** "Void stacks 4 / 10", as the city screen and the line under the map both say it. Empty with none. */
	static FString VoidStacksPart(const FCataclysmCity& City);

	/** The Void stacks this dungeon's next hit adds to the city it stands on: 0 for one the Void did not send. */
	static int32 VoidStacksItsHitAdds(const UCataclysmEmpireRun* Run, int32 DungeonId);

	/**
	 * What one city lost: "Outpost (3,0) lost 40 defence and 86 people", "Outpost (3,0) took 3 Void stacks (7 / 10)", or
	 * both. An erased city's defence went with it, so only its stacks are named: "took 3 Void stacks and was erased (10 /
	 * 10)". `Name` is the city as the line calls it.
	 */
	static FString CityLossWords(const UCataclysmEmpireRun* Run, int32 CityId, const FString& Name, float DefenceLost,
								 float PopulationLost, int32 VoidStacksAdded);

	/**
	 * What the PLAYER has done to the map: dungeons beaten, and Quest dungeons among them.
	 *
	 * "4 dungeons cleared, 1 Quest dungeon cleared". Everything else the empire screen
	 * says is what is being done TO the empire -- the day, the cities lost, the
	 * dungeons standing, the next surge -- and until this there was nowhere on
	 * the screen a player could see what they had achieved. Issue #1324 slice 5.
	 *
	 * A FUNCTION HERE RATHER THAN A `Printf` INSIDE THE WIDGET, which is the
	 * split this whole class exists for: the automation tests run with
	 * `-nullrhi` and a headless widget's `BindWidget` labels are all null, so a
	 * string built inside `WriteStatus` cannot be read back by any test. This
	 * takes a run and answers a string, so every case below is covered.
	 *
	 * **AND HOW FAR THE PLAYER IS FROM THE CATACLYSM BOSSES**, since issue #1324 slice 6c (2026-11-03), and for one
	 * boss per Cataclysm since per-Cataclysm bosses slice S4 (2026-12-09): "4 dungeons cleared, 7 Quest dungeons
	 * cleared, 1 of 5 Cataclysms finished; 1 Cataclysm boss dungeon open, 0 of 5 bosses defeated". The fraction is
	 * Cataclysms finished (`UCataclysmEmpireRun::CataclysmsComplete`) of the Cataclysms the run faces. After it: the
	 * boss dungeons standing and the bosses defeated (`StoppedCataclysms`); with none standing, "0 of 5 bosses
	 * defeated; each Cataclysm's boss dungeon opens when it is finished", or at tier 1 "its boss dungeon opens when it
	 * is finished"; and once every one is dead, "every Cataclysm boss has been defeated". A Cataclysm finished whose
	 * boss has not opened -- which play cannot reach, because the clear that finishes it opens it, but a run record
	 * from before version 4 can, since the upgrade step to version 4 (removed 2026-11-27) wrote it unopened -- is told
	 * the next quest dungeon cleared opens it, which is when `OpenCataclysmDungeonIfEarned` next runs. Until S4 one
	 * boss opened at half the Cataclysms, rounded up, and the clause said when.
	 *
	 * **THIS SAID NO DENOMINATOR COULD BE SHOWN, AND FOR OBJECTIVES THAT IS STILL
	 * SO.** Each Cataclysm asks for its own count, `docs/Cataclysm_GDD_v2.md`
	 * section XI -- 10, 5, 10, 5, 5, 10, 8, 5 -- so "7 of 8 quest objectives"
	 * would add counts that belong to different Cataclysms. What issue #1357
	 * made honest is the count of CATACLYSMS finished, which the run has known
	 * since it began keeping objectives per Cataclysm; the line said "until
	 * #1357" and #1357 had landed.
	 *
	 * **"QUEST DUNGEONS CLEARED", NOT "QUEST OBJECTIVES", since issue #2800.** The
	 * count is `QuestObjectives`, which only a Quest dungeon's clear raises
	 * (`UCataclysmEmpireRun::ClearDungeon`), so the two say the same number.
	 * The owner read "2 dungeons standing   1 dungeon cleared, 1 quest objective"
	 * on day 78 of a playtest as "one of the two standing is a Quest dungeon",
	 * while both were. Ruled by the coordinating session, 2026-11-21: the words
	 * only, no rule changes.
	 *
	 * @param Run the run to describe. Null, or one that has not begun, answers
	 *            an empty string rather than a line of zeroes, so a screen with
	 *            no run shows nothing instead of a false achievement.
	 */
	UFUNCTION(BlueprintPure, Category = "Cataclysm|Empire")
	static FString ProgressLine(const UCataclysmEmpireRun* Run);

	/**
	 * How many dungeons stand on the map, and how many of them are Quest dungeons when any is: "2 dungeons standing
	 * (2 Quest)", "1 dungeon standing", "3 dungeons standing (1 Quest)". Issue #2800, ruled by the coordinating
	 * session 2026-11-21: nothing in brackets when no Quest dungeon stands. Counted from the run's own list, each
	 * dungeon's `Type`, and no new state. The Cataclysm boss dungeon is counted among those standing, as the status
	 * line always counted it, and is not a Quest dungeon. On this class rather than in the widget's status line, for
	 * the reason `ProgressLine` gives: a headless test cannot read a label.
	 *
	 * @param Run the run to describe. Null, or one that has not begun, answers an empty string.
	 */
	UFUNCTION(BlueprintPure, Category = "Cataclysm|Empire")
	static FString StandingPart(const UCataclysmEmpireRun* Run);

	/**
	 * The words for a count of dungeons standing and how many of them are Quest dungeons: "2 dungeons standing (2
	 * Quest)", "1 dungeon standing" with no Quest dungeon. `StandingPart` says it for a run, and the in-game status bar
	 * (`UCataclysmEmpireStatusBar::LineFor`) says it from its figures, so the two lines cannot word it differently.
	 * Issue #2800, ruled by the coordinating session 2026-11-21.
	 */
	static FString StandingWords(int32 Standing, int32 QuestStanding);

	/** How many of the run's dungeons standing are Quest dungeons, by each one's `Type`; 0 with no run. Issue #2800. */
	static int32 QuestDungeonsStanding(const UCataclysmEmpireRun* Run);

	/**
	 * One dungeon's words in a city's detail on the empire map: "Elite Quest dungeon of 22 floors, walk 15 days, 7 days
	 * left", "Elite dungeon of 9 floors, walk 9 days, 30 days left", or "dungeon of 12 floors, walk 12 days, 9 days left"
	 * for a dungeon with no sub-type. Empty when the run, its clock or the dungeon cannot be found. Issue #2800, ruled by
	 * the coordinating session 2026-11-21: the sub-type for every dungeon, in `SubTypeName`'s words, none for `None`; and
	 * the kind after it for a Quest dungeon only. Moved here from `UCataclysmEmpireMapWidget`'s city detail, for the
	 * reason `ProgressLine` gives: a headless test cannot read a label. THE WALK SINCE 2026-12-03 (`WalkPartFor`), the
	 * owner's request: the days left are the resolve countdown, which the walk does not change.
	 */
	static FString CityDetailDungeonLine(const UCataclysmEmpireRun* Run, int32 DungeonId);

	/**
	 * What a city's detail lists under its first line: each dungeon on it, one below another, the one that hits first on top
	 * (`UCataclysmCityScreenLayout::DungeonIdsFor`), each with its Dungeon Score and what a kill there pays. After
	 * `DetailDungeonsNamed` of them one last line says how many more there are. Since 2027-01-01; until then all of them ran
	 * together in one text.
	 */
	static TArray<FString> CityDetailDungeonLines(const UCataclysmEmpireRun* Run, int32 CityId, int32 PlayerScore);

	/** How many dungeons a city's detail names: with the city's own line and "and N more", nine lines, which the map leaves room for. */
	static constexpr int32 DetailDungeonsNamed = 7;

	/** What the line under the map says until a city is pointed at: what the second line of a city's box counts. */
	static FString DetailAtFirst();

	/**
	 * A walk's days as the screens show them: "walk 7 days", "walk 1 day", always a whole number (`DaysShown`). The owner,
	 * 2026-12-21: "you can't have .x of a day", and 2027-01-01, of a map that was to read "Day 12.5": "days are whole
	 * numbers".
	 */
	static FString WalkDaysShown(float Days);

	/** A number of days in words: "9 days", "1 day". Always whole, rounded to the nearest (`UCataclysmDayClock::WholeDays`). */
	static FString DaysShown(float Days);

	/** The days a dungeon has left before it hits, in words. */
	static FString DaysLeftShown(const UCataclysmEmpireRun* Run, int32 DungeonId);

	/**
	 * `WalkDaysShown` of the days the run charges to walk this dungeon, `UCataclysmEmpireRun::EffectiveWalkDaysFor`:
	 * after every run time node of the empire upgrade tree. Empty with no run or no such dungeon.
	 * The owner, 2026-12-03, after buying Pacing and Fleet Footed and seeing nothing change: "i'm lowering the amount
	 * of time it takes to run those 17 floors, and we don't show the time right now. Go ahead and add that line to the
	 * dungeons then." Every screen that lists a dungeon before it is walked uses it.
	 */
	static FString WalkPartFor(const UCataclysmEmpireRun* Run, int32 DungeonId);

	/**
	 * How strong a lair's Cursed Abomination is and why: "its Abomination 1.61 times as strong (3 cities lost, 2
	 * Abominations killed)", or "its Abomination of its base strength". Empty for a dungeon that is no lair. The empire
	 * map and the city screen both say it. The owner's rule of 2026-12-24.
	 */
	static FString AbominationPartFor(const UCataclysmEmpireRun* Run, int32 DungeonId);

	/** A score as the screens show it: "2,009". Issue #2824. */
	static FString ScoreText(int32 Score);

	/**
	 * A dungeon's score beside the player's: "Dungeon Score 2,009; your Power Score 1,100.", or "Dungeon Score 2,009."
	 * when the player's is not known (`INDEX_NONE`). Issue #2824: the owner's "Dungeons also need their power scores as
	 * well", shown wherever a dungeon is offered -- the empire map's city detail, the city screen's dungeon rows beside
	 * the Walk button, and the floor panel while it is walked.
	 */
	static FString DungeonScoreText(int32 DungeonScore, int32 PlayerScore);

	/** `DungeonScoreText` for a dungeon on the map (`UCataclysmEnemyScore::DungeonScoreOf`), or empty when it is not. */
	static FString DungeonScoreLine(const UCataclysmEmpireRun* Run, int32 DungeonId, int32 PlayerScore);

	/**
	 * `DungeonScoreLine` and, when the player's score is known, what a kill there would pay for the gap between the
	 * two (`FCataclysmPowerGapRule::RewardsText` at the run's difficulty tier): "Dungeon Score 2,009; your Power Score
	 * 1,100. Rewards 125%." Issue #2824, slice c: what the empire map's city detail and the city screen show, so a cut
	 * is seen before the dungeon is walked. Empty when the dungeon is not on the map.
	 */
	static FString DungeonScoreAndRewardsLine(const UCataclysmEmpireRun* Run, int32 DungeonId, int32 PlayerScore);

	// ----------------------------------------------------------------------
	// The empire upgrade point bank -- issue #52, the first slice
	// ----------------------------------------------------------------------

	/**
	 * A number of empire upgrade points as the SCREEN shows it: WHOLE POINTS, ROUNDED DOWN, "12", "0", "1". The owner,
	 * 2026-12-02 (issue #3012), "Show whole, keep fractions (Rec.)": the bank keeps its fractions, and what is shown is the
	 * whole points that can be spent, so nothing is shown that cannot be spent. `UCataclysmEmpireTree::WholePointsIn`.
	 */
	static FString EmpirePointsShown(double Points);

	/**
	 * A number of empire upgrade points ROUNDED DOWN TO A TENTH, "12.5", "0.3", "1.0", for the PLAY LOOP LOG, which keeps
	 * the fraction so a reader can follow the bank. The screen shows `EmpirePointsShown` since issue #3012; this was the
	 * screen's figure until then.
	 *
	 * DOWN AND NOT TO THE NEAREST, so the screen never shows a point the bank does not hold: the bank keeps fractions
	 * (ruled 2026-11-03), and a figure rounded up could promise a tree node that cannot yet be bought. A TENTH AND NOT A
	 * WHOLE POINT, because an ordinary dungeon is worth 1 point times the share of the population living, so most
	 * awards are below one and a whole-point figure would show most clears earning nothing.
	 *
	 * ARITHMETIC NOISE BELOW A MILLIONTH IS FORGIVEN before rounding, so three awards of a third that add up to
	 * 0.99999999 in binary read "1.0" and not "0.9". Negative points, which nothing produces, read as 0.0.
	 */
	static FString EmpirePointsText(double Points);

	/**
	 * The bank, and what the last dungeon cleared added to it: "12.5 empire points banked (+0.5 from the last
	 * dungeon defeated)", or without the bracket when the last clear awarded nothing -- or when none has this session,
	 * since the run does not save its last award.
	 */
	static FString EmpirePointsLine(double Banked, double LastAwarded);

	/**
	 * What the empire screen's status line says about the bank, for the character playing in a world: `EmpirePointsLine`
	 * of the bank `UCataclysmGameInstance::EmpireTreeHeldBy` names -- its partition's, or since issue #2741 slice 1c a
	 * Solo Self-Found character's own -- and the run's last award. It said "Solo Self-Found: empire points are not
	 * banked yet" for such a character until then. Empty with no character playing, or, for a character that is not
	 * Solo Self-Found, no game instance of this project's or an account record that would not read.
	 *
	 * NOT CONST ON THE GAME INSTANCE: the first ask reads the bank from its slot and holds it from then on.
	 */
	static FString EmpirePointsLineIn(const UObject* WorldContext, const UCataclysmEmpireRun* Run);

	// ----------------------------------------------------------------------
	// Gold -- issue #2742, slice 1
	// ----------------------------------------------------------------------

	/** The balance as the status line shows it: "1,234 gold". Negative, which nothing produces, reads as 0 gold. */
	static FString GoldLine(int64 Held);

	/**
	 * What the empire screen's status line says about gold, for the character playing in a world: its balance,
	 * `UCataclysmGameInstance::GoldBalanceText`, shown beside the empire points (G6, 2026-11-18). A Solo Self-Found
	 * character's is its own (the owner's ruling of 2026-11-18); every other character's is its lethality mode's.
	 * Empty with no character playing or no balance to read.
	 */
	static FString GoldLineIn(const UObject* WorldContext);

	/**
	 * The days a walk under way has spent and the empire has not yet run, as a line: "3 days pass when you
	 * leave", "1 day passes when you leave", or empty when none are owed.
	 *
	 * WHY THE SCREEN NEEDS IT. Since 2026-10-24 nothing resolves while the player is inside a dungeon, by the
	 * owner's decision, so the day this screen shows does not move during a walk. Without this line a player who
	 * opens the map mid-walk reads a day that is not the one their walk has reached, and nothing that says the
	 * days are coming. `UCataclysmEmpireRun::DaysOwed` is the count.
	 *
	 * @param Run the run to describe. Null, or one owing nothing, answers an empty string.
	 */
	UFUNCTION(BlueprintPure, Category = "Cataclysm|Empire")
	static FString DaysOwedLine(const UCataclysmEmpireRun* Run);

	/**
	 * The last hit a city took from a dungeon's timer, as one line: "Day 37: a
	 * dungeon hit Outpost (-3,0) and left." or "Day 37: a Quest dungeon's
	 * timer hit Outpost (-3,0)." with the city's own name.
	 *
	 * WHY THE SCREEN NEEDS IT. Since 2026-10-13 an ordinary dungeon hits its
	 * city once and leaves the map, so the dungeon that did the damage is not
	 * on the screen afterwards, and a Quest dungeon's timer now costs its host
	 * city. Without this line a player sees a city's defence go down and
	 * nothing that says why.
	 *
	 * THE LAST ONE ONLY. The run keeps three fields for it,
	 * `UCataclysmEmpireRun::LastHitDay` and the two beside it; a list of the
	 * day's events is the console command's.
	 *
	 * **OR A FALL'S MOVE, WHEN THAT IS AS RECENT.** Since 2026-10-21 a Quest
	 * dungeon standing on a city that falls moves to another city instead of
	 * being absorbed, and the line then reads "Day 37: a Quest dungeon moved
	 * from Outpost (-3,0) to Outpost (-2,1) because Outpost (-3,0) fell." The
	 * run keeps `UCataclysmEmpireRun::LastMoveDay` and the two beside it for
	 * it. The later of the last hit and the last such move is shown, and on
	 * the same day the move.
	 *
	 * A FUNCTION HERE RATHER THAN A `Printf` INSIDE THE WIDGET, for the reason
	 * `ProgressLine` gives: a headless test cannot read a label.
	 *
	 * @param Run the run to describe. Null, one that has not begun, and one in
	 *            which no hit has landed and no fall has moved a Quest dungeon
	 *            all answer an empty string.
	 */
	UFUNCTION(BlueprintPure, Category = "Cataclysm|Empire")
	static FString LastHitLine(const UCataclysmEmpireRun* Run);

	/**
	 * What the player's last death in a dungeon of the empire cost, as one line: "Day 42: you died in the Hollow
	 * dungeon on Outpost (-3,0). The walk's 3 days ran, the death cost 5 more days, and Outpost (-3,0) fell." Issue
	 * #41, ruled by the coordinating session on 2026-11-02.
	 *
	 * WHY THE SCREEN NEEDS IT. A death ends the walk, runs the days it had spent, charges 5, 10 or 15 more, and
	 * resolves an ordinary dungeon at once, which can fell its city. Until this, all of it was worked out and only
	 * written to the log.
	 *
	 * READ FROM THE FIVE FIELDS THE RUN KEEPS, `UCataclysmEmpireRun::LastDeathDay` and the four beside it, which
	 * `ACataclysmDungeonGameMode::EndTheDungeonForADeath` writes with the figures it computed.
	 *
	 * THE WORDS. Every city the death's resolve felled is named, by the map's name for it, "X fell", "X and Y fell",
	 * "X, Y and Z fell", and "no city fell" when none did. A day count of one is "1 day". A walk that owed no whole
	 * day says so, and the death's days are then not "more".
	 *
	 * @param Run the run to describe. Null, one that has not begun, and one with no death in it all answer an empty
	 *            string.
	 */
	UFUNCTION(BlueprintPure, Category = "Cataclysm|Empire")
	static FString LastDeathLine(const UCataclysmEmpireRun* Run);

	/**
	 * What the player's last clear of a dungeon of the empire did, from what the run kept of it
	 * (`UCataclysmEmpireRun::NoteClear`): "Day 9: you cleared the dungeon on Outpost (-3,0). The walk's 4 days ran."
	 * Issue #2733 slice 3, ruled by the coordinating session on 2026-11-17 (Q6): a walk's end returns the player to the
	 * capital's map, and the map says what the walk did, as `LastDeathLine` says what a death cost.
	 *
	 * A Quest dungeon that weakened its Cataclysm's boss adds "It took the strength of one ordinary dungeon off the last
	 * boss of Death.", since 2026-12-23, or, when Death held none, "The next ordinary dungeon of Death will not strengthen
	 * its last boss."
	 *
	 * "a dungeon" when the clear's dungeon had no name. A walk that owed no whole day says so. A day count of one is
	 * "1 day".
	 *
	 * @param Run the run to describe. Null, one that has not begun, and one with no clear in it answer an empty string.
	 */
	UFUNCTION(BlueprintPure, Category = "Cataclysm|Empire")
	static FString LastClearLine(const UCataclysmEmpireRun* Run);

	/** A Cataclysm's name inside a sentence: "Death", and "the Void". */
	static FString NameInASentence(ECataclysmType Cataclysm);

	/** How many cities the summary of the days away names, of those hit and of those fallen, before "and N more". */
	static constexpr int32 DaysAwayCitiesNamed = 3;

	/**
	 * What the days of the last walk did while the player was away, from what the run kept of them
	 * (`UCataclysmEmpireRun::LastDaysAway`): "While you were away, from day 84 to day 118: Bulwark (1,2) lost 1000
	 * defence and 5000 people, Outpost (-3,0) lost 751 defence and 2400 people; Bulwark (1,2) and Outpost (-3,0) fell;
	 * a surge brought 6 dungeons." Issue #2733 slice 3, ruled by the coordinating session on 2026-11-17 (Q6), from the
	 * owner's aim of seeing, back on the empire map, that time has passed and other dungeons have resolved.
	 *
	 * THE FIGURES ARE THE DAYS' OWN, totalled per city from each day's `FCataclysmDayReport::Hits`, and written as the
	 * map writes a city's defence and people elsewhere, "%.0f". AT MOST `DaysAwayCitiesNamed` CITIES ARE NAMED in each
	 * part, the rest counted, so the line fits the map; a city the Void erased comes first, then those that took Void stacks,
	 * and an erased city is not said to have fallen. "nothing was hit" when no hit took anything. No fallen part
	 * and no surge part when there was none. "While you were away no day passed." for a walk that cost no whole day.
	 *
	 * @param Run the run to describe. Null, one that has not begun, and one in which no walk has ended answer an empty
	 *            string.
	 */
	UFUNCTION(BlueprintPure, Category = "Cataclysm|Empire")
	static FString DaysAwayLine(const UCataclysmEmpireRun* Run);

	/**
	 * The warning a press that spends days in the capital adds to its question, before it is made: which dungeons' timers
	 * run out within those days, the city each would hit and the day, from `UCataclysmEmpireRun::TimersRunningOutWithin`.
	 * " Within 3 days, 1 dungeon's timer runs out: dungeon 13 (the dungeon on Outpost (-3,0)) hits Outpost (-3,0) on day
	 * 99." Issue #2857, the owner's ruling of 2026-11-22: the owner spent 45 days at the forge in about a minute of
	 * clicking, with no warning. The forge's crafts and the empire upgrade tree's respec say it.
	 *
	 * BEGINS WITH A SPACE, as the forge's other additions to a question do (`UCataclysmForge::OptionsQuestion`), and IS
	 * EMPTY WHEN NO TIMER RUNS OUT, so a question with nothing to warn of reads as it did before. A forecast from the
	 * timers as they stand: a surge or a fall inside the days can change what happens, which the account after the press
	 * says (`UCataclysmGameInstance::CapitalDaysAccount`).
	 *
	 * @param Days the days the press would spend, after anything that changes them (the forge's Tainted Shards)
	 */
	static FString TimersRunningOutText(const UCataclysmEmpireRun* Run, int32 Days);

	/**
	 * The same warning for a press that first gives the run another tree, as the respec does
	 * (`UCataclysmEmpireRun::TimersRunningOutUnder`): with the timers the dungeons have under that tree.
	 */
	static FString TimersRunningOutTextUnder(UCataclysmEmpireRun* Run, int32 Days, const FCataclysmEmpireTreeBonuses& Bonuses);

	/** The words of both, for this forecast. */
	static FString ForecastText(const UCataclysmEmpireRun& Run, int32 Days, const TArray<FCataclysmTimerForecast>& Forecast);

	/**
	 * The second line of the map's surge label, for as long as nothing replaces it: what the last walk's end did. The
	 * clear's line (`LastClearLine`) when that walk ended in a clear, then `DaysAwayLine`. A walk that ended in a death
	 * has its death's line on the first line already, `LatestEventLine`'s. Issue #2733 slice 3 (Q6).
	 *
	 * A SECOND LINE OF A LABEL THE MAP ALREADY HAS, so no Widget Blueprint gains a label and no interface asset is
	 * generated again.
	 *
	 * @param Run the run to describe. Empty when no walk has ended in it.
	 */
	UFUNCTION(BlueprintPure, Category = "Cataclysm|Empire")
	static FString ReturnLine(const UCataclysmEmpireRun* Run);

	/**
	 * The one line the empire screen shows for the latest thing that happened to the empire: `LastDeathLine` while
	 * the death is at least as recent as the last hit, the last fall's move and the opening of the Cataclysm boss
	 * dungeon; `CataclysmDungeonOpenedLine` while the opening is at least as recent as the last hit and the last
	 * move; and `LastHitLine` otherwise.
	 *
	 * ON THE SAME DAY THE DEATH IS SHOWN, a judgement of 2026-11-02: the death's own resolve can be that day's hit,
	 * and the death's line names what it felled, so it is the larger account of the two. A hit on a LATER day -- in
	 * the days the death charged, say -- is more recent, and its line replaces the death's.
	 *
	 * **THE OPENING, ON THE SAME DAY, BEATS A HIT OR A MOVE AND LOSES TO A DEATH**, a judgement of issue #1324 slice
	 * 6c (2026-11-03), from the order the three happen in on one day. A hit and a fall's move of day D happen while
	 * day D is advanced, and nothing resolves while the player is inside a dungeon (2026-10-24), so they come before
	 * any walk begun on day D; the opening's day is `Day()` when the walk's quest clear was credited, before the
	 * walk's own owed days run, so it comes after them. A death costs at least five days on top of its walk's, so no
	 * opening can share a day with a death that came before it; a death can share a day with an opening only from a
	 * LATER walk that owed no whole day, which came after it. So the later event is shown each time.
	 *
	 * @param Run the run to describe. Empty when no line has anything to say.
	 */
	UFUNCTION(BlueprintPure, Category = "Cataclysm|Empire")
	static FString LatestEventLine(const UCataclysmEmpireRun* Run);

	// ----------------------------------------------------------------------
	// The Cataclysm boss dungeon, which stands on no city -- issue #1324 slice 6c
	// ----------------------------------------------------------------------

	/**
	 * How big the Cataclysm boss dungeon's marker is drawn, at a scale of one, in pixels: two cities wide and one
	 * tall.
	 *
	 * IT IS ON NO CITY, so it cannot be drawn where cities are. The project owner, 2026-11-02, verbatim: "On no city
	 * (Recommended)" -- the empire map shows a Cataclysm boss dungeon marker the player enters from, and it never
	 * bites a city. So it is a box of its own in the map panel's top left corner, where the diamond has no city.
	 *
	 * TWO CITIES WIDE BECAUSE ITS LABEL IS LONGER than any city's: "Cataclysm boss: 137 floors" against "Outpost
	 * 100%". `Cataclysm.BossOnTheMap.TheMarkerSitsInTheEmptyCornerAndItsLabelFits` measures it.
	 */
	static constexpr float CataclysmDungeonMarkerWidthPx = 2.0f * CityWidthPx;
	static constexpr float CataclysmDungeonMarkerHeightPx = OneLineBoxHeightPx;

	/**
	 * Where the marker sits, as its CENTRE, for the reason `PositionFor` answers a centre: the box is placed on a
	 * canvas slot aligned to its middle, as a city's is.
	 *
	 * THE TOP LEFT CORNER, A MARGIN IN FROM BOTH EDGES, AND IT COVERS NO CITY ON ANY PANEL THE DIAMOND FITS IN. The
	 * diamond is fitted inside the same margins and centred, so its top row starts no higher than the marker's top,
	 * and that row holds only the Outpost in the middle, whose box begins 564 scaled pixels right of the diamond's left
	 * edge -- three cells -- where the marker ends at most 344 right of it. The next row down begins 84 below
	 * the top row, where the marker is 48 tall. `Cataclysm.BossOnTheMap.TheMarkerSitsInTheEmptyCornerAndItsLabelFits`
	 * checks it against every city on the panels the city overlap test uses.
	 *
	 * NOT ON A PANEL TOO SMALL FOR THE DIAMOND, where `ScaleToFit` is held at `SmallestScale` and the diamond spills
	 * past the margins: then the corner is not empty and the marker can lie over the top rows. Measured on 2026-11-03
	 * with a Python copy of `ScaleToFit` and `PositionFor`, sweeping panels from 100 to 4,000 pixels wide and 100 to
	 * 3,000 tall in steps of 7: the 73 panels on which it covered a city were all held at `SmallestScale`, and none
	 * was wider than 233 or taller than 128.
	 */
	UFUNCTION(BlueprintPure, Category = "Cataclysm|Empire")
	static FVector2D CataclysmDungeonMarkerPosition(float Scale);

	/** How big the marker is drawn at this scale. */
	UFUNCTION(BlueprintPure, Category = "Cataclysm|Empire")
	static FVector2D CataclysmDungeonMarkerSize(float Scale);

	/**
	 * The gap between the marker and the Walk box under it, at a scale of one, in pixels. Issue #2715.
	 */
	static constexpr float CataclysmDungeonWalkGapPx = 4.0f;

	/**
	 * Where the boss dungeon's Walk box sits, as its CENTRE: directly under the marker, its left edge on the marker's,
	 * the gap below it. Issue #2715.
	 *
	 * ONE CITY WIDE AND ONE TALL, AND IT COVERS NO CITY ON ANY PANEL THE DIAMOND FITS IN, for the reason the marker
	 * covers none, worked the same way. Its right edge is at most one city width (172 scaled pixels) right of the
	 * diamond's left edge, and the first three rows of the diamond begin at least one cell (188) right of it; the fourth
	 * row, the first that begins at the diamond's left edge, starts 204 below the diamond's top, where the Walk box ends
	 * 100 below it (48 of marker, 4 of gap, 48 of box). A test in `Cataclysm.WalkFromTheScreen.` checks it against
	 * every city on the panels the marker's test uses. NOT ON A PANEL TOO SMALL FOR THE DIAMOND, for the marker's
	 * reason.
	 */
	UFUNCTION(BlueprintPure, Category = "Cataclysm|Empire")
	static FVector2D CataclysmDungeonWalkPosition(float Scale);

	/** How big the Walk box is drawn at this scale: as wide as a city's box and one line high. Issue #2715. */
	UFUNCTION(BlueprintPure, Category = "Cataclysm|Empire")
	static FVector2D CataclysmDungeonWalkSize(float Scale);

	/**
	 * The name the boss dungeon's Walk box carries, which says which dungeon a press walks:
	 * `FCataclysmWalkFromTheScreen::ButtonNameFor` the boss's identifier. `NAME_None` while no Cataclysm boss dungeon
	 * stands. Issue #2715.
	 *
	 * @param Run the run to describe. Null, or one that has not begun, answers `NAME_None`.
	 */
	static FName CataclysmDungeonWalkButtonName(const UCataclysmEmpireRun* Run, int32 BossIndex = 0);

	/**
	 * How many Cataclysm boss dungeons stand on the board. One for each Cataclysm finished and not yet stopped, since
	 * each Cataclysm has its own boss (per-Cataclysm bosses slice S4, 2026-12-09). The marker and its Walk box show
	 * one of them at a time, by `BossIndex` in board order, and a press on the marker shows the next: the corner holds
	 * one marker and one Walk box and no city, and eight would not fit in it. Null, or a run not begun, answers 0.
	 */
	UFUNCTION(BlueprintPure, Category = "Cataclysm|Empire")
	static int32 CataclysmBossesStanding(const UCataclysmEmpireRun* Run);

	/** The `BossIndex`th Cataclysm boss dungeon standing, in board order, or null when there is no such one. */
	static const struct FCataclysmDungeon* CataclysmBossAt(const UCataclysmEmpireRun* Run, int32 BossIndex);

	/**
	 * What the marker's box says: "Cataclysm boss: 3 arenas", since slice S3 of issue #3037; "Cataclysm boss: 137
	 * floors" for a boss with no arenas, which only a run built by hand has. Empty while no Cataclysm boss dungeon stands --
	 * before it opens, and after it has been cleared -- which is what hides the marker.
	 *
	 * @param Run the run to describe. Null, or one that has not begun, answers an empty string.
	 */
	UFUNCTION(BlueprintPure, Category = "Cataclysm|Empire")
	static FString CataclysmDungeonMarkerLabel(const UCataclysmEmpireRun* Run, int32 BossIndex = 0);

	/**
	 * What the line under the map says when the cursor is on the marker, or it is pressed: "The Cataclysm boss
	 * dungeon (Death, Horde): 3 arenas, one for each active Cataclysm, <the walk>. It stands on no city and never
	 * resolves. Walk, under this box, enters it." Empty while none stands. THE ARENAS since slice S3 of issue #3037
	 * (2026-12-04), which the game walks one floor each. A boss with no arenas, which only a run built by hand has,
	 * reads as every boss did before S3: "137 floors, 12 of them added by ordinary dungeons defeated, <the walk>.
	 * Every ordinary dungeon defeated adds a floor."
	 *
	 * IT NAMES THE WALK BOX, since issue #2715, which is what enters it. Until then it named the console command
	 * `Cataclysm.EnterDungeon` with the dungeon's identifier and said nothing entered a dungeon from this map, which
	 * was true then and is not now.
	 *
	 * THE CATACLYSM IS `UCataclysmRoster::NameFor`'s, the name `Describe` uses, and the sub-type is
	 * `UCataclysmSurgeScheduler::SubTypeName`'s; either is left out when it says nothing. THE FLOORS ADDED are the
	 * dungeon's floors less the floors it rolled, `CataclysmDungeonBaseFloors`, which is every ordinary dungeon
	 * defeated this run (`UCataclysmEmpireRun::CataclysmDungeonFloorsNow`). None added reads "as it rolled".
	 *
	 * @param Run the run to describe. Null, or one that has not begun, answers an empty string.
	 */
	UFUNCTION(BlueprintPure, Category = "Cataclysm|Empire")
	static FString CataclysmDungeonBrief(const UCataclysmEmpireRun* Run, int32 BossIndex = 0);

	/**
	 * One arena of the Cataclysm boss dungeon in the brief: its boss, its Cataclysm and what it has taken from the
	 * ordinary dungeons defeated. "Arena 1, The Cursed Abomination in its full form (Death): health +15% from 7 Elite
	 * dungeons; 1 more headstone at the start, and 1 more Risen at once, from 5 Horde dungeons." Issue #3037, slice S7; `CataclysmDungeonBrief` puts one for each arena after the arena
	 * count, in the order they are fought, so the player sees before entering what each boss has taken. Empty for an
	 * index that is not one of the boss dungeon's arenas, and while none stands.
	 *
	 * THE FIGURES ARE THE FIGHT'S. What an arena holds is `UCataclysmEmpireRun::ContributionsToTheArenaOf`, and each
	 * sub-type's figure is `FCataclysmArenaBossStrength::For` run on that sub-type's count alone, the arithmetic
	 * `ACataclysmDungeonGameMode::GiveTheArenaBossItsContributions` applies; THE BOSS is the class
	 * `ACataclysmDungeonGameMode::CataclysmBossClassFor` names, read from its default object, and whether it calls is
	 * `FCataclysmArenaBossStrength::Calls` of that object's attacks.
	 *
	 * THE COORDINATING SESSION'S RULINGS OF 2026-12-05 (`docs/DECISIONS.md`): a percentage is the compounded one, rounded
	 * to a whole percent (R2); a share is shown to one decimal when it is not whole (R3); a statistic two sub-types
	 * raise gets "in all" after them (R4); Horde or Volatile short of 4 says what 4 would give, and Horde to a boss that
	 * calls nothing is health (R5); contributions with no sub-type are "dungeons whose kind was not recorded" (R7); a boss
	 * without a name of its own is named by its row (R8); an arena that holds nothing "has taken nothing" (R10).
	 *
	 * THE ABILITY LEVEL, once there is one, follows the boss's name: "Arena 1, The Psyker (Demonic), ability level 3:".
	 * Until 2026-12-11 it was not shown, being unbuilt (R9); it is shown for every boss, though only the Death boss reads
	 * it yet (the coordinating session's ruling C5, 2026-12-11). THE DEATH BOSS'S HORDE is not "creatures per call", since
	 * it never calls: it is "N more headstones at the start, and N more Risen at once", which is what its fight reads.
	 *
	 * AND THE LAST ARENA'S SENTENCE ENDS WITH WHAT ITS HOARD WILL HOLD, `HoardSentence` (R6). Its Cow Level contributions
	 * are named there, as the item quantity they add; in an earlier arena they are "no strength". A last arena that holds
	 * only Cow Level "has taken no strength".
	 */
	static FString ArenaBossLine(const UCataclysmEmpireRun* Run, int32 ArenaIndex, int32 BossIndex = 0);

	/**
	 * What the last arena's boss will drop, as the sentence that ends that arena's line: "Its hoard: 9 Masterful items,
	 * up to 3 of them upgrades over what you wear when it drops." Issue #3037, slice S7, ruling R6 of 2026-12-05.
	 *
	 * THE FIGURES ARE THE FIGHT'S HOARD (slice S6): the items are `FCataclysmHoard::ItemsAt` of the tier and the arena's
	 * contributions, all of `UCataclysmDropRoll::TierBestRarity`; the upgrades are `FCataclysmHoard::UpgradesAt`,
	 * no more than the items, as `ACataclysmDungeonGameMode` asks for them. THE UPGRADES ARE A MAXIMUM, "up to", because
	 * `FCataclysmHoard::UpgradePlanFor` gives fewer when fewer worn slots can be beaten, and that is decided against
	 * what the player wears when the boss dies. Cow Level contributions add ", with +10% hoard items each from N Cow
	 * Level dungeons".
	 */
	static FString HoardSentence(int32 DifficultyTier, const struct FCataclysmArenaContributions& Held);

	/**
	 * The opening of the Cataclysm boss dungeon, as the empire screen's latest event: "Day 214: the Cataclysm boss
	 * dungeon opened." The day is `UCataclysmEmpireRun::CataclysmDungeonOpenedDay`. It stays this run's opening after
	 * the dungeon has been cleared, as a hit's line stays after its dungeon has left.
	 *
	 * @param Run the run to describe. Null, one that has not begun, and one that has not opened it answer an empty
	 *            string.
	 */
	UFUNCTION(BlueprintPure, Category = "Cataclysm|Empire")
	static FString CataclysmDungeonOpenedLine(const UCataclysmEmpireRun* Run);

	// ----------------------------------------------------------------------
	// The button that opens the empire upgrade tree -- issue #2741 slice 2
	// ----------------------------------------------------------------------

	/**
	 * How big the "Empire upgrade tree" button is drawn, at a scale of one, in pixels: two cities wide and one tall,
	 * the boss dungeon's marker's size, whose label is the longer of the two.
	 */
	static constexpr float EmpireTreeButtonWidthPx = 2.0f * CityWidthPx;
	static constexpr float EmpireTreeButtonHeightPx = OneLineBoxHeightPx;

	/**
	 * Where the button sits, as its CENTRE: THE TOP RIGHT CORNER, a margin in from the top and the right.
	 *
	 * THE BOSS DUNGEON'S MARKER HAS THE TOP LEFT, and this is its mirror. The diamond is the same on both sides of its
	 * middle column -- every row runs from -k to k -- and it is fitted inside the same margins and centred, so the
	 * reason `CataclysmDungeonMarkerPosition` gives for covering no city holds here reflected: the top row holds only
	 * the Outpost in the middle, whose box ends 564 scaled pixels left of the diamond's right edge, where this button
	 * begins at most 344 left of it. NOT ON A PANEL TOO SMALL FOR THE DIAMOND, for the marker's reason.
	 * `Cataclysm.EmpireTreeScreen.TheMapButtonSitsInTheEmptyTopRightCorner` checks it against every city, the marker
	 * and the Walk box under it, on the panels the marker's test uses.
	 *
	 * IT NEEDS THE PANEL, where the marker does not: its corner is measured from the right edge.
	 */
	UFUNCTION(BlueprintPure, Category = "Cataclysm|Empire")
	static FVector2D EmpireTreeButtonPosition(float Scale, FVector2D PanelSize);

	/** How big the button is drawn at this scale. */
	UFUNCTION(BlueprintPure, Category = "Cataclysm|Empire")
	static FVector2D EmpireTreeButtonSize(float Scale);

	/** What the button says: "Empire upgrade tree". */
	UFUNCTION(BlueprintPure, Category = "Cataclysm|Empire")
	static FString EmpireTreeButtonText();

	/**
	 * What the line under the map says when the cursor is on the button: "The empire upgrade tree: empire upgrade
	 * points are spent there. It can be read at any time and changed in the capital, not during a walk."
	 */
	UFUNCTION(BlueprintPure, Category = "Cataclysm|Empire")
	static FString EmpireTreeButtonBrief();

	// ----------------------------------------------------------------------
	// The button that opens the forge -- ruled 2026-11-19, until the capital's Smith exists
	// ----------------------------------------------------------------------

	/**
	 * Where the "Forge" button sits, as its CENTRE: UNDER THE EMPIRE UPGRADE TREE'S BUTTON, against the right margin, a
	 * small gap below it. THE BOSS DUNGEON'S WALK BOX, MIRRORED: that box is one city wide and sits under the marker
	 * against the left margin (`CataclysmDungeonWalkPosition`), and the tree's button is the marker's mirror, so the
	 * reason the Walk box covers no city holds here reflected. `Cataclysm.ForgeScreen.TheMapButtonSitsUnderTheTreeButton`
	 * checks it against every city, the marker, the Walk box and the tree's button.
	 */
	UFUNCTION(BlueprintPure, Category = "Cataclysm|Empire")
	static FVector2D ForgeButtonPosition(float Scale, FVector2D PanelSize);

	/** How big the "Forge" button is drawn at this scale: one city, the Walk box's size. */
	UFUNCTION(BlueprintPure, Category = "Cataclysm|Empire")
	static FVector2D ForgeButtonSize(float Scale);

	/** What the button says: "Forge". */
	UFUNCTION(BlueprintPure, Category = "Cataclysm|Empire")
	static FString ForgeButtonText();

	/** What the line under the map says when the cursor is on the button. */
	UFUNCTION(BlueprintPure, Category = "Cataclysm|Empire")
	static FString ForgeButtonBrief();

	/**
	 * Where the "Merchant" button's centre sits: under the "Forge" button, by the same gap the forge's sits under the
	 * tree's. Issue #48, slice S1. `Cataclysm.Merchant.TheMapButtonSitsUnderTheForgeButtonAndCoversNoCity` checks it.
	 */
	UFUNCTION(BlueprintPure, Category = "Cataclysm|Empire")
	static FVector2D MerchantButtonPosition(float Scale, FVector2D PanelSize);

	/** How big the "Merchant" button is drawn: the forge's size. */
	UFUNCTION(BlueprintPure, Category = "Cataclysm|Empire")
	static FVector2D MerchantButtonSize(float Scale);

	/** What the button says: "Merchant". */
	UFUNCTION(BlueprintPure, Category = "Cataclysm|Empire")
	static FString MerchantButtonText();

	/** What the line under the map says when the cursor is on the button. */
	UFUNCTION(BlueprintPure, Category = "Cataclysm|Empire")
	static FString MerchantButtonBrief();

	// ----------------------------------------------------------------------
	// The win of the run before this one -- issue #1324 slice 6e
	// ----------------------------------------------------------------------

	/**
	 * The win of the run before this one, as one line: "Run won on day 380 at tier 3 against Death. +10 passive
	 * points. This run faces 4 Cataclysms." Issue #1324 slice 6e, ruled by the coordinating session on 2026-11-02
	 * (R7: the next run begins at once, "with a win line"); the words are the session's that built it.
	 *
	 * READ FROM THE FOUR FIELDS THE NEW RUN CARRIES, `UCataclysmEmpireRun::LastRunWonDay` and the three beside it,
	 * which `UCataclysmGameInstance::BeginTheRunAfterAWin` writes, and from the run's own list of Cataclysms.
	 *
	 * PLAIN AND LITERALLY TRUE. A boss the character had defeated before paid nothing, and the line says so rather
	 * than "+0". At tier 8 no ninth Cataclysm is added, and the line says the run faces the same eight.
	 *
	 * @param Run the run to describe. Null, one that has not begun, and one whose run before it was not won all answer
	 *            an empty string.
	 */
	UFUNCTION(BlueprintPure, Category = "Cataclysm|Empire")
	static FString LastRunWonLine(const UCataclysmEmpireRun* Run);

	// ----------------------------------------------------------------------
	// The loss of the run before this one -- issue #3034
	// ----------------------------------------------------------------------

	/**
	 * The loss of the run before this one, as one line: "Run lost on day 412 at tier 3: died in arena 2 of 3 of the
	 * Cataclysm dungeon. This run replays tier 3 against Demonic, War and Death." The coordinating session's ruling R1
	 * of 2026-12-04 on issue #3034: the next run's map says the last run was lost.
	 *
	 * FOR A RUN LOST TO THE PLAYER'S CORRUPTED DOUBLE (issue #2693): "Run lost on day 40 at tier 2: killed by your
	 * corrupted double on floor 3 of 12 of the Horde dungeon on Bulwark (1,2). This run replays tier 2 against Demonic
	 * and War.", or, in the Cataclysm dungeon, "killed by your corrupted double in arena 2 of 3 of the Cataclysm dungeon".
	 *
	 * READ FROM THE FIELDS THE NEW RUN CARRIES, `UCataclysmEmpireRun::LastRunLostDay` and those beside it,
	 * which `UCataclysmGameInstance::BeginTheRunAfterALoss` writes, and from the run's own list of Cataclysms, which
	 * are the lost run's by name.
	 *
	 * @param Run the run to describe. Null, one that has not begun, and one whose run before it was not lost all answer
	 *            an empty string.
	 */
	UFUNCTION(BlueprintPure, Category = "Cataclysm|Empire")
	static FString LastRunLostLine(const UCataclysmEmpireRun* Run);

	/**
	 * After a run lost to the corrupted double, while the character playing is still past the Consumption Threshold with
	 * no mark: "Your Worn Residue is still past the Consumption Threshold. The next item or craft that raises it brings
	 * the double back." Ruled by the coordinating session on 2026-12-21 (issue #2693), so that nobody learns it by trying.
	 *
	 * READ FROM THE CHARACTER AS IT IS NOW, not as it was at the loss, so it goes once the residue is under the threshold
	 * or the character is marked again. Empty otherwise.
	 */
	static FString StillPastTheThresholdLineIn(const UObject* WorldContext, const UCataclysmEmpireRun* Run);
};
