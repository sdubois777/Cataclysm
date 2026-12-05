// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmTeams.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "Character/CataclysmGatekeeperCharacter.h"
#include "Character/CataclysmPsykerCharacter.h"
#include "Engine/World.h"
#include "Interface/CataclysmBossBar.h"
#include "Interface/CataclysmCreaturePanel.h"
#include "Misc/ScopeExit.h"
#include "Tests/CataclysmTestWorld.h"

/**
 * Tests for the boss bar at the top of the screen: what it shows, where its phase marks go, and that the creature
 * panel stands under it rather than over it. Issue #3037, slice S4. Every judgement is `UCataclysmBossBar`'s; no test
 * can watch the bar reach the screen under `-nullrhi`.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmBossBarMarksSitAtThePhaseThresholds,
	"Cataclysm.BossBar.ItsMarksSitWhereEachPhaseBegins",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmBossBarMarksSitAtThePhaseThresholds::RunTest(const FString&)
{
	using Bar = UCataclysmBossBar;

	TestEqual(TEXT("**the Psyker's bar is marked at 65% and 30%**"),
		Bar::MarksFor(GetDefault<ACataclysmPsykerCharacter>()->PhaseHealthFractions), TArray<float>{0.65f, 0.30f});
	TestEqual(TEXT("**the Gatekeeper's at its own two thresholds**"),
		Bar::MarksFor(GetDefault<ACataclysmGatekeeperCharacter>()->PhaseHealthFractions),
		TArray<float>{ACataclysmGatekeeperCharacter::SecondPhaseHealthFraction,
					  ACataclysmGatekeeperCharacter::ThirdPhaseHealthFraction});
	TestEqual(TEXT("a creature with no phases has no marks"), Bar::MarksFor({}).Num(), 0);
	TestEqual(TEXT("highest first, once each, and never at an end of the bar"),
		Bar::MarksFor({0.3f, 0.65f, 1.0f, 0.0f, 0.65f}), TArray<float>{0.65f, 0.3f});

	TestEqual(TEXT("**a mark at 65% is 65% of the way along the bar**"), Bar::MarkXFor(100.0f, 500.0f, 0.65f), 425.0f,
		0.001f);
	TestEqual(TEXT("the fill is the share of health left"), Bar::FillFor(250.0f, 1000.0f), 0.25f);
	TestEqual(TEXT("and never past full"), Bar::FillFor(1500.0f, 1000.0f), 1.0f);
	TestEqual(TEXT("nor anything with no maximum"), Bar::FillFor(10.0f, 0.0f), 0.0f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmBossBarShowsOnlyAStandingBoss,
	"Cataclysm.BossBar.ItShowsOnlyAStandingBoss",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmBossBarShowsOnlyAStandingBoss::RunTest(const FString&)
{
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!World)
	{
		AddError(TEXT("could not make a world"));
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	ACataclysmEnemyCharacter* Boss = World->SpawnActor<ACataclysmGatekeeperCharacter>(
		ACataclysmGatekeeperCharacter::StaticClass(), FVector::ZeroVector, FRotator::ZeroRotator);
	if (!Boss)
	{
		AddError(TEXT("could not spawn a Gatekeeper"));
		return false;
	}

	TestFalse(TEXT("**no boss, no bar**"), UCataclysmBossBar::ShouldShowFor(nullptr, 100.0f, 100.0f));
	TestTrue(TEXT("**a boss standing, a bar**"), UCataclysmBossBar::ShouldShowFor(Boss, 100.0f, 100.0f));
	TestFalse(TEXT("none with no health left"), UCataclysmBossBar::ShouldShowFor(Boss, 0.0f, 100.0f));
	TestFalse(TEXT("none with no maximum to show a share of"), UCataclysmBossBar::ShouldShowFor(Boss, 10.0f, 0.0f));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmBossBarSitsAtTheTopAboveTheCreaturePanel,
	"Cataclysm.BossBar.ItSitsAtTheTopMiddleAndTheCreaturePanelStandsUnderIt",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmBossBarSitsAtTheTopAboveTheCreaturePanel::RunTest(const FString&)
{
	using Bar = UCataclysmBossBar;
	using Panel = UCataclysmCreaturePanel;

	const FVector2D Viewport(1920.0f, 1080.0f);
	const FBox2D Box = Bar::BoxFor(Viewport, 60.0f);

	TestEqual(TEXT("**at the top, where the creature panel's top is**"), Box.Min.Y, double(Panel::TopMarginPx));
	TestEqual(TEXT("**centred**"), (Box.Min.X + Box.Max.X) * 0.5, 960.0, 0.01);
	TestEqual(TEXT("**as wide as the creature panel at its narrowest, so the empire line beside it stays clear**"),
		Box.Max.X - Box.Min.X, 1920.0 * Panel::MinimumWidthShare, 0.01);
	TestEqual(TEXT("as tall as its contents and padding"), Box.Max.Y - Box.Min.Y, 60.0 + Bar::PaddingPx * 2.0, 0.01);

	// THE CREATURE PANEL UNDER IT, NEVER OVER IT, while the bar shows; at the top as before while it does not.
	const FBox2D Under = Panel::PanelBoxFor(Viewport, 120.0f, 90.0f, Bar::CreaturePanelTopBelow(Box));
	TestTrue(TEXT("**while the bar shows, the creature panel's top is below the bar's bottom**"), Under.Min.Y > Box.Max.Y);
	TestEqual(TEXT("and only the position moved, not the size"), Under.Max.Y - Under.Min.Y,
		Panel::PanelBoxFor(Viewport, 120.0f, 90.0f).Max.Y - Panel::PanelBoxFor(Viewport, 120.0f, 90.0f).Min.Y, 0.01);
	TestEqual(TEXT("**with no bar, the panel is at the top as it always was**"),
		Panel::PanelBoxFor(Viewport, 120.0f, 90.0f).Min.Y, double(Panel::TopMarginPx));

	TestTrue(TEXT("never off the left of a narrow screen"), Bar::BoxFor(FVector2D(300.0f, 200.0f), 60.0f).Min.X >= 0.0);
	return true;
}

#endif // WITH_AUTOMATION_TESTS
