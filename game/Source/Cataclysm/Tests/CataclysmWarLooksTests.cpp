// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmProjectile.h"
#include "AbilitySystem/CataclysmTerrain.h"
#include "AbilitySystem/CataclysmWarLooks.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "Components/BoxComponent.h"
#include "Components/SceneComponent.h"
#include "Engine/TargetPoint.h"
#include "Engine/World.h"
#include "Misc/ScopeExit.h"
#include "Tests/CataclysmTestWorld.h"

/** What War's skills show as models, 2026-12-23. How it looks is judged in pictures. HERE: which signs a blow asks for, and that a second blow of the same
 *  skill adds to the first instead of tearing everything loose anew. */
#define CATACLYSM_WAR_LOOKS_TEST(TestClass, TestName) \
	IMPLEMENT_SIMPLE_AUTOMATION_TEST(TestClass, TestName, EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter) \
	bool TestClass::RunTest(const FString&)

CATACLYSM_WAR_LOOKS_TEST(FCataclysmWarLooksPlatesTest, "Cataclysm.WarLooks.EachBlowOfBladestormBreaksOnePlateMoreUpToFive")
{
	const FName Bladestorm(TEXT("War_Sword_Ultimate"));
	int32 Hung = 0;
	for (int32 Blow = 1; Blow <= 7; ++Blow)
	{
		const int32 Before = Hung;
		const TArray<FCataclysmWarSignAsk> Asks = FCataclysmWarLooks::SignsFor(Bladestorm, ECataclysmVisualMoment::Wound, Blow > 1, Hung);
		TestEqual(*FString::Printf(TEXT("after blow %d so many hang"), Blow), Hung, FMath::Min(Blow, FCataclysmWarLooks::MostPlatesOfBladestorm));
		int32 Settled = 0;
		int32 New = 0;
		for (const FCataclysmWarSignAsk& Ask : Asks)
		{
			if (Ask.Sign == ECataclysmWarSign::Plates)
			{
				(Ask.LateSeconds < 0.0f ? Settled : New) += Ask.Steps - Ask.Had;
			}
		}
		TestEqual(*FString::Printf(TEXT("at blow %d those of before are there and still"), Blow), Settled, Before);
		TestEqual(*FString::Printf(TEXT("and at blow %d only what is new tears loose"), Blow), New, Hung - Before);
	}
	// ONE THAT HAD RUN OUT BEGINS ANEW, whatever the caller still remembers.
	FCataclysmWarLooks::SignsFor(Bladestorm, ECataclysmVisualMoment::Wound, /*bAgain=*/false, Hung);
	TestEqual(TEXT("after all fell off, one"), Hung, 1);
	return true;
}

CATACLYSM_WAR_LOOKS_TEST(FCataclysmWarLooksKindTest, "Cataclysm.WarLooks.EachSkillNamesItsFilesAndAStrangersActorIsNotEnded")
{
	const FCataclysmOtherLook& Look = FCataclysmWarLooks::Look();
	TestTrue(TEXT("War's is one of the kinds the game asks"), FCataclysmOtherLook::All().Contains(&Look));
	int32 Skills = 0;
	for (const TCHAR* Skill : {TEXT("War_Sword_Support"), TEXT("War_Sword_Heavy"), TEXT("War_Sword_Ultimate"), TEXT("War_Sword_Special"),
							   TEXT("War_Shield_Movement"), TEXT("War_Shield_Ultimate"), TEXT("War_Shield_Special"), TEXT("War_Shield_Support"),
							   TEXT("War_All_Aura")})
	{
		++Skills;
		TestTrue(*FString::Printf(TEXT("%s shows models"), Skill), Look.Has(FName(Skill), {}));
		// BRACED GUARD SHOWS DENTS in the shield that is held already, which is one material and no model.
		const int32 AtLeast = FName(Skill) == FName(TEXT("War_Shield_Support")) ? 1 : 2;
		TestTrue(*FString::Printf(TEXT("%s names their files"), Skill), Look.FilesOf(FName(Skill)).Num() >= AtLeast);
		TestTrue(*FString::Printf(TEXT("%s has effects as well"), Skill), FCataclysmSkillVisuals::Table().ContainsByPredicate(
			[Skill](const FCataclysmSkillVisual& Row) { return FName(Row.SkillRow) == FName(Skill); }));
	}
	TestTrue(TEXT("Shield Wall shows what sticks in it"), Look.Has(FName(TEXT("War_Shield_Special")), ECataclysmVisualMoment::Stuck));
	TestTrue(TEXT("and lets it fly at the blow that ends it"), Look.Has(FName(TEXT("War_Shield_Special")), ECataclysmVisualMoment::AllRound));
	TestEqual(TEXT("nine were asked"), Skills, 9);
	TestFalse(TEXT("no skill of another damage type does"), Look.Has(FName(TEXT("Demonic_Dagger_Heavy")), {}));
	TestFalse(TEXT("nor does a basic attack"), Look.Has(FName(TEXT("War_Sword_Basic")), {}));
	TestFalse(TEXT("nor one of these at another moment"), Look.Has(FName(TEXT("War_Sword_Heavy")), ECataclysmVisualMoment::Way));

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	AActor* const Stranger = World->SpawnActor<AActor>();
	TestFalse(TEXT("an actor it did not make is not its own to end"), Look.End(*Stranger));
	return true;
}

namespace CataclysmWarWallTest
{
	/** What was begun in the walls, in order, and which of it was told to end. */
	struct FStuck
	{
		TArray<FCataclysmVisualPlace> Begun;
		TArray<AActor*> Shown;
		TArray<AActor*> Ended;
	};
	FStuck Stuck;
	const FName TheWall(TEXT("War_Test_Wall"));

	AActor* StickOne(const AActor& User, FName, ECataclysmVisualMoment, FName, const FCataclysmVisualPlace& Place, USceneComponent*)
	{
		Stuck.Begun.Add(Place);
		return Stuck.Shown.Add_GetRef(User.GetWorld()->SpawnActor<ATargetPoint>(Place.At, FRotator::ZeroRotator));
	}
	bool EndTheOne(AActor& Shown)
	{
		if (!Stuck.Shown.Contains(&Shown))
		{
			return false;
		}
		Stuck.Ended.Add(&Shown);
		return true;
	}
	const FCataclysmOtherLook SticksLook = {
		[](FName Row, TOptional<ECataclysmVisualMoment> Moment) { return Row == TheWall && (!Moment.IsSet() || *Moment == ECataclysmVisualMoment::Stuck); },
		[](FName) { return TArray<FString>{TEXT("/Game/None.Stuck")}; },
		[](const AActor&, FName, ECataclysmVisualMoment, FName, const FCataclysmVisualPlace&) {}, &StickOne, &EndTheOne};
}

/** A wall across +x at 3 metres, one along y = 20 metres that holds nothing in sight, and a wall of the room at y = 40 metres. One shot at each. */
CATACLYSM_WAR_LOOKS_TEST(FCataclysmWarLooksStuckTest, "Cataclysm.WarLooks.AShotStoppedByAWallASkillRaisedIsSeenInItUntilTheWallEnds")
{
	using namespace CataclysmWarWallTest;
	Stuck = FStuck();
	ON_SCOPE_EXIT { Stuck = FStuck(); };
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	FCataclysmSkillVisuals::FScopedTestAnswer Answer(true);
	Answer.InPlaceOfTheOtherLooks.Add(&SticksLook);

	FActorSpawnParameters Always;
	Always.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	const auto Body = [&](const FVector& At) { return World->SpawnActor<ACataclysmEnemyCharacter>(At, FRotator::ZeroRotator, Always); };
	ACataclysmEnemyCharacter* const Raiser = Body(FVector::ZeroVector);
	ACataclysmEnemyCharacter* const Shooter = Body(FVector(1000.0f, 0.0f, 0.0f));
	const auto Raise = [&](float Y)
	{
		return ACataclysmTerrain::Spawn(Raiser, ECataclysmTerrainKind::Wall, FVector(300.0f, Y - 200.0f, 0.0f), FVector(300.0f, Y + 200.0f, 0.0f),
										/*SizeCm=*/400.0f, /*Duration=*/8.0f, /*HoldSeconds=*/0.0f);
	};
	ACataclysmTerrain* const Wall = Raise(0.0f);
	ACataclysmTerrain* const Plain = Raise(2000.0f);
	AActor* const Room = World->SpawnActor<AActor>();
	UBoxComponent* const Stone = NewObject<UBoxComponent>(Room);
	Stone->InitBoxExtent(FVector(50.0f, 300.0f, 300.0f));
	Stone->SetCollisionProfileName(TEXT("BlockAll"));
	Room->SetRootComponent(Stone);
	Stone->RegisterComponent();
	Room->SetActorLocation(FVector(300.0f, 4000.0f, 0.0f));
	if (!TestTrue(TEXT("set-up: two walls and a shooter"), Raiser && Shooter && Wall && Plain))
	{
		return false;
	}
	Wall->HoldWhatSticksFor(TheWall, TEXT("War"), /*SeenToCm=*/110.0f);

	const auto Shoot = [&](float Y)
	{
		const FVector From(1000.0f, Y, 90.0f);
		ACataclysmProjectile* const Shot = ACataclysmProjectile::Fire(Shooter, From, From - FVector(1000.0f, 0.0f, 0.0f), 30.0f, 2000.0f, 0, false, 100.0f,
																	 FGameplayTagContainer(), false);
		for (int32 Frame = 0; Frame < 600 && Shot && !Shot->bFinished; ++Frame)
		{
			Shot->Step(1.0f / 60.0f);
		}
		return Shot && Shot->bBlockedByGeometry;
	};
	TestTrue(TEXT("control: the wall of the room stops a shot"), Shoot(4000.0f));
	TestTrue(TEXT("control: a wall that shows nothing stops one too"), Shoot(2000.0f));
	TestEqual(TEXT("control: and nothing is seen in either"), Stuck.Begun.Num(), 0);
	TestTrue(TEXT("the skill's wall stops one"), Shoot(0.0f));
	if (!TestEqual(TEXT("and it is seen in it, once"), Stuck.Begun.Num(), 1))
	{
		return false;
	}
	TestEqual(TEXT("in the middle of its thickness, at the height it came"), Stuck.Begun[0].At, FVector(300.0, 0.0, 90.0), 1.0f);
	TestTrue(TEXT("pointing the way it flew"), (Stuck.Begun[0].At - Stuck.Begun[0].Toward).GetSafeNormal().Equals(FVector(-1.0, 0.0, 0.0), 0.01));

	for (int32 More = 0; More < ACataclysmTerrain::MostThatStick; ++More)
	{
		Wall->LetItStick(FVector(350.0f, 10.0f * More, 300.0f), FVector(450.0f, 10.0f * More, 300.0f));
	}
	TestEqual(TEXT("above the boards it sticks in their top"), Stuck.Begun.Last().At.Z, 110.0, 0.01);
	TestEqual(TEXT("one wall holds twelve"), Wall->HowManyStick(), 12);
	if (TestEqual(TEXT("the thirteenth ends one"), Stuck.Ended.Num(), 1))
	{
		TestTrue(TEXT("the one that was there first"), Stuck.Ended[0] == Stuck.Shown[0]);
	}
	Wall->Destroy();
	TestEqual(TEXT("all of them end with the wall"), Stuck.Ended.Num(), 13);
	return true;
}

#endif // WITH_AUTOMATION_TESTS
