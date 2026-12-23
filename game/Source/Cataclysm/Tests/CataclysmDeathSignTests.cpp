// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmBodyLayers.h"
#include "AbilitySystem/CataclysmDeathSign.h"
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

#endif // WITH_AUTOMATION_TESTS
