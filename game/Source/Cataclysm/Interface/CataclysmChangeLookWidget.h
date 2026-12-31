// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "Blueprint/UserWidget.h"
#include "CoreMinimal.h"
#include "Misc/Guid.h"
#include "CataclysmChangeLookWidget.generated.h"

class ACataclysmFigureStage;
class UButton;
class UCataclysmCharacterLookPanel;
class UCataclysmFigureArea;
class UTextBlock;
struct FCataclysmCharacterLook;

/**
 * THE LOOK OF A CHARACTER THAT EXISTS, changed for free and as often as the player likes, from the list of characters. The decision of
 * 2026-12-30, its fourth judgement: a character made before the creator had sliders can set its look too.
 *
 * THE SAME CHOICES AS A NEW CHARACTER'S (`UCataclysmCharacterLookPanel`) at the right, the figure on its stage in the free middle, and
 * at the left the character's name, Save and Back. SAVE CHANGES THE LOOK IN THE CHARACTER'S RECORD AND NOTHING ELSE
 * (`FCataclysmSaveLoad::ChangeLook`); Back changes nothing. A character in the middle of a run may change its look too.
 *
 * BUILT IN C++, with no Widget Blueprint, as the pause screen is.
 */
UCLASS()
class CATACLYSM_API UCataclysmChangeLookWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	/** The panel at the left, in the units a screen 1080 high is laid out in. The right one is as wide as the new-character screen's. */
	static constexpr float LeftWidth = 420.0f;
	static constexpr float RightWidth = 640.0f;

	/**
	 * Whose look it is: reads it from the character's record. False, with why, for a record that cannot be read, and then the screen is
	 * not to be shown. Called before the screen is shown.
	 */
	bool Begin(const FGuid& InCharacterId, const FString& InName, ACataclysmFigureStage* InStage, FString& OutWhy);

	/** Writes the look chosen into the character's record. False, with the reason shown, when it could not be written. */
	bool Save();

	/** Back to the list of characters. */
	void GoBack();

	/** The choices, made the first time they are asked for; a test without widgets chooses with them. */
	UCataclysmCharacterLookPanel* LookChoices();

	/** Why the last Save was refused, or empty. */
	const FString& RefusalText() const { return Refusal; }

	/** Builds the widgets once. `RebuildWidget` calls it; a test calls it after `Initialize`. */
	void BuildTreeIfNeeded();

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;

private:
	UFUNCTION()
	void HandleSaveClicked();

	UFUNCTION()
	void HandleBackClicked();

	void Build();
	UButton* MakeButton(const FString& Text);

	FGuid CharacterId;
	FString CharacterName;
	FString Refusal;
	TWeakObjectPtr<ACataclysmFigureStage> Stage;

	UPROPERTY(Transient)
	TObjectPtr<UCataclysmCharacterLookPanel> LookPanel;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> RefusalLabel;
};
