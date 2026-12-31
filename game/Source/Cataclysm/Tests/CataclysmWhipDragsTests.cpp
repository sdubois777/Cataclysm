// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmSkillShape.h"
#include "AbilitySystem/CataclysmSkillSlots.h"
#include "AbilitySystem/CataclysmSkillTemplates.h"
#include "AbilitySystem/CataclysmSkillVisuals.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "HAL/PlatformTime.h"
#include "Items/CataclysmEquipmentComponent.h"
#include "Items/CataclysmItem.h"
#include "Items/CataclysmWhipRope.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Misc/ScopeExit.h"
#include "Player/CataclysmPlayerState.h"
#include "Tests/CataclysmTestWorld.h"

/**
 * The whip in the hand is a rope that drags on the floor (2026-12-25). The first tests ask the rope alone, which needs no world; the others put a
 * whip into a player's hand. HOW IT LOOKS IS NOT HERE: that is the film's.
 */
namespace CataclysmWhipDragsTest
{
	using FRope = FCataclysmWhipRope;

	const FVector Hand(20.0, -40.0, 95.0);
	const FVector HandleWay = FVector(0.4, 0.0, -0.9).GetSafeNormal();
	constexpr double Floor = 0.0;

	FVector Turned(const FVector& What, double Degrees) { return What.RotateAngleAxis(Degrees, FVector::UpVector); }

	double Longest(const FRope& Rope)
	{
		double Most = 0.0;
		for (int32 Index = 1; Index <= FRope::Pieces; ++Index)
		{
			Most = FMath::Max(Most, FVector::Distance(Rope.At[Index], Rope.At[Index - 1]));
		}
		return Most;
	}

	/** How far its lowest point is over where it may be; below nought it is in the floor. */
	double Lowest(const FRope& Rope, double FloorZ)
	{
		double Least = 1000.0;
		for (int32 Index = 1; Index <= FRope::Pieces; ++Index)
		{
			Least = FMath::Min(Least, Rope.At[Index].Z - FloorZ - FRope::HalfThickAt(Index));
		}
		return Least;
	}

	double OnTheFloorCm(const FRope& Rope)
	{
		int32 Many = 0;
		for (int32 Index = 1; Index <= FRope::Pieces; ++Index)
		{
			Many += Rope.At[Index].Z < Floor + FRope::HalfThickAt(Index) + 0.3 ? 1 : 0;
		}
		return Many * FRope::PieceCm;
	}

	/** Seen from the hand, because a curve run in 30 steps a second ends some centimetres beside one run in 144. */
	double FurthestApart(const FRope& One, const FRope& Other)
	{
		double Most = 0.0;
		for (int32 Index = 0; Index <= FRope::Pieces; ++Index)
		{
			Most = FMath::Max(Most, FVector::Distance(One.At[Index] - One.At[0], Other.At[Index] - Other.At[0]));
		}
		return Most;
	}

	FRope Lying()
	{
		FRope Rope;
		Rope.Lay(Hand, HandleWay, FVector::BackwardVector, Floor);
		for (int32 Picture = 0; Picture < 180; ++Picture)
		{
			Rope.Advance(Hand, HandleWay, Floor, 1.0 / 60.0);
		}
		return Rope;
	}

	/** A run of three seconds in a curve, with so many pictures a second. */
	FRope AfterARun(int32 PicturesASecond, double CmASecond, double& OutLongest, double& OutLowest)
	{
		FRope Rope = Lying();
		FVector Body = FVector::ZeroVector;
		double Yaw = 0.0;
		const double Dt = 1.0 / PicturesASecond;
		OutLongest = 0.0;
		OutLowest = 1000.0;
		for (int32 Picture = 0; Picture < 3 * PicturesASecond; ++Picture)
		{
			Yaw += 57.0 * Dt;
			Body += Turned(FVector::ForwardVector, Yaw) * CmASecond * Dt;
			Rope.Advance(Body + Turned(Hand, Yaw), Turned(HandleWay, Yaw), Floor, Dt);
			OutLongest = FMath::Max(OutLongest, Longest(Rope));
			OutLowest = FMath::Min(OutLowest, Lowest(Rope, Floor));
		}
		return Rope;
	}

	FCataclysmItem Plain(const FName Base)
	{
		FCataclysmItem Item;
		Item.Base = Base;
		return Item;
	}

	UStaticMeshComponent* HandNamed(const ACataclysmPlayerCharacter& Player, const TCHAR* Name)
	{
		TInlineComponentArray<UStaticMeshComponent*> All(&Player);
		UStaticMeshComponent** const Found = All.FindByPredicate([Name](const UStaticMeshComponent* One) { return One->GetName() == Name; });
		return Found ? *Found : nullptr;
	}

	/** A player with this many whips in its hands and nothing else. */
	struct FRig
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		ACataclysmPlayerCharacter* Player = nullptr;
		UCataclysmWhipRopeComponent* Right = nullptr;
		UCataclysmWhipRopeComponent* Left = nullptr;

		FRig(FAutomationTestBase& Test, int32 Whips)
		{
			FActorSpawnParameters Always;
			Always.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			Player = World ? World->SpawnActor<ACataclysmPlayerCharacter>(FVector(0.0, 0.0, 100.0), FRotator::ZeroRotator, Always) : nullptr;
			if (!Test.TestNotNull(TEXT("set-up: a player with equipment"), Player ? Player->GetEquipment() : nullptr))
			{
				return;
			}
			TakeOff();
			for (int32 Whip = 0; Whip < Whips; ++Whip)
			{
				FCataclysmItem Removed;
				FCataclysmItem AlsoRemoved;
				ECataclysmGearSlot Went = Whip == 0 ? ECataclysmGearSlot::Weapon1 : ECataclysmGearSlot::Weapon2;
				Player->GetEquipment()->Equip(Plain(UCataclysmWhipRopeComponent::Base), Removed, AlsoRemoved, Went);
			}
			Refresh();
		}

		~FRig()
		{
			if (World)
			{
				World->DestroyWorld(false);
			}
		}

		void TakeOff()
		{
			FCataclysmItem Taken;
			Player->GetEquipment()->Unequip(ECataclysmGearSlot::Weapon1, Taken);
			Player->GetEquipment()->Unequip(ECataclysmGearSlot::Weapon2, Taken);
			Refresh();
		}

		void Refresh()
		{
			Player->RefreshWeaponMeshes();
			Right = UCataclysmWhipRopeComponent::In(HandNamed(*Player, TEXT("RightHandWeapon")));
			Left = UCataclysmWhipRopeComponent::In(HandNamed(*Player, TEXT("LeftHandWeapon")));
		}

		/** The rope's own pictures, so that nothing else in the world moves the player. */
		void Pictures(UCataclysmWhipRopeComponent& Whip, double Seconds)
		{
			for (double Passed = 0.0; Passed < Seconds; Passed += 1.0 / 60.0)
			{
				World->TimeSeconds += 1.0 / 60.0;
				Whip.TickComponent(1.0f / 60.0f, LEVELTICK_All, nullptr);
			}
		}

		void Shows(const TCHAR* SkillRow, ECataclysmVisualMoment Moment, bool bLeft = false, bool bFromADevice = false)
		{
			FCataclysmVisualPlace Place;
			Place.At = Player->GetActorLocation();
			Place.Toward = Place.At + FVector(0.0, 300.0, 0.0);
			Place.RadiusCm = 300.0f;
			Place.bMirrored = bLeft;
			Place.bFromADevice = bFromADevice;
			UCataclysmWhipRopeComponent::OnMoment(*Player, SkillRow, Moment, Place);
		}
	};
}

#define CATACLYSM_TEST(TestClass, TestName) \
	IMPLEMENT_SIMPLE_AUTOMATION_TEST(TestClass, TestName, \
		EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter) \
	bool TestClass::RunTest(const FString& Parameters)

CATACLYSM_TEST(FCataclysmWhipLiesBehindTest, "Cataclysm.WhipDrags.AtRestItLiesStillBehindItsHolderWithTwoMetresOnTheFloor")
{
	using namespace CataclysmWhipDragsTest;
	{
		// ALREADY WHEN IT IS LAID, so that no lash is seen falling after a stair, a leap or a load.
		FRope Fresh;
		Fresh.Lay(Hand, HandleWay, FVector::BackwardVector, Floor);
		const FRope InTheFirstPicture = Fresh;
		for (int32 Picture = 0; Picture < 120; ++Picture)
		{
			Fresh.Advance(Hand, HandleWay, Floor, 1.0 / 60.0);
		}
		const double Moved = FurthestApart(InTheFirstPicture, Fresh);
		TestTrue(*FString::Printf(TEXT("newly laid it moves less than 2 cm in its first two seconds: %.1f"), Moved), Moved < 2.0);
	}
	FRope Rope = Lying();
	TestTrue(*FString::Printf(TEXT("2 m or more lie on the floor: %.1f cm"), OnTheFloorCm(Rope)), OnTheFloorCm(Rope) >= 200.0);
	TestTrue(TEXT("its end is behind the hand"), Rope.At[FRope::Pieces].X < Hand.X - 200.0);
	TestTrue(*FString::Printf(TEXT("no point is in the floor: %.3f cm"), Lowest(Rope, Floor)), Lowest(Rope, Floor) >= -0.01);
	// IT DOES NOT TREMBLE: less than a tenth of a millimetre in any picture of a second.
	double Most = 0.0;
	for (int32 Picture = 0; Picture < 60; ++Picture)
	{
		const FRope Before = Rope;
		Rope.Advance(Hand, HandleWay, Floor, 1.0 / 60.0);
		Most = FMath::Max(Most, FurthestApart(Before, Rope));
	}
	TestTrue(*FString::Printf(TEXT("it lies still: %.4f cm in one picture at most"), Most), Most < 0.05);
	return true;
}

CATACLYSM_TEST(FCataclysmWhipRunsTest, "Cataclysm.WhipDrags.InARunItIsNeverLongerNorInTheFloorAndDoesTheSameAt30And144Pictures")
{
	using namespace CataclysmWhipDragsTest;
	for (const double Fast : {250.0, 600.0})
	{
		double Longest30 = 0.0, Lowest30 = 0.0, Longest144 = 0.0, Lowest144 = 0.0;
		const FRope Slow = AfterARun(30, Fast, Longest30, Lowest30);
		const FRope Quick = AfterARun(144, Fast, Longest144, Lowest144);
		const double Most = FMath::Max(Longest30, Longest144) / FRope::PieceCm;
		TestTrue(*FString::Printf(TEXT("at %.0f cm a second no piece is more than 3%% longer: %.4f"), Fast, Most), Most <= 1.03);
		TestTrue(*FString::Printf(TEXT("at %.0f nothing is in the floor: %.3f cm"), Fast, FMath::Min(Lowest30, Lowest144)), FMath::Min(Lowest30, Lowest144) >= -0.01);
		TestTrue(*FString::Printf(TEXT("at %.0f both lie within 6 cm of each other: %.1f"), Fast, FurthestApart(Slow, Quick)), FurthestApart(Slow, Quick) < 6.0);
		// IT DRAGS: a metre and more on the floor, and the end follows the way that was run and not the way the body faces.
		TestTrue(*FString::Printf(TEXT("at %.0f a metre or more drags on the floor: %.0f cm"), Fast, OnTheFloorCm(Quick)), OnTheFloorCm(Quick) >= 100.0);
	}
	return true;
}

CATACLYSM_TEST(FCataclysmWhipLongPictureTest, "Cataclysm.WhipDrags.AfterAPictureOfTwoSecondsItIsStillWhole")
{
	using namespace CataclysmWhipDragsTest;
	FRope Rope = Lying();
	Rope.Advance(Hand + FVector(200.0, 0.0, 0.0), HandleWay, Floor, 2.0);
	TestTrue(*FString::Printf(TEXT("no piece is longer: %.4f"), Longest(Rope) / FRope::PieceCm), Longest(Rope) <= 1.03 * FRope::PieceCm);
	TestTrue(TEXT("and nothing is in the floor"), Lowest(Rope, Floor) >= -0.01);
	// SAID AND NOT DEMANDED, because a busy machine is slow: what one picture of the rope costs. 0.05 ms is the limit for each whip, drawing included.
	const double Began = FPlatformTime::Seconds();
	for (int32 Picture = 0; Picture < 600; ++Picture)
	{
		Rope.Advance(Hand + FVector(200.0 + 5.0 * Picture, 0.0, 0.0), HandleWay, Floor, 1.0 / 60.0);
	}
	AddInfo(FString::Printf(TEXT("one picture of the rope at 60 a second takes %.4f ms"), (FPlatformTime::Seconds() - Began) * 1000.0 / 600.0));
	FRope Laid;
	const double LaidAt = FPlatformTime::Seconds();
	for (int32 Jump = 0; Jump < 20; ++Jump)
	{
		Laid.Lay(Hand, HandleWay, FVector::BackwardVector, Floor);
	}
	AddInfo(FString::Printf(TEXT("laid anew after a jump it takes %.4f ms, once"), (FPlatformTime::Seconds() - LaidAt) * 1000.0 / 20.0));
	TestTrue(TEXT("and its end is where a rope of 3.5 m can be"), FVector::Distance(Rope.At[0], Rope.At[FRope::Pieces]) <= 1.03 * FRope::LengthCm);
	return true;
}

CATACLYSM_TEST(FCataclysmWhipFallsTest, "Cataclysm.WhipDrags.AfterABlowItIsOutAtOnceAndFallsFromThere")
{
	using namespace CataclysmWhipDragsTest;
	for (const double ReachCm : {300.0, 480.0})
	{
		FRope Rope = Lying();
		Rope.FallFrom(Hand, FVector(0.0, 6.0, -1.0), ReachCm, Floor);
		const auto Out = [&Rope]() { return FVector::Distance(Rope.At[0], Rope.At[FRope::Pieces]); };
		TestTrue(*FString::Printf(TEXT("reach %.0f: its end is %.0f cm from the hand before a step is made"), ReachCm, Out()), Out() >= 0.99 * ReachCm);
		FVector Before = Rope.At[FRope::Pieces];
		double Most = 0.0;
		double Low = 0.0;
		for (int32 Picture = 0; Picture < 60; ++Picture)
		{
			Rope.Advance(Hand, HandleWay, Floor, 1.0 / 60.0);
			Most = FMath::Max(Most, FVector::Distance(Before, Rope.At[FRope::Pieces]));
			Low = FMath::Min(Low, Lowest(Rope, Floor));
			Before = Rope.At[FRope::Pieces];
		}
		TestTrue(*FString::Printf(TEXT("reach %.0f: its end goes %.0f cm at most in one picture"), ReachCm, Most), Most < 40.0);
		TestTrue(TEXT("nothing is in the floor"), Low >= -0.01);
		TestTrue(*FString::Printf(TEXT("a second later no piece is longer than it is made: %.4f"), Longest(Rope) / FRope::PieceCm), Longest(Rope) <= 1.03 * FRope::PieceCm);
		TestTrue(*FString::Printf(TEXT("and it lies along the blow: %s"), *Before.ToCompactString()), Before.Y > 150.0 && Before.Z < Floor + 5.0);
	}
	return true;
}

CATACLYSM_TEST(FCataclysmWhipTurnsTest, "Cataclysm.WhipDrags.TurningOnTheSpotLeavesWhatLiesOnTheFloor")
{
	using namespace CataclysmWhipDragsTest;
	FRope Rope = Lying();
	const FRope Before = Rope;
	for (int32 Picture = 1; Picture <= 120; ++Picture)
	{
		Rope.Advance(Turned(Hand, 3.0 * Picture), Turned(HandleWay, 3.0 * Picture), Floor, 1.0 / 60.0);
	}
	double Most = 0.0;
	for (int32 Index = FRope::Pieces / 2 + 4; Index <= FRope::Pieces; ++Index)
	{
		Most = FMath::Max(Most, FVector::Distance(Rope.At[Index], Before.At[Index]));
	}
	TestTrue(*FString::Printf(TEXT("the last metre and a quarter lies where it lay: %.1f cm at most"), Most), Most < 10.0);

	// WITH A BODY BESIDE THE HAND AS WELL: on the spot the lash does not go round it, or two turns would wind it up and pull it in.
	FRope Beside;
	Beside.HangsBeside(Hand * FVector(-1.0, -1.0, 0.0));
	Beside.Lay(Hand, HandleWay, FVector::BackwardVector, Floor);
	const FRope Lay = Beside;
	for (int32 Picture = 1; Picture <= 240; ++Picture)
	{
		Beside.HangsBeside(Turned(Hand, 3.0 * Picture) * FVector(-1.0, -1.0, 0.0));
		Beside.Advance(Turned(Hand, 3.0 * Picture), Turned(HandleWay, 3.0 * Picture), Floor, 1.0 / 60.0);
	}
	Most = 0.0;
	for (int32 Index = FRope::Pieces / 2 + 4; Index <= FRope::Pieces; ++Index)
	{
		Most = FMath::Max(Most, FVector::Distance(Beside.At[Index], Lay.At[Index]));
	}
	TestTrue(*FString::Printf(TEXT("after two turns of a body it lies where it lay: %.1f cm at most"), Most), Most < 25.0);
	return true;
}

CATACLYSM_TEST(FCataclysmWhipGoesRoundTest, "Cataclysm.WhipDrags.WhoRunsBackOverItHasItRoundThemAndNotThroughThem")
{
	using namespace CataclysmWhipDragsTest;
	// A RUN OF A SECOND, A TURN ROUND IN 12 PICTURES, AND BACK. Once with a body beside the hand, and once without: the control, which goes through.
	double Nearest[2] = {1000.0, 1000.0};
	for (const bool bBody : {false, true})
	{
		FRope Rope;
		FVector Body = FVector::ZeroVector;
		const auto Beside = [&Rope, bBody](double Yaw)
		{
			if (bBody)
			{
				Rope.HangsBeside(Turned(Hand, Yaw) * FVector(-1.0, -1.0, 0.0));
			}
		};
		Beside(0.0);
		Rope.Lay(Hand, HandleWay, FVector::BackwardVector, Floor);
		for (int32 Picture = 0; Picture < 150; ++Picture)
		{
			const double Yaw = -FMath::Clamp((Picture - 60) * 15.0, 0.0, 180.0);
			Body += Turned(FVector::ForwardVector, Yaw) * 600.0 / 60.0;
			Beside(Yaw);
			Rope.Advance(Body + Turned(Hand, Yaw), Turned(HandleWay, Yaw), Floor, 1.0 / 60.0);
			for (int32 Index = 4; Index <= FRope::Pieces; ++Index)
			{
				if (Rope.At[Index].Z > Floor + 14.0)
				{
					Nearest[bBody] = FMath::Min(Nearest[bBody], FVector::Dist2D(Rope.At[Index], Body));
				}
			}
		}
	}
	TestTrue(*FString::Printf(TEXT("control: without a body it comes within %.1f cm of its middle"), Nearest[0]), Nearest[0] < 12.0);
	TestTrue(*FString::Printf(TEXT("what hangs stays outside the body: %.1f cm from its middle"), Nearest[1]), Nearest[1] > 18.0);
	return true;
}

CATACLYSM_TEST(FCataclysmWhipShootsTest, "Cataclysm.WhipDrags.ABlowGoesOutStraightToItsReachAndLiesAlongIt")
{
	using namespace CataclysmWhipDragsTest;
	FRope Rope = Lying();
	Rope.Shoot(FVector(0.0, 1.0, 0.0), 300.0);
	double Most = 0.0;
	const double UntilHeld = FRope::OutSeconds + 0.5 * FRope::HeldSeconds;
	for (double Passed = 0.0; Passed < UntilHeld; Passed += 1.0 / 120.0)
	{
		Rope.Advance(Hand, HandleWay, Floor, 1.0 / 120.0);
		Most = FMath::Max(Most, Longest(Rope));
	}
	TestTrue(*FString::Printf(TEXT("its end is 3 m from the hand the way of the blow: %s"), *Rope.At[FRope::Pieces].ToCompactString()),
		FVector::Distance(Rope.At[FRope::Pieces], Hand + FVector(0.0, 300.0, 0.0)) < 3.0);
	TestTrue(*FString::Printf(TEXT("its middle is on the straight line: %s"), *Rope.At[FRope::Pieces / 2].ToCompactString()),
		FVector::Distance(Rope.At[FRope::Pieces / 2], Hand + FVector(0.0, 150.0, 0.0)) < 3.0);
	for (int32 Picture = 0; Picture < 60; ++Picture)
	{
		Rope.Advance(Hand, HandleWay, Floor, 1.0 / 60.0);
		Most = FMath::Max(Most, Longest(Rope));
	}
	TestFalse(TEXT("a second later the blow is over"), Rope.IsShooting());
	TestTrue(*FString::Printf(TEXT("and no piece was longer: %.4f"), Most / FRope::PieceCm), Most <= 1.03 * FRope::PieceCm);
	TestTrue(*FString::Printf(TEXT("and it lies stretched along the blow: %s"), *Rope.At[FRope::Pieces].ToCompactString()),
		Rope.At[FRope::Pieces].Y > Hand.Y + 230.0 && OnTheFloorCm(Rope) >= 200.0);

	// FURTHER THAN IT IS LONG IT IS DRAWN OUT, 1.5 times at most, and on the floor it has its own length again.
	for (const TPair<double, double>& Far : {TPair<double, double>{480.0, 480.0}, TPair<double, double>{900.0, 525.0}})
	{
		FRope Long = Lying();
		Long.Shoot(FVector(0.0, 1.0, 0.0), Far.Key);
		for (double Passed = 0.0; Passed < UntilHeld; Passed += 1.0 / 120.0)
		{
			Long.Advance(Hand, HandleWay, Floor, 1.0 / 120.0);
		}
		TestTrue(*FString::Printf(TEXT("a blow of %.0f cm: its end is %.0f cm from the hand, %.1f"), Far.Key, Far.Value,
			FVector::Distance(Long.At[FRope::Pieces], Hand)), FVector::Distance(Long.At[FRope::Pieces], Hand + FVector(0.0, Far.Value, 0.0)) < 3.0);
		for (int32 Picture = 0; Picture < 60; ++Picture)
		{
			Long.Advance(Hand, HandleWay, Floor, 1.0 / 60.0);
		}
		TestTrue(*FString::Printf(TEXT("a blow of %.0f cm: fallen no piece is longer than it is made: %.4f"), Far.Key, Longest(Long) / FRope::PieceCm),
			!Long.IsShooting() && Longest(Long) <= 1.03 * FRope::PieceCm && Lowest(Long, Floor) >= -0.01);
	}
	return true;
}

CATACLYSM_TEST(FCataclysmWhipInTheHandTest, "Cataclysm.WhipDrags.AWhipInTheHandHasARopeAndTwoWhipsHaveTwoUntilTheyAreTakenOff")
{
	using namespace CataclysmWhipDragsTest;
	FRig One(*this, 1);
	FRig Two(*this, 2);
	if (!TestNotNull(TEXT("one whip: a rope in the right hand"), One.Right) || !TestNotNull(TEXT("two whips: one in the right"), Two.Right)
		|| !TestNotNull(TEXT("two whips: and one in the left"), Two.Left))
	{
		return false;
	}
	TestNull(TEXT("one whip: none in the left"), One.Left);
	const UStaticMeshComponent* const Holds = HandNamed(*One.Player, TEXT("RightHandWeapon"));
	TestTrue(TEXT("the coil is still the hand's model, for whoever asks"), Holds->GetStaticMesh() != nullptr && Holds->IsVisible());
	TestFalse(TEXT("and it is not drawn"), Holds->bRenderInMainPass || Holds->bRenderInDepthPass || Holds->CastShadow);
	UCataclysmWhipRopeComponent* const Same = One.Right;
	One.Refresh();
	TestTrue(TEXT("drawn again it is the same rope"), One.Right == Same);
	// EACH WHIP HAS A ROPE OF ITS OWN SINCE 2026-12-31, and one put on in place of another brings its own.
	TSet<const USkinnedAsset*> Ropes = {One.Right->GetSkinnedAsset()};
	for (const TCHAR* const Other : {TEXT("Weapon_Whip_Scourge"), TEXT("Weapon_Whip_Barbed_Lash"), TEXT("Weapon_Whip_Chain_Whip"), TEXT("Weapon_Whip_Quicklash")})
	{
		FCataclysmItem Removed, AlsoRemoved;
		ECataclysmGearSlot Went = ECataclysmGearSlot::Weapon1;
		One.Player->GetEquipment()->Unequip(ECataclysmGearSlot::Weapon1, Removed);
		One.Player->GetEquipment()->Equip(Plain(FName(Other)), Removed, AlsoRemoved, Went);
		One.Refresh();
		if (TestNotNull(*FString::Printf(TEXT("**%s has a rope**"), Other), One.Right))
		{
			Ropes.Add(One.Right->GetSkinnedAsset());
			TestEqual(*FString::Printf(TEXT("%s: with the handle and the lash as places for a material"), Other), One.Right->GetNumMaterials(), 2);
		}
	}
	TestEqual(TEXT("**five whips, five ropes**"), Ropes.Num(), 5);
	TestEqual(TEXT("and all of them are loaded ahead"), UCataclysmWhipRopeComponent::MeshPaths().Num(), 5);
	One.TakeOff();
	TestNull(TEXT("taken off it is gone"), One.Right);
	TestTrue(TEXT("and the hand draws its next weapon"), Holds->bRenderInMainPass && Holds->bRenderInDepthPass && Holds->CastShadow);
	return true;
}

CATACLYSM_TEST(FCataclysmWhipJumpTest, "Cataclysm.WhipDrags.AfterAJumpOfFiveMetresItIsLaidAnewBehindItsHolder")
{
	using namespace CataclysmWhipDragsTest;
	FRig Rig(*this, 1);
	if (!TestNotNull(TEXT("set-up: a rope"), Rig.Right))
	{
		return false;
	}
	Rig.Pictures(*Rig.Right, 0.5);
	// THE CONTROL: a step does not lay it anew.
	const int32 Before = Rig.Right->TimesLaid();
	Rig.Player->SetActorLocation(Rig.Player->GetActorLocation() + FVector(20.0, 0.0, 0.0));
	Rig.Pictures(*Rig.Right, 0.1);
	TestEqual(TEXT("control: a step of 20 cm pulls it along"), Rig.Right->TimesLaid(), Before);
	Rig.Player->SetActorLocation(Rig.Player->GetActorLocation() + FVector(500.0, 0.0, 0.0));
	Rig.Pictures(*Rig.Right, 1.0 / 60.0);
	TestEqual(TEXT("a jump of 5 m lays it anew"), Rig.Right->TimesLaid(), Before + 1);
	const FVector End = Rig.Right->Rope().At[FRope::Pieces];
	const FVector From = End - Rig.Player->GetActorLocation();
	TestTrue(*FString::Printf(TEXT("behind its holder and no further than it is long: %s"), *From.ToCompactString()), From.X < -100.0 && From.Size2D() < 450.0);
	return true;
}

CATACLYSM_TEST(FCataclysmWhipOneLashTest, "Cataclysm.WhipDrags.InABlowOneLashIsSeenAndNeverTwo")
{
	using namespace CataclysmWhipDragsTest;
	using EMoment = ECataclysmVisualMoment;
	FRig Rig(*this, 1);
	if (!TestNotNull(TEXT("set-up: a rope"), Rig.Right))
	{
		return false;
	}
	UCataclysmWhipRopeComponent& Whip = *Rig.Right;
	Rig.Pictures(Whip, 0.2);
	TestTrue(TEXT("control: it is seen"), Whip.IsLashSeen());
	Rig.Shows(TEXT("Void_Whip_Basic"), EMoment::Way, /*bLeft=*/false, /*bFromADevice=*/true);
	TestTrue(TEXT("control: a trap's blow leaves it alone"), Whip.IsLashSeen());
	Rig.Shows(TEXT("Void_Whip_Basic"), EMoment::Hit);
	TestTrue(TEXT("control: so does what lands on the enemy"), Whip.IsLashSeen());

	Rig.Shows(TEXT("Void_Whip_Basic"), EMoment::Way);
	TestFalse(TEXT("the Void's arm is the lash: the hand's is not drawn"), Whip.IsLashSeen());
	UCataclysmWhipRopeComponent::OnPlainBlow(*Rig.Player, FVector::ForwardVector, 300.0f, false);
	TestFalse(TEXT("nor does it strike as well"), Whip.Rope().IsShooting());
	Rig.Pictures(Whip, 0.15);
	TestFalse(TEXT("0.15 seconds later the arm is still seen"), Whip.IsLashSeen());
	int32 Waited = 0;
	while (!Whip.IsLashSeen() && Waited < 60)
	{
		Rig.Pictures(Whip, 1.0 / 60.0);
		++Waited;
	}
	TestTrue(*FString::Printf(TEXT("the arm is gone after a quarter of a second and the leather is there: %d pictures later"), Waited), Waited <= 8);
	const double OutCm = FVector::Distance(Whip.Rope().At[0], Whip.Rope().At[FRope::Pieces]);
	TestTrue(*FString::Printf(TEXT("in its first picture its end is %.0f cm from the hand, of a reach of 300"), OutCm), OutCm >= 0.8 * 300.0);
	Rig.Pictures(Whip, 0.6);
	const FVector Along = Whip.Rope().At[FRope::Pieces] - Rig.Player->GetActorLocation();
	TestTrue(*FString::Printf(TEXT("and lies along the blow: %s"), *Along.ToCompactString()), Along.Y > 150.0);

	Rig.Shows(TEXT("Demonic_Whip_Ultimate"), EMoment::Way);
	TestTrue(TEXT("a skill that draws no lash is struck with the hand's"), Whip.IsLashSeen() && Whip.Rope().IsShooting());
	Rig.Pictures(Whip, 1.0);
	TestFalse(TEXT("set-up: a second later it lies"), Whip.Rope().IsShooting());
	Rig.Shows(TEXT("War_Whip_Basic"), EMoment::Way);
	TestTrue(TEXT("and so is War's, whose own lash can hardly be seen"), Whip.IsLashSeen() && Whip.Rope().IsShooting());
	return true;
}

CATACLYSM_TEST(FCataclysmWhipTwoHandsTest, "Cataclysm.WhipDrags.OfTwoWhipsOnlyTheOneThatStrikesIsHidden")
{
	using namespace CataclysmWhipDragsTest;
	FRig Rig(*this, 2);
	if (!TestNotNull(TEXT("set-up: a rope in the right hand"), Rig.Right) || !TestNotNull(TEXT("set-up: and one in the left"), Rig.Left))
	{
		return false;
	}
	Rig.Shows(TEXT("Void_Whip_Basic"), ECataclysmVisualMoment::Way, /*bLeft=*/true);
	TestFalse(TEXT("the left one strikes"), Rig.Left->IsLashSeen());
	TestTrue(TEXT("and the right one is drawn on"), Rig.Right->IsLashSeen());

	// SAID AND NOT DEMANDED, because a busy machine is slow: what a whip costs the game in one picture, its bones included. 0.05 ms is the limit.
	const FVector From = Rig.Player->GetActorLocation();
	double Took = 0.0;
	for (int32 Picture = 0; Picture < 600; ++Picture)
	{
		Rig.Player->SetActorLocation(From + FVector(5.0 * Picture, 0.0, 0.0));
		const double Began = FPlatformTime::Seconds();
		Rig.Right->TickComponent(1.0f / 60.0f, LEVELTICK_All, nullptr);
		Took += FPlatformTime::Seconds() - Began;
	}
	AddInfo(FString::Printf(TEXT("a whip that is dragged takes %.4f ms a picture"), Took * 1000.0 / 600.0));
	return true;
}

CATACLYSM_TEST(FCataclysmWhipDeathGripTest, "Cataclysm.WhipDrags.DeathGripLeavesTheLashInTheOtherHand")
{
	using namespace CataclysmWhipDragsTest;
	using EMoment = ECataclysmVisualMoment;
	FRig Rig(*this, 1);
	if (!TestNotNull(TEXT("set-up: a rope"), Rig.Right))
	{
		return false;
	}
	const TArray<TWeakObjectPtr<UObject>> Seen = {Rig.Player};
	UCataclysmWhipRopeComponent::OnLasting(*Rig.Player, TEXT("Death_Whip_Support"), EMoment::While, Seen, /*bFromADevice=*/false);
	TestTrue(TEXT("the hand of bone hangs from the left hand: the lash is seen"), Rig.Right->IsLashSeen());
	Rig.Shows(TEXT("Death_Whip_Support"), EMoment::Dragged);
	TestTrue(TEXT("and so it is when an enemy is dragged"), Rig.Right->IsLashSeen());
	Rig.Shows(TEXT("Death_Whip_Basic"), EMoment::Way);
	TestFalse(TEXT("control: the blow itself hides it"), Rig.Right->IsLashSeen());
	return true;
}

CATACLYSM_TEST(FCataclysmWhipOtherWeaponTest, "Cataclysm.WhipDrags.ABlowOfAnotherWeaponDoesNotCrackIt")
{
	using namespace CataclysmWhipDragsTest;
	FRig Rig(*this, 1);
	ACataclysmPlayerState* const State = Rig.Player ? Rig.World->SpawnActor<ACataclysmPlayerState>() : nullptr;
	APlayerController* const Controller = State ? Rig.World->SpawnActor<APlayerController>() : nullptr;
	UCataclysmAbilitySystemComponent* const System = Controller ? State->GetCataclysmAbilitySystemComponent() : nullptr;
	if (!TestNotNull(TEXT("set-up: a player that can use a skill"), System))
	{
		return false;
	}
	Controller->SetPlayerState(State);
	Controller->Possess(Rig.Player);
	Rig.Refresh();
	const FGameplayAbilitySpecHandle Handle =
		System->GiveAbilityInSlot(UCataclysmStrikeSkill::StaticClass(), ECataclysmAbilitySlot::Heavy, /*Level=*/1, Rig.Player);
	FGameplayAbilitySpec* const Spec = Handle.IsValid() ? System->FindAbilitySpecFromHandle(Handle) : nullptr;
	UCataclysmStrikeSkill* const Swing = Spec ? Cast<UCataclysmStrikeSkill>(Spec->GetPrimaryInstance()) : nullptr;
	if (!TestNotNull(TEXT("set-up: a swing"), Swing) || !TestNotNull(TEXT("set-up: a rope"), Rig.Right))
	{
		return false;
	}
	Swing->Params = UCataclysmSkillShapes::ParseParams(TEXT("Radius=3; Angle=90"));
	// TWO ROWS NOTHING IS DRAWN FOR YET: a look of its own would answer this another way.
	Swing->LooksName = TEXT("Celestial_Dagger_Basic");
	TestFalse(TEXT("set-up: the dagger's blow has no look of its own"), Swing->DrawsItsOwnEffects());
	Swing->SwingOnce();
	TestFalse(TEXT("a dagger's blow leaves the whip beside it alone"), Rig.Right->Rope().IsShooting());
	Swing->LooksName = TEXT("Celestial_Whip_Basic");
	TestFalse(TEXT("set-up: the whip's has none either"), Swing->DrawsItsOwnEffects());
	Swing->SwingOnce();
	TestTrue(TEXT("the whip's own blow cracks it"), Rig.Right->Rope().IsShooting());
	return true;
}

CATACLYSM_TEST(FCataclysmWhipAfterAHaulTest, "Cataclysm.WhipDrags.AfterAHaulItComesBackTowardWhereTheEnemyWas")
{
	using namespace CataclysmWhipDragsTest;
	using EMoment = ECataclysmVisualMoment;
	const TPair<const TCHAR*, EMoment> Hauls[] = {{TEXT("Demonic_Whip_Ultimate"), EMoment::Dragged}, {TEXT("Death_Whip_Ultimate"), EMoment::Fester}};
	for (const TPair<const TCHAR*, EMoment>& Haul : Hauls)
	{
		FRig Rig(*this, 1);
		if (!TestNotNull(TEXT("set-up: a rope"), Rig.Right))
		{
			return false;
		}
		// FROM FIVE METRES TO ONE AND A HALF, so the drag itself goes toward the user.
		FCataclysmVisualPlace Place;
		Place.At = Rig.Player->GetActorLocation() + FVector(0.0, 500.0, 0.0);
		Place.Toward = Rig.Player->GetActorLocation() + FVector(0.0, 150.0, 0.0);
		Place.RadiusCm = 500.0f;
		UCataclysmWhipRopeComponent::OnMoment(*Rig.Player, Haul.Key, Haul.Value, Place);
		TestFalse(*FString::Printf(TEXT("%s: the skill's own is the lash"), Haul.Key), Rig.Right->IsLashSeen());
		for (int32 Waited = 0; !Rig.Right->IsLashSeen() && Waited < 240; ++Waited)
		{
			Rig.Pictures(*Rig.Right, 1.0 / 60.0);
		}
		TestTrue(*FString::Printf(TEXT("%s: then the leather is there again"), Haul.Key), Rig.Right->IsLashSeen());
		const FVector Out = Rig.Right->Rope().At[FRope::Pieces] - Rig.Right->Rope().At[0];
		TestTrue(*FString::Printf(TEXT("%s: and lies toward where the enemy was: %s"), Haul.Key, *Out.ToCompactString()), Out.Y > 150.0);
	}
	return true;
}

CATACLYSM_TEST(FCataclysmWhipStormTest, "Cataclysm.WhipDrags.AStormLeftStandingLeavesTheLashInTheHand")
{
	using namespace CataclysmWhipDragsTest;
	using EMoment = ECataclysmVisualMoment;
	FRig Rig(*this, 1);
	if (!TestNotNull(TEXT("set-up: a rope"), Rig.Right))
	{
		return false;
	}
	const FName Storm(TEXT("War_Whip_Ultimate"));
	FCataclysmSkillVisuals::FScopedTestAnswer Answer(/*bEveryEffectLoads=*/true);
	FCataclysmVisualPlace Place;
	Place.At = Rig.Player->GetActorLocation() + FVector(400.0, 0.0, 0.0);
	Place.Toward = Place.At + FVector(100.0, 0.0, 0.0);
	Place.RadiusCm = 500.0f;
	FCataclysmSkillVisuals::BeginStanding(*Rig.Player, Storm, TEXT("War"), EMoment::While, Place);
	TestTrue(TEXT("a storm that stands four metres away leaves the hand its lash"), Rig.Right->IsLashSeen());
	FCataclysmSkillVisuals::BeginLasting(Rig.Player, Storm, TEXT("War"), EMoment::While);
	TestFalse(TEXT("control: one round its user is made with it"), Rig.Right->IsLashSeen());
	return true;
}

#undef CATACLYSM_TEST

#endif // WITH_AUTOMATION_TESTS
