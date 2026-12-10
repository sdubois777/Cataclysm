// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "Blueprint/UserWidget.h"
#include "CoreMinimal.h"
#include "Dungeon/CataclysmFloorObject.h"
#include "CataclysmChoicePanelWidget.generated.h"

class UCataclysmChoiceButton;
class UPanelWidget;
class UTextBlock;

/**
 * The panel a floor object opens when the player reaches it: its name, what the choice is about, one button per
 * choice and "Leave". Issues #1820 and #41, the interaction and choice screen.
 *
 * IT DOES NOT PAUSE THE GAME; creatures go on while it is open. It is a choice made in the world, not a menu screen,
 * so the rule of 2026-12-06 that menu screens pause the game in a dungeon leaves it out (issue #3204;
 * `ACataclysmPlayerController::IsAMenuScreenOpen`). Esc closes it as "Leave" does (`ACataclysmPlayerController::CloseEveryScreenEscCloses`, 2026-11-24). It is
 * laid out by `WBP_ChoicePanel`, which `tools/generate_interface_assets.py` builds.
 *
 * A CHOICE IS THE DUNGEON GAME MODE'S, not this panel's: pressing one calls
 * `ACataclysmDungeonGameMode::ChooseAtFloorObject`, and the panel then closes. "Leave" closes it and chooses nothing.
 *
 * IT ALSO ASKS QUESTIONS THAT ARE NOT A FLOOR OBJECT'S, through `SetQuestion`: a title, a prompt, the buttons, the
 * words on the button that chooses nothing, and what to call with the answer. The first is the question asked before
 * an equip crosses the Consumption Threshold, issue #2687. The layout is the same Widget Blueprint's, so a question
 * needs no new asset. One panel shows one thing: `SetObject` ends a question and `SetQuestion` ends an object's.
 */
UCLASS()
class CATACLYSM_API UCataclysmChoicePanelWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	/** The key of the button that closes the panel and chooses nothing. */
	static const FName LeaveKey;

	/** Which object's choices to show, and show them. */
	void SetObject(ACataclysmFloorObject* Object);

	/**
	 * Ask a question that is not a floor object's. `OnChosen` is called with the key of the button pressed, after the
	 * panel has closed, and is not called at all for the button that chooses nothing, which carries `LeaveKey` and
	 * the words `LeaveLabel`. Issue #2687.
	 *
	 * WHAT `OnChosen` HOLDS MAY BE GONE BY THE TIME IT IS CALLED, a level change between the question and the answer
	 * among the ways; a caller captures what it needs weakly and checks it.
	 */
	void SetQuestion(const FString& Title, const FString& Prompt, const TArray<FCataclysmFloorObjectChoice>& Choices,
					 const FString& LeaveLabel, TFunction<void(FName)> OnChosen);

	/** Whether a question set by `SetQuestion` is waiting for its answer. Closing the panel ends it unanswered. */
	bool IsAskingAQuestion() const { return bAsking; }

	/** The title and the prompt shown, for tests, which have no Blueprint and so no labels. */
	const FString& ShownTitle() const { return TitleText; }
	const FString& ShownPrompt() const { return PromptText; }

	/** The object shown, or null once it is gone. */
	ACataclysmFloorObject* ShownObject() const { return Shown.Get(); }

	/** The keys of the buttons, in order, "Leave" last. For tests, which have no Blueprint and so no buttons. */
	const TArray<FName>& ChoiceKeys() const { return Keys; }

	/** Whether a press of the last choice acted, for tests. */
	bool LastChoiceActed() const { return bLastActed; }

	/** Press the button of this key, through the same handler a button calls. */
	void ChooseForTests(FName ChoiceKey);

	/** Take the panel off the screen, if it is on it. */
	void Close();

protected:
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> TitleLabel;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> PromptLabel;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UPanelWidget> ChoiceBox;

	/** Which Widget Blueprint one choice button is. Soft, for the reason the city screen's is. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Cataclysm|Dungeon")
	TSoftClassPtr<UCataclysmChoiceButton> ChoiceButtonClass =
		TSoftClassPtr<UCataclysmChoiceButton>(FSoftObjectPath(
			TEXT("/Game/Interface/WBP_ChoiceButton.WBP_ChoiceButton_C")));

private:
	void Refresh();

	UFUNCTION()
	void HandleChoiceClicked(FName Value);

	TWeakObjectPtr<ACataclysmFloorObject> Shown;
	TArray<FName> Keys;
	FString TitleText;
	FString PromptText;

	/** A question's, while `bAsking`. */
	bool bAsking = false;
	TArray<FCataclysmFloorObjectChoice> QuestionChoices;
	FString QuestionLeaveLabel;
	TFunction<void(FName)> QuestionAnswered;

	/** Forget the question, unanswered. */
	void EndQuestion();
	bool bLastActed = false;
};
