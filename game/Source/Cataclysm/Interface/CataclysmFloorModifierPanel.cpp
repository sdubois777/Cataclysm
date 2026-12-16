// Copyright Stephen Dubois. All Rights Reserved.

#include "Interface/CataclysmFloorModifierPanel.h"

#include "Blueprint/SlateBlueprintLibrary.h"
#include "Components/ScrollBox.h"
#include "Components/TextBlock.h"
#include "Dungeon/CataclysmDungeonModifierTable.h"

void UCataclysmFloorModifierPanel::NativeConstruct()
{
	Super::NativeConstruct();

	// NEVER IN THE WAY OF A CLICK. See the header: this is drawn over the game
	// while it is played, and a panel that caught the mouse would stop
	// click-to-move working wherever it sits.
	SetVisibility(ESlateVisibility::HitTestInvisible);

	Redraw();
}

void UCataclysmFloorModifierPanel::SetFloorModifiers(
	const TArray<FName>& RowKeys, int32 InFloorNumber,
	const TMap<FName, FString>& LiveCounts, const FString& InScoreLine)
{
	const int32 NewFloorNumber = FMath::Max(1, InFloorNumber);

	// A NEW FLOOR STARTS AT THE TOP OF THE LIST. A refresh of the same floor -- a live count moving, which happens
	// on a blow -- keeps the place, so the list does not jump while the player reads it.
	if (NewFloorNumber != FloorNumber || RowKeys != ShownRowKeys)
	{
		ListOffset = 0.0f;
		if (ModifierBox != nullptr)
		{
			ModifierBox->ScrollToStart();
		}
	}
	ShownRowKeys = RowKeys;

	FloorNumber = NewFloorNumber;
	ScoreLine = InScoreLine;
	Lines = UCataclysmFloorModifierPanelLayout::LinesFor(
		RowKeys, UCataclysmDungeonModifierTable::LoadDungeonModifierTable(),
		LiveCounts); // A panel's: what each row is counting. Tested, issue #1841.
	Redraw();
}

void UCataclysmFloorModifierPanel::Redraw()
{
	if (HeadingLabel != nullptr)
	{
		// THE MODIFIERS ONLY: the corrupted double's line is no modifier, and nor is the Cataclysm Boss's or a Rift's.
		// Issues #2688, #1324 and #51.
		int32 Modifiers = 0;
		for (const FCataclysmFloorModifierLine& Line : Lines)
		{
			Modifiers += (Line.bIsTheConsumptionDouble || Line.bIsTheCataclysmBoss || Line.bIsTheRiftAltars
						  || Line.bIsTheFloorBoss)
				? 0
				: 1;
		}
		HeadingLabel->SetText(FText::FromString(
			UCataclysmFloorModifierPanelLayout::HeadingFor(FloorNumber, Modifiers)));
	}

	if (ModifierBox == nullptr)
	{
		return;
	}

	ModifierBox->ClearChildren();
	Rows.Reset();

	// THE DUNGEON'S SCORE BESIDE THE PLAYER'S, FIRST, since issue #2824.
	if (!ScoreLine.IsEmpty())
	{
		AddRow(ScoreLine, NameFontSize, /*bDim=*/false);
	}

	for (const FCataclysmFloorModifierLine& Line : Lines)
	{
		const bool bDim = !Line.bIsTheConsumptionDouble && !Line.bIsTheCataclysmBoss && !Line.bIsTheRiftAltars
			&& !Line.bIsTheFloorBoss
			&& (Line.Built == ECataclysmModifierBuilt::NotBuilt || !Line.bIsARow);
		AddRow(UCataclysmFloorModifierPanelLayout::NameLineFor(Line), NameFontSize, bDim);
		if (!Line.Description.IsEmpty())
		{
			AddRow(Line.Description, DescriptionFontSize, bDim);
		}
	}
}

void UCataclysmFloorModifierPanel::AddRow(const FString& Text, int32 FontSize, bool bDim)
{
	UTextBlock* Row = NewObject<UTextBlock>(this);
	if (Row == nullptr)
	{
		return;
	}

	Row->SetText(FText::FromString(Text));

	// WRAPPED, because a description is a sentence or three and the panel is a
	// corner of the screen rather than a window.
	Row->SetAutoWrapText(true);

	FSlateFontInfo Font = Row->GetFont();
	Font.Size = FontSize;
	Row->SetFont(Font);
	Row->SetColorAndOpacity(bDim ? DimColour : RowColour);

	ModifierBox->AddChild(Row);
	Rows.Add(Row);
}

bool UCataclysmFloorModifierPanel::ScrollList(float Notches)
{
	// THE SCROLL BOX'S OWN FIGURE FOR HOW FAR IT CAN GO, which is 0 when the list fits and until it has been laid out.
	float End = 0.0f;
	if (ScrollableLengthForTest.IsSet())
	{
		End = ScrollableLengthForTest.GetValue();
	}
	else if (ModifierBox != nullptr)
	{
		End = ModifierBox->GetScrollOffsetOfEnd();
	}

	const float Next = UCataclysmFloorModifierPanelLayout::ScrolledListOffset(ListOffset, Notches, End);
	if (FMath::IsNearlyEqual(Next, ListOffset))
	{
		return false; // It fits, or it is already at that end: the turn is the camera's.
	}
	ListOffset = Next;
	if (ModifierBox != nullptr)
	{
		ModifierBox->SetScrollOffset(ListOffset);
	}
	return true;
}

bool UCataclysmFloorModifierPanel::CursorIsOverList(const FVector2D& ViewportPoint) const
{
	if (ModifierBox == nullptr || !IsInViewport())
	{
		return false;
	}
	FVector2D Absolute = FVector2D::ZeroVector;
	USlateBlueprintLibrary::ScreenToWidgetAbsolute(const_cast<UCataclysmFloorModifierPanel*>(this), ViewportPoint,
												   Absolute, /*bIncludeWindowPosition=*/false);
	const FGeometry& Geometry = ModifierBox->GetCachedGeometry();
	return !FVector2D(Geometry.GetLocalSize()).IsNearlyZero() && Geometry.IsUnderLocation(Absolute);
}
