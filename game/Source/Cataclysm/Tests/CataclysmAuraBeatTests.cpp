// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmClassResourceAttributeSet.h"
#include "AbilitySystem/CataclysmCombatAttributeSet.h"
#include "AbilitySystem/CataclysmResistanceAttributeSet.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmSkillShape.h"
#include "AbilitySystem/CataclysmSkillSlots.h"
#include "AbilitySystem/CataclysmSkillTemplates.h"
#include "AbilitySystem/CataclysmStatPipeline.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "Components/SphereComponent.h"
#include "Engine/World.h"
#include "Misc/ScopeExit.h"
#include "Tests/CataclysmTestWorld.h"
#include "TimerManager.h"

/**
 * An aura's beat strikes a few enemies in each frame and all of them within a tenth of a second. Issue #3032. See
 * `UCataclysmAuraSkill::StrikeOfTheBeat`.
 *
 * THE CLOCK HERE TELLS THE WORLD HOW LONG A FRAME IS, which `CataclysmTestWorld::RunClock` does not. A world whose frames
 * have no length is struck in one go, so every older test of an aura reads what it always read.
 */
namespace CataclysmAuraBeatTest
{
	constexpr float Metre = 100.0f;
	constexpr float Frame = 1.0f / 60.0f;
	constexpr float FullHealth = 100000.0f;

	/** An actor a sphere search finds, with the sets a blow reads. It belongs to no team, so it is hostile to every other. */
	struct FBeatFighter
	{
		FBeatFighter(UWorld* World, const FVector& Where)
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

			AbilitySystem = NewObject<UCataclysmAbilitySystemComponent>(Actor);
			AbilitySystem->RegisterComponent();
			AbilitySystem->AddAttributeSetSubobject(NewObject<UCataclysmVitalAttributeSet>(Actor));
			AbilitySystem->AddAttributeSetSubobject(NewObject<UCataclysmCombatAttributeSet>(Actor));
			AbilitySystem->AddAttributeSetSubobject(NewObject<UCataclysmClassResourceAttributeSet>(Actor));
			AbilitySystem->AddAttributeSetSubobject(NewObject<UCataclysmResistanceAttributeSet>(Actor));
			AbilitySystem->InitAbilityActorInfo(Actor, Actor);
			Set(UCataclysmVitalAttributeSet::GetMaxHealthAttribute(), FullHealth);
			Set(UCataclysmVitalAttributeSet::GetHealthAttribute(), FullHealth);
			Set(UCataclysmVitalAttributeSet::GetMaxManaAttribute(), 10000.0f);
			Set(UCataclysmVitalAttributeSet::GetManaAttribute(), 10000.0f);
			Set(UCataclysmCombatAttributeSet::GetAttackDamageAttribute(), 100.0f);
		}

		void Set(const FGameplayAttribute& Attribute, float Value) const
		{
			AbilitySystem->SetNumericAttributeBase(Attribute, Value);
		}

		float Lost() const
		{
			return FullHealth
				- AbilitySystem->GetNumericAttribute(UCataclysmVitalAttributeSet::GetHealthAttribute());
		}

		AActor* Actor = nullptr;
		UCataclysmAbilitySystemComponent* AbilitySystem = nullptr;
	};

	/** A holder with an aura of 8 metres that beats once a second, and `Count` enemies, each further out than the last. */
	struct FBeatScene
	{
		FBeatScene(UWorld* InWorld, int32 Count) : World(InWorld), Holder(InWorld, FVector::ZeroVector)
		{
			for (int32 Index = 0; Index < Count; ++Index)
			{
				const float Around = 2.4f * Index;
				const float Out = (1.0f + 0.25f * Index) * Metre;
				Enemies.Emplace(World, FVector(Out * FMath::Cos(Around), Out * FMath::Sin(Around), 0.0f));
			}

			// THE FURTHER THE COUNT IS FROM ALL OF THEM, THE LESS EACH BLOW DEALS: 10% more for each enemy the attack
			// struck beyond the first, so a beat that counted as four attacks would show in every figure.
			FCataclysmStatModifier PerEnemy;
			PerEnemy.Bucket = ECataclysmStatBucket::Increased;
			PerEnemy.Source = ECataclysmModifierSource::PassiveKeystone;
			PerEnemy.Value = 10.0f;
			PerEnemy.Scale = ECataclysmStatScale::PerEnemyStruckTogetherBeyondTheFirst;
			PerEnemy.ScaleStep = 1.0f;
			FCataclysmStatInputs Line;
			Line.Base = 0.0f;
			Line.Modifiers.Add(PerEnemy);
			TMap<FName, FCataclysmStatInputs> Stats;
			Stats.Add(FName(TEXT("attack_damage")), Line);
			Holder.AbilitySystem->SetStatInputs(MoveTemp(Stats));
			// A FULL POOL OF FERVOUR, which an attack that begins with it remembers until it ends.
			Holder.Set(UCataclysmClassResourceAttributeSet::GetMaxClassResourceAttribute(), 100.0f);
			Holder.Set(UCataclysmClassResourceAttributeSet::GetClassResourceAttribute(), 100.0f);

			Handle = Holder.AbilitySystem->GiveAbilityInSlot(
				UCataclysmAuraSkill::StaticClass(), ECataclysmAbilitySlot::Aura, /*Level=*/100, Holder.Actor);
			FGameplayAbilitySpec* Spec =
				Handle.IsValid() ? Holder.AbilitySystem->FindAbilitySpecFromHandle(Handle) : nullptr;
			Aura = Spec ? Cast<UCataclysmAuraSkill>(Spec->GetPrimaryInstance()) : nullptr;
			if (Aura)
			{
				Aura->SkillName = TEXT("Test Aura");
				Aura->Params = UCataclysmSkillShapes::ParseParams(TEXT("Radius=8; Interval=1"));
				Aura->SkillTags =
					UCataclysmSkillShapes::TagsFromCell(TEXT("Element.Demonic, Type.AOE.Aura, Slot.Aura"));
				Aura->DamagePercentOverride = 50.0f;
				Aura->FervourCostOverride = 0.0f;
			}
		}

		bool SwitchOn() const
		{
			return Aura && Holder.AbilitySystem->TryActivateAbility(Handle, /*bAllowRemoteActivation=*/false);
		}

		void OneFrame() const
		{
			++GFrameCounter;
			World->DeltaTimeSeconds = Frame;
			World->TimeSeconds += Frame;
			World->GetTimerManager().Tick(Frame);
		}

		/** Frames until the beat strikes somebody, at most a second and a quarter of them. */
		bool ToTheFirstBlows() const
		{
			for (int32 Each = 0; Each < 75 && StruckSoFar() == 0; ++Each)
			{
				OneFrame();
			}
			return StruckSoFar() > 0;
		}

		int32 StruckSoFar() const
		{
			int32 Struck = 0;
			for (const FBeatFighter& Enemy : Enemies)
			{
				Struck += Enemy.Lost() > 0.0f ? 1 : 0;
			}
			return Struck;
		}

		UWorld* World = nullptr;
		FBeatFighter Holder;
		TArray<FBeatFighter> Enemies;
		FGameplayAbilitySpecHandle Handle;
		UCataclysmAuraSkill* Aura = nullptr;
	};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmAuraBeatIsSpreadTest,
	"Cataclysm.AuraBeat.TwentyEnemiesAreStruckSixAFrameNearestFirstAndForWhatOneBlowOfTwentyDeals",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Twenty enemies: six in the beat's frame, the six nearest, then twelve, eighteen and twenty. Every one of them loses the
 * same. THE CONTROL is `Pulse`, which strikes all twenty in one call: it takes the same again from each. Between two frames
 * the character is not in an attack, so another skill's blow does not read this one's.
 */
bool FCataclysmAuraBeatIsSpreadTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmAuraBeatTest;

	UWorld* World = UWorld::CreateWorld(EWorldType::Game, /*bInformEngineOfWorld=*/false);
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCritical(100.0f);

	FBeatScene Scene(World, 20);
	if (!TestTrue(TEXT("set-up: the aura is on"), Scene.SwitchOn())
		|| !TestTrue(TEXT("set-up: its first beat strikes somebody"), Scene.ToTheFirstBlows()))
	{
		return false;
	}

	TestEqual(TEXT("THE BEAT'S FRAME STRIKES SIX"), Scene.StruckSoFar(), 6);
	for (int32 Index = 0; Index < 6; ++Index)
	{
		TestTrue(FString::Printf(TEXT("and they are the nearest: number %d"), Index), Scene.Enemies[Index].Lost() > 0.0f);
	}
	TestTrue(TEXT("the beat goes on"), Scene.Aura->IsStriking());
	TestTrue(TEXT("set-up: the pool of Fervour is full"), Scene.Holder.AbilitySystem->IsClassResourceFull());
	TestFalse(TEXT("between two frames the character is in no attack"),
			  Scene.Holder.AbilitySystem->AttackBeganAtFullFervour());
	TestEqual(TEXT("and the beat is not counted before its last blow"), Scene.Aura->Pulses, 0);
	const int32 Use = Scene.Aura->UseNumber;
	TestTrue(TEXT("what asks about all a use struck is told to wait"), Scene.Holder.AbilitySystem->IsUseStillStriking(Use));

	Scene.OneFrame();
	TestEqual(TEXT("the next frame makes twelve"), Scene.StruckSoFar(), 12);
	Scene.OneFrame();
	TestEqual(TEXT("the next eighteen"), Scene.StruckSoFar(), 18);
	Scene.OneFrame();
	TestEqual(TEXT("and the next all twenty"), Scene.StruckSoFar(), 20);
	TestFalse(TEXT("then the beat is over"), Scene.Aura->IsStriking());
	TestFalse(TEXT("and nothing waits for it any more"), Scene.Holder.AbilitySystem->IsAnyUseStillStriking());
	TestEqual(TEXT("and counted once"), Scene.Aura->Pulses, 1);

	TArray<float> Spread;
	for (const FBeatFighter& Enemy : Scene.Enemies)
	{
		Spread.Add(Enemy.Lost());
	}
	TestEqual(TEXT("CONTROL: a beat struck in one go finds all twenty"), Scene.Aura->Pulse(), 20);
	for (int32 Index = 0; Index < Scene.Enemies.Num(); ++Index)
	{
		TestEqual(FString::Printf(TEXT("the last and the first lose the same: number %d"), Index), Spread[Index], Spread[0],
				  0.05f);
		TestEqual(FString::Printf(TEXT("and as much as in one go: number %d"), Index),
				  Scene.Enemies[Index].Lost() - Spread[Index], Spread[Index], 0.05f);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmAuraBeatEndsTest,
	"Cataclysm.AuraBeat.AnAuraThatEndsBetweenTwoFramesStrikesWhoeverIsLeftAtOnce",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** Switched off after the first six, it strikes the other fourteen before it is off, each once. */
bool FCataclysmAuraBeatEndsTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmAuraBeatTest;

	UWorld* World = UWorld::CreateWorld(EWorldType::Game, /*bInformEngineOfWorld=*/false);
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCritical(100.0f);

	FBeatScene Scene(World, 20);
	if (!TestTrue(TEXT("set-up: the aura is on"), Scene.SwitchOn())
		|| !TestTrue(TEXT("set-up: its first beat strikes somebody"), Scene.ToTheFirstBlows())
		|| !TestEqual(TEXT("set-up: six of them"), Scene.StruckSoFar(), 6))
	{
		return false;
	}

	Scene.Holder.AbilitySystem->CancelAbilityHandle(Scene.Handle);
	TestFalse(TEXT("the aura is off"), Scene.Aura->IsActive());
	TestEqual(TEXT("AND ALL TWENTY ARE STRUCK"), Scene.StruckSoFar(), 20);
	TestFalse(TEXT("and nothing waits for the beat any more"), Scene.Holder.AbilitySystem->IsAnyUseStillStriking());
	const float First = Scene.Enemies[0].Lost();
	for (int32 Each = 0; Each < 75; ++Each)
	{
		Scene.OneFrame();
	}
	for (const FBeatFighter& Enemy : Scene.Enemies)
	{
		TestEqual(TEXT("each once, and none again afterwards"), Enemy.Lost(), First, 0.05f);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmAuraBeatLeavesOutTheDeadTest,
	"Cataclysm.AuraBeat.AnEnemyThatDiesBetweenTwoFramesIsNotStruckAndTheOthersAre",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** The last of twenty dies and the one before it is destroyed after the first six are struck. The other eighteen are struck. */
bool FCataclysmAuraBeatLeavesOutTheDeadTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmAuraBeatTest;

	UWorld* World = UWorld::CreateWorld(EWorldType::Game, /*bInformEngineOfWorld=*/false);
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCritical(100.0f);

	FBeatScene Scene(World, 20);
	if (!TestTrue(TEXT("set-up: the aura is on"), Scene.SwitchOn())
		|| !TestTrue(TEXT("set-up: its first beat strikes somebody"), Scene.ToTheFirstBlows()))
	{
		return false;
	}

	UCataclysmSkillEffects::MarkDead(Scene.Enemies[19].Actor);
	Scene.Enemies[18].Actor->Destroy();
	for (int32 Each = 0; Each < 6; ++Each)
	{
		Scene.OneFrame();
	}
	TestFalse(TEXT("the beat is over"), Scene.Aura->IsStriking());
	TestEqual(TEXT("the dead one lost nothing"), Scene.Enemies[19].Lost(), 0.0f, 0.001f);
	for (int32 Index = 0; Index < 18; ++Index)
	{
		TestTrue(FString::Printf(TEXT("the others are struck: number %d"), Index), Scene.Enemies[Index].Lost() > 0.0f);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmAuraBeatOfNobodyTest,
	"Cataclysm.AuraBeat.ABeatWithNobodyInsideIsOverInItsOwnFrame",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** With nobody near, each beat is counted in the frame it is made in, whether the world says how long a frame is or not. */
bool FCataclysmAuraBeatOfNobodyTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmAuraBeatTest;

	UWorld* World = UWorld::CreateWorld(EWorldType::Game, /*bInformEngineOfWorld=*/false);
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	FBeatScene Scene(World, 0);
	if (!TestTrue(TEXT("set-up: the aura is on"), Scene.SwitchOn()))
	{
		return false;
	}
	CataclysmTestWorld::RunClock(World, 1.5f);
	TestEqual(TEXT("frames with no length: one beat made"), Scene.Aura->PulsesMade, 1);
	TestEqual(TEXT("and counted"), Scene.Aura->Pulses, 1);
	TestFalse(TEXT("and over"), Scene.Aura->IsStriking());
	for (int32 Each = 0; Each < 60; ++Each)
	{
		Scene.OneFrame();
		TestEqual(TEXT("each beat is counted in the frame it is made in"), Scene.Aura->Pulses, Scene.Aura->PulsesMade);
	}
	TestEqual(TEXT("a second one was made"), Scene.Aura->PulsesMade, 2);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmAuraBeatStrikesAFrameTest,
	"Cataclysm.AuraBeat.TheBlowsOfAFrameAreAtLeastSixAndAllAreDealtWithinATenthOfASecond",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** For crowds of 1 to 200 at 20 to 240 frames a second: never fewer than six while six are left, and none left late. */
bool FCataclysmAuraBeatStrikesAFrameTest::RunTest(const FString& Parameters)
{
	using Aura = UCataclysmAuraSkill;
	TestEqual(TEXT("20 enemies at 60 frames a second: six in the first frame"), Aura::StrikesThisFrame(20, 0.0f, 1 / 60.0f), 6);
	TestEqual(TEXT("42 as well"), Aura::StrikesThisFrame(42, 0.0f, 1 / 60.0f), 6);
	TestEqual(TEXT("70 of them: ten"), Aura::StrikesThisFrame(70, 0.0f, 1 / 60.0f), 10);
	TestTrue(TEXT("a frame with no length strikes them all"), Aura::StrikesThisFrame(20, 0.0f, 0.0f) >= 20);

	for (const int32 FramesASecond : {20, 30, 60, 144, 240})
	{
		const float Long = 1.0f / FramesASecond;
		for (const int32 Crowd : {1, 6, 7, 20, 43, 200})
		{
			int32 Left = Crowd;
			float Since = 0.0f;
			float LastBlowAt = 0.0f;
			while (Left > 0 && Since < 1.0f)
			{
				const int32 Now = Aura::StrikesThisFrame(Left, Since, Long);
				TestTrue(TEXT("at least six while six are left"), Now >= FMath::Min(Left, 6));
				Left -= Now;
				LastBlowAt = Since;
				Since += Long;
			}
			TestTrue(FString::Printf(TEXT("%d enemies at %d frames a second: the last blow after %.4f s"), Crowd,
									 FramesASecond, LastBlowAt),
					 Left <= 0 && LastBlowAt <= Aura::BeatIsOverWithinSeconds + 0.001f);
		}
	}
	return true;
}

#endif // WITH_AUTOMATION_TESTS
