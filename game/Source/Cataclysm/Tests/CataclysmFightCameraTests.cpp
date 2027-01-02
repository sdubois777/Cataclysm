// Copyright Stephen Dubois. All Rights Reserved.

#include "CoreMinimal.h"
#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmSkillEffects.h"
#include "Character/CataclysmAbominationCharacter.h"
#include "Character/CataclysmGraveGatekeeperCharacter.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "Character/CataclysmPsykerCharacter.h"
#include "Character/CataclysmSiegeCommanderCharacter.h"
#include "Character/CataclysmVoidNexusCharacter.h"
#include "Character/CataclysmWatcherCharacter.h"
#include "GameFramework/SpringArmComponent.h"
#include "HAL/IConsoleManager.h"
#include "Misc/ScopeExit.h"
#include "Tests/CataclysmVoidNexusFixture.h"
#include "UObject/UObjectIterator.h"

/**
 * The camera moves back by itself for the Void Nexus's fight and returns after it, and the wheel wins. The project owner,
 * 2026-12-23. The group is `Cataclysm.FightCamera.`.
 */
namespace CataclysmFightCameraTest
{
	using namespace CataclysmVoidNexusTest;
	using FNexus = ACataclysmVoidNexusCharacter;

	/** The fight's time, with the player's own tick, which moves the camera. */
	void PassWithTheCamera(const FNexusFight& Fight, ACataclysmEnemyCharacter* Boss, float Seconds)
	{
		Fight.Pass(Boss, Seconds, [&] { Fight.Player->Tick(0.05f); });
	}

	void KillThe(AActor* Victim, AActor* By)
	{
		FCataclysmHitDelivery Delivery;
		Delivery.bCannotCriticallyStrike = true;
		Delivery.bCannotBeEvaded = true;
		Delivery.bCannotBeMitigated = true;
		UCataclysmSkillEffects::ApplyDirectDamage(By, Victim, 1.0e9f, Delivery);
	}

	/** The Nexus waiting in its room for the player's first action, and the camera at its ordinary distance. */
	FNexus* StandItWaiting(FAutomationTestBase& Test, FNexusFight& Fight, float& OutBefore)
	{
		FNexus* Boss = StandTheNexus(Test, Fight, /*bWithItsBrain=*/false);
		if (!Boss)
		{
			return nullptr;
		}
		Boss->bWaitsForThePlayersFirstAction = true;
		PassWithTheCamera(Fight, Boss, 0.5f);
		OutBefore = Fight.Player->GetTargetCameraDistance();
		Test.TestTrue(TEXT("set-up: the ordinary distance is well short of the fight's"), OutBefore < FNexus::NexusCameraCm - 150.0f);
		return Boss;
	}

	/** Where the camera is to look from the player while the Nexus draws it: toward it, 250 cm at most, a third of the way at most. */
	FVector WhereItIsToLook(const ACataclysmPlayerCharacter& Player, const AActor& Boss)
	{
		const FVector Way = (Boss.GetActorLocation() - Player.GetActorLocation()) * FVector(1.0, 1.0, 0.0);
		return Way.GetSafeNormal() * FMath::Min<double>(FNexus::CameraLooksTowardItCm, Way.Size() * FNexus::CameraLooksTowardItShare);
	}

	/** The player `Cm` from the boss, along the world's X, at the height they stand at. */
	void StandThePlayer(const FNexusFight& Fight, const AActor& Boss, double Cm)
	{
		FVector To = Boss.GetActorLocation() + FVector(Cm, 0.0, 0.0);
		To.Z = Fight.Player->GetActorLocation().Z;
		Fight.Player->SetActorLocation(To);
	}

	/**
	 * A leap of `Seconds` from `FromCm` to `ToCm` along the world's X, counted from the boss (a negative figure is its other side), as a skill
	 * makes one: the character stands at the landing place at once and the body and the boom glide after it. At every step of it says how far
	 * the camera's look is from the rule measured from WHERE THE PLAYER IS SEEN, and gives the largest move of the look between two steps.
	 */
	double LeapAndWatchTheLook(FAutomationTestBase& Test, const FNexusFight& Fight, FNexus& Boss, double FromCm, double ToCm, float Seconds,
							   double& OutWorstOffTheRule)
	{
		ACataclysmPlayerCharacter* const Player = Fight.Player;
		const USpringArmComponent* const Boom = Player->FindComponentByClass<USpringArmComponent>();
		StandThePlayer(Fight, Boss, FromCm);
		PassWithTheCamera(Fight, &Boss, 0.65f);
		Test.TestTrue(TEXT("set-up: before the leap the camera looks where the rule says"),
					  Player->CameraLooksBeside().Equals(WhereItIsToLook(*Player, Boss), 1.0));
		const FVector From = Player->GetActorLocation();
		StandThePlayer(Fight, Boss, ToCm);
		Player->FlyTheBodyHereFrom(From, Seconds, /*HighestCm=*/150.0f);
		Test.TestTrue(TEXT("set-up: the body flies, and the boom begins where the leap began"),
					  Player->IsTheBodyFlying() && FVector::Dist2D(Player->GetActorLocation() + Boom->TargetOffset, From) < 1.0);

		double LargestMove = 0.0;
		OutWorstOffTheRule = 0.0;
		FVector Last = Player->CameraLooksBeside();
		for (float Passed = 0.0f; Passed < Seconds + 0.1f; Passed += 0.05f)
		{
			PassWithTheCamera(Fight, &Boss, 0.05f);
			const FVector Way = (Boss.GetActorLocation() - Player->GetActorLocation() - Boom->TargetOffset) * FVector(1.0, 1.0, 0.0);
			const FVector Wanted =
				Way.GetSafeNormal() * FMath::Min<double>(FNexus::CameraLooksTowardItCm, Way.Size() * FNexus::CameraLooksTowardItShare);
			OutWorstOffTheRule = FMath::Max(OutWorstOffTheRule, FVector::Dist(Player->CameraLooksBeside(), Wanted));
			LargestMove = FMath::Max(LargestMove, FVector::Dist(Player->CameraLooksBeside(), Last));
			Last = Player->CameraLooksBeside();
		}
		Test.TestFalse(TEXT("set-up: the leap is over"), Player->IsTheBodyFlying());
		Test.TestTrue(TEXT("landed, the camera looks where the rule says, from where the player stands"),
					  Player->CameraLooksBeside().Equals(WhereItIsToLook(*Player, Boss), 1.0));
		return LargestMove;
	}
}

#define CATACLYSM_FIGHT_CAMERA_TEST(TestClass, TestName) \
	IMPLEMENT_SIMPLE_AUTOMATION_TEST(TestClass, TestName, \
									 EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

CATACLYSM_FIGHT_CAMERA_TEST(FCataclysmFightCameraMovesAndReturnsTest,
							"Cataclysm.FightCamera.ItMovesBackWhenTheNexusBeginsAndReturnsWhenItDies")
bool FCataclysmFightCameraMovesAndReturnsTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmFightCameraTest;
	FNexusFight Fight(*this);
	float Before = 0.0f;
	FNexus* Boss = StandItWaiting(*this, Fight, Before);
	if (!Boss)
	{
		return false;
	}
	ACataclysmPlayerCharacter* Player = Fight.Player;
	TestEqual(TEXT("**nothing moves while it waits for the player's first action**"), Player->CameraDistanceNow(), Before, 1.0f);

	Boss->bWaitsForThePlayersFirstAction = false;
	PassWithTheCamera(Fight, Boss, 0.5f);
	TestTrue(FString::Printf(TEXT("**it glides**: half a second in it is on its way (%.0f)"), Player->CameraDistanceNow()),
			 Player->CameraDistanceNow() > Before + 20.0f && Player->CameraDistanceNow() < FNexus::NexusCameraCm - 20.0f);
	PassWithTheCamera(Fight, Boss, 0.6f);
	TestEqual(TEXT("**and is at 12 m after a second**"), Player->CameraDistanceNow(), FNexus::NexusCameraCm, 1.0f);

	KillThe(Boss, Player);
	TestTrue(TEXT("set-up: it died"), UCataclysmSkillEffects::IsDead(Boss));
	PassWithTheCamera(Fight, Boss, 1.1f);
	TestEqual(TEXT("**its death brings the distance before the fight back**"), Player->CameraDistanceNow(), Before, 1.0f);
	return true;
}

CATACLYSM_FIGHT_CAMERA_TEST(FCataclysmFightCameraWheelWinsTest, "Cataclysm.FightCamera.TheWheelInTheFightWins")
bool FCataclysmFightCameraWheelWinsTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmFightCameraTest;
	FNexusFight Fight(*this);
	float Before = 0.0f;
	FNexus* Boss = StandItWaiting(*this, Fight, Before);
	if (!Boss)
	{
		return false;
	}
	ACataclysmPlayerCharacter* Player = Fight.Player;
	Boss->bWaitsForThePlayersFirstAction = false;
	PassWithTheCamera(Fight, Boss, 0.5f);

	// IN THE MIDDLE OF THE GLIDE, TOWARDS THE CHARACTER.
	const float WhenTurned = Player->CameraDistanceNow();
	Player->AddCameraZoom(1.0f);
	const float Chosen = Player->GetTargetCameraDistance();
	TestTrue(TEXT("**a notch closer is closer than where the camera was**"), Chosen < WhenTurned);
	PassWithTheCamera(Fight, Boss, 2.0f);
	TestEqual(TEXT("**and there it stays**"), Player->CameraDistanceNow(), Chosen, 1.0f);
	TestTrue(TEXT("CONTROL: the fight goes on"), Boss->FightSeconds() > 1.0f);

	KillThe(Boss, Player);
	PassWithTheCamera(Fight, Boss, 1.5f);
	TestEqual(TEXT("**at the end too**"), Player->CameraDistanceNow(), Chosen, 1.0f);
	return true;
}

CATACLYSM_FIGHT_CAMERA_TEST(FCataclysmFightCameraFurthestTest, "Cataclysm.FightCamera.APlayerAlreadyFurthestBackNoticesNothing")
bool FCataclysmFightCameraFurthestTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmFightCameraTest;
	FNexusFight Fight(*this);
	float Before = 0.0f;
	FNexus* Boss = StandItWaiting(*this, Fight, Before);
	if (!Boss)
	{
		return false;
	}
	ACataclysmPlayerCharacter* Player = Fight.Player;
	Player->AddCameraZoom(-1000.0f);
	PassWithTheCamera(Fight, Boss, 2.0f);
	const float Furthest = Player->CameraDistanceNow();
	TestEqual(TEXT("**the fight's distance is not past the wheel's furthest**"), Furthest, FNexus::NexusCameraCm, 1.0f);
	Boss->bWaitsForThePlayersFirstAction = false;
	float Most = 0.0f;
	Fight.Pass(Boss, 1.5f, [&]
	{
		Player->Tick(0.05f);
		Most = FMath::Max(Most, FMath::Abs(Player->CameraDistanceNow() - Furthest));
	});
	KillThe(Boss, Player);
	Fight.Pass(Boss, 1.5f, [&]
	{
		Player->Tick(0.05f);
		Most = FMath::Max(Most, FMath::Abs(Player->CameraDistanceNow() - Furthest));
	});
	TestTrue(FString::Printf(TEXT("**it never moved** (%.2f cm)"), Most), Most < 1.0f);
	return true;
}

CATACLYSM_FIGHT_CAMERA_TEST(FCataclysmFightCameraPlayerEndsTest,
							"Cataclysm.FightCamera.ThePlayersDeathAndLeavingTheRoomBringItBack")
bool FCataclysmFightCameraPlayerEndsTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmFightCameraTest;
	FNexusFight Fight(*this);
	float Before = 0.0f;
	FNexus* Boss = StandItWaiting(*this, Fight, Before);
	if (!Boss)
	{
		return false;
	}
	ACataclysmPlayerCharacter* Player = Fight.Player;
	Boss->bWaitsForThePlayersFirstAction = false;
	PassWithTheCamera(Fight, Boss, 0.1f);
	TestEqual(TEXT("set-up: the camera is told to stand back"), Player->GetTargetCameraDistance(), FNexus::NexusCameraCm, 1.0f);

	const FVector Inside = Player->GetActorLocation();
	Player->SetActorLocation(Fight.Room.At(0.0, 4000.0, 100.0));
	PassWithTheCamera(Fight, Boss, 0.1f);
	TestEqual(TEXT("**out of the room it returns**"), Player->GetTargetCameraDistance(), Before, 1.0f);
	Player->SetActorLocation(Inside);
	PassWithTheCamera(Fight, Boss, 1.1f);
	TestEqual(TEXT("back in the room it stands back again"), Player->CameraDistanceNow(), FNexus::NexusCameraCm, 1.0f);

	KillThe(Player, Boss);
	TestTrue(TEXT("set-up: the player died"), UCataclysmSkillEffects::IsDead(Player));
	PassWithTheCamera(Fight, Boss, 0.1f);
	TestEqual(TEXT("**the player's death brings it back**"), Player->GetTargetCameraDistance(), Before, 1.0f);
	return true;
}

CATACLYSM_FIGHT_CAMERA_TEST(FCataclysmFightCameraLoadTest, "Cataclysm.FightCamera.ALoadInTheFightStartsBackThereAtOnce")
bool FCataclysmFightCameraLoadTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmFightCameraTest;
	FNexusFight Fight(*this);
	float Before = 0.0f;
	FNexus* Boss = StandItWaiting(*this, Fight, Before);
	if (!Boss)
	{
		return false;
	}
	ACataclysmPlayerCharacter* Player = Fight.Player;
	Boss->GoOnFromASave(40.0f, TArray<int32>());
	PassWithTheCamera(Fight, Boss, 0.05f);
	TestEqual(TEXT("**at 12 m in one frame, before the player's first action**"), Player->CameraDistanceNow(),
			  FNexus::NexusCameraCm, 1.0f);
	Boss->bWaitsForThePlayersFirstAction = false;
	PassWithTheCamera(Fight, Boss, 0.5f);
	TestEqual(TEXT("and it stays there when the fight goes on"), Player->CameraDistanceNow(), FNexus::NexusCameraCm, 1.0f);
	KillThe(Boss, Player);
	PassWithTheCamera(Fight, Boss, 1.1f);
	TestEqual(TEXT("**and returns at its end**"), Player->CameraDistanceNow(), Before, 1.0f);
	return true;
}

CATACLYSM_FIGHT_CAMERA_TEST(FCataclysmFightCameraOthersTest, "Cataclysm.FightCamera.NoOtherCreatureMovesIt")
bool FCataclysmFightCameraOthersTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmFightCameraTest;
	TArray<FString> WithADistance;
	for (TObjectIterator<UClass> It; It; ++It)
	{
		if (It->IsChildOf<ACataclysmEnemyCharacter>() && !It->HasAnyClassFlags(CLASS_Abstract)
			&& It->GetDefaultObject<ACataclysmEnemyCharacter>()->FightCameraDistanceCm() > 0.0f)
		{
			WithADistance.Add(It->GetName());
		}
	}
	WithADistance.Sort();
	TestEqual(TEXT("**the Void's two bosses, The Cursed Abomination in both its fights and the Siege Commander have a distance of their own**"),
			  FString::Join(WithADistance, TEXT(", ")),
			  FString::Join(TArray<FString>{ACataclysmAbominationCharacter::StaticClass()->GetName(),
											ACataclysmGraveGatekeeperCharacter::StaticClass()->GetName(),
											ACataclysmSiegeCommanderCharacter::StaticClass()->GetName(),
											FNexus::StaticClass()->GetName(), ACataclysmWatcherCharacter::StaticClass()->GetName()},
							TEXT(", ")));

	FNexusFight Fight(*this);
	ACataclysmPsykerCharacter* Boss = Fight.Player ? Fight.Stand<ACataclysmPsykerCharacter>() : nullptr;
	if (!TestNotNull(TEXT("set-up: another Cataclysm's boss stands there"), Boss))
	{
		return false;
	}
	Fight.GiveThePlayerHealth();
	const float Before = Fight.Player->GetTargetCameraDistance();
	PassWithTheCamera(Fight, Boss, 1.5f);
	TestEqual(TEXT("**its fight moves nothing**"), Fight.Player->CameraDistanceNow(), Before, 1.0f);
	TestTrue(TEXT("**and the camera looks at the player**"), Fight.Player->CameraLooksBeside().IsNearlyZero(0.1));
	return true;
}

CATACLYSM_FIGHT_CAMERA_TEST(FCataclysmFightCameraLooksTowardTest, "Cataclysm.FightCamera.ItLooksTowardTheNexusWhileItLives")
bool FCataclysmFightCameraLooksTowardTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmFightCameraTest;
	FNexusFight Fight(*this);
	float Before = 0.0f;
	FNexus* Boss = StandItWaiting(*this, Fight, Before);
	if (!Boss)
	{
		return false;
	}
	ACataclysmPlayerCharacter* Player = Fight.Player;
	const USpringArmComponent* Boom = Player->FindComponentByClass<USpringArmComponent>();
	if (!TestNotNull(TEXT("set-up: the camera hangs on a boom"), Boom))
	{
		return false;
	}
	StandThePlayer(Fight, *Boss, 1500.0);
	PassWithTheCamera(Fight, Boss, 0.2f);
	TestTrue(TEXT("**while it waits for the player's first action the camera looks at the player**"),
			 Player->CameraLooksBeside().IsNearlyZero(0.1));

	Boss->bWaitsForThePlayersFirstAction = false;
	PassWithTheCamera(Fight, Boss, 0.3f);
	const double OnItsWay = Player->CameraLooksBeside().Size();
	TestTrue(FString::Printf(TEXT("**it glides**: 0.3 s in it is on its way (%.0f cm)"), OnItsWay),
			 OnItsWay > 40.0 && OnItsWay < FNexus::CameraLooksTowardItCm - 40.0);
	PassWithTheCamera(Fight, Boss, 0.35f);
	FVector Wanted = WhereItIsToLook(*Player, *Boss);
	TestEqual(TEXT("set-up: from 15 m the point is the full 250 cm away"), Wanted.Size(), double(FNexus::CameraLooksTowardItCm), 0.5);
	TestTrue(FString::Printf(TEXT("**after 0.6 s it looks 250 cm from the player toward it** (%s, wanted %s)"),
							 *Player->CameraLooksBeside().ToCompactString(), *Wanted.ToCompactString()),
			 Player->CameraLooksBeside().Equals(Wanted, 1.0));
	TestTrue(TEXT("**and that is where the boom's end stands, counted in the world's directions**"),
			 Boom->GetComponentRotation().RotateVector(Boom->SocketOffset).Equals(Wanted, 1.0));
	TestTrue(TEXT("CONTROL: the boom's beginning, which a leap moves, is where it was"), Boom->TargetOffset.IsNearlyZero(0.1));

	// A THIRD OF THE WAY AT MOST, so a player at its feet is in the middle of the picture again.
	StandThePlayer(Fight, *Boss, -450.0);
	const FVector Stood = Player->GetActorLocation();
	PassWithTheCamera(Fight, Boss, 0.05f);
	Wanted = WhereItIsToLook(*Player, *Boss);
	TestTrue(FString::Printf(TEXT("set-up: that near, the point is a third of the way (%.0f cm)"), Wanted.Size()),
			 Wanted.Size() > 20.0 && Wanted.Size() < FNexus::CameraLooksTowardItCm - 50.0);
	TestTrue(TEXT("**near it the camera looks a third of the way toward it, at once**"), Player->CameraLooksBeside().Equals(Wanted, 1.0));
	TestTrue(TEXT("CONTROL: the look moved nothing of the player"), Player->GetActorLocation().Equals(Stood, 60.0));
	TestEqual(TEXT("CONTROL: the distance is the fight's"), Player->GetTargetCameraDistance(), FNexus::NexusCameraCm, 1.0f);

	// THE CONSOLE NUMBER.
	IConsoleVariable* Number = IConsoleManager::Get().FindConsoleVariable(TEXT("Cataclysm.VoidNexus.CameraLooksTowardIt"));
	if (!TestNotNull(TEXT("set-up: the console number is there"), Number))
	{
		return false;
	}
	ON_SCOPE_EXIT { Number->Set(1, ECVF_SetByConsole); };
	Number->Set(0, ECVF_SetByConsole);
	PassWithTheCamera(Fight, Boss, 0.3f);
	TestTrue(TEXT("**at 0 it goes back**: 0.3 s in it is on its way"), Player->CameraLooksBeside().Size() < Wanted.Size() - 10.0
																		   && Player->CameraLooksBeside().Size() > 10.0);
	PassWithTheCamera(Fight, Boss, 0.35f);
	TestTrue(TEXT("**and after 0.6 s the camera looks at the player**"), Player->CameraLooksBeside().IsNearlyZero(0.1));
	TestTrue(TEXT("**the boom's end is where it was made**"), Boom->SocketOffset.IsNearlyZero(0.1));
	TestEqual(TEXT("**and the distance stays the fight's**"), Player->GetTargetCameraDistance(), FNexus::NexusCameraCm, 1.0f);
	Number->Set(1, ECVF_SetByConsole);
	PassWithTheCamera(Fight, Boss, 0.65f);
	TestTrue(TEXT("at 1 it looks toward it again"), Player->CameraLooksBeside().Equals(WhereItIsToLook(*Player, *Boss), 1.0));

	// ITS DEATH.
	KillThe(Boss, Player);
	TestTrue(TEXT("set-up: it died"), UCataclysmSkillEffects::IsDead(Boss));
	PassWithTheCamera(Fight, Boss, 0.65f);
	TestTrue(TEXT("**its death brings the camera back to the player within 0.6 s**"), Player->CameraLooksBeside().IsNearlyZero(0.1));
	return true;
}

CATACLYSM_FIGHT_CAMERA_TEST(FCataclysmFightCameraLookEndsTest,
							"Cataclysm.FightCamera.ThePlayersDeathAndLeavingTheRoomTurnItBackToThePlayer")
bool FCataclysmFightCameraLookEndsTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmFightCameraTest;
	FNexusFight Fight(*this);
	float Before = 0.0f;
	FNexus* Boss = StandItWaiting(*this, Fight, Before);
	if (!Boss)
	{
		return false;
	}
	ACataclysmPlayerCharacter* Player = Fight.Player;
	StandThePlayer(Fight, *Boss, 1500.0);
	Boss->bWaitsForThePlayersFirstAction = false;
	PassWithTheCamera(Fight, Boss, 0.65f);
	TestTrue(TEXT("set-up: the camera looks toward it"), Player->CameraLooksBeside().Equals(WhereItIsToLook(*Player, *Boss), 1.0));

	const FVector Inside = Player->GetActorLocation();
	Player->SetActorLocation(Fight.Room.At(0.0, 4000.0, 100.0));
	PassWithTheCamera(Fight, Boss, 0.3f);
	TestTrue(TEXT("**out of the room it goes back**: 0.3 s in it is on its way"),
			 Player->CameraLooksBeside().Size() > 10.0 && Player->CameraLooksBeside().Size() < FNexus::CameraLooksTowardItCm - 10.0);
	PassWithTheCamera(Fight, Boss, 0.35f);
	TestTrue(TEXT("**and after 0.6 s the camera looks at the player**"), Player->CameraLooksBeside().IsNearlyZero(0.1));
	Player->SetActorLocation(Inside);
	PassWithTheCamera(Fight, Boss, 0.65f);
	TestTrue(TEXT("back in the room it looks toward it again"), Player->CameraLooksBeside().Equals(WhereItIsToLook(*Player, *Boss), 1.0));

	KillThe(Player, Boss);
	TestTrue(TEXT("set-up: the player died"), UCataclysmSkillEffects::IsDead(Player));
	PassWithTheCamera(Fight, Boss, 0.65f);
	TestTrue(TEXT("**the player's death brings it back to them within 0.6 s**"), Player->CameraLooksBeside().IsNearlyZero(0.1));
	return true;
}

CATACLYSM_FIGHT_CAMERA_TEST(FCataclysmFightCameraLookGoneTest, "Cataclysm.FightCamera.ANexusTakenOutOfTheWorldLetsTheCameraGo")
bool FCataclysmFightCameraLookGoneTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmFightCameraTest;
	FNexusFight Fight(*this);
	float Before = 0.0f;
	FNexus* Boss = StandItWaiting(*this, Fight, Before);
	if (!Boss)
	{
		return false;
	}
	ACataclysmPlayerCharacter* Player = Fight.Player;
	StandThePlayer(Fight, *Boss, 1500.0);
	Boss->bWaitsForThePlayersFirstAction = false;
	PassWithTheCamera(Fight, Boss, 0.65f);
	TestTrue(TEXT("set-up: it draws the camera"), Player->CameraLooksBeside().Size() > 200.0);
	Boss->Destroy();
	PassWithTheCamera(Fight, nullptr, 0.65f);
	TestTrue(TEXT("**destroyed while it drew the camera, it lets it go back to the player**"),
			 Player->CameraLooksBeside().IsNearlyZero(0.1));
	return true;
}

CATACLYSM_FIGHT_CAMERA_TEST(FCataclysmFightCameraLeapTest, "Cataclysm.FightCamera.ALeapNearTheNexusDoesNotThrowTheCamera")
bool FCataclysmFightCameraLeapTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmFightCameraTest;
	FNexusFight Fight(*this);
	float Before = 0.0f;
	FNexus* Boss = StandItWaiting(*this, Fight, Before);
	if (!Boss || !TestNotNull(TEXT("set-up: the camera hangs on a boom"), Fight.Player->FindComponentByClass<USpringArmComponent>()))
	{
		return false;
	}
	Boss->bWaitsForThePlayersFirstAction = false;

	// FROM 9 M TO 3 M, in half a second: the look goes from 250 cm to a third of 3 m, and it goes there with the boom. Measured from the
	// character, which stands at the landing place from the first moment, it was a third of 3 m at once: a jump of 150 cm in one picture.
	double OffTheRule = 0.0;
	double Move = LeapAndWatchTheLook(*this, Fight, *Boss, 900.0, 300.0, 0.5f, OffTheRule);
	TestTrue(FString::Printf(TEXT("**in a leap toward it the look keeps to the rule, measured from where the player is seen** (off by %.1f cm at most)"),
							 OffTheRule),
			 OffTheRule < 1.0);
	TestTrue(FString::Printf(TEXT("**and moves no more than a third of what the leap covers in a step** (%.1f cm at most between two steps)"), Move),
			 Move > 1.0 && Move < 30.0);

	// ACROSS IT, from 4 m on one side to 4 m on the other: the look shrinks to nothing over it and grows on the other side. Measured from
	// the character it stood on the other side at once, 267 cm from where it had been.
	Move = LeapAndWatchTheLook(*this, Fight, *Boss, 400.0, -400.0, 0.5f, OffTheRule);
	TestTrue(FString::Printf(TEXT("**in a leap across it the look keeps to the rule** (off by %.1f cm at most)"), OffTheRule), OffTheRule < 1.0);
	TestTrue(FString::Printf(TEXT("**and crosses with the player, step by step** (%.1f cm at most between two steps)"), Move),
			 Move > 1.0 && Move < 40.0);
	return true;
}

#endif // WITH_AUTOMATION_TESTS
