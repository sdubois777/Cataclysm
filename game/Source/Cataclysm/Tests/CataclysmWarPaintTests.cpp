// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmBodyLayers.h"
#include "AbilitySystem/CataclysmWarPaint.h"
#include "AbilitySystemGlobals.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/ScopeExit.h"
#include "Player/CataclysmPlayerState.h"
#include "Tests/CataclysmTestWorld.h"

/** What War lays over a body or a shield, 2026-12-23. How it looks is judged in pictures. HERE: where it lies, how much of it, and when it goes. */
namespace CataclysmWarPaintTest
{
	ACataclysmPlayerCharacter* Player(UWorld& World)
	{
		ACataclysmPlayerState* State = World.SpawnActor<ACataclysmPlayerState>();
		ACataclysmPlayerCharacter* Made = World.SpawnActor<ACataclysmPlayerCharacter>(FVector::ZeroVector, FRotator::ZeroRotator);
		if (State && Made)
		{
			Made->SetPlayerState(State);
			Made->OnRep_PlayerState();
		}
		return Made;
	}

	float Number(const UMeshComponent& Over, const TCHAR* Name)
	{
		UMaterialInstanceDynamic* Paint = Cast<UMaterialInstanceDynamic>(Over.GetOverlayMaterial());
		return Paint ? Paint->K2_GetScalarParameterValue(FName(Name)) : -1.0f;
	}
}

#define CATACLYSM_WAR_PAINT_TEST(TestClass, TestName) \
	IMPLEMENT_SIMPLE_AUTOMATION_TEST(TestClass, TestName, EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter) \
	bool TestClass::RunTest(const FString&)

CATACLYSM_WAR_PAINT_TEST(FCataclysmWarPaintStripeTest, "Cataclysm.WarPaint.TheStripeLiesAcrossTheChestAndGoesAtTheLaterEnd")
{
	using namespace CataclysmWarPaintTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	ACataclysmPlayerCharacter* Body = Player(*World);
	USkeletalMeshComponent* Mesh = Body ? Body->GetMesh() : nullptr;
	if (!TestNotNull(TEXT("the player has a body"), Mesh) || !TestNotNull(TEXT("with a model"), Mesh->GetSkeletalMeshAsset()))
	{
		return false;
	}
	const TOptional<FCataclysmWarPaint::FStripe> Its = FCataclysmWarPaint::StripeFor(Mesh->GetSkeletalMeshAsset()->GetRefSkeleton());
	if (!TestTrue(TEXT("a body with shoulders has a place for it"), Its.IsSet()))
	{
		return false;
	}
	TestTrue(TEXT("above the hips and under the shoulders"), Its->Middle > 105.0f && Its->Middle < 145.0f);
	TestTrue(TEXT("as wide as the shoulders"), Its->Half > 12.0f && Its->Half < 24.0f);

	TestFalse(TEXT("for no time there is none"), FCataclysmWarPaint::Stripe(*Body, 0.0f));
	if (!TestTrue(TEXT("it is put on"), FCataclysmWarPaint::Stripe(*Body, 2.0f)))
	{
		return false;
	}
	TestEqual(TEXT("where it was measured"), Number(*Mesh, TEXT("Middle")), Its->Middle);
	const float Ends = Number(*Mesh, TEXT("Ends"));
	FCataclysmWarPaint::Stripe(*Body, 0.5f);
	TestEqual(TEXT("A SHORTER ONE DOES NOT CUT IT SHORT"), Number(*Mesh, TEXT("Ends")), Ends);
	CataclysmTestWorld::RunClock(World, 1.8f);
	TestTrue(TEXT("it is there until its end"), UCataclysmBodyLayers::Has(*Mesh, TEXT("War stripe")));
	CataclysmTestWorld::RunClock(World, 1.0f);
	TestFalse(TEXT("and is taken off once it has crumbled"), UCataclysmBodyLayers::Has(*Mesh, TEXT("War stripe")));
	return true;
}

CATACLYSM_WAR_PAINT_TEST(FCataclysmWarPaintDentsTest, "Cataclysm.WarPaint.EachBlockedBlowDentsTheShieldUntilTheStoreIsSpent")
{
	using namespace CataclysmWarPaintTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	ACataclysmPlayerCharacter* Body = Player(*World);
	UCataclysmAbilitySystemComponent* Store = Body
		? Cast<UCataclysmAbilitySystemComponent>(UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Body)) : nullptr;
	UStaticMesh* Something = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
	UStaticMeshComponent* Hand = nullptr;
	for (UStaticMeshComponent* One : TInlineComponentArray<UStaticMeshComponent*>(Body))
	{
		Hand = One->GetName() == TEXT("LeftHandWeapon") ? One : Hand;
	}
	if (!TestNotNull(TEXT("a store"), Store) || !TestNotNull(TEXT("a left hand"), Hand) || !TestNotNull(TEXT("a model"), Something))
	{
		return false;
	}
	Hand->SetStaticMesh(nullptr);
	TestEqual(TEXT("without a shield there is nothing to dent"), FCataclysmWarPaint::Dent(*Body), 0);
	Hand->SetStaticMesh(Something);
	Hand->SetVisibility(true);
	Store->StoreBlockedDamageForNextAttack(10.0f, 100.0f);
	for (int32 Blow = 1; Blow <= FCataclysmWarPaint::MostDents + 2; ++Blow)
	{
		TestEqual(*FString::Printf(TEXT("after blow %d"), Blow), FCataclysmWarPaint::Dent(*Body), FMath::Min(Blow, FCataclysmWarPaint::MostDents));
	}
	TestEqual(TEXT("and the shield shows as many"), Number(*Hand, TEXT("Dents")), static_cast<float>(FCataclysmWarPaint::MostDents));
	CataclysmTestWorld::RunClock(World, 1.0f);
	TestTrue(TEXT("they stay while the store holds something"), UCataclysmBodyLayers::Has(*Hand, TEXT("War dents")));
	Hand->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere.Sphere")));
	CataclysmTestWorld::RunClock(World, 0.6f);
	TestFalse(TEXT("ANOTHER THING IN THAT HAND HAS NONE"), UCataclysmBodyLayers::Has(*Hand, TEXT("War dents")));
	Hand->SetStaticMesh(Something);
	TestEqual(TEXT("and it begins with one again"), FCataclysmWarPaint::Dent(*Body), 1);
	Store->SpendStoredAbsorbedDamage(10.0f);
	TestEqual(TEXT("control: the store is empty"), Store->BlockedDamageForNextAttackStored(), 0.0f);
	CataclysmTestWorld::RunClock(World, 0.6f);
	TestFalse(TEXT("when the store is spent the shield is whole"), UCataclysmBodyLayers::Has(*Hand, TEXT("War dents")));
	return true;
}

#undef CATACLYSM_WAR_PAINT_TEST

#endif
