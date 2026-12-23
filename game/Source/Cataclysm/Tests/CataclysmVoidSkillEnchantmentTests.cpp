// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmSkillShape.h"
#include "AbilitySystem/CataclysmSkillTemplates.h"
#include "AbilitySystem/CataclysmStatPipeline.h"
#include "Items/CataclysmDropRoll.h"
#include "Items/CataclysmItem.h"
#include "Misc/ScopeExit.h"
#include "Tests/CataclysmTestWorld.h"
#include "Tests/CataclysmVoidSkillFixture.h"

/**
 * THE ENCHANTMENTS FOR SINGLE VOID SKILLS, PLAYED. The owner approved all 59 on 2026-12-23. The first six need no code of
 * their own: each gives a Void skill a stat another skill's enchantment already had.
 *
 * EACH TEST WEARS THE ROW OF THE GAME'S OWN TABLE and uses the skill of the game's own table, so the tables have to be
 * rebuilt from `game/Data` before they run. A row that names a wrong stat, a wrong value or a wrong skill fails here.
 * EVERY TEST HAS THE SAME USE WITHOUT THE ROW beside it as its control, 80 m away.
 */
namespace CataclysmVoidSkillEnchantmentTest
{
	using namespace CataclysmVoidLastSkillsTest;

	const FVector WithoutTheRow(0.0f, 80.0f * LastVoidMetre, 0.0f);

	/** Give `Who` the lines the benefit `Row` of the generated table gives, and no other. How many there are. */
	int32 WearVoidRow(const FLastVoidFighter& Who, const TCHAR* Row)
	{
		FCataclysmItem Item;
		Item.Base = FName(TEXT("Head_Helm"));
		FCataclysmRolledEnchantment Rolled;
		Rolled.Positive = FName(Row);
		Item.Enchantments.Add(Rolled);
		Item.EnchantmentCount = 1;

		TMap<FName, TArray<FCataclysmStatModifier>> Totals;
		const int32 Added = UCataclysmItemModifiers::AccumulateEnchantmentsInto(
			Totals, {Item}, UCataclysmItemModifiers::LoadEnchantmentEffectTable(),
			UCataclysmDropRoll::LoadPositiveEnchantmentTable(), UCataclysmDropRoll::LoadNegativeEnchantmentTable());
		TMap<FName, FCataclysmStatInputs> Inputs;
		for (const TPair<FName, TArray<FCataclysmStatModifier>>& Each : Totals)
		{
			Inputs.FindOrAdd(Each.Key).Modifiers = Each.Value;
		}
		Who.System->SetStatInputs(MoveTemp(Inputs));
		return Added;
	}

	bool IsMad(const FLastVoidCreature& Who)
	{
		return UCataclysmSkillEffects::HasTag(Who.Actor, UCataclysmSkillShapes::StatusTagFor(TEXT("Madness")));
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmVoidErasureFullCircleTest,
	"Cataclysm.VoidSkillEnchantment.ErasureSweepsAFullCircleForTwoSecondsAfterAMovementSkillEndsAndNotLater",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * "Within 2 seconds after your movement skill ends, Erasure sweeps a full circle around you". A creature stands 2 m
 * behind the fighter, whom a sweep of 140 degrees does not reach. THE CONTROLS: before any movement skill has ended, and
 * 2.3 seconds after one has, it is not struck; 1.7 seconds after, it is.
 */
bool FCataclysmVoidErasureFullCircleTest::RunTest(const FString&)
{
	using namespace CataclysmVoidSkillEnchantmentTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	const FVector Ahead(2.0f * LastVoidMetre, 0.0f, 0.0f);
	FLastVoidFighter User(World, FVector::ZeroVector);
	FLastVoidCreature InFront(World, Ahead);
	FLastVoidCreature Behind(World, -Ahead);
	UCataclysmStrikeSkill* Skill = User.GrantRow<UCataclysmStrikeSkill>(TEXT("Void_Greatsword_Heavy"));
	if (!TestNotNull(TEXT("set-up: Erasure is granted"), Skill)
		|| !TestEqual(TEXT("set-up: the row gives one line"),
					  WearVoidRow(User, TEXT("Positive_Within_2_seconds_after_your_movement_skill_ends")), 1))
	{
		return false;
	}
	const auto StrikesBehind = [&](const TCHAR* When)
	{
		// BY WHAT THE BLOW ITSELF TOOK, asked at once: a splinter left from an earlier sweep takes health with the clock.
		const float Before = Behind.Lost();
		const float FrontBefore = InFront.Lost();
		TestTrue(FString::Printf(TEXT("%s, it is used"), When), User.UseAimedAt(Skill, Ahead));
		TestTrue(FString::Printf(TEXT("%s, it strikes in front"), When), InFront.Lost() > FrontBefore);
		return Behind.Lost() > Before;
	};

	TestFalse(TEXT("control: with no movement skill ended, the one behind is not struck"), StrikesBehind(TEXT("at first")));
	User.System->NoteMovementSkillEnded();
	CataclysmTestWorld::RunClock(World, 1.7f);
	TestTrue(TEXT("1.7 seconds after one has ended, it is"), StrikesBehind(TEXT("1.7 seconds after")));
	CataclysmTestWorld::RunClock(World, 0.6f);
	TestFalse(TEXT("control: 2.3 seconds after, it is not"), StrikesBehind(TEXT("2.3 seconds after")));
	return true;
}

// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmVoidSlipOutLongerTest,
	"Cataclysm.VoidSkillEnchantment.SlipOutRunsThreeMetresFurtherForEachKillAndNeverFurtherThanTwentyEight",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * "Each enemy Slip Out kills adds 3 meters to the run, up to 28 meters". Two creatures on their last health stand in the
 * way: the run is 6 m longer, and its user still runs, untargetable, when the plain run has ended. Seven: it is 19 m
 * longer and not 21, which with its own 9 m is 28. THE CONTROLS: two that live add nothing, and two that die without the
 * row add nothing.
 *
 * THE TEST MOVES THE FIGHTERS at the row's own speed, as `Cataclysm.VoidDagger.`'s test of Slip Out does and for its
 * reason: a fighter built by hand has no movement component.
 */
bool FCataclysmVoidSlipOutLongerTest::RunTest(const FString&)
{
	using namespace CataclysmVoidSkillEnchantmentTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	struct FLane
	{
		const TCHAR* What;
		bool bRow;
		bool bTheyDie;
		int32 Enemies;
		float LongerMetres;
	};
	const FLane Lanes[] = {
		{TEXT("two killed"), true, true, 2, 6.0f},
		{TEXT("seven killed"), true, true, 7, 19.0f},
		{TEXT("control, two that live"), true, false, 2, 0.0f},
		{TEXT("control, two killed without the row"), false, true, 2, 0.0f},
	};
	for (int32 Index = 0; Index < UE_ARRAY_COUNT(Lanes); ++Index)
	{
		const FLane& Lane = Lanes[Index];
		const FVector Origin = WithoutTheRow * Index;
		FLastVoidFighter User(World, Origin);
		TArray<TUniquePtr<FLastVoidCreature>> Pack;
		for (int32 Place = 0; Place < Lane.Enemies; ++Place)
		{
			// ON BOTH SIDES OF THE PATH IN TURN, a metre from it, so that no two stand in each other.
			Pack.Add(MakeUnique<FLastVoidCreature>(
				World, Origin + FVector((2.0f + Place) * LastVoidMetre, (Place % 2 ? 1.0f : -1.0f) * LastVoidMetre, 0.0f)));
			if (Lane.bTheyDie)
			{
				Pack.Last()->Set(UCataclysmVitalAttributeSet::GetHealthAttribute(), 1.0f);
			}
		}
		UCataclysmMovementSkill* Skill = User.GrantRow<UCataclysmMovementSkill>(TEXT("Void_Dagger_Movement"));
		if (!TestNotNull(TEXT("set-up: Slip Out is granted"), Skill)
			|| (Lane.bRow
				&& !TestEqual(TEXT("set-up: the row gives one line"),
							  WearVoidRow(User, TEXT("Positive_Each_enemy_Slip_Out_kills_adds_3_meters_to_the_r")), 1)))
		{
			return false;
		}
		TestTrue(FString::Printf(TEXT("%s: it is used"), Lane.What),
				 User.UseAimedAt(Skill, Origin + FVector(9.0f * LastVoidMetre, 0.0f, 0.0f)));
		bool bRanOn = false;
		for (int32 Tenth = 1; Tenth <= 30 && Skill->IsActive(); ++Tenth)
		{
			User.Actor->SetActorLocation(Origin + FVector(1.5f * LastVoidMetre * Tenth, 0.0f, 0.0f));
			CataclysmTestWorld::RunClock(World, 0.1f);
			if (Tenth == 8)
			{
				bRanOn = Skill->IsActive() && UCataclysmSkillEffects::IsUntargetable(User.Actor);
			}
		}
		int32 Dead = 0;
		for (const TUniquePtr<FLastVoidCreature>& One : Pack)
		{
			Dead += !IsValid(One->Actor) || One->IsDead() ? 1 : 0;
		}
		TestEqual(FString::Printf(TEXT("%s: set-up, how many died"), Lane.What), Dead, Lane.bTheyDie ? Lane.Enemies : 0);
		TestFalse(FString::Printf(TEXT("%s: the run ends"), Lane.What), Skill->IsActive());
		TestEqual(FString::Printf(TEXT("%s: how much longer it is"), Lane.What), Skill->ExtendedCm,
				  Lane.LongerMetres * LastVoidMetre, 0.5f);
		TestEqual(FString::Printf(TEXT("%s: whether its user still runs untargetable 0.8 seconds on"), Lane.What), bRanOn,
				  Lane.LongerMetres > 0.0f);
	}
	return true;
}

// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmVoidLanceReturnsTest,
	"Cataclysm.VoidSkillEnchantment.LanceOfNothingComesBackAndGoesOnCountingWhatItStruckOnTheWayOut",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * "Lance of Nothing turns at its end and comes back to you, striking everything again and still counting the enemies it
 * has struck". Three creatures in a line take 100%, 120% and 140% going out. Coming back the farthest is the fourth struck
 * and takes 160%, the next 180% and the nearest 200%: each of the three has then taken 300% of one plain blow. THE
 * CONTROL: without the row they take 100%, 120% and 140%, and the first of those is the plain blow.
 */
bool FCataclysmVoidLanceReturnsTest::RunTest(const FString&)
{
	using namespace CataclysmVoidSkillEnchantmentTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	const FVector Ahead(14.0f * LastVoidMetre, 0.0f, 0.0f);
	FLastVoidFighter User(World, FVector::ZeroVector);
	FLastVoidFighter Plain(World, WithoutTheRow);
	TArray<TUniquePtr<FLastVoidCreature>> Line;
	TArray<TUniquePtr<FLastVoidCreature>> PlainLine;
	for (int32 Place = 0; Place < 3; ++Place)
	{
		const FVector At((3.0f + 3.0f * Place) * LastVoidMetre, 0.0f, 0.0f);
		Line.Add(MakeUnique<FLastVoidCreature>(World, At));
		PlainLine.Add(MakeUnique<FLastVoidCreature>(World, WithoutTheRow + At));
	}
	UCataclysmProjectileSkill* Skill = User.GrantRow<UCataclysmProjectileSkill>(TEXT("Void_Spear_Heavy"));
	UCataclysmProjectileSkill* PlainSkill = Plain.GrantRow<UCataclysmProjectileSkill>(TEXT("Void_Spear_Heavy"));
	if (!TestTrue(TEXT("set-up: Lance of Nothing is granted twice"), Skill && PlainSkill)
		|| !TestEqual(TEXT("set-up: the row gives one line"),
					  WearVoidRow(User, TEXT("Positive_Lance_of_Nothing_turns_at_its_end_and_comes_back")), 1))
	{
		return false;
	}
	TestTrue(TEXT("it is used"), User.UseAimedAt(Skill, Ahead));
	TestTrue(TEXT("and without the row"), Plain.UseAimedAt(PlainSkill, WithoutTheRow + Ahead));
	LastVoidFlyEveryShot(World);

	const float OneBlow = PlainLine[0]->Lost();
	if (!TestTrue(TEXT("control: the plain lance strikes"), OneBlow > 0.0f))
	{
		return false;
	}
	for (int32 Place = 0; Place < 3; ++Place)
	{
		TestEqual(FString::Printf(TEXT("control: enemy %d takes from the plain lance"), Place + 1), PlainLine[Place]->Lost(),
				  OneBlow * (1.0f + 0.2f * Place), 0.1f);
		TestEqual(FString::Printf(TEXT("enemy %d takes three times one blow, out and back"), Place + 1), Line[Place]->Lost(),
				  OneBlow * 3.0f, 0.2f);
	}
	return true;
}

// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmVoidAnchorFarthestTest,
	"Cataclysm.VoidSkillEnchantment.AnchorTakesTheFarthestEnemyPassesOverTheNearerOneAndDragsTheOthersToIt",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * "Anchor takes hold of the farthest enemy within 14 meters instead of the first, passing over the others". Of two
 * creatures in a line, 5 m and 11 m away, the farther is struck and held, and the one 3.5 m beside it is dragged to it;
 * the nearer is neither struck, held nor moved. THE CONTROL: without the row the nearer one is struck and held.
 */
bool FCataclysmVoidAnchorFarthestTest::RunTest(const FString&)
{
	using namespace CataclysmVoidSkillEnchantmentTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	const FVector NearAt(5.0f * LastVoidMetre, 0.0f, 0.0f);
	const FVector FarAt(11.0f * LastVoidMetre, 0.0f, 0.0f);
	const FVector Beside(0.0f, 3.5f * LastVoidMetre, 0.0f);
	FLastVoidFighter User(World, FVector::ZeroVector);
	FLastVoidCreature Near(World, NearAt);
	FLastVoidCreature Far(World, FarAt);
	FLastVoidCreature Neighbour(World, FarAt + Beside);
	FLastVoidFighter Plain(World, WithoutTheRow);
	FLastVoidCreature PlainNear(World, WithoutTheRow + NearAt);
	FLastVoidCreature PlainFar(World, WithoutTheRow + FarAt);
	UCataclysmProjectileSkill* Skill = User.GrantRow<UCataclysmProjectileSkill>(TEXT("Void_Spear_Special"));
	UCataclysmProjectileSkill* PlainSkill = Plain.GrantRow<UCataclysmProjectileSkill>(TEXT("Void_Spear_Special"));
	if (!TestTrue(TEXT("set-up: Anchor is granted twice"), Skill && PlainSkill)
		|| !TestEqual(TEXT("set-up: the row gives one line"),
					  WearVoidRow(User, TEXT("Positive_Anchor_takes_hold_of_the_farthest_enemy_within_1")), 1))
	{
		return false;
	}
	TestTrue(TEXT("it is used"), User.UseAimedAt(Skill, FarAt));
	TestTrue(TEXT("and without the row"), Plain.UseAimedAt(PlainSkill, WithoutTheRow + FarAt));
	LastVoidFlyEveryShot(World);

	TestTrue(TEXT("the farthest is struck"), Far.Lost() > 0.0f);
	TestTrue(TEXT("and held"), UCataclysmSkillEffects::IsPinned(Far.Actor));
	TestTrue(FString::Printf(TEXT("its neighbour is dragged to it (%.0f cm away)"), Neighbour.From(FarAt)),
			 Neighbour.From(FarAt) < LastVoidHeapedCm);
	TestEqual(TEXT("the nearer one is not struck"), Near.Lost(), 0.0f, 0.01f);
	TestFalse(TEXT("nor held"), UCataclysmSkillEffects::IsPinned(Near.Actor));
	TestEqual(TEXT("nor moved"), Near.From(NearAt), 0.0f, 1.0f);
	TestTrue(TEXT("control: without the row the nearer one is struck and held"),
			 PlainNear.Lost() > 0.0f && UCataclysmSkillEffects::IsPinned(PlainNear.Actor));
	TestEqual(TEXT("control: and the farther one is not struck"), PlainFar.Lost(), 0.0f, 0.01f);
	return true;
}

// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmVoidPounceOnTest,
	"Cataclysm.VoidSkillEnchantment.PounceLeapsOnTwiceAtSeventyPerCentAndHoldsAtEveryLanding",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * "After landing, Pounce leaps on to the nearest enemy within 8 meters, up to 2 more times. Each landing deals 30% less
 * damage than the first". Four creatures stand 5 m apart in a line and the fighter leaps to the first. The second and the
 * third each take 70% of what the first took, and all three are held. The fourth is not reached: two more leaps and no
 * third. THE CONTROL: without the row the second is not struck.
 */
bool FCataclysmVoidPounceOnTest::RunTest(const FString&)
{
	using namespace CataclysmVoidSkillEnchantmentTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	const FVector Landing(7.0f * LastVoidMetre, 0.0f, 0.0f);
	const FVector Next(5.0f * LastVoidMetre, 0.0f, 0.0f);
	FLastVoidFighter User(World, FVector::ZeroVector);
	TArray<TUniquePtr<FLastVoidCreature>> Line;
	for (int32 Place = 0; Place < 4; ++Place)
	{
		Line.Add(MakeUnique<FLastVoidCreature>(World, Landing + Next * Place));
	}
	FLastVoidFighter Plain(World, WithoutTheRow);
	FLastVoidCreature PlainFirst(World, WithoutTheRow + Landing);
	FLastVoidCreature PlainSecond(World, WithoutTheRow + Landing + Next);
	UCataclysmMovementSkill* Skill = User.GrantRow<UCataclysmMovementSkill>(TEXT("Void_Fist_Movement"));
	UCataclysmMovementSkill* PlainSkill = Plain.GrantRow<UCataclysmMovementSkill>(TEXT("Void_Fist_Movement"));
	if (!TestTrue(TEXT("set-up: Pounce is granted twice"), Skill && PlainSkill)
		|| !TestEqual(TEXT("set-up: the row gives two lines"),
					  WearVoidRow(User, TEXT("Positive_After_landing_Pounce_leaps_on_to_the_nearest_en")), 2))
	{
		return false;
	}
	TestTrue(TEXT("it is used"), User.UseAimedAt(Skill, Landing));
	TestTrue(TEXT("and without the row"), Plain.UseAimedAt(PlainSkill, WithoutTheRow + Landing));
	// THREE TENTHS OF A SECOND BETWEEN LEAPS, so both are made well within 1.2 seconds, and a hold lasts 2.
	CataclysmTestWorld::RunClock(World, 1.2f);

	const float First = Line[0]->Lost();
	if (!TestTrue(TEXT("the first is struck"), First > 0.0f))
	{
		return false;
	}
	TestEqual(TEXT("the second takes 70% of it"), Line[1]->Lost(), First * 0.7f, 0.1f);
	TestEqual(TEXT("the third takes 70% of it too"), Line[2]->Lost(), First * 0.7f, 0.1f);
	TestEqual(TEXT("the fourth is not reached"), Line[3]->Lost(), 0.0f, 0.01f);
	for (int32 Place = 0; Place < 3; ++Place)
	{
		TestTrue(FString::Printf(TEXT("enemy %d is held"), Place + 1), UCataclysmSkillEffects::IsPinned(Line[Place]->Actor));
	}
	TestFalse(TEXT("the use has ended"), Skill->IsActive());
	TestTrue(TEXT("control: without the row the first is struck"), PlainFirst.Lost() > 0.0f);
	TestEqual(TEXT("control: and the second is not"), PlainSecond.Lost(), 0.0f, 0.01f);
	return true;
}

// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmVoidRipAwayMadnessTest,
	"Cataclysm.VoidSkillEnchantment.RipAwayMakesTheEnemyItStrikesMadForThreeSecondsAndNeverABoss",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * "Rip Away tears out an eye: the enemy goes mad for 3 seconds and attacks whatever is nearest to it". The creature struck
 * is mad 2.7 seconds on and not 3.3 seconds on. THE CONTROLS: a boss struck by it does not go mad, and without the row
 * nobody does. What a mad creature then attacks is Madness's own rule, checked with that rule's tests.
 */
bool FCataclysmVoidRipAwayMadnessTest::RunTest(const FString&)
{
	using namespace CataclysmVoidSkillEnchantmentTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	const TCHAR* const Row = TEXT("Positive_Rip_Away_tears_out_an_eye_the_enemy_goes_mad_fo");
	const FVector InReach(1.8f * LastVoidMetre, 0.0f, 0.0f);
	FLastVoidFighter User(World, FVector::ZeroVector);
	FLastVoidCreature Struck(World, InReach);
	FLastVoidFighter OnABoss(World, WithoutTheRow * 2.0f);
	FLastVoidCreature Boss(World, WithoutTheRow * 2.0f + InReach, ACataclysmEnemyCharacter::FirstBossRarityStep);
	FLastVoidFighter Plain(World, WithoutTheRow);
	FLastVoidCreature PlainStruck(World, WithoutTheRow + InReach);
	UCataclysmStrikeSkill* Skill = User.GrantRow<UCataclysmStrikeSkill>(TEXT("Void_Fist_Special"));
	UCataclysmStrikeSkill* BossSkill = OnABoss.GrantRow<UCataclysmStrikeSkill>(TEXT("Void_Fist_Special"));
	UCataclysmStrikeSkill* PlainSkill = Plain.GrantRow<UCataclysmStrikeSkill>(TEXT("Void_Fist_Special"));
	if (!TestTrue(TEXT("set-up: Rip Away is granted three times"), Skill && BossSkill && PlainSkill)
		|| !TestEqual(TEXT("set-up: the row gives one line"), WearVoidRow(User, Row), 1)
		|| !TestEqual(TEXT("set-up: and to the second fighter"), WearVoidRow(OnABoss, Row), 1))
	{
		return false;
	}
	TestTrue(TEXT("it is used"), User.Use(Skill));
	TestTrue(TEXT("and on a boss"), OnABoss.Use(BossSkill));
	TestTrue(TEXT("and without the row"), Plain.Use(PlainSkill));
	TestTrue(TEXT("all three are struck"), Struck.Lost() > 0.0f && Boss.Lost() > 0.0f && PlainStruck.Lost() > 0.0f);
	TestTrue(TEXT("the creature is mad"), IsMad(Struck));
	TestFalse(TEXT("control: the boss is not"), IsMad(Boss));
	TestFalse(TEXT("control: nor the one struck without the row"), IsMad(PlainStruck));
	CataclysmTestWorld::RunClock(World, 2.7f);
	TestTrue(TEXT("2.7 seconds on it is still mad"), IsMad(Struck));
	CataclysmTestWorld::RunClock(World, 0.6f);
	TestFalse(TEXT("3.3 seconds on it is not"), IsMad(Struck));
	return true;
}

#endif // WITH_AUTOMATION_TESTS
