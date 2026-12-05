// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmTeams.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "Character/CataclysmPsychicConduitCharacter.h"
#include "Character/CataclysmPsykerBodyCharacter.h"
#include "Character/CataclysmPsykerCharacter.h"
#include "Character/CataclysmSoulAnchorCharacter.h"
#include "Engine/Engine.h"
#include "Engine/Font.h"
#include "Engine/World.h"
#include "Interface/CataclysmBossBar.h"
#include "Interface/CataclysmCombatOverlay.h"
#include "Interface/CataclysmCreaturePanel.h"
#include "Interface/CataclysmHUD.h"
#include "Misc/ScopeExit.h"
#include "Tests/CataclysmTestWorld.h"

/**
 * Tests for the boss strip: the one thin line at the top of the screen that replaced the boss bar and the creature
 * panel under it, after the owner played the Psyker fight on 2026-12-05 and said they "Basically blocks a third of the
 * arena from view". How tall it is with the real font, that the creature panel is not drawn for the boss or what its
 * fight raised, and that each of those creatures carries a bar over it from the moment it stands.
 *
 * MEASURED WITH THE FONT THE HUD DRAWS WITH. `ACataclysmHUD::MeasureTextCentred` asks the canvas, and the canvas
 * makes a line `GetMaxCharHeight` times the scale tall, truncated (`UCanvas::ClippedStrLen`). No canvas exists under
 * `-nullrhi`, so `CataclysmBossStripTest::LineHeight` asks the same font for the same figure.
 */
namespace CataclysmBossStripTest
{
	/** How tall the HUD makes one line of text at `RelativeScale`, or a negative figure with no font. */
	static float LineHeight(float RelativeScale)
	{
		const UFont* Font = GEngine ? GEngine->GetLargeFont() : nullptr;
		if (!Font)
		{
			return -1.0f;
		}
		return FMath::TruncToFloat(Font->GetMaxCharHeight() * RelativeScale * ACataclysmHUD::TextScale);
	}

	/**
	 * Where the bottom edge of the boss bar was before the strip, from development at 5d271079f: the creature panel's
	 * top margin of 24, padding 10, the name at relative scale 1.0, a gap of 6, the taller of a 20 px bar and the
	 * figures at 0.7, padding 10.
	 */
	static float OldBossBarBottom(float NameLine, float FiguresLine)
	{
		return 24.0f + 10.0f + NameLine + 6.0f + FMath::Max(20.0f, FiguresLine) + 10.0f;
	}

	/**
	 * How far the creature panel reached under that bar, with `Lines` lines under its health bar: a gap of 8, padding
	 * 14, the title at 1.0, a gap of 6, the taller of a 16 px bar and the figures at 0.7, each line with a gap of 6,
	 * padding 14.
	 */
	static float OldCreaturePanelHeight(float TitleLine, float SmallLine, int32 Lines)
	{
		return 8.0f + 14.0f + TitleLine + 6.0f + FMath::Max(16.0f, SmallLine) + Lines * (6.0f + SmallLine) + 14.0f;
	}

	/** The strip's bottom edge on a screen this size, with the real font. */
	static double StripBottom(const FVector2D& Viewport)
	{
		using Bar = UCataclysmBossBar;
		return Bar::BoxFor(Viewport, Bar::ContentHeightFor(LineHeight(Bar::StripTextScale))).Max.Y;
	}

	/**
	 * Whether `ACataclysmHUD::DrawOverheadBars` draws a bar over `Character`, by the same questions in the same order:
	 * a candidate, not one that draws none, a health to show, and the rule with whether a boss fight raised it.
	 */
	static bool BossStripDrawsABarOver(const AActor* Character)
	{
		float Health = 0.0f;
		float MaxHealth = 0.0f;
		float Shield = 0.0f;
		float MaxShield = 0.0f;
		if (!UCataclysmCombatOverlay::IsOverheadBarCandidate(Character, nullptr)
			|| UCataclysmCombatOverlay::DrawsNoHealthBar(Character)
			|| !UCataclysmCombatOverlay::VitalsOf(Character, Health, MaxHealth))
		{
			return false;
		}
		UCataclysmCombatOverlay::ShieldOf(Character, Shield, MaxShield);
		return UCataclysmCombatOverlay::ShouldShowBarFor(Health, MaxHealth, Shield, MaxShield,
														 UCataclysmBossBar::RaisedByTheFight(Character));
	}

	/** Whether `Character` is at its full health, which is the case these tests are about. */
	static bool BossStripUnhurt(const AActor* Character)
	{
		float Health = 0.0f;
		float MaxHealth = 0.0f;
		return UCataclysmCombatOverlay::VitalsOf(Character, Health, MaxHealth) && MaxHealth > 0.0f
			&& Health >= MaxHealth;
	}

	/** A creature on the monsters' side, spawned far off and moved, so two capsules never start inside each other. */
	template <typename T>
	static T* BossStripSpawn(UWorld* World, const FVector& Where, float Health)
	{
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		T* Actor = World->SpawnActor<T>(T::StaticClass(), FVector(30000.0f, 30000.0f, 0.0f), FRotator::ZeroRotator,
										Params);
		if (!Actor)
		{
			return nullptr;
		}
		Actor->SetGenericTeamId(UCataclysmTeams::IdFor(ECataclysmTeam::Monsters));
		Actor->SetHealth(Health);
		Actor->SetActorLocation(Where);
		return Actor;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmBossStripMeasuresTheOldLayout,
	"Cataclysm.BossStrip.TheOldBarAndPanelAreMeasuredWithTheRealFont",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmBossStripMeasuresTheOldLayout::RunTest(const FString&)
{
	using namespace CataclysmBossStripTest;

	// REPORTED, NOT ASSERTED: what the owner saw, in place of the plan's estimates. The layout is in unscaled pixels,
	// so the figures are the same at 1920x1080 and at the owner's 2560x1080; only the share of the height differs
	// from a shorter screen.
	const float Name = LineHeight(1.0f);
	const float Small = LineHeight(0.7f);
	if (!TestTrue(TEXT("set-up: the engine's large font is there to measure"), Name > 0.0f && Small > 0.0f))
	{
		return false;
	}
	const float BarBottom = OldBossBarBottom(Name, Small);
	AddInfo(FString::Printf(TEXT("BossStrip measurement: a line at 1.0 is %.0f px, at 0.7 %.0f px, at %.2f %.0f px"),
		Name, Small, UCataclysmBossBar::StripTextScale, LineHeight(UCataclysmBossBar::StripTextScale)));
	for (const int32 Lines : {0, 1, 5})
	{
		const float Bottom = BarBottom + OldCreaturePanelHeight(Name, Small, Lines);
		AddInfo(FString::Printf(
			TEXT("BossStrip measurement: old bar bottom %.0f px (%.1f%% of 1080); with the creature panel and %d lines"
				 " under its bar, %.0f px (%.1f%% of 1080)"),
			BarBottom, BarBottom / 10.8f, Lines, Bottom, Bottom / 10.8f));
	}
	AddInfo(FString::Printf(TEXT("BossStrip measurement: the strip's bottom %.0f px (%.1f%% of 1080)"),
		StripBottom(FVector2D(2560.0f, 1080.0f)), StripBottom(FVector2D(2560.0f, 1080.0f)) / 10.8));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmBossStripStaysWithinTheTarget,
	"Cataclysm.BossStrip.ItsBottomEdgeIsWithinTheTargetOnTheOwnersScreen",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmBossStripStaysWithinTheTarget::RunTest(const FString&)
{
	using namespace CataclysmBossStripTest;
	using Bar = UCataclysmBossBar;

	const float Strip = LineHeight(Bar::StripTextScale);
	if (!TestTrue(TEXT("set-up: the engine's large font is there to measure"), Strip > 0.0f))
	{
		return false;
	}

	// THE OWNER'S SCREEN IS 2560x1080; 1920x1080 is the common one. Unscaled pixels, so the same figure on both, and
	// on a 1280x720 screen too, where it is a larger share of the height.
	for (const FVector2D& Viewport : {FVector2D(2560.0f, 1080.0f), FVector2D(1920.0f, 1080.0f), FVector2D(1280.0f, 720.0f)})
	{
		const double Bottom = StripBottom(Viewport);
		TestTrue(FString::Printf(TEXT("**at %.0fx%.0f the strip's bottom edge, %.0f px, is within %.0f px**"), Viewport.X,
					 Viewport.Y, Bottom, Bar::TargetBottomPx),
			Bottom <= Bar::TargetBottomPx);
		TestTrue(TEXT("and below its own top, with its line of text inside it"),
			Bottom >= Bar::TopMarginPx + Bar::PaddingPx * 2.0f + Strip + Bar::LineGapPx + Bar::BarHeightPx - 0.01);
	}

	// CONTROL: the layout it replaced, through the same font, is past the target, so this test can fail.
	TestTrue(TEXT("**control: the old bar alone reached past the target**"),
		OldBossBarBottom(LineHeight(1.0f), LineHeight(0.7f)) > Bar::TargetBottomPx);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmBossStripStandsInForTheCreaturePanel,
	"Cataclysm.BossStrip.TheCreaturePanelIsNotDrawnForTheBossOrWhatItsFightRaised",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmBossStripStandsInForTheCreaturePanel::RunTest(const FString&)
{
	using namespace CataclysmBossStripTest;
	using Panel = UCataclysmCreaturePanel;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!World)
	{
		AddError(TEXT("could not make a world"));
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	ACataclysmPsykerCharacter* Boss = BossStripSpawn<ACataclysmPsykerCharacter>(World, FVector::ZeroVector, 100000.0f);
	ACataclysmEnemyCharacter* Anchor =
		BossStripSpawn<ACataclysmSoulAnchorCharacter>(World, FVector(1200.0f, 0.0f, 0.0f), 1000.0f);
	ACataclysmEnemyCharacter* Conduit =
		BossStripSpawn<ACataclysmPsychicConduitCharacter>(World, FVector(0.0f, 1200.0f, 0.0f), 1000.0f);
	ACataclysmEnemyCharacter* Body =
		BossStripSpawn<ACataclysmPsykerBodyCharacter>(World, FVector(-1200.0f, 0.0f, 0.0f), 1000.0f);
	ACataclysmEnemyCharacter* Other =
		BossStripSpawn<ACataclysmEnemyCharacter>(World, FVector(0.0f, -1200.0f, 0.0f), 1000.0f);
	if (!Boss || !Anchor || !Conduit || !Body || !Other)
	{
		AddError(TEXT("could not spawn the Psyker, its three kinds of creature and an ordinary one"));
		return false;
	}

	TestTrue(TEXT("**while the strip shows, no panel for the boss**"), Panel::SuppressedBy(true, Boss, Boss));
	TestTrue(TEXT("**nor for a Soul Anchor**"), Panel::SuppressedBy(true, Anchor, Boss));
	TestTrue(TEXT("**nor for a Psychic Conduit**"), Panel::SuppressedBy(true, Conduit, Boss));
	TestTrue(TEXT("**nor for a split body**"), Panel::SuppressedBy(true, Body, Boss));

	// CONTROLS: anything else is described as before, under the strip; and with no strip, everything is.
	TestFalse(TEXT("**control: an ordinary creature still gets its panel under the strip**"),
		Panel::SuppressedBy(true, Other, Boss));
	TestFalse(TEXT("**control: with no strip, the boss gets its panel**"), Panel::SuppressedBy(false, Boss, Boss));
	TestFalse(TEXT("control: with no strip, an anchor gets its panel"), Panel::SuppressedBy(false, Anchor, Boss));
	TestFalse(TEXT("control: nothing pointed at, nothing to stand in for"), Panel::SuppressedBy(true, nullptr, Boss));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmBossStripRaisedCreaturesCarryABar,
	"Cataclysm.BossStrip.EveryCreatureThePsykersFightRaisesCarriesABarFromTheMomentItStands",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmBossStripRaisedCreaturesCarryABar::RunTest(const FString&)
{
	using namespace CataclysmBossStripTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!World)
	{
		AddError(TEXT("could not make a world"));
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	ACataclysmPsykerCharacter* Boss = BossStripSpawn<ACataclysmPsykerCharacter>(World, FVector::ZeroVector, 100000.0f);
	ACataclysmEnemyCharacter* Other =
		BossStripSpawn<ACataclysmEnemyCharacter>(World, FVector(3000.0f, 3000.0f, 0.0f), 1000.0f);
	if (!Boss || !Other)
	{
		AddError(TEXT("could not spawn the Psyker and an ordinary creature"));
		return false;
	}

	// THE REAL FIGHT RAISES THEM: its anchors, its conduits, then its split.
	Boss->RaiseSoulAnchors();
	Boss->RaisePsychicConduits();
	const bool bSplit = Boss->BeginMirrorSplit();
	TArray<const AActor*> Raised;
	for (const TWeakObjectPtr<ACataclysmEnemyCharacter>& Anchor : Boss->SoulAnchors)
	{
		Raised.Add(Anchor.Get());
	}
	for (const TWeakObjectPtr<ACataclysmEnemyCharacter>& Conduit : Boss->PsychicConduits)
	{
		Raised.Add(Conduit.Get());
	}
	for (const TWeakObjectPtr<ACataclysmPsykerBodyCharacter>& Body : Boss->SplitBodies)
	{
		Raised.Add(Body.Get());
	}
	if (!TestTrue(TEXT("set-up: it split"), bSplit)
		|| !TestEqual(TEXT("set-up: every anchor, conduit and body it raised"), Raised.Num(),
			ACataclysmPsykerCharacter::SoulAnchorCount + ACataclysmPsykerCharacter::PsychicConduitCount
				+ ACataclysmPsykerCharacter::MirrorSplitBodyCount))
	{
		return false;
	}

	for (const AActor* Creature : Raised)
	{
		if (!TestTrue(TEXT("set-up: each is there and unhurt"), Creature != nullptr && BossStripUnhurt(Creature)))
		{
			return false;
		}
		TestTrue(FString::Printf(TEXT("**%s carries a bar over it at full health**"), *Creature->GetClass()->GetName()),
			BossStripDrawsABarOver(Creature));
	}

	// CONTROLS: an ordinary creature at full health carries none, as every creature did before; hurt, it does; and a
	// raised creature with no health left carries none, as no corpse does.
	if (!TestTrue(TEXT("set-up: the ordinary creature is unhurt"), BossStripUnhurt(Other)))
	{
		return false;
	}
	TestFalse(TEXT("**control: an ordinary creature at full health carries no bar**"), BossStripDrawsABarOver(Other));
	TestTrue(TEXT("control: and the old rule still shows one once it is hurt"),
		UCataclysmCombatOverlay::ShouldShowBarFor(500.0f, 1000.0f, 0.0f, 0.0f, /*bRaisedByTheFight=*/false));
	TestFalse(TEXT("**control: a raised creature with no health left carries none**"),
		UCataclysmCombatOverlay::ShouldShowBarFor(0.0f, 1000.0f, 0.0f, 0.0f, /*bRaisedByTheFight=*/true));
	TestFalse(TEXT("control: nor one with no health pool yet"),
		UCataclysmCombatOverlay::ShouldShowBarFor(0.0f, 0.0f, 0.0f, 0.0f, /*bRaisedByTheFight=*/true));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmBossStripCountsWhatStands,
	"Cataclysm.BossStrip.ItCountsTheFightsCreaturesStillStandingAndFitsWholeModifierNames",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmBossStripCountsWhatStands::RunTest(const FString&)
{
	using Bar = UCataclysmBossBar;

	TestEqual(TEXT("**three anchors**"), Bar::StandingCountText(3, 0, 0), FString(TEXT("3 anchors")));
	TestEqual(TEXT("**two**"), Bar::StandingCountText(2, 0, 0), FString(TEXT("2 anchors")));
	TestEqual(TEXT("**one, in the singular**"), Bar::StandingCountText(1, 0, 0), FString(TEXT("1 anchor")));
	TestEqual(TEXT("**none: no count at all**"), Bar::StandingCountText(0, 0, 0), FString());
	TestEqual(TEXT("**the conduits the same way**"), Bar::StandingCountText(0, 3, 0), FString(TEXT("3 conduits")));
	TestEqual(TEXT("one conduit"), Bar::StandingCountText(0, 1, 0), FString(TEXT("1 conduit")));
	TestEqual(TEXT("**the bodies**"), Bar::StandingCountText(0, 0, 3), FString(TEXT("3 bodies")));
	TestEqual(TEXT("one body"), Bar::StandingCountText(0, 0, 1), FString(TEXT("1 body")));
	TestEqual(TEXT("two kinds at once, in the fight's order"), Bar::StandingCountText(2, 0, 1),
		FString(TEXT("2 anchors, 1 body")));

	TestEqual(TEXT("**the name and the count on one line**"), Bar::NameLineFor(TEXT("The Psyker"), TEXT("2 anchors")),
		FString(TEXT("The Psyker - 2 anchors")));
	TestEqual(TEXT("**the name alone when nothing stands**"), Bar::NameLineFor(TEXT("The Psyker"), FString()),
		FString(TEXT("The Psyker")));

	// MODIFIER NAMES WHOLE OR NOT AT ALL: each costs the separator and its own width.
	TestEqual(TEXT("**as many as fit**"), Bar::ModifiersThatFit({40.0f, 40.0f, 40.0f}, 10.0f, 100.0f), 2);
	TestEqual(TEXT("exactly filling the room fits"), Bar::ModifiersThatFit({40.0f, 40.0f}, 10.0f, 100.0f), 2);
	TestEqual(TEXT("**and none past a name that does not fit, though a later one would**"),
		Bar::ModifiersThatFit({40.0f, 200.0f, 5.0f}, 10.0f, 100.0f), 1);
	TestEqual(TEXT("no room, none"), Bar::ModifiersThatFit({40.0f}, 10.0f, -5.0f), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmBossStripMarksStayInside,
	"Cataclysm.BossStrip.EveryPhaseMarkLiesInsideTheStrip",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmBossStripMarksStayInside::RunTest(const FString&)
{
	using namespace CataclysmBossStripTest;
	using Bar = UCataclysmBossBar;

	const float Text = LineHeight(Bar::StripTextScale);
	if (!TestTrue(TEXT("set-up: the engine's large font is there to measure"), Text > 0.0f))
	{
		return false;
	}

	// WHERE `ACataclysmHUD::DrawBossBar` PUTS THE BAR: under the line of text, across the strip inside its padding.
	const FBox2D Box = Bar::BoxFor(FVector2D(2560.0f, 1080.0f), Bar::ContentHeightFor(Text));
	const float InnerLeft = static_cast<float>(Box.Min.X) + Bar::PaddingPx;
	const float InnerWidth = static_cast<float>(Box.Max.X - Box.Min.X) - Bar::PaddingPx * 2.0f;
	const float BarTop = static_cast<float>(Box.Min.Y) + Bar::PaddingPx + Text + Bar::LineGapPx;

	const TArray<float> Marks = Bar::MarksFor(GetDefault<ACataclysmPsykerCharacter>()->PhaseHealthFractions);
	if (!TestEqual(TEXT("set-up: the Psyker's bar carries two marks"), Marks.Num(), 2))
	{
		return false;
	}
	for (const float Mark : Marks)
	{
		const float X = Bar::MarkXFor(InnerLeft, InnerWidth, Mark);
		TestTrue(TEXT("**each mark lies across the bar, never past its ends**"),
			X - Bar::MarkWidthPx * 0.5f >= InnerLeft && X + Bar::MarkWidthPx * 0.5f <= InnerLeft + InnerWidth);
	}
	TestTrue(TEXT("**a mark's top stays below the line of text**"),
		BarTop - Bar::MarkOverhangPx >= Box.Min.Y + Bar::PaddingPx + Text);
	TestTrue(TEXT("**and its bottom inside the strip**"),
		BarTop + Bar::BarHeightPx + Bar::MarkOverhangPx <= Box.Max.Y);
	TestTrue(TEXT("and it stands out of the bar, above and below"), Bar::MarkOverhangPx > 0.0f);
	return true;
}

#endif // WITH_AUTOMATION_TESTS
