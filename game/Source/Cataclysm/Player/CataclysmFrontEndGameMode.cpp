// Copyright Stephen Dubois. All Rights Reserved.

#include "Player/CataclysmFrontEndGameMode.h"

#include "Cataclysm.h"
#include "Character/CataclysmFigureStage.h"
#include "Engine/World.h"
#include "Interface/CataclysmChangeLookWidget.h"
#include "Interface/CataclysmCharacterSelectWidget.h"
#include "Interface/CataclysmNewCharacterWidget.h"
#include "Player/CataclysmPlayerController.h"
#include "Player/CataclysmPlayLoopLog.h"
#include "Save/CataclysmSaveLoad.h"
#include "Save/CataclysmSaveWriter.h"

ACataclysmFrontEndGameMode::ACataclysmFrontEndGameMode()
{
	PlayerControllerClass = ACataclysmFrontEndPlayerController::StaticClass();
	bStartPlayersAsSpectators = true;
}

void ACataclysmFrontEndPlayerController::BeginPlay()
{
	Super::BeginPlay();
	if (!IsLocalController())
	{
		return;
	}
	ShowTheSelectScreen();

	// THE PLAY LOOP'S FIRST LINE: the front end, and how many characters it lists. Issue #2733 slice 4.
	FCataclysmPlayLoopLog::Say(FCataclysmPlayLoopLog::FrontEndLine(
		FCataclysmSaveLoad::SavedCharacters(UCataclysmSaveWriter::UserIndex).Num()));
}

UCataclysmCharacterSelectWidget* ACataclysmFrontEndPlayerController::SelectScreen() const
{
	return Cast<UCataclysmCharacterSelectWidget>(Shown);
}

void ACataclysmFrontEndPlayerController::ShowTheSelectScreen()
{
	// THE LIST OF CHARACTERS COVERS THE WHOLE PICTURE, so nothing stands behind it.
	HideTheFigureStage();
	ShowOnly(SelectScreenClass.LoadSynchronous(), SelectScreenClass.ToString());
}

bool ACataclysmFrontEndPlayerController::ShowTheNewCharacterScreen()
{
	UClass* ScreenClass = NewCharacterScreenClass.LoadSynchronous();
	if (ScreenClass)
	{
		// BEFORE THE SCREEN, which looks for the stage as it is built. Not for a screen that will not be shown.
		ShowTheFigureStage();
	}
	return ShowOnly(ScreenClass, NewCharacterScreenClass.ToString());
}

bool ACataclysmFrontEndPlayerController::ShowTheChangeLookScreen(const FGuid& CharacterId, const FString& Name, FString& OutWhy)
{
	UCataclysmChangeLookWidget* Screen = CreateWidget<UCataclysmChangeLookWidget>(this);
	if (!Screen)
	{
		OutWhy = TEXT("the screen could not be made");
		return false;
	}
	if (!Screen->Begin(CharacterId, Name, ShowTheFigureStage(), OutWhy))
	{
		HideTheFigureStage();
		return false;
	}
	ShowInPlaceOfTheOther(Screen);
	return true;
}

UCataclysmChangeLookWidget* ACataclysmFrontEndPlayerController::ChangeLookScreen() const
{
	return Cast<UCataclysmChangeLookWidget>(Shown);
}

UCataclysmNewCharacterWidget* ACataclysmFrontEndPlayerController::NewCharacterScreen() const
{
	return Cast<UCataclysmNewCharacterWidget>(Shown);
}

// FAR UNDER THE LEVEL'S ONE PLAYER START, so the spectator the player begins as never stands in the figure.
const FVector ACataclysmFrontEndPlayerController::StageStandsAt(0.0, 0.0, -2000.0);

ACataclysmFigureStage* ACataclysmFrontEndPlayerController::ShowTheFigureStage()
{
	UWorld* World = GetWorld();
	if (!Stage && World)
	{
		FActorSpawnParameters How;
		How.Owner = this;
		How.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		Stage = World->SpawnActor<ACataclysmFigureStage>(StageStandsAt, FRotator::ZeroRotator, How);
	}
	if (Stage)
	{
		// THE STAGE'S OWN CAMERA: the engine looks for a camera on the actor it is told to look from.
		SetViewTarget(Stage);
	}
	return Stage;
}

void ACataclysmFrontEndPlayerController::HideTheFigureStage()
{
	if (!Stage)
	{
		return;
	}
	SetViewTarget(this);
	Stage->Destroy();
	Stage = nullptr;
}

bool ACataclysmFrontEndPlayerController::ShowOnly(UClass* ScreenClass, const FString& Path)
{
	if (!ScreenClass) // A front end screen's: a missing asset replaces nothing.
	{
		UE_LOG(LogCataclysm, Warning, TEXT("A front end screen's asset is missing: %s"), *Path);
		return false;
	}
	UUserWidget* Screen = CreateWidget<UUserWidget>(this, ScreenClass);
	if (!Screen)
	{
		return false;
	}
	ShowInPlaceOfTheOther(Screen);
	return true;
}

void ACataclysmFrontEndPlayerController::ShowInPlaceOfTheOther(UUserWidget* Screen)
{
	if (Shown)
	{
		Shown->RemoveFromParent();
	}
	Shown = Screen;
	Shown->AddToViewport();
	UseTheMenuInputMode(Shown);
	// THE KEYBOARD GOES TO THE WIDGET THE SCREEN NAMES. The input mode asks for the screen itself, which takes no keyboard, so Tab and the
	// arrow keys did nothing until a first click. After it, because this takes back what the mode asked for.
	if (UWidget* First = GetLocalPlayer() ? Shown->GetDesiredFocusWidget() : nullptr)
	{
		First->SetFocus();
	}
}

FString ACataclysmFrontEndPlayerController::UseTheMenuInputMode(UUserWidget* Menu)
{
	// THE CURSOR SHOWN AND CLICKS TAKEN, AND THE MODE SET BY THE GAME'S ONE FUNCTION FOR IT, issue #1015 and
	// `tools/tests/test_one_input_mode.py`; this controller is not the game's, so it calls the function's static form.
	bShowMouseCursor = true;
	bEnableClickEvents = true;
	bEnableMouseOverEvents = true;
	ACataclysmPlayerController::ApplyPlayingInputModeTo(*this, Menu, &AskedFor); // The front end's: the menu mode.
	return AskedFor;
}
