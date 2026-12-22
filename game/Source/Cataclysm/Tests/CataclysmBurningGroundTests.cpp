// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmGroundZone.h"
#include "Dungeon/CataclysmFloorHazardSource.h"
#include "Tests/CataclysmVoidNexusFixture.h"

/**
 * Zones that burn a target once a second between them do burn it every second, whatever the frame rate, and never more
 * often (`ACataclysmGroundZone::BurnIsDue`; `docs/DECISIONS.md`, 2026-12-22). Each test asks both records: the one the zones
 * of a floor rule share and the one the patches of one cast share.
 *
 * WHY TWO OF THEM RUN AT 0.033 SECONDS A FRAME. The harness's clock moves by the same step each time, and its usual twentieth
 * of a second divides a second, so every sweep comes a whole second after the last. In play none does: a sweep runs in the
 * first frame past its second. A step that does not divide a second does the same here: by calculation the rule that stood
 * until 2026-12-22 burns one zone's target 13 times where these tests want 20, and that of two zones 14 times.
 *
 * THE VOID NEXUS'S FIXTURE is used for its player alone, who has a million health and is healed by nothing. No boss stands.
 */
namespace CataclysmBurningGroundTest
{
	using CataclysmVoidNexusTest::FNexusFight;
	using CataclysmVoidNexusTest::LostTo;

	/** A patch under the player that burns for 60 seconds, dealt in the floor's name as a floor rule's is. */
	ACataclysmGroundZone* LayUnderThePlayer(const FNexusFight& Fight)
	{
		return ACataclysmGroundZone::Spawn(ACataclysmFloorHazardSource::ForFloor(Fight.Room.World),
										   Fight.Player->GetActorLocation(), /*RadiusCm=*/300.0f, /*Duration=*/60.0f,
										   /*DamagePerTick=*/100.0f);
	}

	/** How long burns are counted: half a second over twenty, so that the end falls between two of them and not beside one. */
	constexpr float CountedSeconds = 20.5f;

	/**
	 * How often `Zones` patches over one player burn them in the `CountedSeconds` after the first is laid, each of the others
	 * laid about `Apart` seconds after the one before it, at `Frame` seconds a frame. They share one cast's record or, without
	 * `bOfOneCast`, a floor rule's.
	 */
	int32 BurnsCounted(FAutomationTestBase& Test, bool bOfOneCast, int32 Zones, float Apart, float Frame)
	{
		const FNexusFight Fight(Test);
		if (!Fight.Player)
		{
			return -1;
		}
		Fight.GiveThePlayerHealth();

		// WHAT ONE BURN TAKES, from a patch that shares no record and is gone before the others are laid.
		ACataclysmGroundZone* Alone = LayUnderThePlayer(Fight);
		if (!Test.TestNotNull(TEXT("set-up: a patch lies under the player"), Alone))
		{
			return -1;
		}
		const float OneBurn = LostTo(Fight, [&]() { Alone->Sweep(); });
		Alone->Destroy();
		if (!Test.TestTrue(FString::Printf(TEXT("CONTROL: one burn takes health (%.1f)"), OneBurn), OneBurn > 1.0f))
		{
			return -1;
		}

		// ONE FRAME BEFORE THE FIRST ZONE IS LAID. The engine starts a timer one frame late when it is set before the world's
		// clock has moved. The last of ten zones would then burn 0.15 seconds before the first and not 0.1, and the test of the
		// ten could not fail.
		CataclysmTestWorld::RunClock(Fight.Room.World, Frame, Frame);

		const TSharedPtr<FCataclysmOneCastsSweeps> OneCast = MakeShared<FCataclysmOneCastsSweeps>();
		const int32 Frames = FMath::CeilToInt(CountedSeconds / Frame);
		const int32 FramesApart = FMath::RoundToInt(Apart / Frame);
		int32 Laid = 0;
		int32 Burns = 0;
		for (int32 Index = 0; Index < Frames; ++Index)
		{
			if (Laid < Zones && Index == Laid * FramesApart)
			{
				ACataclysmGroundZone* Zone = LayUnderThePlayer(Fight);
				Zone->OneCastsSweeps = bOfOneCast ? OneCast : nullptr;
				Zone->BurnsOnceASecondAs = bOfOneCast ? FName() : FName(TEXT("ARuleOfThisTest"));
				++Laid;
			}
			// COUNTED FRAME BY FRAME and not from the loss of the whole time, so that no heal in it moves the count.
			const float Lost =
				LostTo(Fight, [&]() { CataclysmTestWorld::RunClock(Fight.Room.World, Frame, Frame); });
			Burns += FMath::RoundToInt(Lost / OneBurn);
		}
		Test.TestEqual(TEXT("set-up: every zone was laid"), Laid, Zones);
		return Burns;
	}

	/** Asks both records for twenty burns, one a second. */
	void WantTwentyBurns(FAutomationTestBase& Test, int32 Zones, float Apart, float Frame)
	{
		for (const bool bOfOneCast : {false, true})
		{
			const int32 Burns = BurnsCounted(Test, bOfOneCast, Zones, Apart, Frame);
			const FString What = FString::Printf(TEXT("burns in %.1f s, zones of %s: %d, at %.3f s a frame"), CountedSeconds,
												 bOfOneCast ? TEXT("one cast") : TEXT("one floor rule"), Zones, Frame);
			Test.TestEqual(FString::Printf(TEXT("**%s**"), *What), Burns, 20);
			Test.AddInfo(FString::Printf(TEXT("BURNING GROUND: %d %s"), Burns, *What));
		}
	}
}

/** One zone alone burns whoever stands on it every second where no frame ends on a whole second. Prints "BURNING GROUND". */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmBurningGroundOneZoneTest,
	"Cataclysm.BurningGround.OneZoneBurnsEverySecondWhereNoFrameEndsOnASecond",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmBurningGroundOneZoneTest::RunTest(const FString&)
{
	CataclysmBurningGroundTest::WantTwentyBurns(*this, /*Zones=*/1, /*Apart=*/0.0f, /*Frame=*/0.033f);
	return true;
}

/** Two zones laid half a second apart burn whoever stands on both every second between them, at the same frame rate. */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmBurningGroundTwoZonesTest,
	"Cataclysm.BurningGround.TwoZonesHalfASecondApartBurnEverySecondBetweenThem",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmBurningGroundTwoZonesTest::RunTest(const FString&)
{
	CataclysmBurningGroundTest::WantTwentyBurns(*this, /*Zones=*/2, /*Apart=*/0.5f, /*Frame=*/0.033f);
	return true;
}

/**
 * Ten zones laid a tenth of a second apart, so that one of them sweeps every tenth of a second, still burn once a second and
 * not every nine tenths. AT THE HARNESS'S USUAL STEP: at 0.033 a rule that counted from when a burn came would pass as well.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmBurningGroundTenZonesTest,
	"Cataclysm.BurningGround.TenZonesATenthOfASecondApartBurnNoOftenerThanOnceASecond",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmBurningGroundTenZonesTest::RunTest(const FString&)
{
	CataclysmBurningGroundTest::WantTwentyBurns(*this, /*Zones=*/10, /*Apart=*/0.1f, /*Frame=*/0.05f);
	return true;
}

#endif // WITH_AUTOMATION_TESTS
