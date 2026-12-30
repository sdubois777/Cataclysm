// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "Character/CataclysmBodySlide.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "Components/SkeletalMeshComponent.h"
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

// --------------------------------------------------------------------------

/**
 * The owner, 2026-12-27, of the fight against War's last boss: "he glitched out and went invisible". The log of that
 * fight could not say how. From 2026-12-30 a boss in combat measures where its body is and whether it is seen, and
 * says so at once when that is not as it should be.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmBossBodyFaultsAreNamed,
	"Cataclysm.BossHealthLog.WhatIsWrongWithABosssBodyIsNamedAndASlideAloneIsNotWrong",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmBossBodyFaultsAreNamed::RunTest(const FString&)
{
	using FSeen = ACataclysmEnemyCharacter::FBodySeen;
	using FBoss = ACataclysmEnemyCharacter;

	TestTrue(TEXT("**a body where it should be has nothing wrong**"), FBoss::WhatIsWrongWith(FSeen()).IsEmpty());

	FSeen Hidden;
	Hidden.bActorHidden = true;
	TestTrue(TEXT("**a hidden actor is named**"), FBoss::WhatIsWrongWith(Hidden).Contains(TEXT("the actor is hidden")));

	FSeen MeshHidden;
	MeshHidden.bMeshHidden = true;
	TestTrue(TEXT("**a hidden mesh is named**"), FBoss::WhatIsWrongWith(MeshHidden).Contains(TEXT("its mesh is hidden")));

	FSeen Tiny;
	Tiny.SmallestScale = 0.0f;
	TestTrue(TEXT("**a mesh scaled to nothing is named**"), FBoss::WhatIsWrongWith(Tiny).Contains(TEXT("its mesh is scaled to 0.000")));

	FSeen NoFloor;
	NoFloor.bFloorFound = false;
	TestTrue(TEXT("**no floor under it is named, with how far it was looked for**"),
			 FBoss::WhatIsWrongWith(NoFloor).Contains(TEXT("no floor is within 50 m under or over its feet")));

	FSeen Sunk;
	Sunk.FeetOverTheFloorCm = -120.0f;
	TestTrue(TEXT("**feet in the floor are named, with how deep**"),
			 FBoss::WhatIsWrongWith(Sunk).Contains(TEXT("its feet are 120 cm in the floor")));
	Sunk.FeetOverTheFloorCm = -FBoss::BossBodySunkCm;
	TestTrue(TEXT("feet 30 cm in the floor are not yet sunk"), FBoss::WhatIsWrongWith(Sunk).IsEmpty());
	Sunk.FeetOverTheFloorCm = -800.0f;
	TestTrue(TEXT("**feet 8 m under the floor are named as that, and not as no floor**"),
			 FBoss::WhatIsWrongWith(Sunk).Contains(TEXT("its feet are 800 cm in the floor")));
	Sunk.FeetOverTheFloorCm = FBoss::BossBodyHighCm;
	TestTrue(TEXT("a body 3 m in the air over the floor is not wrong: a leap or a heave"), FBoss::WhatIsWrongWith(Sunk).IsEmpty());
	Sunk.FeetOverTheFloorCm = 900.0f;
	TestTrue(TEXT("**feet 9 m over the floor are named as that, and not as no floor**"),
			 FBoss::WhatIsWrongWith(Sunk).Contains(TEXT("its feet are 900 cm over the floor")));

	FSeen Astray;
	Astray.AstrayCm = 300.0f;
	TestTrue(TEXT("**a drawn body away from its capsule is named, with how far**"),
			 FBoss::WhatIsWrongWith(Astray).Contains(TEXT("its drawn body lies 300 cm from where it rests on its capsule")));
	Astray.AstrayCm = FBoss::BossBodyAstrayCm;
	TestTrue(TEXT("half a metre is not yet astray"), FBoss::WhatIsWrongWith(Astray).IsEmpty());

	// A BODY LEFT TILTED TURNS ROUND ITS FEET, where it is measured, so it lies 0 cm away.
	FSeen Tilted;
	Tilted.TurnedDegrees = 84.0f;
	TestTrue(TEXT("**a drawn body left turned is named, with how far**"),
			 FBoss::WhatIsWrongWith(Tilted).Contains(TEXT("its drawn body is turned 84 degrees from how it rests on its capsule")));
	Tilted.TurnedDegrees = FBoss::BossBodyTurnedDegrees;
	TestTrue(TEXT("20 degrees are not yet turned"), FBoss::WhatIsWrongWith(Tilted).IsEmpty());

	// DRAWN TOO SMALL OR TOO LARGE by its bones, with nothing hidden and the mesh's own scale at 1.
	FSeen Shrunk;
	Shrunk.SizePercent = 0.0f;
	TestTrue(TEXT("**a body whose bones are drawn at nothing is named**"),
			 FBoss::WhatIsWrongWith(Shrunk).Contains(TEXT("its drawn body is 0 % of its size")));
	Shrunk.SizePercent = 300.0f;
	TestTrue(TEXT("**and one drawn at three times its size**"),
			 FBoss::WhatIsWrongWith(Shrunk).Contains(TEXT("its drawn body is 300 % of its size")));
	Shrunk.SizePercent = FBoss::BossBodySmallPercent;
	TestTrue(TEXT("half its size is not yet wrong"), FBoss::WhatIsWrongWith(Shrunk).IsEmpty());
	Shrunk.SizePercent = FBoss::BossBodyLargePercent;
	TestTrue(TEXT("nor twice"), FBoss::WhatIsWrongWith(Shrunk).IsEmpty());

	// THE MIDDLE ONE OF ITS BONES: a root with a pelvis, a spine, a head and a weapon. Made at 1, the weapon at 2.
	const TArray<int32> Parents = {-1, 0, 1, 2, 2};
	TArray<FTransform> MadeIn;
	MadeIn.Init(FTransform::Identity, 5);
	MadeIn[4].SetScale3D(FVector(2.0));
	TArray<FTransform> Drawn;
	Drawn.Init(FTransform::Identity, 5);
	Drawn[4].SetScale3D(FVector(2.0));
	TestEqual(TEXT("**as it was made it is 100 % of its size**"), FBoss::BonesSizePercent(Drawn, MadeIn, Parents), 100.0f, 0.01f);
	Drawn[4].SetScale3D(FVector::ZeroVector);
	TestEqual(TEXT("**a weapon a clip scales away does not make the body small**"), FBoss::BonesSizePercent(Drawn, MadeIn, Parents),
			  100.0f, 0.01f);
	for (int32 Bone = 1; Bone < 5; ++Bone)
	{
		// SCALED AT THE PELVIS: in the body's space every bone under it carries that scale.
		Drawn[Bone].SetScale3D(FVector(0.1) * MadeIn[Bone].GetScale3D());
	}
	TestEqual(TEXT("**a body a clip scales at its pelvis is 10 % of its size**"), FBoss::BonesSizePercent(Drawn, MadeIn, Parents),
			  10.0f, 0.01f);
	TestEqual(TEXT("a body without bones is 100 %"), FBoss::BonesSizePercent(TConstArrayView<FTransform>(), TConstArrayView<FTransform>(), TConstArrayView<int32>()), 100.0f);

	// THE MIDDLE OF ITS BONES AGAINST WHERE THE BODY WAS MADE WITH IT: the same five, the pelvis 100 cm up, the spine 30
	// over it, the head and the weapon 40 over that. A CLIP THAT LIFTS THE ROOT lifts every bone and leaves the
	// component on its capsule, which is how War's last boss was lost (Greystone's `Ability_Ultimate`, 39 m).
	TArray<FTransform> MadeAt;
	MadeAt.Init(FTransform::Identity, 5);
	MadeAt[1].SetLocation(FVector(0.0, 0.0, 100.0));
	MadeAt[2].SetLocation(FVector(0.0, 0.0, 30.0));
	MadeAt[3].SetLocation(FVector(0.0, 0.0, 40.0));
	MadeAt[4].SetLocation(FVector(40.0, 0.0, 0.0));
	TArray<FTransform> DrawnAt;
	DrawnAt.Init(FTransform::Identity, 5);
	DrawnAt[1].SetLocation(FVector(0.0, 0.0, 100.0));
	DrawnAt[2].SetLocation(FVector(0.0, 0.0, 130.0));
	DrawnAt[3].SetLocation(FVector(0.0, 0.0, 170.0));
	DrawnAt[4].SetLocation(FVector(40.0, 0.0, 130.0));
	TestEqual(TEXT("**drawn as it was made, the middle of its bones is where it was made**"),
			  FBoss::BonesMiddleAwayCm(DrawnAt, MadeAt, Parents), 0.0f, 0.01f);
	DrawnAt[4].SetLocation(FVector(40.0, 300.0, 130.0));
	TestEqual(TEXT("**a weapon swung 3 m wide moves the middle of five bones 60 cm**"),
			  FBoss::BonesMiddleAwayCm(DrawnAt, MadeAt, Parents), 60.0f, 0.01f);
	DrawnAt[4].SetLocation(FVector(40.0, 0.0, 130.0));
	for (FTransform& Bone : DrawnAt)
	{
		Bone.AddToTranslation(FVector(0.0, 0.0, 3944.0));
	}
	TestEqual(TEXT("**a root a clip lifts 39.44 m takes the middle with it, whole**"),
			  FBoss::BonesMiddleAwayCm(DrawnAt, MadeAt, Parents), 3944.0f, 0.01f);
	TestEqual(TEXT("a body without bones is 0 cm away"),
			  FBoss::BonesMiddleAwayCm(TConstArrayView<FTransform>(), TConstArrayView<FTransform>(), TConstArrayView<int32>()), 0.0f);
	FSeen Lifted;
	Lifted.BonesAwayCm = 9820.0f;
	Lifted.SmallestScale = 2.49f;
	TestTrue(TEXT("**bones a clip has taken away are named, with how far in the world**"),
			 FBoss::WhatIsWrongWith(Lifted).Contains(TEXT("the middle of its drawn bones is 9820 cm from where its body was made with it")));
	TestTrue(TEXT("**that kind alone**"), FBoss::KindsWrongWith(Lifted) == FBoss::BodyBonesAway);
	Lifted.BonesAwayCm = 2.49f * FBoss::BossBodyBonesAwayCm;
	TestTrue(TEXT("2 m times its scale is not yet away: a body 2.49 times as large reaches 2.49 times as far"),
			 FBoss::WhatIsWrongWith(Lifted).IsEmpty());
	Lifted.SmallestScale = 0.5f;
	Lifted.BonesAwayCm = FBoss::BossBodyBonesAwayCm;
	TestTrue(TEXT("and for a body scaled under 1 it stays 2 m"), FBoss::WhatIsWrongWith(Lifted).IsEmpty());
	Lifted.BonesAwayCm = FBoss::BossBodyBonesAwayCm + 1.0f;
	TestTrue(TEXT("**over which it is away**"), FBoss::KindsWrongWith(Lifted) == FBoss::BodyBonesAway);

	FSeen Slides;
	Slides.SlidCm = 300.0f;
	TestTrue(TEXT("**a slide alone is not wrong: it is meant**"), FBoss::WhatIsWrongWith(Slides).IsEmpty());

	// NOT DRAWN IS WRONG ONLY FOR ONE THAT HAS STOOD WITHIN THE SCREEN AS LONG. Until the played fight of 2026-12-30 a
	// target within 12 m stood in for that, and a boss beyond the screen's edge with its target 9 m away was named.
	FSeen Unseen;
	Unseen.UnseenForSeconds = 2.5f;
	Unseen.TargetCm = 600.0f;
	TestTrue(TEXT("**not drawn beyond the screen's edge is not wrong, however near its target stands**"),
			 FBoss::WhatIsWrongWith(Unseen).IsEmpty());
	Unseen.OnScreenForSeconds = 0.4f;
	TestTrue(TEXT("**nor one that has just walked into the screen: it was not drawn out there**"),
			 FBoss::WhatIsWrongWith(Unseen).IsEmpty());
	Unseen.OnScreenForSeconds = 2.0f;
	TestTrue(TEXT("**not drawn for 2.5 s after 2 s within the screen is named**"),
			 FBoss::WhatIsWrongWith(Unseen).Contains(TEXT("it was not drawn for 2.5 s though it has stood within the screen for 2.0 s")));
	// THE KINDS ARE WHAT A LINE IS WRITTEN FOR, and they do not change while the numbers run.
	const uint32 At2Point5 = FBoss::KindsWrongWith(Unseen);
	const FString WordsAt2Point5 = FBoss::WhatIsWrongWith(Unseen);
	Unseen.UnseenForSeconds = 7.5f;
	Unseen.OnScreenForSeconds = 7.0f;
	TestTrue(TEXT("**five seconds later the same kind is wrong**"), FBoss::KindsWrongWith(Unseen) == At2Point5);
	TestTrue(TEXT("**which is this one alone**"), At2Point5 == FBoss::BodyNotDrawn);
	TestNotEqual(TEXT("CONTROL: though the words differ, which were compared until 2026-12-30"), FBoss::WhatIsWrongWith(Unseen),
				 WordsAt2Point5);
	// HIDDEN ON PURPOSE, as the Psyker is while split: named once, and not a second later as "not drawn" too.
	Unseen.bActorHidden = true;
	TestTrue(TEXT("**a hidden actor that is not drawn is hidden, and nothing more**"),
			 FBoss::KindsWrongWith(Unseen) == FBoss::BodyActorHidden);
	Unseen.bActorHidden = false;
	Unseen.bMeshHidden = true;
	TestTrue(TEXT("**and so is a hidden mesh**"), FBoss::KindsWrongWith(Unseen) == FBoss::BodyMeshHidden);
	Unseen.bMeshHidden = false;
	Unseen.UnseenForSeconds = FBoss::BossBodyUnseenSeconds;
	TestTrue(TEXT("one second is not yet unseen"), FBoss::WhatIsWrongWith(Unseen).IsEmpty());

	FSeen Both = Hidden;
	Both.AstrayCm = 300.0f;
	TestTrue(TEXT("**two faults are both named**"),
			 FBoss::WhatIsWrongWith(Both).Contains(TEXT("the actor is hidden; its drawn body lies 300 cm")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmBossSaysAtOnceWhenItsBodyIsOutOfPlace,
	"Cataclysm.BossHealthLog.ABossSaysAtOnceWhenItsBodyIsHiddenOrDrawnAwayFromItsCapsuleAndWithEveryHealthLine",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmBossSaysAtOnceWhenItsBodyIsOutOfPlace::RunTest(const FString&)
{
	using namespace CataclysmBossHealthLogTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("set-up: a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	// A WORLD WITH NO FLOOR IN IT, so "no floor is under its feet" is what is wrong from the first frame on, and each
	// line below is a change from that.
	ACataclysmEnemyCharacter* Boss = EnemyAt(World, ACataclysmDungeonGameMode::CataclysmBossRung, FVector(0.0, 0.0, 100.0));
	ACataclysmEnemyCharacter* Herald =
		EnemyAt(World, ACataclysmEnemyCharacter::FirstBossRarityStep - 1, FVector(800.0, 0.0, 100.0));
	if (!TestNotNull(TEXT("set-up: a boss"), Boss) || !TestNotNull(TEXT("set-up: a creature below the boss rungs"), Herald)
		|| !TestNotNull(TEXT("set-up: the boss has a mesh component"), Boss->GetMesh()))
	{
		return false;
	}

	// A BOSS'S BONES ARE BROUGHT UP TO DATE WHETHER IT IS DRAWN OR NOT, so no clip that takes them out of sight can keep
	// them there (War's last boss, 2026-12-27 and 2026-12-30). One below the boss rungs keeps the engine's way.
	TestTrue(TEXT("**a boss's bones are brought up to date in every frame, drawn or not**"),
			 Boss->GetMesh()->VisibilityBasedAnimTickOption == EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones);
	TestTrue(TEXT("CONTROL: one below the boss rungs only while it was drawn within the last second"),
			 Herald->GetMesh()->VisibilityBasedAnimTickOption == EVisibilityBasedAnimTickOption::AlwaysTickPose);
	Herald->SetRarityStep(ACataclysmEnemyCharacter::FirstBossRarityStep);
	TestTrue(TEXT("**made a boss, it does as a boss**"),
			 Herald->GetMesh()->VisibilityBasedAnimTickOption == EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones);
	Herald->SetRarityStep(ACataclysmEnemyCharacter::FirstBossRarityStep - 1);
	TestTrue(TEXT("**and below the boss rungs again, as before**"),
			 Herald->GetMesh()->VisibilityBasedAnimTickOption == EVisibilityBasedAnimTickOption::AlwaysTickPose);

	FHealthLineCapture Capture(TEXT("BOSS BODY"));
	const auto Last = [&Capture]() { return Capture.Read().IsEmpty() ? FString() : Capture.Read().Last(); };

	Boss->NoteCombatFrame(10.0f, /*bInCombat=*/false);
	TestEqual(TEXT("**nothing out of combat**"), Capture.Read().Num(), 0);

	Boss->NoteCombatFrame(10.0f, true);
	if (!TestEqual(TEXT("**on its first frame in combat: what is wrong, and the line that goes with its health**"), Capture.Read().Num(), 2))
	{
		return false;
	}
	AddInfo(Capture.Read()[0]);
	TestTrue(TEXT("**the first says out of place, and that no floor is under it**"),
			 Capture.Read()[0].Contains(TEXT("BOSS BODY (out of place)"))
				 && Capture.Read()[0].Contains(TEXT("no floor is within 50 m under or over its feet")));
	TestTrue(TEXT("**the second goes with the health line**"), Capture.Read()[1].Contains(TEXT("BOSS BODY (every 5 s in combat)")));
	TestTrue(TEXT("**it names the boss and where its capsule is**"),
			 Capture.Read()[1].Contains(Boss->GetName()) && Capture.Read()[1].Contains(TEXT("capsule at (0, 0, 100)")));

	Boss->NoteCombatFrame(10.1f, true);
	TestEqual(TEXT("**nothing changed: no line**"), Capture.Read().Num(), 2);

	// ITS MESH IS HIDDEN.
	Boss->GetMesh()->SetVisibility(false);
	Boss->NoteCombatFrame(10.2f, true);
	TestEqual(TEXT("**a hidden mesh: one line at once**"), Capture.Read().Num(), 3);
	TestTrue(TEXT("**which says so**"), Last().Contains(TEXT("BOSS BODY (out of place)")) && Last().Contains(TEXT("its mesh is hidden")));
	Boss->GetMesh()->SetVisibility(true);
	Boss->NoteCombatFrame(10.3f, true);
	TestEqual(TEXT("**seen again: one line**"), Capture.Read().Num(), 4);
	TestFalse(TEXT("**which no longer says hidden**"), Last().Contains(TEXT("its mesh is hidden")));

	// THE ACTOR IS HIDDEN.
	Boss->SetActorHiddenInGame(true);
	Boss->NoteCombatFrame(10.4f, true);
	TestTrue(TEXT("**a hidden actor is said at once**"), Capture.Read().Num() == 5 && Last().Contains(TEXT("the actor is hidden")));
	Boss->SetActorHiddenInGame(false);
	Boss->NoteCombatFrame(10.5f, true);
	TestEqual(TEXT("shown again: one line"), Capture.Read().Num(), 6);

	// THE DRAWN BODY IS LEFT 3 M UNDER ITS CAPSULE by something that is not a slide.
	const FVector Rests = Boss->GetMesh()->GetRelativeLocation();
	// A BOSS IS LARGER THAN LIFE, and the mesh's place is in the capsule's space: 3 m in the world.
	Boss->GetMesh()->SetRelativeLocation(Rests - FVector(0.0, 0.0, 300.0 / Boss->GetActorScale3D().Z));
	TestEqual(TEXT("**the measurement: 300 cm astray**"), Boss->BodySeenNow().AstrayCm, 300.0f, 0.5f);
	Boss->NoteCombatFrame(10.6f, true);
	TestTrue(TEXT("**a drawn body away from its capsule is said at once, with how far**"),
			 Capture.Read().Num() == 7 && Last().Contains(TEXT("its drawn body lies 300 cm from where it rests on its capsule")));
	// AND WHILE IT STAYS THERE AND THE NUMBER RUNS, NOTHING MORE: the kinds are compared, not the words.
	Boss->GetMesh()->SetRelativeLocation(Rests - FVector(0.0, 0.0, 340.0 / Boss->GetActorScale3D().Z));
	Boss->NoteCombatFrame(10.65f, true);
	TestEqual(TEXT("**40 cm further away is the same kind of wrong: no line**"), Capture.Read().Num(), 7);
	Boss->GetMesh()->SetRelativeLocation(Rests);
	Boss->NoteCombatFrame(10.7f, true);
	TestEqual(TEXT("put back: one line"), Capture.Read().Num(), 8);

	// THE DRAWN BODY IS LEFT TILTED 40 DEGREES ROUND ITS FEET, which moves it 0 cm.
	const FQuat Stands = Boss->GetMesh()->GetRelativeRotation().Quaternion();
	Boss->GetMesh()->SetRelativeRotation(FQuat(FVector::RightVector, FMath::DegreesToRadians(40.0)) * Stands);
	TestEqual(TEXT("**the measurement: turned 40 degrees**"), Boss->BodySeenNow().TurnedDegrees, 40.0f, 0.5f);
	TestEqual(TEXT("**and 0 cm away**"), Boss->BodySeenNow().AstrayCm, 0.0f, 0.5f);
	Boss->NoteCombatFrame(10.75f, true);
	TestTrue(TEXT("**a drawn body left turned is said at once, with how far**"),
			 Capture.Read().Num() == 9 && Last().Contains(TEXT("its drawn body is turned 40 degrees from how it rests on its capsule")));
	Boss->GetMesh()->SetRelativeRotation(Stands);
	Boss->NoteCombatFrame(10.8f, true);
	TestEqual(TEXT("stood up: one line"), Capture.Read().Num(), 10);

	// A SLIDE IS MEANT: the capsule is 3 m on at once and the body is seen to follow.
	const FVector Stood = Boss->GetActorLocation();
	Boss->SetActorLocation(Stood + FVector(300.0, 0.0, 0.0));
	FCataclysmBodySlide::From(Boss, Stood);
	TestEqual(TEXT("**a slide of 3 m is measured as a slide**"), Boss->BodySeenNow().SlidCm, 300.0f, 0.5f);
	TestEqual(TEXT("**and not as a body astray**"), Boss->BodySeenNow().AstrayCm, 0.0f, 0.5f);
	Boss->NoteCombatFrame(10.85f, true);
	TestEqual(TEXT("**a slide writes no line**"), Capture.Read().Num(), 10);
	FCataclysmBodySlide::End(Boss);
	TestEqual(TEXT("the slide over, the body rests where it did"), Boss->BodySeenNow().AstrayCm, 0.0f, 0.5f);

	// BELOW THE BOSS RUNGS NOTHING IS WRITTEN.
	Herald->GetMesh()->SetVisibility(false);
	Herald->NoteCombatFrame(10.0f, true);
	TestEqual(TEXT("**none below the boss rungs**"), Capture.Read().Num(), 10);

	// AND WITH THE NEXT HEALTH LINE.
	Boss->NoteCombatFrame(15.0f, true);
	TestTrue(TEXT("**and one with the next health line, 5 s after the first**"),
			 Capture.Read().Num() == 11 && Last().Contains(TEXT("BOSS BODY (every 5 s in combat)")));
	TestTrue(TEXT("**which carries the turn and the size of its bones**"),
			 Last().Contains(TEXT("turned 0 degrees from it")) && Last().Contains(TEXT("bones at 100 % of their size")));
	TestTrue(TEXT("**where the middle of its bones is, and for how long it has stood within the screen**"),
			 Last().Contains(TEXT("their middle 0 cm from where it was made")) && Last().Contains(TEXT("within the screen for 0.0 s")));

	// HOWEVER FAST WHAT IS WRONG CHANGES, NO MORE THAN TEN LINES IN A SECOND: a mesh hidden and shown 30 times in one.
	for (int32 Frame = 0; Frame < 30; ++Frame)
	{
		Boss->GetMesh()->SetVisibility(Frame % 2 != 0);
		Boss->NoteCombatFrame(16.0f + 0.03f * Frame, true);
	}
	TestEqual(TEXT("**thirty changes in 0.9 s write ten lines**"), Capture.Read().Num(), 11 + ACataclysmEnemyCharacter::BossBodyLinesASecond);
	// AND WHAT IS WRONG WHEN THE SECOND IS OVER IS SAID THEN, so the last line is never a stale one.
	Boss->GetMesh()->SetVisibility(false);
	Boss->NoteCombatFrame(17.1f, true);
	TestTrue(TEXT("**the next second says how it is now**"), Last().Contains(TEXT("BOSS BODY (out of place)")) && Last().Contains(TEXT("its mesh is hidden")));
	return true;
}

#endif // WITH_AUTOMATION_TESTS
