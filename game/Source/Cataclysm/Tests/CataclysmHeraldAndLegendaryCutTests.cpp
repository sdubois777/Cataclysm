// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmCombatAttributeSet.h"
#include "AbilitySystem/CataclysmTargeting.h"
#include "AbilitySystem/CataclysmTeams.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "AbilitySystemComponent.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "Character/CataclysmEnemyRarity.h"
#include "Dungeon/CataclysmEnemyScore.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "Interface/CataclysmCombatOverlay.h"
#include "Misc/ScopeExit.h"
#include "Save/CataclysmSaveApply.h"
#include "Save/CataclysmSaveGather.h"
#include "Save/CataclysmSaveRecords.h"
#include "Tests/CataclysmTestWorld.h"

/**
 * THE HERALD AND LEGENDARY CUT: at every tier a Legendary or Herald enemy has half its health, half the energy
 * shield that is a share of it, and deals half its damage. The project owner, 2026-12-16, chose "Halve Herald/Legendary
 * (Recommended)" for tier 1; the coordinating session's tier 2 curve of 2026-12-19 holds the same half at tier 2, and
 * its ruling of 2026-12-21, when tiers 3 to 8 were scaled from tier 2, holds it through tier 8. Applied where the creature applies its rung's ratio (`ACataclysmEnemyCharacter::RarityScaling`), so a
 * creature raised to Herald after it was built is halved too. Only a creature on the monsters' team is cut, so a thrall,
 * which takes its commander's team, is not (2026-12-17).
 * `docs/DECISIONS.md`, 2026-12-16, and `tools/tests/test_the_herald_and_legendary_cut.py` for the table.
 *
 * THE EXPECTED FIGURES ARE THE RUNG'S RATIO FROM THE TABLE TIMES 0.5, WRITTEN OUT, not read from the cut under test, so
 * a cut table that answered 1.0 at tier 1 or 2 fails the halved test and one that answered 1.0 at tier 3 or 8 fails
 * the later-tiers test. Until 2026-12-21 that test held tier 3 whole.
 *
 * THE TIER IS PINNED THROUGH `Cataclysm.DifficultyTier` AND PUT BACK, because a test world has no game mode and reads
 * tier 1 unless the variable says otherwise (`ACataclysmGameMode::DifficultyTierFor`).
 *
 * A PSYKER'S THRALL: `Cataclysm.Command.ATakenHeraldIsItsKindsMultipleOfAnImpAtItsCommandersLevel` takes a Herald
 * Brute in a tier-1 world and asserts the Herald's whole ratio, so it is the thrall's half of this rule, and the test
 * below with a creature put on the players' side is the direct one.
 */
namespace CataclysmHeraldAndLegendaryCutTest
{
	constexpr float DesignedHealth = 1000.0f;
	constexpr float DesignedDamage = 40.0f;
	constexpr float DesignedArmour = 200.0f;
	constexpr float ShieldFraction = 0.5f;
	constexpr float TheHalf = 0.5f;

	static IConsoleVariable* TierVariable()
	{
		return IConsoleManager::Get().FindConsoleVariable(TEXT("Cataclysm.DifficultyTier"));
	}

	static float Held(const AActor* Actor, const FGameplayAttribute& Attribute)
	{
		const UAbilitySystemComponent* System = UCataclysmTargeting::AbilitySystemOf(Actor);
		return System ? System->GetNumericAttribute(Attribute) : -1.0f;
	}

	static ACataclysmEnemyCharacter* Spawn(UWorld* World, const FVector& At, int32 Step, ECataclysmTeam Team)
	{
		FActorSpawnParameters Anywhere;
		Anywhere.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		ACataclysmEnemyCharacter* Enemy =
			World->SpawnActor<ACataclysmEnemyCharacter>(At, FRotator::ZeroRotator, Anywhere);
		if (Enemy)
		{
			Enemy->SetGenericTeamId(UCataclysmTeams::IdFor(Team));
			Enemy->SetEnergyShieldFraction(ShieldFraction);
			Enemy->SetHealth(DesignedHealth);
			Enemy->SetAttackDamage(DesignedDamage);
			Enemy->SetArmour(DesignedArmour);
			Enemy->SetRarityStep(Step);
		}
		return Enemy;
	}

	/** The rung's whole ratio over Common, from the rarity table. */
	static bool Ratio(int32 Step, float& OutHealth, float& OutDamage, float& OutArmour)
	{
		OutHealth = OutDamage = OutArmour = 0.0f;
		return UCataclysmEnemyRarity::ScalingFromCommon(
			UCataclysmEnemyRarity::LoadEnemyRarityTable(), Step, OutHealth, OutDamage, OutArmour);
	}
}

#define CATACLYSM_HERALD_CUT_TEST(TestClass, TestName) \
	IMPLEMENT_SIMPLE_AUTOMATION_TEST(TestClass, TestName, \
		EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter) \
	bool TestClass::RunTest(const FString& Parameters)

CATACLYSM_HERALD_CUT_TEST(FCataclysmHeraldAndLegendaryHalvedAtTierOneTest,
	"Cataclysm.EnemyStrength.ATierOneOrTwoLegendaryOrHeraldHasHalfItsHealthShieldAndDamageAndTheSameArmour")
{
	using namespace CataclysmHeraldAndLegendaryCutTest;

	IConsoleVariable* Tier = TierVariable();
	if (!TestNotNull(TEXT("set-up: the Cataclysm.DifficultyTier console variable"), Tier))
	{
		return false;
	}
	const int32 Was = Tier->GetInt();
	ON_SCOPE_EXIT { Tier->Set(Was, ECVF_SetByConsole); };

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("set-up: a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	const FGameplayAttribute MaxHealth = UCataclysmVitalAttributeSet::GetMaxHealthAttribute();
	const FGameplayAttribute Health = UCataclysmVitalAttributeSet::GetHealthAttribute();
	const FGameplayAttribute MaxShield = UCataclysmVitalAttributeSet::GetMaxEnergyShieldAttribute();
	const FGameplayAttribute Damage = UCataclysmCombatAttributeSet::GetAttackDamageAttribute();
	const FGameplayAttribute Armour = UCataclysmCombatAttributeSet::GetArmorAttribute();

	// TIERS 1 AND 2, since the tier 2 curve of 2026-12-19 halved tier 2's too.
	for (const int32 AtTier : {1, 2})
	{
		Tier->Set(AtTier, ECVF_SetByConsole);
		// EVERY RUNG FROM COMMON TO THE CATACLYSM BOSS: Legendary and Herald take the half, the other four take none.
		for (int32 Step = 0; Step <= 5; ++Step)
		{
			float HealthScale = 0.0f;
			float DamageScale = 0.0f;
			float ArmourScale = 0.0f;
			if (!TestTrue(FString::Printf(TEXT("set-up: the rarity table answers step %d"), Step),
						  Ratio(Step, HealthScale, DamageScale, ArmourScale)))
			{
				return false;
			}
			ACataclysmEnemyCharacter* Enemy = Spawn(World, FVector(300.0f * Step, 600.0f * (AtTier - 1), 100.0f), Step,
													ECataclysmTeam::Monsters);
			if (!TestNotNull(FString::Printf(TEXT("set-up: tier %d: an enemy at step %d"), AtTier, Step), Enemy))
			{
				return false;
			}
			const float Cut = (Step == 2 || Step == 3) ? TheHalf : 1.0f;
			const float WantHealth = DesignedHealth * HealthScale * Cut;
			TestEqual(FString::Printf(TEXT("tier %d step %d: maximum health is its rung's ratio times %.1f"), AtTier, Step, Cut),
					  Held(Enemy, MaxHealth), WantHealth, 0.5f);
			TestEqual(FString::Printf(TEXT("tier %d step %d: it spawns on that maximum"), AtTier, Step),
					  Held(Enemy, Health), WantHealth, 0.5f);
			TestEqual(FString::Printf(TEXT("tier %d step %d: its energy shield is its share of that health, halved once"), AtTier, Step),
					  Held(Enemy, MaxShield), WantHealth * ShieldFraction, 0.5f);
			TestEqual(FString::Printf(TEXT("tier %d step %d: attack damage is its rung's ratio times %.1f"), AtTier, Step, Cut),
					  Held(Enemy, Damage), DesignedDamage * DamageScale * Cut, 0.01f);
			TestEqual(FString::Printf(TEXT("tier %d step %d: armour is its rung's whole ratio"), AtTier, Step),
					  Held(Enemy, Armour), DesignedArmour * ArmourScale, 0.5f);
			TestEqual(FString::Printf(TEXT("tier %d step %d: its own attack damage, which rules read, is the same figure"), AtTier, Step),
					  Enemy->OwnAttackDamage(), DesignedDamage * DamageScale * Cut, 0.01f);

			// WHAT THE PLAYER IS SHOWN: the creature panel's and the health bar's numbers come from here.
			float ShownHealth = 0.0f;
			float ShownMaxHealth = 0.0f;
			if (TestTrue(FString::Printf(TEXT("tier %d step %d: the overlay reads its vitals"), AtTier, Step),
						 UCataclysmCombatOverlay::VitalsOf(Enemy, ShownHealth, ShownMaxHealth)))
			{
				TestEqual(FString::Printf(TEXT("tier %d step %d: the health shown is the halved figure"), AtTier, Step),
						  ShownMaxHealth, WantHealth, 0.5f);
			}
		}
	}
	return true;
}

CATACLYSM_HERALD_CUT_TEST(FCataclysmHeraldAndLegendaryHalvedLaterTest,
	"Cataclysm.EnemyStrength.AtTiersThreeAndEightALegendaryOrHeraldIsHalvedToo")
{
	using namespace CataclysmHeraldAndLegendaryCutTest;

	IConsoleVariable* Tier = TierVariable();
	if (!TestNotNull(TEXT("set-up: the Cataclysm.DifficultyTier console variable"), Tier))
	{
		return false;
	}
	const int32 Was = Tier->GetInt();
	ON_SCOPE_EXIT { Tier->Set(Was, ECVF_SetByConsole); };

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("set-up: a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	// TIERS 3 AND 8, the first and the last the ruling of 2026-12-21 reached.
	for (const int32 AtTier : {3, 8})
	{
		Tier->Set(AtTier, ECVF_SetByConsole);
		for (int32 Step = 2; Step <= 3; ++Step)
		{
			float HealthScale = 0.0f;
			float DamageScale = 0.0f;
			float ArmourScale = 0.0f;
			if (!TestTrue(TEXT("set-up: the rarity table answers"), Ratio(Step, HealthScale, DamageScale, ArmourScale)))
			{
				return false;
			}
			ACataclysmEnemyCharacter* Enemy = Spawn(World, FVector(300.0f * Step, 600.0f * AtTier, 100.0f), Step,
													ECataclysmTeam::Monsters);
			if (!TestNotNull(TEXT("set-up: an enemy"), Enemy))
			{
				return false;
			}
			TestEqual(FString::Printf(TEXT("tier %d step %d: half its health ratio"), AtTier, Step),
					  Held(Enemy, UCataclysmVitalAttributeSet::GetMaxHealthAttribute()),
					  DesignedHealth * HealthScale * TheHalf, 0.5f);
			TestEqual(FString::Printf(TEXT("tier %d step %d: half its damage ratio"), AtTier, Step),
					  Held(Enemy, UCataclysmCombatAttributeSet::GetAttackDamageAttribute()),
					  DesignedDamage * DamageScale * TheHalf, 0.01f);
		}
	}
	return true;
}

CATACLYSM_HERALD_CUT_TEST(FCataclysmHeraldAndLegendaryPlayersSideTest,
	"Cataclysm.EnemyStrength.AHeraldOnThePlayersSideTakesItsWholeRatioAtTierOne")
{
	using namespace CataclysmHeraldAndLegendaryCutTest;

	IConsoleVariable* Tier = TierVariable();
	if (!TestNotNull(TEXT("set-up: the Cataclysm.DifficultyTier console variable"), Tier))
	{
		return false;
	}
	const int32 Was = Tier->GetInt();
	ON_SCOPE_EXIT { Tier->Set(Was, ECVF_SetByConsole); };
	Tier->Set(1, ECVF_SetByConsole);

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("set-up: a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	float HealthScale = 0.0f;
	float DamageScale = 0.0f;
	float ArmourScale = 0.0f;
	if (!TestTrue(TEXT("set-up: the rarity table answers"), Ratio(3, HealthScale, DamageScale, ArmourScale)))
	{
		return false;
	}
	// A THRALL'S CASE: `UCataclysmCommand::Subjugate` puts a taken creature on its commander's side, then sets its
	// figures, which runs the rung's ratio again on the players' side.
	ACataclysmEnemyCharacter* Ally = Spawn(World, FVector(0.0f, 0.0f, 100.0f), 3, ECataclysmTeam::Players);
	// THE CONTROL: the same Herald on the monsters' side, in the same world, is halved.
	ACataclysmEnemyCharacter* Enemy = Spawn(World, FVector(400.0f, 0.0f, 100.0f), 3, ECataclysmTeam::Monsters);
	// AND ONE ON NO TEAM, AS A THRALL OF A COMMANDER WITH NO TEAM IS: `Cataclysm.Command.ATakenHerald...` takes one, and
	// it was halved while the cut was skipped only for the players' team (2026-12-17).
	ACataclysmEnemyCharacter* Teamless = Spawn(World, FVector(800.0f, 0.0f, 100.0f), 3, ECataclysmTeam::Monsters);
	if (!TestNotNull(TEXT("set-up: a Herald on the players' side"), Ally)
		|| !TestNotNull(TEXT("set-up: a Herald on the monsters' side"), Enemy)
		|| !TestNotNull(TEXT("set-up: a Herald to put on no team"), Teamless))
	{
		return false;
	}
	Teamless->SetGenericTeamId(FGenericTeamId::NoTeam);
	Teamless->SetHealth(DesignedHealth);
	Teamless->SetAttackDamage(DesignedDamage);
	const FGameplayAttribute MaxHealth = UCataclysmVitalAttributeSet::GetMaxHealthAttribute();
	const FGameplayAttribute Damage = UCataclysmCombatAttributeSet::GetAttackDamageAttribute();
	TestEqual(TEXT("the players' Herald has the whole health ratio"), Held(Ally, MaxHealth),
			  DesignedHealth * HealthScale, 0.5f);
	TestEqual(TEXT("and the whole damage ratio"), Held(Ally, Damage), DesignedDamage * DamageScale, 0.01f);
	TestEqual(TEXT("a Herald on no team has the whole health ratio"), Held(Teamless, MaxHealth),
			  DesignedHealth * HealthScale, 0.5f);
	TestEqual(TEXT("and the whole damage ratio"), Held(Teamless, Damage), DesignedDamage * DamageScale, 0.01f);
	TestEqual(TEXT("the monsters' Herald has half the health"), Held(Enemy, MaxHealth),
			  DesignedHealth * HealthScale * TheHalf, 0.5f);
	TestEqual(TEXT("and half the damage"), Held(Enemy, Damage), DesignedDamage * DamageScale * TheHalf, 0.01f);
	return true;
}

CATACLYSM_HERALD_CUT_TEST(FCataclysmHeraldAndLegendaryHalvedOnceTest,
	"Cataclysm.EnemyStrength.ACreatureRaisedToHeraldOrWrittenAgainIsHalvedOnceNeverTwice")
{
	using namespace CataclysmHeraldAndLegendaryCutTest;

	IConsoleVariable* Tier = TierVariable();
	if (!TestNotNull(TEXT("set-up: the Cataclysm.DifficultyTier console variable"), Tier))
	{
		return false;
	}
	const int32 Was = Tier->GetInt();
	ON_SCOPE_EXIT { Tier->Set(Was, ECVF_SetByConsole); };
	Tier->Set(1, ECVF_SetByConsole);

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("set-up: a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	float HealthScale = 0.0f;
	float DamageScale = 0.0f;
	float ArmourScale = 0.0f;
	if (!TestTrue(TEXT("set-up: the rarity table answers"), Ratio(3, HealthScale, DamageScale, ArmourScale)))
	{
		return false;
	}
	const float WantHealth = DesignedHealth * HealthScale * TheHalf;
	const float WantDamage = DesignedDamage * DamageScale * TheHalf;

	// BUILT A COMMON, AS A DEMON PRINCE OR A PLAGUE LORD IS, AND RAISED TO HERALD AFTER.
	ACataclysmEnemyCharacter* Raised = Spawn(World, FVector(0.0f, 0.0f, 100.0f), 0, ECataclysmTeam::Monsters);
	if (!TestNotNull(TEXT("set-up: a Common to raise"), Raised))
	{
		return false;
	}
	TestEqual(TEXT("as a Common it has its designed health"),
			  Held(Raised, UCataclysmVitalAttributeSet::GetMaxHealthAttribute()), DesignedHealth, 0.5f);

	const auto Check = [&](const TCHAR* After)
	{
		TestEqual(FString::Printf(TEXT("after %s: half the Herald's health"), After),
				  Held(Raised, UCataclysmVitalAttributeSet::GetMaxHealthAttribute()), WantHealth, 0.5f);
		TestEqual(FString::Printf(TEXT("after %s: half the Herald's energy shield, not a quarter"), After),
				  Held(Raised, UCataclysmVitalAttributeSet::GetMaxEnergyShieldAttribute()),
				  WantHealth * ShieldFraction, 0.5f);
		TestEqual(FString::Printf(TEXT("after %s: half the Herald's damage"), After),
				  Held(Raised, UCataclysmCombatAttributeSet::GetAttackDamageAttribute()), WantDamage, 0.01f);
		TestEqual(FString::Printf(TEXT("after %s: and its own attack damage the same"), After),
				  Raised->OwnAttackDamage(), WantDamage, 0.01f);
	};

	Raised->SetRarityStep(3);
	Check(TEXT("being raised to Herald"));
	Raised->SetRarityStep(3);
	Check(TEXT("being raised to Herald a second time"));
	Raised->SetRarityStep(2);
	Raised->SetRarityStep(3);
	Check(TEXT("being raised through Legendary to Herald again"));

	// A RULE WRITES ITS DAMAGE AGAIN, through `RewriteAttackDamage`, and then takes its part away.
	ACataclysmEnemyCharacter::FRuleDamagePart Part;
	Part.More = 2.0f;
	Raised->SetRuleDamagePart(TEXT("HeraldCutTest"), Part);
	TestEqual(TEXT("a rule's x2 doubles the halved damage, once"),
			  Held(Raised, UCataclysmCombatAttributeSet::GetAttackDamageAttribute()), WantDamage * 2.0f, 0.01f);
	Raised->SetRuleDamagePart(TEXT("HeraldCutTest"), ACataclysmEnemyCharacter::FRuleDamagePart());
	Check(TEXT("a rule writing its damage and taking it back"));

	// THE FIGURES WRITTEN AGAIN, AS A LOAD OR A FLOOR RULE DOES.
	Raised->SetHealth(DesignedHealth);
	Raised->SetAttackDamage(DesignedDamage);
	Check(TEXT("its figures being set again"));
	return true;
}

CATACLYSM_HERALD_CUT_TEST(FCataclysmHeraldAndLegendaryLoadedTwiceTest,
	"Cataclysm.EnemyStrength.ASavedTierOneHeraldComesBackHalvedOnceAfterTwoLoads")
{
	using namespace CataclysmHeraldAndLegendaryCutTest;

	IConsoleVariable* Tier = TierVariable();
	if (!TestNotNull(TEXT("set-up: the Cataclysm.DifficultyTier console variable"), Tier))
	{
		return false;
	}
	const int32 Was = Tier->GetInt();
	ON_SCOPE_EXIT { Tier->Set(Was, ECVF_SetByConsole); };
	Tier->Set(1, ECVF_SetByConsole);

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("set-up: a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	float HealthScale = 0.0f;
	float DamageScale = 0.0f;
	float ArmourScale = 0.0f;
	if (!TestTrue(TEXT("set-up: the rarity table answers"), Ratio(3, HealthScale, DamageScale, ArmourScale)))
	{
		return false;
	}
	const float WantHealth = DesignedHealth * HealthScale * TheHalf;
	const float WantDamage = DesignedDamage * DamageScale * TheHalf;

	ACataclysmEnemyCharacter* Herald = Spawn(World, FVector(0.0f, 0.0f, 100.0f), 3, ECataclysmTeam::Monsters);
	if (!TestNotNull(TEXT("set-up: a Herald"), Herald))
	{
		return false;
	}

	const auto Check = [&](const ACataclysmEnemyCharacter* Creature, const TCHAR* After)
	{
		TestEqual(FString::Printf(TEXT("%s: maximum health is half the Herald's"), After),
				  Held(Creature, UCataclysmVitalAttributeSet::GetMaxHealthAttribute()), WantHealth, 0.5f);
		TestEqual(FString::Printf(TEXT("%s: maximum energy shield is half the Herald's share, not a quarter"), After),
				  Held(Creature, UCataclysmVitalAttributeSet::GetMaxEnergyShieldAttribute()),
				  WantHealth * ShieldFraction, 0.5f);
		TestEqual(FString::Printf(TEXT("%s: attack damage is half the Herald's"), After),
				  Held(Creature, UCataclysmCombatAttributeSet::GetAttackDamageAttribute()), WantDamage, 0.01f);
	};
	Check(Herald, TEXT("before any save"));

	// SAVED AND LOADED, THEN THE LOADED ONE SAVED AND LOADED AGAIN.
	const FCataclysmSavedCreature First = FCataclysmSaveGather::CreatureFrom(*Herald);
	ACataclysmEnemyCharacter* Once = FCataclysmSaveApply::CreatureInto(*World, First);
	if (!TestNotNull(TEXT("it comes back from its save"), Once))
	{
		return false;
	}
	Check(Once, TEXT("after one load"));

	const FCataclysmSavedCreature Second = FCataclysmSaveGather::CreatureFrom(*Once);
	ACataclysmEnemyCharacter* Twice = FCataclysmSaveApply::CreatureInto(*World, Second);
	if (!TestNotNull(TEXT("and from the save of the loaded one"), Twice))
	{
		return false;
	}
	Check(Twice, TEXT("after two loads"));
	return true;
}

#undef CATACLYSM_HERALD_CUT_TEST

#endif // WITH_AUTOMATION_TESTS
