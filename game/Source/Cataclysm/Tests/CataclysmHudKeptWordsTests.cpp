// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "Engine/World.h"
#include "GameplayTagContainer.h"
#include "Interface/CataclysmStatusLines.h"
#include "Interface/CataclysmTextSizes.h"
#include "Interface/CataclysmTextStretch.h"
#include "Misc/ScopeExit.h"
#include "Tests/CataclysmTestWorld.h"

/**
 * What the heads-up display keeps from one frame to the next, issue #3032: the size of a text it has measured, and the
 * words under a creature's bar.
 */

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmHudTextMeasuredOnceTest,
	"Cataclysm.HudKeptWords.ATextIsMeasuredOnceAtEachSize",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmHudTextMeasuredOnceTest::RunTest(const FString&)
{
	FCataclysmTextSizes Sizes;
	int32 Measured = 0;
	const auto Ask = [&Sizes, &Measured](const TCHAR* Text, float Sized)
	{
		return Sizes.SizeOf(Text, Sized, [&Measured]()
		{
			++Measured;
			return FVector2D(Measured, 10.0 * Measured);
		});
	};

	const FVector2D First = Ask(TEXT("Pyroclasm"), 1.5f);
	TestEqual(TEXT("the first time, the text is measured"), Measured, 1);
	TestEqual(TEXT("and the answer is the measured size"), First, FVector2D(1.0, 10.0));
	TestEqual(TEXT("the second time, the same size is answered"), Ask(TEXT("Pyroclasm"), 1.5f), First);
	TestEqual(TEXT("and nothing was measured for it"), Measured, 1);
	Ask(TEXT("Pyroclasm"), 1.6f);
	TestEqual(TEXT("another size is measured"), Measured, 2);
	Ask(TEXT("PYROCLASM"), 1.5f);
	TestEqual(TEXT("the same letters as capitals are measured, being wider"), Measured, 3);
	Ask(TEXT("Pyroclas"), 1.5f);
	TestEqual(TEXT("and so is a text that is a part of it"), Measured, 4);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmHudRoomReservedOnceTest,
	"Cataclysm.HudTextRoom.TheRoomForALongStretchIsAskedForOnceFromTheLastFramesLetters",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmHudRoomReservedOnceTest::RunTest(const FString&)
{
	FCataclysmTextStretch Stretch;
	Stretch.Count(TEXT("a text before any stretch"));
	TestEqual(TEXT("outside a stretch nothing is asked for"), Stretch.CornersToReserve(), 0);

	// THE FIRST FRAME HAS NOTHING TO GO BY.
	Stretch.Begin();
	Stretch.Count(TEXT("Elite"));
	TestEqual(TEXT("the first frame asks for nothing"), Stretch.CornersToReserve(), 0);
	Stretch.Count(TEXT("Stunned"));
	Stretch.End();
	Stretch.Count(TEXT("a drop's name after it"));

	// TWELVE LETTERS LAST FRAME, AND A QUARTER MORE: fifteen, each nine times with four corners.
	Stretch.Begin();
	TestEqual(TEXT("the second asks for the first one's letters and a quarter more"), Stretch.CornersToReserve(), 15 * 9 * 4);
	Stretch.Count(TEXT("   "));
	TestEqual(TEXT("and asks again until the room is reserved"), Stretch.CornersToReserve(), 15 * 9 * 4);
	Stretch.Reserved();
	TestEqual(TEXT("and then no more"), Stretch.CornersToReserve(), 0);
	Stretch.Count(TEXT("1234567"));
	Stretch.End();
	TestEqual(TEXT("nothing after it either"), Stretch.CornersToReserve(), 0);

	Stretch.Begin();
	TestEqual(TEXT("the third asks by the second one's ten letters"), Stretch.CornersToReserve(), 12 * 9 * 4);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmHudTextSizesBoundedTest,
	"Cataclysm.HudKeptWords.NoMoreSizesAreKeptThanTheMost",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmHudTextSizesBoundedTest::RunTest(const FString&)
{
	FCataclysmTextSizes Sizes;
	int32 Largest = 0;
	for (int32 Figure = 0; Figure < FCataclysmTextSizes::MostKept * 2 + 5; ++Figure)
	{
		const FVector2D Size = Sizes.SizeOf(FString::FromInt(Figure), 1.0f, [Figure]() { return FVector2D(Figure, 1.0); });
		if (Size.X != Figure)
		{
			AddError(FString::Printf(TEXT("the text %d was answered with the size of the text %.0f"), Figure, Size.X));
			return false;
		}
		Largest = FMath::Max(Largest, Sizes.Num());
	}
	TestEqual(TEXT("the most that were ever kept"), Largest, FCataclysmTextSizes::MostKept);
	return true;
}

namespace CataclysmHudKeptWordsTest
{
	ACataclysmEnemyCharacter* CreatureAt(UWorld* World, float X)
	{
		FActorSpawnParameters Always;
		Always.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		return World->SpawnActor<ACataclysmEnemyCharacter>(ACataclysmEnemyCharacter::StaticClass(),
														   FVector(X, 30000.0f, 0.0f), FRotator::ZeroRotator, Always);
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmHudStatusLineTenTimesASecondTest,
	"Cataclysm.HudKeptWords.ACreaturesLineIsAskedForTenTimesASecond",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmHudStatusLineTenTimesASecondTest::RunTest(const FString&)
{
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("set-up: a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const ACataclysmEnemyCharacter* Creature = CataclysmHudKeptWordsTest::CreatureAt(World, 30000.0f);
	if (!TestNotNull(TEXT("set-up: a creature"), Creature))
	{
		return false;
	}

	FCataclysmStatusLines Lines;
	int32 Asked = 0;
	const auto Ask = [&Asked]() { return FString::FromInt(++Asked); };

	// A HUNDRED FRAMES, EACH A LITTLE LONGER THAN A HUNDREDTH OF A SECOND, so that ten are never less than a tenth.
	int32 LongestSame = 0;
	int32 Same = 0;
	FString Before;
	for (int32 Frame = 0; Frame < 100; ++Frame)
	{
		const FString Line = Lines.LineFor(Creature, 0, 50.0 + Frame * 0.0101, Ask);
		Same = Line == Before ? Same + 1 : 1;
		LongestSame = FMath::Max(LongestSame, Same);
		Before = Line;
	}
	TestTrue(*FString::Printf(TEXT("in a second of 100 frames the line was asked for 10 or 11 times; it was %d times"), Asked),
			 Asked == 10 || Asked == 11);
	TestTrue(*FString::Printf(TEXT("no answer was kept for more than 10 frames; the longest was %d"), LongestSame),
			 LongestSame <= 10);

	const int32 AskedBefore = Asked;
	Lines.LineFor(Creature, 0, 60.0, Ask);
	TestEqual(TEXT("after a long time it is asked for again"), Asked, AskedBefore + 1);
	const FString Changed = Lines.LineFor(Creature, 1, 60.001, Ask);
	TestEqual(TEXT("a stun a thousandth of a second later has it asked for at once"), Changed,
			  FString::FromInt(AskedBefore + 2));
	Lines.LineFor(Creature, 1, 60.002, Ask);
	TestEqual(TEXT("and while the stun stays, it is not asked for again"), Asked, AskedBefore + 2);
	Lines.LineFor(Creature, 0, 60.003, Ask);
	TestEqual(TEXT("the stun's end has it asked for at once too"), Asked, AskedBefore + 3);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmHudStatusLinesForgottenTest,
	"Cataclysm.HudKeptWords.ACreatureThatIsNotSeenIsForgotten",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmHudStatusLinesForgottenTest::RunTest(const FString&)
{
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("set-up: a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const ACataclysmEnemyCharacter* Near = CataclysmHudKeptWordsTest::CreatureAt(World, 30000.0f);
	const ACataclysmEnemyCharacter* Leaving = CataclysmHudKeptWordsTest::CreatureAt(World, 31000.0f);
	if (!TestTrue(TEXT("set-up: two creatures"), Near && Leaving))
	{
		return false;
	}

	FCataclysmStatusLines Lines;
	Lines.LineFor(Near, 0, 5.0, []() { return FString(TEXT("near")); });
	Lines.LineFor(Leaving, 0, 5.0, []() { return FString(TEXT("leaving")); });
	Lines.KeepOnlyThoseSeenAt(5.0);
	TestEqual(TEXT("both were seen, both are kept"), Lines.Num(), 2);
	TestEqual(TEXT("each has its own line"),
			  Lines.LineFor(Near, 0, 5.001, []() { return FString(TEXT("asked again")); }), FString(TEXT("near")));
	Lines.KeepOnlyThoseSeenAt(5.001);
	TestEqual(TEXT("the one not seen in the next frame is forgotten"), Lines.Num(), 1);
	TestEqual(TEXT("and is asked for at once when it comes back"),
			  Lines.LineFor(Leaving, 0, 5.002, []() { return FString(TEXT("back")); }), FString(TEXT("back")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmHudShownAtOnceTest,
	"Cataclysm.HudKeptWords.AStunAKnockdownAndADeathAreEachSeenInTheFrameTheyCome",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmHudShownAtOnceTest::RunTest(const FString&)
{
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("set-up: a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const ACataclysmEnemyCharacter* Creature = CataclysmHudKeptWordsTest::CreatureAt(World, 30000.0f);
	UAbilitySystemComponent* Abilities =
		Creature ? UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Creature) : nullptr;
	if (!TestNotNull(TEXT("set-up: a creature with an ability system"), Abilities))
	{
		return false;
	}

	const uint8 Nothing = FCataclysmStatusLines::ShownAtOnce(Creature);
	TSet<uint8> Different = {Nothing};
	for (const TCHAR* Name : {TEXT("State.Stunned"), TEXT("State.KnockedDown"), TEXT("State.Dead")})
	{
		const FGameplayTag Tag = FGameplayTag::RequestGameplayTag(FName(Name), /*ErrorIfNotFound=*/false);
		if (!TestTrue(*FString::Printf(TEXT("set-up: %s is a registered tag"), Name), Tag.IsValid()))
		{
			return false;
		}
		Abilities->AddLooseGameplayTag(Tag);
		Different.Add(FCataclysmStatusLines::ShownAtOnce(Creature));
		Abilities->RemoveLooseGameplayTag(Tag);
		TestEqual(*FString::Printf(TEXT("with %s taken off, nothing is held"), Name),
				  FCataclysmStatusLines::ShownAtOnce(Creature), Nothing);
	}
	TestEqual(TEXT("nothing, a stun, a knockdown and a death are four different answers"), Different.Num(), 4);
	return true;
}

#endif // WITH_AUTOMATION_TESTS
