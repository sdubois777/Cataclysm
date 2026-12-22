// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmClassResourceAttributeSet.h"
#include "AbilitySystem/CataclysmCombatAttributeSet.h"
#include "AbilitySystem/CataclysmGroundZone.h"
#include "AbilitySystem/CataclysmProjectile.h"
#include "AbilitySystem/CataclysmResistanceAttributeSet.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmSkillShape.h"
#include "AbilitySystem/CataclysmSkillTemplate.h"
#include "AbilitySystem/CataclysmSkillTemplates.h"
#include "AbilitySystem/CataclysmStrikeEffect.h"
#include "AbilitySystem/CataclysmTeams.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "AbilitySystem/CataclysmWeaponSkills.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "Tests/CataclysmTestWorld.h"
#include "Components/SphereComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameplayTagContainer.h"
#include "Misc/ScopeExit.h"

/**
 * THE CODE UNDER THE FIRST VOID WEAPON SKILLS (2026-12-21, the Void plan's step 1a): a pull to where an area lands (No
 * Way Out), one made as a cast delay begins (Fallen Moon), blows that draw the neighbours of what they strike (Weight), a
 * strike that lands again later (Fault), ground that draws enemies in (Gravity Well), and an area drawn where it lands.
 * See the decisions entry "The code for the Void Staff and Warhammer skills".
 *
 * THE CELLS ARE THE ROWS' OWN, typed here so a test drives the code whatever the table holds;
 * `tools/tests/test_void_skill_keys.py` compares them with the rows. THE GROUP `Cataclysm.VoidSkillRows.` AT THE END grants
 * the rows of the game's own table instead.
 */
namespace CataclysmVoidSkillCodeTest
{
	constexpr float VoidMetre = 100.0f;

	/** How near a place a body has to end to count as brought to it: two bodies brought there stand side by side. */
	constexpr float VoidHeapedCm = 200.0f;

	const TCHAR* const NoWayOutCell =
		TEXT("Range=14; Radius=10; Speed=0; Pierce=0; ForcedMovement=Pull, Knockdown; ForcedMovementDuration=2; "
			 "PullsToLandingPoint=1");
	const TCHAR* const FallenMoonCell =
		TEXT("Range=8; Radius=6; Speed=0; CastDelay=1.5; ForcedMovement=Pull, Knockdown; ForcedMovementDuration=2; "
			 "PullsToLandingPoint=1; PullsAtDelayStart=1");
	const TCHAR* const WeightCell =
		TEXT("Duration=8; EveryBlow=1; ForcedMovement=Pull; ForcedMovementDistance=2; PullsNeighboursWithin=4");
	const TCHAR* const FaultCell = TEXT("Radius=4; Angle=360; StrikesAgainAfter=1");
	const TCHAR* const GravityWellCell =
		TEXT("Range=14; Radius=5; Speed=0; GroundRadius=5; GroundDuration=6; GroundPercent=16.7; Effect=Cripple; "
			 "EffectMagnitude=40; GroundPullSpeed=1.2");

	/**
	 * Somebody who can use a skill and whom an overlap finds: the rig of `CataclysmDeathSkillsTests.cpp`'s
	 * `FDeathSkillFighter`, under its own name so the files can share a unity build. On no team, which is hostile to all.
	 */
	struct FVoidFighter
	{
		FVoidFighter(UWorld* World, const FVector& Where)
		{
			Actor = World->SpawnActor<AActor>(Where, FRotator::ZeroRotator);
			check(Actor);
			USphereComponent* Sphere = NewObject<USphereComponent>(Actor);
			Sphere->InitSphereRadius(34.0f);
			Sphere->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
			Sphere->SetCollisionObjectType(ECC_Pawn);
			Sphere->SetCollisionResponseToAllChannels(ECR_Overlap);
			Actor->SetRootComponent(Sphere);
			Sphere->RegisterComponent();
			Actor->SetActorLocation(Where);

			System = NewObject<UCataclysmAbilitySystemComponent>(Actor);
			System->RegisterComponent();
			System->AddAttributeSetSubobject(NewObject<UCataclysmVitalAttributeSet>(Actor));
			System->AddAttributeSetSubobject(NewObject<UCataclysmCombatAttributeSet>(Actor));
			System->AddAttributeSetSubobject(NewObject<UCataclysmClassResourceAttributeSet>(Actor));
			System->AddAttributeSetSubobject(NewObject<UCataclysmResistanceAttributeSet>(Actor));
			System->InitAbilityActorInfo(Actor, Actor);

			// THE MAXIMUM FIRST, which the pool is held to.
			Set(UCataclysmVitalAttributeSet::GetMaxHealthAttribute(), 100000.0f);
			Set(UCataclysmVitalAttributeSet::GetHealthAttribute(), 100000.0f);
			Set(UCataclysmVitalAttributeSet::GetMaxManaAttribute(), 1000.0f);
			Set(UCataclysmVitalAttributeSet::GetManaAttribute(), 1000.0f);
			Set(UCataclysmCombatAttributeSet::GetAttackDamageAttribute(), 100.0f);
		}

		~FVoidFighter()
		{
			if (IsValid(Actor))
			{
				Actor->Destroy();
			}
		}

		void Set(const FGameplayAttribute& Attribute, float Value) const
		{
			System->SetNumericAttributeBase(Attribute, Value);
		}

		/** Grant `T` reading `Cell` into `Slot` and return its live instance. */
		template <typename T>
		T* Grant(ECataclysmAbilitySlot Slot, const FString& Cell, const FString& Name) const
		{
			const FGameplayAbilitySpecHandle Handle = System->GiveAbilityInSlot(T::StaticClass(), Slot, /*Level=*/1, Actor);
			FGameplayAbilitySpec* Spec = Handle.IsValid() ? System->FindAbilitySpecFromHandle(Handle) : nullptr;
			T* Instance = Spec ? Cast<T>(Spec->GetPrimaryInstance()) : nullptr;
			if (Instance)
			{
				Instance->SkillName = Name;
				Instance->Params = UCataclysmSkillShapes::ParseParams(Cell);
			}
			return Instance;
		}

		bool Use(UGameplayAbility* Ability) const
		{
			return Ability
				&& System->TryActivateAbility(Ability->GetCurrentAbilitySpecHandle(), /*bAllowRemoteActivation=*/false);
		}

		/** Use `Skill` aimed at `Aim`, as a free start aims, since a test has no cursor. `Share` is what its blow deals. */
		bool UseAimedAt(UCataclysmSkillTemplate* Skill, const FVector& Aim, float Share = 1.0f) const
		{
			if (!Skill)
			{
				return false;
			}
			Skill->bFreeRepeat = true;
			Skill->FreeRepeatAim = Aim;
			Skill->FreeRepeatDamageShare = Share;
			return Use(Skill);
		}

		AActor* Actor = nullptr;
		UCataclysmAbilitySystemComponent* System = nullptr;
	};

	/** A creature on the monsters' side that stands still, with health to spare and no defences. */
	struct FVoidCreature
	{
		FVoidCreature(UWorld* World, const FVector& Where, int32 RarityStep = 0)
		{
			Actor = World->SpawnActor<ACataclysmEnemyCharacter>(Where, FRotator::ZeroRotator);
			check(Actor);
			Actor->SetGenericTeamId(UCataclysmTeams::IdFor(ECataclysmTeam::Monsters));
			if (RarityStep > 0)
			{
				Actor->SetRarityStep(RarityStep);
			}
			Actor->SetHealth(100000.0f);
			Actor->SetArmour(0.0f);
			System = Cast<UCataclysmAbilitySystemComponent>(Actor->GetAbilitySystemComponent());
			check(System);
			Set(UCataclysmCombatAttributeSet::GetEvasionAttribute(), 0.0f);
			Set(UCataclysmCombatAttributeSet::GetBlockChanceAttribute(), 0.0f);
			Set(UCataclysmCombatAttributeSet::GetCrowdControlResistanceAttribute(), 0.0f);
			Began = Health();
			// ITS BRAIN TAKEN AWAY, or it would walk and swing while a test runs the clock.
			Actor->DetachFromControllerPendingDestroy();
		}

		~FVoidCreature()
		{
			if (IsValid(Actor))
			{
				Actor->Destroy();
			}
		}

		void Set(const FGameplayAttribute& Attribute, float Value) const
		{
			System->SetNumericAttributeBase(Attribute, Value);
		}

		float Health() const { return System->GetNumericAttribute(UCataclysmVitalAttributeSet::GetHealthAttribute()); }

		/** What it has lost of what it began with, which for a boss is not 100,000: its rarity multiplies its health. */
		float Lost() const { return Began - Health(); }

		/** How far from `Point` it stands, along the floor. */
		float From(const FVector& Point) const
		{
			return static_cast<float>(FVector::Dist2D(Actor->GetActorLocation(), Point));
		}

		bool IsDown() const { return UCataclysmSkillEffects::IsKnockedDown(Actor); }

		/** Its health once it was made. */
		float Began = 0.0f;

		ACataclysmEnemyCharacter* Actor = nullptr;
		UCataclysmAbilitySystemComponent* System = nullptr;
	};

	/** The one ground zone `Owner` has standing, or null when it has none or more than one. */
	ACataclysmGroundZone* VoidOnlyZoneOf(UWorld* World, const AActor* Owner)
	{
		ACataclysmGroundZone* Found = nullptr;
		for (TActorIterator<ACataclysmGroundZone> It(World); It; ++It)
		{
			if (It->GetOwner() == Owner && !It->IsActorBeingDestroyed())
			{
				if (Found)
				{
					return nullptr;
				}
				Found = *It;
			}
		}
		return Found;
	}

	/** How many projectiles stand in `World`. */
	int32 VoidProjectilesIn(UWorld* World)
	{
		int32 Count = 0;
		for (TActorIterator<ACataclysmProjectile> It(World); It; ++It)
		{
			Count += It->IsActorBeingDestroyed() ? 0 : 1;
		}
		return Count;
	}

	/** Run `World`'s clock until `Skill` waits out its cast delay, for at most two seconds, and answer whether it does. */
	bool VoidRunUntilTheDelayBegins(UWorld* World, const UCataclysmProjectileSkill* Skill)
	{
		for (int32 Step = 0; Step < 40 && Skill->IsActive() && !Skill->IsWaitingOutItsCastDelay(); ++Step)
		{
			CataclysmTestWorld::RunClock(World, 0.05f);
		}
		return Skill->IsWaitingOutItsCastDelay();
	}
}

// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmVoidSkillCodeKeysTest,
	"Cataclysm.VoidSkillCode.TheFiveKeysAreReadAndABadValueOrAMissingPartnerIsRefused",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The five cells step 1b writes read with no error and hold each key's figure in the game's units, and a cell with none
 * of them holds each key's nothing. Then every refusal of the parser, each said by its reason. The generator refuses the
 * same cells: `tools/tests/test_void_skill_keys.py`.
 */
bool FCataclysmVoidSkillCodeKeysTest::RunTest(const FString&)
{
	using namespace CataclysmVoidSkillCodeTest;

	const auto Reads = [this](const TCHAR* Cell)
	{
		FString Error;
		const FCataclysmSkillShapeParams Params = UCataclysmSkillShapes::ParseParams(Cell, &Error);
		TestTrue(FString::Printf(TEXT("'%s' reads with no error (%s)"), Cell, *Error), Error.IsEmpty());
		return Params;
	};
	const FCataclysmSkillShapeParams Landing = Reads(NoWayOutCell);
	TestTrue(TEXT("No Way Out pulls to where it lands"), Landing.bPullsToLandingPoint);
	TestFalse(TEXT("and not before it lands"), Landing.bPullsAtDelayStart);
	const FCataclysmSkillShapeParams Moon = Reads(FallenMoonCell);
	TestTrue(TEXT("Fallen Moon pulls to where it lands"), Moon.bPullsToLandingPoint);
	TestTrue(TEXT("as its delay begins"), Moon.bPullsAtDelayStart);
	TestEqual(TEXT("Weight draws neighbours within 4 m"), Reads(WeightCell).PullsNeighboursWithinCm, 400.0f, 0.01f);
	TestEqual(TEXT("Fault strikes again after 1 s"), Reads(FaultCell).StrikesAgainAfterSeconds, 1.0f, 0.001f);
	TestEqual(TEXT("Gravity Well draws at 1.2 m a second"), Reads(GravityWellCell).GroundPullCmPerSecond, 120.0f, 0.01f);

	const FCataclysmSkillShapeParams Plain = Reads(TEXT("Range=8; Radius=6; Speed=0"));
	TestFalse(TEXT("control: a cell with no key pulls to no landing"), Plain.bPullsToLandingPoint);
	TestFalse(TEXT("control: nor at a delay's start"), Plain.bPullsAtDelayStart);
	TestEqual(TEXT("control: draws no neighbour"), Plain.PullsNeighboursWithinCm, 0.0f);
	TestEqual(TEXT("control: strikes once"), Plain.StrikesAgainAfterSeconds, 0.0f);
	TestEqual(TEXT("control: and its ground draws nobody"), Plain.GroundPullCmPerSecond, 0.0f);

	struct FRefusal
	{
		const TCHAR* Cell;
		const TCHAR* Says;
	};
	const FRefusal Refused[] = {
		{TEXT("Range=14; Radius=10; Speed=0; ForcedMovement=Pull; PullsToLandingPoint=2"),
		 TEXT("PullsToLandingPoint=2 must be 1")},
		{TEXT("Range=14; Radius=10; Speed=0; ForcedMovement=Knockdown; PullsToLandingPoint=1"),
		 TEXT("PullsToLandingPoint needs a ForcedMovement naming Pull")},
		{TEXT("Range=14; Radius=1; Speed=1800; ForcedMovement=Pull; PullsToLandingPoint=1"),
		 TEXT("PullsToLandingPoint needs an area placed at the aim")},
		{TEXT("Range=14; Radius=10; Speed=0; ForcedMovement=Pull; PullsToLandingPoint=1; PullsAtDelayStart=1"),
		 TEXT("PullsAtDelayStart needs PullsToLandingPoint=1 and a CastDelay above nought")},
		{TEXT("Duration=8; EveryBlow=1; ForcedMovement=Pull; PullsNeighboursWithin=0"),
		 TEXT("PullsNeighboursWithin=0 must be above nought")},
		{TEXT("Duration=8; ForcedMovement=Pull; PullsNeighboursWithin=4"),
		 TEXT("PullsNeighboursWithin needs a ForcedMovement naming Pull, and EveryBlow=1")},
		{TEXT("Radius=4; StrikesAgainAfter=0"), TEXT("StrikesAgainAfter=0 must be above nought")},
		{TEXT("Radius=4; Duration=3; Interval=0.5; StrikesAgainAfter=1"), TEXT("StrikesAgainAfter repeats one blow")},
		{TEXT("Radius=5; GroundRadius=5; GroundDuration=6; GroundPercent=16.7; GroundPullSpeed=0"),
		 TEXT("GroundPullSpeed=0 must be above nought")},
		{TEXT("Radius=5; GroundPullSpeed=1.2"), TEXT("GroundPullSpeed needs a GroundRadius")},
	};
	for (const FRefusal& Each : Refused)
	{
		FString Error;
		UCataclysmSkillShapes::ParseParams(Each.Cell, &Error);
		TestTrue(FString::Printf(TEXT("'%s' is refused with '%s' (said '%s')"), Each.Cell, Each.Says, *Error),
				 Error.Contains(Each.Says));
	}
	return true;
}

// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmVoidSkillCodeLandingPullTest,
	"Cataclysm.VoidSkillCode.APullAimedAtTheLandingHeapsEnemiesThereAndABossIsPulledAndNotKnockedDown",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * No Way Out: everybody within 10 m of the point it lands on is dragged to that point, struck and knocked down. A fighter
 * uses its cell aimed 12 m east. A creature 9 m beyond the point and one 8 m to its north, a boss 7 m short of it: each
 * ends at the point. The two are knocked down and the boss is not, which is the rule for every knockdown. A creature 12 m
 * beyond the point stays (it is outside the 10 m).
 *
 * THE CONTROL OF THE KEY, 80 m away: the same cell without it drags its creature to the fighter who cast it.
 */
bool FCataclysmVoidSkillCodeLandingPullTest::RunTest(const FString&)
{
	using namespace CataclysmVoidSkillCodeTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	const FVector Point(12.0f * VoidMetre, 0.0f, 0.0f);
	const FVector Elsewhere(0.0f, 80.0f * VoidMetre, 0.0f);
	FVoidFighter Caster(World, FVector::ZeroVector);
	FVoidCreature Beyond(World, Point + FVector(9.0f * VoidMetre, 0.0f, 0.0f));
	FVoidCreature North(World, Point + FVector(0.0f, 8.0f * VoidMetre, 0.0f));
	FVoidCreature Boss(World, Point - FVector(7.0f * VoidMetre, 0.0f, 0.0f), ACataclysmEnemyCharacter::FirstBossRarityStep);
	FVoidCreature Outside(World, Point + FVector(12.0f * VoidMetre, 0.0f, 0.0f));
	FVoidFighter Other(World, Elsewhere);
	FVoidCreature Hauled(World, Elsewhere + Point + FVector(5.0f * VoidMetre, 0.0f, 0.0f));

	UCataclysmProjectileSkill* Skill =
		Caster.Grant<UCataclysmProjectileSkill>(ECataclysmAbilitySlot::Ultimate, NoWayOutCell, TEXT("No Way Out"));
	UCataclysmProjectileSkill* Unaimed = Other.Grant<UCataclysmProjectileSkill>(
		ECataclysmAbilitySlot::Ultimate,
		TEXT("Range=14; Radius=10; Speed=0; Pierce=0; ForcedMovement=Pull, Knockdown; ForcedMovementDuration=2"),
		TEXT("A pull with no place"));
	if (!TestTrue(TEXT("set-up: both skills granted"), Skill && Unaimed)
		|| !TestTrue(TEXT("set-up: the boss is a boss"), Boss.Actor->IsBoss()))
	{
		return false;
	}

	TestTrue(TEXT("it is used"), Caster.UseAimedAt(Skill, Point));
	TestTrue(FString::Printf(TEXT("the creature 9 m beyond is dragged to the point (%.0f cm from it)"), Beyond.From(Point)),
			 Beyond.From(Point) < VoidHeapedCm);
	TestTrue(FString::Printf(TEXT("and the one 8 m north (%.0f cm)"), North.From(Point)), North.From(Point) < VoidHeapedCm);
	TestTrue(FString::Printf(TEXT("and the boss 7 m short of it (%.0f cm)"), Boss.From(Point)),
			 Boss.From(Point) < VoidHeapedCm);
	TestTrue(TEXT("each is struck"), Beyond.Lost() > 0.0f && North.Lost() > 0.0f && Boss.Lost() > 0.0f);
	TestTrue(TEXT("the two creatures are knocked down"), Beyond.IsDown() && North.IsDown());
	TestFalse(TEXT("and the boss is not"), Boss.IsDown());
	TestEqual(TEXT("control: the creature 12 m from the point is not moved"), Outside.From(Point), 12.0f * VoidMetre, 1.0f);
	TestEqual(TEXT("control: nor struck"), Outside.Lost(), 0.0f, 0.01f);

	TestTrue(TEXT("control of the key: the same cell without it is used"), Other.UseAimedAt(Unaimed, Elsewhere + Point));
	TestTrue(FString::Printf(TEXT("control of the key: it drags its creature to the caster (%.0f cm from them)"),
							 Hauled.From(Elsewhere)),
			 Hauled.From(Elsewhere) < VoidHeapedCm);
	return true;
}

// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmVoidSkillCodeEarlyPullTest,
	"Cataclysm.VoidSkillCode.AMoonPullsAsItsDelayBeginsAndItsLandingStrikesAndKnocksDownAndPullsNobodyAgain",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Fallen Moon: the enemies within 6 m of the marked point are dragged to it as the 1.5 seconds begin, and the moon then
 * strikes and knocks down everybody there. A fighter uses its cell aimed 7 m east. As the delay begins the creature 5 m
 * beyond the point and the boss 5 m to its north stand at the point, neither hurt nor knocked down; no moon falls yet. A
 * creature is then set down 4 m from the point, as one that walked in. A second into the delay the moon is falling. When
 * the delay ends all three are struck, the two creatures are knocked down and the boss is not, THE ONE THAT WALKED IN IS
 * STILL 4 M AWAY. The ball seen falling, flown to its end, strikes nobody: the landing is the only blow.
 *
 * THE CONTROL OF THE KEY, 80 m away: the same cell without it moves nobody until the landing, and then does.
 */
bool FCataclysmVoidSkillCodeEarlyPullTest::RunTest(const FString&)
{
	using namespace CataclysmVoidSkillCodeTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	const FVector Point(7.0f * VoidMetre, 0.0f, 0.0f);
	const FVector Elsewhere(0.0f, 80.0f * VoidMetre, 0.0f);
	FVoidFighter Caster(World, FVector::ZeroVector);
	FVoidCreature Beyond(World, Point + FVector(5.0f * VoidMetre, 0.0f, 0.0f));
	FVoidCreature Boss(World, Point + FVector(0.0f, 5.0f * VoidMetre, 0.0f), ACataclysmEnemyCharacter::FirstBossRarityStep);
	FVoidCreature WalksIn(World, Point + FVector(0.0f, -30.0f * VoidMetre, 0.0f));
	FVoidFighter Other(World, Elsewhere);
	FVoidCreature PulledLate(World, Elsewhere + Point + FVector(5.0f * VoidMetre, 0.0f, 0.0f));

	UCataclysmProjectileSkill* Moon =
		Caster.Grant<UCataclysmProjectileSkill>(ECataclysmAbilitySlot::Ultimate, FallenMoonCell, TEXT("Fallen Moon"));
	UCataclysmProjectileSkill* Late = Other.Grant<UCataclysmProjectileSkill>(
		ECataclysmAbilitySlot::Ultimate,
		TEXT("Range=8; Radius=6; Speed=0; CastDelay=1.5; ForcedMovement=Pull, Knockdown; ForcedMovementDuration=2; "
			 "PullsToLandingPoint=1"),
		TEXT("A moon that pulls as it lands"));
	if (!TestTrue(TEXT("set-up: both skills granted"), Moon && Late))
	{
		return false;
	}

	TestTrue(TEXT("it is used"), Caster.UseAimedAt(Moon, Point));
	if (!TestTrue(TEXT("its delay begins"), VoidRunUntilTheDelayBegins(World, Moon)))
	{
		return false;
	}
	TestEqual(TEXT("two enemies are pulled as the delay begins"), Moon->PulledAtDelayStart, 2);
	TestTrue(FString::Printf(TEXT("the creature stands at the point (%.0f cm)"), Beyond.From(Point)),
			 Beyond.From(Point) < VoidHeapedCm);
	TestTrue(FString::Printf(TEXT("and so does the boss (%.0f cm)"), Boss.From(Point)), Boss.From(Point) < VoidHeapedCm);
	TestEqual(TEXT("the pull hurts nobody"), Beyond.Lost() + Boss.Lost(), 0.0f, 0.01f);
	TestFalse(TEXT("and knocks nobody down"), Beyond.IsDown() || Boss.IsDown());
	TestEqual(TEXT("no moon falls yet"), VoidProjectilesIn(World), 0);

	const FVector WalkedInTo = Point + FVector(0.0f, -4.0f * VoidMetre, 0.0f);
	WalksIn.Actor->SetActorLocation(WalkedInTo);
	CataclysmTestWorld::RunClock(World, 1.0f);
	TestEqual(TEXT("a second in, the moon is falling"), VoidProjectilesIn(World), 1);
	TestEqual(TEXT("and nobody is hurt yet"), Beyond.Lost() + Boss.Lost() + WalksIn.Lost(), 0.0f, 0.01f);
	for (int32 Step = 0; Step < 14 && Moon->IsActive(); ++Step)
	{
		CataclysmTestWorld::RunClock(World, 0.05f);
	}
	TestFalse(TEXT("the moon has landed"), Moon->IsActive());
	TestTrue(TEXT("all three are struck"), Beyond.Lost() > 0.0f && Boss.Lost() > 0.0f && WalksIn.Lost() > 0.0f);
	TestTrue(TEXT("the two creatures are knocked down"), Beyond.IsDown() && WalksIn.IsDown());
	TestFalse(TEXT("and the boss is not"), Boss.IsDown());
	TestTrue(FString::Printf(TEXT("the one that walked in is not pulled by the landing (moved %.0f cm)"),
							 WalksIn.From(WalkedInTo)),
			 WalksIn.From(WalkedInTo) < 5.0f);
	const float AfterTheLanding = Beyond.Lost() + Boss.Lost() + WalksIn.Lost();
	for (TActorIterator<ACataclysmProjectile> It(World); It; ++It)
	{
		for (int32 Frame = 0; Frame < 120 && !It->bFinished; ++Frame)
		{
			It->Step(1.0f / 60.0f);
		}
	}
	TestEqual(TEXT("and the ball seen falling strikes nobody"), Beyond.Lost() + Boss.Lost() + WalksIn.Lost(),
			  AfterTheLanding, 0.01f);

	TestTrue(TEXT("control of the key: the other is used"), Other.UseAimedAt(Late, Elsewhere + Point));
	if (!TestTrue(TEXT("control of the key: its delay begins"), VoidRunUntilTheDelayBegins(World, Late)))
	{
		return false;
	}
	TestEqual(TEXT("control of the key: nobody is moved as it begins"), PulledLate.From(Elsewhere + Point),
			  5.0f * VoidMetre, 1.0f);
	CataclysmTestWorld::RunClock(World, 1.7f);
	TestTrue(FString::Printf(TEXT("control of the key: the landing pulls (%.0f cm from the point)"),
							 PulledLate.From(Elsewhere + Point)),
			 PulledLate.From(Elsewhere + Point) < VoidHeapedCm);
	return true;
}

// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmVoidSkillCodeNeighboursTest,
	"Cataclysm.VoidSkillCode.EachBlowDrawsTheEnemiesNearTheOneStruckTwoMetresTowardItAndLeavesTheStruckOneWhereItIs",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Weight: while it runs each blow drags the enemies within 4 m of the one struck 2 m toward it. A swing that reaches one
 * enemy strikes the creature 2.5 m east of a fighter; one stands 3.9 m to its north and one 5.5 m to its south. THE
 * CONTROL first: before the buff the swing moves nobody. With it, the northern one is drawn 2 m, and the struck one and
 * the southern one stay. Set back where it began and struck beside again at once, the northern one is drawn 1 m, by the
 * rule that halves each shove inside 5 seconds.
 *
 * AND A BLOW THAT KILLS DRAWS THEM TOO, to where the body fell: 80 m away, the same with a creature on its last health.
 */
bool FCataclysmVoidSkillCodeNeighboursTest::RunTest(const FString&)
{
	using namespace CataclysmVoidSkillCodeTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	const TCHAR* const SwingCell = TEXT("Radius=2.6; Angle=360; MaxTargets=1");
	const FVector StruckAt(2.5f * VoidMetre, 0.0f, 0.0f);
	const FVector ToTheNorth(0.0f, 3.9f * VoidMetre, 0.0f);
	const FVector Elsewhere(0.0f, 80.0f * VoidMetre, 0.0f);

	FVoidFighter Holder(World, FVector::ZeroVector);
	FVoidCreature Struck(World, StruckAt);
	FVoidCreature Near(World, StruckAt + ToTheNorth);
	FVoidCreature Far(World, StruckAt - FVector(0.0f, 5.5f * VoidMetre, 0.0f));
	UCataclysmStrikeSkill* Swing =
		Holder.Grant<UCataclysmStrikeSkill>(ECataclysmAbilitySlot::Heavy, SwingCell, TEXT("A hammer's swing"));
	UCataclysmSelfBuffSkill* Weight =
		Holder.Grant<UCataclysmSelfBuffSkill>(ECataclysmAbilitySlot::Support, WeightCell, TEXT("Weight"));
	if (!TestTrue(TEXT("set-up: the swing and the buff are granted"), Swing && Weight))
	{
		return false;
	}

	Swing->SwingOnce();
	TestTrue(TEXT("control: the swing strikes the creature in front"), Struck.Lost() > 0.0f);
	TestEqual(TEXT("control: and not its neighbour"), Near.Lost(), 0.0f, 0.01f);
	TestEqual(TEXT("control: before the buff it draws nobody"), Near.From(StruckAt), 3.9f * VoidMetre, 1.0f);

	if (!TestTrue(TEXT("the buff is taken"), Holder.Use(Weight)))
	{
		return false;
	}
	Swing->SwingOnce();
	TestEqual(TEXT("the neighbour 3.9 m away is drawn 2 m nearer"), Near.From(StruckAt), 1.9f * VoidMetre, 5.0f);
	TestTrue(FString::Printf(TEXT("the creature struck stays where it was (moved %.0f cm)"), Struck.From(StruckAt)),
			 Struck.From(StruckAt) < 5.0f);
	TestEqual(TEXT("and the one 5.5 m away stays"), Far.From(StruckAt), 5.5f * VoidMetre, 5.0f);
	TestEqual(TEXT("one neighbour drawn"), Weight->NeighboursPulled, 1);
	// SET BACK FIRST: a metre from where the first blow left it, the two bodies would touch and stop it short.
	Near.Actor->SetActorLocation(StruckAt + ToTheNorth);
	Swing->SwingOnce();
	TestEqual(TEXT("a second blow at once draws it half as far"), Near.From(StruckAt), 2.9f * VoidMetre, 5.0f);

	FVoidFighter Killer(World, Elsewhere);
	FVoidCreature Dying(World, Elsewhere + StruckAt);
	FVoidCreature Mourner(World, Elsewhere + StruckAt + ToTheNorth);
	UCataclysmStrikeSkill* KillingSwing =
		Killer.Grant<UCataclysmStrikeSkill>(ECataclysmAbilitySlot::Heavy, SwingCell, TEXT("A killing swing"));
	UCataclysmSelfBuffSkill* KillersWeight =
		Killer.Grant<UCataclysmSelfBuffSkill>(ECataclysmAbilitySlot::Support, WeightCell, TEXT("Weight"));
	if (!TestTrue(TEXT("set-up: the killer's swing and buff"), KillingSwing && KillersWeight && Killer.Use(KillersWeight)))
	{
		return false;
	}
	Dying.Set(UCataclysmVitalAttributeSet::GetHealthAttribute(), 1.0f);
	KillingSwing->SwingOnce();
	TestTrue(TEXT("the blow kills"), Dying.Health() <= 0.0f || UCataclysmSkillEffects::IsDead(Dying.Actor));
	TestEqual(TEXT("and draws the dead creature's neighbour 2 m all the same"), Mourner.From(Elsewhere + StruckAt),
			  1.9f * VoidMetre, 5.0f);
	return true;
}

// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmVoidSkillCodeSecondBlowTest,
	"Cataclysm.VoidSkillCode.AFaultStrikesTheSamePlaceAgainOneSecondLaterForTheSameDamageHoweverFarTheStrikerWent",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Fault: the swing strikes everything within 4 m and the same blow lands there again a second later. A fighter swings
 * with one creature 3 m east; the creature is struck. The fighter then goes 30 m west, where another creature stands
 * beside them. Nine tenths of a second on nothing more has happened. Just past the second the first creature has lost
 * exactly twice what the first blow took, and the one beside the fighter nothing: the second blow is where the first was.
 * Three seconds later there has been no third.
 *
 * AND THE SECOND BLOW IS DEALT AT THE FIRST'S FIGURES: 80 m away a swing made at half its damage deals half of the other's
 * first blow, twice.
 */
bool FCataclysmVoidSkillCodeSecondBlowTest::RunTest(const FString&)
{
	using namespace CataclysmVoidSkillCodeTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	const FVector InReach(3.0f * VoidMetre, 0.0f, 0.0f);
	const FVector Away(-30.0f * VoidMetre, 0.0f, 0.0f);
	const FVector Elsewhere(0.0f, 80.0f * VoidMetre, 0.0f);
	FVoidFighter Striker(World, FVector::ZeroVector);
	FVoidCreature Struck(World, InReach);
	FVoidCreature BesideThemLater(World, Away + InReach);
	FVoidFighter Halved(World, Elsewhere);
	FVoidCreature HalfStruck(World, Elsewhere + InReach);
	UCataclysmStrikeSkill* Fault =
		Striker.Grant<UCataclysmStrikeSkill>(ECataclysmAbilitySlot::Heavy, FaultCell, TEXT("Fault"));
	UCataclysmStrikeSkill* HalfFault =
		Halved.Grant<UCataclysmStrikeSkill>(ECataclysmAbilitySlot::Heavy, FaultCell, TEXT("Fault"));
	if (!TestTrue(TEXT("set-up: both swings granted"), Fault && HalfFault))
	{
		return false;
	}
	Fault->DamagePercentOverride = 135.0f;
	HalfFault->DamagePercentOverride = 135.0f;

	TestTrue(TEXT("it is used"), Striker.UseAimedAt(Fault, InReach));
	TestTrue(TEXT("and one at half its damage"), Halved.UseAimedAt(HalfFault, Elsewhere + InReach, /*Share=*/0.5f));
	const float First = Struck.Lost();
	const float HalfFirst = HalfStruck.Lost();
	TestTrue(FString::Printf(TEXT("the first blow strikes at once (%.2f)"), First), First > 0.0f);
	TestEqual(TEXT("the halved one strikes for half"), HalfFirst, First * 0.5f, 0.05f);

	Striker.Actor->SetActorLocation(Away);
	CataclysmTestWorld::RunClock(World, 0.9f);
	TestEqual(TEXT("nothing more nine tenths of a second on"), Struck.Lost(), First, 0.01f);
	CataclysmTestWorld::RunClock(World, 0.2f);
	TestEqual(TEXT("the second blow lands where the first did, for the same damage"), Struck.Lost(), First * 2.0f, 0.05f);
	TestEqual(TEXT("and not beside the striker, 30 m away"), BesideThemLater.Lost(), 0.0f, 0.01f);
	TestEqual(TEXT("the halved one's second blow is halved too"), HalfStruck.Lost(), First, 0.05f);
	CataclysmTestWorld::RunClock(World, 3.0f);
	TestEqual(TEXT("and there is no third"), Struck.Lost(), First * 2.0f, 0.05f);
	return true;
}

// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmVoidSkillCodeDeadStrikerTest,
	"Cataclysm.VoidSkillCode.AFaultsSecondBlowDoesNotLandForAStrikerWhoDied",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Two fighters 80 m apart each use Fault on a creature 3 m away, and each first blow lands. One dies before the second is
 * up: theirs does not land. THE CONTROL is the one who lived, whose second blow does.
 */
bool FCataclysmVoidSkillCodeDeadStrikerTest::RunTest(const FString&)
{
	using namespace CataclysmVoidSkillCodeTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	const FVector InReach(3.0f * VoidMetre, 0.0f, 0.0f);
	const FVector Elsewhere(0.0f, 80.0f * VoidMetre, 0.0f);
	FVoidFighter Dies(World, FVector::ZeroVector);
	FVoidCreature StruckOnce(World, InReach);
	FVoidFighter Lives(World, Elsewhere);
	FVoidCreature StruckTwice(World, Elsewhere + InReach);
	UCataclysmStrikeSkill* Theirs =
		Dies.Grant<UCataclysmStrikeSkill>(ECataclysmAbilitySlot::Heavy, FaultCell, TEXT("Fault"));
	UCataclysmStrikeSkill* Control =
		Lives.Grant<UCataclysmStrikeSkill>(ECataclysmAbilitySlot::Heavy, FaultCell, TEXT("Fault"));
	if (!TestTrue(TEXT("set-up: both swings granted"), Theirs && Control))
	{
		return false;
	}

	TestTrue(TEXT("both are used"),
			 Dies.UseAimedAt(Theirs, InReach) && Lives.UseAimedAt(Control, Elsewhere + InReach));
	const float First = StruckOnce.Lost();
	TestTrue(TEXT("the first blow lands"), First > 0.0f);
	CataclysmTestWorld::RunClock(World, 0.5f);
	TestTrue(TEXT("one striker dies"), UCataclysmSkillEffects::MarkDead(Dies.Actor));
	CataclysmTestWorld::RunClock(World, 1.0f);
	TestEqual(TEXT("their second blow does not land"), StruckOnce.Lost(), First, 0.01f);
	TestEqual(TEXT("control: the other's does"), StruckTwice.Lost(), First * 2.0f, 0.05f);
	return true;
}

// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmVoidSkillCodeWellTest,
	"Cataclysm.VoidSkillCode.AWellDrawsEnemiesAndBossesToItsCentreAtAMetreAndAFifthASecondNeverHalvedAndNeverPastIt",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Gravity Well: ground 5 m in radius at the aim that slows whoever stands in it and draws them to its centre at 1.2 m a
 * second. A fighter uses its cell aimed 8 m east. The ground needs every frame, where a plain patch does not. A creature 4
 * m beyond the centre and a boss 4 m to its north are each drawn 1.2 m in the first second and 1.2 m in the next: THE RULE
 * THAT HALVES A SHOVE DOES NOT APPLY, the owner's ruling. A creature 7 m from the centre is outside and stays. A shove of
 * 1 m then moves the creature the whole metre: the well took no share of that rule. Left in it for three seconds more, the
 * creature ends at the centre and not past it. A sweep slows it.
 */
bool FCataclysmVoidSkillCodeWellTest::RunTest(const FString&)
{
	using namespace CataclysmVoidSkillCodeTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	const FVector Middle(8.0f * VoidMetre, 0.0f, 0.0f);
	FVoidFighter Caster(World, FVector::ZeroVector);
	FVoidCreature Drawn(World, Middle + FVector(4.0f * VoidMetre, 0.0f, 0.0f));
	FVoidCreature Boss(World, Middle + FVector(0.0f, 4.0f * VoidMetre, 0.0f), ACataclysmEnemyCharacter::FirstBossRarityStep);
	FVoidCreature Outside(World, Middle - FVector(0.0f, 7.0f * VoidMetre, 0.0f));
	UCataclysmProjectileSkill* Skill =
		Caster.Grant<UCataclysmProjectileSkill>(ECataclysmAbilitySlot::Support, GravityWellCell, TEXT("Gravity Well"));
	if (!TestNotNull(TEXT("set-up: the skill is granted"), Skill)
		|| !TestTrue(TEXT("it is used"), Caster.UseAimedAt(Skill, Middle)))
	{
		return false;
	}
	ACataclysmGroundZone* Well = VoidOnlyZoneOf(World, Caster.Actor);
	if (!TestNotNull(TEXT("one patch of ground stands"), Well))
	{
		return false;
	}
	TestTrue(TEXT("at the aim"), FVector::Dist2D(Well->GetActorLocation(), Middle) < 1.0f);
	TestEqual(TEXT("drawing at 1.2 m a second"), Well->PullsEnemiesCmPerSecond(), 120.0f, 0.01f);
	TestTrue(TEXT("every frame"), Well->IsActorTickEnabled());

	TestEqual(TEXT("two enemies are drawn in the first second"), Well->PullStep(1.0f), 2);
	TestEqual(TEXT("the creature is 1.2 m nearer"), Drawn.From(Middle), 2.8f * VoidMetre, 2.0f);
	TestEqual(TEXT("and so is the boss"), Boss.From(Middle), 2.8f * VoidMetre, 2.0f);
	Well->PullStep(1.0f);
	TestEqual(TEXT("and 1.2 m nearer again in the next second"), Drawn.From(Middle), 1.6f * VoidMetre, 2.0f);
	TestEqual(TEXT("the boss too"), Boss.From(Middle), 1.6f * VoidMetre, 2.0f);
	TestEqual(TEXT("control: the creature 7 m away stays"), Outside.From(Middle), 7.0f * VoidMetre, 1.0f);

	const FVector Before = Drawn.Actor->GetActorLocation();
	UCataclysmSkillEffects::ApplyPullFrom(Caster.Actor, Drawn.Actor, Before + FVector(10.0f * VoidMetre, 0.0f, 0.0f),
										  1.0f * VoidMetre);
	TestEqual(TEXT("a shove after the draws goes its full metre"), Drawn.From(Before), 1.0f * VoidMetre, 2.0f);

	// THE BOSS OUT OF THE WAY, so the creature has the centre to itself.
	Boss.Actor->SetActorLocation(Middle + FVector(0.0f, 40.0f * VoidMetre, 0.0f));
	for (int32 Second = 0; Second < 3; ++Second)
	{
		Well->PullStep(1.0f);
	}
	TestTrue(FString::Printf(TEXT("three seconds more bring it to the centre and not past (%.1f cm from it)"),
							 Drawn.From(Middle)),
			 Drawn.From(Middle) <= 1.0f);
	TestEqual(TEXT("where there is nothing left to draw"), Well->PullStep(1.0f), 0);

	Well->Sweep();
	const FGameplayTag Cripple = UCataclysmSkillShapes::StatusTagFor(TEXT("Cripple"));
	TestTrue(TEXT("a sweep slows it"), Cripple.IsValid() && Drawn.System->HasMatchingGameplayTag(Cripple));

	ACataclysmGroundZone* Plain = ACataclysmGroundZone::Spawn(
		Caster.Actor, Middle - FVector(0.0f, 7.0f * VoidMetre, 0.0f), 200.0f, 6.0f, 1.0f, NAME_None);
	if (TestNotNull(TEXT("control: a plain patch"), Plain))
	{
		TestFalse(TEXT("control: does not need every frame"), Plain->IsActorTickEnabled());
		TestEqual(TEXT("control: and draws nobody"), Plain->PullStep(1.0f), 0);
	}
	return true;
}

// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmVoidSkillCodeWellRefusalsTest,
	"Cataclysm.VoidSkillCode.AWellMovesNobodyImmuneToBeingMovedDrawsAResistingEnemySlowerAndOnlyTheNearestOfTwoDraws",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * What still stops the draw. Two wells 6 m apart, each 5 m in radius, laid by one fighter. A creature 2 m from the first
 * and 4 m from the second stands in both: the first draws it 1.2 m in a second and the second does not. When the first has
 * gone the second draws it. A creature with half crowd control resistance is drawn 0.6 m a second. A fighter whose running
 * skill makes them immune to displacement is not moved, and is once it has ended.
 */
bool FCataclysmVoidSkillCodeWellRefusalsTest::RunTest(const FString&)
{
	using namespace CataclysmVoidSkillCodeTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	const FVector FirstAt = FVector::ZeroVector;
	const FVector SecondAt(6.0f * VoidMetre, 0.0f, 0.0f);
	FVoidFighter Caster(World, FVector(0.0f, -30.0f * VoidMetre, 0.0f));
	FVoidCreature InBoth(World, FVector(2.0f * VoidMetre, 0.0f, 0.0f));
	const auto LayAWell = [World, &Caster](const FVector& Where)
	{
		ACataclysmGroundZone* Zone =
			ACataclysmGroundZone::Spawn(Caster.Actor, Where, 5.0f * VoidMetre, 60.0f, 1.0f, NAME_None);
		if (Zone)
		{
			Zone->PullEnemiesAt(120.0f);
		}
		return Zone;
	};
	ACataclysmGroundZone* First = LayAWell(FirstAt);
	ACataclysmGroundZone* Second = LayAWell(SecondAt);
	if (!TestTrue(TEXT("set-up: two wells"), First && Second))
	{
		return false;
	}
	TestTrue(TEXT("set-up: the creature stands in both"),
			 First->Covers(InBoth.Actor->GetActorLocation()) && Second->Covers(InBoth.Actor->GetActorLocation()));
	TestEqual(TEXT("the farther well does not draw it"), Second->PullStep(1.0f), 0);
	TestEqual(TEXT("so it has not moved"), InBoth.From(FirstAt), 2.0f * VoidMetre, 1.0f);
	TestEqual(TEXT("the nearer one does"), First->PullStep(1.0f), 1);
	TestEqual(TEXT("by 1.2 m"), InBoth.From(FirstAt), 0.8f * VoidMetre, 2.0f);
	InBoth.Actor->SetActorLocation(FVector(2.0f * VoidMetre, 0.0f, 0.0f));
	First->Destroy();
	TestEqual(TEXT("with the nearer one gone the other draws it"), Second->PullStep(1.0f), 1);
	TestEqual(TEXT("by 1.2 m"), InBoth.From(SecondAt), 2.8f * VoidMetre, 2.0f);
	InBoth.Actor->SetActorLocation(FVector(0.0f, 60.0f * VoidMetre, 0.0f));

	FVoidCreature Resists(World, SecondAt + FVector(0.0f, 4.0f * VoidMetre, 0.0f));
	Resists.Set(UCataclysmCombatAttributeSet::GetCrowdControlResistanceAttribute(), 50.0f);
	Second->PullStep(1.0f);
	TestEqual(TEXT("half crowd control resistance halves the draw"), Resists.From(SecondAt), 3.4f * VoidMetre, 2.0f);
	Resists.Actor->SetActorLocation(FVector(0.0f, 60.0f * VoidMetre, 0.0f));

	FVoidFighter Unmoved(World, SecondAt - FVector(0.0f, 4.0f * VoidMetre, 0.0f));
	UCataclysmSelfBuffSkill* Stands = Unmoved.Grant<UCataclysmSelfBuffSkill>(
		ECataclysmAbilitySlot::Support, TEXT("Duration=8; Immune=Displacement"), TEXT("A stand"));
	if (!TestTrue(TEXT("set-up: a fighter immune to displacement"), Stands && Unmoved.Use(Stands)
				  && UCataclysmSkillTemplate::IsImmuneTo(Unmoved.Actor, TEXT("Displacement"))))
	{
		return false;
	}
	TestEqual(TEXT("one immune to displacement is not drawn"), Second->PullStep(1.0f), 0);
	TestEqual(TEXT("and has not moved"), static_cast<float>(FVector::Dist2D(Unmoved.Actor->GetActorLocation(), SecondAt)),
			  4.0f * VoidMetre, 1.0f);
	CataclysmTestWorld::RunClock(World, 8.2f);
	TestFalse(TEXT("control: the immunity has run out"),
			  UCataclysmSkillTemplate::IsImmuneTo(Unmoved.Actor, TEXT("Displacement")));
	TestEqual(TEXT("control: and now it is drawn"), Second->PullStep(1.0f), 1);
	return true;
}

// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmVoidSkillCodeLandingDrawnTest,
	"Cataclysm.VoidSkillCode.AnAreaPlacedAtTheAimIsDrawnOnceWhereItLandsEvenWithNobodyInItAndABeamIsNot",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * A test cannot see an effect, so `UCataclysmStrikeEffect::TimesAsked` is what it reads: how many times one was asked for.
 * An area placed at the aim asks once as it lands, with nobody in it. THE CONTROLS: a beam (no speed and a pierce, which
 * strikes along a line) and a shot that flies ask for none.
 */
bool FCataclysmVoidSkillCodeLandingDrawnTest::RunTest(const FString&)
{
	using namespace CataclysmVoidSkillCodeTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	FVoidFighter Caster(World, FVector::ZeroVector);
	const auto AsksWhenUsed = [this, &Caster](ECataclysmAbilitySlot Slot, const TCHAR* Cell, const TCHAR* What)
	{
		UCataclysmProjectileSkill* Skill = Caster.Grant<UCataclysmProjectileSkill>(Slot, Cell, What);
		const int32 Before = UCataclysmStrikeEffect::TimesAsked;
		TestTrue(FString::Printf(TEXT("%s is used"), What),
				 Caster.UseAimedAt(Skill, FVector(8.0f * VoidMetre, 0.0f, 0.0f)));
		return UCataclysmStrikeEffect::TimesAsked - Before;
	};
	TestEqual(TEXT("an area placed at the aim is drawn once"),
			  AsksWhenUsed(ECataclysmAbilitySlot::Heavy, TEXT("Range=14; Radius=2.5; Speed=0; Pierce=0"), TEXT("An area")),
			  1);
	TestEqual(TEXT("control: a beam is not"),
			  AsksWhenUsed(ECataclysmAbilitySlot::Ultimate, TEXT("Range=14; Radius=1; Speed=0; Pierce=5"), TEXT("A beam")),
			  0);
	TestEqual(TEXT("control: nor a shot as it is fired"),
			  AsksWhenUsed(ECataclysmAbilitySlot::Support, TEXT("Range=14; Radius=1; Speed=1800"), TEXT("A shot")), 0);
	return true;
}

// ---------------------------------------------------------------------------
// THE ROWS THEMSELVES (2026-12-21, step 1b). The tests from here on grant the rows of the game's own table, so they
// need `DT_WeaponSkills` rebuilt from `game/Data/WeaponSkills.csv`. The five skills that needed code are tested above
// with the same cells; these are the table and the five that needed none.
// ---------------------------------------------------------------------------

namespace CataclysmVoidSkillCodeTest
{
	/** The row `RowName` of the game's own table, granted to `Who` in the slot it is written for, or null. */
	template <typename T>
	T* GrantVoidRow(const FVoidFighter& Who, const TCHAR* RowName)
	{
		FCataclysmWeaponSkill Row;
		if (!UCataclysmWeaponSkills::SkillOfRow(UCataclysmWeaponSkills::LoadGeneratedTable(), FName(RowName), Row))
		{
			return nullptr;
		}
		T* Skill = Who.Grant<T>(UCataclysmWeaponSkills::DesignedSlotOf(Row), FString(), Row.Name);
		if (Skill)
		{
			UCataclysmWeaponSkills::StampOnto(*Skill, Row);
		}
		return Skill;
	}

	/** Fly every projectile in `World` to its end, at 60 steps a second. */
	void VoidFlyEveryShot(UWorld* World)
	{
		TArray<ACataclysmProjectile*> InTheAir;
		for (TActorIterator<ACataclysmProjectile> It(World); It; ++It)
		{
			if (!It->IsActorBeingDestroyed())
			{
				InTheAir.Add(*It);
			}
		}
		for (ACataclysmProjectile* Shot : InTheAir)
		{
			for (int32 Frame = 0; Frame < 120 && IsValid(Shot) && !Shot->bFinished; ++Frame)
			{
				Shot->Step(1.0f / 60.0f);
			}
		}
	}

	/** Whether `Creature` carries the tag a skill's cell calls `TagName`. */
	bool VoidCarries(const FVoidCreature& Creature, const TCHAR* TagName)
	{
		const FGameplayTagContainer Tags = UCataclysmSkillShapes::TagsFromCell(TagName);
		return !Tags.IsEmpty() && Creature.System->HasAllMatchingGameplayTags(Tags);
	}
}

// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmVoidSkillRowsGivenTest,
	"Cataclysm.VoidSkillRows.AVoidStaffAndAVoidWarhammerEachGiveTheirFiveSkillsAndTheVoidsAuraAllOfThemBuilt",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * A weapon carrying Void gives the skills its rows name: five and the Void's Aura for each of the two, in the slots the
 * list of 2026-12-21 gives them, each with a template, a cell the game reads, and its own damage, cooldown and mana (-1
 * is the slot's figure). THE CONTROL: a Void Sword, a pairing the design does not have, gives none.
 */
bool FCataclysmVoidSkillRowsGivenTest::RunTest(const FString&)
{
	using ESlot = ECataclysmAbilitySlot;
	using EShape = ECataclysmSkillShape;

	const UDataTable* Table = UCataclysmWeaponSkills::LoadGeneratedTable();
	if (!TestNotNull(TEXT("the weapon skill table loads"), Table))
	{
		return false;
	}
	struct FExpected
	{
		const TCHAR* Weapon;
		ESlot Slot;
		const TCHAR* Name;
		EShape Shape;
		float DamagePercent;
		float Cooldown;
		float ManaCost;
	};
	const FExpected Expected[] = {
		{TEXT("Staff"), ESlot::Support, TEXT("Gravity Well"), EShape::Projectile, -1.0f, 6.0f, 27.0f},
		{TEXT("Staff"), ESlot::Heavy, TEXT("Crush"), EShape::Projectile, 211.0f, 0.0f, 12.0f},
		{TEXT("Staff"), ESlot::Ultimate, TEXT("No Way Out"), EShape::Projectile, 350.0f, 27.3f, 205.0f},
		{TEXT("Staff"), ESlot::Movement, TEXT("Fold Space"), EShape::Movement, -1.0f, 4.4f, 21.0f},
		{TEXT("Staff"), ESlot::Special, TEXT("Shard Rain"), EShape::Projectile, 25.0f, 1.0f, 10.0f},
		{TEXT("Warhammer"), ESlot::Support, TEXT("Weight"), EShape::SelfBuff, -1.0f, 8.0f, 24.0f},
		{TEXT("Warhammer"), ESlot::Heavy, TEXT("Fault"), EShape::Strike, 135.0f, 0.0f, 17.0f},
		{TEXT("Warhammer"), ESlot::Ultimate, TEXT("Fallen Moon"), EShape::Projectile, 450.0f, 28.1f, 211.0f},
		{TEXT("Warhammer"), ESlot::Movement, TEXT("Gravity Drop"), EShape::Movement, -1.0f, 3.8f, 21.0f},
		{TEXT("Warhammer"), ESlot::Special, TEXT("Dent"), EShape::Strike, 100.0f, 1.5f, 15.0f},
	};
	for (const TCHAR* Weapon : {TEXT("Staff"), TEXT("Warhammer")})
	{
		TestEqual(FString::Printf(TEXT("a Void %s gives five skills and the Aura"), Weapon),
				  UCataclysmWeaponSkills::SkillsFor(Table, Weapon, TEXT("Void")).Num(), 6);
	}
	for (const FExpected& Each : Expected)
	{
		const TArray<FCataclysmWeaponSkill> Given = UCataclysmWeaponSkills::SkillsFor(Table, Each.Weapon, TEXT("Void"));
		const FCataclysmWeaponSkill* Skill = Given.FindByPredicate(
			[&Each](const FCataclysmWeaponSkill& One) { return One.Name == Each.Name; });
		if (!TestNotNull(FString::Printf(TEXT("a Void %s gives %s"), Each.Weapon, Each.Name), Skill))
		{
			continue;
		}
		TestTrue(FString::Printf(TEXT("%s is in its slot"), Each.Name),
				 UCataclysmWeaponSkills::DesignedSlotOf(*Skill) == Each.Slot);
		TestTrue(FString::Printf(TEXT("%s has its shape, which has a template"), Each.Name),
				 Skill->Shape == Each.Shape && UCataclysmWeaponSkills::IsBuilt(*Skill));
		TestTrue(FString::Printf(TEXT("%s's cell is read"), Each.Name), Skill->Params.bValid);
		TestEqual(FString::Printf(TEXT("%s's damage"), Each.Name), Skill->DamagePercent, Each.DamagePercent, 0.01f);
		TestEqual(FString::Printf(TEXT("%s's cooldown"), Each.Name), Skill->Cooldown, Each.Cooldown, 0.01f);
		TestEqual(FString::Printf(TEXT("%s's mana"), Each.Name), Skill->ManaCost, Each.ManaCost, 0.01f);
	}
	TestEqual(TEXT("control: a Void Sword, a pairing the design does not have, gives none"),
			  UCataclysmWeaponSkills::SkillsFor(Table, TEXT("Sword"), TEXT("Void")).Num(), 0);
	return true;
}

// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmVoidSkillRowsFoldSpaceTest,
	"Cataclysm.VoidSkillRows.FoldSpaceStrikesRoundBothEndsAndDragsEachEnemyThreeMetresTowardWhereItsUserArrived",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Fold Space, the first blink that drags. A fighter uses the row aimed 12 m east. A creature 3 m north of where they left
 * and a boss 4 m north of where they arrive are struck, and each ends 3 m nearer the ARRIVAL. A creature half way, 6 m
 * from both ends, is neither struck nor moved.
 */
bool FCataclysmVoidSkillRowsFoldSpaceTest::RunTest(const FString&)
{
	using namespace CataclysmVoidSkillCodeTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	const FVector Arrival(12.0f * VoidMetre, 0.0f, 0.0f);
	const FVector HalfWayAt(6.0f * VoidMetre, 0.0f, 0.0f);
	FVoidFighter User(World, FVector::ZeroVector);
	FVoidCreature LeftBehind(World, FVector(0.0f, 3.0f * VoidMetre, 0.0f));
	FVoidCreature Boss(World, Arrival + FVector(0.0f, 4.0f * VoidMetre, 0.0f), ACataclysmEnemyCharacter::FirstBossRarityStep);
	FVoidCreature HalfWay(World, HalfWayAt);
	UCataclysmMovementSkill* Skill = GrantVoidRow<UCataclysmMovementSkill>(User, TEXT("Void_Staff_Movement"));
	if (!TestNotNull(TEXT("set-up: the row is granted"), Skill))
	{
		return false;
	}
	const float LeftBehindWas = LeftBehind.From(Arrival);

	TestTrue(TEXT("it is used"), User.UseAimedAt(Skill, Arrival));
	TestTrue(FString::Printf(TEXT("its user arrives 12 m away (%.0f cm short)"),
							 FVector::Dist2D(User.Actor->GetActorLocation(), Arrival)),
			 FVector::Dist2D(User.Actor->GetActorLocation(), Arrival) < 5.0f);
	TestTrue(TEXT("the enemy where they left is struck"), LeftBehind.Lost() > 0.0f);
	TestTrue(TEXT("and the boss where they arrived"), Boss.Lost() > 0.0f);
	TestEqual(TEXT("the enemy where they left is dragged 3 m toward the arrival"), LeftBehind.From(Arrival),
			  LeftBehindWas - 3.0f * VoidMetre, 5.0f);
	TestEqual(TEXT("and so is the boss"), Boss.From(Arrival), 1.0f * VoidMetre, 5.0f);
	TestEqual(TEXT("control: the enemy half way is not struck"), HalfWay.Lost(), 0.0f, 0.01f);
	TestEqual(TEXT("control: nor moved"), HalfWay.From(HalfWayAt), 0.0f, 1.0f);
	return true;
}

// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmVoidSkillRowsGravityDropTest,
	"Cataclysm.VoidSkillRows.GravityDropDragsWhatItLandsNearTwoMetresInAndKnocksItDownForASecondAndABossIsOnlyDragged",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Gravity Drop, the first movement skill that both drags and knocks down. A fighter leaps 9 m east. A creature 4 m north
 * of the landing and a boss 4 m south of it are struck and dragged 2 m in; the creature is knocked down and the boss is
 * not. 1.2 seconds later the creature stands again. A creature 6.5 m beyond the landing and one beside where the fighter
 * LEFT are neither struck nor moved.
 */
bool FCataclysmVoidSkillRowsGravityDropTest::RunTest(const FString&)
{
	using namespace CataclysmVoidSkillCodeTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	const FVector Landing(9.0f * VoidMetre, 0.0f, 0.0f);
	const FVector BesideTheStart(0.0f, 2.0f * VoidMetre, 0.0f);
	FVoidFighter User(World, FVector::ZeroVector);
	FVoidCreature North(World, Landing + FVector(0.0f, 4.0f * VoidMetre, 0.0f));
	FVoidCreature Boss(World, Landing - FVector(0.0f, 4.0f * VoidMetre, 0.0f), ACataclysmEnemyCharacter::FirstBossRarityStep);
	FVoidCreature Beyond(World, Landing + FVector(6.5f * VoidMetre, 0.0f, 0.0f));
	FVoidCreature LeftBehind(World, BesideTheStart);
	UCataclysmMovementSkill* Skill = GrantVoidRow<UCataclysmMovementSkill>(User, TEXT("Void_Warhammer_Movement"));
	if (!TestNotNull(TEXT("set-up: the row is granted"), Skill))
	{
		return false;
	}

	TestTrue(TEXT("it is used"), User.UseAimedAt(Skill, Landing));
	TestTrue(TEXT("its user lands 9 m away"), FVector::Dist2D(User.Actor->GetActorLocation(), Landing) < 5.0f);
	TestTrue(TEXT("the creature and the boss are struck"), North.Lost() > 0.0f && Boss.Lost() > 0.0f);
	TestEqual(TEXT("the creature is dragged 2 m in"), North.From(Landing), 2.0f * VoidMetre, 5.0f);
	TestEqual(TEXT("and so is the boss"), Boss.From(Landing), 2.0f * VoidMetre, 5.0f);
	TestTrue(TEXT("the creature is knocked down"), North.IsDown());
	TestFalse(TEXT("and the boss is not"), Boss.IsDown());
	TestEqual(TEXT("control: an enemy 6.5 m from the landing is not struck"), Beyond.Lost(), 0.0f, 0.01f);
	TestEqual(TEXT("control: nor one where the leap began"), LeftBehind.Lost(), 0.0f, 0.01f);
	TestEqual(TEXT("control: which is not moved"), LeftBehind.From(BesideTheStart), 0.0f, 1.0f);
	CataclysmTestWorld::RunClock(World, 1.2f);
	TestFalse(TEXT("1.2 seconds later the creature stands again"), North.IsDown());
	return true;
}

// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmVoidSkillRowsShardRainTest,
	"Cataclysm.VoidSkillRows.ShardRainLoosesEightShardsInTwoSecondsEachAtTheEnemyNearestThenAndSplintersIt",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Shard Rain: one shard at once and one each quarter of a second, eight in all. Creatures stand 4 m east and 8 m north of
 * the fighter. The first four shards strike the nearer one and splinter it, and leave the farther one alone. The nearer is
 * then taken out of range, and the other four strike and splinter the farther. After two seconds there is no ninth.
 */
bool FCataclysmVoidSkillRowsShardRainTest::RunTest(const FString&)
{
	using namespace CataclysmVoidSkillCodeTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	const TCHAR* const Splinter = TEXT("Keyword.DoT.VoidSplinter");
	FVoidFighter User(World, FVector::ZeroVector);
	FVoidCreature Near(World, FVector(4.0f * VoidMetre, 0.0f, 0.0f));
	FVoidCreature Far(World, FVector(0.0f, 8.0f * VoidMetre, 0.0f));
	UCataclysmProjectileSkill* Skill = GrantVoidRow<UCataclysmProjectileSkill>(User, TEXT("Void_Staff_Special"));
	if (!TestNotNull(TEXT("set-up: the row is granted"), Skill))
	{
		return false;
	}

	TestTrue(TEXT("it is used"), User.UseAimedAt(Skill, Near.Actor->GetActorLocation()));
	TestEqual(TEXT("the first shard goes at once"), Skill->ThrowsMade, 1);
	// A TWENTIETH OF A SECOND MORE THAN THE THROWS NEED, so none is counted on the edge of its moment.
	CataclysmTestWorld::RunClock(World, 0.8f);
	TestEqual(TEXT("four shards in eight tenths of a second"), Skill->ThrowsMade, 4);
	VoidFlyEveryShot(World);
	TestTrue(TEXT("they strike the nearer enemy"), Near.Lost() > 0.0f);
	TestTrue(TEXT("and splinter it"), VoidCarries(Near, Splinter));
	TestEqual(TEXT("and leave the farther one alone"), Far.Lost(), 0.0f, 0.01f);

	Near.Actor->SetActorLocation(FVector(60.0f * VoidMetre, 0.0f, 0.0f));
	CataclysmTestWorld::RunClock(World, 1.0f);
	VoidFlyEveryShot(World);
	TestEqual(TEXT("eight shards after 1.8 seconds"), Skill->ThrowsMade, 8);
	TestTrue(TEXT("the last four strike the enemy that is nearest now"), Far.Lost() > 0.0f);
	TestTrue(TEXT("and splinter it too"), VoidCarries(Far, Splinter));
	CataclysmTestWorld::RunClock(World, 1.0f);
	TestEqual(TEXT("and there is no ninth"), Skill->ThrowsMade, 8);
	TestFalse(TEXT("the use is over"), Skill->IsActive());
	return true;
}

// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmVoidSkillRowsDentTest,
	"Cataclysm.VoidSkillRows.DentMakesWhatItStrikesTakeATenthMoreAndItsGroundHurtsAndSlowsWhoeverStandsInItForFiveSeconds",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Dent: a creature 3 m east is struck and takes 10% more; one 6 m west is left alone. The ground stands where the fighter
 * stood. A creature set down in it after the blow is hurt and slowed within 1.1 seconds and takes no more than before:
 * the rise belongs to the blow. 5.3 seconds after the use the rise and the ground are both gone.
 */
bool FCataclysmVoidSkillRowsDentTest::RunTest(const FString&)
{
	using namespace CataclysmVoidSkillCodeTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	const auto TakesMore = [](const FVoidCreature& Creature)
	{
		return UCataclysmAbilitySystemComponent::PlacedDamageTakenPercentOn(Creature.System);
	};
	FVoidFighter User(World, FVector::ZeroVector);
	FVoidCreature Struck(World, FVector(3.0f * VoidMetre, 0.0f, 0.0f));
	FVoidCreature Outside(World, FVector(-6.0f * VoidMetre, 0.0f, 0.0f));
	FVoidCreature WalksIn(World, FVector(0.0f, 30.0f * VoidMetre, 0.0f));
	UCataclysmStrikeSkill* Skill = GrantVoidRow<UCataclysmStrikeSkill>(User, TEXT("Void_Warhammer_Special"));
	if (!TestNotNull(TEXT("set-up: the row is granted"), Skill))
	{
		return false;
	}

	TestTrue(TEXT("it is used"), User.UseAimedAt(Skill, Struck.Actor->GetActorLocation()));
	TestTrue(TEXT("the enemy 3 m away is struck"), Struck.Lost() > 0.0f);
	TestEqual(TEXT("and takes 10% more"), TakesMore(Struck), 10.0f, 0.01f);
	TestEqual(TEXT("control: the one 6 m away is not struck"), Outside.Lost(), 0.0f, 0.01f);
	TestEqual(TEXT("control: and takes what it took"), TakesMore(Outside), 0.0f, 0.01f);
	const ACataclysmGroundZone* Ground = VoidOnlyZoneOf(World, User.Actor);
	if (!TestNotNull(TEXT("one patch of ground stands"), Ground))
	{
		return false;
	}
	TestTrue(TEXT("round where they stood"), FVector::Dist2D(Ground->GetActorLocation(), FVector::ZeroVector) < 1.0f);

	WalksIn.Actor->SetActorLocation(FVector(0.0f, 2.0f * VoidMetre, 0.0f));
	CataclysmTestWorld::RunClock(World, 1.1f);
	TestTrue(TEXT("the ground hurts who walks in"), WalksIn.Lost() > 0.0f);
	const FGameplayTag Cripple = UCataclysmSkillShapes::StatusTagFor(TEXT("Cripple"));
	TestTrue(TEXT("and slows them"), Cripple.IsValid() && WalksIn.System->HasMatchingGameplayTag(Cripple));
	TestEqual(TEXT("and does not make them take more"), TakesMore(WalksIn), 0.0f, 0.01f);
	CataclysmTestWorld::RunClock(World, 4.2f);
	TestEqual(TEXT("5.3 seconds after the use the struck enemy takes what it took"), TakesMore(Struck), 0.0f, 0.01f);
	TestNull(TEXT("and the ground is gone"), VoidOnlyZoneOf(World, User.Actor));
	return true;
}

// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmVoidSkillRowsCrushTest,
	"Cataclysm.VoidSkillRows.CrushStrikesWhoeverStandsWithinTwoAndAHalfMetresOfItsPointAndKnocksThemDownWhereTheyStand",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Crush: a fighter aims it 10 m east. A creature 2 m north of the point is struck and knocked down, a boss 2 m south of it
 * struck and not knocked down, and neither is moved. A creature 4.5 m beyond the point is not struck.
 */
bool FCataclysmVoidSkillRowsCrushTest::RunTest(const FString&)
{
	using namespace CataclysmVoidSkillCodeTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	const FVector Point(10.0f * VoidMetre, 0.0f, 0.0f);
	FVoidFighter User(World, FVector::ZeroVector);
	FVoidCreature North(World, Point + FVector(0.0f, 2.0f * VoidMetre, 0.0f));
	FVoidCreature Boss(World, Point - FVector(0.0f, 2.0f * VoidMetre, 0.0f), ACataclysmEnemyCharacter::FirstBossRarityStep);
	FVoidCreature Outside(World, Point + FVector(4.5f * VoidMetre, 0.0f, 0.0f));
	UCataclysmProjectileSkill* Skill = GrantVoidRow<UCataclysmProjectileSkill>(User, TEXT("Void_Staff_Heavy"));
	if (!TestNotNull(TEXT("set-up: the row is granted"), Skill))
	{
		return false;
	}

	TestTrue(TEXT("it is used"), User.UseAimedAt(Skill, Point));
	TestTrue(TEXT("the creature and the boss are struck"), North.Lost() > 0.0f && Boss.Lost() > 0.0f);
	TestTrue(TEXT("the creature is knocked down"), North.IsDown());
	TestFalse(TEXT("and the boss is not"), Boss.IsDown());
	TestEqual(TEXT("the creature is not moved"), North.From(Point), 2.0f * VoidMetre, 1.0f);
	TestEqual(TEXT("nor the boss"), Boss.From(Point), 2.0f * VoidMetre, 1.0f);
	TestEqual(TEXT("control: one 4.5 m from the point is not struck"), Outside.Lost(), 0.0f, 0.01f);
	return true;
}

#endif // WITH_AUTOMATION_TESTS
