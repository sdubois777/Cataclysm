// Copyright Cataclysm project. All rights reserved.

/**
 * A FLICKER'S ARRIVALS AMONG REAL BODIES. Group `Cataclysm.FlickerArrivals.`.
 *
 * Each arrival of `Mode=Flicker` (Everywhere at Once, Danse Macabre) is put behind the enemy it strikes, its capsule
 * touching that enemy's (`UCataclysmMovement::PlaceBehind`), ruled by the coordinating session on 2026-12-19. Until
 * then the arrival was a sweep toward the enemy's centre, and a real enemy standing between stopped it short: the
 * caster arrived behind the wrong enemy and struck the chosen one from metres away. Demonic batch 4's window found it.
 * `Cataclysm.Skills.AFlickerArrivesAtEachEnemyInTurnAndCannotBeHit` used fighters with overlap-only collision, which a
 * sweep passes through, so it could not see it. These are real characters, whose capsules block one another.
 *
 * AND ONLY AN ENEMY THE CASTER CAN SEE, ruled the same day: an arrival is not swept, so without a check it would carry the
 * caster through a wall. The flicker passes over an enemy with a wall between, as Shadow Step does.
 *
 * AND AN ARRIVAL IS NOTED ONCE AS AN INSTANT MOVE, group `Cataclysm.InstantMoveNoted.`, the last test of this file.
 */

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmClassResourceAttributeSet.h"
#include "AbilitySystem/CataclysmMovement.h"
#include "AbilitySystem/CataclysmSkillShape.h"
#include "AbilitySystem/CataclysmSkillSlots.h"
#include "AbilitySystem/CataclysmSkillTemplate.h"
#include "AbilitySystem/CataclysmSkillTemplates.h"
#include "AbilitySystem/CataclysmTargeting.h"
#include "AbilitySystem/CataclysmTeams.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "Components/BoxComponent.h"
#include "Engine/TargetPoint.h"
#include "Engine/World.h"
#include "GameFramework/Controller.h"
#include "Misc/ScopeExit.h"
#include "Tests/CataclysmTestWorld.h"

namespace CataclysmFlickerArrivalsTest
{
	constexpr float M = 100.0f;
	constexpr float Health = 100000.0f;
	constexpr float LaneApart = 60.0f * M;

	/**
	 * Everywhere at Once's cell from `game/Data/WeaponSkills.csv`, WITHOUT ITS `Burn=1`, so the only health an enemy
	 * loses is an arrival's blow; and its tags.
	 */
	constexpr const TCHAR* FlickerCell =
		TEXT("Mode=Flicker; Range=10; Duration=4; Interval=0.33; RearHits=1; Untargetable=1");
	constexpr const TCHAR* FlickerTags = TEXT("Item.Weapon.Dagger, Element.Demonic, Type.Strike, Type.Melee, "
											  "Stat.Defense.Evasion, Keyword.DoT.Burn, Slot.Ultimate");

	UCataclysmAbilitySystemComponent* SystemOf(const AActor* Actor)
	{
		return Cast<UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(Actor));
	}

	/** Stop `Body`'s AI controller, so it neither attacks, walks nor turns while the test runs. */
	void StopBrain(APawn* Body)
	{
		if (AController* Brain = Body ? Body->GetController() : nullptr)
		{
			Brain->UnPossess();
		}
	}

	/** A real character on `Team`'s side at `Where`, facing `Yaw`, with `Health`, its brain stopped. */
	ACataclysmEnemyCharacter* BodyAt(UWorld* World, const FVector& Where, float Yaw, ECataclysmTeam Team)
	{
		FActorSpawnParameters Spawn;
		Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		ACataclysmEnemyCharacter* Made = World->SpawnActor<ACataclysmEnemyCharacter>(
			ACataclysmEnemyCharacter::StaticClass(), Where, FRotator(0.0f, Yaw, 0.0f), Spawn);
		if (Made)
		{
			StopBrain(Made);
			Made->SetActorRotation(FRotator(0.0f, Yaw, 0.0f));
			Made->SetGenericTeamId(UCataclysmTeams::IdFor(Team));
			Made->SetHealth(Health);
			Made->SetAttackDamage(Team == ECataclysmTeam::Players ? 100.0f : 0.0f);
			if (Team == ECataclysmTeam::Players)
			{
				if (UAbilitySystemComponent* System = Made->GetAbilitySystemComponent())
				{
					if (!System->GetSet<UCataclysmClassResourceAttributeSet>())
					{
						System->AddAttributeSetSubobject(NewObject<UCataclysmClassResourceAttributeSet>(Made));
					}
					System->SetNumericAttributeBase(UCataclysmClassResourceAttributeSet::GetMaxClassResourceAttribute(),
													150.0f);
					System->SetNumericAttributeBase(UCataclysmClassResourceAttributeSet::GetClassResourceAttribute(),
													150.0f);
				}
			}
		}
		return Made;
	}

	float LostBy(const AActor* Actor)
	{
		const UAbilitySystemComponent* System = UCataclysmTargeting::AbilitySystemOf(Actor);
		return System ? System->GetNumericAttribute(UCataclysmVitalAttributeSet::GetMaxHealthAttribute())
				- System->GetNumericAttribute(UCataclysmVitalAttributeSet::GetHealthAttribute())
					  : -1.0f;
	}

	UCataclysmMovementSkill* GrantFlicker(const AActor* Who)
	{
		UCataclysmAbilitySystemComponent* System = SystemOf(Who);
		if (!System)
		{
			return nullptr;
		}
		const FGameplayAbilitySpecHandle Handle = System->GiveAbilityInSlot(
			UCataclysmMovementSkill::StaticClass(), ECataclysmAbilitySlot::Ultimate, /*Level=*/1, const_cast<AActor*>(Who));
		FGameplayAbilitySpec* Spec = Handle.IsValid() ? System->FindAbilitySpecFromHandle(Handle) : nullptr;
		UCataclysmMovementSkill* Granted = Spec ? Cast<UCataclysmMovementSkill>(Spec->GetPrimaryInstance()) : nullptr;
		if (Granted)
		{
			Granted->SkillName = TEXT("Everywhere at Once");
			Granted->Params = UCataclysmSkillShapes::ParseParams(FlickerCell);
			Granted->SkillTags = UCataclysmSkillShapes::TagsFromCell(FlickerTags);
			Granted->FervourCostOverride = 0.0f;
		}
		return Granted;
	}

	bool UseAimedAt(const AActor* Who, UCataclysmSkillTemplate* Skill, const FVector& Point)
	{
		UWorld* World = Who ? Who->GetWorld() : nullptr;
		ATargetPoint* There = World ? World->SpawnActor<ATargetPoint>(Point, FRotator::ZeroRotator) : nullptr;
		UCataclysmAbilitySystemComponent* System = SystemOf(Who);
		if (!Skill || !There || !System)
		{
			return false;
		}
		Skill->ClickedTarget = There;
		return System->TryActivateAbility(Skill->GetCurrentAbilitySpecHandle());
	}

	/** A solid face across the floor, 40 m wide, whose near side is at `NearFace`, facing `Facing`, and `DeepCm` thick. */
	AActor* WallFacing(UWorld* World, const FVector& NearFace, const FVector& Facing, float DeepCm = 40.0f)
	{
		const FVector Out = Facing.GetSafeNormal2D();
		const FVector Centre = NearFace - Out * DeepCm * 0.5f;
		const FRotator Turned = Out.Rotation();
		AActor* Wall = World->SpawnActor<AActor>(Centre, Turned);
		if (!Wall)
		{
			return nullptr;
		}
		UBoxComponent* Solid = NewObject<UBoxComponent>(Wall);
		Solid->InitBoxExtent(FVector(DeepCm * 0.5f, 20.0f * M, 5.0f * M));
		Solid->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
		Solid->SetCollisionObjectType(ECC_WorldStatic);
		Solid->SetCollisionResponseToAllChannels(ECR_Block);
		Wall->SetRootComponent(Solid);
		Solid->RegisterComponent();
		Wall->SetActorLocationAndRotation(Centre, Turned);
		return Wall;
	}

	/** Whether `Mover` stands behind `Creature`, opposite its facing, their capsules touching (within 2 cm). */
	bool TouchingBehind(const AActor* Mover, const AActor* Creature)
	{
		const float Touching = UCataclysmTargeting::BodyRadiusOf(Mover) + UCataclysmTargeting::BodyRadiusOf(Creature)
			+ UCataclysmMovement::BehindGapCm;
		const FVector Off = Mover->GetActorLocation() - Creature->GetActorLocation();
		return FMath::Abs(static_cast<float>(Off.Size2D()) - Touching) <= 2.0f
			&& FVector::DotProduct(Off.GetSafeNormal2D(), Creature->GetActorForwardVector()) < 0.0f;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmFlickerArrivesBehindEachRealEnemyTest,
	"Cataclysm.FlickerArrivals.FlickerArrivesBehindEachRealEnemyInALineAndStrikesIt",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * WALL LANE, 60 m off: a second caster, an enemy 3 m ahead of it in the open, and an enemy 6 m to its side with a wall
 * between them, both inside the flicker's 10 m. The flicker gathers both, but all four arrivals are behind the one in
 * the open, and the one behind the wall is never struck.
 *
 * Three real enemies in a line at 3, 6 and 9 m, each facing the caster at the origin. Four arrivals: the cast's, then
 * three driven directly. After each, exactly one enemy has newly lost health, and the caster stands behind THAT enemy,
 * its capsule touching it. The order of the circle is not assumed. Three in a line and four arrivals mean at least one
 * arrival crosses another enemy's body (the fourth goes from the far end back to the first), which is where a sweep
 * stopped short.
 */
bool FCataclysmFlickerArrivesBehindEachRealEnemyTest::RunTest(const FString&)
{
	using namespace CataclysmFlickerArrivalsTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	ACataclysmEnemyCharacter* User = BodyAt(World, FVector::ZeroVector, 0.0f, ECataclysmTeam::Players);
	TArray<ACataclysmEnemyCharacter*> Enemies;
	for (const float Metres : {3.0f, 6.0f, 9.0f})
	{
		Enemies.Add(BodyAt(World, FVector(Metres * M, 0.0f, 0.0f), /*Yaw=*/180.0f, ECataclysmTeam::Monsters));
	}
	if (!TestTrue(TEXT("every body spawned"), User && Enemies[0] && Enemies[1] && Enemies[2]))
	{
		return false;
	}
	UCataclysmMovementSkill* Flicker = GrantFlicker(User);
	if (!TestNotNull(TEXT("the flicker granted"), Flicker))
	{
		return false;
	}

	const FVector Lane(LaneApart, 0.0f, 0.0f);
	ACataclysmEnemyCharacter* LaneUser = BodyAt(World, Lane, 0.0f, ECataclysmTeam::Players);
	ACataclysmEnemyCharacter* InTheOpen = BodyAt(World, Lane + FVector(3.0f * M, 0.0f, 0.0f), 180.0f, ECataclysmTeam::Monsters);
	ACataclysmEnemyCharacter* BehindTheWall =
		BodyAt(World, Lane + FVector(0.0f, 6.0f * M, 0.0f), -90.0f, ECataclysmTeam::Monsters);
	AActor* Wall = WallFacing(World, Lane + FVector(0.0f, 3.0f * M, 0.0f), FVector(0.0f, -1.0f, 0.0f));
	UCataclysmMovementSkill* LaneFlicker = LaneUser ? GrantFlicker(LaneUser) : nullptr;
	if (!TestTrue(TEXT("WALL LANE: every body, the wall and the flicker"),
				  LaneUser && InTheOpen && BehindTheWall && Wall && LaneFlicker))
	{
		return false;
	}

	TArray<float> Lost = {0.0f, 0.0f, 0.0f};
	TArray<int32> TimesStruck = {0, 0, 0};
	const auto CheckArrival = [&](int32 Arrival)
	{
		int32 NewlyStruck = INDEX_NONE;
		int32 HowMany = 0;
		for (int32 Each = 0; Each < Enemies.Num(); ++Each)
		{
			const float Now = LostBy(Enemies[Each]);
			if (Now > Lost[Each] + 0.01f)
			{
				NewlyStruck = Each;
				++HowMany;
			}
			Lost[Each] = Now;
		}
		TestEqual(FString::Printf(TEXT("arrival %d struck exactly one enemy"), Arrival), HowMany, 1);
		if (NewlyStruck == INDEX_NONE)
		{
			return;
		}
		++TimesStruck[NewlyStruck];
		const FVector At = User->GetActorLocation();
		const FVector Its = Enemies[NewlyStruck]->GetActorLocation();
		TestTrue(FString::Printf(TEXT("arrival %d stands behind the enemy it struck (%.0f m), touching it: the caster is "
									  "at X %.1f cm, the enemy at X %.1f cm"),
								 Arrival, Its.X / M, At.X, Its.X),
				 TouchingBehind(User, Enemies[NewlyStruck]));
	};

	TestTrue(TEXT("the flicker was used"), UseAimedAt(User, Flicker, Enemies[0]->GetActorLocation()));
	TestEqual(TEXT("it gathered the three enemies"), Flicker->EnemiesHit, 3);
	TestEqual(TEXT("and arrived once at once"), Flicker->Arrivals, 1);
	CheckArrival(1);
	// DRIVEN DIRECTLY, as the first flicker test drives it, so no time passes and no other blow is struck.
	for (int32 Arrival = 2; Arrival <= 4; ++Arrival)
	{
		Flicker->FlickerOnce();
		CheckArrival(Arrival);
	}
	TestEqual(TEXT("four arrivals"), Flicker->Arrivals, 4);
	TestTrue(TEXT("every enemy was struck at least once"),
			 TimesStruck[0] >= 1 && TimesStruck[1] >= 1 && TimesStruck[2] >= 1);

	TestTrue(TEXT("WALL LANE: the flicker was used"), UseAimedAt(LaneUser, LaneFlicker, InTheOpen->GetActorLocation()));
	TestEqual(TEXT("WALL LANE: it gathered both enemies, the one behind the wall included"), LaneFlicker->EnemiesHit, 2);
	TestTrue(TEXT("WALL LANE: its first arrival is behind the enemy in the open"), TouchingBehind(LaneUser, InTheOpen));
	for (int32 Arrival = 2; Arrival <= 4; ++Arrival)
	{
		LaneFlicker->FlickerOnce();
		TestTrue(FString::Printf(TEXT("WALL LANE: arrival %d is behind the enemy in the open again"), Arrival),
				 TouchingBehind(LaneUser, InTheOpen));
	}
	TestEqual(TEXT("WALL LANE: four arrivals"), LaneFlicker->Arrivals, 4);
	TestTrue(TEXT("WALL LANE: the enemy in the open was struck"), LostBy(InTheOpen) > 0.0f);
	TestEqual(TEXT("WALL LANE: the enemy behind the wall was never struck"), LostBy(BehindTheWall), 0.0f, 0.01f);
	TestTrue(TEXT("WALL LANE: and the caster is still on its side of the wall"),
			 LaneUser->GetActorLocation().Y < Lane.Y + 3.0f * M);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmFlickerArrivalNotedOnceTest,
	"Cataclysm.InstantMoveNoted.AnArrivalAtACreatureWithItsBackToAWallIsNoGroundWalked",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * AN ARRIVAL IS NO GROUND WALKED, ALSO WHERE THERE IS NO ROOM BEHIND THE CREATURE. An enemy 6 m away, facing the caster,
 * stands with its back to a wall 20 m thick, so the first arrival is beside it, on the caster's side. CONTROL: one in the
 * open, whose arrival is behind it. Each caster's place is sampled before the arrival and after it, as the game samples it
 * every quarter of a second, and the metres walked may not have grown. Until 2026-12-21 the arrival beside it was noted
 * twice, and the sample counted its whole length as walked. Prints "ARRIVAL NOTED".
 */
bool FCataclysmFlickerArrivalNotedOnceTest::RunTest(const FString&)
{
	using namespace CataclysmFlickerArrivalsTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	for (const bool bBackToAWall : {false, true})
	{
		const TCHAR* Which = bBackToAWall ? TEXT("back to a wall") : TEXT("CONTROL, in the open");
		const FVector Began(bBackToAWall ? LaneApart : 0.0f, 0.0f, 0.0f);
		const FVector Ahead(1.0f, 0.0f, 0.0f);
		ACataclysmEnemyCharacter* User = BodyAt(World, Began, 0.0f, ECataclysmTeam::Players);
		ACataclysmEnemyCharacter* Enemy = BodyAt(World, Began + Ahead * 6.0f * M, 180.0f, ECataclysmTeam::Monsters);
		UCataclysmMovementSkill* Flicker = User ? GrantFlicker(User) : nullptr;
		const UCataclysmAbilitySystemComponent* System = SystemOf(User);
		if (!TestTrue(*FString::Printf(TEXT("%s: set-up: the caster, the enemy and the flicker"), Which),
					  User && Enemy && Flicker && System))
		{
			return false;
		}
		if (bBackToAWall)
		{
			const float ItsRadius = UCataclysmTargeting::BodyRadiusOf(Enemy);
			TestNotNull(TEXT("set-up: the wall behind the enemy"),
						WallFacing(World, Enemy->GetActorLocation() + Ahead * (ItsRadius + 1.0f), -Ahead, /*DeepCm=*/20.0f * M));
		}

		UCataclysmMovement::SampleStep(User);
		const float WalkedBefore = System->MetresWalkedTotal();
		TestTrue(*FString::Printf(TEXT("%s: set-up: the flicker was used"), Which),
				 UseAimedAt(User, Flicker, Enemy->GetActorLocation()));
		UCataclysmMovement::SampleStep(User);
		const float Walked = System->MetresWalkedTotal() - WalkedBefore;

		const float Jumped = static_cast<float>(FVector::Dist2D(Began, User->GetActorLocation())) / M;
		const bool bPastIt = User->GetActorLocation().X > Enemy->GetActorLocation().X;
		AddInfo(FString::Printf(TEXT("ARRIVAL NOTED: %s: %d arrival, %.2f m from where the caster stood, %s the enemy; %.2f m "
									 "counted as walked"),
								Which, Flicker->Arrivals, Jumped, bPastIt ? TEXT("behind") : TEXT("in front of"), Walked));

		TestEqual(*FString::Printf(TEXT("%s: set-up: one arrival"), Which), Flicker->Arrivals, 1);
		TestTrue(*FString::Printf(TEXT("%s: set-up: it ended metres away"), Which), Jumped > 4.0f);
		TestEqual(*FString::Printf(TEXT("%s: set-up: it ended behind the enemy where there is room, and else beside it"), Which),
				  bPastIt, !bBackToAWall);
		TestEqual(*FString::Printf(TEXT("**%s: none of it is ground walked**"), Which), Walked, 0.0f, 0.01f);
	}
	return true;
}

#endif // WITH_AUTOMATION_TESTS
