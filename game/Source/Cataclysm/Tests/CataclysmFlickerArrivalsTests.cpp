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
#include "Engine/TargetPoint.h"
#include "Engine/World.h"
#include "GameFramework/Controller.h"
#include "Misc/ScopeExit.h"
#include "Tests/CataclysmTestWorld.h"

namespace CataclysmFlickerArrivalsTest
{
	constexpr float M = 100.0f;
	constexpr float Health = 100000.0f;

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
	return true;
}

#endif // WITH_AUTOMATION_TESTS
