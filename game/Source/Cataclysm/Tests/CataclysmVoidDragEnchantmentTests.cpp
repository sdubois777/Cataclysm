// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmAreaStrikes.h"
#include "AbilitySystem/CataclysmDamageCalculation.h"
#include "AbilitySystem/CataclysmDebuffs.h"
#include "AbilitySystem/CataclysmEnemyMoves.h"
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
	 * Give `Who` the lines of every benefit in `Rows`, and beside them each stat in `Switches` at its value, as a node of a
	 * passive tree gives it. Replaces whatever it wore. How many lines the benefits gave.
	 */
	int32 DragWear(const FLastVoidFighter& Who, const TArray<const TCHAR*>& Rows,
				   const TArray<TPair<const TCHAR*, float>>& Switches = {})
	{
		FCataclysmItem Item;
		Item.Base = FName(TEXT("Head_Helm"));
		for (const TCHAR* Row : Rows)
		{
			FCataclysmRolledEnchantment Rolled;
			Rolled.Positive = FName(Row);
			Item.Enchantments.Add(Rolled);
		}
		Item.EnchantmentCount = Rows.Num();

		TMap<FName, TArray<FCataclysmStatModifier>> Totals;
		const int32 Added = UCataclysmItemModifiers::AccumulateEnchantmentsInto(
			Totals, {Item}, UCataclysmItemModifiers::LoadEnchantmentEffectTable(),
			UCataclysmDropRoll::LoadPositiveEnchantmentTable(), UCataclysmDropRoll::LoadNegativeEnchantmentTable());
		for (const TPair<const TCHAR*, float>& Switch : Switches)
		{
			FCataclysmStatModifier Line;
			Line.Bucket = ECataclysmStatBucket::Flat;
			Line.Value = Switch.Value;
			Totals.FindOrAdd(FName(Switch.Key)).Add(Line);
		}
		TMap<FName, FCataclysmStatInputs> Inputs;
		for (const TPair<FName, TArray<FCataclysmStatModifier>>& Each : Totals)
		{
			Inputs.FindOrAdd(Each.Key).Modifiers = Each.Value;
		}
		Who.System->SetStatInputs(MoveTemp(Inputs));
		return Added;
	}

	const TCHAR* const DragSpellsPierce = TEXT("Positive_Spells_pierce_through_all_enemies_in_their_path");
	const TCHAR* const DragCrushRow = TEXT("Positive_Crush_first_drags_every_enemy_within_5_meters_to");
	const TCHAR* const DragSnatchRow = TEXT("Positive_The_arms_of_Snatch_bring_what_they_seize_to_your");
	const TCHAR* const DragStarCentreRow = TEXT("Positive_Dark_Star_drags_enemies_to_its_own_center_instea");
	const TCHAR* const DragStarHangsRow = TEXT("Positive_Dark_Star_hangs_at_its_point_for_3_seconds_befor");

	/** The one projectile `Who` has out, flown until it hangs or ends, or null. */
	ACataclysmProjectile* DragFlyItsStar(UWorld* World, const FLastVoidFighter& Who)
	{
		for (TActorIterator<ACataclysmProjectile> It(World); It; ++It)
		{
			if (It->GetOwner() != Who.Actor || It->IsActorBeingDestroyed())
			{
				continue;
			}
			for (int32 Frame = 0; Frame < 120 && !It->bFinished && !It->IsHanging(); ++Frame)
			{
				It->Step(1.0f / 60.0f);
			}
			return *It;
		}
		return nullptr;
	}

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
 * side stays, a splintered one 12 m away stays, and without the row the splintered one behind stays. USED AGAIN AT ONCE it
 * comes 1 m closer and not 2: a drag within 5 seconds of the last goes half as far.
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

	TestTrue(TEXT("it is used a second time at once"), User.UseAimedAt(Skill, DragMetres(5.0f, 0.0f)));
	TestEqual(TEXT("and the splintered one behind comes 1 m closer, half as far"), Splintered.From(FVector::ZeroVector),
			  5.0f * LastVoidMetre, 5.0f);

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
 * "Swallow reaches up to 8 meters: the enemy is dragged to you, then struck. A Boss is struck where it stands". The nearer of two creatures 7 m and 7.6 m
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

	TestTrue(TEXT("control: it is used on one out of reach"), Swallows(ShortUser, ShortUserAt, true));
	TestEqual(TEXT("control: one 9 m away is not struck"), TooFar.Lost(), 0.0f, 0.01f);
	TestEqual(TEXT("control: nor moved"), TooFar.From(ShortUserAt), 9.0f * LastVoidMetre, 1.0f);
	TestTrue(TEXT("control: it is used without the row"), Swallows(Plain, DragWithoutTheRow, false));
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

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmVoidWeightGrowsWithAreaTest,
	"Cataclysm.VoidDragEnchantment.WeightsLastDragReachesHalfAsFarAgainWithHalfAsMuchAreaOfEffectThoughWeightHasNoAreaTag",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * WHAT AN ENCHANTMENT DOES TO EVERYONE IN A CIRCLE GROWS WITH AREA OF EFFECT, whether the skill has the area tag or not (ruled
 * 2026-12-23). Weight has none. Its last drag reaches 6 m, and 9 m at 150%: one 7 m away is dragged. THE CONTROL: at 100% it is not.
 */
bool FCataclysmVoidWeightGrowsWithAreaTest::RunTest(const FString&)
{
	using namespace CataclysmVoidDragEnchantmentTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	FLastVoidFighter Wide(World, FVector::ZeroVector);
	FLastVoidCreature NearTheWide(World, DragMetres(7.0f, 0.0f));
	FLastVoidFighter Plain(World, DragWithoutTheRow);
	FLastVoidCreature NearThePlain(World, DragWithoutTheRow + DragMetres(7.0f, 0.0f));
	for (const FLastVoidFighter* Who : {&Wide, &Plain})
	{
		const float Area = Who == &Wide ? 150.0f : 100.0f;
		UCataclysmSelfBuffSkill* Skill = Who->GrantRow<UCataclysmSelfBuffSkill>(TEXT("Void_Warhammer_Support"));
		if (!TestNotNull(TEXT("set-up: Weight is granted"), Skill)
			|| !TestFalse(TEXT("set-up: it has no area tag"), Skill->SkillTags.HasTag(UCataclysmDamageCalculation::AreaDamageTag()))
			|| !TestEqual(TEXT("set-up: the row gives two lines"), WearVoidRowsOn(*Who->System,
				{TEXT("Positive_When_Weight_ends_every_enemy_within_6_meters_is")}, {{FName(TEXT("area_of_effect")), Area}}), 2)
			|| !TestEqual(TEXT("set-up: the area of effect"), Skill->AreaOfEffectMultiplier(), Area / 100.0f, 0.001f)
			|| !TestTrue(TEXT("it is used"), Who->Use(Skill)))
		{
			return false;
		}
	}
	CataclysmTestWorld::RunClock(World, 8.2f);
	TestTrue(FString::Printf(TEXT("at 150%% one 7 m away is dragged to the feet (%.0f cm away)"), NearTheWide.From(FVector::ZeroVector)),
			 NearTheWide.From(FVector::ZeroVector) < 3.0f * LastVoidMetre);
	TestEqual(TEXT("control: at 100% it stays"), NearThePlain.From(DragWithoutTheRow), 7.0f * LastVoidMetre, 1.0f);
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
 *
 * AND AFTER A FIGHT TOO: a fourth holder strikes three times in Weight's last second, and each blow drags the creature beside
 * the one struck. Those drags do not shorten the last one, which brings it to their feet from 5 m all the same.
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
	const FVector FightsAt = DragMetres(0.0f, -40.0f);
	FLastVoidFighter Fights(World, FightsAt);
	FLastVoidCreature Struck(World, FightsAt + DragMetres(-4.0f, 0.0f));
	FLastVoidCreature Beside(World, FightsAt + DragMetres(-4.0f, 3.0f));
	const TCHAR* const Row = TEXT("Positive_When_Weight_ends_every_enemy_within_6_meters_is");
	UCataclysmSelfBuffSkill* Dies = nullptr;
	for (const FLastVoidFighter* Who : {&User, &Dying, &Plain, &Fights})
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

	UCataclysmStrikeSkill* Blow = Fights.Grant<UCataclysmStrikeSkill>(
		ECataclysmAbilitySlot::BasicAttack, TEXT("Radius=6; Angle=360; MaxTargets=1"), TEXT("A blow at one enemy"));
	if (!TestNotNull(TEXT("set-up: a blow for the one who fights"), Blow))
	{
		return false;
	}

	CataclysmTestWorld::RunClock(World, 7.2f);
	for (int32 Index = 0; Index < 3; ++Index)
	{
		Beside.Actor->SetActorLocation(FightsAt + DragMetres(-4.0f, 3.0f));
		TestTrue(TEXT("set-up: the fighter strikes"), Fights.UseAimedAt(Blow, Struck.Actor->GetActorLocation()));
		TestTrue(FString::Printf(TEXT("set-up: and drags the one beside whom it struck (now %.0f cm from it)"),
								 Beside.From(Struck.Actor->GetActorLocation())),
				 Beside.From(Struck.Actor->GetActorLocation()) < 290.0f);
		CataclysmTestWorld::RunClock(World, 0.2f);
	}
	TestTrue(TEXT("set-up: only the one was struck"), Struck.Lost() > 0.0f && Beside.Lost() <= 0.01f);
	Beside.Actor->SetActorLocation(FightsAt + DragMetres(0.0f, 5.0f));

	TestEqual(TEXT("control: while it lasts nobody is dragged"), Near.From(FVector::ZeroVector), 5.0f * LastVoidMetre, 1.0f);
	TestFalse(TEXT("control: nor knocked down"), DragIsDown(Near));
	// MARKED DEAD BY HAND: this fighter is no character, so its health reaching nought does not do it.
	Dying.Set(UCataclysmVitalAttributeSet::GetHealthAttribute(), 0.0f);
	UCataclysmSkillEffects::MarkDead(Dying.Actor);
	TestTrue(TEXT("set-up: a holder is dead"), UCataclysmSkillEffects::IsDead(Dying.Actor));
	if (TestTrue(TEXT("set-up: and its buff still runs"), Dies && Dies->IsActive()))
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
	TestTrue(FString::Printf(TEXT("after a fight the last drag still goes the whole way (%.0f cm away)"), Beside.From(FightsAt)),
			 Beside.From(FightsAt) < LastVoidHeapedCm);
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
	CataclysmTestWorld::RunClock(World, 1.7f);
	TestNotNull(TEXT("3.7 seconds after the use the hole still stands"), LastVoidOnlyZoneOf(World, User.Actor));
	CataclysmTestWorld::RunClock(World, 0.5f);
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
 * point is struck, ends at its user's feet and is held there. SO DOES A SECOND ONE that stands in its way, though the point is
 * nearer to the first: the one nearest the user comes first. THE CONTROL: without the row it ends on the point.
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
	FLastVoidCreature InItsWay(World, Near * 0.85f);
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
	TestTrue(FString::Printf(TEXT("and so is the one that stood in its way (%.0f cm away)"), InItsWay.From(FVector::ZeroVector)),
			 InItsWay.Lost() > 0.0f && InItsWay.From(FVector::ZeroVector) < LastVoidHeapedCm);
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

// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmVoidDragsWithPierceTest,
	"Cataclysm.VoidDragEnchantment.CrushStillDragsAndDarkStarStillHangsAndBurstsForAPlayerWhoseSpellsPierce",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * "Spells pierce through all enemies in their path" worn beside a line of the skill's own. CRUSH: the creature 4 m from the
 * point is brought to it and struck. DARK STAR with both its lines: it stops at its point, hangs, and as it bursts strikes a
 * creature 3 m beside it and drags it to its middle. THE CONTROL: with the general line alone the star flies on.
 */
bool FCataclysmVoidDragsWithPierceTest::RunTest(const FString&)
{
	using namespace CataclysmVoidDragEnchantmentTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	const FVector Point = DragMetres(10.0f, 0.0f);
	const FVector StarAt = DragMetres(0.0f, 40.0f);
	FLastVoidFighter Crusher(World, FVector::ZeroVector);
	FLastVoidCreature Dragged(World, Point + DragMetres(0.0f, 4.0f));
	FLastVoidFighter Thrower(World, StarAt);
	FLastVoidCreature Beside(World, StarAt + Point + DragMetres(0.0f, 3.0f));
	FLastVoidFighter Plain(World, DragWithoutTheRow);
	UCataclysmProjectileSkill* Crush = Crusher.GrantRow<UCataclysmProjectileSkill>(TEXT("Void_Staff_Heavy"));
	UCataclysmProjectileSkill* Star = Thrower.GrantRow<UCataclysmProjectileSkill>(TEXT("Void_Greatsword_Special"));
	UCataclysmProjectileSkill* PlainStar = Plain.GrantRow<UCataclysmProjectileSkill>(TEXT("Void_Greatsword_Special"));
	if (!TestTrue(TEXT("set-up: the skills are granted"), Crush && Star && PlainStar)
		|| !TestEqual(TEXT("set-up: Crush's three lines and the general one"),
					  DragWear(Crusher, {DragCrushRow, DragSpellsPierce}), 4)
		|| !TestEqual(TEXT("set-up: Dark Star's four lines and the general one"),
					  DragWear(Thrower, {DragStarCentreRow, DragStarHangsRow, DragSpellsPierce}), 5)
		|| !TestEqual(TEXT("set-up: the general one alone"), DragWear(Plain, {DragSpellsPierce}), 1))
	{
		return false;
	}

	TestTrue(TEXT("Crush is used"), Crusher.UseAimedAt(Crush, Point));
	TestTrue(FString::Printf(TEXT("the one 4 m away is brought to the point (%.0f cm from it)"), Dragged.From(Point)),
			 Dragged.From(Point) < 5.0f);
	TestTrue(TEXT("and struck"), Dragged.Lost() > 0.0f);

	TestTrue(TEXT("Dark Star is used"), Thrower.UseAimedAt(Star, StarAt + Point));
	ACataclysmProjectile* Shot = DragFlyItsStar(World, Thrower);
	if (!TestTrue(TEXT("it hangs"), Shot && Shot->IsHanging()))
	{
		return false;
	}
	Shot->Step(3.1f);
	TestTrue(TEXT("and bursts: the one beside it is struck"), Beside.Lost() > 0.0f);
	TestTrue(FString::Printf(TEXT("and dragged to its middle (%.0f cm from it)"), Beside.From(StarAt + Point)),
			 Beside.From(StarAt + Point) < 40.0f);

	TestTrue(TEXT("control: it is used with the general line alone"),
			 Plain.UseAimedAt(PlainStar, DragWithoutTheRow + Point));
	const ACataclysmProjectile* PlainShot = DragFlyItsStar(World, Plain);
	TestTrue(TEXT("control: and does not hang"), PlainShot && !PlainShot->IsHanging());
	return true;
}

// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmVoidStarCarriesItsPullTest,
	"Cataclysm.VoidDragEnchantment.AStarThatHangsDragsAsItWouldHaveWhenItsUserChangesTheirWeapon",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * A change of weapon takes every skill back and lifts its lines. Three fighters press Dark Star, which stops 12 m ahead and
 * hangs. THE FIRST KEEPS THEIR SKILL. The second and the third lose theirs, and every line they wore, while the star hangs. The
 * second's burst drags the creature beside it 3 m toward them, as the first's does. The third also wore "to its own center",
 * and theirs goes to the middle.
 */
bool FCataclysmVoidStarCarriesItsPullTest::RunTest(const FString&)
{
	using namespace CataclysmVoidDragEnchantmentTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	const FVector SecondAt = DragMetres(0.0f, 40.0f);
	const FVector ThirdAt = DragMetres(0.0f, 80.0f);
	const FVector Side = DragMetres(12.0f, 3.0f);
	FLastVoidFighter Keeps(World, FVector::ZeroVector);
	FLastVoidCreature KeptBeside(World, Side);
	FLastVoidFighter Changes(World, SecondAt);
	FLastVoidCreature ChangedBeside(World, SecondAt + Side);
	FLastVoidFighter ToTheMiddle(World, ThirdAt);
	FLastVoidCreature MiddleBeside(World, ThirdAt + Side);
	ACataclysmProjectile* Stars[3] = {};
	const FLastVoidFighter* const Fighters[3] = {&Keeps, &Changes, &ToTheMiddle};
	for (int32 Index = 0; Index < 3; ++Index)
	{
		const FLastVoidFighter& Who = *Fighters[Index];
		UCataclysmProjectileSkill* Skill = Who.GrantRow<UCataclysmProjectileSkill>(TEXT("Void_Greatsword_Special"));
		TArray<const TCHAR*> Rows = {DragStarHangsRow};
		if (Index == 2)
		{
			Rows.Add(DragStarCentreRow);
		}
		if (!TestNotNull(TEXT("set-up: Dark Star is granted"), Skill)
			|| !TestEqual(TEXT("set-up: its lines are worn"), DragWear(Who, Rows), Index == 2 ? 4 : 3)
			|| !TestTrue(TEXT("it is pressed"), Who.Use(Skill)))
		{
			return false;
		}
		Stars[Index] = DragFlyItsStar(World, Who);
		if (!TestTrue(TEXT("and its star hangs"), Stars[Index] && Stars[Index]->IsHanging()))
		{
			return false;
		}
		if (Index > 0)
		{
			const TWeakObjectPtr<UCataclysmProjectileSkill> Taken(Skill);
			Who.System->ClearAbility(Skill->GetCurrentAbilitySpecHandle());
			Who.System->SetStatInputs(TMap<FName, FCataclysmStatInputs>());
			TestFalse(TEXT("set-up: its skill is taken back"), Taken.IsValid());
		}
	}
	for (ACataclysmProjectile* Star : Stars)
	{
		Star->Step(3.1f);
	}

	TestTrue(TEXT("each burst strikes"), KeptBeside.Lost() > 0.0f && ChangedBeside.Lost() > 0.0f && MiddleBeside.Lost() > 0.0f);
	const float SideCm = static_cast<float>(Side.Size2D());
	TestEqual(TEXT("control: with its skill it drags 3 m toward its user"), KeptBeside.From(FVector::ZeroVector),
			  SideCm - 3.0f * LastVoidMetre, 10.0f);
	TestEqual(TEXT("**without its skill as well**"), ChangedBeside.From(SecondAt), SideCm - 3.0f * LastVoidMetre, 10.0f);
	const FVector Middle = Stars[2]->GetActorLocation();
	TestTrue(FString::Printf(TEXT("**and to its middle for the one who wore that line (%.0f cm from it)**"),
							 MiddleBeside.From(Middle)),
			 MiddleBeside.From(Middle) < 40.0f);
	return true;
}

// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmVoidManyArmsFromAGadgetTest,
	"Cataclysm.VoidDragEnchantment.ManyArmsCastByAGadgetComesOutOfAPointNearTheGadgetAndByATrapStaysWhereItIsCast",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Many Arms with "comes out of a point up to 10 meters away", cast in its user's name from a place 30 m from them, as a gadget
 * casts it, at an enemy 6 m from that place. The first lash drags a creature 5 m beside that enemy 2 m toward the enemy's
 * place, and not toward the gadget's. AIMED AT THE PLACE IT IS CAST FROM, as a trap casts it, it lashes round that place and
 * drags to it.
 */
bool FCataclysmVoidManyArmsFromAGadgetTest::RunTest(const FString&)
{
	using namespace CataclysmVoidDragEnchantmentTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	const TCHAR* const Row = TEXT("Positive_Many_Arms_comes_out_of_a_point_up_to_10_meters_a");
	const FVector GadgetAt = DragMetres(0.0f, 30.0f);
	const FVector AimAt = GadgetAt + DragMetres(6.0f, 0.0f);
	const FVector TrapsUserAt = DragMetres(0.0f, -80.0f);
	const FVector TrapAt = TrapsUserAt + DragMetres(0.0f, -30.0f);
	FLastVoidFighter User(World, FVector::ZeroVector);
	FLastVoidCreature Aimed(World, AimAt);
	FLastVoidCreature Beside(World, AimAt + DragMetres(0.0f, 5.0f));
	FLastVoidFighter TrapsUser(World, TrapsUserAt);
	FLastVoidCreature ByTheTrap(World, TrapAt + DragMetres(5.0f, 0.0f));
	const auto CastFrom = [&](const FLastVoidFighter& Who, const FVector& From, const FVector& Aim)
	{
		UCataclysmStrikeSkill* Skill = Who.GrantRow<UCataclysmStrikeSkill>(TEXT("Void_Whip_Ultimate"));
		if (!Skill || !TestEqual(TEXT("set-up: the row gives one line"), WearVoidRow(Who, Row), 1))
		{
			return false;
		}
		Skill->bFreeRepeatHasOrigin = true;
		Skill->FreeRepeatOrigin = From;
		return Who.UseAimedAt(Skill, Aim);
	};

	TestTrue(TEXT("it is cast from the gadget's place"), CastFrom(User, GadgetAt, AimAt));
	TestTrue(TEXT("the one beside its aim is struck"), Beside.Lost() > 0.0f);
	TestEqual(TEXT("and dragged 2 m toward the aim"), Beside.From(AimAt), 3.0f * LastVoidMetre, 5.0f);
	TestEqual(TEXT("the one it is aimed at stays on the point"), Aimed.From(AimAt), 0.0f, 5.0f);

	TestTrue(TEXT("it is cast where a trap went off"), CastFrom(TrapsUser, TrapAt, TrapAt));
	TestTrue(TEXT("the one 5 m away is struck"), ByTheTrap.Lost() > 0.0f);
	TestEqual(TEXT("and dragged 2 m toward that place"), ByTheTrap.From(TrapAt), 3.0f * LastVoidMetre, 5.0f);
	return true;
}

// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmVoidDarkStarSecondCentreTest,
	"Cataclysm.VoidDragEnchantment.DarkStarsSecondStrikeDragsToItsOwnMiddleToo",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * "To its own center instead of toward you" for a player with the Singularity's Binary, whose area skills strike round a second
 * enemy as well. The star bursts 10 m ahead. The most crowded enemy within 12 m of it stands 10 m north of that point with two
 * others 1.8 m east and west of it, near enough to crowd it (`UCataclysmNeighbours::NeighbourMetres`). Both end beside it.
 */
bool FCataclysmVoidDarkStarSecondCentreTest::RunTest(const FString&)
{
	using namespace CataclysmVoidDragEnchantmentTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	const FVector Point = DragMetres(10.0f, 0.0f);
	const FVector Second = DragMetres(10.0f, 10.0f);
	// A PLAYER CHARACTER: who stands round whom is asked for a character alone.
	FStandPlayer User(World);
	if (!TestTrue(TEXT("set-up: a player whose skills find its cursor"), User.IsReady()))
	{
		return false;
	}
	FLastVoidCreature AtTheBurst(World, Point);
	FLastVoidCreature Crowded(World, Second);
	FLastVoidCreature East(World, Second + DragMetres(1.8f, 0.0f));
	FLastVoidCreature West(World, Second - DragMetres(1.8f, 0.0f));
	UCataclysmProjectileSkill* Skill = User.GrantRow<UCataclysmProjectileSkill>(TEXT("Void_Greatsword_Special"));
	if (!TestNotNull(TEXT("set-up: Dark Star is granted"), Skill)
		|| !TestEqual(TEXT("set-up: the row gives one line"),
					  WearVoidRowsOn(*User.System, {DragStarCentreRow},
									 {{FName(UCataclysmAreaStrikes::SecondCentreMetresStat), 12.0f}}), 1))
	{
		return false;
	}
	User.Fill(/*Attack=*/100.0f);

	TestTrue(TEXT("it is used"), User.UseAimedAt(Skill, Point));
	LastVoidFlyEveryShot(World);
	TestTrue(TEXT("it bursts at its point"), AtTheBurst.Lost() > 0.0f);
	TestTrue(TEXT("and strikes round the most crowded one"), Crowded.Lost() > 0.0f && East.Lost() > 0.0f && West.Lost() > 0.0f);
	const FVector Middle = Crowded.Actor->GetActorLocation();
	TestTrue(FString::Printf(TEXT("the one east of it ends beside it (%.0f cm away)"), East.From(Middle)),
			 East.From(Middle) < 120.0f);
	TestTrue(FString::Printf(TEXT("and the one west of it (%.0f cm away)"), West.From(Middle)), West.From(Middle) < 120.0f);
	return true;
}

// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmVoidDragsWithHeaviestBodyTest,
	"Cataclysm.VoidDragEnchantment.WithHeaviestBodyCrushStrikesWhereTheEnemiesWentAndSnatchStillBringsThemToItsUser",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The Singularity's Heaviest Body: "your pulls go toward the strongest enemy within 6 metres of their centre instead, and an
 * area skill that pulls before it strikes then strikes there". CRUSH: the strongest stands 5.5 m from the point and another 3 m
 * from it on the other side; the other is drawn to the strongest and both are struck. SNATCH that brings to its user: the
 * strongest within its reach and another both come to the user, because no strong enemy stands near the user's feet.
 */
bool FCataclysmVoidDragsWithHeaviestBodyTest::RunTest(const FString&)
{
	using namespace CataclysmVoidDragEnchantmentTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	const FVector Point = DragMetres(10.0f, 0.0f);
	const FVector SnatcherAt = DragMetres(0.0f, 60.0f);
	const TPair<const TCHAR*, float> HeaviestBody(UCataclysmEnemyMoves::PullsGoToTheStrongestStat, 1.0f);
	FLastVoidFighter Crusher(World, FVector::ZeroVector);
	FLastVoidCreature Strongest(World, Point + DragMetres(0.0f, 5.5f), /*RarityStep=*/1);
	FLastVoidCreature Other(World, Point - DragMetres(0.0f, 3.0f));
	FLastVoidFighter Snatcher(World, SnatcherAt);
	FLastVoidCreature SeizedStrongest(World, SnatcherAt + Point, /*RarityStep=*/1);
	FLastVoidCreature SeizedOther(World, SnatcherAt + Point + DragMetres(0.0f, 2.0f));
	UCataclysmProjectileSkill* Crush = Crusher.GrantRow<UCataclysmProjectileSkill>(TEXT("Void_Staff_Heavy"));
	UCataclysmProjectileSkill* Snatch = Snatcher.GrantRow<UCataclysmProjectileSkill>(TEXT("Void_Whip_Special"));
	if (!TestTrue(TEXT("set-up: both skills are granted"), Crush && Snatch)
		|| !TestEqual(TEXT("set-up: Crush's three lines"), DragWear(Crusher, {DragCrushRow}, {HeaviestBody}), 3)
		|| !TestEqual(TEXT("set-up: Snatch's one"), DragWear(Snatcher, {DragSnatchRow}, {HeaviestBody}), 1))
	{
		return false;
	}

	TestTrue(TEXT("Crush is used"), Crusher.UseAimedAt(Crush, Point));
	TestEqual(TEXT("the strongest stays where it stood"), Strongest.From(Point), 5.5f * LastVoidMetre, 5.0f);
	TestTrue(FString::Printf(TEXT("the other is drawn to it (%.0f cm away)"), Other.From(Strongest.Actor->GetActorLocation())),
			 Other.From(Strongest.Actor->GetActorLocation()) < LastVoidHeapedCm);
	TestTrue(TEXT("**and both are struck there**"), Strongest.Lost() > 0.0f && Other.Lost() > 0.0f);

	TestTrue(TEXT("Snatch is used"), Snatcher.UseAimedAt(Snatch, SnatcherAt + Point));
	TestTrue(TEXT("both are struck"), SeizedStrongest.Lost() > 0.0f && SeizedOther.Lost() > 0.0f);
	TestTrue(FString::Printf(TEXT("**the strongest comes to its user (%.0f cm away)**"), SeizedStrongest.From(SnatcherAt)),
			 SeizedStrongest.From(SnatcherAt) < LastVoidHeapedCm);
	TestTrue(FString::Printf(TEXT("**and so does the other (%.0f cm away)**"), SeizedOther.From(SnatcherAt)),
			 SeizedOther.From(SnatcherAt) < LastVoidHeapedCm);
	return true;
}

#endif // WITH_AUTOMATION_TESTS
