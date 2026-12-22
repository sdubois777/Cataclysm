// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "Blueprint/UserWidget.h"
#include "CoreMinimal.h"
#include "Interface/CataclysmCharacterSheetLayout.h"
#include "Player/CataclysmBuildRespec.h"
#include "CataclysmCharacterSheetWidget.generated.h"

class UAbilitySystemComponent;
class UButton;
class UCataclysmChoiceButton;
class UPanelWidget;
class UTextBlock;

/**
 * What the character actually has: 46 stats, and the eight attributes a player
 * spends points into.
 *
 * WHY IT EXISTS. Nothing in this game showed a player a single stat. Not
 * health, not armour, not resistance, and not the difficulty tier's resistance
 * penalty, whose entire purpose is to tell a player they need more resistance.
 * `Cataclysm.ShowResistances` printed eight lines to the console and that was
 * the whole of it. Issue #1233.
 *
 * AND WHY IT SPENDS POINTS AS WELL AS SHOWING THEM. Until this screen,
 * `Cataclysm.SpendAttributePoint` was the only way to spend an attribute point
 * in this game. A player who levelled up could not act on it without opening
 * the console. Issue #50. SINCE 2026-12-21 ITS RESPEC BUTTON GIVES THEM ALL BACK
 * for days of the run (`PressRespec`).
 *
 * THE LAYOUT IS IN A WIDGET BLUEPRINT AND THE LOGIC IS HERE, which is what
 * `docs/DECISIONS.md` decided on 2026-08-24 and how every screen in this project
 * is built. `tools/generate_interface_assets.py` writes the first version of
 * `WBP_CharacterSheet` and refuses to touch it afterwards, so a designer owns
 * how it looks and this file owns what it says.
 *
 * WHERE THE WORDS ARE DECIDED. `UCataclysmCharacterSheetLayout`, for the reason
 * `UCataclysmEmpireMapLayout` exists: the automation test command passes
 * `-nullrhi` and draws nothing, so anything that reaches the screen cannot be
 * watched by a test. Which stats appear, in which group, and what each row says
 * are all covered there; **whether the result is legible is not, and no test on
 * this project can tell anyone that.**
 *
 * WHAT IT DOES NOT DO YET:
 *
 *   - **It does not show Worn Residue, and the design says it should.**
 *     `docs/Cataclysm_GDD_v2.md` says Worn Residue "is shown on the character
 *     sheet at all times". It is not one of the 46 stats and correctly so -- it
 *     is a sum over equipped items rather than a stat with a baseline -- but
 *     nothing in the game computes that sum at all, so there is no figure to
 *     show. Issue #1251.
 *   - **Its armour penetration row shows one of the four rows that grant the
 *     stat.** The row reads the attribute, which is worked out with no skill
 *     tags and no condition holding. So "Your skills ignore 10%-25% of enemy
 *     armor" shows, and the other three -- "Your traps ignore 20%-40% of enemy
 *     armor" (scoped to traps), "Your first hit against each enemy ignores all
 *     armor" (conditioned) and `Ravager_keystone_b_kA` (scoped and
 *     conditioned) -- apply where a hit is priced and not here. Issue #1252.
 *   - **It does not show where a stat came from.** A player can read that they
 *     have 40% critical strike chance and not which piece of gear supplied it.
 *     `UCataclysmStatPipeline` knows; nothing asks it. Issue #1233 does not ask
 *     for this and it is the obvious next thing.
 *   - **It cannot take one point back**, only all of them, as the design has it.
 *
 * C opens and closes it, in both control schemes, since 2026-11-19 (ruled by the
 * project owner, issue #2770), and so does `Cataclysm.CharacterSheet`; both call
 * `ACataclysmPlayerController::ToggleCharacterSheet`. Until then only the
 * console command reached it.
 */
UCLASS()
class CATACLYSM_API UCataclysmCharacterSheetWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	//~ UUserWidget
	virtual void NativeConstruct() override;
	//~ End UUserWidget

	/**
	 * Reads the character again and rewrites every row.
	 *
	 * SAFE TO CALL WITH NO CHARACTER. Every figure reads zero and every row is
	 * still named, so a screen opened before a character exists shows the shape
	 * of the sheet rather than an empty panel.
	 */
	UFUNCTION(BlueprintCallable, Category = "Cataclysm|Character")
	void Refresh();

	/**
	 * Spend one point into an attribute, named as `FCataclysmAttributePoints::Names` names it, and rewrite the sheet.
	 * What an attribute's button does. PUBLIC SO A TEST CAN PRESS IT, `UCataclysmPassiveTreeWidget::TouchNode`'s reason.
	 *
	 * @return false, spending nothing, when it was refused; `RefusalText` then says why
	 */
	UFUNCTION(BlueprintCallable, Category = "Cataclysm|Character")
	bool SpendInto(const FString& Attribute);

	/**
	 * A press of the Respec button (`FCataclysmRespecButton`): the first asks, naming the days and the dungeons whose
	 * timers run out within them; the second gives every attribute point back and takes the days off the run. Spending a
	 * point, or closing the sheet, cancels it. `RefusalText` says what either has to say. 2026-12-21.
	 *
	 * @return true only on the press that respecced
	 */
	UFUNCTION(BlueprintCallable, Category = "Cataclysm|Character")
	bool PressRespec();

	/** Whether the Respec button is waiting for its second press. */
	UFUNCTION(BlueprintPure, Category = "Cataclysm|Character")
	bool IsAwaitingTheSecondRespecPress() const { return RespecPresses.IsAwaitingTheSecondPress(); }

	/** What the Respec button says. */
	UFUNCTION(BlueprintPure, Category = "Cataclysm|Character")
	FText RespecText() const { return RespecPresses.Label(Points()); }

	/** The character being shown, or null. */
	UFUNCTION(BlueprintPure, Category = "Cataclysm|Character")
	UAbilitySystemComponent* ShownAbilitySystem() const;

	// ----------------------------------------------------------------------
	// Test seams
	// ----------------------------------------------------------------------

	/**
	 * The character to show when there is no owning player to ask.
	 *
	 * A HEADLESS TEST HAS NO PLAYER CONTROLLER AND NO PAWN, so without this seam
	 * the screen would have nothing to read and every test of it would be a test
	 * of the empty case. `UCataclysmEmpireMapWidget::SetRunForTests` is the same
	 * seam for the same reason.
	 */
	void SetAbilitySystemForTests(UAbilitySystemComponent* ASC);

	/** The player state to spend from and respec when there is no owning player, for the reason above. 2026-12-21. */
	void SetPlayerStateForTests(class ACataclysmPlayerState* InState);

	/**
	 * The difficulty tier to work the armour and resistance rows out against.
	 *
	 * A HEADLESS TEST HAS NO WORLD WITH A GAME MODE IN IT, and the tier is asked
	 * of the world rather than stored on the character. Zero means nothing was
	 * said, and the tier the game reports is used.
	 */
	void SetDifficultyTierForTests(int32 Tier);

	/** The tier the rows were worked out against. */
	int32 ShownDifficultyTier() const;

	/** How many stat rows are on the screen. */
	int32 RowCount() const { return StatRows.Num(); }

	/** What one row says, or empty when there is no such row. */
	FString RowText(int32 Index) const;

	/** What the two labels say, for a test that cannot read the screen. */
	FString StatusText() const;
	FString PointsText() const;

	/** Why the last click did nothing, or what the Respec button has to say; with or without a label to write it in. */
	const FString& RefusalText() const { return LastRefusal; }

protected:
	/** The heading: which class, and what level. */
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> StatusLabel;

	/** How many attribute points are waiting to be spent. */
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> PointsLabel;

	/** Why the last click did nothing, when it did nothing. */
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> RefusalLabel;

	/** Gives every attribute point back for days of the run, on its second press. 2026-12-21. */
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UButton> RespecButton;

	/** What the Respec button says: its days, and whether it waits for a second press. */
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> RespecLabel;

	/**
	 * Where the eight attributes go, one button each.
	 *
	 * A PANEL AND NOT EIGHT NAMED SLOTS, for the reason the character creator
	 * holds a panel rather than fourteen weapon buttons: the eight names come
	 * from `FCataclysmAttributePoints::Names`, and a Blueprint holding eight
	 * hand-placed buttons would have to be edited the day a ninth is added.
	 */
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UPanelWidget> AttributeBox;

	/**
	 * Where the 46 stat rows and the five headings go.
	 *
	 * A SCROLL BOX IN THE BLUEPRINT, because 51 lines do not fit a window. This
	 * is typed as the general panel so that whoever opens the designer may
	 * change it to a vertical box or a wrap box without breaking the bind.
	 */
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UPanelWidget> StatBox;

	/** The screen's heading. Optional, because a heading is decoration. */
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> TitleLabel;

	/** What one attribute button is drawn as. Soft, for the reason the empire
	 *  overview's is. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Cataclysm|Character")
	TSoftClassPtr<UCataclysmChoiceButton> ChoiceButtonClass =
		TSoftClassPtr<UCataclysmChoiceButton>(FSoftObjectPath(
			TEXT("/Game/Interface/WBP_ChoiceButton.WBP_ChoiceButton_C")));

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Cataclysm|Character")
	FText Title = NSLOCTEXT("Cataclysm", "CharacterSheetTitle", "Character");

	/**
	 * How the rows this screen builds are drawn.
	 *
	 * FOUR PROPERTIES RATHER THAN A STYLE IN THE BLUEPRINT, and it is not a
	 * shortcut. The 51 rows are made at run time, and a text block made in C++
	 * carries the ENGINE's defaults -- 24 point black -- rather than anything
	 * the designer set, because there is no placed widget for them to inherit
	 * from. Exposing them here is what puts the look back in the Blueprint's
	 * hands, which is the arrangement `docs/DECISIONS.md` chose on 2026-08-24.
	 *
	 * THE DEFAULTS ARE THE INVENTORY SCREEN'S INK, from
	 * `UCataclysmInventoryScreen::InkHex` by way of
	 * `tools/generate_interface_assets.py`, so an unedited sheet does not read
	 * as part of a different game.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Cataclysm|Character")
	int32 RowFontSize = 15;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Cataclysm|Character")
	int32 HeadingFontSize = 22;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Cataclysm|Character")
	FSlateColor RowColour =
		FSlateColor(FLinearColor(0.961f, 0.941f, 0.918f, 1.0f));

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Cataclysm|Character")
	FSlateColor HeadingColour =
		FSlateColor(FLinearColor(0.961f, 0.941f, 0.918f, 1.0f));

private:
	/** Makes one button per attribute. Called once, when the screen is built. */
	void BuildAttributeButtons();

	/** Writes every stat row, replacing whatever was there. */
	void WriteStatRows();

	/** Writes the heading, the point count and each attribute button. */
	void WriteStatus();

	/** One row into `StatBox`, as a text block. */
	void AddRow(const FString& Text, bool bIsHeading);

	UFUNCTION()
	void HandleAttributeClicked(FName Value);

	/** Bound to the Respec button. */
	UFUNCTION()
	void HandleRespecClicked();

	/** The attribute a button stands for, or empty. */
	FString AttributeForButton(FName Value) const;

	/** The player state holding the points, or null. */
	class ACataclysmPlayerState* Points() const;

	/** The Respec button's two presses. */
	FCataclysmRespecButton RespecPresses = FCataclysmRespecButton(ECataclysmBuildRespec::AttributePoints);

	/** What `RefusalLabel` says. */
	FString LastRefusal;

	/** One button per attribute, in the order `Names` gives them. */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UCataclysmChoiceButton>> AttributeButtons;

	/** One text block per row, headings included. */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UTextBlock>> StatRows;

	/** The character supplied by a test. See `SetAbilitySystemForTests`. */
	UPROPERTY(Transient)
	TObjectPtr<UAbilitySystemComponent> AbilitySystemForTests;

	/** The player state supplied by a test. See `SetPlayerStateForTests`. */
	UPROPERTY(Transient)
	TObjectPtr<class ACataclysmPlayerState> PlayerStateForTests;

	/** See `SetDifficultyTierForTests`. Zero means nothing was said. */
	int32 DifficultyTierForTests = 0;
};
