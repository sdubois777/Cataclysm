// Copyright Stephen Dubois. All Rights Reserved.

#include "Player/CataclysmPressWatch.h"

#include "Cataclysm.h"
#include "Framework/Application/SlateApplication.h"
#include "Framework/Application/SlateUser.h"
#include "Layout/WidgetPath.h"
#include "Player/CataclysmPlayerController.h"
#include "Types/ReflectionMetadata.h"
#include "Widgets/SWidget.h"

namespace CataclysmPressWatchLocal
{
	constexpr uint64 FramesToArrive = 2;
	constexpr int32 WidgetsNamed = 4; // The one under the cursor and three parents.

	FString NameOf(const TSharedPtr<SWidget>& Widget)
	{
		return Widget.IsValid() ? FReflectionMetaData::GetWidgetDebugInfo(*Widget) : FString(TEXT("none"));
	}

	FString WhereItWouldGo(FSlateApplication& SlateApp, const FVector2D& Cursor)
	{
		const FWidgetPath Path = SlateApp.LocateWindowUnderMouse(Cursor, SlateApp.GetInteractiveTopLevelWindows());
		TArray<FString> Under;
		for (int32 Index = Path.Widgets.Num() - 1; Index >= 0 && Under.Num() < WidgetsNamed; --Index)
		{
			Under.Add(NameOf(Path.Widgets[Index].Widget));
		}
		const TSharedPtr<FSlateUser> User = SlateApp.GetCursorUser();
		return FString::Printf(TEXT("under the cursor %s; focus on %s; mouse held by %s"),
							   Under.IsEmpty() ? TEXT("none") : *FString::Join(Under, TEXT(" in ")),
							   *NameOf(SlateApp.GetKeyboardFocusedWidget()), *NameOf(User.IsValid() ? User->GetCursorCaptor() : nullptr));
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

void FCataclysmPressWatch::WentDown(const FKey& Key, const uint64 Frame, const bool bTyped, const TFunctionRef<FString()> Where)
{
	const ACataclysmPlayerController* const Player = Controller.Get();
	const FGameplayTag Slot = Player ? Player->SlotOfKey(Key) : FGameplayTag();
	if (!Slot.IsValid())
	{
		return;
	}
	FPress Press;
	Press.Key = Key;
	Press.Slot = Slot;
	Press.Frame = Frame;
	Press.ArrivedBefore = Player->AbilityPressesSeenOf(Slot);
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
		Press.Facts.bArrived = Player->AbilityPressesSeenOf(Press.Slot) > Press.ArrivedBefore;
		if (GetsALine(Press.Facts))
		{
			++Lines;
			Last = FString::Printf(TEXT("PRESS NEVER ARRIVED: %s of %s; %s; paused %s"), *Press.Key.ToString(), *Press.Slot.ToString(),
								   *Press.Where, Press.bPaused ? TEXT("yes") : TEXT("no"));
			UE_LOG(LogCataclysm, Log, TEXT("%s"), *Last);
		}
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
				 [&SlateApp]() { return CataclysmPressWatchLocal::WhereItWouldGo(SlateApp, FVector2D(SlateApp.GetCursorPos())); });
	}
	return false;
}

bool FCataclysmPressWatch::HandleMouseButtonDownEvent(FSlateApplication& SlateApp, const FPointerEvent& MouseEvent)
{
	WentDown(MouseEvent.GetEffectingButton(), GFrameCounter, /*bTyped=*/false, [&SlateApp, &MouseEvent]()
		{ return CataclysmPressWatchLocal::WhereItWouldGo(SlateApp, FVector2D(MouseEvent.GetScreenSpacePosition())); });
	return false;
}

bool FCataclysmPressWatch::HandleMouseButtonDoubleClickEvent(FSlateApplication& SlateApp, const FPointerEvent& MouseEvent)
{
	return HandleMouseButtonDownEvent(SlateApp, MouseEvent); // The second of two quick presses comes as this and not as a press.
}
