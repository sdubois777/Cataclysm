// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystemComponent.h"
#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmClassResourceAttributeSet.h"
#include "AbilitySystem/CataclysmCombatAttributeSet.h"
#include "AbilitySystem/CataclysmCommand.h"
#include "AbilitySystem/CataclysmCombatEvents.h"
#include "AbilitySystem/CataclysmMinion.h"
#include "AbilitySystem/CataclysmMovement.h"
#include "AbilitySystem/CataclysmProjectile.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmSkillShape.h"
#include "AbilitySystem/CataclysmSkillTemplates.h"
#include "AbilitySystem/CataclysmTargeting.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "Character/CataclysmEnemyModifiers.h"
#include "Character/CataclysmOneOnOneArena.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "Character/CataclysmSoulAnchorCharacter.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Dungeon/CataclysmFloorContents.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "Interface/CataclysmCombatOverlay.h"
#include "Misc/ScopeExit.h"
#include "Player/CataclysmPlayerState.h"
#include "Tests/CataclysmTestWorld.h"

/**
 * War's ninth enemy modifier, 1 On 1, built 2026-12-03 on the owner's rulings of that day: `docs/DECISIONS.md`, "1 On 1
 * is ruled". The row is `War_1_On_1` in `game/Data/EnemyModifiers.csv`; every figure is in `UCataclysmEnemyModifiers`.
 *
 * THE RIG IS THE WAR MODIFIER TESTS': a possessed player with 1000 health and nothing that could turn a blow aside, and
 * a carrier at the origin. EVERY TEST BUT THE FIRST AND THE WARNING'S FORMS THE ARENA BY THE FORMING PATH, the
 * carrier's own timed step with the player 5 m off, and never builds a ring by hand.
 *
 * A CREATURE OF THE CARRIER'S SIDE STANDS IN THE WORLD AT THE FORMING ONLY WHERE THE TEST IS ABOUT THE EATING (and the
 * warning's, and the trade's, where it is inside); everywhere else one is spawned after the ring stands, so a test of the
 * edge cannot also be a test of the eating's reach. The registered guard proofs depend on it.
 *
 * WALKING IS THE CHARACTER MOVEMENT COMPONENT'S SWEPT MOVE, in steps: walking moves a capsule by
 * `SafeMoveUpdatedComponent` with a sweep, and a world made for a test has no floor for the walking mode to stand on.
 */
namespace CataclysmOneOnOneTest
{
	using Vital = UCataclysmVitalAttributeSet;
	using Combat = UCataclysmCombatAttributeSet;

	constexpr float OneOnOneMetre = 100.0f;
	constexpr float OneOnOneMostHealth = 1000.0f;

	/** Where the player stands when the arena forms: 5 m east of the carrier, inside its 6 m reach. */
	const FVector OneOnOneFormsAt(5.0f * OneOnOneMetre, 0.0f, 0.0f);

	/** A possessed player with 1000 health, nothing that turns a blow aside, and mana and Fervour to spare. */
	struct FOneOnOnePlayer
	{
		explicit FOneOnOnePlayer(UWorld* World, const FVector& Where = OneOnOneFormsAt)
		{
			State = World->SpawnActor<ACataclysmPlayerState>();
			Controller = World->SpawnActor<APlayerController>(APlayerController::StaticClass());
			Character = World->SpawnActor<ACataclysmPlayerCharacter>(Where, FRotator::ZeroRotator);
			if (!State || !Controller || !Character)
			{
				return;
			}
			Controller->SetPlayerState(State);
			Controller->Possess(Character);
			System = Cast<UCataclysmAbilitySystemComponent>(Character->GetAbilitySystemComponent());
			if (!System)
			{
				return;
			}
			System->SetStatInputs(TMap<FName, FCataclysmStatInputs>());
			System->SetNumericAttributeBase(Vital::GetMaxHealthAttribute(), OneOnOneMostHealth);
			System->SetNumericAttributeBase(Vital::GetHealthAttribute(), OneOnOneMostHealth);
			System->SetNumericAttributeBase(Vital::GetMaxEnergyShieldAttribute(), 0.0f);
			System->SetNumericAttributeBase(Vital::GetEnergyShieldAttribute(), 0.0f);
			System->SetNumericAttributeBase(Vital::GetMaxManaAttribute(), 10000.0f);
			System->SetNumericAttributeBase(Vital::GetManaAttribute(), 10000.0f);
			System->SetNumericAttributeBase(UCataclysmClassResourceAttributeSet::GetMaxClassResourceAttribute(), 100.0f);
			System->SetNumericAttributeBase(UCataclysmClassResourceAttributeSet::GetClassResourceAttribute(), 100.0f);
			System->SetNumericAttributeBase(Combat::GetArmorAttribute(), 0.0f);
			System->SetNumericAttributeBase(Combat::GetEvasionAttribute(), 0.0f);
			System->SetNumericAttributeBase(Combat::GetBlockChanceAttribute(), 0.0f);
			System->SetNumericAttributeBase(Combat::GetAttackDamageAttribute(), 100.0f);
		}

		bool IsUsable() const { return Character && System; }
		FVector At() const { return Character->GetActorLocation(); }

		ACataclysmPlayerState* State = nullptr;
		APlayerController* Controller = nullptr;
		ACataclysmPlayerCharacter* Character = nullptr;
		UCataclysmAbilitySystemComponent* System = nullptr;
	};

	/**
	 * A creature of the monsters' side at `Where` with `Health` and `Damage` that cannot dodge, carrying `Row` when one
	 * is named, with its AI controller taken away: one spawned into a world that has begun play is possessed by its AI.
	 */
	ACataclysmEnemyCharacter* OneOnOneCreatureAt(UWorld* World, const FVector& Where, const TCHAR* Row,
												 float Health = OneOnOneMostHealth, float Damage = 20.0f)
	{
		FActorSpawnParameters Spawn;
		Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;
		ACataclysmEnemyCharacter* Creature = World->SpawnActor<ACataclysmEnemyCharacter>(
			ACataclysmEnemyCharacter::StaticClass(), Where, FRotator::ZeroRotator, Spawn);
		if (!Creature)
		{
			return nullptr;
		}
		Creature->DetachFromControllerPendingDestroy();
		if (Row)
		{
			Creature->ModifierRows.Add(FName(Row));
		}
		// THE ROW FIRST, THEN THE SETTERS, so the stat block each setter writes is the one the row changes.
		Creature->SetHealth(Health);
		Creature->SetAttackDamage(Damage);
		if (UAbilitySystemComponent* System = Creature->GetAbilitySystemComponent())
		{
			System->SetNumericAttributeBase(Combat::GetEvasionAttribute(), 0.0f);
		}
		return Creature;
	}

	/** The carrier of 1 On 1, at the origin. */
	ACataclysmEnemyCharacter* OneOnOneCarrier(UWorld* World)
	{
		return OneOnOneCreatureAt(World, FVector::ZeroVector, UCataclysmEnemyModifiers::OneOnOneRow);
	}

	/** Steps of the carrier's timed step, a quarter second each. */
	void OneOnOneSteps(AActor* Carrier, int32 Steps)
	{
		for (int32 Step = 0; Step < Steps; ++Step)
		{
			UCataclysmEnemyModifiers::TimedStep(Carrier, 0.25f);
		}
	}

	/**
	 * The arena, formed by the forming path: five steps, the call on the first and the second of warning on the four
	 * after it. Null when it did not form.
	 */
	ACataclysmOneOnOneArena* OneOnOneFormed(ACataclysmEnemyCharacter* Carrier)
	{
		OneOnOneSteps(Carrier, 5);
		return Carrier ? Carrier->OneOnOneArena.Get() : nullptr;
	}

	float OneOnOneRead(const AActor* Actor, const FGameplayAttribute& Attribute)
	{
		const UAbilitySystemComponent* System = UCataclysmTargeting::AbilitySystemOf(Actor);
		return System ? System->GetNumericAttribute(Attribute) : -1.0f;
	}

	float OneOnOneFromCentre(const AActor* Actor)
	{
		return Actor ? static_cast<float>(FVector::Dist2D(Actor->GetActorLocation(), FVector::ZeroVector)) : -1.0f;
	}

	/** Whether the arena `Carrier` raised is gone: the carrier holds none, and nothing holds `Player`. */
	bool OneOnOneIsDown(const ACataclysmEnemyCharacter* Carrier, const AActor* Player)
	{
		return !Carrier->OneOnOneArena.IsValid() && ACataclysmOneOnOneArena::Holding(Player) == nullptr
			&& ACataclysmOneOnOneArena::Holding(Carrier) == nullptr;
	}

	/** Grant `T` reading `Cell` into `Slot` of `System`, at level 100, and return its live instance. */
	template <typename T>
	T* OneOnOneGrant(UCataclysmAbilitySystemComponent* System, AActor* Avatar, ECataclysmAbilitySlot Slot,
					 const TCHAR* Cell, const TCHAR* Name)
	{
		const FGameplayAbilitySpecHandle Handle = System->GiveAbilityInSlot(T::StaticClass(), Slot, /*Level=*/100, Avatar);
		FGameplayAbilitySpec* Spec = Handle.IsValid() ? System->FindAbilitySpecFromHandle(Handle) : nullptr;
		T* Instance = Spec ? Cast<T>(Spec->GetPrimaryInstance()) : nullptr;
		if (Instance)
		{
			Instance->SkillName = Name;
			Instance->Params = UCataclysmSkillShapes::ParseParams(Cell);
		}
		return Instance;
	}

	/** Use `Skill` aimed at `Aim`, as a free repeat aims, since a test has no cursor. */
	bool OneOnOneUseAimedAt(UCataclysmAbilitySystemComponent* System, UCataclysmSkillTemplate* Skill, const FVector& Aim)
	{
		if (!System || !Skill)
		{
			return false;
		}
		Skill->bFreeRepeat = true;
		Skill->FreeRepeatAim = Aim;
		return System->TryActivateAbility(Skill->GetCurrentAbilitySpecHandle(), /*bAllowRemoteActivation=*/false);
	}

	/** Use `Skill` as a press of its key, with no aim. */
	bool OneOnOnePress(UCataclysmAbilitySystemComponent* System, UCataclysmSkillTemplate* Skill)
	{
		return System && Skill
			&& System->TryActivateAbility(Skill->GetCurrentAbilitySpecHandle(), /*bAllowRemoteActivation=*/false);
	}

	/** `Steps` swept moves of `Mover`'s capsule along `Way`, 20 cm each, as walking moves it. */
	void OneOnOneWalk(ACharacter* Mover, const FVector& Way, int32 Steps)
	{
		UCharacterMovementComponent* Movement = Mover ? Mover->GetCharacterMovement() : nullptr;
		if (!Movement || !Movement->UpdatedComponent)
		{
			return;
		}
		const FVector Step = Way.GetSafeNormal2D() * 20.0f;
		for (int32 Index = 0; Index < Steps; ++Index)
		{
			FHitResult Hit;
			Movement->SafeMoveUpdatedComponent(Step, Mover->GetActorQuat(), /*bSweep=*/true, Hit);
		}
	}

	/**
	 * Pins where `TeleportTheWearerRandomly` sends its wearer, until it goes out of scope: the direction of its first draw,
	 * the share of the row's metres, and how far each later draw is turned from the one before.
	 */
	struct FOneOnOnePinnedTeleport
	{
		FOneOnOnePinnedTeleport(float Degrees, float Share, float Turn = 0.0f)
			: DegreesVariable(IConsoleManager::Get().FindConsoleVariable(TEXT("Cataclysm.TeleportRandomlyDegrees")))
			, ShareVariable(IConsoleManager::Get().FindConsoleVariable(TEXT("Cataclysm.TeleportRandomlyShare")))
			, TurnVariable(IConsoleManager::Get().FindConsoleVariable(TEXT("Cataclysm.TeleportRandomlyTurnDegrees")))
		{
			if (Found())
			{
				DegreesWas = DegreesVariable->GetFloat();
				ShareWas = ShareVariable->GetFloat();
				TurnWas = TurnVariable->GetFloat();
				Set(Degrees, Share, Turn);
			}
		}

		~FOneOnOnePinnedTeleport()
		{
			if (Found())
			{
				Set(DegreesWas, ShareWas, TurnWas);
			}
		}

		void Set(float Degrees, float Share, float Turn) const
		{
			DegreesVariable->Set(Degrees, ECVF_SetByConsole);
			ShareVariable->Set(Share, ECVF_SetByConsole);
			TurnVariable->Set(Turn, ECVF_SetByConsole);
		}

		bool Found() const { return DegreesVariable && ShareVariable && TurnVariable; }

		IConsoleVariable* DegreesVariable = nullptr;
		IConsoleVariable* ShareVariable = nullptr;
		IConsoleVariable* TurnVariable = nullptr;
		float DegreesWas = -1.0f;
		float ShareWas = 1.0f;
		float TurnWas = 0.0f;
	};
}

#define CATACLYSM_ONE_ON_ONE_TEST(TestClass, TestName) \
	IMPLEMENT_SIMPLE_AUTOMATION_TEST(TestClass, TestName, \
		EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter) \
	bool TestClass::RunTest(const FString& Parameters)

#define CATACLYSM_ONE_ON_ONE_WORLD() \
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay(); \
	if (!TestNotNull(TEXT("a world"), World)) \
	{ \
		return false; \
	} \
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); }

// ---------------------------------------------------------------------------
// 1-2. Forming
// ---------------------------------------------------------------------------

/**
 * Test 1. THE NOT-BEFORE HALF: with the player 6.5 m off, outside the 6 m reach, four steps call nothing. At 5 m the
 * next step calls it: a warning and a circle, and no ring; three steps on (0.75 s of the second), still no ring; the
 * fourth, the ring. Its radius is 8 m, round where the carrier stood.
 */
CATACLYSM_ONE_ON_ONE_TEST(FCataclysmOneOnOneFormsTest,
	"Cataclysm.OneOnOne.TheArenaFormsAfterAOneSecondWarningWhenThePlayerComesWithinSixMetres")
{
	using namespace CataclysmOneOnOneTest;
	CATACLYSM_ONE_ON_ONE_WORLD();

	FOneOnOnePlayer Player(World, FVector(6.5f * OneOnOneMetre, 0.0f, 0.0f));
	ACataclysmEnemyCharacter* Carrier = OneOnOneCarrier(World);
	if (!TestTrue(TEXT("set-up: a player and a carrier"), Player.IsUsable() && Carrier))
	{
		return false;
	}

	OneOnOneSteps(Carrier, 4);
	TestFalse(TEXT("at 6.5 m nothing is called"), Carrier->bOneOnOneCalled);
	TestEqual(TEXT("and no warning runs"), Carrier->OneOnOneWarningSecondsLeft, 0.0f);
	TestNull(TEXT("and no ring stands"), ACataclysmOneOnOneArena::Holding(Player.Character));

	Player.Character->SetActorLocation(OneOnOneFormsAt);
	OneOnOneSteps(Carrier, 1);
	TestTrue(TEXT("at 5 m it is called"), Carrier->bOneOnOneCalled);
	TestEqual(TEXT("with a second of warning"), Carrier->OneOnOneWarningSecondsLeft,
			  UCataclysmEnemyModifiers::OneOnOneWarningSeconds, 0.001f);
	TestTrue(TEXT("and its circle shown"), Carrier->OneOnOneWarningMarker.IsValid());
	TestNull(TEXT("and no ring yet"), ACataclysmOneOnOneArena::Holding(Player.Character));

	OneOnOneSteps(Carrier, 3);
	TestNull(TEXT("0.75 s into the warning, still no ring"), ACataclysmOneOnOneArena::Holding(Player.Character));

	OneOnOneSteps(Carrier, 1);
	ACataclysmOneOnOneArena* Arena = ACataclysmOneOnOneArena::Holding(Player.Character);
	if (!TestNotNull(TEXT("at a second, the ring stands"), Arena))
	{
		return false;
	}
	TestTrue(TEXT("the carrier's own"), Carrier->OneOnOneArena.Get() == Arena);
	TestTrue(TEXT("and it holds the carrier too"), ACataclysmOneOnOneArena::Holding(Carrier) == Arena);
	TestEqual(TEXT("of 8 m"), Arena->RadiusCm, UCataclysmEnemyModifiers::OneOnOneRadiusCm, 0.01f);
	TestEqual(TEXT("round where the carrier stood"), static_cast<float>(FVector::Dist2D(Arena->Centre, FVector::ZeroVector)),
			  0.0f, 1.0f);
	TestEqual(TEXT("of its 32 segments"), Arena->Segments->GetInstanceCount(), ACataclysmOneOnOneArena::SegmentCount);
	TestFalse(TEXT("and the warning's circle is gone"), Carrier->OneOnOneWarningMarker.IsValid());
	return true;
}

/** Test 2. After it ends (the player put outside, as a move through walls puts them), 5 m again forms nothing. */
CATACLYSM_ONE_ON_ONE_TEST(FCataclysmOneOnOneOnceTest, "Cataclysm.OneOnOne.TheArenaFormsOnceAndNeverAgainAfterItEnds")
{
	using namespace CataclysmOneOnOneTest;
	CATACLYSM_ONE_ON_ONE_WORLD();

	FOneOnOnePlayer Player(World);
	ACataclysmEnemyCharacter* Carrier = OneOnOneCarrier(World);
	if (!TestTrue(TEXT("set-up: a player and a carrier"), Player.IsUsable() && Carrier)
		|| !TestNotNull(TEXT("set-up: the arena formed"), OneOnOneFormed(Carrier)))
	{
		return false;
	}

	Player.Character->SetActorLocation(FVector(12.0f * OneOnOneMetre, 0.0f, 0.0f));
	OneOnOneSteps(Carrier, 1);
	if (!TestTrue(TEXT("set-up: the player outside ended it"), OneOnOneIsDown(Carrier, Player.Character)))
	{
		return false;
	}

	Player.Character->SetActorLocation(OneOnOneFormsAt);
	OneOnOneSteps(Carrier, 12);
	TestTrue(TEXT("three seconds at 5 m again form nothing"), OneOnOneIsDown(Carrier, Player.Character));
	TestEqual(TEXT("and warn of nothing"), Carrier->OneOnOneWarningSecondsLeft, 0.0f);
	TestFalse(TEXT("and show no circle"), Carrier->OneOnOneWarningMarker.IsValid());
	return true;
}

// ---------------------------------------------------------------------------
// 3-5. The eating
// ---------------------------------------------------------------------------

/**
 * Test 3. Two allies inside, at 3 m and 4 m, die, and their deaths pay (`PaysForItsDeath`, the one gate both the drops
 * and the experience ask). The one the player struck first is NOT THE PLAYER'S KILL: its last blow is emptied. The ally
 * at 12 m lives.
 */
CATACLYSM_ONE_ON_ONE_TEST(FCataclysmOneOnOneEatsTest,
	"Cataclysm.OneOnOne.AlliesInsideAreEatenAndPayTheirDropsAndExperienceAndAlliesOutsideAreNot")
{
	using namespace CataclysmOneOnOneTest;
	CATACLYSM_ONE_ON_ONE_WORLD();

	FOneOnOnePlayer Player(World);
	ACataclysmEnemyCharacter* Carrier = OneOnOneCarrier(World);
	ACataclysmEnemyCharacter* Struck = OneOnOneCreatureAt(World, FVector(0.0f, 3.0f * OneOnOneMetre, 0.0f), nullptr);
	ACataclysmEnemyCharacter* Inside = OneOnOneCreatureAt(World, FVector(-4.0f * OneOnOneMetre, 0.0f, 0.0f), nullptr);
	ACataclysmEnemyCharacter* Outside = OneOnOneCreatureAt(World, FVector(-12.0f * OneOnOneMetre, 0.0f, 0.0f), nullptr);
	if (!TestTrue(TEXT("set-up: a player, a carrier and three allies"), Player.IsUsable() && Carrier && Struck && Inside
				  && Outside))
	{
		return false;
	}

	FCataclysmHitDelivery Delivery;
	Delivery.bCannotBeEvaded = true;
	Delivery.bCannotCriticallyStrike = true;
	UCataclysmSkillEffects::ApplyDirectDamage(Player.Character, Struck, 10.0f, Delivery);
	const UCataclysmAbilitySystemComponent* StruckSystem =
		Cast<UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(Struck));
	if (!TestTrue(TEXT("set-up: the player's blow is on the struck ally's record"),
				  StruckSystem && StruckSystem->GetLastBlow().IsOnRecord()
					  && StruckSystem->GetLastBlow().Attacker.Get() == Player.Character))
	{
		return false;
	}

	if (!TestNotNull(TEXT("the arena formed"), OneOnOneFormed(Carrier)))
	{
		return false;
	}
	TestTrue(TEXT("the ally at 3 m is eaten"), UCataclysmSkillEffects::IsDead(Struck));
	TestTrue(TEXT("the ally at 4 m is eaten"), UCataclysmSkillEffects::IsDead(Inside));
	TestTrue(TEXT("each death pays"), Struck->PaysForItsDeath() && Inside->PaysForItsDeath());
	TestFalse(TEXT("and the one the player struck is not the player's kill: its last blow is emptied"),
			  StruckSystem->GetLastBlow().IsOnRecord());
	TestFalse(TEXT("the ally at 12 m lives"), UCataclysmSkillEffects::IsDead(Outside));
	TestFalse(TEXT("and the carrier lives"), UCataclysmSkillEffects::IsDead(Carrier));
	return true;
}

/**
 * Test 4. The carrier's maximum and current health rise by half the two eaten allies' maximum health, summed, and its
 * attack damage by half theirs, summed; the ally outside adds nothing. The gains survive the stat block written again
 * and the attack damage set again, as a rung change or a load would.
 */
CATACLYSM_ONE_ON_ONE_TEST(FCataclysmOneOnOneShareTest, "Cataclysm.OneOnOne.TheCarrierGainsHalfTheEatenAlliesHealthAndDamage")
{
	using namespace CataclysmOneOnOneTest;
	CATACLYSM_ONE_ON_ONE_WORLD();

	FOneOnOnePlayer Player(World);
	ACataclysmEnemyCharacter* Carrier = OneOnOneCarrier(World);
	ACataclysmEnemyCharacter* First =
		OneOnOneCreatureAt(World, FVector(0.0f, 3.0f * OneOnOneMetre, 0.0f), nullptr, 400.0f, 30.0f);
	ACataclysmEnemyCharacter* Second =
		OneOnOneCreatureAt(World, FVector(-4.0f * OneOnOneMetre, 0.0f, 0.0f), nullptr, 600.0f, 50.0f);
	ACataclysmEnemyCharacter* Outside =
		OneOnOneCreatureAt(World, FVector(-12.0f * OneOnOneMetre, 0.0f, 0.0f), nullptr, 2000.0f, 90.0f);
	if (!TestTrue(TEXT("set-up: a player, a carrier and three allies"), Player.IsUsable() && Carrier && First && Second
				  && Outside))
	{
		return false;
	}

	const FGameplayAttribute MaxHealth = Vital::GetMaxHealthAttribute();
	const FGameplayAttribute Health = Vital::GetHealthAttribute();
	const FGameplayAttribute Damage = Combat::GetAttackDamageAttribute();
	const float HealthShare = 0.5f * (OneOnOneRead(First, MaxHealth) + OneOnOneRead(Second, MaxHealth));
	const float DamageShare = 0.5f * (OneOnOneRead(First, Damage) + OneOnOneRead(Second, Damage));
	const float MaxBefore = OneOnOneRead(Carrier, MaxHealth);
	const float HealthBefore = OneOnOneRead(Carrier, Health);
	const float DamageBefore = OneOnOneRead(Carrier, Damage);
	if (!TestTrue(*FString::Printf(TEXT("set-up: shares of %.1f health and %.1f damage"), HealthShare, DamageShare),
				  HealthShare > 100.0f && DamageShare > 10.0f))
	{
		return false;
	}

	if (!TestNotNull(TEXT("the arena formed"), OneOnOneFormed(Carrier)))
	{
		return false;
	}
	TestEqual(TEXT("maximum health rose by half the eaten allies' summed"), OneOnOneRead(Carrier, MaxHealth),
			  MaxBefore + HealthShare, 0.5f);
	TestEqual(TEXT("current health by the same"), OneOnOneRead(Carrier, Health), HealthBefore + HealthShare, 0.5f);
	TestEqual(TEXT("attack damage by half theirs summed"), OneOnOneRead(Carrier, Damage), DamageBefore + DamageShare, 0.05f);

	Carrier->ApplyStartingAttributes();
	TestEqual(TEXT("the maximum survives the stat block written again"), OneOnOneRead(Carrier, MaxHealth),
			  MaxBefore + HealthShare, 0.5f);
	Carrier->SetAttackDamage(20.0f);
	TestEqual(TEXT("the damage survives the attack damage set again"), OneOnOneRead(Carrier, Damage),
			  DamageBefore + DamageShare, 0.05f);
	return true;
}

/** Test 5. THE CONTROL: with its one ally at 12 m, the carrier forms the arena and gains nothing. */
CATACLYSM_ONE_ON_ONE_TEST(FCataclysmOneOnOneNothingInsideTest, "Cataclysm.OneOnOne.ACarrierWithNoAllyInsideGainsNothing")
{
	using namespace CataclysmOneOnOneTest;
	CATACLYSM_ONE_ON_ONE_WORLD();

	FOneOnOnePlayer Player(World);
	ACataclysmEnemyCharacter* Carrier = OneOnOneCarrier(World);
	ACataclysmEnemyCharacter* Outside = OneOnOneCreatureAt(World, FVector(-12.0f * OneOnOneMetre, 0.0f, 0.0f), nullptr);
	if (!TestTrue(TEXT("set-up: a player, a carrier and an ally"), Player.IsUsable() && Carrier && Outside))
	{
		return false;
	}
	const float MaxBefore = OneOnOneRead(Carrier, Vital::GetMaxHealthAttribute());
	const float DamageBefore = OneOnOneRead(Carrier, Combat::GetAttackDamageAttribute());

	if (!TestNotNull(TEXT("the arena formed"), OneOnOneFormed(Carrier)))
	{
		return false;
	}
	TestFalse(TEXT("the ally at 12 m lives"), UCataclysmSkillEffects::IsDead(Outside));
	TestEqual(TEXT("the carrier's maximum health is as it was"), OneOnOneRead(Carrier, Vital::GetMaxHealthAttribute()),
			  MaxBefore, 0.01f);
	TestEqual(TEXT("and its attack damage"), OneOnOneRead(Carrier, Combat::GetAttackDamageAttribute()), DamageBefore,
			  0.01f);
	TestEqual(TEXT("and it holds no added health"), Carrier->OneOnOneAddedMaxHealth, 0.0f);
	return true;
}

// ---------------------------------------------------------------------------
// 6-10. The edge stops walking and every swept move
// ---------------------------------------------------------------------------

/** Test 6. Walked 8 m east from 5 m, the player stops at the edge, still inside, and the arena stands. */
CATACLYSM_ONE_ON_ONE_TEST(FCataclysmOneOnOneWalkTest, "Cataclysm.OneOnOne.ThePlayerWalkingOutIsStoppedAtTheEdge")
{
	using namespace CataclysmOneOnOneTest;
	CATACLYSM_ONE_ON_ONE_WORLD();

	FOneOnOnePlayer Player(World);
	ACataclysmEnemyCharacter* Carrier = OneOnOneCarrier(World);
	if (!TestTrue(TEXT("set-up: a player and a carrier"), Player.IsUsable() && Carrier)
		|| !TestNotNull(TEXT("set-up: the arena formed"), OneOnOneFormed(Carrier)))
	{
		return false;
	}

	OneOnOneWalk(Player.Character, FVector::ForwardVector, 40);
	TestTrue(FString::Printf(TEXT("the player is still inside 8 m (%.0f cm)"), OneOnOneFromCentre(Player.Character)),
			 OneOnOneFromCentre(Player.Character) <= UCataclysmEnemyModifiers::OneOnOneRadiusCm);
	TestTrue(FString::Printf(TEXT("and walked as far as the edge (%.0f cm)"), OneOnOneFromCentre(Player.Character)),
			 OneOnOneFromCentre(Player.Character) > 6.5f * OneOnOneMetre);
	OneOnOneSteps(Carrier, 1);
	TestNotNull(TEXT("and the arena stands"), ACataclysmOneOnOneArena::Holding(Player.Character));
	return true;
}

/** Test 7. A 10 m leap aimed 15 m east from 5 m stops at the edge. */
CATACLYSM_ONE_ON_ONE_TEST(FCataclysmOneOnOneLeapTest, "Cataclysm.OneOnOne.ALeapAimedOutsideStopsAtTheEdge")
{
	using namespace CataclysmOneOnOneTest;
	CATACLYSM_ONE_ON_ONE_WORLD();

	FOneOnOnePlayer Player(World);
	ACataclysmEnemyCharacter* Carrier = OneOnOneCarrier(World);
	if (!TestTrue(TEXT("set-up: a player and a carrier"), Player.IsUsable() && Carrier)
		|| !TestNotNull(TEXT("set-up: the arena formed"), OneOnOneFormed(Carrier)))
	{
		return false;
	}
	UCataclysmMovementSkill* Leap = OneOnOneGrant<UCataclysmMovementSkill>(
		Player.System, Player.Character, ECataclysmAbilitySlot::Movement, TEXT("Mode=Leap; Range=10; Radius=1"),
		TEXT("A Leap"));
	if (!TestNotNull(TEXT("set-up: a leap"), Leap))
	{
		return false;
	}

	TestTrue(TEXT("the leap is used"),
			 OneOnOneUseAimedAt(Player.System, Leap, FVector(15.0f * OneOnOneMetre, 0.0f, 0.0f)));
	TestTrue(FString::Printf(TEXT("and stops inside 8 m (%.0f cm)"), OneOnOneFromCentre(Player.Character)),
			 OneOnOneFromCentre(Player.Character) <= UCataclysmEnemyModifiers::OneOnOneRadiusCm);
	OneOnOneSteps(Carrier, 1);
	TestNotNull(TEXT("and the arena stands"), ACataclysmOneOnOneArena::Holding(Player.Character));
	return true;
}

/** Test 8. A 10 m blink aimed 15 m east from 5 m stops at the edge. */
CATACLYSM_ONE_ON_ONE_TEST(FCataclysmOneOnOneBlinkTest, "Cataclysm.OneOnOne.ABlinkAimedOutsideStopsAtTheEdge")
{
	using namespace CataclysmOneOnOneTest;
	CATACLYSM_ONE_ON_ONE_WORLD();

	FOneOnOnePlayer Player(World);
	ACataclysmEnemyCharacter* Carrier = OneOnOneCarrier(World);
	if (!TestTrue(TEXT("set-up: a player and a carrier"), Player.IsUsable() && Carrier)
		|| !TestNotNull(TEXT("set-up: the arena formed"), OneOnOneFormed(Carrier)))
	{
		return false;
	}
	UCataclysmMovementSkill* Blink = OneOnOneGrant<UCataclysmMovementSkill>(
		Player.System, Player.Character, ECataclysmAbilitySlot::Movement, TEXT("Mode=Blink; Range=10; Radius=1"),
		TEXT("A Blink"));
	if (!TestNotNull(TEXT("set-up: a blink"), Blink))
	{
		return false;
	}

	TestTrue(TEXT("the blink is used"),
			 OneOnOneUseAimedAt(Player.System, Blink, FVector(15.0f * OneOnOneMetre, 0.0f, 0.0f)));
	TestTrue(FString::Printf(TEXT("and stops inside 8 m (%.0f cm)"), OneOnOneFromCentre(Player.Character)),
			 OneOnOneFromCentre(Player.Character) <= UCataclysmEnemyModifiers::OneOnOneRadiusCm);
	OneOnOneSteps(Carrier, 1);
	TestNotNull(TEXT("and the arena stands"), ACataclysmOneOnOneArena::Holding(Player.Character));
	return true;
}

/**
 * Test 9. A 10 m charge aimed 15 m east from 5 m stops at the edge, and so does one whose row passes through enemies:
 * that charge's capsule ignores only bodies carrying the hostile-body bit, and the ring's carry none.
 */
CATACLYSM_ONE_ON_ONE_TEST(FCataclysmOneOnOneChargeTest,
	"Cataclysm.OneOnOne.AChargeAimedOutsideStopsAtTheEdgeEvenPassingThroughEnemies")
{
	using namespace CataclysmOneOnOneTest;
	CATACLYSM_ONE_ON_ONE_WORLD();

	FOneOnOnePlayer Player(World);
	ACataclysmEnemyCharacter* Carrier = OneOnOneCarrier(World);
	if (!TestTrue(TEXT("set-up: a player and a carrier"), Player.IsUsable() && Carrier)
		|| !TestNotNull(TEXT("set-up: the arena formed"), OneOnOneFormed(Carrier)))
	{
		return false;
	}
	UCataclysmMovementSkill* Charge = OneOnOneGrant<UCataclysmMovementSkill>(
		Player.System, Player.Character, ECataclysmAbilitySlot::Movement, TEXT("Mode=Charge; Range=10; Radius=1"),
		TEXT("A Charge"));
	UCataclysmMovementSkill* Through = OneOnOneGrant<UCataclysmMovementSkill>(
		Player.System, Player.Character, ECataclysmAbilitySlot::Special,
		TEXT("Mode=Charge; Range=10; Radius=1; PassesThroughEnemies=1"), TEXT("A Charge Through"));
	if (!TestTrue(TEXT("set-up: two charges"), Charge && Through)
		|| !TestTrue(TEXT("set-up: the second passes through enemies"), Through->Params.bPassesThroughEnemies))
	{
		return false;
	}

	const FVector Aim(15.0f * OneOnOneMetre, 0.0f, 0.0f);
	TestTrue(TEXT("the charge is used"), OneOnOneUseAimedAt(Player.System, Charge, Aim));
	TestTrue(FString::Printf(TEXT("and stops inside 8 m (%.0f cm)"), OneOnOneFromCentre(Player.Character)),
			 OneOnOneFromCentre(Player.Character) <= UCataclysmEnemyModifiers::OneOnOneRadiusCm);

	Player.Character->SetActorLocation(OneOnOneFormsAt);
	TestTrue(TEXT("the charge through enemies is used"), OneOnOneUseAimedAt(Player.System, Through, Aim));
	TestTrue(FString::Printf(TEXT("and stops inside 8 m too (%.0f cm)"), OneOnOneFromCentre(Player.Character)),
			 OneOnOneFromCentre(Player.Character) <= UCataclysmEnemyModifiers::OneOnOneRadiusCm);
	OneOnOneSteps(Carrier, 1);
	TestNotNull(TEXT("and the arena stands"), ACataclysmOneOnOneArena::Holding(Player.Character));
	return true;
}

/**
 * Test 10. A mark left 12 m east before the arena forms; the return to it, from 5 m inside, stops at the edge. The mark
 * is left by the first press and the return made by the second, as the Dagger's Echo makes them.
 */
CATACLYSM_ONE_ON_ONE_TEST(FCataclysmOneOnOneRecallTest, "Cataclysm.OneOnOne.AReturnToAMarkOutsideStopsAtTheEdge")
{
	using namespace CataclysmOneOnOneTest;
	CATACLYSM_ONE_ON_ONE_WORLD();

	FOneOnOnePlayer Player(World, FVector(12.0f * OneOnOneMetre, 0.0f, 0.0f));
	ACataclysmEnemyCharacter* Carrier = OneOnOneCarrier(World);
	if (!TestTrue(TEXT("set-up: a player and a carrier"), Player.IsUsable() && Carrier))
	{
		return false;
	}
	UCataclysmMovementSkill* Echo = OneOnOneGrant<UCataclysmMovementSkill>(
		Player.System, Player.Character, ECataclysmAbilitySlot::Special,
		TEXT("Mode=Recall; Range=14; Radius=3; EffectDuration=8"), TEXT("A Return"));
	if (!TestNotNull(TEXT("set-up: a return"), Echo)
		|| !TestTrue(TEXT("set-up: the first press, 12 m east"), OneOnOnePress(Player.System, Echo))
		|| !TestTrue(TEXT("set-up: leaves a mark"), Echo->HasMark()))
	{
		return false;
	}

	Player.Character->SetActorLocation(OneOnOneFormsAt);
	if (!TestNotNull(TEXT("set-up: the arena formed"), OneOnOneFormed(Carrier)))
	{
		return false;
	}
	TestTrue(TEXT("the return is pressed"), OneOnOnePress(Player.System, Echo));
	TestTrue(FString::Printf(TEXT("and stops inside 8 m (%.0f cm)"), OneOnOneFromCentre(Player.Character)),
			 OneOnOneFromCentre(Player.Character) <= UCataclysmEnemyModifiers::OneOnOneRadiusCm);
	TestTrue(FString::Printf(TEXT("having moved toward the mark (%.0f cm)"), OneOnOneFromCentre(Player.Character)),
			 OneOnOneFromCentre(Player.Character) > 6.5f * OneOnOneMetre);
	OneOnOneSteps(Carrier, 1);
	TestNotNull(TEXT("and the arena stands"), ACataclysmOneOnOneArena::Holding(Player.Character));
	return true;
}

// ---------------------------------------------------------------------------
// 11-12. A move that passes walls crosses the edge, and getting out ends it.
// 13. A move the player did not choose does not cross it
// ---------------------------------------------------------------------------

/**
 * Test 11. With one ally eaten at the forming, the player trades places with their own minion 12 m east: the player is
 * outside, the next step ends the arena and takes the ring away, and the carrier keeps what it ate.
 */
CATACLYSM_ONE_ON_ONE_TEST(FCataclysmOneOnOneSwapTest,
	"Cataclysm.OneOnOne.TradingPlacesWithAMinionOutsideCrossesTheEdgeAndEndsTheArena")
{
	using namespace CataclysmOneOnOneTest;
	CATACLYSM_ONE_ON_ONE_WORLD();

	FOneOnOnePlayer Player(World);
	ACataclysmEnemyCharacter* Carrier = OneOnOneCarrier(World);
	ACataclysmEnemyCharacter* Eaten = OneOnOneCreatureAt(World, FVector(-3.0f * OneOnOneMetre, 0.0f, 0.0f), nullptr);
	if (!TestTrue(TEXT("set-up: a player, a carrier and an ally inside"), Player.IsUsable() && Carrier && Eaten))
	{
		return false;
	}
	const float MaxBefore = OneOnOneRead(Carrier, Vital::GetMaxHealthAttribute());
	if (!TestNotNull(TEXT("set-up: the arena formed"), OneOnOneFormed(Carrier)))
	{
		return false;
	}
	const float MaxFed = OneOnOneRead(Carrier, Vital::GetMaxHealthAttribute());
	if (!TestTrue(TEXT("set-up: the carrier ate its ally"), UCataclysmSkillEffects::IsDead(Eaten) && MaxFed > MaxBefore))
	{
		return false;
	}

	ACataclysmMinion* Minion = ACataclysmMinion::Spawn(Player.Character, FVector(12.0f * OneOnOneMetre, 0.0f, 0.0f),
													   /*Lifetime=*/20.0f, /*bBurns=*/false);
	UCataclysmMovementSkill* Vesselstep = OneOnOneGrant<UCataclysmMovementSkill>(
		Player.System, Player.Character, ECataclysmAbilitySlot::Movement, TEXT("Mode=Swap; Range=14; Radius=3"),
		TEXT("A Trade"));
	if (!TestTrue(TEXT("set-up: a minion and a trade"), Minion && Vesselstep))
	{
		return false;
	}

	TestTrue(TEXT("the trade is used"), OneOnOnePress(Player.System, Vesselstep));
	TestTrue(TEXT("with the minion"), Vesselstep->SwappedWith == Minion);
	TestTrue(FString::Printf(TEXT("the player is outside (%.0f cm)"), OneOnOneFromCentre(Player.Character)),
			 OneOnOneFromCentre(Player.Character) > UCataclysmEnemyModifiers::OneOnOneRadiusCm);
	OneOnOneSteps(Carrier, 1);
	TestTrue(TEXT("the next step ends the arena and the ring is taken away"), OneOnOneIsDown(Carrier, Player.Character));
	TestEqual(TEXT("and the carrier keeps what it ate"), OneOnOneRead(Carrier, Vital::GetMaxHealthAttribute()), MaxFed,
			  0.5f);
	return true;
}

/**
 * Test 12. Put behind a creature standing 12 m east, facing east, by Shadow Step's arrival
 * (`UCataclysmMovement::PlaceBehind`, unswept), the player is outside, and the arena ends. The creature is spawned after
 * the ring stands.
 */
CATACLYSM_ONE_ON_ONE_TEST(FCataclysmOneOnOneBehindTest, "Cataclysm.OneOnOne.SteppingBehindACreatureOutsideCrossesTheEdge")
{
	using namespace CataclysmOneOnOneTest;
	CATACLYSM_ONE_ON_ONE_WORLD();

	FOneOnOnePlayer Player(World);
	ACataclysmEnemyCharacter* Carrier = OneOnOneCarrier(World);
	if (!TestTrue(TEXT("set-up: a player and a carrier"), Player.IsUsable() && Carrier)
		|| !TestNotNull(TEXT("set-up: the arena formed"), OneOnOneFormed(Carrier)))
	{
		return false;
	}
	ACataclysmEnemyCharacter* Beyond = OneOnOneCreatureAt(World, FVector(12.0f * OneOnOneMetre, 0.0f, 0.0f), nullptr);
	if (!TestNotNull(TEXT("set-up: a creature 12 m east"), Beyond))
	{
		return false;
	}

	UCataclysmMovement::PlaceBehind(Player.Character, Beyond);
	TestTrue(FString::Printf(TEXT("the player is behind it, outside (%.0f cm)"), OneOnOneFromCentre(Player.Character)),
			 OneOnOneFromCentre(Player.Character) > UCataclysmEnemyModifiers::OneOnOneRadiusCm);
	OneOnOneSteps(Carrier, 1);
	TestTrue(TEXT("and the arena ends"), OneOnOneIsDown(Carrier, Player.Character));
	return true;
}

/**
 * Test 13. A ROW'S RANDOM TELEPORT NEVER TAKES THE PLAYER OUT, since they did not choose it: ruled by the coordinating
 * session on 2026-12-21, and until then it crossed the edge. A teleport of 6 m, pinned east at its whole reach, from 5 m
 * east of the centre. THE CONTROL, before the arena forms: the player stands 11 m from the centre. With the arena, and
 * every draw that same point, the player stays. With each draw turned a third of the way round from the one before, the
 * first point is refused and the second, inside, is taken. The arena stands after both. AND IT HOLDS NOBODY WHO IS
 * OUTSIDE: a player 11 m from the centre is moved, though the first point drawn, 17 m from it, is outside as well.
 */
CATACLYSM_ONE_ON_ONE_TEST(FCataclysmOneOnOneTeleportTest, "Cataclysm.OneOnOne.ARandomTeleportNeverCrossesTheEdge")
{
	using namespace CataclysmOneOnOneTest;
	CATACLYSM_ONE_ON_ONE_WORLD();

	const FOneOnOnePinnedTeleport East(0.0f, 1.0f);
	if (!TestTrue(TEXT("set-up: the teleport's three pins were found"), East.Found()))
	{
		return false;
	}
	FOneOnOnePlayer Player(World);
	ACataclysmEnemyCharacter* Carrier = OneOnOneCarrier(World);
	if (!TestTrue(TEXT("set-up: a player and a carrier"), Player.IsUsable() && Carrier))
	{
		return false;
	}

	TestTrue(TEXT("control: with no arena the teleport moves the player"), Player.System->TeleportTheWearerRandomly(6.0f));
	TestEqual(TEXT("control: to 11 m from the centre"), OneOnOneFromCentre(Player.Character), 11.0f * OneOnOneMetre, 1.0f);
	Player.Character->SetActorLocation(OneOnOneFormsAt);
	if (!TestNotNull(TEXT("set-up: the arena formed"), OneOnOneFormed(Carrier)))
	{
		return false;
	}

	TestFalse(TEXT("**with the arena the same teleport does not move the player**"),
			  Player.System->TeleportTheWearerRandomly(6.0f));
	TestEqual(TEXT("who is where they stood"), static_cast<float>(FVector::Dist2D(Player.At(), OneOnOneFormsAt)), 0.0f,
			  0.01f);
	OneOnOneSteps(Carrier, 1);
	TestTrue(TEXT("and the arena stands"), ACataclysmOneOnOneArena::Holding(Player.Character) == Carrier->OneOnOneArena.Get()
			 && Carrier->OneOnOneArena.IsValid());

	const FOneOnOnePinnedTeleport Turning(0.0f, 1.0f, /*Turn=*/120.0f);
	TestTrue(TEXT("**when the next draw is a point inside, the teleport moves the player**"),
			 Player.System->TeleportTheWearerRandomly(6.0f));
	const FVector SecondDraw = OneOnOneFormsAt + FVector(-3.0f, 3.0f * FMath::Sqrt(3.0f), 0.0f) * OneOnOneMetre;
	TestEqual(TEXT("to that point"), static_cast<float>(FVector::Dist2D(Player.At(), SecondDraw)), 0.0f, 1.0f);
	OneOnOneSteps(Carrier, 1);
	TestNotNull(TEXT("and the arena stands"), ACataclysmOneOnOneArena::Holding(Player.Character));

	Player.Character->SetActorLocation(FVector(11.0f * OneOnOneMetre, 0.0f, 0.0f));
	TestTrue(TEXT("a player who is outside the arena is moved"), Player.System->TeleportTheWearerRandomly(6.0f));
	return true;
}

// ---------------------------------------------------------------------------
// 14-15. A death ends it
// ---------------------------------------------------------------------------

/** Test 14. The carrier killed by the player: the ring is taken away at once, before any step. */
CATACLYSM_ONE_ON_ONE_TEST(FCataclysmOneOnOneCarrierDiesTest, "Cataclysm.OneOnOne.TheCarriersDeathEndsTheArenaAndRemovesTheRing")
{
	using namespace CataclysmOneOnOneTest;
	CATACLYSM_ONE_ON_ONE_WORLD();

	FOneOnOnePlayer Player(World);
	ACataclysmEnemyCharacter* Carrier = OneOnOneCarrier(World);
	if (!TestTrue(TEXT("set-up: a player and a carrier"), Player.IsUsable() && Carrier))
	{
		return false;
	}
	ACataclysmOneOnOneArena* Arena = OneOnOneFormed(Carrier);
	if (!TestNotNull(TEXT("set-up: the arena formed"), Arena))
	{
		return false;
	}

	UCataclysmSkillEffects::ApplyHit(Player.Character, Carrier, 1000000.0f);
	if (!TestTrue(TEXT("set-up: the carrier is dead"), UCataclysmSkillEffects::IsDead(Carrier)))
	{
		return false;
	}
	TestTrue(TEXT("its death ends the arena"), OneOnOneIsDown(Carrier, Player.Character));
	TestFalse(TEXT("and the ring is taken away"), IsValid(Arena) && !Arena->IsActorBeingDestroyed());
	return true;
}

/** Test 15. The player dead: the next step ends the arena and takes the ring away. */
CATACLYSM_ONE_ON_ONE_TEST(FCataclysmOneOnOnePlayerDiesTest, "Cataclysm.OneOnOne.ThePlayersDeathEndsTheArena")
{
	using namespace CataclysmOneOnOneTest;
	CATACLYSM_ONE_ON_ONE_WORLD();

	FOneOnOnePlayer Player(World);
	ACataclysmEnemyCharacter* Carrier = OneOnOneCarrier(World);
	if (!TestTrue(TEXT("set-up: a player and a carrier"), Player.IsUsable() && Carrier))
	{
		return false;
	}
	ACataclysmOneOnOneArena* Arena = OneOnOneFormed(Carrier);
	if (!TestNotNull(TEXT("set-up: the arena formed"), Arena))
	{
		return false;
	}

	UCataclysmSkillEffects::ReduceHealthDirectly(Player.Character, Player.Character, 1000000.0f);
	if (!TestTrue(TEXT("set-up: the player is dead"), UCataclysmSkillEffects::IsDead(Player.Character)))
	{
		return false;
	}
	OneOnOneSteps(Carrier, 1);
	TestTrue(TEXT("the next step ends the arena"), OneOnOneIsDown(Carrier, Player.Character));
	TestFalse(TEXT("and the ring is taken away"), IsValid(Arena) && !Arena->IsActorBeingDestroyed());
	return true;
}

// ---------------------------------------------------------------------------
// 16-18. What else the edge does and does not stop
// ---------------------------------------------------------------------------

/** Test 16. The player's projectile, fired east from inside, strikes a creature 12 m east. */
CATACLYSM_ONE_ON_ONE_TEST(FCataclysmOneOnOneProjectileTest, "Cataclysm.OneOnOne.AProjectileCrossesTheEdge")
{
	using namespace CataclysmOneOnOneTest;
	CATACLYSM_ONE_ON_ONE_WORLD();

	FOneOnOnePlayer Player(World);
	ACataclysmEnemyCharacter* Carrier = OneOnOneCarrier(World);
	if (!TestTrue(TEXT("set-up: a player and a carrier"), Player.IsUsable() && Carrier)
		|| !TestNotNull(TEXT("set-up: the arena formed"), OneOnOneFormed(Carrier)))
	{
		return false;
	}
	ACataclysmEnemyCharacter* Beyond = OneOnOneCreatureAt(World, FVector(12.0f * OneOnOneMetre, 0.0f, 0.0f), nullptr);
	if (!TestNotNull(TEXT("set-up: a creature 12 m east"), Beyond))
	{
		return false;
	}
	const float Before = OneOnOneRead(Beyond, Vital::GetHealthAttribute());

	ACataclysmProjectile* Shot = ACataclysmProjectile::Fire(
		Player.Character, Player.At() + FVector(60.0f, 0.0f, 0.0f), FVector(20.0f * OneOnOneMetre, 0.0f, 0.0f),
		/*InRadiusCm=*/50.0f, /*InSpeed=*/1200.0f, /*InPierce=*/0, /*bInReturns=*/false, /*InDamagePercent=*/100.0f,
		FGameplayTagContainer(), /*bInBurns=*/false, /*InBodyMesh=*/nullptr, /*InFlightSeconds=*/0.0f,
		/*InCritChancePercent=*/0.0f);
	if (!TestNotNull(TEXT("set-up: a projectile"), Shot))
	{
		return false;
	}
	for (int32 Step = 0; Shot && Step < 100 && Shot->Step(0.05f); ++Step)
	{
	}
	const float Took = Before - OneOnOneRead(Beyond, Vital::GetHealthAttribute());
	TestTrue(FString::Printf(TEXT("it crossed the edge and struck the creature (%.1f)"), Took), Took > 0.0f);
	return true;
}

/** Test 17. The carrier walked 12 m east from the centre stops at the edge. */
CATACLYSM_ONE_ON_ONE_TEST(FCataclysmOneOnOneCarrierHeldTest, "Cataclysm.OneOnOne.TheCarrierIsHeldInsideToo")
{
	using namespace CataclysmOneOnOneTest;
	CATACLYSM_ONE_ON_ONE_WORLD();

	FOneOnOnePlayer Player(World, FVector(0.0f, 5.0f * OneOnOneMetre, 0.0f));
	ACataclysmEnemyCharacter* Carrier = OneOnOneCarrier(World);
	if (!TestTrue(TEXT("set-up: a player and a carrier"), Player.IsUsable() && Carrier)
		|| !TestNotNull(TEXT("set-up: the arena formed"), OneOnOneFormed(Carrier)))
	{
		return false;
	}

	OneOnOneWalk(Carrier, FVector::ForwardVector, 60);
	TestTrue(FString::Printf(TEXT("the carrier is still inside 8 m (%.0f cm)"), OneOnOneFromCentre(Carrier)),
			 OneOnOneFromCentre(Carrier) <= UCataclysmEnemyModifiers::OneOnOneRadiusCm);
	TestTrue(FString::Printf(TEXT("and walked as far as the edge (%.0f cm)"), OneOnOneFromCentre(Carrier)),
			 OneOnOneFromCentre(Carrier) > 6.5f * OneOnOneMetre);
	return true;
}

/** Test 18. The player's minion and a creature of the carrier's side, both 12 m out and walked toward the centre, stay out. */
CATACLYSM_ONE_ON_ONE_TEST(FCataclysmOneOnOneOutsideStaysOutTest, "Cataclysm.OneOnOne.AMinionOrACreatureOutsideCannotEnter")
{
	using namespace CataclysmOneOnOneTest;
	CATACLYSM_ONE_ON_ONE_WORLD();

	FOneOnOnePlayer Player(World);
	ACataclysmEnemyCharacter* Carrier = OneOnOneCarrier(World);
	if (!TestTrue(TEXT("set-up: a player and a carrier"), Player.IsUsable() && Carrier)
		|| !TestNotNull(TEXT("set-up: the arena formed"), OneOnOneFormed(Carrier)))
	{
		return false;
	}
	ACataclysmMinion* Minion = ACataclysmMinion::Spawn(Player.Character, FVector(0.0f, 12.0f * OneOnOneMetre, 0.0f),
													   /*Lifetime=*/20.0f, /*bBurns=*/false);
	ACataclysmEnemyCharacter* Ally = OneOnOneCreatureAt(World, FVector(-12.0f * OneOnOneMetre, 0.0f, 0.0f), nullptr);
	if (!TestTrue(TEXT("set-up: a minion and an ally outside"), Minion && Ally))
	{
		return false;
	}

	OneOnOneWalk(Minion, -FVector::RightVector, 60);
	OneOnOneWalk(Ally, FVector::ForwardVector, 60);
	TestTrue(FString::Printf(TEXT("the minion stays outside (%.0f cm)"), OneOnOneFromCentre(Minion)),
			 OneOnOneFromCentre(Minion) > UCataclysmEnemyModifiers::OneOnOneRadiusCm);
	TestTrue(FString::Printf(TEXT("and walked as far as the edge (%.0f cm)"), OneOnOneFromCentre(Minion)),
			 OneOnOneFromCentre(Minion) < 9.5f * OneOnOneMetre);
	TestTrue(FString::Printf(TEXT("the ally stays outside (%.0f cm)"), OneOnOneFromCentre(Ally)),
			 OneOnOneFromCentre(Ally) > UCataclysmEnemyModifiers::OneOnOneRadiusCm);
	TestTrue(FString::Printf(TEXT("and walked as far as the edge (%.0f cm)"), OneOnOneFromCentre(Ally)),
			 OneOnOneFromCentre(Ally) < 9.5f * OneOnOneMetre);
	return true;
}

// ---------------------------------------------------------------------------
// 19-21. Added at the registration's acceptance: the warning, a summon, the status line
// ---------------------------------------------------------------------------

/**
 * Test 19. THE WARNING IS COUNTERPLAY: the player called at 5 m steps out to 9 m inside the second, and no ring forms
 * and the ally inside is not eaten. The carrier's one use is spent, so back at 5 m nothing is called again: a judgement
 * of the building session, recorded in `docs/DECISIONS.md`.
 */
CATACLYSM_ONE_ON_ONE_TEST(FCataclysmOneOnOneWarningEscapedTest,
	"Cataclysm.OneOnOne.APlayerWhoLeavesTheCircleDuringTheWarningIsNotHeld")
{
	using namespace CataclysmOneOnOneTest;
	CATACLYSM_ONE_ON_ONE_WORLD();

	FOneOnOnePlayer Player(World);
	ACataclysmEnemyCharacter* Carrier = OneOnOneCarrier(World);
	ACataclysmEnemyCharacter* Inside = OneOnOneCreatureAt(World, FVector(-3.0f * OneOnOneMetre, 0.0f, 0.0f), nullptr);
	if (!TestTrue(TEXT("set-up: a player, a carrier and an ally inside"), Player.IsUsable() && Carrier && Inside))
	{
		return false;
	}
	const float MaxBefore = OneOnOneRead(Carrier, Vital::GetMaxHealthAttribute());

	OneOnOneSteps(Carrier, 1);
	if (!TestTrue(TEXT("set-up: called at 5 m"), Carrier->OneOnOneWarningSecondsLeft > 0.0f))
	{
		return false;
	}
	Player.Character->SetActorLocation(FVector(9.0f * OneOnOneMetre, 0.0f, 0.0f));
	OneOnOneSteps(Carrier, 4);
	TestTrue(TEXT("stepped out to 9 m in the warning, no ring forms"), OneOnOneIsDown(Carrier, Player.Character));
	TestFalse(TEXT("and the warning's circle is gone"), Carrier->OneOnOneWarningMarker.IsValid());
	TestFalse(TEXT("the ally inside is not eaten"), UCataclysmSkillEffects::IsDead(Inside));
	TestEqual(TEXT("and the carrier gains nothing"), OneOnOneRead(Carrier, Vital::GetMaxHealthAttribute()), MaxBefore,
			  0.01f);

	Player.Character->SetActorLocation(OneOnOneFormsAt);
	OneOnOneSteps(Carrier, 8);
	TestTrue(TEXT("its one use is spent: back at 5 m, nothing forms"), OneOnOneIsDown(Carrier, Player.Character));
	TestEqual(TEXT("and nothing is called"), Carrier->OneOnOneWarningSecondsLeft, 0.0f);
	return true;
}

/** Test 20. Summon Imp used by the player inside: the imp appears inside, and the arena stands. */
CATACLYSM_ONE_ON_ONE_TEST(FCataclysmOneOnOneSummonInsideTest, "Cataclysm.OneOnOne.AMinionSummonedInsideAppearsInside")
{
	using namespace CataclysmOneOnOneTest;
	CATACLYSM_ONE_ON_ONE_WORLD();

	FOneOnOnePlayer Player(World);
	ACataclysmEnemyCharacter* Carrier = OneOnOneCarrier(World);
	if (!TestTrue(TEXT("set-up: a player and a carrier"), Player.IsUsable() && Carrier)
		|| !TestNotNull(TEXT("set-up: the arena formed"), OneOnOneFormed(Carrier)))
	{
		return false;
	}
	UCataclysmSummonSkill* Summon = OneOnOneGrant<UCataclysmSummonSkill>(
		Player.System, Player.Character, ECataclysmAbilitySlot::Special,
		TEXT("Count=1; Duration=20; Radius=3; Minions=Imp:1"), TEXT("Summon Imp"));
	if (!TestNotNull(TEXT("set-up: Summon Imp"), Summon))
	{
		return false;
	}

	TestTrue(TEXT("Summon Imp is used"), OneOnOnePress(Player.System, Summon));
	// IT RISES AS THE USER'S BODY STRIKES.
	CataclysmTestWorld::RunClock(World, 2.0f);
	ACataclysmMinion* Imp = Summon->LivingMinionCount() > 0 ? Summon->Minions.Last().Get() : nullptr;
	if (!TestNotNull(TEXT("an imp rose"), Imp))
	{
		return false;
	}
	TestTrue(FString::Printf(TEXT("inside the ring (%.0f cm)"), OneOnOneFromCentre(Imp)),
			 OneOnOneFromCentre(Imp) <= UCataclysmEnemyModifiers::OneOnOneRadiusCm);
	OneOnOneSteps(Carrier, 1);
	TestNotNull(TEXT("and the arena stands"), ACataclysmOneOnOneArena::Holding(Player.Character));
	return true;
}

/**
 * Test 21. The status line under the health bar says "1 On 1" on the carrier and on the player while the ring stands,
 * and on neither during the warning or after it ends. THE CONTROL: a plain creature's line never says it.
 */
CATACLYSM_ONE_ON_ONE_TEST(FCataclysmOneOnOneStatusLineTest,
	"Cataclysm.OneOnOne.TheStatusLineSaysOneOnOneWhileTheArenaStandsAndNotAfter")
{
	using namespace CataclysmOneOnOneTest;
	CATACLYSM_ONE_ON_ONE_WORLD();

	FOneOnOnePlayer Player(World);
	ACataclysmEnemyCharacter* Carrier = OneOnOneCarrier(World);
	if (!TestTrue(TEXT("set-up: a player and a carrier"), Player.IsUsable() && Carrier))
	{
		return false;
	}
	const auto Says = [](const AActor* Actor)
	{
		return UCataclysmCombatOverlay::WarModifierTextFor(Actor).Contains(TEXT("1 On 1"));
	};

	OneOnOneSteps(Carrier, 1);
	TestFalse(TEXT("in the warning, the carrier's line does not say it"), Says(Carrier));
	TestFalse(TEXT("nor the player's"), Says(Player.Character));

	OneOnOneSteps(Carrier, 4);
	if (!TestNotNull(TEXT("set-up: the arena formed"), ACataclysmOneOnOneArena::Holding(Player.Character)))
	{
		return false;
	}
	TestTrue(TEXT("while it stands, the carrier's line says it"), Says(Carrier));
	TestTrue(TEXT("and the player's"), Says(Player.Character));
	ACataclysmEnemyCharacter* Plain = OneOnOneCreatureAt(World, FVector(-12.0f * OneOnOneMetre, 0.0f, 0.0f), nullptr);
	TestFalse(TEXT("control: a plain creature's does not"), Plain && Says(Plain));

	Player.Character->SetActorLocation(FVector(12.0f * OneOnOneMetre, 0.0f, 0.0f));
	OneOnOneSteps(Carrier, 1);
	if (!TestTrue(TEXT("set-up: the player outside ended it"), OneOnOneIsDown(Carrier, Player.Character)))
	{
		return false;
	}
	TestFalse(TEXT("after it ends, the carrier's line does not say it"), Says(Carrier));
	TestFalse(TEXT("nor the player's"), Says(Player.Character));
	return true;
}

/**
 * Test 22. A FLOOR SOURCE INSIDE THE RING IS NOT EATEN. Found 2026-12-05 by checking every ally search in
 * `CataclysmEnemyModifiers.cpp` after Infernal Sacrifice ate the Psyker's Soul Anchors: the forming ate any ally that
 * could be hurt, a floor source included. A Soul Anchor 2 m off and an ordinary ally 4 m off, both inside.
 * CONTROL: the ordinary ally is eaten, so the forming ate. THE CASE: the anchor stands at its whole health.
 */
CATACLYSM_ONE_ON_ONE_TEST(FCataclysmOneOnOneSparesAFloorSourceTest, "Cataclysm.OneOnOne.AFloorSourceInsideIsNotEaten")
{
	using namespace CataclysmOneOnOneTest;
	CATACLYSM_ONE_ON_ONE_WORLD();

	FOneOnOnePlayer Player(World);
	ACataclysmEnemyCharacter* Carrier = OneOnOneCarrier(World);
	ACataclysmEnemyCharacter* Inside = OneOnOneCreatureAt(World, FVector(-4.0f * OneOnOneMetre, 0.0f, 0.0f), nullptr);
	FActorSpawnParameters Spawn;
	Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;
	ACataclysmSoulAnchorCharacter* Anchor = World->SpawnActor<ACataclysmSoulAnchorCharacter>(
		ACataclysmSoulAnchorCharacter::StaticClass(), FVector(0.0f, -2.0f * OneOnOneMetre, 0.0f), FRotator::ZeroRotator,
		Spawn);
	if (!TestTrue(TEXT("set-up: a player, a carrier, an ally and a Soul Anchor"),
				  Player.IsUsable() && Carrier && Inside && Anchor))
	{
		return false;
	}
	Anchor->SetGenericTeamId(Carrier->GetGenericTeamId());
	Anchor->SetHealth(OneOnOneMostHealth);

	if (!TestNotNull(TEXT("the arena formed"), OneOnOneFormed(Carrier)))
	{
		return false;
	}
	const float AnchorHealth = OneOnOneRead(Anchor, UCataclysmVitalAttributeSet::GetHealthAttribute());
	AddInfo(FString::Printf(TEXT("1 ON 1 AND A FLOOR SOURCE: the ally was eaten %s; the Soul Anchor is dead %s, at "
								 "%.1f health"),
							UCataclysmSkillEffects::IsDead(Inside) ? TEXT("yes") : TEXT("no"),
							UCataclysmSkillEffects::IsDead(Anchor) ? TEXT("yes") : TEXT("no"), AnchorHealth));
	TestTrue(TEXT("CONTROL: the ordinary ally inside is eaten"), UCataclysmSkillEffects::IsDead(Inside));
	TestFalse(TEXT("THE SOUL ANCHOR INSIDE IS NOT EATEN"), UCataclysmSkillEffects::IsDead(Anchor));
	TestEqual(TEXT("and it stands at its whole health"), AnchorHealth, OneOnOneMostHealth, 0.01f);
	return true;
}

/**
 * SEEN ON FILM, 2027-01-01: a Shieldbearer of the Siege Commander's own squad called its arena beside him and ate him. His floor was won and his
 * two sure items fell, with nobody having struck him. NO RULE OF A CREATURE ENDS A BOSS: the ring forms, the ordinary ally is eaten, the Boss stands.
 */
CATACLYSM_ONE_ON_ONE_TEST(FCataclysmOneOnOneSparesABossTest, "Cataclysm.OneOnOne.ABossInsideIsNotEaten")
{
	using namespace CataclysmOneOnOneTest;
	CATACLYSM_ONE_ON_ONE_WORLD();

	FOneOnOnePlayer Player(World);
	ACataclysmEnemyCharacter* Carrier = OneOnOneCarrier(World);
	ACataclysmEnemyCharacter* Inside = OneOnOneCreatureAt(World, FVector(-4.0f * OneOnOneMetre, 0.0f, 0.0f), nullptr);
	ACataclysmEnemyCharacter* Boss = OneOnOneCreatureAt(World, FVector(0.0f, -2.0f * OneOnOneMetre, 0.0f), nullptr);
	if (!TestTrue(TEXT("set-up: a player, a carrier, an ally and one to be the Boss"),
				  Player.IsUsable() && Carrier && Inside && Boss))
	{
		return false;
	}
	Boss->SetRarityStep(ACataclysmEnemyCharacter::FirstBossRarityStep);
	TestTrue(TEXT("set-up: it is a Boss, on the carrier's side"),
			 Boss->IsBoss() && Boss->GetGenericTeamId() == Carrier->GetGenericTeamId());
	const float Before = OneOnOneRead(Boss, UCataclysmVitalAttributeSet::GetHealthAttribute());

	if (!TestNotNull(TEXT("the arena formed"), OneOnOneFormed(Carrier)))
	{
		return false;
	}
	TestTrue(TEXT("CONTROL: the ordinary ally inside is eaten"), UCataclysmSkillEffects::IsDead(Inside));
	TestFalse(TEXT("THE BOSS INSIDE IS NOT EATEN"), UCataclysmSkillEffects::IsDead(Boss));
	TestEqual(TEXT("and it stands at its whole health"),
			  OneOnOneRead(Boss, UCataclysmVitalAttributeSet::GetHealthAttribute()), Before, 0.01f);
	return true;
}

// ---------------------------------------------------------------------------
// 23-25. A ring never outlives its floor
// ---------------------------------------------------------------------------

/**
 * REPORTED BY THE OWNER ON 2026-12-16: a ring standing when the player went down the stairs stood on every later floor,
 * and the player's status line kept saying "1 On 1". A floor change destroys the floor's creatures and kills none, and
 * the floor clear did not sweep the ring. THREE WAYS A RING NOW ENDS, ONE TEST EACH, and each test fails when only its
 * own way is missing: a carrier destroyed without dying (test 23), a carrier taken as a thrall (test 24), and the floor
 * clear sweeping a ring whose carrier it keeps (test 25). A single floor-clear test with an ordinary carrier would pass
 * with either of the first and the third, so it could prove neither.
 *
 * EACH ASKS THREE THINGS, because the report named two of them: no ring stands in the world, no ring holds the player,
 * and the player's status line does not say "1 On 1".
 */
namespace CataclysmOneOnOneTest
{
	/** How many rings stand in `World`: not destroyed, and not on their way to it. */
	int32 OneOnOneRingsStanding(UWorld* World)
	{
		int32 Standing = 0;
		for (TActorIterator<ACataclysmOneOnOneArena> It(World); It; ++It)
		{
			Standing += (IsValid(*It) && !It->IsActorBeingDestroyed()) ? 1 : 0;
		}
		return Standing;
	}

	bool OneOnOneLineSaysIt(const AActor* Actor)
	{
		return UCataclysmCombatOverlay::WarModifierTextFor(Actor).Contains(TEXT("1 On 1"));
	}
}

/**
 * Test 23. A CARRIER DESTROYED WITHOUT DYING TAKES ITS RING WITH IT: `Destroy` and nothing else, which is what the game
 * mode's `ClearFloorEnemies` does to every creature of the floor at a floor change. No floor clear runs, so the sweep
 * cannot be what takes the ring.
 */
CATACLYSM_ONE_ON_ONE_TEST(FCataclysmOneOnOneDestroyedTest,
	"Cataclysm.OneOnOne.ACarrierDestroyedWithoutDyingTakesItsRingWithIt")
{
	using namespace CataclysmOneOnOneTest;
	CATACLYSM_ONE_ON_ONE_WORLD();

	FOneOnOnePlayer Player(World);
	ACataclysmEnemyCharacter* Carrier = OneOnOneCarrier(World);
	if (!TestTrue(TEXT("set-up: a player and a carrier"), Player.IsUsable() && Carrier))
	{
		return false;
	}
	if (!TestNotNull(TEXT("set-up: the arena formed"), OneOnOneFormed(Carrier))
		|| !TestEqual(TEXT("set-up: one ring stands"), OneOnOneRingsStanding(World), 1)
		|| !TestTrue(TEXT("set-up: the player's line says 1 On 1"), OneOnOneLineSaysIt(Player.Character)))
	{
		return false;
	}

	if (!TestFalse(TEXT("set-up: the carrier is alive before it is destroyed"), UCataclysmSkillEffects::IsDead(Carrier)))
	{
		return false;
	}
	Carrier->Destroy();
	if (!TestFalse(TEXT("set-up: the carrier is destroyed"), IsValid(Carrier)))
	{
		return false;
	}

	TestEqual(TEXT("no ring stands"), OneOnOneRingsStanding(World), 0);
	TestNull(TEXT("no ring holds the player"), ACataclysmOneOnOneArena::Holding(Player.Character));
	TestFalse(TEXT("and the player's line does not say 1 On 1"), OneOnOneLineSaysIt(Player.Character));
	return true;
}

/**
 * Test 24. TAKING THE CARRIER AS A THRALL LOWERS ITS RING. A judgement by the coordinating session, 2026-12-16: the row's
 * arena "lasts until one of you is defeated", and a carrier made the player's thrall is defeated and is now the player's
 * ally. It is also why no carrier is kept at a floor change holding a ring: a floor change keeps only the player's
 * thralls, and a thrall calls 1 On 1 only on a player who is its enemy. No floor clear runs here.
 */
CATACLYSM_ONE_ON_ONE_TEST(FCataclysmOneOnOneTakenTest, "Cataclysm.OneOnOne.TakingTheCarrierAsAThrallLowersItsRing")
{
	using namespace CataclysmOneOnOneTest;
	CATACLYSM_ONE_ON_ONE_WORLD();

	FOneOnOnePlayer Player(World);
	ACataclysmEnemyCharacter* Carrier = OneOnOneCarrier(World);
	if (!TestTrue(TEXT("set-up: a player and a carrier"), Player.IsUsable() && Carrier))
	{
		return false;
	}
	if (!TestNotNull(TEXT("set-up: the arena formed"), OneOnOneFormed(Carrier))
		|| !TestEqual(TEXT("set-up: one ring stands"), OneOnOneRingsStanding(World), 1)
		|| !TestTrue(TEXT("set-up: the player's line says 1 On 1"), OneOnOneLineSaysIt(Player.Character)))
	{
		return false;
	}

	if (!TestTrue(TEXT("set-up: the player takes the carrier"), UCataclysmCommand::Subjugate(Player.Character, Carrier))
		|| !TestTrue(TEXT("set-up: it is the player's thrall"),
					 UCataclysmCommand::CommanderOf(Carrier) == Player.Character))
	{
		return false;
	}
	TestTrue(TEXT("CONTROL: the thrall stands, alive, so no death or destruction lowered the ring"),
			 IsValid(Carrier) && !UCataclysmSkillEffects::IsDead(Carrier));

	TestEqual(TEXT("no ring stands"), OneOnOneRingsStanding(World), 0);
	TestNull(TEXT("no ring holds the player"), ACataclysmOneOnOneArena::Holding(Player.Character));
	TestFalse(TEXT("the player's line does not say 1 On 1"), OneOnOneLineSaysIt(Player.Character));
	TestFalse(TEXT("nor the thrall's"), OneOnOneLineSaysIt(Carrier));
	return true;
}

/**
 * Test 25. THE FLOOR CLEAR TAKES A RING WHOSE CARRIER IT KEEPS: a carrier a floor rule raised, on a save's restore
 * inside a dungeon (`bKeepTheRulesCreatures`), which keeps that creature because the rebuilt floor placed it. The carrier
 * is neither destroyed nor taken, so only the sweep can take the ring. A judgement by the coordinating session,
 * 2026-12-16: the carrier stays, its ring goes, and it never calls 1 On 1 again.
 */
CATACLYSM_ONE_ON_ONE_TEST(FCataclysmOneOnOneKeptCarrierTest,
	"Cataclysm.OneOnOne.TheFloorClearTakesTheRingOfACarrierItKeeps")
{
	using namespace CataclysmOneOnOneTest;
	CATACLYSM_ONE_ON_ONE_WORLD();

	FOneOnOnePlayer Player(World);
	ACataclysmEnemyCharacter* Carrier = OneOnOneCarrier(World);
	if (!TestTrue(TEXT("set-up: a player and a carrier"), Player.IsUsable() && Carrier))
	{
		return false;
	}
	Carrier->bRaisedByARule = true;
	if (!TestNotNull(TEXT("set-up: the arena formed"), OneOnOneFormed(Carrier))
		|| !TestEqual(TEXT("set-up: one ring stands"), OneOnOneRingsStanding(World), 1)
		|| !TestTrue(TEXT("set-up: the player's line says 1 On 1"), OneOnOneLineSaysIt(Player.Character)))
	{
		return false;
	}

	UCataclysmFloorContents::ClearTheFloor(*World, /*bCarryFollowers=*/false, /*bKeepTheRulesCreatures=*/true);
	if (!TestTrue(TEXT("CONTROL: the floor clear kept the rule's carrier, alive"),
				  IsValid(Carrier) && !Carrier->IsActorBeingDestroyed() && !UCataclysmSkillEffects::IsDead(Carrier)))
	{
		return false;
	}

	TestEqual(TEXT("no ring stands"), OneOnOneRingsStanding(World), 0);
	TestNull(TEXT("no ring holds the player"), ACataclysmOneOnOneArena::Holding(Player.Character));
	TestFalse(TEXT("the player's line does not say 1 On 1"), OneOnOneLineSaysIt(Player.Character));
	TestFalse(TEXT("nor the carrier's"), OneOnOneLineSaysIt(Carrier));

	// AND IT NEVER CALLS 1 ON 1 AGAIN, though the player stands where it was first called.
	OneOnOneSteps(Carrier, 8);
	TestEqual(TEXT("two seconds of steps later, no ring stands"), OneOnOneRingsStanding(World), 0);
	return true;
}

#undef CATACLYSM_ONE_ON_ONE_WORLD
#undef CATACLYSM_ONE_ON_ONE_TEST

#endif // WITH_AUTOMATION_TESTS
