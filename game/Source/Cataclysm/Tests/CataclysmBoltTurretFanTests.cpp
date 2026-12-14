// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmAllResistanceAttributeSet.h"
#include "AbilitySystem/CataclysmClassResourceAttributeSet.h"
#include "AbilitySystem/CataclysmCombatAttributeSet.h"
#include "AbilitySystem/CataclysmMinion.h"
#include "AbilitySystem/CataclysmProjectile.h"
#include "AbilitySystem/CataclysmSkillTemplates.h"
#include "AbilitySystem/CataclysmStatPipeline.h"
#include "AbilitySystem/CataclysmTargeting.h"
#include "AbilitySystem/CataclysmTeams.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "AbilitySystemComponent.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "GameplayTagContainer.h"
#include "Items/CataclysmWeaponSlotsComponent.h"
#include "Misc/ScopeExit.h"
#include "Player/CataclysmPlayerState.h"
#include "Tests/CataclysmTestWorld.h"

/**
 * THE BOLT TURRET'S TRAVELLING BOLTS AND ITS FAN, 2026-12-14. The owner ruled that a machine's shot drawn and described
 * as a projectile travels: "Yes, they should be travelling bolts. As should any other skill that uses a projectile like
 * that." The coordinating session ruled the Bolt Turret's speed, 3000 (its Minion Types row), and WAR-XB-S-1, "Your Bolt
 * Turret fires 3 bolts in a fan each volley, each bolt dealing 40% less damage", as two rows: `machine_extra_bolts` 2,
 * read since Ballista's fan, and `machine_every_bolt_less_percent` 40, new (`ACataclysmMinion::EveryBoltDamageFactor`),
 * which lowers the main bolt too.
 *
 * A possessed player holding a War Crossbow stands 10 metres south of the origin and places a Bolt Turret there with its
 * own Bolt Turret skill (`DeployOne`), so the turret carries the skill's row tags, as the row's scope asks. Creatures on
 * the monsters' side, with no armour, evasion, block or resistance, stand east of it. Critical strikes are silenced by
 * the test world. ONE BLOW (`TurretOneBlow`) is the turret's direct blow on a creature, measured in each test.
 *
 * Registered under `Cataclysm.BoltTurretFan.`, which no other group's name begins with. Helper names carry `Turret` so
 * no unity build meets two of one name.
 */
namespace CataclysmBoltTurretFanTest
{
	constexpr float TurretM = 100.0f;
	constexpr float TurretSixtieth = 1.0f / 60.0f;
	const FName TurretSkillRow(TEXT("War_Crossbow_Special"));

	struct FTurretPlayer
	{
		ACataclysmPlayerState* State = nullptr;
		ACataclysmPlayerCharacter* Character = nullptr;
		UCataclysmAbilitySystemComponent* System = nullptr;

		bool IsUsable() const { return State && Character && System; }
	};

	/** A possessed player holding a War Crossbow, 10 metres south of the origin, with Fervour to reserve. */
	FTurretPlayer TurretPlayerIn(UWorld* World)
	{
		FTurretPlayer Out;
		Out.State = World->SpawnActor<ACataclysmPlayerState>();
		APlayerController* Controller = World->SpawnActor<APlayerController>();
		ACataclysmPlayerCharacter* Character =
			World->SpawnActor<ACataclysmPlayerCharacter>(FVector(0.0f, -10.0f * TurretM, 0.0f), FRotator::ZeroRotator);
		if (!Out.State || !Controller || !Character)
		{
			return Out;
		}
		Controller->SetPlayerState(Out.State);
		Controller->Possess(Character);
		UCataclysmAbilitySystemComponent* System = Out.State->GetCataclysmAbilitySystemComponent();
		UCataclysmWeaponSlotsComponent* Slots = Character->FindComponentByClass<UCataclysmWeaponSlotsComponent>();
		if (!System || !Slots)
		{
			return Out;
		}
		Slots->SetDamageType(TEXT("War"));
		Slots->EquipWeaponType(TEXT("Crossbow"));
		System->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetAttackDamageAttribute(), 100.0f);
		System->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetMaxHealthAttribute(), 10000.0f);
		System->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetHealthAttribute(), 10000.0f);
		System->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetMaxManaAttribute(), 1000.0f);
		System->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetManaAttribute(), 1000.0f);
		System->SetNumericAttributeBase(UCataclysmClassResourceAttributeSet::GetMaxClassResourceAttribute(), 150.0f);
		System->SetNumericAttributeBase(UCataclysmClassResourceAttributeSet::GetClassResourceAttribute(), 150.0f);
		Out.Character = Character;
		Out.System = System;
		return Out;
	}

	/** A creature on the monsters' side at `Where`, with 100,000 health and no defences. */
	ACataclysmEnemyCharacter* TurretCreatureAt(UWorld* World, const FVector& Where)
	{
		ACataclysmEnemyCharacter* Made = World->SpawnActor<ACataclysmEnemyCharacter>(Where, FRotator::ZeroRotator);
		UAbilitySystemComponent* Its = Made ? Made->GetAbilitySystemComponent() : nullptr;
		if (!Its)
		{
			return nullptr;
		}
		Made->SetGenericTeamId(UCataclysmTeams::IdFor(ECataclysmTeam::Monsters));
		Made->SetHealth(100000.0f);
		Made->SetArmour(0.0f);
		Its->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetArmorAttribute(), 0.0f);
		Its->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetEvasionAttribute(), 0.0f);
		Its->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetBlockChanceAttribute(), 0.0f);
		Its->SetNumericAttributeBase(UCataclysmAllResistanceAttributeSet::GetAllResistanceAttribute(), 0.0f);
		return Made;
	}

	float TurretHealthOf(const AActor* Actor)
	{
		const UAbilitySystemComponent* System = UCataclysmTargeting::AbilitySystemOf(Actor);
		return System ? System->GetNumericAttribute(UCataclysmVitalAttributeSet::GetHealthAttribute()) : -1.0f;
	}

	/** Every projectile `Firer` fired that still stands. */
	TArray<ACataclysmProjectile*> TurretProjectilesOf(UWorld* World, const AActor* Firer)
	{
		TArray<ACataclysmProjectile*> Found;
		for (TActorIterator<ACataclysmProjectile> It(World); It; ++It)
		{
			if (It->GetOwner() == Firer)
			{
				Found.Add(*It);
			}
		}
		return Found;
	}

	/** Step every projectile `Firer` fired, a sixtieth of a second at a time, until each has finished. */
	void TurretFlyAllOf(UWorld* World, const AActor* Firer, int32 MostSteps = 1200)
	{
		for (int32 Steps = 0; Steps < MostSteps; ++Steps)
		{
			bool bAnyFlew = false;
			for (ACataclysmProjectile* Shot : TurretProjectilesOf(World, Firer))
			{
				if (!Shot->bFinished)
				{
					Shot->Step(TurretSixtieth);
					bAnyFlew = true;
				}
			}
			if (!bAnyFlew)
			{
				return;
			}
		}
	}

	FGameplayTag TurretTag(const TCHAR* Name)
	{
		return FGameplayTag::RequestGameplayTag(FName(Name), /*ErrorIfNotFound=*/false);
	}

	/** The two rows of WAR-XB-S-1 as written: flat, requiring the Bolt Turret skill's three row tags. */
	void TurretWearsTheFan(const FTurretPlayer& Player)
	{
		FGameplayTagContainer Required;
		Required.AddTag(TurretTag(TEXT("Item.Weapon.Crossbow")));
		Required.AddTag(TurretTag(TEXT("Element.War")));
		Required.AddTag(TurretTag(TEXT("Slot.Special")));
		TMap<FName, FCataclysmStatInputs> Stats;
		for (const TPair<const TCHAR*, float>& Each : TArray<TPair<const TCHAR*, float>>{
				 {ACataclysmMinion::MachineExtraBoltsStat, 2.0f},
				 {ACataclysmMinion::MachineEveryBoltLessPercentStat, 40.0f}})
		{
			FCataclysmStatModifier Flat;
			Flat.Bucket = ECataclysmStatBucket::Flat;
			Flat.Source = ECataclysmModifierSource::GearAffix;
			Flat.Value = Each.Value;
			Flat.RequiredTags = Required;
			Stats.FindOrAdd(FName(Each.Key)).Modifiers.Add(Flat);
		}
		Player.System->SetStatInputs(MoveTemp(Stats));
	}

	/** A point `Metres` from the origin along `Degrees` from east, on the ground. */
	FVector TurretAlong(float Degrees, float Metres)
	{
		const float Radians = FMath::DegreesToRadians(Degrees);
		return FVector(FMath::Cos(Radians), FMath::Sin(Radians), 0.0f) * Metres * TurretM;
	}

	/** The world, the player, a Bolt Turret its own skill placed at the origin, and the turret's direct blow on a
	 * creature 5 metres north, which the creature then leaves. */
	struct FTurretScene
	{
		UWorld* World = nullptr;
		FTurretPlayer Player;
		ACataclysmMinion* Turret = nullptr;
		float TurretOneBlow = 0.0f;

		bool IsUsable(FAutomationTestBase& Test) const
		{
			if (!Player.IsUsable() || !Turret)
			{
				Test.AddError(TEXT("set-up: a possessed player holding a War Crossbow, and a Bolt Turret its Bolt Turret "
								   "skill placed. If the skill is missing, DT_WeaponSkills may be older than "
								   "game/Data/WeaponSkills.csv"));
				return false;
			}
			if (Turret->BoltSpeedCmPerSecond != 3000.0f)
			{
				Test.AddError(FString::Printf(
					TEXT("set-up: the Bolt Turret's bolt speed is %.1f, not the row's 3000. DT_MinionTypes may be older "
						 "than game/Data/MinionTypes.csv: run tools/generate_datatable_assets.py"),
					Turret->BoltSpeedCmPerSecond));
				return false;
			}
			if (TurretOneBlow <= 0.0f)
			{
				Test.AddError(TEXT("set-up: the turret's direct blow took nothing"));
				return false;
			}
			return true;
		}
	};

	FTurretScene TurretSceneIn(UWorld* World)
	{
		FTurretScene Scene;
		Scene.World = World;
		Scene.Player = TurretPlayerIn(World);
		if (!Scene.Player.IsUsable())
		{
			return Scene;
		}
		UCataclysmDeployableSkill* Skill = nullptr;
		for (const FGameplayAbilitySpec& Spec : Scene.Player.System->GetActivatableAbilities())
		{
			UCataclysmDeployableSkill* Each = Cast<UCataclysmDeployableSkill>(Spec.GetPrimaryInstance());
			if (Each && Each->SkillRow == TurretSkillRow)
			{
				Skill = Each;
			}
		}
		Scene.Turret = Skill ? Skill->DeployOne(TEXT("BoltTurret")) : nullptr;
		if (!Scene.Turret)
		{
			return Scene;
		}
		Scene.Turret->SetActorLocation(FVector::ZeroVector);
		ACataclysmEnemyCharacter* Measure = TurretCreatureAt(World, FVector(0.0f, 5.0f * TurretM, 0.0f));
		if (Measure)
		{
			const float Before = TurretHealthOf(Measure);
			Scene.Turret->AttackTarget(Measure);
			Scene.TurretOneBlow = Before - TurretHealthOf(Measure);
			Measure->Destroy();
		}
		return Scene;
	}
}

#define CATACLYSM_BOLT_TURRET_FAN_TEST(TestClass, TestName) \
	IMPLEMENT_SIMPLE_AUTOMATION_TEST(TestClass, TestName, \
		EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter) \
	bool TestClass::RunTest(const FString& Parameters)

// ---------------------------------------------------------------------------
// 1. Unworn: one bolt, which travels, at the whole blow
// ---------------------------------------------------------------------------

CATACLYSM_BOLT_TURRET_FAN_TEST(FCataclysmBoltTurretFanUnwornTest,
	"Cataclysm.BoltTurretFan.UnwornItFiresOneBoltThatTravelsAndLandsItsWholeBlow")
{
	using namespace CataclysmBoltTurretFanTest;
	// THE ROW'S 3000 MAKES THE TURRET'S SHOT A BOLT: the attack its brain chooses fires one, which deals nothing while it
	// flies 8 metres and then deals the direct blow. With no row worn every bolt's factor is 1.
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const FTurretScene Scene = TurretSceneIn(World);
	if (!Scene.IsUsable(*this))
	{
		return false;
	}
	ACataclysmEnemyCharacter* Target = TurretCreatureAt(World, TurretAlong(0.0f, 8.0f));
	if (!TestNotNull(TEXT("set-up: a target 8 metres east"), Target))
	{
		return false;
	}
	const float Before = TurretHealthOf(Target);
	Scene.Turret->AttackChosenByItsBrain(Target);
	const float AtFiring = Before - TurretHealthOf(Target);
	const TArray<TWeakObjectPtr<ACataclysmProjectile>> Bolts = Scene.Turret->BoltsOfTheLastShot;
	if (!TestEqual(TEXT("UNWORN, ITS SHOT IS ONE BOLT"), Bolts.Num(), 1) || !Bolts[0].IsValid())
	{
		return false;
	}
	TestEqual(TEXT("at its whole blow: factor 1"), Bolts[0]->MachineBoltDamageFactor(), 1.0f, 0.0001f);
	TestEqual(TEXT("CONTROL: the turret's every-bolt factor is 1 with no row worn"), Scene.Turret->EveryBoltDamageFactor(),
			  1.0f, 0.0001f);
	TurretFlyAllOf(World, Scene.Turret);
	const float Landed = Before - TurretHealthOf(Target);
	AddInfo(FString::Printf(TEXT("UNWORN: the target took %.3f when the bolt was fired and %.3f once it landed; one blow "
								 "%.3f"),
							AtFiring, Landed, Scene.TurretOneBlow));
	TestEqual(TEXT("IT TRAVELS: the target took nothing when it was fired"), AtFiring, 0.0f, 0.001f);
	TestEqual(TEXT("AND THE WHOLE BLOW WHEN IT LANDED"), Landed, Scene.TurretOneBlow, 0.001f * Scene.TurretOneBlow);
	return true;
}

// ---------------------------------------------------------------------------
// 2. Worn: three bolts, each at 60%
// ---------------------------------------------------------------------------

CATACLYSM_BOLT_TURRET_FAN_TEST(FCataclysmBoltTurretFanWornTest,
	"Cataclysm.BoltTurretFan.WornItFiresThreeBoltsAndEachLandsSixtyPercentOfItsBlow")
{
	using namespace CataclysmBoltTurretFanTest;
	// WAR-XB-S-1'S TWO ROWS WORN, as written. The target stands 8 metres east; an enemy stands 6 metres out on each of the
	// lines 10 degrees to either side, inside the turret's 10 metre reach. One shot fires three bolts, and each of the
	// three enemies loses 0.6 of one blow: "each bolt dealing 40% less damage", the main bolt among them.
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const FTurretScene Scene = TurretSceneIn(World);
	if (!Scene.IsUsable(*this))
	{
		return false;
	}
	ACataclysmEnemyCharacter* Target = TurretCreatureAt(World, TurretAlong(0.0f, 8.0f));
	ACataclysmEnemyCharacter* Right = TurretCreatureAt(World, TurretAlong(-10.0f, 6.0f));
	ACataclysmEnemyCharacter* Left = TurretCreatureAt(World, TurretAlong(10.0f, 6.0f));
	if (!TestTrue(TEXT("set-up: a target and an enemy on each side line"), Target && Right && Left))
	{
		return false;
	}
	TurretWearsTheFan(Scene.Player);
	const float TargetBefore = TurretHealthOf(Target);
	const float RightBefore = TurretHealthOf(Right);
	const float LeftBefore = TurretHealthOf(Left);
	Scene.Turret->AttackChosenByItsBrain(Target);
	const TArray<TWeakObjectPtr<ACataclysmProjectile>> Bolts = Scene.Turret->BoltsOfTheLastShot;
	if (!TestEqual(TEXT("WORN, ONE SHOT FIRES 3 BOLTS"), Bolts.Num(), 3) || !Bolts[0].IsValid() || !Bolts[1].IsValid()
		|| !Bolts[2].IsValid())
	{
		return false;
	}
	TestEqual(TEXT("THE MAIN BOLT'S FACTOR IS 0.6"), Bolts[0]->MachineBoltDamageFactor(), 0.6f, 0.0001f);
	TestEqual(TEXT("and one extra's"), Bolts[1]->MachineBoltDamageFactor(), 0.6f, 0.0001f);
	TestEqual(TEXT("and the other's"), Bolts[2]->MachineBoltDamageFactor(), 0.6f, 0.0001f);
	TurretFlyAllOf(World, Scene.Turret);
	const float TargetTook = TargetBefore - TurretHealthOf(Target);
	const float RightTook = RightBefore - TurretHealthOf(Right);
	const float LeftTook = LeftBefore - TurretHealthOf(Left);
	AddInfo(FString::Printf(TEXT("WORN: the target took %.3f, the sides %.3f and %.3f; one blow %.3f"), TargetTook,
							RightTook, LeftTook, Scene.TurretOneBlow));
	TestEqual(TEXT("THE TARGET, STRUCK BY THE MAIN BOLT, LOSES 0.6 OF ONE BLOW"), TargetTook, 0.6f * Scene.TurretOneBlow,
			  0.001f * Scene.TurretOneBlow);
	TestEqual(TEXT("AND EACH SIDE ENEMY, STRUCK BY AN EXTRA BOLT, 0.6: one side"), RightTook,
			  0.6f * Scene.TurretOneBlow, 0.001f * Scene.TurretOneBlow);
	TestEqual(TEXT("and the other"), LeftTook, 0.6f * Scene.TurretOneBlow, 0.001f * Scene.TurretOneBlow);
	return true;
}

#endif // WITH_AUTOMATION_TESTS
