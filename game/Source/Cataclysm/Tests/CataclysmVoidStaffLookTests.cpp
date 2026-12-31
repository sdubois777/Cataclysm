// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmEnemyVisuals.h"
#include "AbilitySystem/CataclysmModelLook.h"
#include "AbilitySystem/CataclysmVoidForm.h"
#include "AbilitySystem/CataclysmVoidLooks.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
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

		/** All that this skill's rows ask for at this moment. */
		TArray<FCataclysmVoidFormAsk> Asks(const TCHAR* Skill, EMoment Moment, const FCataclysmVisualPlace& Place) const
		{
			TArray<FCataclysmVoidFormAsk> All;
			TArray<FCataclysmVoidPart> Parts;
			for (const FCataclysmVoidLook& Row : FCataclysmVoidLooks::Rows())
			{
				if (User && FName(Row.SkillRow) == FName(Skill) && Row.Moment == Moment)
				{
					Row.Compose({*User, *World, Place}, Parts);
				}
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
		constexpr float Hangs = FCataclysmVoidFormAsk::HangsSeconds;
		if (TestEqual(TEXT("Crush is the space that is pressed together and the crumbs that run into it"), Ball.Num(), 2))
		{
			const FCataclysmVoidFormAsk& Crumbs = Ball[0];
			const FCataclysmVoidFormAsk& Black = Ball[1];
			TestTrue(TEXT("it is clear and without any grain"), Crumbs.Form == EForm::Stones && Black.Form == EForm::Lens && Black.SeeThrough == 0.0f);
			TestEqual(TEXT("AS WIDE AS IT STRIKES"), Black.SizeCm, Radius * 2.0f, 0.1f);
			// THE CORE IS SEVEN TENTHS OF IT, and tongues of 4 to 12 cm beyond that (`LENS_LIGHT`): 40 to 60 cm.
			TestTrue(TEXT("it shrinks to a black core"), Black.bDark && Black.LengthCm * 0.7f > 40.0f && Black.LengthCm * 0.7f + 12.0f < 60.0f);
			TestEqual(TEXT("UNTIL THE BLOW FALLS, and hangs a moment longer"), Black.Seconds, 0.7f + Hangs, 0.001f);
			TestTrue(TEXT("THE CRUMBS BEGIN ANYWHERE IN THE BLOW and run into that core in the same time"),
					 Crumbs.bShrinks && Crumbs.LengthCm == Radius && Crumbs.SizeCm == Black.LengthCm && FMath::IsNearlyEqual(Crumbs.Seconds, Black.Seconds, 0.001f));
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

CATACLYSM_VOID_STAFF_TEST(FCataclysmVoidStaffFrontTest, "Cataclysm.VoidStaffLook.TheBallIsTurnedTheWayItFliesAndTheWayItCame")
{
	using namespace CataclysmVoidStaffLookTest;
	const FStaffScene Scene;
	// THE GAME GIVES A FLIGHT NO WAY, only what it hangs on; here nothing flies, so the place says it.
	FCataclysmVisualPlace Place = Circle(40.0f, 0.0f);
	Place.Toward = Place.At + FVector(0.0, 100.0, 0.0);
	const TArray<FCataclysmVoidFormAsk> Flies = Scene.Asks(TEXT("Void_Staff_Basic"), EMoment::Flight, Place);
	if (!TestTrue(TEXT("the shot is a ball and the lens round it"), Flies.Num() == 2 && Flies[0].Form == EForm::Ball && Flies[1].Form == EForm::Lens))
	{
		return false;
	}
	for (const FCataclysmVoidFormAsk& One : Flies)
	{
		TestTrue(TEXT("BOTH ARE TOLD THE WAY IT FLIES"), (One.Toward - One.At).GetSafeNormal().Y > 0.99);
	}
	// THE LENS DRAWS THE DISC ROUND THE BALL AND THE DUST BEHIND IT, 1.2 m long: it knows how wide its ball is.
	TestTrue(TEXT("the lens knows its ball and reaches behind it"),
			 Flies[1].LengthCm == Flies[0].SizeCm && Flies[1].SizeCm >= 2.0f * 120.0f && !Flies[0].bEnds && !Flies[1].bEnds);
	const ACataclysmModelLook* const Shown = FCataclysmVoidForms::Show(*Scene.User, Flies);
	for (const EForm Form : {EForm::Ball, EForm::Lens})
	{
		const UInstancedStaticMeshComponent* const Drawn = Shown ? Shown->DrawnWith(FCataclysmVoidForms::ModelOf(Form)) : nullptr;
		FTransform Stands;
		if (TestTrue(TEXT("it is drawn"), Drawn && Drawn->GetInstanceTransform(0, Stands, /*bWorldSpace=*/true)))
		{
			TestTrue(TEXT("ITS OWN FRONT IS THE WAY IT FLIES: its dust trails behind it"), Stands.GetUnitAxis(EAxis::X).Y > 0.99);
		}
	}
	// WHERE IT ENDS it has no way: it swells, is pulled in, and leaves a point and a ripple.
	Place.At = FVector(0.0, -800.0, 0.0);
	Place.Toward = Place.At;
	const TArray<FCataclysmVoidFormAsk> Ends = Scene.Asks(TEXT("Void_Staff_Basic"), EMoment::Arrive, Place);
	if (TestEqual(TEXT("it ends as the same two"), Ends.Num(), 2))
	{
		TestTrue(TEXT("BOTH END, at one place"),
				 Ends[0].Form == EForm::Ball && Ends[1].Form == EForm::Lens && Ends[0].bEnds && Ends[1].bEnds && Ends[0].At.Equals(Ends[1].At));
		TestTrue(TEXT("THE BALL SWELLS to what its lens draws round"), Ends[0].LengthCm < Ends[0].SizeCm && Ends[1].LengthCm == Ends[0].SizeCm);
		TestEqual(TEXT("AND THE LENS OUTLASTS IT, for the point and the ripple"), Ends[1].Seconds, Ends[0].Seconds + FCataclysmVoidFormAsk::EndsLongerSeconds, 0.001f);
	}
	// AS CRUSH'S BLOW FALLS the same two end over its middle, as high as its fist hung, and their ripple runs as far as it struck.
	const TArray<FCataclysmVoidFormAsk> Falls = Scene.Asks(TEXT("Void_Staff_Heavy"), EMoment::Arrive, Circle(250.0f, 0.7f));
	if (TestEqual(TEXT("Crush ends as a ball and its lens"), Falls.Num(), 2))
	{
		TestTrue(TEXT("BOTH END OVER THE FLOOR"), Falls[0].Form == EForm::Ball && Falls[1].Form == EForm::Lens && Falls[0].bEnds && Falls[1].bEnds
												 && Falls[0].OverTheFloorCm.IsSet() && Falls[1].OverTheFloorCm == Falls[0].OverTheFloorCm);
		TestTrue(TEXT("at once, and its ripple runs 2.5 m"), Falls[1].LateSeconds == 0.0f && Falls[1].SizeCm >= 2.0f * 250.0f);
	}
	// CONTROL: Crush's pressed space is told no way and stands as the world does.
	const TArray<FCataclysmVoidFormAsk> Crush = Scene.Asks(TEXT("Void_Staff_Heavy"), EMoment::Readies, Circle(250.0f, 0.7f));
	const ACataclysmModelLook* const Pressed = FCataclysmVoidForms::Show(*Scene.User, Crush);
	const UInstancedStaticMeshComponent* const Lens = Pressed ? Pressed->DrawnWith(FCataclysmVoidForms::ModelOf(EForm::Lens)) : nullptr;
	FTransform Stands;
	if (TestTrue(TEXT("Crush's is drawn"), Lens && Lens->GetInstanceTransform(0, Stands, /*bWorldSpace=*/true)))
	{
		TestTrue(TEXT("unturned"), Stands.GetUnitAxis(EAxis::X).X > 0.99 && Stands.GetUnitAxis(EAxis::Z).Z > 0.99);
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
	TestTrue(TEXT("FROM A TRAP the ball is there"), Ball.Num() == 2 && Ball[1].SizeCm == 500.0f && Ball[1].Seconds > 0.0f);
	const TArray<FCataclysmVoidFormAsk> Whole = Scene.Asks(TEXT("Void_Staff_Ultimate"), EMoment::Arrive, Place);
	TestTrue(TEXT("and the sack rises and closes"), Whole.Num() == 1 && Whole[0].SackHalf == 2);
	// AN ECHO, OR A TRAP WITH A DELAY, WAS SEEN WINDING UP: how long, its landing says. Both showed ball and walls twice (2026-12-30).
	Place.Seconds = 0.7f;
	for (const bool bCopy : {false, true})
	{
		Place.bFromADevice = !bCopy;
		Place.bFromACopy = bCopy;
		TestEqual(TEXT("ONE THAT WAS SEEN WINDING UP shows its ball once"), Scene.Asks(TEXT("Void_Staff_Heavy"), EMoment::Arrive, Place).Num(), 0);
		const TArray<FCataclysmVoidFormAsk> Shuts = Scene.Asks(TEXT("Void_Staff_Ultimate"), EMoment::Arrive, Place);
		TestTrue(TEXT("and its walls once"), Shuts.Num() == 1 && Shuts[0].SackHalf == 1);
	}
	return true;
}

CATACLYSM_VOID_STAFF_TEST(FCataclysmVoidStaffFoldTest, "Cataclysm.VoidStaffLook.TheFloorFoldsInTheLastMetresBeforeWhereTheUserComesOut")
{
	using namespace CataclysmVoidStaffLookTest;
	const FStaffScene Scene;
	FCataclysmVisualPlace Place;
	Place.At = FVector(0.0, 0.0, 0.0);
	for (const double Way : {1000.0, 400.0})
	{
		Place.Toward = FVector(Way, 0.0, 0.0);
		const TArray<FCataclysmVoidFormAsk> Fold = Scene.Asks(TEXT("Void_Staff_Movement"), EMoment::Way, Place);
		if (TestEqual(TEXT("one strip"), Fold.Num(), 1))
		{
			TestTrue(TEXT("IT ENDS AT THE USER"), Fold[0].Toward.Equals(Place.Toward, 0.1));
			TestEqual(TEXT("five to six metres of it, or the whole way where that is shorter"), FVector::Dist(Fold[0].At, Fold[0].Toward), FMath::Min(Way, 560.0), 0.1);
			TestTrue(TEXT("on the way they came"), Fold[0].At.X < Place.Toward.X && FMath::IsNearlyZero(Fold[0].At.Y));
		}
	}
	Place.Toward = FVector(20.0, 0.0, 0.0);
	TestEqual(TEXT("and none for a step of 20 cm"), Scene.Asks(TEXT("Void_Staff_Movement"), EMoment::Way, Place).Num(), 0);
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
		One.bEnds = true;
		One.SackHalf = 2;
	}
	const ACataclysmModelLook* const Shown = FCataclysmVoidForms::Show(*Scene.User, Asks);
	if (!TestNotNull(TEXT("they are shown"), Shown))
	{
		return false;
	}
	const TPair<EForm, float> Third[] = {{EForm::Ball, 3.0f}, {EForm::Lens, 3.0f}, {EForm::Sack, 2.0f}};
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
	for (const EForm Form : {EForm::Lens, EForm::Fold})
	{
		const UInstancedStaticMeshComponent* const Drawn = Shown->DrawnWith(FCataclysmVoidForms::ModelOf(Form));
		if (TestNotNull(TEXT("what is clear is drawn"), Drawn))
		{
			// A MODEL WITHOUT A SLOT IS LEFT OUT by the engine where it draws what is see-through, and nothing says so (2026-12-30).
			TestTrue(TEXT("ITS MODEL HAS A PLACE FOR ITS MATERIAL"), Drawn->GetNumMaterials() == 1 && Drawn->GetStaticMesh() && Drawn->GetStaticMesh()->GetStaticMaterials().Num() == 1);
			TestEqual(TEXT("AND IT LIES UNDER EVERY WARNING"), Drawn->TranslucencySortPriority, FCataclysmEnemyVisuals::DrawnBeforeWarnings);
		}
	}
	FCataclysmVoidFormAsk Two[2] = {Asks[1], Asks[2]};
	Two[0].bDark = true;
	const ACataclysmModelLook* const Crush = FCataclysmVoidForms::Show(*Scene.User, Two);
	const UInstancedStaticMeshComponent* const Pressed = Crush ? Crush->DrawnWith(FCataclysmVoidForms::ModelOf(EForm::Lens)) : nullptr;
	const UInstancedStaticMeshComponent* const Crumbs = Crush ? Crush->DrawnWith(FCataclysmVoidForms::ModelOf(EForm::Stones)) : nullptr;
	if (TestTrue(TEXT("Crush's two are drawn"), Pressed && Pressed->GetInstanceCount() == 1 && Crumbs && Crumbs->GetInstanceCount() == 1))
	{
		TestEqual(TEXT("CRUSH'S OWN PRESSED SPACE SAYS SO"), Pressed->PerInstanceSMCustomData[5], 2.0f, 0.001f);
		TestEqual(TEXT("and so do the crumbs that run into it"), Crumbs->PerInstanceSMCustomData[5], 1.0f, 0.001f);
	}
	FCataclysmVoidFormAsk Well = Asks[2];
	Well.bShrinks = false;
	const ACataclysmModelLook* const Drawn = FCataclysmVoidForms::Show(*Scene.User, MakeArrayView(&Well, 1));
	const UInstancedStaticMeshComponent* const Stones = Drawn ? Drawn->DrawnWith(FCataclysmVoidForms::ModelOf(EForm::Stones)) : nullptr;
	TestTrue(TEXT("CONTROL: stones that a hole draws in say nought"), Stones && Stones->PerInstanceSMCustomData[5] == 0.0f);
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
