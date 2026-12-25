// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmMinionBodies.h"
#include "Animation/AnimSequence.h"
#include "Character/CataclysmCreatureAnimInstance.h"
#include "Character/CataclysmCurveBend.h"
#include "Character/CataclysmEnemyController.h"
#include "Character/CataclysmHellhoundBodies.h"
#include "Character/CataclysmHellhoundCharacter.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Materials/MaterialInterface.h"
#include "Misc/ScopeExit.h"
#include "Save/CataclysmSaveApply.h"
#include "Save/CataclysmSaveGather.h"
#include "Tests/CataclysmTestSkip.h"
#include "Tests/CataclysmTestWorld.h"

/**
 * The four bodies of a Hellhound (`FCataclysmHellhoundBodies`), its prowl and its start into the gallop, its fire, and how it bends into
 * a curve. WHAT IT LOOKS LIKE IS NOT CHECKED: that is for eyes. Its figures, its charge and its lane are in `Cataclysm.Hellhound.`.
 */
namespace CataclysmHellhoundBodiesTest
{
	using Hound_t = ACataclysmHellhoundCharacter;
	using Bodies = FCataclysmHellhoundBodies;

	Hound_t* SpawnHound(UWorld* World, const FVector& Where)
	{
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		return World->SpawnActor<Hound_t>(Hound_t::StaticClass(), Where, FRotator::ZeroRotator, Params);
	}

	ACataclysmEnemyController* BrainOf(Hound_t* Hound)
	{
		if (Hound && !Hound->GetController())
		{
			Hound->SpawnDefaultController();
		}
		return Hound ? Cast<ACataclysmEnemyController>(Hound->GetController()) : nullptr;
	}

	bool SkippedWithoutFiles(FAutomationTestBase& Test, const Hound_t* Hound, const TCHAR* NotChecked)
	{
		if (Hound && Hound->GetMesh() && Hound->GetMesh()->GetSkeletalMeshAsset() && Hound->IdleAnimation)
		{
			return false;
		}
		CataclysmTestSkip::ReportSkippedHalf(Test, FString::Printf(TEXT("the Hellhound's bodies are not present: %s"), NotChecked));
		return true;
	}

	/** The movement in a clip's name: `Rush_End` of `Hound_Ram_Rush_End`. */
	FString MovementOf(const UAnimSequence* Clip)
	{
		FString Name = Clip ? Clip->GetName() : FString();
		Name.RemoveFromStart(TEXT("Hound_"));
		int32 At = INDEX_NONE;
		return Name.FindChar(TEXT('_'), At) ? Name.Mid(At + 1) : Name;
	}

	/** It goes so fast and may go so fast. */
	void Goes(Hound_t* Hound, float CmPerSecond)
	{
		Hound->GetCharacterMovement()->Velocity = FVector(CmPerSecond, 0.0f, 0.0f);
		if (CmPerSecond > 0.0f)
		{
			Hound->GetCharacterMovement()->MaxWalkSpeed = CmPerSecond;
		}
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmHellhoundBodiesInTurnTest,
	"Cataclysm.HellhoundBodies.EachHoundWearsTheNextBodyPlaysItsMovementsAndKeepsItOverALoad",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmHellhoundBodiesInTurnTest::RunTest(const FString&)
{
	using namespace CataclysmHellhoundBodiesTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	TArray<FCataclysmSavedCreature> Records;
	TSet<int32> Worn;
	bool bSkipped = false;
	for (int32 Index = 0; Index < Bodies::Count; ++Index)
	{
		Hound_t* const Hound = SpawnHound(World, FVector(500.0f * Index, 0.0f, 0.0f));
		if (!TestNotNull(TEXT("set-up: a hound"), Hound))
		{
			return false;
		}
		Worn.Add(Hound->WhichBody);
		Hound->SetHealth(100.0f);
		Records.Add(FCataclysmSaveGather::CreatureFrom(*Hound));
		if (bSkipped || SkippedWithoutFiles(*this, Hound, TEXT("whether it wears them and plays their movements was not checked.")))
		{
			bSkipped = true;
			continue;
		}
		TestEqual(TEXT("**IT WEARS THE BODY IT CHOSE**"), Hound->GetMesh()->GetSkeletalMeshAsset()->GetPathName(),
				  Bodies::MeshPath(Hound->WhichBody));
		const FString Mine = FString::Printf(TEXT("Hound_%s_"), Bodies::Kinds[Hound->WhichBody]);
		const TArray<UAnimSequence*> Clips = {
			Hound->IdleAnimation, Hound->ProwlAnimation, Hound->NoticesAnimation, Hound->JogAnimation, Hound->AfraidAnimation,
			Hound->MaulAnimations[0], Hound->MaulAnimations[1], Hound->HellrushAnimation, Hound->RushAnimation, Hound->RushEndAnimation,
			Hound->DeathGoesOn, Hound->DeathThrown, Hound->DeathBurnsOut};
		for (const UAnimSequence* const Clip : Clips)
		{
			TestTrue(FString::Printf(TEXT("**EVERY MOVEMENT IS THERE AND THAT BODY'S OWN**: %s"), Clip ? *Clip->GetName() : TEXT("none")),
					 Clip && Clip->GetName().StartsWith(Mine));
		}
		// THE LENGTHS THE CODE COUNTS WITH.
		TestEqual(TEXT("a bite is as long as the code says"), Hound->MaulAnimations[0]->GetPlayLength(), Bodies::BiteSeconds, 0.02f);
		TestEqual(TEXT("so is the start"), Hound->NoticesAnimation->GetPlayLength(), Bodies::NoticesSeconds, 0.02f);
		TestEqual(TEXT("and a round of the gallop"), Hound->JogAnimation->GetPlayLength(), Bodies::RunSeconds, 0.02f);
		TestEqual(TEXT("and one of the charge"), Hound->RushAnimation->GetPlayLength(), Bodies::RushSeconds, 0.02f);
		TestEqual(TEXT("and the warning"), Hound->HellrushAnimation->GetPlayLength(), Hound_t::HellrushWindUpSeconds, 0.02f);
	}
	TestEqual(TEXT("**FOUR IN A ROW WEAR FOUR BODIES**"), Worn.Num(), Bodies::Count);
	// THE LAST FIRST, so that counting on would give each another one.
	for (int32 Index = Bodies::Count - 1; Index >= 0; --Index)
	{
		const ACataclysmEnemyCharacter* const Back = FCataclysmSaveApply::CreatureInto(*World, Records[Index]);
		TestTrue(TEXT("**AFTER A LOAD EACH WEARS THE ONE IT WORE**"), Back && Back->WhichBody == Records[Index].WhichBody);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmHellhoundBodiesProwlTest,
	"Cataclysm.HellhoundBodies.ItProwlsUntilItNoticesSomebodyAndIsAtItsFullSpeedInFourTenthsOfASecond",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmHellhoundBodiesProwlTest::RunTest(const FString&)
{
	using namespace CataclysmHellhoundBodiesTest;
	using Does = ECataclysmBrainAction;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	Hound_t* const Hound = SpawnHound(World, FVector::ZeroVector);
	ACataclysmEnemyController* const Brain = BrainOf(Hound);
	if (!TestNotNull(TEXT("set-up: a hound with a brain"), Brain))
	{
		return false;
	}
	UCharacterMovementComponent* const Movement = Hound->GetCharacterMovement();
	const float GainsAsBuilt = Movement->MaxAcceleration;
	// WHAT ITS BRAIN DOES IS SET BY HAND, for the brain itself thinks four times a second and would choose again.
	const auto SpeedAs = [Hound, Brain, Movement](Does What)
	{
		Brain->LastAction = What;
		Hound->SeeWhetherItHasNoticedSomebody();
		Hound->RefreshWalkSpeed();
		return Movement->MaxWalkSpeed;
	};
	TestEqual(TEXT("**IT PROWLS WHILE IT ROAMS**"), SpeedAs(Does::Roaming), 200.0f, 0.1f);
	TestEqual(TEXT("and standing about it would"), SpeedAs(Does::Idle), 200.0f, 0.1f);
	TestTrue(TEXT("**THE MOMENT IT NOTICES SOMEBODY IT FREEZES**"), SpeedAs(Does::Chasing) < 5.0f);
	TestTrue(TEXT("and gains speed faster than an ordinary walker"), Movement->MaxAcceleration > GainsAsBuilt);
	if (Hound->NoticesAnimation)
	{
		TestEqual(TEXT("**AND IS SEEN TO**"), MovementOf(Hound->LastPlayedAnimation), FString(TEXT("Notices")));
		TestEqual(TEXT("with the gallop under it"), MovementOf(Hound->CurrentLoopingAnimation), FString(TEXT("Run")));
	}
	CataclysmTestWorld::RunClock(World, 0.10f);
	TestTrue(TEXT("a tenth of a second on it stands yet"), SpeedAs(Does::Chasing) < 5.0f);
	CataclysmTestWorld::RunClock(World, 0.20f);
	const float OnItsWay = SpeedAs(Does::Chasing);
	TestTrue(FString::Printf(TEXT("at 0.30 s it is on its way: %.0f cm/s"), OnItsWay), OnItsWay > 200.0f && OnItsWay < 700.0f);
	CataclysmTestWorld::RunClock(World, 0.15f);
	TestEqual(TEXT("**AND AT 0.40 S IT RUNS AT ITS FULL 7.5 METRES A SECOND**"), SpeedAs(Does::Chasing), 750.0f, 0.1f);
	TestEqual(TEXT("and gains speed as an ordinary walker again"), Movement->MaxAcceleration, GainsAsBuilt, 0.1f);

	TestEqual(TEXT("between two bites it runs at that too"), SpeedAs(Does::Attacking), 750.0f, 0.1f);
	TestEqual(TEXT("and starts no second time"), SpeedAs(Does::Chasing), 750.0f, 0.1f);
	TestEqual(TEXT("**IT FLEES AT THAT**"), SpeedAs(Does::Fleeing), 750.0f, 0.1f);
	TestEqual(TEXT("**AND WHEN IT HAS LOST THEM IT PROWLS AGAIN**"), SpeedAs(Does::Roaming), 200.0f, 0.1f);
	// THE ONE THAT CHARGES AT FIRST SIGHT gathers itself for that and has nothing to start into.
	SpeedAs(Does::WindingUp);
	TestEqual(TEXT("**ONE THAT BEGAN WITH ITS CHARGE DOES NOT FREEZE AFTER IT**"), SpeedAs(Does::Chasing), 750.0f, 0.1f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmHellhoundBodiesGaitsTest,
	"Cataclysm.HellhoundBodies.ItsGaitFollowsItsSpeedItBitesLeftAndRightAndABlowDoesNotStopItsLegs",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmHellhoundBodiesGaitsTest::RunTest(const FString&)
{
	using namespace CataclysmHellhoundBodiesTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	Hound_t* const Hound = SpawnHound(World, FVector::ZeroVector);
	if (!TestNotNull(TEXT("set-up: a hound"), Hound)
		|| SkippedWithoutFiles(*this, Hound, TEXT("which movement it plays was not checked.")))
	{
		return true;
	}
	const auto Loops = [Hound]()
	{
		Hound->UpdateLoopingAnimation();
		return MovementOf(Hound->CurrentLoopingAnimation);
	};
	const auto Rate = [Hound]() { return UCataclysmCreatureAnimInstance::LoopPlayRate(Hound->GetMesh()); };
	const UCataclysmCreatureAnimInstance* const Plays = UCataclysmCreatureAnimInstance::On(Hound->GetMesh());

	TestEqual(TEXT("it stands"), Loops(), FString(TEXT("Wait")));
	TestFalse(TEXT("and does not bend"), Plays->bBendsIntoCurves);
	Goes(Hound, 200.0f);
	TestEqual(TEXT("**AT 2 METRES A SECOND IT PROWLS**"), Loops(), FString(TEXT("Prowl")));
	TestEqual(TEXT("as it was made"), Rate(), 1.0f, 0.001f);
	Goes(Hound, 750.0f);
	TestEqual(TEXT("**AT 7.5 IT GALLOPS**"), Loops(), FString(TEXT("Run")));
	TestEqual(TEXT("as it was made"), Rate(), 1.0f, 0.001f);
	TestTrue(TEXT("and bends into its curves"), Plays->bBendsIntoCurves);
	Goes(Hound, 375.0f);
	TestEqual(TEXT("slowed to half it still gallops"), Loops(), FString(TEXT("Run")));
	TestEqual(TEXT("**AT HALF THE RATE**, so that no paw slides"), Rate(), 0.5f, 0.001f);

	// A BLOW AS IT RUNS.
	const float EndsBefore = Hound->OneShotEndsAtSeconds;
	const UAnimSequence* const Runs = Plays->GetLoopClip();
	UAnimSequence* const Struck = LoadObject<UAnimSequence>(nullptr,
		*FString::Printf(TEXT("%s/%s"), Bodies::ClipFolder, *Bodies::ClipName(TEXT("Struck_Left"), Hound->WhichBody)));
	if (!TestNotNull(TEXT("set-up: how it flinches"), Struck))
	{
		return false;
	}
	TestTrue(TEXT("a blow shakes it"), Hound->PlayFlinchClip(Struck) > 0.0f);
	TestEqual(TEXT("**NOTHING TAKES ITS LEGS FROM THE GALLOP**"), Hound->OneShotEndsAtSeconds, EndsBefore, 0.001f);
	TestTrue(TEXT("which runs on"), Loops() == TEXT("Run") && Plays->GetLoopClip() == Runs);
	Goes(Hound, 0.0f);
	Loops();
	Hound->PlayFlinchClip(Struck);
	TestTrue(TEXT("CONTROL: standing it flinches with all of its body"), Hound->OneShotEndsAtSeconds > World->GetTimeSeconds());

	Hound->PlayMaulAnimation();
	const FString First = MovementOf(Hound->LastPlayedAnimation);
	Hound->PlayMaulAnimation();
	const FString Second = MovementOf(Hound->LastPlayedAnimation);
	TestTrue(FString::Printf(TEXT("**IT BITES TO ONE SIDE AND THEN TO THE OTHER**: %s, %s"), *First, *Second),
			 First != Second && First.StartsWith(TEXT("Bite_")) && Second.StartsWith(TEXT("Bite_")));

	// THE END OF ITS LANE, and that it does not stay there when it goes on.
	Hound->OneShotEndsAtSeconds = 0.0f;
	Hound->BeginCharge(FVector(1000.0f, 0.0f, 0.0f), Hound_t::HellrushSpeedCmPerSecond, 50.0f, 0.0f);
	TestEqual(TEXT("**IT CHARGES WITH THE CHARGE'S OWN GAIT**"), Loops(), FString(TEXT("Rush")));
	Hound->CancelCharge();
	Loops();
	TestEqual(TEXT("**AND BRAKES AT ITS END**"), MovementOf(Hound->LastPlayedAnimation), FString(TEXT("Rush_End")));
	Goes(Hound, 750.0f);
	TestEqual(TEXT("**BUT RUNS ON AT ONCE WHEN IT HAS SOMEWHERE TO GO**"), Loops(), FString(TEXT("Run")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmHellhoundBodiesFireTest,
	"Cataclysm.HellhoundBodies.ItsFireGrowsOverTheWarningOfItsChargeAndGoesOutAsItDies",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmHellhoundBodiesFireTest::RunTest(const FString&)
{
	using namespace CataclysmHellhoundBodiesTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	Hound_t* const Hound = SpawnHound(World, FVector::ZeroVector);
	Hound_t* const Runner = SpawnHound(World, FVector(1000.0f, 0.0f, 0.0f));
	ACataclysmEnemyController* const Brain = BrainOf(Hound);
	if (!TestNotNull(TEXT("set-up: a hound with a brain"), Brain) || !TestNotNull(TEXT("and a second"), Runner))
	{
		return false;
	}
	const auto Says = [](const Hound_t* Of, FName Number)
	{
		float Is = -1.0f;
		const UMaterialInterface* const Paint = Of->GetMesh()->GetMaterial(0);
		return Paint && Paint->GetScalarParameterValue(Number, Is) ? Is : -1.0f;
	};
	const FName Glow(Bodies::GlowNumber);
	const bool bDressed = !SkippedWithoutFiles(*this, Hound, TEXT("whether its material is told was not checked."));
	const float AtRest = bDressed ? Says(Hound, Glow) : 0.0f;

	TestEqual(TEXT("at rest it is not grown"), Hound->FireGrownShare, 0.0f, 0.001f);
	Brain->WindingUpAbility = Hound_t::HellrushAbility;
	Hound->LetTheFireGrow(Hound_t::HellrushWindUpSeconds / 2.0f);
	TestEqual(TEXT("**HALF OF THE WARNING ON IT IS HALF GROWN**"), Hound->FireGrownShare, 0.5f, 0.001f);
	Hound->LetTheFireGrow(Hound_t::HellrushWindUpSeconds / 2.0f);
	TestEqual(TEXT("**AT ITS END WHOLLY**"), Hound->FireGrownShare, 1.0f, 0.001f);
	if (bDressed)
	{
		TestTrue(TEXT("set-up: it glows at rest"), AtRest > 0.0f);
		TestEqual(TEXT("**AND IS TWICE AS BRIGHT**"), Says(Hound, Glow), 2.0f * AtRest, 0.01f);
		TestEqual(TEXT("CONTROL: another hound's fire did not grow"), Says(Runner, Glow), Says(Runner, Glow) > 0.0f ? AtRest : -1.0f, 0.01f);
	}
	Brain->WindingUpAbility = INDEX_NONE;
	Hound->LetTheFireGrow(Hound_t::FireGoesBackSeconds);
	TestEqual(TEXT("**A WARNING THAT IS BROKEN OFF LEAVES NO FIRE UP**"), Hound->FireGrownShare, 0.0f, 0.001f);

	if (!bDressed)
	{
		return true;
	}
	Goes(Runner, 750.0f);
	Runner->SetHealth(0.0f);
	Runner->HandleDeath();
	TestEqual(TEXT("**ONE KILLED AS IT RUNS FALLS IN THE RUN**"), MovementOf(Runner->DiedWith), FString(TEXT("Death_GoesOn")));
	TestEqual(TEXT("**AND ITS FIRE BEGINS TO GO OUT AS IT DIES**"), Says(Runner, FCataclysmMinionBodies::FallsAtNumber),
			  static_cast<float>(World->GetTimeSeconds()), 0.01f);
	Hound->SetHealth(0.0f);
	Hound->HandleDeath();
	const FString Stood = MovementOf(Hound->DiedWith);
	TestTrue(FString::Printf(TEXT("**ONE THAT STOOD IS THROWN OR BURNS OUT**: %s"), *Stood),
			 Stood == TEXT("Death_Thrown") || Stood == TEXT("Death_BurnsOut"));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmHellhoundBodiesBendTest,
	"Cataclysm.HellhoundBodies.ItBendsAndLeansIntoTheCurveItsHeadFirstAndNeverMoreThanItMay",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmHellhoundBodiesBendTest::RunTest(const FString&)
{
	using namespace CataclysmHellhoundBodiesTest;
	using Bend_t = FCataclysmCurveBend;
	constexpr float Frame = 1.0f / 60.0f;
	const auto Turn = [](Bend_t& Bend, float& Yaw, float DegreesASecond, float Seconds, bool bBends)
	{
		for (int32 Index = FMath::RoundToInt(Seconds / Frame); Index > 0; --Index)
		{
			Yaw += DegreesASecond * Frame;
			Bend.Watch(FRotator::NormalizeAxis(Yaw), Frame, bBends);
		}
	};
	const auto All = [](const Bend_t& Bend)
	{
		float Sum = 0.0f;
		for (int32 Part = 0; Part < Bend_t::Count; ++Part)
		{
			Sum += Bend.Degrees(Part);
		}
		return Sum;
	};
	Bend_t Bend;
	float Yaw = 170.0f;
	Turn(Bend, Yaw, 0.0f, 0.5f, true);
	TestEqual(TEXT("straight ahead it does not bend"), All(Bend), 0.0f, 0.001f);
	Turn(Bend, Yaw, 100.0f, 0.05f, true);
	TestTrue(FString::Printf(TEXT("**THE HEAD GOES FIRST**: %.2f and %.2f"), Bend.Degrees(5), Bend.Degrees(0)),
			 Bend.Degrees(5) > 1.0f && Bend.Degrees(0) < 0.05f);
	Turn(Bend, Yaw, 100.0f, 1.0f, true);
	TestEqual(TEXT("**TWELVE DEGREES FOR A HUNDRED A SECOND**, through half a turn"), All(Bend), 12.0f, 0.05f);
	TestEqual(TEXT("and it leans"), Bend.LeanDegrees(), 3.2f, 0.05f);
	Turn(Bend, Yaw, 600.0f, 1.0f, true);
	TestEqual(TEXT("**NEVER MORE THAN THIRTY**"), All(Bend), 30.0f, 0.05f);
	TestEqual(TEXT("nor does it lean more than eight"), Bend.LeanDegrees(), 8.0f, 0.05f);
	Turn(Bend, Yaw, -100.0f, 1.0f, true);
	TestEqual(TEXT("**TO THE OTHER SIDE THE OTHER WAY**"), All(Bend), -12.0f, 0.05f);
	Turn(Bend, Yaw, -100.0f, 0.2f, false);
	TestFalse(TEXT("**AND NOT AT ALL AS IT BITES OR LIES**"), Bend.IsSeen());

	// AFTER A BITE, in which nobody watches, it has turned with whom it bites and runs on straight ahead.
	Yaw += 90.0f;
	float Most = 0.0f;
	for (int32 Index = 0; Index < 30; ++Index)
	{
		Turn(Bend, Yaw, 0.0f, Frame, true);
		Most = FMath::Max(Most, FMath::Abs(All(Bend)) + FMath::Abs(Bend.LeanDegrees()));
	}
	TestTrue(TEXT("CONTROL: it bends again when there is a curve"), Bend.IsSeen());
	TestEqual(TEXT("**WHAT IT TURNED WHILE IT BIT DOES NOT BEND IT AS IT RUNS ON**"), Most, 0.0f, 0.001f);

	// DRAWN: two hounds run, and one of them turns to its right.
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	Hound_t* const Turns = SpawnHound(World, FVector::ZeroVector);
	if (SkippedWithoutFiles(*this, Turns, TEXT("whether the body is seen to bend was not checked.")))
	{
		return true;
	}
	USkeletalMeshComponent* const Mesh = Turns->GetMesh();
	Goes(Turns, 750.0f);
	Turns->UpdateLoopingAnimation();
	// HOW FAR TO THE RIGHT OF ITS HIPS ITS HEAD IS, over one whole round of the gallop: the round's own swinging falls out of it.
	const auto HeadToTheRight = [Turns, Mesh](float DegreesASecond)
	{
		double Sum = 0.0;
		constexpr int32 Settles = 60;
		constexpr int32 Round = 25;
		for (int32 Index = 0; Index < Settles + Round; ++Index)
		{
			Turns->AddActorWorldRotation(FRotator(0.0f, DegreesASecond * Frame, 0.0f));
			Mesh->TickAnimation(Frame, /*bNeedsValidRootMotion=*/false);
			Mesh->RefreshBoneTransforms(nullptr);
			if (Index >= Settles)
			{
				const FVector Head = Mesh->GetSocketTransform(TEXT("head"), RTS_World).GetLocation();
				const FVector Hips = Mesh->GetSocketTransform(TEXT("pelvis"), RTS_World).GetLocation();
				Sum += FVector::DotProduct(Head - Hips, Turns->GetActorRightVector()) / Round;
			}
		}
		return Sum;
	};
	const double Straight = HeadToTheRight(0.0f);
	const double ToTheRight = HeadToTheRight(200.0f);
	const double ToTheLeft = HeadToTheRight(-200.0f);
	TestTrue(FString::Printf(TEXT("**IN A CURVE TO THE RIGHT ITS HEAD IS TO THE RIGHT**: %.1f cm, straight ahead %.1f"), ToTheRight, Straight),
			 ToTheRight > Straight + 8.0);
	TestTrue(FString::Printf(TEXT("**AND TO THE LEFT TO THE LEFT**: %.1f cm"), ToTheLeft), ToTheLeft < Straight - 8.0);
	return true;
}

#endif // WITH_AUTOMATION_TESTS
