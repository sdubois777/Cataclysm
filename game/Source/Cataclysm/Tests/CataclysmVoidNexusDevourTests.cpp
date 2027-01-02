// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmGroundZone.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmSkillShape.h"
#include "AbilitySystem/CataclysmTargeting.h"
#include "AbilitySystem/CataclysmTelegraphMarker.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "AbilitySystemComponent.h"
#include "Algo/Sort.h"
#include "Animation/AnimSequence.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "Character/CataclysmGatekeeperCharacter.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "Character/CataclysmPsykerCharacter.h"
#include "Character/CataclysmVoidNexusCharacter.h"
#include "Character/CataclysmVoidNexusFight.h"
#include "Components/CapsuleComponent.h"
#include "Components/MeshComponent.h"
#include "Dungeon/CataclysmDungeonFloor.h"
#include "Dungeon/CataclysmNexusSeal.h"
#include "Engine/World.h"
#include "Interface/CataclysmBossBar.h"
#include "Interface/CataclysmOffScreenArrow.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialParameters.h"
#include "ProceduralMeshComponent.h"
#include "Tests/CataclysmTestSkip.h"
#include "Tests/CataclysmVoidNexusFixture.h"

/**
 * The Void Nexus's Devour (`docs/DECISIONS.md`, 2026-12-21, "The Void Nexus devours"): its clock, what a seal shows, what
 * it drags and hits, which seal goes dark, that a lit seal can always be reached and one is never burning ground, the
 * arrows, and the roar at 60% of its health. Its other attacks, and a minute with its brain, are
 * `CataclysmVoidNexusFightTests.cpp`'s.
 *
 * WHAT THESE CANNOT SAY. The harness draws nothing, so whether a flashing seal reads as the place to go, and whether the
 * red floor under a lit one reads as the danger round it, are for a picture and for a person playing it.
 */
namespace CataclysmVoidNexusDevourTest
{
	using FNexus = ACataclysmVoidNexusCharacter;
	using FFigures = FCataclysmVoidNexusFight;
	using EDevour = FCataclysmVoidNexusFight::EDevour;
	using ESealWarns = ACataclysmNexusSeal::EWarning;
	using CataclysmVoidNexusTest::FNexusFight;
	using CataclysmVoidNexusTest::FNexusRoom;
	using CataclysmVoidNexusTest::IsSameLoss;
	using CataclysmVoidNexusTest::KillTheNexus;
	using CataclysmVoidNexusTest::LostTo;
	using CataclysmVoidNexusTest::PassUntil;
	using CataclysmVoidNexusTest::StandTheNexus;
	using CataclysmVoidNexusTest::Warnings;
	using CataclysmVoidNexusTest::WoundTo;

	const TCHAR* const NameOf[] = {TEXT("nothing"), TEXT("held"), TEXT("flash"), TEXT("drag"), TEXT("rest")};

	/** What a hit of Devour's share and kind takes from the player, which has to be something: the control for its own. */
	float OneDevoursHit(FAutomationTestBase& Test, const FNexusFight& Fight, FNexus* Boss)
	{
		const FGameplayTagContainer Tags = UCataclysmSkillShapes::TagsFromCell(TEXT("Type.AOE.PointBlank, Type.Ranged"));
		const float Taken = LostTo(Fight, [&]() { UCataclysmSkillEffects::ApplyHit(Boss, Fight.Player, 1200.0f, Tags); });
		Test.TestTrue(FString::Printf(TEXT("CONTROL: a hit of 1200%% takes health (%.1f)"), Taken), Taken > 1.0f);
		return Taken;
	}

	/** How many of the room's seals say `Warning`. */
	int32 SealsSaying(const FNexusFight& Fight, ESealWarns Warning)
	{
		int32 Count = 0;
		for (const ACataclysmNexusSeal* Seal : Fight.Room.Floor->Seals())
		{
			Count += Seal->Warning() == Warning ? 1 : 0;
		}
		return Count;
	}

	/** The dark seals' numbers in order, as "012". */
	FString DarkOnes(const FNexusFight& Fight)
	{
		FString Dark;
		for (const ACataclysmNexusSeal* Seal : Fight.Room.Floor->Seals())
		{
			Dark += Seal->IsLit() ? FString() : FString::FromInt(Seal->Which());
		}
		return Dark;
	}

	/** How opaque a seal's disc or lines are, or below nought when the part is not drawn. */
	float OpacityOf(const ACataclysmNexusSeal* Seal, int32 Section)
	{
		float Opacity = -1.0f;
		const UMaterialInstanceDynamic* Made = Cast<UMaterialInstanceDynamic>(Seal->Shape()->GetMaterial(Section));
		return Made && Seal->Shape()->IsMeshSectionVisible(Section)
				&& Made->GetScalarParameterValue(FMaterialParameterInfo(TEXT("Opacity")), Opacity)
			? Opacity
			: -1.0f;
	}

	/** The middle of a seal, from the middle of the room. */
	FVector SealAt(int32 Which)
	{
		return FRotator(0.0, ACataclysmDungeonFloor::NexusSealBearingDegrees(Which), 0.0).Vector()
			* ACataclysmDungeonFloor::NexusSealFromMiddleCm;
	}
}

// ---------------------------------------------------------------------------
// The rules with no fight
// ---------------------------------------------------------------------------

/**
 * In every 30 seconds of the fight it attacks until 21.4, begins nothing until 23 so that no warning of its own runs into
 * the seals', warns until 28, drags until 30, hits, and rests until 33. Nothing before the fight has begun, and no rest
 * before the first hit. The boss bar counts the seconds to the hit, rounded up, and says nothing when none is coming.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmNexusDevourClockTest,
	"Cataclysm.VoidNexusDevour.EveryThirtySecondsItWarnsFiveDragsTwoHitsAndRestsThree",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmNexusDevourClockTest::RunTest(const FString&)
{
	using namespace CataclysmVoidNexusDevourTest;

	struct FAt
	{
		float Seconds;
		EDevour Devour;
		int32 Hits;
		const TCHAR* Bar;
	};
	const FAt Cases[] = {{-1.0f, EDevour::None, 0, TEXT("")},
						 {0.0f, EDevour::None, 0, TEXT("Devour in 30")},
						 {2.0f, EDevour::None, 0, TEXT("Devour in 28")},
						 {21.3f, EDevour::None, 0, TEXT("Devour in 9")},
						 {21.5f, EDevour::Held, 0, TEXT("Devour in 9")},
						 {22.9f, EDevour::Held, 0, TEXT("Devour in 8")},
						 {23.1f, EDevour::Flash, 0, TEXT("Devour in 7")},
						 {27.9f, EDevour::Flash, 0, TEXT("Devour in 3")},
						 {28.1f, EDevour::Drag, 0, TEXT("Devour in 2")},
						 {29.9f, EDevour::Drag, 0, TEXT("Devour in 1")},
						 {30.1f, EDevour::Rest, 1, TEXT("Devour in 30")},
						 {32.9f, EDevour::Rest, 1, TEXT("Devour in 28")},
						 {33.1f, EDevour::None, 1, TEXT("Devour in 27")},
						 {51.5f, EDevour::Held, 1, TEXT("Devour in 9")},
						 {58.1f, EDevour::Drag, 1, TEXT("Devour in 2")},
						 {60.1f, EDevour::Rest, 2, TEXT("Devour in 30")},
						 {178.1f, EDevour::Drag, 5, TEXT("Devour in 2")}};
	for (const FAt& Case : Cases)
	{
		const EDevour Now = FFigures::DevourAt(Case.Seconds);
		TestTrue(FString::Printf(TEXT("**%.1f seconds in it is %s (%s)**"), Case.Seconds,
								 NameOf[static_cast<int32>(Case.Devour)], NameOf[static_cast<int32>(Now)]),
				 Now == Case.Devour);
		TestEqual(FString::Printf(TEXT("**and it has hit %d times**"), Case.Hits), FFigures::DevoursBy(Case.Seconds),
				  Case.Hits);
		const float Left = Case.Seconds < 0.0f ? -1.0f : FFigures::SecondsToDevour(Case.Seconds);
		TestEqual(TEXT("**and the bar says so**"), UCataclysmBossBar::DevourCountText(Left), FString(Case.Bar));
	}
	return true;
}

/**
 * EVERY DEVOUR CAN BE SURVIVED, whichever two seals are lit. A player stands still for 0.3 seconds after the seals begin to
 * flash and then walks to the nearer in time of the two, round the Nexus's body, pulled for 5 seconds and dragged for 2.
 * From everywhere within 6 m of the middle, where it is fought hand to hand, the walk every character begins with, 4 m a
 * second, is enough; from everywhere in the room, 5.92, the speed of the project's walk-out rule. CONTROL: at 4 m a second
 * it is not enough from the wall across the room, which is why the arrows point at the lit ones all the time. Prints
 * "NEXUS REACH".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmNexusReachASealTest,
	"Cataclysm.VoidNexusDevour.ALitSealCanBeReachedBeforeItHitsWhicheverTwoAreLit",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmNexusReachASealTest::RunTest(const FString&)
{
	using namespace CataclysmVoidNexusDevourTest;
	using Walker = ACataclysmPsykerCharacter;

	FNexusFight Fight(*this);
	const FNexus* Boss = StandTheNexus(*this, Fight, /*bWithItsBrain=*/false);
	if (!Boss)
	{
		return false;
	}
	const double Body = ACataclysmPlayerCharacter::CapsuleRadiusCm();
	const double Nearest = Boss->GetCapsuleComponent()->GetScaledCapsuleRadius() + Body;
	const double Farthest = FFigures::RoomReachCm - Body;
	constexpr float Never = 99.0f;

	/** Seconds from the first flash until a player who sets off from `At` is on the seal, or `Never` when it hits first. */
	const auto SecondsTo = [Nearest, Farthest](FVector At, int32 Seal, float Speed)
	{
		constexpr float Step = 0.05f;
		const FVector Goal = SealAt(Seal);
		for (float Passed = Step; Passed <= FFigures::DevourWarningSeconds + FFigures::DevourDragSeconds + 0.001f;
			 Passed += Step)
		{
			const bool bDragged = Passed > FFigures::DevourWarningSeconds + 0.001f;
			At -= At.GetSafeNormal2D() * (bDragged ? FFigures::DevourDragCmPerSecond : FFigures::PullCmPerSecond) * Step;
			if (Passed > Walker::WalkOutReactionSeconds + 0.001f)
			{
				FVector Way = (Goal - At).GetSafeNormal2D();
				if ((At | Way) < 0.0 && FMath::PointDistToSegment(FVector::ZeroVector, At, Goal) < Nearest)
				{
					// ITS BODY IS IN THE WAY, so along the line that just touches it, on the seal's side.
					const double Side = At.X * Goal.Y - At.Y * Goal.X <= 0.0 ? 1.0 : -1.0;
					const double Touches = FMath::RadiansToDegrees(FMath::Asin(FMath::Min(1.0, Nearest / At.Size2D())));
					Way = (-At).GetSafeNormal2D().RotateAngleAxis(Side * Touches, FVector::UpVector);
				}
				At += Way * Speed * Step;
			}
			At = At.GetSafeNormal2D() * FMath::Clamp(At.Size2D(), Nearest, Farthest);
			if (FVector::Dist2D(At, Goal) <= ACataclysmNexusSeal::RadiusCm)
			{
				return Passed;
			}
		}
		return Never;
	};
	/** The longest that takes from any place up to `Most` from the middle, with whichever two seals lit. */
	const auto Longest = [&SecondsTo, Nearest](double Most, float Speed)
	{
		float Worst = 0.0f;
		for (int32 Bearing = 0; Bearing < 360; Bearing += 6)
		{
			for (double Along = Nearest; Along < Most + 49.0; Along += 50.0)
			{
				const FVector From = FRotator(0.0, Bearing, 0.0).Vector() * FMath::Min(Along, Most);
				float Each[ACataclysmDungeonFloor::NexusSealCount];
				for (int32 Seal = 0; Seal < UE_ARRAY_COUNT(Each); ++Seal)
				{
					Each[Seal] = SecondsTo(From, Seal, Speed);
				}
				// THE THREE QUICKEST OF THE FIVE ARE DARK, which leaves the two that take longest, and of them the quicker.
				Algo::Sort(Each);
				Worst = FMath::Max(Worst, Each[UE_ARRAY_COUNT(Each) - 2]);
			}
		}
		return Worst;
	};

	const float Close = Longest(600.0, ACataclysmPlayerCharacter::DefaultWalkSpeedCmPerSecond);
	const float Anywhere = Longest(Farthest, Walker::WalkOutSpeedCmPerSecond);
	const float SlowFromTheWall = Longest(Farthest, ACataclysmPlayerCharacter::DefaultWalkSpeedCmPerSecond);
	TestTrue(FString::Printf(TEXT("**at 4 m a second, from within 6 m of the middle, in time (%.2f s)**"), Close),
			 Close < Never);
	TestTrue(FString::Printf(TEXT("**at 5.92, from anywhere in the room, in time (%.2f s)**"), Anywhere), Anywhere < Never);
	TestTrue(TEXT("CONTROL: at 4 m a second, not from across the room"), SlowFromTheWall == Never);
	AddInfo(FString::Printf(TEXT("NEXUS REACH: of 7 s, %.2f from within 6 m at 4 m/s, %.2f from anywhere at 5.92"), Close,
							Anywhere));
	return true;
}

/**
 * ERASE ALWAYS LEAVES A LIT SEAL CLEAR: whichever seals are lit and not burning, wherever it is aimed, with one wedge or
 * two. Asked for each of the 31 sets of seals and every third degree, by the test burning ground asks of a body, of a
 * player standing on 72 places of a seal's rim. It turns only when it would have reached them all, by no more than 31.8
 * degrees, and not at all when no seal is clear any more. CONTROL: unturned it would have reached them all in many of
 * these. Prints "NEXUS CLEAR SEAL".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmNexusClearSealTest,
	"Cataclysm.VoidNexusDevour.WhereverItIsAimedAnEraseLeavesALitSealClear",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmNexusClearSealTest::RunTest(const FString&)
{
	using namespace CataclysmVoidNexusDevourTest;

	const double Body = ACataclysmPlayerCharacter::CapsuleRadiusCm();
	/** Whether an Erase pointing `Aimed` burns a player somewhere on the seal. */
	const auto Burns = [Body](double Aimed, bool bTwo, int32 Seal)
	{
		for (const FVector& Facing : FFigures::EraseFacings(FRotator(0.0, Aimed, 0.0).Vector(), bTwo))
		{
			for (int32 Place = 0; Place < 72; ++Place)
			{
				const FVector At =
					SealAt(Seal) + FRotator(0.0, Place * 5.0, 0.0).Vector() * ACataclysmNexusSeal::RadiusCm;
				if (UCataclysmTargeting::IsBodyInCone(FVector::ZeroVector, Facing, At, Body, FFigures::RoomReachCm,
													  FFigures::EraseAngleDegrees))
				{
					return true;
				}
			}
		}
		return false;
	};

	int32 Asked = 0, Turned = 0, NoneClear = 0, Needless = 0;
	double Furthest = 0.0;
	for (const bool bTwo : {false, true})
	{
		for (int32 Aimed = 0; Aimed < 360; Aimed += 3)
		{
			// EACH SEAL AGAINST THE UNTURNED ERASE, once for all the sets it is in.
			bool bBurnsUnturned[ACataclysmDungeonFloor::NexusSealCount];
			for (int32 Seal = 0; Seal < UE_ARRAY_COUNT(bBurnsUnturned); ++Seal)
			{
				bBurnsUnturned[Seal] = Burns(Aimed, bTwo, Seal);
			}
			for (int32 Set = 1; Set < (1 << ACataclysmDungeonFloor::NexusSealCount); ++Set)
			{
				TArray<int32> Seals;
				TArray<double> Bearings;
				bool bBurnsAll = true;
				for (int32 Seal = 0; Seal < ACataclysmDungeonFloor::NexusSealCount; ++Seal)
				{
					if ((Set & (1 << Seal)) != 0)
					{
						Seals.Add(Seal);
						Bearings.Add(ACataclysmDungeonFloor::NexusSealBearingDegrees(Seal));
						bBurnsAll = bBurnsAll && bBurnsUnturned[Seal];
					}
				}
				const double Turn = FFigures::TurnToLeaveASealClear(Aimed, bTwo, Bearings);
				++Asked;
				Turned += Turn != 0.0 ? 1 : 0;
				Needless += Turn != 0.0 && !bBurnsAll ? 1 : 0;
				Furthest = FMath::Max(Furthest, FMath::Abs(Turn));
				if (bBurnsAll)
				{
					NoneClear += Seals.ContainsByPredicate(
									 [&](int32 Seal) { return !Burns(Aimed + Turn, bTwo, Seal); })
						? 0
						: 1;
				}
			}
		}
	}
	TestEqual(TEXT("**never is every lit seal reached**"), NoneClear, 0);
	TestEqual(TEXT("**and it never turns when one was clear**"), Needless, 0);
	TestTrue(FString::Printf(TEXT("**nor by more than it has to (%.1f degrees)**"), Furthest), Furthest <= 31.8);
	TestTrue(FString::Printf(TEXT("CONTROL: unturned, %d of %d would have reached them all"), Turned, Asked), Turned > 100);
	TestEqual(TEXT("**with no clear seal left to spare it does not turn**"),
			  FFigures::TurnToLeaveASealClear(72.0, false, {}), 0.0);
	AddInfo(FString::Printf(TEXT("NEXUS CLEAR SEAL: %d Erases, %d turned, by at most %.1f degrees"), Asked, Turned,
							Furthest));
	return true;
}

/**
 * What a seal shows. Lit, a faint disc and its lines; warned, its disc swells and fades twice a second between that and
 * nearly solid, and never jumps; while a Devour drags it stays at its brightest. Dark, no disc and faint lines, and no
 * warning shows. Lit again it is as it was.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmNexusSealShowsTest,
	"Cataclysm.VoidNexusDevour.ASealSwellsTwiceASecondWhenItWarnsAndIsFaintLinesWhenItIsDark",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmNexusSealShowsTest::RunTest(const FString&)
{
	using namespace CataclysmVoidNexusDevourTest;
	using FSeal = ACataclysmNexusSeal;

	FNexusRoom Room(*this);
	FSeal* Seal = Room.Floor && Room.Floor->Seals().Num() == 5 ? Room.Floor->Seals()[2] : nullptr;
	if (!TestNotNull(TEXT("set-up: a seal"), Seal))
	{
		return false;
	}
	const auto Shows = [this, Seal](const TCHAR* When, float Disc, float Lines)
	{
		const float DiscNow = OpacityOf(Seal, FSeal::GlowSection), LinesNow = OpacityOf(Seal, FSeal::LinesSection);
		TestTrue(FString::Printf(TEXT("**%s its disc is %.2f and its lines %.2f**"), When, DiscNow, LinesNow),
				 FMath::IsNearlyEqual(DiscNow, Disc, 0.001f) && FMath::IsNearlyEqual(LinesNow, Lines, 0.001f));
	};
	Shows(TEXT("lit,"), FSeal::GlowOpacity, 1.0f);

	Seal->Warn(ESealWarns::Flashing);
	TestTrue(TEXT("**it ticks while it flashes**"), Seal->IsActorTickEnabled());
	int32 Peaks = 0;
	float Least = 1.0f, Most = 0.0f, Biggest = 0.0f, Before = OpacityOf(Seal, FSeal::GlowSection);
	bool bRising = true;
	for (int32 Frame = 0; Frame < 180; ++Frame)
	{
		Seal->Tick(1.0f / 60.0f);
		const float Now = OpacityOf(Seal, FSeal::GlowSection);
		Peaks += bRising && Now < Before - 0.0001f ? 1 : 0;
		bRising = FMath::Abs(Now - Before) <= 0.0001f ? bRising : Now > Before;
		Least = FMath::Min(Least, Now);
		Most = FMath::Max(Most, Now);
		Biggest = FMath::Max(Biggest, FMath::Abs(Now - Before));
		Before = Now;
	}
	TestEqual(TEXT("**warned, it swells twice a second: six times in three**"), Peaks, 6);
	TestTrue(FString::Printf(TEXT("**between %.2f and %.2f**"), Least, Most),
			 FMath::IsNearlyEqual(Least, FSeal::GlowOpacity, 0.01f)
				 && FMath::IsNearlyEqual(Most, FSeal::BrightOpacity, 0.01f));
	TestTrue(FString::Printf(TEXT("**and never jumps (%.3f in a sixtieth of a second)**"), Biggest), Biggest <= 0.08f);

	Seal->Warn(ESealWarns::Bright);
	Shows(TEXT("while it drags"), FSeal::BrightOpacity, 1.0f);
	TestFalse(TEXT("**and it needs no tick for that**"), Seal->IsActorTickEnabled());

	Seal->SetLit(false);
	Shows(TEXT("dark, it is only lines:"), -1.0f, FSeal::DarkLinesOpacity);
	Seal->Warn(ESealWarns::Flashing);
	Shows(TEXT("dark, it does not warn:"), -1.0f, FSeal::DarkLinesOpacity);
	TestTrue(TEXT("**and says so**"), !Seal->IsLit() && Seal->Warning() == ESealWarns::None);

	Seal->Warn(ESealWarns::None);
	Seal->SetLit(true);
	Shows(TEXT("lit again"), FSeal::GlowOpacity, 1.0f);
	return true;
}

// ---------------------------------------------------------------------------
// In the fight. No brain, so nothing but its clock begins anything
// ---------------------------------------------------------------------------

/**
 * Devour, to a player who goes to no seal. For five seconds the five lit seals flash and the player slides no faster than
 * ever. For two the whole floor is marked, beneath the seals' own drawing, the seals stay bright, and the player and
 * another creature are drawn 3.5 m a second. Then the mark goes and the seals stop; the player loses what a hit of 1200%
 * takes and nothing before it; the creature, which is not its enemy, loses nothing; and the lit seal nearest the player is
 * dark. Prints "NEXUS DEVOUR".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmNexusDevourTest,
	"Cataclysm.VoidNexusDevour.ItWarnsThenDragsEverythingInThenHitsWhoeverIsOnNoLitSeal",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmNexusDevourTest::RunTest(const FString&)
{
	using namespace CataclysmVoidNexusDevourTest;

	FNexusFight Fight(*this);
	FNexus* Boss = StandTheNexus(*this, Fight, /*bWithItsBrain=*/false);
	ACataclysmEnemyCharacter* Other = Boss
		? Fight.Room.World->SpawnActor<ACataclysmEnemyCharacter>(FVector(-30000.0, 0.0, 0.0), FRotator::ZeroRotator)
		: nullptr;
	if (!TestNotNull(TEXT("set-up: another creature"), Other))
	{
		return false;
	}
	Other->DetachFromControllerPendingDestroy();
	const float OneHit = OneDevoursHit(*this, Fight, Boss);

	/** Stands both 10 m out, the player on bearing 100, and says how much nearer each is after `Seconds`. */
	const auto Drawn = [&](float Seconds)
	{
		const FVector Middle = Fight.Room.Floor->GetActorLocation();
		Fight.PutThePlayer(100.0, 1000.0);
		Other->SetActorLocation(FNexusFight::Standing(*Other, Fight.Room.At(250.0, 1000.0, 0.0)));
		Fight.Pass(Boss, Seconds);
		return FVector2D(1000.0 - Fight.PlayersDistance(), 1000.0 - FVector::Dist2D(Other->GetActorLocation(), Middle));
	};
	const auto OthersHealth = [Other]() {
		return Other->GetAbilitySystemComponent()->GetNumericAttribute(UCataclysmVitalAttributeSet::GetHealthAttribute());
	};

	const float OthersFirst = OthersHealth();
	const float Before = LostTo(Fight, [&]() {
		PassUntil(Fight, Boss, 22.5f);
		TestTrue(TEXT("**shortly before the warning it begins nothing any more**"), Boss->IsChannellingItsOwnAttack());
		TestEqual(TEXT("**and no seal flashes yet**"), SealsSaying(Fight, ESealWarns::Flashing), 0);
		PassUntil(Fight, Boss, 23.05f);
		TestEqual(TEXT("**then all five flash**"), SealsSaying(Fight, ESealWarns::Flashing), 5);
		TestEqual(TEXT("**and nothing is marked yet**"), Warnings(Fight.Room.World).Num(), 0);
	});
	const FVector2D Flashing = Drawn(1.0f);
	TestTrue(FString::Printf(TEXT("**meanwhile the player slides a metre a second (%.1f cm)**"), Flashing.X),
			 FMath::Abs(Flashing.X - Fight.Pulled(100.0)) <= 3.0);
	TestTrue(FString::Printf(TEXT("**and nothing else does (%.1f cm)**"), Flashing.Y), FMath::Abs(Flashing.Y) <= 0.5);

	const float Warned = LostTo(Fight, [&]() { PassUntil(Fight, Boss, 28.05f); });
	TestEqual(TEXT("**then the lit seals stay bright**"), SealsSaying(Fight, ESealWarns::Bright), 5);
	const ACataclysmTelegraphMarker* Mark = Boss->DevourMark();
	if (TestNotNull(TEXT("**and the floor is marked**"), Mark))
	{
		TestTrue(TEXT("**all of it: a circle from the middle to the wall**"),
				 !Mark->IsCone() && !Mark->IsLane() && !Mark->bIsGroundHazard && Mark->RadiusCm == FFigures::RoomReachCm
					 && FVector::Dist2D(Mark->GetActorLocation(), Boss->GetActorLocation()) <= 1.0);
		TInlineComponentArray<UMeshComponent*> Meshes(Mark);
		int32 OverASeal = 0;
		for (const UMeshComponent* Mesh : Meshes)
		{
			OverASeal += Mesh->TranslucencySortPriority < Fight.Room.Floor->Seals()[0]->Shape()->TranslucencySortPriority
				? 0
				: 1;
		}
		TestTrue(TEXT("**drawn beneath the seals**"), Meshes.Num() > 0 && OverASeal == 0);
	}
	FVector2D Dragged;
	const float InTheDrag = LostTo(Fight, [&]() { Dragged = Drawn(1.0f); });
	TestTrue(FString::Printf(TEXT("**and it drags the player 3.5 m a second (%.1f cm)**"), Dragged.X),
			 FMath::Abs(Dragged.X - Fight.Pulled(350.0)) <= 10.0);
	TestTrue(FString::Printf(TEXT("**and every other creature (%.1f cm)**"), Dragged.Y),
			 FMath::Abs(Dragged.Y - 350.0) <= 10.0);
	TestTrue(FString::Printf(TEXT("**nobody is hurt before it ends (%.1f)**"), Before + Warned + InTheDrag),
			 IsSameLoss(Before + Warned + InTheDrag, 0.0f));

	Fight.PutThePlayer(100.0, 1000.0);
	const float Hit = LostTo(Fight, [&]() { PassUntil(Fight, Boss, 30.05f); });
	TestTrue(FString::Printf(TEXT("**then the player takes one hit of 1200%% (%.1f)**"), Hit), IsSameLoss(Hit, OneHit));
	TestTrue(TEXT("**and the creature, which is no enemy of its, none**"), OthersHealth() == OthersFirst);
	TestEqual(TEXT("**the mark goes**"), Warnings(Fight.Room.World).Num(), 0);
	TestEqual(TEXT("**no seal warns any more**"), SealsSaying(Fight, ESealWarns::None), 5);
	TestEqual(TEXT("**and the seal nearest the player, at 72 degrees, is dark**"), DarkOnes(Fight), FString(TEXT("1")));
	TestTrue(TEXT("**it rests**"), Boss->IsChannellingItsOwnAttack());
	PassUntil(Fight, Boss, 33.05f);
	TestFalse(TEXT("**for three seconds**"), Boss->IsChannellingItsOwnAttack());
	TestEqual(TEXT("**having hit once**"), Boss->DevoursLanded, 1);
	AddInfo(FString::Printf(TEXT("NEXUS DEVOUR: in 1 s of the warning the player moved %.1f cm and another %.1f, of the "
								 "drag %.1f and %.1f; it took %.1f, and a hit of 1200%% takes %.1f"),
							Flashing.X, Flashing.Y, Dragged.X, Dragged.Y, Hit, OneHit));
	return true;
}

/**
 * On a lit seal nothing moves the player from the first flash to the hit, and the hit takes nothing; that seal is then
 * dark. It is floor from then on: it holds nobody against the pull, and at the next Devour whoever stands on it is hit.
 * Prints "NEXUS SEAL".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmNexusOnASealTest,
	"Cataclysm.VoidNexusDevour.OnALitSealNothingMovesOrHitsThePlayerAndOnADarkOneBothDo",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmNexusOnASealTest::RunTest(const FString&)
{
	using namespace CataclysmVoidNexusDevourTest;

	FNexusFight Fight(*this);
	FNexus* Boss = StandTheNexus(*this, Fight, /*bWithItsBrain=*/false);
	if (!Boss)
	{
		return false;
	}
	const float OneHit = OneDevoursHit(*this, Fight, Boss);
	PassUntil(Fight, Boss, 22.9f);
	// ITS INNER RIM, 20 cm inside, where a drag of one frame would take them off it.
	const double Bearing = ACataclysmDungeonFloor::NexusSealBearingDegrees(3);
	const double Rim = ACataclysmDungeonFloor::NexusSealFromMiddleCm - ACataclysmNexusSeal::RadiusCm + 20.0;
	Fight.PutThePlayer(Bearing, Rim);
	double Moved = 0.0;
	const float Lost = LostTo(Fight, [&]()
	{
		// READ ONE STEP BEFORE THE HIT, which puts this seal dark: from then on they are pulled again.
		PassUntil(Fight, Boss, 29.95f);
		Moved = Rim - Fight.PlayersDistance();
		PassUntil(Fight, Boss, 30.05f);
	});
	TestTrue(FString::Printf(TEXT("**on a lit seal nothing drags the player (%.1f cm)**"), Moved),
			 FMath::Abs(Moved) <= 0.5);
	TestTrue(FString::Printf(TEXT("**nor hits them (%.1f)**"), Lost), IsSameLoss(Lost, 0.0f));
	TestEqual(TEXT("**and it goes dark**"), DarkOnes(Fight), FString(TEXT("3")));

	Fight.PutThePlayer(Bearing, Rim);
	Fight.Pass(Boss, 1.0f);
	const double Slid = Rim - Fight.PlayersDistance();
	TestTrue(FString::Printf(TEXT("**dark, it does not stop the pull (%.1f cm in 1 s)**"), Slid),
			 FMath::Abs(Slid - Fight.Pulled(100.0)) <= 3.0);
	PassUntil(Fight, Boss, 59.9f);
	Fight.PutThePlayer(Bearing, Rim + 100.0);
	const float Hit = LostTo(Fight, [&]() { PassUntil(Fight, Boss, 60.05f); });
	TestTrue(FString::Printf(TEXT("**nor the next Devour (%.1f)**"), Hit), IsSameLoss(Hit, OneHit));
	AddInfo(FString::Printf(TEXT("NEXUS SEAL: lit, moved %.1f cm and lost %.1f in 7 s; dark, slid %.1f in 1 s and lost "
								 "%.1f"),
							Moved, Lost, Slid, Hit));
	return true;
}

/**
 * Six Devours, the player on a lit seal, on none and on a dark one: the seal that goes dark is each time the lit one
 * nearest them, it is lit again at the third Devour after, and from the third on two are lit, never fewer.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmNexusTwoLitTest,
	"Cataclysm.VoidNexusDevour.EachSealIsDarkForThreeDevoursAndTwoAreAlwaysLit",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmNexusTwoLitTest::RunTest(const FString&)
{
	using namespace CataclysmVoidNexusDevourTest;

	FNexusFight Fight(*this);
	FNexus* Boss = StandTheNexus(*this, Fight, /*bWithItsBrain=*/false);
	if (!Boss)
	{
		return false;
	}
	struct FPlace
	{
		double Bearing;
		double Along;
		const TCHAR* Dark;
	};
	const FPlace Places[] = {{0.0, 1450.0, TEXT("0")},		{72.0, 1450.0, TEXT("01")},	  {144.0, 1450.0, TEXT("012")},
							 {216.0, 1450.0, TEXT("123")},	{290.0, 500.0, TEXT("234")},  {220.0, 1450.0, TEXT("034")}};
	int32 FewestLit = 5;
	for (int32 Which = 0; Which < UE_ARRAY_COUNT(Places); ++Which)
	{
		const FPlace& Place = Places[Which];
		const float Hits = (Which + 1) * FFigures::RoundSeconds;
		const auto Count = [&]() { FewestLit = FMath::Min(FewestLit, Boss->LitSeals().Num()); };
		PassUntil(Fight, Boss, Hits - 0.1f, Count);
		Fight.PutThePlayer(Place.Bearing, Place.Along);
		PassUntil(Fight, Boss, Hits + 0.05f, Count);
		TestEqual(FString::Printf(TEXT("**after Devour %d, with the player at %.0f degrees and %.0f cm**"), Which + 1,
								  Place.Bearing, Place.Along),
				  DarkOnes(Fight), FString(Place.Dark));
	}
	TestEqual(TEXT("**two are always lit**"), FewestLit, 2);
	return true;
}

/**
 * The last two lit seals and a player who has every Erase of a round aimed at them, first with one wedge and then, below a
 * quarter of its health, with two: at the hit one of the two seals is ground that burns nobody, the marked ground is the
 * ground that burns, and an Erase that leaves a seal clear as it is aimed is not turned. Prints "NEXUS SPARES".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmNexusSparesASealTest,
	"Cataclysm.VoidNexusDevour.WhenItHitsOneOfTheTwoLitSealsIsNotBurningGround",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmNexusSparesASealTest::RunTest(const FString&)
{
	using namespace CataclysmVoidNexusDevourTest;

	FNexusFight Fight(*this);
	FNexus* Boss = StandTheNexus(*this, Fight, /*bWithItsBrain=*/false);
	if (!Boss)
	{
		return false;
	}
	// THE FIRST THREE DEVOURS PUT OUT SEALS 0, 1 AND 2. The two left are 3 and 4, at 216 and 288 degrees.
	for (int32 Which = 0; Which < 3; ++Which)
	{
		PassUntil(Fight, Boss, (Which + 1) * FFigures::RoundSeconds - 0.1f);
		Fight.PutThePlayer(ACataclysmDungeonFloor::NexusSealBearingDegrees(Which), 1450.0);
		PassUntil(Fight, Boss, (Which + 1) * FFigures::RoundSeconds + 0.05f);
	}
	TestEqual(TEXT("set-up: two are lit"), DarkOnes(Fight), FString(TEXT("012")));

	FString Said;
	for (int32 Round = 3; Round < 5; ++Round)
	{
		if (Round == 4)
		{
			// AND AGAIN BELOW A QUARTER. The Devour between put out seal 3 and lit seal 0, so the two are 4 and 0.
			WoundTo(Boss, 0.2f);
			TestTrue(TEXT("set-up: it erases twice"), Boss->ErasesTwice());
		}
		const int32 First = Round == 3 ? 3 : 4, Second = Round == 3 ? 4 : 0;
		const double FirstAt = ACataclysmDungeonFloor::NexusSealBearingDegrees(First);
		const double SecondAt = ACataclysmDungeonFloor::NexusSealBearingDegrees(Second);

		// AT ONE LIT SEAL, AT THE OTHER, AND BESIDE THE OTHER, at the times an Erase lands.
		const double Aimed[] = {FirstAt, SecondAt, SecondAt - 8.0};
		int32 Which = 0;
		for (const float At : {4.0f, 12.0f, 21.0f})
		{
			PassUntil(Fight, Boss, Round * FFigures::RoundSeconds + At);
			Fight.PutThePlayer(Aimed[Which], 1200.0);
			Boss->BeginEnemyAbilityWindUp(FNexus::EraseAbility, Fight.Player);
			TArray<double> Marked;
			for (const TWeakObjectPtr<ACataclysmTelegraphMarker>& Marker : Boss->Markers())
			{
				Marked.Add(Marker.IsValid() ? Marker->GetActorRotation().Yaw : -999.0);
			}
			const int32 Burning = Boss->BurningWedges().Num();
			Boss->UseEnemyAbility(FNexus::EraseAbility, Fight.Player, Fight.Player->GetActorLocation());
			const TArray<ACataclysmGroundZone*> Wedges = Boss->BurningWedges();
			bool bAsMarked = Marked.Num() == (Round == 3 ? 1 : 2) && Wedges.Num() == Burning + Marked.Num();
			for (int32 Index = 0; bAsMarked && Index < Marked.Num(); ++Index)
			{
				const double Laid = Wedges[Burning + Index]->GetActorRotation().Yaw;
				bAsMarked = FMath::Abs(FMath::UnwindDegrees(Laid - Marked[Index])) <= 0.1;
				Said += FString::Printf(TEXT(" %.1f"), FRotator::ClampAxis(Laid));
			}
			TestTrue(TEXT("**what it marked is what burns**"), bAsMarked);
			if (Which == 0 && Marked.Num() > 0)
			{
				TestTrue(TEXT("**the first leaves the other clear, so it points at the player**"),
						 FMath::Abs(FMath::UnwindDegrees(Marked[0] - FirstAt)) <= 0.1);
			}
			++Which;
		}

		PassUntil(Fight, Boss, (Round + 1) * FFigures::RoundSeconds - 0.1f);
		/** The places on a seal's rim, of 72, where a wedge reaches the player. */
		const auto Burnt = [&Fight, Boss](int32 Seal)
		{
			int32 Places = 0;
			for (int32 Place = 0; Place < 72; ++Place)
			{
				const FVector At = Fight.Room.Floor->NexusSealMiddle(Seal)
					+ FRotator(0.0, Place * 5.0, 0.0).Vector() * ACataclysmNexusSeal::RadiusCm;
				for (const ACataclysmGroundZone* Wedge : Boss->BurningWedges())
				{
					if (UCataclysmTargeting::IsBodyInCone(Wedge->GetActorLocation(), Wedge->GetActorForwardVector(), At,
														  ACataclysmPlayerCharacter::CapsuleRadiusCm(), Wedge->RadiusCm,
														  Wedge->WedgeDegrees))
					{
						++Places;
						break;
					}
				}
			}
			return Places;
		};
		const int32 OnFirst = Burnt(First), OnSecond = Burnt(Second);
		TestTrue(FString::Printf(TEXT("**when it hits, seal %d burns nobody (%d of 72 places)**"), Second, OnSecond),
				 OnSecond == 0);
		TestTrue(FString::Printf(TEXT("CONTROL: seal %d does (%d of 72)"), First, OnFirst), OnFirst > 0);
		Said += FString::Printf(TEXT(" (seal %d: %d, seal %d: %d);"), First, OnFirst, Second, OnSecond);

		// THE PLAYER GETS THROUGH THIS ONE on the first of the two, which goes dark.
		Fight.PutThePlayer(FirstAt, 1450.0);
		PassUntil(Fight, Boss, (Round + 1) * FFigures::RoundSeconds + 0.05f);
	}
	AddInfo(FString::Printf(TEXT("NEXUS SPARES: wedges at%s"), *Said));
	return true;
}

// ---------------------------------------------------------------------------
// What goes with it
// ---------------------------------------------------------------------------

/**
 * The arrows at the edge of the screen point at every lit seal while the Nexus lives, from before its first action, and at
 * no dark one. CONTROLS: none for another boss in the same room, none for no boss, and none once it is dead.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmNexusSealArrowsTest,
	"Cataclysm.VoidNexusDevour.TheArrowsPointAtEveryLitSealWhileItLives",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmNexusSealArrowsTest::RunTest(const FString&)
{
	using namespace CataclysmVoidNexusDevourTest;
	using FArrow = UCataclysmOffScreenArrow;

	FNexusFight Fight(*this);
	FNexus* Boss = StandTheNexus(*this, Fight, /*bWithItsBrain=*/false);
	if (!Boss)
	{
		return false;
	}
	Boss->bWaitsForThePlayersFirstAction = true;
	const TArray<ACataclysmNexusSeal*> Seals = Fight.Room.Floor->Seals();
	TestTrue(TEXT("**before the fight begins, at all five**"), FArrow::SealsToPointAt(Boss) == Seals);
	Seals[1]->SetLit(false);
	Seals[4]->SetLit(false);
	TestTrue(TEXT("**at no dark one**"),
			 FArrow::SealsToPointAt(Boss) == TArray<ACataclysmNexusSeal*>({Seals[0], Seals[2], Seals[3]}));

	TestEqual(TEXT("CONTROL: with no boss, at none"), FArrow::SealsToPointAt(nullptr).Num(), 0);
	const ACataclysmGatekeeperCharacter* Another = Fight.Stand<ACataclysmGatekeeperCharacter>();
	if (TestNotNull(TEXT("set-up: another boss"), Another))
	{
		TestEqual(TEXT("CONTROL: for another boss, at none"), FArrow::SealsToPointAt(Another).Num(), 0);
	}
	Boss->bWaitsForThePlayersFirstAction = false;
	KillTheNexus(Fight.Player, Boss);
	TestTrue(TEXT("set-up: it is dead"), UCataclysmSkillEffects::IsDead(Boss));
	TestEqual(TEXT("**and once it is dead, at none**"), FArrow::SealsToPointAt(Boss).Num(), 0);
	return true;
}

/**
 * Killed while its second Devour drags, it leaves no mark on the floor and every seal lit and still, and in the two seconds
 * after it nothing drags the player and nothing hits them.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmNexusDeathInADevourTest,
	"Cataclysm.VoidNexusDevour.KilledInADevourItLeavesNoMarkHitsNobodyAndLightsEverySeal",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmNexusDeathInADevourTest::RunTest(const FString&)
{
	using namespace CataclysmVoidNexusDevourTest;

	FNexusFight Fight(*this);
	FNexus* Boss = StandTheNexus(*this, Fight, /*bWithItsBrain=*/false);
	if (!Boss)
	{
		return false;
	}
	PassUntil(Fight, Boss, 58.5f);
	TestTrue(TEXT("set-up: one seal is dark"), DarkOnes(Fight).Len() == 1);
	TestEqual(TEXT("set-up: and the floor is marked"), Warnings(Fight.Room.World).Num(), 1);

	KillTheNexus(Fight.Player, Boss);
	TestTrue(TEXT("set-up: it is dead"), UCataclysmSkillEffects::IsDead(Boss));
	TestEqual(TEXT("**the mark goes**"), Warnings(Fight.Room.World).Num(), 0);
	TestEqual(TEXT("**every seal is lit**"), DarkOnes(Fight), FString());
	TestEqual(TEXT("**and warns of nothing**"), SealsSaying(Fight, ESealWarns::None), 5);

	Fight.PutThePlayer(108.0, 1000.0);
	const float Lost = LostTo(Fight, [&]() { Fight.Pass(Boss, 2.0f); });
	const double Drawn = 1000.0 - Fight.PlayersDistance();
	TestTrue(FString::Printf(TEXT("**nothing drags the player (%.1f cm)**"), Drawn), FMath::Abs(Drawn) <= 0.5);
	TestTrue(FString::Printf(TEXT("**and nothing hits them (%.1f)**"), Lost), IsSameLoss(Lost, 0.0f));
	return true;
}

/**
 * Killed by the damage its own Devour gave back, it dies and nothing of a living Nexus follows in that step: it does not hang tired over its
 * death, and the threads of its pull, which its death ended, are not made anew.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmNexusKilledByItsOwnDevourTest,
	"Cataclysm.VoidNexusDevour.KilledByWhatItsOwnDevourGaveBackItDiesAndDoesNotHangTired",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmNexusKilledByItsOwnDevourTest::RunTest(const FString&)
{
	using namespace CataclysmVoidNexusDevourTest;
	using Vital = UCataclysmVitalAttributeSet;

	FNexusFight Fight(*this);
	FNexus* Boss = StandTheNexus(*this, Fight, /*bWithItsBrain=*/false);
	if (!Boss)
	{
		return false;
	}
	// ITS ROARS LONG BEFORE THE HIT: while it roars it takes little damage, and what is asked here is a blow that kills it.
	PassUntil(Fight, Boss, 0.5f);
	WoundTo(Boss, 0.2f);
	PassUntil(Fight, Boss, 29.9f);
	TestFalse(TEXT("set-up: it roars no more"), Boss->IsChangingPhase());
	TestEqual(TEXT("set-up: its first Devour has not hit"), Boss->DevoursLanded, 0);

	// ONE HEALTH LEFT, AND A PLAYER OFF EVERY SEAL WHO GIVES THE WHOLE OF A HIT BACK.
	Fight.PutThePlayer(100.0, 1000.0);
	Boss->GetAbilitySystemComponent()->SetNumericAttributeBase(Vital::GetHealthAttribute(), 1.0f);
	const auto GivesBack = [&Fight]()
	{
		Fight.Player->GetAbilitySystemComponent()->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetRetaliationAttribute(), 100.0f);
	};
	GivesBack();
	Fight.Pass(Boss, 0.3f, GivesBack);
	TestEqual(TEXT("set-up: its Devour has hit"), Boss->DevoursLanded, 1);
	if (!TestTrue(TEXT("set-up: what the hit gave back killed it"), UCataclysmSkillEffects::IsDead(Boss)))
	{
		return false;
	}

	TestEqual(TEXT("**every seal is lit, the one the player used too**"), DarkOnes(Fight), FString());
	TestEqual(TEXT("**and no mark is left on the floor**"), Warnings(Fight.Room.World).Num(), 0);
	const UAnimSequence* const Tired = Boss->OwnClip(FCataclysmVoidNexusMoves::Spent);
	if (Tired)
	{
		TestTrue(TEXT("**IT DOES NOT HANG TIRED OVER ITS DEATH**"), Boss->LastPlayedAnimation.Get() != Tired);
	}
	else
	{
		CataclysmTestSkip::ReportSkippedHalf(*this, TEXT("the Void Nexus's own body is not here, so that no tiredness is played over its death is not checked"));
	}
	TestFalse(TEXT("**and no thread of its pull is made anew after its death ended them**"), Boss->LooksHeld().Threads.IsValid());
	Fight.Pass(Boss, 0.5f);
	TestFalse(TEXT("**nor in the steps after it**"), Boss->LooksHeld().Threads.IsValid());
	TestTrue(TEXT("**nor a tiredness**"), !Tired || Boss->LastPlayedAnimation.Get() != Tired);
	return true;
}

/**
 * It roars as it crosses 60% of its health, for 2.5 seconds, and its Erase is still one wedge. The roar at a quarter,
 * crossed while a Devour drags, is not played over that Devour's own clip but when it has hit, and it still hits on time.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmNexusFirstRoarTest,
	"Cataclysm.VoidNexusDevour.AtSixtyPercentItRoarsAndARoarInADragIsPlayedAfterTheHit",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmNexusFirstRoarTest::RunTest(const FString&)
{
	using namespace CataclysmVoidNexusDevourTest;

	FNexusFight Fight(*this);
	FNexus* Boss = StandTheNexus(*this, Fight, /*bWithItsBrain=*/false);
	if (!Boss)
	{
		return false;
	}
	// WHERE THE GOLEM'S ART IS ABSENT ANOTHER CLIP STANDS FOR ITS ROAR: what is asked is when it is played.
	if (!Boss->SoulfallAnimation)
	{
		Boss->SoulfallAnimation = LoadObject<UAnimSequence>(
			nullptr, TEXT("/Game/Characters/Mannequins/Anims/Unarmed/Attack/MM_Attack_01.MM_Attack_01"));
	}
	const UAnimSequence* Roar = Boss->SoulfallAnimation;
	if (!TestNotNull(TEXT("set-up: a clip for its roar"), Roar))
	{
		return false;
	}
	PassUntil(Fight, Boss, 5.0f);
	WoundTo(Boss, 0.61f);
	TestFalse(TEXT("**at 61% it has not roared**"), Boss->IsChangingPhase() || Boss->LastPlayedAnimation == Roar);
	WoundTo(Boss, 0.599f);
	TestTrue(TEXT("**as it crosses 60% it roars**"), Boss->IsChangingPhase() && Boss->LastPlayedAnimation == Roar);
	Fight.Pass(Boss, 2.4f);
	TestTrue(TEXT("**for two and a half seconds**"), Boss->IsChangingPhase());
	Fight.Pass(Boss, 0.2f);
	TestFalse(TEXT("**and no longer**"), Boss->IsChangingPhase());
	TestFalse(TEXT("**and its Erase is still one wedge**"), Boss->ErasesTwice());

	PassUntil(Fight, Boss, 29.0f);
	Boss->LastPlayedAnimation = nullptr;
	WoundTo(Boss, 0.25f);
	TestTrue(TEXT("**at a quarter, while a Devour drags, a roar is due**"),
			 Boss->IsChangingPhase() && Boss->ErasesTwice());
	PassUntil(Fight, Boss, 29.9f);
	TestFalse(TEXT("**it is not played over the Devour**"), Boss->LastPlayedAnimation == Roar);
	TestEqual(TEXT("**which has not hit yet**"), Boss->DevoursLanded, 0);
	PassUntil(Fight, Boss, 30.05f);
	TestEqual(TEXT("**and hits on time**"), Boss->DevoursLanded, 1);
	TestTrue(TEXT("**and then it is played**"), Boss->LastPlayedAnimation == Roar);
	return true;
}

#endif // WITH_AUTOMATION_TESTS
