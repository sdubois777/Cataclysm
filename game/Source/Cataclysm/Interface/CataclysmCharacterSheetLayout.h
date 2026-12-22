// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "Character/CataclysmClassStats.h"
#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "CataclysmCharacterSheetLayout.generated.h"

struct FCataclysmPowerBreakdown;

class UAbilitySystemComponent;

/**
 * The five groups the character sheet is divided into.
 *
 * NOT INVENTED HERE. `STAT_GROUPS` in `sim/cataclysm_sim/character.py` already
 * divides the sheet's stats into exactly these five, in this order, and its own
 * comment says they follow the way `game/Config/Tags/CataclysmTags.ini` groups
 * its `Stat.*` tags. A screen that grouped them differently would be a third
 * opinion about a question already answered twice.
 *
 * SPELLED `Defence` AND `Offence` HERE AND `Defense` AND `Offense` THERE. The
 * model is written in American spelling throughout and this project's prose is
 * not. `HeadingFor` below is what a player reads and it uses the project's
 * spelling; `ModelGroupName` gives the model's, so the test that compares the
 * two lists has something to compare.
 */
UENUM(BlueprintType)
enum class ECataclysmSheetGroup : uint8
{
	/** What the character has a pool of: health, mana, energy shield, resource. */
	Resource	= 0		UMETA(DisplayName = "Resource"),

	/** What comes back on its own, and what is taken from a hit dealt. */
	Recovery	= 1		UMETA(DisplayName = "Recovery"),

	/** What happens to a hit arriving, including the eight resistances. */
	Defence		= 2		UMETA(DisplayName = "Defence"),

	/** What the character's own hits do. */
	Offence		= 3		UMETA(DisplayName = "Offence"),

	/** Movement, cooldowns and what drops. */
	Utility		= 4		UMETA(DisplayName = "Utility"),
};

/**
 * One row of the character sheet: a name, a number, and an optional remark.
 *
 * THREE FIELDS AND NOT ONE STRING, so the Widget Blueprint can put the number
 * in its own column and draw the remark dimmer, and so a test can check the
 * number without matching the words around it.
 *
 * THE REMARK IS WHERE A STAT SAYS WHAT IT MEANS. "20%" beside "Block chance"
 * does not tell a player that a block removes half a hit rather than all of it,
 * and the rule that armour never removes more than 75% cannot be read off the
 * armour figure at all.
 */
USTRUCT(BlueprintType)
struct CATACLYSM_API FCataclysmStatLine
{
	GENERATED_BODY()

	/** What a player calls it: "Armour", "War resistance". */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Character")
	FString Name;

	/** The figure, already carrying its unit: "1240", "20.0%", "4.0 m/s". */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Character")
	FString Value;

	/** What the figure means, or empty when the figure speaks for itself. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Character")
	FString Note;

	FCataclysmStatLine() = default;

	FCataclysmStatLine(FString InName, FString InValue, FString InNote = FString())
		: Name(MoveTemp(InName))
		, Value(MoveTemp(InValue))
		, Note(MoveTemp(InNote))
	{
	}

	/** The three run together, for a log line or a test failure message. */
	FString AsLine() const;
};

/**
 * What the character sheet says, worked out without drawing anything.
 *
 * WHY IT IS A SEPARATE CLASS FROM THE WIDGET, which is the reason
 * `UCataclysmEmpireMapLayout` and `UCataclysmPassiveTreeLayout` are separate
 * from their widgets: the automation test command in `tools/unreal_build.py`
 * passes `-nullrhi`, so nothing that reaches the screen can be watched by a
 * test. Every word below is decided from an ability system component and a
 * difficulty tier, so all of it is covered while the drawing stays uncovered.
 *
 * THE LIST OF STATS IS THE MODEL'S LIST, NOT A NEW ONE. There are 46 stats on
 * this project's character sheet and which 46 has been settled for a long time:
 * `sim/cataclysm_sim/character.py` holds them in `STAT_GROUPS`, and the
 * automation test `Cataclysm.Attributes.CharacterSheetIsComplete` counts the
 * attribute sets against that number and names every attribute deliberately
 * left off. Sixteen attributes carry a comment saying in as many words that
 * they are NOT on the character sheet. This class reads the same 46, and one row
 * more stands beside them since 2026-12-21: attack damage (`RowsIn`).
 * `tools/tests/test_the_character_sheet_shows_the_model_stats.py` fails if the
 * two lists ever disagree.
 *
 * WHAT IT DOES NOT DO. It does not decide whether the result is legible, it
 * does not lay anything out in pixels -- unlike the empire map's layout class,
 * because a sheet is a list and a list needs no arithmetic to place -- and it
 * cannot tell anybody whether the sheet is useful to play with. Somebody has to
 * look. Issue #1233.
 */
UCLASS()
class CATACLYSM_API UCataclysmCharacterSheetLayout : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	/** How many stats the sheet holds. Forty-six. */
	static int32 SheetStatCount();

	/**
	 * The kills, as the sheet's header line shows them: "Kills this run 12
	 * Kills 340". Issue #1833, the kill counter. Counts rather than stats, so
	 * not lines of the stat list, whose 46 the model pins.
	 */
	static FString KillsLine(int32 RunKills, int32 LifetimeKills);

	/** The player's Power Score on the sheet's status line: "Power Score 4,745". Issue #2824. */
	static FString PowerScoreLine(int32 Score);

	/**
	 * What hovering the status line says of the score: the tier range it falls in (design section XII, from
	 * `UCataclysmPowerScore::TierAnchors`), then each of the four terms, rounded to a whole number, with its weight
	 * beside it. "Power Score 4,745, in tier 7's range of 4,058 to 5,120." -- or "above tier 8's range, which ends at
	 * 6,327." -- then "From level: 633 (10 a level)", "From gear: 2,950 (2 a rarity step of each piece, times 1 + its
	 * gear level)", "From gems: 1,000 (5 a rarity step of each socketed gem)", "From resistances: 162 (1 a resistance
	 * percent, up to 70)". Issue #2824; THE WEIGHTS SINCE ISSUE #2853, the owner's plain numbers of 2026-11-24, read
	 * from `UCataclysmPowerScore`.
	 */
	static FString PowerScoreTooltip(const FCataclysmPowerBreakdown& Breakdown);

	/**
	 * Worn Residue against the Consumption Threshold of the tier being played, as the sheet's status line shows it:
	 * "Worn Residue 2150 of 2400 (tier 2)". Issue #1251. The design asks for the sum at all times; THE THRESHOLD BESIDE
	 * IT is the coordinating session's judgement (2026-11-01), which the owner can change at the launch check: the sum
	 * alone does not say how near the character is to being consumed.
	 */
	static FString WornResidueLine(float WornResidue, int32 DifficultyTier, float IgnoredShare = 0.0f);

	/**
	 * "Marked: crossed the Consumption Threshold" for a marked character, and nothing for one that is not. Issue #2688.
	 * IT SAYS WHAT HAPPENED AND PROMISES NOTHING: the double that hunts a marked character is #2688's second slice.
	 */
	static FString ConsumptionMarkLine(bool bMarked);

	/** The five groups, in the order they are shown. */
	static const TArray<ECataclysmSheetGroup>& Groups();

	/** The heading a player reads above a group. */
	UFUNCTION(BlueprintPure, Category = "Cataclysm|Character")
	static FString HeadingFor(ECataclysmSheetGroup Group);

	/**
	 * The name `sim/cataclysm_sim/character.py` gives this group.
	 *
	 * FOR THE TEST THAT COMPARES THE TWO LISTS AND FOR NOTHING ELSE. No player
	 * ever reads it.
	 */
	static FString ModelGroupName(ECataclysmSheetGroup Group);

	/** The stats in one group, named as the model and the class tables name
	 *  them: `max_health`, `armor`, `resistance_war`. */
	static const TArray<FString>& StatsIn(ECataclysmSheetGroup Group);

	/** All 46, in group order. */
	static const TArray<FString>& SheetStats();

	/**
	 * The stats one group's rows show, in order: `StatsIn`'s, and attack damage after the last of the Offence group's.
	 *
	 * ATTACK DAMAGE IS NOT ONE OF THE 46, because it is the weapon's and not the character's. It has a row since
	 * 2026-12-21, the coordinating session's ruling, because a weapon's upgrades raise it and nothing else on the screen
	 * showed that they did. `SheetStats` leaves it out, so the item comparison says what it said, the hit included.
	 */
	static TArray<FString> RowsIn(ECataclysmSheetGroup Group);

	/** What a player calls one stat. "armor" becomes "Armour". */
	UFUNCTION(BlueprintPure, Category = "Cataclysm|Character")
	static FString NameFor(const FString& Stat);

	/**
	 * One row of the sheet.
	 *
	 * SAFE WITH NO ABILITY SYSTEM COMPONENT, which is what a screen opened
	 * before a character exists has. Every figure reads zero and the row is
	 * still named, so the sheet has the shape it will have rather than being
	 * empty.
	 *
	 * @param DifficultyTier  what the armour figure and the resistance penalty
	 *                        are worked out against. Both change with it and
	 *                        neither can be stated without one.
	 */
	static FCataclysmStatLine LineFor(const FString& Stat,
									  const UAbilitySystemComponent* ASC,
									  int32 DifficultyTier);

	/**
	 * The one figure a row of the sheet is about, as a number. Issue #832: the tooltip's comparison reads the
	 * character's totals through this, so a figure it says will change is the figure the sheet shows.
	 *
	 * A POOL'S MAXIMUM, not what is in it, because what is in it is not a total gear changes. A RESISTANCE'S HELD
	 * FIGURE, the generic share and the type's own as a blow reads them, before the tier's penalty. COOLDOWN
	 * REDUCTION'S SHOWN PERCENTAGE, not the sum of increases the attribute holds. Every other stat its attribute, with
	 * what the refresh could not fold into it. `LineFor` reads each of these through this function, and
	 * `Cataclysm.CharacterSheet.EveryRowShowsTheFigureAComparisonReads` holds every row to it.
	 *
	 * Zero with no ability system component, as every row reads.
	 */
	static float FigureFor(const FString& Stat, const UAbilitySystemComponent* ASC);

	/** A figure as the sheet writes it: with a percent sign for a percentage stat, plain otherwise, and no unit. */
	static FString FigureText(const FString& Stat, float Figure);

	/**
	 * What hovering a row of the sheet says: the figure, its base, every modifier counted in it with what gives it, and the
	 * sum. 2026-12-21, for the owner's two questions: whether the empire upgrade tree is applied (2026-12-03), and whether
	 * an item's upgrades raised the stats (2026-11-19).
	 *
	 * WORKED OUT FROM WHAT THE LAST REFRESH RECORDED (`UCataclysmAbilitySystemComponent::GetStatInputs`), through the
	 * same pipeline and for the same moment as the row's own figure, so the sum is the figure. Where it is not -- a limit,
	 * a debuff written onto the attribute -- the text says that something acts after the sum.
	 *
	 * AN ITEM'S LINE NAMES ITS UPGRADE LEVEL AND WHAT IT WOULD GIVE AT +0. A MODIFIER THE FIGURE LEAVES OUT, because it is
	 * for certain skills or a certain moment, is listed apart. A STAT THE EMPIRE UPGRADE TREE CAN RAISE says that the tree
	 * counts only inside a dungeon, unless a line of the tree's is already there.
	 */
	static FString SourcesTooltipFor(const FString& Stat, const UAbilitySystemComponent* ASC);

	/** What gave one modifier on `Stat`, in a player's words: "your Helm +5", "the passive Thick Hide". */
	static FString SourceWords(const FString& Stat, const FCataclysmStatModifier& Modifier);

	/** Every row in one group: one line for each stat of `RowsIn`. */
	static TArray<FCataclysmStatLine> LinesIn(ECataclysmSheetGroup Group,
											  const UAbilitySystemComponent* ASC,
											  int32 DifficultyTier);

	// ----------------------------------------------------------------------
	// The eight attributes, which are not sheet stats
	// ----------------------------------------------------------------------

	/**
	 * One row per attribute, showing the points spent in it.
	 *
	 * SEPARATE FROM THE 46 BECAUSE AN ATTRIBUTE IS NOT ONE OF THEM. The sheet
	 * stats are what the character's numbers ARE; the eight attributes are what
	 * a player SPENDS to move them, and `Cataclysm.Attributes.CharacterSheetIsComplete`
	 * counts the primary attribute set separately for the same reason. Issue
	 * #50 is the allocation; issue #1233 is the sheet.
	 */
	static TArray<FCataclysmStatLine> AttributeLines(
		const FCataclysmAttributePoints& Points);

	/**
	 * What hovering an attribute's button says: what a point gives, how an increase works, and what this character's
	 * points give now. Issue #2815, the owner, 2026-11-21: "do attributes actually do anything? I've forgotten what each
	 * one is supposed to do so I can't tell in game since they don't have descriptions".
	 *
	 * THE PER-POINT LINE IS WRITTEN FROM THE ROWS THE GAME APPLIES, `DT_Attributes` and `DT_MinionScaling`, in their
	 * order, so the words cannot disagree with the effect. THE "NOW" LINES are the sheet's own figure for each stat
	 * (`FigureFor`) and the same figure with the attribute's increase taken out, worked out from the stat's recorded
	 * base and modifiers (`UCataclysmAbilitySystemComponent::GetStatInputs`) through `UCataclysmStatPipeline::Evaluate`
	 * with and without the modifiers whose source is the attribute. A stat with no base and no flat amount gets a line
	 * saying the attribute does nothing to it yet, which the owner ruled on 2026-11-21 is how such a part is explained.
	 *
	 * @param Attribute  as `FCataclysmAttributePoints::Names` spells it, "spirit".
	 * @param SpentPoints  the points the player spent in it; the attribute's value on `ASC` is what the stats read, and
	 *                     the difference is named as coming from items.
	 */
	static FString AttributeTooltipFor(const FString& Attribute, const UAbilitySystemComponent* ASC,
									   int32 SpentPoints);

	/** The tooltip's per-point line for one attribute, "Each point: ...". Issue #2815. */
	static FString AttributePerPointText(const FString& Attribute);

	/** What one attribute's tooltip calls a stat: the sheet's name in lower case, but "damage over time tick rate" for
	 *  `dot_frequency`, whose sheet name does not read inside a sentence. Issue #2815. */
	static FString AttributeStatWords(const FString& Stat);

	/** The tooltip's fixed sentence on how an increase works. Issue #2815. */
	static const TCHAR* AttributeIncreaseSentence;

	/** "3 points to spend", "No points to spend". */
	UFUNCTION(BlueprintPure, Category = "Cataclysm|Character")
	static FString UnspentPointsText(int32 Unspent);

	// ----------------------------------------------------------------------
	// Figures
	// ----------------------------------------------------------------------

	/**
	 * A plain figure, with a decimal place only when it needs one.
	 *
	 * SO 606 HEALTH IS NOT "606.0" AND 4.2 SECONDS IS NOT "4". A sheet holding
	 * both large whole pools and small fractions cannot use one number of
	 * decimal places for all of them.
	 */
	UFUNCTION(BlueprintPure, Category = "Cataclysm|Character")
	static FString Number(float Value);

	/** The same, with a percent sign. */
	UFUNCTION(BlueprintPure, Category = "Cataclysm|Character")
	static FString Percent(float Value);

	/**
	 * The note beside the energy shield's line while a temporary absorb is held, or empty. The project owner,
	 * 2026-10-07: it is separate from the energy shield. A note and not a line of its own, for the reason health's
	 * reserved note gives: the sheet's lines are the simulation's list.
	 */
	static FString TemporaryAbsorbNote(float Held);

	/**
	 * Whether this stat is read as a percentage.
	 *
	 * PER STAT AND NOT BY GUESSING FROM THE NAME. Which of the 46 are
	 * percentages is a fact about the design, recorded in the attribute set
	 * headers and in `DEFAULT_STAT_LINE`, and a name-shaped guess gets
	 * `spell_damage` and `armor` wrong in opposite directions.
	 */
	static bool IsPercentage(const FString& Stat);
};
