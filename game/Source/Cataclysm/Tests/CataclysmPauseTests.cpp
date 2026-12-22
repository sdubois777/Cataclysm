// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmCombatAttributeSet.h"
#include "AbilitySystem/CataclysmGameplayAbility.h"
#include "Input/CataclysmInputConfig.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmSkillSlots.h"
#include "AbilitySystem/CataclysmTeams.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "Dungeon/CataclysmDungeonGameMode.h"
#include "Interface/CataclysmPauseScreenWidget.h"
#include "Items/CataclysmDroppedItem.h"
#include "Player/CataclysmPlayerController.h"
#include "Player/CataclysmPlayerState.h"
#include "Engine/GameInstance.h"
#include "Engine/LocalPlayer.h"
#include "EnhancedInputSubsystems.h"
#include "EnhancedPlayerInput.h"
#include "InputMappingContext.h"
#include "Items/CataclysmEquipmentComponent.h"
#include "Items/CataclysmInventoryComponent.h"
#include "Items/CataclysmItem.h"
#include "Items/CataclysmWearing.h"
#include "Engine/World.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/PlayerState.h"
#include "GameplayEffect.h"
#include "Misc/ScopeExit.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Button.h"
#include "Components/PanelWidget.h"
#include "Components/TextBlock.h"
#include "Kismet/GameplayStatics.h"
#include "HAL/IConsoleManager.h"
#include "Misc/StringOutputDevice.h"
#include "Save/CataclysmSaveStorage.h"
#include "Save/CataclysmSaveWriter.h"
#include "Tests/CataclysmSaveExampleRecord.h"
#include "Tests/CataclysmTestSkip.h"
#include "Tests/CataclysmTestWorld.h"

/**
 * Pausing. The project owner, 2026-11-24: "Also, i'm pretty sure it's already in the design, but we need to be able to
 * pause. Offline and online, pause is a must". It was not in the design, and nothing in the game read Esc.
 *
 * WHAT IS BUILT. Esc closes every open screen; with none open it pauses through the engine's own pause
 * (`APlayerController::SetPause`) and asks for the pause screen; on a paused game it resumes. The player's frame does
 * nothing to the world while paused. `docs/DECISIONS.md`, 2026-11-24.
 *
 * A WORLD THE ENGINE'S PAUSE WORKS IN. `APlayerController::SetPause` asks the world's authority game mode, and a world
 * from `CataclysmTestWorld::MakeWorldThatHasBegunPlay` has none: `UWorld::SetGameMode` needs a game instance to make
 * one. So these tests give the test world a plain `UGameInstance` and the ENGINE'S OWN `AGameModeBase`, never
 * `ACataclysmGameMode`, which would begin saving a run and supply a difficulty tier of its own (the second is the
 * reason `CataclysmTestWorld.h` gives for having no game mode at all). The controller then gets a player state from
 * that game mode, which is what the pause names as its pauser.
 *
 * THE WORLD IS TICKED BY THE ENGINE, `UWorld::Tick`, which no other test in the project does: `RunClock` moves the
 * clock and fires the timers by hand, and so would move them in a paused game too. The pause is the engine's choice not
 * to tick, so only the engine's tick can show it. Epic's own `System.Engine.TimerManager` test ticks a test world the
 * same way, advancing `GFrameCounter` each frame so the timer manager runs. The controller's own tick is switched off
 * there, so a world's frame is not also the controller's frame, which has its own test below.
 *
 * EACH CLOCK IS READ THREE TIMES: running (the control), paused (it must not move), and running again (it moves on).
 *
 * WHAT NO TEST HERE CAN SEE. The pause screen drawn, its button clicked by a mouse, and Esc reaching the game through
 * Play In Editor, whose Stop command takes Esc first unless `game/Config/DefaultEditorSettings.ini` has moved it to
 * Shift+Esc. A test world has no viewport and no local player; the owner's press is the test of those
 * (`docs/Play_Loop_Checklist.md`, step 34).
 *
 * NOT COMPILED AND NOT RUN BY THE SESSION THAT WROTE IT.
 */
namespace CataclysmPauseTest
{
	/** One frame of the engine's tick, at twenty frames a second. */
	constexpr float PauseFrameSeconds = 0.05f;

	/** What Esc did, by name, for a message. */
	const TCHAR* PauseEscapeName(const ECataclysmEscape Did)
	{
		switch (Did)
		{
			case ECataclysmEscape::ClosedScreens:
				return TEXT("ClosedScreens");
			case ECataclysmEscape::Paused:
				return TEXT("Paused");
			case ECataclysmEscape::Resumed:
				return TEXT("Resumed");
			case ECataclysmEscape::Refused:
				return TEXT("Refused");
		}
		return TEXT("(not an answer)");
	}

	/** One press of Esc, as the game viewport delivers it, with no viewport. */
	bool PressEsc(ACataclysmPlayerController* Controller, const EInputEvent Event = IE_Pressed)
	{
		return Controller->InputKey(FInputKeyEventArgs::CreateSimulated(EKeys::Escape, Event, 1.0f));
	}

	/**
	 * The engine's whole tick, frame by frame, for `Seconds`. `GFrameCounter` moves first, as `RunClock`'s comment
	 * says why: `FTimerManager::Tick` does nothing twice in one frame.
	 */
	void TickTheWorld(UWorld* World, const float Seconds)
	{
		const int32 Frames = FMath::RoundToInt(Seconds / PauseFrameSeconds);
		for (int32 Frame = 0; Frame < Frames; ++Frame)
		{
			++GFrameCounter;
			World->Tick(LEVELTICK_All, PauseFrameSeconds);
		}
	}

	/** The engine's plain game mode, which every test here used until issue #3204. */
	const TCHAR* const TheEnginesGameMode = TEXT("game=/Script/Engine.GameModeBase");

	/**
	 * The dungeon's game mode, for issue #3204: a menu screen pauses the game only in a dungeon, which the controller
	 * reads as the world's authority game mode being `ACataclysmDungeonGameMode`. Made the same way as the engine's, and
	 * never ticked by these tests, so its frame (the beat, the floor's clocks) does not run.
	 */
	const TCHAR* const TheDungeonsGameMode = TEXT("game=/Script/Cataclysm.CataclysmDungeonGameMode");

	/**
	 * A begun world with a game mode in it -- the engine's own unless told otherwise -- and the game's controller
	 * holding a player state.
	 */
	struct FPausableWorld
	{
		explicit FPausableWorld(const TCHAR* GameOption = TheEnginesGameMode)
		{
			World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
			if (!World)
			{
				return;
			}

			// THE ENGINE'S PLAIN GAME MODE, made the way the engine makes one: `UWorld::SetGameMode` asks the world's
			// game instance, and the URL's "game" option names the class.
			World->SetGameInstance(NewObject<UGameInstance>(GEngine));
			FURL WithTheGameMode;
			WithTheGameMode.AddOption(GameOption);
			World->SetGameMode(WithTheGameMode);

			Controller = World->SpawnActor<ACataclysmPlayerController>();
			if (!Controller)
			{
				return;
			}
			// A PLAYER STATE, which a controller is given by the game mode as it is made; one is spawned if not.
			if (!Controller->PlayerState)
			{
				Controller->SetPlayerState(World->SpawnActor<APlayerState>());
			}
			Controller->SetActorTickEnabled(false);
		}

		~FPausableWorld()
		{
			if (World)
			{
				World->DestroyWorld(/*bInformEngineOfWorld=*/false);
			}
		}

		FPausableWorld(const FPausableWorld&) = delete;
		FPausableWorld& operator=(const FPausableWorld&) = delete;

		bool IsUsable() const { return World && World->GetAuthGameMode() && Controller && Controller->PlayerState; }

		/** Whether the world's game mode is the dungeon's, which is what the controller asks. */
		bool IsADungeon() const { return World && World->GetAuthGameMode<ACataclysmDungeonGameMode>() != nullptr; }

		UWorld* World = nullptr;
		ACataclysmPlayerController* Controller = nullptr;
	};

	/** A plain actor with an ability system, 1,000 health and no defences: `CataclysmDebuffCutsDamageTests.cpp`'s rig. */
	struct FPauseRig
	{
		explicit FPauseRig(UWorld* World)
		{
			Actor = World->SpawnActor<AActor>();
			check(Actor);

			AbilitySystem = NewObject<UCataclysmAbilitySystemComponent>(Actor);
			AbilitySystem->RegisterComponent();

			// Raw pointers on purpose: AddAttributeSetSubobject is a template and a TObjectPtr deduces the wrapper.
			UCataclysmVitalAttributeSet* NewVitals = NewObject<UCataclysmVitalAttributeSet>(Actor);
			UCataclysmCombatAttributeSet* NewCombat = NewObject<UCataclysmCombatAttributeSet>(Actor);
			AbilitySystem->AddAttributeSetSubobject(NewVitals);
			AbilitySystem->AddAttributeSetSubobject(NewCombat);
			AbilitySystem->InitAbilityActorInfo(Actor, Actor);

			AbilitySystem->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetMaxHealthAttribute(), 1000.0f);
			AbilitySystem->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetHealthAttribute(), 1000.0f);
		}

		~FPauseRig()
		{
			if (Actor)
			{
				Actor->Destroy();
			}
		}

		FPauseRig(const FPauseRig&) = delete;
		FPauseRig& operator=(const FPauseRig&) = delete;

		float Health() const
		{
			return AbilitySystem->GetNumericAttribute(UCataclysmVitalAttributeSet::GetHealthAttribute());
		}

		AActor* Actor = nullptr;
		UCataclysmAbilitySystemComponent* AbilitySystem = nullptr;
	};

	/**
	 * The game's controller possessing a player character on a player state, as `FPossessedPlayer` in
	 * `CataclysmDungeonModifierEffectsTests.cpp` makes one, in a world with no game mode: the controller's frame is
	 * called by hand, so nothing here needs the world paused.
	 */
	struct FPausePlayer
	{
		explicit FPausePlayer(UWorld* World)
		{
			PlayerState = World->SpawnActor<ACataclysmPlayerState>();
			Controller = World->SpawnActor<ACataclysmPlayerController>();
			Character = World->SpawnActor<ACataclysmPlayerCharacter>(FVector::ZeroVector, FRotator::ZeroRotator);
			if (!PlayerState || !Controller || !Character)
			{
				return;
			}
			Controller->SetPlayerState(PlayerState);
			Controller->Possess(Character);
		}

		bool IsUsable() const { return PlayerState && Controller && Character; }

		ACataclysmPlayerState* PlayerState = nullptr;
		ACataclysmPlayerController* Controller = nullptr;
		ACataclysmPlayerCharacter* Character = nullptr;
	};
}

/**
 * The rule itself, in every case: a paused game resumes, an open screen closes, and only Esc with nothing open pauses.
 * A PAUSED GAME RESUMES EVEN WITH A SCREEN OPEN, because the pause screen is on top. Prints "ESC RULE".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPauseEscRuleTest,
	"Cataclysm.Pause.EscClosesAScreenFirstPausesWithNothingOpenAndResumesAPausedGame",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmPauseEscRuleTest::RunTest(const FString&)
{
	using namespace CataclysmPauseTest;
	using Controller = ACataclysmPlayerController;

	const ECataclysmEscape NothingOpen = Controller::EscapeDoes(/*bAScreenIsOpen=*/false, /*bPauseScreenIsUp=*/false);
	const ECataclysmEscape AScreenOpen = Controller::EscapeDoes(true, false);
	const ECataclysmEscape Paused = Controller::EscapeDoes(false, true);
	const ECataclysmEscape PausedAndAScreenOpen = Controller::EscapeDoes(true, true);
	AddInfo(FString::Printf(TEXT("ESC RULE: nothing open %s, a screen open %s, paused %s, paused with a screen open %s"),
							PauseEscapeName(NothingOpen), PauseEscapeName(AScreenOpen), PauseEscapeName(Paused),
							PauseEscapeName(PausedAndAScreenOpen)));

	TestEqual(TEXT("Esc with nothing open pauses"), FString(PauseEscapeName(NothingOpen)), FString(TEXT("Paused")));
	TestEqual(TEXT("Esc with a screen open closes it"), FString(PauseEscapeName(AScreenOpen)),
			  FString(TEXT("ClosedScreens")));
	TestEqual(TEXT("Esc on a paused game resumes it"), FString(PauseEscapeName(Paused)), FString(TEXT("Resumed")));
	TestEqual(TEXT("and resumes it even with a screen open under the pause screen"),
			  FString(PauseEscapeName(PausedAndAScreenOpen)), FString(TEXT("Resumed")));
	return true;
}

/**
 * Esc with nothing open pauses the world, through the engine's game mode, and asks for the pause screen. The press goes
 * in where the game viewport delivers one, `InputKey`, and the controller takes it. CONTROL: the world ran before it.
 * Prints "ESC PAUSES".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPauseEscPausesTest,
	"Cataclysm.Pause.EscWithNothingOpenPausesTheGameAndAsksForThePauseScreen",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmPauseEscPausesTest::RunTest(const FString&)
{
	using namespace CataclysmPauseTest;

	const FPausableWorld Pausable;
	if (!TestTrue(TEXT("set-up: a world with the engine's game mode and the game's controller holding a player state"),
				  Pausable.IsUsable()))
	{
		return false;
	}
	UWorld* World = Pausable.World;
	ACataclysmPlayerController* Controller = Pausable.Controller;

	const bool bRanBefore = !World->IsPaused();
	const bool bNothingOpen = !Controller->HasAScreenEscCloses();
	const bool bTaken = PressEsc(Controller);
	AddInfo(FString::Printf(TEXT("ESC PAUSES: ran before %s, nothing open %s; Esc taken %s, world paused %s, pause screen "
								 "wanted %s, cursor over the interface %s"),
							bRanBefore ? TEXT("yes") : TEXT("NO"), bNothingOpen ? TEXT("yes") : TEXT("NO"),
							bTaken ? TEXT("yes") : TEXT("NO"), World->IsPaused() ? TEXT("yes") : TEXT("NO"),
							Controller->IsPauseScreenWanted() ? TEXT("yes") : TEXT("NO"),
							Controller->CursorIsOverInterface() ? TEXT("yes") : TEXT("NO")));

	TestTrue(TEXT("CONTROL: the world ran before Esc"), bRanBefore);
	TestTrue(TEXT("set-up: no screen was open"), bNothingOpen);
	TestTrue(TEXT("the controller takes Esc"), bTaken);
	TestTrue(TEXT("Esc with nothing open pauses the world"), World->IsPaused());
	TestTrue(TEXT("and asks for the pause screen"), Controller->IsPauseScreenWanted());
	TestTrue(TEXT("and the cursor reads as over the interface, so nothing under it is described"),
			 Controller->CursorIsOverInterface());
	return true;
}

/**
 * Esc on the paused game resumes it, and the pause screen is no longer wanted. Prints "ESC RESUMES".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPauseEscResumesTest,
	"Cataclysm.Pause.EscOnThePausedGameResumesIt",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmPauseEscResumesTest::RunTest(const FString&)
{
	using namespace CataclysmPauseTest;

	const FPausableWorld Pausable;
	if (!TestTrue(TEXT("set-up: a world with the engine's game mode and the game's controller holding a player state"),
				  Pausable.IsUsable()))
	{
		return false;
	}
	UWorld* World = Pausable.World;
	ACataclysmPlayerController* Controller = Pausable.Controller;

	const ECataclysmEscape First = Controller->PressEscape();
	if (!TestTrue(TEXT("set-up: the first Esc paused the world"), First == ECataclysmEscape::Paused && World->IsPaused()))
	{
		return false;
	}

	const ECataclysmEscape Second = Controller->PressEscape();
	AddInfo(FString::Printf(TEXT("ESC RESUMES: first %s, second %s; world paused %s, pause screen wanted %s"),
							PauseEscapeName(First), PauseEscapeName(Second), World->IsPaused() ? TEXT("YES") : TEXT("no"),
							Controller->IsPauseScreenWanted() ? TEXT("YES") : TEXT("no")));

	TestEqual(TEXT("the second Esc resumes"), FString(PauseEscapeName(Second)), FString(TEXT("Resumed")));
	TestFalse(TEXT("the world runs again"), World->IsPaused());
	TestFalse(TEXT("and the pause screen is not wanted"), Controller->IsPauseScreenWanted());
	TestFalse(TEXT("and the cursor is no longer over the interface"), Controller->CursorIsOverInterface());

	// AND A THIRD PAUSES AGAIN: the pause can be taken any number of times.
	TestEqual(TEXT("a third Esc pauses again"), FString(PauseEscapeName(Controller->PressEscape())),
			  FString(TEXT("Paused")));
	TestTrue(TEXT("and the world is paused again"), World->IsPaused());
	return true;
}

/**
 * Esc with a screen open closes it and DOES NOT PAUSE: the control for the two tests above. A test world cannot put a
 * real screen in a viewport, so `SetAScreenOpenForTest` stands in for one; the closing itself is each screen's own
 * toggle, which the owner's press covers. The next Esc, with nothing left open, pauses. Prints "ESC CLOSES".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPauseEscClosesTest,
	"Cataclysm.Pause.EscWithAScreenOpenClosesItAndDoesNotPause",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmPauseEscClosesTest::RunTest(const FString&)
{
	using namespace CataclysmPauseTest;

	const FPausableWorld Pausable;
	if (!TestTrue(TEXT("set-up: a world with the engine's game mode and the game's controller holding a player state"),
				  Pausable.IsUsable()))
	{
		return false;
	}
	UWorld* World = Pausable.World;
	ACataclysmPlayerController* Controller = Pausable.Controller;

	Controller->SetAScreenOpenForTest(true);
	if (!TestTrue(TEXT("set-up: a screen Esc closes is open"), Controller->HasAScreenEscCloses()))
	{
		return false;
	}

	const bool bTaken = PressEsc(Controller);
	const bool bPausedAfterTheFirst = World->IsPaused();
	const bool bWantedAfterTheFirst = Controller->IsPauseScreenWanted();
	const bool bStillOpen = Controller->HasAScreenEscCloses();
	const ECataclysmEscape Second = Controller->PressEscape();
	AddInfo(FString::Printf(TEXT("ESC CLOSES: with a screen open, Esc taken %s, paused %s, pause screen wanted %s, still "
								 "open %s; the next Esc %s"),
							bTaken ? TEXT("yes") : TEXT("NO"), bPausedAfterTheFirst ? TEXT("YES") : TEXT("no"),
							bWantedAfterTheFirst ? TEXT("YES") : TEXT("no"), bStillOpen ? TEXT("YES") : TEXT("no"),
							PauseEscapeName(Second)));

	TestTrue(TEXT("the controller takes Esc"), bTaken);
	TestFalse(TEXT("Esc with a screen open does not pause"), bPausedAfterTheFirst);
	TestFalse(TEXT("and does not ask for the pause screen"), bWantedAfterTheFirst);
	TestFalse(TEXT("and closes the screen"), bStillOpen);
	TestEqual(TEXT("the next Esc, with nothing open, pauses"), FString(PauseEscapeName(Second)), FString(TEXT("Paused")));
	TestTrue(TEXT("and the world is paused"), World->IsPaused());
	return true;
}

/**
 * The pause screen's Resume button resumes the game, through the same handler the button's click calls. CONTROL: a
 * screen with no controller to resume resumes nothing, and the game stays paused. Prints "RESUME BUTTON".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPauseResumeButtonTest,
	"Cataclysm.Pause.ThePauseScreensResumeButtonResumesTheGame",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmPauseResumeButtonTest::RunTest(const FString&)
{
	using namespace CataclysmPauseTest;

	const FPausableWorld Pausable;
	if (!TestTrue(TEXT("set-up: a world with the engine's game mode and the game's controller holding a player state"),
				  Pausable.IsUsable()))
	{
		return false;
	}
	UWorld* World = Pausable.World;
	ACataclysmPlayerController* Controller = Pausable.Controller;

	if (!TestTrue(TEXT("set-up: Esc paused the world"),
				  Controller->PressEscape() == ECataclysmEscape::Paused && World->IsPaused()))
	{
		return false;
	}

	UCataclysmPauseScreenWidget* Screen = NewObject<UCataclysmPauseScreenWidget>();
	if (!TestNotNull(TEXT("set-up: a pause screen"), Screen))
	{
		return false;
	}

	const bool bResumedWithNobody = Screen->PressResume();
	const bool bStillPaused = World->IsPaused();
	Screen->SetResumer(Controller);
	const bool bResumed = Screen->PressResume();
	AddInfo(FString::Printf(TEXT("RESUME BUTTON: with no controller it resumed %s (paused %s); with the controller %s, "
								 "paused %s, screen wanted %s; the words '%s', '%s', '%s'"),
							bResumedWithNobody ? TEXT("YES") : TEXT("no"), bStillPaused ? TEXT("yes") : TEXT("NO"),
							bResumed ? TEXT("yes") : TEXT("NO"), World->IsPaused() ? TEXT("YES") : TEXT("no"),
							Controller->IsPauseScreenWanted() ? TEXT("YES") : TEXT("no"),
							UCataclysmPauseScreenWidget::TitleText, UCataclysmPauseScreenWidget::ResumeText,
							UCataclysmPauseScreenWidget::HintText));

	TestFalse(TEXT("CONTROL: a screen with no controller resumes nothing"), bResumedWithNobody);
	TestTrue(TEXT("CONTROL: and the game stays paused"), bStillPaused);
	TestTrue(TEXT("Resume resumes the game"), bResumed);
	TestFalse(TEXT("the world runs again"), World->IsPaused());
	TestFalse(TEXT("and the pause screen is not wanted"), Controller->IsPauseScreenWanted());
	TestEqual(TEXT("the screen says Paused"), FString(UCataclysmPauseScreenWidget::TitleText), FString(TEXT("Paused")));
	TestEqual(TEXT("and its button says Resume"), FString(UCataclysmPauseScreenWidget::ResumeText),
			  FString(TEXT("Resume")));
	return true;
}

/**
 * Only a PRESS of Esc acts, and no Esc event goes on to Enhanced Input: a release and a repeat are taken and do
 * nothing, so holding Esc does not pause and resume over and over. Prints "ESC EVENTS".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPauseEscEventsTest,
	"Cataclysm.Pause.OnlyAPressOfEscActsAndNoEscIsPassedOn",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmPauseEscEventsTest::RunTest(const FString&)
{
	using namespace CataclysmPauseTest;

	const FPausableWorld Pausable;
	if (!TestTrue(TEXT("set-up: a world with the engine's game mode and the game's controller holding a player state"),
				  Pausable.IsUsable()))
	{
		return false;
	}
	UWorld* World = Pausable.World;
	ACataclysmPlayerController* Controller = Pausable.Controller;

	const bool bReleaseTaken = PressEsc(Controller, IE_Released);
	const bool bPausedByARelease = World->IsPaused();
	const bool bRepeatTaken = PressEsc(Controller, IE_Repeat);
	const bool bPausedByARepeat = World->IsPaused();
	const bool bPressTaken = PressEsc(Controller, IE_Pressed);
	const bool bPausedByAPress = World->IsPaused();
	const bool bHeldRepeatTaken = PressEsc(Controller, IE_Repeat);
	const bool bStillPausedAfterARepeat = World->IsPaused();
	AddInfo(FString::Printf(TEXT("ESC EVENTS: release taken %s paused %s; repeat taken %s paused %s; press taken %s "
								 "paused %s; a repeat while paused taken %s, still paused %s"),
							bReleaseTaken ? TEXT("yes") : TEXT("NO"), bPausedByARelease ? TEXT("YES") : TEXT("no"),
							bRepeatTaken ? TEXT("yes") : TEXT("NO"), bPausedByARepeat ? TEXT("YES") : TEXT("no"),
							bPressTaken ? TEXT("yes") : TEXT("NO"), bPausedByAPress ? TEXT("yes") : TEXT("NO"),
							bHeldRepeatTaken ? TEXT("yes") : TEXT("NO"), bStillPausedAfterARepeat ? TEXT("yes") : TEXT("NO")));

	TestTrue(TEXT("a release of Esc is taken"), bReleaseTaken);
	TestFalse(TEXT("and does not pause"), bPausedByARelease);
	TestTrue(TEXT("a repeat of Esc is taken"), bRepeatTaken);
	TestFalse(TEXT("and does not pause"), bPausedByARepeat);
	TestTrue(TEXT("CONTROL: a press is taken"), bPressTaken);
	TestTrue(TEXT("CONTROL: and pauses"), bPausedByAPress);
	TestTrue(TEXT("a repeat while paused is taken"), bHeldRepeatTaken);
	TestTrue(TEXT("and does not resume"), bStillPausedAfterARepeat);
	return true;
}

/**
 * A cooldown does not run down while the game is paused. A ten second cooldown on the Special key, the effect
 * `UCataclysmGameplayAbility::ApplyCooldownEffect` builds for every skill. One second running (CONTROL: nine left), one
 * second paused (still nine), one second running again (eight). Prints "PAUSED COOLDOWN".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPauseCooldownTest,
	"Cataclysm.Pause.WhilePausedACooldownDoesNotRunDown",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmPauseCooldownTest::RunTest(const FString&)
{
	using namespace CataclysmPauseTest;

	const FPausableWorld Pausable;
	if (!TestTrue(TEXT("set-up: a world with the engine's game mode and the game's controller holding a player state"),
				  Pausable.IsUsable()))
	{
		return false;
	}
	UWorld* World = Pausable.World;
	ACataclysmPlayerController* Controller = Pausable.Controller;

	const FPauseRig Waiting(World);
	const FGameplayTag Tag = UCataclysmSkillSlots::CooldownTag(ECataclysmAbilitySlot::Special);
	if (!TestTrue(TEXT("set-up: the Special key's cooldown tag"), Tag.IsValid()))
	{
		return false;
	}
	UCataclysmGameplayAbility::ApplyCooldownEffect(Waiting.AbilitySystem, Tag, 10.0f);
	const FGameplayEffectQuery Query = FGameplayEffectQuery::MakeQuery_MatchAnyOwningTags(FGameplayTagContainer(Tag));
	const auto Left = [&Waiting, &Query]()
	{
		float Longest = -1.0f;
		for (const float Remaining : Waiting.AbilitySystem->GetActiveEffectsTimeRemaining(Query))
		{
			Longest = FMath::Max(Longest, Remaining);
		}
		return Longest;
	};

	const float AtStart = Left();
	TickTheWorld(World, 1.0f);
	const float AfterRunning = Left();
	const bool bPaused = Controller->PauseTheGame();
	TickTheWorld(World, 1.0f);
	const float AfterPaused = Left();
	const bool bResumed = Controller->ResumeTheGame();
	TickTheWorld(World, 1.0f);
	const float AfterResumed = Left();
	AddInfo(FString::Printf(TEXT("PAUSED COOLDOWN: %.3f s left at the start, %.3f after a second running, %.3f after a "
								 "second paused (paused %s), %.3f after a second running again (resumed %s)"),
							AtStart, AfterRunning, AfterPaused, bPaused ? TEXT("yes") : TEXT("NO"), AfterResumed,
							bResumed ? TEXT("yes") : TEXT("NO")));

	if (!TestEqual(TEXT("set-up: a ten second cooldown"), AtStart, 10.0f, 0.01f)
		|| !TestTrue(TEXT("set-up: the game paused"), bPaused)
		|| !TestTrue(TEXT("set-up: and resumed"), bResumed))
	{
		return false;
	}
	TestEqual(TEXT("CONTROL: a second of a running game takes a second off it"), AfterRunning, 9.0f, 0.06f);
	TestEqual(TEXT("a second of a paused game takes nothing off it"), AfterPaused, AfterRunning, 0.001f);
	TestEqual(TEXT("and once the game runs again it runs down again"), AfterResumed, 8.0f, 0.06f);
	return true;
}

/**
 * A damage over time does not tick while the game is paused. A burn of 10 a tick for twenty seconds, which ticks once a
 * second whether or not its target moves (a bleed would not). Two and a half seconds running (CONTROL: health lost),
 * two and a half paused (nothing lost), two and a half running again (lost again). Prints "PAUSED BURN".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPauseBurnTest,
	"Cataclysm.Pause.WhilePausedADamageOverTimeDoesNotTick",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmPauseBurnTest::RunTest(const FString&)
{
	using namespace CataclysmPauseTest;

	const FPausableWorld Pausable;
	if (!TestTrue(TEXT("set-up: a world with the engine's game mode and the game's controller holding a player state"),
				  Pausable.IsUsable()))
	{
		return false;
	}
	UWorld* World = Pausable.World;
	ACataclysmPlayerController* Controller = Pausable.Controller;

	const FPauseRig Burner(World);
	const FPauseRig Burning(World);
	if (!TestTrue(TEXT("set-up: a burn of 10 a tick for twenty seconds lands"),
				  UCataclysmSkillEffects::ApplyDamageOverTime(Burner.Actor, Burning.Actor, 10.0f, 20.0f,
															  UCataclysmSkillEffects::BurnTag(),
															  /*bScalesWithInstigator=*/false)))
	{
		return false;
	}

	const float AtStart = Burning.Health();
	TickTheWorld(World, 2.5f);
	const float AfterRunning = Burning.Health();
	const bool bPaused = Controller->PauseTheGame();
	TickTheWorld(World, 2.5f);
	const float AfterPaused = Burning.Health();
	const bool bResumed = Controller->ResumeTheGame();
	TickTheWorld(World, 2.5f);
	const float AfterResumed = Burning.Health();
	AddInfo(FString::Printf(TEXT("PAUSED BURN: health %.2f at the start, %.2f after 2.5 s running, %.2f after 2.5 s paused "
								 "(paused %s), %.2f after 2.5 s running again (resumed %s)"),
							AtStart, AfterRunning, AfterPaused, bPaused ? TEXT("yes") : TEXT("NO"), AfterResumed,
							bResumed ? TEXT("yes") : TEXT("NO")));

	if (!TestTrue(TEXT("set-up: the game paused"), bPaused) || !TestTrue(TEXT("set-up: and resumed"), bResumed))
	{
		return false;
	}
	TestTrue(TEXT("CONTROL: a running game's burn takes health"), AfterRunning < AtStart);
	TestEqual(TEXT("a paused game's burn takes nothing"), AfterPaused, AfterRunning, 0.001f);
	TestTrue(TEXT("and once the game runs again the burn takes health again"), AfterResumed < AfterPaused);
	return true;
}

/**
 * The dungeon's beat does not advance while the game is paused. The beat is the clock every timed floor rule counts
 * by: each beat hands its rules the time it covered, and The Reaper comes when ten seconds of beats have passed on a
 * floor. A dungeon game mode in the world, ticked by the engine; a tenth of a second running (CONTROL: the beat's
 * count moves), a tenth paused (it does not), a tenth running again (it moves on). Under a quarter of a second in all,
 * so no beat fires and the rules, which want a floor, are not asked. Prints "PAUSED BEAT".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPauseBeatTest,
	"Cataclysm.Pause.WhilePausedTheDungeonsBeatDoesNotAdvance",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmPauseBeatTest::RunTest(const FString&)
{
	using namespace CataclysmPauseTest;

	const FPausableWorld Pausable;
	if (!TestTrue(TEXT("set-up: a world with the engine's game mode and the game's controller holding a player state"),
				  Pausable.IsUsable()))
	{
		return false;
	}
	UWorld* World = Pausable.World;
	ACataclysmPlayerController* Controller = Pausable.Controller;

	ACataclysmDungeonGameMode* Dungeon = World->SpawnActor<ACataclysmDungeonGameMode>();
	if (!TestNotNull(TEXT("set-up: a dungeon game mode in the world"), Dungeon))
	{
		return false;
	}

	const float AtStart = Dungeon->SecondsTowardTheNextBeat();
	TickTheWorld(World, 0.1f);
	const float AfterRunning = Dungeon->SecondsTowardTheNextBeat();
	const bool bPaused = Controller->PauseTheGame();
	TickTheWorld(World, 0.1f);
	const float AfterPaused = Dungeon->SecondsTowardTheNextBeat();
	const bool bResumed = Controller->ResumeTheGame();
	TickTheWorld(World, 0.1f);
	const float AfterResumed = Dungeon->SecondsTowardTheNextBeat();
	AddInfo(FString::Printf(TEXT("PAUSED BEAT: %.3f s toward the next beat at the start, %.3f after 0.1 s running, %.3f "
								 "after 0.1 s paused (paused %s), %.3f after 0.1 s running again (resumed %s)"),
							AtStart, AfterRunning, AfterPaused, bPaused ? TEXT("yes") : TEXT("NO"), AfterResumed,
							bResumed ? TEXT("yes") : TEXT("NO")));

	if (!TestTrue(TEXT("set-up: the game paused"), bPaused) || !TestTrue(TEXT("set-up: and resumed"), bResumed))
	{
		return false;
	}
	TestTrue(TEXT("CONTROL: a running game's beat moves"), AfterRunning > AtStart + 0.05f);
	TestEqual(TEXT("a paused game's beat does not move"), AfterPaused, AfterRunning, 0.0001f);
	TestTrue(TEXT("and once the game runs again it moves on"), AfterResumed > AfterPaused + 0.05f);
	return true;
}

/**
 * The player's frame does nothing to the world while the game is paused: a crafting material at the player's feet,
 * which every frame's sweep takes, is left lying by a paused frame and taken by the next one that runs (CONTROL). The
 * frame is called by hand, as the engine calls it, with the game paused and then not; no automation test has a frame of
 * its own. Prints "PAUSED FRAME".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPauseFrameTest,
	"Cataclysm.Pause.APausedFrameTakesNoMaterialAndAnUnpausedOneDoes",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmPauseFrameTest::RunTest(const FString&)
{
	using namespace CataclysmPauseTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("set-up: a test world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	const FPausePlayer Player(World);
	if (!TestTrue(TEXT("set-up: the game's controller possessing a player character"), Player.IsUsable()))
	{
		return false;
	}

	// A CRAFTING MATERIAL A METRE FROM THE PLAYER, well inside the sweep's reach.
	ACataclysmDroppedItem* Material = World->SpawnActor<ACataclysmDroppedItem>(
		Player.Character->GetActorLocation() + FVector(100.0f, 0.0f, 0.0f), FRotator::ZeroRotator);
	if (!TestNotNull(TEXT("set-up: a material to sweep"), Material))
	{
		return false;
	}
	Material->Material = FName(TEXT("IronOre"));
	Material->MaterialQuantity = 3;
	Material->MaterialTier = 2;
	Material->DisplayName = TEXT("Iron Ore");

	Player.Controller->PostProcessInput(PauseFrameSeconds, /*bGamePaused=*/true);
	const bool bLyingAfterAPausedFrame = IsValid(Material);
	Player.Controller->PostProcessInput(PauseFrameSeconds, /*bGamePaused=*/false);
	const bool bLyingAfterARunningFrame = IsValid(Material);
	AddInfo(FString::Printf(TEXT("PAUSED FRAME: the material lies after a paused frame %s, after a running frame %s"),
							bLyingAfterAPausedFrame ? TEXT("yes") : TEXT("NO"),
							bLyingAfterARunningFrame ? TEXT("YES") : TEXT("no")));

	TestTrue(TEXT("a paused frame takes no material"), bLyingAfterAPausedFrame);
	TestFalse(TEXT("CONTROL: a running frame takes it"), bLyingAfterARunningFrame);
	return true;
}

namespace CataclysmPauseTest
{
	/** The text on a pause screen button, found by its name; empty when the button or its label is missing. */
	FString PauseButtonText(const UCataclysmPauseScreenWidget* Screen, const FName Name)
	{
		const UButton* Button = Screen && Screen->WidgetTree ? Cast<UButton>(Screen->WidgetTree->FindWidget(Name)) : nullptr;
		const UTextBlock* Label = Button ? Cast<UTextBlock>(Button->GetContent()) : nullptr;
		return Label ? Label->GetText().ToString() : FString();
	}
}

/**
 * The pause screen has two buttons, Resume and, under it, Quit to Desktop, each with its words. Issue #2986, the owner,
 * 2026-11-28: "throw in a exit button into the esc screen ... so I can close the game without alt f4". The tree is built
 * as the screen builds it before it is drawn; a test has no Slate to draw it. Prints "PAUSE BUTTONS".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPauseTwoButtonsTest,
	"Cataclysm.Pause.ThePauseScreenHasResumeAndQuitToDesktop",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmPauseTwoButtonsTest::RunTest(const FString&)
{
	using namespace CataclysmPauseTest;

	UCataclysmPauseScreenWidget* Screen = NewObject<UCataclysmPauseScreenWidget>();
	if (!TestNotNull(TEXT("set-up: a pause screen"), Screen) || !TestTrue(TEXT("set-up: it initialises"), Screen->Initialize()))
	{
		return false;
	}
	Screen->BuildTreeIfNeeded();

	const FString Resume = PauseButtonText(Screen, UCataclysmPauseScreenWidget::ResumeButtonName);
	const FString Quit = PauseButtonText(Screen, UCataclysmPauseScreenWidget::QuitButtonName);
	const UWidget* ResumeButton = Screen->WidgetTree->FindWidget(UCataclysmPauseScreenWidget::ResumeButtonName);
	const UWidget* QuitButton = Screen->WidgetTree->FindWidget(UCataclysmPauseScreenWidget::QuitButtonName);
	const UPanelWidget* Column = ResumeButton ? ResumeButton->GetParent() : nullptr;
	const int32 ResumeAt = Column ? Column->GetChildIndex(ResumeButton) : -1;
	const int32 QuitAt = Column && QuitButton ? Column->GetChildIndex(QuitButton) : -1;
	AddInfo(FString::Printf(TEXT("PAUSE BUTTONS: '%s' at %d, '%s' at %d"), *Resume, ResumeAt, *Quit, QuitAt));

	TestEqual(TEXT("the first button says Resume"), Resume, FString(UCataclysmPauseScreenWidget::ResumeText));
	TestEqual(TEXT("the second says Quit to Desktop"), Quit, FString(TEXT("Quit to Desktop")));
	TestEqual(TEXT("which is the screen's own word for it"), Quit, FString(UCataclysmPauseScreenWidget::QuitText));
	TestTrue(TEXT("and it sits under Resume, in the same column"), ResumeAt >= 0 && QuitAt == ResumeAt + 1);
	return true;
}

/**
 * Quit to Desktop asks the engine to quit, and writes no save of its own: the save design keeps "what the last write
 * held" on a quit. A test cannot let the editor exit, so the quit goes through `QuitHookForTests`. With an 8 MB save
 * write running when Quit is pressed, the quit waits for it and is asked for with none running. CONTROL: with no write
 * running the quit is asked for at once. Issue #2986; the 2-second limit ruled by the coordinating session. Prints
 * "QUIT".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPauseQuitTest,
	"Cataclysm.Pause.QuitToDesktopWaitsForASaveWriteAndAsksTheEngineToQuit",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmPauseQuitTest::RunTest(const FString&)
{
	int32 Calls = 0;
	int32 RunningWhenAsked = -1;
	UCataclysmPauseScreenWidget::QuitHookForTests = [&Calls, &RunningWhenAsked](const int32 Running)
	{
		++Calls;
		RunningWhenAsked = Running;
	};
	ON_SCOPE_EXIT { UCataclysmPauseScreenWidget::QuitHookForTests = nullptr; };

	UCataclysmPauseScreenWidget* Screen = NewObject<UCataclysmPauseScreenWidget>();
	if (!TestNotNull(TEXT("set-up: a pause screen"), Screen))
	{
		return false;
	}

	// NOTHING RUNNING FIRST: anything another test left writing is let finish.
	const double SettleBy = FPlatformTime::Seconds() + 30.0;
	while (FCataclysmSaveStorage::NumWritesInFlight() > 0 && FPlatformTime::Seconds() < SettleBy)
	{
		FPlatformProcess::Sleep(0.01f);
	}
	if (!TestEqual(TEXT("set-up: no save write is running"), FCataclysmSaveStorage::NumWritesInFlight(), 0))
	{
		return false;
	}

	// CONTROL: NO WRITE RUNNING, so the quit is asked for at once.
	const double ControlStart = FPlatformTime::Seconds();
	const int32 ControlReturned = Screen->PressQuit();
	const double ControlSeconds = FPlatformTime::Seconds() - ControlStart;
	const int32 ControlCalls = Calls;
	const int32 ControlRunning = RunningWhenAsked;

	// A WRITE RUNNING: an 8 MB record handed to the save pipe just before the press.
	const FString Slot =
		FString::Printf(TEXT("Cataclysm_PauseQuitTest_%s"), *FGuid::NewGuid().ToString(EGuidFormats::Digits));
	UCataclysmSaveExampleRecord* Record = NewObject<UCataclysmSaveExampleRecord>();
	Record->SchemaVersion = UCataclysmSaveExampleRecord::SchemaVersionNow;
	Record->Label = FString::ChrN(8 * 1024 * 1024, TEXT('x'));
	FString Error;
	const bool bQueued =
		FCataclysmSaveStorage::WriteToSlotAsync(Record, Slot, UCataclysmSaveWriter::UserIndex, nullptr, Error);
	const int32 RunningBefore = FCataclysmSaveStorage::NumWritesInFlight();
	const double Start = FPlatformTime::Seconds();
	const int32 Returned = Screen->PressQuit();
	const double Waited = FPlatformTime::Seconds() - Start;
	const bool bSlotWritten = UGameplayStatics::DoesSaveGameExist(Slot, UCataclysmSaveWriter::UserIndex);
	ON_SCOPE_EXIT
	{
		const double GiveUpAt = FPlatformTime::Seconds() + 30.0;
		while (FCataclysmSaveStorage::HasAWriteInFlight(Slot) && FPlatformTime::Seconds() < GiveUpAt)
		{
			FPlatformProcess::Sleep(0.01f);
		}
		UGameplayStatics::DeleteGameInSlot(Slot, UCataclysmSaveWriter::UserIndex);
	};

	AddInfo(FString::Printf(TEXT("QUIT: with nothing running, asked %d time(s) after %.3f s with %d running (returned %d); "
								 "with an 8 MB write queued (%s) and %d running at the press, asked %d time(s) after "
								 "waiting %.3f s with %d running (returned %d); the slot written %s"),
							ControlCalls, ControlSeconds, ControlRunning, ControlReturned,
							bQueued ? TEXT("yes") : *Error, RunningBefore, Calls - ControlCalls, Waited,
							RunningWhenAsked, Returned, bSlotWritten ? TEXT("yes") : TEXT("NO")));

	TestEqual(TEXT("CONTROL: with no write running, Quit asks the engine to quit once"), ControlCalls, 1);
	TestEqual(TEXT("CONTROL: with none running"), ControlRunning, 0);
	TestTrue(TEXT("CONTROL: at once, well inside the limit"),
			 ControlSeconds < UCataclysmPauseScreenWidget::QuitWaitsForSavesSeconds / 2.0);
	if (!TestTrue(TEXT("set-up: the 8 MB write was queued"), bQueued))
	{
		return false;
	}
	TestEqual(TEXT("with a write running, Quit still asks the engine to quit once"), Calls - ControlCalls, 1);
	if (RunningBefore == 0)
	{
		CataclysmTestSkip::ReportSkippedHalf(*this, TEXT("the 8 MB write had finished before Quit was pressed, so the "
														 "wait for a running write was NOT exercised on this run."));
		return true;
	}
	TestEqual(TEXT("and asks only once the write has finished: none running"), RunningWhenAsked, 0);
	TestEqual(TEXT("and says so"), Returned, 0);
	TestTrue(TEXT("and the write it waited for landed"), bSlotWritten);
	return true;
}

// ---------------------------------------------------------------------------
// Issue #3204. The project owner, 2026-12-06: "any menu screen such as inventory/character screens should also pause
// the game when in a dungeon." `ACataclysmPlayerController::ApplyThePause` is the one place the game pauses or runs;
// the game calls it every frame, from `PlayerTick` or, on a paused frame, from `PostProcessInput`. A controller with no
// local player reaches neither, so these tests call it where the frame would; `Cataclysm.PauseEnds.`, at the end of this
// file, runs the frames. A test world cannot put a real screen in a viewport, so `SetAScreenOpenForTest` stands in for a
// menu screen, as it does for Esc above; which eleven screens count is `IsAFullScreenOpen`'s list, held by
// `tools/tests/test_menu_screens_pause_the_dungeon.py`.
// ---------------------------------------------------------------------------

namespace CataclysmPauseTest
{
	const TCHAR* PauseYesNo(const bool bValue) { return bValue ? TEXT("yes") : TEXT("no"); }

	/** A begun world whose game mode is the dungeon's, or a failed set-up named in the test's output. */
	bool MakeADungeon(FAutomationTestBase& Test, const FPausableWorld& Pausable)
	{
		return Test.TestTrue(TEXT("set-up: a world with the dungeon's game mode and the game's controller holding a "
								  "player state"),
							 Pausable.IsUsable() && Pausable.IsADungeon());
	}
}

/**
 * The rule, in all sixteen cases: the game is paused while the pause screen is up, while a resumed walk is held, or
 * while a menu screen is open in a dungeon, and runs otherwise. A MENU SCREEN OUTSIDE A DUNGEON, AND A DUNGEON WITH NO
 * MENU SCREEN, PAUSE NOTHING. Prints "PAUSE RULE".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPauseRuleTest,
	"Cataclysm.Pause.TheGameIsPausedWhileThePauseScreenTheHoldOrAMenuScreenInADungeonWantsIt",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmPauseRuleTest::RunTest(const FString&)
{
	using namespace CataclysmPauseTest;
	using Controller = ACataclysmPlayerController;

	FString Line;
	int32 Wrong = 0;
	for (int32 Case = 0; Case < 16; ++Case)
	{
		const bool bScreen = (Case & 1) != 0;
		const bool bHeld = (Case & 2) != 0;
		const bool bDungeon = (Case & 4) != 0;
		const bool bMenu = (Case & 8) != 0;
		const bool bExpected = bScreen || bHeld || (bDungeon && bMenu); // The ruled rule, written out here.
		const bool bWanted = Controller::PauseIsWanted(bScreen, bHeld, bDungeon, bMenu);
		Line += FString::Printf(TEXT(" %d%d%d%d=%s"), bScreen, bHeld, bDungeon, bMenu, bWanted ? TEXT("P") : TEXT("r"));
		if (bWanted != bExpected)
		{
			++Wrong;
			AddError(FString::Printf(TEXT("pause screen %s, held %s, in a dungeon %s, a menu screen open %s: paused %s, "
										  "and the rule says %s"),
									 PauseYesNo(bScreen), PauseYesNo(bHeld), PauseYesNo(bDungeon), PauseYesNo(bMenu), PauseYesNo(bWanted),
									 PauseYesNo(bExpected)));
		}
	}
	AddInfo(FString::Printf(TEXT("PAUSE RULE (pause screen, held, dungeon, menu = Paused or running):%s; %d wrong"),
							*Line, Wrong));

	TestFalse(TEXT("nothing wanting it, the game runs"), Controller::PauseIsWanted(false, false, false, false));
	TestFalse(TEXT("a menu screen outside a dungeon pauses nothing"), Controller::PauseIsWanted(false, false, false, true));
	TestFalse(TEXT("a dungeon with no menu screen open pauses nothing"),
			  Controller::PauseIsWanted(false, false, true, false));
	TestTrue(TEXT("a menu screen open in a dungeon pauses the game"), Controller::PauseIsWanted(false, false, true, true));
	TestTrue(TEXT("the pause screen alone pauses the game"), Controller::PauseIsWanted(true, false, false, false));
	TestTrue(TEXT("the resume hold alone pauses the game"), Controller::PauseIsWanted(false, true, false, false));
	return true;
}

/**
 * In a dungeon, a menu screen opened pauses the world with no pause screen, and closing it lets the world run. CONTROL:
 * the world ran before the screen opened. Prints "MENU PAUSES".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPauseMenuInADungeonTest,
	"Cataclysm.Pause.AMenuScreenInADungeonPausesTheGameAndClosingItLetsItRun",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmPauseMenuInADungeonTest::RunTest(const FString&)
{
	using namespace CataclysmPauseTest;

	const FPausableWorld Pausable(TheDungeonsGameMode);
	if (!MakeADungeon(*this, Pausable))
	{
		return false;
	}
	UWorld* World = Pausable.World;
	ACataclysmPlayerController* Controller = Pausable.Controller;

	const bool bRanBefore = !World->IsPaused();
	Controller->SetAScreenOpenForTest(true);
	Controller->ApplyThePause();
	const bool bPausedOpen = World->IsPaused();
	const bool bPauseScreenOpen = Controller->IsPauseScreenWanted();
	Controller->SetAScreenOpenForTest(false);
	Controller->ApplyThePause();
	const bool bPausedClosed = World->IsPaused();
	AddInfo(FString::Printf(TEXT("MENU PAUSES: ran before %s; a menu screen open: paused %s, pause screen %s; closed: "
								 "paused %s"),
							PauseYesNo(bRanBefore), PauseYesNo(bPausedOpen), PauseYesNo(bPauseScreenOpen), PauseYesNo(bPausedClosed)));

	TestTrue(TEXT("CONTROL: the world ran before the screen opened"), bRanBefore);
	TestTrue(TEXT("a menu screen open in a dungeon pauses the world"), bPausedOpen);
	TestFalse(TEXT("and puts up no pause screen"), bPauseScreenOpen);
	TestFalse(TEXT("closing it lets the world run"), bPausedClosed);
	return true;
}

/**
 * Outside a dungeon a menu screen pauses nothing: the empire does not run in real time (`docs/DECISIONS.md`,
 * 2026-11-24), and the owner's words were "when in a dungeon". CONTROL: the same world can be paused, by the pause
 * screen. Prints "MENU OUTSIDE".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPauseMenuOutsideTest,
	"Cataclysm.Pause.AMenuScreenOutsideADungeonPausesNothing",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmPauseMenuOutsideTest::RunTest(const FString&)
{
	using namespace CataclysmPauseTest;

	const FPausableWorld Pausable;
	if (!TestTrue(TEXT("set-up: a world with the engine's game mode and the game's controller holding a player state"),
				  Pausable.IsUsable()))
	{
		return false;
	}
	UWorld* World = Pausable.World;
	ACataclysmPlayerController* Controller = Pausable.Controller;

	const bool bADungeon = Pausable.IsADungeon();
	Controller->SetAScreenOpenForTest(true);
	Controller->ApplyThePause();
	const bool bPausedByTheMenu = World->IsPaused();
	const bool bPausedByThePauseScreen = Controller->PauseTheGame() && World->IsPaused();
	AddInfo(FString::Printf(TEXT("MENU OUTSIDE: a dungeon %s; a menu screen open: paused %s; the pause screen then: "
								 "paused %s"),
							PauseYesNo(bADungeon), PauseYesNo(bPausedByTheMenu), PauseYesNo(bPausedByThePauseScreen)));

	TestFalse(TEXT("set-up: the world is not a dungeon"), bADungeon);
	TestFalse(TEXT("a menu screen open outside a dungeon pauses nothing"), bPausedByTheMenu);
	TestTrue(TEXT("CONTROL: the same world is paused by the pause screen"), bPausedByThePauseScreen);
	return true;
}

/**
 * In a dungeon, Esc with a menu screen holding the pause CLOSES THE SCREEN and the game runs. Esc reads whether the
 * pause screen is up, not whether the world is paused; read the other way, this Esc would "resume" a game the screen
 * still holds, and the screen would stay open over a paused game. Prints "ESC IN A DUNGEON".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPauseEscInADungeonTest,
	"Cataclysm.Pause.EscWithAMenuScreenOpenInADungeonClosesItAndTheGameRuns",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmPauseEscInADungeonTest::RunTest(const FString&)
{
	using namespace CataclysmPauseTest;

	const FPausableWorld Pausable(TheDungeonsGameMode);
	if (!MakeADungeon(*this, Pausable))
	{
		return false;
	}
	UWorld* World = Pausable.World;
	ACataclysmPlayerController* Controller = Pausable.Controller;

	Controller->SetAScreenOpenForTest(true);
	Controller->ApplyThePause();
	if (!TestTrue(TEXT("set-up: the menu screen paused the world"), World->IsPaused()))
	{
		return false;
	}

	const ECataclysmEscape Did = Controller->PressEscape();
	AddInfo(FString::Printf(TEXT("ESC IN A DUNGEON: Esc %s; a screen still open %s, paused %s, pause screen %s"),
							PauseEscapeName(Did), PauseYesNo(Controller->HasAScreenEscCloses()), PauseYesNo(World->IsPaused()),
							PauseYesNo(Controller->IsPauseScreenWanted())));

	TestEqual(TEXT("Esc closes the screen"), FString(PauseEscapeName(Did)), FString(TEXT("ClosedScreens")));
	TestFalse(TEXT("and nothing is left open"), Controller->HasAScreenEscCloses());
	TestFalse(TEXT("and the world runs"), World->IsPaused());
	TestFalse(TEXT("and no pause screen is up"), Controller->IsPauseScreenWanted());
	return true;
}

/**
 * Two things holding the pause, and one let go: the pause screen put up over a menu screen in a dungeon (the
 * `Cataclysm.PauseGame` command does that). Esc takes the pause screen down and the game STAYS PAUSED under the menu
 * screen; the next Esc closes the screen and the game runs. Prints "TWO HOLDS".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPauseTwoHoldsTest,
	"Cataclysm.Pause.ResumingThePauseScreenOverAMenuScreenKeepsTheGamePausedUntilTheScreenCloses",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmPauseTwoHoldsTest::RunTest(const FString&)
{
	using namespace CataclysmPauseTest;

	const FPausableWorld Pausable(TheDungeonsGameMode);
	if (!MakeADungeon(*this, Pausable))
	{
		return false;
	}
	UWorld* World = Pausable.World;
	ACataclysmPlayerController* Controller = Pausable.Controller;

	Controller->SetAScreenOpenForTest(true);
	Controller->ApplyThePause();
	if (!TestTrue(TEXT("set-up: the pause screen went up over the menu screen"),
				  Controller->PauseTheGame() && Controller->IsPauseScreenWanted() && World->IsPaused()))
	{
		return false;
	}

	const ECataclysmEscape First = Controller->PressEscape();
	const bool bPausedAfterFirst = World->IsPaused();
	const bool bPauseScreenAfterFirst = Controller->IsPauseScreenWanted();
	const bool bOpenAfterFirst = Controller->HasAScreenEscCloses();
	const ECataclysmEscape Second = Controller->PressEscape();
	AddInfo(FString::Printf(TEXT("TWO HOLDS: first Esc %s (paused %s, pause screen %s, menu screen open %s); second Esc "
								 "%s (paused %s, menu screen open %s)"),
							PauseEscapeName(First), PauseYesNo(bPausedAfterFirst), PauseYesNo(bPauseScreenAfterFirst),
							PauseYesNo(bOpenAfterFirst), PauseEscapeName(Second), PauseYesNo(World->IsPaused()),
							PauseYesNo(Controller->HasAScreenEscCloses())));

	TestEqual(TEXT("the first Esc takes the pause screen down"), FString(PauseEscapeName(First)),
			  FString(TEXT("Resumed")));
	TestFalse(TEXT("so the pause screen is no longer up"), bPauseScreenAfterFirst);
	TestTrue(TEXT("and the menu screen is still open"), bOpenAfterFirst);
	TestTrue(TEXT("and the game stays paused under it"), bPausedAfterFirst);
	TestEqual(TEXT("the second Esc closes the menu screen"), FString(PauseEscapeName(Second)),
			  FString(TEXT("ClosedScreens")));
	TestFalse(TEXT("and the game runs"), World->IsPaused());
	return true;
}

/**
 * A resumed walk's hold ended by the first press while a menu screen is open in a dungeon: the game STAYS PAUSED, for
 * the screen, and runs once the screen closes. CONTROL: the hold paused the world. Prints "HOLD UNDER A MENU".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPauseHoldUnderAMenuTest,
	"Cataclysm.Pause.TheResumeHoldEndingUnderAMenuScreenInADungeonKeepsTheGamePaused",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmPauseHoldUnderAMenuTest::RunTest(const FString&)
{
	using namespace CataclysmPauseTest;

	const FPausableWorld Pausable(TheDungeonsGameMode);
	if (!MakeADungeon(*this, Pausable))
	{
		return false;
	}
	UWorld* World = Pausable.World;
	ACataclysmPlayerController* Controller = Pausable.Controller;

	const bool bHeldPaused = Controller->HoldUntilFirstInput() && World->IsPaused();
	Controller->SetAScreenOpenForTest(true);
	const bool bRanAtRelease = Controller->ReleaseTheHold();
	const bool bPausedAfterRelease = World->IsPaused();
	const bool bStillHeld = Controller->IsHeldUntilFirstInput();
	Controller->SetAScreenOpenForTest(false);
	Controller->ApplyThePause();
	AddInfo(FString::Printf(TEXT("HOLD UNDER A MENU: the hold paused %s; released under a menu screen: ran %s, paused %s, "
								 "still held %s; the screen closed: paused %s"),
							PauseYesNo(bHeldPaused), PauseYesNo(bRanAtRelease), PauseYesNo(bPausedAfterRelease), PauseYesNo(bStillHeld),
							PauseYesNo(World->IsPaused())));

	TestTrue(TEXT("CONTROL: the hold paused the world"), bHeldPaused);
	TestFalse(TEXT("the hold ended under a menu screen does not let the game run"), bRanAtRelease);
	TestTrue(TEXT("the game stays paused"), bPausedAfterRelease);
	TestFalse(TEXT("and the hold is over"), bStillHeld);
	TestFalse(TEXT("closing the screen lets the game run"), World->IsPaused());
	return true;
}

/**
 * The typed pause commands do what Esc does with nothing open, also while a menu screen holds the pause in a dungeon.
 * The engine's `pause` (`ACataclysmPlayerController::Pause`, called here as the console's exec would) and
 * `Cataclysm.PauseGame` each PUT THE PAUSE SCREEN UP over the screen, and each takes it down again with the game still
 * paused for the screen. Read the old way -- from whether the world is paused -- each would have tried to resume.
 * Prints "TYPED PAUSE".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPauseTypedCommandsTest,
	"Cataclysm.Pause.TheTypedPauseCommandsPutThePauseScreenUpOverAMenuScreen",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmPauseTypedCommandsTest::RunTest(const FString&)
{
	using namespace CataclysmPauseTest;

	const FPausableWorld Pausable(TheDungeonsGameMode);
	if (!MakeADungeon(*this, Pausable))
	{
		return false;
	}
	UWorld* World = Pausable.World;
	ACataclysmPlayerController* Controller = Pausable.Controller;

	Controller->SetAScreenOpenForTest(true);
	Controller->ApplyThePause();
	if (!TestTrue(TEXT("set-up: the menu screen paused the world, with no pause screen"),
				  World->IsPaused() && !Controller->IsPauseScreenWanted()))
	{
		return false;
	}

	Controller->Pause();
	const bool bEngineUp = Controller->IsPauseScreenWanted() && World->IsPaused();
	Controller->Pause();
	const bool bEngineDownStillPaused = !Controller->IsPauseScreenWanted() && World->IsPaused();

	FStringOutputDevice Output;
	IConsoleManager::Get().ProcessUserConsoleInput(TEXT("Cataclysm.PauseGame"), Output, World);
	const bool bCommandUp = Controller->IsPauseScreenWanted() && World->IsPaused();
	IConsoleManager::Get().ProcessUserConsoleInput(TEXT("Cataclysm.PauseGame"), Output, World);
	const bool bCommandDownStillPaused = !Controller->IsPauseScreenWanted() && World->IsPaused();
	AddInfo(FString::Printf(TEXT("TYPED PAUSE: pause up %s, down still paused %s; Cataclysm.PauseGame up %s, down still "
								 "paused %s; the command said: %s"),
							PauseYesNo(bEngineUp), PauseYesNo(bEngineDownStillPaused), PauseYesNo(bCommandUp),
							PauseYesNo(bCommandDownStillPaused), *Output.Replace(TEXT("\n"), TEXT(" | "))));

	TestTrue(TEXT("the engine's pause puts the pause screen up over the menu screen"), bEngineUp);
	TestTrue(TEXT("and a second one takes it down, the game still paused for the screen"), bEngineDownStillPaused);
	TestTrue(TEXT("Cataclysm.PauseGame puts the pause screen up over the menu screen"), bCommandUp);
	TestTrue(TEXT("and a second one takes it down, the game still paused for the screen"), bCommandDownStillPaused);
	return true;
}

// ---------------------------------------------------------------------------
// THE INVENTORY TAKES CLICKS WHILE A MENU SCREEN PAUSES THE DUNGEON. The owner, 2026-12-13, on the packaged build at
// 447ae1bc7: the inventory window ignored every mouse click, even on a new character, so nothing could be picked up or
// worn, while the passive tree and the character screen took clicks. `ACataclysmPlayerController::
// TakesAPausedScreenInput` gives the cause and the repair.
//
// THE PRESS ARRIVES AS A REAL ONE DOES, THROUGH ENHANCED INPUT. Every other test in the project presses a key on a
// controller with no local player, so no mapping context is added and no input action can fire. These give the
// controller a local player from the world's game instance (`UGameInstance::CreateLocalPlayer`), which runs
// `SetupInputComponent` with the Enhanced Input subsystem present, so the game's own mapping context maps the mouse
// buttons to the game's own actions. Each press goes into `InputKey`, as the game viewport delivers it, and the
// controller's own tick (`Frame`, a pause tick while paused) then evaluates the actions, as a frame of play does. The counters
// (`MoveToCursorStartsSeen` and the rest) say which handler the press reached.
//
// EACH TEST CARRIES ITS OWN CONTROL: the same press with the game running reaches `Input_MoveToCursorStarted`. Without
// that, a press that reached nothing while paused could be a harness that carries no press at all.
//
// WHAT THESE CANNOT SEE. The cursor over a cell: a test world has no viewport, so `SetCursorOverInterfaceForTest`
// stands in for `CursorIsOverPanel`, and the press itself finds no cell (`InventoryPressTarget` reads no mouse). The
// third test wears an item through the press's own seam, `RightPressOnCarriedCell` (issue #2982), with the game paused.
// The owner's click in the packaged game is the test of the rest.
// ---------------------------------------------------------------------------

namespace CataclysmPauseTest
{
	/** A local player given to the pausable world's controller, removed again before the world goes. */
	struct FLocalInput
	{
		explicit FLocalInput(const FPausableWorld& Pausable)
		{
			Instance = Pausable.World ? Pausable.World->GetGameInstance() : nullptr;
			if (!Instance || !Pausable.Controller)
			{
				Why = TEXT("no game instance or no controller");
				return;
			}
			// NOT `UGameInstance::CreateLocalPlayer`, which raises an engine ensure (`IsDedicatedServerInstance()`,
			// GameInstance.cpp line 856) in a world with no game viewport, and so failed whichever of these tests made
			// the first local player of a run. Measured in this branch's first window, 2026-12-13.
			const TSubclassOf<ULocalPlayer> LocalClass =
				GEngine && GEngine->LocalPlayerClass ? GEngine->LocalPlayerClass : TSubclassOf<ULocalPlayer>(ULocalPlayer::StaticClass());
			Local = NewObject<ULocalPlayer>(GEngine, LocalClass);
			if (!Local || Instance->AddLocalPlayer(Local, FPlatformUserId::CreateFromInternalId(0)) == INDEX_NONE)
			{
				Why = TEXT("AddLocalPlayer did not add the local player");
				Local = nullptr;
				return;
			}
			// `SetPlayer` runs `InitInputSystem`, which makes the player input and calls `SetupInputComponent`.
			Pausable.Controller->SetPlayer(Local);
			Subsystem = Local->GetSubsystem<UEnhancedInputLocalPlayerSubsystem>();
			if (Subsystem)
			{
				// THE GAME'S OWN MAPPING CONTEXT, `DefaultMappingContext` in `game/Config/DefaultGame.ini`. Added here only
				// if `SetupInputComponent` did not add it: a controller spawned with no local player sets up its input
				// then, when there was no subsystem to add it to.
				UInputMappingContext* Context = LoadObject<UInputMappingContext>(
					nullptr, TEXT("/Game/Input/IMC_KeyboardMovement.IMC_KeyboardMovement"));
				bContextAddedBySetup = Context && Subsystem->HasMappingContext(Context);
				FModifyContextOptions Now;
				Now.bForceImmediately = true; // At once, so it is in force before the first press.
				if (Context && !bContextAddedBySetup)
				{
					Subsystem->AddMappingContext(Context, /*Priority=*/0, Now);
				}
				bMapped = Context && Subsystem->HasMappingContext(Context);
				Subsystem->RequestRebuildControlMappings(Now);
			}
			bEnhancedPlayerInput = Cast<UEnhancedPlayerInput>(Pausable.Controller->PlayerInput) != nullptr;
		}

		~FLocalInput()
		{
			if (Instance && Local)
			{
				Instance->RemoveLocalPlayer(Local);
			}
		}

		FLocalInput(const FLocalInput&) = delete;
		FLocalInput& operator=(const FLocalInput&) = delete;

		bool IsUsable() const { return Local && Subsystem && bEnhancedPlayerInput && bMapped; }

		FString Describe() const
		{
			return FString::Printf(TEXT("local player %s, Enhanced Input subsystem %s, Enhanced player input %s, the "
										"game's mapping context in force %s (added by SetupInputComponent %s)%s%s"),
								   PauseYesNo(Local != nullptr), PauseYesNo(Subsystem != nullptr),
								   PauseYesNo(bEnhancedPlayerInput), PauseYesNo(bMapped), PauseYesNo(bContextAddedBySetup),
								   Why.IsEmpty() ? TEXT("") : TEXT("; "), *Why);
		}

		UGameInstance* Instance = nullptr;
		ULocalPlayer* Local = nullptr;
		UEnhancedInputLocalPlayerSubsystem* Subsystem = nullptr;
		bool bEnhancedPlayerInput = false;
		bool bMapped = false;
		bool bContextAddedBySetup = false;
		FString Why;
	};

	/**
	 * One frame of the controller as the engine ticks it: its own tick, with the pause-tick type while the world is
	 * paused. NOT `PlayerTick` with a nonzero time, which tells Enhanced Input the game is running: this branch's
	 * second window, 2026-12-13, advanced with it, and with the repair broken the paused presses still fired both
	 * actions. On a pause tick the engine reads input with the game paused; `PausedInputFramesSeen` shows it did.
	 */
	void Frame(ACataclysmPlayerController* Controller)
	{
		const UWorld* World = Controller->GetWorld();
		const ELevelTick TickType = World && World->IsPaused() ? LEVELTICK_PauseTick : LEVELTICK_All;
		Controller->TickActor(PauseFrameSeconds, TickType, Controller->PrimaryActorTick);
	}

	/** One click of `Key` as play delivers it: pressed, a frame, released, a frame. */
	void Click(ACataclysmPlayerController* Controller, const FKey& Key)
	{
		Controller->InputKey(FInputKeyEventArgs::CreateSimulated(Key, IE_Pressed, 1.0f));
		Frame(Controller);
		Controller->InputKey(FInputKeyEventArgs::CreateSimulated(Key, IE_Released, 0.0f));
		Frame(Controller);
	}

	/** The four counters, for a message. */
	FString PressesSeen(const ACataclysmPlayerController* Controller)
	{
		return FString::Printf(TEXT("move-to-cursor starts %d, ability presses %d, inventory left %d, inventory right %d, "
									"paused input frames %d"),
							   Controller->MoveToCursorStartsSeen(), Controller->AbilityPressesSeen(),
							   Controller->InventoryLeftPressesSeen(), Controller->InventoryRightPressesSeen(),
							   Controller->PausedInputFramesSeen());
	}
}

/**
 * THE OWNER'S FAULT AND ITS REPAIR. In a dungeon, with the inventory open and so the game paused, a left click and a
 * right click on the inventory each reach the inventory once, and Enhanced Input fires neither action while paused.
 * CONTROL: with the game running and no screen open, the same left click reaches `Input_MoveToCursorStarted` and the
 * right click reaches `Input_AbilitySlotPressed`, so the harness carries a press. Prints "INVENTORY WHILE PAUSED".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPauseInventoryPressTest,
	"Cataclysm.Pause.AnInventoryClickReachesTheInventoryWhileAMenuScreenPausesTheDungeon",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmPauseInventoryPressTest::RunTest(const FString&)
{
	using namespace CataclysmPauseTest;

	const FPausableWorld Pausable(TheDungeonsGameMode);
	if (!MakeADungeon(*this, Pausable))
	{
		return false;
	}
	const FLocalInput Input(Pausable);
	AddInfo(FString::Printf(TEXT("INPUT HARNESS: %s"), *Input.Describe()));
	if (!TestTrue(TEXT("set-up: the controller has a local player with the Enhanced Input subsystem"), Input.IsUsable()))
	{
		return false;
	}
	UWorld* World = Pausable.World;
	ACataclysmPlayerController* Controller = Pausable.Controller;

	// CONTROL: THE GAME RUNNING, NO SCREEN OPEN.
	const bool bRanAtFirst = !World->IsPaused();
	Click(Controller, EKeys::LeftMouseButton);
	Click(Controller, EKeys::RightMouseButton);
	const int32 StartsRunning = Controller->MoveToCursorStartsSeen();
	const int32 AbilityRunning = Controller->AbilityPressesSeen();
	const int32 PausedFramesRunning = Controller->PausedInputFramesSeen();
	const FString Running = PressesSeen(Controller);

	// THE INVENTORY OPEN, SO THE DUNGEON PAUSES, AND THE CURSOR ON IT.
	Controller->SetInventoryOpenForTest(true);
	Controller->SetCursorOverInterfaceForTest(true);
	Controller->ApplyThePause();
	const bool bPausedOpen = World->IsPaused();
	Click(Controller, EKeys::LeftMouseButton);
	Click(Controller, EKeys::RightMouseButton);
	const bool bStillPaused = World->IsPaused();
	const FString Paused = PressesSeen(Controller);

	AddInfo(FString::Printf(TEXT("INVENTORY WHILE PAUSED: running (%s): %s; inventory open, paused %s: %s; paused after "
								 "the clicks %s"),
							PauseYesNo(bRanAtFirst), *Running, PauseYesNo(bPausedOpen), *Paused, PauseYesNo(bStillPaused)));

	TestTrue(TEXT("CONTROL: the game ran with no screen open"), bRanAtFirst);
	TestEqual(TEXT("CONTROL: a running left click reaches the move-to-cursor action once"), StartsRunning, 1);
	TestTrue(TEXT("CONTROL: a running right click reaches the ability action"), AbilityRunning >= 1);
	TestEqual(TEXT("CONTROL: the running frames were not paused input frames"), PausedFramesRunning, 0);
	TestTrue(TEXT("set-up: the paused frames were paused input frames"),
			 Controller->PausedInputFramesSeen() > PausedFramesRunning);
	TestTrue(TEXT("set-up: the inventory open in a dungeon pauses the game"), bPausedOpen);
	TestEqual(TEXT("**a paused left click on the inventory reaches it once**"), Controller->InventoryLeftPressesSeen(), 1);
	TestEqual(TEXT("**a paused right click on the inventory reaches it once**"), Controller->InventoryRightPressesSeen(), 1);
	TestEqual(TEXT("Enhanced Input fired no move-to-cursor while paused"), Controller->MoveToCursorStartsSeen(),
			  StartsRunning);
	TestEqual(TEXT("and no ability press while paused"), Controller->AbilityPressesSeen(), AbilityRunning);
	TestTrue(TEXT("and the clicks left the game paused"), bStillPaused);
	return true;
}

/**
 * A CLICK OFF THE INVENTORY WHILE IT PAUSES THE DUNGEON DOES NOTHING: no move order, no attack, no ability, and no
 * inventory press. CONTROL: the same left click with the game running reaches the move-to-cursor action. Prints
 * "PAUSED CLICK OFF THE SCREEN".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPauseClickOffTheScreenTest,
	"Cataclysm.Pause.AClickOffTheInventoryWhileItPausesTheDungeonDoesNothing",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmPauseClickOffTheScreenTest::RunTest(const FString&)
{
	using namespace CataclysmPauseTest;

	const FPausableWorld Pausable(TheDungeonsGameMode);
	if (!MakeADungeon(*this, Pausable))
	{
		return false;
	}
	const FLocalInput Input(Pausable);
	AddInfo(FString::Printf(TEXT("INPUT HARNESS: %s"), *Input.Describe()));
	if (!TestTrue(TEXT("set-up: the controller has a local player with the Enhanced Input subsystem"), Input.IsUsable()))
	{
		return false;
	}
	ACataclysmPlayerController* Controller = Pausable.Controller;

	Click(Controller, EKeys::LeftMouseButton);
	const FString Running = PressesSeen(Controller);
	const int32 StartsRunning = Controller->MoveToCursorStartsSeen();
	const int32 PausedFramesRunning = Controller->PausedInputFramesSeen();

	Controller->SetInventoryOpenForTest(true); // The cursor is not over it: `SetCursorOverInterfaceForTest` is not set.
	Controller->ApplyThePause();
	const bool bPausedOpen = Pausable.World->IsPaused();
	Click(Controller, EKeys::LeftMouseButton);
	Click(Controller, EKeys::RightMouseButton);
	const FString Paused = PressesSeen(Controller);

	AddInfo(FString::Printf(TEXT("PAUSED CLICK OFF THE SCREEN: running: %s; inventory open, paused %s, cursor off it: %s"),
							*Running, PauseYesNo(bPausedOpen), *Paused));

	TestEqual(TEXT("CONTROL: a running left click reaches the move-to-cursor action once"), StartsRunning, 1);
	TestEqual(TEXT("CONTROL: the running frames were not paused input frames"), PausedFramesRunning, 0);
	TestTrue(TEXT("set-up: the inventory open in a dungeon pauses the game"), bPausedOpen);
	TestTrue(TEXT("set-up: the paused frames were paused input frames"),
			 Controller->PausedInputFramesSeen() > PausedFramesRunning);
	TestEqual(TEXT("**a paused click off the inventory gives no move order**"), Controller->MoveToCursorStartsSeen(),
			  StartsRunning);
	TestEqual(TEXT("**and no ability press**"), Controller->AbilityPressesSeen(), 0);
	TestEqual(TEXT("**and no left inventory press**"), Controller->InventoryLeftPressesSeen(), 0);
	TestEqual(TEXT("**and no right inventory press**"), Controller->InventoryRightPressesSeen(), 0);
	return true;
}

/**
 * A RIGHT PRESS ON A BAG CELL WEARS ITS ITEM WITH THE DUNGEON PAUSED, through the press's own seam
 * (`RightPressOnCarriedCell`, issue #2982), on the game's controller possessing a player who begins with the Greataxe.
 * Wearing reads no clock, so the pause must not stop it. Prints "WORN WHILE PAUSED".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPauseWearWhilePausedTest,
	"Cataclysm.Pause.ARightPressOnABagCellWearsItsItemWhileTheInventoryPausesTheDungeon",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmPauseWearWhilePausedTest::RunTest(const FString&)
{
	using namespace CataclysmPauseTest;

	const FPausableWorld Pausable(TheDungeonsGameMode);
	if (!MakeADungeon(*this, Pausable))
	{
		return false;
	}
	UWorld* World = Pausable.World;
	ACataclysmPlayerController* Controller = Pausable.Controller;
	if (!Cast<ACataclysmPlayerState>(Controller->PlayerState))
	{
		Controller->SetPlayerState(World->SpawnActor<ACataclysmPlayerState>());
	}
	ACataclysmPlayerCharacter* Character = World->SpawnActor<ACataclysmPlayerCharacter>(FVector::ZeroVector,
																						 FRotator::ZeroRotator);
	if (!TestNotNull(TEXT("set-up: a player character"), Character))
	{
		return false;
	}
	Controller->Possess(Character);
	UCataclysmInventoryComponent* Bag = Character->GetInventory();
	UCataclysmEquipmentComponent* Equipment = Character->GetEquipment();
	if (!TestTrue(TEXT("set-up: the game's controller possesses it, with its bag and equipment"),
				  Controller->GetPawn() == Character && Bag && Equipment))
	{
		return false;
	}

	FCataclysmItem Axe;
	Axe.Base = FName(TEXT("Weapon_Axe"));
	Axe.GearLevel = 0;
	Axe.DamageTypes = {FName(TEXT("Demonic"))};
	const int32 Cell = Bag->AddItem(Axe);

	Controller->SetInventoryOpenForTest(true);
	Controller->ApplyThePause();
	const bool bPaused = World->IsPaused();
	const ECataclysmWearResult Result = Controller->RightPressOnCarriedCell(Character, Cell);
	const FCataclysmItem* Worn = Equipment->EquippedAt(ECataclysmGearSlot::Weapon1);

	AddInfo(FString::Printf(TEXT("WORN WHILE PAUSED: paused %s; the axe in cell %d; the press: %s; first weapon now %s"),
							PauseYesNo(bPaused), Cell, *UCataclysmWearing::Explain(Result),
							Worn ? *Worn->Base.ToString() : TEXT("(none)")));

	TestTrue(TEXT("set-up: the axe went into the bag"), Cell != INDEX_NONE);
	TestTrue(TEXT("set-up: the inventory open in a dungeon pauses the game"), bPaused);
	TestTrue(TEXT("**the press wears the axe while paused**"),
			 Result == ECataclysmWearResult::Worn || Result == ECataclysmWearResult::Swapped);
	TestTrue(TEXT("**and the axe is the first weapon**"), Worn && Worn->Base == FName(TEXT("Weapon_Axe")));
	return true;
}

// ---------------------------------------------------------------------------
// A SCREEN'S OWN KEY, AND A CLICK ON A SKILL BOX, WHILE A MENU SCREEN PAUSES THE DUNGEON. The follow-up audit of
// 2026-12-13: after the inventory's clicks were repaired, the keys that open and close the six screens (I, C, P, K, L,
// M) and a left press on a skill box on the heads-up bar were the remaining inputs a paused screen needs that reached
// the game only through Enhanced Input, so none of them acted while a screen held the pause.
// `ACataclysmPlayerController::TakesAPausedScreenInput` gives the repair.
//
// THE SAME HARNESS AS THE INVENTORY'S: a local player, the game's own mapping context, and the controller's own tick,
// a pause tick while paused. `SetScreenTogglesOnlyCountedForTest` makes each toggle count its call and do nothing else,
// because a test world has no viewport to show a screen in; the count says which toggle a key reached, and how often.
// The keys are the keyboard scheme's, `game/Config/DefaultGame.ini`'s `DefaultMappingContext`, which is what
// `tools/generate_input_assets.py` writes for it.
// ---------------------------------------------------------------------------

namespace CataclysmPauseTest
{
	/** One press and release of `Key`, with a frame after each, as `Click` does for a mouse button. */
	void PressKey(ACataclysmPlayerController* Controller, const FKey& Key) { Click(Controller, Key); }

	/**
	 * The whole of one screen key's test. CONTROL: the key with the game running reaches its toggle once, through
	 * Enhanced Input. Then a screen open, the dungeon paused, and the same key reaches the same toggle once more and
	 * nothing else, with the frames paused input frames. Prints "SCREEN KEY WHILE PAUSED".
	 */
	bool AScreenKeyReachesItsToggleWhilePaused(FAutomationTestBase& Test, const FName& Action, const FKey& Key)
	{
		const FPausableWorld Pausable(TheDungeonsGameMode);
		if (!MakeADungeon(Test, Pausable))
		{
			return false;
		}
		const FLocalInput Input(Pausable);
		Test.AddInfo(FString::Printf(TEXT("INPUT HARNESS: %s"), *Input.Describe()));
		if (!Test.TestTrue(TEXT("set-up: the controller has a local player with the Enhanced Input subsystem"),
						   Input.IsUsable()))
		{
			return false;
		}
		UWorld* World = Pausable.World;
		ACataclysmPlayerController* Controller = Pausable.Controller;
		Controller->SetScreenTogglesOnlyCountedForTest(true);

		const bool bRanAtFirst = !World->IsPaused();
		PressKey(Controller, Key);
		const int32 Running = Controller->ScreenTogglesSeen(Action);
		const int32 PausedFramesRunning = Controller->PausedInputFramesSeen();

		Controller->SetAScreenOpenForTest(true);
		Controller->ApplyThePause();
		const bool bPausedOpen = World->IsPaused();
		PressKey(Controller, Key);
		const int32 AfterThePausedPress = Controller->ScreenTogglesSeen(Action);
		const int32 PausedFrames = Controller->PausedInputFramesSeen() - PausedFramesRunning;

		Test.AddInfo(FString::Printf(TEXT("SCREEN KEY WHILE PAUSED: %s on %s: running (%s) %d; screen open, paused %s: %d; "
										  "paused input frames %d"),
									 *Key.ToString(), *Action.ToString(), PauseYesNo(bRanAtFirst), Running,
									 PauseYesNo(bPausedOpen), AfterThePausedPress, PausedFrames));

		Test.TestTrue(TEXT("CONTROL: the game ran with no screen open"), bRanAtFirst);
		Test.TestEqual(TEXT("CONTROL: the key with the game running reaches its toggle once"), Running, 1);
		Test.TestEqual(TEXT("CONTROL: the running frames were not paused input frames"), PausedFramesRunning, 0);
		Test.TestTrue(TEXT("set-up: a screen open in a dungeon pauses the game"), bPausedOpen);
		Test.TestTrue(TEXT("set-up: the paused frames were paused input frames"), PausedFrames >= 1);
		Test.TestEqual(TEXT("**the key while paused reaches its toggle once more, and only once**"), AfterThePausedPress, 2);
		return true;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPauseInventoryKeyTest,
	"Cataclysm.Pause.TheInventoryKeyReachesItsToggleWhileAMenuScreenPausesTheDungeon",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmPauseInventoryKeyTest::RunTest(const FString&)
{
	return CataclysmPauseTest::AScreenKeyReachesItsToggleWhilePaused(*this, CataclysmInputActionNames::ToggleInventory,
																	 EKeys::I);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPauseCharacterSheetKeyTest,
	"Cataclysm.Pause.TheCharacterSheetKeyReachesItsToggleWhileAMenuScreenPausesTheDungeon",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmPauseCharacterSheetKeyTest::RunTest(const FString&)
{
	return CataclysmPauseTest::AScreenKeyReachesItsToggleWhilePaused(
		*this, CataclysmInputActionNames::ToggleCharacterSheet, EKeys::C);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPausePassiveTreeKeyTest,
	"Cataclysm.Pause.ThePassiveTreeKeyReachesItsToggleWhileAMenuScreenPausesTheDungeon",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmPausePassiveTreeKeyTest::RunTest(const FString&)
{
	return CataclysmPauseTest::AScreenKeyReachesItsToggleWhilePaused(*this, CataclysmInputActionNames::TogglePassiveTree,
																	 EKeys::P);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPauseSkillAssignmentKeyTest,
	"Cataclysm.Pause.TheSkillScreenKeyReachesItsToggleWhileAMenuScreenPausesTheDungeon",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmPauseSkillAssignmentKeyTest::RunTest(const FString&)
{
	return CataclysmPauseTest::AScreenKeyReachesItsToggleWhilePaused(
		*this, CataclysmInputActionNames::ToggleSkillAssignment, EKeys::K);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPauseLootFilterKeyTest,
	"Cataclysm.Pause.TheLootFilterKeyReachesItsToggleWhileAMenuScreenPausesTheDungeon",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmPauseLootFilterKeyTest::RunTest(const FString&)
{
	return CataclysmPauseTest::AScreenKeyReachesItsToggleWhilePaused(*this, CataclysmInputActionNames::ToggleLootFilter,
																	 EKeys::L);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPauseEmpireMapKeyTest,
	"Cataclysm.Pause.TheEmpireMapKeyReachesItsToggleWhileAMenuScreenPausesTheDungeon",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmPauseEmpireMapKeyTest::RunTest(const FString&)
{
	return CataclysmPauseTest::AScreenKeyReachesItsToggleWhilePaused(*this, CataclysmInputActionNames::ToggleEmpireMap,
																	 EKeys::M);
}

/**
 * A LEFT PRESS ON A SKILL BOX OPENS THE SKILL SCREEN WHILE A MENU SCREEN PAUSES THE DUNGEON, and gives no move order.
 * CONTROL: the same press with the game running opens it through `Input_MoveToCursorStarted`. The skill box under the
 * cursor is the test's stand-in (`SetSkillBoxUnderCursorForTest`), as the cursor over a screen is. Prints "SKILL BOX
 * WHILE PAUSED".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPauseSkillBoxPressTest,
	"Cataclysm.Pause.APressOnASkillBoxOpensTheSkillScreenWhileAMenuScreenPausesTheDungeon",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmPauseSkillBoxPressTest::RunTest(const FString&)
{
	using namespace CataclysmPauseTest;

	const FPausableWorld Pausable(TheDungeonsGameMode);
	if (!MakeADungeon(*this, Pausable))
	{
		return false;
	}
	const FLocalInput Input(Pausable);
	AddInfo(FString::Printf(TEXT("INPUT HARNESS: %s"), *Input.Describe()));
	if (!TestTrue(TEXT("set-up: the controller has a local player with the Enhanced Input subsystem"), Input.IsUsable()))
	{
		return false;
	}
	UWorld* World = Pausable.World;
	ACataclysmPlayerController* Controller = Pausable.Controller;
	Controller->SetScreenTogglesOnlyCountedForTest(true);
	Controller->SetSkillBoxUnderCursorForTest(ECataclysmAbilitySlot::Special);

	Click(Controller, EKeys::LeftMouseButton);
	const int32 OpensRunning = Controller->SkillBoxOpensSeen();
	const int32 StartsRunning = Controller->MoveToCursorStartsSeen();

	Controller->SetAScreenOpenForTest(true);
	Controller->ApplyThePause();
	const bool bPausedOpen = World->IsPaused();
	Click(Controller, EKeys::LeftMouseButton);

	AddInfo(FString::Printf(TEXT("SKILL BOX WHILE PAUSED: running: skill screen opens %d, move-to-cursor starts %d; "
								 "screen open, paused %s: skill screen opens %d, move-to-cursor starts %d, inventory left %d"),
							OpensRunning, StartsRunning, PauseYesNo(bPausedOpen), Controller->SkillBoxOpensSeen(),
							Controller->MoveToCursorStartsSeen(), Controller->InventoryLeftPressesSeen()));

	TestEqual(TEXT("CONTROL: a running press on a skill box opens the skill screen once"), OpensRunning, 1);
	TestTrue(TEXT("set-up: a screen open in a dungeon pauses the game"), bPausedOpen);
	TestEqual(TEXT("**a paused press on a skill box opens the skill screen once more**"), Controller->SkillBoxOpensSeen(), 2);
	TestEqual(TEXT("and Enhanced Input fired no move-to-cursor while paused"), Controller->MoveToCursorStartsSeen(),
			  StartsRunning);
	TestEqual(TEXT("and it was not an inventory press"), Controller->InventoryLeftPressesSeen(), 0);
	return true;
}

/**
 * A CLICK ON THE WORLD WHILE A SCREEN OTHER THAN THE INVENTORY PAUSES THE DUNGEON DOES NOTHING: no move order, no
 * ability, no inventory press and no skill screen, and the game stays paused. Prints "PAUSED CLICK ON THE WORLD".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPauseWorldClickTest,
	"Cataclysm.Pause.AClickOnTheWorldWhileAScreenPausesTheDungeonDoesNothing",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmPauseWorldClickTest::RunTest(const FString&)
{
	using namespace CataclysmPauseTest;

	const FPausableWorld Pausable(TheDungeonsGameMode);
	if (!MakeADungeon(*this, Pausable))
	{
		return false;
	}
	const FLocalInput Input(Pausable);
	AddInfo(FString::Printf(TEXT("INPUT HARNESS: %s"), *Input.Describe()));
	if (!TestTrue(TEXT("set-up: the controller has a local player with the Enhanced Input subsystem"), Input.IsUsable()))
	{
		return false;
	}
	UWorld* World = Pausable.World;
	ACataclysmPlayerController* Controller = Pausable.Controller;
	Controller->SetScreenTogglesOnlyCountedForTest(true);
	Controller->SetSkillBoxUnderCursorForTest(ECataclysmAbilitySlot::None);

	Click(Controller, EKeys::LeftMouseButton);
	const int32 StartsRunning = Controller->MoveToCursorStartsSeen();

	Controller->SetAScreenOpenForTest(true); // Not the inventory, and the cursor is over no screen.
	Controller->ApplyThePause();
	const bool bPausedOpen = World->IsPaused();
	Click(Controller, EKeys::LeftMouseButton);
	Click(Controller, EKeys::RightMouseButton);
	const bool bStillPaused = World->IsPaused();

	AddInfo(FString::Printf(TEXT("PAUSED CLICK ON THE WORLD: running: %s; screen open, paused %s: %s, skill screen opens %d; "
								 "paused after the clicks %s"),
							*FString::Printf(TEXT("move-to-cursor starts %d"), StartsRunning), PauseYesNo(bPausedOpen),
							*PressesSeen(Controller), Controller->SkillBoxOpensSeen(), PauseYesNo(bStillPaused)));

	TestEqual(TEXT("CONTROL: a running left click reaches the move-to-cursor action once"), StartsRunning, 1);
	TestTrue(TEXT("set-up: a screen open in a dungeon pauses the game"), bPausedOpen);
	TestEqual(TEXT("**a paused click on the world gives no move order**"), Controller->MoveToCursorStartsSeen(),
			  StartsRunning);
	TestEqual(TEXT("**and no ability press**"), Controller->AbilityPressesSeen(), 0);
	TestEqual(TEXT("**and no inventory press**"),
			  Controller->InventoryLeftPressesSeen() + Controller->InventoryRightPressesSeen(), 0);
	TestEqual(TEXT("**and no skill screen**"), Controller->SkillBoxOpensSeen(), 0);
	TestTrue(TEXT("and the game stays paused"), bStillPaused);
	return true;
}

// ---------------------------------------------------------------------------
// A MOUSE BUTTON HELD AS THE GAME PAUSES. Two faults found by reading issue #2949's change again on 2026-12-21, before it
// was compiled. A button let go while a screen held the pause was never reported to the engine, which went on counting it
// as down and reported a new press when the screen closed, so the character attacked by itself. And the engine reports a
// held button's action completed on the first paused frame, which the controller read as the player letting go, so an
// attack held on an enemy became a click on it, whose order stands after the pause.
//
// THE SAME HARNESS AS THE INVENTORY'S ABOVE: real keys, through Enhanced Input. In each, a button still down when the game
// runs again is the control: the engine reports it as a new press, so the harness can see one that should not be there.
// ---------------------------------------------------------------------------

namespace CataclysmPauseTest
{
	/** `Key` goes down or comes up, as the game viewport delivers it, and a frame. */
	void ButtonAndAFrame(ACataclysmPlayerController* Controller, const FKey& Key, const EInputEvent Event)
	{
		Controller->InputKey(FInputKeyEventArgs::CreateSimulated(Key, Event, Event == IE_Pressed ? 1.0f : 0.0f));
		Frame(Controller);
	}

	/**
	 * `Key` is held as a screen opens and pauses the dungeon, and let go of before the screen closes or after. How many
	 * presses of it the first frame after the screen closed reported, or -1 if the screen did not pause the game.
	 */
	int32 PressesOnceTheScreenCloses(ACataclysmPlayerController* Controller, const FKey& Key, const bool bLetGoFirst)
	{
		const auto Seen = [Controller, &Key]
		{
			return Key == EKeys::LeftMouseButton ? Controller->MoveToCursorStartsSeen() : Controller->AbilityPressesSeen();
		};

		ButtonAndAFrame(Controller, Key, IE_Pressed);
		Controller->SetAScreenOpenForTest(true);
		const bool bPaused = Controller->ApplyThePause();
		Frame(Controller);
		if (bLetGoFirst)
		{
			ButtonAndAFrame(Controller, Key, IE_Released);
		}
		Controller->SetAScreenOpenForTest(false);
		const bool bRuns = !Controller->ApplyThePause();
		const int32 Before = Seen();
		Frame(Controller);
		const int32 Reported = Seen() - Before;
		if (!bLetGoFirst)
		{
			ButtonAndAFrame(Controller, Key, IE_Released);
		}
		return bPaused && bRuns ? Reported : -1;
	}
}

/**
 * A MOUSE BUTTON HELD AS A SCREEN OPENS IN A DUNGEON AND LET GO OF BEFORE IT CLOSES DOES NOTHING WHEN IT CLOSES: the left
 * button attacks nothing and the right one uses no skill. CONTROL, for each: still down when the screen closes, it is
 * reported once in the next frame. Prints "BUTTON LET GO WHILE PAUSED".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPauseButtonLetGoTest,
	"Cataclysm.Pause.AMouseButtonLetGoWhileAScreenPausesTheDungeonDoesNothingWhenItCloses",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmPauseButtonLetGoTest::RunTest(const FString&)
{
	using namespace CataclysmPauseTest;

	const FPausableWorld Pausable(TheDungeonsGameMode);
	if (!MakeADungeon(*this, Pausable))
	{
		return false;
	}
	const FLocalInput Input(Pausable);
	AddInfo(FString::Printf(TEXT("INPUT HARNESS: %s"), *Input.Describe()));
	if (!TestTrue(TEXT("set-up: the controller has a local player with the Enhanced Input subsystem"), Input.IsUsable()))
	{
		return false;
	}
	ACataclysmPlayerController* Controller = Pausable.Controller;
	Controller->SetSkillBoxUnderCursorForTest(ECataclysmAbilitySlot::None);

	for (const FKey& Key : {EKeys::LeftMouseButton, EKeys::RightMouseButton})
	{
		const int32 StillDown = PressesOnceTheScreenCloses(Controller, Key, /*bLetGoFirst=*/false);
		const int32 LetGo = PressesOnceTheScreenCloses(Controller, Key, /*bLetGoFirst=*/true);
		AddInfo(FString::Printf(TEXT("BUTTON LET GO WHILE PAUSED: %s: presses in the frame after the screen closed: still "
									 "down %d, let go while paused %d"),
								*Key.ToString(), StillDown, LetGo));
		TestEqual(*FString::Printf(TEXT("CONTROL: %s still down as the screen closes is reported as one press"),
								   *Key.ToString()), StillDown, 1);
		TestEqual(*FString::Printf(TEXT("**%s let go while the screen was open is not a press when it closes**"),
								   *Key.ToString()), LetGo, 0);
	}
	return true;
}

/**
 * THE GAME PAUSES WHILE THE LEFT BUTTON IS HELD ON AN ENEMY, AND THE ATTACK ENDS: once the game runs again the character
 * neither walks to it nor swings. CONTROLS: the order of a click let go of before the pause stands after it; and a button
 * still down when the game runs again is a new press on the enemy. The enemy is 40 m away, so every order is a walk and no
 * swing hides it. PAUSED BY A MENU SCREEN IN A DUNGEON, and not by Esc, which also makes the pause screen: this world has a
 * local player and no viewport to put one in. Until 2026-12-21 it called the engine's `SetPause`, which a paused frame now
 * undoes when nothing wants the pause. Prints "HELD INTO A PAUSE".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPauseHeldAttackTest,
	"Cataclysm.Pause.APauseEndsAnAttackHeldOnAnEnemyAndNotTheOrderOfAClick",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmPauseHeldAttackTest::RunTest(const FString&)
{
	using namespace CataclysmPauseTest;

	const FPausableWorld Pausable(TheDungeonsGameMode);
	if (!MakeADungeon(*this, Pausable))
	{
		return false;
	}
	UWorld* World = Pausable.World;
	ACataclysmPlayerController* Controller = Pausable.Controller;
	Controller->SetPlayerState(World->SpawnActor<ACataclysmPlayerState>());
	ACataclysmPlayerCharacter* Character = World->SpawnActor<ACataclysmPlayerCharacter>(FVector::ZeroVector,
																						 FRotator::ZeroRotator);
	ACataclysmEnemyCharacter* Enemy = World->SpawnActor<ACataclysmEnemyCharacter>(FVector(4000.0f, 0.0f, 0.0f),
																				  FRotator::ZeroRotator);
	if (!TestTrue(TEXT("set-up: a player character, and an enemy 40 m away"), Character && Enemy))
	{
		return false;
	}
	Enemy->SetGenericTeamId(UCataclysmTeams::IdFor(ECataclysmTeam::Monsters));
	Enemy->SetHealth(1000.0f);
	Controller->Possess(Character);
	const FLocalInput Input(Pausable);
	AddInfo(FString::Printf(TEXT("INPUT HARNESS: %s"), *Input.Describe()));
	if (!TestTrue(TEXT("set-up: the controller has a local player with the Enhanced Input subsystem"), Input.IsUsable()))
	{
		return false;
	}
	Controller->SetSkillBoxUnderCursorForTest(ECataclysmAbilitySlot::None);
	Controller->PointCursorForTest(Enemy, Enemy->GetActorLocation());

	enum class ELetGo : uint8
	{
		BeforeThePause,
		WhilePaused,
		AfterThePause
	};
	struct FSeen
	{
		bool bOrderedByThePress = false;
		bool bPaused = false;
		bool bOrderWhilePaused = false;
		bool bOrderAfterwards = false;
		int32 WalksAfterwards = 0;
		int32 PressesAfterwards = 0;
	};
	const auto PressAndPause = [World, Controller, Enemy](const ELetGo When)
	{
		const auto IsOrdered = [Controller, Enemy] { return Controller->PendingAttackForTest() == Enemy; };
		FSeen Seen;
		ButtonAndAFrame(Controller, EKeys::LeftMouseButton, IE_Pressed);
		Seen.bOrderedByThePress = IsOrdered();
		if (When == ELetGo::BeforeThePause)
		{
			ButtonAndAFrame(Controller, EKeys::LeftMouseButton, IE_Released);
		}
		Controller->SetAScreenOpenForTest(true);
		Controller->ApplyThePause();
		Seen.bPaused = World->IsPaused();
		Frame(Controller);
		Seen.bOrderWhilePaused = IsOrdered();
		if (When == ELetGo::WhilePaused)
		{
			ButtonAndAFrame(Controller, EKeys::LeftMouseButton, IE_Released);
		}
		Controller->SetAScreenOpenForTest(false);
		Controller->ApplyThePause();
		const int32 Walks = Controller->AttackWalksOrderedForTest();
		const int32 Presses = Controller->MoveToCursorStartsSeen();
		Frame(Controller);
		Seen.bOrderAfterwards = IsOrdered();
		Seen.WalksAfterwards = Controller->AttackWalksOrderedForTest() - Walks;
		Seen.PressesAfterwards = Controller->MoveToCursorStartsSeen() - Presses;
		if (When == ELetGo::AfterThePause)
		{
			ButtonAndAFrame(Controller, EKeys::LeftMouseButton, IE_Released);
		}
		Controller->PressOnAnEnemyForTest(nullptr); // Nothing of this case is left for the next.
		return Seen;
	};

	const FSeen Clicked = PressAndPause(ELetGo::BeforeThePause);
	const FSeen Held = PressAndPause(ELetGo::WhilePaused);
	const FSeen StillDown = PressAndPause(ELetGo::AfterThePause);
	for (const TPair<const TCHAR*, FSeen>& Case : {TPair<const TCHAR*, FSeen>(TEXT("clicked"), Clicked),
			 TPair<const TCHAR*, FSeen>(TEXT("held, let go while paused"), Held),
			 TPair<const TCHAR*, FSeen>(TEXT("held, still down afterwards"), StillDown)})
	{
		AddInfo(FString::Printf(TEXT("HELD INTO A PAUSE: %s: ordered by the press %s; paused %s, the order there %s; the frame "
									 "after it: the order %s, walks %d, new presses %d"),
								Case.Key, PauseYesNo(Case.Value.bOrderedByThePress), PauseYesNo(Case.Value.bPaused),
								PauseYesNo(Case.Value.bOrderWhilePaused), PauseYesNo(Case.Value.bOrderAfterwards),
								Case.Value.WalksAfterwards, Case.Value.PressesAfterwards));
		TestTrue(*FString::Printf(TEXT("set-up: %s: the press orders an attack on the enemy, and the game pauses"), Case.Key),
				 Case.Value.bOrderedByThePress && Case.Value.bPaused);
	}

	TestTrue(TEXT("CONTROL: the order of a click let go of before the pause stands after it, and the character walks on"),
			 Clicked.bOrderAfterwards && Clicked.WalksAfterwards == 1);
	TestFalse(TEXT("**an attack held on an enemy ends as the game pauses**"), Held.bOrderWhilePaused);
	TestFalse(TEXT("**and is not there when the game runs again**"), Held.bOrderAfterwards);
	TestEqual(TEXT("**so the character does not walk to the enemy**"), Held.WalksAfterwards, 0);
	TestEqual(TEXT("and no new press was reported"), Held.PressesAfterwards, 0);
	TestFalse(TEXT("a button still down through the pause ends its attack too"), StillDown.bOrderWhilePaused);
	TestTrue(TEXT("CONTROL: and is a new press on the enemy when the game runs again"),
			 StillDown.PressesAfterwards == 1 && StillDown.bOrderAfterwards);
	return true;
}

// ---------------------------------------------------------------------------
// THE PAUSE ENDS WITH WHAT WANTED IT, HOWEVER THAT ENDS. The Close button of the forge, of the merchant's screen and of the
// empire's tree only takes that screen away and tells the controller nothing. A player in a dungeon reaches those three from
// the empire map: M, its button, M again to put the map away, then Close. The dungeon then stayed paused with no screen open
// until Esc had been pressed twice, because the call made every frame was in `PlayerTick` alone, which the engine does not
// run on a paused frame. Found by reading, 2026-12-21.
//
// THE FRAMES ARE THE ENGINE'S (`Frame`, with a local player), and nothing here calls `ApplyThePause`, so only a frame can
// change the pause.
// ---------------------------------------------------------------------------

/**
 * A menu screen that opens in a dungeon pauses it on the next frame, and one that goes away without telling anybody lets it
 * run on the next frame. CONTROLS: the game runs with nothing open, and stays paused for as long as the screen is open.
 * Prints "CLOSED BY ITS OWN BUTTON".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPauseEndsWithTheScreenTest,
	"Cataclysm.PauseEnds.AScreenClosedByItsOwnButtonLetsTheDungeonRunOnTheNextFrame",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmPauseEndsWithTheScreenTest::RunTest(const FString&)
{
	using namespace CataclysmPauseTest;

	const FPausableWorld Pausable(TheDungeonsGameMode);
	if (!MakeADungeon(*this, Pausable))
	{
		return false;
	}
	const FLocalInput Input(Pausable);
	AddInfo(FString::Printf(TEXT("INPUT HARNESS: %s"), *Input.Describe()));
	if (!TestTrue(TEXT("set-up: the controller has a local player with the Enhanced Input subsystem"), Input.IsUsable()))
	{
		return false;
	}
	const UWorld* World = Pausable.World;
	ACataclysmPlayerController* Controller = Pausable.Controller;

	Frame(Controller);
	const bool bRanWithNothingOpen = !World->IsPaused();
	Controller->SetAScreenOpenForTest(true);
	Frame(Controller);
	const bool bPausedByTheNextFrame = World->IsPaused();
	const int32 PausedFramesBefore = Controller->PausedInputFramesSeen();
	for (int32 Each = 0; Each < 5; ++Each)
	{
		Frame(Controller);
	}
	const bool bPausedWhileOpen = World->IsPaused();
	const int32 PausedFramesWhileOpen = Controller->PausedInputFramesSeen() - PausedFramesBefore;

	Controller->SetAScreenOpenForTest(false); // All that a Close button does.
	const bool bPausedAtTheClose = World->IsPaused();
	Frame(Controller);
	const bool bPausedAFrameLater = World->IsPaused();
	const int32 PausedFramesAtTheEnd = Controller->PausedInputFramesSeen();
	Frame(Controller);
	const int32 PausedFramesAfterwards = Controller->PausedInputFramesSeen() - PausedFramesAtTheEnd;

	AddInfo(FString::Printf(TEXT("CLOSED BY ITS OWN BUTTON: ran with nothing open %s; the frame after it opened: paused %s; "
								 "five frames more: paused %s, %d of them paused input frames; closed: paused %s, and a "
								 "frame later %s; paused input frames after that %d"),
							PauseYesNo(bRanWithNothingOpen), PauseYesNo(bPausedByTheNextFrame), PauseYesNo(bPausedWhileOpen),
							PausedFramesWhileOpen, PauseYesNo(bPausedAtTheClose), PauseYesNo(bPausedAFrameLater),
							PausedFramesAfterwards));

	TestTrue(TEXT("CONTROL: with nothing open the game runs"), bRanWithNothingOpen);
	TestTrue(TEXT("CONTROL: the frame after a screen opens pauses it"), bPausedByTheNextFrame);
	TestTrue(TEXT("CONTROL: and it stays paused while the screen is open"), bPausedWhileOpen);
	TestEqual(TEXT("set-up: those five were paused input frames"), PausedFramesWhileOpen, 5);
	TestTrue(TEXT("set-up: the screen going away tells the controller nothing"), bPausedAtTheClose);
	TestFalse(TEXT("**the next frame lets the game run**"), bPausedAFrameLater);
	TestEqual(TEXT("and the one after it is a running frame"), PausedFramesAfterwards, 0);
	return true;
}

/**
 * A FRAME ENDS NO PAUSE THAT IS STILL WANTED: the pause screen's, though a menu screen under it goes away, and a resumed
 * walk's, held for its first press. Five paused frames each. Prints "STILL WANTED".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPauseEndsNoWantedPauseTest,
	"Cataclysm.PauseEnds.APausedFrameKeepsThePauseScreensPauseAndAResumedWalks",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmPauseEndsNoWantedPauseTest::RunTest(const FString&)
{
	using namespace CataclysmPauseTest;

	for (const bool bByThePauseScreen : {true, false})
	{
		const TCHAR* Which = bByThePauseScreen ? TEXT("the pause screen") : TEXT("a resumed walk");
		const FPausableWorld Pausable(TheDungeonsGameMode);
		if (!MakeADungeon(*this, Pausable))
		{
			return false;
		}
		const UWorld* World = Pausable.World;
		ACataclysmPlayerController* Controller = Pausable.Controller;

		// PAUSED BEFORE THERE IS A LOCAL PLAYER, so no pause screen is made: there is no viewport to put it in.
		Controller->SetAScreenOpenForTest(bByThePauseScreen);
		const bool bPaused = bByThePauseScreen ? Controller->PauseTheGame() : Controller->HoldUntilFirstInput();
		const FLocalInput Input(Pausable);
		if (!TestTrue(TEXT("set-up: the controller has a local player with the Enhanced Input subsystem"), Input.IsUsable()))
		{
			return false;
		}
		Controller->SetAScreenOpenForTest(false);
		const int32 PausedFramesBefore = Controller->PausedInputFramesSeen();
		for (int32 Each = 0; Each < 5; ++Each)
		{
			Frame(Controller);
		}
		const int32 PausedFrames = Controller->PausedInputFramesSeen() - PausedFramesBefore;
		AddInfo(FString::Printf(TEXT("STILL WANTED: %s: paused %s; after five frames, %d of them paused input frames, paused %s"),
								Which, PauseYesNo(bPaused), PausedFrames, PauseYesNo(World->IsPaused())));

		TestTrue(*FString::Printf(TEXT("set-up: %s pauses the dungeon"), Which), bPaused);
		TestEqual(*FString::Printf(TEXT("%s: the five frames were paused input frames"), Which), PausedFrames, 5);
		TestTrue(*FString::Printf(TEXT("%s: the game is still paused after them"), Which), World->IsPaused());
	}
	return true;
}

#endif // WITH_AUTOMATION_TESTS
