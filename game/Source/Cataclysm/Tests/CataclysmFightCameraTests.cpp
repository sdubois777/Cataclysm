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
	return true;
}

#endif // WITH_AUTOMATION_TESTS
