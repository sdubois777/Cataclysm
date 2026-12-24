// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmProjectile.h"
#include "AbilitySystem/CataclysmTargeting.h"
#include "AbilitySystem/CataclysmTeams.h"
#include "AbilitySystem/CataclysmTelegraphMarker.h"
#include "Character/CataclysmAbyssalWardenBossCharacter.h"
#include "Character/CataclysmCenturionCharacter.h"
#include "Character/CataclysmChampionCharacter.h"
#include "Character/CataclysmEnemyController.h"
#include "Character/CataclysmGatekeeperCharacter.h"
#include "Character/CataclysmWardenCracks.h"
#include "Components/CapsuleComponent.h"
#include "Dungeon/CataclysmFloorBrief.h"
#include "Dungeon/CataclysmFloorPopulation.h"
#include "Math/RandomStream.h"
#include "Misc/ScopeExit.h"
#include "Tests/CataclysmTestWorld.h"
#include "Tests/CataclysmVoidNexusFixture.h"

/**
 * The bosses of the last floors, approved by the owner on 2026-12-23 ("The bosses of the last floors" in
 * `docs/Cataclysm_GDD_v2.md`): the Abyssal Warden as the boss of Demonic boss floors and the Champion as War's. That a Rift
 * holds the Warden's boss class with the Gatekeeper's figures, and that a load finds it, is in `Cataclysm.RiftAltars.`.
 *
 * THE ROOM IS THE VOID NEXUS'S, a round built floor 18 m to its wall, because a crack and a line ask the floor where it ends.
 */
namespace CataclysmFloorBossesTest
{
	using FWarden = ACataclysmAbyssalWardenBossCharacter;
	using FChampion = ACataclysmChampionCharacter;
	using CataclysmVoidNexusTest::FNexusFight;
	using CataclysmVoidNexusTest::IsSameLoss;
	using CataclysmVoidNexusTest::LostTo;
	using CataclysmVoidNexusTest::Warnings;
	using CataclysmVoidNexusTest::WoundTo;

	/** A boss of the last floor in the middle of the room, and a player who can live through all of it. */
	template <typename T>
	T* StandTheFloorBoss(FAutomationTestBase& Test, FNexusFight& Fight, bool bWithItsBrain)
	{
		T* Boss = Fight.Player ? Fight.Stand<T>() : nullptr;
		if (!Test.TestNotNull(TEXT("set-up: the boss stands in the room"), Boss))
		{
			return nullptr;
		}
		Boss->bIsACataclysmArenaBoss = false;
		Boss->SetRarityStep(ACataclysmEnemyCharacter::FirstBossRarityStep);
		Boss->SetActorLocation(FNexusFight::Standing(*Boss, Fight.Room.Floor->ExitWorld()));
		Fight.GiveThePlayerHealth();
		Boss->SetHealth(100000.0f);
		Boss->SetAttackDamage(100.0f);
		if (!bWithItsBrain)
		{
			Boss->DetachFromControllerPendingDestroy();
		}
		return Boss;
	}

	/** Whether somebody standing at `From` can walk straight out of every circle, asked in far smaller steps than the rule. */
	bool CanWalkOut(const FCataclysmWardenCracks::FRoar& Roar, const TArray<FVector2D>& Circles,
					TFunctionRef<bool(const FVector2D&)> bIsFloor)
	{
		constexpr int32 Ways = 720;
		constexpr double Step = 5.0;
		const double Walk = FCataclysmWardenCracks::WalkCm(Roar.WarningSeconds);
		const auto Struck = [&](const FVector2D& At)
		{
			if ((At - Roar.Ring).Size() < Roar.RingRadiusCm + Roar.PlayerRadiusCm)
			{
				return true;
			}
			for (const FVector2D& Circle : Circles)
			{
				if ((At - Circle).Size() < FCataclysmWardenCracks::RadiusCm + Roar.PlayerRadiusCm)
				{
					return true;
				}
			}
			return false;
		};
		if (!Struck(Roar.Player))
		{
			return true;
		}
		for (int32 Way = 0; Way < Ways; ++Way)
		{
			const double Angle = UE_DOUBLE_TWO_PI * Way / Ways;
			const FVector2D Along(FMath::Cos(Angle), FMath::Sin(Angle));
			for (double Gone = Step; Gone <= Walk; Gone += Step)
			{
				const FVector2D At = Roar.Player + Along * Gone;
				if (!bIsFloor(At))
				{
					break;
				}
				if (!Struck(At))
				{
					return true;
				}
			}
		}
		return false;
	}

	float FloorBossTestHealthOf(const AActor* Actor)
	{
		const UAbilitySystemComponent* System = UCataclysmTargeting::AbilitySystemOf(Actor);
		return System ? System->GetNumericAttribute(UCataclysmVitalAttributeSet::GetHealthAttribute()) : -1.0f;
	}

	/** Somebody on the players' side who stands exactly there. */
	ACataclysmEnemyCharacter* SomebodyAt(UWorld* World, const FVector& Where)
	{
		ACataclysmEnemyCharacter* Target = World->SpawnActor<ACataclysmEnemyCharacter>(
			ACataclysmEnemyCharacter::StaticClass(), FVector(40000.0, 40000.0, 0.0), FRotator::ZeroRotator);
		if (Target)
		{
			Target->SetGenericTeamId(UCataclysmTeams::IdFor(ECataclysmTeam::Players));
			Target->SetHealth(100000.0f);
			Target->SetActorLocation(Where);
		}
		return Target;
	}

	/** Turns the body to the player by hand, because nothing moves a character's rotation in a test world. */
	void FaceThePlayer(const FNexusFight& Fight, ACataclysmEnemyCharacter* Boss)
	{
		if (!Boss->IsCharging())
		{
			FVector Toward = Fight.Player->GetActorLocation() - Boss->GetActorLocation();
			Toward.Z = 0.0;
			Boss->SetActorRotation(Toward.Rotation());
		}
	}

	/** Stands the player this far from the boss, on the side of the room's middle, so that both stay in the room. */
	void StandThemApart(const FNexusFight& Fight, const ACataclysmEnemyCharacter* Boss, double Apart)
	{
		FVector ToTheMiddle = Fight.Room.Floor->GetActorLocation() - Boss->GetActorLocation();
		ToTheMiddle.Z = 0.0;
		const FVector Feet = FVector(Boss->GetActorLocation().X, Boss->GetActorLocation().Y, Fight.Room.At(0.0, 0.0, 0.0).Z);
		Fight.Player->SetActorLocation(
			FNexusFight::Standing(*Fight.Player, Feet + ToTheMiddle.GetSafeNormal(1.0, FVector::ForwardVector) * Apart));
	}

	/** Where the two bodies touch, which is within the reach of its fist. */
	double WhereTheyTouch(const FNexusFight& Fight, const ACataclysmEnemyCharacter* Boss)
	{
		return Boss->GetCapsuleComponent()->GetScaledCapsuleRadius()
			+ Fight.Player->GetCapsuleComponent()->GetScaledCapsuleRadius() + 2.0;
	}
}

#define CATACLYSM_FLOOR_BOSS_TEST(TestClass, TestName) \
	IMPLEMENT_SIMPLE_AUTOMATION_TEST(TestClass, TestName, \
		EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter) \
	bool TestClass::RunTest(const FString& Parameters)

// ---------------------------------------------------------------------------
// The way out of a roar
// ---------------------------------------------------------------------------

/**
 * The order: "A way out of every roar is always left; a test over many random layouts of cracks proves it." 4,000 layouts:
 * a walled room of random size, up to four cracks near the player, the Warden at any distance from touching the player on.
 * Every set of cracks the rule breaks open is walked out of by a search with 45 times the directions and a tenth of the
 * step. CONTROL: with every crack broken open, some of the same layouts leave no way out, so the search can say no.
 */
CATACLYSM_FLOOR_BOSS_TEST(FCataclysmFloorBossWayOutTest, "Cataclysm.FloorBosses.EveryRoarLeavesAWayOutOverRandomCracks")
{
	using namespace CataclysmFloorBossesTest;
	FRandomStream Draw(20261223);
	constexpr int32 Layouts = 4000;
	int32 NoWayOut = 0;
	int32 NoWayWithAll = 0;
	int32 LeftSomeShut = 0;
	int32 DoesNotRoar = 0;
	int32 HeldBackInTheOpen = 0;
	for (int32 Layout = 0; Layout < Layouts; ++Layout)
	{
		const bool bInTheOpen = Layout % 4 == 0;
		const FVector2D Half(Draw.FRandRange(500.0f, 2000.0f), Draw.FRandRange(500.0f, 2000.0f));
		const auto IsFloor = [&](const FVector2D& At)
		{
			return bInTheOpen || (FMath::Abs(At.X) <= Half.X && FMath::Abs(At.Y) <= Half.Y);
		};
		FCataclysmWardenCracks::FRoar Roar;
		Roar.PlayerRadiusCm = ACataclysmPlayerCharacter::CapsuleRadiusCm();
		Roar.RoarersRadiusCm = ACataclysmAbyssalWardenCharacter::WardenCapsuleRadius * 2.0736f;
		Roar.RingRadiusCm = ACataclysmAbyssalWardenCharacter::MoltenRoarRadiusCm;
		Roar.WarningSeconds = ACataclysmAbyssalWardenCharacter::MoltenRoarWindUpSeconds;
		const FVector2D Inside = Half - FVector2D(Roar.PlayerRadiusCm, Roar.PlayerRadiusCm);
		Roar.Player = FVector2D(Draw.FRandRange(-Inside.X, Inside.X), Draw.FRandRange(-Inside.Y, Inside.Y));
		const float Angle = Draw.FRandRange(0.0f, UE_TWO_PI);
		const float Apart = Draw.FRandRange(Roar.PlayerRadiusCm + Roar.RoarersRadiusCm, 1200.0f);
		Roar.Ring = Roar.Player + FVector2D(FMath::Cos(Angle), FMath::Sin(Angle)) * Apart;

		TArray<FVector2D> Cracks;
		for (int32 Left = Draw.RandRange(0, FCataclysmWardenCracks::MostOpen); Left > 0; --Left)
		{
			const float Way = Draw.FRandRange(0.0f, UE_TWO_PI);
			Cracks.Add(Roar.Player + FVector2D(FMath::Cos(Way), FMath::Sin(Way)) * Draw.FRandRange(0.0f, 900.0f));
		}
		NoWayWithAll += CanWalkOut(Roar, Cracks, IsFloor) ? 0 : 1;

		const TOptional<TArray<int32>> Opening = FCataclysmWardenCracks::ThatBreakOpen(Roar, Cracks, IsFloor);
		if (!Opening.IsSet())
		{
			++DoesNotRoar;
			HeldBackInTheOpen += bInTheOpen ? 1 : 0;
			continue;
		}
		TArray<FVector2D> Broken;
		for (const int32 Index : *Opening)
		{
			Broken.Add(Cracks[Index]);
		}
		LeftSomeShut += Broken.Num() < Cracks.Num() ? 1 : 0;
		if (!CanWalkOut(Roar, Broken, IsFloor))
		{
			++NoWayOut;
			AddError(FString::Printf(TEXT("layout %d: no way out of the roar and %d of %d cracks"), Layout, Broken.Num(),
									 Cracks.Num()));
		}
	}
	AddInfo(FString::Printf(TEXT("WARDEN WAY OUT: %d layouts; %d roars left no way out; %d left a crack shut; %d were not made; "
								 "with every crack %d would have left no way out"),
							Layouts, NoWayOut, LeftSomeShut, DoesNotRoar, NoWayWithAll));
	TestEqual(TEXT("**no roar leaves the player no way out**"), NoWayOut, 0);
	TestEqual(TEXT("**where there is no wall it can always roar**"), HeldBackInTheOpen, 0);
	TestTrue(TEXT("CONTROL: with every crack broken open some would leave none"), NoWayWithAll > 10);

	// IN A CORNER WITH THE WARDEN AGAINST THEM, no walk of 5.6 m leaves the ring, so it must not roar at all.
	FCataclysmWardenCracks::FRoar Corner;
	Corner.PlayerRadiusCm = 42.0f;
	Corner.RoarersRadiusCm = 100.0f;
	Corner.RingRadiusCm = 650.0f;
	Corner.WarningSeconds = 2.0f;
	Corner.Player = FVector2D(43.0, 43.0);
	Corner.Ring = FVector2D(145.0, 145.0);
	const auto InTheCorner = [](const FVector2D& At) { return At.X >= 0.0 && At.Y >= 0.0; };
	TestFalse(TEXT("**in a corner with the Warden against the player it does not roar**"),
			  FCataclysmWardenCracks::ThatBreakOpen(Corner, {}, InTheCorner).IsSet());
	TestTrue(TEXT("CONTROL: with no walls there it does"),
			 FCataclysmWardenCracks::ThatBreakOpen(Corner, {}, [](const FVector2D&) { return true; }).IsSet());
	return true;
}

// ---------------------------------------------------------------------------
// The Abyssal Warden as a boss
// ---------------------------------------------------------------------------

CATACLYSM_FLOOR_BOSS_TEST(FCataclysmFloorBossRoarTest,
	"Cataclysm.FloorBosses.TheRoarBreaksTheCracksOpenAndStrikesOnceAndACrackAloneHurtsNobody")
{
	using namespace CataclysmFloorBossesTest;
	FNexusFight Fight(*this);
	FWarden* Boss = StandTheFloorBoss<FWarden>(*this, Fight, /*bWithItsBrain=*/false);
	if (!Boss)
	{
		return false;
	}
	// WHAT ONE ROAR TAKES FROM SOMEBODY IN THE RING, with no crack open.
	Fight.PutThePlayer(0.0, 400.0);
	Boss->BeginEnemyAbilityWindUp(FWarden::MoltenRoarAbility, Fight.Player);
	const float InTheRing = LostTo(Fight, [&] {
		Boss->UseEnemyAbility(FWarden::MoltenRoarAbility, Fight.Player, Fight.Player->GetActorLocation());
	});
	TestTrue(FString::Printf(TEXT("set-up: the ring strikes (%.1f)"), InTheRing), InTheRing > 1.0f);

	// TWO CRACKS THE PLAYER STANDS IN, 10 m FROM THE WARDEN, BEYOND ITS RING.
	Boss->OpenACrack(Fight.Room.At(0.0, 1000.0, 0.0));
	Boss->OpenACrack(Fight.Room.At(0.0, 1100.0, 0.0));
	Fight.PutThePlayer(0.0, 1000.0);
	TestEqual(TEXT("**a crack that lies open hurts nobody**"),
			  LostTo(Fight, [&] { Fight.Pass(Boss, 1.0f); }), 0.0f, 0.2f);
	TestEqual(TEXT("two lie open"), Boss->OpenCracks().Num(), 2);

	Boss->BeginEnemyAbilityWindUp(FWarden::MoltenRoarAbility, Fight.Player);
	TestEqual(TEXT("**the wind-up marks both**"), Boss->CracksBreakingOpen(), 2);
	int32 Circles = 0;
	for (const ACataclysmTelegraphMarker* Warning : Warnings(Fight.Room.World))
	{
		Circles += FMath::IsNearlyEqual(Warning->RadiusCm, FCataclysmWardenCracks::RadiusCm, 0.1f) ? 1 : 0;
	}
	TestEqual(TEXT("**with a circle of 3 m each**"), Circles, 2);
	const float InTheCracks = LostTo(Fight, [&] {
		Boss->UseEnemyAbility(FWarden::MoltenRoarAbility, Fight.Player, Fight.Player->GetActorLocation());
	});
	TestTrue(FString::Printf(TEXT("**the cracks strike as the ring does, and once** (%.1f against %.1f)"), InTheCracks, InTheRing),
			 IsSameLoss(InTheCracks, InTheRing));
	TestEqual(TEXT("**and they close**"), Boss->OpenCracks().Num(), 0);

	// CONTROL: THE SAME PLACE WITH NO CRACK.
	Boss->BeginEnemyAbilityWindUp(FWarden::MoltenRoarAbility, Fight.Player);
	TestEqual(TEXT("CONTROL: with no crack there the roar does not reach"), LostTo(Fight, [&] {
				  Boss->UseEnemyAbility(FWarden::MoltenRoarAbility, Fight.Player, Fight.Player->GetActorLocation());
			  }), 0.0f, 0.2f);
	return true;
}

CATACLYSM_FLOOR_BOSS_TEST(FCataclysmFloorBossCracksTest,
	"Cataclysm.FloorBosses.ChargesAndSplitsLeaveCracksNeverMoreThanFourAndDeathClosesThem")
{
	using namespace CataclysmFloorBossesTest;
	FNexusFight Fight(*this);
	FWarden* Boss = StandTheFloorBoss<FWarden>(*this, Fight, /*bWithItsBrain=*/false);
	if (!Boss)
	{
		return false;
	}
	// THE CHARGE: 12 m, AND A CRACK WHERE IT STOPS.
	Fight.PutThePlayer(180.0, 900.0);
	const FVector Middle = Boss->GetActorLocation();
	Boss->UseEnemyAbility(FWarden::StampedeAbility, Fight.Player, Fight.Room.At(0.0, FWarden::BossStampedeRangeCm, 0.0));
	Fight.Pass(Boss, FWarden::StampedeAnimationSeconds * 0.5f);
	TestEqual(TEXT("none while it still charges"), Boss->OpenCracks().Num(), 0);
	Fight.Pass(Boss, FWarden::StampedeAnimationSeconds * 0.5f + 0.1f);
	TestEqual(TEXT("**it ran 12 m in its clip's time**"),
			  static_cast<float>(FVector::Dist2D(Middle, Boss->GetActorLocation())), FWarden::BossStampedeRangeCm, 5.0f);
	if (!TestEqual(TEXT("**and left a crack**"), Boss->OpenCracks().Num(), 1))
	{
		return false;
	}
	TestTrue(TEXT("**where it stopped**"), FVector::Dist2D(Boss->OpenCracks()[0], Boss->GetActorLocation()) < 5.0);

	// SPLIT THE FLOOR: from the middle toward the player, 12 m whatever their distance, and a crack at its end.
	Boss->SetActorLocation(Middle);
	Boss->OpenACrack(Fight.Room.At(90.0, 1500.0, 0.0));
	const FVector2D TheWay = FVector2D(-1.0, 0.0);
	ACataclysmEnemyCharacter* Beyond = SomebodyAt(Fight.Room.World, Fight.Room.At(180.0, 1100.0, 100.0));
	ACataclysmEnemyCharacter* Aside = SomebodyAt(Fight.Room.World, Fight.Room.At(180.0, 700.0, 100.0) + FVector(0.0, 400.0, 0.0));
	if (!TestTrue(TEXT("set-up: two more stand there"), Beyond && Aside))
	{
		return false;
	}
	const float BeyondBefore = FloorBossTestHealthOf(Beyond);
	const float AsideBefore = FloorBossTestHealthOf(Aside);
	Boss->BeginEnemyAbilityWindUp(FWarden::SplitTheFloorAbility, Fight.Player);
	TestEqual(TEXT("**it marks one line**"), Warnings(Fight.Room.World).Num(), 1);
	const float Split = LostTo(Fight, [&] {
		Boss->UseEnemyAbility(FWarden::SplitTheFloorAbility, Fight.Player, Fight.Player->GetActorLocation());
	});
	TestTrue(FString::Printf(TEXT("**the line strikes the player** (%.1f)"), Split), Split > 1.0f);
	TestTrue(TEXT("**and whoever stands behind them on it**"), FloorBossTestHealthOf(Beyond) < BeyondBefore);
	TestEqual(TEXT("CONTROL: nobody 4 m beside it"), FloorBossTestHealthOf(Aside), AsideBefore, 0.01f);
	TestEqual(TEXT("the mark is gone"), Warnings(Fight.Room.World).Num(), 0);
	TArray<FVector> Open = Boss->OpenCracks();
	if (!TestEqual(TEXT("three lie open"), Open.Num(), 3))
	{
		return false;
	}
	TestTrue(TEXT("**the third at the line's end**"),
			 FVector2D::Distance(FVector2D(Open[2]), FVector2D(Middle) + TheWay * FWarden::SplitLengthCm) < 60.0);

	// A FIFTH CLOSES THE OLDEST.
	const FVector Second = Open[1];
	Boss->OpenACrack(Fight.Room.At(270.0, 800.0, 0.0));
	TestEqual(TEXT("four lie open"), Boss->OpenCracks().Num(), FCataclysmWardenCracks::MostOpen);
	Boss->OpenACrack(Fight.Room.At(270.0, 1200.0, 0.0));
	Open = Boss->OpenCracks();
	TestEqual(TEXT("**and with a fifth still four**"), Open.Num(), FCataclysmWardenCracks::MostOpen);
	TestTrue(TEXT("**the oldest having closed**"), Open[0].Equals(Second, 1.0));

	// A LINE AND A CHARGE THAT MEET A WALL LEAVE THEIR CRACK BEFORE IT. The room's floor ends 18 m from its middle.
	const auto LiesInTheRoom = [&](const FVector& Crack)
	{
		return FVector::Dist2D(Crack, Fight.Room.Floor->GetActorLocation()) < ACataclysmDungeonFloor::NexusRoomWallRadiusCm;
	};
	Boss->SetActorLocation(Fight.Room.At(0.0, 1300.0, 0.0) + FVector(0.0, 0.0, Middle.Z - Fight.Room.At(0.0, 0.0, 0.0).Z));
	Fight.PutThePlayer(0.0, 1550.0);
	Boss->BeginEnemyAbilityWindUp(FWarden::SplitTheFloorAbility, Fight.Player);
	Boss->UseEnemyAbility(FWarden::SplitTheFloorAbility, Fight.Player, Fight.Player->GetActorLocation());
	TestTrue(TEXT("**the crack of a line that meets the wall lies in the room**"), LiesInTheRoom(Boss->OpenCracks().Last()));
	Fight.PutThePlayer(180.0, 900.0);
	const FVector LinesCrack = Boss->OpenCracks().Last();
	Boss->UseEnemyAbility(FWarden::StampedeAbility, Fight.Player, Fight.Room.At(0.0, 1300.0 + FWarden::BossStampedeRangeCm, 0.0));
	Fight.Pass(Boss, FWarden::StampedeAnimationSeconds + 0.3f);
	TestFalse(TEXT("a charge into the wall leaves one of its own"), Boss->OpenCracks().Last().Equals(LinesCrack, 1.0));
	TestTrue(TEXT("**and it lies in the room**"), LiesInTheRoom(Boss->OpenCracks().Last()));

	// ITS DEATH CLOSES THEM ALL.
	FCataclysmHitDelivery Delivery;
	Delivery.bCannotCriticallyStrike = true;
	Delivery.bCannotBeEvaded = true;
	Delivery.bCannotBeMitigated = true;
	UCataclysmSkillEffects::ApplyDirectDamage(Fight.Player, Boss, 1.0e9f, Delivery);
	TestTrue(TEXT("set-up: it died"), UCataclysmSkillEffects::IsDead(Boss));
	TestEqual(TEXT("**its death closes them**"), Boss->OpenCracks().Num(), 0);
	return true;
}

/**
 * From half health on: three charges, then a roar, and so again. Played by its own brain. The body is turned by hand,
 * because nothing moves a character's rotation in a test world, and the player is put back after each shove.
 */
CATACLYSM_FLOOR_BOSS_TEST(FCataclysmFloorBossRowTest, "Cataclysm.FloorBosses.FromHalfHealthItChargesThreeTimesAndRoars")
{
	using namespace CataclysmFloorBossesTest;
	FNexusFight Fight(*this);
	FWarden* Boss = StandTheFloorBoss<FWarden>(*this, Fight, /*bWithItsBrain=*/true);
	const ACataclysmEnemyController* Brain = Boss ? Cast<ACataclysmEnemyController>(Boss->GetController()) : nullptr;
	if (!TestNotNull(TEXT("set-up: with its brain"), Brain))
	{
		return false;
	}
	WoundTo(Boss, 0.45f);
	TestEqual(TEXT("set-up: the second phase"), Boss->CurrentPhase(), 2);
	TestTrue(TEXT("**half health begins a row**"), Boss->IsInARow());

	FString Moves;
	int32 MostCracks = 0;
	int32 Before = INDEX_NONE;
	const auto Watch = [&]
	{
		Fight.PutThePlayer(0.0, 600.0);
		if (!Boss->IsCharging())
		{
			FVector Toward = Fight.Player->GetActorLocation() - Boss->GetActorLocation();
			Toward.Z = 0.0;
			Boss->SetActorRotation(Toward.Rotation());
		}
		MostCracks = FMath::Max(MostCracks, Boss->OpenCracks().Num());
		if (Brain->WindingUpAbility != Before && Brain->WindingUpAbility != INDEX_NONE)
		{
			Moves += FString::FromInt(Brain->WindingUpAbility);
		}
		Before = Brain->WindingUpAbility;
	};
	for (int32 Step = 0; Step < 600 && Moves.Len() < 8; ++Step)
	{
		Fight.Pass(Boss, 0.05f, Watch);
	}
	AddInfo(FString::Printf(TEXT("WARDEN ROW: %s (0 roar, 1 charge, 2 split), at most %d cracks"), *Moves, MostCracks));
	TestTrue(TEXT("**three charges and a roar**"), Moves.StartsWith(TEXT("1110")));
	TestTrue(TEXT("**and no roar without three charges before it**"),
			 !Moves.Replace(TEXT("1110"), TEXT("")).Contains(TEXT("0")));
	TestTrue(TEXT("each charge left its crack"), MostCracks >= 3);
	return true;
}

CATACLYSM_FLOOR_BOSS_TEST(FCataclysmFloorBossBetweenRowsTest, "Cataclysm.FloorBosses.BetweenTwoRowsItSplitsTheFloorAndUsesItsFists")
{
	using namespace CataclysmFloorBossesTest;
	// THE MOVES AS LETTERS: R roar, C charge, S split, f a fist. 40 seconds with the player at its feet and again at 8 m.
	const TCHAR Letters[] = {TEXT('R'), TEXT('C'), TEXT('S')};
	for (const bool bAtItsFeet : {true, false})
	{
		FNexusFight Fight(*this);
		FWarden* Boss = StandTheFloorBoss<FWarden>(*this, Fight, /*bWithItsBrain=*/true);
		const ACataclysmEnemyController* Brain = Boss ? Cast<ACataclysmEnemyController>(Boss->GetController()) : nullptr;
		if (!TestNotNull(TEXT("set-up: with its brain"), Brain))
		{
			return false;
		}
		const FCataclysmEnemyAbility Split = Boss->EnemyAbilities()[FWarden::SplitTheFloorAbility];
		TestEqual(TEXT("**Split the Floor strikes for 200%**"), Split.DamagePercent, 200.0f);
		TestEqual(TEXT("**and every 8 seconds**"), Split.CooldownSeconds, 8.0f);
		const double Apart = bAtItsFeet ? WhereTheyTouch(Fight, Boss) : 800.0;
		StandThemApart(Fight, Boss, Apart);
		WoundTo(Boss, 0.45f);

		FString Moves;
		TArray<float> Roars;
		int32 Before = INDEX_NONE;
		int32 Fists = Brain->AttacksOrdered;
		const auto Watch = [&]
		{
			if (!Boss->IsCharging())
			{
				StandThemApart(Fight, Boss, Apart);
				FaceThePlayer(Fight, Boss);
			}
			if (Brain->WindingUpAbility != Before && Brain->WindingUpAbility >= 0 && Brain->WindingUpAbility < 3)
			{
				Moves.AppendChar(Letters[Brain->WindingUpAbility]);
				if (Brain->WindingUpAbility == FWarden::MoltenRoarAbility)
				{
					Roars.Add(Fight.Room.World->GetTimeSeconds());
				}
			}
			Before = Brain->WindingUpAbility;
			for (; Fists < Brain->AttacksOrdered; ++Fists)
			{
				Moves.AppendChar(TEXT('f'));
			}
		};
		Fight.Pass(Boss, 40.0f, Watch);
		const FString Where = bAtItsFeet ? TEXT("at its feet: ") : TEXT("at 8 m: ");
		AddInfo(FString::Printf(TEXT("WARDEN BETWEEN ROWS %s%s; %.1f s from the first roar to the second"), *Where, *Moves,
								Roars.Num() > 1 ? Roars[1] - Roars[0] : -1.0f));
		// WHAT STANDS BEFORE EACH ROW BUT THE FIRST, each row being three charges and a roar.
		TArray<FString> Between;
		Moves.ParseIntoArray(Between, TEXT("CCCR"), /*InCullEmpty=*/false);
		TestTrue(Where + TEXT("**at least two whole rows in 40 seconds**"), Between.Num() >= 3);
		for (int32 Index = 1; Index + 1 < Between.Num(); ++Index)
		{
			TestTrue(Where + TEXT("**between two rows at least one split or fist**"),
					 Between[Index].Contains(TEXT("S")) || Between[Index].Contains(TEXT("f")));
		}
		TestTrue(Where + TEXT("**it splits the floor**"), Moves.Contains(TEXT("S")));
		if (bAtItsFeet)
		{
			TestTrue(Where + TEXT("**and it uses its fists**"), Moves.Contains(TEXT("f")));
		}
	}
	return true;
}

CATACLYSM_FLOOR_BOSS_TEST(FCataclysmFloorBossRefusedRoarTest, "Cataclysm.FloorBosses.AtAWallItRefusesTheRoarAndStrikesNoFasterThanEver")
{
	using namespace CataclysmFloorBossesTest;
	FNexusFight Fight(*this);
	FWarden* Boss = StandTheFloorBoss<FWarden>(*this, Fight, /*bWithItsBrain=*/true);
	const ACataclysmEnemyController* Brain = Boss ? Cast<ACataclysmEnemyController>(Boss->GetController()) : nullptr;
	if (!TestNotNull(TEXT("set-up: with its brain"), Brain))
	{
		return false;
	}
	// THE PLAYER BETWEEN IT AND THE WALL, 1 m from the wall: no walk of 5.6 m leaves the ring. Only the roar is left of its row.
	double Players = 1700.0;
	const auto Hold = [&]
	{
		Boss->SetActorLocation(FNexusFight::Standing(*Boss, Fight.Room.At(0.0, Players - WhereTheyTouch(Fight, Boss), 0.0)));
		Fight.PutThePlayer(0.0, Players);
		FaceThePlayer(Fight, Boss);
	};
	Hold();
	WoundTo(Boss, 0.45f);
	Boss->ChargesLeft = 0;
	TestTrue(TEXT("set-up: the roar is left of the row"), Boss->bRoarEndsTheRow);
	while (Boss->IsChangingPhase())
	{
		Fight.Pass(Boss, 0.05f, Hold);
	}
	const int32 Before = Brain->AttacksOrdered;
	bool bRoared = false;
	Fight.Pass(Boss, 3.9f, [&] {
		Hold();
		bRoared |= Brain->WindingUpAbility == FWarden::MoltenRoarAbility;
	});
	const int32 Fists = Brain->AttacksOrdered - Before;
	TestFalse(TEXT("**it does not roar at a player it leaves no way out**"), bRoared);
	TestTrue(FString::Printf(TEXT("**it strikes, and at most twice in four seconds** (%d)"), Fists), Fists >= 1 && Fists <= 2);

	// AND NOT WHEN THE PLAYER STEPS THERE AFTER IT CHOSE. A crack lies far off and stays shut.
	Boss->OpenACrack(Fight.Room.At(180.0, 1000.0, 0.0));
	Boss->BeginEnemyAbilityWindUp(FWarden::MoltenRoarAbility, Fight.Player);
	TestEqual(TEXT("**a roar begun there marks no crack**"), Boss->CracksBreakingOpen(), 0);

	// CONTROL: IN THE MIDDLE OF THE ROOM THE SAME BOSS ROARS.
	Players = 200.0;
	Boss->ChargesLeft = 0;
	Boss->bRoarEndsTheRow = true;
	Fight.Pass(Boss, 3.0f, [&] {
		Hold();
		Boss->bRoarEndsTheRow = true;
		bRoared |= Brain->WindingUpAbility == FWarden::MoltenRoarAbility;
	});
	TestTrue(TEXT("CONTROL: with room to walk it does"), bRoared);
	return true;
}

CATACLYSM_FLOOR_BOSS_TEST(FCataclysmFloorBossCrackLeftShutTest, "Cataclysm.FloorBosses.ACrackLeftOutOfARoarStaysOpenAndUnmarked")
{
	using namespace CataclysmFloorBossesTest;
	FNexusFight Fight(*this);
	FWarden* Boss = StandTheFloorBoss<FWarden>(*this, Fight, /*bWithItsBrain=*/false);
	if (!Boss)
	{
		return false;
	}
	// THREE CRACKS THAT TOGETHER CLOSE EVERY WAY OUT OF THE RING: the one straight behind the player is the nearest.
	const FVector Middle = Fight.Room.At(0.0, 0.0, 0.0);
	const FVector Nearest = Middle + FVector(850.0, 0.0, 0.0);
	Fight.PutThePlayer(0.0, 400.0);
	Boss->OpenACrack(Nearest);
	Boss->OpenACrack(Middle + FVector(650.0, 420.0, 0.0));
	Boss->OpenACrack(Middle + FVector(650.0, -420.0, 0.0));
	Boss->BeginEnemyAbilityWindUp(FWarden::MoltenRoarAbility, Fight.Player);
	TestEqual(TEXT("**two of the three break open**"), Boss->CracksBreakingOpen(), 2);
	int32 Marked = 0;
	bool bNearestMarked = false;
	for (const ACataclysmTelegraphMarker* Warning : Warnings(Fight.Room.World))
	{
		const bool bACrack = FMath::IsNearlyEqual(Warning->RadiusCm, FCataclysmWardenCracks::RadiusCm, 0.1f);
		Marked += bACrack ? 1 : 0;
		bNearestMarked |= bACrack && FVector::Dist2D(Warning->GetActorLocation(), Nearest) < 50.0;
	}
	TestEqual(TEXT("**two are marked**"), Marked, 2);
	TestFalse(TEXT("**the nearest is not**"), bNearestMarked);
	Fight.PutThePlayer(0.0, 850.0);
	const float InTheOneLeftOut = LostTo(Fight, [&] {
		Boss->UseEnemyAbility(FWarden::MoltenRoarAbility, Fight.Player, Fight.Player->GetActorLocation());
	});
	TestEqual(TEXT("**whoever stands in it is not struck**"), InTheOneLeftOut, 0.0f, 0.2f);
	const TArray<FVector> Open = Boss->OpenCracks();
	TestTrue(TEXT("**and it stays, alone**"), Open.Num() == 1 && FVector::Dist2D(Open[0], Nearest) < 5.0);
	return true;
}

CATACLYSM_FLOOR_BOSS_TEST(FCataclysmFloorBossRoarAcrossHalfHealthTest,
	"Cataclysm.FloorBosses.ARoarBegunBeforeHalfHealthLeavesTheFirstRowWhole")
{
	using namespace CataclysmFloorBossesTest;
	FNexusFight Fight(*this);
	FWarden* Boss = StandTheFloorBoss<FWarden>(*this, Fight, /*bWithItsBrain=*/false);
	if (!Boss)
	{
		return false;
	}
	Fight.PutThePlayer(0.0, 400.0);
	Boss->BeginEnemyAbilityWindUp(FWarden::MoltenRoarAbility, Fight.Player);
	WoundTo(Boss, 0.45f);
	TestEqual(TEXT("set-up: the row has begun"), Boss->ChargesLeft, FWarden::ChargesInARow);
	Boss->UseEnemyAbility(FWarden::MoltenRoarAbility, Fight.Player, Fight.Player->GetActorLocation());
	TestTrue(TEXT("**the roar that was under way takes nothing from it**"),
			 Boss->ChargesLeft == FWarden::ChargesInARow && Boss->bRoarEndsTheRow);
	Boss->ChargesLeft = 0;
	Boss->UseEnemyAbility(FWarden::MoltenRoarAbility, Fight.Player, Fight.Player->GetActorLocation());
	TestFalse(TEXT("CONTROL: a roar with no charge left ends it"), Boss->IsInARow());
	return true;
}

CATACLYSM_FLOOR_BOSS_TEST(FCataclysmFloorBossChargesAnewTest, "Cataclysm.FloorBosses.EachChargeOfARowGoesForWhereThePlayerNowIs")
{
	using namespace CataclysmFloorBossesTest;
	FNexusFight Fight(*this);
	FWarden* Boss = StandTheFloorBoss<FWarden>(*this, Fight, /*bWithItsBrain=*/true);
	const ACataclysmEnemyController* Brain = Boss ? Cast<ACataclysmEnemyController>(Boss->GetController()) : nullptr;
	if (!TestNotNull(TEXT("set-up: with its brain"), Brain))
	{
		return false;
	}
	// EACH TIME 8 m FROM WHERE IT NOW STANDS, 40 degrees beside the line to the middle. A charge runs its whole 12 m, past the
	// player, and it begins the next from 12 m at most, so a place measured from the middle can lie too far from it.
	constexpr double Apart = 800.0;
	FVector Place = Fight.Room.At(0.0, Apart, 0.0);
	const auto StandThePlayerThere = [&] { Fight.Player->SetActorLocation(FNexusFight::Standing(*Fight.Player, Place)); };
	StandThePlayerThere();
	WoundTo(Boss, 0.45f);
	int32 Charges = 0;
	bool bWasCharging = false;
	FVector From = Boss->GetActorLocation();
	FVector Toward = FVector::ZeroVector;
	int32 Before = INDEX_NONE;
	const auto Watch = [&]
	{
		if (Brain->WindingUpAbility == FWarden::StampedeAbility && Before != FWarden::StampedeAbility)
		{
			From = Boss->GetActorLocation();
			Toward = (Fight.Player->GetActorLocation() - From).GetSafeNormal2D();
		}
		Before = Brain->WindingUpAbility;
		if (bWasCharging && !Boss->IsCharging())
		{
			++Charges;
			const FVector Went = (Boss->GetActorLocation() - From).GetSafeNormal2D();
			TestTrue(FString::Printf(TEXT("**charge %d goes for where the player now is** (cosine %.3f)"), Charges,
									 FVector::DotProduct(Went, Toward)), FVector::DotProduct(Went, Toward) > 0.98);
			const FVector ToTheMiddle = (Fight.Room.Floor->GetActorLocation() - Boss->GetActorLocation()).GetSafeNormal2D();
			Place = Boss->GetActorLocation() + ToTheMiddle.RotateAngleAxis(40.0, FVector::UpVector) * Apart;
			Place.Z = Fight.Room.At(0.0, 0.0, 0.0).Z;
		}
		bWasCharging = Boss->IsCharging();
		if (!bWasCharging)
		{
			StandThePlayerThere();
		}
		FaceThePlayer(Fight, Boss);
	};
	for (int32 Step = 0; Step < 240 && Charges < 3; ++Step)
	{
		Fight.Pass(Boss, 0.05f, Watch);
	}
	TestEqual(TEXT("three charges"), Charges, 3);
	return true;
}

CATACLYSM_FLOOR_BOSS_TEST(FCataclysmFloorBossRowGivenUpTest, "Cataclysm.FloorBosses.ARowThatCannotGoOnEnds")
{
	using namespace CataclysmFloorBossesTest;
	FNexusFight Fight(*this);
	FWarden* Boss = StandTheFloorBoss<FWarden>(*this, Fight, /*bWithItsBrain=*/false);
	if (!Boss)
	{
		return false;
	}
	WoundTo(Boss, 0.45f);
	while (Boss->IsChangingPhase())
	{
		Fight.Pass(Boss, 0.05f);
	}
	Fight.Pass(Boss, FWarden::RowGivenUpAfterSeconds - 0.5f);
	TestTrue(TEXT("CONTROL: half a second before, the row still waits"), Boss->IsInARow());
	TestTrue(TEXT("and only a charge may be chosen"),
			 Boss->EnemyAbilities()[FWarden::MoltenRoarAbility].MaxRangeCm < 0.0f
				 && Boss->EnemyAbilities()[FWarden::SplitTheFloorAbility].MaxRangeCm < 0.0f);
	Fight.Pass(Boss, 1.0f);
	TestFalse(TEXT("**after four seconds without a move it ends**"), Boss->IsInARow());
	TestTrue(TEXT("and it may split the floor again"),
			 Boss->EnemyAbilities()[FWarden::SplitTheFloorAbility].MaxRangeCm > 0.0f);
	return true;
}

// ---------------------------------------------------------------------------
// Where they stand
// ---------------------------------------------------------------------------

CATACLYSM_FLOOR_BOSS_TEST(FCataclysmFloorBossPlacedTest,
	"Cataclysm.FloorBosses.DemonicFloorsPlaceTheWardenAndTheBossRungMakesABossOfTwoKinds")
{
	using namespace CataclysmFloorBossesTest;
	const FCataclysmFloorPlan Plan = CataclysmVoidNexusTest::NexusPlan(7, 3, ECataclysmFloorLayout::Halls);
	if (!TestTrue(TEXT("set-up: a floor"), Plan.IsBuilt()))
	{
		return false;
	}
	struct FCase
	{
		ECataclysmType Sender;
		bool bArena;
		ECataclysmDungeonCreature Expected;
	};
	const FCase Cases[] = {{ECataclysmType::Demonic, false, ECataclysmDungeonCreature::AbyssalWarden},
						   {ECataclysmType::Demonic, true, ECataclysmDungeonCreature::Gatekeeper},
						   {ECataclysmType::Death, false, ECataclysmDungeonCreature::Gatekeeper},
						   {ECataclysmType::Void, false, ECataclysmDungeonCreature::Gatekeeper},
						   {ECataclysmType::War, false, ECataclysmDungeonCreature::Centurion}};
	for (const FCase& Case : Cases)
	{
		FCataclysmFloorBrief Brief;
		Brief.Cataclysm = Case.Sender;
		Brief.bArena = Case.bArena;
		Brief.bBossAtTheExit = true;
		const TArray<FCataclysmEnemyPlacement> Bosses =
			FCataclysmFloorPopulator::Populate(Plan, 0.0f, Brief).Enemies.FilterByPredicate(
				[](const FCataclysmEnemyPlacement& One) { return One.bFloorBoss; });
		const FString What = FString::Printf(TEXT("sent by %d%s"), static_cast<int32>(Case.Sender), Case.bArena ? TEXT(", an arena") : TEXT(""));
		if (TestEqual(What + TEXT(": one boss"), Bosses.Num(), 1))
		{
			TestEqual(TEXT("**") + What + TEXT(": of its kind**"), static_cast<int32>(Bosses[0].Creature),
					  static_cast<int32>(Case.Expected));
			if (Case.Expected != ECataclysmDungeonCreature::Gatekeeper)
			{
				TestEqual(What + TEXT(": at the Boss rung"), Bosses[0].Rung, ACataclysmEnemyCharacter::FirstBossRarityStep);
			}
		}
	}

	using Mode = ACataclysmDungeonGameMode;
	const int32 Boss = ACataclysmEnemyCharacter::FirstBossRarityStep;
	const TSubclassOf<ACataclysmEnemyCharacter> Warden = Mode::ClassFor(ECataclysmDungeonCreature::AbyssalWarden);
	const TSubclassOf<ACataclysmEnemyCharacter> Centurion = Mode::ClassFor(ECataclysmDungeonCreature::Centurion);
	const TSubclassOf<ACataclysmEnemyCharacter> Imp = Mode::ClassFor(ECataclysmDungeonCreature::Imp);
	TestTrue(TEXT("**a Warden at the Boss rung is the boss**"), Mode::ClassAtRung(Warden, Boss) == FWarden::StaticClass());
	TestTrue(TEXT("**a Centurion at the Boss rung is the Champion**"),
			 Mode::ClassAtRung(Centurion, Boss) == FChampion::StaticClass());
	TestTrue(TEXT("CONTROL: a rung below, neither is"),
			 Mode::ClassAtRung(Warden, Boss - 1) == Warden && Mode::ClassAtRung(Centurion, Boss - 1) == Centurion);
	TestTrue(TEXT("CONTROL: an Imp is an Imp at any rung"), Mode::ClassAtRung(Imp, Boss) == Imp);
	TestTrue(TEXT("CONTROL: a creature that draws its rung is of its kind's class"),
			 Mode::ClassAtRung(Warden, INDEX_NONE) == Warden);
	TestEqual(TEXT("the Warden keeps its own row"), GetDefault<FWarden>()->ArchetypeRow, FName(TEXT("Abyssal_Warden")));
	TestEqual(TEXT("and its figures are the Gatekeeper's"), GetDefault<FWarden>()->FiguresRow(), FName(TEXT("Gatekeeper")));
	TestEqual(TEXT("the Champion's too"), GetDefault<FChampion>()->FiguresRow(), FName(TEXT("Gatekeeper")));
	TestEqual(TEXT("CONTROL: a Centurion's are its own"), GetDefault<ACataclysmCenturionCharacter>()->FiguresRow(),
			  FName(TEXT("Centurion")));
	return true;
}

// ---------------------------------------------------------------------------
// The Champion
// ---------------------------------------------------------------------------

CATACLYSM_FLOOR_BOSS_TEST(FCataclysmFloorBossBroadCutTest,
	"Cataclysm.FloorBosses.TheChampionsBroadCutStrikesHalfTheCircleAndPushesBack")
{
	using namespace CataclysmFloorBossesTest;
	FNexusFight Fight(*this);
	FChampion* Boss = StandTheFloorBoss<FChampion>(*this, Fight, /*bWithItsBrain=*/false);
	if (!Boss)
	{
		return false;
	}
	const TArray<FCataclysmEnemyAbility> Abilities = Boss->EnemyAbilities();
	if (!TestEqual(TEXT("three beside the Centurion's two"), Abilities.Num(), 5))
	{
		return false;
	}
	TestEqual(TEXT("**the cut warns a second and a half**"), Abilities[FChampion::BroadCutAbility].WindUpSeconds, 1.5f);
	TestEqual(TEXT("**strikes for 200%**"), Abilities[FChampion::BroadCutAbility].DamagePercent, 200.0f);
	TestEqual(TEXT("**and every 8 seconds**"), Abilities[FChampion::BroadCutAbility].CooldownSeconds, 8.0f);
	TestEqual(TEXT("**the run strikes for 250%**"), Abilities[FChampion::RunAbility].DamagePercent, 250.0f);
	TestEqual(TEXT("**and warns 1.2 seconds**"), Abilities[FChampion::RunAbility].WindUpSeconds, 1.2f);
	TestTrue(TEXT("above half health he has one sword"),
			 Abilities[FChampion::SecondThrowAbility].MaxRangeCm < 0.0f && Abilities[FChampion::RunAbility].MaxRangeCm < 0.0f);

	Fight.PutThePlayer(80.0, 300.0);
	ACataclysmEnemyCharacter* Behind = SomebodyAt(Fight.Room.World, Fight.Room.At(180.0, 300.0, 100.0));
	if (!TestNotNull(TEXT("set-up: somebody behind him"), Behind))
	{
		return false;
	}
	const float BehindBefore = FloorBossTestHealthOf(Behind);
	const float Lost = LostTo(Fight, [&] {
		Boss->UseEnemyAbility(FChampion::BroadCutAbility, Fight.Player, Fight.Room.At(0.0, 300.0, 0.0));
	});
	TestTrue(FString::Printf(TEXT("**it strikes the player far round to one side** (%.1f)"), Lost), Lost > 1.0f);
	TestEqual(TEXT("**and one only**"), Boss->LastBroadCutCaught, 1);
	TestEqual(TEXT("CONTROL: not whoever stands behind him"), FloorBossTestHealthOf(Behind), BehindBefore, 0.01f);
	// FROM 3 m BY 4 m, less what the player's class resists.
	TestEqual(FString::Printf(TEXT("**and pushes them back 4 m** (now %.0f cm away)"), Fight.PlayersDistance()),
			  static_cast<float>(Fight.PlayersDistance()), static_cast<float>(300.0 + Fight.Pulled(400.0)), 15.0f);
	TestTrue(TEXT("**which is near 7 m**"), Fight.PlayersDistance() > 640.0);
	return true;
}

CATACLYSM_FLOOR_BOSS_TEST(FCataclysmFloorBossTwoSwordsTest,
	"Cataclysm.FloorBosses.FromHalfHealthTheChampionThrowsTwoSwordsAndStrikesTheLaneBetweenThem")
{
	using namespace CataclysmFloorBossesTest;
	FNexusFight Fight(*this);
	FChampion* Boss = StandTheFloorBoss<FChampion>(*this, Fight, /*bWithItsBrain=*/false);
	if (!Boss)
	{
		return false;
	}
	const auto MayChoose = [Boss](int32 Index) { return Boss->EnemyAbilities()[Index].MaxRangeCm > 0.0f; };
	const FVector First = Fight.Room.At(0.0, 800.0, 0.0);
	const FVector Second = First + FVector(0.0, 800.0, 0.0);

	WoundTo(Boss, 0.45f);
	TestEqual(TEXT("set-up: the second phase"), Boss->CurrentPhase(), 2);
	TestTrue(TEXT("he throws the first as ever, and has no second to throw yet"),
			 MayChoose(FChampion::ThrowAbility) && !MayChoose(FChampion::SecondThrowAbility));
	Boss->UseEnemyAbility(FChampion::ThrowAbility, Fight.Player, First);
	TestTrue(TEXT("**with one out he may throw the second**"),
			 MayChoose(FChampion::SecondThrowAbility) && Boss->AbilityChosenFirst() == FChampion::SecondThrowAbility);
	Boss->UseEnemyAbility(FChampion::SecondThrowAbility, Fight.Player, Second);
	TestFalse(TEXT("**and not run while it still flies**"), MayChoose(FChampion::RunAbility));
	Fight.Room.World->TimeSeconds = FMath::Max(Boss->SwordLandsAtSeconds, Boss->SecondSwordLandsAtSeconds) + 0.01;
	TestTrue(TEXT("**with both in the ground he runs**"),
			 Boss->DoBothSwordsStand() && MayChoose(FChampion::RunAbility)
				 && Boss->AbilityChosenFirst() == FChampion::RunAbility);
	TestFalse(TEXT("and returns to neither"), MayChoose(FChampion::ReturnAbility));

	// THE LANE BETWEEN THEM, MARKED, AND STRUCK ONCE WHERE IT WAS MARKED.
	Fight.Player->SetActorLocation(FNexusFight::Standing(*Fight.Player, First + FVector(0.0, 400.0, 0.0)));
	ACataclysmEnemyCharacter* Aside = SomebodyAt(Fight.Room.World, First + FVector(-400.0, 400.0, 100.0));
	if (!TestNotNull(TEXT("set-up: somebody beside the lane"), Aside))
	{
		return false;
	}
	const float AsideBefore = FloorBossTestHealthOf(Aside);
	const int32 MarksBefore = Warnings(Fight.Room.World).Num();
	Boss->BeginEnemyAbilityWindUp(FChampion::RunAbility, Fight.Player);
	TestEqual(TEXT("**he marks the lane**"), Warnings(Fight.Room.World).Num() - MarksBefore, 1);
	const float Struck = LostTo(Fight, [&] {
		Boss->UseEnemyAbility(FChampion::RunAbility, Fight.Player, Fight.Player->GetActorLocation());
	});
	TestTrue(FString::Printf(TEXT("**whoever stands in the lane is struck** (%.1f)"), Struck), Struck > 1.0f);
	TestEqual(TEXT("one"), Boss->LastRunCaught, 1);
	TestEqual(TEXT("CONTROL: nobody 4 m beside it"), FloorBossTestHealthOf(Aside), AsideBefore, 0.01f);
	TestTrue(TEXT("**he has both swords back**"), !Boss->IsSwordOut() && !Boss->IsSecondSwordOut());
	TestTrue(TEXT("he stands at the first"), FVector::Dist2D(Boss->GetActorLocation(), First) < 150.0);
	const float RunTakes = LostTo(Fight, [&] { Fight.Pass(Boss, 0.6f); });
	TestEqual(TEXT("**running it strikes nobody again**"), RunTakes, 0.0f, 0.2f);
	TestTrue(FString::Printf(TEXT("**and he ends at the second** (%.0f cm off)"),
							 FVector::Dist2D(Boss->GetActorLocation(), Second)),
			 FVector::Dist2D(Boss->GetActorLocation(), Second) < 50.0);

	// TWO SWORDS THROWN ONTO ONE PLACE STILL MAKE A LANE.
	FVector From;
	FVector To;
	FChampion::LaneBetween(First, First, FVector(0.0, 1.0, 0.0), From, To);
	TestTrue(TEXT("**never shorter than 4 m**"),
			 From.Equals(First, 0.1) && To.Equals(First + FVector(0.0, FChampion::RunShortestCm, 0.0), 0.1));
	return true;
}

CATACLYSM_FLOOR_BOSS_TEST(FCataclysmFloorBossSwordsByHisBrainTest,
	"Cataclysm.FloorBosses.HisOwnBrainThrowsBothSwordsAndRunsAndWithOneOutHeMayReturn")
{
	using namespace CataclysmFloorBossesTest;
	FNexusFight Fight(*this);
	FChampion* Boss = StandTheFloorBoss<FChampion>(*this, Fight, /*bWithItsBrain=*/true);
	const ACataclysmEnemyController* Brain = Boss ? Cast<ACataclysmEnemyController>(Boss->GetController()) : nullptr;
	if (!TestNotNull(TEXT("set-up: with his brain"), Brain))
	{
		return false;
	}
	StandThemApart(Fight, Boss, 700.0);
	WoundTo(Boss, 0.45f);
	FString Moves;
	int32 Before = INDEX_NONE;
	bool bAsked = false;
	const auto Watch = [&]
	{
		if (!Boss->IsCharging())
		{
			StandThemApart(Fight, Boss, 700.0);
			FaceThePlayer(Fight, Boss);
		}
		if (Brain->WindingUpAbility != Before && Brain->WindingUpAbility != INDEX_NONE)
		{
			Moves += FString::FromInt(Brain->WindingUpAbility);
		}
		Before = Brain->WindingUpAbility;
		// WITH THE FIRST IN THE GROUND AND THE SECOND IN HIS HAND, a player too near for the throw is returned past.
		if (!bAsked && Boss->IsSwordInTheGround() && !Boss->IsSecondSwordOut())
		{
			bAsked = true;
			TestEqual(TEXT("**at 7 m he would throw the second**"), Brain->ChooseAbility(700.0f),
					  static_cast<int32>(FChampion::SecondThrowAbility));
			TestEqual(TEXT("**at 2 m he would return to the first**"), Brain->ChooseAbility(200.0f),
					  static_cast<int32>(FChampion::ReturnAbility));
		}
	};
	for (int32 Step = 0; Step < 300 && Moves.Len() < 3; ++Step)
	{
		Fight.Pass(Boss, 0.05f, Watch);
	}
	AddInfo(FString::Printf(TEXT("CHAMPION MOVES: %s (0 return, 1 throw, 2 broad cut, 3 second throw, 4 run)"), *Moves));
	TestEqual(TEXT("**he throws, throws again and runs**"), Moves, FString(TEXT("134")));
	TestTrue(TEXT("one sword stood alone for a moment"), bAsked);
	return true;
}

#undef CATACLYSM_FLOOR_BOSS_TEST

#endif // WITH_AUTOMATION_TESTS
