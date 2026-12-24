// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmDeathGraves.h"
#include "Components/DecalComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/World.h"
#include "Misc/ScopeExit.h"
#include "Tests/CataclysmTestWorld.h"

/**
 * Death's graves, 2026-12-23. How they look is judged in pictures. HERE: that what is drawn reaches as far as what is hit, at half, whole and double
 * area, and no farther; and that Pall of Ending's floor goes with its carrier and is gone after it.
 */
namespace CataclysmDeathGravesTest
{
	/** Where every piece of a look stands. */
	TArray<FTransform> PlacesOf(const ACataclysmModelLook& Look)
	{
		TArray<FTransform> All;
		// ONE THAT WAITS FOR ITS TURN IS DRAWN NOW. What it is drawn with belongs to the store and hangs on the look.
		const_cast<ACataclysmModelLook&>(Look).Draw();
		for (const USceneComponent* Hangs : Look.GetRootComponent()->GetAttachChildren())
		{
			const UInstancedStaticMeshComponent* One = Cast<UInstancedStaticMeshComponent>(Hangs);
			if (!One)
			{
				continue;
			}
			for (int32 Index = 0; Index < One->GetInstanceCount(); ++Index)
			{
				One->GetInstanceTransform(Index, All.AddDefaulted_GetRef(), /*bWorldSpace=*/true);
			}
		}
		return All;
	}

	double Farthest(const TArray<FTransform>& Places, const FVector& From)
	{
		double Far = 0.0;
		for (const FTransform& One : Places)
		{
			Far = FMath::Max(Far, FVector::Dist2D(One.GetLocation(), From));
		}
		return Far;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmDeathGravesReachTest, "Cataclysm.DeathGraves.GrassAndCoffinsReachAsFarAsTheBlowAndNoFarther",
								 EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmDeathGravesReachTest::RunTest(const FString&)
{
	using namespace CataclysmDeathGravesTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	AActor* User = World->SpawnActor<AActor>(FVector::ZeroVector, FRotator::ZeroRotator);
	const FVector At(300.0, -200.0, 90.0);
	const FVector Toward = At + FVector(0.0, 500.0, 0.0);
	for (const float Share : {0.5f, 1.0f, 2.0f})
	{
		const float Reach = 400.0f * Share;
		ACataclysmModelLook* Grass = FCataclysmDeathGraves::GrassBefore(*User, At, Toward, Reach, 80.0f, 60.0f, 2.0f);
		if (!TestNotNull(TEXT("the grass"), Grass))
		{
			return false;
		}
		const TArray<FTransform> Tufts = PlacesOf(*Grass);
		const FString Of = FString::Printf(TEXT(" at %.0f cm"), Reach);
		TestTrue(TEXT("never too many tufts") + Of, Tufts.Num() > 5 && Tufts.Num() <= FCataclysmDeathGraves::MostTufts);
		const double Far = Farthest(Tufts, At);
		TestTrue(TEXT("grass stands nearly as far as the blow and not beyond it") + Of, Far <= Reach && Far > Reach * 0.85);
		bool bInside = true;
		for (const FTransform& One : Tufts)
		{
			const FVector Out = (One.GetLocation() - At).GetSafeNormal2D();
			bInside &= FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(FVector::DotProduct(Out, FVector::RightVector), -1.0, 1.0))) <= 80.01;
		}
		TestTrue(TEXT("and only within the blow's angle") + Of, bInside);
		Grass->Destroy();

		const float Pit = 500.0f * Share;
		ACataclysmModelLook* Coffins = FCataclysmDeathGraves::CoffinsRound(*User, At, Pit, 2.0f);
		if (!TestNotNull(TEXT("the coffins"), Coffins))
		{
			return false;
		}
		const TArray<FTransform> Stand = PlacesOf(*Coffins);
		const double Edge = Farthest(Stand, At);
		TestTrue(TEXT("coffins stand in the pit's wall") + Of, Stand.Num() == 8 && Edge < Pit && Edge > Pit * 0.8);
		bool bLean = true;
		for (const FTransform& One : Stand)
		{
			const FVector In = (At - One.GetLocation()).GetSafeNormal2D();
			const FVector Up = One.GetUnitAxis(EAxis::Z);
			bLean &= Up.Z > 0.6 && FVector::DotProduct(Up, In) > -0.001;
		}
		TestTrue(TEXT("AND LEAN OVER IT, none away from it") + Of, bLean);
		Coffins->Destroy();
	}
	TestTrue(TEXT("no chain is drawn to a hand that is in the grave"), FCataclysmDeathGraves::ChainFrom(*User, At, At, 1.0f) == nullptr);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmDeathGravesFloorTest, "Cataclysm.DeathGraves.TheGreyFloorGoesWithItsCarrierAndIsGoneAfterIt",
								 EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmDeathGravesFloorTest::RunTest(const FString&)
{
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	AActor* Carrier = World->SpawnActor<AActor>(FVector::ZeroVector, FRotator::ZeroRotator);
	USceneComponent* Root = NewObject<USceneComponent>(Carrier);
	Carrier->SetRootComponent(Root);
	Root->RegisterComponent();
	for (const float Radius : {500.0f, 1000.0f, 2000.0f})
	{
		TWeakObjectPtr<UDecalComponent> Floor = FCataclysmDeathGraves::GreyFloor(*World, Root, Carrier->GetActorLocation(), Radius);
		if (!TestTrue(TEXT("the floor loses its colour"), Floor.IsValid()))
		{
			return false;
		}
		TestEqual(TEXT("as far as the aura reaches"), Floor->DecalSize.Y / FCataclysmDeathGraves::FloorReach, static_cast<double>(Radius), 0.1);
		const FVector Before = Floor->GetComponentLocation();
		Carrier->SetActorLocationAndRotation(Carrier->GetActorLocation() + FVector(250.0, 0.0, 0.0), FRotator(0.0, 90.0, 0.0));
		TestTrue(TEXT("it goes with whoever carries it"), Floor->GetComponentLocation().Equals(Before + FVector(250.0, 0.0, 0.0), 0.1));
		TestTrue(TEXT("and lies flat as before"), Floor->GetForwardVector().Equals(-FVector::UpVector, 0.001));
		FCataclysmDeathGraves::LetTheFloorBe(*Floor);
		TestTrue(TEXT("let go, it is still there to vanish"), Floor.IsValid());
		CataclysmTestWorld::RunClock(World, 0.6f);
		TestFalse(TEXT("and then it is gone"), Floor.IsValid() && Floor->IsRegistered());
	}
	return true;
}

#endif // WITH_AUTOMATION_TESTS
