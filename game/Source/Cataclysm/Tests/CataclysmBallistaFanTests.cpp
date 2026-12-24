// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmAllResistanceAttributeSet.h"
#include "AbilitySystem/CataclysmClassResourceAttributeSet.h"
#include "AbilitySystem/CataclysmCombatAttributeSet.h"
#include "AbilitySystem/CataclysmMinion.h"
#include "AbilitySystem/CataclysmNecromancerArmy.h"
#include "AbilitySystem/CataclysmProjectile.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmSkillTemplates.h"
#include "AbilitySystem/CataclysmStatPipeline.h"
#include "AbilitySystem/CataclysmTargeting.h"
#include "AbilitySystem/CataclysmTeams.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "AbilitySystem/CataclysmWeaponSkills.h"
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
#include "Save/CataclysmSaveApply.h"
#include "Save/CataclysmSaveGather.h"
#include "Save/CataclysmSaveRecords.h"
#include "Tests/CataclysmTestWorld.h"

/**
 * BALLISTA'S FAN, WAR-SPR-S-1, 2026-12-10: "Your Ballista fires 2-4 additional bolts in a fan, each dealing 40% less
 * damage". The plan `ballista_fan_plan.md` (J1-J6), accepted by the coordinating session that day, and its ruling of the
 * swing: only the attack the machine's brain chose (`AttackChosenByItsBrain`) fires a bolt, the bolt carries its own
 * blow and critical strike figures from the firing and is priced when it lands against the enemy it strikes, and every
 * other caller of `AttackTarget` keeps the blow that lands at once.
 *
 * A Ballista stands at the origin with its summoner, a possessed player holding a War Spear, 10 metres south. Creatures
 * on the monsters' side, with no armour, evasion, block or resistance, stand east of it. Critical strikes are silenced
 * by the test world. ONE BLOW (`FanOneBlow`) is the Ballista's direct blow on a creature, measured in each test.
 *
 * Registered under `Cataclysm.BallistaFan.`, which no other group's name begins with. Helper names carry `Fan` so no
 * unity build meets two of one name.
 */
namespace CataclysmBallistaFanTest
{
	constexpr float FanM = 100.0f;
	constexpr float FanSixtieth = 1.0f / 60.0f;
	const FName FanBallistaRow(TEXT("War_Spear_Special"));
	const FName FanIronFortressRow(TEXT("War_Spear_Ultimate"));

	struct FFanPlayer
	{
		ACataclysmPlayerState* State = nullptr;
		ACataclysmPlayerCharacter* Character = nullptr;
		UCataclysmAbilitySystemComponent* System = nullptr;

		bool IsUsable() const { return State && Character && System; }
	};

	/** A possessed player holding a War Spear, 10 metres south of the origin, with Fervour to reserve. */
	FFanPlayer FanPlayerIn(UWorld* World)
	{
		FFanPlayer Out;
		Out.State = World->SpawnActor<ACataclysmPlayerState>();
		APlayerController* Controller = World->SpawnActor<APlayerController>();
		ACataclysmPlayerCharacter* Character =
			World->SpawnActor<ACataclysmPlayerCharacter>(FVector(0.0f, -10.0f * FanM, 0.0f), FRotator::ZeroRotator);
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
		Slots->EquipWeaponType(TEXT("Spear"));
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

	/** A creature on `Team`'s side at `Where`, with 100,000 health and no defences. */
	ACataclysmEnemyCharacter* FanCreatureAt(UWorld* World, const FVector& Where,
											ECataclysmTeam Team = ECataclysmTeam::Monsters)
	{
		ACataclysmEnemyCharacter* Made = World->SpawnActor<ACataclysmEnemyCharacter>(Where, FRotator::ZeroRotator);
		UAbilitySystemComponent* Its = Made ? Made->GetAbilitySystemComponent() : nullptr;
		if (!Its)
		{
			return nullptr;
		}
		Made->SetGenericTeamId(UCataclysmTeams::IdFor(Team));
		Made->SetHealth(100000.0f);
		Made->SetArmour(0.0f);
		Its->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetArmorAttribute(), 0.0f);
		Its->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetEvasionAttribute(), 0.0f);
		Its->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetBlockChanceAttribute(), 0.0f);
		Its->SetNumericAttributeBase(UCataclysmAllResistanceAttributeSet::GetAllResistanceAttribute(), 0.0f);
		return Made;
	}

	float FanHealthOf(const AActor* Actor)
	{
		const UAbilitySystemComponent* System = UCataclysmTargeting::AbilitySystemOf(Actor);
		return System ? System->GetNumericAttribute(UCataclysmVitalAttributeSet::GetHealthAttribute()) : -1.0f;
	}

	/** What `Strike` took from `Creature`'s health. */
	float FanTakenBy(ACataclysmEnemyCharacter* Creature, TFunctionRef<void()> Strike)
	{
		const float Before = FanHealthOf(Creature);
		Strike();
		return Before - FanHealthOf(Creature);
	}

	/** A machine of `TypeName` at `Where`, summoned by the player as a load or a test summons one. */
	ACataclysmMinion* FanMachineAt(const FFanPlayer& Player, const FVector& Where, const TCHAR* TypeName)
	{
		return ACataclysmMinion::Spawn(Player.Character, Where, /*Lifetime=*/600.0f, /*bBurns=*/false, TypeName);
	}

	/** Every projectile `Firer` fired that still stands. */
	TArray<ACataclysmProjectile*> FanProjectilesOf(UWorld* World, const AActor* Firer)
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
	void FanFlyAllOf(UWorld* World, const AActor* Firer, int32 MostSteps = 1200)
	{
		for (int32 Steps = 0; Steps < MostSteps; ++Steps)
		{
			bool bAnyFlew = false;
			for (ACataclysmProjectile* Shot : FanProjectilesOf(World, Firer))
			{
				if (!Shot->bFinished)
				{
					Shot->Step(FanSixtieth);
					bAnyFlew = true;
				}
			}
			if (!bAnyFlew)
			{
				return;
			}
		}
	}

	/** The player's flat stat lines: each of `Flats`, requiring `Required`. Replaces the whole stat line. */
	void FanHolds(const FFanPlayer& Player, const TArray<TPair<const TCHAR*, float>>& Flats,
				  const FGameplayTagContainer& Required = FGameplayTagContainer())
	{
		TMap<FName, FCataclysmStatInputs> Stats;
		for (const TPair<const TCHAR*, float>& Each : Flats)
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

	/** The fan's row as written: two extra bolts, each 40% less. */
	void FanHoldsTheFan(const FFanPlayer& Player, const FGameplayTagContainer& Required = FGameplayTagContainer())
	{
		FanHolds(Player, {{ACataclysmMinion::MachineExtraBoltsStat, 2.0f},
						  {ACataclysmMinion::MachineExtraBoltLessPercentStat, 40.0f}},
				 Required);
	}

	/** The fan's row, and an increased minion damage row of `Percent` against an enemy below half its health. */
	void FanHoldsTheFanAndAWoundedRow(const FFanPlayer& Player, float Percent)
	{
		TMap<FName, FCataclysmStatInputs> Stats;
		for (const TPair<const TCHAR*, float>& Each : TArray<TPair<const TCHAR*, float>>{
				 {ACataclysmMinion::MachineExtraBoltsStat, 2.0f}, {ACataclysmMinion::MachineExtraBoltLessPercentStat, 40.0f}})
		{
			FCataclysmStatModifier Flat;
			Flat.Bucket = ECataclysmStatBucket::Flat;
			Flat.Source = ECataclysmModifierSource::GearAffix;
			Flat.Value = Each.Value;
			Stats.FindOrAdd(FName(Each.Key)).Modifiers.Add(Flat);
		}
		FCataclysmStatModifier Wounded;
		Wounded.Bucket = ECataclysmStatBucket::Increased;
		Wounded.Source = ECataclysmModifierSource::GearAffix;
		Wounded.Value = Percent;
		Wounded.Condition = ECataclysmStatCondition::TargetHealthBelowPercent;
		Wounded.ConditionValue = 50.0f;
		Stats.FindOrAdd(FName(TEXT("minion_damage"))).Modifiers.Add(Wounded);
		Player.System->SetStatInputs(MoveTemp(Stats));
	}

	/** `Creature` left at `Percent` of its health. */
	void FanWounds(ACataclysmEnemyCharacter* Creature, float Percent)
	{
		UAbilitySystemComponent* Its = Creature->GetAbilitySystemComponent();
		const float Most = Its->GetNumericAttribute(UCataclysmVitalAttributeSet::GetMaxHealthAttribute());
		Its->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetHealthAttribute(), Most * Percent / 100.0f);
	}

	/** The player's deployable skill whose row is `Row`, or null. */
	UCataclysmDeployableSkill* FanDeployableOfRow(UAbilitySystemComponent* System, FName Row)
	{
		for (const FGameplayAbilitySpec& Spec : System->GetActivatableAbilities())
		{
			UCataclysmDeployableSkill* Skill = Cast<UCataclysmDeployableSkill>(Spec.GetPrimaryInstance());
			if (Skill && Skill->SkillRow == Row)
			{
				return Skill;
			}
		}
		return nullptr;
	}

	FGameplayTag FanTag(const TCHAR* Name)
	{
		return FGameplayTag::RequestGameplayTag(FName(Name), /*ErrorIfNotFound=*/false);
	}

	/** A point `Metres` from the origin along `Degrees` from east, on the ground. */
	FVector FanAlong(float Degrees, float Metres)
	{
		const float Radians = FMath::DegreesToRadians(Degrees);
		return FVector(FMath::Cos(Radians), FMath::Sin(Radians), 0.0f) * Metres * FanM;
	}

	/** The heading of `Bolt`, in degrees from east. */
	float FanHeadingOf(const ACataclysmProjectile* Bolt)
	{
		const FVector Toward = Bolt->TravelDirection();
		return FMath::RadiansToDegrees(FMath::Atan2(Toward.Y, Toward.X));
	}

	/** The world, the player, a Ballista at the origin, and its direct blow on a creature 8 metres north. */
	struct FFanScene
	{
		UWorld* World = nullptr;
		FFanPlayer Player;
		ACataclysmMinion* Ballista = nullptr;
		float FanOneBlow = 0.0f;

		bool IsUsable(FAutomationTestBase& Test) const
		{
			if (!Player.IsUsable() || !Ballista)
			{
				Test.AddError(TEXT("set-up: a possessed player holding a War Spear, and a Ballista of its own"));
				return false;
			}
			if (Ballista->BoltSpeedCmPerSecond <= 0.0f)
			{
				Test.AddError(TEXT("set-up: the Ballista has no bolt speed. DT_MinionTypes may be older than "
								   "game/Data/MinionTypes.csv: run tools/generate_datatable_assets.py"));
				return false;
			}
			if (FanOneBlow <= 0.0f)
			{
				Test.AddError(TEXT("set-up: the Ballista's direct blow took nothing"));
				return false;
			}
			return true;
		}
	};

	FFanScene FanSceneIn(UWorld* World)
	{
		FFanScene Scene;
		Scene.World = World;
		Scene.Player = FanPlayerIn(World);
		if (!Scene.Player.IsUsable())
		{
			return Scene;
		}
		Scene.Ballista = FanMachineAt(Scene.Player, FVector::ZeroVector, TEXT("Ballista"));
		ACataclysmEnemyCharacter* Measure = FanCreatureAt(World, FVector(0.0f, 8.0f * FanM, 0.0f));
		if (Scene.Ballista && Measure)
		{
			// UNFOLDED: until it is, no rule can order a blow of it (`ACataclysmMinion::SecondsToRise`).
			Scene.Ballista->StandsReady();
			Scene.FanOneBlow = FanTakenBy(Measure, [&Scene, Measure]() { Scene.Ballista->AttackTarget(Measure); });
			Measure->Destroy();
		}
		return Scene;
	}
}

#define CATACLYSM_BALLISTA_FAN_TEST(TestClass, TestName) \
	IMPLEMENT_SIMPLE_AUTOMATION_TEST(TestClass, TestName, \
		EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter) \
	bool TestClass::RunTest(const FString& Parameters)

// ---------------------------------------------------------------------------
// 1. The bolt is a projectile carrying the direct blow
// ---------------------------------------------------------------------------

CATACLYSM_BALLISTA_FAN_TEST(FCataclysmBallistaFanShotIsABoltTest,
	"Cataclysm.BallistaFan.ItsShotIsABoltThatLandsWhatItsDirectBlowDealt")
{
	using namespace CataclysmBallistaFanTest;
	// THE BALLISTA ROW GIVES A BOLT SPEED, and the shot its brain chooses is one bolt, which deals nothing until it
	// arrives and then deals what the direct blow dealt: the same pricing, `PriceBlowAgainst`, with no row worn.
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const FFanScene Scene = FanSceneIn(World);
	if (!Scene.IsUsable(*this))
	{
		return false;
	}
	ACataclysmEnemyCharacter* Target = FanCreatureAt(World, FVector(10.0f * FanM, 0.0f, 0.0f));
	if (!TestNotNull(TEXT("set-up: a target 10 metres east"), Target))
	{
		return false;
	}
	TestEqual(TEXT("THE BALLISTA ROW GIVES A BOLT SPEED OF 4000 CENTIMETRES A SECOND"),
			  Scene.Ballista->BoltSpeedCmPerSecond, 4000.0f, 0.01f);

	const float AtFiring = FanTakenBy(Target, [&]() { Scene.Ballista->AttackChosenByItsBrain(Target); });
	TestEqual(TEXT("ITS SHOT IS ONE BOLT"), Scene.Ballista->BoltsOfTheLastShot.Num(), 1);
	TestEqual(TEXT("AND NOTHING LANDS UNTIL IT ARRIVES"), AtFiring, 0.0f, 0.01f);
	const ACataclysmProjectile* Bolt =
		Scene.Ballista->BoltsOfTheLastShot.Num() == 1 ? Scene.Ballista->BoltsOfTheLastShot[0].Get() : nullptr;
	if (!TestNotNull(TEXT("the bolt stands"), Bolt))
	{
		return false;
	}
	TestTrue(TEXT("it is a machine's bolt"), Bolt->IsAMachinesBolt());
	TestTrue(TEXT("aimed at the target"), Bolt->MachineBoltAimedAt() == Target);
	const float Landed = FanTakenBy(Target, [&]() { FanFlyAllOf(World, Scene.Ballista); });
	AddInfo(FString::Printf(TEXT("BALLISTA BOLT: speed %.0f; the direct blow took %.3f; at firing %.3f; the bolt %.3f"),
							Scene.Ballista->BoltSpeedCmPerSecond, Scene.FanOneBlow, AtFiring, Landed));
	TestEqual(TEXT("WHEN IT ARRIVES IT DEALS WHAT THE DIRECT BLOW DEALT"), Landed, Scene.FanOneBlow,
			  0.001f * Scene.FanOneBlow);
	TestTrue(TEXT("and it struck the target"), Bolt->MachineBoltStruck() == Target);
	return true;
}

// ---------------------------------------------------------------------------
// 2. J1 and J2: the main bolt passes others and follows its target
// ---------------------------------------------------------------------------

CATACLYSM_BALLISTA_FAN_TEST(FCataclysmBallistaFanMainBoltTest,
	"Cataclysm.BallistaFan.TheMainBoltPassesANearerEnemyAndFollowsItsTargetAsItMoves")
{
	using namespace CataclysmBallistaFanTest;
	// A NEARER ENEMY STANDS ON THE LINE, 5 metres east, and the target 12 metres east. After a tenth of a second of
	// flight the target steps 3 metres north. The nearer enemy loses nothing (J1), and the target loses one blow (J2).
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const FFanScene Scene = FanSceneIn(World);
	if (!Scene.IsUsable(*this))
	{
		return false;
	}
	ACataclysmEnemyCharacter* Nearer = FanCreatureAt(World, FVector(5.0f * FanM, 0.0f, 0.0f));
	ACataclysmEnemyCharacter* Target = FanCreatureAt(World, FVector(12.0f * FanM, 0.0f, 0.0f));
	if (!TestTrue(TEXT("set-up: a nearer enemy and a target"), Nearer && Target))
	{
		return false;
	}
	const float NearerBefore = FanHealthOf(Nearer);
	const float TargetBefore = FanHealthOf(Target);
	Scene.Ballista->AttackChosenByItsBrain(Target);
	for (int32 Step = 0; Step < 6; ++Step)
	{
		for (ACataclysmProjectile* Shot : FanProjectilesOf(World, Scene.Ballista))
		{
			Shot->Step(FanSixtieth);
		}
	}
	TestEqual(TEXT("set-up: the target is not yet struck when it moves"), FanHealthOf(Target), TargetBefore, 0.01f);
	Target->SetActorLocation(FVector(12.0f * FanM, 3.0f * FanM, 0.0f));
	FanFlyAllOf(World, Scene.Ballista);
	const float NearerTook = NearerBefore - FanHealthOf(Nearer);
	const float TargetTook = TargetBefore - FanHealthOf(Target);
	AddInfo(FString::Printf(TEXT("MAIN BOLT: the nearer enemy took %.3f; the target, moved 3 m, took %.3f; one blow %.3f"),
							NearerTook, TargetTook, Scene.FanOneBlow));
	TestEqual(TEXT("THE MAIN BOLT PASSES THE NEARER ENEMY ON ITS LINE (J1)"), NearerTook, 0.0f, 0.01f);
	TestEqual(TEXT("AND REACHES ITS TARGET THOUGH IT MOVED (J2): one blow"), TargetTook, Scene.FanOneBlow,
			  0.001f * Scene.FanOneBlow);
	return true;
}

// ---------------------------------------------------------------------------
// 3. The control: an enemy, and a machine with no bolt speed, strike as before
// ---------------------------------------------------------------------------

CATACLYSM_BALLISTA_FAN_TEST(FCataclysmBallistaFanControlTest,
	"Cataclysm.BallistaFan.AnEnemyAndAMachineWithNoBoltSpeedStillStrikeAtOnceThroughTheBrainsAttack")
{
	using namespace CataclysmBallistaFanTest;
	// THE CONDITION OF THE RULING: the attack the brain chose is `AttackTarget` for every creature but a machine with a
	// bolt speed. A Bolt Turret given no bolt speed, and a monster, each strike two like creatures, one through
	// `AttackChosenByItsBrain` and one through `AttackTarget`. Each pair loses the same, at once, and no projectile is
	// fired.
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const FFanPlayer Player = FanPlayerIn(World);
	if (!TestTrue(TEXT("set-up: a possessed player"), Player.IsUsable()))
	{
		return false;
	}
	ACataclysmMinion* Turret = FanMachineAt(Player, FVector::ZeroVector, TEXT("BoltTurret"));
	ACataclysmEnemyCharacter* ByBrain = FanCreatureAt(World, FVector(5.0f * FanM, 0.0f, 0.0f));
	ACataclysmEnemyCharacter* ByAttack = FanCreatureAt(World, FVector(0.0f, 5.0f * FanM, 0.0f));
	ACataclysmEnemyCharacter* Monster = FanCreatureAt(World, FVector(30.0f * FanM, 0.0f, 0.0f));
	ACataclysmEnemyCharacter* AllyByBrain =
		FanCreatureAt(World, FVector(31.0f * FanM, 0.0f, 0.0f), ECataclysmTeam::Players);
	ACataclysmEnemyCharacter* AllyByAttack =
		FanCreatureAt(World, FVector(29.0f * FanM, 0.0f, 0.0f), ECataclysmTeam::Players);
	if (!TestTrue(TEXT("set-up: a Bolt Turret, a monster and four creatures"),
				  Turret && ByBrain && ByAttack && Monster && AllyByBrain && AllyByAttack))
	{
		return false;
	}
	Monster->SetAttackDamage(50.0f);
	// NO BOLT SPEED BY HAND. The Bolt Turret's row has given 3000 since the owner's travelling-bolts ruling of 2026-12-14,
	// and no machine with a shot has a row of nought now; the ruling's condition is about a machine with none, which a
	// Minion Types row may still state.
	Turret->BoltSpeedCmPerSecond = 0.0f;

	const float TurretBrain = FanTakenBy(ByBrain, [&]() { Turret->AttackChosenByItsBrain(ByBrain); });
	const float TurretAttack = FanTakenBy(ByAttack, [&]() { Turret->AttackTarget(ByAttack); });
	const float MonsterBrain = FanTakenBy(AllyByBrain, [&]() { Monster->AttackChosenByItsBrain(AllyByBrain); });
	const float MonsterAttack = FanTakenBy(AllyByAttack, [&]() { Monster->AttackTarget(AllyByAttack); });
	AddInfo(FString::Printf(TEXT("CONTROL: the turret took %.3f by its brain's attack and %.3f by AttackTarget; the monster "
								 "%.3f and %.3f; projectiles %d"),
							TurretBrain, TurretAttack, MonsterBrain, MonsterAttack,
							FanProjectilesOf(World, Turret).Num() + FanProjectilesOf(World, Monster).Num()));
	TestTrue(TEXT("set-up: each blow took something"), TurretAttack > 0.0f && MonsterAttack > 0.0f);
	TestEqual(TEXT("A MACHINE WITH NO BOLT SPEED STRIKES AT ONCE, AS AttackTarget DOES"), TurretBrain, TurretAttack,
			  0.001f * TurretAttack);
	TestEqual(TEXT("AND SO DOES AN ENEMY"), MonsterBrain, MonsterAttack, 0.001f * MonsterAttack);
	TestEqual(TEXT("and neither fired a projectile"),
			  FanProjectilesOf(World, Turret).Num() + FanProjectilesOf(World, Monster).Num(), 0);
	TestEqual(TEXT("and the turret fired no bolt"), Turret->BoltsOfTheLastShot.Num(), 0);
	return true;
}

// ---------------------------------------------------------------------------
// 4. A row reaches one machine skill
// ---------------------------------------------------------------------------

CATACLYSM_BALLISTA_FAN_TEST(FCataclysmBallistaFanPlacingTagsTest,
	"Cataclysm.BallistaFan.AMachineCarriesItsPlacingSkillsRowTagsSoASlotSpecialRowReachesOnlyBallistas")
{
	using namespace CataclysmBallistaFanTest;
	// THE PLAYER'S OWN BALLISTA AND IRON FORTRESS each place a ballista (`DeployOne`). The first carries Ballista's row
	// tags, the second Iron Fortress's. With the fan requiring `Item.Weapon.Spear, Slot.Special`, the first fires two
	// extra bolts and the second none (J6). CONTROL: the two share one type row, so their own type tags cannot tell
	// them apart.
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const FFanPlayer Player = FanPlayerIn(World);
	UCataclysmDeployableSkill* Ballista = Player.IsUsable() ? FanDeployableOfRow(Player.System, FanBallistaRow) : nullptr;
	UCataclysmDeployableSkill* Fortress =
		Player.IsUsable() ? FanDeployableOfRow(Player.System, FanIronFortressRow) : nullptr;
	if (!TestTrue(TEXT("set-up: a player holding Ballista and Iron Fortress. If either is missing, DT_WeaponSkills may be "
					   "older than game/Data/WeaponSkills.csv"),
				  Ballista && Fortress))
	{
		return false;
	}
	ACataclysmMinion* Special = Ballista->DeployOne(TEXT("Ballista"));
	ACataclysmMinion* Ultimate = Fortress->DeployOne(TEXT("Ballista"));
	if (!TestTrue(TEXT("set-up: each placed a ballista"), Special && Ultimate))
	{
		return false;
	}
	const FGameplayTag SlotSpecial = FanTag(TEXT("Slot.Special"));
	const FGameplayTag SlotUltimate = FanTag(TEXT("Slot.Ultimate"));
	const FGameplayTag Spear = FanTag(TEXT("Item.Weapon.Spear"));
	FGameplayTagContainer Required;
	Required.AddTag(Spear);
	Required.AddTag(SlotSpecial);
	FanHoldsTheFan(Player, Required);

	const int32 SpecialBolts = Special->ExtraBoltsOfAShot().Num();
	const int32 UltimateBolts = Ultimate->ExtraBoltsOfAShot().Num();
	AddInfo(FString::Printf(TEXT("PLACING TAGS: Ballista's '%s'; Iron Fortress's '%s'; extra bolts %d and %d"),
							*Special->SummoningSkillTags.ToStringSimple(), *Ultimate->SummoningSkillTags.ToStringSimple(),
							SpecialBolts, UltimateBolts));
	TestTrue(TEXT("BALLISTA'S BALLISTA CARRIES ITS ROW'S Item.Weapon.Spear AND Slot.Special"),
			 Special->SummoningSkillTags.HasTagExact(Spear) && Special->SummoningSkillTags.HasTagExact(SlotSpecial));
	TestTrue(TEXT("IRON FORTRESS'S CARRIES Slot.Ultimate AND NOT Slot.Special"),
			 Ultimate->SummoningSkillTags.HasTagExact(SlotUltimate)
				 && !Ultimate->SummoningSkillTags.HasTagExact(SlotSpecial));
	TestTrue(TEXT("CONTROL: their type tags are one row's, and carry neither slot"),
			 Special->TypeTags == Ultimate->TypeTags && !Special->TypeTags.HasTagExact(SlotSpecial)
				 && !Special->TypeTags.HasTagExact(SlotUltimate));
	TestEqual(TEXT("THE FAN REACHES BALLISTA'S BALLISTA: two extra bolts"), SpecialBolts, 2);
	TestEqual(TEXT("AND NOT IRON FORTRESS'S (J6)"), UltimateBolts, 0);
	return true;
}

// ---------------------------------------------------------------------------
// 5. The fan
// ---------------------------------------------------------------------------

CATACLYSM_BALLISTA_FAN_TEST(FCataclysmBallistaFanAnglesTest,
	"Cataclysm.BallistaFan.TheFanFiresOnePlusNBoltsAtItsAnglesAndEachExtraDealsFortyPercentLess")
{
	using namespace CataclysmBallistaFanTest;
	// THE FAN'S ROW WORN: two extra bolts, 40% less. The target stands 12 metres east; an enemy stands 8 metres out on
	// each of the lines 10 degrees to either side. One shot fires three bolts, heading 0, -10 and +10 degrees. The
	// target loses one blow and each side enemy 0.6 of one. CONTROL: the main bolt's figure is the direct blow's.
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const FFanScene Scene = FanSceneIn(World);
	if (!Scene.IsUsable(*this))
	{
		return false;
	}
	ACataclysmEnemyCharacter* Target = FanCreatureAt(World, FanAlong(0.0f, 12.0f));
	ACataclysmEnemyCharacter* Right = FanCreatureAt(World, FanAlong(-10.0f, 8.0f));
	ACataclysmEnemyCharacter* Left = FanCreatureAt(World, FanAlong(10.0f, 8.0f));
	if (!TestTrue(TEXT("set-up: a target and an enemy on each side line"), Target && Right && Left))
	{
		return false;
	}
	FanHoldsTheFan(Scene.Player);
	const float TargetBefore = FanHealthOf(Target);
	const float RightBefore = FanHealthOf(Right);
	const float LeftBefore = FanHealthOf(Left);
	Scene.Ballista->AttackChosenByItsBrain(Target);
	const TArray<TWeakObjectPtr<ACataclysmProjectile>> Bolts = Scene.Ballista->BoltsOfTheLastShot;
	if (!TestEqual(TEXT("ONE SHOT FIRES 1 + 2 BOLTS"), Bolts.Num(), 3) || !Bolts[0].IsValid() || !Bolts[1].IsValid()
		|| !Bolts[2].IsValid())
	{
		return false;
	}
	const float Headings[] = {FanHeadingOf(Bolts[0].Get()), FanHeadingOf(Bolts[1].Get()), FanHeadingOf(Bolts[2].Get())};
	TestEqual(TEXT("the main bolt heads at the target"), Headings[0], 0.0f, 0.01f);
	TestEqual(TEXT("THE FIRST EXTRA 10 DEGREES TO ONE SIDE"), Headings[1], -10.0f, 0.01f);
	TestEqual(TEXT("THE SECOND 10 DEGREES TO THE OTHER"), Headings[2], 10.0f, 0.01f);
	TestEqual(TEXT("the main bolt's factor is 1"), Bolts[0]->MachineBoltDamageFactor(), 1.0f, 0.0001f);
	TestEqual(TEXT("and each extra's 0.6"), Bolts[1]->MachineBoltDamageFactor(), 0.6f, 0.0001f);
	FanFlyAllOf(World, Scene.Ballista);
	const float TargetTook = TargetBefore - FanHealthOf(Target);
	const float RightTook = RightBefore - FanHealthOf(Right);
	const float LeftTook = LeftBefore - FanHealthOf(Left);
	AddInfo(FString::Printf(TEXT("FAN: headings %.2f, %.2f, %.2f; the target took %.3f, the sides %.3f and %.3f; one blow "
								 "%.3f"),
							Headings[0], Headings[1], Headings[2], TargetTook, RightTook, LeftTook, Scene.FanOneBlow));
	TestEqual(TEXT("CONTROL: THE MAIN BOLT DEALS THE DIRECT BLOW"), TargetTook, Scene.FanOneBlow,
			  0.001f * Scene.FanOneBlow);
	TestEqual(TEXT("EACH EXTRA BOLT DEALS 40% LESS: one side"), RightTook, 0.6f * Scene.FanOneBlow,
			  0.001f * Scene.FanOneBlow);
	TestEqual(TEXT("and the other"), LeftTook, 0.6f * Scene.FanOneBlow, 0.001f * Scene.FanOneBlow);
	return true;
}

// ---------------------------------------------------------------------------
// 6. No enemy is struck by two bolts of one shot
// ---------------------------------------------------------------------------

CATACLYSM_BALLISTA_FAN_TEST(FCataclysmBallistaFanOnceAShotTest,
	"Cataclysm.BallistaFan.NoEnemyIsStruckByTwoBoltsOfOneShot")
{
	using namespace CataclysmBallistaFanTest;
	// AN ENEMY STANDS 1.5 METRES EAST, where both extra bolts' lines still cross it, and the target 12 metres east. The
	// main bolt passes it; ONE extra bolt strikes it, 0.6 of a blow, and the other flies on. CONTROL: a second shot
	// strikes it once more, so the rule is one strike a shot and not one strike ever.
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const FFanScene Scene = FanSceneIn(World);
	if (!Scene.IsUsable(*this))
	{
		return false;
	}
	ACataclysmEnemyCharacter* Close = FanCreatureAt(World, FanAlong(0.0f, 1.5f));
	ACataclysmEnemyCharacter* Target = FanCreatureAt(World, FanAlong(0.0f, 12.0f));
	if (!TestTrue(TEXT("set-up: a close enemy and a target"), Close && Target))
	{
		return false;
	}
	FanHoldsTheFan(Scene.Player);
	const float First = FanTakenBy(Close, [&]()
	{
		Scene.Ballista->AttackChosenByItsBrain(Target);
		FanFlyAllOf(World, Scene.Ballista);
	});
	const float Second = FanTakenBy(Close, [&]()
	{
		Scene.Ballista->AttackChosenByItsBrain(Target);
		FanFlyAllOf(World, Scene.Ballista);
	});
	AddInfo(FString::Printf(TEXT("ONCE A SHOT: the close enemy took %.3f from the first shot and %.3f from the second; "
								 "one blow %.3f"),
							First, Second, Scene.FanOneBlow));
	TestEqual(TEXT("ONE SHOT STRIKES IT ONCE: one extra bolt's 0.6 of a blow"), First, 0.6f * Scene.FanOneBlow,
			  0.001f * Scene.FanOneBlow);
	TestEqual(TEXT("CONTROL: and the next shot once more"), Second, 0.6f * Scene.FanOneBlow, 0.001f * Scene.FanOneBlow);
	return true;
}

// ---------------------------------------------------------------------------
// 7. J5: every bolt lands a whole blow; Bolted Together fires once a shot
// ---------------------------------------------------------------------------

CATACLYSM_BALLISTA_FAN_TEST(FCataclysmBallistaFanBlowsTest,
	"Cataclysm.BallistaFan.EveryBoltLandsAWholeBlowAndBoltedTogetherFiresOnceAShot")
{
	using namespace CataclysmBallistaFanTest;
	// A SECOND BALLISTA IS BOLTED ONTO THE FIRST (`AbsorbGadget`), so the first holds one bolted attack. With the fan
	// worn, one shot at the target: Bolted Together's attack lands AT ONCE, one blow on the target and one more blow
	// made (`AttacksMade`); each of the three bolts then lands a blow of its own, every effect of a blow through
	// `DeliverBlowTo`, so three more are made. Bolted Together's attack does not fire again per bolt (J5).
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const FFanScene Scene = FanSceneIn(World);
	if (!Scene.IsUsable(*this))
	{
		return false;
	}
	ACataclysmMinion* Bolted = FanMachineAt(Scene.Player, FVector(0.0f, 2.0f * FanM, 0.0f), TEXT("Ballista"));
	ACataclysmEnemyCharacter* Target = FanCreatureAt(World, FanAlong(0.0f, 12.0f));
	ACataclysmEnemyCharacter* Right = FanCreatureAt(World, FanAlong(-10.0f, 8.0f));
	ACataclysmEnemyCharacter* Left = FanCreatureAt(World, FanAlong(10.0f, 8.0f));
	if (!TestTrue(TEXT("set-up: a second ballista, a target and two side enemies"), Bolted && Target && Right && Left))
	{
		return false;
	}
	Scene.Ballista->AbsorbGadget(Bolted);
	// AND THE FIRST PINS FOR A SECOND, as Ballista teaches it: a side bolt is a blow like the main one, so it pins too.
	Scene.Ballista->PinSecondsItsBlowsLay = 1.0f;
	if (!TestEqual(TEXT("set-up: the first ballista holds one bolted attack"), Scene.Ballista->BoltedAttacks.Num(), 1))
	{
		return false;
	}
	FanHoldsTheFan(Scene.Player);
	const int32 MadeBefore = Scene.Ballista->AttacksMade;
	const float AtFiring = FanTakenBy(Target, [&]() { Scene.Ballista->AttackChosenByItsBrain(Target); });
	const int32 MadeAtFiring = Scene.Ballista->AttacksMade - MadeBefore;
	const float Landing = FanTakenBy(Target, [&]() { FanFlyAllOf(World, Scene.Ballista); });
	const int32 MadeInAll = Scene.Ballista->AttacksMade - MadeBefore;
	AddInfo(FString::Printf(TEXT("BLOWS: at firing %d made and the target took %.3f; in all %d made, the target took %.3f "
								 "more; one blow %.3f"),
							MadeAtFiring, AtFiring, MadeInAll, Landing, Scene.FanOneBlow));
	TestEqual(TEXT("BOLTED TOGETHER'S ATTACK FIRES ONCE, AT FIRING: one blow made"), MadeAtFiring, 1);
	TestEqual(TEXT("and it lands at once, one blow on the target"), AtFiring, Scene.FanOneBlow, 0.001f * Scene.FanOneBlow);
	TestEqual(TEXT("EACH OF THE THREE BOLTS LANDS A BLOW OF ITS OWN, AND BOLTED TOGETHER FIRES NO MORE: four in all"),
			  MadeInAll, 4);
	TestEqual(TEXT("the main bolt's blow on the target"), Landing, Scene.FanOneBlow, 0.001f * Scene.FanOneBlow);
	TestTrue(TEXT("THE ENEMY ONLY THE RIGHT BOLT STRUCK IS PINNED"), UCataclysmSkillEffects::IsPinned(Right));
	TestTrue(TEXT("AND THE ONE ONLY THE LEFT BOLT STRUCK"), UCataclysmSkillEffects::IsPinned(Left));
	return true;
}

// ---------------------------------------------------------------------------
// 8. A loaded ballista takes its placing skill's tags back
// ---------------------------------------------------------------------------

CATACLYSM_BALLISTA_FAN_TEST(FCataclysmBallistaFanLoadTest,
	"Cataclysm.BallistaFan.ABallistaLoadedFromASaveTakesItsPlacingSkillsTagsBackFromItsRow")
{
	using namespace CataclysmBallistaFanTest;
	// THE TAGS ARE NOT SAVED: `FCataclysmSaveApply::MinionInto` reads them again from the Weapon Skills row named by
	// the saved `SummoningSkillRow`. A ballista saved from Ballista comes back with Slot.Special, one from Iron Fortress
	// with Slot.Ultimate. CONTROLS: one saved with no row, and one whose row is not a deployable skill's, carry none.
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const FFanPlayer Player = FanPlayerIn(World);
	if (!TestTrue(TEXT("set-up: a possessed player"), Player.IsUsable()))
	{
		return false;
	}
	const auto Load = [&](FName Row, float East) -> ACataclysmMinion*
	{
		FCataclysmSavedMinion Saved;
		Saved.TypeName = TEXT("Ballista");
		Saved.Location = FVector(East * FanM, 5.0f * FanM, 0.0f);
		Saved.MaxHealth = 500.0f;
		Saved.Health = 500.0f;
		Saved.LifeSecondsLeft = 0.0f;
		Saved.SummoningSkillRow = Row;
		return FCataclysmSaveApply::MinionInto(*World, Saved, *Player.Character);
	};
	ACataclysmMinion* FromBallista = Load(FanBallistaRow, 0.0f);
	ACataclysmMinion* FromFortress = Load(FanIronFortressRow, 5.0f);
	ACataclysmMinion* FromNone = Load(NAME_None, 10.0f);
	ACataclysmMinion* FromAHit = Load(FName(TEXT("Demonic_Greataxe_Heavy")), 15.0f);
	if (!TestTrue(TEXT("set-up: four ballistas came back"), FromBallista && FromFortress && FromNone && FromAHit))
	{
		return false;
	}
	AddInfo(FString::Printf(TEXT("LOADED TAGS: Ballista's '%s'; Iron Fortress's '%s'; none '%s'; a hit's row '%s'"),
							*FromBallista->SummoningSkillTags.ToStringSimple(),
							*FromFortress->SummoningSkillTags.ToStringSimple(),
							*FromNone->SummoningSkillTags.ToStringSimple(), *FromAHit->SummoningSkillTags.ToStringSimple()));
	TestTrue(TEXT("A BALLISTA SAVED FROM BALLISTA COMES BACK WITH Slot.Special"),
			 FromBallista->SummoningSkillTags.HasTagExact(FanTag(TEXT("Slot.Special"))));
	TestTrue(TEXT("ONE SAVED FROM IRON FORTRESS WITH Slot.Ultimate"),
			 FromFortress->SummoningSkillTags.HasTagExact(FanTag(TEXT("Slot.Ultimate"))));
	TestTrue(TEXT("CONTROL: one saved with no row carries none"), FromNone->SummoningSkillTags.IsEmpty());
	TestTrue(TEXT("CONTROL: nor one whose row is not a deployable skill's"), FromAHit->SummoningSkillTags.IsEmpty());
	return true;
}

// ---------------------------------------------------------------------------
// 9. The firing takes any list of extra bolts
// ---------------------------------------------------------------------------

CATACLYSM_BALLISTA_FAN_TEST(FCataclysmBallistaFanAnyListTest,
	"Cataclysm.BallistaFan.TheFiringTakesAnyListOfExtraBoltsAndGivesEachItsOwnFactor")
{
	using namespace CataclysmBallistaFanTest;
	// THE TEST BUILDS THE LIST, WITH NO STAT: two extra bolts at 0.5 and 0.25. They fly at -10 and +10 degrees and
	// land 0.5 and 0.25 of a blow on the enemies on those lines. And the angles further out: -20 and +20 for the third
	// and fourth.
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const FFanScene Scene = FanSceneIn(World);
	if (!Scene.IsUsable(*this))
	{
		return false;
	}
	ACataclysmEnemyCharacter* Target = FanCreatureAt(World, FanAlong(0.0f, 12.0f));
	ACataclysmEnemyCharacter* Right = FanCreatureAt(World, FanAlong(-10.0f, 8.0f));
	ACataclysmEnemyCharacter* Left = FanCreatureAt(World, FanAlong(10.0f, 8.0f));
	if (!TestTrue(TEXT("set-up: a target and an enemy on each side line"), Target && Right && Left))
	{
		return false;
	}
	TestEqual(TEXT("set-up: no stat gives this ballista an extra bolt"), Scene.Ballista->ExtraBoltsOfAShot().Num(), 0);
	TArray<FCataclysmMachineExtraBolt> Extra;
	Extra.AddDefaulted(2);
	Extra[0].DamageFactor = 0.5f;
	Extra[1].DamageFactor = 0.25f;
	const float RightBefore = FanHealthOf(Right);
	const float LeftBefore = FanHealthOf(Left);
	const int32 Fired = Scene.Ballista->FireShotOfBolts(Target, Extra);
	TestEqual(TEXT("ONE BOLT FOR EACH ENTRY, AND THE MAIN BOLT"), Fired, 3);
	FanFlyAllOf(World, Scene.Ballista);
	const float RightTook = RightBefore - FanHealthOf(Right);
	const float LeftTook = LeftBefore - FanHealthOf(Left);
	AddInfo(FString::Printf(TEXT("ANY LIST: fired %d; the -10 degree enemy took %.3f, the +10 degree one %.3f; one blow "
								 "%.3f; angles %.0f %.0f %.0f %.0f"),
							Fired, RightTook, LeftTook, Scene.FanOneBlow, ACataclysmMinion::ExtraBoltDegrees(0),
							ACataclysmMinion::ExtraBoltDegrees(1), ACataclysmMinion::ExtraBoltDegrees(2),
							ACataclysmMinion::ExtraBoltDegrees(3)));
	TestEqual(TEXT("THE FIRST ENTRY'S BOLT LANDS ITS 0.5"), RightTook, 0.5f * Scene.FanOneBlow, 0.001f * Scene.FanOneBlow);
	TestEqual(TEXT("THE SECOND'S ITS 0.25"), LeftTook, 0.25f * Scene.FanOneBlow, 0.001f * Scene.FanOneBlow);
	TestEqual(TEXT("the third extra bolt flies at -20 degrees"), ACataclysmMinion::ExtraBoltDegrees(2), -20.0f);
	TestEqual(TEXT("and the fourth at +20"), ACataclysmMinion::ExtraBoltDegrees(3), 20.0f);
	return true;
}

// ---------------------------------------------------------------------------
// 10. Counterfire's answer lands at once; the ordinary shot flies
// ---------------------------------------------------------------------------

CATACLYSM_BALLISTA_FAN_TEST(FCataclysmBallistaFanCounterfireTest,
	"Cataclysm.BallistaFan.ACounterfireAnswerLandsAtOnceWhileItsOrdinaryShotFlies")
{
	using namespace CataclysmBallistaFanTest;
	// THE CONDITION OF THE RULING: only the brain's attack fires a bolt. A player holding Counterfire's action (one
	// answer for each device) evades a blow from an attacker; the ballista answers with its ordinary blow, which lands
	// AT ONCE and fires no bolt. Then its brain's attack at the same attacker fires a bolt, which lands nothing until
	// it arrives, and then one blow.
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const FFanScene Scene = FanSceneIn(World);
	if (!Scene.IsUsable(*this))
	{
		return false;
	}
	ACataclysmEnemyCharacter* Attacker = FanCreatureAt(World, FanAlong(0.0f, 10.0f));
	if (!TestNotNull(TEXT("set-up: an attacker"), Attacker))
	{
		return false;
	}
	FCataclysmPoolAction Counterfire;
	Counterfire.Event = FName(TEXT("dodge"));
	Counterfire.Percent = 100.0f;
	Counterfire.EventValue = 1.0f;
	Counterfire.TriggerCooldownSeconds = 1.0f;
	Counterfire.bCounterfire = true;
	Counterfire.TriggerKey = FName(TEXT("BallistaFan:counterfire"));
	Scene.Player.System->SetPoolActions({Counterfire});

	const float Answer = FanTakenBy(Attacker, [&]() { Scene.Player.System->NoteEvaded(Attacker, /*bMelee=*/true); });
	const int32 ProjectilesAfterAnswer = FanProjectilesOf(World, Scene.Ballista).Num();
	const float ShotAtFiring = FanTakenBy(Attacker, [&]() { Scene.Ballista->AttackChosenByItsBrain(Attacker); });
	const int32 BoltsOfTheShot = Scene.Ballista->BoltsOfTheLastShot.Num();
	const float ShotLanding = FanTakenBy(Attacker, [&]() { FanFlyAllOf(World, Scene.Ballista); });
	AddInfo(FString::Printf(TEXT("COUNTERFIRE: the answer took %.3f with %d projectiles; the shot %.3f at firing with %d "
								 "bolt(s), %.3f on landing; one blow %.3f"),
							Answer, ProjectilesAfterAnswer, ShotAtFiring, BoltsOfTheShot, ShotLanding,
							Scene.FanOneBlow));
	TestEqual(TEXT("COUNTERFIRE'S ANSWER LANDS AT ONCE: one blow"), Answer, Scene.FanOneBlow, 0.001f * Scene.FanOneBlow);
	TestEqual(TEXT("AND FIRES NO BOLT"), ProjectilesAfterAnswer, 0);
	TestEqual(TEXT("THE ORDINARY SHOT LANDS NOTHING AT FIRING"), ShotAtFiring, 0.0f, 0.01f);
	TestEqual(TEXT("it is one bolt"), BoltsOfTheShot, 1);
	TestEqual(TEXT("WHICH LANDS ONE BLOW WHEN IT ARRIVES"), ShotLanding, Scene.FanOneBlow, 0.001f * Scene.FanOneBlow);
	return true;
}

// ---------------------------------------------------------------------------
// 11-12. What depends on the enemy is read against the enemy each bolt strikes
// ---------------------------------------------------------------------------

namespace CataclysmBallistaFanTest
{
	/** What the target 12 metres east and the enemies 8 metres out on each side line took from one shot of the fan,
	 * with the summoner holding the fan and a row of 100% increased minion damage against an enemy below half its
	 * health. `RightPercent` is the health the right-hand enemy is left at first; the other two are unhurt. */
	struct FFanWoundedShot
	{
		bool bUsable = false;
		float OneBlow = 0.0f;
		float Target = 0.0f;
		float Right = 0.0f;
		float Left = 0.0f;
	};

	FFanWoundedShot FanWoundedShot(FAutomationTestBase& Test, UWorld* World, float RightPercent)
	{
		FFanWoundedShot Out;
		const FFanScene Scene = FanSceneIn(World);
		if (!Scene.IsUsable(Test))
		{
			return Out;
		}
		ACataclysmEnemyCharacter* Target = FanCreatureAt(World, FanAlong(0.0f, 12.0f));
		ACataclysmEnemyCharacter* Right = FanCreatureAt(World, FanAlong(-10.0f, 8.0f));
		ACataclysmEnemyCharacter* Left = FanCreatureAt(World, FanAlong(10.0f, 8.0f));
		if (!Target || !Right || !Left)
		{
			Test.AddError(TEXT("set-up: a target and an enemy on each side line"));
			return Out;
		}
		FanWounds(Right, RightPercent);
		FanHoldsTheFanAndAWoundedRow(Scene.Player, 100.0f);
		const float TargetBefore = FanHealthOf(Target);
		const float RightBefore = FanHealthOf(Right);
		const float LeftBefore = FanHealthOf(Left);
		Scene.Ballista->AttackChosenByItsBrain(Target);
		if (Scene.Ballista->BoltsOfTheLastShot.Num() != 3)
		{
			Test.AddError(FString::Printf(TEXT("set-up: one shot fired %d bolt(s), not 3"),
										  Scene.Ballista->BoltsOfTheLastShot.Num()));
			return Out;
		}
		FanFlyAllOf(World, Scene.Ballista);
		Out.bUsable = true;
		Out.OneBlow = Scene.FanOneBlow;
		Out.Target = TargetBefore - FanHealthOf(Target);
		Out.Right = RightBefore - FanHealthOf(Right);
		Out.Left = LeftBefore - FanHealthOf(Left);
		return Out;
	}
}

CATACLYSM_BALLISTA_FAN_TEST(FCataclysmBallistaFanStruckEnemyTest,
	"Cataclysm.BallistaFan.AnExtraBoltStrikingAWoundedEnemyGainsARowAgainstWoundedEnemiesThatTheTargetDoesNot")
{
	using namespace CataclysmBallistaFanTest;
	// THE CODE OF THE RULING OF 2026-12-10: what depends on the enemy is read when a bolt lands, against the enemy it
	// strikes, not against the enemy the shot was aimed at. The right-hand enemy is left at 20% of its health and the
	// target and the left-hand enemy are unhurt, and the summoner holds 100% increased minion damage against an enemy
	// below half its health. ONLY THE BOLT STRIKING THE WOUNDED ENEMY GAINS IT: 0.6 of a blow doubled, 1.2; the main bolt
	// deals one blow and the other extra bolt 0.6. A bolt priced against the enemy aimed at would give the wounded one
	// 0.6, as the control below gives it.
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const FFanWoundedShot Shot = FanWoundedShot(*this, World, /*RightPercent=*/20.0f);
	if (!Shot.bUsable)
	{
		return false;
	}
	AddInfo(FString::Printf(TEXT("STRUCK ENEMY: the unhurt target took %.3f, the wounded side enemy %.3f, the unhurt side "
								 "enemy %.3f; one blow %.3f"),
							Shot.Target, Shot.Right, Shot.Left, Shot.OneBlow));
	TestEqual(TEXT("THE EXTRA BOLT STRIKING THE WOUNDED ENEMY GAINS THE ROW: 0.6 of a blow, doubled"), Shot.Right,
			  1.2f * Shot.OneBlow, 0.001f * Shot.OneBlow);
	TestEqual(TEXT("the main bolt, on the unhurt target, does not: one blow"), Shot.Target, Shot.OneBlow,
			  0.001f * Shot.OneBlow);
	TestEqual(TEXT("nor the other extra bolt, on an unhurt enemy: 0.6"), Shot.Left, 0.6f * Shot.OneBlow,
			  0.001f * Shot.OneBlow);
	return true;
}

CATACLYSM_BALLISTA_FAN_TEST(FCataclysmBallistaFanStruckEnemyControlTest,
	"Cataclysm.BallistaFan.WithNoEnemyWoundedNoBoltGainsTheRowAgainstWoundedEnemies")
{
	using namespace CataclysmBallistaFanTest;
	// THE CONTROL OF THE TEST ABOVE: the same scene and the same row, with no enemy wounded. Every bolt deals what the fan
	// deals without the row: one blow on the target and 0.6 on each side enemy.
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const FFanWoundedShot Shot = FanWoundedShot(*this, World, /*RightPercent=*/100.0f);
	if (!Shot.bUsable)
	{
		return false;
	}
	AddInfo(FString::Printf(TEXT("NONE WOUNDED: the target took %.3f, the side enemies %.3f and %.3f; one blow %.3f"),
							Shot.Target, Shot.Right, Shot.Left, Shot.OneBlow));
	TestEqual(TEXT("the target: one blow"), Shot.Target, Shot.OneBlow, 0.001f * Shot.OneBlow);
	TestEqual(TEXT("THE SAME SIDE ENEMY, UNHURT: 0.6"), Shot.Right, 0.6f * Shot.OneBlow, 0.001f * Shot.OneBlow);
	TestEqual(TEXT("the other: 0.6"), Shot.Left, 0.6f * Shot.OneBlow, 0.001f * Shot.OneBlow);
	return true;
}

// ---------------------------------------------------------------------------
// 13. A bolt carries the own blow it was fired with
// ---------------------------------------------------------------------------

CATACLYSM_BALLISTA_FAN_TEST(FCataclysmBallistaFanCarriedBlowTest,
	"Cataclysm.BallistaFan.ABoltFiredWithARaisedOwnBlowLandsThatBlowAfterTheRaiseHasEnded")
{
	using namespace CataclysmBallistaFanTest;
	// BOLTED TOGETHER'S GUARD RAISES A MACHINE'S OWN BLOW (`OwnDamagePerHit`, held by a `TGuardValue` in
	// `FireBoltedAttacksAt`) only while it fires, and ends before a bolt could land. No game path fires a bolt inside that
	// guard today: it calls `AttackTarget`, which lands at once. So this raises the own blow the same way, to three times
	// its figure, fires a shot inside the raise, ends the raise, and lets the bolt land: IT DEALS THREE BLOWS, the figure
	// it was fired with. CONTROL: a direct blow after the raise deals one.
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const FFanScene Scene = FanSceneIn(World);
	if (!Scene.IsUsable(*this))
	{
		return false;
	}
	ACataclysmEnemyCharacter* Target = FanCreatureAt(World, FanAlong(0.0f, 12.0f));
	if (!TestNotNull(TEXT("set-up: a target"), Target))
	{
		return false;
	}
	const float Plain = Scene.Ballista->OwnDamagePerHit;
	const float AtFiring = FanTakenBy(Target, [&]()
	{
		TGuardValue<float> Raised(Scene.Ballista->OwnDamagePerHit, 3.0f * Plain);
		Scene.Ballista->AttackChosenByItsBrain(Target);
	});
	const float OwnBlowAfter = Scene.Ballista->OwnDamagePerHit;
	const float Landing = FanTakenBy(Target, [&]() { FanFlyAllOf(World, Scene.Ballista); });
	const float Direct = FanTakenBy(Target, [&]() { Scene.Ballista->AttackTarget(Target); });
	AddInfo(FString::Printf(TEXT("CARRIED: own blow %.3f, raised to %.3f for the firing and %.3f after; the target took "
								 "%.3f at firing, %.3f when the bolt landed and %.3f from a direct blow after; one blow %.3f"),
							Plain, 3.0f * Plain, OwnBlowAfter, AtFiring, Landing, Direct, Scene.FanOneBlow));
	TestEqual(TEXT("set-up: the raise has ended before the bolt lands"), OwnBlowAfter, Plain, 0.0001f);
	TestEqual(TEXT("the shot lands nothing at firing"), AtFiring, 0.0f, 0.01f);
	TestEqual(TEXT("THE BOLT LANDS THE RAISED BLOW IT WAS FIRED WITH: three blows"), Landing, 3.0f * Scene.FanOneBlow,
			  0.001f * Scene.FanOneBlow);
	TestEqual(TEXT("CONTROL: a direct blow after the raise deals one"), Direct, Scene.FanOneBlow, 0.001f * Scene.FanOneBlow);
	return true;
}

// ---------------------------------------------------------------------------
// 14. Projectile count adds bolts (issue #3267)
// ---------------------------------------------------------------------------

CATACLYSM_BALLISTA_FAN_TEST(FCataclysmBallistaFanProjectileCountTest,
	"Cataclysm.BallistaFan.ProjectileCountAddsAWholeBoltToBallistaAndBoltTurretAndToNoOtherMachine")
{
	using namespace CataclysmBallistaFanTest;
	// THE OWNER, 2026-12-10: "Add machine bolts". `projectile_count` 2, requiring `Type.Projectile` as "Skills get +1-4 to
	// projectile count" does. A ballista of Ballista and a Bolt Turret, each carrying its placing skill's row tags, get two
	// extra bolts at the whole blow. Beside the fan's two the ballista has four, the fan's two at 0.6. A shot at a target 12
	// metres east with an enemy on each side line takes one whole blow from each of the three.
	// CONTROLS: with no such stat neither has an extra bolt; Iron Fortress's ballista and a Skeletal Mage, whose skills
	// carry no `Type.Projectile`, get none, even from a row requiring no tag, as Soul Collector's capstone does.
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const FFanScene Scene = FanSceneIn(World);
	if (!Scene.IsUsable(*this))
	{
		return false;
	}
	ACataclysmMinion* Turret = FanMachineAt(Scene.Player, FVector(0.0f, 20.0f * FanM, 0.0f), TEXT("BoltTurret"));
	ACataclysmMinion* Fortress = FanMachineAt(Scene.Player, FVector(0.0f, 25.0f * FanM, 0.0f), TEXT("Ballista"));
	ACataclysmMinion* Mage = FanMachineAt(Scene.Player, FVector(0.0f, 30.0f * FanM, 0.0f), TEXT("SkeletalMage"));
	const auto Placed = [](ACataclysmMinion* Machine, FName Row)
	{
		FCataclysmWeaponSkill Skill;
		if (!Machine || !UCataclysmWeaponSkills::SkillOfRow(UCataclysmWeaponSkills::LoadGeneratedTable(), Row, Skill))
		{
			return false;
		}
		Machine->SummoningSkillTags = Skill.Tags;
		return true;
	};
	const FGameplayTag Projectile = FanTag(TEXT("Type.Projectile"));
	if (!TestTrue(TEXT("set-up: a machine of each of the three skills, with its row's tags, and a Skeletal Mage"),
				  Placed(Scene.Ballista, FanBallistaRow) && Placed(Turret, FName(TEXT("War_Crossbow_Special")))
					  && Placed(Fortress, FanIronFortressRow) && Mage)
		|| !TestTrue(TEXT("set-up: Ballista's row and Bolt Turret's carry Type.Projectile and Iron Fortress's does not"),
					 Scene.Ballista->SummoningSkillTags.HasTagExact(Projectile)
						 && Turret->SummoningSkillTags.HasTagExact(Projectile)
						 && !Fortress->SummoningSkillTags.HasTagExact(Projectile))
		|| !TestTrue(TEXT("set-up: each of the four fires its shot as a bolt"),
					 Turret->BoltSpeedCmPerSecond > 0.0f && Fortress->BoltSpeedCmPerSecond > 0.0f
						 && Mage->BoltSpeedCmPerSecond > 0.0f))
	{
		return false;
	}
	const auto Extras = [&]()
	{
		return FString::Printf(TEXT("%d %d %d %d"), Scene.Ballista->ExtraBoltsOfAShot().Num(),
							   Turret->ExtraBoltsOfAShot().Num(), Fortress->ExtraBoltsOfAShot().Num(),
							   Mage->ExtraBoltsOfAShot().Num());
	};
	TestEqual(TEXT("CONTROL: with no such stat, none has an extra bolt (Ballista, Bolt Turret, Iron Fortress, Mage)"),
			  Extras(), FString(TEXT("0 0 0 0")));

	const FGameplayTagContainer Scoped(Projectile);
	FanHolds(Scene.Player, {{UCataclysmProjectileSkill::ProjectileCountStat, 2.0f}}, Scoped);
	TestEqual(TEXT("**TWO MORE BOLTS FOR BALLISTA AND FOR BOLT TURRET**, and none for the other two"), Extras(),
			  FString(TEXT("2 2 0 0")));
	FanHolds(Scene.Player, {{UCataclysmProjectileSkill::ProjectileCountStat, 1.0f}});
	TestEqual(TEXT("one from a row requiring no tag, and still none for the other two"), Extras(),
			  FString(TEXT("1 1 0 0")));

	FanHolds(Scene.Player, {{ACataclysmMinion::MachineExtraBoltsStat, 2.0f},
							{ACataclysmMinion::MachineExtraBoltLessPercentStat, 40.0f},
							{UCataclysmProjectileSkill::ProjectileCountStat, 2.0f}});
	const TArray<FCataclysmMachineExtraBolt> Both = Scene.Ballista->ExtraBoltsOfAShot();
	if (TestEqual(TEXT("with the fan's row as well, four"), Both.Num(), 4))
	{
		TestEqual(TEXT("the fan's first at 0.6"), Both[0].DamageFactor, 0.6f, 0.001f);
		TestEqual(TEXT("its second at 0.6"), Both[1].DamageFactor, 0.6f, 0.001f);
		TestEqual(TEXT("projectile count's at a whole blow"), Both[2].DamageFactor, 1.0f, 0.001f);
		TestEqual(TEXT("and its second"), Both[3].DamageFactor, 1.0f, 0.001f);
	}

	// AND A SHOT, through the attack its brain chooses.
	FanHolds(Scene.Player, {{UCataclysmProjectileSkill::ProjectileCountStat, 2.0f}}, Scoped);
	ACataclysmEnemyCharacter* Target = FanCreatureAt(World, FanAlong(0.0f, 12.0f));
	ACataclysmEnemyCharacter* Right = FanCreatureAt(World, FanAlong(-10.0f, 8.0f));
	ACataclysmEnemyCharacter* Left = FanCreatureAt(World, FanAlong(10.0f, 8.0f));
	if (!TestTrue(TEXT("set-up: a target and an enemy on each side line"), Target && Right && Left))
	{
		return false;
	}
	const float RightBefore = FanHealthOf(Right);
	const float LeftBefore = FanHealthOf(Left);
	const float TargetTook = FanTakenBy(Target, [&]()
	{
		Scene.Ballista->AttackChosenByItsBrain(Target);
		FanFlyAllOf(World, Scene.Ballista);
	});
	const float RightTook = RightBefore - FanHealthOf(Right);
	const float LeftTook = LeftBefore - FanHealthOf(Left);
	AddInfo(FString::Printf(TEXT("PROJECTILE COUNT 2: %d bolts; the target took %.3f, the side enemies %.3f and %.3f; one "
								 "blow %.3f"),
							Scene.Ballista->BoltsOfTheLastShot.Num(), TargetTook, RightTook, LeftTook, Scene.FanOneBlow));
	TestEqual(TEXT("ONE SHOT FIRES THREE BOLTS"), Scene.Ballista->BoltsOfTheLastShot.Num(), 3);
	TestEqual(TEXT("the target takes one blow"), TargetTook, Scene.FanOneBlow, 0.001f * Scene.FanOneBlow);
	TestEqual(TEXT("AND SO DOES THE ENEMY ON ONE SIDE LINE"), RightTook, Scene.FanOneBlow, 0.001f * Scene.FanOneBlow);
	TestEqual(TEXT("AND THE ONE ON THE OTHER"), LeftTook, Scene.FanOneBlow, 0.001f * Scene.FanOneBlow);
	return true;
}

// ---------------------------------------------------------------------------
// 15. Iron Fortress's half again as much health (issue #2927)
// ---------------------------------------------------------------------------

CATACLYSM_BALLISTA_FAN_TEST(FCataclysmBallistaFanFortressHealthTest,
	"Cataclysm.BallistaFan.IronFortresssBallistaHasHalfAgainTheHealthOfBallistasAndKeepsItAsItIsReadAgainAndLoaded")
{
	using namespace CataclysmBallistaFanTest;
	// "All deployed gadgets and traps from this ability ... have 50% increased HP": Iron Fortress's row states
	// `HealthPercent=150`, which was recorded on the machine and applied by nothing until 2026-12-21. The player's own
	// Ballista and Iron Fortress each place a ballista: the second's maximum is 1.5 times the first's, and it stands full.
	// IT KEEPS IT when the army's step reads its health again with 40% increased minion health, and when it is saved, loaded
	// and read again. CONTROL: the first's follows the same steps at its type's own health.
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const FFanPlayer Player = FanPlayerIn(World);
	UCataclysmDeployableSkill* Ballista = Player.IsUsable() ? FanDeployableOfRow(Player.System, FanBallistaRow) : nullptr;
	UCataclysmDeployableSkill* Fortress =
		Player.IsUsable() ? FanDeployableOfRow(Player.System, FanIronFortressRow) : nullptr;
	if (!TestTrue(TEXT("set-up: a player holding Ballista and Iron Fortress"), Ballista && Fortress))
	{
		return false;
	}
	ACataclysmMinion* Plain = Ballista->DeployOne(TEXT("Ballista"));
	ACataclysmMinion* Strong = Fortress->DeployOne(TEXT("Ballista"));
	if (!TestTrue(TEXT("set-up: each placed a ballista"), Plain && Strong))
	{
		return false;
	}
	const auto MostOf = [](const AActor* Actor)
	{
		const UAbilitySystemComponent* System = UCataclysmTargeting::AbilitySystemOf(Actor);
		return System ? System->GetNumericAttribute(UCataclysmVitalAttributeSet::GetMaxHealthAttribute()) : -1.0f;
	};
	const float PlainMost = MostOf(Plain);
	const float StrongMost = MostOf(Strong);
	if (!TestTrue(TEXT("set-up: Ballista's ballista has health"), PlainMost > 0.0f))
	{
		return false;
	}
	TestEqual(TEXT("**IRON FORTRESS'S HAS HALF AGAIN AS MUCH**"), StrongMost, 1.5f * PlainMost, 0.1f);
	TestEqual(TEXT("and stands full"), FanHealthOf(Strong), StrongMost, 0.1f);

	TMap<FName, FCataclysmStatInputs> Stats;
	FCataclysmStatModifier Increase;
	Increase.Bucket = ECataclysmStatBucket::Increased;
	Increase.Source = ECataclysmModifierSource::GearAffix;
	Increase.Value = 40.0f;
	Stats.FindOrAdd(FName(TEXT("minion_health"))).Modifiers.Add(Increase);
	Player.System->SetStatInputs(MoveTemp(Stats));
	UCataclysmNecromancerArmy::HealthStep(Plain);
	UCataclysmNecromancerArmy::HealthStep(Strong);
	TestEqual(TEXT("CONTROL: read again at 40% increased minion health, Ballista's has 1.4 times its type's"),
			  MostOf(Plain), 1.4f * PlainMost, 0.1f);
	TestEqual(TEXT("AND IRON FORTRESS'S KEEPS ITS HALF AGAIN"), MostOf(Strong), 1.4f * 1.5f * PlainMost, 0.1f);

	const FCataclysmSavedMinion Saved = FCataclysmSaveGather::MinionFrom(*Strong);
	ACataclysmMinion* Loaded = FCataclysmSaveApply::MinionInto(*World, Saved, *Player.Character);
	if (!TestNotNull(TEXT("set-up: it came back from a save"), Loaded))
	{
		return false;
	}
	UCataclysmNecromancerArmy::HealthStep(Loaded);
	AddInfo(FString::Printf(TEXT("HEALTH: Ballista's %.1f, Iron Fortress's %.1f; at 40%% increased %.1f and %.1f; loaded and "
								 "read again %.1f"),
							PlainMost, StrongMost, MostOf(Plain), MostOf(Strong), MostOf(Loaded)));
	TestEqual(TEXT("AND LOADED FROM A SAVE AND READ AGAIN, IT STILL HAS IT"), MostOf(Loaded), 1.4f * 1.5f * PlainMost, 0.1f);
	return true;
}

#endif // WITH_AUTOMATION_TESTS
