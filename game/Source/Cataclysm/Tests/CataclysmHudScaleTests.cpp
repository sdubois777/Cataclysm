// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "Interface/CataclysmHudScale.h"
#include "Interface/CataclysmFloorMap.h"
#include "Interface/CataclysmHUD.h"
#include "Interface/CataclysmSkillBar.h"
#include "AbilitySystem/CataclysmPotions.h"
#include "Engine/Engine.h"
#include "Engine/Font.h"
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

// ---------------------------------------------------------------------------------------------------------------------
// The second slice: the canvas heads-up display is drawn at the scale. The coordinating session, 2026-12-16 and -17.
// ---------------------------------------------------------------------------------------------------------------------

/**
 * A NAMED NAMESPACE OF ITS OWN, for the reason the first one gives. The text is measured with the font the heads-up
 * display draws with and at the size it draws at, as `CataclysmSkillBarTests.cpp` measures it: a second opinion on
 * `ACataclysmHUD::MeasureTextCentred`, not a copy of it.
 */
namespace CataclysmHudScaleDrawnTest
{
	const UFont* Font()
	{
		return GEngine ? GEngine->GetLargeFont() : nullptr;
	}

	/** A text's size at a size that carries the display's scale already, as `ACataclysmHUD::MeasureAtSize` gives it. */
	FVector2D Measure(const FString& Text, float Sized)
	{
		const UFont* Large = Font();
		if (!Large || Text.IsEmpty())
		{
			return FVector2D::ZeroVector;
		}
		const float Drawn = Sized * ACataclysmHUD::TextScale;
		return FVector2D(Large->GetStringSize(*Text) * Drawn, Large->GetMaxCharHeight() * Drawn);
	}

	/** The four screens the plan checks: 720, 768 (a 4:3 screen), 1080 and 1440 high. */
	const FVector2D Screens[] = {FVector2D(1280.0, 720.0), FVector2D(1024.0, 768.0), FVector2D(1920.0, 1080.0),
								 FVector2D(2560.0, 1440.0)};

	/** A box grown by the dark edge drawn round it, `ACataclysmHUD::BarBackingInsetPx` (2) at the scale. */
	FBox2D WithEdge(const FVector2D& Origin, float Size, float Scale)
	{
		const FVector2D Edge(2.0 * Scale, 2.0 * Scale);
		return FBox2D(Origin - Edge, Origin + FVector2D(Size, Size) + Edge);
	}

	/** Whether two boxes cover any of the same pixels. Touching edges do not count. */
	bool Meet(const FBox2D& One, const FBox2D& Two)
	{
		const double Slack = 0.01;
		return One.Max.X > Two.Min.X + Slack && Two.Max.X > One.Min.X + Slack && One.Max.Y > Two.Min.Y + Slack
			&& Two.Max.Y > One.Min.Y + Slack;
	}
}

/**
 * THE SKILL BAR'S SCALE IS THE DISPLAY'S, and a click at the middle of a box finds that box at it. `ScaleFor` returned 1
 * on every screen until this slice. Checked at the four screens at 100% and 150%, so at 0.666 (1280x720, 100%) as well
 * as above 1. CONTROL: the middle of the gap after a box finds no box, which a bar drawn at one size and clicked at
 * another would not give at every one of these scales. Prints "BAR SCALE".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmHudScaleSkillBarTest,
	"Cataclysm.HudScale.TheSkillBarIsDrawnAndClickedAtTheDisplaysScale",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmHudScaleSkillBarTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmHudScaleTest;
	using namespace CataclysmHudScaleDrawnTest;
	FKeepPlayerScale Keep;

	TArray<FCataclysmSkillBarSlot> Slots;
	for (const ECataclysmAbilitySlot Slot : UCataclysmSkillBar::SlotsShown())
	{
		FCataclysmSkillBarSlot Box;
		Box.Slot = Slot;
		Slots.Add(Box);
	}
	const int32 Count = Slots.Num();
	for (const float Setting : {1.0f, 1.5f})
	{
		UCataclysmHudScale::SetPlayerScale(Setting);
		for (const FVector2D& Screen : Screens)
		{
			const float Width = static_cast<float>(Screen.X);
			const float Height = static_cast<float>(Screen.Y);
			const float Scale = UCataclysmSkillBar::ScaleFor(Width, Height);
			AddInfo(FString::Printf(TEXT("BAR SCALE: %.0fx%.0f at %.0f%%: %.4f"), Width, Height, Setting * 100.0f, Scale));
			TestEqual(FString::Printf(TEXT("%.0fx%.0f at %.0f%%: the bar's scale is the display's"), Width, Height,
									  Setting * 100.0f),
					  Scale, UCataclysmHudScale::For(Width, Height), Tolerance);

			const float Size = UCataclysmSkillBar::BoxSizePx * Scale;
			for (int32 Index = 0; Index < Count; ++Index)
			{
				const FVector2D Origin = UCataclysmSkillBar::BoxOriginFor(Index, Count, Width, Height, Scale);
				TestEqual(FString::Printf(TEXT("%.0fx%.0f at %.0f%%: a click at box %d's middle finds its key"), Width,
										  Height, Setting * 100.0f, Index),
						  static_cast<int32>(UCataclysmSkillBar::KeyUnder(
							  Slots, Origin + FVector2D(Size * 0.5f, Size * 0.5f), Width, Height, Scale)),
						  static_cast<int32>(Slots[Index].Slot));
				if (Index + 1 < Count)
				{
					const FVector2D Gap = Origin + FVector2D(Size + UCataclysmSkillBar::BoxGapPx * Scale * 0.5f, Size * 0.5f);
					TestEqual(FString::Printf(TEXT("%.0fx%.0f at %.0f%%: control, the gap after box %d is no box"), Width,
											  Height, Setting * 100.0f, Index),
							  static_cast<int32>(UCataclysmSkillBar::KeyUnder(Slots, Gap, Width, Height, Scale)),
							  static_cast<int32>(ECataclysmAbilitySlot::None));
				}
			}
		}
	}
	return true;
}

/**
 * THE POTION ROW AND THE SKILL BAR NEVER MEET, their dark edges and the bar's key hint included, at the four screens at
 * 100% and 150%; the plan named 1280x720 at 150%, where the two are widest against the screen. And every potion box is
 * on the screen. The row is placed at its own scale, `UCataclysmSkillBar::PotionScaleFor`: at 1024x768 and 150% the
 * display's scale put it 18 pixels over "K: skills" (2026-12-17), and the row is shrunk there. NO 16:9 SCREEN IS
 * SHRUNK, 1920x1080 at 150% named among them, which the coordinator's ruling asked to be held. Prints "POTIONS" with
 * the row's scale and the room left between the hint and the first potion.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmHudScalePotionsTest,
	"Cataclysm.HudScale.ThePotionsAndTheSkillBarNeverMeet",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmHudScalePotionsTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmHudScaleTest;
	using namespace CataclysmHudScaleDrawnTest;
	if (!TestNotNull(TEXT("set-up: the engine's large font, which the heads-up display draws with"), Font()))
	{
		return false;
	}
	FKeepPlayerScale Keep;

	const int32 Count = UCataclysmSkillBar::SlotsShown().Num();
	for (const float Setting : {1.0f, 1.5f})
	{
		UCataclysmHudScale::SetPlayerScale(Setting);
		for (const FVector2D& Screen : Screens)
		{
			const float Width = static_cast<float>(Screen.X);
			const float Height = static_cast<float>(Screen.Y);
			const float Scale = UCataclysmHudScale::For(Width, Height);
			const FString Where = FString::Printf(TEXT("%.0fx%.0f at %.0f%%"), Width, Height, Setting * 100.0f);

			TArray<FBox2D> Bar;
			for (int32 Index = 0; Index < Count; ++Index)
			{
				Bar.Add(WithEdge(UCataclysmSkillBar::BoxOriginFor(Index, Count, Width, Height, Scale),
								 UCataclysmSkillBar::BoxSizePx * Scale, Scale));
			}
			const FCataclysmPlacedText Hint = UCataclysmSkillBar::ScreenHintFor(Count, Width, Height, Measure, Scale);
			if (Hint.IsShown())
			{
				Bar.Add(Hint.Box());
			}

			const float RowScale = UCataclysmSkillBar::PotionScaleFor(Count, Width, Height, Measure, Scale);
			if (Width / Height > 1.7f)
			{
				TestEqual(FString::Printf(TEXT("%s, a 16:9 screen%s: the potion row is not shrunk"), *Where,
										  Width == 1920.0f && Setting == 1.5f ? TEXT(", 1920x1080 at 150% among them")
																			  : TEXT("")),
						  RowScale, Scale);
			}
			const float PotionSize = UCataclysmPotions::BoxSizePx * RowScale;
			const FBox2D FirstPotion =
				WithEdge(UCataclysmPotions::BoxOriginFor(0, Width, Height, RowScale), PotionSize, RowScale);
			AddInfo(FString::Printf(TEXT("POTIONS %s: scale %.3f, the potion row's %.3f, the bar and its hint end at x "
										 "%.1f, the first potion's edge starts at %.1f"),
									*Where, Scale, RowScale, Bar.Last().Max.X, FirstPotion.Min.X));
			for (int32 Slot = 0; Slot < UCataclysmPotions::SlotCount; ++Slot)
			{
				const FBox2D Potion =
					WithEdge(UCataclysmPotions::BoxOriginFor(Slot, Width, Height, RowScale), PotionSize, RowScale);
				TestTrue(FString::Printf(TEXT("%s: potion %d is on the screen"), *Where, Slot),
						 Potion.Min.X >= 0.0 && Potion.Min.Y >= 0.0 && Potion.Max.X <= Width && Potion.Max.Y <= Height);
				for (int32 Piece = 0; Piece < Bar.Num(); ++Piece)
				{
					TestFalse(FString::Printf(TEXT("%s: potion %d meets the bar's %s %d"), *Where, Slot,
											  Piece < Count ? TEXT("box") : TEXT("key hint"), Piece),
							  Meet(Potion, Bar[Piece]));
				}
			}
		}
	}
	return true;
}

/**
 * A PLAYER BAR'S WORDS ARE DRAWN INSIDE IT, OUTLINE AND ALL, from the skill bar's screenshots of 2026-12-16: "510 / 510"
 * and "63 / 116" with "53 reserved" ran over the health and mana bars' edges. At display scales 0.666, 1, 1.333, 1.5
 * and 2: the figures alone; the figures and a label on a band of 0.46 of the bar, each in its own part and not meeting;
 * and on a band of 0.05, where the label cannot be read in its part, one joined line. CONTROL: at a scale of 1 the
 * figures' size at the largest is taller than the bar, so the old drawing could not have fitted. Prints "BAR WORDS".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmHudScaleBarWordsTest,
	"Cataclysm.HudScale.APlayerBarsWordsAreDrawnInsideIt",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmHudScaleBarWordsTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmHudScaleDrawnTest;
	if (!TestNotNull(TEXT("set-up: the engine's large font, which the heads-up display draws with"), Font()))
	{
		return false;
	}
	TestTrue(TEXT("control: at a scale of 1 the words at their old size are taller than the bar"),
			 Measure(TEXT("510 / 510"), ACataclysmHUD::PoolTextScaleMost).Y > 20.0);

	struct FCase
	{
		const TCHAR* Figures;
		const TCHAR* Reserved;
		float Band;
		int32 Pieces;
	};
	const FCase Cases[] = {
		{TEXT("510 / 510"), TEXT(""), 0.0f, 1},
		{TEXT("63 / 116"), TEXT("53 reserved"), 0.457f, 2},
		{TEXT("110 / 116"), TEXT("6 reserved"), 0.05f, 1},
	};
	for (const float Scale : {0.666f, 1.0f, 1.0f + 360.0f * 7.0f / 7560.0f, 1.5f, 2.0f})
	{
		const FBox2D Bar(FVector2D(28.0f * Scale, 900.0f), FVector2D(308.0f * Scale, 900.0f + 20.0f * Scale));
		for (const FCase& Case : Cases)
		{
			const TArray<FCataclysmPlacedText> Placed = ACataclysmHUD::PoolTextOnBar(
				Case.Figures, Case.Reserved, Bar, Case.Band, ACataclysmHUD::PoolTextScaleMost * Scale, Measure);
			const FString Where = FString::Printf(TEXT("scale %.3f, \"%s\" + \"%s\" on a band of %.2f"), Scale,
												  Case.Figures, Case.Reserved, Case.Band);
			TestEqual(FString::Printf(TEXT("%s: in %d pieces"), *Where, Case.Pieces), Placed.Num(), Case.Pieces);
			for (const FCataclysmPlacedText& Piece : Placed)
			{
				const double Spread = ACataclysmHUD::OutlineSpreadFor(Piece.Scale * ACataclysmHUD::TextScale);
				const FBox2D Drawn(Piece.Box().Min - FVector2D(Spread, Spread), Piece.Box().Max + FVector2D(Spread, Spread));
				AddInfo(FString::Printf(TEXT("BAR WORDS %s: \"%s\" at %.3f, %.1f px tall with a %.0f px outline, in a bar "
											 "%.1f px tall"),
										*Where, *Piece.Text, Piece.Scale, Piece.Size.Y, Spread, Bar.GetSize().Y));
				TestTrue(FString::Printf(TEXT("%s: \"%s\" is drawn"), *Where, *Piece.Text), Piece.IsShown() && Piece.Scale > 0.0f);
				TestTrue(FString::Printf(TEXT("%s: \"%s\" and its outline are inside the bar"), *Where, *Piece.Text),
						 Drawn.Min.X >= Bar.Min.X - 0.01 && Drawn.Min.Y >= Bar.Min.Y - 0.01 && Drawn.Max.X <= Bar.Max.X + 0.01
							 && Drawn.Max.Y <= Bar.Max.Y + 0.01);
			}
			if (Placed.Num() == 2)
			{
				TestFalse(FString::Printf(TEXT("%s: the figures and the label do not meet"), *Where),
						  Meet(Placed[0].Box(), Placed[1].Box()));
				TestTrue(FString::Printf(TEXT("%s: the label is in the band"), *Where),
						 Placed[1].Box().Min.X >= Bar.Min.X + Bar.GetSize().X * (1.0 - Case.Band) - 0.01);
			}
			else if (FCString::Strlen(Case.Reserved) > 0)
			{
				TestTrue(FString::Printf(TEXT("%s: one line says both"), *Where),
						 Placed[0].Text.Contains(Case.Figures) && Placed[0].Text.Contains(Case.Reserved));
			}
		}
	}
	return true;
}

/**
 * THE FLOOR MAP AT 1920x1080 AND 100% IS WHAT IT WAS: a 756 pixel square, 24 pixels a cell, at a scale of 1. At 150%
 * its marks are larger (36 a cell) and its square is cut to stay clear of the skill bar, which grew. CONTROL: at 115%
 * nothing is cut, so the cut is not a constant smaller square. Prints "MAP AT 1080".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmHudScaleMapTest,
	"Cataclysm.HudScale.TheFloorMapAt1080IsTodaysAndIsCutOnlyWhenTheBarReachesIt",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmHudScaleMapTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmHudScaleTest;
	FKeepPlayerScale Keep;
	const FVector2D Screen(1920.0, 1080.0);
	for (const float Setting : {1.0f, 1.15f, 1.5f})
	{
		UCataclysmHudScale::SetPlayerScale(Setting);
		const FCataclysmFloorMapLayout Layout = UCataclysmFloorMap::LayoutFor(Screen);
		AddInfo(FString::Printf(TEXT("MAP AT 1080 at %.0f%%: scale %.3f, %.2f px a cell, a %.1f px square"),
								Setting * 100.0f, Layout.Scale, Layout.PxPerCell, Layout.HalfSide * 2.0f));
		TestEqual(FString::Printf(TEXT("at %.0f%%: drawn at the display's scale"), Setting * 100.0f), Layout.Scale,
				  Setting, Tolerance);
		TestEqual(FString::Printf(TEXT("at %.0f%%: a cell is 24 pixels times it"), Setting * 100.0f), Layout.PxPerCell,
				  24.0f * Setting, Tolerance);
		if (Setting < 1.3f)
		{
			TestEqual(FString::Printf(TEXT("at %.0f%%: the square is today's 756"), Setting * 100.0f),
					  Layout.HalfSide * 2.0f, 756.0f, 0.01f);
		}
		else
		{
			TestTrue(TEXT("at 150%: the square is cut below 756"), Layout.HalfSide * 2.0f < 756.0f);
			const float BarTop = static_cast<float>(
				UCataclysmSkillBar::BoxOriginFor(0, 1, 1920.0f, 1080.0f, Layout.Scale).Y);
			TestEqual(TEXT("at 150%: to end its marks and the room kept clear of the bar's edge"),
					  static_cast<float>(Layout.Centre.Y) + Layout.HalfSide
						  + (UCataclysmFloorMap::EdgeMarkReachPx() + UCataclysmFloorMap::ClearOfTheBarPx
							 + UCataclysmFloorMap::SkillBarEdgePx) * Layout.Scale,
					  BarTop, 0.01f);
		}
	}
	return true;
}

#endif // WITH_AUTOMATION_TESTS
