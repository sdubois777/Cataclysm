// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmClassResourceAttributeSet.h"
#include "AbilitySystem/CataclysmCommand.h"
#include "AbilitySystem/CataclysmMinion.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmStatPipeline.h"
#include "AbilitySystem/CataclysmTargeting.h"
#include "AbilitySystem/CataclysmTeams.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "Engine/World.h"
#include "GameFramework/Controller.h"
#include "Misc/ScopeExit.h"
#include "Tests/CataclysmTestWorld.h"

/**
 * Dominion, `Ritualist_keystone_a_kA`, the owner's Ritualist tree edit of 2026-12-20: "When one of your minions dies,
 * it possesses the nearest non boss enemy. The possessed enemy reserves the same amount of fervour as the original
 * minion." `UCataclysmCommand::TakeTheNearestOnAFollowersDeath`, called by the death hook. The row is read by
 * `Cataclysm.Passives.DominionTakesTheNearestEnemyWhenARealRitualistsMinionDies`; these hold the flag by hand.
 *
 * WHAT WAS RULED that day by the coordinating session: the nearest non-boss enemy within 10 m of where the follower
 * died; chains allowed; the thrall reserves the larger of the lost follower's reserve and 30 times the creature's
 * rarity scale (30, 45, 60, 90); with no room, the oldest follower is released, as Subjugate releases one; any weapon.
 *
 * THE USER IS A CREATURE'S BODY ON THE PLAYERS' SIDE with a pool of Fervour, as `Cataclysm.WarDeathDeliveryTwo.` builds
 * one. EVERY DEATH GOES BY THE ROUTE THE GAME TAKES: the follower's health set to nought.
 */
namespace CataclysmDominionTest
{
	constexpr float M = 100.0f;
	constexpr float LaneApart = 100.0f * M;

	UCataclysmAbilitySystemComponent* SystemOf(const AActor* Actor)
	{
		return Cast<UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(Actor));
	}

	/** A character on `Team`'s side at `Where` with 1000 health; on the players' side, a Fervour pool of `Pool`. */
	ACataclysmEnemyCharacter* BodyAt(UWorld* World, const FVector& Where, ECataclysmTeam Team, float Pool = 150.0f)
	{
		FActorSpawnParameters Spawn;
		Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		ACataclysmEnemyCharacter* Made = World->SpawnActor<ACataclysmEnemyCharacter>(
			ACataclysmEnemyCharacter::StaticClass(), Where, FRotator::ZeroRotator, Spawn);
		if (!Made)
		{
			return nullptr;
		}
		Made->SetGenericTeamId(UCataclysmTeams::IdFor(Team));
		Made->SetHealth(1000.0f);
		Made->SetAttackDamage(0.0f);
		// ITS OWN BRAIN STOPPED, so nothing walks or strikes while a test reads who stands where.
		if (AController* Brain = Made->GetController())
		{
			Brain->UnPossess();
		}
		UAbilitySystemComponent* System = Made->GetAbilitySystemComponent();
		if (System && Team == ECataclysmTeam::Players)
		{
			if (!System->GetSet<UCataclysmClassResourceAttributeSet>())
			{
				System->AddAttributeSetSubobject(NewObject<UCataclysmClassResourceAttributeSet>(Made));
			}
			System->SetNumericAttributeBase(UCataclysmClassResourceAttributeSet::GetMaxClassResourceAttribute(), Pool);
			System->SetNumericAttributeBase(UCataclysmClassResourceAttributeSet::GetClassResourceAttribute(), Pool);
		}
		return Made;
	}

	/** An enemy at `Where` of rarity step `Step` (0 Common, 1 Elite, 4 the first boss rung). */
	ACataclysmEnemyCharacter* EnemyAt(UWorld* World, const FVector& Where, int32 Step = 0)
	{
		ACataclysmEnemyCharacter* Enemy = BodyAt(World, Where, ECataclysmTeam::Monsters);
		if (Enemy && Step > 0)
		{
			Enemy->SetRarityStep(Step);
			Enemy->SetHealth(1000.0f);
		}
		return Enemy;
	}

	/** Dominion's flag on `Who`, or nothing. */
	void HoldDominion(const AActor* Who, bool bHeld)
	{
		UCataclysmAbilitySystemComponent* System = SystemOf(Who);
		if (!System)
		{
			return;
		}
		TMap<FName, FCataclysmStatInputs> Inputs;
		if (bHeld)
		{
			FCataclysmStatModifier Row;
			Row.Bucket = ECataclysmStatBucket::Flat;
			Row.Source = ECataclysmModifierSource::PassiveKeystone;
			Row.Value = 1.0f;
			FCataclysmStatInputs& Line = Inputs.FindOrAdd(FName(UCataclysmCommand::MinionDeathTakesNearestEnemyStat));
			Line.Base = 0.0f;
			Line.Modifiers.Add(Row);
		}
		System->SetStatInputs(MoveTemp(Inputs));
	}

	/** An imp of `Commander`'s at `Where`, holding `Reserve` of its pool. */
	ACataclysmMinion* ImpAt(AActor* Commander, const FVector& Where, float Reserve)
	{
		ACataclysmMinion* Imp =
			ACataclysmMinion::Spawn(Commander, Where, /*Lifetime=*/60.0f, /*bBurns=*/false, TEXT("Imp"));
		if (Imp)
		{
			Imp->SetOwner(Commander);
			if (AController* Brain = Imp->GetController())
			{
				Brain->UnPossess();
			}
			UCataclysmCommand::HoldReserve(Commander, Imp, Reserve);
		}
		return Imp;
	}

	/** Write `Who`'s health to nought, which is how anything dies. */
	void Kill(AActor* Who)
	{
		if (UAbilitySystemComponent* System = UCataclysmTargeting::AbilitySystemOf(Who))
		{
			System->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetHealthAttribute(), 0.0f);
		}
	}

	bool Commands(const AActor* Commander, const AActor* Follower)
	{
		return Follower && UCataclysmCommand::CommanderOf(Follower) == Commander;
	}

	float ReserveOf(const ACataclysmCharacterBase* Follower)
	{
		return Follower ? Follower->ReservedFervour : -1.0f;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmDominionTakesTheNearestTest,
	"Cataclysm.Dominion.AFollowersDeathTakesTheNearestNonBossEnemyWithinTenMetres",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * An imp reserving 10 dies at P. A boss stands 2 m from P, A 4 m, B 8 m. LANE 0, DOMINION: A is taken, reserving 30
 * (the larger of 10 and a Common's 30); the boss, nearer, is passed over; B stays an enemy. LANE 1, CONTROL, no
 * Dominion, the same bodies: nothing is taken. LANE 2, DOMINION, one enemy 12 m from P and none nearer: nothing is
 * taken, the reach being 10 m.
 */
bool FCataclysmDominionTakesTheNearestTest::RunTest(const FString&)
{
	using namespace CataclysmDominionTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	for (int32 Lane = 0; Lane < 3; ++Lane)
	{
		const FVector Origin(0.0f, LaneApart * Lane, 0.0f);
		const FVector P = Origin + FVector(20.0f * M, 0.0f, 0.0f);
		ACataclysmEnemyCharacter* User = BodyAt(World, Origin, ECataclysmTeam::Players);
		ACataclysmEnemyCharacter* Boss = Lane == 2 ? nullptr : EnemyAt(World, P + FVector(0.0f, 2.0f * M, 0.0f),
			ACataclysmEnemyCharacter::FirstBossRarityStep);
		ACataclysmEnemyCharacter* A = Lane == 2 ? nullptr : EnemyAt(World, P + FVector(0.0f, -4.0f * M, 0.0f));
		ACataclysmEnemyCharacter* B = Lane == 2 ? nullptr : EnemyAt(World, P + FVector(8.0f * M, 0.0f, 0.0f));
		ACataclysmEnemyCharacter* Far = Lane == 2 ? EnemyAt(World, P + FVector(12.0f * M, 0.0f, 0.0f)) : nullptr;
		if (!TestTrue(TEXT("set-up: a user and the enemies"), User && (Lane == 2 ? Far != nullptr : (Boss && A && B))))
		{
			return false;
		}
		if (Lane != 2 && !TestTrue(TEXT("set-up: the boss is a boss"), Boss->IsBoss()))
		{
			return false;
		}
		HoldDominion(User, /*bHeld=*/Lane != 1);
		ACataclysmMinion* Imp = ImpAt(User, P, 10.0f);
		if (!TestNotNull(TEXT("set-up: an imp"), Imp))
		{
			return false;
		}
		Kill(Imp);
		AddInfo(FString::Printf(TEXT("DOMINION lane %d: A taken %d (reserving %.1f), boss %d, B %d, far %d"), Lane,
								Commands(User, A), ReserveOf(A), Commands(User, Boss), Commands(User, B),
								Commands(User, Far)));
		if (Lane == 0)
		{
			TestTrue(TEXT("THE IMP'S DEATH TAKES A, THE NEAREST ENEMY THAT IS NOT A BOSS"), Commands(User, A));
			TestEqual(TEXT("reserving 30, the larger of the imp's 10 and a Common's 30"), ReserveOf(A), 30.0f, 0.001f);
			TestFalse(TEXT("the boss, nearer, is passed over"), Commands(User, Boss));
			TestFalse(TEXT("and B, farther, stays an enemy: one taken for one death"), Commands(User, B));
		}
		else if (Lane == 1)
		{
			TestFalse(TEXT("control: without Dominion the imp's death takes nobody"),
					  Commands(User, A) || Commands(User, B) || Commands(User, Boss));
		}
		else
		{
			TestFalse(TEXT("an enemy 12 m from where the imp died is beyond the 10 m and is not taken"),
					  Commands(User, Far));
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmDominionReserveTest,
	"Cataclysm.Dominion.TheThrallReservesTheLargerOfTheLostReserveAndThirtyTimesItsRarityScale",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * LANE 0: an imp reserving 50 dies 3 m from a Common: the Common reserves 50, the imp's, which is more than 30. LANE 1:
 * an imp reserving 10 dies 3 m from an Elite: the Elite reserves 45, 30 times an Elite's 1.5, which is more than 10.
 */
bool FCataclysmDominionReserveTest::RunTest(const FString&)
{
	using namespace CataclysmDominionTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	for (int32 Lane = 0; Lane < 2; ++Lane)
	{
		const FVector Origin(0.0f, LaneApart * Lane, 0.0f);
		const FVector P = Origin + FVector(20.0f * M, 0.0f, 0.0f);
		ACataclysmEnemyCharacter* User = BodyAt(World, Origin, ECataclysmTeam::Players);
		ACataclysmEnemyCharacter* Enemy = EnemyAt(World, P + FVector(3.0f * M, 0.0f, 0.0f), /*Step=*/Lane);
		HoldDominion(User, /*bHeld=*/true);
		ACataclysmMinion* Imp = User ? ImpAt(User, P, Lane == 0 ? 50.0f : 10.0f) : nullptr;
		if (!TestTrue(TEXT("set-up: a user, an enemy and an imp"), User && Enemy && Imp))
		{
			return false;
		}
		Kill(Imp);
		AddInfo(FString::Printf(TEXT("DOMINION RESERVE lane %d: taken %d, reserving %.2f"), Lane,
								Commands(User, Enemy), ReserveOf(Enemy)));
		TestTrue(TEXT("the enemy is taken"), Commands(User, Enemy));
		TestEqual(Lane == 0 ? TEXT("A COMMON TAKEN FOR AN IMP RESERVING 50 RESERVES 50, THE IMP'S")
							: TEXT("AN ELITE TAKEN FOR AN IMP RESERVING 10 RESERVES 45, 30 TIMES 1.5"),
				  ReserveOf(Enemy), Lane == 0 ? 50.0f : 45.0f, 0.001f);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmDominionChainsTest,
	"Cataclysm.Dominion.AThrallItTookDyingTakesTheNextNearest",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Chains are allowed, ruled 2026-12-20: a thrall Dominion took is a follower, so its death takes the next. An imp dies
 * at P; A, 3 m from P, is taken. A dies; B, 4 m from A and 7 m from P, is taken. B dies; nothing stands within 10 m of
 * it, and nothing is taken.
 */
bool FCataclysmDominionChainsTest::RunTest(const FString&)
{
	using namespace CataclysmDominionTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	const FVector P(20.0f * M, 0.0f, 0.0f);
	ACataclysmEnemyCharacter* User = BodyAt(World, FVector::ZeroVector, ECataclysmTeam::Players);
	ACataclysmEnemyCharacter* A = EnemyAt(World, P + FVector(3.0f * M, 0.0f, 0.0f));
	ACataclysmEnemyCharacter* B = EnemyAt(World, P + FVector(7.0f * M, 0.0f, 0.0f));
	ACataclysmEnemyCharacter* Far = EnemyAt(World, P + FVector(40.0f * M, 0.0f, 0.0f));
	HoldDominion(User, /*bHeld=*/true);
	ACataclysmMinion* Imp = User ? ImpAt(User, P, 10.0f) : nullptr;
	if (!TestTrue(TEXT("set-up: a user, three enemies and an imp"), User && A && B && Far && Imp))
	{
		return false;
	}

	Kill(Imp);
	if (!TestTrue(TEXT("the imp's death takes A"), Commands(User, A)))
	{
		return false;
	}
	TestFalse(TEXT("and not B"), Commands(User, B));
	Kill(A);
	TestTrue(TEXT("A'S DEATH, A THRALL'S, TAKES B, THE NEXT NEAREST"), Commands(User, B));
	Kill(B);
	TestFalse(TEXT("and B's death takes nothing, none standing within 10 m of it"), Commands(User, Far));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmDominionReleasesTheOldestTest,
	"Cataclysm.Dominion.WithNoRoomTheOldestFollowerIsReleasedToTakeIt",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * A pool of 40. An old imp reserving 20, then a second imp reserving 10, which dies 3 m from a Common. The take needs
 * 30, and 20 plus 30 is more than 40, so the old imp is released, as Subjugate releases one ("Replace the oldest"), and
 * the Common is taken. THE CONTROL: the same with a pool of 60, where it fits, and the old imp stays.
 */
bool FCataclysmDominionReleasesTheOldestTest::RunTest(const FString&)
{
	using namespace CataclysmDominionTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	for (int32 Lane = 0; Lane < 2; ++Lane)
	{
		const FVector Origin(0.0f, LaneApart * Lane, 0.0f);
		const FVector P = Origin + FVector(20.0f * M, 0.0f, 0.0f);
		ACataclysmEnemyCharacter* User = BodyAt(World, Origin, ECataclysmTeam::Players, Lane == 0 ? 40.0f : 60.0f);
		ACataclysmEnemyCharacter* Enemy = EnemyAt(World, P + FVector(3.0f * M, 0.0f, 0.0f));
		HoldDominion(User, /*bHeld=*/true);
		ACataclysmMinion* Old = User ? ImpAt(User, Origin + FVector(0.0f, 2.0f * M, 0.0f), 20.0f) : nullptr;
		CataclysmTestWorld::RunClock(World, 0.1f);
		ACataclysmMinion* Imp = User ? ImpAt(User, P, 10.0f) : nullptr;
		if (!TestTrue(TEXT("set-up: a user, an enemy and two imps"), User && Enemy && Old && Imp))
		{
			return false;
		}
		Kill(Imp);
		const bool bOldStays = IsValid(Old) && !UCataclysmSkillEffects::IsDead(Old) && Commands(User, Old);
		AddInfo(FString::Printf(TEXT("DOMINION ROOM lane %d: taken %d, old imp stays %d"), Lane,
								Commands(User, Enemy), bOldStays));
		TestTrue(TEXT("the enemy is taken"), Commands(User, Enemy));
		if (Lane == 0)
		{
			TestFalse(TEXT("WITH NO ROOM THE OLD IMP IS RELEASED TO MAKE IT"), bOldStays);
		}
		else
		{
			TestTrue(TEXT("control: with room the old imp stays"), bOldStays);
		}
	}
	return true;
}

#endif // WITH_AUTOMATION_TESTS
