// Copyright Stephen Dubois. All Rights Reserved.

#include "Interface/CataclysmInventoryWidget.h"
#include "AbilitySystem/CataclysmReadyAssets.h"
#include "AbilitySystem/CataclysmTargeting.h"
#include "AbilitySystemComponent.h"
#include "Blueprint/SlateBlueprintLibrary.h"
#include "Blueprint/WidgetTree.h"
#include "Brushes/SlateColorBrush.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Character/CataclysmComparisonStandIn.h"
#include "Character/CataclysmFigureStage.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "Components/Border.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Image.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/UniformGridPanel.h"
#include "Components/UniformGridSlot.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Engine/DataTable.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Interface/CataclysmCombatOverlay.h"
#include "Interface/CataclysmFigureArea.h"
#include "Interface/CataclysmGearPanel.h"
#include "Interface/CataclysmInventoryScreen.h"
#include "Interface/CataclysmItemComparison.h"
#include "Interface/CataclysmItemPictures.h"
#include "Interface/CataclysmItemTooltip.h"
#include "Interface/CataclysmItemTooltipPanel.h"
#include "Items/CataclysmDropRoll.h"
#include "Items/CataclysmEquipmentComponent.h"
#include "Items/CataclysmInventoryComponent.h"
#include "Items/CataclysmItem.h"
#include "Player/CataclysmGameInstance.h"

namespace
{
	using FScreen = UCataclysmInventoryScreen;

	/** The screen's own pictures, `tools/inventory_pictures.py`. */
	const TCHAR* PanelPath = TEXT("/Game/Interface/Inventory/T_Inventory_Panel.T_Inventory_Panel");
	const TCHAR* VeilPath = TEXT("/Game/Interface/Inventory/T_Inventory_Veil.T_Inventory_Veil");
	const TCHAR* GridPath = TEXT("/Game/Interface/Inventory/T_Inventory_Grid.T_Inventory_Grid");
	const TCHAR* GroundPath = TEXT("/Game/Interface/Inventory/T_Inventory_Ground.T_Inventory_Ground");
	const TCHAR* ButtonPath = TEXT("/Game/Interface/Inventory/T_Inventory_Button.T_Inventory_Button");

	/** The inside of a cell, laid over the frame's own colour. */
	FLinearColor CellInteriorColour()
	{
		return UCataclysmCombatOverlay::ColourFromHex(FScreen::CellInteriorHex);
	}

	/** The panel's edge, seen while the panel's own picture is still loading. */
	FLinearColor EdgeColour()
	{
		FLinearColor Colour = UCataclysmCombatOverlay::ColourFromHex(FScreen::PanelEdgeHex);
		Colour.A = FScreen::PanelOpacity;
		return Colour;
	}

	/** The gold, and the line under the open tab: bronze as the panel's corners. */
	const FLinearColor Bronze(0.55f, 0.35f, 0.11f);
	/** What an empty slot's picture is darkened to, and the second hand's of a two-handed weapon. */
	const FLinearColor GhostInk(0.075f, 0.085f, 0.095f, 0.85f);
	const FLinearColor OtherHandInk(0.22f, 0.22f, 0.22f, 0.85f);

	const FSlateBrush NoBrush = FSlateColorBrush(FLinearColor::Transparent);
}

struct UCataclysmInventoryWidget::FTables
{
	const UDataTable* Bases = UCataclysmItemModifiers::LoadBaseTable();
	const UDataTable* Materials = UCataclysmDropRoll::LoadCraftingMaterialTable();
	// THE TOOL TIPS' BUSINESS ALONE.
	const UDataTable* Affixes = UCataclysmDropRoll::LoadAffixTable();
	const UDataTable* Positives = UCataclysmDropRoll::LoadPositiveEnchantmentTable();
	const UDataTable* Negatives = UCataclysmDropRoll::LoadNegativeEnchantmentTable();
};

TSharedRef<SWidget> UCataclysmInventoryWidget::RebuildWidget()
{
	// WidgetTree is created by UUserWidget::Initialize, which has always run by
	// the time RebuildWidget is called. The check is for the one case it has
	// not: Super::RebuildWidget calls Initialize itself when a Blueprint
	// recompile replaced the widget in memory.
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		BuildTree();
	}

	return UCataclysmFigureArea::FitToTheScreen(*this, Super::RebuildWidget());
}

const UCataclysmInventoryComponent* UCataclysmInventoryWidget::InventoryOfThePawn() const
{
	const APawn* Pawn = GetOwningPlayerPawn();
	return Pawn ? Pawn->FindComponentByClass<UCataclysmInventoryComponent>() : nullptr;
}

void UCataclysmInventoryWidget::NativeConstruct()
{
	Super::NativeConstruct();
	ACataclysmPlayerCharacter* Player = Cast<ACataclysmPlayerCharacter>(GetOwningPlayerPawn());
	if (Player && FigureArea && !FigureStage.IsValid())
	{
		const FVector2f Size = UCataclysmGearPanel::FigurePlace().GetSize();
		FigureStage = ACataclysmFigureStage::ForAPicture(*Player, FIntPoint(FMath::RoundToInt32(Size.X), FMath::RoundToInt32(Size.Y)));
		FigureArea->UseStage(FigureStage.Get());
	}
}

void UCataclysmInventoryWidget::NativeDestruct()
{
	// THE FIGURE AND THE STAND-IN GO WITH THE SCREEN. Both are made again the next time they are needed.
	if (ACataclysmFigureStage* Stage = FigureStage.Get())
	{
		FigureArea->UseStage(nullptr);
		Stage->Destroy();
	}
	FigureStage.Reset();
	if (ACataclysmComparisonStandIn* StandIn = ComparisonStandIn.Get())
	{
		StandIn->Destroy();
	}
	ComparisonStandIn.Reset();

	Super::NativeDestruct();
}

void UCataclysmInventoryWidget::NativeTick(const FGeometry& MyGeometry,
										   float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);

	// THE PAWN IS ASKED EACH FRAME RATHER THAN REMEMBERED: a controller can possess another one.
	const UCataclysmInventoryComponent* Inventory = InventoryOfThePawn();
	UCataclysmEquipmentComponent* Equipment = nullptr;
	const UAbilitySystemComponent* Abilities = nullptr;
	if (const APawn* Pawn = GetOwningPlayerPawn())
	{
		Equipment = Pawn->FindComponentByClass<UCataclysmEquipmentComponent>();
		// THE PLAYER'S LIVES ON THE PLAYER STATE, which the targeting helper finds through the pawn.
		Abilities = UCataclysmTargeting::AbilitySystemOf(Pawn);
	}

	SinceWritten += InDeltaTime;
	Refresh(Inventory, Equipment, Abilities);
	TellOfThePieceUnderTheMouse(Inventory, Equipment, Abilities);
	PlaceHeldItem(Inventory);

	// THE FIGURE PUTS ON WHAT THE PLAYER PUTS ON.
	ACataclysmPlayerCharacter* Player = Cast<ACataclysmPlayerCharacter>(GetOwningPlayerPawn());
	if (Player && FigureStage.IsValid())
	{
		FigureStage->KeepUpWith(*Player);
	}

	// WHAT THE LAST PRESS SAID, for its seconds and then not. Issue #837, slice 3.
	if (PressLineBacking)
	{
		const UWorld* World = GetWorld();
		const bool bShown = World && FScreen::PressLineIsShown(PressLineText, PressLinePostedAt, World->GetTimeSeconds());
		PressLineBacking->SetRenderOpacity(bShown ? 1.0f : 0.0f);
	}
}

void UCataclysmInventoryWidget::ShowPressLine(const FString& Line, double Now)
{
	PressLineText = Line;
	PressLinePostedAt = Now;
	if (PressLine)
	{
		PressLine->SetText(FText::FromString(Line));
	}
}

ACataclysmComparisonStandIn* UCataclysmInventoryWidget::StandInForComparing()
{
	if (!ComparisonStandIn.IsValid())
	{
		ComparisonStandIn = ACataclysmComparisonStandIn::SpawnIn(GetWorld());
	}
	return ComparisonStandIn.Get();
}

UCanvasPanelSlot* UCataclysmInventoryWidget::PutOn(UCanvasPanel* Canvas, UWidget* Widget, const FVector2D& At, const FVector2D& SizePx,
												   int32 Above)
{
	UCanvasPanelSlot* Placed = Canvas->AddChildToCanvas(Widget);
	Placed->SetPosition(At);
	Placed->SetSize(SizePx);
	Placed->SetZOrder(Above);
	return Placed;
}

UTextBlock* UCataclysmInventoryWidget::MakeText(const TCHAR* Name, const FString& Words, int32 FontPx, const FLinearColor& Colour)
{
	UTextBlock* Text = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), Name);
	Text->SetText(FText::FromString(Words));
	Text->SetFontSize(static_cast<float>(FontPx));
	Text->SetColorAndOpacity(FSlateColor(Colour));
	return Text;
}

void UCataclysmInventoryWidget::BuildTree()
{
	// NOT HitTestInvisible, WHICH APPLIES TO THE WHOLE SUBTREE: a tool tip is only shown on a widget that takes part in hit testing.
	SetVisibility(ESlateVisibility::SelfHitTestInvisible);

	UOverlay* Root = WidgetTree->ConstructWidget<UOverlay>(
		UOverlay::StaticClass(), TEXT("Root"));
	WidgetTree->RootWidget = Root;

	// THE PANEL IN PLAIN COLOUR, under its picture: an edge, and the panel itself on top of it.
	const FVector2D PanelSize(FScreen::PanelWidthPx, FScreen::PanelHeightPx);
	USizeBox* PanelSizeBox = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("PanelSize"));
	PanelSizeBox->SetWidthOverride(FScreen::PanelWidthPx);
	PanelSizeBox->SetHeightOverride(FScreen::PanelHeightPx);
	UOverlaySlot* PanelSlot = Root->AddChildToOverlay(PanelSizeBox);
	PanelSlot->SetHorizontalAlignment(HAlign_Center);
	PanelSlot->SetVerticalAlignment(VAlign_Center);

	Panel = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(),
												 TEXT("Panel"));
	Panel->SetBrush(FSlateRoundedBoxBrush(FScreen::PanelColour(), 0.0f, EdgeColour(), 2.0f));
	Panel->SetPadding(FMargin(0.0f));
	PanelSizeBox->SetContent(Panel);

	UCanvasPanel* Board = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("Board"));
	Panel->SetContent(Board);

	PanelPicture = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(), TEXT("PanelPicture"));
	FCataclysmItemPictures::Show(PanelPicture, nullptr);
	const FVector2D Over(FScreen::PanelPictureOverPx, FScreen::PanelPictureOverPx);
	PutOn(Board, PanelPicture, -Over, PanelSize + Over * 2.0);

	// THE FIGURE, AND THE WORN GEAR ROUND IT.
	if (GetOwningPlayer())
	{
		FigureArea = CreateWidget<UCataclysmFigureArea>(this);
		const FBox2f Place = UCataclysmGearPanel::FigurePlace();
		PutOn(Board, FigureArea, FVector2D(Place.Min), FVector2D(Place.GetSize()));
		// ITS PICTURE'S EDGES GO OVER INTO THE PANEL: the panel's own stone, fading inwards.
		VeilPicture = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(), TEXT("VeilPicture"));
		FCataclysmItemPictures::Show(VeilPicture, nullptr);
		PutOn(Board, VeilPicture, FVector2D(Place.Min), FVector2D(Place.GetSize()));
	}
	GearCells.Reset();
	for (const ECataclysmGearSlot GearSlot : UCataclysmGearSlots::AllSlots())
	{
		const FCataclysmInventoryCellWidgets Widgets = MakeCell(/*bTakesPartInHitTesting=*/true);
		const FBox2f Place = UCataclysmGearPanel::PlaceOf(GearSlot);
		PutOn(Board, Widgets.Size, FVector2D(Place.Min) + 1.0, FVector2D(Place.GetSize()) - 2.0);
		GearCells.Add(Widgets);
	}

	// THE THREE TABS' NAMES OVER THE GRID, issue #2849, each with a line under it, and the gold at the right.
	UHorizontalBox* Tabs = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("Tabs"));
	TabNames.Reset();
	TabLines.Reset();
	for (const ECataclysmInventoryTab Tab : {ECataclysmInventoryTab::Gear, ECataclysmInventoryTab::Materials, ECataclysmInventoryTab::Gems})
	{
		UVerticalBox* One = WidgetTree->ConstructWidget<UVerticalBox>();
		UTextBlock* Name = MakeText(nullptr, FScreen::TabNameFor(Tab, 0), FScreen::HeaderFontPx, FScreen::InkColour());
		UBorder* Line = WidgetTree->ConstructWidget<UBorder>();
		Line->SetBrush(FSlateColorBrush(Bronze));
		Line->SetPadding(FMargin(0.0f, 2.0f, 0.0f, 0.0f));
		One->AddChildToVerticalBox(Name)->SetPadding(FMargin(2.0f, 0.0f, 2.0f, 3.0f));
		One->AddChildToVerticalBox(Line);
		Tabs->AddChildToHorizontalBox(One)->SetPadding(FMargin(0.0f, 0.0f, 34.0f, 0.0f));
		TabNames.Add(Name);
		TabLines.Add(Line);
	}
	constexpr float BagWidthPx = UCataclysmInventoryComponent::Columns * FScreen::CellPx;
	constexpr float BagHeightPx = UCataclysmInventoryComponent::Rows * FScreen::CellPx;
	PutOn(Board, Tabs, FVector2D(FScreen::BagLeftPx, 20.0f), FVector2D(BagWidthPx * 0.7f, 34.0f));
	Gold = MakeText(TEXT("Gold"), FString(), FScreen::HeaderFontPx, Bronze);
	Gold->SetJustification(ETextJustify::Right);
	PutOn(Board, Gold, FVector2D(FScreen::BagLeftPx + BagWidthPx * 0.7f, 20.0f), FVector2D(BagWidthPx * 0.3f, 30.0f));

	// THE BAG: ONE PICTURE FOR ALL ITS CELLS, and the pieces come on it as the bag has them (`RefreshPieces`).
	BagGrid = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("BagGrid"));
	PutOn(Board, BagGrid, FVector2D(FScreen::BagLeftPx, FScreen::BagTopPx), FVector2D(BagWidthPx, FScreen::PanelHeightPx - FScreen::BagTopPx));
	GridPicture = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(), TEXT("GridPicture"));
	FCataclysmItemPictures::Show(GridPicture, nullptr);
	PutOn(BagGrid, GridPicture, FVector2D::ZeroVector, FVector2D(BagWidthPx, BagHeightPx));
	Cells.Reset();
	Landing = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(), TEXT("Landing"));
	// HIDDEN BY ITS VISIBILITY AND NEVER BY AN OPACITY: a rounded box's outline keeps its own opacity whatever its widget's is
	// (`FSlateBrushOutlineSettings::bUseBrushTransparency`), and the frame stayed on the cells after the piece was put down.
	Landing->SetVisibility(ESlateVisibility::Hidden);
	PutOn(BagGrid, Landing, FVector2D::ZeroVector, FVector2D(FScreen::CellPx, FScreen::CellPx), /*Above=*/1);

	BuildFoot(Board);
	BuildStacks(Board);
	ShowTab(ECataclysmInventoryTab::Gear);

	// WHAT A PRESS SAID, above the panel. Issue #837's slice 3. In the root rather than in the panel, and drawn at no opacity until a
	// press says something; NativeTick says when.
	PressLineBacking = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("PressLineBacking"));
	PressLineBacking->SetBrush(FSlateColorBrush(FScreen::PanelColour()));
	PressLineBacking->SetPadding(FMargin(FScreen::PanelPaddingPx * 0.5f));
	PressLine = MakeText(TEXT("PressLine"), PressLineText, FScreen::HeaderFontPx, FScreen::InkColour());
	PressLine->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	PressLineBacking->SetContent(PressLine);
	PressLineBacking->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	PressLineBacking->SetRenderOpacity(0.0f);
	UOverlaySlot* PressLineSlot = Root->AddChildToOverlay(PressLineBacking);
	PressLineSlot->SetHorizontalAlignment(HAlign_Center);
	PressLineSlot->SetVerticalAlignment(VAlign_Center);
	PressLineSlot->SetPadding(FMargin(0.0f, 0.0f, 0.0f, FScreen::PanelHeightPx + 70.0f));

	// THE PIECE ON THE CURSOR, issue #878: added to the root LAST so it is drawn over the panel, pinned to the root's top left corner and
	// moved by a render translation, so following the mouse never lays anything out again.
	HeldCell = MakeCell(/*bTakesPartInHitTesting=*/false);
	UOverlaySlot* CursorCellSlot = Root->AddChildToOverlay(HeldCell.Size);
	CursorCellSlot->SetHorizontalAlignment(HAlign_Left);
	CursorCellSlot->SetVerticalAlignment(VAlign_Top);
	HeldCell.Size->SetRenderOpacity(0.0f);
}

void UCataclysmInventoryWidget::BuildFoot(UCanvasPanel* Board)
{
	const FVector2D Under(FScreen::BagLeftPx + 2.0f, FScreen::BagTopPx + UCataclysmInventoryComponent::Rows * FScreen::CellPx + 12.0f);
	const FVector2D Line(FScreen::SortLeftPx - FScreen::BagLeftPx - 12.0f, 22.0f);
	Help = MakeText(TEXT("Help"), FScreen::HelpLine, FScreen::FootFontPx, FScreen::TabColourFor(false));
	PutOn(Board, Help, Under, Line);
	Count = MakeText(TEXT("Count"), FString(), FScreen::FootFontPx, FScreen::TabColourFor(false));
	PutOn(Board, Count, Under + FVector2D(0.0, 26.0), Line);
	BesideLine = MakeText(TEXT("BesideLine"), FString(), FScreen::FootFontPx, FScreen::InkColour());
	PutOn(Board, BesideLine, Under, Line);

	SortButton = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("SortButton"));
	SortButton->SetBrush(FSlateRoundedBoxBrush(FScreen::PanelColour(), 0.0f, EdgeColour(), 2.0f));
	SortButton->SetPadding(FMargin(0.0f));
	SortButton->SetToolTipText(FText::FromString(TEXT("Lay the bag out again: the largest first, then by slot, rarity and name.")));
	UOverlay* Face = WidgetTree->ConstructWidget<UOverlay>();
	SortPicture = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(), TEXT("SortPicture"));
	FCataclysmItemPictures::Show(SortPicture, nullptr);
	UOverlaySlot* PictureSlot = Face->AddChildToOverlay(SortPicture);
	PictureSlot->SetHorizontalAlignment(HAlign_Fill);
	PictureSlot->SetVerticalAlignment(VAlign_Fill);
	UOverlaySlot* WordSlot = Face->AddChildToOverlay(MakeText(TEXT("SortWord"), TEXT("Sort"), FScreen::HeaderFontPx - 3, FScreen::InkColour()));
	WordSlot->SetHorizontalAlignment(HAlign_Center);
	WordSlot->SetVerticalAlignment(VAlign_Center);
	SortButton->SetHorizontalAlignment(HAlign_Fill);
	SortButton->SetVerticalAlignment(VAlign_Fill);
	SortButton->SetContent(Face);
	PutOn(Board, SortButton, FVector2D(FScreen::SortLeftPx, FScreen::SortTopPx), FVector2D(FScreen::SortWidthPx, FScreen::SortHeightPx));
}

void UCataclysmInventoryWidget::BuildStacks(UCanvasPanel* Board)
{
	// THE MATERIALS TAB AND THE GEMS TAB, issue #2849: a grid each where the bag's is, hidden until chosen. The materials tab has one
	// cell per crafting material, held or not, by tier; the gems tab one page of cells.
	const auto MakeGrid = [this, Board](const TCHAR* Name, int32 HowMany, TArray<FCataclysmInventoryCellWidgets>& Into)
	{
		UUniformGridPanel* Grid = WidgetTree->ConstructWidget<UUniformGridPanel>(UUniformGridPanel::StaticClass(), Name);
		Grid->SetSlotPadding(FMargin(FScreen::CellGapPx * 0.5f));
		Into.Reset();
		for (int32 Index = 0; Index < HowMany; ++Index)
		{
			const FCataclysmInventoryCellWidgets Widgets = MakeCell(/*bTakesPartInHitTesting=*/true);
			Widgets.Size->SetWidthOverride(FScreen::StackCellPx);
			Widgets.Size->SetHeightOverride(FScreen::StackCellPx);
			Grid->AddChildToUniformGrid(Widgets.Size, Index / FScreen::StackColumns, Index % FScreen::StackColumns);
			Into.Add(Widgets);
		}
		PutOn(Board, Grid, FVector2D(FScreen::BagLeftPx, FScreen::BagTopPx), FVector2D::ZeroVector)->SetAutoSize(true);
		return Grid;
	};
	MaterialOrder = FScreen::MaterialTabOrder(UCataclysmDropRoll::LoadCraftingMaterialTable());
	MaterialGrid = MakeGrid(TEXT("MaterialGrid"), MaterialOrder.Num(), MaterialCells);
	GemGrid = MakeGrid(TEXT("GemGrid"), FScreen::GemStacksPerPage, GemCells);

	// THE PAGER: "Previous", "Page N of M", "Next". The controller asks GemPagerUnderCursor, as it asks TabUnderCursor.
	UHorizontalBox* Pager = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("GemPager"));
	GemPrevious = MakeText(TEXT("GemPrevious"), TEXT("Previous"), FScreen::HeaderFontPx, FScreen::InkColour());
	GemPageLine = MakeText(TEXT("GemPageLine"), FString(), FScreen::HeaderFontPx, FScreen::InkColour());
	GemNext = MakeText(TEXT("GemNext"), TEXT("Next"), FScreen::HeaderFontPx, FScreen::InkColour());
	for (UTextBlock* Word : {GemPrevious.Get(), GemPageLine.Get(), GemNext.Get()})
	{
		Pager->AddChildToHorizontalBox(Word)->SetPadding(FMargin(FScreen::CellGapPx * 2.0f, FScreen::CellGapPx));
	}
	UCanvasPanelSlot* PagerSlot = PutOn(Board, Pager, FVector2D(FScreen::BagLeftPx + UCataclysmInventoryComponent::Columns * FScreen::CellPx / 2.0f,
		FScreen::BagTopPx + UCataclysmInventoryComponent::Rows * FScreen::CellPx - 60.0f), FVector2D::ZeroVector);
	PagerSlot->SetAutoSize(true);
	PagerSlot->SetAlignment(FVector2D(0.5, 0.0));
	GemPager = Pager;
}

FCataclysmInventoryCellWidgets UCataclysmInventoryWidget::MakeCell(
	bool bTakesPartInHitTesting)
{
	FCataclysmInventoryCellWidgets Widgets;

	Widgets.Size = WidgetTree->ConstructWidget<USizeBox>(
		USizeBox::StaticClass());
	Widgets.Frame = WidgetTree->ConstructWidget<UBorder>(
		UBorder::StaticClass());
	Widgets.Interior = WidgetTree->ConstructWidget<UBorder>(
		UBorder::StaticClass());
	Widgets.Ground = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass());
	Widgets.Picture = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass());
	Widgets.Label = WidgetTree->ConstructWidget<UTextBlock>(
		UTextBlock::StaticClass());
	Widgets.Quantity = WidgetTree->ConstructWidget<UTextBlock>(
		UTextBlock::StaticClass());

	// WRAPPED BY MEASURED WIDTH AND CUT WITH A REAL ELLIPSIS. IN THE INK AND NOT IN THE ITEM'S OWN COLOUR, since issue #734: ascendant
	// purple measured 3.95:1 against the panel, under the 4.5:1 WCAG 2.1 asks for ordinary text. The frame carries the colour.
	Widgets.Label->SetAutoWrapText(true);
	Widgets.Label->SetJustification(ETextJustify::Center);
	Widgets.Label->SetTextOverflowPolicy(ETextOverflowPolicy::MultilineEllipsis);
	Widgets.Label->SetColorAndOpacity(FSlateColor(FScreen::InkColour()));

	// THE COUNT IN THE TEXT COLOUR TOO: it is how many, not what.
	Widgets.Quantity->SetColorAndOpacity(FSlateColor(FScreen::InkColour()));
	Widgets.Quantity->SetJustification(ETextJustify::Right);

	// THE GROUND, THE PICTURE IN THE MIDDLE OF IT, THE WORDS AND THE COUNT, one over the other.
	UOverlay* Inside = WidgetTree->ConstructWidget<UOverlay>(
		UOverlay::StaticClass());
	const auto Lay = [Inside](UWidget* Widget, EHorizontalAlignment Across, EVerticalAlignment Down, float RoomPx)
	{
		UOverlaySlot* Placed = Inside->AddChildToOverlay(Widget);
		Placed->SetHorizontalAlignment(Across);
		Placed->SetVerticalAlignment(Down);
		Placed->SetPadding(FMargin(RoomPx));
	};
	Lay(Widgets.Ground, HAlign_Fill, VAlign_Fill, 0.0f);
	Lay(Widgets.Picture, HAlign_Center, VAlign_Center, 0.0f);
	Lay(Widgets.Label, HAlign_Fill, VAlign_Center, 3.0f);
	Lay(Widgets.Quantity, HAlign_Right, VAlign_Bottom, 3.0f);
	FCataclysmItemPictures::Show(Widgets.Ground, nullptr);
	FCataclysmItemPictures::Show(Widgets.Picture, nullptr);

	Widgets.Interior->SetBrush(FSlateColorBrush(CellInteriorColour()));
	Widgets.Interior->SetPadding(FMargin(0.0f));
	Widgets.Interior->SetContent(Inside);

	// THE FRAME IS THE OUTER FILL AND ITS THICKNESS IS THE PADDING.
	Widgets.Frame->SetContent(Widgets.Interior);
	Widgets.Size->SetContent(Widgets.Frame);

	// CLIPPED, so a label that overflows despite the wrapping cannot draw over its neighbours.
	Widgets.Size->SetClipping(EWidgetClipping::ClipToBounds);

	if (!bTakesPartInHitTesting)
	{
		// EVERY WIDGET OF IT, one at a time: SelfHitTestInvisible exempts only the widget it is set on, and the value that covers a
		// subtree is the one this file must not use. The pictures are never hit-testable, in any cell.
		UWidget* const Pieces[] = {
			Widgets.Size.Get(), Widgets.Frame.Get(), Widgets.Interior.Get(),
			Inside, Widgets.Label.Get(), Widgets.Quantity.Get()};
		for (UWidget* Piece : Pieces)
		{
			Piece->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
		}
	}

	return Widgets;
}

void UCataclysmInventoryWidget::ShowContents(const FCataclysmInventoryCellWidgets& Widgets, FName Base, FIntPoint Shaped,
											 const FVector2D& RoomPx, const FString& Words)
{
	// THE NAME STAYS UNTIL THE PICTURE IS LOADED, which takes a moment the first time, so a cell never looks empty.
	FVector2D Shape(1.0, 1.0);
	UTexture2D* Picture = FCataclysmItemPictures::GridPictureFor(Base, Shaped, Shape);
	const bool bShown = FCataclysmItemPictures::Show(Widgets.Picture, Picture);
	if (bShown)
	{
		// AS LARGE AS THE ROOM LETS IT BE, in its own shape.
		const FVector2D Drawn = Shape * FMath::Max(1.0, FMath::Min(RoomPx.X / Shape.X, RoomPx.Y / Shape.Y));
		if (!FVector2D(Widgets.Picture->GetBrush().GetImageSize()).Equals(Drawn, 0.01))
		{
			FSlateBrush Brush = Widgets.Picture->GetBrush();
			Brush.SetImageSize(Drawn);
			Widgets.Picture->SetBrush(Brush);
		}
		Widgets.Picture->SetColorAndOpacity(FLinearColor::White);
	}
	Widgets.Label->SetText(FText::FromString(bShown ? FString() : Words));
}

void UCataclysmInventoryWidget::WriteCell(const FCataclysmInventoryCellWidgets& Widgets, const FCataclysmCarriedSlot& Carried,
										  ECataclysmCellLook Look, FIntPoint Shaped, const FVector2D& SizePx, const FTables& Tables) const
{
	const FScreen::FCellColours Colours = FScreen::CellColoursFor(Carried, Tables.Materials);
	const float Scale = Panel->GetCachedGeometry().GetAccumulatedLayoutTransform().GetScale();
	const float Thick = FScreen::FrameThicknessFor(Scale > 0.0f ? Scale : 1.0f);
	const float ShorterPx = static_cast<float>(FMath::Min(SizePx.X, SizePx.Y));
	Widgets.Label->SetFontSize(static_cast<float>(FScreen::LabelFontSizeFor(ShorterPx)));
	Widgets.Quantity->SetFontSize(static_cast<float>(FScreen::QuantityFontSizeFor(ShorterPx)));
	Widgets.Frame->SetBrush(FSlateColorBrush(
		Colours.Frame.CopyWithNewOpacity(Look == ECataclysmCellLook::Lifted ? FScreen::LiftedFrameOpacity : 1.0f)));
	Widgets.Frame->SetPadding(FMargin(Thick));
	Widgets.Interior->SetBrush(FSlateColorBrush(CellInteriorColour()));

	// A PIECE ON THE CURSOR LEAVES ITS FRAME, DIMMED, WHERE IT LAY: its picture and its ground are on the cursor. Issue #878.
	const bool bLifted = Look == ECataclysmCellLook::Lifted;
	FCataclysmItemPictures::Show(Widgets.Ground,
		bLifted || Look == ECataclysmCellLook::Empty ? nullptr : FCataclysmReadyAssets::Get<UTexture2D>(GroundPath));
	Widgets.Ground->SetColorAndOpacity(Colours.Ground);
	ShowContents(Widgets, bLifted ? FName() : Carried.Item.Base, Shaped, SizePx - (Thick + 1.0f) * 2.0f,
				 FScreen::TextShownFor(FScreen::LabelFor(Carried, Tables.Bases, Tables.Materials), Look));
	Widgets.Quantity->SetText(FText::FromString(FScreen::TextShownFor(FScreen::QuantityTextFor(Carried), Look)));
}

void UCataclysmInventoryWidget::Refresh(
	const UCataclysmInventoryComponent* Inventory,
	UCataclysmEquipmentComponent* Equipment,
	const UAbilitySystemComponent* Abilities)
{
	if (GearCells.Num() != UCataclysmGearSlots::AllSlots().Num() || !BagGrid)
	{
		// THE TREE HAS NOT BEEN BUILT: RebuildWidget builds it when the widget is added to the viewport.
		return;
	}

	FWritten Now;
	Now.Bag = Inventory;
	Now.Carried = Inventory ? Inventory->ChangeCount() : 0;
	Now.Worn = Equipment ? Equipment->ChangeCount() : 0;
	Now.Held = FScreen::HeldSlotToDraw(Inventory);
	Now.Disabled = Equipment ? Equipment->GetDisabledSlot() : ECataclysmGearSlot::Count;
	Now.Tab = Shown;
	Now.Scale = Panel->GetCachedGeometry().GetAccumulatedLayoutTransform().GetScale();
	Now.LoadsEnded = FCataclysmReadyAssets::LoadsEnded();

	// A TOOL TIP ONLY WHEN WHAT IT SAYS CAN HAVE CHANGED: a new one every frame never fades in (issue #1192), and each is a dozen table
	// lookups. The first refresh makes those of the worn gear and of the tab shown.
	const bool bStacksChanged = !bWritten || Now.Bag != Written.Bag || Now.Carried != Written.Carried || Now.Tab != Written.Tab
		|| (Shown == ECataclysmInventoryTab::Gems && GemPage != LastGemPageDrawn);
	const bool bWornChanged = !bWritten || Now.Worn != Written.Worn;
	// PICTURES THAT CAME IN ARE SHOWN TOGETHER, four times a second.
	const bool bPictures = Now.LoadsEnded != Written.LoadsEnded && SinceWritten > 0.25f;
	const bool bSame = !bStacksChanged && !bWornChanged && !bPictures && Now.Held == Written.Held && Now.Disabled == Written.Disabled
		&& Now.Scale == Written.Scale;

	// THE GOLD IS READ EVERY FRAME: it changes while the bag does not. Issue #2742.
	const FString GoldNow = UCataclysmGameInstance::GoldBalanceText(this);
	if (Gold && Gold->GetText().ToString() != GoldNow)
	{
		Gold->SetText(FText::FromString(GoldNow));
	}
	if (bSame)
	{
		return;
	}
	Written = Now;
	bWritten = true;
	SinceWritten = 0.0f;

	FCataclysmItemPictures::Show(PanelPicture, FCataclysmReadyAssets::Get<UTexture2D>(PanelPath));
	FCataclysmItemPictures::Show(GridPicture, FCataclysmReadyAssets::Get<UTexture2D>(GridPath));
	FCataclysmItemPictures::Show(VeilPicture, FCataclysmReadyAssets::Get<UTexture2D>(VeilPath));
	FCataclysmItemPictures::Show(SortPicture, FCataclysmReadyAssets::Get<UTexture2D>(ButtonPath));

	const FTables Tables;
	if (Shown == ECataclysmInventoryTab::Gear)
	{
		RefreshPieces(Inventory, Tables);
	}
	RefreshGear(Equipment, Tables, bWornChanged);
	RefreshStacks(Inventory, Tables, bStacksChanged);

	// THE PIECE ON THE CURSOR, drawn as it lies in the bag. `PlaceHeldItem` moves it.
	HeldCell.Size->SetRenderOpacity(Now.Held == INDEX_NONE ? 0.0f : 1.0f);
	if (Now.Held != INDEX_NONE)
	{
		const FCataclysmCarriedSlot& OnTheCursor = Inventory->GetSlots()[Now.Held];
		const FIntPoint Size = UCataclysmInventoryComponent::CellsOf(OnTheCursor.Item);
		HeldCell.Size->SetWidthOverride(Size.X * FScreen::CellPx);
		HeldCell.Size->SetHeightOverride(Size.Y * FScreen::CellPx);
		WriteCell(HeldCell, OnTheCursor, ECataclysmCellLook::Full, Size, FVector2D(Size) * FScreen::CellPx, Tables);
	}

	// UNDER THE BAG: how to do it and how full it is, or what stands beside it.
	const FString Waiting = FScreen::BesideLineFor(Inventory ? Inventory->NumBeside() : 0);
	BesideLine->SetText(FText::FromString(Waiting));
	Help->SetRenderOpacity(Waiting.IsEmpty() ? 1.0f : 0.0f);
	Count->SetRenderOpacity(Waiting.IsEmpty() ? 1.0f : 0.0f);
	Count->SetText(FText::FromString(FScreen::CountLineFor(Inventory)));
}

void UCataclysmInventoryWidget::RefreshPieces(const UCataclysmInventoryComponent* Inventory, const FTables& Tables)
{
	const TArray<FCataclysmCarriedSlot> NoSlots;
	const TArray<FCataclysmCarriedSlot>& Slots = Inventory ? Inventory->GetSlots() : NoSlots;
	while (Cells.Num() < Slots.Num())
	{
		Cells.Add(MakeCell(/*bTakesPartInHitTesting=*/true));
		PutOn(BagGrid, Cells.Last().Size, FVector2D::ZeroVector, FVector2D::ZeroVector);
	}

	int32 Beside = 0;
	for (int32 Index = 0; Index < Cells.Num(); ++Index)
	{
		const FCataclysmInventoryCellWidgets& Widgets = Cells[Index];
		const ECataclysmCellLook Look = FScreen::CellLookFor(Inventory, Index);
		if (Look == ECataclysmCellLook::Empty)
		{
			Widgets.Size->SetVisibility(ESlateVisibility::Collapsed);
			continue;
		}
		Widgets.Size->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
		const FCataclysmCarriedSlot& Carried = Slots[Index];

		// IN ITS CELLS, or in a small square under the grid.
		const bool bBeside = Inventory->IsBeside(Index);
		const FIntPoint Size = bBeside ? FIntPoint(1, 1) : UCataclysmInventoryComponent::CellsOf(Carried.Item);
		const FVector2D At = bBeside ? FScreen::BesidePlaceFor(Beside++) : FVector2D(Carried.Column, Carried.Row) * FScreen::CellPx + 1.0;
		const FVector2D SizePx = bBeside ? FVector2D(FScreen::BesideCellPx, FScreen::BesideCellPx) : FVector2D(Size) * FScreen::CellPx - 2.0;
		if (UCanvasPanelSlot* Placed = Cast<UCanvasPanelSlot>(Widgets.Size->Slot))
		{
			Placed->SetPosition(At);
			Placed->SetSize(SizePx);
		}
		WriteCell(Widgets, Carried, Look, Size, SizePx, Tables);
	}
}

void UCataclysmInventoryWidget::TellOfThePieceUnderTheMouse(const UCataclysmInventoryComponent* Inventory,
															UCataclysmEquipmentComponent* Equipment, const UAbilitySystemComponent* Abilities)
{
	// THE FRAME IS ASKED, which takes part in hit testing; a cell without a piece can still say yes from before it was left.
	int32 Under = INDEX_NONE;
	for (int32 Index = 0; Inventory && Index < Cells.Num() && Under == INDEX_NONE; ++Index)
	{
		Under = Cells[Index].Frame->IsHovered() && Inventory->ItemAt(Index) ? Index : INDEX_NONE;
	}
	if (Under == INDEX_NONE)
	{
		Tip = FTip();
		return;
	}
	const FCataclysmCarriedSlot& Carried = Inventory->GetSlots()[Under];
	const int32 Worn = Equipment ? Equipment->ChangeCount() : 0;
	const bool bLifted = FScreen::HeldSlotToDraw(Inventory) != INDEX_NONE;
	if (Tip.Piece == Under && Tip.Worn == Worn && Tip.bLifted == bLifted && FCataclysmItem::StaticStruct()->CompareScriptStruct(&Tip.Item, &Carried.Item, PPF_None))
	{
		return;
	}
	Tip.Piece = Under;
	Tip.Item = Carried.Item;
	Tip.Worn = Worn;
	Tip.bLifted = bLifted;
	UBorder* const Frame = Cells[Under].Frame;
	if (bLifted)
	{
		// WHILE A PIECE IS LIFTED no words lie over the cells: they hid the frame that says where it lands.
		Frame->SetToolTip(nullptr);
		Frame->SetToolTipText(FText::GetEmpty());
		return;
	}

	// A PIECE IS COMPARED WITH WHAT WEARING IT WOULD REPLACE, since issue #832, through the function the ground hover calls too (#2807).
	const FTables Tables;
	FString Left;
	FString Right;
	if (UCataclysmItemComparison::TooltipColumnsFor(Carried, Equipment, Abilities, Equipment ? StandInForComparing() : nullptr, nullptr,
													Tables.Bases, Tables.Affixes, Tables.Materials, Tables.Positives, Tables.Negatives,
													Left, Right))
	{
		// THE PANEL THE GROUND HOVER DRAWS TOO. Issue #2807.
		Frame->SetToolTip(FCataclysmItemTooltipPanel::Build(WidgetTree, Left, Right));
	}
	else
	{
		// NOTHING TO COMPARE WITH: the item's own text. The widget tool tip is cleared first, or the last piece's would stay.
		Frame->SetToolTip(nullptr);
		Frame->SetToolTipText(FText::FromString(Left));
	}
}

void UCataclysmInventoryWidget::RefreshGear(const UCataclysmEquipmentComponent* Equipment, const FTables& Tables, bool bToolTips)
{
	for (int32 Index = 0; Index < GearCells.Num(); ++Index)
	{
		const FCataclysmInventoryCellWidgets& Widgets = GearCells[Index];
		const ECataclysmGearSlot GearSlot =
			static_cast<ECataclysmGearSlot>(Index);
		const FCataclysmItem* Worn =
			Equipment ? Equipment->EquippedAt(GearSlot) : nullptr;
		const FIntPoint Room = UCataclysmGearPanel::CellsOf(GearSlot);
		const FVector2D SizePx = FVector2D(Room) * FScreen::CellPx - 2.0;

		// THROUGH THE BAG'S OWN FUNCTIONS, so a worn helm looks as it does in the bag.
		FCataclysmCarriedSlot AsCarried;
		if (Worn)
		{
			AsCarried.Item = *Worn;
		}
		const bool bBlocked = UCataclysmGearPanel::SlotIsBlocked(GearSlot, Equipment);
		const FString Disabled = UCataclysmGearPanel::DisabledNoteFor(GearSlot, Equipment);
		WriteCell(Widgets, AsCarried, Worn ? ECataclysmCellLook::Full : ECataclysmCellLook::Empty,
				  Worn ? UCataclysmInventoryComponent::CellsOf(*Worn) : Room, SizePx, Tables);
		if (!Worn)
		{
			// AN EMPTY PLACE IS SUNK INTO THE PANEL'S PICTURE, and what goes there stands in it, dark: the second hand of a two-handed
			// weapon shows that weapon. The slot's name where there is no such picture.
			const FCataclysmItem* Other = bBlocked ? Equipment->EquippedAt(ECataclysmGearSlot::Weapon1) : nullptr;
			const FName Ghost = Other ? Other->Base : UCataclysmGearPanel::GhostFor(GearSlot);
			Widgets.Frame->SetBrush(NoBrush);
			Widgets.Interior->SetBrush(NoBrush);
			ShowContents(Widgets, Ghost, Other ? UCataclysmInventoryComponent::CellsOf(*Other) : Room, SizePx - 14.0,
						 UCataclysmGearPanel::LabelFor(GearSlot, nullptr, Tables.Bases) + Disabled);
			Widgets.Picture->SetColorAndOpacity(Other ? OtherHandInk : GhostInk);
		}
		else if (!Disabled.IsEmpty())
		{
			// A PIECE THAT DOES NOTHING KEEPS ITS WORDS, picture or not: the note beside its name says why.
			ShowContents(Widgets, FName(), Room, SizePx, UCataclysmGearPanel::LabelFor(GearSlot, Worn, Tables.Bases) + Disabled);
		}
		if (!bToolTips)
		{
			continue;
		}

		// THE SECOND HAND SAYS WHY IT IS EMPTY when a two-handed weapon fills both, and an empty hand says what it costs (issue #1184);
		// every other empty slot says what goes there.
		FString Words = Worn ? UCataclysmItemTooltip::TextFor(AsCarried, Tables.Bases, Tables.Affixes, Tables.Materials, Tables.Positives,
															  Tables.Negatives)
							 : UCataclysmGearPanel::EmptyWeaponHandNote(GearSlot, Equipment);
		if (bBlocked)
		{
			Words = TEXT("Both hands are holding the two-handed weapon.");
		}
		Widgets.Frame->SetToolTipText(FText::FromString(Words.IsEmpty() ? UCataclysmGearSlots::DisplayName(GearSlot) : Words));
	}
}

void UCataclysmInventoryWidget::RefreshStacks(const UCataclysmInventoryComponent* Inventory, const FTables& Tables, bool bToolTips)
{
	const TArray<FCataclysmCarriedSlot> NoStacks;
	const TArray<FCataclysmCarriedSlot>& GemStacks = Inventory ? Inventory->GetGemStacks() : NoStacks;
	TabNames[1]->SetText(FText::FromString(FScreen::TabNameFor(ECataclysmInventoryTab::Materials,
															   Inventory ? Inventory->GetMaterialStacks().Num() : 0)));
	TabNames[2]->SetText(FText::FromString(FScreen::TabNameFor(ECataclysmInventoryTab::Gems, GemStacks.Num())));

	// EVERY MATERIAL, HELD OR NOT, with how many are held: a held one drawn as its stack is, one held at nought in the
	// empty cell's colour, with its name and a 0 written over what the stack's functions leave blank.
	for (int32 Index = 0; Shown == ECataclysmInventoryTab::Materials && Index < MaterialCells.Num() && Index < MaterialOrder.Num(); ++Index)
	{
		const FCataclysmInventoryCellWidgets& Widgets = MaterialCells[Index];
		FCataclysmCarriedSlot Stack;
		Stack.Material = MaterialOrder[Index];
		Stack.Quantity = Inventory ? Inventory->CountOfMaterial(Stack.Material) : 0;
		WriteStackCell(Widgets, Stack, Tables, bToolTips);
		Widgets.Label->SetText(FText::FromString(FScreen::MaterialTabLabelFor(Stack.Material, Tables.Materials)));
		Widgets.Quantity->SetText(FText::FromString(FScreen::MaterialTabCountFor(Stack.Quantity)));
	}

	if (Shown != ECataclysmInventoryTab::Gems)
	{
		return;
	}
	// THE GEMS TAB SHOWS ONE PAGE: the page held to the pages there are, since stacks spent can leave fewer.
	const int32 PerPage = GemCells.Num();
	const int32 Pages = FScreen::GemPageCount(GemStacks.Num(), PerPage);
	GemPage = FScreen::ClampGemPage(GemPage, Pages);
	LastGemPageDrawn = GemPage;
	const int32 Start = FScreen::GemPageStart(GemPage, PerPage);
	for (int32 Index = 0; Index < GemCells.Num(); ++Index)
	{
		const FCataclysmInventoryCellWidgets& Widgets = GemCells[Index];
		const bool bHeld = GemStacks.IsValidIndex(Start + Index);
		Widgets.Size->SetVisibility(bHeld ? ESlateVisibility::Visible : ESlateVisibility::Hidden);
		WriteStackCell(Widgets, bHeld ? GemStacks[Start + Index] : FCataclysmCarriedSlot(), Tables, bToolTips);
	}
	GemPageLine->SetText(FText::FromString(FScreen::GemPageText(GemPage, Pages)));
	GemPrevious->SetColorAndOpacity(FSlateColor(FScreen::TabColourFor(GemPage > 1)));
	GemNext->SetColorAndOpacity(FSlateColor(FScreen::TabColourFor(GemPage < Pages)));
}

void UCataclysmInventoryWidget::WriteStackCell(const FCataclysmInventoryCellWidgets& Widgets, const FCataclysmCarriedSlot& Stack,
											   const FTables& Tables, bool bToolTip)
{
	const bool bHeld = !UCataclysmInventoryComponent::SlotIsEmpty(Stack);
	WriteCell(Widgets, Stack, bHeld ? ECataclysmCellLook::Full : ECataclysmCellLook::Empty, FIntPoint(1, 1),
			  FVector2D(FScreen::StackCellPx, FScreen::StackCellPx), Tables);
	if (bToolTip)
	{
		// A STACK'S OWN TEXT: nothing to compare with what is worn.
		FString Left;
		FString Right;
		UCataclysmItemComparison::TooltipColumnsFor(Stack, nullptr, nullptr, nullptr, nullptr, Tables.Bases, Tables.Affixes,
													 Tables.Materials, Tables.Positives, Tables.Negatives, Left, Right);
		Widgets.Frame->SetToolTip(nullptr);
		Widgets.Frame->SetToolTipText(FText::FromString(Left));
	}
}

void UCataclysmInventoryWidget::TurnGemPage(int32 Step)
{
	// HELD TO THE PAGES THERE ARE AT THE NEXT REFRESH, which is where the count of stacks is read.
	GemPage = FMath::Max(1, GemPage + Step);
}

void UCataclysmInventoryWidget::ShowTab(ECataclysmInventoryTab Tab)
{
	Shown = Tab;
	const auto Show = [](UWidget* Widget, bool bShow)
	{
		if (Widget)
		{
			Widget->SetVisibility(bShow ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
		}
	};
	const bool bGear = Tab == ECataclysmInventoryTab::Gear;
	for (UWidget* Widget : {Cast<UWidget>(BagGrid), Cast<UWidget>(Help), Cast<UWidget>(Count), Cast<UWidget>(BesideLine)})
	{
		Show(Widget, bGear);
	}
	if (SortButton)
	{
		SortButton->SetVisibility(bGear ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
	}
	Show(MaterialGrid, Tab == ECataclysmInventoryTab::Materials);
	Show(GemGrid, Tab == ECataclysmInventoryTab::Gems);
	Show(GemPager, Tab == ECataclysmInventoryTab::Gems);
	for (int32 Index = 0; Index < TabNames.Num(); ++Index)
	{
		const bool bOpen = Index == static_cast<int32>(Tab);
		TabNames[Index]->SetColorAndOpacity(FSlateColor(FScreen::TabColourFor(bOpen)));
		TabLines[Index]->SetRenderOpacity(bOpen ? 1.0f : 0.0f);
	}
}

void UCataclysmInventoryWidget::PlaceHeldItem(const UCataclysmInventoryComponent* Inventory)
{
	const int32 HeldSlot = FScreen::HeldSlotToDraw(Inventory);
	const APlayerController* Controller = GetOwningPlayer();
	float X = 0.0f;
	float Y = 0.0f;
	if (HeldSlot == INDEX_NONE || !HeldCell.Size || !WidgetTree->RootWidget || !Controller || !Controller->GetMousePosition(X, Y))
	{
		if (Landing && HeldSlot == INDEX_NONE)
		{
			Landing->SetVisibility(ESlateVisibility::Hidden);
			Landed = FLanding();
		}
		return;
	}

	// THE SAME POINT, AND THE SAME CONVERSION, THAT A PRESS IS JUDGED BY.
	const FCataclysmItem& Held = Inventory->GetSlots()[HeldSlot].Item;
	const FIntPoint Size = UCataclysmInventoryComponent::CellsOf(Held);
	FVector2D Absolute = FVector2D::ZeroVector;
	USlateBlueprintLibrary::ScreenToWidgetAbsolute(
		this, FVector2D(X, Y), Absolute, /*bIncludeWindowPosition=*/false);
	const FVector2D Local(WidgetTree->RootWidget->GetCachedGeometry().AbsoluteToLocal(FVector2f(Absolute)));
	HeldCell.Size->SetRenderTranslation(FScreen::HeldItemTopLeftFor(Local, FVector2D(Size) * FScreen::CellPx));

	FIntPoint Corner(INDEX_NONE, INDEX_NONE);
	if (!LandingCornerUnderCursor(FVector2D(X, Y), Held, Corner))
	{
		Landing->SetVisibility(ESlateVisibility::Hidden);
		return;
	}
	Landing->SetVisibility(ESlateVisibility::HitTestInvisible);
	if (Landed.Held == HeldSlot && Landed.Corner == Corner && Landed.Carried == Inventory->ChangeCount())
	{
		return;
	}
	Landed = {HeldSlot, Inventory->ChangeCount(), Corner};
	int32 Other = INDEX_NONE;
	const bool bFits = Inventory->CanPutAt(HeldSlot, Corner, Other);
	const FLinearColor Colour = FScreen::LandingColourFor(bFits, Other != INDEX_NONE);
	const FBox2f Box = FScreen::LandingBoxFor(Corner, Size);
	Landing->SetBrush(FSlateRoundedBoxBrush(Colour.CopyWithNewOpacity(0.30f), 0.0f, Colour.CopyWithNewOpacity(0.90f), 2.0f));
	if (UCanvasPanelSlot* Placed = Cast<UCanvasPanelSlot>(Landing->Slot))
	{
		Placed->SetPosition(FVector2D(Box.Min));
		Placed->SetSize(FVector2D(Box.GetSize()));
	}
}

bool UCataclysmInventoryWidget::IsUnderCursor(const UWidget* Widget, const FVector2D& ViewportPoint) const
{
	if (!Widget)
	{
		return false;
	}
	// THE MOUSE POSITION IS IN VIEWPORT PIXELS AND A GEOMETRY IS IN SLATE'S ABSOLUTE COORDINATES. One never painted is nowhere.
	FVector2D Absolute = FVector2D::ZeroVector;
	USlateBlueprintLibrary::ScreenToWidgetAbsolute(const_cast<UCataclysmInventoryWidget*>(this), ViewportPoint,
												   Absolute, /*bIncludeWindowPosition=*/false);
	const FGeometry& Geometry = Widget->GetCachedGeometry();
	return !FVector2D(Geometry.GetLocalSize()).IsNearlyZero() && Geometry.IsUnderLocation(Absolute);
}

bool UCataclysmInventoryWidget::TabUnderCursor(const FVector2D& ViewportPoint, ECataclysmInventoryTab& OutTab) const
{
	for (int32 Index = 0; Index < TabNames.Num(); ++Index)
	{
		if (IsUnderCursor(TabNames[Index], ViewportPoint))
		{
			OutTab = static_cast<ECataclysmInventoryTab>(Index);
			return true;
		}
	}
	return false;
}

bool UCataclysmInventoryWidget::GemPagerUnderCursor(const FVector2D& ViewportPoint, int32& OutStep) const
{
	if (Shown != ECataclysmInventoryTab::Gems)
	{
		return false;
	}
	OutStep = IsUnderCursor(GemPrevious, ViewportPoint) ? -1 : IsUnderCursor(GemNext, ViewportPoint) ? 1 : 0;
	return OutStep != 0;
}

bool UCataclysmInventoryWidget::SortUnderCursor(const FVector2D& ViewportPoint) const
{
	return Shown == ECataclysmInventoryTab::Gear && IsUnderCursor(SortButton, ViewportPoint);
}

int32 UCataclysmInventoryWidget::CarriedSlotUnderCursor(
	const FVector2D& ViewportPoint) const
{
	// THE GEAR TAB'S PIECES ONLY WHILE IT IS SHOWN (#2849): what is hidden keeps the place it was last painted in.
	return Shown == ECataclysmInventoryTab::Gear ? IndexOfCellUnderCursor(Cells, ViewportPoint) : INDEX_NONE;
}

bool UCataclysmInventoryWidget::LandingCornerUnderCursor(const FVector2D& ViewportPoint, const FCataclysmItem& Held, FIntPoint& OutCorner) const
{
	if (Shown != ECataclysmInventoryTab::Gear || !BagGrid)
	{
		return false;
	}
	FVector2D Absolute = FVector2D::ZeroVector;
	USlateBlueprintLibrary::ScreenToWidgetAbsolute(const_cast<UCataclysmInventoryWidget*>(this), ViewportPoint,
												   Absolute, /*bIncludeWindowPosition=*/false);
	const FGeometry& Geometry = BagGrid->GetCachedGeometry();
	return !FVector2D(Geometry.GetLocalSize()).IsNearlyZero()
		&& FScreen::LandingCornerFor(FVector2D(Geometry.AbsoluteToLocal(FVector2f(Absolute))), UCataclysmInventoryComponent::CellsOf(Held), OutCorner);
}

ECataclysmGearSlot UCataclysmInventoryWidget::GearSlotUnderCursor(
	const FVector2D& ViewportPoint) const
{
	const int32 Index = IndexOfCellUnderCursor(GearCells, ViewportPoint);
	return Index == INDEX_NONE ? ECataclysmGearSlot::Count
							   : static_cast<ECataclysmGearSlot>(Index);
}

int32 UCataclysmInventoryWidget::IndexOfCellUnderCursor(
	const TArray<FCataclysmInventoryCellWidgets>& From,
	const FVector2D& ViewportPoint) const
{
	return From.IndexOfByPredicate([this, &ViewportPoint](const FCataclysmInventoryCellWidgets& Each)
	{
		return Each.Size && Each.Size->GetVisibility() != ESlateVisibility::Collapsed && IsUnderCursor(Each.Frame, ViewportPoint);
	});
}

bool UCataclysmInventoryWidget::CursorIsOverPanel(
	const FVector2D& ViewportPoint) const
{
	// FALSE UNTIL THE PANEL HAS BEEN PAINTED ONCE, the one frame between the key press that opens the screen and its first picture.
	return IsUnderCursor(Panel, ViewportPoint);
}
