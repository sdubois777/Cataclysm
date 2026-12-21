// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmCombatAttributeSet.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmSkillShape.h"
#include "AbilitySystem/CataclysmSkillSlots.h"
#include "AbilitySystem/CataclysmSkillTemplate.h"
#include "AbilitySystem/CataclysmSkillTemplates.h"
#include "AbilitySystem/CataclysmStatPipeline.h"
#include "AbilitySystem/CataclysmTargeting.h"
#include "AbilitySystem/CataclysmTeams.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "AbilitySystem/CataclysmWeaponSkills.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "Data/CataclysmDataRows.h"
#include "Engine/DataTable.h"
#include "Engine/World.h"
#include "Misc/ScopeExit.h"
#include "Tests/CataclysmTestWorld.h"

/**
 * Touch Off's bursts are its hits (fix/touch-off-bursts-deal-damage, ruled by the coordinating session on 2026-12-19,
 * the literal design): "Touch off every burning enemy within 8 meters at once. Each one's fire is consumed for a burst of
 * damage in a 3 meter radius around them, and those bursts set alight anything they catch."
 *
 * - The 8 m area chooses which burning enemies are touched off and strikes nothing itself.
 * - Each burst is the skill's hit at its own figure, the Special slot's 150%, with every rider: its `Burn=1` sets alight
 *   what it catches. The enemy at a burst's centre is in it.
 * - An enemy is struck by one burst a use, unless the skill can shotgun.
 * - Ashen Edge's 4 m is a circle of fire of its own around each consumed enemy, not added to the burst (read from its
 *   sentence, 2026-12-19).
 *
 * All under `Cataclysm.TouchOffBursts.`. TOUCH OFF IS ITS ROW IN `DT_WeaponSkills`, cell, tags and figure, read rather
 * than written here. EVERY BODY IS A REAL CHARACTER, the user on the players' side with 100 attack damage and the enemies
 * on the monsters', with no armour, evasion or block, so every blow lands and a loss reads as what was sent. Each lane
 * has its own user, 60 m from the next, because a use commits the skill's cooldown. Burns are put on by the user just
 * before the use with a hit of a hundredth, and every figure is read inside the burn's first second, so no tick moves
 * one. Criticals are pinned off after each world is made. Helpers are in a namespace of this file's own, since a unity
 * build joins .cpp files.
 */
namespace CataclysmTouchOffBurstsTest
{
	constexpr float M = 100.0f;
	constexpr float Health = 1000.0f;
	constexpr float LaneApart = 60.0f * M;
	constexpr const TCHAR* TouchOffRowName = TEXT("Demonic_Sword_Special");
	constexpr const TCHAR* TouchOffRowTags = TEXT("Item.Weapon.Sword, Element.Demonic, Slot.Special");
	/** Ashen Edge, the Demonic Sword's support, verbatim. */
	constexpr const TCHAR* AshenEdgeCell = TEXT("Duration=10; ConsumeRadius=4");
	constexpr const TCHAR* AshenEdgeTags = TEXT("Item.Weapon.Sword, Element.Demonic, Type.Buff, Keyword.Consume, "
												"Keyword.DoT.Burn, Type.AOE.PointBlank, Slot.Support");

	UCataclysmAbilitySystemComponent* SystemOf(const AActor* Actor)
	{
		return Cast<UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(Actor));
	}

	/** A character on `Team`'s side at `Where`, facing +X, with 100 attack damage on the players' side, a mana pool, and no
	 *  armour, evasion or block. */
	ACataclysmEnemyCharacter* BodyAt(UWorld* World, const FVector& Where, ECataclysmTeam Team)
	{
		FActorSpawnParameters Spawn;
		Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		ACataclysmEnemyCharacter* Made = World->SpawnActor<ACataclysmEnemyCharacter>(
			ACataclysmEnemyCharacter::StaticClass(), Where, FRotator::ZeroRotator, Spawn);
		if (Made)
		{
			Made->SetGenericTeamId(UCataclysmTeams::IdFor(Team));
			Made->SetHealth(Health);
			Made->SetAttackDamage(Team == ECataclysmTeam::Players ? 100.0f : 0.0f);
			Made->SetArmour(0.0f);
			if (UAbilitySystemComponent* System = Made->GetAbilitySystemComponent())
			{
				System->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetMaxManaAttribute(), 1000.0f);
				System->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetManaAttribute(), 1000.0f);
				System->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetEvasionAttribute(), 0.0f);
				System->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetBlockChanceAttribute(), 0.0f);
			}
		}
		return Made;
	}

	float HealthOf(const AActor* Actor)
	{
		const UAbilitySystemComponent* System = UCataclysmTargeting::AbilitySystemOf(Actor);
		return System ? System->GetNumericAttribute(UCataclysmVitalAttributeSet::GetHealthAttribute()) : -1.0f;
	}

	uint32 BlowsResolvedBy(const AActor* Actor)
	{
		const UCataclysmAbilitySystemComponent* System = SystemOf(Actor);
		return System ? System->GetResolvedHitStamp() : 0;
	}

	bool IsAlight(const AActor* Actor)
	{
		const UAbilitySystemComponent* System = UCataclysmTargeting::AbilitySystemOf(Actor);
		const FGameplayTag Burn = UCataclysmSkillEffects::BurnTag();
		return System && Burn.IsValid() && System->HasMatchingGameplayTag(Burn);
	}

	/**
	 * `can_shotgun` 1 on `Who` with `bShotgun`, and Touch Off's cone row (`consume_spread_cone_metres` 6, DEM-SW-S-6)
	 * with `bCone`, each scoped by Touch Off's three tags, set together because a second set replaces the first. No base.
	 */
	void CarryRows(const AActor* Who, bool bShotgun, bool bCone)
	{
		UCataclysmAbilitySystemComponent* System = SystemOf(Who);
		if (!System || (!bShotgun && !bCone))
		{
			return;
		}
		TMap<FName, FCataclysmStatInputs> Inputs;
		const auto Add = [&Inputs](const TCHAR* Stat, float Value)
		{
			FCataclysmStatModifier Row;
			Row.Bucket = ECataclysmStatBucket::Flat;
			Row.Source = ECataclysmModifierSource::Enchantment;
			Row.Value = Value;
			Row.RequiredTags = UCataclysmSkillShapes::TagsFromCell(TouchOffRowTags);
			FCataclysmStatInputs& Line = Inputs.FindOrAdd(FName(Stat));
			Line.Base = 0.0f;
			Line.Modifiers.Add(Row);
		};
		if (bShotgun)
		{
			Add(UCataclysmSkillTemplate::CanShotgunStat, 1.0f);
		}
		if (bCone)
		{
			Add(UCataclysmSkillTemplate::ConsumeSpreadConeMetresStat, 6.0f);
		}
		System->SetStatInputs(MoveTemp(Inputs));
	}

	/** Touch Off's row in the generated table, or null. */
	const FCataclysmWeaponSkillRow* TouchOffRow(FAutomationTestBase& Test)
	{
		const UDataTable* Table = UCataclysmWeaponSkills::LoadGeneratedTable();
		if (!Test.TestNotNull(TEXT("set-up: the weapon skill table"), Table))
		{
			return nullptr;
		}
		const FCataclysmWeaponSkillRow* Row =
			Table->FindRow<FCataclysmWeaponSkillRow>(FName(TouchOffRowName), TEXT("Touch Off bursts test"));
		Test.TestNotNull(TEXT("set-up: Touch Off's row"), Row);
		return Row;
	}

	/** A skill of class `T` on `Who` in `Slot`, given this cell, these tags, this name and this percent, or null. */
	template <typename T>
	T* Grant(const AActor* Who, ECataclysmAbilitySlot Slot, const FString& Cell, const FString& Tags, const TCHAR* Name,
			 float DamagePercent)
	{
		UCataclysmAbilitySystemComponent* System = SystemOf(Who);
		if (!System)
		{
			return nullptr;
		}
		const FGameplayAbilitySpecHandle Handle =
			System->GiveAbilityInSlot(T::StaticClass(), Slot, /*Level=*/1, const_cast<AActor*>(Who));
		FGameplayAbilitySpec* Spec = Handle.IsValid() ? System->FindAbilitySpecFromHandle(Handle) : nullptr;
		T* Granted = Spec ? Cast<T>(Spec->GetPrimaryInstance()) : nullptr;
		if (Granted)
		{
			Granted->SkillName = Name;
			Granted->Params = UCataclysmSkillShapes::ParseParams(Cell);
			Granted->SkillTags = UCataclysmSkillShapes::TagsFromCell(Tags);
			Granted->DamagePercentOverride = DamagePercent;
		}
		return Granted;
	}

	bool Use(const AActor* Who, const UGameplayAbility* Skill)
	{
		UCataclysmAbilitySystemComponent* System = SystemOf(Who);
		return System && Skill && System->TryActivateAbility(Skill->GetCurrentAbilitySpecHandle());
	}

	/** Run the clock in twentieths of a second until `Done` answers true, for at most `Seconds`. */
	template <typename F>
	bool RunUntil(UWorld* World, F Done, float Seconds)
	{
		for (float Spent = 0.0f; Spent < Seconds; Spent += 0.05f)
		{
			if (Done())
			{
				return true;
			}
			CataclysmTestWorld::RunClock(World, 0.05f);
		}
		return Done();
	}

	/** One enemy of a lane: where it stands from the user, whether it burns before the use, and what the use did. */
	struct FEnemy
	{
		FVector From;
		bool bBurning = false;
		ACataclysmEnemyCharacter* Body = nullptr;
		float Was = 0.0f;
		uint32 Stamp = 0;
		float Lost = -1.0f;
		uint32 Blows = 0;
		bool bAlightAfter = false;
	};

	/** What one lane's use did: whether it ran, and the skill's own count of the bursts' blows. */
	struct FLane
	{
		bool bRan = false;
		int32 BurstBlows = -1;
	};

	/**
	 * One Touch Off from `Origin`, its row read from the table, with `Enemies` placed and those marked burning set alight
	 * by the user first. With `bShotgun` the user carries `can_shotgun` for Touch Off; with `bAshenEdge` it holds Ashen
	 * Edge, used first; with `bCone` it carries Touch Off's cone row. `Name` heads the line the lane logs.
	 */
	FLane TouchOff(FAutomationTestBase& Test, UWorld* World, const FVector& Origin, TArray<FEnemy>& Enemies, bool bShotgun,
				   bool bAshenEdge, const TCHAR* Name, bool bCone = false)
	{
		FLane Out;
		const FCataclysmWeaponSkillRow* Row = TouchOffRow(Test);
		ACataclysmEnemyCharacter* User = BodyAt(World, Origin, ECataclysmTeam::Players);
		if (!Row || !Test.TestNotNull(TEXT("set-up: the user"), User))
		{
			return Out;
		}
		for (FEnemy& Each : Enemies)
		{
			Each.Body = BodyAt(World, Origin + Each.From, ECataclysmTeam::Monsters);
			if (!Test.TestNotNull(TEXT("set-up: an enemy"), Each.Body))
			{
				return Out;
			}
		}
		CarryRows(User, bShotgun, bCone);
		if (bAshenEdge)
		{
			UCataclysmSelfBuffSkill* Edge = Grant<UCataclysmSelfBuffSkill>(
				User, ECataclysmAbilitySlot::Support, AshenEdgeCell, AshenEdgeTags, TEXT("Ashen Edge"), -1.0f);
			if (!Test.TestTrue(TEXT("set-up: Ashen Edge is used and runs"), Edge && Use(User, Edge) && Edge->IsActive()))
			{
				return Out;
			}
		}
		UCataclysmStrikeSkill* Strike = Grant<UCataclysmStrikeSkill>(
			User, ECataclysmAbilitySlot::Special, Row->ShapeParams, Row->Tags, TEXT("Touch Off"), Row->DamagePercent);
		if (!Test.TestNotNull(TEXT("set-up: Touch Off is granted"), Strike)
			|| !Test.TestTrue(TEXT("set-up: Touch Off's row states its bursts"), Strike->BurstsAreItsHits()))
		{
			return Out;
		}
		for (FEnemy& Each : Enemies)
		{
			if (Each.bBurning)
			{
				UCataclysmSkillEffects::ApplyBurn(User, Each.Body, /*HitDamage=*/0.01f, /*bScalesWithInstigator=*/false,
												  /*bBurnIsDesigned=*/true);
				if (!Test.TestTrue(TEXT("set-up: a burning enemy burns"), IsAlight(Each.Body)))
				{
					return Out;
				}
			}
			Each.Was = HealthOf(Each.Body);
			Each.Stamp = BlowsResolvedBy(Each.Body);
		}
		if (!Test.TestTrue(TEXT("set-up: Touch Off is used"), Use(User, Strike))
			|| !Test.TestTrue(TEXT("set-up: its swing is made inside the burns' first second"),
							  RunUntil(World, [Strike]() { return Strike->SwingsMade > 0; }, 0.9f)))
		{
			return Out;
		}
		Out.bRan = true;
		Out.BurstBlows = Strike->LastBurstBlows;
		FString Line = FString::Printf(TEXT("%s: %d burst blows;"), Name, Out.BurstBlows);
		for (FEnemy& Each : Enemies)
		{
			Each.Lost = Each.Was - HealthOf(Each.Body);
			Each.Blows = BlowsResolvedBy(Each.Body) - Each.Stamp;
			Each.bAlightAfter = IsAlight(Each.Body);
			Line += FString::Printf(TEXT(" (%.1f, %.1f) %s lost %.1f in %u, %s;"), Each.From.X / M, Each.From.Y / M,
									Each.bBurning ? TEXT("burning") : TEXT("not burning"), Each.Lost, Each.Blows,
									Each.bAlightAfter ? TEXT("alight") : TEXT("not alight"));
		}
		Test.AddInfo(Line);
		return Out;
	}

	UWorld* MakeWorld(FAutomationTestBase& Test)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		Test.TestNotNull(TEXT("a world"), World);
		return World;
	}
}

// ==========================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmTouchOffBurstsStrikeTest,
	"Cataclysm.TouchOffBursts.TheRingStrikesNothingAndEachBurstStrikesWhatIsWithin3MetresOfABurningEnemy",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * A burning enemy 6.5 m out; one not burning 2.5 m beyond it, outside the 8 m and inside its burst; one not burning 6 m
 * to the side, inside the 8 m and far from every burst. The burning one takes its own burst; the one beyond takes a burst
 * and is set alight; the one to the side, which the 8 m area holds, takes nothing and stays unlit.
 */
bool FCataclysmTouchOffBurstsStrikeTest::RunTest(const FString&)
{
	using namespace CataclysmTouchOffBurstsTest;
	UWorld* World = MakeWorld(*this);
	if (!World)
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	TArray<FEnemy> Enemies;
	Enemies.Add({FVector(6.5f * M, 0.0f, 0.0f), /*bBurning=*/true});
	Enemies.Add({FVector(9.0f * M, 0.0f, 0.0f), /*bBurning=*/false});
	Enemies.Add({FVector(0.0f, 6.0f * M, 0.0f), /*bBurning=*/false});
	const FLane Lane = TouchOff(*this, World, FVector::ZeroVector, Enemies, /*bShotgun=*/false, /*bAshenEdge=*/false,
								TEXT("TOUCH OFF"));
	if (!Lane.bRan)
	{
		return false;
	}
	const FEnemy& Burning = Enemies[0];
	const FEnemy& Beyond = Enemies[1];
	const FEnemy& Aside = Enemies[2];

	TestEqual(TEXT("two burst blows: the burning enemy's own and the one beyond it"), Lane.BurstBlows, 2);
	TestEqual(TEXT("the burning enemy takes one blow, its own burst"), Burning.Blows, 1u);
	TestEqual(TEXT("the enemy beyond it takes one blow"), Beyond.Blows, 1u);
	TestEqual(TEXT("the burning enemy takes its own burst, at the Special slot's 150%"), Burning.Lost, 150.0f, 0.5f);
	TestTrue(TEXT("and its own burst's burn rider sets it alight again, its first fire spent"), Burning.bAlightAfter);
	TestEqual(TEXT("the enemy 9 m out, outside the 8 m, takes the burst it stands in, at 150%"), Beyond.Lost, 150.0f, 0.5f);
	TestTrue(TEXT("and the burst sets it alight"), Beyond.bAlightAfter);
	TestEqual(TEXT("the enemy the 8 m holds and no burst reaches takes nothing: the ring strikes nothing"), Aside.Lost,
			  0.0f, 0.01f);
	TestEqual(TEXT("and no blow resolves on it"), Aside.Blows, 0u);
	TestFalse(TEXT("and it is not set alight"), Aside.bAlightAfter);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmTouchOffOneBurstEachTest,
	"Cataclysm.TouchOffBursts.AnEnemyInTwoBurstsTakesOneUnlessTheSkillCanShotgun",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Two burning enemies 2 m apart, each inside the other's burst, and one not burning between them, inside both. Without
 * the shotgun stat each of the three takes one burst; with it, each takes both, in its own lane.
 */
bool FCataclysmTouchOffOneBurstEachTest::RunTest(const FString&)
{
	using namespace CataclysmTouchOffBurstsTest;
	UWorld* World = MakeWorld(*this);
	if (!World)
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	const auto Three = []()
	{
		TArray<FEnemy> Enemies;
		Enemies.Add({FVector(4.0f * M, 0.0f, 0.0f), /*bBurning=*/true});
		Enemies.Add({FVector(6.0f * M, 0.0f, 0.0f), /*bBurning=*/true});
		Enemies.Add({FVector(5.0f * M, 1.5f * M, 0.0f), /*bBurning=*/false});
		return Enemies;
	};
	TArray<FEnemy> Once = Three();
	TArray<FEnemy> Twice = Three();
	const FLane OnceLane = TouchOff(*this, World, FVector::ZeroVector, Once, /*bShotgun=*/false, /*bAshenEdge=*/false,
									TEXT("ONE BURST EACH"));
	const FLane TwiceLane = TouchOff(*this, World, FVector(0.0f, LaneApart, 0.0f), Twice, /*bShotgun=*/true,
									 /*bAshenEdge=*/false, TEXT("SHOTGUN"));
	if (!OnceLane.bRan || !TwiceLane.bRan)
	{
		return false;
	}

	TestEqual(TEXT("without the shotgun stat, three burst blows, one on each"), OnceLane.BurstBlows, 3);
	for (const FEnemy& Each : Once)
	{
		TestEqual(TEXT("without the shotgun stat, an enemy two bursts reach takes one, 150"), Each.Lost, 150.0f, 0.5f);
		TestEqual(TEXT("in one blow"), Each.Blows, 1u);
	}
	TestEqual(TEXT("with the shotgun stat, six burst blows, two on each"), TwiceLane.BurstBlows, 6);
	for (const FEnemy& Each : Twice)
	{
		TestEqual(TEXT("with the shotgun stat, an enemy two bursts reach takes both, 300"), Each.Lost, 300.0f, 1.0f);
		TestEqual(TEXT("in two blows"), Each.Blows, 2u);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmTouchOffAshenEdgeTest,
	"Cataclysm.TouchOffBursts.AshenEdgeSetsAlight4MetresAroundAConsumedEnemyAndDoesNotWidenTheBurst",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Ashen Edge held, a burning enemy 4 m out; one not burning 3.6 m to its side, outside the 3 m burst and inside Ashen
 * Edge's 4 m; one 5.5 m to its side, outside both, and inside the 7 m the two added to before 2026-12-19. The first is
 * set alight and takes no blow; the second is neither.
 */
bool FCataclysmTouchOffAshenEdgeTest::RunTest(const FString&)
{
	using namespace CataclysmTouchOffBurstsTest;
	UWorld* World = MakeWorld(*this);
	if (!World)
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	TArray<FEnemy> Enemies;
	Enemies.Add({FVector(4.0f * M, 0.0f, 0.0f), /*bBurning=*/true});
	Enemies.Add({FVector(4.0f * M, 3.6f * M, 0.0f), /*bBurning=*/false});
	Enemies.Add({FVector(4.0f * M, -5.5f * M, 0.0f), /*bBurning=*/false});
	const FLane Lane = TouchOff(*this, World, FVector::ZeroVector, Enemies, /*bShotgun=*/false, /*bAshenEdge=*/true,
								TEXT("ASHEN EDGE"));
	if (!Lane.bRan)
	{
		return false;
	}
	const FEnemy& InTheEdge = Enemies[1];
	const FEnemy& Outside = Enemies[2];

	TestEqual(TEXT("one burst blow, on the burning enemy: Ashen Edge does not widen the burst"), Lane.BurstBlows, 1);
	TestTrue(TEXT("the enemy 3.6 m from it, inside Ashen Edge's 4 m, is set alight"), InTheEdge.bAlightAfter);
	TestEqual(TEXT("and takes no blow, because Ashen Edge's spread is fire and not a burst"), InTheEdge.Blows, 0u);
	TestEqual(TEXT("and loses no health"), InTheEdge.Lost, 0.0f, 0.01f);
	TestFalse(TEXT("the enemy 5.5 m from it, outside 4 m and inside the 7 m of the two added, is not set alight"),
			  Outside.bAlightAfter);
	TestEqual(TEXT("and takes no blow"), Outside.Blows, 0u);
	return true;
}

#endif // WITH_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmTouchOffConeStrikesTest,
	"Cataclysm.TouchOffBursts.WithTheConeRowABurstStrikesFiveMetresBeyondAt150AndNothingOnTheUsersSide",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Touch Off's cone row (DEM-SW-S-6, `consume_spread_cone_metres` 6): "each one fires a 6 meter cone pointing away from
 * you instead of a 3 meter circle". A burning enemy 6.5 m out; one not burning 5 m beyond it, outside a 3 m circle and
 * inside the 6 m cone; one not burning 2 m on the user's side of it, inside a 3 m circle and outside the cone. The burst
 * strikes the burning enemy and the one beyond at the Special slot's 150% and sets the one beyond alight; the one on the
 * user's side takes nothing and stays unlit, so the burst's damage and its fire both follow the cone.
 */
bool FCataclysmTouchOffConeStrikesTest::RunTest(const FString&)
{
	using namespace CataclysmTouchOffBurstsTest;
	UWorld* World = MakeWorld(*this);
	if (!World)
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	TArray<FEnemy> Enemies;
	Enemies.Add({FVector(6.5f * M, 0.0f, 0.0f), /*bBurning=*/true});
	Enemies.Add({FVector(11.5f * M, 0.0f, 0.0f), /*bBurning=*/false});
	Enemies.Add({FVector(4.5f * M, 0.0f, 0.0f), /*bBurning=*/false});
	const FLane Lane = TouchOff(*this, World, FVector::ZeroVector, Enemies, /*bShotgun=*/false, /*bAshenEdge=*/false,
								TEXT("CONE"), /*bCone=*/true);
	if (!Lane.bRan)
	{
		return false;
	}
	const FEnemy& Burning = Enemies[0];
	const FEnemy& Beyond = Enemies[1];
	const FEnemy& UsersSide = Enemies[2];

	TestEqual(TEXT("two burst blows: the burning enemy's own and the one 5 m beyond it"), Lane.BurstBlows, 2);
	TestEqual(TEXT("the burning enemy takes its own burst, at 150%"), Burning.Lost, 150.0f, 0.5f);
	TestEqual(TEXT("THE ENEMY 5 M BEYOND, OUTSIDE A 3 M CIRCLE, TAKES THE CONE'S BURST AT 150%"), Beyond.Lost, 150.0f,
			  0.5f);
	TestEqual(TEXT("in one blow"), Beyond.Blows, 1u);
	TestTrue(TEXT("and the cone's burst sets it alight"), Beyond.bAlightAfter);
	TestEqual(TEXT("THE ENEMY 2 M ON THE USER'S SIDE, INSIDE A 3 M CIRCLE, TAKES NOTHING"), UsersSide.Lost, 0.0f, 0.01f);
	TestEqual(TEXT("and no blow resolves on it"), UsersSide.Blows, 0u);
	TestFalse(TEXT("and it is not set alight"), UsersSide.bAlightAfter);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmTouchOffConeOnceEachTest,
	"Cataclysm.TouchOffBursts.WithTheConeRowAnEnemyInTwoConesTakesOneUnlessTheSkillCanShotgun",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * With the cone row, two burning enemies at 4 m and 5 m in a line from the user, and one not burning at 8 m. The first
 * one's cone reaches all three; the second's reaches itself and the one at 8 m, not the first, which is behind it.
 * Without the shotgun stat each takes one burst, three blows; with it, five blows: one on the first and two on each of
 * the others, in its own lane.
 */
bool FCataclysmTouchOffConeOnceEachTest::RunTest(const FString&)
{
	using namespace CataclysmTouchOffBurstsTest;
	UWorld* World = MakeWorld(*this);
	if (!World)
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	const auto Three = []()
	{
		TArray<FEnemy> Enemies;
		Enemies.Add({FVector(4.0f * M, 0.0f, 0.0f), /*bBurning=*/true});
		Enemies.Add({FVector(5.0f * M, 0.0f, 0.0f), /*bBurning=*/true});
		Enemies.Add({FVector(8.0f * M, 0.0f, 0.0f), /*bBurning=*/false});
		return Enemies;
	};
	TArray<FEnemy> Once = Three();
	TArray<FEnemy> Shotgun = Three();
	const FLane OnceLane = TouchOff(*this, World, FVector::ZeroVector, Once, /*bShotgun=*/false, /*bAshenEdge=*/false,
									TEXT("CONE, ONE BURST EACH"), /*bCone=*/true);
	const FLane ShotgunLane = TouchOff(*this, World, FVector(0.0f, LaneApart, 0.0f), Shotgun, /*bShotgun=*/true,
									   /*bAshenEdge=*/false, TEXT("CONE, SHOTGUN"), /*bCone=*/true);
	if (!OnceLane.bRan || !ShotgunLane.bRan)
	{
		return false;
	}

	TestEqual(TEXT("WITHOUT THE SHOTGUN STAT, THREE BURST BLOWS, ONE ON EACH"), OnceLane.BurstBlows, 3);
	for (const FEnemy& Each : Once)
	{
		TestEqual(TEXT("without the shotgun stat each takes one burst, 150"), Each.Lost, 150.0f, 0.5f);
		TestEqual(TEXT("in one blow"), Each.Blows, 1u);
	}
	TestEqual(TEXT("with the shotgun stat, five burst blows"), ShotgunLane.BurstBlows, 5);
	TestEqual(TEXT("the first, behind the second's cone, takes one, 150"), Shotgun[0].Lost, 150.0f, 0.5f);
	TestEqual(TEXT("the second, in both cones, takes both, 300"), Shotgun[1].Lost, 300.0f, 1.0f);
	TestEqual(TEXT("the one at 8 m, in both cones, takes both, 300"), Shotgun[2].Lost, 300.0f, 1.0f);
	return true;
}
