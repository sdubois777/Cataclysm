// Copyright Stephen Dubois. All Rights Reserved.

#include "Interface/CataclysmCraftActionRow.h"

#include "Components/HorizontalBoxSlot.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/Widget.h"
#include "Interface/CataclysmCraftingLook.h"
#include "Interface/CataclysmForgeLayout.h"

void UCataclysmCraftActionRow::SetRow(const FCataclysmCraftRow& Row)
{
	Material = UCataclysmForgeLayout::RowMaterialText(Row.Cost);
	Gold = UCataclysmForgeLayout::RowGoldText(Row.Cost);
	Days = UCataclysmForgeLayout::RowDaysText(Row.Cost);
	Reason = Row.Cost.bCosted && !Row.Cost.bPossible ? Row.Cost.Refusal : FString();
	// A ROW OF THE ADD-AN-AFFIX LIST (2026-12-18): its note in the material column's place and no cost, greyed when it
	// cannot be chosen.
	// AND AN ACTION THAT CANNOT BE DONE NOW, whose reason may stand once over a group of rows (CHANGE BASE, 2026-12-30).
	bGreyed = Row.bGreyed || (Row.Cost.bCosted && !Row.Cost.bPossible);
	bAcrossTheColumns = Row.bAcrossTheColumns;
	if (!Row.Note.IsEmpty() || Row.bGreyed)
	{
		Material = Row.Note;
		Gold.Reset();
		Days.Reset();
		Reason.Reset();
	}
	SetChoice(Row.ButtonName, FText::FromString(Row.Label), Row.bChosen, /*bAvailable*/ true);
}

FString UCataclysmCraftActionRow::ActionShown() const
{
	return ChoiceLabel ? ChoiceLabel->GetText().ToString() : FString();
}

FString UCataclysmCraftActionRow::MaterialShown() const
{
	return MaterialLabel ? MaterialLabel->GetText().ToString() : FString();
}

FString UCataclysmCraftActionRow::GoldShown() const
{
	return GoldLabel ? GoldLabel->GetText().ToString() : FString();
}

FString UCataclysmCraftActionRow::DaysShown() const
{
	return DaysLabel ? DaysLabel->GetText().ToString() : FString();
}

FString UCataclysmCraftActionRow::ReasonShown() const
{
	return ReasonLabel ? ReasonLabel->GetText().ToString() : FString();
}

bool UCataclysmCraftActionRow::IsReasonShown() const
{
	return ReasonLabel != nullptr && ReasonLabel->GetVisibility() != ESlateVisibility::Collapsed
		&& ReasonLabel->GetVisibility() != ESlateVisibility::Hidden;
}

FLinearColor UCataclysmCraftActionRow::ActionColourShown() const
{
	return ChoiceLabel ? ChoiceLabel->GetColorAndOpacity().GetSpecifiedColor() : FLinearColor::Transparent;
}

bool UCataclysmCraftActionRow::IsGroundShown() const
{
	return RowGround != nullptr && RowGround->GetVisibility() != ESlateVisibility::Hidden
		&& RowGround->GetVisibility() != ESlateVisibility::Collapsed;
}

void UCataclysmCraftActionRow::GiveTheColumnsRoomToTheWords()
{
	// EACH COLUMN IS A SIZE BOX OF A FIXED WIDTH round its words (`cost_column` in the generator).
	for (UTextBlock* const Empty : {GoldLabel.Get(), DaysLabel.Get()})
	{
		if (USizeBox* const Column = Empty ? Cast<USizeBox>(Empty->GetParent()) : nullptr)
		{
			Column->SetVisibility(ESlateVisibility::Collapsed);
		}
	}
	if (USizeBox* const Column = MaterialLabel ? Cast<USizeBox>(MaterialLabel->GetParent()) : nullptr)
	{
		Column->ClearWidthOverride();
		if (UHorizontalBoxSlot* const Place = Cast<UHorizontalBoxSlot>(Column->Slot))
		{
			Place->SetPadding(FMargin(Material.IsEmpty() ? 0.0f : CataclysmCraftingLook::NoteGapPx, 0.0f, 0.0f, 0.0f));
		}
	}
}

void UCataclysmCraftActionRow::RefreshDisplay()
{
	namespace Look = CataclysmCraftingLook;
	Super::RefreshDisplay();
	// THE WORDS AND COLUMNS KEPT CLEAR OF THE SCROLL BAR, INSIDE THE GROUND, which keeps the list's whole width
	// (2026-12-18). The column header over the rows takes the same (`UCataclysmForgeWidget::RefreshDisplay`).
	UCataclysmForgeLayout::InsetFromScrollBar(RowLines, Look::ActionPaddingXPx);
	if (bAcrossTheColumns)
	{
		GiveTheColumnsRoomToTheWords();
	}

	// THE WORDS IN THE INK, chosen or not, as the mocks draw them: the waiting row is marked by its ground. GREYED, with
	// its columns, when the action cannot be done now (`.act.off`); the columns are otherwise the material colour.
	const bool bRefused = !Reason.IsEmpty() || bGreyed;
	if (ChoiceLabel)
	{
		ChoiceLabel->SetColorAndOpacity(FSlateColor(bRefused ? Look::Greyed() : Look::Ink()));
	}
	const FLinearColor ColumnColour = bRefused ? Look::Greyed() : Look::Material();
	for (const TPair<UTextBlock*, FString>& Column :
		 {TPair<UTextBlock*, FString>(MaterialLabel, Material), TPair<UTextBlock*, FString>(GoldLabel, Gold),
		  TPair<UTextBlock*, FString>(DaysLabel, Days)})
	{
		if (Column.Key)
		{
			Column.Key->SetText(FText::FromString(Column.Value));
			Column.Key->SetColorAndOpacity(FSlateColor(ColumnColour));
		}
	}
	if (ReasonLabel)
	{
		ReasonLabel->SetText(FText::FromString(Reason));
		ReasonLabel->SetVisibility(!Reason.IsEmpty() ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	}
	if (RowGround)
	{
		RowGround->SetVisibility(IsChosen() ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Hidden);
	}
}
