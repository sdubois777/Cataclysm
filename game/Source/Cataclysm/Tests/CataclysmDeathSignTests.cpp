// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmBodyLayers.h"
#include "AbilitySystem/CataclysmDeathGraves.h"
#include "AbilitySystem/CataclysmDeathSign.h"
#include "AbilitySystem/CataclysmDeathWorn.h"
#include "AbilitySystem/CataclysmDebuffs.h"
#include "AbilitySystem/CataclysmModelLook.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystemComponent.h"
#include "Character/CataclysmImpCharacter.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/ScopeExit.h"
#include "Tests/CataclysmTestWorld.h"
#include "UObject/UObjectIterator.h"

/**
 * Death's signs, 2026-12-23. How they look is judged in pictures. HERE: that bones run level from one place to the other, that linen lies
 * along the arm, and that rime, rot and ash share one layer, which goes when none of them is there any more.
 */
namespace CataclysmDeathSignTest
{
	float Told(USkeletalMeshComponent& Body, const TCHAR* Name)
	{
		UMaterialInstanceDynamic* Layer = Cast<UMaterialInstanceDynamic>(Body.GetOverlayMaterial());
		return Layer ? Layer->K2_GetScalarParameterValue(FName(Name)) : -1.0f;
	}

	/** Everything in this world that draws copies of a model: bones, clods, what lay under feet. */
	int32 DrawnModels(const UWorld* World)
	{
		int32 Count = 0;
		for (TObjectIterator<UInstancedStaticMeshComponent> It; It; ++It)
		{
			Count += It->GetWorld() == World ? It->GetInstanceCount() : 0;
		}
		return Count;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmDeathSignModelsTest, "Cataclysm.DeathSign.BonesRunLevelAndAKnifeLiesAsItPoints",
								 EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmDeathSignModelsTest::RunTest(const FString&)
{
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	AActor* User = World->SpawnActor<AActor>(FVector::ZeroVector, FRotator::ZeroRotator);
	FCataclysmDeathSignAsk Bones;
	Bones.At = FVector(100.0, 0.0, 10.0);
	Bones.Toward = FVector(100.0, 300.0, 210.0);
	Bones.HighCm = 80.0f;
	Bones.Seconds = 1.5f;
	FCataclysmDeathSignAsk Knife;
	Knife.Sign = ECataclysmDeathSign::Knife;
	Knife.At = FVector(0.0, 0.0, 120.0);
	Knife.Toward = FVector(0.0, 0.0, 95.0);
	Knife.Seconds = 1.0f;
	FCataclysmDeathSignAsk None;
	None.Sign = ECataclysmDeathSign::Count;
	None.Seconds = 9.0f;
	const ACataclysmModelLook* Shown = FCataclysmDeathSigns::Show(*User, {Bones, Knife, None});
	if (!TestNotNull(TEXT("they are shown"), Shown))
	{
		return false;
	}
	TestEqual(TEXT("A SIGN THAT IS NONE is left out and does not make them stay longer"), Shown->GetLifeSpan(), 1.6f, 0.02f);
	const UInstancedStaticMeshComponent* Its = Shown->DrawnWith(FCataclysmDeathSigns::ModelOf(ECataclysmDeathSign::Bones));
	const UInstancedStaticMeshComponent* Blade = Shown->DrawnWith(FCataclysmDeathSigns::ModelOf(ECataclysmDeathSign::Knife));
	if (!TestNotNull(TEXT("the bones"), Its) || !TestNotNull(TEXT("and the knife"), Blade))
	{
		return false;
	}
	TestEqual(TEXT("bones are as long as their way over the floor"), Its->PerInstanceSMCustomData[3], 300.0f, 0.01f);
	TestEqual(TEXT("and their point stands as high as it was asked for"), Its->PerInstanceSMCustomData[5], 80.0f, 0.01f);
	TestTrue(TEXT("high bones cast a shadow"), Its->CastShadow);
	FTransform Stands;
	Its->GetInstanceTransform(0, Stands, /*bWorldSpace=*/true);
	TestTrue(TEXT("LEVEL, though the other place is two meters higher"), Stands.GetUnitAxis(EAxis::X).Equals(FVector::RightVector, 0.001));
	Blade->GetInstanceTransform(0, Stands, /*bWorldSpace=*/true);
	TestTrue(TEXT("a knife that points down lies so"), Stands.GetUnitAxis(EAxis::X).Equals(-FVector::UpVector, 0.001));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmDeathSignBodyTest, "Cataclysm.DeathSign.RimeAndRotShareOneLayerThatGoesWithTheLastOfThem",
								 EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmDeathSignBodyTest::RunTest(const FString&)
{
	using namespace CataclysmDeathSignTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	AActor* Enemy = World->SpawnActor<AActor>(FVector::ZeroVector, FRotator::ZeroRotator);
	USkeletalMeshComponent* Body = NewObject<USkeletalMeshComponent>(Enemy);
	Body->SetSkeletalMesh(LoadObject<USkeletalMesh>(nullptr, TEXT("/Engine/EngineMeshes/SkeletalCube.SkeletalCube")));
	Enemy->SetRootComponent(Body);
	Body->SetWorldScale3D(FVector(2.0));
	Body->RegisterComponent();
	const auto Lies = [Body] { return UCataclysmBodyLayers::Has(*Body, FCataclysmDeathSigns::OnTheBody); };

	FCataclysmDeathSigns::EndRime(*Body);
	TestFalse(TEXT("to end what was never there lays nothing on"), Lies());
	FCataclysmDeathSigns::Rime(*Body, 0.28f, 1.0f);
	if (!TestTrue(TEXT("rime lies on the body"), Lies()))
	{
		return false;
	}
	TestTrue(TEXT("and it was told how tall that is"), Told(*Body, TEXT("Tall")) > 1.0f);
	CataclysmTestWorld::RunClock(World, 0.6f);
	FCataclysmDeathSigns::Rime(*Body, 0.52f, 1.0f);
	TestEqual(TEXT("A STRONGER SLOW climbs on from where the rime stood"), Told(*Body, TEXT("RimeWas")), 0.28f, 0.001f);
	TestEqual(TEXT("to its own height"), Told(*Body, TEXT("RimeTo")), 0.52f, 0.001f);
	FCataclysmDeathSigns::Rot(*Body, FVector(0.0, 0.0, 10.0), 40.0f, 0.0f);
	TestEqual(TEXT("rot reaches as far as it was asked for on a body drawn twice as large"), Told(*Body, TEXT("RotCm")), 20.0f, 0.001f);
	CataclysmTestWorld::RunClock(World, 2.0f);
	TestTrue(TEXT("the rime's time is over and THE ROT KEEPS THE LAYER"), Lies());
	FCataclysmDeathSigns::EndRot(*Body);
	TestTrue(TEXT("ended, it still falls to dust"), Lies());
	CataclysmTestWorld::RunClock(World, 0.7f);
	TestFalse(TEXT("and then nothing lies on the body"), Lies());
	FCataclysmDeathSigns::Rime(*Body, 0.08f, 0.5f);
	TestEqual(TEXT("rime that comes anew climbs from the floor"), Told(*Body, TEXT("RimeWas")), 0.0f, 0.001f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmDeathAshTest, "Cataclysm.DeathSign.AshClimbsTheWholeBodyAndGoesBackTheSameWay",
								 EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmDeathAshTest::RunTest(const FString&)
{
	using namespace CataclysmDeathSignTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	AActor* Enemy = World->SpawnActor<AActor>(FVector::ZeroVector, FRotator::ZeroRotator);
	USkeletalMeshComponent* Body = NewObject<USkeletalMeshComponent>(Enemy);
	Enemy->SetRootComponent(Body);
	Body->RegisterComponent();
	const auto Lies = [Body] { return UCataclysmBodyLayers::Has(*Body, FCataclysmDeathSigns::OnTheBody); };
	const auto Now = [World] { return static_cast<float>(World->GetTimeSeconds()); };
	TestFalse(TEXT("**WHAT HAS NO BODY WITH A SKELETON GETS NONE**"), FCataclysmDeathSigns::Ash(*Body, 0.0f) || Lies());

	Body->SetSkeletalMesh(LoadObject<USkeletalMesh>(nullptr, TEXT("/Engine/EngineMeshes/SkeletalCube.SkeletalCube")));
	FCataclysmDeathSigns::EndAsh(*Body);
	TestFalse(TEXT("to end what was never there lays nothing on"), Lies());
	if (!TestTrue(TEXT("ash lies on the body"), FCataclysmDeathSigns::Ash(*Body, 0.0f) && Lies()))
	{
		return false;
	}
	TestEqual(TEXT("it climbs from the feet"), Told(*Body, TEXT("AshWas")), 0.0f, 0.001f);
	TestEqual(TEXT("from this moment on"), Told(*Body, TEXT("AshFrom")), Now(), 0.001f);
	TestTrue(TEXT("and the material knows how tall the body is"), Told(*Body, TEXT("Tall")) > 1.0f);
	const float Came = Now();
	CataclysmTestWorld::RunClock(World, 1.0f);
	FCataclysmDeathSigns::Ash(*Body, 0.0f);
	TestEqual(TEXT("WEAKENED AGAIN IT DOES NOT CLIMB AGAIN"), Told(*Body, TEXT("AshFrom")), Came, 0.001f);

	// BESIDE THE OTHER TWO on the same body, and none of them takes another along.
	FCataclysmDeathSigns::Rime(*Body, 0.28f, 0.5f);
	FCataclysmDeathSigns::Rot(*Body, FVector(0.0, 0.0, 10.0), 40.0f, 0.5f);
	TestTrue(TEXT("all three on one layer"), Told(*Body, TEXT("AshTo")) > 0.0f && Told(*Body, TEXT("RimeTo")) > 0.0f && Told(*Body, TEXT("RotCm")) > 0.0f);
	CataclysmTestWorld::RunClock(World, 2.0f);
	TestTrue(TEXT("rime and rot are over and THE ASH KEEPS THE LAYER"), Lies());
	TestTrue(TEXT("and has not begun to go"), Told(*Body, TEXT("AshEnds")) > Now());

	// IT GOES, AND IS WEAKENED AGAIN HALFWAY.
	FCataclysmDeathSigns::EndAsh(*Body);
	const float Ended = Now();
	TestEqual(TEXT("ended, it goes from this moment on"), Told(*Body, TEXT("AshEnds")), Ended, 0.001f);
	CataclysmTestWorld::RunClock(World, 0.5f * FCataclysmDeathSigns::AshGoesSeconds);
	TestTrue(TEXT("it is still seen as it goes"), Lies());
	const float StandsAt = 1.0f - (Now() - Ended) / FCataclysmDeathSigns::AshGoesSeconds;
	FCataclysmDeathSigns::Ash(*Body, 0.0f);
	TestEqual(TEXT("**WEAKENED WHILE IT GOES, IT CLIMBS FROM WHERE IT STANDS**"), Told(*Body, TEXT("AshWas")), StandsAt, 0.001f);
	TestTrue(TEXT("about half way"), StandsAt > 0.2f && StandsAt < 0.8f);
	CataclysmTestWorld::RunClock(World, 1.0f);
	TestTrue(TEXT("and the end it had begun does not take it off"), Lies());

	FCataclysmDeathSigns::EndAsh(*Body);
	CataclysmTestWorld::RunClock(World, FCataclysmDeathSigns::AshGoesSeconds + 0.2f);
	TestFalse(TEXT("**GONE, NOTHING LIES ON THE BODY**"), Lies());
	FCataclysmDeathSigns::Ash(*Body, 0.5f);
	TestEqual(TEXT("ash that comes anew climbs from the feet"), Told(*Body, TEXT("AshWas")), 0.0f, 0.001f);
	CataclysmTestWorld::RunClock(World, 0.5f + FCataclysmDeathSigns::AshGoesSeconds + 0.2f);
	TestFalse(TEXT("and with a time of its own it ends by itself"), Lies());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmDeathWornTest, "Cataclysm.DeathSign.AKeptSignEndsOnceWithItsConditionItsBodysDeathOrWithOneTooMany",
								 EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmDeathWornTest::RunTest(const FString&)
{
	using namespace CataclysmDeathSignTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const FGameplayTag Slowed = UCataclysmDebuffs::CrippleTag();
	TArray<ACataclysmImpCharacter*> Enemies;
	for (int32 Index = 0; Index < 5; ++Index)
	{
		Enemies.Add(World->SpawnActor<ACataclysmImpCharacter>(FVector(300.0 * Index, 0.0, 200.0), FRotator::ZeroRotator));
		if (!TestTrue(TEXT("set-up: an enemy that can be slowed"), Enemies.Last() && Enemies.Last()->GetAbilitySystemComponent()))
		{
			return false;
		}
		Enemies.Last()->GetAbilitySystemComponent()->AddLooseGameplayTag(Slowed);
	}
	TestNull(TEXT("nothing is there before anybody has any"), ACataclysmDeathWorn::Find(World));
	ACataclysmDeathWorn* Worn = ACataclysmDeathWorn::In(World);
	if (!TestNotNull(TEXT("the one of this world"), Worn))
	{
		return false;
	}
	TestTrue(TEXT("there is only the one"), ACataclysmDeathWorn::In(World) == Worn);
	const FName Sign(TEXT("Test"));
	constexpr int32 Most = 4;
	int32 Ended[5] = {};
	for (int32 Index = 0; Index < 5; ++Index)
	{
		Worn->KeepWhile(*Enemies[Index], Sign, Slowed, [&Ended, Index] { ++Ended[Index]; }, Most);
	}
	TestTrue(TEXT("WITH ONE MORE THAN SHOW IT AT ONCE the oldest ends"), Ended[0] == 1 && !Worn->IsKept(*Enemies[0], Sign));
	CataclysmTestWorld::RunClock(World, 1.0f);
	TestTrue(TEXT("the others keep theirs for as long as they are slowed"), Ended[1] + Ended[2] + Ended[3] + Ended[4] == 0 && Worn->IsKept(*Enemies[4], Sign));

	// THE SLOW ENDS, ONE DIES, ONE IS GONE.
	Enemies[1]->GetAbilitySystemComponent()->RemoveLooseGameplayTag(Slowed);
	Enemies[2]->GetAbilitySystemComponent()->AddLooseGameplayTag(UCataclysmSkillEffects::DeadTag());
	Enemies[3]->Destroy();
	CataclysmTestWorld::RunClock(World, 1.0f);
	TestEqual(TEXT("no longer slowed: ended, once"), Ended[1], 1);
	TestEqual(TEXT("dead: ended, once"), Ended[2], 1);
	TestEqual(TEXT("one that is gone took its signs along, and nothing is done to it"), Ended[3], 0);
	TestEqual(TEXT("and the last still has its own"), Ended[4], 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmDeathFrostTest, "Cataclysm.DeathSign.RimeLiesOnTheLegsAndNothingStandsRoundTheFeet",
								 EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmDeathFrostTest::RunTest(const FString&)
{
	using namespace CataclysmDeathSignTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	ACataclysmImpCharacter* Enemy = World->SpawnActor<ACataclysmImpCharacter>(FVector(0.0, 0.0, 200.0), FRotator::ZeroRotator);
	if (!TestNotNull(TEXT("set-up: an enemy"), Enemy))
	{
		return false;
	}
	// A BODY WITH A MODEL, because rime lies on nothing else and this pack may be absent.
	Enemy->GetMesh()->SetSkeletalMesh(LoadObject<USkeletalMesh>(nullptr, TEXT("/Engine/EngineMeshes/SkeletalCube.SkeletalCube")));
	FCataclysmDeathSigns::Rime(*Enemy->GetMesh(), 0.28f, 0.0f);
	CataclysmTestWorld::RunClock(World, 1.0f);
	TestTrue(TEXT("rime lies on its body"), Told(*Enemy->GetMesh(), TEXT("RimeTo")) > 0.0f);
	// THE OWNER'S WORDS, 2027-01-01: "stone spurs or something sticking out of them". Needles of hoarfrost stood round the feet of every slowed enemy.
	TestEqual(TEXT("**AND NOTHING STANDS ROUND ITS FEET**"), DrawnModels(World), 0);
	TArray<AActor*> Hangs;
	Enemy->GetAttachedActors(Hangs);
	TestEqual(TEXT("nor hangs on it"), Hangs.Num(), 0);
	FCataclysmDeathSigns::EndRime(*Enemy->GetMesh());
	CataclysmTestWorld::RunClock(World, FCataclysmDeathSigns::RimeGoesSeconds + 0.2f);
	TestFalse(TEXT("ended, the rime is gone"), UCataclysmBodyLayers::Has(*Enemy->GetMesh(), FCataclysmDeathSigns::OnTheBody));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmDeathHookTest, "Cataclysm.DeathSign.AHookPointsAwayFromTheHandThatHauls",
								 EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmDeathHookTest::RunTest(const FString&)
{
	using namespace CataclysmDeathSignTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	AActor* User = World->SpawnActor<AActor>(FVector::ZeroVector, FRotator::ZeroRotator);
	const FVector Body(400.0, 0.0, 100.0);
	const FVector Hand(50.0, 0.0, 120.0);
	for (const bool bRope : {false, true})
	{
		const ACataclysmModelLook* Shown = FCataclysmDeathGraves::HookedOn(*User, Body, Hand, 1.0f, bRope);
		const UInstancedStaticMeshComponent* Line = Shown ? Shown->DrawnWith(FCataclysmDeathSigns::ModelOf(ECataclysmDeathSign::Chain, bRope ? 1 : 0)) : nullptr;
		const UInstancedStaticMeshComponent* Hook = Shown ? Shown->DrawnWith(FCataclysmDeathSigns::ModelOf(ECataclysmDeathSign::Chain, 2)) : nullptr;
		if (!TestNotNull(TEXT("what hauls"), Line) || !TestNotNull(TEXT("and its hook"), Hook))
		{
			return false;
		}
		const FVector Way = (Hand - Body).GetSafeNormal();
		FTransform Stands;
		Hook->GetInstanceTransform(0, Stands, /*bWorldSpace=*/true);
		TestTrue(TEXT("THE HOOK POINTS INTO THE BODY"), Stands.GetUnitAxis(EAxis::X).Equals(-Way, 0.001));
		FTransform Begins;
		Line->GetInstanceTransform(0, Begins, /*bWorldSpace=*/true);
		TestTrue(TEXT("the line runs to the hand"), Begins.GetUnitAxis(EAxis::X).Equals(Way, 0.001));
		TestTrue(TEXT("and begins at the hook's ring"), Begins.GetLocation().Equals(Stands.GetLocation(), 0.1));
	}
	return true;
}

#endif // WITH_AUTOMATION_TESTS
