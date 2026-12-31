// Copyright Stephen Dubois. All Rights Reserved.

#include "Interface/CataclysmFrontEndLook.h"

#include "Blueprint/WidgetTree.h"
#include "Brushes/SlateColorBrush.h"
#include "Brushes/SlateNoResource.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/ButtonSlot.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/CheckBox.h"
#include "Components/EditableTextBox.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Image.h"
#include "Components/SizeBox.h"
#include "Components/Spacer.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Styling/UMGCoreStyle.h"

namespace CataclysmFrontEndLook
{
	FLinearColor Ground() { return FLinearColor(0.012f, 0.011f, 0.010f, 0.9f); }
	FLinearColor OldGold() { return FLinearColor::FromSRGBColor(FColor(165, 125, 70)); }
	FLinearColor Chosen() { return FLinearColor(1.0f, 0.85f, 0.45f, 1.0f); }
	FLinearColor Ink() { return FLinearColor::FromSRGBColor(FColor(240, 234, 224)); }
	FLinearColor Grey() { return FLinearColor::FromSRGBColor(FColor(152, 143, 130)); }
	FLinearColor Lift() { return FLinearColor::FromSRGBColor(FColor(32, 28, 24)); }
	FLinearColor PlainHover() { return FLinearColor::FromSRGBColor(FColor(50, 43, 35)); }
	FLinearColor Panel() { return FLinearColor::FromSRGBColor(FColor(18, 16, 14)); }
	FLinearColor Edge() { return FLinearColor::FromSRGBColor(FColor(74, 65, 53)); }
	FLinearColor Material() { return FLinearColor::FromSRGBColor(FColor(196, 184, 164)); }

	FButtonStyle Cell(const FLinearColor& Normal, const FLinearColor& Hovered, bool bChosen, const FMargin& Inside)
	{
		const FLinearColor Frame = bChosen ? Chosen() : Edge();
		const float FramePx = bChosen ? 2.0f : 1.0f;
		const auto Framed = [&Frame, FramePx](const FLinearColor& Colour)
		{ return FSlateRoundedBoxBrush(FSlateColor(Colour), 2.0f, FSlateColor(Frame), FramePx); };
		FButtonStyle Style;
		Style.SetNormal(Framed(Normal));
		Style.SetHovered(Framed(Hovered));
		Style.SetPressed(Framed(Panel()));
		Style.SetDisabled(Framed(Normal));
		Style.SetNormalPadding(Inside);
		Style.SetPressedPadding(Inside);
		return Style;
	}

	void DressGround(UBorder& Column, const FMargin& Inside)
	{
		Column.SetBrush(FSlateColorBrush(FLinearColor::White));
		Column.SetBrushColor(Ground());
		Column.SetPadding(Inside);
	}

	void AddEdge(UWidgetTree& Tree, UCanvasPanel& Root, float Width, bool bRight)
	{
		UImage* Line = Tree.ConstructWidget<UImage>();
		Line->SetBrush(FSlateColorBrush(OldGold()));
		Line->SetVisibility(ESlateVisibility::HitTestInvisible);
		UCanvasPanelSlot* LineSlot = Root.AddChildToCanvas(Line);
		const float Side = bRight ? 1.0f : 0.0f;
		LineSlot->SetAnchors(FAnchors(Side, 0.0f, Side, 1.0f));
		LineSlot->SetAlignment(FVector2D(Side, 0.0));
		LineSlot->SetOffsets(FMargin(bRight ? EdgePx - Width : Width - EdgePx, 0.0f, EdgePx, 0.0f));
	}

	void DressWords(UTextBlock& Words, float Points, const FLinearColor& Colour)
	{
		Words.SetFontSize(Points);
		Words.SetColorAndOpacity(FSlateColor(Colour));
	}

	UTextBlock* AddWords(UWidgetTree& Tree, const FString& Text, float Points, const FLinearColor& Colour)
	{
		UTextBlock* Words = Tree.ConstructWidget<UTextBlock>();
		Words->SetText(FText::FromString(Text));
		DressWords(*Words, Points, Colour);
		return Words;
	}

	UTextBlock* AddHeading(UWidgetTree& Tree, UVerticalBox& Column, const FString& Name, float Above)
	{
		UHorizontalBox* Row = Tree.ConstructWidget<UHorizontalBox>();
		Row->AddChildToHorizontalBox(AddWords(Tree, Name, WordPoints, Grey()));
		UTextBlock* Value = AddWords(Tree, FString(), WordPoints, Ink());
		Row->AddChildToHorizontalBox(Value)->SetPadding(FMargin(8.0f, 0.0f, 0.0f, 0.0f));
		Column.AddChildToVerticalBox(Row)->SetPadding(FMargin(0.0f, Above, 0.0f, HeadingGapPx));
		return Value;
	}

	void AddHeld(UWidgetTree& Tree, UVerticalBox& Column, UWidget& What, float Height)
	{
		USizeBox* Room = Tree.ConstructWidget<USizeBox>();
		Room->SetHeightOverride(Height);
		Room->SetContent(&What);
		Column.AddChildToVerticalBox(Room);
	}

	void AddTheRest(UWidgetTree& Tree, UVerticalBox& Column)
	{
		Column.AddChildToVerticalBox(Tree.ConstructWidget<USpacer>())->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
	}

	/** A button's face, and the look of its words in its middle. */
	static void Dress(UButton* Button, const FButtonStyle& Style, float Points, const FLinearColor& Colour)
	{
		if (!Button)
		{
			return;
		}
		Button->SetStyle(Style);
		Button->SetBackgroundColor(FLinearColor::White);
		if (UTextBlock* Words = Cast<UTextBlock>(Button->GetContent()))
		{
			DressWords(*Words, Points, Colour);
			if (UButtonSlot* Inside = Cast<UButtonSlot>(Words->Slot))
			{
				Inside->SetHorizontalAlignment(HAlign_Center);
				Inside->SetVerticalAlignment(VAlign_Center);
			}
		}
	}

	void DressStrong(UButton* Button, bool bCanBePressed)
	{
		const auto Framed = [](const FColor& Face, const FLinearColor& Frame)
		{ return FSlateRoundedBoxBrush(FSlateColor(FLinearColor::FromSRGBColor(Face)), 2.0f, FSlateColor(Frame), 2.0f); };
		FButtonStyle Style = Cell(Lift(), PlainHover(), /*bChosen=*/false, FMargin(16.0f, 4.0f));
		Style.SetNormal(Framed(FColor(46, 34, 18), OldGold()));
		Style.SetHovered(Framed(FColor(72, 53, 27), Chosen()));
		Style.SetPressed(Framed(FColor(30, 22, 12), OldGold()));
		Dress(Button, Style, StrongPoints, bCanBePressed ? Chosen() : Grey());
	}

	void DressQuiet(UButton* Button)
	{
		Dress(Button, Cell(Panel(), Lift(), /*bChosen=*/false, FMargin(12.0f, 2.0f)), WordPoints, Grey());
	}

	void AddTheFoot(UWidgetTree& Tree, UVerticalBox& Column, UButton& Strong, UButton& Quiet)
	{
		AddHeld(Tree, Column, Strong, StrongHeightPx);
		USizeBox* Small = Tree.ConstructWidget<USizeBox>();
		Small->SetHeightOverride(QuietHeightPx);
		Small->SetWidthOverride(QuietWidthPx);
		Small->SetContent(&Quiet);
		UVerticalBoxSlot* SmallSlot = Column.AddChildToVerticalBox(Small);
		SmallSlot->SetHorizontalAlignment(HAlign_Center);
		SmallSlot->SetPadding(FMargin(0.0f, 10.0f, 0.0f, 0.0f));
	}

	void DressNameBox(UEditableTextBox& Box)
	{
		const auto Framed = [](const FLinearColor& Frame)
		{ return FSlateRoundedBoxBrush(FSlateColor(Panel()), 2.0f, FSlateColor(Frame), 1.0f); };
		FEditableTextBoxStyle Style = Box.GetWidgetStyle();
		Style.SetBackgroundImageNormal(Framed(Edge()));
		Style.SetBackgroundImageHovered(Framed(Grey()));
		Style.SetBackgroundImageFocused(Framed(OldGold()));
		Style.SetBackgroundImageReadOnly(Framed(Edge()));
		Style.SetBackgroundColor(FSlateColor(FLinearColor::White));
		Style.SetForegroundColor(FSlateColor(Ink()));
		Style.SetFocusedForegroundColor(FSlateColor(Ink()));
		Style.SetPadding(FMargin(12.0f, 6.0f));
		// THE GAME'S FONT, as every line of these screens has it.
		FSlateFontInfo Font = GetDefault<UTextBlock>()->GetFont();
		Font.Size = 14.0f;
		Style.SetFont(Font);
		Box.SetWidgetStyle(Style);
	}

	void DressCheckBox(UCheckBox& Box)
	{
		constexpr float BoxPx = 22.0f;
		const auto Framed = [](const FLinearColor& Face, const FLinearColor& Frame)
		{ return FSlateRoundedBoxBrush(FSlateColor(Face), 2.0f, FSlateColor(Frame), 1.0f, FVector2D(BoxPx, BoxPx)); };
		// THE ENGINE'S CHECK MARK, white, which every packaged game carries.
		FSlateBrush Mark = FUMGCoreStyle::Get().GetWidgetStyle<FCheckBoxStyle>("Menu.Check").CheckedImage;
		Mark.TintColor = FSlateColor(Chosen());
		const FSlateNoResource Nothing;
		FCheckBoxStyle Style = Box.GetWidgetStyle();
		Style.SetCheckBoxType(ESlateCheckBoxType::CheckBox);
		Style.SetBackgroundImage(Framed(Panel(), Grey()));
		Style.SetBackgroundHoveredImage(Framed(PlainHover(), OldGold()));
		Style.SetBackgroundPressedImage(Framed(Panel(), OldGold()));
		Style.SetUncheckedImage(Nothing).SetUncheckedHoveredImage(Nothing).SetUncheckedPressedImage(Nothing);
		Style.SetCheckedImage(Mark).SetCheckedHoveredImage(Mark).SetCheckedPressedImage(Mark);
		// THE MARK IS TINTED WITH THE BOX'S FOREGROUND besides, so that stays white in every state.
		const FSlateColor White(FLinearColor::White);
		Style.SetForegroundColor(White).SetHoveredForegroundColor(White).SetPressedForegroundColor(White);
		Style.SetCheckedForegroundColor(White).SetCheckedHoveredForegroundColor(White).SetCheckedPressedForegroundColor(White);
		Style.SetPadding(FMargin(10.0f, 0.0f, 0.0f, 0.0f));
		Box.SetWidgetStyle(Style);
	}
}
