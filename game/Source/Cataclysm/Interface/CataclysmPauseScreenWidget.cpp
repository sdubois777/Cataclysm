// Copyright Stephen Dubois. All Rights Reserved.

#include "Interface/CataclysmPauseScreenWidget.h"
#include "Cataclysm.h"
#include "Interface/CataclysmInventoryScreen.h"
#include "Player/CataclysmGameUserSettings.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Save/CataclysmSaveStorage.h"
#include "Player/CataclysmPlayerController.h"
#include "Blueprint/WidgetTree.h"
#include "Brushes/SlateColorBrush.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "Misc/OutputDevice.h"
#include "Styling/SlateTypes.h"

/**
 * How the pause screen looks. A NAMED NAMESPACE AND NOT AN ANONYMOUS ONE: the module is built as a unity build, which
 * joins its .cpp files, and two anonymous namespaces holding one name collide
 * (`tools/tests/test_no_two_files_share_an_anonymous_helper.py`). Every figure here is a look, and a judgement.
 */
namespace CataclysmPauseScreenLook
{
	constexpr float TitleFontPx = 28.0f;
	constexpr float ButtonFontPx = 18.0f;
	constexpr float HintFontPx = 12.0f;
	constexpr float PanelPaddingPx = 32.0f;
	constexpr float GapPx = 16.0f;
	constexpr float ButtonPaddingPx = 10.0f;
	constexpr float HintOpacity = 0.7f;

	/** The button in its three states: solid colours, so it reads the same whatever the engine's default style is. */
	const FLinearColor ButtonNormal(0.20f, 0.18f, 0.15f, 1.0f);
	const FLinearColor ButtonHovered(0.32f, 0.28f, 0.22f, 1.0f);
	const FLinearColor ButtonPressed(0.13f, 0.12f, 0.10f, 1.0f);
}

const TCHAR* UCataclysmPauseScreenWidget::TitleText = TEXT("Paused");
const TCHAR* UCataclysmPauseScreenWidget::ResumeText = TEXT("Resume");
const TCHAR* UCataclysmPauseScreenWidget::QuitText = TEXT("Quit to Desktop");
const TCHAR* UCataclysmPauseScreenWidget::HintText = TEXT("Esc resumes as well");
const FName UCataclysmPauseScreenWidget::ResumeButtonName(TEXT("PauseResume"));
const FName UCataclysmPauseScreenWidget::QuitButtonName(TEXT("PauseQuit"));
const TCHAR* UCataclysmPauseScreenWidget::SmallerText = TEXT("Smaller");
const TCHAR* UCataclysmPauseScreenWidget::LargerText = TEXT("Larger");
const FName UCataclysmPauseScreenWidget::InterfaceSmallerButtonName(TEXT("PauseInterfaceSmaller"));
const FName UCataclysmPauseScreenWidget::InterfaceLargerButtonName(TEXT("PauseInterfaceLarger"));
const FName UCataclysmPauseScreenWidget::InterfaceSizeLineName(TEXT("PauseInterfaceSize"));
TFunction<void(int32)> UCataclysmPauseScreenWidget::QuitHookForTests;

void UCataclysmPauseScreenWidget::SetResumer(ACataclysmPlayerController* InResumer)
{
	Resumer = InResumer;
}

FString UCataclysmPauseScreenWidget::InterfaceSizeLine(const int32 Percent)
{
	return FString::Printf(TEXT("Interface size %d%%"), Percent);
}

void UCataclysmPauseScreenWidget::SetInterfaceSettings(UCataclysmGameUserSettings* InSettings)
{
	InterfaceSettings = InSettings;
	if (InterfaceSizeText && InSettings)
	{
		InterfaceSizeText->SetText(FText::FromString(InterfaceSizeLine(InSettings->GetInterfaceSizePercent())));
	}
}

UCataclysmGameUserSettings* UCataclysmPauseScreenWidget::ResolveInterfaceSettings() const
{
	return InterfaceSettings ? InterfaceSettings.Get() : UCataclysmGameUserSettings::Get();
}

int32 UCataclysmPauseScreenWidget::PressInterfaceSmaller()
{
	return StepInterfaceSize(-1);
}

int32 UCataclysmPauseScreenWidget::PressInterfaceLarger()
{
	return StepInterfaceSize(1);
}

int32 UCataclysmPauseScreenWidget::StepInterfaceSize(const int32 Direction)
{
	UCataclysmGameUserSettings* Settings = ResolveInterfaceSettings();
	if (!Settings)
	{
		return -1;
	}
	// APPLIED AT ONCE AND SAVED AT ONCE: the player sees the new size behind the dim before Resume, and a quit straight
	// after keeps it.
	const int32 Percent = Settings->StepInterfaceSize(Direction);
	Settings->ApplyInterfaceSize();
	Settings->SaveInterfaceSize();
	if (InterfaceSizeText)
	{
		InterfaceSizeText->SetText(FText::FromString(InterfaceSizeLine(Percent)));
	}
	return Percent;
}

bool UCataclysmPauseScreenWidget::PressResume()
{
	ACataclysmPlayerController* Controller = Resumer.Get();
	if (!Controller)
	{
		return false;
	}
	return Controller->ResumeTheGame();
}

int32 UCataclysmPauseScreenWidget::PressQuit()
{
	// A WRITE ALREADY RUNNING FINISHES FIRST, up to the limit: the save design keeps "what the last write held" on a
	// quit, and a write cut off part way would hold nothing readable. Nothing is written here.
	const double GiveUpAt = FPlatformTime::Seconds() + QuitWaitsForSavesSeconds;
	int32 Running = FCataclysmSaveStorage::NumWritesInFlight();
	while (Running > 0 && FPlatformTime::Seconds() < GiveUpAt)
	{
		FPlatformProcess::Sleep(0.01f);
		Running = FCataclysmSaveStorage::NumWritesInFlight();
	}
	if (Running > 0)
	{
		UE_LOG(LogCataclysm, Warning,
			   TEXT("Quit to Desktop: %d save writes were still running after %.1f s; the game closes anyway, and each "
					"slot keeps what its last finished write held."),
			   Running, QuitWaitsForSavesSeconds);
	}
	else
	{
		UE_LOG(LogCataclysm, Log, TEXT("Quit to Desktop: no save write is running; the game closes."));
	}

	if (QuitHookForTests)
	{
		QuitHookForTests(Running);
		return Running;
	}
	UKismetSystemLibrary::QuitGame(this, GetOwningPlayer(), EQuitPreference::Quit, /*bIgnorePlatformRestrictions=*/false);
	return Running;
}

void UCataclysmPauseScreenWidget::BuildTreeIfNeeded()
{
	// ONCE: the tree is kept for as long as the widget is, and `UUserWidget::Initialize` has made `WidgetTree` by the
	// time this runs. The inventory widget's `RebuildWidget` gives the one case it has not.
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		BuildPauseTree();
	}
}

TSharedRef<SWidget> UCataclysmPauseScreenWidget::RebuildWidget()
{
	BuildTreeIfNeeded();
	return Super::RebuildWidget();
}

void UCataclysmPauseScreenWidget::NativeConstruct()
{
	Super::NativeConstruct();

	if (ResumeButton)
	{
		// CLEARED FIRST: `NativeConstruct` runs every time the screen is added to the viewport, and a delegate added
		// twice fires twice. `UCataclysmChoiceButton::NativeConstruct` gives the same reason.
		ResumeButton->OnClicked.RemoveAll(this);
		ResumeButton->OnClicked.AddDynamic(this, &UCataclysmPauseScreenWidget::HandleResumeClicked);
	}
	if (QuitButton)
	{
		QuitButton->OnClicked.RemoveAll(this);
		QuitButton->OnClicked.AddDynamic(this, &UCataclysmPauseScreenWidget::HandleQuitClicked);
	}
	if (InterfaceSmallerButton)
	{
		InterfaceSmallerButton->OnClicked.RemoveAll(this);
		InterfaceSmallerButton->OnClicked.AddDynamic(this, &UCataclysmPauseScreenWidget::HandleInterfaceSmallerClicked);
	}
	if (InterfaceLargerButton)
	{
		InterfaceLargerButton->OnClicked.RemoveAll(this);
		InterfaceLargerButton->OnClicked.AddDynamic(this, &UCataclysmPauseScreenWidget::HandleInterfaceLargerClicked);
	}
	// THE LINE SAYS THE SIZE NOW, which may have changed since the screen was last shown.
	if (InterfaceSizeText)
	{
		if (const UCataclysmGameUserSettings* Settings = ResolveInterfaceSettings())
		{
			InterfaceSizeText->SetText(FText::FromString(InterfaceSizeLine(Settings->GetInterfaceSizePercent())));
		}
	}
}

FReply UCataclysmPauseScreenWidget::NativeOnMouseButtonDown(const FGeometry&, const FPointerEvent&)
{
	// EVERY CLICK ON THE SCREEN IS THE SCREEN'S. A click on the button never reaches here: the button is under the
	// cursor first and takes it. A click on the dim would otherwise go on to the game viewport.
	return FReply::Handled();
}

void UCataclysmPauseScreenWidget::HandleResumeClicked()
{
	PressResume();
}

void UCataclysmPauseScreenWidget::HandleQuitClicked()
{
	PressQuit();
}

void UCataclysmPauseScreenWidget::HandleInterfaceSmallerClicked()
{
	PressInterfaceSmaller();
}

void UCataclysmPauseScreenWidget::HandleInterfaceLargerClicked()
{
	PressInterfaceLarger();
}

UButton* UCataclysmPauseScreenWidget::AddButton(UVerticalBox* Column, const FName Name, const TCHAR* Label)
{
	namespace Look = CataclysmPauseScreenLook;

	// THE BUTTON'S OWN STYLE, solid colours in its three states, rather than the engine's default button, whose look
	// the label's ink would have to be guessed against.
	FButtonStyle Style;
	Style.SetNormal(FSlateColorBrush(Look::ButtonNormal));
	Style.SetHovered(FSlateColorBrush(Look::ButtonHovered));
	Style.SetPressed(FSlateColorBrush(Look::ButtonPressed));
	Style.SetNormalPadding(FMargin(Look::ButtonPaddingPx));
	Style.SetPressedPadding(FMargin(Look::ButtonPaddingPx));

	UButton* Button = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass(), Name);
	Button->SetStyle(Style);
	UTextBlock* Text = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(),
															   FName(*(Name.ToString() + TEXT("Label"))));
	Text->SetText(FText::FromString(Label));
	Text->SetFontSize(Look::ButtonFontPx);
	Text->SetColorAndOpacity(FSlateColor(UCataclysmInventoryScreen::InkColour()));
	Text->SetJustification(ETextJustify::Center);
	Button->SetContent(Text);
	UVerticalBoxSlot* ButtonSlot = Column->AddChildToVerticalBox(Button);
	ButtonSlot->SetHorizontalAlignment(HAlign_Fill);
	ButtonSlot->SetPadding(FMargin(0.0f, 0.0f, 0.0f, Look::GapPx));
	return Button;
}

void UCataclysmPauseScreenWidget::BuildPauseTree()
{
	namespace Look = CataclysmPauseScreenLook;

	// HIT-TESTED ITSELF, which a user widget is not by default (`SelfHitTestInvisible`), so a click on the dim lands
	// on this widget and `NativeOnMouseButtonDown` takes it.
	SetVisibility(ESlateVisibility::Visible);

	// THE DIM OVER THE WHOLE GAME, holding the panel in its middle.
	UBorder* Dim = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("PauseDim"));
	Dim->SetBrush(FSlateColorBrush(FLinearColor(0.0f, 0.0f, 0.0f, DimOpacity)));
	Dim->SetHorizontalAlignment(HAlign_Center);
	Dim->SetVerticalAlignment(VAlign_Center);
	WidgetTree->RootWidget = Dim;

	// THE PANEL, IN THE CARRIED INVENTORY'S COLOURS, so the two screens read as one interface.
	UBorder* Panel = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("PausePanel"));
	Panel->SetBrush(FSlateColorBrush(UCataclysmInventoryScreen::PanelColour()));
	Panel->SetPadding(FMargin(Look::PanelPaddingPx));
	Dim->SetContent(Panel);

	UVerticalBox* Column = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("PauseColumn"));
	Panel->SetContent(Column);

	const FLinearColor Ink = UCataclysmInventoryScreen::InkColour();

	UTextBlock* Title = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("PauseTitle"));
	Title->SetText(FText::FromString(TitleText));
	Title->SetFontSize(Look::TitleFontPx);
	Title->SetColorAndOpacity(FSlateColor(Ink));
	Title->SetJustification(ETextJustify::Center);
	UVerticalBoxSlot* TitleSlot = Column->AddChildToVerticalBox(Title);
	TitleSlot->SetHorizontalAlignment(HAlign_Center);
	TitleSlot->SetPadding(FMargin(0.0f, 0.0f, 0.0f, Look::GapPx));

	// RESUME, THEN QUIT TO DESKTOP UNDER IT (issue #2986), in one style.
	ResumeButton = AddButton(Column, ResumeButtonName, ResumeText);
	QuitButton = AddButton(Column, QuitButtonName, QuitText);

	// THE INTERFACE SIZE ROW, UNDER QUIT TO DESKTOP: Smaller, the line, Larger. The buttons are made as the two above
	// are, then moved from the column into the row, so the three share one style.
	UHorizontalBox* SizeRow = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(),
																		  TEXT("PauseInterfaceSizeRow"));
	InterfaceSmallerButton = AddButton(Column, InterfaceSmallerButtonName, SmallerText);
	InterfaceLargerButton = AddButton(Column, InterfaceLargerButtonName, LargerText);
	Column->RemoveChild(InterfaceSmallerButton);
	Column->RemoveChild(InterfaceLargerButton);
	InterfaceSizeText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), InterfaceSizeLineName);
	const UCataclysmGameUserSettings* Settings = ResolveInterfaceSettings();
	InterfaceSizeText->SetText(FText::FromString(InterfaceSizeLine(
		Settings ? Settings->GetInterfaceSizePercent() : UCataclysmGameUserSettings::DefaultInterfaceSizePercent)));
	InterfaceSizeText->SetFontSize(Look::ButtonFontPx);
	InterfaceSizeText->SetColorAndOpacity(FSlateColor(Ink));
	InterfaceSizeText->SetJustification(ETextJustify::Center);
	SizeRow->AddChildToHorizontalBox(InterfaceSmallerButton);
	UHorizontalBoxSlot* LineSlot = SizeRow->AddChildToHorizontalBox(InterfaceSizeText);
	LineSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
	LineSlot->SetVerticalAlignment(VAlign_Center);
	LineSlot->SetPadding(FMargin(Look::GapPx, 0.0f));
	SizeRow->AddChildToHorizontalBox(InterfaceLargerButton);
	UVerticalBoxSlot* RowSlot = Column->AddChildToVerticalBox(SizeRow);
	RowSlot->SetHorizontalAlignment(HAlign_Fill);
	RowSlot->SetPadding(FMargin(0.0f, 0.0f, 0.0f, Look::GapPx));

	FLinearColor Faint = Ink;
	Faint.A = Look::HintOpacity;
	UTextBlock* Hint = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("PauseHint"));
	Hint->SetText(FText::FromString(HintText));
	Hint->SetFontSize(Look::HintFontPx);
	Hint->SetColorAndOpacity(FSlateColor(Faint));
	Hint->SetJustification(ETextJustify::Center);
	UVerticalBoxSlot* HintSlot = Column->AddChildToVerticalBox(Hint);
	HintSlot->SetHorizontalAlignment(HAlign_Center);
}

// ---------------------------------------------------------------------------
// Cataclysm.PauseGame: pauses the game, or lets it run again, as Esc does with no screen open. For a checkout or an
// editor where Esc does not reach the game: in Play In Editor the editor's Stop takes Esc unless
// `game/Config/DefaultEditorSettings.ini` has moved Stop to Shift+Esc. The owner's rule of 2026-11-24.
// ---------------------------------------------------------------------------

static FAutoConsoleCommandWithWorldArgsAndOutputDevice GCataclysmPauseGame(
	TEXT("Cataclysm.PauseGame"),
	TEXT("Pause the game and show the pause screen, or, when it is paused, let it run again. Esc does the same when no "
		 "screen is open."),
	FConsoleCommandWithWorldArgsAndOutputDeviceDelegate::CreateStatic(
		[](const TArray<FString>& Args, UWorld* World, FOutputDevice& Ar)
		{
			ACataclysmPlayerController* Controller =
				Cast<ACataclysmPlayerController>(World ? World->GetFirstPlayerController() : nullptr);
			if (!Controller)
			{
				Ar.Log(TEXT("There is no Cataclysm player controller, so there is no game here to pause."));
				return;
			}
			// THE PAUSE SCREEN, NOT THE ENGINE'S PAUSE, which a menu screen in a dungeon also holds (issue #3204): with
			// the inventory open, this command puts the pause screen up rather than failing to resume.
			if (Controller->IsPauseScreenWanted())
			{
				Ar.Log(Controller->ResumeTheGame() ? TEXT("The game runs again.")
												   : TEXT("The game is still paused: something else holds the pause."));
				return;
			}
			Ar.Log(Controller->PauseTheGame() ? TEXT("The game is paused. Esc, Resume or this command lets it run again.")
											  : TEXT("The game could not be paused; the log says why."));
		}));
