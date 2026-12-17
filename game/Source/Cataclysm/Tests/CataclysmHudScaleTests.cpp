// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"
#include "Interface/CataclysmHudScale.h"
#include "Interface/CataclysmInventoryScreen.h"
#include "Interface/CataclysmPauseScreenWidget.h"
#include "Items/CataclysmInventoryComponent.h"
#include "Player/CataclysmGameUserSettings.h"
#include "Player/CataclysmPlayerController.h"
#include "Tests/CataclysmTestWorld.h"
#include "Blueprint/WidgetTree.h"
#include "Components/PanelWidget.h"
#include "Components/TextBlock.h"
#include "Engine/GameInstance.h"
#include "Engine/LocalPlayer.h"
#include "GameFramework/GameModeBase.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/ScopeExit.h"

/**
 * The interface scales with the screen's resolution, and with the player's Interface size on top. Owner, 2026-12-16:
 * "Yes probably", asked whether the HUD should scale with the screen. Plan and rulings: the coordinating session,
 * 2026-12-16; `docs/DECISIONS.md`.
 *
 * A NAMED NAMESPACE: the module is a unity build, and two anonymous namespaces holding one name collide.
 */
namespace CataclysmHudScaleTest
{
	/** Puts the player's Interface size back as the test found it, so no later test draws at another size. */
	struct FKeepPlayerScale
	{
		float Was = UCataclysmHudScale::PlayerScale();
		~FKeepPlayerScale() { UCataclysmHudScale::SetPlayerScale(Was); }
	};

	struct FScreenShape
	{
		int32 Width;
		int32 Height;
		float Expected;
	};

	/**
	 * The engine's default curve (`BaseEngine.ini`): 720 -> 0.666, 1080 -> 1.0, 8640 -> 8.0, straight lines between.
	 * So 1440 is 1 + 360 * 7 / 7560 and 2160 is 1 + 1080 * 7 / 7560.
	 */
	const FScreenShape Shapes[] = {
		{1280, 720, 0.666f},
		{1920, 1080, 1.0f},
		{2560, 1440, 1.0f + 360.0f * 7.0f / 7560.0f},
		{2560, 1080, 1.0f},
		{3840, 2160, 2.0f},
	};

	constexpr float Tolerance = 0.001f;

	/** A settings object of the game's class at the defaults, which is not the engine's: no test changes that one. */
	UCataclysmGameUserSettings* FreshSettings()
	{
		UCataclysmGameUserSettings* Settings = NewObject<UCataclysmGameUserSettings>();
		Settings->SetToDefaults();
		return Settings;
	}
}

/**
 * The scale is the screen's shortest side against 1080, from the engine's curve, at 100%: 0.666 at 1280x720, 1.0 at
 * 1920x1080, 1.333 at 2560x1440, 1.0 at 2560x1080 and 2.0 at 3840x2160. CONTROL: a viewport with no size gives the
 * player's Interface size alone. Prints "HUD SCALE".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmHudScaleResolutionTest,
	"Cataclysm.HudScale.TheScaleIsTheScreensShortestSideAgainst1080",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmHudScaleResolutionTest::RunTest(const FString&)
{
	using namespace CataclysmHudScaleTest;
	FKeepPlayerScale Keep;
	UCataclysmHudScale::SetPlayerScale(1.0f);

	FString Line;
	for (const FScreenShape& Shape : Shapes)
	{
		const float Scale = UCataclysmHudScale::For(FIntPoint(Shape.Width, Shape.Height));
		Line += FString::Printf(TEXT(" %dx%d %.4f;"), Shape.Width, Shape.Height, Scale);
		TestEqual(*FString::Printf(TEXT("the scale at %dx%d"), Shape.Width, Shape.Height), Scale, Shape.Expected,
				  Tolerance);
	}
	AddInfo(TEXT("HUD SCALE:") + Line);

	TestEqual(TEXT("control: a viewport with no size gives the player's Interface size"),
			  UCataclysmHudScale::For(FIntPoint(0, 0)), 1.0f, Tolerance);
	return true;
}

/**
 * THE OWNER'S CASE. Their screen is 2560x1080: at 100% the scale is EXACTLY 1.0, so their HUD is drawn exactly as it
 * was until they change the Interface size. Ruled by the coordinating session, 2026-12-16. Prints "OWNER SCALE".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmHudScaleOwnerTest,
	"Cataclysm.HudScale.TheOwnersScreenAtOneHundredPercentIsExactlyOne",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmHudScaleOwnerTest::RunTest(const FString&)
{
	using namespace CataclysmHudScaleTest;
	FKeepPlayerScale Keep;

	UCataclysmGameUserSettings* Settings = FreshSettings();
	TestEqual(TEXT("the Interface size starts at 100%"), Settings->GetInterfaceSizePercent(), 100);
	Settings->ApplyInterfaceSize();

	const float Scale = UCataclysmHudScale::For(FIntPoint(2560, 1080));
	AddInfo(FString::Printf(TEXT("OWNER SCALE: 2560x1080 at %d%% is %.6f"), Settings->GetInterfaceSizePercent(), Scale));
	TestTrue(TEXT("2560x1080 at 100% is exactly 1.0"), Scale == 1.0f);
	return true;
}

/**
 * The player's Interface size multiplies the resolution's scale, at every step and at two resolutions. THIS IS ALSO
 * THE CHECK THAT THE ENGINE MULTIPLIES ITS APPLICATION SCALE INTO ITS DPI SCALE, which the engine's header says and
 * its source, not installed here, would show: the widgets get the size from there, so a canvas scale read from the
 * same function is the widgets' scale. Prints "PLAYER SCALE".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmHudScalePlayerTest,
	"Cataclysm.HudScale.ThePlayersInterfaceSizeMultipliesTheScale",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmHudScalePlayerTest::RunTest(const FString&)
{
	using namespace CataclysmHudScaleTest;
	FKeepPlayerScale Keep;

	UCataclysmGameUserSettings* Settings = FreshSettings();
	FString Line;
	for (const int32 Percent : UCataclysmGameUserSettings::InterfaceSizeSteps())
	{
		Settings->SetInterfaceSizePercent(Percent);
		Settings->ApplyInterfaceSize();
		const float Player = static_cast<float>(Percent) / 100.0f;
		const float At1080 = UCataclysmHudScale::For(FIntPoint(1920, 1080));
		const float At1440 = UCataclysmHudScale::For(FIntPoint(2560, 1440));
		Line += FString::Printf(TEXT(" %d%% %.4f/%.4f;"), Percent, At1080, At1440);
		TestEqual(*FString::Printf(TEXT("at %d%%, 1920x1080"), Percent), At1080, Player, Tolerance);
		TestEqual(*FString::Printf(TEXT("at %d%%, 2560x1440"), Percent), At1440,
				  Player * (1.0f + 360.0f * 7.0f / 7560.0f), Tolerance);
	}
	AddInfo(TEXT("PLAYER SCALE:") + Line);
	return true;
}

/**
 * The Interface size has six steps, 80, 90, 100, 115, 130 and 150%, starts at 100%, and stops at each end rather than
 * wrapping. A figure between steps, as a hand-edited file might hold, lands on the nearest. Prints "SIZE STEPS".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmHudScaleStepsTest,
	"Cataclysm.HudScale.TheInterfaceSizeStepsStopAtEachEnd",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmHudScaleStepsTest::RunTest(const FString&)
{
	using namespace CataclysmHudScaleTest;

	TestEqual(TEXT("six steps"), UCataclysmGameUserSettings::InterfaceSizeSteps().Num(), 6);

	UCataclysmGameUserSettings* Settings = FreshSettings();
	TestEqual(TEXT("it starts at 100%"), Settings->GetInterfaceSizePercent(), 100);

	FString Up;
	for (int32 Press = 0; Press < 4; ++Press)
	{
		Up += FString::Printf(TEXT(" %d"), Settings->StepInterfaceSize(1));
	}
	TestEqual(TEXT("Larger four times from 100%: 115, 130, 150, then it stays at 150"), Up,
			  FString(TEXT(" 115 130 150 150")));

	FString Down;
	for (int32 Press = 0; Press < 6; ++Press)
	{
		Down += FString::Printf(TEXT(" %d"), Settings->StepInterfaceSize(-1));
	}
	TestEqual(TEXT("Smaller six times from 150%: down to 80, then it stays at 80"), Down,
			  FString(TEXT(" 130 115 100 90 80 80")));
	AddInfo(FString::Printf(TEXT("SIZE STEPS: up%s; down%s"), *Up, *Down));

	TestEqual(TEXT("120 lands on 115, the nearer"), Settings->SetInterfaceSizePercent(120), 115);
	TestEqual(TEXT("0 lands on 80"), Settings->SetInterfaceSizePercent(0), 80);
	TestEqual(TEXT("999 lands on 150"), Settings->SetInterfaceSizePercent(999), 150);
	return true;
}

/**
 * The Interface size is a config property: saved under the class's section and read back by a fresh settings object.
 * IN A TEMPORARY CONFIG CACHE, which never writes to disk, so the test changes neither the editor's own settings file
 * nor the class default. CONTROL: the fresh object reads 100% before the load. Prints "SIZE SAVED".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmHudScaleSavedTest,
	"Cataclysm.HudScale.TheInterfaceSizeIsSavedAndReadBack",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmHudScaleSavedTest::RunTest(const FString&)
{
	using namespace CataclysmHudScaleTest;

	const FString File = TEXT("CataclysmHudScaleTest.ini");
	FConfigCacheIni Cache(EConfigCacheType::Temporary);
	Cache.Add(File, FConfigFile());

	const int32 DefaultBefore = GetDefault<UCataclysmGameUserSettings>()->GetInterfaceSizePercent();
	UCataclysmGameUserSettings* Saver = FreshSettings();
	Saver->SetInterfaceSizePercent(130);
	Saver->SaveConfig(CPF_Config, *File, &Cache, /*bAllowCopyToDefaultObject=*/false);

	const FString Section = UCataclysmGameUserSettings::StaticClass()->GetPathName();
	int32 Written = -1;
	Cache.GetInt(*Section, TEXT("InterfaceSizePercent"), Written, File);

	UCataclysmGameUserSettings* Reader = FreshSettings();
	const int32 Before = Reader->GetInterfaceSizePercent();
	UObject::FLoadConfigParams Params;
	Params.ConfigSystem = &Cache;
	Params.Filename = File;
	Reader->LoadConfig(Params);
	const int32 After = Reader->GetInterfaceSizePercent();

	AddInfo(FString::Printf(TEXT("SIZE SAVED: written %d under [%s]; reader %d before the load, %d after"), Written,
							*Section, Before, After));
	TestEqual(TEXT("130 is written under the class's section"), Written, 130);
	TestEqual(TEXT("control: the reader starts at 100"), Before, 100);
	TestEqual(TEXT("and reads 130 back"), After, 130);
	TestEqual(TEXT("the class default is untouched"),
			  GetDefault<UCataclysmGameUserSettings>()->GetInterfaceSizePercent(), DefaultBefore);
	return true;
}

/**
 * The engine makes the game's settings class, so the Interface size has somewhere to be saved: `DefaultEngine.ini`'s
 * `GameUserSettingsClassName`. Prints "SETTINGS CLASS".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmHudScaleSettingsClassTest,
	"Cataclysm.HudScale.TheEngineMakesTheGamesSettingsClass",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmHudScaleSettingsClassTest::RunTest(const FString&)
{
	const UGameUserSettings* Engines = GEngine ? GEngine->GetGameUserSettings() : nullptr;
	AddInfo(FString::Printf(TEXT("SETTINGS CLASS: %s"), Engines ? *Engines->GetClass()->GetName() : TEXT("none")));
	TestNotNull(TEXT("the engine's settings are the game's class"), UCataclysmGameUserSettings::Get());
	return true;
}

/**
 * The pause screen's Interface size row: under Quit to Desktop, Smaller, the line, Larger. From 130%, Larger gives
 * 150% and then stays at 150%, the line says so, the engine's interface scale is 1.5, and each press saved. Smaller
 * then gives 130%. Prints "SIZE ROW".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmHudScalePauseRowTest,
	"Cataclysm.HudScale.ThePauseScreenRowStepsTheSizeAppliesItAndSavesIt",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmHudScalePauseRowTest::RunTest(const FString&)
{
	using namespace CataclysmHudScaleTest;
	FKeepPlayerScale Keep;

	int32 Saves = 0;
	UCataclysmGameUserSettings::SaveHookForTests = [&Saves]() { ++Saves; };
	ON_SCOPE_EXIT { UCataclysmGameUserSettings::SaveHookForTests = nullptr; };

	UCataclysmPauseScreenWidget* Screen = NewObject<UCataclysmPauseScreenWidget>();
	if (!TestNotNull(TEXT("set-up: a pause screen"), Screen) || !TestTrue(TEXT("set-up: it initialises"), Screen->Initialize()))
	{
		return false;
	}
	UCataclysmGameUserSettings* Settings = FreshSettings();
	Settings->SetInterfaceSizePercent(130);
	Screen->SetInterfaceSettings(Settings);
	Screen->BuildTreeIfNeeded();

	const UWidget* Quit = Screen->WidgetTree->FindWidget(UCataclysmPauseScreenWidget::QuitButtonName);
	const UWidget* Smaller = Screen->WidgetTree->FindWidget(UCataclysmPauseScreenWidget::InterfaceSmallerButtonName);
	const UWidget* Larger = Screen->WidgetTree->FindWidget(UCataclysmPauseScreenWidget::InterfaceLargerButtonName);
	const UTextBlock* Line = Cast<UTextBlock>(Screen->WidgetTree->FindWidget(UCataclysmPauseScreenWidget::InterfaceSizeLineName));
	if (!TestNotNull(TEXT("the Smaller button is built"), Smaller) || !TestNotNull(TEXT("the Larger button is built"), Larger)
		|| !TestNotNull(TEXT("the line is built"), Line) || !TestNotNull(TEXT("set-up: Quit to Desktop"), Quit))
	{
		return false;
	}
	const UPanelWidget* Row = Smaller->GetParent();
	const UPanelWidget* Column = Quit->GetParent();
	TestTrue(TEXT("Smaller, the line and Larger share one row"),
			 Row && Row == Line->GetParent() && Row == Larger->GetParent());
	TestTrue(TEXT("in that order"), Row && Row->GetChildIndex(Smaller) == 0 && Row->GetChildIndex(Line) == 1
		&& Row->GetChildIndex(Larger) == 2);
	TestTrue(TEXT("and the row sits under Quit to Desktop"),
			 Column && Row && Column->GetChildIndex(Row) == Column->GetChildIndex(Quit) + 1);
	TestEqual(TEXT("the line starts at the settings' size"), Line->GetText().ToString(), FString(TEXT("Interface size 130%")));

	const int32 First = Screen->PressInterfaceLarger();
	const int32 Second = Screen->PressInterfaceLarger();
	const float ScaleAt150 = UCataclysmHudScale::PlayerScale();
	const FString LineAt150 = Line->GetText().ToString();
	const int32 Back = Screen->PressInterfaceSmaller();
	AddInfo(FString::Printf(TEXT("SIZE ROW: Larger %d, Larger %d (scale %.3f, '%s'), Smaller %d; %d saves"), First, Second,
							ScaleAt150, *LineAt150, Back, Saves));

	TestEqual(TEXT("Larger from 130% gives 150%"), First, 150);
	TestEqual(TEXT("and again stays at 150%"), Second, 150);
	TestEqual(TEXT("the engine's interface scale is 1.5"), ScaleAt150, 1.5f, Tolerance);
	TestEqual(TEXT("the line says 150%"), LineAt150, FString(TEXT("Interface size 150%")));
	TestEqual(TEXT("Smaller gives 130%"), Back, 130);
	TestEqual(TEXT("each of the three presses saved"), Saves, 3);
	return true;
}

/**
 * The inventory takes the same share of the screen at 1280x720, 1920x1080 and 2560x1440: its cells are worked out in
 * Slate units against the viewport in Slate units, so the engine's scale does not multiply them a second time. Also
 * logs the share the old reading gave, which asked with physical pixels, so the run shows what changed. At 2560x1080,
 * 150% gives larger cells than 100% and the panel still fits. Prints "INVENTORY SHARE".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmHudScaleInventoryTest,
	"Cataclysm.HudScale.TheInventoryTakesTheSameShareOfTheScreenAtEveryHeight",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmHudScaleInventoryTest::RunTest(const FString&)
{
	using namespace CataclysmHudScaleTest;
	using FScreen = UCataclysmInventoryScreen;
	FKeepPlayerScale Keep;
	UCataclysmHudScale::SetPlayerScale(1.0f);

	constexpr int32 AllColumns = UCataclysmInventoryComponent::Columns + FScreen::ColumnsBeside;
	const auto PanelWidthShare = [](const float CellSlate, const float Scale, const float Width)
	{
		return (CellSlate * AllColumns + FScreen::CellGapPx * AllColumns + FScreen::PanelPaddingPx * 2.0f) * Scale
			/ Width;
	};

	const FIntPoint Heights[] = {{1280, 720}, {1920, 1080}, {2560, 1440}};
	const float Scale1080 = UCataclysmHudScale::For(FIntPoint(1920, 1080));
	const float Share1080 = PanelWidthShare(FScreen::CellSizeForViewport(1920.0f, 1080.0f, Scale1080), Scale1080, 1920.0f);
	FString Line;
	for (const FIntPoint& Size : Heights)
	{
		const float W = static_cast<float>(Size.X);
		const float H = static_cast<float>(Size.Y);
		const float Scale = UCataclysmHudScale::For(Size);
		const float Cell = FScreen::CellSizeForViewport(W, H, Scale);
		const float Share = PanelWidthShare(Cell, Scale, W);
		const float OldShare = PanelWidthShare(FScreen::CellSizeFor(W, H), Scale, W);
		Line += FString::Printf(TEXT(" %dx%d cell %.1f, share %.3f (old reading %.3f);"), Size.X, Size.Y, Cell, Share,
								OldShare);
		TestEqual(*FString::Printf(TEXT("the panel's share of the width at %dx%d is the share at 1920x1080"), Size.X,
								   Size.Y),
				  Share, Share1080, Tolerance);
		TestTrue(*FString::Printf(TEXT("and it fits at %dx%d"), Size.X, Size.Y), Share <= 1.0f);
	}

	const float Cell100 = FScreen::CellSizeForViewport(2560.0f, 1080.0f, 1.0f);
	const float Cell150 = FScreen::CellSizeForViewport(2560.0f, 1080.0f, 1.5f);
	Line += FString::Printf(TEXT(" 2560x1080 cell on screen %.1f at 100%%, %.1f at 150%%"), Cell100, Cell150 * 1.5f);
	AddInfo(TEXT("INVENTORY SHARE:") + Line);
	TestTrue(TEXT("at 2560x1080, 150% draws larger cells than 100%"), Cell150 * 1.5f > Cell100);
	TestTrue(TEXT("and the panel still fits"), PanelWidthShare(Cell150, 1.5f, 2560.0f) <= 1.0f);
	return true;
}

/**
 * THE SAVED SIZE IS APPLIED WHEN A CONTROLLER RECEIVES ITS LOCAL PLAYER, AND PUT BACK WHEN PLAY ENDS IN THE EDITOR.
 * A controller spawned in a test world is not local at BeginPlay (measured, 2026-12-16: "local no"); it is given a
 * local player through SetPlayer, the route the Pause tests use (`CataclysmPauseTests.cpp`, `FLocalInput`), with the
 * test rule switched off (`bTreatTestsAsTheGameForTest`). With the scale at 0.77 (not a step, so not a figure the
 * settings could give): after SetPlayer the scale is the saved size. ONCE PER CONTROLLER: with the scale then set to
 * 0.5, a second apply leaves it at 0.5. Destroyed, the scale is 0.77 again, the scale before the first apply.
 * Ruled by the coordinating session, 2026-12-16. Prints "EDITOR SCALE".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmHudScaleEditorRestoreTest,
	"Cataclysm.HudScale.AnEditorPlaySessionPutsTheInterfaceScaleBack",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmHudScaleEditorRestoreTest::RunTest(const FString&)
{
	using namespace CataclysmHudScaleTest;
	FKeepPlayerScale Keep;
	ACataclysmPlayerController::bTreatTestsAsTheGameForTest = true;
	ON_SCOPE_EXIT { ACataclysmPlayerController::bTreatTestsAsTheGameForTest = false; };

	const UCataclysmGameUserSettings* Engines = UCataclysmGameUserSettings::Get();
	if (!TestNotNull(TEXT("set-up: the engine's settings are the game's class"), Engines))
	{
		return false;
	}
	const float Saved = static_cast<float>(Engines->GetInterfaceSizePercent()) / 100.0f;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("set-up: a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	// A GAME INSTANCE AND THE ENGINE'S PLAIN GAME MODE, made as `FPausableWorld` makes them.
	UGameInstance* Instance = NewObject<UGameInstance>(GEngine);
	World->SetGameInstance(Instance);
	FURL WithTheGameMode;
	WithTheGameMode.AddOption(TEXT("game=/Script/Engine.GameModeBase"));
	World->SetGameMode(WithTheGameMode);

	constexpr float Before = 0.77f;
	UCataclysmHudScale::SetPlayerScale(Before);
	ACataclysmPlayerController* Controller = World->SpawnActor<ACataclysmPlayerController>();
	if (!TestNotNull(TEXT("set-up: a player controller"), Controller))
	{
		return false;
	}
	const float AfterSpawn = UCataclysmHudScale::PlayerScale();

	// NOT `UGameInstance::CreateLocalPlayer`, which raises an engine ensure in a world with no game viewport
	// (`CataclysmPauseTests.cpp`, `FLocalInput`, measured 2026-12-13).
	const TSubclassOf<ULocalPlayer> LocalClass =
		GEngine->LocalPlayerClass ? GEngine->LocalPlayerClass : TSubclassOf<ULocalPlayer>(ULocalPlayer::StaticClass());
	ULocalPlayer* Local = NewObject<ULocalPlayer>(GEngine, LocalClass);
	if (!TestTrue(TEXT("set-up: the game instance takes a local player"),
				  Local && Instance->AddLocalPlayer(Local, FPlatformUserId::CreateFromInternalId(0)) != INDEX_NONE))
	{
		return false;
	}
	ON_SCOPE_EXIT { Instance->RemoveLocalPlayer(Local); };
	Controller->SetPlayer(Local);
	const bool bLocal = Controller->IsLocalController();
	const float AfterSetPlayer = UCataclysmHudScale::PlayerScale();

	UCataclysmHudScale::SetPlayerScale(0.5f);
	Controller->ApplySavedInterfaceSize();
	const float AfterSecondApply = UCataclysmHudScale::PlayerScale();

	Controller->Destroy();
	const float After = UCataclysmHudScale::PlayerScale();

	AddInfo(FString::Printf(TEXT("EDITOR SCALE: before %.3f, after spawning %.3f, local after SetPlayer %s, after SetPlayer "
								 "%.3f (saved size %.3f), after a second apply from 0.5 %.3f, after Destroy %.3f"),
							Before, AfterSpawn, bLocal ? TEXT("yes") : TEXT("no"), AfterSetPlayer, Saved,
							AfterSecondApply, After));
	TestEqual(TEXT("control: spawning applies nothing, the controller not being local yet"), AfterSpawn, Before, Tolerance);
	TestTrue(TEXT("set-up: after SetPlayer the controller is local"), bLocal);
	TestEqual(TEXT("after SetPlayer the scale is the saved Interface size"), AfterSetPlayer, Saved, Tolerance);
	TestEqual(TEXT("a second apply does nothing"), AfterSecondApply, 0.5f, Tolerance);
	TestEqual(TEXT("after Destroy the scale is what it was before the first apply"), After, Before, Tolerance);
	return true;
}

/**
 * WHILE AUTOMATION TESTS RUN, A PLAYER CONTROLLER APPLIES NO SAVED SIZE, so no test's result depends on this machine's
 * settings file: a worktree whose editor saved 130% would otherwise put every later test's local controllers at 1.3.
 * The rule's four cases: only a local controller outside tests applies it. CONTROL, measured: a controller spawned in a
 * test world leaves a scale of 0.77 (not a step) as it was. Ruled by the coordinating session, 2026-12-16. Prints
 * "TEST SCALE".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmHudScaleTestsApplyNothingTest,
	"Cataclysm.HudScale.ATestsPlayerControllerAppliesNoSavedSize",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmHudScaleTestsApplyNothingTest::RunTest(const FString&)
{
	using namespace CataclysmHudScaleTest;
	using FController = ACataclysmPlayerController;
	FKeepPlayerScale Keep;

	TestTrue(TEXT("local, outside tests: applies"), FController::ShouldApplySavedInterfaceSize(true, false));
	TestFalse(TEXT("local, while tests run: does not"), FController::ShouldApplySavedInterfaceSize(true, true));
	TestFalse(TEXT("not local, outside tests: does not"), FController::ShouldApplySavedInterfaceSize(false, false));
	TestFalse(TEXT("not local, while tests run: does not"), FController::ShouldApplySavedInterfaceSize(false, true));

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("set-up: a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	constexpr float Before = 0.77f;
	UCataclysmHudScale::SetPlayerScale(Before);
	ACataclysmPlayerController* Controller = World->SpawnActor<ACataclysmPlayerController>();
	if (!TestNotNull(TEXT("set-up: a player controller"), Controller))
	{
		return false;
	}
	const bool bLocal = Controller->IsLocalController();
	const float During = UCataclysmHudScale::PlayerScale();
	Controller->Destroy();
	const float After = UCataclysmHudScale::PlayerScale();

	AddInfo(FString::Printf(TEXT("TEST SCALE: automation testing %s, local %s; before %.3f, during play %.3f, after %.3f"),
							GIsAutomationTesting ? TEXT("yes") : TEXT("no"), bLocal ? TEXT("yes") : TEXT("no"), Before,
							During, After));
	TestTrue(TEXT("set-up: automation tests are running"), GIsAutomationTesting);
	TestEqual(TEXT("control: a test world's controller leaves the scale alone"), During, Before, Tolerance);
	TestEqual(TEXT("and after it"), After, Before, Tolerance);
	return true;
}
