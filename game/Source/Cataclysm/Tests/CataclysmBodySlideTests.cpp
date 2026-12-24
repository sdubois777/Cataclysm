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

CATACLYSM_BODY_SLIDE_TEST(FCataclysmBodySlideDeathTest, "Cataclysm.BodySlide.OneThatDiesOnTheWayStaysWhereItIsSeen")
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
	const FVector LooksOn = Lane.Enemy->GetMesh()->GetComponentLocation();
	TestTrue(TEXT("set-up: it is on the way"), Lane.Behind() > 10.0);
	UCataclysmSkillEffects::MarkDead(Lane.Enemy);
	CataclysmTestWorld::RunClock(Lane.World, 0.5f, 0.025f);
	TestTrue(TEXT("**IT LIES WHERE IT WAS SEEN**"), FVector::Dist(Lane.Seen(), SeenBefore) < 1.0);
	TestTrue(TEXT("its body has not moved at all"), FVector::Dist(Lane.Enemy->GetMesh()->GetComponentLocation(), LooksOn) < 1.0);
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

#undef CATACLYSM_BODY_SLIDE_TEST

#endif // WITH_AUTOMATION_TESTS
