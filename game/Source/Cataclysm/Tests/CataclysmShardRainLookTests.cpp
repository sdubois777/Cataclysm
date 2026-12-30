// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmDebuffs.h"
#include "AbilitySystem/CataclysmShardRainLook.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmTargeting.h"
#include "AbilitySystemComponent.h"
#include "Character/CataclysmBodyBones.h"
#include "Character/CataclysmImpCharacter.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/TargetPoint.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Misc/ScopeExit.h"
#include "Tests/CataclysmTestWorld.h"

/** WHAT SHARD RAIN IS SEEN AS (`CataclysmShardRainLook.h`), 2026-12-30. Whether it looks like glass is judged in pictures and a film. */
namespace CataclysmShardRainLookTest
{
	using EMoment = ECataclysmVisualMoment;
	using FLook = FCataclysmShardRainLook;
	constexpr float RainFrame = 1.0f / 60.0f;

	/** The clock and the glass: the test world ticks no actor. */
	void RunTheGlass(UWorld* World, float Seconds)
	{
		for (int32 Index = 0; Index < FMath::CeilToInt32(Seconds / RainFrame); ++Index)
		{
			CataclysmTestWorld::RunClock(World, RainFrame, RainFrame);
			TArray<ACataclysmShardRain*> Ours;
			for (TActorIterator<ACataclysmShardRain> It(World); It; ++It)
			{
				Ours.Add(*It);
			}
			for (ACataclysmShardRain* One : Ours)
			{
				One->Tick(RainFrame);
			}
		}
	}

	void Splinter(const AActor* One, bool bHas)
	{
		if (UAbilitySystemComponent* Its = UCataclysmTargeting::AbilitySystemOf(One))
		{
			Its->SetLooseGameplayTagCount(UCataclysmDebuffs::VoidSplinterTag(), bHas ? 1 : 0);
		}
	}

	/** One shard strikes it, out of the south. */
	void StrikeIt(const AActor& User, AActor& Struck)
	{
		FCataclysmVisualPlace Place;
		Place.At = Struck.GetActorLocation();
		Place.Toward = Place.At + FVector(100.0, 0.0, 0.0);
		Place.Body = &Struck;
		FLook::Look.Play(User, FLook::SkillRow, EMoment::Hit, TEXT("Void"), Place);
	}

	struct FRainScene
	{
		FRainScene()
		{
			World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
			User = World ? World->SpawnActor<ACataclysmPlayerCharacter>(FVector(0.0, 0.0, 96.0), FRotator::ZeroRotator) : nullptr;
			Enemy = World ? World->SpawnActor<ACataclysmImpCharacter>(FVector(600.0, 0.0, 96.0), FRotator::ZeroRotator) : nullptr;
		}
		~FRainScene()
		{
			if (World)
			{
				World->DestroyWorld(false);
			}
		}
		bool IsReady(FAutomationTestBase& Test) const
		{
			return Test.TestNotNull(TEXT("set-up: a player"), User) && Test.TestNotNull(TEXT("set-up: an enemy"), Enemy)
				&& Test.TestNotNull(TEXT("set-up: THE GLASS IS HERE (`tools/generate_shard_rain.py` makes it)"), ACataclysmShardRain::Of(*User));
		}
		/** What flies, standing in for a shot: only its place is asked for. */
		AActor* ShotAt(const FVector& At) const
		{
			return World->SpawnActor<ATargetPoint>(At, FRotator::ZeroRotator);
		}
		ACataclysmShardRain* Looses(AActor& Shot, bool bFromADevice = false) const
		{
			FCataclysmVisualPlace Place;
			Place.At = Place.Toward = Shot.GetActorLocation();
			Place.bFromADevice = bFromADevice;
			return Cast<ACataclysmShardRain>(FLook::Look.Begin(*User, FLook::SkillRow, EMoment::Flight, TEXT("Void"), Place, Shot.GetRootComponent()));
		}

		UWorld* World = nullptr;
		ACataclysmPlayerCharacter* User = nullptr;
		ACataclysmImpCharacter* Enemy = nullptr;
	};
}

#define CATACLYSM_SHARD_RAIN_LOOK_TEST(TestClass, TestName) \
	IMPLEMENT_SIMPLE_AUTOMATION_TEST(TestClass, TestName, EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter) \
	bool TestClass::RunTest(const FString&)

CATACLYSM_SHARD_RAIN_LOOK_TEST(FCataclysmShardRoomTest, "Cataclysm.ShardRainLook.ThreeStayInOneEnemyTheOldestFallsOutAndNotBeforeItWasSeen")
{
	const auto Asked = [this](const TCHAR* What, const TArray<float>& Ages, bool bSticks, int32 FallsOut)
	{
		const FCataclysmShardRainLook::FRoom Room = FCataclysmShardRainLook::RoomFor(Ages);
		TestEqual(*FString::Printf(TEXT("%s: whether it stays in"), What), Room.bSticks, bSticks);
		TestEqual(*FString::Printf(TEXT("%s: which falls out"), What), Room.FallsOut, FallsOut);
	};
	Asked(TEXT("the first"), {}, true, INDEX_NONE);
	Asked(TEXT("the third"), {0.01f, 0.01f}, true, INDEX_NONE);
	Asked(TEXT("A SECOND IN THE SAME FRAME"), {0.0f}, false, INDEX_NONE);
	Asked(TEXT("the fourth"), {2.0f, 5.0f, 1.0f}, true, 1);
	Asked(TEXT("the fourth so soon that none was seen yet"), {0.05f, 0.1f, 0.2f}, false, INDEX_NONE);
	return true;
}

CATACLYSM_SHARD_RAIN_LOOK_TEST(FCataclysmShardFanTest, "Cataclysm.ShardRainLook.EachWaitsLongEnoughBehindTheShoulderToBeSeenAndTwoUsesKeepOneFan")
{
	using namespace CataclysmShardRainLookTest;
	TestEqual(TEXT("three wait with a throw each quarter of a second"), FLook::WaitingFor(0.25f), 3);
	TestEqual(TEXT("and never more than six"), FLook::WaitingFor(0.02f), FLook::MostWaiting);
	for (const float Every : {0.5f, 0.25f, 0.15f, 0.1f, 0.07f})
	{
		// THE NEWEST GOES when all before it have gone, and one throw after that at the soonest is the moment it began to come up.
		TestTrue(*FString::Printf(TEXT("EACH IS THERE 0.3 SECONDS, with a throw every %.2f"), Every), (FLook::WaitingFor(Every) - 1) * Every >= FLook::SeenAtLeastSeconds);
	}
	FRainScene Scene;
	if (!Scene.IsReady(*this))
	{
		return false;
	}
	FCataclysmVisualPlace Place;
	Place.At = Place.Toward = Scene.User->GetActorLocation();
	const auto Begins = [&]() { return Cast<ACataclysmShardRain>(FLook::Look.Begin(*Scene.User, FLook::SkillRow, EMoment::Shoulders, TEXT("Void"), Place, Scene.User->GetRootComponent())); };
	ACataclysmShardRain* Its = Begins();
	if (!TestNotNull(TEXT("it begins"), Its))
	{
		return false;
	}
	RunTheGlass(Scene.World, 0.4f);
	TestEqual(TEXT("A FAN OF THREE"), Its->WaitingNow(), 3);
	// A SECOND USE while the first one's last pieces are still on their way.
	TestTrue(TEXT("a second use is shown by the same glass"), Begins() == Its);
	FLook::Look.End(*Its);
	RunTheGlass(Scene.World, 0.05f);
	TestTrue(TEXT("THE FIRST USE ENDS AND THE SECOND ONE'S PIECES STAY"), Its->IsRising() && Its->WaitingNow() == 3);
	TestEqual(TEXT("and none falls"), Its->LooseNow(), 0);
	FLook::Look.End(*Its);
	TestFalse(TEXT("with the last use it is over"), Its->IsRising());
	TestEqual(TEXT("AND THEY FALL"), Its->LooseNow(), 3);
	return true;
}

CATACLYSM_SHARD_RAIN_LOOK_TEST(FCataclysmShardRisesTest, "Cataclysm.ShardRainLook.OneComesUpBehindTheShoulderGoesFromThereAndIsGoneWithItsShot")
{
	using namespace CataclysmShardRainLookTest;
	FRainScene Scene;
	if (!Scene.IsReady(*this))
	{
		return false;
	}
	FCataclysmVisualPlace Place;
	Place.At = Place.Toward = Scene.User->GetActorLocation();
	ACataclysmShardRain* Its = Cast<ACataclysmShardRain>(
		FLook::Look.Begin(*Scene.User, FLook::SkillRow, EMoment::Shoulders, TEXT("Void"), Place, Scene.User->GetRootComponent()));
	if (!TestNotNull(TEXT("it begins with the skill"), Its))
	{
		return false;
	}
	RunTheGlass(Scene.World, 0.2f);
	FTransform Drawn;
	if (!TestTrue(TEXT("ONE IS DRAWN BEFORE ANY IS THROWN"), Its->DrawnWith()->GetInstanceTransform(0, Drawn, /*bWorldSpace=*/true)))
	{
		return false;
	}
	const FVector Beside = Drawn.GetLocation() - Scene.User->GetActorLocation();
	TestTrue(*FString::Printf(TEXT("BEHIND the user (%.0f cm ahead)"), Beside.X), Beside.X < -10.0);
	TestTrue(*FString::Printf(TEXT("and as high as the shoulder (%.0f cm over the middle)"), Beside.Z), Beside.Z > 30.0);

	// IT TURNS WITH THE USER AND NOT ON THE FLOOR: it hangs on the shoulder.
	AActor* Shot = Scene.ShotAt(Scene.User->GetActorLocation());
	TestTrue(TEXT("the shot is drawn by the same one"), Scene.Looses(*Shot) == Its);
	RunTheGlass(Scene.World, RainFrame);
	TestTrue(TEXT("IT SETS OFF FROM BEHIND THE SHOULDER"), Its->FirstFlyingAt().Get(FVector::ZeroVector).X < 0.0);
	Shot->SetActorLocation(FVector(500.0, 0.0, 96.0));
	RunTheGlass(Scene.World, 0.2f);
	TestTrue(TEXT("AND FLIES WHERE ITS SHOT IS"), FVector::Dist(Its->FirstFlyingAt().Get(FVector::ZeroVector), Shot->GetActorLocation()) < 1.0);
	Shot->Destroy();
	RunTheGlass(Scene.World, 0.05f);
	TestEqual(TEXT("nothing flies on without its shot"), Its->FlyingNow(), 0);
	TestTrue(TEXT("it broke, for it struck nobody"), Its->LooseNow() > 0);

	AActor* Far = Scene.ShotAt(FVector(300.0, 300.0, 50.0));
	Scene.Looses(*Far, /*bFromADevice=*/true);
	RunTheGlass(Scene.World, RainFrame);
	TestTrue(TEXT("ONE OF A TRAP'S SETS OFF FROM THE TRAP"), FVector::Dist(Its->FirstFlyingAt().Get(FVector::ZeroVector), Far->GetActorLocation()) < 1.0);
	Far->Destroy();

	const TWeakObjectPtr<ACataclysmShardRain> Seen = Its;
	TestTrue(TEXT("its own kind ends it"), FLook::Look.End(*Its));
	TestFalse(TEXT("and leaves an actor of another kind alone"), FLook::Look.End(*Scene.User));
	TestFalse(TEXT("no more comes up"), Its->IsRising());
	// THOSE THAT WAITED FALL AND BREAK on the floor first.
	RunTheGlass(Scene.World, 1.6f);
	TestFalse(TEXT("AND ALL OF IT IS GONE"), Seen.IsValid());
	return true;
}

CATACLYSM_SHARD_RAIN_LOOK_TEST(FCataclysmShardSticksTest, "Cataclysm.ShardRainLook.ItStaysInTheEnemyAsLongAsThatHasTheVoidSplinter")
{
	using namespace CataclysmShardRainLookTest;
	FRainScene Scene;
	if (!Scene.IsReady(*this))
	{
		return false;
	}
	ACataclysmShardRain* Its = ACataclysmShardRain::Of(*Scene.User);
	StrikeIt(*Scene.User, *Scene.Enemy);
	Splinter(Scene.Enemy, true);
	TestEqual(TEXT("A FLASH where it went in"), Its->FlashesNow(), 1);
	RunTheGlass(Scene.World, 0.13f);
	TestEqual(TEXT("IT STAYS STUCK"), Its->StuckIn(*Scene.Enemy), 1);
	TestTrue(TEXT("SIX TO EIGHT SPLINTERS BURST OFF"), Its->LooseNow() >= 6 && Its->LooseNow() <= 8);

	const auto OffIts = [&]()
	{
		// THE LARGEST DRAWN IS THE ONE THAT STICKS: what broke off is loose and small, and is gone after half a second.
		FTransform Drawn;
		Its->DrawnWith()->GetInstanceTransform(0, Drawn, /*bWorldSpace=*/true);
		return Drawn.GetLocation() - Scene.Enemy->GetActorLocation();
	};
	const FVector Before = OffIts();
	TestTrue(*FString::Printf(TEXT("in its body (%.0f cm from the middle)"), Before.Size()), Before.Size() < 130.0);
	if (const TOptional<FCataclysmBodyTrunk> Trunk = FCataclysmBodyTrunk::Of(*Scene.Enemy); TestTrue(TEXT("set-up: it has a trunk"), Trunk.IsSet()))
	{
		// WHERE IT GOES THROUGH THE SKIN is on the body that is seen: not farther from the line through it than half its width and a little.
		FTransform Drawn;
		Its->DrawnWith()->GetInstanceTransform(0, Drawn, /*bWorldSpace=*/true);
		const FVector Skin = Drawn.GetLocation() + Drawn.GetUnitAxis(EAxis::X) * ACataclysmShardRain::SkinAtCm * ACataclysmShardRain::DrawnLong;
		const double Off = FMath::PointDistToSegment(Skin, Trunk->Hips, Trunk->Shoulders);
		TestTrue(*FString::Printf(TEXT("AND NOT IN THE AIR (%.0f cm from the line of its trunk, half as wide as %.0f)"), Off, Trunk->HalfWideCm), Off < FMath::Max(Trunk->HalfWideCm, 0.45 * Trunk->LongCm) + 12.0);
	}
	TestEqual(TEXT("the flash is over after a tenth of a second"), Its->FlashesNow(), 0);
	Scene.Enemy->SetActorLocation(FVector(600.0, 400.0, 96.0));
	RunTheGlass(Scene.World, 0.6f);
	TestTrue(TEXT("AND GOES WITH IT"), FVector::Dist(OffIts(), Before) < 40.0);

	for (int32 Index = 0; Index < 4; ++Index)
	{
		StrikeIt(*Scene.User, *Scene.Enemy);
		RunTheGlass(Scene.World, 0.5f);
	}
	TestEqual(TEXT("NEVER MORE THAN THREE in one"), Its->StuckIn(*Scene.Enemy), FLook::MostInOne);
	for (int32 Index = 0; Index < 200; ++Index)
	{
		StrikeIt(*Scene.User, *Scene.Enemy);
	}
	TestTrue(TEXT("and two hundred blows in one frame leave a bounded number of loose pieces"), Its->LooseNow() <= FLook::MostLoose);
	TestEqual(TEXT("and still three"), Its->StuckIn(*Scene.Enemy), FLook::MostInOne);

	Splinter(Scene.Enemy, false);
	RunTheGlass(Scene.World, 0.4f);
	TestEqual(TEXT("THEY FALL OUT WHEN THE SPLINTER IS OVER"), Its->StuckNow(), 0);
	const TWeakObjectPtr<ACataclysmShardRain> Seen = Its;
	RunTheGlass(Scene.World, 1.6f);
	TestFalse(TEXT("and all of it is gone"), Seen.IsValid());

	// AND ONE THAT DIES OF IT, or is taken out of the world at once.
	Its = ACataclysmShardRain::Of(*Scene.User);
	StrikeIt(*Scene.User, *Scene.Enemy);
	if (UAbilitySystemComponent* Whose = UCataclysmTargeting::AbilitySystemOf(Scene.Enemy))
	{
		Whose->AddLooseGameplayTag(UCataclysmSkillEffects::DeadTag());
	}
	RunTheGlass(Scene.World, 0.35f);
	TestEqual(TEXT("IT GOES DOWN WITH THE DEAD"), Its->StuckNow(), 1);
	RunTheGlass(Scene.World, 0.2f);
	TestEqual(TEXT("AND IS GONE AFTER HALF A SECOND"), Its->StuckNow(), 0);
	if (UAbilitySystemComponent* Whose = UCataclysmTargeting::AbilitySystemOf(Scene.Enemy))
	{
		Whose->RemoveLooseGameplayTag(UCataclysmSkillEffects::DeadTag());
	}
	Its = ACataclysmShardRain::Of(*Scene.User);
	StrikeIt(*Scene.User, *Scene.Enemy);
	TestEqual(TEXT("set-up: another"), Its->StuckNow(), 1);
	Scene.Enemy->Destroy();
	RunTheGlass(Scene.World, 0.05f);
	TestEqual(TEXT("and not in the air when the body is gone"), Its->StuckNow(), 0);
	return true;
}

CATACLYSM_SHARD_RAIN_LOOK_TEST(FCataclysmShardMostTest, "Cataclysm.ShardRainLook.FortyEightAtMostStickInAllEnemiesTogether")
{
	using namespace CataclysmShardRainLookTest;
	FRainScene Scene;
	if (!Scene.IsReady(*this))
	{
		return false;
	}
	ACataclysmShardRain* Its = ACataclysmShardRain::Of(*Scene.User);
	ACataclysmImpCharacter* First = nullptr;
	for (int32 Index = 0; Index < 20; ++Index)
	{
		ACataclysmImpCharacter* One = Scene.World->SpawnActor<ACataclysmImpCharacter>(FVector(1000.0 + 200.0 * Index, 0.0, 96.0), FRotator::ZeroRotator);
		if (!TestNotNull(TEXT("set-up: one more enemy"), One))
		{
			return false;
		}
		First = First ? First : One;
		Splinter(One, true);
		for (int32 Shard = 0; Shard < FLook::MostInOne; ++Shard)
		{
			StrikeIt(*Scene.User, *One);
			RunTheGlass(Scene.World, RainFrame);
		}
	}
	RunTheGlass(Scene.World, 0.1f);
	TestEqual(TEXT("SIXTY STRUCK AND FORTY-EIGHT STICK"), Its->StuckNow(), FLook::MostStuck);
	TestEqual(TEXT("the first ones are out"), Its->StuckIn(*First), 0);
	return true;
}

#undef CATACLYSM_SHARD_RAIN_LOOK_TEST

#endif // WITH_AUTOMATION_TESTS
