// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmTeams.h"
#include "Character/CataclysmBodySlide.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "Character/CataclysmKneel.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "Tests/CataclysmTestWorld.h"

/** AN ENEMY THAT IS PUSHED OR PULLED IS SEEN TO GO THERE (`FCataclysmBodySlide`): the rules have it at its new place at once, its drawn body follows. */
namespace CataclysmBodySlideTest
{
	constexpr float M = 100.0f;

	struct FLane
	{
		FLane() : World(CataclysmTestWorld::MakeWorldThatHasBegunPlay())
		{
			By = Spawn(FVector::ZeroVector, ECataclysmTeam::Players);
			Enemy = Spawn(FVector(6.0f * M, 0.0f, 0.0f), ECataclysmTeam::Monsters);
			if (Enemy)
			{
				// IT LOOKS ANOTHER WAY than it is pushed, so that a way in the wrong space is noticed.
				Enemy->SetActorRotation(FRotator(0.0f, 130.0f, 0.0f));
				Hangs = Enemy->GetMesh()->GetRelativeLocation();
			}
		}
		~FLane() { World->DestroyWorld(false); }

		bool IsReady() const { return By && Enemy && Enemy->GetMesh(); }

		/** Where the body is seen: as if nothing slid, this is where the actor stands. */
		FVector Seen() const
		{
			return Enemy->GetActorLocation() + Enemy->GetActorTransform().TransformVector(Enemy->GetMesh()->GetRelativeLocation() - Hangs);
		}
		double Behind() const { return FVector::Dist(Seen(), Enemy->GetActorLocation()); }

		UWorld* World = nullptr;
		ACataclysmEnemyCharacter* By = nullptr;
		ACataclysmEnemyCharacter* Enemy = nullptr;
		FVector Hangs = FVector::ZeroVector;

	private:
		ACataclysmEnemyCharacter* Spawn(const FVector& Where, ECataclysmTeam Team) const
		{
			ACataclysmEnemyCharacter* const One = World->SpawnActor<ACataclysmEnemyCharacter>(Where, FRotator::ZeroRotator);
			if (One)
			{
				One->SetGenericTeamId(UCataclysmTeams::IdFor(Team));
				One->SetHealth(1000.0f);
			}
			return One;
		}
	};
}

#define CATACLYSM_BODY_SLIDE_TEST(Class, Name) \
	IMPLEMENT_SIMPLE_AUTOMATION_TEST(Class, Name, EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter) \
	bool Class::RunTest(const FString&)

CATACLYSM_BODY_SLIDE_TEST(FCataclysmBodySlidePushTest, "Cataclysm.BodySlide.APushedEnemyIsThereAtOnceAndItsBodyFollows")
{
	using namespace CataclysmBodySlideTest;
	const FLane Lane;
	if (!TestTrue(TEXT("set-up"), Lane.IsReady()))
	{
		return false;
	}
	const FVector Was = Lane.Enemy->GetActorLocation();
	TestTrue(TEXT("set-up: it is pushed"), UCataclysmSkillEffects::ApplyKnockback(Lane.By, Lane.Enemy, 4.0f * M));
	const double Way = FVector::Dist(Was, Lane.Enemy->GetActorLocation());
	TestTrue(TEXT("**THE ENEMY IS THERE AT ONCE**"), Way > 3.0 * M);
	TestTrue(TEXT("**ITS BODY IS SEEN WHERE IT STOOD**"), FVector::Dist(Lane.Seen(), Was) < 1.0);

	const float Takes = FCataclysmBodySlide::SecondsFor(Way);
	CataclysmTestWorld::RunClock(Lane.World, Takes * 0.5f, Takes * 0.125f);
	TestTrue(TEXT("**ON THE WAY AT HALF THE TIME, AND MORE THAN HALF OF IT DONE**"), Lane.Behind() > 0.1 * Way && Lane.Behind() < 0.45 * Way);
	// IT TURNS ON THE WAY, and is still between the two places.
	Lane.Enemy->SetActorRotation(FRotator(0.0f, -50.0f, 0.0f));
	CataclysmTestWorld::RunClock(Lane.World, Takes * 0.125f, Takes * 0.125f);
	TestTrue(TEXT("on the line it was pushed along, whichever way it looks"), FMath::Abs(Lane.Seen().Y - Was.Y) < 1.0 && Lane.Seen().X > Was.X);
	CataclysmTestWorld::RunClock(Lane.World, Takes, Takes * 0.125f);
	TestTrue(TEXT("**AND THERE AT THE END**"), Lane.Behind() < 0.1);
	TestTrue(TEXT("nothing slides any more"), FCataclysmBodySlide::OffsetNow(Lane.Enemy).IsZero());

	TestEqual(TEXT("a metre takes an eighth of a second"), FCataclysmBodySlide::SecondsFor(M), 0.125f, 0.0001f);
	TestEqual(TEXT("and no way more than 0.3"), FCataclysmBodySlide::SecondsFor(30.0f * M), 0.3f, 0.0001f);
	return true;
}

CATACLYSM_BODY_SLIDE_TEST(FCataclysmBodySlidePullTest, "Cataclysm.BodySlide.APulledEnemyIsSeenToCome")
{
	using namespace CataclysmBodySlideTest;
	const FLane Lane;
	if (!TestTrue(TEXT("set-up"), Lane.IsReady()))
	{
		return false;
	}
	const FVector Was = Lane.Enemy->GetActorLocation();
	TestTrue(TEXT("set-up: it is pulled"), UCataclysmSkillEffects::ApplyPull(Lane.By, Lane.Enemy, 3.0f * M));
	TestTrue(TEXT("the enemy is nearer at once"), Lane.Enemy->GetActorLocation().X < Was.X - 2.0 * M);
	TestTrue(TEXT("**ITS BODY IS SEEN WHERE IT STOOD**"), FVector::Dist(Lane.Seen(), Was) < 1.0);
	CataclysmTestWorld::RunClock(Lane.World, FCataclysmBodySlide::MostSeconds + 0.05f);
	TestTrue(TEXT("**AND COMES**"), Lane.Behind() < 0.1);
	return true;
}

CATACLYSM_BODY_SLIDE_TEST(FCataclysmBodySlideAgainTest, "Cataclysm.BodySlide.ASecondPushOnTheWayBeginsWhereTheBodyIsSeen")
{
	using namespace CataclysmBodySlideTest;
	const FLane Lane;
	if (!TestTrue(TEXT("set-up"), Lane.IsReady()))
	{
		return false;
	}
	TestTrue(TEXT("set-up: it is pushed"), UCataclysmSkillEffects::ApplyKnockback(Lane.By, Lane.Enemy, 4.0f * M));
	CataclysmTestWorld::RunClock(Lane.World, 0.1f, 0.025f);
	const FVector SeenBefore = Lane.Seen();
	const FVector StoodAt = Lane.Enemy->GetActorLocation();
	TestTrue(TEXT("set-up: it is on the way"), Lane.Behind() > 10.0);
	// FROM ANOTHER SIDE.
	TestTrue(TEXT("set-up: it is pushed again"),
			 UCataclysmSkillEffects::ApplyKnockbackFrom(Lane.By, Lane.Enemy, StoodAt - FVector(0.0f, M, 0.0f), 4.0f * M)
				 && Lane.Enemy->GetActorLocation().Y > StoodAt.Y + M);
	TestTrue(TEXT("**THE BODY HAS NOT JUMPED**"), FVector::Dist(Lane.Seen(), SeenBefore) < 1.0);
	CataclysmTestWorld::RunClock(Lane.World, FCataclysmBodySlide::MostSeconds + 0.05f, 0.025f);
	TestTrue(TEXT("and comes to the last place"), Lane.Behind() < 0.1);
	return true;
}

CATACLYSM_BODY_SLIDE_TEST(FCataclysmBodySlideDeathTest, "Cataclysm.BodySlide.OneThatDiesOnTheWayStillComesToItsPlace")
{
	using namespace CataclysmBodySlideTest;
	for (const bool bDeadAlready : {false, true})
	{
		const FLane Lane;
		if (!TestTrue(TEXT("set-up"), Lane.IsReady()))
		{
			return false;
		}
		// KILLED BY THE BLOW THAT PUSHES IT, before the push, or while it is on its way.
		if (bDeadAlready)
		{
			UCataclysmSkillEffects::MarkDead(Lane.Enemy);
			const FVector Stood = Lane.Enemy->GetActorLocation();
			Lane.Enemy->SetActorLocation(Stood + FVector(4.0f * M, 0.0f, 0.0f));
			FCataclysmBodySlide::From(Lane.Enemy, Stood);
		}
		else
		{
			TestTrue(TEXT("set-up: it is pushed"), UCataclysmSkillEffects::ApplyKnockback(Lane.By, Lane.Enemy, 4.0f * M));
			CataclysmTestWorld::RunClock(Lane.World, 0.1f, 0.025f);
		}
		TestTrue(TEXT("set-up: it is on the way"), Lane.Behind() > 10.0);
		if (!bDeadAlready)
		{
			UCataclysmSkillEffects::MarkDead(Lane.Enemy);
		}
		CataclysmTestWorld::RunClock(Lane.World, 0.5f, 0.025f);
		TestTrue(TEXT("**THE DEAD BODY LIES AT ITS PLACE**"), Lane.Behind() < 0.1);
		TestTrue(TEXT("and nothing is left of the slide"), FCataclysmBodySlide::OffsetNow(Lane.Enemy).IsZero());
	}
	return true;
}

CATACLYSM_BODY_SLIDE_TEST(FCataclysmBodySlideHangsTest, "Cataclysm.BodySlide.WhatHangsOnTheEnemyGoesWithItsSeenBody")
{
	using namespace CataclysmBodySlideTest;
	// ONE THAT WAS HUNG BEFORE THE PUSH, and one that is hung while the body is on its way.
	for (const bool bBefore : {false, true})
	{
		const FLane Lane;
		if (!TestTrue(TEXT("set-up"), Lane.IsReady()))
		{
			return false;
		}
		const FVector Stood = Lane.Enemy->GetActorLocation();
		const USceneComponent* Hook = bBefore ? FCataclysmBodySlide::HangsOn(*Lane.Enemy) : nullptr;
		TestTrue(TEXT("set-up: it is pushed"), UCataclysmSkillEffects::ApplyKnockback(Lane.By, Lane.Enemy, 4.0f * M));
		Hook = FCataclysmBodySlide::HangsOn(*Lane.Enemy);
		if (!TestTrue(TEXT("there is one part for all, and it goes with the enemy"),
					  Hook && Hook == FCataclysmBodySlide::HangsOn(*Lane.Enemy) && Hook->GetAttachParent() == Lane.Enemy->GetRootComponent()))
		{
			return false;
		}
		TestTrue(TEXT("**IT DOES NOT JUMP AHEAD**"), FVector::Dist(Hook->GetComponentLocation(), Stood) < 1.0);
		TestTrue(TEXT("AND A BLOW IS SEEN THERE TOO"), FVector::Dist(FCataclysmBodySlide::SeenAt(*Lane.Enemy), Stood) < 1.0);
		TestEqual(TEXT("the body arrives when the slide is over"), FCataclysmBodySlide::SecondsUntilSeenAt(Lane.Enemy, Lane.Enemy->GetActorLocation()),
				  FCataclysmBodySlide::SecondsFor(4.0f * M), 0.001f);
		CataclysmTestWorld::RunClock(Lane.World, 0.1f, 0.025f);
		TestTrue(TEXT("set-up: it is on the way"), Lane.Behind() > 10.0);
		TestTrue(TEXT("**IT IS WHERE THE BODY IS SEEN**"), FVector::Dist(Hook->GetComponentLocation(), Lane.Seen()) < 1.0);
		CataclysmTestWorld::RunClock(Lane.World, 0.4f, 0.025f);
		TestTrue(TEXT("and comes to its place with it"), FVector::Dist(Hook->GetComponentLocation(), Lane.Enemy->GetActorLocation()) < 0.1);
		TestEqual(TEXT("and nothing is waited for"), FCataclysmBodySlide::SecondsUntilSeenAt(Lane.Enemy, Stood), 0.0f);
	}
	return true;
}

CATACLYSM_BODY_SLIDE_TEST(FCataclysmBodySlideWaitsTest, "Cataclysm.BodySlide.OneThatWaitsStandsUntilItIsReached")
{
	using namespace CataclysmBodySlideTest;
	const FLane Lane;
	if (!TestTrue(TEXT("set-up"), Lane.IsReady()))
	{
		return false;
	}
	TestTrue(TEXT("set-up: it is pushed"), UCataclysmSkillEffects::ApplyKnockback(Lane.By, Lane.Enemy, 4.0f * M));
	const double Whole = Lane.Behind();
	FCataclysmBodySlide::Wait(Lane.Enemy, 0.2f);
	CataclysmTestWorld::RunClock(Lane.World, 0.15f, 0.025f);
	TestEqual(TEXT("**IT STANDS**"), static_cast<float>(Lane.Behind()), static_cast<float>(Whole), 0.5f);
	CataclysmTestWorld::RunClock(Lane.World, 0.4f, 0.025f);
	TestTrue(TEXT("and then goes"), Lane.Behind() < 0.1);
	return true;
}

/** A body without a kneeling clip leans round its feet while it is stunned (`FCataclysmKneel`). */
CATACLYSM_BODY_SLIDE_TEST(FCataclysmBodySlideLeansTest, "Cataclysm.BodySlide.AStunnedBodyThatLeansSlidesAlongTheFloor")
{
	using namespace CataclysmBodySlideTest;
	const FLane Lane;
	const USkeletalMesh* const Like = LoadObject<USkeletalMesh>(nullptr, TEXT("/Game/Characters/Mannequins/Meshes/SKM_Manny_Simple.SKM_Manny_Simple"));
	USkeletalMesh* const Wears = Like ? DuplicateObject<USkeletalMesh>(Like, GetTransientPackage(), TEXT("ABodyThatSlidesAndCannotKneel")) : nullptr;
	if (!TestTrue(TEXT("set-up"), Lane.IsReady() && Wears))
	{
		return false;
	}
	USkeletalMeshComponent* const Mesh = Lane.Enemy->GetMesh();
	Mesh->SetSkeletalMesh(Wears);
	const FTransform Stood = Mesh->GetRelativeTransform();
	const auto FeetHeight = [&]()
	{
		// THE POINT IT LEANS ROUND, wherever the slide has the body.
		const FVector Feet(0.0, 0.0, -Lane.Enemy->GetSimpleCollisionHalfHeight());
		return Mesh->GetRelativeTransform().TransformPosition(Stood.InverseTransformPosition(Feet)).Z - Feet.Z;
	};
	TestTrue(TEXT("set-up: it is pushed, and stunned"),
			 UCataclysmSkillEffects::ApplyKnockback(Lane.By, Lane.Enemy, 8.0f * M)
				 && UCataclysmSkillEffects::ApplyStun(Lane.By, Lane.Enemy, 1.0f, 1.0f, /*bStunIsDesigned=*/true));
	double Worst = 0.0;
	bool bBoth = false;
	for (int32 Step = 0; Step < 10; ++Step)
	{
		CataclysmTestWorld::RunClock(Lane.World, 0.025f, 0.025f);
		bBoth |= !FCataclysmBodySlide::OffsetNow(Lane.Enemy).IsNearlyZero(10.0) && !Mesh->GetRelativeRotation().Equals(Stood.Rotator(), 3.0f);
		Worst = FMath::Max(Worst, FMath::Abs(FeetHeight()));
	}
	TestTrue(TEXT("set-up: it leaned while it slid"), bBoth);
	TestTrue(TEXT("**ITS FEET NEITHER RISE NOR SINK**"), Worst < 1.0);
	CataclysmTestWorld::RunClock(Lane.World, 2.0f, 0.025f);
	TestFalse(TEXT("set-up: the stun is over"), UCataclysmSkillEffects::IsStunned(Lane.Enemy));
	TestTrue(TEXT("and at the end it stands as before"), Mesh->GetRelativeTransform().Equals(Stood, 0.1));
	return true;
}

CATACLYSM_BODY_SLIDE_TEST(FCataclysmBodySlideSpearTest, "Cataclysm.BodySlide.OneOnASpearIsSeenToRideAlongAndIsHeavedToWhereTheRulesPutIt")
{
	using namespace CataclysmBodySlideTest;
	const FLane Lane;
	if (!TestTrue(TEXT("set-up"), Lane.IsReady()))
	{
		return false;
	}
	const FVector Stood = Lane.Enemy->GetActorLocation();
	const FVector By(6.0f * M, 2.0f * M, 0.0f);
	// WHERE ITS FEET ARE SEEN, given as where the whole body would stand: it leans round them, so the middle of its model swings out farther.
	const FTransform MeshStood = Lane.Enemy->GetMesh()->GetRelativeTransform();
	const auto FeetSeen = [&]()
	{
		const FVector Feet(0.0, 0.0, -Lane.Enemy->GetSimpleCollisionHalfHeight());
		const FVector Now = Lane.Enemy->GetMesh()->GetRelativeTransform().TransformPosition(MeshStood.InverseTransformPosition(Feet));
		return Lane.Enemy->GetActorLocation() + Lane.Enemy->GetActorTransform().TransformVector(Now - Feet);
	};
	FCataclysmBodySlide::HangOnASpear(Lane.Enemy, By, 0.1f, 0.2f, FCataclysmBodySlide::HeaveHighCm);
	CataclysmTestWorld::RunClock(Lane.World, 0.075f, 0.025f);
	TestTrue(TEXT("**UNTIL THE SPEAR IS THERE IT STANDS**"), Lane.Behind() < 0.1 && FCataclysmBodySlide::HangsOnASpear(Lane.Enemy));
	CataclysmTestWorld::RunClock(Lane.World, 0.125f, 0.025f);
	TestTrue(*FString::Printf(TEXT("**HALF THE WAY AT HALF THE RUN** (%.0f of %.0f cm)"), Lane.Behind(), By.Size()),
			 Lane.Behind() > 0.35 * By.Size() && Lane.Behind() < 0.65 * By.Size());
	TestTrue(TEXT("THE RULES HAVE IT WHERE IT STOOD"), FVector::Dist(Lane.Enemy->GetActorLocation(), Stood) < 0.1);
	const auto LeansNow = [&]()
	{
		return FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(FCataclysmBodySlide::TransformNow(Lane.Enemy).GetRotation().GetUpVector().Z, -1.0, 1.0)));
	};
	TestTrue(*FString::Printf(TEXT("it leans back (%.0f degrees)"), LeansNow()), LeansNow() > 15.0 && LeansNow() < 35.0);
	CataclysmTestWorld::RunClock(Lane.World, 0.15f, 0.025f);
	// THE BODY AS A WHOLE IS THERE, and its feet a hand's breadth from that at the most.
	constexpr double LeaningCm = 10.0;
	TestTrue(TEXT("**AND HANGS AT THE END OF THE RUN**"), FVector::Dist(FCataclysmBodySlide::SeenAt(*Lane.Enemy), Stood + By) < 1.0
														  && FVector::Dist(FeetSeen(), Stood + By) < LeaningCm);

	// AND THE RULES PUT IT DOWN NEAR THERE, as a run does that slams its load down.
	const FVector Ends = Stood + By - FVector(2.0f * M, 0.0f, 0.0f);
	Lane.Enemy->SetActorLocation(Ends);
	FCataclysmBodySlide::From(Lane.Enemy, Stood);
	TestTrue(TEXT("it is seen where it hung"), FVector::Dist(FCataclysmBodySlide::SeenAt(*Lane.Enemy), Stood + By) < 1.0
											   && FVector::Dist(FeetSeen(), Stood + By) < LeaningCm);
	CataclysmTestWorld::RunClock(Lane.World, FCataclysmBodySlide::HeaveSeconds * 0.5f, 0.02f);
	TestTrue(TEXT("**HEAVED HIGH ON THE WAY**"), Lane.Seen().Z - Ends.Z > 0.7 * FCataclysmBodySlide::HeaveHighCm);
	CataclysmTestWorld::RunClock(Lane.World, FCataclysmBodySlide::HeaveSeconds * 0.5f + 0.1f, 0.02f);
	TestTrue(*FString::Printf(TEXT("**SLAMMED DOWN, IT LIES ON ITS BACK** (%.0f degrees)"), LeansNow()), LeansNow() > 75.0);
	// ON THE FLOOR: the lowest point of the lying body is its back, half of what a body is thick (15 cm, `LiesAt`) from the line through its feet and its
	// head. NOT WHERE ITS MIDDLE IS: one that lies, turned round its feet, has its middle lower than it stood by nearly half its height. Within 40 cm of
	// where it stood was asked for here until 2026-12-30, and failed at 57: the body lay rightly, and the question was wrong.
	const auto LowestOverTheFloor = [&]()
	{
		constexpr double HalfAsThickCm = 15.0;
		const double Half = Lane.Enemy->GetSimpleCollisionHalfHeight();
		const FTransform Drawn = FCataclysmBodySlide::TransformNow(Lane.Enemy) * Lane.Enemy->GetActorTransform();
		const FVector Feet = Drawn.TransformPosition(FVector(0.0, 0.0, -Half)), Head = Drawn.TransformPosition(FVector(0.0, 0.0, Half));
		const double Up = (Head - Feet).GetSafeNormal().Z;
		return FMath::Min(Feet.Z, Head.Z) - HalfAsThickCm * FMath::Sqrt(FMath::Max(1.0 - Up * Up, 0.0)) - (Lane.Enemy->GetActorLocation().Z - Half);
	};
	TestTrue(*FString::Printf(TEXT("**ON THE FLOOR: at most 5 cm in it and at most 8 cm over it** (%.1f cm over)"), LowestOverTheFloor()),
			 LowestOverTheFloor() >= -5.0 && LowestOverTheFloor() <= 8.0);
	TestTrue(TEXT("and no longer in the air"), FCataclysmBodySlide::OffsetNow(Lane.Enemy).IsNearlyZero(1.0));
	CataclysmTestWorld::RunClock(Lane.World, FCataclysmBodySlide::LiesSlammedSeconds + FCataclysmBodySlide::GetsUpSeconds, 0.025f);
	TestTrue(TEXT("**AND THEN WHERE THE RULES HAVE IT**"), Lane.Behind() < 0.1 && !FCataclysmBodySlide::HangsOnASpear(Lane.Enemy));
	TestTrue(TEXT("upright again"), LeansNow() < 0.1);

	// PUT DOWN EXACTLY WHERE IT HANGS: heaved all the same, and with no heave asked for it stays there.
	for (const bool bHeaves : {true, false})
	{
		const FVector Was = Lane.Enemy->GetActorLocation();
		FCataclysmBodySlide::HangOnASpear(Lane.Enemy, By, 0.0f, 0.2f, bHeaves ? FCataclysmBodySlide::HeaveHighCm : 0.0f);
		CataclysmTestWorld::RunClock(Lane.World, 0.25f, 0.025f);
		Lane.Enemy->SetActorLocation(Was + By);
		FCataclysmBodySlide::From(Lane.Enemy, Was);
		CataclysmTestWorld::RunClock(Lane.World, FCataclysmBodySlide::HeaveSeconds * 0.5f, 0.02f);
		const double HighCm = Lane.Seen().Z - (Was + By).Z;
		TestTrue(*FString::Printf(TEXT("%s (%.0f cm)"), bHeaves ? TEXT("**SLAMMED ON THE SPOT, IT IS HEAVED FIRST**") : TEXT("**NAILED ON THE SPOT, IT STAYS LOW**"), HighCm),
				 bHeaves ? HighCm > 0.7 * FCataclysmBodySlide::HeaveHighCm : HighCm < 1.0);
		CataclysmTestWorld::RunClock(Lane.World, 1.0f, 0.025f);
		TestTrue(TEXT("and is then where the rules have it"), Lane.Behind() < 0.1 && !FCataclysmBodySlide::HangsOnASpear(Lane.Enemy));
	}
	return true;
}

CATACLYSM_BODY_SLIDE_TEST(FCataclysmBodySlideLetGoTest, "Cataclysm.BodySlide.OneThatASpearLetsGoSlidesBackToWhereItStands")
{
	using namespace CataclysmBodySlideTest;
	// LET GO, AND FORGOTTEN by a runner that is gone.
	for (const bool bForgotten : {false, true})
	{
		const FLane Lane;
		if (!TestTrue(TEXT("set-up"), Lane.IsReady()))
		{
			return false;
		}
		const FVector Stood = Lane.Enemy->GetActorLocation();
		FCataclysmBodySlide::HangOnASpear(Lane.Enemy, FVector(6.0f * M, 0.0f, 0.0f), 0.0f, 0.2f);
		CataclysmTestWorld::RunClock(Lane.World, 0.25f, 0.025f);
		TestTrue(TEXT("set-up: it hangs"), Lane.Behind() > 5.0 * M);
		if (!bForgotten)
		{
			FCataclysmBodySlide::LetGo(Lane.Enemy);
			TestTrue(TEXT("**IT IS NOT GONE FROM THERE AT ONCE**"), Lane.Behind() > 5.0 * M);
		}
		CataclysmTestWorld::RunClock(Lane.World, 1.5f, 0.025f);
		TestTrue(bForgotten ? TEXT("**FORGOTTEN, IT COMES BACK**") : TEXT("**IT COMES BACK**"), FVector::Dist(Lane.Seen(), Stood) < 0.1);
		TestTrue(TEXT("and hangs on nothing"), !FCataclysmBodySlide::HangsOnASpear(Lane.Enemy));
		// ONE THAT HANGS ON NO SPEAR is not touched by it.
		FCataclysmBodySlide::LetGo(Lane.Enemy);
		TestTrue(TEXT("CONTROL"), FCataclysmBodySlide::OffsetNow(Lane.Enemy).IsZero());
	}
	return true;
}

/**
 * THREE THINGS MOVE ONE DRAWN BODY AT ONCE, each by taking back what it did last and putting on what it does now: a stunned body's sag (`FCataclysmKneel`), a
 * fall on its back (`Tip`) and the slide. The second reader of 2026-12-30 took it that the sag and the fall each undo their turn as if it were the last one put
 * on, and that a tilt stays. Laid out it holds: the body is its rest, then the sag, then the fall, then the slide, and each of the three takes back exactly its
 * own place in that row. THIS RUNS ALL THREE THROUGH THE SAME FRAMES, kicked a second time on the way, and the body must stand as before.
 */
CATACLYSM_BODY_SLIDE_TEST(FCataclysmBodySlideSagAndFallTest, "Cataclysm.BodySlide.ABodyThatSagsFallsOnItsBackAndSlidesAtOnceStandsAsBeforeWhenAllThreeAreOver")
{
	using namespace CataclysmBodySlideTest;
	const FLane Lane;
	const USkeletalMesh* const Like = LoadObject<USkeletalMesh>(nullptr, TEXT("/Game/Characters/Mannequins/Meshes/SKM_Manny_Simple.SKM_Manny_Simple"));
	USkeletalMesh* const Wears = Like ? DuplicateObject<USkeletalMesh>(Like, GetTransientPackage(), TEXT("ABodyThatSagsAndFalls")) : nullptr;
	if (!TestTrue(TEXT("set-up"), Lane.IsReady() && Wears))
	{
		return false;
	}
	USkeletalMeshComponent* const Mesh = Lane.Enemy->GetMesh();
	Mesh->SetSkeletalMesh(Wears);
	const FTransform Stood = Mesh->GetRelativeTransform();

	// STUNNED FIRST, so that it sags already as it is kicked.
	TestTrue(TEXT("set-up: it is stunned"), UCataclysmSkillEffects::ApplyStun(Lane.By, Lane.Enemy, 1.0f, 1.0f, /*bStunIsDesigned=*/true));
	CataclysmTestWorld::RunClock(Lane.World, 0.1f, 0.025f);
	TestFalse(TEXT("set-up: it sags"), FCataclysmKneel::SagNow(Lane.Enemy).Equals(FTransform::Identity, 0.01));

	bool bAllThree = false;
	double MostTurned = 0.0;
	for (const float KickedAfter : {0.0f, 0.5f})
	{
		const FVector Was = Lane.Enemy->GetActorLocation();
		TestTrue(TEXT("set-up: it is pushed"), UCataclysmSkillEffects::ApplyKnockback(Lane.By, Lane.Enemy, 8.0f * M));
		TestTrue(TEXT("set-up: and falls on its back"), FCataclysmBodySlide::Tip(Lane.Enemy, Was) > 0.0f);
		// UNTIL THE SECOND KICK, half a second on: it lies, the stun runs, and the slide ends.
		for (int32 Step = 0; Step < 20; ++Step)
		{
			CataclysmTestWorld::RunClock(Lane.World, 0.025f, 0.025f);
			const bool bSags = !FCataclysmKneel::SagNow(Lane.Enemy).Equals(FTransform::Identity, 0.01);
			const bool bLies = !FCataclysmBodySlide::TransformNow(Lane.Enemy).GetRotation().Equals(FQuat::Identity, 0.01);
			bAllThree |= bSags && bLies && !FCataclysmBodySlide::OffsetNow(Lane.Enemy).IsNearlyZero(10.0);
			MostTurned = FMath::Max(MostTurned, FMath::RadiansToDegrees(Mesh->GetRelativeRotation().Quaternion().AngularDistance(Stood.GetRotation())));
		}
		AddInfo(FString::Printf(TEXT("kicked %.1f s in: turned at most %.0f degrees so far"), KickedAfter, MostTurned));
	}
	TestTrue(TEXT("set-up: it sagged, lay on its back and slid in one and the same frame"), bAllThree);
	TestTrue(TEXT("set-up: and was turned far over"), MostTurned > 60.0);

	// THE STUN ENDS WHILE IT IS STILL GETTING UP FROM ITS BACK, so both come back through the same frames.
	CataclysmTestWorld::RunClock(Lane.World, 3.0f, 0.025f);
	TestFalse(TEXT("set-up: the stun is over"), UCataclysmSkillEffects::IsStunned(Lane.Enemy));
	TestTrue(TEXT("set-up: it sags no more"), FCataclysmKneel::SagNow(Lane.Enemy).Equals(FTransform::Identity, 0.0001));
	TestTrue(TEXT("set-up: it lies no more"), FCataclysmBodySlide::TransformNow(Lane.Enemy).Equals(FTransform::Identity, 0.0001));
	TestTrue(TEXT("**IT STANDS AS BEFORE: turned back to 0**"), Mesh->GetRelativeTransform().GetRotation().Equals(Stood.GetRotation(), 0.001));
	TestTrue(TEXT("**AND WHERE IT STOOD ON ITS CAPSULE**"), FVector::Dist(Mesh->GetRelativeLocation(), Stood.GetLocation()) < 0.1);
	return true;
}

#undef CATACLYSM_BODY_SLIDE_TEST

#endif // WITH_AUTOMATION_TESTS
