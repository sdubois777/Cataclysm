// Copyright Stephen Dubois. All Rights Reserved.

#include "Interface/CataclysmNewCharacterWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Character/CataclysmFigureStage.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/CheckBox.h"
#include "Components/EditableTextBox.h"
#include "Components/PanelWidget.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Components/WrapBox.h"
#include "Interface/CataclysmCharacterLookPanel.h"
#include "Interface/CataclysmCharacterSelectWidget.h"
#include "Interface/CataclysmChoiceButton.h"
#include "Interface/CataclysmFigureArea.h"
#include "Interface/CataclysmFrontEndLook.h"
#include "Kismet/GameplayStatics.h"
#include "Player/CataclysmFrontEndGameMode.h"
#include "Player/CataclysmGameInstance.h"
#include "Player/CataclysmPlayLoopLog.h"

bool UCataclysmNewCharacterWidget::NameIsAllowed(const FString& Typed, FString& OutName, FString& OutWhy)
{
	OutName = Typed.TrimStartAndEnd();
	const int32 Length = OutName.Len();
	if (Length < LeastNameLength)
	{
		OutWhy = FString::Printf(TEXT("a name has at least %d characters"), LeastNameLength);
		return false;
	}
	if (Length > MostNameLength) // A name's rule: its longest.
	{
		OutWhy = FString::Printf(TEXT("a name has at most %d characters"), MostNameLength);
		return false;
	}
	for (int32 Index = 0; Index < Length; ++Index)
	{
		const TCHAR Each = OutName[Index];
		if (FChar::IsAlpha(Each))
		{
			continue;
		}
		if (Each == TEXT(' ') || Each == TEXT('\'') || Each == TEXT('-'))
		{
			// BETWEEN TWO LETTERS, so never at an end and never two together.
			if (Index == 0 || Index == Length - 1 || !FChar::IsAlpha(OutName[Index - 1]) || !FChar::IsAlpha(OutName[Index + 1]))
			{
				OutWhy = TEXT("a space, an apostrophe or a hyphen goes only between two letters");
				return false;
			}
			continue;
		}
		OutWhy = FString::Printf(TEXT("a name holds letters, and single spaces, apostrophes and hyphens between them; '%c' "
									  "is none of those"), Each);
		return false;
	}
	OutWhy.Empty();
	return true;
}

void UCataclysmNewCharacterWidget::SetName(const FString& Typed)
{
	Name = Typed;
	FString Clean;
	FString Why;
	ShowCreationRefusal(NameIsAllowed(Name, Clean, Why) ? FString() : Why);
}

void UCataclysmNewCharacterWidget::ChooseLethality(ECataclysmLethality Lethality)
{
	Partition.Lethality = Lethality;
	FillTheLockedChoices();
}

void UCataclysmNewCharacterWidget::SetSoloSelfFound(bool bSoloSelfFound)
{
	Partition.bSoloSelfFound = bSoloSelfFound;
}

bool UCataclysmNewCharacterWidget::ChoosePopulation(ECataclysmPopulation Population)
{
	if (Population != ECataclysmPopulation::Offline)
	{
		ShowCreationRefusal(OnlineIsNotBuilt);
		return false;
	}
	Partition.Population = Population;
	FillTheLockedChoices();
	return true;
}

bool UCataclysmNewCharacterWidget::ConfirmInto(UCataclysmGameInstance* Instance)
{
	FString Clean;
	FString Why;
	if (!NameIsAllowed(Name, Clean, Why))
	{
		ShowCreationRefusal(Why);
		return false;
	}
	if (!CanConfirm())
	{
		const FString Refusal = RefusalText().ToString();
		ShowCreationRefusal(Refusal.IsEmpty() ? FString(TEXT("choose a weapon type and a damage type")) : Refusal);
		return false;
	}
	if (Partition.Population != ECataclysmPopulation::Offline)
	{
		ShowCreationRefusal(OnlineIsNotBuilt);
		return false;
	}
	Instance = Instance ? Instance : Cast<UCataclysmGameInstance>(GetGameInstance());
	if (!Instance)
	{
		ShowCreationRefusal(TEXT("there is no game instance of this game's class to hand the character to"));
		return false;
	}

	Instance->PendingCharacterId.Invalidate();
	FCataclysmPendingCreation& Creation = Instance->PendingCreation;
	Creation.Name = Clean;
	Creation.Partition = Partition;
	Creation.WeaponType = GetChoice().WeaponType;
	Creation.DamageType = GetChoice().DamageType;
	Creation.Look = LookChoices()->GetLook(); // A new character's: the look chosen.
	Creation.bPending = true; // A new character's: the creation handed over.
	ShowCreationRefusal(FString());

	// THE CAPITAL, THE EMPIRE MAP'S HOME, where the new character's run stands its opening wave. The sandbox until issue
	// #2733 slice 2, ruled by the project owner on 2026-11-17: "Character select's Start and Continue go there."
	Requested = UCataclysmCharacterSelectWidget::CapitalMap;
	// THE PLAY LOOP: the character begun, and where it goes. Issue #2733 slice 4.
	FCataclysmPlayLoopLog::Say(FCataclysmPlayLoopLog::NewCharacterLine(Clean, Creation.WeaponType, Creation.DamageType));
	// NOT IN AN AUTOMATION TEST, which cannot travel; it reads `LevelRequested`.
	if (!GIsAutomationTesting)
	{
		UGameplayStatics::OpenLevel(this, FName(*Requested));
	}
	return true;
}

bool UCataclysmNewCharacterWidget::Confirm()
{
	return ConfirmInto(nullptr);
}

void UCataclysmNewCharacterWidget::GoBack()
{
	if (ACataclysmFrontEndPlayerController* FrontEnd = Cast<ACataclysmFrontEndPlayerController>(GetOwningPlayer()))
	{
		FrontEnd->ShowTheSelectScreen();
	}
}

void UCataclysmNewCharacterWidget::TypeName(const FString& Typed)
{
	if (NameBox)
	{
		NameBox->SetText(FText::FromString(Typed));
	}
	SetName(Typed);
}

/** How the left side divides. A NAMED NAMESPACE: unity build. */
namespace CataclysmNewCharacterLook
{
	/** The room inside the column: its width, `NEW_CHARACTER_CHOICES_WIDTH` in the generator, less 32 at each side. */
	constexpr float RoomPx = 496.0f;

	/** The width of one of `Across` buttons side by side. Whole units, so that the last one never falls into a second line. */
	float CellWidth(int32 Across)
	{
		return FMath::FloorToFloat((RoomPx - (Across - 1) * CataclysmFrontEndLook::CellGapPx) / Across);
	}

	/** Every choice button of `Box` in the front end's look, `Across` of them in a line, and the word chosen beside the heading. */
	void Dress(UPanelWidget* Box, int32 Across, UTextBlock* Value)
	{
		FText Chosen;
		for (int32 Index = 0; Box && Index < Box->GetChildrenCount(); ++Index)
		{
			if (UCataclysmChoiceButton* Button = Cast<UCataclysmChoiceButton>(Box->GetChildAt(Index)))
			{
				Button->SetFrontEndFace(FVector2D(CellWidth(Across), CataclysmFrontEndLook::ButtonHeightPx), CataclysmFrontEndLook::ChoiceWordScale);
				Chosen = Button->IsChosen() ? Button->GetLabel() : Chosen;
			}
		}
		if (Value)
		{
			Value->SetText(Chosen);
		}
	}
}

void UCataclysmNewCharacterWidget::LayOut()
{
	namespace Look = CataclysmFrontEndLook;
	UCanvasPanel* Root = WidgetTree ? Cast<UCanvasPanel>(WidgetTree->RootWidget) : nullptr;
	UBorder* Left = WidgetTree ? Cast<UBorder>(WidgetTree->FindWidget(TEXT("Backdrop"))) : nullptr;
	const UCanvasPanelSlot* LeftSlot = Left ? Cast<UCanvasPanelSlot>(Left->Slot) : nullptr;
	const UCanvasPanelSlot* RightSlot = LookHolder ? Cast<UCanvasPanelSlot>(LookHolder->Slot) : nullptr;
	if (bLaidOut || !Root || !LeftSlot || !RightSlot || !NameBox || !LethalityBox || !SoloSelfFoundBox || !PopulationBox || !WeaponTypeBox
		|| !DamageTypeBox || !UnlockedLabel || !SummaryLabel || !RefusalLabel || !CreationRefusalLabel || !ConfirmButton || !BackButton)
	{
		return;
	}
	bLaidOut = true;

	Look::DressGround(*Left, FMargin(32.0f, 28.0f));
	Look::DressGround(*LookHolder, FMargin(28.0f));
	Look::AddEdge(*WidgetTree, *Root, LeftSlot->GetOffsets().Right, /*bRight=*/false);
	Look::AddEdge(*WidgetTree, *Root, RightSlot->GetOffsets().Right, /*bRight=*/true);

	UVerticalBox* Column = WidgetTree->ConstructWidget<UVerticalBox>();
	if (TitleLabel)
	{
		Look::DressWords(*TitleLabel, Look::TitlePoints, Look::Ink());
		Column->AddChildToVerticalBox(TitleLabel);
	}
	Look::AddHeading(*WidgetTree, *Column, TEXT("Name"), Look::PartGapPx);
	Look::DressNameBox(*NameBox);
	NameBox->SetHintText(FText::FromString(TEXT("Type a name")));
	Look::AddHeld(*WidgetTree, *Column, *NameBox, Look::ButtonHeightPx);

	const auto AddPart = [this, Column](const TCHAR* Heading, UPanelWidget* Choices)
	{
		UTextBlock* Value = Look::AddHeading(*WidgetTree, *Column, Heading, Look::PartGapPx);
		if (UWrapBox* Lines = Cast<UWrapBox>(Choices))
		{
			Lines->SetInnerSlotPadding(FVector2D(Look::CellGapPx, Look::CellGapPx));
			// THE WIDTH IS SAID, so that the first frame wraps where every later one does.
			Lines->SetExplicitWrapSize(true);
			Lines->SetWrapSize(CataclysmNewCharacterLook::RoomPx);
		}
		Column->AddChildToVerticalBox(Choices);
		return Value;
	};
	LethalityValue = AddPart(TEXT("Lethality"), LethalityBox);

	// THE WORDS STAND IN THE BOX'S OWN WIDGET, so that a press on them sets the mark too.
	Look::DressCheckBox(*SoloSelfFoundBox);
	SoloSelfFoundBox->SetContent(Look::AddWords(*WidgetTree, TEXT("Solo Self-Found"), Look::WordPoints, Look::Ink()));
	Column->AddChildToVerticalBox(SoloSelfFoundBox)->SetPadding(FMargin(0.0f, 10.0f, 0.0f, 0.0f));

	PopulationValue = AddPart(TEXT("Population"), PopulationBox);
	WeaponValue = AddPart(TEXT("Weapon"), WeaponTypeBox);
	DamageValue = AddPart(TEXT("Damage type"), DamageTypeBox);

	// WHAT FOLLOWS FROM THE TWO, quiet.
	for (UTextBlock* Line : {UnlockedLabel.Get(), SummaryLabel.Get()})
	{
		Look::DressWords(*Line, Look::SmallPoints, Look::Grey());
		Column->AddChildToVerticalBox(Line)->SetPadding(FMargin(0.0f, 10.0f, 0.0f, 0.0f));
	}
	Look::AddTheRest(*WidgetTree, *Column);
	for (UTextBlock* Line : {RefusalLabel.Get(), CreationRefusalLabel.Get()})
	{
		Look::DressWords(*Line, Look::WordPoints, Look::Ink());
		Column->AddChildToVerticalBox(Line)->SetPadding(FMargin(0.0f, 0.0f, 0.0f, Look::HeadingGapPx));
	}
	Look::AddTheFoot(*WidgetTree, *Column, *ConfirmButton, *BackButton);
	Left->SetContent(Column);

	// THE NAME IS WHAT A NEW CHARACTER BEGINS WITH: the box is typed into at once, and Tab goes on from there.
	SetDesiredFocusWidget(NameBox);
}

void UCataclysmNewCharacterWidget::DressTheChoices()
{
	if (!bLaidOut)
	{
		return;
	}
	namespace Mine = CataclysmNewCharacterLook;
	Mine::Dress(LethalityBox, 3, LethalityValue);
	Mine::Dress(PopulationBox, 2, PopulationValue);
	Mine::Dress(WeaponTypeBox, 4, WeaponValue);
	Mine::Dress(DamageTypeBox, 4, DamageValue);
	CataclysmFrontEndLook::DressStrong(ConfirmButton, CanConfirm());
	CataclysmFrontEndLook::DressQuiet(BackButton);
	// THE WEAPON AND THE DAMAGE TYPE STAND BESIDE THEIR HEADINGS, so this line has something to say only while the pair lacks skills:
	// each of `UCataclysmCharacterCreation::SummaryFor`'s three ways to say that ends in "yet".
	const bool bLacksSkills = SummaryText().ToString().Contains(TEXT(" yet"));
	SummaryLabel->SetVisibility(bLacksSkills ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	RefusalLabel->SetVisibility(RefusalText().IsEmpty() ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
}

void UCataclysmNewCharacterWidget::RefreshDisplay()
{
	Super::RefreshDisplay();
	DressTheChoices();
}

TSharedRef<SWidget> UCataclysmNewCharacterWidget::RebuildWidget()
{
	LayOut();
	return UCataclysmFigureArea::FitToTheScreen(*this, Super::RebuildWidget());
}

void UCataclysmNewCharacterWidget::NativeConstruct()
{
	Super::NativeConstruct();
	if (NameBox)
	{
		// ENTER LEAVES THE BOX TYPED INTO. By the engine's default it takes the keyboard from everything until a click.
		NameBox->SetClearKeyboardFocusOnCommit(false);
		NameBox->OnTextChanged.AddDynamic(this, &UCataclysmNewCharacterWidget::HandleNameChanged);
	}
	if (SoloSelfFoundBox)
	{
		SoloSelfFoundBox->SetIsChecked(Partition.bSoloSelfFound);
		SoloSelfFoundBox->OnCheckStateChanged.AddDynamic(this, &UCataclysmNewCharacterWidget::HandleSoloSelfFoundChanged);
	}
	if (BackButton)
	{
		BackButton->OnClicked.AddDynamic(this, &UCataclysmNewCharacterWidget::HandleBackClicked);
	}
	UCataclysmCharacterLookPanel* Choices = LookChoices();
	if (ACataclysmFigureStage* const On = Stage())
	{
		// A CHARACTER BEING MADE HAS NOTHING ON: the stage may have shown one that exists before.
		On->Wears({});
	}
	Choices->UseStage(Stage());
	if (LookHolder)
	{
		LookHolder->SetContent(Choices);
	}
	if (FigureArea && GetOwningPlayer())
	{
		UCataclysmFigureArea* Area = CreateWidget<UCataclysmFigureArea>(this);
		Area->UseStage(Stage());
		FigureArea->SetPadding(FMargin(0.0f));
		FigureArea->SetContent(Area);
	}
	FillTheLockedChoices();
}

UCataclysmCharacterLookPanel* UCataclysmNewCharacterWidget::LookChoices()
{
	if (!LookPanel)
	{
		// WITHOUT A PLAYER THERE IS NO WIDGET TO MAKE, only the look: a test's screen is one.
		LookPanel = GetOwningPlayer() ? CreateWidget<UCataclysmCharacterLookPanel>(this) : NewObject<UCataclysmCharacterLookPanel>(this);
	}
	return LookPanel;
}

void UCataclysmNewCharacterWidget::FillTheLockedChoices()
{
	const TSubclassOf<UCataclysmChoiceButton> ButtonClass = ChoiceButtonClass.LoadSynchronous();
	if (!ButtonClass)
	{
		return;
	}
	// THE BUTTONS ARE MADE ONCE AND UPDATED AFTERWARDS, as `FillChoicePanel` does for the weapons. This runs from a button's own click: to make
	// new ones took away the button that had the keyboard, and Tab, the arrows and Enter then did nothing until a click of the mouse.
	const auto ButtonAt = [this, &ButtonClass](UPanelWidget& Box, int32 Index, bool& bOutMade)
	{
		bOutMade = Index >= Box.GetChildrenCount();
		return bOutMade ? CreateWidget<UCataclysmChoiceButton>(this, ButtonClass) : Cast<UCataclysmChoiceButton>(Box.GetChildAt(Index));
	};
	const UEnum* Lethalities = StaticEnum<ECataclysmLethality>();
	if (LethalityBox)
	{
		int32 Index = 0;
		for (const ECataclysmLethality Each : {ECataclysmLethality::Standard, ECataclysmLethality::Hardcore,
											   ECataclysmLethality::Heretic})
		{
			bool bMade = false;
			if (UCataclysmChoiceButton* Button = ButtonAt(*LethalityBox, Index++, bMade))
			{
				Button->SetChoice(FName(*FString::FromInt(static_cast<int32>(Each))),
								  Lethalities->GetDisplayNameTextByValue(static_cast<int64>(Each)),
								  /*bInChosen=*/Partition.Lethality == Each, /*bInAvailable=*/true);
				if (bMade)
				{
					Button->OnChoiceClicked.AddDynamic(this, &UCataclysmNewCharacterWidget::HandleLethalityClicked);
					LethalityBox->AddChild(Button);
				}
			}
		}
	}
	if (PopulationBox)
	{
		int32 Index = 0;
		for (const ECataclysmPopulation Each : {ECataclysmPopulation::Offline, ECataclysmPopulation::Online})
		{
			bool bMade = false;
			if (UCataclysmChoiceButton* Button = ButtonAt(*PopulationBox, Index++, bMade))
			{
				const bool bOffline = Each == ECataclysmPopulation::Offline;
				Button->SetChoice(FName(*FString::FromInt(static_cast<int32>(Each))),
								  // SHORT: the choices stand in a column at the screen's left now. Why not is `OnlineIsNotBuilt`.
								  FText::FromString(bOffline ? TEXT("Offline") : TEXT("Online: not yet")),
								  /*bInChosen=*/Partition.Population == Each, /*bInAvailable=*/bOffline);
				if (bMade)
				{
					Button->OnChoiceClicked.AddDynamic(this, &UCataclysmNewCharacterWidget::HandlePopulationClicked);
					PopulationBox->AddChild(Button);
				}
			}
		}
	}
	UCataclysmChoiceButton::GiveEveryButtonThePlainFace(*this);
	DressTheChoices();
}

void UCataclysmNewCharacterWidget::HandleNameChanged(const FText& Text)
{
	SetName(Text.ToString());
}

void UCataclysmNewCharacterWidget::HandleSoloSelfFoundChanged(bool bIsChecked)
{
	SetSoloSelfFound(bIsChecked);
}

void UCataclysmNewCharacterWidget::HandleLethalityClicked(FName Value)
{
	ChooseLethality(static_cast<ECataclysmLethality>(FCString::Atoi(*Value.ToString())));
}

void UCataclysmNewCharacterWidget::HandlePopulationClicked(FName Value)
{
	ChoosePopulation(static_cast<ECataclysmPopulation>(FCString::Atoi(*Value.ToString())));
}

void UCataclysmNewCharacterWidget::HandleBackClicked()
{
	GoBack();
}

ACataclysmFigureStage* UCataclysmNewCharacterWidget::Stage() const
{
	if (ACataclysmFigureStage* Given = GivenStage.Get())
	{
		return Given;
	}
	const ACataclysmFrontEndPlayerController* FrontEnd = Cast<ACataclysmFrontEndPlayerController>(GetOwningPlayer());
	return FrontEnd ? FrontEnd->FigureStage() : nullptr;
}

void UCataclysmNewCharacterWidget::UseStage(ACataclysmFigureStage* InStage)
{
	GivenStage = InStage;
	if (InStage)
	{
		// A CHARACTER BEING MADE HAS NOTHING ON: the stage may have shown one that exists before.
		InStage->Wears({});
	}
	LookChoices()->UseStage(InStage);
}

void UCataclysmNewCharacterWidget::ShowCreationRefusal(const FString& Why)
{
	CreationRefusal = Why;
	if (CreationRefusalLabel)
	{
		CreationRefusalLabel->SetText(FText::FromString(Why));
	}
}
