// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmModelLook.h"
#include "AbilitySystem/CataclysmVoidForm.h"
#include "AbilitySystem/CataclysmVoidLooks.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/World.h"
#include "Misc/ScopeExit.h"
#include "Tests/CataclysmTestWorld.h"

/** WHAT THE VOID'S STAFF SHOWS BESIDE SHARD RAIN, 2026-12-30: what is asked for is as large as what is struck, and is there as long as the blow takes. */
namespace CataclysmVoidStaffLookTest
{
	using EMoment = ECataclysmVisualMoment;
	using EForm = ECataclysmVoidForm;

	struct FStaffScene
	{
		FStaffScene()
		{
			World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
			User = World ? World->SpawnActor<AActor>(FVector::ZeroVector, FRotator::ZeroRotator) : nullptr;
		}
		~FStaffScene()
		{
			if (World)
			{
				World->DestroyWorld(false);
			}
		}

		/** All that this skill's row asks for at this moment. */
		TArray<FCataclysmVoidFormAsk> Asks(const TCHAR* Skill, EMoment Moment, const FCataclysmVisualPlace& Place) const
		{
			TArray<FCataclysmVoidFormAsk> All;
			const FCataclysmVoidLook* const Row = FCataclysmVoidLooks::Rows().FindByPredicate(
				[&](const FCataclysmVoidLook& One) { return FName(One.SkillRow) == FName(Skill) && One.Moment == Moment; });
			TArray<FCataclysmVoidPart> Parts;
			if (Row && User)
			{
				Row->Compose({*User, *World, Place}, Parts);
			}
			for (const FCataclysmVoidPart& Part : Parts)
			{
				All.Append(Part.Asks);
			}
			return All;
		}

		UWorld* World = nullptr;
		AActor* User = nullptr;
	};

	FCataclysmVisualPlace Circle(float RadiusCm, float Seconds)
	{
		FCataclysmVisualPlace Place;
		Place.At = FVector(800.0, 0.0, 0.0);
		Place.Toward = Place.At + FVector(100.0, 0.0, 0.0);
		Place.RadiusCm = RadiusCm;
		Place.Seconds = Seconds;
		return Place;
	}
}

#define CATACLYSM_VOID_STAFF_TEST(TestClass, TestName) \
	IMPLEMENT_SIMPLE_AUTOMATION_TEST(TestClass, TestName, EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter) \
	bool TestClass::RunTest(const FString&)

CATACLYSM_VOID_STAFF_TEST(FCataclysmVoidStaffSizesTest, "Cataclysm.VoidStaffLook.WhatShutsIsAsWideAsTheBlowAndIsShutAsItFalls")
{
	using namespace CataclysmVoidStaffLookTest;
	const FStaffScene Scene;
	for (const float Radius : {250.0f, 500.0f})
	{
		const TArray<FCataclysmVoidFormAsk> Ball = Scene.Asks(TEXT("Void_Staff_Heavy"), EMoment::Readies, Circle(Radius, 0.7f));
		if (TestEqual(TEXT("Crush is a ball and its ring of bent light"), Ball.Num(), 2))
		{
			TestEqual(TEXT("AS WIDE AS IT STRIKES"), Ball[0].SizeCm, Radius * 2.0f, 0.1f);
			TestTrue(TEXT("it shrinks to a fist"), Ball[0].bShrinks && Ball[0].LengthCm > 15.0f && Ball[0].LengthCm < 40.0f);
			TestEqual(TEXT("until the blow falls"), Ball[0].Seconds, 0.7f, 0.001f);
			TestTrue(TEXT("and whoever is in it is seen"), Ball[0].SeeThrough > 0.5f);
		}
		const TArray<FCataclysmVoidFormAsk> Walls = Scene.Asks(TEXT("Void_Staff_Ultimate"), EMoment::Readies, Circle(Radius * 4.0f, 0.6f));
		if (TestEqual(TEXT("No Way Out is one sack"), Walls.Num(), 1))
		{
			TestEqual(TEXT("AS WIDE AS IT STRIKES"), Walls[0].SizeCm, Radius * 8.0f, 0.1f);
			TestEqual(TEXT("that rises until the blow falls"), Walls[0].SackHalf, 0);
			TestEqual(TEXT("in that time"), Walls[0].Seconds, 0.6f, 0.001f);
		}
		const TArray<FCataclysmVoidFormAsk> Well = Scene.Asks(TEXT("Void_Staff_Support"), EMoment::LeftBehind, Circle(Radius * 2.0f, 0.0f));
		if (TestEqual(TEXT("Gravity Well is a hole and stones"), Well.Num(), 2))
		{
			TestEqual(TEXT("THE STONES BEGIN AT ITS EDGE"), Well[1].LengthCm, Radius * 2.0f, 0.1f);
			TestEqual(TEXT("and fall into that hole"), Well[1].SizeCm, Well[0].SizeCm, 0.1f);
			TestTrue(TEXT("both stay until the ground ends"), Well[0].Seconds == 0.0f && Well[1].Seconds == 0.0f);
		}
	}
	return true;
}

CATACLYSM_VOID_STAFF_TEST(FCataclysmVoidStaffDeviceTest, "Cataclysm.VoidStaffLook.ATrapThatWindsUpForNothingShowsTheWholeOfItAsTheBlowFalls")
{
	using namespace CataclysmVoidStaffLookTest;
	const FStaffScene Scene;
	FCataclysmVisualPlace Place = Circle(250.0f, 0.0f);
	TestEqual(TEXT("CONTROL: after a wind-up Crush's ball is gone as the blow falls"), Scene.Asks(TEXT("Void_Staff_Heavy"), EMoment::Arrive, Place).Num(), 0);
	const TArray<FCataclysmVoidFormAsk> Closes = Scene.Asks(TEXT("Void_Staff_Ultimate"), EMoment::Arrive, Place);
	TestTrue(TEXT("CONTROL: and the sack only closes"), Closes.Num() == 1 && Closes[0].SackHalf == 1);
	Place.bFromADevice = true;
	const TArray<FCataclysmVoidFormAsk> Ball = Scene.Asks(TEXT("Void_Staff_Heavy"), EMoment::Arrive, Place);
	TestTrue(TEXT("FROM A TRAP the ball is there"), Ball.Num() == 2 && Ball[0].SizeCm == 500.0f && Ball[0].Seconds > 0.0f);
	const TArray<FCataclysmVoidFormAsk> Whole = Scene.Asks(TEXT("Void_Staff_Ultimate"), EMoment::Arrive, Place);
	TestTrue(TEXT("and the sack rises and closes"), Whole.Num() == 1 && Whole[0].SackHalf == 2);
	return true;
}

CATACLYSM_VOID_STAFF_TEST(FCataclysmVoidStaffFormsTest, "Cataclysm.VoidStaffLook.EachFormIsToldWhatItsMaterialReads")
{
	using namespace CataclysmVoidStaffLookTest;
	const FStaffScene Scene;
	TArray<FCataclysmVoidFormAsk> Asks;
	for (const EForm Form : {EForm::Ball, EForm::Lens, EForm::Stones, EForm::Sack, EForm::Fold})
	{
		FCataclysmVoidFormAsk& One = Asks.AddDefaulted_GetRef();
		One.Form = Form;
		One.At = FVector(0.0, 100.0, 0.0);
		One.Toward = FVector(0.0, 900.0, 60.0);
		One.LengthCm = 111.0f;
		One.SizeCm = 222.0f;
		One.Seconds = 1.0f;
		One.bShrinks = true;
		One.SackHalf = 2;
	}
	const ACataclysmModelLook* const Shown = FCataclysmVoidForms::Show(*Scene.User, Asks);
	if (!TestNotNull(TEXT("they are shown"), Shown))
	{
		return false;
	}
	const TPair<EForm, float> Third[] = {{EForm::Ball, 1.0f}, {EForm::Lens, 1.0f}, {EForm::Sack, 2.0f}};
	for (const TPair<EForm, float>& One : Third)
	{
		const UInstancedStaticMeshComponent* const Drawn = Shown->DrawnWith(FCataclysmVoidForms::ModelOf(One.Key));
		if (TestNotNull(TEXT("it is drawn"), Drawn))
		{
			TestEqual(TEXT("its length"), Drawn->PerInstanceSMCustomData[3], 111.0f, 0.001f);
			TestEqual(TEXT("its width"), Drawn->PerInstanceSMCustomData[4], 222.0f, 0.001f);
			TestEqual(TEXT("AND WHICH WAY IT GOES"), Drawn->PerInstanceSMCustomData[5], One.Value, 0.001f);
		}
	}
	const UInstancedStaticMeshComponent* const Fold = Shown->DrawnWith(FCataclysmVoidForms::ModelOf(EForm::Fold));
	if (TestNotNull(TEXT("the floor is drawn"), Fold))
	{
		TestEqual(TEXT("THE FOLD IS AS LONG AS ITS WAY"), Fold->PerInstanceSMCustomData[3], 802.0f, 1.0f);
		FTransform Stands;
		Fold->GetInstanceTransform(0, Stands, /*bWorldSpace=*/true);
		TestTrue(TEXT("and runs along it"), Stands.GetUnitAxis(EAxis::X).Y > 0.99);
		TestTrue(TEXT("with its face up"), Stands.GetUnitAxis(EAxis::Z).Z > 0.99);
	}
	return true;
}

#endif // WITH_AUTOMATION_TESTS
