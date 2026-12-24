// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Framework/Application/IInputProcessor.h"
#include "GameplayTagContainer.h"

class ACataclysmPlayerController;

/**
 * SAYS WHICH PRESS OF A SKILL'S KEY NEVER REACHED THE GAME, and what stood in its way. The owner, 2026-12-24: "sometimes my
 * heavy attack will stop working until I unequip/requip my weapon". A press that arrives is said when it is refused, kept or
 * given to a screen; one that a widget takes said nothing anywhere, so a log could not tell it from a press nobody made.
 *
 * IT SEES EVERY KEY BEFORE ANY WIDGET DOES, AND TAKES NONE: every handler answers false. A press of a skill's key that has not
 * reached `ACataclysmPlayerController::Input_AbilitySlotPressed` two frames later is one line in the log, "PRESS NEVER ARRIVED".
 */
class CATACLYSM_API FCataclysmPressWatch : public IInputProcessor
{
public:
	explicit FCataclysmPressWatch(ACataclysmPlayerController& InController);

	/** What decides whether a press gets a line. */
	struct FFacts
	{
		/** It reached the handler, which says itself what became of it. */
		bool bArrived = false;
		/** The player has a character: the select screen has none. */
		bool bHasACharacter = true;
		/** It let a resumed walk run, and does nothing else. */
		bool bLetTheWalkRun = false;
		/** The game stood still under one of its own screens, which takes every press. */
		bool bPausedByAScreen = false;
		/** The key wrote a letter into a text box. */
		bool bTyped = false;
	};
	static bool GetsALine(const FFacts& Facts);

	/** `Key` went down in `Frame`. `Where` is asked only if it is a skill's key: what lay under the cursor, held the focus and the mouse. */
	void WentDown(const FKey& Key, uint64 Frame, bool bTyped, TFunctionRef<FString()> Where);

	/** Judge every press that is two frames old. */
	void Look(uint64 Frame);

	int32 LinesSaid() const { return Lines; }
	const FString& LastLine() const { return Last; }

	virtual void Tick(const float DeltaTime, FSlateApplication& SlateApp, TSharedRef<ICursor> Cursor) override;
	virtual bool HandleKeyDownEvent(FSlateApplication& SlateApp, const FKeyEvent& InKeyEvent) override;
	virtual bool HandleMouseButtonDownEvent(FSlateApplication& SlateApp, const FPointerEvent& MouseEvent) override;
	virtual bool HandleMouseButtonDoubleClickEvent(FSlateApplication& SlateApp, const FPointerEvent& MouseEvent) override;
	virtual const TCHAR* GetDebugName() const override { return TEXT("CataclysmPressWatch"); }

private:
	struct FPress
	{
		FKey Key;
		FGameplayTag Slot;
		uint64 Frame = 0;
		int32 ArrivedBefore = 0;
		FFacts Facts;
		bool bPaused = false;
		FString Where;
	};

	TWeakObjectPtr<ACataclysmPlayerController> Controller;
	TArray<FPress> Waiting;
	int32 Lines = 0;
	FString Last;
};
