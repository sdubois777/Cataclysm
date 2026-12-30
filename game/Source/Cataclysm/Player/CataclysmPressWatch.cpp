// Copyright Stephen Dubois. All Rights Reserved.

#include "Player/CataclysmPressWatch.h"

#include "Cataclysm.h"
#include "EnhancedPlayerInput.h"
#include "Framework/Application/SlateApplication.h"
#include "Framework/Application/SlateUser.h"
#include "Layout/WidgetPath.h"
#include "Player/CataclysmPlayerController.h"
#include "Types/ReflectionMetadata.h"
#include "Widgets/SWidget.h"

namespace CataclysmPressWatchLocal
{
	constexpr uint64 FramesToArrive = 2;
	constexpr uint64 FramesToTheSecondLook = 10; // After the first.
	constexpr int32 WidgetsNamed = 4; // The one under the cursor and three parents.

	FString NameOf(const TSharedPtr<SWidget>& Widget)
	{
		return Widget.IsValid() ? FReflectionMetaData::GetWidgetDebugInfo(*Widget) : FString(TEXT("none"));
	}

	const TCHAR* YesNo(const bool bYes)
	{
		return bYes ? TEXT("yes") : TEXT("no");
	}

	/** How long before `Frame` something last happened. `Then` is 0 when it never has. */
	FString Ago(const uint64 Frame, const uint64 Then)
	{
		return Then == 0 ? FString(TEXT("never"))
						 : FString::Printf(TEXT("%lld frames ago"), static_cast<int64>(Frame) - static_cast<int64>(Then));
	}

	FString WhereItWouldGo(FSlateApplication& SlateApp, const FVector2D& Cursor, const FModifierKeysState& Modifiers,
						   const TSet<FKey>& Buttons)
	{
		const FWidgetPath Path = SlateApp.LocateWindowUnderMouse(Cursor, SlateApp.GetInteractiveTopLevelWindows());
		TArray<FString> Under;
		for (int32 Index = Path.Widgets.Num() - 1; Index >= 0 && Under.Num() < WidgetsNamed; --Index)
		{
			Under.Add(NameOf(Path.Widgets[Index].Widget));
		}
		const TSharedPtr<FSlateUser> User = SlateApp.GetCursorUser();
		return FString::Printf(TEXT("under the cursor %s; focus on %s; mouse held by %s; also down %s"),
							   Under.IsEmpty() ? TEXT("none") : *FString::Join(Under, TEXT(" in ")),
							   *NameOf(SlateApp.GetKeyboardFocusedWidget()), *NameOf(User.IsValid() ? User->GetCursorCaptor() : nullptr),
							   *FCataclysmPressWatch::WhatElseIsDown(Modifiers, Buttons));
	}

	bool IsATextBox(const TSharedPtr<SWidget>& Widget)
	{
		return Widget.IsValid() && Widget->GetTypeAsString().Contains(TEXT("EditableText"));
	}
}

FCataclysmPressWatch::FCataclysmPressWatch(ACataclysmPlayerController& InController)
	: Controller(&InController)
{
}

bool FCataclysmPressWatch::GetsALine(const FFacts& Facts)
{
	return !Facts.bArrived && Facts.bHasACharacter && !Facts.bLetTheWalkRun && !Facts.bPausedByAScreen && !Facts.bTyped;
}

FString FCataclysmPressWatch::WhatElseIsDown(const FModifierKeysState& Modifiers, const TSet<FKey>& Buttons)
{
	TArray<FString> Down;
	if (Modifiers.IsShiftDown())
	{
		Down.Add(TEXT("Shift"));
	}
	if (Modifiers.IsControlDown())
	{
		Down.Add(TEXT("Ctrl"));
	}
	if (Modifiers.IsAltDown())
	{
		Down.Add(TEXT("Alt"));
	}
	for (const FKey& Button : {EKeys::LeftMouseButton, EKeys::RightMouseButton, EKeys::MiddleMouseButton,
							   EKeys::ThumbMouseButton, EKeys::ThumbMouseButton2})
	{
		if (Buttons.Contains(Button))
		{
			Down.Add(Button.ToString());
		}
	}
	return Down.IsEmpty() ? FString(TEXT("none")) : FString::Join(Down, TEXT(", "));
}

FString FCataclysmPressWatch::WhatTheKeysDo(const ACataclysmPlayerController& Player, const FPress& Press, const uint64 Frame)
{
	using namespace CataclysmPressWatchLocal;
	// A FLUSH THE ENGINE ASKS OF THE PLAYER INPUT ITSELF IS NOT COUNTED, only one asked of the controller: the console and an
	// input injected by code do the first, a viewport that loses the focus the second.
	const UEnhancedPlayerInput* const Input = Cast<UEnhancedPlayerInput>(Player.PlayerInput);
	return FString::Printf(TEXT("handed to the controller %s; held down %s; ignored until released %s; keys flushed %s; input mode set %s"),
						   YesNo(Player.KeyPressesHandedIn(Press.Key) > Press.HandedBefore), YesNo(Player.IsInputKeyDown(Press.Key)),
						   YesNo(Input && Input->IsKeyIgnored(Press.Key)), *Ago(Frame, Player.FrameOfTheLastFlush()),
						   *Ago(Frame, Player.FrameOfTheLastInputMode()));
}

void FCataclysmPressWatch::WentDown(const FKey& Key, const uint64 Frame, const bool bTyped, const TFunctionRef<FString()> Where)
{
	const ACataclysmPlayerController* const Player = Controller.Get();
	const FGameplayTag Slot = Player ? Player->SlotOfKey(Key) : FGameplayTag();
	if (!Slot.IsValid())
	{
		return;
	}
	for (FPress& Earlier : Waiting)
	{
		Earlier.bPressedAgain |= Earlier.Key == Key;
	}
	FPress Press;
	Press.Key = Key;
	Press.Slot = Slot;
	Press.Frame = Frame;
	Press.ArrivedBefore = Player->AbilityPressesSeenOf(Slot);
	Press.HandedBefore = Player->KeyPressesHandedIn(Key);
	Press.bPaused = Player->IsPaused();
	// AS THEY STAND NOW, before the press acts: it may end the hold, or close the screen.
	Press.Facts.bHasACharacter = Player->GetPawn() != nullptr;
	Press.Facts.bLetTheWalkRun = Player->IsHeldUntilFirstInput();
	Press.Facts.bPausedByAScreen = Press.bPaused && (Player->IsAMenuScreenOpen() || Player->IsPauseScreenWanted());
	Press.Facts.bTyped = bTyped;
	Press.Where = Where();
	Waiting.Add(MoveTemp(Press));
}

void FCataclysmPressWatch::Look(const uint64 Frame)
{
	const ACataclysmPlayerController* const Player = Controller.Get();
	if (!Player)
	{
		Waiting.Reset();
		return;
	}
	for (int32 Index = 0; Index < Waiting.Num();)
	{
		FPress& Press = Waiting[Index];
		if (Frame < Press.Frame + CataclysmPressWatchLocal::FramesToArrive)
		{
			++Index;
			continue;
		}
		const bool bArrivedByNow = Player->AbilityPressesSeenOf(Press.Slot) > Press.ArrivedBefore;
		if (Press.Keys.IsEmpty()) // The first look.
		{
			Press.Facts.bArrived = bArrivedByNow;
			if (!GetsALine(Press.Facts))
			{
				Waiting.RemoveAt(Index);
				continue;
			}
			Press.Keys = WhatTheKeysDo(*Player, Press, Frame);
		}
		if (Frame < Press.Frame + CataclysmPressWatchLocal::FramesToArrive + CataclysmPressWatchLocal::FramesToTheSecondLook)
		{
			++Index;
			continue;
		}
		++Lines;
		Last = FString::Printf(TEXT("%s: %s of %s; %s; paused %s; %d frames after it: %s; %d frames later: %s%s"),
							   bArrivedByNow && !Press.bPressedAgain ? TEXT("PRESS ARRIVED LATE") : TEXT("PRESS NEVER ARRIVED"),
							   *Press.Key.ToString(), *Press.Slot.ToString(), *Press.Where, CataclysmPressWatchLocal::YesNo(Press.bPaused),
							   static_cast<int32>(CataclysmPressWatchLocal::FramesToArrive), *Press.Keys,
							   static_cast<int32>(CataclysmPressWatchLocal::FramesToTheSecondLook),
							   bArrivedByNow ? TEXT("arrived") : TEXT("still not arrived"),
							   Press.bPressedAgain ? TEXT(", and the key was pressed again meanwhile") : TEXT(""));
		UE_LOG(LogCataclysm, Log, TEXT("%s"), *Last);
		Waiting.RemoveAt(Index);
	}
}

void FCataclysmPressWatch::Tick(const float DeltaTime, FSlateApplication& SlateApp, TSharedRef<ICursor> Cursor)
{
	Look(GFrameCounter);
}

bool FCataclysmPressWatch::HandleKeyDownEvent(FSlateApplication& SlateApp, const FKeyEvent& InKeyEvent)
{
	if (!InKeyEvent.IsRepeat())
	{
		WentDown(InKeyEvent.GetKey(), GFrameCounter, CataclysmPressWatchLocal::IsATextBox(SlateApp.GetKeyboardFocusedWidget()),
				 [&SlateApp, &InKeyEvent]()
				 {
					 return CataclysmPressWatchLocal::WhereItWouldGo(SlateApp, FVector2D(SlateApp.GetCursorPos()),
																	 InKeyEvent.GetModifierKeys(), SlateApp.GetPressedMouseButtons());
				 });
	}
	return false;
}

bool FCataclysmPressWatch::HandleMouseButtonDownEvent(FSlateApplication& SlateApp, const FPointerEvent& MouseEvent)
{
	WentDown(MouseEvent.GetEffectingButton(), GFrameCounter, /*bTyped=*/false, [&SlateApp, &MouseEvent]()
		{
			return CataclysmPressWatchLocal::WhereItWouldGo(SlateApp, FVector2D(MouseEvent.GetScreenSpacePosition()),
															MouseEvent.GetModifierKeys(), MouseEvent.GetPressedButtons());
		});
	return false;
}

bool FCataclysmPressWatch::HandleMouseButtonDoubleClickEvent(FSlateApplication& SlateApp, const FPointerEvent& MouseEvent)
{
	return HandleMouseButtonDownEvent(SlateApp, MouseEvent); // The second of two quick presses comes as this and not as a press.
}
