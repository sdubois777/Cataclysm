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

/**
 * Death's signs, 2026-12-23. How they look is judged in pictures. HERE: that bones run level from one place to the other, that linen lies
 * along the arm, and that rime and rot share one layer, which goes when neither is there any more.
 */
namespace CataclysmDeathSignTest
{
	float Told(USkeletalMeshComponent& Body, const TCHAR* Name)
	{
		UMaterialInstanceDynamic* Layer = Cast<UMaterialInstanceDynamic>(Body.GetOverlayMaterial());
		return Layer ? Layer->K2_GetScalarParameterValue(FName(Name)) : -1.0f;
	}

	/** The world's clock, and what this one does each frame: a test world moves no actor by itself. */
	void Wear(UWorld* World, ACataclysmDeathWorn& Worn, float Seconds)
	{
		for (float Left = Seconds; Left > 0.0f; Left -= 0.05f)
		{
			CataclysmTestWorld::RunClock(World, 0.05f);
			Worn.Tick(0.05f);
		}
	}

	bool Seen(const UInstancedStaticMeshComponent& Drawn, int32 Which)
	{
		FTransform Stands;
		return Drawn.GetInstanceTransform(Which, Stands, /*bWorldSpace=*/true) && Stands.GetScale3D().X > 0.5;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmDeathSignModelsTest, "Cataclysm.DeathSign.BonesRunLevelAndLinenLiesAlongTheArm",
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
	FCataclysmDeathSignAsk Linen;
	Linen.Sign = ECataclysmDeathSign::Linen;
	Linen.At = FVector(0.0, 0.0, 120.0);
	Linen.Toward = FVector(0.0, 0.0, 95.0);
	Linen.Seconds = 1.0f;
	FCataclysmDeathSignAsk None;
	None.Sign = ECataclysmDeathSign::Count;
	None.Seconds = 9.0f;
	const ACataclysmModelLook* Shown = FCataclysmDeathSigns::Show(*User, {Bones, Linen, None});
	if (!TestNotNull(TEXT("they are shown"), Shown))
	{
		return false;
	}
	TestEqual(TEXT("A SIGN THAT IS NONE is left out and does not make them stay longer"), Shown->GetLifeSpan(), 1.6f, 0.02f);
	const UInstancedStaticMeshComponent* Its = Shown->DrawnWith(FCataclysmDeathSigns::ModelOf(ECataclysmDeathSign::Bones));
	const UInstancedStaticMeshComponent* Strips = Shown->DrawnWith(FCataclysmDeathSigns::ModelOf(ECataclysmDeathSign::Linen));
	if (!TestNotNull(TEXT("the bones"), Its) || !TestNotNull(TEXT("and the linen"), Strips))
	{
		return false;
	}
	TestEqual(TEXT("bones are as long as their way over the floor"), Its->PerInstanceSMCustomData[3], 300.0f, 0.01f);
	TestEqual(TEXT("and their point stands as high as it was asked for"), Its->PerInstanceSMCustomData[5], 80.0f, 0.01f);
	TestTrue(TEXT("high bones cast a shadow, linen does not"), Its->CastShadow && !Strips->CastShadow);
	FTransform Stands;
	Its->GetInstanceTransform(0, Stands, /*bWorldSpace=*/true);
	TestTrue(TEXT("LEVEL, though the other place is two meters higher"), Stands.GetUnitAxis(EAxis::X).Equals(FVector::RightVector, 0.001));
	Strips->GetInstanceTransform(0, Stands, /*bWorldSpace=*/true);
	TestTrue(TEXT("linen lies along an arm that hangs down"), Stands.GetUnitAxis(EAxis::X).Equals(-FVector::UpVector, 0.001));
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

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmDeathWornTest, "Cataclysm.DeathSign.LinenOnTwelveEnemiesIsOneThingThatGoesWithEachOfThem",
								 EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmDeathWornTest::RunTest(const FString&)
{
	using namespace CataclysmDeathSignTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	TArray<ACataclysmImpCharacter*> Enemies;
	for (int32 Index = 0; Index < 12; ++Index)
	{
		Enemies.Add(World->SpawnActor<ACataclysmImpCharacter>(FVector(300.0 * Index, 0.0, 200.0), FRotator::ZeroRotator));
		if (!TestNotNull(TEXT("set-up: an enemy"), Enemies.Last()))
		{
			return false;
		}
	}
	TestNull(TEXT("nothing is there before anybody wears any"), ACataclysmDeathWorn::Find(World));
	ACataclysmDeathWorn* Worn = ACataclysmDeathWorn::In(World);
	if (!TestNotNull(TEXT("the one of this world"), Worn))
	{
		return false;
	}
	TestTrue(TEXT("there is only the one"), ACataclysmDeathWorn::In(World) == Worn);
	for (ACataclysmImpCharacter* Enemy : Enemies)
	{
		Worn->PutLinenOn(*Enemy, 1.0f);
		Worn->PutLinenOn(*Enemy, 0.5f);
	}
	if (!TestNotNull(TEXT("linen is drawn"), Worn->Linen()))
	{
		return false;
	}
	TestEqual(TEXT("TWO STRIPS FOR EACH and not four, though it was put on twice"), Worn->Linen()->GetInstanceCount(), 24);
	Enemies[3]->SetActorLocation(FVector(0.0, 900.0, 200.0));
	Enemies[4]->SetActorHiddenInGame(true);
	Wear(World, *Worn, 0.1f);
	FTransform Stands;
	Worn->Linen()->GetInstanceTransform(6, Stands, /*bWorldSpace=*/true);
	TestTrue(TEXT("a strip goes along with its wearer"), FVector::Dist2D(Stands.GetLocation(), Enemies[3]->GetActorLocation()) < 120.0);
	TestFalse(TEXT("ONE HIDDEN FROM THE PLAYER is not given away by its linen"), Seen(*Worn->Linen(), 8));
	TestTrue(TEXT("the others are seen"), Seen(*Worn->Linen(), 6) && Seen(*Worn->Linen(), 0));

	// DEATH, AND THE ACTOR GONE.
	UAbilitySystemComponent* System = Enemies[0]->GetAbilitySystemComponent();
	if (!TestNotNull(TEXT("set-up: one that can die"), System))
	{
		return false;
	}
	System->AddLooseGameplayTag(UCataclysmSkillEffects::DeadTag());
	const FVector LiesAt = Enemies[1]->GetActorLocation();
	Enemies[1]->Destroy();
	Wear(World, *Worn, 0.05f);
	TestFalse(TEXT("one that has died no longer counts as wearing any"), Worn->WearsLinen(*Enemies[0]));
	TestTrue(TEXT("and its strips are still seen as they fall"), Seen(*Worn->Linen(), 0));
	TestEqual(TEXT("twenty strips are still carried"), Worn->Moving(), 20);
	Worn->Linen()->GetInstanceTransform(2, Stands, /*bWorldSpace=*/true);
	TestTrue(TEXT("those of the destroyed one fall where it stood"), FVector::Dist2D(Stands.GetLocation(), LiesAt) < 120.0);
	Wear(World, *Worn, 0.6f);
	TestFalse(TEXT("then they are gone"), Seen(*Worn->Linen(), 0) || Seen(*Worn->Linen(), 2));
	Wear(World, *Worn, 0.8f);
	TestEqual(TEXT("THE LONGER OF THE TWO TIMES counted, and it is over for all"), Worn->Moving(), 0);
	TestFalse(TEXT("nothing moves while nobody wears any"), Worn->IsActorTickEnabled());

	// AGAIN, without end but only while weakened.
	UAbilitySystemComponent* Third = Enemies[2]->GetAbilitySystemComponent();
	Third->AddLooseGameplayTag(UCataclysmDebuffs::WeakenTag());
	Worn->PutLinenOn(*Enemies[2]);
	Wear(World, *Worn, 3.0f);
	TestTrue(TEXT("it hangs there for as long as the enemy is weakened"), Worn->WearsLinen(*Enemies[2]));
	TestEqual(TEXT("in strips that were used before"), Worn->Linen()->GetInstanceCount(), 24);
	Third->RemoveLooseGameplayTag(UCataclysmDebuffs::WeakenTag());
	Wear(World, *Worn, 0.3f);
	TestFalse(TEXT("AND NOT LONGER"), Worn->WearsLinen(*Enemies[2]));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmDeathFrostTest, "Cataclysm.DeathSign.HoarfrostLiesUnderTheFeetForAsLongAsTheRimeClimbs",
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
	ACataclysmDeathWorn* Worn = ACataclysmDeathWorn::Find(World);
	if (!TestTrue(TEXT("rime brings hoarfrost with it"), Worn && Worn->HasFrost(*Enemy) && Worn->Frost()))
	{
		return false;
	}
	Enemy->SetActorLocation(FVector(700.0, 0.0, 200.0));
	Wear(World, *Worn, 0.1f);
	FTransform Stands;
	Worn->Frost()->GetInstanceTransform(0, Stands, /*bWorldSpace=*/true);
	TestEqual(TEXT("UNDER THE FEET, and it goes along"), Stands.GetLocation(), Enemy->GetActorLocation() - FVector(0.0, 0.0, Enemy->GetSimpleCollisionHalfHeight()), 0.5f);
	FCataclysmDeathSigns::EndRime(*Enemy->GetMesh());
	TestFalse(TEXT("ended with the rime"), Worn->HasFrost(*Enemy));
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
