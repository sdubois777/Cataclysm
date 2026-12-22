// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "CataclysmPauseScreenWidget.generated.h"

class ACataclysmPlayerController;
class UButton;
class UCataclysmGameUserSettings;
class UTextBlock;
enum class ECataclysmVolume : uint8;

/**
 * The pause screen: "Paused", a Resume button, and a line saying Esc resumes as well. The project owner, 2026-11-24:
 * "Offline and online, pause is a must". Esc with no other screen open shows it, through
 * `ACataclysmPlayerController::PauseTheGame`; Esc again, or Resume, takes it down through `ResumeTheGame`.
 *
 * BUILT IN C++, WITH NO WIDGET BLUEPRINT, as the inventory screen and the ground hover's tooltip are. It holds three
 * words and a button, and a generated `WBP_` asset would need an editor run before the screen could exist at all.
 *
 * IT WORKS WHILE THE GAME IS PAUSED BECAUSE SLATE DOES NOT PAUSE. The engine's pause stops the world: its actors, its
 * timers and its clock. The interface is ticked and clicked by Slate, outside the world, so the button takes a click
 * and the screen draws while nothing behind it moves.
 *
 * IT TAKES EVERY CLICK ON IT, the dimmed rest of the screen included (`NativeOnMouseButtonDown`). Nothing in the world
 * can act on a click while it is paused, since Enhanced Input triggers no action then, but a press that reached the
 * game would still be remembered by the controller's left-button state and acted on after the pause.
 *
 * RESUME AND QUIT TO DESKTOP. On 2026-11-24 it had only Resume: the owner asked for the actions that already exist; the
 * save design says "there is no manual save" (`docs/Save_System_Design.md`, section 6), and no way back to the character
 * select screen exists from inside a level but the hand-over a trip makes, which writes no floor. On 2026-11-28 the
 * owner asked for a way to close the game "without alt f4" (issue #2986): Quit to Desktop closes it as the engine's own
 * quit does. IT WRITES NO SAVE OF ITS OWN, because quitting from a pause "keeps what the last write held, as quitting
 * at any other moment does" (section 6); it waits up to `QuitWaitsForSavesSeconds` for any write already running, so
 * the quit never cuts one off. `docs/DECISIONS.md`, 2026-11-24 and 2026-11-28.
 */
UCLASS()
class CATACLYSM_API UCataclysmPauseScreenWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	/** The words on the screen. Static so a test reads them: a test has no Slate to draw them. */
	static const TCHAR* TitleText;
	static const TCHAR* ResumeText;
	static const TCHAR* QuitText;
	static const TCHAR* HintText;

	/** The names the two buttons are built under, so a test finds them in the widget tree. */
	static const FName ResumeButtonName;
	static const FName QuitButtonName;

	/**
	 * THE INTERFACE SIZE ROW, under Quit to Desktop: a Smaller button, the line saying the size, a Larger button. Each
	 * press moves the size one step (`UCataclysmGameUserSettings::StepInterfaceSize`), applies it at once and saves it
	 * for this machine. Owner, 2026-12-16, asked for the HUD to scale with the screen; the row is how a 2560x1080 screen,
	 * which the resolution rule leaves at 1.0, gets a larger one. Ruled by the coordinating session, 2026-12-16.
	 */
	static const TCHAR* SmallerText;
	static const TCHAR* LargerText;
	static const FName InterfaceSmallerButtonName;
	static const FName InterfaceLargerButtonName;
	static const FName InterfaceSizeLineName;

	/** The row's line for a size in percent: "Interface size 100%". */
	static FString InterfaceSizeLine(int32 Percent);

	/** The settings the row changes: the engine's own unless a test gave the screen another. */
	void SetInterfaceSettings(UCataclysmGameUserSettings* InSettings);

	/**
	 * What the Smaller and Larger buttons do, separated from the click for `PressResume`'s reason. Moves the size one
	 * step, applies it, saves it and updates the line. Returns the size in percent afterwards, or -1, with nothing done,
	 * when there are no settings to change.
	 */
	int32 PressInterfaceSmaller();
	int32 PressInterfaceLarger();

	/**
	 * THE THREE VOLUME ROWS, under the Interface size row: Master, Combat and Voices, each a Quieter button, the line
	 * saying the volume, a Louder button. A press moves that volume by 10, applies it at once and saves it for this
	 * machine. Combat is hits, and later casts; Voices is what creatures shout. The low-health warning follows Master
	 * alone. `docs/Audio_Design_Plan.md`; 2026-12-21.
	 */
	static const TCHAR* QuieterText;
	static const TCHAR* LouderText;

	/** The names a volume's row is built under: "PauseMasterVolume" with "Quieter", "Louder" or "Line" after it. */
	static FName VolumeRowName(ECataclysmVolume Volume, const TCHAR* Part);

	/** A volume row's line: "Master volume 100%". */
	static FString VolumeLine(ECataclysmVolume Volume, int32 Percent);

	/**
	 * What a volume row's buttons do, separated from the click for `PressResume`'s reason: up for a positive
	 * `Direction`, down for a negative one. The percent afterwards, or -1, with nothing done, with no settings.
	 */
	int32 PressVolume(ECataclysmVolume Volume, int32 Direction);

	/**
	 * How long Quit to Desktop waits for a save write already running before it closes the game anyway, and logs that
	 * one was still running. The load code's figure for the same wait (`ACataclysmGameMode::LoadThePendingCharacter`);
	 * ruled by the coordinating session, 2026-11-28 (issue #2986).
	 */
	static constexpr double QuitWaitsForSavesSeconds = 2.0;

	/**
	 * Called instead of the engine's quit when set, with the save writes still running when it was reached: a test
	 * cannot let the editor exit. Null in the game. Issue #2986.
	 */
	static TFunction<void(int32 WritesStillRunning)> QuitHookForTests;

	/** Above every other screen, so the pause is what a player sees and what a click lands on. */
	static constexpr int32 PauseScreenZOrder = 50;

	/** How much of the game behind it the dim hides, from 0 to 1. A look, and a judgement. */
	static constexpr float DimOpacity = 0.6f;

	/** The controller the Resume button resumes. The controller tells the screen when it makes it. */
	void SetResumer(ACataclysmPlayerController* InResumer);

	/**
	 * What the Resume button does, separated from the click: `UCataclysmChoiceButton::Press`'s reason, a test cannot
	 * click a button. Whether the game runs afterwards; false, and nothing done, with no controller to resume.
	 */
	bool PressResume();

	/**
	 * What the Quit to Desktop button does, separated from the click for the same reason: waits up to
	 * `QuitWaitsForSavesSeconds` while any save write is running (`FCataclysmSaveStorage::NumWritesInFlight`), then asks
	 * the engine to quit (`UKismetSystemLibrary::QuitGame` with `EQuitPreference::Quit`), or calls `QuitHookForTests`.
	 * Writes nothing itself. Returns the save writes still running when the quit was asked for.
	 */
	int32 PressQuit();

	/** Builds the dim, the panel, the lines and the buttons if they are not built yet. Public so a test can build them. */
	void BuildTreeIfNeeded();

protected:
	//~ UUserWidget
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeConstruct() override;
	virtual FReply NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;
	//~ End UUserWidget

private:
	/** The dim, the panel, the lines and the two buttons, made once. */
	void BuildPauseTree();

	/** One button in the screen's style, under `Name`, with `Label`, added to `Column`. */
	UButton* AddButton(class UVerticalBox* Column, FName Name, const TCHAR* Label);

	/** One row of `Column`: the button `Less`, a line of text under `LineName`, the button `More`. Returns the line. */
	UTextBlock* AddStepRow(class UVerticalBox* Column, FName RowName, UButton* Less, FName LineName,
						   const FString& Line, UButton* More);

	/** Writes the size and the three volumes now set into their lines. */
	void RefreshSettingLines();

	/** Bound to the button's click. Forwards to `PressResume`. */
	UFUNCTION()
	void HandleResumeClicked();

	/** Bound to the Quit to Desktop button's click. Forwards to `PressQuit`. */
	UFUNCTION()
	void HandleQuitClicked();

	/** Bound to the Interface size row's buttons. Forward to `PressInterfaceSmaller` and `PressInterfaceLarger`. */
	UFUNCTION()
	void HandleInterfaceSmallerClicked();
	UFUNCTION()
	void HandleInterfaceLargerClicked();

	/** Bound to the volume rows' buttons. Forward to `PressVolume`. A dynamic delegate carries no argument, so six. */
	UFUNCTION()
	void HandleMasterQuieterClicked();
	UFUNCTION()
	void HandleMasterLouderClicked();
	UFUNCTION()
	void HandleCombatQuieterClicked();
	UFUNCTION()
	void HandleCombatLouderClicked();
	UFUNCTION()
	void HandleVoicesQuieterClicked();
	UFUNCTION()
	void HandleVoicesLouderClicked();

	/** One step either way: the body of both presses. */
	int32 StepInterfaceSize(int32 Direction);

	/** The settings the row changes, `InterfaceSettings` or else the engine's own. */
	UCataclysmGameUserSettings* ResolveInterfaceSettings() const;

	/** The Resume button, kept so `NativeConstruct` can bind it. */
	UPROPERTY()
	TObjectPtr<UButton> ResumeButton = nullptr;

	/** The Quit to Desktop button, kept so `NativeConstruct` can bind it. */
	UPROPERTY()
	TObjectPtr<UButton> QuitButton = nullptr;

	/** The Interface size row's two buttons and its line, kept so `NativeConstruct` can bind them. */
	UPROPERTY()
	TObjectPtr<UButton> InterfaceSmallerButton = nullptr;
	UPROPERTY()
	TObjectPtr<UButton> InterfaceLargerButton = nullptr;
	UPROPERTY()
	TObjectPtr<UTextBlock> InterfaceSizeText = nullptr;

	/** The volume rows' buttons and lines, in `ECataclysmVolume`'s order. */
	UPROPERTY()
	TArray<TObjectPtr<UButton>> QuieterButtons;
	UPROPERTY()
	TArray<TObjectPtr<UButton>> LouderButtons;
	UPROPERTY()
	TArray<TObjectPtr<UTextBlock>> VolumeTexts;

	/** The settings a test gave the screen. Null in the game, where the engine's own are used. */
	UPROPERTY()
	TObjectPtr<UCataclysmGameUserSettings> InterfaceSettings = nullptr;

	/** Weak: the screen can outlive its controller across a level change, and a click then does nothing. */
	TWeakObjectPtr<ACataclysmPlayerController> Resumer;
};
