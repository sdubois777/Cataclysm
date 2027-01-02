// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmBodyLayers.h"
#include "AbilitySystem/CataclysmModelRing.h"
#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmTargeting.h"
#include "AbilitySystem/CataclysmSkillBodies.h"
#include "AbilitySystem/CataclysmVoidForm.h"
#include "AbilitySystem/CataclysmVoidLooks.h"
#include "AbilitySystem/CataclysmVoidSlime.h"
#include "Character/CataclysmImpCharacter.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "Algo/Count.h"
#include "Components/CapsuleComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/PoseableMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/ScopeExit.h"
#include "Tests/CataclysmTestLooks.h"
#include "Tests/CataclysmTestWorld.h"

/**
 * WHICH OF THE VOID'S FORMS A SKILL SHOWS, WHERE AND HOW LARGE (`CataclysmSkillVisualsVoid.cpp`), 2026-12-23. How it looks is judged in pictures.
 */
namespace CataclysmVoidLooksTest
{
	using EMoment = ECataclysmVisualMoment;

	/** Every form a row says for a strike of this radius straight ahead at one enemy. */
	TArray<FCataclysmVoidFormAsk> SaidBy(const FCataclysmVoidLook& Row, const AActor& User, const AActor* Enemy, float RadiusCm)
	{
		FCataclysmVisualPlace Place;
		Place.At = User.GetActorLocation();
		Place.Toward = Place.At + FVector(RadiusCm, 0.0, 0.0);
		Place.RadiusCm = RadiusCm;
		Place.Body = Enemy;
		// WHAT IS SHOWN WHILE A SHOT IS MADE READY lasts that long; and what lands then shows only its end, unless nobody was seen winding up for it.
		Place.Seconds = Row.Moment == EMoment::Readies ? 0.7f : 0.0f;
		Place.bFromADevice = Row.Moment == EMoment::Arrive
			&& FCataclysmVoidLooks::Rows().ContainsByPredicate([&Row](const FCataclysmVoidLook& One) { return FName(One.SkillRow) == FName(Row.SkillRow) && One.Moment == EMoment::Readies; });
		TArray<FCataclysmVoidPart> Parts;
		Row.Compose({User, *User.GetWorld(), Place, Enemy ? Enemy->GetRootComponent() : nullptr}, Parts);
		TArray<FCataclysmVoidFormAsk> All;
		for (const FCataclysmVoidPart& Part : Parts)
		{
			All.Append(Part.Asks);
		}
		return All;
	}

	const FCataclysmVoidLook* RowOf(const TCHAR* Skill, EMoment Moment)
	{
		return FCataclysmVoidLooks::Rows().FindByPredicate(
			[&](const FCataclysmVoidLook& One) { return FString(One.SkillRow) == Skill && One.Moment == Moment; });
	}
}

#define CATACLYSM_VOID_LOOKS_TEST(TestClass, TestName) \
	IMPLEMENT_SIMPLE_AUTOMATION_TEST(TestClass, TestName, EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter) \
	bool TestClass::RunTest(const FString&)

CATACLYSM_VOID_LOOKS_TEST(FCataclysmVoidLooksRowsTest, "Cataclysm.VoidLooks.EveryRowSaysFormsThatHideNoWarning")
{
	using namespace CataclysmVoidLooksTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	// A PLAYER'S BODY, for the mouths in its palms.
	const AActor* User = World->SpawnActor<ACataclysmPlayerCharacter>(FVector(0.0, 0.0, 96.0), FRotator::ZeroRotator);
	const AActor* Enemy = World->SpawnActor<ACataclysmImpCharacter>(FVector(200.0, 0.0, 96.0), FRotator::ZeroRotator);
	if (!TestNotNull(TEXT("set-up: a player"), User) || !TestNotNull(TEXT("set-up: an enemy"), Enemy))
	{
		return false;
	}
	for (const FCataclysmVoidLook& Row : FCataclysmVoidLooks::Rows())
	{
		const FString What = FString::Printf(TEXT("%s at moment %d"), Row.SkillRow, static_cast<int32>(Row.Moment));
		TestTrue(*(What + TEXT(": it is a designed skill, or what any device or widened strike shows")), CataclysmTestLooks::IsADesignedName(Row.SkillRow));
		const TArray<FCataclysmVoidFormAsk> Said = SaidBy(Row, *User, Enemy, 300.0f);
		TestTrue(*(What + TEXT(": it says at least one form")), !Said.IsEmpty());
		const bool bLasts = Row.Moment == EMoment::While || Row.Moment == EMoment::Wound || Row.Moment == EMoment::Cursed
			|| Row.Moment == EMoment::Pinned || Row.Moment == EMoment::Mad || Row.Moment == EMoment::HoldsAPlace || Row.Moment == EMoment::Under
			|| Row.Moment == EMoment::Flight || Row.Moment == EMoment::LeftBehind || Row.Moment == EMoment::InTheAir || Row.Moment == EMoment::Hangs;
		for (const FCataclysmVoidFormAsk& Ask : Said)
		{
			TestTrue(*(What + TEXT(": a form whose files it names")), Ask.Form == Row.Form || Ask.Form == Row.AndForm || Ask.Form == Row.AlsoForm);
			TestTrue(*(What + TEXT(": it has a size")), Ask.SizeCm > 0.0f);
			TestFalse(*(What + TEXT(": its place is a number")), Ask.At.ContainsNaN() || Ask.Toward.ContainsNaN());
			TestTrue(*(What + TEXT(": ONLY WHAT LASTS IS WITHOUT A TIME")), Ask.Seconds > 0.0f || (bLasts && Row.AgainEverySeconds <= 0.0f));
			// AN ARM THAT STANDS HIGHER THAN THE WAIST, and what is large in the air, is gone in 0.6 seconds.
			// A SLIT UNDER TEN CENTIMETRES that stays as long as it cuts (Erasure's) is neither.
			const bool bSlit = Row.Moment == EMoment::HoldsAPlace && Ask.SizeCm < 10.0f;
			const bool bTall = (Ask.Form == ECataclysmVoidForm::Arm && Ask.LengthCm > 160.0f) || (Ask.Form == ECataclysmVoidForm::Tear && !bSlit)
				|| (Ask.Form == ECataclysmVoidForm::Mouth && Ask.SizeCm > 60.0f);
			TestTrue(*(What + TEXT(": what is tall is gone in 0.6 seconds")), !bTall || Ask.LateSeconds + Ask.Seconds <= 0.601f);
		}
	}
	return true;
}

CATACLYSM_VOID_LOOKS_TEST(FCataclysmVoidLooksGripTest, "Cataclysm.VoidLooks.TwoUnlikeArmsHoldAnEnemyBelowItsWaist")
{
	using namespace CataclysmVoidLooksTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const AActor* User = World->SpawnActor<ACataclysmPlayerCharacter>(FVector(0.0, 0.0, 96.0), FRotator::ZeroRotator);
	const ACataclysmImpCharacter* Enemy = World->SpawnActor<ACataclysmImpCharacter>(FVector(200.0, 0.0, 96.0), FRotator::ZeroRotator);
	const FCataclysmVoidLook* Pinned = RowOf(TEXT("Void_Fist_Movement"), EMoment::Pinned);
	const FCataclysmVoidLook* Slowed = RowOf(TEXT("Void_Whip_Support"), EMoment::Cursed);
	if (!TestTrue(TEXT("set-up: a player and an enemy"), User && Enemy) || !TestTrue(TEXT("set-up: both rows"), Pinned && Slowed))
	{
		return false;
	}
	const double High = Enemy->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() * 2.0;
	for (const FCataclysmVoidLook* Row : {Pinned, Slowed})
	{
		const TArray<FCataclysmVoidFormAsk> Said = SaidBy(*Row, *User, Enemy, 250.0f);
		if (!TestEqual(*FString::Printf(TEXT("%s: two arms"), Row->SkillRow), Said.Num(), 2))
		{
			continue;
		}
		TestTrue(*FString::Printf(TEXT("%s: NO TWO ALIKE"), Row->SkillRow), Said[0].LengthCm > Said[1].LengthCm * 1.2f && Said[0].SizeCm > Said[1].SizeCm * 1.2f);
		const bool bHasHips = Enemy->GetMesh()->GetBoneIndex(TEXT("pelvis")) != INDEX_NONE && Enemy->GetMesh()->GetBoneIndex(TEXT("calf_l")) != INDEX_NONE;
		const FVector Hips = bHasHips ? Enemy->GetMesh()->GetSocketLocation(TEXT("pelvis")) : Enemy->GetActorLocation();
		TestTrue(*FString::Printf(TEXT("%s: the thick one lies round its hips"), Row->SkillRow), Said[0].Toward.Equals(Hips, 0.1));
		if (Enemy->GetMesh()->GetBoneIndex(TEXT("calf_l")) != INDEX_NONE)
		{
			const auto Knee = [&](const TCHAR* Bone) { return FVector::Dist2D(Said[1].Toward, Enemy->GetMesh()->GetSocketLocation(Bone)); };
			TestTrue(*FString::Printf(TEXT("%s: AND THE OTHER ROUND ONE LEG, not the air between them"), Row->SkillRow),
					 FMath::Min(Knee(TEXT("calf_l")), Knee(TEXT("calf_r"))) < 15.0);
		}
		for (const FCataclysmVoidFormAsk& Ask : Said)
		{
			TestTrue(*FString::Printf(TEXT("%s: it lies round the body"), Row->SkillRow), Ask.GripsCm > 0.0f && Ask.GripsCm < Enemy->GetCapsuleComponent()->GetScaledCapsuleRadius());
			TestEqual(*FString::Printf(TEXT("%s: AND STANDS WHERE ITS MATERIAL THINKS"), Row->SkillRow), FVector::Dist2D(Ask.At, Ask.Toward),
					  static_cast<double>(FCataclysmVoidForms::GripsFromCm(Ask.GripsCm, Ask.SizeCm)), 0.1);
			TestTrue(*FString::Printf(TEXT("%s: below the waist"), Row->SkillRow), Ask.LengthCm < High * 0.5);
			TestEqual(*FString::Printf(TEXT("%s: only one that walks on drags it along"), Row->SkillRow), Ask.bGoesAlong, Row == Slowed);
		}
		const ACataclysmModelLook* Shown = FCataclysmVoidForms::Show(*User, Said);
		const UInstancedStaticMeshComponent* Arms = Shown ? Shown->DrawnWith(FCataclysmVoidForms::ModelOf(ECataclysmVoidForm::Arm)) : nullptr;
		if (TestNotNull(TEXT("they are shown"), Arms))
		{
			TestEqual(TEXT("and the material is told both"), Arms->PerInstanceSMCustomData[5], -Said[0].GripsCm - (Row == Slowed ? 1000.0f : 0.0f), 0.01f);
		}
	}
	return true;
}

CATACLYSM_VOID_LOOKS_TEST(FCataclysmVoidLooksStrandTest, "Cataclysm.VoidLooks.AStrandHangsStraightDownFromATurningHand")
{
	using namespace CataclysmVoidLooksTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	ACataclysmPlayerCharacter* User = World->SpawnActor<ACataclysmPlayerCharacter>(FVector(0.0, 0.0, 96.0), FRotator::ZeroRotator);
	USkeletalMeshComponent* Body = User ? User->GetMesh() : nullptr;
	const FName Hand(TEXT("hand_l"));
	if (!TestTrue(TEXT("set-up: the player has a left hand"), Body && Body->DoesSocketExist(Hand)))
	{
		return false;
	}
	FCataclysmVoidFormAsk Ask;
	Ask.Form = ECataclysmVoidForm::Drips;
	Ask.At = Ask.Toward = Body->GetSocketLocation(Hand);
	Ask.LengthCm = 34.0f;
	Ask.SizeCm = 5.0f;
	FCataclysmModelHold Holds;
	Holds.On = Body;
	Holds.Bone = Hand;
	Holds.bKeepsItsDirection = true;
	const ACataclysmModelLook* Shown = FCataclysmVoidForms::Show(*User, MakeArrayView(&Ask, 1), Holds);
	const UInstancedStaticMeshComponent* Strand = Shown ? Shown->DrawnWith(FCataclysmVoidForms::ModelOf(ECataclysmVoidForm::Drips)) : nullptr;
	if (!TestNotNull(TEXT("it is shown"), Strand))
	{
		return false;
	}
	const FVector Before = Body->GetSocketLocation(Hand);
	User->SetActorRotation(FRotator(0.0f, 120.0f, 0.0f));
	const FVector After = Body->GetSocketLocation(Hand);
	TestTrue(TEXT("CONTROL: the hand is somewhere else by now"), !After.Equals(Before, 10.0));
	FTransform Hangs;
	Strand->GetInstanceTransform(0, Hangs, /*bWorldSpace=*/true);
	TestTrue(TEXT("IT IS AT THE HAND"), Hangs.GetLocation().Equals(After, 1.0));
	TestTrue(TEXT("and hangs straight down"), Hangs.GetUnitAxis(EAxis::Z).Equals(FVector::UpVector, 0.01));
	return true;
}

CATACLYSM_VOID_LOOKS_TEST(FCataclysmVoidLooksEnchantmentsTest, "Cataclysm.VoidLooks.EverySkillEnchantmentOfFistAndWhipHasALookOfItsOwn")
{
	using namespace CataclysmVoidLooksTest;
	// WHAT `CataclysmSkillTemplates.cpp` ASKS FOR when such a row is worn. A moment without a row draws nothing and says nothing.
	const TPair<const TCHAR*, EMoment> Asked[] = {
		{TEXT("Void_Fist_Support"), EMoment::HandedOn},	  {TEXT("Void_Fist_Heavy"), EMoment::ThrownOut},	  {TEXT("Void_Fist_Heavy"), EMoment::Dragged},
		{TEXT("Void_Fist_Ultimate"), EMoment::Dragged},	  {TEXT("Void_Fist_Ultimate"), EMoment::Frightens},	  {TEXT("Void_AnyStrike"), EMoment::Mad},
		{TEXT("Void_Whip_Heavy"), EMoment::Cursed},		  {TEXT("Void_Whip_Heavy"), EMoment::HandedOn},		  {TEXT("Void_Whip_Movement"), EMoment::Under},
		{TEXT("Void_Whip_Special"), EMoment::HoldsAPlace}, {TEXT("Void_Whip_Support"), EMoment::HoldsAPlace}, {TEXT("Void_Whip_Ultimate"), EMoment::HoldsAPlace}};
	for (const TPair<const TCHAR*, EMoment>& One : Asked)
	{
		TestNotNull(*FString::Printf(TEXT("%s at moment %d"), One.Key, static_cast<int32>(One.Value)), RowOf(One.Key, One.Value));
	}
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const AActor* User = World->SpawnActor<ACataclysmPlayerCharacter>(FVector(0.0, 0.0, 96.0), FRotator::ZeroRotator);
	const AActor* Enemy = World->SpawnActor<ACataclysmImpCharacter>(FVector(150.0, 0.0, 96.0), FRotator::ZeroRotator);
	const FCataclysmVoidLook* RipAway = RowOf(TEXT("Void_Fist_Special"), EMoment::Hit);
	const FCataclysmVoidLook* Reaches = RowOf(TEXT("Void_Fist_Ultimate"), EMoment::Dragged);
	if (!TestTrue(TEXT("set-up: both and the rows"), User && Enemy && RipAway && Reaches))
	{
		return false;
	}
	FCataclysmVisualPlace Place;
	Place.At = User->GetActorLocation();
	Place.Toward = Enemy->GetActorLocation();
	Place.Body = Enemy;
	const auto Eyes = [&]
	{
		TArray<FCataclysmVoidPart> Parts;
		RipAway->Compose({*User, *World, Place, Enemy->GetRootComponent()}, Parts);
		int32 Count = 0;
		for (const FCataclysmVoidPart& Part : Parts)
		{
			Count += Algo::CountIf(Part.Asks, [](const FCataclysmVoidFormAsk& Ask) { return Ask.Form == ECataclysmVoidForm::Eye; });
		}
		return Count;
	};
	TestEqual(TEXT("CONTROL: Rip Away by itself tears no eye out"), Eyes(), 0);
	Place.bTearsSomethingOut = true;
	TestEqual(TEXT("AND WITH ITS ROW ONE"), Eyes(), 1);
	{
		TArray<FCataclysmVoidPart> Parts;
		RipAway->Compose({*User, *World, Place, Enemy->GetRootComponent()}, Parts);
		const auto Of = [&Parts](ECataclysmVoidForm Form) { return Parts.FindByPredicate([Form](const FCataclysmVoidPart& Part) { return Part.Asks.Num() == 1 && Part.Asks[0].Form == Form; }); };
		const FCataclysmVoidPart* Strip = Of(ECataclysmVoidForm::Threads);
		const FCataclysmVoidPart* Eye = Of(ECataclysmVoidForm::Eye);
		if (TestTrue(TEXT("set-up: a strip, and the eye by itself"), Strip && Eye && Parts.Num() == 2))
		{
			const FCataclysmVoidFormAsk& It = Eye->Asks[0];
			TestTrue(TEXT("**THE EYE IS ABOUT 30 CM WIDE**"), It.SizeCm >= 28.0f && It.SizeCm <= 36.0f);
			TestTrue(TEXT("it comes out of the enemy"), FVector::Dist2D(It.At, Enemy->GetActorLocation()) < 90.0 && It.At.Z > Enemy->GetActorLocation().Z - 40.0);
			TestTrue(TEXT("**AND HANGS FROM THE STRIP'S END ALL THE WAY TO THE HAND**"), Eye->DrawnTo.IsSet() && FVector::Dist(It.At, Strip->Asks[0].At) < 12.0
				&& FVector::Dist(*Eye->DrawnTo, Strip->Asks[0].Toward) < 12.0);
			TestEqual(TEXT("there as the strip is in"), Eye->DrawnAfterSeconds + Eye->DrawnWithinSeconds, Strip->Asks[0].Seconds - FCataclysmVoidForms::ThreadsInBeforeEndSeconds, 0.001f);
			TestTrue(TEXT("its lids have begun to shut by then, so that nothing bright is at the user"), It.Seconds - 0.24f <= Eye->DrawnAfterSeconds + Eye->DrawnWithinSeconds);
			const FVector Turned = FCataclysmVoidForms::EyeLooks(*World, It.At, It.Toward).GetAxisX();
			TestTrue(TEXT("**IT IS TURNED TO THE CAMERA** and not to the enemy"), (Turned | FCataclysmVoidForms::TowardTheCamera(*World)) > 0.5 && Turned.Z > 0.5);
		}
	}

	// WHO IS MAD IS SEEN by the hole and by what falls out of it, for as long as the enemy is mad: the skill ends both.
	const FCataclysmVoidLook* Mad = RowOf(TEXT("Void_AnyStrike"), EMoment::Mad);
	if (TestNotNull(TEXT("set-up: the row of the mad"), Mad))
	{
		TArray<FCataclysmVoidPart> Parts;
		Mad->Compose({*User, *World, Place, Enemy->GetRootComponent()}, Parts);
		if (TestTrue(TEXT("a hole and drops, on one head"), Parts.Num() == 1 && Parts[0].Asks.Num() == 2 && Parts[0].Holds.On))
		{
			const FCataclysmVoidFormAsk& Hole = Parts[0].Asks[0];
			const FCataclysmVoidFormAsk& Drops = Parts[0].Asks[1];
			TestTrue(TEXT("**THE HOLE OF AN EYE**, 20 cm wide at least"), Hole.Form == ECataclysmVoidForm::Tear && Hole.bOfAnEye && Hole.SizeCm >= 20.0f);
			TestTrue(TEXT("**AND DROPS FALL OUT OF IT**"), Drops.Form == ECataclysmVoidForm::Drips && Drops.bFalls && FVector::Dist(Drops.At, Hole.At) < Hole.SizeCm);
			TestTrue(TEXT("down to the floor"), Drops.LengthCm > 30.0f && Drops.LengthCm < 400.0f);
			TestTrue(TEXT("both until they are ended"), Hole.Seconds == 0.0f && Drops.Seconds == 0.0f);
		}
	}

	// SWALLOW'S ARM GOES TO WHERE THE ENEMY STOOD, which is where the place begins, and not to where it is by now.
	Place.At = FVector(800.0, 0.0, 96.0);
	TArray<FCataclysmVoidPart> Reached;
	Reaches->Compose({*User, *World, Place, Enemy->GetRootComponent()}, Reached);
	TestTrue(TEXT("Swallow's arm reaches to where it stood"), Reached.Num() == 1 && Reached[0].Asks.Num() == 1 && Reached[0].Asks[0].Toward.Equals(Place.At, 1.0)
		&& FVector::Dist2D(Reached[0].Asks[0].At, User->GetActorLocation()) < 150.0);
	return true;
}

CATACLYSM_VOID_LOOKS_TEST(FCataclysmVoidLooksAreaTest, "Cataclysm.VoidLooks.WhatIsDrawnGrowsWithTheArea")
{
	using namespace CataclysmVoidLooksTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const AActor* User = World->SpawnActor<ACataclysmPlayerCharacter>(FVector(0.0, 0.0, 96.0), FRotator::ZeroRotator);
	if (!TestNotNull(TEXT("set-up: a player"), User))
	{
		return false;
	}
	/** How far from the user a form begins, on average along the floor, when a strike has this radius. */
	const auto Round = [User](const FCataclysmVoidLook& Row, float RadiusCm)
	{
		const TArray<FCataclysmVoidFormAsk> Said = SaidBy(Row, *User, nullptr, RadiusCm);
		double Sum = 0.0;
		for (const FCataclysmVoidFormAsk& Ask : Said)
		{
			Sum += FVector::Dist2D(Ask.At, User->GetActorLocation());
		}
		return Said.IsEmpty() ? 0.0 : Sum / Said.Num();
	};
	const TPair<const TCHAR*, EMoment> Rings[] = {{TEXT("Void_Whip_Ultimate"), EMoment::Way}, {TEXT("Void_Whip_Special"), EMoment::Arrive},
												  {TEXT("Void_AnyStrike"), EMoment::HalfRound}, {TEXT("Void_AnyStrike"), EMoment::AllRound},
												  {TEXT("Void_Whip_Special"), EMoment::HoldsAPlace}};
	for (const TPair<const TCHAR*, EMoment>& Ring : Rings)
	{
		const FCataclysmVoidLook* Row = RowOf(Ring.Key, Ring.Value);
		if (!TestNotNull(Ring.Key, Row))
		{
			continue;
		}
		const double Once = Round(*Row, 400.0f);
		TestTrue(*FString::Printf(TEXT("%s: it stands in a ring"), Ring.Key), Once > 100.0);
		TestEqual(*FString::Printf(TEXT("%s: half as wide again at 150 percent"), Ring.Key), Round(*Row, 600.0f), Once * 1.5, 1.0);
		TestEqual(*FString::Printf(TEXT("%s: and twice as wide at 200"), Ring.Key), Round(*Row, 800.0f), Once * 2.0, 1.0);
	}
	// AND AN AURA'S ARMS COME UP INSIDE ITS CIRCLE, never beyond it.
	if (const FCataclysmVoidLook* Row = RowOf(TEXT("Void_Whip_Support"), EMoment::While); TestNotNull(TEXT("Grasping Dark"), Row))
	{
		double Farthest = 0.0;
		for (int32 Time = 0; Time < 40; ++Time)
		{
			for (const FCataclysmVoidFormAsk& Ask : SaidBy(*Row, *User, nullptr, 500.0f))
			{
				Farthest = FMath::Max(Farthest, FVector::Dist2D(Ask.At, User->GetActorLocation()));
			}
		}
		TestTrue(*FString::Printf(TEXT("the farthest of two hundred arms stands %.0f cm away, inside the 500 and near its edge"), Farthest),
				 Farthest <= 500.0 && Farthest > 400.0);
	}
	return true;
}

CATACLYSM_VOID_LOOKS_TEST(FCataclysmVoidLooksRingTest, "Cataclysm.VoidLooks.ARingComesUpWhereTheBodyIsAndEndsWithIt")
{
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	AActor* Body = World->SpawnActor<ACataclysmImpCharacter>(FVector(0.0, 0.0, 100.0), FRotator::ZeroRotator);
	if (!TestNotNull(TEXT("set-up: a body"), Body))
	{
		return false;
	}
	const TSharedRef<TArray<FVector>> Shown = MakeShared<TArray<FVector>>();
	const TSharedRef<TArray<FVector>> AtAPlace = MakeShared<TArray<FVector>>();
	const TWeakObjectPtr<ACataclysmModelRing> Ring =
		ACataclysmModelRing::Begin(*World, Body->GetRootComponent(), FVector::ZeroVector, 0.5f, [Shown](const FVector& At) { Shown->Add(At); });
	const FVector Place(700.0, 50.0, 20.0);
	const TWeakObjectPtr<ACataclysmModelRing> Stays = ACataclysmModelRing::Begin(*World, nullptr, Place, 0.5f, [AtAPlace](const FVector& At) { AtAPlace->Add(At); });
	if (!TestTrue(TEXT("both began"), Ring.IsValid() && Stays.IsValid()))
	{
		return false;
	}
	TestEqual(TEXT("the first come up at once"), Shown->Num(), 1);
	Body->SetActorLocation(FVector(400.0, 0.0, 100.0));
	CataclysmTestWorld::RunClock(World, 0.6f);
	TestEqual(TEXT("half a second later the next"), Shown->Num(), 2);
	TestTrue(TEXT("WHERE THE BODY IS BY THEN"), Shown->Last().Equals(Body->GetActorLocation(), 1.0) && !Shown->Last().Equals((*Shown)[0], 100.0));
	TestTrue(TEXT("one at a place comes up at that place each time"), AtAPlace->Num() == 2 && AtAPlace->Last().Equals(Place, 0.1));
	Body->Destroy();
	CataclysmTestWorld::RunClock(World, 0.6f);
	TestFalse(TEXT("it ends when its body is gone"), Ring.IsValid());
	TestEqual(TEXT("and showed nothing more"), Shown->Num(), 2);
	TestTrue(TEXT("CONTROL: the one at a place goes on"), Stays.IsValid() && AtAPlace->Num() == 3);
	const FVector Next(-300.0, 250.0, 20.0);
	FCataclysmSkillVisuals::MoveStanding({TWeakObjectPtr<UObject>(Stays.Get())}, Next);
	CataclysmTestWorld::RunClock(World, 0.5f);
	TestTrue(TEXT("AND COMES UP WHERE IT WAS MOVED TO"), AtAPlace->Num() == 4 && AtAPlace->Last().Equals(Next, 0.1));
	ACataclysmModelLook::EndWithTheFloor(*World);
	TestFalse(TEXT("until the floor is left"), Stays.IsValid());
	return true;
}

CATACLYSM_VOID_LOOKS_TEST(FCataclysmVoidLooksEndTest, "Cataclysm.VoidLooks.AMouthInEachPalmEndsTogetherAndAnothersLookIsLeftAlone")
{
	using namespace CataclysmVoidLooksTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	ACataclysmPlayerCharacter* User = World->SpawnActor<ACataclysmPlayerCharacter>(FVector(0.0, 0.0, 96.0), FRotator::ZeroRotator);
	if (!TestNotNull(TEXT("set-up: a player"), User))
	{
		return false;
	}
	FCataclysmVisualPlace Place;
	Place.At = Place.Toward = User->GetActorLocation();
	Place.Body = User;
	const FName Appetite(TEXT("Void_Fist_Support"));
	const FCataclysmOtherLook& Look = FCataclysmVoidLooks::Look;
	TestTrue(TEXT("Appetite has a look while it lasts"), Look.Has(Appetite, EMoment::While));
	TestFalse(TEXT("CONTROL: and none as it arrives"), Look.Has(Appetite, EMoment::Arrive));
	AActor* First = Look.Begin(*User, Appetite, EMoment::While, TEXT("Void"), Place, User->GetRootComponent());
	const ACataclysmModelLook* Right = Cast<ACataclysmModelLook>(First);
	if (!TestNotNull(TEXT("it is shown"), Right) || !TestEqual(TEXT("and the other hand's belongs to it"), Right->Children.Num(), 1))
	{
		return false;
	}
	const ACataclysmModelLook* Left = Cast<ACataclysmModelLook>(Right->Children[0]);
	TestTrue(TEXT("they are in different places"), Left && !Left->GetActorLocation().Equals(Right->GetActorLocation(), 10.0));
	TestFalse(TEXT("CONTROL: neither is ending"), Right->IsEnding() || (Left && Left->IsEnding()));
	TestTrue(TEXT("it is ended"), Look.End(*First));
	TestTrue(TEXT("both close"), Right->IsEnding() && Left && Left->IsEnding());
	ACataclysmImpCharacter* Other = World->SpawnActor<ACataclysmImpCharacter>(FVector(900.0, 0.0, 96.0), FRotator::ZeroRotator);
	TestTrue(TEXT("AN ACTOR OF ANOTHER KIND IS NOT ITS OWN"), Other && !Look.End(*Other));
	return true;
}

CATACLYSM_VOID_LOOKS_TEST(FCataclysmVoidLooksMostTest, "Cataclysm.VoidLooks.AtMostTwelveEnemiesWearOneAndTheOldestClosesFirst")
{
	using namespace CataclysmVoidLooksTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const AActor* User = World->SpawnActor<ACataclysmPlayerCharacter>(FVector(0.0, 0.0, 96.0), FRotator::ZeroRotator);
	const FCataclysmOtherLook& Look = FCataclysmVoidLooks::Look;
	const auto Wound = [&](int32 Index) -> ACataclysmModelLook*
	{
		ACataclysmImpCharacter* Enemy = World->SpawnActor<ACataclysmImpCharacter>(FVector(300.0 * Index, 900.0, 96.0), FRotator::ZeroRotator);
		if (!Enemy)
		{
			return nullptr;
		}
		FCataclysmVisualPlace Place;
		Place.At = Place.Toward = Enemy->GetActorLocation();
		Place.Body = Enemy;
		return Cast<ACataclysmModelLook>(Look.Begin(*User, TEXT("Void_Fist_Heavy"), EMoment::Wound, TEXT("Void"), Place, Enemy->GetRootComponent()));
	};
	CataclysmTestWorld::RunClock(World, 0.05f);
	TArray<ACataclysmModelLook*> Worn;
	for (int32 Index = 0; Index < ACataclysmModelLook::MostEnemies; ++Index)
	{
		Worn.Add(Wound(Index));
		if (!TestNotNull(TEXT("twelve in one frame are shown"), Worn.Last()))
		{
			return false;
		}
	}
	TestNull(TEXT("THE THIRTEENTH OF THE SAME FRAME IS LEFT OUT"), Wound(12));
	TestFalse(TEXT("and takes nobody's place"), Worn[0]->IsEnding());
	CataclysmTestWorld::RunClock(World, 0.05f);
	TestNotNull(TEXT("one of a later frame is shown"), Wound(13));
	TestTrue(TEXT("the oldest closes for it"), Worn[0]->IsEnding());
	TestFalse(TEXT("and only that one"), Worn[1]->IsEnding());
	return true;
}

CATACLYSM_VOID_LOOKS_TEST(FCataclysmVoidLooksSinkTest, "Cataclysm.VoidLooks.DraggedUnderPullsACopyOfTheUserThroughTheFloor")
{
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const FVector Stood(0.0, 0.0, 96.0);
	ACataclysmPlayerCharacter* Player = World->SpawnActor<ACataclysmPlayerCharacter>(Stood, FRotator::ZeroRotator);
	if (!TestTrue(TEXT("set-up: the player wears a mesh"), Player && Player->GetMesh() && Player->GetMesh()->GetSkeletalMeshAsset()))
	{
		return false;
	}
	TestTrue(TEXT("it is Dragged Under's"), FCataclysmSkillBodies::SinksAway(TEXT("Void_Whip_Movement")));
	TestFalse(TEXT("and not Ashwalk's"), FCataclysmSkillBodies::SinksAway(TEXT("Demonic_Dagger_Movement")));
	const TWeakObjectPtr<AActor> Copy = FCataclysmSkillBodies::SinkAway(*Player, Stood);
	const UPoseableMeshComponent* Look = Copy.IsValid() ? Copy->FindComponentByClass<UPoseableMeshComponent>() : nullptr;
	if (!TestNotNull(TEXT("A COPY OF THE BODY STAYS"), Look))
	{
		return false;
	}
	TestTrue(TEXT("in the player's own look"), Look->GetMaterial(0) == Player->GetMesh()->GetMaterial(0));
	TestEqual(TEXT("where the player stood"), Copy->GetActorLocation(), Stood, 0.1f);
	CataclysmTestWorld::RunClock(World, 0.25f);
	if (!TestTrue(TEXT("it is still there half way"), Copy.IsValid()))
	{
		return false;
	}
	const double Half = Copy->GetActorLocation().Z;
	TestTrue(TEXT("and lower"), Half < Stood.Z - 20.0);
	CataclysmTestWorld::RunClock(World, 0.15f);
	TestTrue(TEXT("IT GOES DOWN FASTER AND FASTER"), Copy.IsValid() && Half - Copy->GetActorLocation().Z > (Stood.Z - Half) * 0.15 / 0.25);
	CataclysmTestWorld::RunClock(World, 0.3f);
	TestFalse(TEXT("and is gone within half a second"), Copy.IsValid());
	TestEqual(TEXT("THE PLAYER IS NOT MOVED BY IT"), Player->GetActorLocation(), Stood, 0.1f);
	return true;
}

CATACLYSM_VOID_LOOKS_TEST(FCataclysmVoidLooksSlimeTest, "Cataclysm.VoidLooks.BlackSlimeIsOnTheHandsOnlyWhileTheSkillRuns")
{
	using namespace CataclysmVoidLooksTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	ACataclysmPlayerCharacter* User = World->SpawnActor<ACataclysmPlayerCharacter>(FVector(0.0, 0.0, 96.0), FRotator::ZeroRotator);
	USkeletalMeshComponent* Body = User ? User->GetMesh() : nullptr;
	if (!TestTrue(TEXT("set-up: the player wears a mesh"), Body && Body->GetSkeletalMeshAsset()))
	{
		return false;
	}
	for (const FCataclysmVoidSlimeRow& Row : FCataclysmVoidSlime::Rows())
	{
		TestTrue(*FString::Printf(TEXT("%s is a designed skill"), Row.SkillRow), CataclysmTestLooks::IsADesignedName(Row.SkillRow));
		TestTrue(*FString::Printf(TEXT("%s: its material is loaded ahead"), Row.SkillRow),
				 FCataclysmVoidLooks::Look.FilesOf(FName(Row.SkillRow)).Contains(FCataclysmVoidSlime::Material));
		// ONE WITHOUT A TIME ENDS WITH FORMS, so there have to be forms.
		TestTrue(*FString::Printf(TEXT("%s: something ends it"), Row.SkillRow), Row.Seconds > 0.0f || RowOf(Row.SkillRow, Row.Moment));
	}
	const auto Told = [Body](const TCHAR* Name)
	{
		UMaterialInstanceDynamic* Paint = Cast<UMaterialInstanceDynamic>(Body->GetOverlayMaterial());
		return Paint ? Paint->K2_GetScalarParameterValue(Name) : -1.0f;
	};
	const FCataclysmOtherLook& Look = FCataclysmVoidLooks::Look;
	FCataclysmVisualPlace Place;
	Place.At = Place.Toward = User->GetActorLocation();
	Place.Body = User;
	CataclysmTestWorld::RunClock(World, 0.1f);

	// APPETITE LASTS, and its slime with it.
	const FName Appetite(TEXT("Void_Fist_Support"));
	AActor* Lasting = Look.Begin(*User, Appetite, EMoment::While, TEXT("Void"), Place, User->GetRootComponent());
	if (!TestNotNull(TEXT("Appetite is shown"), Lasting) || !TestTrue(TEXT("BLACK SLIME LIES ON THE BODY"), UCataclysmBodyLayers::Has(*Body, Appetite)))
	{
		return false;
	}
	TestTrue(TEXT("on both hands"), Told(TEXT("ReachR")) > 0.0f && Told(TEXT("ReachL")) > 0.0f);
	TestTrue(TEXT("and no further than the forearms"), Told(TEXT("ReachR")) < 40.0f && Told(TEXT("ReachL")) < 40.0f);
	CataclysmTestWorld::RunClock(World, 3.0f);
	TestTrue(TEXT("it is still there three seconds later"), UCataclysmBodyLayers::Has(*Body, Appetite));
	TestTrue(TEXT("Appetite is ended"), Look.End(*Lasting));
	CataclysmTestWorld::RunClock(World, FCataclysmVoidSlime::GoesSeconds * 0.5f);
	TestTrue(TEXT("it draws back"), UCataclysmBodyLayers::Has(*Body, Appetite));
	CataclysmTestWorld::RunClock(World, FCataclysmVoidSlime::GoesSeconds);
	TestFalse(TEXT("AND IS GONE"), UCataclysmBodyLayers::Has(*Body, Appetite));

	// ONE HAND STRIKES WITH BECKON: the left one's is on the left.
	const FName Beckon(TEXT("Void_Fist_Heavy"));
	Place.Toward = Place.At + FVector(500.0, 0.0, 0.0);
	Place.bMirrored = true;
	Look.Play(*User, Beckon, EMoment::Way, TEXT("Void"), Place);
	TestTrue(TEXT("Beckon by the left hand is on the left only"), Told(TEXT("ReachL")) > 0.0f && Told(TEXT("ReachR")) == 0.0f);
	// USED AGAIN BEFORE IT IS GONE it stays its whole time again.
	CataclysmTestWorld::RunClock(World, 0.7f);
	Look.Play(*User, Beckon, EMoment::Way, TEXT("Void"), Place);
	CataclysmTestWorld::RunClock(World, 0.7f);
	TestTrue(TEXT("used again it is there for its whole time again"), UCataclysmBodyLayers::Has(*Body, Beckon));
	CataclysmTestWorld::RunClock(World, 0.6f);
	TestFalse(TEXT("and goes by itself"), UCataclysmBodyLayers::Has(*Body, Beckon));

	// A TRAP THAT CASTS IT leaves the player's hands alone.
	Place.bFromADevice = true;
	Look.Play(*User, Beckon, EMoment::Way, TEXT("Void"), Place);
	TestFalse(TEXT("A TRAP'S BECKON PUTS NOTHING ON THE PLAYER"), UCataclysmBodyLayers::Has(*Body, Beckon));
	return true;
}

CATACLYSM_VOID_LOOKS_TEST(FCataclysmVoidLooksSwallowsTest, "Cataclysm.VoidLooks.WhatAMouthSwallowsIsGoneAndOneThatLivesIsNot")
{
	using namespace CataclysmVoidLooksTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const FVector Stood(0.0, 0.0, 96.0);
	ACataclysmPlayerCharacter* User = World->SpawnActor<ACataclysmPlayerCharacter>(Stood, FRotator::ZeroRotator);
	ACataclysmImpCharacter* Dead = World->SpawnActor<ACataclysmImpCharacter>(FVector(400.0, 0.0, 96.0), FRotator::ZeroRotator);
	ACataclysmImpCharacter* Lives = World->SpawnActor<ACataclysmImpCharacter>(FVector(-400.0, 0.0, 96.0), FRotator::ZeroRotator);
	UAbilitySystemComponent* Its = UCataclysmTargeting::AbilitySystemOf(Dead);
	if (!TestNotNull(TEXT("set-up: a player"), User) || !TestNotNull(TEXT("set-up: an enemy with abilities"), Its) || !TestNotNull(TEXT("set-up: another"), Lives))
	{
		return false;
	}
	const FName Swallows(TEXT("Void_Fist_Support"));
	const FCataclysmOtherLook& Look = FCataclysmVoidLooks::Look;
	FCataclysmVisualPlace Place;
	Its->AddLooseGameplayTag(UCataclysmSkillEffects::DeadTag());
	for (ACataclysmImpCharacter* Enemy : {Dead, Lives})
	{
		Place.At = Enemy->GetActorLocation();
		Place.Toward = Stood;
		Place.Body = Enemy;
		Look.Play(*User, Swallows, EMoment::Eaten, TEXT("Void"), Place);
	}
	TestFalse(TEXT("CONTROL: it is seen until the teeth meet"), Dead->IsHidden());
	CataclysmTestWorld::RunClock(World, 0.5f);
	TestTrue(TEXT("WHAT IS SWALLOWED IS GONE"), Dead->IsHidden());
	TestFalse(TEXT("and one that lives is not"), Lives->IsHidden());
	return true;
}

#undef CATACLYSM_VOID_LOOKS_TEST

#endif // WITH_AUTOMATION_TESTS
