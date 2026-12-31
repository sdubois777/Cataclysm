// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmImpactEffect.h"
#include "AbilitySystem/CataclysmSkillTemplates.h"
#include "AbilitySystem/CataclysmSkillVisuals.h"
#include "Character/CataclysmBodyParts.h"
#include "Character/CataclysmBodySlide.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "Character/CataclysmHellhoundBodies.h"
#include "Character/CataclysmHellhoundCharacter.h"
#include "Character/CataclysmImpCharacter.h"
#include "Character/CataclysmSeenBody.h"
#include "Character/CataclysmWatcherCharacter.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Tests/CataclysmTestSkip.h"
#include "Tests/CataclysmTestWorld.h"
#include "Tests/CataclysmWarLooksStage.h"

/**
 * THE FLASH OF A HIT LIES ON THE BODY THAT IS SEEN, 2026-12-30. The owner, from play: it hung a metre above low enemies. A hound stands 130 cm high in
 * a capsule of 212, and every hit was put in the capsule's middle and made as large as the capsule. HERE: where a hit is asked for and how large, on a
 * hound, an Imp, a floor boss at its rank's size, the Watcher and an enemy that states no height; on one that the very blow killed; on which side of a
 * long or a wide body, and from within a large one; what a hit hangs on when its blow pulls the body; and that nothing meant for enemies is drawn at
 * the player. THE FLASH IS NEVER SMALLER THAN THE ONE THE OWNER APPROVED, 176 cm; what stays on a body is as large as it. How it looks is judged in
 * films.
 */
namespace CataclysmSeenBodyTest
{
	using CataclysmWarLooksStage::EMoment;
	using CataclysmWarLooksStage::FStage;
	using CataclysmWarLooksStage::M;
	using FAsked = FCataclysmSkillVisuals::FAsked;

	/** Gut Wire: one effect on whom it strikes, sized by the body. */
	const TCHAR* const Row = TEXT("War_Dagger_Heavy");
	const TCHAR* const SnareLine = TEXT("War_Whip_Special");

	template <typename T>
	T* Stands(const FStage& Scene, const FVector& Where)
	{
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		return Scene.World->SpawnActor<T>(T::StaticClass(), Where, FRotator::ZeroRotator, Params);
	}

	/** A hit asked for as every skill asks: at the place the body is seen, against its capsule's middle. With `From`, where its blow came from. */
	TOptional<FAsked> HitOn(const FStage& Scene, const AActor& Body, const TOptional<FVector>& From = {})
	{
		FCataclysmVisualPlace Place;
		Place.At = FCataclysmBodySlide::SeenAt(Body);
		Place.Toward = Place.At + FVector(100.0, 0.0, 0.0);
		Place.Body = &Body;
		Place.StruckFrom = From;
		const int32 Before = Scene.At(Row, EMoment::Hit).Num();
		FCataclysmSkillVisuals::Play(Scene.Player, FName(Row), EMoment::Hit, TEXT("War"), Place);
		const TArray<FAsked> After = Scene.At(Row, EMoment::Hit);
		return After.Num() > Before ? After.Last() : TOptional<FAsked>();
	}

	bool Near(FAutomationTestBase& Test, const FString& What, double Is, double Wanted, double Within)
	{
		return Test.TestTrue(*FString::Printf(TEXT("%s: it is %.2f, and %.2f was expected"), *What, Is, Wanted), FMath::Abs(Is - Wanted) <= Within);
	}

	bool WearsABody(const ACharacter* One)
	{
		return One && One->GetMesh() && One->GetMesh()->GetSkeletalMeshAsset();
	}
} // namespace CataclysmSeenBodyTest

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSeenBodyHitTest, "Cataclysm.SeenBody.AHitLiesOnTheBodyThatIsSeenAndItsFlashIsNeverSmallerThanApproved",
								 EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmSeenBodyHitTest::RunTest(const FString&)
{
	using namespace CataclysmSeenBodyTest;
	// THE FIGURES, which need no model: a hound of 130 cm in a capsule 212.5 cm high.
	Near(*this, TEXT("**A HOUND'S MIDDLE IS 41 CM UNDER ITS CAPSULE'S**"),
		 FCataclysmSeenBody::MiddleOverTheCapsulesCm(FCataclysmHellhoundBodies::TallCm, 106.25f, 0.0f), -41.25, 0.01);
	Near(*this, TEXT("a body that states no height stays in its capsule's middle"), FCataclysmSeenBody::MiddleOverTheCapsulesCm(0.0f, 88.0f, 0.0f), 0.0, 0.01);
	Near(*this, TEXT("**AND ONE THAT FLIES IS AS MUCH HIGHER AS IT HAS RISEN**"), FCataclysmSeenBody::MiddleOverTheCapsulesCm(0.0f, 88.0f, 120.0f), 120.0, 0.01);

	const FStage Scene(TEXT("Dagger"));
	ACataclysmHellhoundCharacter* const Hound = Stands<ACataclysmHellhoundCharacter>(Scene, FVector(6.0f * M, 0.0f, 0.0f));
	ACataclysmImpCharacter* const Imp = Stands<ACataclysmImpCharacter>(Scene, FVector(6.0f * M, 8.0f * M, 0.0f));
	ACataclysmHellhoundCharacter* const Boss = Stands<ACataclysmHellhoundCharacter>(Scene, FVector(6.0f * M, -12.0f * M, 0.0f));
	ACataclysmEnemyCharacter* const Plain = Scene.EnemyAt(FVector(-6.0f * M, 0.0f, 0.0f));
	ACataclysmWatcherCharacter* const Watcher = Stands<ACataclysmWatcherCharacter>(Scene, FVector(-30.0f * M, 0.0f, 0.0f));
	if (!TestTrue(TEXT("set-up: a user and five enemies"), Scene.System && Hound && Imp && Boss && Plain && Watcher))
	{
		return false;
	}
	Boss->SetRarityStep(ACataclysmEnemyCharacter::FirstBossRarityStep);
	TestTrue(TEXT("set-up: a floor boss is larger than its kind"), Boss->GetActorScale3D().Z > 1.5);

	const struct
	{
		const TCHAR* What;
		ACataclysmEnemyCharacter* Enemy;
		bool bStatesItsHeight;
	} All[] = {{TEXT("a hound"), Hound, true},
			   {TEXT("an Imp"), Imp, true},
			   {TEXT("a floor boss at its rank's size"), Boss, true},
			   {TEXT("an enemy that states no height"), Plain, false},
			   {TEXT("the Watcher, which states none"), Watcher, false}};
	for (const auto& One : All)
	{
		const FString What(One.What);
		const float SeenCm = One.Enemy->SeenHeightCm() * One.Enemy->GetCapsuleComponent()->GetShapeScale();
		if (One.bStatesItsHeight && SeenCm <= 0.0f)
		{
			CataclysmTestSkip::ReportSkippedHalf(*this, FString::Printf(TEXT("%s wears no body here: where its hit lies was not checked"), One.What));
			continue;
		}
		const TOptional<FAsked> Hit = HitOn(Scene, *One.Enemy);
		if (!TestTrue(*(What + TEXT(": set-up: its hit is asked for")), Hit.IsSet()))
		{
			continue;
		}
		const FVector AtTheCapsule = One.Enemy->GetActorLocation();
		const double HalfHigh = One.Enemy->GetSimpleCollisionHalfHeight();
		if (!One.bStatesItsHeight)
		{
			TestTrue(*(What + TEXT(": **IT STAYS AS IT IS**, in the capsule's middle")), Hit->At.Equals(AtTheCapsule, 0.01));
			Near(*this, What + TEXT(": and as large as the capsule"), Hit->DrawnCm, 2.0 * HalfHigh, 0.5);
			continue;
		}
		const double Floor = AtTheCapsule.Z - HalfHigh;
		Near(*this, What + TEXT(": **THE HIT IS IN THE MIDDLE OF THE BODY THAT IS SEEN**, over the floor"), Hit->At.Z - Floor, SeenCm * 0.5, 0.5);
		TestTrue(*(What + TEXT(": which is under the capsule's middle")), Hit->At.Z < AtTheCapsule.Z - 10.0);
		Near(*this, What + TEXT(": straight under where it was asked"), FVector::Dist2D(Hit->At, AtTheCapsule), 0.0, 0.01);
		// THE SIZE WAS NOT THE FAULT. The owner approved these flashes on Imps, drawn as large as an Imp's capsule.
		Near(*this, What + TEXT(": **ITS FLASH IS AS LARGE AS THAT BODY, AND NEVER SMALLER THAN THE ONE THE OWNER APPROVED**"), Hit->DrawnCm,
			 FMath::Max(SeenCm, FCataclysmSkillVisuals::FlashNeverSmallerThanCm), 0.5);
		TestTrue(*(What + TEXT(": which is no larger than the capsule")), Hit->DrawnCm <= 2.0 * HalfHigh + 0.5);
		Near(*this, What + TEXT(": **WHAT STAYS ON IT IS AS LARGE AS THE BODY ITSELF**, a wound"), FCataclysmSkillVisuals::SizeOnABodyCm(EMoment::Wound, *One.Enemy),
			 SeenCm, 0.5);
		Near(*this, What + TEXT(": and a mark that festers"), FCataclysmSkillVisuals::SizeOnABodyCm(EMoment::Fester, *One.Enemy), SeenCm, 0.5);
		Near(*this, What + TEXT(": what it faces came down with it"), Hit->Toward.Z, Hit->At.Z, 0.01);
	}
	// TO HALF A CENTIMETRE, as every other size here: the least size is written as 176 and the Imp's capsule is 175.9 high. To a hundredth this failed in
	// the first run of 2026-12-30 (176.00 against 175.90), and the figure it measures was right.
	Near(*this, TEXT("**THE LEAST SIZE OF A FLASH IS AN IMP'S CAPSULE**, at which these were approved"), FCataclysmSkillVisuals::FlashNeverSmallerThanCm,
		 2.0 * Imp->GetCapsuleComponent()->GetUnscaledCapsuleHalfHeight(), 0.5);
	if (Boss->SeenHeightCm() > 0.0f && Hound->SeenHeightCm() > 0.0f)
	{
		// NOT MULTIPLIED BY THE RANK: a small hound's flash is the least one, and a boss's is its body's and nothing more.
		Near(*this, TEXT("a hound's flash is the least one"), FCataclysmSkillVisuals::SizeOnABodyCm(EMoment::Hit, *Hound),
			 FCataclysmSkillVisuals::FlashNeverSmallerThanCm, 0.5);
		Near(*this, TEXT("**AND A FLOOR BOSS'S IS AS LARGE AS ITS BODY**, the least one not grown with its rank"),
			 FCataclysmSkillVisuals::SizeOnABodyCm(EMoment::Hit, *Boss), Boss->SeenHeightCm() * Boss->GetCapsuleComponent()->GetShapeScale(), 0.5);
	}

	// THE GENERAL BURST OF EVERY BLOW, which no skill's row draws (`UCataclysmImpactEffect`).
	FVector Normal = FVector::ZeroVector;
	const FVector PlainFrom = Plain->GetActorLocation() + FVector(4.0f * M, 0.0f, 0.0f);
	TestTrue(TEXT("the burst of a blow on one that states no height is in its capsule's middle"),
			 UCataclysmImpactEffect::ImpactLocationFor(nullptr, Plain, Normal, &PlainFrom).Equals(Plain->GetActorLocation(), 0.01));
	if (Hound->SeenHeightCm() > 0.0f)
	{
		const FVector From = Hound->GetActorLocation() - FVector(4.0f * M, 0.0f, 0.0f);
		const FVector Burst = UCataclysmImpactEffect::ImpactLocationFor(nullptr, Hound, Normal, &From);
		Near(*this, TEXT("**THE BURST OF A BLOW ON A HOUND IS AT THE HEIGHT OF ITS BODY'S MIDDLE**"),
			 Burst.Z - (Hound->GetActorLocation().Z - Hound->GetSimpleCollisionHalfHeight()),
			 Hound->SeenHeightCm() * Hound->GetCapsuleComponent()->GetShapeScale() * 0.5, 0.5);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSeenBodyKilledTest, "Cataclysm.SeenBody.TheBlowThatKillsIsSeenWhereAndAsLargeAsOnALivingBody",
								 EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Death runs inside the damage and switches the body's collision off, and a skill draws its hit after the damage. The engine calls a body that collides
 * with nothing nought high (`AActor::GetSimpleCollisionHalfHeight`), so the blow that killed a hound was drawn 171 cm over the floor.
 */
bool FCataclysmSeenBodyKilledTest::RunTest(const FString&)
{
	using namespace CataclysmSeenBodyTest;
	const FStage Scene(TEXT("Dagger"));
	ACataclysmHellhoundCharacter* const Hound = Stands<ACataclysmHellhoundCharacter>(Scene, FVector(6.0f * M, 0.0f, 0.0f));
	ACataclysmImpCharacter* const Imp = Stands<ACataclysmImpCharacter>(Scene, FVector(6.0f * M, 8.0f * M, 0.0f));
	ACataclysmEnemyCharacter* const Plain = Scene.EnemyAt(FVector(-6.0f * M, 0.0f, 0.0f));
	if (!TestTrue(TEXT("set-up: a user, a hound, an Imp and an enemy that states no height"), Scene.System && Hound && Imp && Plain))
	{
		return false;
	}
	const struct
	{
		const TCHAR* What;
		ACataclysmEnemyCharacter* Enemy;
	} All[] = {{TEXT("a hound"), Hound}, {TEXT("an Imp"), Imp}, {TEXT("an enemy that states no height"), Plain}};
	for (const auto& One : All)
	{
		const FString What(One.What);
		const FVector From = One.Enemy->GetActorLocation() - FVector(4.0f * M, 0.0f, 0.0f);
		const TOptional<FAsked> Living = HitOn(Scene, *One.Enemy);
		FVector Normal = FVector::ZeroVector;
		const FVector LivingBurst = UCataclysmImpactEffect::ImpactLocationFor(nullptr, One.Enemy, Normal, &From);
		const float LivingHighCm = FCataclysmSeenBody::HeightCm(*One.Enemy);
		// AS THE DAMAGE KILLS IT: the death runs before the skill draws.
		One.Enemy->SetHealth(1.0f);
		One.Enemy->HandleDeath();
		TestTrue(*(What + TEXT(": CONTROL: dead, it collides with nothing, and the engine calls it nought high")),
				 !One.Enemy->GetActorEnableCollision() && One.Enemy->GetSimpleCollisionHalfHeight() < 1.0f);
		const TOptional<FAsked> Killed = HitOn(Scene, *One.Enemy);
		if (!TestTrue(*(What + TEXT(": set-up: its hit is asked for, alive and killed")), Living.IsSet() && Killed.IsSet()))
		{
			continue;
		}
		TestTrue(*FString::Printf(TEXT("%s: **THE BLOW THAT KILLS IT IS SEEN WHERE ONE ON THE LIVING BODY IS**: %.1f cm over that"), One.What,
								  Killed->At.Z - Living->At.Z),
				 Killed->At.Equals(Living->At, 0.5));
		Near(*this, What + TEXT(": **AND AS LARGE**"), Killed->DrawnCm, Living->DrawnCm, 0.5);
		Near(*this, What + TEXT(": the body is as high as it was"), FCataclysmSeenBody::HeightCm(*One.Enemy), LivingHighCm, 0.01);
		TestTrue(*(What + TEXT(": and the burst of that blow is where it is on the living body")),
				 UCataclysmImpactEffect::ImpactLocationFor(nullptr, One.Enemy, Normal, &From).Equals(LivingBurst, 0.5));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSeenBodySkinTest, "Cataclysm.SeenBody.ABlowIsSeenOnTheSkinOfTheSideItCameFrom",
								 EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmSeenBodySkinTest::RunTest(const FString&)
{
	using namespace CataclysmSeenBodyTest;
	const FStage Scene(TEXT("Dagger"));
	ACataclysmHellhoundCharacter* const Hound = Stands<ACataclysmHellhoundCharacter>(Scene, FVector(6.0f * M, 0.0f, 0.0f));
	ACataclysmWatcherCharacter* const Watcher = Stands<ACataclysmWatcherCharacter>(Scene, FVector(-30.0f * M, 0.0f, 0.0f));
	if (!TestTrue(TEXT("set-up: a user, a hound and the Watcher"), Scene.System && Hound && Watcher))
	{
		return false;
	}
	/** How far from the body's middle, toward where the blow came from, its hit is asked for. */
	const auto Out = [&](const TCHAR* Whose, const ACataclysmEnemyCharacter& Body, const FVector& Way) -> double
	{
		const FString What = FString::Printf(TEXT("%s, struck from (%.0f, %.0f)"), Whose, Way.X, Way.Y);
		const FVector Middle = FCataclysmSeenBody::MiddleAt(Body);
		const double FromCm = Body.GetSimpleCollisionRadius() + 4.0 * M;
		const TOptional<FAsked> Hit = HitOn(Scene, Body, Middle + Way * FromCm);
		if (!TestTrue(*(What + TEXT(": set-up: its hit is asked for")), Hit.IsSet()))
		{
			return 0.0;
		}
		const double Cm = FVector::DotProduct(Hit->At - Middle, Way);
		TestTrue(*FString::Printf(TEXT("%s: **THE HIT IS ON THE SKIN OF THAT SIDE**, and not in the middle: %.1f cm out"), *What, Cm), Cm > 8.0 && Cm < FromCm - 10.0);
		Near(*this, What + TEXT(": straight toward the blow, as seen from above"), FVector::Dist2D(Hit->At, Middle + Way * Cm), 0.0, 1.0);
		const double Floor = Body.GetActorLocation().Z - Body.GetSimpleCollisionHalfHeight();
		TestTrue(*(What + TEXT(": and no higher or lower than the body is")), Hit->At.Z > Floor && Hit->At.Z < Floor + FCataclysmSeenBody::HeightCm(Body));
		return Cm;
	};
	if (!WearsABody(Hound))
	{
		CataclysmTestSkip::ReportSkippedHalf(*this, TEXT("the hound wears no body here: on which side of it a hit lies was not checked"));
	}
	else
	{
		const TOptional<FAsked> Untold = HitOn(Scene, *Hound);
		TestTrue(TEXT("CONTROL: a hit whose blow nobody placed is in the hound's middle"),
				 Untold.IsSet() && Untold->At.Equals(FCataclysmSeenBody::MiddleAt(*Hound), 0.01));
		const double Ahead = Out(TEXT("the hound"), *Hound, Hound->GetActorForwardVector());
		const double Behind = Out(TEXT("the hound"), *Hound, -Hound->GetActorForwardVector());
		const double Beside = Out(TEXT("the hound"), *Hound, Hound->GetActorRightVector());
		TestTrue(*FString::Printf(TEXT("**A LONG BODY IS STRUCK AT ITS END**: %.1f cm ahead or %.1f behind, and %.1f at its side"), Ahead, Behind, Beside),
				 FMath::Max(Ahead, Behind) > Beside);
	}
	// WHOEVER STANDS WITHIN A LARGE BODY: a hound of a floor boss's size reaches about 3 m from its middle, and its capsule stops the player at 1.6 m.
	// A line that begins inside a part is met after no way at all, and the skin was then the asker's own place.
	ACataclysmHellhoundCharacter* const Boss = Stands<ACataclysmHellhoundCharacter>(Scene, FVector(6.0f * M, -12.0f * M, 0.0f));
	if (Boss)
	{
		Boss->SetRarityStep(ACataclysmEnemyCharacter::FirstBossRarityStep);
	}
	UCataclysmBodyParts* const Parts = UCataclysmBodyParts::In(Scene.World);
	FCataclysmBodyShapes* const Shapes = Boss && Parts && WearsABody(Boss) ? Parts->ShapesOf(Boss) : nullptr;
	if (!Shapes)
	{
		CataclysmTestSkip::ReportSkippedHalf(*this, TEXT("the hound of a floor boss's size has no parts here: a hit asked from within it was not checked"));
	}
	else
	{
		TestTrue(TEXT("set-up: a floor boss is more than twice its kind's size"), Boss->GetActorScale3D().Z > 2.0);
		const FVector Middle = FCataclysmSeenBody::MiddleAt(*Boss);
		const double WithinCm = 1.7 * M;
		int32 BeganInside = 0;
		for (const FVector& Way : {Boss->GetActorForwardVector(), -Boss->GetActorForwardVector(), Boss->GetActorRightVector(), -Boss->GetActorRightVector()})
		{
			const FVector Asker = Middle + Way * WithinCm;
			float MetAfterCm = 0.0f;
			FVector Met = FVector::ZeroVector;
			int32 Part = INDEX_NONE;
			const bool bInside = Shapes->MetByRay(*Boss->GetMesh(), Asker, Middle, MetAfterCm, Met, Part) && MetAfterCm <= FCataclysmSeenBody::BeginsInsideWithinCm;
			BeganInside += bInside ? 1 : 0;
			const TOptional<FAsked> Hit = HitOn(Scene, *Boss, Asker);
			if (!TestTrue(TEXT("set-up: the hit of a blow from 1.7 m is asked for"), Hit.IsSet()))
			{
				continue;
			}
			TestTrue(*FString::Printf(TEXT("**A BLOW FROM WITHIN A LARGE BODY IS NOT SEEN AT THE ASKER'S OWN PLACE** (toward %.0f, %.0f; inside a part: %d): %.1f cm from it"),
									  Way.X, Way.Y, bInside ? 1 : 0, FVector::Dist(Hit->At, Asker)),
					 FVector::Dist(Hit->At, Asker) > FCataclysmSeenBody::BeginsInsideWithinCm);
			const double Floor = Boss->GetActorLocation().Z - Boss->GetSimpleCollisionHalfHeight();
			TestTrue(TEXT("and no higher or lower than the body is"), Hit->At.Z > Floor && Hit->At.Z < Floor + FCataclysmSeenBody::HeightCm(*Boss));
		}
		TestTrue(TEXT("set-up: 1.7 m from its middle is inside a part of it, on one side at least"), BeganInside >= 1);
	}
	if (!WearsABody(Watcher))
	{
		CataclysmTestSkip::ReportSkippedHalf(*this, TEXT("the Watcher wears no body here: on which side of it a hit lies was not checked"));
	}
	else
	{
		Out(TEXT("the Watcher"), *Watcher, Watcher->GetActorForwardVector());
		Out(TEXT("the Watcher"), *Watcher, Watcher->GetActorRightVector());
		Out(TEXT("the Watcher"), *Watcher, -Watcher->GetActorRightVector());
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSeenBodyPullTest, "Cataclysm.SeenBody.AHitThatPullsGoesWithTheSlidingBodyAndOneThatPushesStaysWhereItLanded",
								 EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmSeenBodyPullTest::RunTest(const FString&)
{
	using namespace CataclysmSeenBodyTest;
	const FStage Scene(TEXT("Whip"));
	ACataclysmEnemyCharacter* const Pulled = Scene.EnemyAt(FVector(6.0f * M, 0.0f, 0.0f));
	ACataclysmEnemyCharacter* const Pushed = Scene.EnemyAt(FVector(0.0f, 3.0f * M, 0.0f));
	ACataclysmEnemyCharacter* const Still = Scene.EnemyAt(FVector(-4.0f * M, 0.0f, 0.0f));
	if (!TestTrue(TEXT("set-up: a user and three enemies"), Scene.System && Pulled && Pushed && Still))
	{
		return false;
	}
	const FVector User = Scene.Player->GetActorLocation();
	// THE RULES MOVE AN ENEMY AT ONCE, and the body that is seen slides after it.
	Pulled->SetActorLocation(FVector(2.0f * M, 0.0f, 0.0f));
	FCataclysmBodySlide::From(Pulled, FVector(6.0f * M, 0.0f, 0.0f));
	Pushed->SetActorLocation(FVector(0.0f, 7.0f * M, 0.0f));
	FCataclysmBodySlide::From(Pushed, FVector(0.0f, 3.0f * M, 0.0f));
	if (!TestTrue(TEXT("set-up: one slides toward the user and one away"),
				  !FCataclysmBodySlide::OffsetNow(Pulled).IsZero() && !FCataclysmBodySlide::OffsetNow(Pushed).IsZero()))
	{
		return false;
	}
	const auto HangsOn = [&](const ACataclysmEnemyCharacter& Body, EMoment Moment, bool bFromTheUser)
	{
		FCataclysmVisualPlace Place;
		Place.At = FCataclysmBodySlide::SeenAt(Body);
		Place.Toward = Place.At + FVector(100.0, 0.0, 0.0);
		Place.Body = &Body;
		if (bFromTheUser)
		{
			Place.StruckFrom = User;
		}
		return FCataclysmSkillVisuals::WhatItGoesAlongWith(Moment, Place);
	};
	USceneComponent* const WithThePulled = FCataclysmBodySlide::HangsOn(*Pulled);
	TestTrue(TEXT("set-up: what goes with a sliding body is not its root"), WithThePulled && WithThePulled != Pulled->GetRootComponent());
	TestTrue(TEXT("**A HIT THAT PULLS GOES WITH THE SLIDING BODY**"), HangsOn(*Pulled, EMoment::Hit, /*bFromTheUser=*/true) == WithThePulled);
	TestTrue(TEXT("CONTROL: one that pushes stays where it landed, and the body slides out of it"),
			 HangsOn(*Pushed, EMoment::Hit, /*bFromTheUser=*/true) == Pushed->GetRootComponent());
	TestTrue(TEXT("and so does one whose blow nobody placed, as before"), HangsOn(*Pulled, EMoment::Hit, /*bFromTheUser=*/false) == Pulled->GetRootComponent());
	TestTrue(TEXT("the dust of a push goes with the body it is pushed with"),
			 HangsOn(*Pushed, EMoment::Pushed, /*bFromTheUser=*/true) == FCataclysmBodySlide::HangsOn(*Pushed));
	TestTrue(TEXT("and a hit on one that stands goes with it"), HangsOn(*Still, EMoment::Hit, /*bFromTheUser=*/true) == FCataclysmBodySlide::HangsOn(*Still));
	TestTrue(TEXT("the pulled one is pulled"), FCataclysmSkillVisuals::IsPulledNotPushed(*Pulled, User));
	TestFalse(TEXT("the pushed one is not"), FCataclysmSkillVisuals::IsPulledNotPushed(*Pushed, User));
	TestFalse(TEXT("nor is one that stands"), FCataclysmSkillVisuals::IsPulledNotPushed(*Still, User));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSeenBodySnareTest, "Cataclysm.SeenBody.WhatFollowsABlowThatPullsOpensWhenTheBodyIsThere",
								 EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** Snare Line: its trap lies half a metre from the user, and an enemy stands three metres from it. */
bool FCataclysmSeenBodySnareTest::RunTest(const FString&)
{
	using namespace CataclysmSeenBodyTest;
	const CataclysmTestWorld::FScopedEvasionRoll NeverEvaded(99.9f);
	const FStage Scene(TEXT("Whip"));
	UCataclysmSkillTemplate* const Skill = Scene.Learn(SnareLine);
	ACataclysmEnemyCharacter* const Enemy = Scene.EnemyAt(FVector(3.5f * M, 0.0f, 0.0f));
	if (!TestTrue(TEXT("set-up: Snare Line is laid"), Enemy && Scene.Uses(Skill, FVector(0.5f * M, 0.0f, 0.0f))))
	{
		return false;
	}
	for (int32 Step = 0; Step < 100 && Scene.At(SnareLine, EMoment::Hit).IsEmpty(); ++Step)
	{
		Scene.Wait(0.05f);
	}
	if (!TestTrue(TEXT("set-up: the trap seizes the enemy"), !Scene.At(SnareLine, EMoment::Hit).IsEmpty()))
	{
		return false;
	}
	if (!TestTrue(TEXT("set-up: the rules have it at the trap, and its body is still on the way"),
				  !FCataclysmBodySlide::OffsetNow(Enemy).IsZero() && FCataclysmBodySlide::SecondsUntilSeenAt(Enemy, Enemy->GetActorLocation()) > 0.0f))
	{
		return false;
	}
	TestEqual(TEXT("**ITS CUT DOES NOT OPEN WHILE THE BODY IS ON THE WAY**"), Scene.At(SnareLine, EMoment::Wound).Num(), 0);
	Scene.Wait(0.6f);
	TestTrue(TEXT("**IT OPENS WHEN THE BODY IS AT THE BARBS**"), Scene.At(SnareLine, EMoment::Wound).Num() >= 1);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSeenBodyNotAtThePlayerTest, "Cataclysm.SeenBody.WhatIsMeantForEnemiesIsNeverDrawnAtThePlayer",
								 EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * A buff's `Hit` is what its traps, its echo or its crows show on the enemies they strike. Until 2026-12-30 it was also drawn at the buff's user, once
 * for each attack that landed while the buff ran: Death by a Thousand Cuts' torn cut at the player's head.
 */
bool FCataclysmSeenBodyNotAtThePlayerTest::RunTest(const FString&)
{
	using namespace CataclysmSeenBodyTest;
	const CataclysmTestWorld::FScopedEvasionRoll NeverEvaded(99.9f);
	const struct
	{
		const TCHAR* Weapon;
		const TCHAR* DamageType;
		const TCHAR* Buff;
	} All[] = {{TEXT("Dagger"), TEXT("War"), TEXT("War_Dagger_Ultimate")},
			   {TEXT("Greatsword"), TEXT("War"), TEXT("War_Greatsword_Support")},
			   {TEXT("Crossbow"), TEXT("Death"), TEXT("Death_Crossbow_Support")}};
	for (const auto& One : All)
	{
		const FString What(One.Buff);
		const FStage Scene(One.Weapon, One.DamageType);
		UCataclysmSelfBuffSkill* const Buff = Scene.Learn<UCataclysmSelfBuffSkill>(One.Buff);
		ACataclysmEnemyCharacter* const Enemy = Scene.EnemyAt(FVector(3.0f * M, 0.0f, 0.0f));
		if (!TestTrue(*(What + TEXT(": set-up: it is used")), Enemy && Buff && Scene.Uses(Buff, FVector(M, 0.0f, 0.0f))))
		{
			return false;
		}
		TestTrue(*(What + TEXT(": set-up: it has a look for whom its blows strike")), FCataclysmSkillVisuals::HasFor(FName(One.Buff), EMoment::Hit));
		Scene.Wait(0.3f);
		// AN ATTACK OF THE USER'S LANDS WHILE IT RUNS, as the game tells every buff.
		Buff->NoteBlowLanded(Enemy, Enemy->GetActorLocation(), /*bFromBehind=*/false, /*bCritical=*/false);
		// AND WHATEVER IT LAID GOES OFF: the pots of Death by a Thousand Cuts burst together after 5 seconds at the latest.
		Scene.Wait(6.0f);
		const TArray<FAsked> AtThePlayer = Scene.At(One.Buff, EMoment::Hit).FilterByPredicate([&](const FAsked& Each)
		{
			return Each.Body.Get() == Scene.Player || FVector::Dist2D(Each.At, Scene.Player->GetActorLocation()) < 50.0;
		});
		TestEqual(*(What + TEXT(": **NOTHING MEANT FOR ENEMIES IS DRAWN AT THE PLAYER**")), AtThePlayer.Num(), 0);
		TestEqual(*(What + TEXT(": and it has nothing of its own for a landed attack")), Scene.At(One.Buff, EMoment::AsItLands).Num(), 0);
		if (FName(One.Buff) == FName(TEXT("War_Dagger_Ultimate")))
		{
			const TArray<FAsked> OnTheEnemy = Scene.At(One.Buff, EMoment::Hit).FilterByPredicate([&](const FAsked& Each) { return Each.Body.Get() == Enemy; });
			TestTrue(TEXT("CONTROL: a pot that goes off beside an enemy shows its cut on that enemy"), OnTheEnemy.Num() >= 1);
		}
	}
	// AND THE TWO WHOSE APPROVED LINE ASKS FOR SOMETHING ON THE USER HAVE THE MOMENT THAT IS FOR IT, and no `Hit`.
	const FStage Scene(TEXT("Dagger"), TEXT("Demonic"));
	TestTrue(TEXT("**SLIPSTREAM FLARES ON ITS USER AS A BLOW FROM BEHIND LANDS**"), FCataclysmSkillVisuals::HasFor(TEXT("Demonic_Dagger_Support"), EMoment::AsItLands));
	TestFalse(TEXT("and that is no hit"), FCataclysmSkillVisuals::HasFor(TEXT("Demonic_Dagger_Support"), EMoment::Hit));
	TestTrue(TEXT("**COMBAT STANCE'S RIM SPARKS AS AN ATTACK LANDS**"), FCataclysmSkillVisuals::HasFor(TEXT("War_Sword_Support"), EMoment::AsItLands));
	TestFalse(TEXT("and that is no hit either"), FCataclysmSkillVisuals::HasFor(TEXT("War_Sword_Support"), EMoment::Hit));
	return true;
}

#endif // WITH_AUTOMATION_TESTS
