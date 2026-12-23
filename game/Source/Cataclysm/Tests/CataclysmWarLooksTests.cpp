// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmWarLooks.h"
#include "Components/SceneComponent.h"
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
		TestTrue(*FString::Printf(TEXT("%s names their files"), Skill), Look.FilesOf(FName(Skill)).Num() >= 2);
		TestTrue(*FString::Printf(TEXT("%s has effects as well"), Skill), FCataclysmSkillVisuals::Table().ContainsByPredicate(
			[Skill](const FCataclysmSkillVisual& Row) { return FName(Row.SkillRow) == FName(Skill); }));
	}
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

#endif // WITH_AUTOMATION_TESTS
