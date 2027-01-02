// Copyright Stephen Dubois. All Rights Reserved.

#include "Interface/CataclysmChangeLookWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Character/CataclysmCharacterLook.h"
#include "Character/CataclysmFigureStage.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Interface/CataclysmCharacterLookPanel.h"
#include "Interface/CataclysmFigureArea.h"
#include "Interface/CataclysmFrontEndLook.h"
#include "Player/CataclysmFrontEndGameMode.h"
#include "Save/CataclysmSaveLoad.h"
#include "Save/CataclysmSaveWriter.h"

bool UCataclysmChangeLookWidget::Begin(const FGuid& InCharacterId, const FString& InName, ACataclysmFigureStage* InStage, FString& OutWhy)
{
	FCataclysmCharacterLook Look;
	if (!FCataclysmSaveLoad::LookOf(InCharacterId, UCataclysmSaveWriter::UserIndex, Look, OutWhy))
	{
		return false;
	}
	CharacterId = InCharacterId;
	CharacterName = InName;
	Stage = InStage;
	// THE FIGURE STANDS IN WHAT THE CHARACTER HAS ON. A record whose gear cannot be read shows it in linen.
	TArray<CataclysmPlayerFigure::FWornBase> Worn;
	FString NotSaid;
	FCataclysmSaveLoad::WornBasesOf(InCharacterId, UCataclysmSaveWriter::UserIndex, Worn, NotSaid);
	if (InStage)
	{
		InStage->Wears(Worn);
	}
	LookChoices()->SetLook(Look);
	LookChoices()->UseStage(InStage);
	return true;
}

UCataclysmCharacterLookPanel* UCataclysmChangeLookWidget::LookChoices()
{
	if (!LookPanel)
	{
		// WITHOUT A PLAYER THERE IS NO WIDGET TO MAKE, only the look: a test's screen is one.
		LookPanel = GetOwningPlayer() ? CreateWidget<UCataclysmCharacterLookPanel>(this) : NewObject<UCataclysmCharacterLookPanel>(this);
	}
	return LookPanel;
}

bool UCataclysmChangeLookWidget::Save()
{
	Refusal.Empty();
	const bool bSaved =
		FCataclysmSaveLoad::ChangeLook(CharacterId, LookChoices()->GetLook(), UCataclysmSaveWriter::UserIndex, Refusal);
	if (RefusalLabel)
	{
		RefusalLabel->SetText(FText::FromString(Refusal));
	}
	return bSaved;
}

void UCataclysmChangeLookWidget::GoBack()
{
	if (ACataclysmFrontEndPlayerController* FrontEnd = Cast<ACataclysmFrontEndPlayerController>(GetOwningPlayer()))
	{
		FrontEnd->ShowTheSelectScreen();
	}
}

void UCataclysmChangeLookWidget::HandleSaveClicked()
{
	// A LOOK THAT COULD NOT BE SAVED STAYS ON THE SCREEN, with why, so that nothing chosen is lost.
	if (Save())
	{
		GoBack();
	}
}

void UCataclysmChangeLookWidget::HandleBackClicked()
{
	GoBack();
}

UButton* UCataclysmChangeLookWidget::MakeButton(const FString& Text)
{
	UButton* Button = WidgetTree->ConstructWidget<UButton>();
	Button->SetContent(CataclysmFrontEndLook::AddWords(*WidgetTree, Text, CataclysmFrontEndLook::WordPoints, CataclysmFrontEndLook::Ink()));
	return Button;
}

void UCataclysmChangeLookWidget::Build()
{
	namespace Look = CataclysmFrontEndLook;
	UCanvasPanel* Root = WidgetTree->ConstructWidget<UCanvasPanel>();
	WidgetTree->RootWidget = Root;

	// THE FREE MIDDLE FIRST, so that both panels are drawn over it.
	if (GetOwningPlayer())
	{
		UCataclysmFigureArea* Area = CreateWidget<UCataclysmFigureArea>(this);
		Area->UseStage(Stage.Get());
		UCanvasPanelSlot* AreaSlot = Root->AddChildToCanvas(Area);
		AreaSlot->SetAnchors(FAnchors(0.0f, 0.0f, 1.0f, 1.0f));
		AreaSlot->SetOffsets(FMargin(LeftWidth, 0.0f, RightWidth, 0.0f));
	}

	const auto AddPanel = [this, Root](float Width, bool bRight, const FMargin& Margin)
	{
		UBorder* Panel = WidgetTree->ConstructWidget<UBorder>();
		Look::DressGround(*Panel, Margin);
		UCanvasPanelSlot* PanelSlot = Root->AddChildToCanvas(Panel);
		const float Side = bRight ? 1.0f : 0.0f;
		PanelSlot->SetAnchors(FAnchors(Side, 0.0f, Side, 1.0f));
		PanelSlot->SetOffsets(FMargin(0.0f, 0.0f, Width, 0.0f));
		PanelSlot->SetAlignment(FVector2D(Side, 0.0));
		Look::AddEdge(*WidgetTree, *Root, Width, bRight);
		return Panel;
	};
	AddPanel(RightWidth, /*bRight=*/true, FMargin(28.0f))->SetContent(LookChoices());

	UVerticalBox* Column = WidgetTree->ConstructWidget<UVerticalBox>();
	AddPanel(LeftWidth, /*bRight=*/false, FMargin(32.0f, 28.0f))->SetContent(Column);
	Column->AddChildToVerticalBox(Look::AddWords(*WidgetTree, TEXT("Change look"), Look::TitlePoints, Look::Ink()));
	UTextBlock* Whose = Look::AddWords(*WidgetTree, CharacterName.IsEmpty() ? FString(TEXT("(unnamed)")) : CharacterName, Look::NamePoints,
									   Look::Grey());
	Whose->SetAutoWrapText(true);
	Column->AddChildToVerticalBox(Whose)->SetPadding(FMargin(0.0f, 4.0f, 0.0f, 0.0f));
	Look::AddTheRest(*WidgetTree, *Column);
	RefusalLabel = Look::AddWords(*WidgetTree, Refusal, Look::WordPoints, Look::Ink());
	RefusalLabel->SetAutoWrapText(true);
	Column->AddChildToVerticalBox(RefusalLabel)->SetPadding(FMargin(0.0f, 0.0f, 0.0f, Look::HeadingGapPx));
	UButton* SaveButton = MakeButton(TEXT("Save"));
	UButton* BackButton = MakeButton(TEXT("Back"));
	Look::DressStrong(SaveButton);
	Look::DressQuiet(BackButton);
	Look::AddTheFoot(*WidgetTree, *Column, *SaveButton, *BackButton);
	SaveButton->OnClicked.AddDynamic(this, &UCataclysmChangeLookWidget::HandleSaveClicked);
	BackButton->OnClicked.AddDynamic(this, &UCataclysmChangeLookWidget::HandleBackClicked);

	// THE KEYBOARD BEGINS THERE: Tab and the arrow keys go on to every choice, without a click first.
	SetDesiredFocusWidget(SaveButton);
}

void UCataclysmChangeLookWidget::BuildTreeIfNeeded()
{
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		Build();
	}
}

TSharedRef<SWidget> UCataclysmChangeLookWidget::RebuildWidget()
{
	BuildTreeIfNeeded();
	return UCataclysmFigureArea::FitToTheScreen(*this, Super::RebuildWidget());
}
