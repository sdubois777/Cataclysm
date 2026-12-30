// Copyright Stephen Dubois. All Rights Reserved.

#include "Interface/CataclysmCharacterSheetWidget.h"
#include "Items/CataclysmMawGear.h"

#include "AbilitySystemComponent.h"
#include "Components/Button.h"
#include "Components/PanelWidget.h"
#include "Components/TextBlock.h"
#include "Interface/CataclysmChoiceButton.h"
#include "Items/CataclysmEquipmentComponent.h"
#include "Items/CataclysmWearing.h"
#include "Player/CataclysmGameMode.h"
#include "Player/CataclysmPlayerState.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "Player/CataclysmPowerScore.h"

namespace
{
	/** The name an attribute's button carries. The attribute, written out. */
	FName AttributeButtonName(const FString& Attribute)
	{
		return FName(*Attribute);
	}
}

// ---------------------------------------------------------------------------
// Building and rewriting
// ---------------------------------------------------------------------------

void UCataclysmCharacterSheetWidget::NativeConstruct()
{
	Super::NativeConstruct();

	if (TitleLabel)
	{
		TitleLabel->SetText(Title);
	}

	if (RespecButton)
	{
		RespecButton->OnClicked.AddUniqueDynamic(this, &UCataclysmCharacterSheetWidget::HandleRespecClicked);
	}
	// A RESPEC BEING ASKED ABOUT WHEN THE SHEET WAS CLOSED IS NOT STILL ASKED when it opens: this runs at every opening.
	if (RespecPresses.IsAwaitingTheSecondPress())
	{
		RespecPresses.Cancel();
		LastRefusal.Reset();
	}

	Refresh();
	UCataclysmChoiceButton::GiveEveryButtonThePlainFace(*this);
}

void UCataclysmCharacterSheetWidget::Refresh()
{
	if (AttributeButtons.IsEmpty())
	{
		BuildAttributeButtons();
	}

	WriteStatRows();
	WriteStatus();
}

UAbilitySystemComponent* UCataclysmCharacterSheetWidget::ShownAbilitySystem() const
{
	// THE GAME'S OWN CHARACTER FIRST, ALWAYS. The test seam is only reached when
	// there is no owning player state at all, which is the case a headless test
	// is in and nothing in a running game ever is.
	if (const ACataclysmPlayerState* State = Points())
	{
		if (UAbilitySystemComponent* ASC = State->GetAbilitySystemComponent())
		{
			return ASC;
		}
	}

	return AbilitySystemForTests;
}

void UCataclysmCharacterSheetWidget::SetAbilitySystemForTests(
	UAbilitySystemComponent* ASC)
{
	AbilitySystemForTests = ASC;
}

void UCataclysmCharacterSheetWidget::SetPlayerStateForTests(ACataclysmPlayerState* InState)
{
	PlayerStateForTests = InState;
}

void UCataclysmCharacterSheetWidget::SetDifficultyTierForTests(int32 Tier)
{
	DifficultyTierForTests = Tier;
}

int32 UCataclysmCharacterSheetWidget::ShownDifficultyTier() const
{
	// WHAT A TEST SAID IT IS, BEFORE ANYTHING ELSE, for the reason the empire
	// overview's panel size seam exists: a headless test has no world with a
	// game mode in it, so the tier would be the same number for ever and no test
	// could make the resistance penalty move. Zero means nothing was said.
	if (DifficultyTierForTests > 0)
	{
		return DifficultyTierForTests;
	}

	return ACataclysmGameMode::DifficultyTierIn(this);
}

ACataclysmPlayerState* UCataclysmCharacterSheetWidget::Points() const
{
	// THE OWNING PLAYER'S FIRST, ALWAYS, as `ShownAbilitySystem` has it.
	ACataclysmPlayerState* Own = GetOwningPlayerState<ACataclysmPlayerState>();
	return Own != nullptr ? Own : PlayerStateForTests.Get();
}

// ---------------------------------------------------------------------------
// The stat rows
// ---------------------------------------------------------------------------

void UCataclysmCharacterSheetWidget::AddRow(const FString& Text, bool bIsHeading, const FString& ToolTip)
{
	if (StatBox == nullptr)
	{
		return;
	}

	UTextBlock* Row = NewObject<UTextBlock>(this);
	if (Row == nullptr)
	{
		return;
	}

	Row->SetText(FText::FromString(Text));

	// THE LOOK COMES FROM PROPERTIES THE BLUEPRINT SETS, and it has to. A text
	// block made here rather than placed in the designer carries the engine's
	// own defaults, which are small and nearly black -- invisible on this
	// project's nearly black panel. Every screen that builds its children at run
	// time has this problem; the empire overview and the passive tree avoid it
	// by copying a Widget Blueprint, and a row of words is not worth a Blueprint
	// of its own.
	FSlateFontInfo Font = Row->GetFont();
	Font.Size = bIsHeading ? HeadingFontSize : RowFontSize;
	Row->SetFont(Font);
	Row->SetColorAndOpacity(bIsHeading ? HeadingColour : RowColour);

	// VISIBLE, SAID HERE RATHER THAN LEFT TO THE ENGINE'S DEFAULT, because a widget the mouse cannot hit shows no tooltip.
	if (!ToolTip.IsEmpty())
	{
		Row->SetVisibility(ESlateVisibility::Visible);
		Row->SetToolTipText(FText::FromString(ToolTip));
	}

	StatBox->AddChild(Row);
	StatRows.Add(Row);
}

void UCataclysmCharacterSheetWidget::WriteStatRows()
{
	if (StatBox == nullptr)
	{
		return;
	}

	// EVERY ROW REPLACED RATHER THAN EDITED. The sheet is 52 lines and it is
	// rewritten only when the screen is opened, so there is nothing to gain from
	// keeping the old ones and a real cost to getting the pairing wrong.
	StatBox->ClearChildren();
	StatRows.Reset();

	const UAbilitySystemComponent* ASC = ShownAbilitySystem();
	const int32 Tier = ShownDifficultyTier();

	for (const ECataclysmSheetGroup Group : UCataclysmCharacterSheetLayout::Groups())
	{
		AddRow(UCataclysmCharacterSheetLayout::HeadingFor(Group), /*bIsHeading*/ true);

		// ONE LINE FOR EACH STAT OF THE GROUP, IN ITS ORDER, and where that stat comes from on hover. 2026-12-21.
		const TArray<FString> Stats = UCataclysmCharacterSheetLayout::RowsIn(Group);
		const TArray<FCataclysmStatLine> Lines = UCataclysmCharacterSheetLayout::LinesIn(Group, ASC, Tier);
		for (int32 Index = 0; Index < Lines.Num(); ++Index)
		{
			AddRow(Lines[Index].AsLine(), /*bIsHeading*/ false,
				   UCataclysmCharacterSheetLayout::SourcesTooltipFor(Stats[Index], ASC));
		}
	}
}

// ---------------------------------------------------------------------------
// The eight attributes
// ---------------------------------------------------------------------------

void UCataclysmCharacterSheetWidget::BuildAttributeButtons()
{
	if (AttributeBox == nullptr)
	{
		return;
	}

	TSubclassOf<UCataclysmChoiceButton> ButtonClass =
		ChoiceButtonClass.LoadSynchronous();
	if (!ButtonClass)
	{
		return;
	}

	for (const FString& Attribute : FCataclysmAttributePoints::Names())
	{
		UCataclysmChoiceButton* Button =
			CreateWidget<UCataclysmChoiceButton>(this, ButtonClass);
		if (!Button)
		{
			continue;
		}

		Button->OnChoiceClicked.AddDynamic(
			this, &UCataclysmCharacterSheetWidget::HandleAttributeClicked);

		AttributeBox->AddChild(Button);
		AttributeButtons.Add(Button);
	}
}

void UCataclysmCharacterSheetWidget::WriteStatus()
{
	const ACataclysmPlayerState* State = Points();
	const int32 Unspent = State ? State->AttributePointsUnspent() : 0;

	if (StatusLabel)
	{
		// AND THE KILLS, which are counts rather than stats and so are not
		// lines of the sheet's stat list. Issue #1833, the kill counter.
		// AND WORN RESIDUE AGAINST THE TIER'S THRESHOLD, from the worn items as they are now: it is computed, never
		// stored. Issue #1251. Rewritten whenever the sheet is, which is when it opens and after an attribute is spent;
		// the sheet does not listen to equipment changes, so an equip made while it stays open shows at the next open.
		const APawn* Pawn = GetOwningPlayerPawn();
		const UCataclysmEquipmentComponent* Equipment =
			Pawn ? Pawn->FindComponentByClass<UCataclysmEquipmentComponent>() : nullptr;
		// AND THE CONSUMPTION MARK, only when the character carries it. Issue #2688.
		const FString Mark = UCataclysmCharacterSheetLayout::ConsumptionMarkLine(State && State->IsMarkedByConsumption());
		// AND THE POWER SCORE, read from the character as it is now, its four terms on hover. Issue #2824.
		const FCataclysmPowerBreakdown Power =
			UCataclysmPowerScore::LiveBreakdownOf(Cast<ACataclysmPlayerCharacter>(Pawn));
		// VISIBLE, because a text block does not take the mouse by default and then shows no hover text, as the rows above are.
		StatusLabel->SetVisibility(ESlateVisibility::Visible);
		StatusLabel->SetToolTipText(FText::FromString(UCataclysmCharacterSheetLayout::PowerScoreTooltip(Power)));
		StatusLabel->SetText(FText::FromString(FString::Printf(
			TEXT("Level %d   Difficulty tier %d   %s   %s   %s%s%s"),
			State ? State->GetCharacterLevel() : 0, ShownDifficultyTier(),
			*UCataclysmCharacterSheetLayout::PowerScoreLine(Power.Total),
			*UCataclysmCharacterSheetLayout::KillsLine(
				State ? State->GetRunKills() : 0,
				State ? State->GetLifetimeKills() : 0),
			*UCataclysmCharacterSheetLayout::WornResidueLine(
				Equipment ? UCataclysmWearing::CountedWornResidue(Equipment, Equipment->WornResidue()) : 0.0f,
				ShownDifficultyTier(), UCataclysmWearing::IgnoredWornResidueShare(Equipment)),
			Mark.IsEmpty() ? TEXT("") : TEXT("   "), *Mark)));
	}

	if (PointsLabel)
	{
		PointsLabel->SetText(FText::FromString(
			UCataclysmCharacterSheetLayout::UnspentPointsText(Unspent)));
	}

	if (RefusalLabel)
	{
		RefusalLabel->SetText(FText::FromString(LastRefusal));
	}

	if (RespecLabel)
	{
		RespecLabel->SetText(RespecText());
	}

	const TArray<FString> Names = FCataclysmAttributePoints::Names();

	for (int32 Index = 0; Index < AttributeButtons.Num(); ++Index)
	{
		UCataclysmChoiceButton* Button = AttributeButtons[Index];
		if (!Button || !Names.IsValidIndex(Index))
		{
			continue;
		}

		// WITH WHAT THE MAW ATE, while it counts (2026-12-22): what the attribute does is worked out from both.
		const int32 Points = State ? State->AttributePointsThatCount().PointsIn(Names[Index]) : 0;

		// UNAVAILABLE WHEN THERE IS NOTHING TO SPEND, rather than hidden. A
		// player with no points still has to be able to read what they have put
		// into each attribute, and a list that changed length as points were
		// earned would move every button under the cursor.
		Button->SetChoice(AttributeButtonName(Names[Index]),
						  // WHAT THE MAW ATE IS SAID APART FROM WHAT WAS SPENT (2026-12-22).
						  FText::FromString(UCataclysmMawGear::SheetText(State, Names[Index])),
						  /*bChosen*/ Points > 0,
						  /*bAvailable*/ Unspent > 0);

		// AND WHAT THE ATTRIBUTE DOES, ON HOVER: per point, and what these points give now. Issue #2815. Written
		// whenever the sheet is, so a spend moves the figures with it.
		Button->SetToolTipText(FText::FromString(UCataclysmCharacterSheetLayout::AttributeTooltipFor(
			Names[Index], ShownAbilitySystem(), Points)));
	}
}

void UCataclysmCharacterSheetWidget::HandleAttributeClicked(FName Value)
{
	const FString Attribute = AttributeForButton(Value);
	if (!Attribute.IsEmpty())
	{
		SpendInto(Attribute);
	}
}

bool UCataclysmCharacterSheetWidget::SpendInto(const FString& Attribute)
{
	// ANY OTHER PRESS CANCELS A RESPEC BEING ASKED ABOUT.
	RespecPresses.Cancel();
	LastRefusal.Reset();

	// THE PLAYER STATE REFUSES AND SAYS WHY, and this screen shows that reason
	// rather than inventing one. `SpendAttributePoints` is refused rather than
	// clamped on purpose, so the two possible refusals -- an unknown attribute
	// and not enough points -- read differently.
	ACataclysmPlayerState* State = Points();
	bool bSpent = false;
	if (State == nullptr)
	{
		LastRefusal = TEXT("There is no character to spend a point on.");
	}
	else
	{
		bSpent = State->SpendAttributePoints(Attribute, 1, LastRefusal);
	}

	// THE WHOLE SHEET AND NOT ONLY THE BUTTON. An attribute point moves the
	// stats it scales, which is the entire reason a player spends one, and a
	// screen that showed the new point count beside the old health total would
	// be worse than one that showed neither.
	Refresh();
	return bSpent;
}

void UCataclysmCharacterSheetWidget::HandleRespecClicked()
{
	PressRespec();
}

bool UCataclysmCharacterSheetWidget::PressRespec()
{
	const bool bRespecced = RespecPresses.Press(Points(), LastRefusal);
	Refresh();
	return bRespecced;
}

FString UCataclysmCharacterSheetWidget::AttributeForButton(FName Value) const
{
	for (const FString& Attribute : FCataclysmAttributePoints::Names())
	{
		if (AttributeButtonName(Attribute) == Value)
		{
			return Attribute;
		}
	}

	return FString();
}

// ---------------------------------------------------------------------------
// What a test can read
// ---------------------------------------------------------------------------

FString UCataclysmCharacterSheetWidget::RowText(int32 Index) const
{
	if (!StatRows.IsValidIndex(Index) || StatRows[Index] == nullptr)
	{
		return FString();
	}

	return StatRows[Index]->GetText().ToString();
}

FString UCataclysmCharacterSheetWidget::RowToolTip(int32 Index) const
{
	const UTextBlock* Row = StatRows.IsValidIndex(Index) ? StatRows[Index].Get() : nullptr;
	return Row && Row->GetVisibility() == ESlateVisibility::Visible ? Row->GetToolTipText().ToString() : FString();
}

FString UCataclysmCharacterSheetWidget::StatusText() const
{
	return StatusLabel ? StatusLabel->GetText().ToString() : FString();
}

FString UCataclysmCharacterSheetWidget::PointsText() const
{
	return PointsLabel ? PointsLabel->GetText().ToString() : FString();
}
