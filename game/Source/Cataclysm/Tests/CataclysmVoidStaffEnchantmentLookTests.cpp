// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmGroundZone.h"
#include "AbilitySystem/CataclysmModelLook.h"
#include "AbilitySystem/CataclysmProjectile.h"
#include "AbilitySystem/CataclysmShardRainLook.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmSkillTemplates.h"
#include "AbilitySystem/CataclysmSkillVisuals.h"
#include "AbilitySystem/CataclysmVoidForm.h"
#include "AbilitySystem/CataclysmVoidLooks.h"
#include "AbilitySystemComponent.h"
#include "AbilitySystem/CataclysmTargeting.h"
#include "Character/CataclysmImpCharacter.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/TargetPoint.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Misc/ScopeExit.h"
#include "Tests/CataclysmTestWorld.h"
#include "Tests/CataclysmVoidSkillFixture.h"

/** WHAT THE EIGHT SKILL ENCHANTMENTS OF THE VOID'S STAFF SHOW, 2027-01-01: each used as in play, with its row worn and without. Whether it looks right is judged in the film. */
namespace CataclysmVoidStaffEnchantmentLookTest
{
	using namespace CataclysmVoidLastSkillsTest;
	using EMoment = ECataclysmVisualMoment;
	using EForm = ECataclysmVoidForm;
	const TCHAR* const StaffWell = TEXT("Void_Staff_Support");
	const TCHAR* const StaffCrush = TEXT("Void_Staff_Heavy");
	const TCHAR* const StaffSack = TEXT("Void_Staff_Ultimate");
	const TCHAR* const StaffFold = TEXT("Void_Staff_Movement");
	const TCHAR* const StaffRain = TEXT("Void_Staff_Special");

	FVector StaffMetres(double X, double Y) { return FVector(X * 100.0, Y * 100.0, 0.0); }

	/** A world in which the Void's forms are made and everything else is only noted. */
	struct FStaffWorld
	{
		FStaffWorld()
			: World(CataclysmTestWorld::MakeWorldThatHasBegunPlay())
			, Answer(true)
		{
			Answer.InPlaceOfTheOtherLooks.Add(&FCataclysmVoidLooks::Look);
			Answer.InPlaceOfTheOtherLooks.Add(&FCataclysmShardRainLook::Look);
		}
		~FStaffWorld() { World->DestroyWorld(/*bInformEngineOfWorld=*/false); }

		TArray<FCataclysmSkillVisuals::FAsked> Of(const TCHAR* Skill, EMoment Moment) const
		{
			return Answer.Asked.FilterByPredicate([&](const FCataclysmSkillVisuals::FAsked& One) { return One.SkillRow == FName(Skill) && One.Moment == Moment; });
		}

		/** How many of a form stand in the world and are not on their way out. With `LongCm`, the longest told length of one of them. */
		int32 Stand(EForm Form, float* LongCm = nullptr, float* WideCm = nullptr, float* LateSeconds = nullptr) const
		{
			int32 All = 0;
			for (TActorIterator<ACataclysmModelLook> It(World); It; ++It)
			{
				const int32 Its = It->IsEnding() ? 0 : It->CountOf(FCataclysmVoidForms::ModelOf(Form));
				const UInstancedStaticMeshComponent* const Drawn = Its > 0 ? It->DrawnWith(FCataclysmVoidForms::ModelOf(Form)) : nullptr;
				if (Drawn && Drawn->PerInstanceSMCustomData.Num() > 4)
				{
					if (LongCm)
					{
						*LongCm = FMath::Max(*LongCm, Drawn->PerInstanceSMCustomData[3]);
					}
					if (WideCm)
					{
						*WideCm = FMath::Max(*WideCm, Drawn->PerInstanceSMCustomData[4]);
					}
					if (LateSeconds)
					{
						*LateSeconds = FMath::Max(*LateSeconds, Drawn->PerInstanceSMCustomData[0]);
					}
				}
				All += Its;
			}
			return All;
		}

		/** The mouth that is up, or null. */
		ACataclysmModelLook* MouthThere() const
		{
			for (TActorIterator<ACataclysmModelLook> It(World); It; ++It)
			{
				if (!It->IsEnding() && It->CountOf(FCataclysmVoidForms::ModelOf(EForm::Mouth)) > 0)
				{
					return *It;
				}
			}
			return nullptr;
		}

		UWorld* World;
		FCataclysmSkillVisuals::FScopedTestAnswer Answer;
	};
}

#define CATACLYSM_STAFF_ENCHANTMENT_TEST(TestClass, TestName) \
	IMPLEMENT_SIMPLE_AUTOMATION_TEST(TestClass, TestName, EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter) \
	bool TestClass::RunTest(const FString&)

CATACLYSM_STAFF_ENCHANTMENT_TEST(FCataclysmStaffWellClosesLookTest, "Cataclysm.VoidStaffEnchantmentLook.AMouthAsWideAsTheWellStrikesComesUpBeforeItEndsAndOutlivesIt")
{
	using namespace CataclysmVoidStaffEnchantmentLookTest;
	for (const bool bWithTheRow : {true, false})
	{
		FStaffWorld Staff;
		FLastVoidFighter User(Staff.World, FVector::ZeroVector);
		UCataclysmProjectileSkill* const Skill = User.GrantRow<UCataclysmProjectileSkill>(StaffWell);
		if (!TestNotNull(TEXT("set-up: it is granted"), Skill)
			|| (bWithTheRow && !TestEqual(TEXT("set-up: the row gives its lines"), WearVoidRow(User, TEXT("Positive_When_Gravity_Well_ends_it_closes_every_enemy_w")), 2)))
		{
			return false;
		}
		TestTrue(TEXT("it is used"), User.UseAimedAt(Skill, StaffMetres(8.0, 0.0)));
		CataclysmTestWorld::RunClock(Staff.World, 5.2f);
		TestEqual(TEXT("NO MOUTH WHILE IT DRAWS"), Staff.Stand(EForm::Mouth), 0);
		CataclysmTestWorld::RunClock(Staff.World, 0.4f);
		ACataclysmGroundZone* const Well = LastVoidOnlyZoneOf(Staff.World, User.Actor);
		if (!TestNotNull(TEXT("set-up: it stands still"), Well))
		{
			return false;
		}
		float Wide = 0.0f;
		TestEqual(TEXT("THE TEETH ARE OUT BEFORE IT ENDS, with the row alone"), Staff.Stand(EForm::Mouth, nullptr, &Wide), bWithTheRow ? 1 : 0);
		if (!bWithTheRow)
		{
			continue;
		}
		TestEqual(TEXT("as wide as the two meters it strikes"), Wide, 400.0f, 1.0f);
		// IT GOES ALONG WITH A WELL THAT MOVES.
		const TWeakObjectPtr<ACataclysmModelLook> Mouth = Staff.MouthThere();
		if (!TestTrue(TEXT("set-up: the mouth itself"), Mouth.IsValid()))
		{
			return false;
		}
		const FVector Was = Mouth->GetActorLocation();
		Well->MoveBy(FVector(50.0, 0.0, 0.0));
		TestEqual(TEXT("it goes along with its well"), static_cast<float>(FVector::Dist(Mouth->GetActorLocation(), Was)), 50.0f, 0.5f);
		CataclysmTestWorld::RunClock(Staff.World, 0.5f);
		TestNull(TEXT("set-up: the well is gone"), LastVoidOnlyZoneOf(Staff.World, User.Actor));
		TestTrue(TEXT("THE SHUT MOUTH IS STILL THERE, and ends by its own time"), Mouth.IsValid() && !Mouth->IsEnding());
		TestEqual(TEXT("slime jumps out as it strikes"), Staff.Of(TEXT("Void_AnyStrike"), EMoment::Blast).Num(), 1);
		TestEqual(TEXT("and it is asked for once"), Staff.Of(StaffWell, EMoment::Finish).Num(), 1);
		CataclysmTestWorld::RunClock(Staff.World, 0.6f);
		TestEqual(TEXT("and then it is gone"), Staff.Stand(EForm::Mouth), 0);
	}
	return true;
}

CATACLYSM_STAFF_ENCHANTMENT_TEST(FCataclysmStaffWellLastsLongerLookTest, "Cataclysm.VoidStaffEnchantmentLook.AWellMadeToLastLongerWhileItsMouthIsUpTakesItBackAndShowsItAgainBeforeItEnds")
{
	using namespace CataclysmVoidStaffEnchantmentLookTest;
	FStaffWorld Staff;
	FLastVoidFighter User(Staff.World, FVector::ZeroVector);
	UCataclysmProjectileSkill* const Skill = User.GrantRow<UCataclysmProjectileSkill>(StaffWell);
	if (!TestNotNull(TEXT("set-up: it is granted"), Skill)
		|| !TestEqual(TEXT("set-up: the row gives its lines"), WearVoidRow(User, TEXT("Positive_When_Gravity_Well_ends_it_closes_every_enemy_w")), 2))
	{
		return false;
	}
	TestTrue(TEXT("it is used"), User.UseAimedAt(Skill, StaffMetres(8.0, 0.0)));
	CataclysmTestWorld::RunClock(Staff.World, 5.6f);
	ACataclysmGroundZone* const Well = LastVoidOnlyZoneOf(Staff.World, User.Actor);
	const TWeakObjectPtr<ACataclysmModelLook> First = Staff.MouthThere();
	if (!TestTrue(TEXT("set-up: the well stands and its mouth is up"), Well && First.IsValid()))
	{
		return false;
	}
	const double Stood = First->GetActorLocation().Z;
	// AS FEEDING DARK DOES for a death: one second longer, with 0.4 left.
	Well->LastFor(Well->GetLifeSpan() + 1.0f);
	CataclysmTestWorld::RunClock(Staff.World, 0.15f);
	TestTrue(TEXT("IT SINKS BACK, and does not shut"), First.IsValid() && First->GetActorLocation().Z < Stood - 20.0);
	CataclysmTestWorld::RunClock(Staff.World, 0.25f);
	TestEqual(TEXT("no mouth while it draws on"), Staff.Stand(EForm::Mouth), 0);
	TestEqual(TEXT("and nobody was struck"), Staff.Of(TEXT("Void_AnyStrike"), EMoment::Blast).Num(), 0);
	CataclysmTestWorld::RunClock(Staff.World, 0.6f);
	TestEqual(TEXT("IT COMES UP AGAIN BEFORE THE END IT HAS NOW"), Staff.Stand(EForm::Mouth), 1);
	TestTrue(TEXT("at its first height"), Staff.MouthThere() && FMath::IsNearlyEqual(Staff.MouthThere()->GetActorLocation().Z, Stood, 1.0));
	TestNotNull(TEXT("set-up: the well still stands"), LastVoidOnlyZoneOf(Staff.World, User.Actor));
	CataclysmTestWorld::RunClock(Staff.World, 0.5f);
	TestNull(TEXT("set-up: the well is gone"), LastVoidOnlyZoneOf(Staff.World, User.Actor));
	TestEqual(TEXT("IT CLOSES ONCE"), Staff.Of(TEXT("Void_AnyStrike"), EMoment::Blast).Num(), 1);
	TestEqual(TEXT("with the second mouth, and no third"), Staff.Of(StaffWell, EMoment::Finish).Num(), 2);
	return true;
}

CATACLYSM_STAFF_ENCHANTMENT_TEST(FCataclysmStaffWellFollowsLookTest, "Cataclysm.VoidStaffEnchantmentLook.SlimeRunsAfterAWellThatFollowsTheAimAndItsHoleGoesAlong")
{
	using namespace CataclysmVoidStaffEnchantmentLookTest;
	for (const bool bWithTheRow : {true, false})
	{
		FStaffWorld Staff;
		const FStandPlayer Who(Staff.World);
		UCataclysmProjectileSkill* const Skill = Who.IsReady() ? Who.GrantRow<UCataclysmProjectileSkill>(StaffWell) : nullptr;
		if (!TestNotNull(TEXT("set-up: it is granted"), Skill)
			|| (bWithTheRow && !TestEqual(TEXT("set-up: the row gives its line"), WearVoidRowOn(*Who.System, TEXT("Positive_Gravity_Well_follows_your_aim_at_3_meters_a_seco")), 1)))
		{
			return false;
		}
		Who.Fill(/*Attack=*/100.0f);
		TestTrue(TEXT("it is opened"), Who.UseAt(Skill, StaffMetres(8.0, 0.0)));
		ACataclysmGroundZone* const Well = LastVoidOnlyZoneOf(Staff.World, Who.Player);
		const ACataclysmModelLook* Hole = nullptr;
		for (TActorIterator<ACataclysmModelLook> It(Staff.World); It; ++It)
		{
			Hole = It->CountOf(FCataclysmVoidForms::ModelOf(EForm::Hole)) > 0 ? *It : Hole;
		}
		if (!TestTrue(TEXT("set-up: it lies there with its hole"), Well && Hole))
		{
			return false;
		}
		const FVector Was = Hole->GetActorLocation();
		Who.Controller->PointCursorForTest(nullptr, StaffMetres(8.0, 9.0));
		for (int32 Frame = 0; Frame < 60; ++Frame)
		{
			Well->FollowStep(1.0f / 60.0f);
		}
		const TArray<FCataclysmSkillVisuals::FAsked> Runs = Staff.Of(StaffWell, EMoment::Follows);
		TestEqual(TEXT("THE HOLE GLIDES, as far as its well"), static_cast<float>(FVector::Dist2D(Hole->GetActorLocation(), Was)), bWithTheRow ? 300.0f : 0.0f, 2.0f);
		if (!bWithTheRow)
		{
			TestEqual(TEXT("control: nothing runs after one that stays"), Runs.Num(), 0);
			continue;
		}
		TestTrue(*FString::Printf(TEXT("SLIME RUNS AFTER IT, again and again (%d times in 3 meters)"), Runs.Num()), Runs.Num() >= 3);
		for (const FCataclysmSkillVisuals::FAsked& One : Runs)
		{
			TestTrue(TEXT("from behind it and the way it goes"), One.At.Y < One.Toward.Y && One.Toward.Y < Well->GetActorLocation().Y);
		}
	}
	return true;
}

CATACLYSM_STAFF_ENCHANTMENT_TEST(FCataclysmStaffCrushDragsLookTest, "Cataclysm.VoidStaffEnchantmentLook.CrushDrawsThreadsOnWhoeverItDragsAndClosesOnlyThen")
{
	using namespace CataclysmVoidStaffEnchantmentLookTest;
	const FVector Point = StaffMetres(10.0, 0.0);
	for (const bool bWithTheRow : {true, false})
	{
		FStaffWorld Staff;
		FLastVoidFighter User(Staff.World, FVector::ZeroVector);
		const FLastVoidCreature Far(Staff.World, Point + StaffMetres(0.0, 4.0));
		UCataclysmProjectileSkill* const Skill = User.GrantRow<UCataclysmProjectileSkill>(StaffCrush);
		if (!TestNotNull(TEXT("set-up: it is granted"), Skill)
			|| (bWithTheRow && !TestEqual(TEXT("set-up: the row gives its lines"), WearVoidRow(User, TEXT("Positive_Crush_first_drags_every_enemy_within_5_meters_to")), 3)))
		{
			return false;
		}
		TestTrue(TEXT("it is used"), User.UseAimedAt(Skill, Point));
		const TArray<FCataclysmSkillVisuals::FAsked> Threads = Staff.Of(StaffCrush, EMoment::Dragged);
		TestEqual(TEXT("THREADS FROM THE ONE IT DRAGGED"), Threads.Num(), bWithTheRow ? 1 : 0);
		if (bWithTheRow && Threads.Num() == 1)
		{
			TestTrue(TEXT("from where it stood to the point"), FVector::Dist2D(Threads[0].At, Point) > 350.0 && FVector::Dist2D(Threads[0].Toward, Point) < 50.0);
		}
		// THE BALL THAT CLOSES IS A LENS OF ITS OWN, AS WIDE AS THE BLOW, beside the one of its end, which comes only once it is shut. Crumbs run with the threads too, so they say nothing.
		float Wide = 0.0f, Late = 0.0f;
		TestEqual(TEXT("**THE BALL CLOSES AFTER THAT**, and only its end is left where it closed during the wind-up"), Staff.Stand(EForm::Lens, nullptr, &Wide), bWithTheRow ? 2 : 1);
		TestEqual(TEXT("its end is one ball"), Staff.Stand(EForm::Ball, nullptr, nullptr, &Late), 1);
		TestTrue(*FString::Printf(TEXT("which waits until the ball has closed (%.2f seconds)"), Late), bWithTheRow ? Late > 0.3f : Late == 0.0f);
	}
	return true;
}

CATACLYSM_STAFF_ENCHANTMENT_TEST(FCataclysmStaffCrushInWellLookTest, "Cataclysm.VoidStaffEnchantmentLook.ACrushThatFillsAWellIsPressedIntoItsHoleAndElsewhereItIsAsItWas")
{
	using namespace CataclysmVoidStaffEnchantmentLookTest;
	for (const bool bInTheWell : {true, false})
	{
		FStaffWorld Staff;
		FLastVoidFighter User(Staff.World, FVector::ZeroVector);
		UCataclysmProjectileSkill* const Well = User.GrantRow<UCataclysmProjectileSkill>(StaffWell);
		UCataclysmProjectileSkill* const Crush = User.GrantRow<UCataclysmProjectileSkill>(StaffCrush);
		if (!TestTrue(TEXT("set-up: both are granted"), Well && Crush)
			|| !TestEqual(TEXT("set-up: the row gives its line"), WearVoidRow(User, TEXT("Positive_A_Crush_that_lands_in_your_Gravity_Well_strikes")), 1))
		{
			return false;
		}
		const FVector Middle = StaffMetres(8.0, 0.0);
		TestTrue(TEXT("set-up: the well is opened"), User.UseAimedAt(Well, Middle));
		if (ACataclysmGroundZone* const Lies = LastVoidOnlyZoneOf(Staff.World, User.Actor))
		{
			Lies->SkillRowItWasLeftWith = FName(StaffWell);
		}
		const FVector Aim = bInTheWell ? Middle + StaffMetres(0.0, 3.0) : Middle + StaffMetres(0.0, 9.0);
		TestTrue(TEXT("it is used"), User.UseAimedAt(Crush, Aim));
		const TArray<FCataclysmSkillVisuals::FAsked> Lands = Staff.Of(StaffCrush, EMoment::Arrive);
		TestTrue(TEXT("set-up: it is seen to land"), Lands.Num() > 0);
		for (const FCataclysmSkillVisuals::FAsked& One : Lands)
		{
			TestEqual(TEXT("IN THE MIDDLE OF THE WELL IT FILLS, else where it was aimed"), static_cast<float>(FVector::Dist2D(One.At, bInTheWell ? Middle : Aim)), 0.0f, 1.0f);
		}
		// WHOEVER STANDS IN THE WELL IS SEEN: no black ball there, which covers all behind it, but the lens alone, whose middle one sees through.
		float Ball = 0.0f;
		TestEqual(TEXT("NO BLACK BALL OVER THE WHOLE HOLE, and one elsewhere"), Staff.Stand(EForm::Ball), bInTheWell ? 0 : 1);
		TestTrue(TEXT("and its lens"), Staff.Stand(EForm::Lens, &Ball) >= 1);
		TestTrue(*FString::Printf(TEXT("WIDER THAN THE HOLE there (%.0f cm), and 45 cm elsewhere"), Ball), bInTheWell ? Ball > 220.0f : Ball < 50.0f);
	}
	return true;
}

CATACLYSM_STAFF_ENCHANTMENT_TEST(FCataclysmStaffHoldsLookTest, "Cataclysm.VoidStaffEnchantmentLook.NoWayOutLeavesALowFoldSixMetersOutAndThreadsOnWhoeverItPullsBack")
{
	using namespace CataclysmVoidStaffEnchantmentLookTest;
	const FVector Point = StaffMetres(10.0, 0.0);
	for (const bool bWithTheRow : {true, false})
	{
		FStaffWorld Staff;
		FLastVoidFighter User(Staff.World, FVector::ZeroVector);
		const FLastVoidCreature Goes(Staff.World, Point + StaffMetres(0.0, 3.0));
		UCataclysmProjectileSkill* const Skill = User.GrantRow<UCataclysmProjectileSkill>(StaffSack);
		if (!TestNotNull(TEXT("set-up: it is granted"), Skill)
			|| (bWithTheRow && !TestEqual(TEXT("set-up: the row gives its lines"), WearVoidRow(User, TEXT("Positive_For_4_seconds_an_enemy_that_gets_more_than_6_me")), 2)))
		{
			return false;
		}
		TestTrue(TEXT("it is used"), User.UseAimedAt(Skill, Point));
		CataclysmTestWorld::RunClock(Staff.World, 1.6f);
		float High = 0.0f, Wide = 0.0f;
		TestEqual(TEXT("A FOLD STAYS, with the row alone"), Staff.Stand(EForm::Sack, &High, &Wide), bWithTheRow ? 1 : 0);
		const int32 Before = Staff.Of(StaffSack, EMoment::Dragged).Num();
		Goes.Actor->SetActorLocation(Point + StaffMetres(0.0, 7.0) + FVector(0.0, 0.0, Goes.Actor->GetActorLocation().Z));
		CataclysmTestWorld::RunClock(Staff.World, 0.2f);
		TestEqual(TEXT("THREADS as it is pulled back"), Staff.Of(StaffSack, EMoment::Dragged).Num() - Before, bWithTheRow ? 1 : 0);
		if (bWithTheRow)
		{
			TestEqual(TEXT("six meters from the point"), Wide, 1200.0f, 1.0f);
			TestTrue(TEXT("and low"), High <= 40.0f);
			CataclysmTestWorld::RunClock(Staff.World, 3.0f);
			TestEqual(TEXT("it ends with its four seconds"), Staff.Stand(EForm::Sack), 0);
		}
	}
	return true;
}

CATACLYSM_STAFF_ENCHANTMENT_TEST(FCataclysmStaffPlacesLookTest, "Cataclysm.VoidStaffEnchantmentLook.BothPlacesTurnOverTowardEachOtherAsFoldSpaceChangesThem")
{
	using namespace CataclysmVoidStaffEnchantmentLookTest;
	const FVector There = StaffMetres(12.0, 0.0);
	for (const bool bWithTheRow : {true, false})
	{
		FStaffWorld Staff;
		FLastVoidFighter User(Staff.World, FVector::ZeroVector);
		UCataclysmMovementSkill* const Skill = User.GrantRow<UCataclysmMovementSkill>(StaffFold);
		if (!TestNotNull(TEXT("set-up: it is granted"), Skill)
			|| (bWithTheRow && !TestEqual(TEXT("set-up: the row gives its line"), WearVoidRow(User, TEXT("Positive_Fold_Space_changes_the_two_places_enemies_withi")), 1)))
		{
			return false;
		}
		TestTrue(TEXT("it is used"), User.UseAimedAt(Skill, There));
		const TArray<FCataclysmSkillVisuals::FAsked> Turns = Staff.Of(StaffFold, EMoment::ChangesPlaces);
		TestEqual(TEXT("TWO PIECES OF FLOOR, with the row alone"), Turns.Num(), bWithTheRow ? 2 : 0);
		float Wide = 0.0f;
		TestEqual(TEXT("**AND THEY ARE THERE**: at each place a page and the dark place it lay in"), Staff.Stand(EForm::Page, nullptr, &Wide), bWithTheRow ? 4 : 0);
		if (bWithTheRow)
		{
			TestEqual(TEXT("as wide as the five meters it takes them from"), Wide, 1000.0f, 1.0f);
		}
		if (Turns.Num() == 2)
		{
			TestTrue(TEXT("one where it left and one where it arrived, each toward the other"),
					 FVector::Dist2D(Turns[0].At, Turns[1].At) > 1000.0 && Turns[0].At.Equals(Turns[1].Toward, 1.0) && Turns[1].At.Equals(Turns[0].Toward, 1.0));
		}
	}
	return true;
}

CATACLYSM_STAFF_ENCHANTMENT_TEST(FCataclysmStaffGathersLookTest, "Cataclysm.VoidStaffEnchantmentLook.HeldShardsHangUnevenlyRoundTheUserAndEachFliesFromWhereItHung")
{
	using namespace CataclysmVoidStaffEnchantmentLookTest;
	{
		// IN PLAY: asked once for each that is gathered, and once as they are let go.
		FStaffWorld Staff;
		FLastVoidFighter User(Staff.World, FVector::ZeroVector);
		UCataclysmProjectileSkill* const Skill = User.GrantRow<UCataclysmProjectileSkill>(StaffRain);
		if (!TestNotNull(TEXT("set-up: it is granted"), Skill)
			|| !TestEqual(TEXT("set-up: the row gives its line"), WearVoidRow(User, TEXT("Positive_Hold_Shard_Rain_and_its_shards_gather_around_you")), 1))
		{
			return false;
		}
		TestTrue(TEXT("it is pressed"), User.Use(Skill));
		CataclysmTestWorld::RunClock(Staff.World, 1.1f);
		TestEqual(TEXT("ONE MORE IS SEEN FOR EACH THAT IS GATHERED"), Staff.Of(StaffRain, EMoment::Gathers).Num(), Skill->ThrowsGathered);
		TestTrue(TEXT("set-up: some are"), Skill->ThrowsGathered >= 4);
		Skill->InputReleased(Skill->GetCurrentAbilitySpecHandle(), Skill->GetCurrentActorInfo(), Skill->GetCurrentActivationInfo());
		TestTrue(TEXT("they fly"), Staff.Of(StaffRain, EMoment::Flight).Num() >= 4);
		if (TestTrue(TEXT("the glass is here"), TActorIterator<ACataclysmShardRain>(Staff.World) ? true : false))
		{
			TestEqual(TEXT("and none hangs there any more"), TActorIterator<ACataclysmShardRain>(Staff.World)->GatheredNow(), 0);
		}
	}

	// THE GLASS ITSELF, which the test world does not move.
	UWorld* const World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	ACataclysmPlayerCharacter* const User = World->SpawnActor<ACataclysmPlayerCharacter>(FVector(0.0, 0.0, 96.0), FRotator::ZeroRotator);
	ACataclysmShardRain* const Glass = User ? ACataclysmShardRain::Of(*User) : nullptr;
	if (!TestNotNull(TEXT("set-up: the glass"), Glass))
	{
		return false;
	}
	const auto Runs = [World, Glass](float Seconds)
	{
		for (float Gone = 0.0f; Gone < Seconds; Gone += 1.0f / 60.0f)
		{
			CataclysmTestWorld::RunClock(World, 1.0f / 60.0f, 1.0f / 60.0f);
			Glass->Tick(1.0f / 60.0f);
		}
	};
	FCataclysmVisualPlace Place;
	Place.At = User->GetActorLocation();
	Place.HowMany = 8;
	FCataclysmShardRainLook::Look.Play(*User, FCataclysmShardRainLook::SkillRow, EMoment::Gathers, TEXT("Void"), Place);
	Runs(0.4f);
	const TArray<FTransform> Hang = Glass->GatheredAt();
	if (!TestEqual(TEXT("eight hang there"), Hang.Num(), 8))
	{
		return false;
	}
	int32 Before = 0;
	for (int32 Index = 0; Index < Hang.Num(); ++Index)
	{
		const FVector Off = Hang[Index].GetLocation() - User->GetActorLocation();
		Before += Off.X > 25.0 ? 1 : 0;
		for (int32 Other = 0; Other < Index; ++Other)
		{
			const FVector Its = Hang[Other].GetLocation() - User->GetActorLocation();
			TestTrue(TEXT("NO RING OF EQUAL THINGS: no two as high and as far out"), FMath::Abs(Off.Z - Its.Z) > 2.0 || FMath::Abs(Off.Size2D() - Its.Size2D()) > 2.0);
		}
	}
	TestEqual(TEXT("NONE BEFORE THE USER: at the shoulders and behind the back"), Before, 0);
	// IT GOES WHERE THE USER GOES, at once.
	User->SetActorLocation(FVector(500.0, 0.0, 96.0));
	Runs(0.01f);
	TestTrue(TEXT("they come along in the same frame"), Glass->GatheredAt()[0].GetLocation().X > 350.0);

	// A COPY OF THE SKILL, made by a row or by a shadow, looses a shot of its own while they are held: they all stay.
	AActor* const Copys = World->SpawnActor<ATargetPoint>(FVector(580.0, -20.0, 96.0), FRotator::ZeroRotator);
	FCataclysmVisualPlace From;
	From.At = From.Toward = Copys->GetActorLocation();
	From.bFromACopy = true;
	FCataclysmShardRainLook::Look.Begin(*User, FCataclysmShardRainLook::SkillRow, EMoment::Flight, TEXT("Void"), From, Copys->GetRootComponent());
	TestEqual(TEXT("NONE THAT IS HELD FLIES WITH A COPY'S SHOT"), Glass->GatheredNow(), 8);
	Copys->Destroy();
	Runs(0.05f);
	const int32 FlyAlready = Glass->FlyingNow();

	// LET GO.
	Place.bLetsGo = true;
	FCataclysmShardRainLook::Look.Play(*User, FCataclysmShardRainLook::SkillRow, EMoment::Gathers, TEXT("Void"), Place);
	TestEqual(TEXT("letting go alone moves none"), Glass->GatheredNow(), 8);
	AActor* const Shot = World->SpawnActor<ATargetPoint>(FVector(580.0, 20.0, 96.0), FRotator::ZeroRotator);
	From.At = From.Toward = Shot->GetActorLocation();
	From.bFromACopy = false;
	FCataclysmShardRainLook::Look.Begin(*User, FCataclysmShardRainLook::SkillRow, EMoment::Flight, TEXT("Void"), From, Shot->GetRootComponent());
	TestEqual(TEXT("ONE OF THEM IS THE ONE THAT FLIES"), Glass->GatheredNow(), 7);
	TestEqual(TEXT("set-up: the copy's is gone with its shot"), FlyAlready, 0);
	TestEqual(TEXT("and it flies"), Glass->FlyingNow(), 1);
	TestTrue(TEXT("from where it hung"), Glass->FirstFlyingAt() && FVector::Dist(*Glass->FirstFlyingAt(), Shot->GetActorLocation()) > 30.0);
	const int32 LooseBefore = Glass->LooseNow();
	Place.HowMany = 0;
	Place.bLetsGo = false;
	FCataclysmShardRainLook::Look.Play(*User, FCataclysmShardRainLook::SkillRow, EMoment::Gathers, TEXT("Void"), Place);
	TestEqual(TEXT("what is held no longer hangs there no longer"), Glass->GatheredNow(), 0);
	TestTrue(TEXT("but falls"), Glass->LooseNow() > LooseBefore);
	return true;
}

CATACLYSM_STAFF_ENCHANTMENT_TEST(FCataclysmStaffFliesOnLookTest, "Cataclysm.VoidStaffEnchantmentLook.TheShardThatKilledIsDrawnOutOfTheDeadAndIsTheOneThatFliesOn")
{
	using namespace CataclysmVoidStaffEnchantmentLookTest;
	for (const bool bWithTheRow : {true, false})
	{
		UWorld* const World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		ON_SCOPE_EXIT { World->DestroyWorld(false); };
		ACataclysmPlayerCharacter* const User = World->SpawnActor<ACataclysmPlayerCharacter>(FVector(0.0, 0.0, 96.0), FRotator::ZeroRotator);
		ACataclysmImpCharacter* const Enemy = World->SpawnActor<ACataclysmImpCharacter>(FVector(600.0, 0.0, 96.0), FRotator::ZeroRotator);
		ACataclysmProjectile* const Shot = World->SpawnActor<ACataclysmProjectile>(FVector(300.0, 0.0, 96.0), FRotator::ZeroRotator);
		ACataclysmShardRain* const Glass = User ? ACataclysmShardRain::Of(*User) : nullptr;
		UAbilitySystemComponent* const Whose = UCataclysmTargeting::AbilitySystemOf(Enemy);
		if (!TestTrue(TEXT("set-up: a user, an enemy, a shot and the glass"), Shot && Glass && Whose))
		{
			return false;
		}
		const auto OneFrame = [World, Glass]
		{
			CataclysmTestWorld::RunClock(World, 1.0f / 60.0f, 1.0f / 60.0f);
			Glass->Tick(1.0f / 60.0f);
		};
		Shot->FliesOnAfterAKillCm = bWithTheRow ? 600.0f : 0.0f;
		FCataclysmVisualPlace Place;
		Place.At = Place.Toward = Shot->GetActorLocation();
		FCataclysmShardRainLook::Look.Begin(*User, FCataclysmShardRainLook::SkillRow, EMoment::Flight, TEXT("Void"), Place, Shot->GetRootComponent());
		OneFrame();
		Shot->SetActorLocation(FVector(570.0, 0.0, 96.0));
		Place.At = Enemy->GetActorLocation();
		Place.Toward = Place.At + FVector(100.0, 0.0, 0.0);
		Place.Body = Enemy;
		Whose->AddLooseGameplayTag(UCataclysmSkillEffects::DeadTag());
		FCataclysmShardRainLook::Look.Play(*User, FCataclysmShardRainLook::SkillRow, EMoment::Hit, TEXT("Void"), Place);
		TestEqual(TEXT("set-up: it is in the enemy"), Glass->StuckNow(), 1);
		const FVector Next(600.0, 500.0, 96.0);
		Shot->SetActorLocation(Next);
		OneFrame();
		TestEqual(TEXT("NONE STAYS IN THE DEAD when it flies on, and one does without the row"), Glass->StuckNow(), bWithTheRow ? 0 : 1);
		if (bWithTheRow)
		{
			TestTrue(TEXT("IT IS STILL AT THE DEAD, though its shot is far"), Glass->FirstFlyingAt() && FVector::Dist2D(*Glass->FirstFlyingAt(), Enemy->GetActorLocation()) < 150.0);
			for (int32 Frame = 0; Frame < 15; ++Frame)
			{
				OneFrame();
			}
			TestTrue(TEXT("and a quarter of a second later with it"), Glass->FirstFlyingAt() && FVector::Dist(*Glass->FirstFlyingAt(), Next) < 5.0);
		}
	}
	return true;
}

#undef CATACLYSM_STAFF_ENCHANTMENT_TEST

#endif // WITH_AUTOMATION_TESTS
