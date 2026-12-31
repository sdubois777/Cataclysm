// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Styling/SlateTypes.h"

class UBorder;
class UButton;
class UCanvasPanel;
class UCheckBox;
class UEditableTextBox;
class UTextBlock;
class UVerticalBox;
class UWidget;
class UWidgetTree;

/**
 * HOW THE FRONT END LOOKS: the list of characters, the new-character screen, the change-look screen and the choices of a look. Every
 * color and size those screens share stands here once. A dark, warm ground with old gold, so that the figure is the brightest thing
 * in the picture; the game's other screens keep the forge's look (`CataclysmCraftingLook`).
 *
 * The two screens that have a Widget Blueprint take their widgets from it and are laid out by their C++, so a size is changed here
 * and the asset stays as it is. Every figure is a look, and a judgement.
 */
namespace CataclysmFrontEndLook
{
	/** Words, in Slate points. */
	constexpr float TitlePoints = 24.0f;
	constexpr float NamePoints = 16.0f;
	constexpr float StrongPoints = 20.0f;
	constexpr float WordPoints = 12.0f;
	constexpr float SmallPoints = 10.0f;

	/** What `UCataclysmChoiceButton::SetLabelScale` is told for `WordPoints`: `WBP_ChoiceButton` was made with 16. */
	constexpr float ChoiceWordScale = WordPoints / 16.0f;

	/** Between two groups of choices, between a heading and its choices, and between two choices. */
	constexpr float PartGapPx = 16.0f;
	constexpr float HeadingGapPx = 5.0f;
	constexpr float CellGapPx = 4.0f;

	/** A button among choices, the one strong button of a screen, and the small one under it. */
	constexpr float ButtonHeightPx = 40.0f;
	constexpr float StrongHeightPx = 56.0f;
	constexpr float QuietHeightPx = 32.0f;
	constexpr float QuietWidthPx = 160.0f;

	/** The gold line at a column's inner edge. */
	constexpr float EdgePx = 2.0f;

	/** The list of characters: its width, a character's row, and the space under it. */
	constexpr float ListWidthPx = 1200.0f;
	constexpr float RowHeightPx = 44.0f;
	constexpr float RowGapPx = 6.0f;

	/** A column's ground, nearly black and warm; the stage's dark shows through it a little. */
	FLinearColor Ground();
	/** The thin lines and the strong button's frame. */
	FLinearColor OldGold();
	/** A chosen thing, the choice buttons' own gold (`UCataclysmChoiceButton::ChosenColour`). */
	FLinearColor Chosen();
	FLinearColor Ink();
	FLinearColor Grey();
	/** A button's face, under the cursor, pressed, and its frame. */
	FLinearColor Lift();
	FLinearColor PlainHover();
	FLinearColor Panel();
	FLinearColor Edge();
	/** A slider's handle. */
	FLinearColor Material();

	/** A choice's button: framed in gold when it is chosen. */
	FButtonStyle Cell(const FLinearColor& Normal, const FLinearColor& Hovered, bool bChosen, const FMargin& Inside);

	/** The ground of a column or of a page. */
	void DressGround(UBorder& Column, const FMargin& Inside);

	/** The gold line at the inner edge of a column `Width` wide at the left or right side of `Root`. */
	void AddEdge(UWidgetTree& Tree, UCanvasPanel& Root, float Width, bool bRight);

	UTextBlock* AddWords(UWidgetTree& Tree, const FString& Text, float Points, const FLinearColor& Colour);

	/** Dresses words the asset made. */
	void DressWords(UTextBlock& Words, float Points, const FLinearColor& Colour);

	/** A small grey heading over a group, `Above` under what came before it. Returns the words beside it, for what is chosen. */
	UTextBlock* AddHeading(UWidgetTree& Tree, UVerticalBox& Column, const FString& Name, float Above);

	/** `What` under the rest of `Column`, held `Height` high. */
	void AddHeld(UWidgetTree& Tree, UVerticalBox& Column, UWidget& What, float Height);

	/** What is left of `Column`'s height, free: what is added after it stands at the foot. */
	void AddTheRest(UWidgetTree& Tree, UVerticalBox& Column);

	/** The screen's one strong button, and its words. Grey while it cannot be pressed. */
	void DressStrong(UButton* Button, bool bCanBePressed = true);

	/** A button that stands behind the strong one. */
	void DressQuiet(UButton* Button);

	/** `Strong` high and across the whole column, and `Quiet` small in its middle under it. */
	void AddTheFoot(UWidgetTree& Tree, UVerticalBox& Column, UButton& Strong, UButton& Quiet);

	/** A box a name is typed into: dark, light words, a grey hint. */
	void DressNameBox(UEditableTextBox& Box);

	/** A box with a check mark. */
	void DressCheckBox(UCheckBox& Box);
}
