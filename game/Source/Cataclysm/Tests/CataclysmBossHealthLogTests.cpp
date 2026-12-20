// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "Character/CataclysmEnemyModifiers.h"
#include "Dungeon/CataclysmDungeonGameMode.h"
#include "Interface/CataclysmCreaturePanel.h"
#include "Engine/World.h"
#include "Misc/OutputDeviceRedirector.h"
#include "Misc/ScopeExit.h"
#include "Tests/CataclysmTestWorld.h"

/**
 * The log lines added after the owner's seventh play of the Psyker's fight, 2026-12-06. The owner saw the boss bar
 * refill during a Psychic Nova, and the log could not say whether its health had: it wrote no health but the phase
 * line's. The coordinating session asked for three lines, so the next fight settles it:
 *
 *   1. A boss's health on every phase change, and every 5 s while it is in combat (`BossHealthLine`).
 *   2. A warning when `ApplyStartingAttributes`, which writes health again, runs after an enemy's first frame in combat,
 *      naming the setter that called it.
 *   3. On a boss carrying Relentless, the health its regeneration restored in each 5 s window.
 *   4. The creature panel under the boss strip: each creature it takes up, and each time it is hidden for one.
 *
 * The frame is driven by hand (`NoteCombatFrame`), because no automation test ticks a world;
 * `tools/tests/test_boss_health_lines.py` checks `Tick` calls it.
 */
namespace CataclysmBossHealthLogTest
{
	/** Every LogCataclysm line written while this is alive that holds `Needle`, with its verbosity. */
	struct FHealthLineCapture : public FOutputDevice
	{
		explicit FHealthLineCapture(const TCHAR* InNeedle) : Needle(InNeedle)
		{
			if (GLog)
			{
				GLog->AddOutputDevice(this);
			}
		}

		virtual ~FHealthLineCapture()
		{
			if (GLog)
			{
				GLog->RemoveOutputDevice(this);
			}
		}

		virtual void Serialize(const TCHAR* Text, ELogVerbosity::Type Verbosity, const class FName& Category) override
		{
			const FString Line(Text);
			if (Category == FName(TEXT("LogCataclysm")) && Line.Contains(Needle))
			{
				Lines.Add(Line);
				Verbosities.Add(Verbosity);
			}
		}

		/** The lines so far, after the log has been flushed. */
		const TArray<FString>& Read()
		{
			if (GLog)
			{
				GLog->Flush();
			}
			return Lines;
		}

		FString Needle;
		TArray<FString> Lines;
		TArray<ELogVerbosity::Type> Verbosities;
	};

	/** An enemy at `Rung` with a designed maximum health of 1,000 before its rarity scales it. */
	ACataclysmEnemyCharacter* EnemyAt(UWorld* World, int32 Rung, const FVector& At)
	{
		FActorSpawnParameters Spawn;
		Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		ACataclysmEnemyCharacter* Enemy = World->SpawnActor<ACataclysmEnemyCharacter>(
			ACataclysmEnemyCharacter::StaticClass(), At, FRotator::ZeroRotator, Spawn);
		if (Enemy)
		{
			Enemy->SetRarityStep(Rung);
			Enemy->SetHealth(1000.0f);
		}
		return Enemy;
	}

	float Read(const ACataclysmEnemyCharacter* Enemy, const FGameplayAttribute& Attribute)
	{
		const UAbilitySystemComponent* Its = Enemy->GetAbilitySystemComponent();
		return Its ? Its->GetNumericAttribute(Attribute) : 0.0f;
	}

	/** "health H of M", as the line writes it, from the attributes now. */
	FString HealthFigures(const ACataclysmEnemyCharacter* Enemy)
	{
		return FString::Printf(TEXT("health %.0f of %.0f"), Read(Enemy, UCataclysmVitalAttributeSet::GetHealthAttribute()),
							   Read(Enemy, UCataclysmVitalAttributeSet::GetMaxHealthAttribute()));
	}
}

// --------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmBossWritesItsHealthEveryFiveSecondsInCombat,
	"Cataclysm.BossHealthLog.ABossWritesItsHealthOnItsFirstFrameInCombatAndEveryFiveSecondsAfter",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmBossWritesItsHealthEveryFiveSecondsInCombat::RunTest(const FString&)
{
	using namespace CataclysmBossHealthLogTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("set-up: a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	ACataclysmEnemyCharacter* Boss = EnemyAt(World, ACataclysmDungeonGameMode::CataclysmBossRung, FVector(0.0, 0.0, 100.0));
	ACataclysmEnemyCharacter* Herald =
		EnemyAt(World, ACataclysmEnemyCharacter::FirstBossRarityStep - 1, FVector(800.0, 0.0, 100.0));
	if (!TestNotNull(TEXT("set-up: a boss"), Boss) || !TestNotNull(TEXT("set-up: a creature below the boss rungs"), Herald)
		|| !TestTrue(TEXT("set-up: the boss is a boss"), Boss->IsBoss()) || !TestFalse(TEXT("set-up: and the other is not"), Herald->IsBoss()))
	{
		return false;
	}

	FHealthLineCapture Capture(TEXT("BOSS HEALTH"));

	TestFalse(TEXT("**nothing out of combat**"), Boss->NoteCombatFrame(10.0f, /*bInCombat=*/false));
	TestTrue(TEXT("**a line on its first frame in combat**"), Boss->NoteCombatFrame(10.0f, true));
	TestFalse(TEXT("**none 4.9 s later**"), Boss->NoteCombatFrame(14.9f, true));
	TestTrue(TEXT("**one 5 s later**"), Boss->NoteCombatFrame(15.0f, true));
	TestFalse(TEXT("**none out of combat however long after**"), Boss->NoteCombatFrame(30.0f, false));
	TestFalse(TEXT("**none below the boss rungs**"), Herald->NoteCombatFrame(10.0f, true));

	const TArray<FString> Lines = Capture.Read();
	if (!TestEqual(TEXT("**two lines, both the boss's**"), Lines.Num(), 2))
	{
		return false;
	}
	AddInfo(Lines[0]);
	for (const FString& Line : Lines)
	{
		TestTrue(TEXT("**it says why it was written**"), Line.Contains(TEXT("BOSS HEALTH (every 5 s in combat)")));
		TestTrue(TEXT("**it names the boss**"), Line.Contains(GetNameSafe(Boss)));
		TestTrue(TEXT("**its phase**"), Line.Contains(TEXT("in phase 1 of")));
		TestTrue(TEXT("**its health and maximum**"), Line.Contains(HealthFigures(Boss)));
		TestTrue(TEXT("**at 100.0%**"), Line.Contains(TEXT(", 100.0%")));
	}
	return true;
}

// --------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmBossWritesItsHealthOnAPhaseChange,
	"Cataclysm.BossHealthLog.ABossWritesItsHealthOnAPhaseChange",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmBossWritesItsHealthOnAPhaseChange::RunTest(const FString&)
{
	using namespace CataclysmBossHealthLogTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("set-up: a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	ACataclysmEnemyCharacter* Boss = EnemyAt(World, ACataclysmDungeonGameMode::CataclysmBossRung, FVector(0.0, 0.0, 100.0));
	if (!TestNotNull(TEXT("set-up: a boss"), Boss))
	{
		return false;
	}
	Boss->PhaseHealthFractions = {0.65f};
	const float MaxHealth = Read(Boss, UCataclysmVitalAttributeSet::GetMaxHealthAttribute());

	FHealthLineCapture Capture(TEXT("BOSS HEALTH"));
	// TO 60%: written as the base, which may already move the phase through `HealthChanged`; asked again, which moves
	// it if that did not. Either way one phase change, one line.
	Boss->GetAbilitySystemComponent()->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetHealthAttribute(),
															   MaxHealth * 0.6f);
	Boss->RefreshPhase();
	if (!TestEqual(TEXT("set-up: in phase 2"), Boss->PhaseReached, 2))
	{
		return false;
	}
	const TArray<FString> Lines = Capture.Read();
	if (!TestEqual(TEXT("**one line for the one phase change**"), Lines.Num(), 1))
	{
		return false;
	}
	AddInfo(Lines[0]);
	TestTrue(TEXT("**it says why it was written**"), Lines[0].Contains(TEXT("BOSS HEALTH (phase change)")));
	TestTrue(TEXT("**the phase it entered**"), Lines[0].Contains(TEXT("in phase 2 of 2")));
	TestTrue(TEXT("**its health and maximum**"), Lines[0].Contains(HealthFigures(Boss)));
	TestTrue(TEXT("**at 60.0%**"), Lines[0].Contains(TEXT(", 60.0%")));
	return true;
}

// --------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmCreatureBelowTheBossRungsWritesNoHealthLineOnAPhaseChange,
	"Cataclysm.BossHealthLog.ACreatureBelowTheBossRungsWritesNoHealthLineWhenItsPhaseChanges",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmCreatureBelowTheBossRungsWritesNoHealthLineOnAPhaseChange::RunTest(const FString&)
{
	using namespace CataclysmBossHealthLogTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("set-up: a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	// THE CONTROL FOR `ABossWritesItsHealthOnAPhaseChange`: the same phase change, one rung below the bosses. Without it a
	// condition that wrote the line for every creature, or for every creature but a boss, would pass that test's half.
	ACataclysmEnemyCharacter* Herald =
		EnemyAt(World, ACataclysmEnemyCharacter::FirstBossRarityStep - 1, FVector(0.0, 0.0, 100.0));
	if (!TestNotNull(TEXT("set-up: a creature below the boss rungs"), Herald)
		|| !TestFalse(TEXT("set-up: it is not a boss"), Herald->IsBoss()))
	{
		return false;
	}
	Herald->PhaseHealthFractions = {0.65f};
	const float MaxHealth = Read(Herald, UCataclysmVitalAttributeSet::GetMaxHealthAttribute());

	FHealthLineCapture Capture(TEXT("BOSS HEALTH"));
	Herald->GetAbilitySystemComponent()->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetHealthAttribute(),
																 MaxHealth * 0.6f);
	Herald->RefreshPhase();
	// ITS PHASE DID CHANGE, so the absence below is about the line and not about a phase that never moved.
	if (!TestEqual(TEXT("set-up: in phase 2"), Herald->PhaseReached, 2))
	{
		return false;
	}
	TestEqual(TEXT("**no boss health line for a creature below the boss rungs**"), Capture.Read().Num(), 0);
	return true;
}

// --------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmStartingAttributesInCombatWarn,
	"Cataclysm.BossHealthLog.StartingAttributesWrittenAfterTheFirstFrameInCombatWarnAndNameTheSetter",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmStartingAttributesInCombatWarn::RunTest(const FString&)
{
	using namespace CataclysmBossHealthLogTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("set-up: a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	// ANY ENEMY, NOT ONLY A BOSS: the coordinating session asked for it "on an enemy".
	ACataclysmEnemyCharacter* Enemy = EnemyAt(World, 0, FVector(0.0, 0.0, 100.0));
	if (!TestNotNull(TEXT("set-up: an enemy"), Enemy))
	{
		return false;
	}
	FHealthLineCapture Capture(TEXT("ApplyStartingAttributes ran from"));

	// CONTROL: BEFORE ITS FIRST FRAME IN COMBAT, a setter is set-up and says nothing.
	Enemy->SetArmour(10.0f);
	TestEqual(TEXT("**no warning before combat**"), Capture.Read().Num(), 0);

	Enemy->NoteCombatFrame(1.0f, /*bInCombat=*/true);
	Enemy->SetArmour(20.0f);
	const TArray<FString> Lines = Capture.Read();
	if (!TestEqual(TEXT("**one warning after its first frame in combat**"), Lines.Num(), 1))
	{
		return false;
	}
	AddInfo(Lines[0]);
	TestTrue(TEXT("**at Warning**"), Capture.Verbosities[0] == ELogVerbosity::Warning);
	TestTrue(TEXT("**it names the enemy**"), Lines[0].Contains(GetNameSafe(Enemy)));
	TestTrue(TEXT("**and the setter that called it**"), Lines[0].Contains(TEXT("ran from SetArmour after its first frame in combat")));
	TestTrue(TEXT("**and its health before it**"), Lines[0].Contains(HealthFigures(Enemy)));
	return true;
}

// --------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmThrallRewriteInCombatDoesNotWarn,
	"Cataclysm.BossHealthLog.AThrallsFiguresRewrittenKeepingHealthInCombatDoNotWarnButAnotherSetterStillDoes",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The rewrite a thrall takes when its commander's level or minion health moves (`RewriteCommandedFiguresKeepingHealth`,
 * the minions-update-live slice, step 3) puts health back itself, so after its first frame in combat it does not warn.
 * The coordinating session's ruling of 2026-12-20. CONTROL: the rewrite did write its figures, and on the same enemy
 * another setter still warns.
 */
bool FCataclysmThrallRewriteInCombatDoesNotWarn::RunTest(const FString&)
{
	using namespace CataclysmBossHealthLogTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("set-up: a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	ACataclysmEnemyCharacter* Enemy = EnemyAt(World, 0, FVector(0.0, 0.0, 100.0));
	if (!TestNotNull(TEXT("set-up: an enemy"), Enemy))
	{
		return false;
	}
	FHealthLineCapture Capture(TEXT("ApplyStartingAttributes ran from"));
	Enemy->NoteCombatFrame(1.0f, /*bInCombat=*/true);

	const float Raised = Enemy->GetStartingMaxHealth() + 100.0f;
	Enemy->RewriteCommandedFiguresKeepingHealth(Raised, -1.0f, -1.0f, 1.0f);
	TestEqual(TEXT("CONTROL: the rewrite wrote its figures"), Enemy->GetStartingMaxHealth(), Raised, 0.01f);
	TestEqual(TEXT("**no warning from the rewrite after its first frame in combat**"), Capture.Read().Num(), 0);

	Enemy->SetArmour(20.0f);
	const TArray<FString> Lines = Capture.Read();
	if (!TestEqual(TEXT("CONTROL: another setter on the same enemy still warns"), Lines.Num(), 1))
	{
		return false;
	}
	TestTrue(TEXT("CONTROL: and names that setter"), Lines[0].Contains(TEXT("ran from SetArmour after its first frame in combat")));
	return true;
}

// --------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmRelentlessBossSaysWhatItRestored,
	"Cataclysm.BossHealthLog.ARelentlessBossSaysWhatItsRegenerationRestoredInEachWindow",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmRelentlessBossSaysWhatItRestored::RunTest(const FString&)
{
	using namespace CataclysmBossHealthLogTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("set-up: a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	ACataclysmEnemyCharacter* Boss = EnemyAt(World, ACataclysmDungeonGameMode::CataclysmBossRung, FVector(0.0, 0.0, 100.0));
	if (!TestNotNull(TEXT("set-up: a boss"), Boss))
	{
		return false;
	}
	Boss->ModifierRows.Add(FName(UCataclysmEnemyModifiers::RelentlessRow));
	Boss->ApplyStartingAttributes(TEXT("the test's set-up"));
	const float MaxHealth = Read(Boss, UCataclysmVitalAttributeSet::GetMaxHealthAttribute());
	const float Designed = MaxHealth * UCataclysmEnemyModifiers::RelentlessHealthPerSecondShare;
	TestEqual(TEXT("set-up: Relentless gives it 0.5% of its maximum a second"),
			  Read(Boss, UCataclysmVitalAttributeSet::GetHealthRegenAttribute()), Designed, 0.01f);

	// HALF ITS HEALTH, SO THERE IS ROOM TO REGENERATE, then a window of 5 s of its own regeneration timer.
	Boss->GetAbilitySystemComponent()->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetHealthAttribute(),
															   MaxHealth * 0.5f);
	FHealthLineCapture Capture(TEXT("RELENTLESS:"));
	const float Start = static_cast<float>(World->GetTimeSeconds());
	Boss->NoteCombatFrame(Start, /*bInCombat=*/true);
	TestEqual(TEXT("**the first health line only starts the window**"), Capture.Read().Num(), 0);
	const float HealthBefore = Read(Boss, UCataclysmVitalAttributeSet::GetHealthAttribute());
	CataclysmTestWorld::RunClock(World, ACataclysmEnemyCharacter::BossHealthLineIntervalSeconds);
	const float Restored = Read(Boss, UCataclysmVitalAttributeSet::GetHealthAttribute()) - HealthBefore;
	AddInfo(FString::Printf(TEXT("its regeneration timer restored %.1f health in 5 s; 0.5%% of its maximum for 5 s is %.1f"),
							Restored, Designed * ACataclysmEnemyCharacter::BossHealthLineIntervalSeconds));

	TestTrue(TEXT("**the next health line, 5 s on, is written**"),
			 Boss->NoteCombatFrame(static_cast<float>(World->GetTimeSeconds()), true));
	const TArray<FString> Lines = Capture.Read();
	if (!TestEqual(TEXT("**with one Relentless line**"), Lines.Num(), 1))
	{
		return false;
	}
	AddInfo(Lines[0]);
	TestTrue(TEXT("**it names the boss**"), Lines[0].Contains(GetNameSafe(Boss)));
	TestTrue(TEXT("**it says what its regeneration restored, as the health moved**"),
			 Lines[0].Contains(FString::Printf(TEXT("regenerated %.0f health in the last 5.0 s"), Restored)));
	TestTrue(TEXT("**and what it is meant to restore a second**"),
			 Lines[0].Contains(FString::Printf(TEXT("of its maximum health a second is %.0f"), Designed)));
	// THE SHARE TO ONE DECIMAL PLACE, since the owner's 0.5% of 2026-12-16: a whole number would print 0% or 1%.
	TestTrue(TEXT("**and the share it is meant to restore, as 0.5%**"),
			 Lines[0].Contains(TEXT("0.5% of its maximum health a second")));
	return true;
}

// --------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmCreaturePanelLogsEachChangeOnce,
	"Cataclysm.BossHealthLog.TheCreaturePanelLogsEachCreatureItTakesUpAndEachHidingOnce",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmCreaturePanelLogsEachChangeOnce::RunTest(const FString&)
{
	using namespace CataclysmBossHealthLogTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("set-up: a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	const ACataclysmEnemyCharacter* First = EnemyAt(World, 0, FVector(0.0, 0.0, 100.0));
	const ACataclysmEnemyCharacter* Second = EnemyAt(World, 0, FVector(800.0, 0.0, 100.0));
	if (!TestNotNull(TEXT("set-up: a creature"), First) || !TestNotNull(TEXT("set-up: another"), Second))
	{
		return false;
	}

	TestTrue(TEXT("the first creature the panel takes up is written"),
			 UCataclysmCreaturePanel::LogsAChange(nullptr, false, First, false));
	TestFalse(TEXT("the same creature on the next frame is not"),
			  UCataclysmCreaturePanel::LogsAChange(First, false, First, false));
	TestTrue(TEXT("another creature is"), UCataclysmCreaturePanel::LogsAChange(First, false, Second, false));
	TestTrue(TEXT("the same creature hidden under the boss strip is"),
			 UCataclysmCreaturePanel::LogsAChange(Second, false, Second, true));
	TestFalse(TEXT("and still hidden on the next frame is not"),
			  UCataclysmCreaturePanel::LogsAChange(Second, true, Second, true));
	TestTrue(TEXT("and shown again is"), UCataclysmCreaturePanel::LogsAChange(Second, true, Second, false));
	TestFalse(TEXT("CONTROL: no creature described writes nothing"),
			  UCataclysmCreaturePanel::LogsAChange(First, false, nullptr, false));
	return true;
}

// --------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmCreaturePanelLineSaysWhatItDescribes,
	"Cataclysm.BossHealthLog.TheCreaturePanelLineGivesTheNameHealthAndWhetherItIsTheBoss",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmCreaturePanelLineSaysWhatItDescribes::RunTest(const FString&)
{
	const FString Shown = UCataclysmCreaturePanel::LogLineFor(TEXT("Soul Anchor"), 750.0f, 1000.0f, false, false);
	TestEqual(TEXT("a creature described"), Shown,
			  FString(TEXT("CREATURE PANEL: now describing Soul Anchor: health 750 of 1000, 75.0%; it is not the boss.")));

	const FString Hidden = UCataclysmCreaturePanel::LogLineFor(TEXT("Psyker"), 163679.0f, 251814.0f, true, true);
	TestTrue(TEXT("hidden for the boss: says it is hidden"),
			 Hidden.StartsWith(TEXT("CREATURE PANEL: hidden, because the boss strip stands in for Psyker:")));
	TestTrue(TEXT("hidden for the boss: its health and maximum"), Hidden.Contains(TEXT("health 163679 of 251814, 65.0%")));
	TestTrue(TEXT("hidden for the boss: and that it is the boss"), Hidden.EndsWith(TEXT("it is the boss.")));

	TestTrue(TEXT("a creature with no name is still named"),
			 UCataclysmCreaturePanel::LogLineFor(FString(), 1.0f, 2.0f, false, false)
				 .Contains(UCataclysmCreaturePanel::UnnamedCreature));
	return true;
}

#endif // WITH_AUTOMATION_TESTS
