// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "Character/CataclysmEnemyController.h"
#include "Character/CataclysmPallbearerCharacter.h"
#include "Character/CataclysmVoidBodies.h"
#include "Components/StaticMeshComponent.h"
#include "Dungeon/CataclysmFloorPopulation.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Tests/CataclysmSixCreaturesFixture.h"

/** Death's heavy fighter, in the Void Nexus's round room, 18 m to its wall. 2026-12-24. */
namespace CataclysmPallbearerTest
{
	using FPallbearer = ACataclysmPallbearerCharacter;
	using CataclysmVoidNexusTest::FNexusFight;
	using CataclysmVoidNexusTest::LostTo;
	using CataclysmSixCreaturesTest::StandOne;
	using CataclysmSixCreaturesTest::Takes;
	using CataclysmSixCreaturesTest::WhatFloorsHold;
}

#define CATACLYSM_PALLBEARER_TEST(TestClass, TestName) \
	IMPLEMENT_SIMPLE_AUTOMATION_TEST(TestClass, TestName, \
		EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter) \
	bool TestClass::RunTest(const FString& Parameters)

CATACLYSM_PALLBEARER_TEST(FCataclysmPallbearerCoffinTest, "Cataclysm.Pallbearer.WhileHeCarriesTheCoffinHeTakesHalfAndWhileItLiesAllOfABlow")
{
	using namespace CataclysmPallbearerTest;
	FNexusFight Fight(*this);
	FPallbearer* One = StandOne<FPallbearer>(*this, Fight, 0.0, 0.0, /*bWithItsBrain=*/false);
	if (!One)
	{
		return false;
	}
	Fight.PutThePlayer(0.0, 350.0);
	TestTrue(TEXT("set-up: he carries it"), One->CarriesHisCoffin());
	const float Carrying = Takes(Fight, One);
	One->BeginEnemyAbilityWindUp(FPallbearer::CoffinAbility, Fight.Player);
	TestEqual(TEXT("**its lane is marked, though it is under two metres wide**"), One->OwnMarkers.Num(), 1);
	TestTrue(TEXT("4 m long"), FMath::IsNearlyEqual(FVector::Dist2D(One->LaneFrom, One->LaneTo), 400.0, 1.0));
	Fight.Pass(One, 1.0f);
	TestTrue(TEXT("**in the warning he still takes half**"), FMath::IsNearlyEqual(Takes(Fight, One), Carrying, Carrying * 0.01f));

	const float Lost = LostTo(Fight, [&] { One->UseEnemyAbility(FPallbearer::CoffinAbility, Fight.Player, One->LaneTo); });
	TestTrue(TEXT("**who stands in the lane is struck**"), Lost > 1.0f);
	TestEqual(TEXT("once"), One->LastBlowCaught, 1);
	// WHAT IT THROWS UP: stones at three places a side, splinters and earth on each side, and two cracks along the lane.
	int32 OnASide[2] = {0, 0};
	int32 Cracks = 0;
	const FVector Along = (One->LaneTo - One->LaneFrom).GetSafeNormal2D();
	for (const FPallbearer::FThrownUp& Each : One->ThrownUpByItsBlow)
	{
		const double Beside = FVector::CrossProduct(Along, Each.At - One->LaneFrom).Z;
		const double Far = FVector::DotProduct(Along, Each.At - One->LaneFrom);
		TestTrue(TEXT("**all of it along the lane**"), Far > 0.0 && Far < FPallbearer::CoffinLaneCm && FMath::Abs(Beside) <= FPallbearer::CoffinHalfWidthCm + 1.0);
		if (FMath::Abs(Beside) < 1.0)
		{
			++Cracks;
		}
		else
		{
			++OnASide[Beside > 0.0 ? 1 : 0];
		}
	}
	TestTrue(TEXT("**as much along the one long side of the coffin as along the other**"),
			 OnASide[0] == FPallbearer::PlacesASide + 2 && OnASide[1] == OnASide[0]);
	TestEqual(TEXT("**and the floor is cracked under it**"), Cracks, 2);
	TestEqual(TEXT("the lane is gone"), One->OwnMarkers.Num(), 0);
	TestTrue(TEXT("**while it lies he begins nothing else**"), One->IsChannellingItsOwnAttack());
	const float Lying = Takes(Fight, One);
	TestTrue(FString::Printf(TEXT("**and takes twice what he took: %.1f against %.1f**"), Lying, Carrying),
			 FMath::IsNearlyEqual(Lying / Carrying, 2.0f, 0.02f));
	Fight.Pass(One, 2.7f);
	TestTrue(TEXT("**he takes all of it until he has lifted it**"), FMath::IsNearlyEqual(Takes(Fight, One), Lying, Lying * 0.01f));
	Fight.Pass(One, 0.3f);
	TestTrue(TEXT("**2.9 seconds after its blow it is on his back again**"), One->CarriesHisCoffin());
	TestTrue(TEXT("and he takes half"), FMath::IsNearlyEqual(Takes(Fight, One), Carrying, Carrying * 0.01f));

	const FCataclysmEnemyAbility Blow = One->EnemyAbilities()[FPallbearer::CoffinAbility];
	TestTrue(TEXT("**his brain turns him first, and one who may not move himself may still strike**"),
			 ACataclysmEnemyController::AbilityNeedsFacing(Blow) && Blow.Shape != ECataclysmSkillShape::Movement);

	// ONE WHO STEPS OUT OF IT: 0.7 m to the edge, the body's own half metre, and a step more.
	One->BeginEnemyAbilityWindUp(FPallbearer::CoffinAbility, Fight.Player);
	Fight.PutThePlayer(45.0, 250.0);
	TestEqual(TEXT("**who has left the lane is not struck**"),
			  LostTo(Fight, [&] { One->UseEnemyAbility(FPallbearer::CoffinAbility, Fight.Player, One->LaneTo); }), 0.0f);
	TestEqual(TEXT("CONTROL: the coffin did fall"), One->LastBlowCaught, 0);

	// AND STRAIGHT BACK, past its end.
	Fight.PutThePlayer(0.0, 350.0);
	One->BeginEnemyAbilityWindUp(FPallbearer::CoffinAbility, Fight.Player);
	Fight.PutThePlayer(0.0, 440.0);
	TestEqual(TEXT("**nor who has left it by its end**"),
			  LostTo(Fight, [&] { One->UseEnemyAbility(FPallbearer::CoffinAbility, Fight.Player, One->LaneTo); }), 0.0f);
	return true;
}

CATACLYSM_PALLBEARER_TEST(FCataclysmPallbearerRoomTest, "Cataclysm.Pallbearer.UnderAnythingLowerThanFourAndAHalfMetresHeUsesHisFist")
{
	using namespace CataclysmPallbearerTest;
	FNexusFight Fight(*this);
	FPallbearer* One = StandOne<FPallbearer>(*this, Fight, 0.0, 0.0, /*bWithItsBrain=*/false);
	UStaticMesh* const Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
	if (!One || !TestNotNull(TEXT("set-up: a block"), Cube))
	{
		return false;
	}
	TestTrue(TEXT("**in the open there is room**"), One->HasRoomForTheCoffin());
	TestEqual(TEXT("and he may strike with the coffin from the beginning"), One->EnemyAbilities()[FPallbearer::CoffinAbility].Phase, 1);
	AStaticMeshActor* Over = Fight.Room.World->SpawnActor<AStaticMeshActor>();
	Over->SetMobility(EComponentMobility::Movable);
	Over->GetStaticMeshComponent()->SetStaticMesh(Cube);
	Over->SetActorScale3D(FVector(6.0, 6.0, 0.2));
	const FVector Feet = One->GetActorLocation() - FVector(0.0, 0.0, One->GetSimpleCollisionHalfHeight());
	Over->SetActorLocation(Feet + FVector(0.0, 0.0, 480.0));
	TestTrue(TEXT("**4.7 m of free height are enough**"), One->HasRoomForTheCoffin());
	Over->SetActorLocation(Feet + FVector(0.0, 0.0, 420.0));
	TestFalse(TEXT("**4.1 m are not**"), One->HasRoomForTheCoffin());
	TestEqual(TEXT("**so it is never its turn, and his fist goes on**"), One->EnemyAbilities()[FPallbearer::CoffinAbility].Phase,
			  FPallbearer::PhaseNeverReached);
	Fight.PutThePlayer(0.0, 350.0);
	One->BeginEnemyAbilityWindUp(FPallbearer::CoffinAbility, Fight.Player);
	TestEqual(TEXT("one that has begun goes on"), One->EnemyAbilities()[FPallbearer::CoffinAbility].Phase, 1);
	return true;
}

CATACLYSM_PALLBEARER_TEST(FCataclysmPallbearerSwitchTest, "Cataclysm.Pallbearer.DeathsFloorsHoldHimInTheBrutesPlaceWhileHisSwitchIsOn")
{
	using namespace CataclysmPallbearerTest;
	using ECreature = ECataclysmDungeonCreature;
	TestTrue(TEXT("**he has his body and is placed**"), FCataclysmFloorPopulator::bThePallbearerIsPlaced);
	TMap<ECreature, int32> Now;
	{
		const TGuardValue<bool> Placed(FCataclysmFloorPopulator::bThePallbearerIsPlaced, false);
		Now = WhatFloorsHold(ECataclysmType::Death);
	}
	TestFalse(TEXT("**switched off there is no Pallbearer**"), Now.Contains(ECreature::Pallbearer));
	TestTrue(TEXT("CONTROL: the floors hold Brutes"), Now.Contains(ECreature::Brute));
	{
		TMap<ECreature, int32> Held = WhatFloorsHold(ECataclysmType::Death);
		TestTrue(TEXT("**they take the Brutes' place**"), Held.Contains(ECreature::Pallbearer) && !Held.Contains(ECreature::Brute));
		int32 Many = 0;
		Held.RemoveAndCopyValue(ECreature::Pallbearer, Many);
		Held.Add(ECreature::Brute, Many);
		TestTrue(TEXT("as many as there were, and nobody else's"), Held.OrderIndependentCompareEqual(Now));
	}
	TestTrue(TEXT("he has his class"),
			 ACataclysmDungeonGameMode::ClassFor(ECreature::Pallbearer) == ACataclysmPallbearerCharacter::StaticClass());
	TestNotNull(TEXT("and his blow a clip"), FCataclysmVoidBodies::Pallbearer().ClipOf(TEXT("Coffin Blow")));
	return true;
}

#undef CATACLYSM_PALLBEARER_TEST

#endif // WITH_AUTOMATION_TESTS
