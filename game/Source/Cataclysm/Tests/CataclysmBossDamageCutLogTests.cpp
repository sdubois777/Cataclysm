// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmCombatAttributeSet.h"
#include "AbilitySystem/CataclysmDebuffs.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmStatPipeline.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "Dungeon/CataclysmDungeonGameMode.h"
#include "Engine/World.h"
#include "Misc/OutputDeviceRedirector.h"
#include "Misc/ScopeExit.h"
#include "Tests/CataclysmTestWorld.h"

/**
 * A boss writes one fight-log line naming each cut on what it deals, when the cuts change. Ruled by the coordinating
 * session after the owner's seventh play of the Psyker's fight, 2026-12-06: every blow the Psyker sent was 0.8 of its
 * designed share, and nothing in the log said which cut did it. "Add a test that the line is written when a cut is laid
 * and when it ends."
 *
 * THE CUT IS A DEBUFF'S: a plain actor whose stat line holds `debuffed_enemies_deal_less_percent` at 20, the rig
 * `CataclysmDebuffCutsDamageTests.cpp` uses, Cripples the boss. The boss's own `NoteDamageCutsIfChanged` is called by
 * hand, because no automation test ticks a world; `tools/tests/test_boss_damage_cut_line.py` checks `Tick` calls it.
 */
namespace CataclysmBossDamageCutLogTest
{
	/** A plain actor with an ability system whose stat line holds the debuff-cut row at `Percent`. */
	struct FCutApplier
	{
		FCutApplier(UWorld* World, float Percent)
		{
			Actor = World->SpawnActor<AActor>();
			check(Actor);
			AbilitySystem = NewObject<UCataclysmAbilitySystemComponent>(Actor);
			AbilitySystem->RegisterComponent();
			UCataclysmVitalAttributeSet* NewVitals = NewObject<UCataclysmVitalAttributeSet>(Actor);
			UCataclysmCombatAttributeSet* NewCombat = NewObject<UCataclysmCombatAttributeSet>(Actor);
			AbilitySystem->AddAttributeSetSubobject(NewVitals);
			AbilitySystem->AddAttributeSetSubobject(NewCombat);
			AbilitySystem->InitAbilityActorInfo(Actor, Actor);
			AbilitySystem->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetMaxHealthAttribute(), 1000.0f);
			AbilitySystem->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetHealthAttribute(), 1000.0f);

			FCataclysmStatModifier Row;
			Row.Bucket = ECataclysmStatBucket::Flat;
			Row.Source = ECataclysmModifierSource::Enchantment;
			Row.Value = Percent;
			FCataclysmStatInputs Line;
			Line.Base = 0.0f;
			Line.Modifiers.Add(Row);
			TMap<FName, FCataclysmStatInputs> Stats;
			Stats.Add(FName(UCataclysmDebuffs::DebuffedEnemiesDealLessPercentStat), Line);
			AbilitySystem->SetStatInputs(MoveTemp(Stats));
		}

		AActor* Actor = nullptr;
		UCataclysmAbilitySystemComponent* AbilitySystem = nullptr;
	};

	/** Every LogCataclysm line written while this is alive that holds "damage cuts changed". */
	struct FCutLineCapture : public FOutputDevice
	{
		FCutLineCapture()
		{
			if (GLog)
			{
				GLog->Flush();
				GLog->AddOutputDevice(this);
			}
		}

		virtual ~FCutLineCapture()
		{
			if (GLog)
			{
				GLog->RemoveOutputDevice(this);
			}
		}

		virtual void Serialize(const TCHAR* Text, ELogVerbosity::Type Verbosity, const class FName& Category) override
		{
			const FString Line(Text);
			if (Category == FName(TEXT("LogCataclysm")) && Line.Contains(TEXT("damage cuts changed")))
			{
				Lines.Add(Line);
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

		TArray<FString> Lines;
	};

	/** An enemy at `Rung`, its attack damage 100, in the open. */
	ACataclysmEnemyCharacter* EnemyAt(UWorld* World, int32 Rung, const FVector& At)
	{
		FActorSpawnParameters Spawn;
		Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		ACataclysmEnemyCharacter* Enemy = World->SpawnActor<ACataclysmEnemyCharacter>(
			ACataclysmEnemyCharacter::StaticClass(), At, FRotator::ZeroRotator, Spawn);
		if (Enemy)
		{
			Enemy->SetRarityStep(Rung);
			Enemy->SetAttackDamage(100.0f);
		}
		return Enemy;
	}

	/** Run the clock in quarter seconds until `Enemy` no longer carries Cripple, for at most 20 seconds. */
	bool RunUntilTheCrippleEnds(UWorld* World, const ACataclysmEnemyCharacter* Enemy)
	{
		for (int32 Step = 0; Step < 80; ++Step)
		{
			if (!Enemy->GetAbilitySystemComponent()->HasMatchingGameplayTag(UCataclysmDebuffs::CrippleTag()))
			{
				return true;
			}
			CataclysmTestWorld::RunClock(World, 0.25f);
		}
		return !Enemy->GetAbilitySystemComponent()->HasMatchingGameplayTag(UCataclysmDebuffs::CrippleTag());
	}
}

// --------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmBossWritesItsDamageCutsWhenTheyChange,
	"Cataclysm.BossDamageCutLog.ABossWritesALineNamingACutWhenItIsLaidAndAnotherWhenItEnds",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmBossWritesItsDamageCutsWhenTheyChange::RunTest(const FString&)
{
	using namespace CataclysmBossDamageCutLogTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("set-up: a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	FCutApplier Applier(World, 20.0f);
	ACataclysmEnemyCharacter* Boss = EnemyAt(World, ACataclysmDungeonGameMode::CataclysmBossRung, FVector(0.0, 0.0, 100.0));
	if (!TestNotNull(TEXT("set-up: a boss"), Boss) || !TestTrue(TEXT("set-up: it is a boss"), Boss->IsBoss()))
	{
		return false;
	}

	FCutLineCapture Capture;

	// NOTHING BEFORE THE FIRST CUT.
	TestFalse(TEXT("**no line with no cut on it**"), Boss->NoteDamageCutsIfChanged());
	TestEqual(TEXT("and none written"), Capture.Read().Num(), 0);

	// A CUT LAID: the applier's Cripple, 20% less.
	if (!TestTrue(TEXT("set-up: the Cripple is laid"),
			UCataclysmSkillEffects::ApplyTagForDuration(Applier.Actor, Boss, UCataclysmDebuffs::CrippleTag(), 1.0f))
		|| !TestEqual(TEXT("set-up: the boss deals 20% less"),
			UCataclysmDebuffs::DealLessPercentOn(Boss->GetAbilitySystemComponent()), 20.0f, 0.001f))
	{
		return false;
	}
	TestTrue(TEXT("**a line when the cut is laid**"), Boss->NoteDamageCutsIfChanged());
	const TArray<FString> AfterLaid = Capture.Read();
	if (!TestEqual(TEXT("**one line**"), AfterLaid.Num(), 1))
	{
		return false;
	}
	AddInfo(AfterLaid[0]);
	const FString& Laid = AfterLaid[0];
	TestTrue(TEXT("**it names the boss**"), Laid.Contains(GetNameSafe(Boss)));
	TestTrue(TEXT("**it names the debuff**"), Laid.Contains(UCataclysmDebuffs::CrippleTag().ToString()));
	TestTrue(TEXT("**and its percent**"), Laid.Contains(TEXT("20.0% less")));
	TestTrue(TEXT("**and the stat that set it**"), Laid.Contains(UCataclysmDebuffs::DebuffedEnemiesDealLessPercentStat));
	TestTrue(TEXT("**and who laid it**"), Laid.Contains(FString::Printf(TEXT("laid by %s"), *GetNameSafe(Applier.Actor))));
	TestTrue(TEXT("**and what a blow sends after it**"), Laid.Contains(TEXT("a blow sends 0.800")));

	// NOTHING WHILE NOTHING CHANGES.
	TestFalse(TEXT("**no second line while the same cut holds**"), Boss->NoteDamageCutsIfChanged());
	TestEqual(TEXT("still one"), Capture.Read().Num(), 1);

	// THE CUT ENDS with the Cripple.
	if (!TestTrue(TEXT("set-up: the Cripple ended"), RunUntilTheCrippleEnds(World, Boss))
		|| !TestEqual(TEXT("set-up: the boss deals its whole damage"),
			UCataclysmDebuffs::DealLessPercentOn(Boss->GetAbilitySystemComponent()), 0.0f, 0.001f))
	{
		return false;
	}
	TestTrue(TEXT("**a line when the cut ends**"), Boss->NoteDamageCutsIfChanged());
	const TArray<FString> AfterEnded = Capture.Read();
	if (!TestEqual(TEXT("**two lines**"), AfterEnded.Num(), 2))
	{
		return false;
	}
	AddInfo(AfterEnded[1]);
	TestTrue(TEXT("**it says none is left**"), AfterEnded[1].Contains(TEXT("none now")));
	TestFalse(TEXT("**and does not name the ended debuff**"), AfterEnded[1].Contains(UCataclysmDebuffs::CrippleTag().ToString()));
	TestFalse(TEXT("and nothing after that"), Boss->NoteDamageCutsIfChanged());
	return true;
}

// --------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmACreatureBelowTheBossRungWritesNoCutLine,
	"Cataclysm.BossDamageCutLog.ACreatureBelowTheBossRungsWritesNoLine",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmACreatureBelowTheBossRungWritesNoCutLine::RunTest(const FString&)
{
	using namespace CataclysmBossDamageCutLogTest;

	// CONTROL: the same cut on a creature one rung below the first boss rung writes nothing, so a floor's ordinary
	// creatures do not fill the log.
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("set-up: a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	FCutApplier Applier(World, 20.0f);
	ACataclysmEnemyCharacter* Herald =
		EnemyAt(World, ACataclysmEnemyCharacter::FirstBossRarityStep - 1, FVector(0.0, 0.0, 100.0));
	if (!TestNotNull(TEXT("set-up: a creature"), Herald) || !TestFalse(TEXT("set-up: not a boss"), Herald->IsBoss()))
	{
		return false;
	}
	FCutLineCapture Capture;
	if (!TestTrue(TEXT("set-up: the Cripple is laid"),
			UCataclysmSkillEffects::ApplyTagForDuration(Applier.Actor, Herald, UCataclysmDebuffs::CrippleTag(), 1.0f))
		|| !TestEqual(TEXT("set-up: it deals 20% less"),
			UCataclysmDebuffs::DealLessPercentOn(Herald->GetAbilitySystemComponent()), 20.0f, 0.001f))
	{
		return false;
	}
	TestFalse(TEXT("**no line below the boss rungs**"), Herald->NoteDamageCutsIfChanged());
	TestEqual(TEXT("**and none written**"), Capture.Read().Num(), 0);
	return true;
}

#endif // WITH_AUTOMATION_TESTS
