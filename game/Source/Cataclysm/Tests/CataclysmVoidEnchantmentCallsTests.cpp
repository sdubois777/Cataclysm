// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmDebuffs.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmSkillTemplates.h"
#include "AbilitySystem/CataclysmSkillVisuals.h"
#include "AbilitySystem/CataclysmUntilOver.h"
#include "Components/SceneComponent.h"
#include "Misc/ScopeExit.h"
#include "Tests/CataclysmTestWorld.h"
#include "Tests/CataclysmVoidSkillFixture.h"

/**
 * WHAT THE SKILL ENCHANTMENTS OF THE VOID'S FIST, WHIP AND AURA ASK TO BE SHOWN, PLAYED. Each test wears the row of the game's own table on
 * the skill of the game's own table and reads which moments the use asks for, where, and on whom; what they look like is not asked here
 * (`CataclysmVoidLooks`). ONE LOOK OF THE TESTS' OWN stands in for all of them, for the moments a test names, so that these hold whether or not
 * a moment has been drawn yet, and so that what lasts can be seen to end.
 */
namespace CataclysmVoidEnchantmentCallsTest
{
	using namespace CataclysmVoidLastSkillsTest;
	using EMoment = ECataclysmVisualMoment;
	using FAsked = FCataclysmSkillVisuals::FAsked;

	const FVector CallsWithoutTheRow(0.0f, 80.0f * LastVoidMetre, 0.0f);
	FVector CallsMetres(float East, float North) { return FVector(East * LastVoidMetre, North * LastVoidMetre, 0.0f); }

	/** What the tests' own look shows, and what of it stands or was ended. */
	struct FCallsShown
	{
		TArray<EMoment> At;
		TArray<TPair<EMoment, TWeakObjectPtr<AActor>>> Begun;
		TMap<EMoment, int32> Ended;
	};
	FCallsShown CallsShown;

	const FCataclysmOtherLook CallsLook = {
		[](FName Row, TOptional<EMoment> Moment)
		{ return Row.ToString().StartsWith(TEXT("Void_")) && (!Moment.IsSet() || CallsShown.At.Contains(*Moment)); },
		[](FName) { return TArray<FString>{TEXT("/Game/None.Calls")}; },
		[](const AActor&, FName, EMoment, FName, const FCataclysmVisualPlace&) {},
		[](const AActor& User, FName, EMoment Moment, FName, const FCataclysmVisualPlace& Place, USceneComponent* On) -> AActor*
		{
			AActor* const One = User.GetWorld()->SpawnActor<AActor>();
			USceneComponent* const Root = NewObject<USceneComponent>(One);
			One->SetRootComponent(Root);
			Root->RegisterComponent();
			One->SetActorLocation(Place.At);
			if (On)
			{
				One->AttachToComponent(On, FAttachmentTransformRules::KeepWorldTransform);
			}
			CallsShown.Begun.Add({Moment, One});
			return One;
		},
		[](AActor& Shown)
		{
			const auto* const One = CallsShown.Begun.FindByPredicate([&Shown](const auto& Each) { return Each.Value == &Shown; });
			if (!One)
			{
				return false;
			}
			++CallsShown.Ended.FindOrAdd(One->Key);
			Shown.Destroy();
			return true;
		}};

	/** A world, and the moments shown in it. */
	struct FCallsScene
	{
		explicit FCallsScene(const TArray<EMoment>& Moments) : World(CataclysmTestWorld::MakeWorldThatHasBegunPlay()), Answer(true)
		{
			CallsShown = FCallsShown();
			CallsShown.At = Moments;
			Answer.InPlaceOfTheOtherLooks.Add(&CallsLook);
		}

		~FCallsScene()
		{
			World->DestroyWorld(/*bInformEngineOfWorld=*/false);
			CallsShown = FCallsShown();
		}

		/** What was asked of the tests' own look at this moment, on `Body` when one is given. An effect of the table has a path. */
		TArray<FAsked> Asked(EMoment Moment, const AActor* Body = nullptr) const
		{
			return Answer.Asked.FilterByPredicate([&](const FAsked& One)
			{ return !One.Path && One.Moment == Moment && (!Body || One.Body.Get() == Body); });
		}

		/** How many of those that last stand now. */
		int32 Standing(EMoment Moment) const
		{
			return CallsShown.Begun.FilterByPredicate([Moment](const auto& Each) { return Each.Key == Moment && Each.Value.IsValid(); }).Num();
		}

		UWorld* World;
		FCataclysmSkillVisuals::FScopedTestAnswer Answer;
		const CataclysmTestWorld::FScopedCritRoll NeverCrits{100.0f};
	};

	double CallsApart(const FVector& One, const FVector& Other) { return FVector::Dist2D(One, Other); }
}

// The whole name stands at each test: `unreal_build.declared_tests()` reads the first text behind the class.
#define CATACLYSM_VOID_CALLS_TEST(Class, Name) \
	IMPLEMENT_SIMPLE_AUTOMATION_TEST(Class, Name, \
									 EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

CATACLYSM_VOID_CALLS_TEST(FCataclysmVoidCallsAppetiteTest, "Cataclysm.VoidEnchantmentCalls.AppetitesKillIsSeenGoingFromTheDeadToTheNextOne")

/** The kill of `CataclysmVoidDeathEnchantmentTests.cpp`. THE CONTROL: without the row nothing goes on. */
bool FCataclysmVoidCallsAppetiteTest::RunTest(const FString&)
{
	using namespace CataclysmVoidEnchantmentCallsTest;
	FCallsScene Scene({EMoment::HandedOn});
	for (const bool bWorn : {true, false})
	{
		const FVector Here = bWorn ? FVector::ZeroVector : CallsWithoutTheRow;
		FLastVoidFighter User(Scene.World, Here);
		FLastVoidCreature Eaten(Scene.World, Here + CallsMetres(2.0f, 0.0f));
		FLastVoidCreature Next(Scene.World, Here + CallsMetres(5.0f, 0.0f));
		UCataclysmStrikeSkill* Swing = User.Grant<UCataclysmStrikeSkill>(ECataclysmAbilitySlot::BasicAttack,
			TEXT("Radius=3; Angle=90; MaxTargets=1"), TEXT("Swing"));
		UCataclysmSelfBuffSkill* Skill = User.GrantRow<UCataclysmSelfBuffSkill>(TEXT("Void_Fist_Support"));
		if (!TestTrue(TEXT("set-up: the skill and a swing"), Skill && Swing)
			|| (bWorn && !TestEqual(TEXT("set-up: the row"), WearVoidRow(User, TEXT("Positive_When_Appetite_kills_an_enemy_the_health_it_stil")), 1))
			|| !TestTrue(TEXT("set-up: it is used"), User.Use(Skill)))
		{
			return false;
		}
		Eaten.LeaveAt(5.0f);
		Swing->SwingOnce();
		TestTrue(TEXT("set-up: Appetite kills it"), Eaten.IsDead());
		const TArray<FAsked> Seen = Scene.Asked(EMoment::HandedOn, Next.Actor);
		if (TestEqual(TEXT("**HOW OFTEN IT GOES ON TO THE NEXT**"), Seen.Num(), bWorn ? 1 : 0) && bWorn)
		{
			TestTrue(TEXT("from where the dead one stood"), CallsApart(Seen[0].At, Here + CallsMetres(2.0f, 0.0f)) < 5.0);
			TestTrue(TEXT("to where the next one is"), CallsApart(Seen[0].Toward, Here + CallsMetres(5.0f, 0.0f)) < 5.0);
			TestEqual(TEXT("as Appetite's own look"), Seen[0].SkillRow, FName(TEXT("Void_Fist_Support")));
		}
	}
	return true;
}

CATACLYSM_VOID_CALLS_TEST(FCataclysmVoidCallsDragsTest, "Cataclysm.VoidEnchantmentCalls.WhatBeckonSwallowAndSnatchDragBecauseOfARowIsSeenBeingDragged")

/**
 * Beckon's splintered one 8 m behind, Swallow's enemy 7 m ahead, and what Snatch brings to its user's feet. THE CONTROLS: a boss, which
 * Swallow does not move, and one that Beckon leaves alone.
 */
bool FCataclysmVoidCallsDragsTest::RunTest(const FString&)
{
	using namespace CataclysmVoidEnchantmentCallsTest;
	FCallsScene Scene({EMoment::Dragged});
	{
		FLastVoidFighter User(Scene.World, FVector::ZeroVector);
		FLastVoidCreature Splintered(Scene.World, CallsMetres(-8.0f, 0.0f));
		FLastVoidCreature Clean(Scene.World, CallsMetres(0.0f, 8.0f));
		Splintered.System->AddLooseGameplayTag(UCataclysmDebuffs::VoidSplinterTag());
		UCataclysmStrikeSkill* Skill = User.GrantRow<UCataclysmStrikeSkill>(TEXT("Void_Fist_Heavy"));
		if (!TestNotNull(TEXT("set-up: Beckon"), Skill)
			|| !TestEqual(TEXT("set-up: its row"), WearVoidRow(User, TEXT("Positive_Beckon_also_drags_every_splintered_enemy_within")), 2)
			|| !TestTrue(TEXT("set-up: it is used"), User.UseAimedAt(Skill, CallsMetres(5.0f, 0.0f))))
		{
			return false;
		}
		const TArray<FAsked> Seen = Scene.Asked(EMoment::Dragged, Splintered.Actor);
		if (TestEqual(TEXT("**BECKON: the splintered one is seen being dragged**"), Seen.Num(), 1))
		{
			TestTrue(TEXT("from where it stood"), CallsApart(Seen[0].At, CallsMetres(-8.0f, 0.0f)) < 5.0);
			TestTrue(TEXT("to where it is"), CallsApart(Seen[0].Toward, Splintered.Actor->GetActorLocation()) < 5.0);
		}
		TestEqual(TEXT("control: the one it leaves alone is not"), Scene.Asked(EMoment::Dragged, Clean.Actor).Num(), 0);
	}
	{
		const FVector BossUserAt = CallsMetres(0.0f, 40.0f);
		FLastVoidFighter User(Scene.World, FVector::ZeroVector);
		FLastVoidFighter BossUser(Scene.World, BossUserAt);
		FLastVoidCreature Ahead(Scene.World, CallsMetres(7.0f, 0.0f));
		FLastVoidCreature Boss(Scene.World, BossUserAt + CallsMetres(7.0f, 0.0f), ACataclysmEnemyCharacter::FirstBossRarityStep);
		for (const FLastVoidFighter* Who : {&User, &BossUser})
		{
			UCataclysmStrikeSkill* Skill = Who->GrantRow<UCataclysmStrikeSkill>(TEXT("Void_Fist_Ultimate"));
			if (!TestNotNull(TEXT("set-up: Swallow"), Skill)
				|| !TestEqual(TEXT("set-up: its row"), WearVoidRow(*Who, TEXT("Positive_Swallow_reaches_up_to_8_meters_the_enemy_is_dra")), 1)
				|| !TestTrue(TEXT("set-up: it is used"), Who->UseAimedAt(Skill, Who->Actor->GetActorLocation() + CallsMetres(8.0f, 0.0f))))
			{
				return false;
			}
		}
		const TArray<FAsked> Seen = Scene.Asked(EMoment::Dragged, Ahead.Actor);
		if (TestEqual(TEXT("**SWALLOW: its enemy is seen being dragged**"), Seen.Num(), 1))
		{
			TestTrue(TEXT("from 7 m away"), CallsApart(Seen[0].At, CallsMetres(7.0f, 0.0f)) < 5.0);
		}
		TestTrue(TEXT("control: the boss is struck"), Boss.Lost() > 0.0f);
		TestEqual(TEXT("control: and not seen being dragged"), Scene.Asked(EMoment::Dragged, Boss.Actor).Num(), 0);
	}
	{
		FLastVoidFighter User(Scene.World, FVector::ZeroVector);
		FLastVoidCreature Seized(Scene.World, CallsMetres(10.0f, 2.0f));
		UCataclysmProjectileSkill* Skill = User.GrantRow<UCataclysmProjectileSkill>(TEXT("Void_Whip_Special"));
		if (!TestNotNull(TEXT("set-up: Snatch"), Skill)
			|| !TestEqual(TEXT("set-up: its row"), WearVoidRow(User, TEXT("Positive_The_arms_of_Snatch_bring_what_they_seize_to_your")), 1)
			|| !TestTrue(TEXT("set-up: it is used"), User.UseAimedAt(Skill, CallsMetres(10.0f, 0.0f))))
		{
			return false;
		}
		const TArray<FAsked> Seen = Scene.Asked(EMoment::Dragged, Seized.Actor);
		if (TestEqual(TEXT("**SNATCH: what it seizes is seen being dragged**"), Seen.Num(), 1))
		{
			TestTrue(TEXT("to its user's feet"), CallsApart(Seen[0].Toward, FVector::ZeroVector) < LastVoidHeapedCm);
		}
	}
	return true;
}

CATACLYSM_VOID_CALLS_TEST(FCataclysmVoidCallsPounceTest, "Cataclysm.VoidEnchantmentCalls.EveryLeapOfPounceIsSeenLeavingLandingAndHoldingAsTheFirstIs")

/**
 * Three creatures 5 m apart, each leapt to in turn. BY A PLAYER CHARACTER: what holds a struck enemy is shown for a user that is a character.
 * Its leap takes 0.3 seconds, and each further one comes 0.3 seconds after the landing before it.
 */
bool FCataclysmVoidCallsPounceTest::RunTest(const FString&)
{
	using namespace CataclysmVoidEnchantmentCallsTest;
	FCallsScene Scene({EMoment::Leave, EMoment::Arrive, EMoment::Hit, EMoment::Pinned});
	const FVector Landing = CallsMetres(7.0f, 0.0f);
	FStandPlayer Who(Scene.World);
	if (!TestTrue(TEXT("set-up: a player whose skills find its cursor"), Who.IsReady()))
	{
		return false;
	}
	TArray<TUniquePtr<FLastVoidCreature>> Line;
	for (int32 Place = 0; Place < 3; ++Place)
	{
		Line.Add(MakeUnique<FLastVoidCreature>(Scene.World, Landing + CallsMetres(5.0f * Place, 0.0f)));
	}
	UCataclysmMovementSkill* Skill = Who.GrantRow<UCataclysmMovementSkill>(TEXT("Void_Fist_Movement"));
	if (!TestNotNull(TEXT("set-up: Pounce"), Skill)
		|| !TestEqual(TEXT("set-up: its row"), WearVoidRowOn(*Who.System, TEXT("Positive_After_landing_Pounce_leaps_on_to_the_nearest_en")), 2))
	{
		return false;
	}
	Who.Fill(/*Attack=*/100.0f);
	if (!TestTrue(TEXT("set-up: it is used"), Who.UseAt(Skill, Landing)))
	{
		return false;
	}
	CataclysmTestWorld::RunClock(Scene.World, 0.45f);
	TestEqual(TEXT("set-up: one landing at first"), Scene.Asked(EMoment::Arrive).Num(), 1);
	CataclysmTestWorld::RunClock(Scene.World, 1.2f);
	TestEqual(TEXT("**THREE ARE SEEN LANDING**"), Scene.Asked(EMoment::Arrive).Num(), 3);
	const TArray<FAsked> Left = Scene.Asked(EMoment::Leave);
	const TArray<FAsked> Came = Scene.Asked(EMoment::Arrive);
	if (TestEqual(TEXT("**AND THREE LEAVING**"), Left.Num(), 3) && Came.Num() == 3)
	{
		TestTrue(TEXT("the second from where the first landed"), CallsApart(Left[1].At, Came[0].At) < 5.0);
		TestTrue(TEXT("and lands somewhere else"), CallsApart(Came[1].At, Came[0].At) > 2.0 * LastVoidMetre);
	}
	for (const TUniquePtr<FLastVoidCreature>& Each : Line)
	{
		TestTrue(TEXT("**EACH IS SEEN STRUCK**"), Scene.Asked(EMoment::Hit, Each->Actor).Num() >= 1);
		TestTrue(TEXT("**AND HELD**"), Scene.Asked(EMoment::Pinned, Each->Actor).Num() >= 1);
	}
	return true;
}

CATACLYSM_VOID_CALLS_TEST(FCataclysmVoidCallsRipAwayTest, "Cataclysm.VoidEnchantmentCalls.RipAwaysBlowSaysThatItTearsAnEyeOutOnlyWithItsRow")

bool FCataclysmVoidCallsRipAwayTest::RunTest(const FString&)
{
	using namespace CataclysmVoidEnchantmentCallsTest;
	FCallsScene Scene({EMoment::Hit});
	for (const bool bWorn : {true, false})
	{
		const FVector Here = bWorn ? FVector::ZeroVector : CallsWithoutTheRow;
		FLastVoidFighter User(Scene.World, Here);
		FLastVoidCreature Struck(Scene.World, Here + CallsMetres(1.8f, 0.0f));
		UCataclysmStrikeSkill* Skill = User.GrantRow<UCataclysmStrikeSkill>(TEXT("Void_Fist_Special"));
		if (!TestNotNull(TEXT("set-up: Rip Away"), Skill)
			|| (bWorn && !TestEqual(TEXT("set-up: its row"), WearVoidRow(User, TEXT("Positive_Rip_Away_tears_out_an_eye_the_enemy_goes_mad_fo")), 1))
			|| !TestTrue(TEXT("set-up: it is used"), User.Use(Skill)))
		{
			return false;
		}
		const TArray<FAsked> Seen = Scene.Asked(EMoment::Hit, Struck.Actor);
		if (TestTrue(TEXT("set-up: the blow is seen"), Seen.Num() >= 1))
		{
			TestEqual(TEXT("**WHETHER IT TEARS SOMETHING OUT**"), Seen[0].bTearsSomethingOut, bWorn);
		}
	}
	return true;
}

CATACLYSM_VOID_CALLS_TEST(FCataclysmVoidCallsFeedingDarkTest, "Cataclysm.VoidEnchantmentCalls.FeedingDarkIsSeenBitingOneThatFallsBelowHalfOnceAndOnlyWithItsRow")

bool FCataclysmVoidCallsFeedingDarkTest::RunTest(const FString&)
{
	using namespace CataclysmVoidEnchantmentCallsTest;
	FCallsScene Scene({EMoment::Eaten});
	for (const bool bWorn : {true, false})
	{
		const FVector Here = bWorn ? FVector::ZeroVector : CallsWithoutTheRow;
		FLastVoidFighter User(Scene.World, Here);
		FLastVoidCreature Wounded(Scene.World, Here + CallsMetres(5.0f, 0.0f));
		UCataclysmAuraSkill* Skill = User.GrantRow<UCataclysmAuraSkill>(TEXT("Void_All_Aura"));
		if (!TestNotNull(TEXT("set-up: Feeding Dark"), Skill)
			|| (bWorn && !TestEqual(TEXT("set-up: its row"), WearVoidRow(User, TEXT("Positive_The_first_time_an_enemy_within_Feeding_Dark_fall")), 1))
			|| !TestTrue(TEXT("set-up: it is switched on"), User.Use(Skill)))
		{
			return false;
		}
		Wounded.LeaveAt(45.0f);
		CataclysmTestWorld::RunClock(Scene.World, 2.2f);
		TestFalse(TEXT("set-up: it lives"), Wounded.IsDead());
		const TArray<FAsked> Seen = Scene.Asked(EMoment::Eaten, Wounded.Actor);
		if (TestEqual(TEXT("**HOW OFTEN IT IS SEEN BITTEN**"), Seen.Num(), bWorn ? 1 : 0) && bWorn)
		{
			TestTrue(TEXT("toward the user"), CallsApart(Seen[0].Toward, Here) < 5.0);
		}
	}
	return true;
}

CATACLYSM_VOID_CALLS_TEST(FCataclysmVoidCallsGrownArmsTest, "Cataclysm.VoidEnchantmentCalls.TheArmsThatGrowWhereOneDiesInGraspingDarkAreSeenThereUntilItEnds")

bool FCataclysmVoidCallsGrownArmsTest::RunTest(const FString&)
{
	using namespace CataclysmVoidEnchantmentCallsTest;
	FCallsScene Scene({EMoment::HoldsAPlace});
	FLastVoidFighter User(Scene.World, FVector::ZeroVector);
	FLastVoidCreature Dies(Scene.World, CallsMetres(4.5f, 0.0f));
	FLastVoidCreature DiesToo(Scene.World, CallsMetres(0.0f, 4.0f));
	UCataclysmAuraSkill* Skill = User.GrantRow<UCataclysmAuraSkill>(TEXT("Void_Whip_Support"));
	if (!TestNotNull(TEXT("set-up: Grasping Dark"), Skill)
		|| !TestEqual(TEXT("set-up: its row"), WearVoidRow(User, TEXT("Positive_Where_an_enemy_dies_in_Grasping_Dark_more_arms")), 2)
		|| !TestTrue(TEXT("set-up: it is used"), User.Use(Skill)))
	{
		return false;
	}
	CataclysmTestWorld::RunClock(Scene.World, 0.5f);
	TestEqual(TEXT("control: none before a death"), Scene.Asked(EMoment::HoldsAPlace).Num(), 0);
	const FVector Fell = Dies.Actor->GetActorLocation();
	UCataclysmSkillEffects::ApplyDirectDamage(User.Actor, Dies.Actor, 1.0e7f);
	const TArray<FAsked> Seen = Scene.Asked(EMoment::HoldsAPlace);
	if (TestEqual(TEXT("**SEEN AT ONCE**"), Seen.Num(), 1))
	{
		TestTrue(TEXT("where it died"), CallsApart(Seen[0].At, Fell) < 5.0);
		TestEqual(TEXT("as wide as they reach"), Seen[0].DrawnCm, 3.0f * LastVoidMetre, 0.1f);
	}
	CataclysmTestWorld::RunClock(Scene.World, 2.5f);
	TestEqual(TEXT("the pulses do not begin it anew"), Scene.Asked(EMoment::HoldsAPlace).Num(), 1);
	UCataclysmSkillEffects::ApplyDirectDamage(User.Actor, DiesToo.Actor, 1.0e7f);
	TestEqual(TEXT("a second death, a second place"), Scene.Standing(EMoment::HoldsAPlace), 2);
	CallsShown.Begun[0].Value->Destroy();
	CataclysmTestWorld::RunClock(Scene.World, 1.1f);
	TestEqual(TEXT("**ONE THAT WAS ENDED FOR ANOTHER COMES BACK**"), Scene.Standing(EMoment::HoldsAPlace), 2);
	CataclysmTestWorld::RunClock(Scene.World, 5.0f);
	TestFalse(TEXT("set-up: it is over"), Skill->IsActive());
	TestEqual(TEXT("**AND ALL ARE GONE WITH IT**"), Scene.Standing(EMoment::HoldsAPlace), 0);
	return true;
}

CATACLYSM_VOID_CALLS_TEST(FCataclysmVoidCallsBoundTest, "Cataclysm.VoidEnchantmentCalls.WhomCrackTogetherBindsWearsItForThreeSecondsAndAHitIsSeenRunningToTheOthers")

/** A player character, whose hits are announced as they are in play. Eight are struck and six bound. */
bool FCataclysmVoidCallsBoundTest::RunTest(const FString&)
{
	using namespace CataclysmVoidEnchantmentCallsTest;
	FCallsScene Scene({EMoment::Cursed, EMoment::HandedOn});
	FStandPlayer Who(Scene.World);
	if (!TestTrue(TEXT("set-up: a player whose skills find its cursor"), Who.IsReady()))
	{
		return false;
	}
	TArray<TUniquePtr<FLastVoidCreature>> Crowd;
	for (const FVector& Place : {CallsMetres(4.8f, 0.0f), CallsMetres(4.2f, 1.2f), CallsMetres(4.2f, -1.2f), CallsMetres(3.4f, 0.6f),
								 CallsMetres(3.4f, -0.6f), CallsMetres(2.6f, 0.7f), CallsMetres(2.6f, -0.7f), CallsMetres(1.8f, 0.0f)})
	{
		Crowd.Add(MakeUnique<FLastVoidCreature>(Scene.World, Place));
	}
	UCataclysmStrikeSkill* Skill = Who.GrantRow<UCataclysmStrikeSkill>(TEXT("Void_Whip_Heavy"));
	if (!TestNotNull(TEXT("set-up: Crack Together"), Skill)
		|| !TestEqual(TEXT("set-up: its row"), WearVoidRowOn(*Who.System, TEXT("Positive_The_enemies_Crack_Together_drags_to_one_place_ar")), 3))
	{
		return false;
	}
	Who.Fill(/*Attack=*/100.0f);
	TestTrue(TEXT("set-up: it is used"), Who.UseAt(Skill, CallsMetres(5.0f, 0.0f)));
	for (int32 Each = 0; Each < 50 && Skill->IsWaitingForTheSwingToConnect(); ++Each)
	{
		CataclysmTestWorld::RunClock(Scene.World, 0.05f);
	}
	TestEqual(TEXT("**SIX WEAR IT**"), Scene.Standing(EMoment::Cursed), 6);
	const auto Lit = [&Scene]() { return Scene.Asked(EMoment::HandedOn).Num(); };
	const int32 Before = Lit();
	Who.Hit(*Crowd[0]);
	TestEqual(TEXT("**A HIT RUNS TO THE FIVE OTHERS**"), Lit() - Before, 5);
	for (const FAsked& One : Scene.Asked(EMoment::HandedOn))
	{
		TestTrue(TEXT("from the one struck to another"), One.Body.Get() != Crowd[0]->Actor
			&& CallsApart(One.At, Crowd[0]->Actor->GetActorLocation()) < 5.0);
	}
	Who.Hit(*Crowd[0]);
	TestEqual(TEXT("a second in the same moment is not seen"), Lit() - Before, 5);
	CataclysmTestWorld::RunClock(Scene.World, 0.3f);
	Who.Hit(*Crowd[0]);
	TestEqual(TEXT("and one a little later is"), Lit() - Before, 10);
	TestEqual(TEXT("they wear it still"), Scene.Standing(EMoment::Cursed), 6);
	// BY A SMALL BLOW TO ONE ALMOST DEAD: a fifth of it reaches the others, whom a great one would kill too.
	Crowd[0]->LeaveAt(0.05f);
	Who.Hit(*Crowd[0]);
	TestTrue(TEXT("set-up: it dies"), Crowd[0]->IsDead());
	TestFalse(TEXT("set-up: and nobody else does"), Crowd.ContainsByPredicate([&Crowd](const TUniquePtr<FLastVoidCreature>& Each)
	{ return Each != Crowd[0] && Each->IsDead(); }));
	CataclysmTestWorld::RunClock(Scene.World, 0.3f);
	TestEqual(TEXT("one that died wears it no more"), Scene.Standing(EMoment::Cursed), 5);
	CataclysmTestWorld::RunClock(Scene.World, 2.8f);
	TestEqual(TEXT("**AND NOBODY DOES AFTER THREE SECONDS**"), Scene.Standing(EMoment::Cursed), 0);
	return true;
}

CATACLYSM_VOID_CALLS_TEST(FCataclysmVoidCallsManyArmsTest, "Cataclysm.VoidEnchantmentCalls.ThePointManyArmsComesOutOfIsSeenForTheWholeUse")

bool FCataclysmVoidCallsManyArmsTest::RunTest(const FString&)
{
	using namespace CataclysmVoidEnchantmentCallsTest;
	FCallsScene Scene({EMoment::HoldsAPlace});
	for (const bool bWorn : {true, false})
	{
		const FVector Here = bWorn ? FVector::ZeroVector : CallsWithoutTheRow;
		const FVector Point = Here + CallsMetres(10.0f, 0.0f);
		FLastVoidFighter User(Scene.World, Here);
		UCataclysmStrikeSkill* Skill = User.GrantRow<UCataclysmStrikeSkill>(TEXT("Void_Whip_Ultimate"));
		if (!TestNotNull(TEXT("set-up: Many Arms"), Skill)
			|| (bWorn && !TestEqual(TEXT("set-up: its row"), WearVoidRow(User, TEXT("Positive_Many_Arms_comes_out_of_a_point_up_to_10_meters_a")), 1))
			|| !TestTrue(TEXT("set-up: it is used"), User.UseAimedAt(Skill, Point)))
		{
			return false;
		}
		TestEqual(TEXT("**WHETHER IT IS SEEN**"), Scene.Standing(EMoment::HoldsAPlace), bWorn ? 1 : 0);
		if (!bWorn)
		{
			continue;
		}
		const TArray<FAsked> Seen = Scene.Asked(EMoment::HoldsAPlace);
		if (TestEqual(TEXT("once"), Seen.Num(), 1))
		{
			TestTrue(TEXT("at the point"), CallsApart(Seen[0].At, Point) < 5.0);
			TestEqual(TEXT("as wide as it reaches"), Seen[0].DrawnCm, Skill->SwingReachCm(), 0.1f);
		}
		CataclysmTestWorld::RunClock(Scene.World, 1.1f);
		TestTrue(TEXT("set-up: it lashes on"), Skill->IsActive());
		TestEqual(TEXT("one for all its lashes"), Scene.Asked(EMoment::HoldsAPlace).Num(), 1);
		TestEqual(TEXT("which stands"), Scene.Standing(EMoment::HoldsAPlace), 1);
		User.System->CancelAbilityHandle(Skill->GetCurrentAbilitySpecHandle());
		TestEqual(TEXT("**AND GOES WITH THE USE**"), Scene.Standing(EMoment::HoldsAPlace), 0);
	}
	return true;
}

CATACLYSM_VOID_CALLS_TEST(FCataclysmVoidCallsUnderTest, "Cataclysm.VoidEnchantmentCalls.DraggedUnderIsSeenGoingDownThenWhereItWillComeUpAndThenComingUp")

/** Held, turned to another side, and let go before a wall. */
bool FCataclysmVoidCallsUnderTest::RunTest(const FString&)
{
	using namespace CataclysmVoidEnchantmentCallsTest;
	FCallsScene Scene({EMoment::Leave, EMoment::Way, EMoment::Arrive, EMoment::Under});
	FLastVoidFighter User(Scene.World, FVector::ZeroVector);
	User.StopAtWalls();
	LastVoidWall(Scene.World, CallsMetres(0.0f, 6.0f), FVector(300.0f, 20.0f, 300.0f));
	UCataclysmMovementSkill* Skill = User.GrantRow<UCataclysmMovementSkill>(TEXT("Void_Whip_Movement"));
	if (!TestNotNull(TEXT("set-up: Dragged Under"), Skill)
		|| !TestEqual(TEXT("set-up: its row"), WearVoidRow(User, TEXT("Positive_Hold_Dragged_Under_to_stay_under_the_floor_for_u")), 2)
		|| !TestTrue(TEXT("set-up: it is pressed"), User.Use(Skill))
		|| !TestTrue(TEXT("set-up: and it is under"), Skill->bUnderTheFloor))
	{
		return false;
	}
	const TArray<FAsked> Left = Scene.Asked(EMoment::Leave);
	if (TestEqual(TEXT("**SEEN GOING DOWN AT THE PRESS**"), Left.Num(), 1))
	{
		TestTrue(TEXT("where it stands"), CallsApart(Left[0].At, FVector::ZeroVector) < 5.0);
	}
	TestEqual(TEXT("and not coming up yet"), Scene.Asked(EMoment::Arrive).Num(), 0);
	if (!TestEqual(TEXT("**AND WHERE IT WILL COME UP IS SHOWN**"), Scene.Standing(EMoment::Under), 1))
	{
		return false;
	}
	AActor* const Sign = CallsShown.Begun.Last().Value.Get();
	TestTrue(TEXT("12 m ahead"), CallsApart(Sign->GetActorLocation(), CallsMetres(12.0f, 0.0f)) < 5.0);
	User.Actor->SetActorRotation(FRotator(0.0f, 90.0f, 0.0f));
	CataclysmTestWorld::RunClock(Scene.World, 0.2f);
	const FVector Shown = Sign->GetActorLocation();
	TestTrue(FString::Printf(TEXT("**IT FOLLOWS THE AIM, TO BEFORE THE WALL** (%s)"), *Shown.ToString()),
			 FMath::Abs(Shown.X) < 5.0 && Shown.Y > 5.0 * LastVoidMetre && Shown.Y < 5.8 * LastVoidMetre);
	TestEqual(TEXT("the same one"), Scene.Asked(EMoment::Under).Num(), 1);
	Skill->InputReleased(Skill->GetCurrentAbilitySpecHandle(), Skill->GetCurrentActorInfo(), Skill->GetCurrentActivationInfo());
	TestTrue(TEXT("let go it comes up where that was"), CallsApart(User.Actor->GetActorLocation(), Shown) < 60.0);
	TestEqual(TEXT("**WHICH IS GONE**"), Scene.Standing(EMoment::Under), 0);
	const TArray<FAsked> Came = Scene.Asked(EMoment::Arrive);
	if (TestEqual(TEXT("**AND IT IS SEEN COMING UP**"), Came.Num(), 1))
	{
		TestTrue(TEXT("there"), CallsApart(Came[0].At, User.Actor->GetActorLocation()) < 5.0);
	}
	TestEqual(TEXT("it is not seen going down a second time"), Scene.Asked(EMoment::Leave).Num(), 1);
	TestEqual(TEXT("nor on its way"), Scene.Asked(EMoment::Way).Num(), 0);

	CataclysmTestWorld::RunClock(Scene.World, 0.1f);
	FLastVoidFighter Cut(Scene.World, CallsWithoutTheRow);
	UCataclysmMovementSkill* CutSkill = Cut.GrantRow<UCataclysmMovementSkill>(TEXT("Void_Whip_Movement"));
	if (TestTrue(TEXT("set-up: a second fighter goes under"), CutSkill
			&& WearVoidRow(Cut, TEXT("Positive_Hold_Dragged_Under_to_stay_under_the_floor_for_u")) == 2 && Cut.Use(CutSkill)))
	{
		TestEqual(TEXT("set-up: shown"), Scene.Standing(EMoment::Under), 1);
		Cut.System->CancelAbilityHandle(CutSkill->GetCurrentAbilitySpecHandle());
		TestEqual(TEXT("cut short, it is gone too"), Scene.Standing(EMoment::Under), 0);
	}
	return true;
}

CATACLYSM_VOID_CALLS_TEST(FCataclysmVoidCallsWaitingArmsTest, "Cataclysm.VoidEnchantmentCalls.SnatchsWaitingArmsAreSeenUntilTheySeizeOneOrTheirTimeOrTheirFloorIsOver")

bool FCataclysmVoidCallsWaitingArmsTest::RunTest(const FString&)
{
	using namespace CataclysmVoidEnchantmentCallsTest;
	FCallsScene Scene({EMoment::HoldsAPlace, EMoment::Dragged, EMoment::Pinned});
	enum class EEnds { Seizes, InTime, WithItsFloor };
	int32 Place = 0;
	for (const EEnds Each : {EEnds::Seizes, EEnds::InTime, EEnds::WithItsFloor})
	{
		const FVector Here = CallsWithoutTheRow * static_cast<float>(Place++);
		const FVector Point = Here + CallsMetres(8.0f, 0.0f);
		FLastVoidFighter User(Scene.World, Here);
		FLastVoidCreature Comes(Scene.World, Point + CallsMetres(0.0f, 9.0f));
		UCataclysmProjectileSkill* Skill = User.GrantRow<UCataclysmProjectileSkill>(TEXT("Void_Whip_Special"));
		if (!TestNotNull(TEXT("set-up: Snatch"), Skill)
			|| !TestEqual(TEXT("set-up: its row"), WearVoidRow(User, TEXT("Positive_The_arms_of_Snatch_stay_at_the_point_for_5_secon")), 2)
			|| !TestTrue(TEXT("set-up: it is used"), User.UseAimedAt(Skill, Point)))
		{
			return false;
		}
		if (!TestEqual(TEXT("**THE ARMS ARE SEEN WAITING**"), Scene.Standing(EMoment::HoldsAPlace), 1))
		{
			return false;
		}
		const FAsked Seen = Scene.Asked(EMoment::HoldsAPlace).Last();
		TestTrue(TEXT("at the point"), CallsApart(Seen.At, Point) < 5.0);
		TestEqual(TEXT("as wide as they reach"), Seen.DrawnCm, 3.0f * LastVoidMetre, 0.1f);
		CataclysmTestWorld::RunClock(Scene.World, 0.8f);
		TestEqual(TEXT("still waiting"), Scene.Standing(EMoment::HoldsAPlace), 1);
		if (Each == EEnds::Seizes)
		{
			const FVector Stood = Point + CallsMetres(0.0f, 2.5f);
			Comes.Actor->SetActorLocation(FVector(Stood.X, Stood.Y, Comes.Actor->GetActorLocation().Z));
			CataclysmTestWorld::RunClock(Scene.World, 0.1f);
			const TArray<FAsked> Dragged = Scene.Asked(EMoment::Dragged, Comes.Actor);
			if (TestEqual(TEXT("**THE ONE THEY SEIZE IS SEEN BEING DRAGGED**"), Dragged.Num(), 1))
			{
				TestTrue(TEXT("from where it stood"), CallsApart(Dragged[0].At, Stood) < 5.0);
			}
			TestEqual(TEXT("**AND HELD**"), Scene.Asked(EMoment::Pinned, Comes.Actor).Num(), 1);
		}
		else if (Each == EEnds::InTime)
		{
			CataclysmTestWorld::RunClock(Scene.World, 4.5f);
		}
		else
		{
			TestTrue(TEXT("set-up: its floor goes"), FCataclysmUntilOver::EndAll(*Scene.World) >= 1);
			// THE CLOCK LETS GO OF WHAT IT ASKED WHEN IT NEXT REACHES IT, at most 0.05 seconds later. Four seconds of their time were left.
			CataclysmTestWorld::RunClock(Scene.World, 0.1f);
		}
		TestEqual(TEXT("**AND THEN THE ARMS ARE GONE**"), Scene.Standing(EMoment::HoldsAPlace), 0);
	}
	return true;
}

CATACLYSM_VOID_CALLS_TEST(FCataclysmVoidCallsFrightensTest, "Cataclysm.VoidEnchantmentCalls.SwallowsKillIsSeenFrighteningOnceAndOnlyWhenSomebodyRuns")

bool FCataclysmVoidCallsFrightensTest::RunTest(const FString&)
{
	using namespace CataclysmVoidEnchantmentCallsTest;
	FCallsScene Scene({EMoment::Frightens});
	for (const bool bSomebodyRuns : {true, false})
	{
		const FVector Here = bSomebodyRuns ? FVector::ZeroVector : CallsWithoutTheRow;
		FLastVoidFighter User(Scene.World, Here);
		FLastVoidCreature Eaten(Scene.World, Here + CallsMetres(2.0f, 0.0f));
		// A BOSS DOES NOT RUN.
		FLastVoidCreature Other(Scene.World, Here + CallsMetres(-5.0f, 0.0f), bSomebodyRuns ? 0 : ACataclysmEnemyCharacter::FirstBossRarityStep);
		FLastVoidCreature Farther(Scene.World, Here + CallsMetres(-7.0f, 0.0f), bSomebodyRuns ? 0 : ACataclysmEnemyCharacter::FirstBossRarityStep);
		UCataclysmStrikeSkill* Skill = User.GrantRow<UCataclysmStrikeSkill>(TEXT("Void_Fist_Ultimate"));
		Eaten.LeaveAt(20.0f);
		if (!TestNotNull(TEXT("set-up: Swallow"), Skill)
			|| !TestEqual(TEXT("set-up: its row"), WearVoidRow(User, TEXT("Positive_When_Swallow_kills_every_other_enemy_within_8_m")), 2)
			|| !TestTrue(TEXT("set-up: it is used"), User.UseAimedAt(Skill, Here + CallsMetres(2.0f, 0.0f)))
			|| !TestTrue(TEXT("set-up: and kills"), Eaten.IsDead()))
		{
			return false;
		}
		const TArray<FAsked> Seen = Scene.Asked(EMoment::Frightens);
		if (TestEqual(TEXT("**ONCE, FOR THE FIRST ALONE**"), Seen.Num(), 1) && bSomebodyRuns)
		{
			TestTrue(TEXT("where it killed"), CallsApart(Seen[0].At, Here + CallsMetres(2.0f, 0.0f)) < 5.0);
			TestTrue(TEXT("toward the nearest that runs"), CallsApart(Seen[0].Toward, Here + CallsMetres(-5.0f, 0.0f)) < 5.0);
		}
	}
	return true;
}

CATACLYSM_VOID_CALLS_TEST(FCataclysmVoidCallsThrownTest, "Cataclysm.VoidEnchantmentCalls.WhomBeckonThrowsIsSeenThrownAndWhomItDragsIsNot")

bool FCataclysmVoidCallsThrownTest::RunTest(const FString&)
{
	using namespace CataclysmVoidEnchantmentCallsTest;
	FCallsScene Scene({EMoment::ThrownOut, EMoment::Dragged});
	for (const float AwayMetres : {1.5f, 4.0f})
	{
		const bool bThrown = AwayMetres < 2.0f;
		const FVector Here = bThrown ? FVector::ZeroVector : CallsWithoutTheRow;
		FLastVoidFighter User(Scene.World, Here);
		FLastVoidCreature One(Scene.World, Here + CallsMetres(AwayMetres, 0.0f));
		UCataclysmStrikeSkill* Skill = User.GrantRow<UCataclysmStrikeSkill>(TEXT("Void_Fist_Heavy"));
		if (!TestNotNull(TEXT("set-up: Beckon"), Skill)
			|| !TestEqual(TEXT("set-up: its row"), WearVoidRow(User, TEXT("Positive_Used_on_an_enemy_within_2_meters_of_you_Beckon")), 4)
			|| !TestTrue(TEXT("set-up: it is used"), User.UseAimedAt(Skill, Here + CallsMetres(5.0f, 0.0f))))
		{
			return false;
		}
		const TArray<FAsked> Seen = Scene.Asked(EMoment::ThrownOut, One.Actor);
		if (TestEqual(TEXT("**WHETHER IT IS SEEN THROWN**"), Seen.Num(), bThrown ? 1 : 0) && bThrown)
		{
			TestTrue(TEXT("from the user"), CallsApart(Seen[0].At, Here) < 5.0);
			TestTrue(TEXT("toward where it stood"), CallsApart(Seen[0].Toward, Here + CallsMetres(AwayMetres, 0.0f)) < 5.0);
		}
		TestEqual(TEXT("or dragged"), Scene.Asked(EMoment::Dragged, One.Actor).Num(), bThrown ? 0 : 1);
	}
	return true;
}

#undef CATACLYSM_VOID_CALLS_TEST

#endif // WITH_AUTOMATION_TESTS
