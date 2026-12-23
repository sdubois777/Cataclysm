// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "Interface/CataclysmTextSizes.h"

/**
 * What the heads-up display keeps from one frame to the next, issue #3032: the size of a text it has measured.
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

#endif // WITH_AUTOMATION_TESTS
