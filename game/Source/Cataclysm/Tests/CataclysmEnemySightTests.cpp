// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmTeams.h"
#include "AbilitySystemComponent.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "Character/CataclysmEnemyController.h"
#include "Character/CataclysmLegionaryCharacter.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "Components/BoxComponent.h"
#include "Dungeon/CataclysmDungeonFloor.h"
#include "Dungeon/CataclysmDungeonGameMode.h"
#include "Dungeon/CataclysmFloorBrief.h"
#include "Empire/CataclysmDungeonKind.h"
#include "Engine/World.h"
#include "Misc/ScopeExit.h"
#include "Player/CataclysmPlayerState.h"
#include "Tests/CataclysmTestWorld.h"

/**
 * An enemy that has noticed nobody sees in a cone and not through walls, and forgets five seconds after it saw somebody last.
 * The project owner, 2026-12-06 (issue #3188), `docs/Cataclysm_GDD_v2.md`, "How an enemy notices the player". What being
 * struck and the call do is `Cataclysm.Notice.`.
 *
 * EVERY ENEMY HERE LOOKS ALONG +X FROM THE ORIGIN AND NOTICES FROM 15 M. WHAT IS ASKED IS `ChooseTarget`, which every think
 * asks. NO WORLD HERE IS TICKED: nobody walks, no brain thinks by itself, and the clock moves only where a test moves it.
 */
namespace CataclysmEnemySightTest
{
	constexpr float SightM = 100.0f;

	/** An ordinary character of a side, with this much health and a blow of nought. */
	ACataclysmEnemyCharacter* SightStandIn(UWorld* World, const FVector& At, ECataclysmTeam Side, float Health = 1000.0f)
	{
		ACataclysmEnemyCharacter* Made = World->SpawnActor<ACataclysmEnemyCharacter>(At, FRotator::ZeroRotator);
		if (Made)
		{
			Made->SetGenericTeamId(UCataclysmTeams::IdFor(Side));
			Made->SetHealth(Health);
			Made->SetAttackDamage(0.0f);
		}
		return Made;
	}

	ACataclysmEnemyController* SightBrainOf(const APawn* Whom)
	{
		return Whom ? Cast<ACataclysmEnemyController>(Whom->GetController()) : nullptr;
	}

	/** Whom it would go after now, or null. */
	AActor* SightChoiceOf(const APawn* Whom)
	{
		const ACataclysmEnemyController* Brain = SightBrainOf(Whom);
		return Brain ? Brain->ChooseTarget() : nullptr;
	}

	/** A wall across the X axis at `X`, ten metres wide, blocking the visibility channel. */
	AActor* SightWall(UWorld* World, float X)
	{
		AActor* Wall = World->SpawnActor<AActor>(FVector(X, 0.0f, 0.0f), FRotator::ZeroRotator);
		if (Wall)
		{
			UBoxComponent* Solid = NewObject<UBoxComponent>(Wall);
			Solid->InitBoxExtent(FVector(20.0f, 500.0f, 500.0f));
			Solid->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
			Solid->SetCollisionObjectType(ECC_WorldStatic);
			Solid->SetCollisionResponseToAllChannels(ECR_Block);
			Wall->SetRootComponent(Solid);
			Solid->RegisterComponent();
			Wall->SetActorLocation(FVector(X, 0.0f, 0.0f));
		}
		return Wall;
	}

	/** Where somebody stands `Metres` away, `Degrees` round from the way the enemy looks. */
	FVector SightAt(float Metres, float Degrees)
	{
		return FRotator(0.0f, Degrees, 0.0f).RotateVector(FVector(Metres * SightM, 0.0f, 0.0f));
	}
}

#define CATACLYSM_SIGHT_TEST(TestClass, TestName) \
	IMPLEMENT_SIMPLE_AUTOMATION_TEST(TestClass, TestName, \
		EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter) \
	bool TestClass::RunTest(const FString& Parameters)

/**
 * THE CONE AND THE RING. Ten metres away somebody is seen up to 60 degrees to either side and no further; three metres away
 * they are noticed from behind. AND ONE BEHIND IT DOES NOT HIDE ONE IN FRONT that stands further off.
 */
CATACLYSM_SIGHT_TEST(FCataclysmSightConeTest,
	"Cataclysm.EnemySight.AnEnemySeesInAConeOfAHundredAndTwentyDegreesAndAllRoundWithinThreeMetres")
{
	using namespace CataclysmEnemySightTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	ACataclysmEnemyCharacter* Enemy = SightStandIn(World, FVector::ZeroVector, ECataclysmTeam::Monsters);
	ACataclysmEnemyCharacter* Somebody = SightStandIn(World, SightAt(10.0f, 0.0f), ECataclysmTeam::Players);
	if (!TestTrue(TEXT("set-up: an enemy and somebody"), Enemy && Somebody)
		|| !TestTrue(TEXT("set-up: ten metres is within its notice distance"), Enemy->NoticesFromCm() > 10.0f * SightM))
	{
		return false;
	}
	for (const float Seen : {0.0f, 55.0f, -55.0f})
	{
		Somebody->SetActorLocation(SightAt(10.0f, Seen));
		TestTrue(FString::Printf(TEXT("**%.0f degrees round, 10 m away: seen**"), Seen), SightChoiceOf(Enemy) == Somebody);
	}
	for (const float Unseen : {65.0f, -65.0f, 120.0f, 180.0f})
	{
		Somebody->SetActorLocation(SightAt(10.0f, Unseen));
		TestNull(FString::Printf(TEXT("**%.0f degrees round, 10 m away: not seen**"), Unseen), SightChoiceOf(Enemy));
	}
	Somebody->SetActorLocation(SightAt(2.9f, 180.0f));
	TestTrue(TEXT("**2.9 m behind it: noticed**"), SightChoiceOf(Enemy) == Somebody);
	Somebody->SetActorLocation(SightAt(5.0f, 180.0f));
	TestNull(TEXT("**5 m behind it: not noticed**"), SightChoiceOf(Enemy));

	ACataclysmEnemyCharacter* InFront = SightStandIn(World, SightAt(12.0f, 0.0f), ECataclysmTeam::Players);
	TestTrue(TEXT("**with one 5 m behind and one 12 m in front it goes for the one in front**"),
			 InFront && SightChoiceOf(Enemy) == InFront);
	return true;
}

/** A WALL HIDES SOMEBODY IN THE CONE, and once it is gone they are seen. */
CATACLYSM_SIGHT_TEST(FCataclysmSightWallTest, "Cataclysm.EnemySight.AWallHidesWhoeverStandsBehindIt")
{
	using namespace CataclysmEnemySightTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	ACataclysmEnemyCharacter* Enemy = SightStandIn(World, FVector::ZeroVector, ECataclysmTeam::Monsters);
	ACataclysmEnemyCharacter* Somebody = SightStandIn(World, SightAt(10.0f, 0.0f), ECataclysmTeam::Players);
	AActor* Wall = SightWall(World, 6.0f * SightM);
	if (!TestTrue(TEXT("set-up: an enemy, somebody and a wall between"), Enemy && Somebody && Wall))
	{
		return false;
	}
	TestNull(TEXT("**behind the wall they are not seen**"), SightChoiceOf(Enemy));
	Wall->Destroy();
	TestTrue(TEXT("**with the wall gone they are**"), SightChoiceOf(Enemy) == Somebody);
	return true;
}

/**
 * ONCE IT HAS NOTICED SOMEBODY IT CHOOSES THE NEAREST ALL ROUND, AND WALLS HIDE NOBODY FROM IT, UNTIL IT HAS SEEN NOBODY FOR
 * FIVE SECONDS. It sees somebody, they go behind it, and it still goes after them; a wall comes between, and five seconds
 * after it saw them last it has forgotten. ONE NEARER BEHIND THE WALL DOES NOT MAKE IT FORGET WHILE ANOTHER IS IN SIGHT.
 */
CATACLYSM_SIGHT_TEST(FCataclysmSightForgetTest,
	"Cataclysm.EnemySight.AnEnemyThatNoticedSomebodyLooksAllRoundUntilItHasSeenNobodyForFiveSeconds")
{
	using namespace CataclysmEnemySightTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	ACataclysmEnemyCharacter* Enemy = SightStandIn(World, FVector::ZeroVector, ECataclysmTeam::Monsters);
	ACataclysmEnemyCharacter* Somebody = SightStandIn(World, SightAt(10.0f, 0.0f), ECataclysmTeam::Players);
	ACataclysmEnemyController* Brain = SightBrainOf(Enemy);
	if (!TestTrue(TEXT("set-up: an enemy with a brain and somebody"), Enemy && Somebody && Brain))
	{
		return false;
	}
	// ITS THINK AND NOT THE QUESTION ALONE: a think is what remembers. IT IS TURNED BACK AFTER EACH, because a think faces it.
	const auto Thinks = [&]()
	{
		Brain->Think();
		Enemy->SetActorLocationAndRotation(FVector::ZeroVector, FRotator::ZeroRotator);
		return Brain->CurrentTarget.Get();
	};
	TestTrue(TEXT("set-up: it sees them"), Thinks() == Somebody);
	Somebody->SetActorLocation(SightAt(10.0f, 180.0f));
	TestTrue(TEXT("**behind it now, they are still gone after**"), Thinks() == Somebody);

	AActor* Wall = SightWall(World, -6.0f * SightM);
	if (!TestNotNull(TEXT("set-up: a wall between"), Wall))
	{
		return false;
	}
	World->TimeSeconds += 4.9;
	TestTrue(TEXT("**4.9 seconds behind a wall: still gone after**"), Thinks() == Somebody);
	World->TimeSeconds += 0.2;
	TestNull(TEXT("**5.1 seconds behind a wall: forgotten**"), Thinks());

	Somebody->SetActorLocation(SightAt(12.0f, 0.0f));
	TestTrue(TEXT("set-up: it sees them again"), Thinks() == Somebody);
	ACataclysmEnemyCharacter* Hidden = SightStandIn(World, SightAt(8.0f, 180.0f), ECataclysmTeam::Players);
	Somebody->SetActorLocation(SightAt(12.0f, 90.0f));
	for (int32 Second = 0; Second < 7; ++Second)
	{
		World->TimeSeconds += 1.0;
		Thinks();
	}
	TestTrue(TEXT("**seven seconds on, the nearest behind a wall and another in the open at its side: not forgotten**"),
			 Hidden && Brain->HasNoticedSomebody() && Brain->CurrentTarget.Get() == Hidden);
	return true;
}

/**
 * THE FIVE SECONDS DO NOT RUN WHILE IT CANNOT LOOK. It fights somebody, flees from them for eight seconds, as Morale Break sends
 * it, and when that is over it stands with its back to them ten metres off: it fights on. The same after eight seconds of a
 * stun. CONTROL: one that had noticed nobody notices nobody by fleeing.
 */
CATACLYSM_SIGHT_TEST(FCataclysmSightFlightTest, "Cataclysm.EnemySight.OneThatFledOrWasStunnedForEightSecondsFightsOn")
{
	using namespace CataclysmEnemySightTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	ACataclysmEnemyCharacter* Enemy = SightStandIn(World, FVector::ZeroVector, ECataclysmTeam::Monsters);
	ACataclysmEnemyCharacter* Somebody = SightStandIn(World, SightAt(10.0f, 180.0f), ECataclysmTeam::Players);
	ACataclysmEnemyController* Brain = SightBrainOf(Enemy);
	if (!TestTrue(TEXT("set-up: an enemy with a brain and somebody behind it"), Enemy && Somebody && Brain))
	{
		return false;
	}
	const auto Thinks = [&]()
	{
		const ECataclysmBrainAction Did = Brain->Think();
		Enemy->SetActorLocationAndRotation(FVector::ZeroVector, FRotator::ZeroRotator);
		return Did;
	};
	const auto EightSeconds = [&](ECataclysmBrainAction Expected)
	{
		bool bAllTheWhile = true;
		for (int32 Quarter = 0; Quarter < 32; ++Quarter)
		{
			bAllTheWhile &= Thinks() == Expected;
			World->TimeSeconds += 0.25;
		}
		return bAllTheWhile;
	};
	const auto Flees = [&]()
	{
		Enemy->FleeFrom(Somebody->GetActorLocation(), World->GetTimeSeconds() + 100.0f);
		const bool bFled = EightSeconds(ECataclysmBrainAction::Fleeing);
		Enemy->StopFleeing();
		return bFled;
	};

	TestTrue(TEXT("set-up: it flees for eight seconds"), Flees());
	Thinks();
	TestNull(TEXT("**CONTROL: it had noticed nobody, and notices nobody afterwards**"), Brain->CurrentTarget.Get());

	ACataclysmEnemyController::NoteDamage(Enemy, Somebody);
	TestTrue(TEXT("set-up: struck, it has noticed them and flees for eight seconds"), Flees());
	Thinks();
	TestTrue(TEXT("**after its flight it fights on**"), Brain->CurrentTarget.Get() == Somebody);

	UCataclysmSkillEffects::ApplyStun(Somebody, Enemy, 8.1f, 0.0f, /*bStunIsDesigned=*/true);
	if (!TestTrue(TEXT("set-up: it is stunned"), UCataclysmSkillEffects::IsStunned(Enemy)))
	{
		return false;
	}
	for (int32 Quarter = 0; Quarter < 32; ++Quarter)
	{
		Thinks();
		World->TimeSeconds += 0.25;
	}
	TestTrue(TEXT("**eight seconds on, all of them stunned, it still knows them**"), Brain->HasNoticedSomebody());
	return true;
}

/**
 * WHO NOTICES ALL ROUND AND THROUGH WALLS: an enemy at the Boss rung, one whose notice distance a rule multiplies, a Horde's
 * wave for one, one that Madness holds, and whatever stands on the player's side. Each looks away from somebody 10 m off.
 */
CATACLYSM_SIGHT_TEST(FCataclysmSightKeepTest,
	"Cataclysm.EnemySight.ABossAHordesWaveAMaddenedOneAndThePlayersSideNoticeAllRound")
{
	using namespace CataclysmEnemySightTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	ACataclysmEnemyCharacter* Enemy = SightStandIn(World, FVector::ZeroVector, ECataclysmTeam::Monsters);
	ACataclysmEnemyCharacter* Somebody = SightStandIn(World, SightAt(10.0f, 180.0f), ECataclysmTeam::Players);
	if (!TestTrue(TEXT("set-up: an enemy and somebody behind it"), Enemy && Somebody))
	{
		return false;
	}
	TestNull(TEXT("CONTROL: an ordinary enemy does not notice them"), SightChoiceOf(Enemy));
	TestTrue(TEXT("**one on the player's side notices the enemy behind it**"),
			 (Somebody->SetActorRotation(FRotator(0.0f, 180.0f, 0.0f)), SightChoiceOf(Somebody) == Enemy));

	Enemy->SightRadiusMultiplier = FCataclysmDungeonFloorRules::HordeSightRadiusMultiplier;
	TestTrue(TEXT("**one of a Horde's wave does**"), SightChoiceOf(Enemy) == Somebody);
	Enemy->SightRadiusMultiplier = 1.0f;
	TestNull(TEXT("CONTROL: back in an ordinary dungeon it does not"), SightChoiceOf(Enemy));

	UAbilitySystemComponent* System = Enemy->GetAbilitySystemComponent();
	if (TestNotNull(TEXT("set-up: its ability system"), System))
	{
		System->AddLooseGameplayTag(UCataclysmTeams::MadnessTag());
		TestTrue(TEXT("set-up: Madness holds it"), UCataclysmTeams::IsMaddened(Enemy));
		TestTrue(TEXT("**maddened, it does**"), SightChoiceOf(Enemy) == Somebody);
		System->RemoveLooseGameplayTag(UCataclysmTeams::MadnessTag());
	}

	ACataclysmEnemyCharacter* Boss = SightStandIn(World, SightAt(20.0f, 180.0f), ECataclysmTeam::Monsters);
	if (TestNotNull(TEXT("set-up: another"), Boss))
	{
		Boss->SetActorRotation(FRotator(0.0f, 180.0f, 0.0f));
		TestNull(TEXT("CONTROL: at the Common rung it does not"), SightChoiceOf(Boss));
		Boss->SetRarityStep(ACataclysmEnemyCharacter::FirstBossRarityStep);
		TestTrue(TEXT("**at the Boss rung it does**"), SightChoiceOf(Boss) == Somebody);
	}
	return true;
}

/** A SOLDIER TAKES WHAT ITS SQUADMATE SEES, and the squadmate sees in its own cone. */
CATACLYSM_SIGHT_TEST(FCataclysmSightSquadTest, "Cataclysm.EnemySight.ASoldierIsAlertedOnlyByWhatItsSquadmateSees")
{
	using namespace CataclysmEnemySightTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	ACataclysmLegionaryCharacter* Mate = World->SpawnActor<ACataclysmLegionaryCharacter>(
		ACataclysmLegionaryCharacter::StaticClass(), FVector::ZeroVector, FRotator::ZeroRotator, Params);
	ACataclysmLegionaryCharacter* Far = World->SpawnActor<ACataclysmLegionaryCharacter>(
		ACataclysmLegionaryCharacter::StaticClass(), SightAt(60.0f, 90.0f), FRotator::ZeroRotator, Params);
	ACataclysmEnemyCharacter* Somebody = SightStandIn(World, SightAt(8.0f, 180.0f), ECataclysmTeam::Players);
	if (!TestTrue(TEXT("set-up: two soldiers and somebody"), Mate && Far && Somebody))
	{
		return false;
	}
	Mate->PackGroup = 7;
	Far->PackGroup = 7;
	TestNull(TEXT("**behind its squadmate's back nobody is seen for it**"), SightChoiceOf(Far));
	Mate->SetActorRotation(FRotator(0.0f, 180.0f, 0.0f));
	TestTrue(TEXT("**once the squadmate looks that way it goes after them too**"), SightChoiceOf(Far) == Somebody);
	return true;
}

/**
 * A FLOOR'S BOSS NOTICES WHOEVER STANDS IN ITS ROOM, from its far corner, whichever way it looks; one outside the room and
 * past its notice distance it does not. AND AN ENEMY AT A LOWER RUNG IN THE SAME PLACE NOTICES FROM ITS OWN DISTANCE.
 */
CATACLYSM_SIGHT_TEST(FCataclysmSightBossRoomTest, "Cataclysm.EnemySight.AFloorsBossNoticesItsWholeRoom")
{
	using namespace CataclysmEnemySightTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	ACataclysmPlayerState* State = World->SpawnActor<ACataclysmPlayerState>();
	APlayerController* Controller = World->SpawnActor<APlayerController>();
	ACataclysmPlayerCharacter* Player =
		World->SpawnActor<ACataclysmPlayerCharacter>(FVector::ZeroVector, FRotator::ZeroRotator);
	ACataclysmDungeonGameMode* Mode = World->SpawnActor<ACataclysmDungeonGameMode>();
	if (!TestTrue(TEXT("set-up: a player and a dungeon"), State && Controller && Player && Mode))
	{
		return false;
	}
	Controller->SetPlayerState(State);
	Controller->Possess(Player);
	Mode->StartPlay();
	Mode->DungeonSubType = ECataclysmDungeonSubType::Elite;
	if (!TestTrue(TEXT("set-up: an Elite floor was reached"), Mode->GoToFloor(2))
		|| !TestTrue(TEXT("set-up: with a boss's room"), Mode->CurrentFloor->GetPlan().HasBossRoom()))
	{
		return false;
	}
	const FCataclysmFloorPlan& Plan = Mode->CurrentFloor->GetPlan();
	Mode->ClearFloorEnemies();
	const FVector Up(0.0, 0.0, 100.0);
	const FVector Corner = Mode->CurrentFloor->WorldOfCell(Plan.BossRoom.Min) + Up;
	const FVector Opposite = Mode->CurrentFloor->WorldOfCell(Plan.BossRoom.Max - FIntPoint(1, 1)) + Up;
	ACataclysmEnemyCharacter* Boss = SightStandIn(World, Corner, ECataclysmTeam::Monsters);
	if (!TestNotNull(TEXT("set-up: a creature in the corner"), Boss))
	{
		return false;
	}
	// ITS OWN NOTICE DISTANCE MADE SHORT, so that the opposite corner is past it in every room's size.
	Boss->SightRadiusMultiplier = 0.2f;
	Boss->SetActorRotation((Corner - Opposite).Rotation());
	Player->SetActorLocation(Opposite);
	TestNull(TEXT("CONTROL: at the Common rung it does not notice the opposite corner"), SightChoiceOf(Boss));
	Boss->SetRarityStep(ACataclysmEnemyCharacter::FirstBossRarityStep);
	TestTrue(TEXT("**at the Boss rung it does**"), SightChoiceOf(Boss) == Player);
	Player->SetActorLocation(Mode->CurrentFloor->EntranceWorld() + Up);
	TestNull(TEXT("**somebody at the entrance, outside its room, it does not**"), SightChoiceOf(Boss));
	return true;
}

#undef CATACLYSM_SIGHT_TEST

#endif // WITH_AUTOMATION_TESTS
