// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "Blueprint/UserWidget.h"
#include "CoreMinimal.h"
#include "Interface/CataclysmFloorModifierPanelLayout.h"
#include "CataclysmFloorModifierPanel.generated.h"

class UScrollBox;
class UTextBlock;

/**
 * The dungeon modifiers in force on the floor being walked, shown in a corner of
 * the screen while the player walks it. Issue #41.
 *
 * WHY IT EXISTS. No screen named a dungeon's modifiers before this. The only
 * place they appeared was a count and a danger total in `Cataclysm.ShowEmpire`,
 * so a player on a floor could not tell what it carried or whether any of it did
 * anything. See `UCataclysmFloorModifierPanelLayout` for what each line says.
 *
 * THE LAYOUT IS IN A WIDGET BLUEPRINT AND THE LOGIC IS HERE, the arrangement
 * every screen in this project uses since `docs/DECISIONS.md`'s entry of
 * 2026-08-24. `tools/generate_interface_assets.py` writes the first version of
 * `WBP_FloorModifiers` and refuses to touch it afterwards.
 *
 * IT NEVER TAKES A CLICK. It sits over the game while the player plays, and a
 * panel that caught the mouse would stop click-to-move working wherever it is
 * drawn. `NativeConstruct` makes it invisible to hit tests.
 *
 * SO THE MOUSE WHEEL IS BROUGHT TO IT BY THE CONTROLLER, since 2026-12-14. Being
 * invisible to hit tests, the panel receives no wheel event of its own, and the
 * owner could not scroll to a second modifier. `ACataclysmPlayerController::
 * WheelTurned` asks `CursorIsOverList` and, when it is, `ScrollList`; only a
 * wheel turn the list does not take goes on to zoom the camera. The inventory
 * screen's presses are routed the same way (`TabUnderCursor`). Making the scroll
 * box hit-testable instead was rejected: it could take a right-button press,
 * which is the Heavy skill, wherever the panel is drawn.
 *
 * SHOWN BY `ACataclysmPlayerController::ShowFloorModifiers`, which the dungeon
 * game mode calls whenever a floor begins. A floor with no modifiers hides it.
 */
UCLASS()
class CATACLYSM_API UCataclysmFloorModifierPanel : public UUserWidget
{
	GENERATED_BODY()

public:
	//~ UUserWidget
	virtual void NativeConstruct() override;
	//~ End UUserWidget

	/**
	 * Which modifiers to list, and which floor they are on. Redraws.
	 *
	 * NO LONGER `BlueprintCallable`, AND THAT IS A REAL CHANGE RATHER THAN A
	 * TIDY-UP. Unreal's reflection does not accept a default argument of a map
	 * type, and the count has to be optional so that every caller without one
	 * stays unchanged. Measured before dropping it: no asset under `game/Content`
	 * names this function -- 118 content assets are in git, so that is a real
	 * absence and not an empty search -- and no `BlueprintCallable` function in
	 * this module takes a map, so there is no precedent to follow either.
	 * Put it back with a Blueprint-friendly overload if a Blueprint ever needs it.
	 *
	 * @param RowKeys     `FCataclysmFloorBrief::Modifiers`
	 * @param FloorNumber counted from 1
	 * @param LiveCounts  what each row is counting now, by row key. Defaulted
	 *                    empty; see `FCataclysmFloorModifierLine::LiveCount`
	 */
	void SetFloorModifiers(const TArray<FName>& RowKeys, int32 FloorNumber,
						   const TMap<FName, FString>& LiveCounts =
							   TMap<FName, FString>(),
						   const FString& InScoreLine = FString());

	/** The Dungeon Score and Power Score line the panel shows first, or empty. Issue #2824. */
	const FString& ShownScoreLine() const { return ScoreLine; }

	/** What the panel is showing, for a test that cannot read the screen. */
	const TArray<FCataclysmFloorModifierLine>& ShownLines() const { return Lines; }

	/** Which floor the panel is showing. */
	int32 ShownFloorNumber() const { return FloorNumber; }

	/**
	 * Moves the list by a turn of the wheel, and says whether it moved.
	 *
	 * FALSE WHEN THE LIST FITS ITS BOX OR IS ALREADY AT THAT END, so the caller
	 * zooms the camera with the turn instead, as it did before the list could
	 * scroll. See `UCataclysmFloorModifierPanelLayout::ScrolledListOffset`.
	 *
	 * @param Notches the wheel's turn; positive is forward, which moves the list up
	 */
	bool ScrollList(float Notches);

	/** Whether a point in the viewport, in pixels, lies on the list. False until the panel has been drawn. */
	bool CursorIsOverList(const FVector2D& ViewportPoint) const;

	/**
	 * How far the list is scrolled, in Slate units, as this panel last set it.
	 *
	 * THE PANEL'S OWN RECORD AND NOT THE SCROLL BOX'S, because the panel is the
	 * only thing that scrolls the list -- the box takes no input -- and a test
	 * has no drawn scroll box to read.
	 */
	float ShownListOffset() const { return ListOffset; }

	/**
	 * For automation tests: how far the list could scroll, standing in for the
	 * scroll box's own figure, which a list that was never laid out does not
	 * have. Nothing in the game calls it.
	 */
	void SetScrollableLengthForTest(float Length) { ScrollableLengthForTest = Length; }

protected:
	/** "Floor 5: 2 dungeon modifiers". */
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> HeadingLabel;

	/**
	 * Where one name line and one description line per modifier go.
	 *
	 * A SCROLL BOX IN THE BLUEPRINT, because a Sacrificial dungeon at difficulty
	 * tier 8 carries sixteen modifiers and their descriptions do not fit a
	 * corner of the screen.
	 *
	 * BOUND AS A SCROLL BOX SINCE 2026-12-14, not as any panel, because
	 * `ScrollList` scrolls it. `WBP_FloorModifiers` already held one.
	 */
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UScrollBox> ModifierBox;

	/**
	 * How the rows are drawn.
	 *
	 * PROPERTIES RATHER THAN A STYLE IN THE BLUEPRINT, for the reason the city
	 * screen's are: the rows are made at run time and a text block made in C++
	 * carries the engine's defaults rather than anything a designer set.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Cataclysm|Dungeon")
	int32 NameFontSize = 15;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Cataclysm|Dungeon")
	int32 DescriptionFontSize = 12;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Cataclysm|Dungeon")
	FSlateColor RowColour = FSlateColor(FLinearColor(0.961f, 0.941f, 0.918f, 1.0f));

	/**
	 * What a modifier that does nothing yet is drawn in.
	 *
	 * DIMMER THAN A BUILT ONE, so a player reads it as unfinished work rather
	 * than as a rule they are failing to notice in play.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Cataclysm|Dungeon")
	FSlateColor DimColour = FSlateColor(FLinearColor(0.545f, 0.529f, 0.514f, 1.0f));

private:
	/** Writes the heading and the rows from `Lines`. */
	void Redraw();

	/** One row into `ModifierBox`, as a wrapping text block. */
	void AddRow(const FString& Text, int32 FontSize, bool bDim);

	/** What is being shown. */
	TArray<FCataclysmFloorModifierLine> Lines;

	/** Which floor it is on. */
	int32 FloorNumber = 1;

	/** See `ShownScoreLine`. */
	FString ScoreLine;

	/** The modifiers last shown, so a refresh of the same floor can be told from a new floor. */
	TArray<FName> ShownRowKeys;

	/** See `ShownListOffset`. */
	float ListOffset = 0.0f;

	/** See `SetScrollableLengthForTest`. */
	TOptional<float> ScrollableLengthForTest;

	/** One text block per row, name and description lines alike. */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UTextBlock>> Rows;
};
