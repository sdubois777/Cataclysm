// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmTeams.h"
#include "Character/CataclysmBruteCharacter.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "Character/CataclysmEnemyController.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "Misc/ScopeExit.h"
#include "Tests/CataclysmTestWorld.h"

/**
 * WHAT A BRAIN COMMANDS ATTACKS AS OFTEN AS IT IS STATED TO, on average (ruled by the coordinating session, 2026-12-22,
 * for everybody). A brain thinks every quarter second. Until that day the next interval was counted from the thought
 * that made the attack, so 0.80 s between attacks was one second. See `ACataclysmEnemyController::LateByAThought`.
 *
 * THE CLOCK IS MOVED BY HAND, 60 frames a second of uneven length, and a thought runs with the first frame after its
 * time, as in play. Nothing here moves: this world does not tick.
 */
namespace CataclysmAttackPaceTest
{
	constexpr double FrameSeconds = 1.0 / 60.0;

	/** The clock and the brain's thoughts. */
	struct FPacedBrain
	{
		UWorld* World = nullptr;
		ACataclysmEnemyController* Brain = nullptr;
		int32 Frame = 0;
		double NextThought = 0.0;
		double Began = 0.0;

		/** One frame: the clock, a wind-up that is due, and a thought when its quarter second has come. */
		void OneFrame()
		{
			++GFrameCounter;
			++Frame;
			// UP TO 4 MS LATER THAN AN EVEN FRAME, and never the same twice running.
			const double Uneven = 0.004 * FMath::Frac(Frame * 0.618);
			World->TimeSeconds = Began + Frame * FrameSeconds + Uneven;
			World->DeltaTimeSeconds = static_cast<float>(FrameSeconds);
			Brain->LandWindUpIfDue();
			if (World->TimeSeconds - Began >= NextThought)
			{
				Brain->Think();
				NextThought += ACataclysmEnemyController::ThinkIntervalSeconds;
			}
		}
	};

	/** Somebody of the players' team with a great deal of health, who does no harm. */
	ACataclysmEnemyCharacter* PunchedAt(UWorld* World, const FVector& Where)
	{
		ACataclysmEnemyCharacter* Made =
			World->SpawnActor<ACataclysmEnemyCharacter>(Where + FVector(2000.0f, 0.0f, 0.0f), FRotator::ZeroRotator);
		if (Made)
		{
			Made->SetGenericTeamId(UCataclysmTeams::IdFor(ECataclysmTeam::Players));
			Made->SetHealth(10000000.0f);
			Made->SetAttackDamage(0.0f);
			Made->SetActorLocation(Where);
		}
		return Made;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmOrdinaryAttackPaceTest,
	"Cataclysm.AttackPace.TheTimeBetweenTwoOrdinaryAttacksIsTheStatedOneOnAverage",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Five stated intervals, ninety seconds each. The average time between two attacks is within 1% of the stated one, and no
 * single one is more than a thought and a frame away from it. AND NO ATTACK IS OWED: after five seconds in which the
 * brain did not think, it attacks once, and not again before the whole interval.
 */
bool FCataclysmOrdinaryAttackPaceTest::RunTest(const FString&)
{
	using namespace CataclysmAttackPaceTest;

	for (const float Stated : {0.8f, 1.0f, 1.1f, 1.5f, 2.0f})
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!TestNotNull(TEXT("a world"), World))
		{
			return false;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(false); };
		ACataclysmEnemyCharacter* Attacker =
			World->SpawnActor<ACataclysmEnemyCharacter>(FVector::ZeroVector, FRotator::ZeroRotator);
		ACataclysmEnemyCharacter* Struck = PunchedAt(World, FVector(100.0f, 0.0f, 0.0f));
		FPacedBrain Paced;
		Paced.World = World;
		Paced.Brain = Attacker ? Cast<ACataclysmEnemyController>(Attacker->GetController()) : nullptr;
		Paced.Began = World->GetTimeSeconds();
		if (!TestTrue(TEXT("set-up: an attacker with a brain, and somebody to strike"), Paced.Brain && Struck))
		{
			return false;
		}
		Attacker->SetGenericTeamId(UCataclysmTeams::IdFor(ECataclysmTeam::Monsters));
		Attacker->SetHealth(1000.0f);
		Attacker->SetAttackDamage(1.0f);
		Attacker->AttackIntervalSeconds = Stated;
		if (!TestEqual(TEXT("set-up: it attacks that often"), Attacker->SecondsBetweenAttacks(), Stated, 0.0001f))
		{
			return false;
		}

		TArray<double> At;
		const auto RunFrames = [&](int32 Frames)
		{
			for (int32 Each = 0; Each < Frames; ++Each)
			{
				const int32 Before = Paced.Brain->AttacksOrdered;
				Paced.OneFrame();
				if (Paced.Brain->AttacksOrdered != Before)
				{
					At.Add(World->TimeSeconds);
				}
			}
		};
		RunFrames(90 * 60);
		if (!TestTrue(TEXT("set-up: it attacks again and again"), At.Num() > 10))
		{
			return false;
		}
		double Shortest = TNumericLimits<double>::Max();
		double Longest = 0.0;
		for (int32 Index = 1; Index < At.Num(); ++Index)
		{
			Shortest = FMath::Min(Shortest, At[Index] - At[Index - 1]);
			Longest = FMath::Max(Longest, At[Index] - At[Index - 1]);
		}
		const double Average = (At.Last() - At[0]) / (At.Num() - 1);
		AddInfo(FString::Printf(TEXT("PACE: stated %.2f s, average %.4f s over %d attacks, from %.3f to %.3f s"), Stated,
								Average, At.Num(), Shortest, Longest));
		TestTrue(*FString::Printf(TEXT("THE AVERAGE IS THE STATED %.2f S, within 1%% (%.4f)"), Stated, Average),
				 FMath::Abs(Average - Stated) <= 0.01 * Stated);
		constexpr double AThought = 0.25 + FrameSeconds + 0.005;
		TestTrue(*FString::Printf(TEXT("none is more than a thought away from it (%.3f to %.3f)"), Shortest, Longest),
				 Shortest >= Stated - AThought && Longest <= Stated + AThought);

		// FIVE SECONDS WITH NO THOUGHT AT ALL.
		Paced.Began += 5.0;
		At.Reset();
		RunFrames(4 * 60);
		if (TestTrue(TEXT("after a wait it attacks again"), At.Num() >= 2))
		{
			TestTrue(*FString::Printf(TEXT("AND NO ATTACK IS OWED: the next comes after the whole %.2f s (%.3f)"), Stated,
									  At[1] - At[0]),
					 At[1] - At[0] >= Stated - 0.001);
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmAbilityPaceTest,
	"Cataclysm.AttackPace.AnAbilitysCooldownAndThePauseAfterItAreTheStatedOnesOnAverage",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * A Brute 2 m from its target: near enough to stomp, too near to throw and too far to swing. From one stomp landing to
 * the next is its cooldown and then its wind-up. WITH A COOLDOWN OF 3.1 S the cooldown is what holds it back; WITH ONE OF
 * 0.1 S it is the 1.2 s every attack waits after the one before. Both averages are the stated sums, within 1%.
 */
bool FCataclysmAbilityPaceTest::RunTest(const FString&)
{
	using namespace CataclysmAttackPaceTest;

	IConsoleVariable* Cooldown = IConsoleManager::Get().FindConsoleVariable(TEXT("Cataclysm.Brute.StompCooldown"));
	if (!TestNotNull(TEXT("the stomp's cooldown variable"), Cooldown))
	{
		return false;
	}
	const float Was = Cooldown->GetFloat();
	ON_SCOPE_EXIT { Cooldown->Set(Was, ECVF_SetByConsole); };

	for (const float StatedCooldown : {3.1f, 0.1f})
	{
		Cooldown->Set(StatedCooldown, ECVF_SetByConsole);
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!TestNotNull(TEXT("a world"), World))
		{
			return false;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(false); };
		ACataclysmBruteCharacter* Brute =
			World->SpawnActor<ACataclysmBruteCharacter>(FVector::ZeroVector, FRotator::ZeroRotator);
		const FVector Holds(200.0f, 0.0f, 0.0f);
		ACataclysmEnemyCharacter* Struck = PunchedAt(World, Holds);
		FPacedBrain Paced;
		Paced.World = World;
		Paced.Brain = Brute ? Cast<ACataclysmEnemyController>(Brute->GetController()) : nullptr;
		Paced.Began = World->GetTimeSeconds();
		if (!TestTrue(TEXT("set-up: a Brute with a brain, and somebody to stomp on"), Paced.Brain && Struck))
		{
			return false;
		}
		const FCataclysmEnemyAbility Stomp = Brute->EnemyAbilities()[ACataclysmBruteCharacter::StompAbility];
		const float Interval = Brute->SecondsBetweenAttacks();
		if (!TestEqual(TEXT("set-up: the stomp has that cooldown"), Stomp.CooldownSeconds, StatedCooldown, 0.0001f))
		{
			return false;
		}

		TArray<double> At;
		for (int32 Each = 0; Each < 150 * 60; ++Each)
		{
			const int32 Before = Paced.Brain->AbilitiesUsed;
			Paced.OneFrame();
			if (Paced.Brain->AbilitiesUsed != Before)
			{
				At.Add(World->TimeSeconds);
			}
			// THE STOMP SHOVES IT, and nothing here walks back.
			if (!Struck->GetActorLocation().Equals(Holds, 0.01))
			{
				Struck->SetActorLocation(Holds);
			}
		}
		TestEqual(TEXT("set-up: it never swings"), Paced.Brain->AttacksOrdered, 0);
		if (!TestTrue(TEXT("set-up: it stomps again and again"), At.Num() > 10))
		{
			return false;
		}
		const double Stated = FMath::Max(StatedCooldown, Interval) + Stomp.WindUpSeconds;
		const double Average = (At.Last() - At[0]) / (At.Num() - 1);
		AddInfo(FString::Printf(TEXT("PACE: a stomp each %.3f s stated (cooldown %.2f, interval %.2f, wind-up %.2f), "
									 "average %.4f s over %d"),
								Stated, StatedCooldown, Interval, Stomp.WindUpSeconds, Average, At.Num()));
		TestTrue(*FString::Printf(TEXT("ONE STOMP EACH %.3f S, within 1%% (%.4f)"), Stated, Average),
				 FMath::Abs(Average - Stated) <= 0.01 * Stated);
	}
	return true;
}

#endif // WITH_AUTOMATION_TESTS
