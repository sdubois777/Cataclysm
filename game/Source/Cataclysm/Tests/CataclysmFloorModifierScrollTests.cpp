// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "Blueprint/WidgetBlueprintGeneratedClass.h"
#include "Blueprint/WidgetTree.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "Components/ScrollBox.h"
#include "Engine/World.h"
#include "Interface/CataclysmFloorModifierPanel.h"
#include "Interface/CataclysmFloorModifierPanelLayout.h"
#include "Misc/ScopeExit.h"
#include "Player/CataclysmPlayerController.h"
#include "Player/CataclysmPlayerState.h"
#include "Tests/CataclysmTestWorld.h"
#include "UObject/Package.h"

/**
 * The floor's modifier panel scrolls with the mouse wheel. 2026-12-14: the owner, playing, "you can't scroll down in
 * the modifier window", and missed the second of two modifiers. The panel takes no input of its own -- it must never
 * take a click -- so `ACataclysmPlayerController::WheelTurned` brings the wheel to it, and only a turn the list does
 * not take zooms the camera.
 *
 * WHAT THESE CANNOT SEE: a real cursor over a drawn list, and the scroll box's own figure for how far a laid-out list
 * can scroll. A test world has neither, so `SetFloorListUnderCursorForTest` and `SetScrollableLengthForTest` stand in
 * for them; the owner's next packaged build is where the drawn half is seen.
 */
namespace CataclysmFloorModifierScrollTest
{
	using Layout = UCataclysmFloorModifierPanelLayout;

	/** How far the test's long list can scroll, in Slate units: five notches' worth. */
	constexpr float LongList = 300.0f;

	/**
	 * The game's own controller possessing a player character on a player state. As `FDeadPressPlayer` makes one; a
	 * name of its own, because a unity build joins test files.
	 */
	struct FFloorScrollPlayer
	{
		ACataclysmPlayerController* Controller = nullptr;
		ACataclysmPlayerCharacter* Character = nullptr;

		explicit FFloorScrollPlayer(UWorld* World)
		{
			ACataclysmPlayerState* State = World->SpawnActor<ACataclysmPlayerState>();
			Controller = World->SpawnActor<ACataclysmPlayerController>();
			Character = World->SpawnActor<ACataclysmPlayerCharacter>();
			if (!State || !Controller || !Character)
			{
				Controller = nullptr;
				return;
			}
			Controller->SetPlayerState(State);
			Controller->Possess(Character);
		}

		bool IsReady() const { return Controller != nullptr && Character != nullptr; }
	};

	/** A panel with no Blueprint tree, whose list can scroll `Length`. */
	UCataclysmFloorModifierPanel* PanelWhoseListScrolls(float Length)
	{
		UCataclysmFloorModifierPanel* Panel = NewObject<UCataclysmFloorModifierPanel>(GetTransientPackage());
		Panel->SetScrollableLengthForTest(Length);
		return Panel;
	}
}

/**
 * The arithmetic of a wheel turn: one notch toward the player moves the list 60 down, a notch forward moves it back
 * up, and it stops at its first line and at its last. A list that fits its box does not move. Prints "LIST OFFSETS".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmFloorScrollArithmeticTest,
	"Cataclysm.FloorModifierScroll.TheListMovesSixtyPerNotchAndStopsAtItsEnds",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmFloorScrollArithmeticTest::RunTest(const FString&)
{
	using namespace CataclysmFloorModifierScrollTest;

	const float Down = Layout::ScrolledListOffset(0.0f, -1.0f, LongList);
	const float BackUp = Layout::ScrolledListOffset(Down, 1.0f, LongList);
	const float PastTheEnd = Layout::ScrolledListOffset(280.0f, -1.0f, LongList);
	const float PastTheTop = Layout::ScrolledListOffset(0.0f, 1.0f, LongList);
	const float Fits = Layout::ScrolledListOffset(0.0f, -1.0f, 0.0f);
	AddInfo(FString::Printf(TEXT("LIST OFFSETS: down %.1f, back up %.1f, past the end %.1f, past the top %.1f, fits %.1f"),
							Down, BackUp, PastTheEnd, PastTheTop, Fits));

	TestEqual(TEXT("the step is the ruled 60"), Layout::ListScrollStepPerNotch, 60.0f);
	TestEqual(TEXT("one notch toward the player moves the list 60 down"), Down, 60.0f);
	TestEqual(TEXT("one notch forward moves it back to its first line"), BackUp, 0.0f);
	TestEqual(TEXT("it stops at its last line"), PastTheEnd, LongList);
	TestEqual(TEXT("and at its first"), PastTheTop, 0.0f);
	TestEqual(TEXT("a list that fits its box does not move"), Fits, 0.0f);
	return true;
}

/**
 * A wheel turn with the cursor on a list that can move scrolls the list and leaves the camera where it was. CONTROLS,
 * each one notch toward the player: with the cursor off the list, with a list that fits its box, and with a menu
 * screen open over it, the camera zooms and the list stays. Before 2026-12-14 every turn zoomed the camera. Prints
 * "WHEEL".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmFloorScrollWheelTest,
	"Cataclysm.FloorModifierScroll.TheWheelOverTheListScrollsItAndLeavesTheCamera",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmFloorScrollWheelTest::RunTest(const FString&)
{
	using namespace CataclysmFloorModifierScrollTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("set-up: a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	FFloorScrollPlayer Player(World);
	if (!TestTrue(TEXT("set-up: the game's controller possesses a player character"), Player.IsReady()))
	{
		return false;
	}
	UCataclysmFloorModifierPanel* Panel = PanelWhoseListScrolls(LongList);
	Player.Controller->SetFloorModifierPanelForTest(Panel);
	Player.Controller->SetFloorListUnderCursorForTest(true);

	const float Resting = Player.Character->GetTargetCameraDistance();
	Player.Controller->WheelTurned(-1.0f);
	const float OverListOffset = Panel->ShownListOffset();
	const float OverListCamera = Player.Character->GetTargetCameraDistance();

	// CONTROL: THE CURSOR OFF THE LIST.
	Player.Controller->SetFloorListUnderCursorForTest(false);
	Player.Controller->WheelTurned(-1.0f);
	const float OffListOffset = Panel->ShownListOffset();
	const float OffListCamera = Player.Character->GetTargetCameraDistance();

	// CONTROL: A LIST THAT FITS ITS BOX, with the cursor on it.
	UCataclysmFloorModifierPanel* Short = PanelWhoseListScrolls(0.0f);
	Player.Controller->SetFloorModifierPanelForTest(Short);
	Player.Controller->SetFloorListUnderCursorForTest(true);
	Player.Controller->WheelTurned(-1.0f);
	const float FitsOffset = Short->ShownListOffset();
	const float FitsCamera = Player.Character->GetTargetCameraDistance();

	// CONTROL: A MENU SCREEN OPEN, drawn over the panel, with the cursor on a list that can move.
	Player.Controller->SetFloorModifierPanelForTest(Panel);
	Player.Controller->SetAScreenOpenForTest(true);
	Player.Controller->WheelTurned(-1.0f);
	Player.Controller->SetAScreenOpenForTest(false);
	const float MenuOffset = Panel->ShownListOffset();
	const float MenuCamera = Player.Character->GetTargetCameraDistance();

	AddInfo(FString::Printf(TEXT("WHEEL: camera resting %.0f; over the list: list %.0f, camera %.0f; off it: list %.0f, "
								 "camera %.0f; list that fits: list %.0f, camera %.0f; menu open: list %.0f, camera %.0f"),
							Resting, OverListOffset, OverListCamera, OffListOffset, OffListCamera, FitsOffset,
							FitsCamera, MenuOffset, MenuCamera));

	TestEqual(TEXT("the wheel over a list that can move scrolls it one notch"), OverListOffset, 60.0f);
	TestEqual(TEXT("and the camera does not zoom"), OverListCamera, Resting);
	TestEqual(TEXT("CONTROL: off the list, the list stays"), OffListOffset, 60.0f);
	TestNotEqual(TEXT("CONTROL: and the camera zooms"), OffListCamera, OverListCamera);
	TestEqual(TEXT("CONTROL: a list that fits does not move"), FitsOffset, 0.0f);
	TestNotEqual(TEXT("CONTROL: and the camera zooms"), FitsCamera, OffListCamera);
	TestEqual(TEXT("CONTROL: with a menu screen open, the list stays"), MenuOffset, 60.0f);
	TestNotEqual(TEXT("CONTROL: and the camera zooms"), MenuCamera, FitsCamera);
	return true;
}

/**
 * A new floor starts at the top of the list, and a refresh of the same floor -- a live count moving on a blow --
 * keeps the place, so the list does not jump while the player reads it. Prints "NEW FLOOR".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmFloorScrollNewFloorTest,
	"Cataclysm.FloorModifierScroll.ANewFloorStartsAtTheTopAndARefreshKeepsThePlace",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmFloorScrollNewFloorTest::RunTest(const FString&)
{
	using namespace CataclysmFloorModifierScrollTest;

	UCataclysmFloorModifierPanel* Panel = PanelWhoseListScrolls(LongList);
	const TArray<FName> Two = {FName(TEXT("Famine_Starvation")), FName(TEXT("War_Morale_Break"))};
	const TArray<FName> Other = {FName(TEXT("Famine_Starvation"))};

	Panel->SetFloorModifiers(Two, 2);
	Panel->ScrollList(-1.0f);
	const float Scrolled = Panel->ShownListOffset();

	TMap<FName, FString> Counts;
	Counts.Add(Two[0], TEXT("3 of 20"));
	Panel->SetFloorModifiers(Two, 2, Counts);
	const float AfterARefresh = Panel->ShownListOffset();

	Panel->SetFloorModifiers(Two, 3);
	const float AfterTheNextFloor = Panel->ShownListOffset();

	Panel->ScrollList(-1.0f);
	Panel->SetFloorModifiers(Other, 3);
	const float AfterOtherModifiers = Panel->ShownListOffset();

	AddInfo(FString::Printf(TEXT("NEW FLOOR: scrolled %.0f, after a refresh %.0f, after the next floor %.0f, after other "
								 "modifiers on the same floor number %.0f"),
							Scrolled, AfterARefresh, AfterTheNextFloor, AfterOtherModifiers));

	TestEqual(TEXT("set-up: one notch scrolled the list"), Scrolled, 60.0f);
	TestEqual(TEXT("a refresh of the same floor keeps the place"), AfterARefresh, 60.0f);
	TestEqual(TEXT("the next floor starts at the top"), AfterTheNextFloor, 0.0f);
	TestEqual(TEXT("so do other modifiers under the same floor number, as a new dungeon's floor 3 has"),
			  AfterOtherModifiers, 0.0f);
	return true;
}

/**
 * The panel's asset binds its list as a scroll box, read from the asset's own widget tree because a test world has no
 * game instance for `CreateWidget` (#1841), as the character select screen's asset test does. Prints "SCROLL BAR":
 * the asset's scroll-bar settings, as measured rather than as remembered, since the coordinating session asked whether
 * a bar shows when the list overflows.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmFloorScrollAssetTest,
	"Cataclysm.FloorModifierScroll.ThePanelsAssetHoldsItsListInAScrollBox",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmFloorScrollAssetTest::RunTest(const FString&)
{
	const TSoftClassPtr<UCataclysmFloorModifierPanel> Path(
		FSoftObjectPath(TEXT("/Game/Interface/WBP_FloorModifiers.WBP_FloorModifiers_C")));
	UClass* PanelClass = Path.LoadSynchronous();
	if (!TestNotNull(TEXT("WBP_FloorModifiers loads"), PanelClass))
	{
		return false;
	}
	const UWidgetBlueprintGeneratedClass* Generated = Cast<UWidgetBlueprintGeneratedClass>(PanelClass);
	const UWidgetTree* Tree = Generated ? Generated->GetWidgetTreeArchetype() : nullptr;
	if (!TestNotNull(TEXT("it is a widget blueprint with a tree"), Tree))
	{
		return false;
	}
	const UScrollBox* List = Cast<UScrollBox>(Tree->FindWidget(TEXT("ModifierBox")));
	if (!TestNotNull(TEXT("its ModifierBox is a scroll box"), List))
	{
		return false;
	}
	const UEnum* Visibility = StaticEnum<ESlateVisibility>();
	AddInfo(FString::Printf(TEXT("SCROLL BAR: visibility %s, always shown %s, track always shown %s, thickness %.1f, "
								 "right-click drag scrolling %s"),
							*Visibility->GetNameStringByValue(static_cast<int64>(List->GetScrollBarVisibility())),
							List->IsAlwaysShowScrollbar() ? TEXT("yes") : TEXT("no"),
							List->IsAlwaysShowScrollbarTrack() ? TEXT("yes") : TEXT("no"),
							List->GetScrollbarThickness().X,
							List->IsAllowRightClickDragScrolling() ? TEXT("yes") : TEXT("no")));
	return true;
}

#endif // WITH_AUTOMATION_TESTS
