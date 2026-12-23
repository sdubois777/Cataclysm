// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmTargeting.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "AbilitySystemComponent.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "Dungeon/CataclysmDungeonGameMode.h"
#include "Dungeon/CataclysmFloorPopulation.h"
#include "Engine/World.h"
#include "GameplayEffectTypes.h"
#include "Misc/ScopeExit.h"
#include "Tests/CataclysmTestWorld.h"
#include "UObject/UnrealType.h"

/**
 * A creature a dungeon floor places has its starting figures written to its attributes once, and they are the figures it
 * had when every setter wrote them all (2026-12-23). `ACataclysmEnemyCharacter::FFiguresWrittenOnce` is what holds the
 * writes back, and `ACataclysmDungeonGameMode::ApplyDesignedStats` is what uses it.
 */
namespace CataclysmFiguresWrittenOnceTest
{
	/** A creature of this kind, spawned as a floor spawns it, or null. */
	static ACataclysmEnemyCharacter* Spawn(UWorld* World, ECataclysmDungeonCreature Kind, const FVector& Where)
	{
		FActorSpawnParameters Parameters;
		Parameters.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		return World->SpawnActor<ACataclysmEnemyCharacter>(
			ACataclysmDungeonGameMode::ClassFor(Kind), Where, FRotator::ZeroRotator, Parameters);
	}

	/** Every attribute of every set this creature holds, by name: its base value, and its current one. */
	static TMap<FString, TPair<float, float>> EveryAttributeOf(const AActor* Creature)
	{
		TMap<FString, TPair<float, float>> Found;
		const UAbilitySystemComponent* System = UCataclysmTargeting::AbilitySystemOf(Creature);
		if (!System)
		{
			return Found;
		}
		for (const UAttributeSet* Set : System->GetSpawnedAttributes())
		{
			if (!Set)
			{
				continue;
			}
			for (TFieldIterator<FProperty> It(Set->GetClass()); It; ++It)
			{
				if (FGameplayAttribute::IsGameplayAttributeDataProperty(*It))
				{
					const FGameplayAttribute Attribute(*It);
					Found.Add(FString::Printf(TEXT("%s.%s"), *Set->GetClass()->GetName(), *It->GetName()),
							  TPair<float, float>(System->GetNumericAttributeBase(Attribute),
												  System->GetNumericAttribute(Attribute)));
				}
			}
		}
		return Found;
	}
}

/**
 * EVERY KIND A FLOOR PLACES, AT THREE RUNGS, AGAINST ITS TWIN BUILT THE OLD WAY: the same figures and the same drawn
 * modifiers, set one setter after the other with nothing held back, each of which writes every attribute at once. Every
 * attribute of every set the two hold is the same, base and current.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmFiguresWrittenOnceAreTheSame,
	"Cataclysm.FiguresWrittenOnce.EveryKindAFloorPlacesHoldsWhatItHeldWhenEverySetterWroteItAll",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmFiguresWrittenOnceAreTheSame::RunTest(const FString& Parameters)
{
	using namespace CataclysmFiguresWrittenOnceTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const ACataclysmDungeonGameMode* Mode = World->SpawnActor<ACataclysmDungeonGameMode>();
	if (!TestNotNull(TEXT("a dungeon game mode"), Mode))
	{
		return false;
	}

	int32 Kinds = 0;
	int32 WithModifiers = 0;
	for (int32 Number = 0; Number < static_cast<int32>(ECataclysmDungeonCreature::Count); ++Number)
	{
		const ECataclysmDungeonCreature Kind = static_cast<ECataclysmDungeonCreature>(Number);
		++Kinds;
		for (const int32 Rung : {0, 2, 4})
		{
			const FString Name =
				FString::Printf(TEXT("%s at rung %d"), CataclysmDungeonCreatureName(Kind), Rung);
			ACataclysmEnemyCharacter* Placed = Spawn(World, Kind, FVector(3000.0f * Number, 0.0f, 0.0f));
			ACataclysmEnemyCharacter* Twin = Spawn(World, Kind, FVector(3000.0f * Number, 5000.0f, 0.0f));
			if (!TestNotNull(*(Name + TEXT(": set-up: it is placed")), Placed)
				|| !TestNotNull(*(Name + TEXT(": set-up: its twin is made")), Twin))
			{
				return false;
			}
			Placed->SetModifierSeedForTests(100 * (Number + 1) + Rung);
			Mode->ApplyDesignedStats(Placed, Kind, Rung);
			TestEqual(Name + TEXT(": set-up: it stands at the rung asked for"), Placed->RarityStep, Rung);
			WithModifiers += Placed->ModifierRows.IsEmpty() ? 0 : 1;

			// THE TWIN, IN THE ORDER A FLOOR SETS THEM, each setter writing every attribute.
			Twin->DamageType = Placed->DamageType;
			Twin->SetRarityStep(Rung);
			Twin->SetHealth(Placed->GetStartingMaxHealth());
			Twin->SetAttackDamage(Placed->GetStartingAttackDamage());
			Twin->SetArmour(Placed->GetStartingArmour());
			Twin->ModifierRows = Placed->ModifierRows;
			Twin->ApplyStartingAttributes(TEXT("the twin's drawn modifiers"));

			const TMap<FString, TPair<float, float>> Has = EveryAttributeOf(Placed);
			const TMap<FString, TPair<float, float>> Had = EveryAttributeOf(Twin);
			TestTrue(FString::Printf(TEXT("%s: set-up: there are at least twenty attributes to compare (%d)"), *Name,
									 Has.Num()), Has.Num() >= 20);
			TestEqual(Name + TEXT(": set-up: both hold the same attributes"), Has.Num(), Had.Num());
			for (const TPair<FString, TPair<float, float>>& One : Has)
			{
				const TPair<float, float>* Other = Had.Find(One.Key);
				if (!TestNotNull(*(Name + TEXT(": the twin holds ") + One.Key), Other))
				{
					continue;
				}
				TestEqual(FString::Printf(TEXT("**%s: the base of %s**"), *Name, *One.Key), One.Value.Key, Other->Key, 0.0f);
				TestEqual(FString::Printf(TEXT("**%s: %s**"), *Name, *One.Key), One.Value.Value, Other->Value, 0.0f);
			}
			TestTrue(Name + TEXT(": **its health is the one it was built with and not a set's default**"),
					 Has.FindRef(TEXT("CataclysmVitalAttributeSet.MaxHealth")).Key >= Placed->GetStartingMaxHealth() * 0.5f
						 && Placed->GetStartingMaxHealth() > 0.0f);
			Placed->Destroy();
			Twin->Destroy();
		}
	}
	TestTrue(FString::Printf(TEXT("set-up: some of them drew modifiers (%d)"), WithModifiers), WithModifiers >= Kinds);
	return true;
}

/** THE POINT OF IT: a floor's creature with a figure for its armour and a drawn modifier has its maximum health written once. */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmFiguresWrittenOnceCount,
	"Cataclysm.FiguresWrittenOnce.AFloorsCreatureHasItsFiguresWrittenOnceAndNotAfterEverySetter",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmFiguresWrittenOnceCount::RunTest(const FString& Parameters)
{
	using namespace CataclysmFiguresWrittenOnceTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const ACataclysmDungeonGameMode* Mode = World->SpawnActor<ACataclysmDungeonGameMode>();
	ACataclysmEnemyCharacter* Brute = Spawn(World, ECataclysmDungeonCreature::Brute, FVector::ZeroVector);
	UAbilitySystemComponent* System = UCataclysmTargeting::AbilitySystemOf(Brute);
	if (!TestNotNull(TEXT("a dungeon game mode"), Mode) || !TestNotNull(TEXT("a Brute's ability system"), System))
	{
		return false;
	}

	int32 Writes = 0;
	const FGameplayAttribute MaxHealth = UCataclysmVitalAttributeSet::GetMaxHealthAttribute();
	const FDelegateHandle Watching = System->GetGameplayAttributeValueChangeDelegate(MaxHealth).AddLambda(
		[&Writes](const FOnAttributeChangeData&) { ++Writes; });

	Mode->ApplyDesignedStats(Brute, ECataclysmDungeonCreature::Brute, /*FixedRung=*/2);
	TestFalse(TEXT("set-up: it drew modifiers"), Brute->ModifierRows.IsEmpty());
	TestEqual(TEXT("**placed on a floor, its maximum health is written once**"), Writes, 1);

	// CONTROL: this count sees each write, so a setter on its own still writes, and at once.
	Writes = 0;
	Brute->SetArmour(Brute->GetStartingArmour());
	Brute->SetAttackDamage(Brute->GetStartingAttackDamage());
	TestEqual(TEXT("control: two setters called on their own write it twice"), Writes, 2);

	// AND TWO THAT STAND AT THE SAME TIME WRITE WHEN THE LAST HAS GONE.
	Writes = 0;
	{
		const ACataclysmEnemyCharacter::FFiguresWrittenOnce Outer(*Brute);
		{
			const ACataclysmEnemyCharacter::FFiguresWrittenOnce Inner(*Brute);
			Brute->SetHealth(777.0f);
		}
		TestEqual(TEXT("nothing is written while one still stands"), Writes, 0);
	}
	TestEqual(TEXT("and one write as the last goes"), Writes, 1);
	{
		const ACataclysmEnemyCharacter::FFiguresWrittenOnce Unused(*Brute);
	}
	TestEqual(TEXT("one that nothing was asked of writes nothing"), Writes, 1);

	System->GetGameplayAttributeValueChangeDelegate(MaxHealth).Remove(Watching);
	return true;
}

#endif // WITH_AUTOMATION_TESTS
