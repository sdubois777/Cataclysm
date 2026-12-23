// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmVoidForm.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/World.h"
#include "Misc/ScopeExit.h"
#include "Tests/CataclysmTestWorld.h"

/**
 * The Void's forms, 2026-12-23. How they look is judged in pictures. HERE: that many are drawn as one, that each is told its own numbers,
 * that a form which is not built yet is left out without taking the others with it, and that they go when their time is over.
 */
namespace CataclysmVoidFormTest
{
	FCataclysmVoidFormAsk Ask(ECataclysmVoidForm Form, const FVector& At, const FVector& Toward, float Seconds)
	{
		FCataclysmVoidFormAsk Made;
		Made.Form = Form;
		Made.At = At;
		Made.Toward = Toward;
		Made.Seconds = Seconds;
		return Made;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmVoidFormManyTest, "Cataclysm.VoidForm.ManyAreDrawnTogetherEachWithItsOwnNumbers",
								 EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmVoidFormManyTest::RunTest(const FString&)
{
	using namespace CataclysmVoidFormTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	AActor* User = World->SpawnActor<AActor>(FVector::ZeroVector, FRotator::ZeroRotator);
	TArray<FCataclysmVoidFormAsk> Asks;
	for (int32 Index = 0; Index < 12; ++Index)
	{
		Asks.Add(Ask(ECataclysmVoidForm::Arm, FVector(100.0 * Index, 50.0, 0.0), FVector(100.0 * Index, 500.0, 0.0), 1.0f + 0.1f * Index));
		Asks.Last().LengthCm = 200.0f + Index;
		Asks.Last().SizeCm = 20.0f + Index;
	}
	Asks.Add(Ask(ECataclysmVoidForm::Tear, FVector(0.0, 0.0, 100.0), FVector(0.0, 200.0, 100.0), 0.5f));
	Asks.Add(Ask(ECataclysmVoidForm::Count, FVector::ZeroVector, FVector::ForwardVector, 9.0f));
	const ACataclysmModelLook* Shown = FCataclysmVoidForms::Show(*User, Asks);
	if (!TestNotNull(TEXT("they are shown"), Shown))
	{
		return false;
	}
	TestEqual(TEXT("all twelve arms are in one component"), Shown->CountOf(FCataclysmVoidForms::ModelOf(ECataclysmVoidForm::Arm)), 12);
	TestEqual(TEXT("and the tear is there"), Shown->CountOf(FCataclysmVoidForms::ModelOf(ECataclysmVoidForm::Tear)), 1);
	TestEqual(TEXT("A FORM THAT IS NONE is left out and does not make them stay longer"), Shown->GetLifeSpan(), 2.2f, 0.02f);
	const UInstancedStaticMeshComponent* Arms = Shown->DrawnWith(FCataclysmVoidForms::ModelOf(ECataclysmVoidForm::Arm));
	const UInstancedStaticMeshComponent* Tear = Shown->DrawnWith(FCataclysmVoidForms::ModelOf(ECataclysmVoidForm::Tear));
	TestTrue(TEXT("arms that stand on the floor cast a shadow and a tear in the air casts none"), Arms && Arms->CastShadow && Tear && !Tear->CastShadow);
	const FCataclysmVoidFormAsk AtAFoot[] = {Asks[0]};
	const ACataclysmModelLook* OnABody = FCataclysmVoidForms::Show(*User, AtAFoot, {Shown->GetRootComponent()});
	const UInstancedStaticMeshComponent* Low = OnABody ? OnABody->DrawnWith(FCataclysmVoidForms::ModelOf(ECataclysmVoidForm::Arm)) : nullptr;
	TestTrue(TEXT("nor does an arm on somebody's body"), Low && !Low->CastShadow);
	for (int32 Index = 0; Arms && Index < 12; ++Index)
	{
		const float* Told = &Arms->PerInstanceSMCustomData[Index * ACataclysmModelLook::NumbersEach];
		TestEqual(TEXT("each lasts as long as it was asked for"), Told[1], 1.0f + 0.1f * Index, 0.001f);
		TestEqual(TEXT("each is as long"), Told[3], 200.0f + Index, 0.001f);
		TestEqual(TEXT("and as thick"), Told[4], 20.0f + Index, 0.001f);
		FTransform Stands;
		Arms->GetInstanceTransform(Index, Stands, /*bWorldSpace=*/true);
		TestTrue(TEXT("each stands where it was asked for"), Stands.GetLocation().Equals(FVector(100.0 * Index, 50.0, 0.0), 0.5));
		TestTrue(TEXT("and bends toward what it was given"), Stands.GetUnitAxis(EAxis::X).Equals(FVector::RightVector, 0.01));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmVoidFormStaysTest, "Cataclysm.VoidForm.OneWithoutATimeStaysUntilItIsClosed",
								 EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmVoidFormStaysTest::RunTest(const FString&)
{
	using namespace CataclysmVoidFormTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	AActor* User = World->SpawnActor<AActor>(FVector::ZeroVector, FRotator::ZeroRotator);
	const FCataclysmVoidFormAsk Asks[] = {Ask(ECataclysmVoidForm::Arm, FVector::ZeroVector, FVector(300.0, 0.0, 0.0), 0.0f),
										  Ask(ECataclysmVoidForm::Tear, FVector(0.0, 0.0, 100.0), FVector(0.0, 200.0, 100.0), 0.5f)};
	ACataclysmModelLook* Shown = FCataclysmVoidForms::Show(*User, Asks);
	if (!TestNotNull(TEXT("they are shown"), Shown))
	{
		return false;
	}
	TestEqual(TEXT("NOTHING ENDS IT, though the other's time is over"), Shown->GetLifeSpan(), 0.0f);
	// THE OPEN SIDE OF A TEAR, its own Y, is turned to a camera that looks steeply down.
	FTransform Slit;
	Shown->DrawnWith(FCataclysmVoidForms::ModelOf(ECataclysmVoidForm::Tear))->GetInstanceTransform(0, Slit, /*bWorldSpace=*/true);
	TestTrue(TEXT("a tear runs along its line"), FMath::Abs(Slit.GetUnitAxis(EAxis::X).Y) > 0.99);
	TestTrue(TEXT("and looks up at the camera"), Slit.GetUnitAxis(EAxis::Y).Z > 0.7);
	Shown->Close();
	TestTrue(TEXT("closed"), Shown->IsEnding());
	TestEqual(TEXT("it is gone when its last part has played"), Shown->GetLifeSpan(), FCataclysmModelHold().ClosingSeconds, 0.001f);
	return true;
}

#endif // WITH_AUTOMATION_TESTS
