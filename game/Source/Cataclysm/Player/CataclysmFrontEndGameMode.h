// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/PlayerController.h"
#include "CataclysmFrontEndGameMode.generated.h"

class ACataclysmFigureStage;
class UCataclysmCharacterSelectWidget;
class UCataclysmNewCharacterWidget;

/**
 * The game mode of the character select screen's level, `L_FrontEnd`. Issue #753, select-screen step 3a, ruled
 * 2026-10-31; the level is made in step 3b.
 *
 * NOT `ACataclysmGameMode`, ON PURPOSE: that one spawns the sandbox's creatures and begins saving a run, and the select
 * screen does neither. The player starts as a spectator, with no character, and its controller shows the screen.
 */
UCLASS()
class CATACLYSM_API ACataclysmFrontEndGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	ACataclysmFrontEndGameMode();
};

/** The select screen's player: it shows `WBP_CharacterSelect` and takes the mouse. Step 3a. */
UCLASS()
class CATACLYSM_API ACataclysmFrontEndPlayerController : public APlayerController
{
	GENERATED_BODY()

public:
	/** The select screen when it is the one shown, or null. */
	UCataclysmCharacterSelectWidget* SelectScreen() const;

	/** The select screen, in place of whatever was shown, read again from the saves. */
	void ShowTheSelectScreen();

	/**
	 * The new-character screen, in place of the select screen. Select-screen step 4a; its asset is made in 4b. False,
	 * logged, and the screen shown left as it is when the asset does not load. THE FIGURE'S STAGE STANDS BEFORE THE SCREEN IS
	 * MADE, so that the screen finds it when it is built.
	 */
	bool ShowTheNewCharacterScreen();

	/**
	 * The screen that changes the look of a character that exists, in place of the list of characters. False, with why, and the list
	 * left as it is, when the character's record cannot be read.
	 */
	bool ShowTheChangeLookScreen(const FGuid& CharacterId, const FString& Name, FString& OutWhy);

	/** The change-look screen when it is the one shown, or null; and the new-character screen. */
	class UCataclysmChangeLookWidget* ChangeLookScreen() const;
	UCataclysmNewCharacterWidget* NewCharacterScreen() const;

	/** Where the stage stands in the front end's level: nothing else is there. */
	static const FVector StageStandsAt;

	/**
	 * The stage a character stands on while its look is chosen (`ACataclysmFigureStage`), made when there is none, and this
	 * player's view from then on. Null without a world.
	 */
	ACataclysmFigureStage* ShowTheFigureStage();

	/** Takes the stage away again, and the view back. Does nothing without one. */
	void HideTheFigureStage();

	/** The stage, while it stands. */
	ACataclysmFigureStage* FigureStage() const { return Stage; }

	/**
	 * The menu's input mode, through the game's one function for it (`ACataclysmPlayerController::
	 * ApplyPlayingInputModeTo`, issue #1015), the cursor shown and clicks taken. Returns, and keeps, the mode asked for.
	 * Called by `BeginPlay` with the screen; public so a test can call it with a widget it built.
	 */
	FString UseTheMenuInputMode(class UUserWidget* Menu);

	/** The mode `UseTheMenuInputMode` last asked for, or empty. */
	FString InputModeAskedFor() const { return AskedFor; }

	/** The screen's asset, which a test loads. Select-screen step 3b. */
	const TSoftClassPtr<UCataclysmCharacterSelectWidget>& SelectScreenAsset() const { return SelectScreenClass; }

	/** The new-character screen's asset, which a test loads. Select-screen step 4b. */
	const TSoftClassPtr<UCataclysmNewCharacterWidget>& NewCharacterScreenAsset() const { return NewCharacterScreenClass; }

protected:
	virtual void BeginPlay() override;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Cataclysm|Interface")
	TSoftClassPtr<UCataclysmCharacterSelectWidget> SelectScreenClass =
		TSoftClassPtr<UCataclysmCharacterSelectWidget>(FSoftObjectPath(
			TEXT("/Game/Interface/WBP_CharacterSelect.WBP_CharacterSelect_C")));

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Cataclysm|Interface")
	TSoftClassPtr<UCataclysmNewCharacterWidget> NewCharacterScreenClass =
		TSoftClassPtr<UCataclysmNewCharacterWidget>(FSoftObjectPath(
			TEXT("/Game/Interface/WBP_NewCharacter.WBP_NewCharacter_C")));

private:
	/** Shows one screen, made from `ScreenClass`, in place of the one shown. False, and nothing replaced, without one. */
	bool ShowOnly(UClass* ScreenClass, const FString& Path);

	/** Shows `Screen`, already made, in place of the one shown. */
	void ShowInPlaceOfTheOther(UUserWidget* Screen);

	/** The screen shown: the select screen, the new-character screen or the change-look screen. */
	UPROPERTY()
	TObjectPtr<UUserWidget> Shown;

	UPROPERTY()
	TObjectPtr<ACataclysmFigureStage> Stage;

	FString AskedFor;
};
