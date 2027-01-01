// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmReadyAssets.h"
#include "AbilitySystem/CataclysmSkillMovements.h"
#include "AbilitySystem/CataclysmSkillVisuals.h"
#include "AbilitySystem/CataclysmSwingBand.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "Misc/ScopeExit.h"
#include "NiagaraComponent.h"
#include "NiagaraSystem.h"
#include "Tests/CataclysmTestSkip.h"
#include "Tests/CataclysmTestWorld.h"

/** The band of a weapon's swing, 2026-12-31. How it looks is judged in pictures; what is drawn and where the blade is, in `tools/tests/test_swing_bands.py`.
 *  HERE: by which clock it is shown, which skill's movement shows which, and that it is gone and turns no more with the body. */
#define CATACLYSM_SWING_BAND_TEST(TestClass, TestName) \
	IMPLEMENT_SIMPLE_AUTOMATION_TEST(TestClass, TestName, EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter) \
	bool TestClass::RunTest(const FString&)

CATACLYSM_SWING_BAND_TEST(FCataclysmSwingBandClockTest, "Cataclysm.SwingBand.ItsTimeIsTheClipsWhileTheBladeIsFastAndTheWorldsAfter")
{
	constexpr float Picture = 1.0f / 60.0f;
	TestTrue(TEXT("there are bands"), FCataclysmSwingBand::All().Num() > 0);
	for (const FCataclysmSwingBand& Band : FCataclysmSwingBand::All())
	{
		const float Fast = Band.EndsAt - Band.BeginsAt;
		TestTrue(TEXT("its blade is fast for a while, and for less than the band is seen"), Fast > 0.05f && Fast < FCataclysmSwingBand::LastsSeconds);
		// THE SHEET'S CLOCK, WITH NO TIP TO READ: the front is the clip's own tip, and the time is the clip's.
		const auto ByTheClip = [&Band](float Before, float ClipSeconds, float DeltaSeconds) {
			return Band.SecondsAfter(Before, ClipSeconds, DeltaSeconds, Band.FrontAfter(0.0f, ClipSeconds, -1.0f));
		};
		TestEqual(TEXT("before the blade is fast nothing has begun"), ByTheClip(0.0f, Band.BeginsAt - 0.05f, Picture), 0.0f);
		TestEqual(TEXT("while it is fast, the band's time is the clip's"), ByTheClip(0.0f, Band.BeginsAt + 0.04f, Picture), 0.04f, 0.0005f);
		TestEqual(TEXT("AND NEVER GOES BACK"), ByTheClip(0.06f, Band.BeginsAt + 0.02f, Picture), 0.06f, 0.0001f);
		TestEqual(TEXT("IN THE PICTURE IN WHICH THE CLIP PASSES THE FAST PART'S END the band is at that end, whatever its front has reached"),
				  Band.SecondsAfter(0.05f, Band.EndsAt + 0.01f, Picture, 0.4f), Fast, 0.0001f);
		TestEqual(TEXT("after it, the world's"), ByTheClip(Fast, Band.EndsAt + 0.2f, 0.02f), Fast + 0.02f, 0.0001f);
		TestEqual(TEXT("and so when the clip was broken off"), ByTheClip(0.03f, -1.0f, 0.02f), 0.05f, 0.0001f);

		// THE FRONT IS WHERE THE WEAPON'S TIP IS SEEN (ruled 2026-12-31), and the clip's own tip only when none can be read.
		TestEqual(TEXT("the clip's tip has made none of its turn when the fast part begins"), Band.ShareAt(0.0f), 0.0f, 0.0001f);
		TestEqual(TEXT("and all of it at its end"), Band.ShareAt(Fast), 1.0f, 0.0001f);
		for (const float Seconds : {0.02f, 0.05f, 0.09f, 0.13f})
		{
			TestEqual(TEXT("the time at which the clip's tip is somewhere is the other way round"), Band.SecondsAtShare(Band.ShareAt(Seconds)), Seconds, 0.0005f);
		}
		const float Clips = Band.ShareAt(0.05f);
		TestEqual(TEXT("no tip to read: the clip's"), Band.FrontAfter(0.0f, Band.BeginsAt + 0.05f, -1.0f), Clips, 0.0001f);
		TestEqual(TEXT("A BLADE THAT IS STILL BLENDING IN LAGS ITS CLIP, and the front is at the blade"), Band.FrontAfter(0.0f, Band.BeginsAt + 0.05f, 0.5f * Clips),
				  0.5f * Clips, 0.0001f);
		TestEqual(TEXT("and the sheet's moment is the one drawn with its front there"),
				  Band.SecondsAfter(0.0f, Band.BeginsAt + 0.05f, Picture, 0.5f * Clips), Band.SecondsAtShare(0.5f * Clips), 0.0001f);
		TestTrue(TEXT("which is an earlier one than the clip's time"), Band.SecondsAtShare(0.5f * Clips) < 0.05f);
		TestEqual(TEXT("a reading far ahead of the clip is the weapon lying across the body before the stroke: held near the clip's"),
				  Band.FrontAfter(0.0f, Band.BeginsAt + 0.01f, 0.9f), Band.ShareAt(0.01f) + FCataclysmSwingBand::LeadsTheClipAtMost, 0.0001f);
		TestEqual(TEXT("it never goes back"), Band.FrontAfter(0.6f, Band.BeginsAt + 0.05f, 0.2f), 0.6f, 0.0001f);
		TestEqual(TEXT("nor beyond the strip's end"), Band.FrontAfter(0.0f, Band.EndsAt, 1.4f), 1.0f, 0.0001f);
		TestEqual(TEXT("and before the fast part it has not begun, wherever the weapon is held"), Band.FrontAfter(0.0f, Band.BeginsAt - 0.02f, 0.5f), 0.0f, 0.0001f);
		TestEqual(TEXT("nor does it move when the clip was broken off"), Band.FrontAfter(0.3f, -1.0f, 0.8f), 0.3f, 0.0001f);

		// THE TIP'S ANGLE FROM ABOVE, in the strip's own space: +Y ahead, +X the left.
		const auto TipAt = [&Band](float OfTheTurn) {
			const float Radians = FMath::DegreesToRadians(Band.FromDeg + OfTheTurn * Band.TurnsDeg);
			return FVector(145.0 * FMath::Sin(Radians), 145.0 * FMath::Cos(Radians), 120.0);
		};
		for (const float OfTheTurn : {0.0f, 0.25f, 0.7f, 1.0f})
		{
			TestEqual(TEXT("a tip that far round has made that much of the turn"), Band.ShareOfTip(TipAt(OfTheTurn)), OfTheTurn, 0.001f);
		}
		TestTrue(TEXT("before the beginning it is below nought, with no jump"), Band.ShareOfTip(TipAt(-0.1f)) < 0.0f && Band.ShareOfTip(TipAt(-0.1f)) > -0.2f);
		TestTrue(TEXT("and beyond the end above one"), Band.ShareOfTip(TipAt(1.1f)) > 1.0f && Band.ShareOfTip(TipAt(1.1f)) < 1.2f);

		// GONE WITHIN 0.35 S OF THE WORLD'S TIME, at the speed the clip was made at and at the fastest an attack plays it (two and a half times).
		for (const float Rate : {1.0f, 1.7f, 2.5f})
		{
			float Clip = Band.BeginsAt;
			float Seconds = 0.0f;
			float Front = 0.0f;
			float World = 0.0f;
			while (Seconds < FCataclysmSwingBand::LastsSeconds && World < 1.0f)
			{
				Clip += Rate * Picture;
				World += Picture;
				Front = Band.FrontAfter(Front, Clip, -1.0f);
				Seconds = Band.SecondsAfter(Seconds, Clip, Picture, Front);
			}
			TestTrue(FString::Printf(TEXT("%s at %.1f times is gone after %.3f s"), Band.Name, Rate, World), World <= 0.35f);
			TestTrue(TEXT("and a faster attack's band is gone no later"), Rate <= 1.0f || World < FCataclysmSwingBand::LastsSeconds);
		}
	}
	const FCataclysmSwingBand& Any = FCataclysmSwingBand::All()[0];
	const float Step = FCataclysmSwingBand::LastsSeconds / FCataclysmSwingBand::Moments;
	TestEqual(TEXT("WHILE THE FRONT RUNS ONE MOMENT IS SHOWN, not two mixed"), Any.CellShownAt(2.4f * Step), 1.0f, 0.0001f);
	TestEqual(TEXT("the nearer one"), Any.CellShownAt(2.6f * Step), 2.0f, 0.0001f);
	TestEqual(TEXT("and after the blade what thins is mixed"), Any.CellShownAt(Any.EndsAt - Any.BeginsAt + 3.4f * Step),
			  FCataclysmSwingBand::CellAt(Any.EndsAt - Any.BeginsAt + 3.4f * Step), 0.0001f);
	TestEqual(TEXT("the first moment of the sheet shows one step after the beginning"),
			  FCataclysmSwingBand::CellAt(FCataclysmSwingBand::LastsSeconds / FCataclysmSwingBand::Moments), 0.0f, 0.0001f);
	TestEqual(TEXT("and the last, which is empty, when it is taken away"), FCataclysmSwingBand::CellAt(FCataclysmSwingBand::LastsSeconds),
			  static_cast<float>(FCataclysmSwingBand::Moments - 1), 0.0001f);
	return true;
}

CATACLYSM_SWING_BAND_TEST(FCataclysmSwingBandRowsTest, "Cataclysm.SwingBand.EveryLookIsOfAClipItsSkillPlaysAndItsFilesAreLoadedAhead")
{
	TestTrue(TEXT("there are looks"), FCataclysmSwingLook::All().Num() > 0);
	for (const FCataclysmSwingLook& Look : FCataclysmSwingLook::All())
	{
		const FName Skill(Look.SkillRow);
		const FCataclysmSwingBand* const Band = FCataclysmSwingBand::Named(Look.Band);
		if (!TestNotNull(FString::Printf(TEXT("%s names a band that is measured"), Look.Band), Band))
		{
			continue;
		}
		const bool bPlaysIt = FCataclysmSkillMovements::Table().ContainsByPredicate([&](const FCataclysmSkillMovement& Movement) {
			return Skill == FName(Movement.SkillRow) && FCString::Stricmp(Movement.Path, Band->Clip) == 0;
		});
		TestTrue(FString::Printf(TEXT("%s plays %s"), Look.SkillRow, Band->Clip), bPlaysIt);
		TestTrue(TEXT("it is found by its skill and its clip"), FCataclysmSwingLook::Find(Skill, Band->Clip) == &Look);
		TestNull(TEXT("and not by another skill's"), FCataclysmSwingLook::Find(TEXT("War_Sword_Heavy"), Band->Clip));
		const TArray<FString> Ahead = FCataclysmSkillVisuals::FilesOf(MakeArrayView(&Skill, 1));
		TestTrue(TEXT("its strip and its material are among the files loaded ahead"), Ahead.Contains(Look.Strip) && Ahead.Contains(Look.Material));
		TestTrue(TEXT("and so is what flies off it"), Ahead.Contains(Look.Flecks));
	}
	TestNull(TEXT("no clip, no look"), FCataclysmSwingLook::Find(TEXT("War_Sword_Basic"), nullptr));
	return true;
}

CATACLYSM_SWING_BAND_TEST(FCataclysmSwingBandShownTest, "Cataclysm.SwingBand.APlayersCutShowsItsBandWhichLiesInTheWorldAfterTheBladeAndIsGone")
{
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("set-up: a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	ACataclysmPlayerCharacter* Player = World->SpawnActor<ACataclysmPlayerCharacter>();
	if (!TestNotNull(TEXT("set-up: a player"), Player))
	{
		return false;
	}
	const FName Skill(TEXT("War_Sword_Basic"));
	FCataclysmReadyAssets::LoadAhead(FCataclysmSkillVisuals::FilesOf(MakeArrayView(&Skill, 1)), /*bWait=*/true);
	const FCataclysmSkillVisuals::FScopedTestAnswer EveryEffectLoads(true);
	TInlineComponentArray<UCataclysmSwingBandComponent*> Bands(Player);
	TestEqual(TEXT("a player has two, so that one still thinning is not cut off"), Bands.Num(), 2);
	const auto Shown = [&Bands]() { return Bands.FilterByPredicate([](const UCataclysmSwingBandComponent* Band) { return Band->ShowsABand(); }); };
	TestEqual(TEXT("and none is seen before a blow"), Shown().Num(), 0);
	TestFalse(TEXT("nor is it drawn"), Bands.Num() == 2 && (Bands[0]->IsVisible() || Bands[1]->IsVisible()));

	const UAnimInstance* Body = Player->GetMesh() ? Player->GetMesh()->GetAnimInstance() : nullptr;
	if (Bands.Num() != 2 || !Body || !FCataclysmSkillMovements::HasOwn(Skill) || !Player->PlaySkillMovement(Skill, ECataclysmMovementPart::Start, 0.5f))
	{
		CataclysmTestSkip::ReportSkippedHalf(*this, TEXT("the Sword's clips or the Mannequin are not here"));
		return true;
	}
	if (!TestEqual(TEXT("THE CUT SHOWS ITS BAND, from the moment the movement begins"), Shown().Num(), 1))
	{
		return false;
	}
	UCataclysmSwingBandComponent* const First = Shown()[0];
	const FCataclysmSwingBand* const Band = First->ShownBand();
	const FCataclysmSwingLook* const Look = FCataclysmSwingLook::Find(Skill, Band->Clip);
	TestTrue(TEXT("it wears the strip measured from its clip"), Look && First->GetStaticMesh() && First->GetStaticMesh()->GetPathName() == Look->Strip);
	TestTrue(TEXT("it is drawn and ticks"), First->IsVisible() && First->IsComponentTickEnabled());
	TestTrue(TEXT("on the body, in the body's own space"), First->GetAttachParent() == Player->GetMesh() && !First->LiesInTheWorld());

	// THIS EDITOR'S BODY DOES NOT MOVE, so where the tip is seen is said here, as `SeenShare` would read it from a weapon.
	First->AdvanceSeeing(Band->BeginsAt + 0.01f, 1.0f / 60.0f, -1.0f);
	TestTrue(TEXT("nothing flies off it before its front is there"), !First->HasThrownItsFlecks() && !First->FlecksThrown());
	First->AdvanceSeeing(Band->BeginsAt + 0.05f, 1.0f / 60.0f, -1.0f);
	TestEqual(TEXT("with no tip to read it goes by the clip"), First->ShownSeconds(), 0.05f, 0.0005f);
	TestEqual(TEXT("its front where the clip's tip is"), First->ShownFront(), Band->ShareAt(0.05f), 0.0001f);
	TestFalse(TEXT("and with the body"), First->LiesInTheWorld());
	First->AdvanceSeeing(Band->BeginsAt + 0.06f, 1.0f / 60.0f, Band->ShareAt(0.05f) + 0.05f);
	TestEqual(TEXT("WITH A TIP TO READ ITS FRONT IS WHERE THE TIP IS SEEN, not where the clip's time says"), First->ShownFront(), Band->ShareAt(0.05f) + 0.05f, 0.0001f);
	// WHAT THE COMPONENT SAYS IT THREW: this editor has no renderer, and the engine hangs no effect on anything without one.
	if (TestTrue(TEXT("THE FLECKS ARE THROWN, on the strip"), First->HasThrownItsFlecks() && First->FlecksThrown()) && Look)
	{
		TestEqual(TEXT("this look's"), First->FlecksThrown()->GetPathName(), FString(Look->Flecks));
		TestEqual(TEXT("at the height this cut's band runs"), static_cast<float>(First->FlecksThrownAt().Z), Look->FlecksHighCm, 0.01f);
		TestEqual(TEXT("AS WIDE AS THE BAND, whatever the skill's reach"), static_cast<float>(First->FlecksThrownScale().X), 1.0f, 0.0001f);
		TestEqual(TEXT("left and right changed for the cut from the left, and nothing turned over"),
				  static_cast<float>(First->FlecksThrownScale().Y), Look->bFromTheLeft ? -1.0f : 1.0f, 0.0001f);
		// THE EFFECT'S +X POINTS WHERE THE TIP IS WHEN THE FAST PART BEGINS: in the strip's own space that is `TipAt(0)` of the test above.
		const FVector Points = FRotator(0.0, First->FlecksThrownYaw(), 0.0).RotateVector(FVector::ForwardVector);
		const float Begins = FMath::DegreesToRadians(Band->FromDeg);
		TestTrue(TEXT("turned to where this band's turn begins"), Points.Equals(FVector(FMath::Sin(Begins), FMath::Cos(Begins), 0.0), 0.001));
	}
	const float Reached = First->ShownFront();
	First->AdvanceSeeing(Band->EndsAt + 0.01f, 1.0f / 60.0f, Reached + 0.1f);
	TestTrue(TEXT("THE BLADE HAS PASSED: it lies in the world"), First->LiesInTheWorld());
	TestEqual(TEXT("its front where the tip was seen in that picture"), First->ShownFront(), Reached + 0.1f, 0.0001f);
	First->AdvanceSeeing(Band->EndsAt + 0.03f, 1.0f / 60.0f, 1.0f);
	TestEqual(TEXT("AND THERE IT STAYS: what lies in the world follows no blade"), First->ShownFront(), Reached + 0.1f, 0.0001f);
	const FQuat Lies = First->GetComponentQuat();
	Player->SetActorRotation(Player->GetActorRotation() + FRotator(0.0, 90.0, 0.0));
	TestTrue(TEXT("and does not turn with whoever struck"), First->GetComponentQuat().Equals(Lies, 0.001));

	// THE NEXT BLOW, the cut back, while the first band still thins: the other component shows the other band.
	TestTrue(TEXT("the cut back plays"), Player->PlaySkillMovement(Skill, ECataclysmMovementPart::Start, 0.5f));
	if (TestEqual(TEXT("both are seen"), Shown().Num(), 2))
	{
		const UCataclysmSwingBandComponent* const Second = Bands[0] == First ? Bands[1] : Bands[0];
		TestTrue(TEXT("the second is the other cut's"), Second->ShownBand() != Band);
		TestTrue(TEXT("and the first was not begun anew"), First->LiesInTheWorld());
	}
	First->Advance(-1.0f, FCataclysmSwingBand::LastsSeconds);
	TestFalse(TEXT("A THIRD OF A SECOND ON IT IS GONE"), First->ShowsABand());
	TestFalse(TEXT("not drawn, and it ticks no more"), First->IsVisible() || First->IsComponentTickEnabled());

	// THE TIP OF A WEAPON'S MODEL is the end of its long side that is farther from the hand, whichever way the model was made.
	const FBox Model(FVector(-4.0, -1.0, -20.0), FVector(4.0, 1.0, 110.0));
	const FTransform HeldAtItsLowEnd(FQuat::Identity, FVector(0.0, 0.0, 10.0), FVector(1.0));	  // the hand is 10 cm below the model's own nought
	TestEqual(TEXT("held near its low end, the tip is the high end"), UCataclysmSwingBandComponent::TipOf(Model, HeldAtItsLowEnd), FVector(0.0, 0.0, 110.0));
	const FTransform HeldAtItsHighEnd(FQuat::Identity, FVector(0.0, 0.0, -100.0), FVector(1.0));
	TestEqual(TEXT("held near its high end, the low one"), UCataclysmSwingBandComponent::TipOf(Model, HeldAtItsHighEnd), FVector(0.0, 0.0, -20.0));
	TestEqual(TEXT("a band with no weapon reads no tip"), First->SeenShare(), -1.0f);

	TestTrue(TEXT("a skill whose swing has no band plays as before"), Player->PlaySkillMovement(TEXT("War_Sword_Heavy"), ECataclysmMovementPart::Start));
	TestEqual(TEXT("and shows none"), Shown().Num(), 1);

	// SWITCHED OFF, for measuring what it costs: the next cut shows none.
	IConsoleVariable* const Switch = IConsoleManager::Get().FindConsoleVariable(TEXT("Cataclysm.SwingBand"));
	if (TestNotNull(TEXT("the switch is there"), Switch))
	{
		Switch->Set(0, ECVF_SetByCode);
		ON_SCOPE_EXIT { Switch->Set(1, ECVF_SetByCode); };
		TestTrue(TEXT("the cut plays"), Player->PlaySkillMovement(Skill, ECataclysmMovementPart::Start, 0.5f));
		TestFalse(TEXT("WITHOUT ITS BAND"), First->ShowsABand());
	}
	return true;
}

namespace CataclysmSwingBandTestFile
{
	/** A player whose Sword cut has just begun with this swing time, the band it shows and the clip that plays it; false where the clips are not here. */
	struct FCut
	{
		ACataclysmPlayerCharacter* Player = nullptr;
		USkeletalMeshComponent* Mesh = nullptr;
		UAnimInstance* Body = nullptr;
		UCataclysmSwingBandComponent* Shown = nullptr;
		const UAnimMontage* Clip = nullptr;
		float Rate = 0.0f;
	};

	bool BeginACut(UWorld& World, float SwingSeconds, FCut& Out)
	{
		const FName Skill(TEXT("War_Sword_Basic"));
		Out.Player = World.SpawnActor<ACataclysmPlayerCharacter>();
		// NOTHING IN ITS HAND, so that the band goes by the clip: these tests move the clip on and never the bones, and the tip of a weapon in
		// the hand would stay where it was. That the front is at the blade's tip is asked with numbers in the first test and looked at in films.
		for (UStaticMeshComponent* const Held : TInlineComponentArray<UStaticMeshComponent*>(Out.Player))
		{
			if (Held->GetFName() == TEXT("RightHandWeapon") || Held->GetFName() == TEXT("LeftHandWeapon"))
			{
				Held->SetStaticMesh(nullptr);
			}
		}
		Out.Mesh = Out.Player ? Out.Player->GetMesh() : nullptr;
		Out.Body = Out.Mesh ? Out.Mesh->GetAnimInstance() : nullptr;
		if (!Out.Body || !FCataclysmSkillMovements::HasOwn(Skill))
		{
			return false;
		}
		FCataclysmReadyAssets::LoadAhead(FCataclysmSkillVisuals::FilesOf(MakeArrayView(&Skill, 1)), /*bWait=*/true);
		// EVERY STEP BY HAND (`TickAnimation`), seen or not.
		Out.Mesh->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
		if (!Out.Player->PlaySkillMovement(Skill, ECataclysmMovementPart::Start, SwingSeconds) || Out.Body->MontageInstances.IsEmpty()
			|| !Out.Body->MontageInstances.Last())
		{
			return false;
		}
		Out.Clip = Out.Body->MontageInstances.Last()->Montage;
		Out.Rate = Out.Body->MontageInstances.Last()->GetPlayRate();
		TInlineComponentArray<UCataclysmSwingBandComponent*> Bands(Out.Player);
		for (UCataclysmSwingBandComponent* Band : Bands)
		{
			Out.Shown = Band->ShowsABand() ? Band : Out.Shown;
		}
		return Out.Shown != nullptr && Out.Clip != nullptr;
	}
}

CATACLYSM_SWING_BAND_TEST(FCataclysmSwingBandFastTest, "Cataclysm.SwingBand.AtARaisedAttackSpeedTheBladePassesBeforeTheClipIsLeftAndTheBandRunsToItsEnd")
{
	using namespace CataclysmSwingBandTestFile;
	const FCataclysmSkillVisuals::FScopedTestAnswer EveryEffectLoads(true);
	// AT 120 AND AT 30 PICTURES A SECOND: the engine begins the clip's own blend-out in one of its steps, and how long that step is must not
	// make the band take it for a swing broken off, nor the way back to standing begin before the blade has passed
	// (`ACataclysmPlayerCharacter::AttackBlendOutAt`).
	for (const float Step : {1.0f / 120.0f, 1.0f / 30.0f})
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!TestNotNull(TEXT("set-up: a world"), World))
		{
			return false;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		FCut Cut;
		// A SWING OF A TENTH OF A SECOND: the clip is played as fast as a clip is, two and a half times its speed.
		if (!BeginACut(*World, 0.1f, Cut))
		{
			CataclysmTestSkip::ReportSkippedHalf(*this, TEXT("the Sword's clips or the Mannequin are not here"));
			return true;
		}
		if (!TestTrue(TEXT("set-up: the clip plays at two and a half times its speed"), Cut.Rate >= 2.4f))
		{
			return false;
		}
		const FCataclysmSwingBand* const Band = Cut.Shown->ShownBand();
		bool bLeftTheClipBeforeItPassed = false;
		for (int32 Picture = 0; Picture < 80 && Cut.Shown->ShowsABand() && !Cut.Shown->LiesInTheWorld(); ++Picture)
		{
			Cut.Mesh->TickAnimation(Step, /*bNeedsValidRootMotion=*/false);
			Cut.Shown->TickComponent(Step, LEVELTICK_All, nullptr);
			bLeftTheClipBeforeItPassed |= !Cut.Body->Montage_IsPlaying(Cut.Clip) && !Cut.Shown->LiesInTheWorld();
		}
		TestFalse(TEXT("THE BODY IS NOT ON ITS WAY BACK TO STANDING while the blade is still to pass"), bLeftTheClipBeforeItPassed);
		TestTrue(TEXT("THE BLADE HAS PASSED and the band lies in the world"), Cut.Shown->ShowsABand() && Cut.Shown->LiesInTheWorld());
		TestEqual(TEXT("ITS FRONT WENT THE WHOLE WAY"), Cut.Shown->ShownFront(), 1.0f, 0.001f);
		TestEqual(TEXT("its time is the fast part's"), Cut.Shown->ShownSeconds(), Band ? Band->EndsAt - Band->BeginsAt : -1.0f, 0.001f);
		TestTrue(TEXT("and its flecks were thrown"), Cut.Shown->HasThrownItsFlecks());
	}
	return true;
}

CATACLYSM_SWING_BAND_TEST(FCataclysmSwingBandBrokenOffTest, "Cataclysm.SwingBand.ASwingBrokenOffInItsWindUpShowsNoBandAndThrowsNothing")
{
	using namespace CataclysmSwingBandTestFile;
	const FCataclysmSkillVisuals::FScopedTestAnswer EveryEffectLoads(true);
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("set-up: a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	FCut Cut;
	if (!BeginACut(*World, 0.5f, Cut))
	{
		CataclysmTestSkip::ReportSkippedHalf(*this, TEXT("the Sword's clips or the Mannequin are not here"));
		return true;
	}
	const FCataclysmSwingBand* const Band = Cut.Shown->ShownBand();
	const float Step = 1.0f / 120.0f;
	// THREE PICTURES INTO THE WIND-UP.
	for (int32 Picture = 0; Picture < 3; ++Picture)
	{
		Cut.Mesh->TickAnimation(Step, /*bNeedsValidRootMotion=*/false);
		Cut.Shown->TickComponent(Step, LEVELTICK_All, nullptr);
	}
	const float At = Cut.Body->MontageInstances.IsEmpty() || !Cut.Body->MontageInstances.Last() ? -1.0f : Cut.Body->MontageInstances.Last()->GetPosition();
	if (!TestTrue(TEXT("set-up: the clip is in its wind-up and the band waits at nought"),
				  Band && At > 0.0f && At < Band->BeginsAt && Cut.Shown->ShowsABand() && Cut.Shown->ShownSeconds() == 0.0f))
	{
		return false;
	}
	// A ROLL BREAKS IT OFF, with the blend-out of a tenth of a second a swing given up has
	// (`UCataclysmAbilitySystemComponent::CancelledSwingBlendOutSeconds`): the clip goes on while it blends out, into what would be its fast part.
	Cut.Body->Montage_Stop(0.1f, Cut.Clip);
	for (int32 Picture = 0; Picture < 18; ++Picture)
	{
		Cut.Mesh->TickAnimation(Step, /*bNeedsValidRootMotion=*/false);
		Cut.Shown->TickComponent(Step, LEVELTICK_All, nullptr);
	}
	TestFalse(TEXT("NO BAND IS SHOWN of a blow that was not struck"), Cut.Shown->ShowsABand());
	TestFalse(TEXT("NOTHING FLEW OFF IT"), Cut.Shown->HasThrownItsFlecks() || Cut.Shown->FlecksThrown());
	TestFalse(TEXT("it is not drawn and ticks no more"), Cut.Shown->IsVisible() || Cut.Shown->IsComponentTickEnabled());

	// BROKEN OFF WHILE THE BLADE IS FAST, the band that is drawn goes on thinning where it is, and its front stays.
	Cut.Player->Destroy();
	FCut Second;
	if (TestTrue(TEXT("set-up: a second cut"), BeginACut(*World, 0.5f, Second)))
	{
		const FCataclysmSwingBand* const Its = Second.Shown->ShownBand();
		for (int32 Picture = 0; Picture < 120 && Second.Shown->ShownSeconds() < 0.04f; ++Picture)
		{
			Second.Mesh->TickAnimation(Step, /*bNeedsValidRootMotion=*/false);
			Second.Shown->TickComponent(Step, LEVELTICK_All, nullptr);
		}
		const float Reached = Second.Shown->ShownFront();
		TestTrue(TEXT("set-up: the blade is fast and part of the band is drawn"), Its && Reached > 0.0f && Reached < 1.0f);
		Second.Body->Montage_Stop(0.1f, Second.Clip);
		for (int32 Picture = 0; Picture < 6; ++Picture)
		{
			Second.Mesh->TickAnimation(Step, /*bNeedsValidRootMotion=*/false);
			Second.Shown->TickComponent(Step, LEVELTICK_All, nullptr);
		}
		TestTrue(TEXT("what is drawn stays"), Second.Shown->ShowsABand());
		TestEqual(TEXT("and its front follows the clip no further"), Second.Shown->ShownFront(), Reached, 0.0001f);
	}
	return true;
}

#endif	  // WITH_AUTOMATION_TESTS
