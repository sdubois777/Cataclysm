// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmDebuffs.h"
#include "AbilitySystem/CataclysmGroundZone.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmSkillTemplates.h"
#include "Misc/ScopeExit.h"
#include "Tests/CataclysmTestWorld.h"
#include "Tests/CataclysmVoidSkillFixture.h"

/**
 * THE VOID'S SECOND BATCH OF SKILL ENCHANTMENTS, PLAYED: where a skill drags enemies to, and whom it drags besides those it
 * strikes. The owner approved the lines on 2026-12-23. As in `CataclysmVoidSkillEnchantmentTests.cpp`, each test wears the
 * row of the game's own table on the skill of the game's own table, beside the same use without it 80 m away.
 *
 * ONE METRE OFF THE GOAL IS ALLOWED WHERE BODIES MEET: a body dragged to another's feet stops against it.
 */
namespace CataclysmVoidDragEnchantmentTest
{
	using namespace CataclysmVoidLastSkillsTest;

	const FVector DragWithoutTheRow(0.0f, 80.0f * LastVoidMetre, 0.0f);

	FVector DragMetres(float East, float North) { return FVector(East * LastVoidMetre, North * LastVoidMetre, 0.0f); }

	/** Put a Void Splinter's mark on `Who`, without the damage and without a skill that would move it. */
	void DragSplinter(const FLastVoidCreature& Who) { Who.System->AddLooseGameplayTag(UCataclysmDebuffs::VoidSplinterTag()); }

	bool DragIsDown(const FLastVoidCreature& Who) { return UCataclysmSkillEffects::IsKnockedDown(Who.Actor); }

	/**
	 * Run the clock and let every ground zone draw in step with it. The test clock runs timers and no actor's frame, and a zone
	 * draws in its frame (`ACataclysmGroundZone::Tick`).
	 */
	void DragRunWithTheGround(UWorld* World, float Seconds)
	{
		constexpr float Step = 0.05f;
		const int32 Steps = FMath::RoundToInt(Seconds / Step);
		for (int32 Index = 0; Index < Steps; ++Index)
		{
			CataclysmTestWorld::RunClock(World, Step, Step);
			for (TActorIterator<ACataclysmGroundZone> It(World); It; ++It)
			{
				if (!It->IsActorBeingDestroyed())
				{
					It->PullStep(Step);
				}
			}
		}
	}
}

// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmVoidBeckonSplinteredTest,
	"Cataclysm.VoidDragEnchantment.BeckonAlsoDragsTheSplinteredWithinTenMetresTwoMetresAndStrikesThemNot",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * "Beckon also drags every splintered enemy within 10 meters 2 meters closer to you". Beckon strikes the creature 4 m
 * ahead. A splintered one 8 m behind comes 2 m closer and is not hurt. THE CONTROLS: one without a splinter 8 m to the
 * side stays, a splintered one 12 m away stays, and without the row the splintered one behind stays.
 */
bool FCataclysmVoidBeckonSplinteredTest::RunTest(const FString&)
{
	using namespace CataclysmVoidDragEnchantmentTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	FLastVoidFighter User(World, FVector::ZeroVector);
	FLastVoidCreature Struck(World, DragMetres(4.0f, 0.0f));
	FLastVoidCreature Splintered(World, DragMetres(-8.0f, 0.0f));
	FLastVoidCreature Clean(World, DragMetres(0.0f, 8.0f));
	FLastVoidCreature TooFar(World, DragMetres(0.0f, -12.0f));
	FLastVoidFighter Plain(World, DragWithoutTheRow);
	FLastVoidCreature PlainStruck(World, DragWithoutTheRow + DragMetres(4.0f, 0.0f));
	FLastVoidCreature PlainSplintered(World, DragWithoutTheRow + DragMetres(-8.0f, 0.0f));
	DragSplinter(Splintered);
	DragSplinter(TooFar);
	DragSplinter(PlainSplintered);
	UCataclysmStrikeSkill* Skill = User.GrantRow<UCataclysmStrikeSkill>(TEXT("Void_Fist_Heavy"));
	UCataclysmStrikeSkill* PlainSkill = Plain.GrantRow<UCataclysmStrikeSkill>(TEXT("Void_Fist_Heavy"));
	if (!TestTrue(TEXT("set-up: Beckon is granted twice"), Skill && PlainSkill)
		|| !TestEqual(TEXT("set-up: the row gives two lines"),
					  WearVoidRow(User, TEXT("Positive_Beckon_also_drags_every_splintered_enemy_within")), 2))
	{
		return false;
	}

	TestTrue(TEXT("it is used"), User.UseAimedAt(Skill, DragMetres(5.0f, 0.0f)));
	TestTrue(TEXT("the one ahead is struck"), Struck.Lost() > 0.0f);
	TestEqual(TEXT("and dragged its own 3 m and no more"), Struck.From(FVector::ZeroVector), 1.0f * LastVoidMetre, 10.0f);
	TestEqual(TEXT("the splintered one behind comes 2 m closer"), Splintered.From(FVector::ZeroVector),
			  6.0f * LastVoidMetre, 5.0f);
	TestEqual(TEXT("and is not struck"), Splintered.Lost(), 0.0f, 0.01f);
	TestEqual(TEXT("control: one without a splinter stays"), Clean.From(FVector::ZeroVector), 8.0f * LastVoidMetre, 1.0f);
	TestEqual(TEXT("control: a splintered one 12 m away stays"), TooFar.From(FVector::ZeroVector), 12.0f * LastVoidMetre,
			  1.0f);

	TestTrue(TEXT("control: it is used without the row"),
			 Plain.UseAimedAt(PlainSkill, DragWithoutTheRow + DragMetres(5.0f, 0.0f)));
	TestTrue(TEXT("control: and strikes"), PlainStruck.Lost() > 0.0f);
	TestEqual(TEXT("control: and the splintered one stays"), PlainSplintered.From(DragWithoutTheRow), 8.0f * LastVoidMetre,
			  1.0f);
	return true;
}

// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmVoidSwallowReachTest,
	"Cataclysm.VoidDragEnchantment.SwallowBringsItsEnemyFromEightMetresAndStrikesABossWhereItStands",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * "Swallow reaches up to 8 meters: the enemy is dragged to you, then struck". The nearer of two creatures 7 m and 7.6 m
 * ahead is brought to the user and struck, the other is left alone. A boss 7 m ahead of a second fighter is struck and
 * stays. THE CONTROLS: a creature 9 m ahead of a third is out of reach, and without the row so is one 7 m ahead.
 */
bool FCataclysmVoidSwallowReachTest::RunTest(const FString&)
{
	using namespace CataclysmVoidDragEnchantmentTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	const FVector BossUserAt = DragMetres(0.0f, 40.0f);
	const FVector ShortUserAt = DragMetres(0.0f, -40.0f);
	FLastVoidFighter User(World, FVector::ZeroVector);
	FLastVoidCreature Nearer(World, DragMetres(7.0f, 0.5f));
	FLastVoidCreature Farther(World, DragMetres(7.6f, -1.5f));
	FLastVoidFighter BossUser(World, BossUserAt);
	FLastVoidCreature Boss(World, BossUserAt + DragMetres(7.0f, 0.0f), ACataclysmEnemyCharacter::FirstBossRarityStep);
	FLastVoidFighter ShortUser(World, ShortUserAt);
	FLastVoidCreature TooFar(World, ShortUserAt + DragMetres(9.0f, 0.0f));
	FLastVoidFighter Plain(World, DragWithoutTheRow);
	FLastVoidCreature PlainAhead(World, DragWithoutTheRow + DragMetres(7.0f, 0.0f));
	const FVector FartherAt = Farther.Actor->GetActorLocation();
	const TCHAR* const Row = TEXT("Positive_Swallow_reaches_up_to_8_meters_the_enemy_is_dra");
	const auto Swallows = [&](const FLastVoidFighter& Who, const FVector& At, bool bWithTheRow)
	{
		UCataclysmStrikeSkill* Skill = Who.GrantRow<UCataclysmStrikeSkill>(TEXT("Void_Fist_Ultimate"));
		return Skill && (!bWithTheRow || TestEqual(TEXT("set-up: the row gives one line"), WearVoidRow(Who, Row), 1))
			&& Who.UseAimedAt(Skill, At + DragMetres(8.0f, 0.0f));
	};

	TestTrue(TEXT("it is used"), Swallows(User, FVector::ZeroVector, true));
	TestTrue(TEXT("the nearer enemy is struck"), Nearer.Lost() > 0.0f);
	TestTrue(FString::Printf(TEXT("and stands beside its user (%.0f cm away)"), Nearer.From(FVector::ZeroVector)),
			 Nearer.From(FVector::ZeroVector) < LastVoidHeapedCm);
	TestEqual(TEXT("control: the farther one is not struck"), Farther.Lost(), 0.0f, 0.01f);
	TestEqual(TEXT("control: nor moved"), Farther.From(FartherAt), 0.0f, 1.0f);

	TestTrue(TEXT("it is used on a boss"), Swallows(BossUser, BossUserAt, true));
	TestTrue(TEXT("the boss is struck"), Boss.Lost() > 0.0f);
	TestEqual(TEXT("and stays where it stood"), Boss.From(BossUserAt), 7.0f * LastVoidMetre, 1.0f);

	Swallows(ShortUser, ShortUserAt, true);
	TestEqual(TEXT("control: one 9 m away is not struck"), TooFar.Lost(), 0.0f, 0.01f);
	TestEqual(TEXT("control: nor moved"), TooFar.From(ShortUserAt), 9.0f * LastVoidMetre, 1.0f);
	Swallows(Plain, DragWithoutTheRow, false);
	TestEqual(TEXT("control: without the row one 7 m away is not struck"), PlainAhead.Lost(), 0.0f, 0.01f);
	TestEqual(TEXT("control: nor moved"), PlainAhead.From(DragWithoutTheRow), 7.0f * LastVoidMetre, 1.0f);
	return true;
}

// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmVoidCrushDragsTest,
	"Cataclysm.VoidDragEnchantment.CrushFirstDragsWhoeverStandsWithinFiveMetresOfItsPointAndDealsAFifthLess",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * "Crush first drags every enemy within 5 meters to its point, but deals 20% less damage". Aimed 10 m ahead, a creature
 * 4 m north of the point is brought to it, struck and knocked down. One 6 m south of it stays and is not struck. THE
 * CONTROLS: without the row one 4 m from the point is not struck, and one inside the blow loses a quarter more.
 */
bool FCataclysmVoidCrushDragsTest::RunTest(const FString&)
{
	using namespace CataclysmVoidDragEnchantmentTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	const FVector Point = DragMetres(10.0f, 0.0f);
	const FVector PlainPoint = DragWithoutTheRow + Point;
	FLastVoidFighter User(World, FVector::ZeroVector);
	FLastVoidCreature Dragged(World, Point + DragMetres(0.0f, 4.0f));
	FLastVoidCreature TooFar(World, Point - DragMetres(0.0f, 6.0f));
	FLastVoidFighter Plain(World, DragWithoutTheRow);
	FLastVoidCreature PlainInside(World, PlainPoint + DragMetres(0.0f, 1.0f));
	FLastVoidCreature PlainOutside(World, PlainPoint - DragMetres(0.0f, 4.0f));
	UCataclysmProjectileSkill* Skill = User.GrantRow<UCataclysmProjectileSkill>(TEXT("Void_Staff_Heavy"));
	UCataclysmProjectileSkill* PlainSkill = Plain.GrantRow<UCataclysmProjectileSkill>(TEXT("Void_Staff_Heavy"));
	if (!TestTrue(TEXT("set-up: Crush is granted twice"), Skill && PlainSkill)
		|| !TestEqual(TEXT("set-up: the row gives three lines"),
					  WearVoidRow(User, TEXT("Positive_Crush_first_drags_every_enemy_within_5_meters_to")), 3))
	{
		return false;
	}
	// NO CRITICAL STRIKE, so the two blows can be compared.
	for (const FLastVoidFighter* Who : {&User, &Plain})
	{
		Who->Set(UCataclysmCombatAttributeSet::GetCritChanceAttribute(), 0.0f);
	}

	TestTrue(TEXT("it is used"), User.UseAimedAt(Skill, Point));
	TestTrue(FString::Printf(TEXT("the one 4 m away is brought to the point (%.0f cm from it)"), Dragged.From(Point)),
			 Dragged.From(Point) < 5.0f);
	TestTrue(TEXT("and struck"), Dragged.Lost() > 0.0f);
	TestTrue(TEXT("and knocked down"), DragIsDown(Dragged));
	TestEqual(TEXT("control: one 6 m away stays"), TooFar.From(Point), 6.0f * LastVoidMetre, 1.0f);
	TestEqual(TEXT("control: and is not struck"), TooFar.Lost(), 0.0f, 0.01f);

	TestTrue(TEXT("control: it is used without the row"), Plain.UseAimedAt(PlainSkill, PlainPoint));
	TestEqual(TEXT("control: one 4 m away is not struck"), PlainOutside.Lost(), 0.0f, 0.01f);
	TestEqual(TEXT("control: nor moved"), PlainOutside.From(PlainPoint), 4.0f * LastVoidMetre, 1.0f);
	TestEqual(TEXT("with the row the blow takes 80% of what it takes without"), Dragged.Lost(), PlainInside.Lost() * 0.8f,
			  FMath::Max(1.0f, PlainInside.Lost() * 0.01f));
	return true;
}

// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmVoidWeightEndsTest,
	"Cataclysm.VoidDragEnchantment.WhenWeightEndsWhoeverStandsWithinSixMetresIsDraggedToItsHolderAndKnockedDown",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * "When Weight ends, every enemy within 6 meters is dragged to your feet and knocked down for 1 second". Weight lasts 8
 * seconds. 7.8 seconds after it is used a creature 5 m away stands where it stood; 8.2 seconds after, it lies at its
 * holder's feet. One 7 m away stays. THE CONTROLS: without the row nobody moves, and a holder who has died moves nobody.
 */
bool FCataclysmVoidWeightEndsTest::RunTest(const FString&)
{
	using namespace CataclysmVoidDragEnchantmentTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	const FVector DyingAt = DragMetres(0.0f, 40.0f);
	FLastVoidFighter User(World, FVector::ZeroVector);
	FLastVoidCreature Near(World, DragMetres(5.0f, 0.0f));
	FLastVoidCreature TooFar(World, DragMetres(-7.0f, 0.0f));
	FLastVoidFighter Dying(World, DyingAt);
	FLastVoidCreature NearTheDead(World, DyingAt + DragMetres(5.0f, 0.0f));
	FLastVoidFighter Plain(World, DragWithoutTheRow);
	FLastVoidCreature PlainNear(World, DragWithoutTheRow + DragMetres(5.0f, 0.0f));
	const TCHAR* const Row = TEXT("Positive_When_Weight_ends_every_enemy_within_6_meters_is");
	UCataclysmSelfBuffSkill* Dies = nullptr;
	for (const FLastVoidFighter* Who : {&User, &Dying, &Plain})
	{
		UCataclysmSelfBuffSkill* Skill = Who->GrantRow<UCataclysmSelfBuffSkill>(TEXT("Void_Warhammer_Support"));
		if (!TestNotNull(TEXT("set-up: Weight is granted"), Skill)
			|| (Who != &Plain && !TestEqual(TEXT("set-up: the row gives two lines"), WearVoidRow(*Who, Row), 2))
			|| !TestTrue(TEXT("it is used"), Who->Use(Skill)))
		{
			return false;
		}
		Dies = Who == &Dying ? Skill : Dies;
	}

	CataclysmTestWorld::RunClock(World, 7.8f);
	TestEqual(TEXT("control: while it lasts nobody is dragged"), Near.From(FVector::ZeroVector), 5.0f * LastVoidMetre, 1.0f);
	TestFalse(TEXT("control: nor knocked down"), DragIsDown(Near));
	Dying.Set(UCataclysmVitalAttributeSet::GetHealthAttribute(), 0.0f);
	if (Dies->IsActive())
	{
		Dies->CancelAbility(Dies->GetCurrentAbilitySpecHandle(), Dies->GetCurrentActorInfo(),
							Dies->GetCurrentActivationInfo(), /*bReplicateCancelAbility=*/false);
	}

	CataclysmTestWorld::RunClock(World, 0.4f);
	TestTrue(FString::Printf(TEXT("as it ends the one 5 m away is dragged to its feet (%.0f cm away)"),
							 Near.From(FVector::ZeroVector)),
			 Near.From(FVector::ZeroVector) < LastVoidHeapedCm);
	TestTrue(TEXT("and knocked down"), DragIsDown(Near));
	TestEqual(TEXT("control: one 7 m away stays"), TooFar.From(FVector::ZeroVector), 7.0f * LastVoidMetre, 1.0f);
	TestFalse(TEXT("control: and stands"), DragIsDown(TooFar));
	TestEqual(TEXT("control: without the row nobody is dragged"), PlainNear.From(DragWithoutTheRow), 5.0f * LastVoidMetre,
			  1.0f);
	TestEqual(TEXT("control: nor by a holder who died"), NearTheDead.From(DyingAt), 5.0f * LastVoidMetre, 1.0f);
	return true;
}

// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmVoidDentDrawsTest,
	"Cataclysm.VoidDragEnchantment.DentsGroundDrawsWhoeverStandsInItToItsMiddleAtAMetreASecond",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * "Dent's ground slopes inward: enemies in it are drawn to its middle at 1 meter a second". A creature 3.5 m from the
 * middle is about 2 m nearer after 2 seconds. One 6 m away stays. THE CONTROL: without the row nobody is drawn.
 */
bool FCataclysmVoidDentDrawsTest::RunTest(const FString&)
{
	using namespace CataclysmVoidDragEnchantmentTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	FLastVoidFighter User(World, FVector::ZeroVector);
	FLastVoidCreature Inside(World, DragMetres(3.5f, 0.0f));
	FLastVoidCreature Outside(World, DragMetres(-6.0f, 0.0f));
	FLastVoidFighter Plain(World, DragWithoutTheRow);
	FLastVoidCreature PlainInside(World, DragWithoutTheRow + DragMetres(3.5f, 0.0f));
	UCataclysmStrikeSkill* Skill = User.GrantRow<UCataclysmStrikeSkill>(TEXT("Void_Warhammer_Special"));
	UCataclysmStrikeSkill* PlainSkill = Plain.GrantRow<UCataclysmStrikeSkill>(TEXT("Void_Warhammer_Special"));
	if (!TestTrue(TEXT("set-up: Dent is granted twice"), Skill && PlainSkill)
		|| !TestEqual(TEXT("set-up: the row gives one line"),
					  WearVoidRow(User, TEXT("Positive_Dent_s_ground_slopes_inward_enemies_in_it_are_d")), 1))
	{
		return false;
	}

	TestTrue(TEXT("it is used"), User.UseAimedAt(Skill, Inside.Actor->GetActorLocation()));
	TestTrue(TEXT("control: and without the row"), Plain.UseAimedAt(PlainSkill, PlainInside.Actor->GetActorLocation()));
	if (!TestNotNull(TEXT("its ground stands"), LastVoidOnlyZoneOf(World, User.Actor)))
	{
		return false;
	}
	DragRunWithTheGround(World, 2.0f);
	TestEqual(TEXT("2 seconds later the one inside is 2 m nearer the middle"), Inside.From(FVector::ZeroVector),
			  1.5f * LastVoidMetre, 25.0f);
	TestEqual(TEXT("control: the one outside stays"), Outside.From(FVector::ZeroVector), 6.0f * LastVoidMetre, 1.0f);
	TestEqual(TEXT("control: without the row nobody is drawn"), PlainInside.From(DragWithoutTheRow), 3.5f * LastVoidMetre,
			  1.0f);
	return true;
}

// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmVoidCollapseHoleTest,
	"Cataclysm.VoidDragEnchantment.CollapseLeavesAHoleThatDrawsWithinEightMetresForFourSecondsAndHurtsNobody",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * "Collapse leaves a hole at your feet for 4 seconds that draws every enemy within 8 meters toward it at 2 meters a second".
 * Two creatures come only after the blow: one 7 m from the hole is about 4 m nearer after 2 seconds and has lost nothing,
 * one 9 m from it stays. 4.2 seconds after the use the hole is gone. THE CONTROL: without the row there is none.
 */
bool FCataclysmVoidCollapseHoleTest::RunTest(const FString&)
{
	using namespace CataclysmVoidDragEnchantmentTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	FLastVoidFighter User(World, FVector::ZeroVector);
	FLastVoidCreature Comes(World, DragMetres(0.0f, 30.0f));
	FLastVoidCreature StaysOut(World, DragMetres(0.0f, -30.0f));
	FLastVoidFighter Plain(World, DragWithoutTheRow);
	UCataclysmStrikeSkill* Skill = User.GrantRow<UCataclysmStrikeSkill>(TEXT("Void_Greatsword_Ultimate"));
	UCataclysmStrikeSkill* PlainSkill = Plain.GrantRow<UCataclysmStrikeSkill>(TEXT("Void_Greatsword_Ultimate"));
	if (!TestTrue(TEXT("set-up: Collapse is granted twice"), Skill && PlainSkill)
		|| !TestEqual(TEXT("set-up: the row gives three lines"),
					  WearVoidRow(User, TEXT("Positive_Collapse_leaves_a_hole_at_your_feet_for_4_second")), 3))
	{
		return false;
	}

	TestTrue(TEXT("it is used"), User.UseAimedAt(Skill, DragMetres(5.0f, 0.0f)));
	TestTrue(TEXT("control: and without the row"), Plain.UseAimedAt(PlainSkill, DragWithoutTheRow + DragMetres(5.0f, 0.0f)));
	const ACataclysmGroundZone* Hole = LastVoidOnlyZoneOf(World, User.Actor);
	if (!TestNotNull(TEXT("one hole stands"), Hole))
	{
		return false;
	}
	TestTrue(TEXT("where its user stood"), FVector::Dist2D(Hole->GetActorLocation(), FVector::ZeroVector) < 1.0f);
	TestNull(TEXT("control: without the row there is none"), LastVoidOnlyZoneOf(World, Plain.Actor));

	Comes.Actor->SetActorLocation(DragMetres(7.0f, 0.0f));
	StaysOut.Actor->SetActorLocation(DragMetres(-9.0f, 0.0f));
	DragRunWithTheGround(World, 2.0f);
	TestEqual(TEXT("2 seconds later the one 7 m away is 4 m nearer"), Comes.From(FVector::ZeroVector), 3.0f * LastVoidMetre,
			  40.0f);
	TestEqual(TEXT("and the hole has not hurt it"), Comes.Lost(), 0.0f, 0.01f);
	TestEqual(TEXT("control: the one 9 m away stays"), StaysOut.From(FVector::ZeroVector), 9.0f * LastVoidMetre, 1.0f);
	CataclysmTestWorld::RunClock(World, 2.2f);
	TestNull(TEXT("4.2 seconds after the use the hole is gone"), LastVoidOnlyZoneOf(World, User.Actor));
	return true;
}

// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmVoidDarkStarCentreTest,
	"Cataclysm.VoidDragEnchantment.DarkStarDragsWhomItCatchesToWhereItBursts",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * "Dark Star drags enemies to its own center instead of toward you". It bursts 10 m ahead. A creature 3 m beside that point
 * ends on it. THE CONTROL: without the row it goes 3 m toward its user and not to the point.
 */
bool FCataclysmVoidDarkStarCentreTest::RunTest(const FString&)
{
	using namespace CataclysmVoidDragEnchantmentTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	const FVector Point = DragMetres(10.0f, 0.0f);
	const FVector Side = DragMetres(10.0f, 3.0f);
	FLastVoidFighter User(World, FVector::ZeroVector);
	FLastVoidCreature Beside(World, Side);
	FLastVoidFighter Plain(World, DragWithoutTheRow);
	FLastVoidCreature PlainBeside(World, DragWithoutTheRow + Side);
	UCataclysmProjectileSkill* Skill = User.GrantRow<UCataclysmProjectileSkill>(TEXT("Void_Greatsword_Special"));
	UCataclysmProjectileSkill* PlainSkill = Plain.GrantRow<UCataclysmProjectileSkill>(TEXT("Void_Greatsword_Special"));
	if (!TestTrue(TEXT("set-up: Dark Star is granted twice"), Skill && PlainSkill)
		|| !TestEqual(TEXT("set-up: the row gives one line"),
					  WearVoidRow(User, TEXT("Positive_Dark_Star_drags_enemies_to_its_own_center_instea")), 1))
	{
		return false;
	}

	TestTrue(TEXT("it is used"), User.UseAimedAt(Skill, Point));
	TestTrue(TEXT("control: and without the row"), Plain.UseAimedAt(PlainSkill, DragWithoutTheRow + Point));
	LastVoidFlyEveryShot(World);
	TestTrue(TEXT("both are struck"), Beside.Lost() > 0.0f && PlainBeside.Lost() > 0.0f);
	TestTrue(FString::Printf(TEXT("with the row it ends where the sphere burst (%.0f cm from it)"), Beside.From(Point)),
			 Beside.From(Point) < 20.0f);
	const float SideCm = static_cast<float>(Side.Size2D());
	TestEqual(TEXT("control: without it, 3 m nearer the user"), PlainBeside.From(DragWithoutTheRow),
			  SideCm - 3.0f * LastVoidMetre, 10.0f);
	TestTrue(TEXT("control: and not at the point"), PlainBeside.From(DragWithoutTheRow + Point) > 150.0f);
	return true;
}

// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmVoidVanishingPointArrivalTest,
	"Cataclysm.VoidDragEnchantment.VanishingPointDragsWhomItStrikesToWhereItsUserArrives",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * "Vanishing Point drags the enemies it strikes to where you arrive, not to where you left". A fighter whose body stops a
 * creature blinks 10 m east. One 3 m north of where they left is struck and ends beside them. THE CONTROL: without the row
 * it ends where they left.
 */
bool FCataclysmVoidVanishingPointArrivalTest::RunTest(const FString&)
{
	using namespace CataclysmVoidDragEnchantmentTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	const FVector Arrival = DragMetres(10.0f, 0.0f);
	FLastVoidFighter User(World, FVector::ZeroVector);
	FLastVoidCreature LeftBehind(World, DragMetres(0.0f, 3.0f));
	FLastVoidFighter Plain(World, DragWithoutTheRow);
	FLastVoidCreature PlainLeftBehind(World, DragWithoutTheRow + DragMetres(0.0f, 3.0f));
	UCataclysmMovementSkill* Skill = User.GrantRow<UCataclysmMovementSkill>(TEXT("Void_Spear_Movement"));
	UCataclysmMovementSkill* PlainSkill = Plain.GrantRow<UCataclysmMovementSkill>(TEXT("Void_Spear_Movement"));
	if (!TestTrue(TEXT("set-up: Vanishing Point is granted twice"), Skill && PlainSkill)
		|| !TestEqual(TEXT("set-up: the row gives one line"),
					  WearVoidRow(User, TEXT("Positive_Vanishing_Point_drags_the_enemies_it_strikes_to")), 1))
	{
		return false;
	}
	User.BlockBodies();

	TestTrue(TEXT("it is used"), User.UseAimedAt(Skill, Arrival));
	TestTrue(TEXT("its user arrives"), FVector::Dist2D(User.Actor->GetActorLocation(), Arrival) < 5.0f);
	TestTrue(TEXT("the enemy where they left is struck"), LeftBehind.Lost() > 0.0f);
	TestTrue(FString::Printf(TEXT("and brought to them (%.0f cm away)"), LeftBehind.From(Arrival)),
			 LeftBehind.From(Arrival) < LastVoidHeapedCm);
	TestTrue(TEXT("beside their body and not inside it"), LeftBehind.From(Arrival) > 34.0f);
	TestTrue(TEXT("control: it is used without the row"), Plain.UseAimedAt(PlainSkill, DragWithoutTheRow + Arrival));
	TestTrue(TEXT("control: and brings it to where they left"), PlainLeftBehind.From(DragWithoutTheRow) < 5.0f);
	return true;
}

// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmVoidManyArmsAtAPointTest,
	"Cataclysm.VoidDragEnchantment.ManyArmsComesOutOfThePointAimedAtAndDragsThereAndNotToItsUser",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * "Many Arms comes out of a point up to 10 meters away and drags everything there, not to you". Aimed 10 m ahead: the first
 * lash strikes a creature 7 m beside the point and drags it 2 m toward the point. One 6 m behind the
 * user is left alone. The second lash, half a second later, drags it 1 m more. THE CONTROL: without the row the one behind
 * the user is struck and the far one is not.
 */
bool FCataclysmVoidManyArmsAtAPointTest::RunTest(const FString&)
{
	using namespace CataclysmVoidDragEnchantmentTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	const FVector Point = DragMetres(10.0f, 0.0f);
	const FVector FarAt = DragMetres(10.0f, 7.0f);
	const FVector BehindAt = DragMetres(-6.0f, 0.0f);
	FLastVoidFighter User(World, FVector::ZeroVector);
	FLastVoidCreature Far(World, FarAt);
	FLastVoidCreature Behind(World, BehindAt);
	FLastVoidFighter Plain(World, DragWithoutTheRow);
	FLastVoidCreature PlainFar(World, DragWithoutTheRow + FarAt);
	FLastVoidCreature PlainBehind(World, DragWithoutTheRow + BehindAt);
	UCataclysmStrikeSkill* Skill = User.GrantRow<UCataclysmStrikeSkill>(TEXT("Void_Whip_Ultimate"));
	UCataclysmStrikeSkill* PlainSkill = Plain.GrantRow<UCataclysmStrikeSkill>(TEXT("Void_Whip_Ultimate"));
	if (!TestTrue(TEXT("set-up: Many Arms is granted twice"), Skill && PlainSkill)
		|| !TestEqual(TEXT("set-up: the row gives one line"),
					  WearVoidRow(User, TEXT("Positive_Many_Arms_comes_out_of_a_point_up_to_10_meters_a")), 1))
	{
		return false;
	}

	TestTrue(TEXT("it is used"), User.UseAimedAt(Skill, Point));
	TestTrue(TEXT("the one 7 m from the point is struck"), Far.Lost() > 0.0f);
	TestEqual(TEXT("and dragged 2 m toward the point"), Far.From(Point), 5.0f * LastVoidMetre, 5.0f);
	TestEqual(TEXT("control: the one behind its user is not struck"), Behind.Lost(), 0.0f, 0.01f);
	TestEqual(TEXT("control: nor moved"), Behind.From(BehindAt), 0.0f, 1.0f);
	TestTrue(TEXT("control: it is used without the row"), Plain.UseAimedAt(PlainSkill, DragWithoutTheRow + Point));
	TestTrue(TEXT("control: and strikes the one behind its user"), PlainBehind.Lost() > 0.0f);
	TestEqual(TEXT("control: and not the far one"), PlainFar.Lost(), 0.0f, 0.01f);
	CataclysmTestWorld::RunClock(World, 0.7f);
	TestEqual(TEXT("the second lash drags it 1 m more"), Far.From(Point), 4.0f * LastVoidMetre, 5.0f);
	return true;
}

// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmVoidSnatchToYouTest,
	"Cataclysm.VoidDragEnchantment.SnatchBringsWhatItSeizesToItsUserAndHoldsItThere",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * "The arms of Snatch bring what they seize to your feet instead of to the point". Aimed 10 m ahead, a creature 2 m from the
 * point is struck, ends at its user's feet and is held there. THE CONTROL: without the row it ends on the point.
 */
bool FCataclysmVoidSnatchToYouTest::RunTest(const FString&)
{
	using namespace CataclysmVoidDragEnchantmentTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	const FVector Point = DragMetres(10.0f, 0.0f);
	const FVector Near = Point + DragMetres(0.0f, 2.0f);
	FLastVoidFighter User(World, FVector::ZeroVector);
	FLastVoidCreature Seized(World, Near);
	FLastVoidFighter Plain(World, DragWithoutTheRow);
	FLastVoidCreature PlainSeized(World, DragWithoutTheRow + Near);
	UCataclysmProjectileSkill* Skill = User.GrantRow<UCataclysmProjectileSkill>(TEXT("Void_Whip_Special"));
	UCataclysmProjectileSkill* PlainSkill = Plain.GrantRow<UCataclysmProjectileSkill>(TEXT("Void_Whip_Special"));
	if (!TestTrue(TEXT("set-up: Snatch is granted twice"), Skill && PlainSkill)
		|| !TestEqual(TEXT("set-up: the row gives one line"),
					  WearVoidRow(User, TEXT("Positive_The_arms_of_Snatch_bring_what_they_seize_to_your")), 1))
	{
		return false;
	}

	TestTrue(TEXT("it is used"), User.UseAimedAt(Skill, Point));
	TestTrue(TEXT("the enemy is struck"), Seized.Lost() > 0.0f);
	TestTrue(FString::Printf(TEXT("and brought to its user (%.0f cm away)"), Seized.From(FVector::ZeroVector)),
			 Seized.From(FVector::ZeroVector) < LastVoidHeapedCm);
	TestTrue(TEXT("and held there"), UCataclysmSkillEffects::IsPinned(Seized.Actor));
	TestTrue(TEXT("control: it is used without the row"), Plain.UseAimedAt(PlainSkill, DragWithoutTheRow + Point));
	TestTrue(TEXT("control: and brings it to the point"), PlainSeized.From(DragWithoutTheRow + Point) < 20.0f);
	return true;
}

// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmVoidDarkStarHangsTest,
	"Cataclysm.VoidDragEnchantment.DarkStarHangsThreeSecondsDrawingEnemiesInThenBurstsAndItsUserIsNotKeptWaiting",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * "Dark Star hangs at its point for 3 seconds before it bursts, and draws every enemy within 5 meters toward it at 1.5 meters a
 * second". It stops 10 m ahead and hangs. A creature 4.8 m beside it, out of the burst's 4 m, is unhurt while it hangs, is
 * about 3 m nearer after 2 seconds, and is struck when it bursts at 3. One 5.5 m away is neither drawn nor struck. A PRESSED
 * USE IS OVER WHILE THE STAR HANGS. THE CONTROL: without the row it has burst as it stopped and the first is not struck.
 */
bool FCataclysmVoidDarkStarHangsTest::RunTest(const FString&)
{
	using namespace CataclysmVoidDragEnchantmentTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	const FVector Point = DragMetres(10.0f, 0.0f);
	const FVector InsideAt = Point + DragMetres(0.0f, 4.8f);
	const FVector OutsideAt = Point - DragMetres(0.0f, 5.5f);
	FLastVoidFighter User(World, FVector::ZeroVector);
	FLastVoidCreature Inside(World, InsideAt);
	FLastVoidCreature Outside(World, OutsideAt);
	FLastVoidFighter Plain(World, DragWithoutTheRow);
	FLastVoidCreature PlainInside(World, DragWithoutTheRow + InsideAt);
	const FVector PressedAt = DragWithoutTheRow * 2.0f;
	FLastVoidFighter Pressed(World, PressedAt);
	const TCHAR* const Row = TEXT("Positive_Dark_Star_hangs_at_its_point_for_3_seconds_befor");
	UCataclysmProjectileSkill* Skill = User.GrantRow<UCataclysmProjectileSkill>(TEXT("Void_Greatsword_Special"));
	UCataclysmProjectileSkill* PlainSkill = Plain.GrantRow<UCataclysmProjectileSkill>(TEXT("Void_Greatsword_Special"));
	UCataclysmProjectileSkill* PressedSkill = Pressed.GrantRow<UCataclysmProjectileSkill>(TEXT("Void_Greatsword_Special"));
	if (!TestTrue(TEXT("set-up: Dark Star is granted three times"), Skill && PlainSkill && PressedSkill)
		|| !TestEqual(TEXT("set-up: the row gives three lines"), WearVoidRow(User, Row), 3)
		|| !TestEqual(TEXT("set-up: and to the one who presses"), WearVoidRow(Pressed, Row), 3))
	{
		return false;
	}

	TestTrue(TEXT("it is used"), User.UseAimedAt(Skill, Point));
	TestTrue(TEXT("control: and without the row"), Plain.UseAimedAt(PlainSkill, DragWithoutTheRow + Point));
	TestTrue(TEXT("and pressed"), Pressed.Use(PressedSkill));
	TestFalse(TEXT("the pressed use is over while its star is out"), PressedSkill->IsActive());

	// EVERY SHOT FLOWN TO WHERE IT STOPS: one that hangs is stepped no further here.
	ACataclysmProjectile* Star = nullptr;
	int32 Hanging = 0;
	for (TActorIterator<ACataclysmProjectile> It(World); It; ++It)
	{
		for (int32 Frame = 0; Frame < 120 && !It->bFinished && !It->IsHanging(); ++Frame)
		{
			It->Step(1.0f / 60.0f);
		}
		Hanging += It->IsHanging() ? 1 : 0;
		Star = It->GetOwner() == User.Actor ? *It : Star;
	}
	TestEqual(TEXT("two stars hang, and not the one without the row"), Hanging, 2);
	if (!TestTrue(TEXT("its star hangs"), Star && Star->IsHanging()))
	{
		return false;
	}
	TestTrue(TEXT("at its point"), FVector::Dist2D(Star->GetActorLocation(), Point) < 30.0f);

	DragRunWithTheGround(World, 2.0f);
	Star->Step(2.0f);
	TestTrue(TEXT("2 seconds later it hangs still"), Star->IsHanging());
	TestEqual(TEXT("and has hurt nobody"), Inside.Lost(), 0.0f, 0.01f);
	TestEqual(TEXT("the one 4.8 m away is 3 m nearer"), Inside.From(Point), 1.8f * LastVoidMetre, 40.0f);
	TestEqual(TEXT("control: the one 5.5 m away stays"), Outside.From(OutsideAt), 0.0f, 1.0f);
	Star->Step(1.1f);
	TestTrue(TEXT("at 3 seconds it has burst"), Star->bFinished && !Star->IsHanging());
	TestTrue(TEXT("and struck the one it drew in"), Inside.Lost() > 0.0f);
	TestEqual(TEXT("control: and not the one 5.5 m away"), Outside.Lost(), 0.0f, 0.01f);
	TestEqual(TEXT("control: without the row the one 4.8 m away is not struck"), PlainInside.Lost(), 0.0f, 0.01f);
	return true;
}

#endif // WITH_AUTOMATION_TESTS
