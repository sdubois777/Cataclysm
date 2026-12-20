// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmClassResourceAttributeSet.h"
#include "AbilitySystem/CataclysmCommand.h"
#include "AbilitySystem/CataclysmFervour.h"
#include "AbilitySystem/CataclysmMinion.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "Player/CataclysmPlayerState.h"
#include "Tests/CataclysmTestWorld.h"
#include "AbilitySystemComponent.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Misc/OutputDevice.h"
#include "Misc/ScopeExit.h"
#include "HAL/PlatformProcess.h"
#include "HAL/PlatformTime.h"
#include "HAL/PlatformTLS.h"
#include "Tests/CataclysmTestSkip.h"

#include <atomic>

/**
 * THE FERVOUR LOG, the Saboteur rework's slice (a), 2026-12-02, on the project owner's request after the playtest of
 * that day: one line for every change to a player's pool, naming its source, per-second changes summed, and a line for
 * every reserve held or released. See `UCataclysmClassResourceAttributeSet::PostAttributeChange`.
 *
 * Helper types and functions are named after the subject, so no unity build meets two of one name.
 */
namespace CataclysmFervourLogTest
{
	/**
	 * The `LogCataclysm` lines written while it lives. FLUSHED BEFORE IT LISTENS, so a line written before it was made
	 * and still queued goes only to the devices already listening. Without the flush, a whole run of 2026-12-20 failed
	 * `PerSecondChangesAreSummedIntoOneLineASecond`: the set-up's own `FERVOUR unnamed: 0.0 -> 50.0` reached this capture
	 * when `Read` flushed, and the test counts every line it holds. Every capture helper in these tests flushes the same
	 * way, for the same reason: each counts its lines or reads them by position.
	 */
	struct FFervourLogCapture : public FOutputDevice
	{
		FFervourLogCapture() { if (GLog) { GLog->Flush(); GLog->AddOutputDevice(this); } }
		virtual ~FFervourLogCapture() { if (GLog) { GLog->RemoveOutputDevice(this); } }
		virtual void Serialize(const TCHAR* Text, ELogVerbosity::Type, const FName& Category) override
		{
			if (Category == FName(TEXT("LogCataclysm")) && FString(Text).StartsWith(TEXT("FERVOUR")))
			{
				Lines.Add(FString(Text));
			}
		}
		const TArray<FString>& Read()
		{
			if (GLog)
			{
				GLog->Flush();
			}
			return Lines;
		}
		TArray<FString> Lines;
	};

	/** A possessed player at the origin whose pool has a maximum of 100 and holds `Held`. */
	struct FFervourLogPlayer
	{
		FFervourLogPlayer(UWorld* World, float Held)
		{
			ACataclysmPlayerState* State = World->SpawnActor<ACataclysmPlayerState>();
			APlayerController* Controller = World->SpawnActor<APlayerController>();
			Character = World->SpawnActor<ACataclysmPlayerCharacter>(FVector::ZeroVector, FRotator::ZeroRotator);
			if (!State || !Controller || !Character)
			{
				return;
			}
			Controller->SetPlayerState(State);
			Controller->Possess(Character);
			System = State->GetCataclysmAbilitySystemComponent();
			if (System)
			{
				System->SetNumericAttributeBase(UCataclysmClassResourceAttributeSet::GetMaxClassResourceAttribute(),
												100.0f);
				System->SetNumericAttributeBase(UCataclysmClassResourceAttributeSet::GetClassResourceAttribute(), Held);
			}
		}
		bool IsUsable() const { return Character && System; }
		float Held() const
		{
			return System->GetNumericAttribute(UCataclysmClassResourceAttributeSet::GetClassResourceAttribute());
		}
		/** The line `PostAttributeChange` writes for a change from `Old` to what is held now. */
		FString Line(const TCHAR* Source, float Old) const
		{
			return FString::Printf(TEXT("FERVOUR %s: %.1f -> %.1f (%+.1f), reserved %.1f, max %.1f"), Source, Old,
								   Held(), Held() - Old, UCataclysmCommand::ReservedFervourOf(Character),
								   System->MaximumClassResource());
		}
		void Add(float Change) const
		{
			System->ApplyModToAttribute(UCataclysmClassResourceAttributeSet::GetClassResourceAttribute(),
										EGameplayModOp::Additive, Change);
		}

		ACataclysmPlayerCharacter* Character = nullptr;
		UCataclysmAbilitySystemComponent* System = nullptr;
	};

	int32 FervourLogCount(const TArray<FString>& Lines, const FString& Wanted)
	{
		int32 Found = 0;
		for (const FString& Line : Lines)
		{
			Found += Line.Contains(Wanted, ESearchCase::CaseSensitive) ? 1 : 0;
		}
		return Found;
	}

	int32 FervourLogIndex(const TArray<FString>& Lines, const FString& Wanted)
	{
		return Lines.IndexOfByPredicate([&Wanted](const FString& Line)
		{
			return Line.Contains(Wanted, ESearchCase::CaseSensitive);
		});
	}
}

#define CATACLYSM_FERVOUR_LOG_TEST(TestClass, TestName) \
	IMPLEMENT_SIMPLE_AUTOMATION_TEST(TestClass, TestName, \
		EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

CATACLYSM_FERVOUR_LOG_TEST(FCataclysmFervourLogNamesTest,
	"Cataclysm.FervourLog.EveryChangeToAPlayersPoolIsOneLineNamingItsSource")

bool FCataclysmFervourLogNamesTest::RunTest(const FString&)
{
	// A CHANGE UNDER A NAMED SOURCE IS ONE LINE NAMING IT; `RaisePool` names itself "gain" for a caller that names
	// nothing, and keeps the caller's name for one that does (the outermost name wins); a write naming nothing is
	// "unnamed". THE CONTROL: a write that changes nothing writes no line.
	using namespace CataclysmFervourLogTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	FFervourLogPlayer Player(World, 0.0f);
	if (!TestTrue(TEXT("set-up: a player with a pool"), Player.IsUsable()))
	{
		return false;
	}
	FFervourLogCapture Capture;

	float Old = Player.Held();
	{
		const FCataclysmFervourSource Source(Player.System, TEXT("named by the test"));
		Player.Add(10.0f);
	}
	const FString Named = Player.Line(TEXT("named by the test"), Old);
	TestEqual(*FString::Printf(TEXT("one line: %s"), *Named), FervourLogCount(Capture.Read(), Named), 1);

	Old = Player.Held();
	UCataclysmFervour::RaisePool(Player.System, 5.0f);
	const FString Gain = Player.Line(TEXT("gain"), Old);
	TestEqual(*FString::Printf(TEXT("RaisePool names itself: %s"), *Gain), FervourLogCount(Capture.Read(), Gain), 1);

	Old = Player.Held();
	{
		const FCataclysmFervourSource Outer(Player.System, TEXT("the caller"));
		UCataclysmFervour::RaisePool(Player.System, 5.0f);
	}
	const FString Caller = Player.Line(TEXT("the caller"), Old);
	TestEqual(*FString::Printf(TEXT("the outermost name wins: %s"), *Caller),
			  FervourLogCount(Capture.Read(), Caller), 1);
	TestEqual(TEXT("so no second line names the gain"), FervourLogCount(Capture.Read(), TEXT("FERVOUR gain:")), 1);
	TestNull(TEXT("and the name ends with its guard"), Player.System->GetSet<UCataclysmClassResourceAttributeSet>()
		->FervourSourceNow());

	Old = Player.Held();
	Player.Add(-2.0f);
	const FString Unnamed = Player.Line(TEXT("unnamed"), Old);
	TestEqual(*FString::Printf(TEXT("a write naming nothing: %s"), *Unnamed),
			  FervourLogCount(Capture.Read(), Unnamed), 1);

	const int32 Before = Capture.Read().Num();
	{
		const FCataclysmFervourSource Source(Player.System, TEXT("nothing changes"));
		Player.Add(0.0f);
	}
	TestEqual(TEXT("control: a write that changes nothing writes no line"), Capture.Read().Num(), Before);
	TestEqual(TEXT("four changes, four lines"), Capture.Read().Num(), 4);
	return true;
}

CATACLYSM_FERVOUR_LOG_TEST(FCataclysmFervourLogPerSecondTest,
	"Cataclysm.FervourLog.PerSecondChangesAreSummedIntoOneLineASecond")

bool FCataclysmFervourLogPerSecondTest::RunTest(const FString&)
{
	// THREE PER-SECOND CHANGES IN ONE INSTANT WRITE NOTHING BY THEMSELVES; the next change that is not per second writes
	// their sum first, then its own line. THEN, AFTER MORE THAN A SECOND OF THE CLOCK: a per-second change writes the
	// sum of its window by itself.
	using namespace CataclysmFervourLogTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	FFervourLogPlayer Player(World, 50.0f);
	if (!TestTrue(TEXT("set-up: a player with a pool"), Player.IsUsable()))
	{
		return false;
	}
	FFervourLogCapture Capture;

	for (int32 Step = 0; Step < 3; ++Step)
	{
		const FCataclysmFervourSource Source(Player.System, TEXT("a drain"), /*bPerSecond=*/true);
		Player.Add(-1.0f);
	}
	TestEqual(TEXT("three per-second changes in one instant write nothing yet"), Capture.Read().Num(), 0);

	const float Old = Player.Held();
	{
		const FCataclysmFervourSource Source(Player.System, TEXT("a spend"));
		Player.Add(-4.0f);
	}
	const FString Summed = FString::Printf(TEXT("FERVOUR a drain over 0.0 s: -3.0 in all, now %.1f"), Old);
	const FString Spend = Player.Line(TEXT("a spend"), Old);
	const TArray<FString>& Lines = Capture.Read();
	TestEqual(*FString::Printf(TEXT("the sum, once: %s"), *Summed), FervourLogCount(Lines, Summed), 1);
	TestEqual(*FString::Printf(TEXT("then the spend: %s"), *Spend), FervourLogCount(Lines, Spend), 1);
	TestTrue(TEXT("in that order"), FervourLogIndex(Lines, Summed) >= 0
			 && FervourLogIndex(Lines, Summed) < FervourLogIndex(Lines, Spend));

	{
		const FCataclysmFervourSource Source(Player.System, TEXT("a later drain"), /*bPerSecond=*/true);
		Player.Add(-1.0f);
	}
	CataclysmTestWorld::RunClock(World, 1.2f);
	{
		const FCataclysmFervourSource Source(Player.System, TEXT("a later drain"), /*bPerSecond=*/true);
		Player.Add(-1.0f);
	}
	TestEqual(TEXT("past a second, the window's sum is written by a per-second change"),
			  FervourLogCount(Capture.Read(), TEXT(": -2.0 in all, now ")), 1);
	TestEqual(TEXT("naming its source"), FervourLogCount(Capture.Read(), TEXT("FERVOUR a later drain over ")), 1);
	return true;
}

CATACLYSM_FERVOUR_LOG_TEST(FCataclysmFervourLogReserveTest,
	"Cataclysm.FervourLog.AReserveHeldAndReleasedWritesALineEach")

bool FCataclysmFervourLogReserveTest::RunTest(const FString&)
{
	// A BOLT TURRET'S 15 HELD: `FERVOUR RESERVE BoltTurret +15.0: reserved 15.0 of <max>`, and a full pool brought down
	// to what is not reserved, named. ITS DESTRUCTION: `FERVOUR RESERVE BoltTurret -15.0: reserved 0.0 of <max>`.
	// THE CONTROL: before the hold, no reserve line.
	using namespace CataclysmFervourLogTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	FFervourLogPlayer Player(World, 100.0f);
	if (!TestTrue(TEXT("set-up: a player with a pool"), Player.IsUsable()))
	{
		return false;
	}
	FFervourLogCapture Capture;
	ACataclysmMinion* Turret = ACataclysmMinion::Spawn(Player.Character, FVector(300.0f, 0.0f, 0.0f), 600.0f,
													   /*bBurns=*/false, TEXT("BoltTurret"));
	if (!TestNotNull(TEXT("set-up: a turret"), Turret))
	{
		return false;
	}
	TestEqual(TEXT("control: before the hold, no reserve line"),
			  FervourLogCount(Capture.Read(), TEXT("FERVOUR RESERVE")), 0);

	const float Maximum = Player.System->MaximumClassResource();
	const float Old = Player.Held();
	UCataclysmCommand::HoldReserve(Player.Character, Turret, 15.0f);
	const FString Held = FString::Printf(TEXT("FERVOUR RESERVE BoltTurret +15.0: reserved 15.0 of %.1f"), Maximum);
	TestEqual(*FString::Printf(TEXT("the hold: %s"), *Held), FervourLogCount(Capture.Read(), Held), 1);
	const FString Clamped = Player.Line(TEXT("held to what is not reserved"), Old);
	TestEqual(*FString::Printf(TEXT("and the full pool brought down: %s"), *Clamped),
			  FervourLogCount(Capture.Read(), Clamped), 1);

	Turret->Destroy();
	const FString Released = FString::Printf(TEXT("FERVOUR RESERVE BoltTurret -15.0: reserved 0.0 of %.1f"), Maximum);
	TestEqual(*FString::Printf(TEXT("the release: %s"), *Released), FervourLogCount(Capture.Read(), Released), 1);
	return true;
}

namespace CataclysmFervourLogTest
{
	/**
	 * A log device that holds whichever thread hands it `Marker` for `HoldSeconds`, and says which thread that was. With
	 * a dedicated logging thread, a line written while that thread is held waits in the queue, which is the state a
	 * capture helper must not be made in without flushing first.
	 */
	struct FFervourLogHoldingDevice : public FOutputDevice
	{
		static constexpr const TCHAR* Marker = TEXT("FERVOUR LOG TEST: the logging thread is held here");
		static constexpr float HoldSeconds = 0.3f;
		std::atomic<bool> bHolding{false};
		std::atomic<uint32> HeldThread{0};

		virtual void Serialize(const TCHAR* Text, ELogVerbosity::Type, const FName&) override
		{
			if (FString(Text).StartsWith(Marker))
			{
				HeldThread = FPlatformTLS::GetCurrentThreadId();
				bHolding = true;
				FPlatformProcess::Sleep(HoldSeconds);
			}
		}
	};
}

CATACLYSM_FERVOUR_LOG_TEST(FCataclysmFervourLogCaptureFlushTest,
	"Cataclysm.FervourLog.ALineWrittenBeforeTheCaptureWasMadeNeverReachesIt")

bool FCataclysmFervourLogCaptureFlushTest::RunTest(const FString&)
{
	// THE FAULT A WHOLE RUN OF 2026-12-20 MET BY CHANCE, MADE CERTAIN: the logging thread is held on a marker line, a
	// `FERVOUR` line is written while it is held, so it waits in the queue, and only then is the capture made. Without
	// the flush in `FFervourLogCapture`'s constructor the queued line reaches the capture when the thread is let go.
	// CONTROL: a line written after the capture was made reaches it.
	using namespace CataclysmFervourLogTest;
	if (!GLog)
	{
		AddError(TEXT("set-up: there is no log"));
		return false;
	}
	FFervourLogHoldingDevice Holding;
	GLog->AddOutputDevice(&Holding);
	ON_SCOPE_EXIT
	{
		GLog->Flush();
		GLog->RemoveOutputDevice(&Holding);
	};

	const FName Category(TEXT("LogCataclysm"));
	GLog->Log(Category, ELogVerbosity::Display, FFervourLogHoldingDevice::Marker);
	const double GiveUpAt = FPlatformTime::Seconds() + 2.0;
	while (!Holding.bHolding && FPlatformTime::Seconds() < GiveUpAt)
	{
		FPlatformProcess::Sleep(0.001f);
	}
	// WITH NO DEDICATED LOGGING THREAD the marker was handed over on this thread, inside the call that wrote it, so
	// nothing can be queued behind it and this test can show nothing. Said, not passed silently.
	if (!Holding.bHolding || Holding.HeldThread == FPlatformTLS::GetCurrentThreadId())
	{
		CataclysmTestSkip::ReportSkippedHalf(*this, FString::Printf(
			TEXT("The marker line was %s, so no line could be queued behind a held logging thread."),
			Holding.bHolding ? TEXT("handed over on the test's own thread") : TEXT("never handed over within 2 s")));
		return true;
	}

	const FString Before(TEXT("FERVOUR LOG TEST: written before the capture was made"));
	GLog->Log(Category, ELogVerbosity::Display, *Before);
	FFervourLogCapture Capture;
	TestEqual(TEXT("a line queued before the capture was made does not reach it"),
			  FervourLogCount(Capture.Read(), Before), 0);

	const FString After(TEXT("FERVOUR LOG TEST: written after the capture was made"));
	GLog->Log(Category, ELogVerbosity::Display, *After);
	TestEqual(TEXT("CONTROL: a line written after the capture was made reaches it"),
			  FervourLogCount(Capture.Read(), After), 1);
	return true;
}

#undef CATACLYSM_FERVOUR_LOG_TEST

#endif // WITH_AUTOMATION_TESTS
