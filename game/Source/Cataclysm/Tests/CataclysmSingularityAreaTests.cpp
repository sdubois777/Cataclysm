// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmAreaStrikes.h"
#include "AbilitySystem/CataclysmGroundZone.h"
#include "AbilitySystem/CataclysmSkillTemplate.h"
#include "Tests/CataclysmSingularityTestPlayer.h"

/**
 * The Singularity's tree, stage 3 (2026-12-22): how an area skill strikes, on the tables' own rows. Every figure is a blow with
 * the node over the same blow without it, so none states a skill's damage. Aimed skills are used as a free start is, which
 * gives them an aim a test has no cursor for.
 */
namespace CataclysmSingularityAreaTest
{
	using namespace CataclysmSingularityNodeTest;

	/** What `Do` takes from `Enemy`. */
	inline float SingularityAreaTaken(const ACataclysmEnemyCharacter* Enemy, TFunctionRef<void()> Do)
	{
		const float Before = SingularityHealthOf(Enemy);
		Do();
		return Before - SingularityHealthOf(Enemy);
	}
}

#define SINGULARITY_AREA_TEST_BEGINS() \
	using namespace CataclysmSingularityAreaTest; \
	const CataclysmTestWorld::FScopedCritRoll NoCritical(99.0f); \
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay(); \
	if (!TestNotNull(TEXT("a world"), World)) \
	{ \
		return false; \
	} \
	ON_SCOPE_EXIT { World->DestroyWorld(false); }; \
	const FSingularityPlayer Player(World); \
	if (!Player.IsReady(*this)) \
	{ \
		return false; \
	}

CATACLYSM_SINGULARITY_NODE_TEST(FCataclysmSingularityHeavyCentreTest,
	"Cataclysm.SingularityTree.AnAreaSkillDealsMoreDamageTheNearerAnEnemyIsToItsCentre")
{
	SINGULARITY_AREA_TEST_BEGINS();
	// HEAVY CENTRE (Singularity_keystone_b_kA): "50% more in the middle, falling evenly to no extra damage at the edge."
	UCataclysmProjectileSkill* Skill = SingularityAimed(Player, SingularityFalls);
	if (!TestNotNull(TEXT("set-up: an aimed area skill"), Skill))
	{
		return false;
	}
	Player.Take({});
	const float Reach = Skill->ScaledRadiusCm() / 100.0f;
	TestEqual(TEXT("set-up: it reaches 4 metres"), Reach, 4.0f, 0.01f);
	ACataclysmEnemyCharacter* Middle = SingularityCreatureAt(World, 10.0f, 0.0f);
	ACataclysmEnemyCharacter* Halfway = SingularityCreatureAt(World, 10.0f, 2.0f);
	ACataclysmEnemyCharacter* Edge = SingularityCreatureAt(World, 10.0f, -3.98f);
	const auto Use = [&] { TestTrue(TEXT("set-up: it is used"), SingularityUseAt(Player, Skill, 10.0f)); };
	const float Plain = SingularityAreaTaken(Middle, Use);
	TestTrue(TEXT("set-up: it deals damage"), Plain > 0.0f);

	Player.Take({{TEXT("Singularity_keystone_b_kA"), 1, 0}});
	const float HalfwayHeld = SingularityHealthOf(Halfway);
	const float EdgeHeld = SingularityHealthOf(Edge);
	TestEqual(TEXT("**50% more in the middle**"), SingularityAreaTaken(Middle, Use) / Plain, 1.5f, 0.01f);
	TestEqual(TEXT("**25% more halfway to the edge**"), (HalfwayHeld - SingularityHealthOf(Halfway)) / Plain, 1.25f, 0.01f);
	TestEqual(TEXT("**nothing more at the edge**"), (EdgeHeld - SingularityHealthOf(Edge)) / Plain, 1.0f, 0.01f);

	Skill->SkillTags = UCataclysmSkillShapes::TagsFromCell(TEXT("Type.Spell"));
	TestEqual(TEXT("control: a skill without the area tag deals no more"), SingularityAreaTaken(Middle, Use) / Plain, 1.0f, 0.01f);
	return true;
}

CATACLYSM_SINGULARITY_NODE_TEST(FCataclysmSingularityCollapsingStarTest,
	"Cataclysm.SingularityTree.AnAreaSkillAtFullFervourSpendsItPullsATwiceAsWideAreaAndDealsMore")
{
	SINGULARITY_AREA_TEST_BEGINS();
	// COLLAPSING STAR (Singularity_keystone_spine_003): "An area skill that deals damage, used at full Fervour, spends it all,
	// first pulls every enemy in an area twice as wide to its centre, and deals 1% more damage for each Fervour spent. Earlier
	// pulls and pushes do not shorten this pull, and it does not shorten later ones."
	for (const TCHAR* Cell : {SingularityFalls, SingularityFlies})
	{
		const FString Way = Cell == SingularityFlies ? TEXT("a shot: ") : TEXT("a blow that falls: ");
		UCataclysmProjectileSkill* Skill = SingularityAimed(Player, Cell);
		if (!TestNotNull(Way + TEXT("set-up: an aimed area skill"), Skill))
		{
			return false;
		}
		Player.Take({{TEXT("Singularity_keystone_spine_003"), 1, 0}});
		const float Full = Player.Get(NodeResource::GetMaxClassResourceAttribute());
		TestTrue(Way + TEXT("set-up: a bar"), Full > 0.0f);
		ACataclysmEnemyCharacter* Near = SingularityCreatureAt(World, 10.0f, 2.0f);
		ACataclysmEnemyCharacter* Far = SingularityCreatureAt(World, 10.0f, -7.0f);
		ACataclysmEnemyCharacter* Outside = SingularityCreatureAt(World, 10.0f, 9.0f);
		const auto Use = [&] { TestTrue(Way + TEXT("set-up: it is used"), SingularityUseAt(Player, Skill, 10.0f)); };

		Player.SetFervour(Full - 1.0f);
		const float FarFull = SingularityHealthOf(Far);
		const float Plain = SingularityAreaTaken(Near, Use);
		TestTrue(Way + TEXT("set-up: it deals damage"), Plain > 0.0f);
		TestEqual(Way + TEXT("control: a bar short of full is kept"), Player.Fervour(), Full - 1.0f, 0.01f);
		TestEqual(Way + TEXT("control: and nobody is pulled"), SingularityAreaMetres(Far, 10.0f), 7.0f, 0.02f);
		TestEqual(Way + TEXT("control: or struck outside the area"), SingularityHealthOf(Far), FarFull);

		// PULLED THREE TIMES JUST BEFORE, which would leave a skill's own pull an eighth of its distance.
		for (int32 Earlier = 0; Earlier < 3; ++Earlier)
		{
			UCataclysmSkillEffects::ApplyPullFrom(Player.Character, Far, SingularityAreaPlace(10.0f, -20.0f), 1.0f);
		}
		Player.SetFervour(Full);
		TestEqual(Way + TEXT("**1% more for each Fervour spent**"), SingularityAreaTaken(Near, Use) / Plain,
				  1.0f + Full / 100.0f, 0.01f);
		TestEqual(Way + TEXT("**the whole bar is spent**"), Player.Fervour(), 0.0f, 0.01f);
		TestTrue(Way + FString::Printf(TEXT("**an enemy 7 metres from the centre is brought to it (%.2f)**"),
									   SingularityAreaMetres(Far, 10.0f)),
				 SingularityAreaMetres(Far, 10.0f) < 2.0f);
		TestTrue(Way + TEXT("**and struck**"), SingularityHealthOf(Far) < FarFull);
		TestEqual(Way + TEXT("control: one 9 metres away stays"), SingularityAreaMetres(Outside, 10.0f), 9.0f, 0.02f);

		Player.SetFervour(Full);
		TestTrue(Way + TEXT("set-up: a repeat that pays nothing"), SingularityUseAt(Player, Skill, 10.0f, 0.0f, /*bPays=*/false));
		TestEqual(Way + TEXT("control: it spends nothing"), Player.Fervour(), Full, 0.01f);
		Skill->SkillTags = UCataclysmSkillShapes::TagsFromCell(TEXT("Type.Spell"));
		Use();
		TestEqual(Way + TEXT("control: nor does a skill without the area tag"), Player.Fervour(), Full, 0.01f);
		for (ACataclysmEnemyCharacter* Each : {Near, Far, Outside})
		{
			Each->Destroy();
		}
	}
	return true;
}

CATACLYSM_SINGULARITY_NODE_TEST(FCataclysmSingularityLastingPullTest,
	"Cataclysm.SingularityTree.AnAreaSkillKeepsDrawingEnemiesToItsCentreForTwoSeconds")
{
	SINGULARITY_AREA_TEST_BEGINS();
	// LASTING PULL (Singularity_capstone_25, option 1): "After your area skills strike, they keep drawing the enemies in their
	// area to its centre at 1.5 metres per second for 2 seconds."
	for (const TCHAR* Cell : {SingularityFalls, SingularityFlies})
	{
		const FString Way = Cell == SingularityFlies ? TEXT("a shot: ") : TEXT("a blow that falls: ");
		UCataclysmProjectileSkill* Skill = SingularityAimed(Player, Cell);
		if (!TestNotNull(Way + TEXT("set-up: an aimed area skill"), Skill))
		{
			return false;
		}
		Player.Take({});
		ACataclysmEnemyCharacter* Inside = SingularityCreatureAt(World, 10.0f, 3.5f);
		ACataclysmEnemyCharacter* Outside = SingularityCreatureAt(World, 10.0f, -6.0f);
		TestTrue(Way + TEXT("set-up: it is used"), SingularityUseAt(Player, Skill, 10.0f));
		TestEqual(Way + TEXT("control: no ground is left without the node"), SingularityDrawingGrounds(World).Num(), 0);

		Player.Take({{TEXT("Singularity_capstone_25"), 1, 1}});
		TestTrue(Way + TEXT("set-up: it is used again"), SingularityUseAt(Player, Skill, 10.0f));
		const TArray<ACataclysmGroundZone*> Grounds = SingularityDrawingGrounds(World);
		if (!TestEqual(Way + TEXT("**one ground draws**"), Grounds.Num(), 1))
		{
			return false;
		}
		TestEqual(Way + TEXT("**at the centre of the strike**"),
				  static_cast<float>(FVector::Dist2D(Grounds[0]->GetActorLocation(), SingularityAreaPlace(10.0f))), 0.0f, 25.0f);
		TestEqual(Way + TEXT("**at 1.5 metres per second**"), Grounds[0]->PullsEnemiesCmPerSecond(), 150.0f, 0.01f);
		TestEqual(Way + TEXT("**for 2 seconds**"), Grounds[0]->GetLifeSpan(), 2.0f, 0.06f);
		Grounds[0]->PullStep(1.0f);
		TestEqual(Way + TEXT("**an enemy in the area is 1.5 metres nearer after a second**"), SingularityAreaMetres(Inside, 10.0f),
				  2.0f, 0.05f);
		TestEqual(Way + TEXT("control: one outside it stays"), SingularityAreaMetres(Outside, 10.0f), 6.0f, 0.02f);
		CataclysmTestWorld::RunClock(World, 2.2f);
		TestEqual(Way + TEXT("and it is gone after that"), SingularityDrawingGrounds(World).Num(), 0);
		Inside->Destroy();
		Outside->Destroy();
	}
	return true;
}

CATACLYSM_SINGULARITY_NODE_TEST(FCataclysmSingularityBinaryTest,
	"Cataclysm.SingularityTree.AnAreaSkillStrikesAtASecondCentreAndEachStrikeDealsLess")
{
	SINGULARITY_AREA_TEST_BEGINS();
	// BINARY (Singularity_capstone_50, option 1): "Your area skills strike at two centres: their own, and the enemy within 8
	// metres of that centre that has the most other enemies within 2 metres of it. Each strike deals 35% less damage. With no
	// enemy there, the skill strikes once, at full damage."
	const TArray<FSingularityPick> Binary = {{TEXT("Singularity_capstone_50"), 1, 1}};
	for (const TCHAR* Cell : {SingularityFalls, SingularityFlies})
	{
		const FString Way = Cell == SingularityFlies ? TEXT("a shot: ") : TEXT("a blow that falls: ");
		UCataclysmProjectileSkill* Skill = SingularityAimed(Player, Cell);
		if (!TestNotNull(Way + TEXT("set-up: an aimed area skill"), Skill))
		{
			return false;
		}
		Player.Take({});
		ACataclysmEnemyCharacter* Alone = SingularityCreatureAt(World, 10.0f, 1.5f);
		const auto Use = [&] { TestTrue(Way + TEXT("set-up: it is used"), SingularityUseAt(Player, Skill, 10.0f)); };
		const float Plain = SingularityAreaTaken(Alone, Use);
		TestTrue(Way + TEXT("set-up: it deals damage"), Plain > 0.0f);

		Player.Take(Binary);
		TestEqual(Way + TEXT("**both strikes reach an enemy that stands alone, at 65% each**"),
				  SingularityAreaTaken(Alone, Use) / Plain, 1.3f, 0.01f);

		ACataclysmEnemyCharacter* Crowded = SingularityCreatureAt(World, 10.0f, -7.0f);
		ACataclysmEnemyCharacter* Beside = SingularityCreatureAt(World, 11.5f, -7.0f);
		ACataclysmEnemyCharacter* Behind = SingularityCreatureAt(World, 8.5f, -7.0f);
		const float CrowdedFull = SingularityHealthOf(Crowded);
		const float BesideFull = SingularityHealthOf(Beside);
		TestEqual(Way + TEXT("**65% for the enemy at the first centre**"), SingularityAreaTaken(Alone, Use) / Plain, 0.65f, 0.01f);
		TestEqual(Way + TEXT("**65% for the most crowded enemy, 7 metres away**"),
				  (CrowdedFull - SingularityHealthOf(Crowded)) / Plain, 0.65f, 0.01f);
		TestEqual(Way + TEXT("**and for the one beside it**"), (BesideFull - SingularityHealthOf(Beside)) / Plain, 0.65f, 0.01f);
		for (ACataclysmEnemyCharacter* Each : {Alone, Crowded, Beside, Behind})
		{
			Each->Destroy();
		}
	}

	// NOBODY WITHIN 8 METRES of the centre of an area wider than that.
	UCataclysmProjectileSkill* Wide = SingularityAimed(Player, TEXT("Range=20; Radius=12; Pierce=0; Speed=0"));
	if (!TestNotNull(TEXT("set-up: a wide skill"), Wide))
	{
		return false;
	}
	ACataclysmEnemyCharacter* FarOff = SingularityCreatureAt(World, 10.0f, 10.0f);
	const auto UseWide = [&] { TestTrue(TEXT("set-up: it is used"), SingularityUseAt(Player, Wide, 10.0f)); };
	Player.Take({});
	const float Plain = SingularityAreaTaken(FarOff, UseWide);
	Player.Take(Binary);
	TestTrue(TEXT("set-up: it deals damage"), Plain > 0.0f);
	TestEqual(TEXT("**with no enemy there it strikes once, at full damage**"), SingularityAreaTaken(FarOff, UseWide) / Plain, 1.0f,
			  0.01f);
	return true;
}

CATACLYSM_SINGULARITY_NODE_TEST(FCataclysmSingularityFixedStarTest,
	"Cataclysm.SingularityTree.StandingStillDrawsEnemiesNearerAndTheNearestTakeMoreDamage")
{
	SINGULARITY_AREA_TEST_BEGINS();
	// FIXED STAR (Singularity_capstone_100, option 2): "While you stand still, every enemy within 10 metres is drawn toward you
	// at 1.5 metres per second, and enemies within 3 metres of you take 30% more damage from you."
	ACataclysmEnemyCharacter* Beside = SingularityCreatureAt(World, 2.0f, 0.0f);
	ACataclysmEnemyCharacter* Away = SingularityCreatureAt(World, 0.0f, 8.0f);
	ACataclysmEnemyCharacter* Outside = SingularityCreatureAt(World, 0.0f, -12.0f);
	const auto HitFor = [&Player](ACataclysmEnemyCharacter* Enemy)
	{
		return SingularityAreaTaken(Enemy, [&] { Player.Hit(Enemy, SingularityMelee); });
	};
	Player.Take({});
	CataclysmTestWorld::RunClock(World, 0.6f);
	const float Plain = HitFor(Beside);
	TestTrue(TEXT("set-up: a hit deals damage"), Plain > 0.0f);
	TestEqual(TEXT("control: nothing draws without the node"), SingularityDrawingGrounds(World).Num(), 0);

	Player.Take({{TEXT("Singularity_capstone_100"), 1, 2}});
	CataclysmTestWorld::RunClock(World, 0.6f);
	const TArray<ACataclysmGroundZone*> Grounds = SingularityDrawingGrounds(World);
	if (!TestEqual(TEXT("**one ground draws**"), Grounds.Num(), 1))
	{
		return false;
	}
	TestEqual(TEXT("**at 1.5 metres per second**"), Grounds[0]->PullsEnemiesCmPerSecond(), 150.0f, 0.01f);
	Grounds[0]->PullStep(1.0f);
	TestEqual(TEXT("**an enemy 8 metres away is 1.5 metres nearer after a second**"), SingularityAreaMetres(Away, 0.0f), 6.5f, 0.05f);
	TestEqual(TEXT("control: one 12 metres away stays"), SingularityAreaMetres(Outside, 0.0f), 12.0f, 0.02f);
	Beside->SetActorLocation(SingularityAreaPlace(2.0f));
	TestEqual(TEXT("**30% more within 3 metres**"), HitFor(Beside) / Plain, 1.3f, 0.01f);
	TestEqual(TEXT("control: no more 6.5 metres away"), HitFor(Away) / Plain, 1.0f, 0.01f);
	CataclysmTestWorld::RunClock(World, 2.0f);
	TestEqual(TEXT("and it goes on for as long as the player stands"), SingularityDrawingGrounds(World).Num(), 1);

	// A STEP EVERY TWENTIETH OF A SECOND, so that every quarter-second sample sees the player walking.
	for (int32 Step = 0; Step < 8; ++Step)
	{
		Player.Character->AddActorWorldOffset(FVector(10.0f, 0.0f, 0.0f));
		CataclysmTestWorld::RunClock(World, 0.05f);
	}
	TestTrue(TEXT("set-up: the player reads as walking"), Player.System->IsMoving());
	TestEqual(TEXT("**nothing draws while the player walks**"), SingularityDrawingGrounds(World).Num(), 0);
	TestEqual(TEXT("**and an enemy beside them takes no more**"), HitFor(Beside) / Plain, 1.0f, 0.01f);
	return true;
}

CATACLYSM_SINGULARITY_NODE_TEST(FCataclysmSingularityBlackStarTest,
	"Cataclysm.SingularityTree.AnAreaSkillStrikesHalfAsWideForTwiceTheDamageAndPullsInTheRest")
{
	SINGULARITY_AREA_TEST_BEGINS();
	// BLACK STAR (Singularity_capstone_200, option 1): "Your area skills strike half as wide and deal twice the damage. Every
	// enemy in the part they gave up is first pulled into what is left."
	const FSingularityPick BlackStar = {TEXT("Singularity_capstone_200"), 1, 1};
	for (const TCHAR* Cell : {SingularityFalls, SingularityFlies})
	{
		const FString Way = Cell == SingularityFlies ? TEXT("a shot: ") : TEXT("a blow that falls: ");
		UCataclysmProjectileSkill* Skill = SingularityAimed(Player, Cell);
		if (!TestNotNull(Way + TEXT("set-up: an aimed area skill"), Skill))
		{
			return false;
		}
		Player.Take({});
		ACataclysmEnemyCharacter* Inner = SingularityCreatureAt(World, 10.0f, 1.5f);
		ACataclysmEnemyCharacter* Outer = SingularityCreatureAt(World, 10.0f, -3.5f);
		ACataclysmEnemyCharacter* Outside = SingularityCreatureAt(World, 10.0f, 6.0f);
		const auto Use = [&] { TestTrue(Way + TEXT("set-up: it is used"), SingularityUseAt(Player, Skill, 10.0f)); };
		const float Plain = SingularityAreaTaken(Inner, Use);
		TestTrue(Way + TEXT("set-up: it deals damage"), Plain > 0.0f);

		Player.Take({BlackStar});
		TestEqual(Way + TEXT("**it reaches 2 metres instead of 4**"), Skill->ScaledRadiusCm(), 200.0f, 1.0f);
		const float OuterHeld = SingularityHealthOf(Outer);
		TestEqual(Way + TEXT("**twice the damage**"), SingularityAreaTaken(Inner, Use) / Plain, 2.0f, 0.01f);
		TestEqual(Way + TEXT("**also to the enemy it pulled in**"), (OuterHeld - SingularityHealthOf(Outer)) / Plain, 2.0f, 0.01f);
		const float OuterStands = SingularityAreaMetres(Outer, 10.0f);
		TestTrue(Way + FString::Printf(TEXT("**which stands just inside the edge (%.2f)**"), OuterStands),
				 OuterStands <= 2.0f && OuterStands >= 1.7f);
		TestEqual(Way + TEXT("control: one outside the whole area stays"), SingularityAreaMetres(Outside, 10.0f), 6.0f, 0.02f);

		// WITH COLLAPSING STAR, "twice as wide" is twice the width before it was halved: 8 metres.
		Player.Take({BlackStar, {TEXT("Singularity_keystone_spine_003"), 1, 0}});
		const float Full = Player.Get(NodeResource::GetMaxClassResourceAttribute());
		Player.SetFervour(Full);
		const float OutsideHeld = SingularityHealthOf(Outside);
		Use();
		TestTrue(Way + TEXT("**with Collapsing Star an enemy 6 metres away is brought in**"),
				 SingularityAreaMetres(Outside, 10.0f) < 2.0f);
		TestEqual(Way + TEXT("**and takes both nodes' damage**"), (OutsideHeld - SingularityHealthOf(Outside)) / Plain,
				  2.0f * (1.0f + Full / 100.0f), 0.03f);
		for (ACataclysmEnemyCharacter* Each : {Inner, Outer, Outside})
		{
			Each->Destroy();
		}
	}
	return true;
}

CATACLYSM_SINGULARITY_NODE_TEST(FCataclysmSingularitySatelliteTest,
	"Cataclysm.SingularityTree.AnAimedAreaSkillCirclesThePlayerAndStrikesFourTimesMore")
{
	SINGULARITY_AREA_TEST_BEGINS();
	// SATELLITE (Singularity_capstone_200, option 2): "An area skill you aim strikes where you aimed it, then circles you at 5
	// metres for 4 seconds, striking again once a second for 30% of its damage."
	const TArray<FSingularityPick> Satellite = {{TEXT("Singularity_capstone_200"), 1, 2}};
	for (const bool bFlies : {false, true})
	{
		const FString Way = bFlies ? TEXT("a shot: ") : TEXT("a blow that falls: ");
		UCataclysmProjectileSkill* Skill = SingularityAimed(
			Player, bFlies ? TEXT("Range=20; Radius=2; Pierce=0; Speed=1200; LandsAtAim=1") : TEXT("Range=20; Radius=2; Pierce=0; Speed=0"));
		if (!TestNotNull(Way + TEXT("set-up: an aimed area skill"), Skill))
		{
			return false;
		}
		Player.Take({});
		// AIMED EAST, so the later strikes fall there, to the right of that, behind and to the left of the player, in that order.
		ACataclysmEnemyCharacter* Aimed = SingularityCreatureAt(World, 12.0f, 1.0f);
		ACataclysmEnemyCharacter* const Round[] = {
			SingularityCreatureAt(World, 5.0f, 1.2f), SingularityCreatureAt(World, 0.0f, 5.0f),
			SingularityCreatureAt(World, -5.0f, 0.0f), SingularityCreatureAt(World, 0.0f, -5.0f)};
		const auto Use = [&] { TestTrue(Way + TEXT("set-up: it is used"), SingularityUseAt(Player, Skill, 12.0f)); };
		const float Plain = SingularityAreaTaken(Aimed, Use);
		TestTrue(Way + TEXT("set-up: it deals damage"), Plain > 0.0f);

		Player.Take(Satellite);
		TArray<float> Held;
		for (const ACataclysmEnemyCharacter* Each : Round)
		{
			Held.Add(SingularityHealthOf(Each));
		}
		TestEqual(Way + TEXT("**its first strike deals its whole damage where it was aimed**"),
				  SingularityAreaTaken(Aimed, Use) / Plain, 1.0f, 0.01f);
		const float AimedHeld = SingularityHealthOf(Aimed);
		for (int32 Second = 1; Second <= 4; ++Second)
		{
			CataclysmTestWorld::RunClock(World, Second == 1 ? 1.1f : 1.0f);
			for (int32 Which = 0; Which < 4; ++Which)
			{
				TestEqual(Way + FString::Printf(TEXT("**after %d s, place %d of the circle has taken its share**"), Second, Which + 1),
						  (Held[Which] - SingularityHealthOf(Round[Which])) / Plain, Which < Second ? 0.3f : 0.0f, 0.01f);
			}
		}
		CataclysmTestWorld::RunClock(World, 2.0f);
		TestEqual(Way + TEXT("no fifth strike"), (Held[0] - SingularityHealthOf(Round[0])) / Plain, 0.3f, 0.01f);
		TestEqual(Way + TEXT("control: where it was aimed is struck once"), SingularityHealthOf(Aimed), AimedHeld);
		Aimed->Destroy();
		for (ACataclysmEnemyCharacter* Each : Round)
		{
			Each->Destroy();
		}
	}

	// A STRIKE ROUND THE PLAYER IS NOT AIMED.
	UCataclysmStrikeSkill* Swing = SingularityAreaSkill<UCataclysmStrikeSkill>(
		Player, ECataclysmAbilitySlot::Heavy, TEXT("Radius=3; Angle=360"), TEXT("Type.Melee, Type.AOE.PointBlank"));
	ACataclysmEnemyCharacter* Ahead = SingularityCreatureAt(World, 5.0f, 0.0f);
	if (!TestNotNull(TEXT("set-up: a strike"), Swing))
	{
		return false;
	}
	ACataclysmEnemyCharacter* Beside = SingularityCreatureAt(World, 0.0f, 2.0f);
	TestTrue(TEXT("set-up: it strikes"), SingularityAreaTaken(Beside, [&] { Swing->SwingOnce(); }) > 0.0f);
	TestEqual(TEXT("control: a strike round the player does not circle"),
			  SingularityAreaTaken(Ahead, [&] { CataclysmTestWorld::RunClock(World, 4.5f); }), 0.0f, 0.01f);
	return true;
}

#endif // WITH_AUTOMATION_TESTS
