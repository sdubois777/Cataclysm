// Copyright Stephen Dubois. All Rights Reserved.

#include "Interface/CataclysmCharacterSelectWidget.h"

#include "Components/Border.h"
#include "Components/Button.h"
#include "Blueprint/WidgetTree.h"
#include "Components/EditableTextBox.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/PanelWidget.h"
#include "Components/ScrollBoxSlot.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Interface/CataclysmChoiceButton.h"
#include "Interface/CataclysmFrontEndLook.h"
#include "Kismet/GameplayStatics.h"
#include "Player/CataclysmFrontEndGameMode.h"
#include "Player/CataclysmGameInstance.h"
#include "Player/CataclysmGameMode.h"
#include "Player/CataclysmPlayLoopLog.h"
#include "Save/CataclysmSaveWriter.h"

FString UCataclysmCharacterSelectWidget::RowText(const FCataclysmCharacterSummary& Row)
{
	return FString::Printf(TEXT("%s, %s"), *RowName(Row), *RowDetails(Row));
}

FString UCataclysmCharacterSelectWidget::RowName(const FCataclysmCharacterSummary& Row)
{
	return !Row.bReadable ? FString(TEXT("Unreadable save")) : Row.Name.IsEmpty() ? FString(TEXT("(unnamed)")) : Row.Name;
}

FString UCataclysmCharacterSelectWidget::RowDetails(const FCataclysmCharacterSummary& Row)
{
	if (!Row.bReadable)
	{
		return FString::Printf(TEXT("%s: %s"), *Row.SlotName, *Row.Why);
	}

	const UEnum* Lethality = StaticEnum<ECataclysmLethality>();
	const UEnum* Population = StaticEnum<ECataclysmPopulation>();
	FString Run = TEXT("no run");
	if (Row.bInARun && !Row.bRunReadable)
	{
		Run = TEXT("a run that cannot be read");
	}
	else if (Row.bInARun)
	{
		Run = FString::Printf(TEXT("in a run: day %d"), Row.Day);
		if (Row.Floor > 0)
		{
			Run += FString::Printf(TEXT(", floor %d of %s"), Row.Floor, *Row.Dungeon.ToString());
		}
	}
	return FString::Printf(TEXT("level %d, %s, tier %d%s, %s, %s, %s"), Row.Level,
						   *Lethality->GetDisplayNameTextByValue(static_cast<int64>(Row.Partition.Lethality)).ToString(),
						   Row.DifficultyTier,
						   Row.Partition.bSoloSelfFound ? TEXT(", Solo Self-Found") : TEXT(""),
						   *Population->GetDisplayNameTextByValue(static_cast<int64>(Row.Partition.Population)).ToString(),
						   Row.WeaponType.IsEmpty() ? TEXT("no weapon type") : *Row.WeaponType, *Run);
}

bool UCataclysmCharacterSelectWidget::MapToContinue(const FCataclysmCharacterSummary& Row, FString& OutMap,
													 FString& OutWhy)
{
	if (!Row.bReadable)
	{
		OutWhy = FString::Printf(TEXT("this save cannot be read: %s"), *Row.Why);
		return false;
	}
	// A RUN SAVED INSIDE A DUNGEON LOADS ONLY IN A DUNGEON LEVEL (`FCataclysmSaveLoad::CharacterAndRun` refuses it
	// anywhere else); every other run, and a character in none, loads in the capital, the empire map's home -- a run
	// saved on the sandbox's floor included, which the capital accepts without that floor's creatures. The sandbox until
	// issue #2733 slice 2, ruled by the project owner on 2026-11-17: "Character select's Start and Continue go there."
	const bool bInADungeon = Row.bInARun && Row.bRunReadable && Row.Floor > 0
		&& Row.Dungeon != FName(ACataclysmGameMode::SandboxFloorName);
	OutMap = bInADungeon ? DungeonMap : CapitalMap; // A Continue's: the level its run needs.
	return true;
}

void UCataclysmCharacterSelectWidget::NativeConstruct()
{
	Super::NativeConstruct();
	if (NewButton)
	{
		NewButton->OnClicked.AddDynamic(this, &UCataclysmCharacterSelectWidget::HandleNewClicked);
	}
	if (DeleteButton)
	{
		DeleteButton->OnClicked.AddDynamic(this, &UCataclysmCharacterSelectWidget::HandleDeleteClicked);
	}
	if (ConfirmDeleteButton)
	{
		ConfirmDeleteButton->OnClicked.AddDynamic(this, &UCataclysmCharacterSelectWidget::HandleConfirmDeleteClicked);
	}
	if (CancelButton)
	{
		CancelButton->OnClicked.AddDynamic(this, &UCataclysmCharacterSelectWidget::HandleCancelClicked);
	}
	if (ConfirmNameBox)
	{
		// ENTER LEAVES THE BOX TYPED INTO. By the engine's default it takes the keyboard from everything until a click.
		ConfirmNameBox->SetClearKeyboardFocusOnCommit(false);
		ConfirmNameBox->OnTextChanged.AddDynamic(this, &UCataclysmCharacterSelectWidget::HandleConfirmNameChanged);
	}
	ShowConfirmation();
	if (TitleLabel)
	{
		TitleLabel->SetText(FText::FromString(TEXT("Choose a character")));
	}
	Refresh();
}

void UCataclysmCharacterSelectWidget::Refresh()
{
	Shown = FCataclysmSaveLoad::SavedCharacters(UCataclysmSaveWriter::UserIndex);

	// THE REASON THE LAST LOAD WAS REFUSED, shown once.
	if (UCataclysmGameInstance* Instance = OwnInstance(); Instance && !Instance->LastLoadRefusal.IsEmpty())
	{
		ShowRefusal(Instance->LastLoadRefusal);
		Instance->LastLoadRefusal.Empty();
	}

	ShowRows();
}

void UCataclysmCharacterSelectWidget::ShowRows()
{
	if (TitleLabel)
	{
		TitleLabel->SetText(FText::FromString(bDeleteMode ? TEXT("Choose a character to delete")
														  : TEXT("Choose a character")));
	}
	if (!CharacterList)
	{
		return;
	}
	CharacterList->ClearChildren();
	const TSubclassOf<UCataclysmChoiceButton> ButtonClass = ChoiceButtonClass.LoadSynchronous();
	if (!ButtonClass)
	{
		return;
	}
	namespace Look = CataclysmFrontEndLook;
	const auto Add = [this](UWidget* Row)
	{
		if (UScrollBoxSlot* RowSlot = Cast<UScrollBoxSlot>(CharacterList->AddChild(Row)))
		{
			RowSlot->SetPadding(FMargin(0.0f, 0.0f, 0.0f, Look::RowGapPx));
		}
	};
	for (int32 Index = 0; Index < Shown.Num(); ++Index)
	{
		if (UCataclysmChoiceButton* Button = CreateWidget<UCataclysmChoiceButton>(this, ButtonClass))
		{
			// IN DELETE MODE AN UNREADABLE ROW IS CLICKABLE TOO: it holds one of the 24, and deleting is how it is freed (Q2).
			// THE NAME FIRST and in the size it was made with; what else there is to say of the character stands quieter behind it.
			Button->SetFrontEndFace(FVector2D(0.0, Look::RowHeightPx), 1.0f);
			Button->SetNote(RowDetails(Shown[Index]));
			Button->SetChoice(FName(*FString::FromInt(Index)), FText::FromString(RowName(Shown[Index])),
							  /*bInChosen=*/false, /*bInAvailable=*/bDeleteMode || Shown[Index].bReadable);
			Button->OnChoiceClicked.AddDynamic(this, &UCataclysmCharacterSelectWidget::HandleRowClicked);
			UCataclysmChoiceButton* LookButton =
				CanChangeLookAt(Index) && WidgetTree ? CreateWidget<UCataclysmChoiceButton>(this, ButtonClass) : nullptr;
			if (!LookButton)
			{
				Add(Button);
				continue;
			}
			// BESIDE THE CHARACTER, one press away: the owner on lists that are clicked through, 2026-12-27.
			LookButton->SetFrontEndFace(FVector2D(136.0, Look::RowHeightPx), Look::ChoiceWordScale);
			LookButton->SetChoice(FName(*FString::FromInt(Index)), FText::FromString(ChangeLookText), /*bInChosen=*/false,
								  /*bInAvailable=*/true);
			LookButton->OnChoiceClicked.AddDynamic(this, &UCataclysmCharacterSelectWidget::HandleChangeLookClicked);
			UHorizontalBox* Row = WidgetTree->ConstructWidget<UHorizontalBox>();
			Row->AddChildToHorizontalBox(Button)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
			Row->AddChildToHorizontalBox(LookButton)->SetPadding(FMargin(8.0f, 0.0f, 0.0f, 0.0f));
			Add(Row);
		}
	}
	UCataclysmChoiceButton::GiveEveryButtonThePlainFace(*this);
	DressTheButtons();
}

void UCataclysmCharacterSelectWidget::DressTheButtons()
{
	namespace Look = CataclysmFrontEndLook;
	Look::DressStrong(NewButton);
	Look::DressQuiet(DeleteButton);
	Look::DressQuiet(ConfirmDeleteButton);
	Look::DressQuiet(CancelButton);
	if (UTextBlock* Words = NewButton ? Cast<UTextBlock>(NewButton->GetContent()) : nullptr)
	{
		// AS HIGH AS THE ROWS, so its words are as large as a name.
		Words->SetFontSize(Look::NamePoints);
	}
}

void UCataclysmCharacterSelectWidget::LayOut()
{
	namespace Look = CataclysmFrontEndLook;
	UBorder* Page = WidgetTree ? Cast<UBorder>(WidgetTree->FindWidget(TEXT("Backdrop"))) : nullptr;
	if (bLaidOut || !Page || !CharacterList || !RefusalLabel || !NewButton || !DeleteButton || !ConfirmPanel || !ConfirmText
		|| !ConfirmNameBox)
	{
		return;
	}
	bLaidOut = true;

	Look::DressGround(*Page, FMargin(48.0f, 36.0f));
	Page->SetHorizontalAlignment(HAlign_Center);
	USizeBox* Sheet = WidgetTree->ConstructWidget<USizeBox>();
	Sheet->SetWidthOverride(Look::ListWidthPx);
	UVerticalBox* Column = WidgetTree->ConstructWidget<UVerticalBox>();
	Sheet->SetContent(Column);

	if (TitleLabel)
	{
		Look::DressWords(*TitleLabel, Look::TitlePoints, Look::Ink());
		Column->AddChildToVerticalBox(TitleLabel)->SetPadding(FMargin(0.0f, 0.0f, 0.0f, Look::PartGapPx));
	}
	Look::DressWords(*RefusalLabel, Look::WordPoints, Look::Ink());
	Column->AddChildToVerticalBox(RefusalLabel)->SetPadding(FMargin(0.0f, 0.0f, 0.0f, Look::HeadingGapPx));
	Column->AddChildToVerticalBox(CharacterList)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));

	// AT THE FOOT, side by side, a new character first.
	UHorizontalBox* Foot = WidgetTree->ConstructWidget<UHorizontalBox>();
	const auto AddToFoot = [this, Foot](UButton* Button, float Width, float Before)
	{
		USizeBox* Room = WidgetTree->ConstructWidget<USizeBox>();
		Room->SetWidthOverride(Width);
		Room->SetHeightOverride(Look::RowHeightPx);
		Room->SetContent(Button);
		Foot->AddChildToHorizontalBox(Room)->SetPadding(FMargin(Before, 0.0f, 0.0f, 0.0f));
	};
	AddToFoot(NewButton, 260.0f, 0.0f);
	AddToFoot(DeleteButton, 200.0f, 8.0f);
	Column->AddChildToVerticalBox(Foot)->SetPadding(FMargin(0.0f, Look::PartGapPx, 0.0f, 0.0f));

	// WHAT A DELETE ASKS, under both: the words, the box the name is typed into, and its two buttons.
	Column->AddChildToVerticalBox(ConfirmPanel)->SetPadding(FMargin(0.0f, Look::PartGapPx, 0.0f, 0.0f));
	Look::DressWords(*ConfirmText, Look::WordPoints, Look::Ink());
	Look::DressNameBox(*ConfirmNameBox);
	ConfirmNameBox->SetMinDesiredWidth(360.0f);
	if (UVerticalBoxSlot* BoxSlot = Cast<UVerticalBoxSlot>(ConfirmNameBox->Slot))
	{
		BoxSlot->SetHorizontalAlignment(HAlign_Left);
		BoxSlot->SetPadding(FMargin(0.0f, Look::HeadingGapPx, 0.0f, Look::HeadingGapPx));
	}
	if (UHorizontalBoxSlot* CancelSlot = CancelButton ? Cast<UHorizontalBoxSlot>(CancelButton->Slot) : nullptr)
	{
		CancelSlot->SetPadding(FMargin(Look::CellGapPx, 0.0f, 0.0f, 0.0f));
	}
	Page->SetContent(Sheet);
	DressTheButtons();
}

TSharedRef<SWidget> UCataclysmCharacterSelectWidget::RebuildWidget()
{
	LayOut();
	return Super::RebuildWidget();
}

FString UCataclysmCharacterSelectWidget::ConfirmationWordFor(const FCataclysmCharacterSummary& Row)
{
	return Row.bReadable && !Row.Name.IsEmpty() ? Row.Name : FString(DeleteWord);
}

bool UCataclysmCharacterSelectWidget::ConfirmationMatches(const FCataclysmCharacterSummary& Row, const FString& InTyped)
{
	return InTyped.Equals(ConfirmationWordFor(Row), ESearchCase::CaseSensitive); // A delete's: the name typed exactly.
}

FString UCataclysmCharacterSelectWidget::DeleteWarning(const FCataclysmCharacterSummary& Row)
{
	if (!Row.bReadable)
	{
		return FString::Printf(
			TEXT("Delete the unreadable save %s? This cannot be undone. It cannot be read, so whether it was Solo "
				 "Self-Found, with its own empire upgrade tree and private stash, cannot be told. Any run it had cannot be "
				 "found and stays, and its backups are kept, as the only way to recover it. Type %s to confirm."),
			*Row.SlotName, DeleteWord);
	}
	FString Text = FString::Printf(TEXT("Delete %s? This cannot be undone."),
								   Row.Name.IsEmpty() ? TEXT("this unnamed character") : *Row.Name);
	if (Row.bInARun && Row.bRunReadable)
	{
		Text += FString::Printf(TEXT(" Its run, on day %d, is deleted with it."), Row.Day);
	}
	else if (Row.bInARun)
	{
		Text += TEXT(" Its run is deleted with it.");
	}
	if (Row.Partition.bSoloSelfFound) // A delete's: the Solo Self-Found warning.
	{
		Text += TEXT(" It is Solo Self-Found: its own empire upgrade tree and its private stash are destroyed with it.");
	}
	Text += FString::Printf(TEXT(" Type %s to confirm."), Row.Name.IsEmpty() ? DeleteWord : TEXT("its name"));
	return Text;
}

void UCataclysmCharacterSelectWidget::SetDeleteMode(bool bOn)
{
	bDeleteMode = bOn;
	CancelDelete();
	ShowRows();
}

bool UCataclysmCharacterSelectWidget::AskToDeleteAt(int32 Index)
{
	if (!Shown.IsValidIndex(Index))
	{
		ShowRefusal(TEXT("there is no such character"));
		return false;
	}
	PendingDelete = Index;
	Typed.Empty();
	Confirmation = DeleteWarning(Shown[Index]);
	if (ConfirmNameBox)
	{
		ConfirmNameBox->SetText(FText::GetEmpty());
	}
	ShowConfirmation();
	return true;
}

void UCataclysmCharacterSelectWidget::SetConfirmationTyped(const FString& InTyped)
{
	Typed = InTyped;
	ShowConfirmation();
}

bool UCataclysmCharacterSelectWidget::CanConfirmDelete() const
{
	return Shown.IsValidIndex(PendingDelete) && ConfirmationMatches(Shown[PendingDelete], Typed);
}

bool UCataclysmCharacterSelectWidget::ConfirmDelete()
{
	if (!CanConfirmDelete()) // A delete's: refused until the name is typed.
	{
		ShowRefusal(Shown.IsValidIndex(PendingDelete)
						? FString::Printf(TEXT("type %s exactly to delete it"),
										  *ConfirmationWordFor(Shown[PendingDelete]))
						: FString(TEXT("choose a character to delete first")));
		return false;
	}
	TArray<FCataclysmCharacterSummary> Others = Shown;
	Others.RemoveAt(PendingDelete);
	FString Why;
	const bool bDeleted = FCataclysmSaveLoad::DeleteCharacter(Shown[PendingDelete], Others, UCataclysmSaveWriter::UserIndex,
															  GetWorld(), Deleted, Why);
	if (!bDeleted)
	{
		ShowRefusal(Why);
		return false;
	}
	ShowRefusal(FString());
	bDeleteMode = false;
	CancelDelete();
	Refresh();
	return true;
}

void UCataclysmCharacterSelectWidget::CancelDelete()
{
	PendingDelete = INDEX_NONE;
	Typed.Empty();
	Confirmation.Empty();
	ShowConfirmation();
}

void UCataclysmCharacterSelectWidget::ShowConfirmation()
{
	const bool bOpen = Shown.IsValidIndex(PendingDelete);
	if (ConfirmPanel)
	{
		const bool bCloses = !bOpen && ConfirmPanel->GetVisibility() == ESlateVisibility::Visible;
		ConfirmPanel->SetVisibility(bOpen ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
		// THE KEYBOARD STAYS ON THE SCREEN. The button it is on, Cancel or Delete, goes with the panel, and nothing would have it then.
		if (bCloses && DeleteButton)
		{
			DeleteButton->SetKeyboardFocus();
		}
	}
	if (ConfirmText)
	{
		ConfirmText->SetText(FText::FromString(Confirmation));
	}
	if (ConfirmDeleteButton)
	{
		ConfirmDeleteButton->SetIsEnabled(CanConfirmDelete());
	}
}

bool UCataclysmCharacterSelectWidget::ContinueAt(int32 Index, UCataclysmGameInstance* Instance)
{
	if (!Shown.IsValidIndex(Index))
	{
		ShowRefusal(TEXT("there is no such character"));
		return false;
	}
	FString Map;
	FString Why;
	if (!MapToContinue(Shown[Index], Map, Why))
	{
		ShowRefusal(Why);
		return false;
	}
	Instance = Instance ? Instance : OwnInstance();
	if (!Instance)
	{
		ShowRefusal(TEXT("there is no game instance of this game's class to hand the character to"));
		return false;
	}
	Instance->PendingCharacterId = Shown[Index].CharacterId; // A Continue's: the character handed over.
	Instance->LastLoadRefusal.Empty();
	// THE PLAY LOOP: the character continued, and the level it opens. Issue #2733 slice 4.
	FCataclysmPlayLoopLog::Say(FCataclysmPlayLoopLog::ContinueLine(Shown[Index].Name, Map == DungeonMap));
	Open(Map);
	return true;
}

bool UCataclysmCharacterSelectWidget::StartNew(UCataclysmGameInstance* Instance)
{
	bNewCharacterRequested = false;
	if (!HasRoomForANewCharacter(Shown.Num()))
	{
		ShowRefusal(FString::Printf(TEXT("this account holds %d characters, the most it may; delete one to make another"),
									MostCharacters));
		return false;
	}
	Instance = Instance ? Instance : OwnInstance();
	if (Instance)
	{
		Instance->PendingCharacterId.Invalidate();
	}

	// THE NEW-CHARACTER SCREEN, in this screen's place. Select-screen step 4a.
	bNewCharacterRequested = true;
	if (ACataclysmFrontEndPlayerController* FrontEnd = Cast<ACataclysmFrontEndPlayerController>(GetOwningPlayer());
		FrontEnd && !FrontEnd->ShowTheNewCharacterScreen())
	{
		// THE ASSET MISSING, as between steps 4a and 4b: this screen stays, and says why.
		bNewCharacterRequested = false;
		ShowRefusal(NewCharacterScreenMissing);
		return false;
	}
	return true;
}

bool UCataclysmCharacterSelectWidget::CanChangeLookAt(int32 Index) const
{
	return !bDeleteMode && Shown.IsValidIndex(Index) && Shown[Index].bReadable;
}

bool UCataclysmCharacterSelectWidget::ChangeLookAt(int32 Index)
{
	if (!CanChangeLookAt(Index))
	{
		ShowRefusal(TEXT("this character's look cannot be changed"));
		return false;
	}
	FString Why = TEXT("there is no front end to show it");
	ACataclysmFrontEndPlayerController* FrontEnd = Cast<ACataclysmFrontEndPlayerController>(GetOwningPlayer());
	if (!FrontEnd || !FrontEnd->ShowTheChangeLookScreen(Shown[Index].CharacterId, Shown[Index].Name, Why))
	{
		ShowRefusal(FString::Printf(TEXT("the look cannot be changed: %s"), *Why));
		return false;
	}
	return true;
}

void UCataclysmCharacterSelectWidget::HandleChangeLookClicked(FName Value)
{
	ChangeLookAt(FCString::Atoi(*Value.ToString()));
}

void UCataclysmCharacterSelectWidget::HandleRowClicked(FName Value)
{
	ClickRow(FCString::Atoi(*Value.ToString()));
}

void UCataclysmCharacterSelectWidget::ClickRow(int32 Index)
{
	if (bDeleteMode) // A delete's: in delete mode a row asks, and never continues.
	{
		AskToDeleteAt(Index);
		return;
	}
	ContinueAt(Index);
}

void UCataclysmCharacterSelectWidget::HandleDeleteClicked()
{
	SetDeleteMode(!bDeleteMode);
}

void UCataclysmCharacterSelectWidget::HandleConfirmDeleteClicked()
{
	ConfirmDelete();
}

void UCataclysmCharacterSelectWidget::HandleCancelClicked()
{
	CancelDelete();
}

void UCataclysmCharacterSelectWidget::HandleConfirmNameChanged(const FText& Text)
{
	SetConfirmationTyped(Text.ToString());
}

void UCataclysmCharacterSelectWidget::HandleNewClicked()
{
	StartNew();
}

UCataclysmGameInstance* UCataclysmCharacterSelectWidget::OwnInstance() const
{
	return Cast<UCataclysmGameInstance>(GetGameInstance());
}

void UCataclysmCharacterSelectWidget::ShowRefusal(const FString& Why)
{
	Refusal = Why;
	if (RefusalLabel)
	{
		RefusalLabel->SetText(FText::FromString(Why));
	}
}

void UCataclysmCharacterSelectWidget::Open(const FString& Map)
{
	Requested = Map;
	// NOT IN AN AUTOMATION TEST, which cannot travel; it reads `LevelRequested`.
	if (!GIsAutomationTesting)
	{
		UGameplayStatics::OpenLevel(this, FName(*Map));
	}
}
