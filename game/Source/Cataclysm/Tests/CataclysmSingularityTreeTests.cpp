// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmClassResourceAttributeSet.h"
#include "AbilitySystem/CataclysmCombatAttributeSet.h"
#include "AbilitySystem/CataclysmFervour.h"
#include "AbilitySystem/CataclysmGroundZone.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmSkillShape.h"
#include "AbilitySystem/CataclysmSkillSlots.h"
#include "AbilitySystem/CataclysmSkillTemplates.h"
#include "AbilitySystem/CataclysmStatPipeline.h"
#include "AbilitySystem/CataclysmTeams.h"
#include "AbilitySystem/CataclysmTether.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "Character/CataclysmVoidNexusCharacter.h"
#include "Player/CataclysmPlayerState.h"
#include "Tests/CataclysmTestWorld.h"
#include "Components/BoxComponent.h"
#include "Components/SphereComponent.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "GameplayEffect.h"
#include "GameplayEffectComponents/TargetTagsGameplayEffectComponent.h"
#include "GameplayTagContainer.h"
#include "Misc/ScopeExit.h"

/**
 * The Singularity's passive tree, approved by the owner on 2026-12-21: what counts as moving an enemy, what a move pays
 * and how often, and the decay that starts when a character has moved nobody and struck no Boss for four seconds.
 *
 * THE DESIGN DOCUMENT'S SENTENCES ARE THE CASES (section IV, "Move an enemy"): a pull, a push or a knockdown, a steady
 * pull included; each enemy at most once a second; one stopped by a wall, one already at the pull's end and one killed by
 * the blow count; one that refuses the movement, a launch and a change of places do not.
 *
 * THE ROWS HERE ARE WRITTEN BY HAND, because these cases are about the code under the nodes.
 */
namespace CataclysmSingularityTreeTest
{
	using SingularityResource = UCataclysmClassResourceAttributeSet;
	using SingularityVital = UCataclysmVitalAttributeSet;

	/** Centimetres in a metre. */
	constexpr float SingularityMetre = 100.0f;

	/** One row of a stat line, flat unless told, under a condition when one is named. */
	FCataclysmStatModifier SingularityRow(float Value, ECataclysmStatCondition Condition = ECataclysmStatCondition::Always,
										  float ConditionValue = 0.0f,
										  ECataclysmStatBucket Bucket = ECataclysmStatBucket::Flat)
	{
		FCataclysmStatModifier Row;
		Row.Bucket = Bucket;
		Row.Source = ECataclysmModifierSource::PassiveKeystone;
		Row.Value = Value;
		Row.Condition = Condition;
		Row.ConditionValue = ConditionValue;
		return Row;
	}

	/** An action of `Value` on `enemy_moved`, with the keys a row gives it. */
	FCataclysmPoolAction SingularityOnMove(const TCHAR* Name, float Value)
	{
		FCataclysmPoolAction Action;
		Action.Event = FName(TEXT("enemy_moved"));
		Action.Percent = Value;
		Action.TriggerKey = FName(Name);
		Action.ResetKey = FName(Name);
		return Action;
	}

	/** One point of Fervour for each `enemy_moved` a row is given. */
	FCataclysmPoolAction SingularityPointOnMove()
	{
		FCataclysmPoolAction Action = SingularityOnMove(TEXT("SingularityTest:a_point"), 1.0f);
		Action.Pool = FName(TEXT("class_resource"));
		Action.Base = ECataclysmPoolActionBase::Points;
		return Action;
	}

	/** Slingshot's row: 0.3 seconds off the movement skill for each enemy moved, for 5 enemies a second. */
	FCataclysmPoolAction SingularitySlingshot()
	{
		FCataclysmPoolAction Action = SingularityOnMove(TEXT("SingularityTest:slingshot"), 0.3f);
		Action.CooldownReduce = ECataclysmCooldownReset::Movement;
		Action.EventValue = 5.0f;
		return Action;
	}

	/**
	 * Who moves the enemies: somebody on no team, which is hostile to all, with a Fervour pool of 100. It counts how often
	 * `enemy_moved` is raised on it. The rig of `CataclysmVoidSkillCodeTests.cpp`'s `FVoidFighter`.
	 */
	struct FSingularityMover
	{
		explicit FSingularityMover(UWorld* World, const FVector& Where = FVector::ZeroVector)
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
			System->InitAbilityActorInfo(Actor, Actor);
			// THE MAXIMUM FIRST, which the pool is held to.
			Set(SingularityVital::GetMaxHealthAttribute(), 1000.0f);
			Set(SingularityVital::GetHealthAttribute(), 1000.0f);
			Set(SingularityVital::GetMaxManaAttribute(), 1000.0f);
			Set(SingularityVital::GetManaAttribute(), 1000.0f);
			Set(SingularityResource::GetMaxClassResourceAttribute(), 100.0f);

			// COUNTED IN A NUMBER OF ITS OWN, so the listener outlives this object safely.
			System->OnActionEvent.AddLambda([Counted = Raised](FName Event)
			{
				*Counted += Event == FName(TEXT("enemy_moved")) ? 1 : 0;
			});
		}

		void Set(const FGameplayAttribute& Attribute, float Value) const
		{
			System->SetNumericAttributeBase(Attribute, Value);
		}

		/** Replace every stat line with these. */
		void Holds(const TMap<FName, TArray<FCataclysmStatModifier>>& Rows) const
		{
			TMap<FName, FCataclysmStatInputs> Lines;
			for (const TPair<FName, TArray<FCataclysmStatModifier>>& Each : Rows)
			{
				Lines.FindOrAdd(Each.Key).Modifiers = Each.Value;
			}
			System->SetStatInputs(MoveTemp(Lines));
		}

		/** Give it a skill whose cell reads `Cell`, and say how to use it. Not valid when it could not be given. */
		template <typename T>
		FGameplayAbilitySpecHandle Grant(ECataclysmAbilitySlot Slot, const TCHAR* Cell, const TCHAR* Name) const
		{
			const FGameplayAbilitySpecHandle Handle = System->GiveAbilityInSlot(T::StaticClass(), Slot, /*Level=*/1, Actor);
			FGameplayAbilitySpec* Spec = Handle.IsValid() ? System->FindAbilitySpecFromHandle(Handle) : nullptr;
			T* Skill = Spec ? Cast<T>(Spec->GetPrimaryInstance()) : nullptr;
			if (!Skill)
			{
				return FGameplayAbilitySpecHandle();
			}
			Skill->SkillName = Name;
			Skill->Params = UCataclysmSkillShapes::ParseParams(Cell);
			return Handle;
		}

		void SetFervour(float Value) const { Set(SingularityResource::GetClassResourceAttribute(), Value); }
		float Fervour() const { return System->GetNumericAttribute(SingularityResource::GetClassResourceAttribute()); }

		/** How often `enemy_moved` has been raised. */
		int32 Moves() const { return *Raised; }

		AActor* Actor = nullptr;
		UCataclysmAbilitySystemComponent* System = nullptr;
		TSharedRef<int32> Raised = MakeShared<int32>(0);
	};

	/** A creature on the monsters' side that stands still, hard to kill and with no defence, `RarityStep` above Common. */
	ACataclysmEnemyCharacter* SingularityEnemy(UWorld* World, const FVector& Where, int32 RarityStep = 0,
											   TSubclassOf<ACataclysmEnemyCharacter> Kind =
												   ACataclysmEnemyCharacter::StaticClass())
	{
		FActorSpawnParameters Spawn;
		Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		ACataclysmEnemyCharacter* Made = World->SpawnActor<ACataclysmEnemyCharacter>(Kind, Where, FRotator::ZeroRotator, Spawn);
		check(Made);
		Made->SetGenericTeamId(UCataclysmTeams::IdFor(ECataclysmTeam::Monsters));
		if (RarityStep > 0)
		{
			Made->SetRarityStep(RarityStep);
		}
		Made->SetHealth(100000.0f);
		Made->SetArmour(0.0f);
		UAbilitySystemComponent* Its = Made->GetAbilitySystemComponent();
		check(Its);
		Its->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetEvasionAttribute(), 0.0f);
		Its->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetBlockChanceAttribute(), 0.0f);
		Its->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetCrowdControlResistanceAttribute(), 0.0f);
		// ITS BRAIN TAKEN AWAY, or it would walk and swing while a test runs the clock.
		Made->DetachFromControllerPendingDestroy();
		return Made;
	}

	UCataclysmAbilitySystemComponent* SingularitySystemOf(const ACataclysmEnemyCharacter* Who)
	{
		return Cast<UCataclysmAbilitySystemComponent>(Who->GetAbilitySystemComponent());
	}

	/** `Metres` east of the origin and `North` of it. */
	FVector SingularityAt(float Metres, float North = 0.0f)
	{
		return FVector(Metres * SingularityMetre, North * SingularityMetre, 0.0f);
	}

	/** The seconds left on `System`'s movement skill, or nought. */
	float SingularityMovementLeft(const UCataclysmAbilitySystemComponent* System)
	{
		float Most = 0.0f;
		for (const float Left : System->GetActiveEffectsTimeRemaining(FGameplayEffectQuery::MakeQuery_MatchAnyOwningTags(
				 FGameplayTagContainer(UCataclysmSkillSlots::CooldownTag(ECataclysmAbilitySlot::Movement)))))
		{
			Most = FMath::Max(Most, Left);
		}
		return Most;
	}

	/** Put the movement slot on a cooldown of `Seconds`, as `UCataclysmGameplayAbility::ApplyCooldown` builds one. */
	void SingularityCoolMovement(UCataclysmAbilitySystemComponent* System, float Seconds)
	{
		UGameplayEffect* Effect = NewObject<UGameplayEffect>(
			GetTransientPackage(), MakeUniqueObjectName(GetTransientPackage(), UGameplayEffect::StaticClass(),
														FName(TEXT("SingularityTestCooldown"))));
		Effect->DurationPolicy = EGameplayEffectDurationType::HasDuration;
		Effect->DurationMagnitude = FGameplayEffectModifierMagnitude(FScalableFloat(Seconds));
		FInheritedTagContainer Granted;
		Granted.Added.AddTag(UCataclysmSkillSlots::CooldownTag(ECataclysmAbilitySlot::Movement));
		Effect->FindOrAddComponent<UTargetTagsGameplayEffectComponent>().SetAndApplyTargetTagChanges(Granted);
		System->ApplyGameplayEffectToSelf(Effect, 1.0f, System->MakeEffectContext());
	}
}

// ---------------------------------------------------------------------------
// What counts
// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSingularityVerbsTest,
	"Cataclysm.SingularityTree.APullAKnockbackAPushAsideAndAKnockdownEachCountAsMovingAnEnemyAndALaunchDoesNot",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Five creatures, one for each verb, ten seconds apart. Each verb lands. After the first four the event is raised once and
 * the clock reads nought; after the launch neither has changed.
 */
bool FCataclysmSingularityVerbsTest::RunTest(const FString&)
{
	using namespace CataclysmSingularityTreeTest;
	using FEffects = UCataclysmSkillEffects;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	const FSingularityMover Mover(World);
	AActor* Self = Mover.Actor;
	struct FVerb
	{
		const TCHAR* Name;
		TFunction<bool(AActor*)> Do;
		bool bCounts;
	};
	const TArray<FVerb> Verbs = {
		{TEXT("pull"), [Self](AActor* Who) { return FEffects::ApplyPull(Self, Who, 100.0f); }, true},
		{TEXT("knockback"), [Self](AActor* Who) { return FEffects::ApplyKnockback(Self, Who, 100.0f); }, true},
		{TEXT("push aside"),
		 [Self](AActor* Who) { return FEffects::ApplyPushAside(Self, Who, FVector::RightVector, 100.0f); }, true},
		{TEXT("knockdown"),
		 [Self](AActor* Who) { return FEffects::ApplyKnockdown(Self, Who, 2.0f, 0.0f, /*bKnockdownIsDesigned=*/true); },
		 true},
		{TEXT("launch"), [Self](AActor* Who) { return FEffects::ApplyLaunch(Self, Who, 100.0f); }, false},
	};

	TestEqual(TEXT("control: somebody who has moved nobody has no clock"), Mover.System->SecondsSinceEnemyMoved(), -1.0f);
	float Metres = 5.0f;
	for (const FVerb& Verb : Verbs)
	{
		ACataclysmEnemyCharacter* Enemy = SingularityEnemy(World, SingularityAt(Metres));
		Metres += 5.0f;
		World->TimeSeconds += 10.0f;
		const int32 Before = Mover.Moves();
		TestTrue(FString::Printf(TEXT("the %s lands"), Verb.Name), Verb.Do(Enemy));
		TestEqual(FString::Printf(TEXT("a %s raises the event this often"), Verb.Name), Mover.Moves() - Before,
				  Verb.bCounts ? 1 : 0);
		TestEqual(FString::Printf(TEXT("and after a %s the clock reads"), Verb.Name),
				  Mover.System->SecondsSinceEnemyMoved(), Verb.bCounts ? 0.0f : 10.0f, 0.001f);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSingularityOnceASecondTest,
	"Cataclysm.SingularityTree.OneEnemyPaysAtMostOnceASecondOverEveryKindOfMoveAndAnotherPaysByItself",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * With 2 Fervour for each enemy moved. A pull pays 2. Half a second later a knockback and a knockdown of the same creature
 * pay nothing and start the clock again; a pull of another creature pays 2. At 1.1 seconds the first pays again and the
 * second does not.
 */
bool FCataclysmSingularityOnceASecondTest::RunTest(const FString&)
{
	using namespace CataclysmSingularityTreeTest;
	using FEffects = UCataclysmSkillEffects;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	const FSingularityMover Mover(World);
	Mover.Holds({{FName(UCataclysmFervour::PerEnemyMovedStat), {SingularityRow(2.0f)}}});
	ACataclysmEnemyCharacter* First = SingularityEnemy(World, SingularityAt(8.0f));
	ACataclysmEnemyCharacter* Second = SingularityEnemy(World, SingularityAt(0.0f, 8.0f));

	FEffects::ApplyPull(Mover.Actor, First, 100.0f);
	TestEqual(TEXT("the first pull pays 2"), Mover.Fervour(), 2.0f, 0.001f);
	TestEqual(TEXT("and raises the event"), Mover.Moves(), 1);

	World->TimeSeconds += 0.5f;
	TestEqual(TEXT("control: half a second has passed on the clock"), Mover.System->SecondsSinceEnemyMoved(), 0.5f, 0.001f);
	TestTrue(TEXT("a knockback half a second later lands"), FEffects::ApplyKnockback(Mover.Actor, First, 100.0f));
	TestTrue(TEXT("and so does a knockdown"), FEffects::ApplyKnockdown(Mover.Actor, First, 2.0f, 0.0f, true));
	TestEqual(TEXT("neither pays"), Mover.Fervour(), 2.0f, 0.001f);
	TestEqual(TEXT("nor raises the event"), Mover.Moves(), 1);
	TestEqual(TEXT("but the clock starts again"), Mover.System->SecondsSinceEnemyMoved(), 0.0f, 0.001f);

	FEffects::ApplyPull(Mover.Actor, Second, 100.0f);
	TestEqual(TEXT("another creature pays by itself"), Mover.Fervour(), 4.0f, 0.001f);

	World->TimeSeconds += 0.6f;
	FEffects::ApplyPull(Mover.Actor, First, 100.0f);
	TestEqual(TEXT("1.1 seconds after it paid the first pays again"), Mover.Fervour(), 6.0f, 0.001f);
	FEffects::ApplyPull(Mover.Actor, Second, 100.0f);
	TestEqual(TEXT("0.6 seconds after it paid the second does not"), Mover.Fervour(), 6.0f, 0.001f);
	TestEqual(TEXT("three events in all"), Mover.Moves(), 3);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSingularityRefusedTest,
	"Cataclysm.SingularityTree.AnEnemyThatRefusesTheMovementAndAFriendDoNotCount",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Each case is one creature and one verb, and the event is not raised: a pull of one immune to displacement, of one at 100
 * crowd control resistance, of one above the health ceiling of the character pulling, and of the Void Nexus, which nothing
 * moves; a knockback of the Void Nexus; a knockdown of a Boss, one inside the 5 seconds after another, and one of a blow
 * that did too little. THE CONTROL is a pull of the same Boss, which counts. And a creature that pulls another of its own
 * side moves it and has moved no enemy.
 */
bool FCataclysmSingularityRefusedTest::RunTest(const FString&)
{
	using namespace CataclysmSingularityTreeTest;
	using FEffects = UCataclysmSkillEffects;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	const FSingularityMover Mover(World);
	ACataclysmEnemyCharacter* Immune = SingularityEnemy(World, SingularityAt(8.0f));
	SingularitySystemOf(Immune)->GrantImmunity(FName(TEXT("Displacement")), Mover.Actor, 60.0f);
	TestFalse(TEXT("a pull of one immune to displacement is refused"), FEffects::ApplyPull(Mover.Actor, Immune, 100.0f));
	TestEqual(TEXT("and does not count"), Mover.Moves(), 0);

	ACataclysmEnemyCharacter* Resists = SingularityEnemy(World, SingularityAt(-8.0f));
	SingularitySystemOf(Resists)->SetNumericAttributeBase(
		UCataclysmCombatAttributeSet::GetCrowdControlResistanceAttribute(), 100.0f);
	TestFalse(TEXT("a pull that full resistance leaves no distance is refused"),
			  FEffects::ApplyPull(Mover.Actor, Resists, 100.0f));
	TestEqual(TEXT("and does not count"), Mover.Moves(), 0);

	ACataclysmEnemyCharacter* Whole = SingularityEnemy(World, SingularityAt(0.0f, 8.0f));
	Mover.Holds({{FName(FEffects::CrowdControlHealthCeilingStat), {SingularityRow(50.0f)}}});
	TestFalse(TEXT("a pull above the puller's own health ceiling is refused"),
			  FEffects::ApplyPull(Mover.Actor, Whole, 100.0f));
	TestEqual(TEXT("and does not count"), Mover.Moves(), 0);
	Mover.Holds({});

	ACataclysmEnemyCharacter* Nexus = SingularityEnemy(World, SingularityAt(0.0f, -20.0f), 0,
													   ACataclysmVoidNexusCharacter::StaticClass());
	const FVector NexusStood = Nexus->GetActorLocation();
	FEffects::ApplyPull(Mover.Actor, Nexus, 100.0f);
	FEffects::ApplyKnockback(Mover.Actor, Nexus, 100.0f);
	TestTrue(TEXT("the Void Nexus is where it was"), Nexus->GetActorLocation().Equals(NexusStood, 0.1));
	TestEqual(TEXT("and neither a pull nor a knockback of it counts"), Mover.Moves(), 0);

	ACataclysmEnemyCharacter* Boss =
		SingularityEnemy(World, SingularityAt(20.0f, 20.0f), ACataclysmEnemyCharacter::FirstBossRarityStep);
	TestFalse(TEXT("a knockdown of a Boss is refused"), FEffects::ApplyKnockdown(Mover.Actor, Boss, 2.0f, 0.0f, true));
	TestEqual(TEXT("and does not count"), Mover.Moves(), 0);
	TestTrue(TEXT("control: a pull of that Boss lands"), FEffects::ApplyPull(Mover.Actor, Boss, 100.0f));
	TestEqual(TEXT("control: and counts"), Mover.Moves(), 1);

	TestFalse(TEXT("a knockdown of a blow that did too little is refused"),
			  FEffects::ApplyKnockdown(Mover.Actor, Whole, 2.0f, /*DamageDealt=*/1.0f, /*bKnockdownIsDesigned=*/false));
	TestEqual(TEXT("and does not count"), Mover.Moves(), 1);
	TestTrue(TEXT("a designed one lands"), FEffects::ApplyKnockdown(Mover.Actor, Whole, 2.0f, 0.0f, true));
	TestEqual(TEXT("and counts"), Mover.Moves(), 2);
	World->TimeSeconds += 2.0f;
	TestFalse(TEXT("a second one two seconds later is refused"),
			  FEffects::ApplyKnockdown(Mover.Actor, Whole, 2.0f, 0.0f, true));
	TestEqual(TEXT("does not count"), Mover.Moves(), 2);
	TestEqual(TEXT("and leaves the clock running"), Mover.System->SecondsSinceEnemyMoved(), 2.0f, 0.001f);

	ACataclysmEnemyCharacter* Puller = SingularityEnemy(World, SingularityAt(-30.0f, 30.0f));
	ACataclysmEnemyCharacter* Friend = SingularityEnemy(World, SingularityAt(-30.0f, 36.0f));
	const FVector FriendStood = Friend->GetActorLocation();
	FEffects::ApplyPull(Puller, Friend, 100.0f);
	TestTrue(TEXT("control: a creature that pulls another of its side moves it"),
			 FVector::Dist2D(Friend->GetActorLocation(), FriendStood) > 50.0);
	TestEqual(TEXT("and has moved no enemy"), SingularitySystemOf(Puller)->SecondsSinceEnemyMoved(), -1.0f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSingularityNotFarTest,
	"Cataclysm.SingularityTree.OneAlreadyAtThePullsEndOneAgainstAWallAndOneKilledByTheBlowCount",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * A pull to the very place a creature stands on answers that it moved nobody, and counts; the same of one immune to
 * displacement does not. A knockback of a creature that touches a wall moves it no distance to speak of, and counts. A
 * knockback of a creature that its blow has killed moves the body, and counts.
 */
bool FCataclysmSingularityNotFarTest::RunTest(const FString&)
{
	using namespace CataclysmSingularityTreeTest;
	using FEffects = UCataclysmSkillEffects;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const FSingularityMover Mover(World);

	ACataclysmEnemyCharacter* There = SingularityEnemy(World, SingularityAt(0.0f, 8.0f));
	TestFalse(TEXT("a pull to where it stands moves nobody"),
			  FEffects::ApplyPullFrom(Mover.Actor, There, There->GetActorLocation(), 0.0f));
	TestEqual(TEXT("and counts"), Mover.Moves(), 1);
	ACataclysmEnemyCharacter* Immune = SingularityEnemy(World, SingularityAt(0.0f, -8.0f));
	SingularitySystemOf(Immune)->GrantImmunity(FName(TEXT("Displacement")), Mover.Actor, 60.0f);
	FEffects::ApplyPullFrom(Mover.Actor, Immune, Immune->GetActorLocation(), 0.0f);
	TestEqual(TEXT("the same of one immune to displacement does not"), Mover.Moves(), 1);

	// THE WALL'S NEAR FACE IS A CENTIMETRE FROM THE CREATURE'S BODY.
	ACataclysmEnemyCharacter* Held = SingularityEnemy(World, SingularityAt(8.0f));
	const float Body = static_cast<float>(Held->GetComponentsBoundingBox().GetExtent().X);
	const FVector WallAt(8.0f * SingularityMetre + Body + 1.0f + 100.0f, 0.0f, 0.0f);
	AActor* Wall = World->SpawnActor<AActor>(WallAt, FRotator::ZeroRotator);
	UBoxComponent* Solid = NewObject<UBoxComponent>(Wall);
	Solid->InitBoxExtent(FVector(100.0f, 300.0f, 300.0f));
	Solid->SetCollisionProfileName(TEXT("BlockAll"));
	Wall->SetRootComponent(Solid);
	Solid->RegisterComponent();
	Wall->SetActorLocation(WallAt);
	const FVector HeldWas = Held->GetActorLocation();
	bool bStoppedShort = false;
	TestTrue(TEXT("a knockback into the wall lands"), FEffects::ApplyKnockback(Mover.Actor, Held, 300.0f, &bStoppedShort));
	const float HeldMoved = static_cast<float>(FVector::Dist2D(Held->GetActorLocation(), HeldWas));
	TestTrue(FString::Printf(TEXT("control: the wall stopped it (it moved %.1f cm of 300)"), HeldMoved),
			 bStoppedShort && HeldMoved < 100.0f);
	TestEqual(TEXT("and it counts"), Mover.Moves(), 2);

	ACataclysmEnemyCharacter* Killed = SingularityEnemy(World, SingularityAt(-8.0f));
	const FVector KilledWas = Killed->GetActorLocation();
	FEffects::MarkDead(Killed);
	TestTrue(TEXT("control: it is dead"), FEffects::IsDead(Killed));
	FEffects::ApplyKnockback(Mover.Actor, Killed, 100.0f);
	TestTrue(TEXT("a knockback moves a dead body"), FVector::Dist2D(Killed->GetActorLocation(), KilledWas) > 50.0);
	TestEqual(TEXT("and counts"), Mover.Moves(), 3);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSingularitySteadyPullTest,
	"Cataclysm.SingularityTree.ASteadyPullCountsEachEnemyItDrawsOnceASecondTheOneAtItsCentreIncluded",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Ground 5 m in radius that draws enemies in at 1.2 m a second, stepped every quarter of a second. One creature stands 4 m
 * from its centre, one on the centre, one 7 m away and one inside that is immune to displacement. In the first second the
 * event is raised twice, for the first two; the step after that second raises it for both again. The number a step answers
 * is still who it moved: the first creature alone.
 */
bool FCataclysmSingularitySteadyPullTest::RunTest(const FString&)
{
	using namespace CataclysmSingularityTreeTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	const FSingularityMover Mover(World, SingularityAt(0.0f, -30.0f));
	SingularityEnemy(World, SingularityAt(4.0f));
	ACataclysmEnemyCharacter* Centre = SingularityEnemy(World, FVector::ZeroVector);
	SingularityEnemy(World, SingularityAt(-7.0f));
	ACataclysmEnemyCharacter* Immune = SingularityEnemy(World, SingularityAt(0.0f, 4.0f));
	SingularitySystemOf(Immune)->GrantImmunity(FName(TEXT("Displacement")), Mover.Actor, 60.0f);
	ACataclysmGroundZone* Well = ACataclysmGroundZone::Spawn(Mover.Actor, FVector::ZeroVector, 5.0f * SingularityMetre,
															 60.0f, 1.0f, NAME_None);
	if (!TestNotNull(TEXT("set-up: the ground stands"), Well))
	{
		return false;
	}
	TestEqual(TEXT("control: ground that draws nobody counts nobody"), Well->PullStep(0.25f), 0);
	TestEqual(TEXT("control: so nobody has been moved"), Mover.Moves(), 0);

	Well->PullEnemiesAt(120.0f);
	for (int32 Quarter = 0; Quarter < 4; ++Quarter)
	{
		World->TimeSeconds += 0.25f;
		TestEqual(TEXT("each step moves the first creature alone"), Well->PullStep(0.25f), 1);
		TestEqual(TEXT("and starts the clock again"), Mover.System->SecondsSinceEnemyMoved(), 0.0f, 0.001f);
	}
	TestTrue(TEXT("control: the one at the centre is still there"),
			 FVector::Dist2D(Centre->GetActorLocation(), FVector::ZeroVector) < 1.0);
	TestEqual(TEXT("in one second it and the first count once each"), Mover.Moves(), 2);
	World->TimeSeconds += 0.35f;
	Well->PullStep(0.25f);
	TestEqual(TEXT("and once more each when that second is over"), Mover.Moves(), 4);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSingularityChainTest,
	"Cataclysm.SingularityTree.AChainThatDragsTwoEnemiesBackTogetherCountsForEachOfThem",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** A chain 5 m long between two creatures 2 m apart drags nobody and counts nobody. At 13 m apart it drags and counts both. */
bool FCataclysmSingularityChainTest::RunTest(const FString&)
{
	using namespace CataclysmSingularityTreeTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	const FSingularityMover Mover(World);
	ACataclysmEnemyCharacter* One = SingularityEnemy(World, SingularityAt(2.0f));
	ACataclysmEnemyCharacter* Two = SingularityEnemy(World, SingularityAt(4.0f));
	ACataclysmTether* Line = ACataclysmTether::Bind(Mover.Actor, {One, Two}, /*MaxSeparationCm=*/5.0f * SingularityMetre,
													/*DurationSeconds=*/8.0f, /*LineHalfWidthCm=*/1.5f * SingularityMetre);
	if (!TestNotNull(TEXT("set-up: the chain is bound"), Line))
	{
		return false;
	}
	Line->Check();
	TestEqual(TEXT("control: inside its length it drags nobody"), Line->TimesDragged, 0);
	TestEqual(TEXT("control: and counts nobody"), Mover.Moves(), 0);
	Two->SetActorLocation(SingularityAt(15.0f));
	Line->Check();
	TestEqual(TEXT("beyond it the chain drags them"), Line->TimesDragged, 1);
	TestEqual(TEXT("and counts both"), Mover.Moves(), 2);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSingularityArrivalPullTest,
	"Cataclysm.SingularityTree.APullOnArrivalCountsAnEnemyAlreadyNearEnoughToBeLeftWhereItStands",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * "Your movement abilities pull all nearby enemies to you on arrival": a blink of 8 m, one creature 1 m from where it ends,
 * inside the 1.5 m the pull stops at, one 3 m beyond and one 8 m to the side. The near one is left where it stands and
 * counts as the pulled one does; the far one does not.
 */
bool FCataclysmSingularityArrivalPullTest::RunTest(const FString&)
{
	using namespace CataclysmSingularityTreeTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	const FSingularityMover Mover(World);
	Mover.Holds({{FName(UCataclysmMovementSkill::PullsNearbyOnArrivalStat), {SingularityRow(1.0f)}}});
	ACataclysmEnemyCharacter* Near = SingularityEnemy(World, SingularityAt(7.0f));
	ACataclysmEnemyCharacter* Pulled = SingularityEnemy(World, SingularityAt(11.0f));
	SingularityEnemy(World, SingularityAt(8.0f, -8.0f));
	const FGameplayAbilitySpecHandle Handle =
		Mover.Grant<UCataclysmMovementSkill>(ECataclysmAbilitySlot::Movement, TEXT("Mode=Blink; Range=8"), TEXT("A blink"));
	if (!TestTrue(TEXT("set-up: a movement skill"), Handle.IsValid()))
	{
		return false;
	}
	TestTrue(TEXT("the blink is used"), Mover.System->TryActivateAbility(Handle));
	TestTrue(TEXT("control: it ends 8 m along"), Mover.Actor->GetActorLocation().Equals(SingularityAt(8.0f), 1.0));
	TestTrue(TEXT("control: the near one has not moved"), Near->GetActorLocation().Equals(SingularityAt(7.0f), 0.5));
	TestEqual(TEXT("control: the other was pulled to 1.5 m"),
			  static_cast<float>(FVector::Dist2D(Pulled->GetActorLocation(), Mover.Actor->GetActorLocation())), 150.0f, 1.0f);
	TestEqual(TEXT("both count"), Mover.Moves(), 2);
	return true;
}

// ---------------------------------------------------------------------------
// What a move pays
// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSingularityFervourTest,
	"Cataclysm.SingularityTree.AMoveGeneratesFervourMoreForAnEliteOrStrongerEnemyAndScaledByGeneration",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * With 2 Fervour for each enemy moved and 1.5 more under "Elite or stronger", three points of Greater Mass: a Common enemy
 * pays 2, an Elite 3.5 and a Boss 3.5. With Fervour generated 50% faster a Common one pays 3. THE CONTROL is a character with
 * neither row, whom a move pays nothing.
 */
bool FCataclysmSingularityFervourTest::RunTest(const FString&)
{
	using namespace CataclysmSingularityTreeTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	const FSingularityMover Mover(World);
	float North = 0.0f;
	const auto Pays = [&](int32 RarityStep)
	{
		Mover.SetFervour(0.0f);
		North += 5.0f;
		UCataclysmSkillEffects::ApplyPull(Mover.Actor, SingularityEnemy(World, SingularityAt(8.0f, North), RarityStep), 100.0f);
		return Mover.Fervour();
	};
	TestEqual(TEXT("control: with no row a move pays nothing"), Pays(0), 0.0f);

	const TArray<FCataclysmStatModifier> PerMove = {
		SingularityRow(2.0f), SingularityRow(1.5f, ECataclysmStatCondition::TargetRarityAtLeast, 1.0f)};
	Mover.Holds({{FName(UCataclysmFervour::PerEnemyMovedStat), PerMove}});
	TestEqual(TEXT("a Common enemy pays 2"), Pays(0), 2.0f, 0.001f);
	TestEqual(TEXT("an Elite 3.5"), Pays(1), 3.5f, 0.001f);
	TestEqual(TEXT("and a Boss 3.5"), Pays(ACataclysmEnemyCharacter::FirstBossRarityStep), 3.5f, 0.001f);

	TMap<FName, FCataclysmStatInputs> Lines;
	Lines.Add(FName(UCataclysmFervour::PerEnemyMovedStat)).Modifiers = PerMove;
	FCataclysmStatInputs& Generation = Lines.Add(FName(UCataclysmAbilitySystemComponent::ClassResourceGenerationStat));
	Generation.Base = UCataclysmAbilitySystemComponent::NormalClassResourceGeneration;
	Generation.Modifiers = {
		SingularityRow(50.0f, ECataclysmStatCondition::Always, 0.0f, ECataclysmStatBucket::Increased)};
	Mover.System->SetStatInputs(MoveTemp(Lines));
	TestEqual(TEXT("generated 50% faster, a Common enemy pays 3"), Pays(0), 3.0f, 0.001f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSingularityDecayTest,
	"Cataclysm.SingularityTree.FervourDecaysOnceItsWaitAfterTheLastMoveIsOverAndNotBelowItsFloor",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * A decay of 5 a second after 4 seconds. A character that has moved nobody loses 5 in a second. After a move it loses
 * nothing at 3.9 seconds and 5 at 4.1. The same after `NoteMoveDecayRestarted`, which a hit on a Boss calls. With 2 seconds
 * of Afterglow's stat added: nothing at 5.9 and 5 at 6.1. With a floor of 20 percent, 22 falls to 20 and stays. While a buff
 * that holds Fervour runs, nothing. THE CONTROL is a character with no rate, who loses nothing.
 */
bool FCataclysmSingularityDecayTest::RunTest(const FString&)
{
	using namespace CataclysmSingularityTreeTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	const FSingularityMover Mover(World);
	ACataclysmEnemyCharacter* Enemy = SingularityEnemy(World, SingularityAt(8.0f));
	const FName Rate(UCataclysmFervour::MoveDecayPerSecondStat);
	const FName Grace(UCataclysmFervour::MoveDecayGraceSecondsStat);
	const FName Later(UCataclysmFervour::DecayGraceSecondsStat);
	const FName Floor(UCataclysmFervour::DecayFloorPercentStat);
	const auto InASecond = [&Mover]() { return UCataclysmFervour::MoveDecayStep(Mover.System, 1.0f); };
	Mover.SetFervour(50.0f);
	TestEqual(TEXT("control: with no rate nothing decays"), InASecond(), 0.0f);

	Mover.Holds({{Rate, {SingularityRow(5.0f)}}, {Grace, {SingularityRow(4.0f)}}});
	TestEqual(TEXT("one that has moved nobody loses 5 in a second"), InASecond(), -5.0f, 0.001f);
	UCataclysmSkillEffects::ApplyPull(Mover.Actor, Enemy, 100.0f);
	World->TimeSeconds += 3.9f;
	TestEqual(TEXT("3.9 seconds after a move nothing"), InASecond(), 0.0f);
	World->TimeSeconds += 0.2f;
	TestEqual(TEXT("4.1 seconds after it 5"), InASecond(), -5.0f, 0.001f);
	Mover.System->NoteMoveDecayRestarted();
	World->TimeSeconds += 3.9f;
	TestEqual(TEXT("3.9 seconds after the wait began again nothing"), InASecond(), 0.0f);
	World->TimeSeconds += 0.2f;
	TestEqual(TEXT("4.1 seconds after that 5"), InASecond(), -5.0f, 0.001f);

	Mover.Holds({{Rate, {SingularityRow(5.0f)}}, {Grace, {SingularityRow(4.0f)}}, {Later, {SingularityRow(2.0f)}}});
	Mover.System->NoteMoveDecayRestarted();
	World->TimeSeconds += 5.9f;
	TestEqual(TEXT("with 2 seconds added, nothing at 5.9"), InASecond(), 0.0f);
	World->TimeSeconds += 0.2f;
	TestEqual(TEXT("and 5 at 6.1"), InASecond(), -5.0f, 0.001f);

	Mover.Holds({{Rate, {SingularityRow(5.0f)}}, {Floor, {SingularityRow(20.0f)}}});
	Mover.SetFervour(22.0f);
	TestEqual(TEXT("with a floor of 20 a step of 5 from 22 takes 2"), InASecond(), -2.0f, 0.001f);
	TestEqual(TEXT("and the next nothing"), InASecond(), 0.0f);

	Mover.Holds({{Rate, {SingularityRow(5.0f)}}});
	Mover.SetFervour(50.0f);
	const FGameplayAbilitySpecHandle Handle = Mover.Grant<UCataclysmSelfBuffSkill>(
		ECataclysmAbilitySlot::Support, TEXT("Duration=6; HoldsFervour=1"), TEXT("A buff that holds Fervour"));
	if (!TestTrue(TEXT("set-up: a buff"), Handle.IsValid()))
	{
		return false;
	}
	TestTrue(TEXT("the buff goes up"), Mover.System->TryActivateAbility(Handle));
	TestEqual(TEXT("while a buff that holds Fervour runs, nothing"), InASecond(), 0.0f);
	Mover.System->CancelAbilityHandle(Handle);
	TestEqual(TEXT("and 5 once it has ended"), InASecond(), -5.0f, 0.001f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSingularityPlayerDecayTest,
	"Cataclysm.SingularityTree.APlayersFervourDecaysOnItsOwnStepAndAHitOnABossHoldsItOff",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * A possessed player with the decay of 5 a second after 4 seconds, holding 50. In one second of the world's clock it loses
 * 5 or thereabouts: the step every character runs takes it. A hit on a Common enemy does not start the wait. A hit on a Boss
 * does, and in the next second nothing is lost.
 */
bool FCataclysmSingularityPlayerDecayTest::RunTest(const FString&)
{
	using namespace CataclysmSingularityTreeTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	ACataclysmPlayerState* State = World->SpawnActor<ACataclysmPlayerState>();
	APlayerController* Controller = World->SpawnActor<APlayerController>();
	ACataclysmPlayerCharacter* Player =
		World->SpawnActor<ACataclysmPlayerCharacter>(FVector::ZeroVector, FRotator::ZeroRotator);
	if (!TestTrue(TEXT("set-up: a player"), State && Controller && Player))
	{
		return false;
	}
	Controller->SetPlayerState(State);
	Controller->Possess(Player);
	UCataclysmAbilitySystemComponent* System = State->GetCataclysmAbilitySystemComponent();
	if (!TestNotNull(TEXT("set-up: its ability system"), System))
	{
		return false;
	}
	ACataclysmEnemyCharacter* Common = SingularityEnemy(World, SingularityAt(2.0f));
	ACataclysmEnemyCharacter* Boss =
		SingularityEnemy(World, SingularityAt(-3.0f), ACataclysmEnemyCharacter::FirstBossRarityStep);
	TMap<FName, FCataclysmStatInputs> Lines;
	Lines.Add(FName(UCataclysmFervour::MoveDecayPerSecondStat)).Modifiers = {SingularityRow(5.0f)};
	Lines.Add(FName(UCataclysmFervour::MoveDecayGraceSecondsStat)).Modifiers = {SingularityRow(4.0f)};
	System->SetStatInputs(MoveTemp(Lines));
	const FGameplayAttribute Pool = SingularityResource::GetClassResourceAttribute();
	System->SetNumericAttributeBase(Pool, 50.0f);

	CataclysmTestWorld::RunClock(World, 1.0f);
	const float AfterASecond = System->GetNumericAttribute(Pool);
	TestTrue(FString::Printf(TEXT("in a second the player's own step takes about 5 of 50 (%.2f left)"), AfterASecond),
			 AfterASecond <= 46.5f && AfterASecond >= 43.5f);

	UCataclysmSkillEffects::ApplyHit(Player, Common, 100.0f);
	TestEqual(TEXT("control: a hit on a Common enemy does not start the wait"), System->SecondsSinceMoveDecayRestarted(),
			  -1.0f);
	UCataclysmSkillEffects::ApplyHit(Player, Boss, 100.0f);
	TestEqual(TEXT("a hit on a Boss does"), System->SecondsSinceMoveDecayRestarted(), 0.0f, 0.001f);
	TestEqual(TEXT("and is no move of an enemy"), System->SecondsSinceEnemyMoved(), -1.0f);
	const float Held = System->GetNumericAttribute(Pool);
	CataclysmTestWorld::RunClock(World, 1.0f);
	TestEqual(TEXT("in the next second nothing is lost"), System->GetNumericAttribute(Pool), Held, 0.001f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSingularitySlingshotTest,
	"Cataclysm.SingularityTree.SlingshotTakesThreeTenthsOfASecondOffForEachEnemyMovedAndForFiveInAnyOneSecond",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Slingshot's row by hand. Five enemies moved while the movement skill is ready take nothing off and use nothing of the
 * five. Then it cools for 10 seconds: in the same second five more enemies take 0.3 off each, to 8.5, and a sixth nothing.
 * 1.1 seconds later 7.4 are left and the next enemy takes 0.3 again.
 */
bool FCataclysmSingularitySlingshotTest::RunTest(const FString&)
{
	using namespace CataclysmSingularityTreeTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	const FSingularityMover Mover(World);
	Mover.System->SetPoolActions({SingularitySlingshot()});
	float North = 0.0f;
	const auto MoveAnother = [&]()
	{
		North += 3.0f;
		UCataclysmSkillEffects::ApplyPull(Mover.Actor, SingularityEnemy(World, SingularityAt(8.0f, North)), 50.0f);
	};
	for (int32 Each = 0; Each < 5; ++Each)
	{
		MoveAnother();
	}
	TestEqual(TEXT("control: five enemies were moved"), Mover.Moves(), 5);
	SingularityCoolMovement(Mover.System, 10.0f);
	TestEqual(TEXT("control: the movement skill cools for 10 seconds"), SingularityMovementLeft(Mover.System), 10.0f, 0.01f);

	MoveAnother();
	TestEqual(TEXT("the next enemy takes 0.3 off, for the five before took nothing"), SingularityMovementLeft(Mover.System),
			  9.7f, 0.01f);
	for (int32 Each = 0; Each < 4; ++Each)
	{
		MoveAnother();
	}
	TestEqual(TEXT("five in all take 1.5 off"), SingularityMovementLeft(Mover.System), 8.5f, 0.01f);
	MoveAnother();
	TestEqual(TEXT("a sixth in that second takes nothing"), SingularityMovementLeft(Mover.System), 8.5f, 0.01f);
	TestEqual(TEXT("control: though it was moved"), Mover.Moves(), 11);

	World->TimeSeconds += 1.1f;
	TestEqual(TEXT("control: 1.1 seconds later 7.4 are left"), SingularityMovementLeft(Mover.System), 7.4f, 0.01f);
	MoveAnother();
	TestEqual(TEXT("and the next enemy takes 0.3 again"), SingularityMovementLeft(Mover.System), 7.1f, 0.01f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSingularityHealTest,
	"Cataclysm.SingularityTree.EachEnemyMovedHealsAShareOfMaximumHealthAndTheSameEnemyOnceASecond",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Everything Feeds It at its 6 points, by hand: 0.3% of maximum health, which is 3 of 1,000. From 500, one enemy moved
 * heals to 503, the same one moved again in that second heals nothing, another heals to 506, and 1.1 seconds later the
 * first heals again, to 509.
 */
bool FCataclysmSingularityHealTest::RunTest(const FString&)
{
	using namespace CataclysmSingularityTreeTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	const FSingularityMover Mover(World);
	FCataclysmPoolAction Heal = SingularityOnMove(TEXT("SingularityTest:everything_feeds_it"), 0.05f * 6.0f);
	Heal.Pool = FName(TEXT("health"));
	Mover.System->SetPoolActions({Heal});
	Mover.Set(SingularityVital::GetHealthAttribute(), 500.0f);
	const auto Health = [&Mover]()
	{
		return Mover.System->GetNumericAttribute(SingularityVital::GetHealthAttribute());
	};
	ACataclysmEnemyCharacter* One = SingularityEnemy(World, SingularityAt(8.0f));
	ACataclysmEnemyCharacter* Another = SingularityEnemy(World, SingularityAt(8.0f, 4.0f));

	UCataclysmSkillEffects::ApplyPull(Mover.Actor, One, 50.0f);
	TestEqual(TEXT("one enemy moved heals 3"), Health(), 503.0f, 0.01f);
	UCataclysmSkillEffects::ApplyKnockback(Mover.Actor, One, 50.0f);
	TestEqual(TEXT("the same enemy moved again in that second heals nothing"), Health(), 503.0f, 0.01f);
	UCataclysmSkillEffects::ApplyPull(Mover.Actor, Another, 50.0f);
	TestEqual(TEXT("another heals 3 of its own"), Health(), 506.0f, 0.01f);
	World->TimeSeconds += 1.1f;
	UCataclysmSkillEffects::ApplyPull(Mover.Actor, One, 50.0f);
	TestEqual(TEXT("and the first heals again once its second is over"), Health(), 509.0f, 0.01f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSingularityRowsOwnPushTest,
	"Cataclysm.SingularityTree.AnEnemyARowsOwnActionMovesCountsAndItsEventIsRaisedOnceThatRowHasActed",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * A row that knocks the enemy back 3 m on `hit_dealt`, and one that pays a point of Fervour on `enemy_moved`. Raising
 * `hit_dealt` moves the enemy inside that event, and the point is paid once it is over: an event raised inside another one
 * reaches no row. AND IT ENDS: with a third row that knocks the enemy back again on `enemy_moved`, that push is the same
 * enemy's second in the second, so it raises nothing. THE CONTROL is the first row alone, which pays nothing.
 */
bool FCataclysmSingularityRowsOwnPushTest::RunTest(const FString&)
{
	using namespace CataclysmSingularityTreeTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	const FSingularityMover Mover(World);
	FCataclysmPoolAction OnMove = SingularityOnMove(TEXT("SingularityTest:push_on_a_move"), 3.0f);
	OnMove.bKnockBackTarget = true;
	FCataclysmPoolAction OnHit = OnMove;
	OnHit.Event = FName(TEXT("hit_dealt"));
	OnHit.TriggerKey = OnHit.ResetKey = FName(TEXT("SingularityTest:push_on_a_hit"));
	const auto HitAnother = [&](float North)
	{
		ACataclysmEnemyCharacter* Enemy = SingularityEnemy(World, SingularityAt(4.0f, North));
		const FVector Stood = Enemy->GetActorLocation();
		Mover.System->ActOnEvent(FName(TEXT("hit_dealt")), nullptr, 0.0f, /*bLanded=*/true, Enemy);
		return static_cast<float>(FVector::Dist2D(Enemy->GetActorLocation(), Stood));
	};

	Mover.System->SetPoolActions({OnHit});
	TestEqual(TEXT("control: the row on a hit pushes the enemy 3 m"), HitAnother(0.0f), 300.0f, 1.0f);
	TestEqual(TEXT("control: with no row on a move no Fervour is paid"), Mover.Fervour(), 0.0f);
	TestEqual(TEXT("and the move raised its event once"), Mover.Moves(), 1);

	Mover.System->SetPoolActions({OnHit, SingularityPointOnMove()});
	TestEqual(TEXT("with one the enemy is pushed as before"), HitAnother(10.0f), 300.0f, 1.0f);
	TestEqual(TEXT("and the move pays its point"), Mover.Fervour(), 1.0f, 0.001f);
	TestEqual(TEXT("for one event more"), Mover.Moves(), 2);

	Mover.System->SetPoolActions({OnHit, OnMove, SingularityPointOnMove()});
	TestEqual(TEXT("a row that pushes on a move pushes it on, half as far"), HitAnother(20.0f), 450.0f, 1.0f);
	TestEqual(TEXT("and that push pays nothing more"), Mover.Fervour(), 2.0f, 0.001f);
	TestEqual(TEXT("for it raises no event"), Mover.Moves(), 3);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSingularityConditionTest,
	"Cataclysm.SingularityTree.ForFourSecondsAfterYouMoveAnEnemyIsCountedFromTheLastMove",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * `seconds_after_enemy_moved` at 4: its name is known; it holds at nought and at 4 seconds, and refuses at 4.1, for a
 * character that never moved an enemy and for one that has only crowd control to its name, a stun say. Then in play, with
 * 100 movement speed and 10 percent more under it: 100 before any move, 110 after one, and 110 still 3.9 seconds after a
 * second move of the same enemy that paid nothing, 4.4 after the first; 100 a moment later.
 */
bool FCataclysmSingularityConditionTest::RunTest(const FString&)
{
	using namespace CataclysmSingularityTreeTest;
	using FPipeline = UCataclysmStatPipeline;
	constexpr ECataclysmStatCondition Window = ECataclysmStatCondition::WithinSecondsOfEnemyMoved;
	ECataclysmStatCondition Named = ECataclysmStatCondition::Always;
	TestTrue(TEXT("the name is known"), FPipeline::ConditionNamed(TEXT("seconds_after_enemy_moved"), Named));
	TestEqual(TEXT("and names this window"), static_cast<int32>(Named), static_cast<int32>(Window));
	const auto At = [](float Seconds)
	{
		FCataclysmStatConditions State;
		State.SecondsSinceEnemyMoved = Seconds;
		return State;
	};
	TestTrue(TEXT("it holds on the instant"), FPipeline::ConditionHolds(Window, 4.0f, At(0.0f)));
	TestTrue(TEXT("and at exactly 4 seconds"), FPipeline::ConditionHolds(Window, 4.0f, At(4.0f)));
	TestFalse(TEXT("and not at 4.1"), FPipeline::ConditionHolds(Window, 4.0f, At(4.1f)));
	TestFalse(TEXT("nor for a character that never moved an enemy"), FPipeline::ConditionHolds(Window, 4.0f, At(-1.0f)));
	FCataclysmStatConditions CrowdControlOnly;
	CrowdControlOnly.SecondsSinceCrowdControl = 0.0f;
	TestFalse(TEXT("and crowd control alone is no move"), FPipeline::ConditionHolds(Window, 4.0f, CrowdControlOnly));

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const FSingularityMover Mover(World);
	ACataclysmEnemyCharacter* Enemy = SingularityEnemy(World, SingularityAt(8.0f));
	const FName Speed(TEXT("movement_speed"));
	TMap<FName, FCataclysmStatInputs> Lines;
	Lines.Add(Speed).Base = 100.0f;
	Lines[Speed].Modifiers = {SingularityRow(10.0f, Window, 4.0f, ECataclysmStatBucket::Increased)};
	Mover.System->SetStatInputs(MoveTemp(Lines));
	const auto SpeedNow = [&]() { return Mover.System->StatForSkill(Speed, FGameplayTagContainer(), 0.0f); };
	TestEqual(TEXT("100 before any move"), SpeedNow(), 100.0f, 0.01f);
	UCataclysmSkillEffects::ApplyPull(Mover.Actor, Enemy, 100.0f);
	TestEqual(TEXT("110 after one"), SpeedNow(), 110.0f, 0.01f);
	World->TimeSeconds += 0.5f;
	UCataclysmSkillEffects::ApplyPull(Mover.Actor, Enemy, 100.0f);
	TestEqual(TEXT("control: the second move paid nothing"), Mover.Moves(), 1);
	World->TimeSeconds += 3.9f;
	TestEqual(TEXT("still 110, 4.4 seconds after the first and 3.9 after the last"), SpeedNow(), 110.0f, 0.01f);
	World->TimeSeconds += 0.2f;
	TestEqual(TEXT("and 100 at 4.1"), SpeedNow(), 100.0f, 0.01f);
	return true;
}

#endif // WITH_AUTOMATION_TESTS
