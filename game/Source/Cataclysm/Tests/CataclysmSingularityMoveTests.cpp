// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmDamageCalculation.h"
#include "AbilitySystem/CataclysmEnemyMoves.h"
#include "AbilitySystem/CataclysmSkillTemplate.h"
#include "Tests/CataclysmSingularityTestPlayer.h"
#include "Components/BoxComponent.h"

/**
 * The Singularity's tree, stage 2 (2026-12-22): what a pull or a push does once it has ended, on the tables' own rows. The
 * settling is one frame after the move, so each case runs the clock a tenth of a second before it reads anything.
 */
namespace CataclysmSingularityMoveTest
{
	using namespace CataclysmSingularityNodeTest;
	using FEffects = UCataclysmSkillEffects;

	/** Long enough for the settling of the frame's moves, short of everything that is counted in seconds. */
	inline void SingularitySettle(UWorld* World) { CataclysmTestWorld::RunClock(World, 0.1f); }

	inline FVector SingularityAtMetres(float X, float Y = 0.0f) { return FVector(X * 100.0f, Y * 100.0f, 0.0f); }

	/** How far `Who` stands from (X, Y) metres, in metres. */
	inline float SingularityMetresFrom(const AActor* Who, float X, float Y = 0.0f)
	{
		return static_cast<float>(FVector::Dist2D(Who->GetActorLocation(), SingularityAtMetres(X, Y))) / 100.0f;
	}

	/** Something solid that stands `X` to `X + 2` metres east of the origin and 6 metres wide. */
	inline void SingularityWallFrom(UWorld* World, float X, float Y)
	{
		const FVector Where = SingularityAtMetres(X + 1.0f, Y);
		AActor* Wall = World->SpawnActor<AActor>(Where, FRotator::ZeroRotator);
		UBoxComponent* Solid = NewObject<UBoxComponent>(Wall);
		Solid->InitBoxExtent(FVector(100.0f, 300.0f, 300.0f));
		Solid->SetCollisionProfileName(TEXT("BlockAll"));
		Wall->SetRootComponent(Solid);
		Solid->RegisterComponent();
		Wall->SetActorLocation(Where);
	}

	/** A strike of the player's with these cells, ready to be swung. */
	inline UCataclysmStrikeSkill* SingularityStrike(const FSingularityPlayer& Player, const TCHAR* Cell)
	{
		const FGameplayAbilitySpecHandle Handle = Player.System->GiveAbilityInSlot(
			UCataclysmStrikeSkill::StaticClass(), ECataclysmAbilitySlot::Heavy, /*Level=*/100, Player.Character);
		FGameplayAbilitySpec* Spec = Handle.IsValid() ? Player.System->FindAbilitySpecFromHandle(Handle) : nullptr;
		UCataclysmStrikeSkill* Swing = Spec ? Cast<UCataclysmStrikeSkill>(Spec->GetPrimaryInstance()) : nullptr;
		if (Swing)
		{
			Swing->SkillName = TEXT("Test Swing");
			Swing->Params = UCataclysmSkillShapes::ParseParams(Cell);
			Swing->SkillTags = UCataclysmSkillShapes::TagsFromCell(TEXT("Type.Melee, Type.AOE.PointBlank"));
			Swing->DamagePercentOverride = 100.0f;
		}
		return Swing;
	}
}

#define SINGULARITY_MOVE_TEST_BEGINS() \
	using namespace CataclysmSingularityMoveTest; \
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

CATACLYSM_SINGULARITY_NODE_TEST(FCataclysmSingularityFallingShortTest,
	"Cataclysm.SingularityTree.APullThatFallsShortPaysFervourAndDealsDamageForTheMissingMetres")
{
	SINGULARITY_MOVE_TEST_BEGINS();
	// PULLED SHORT (Singularity_basic_c_a0): "When your pull or push falls short of its full distance, you gain 0.5 Fervour per
	// point, at most once a second. A steady pull never falls short." SPENT DISTANCE (Singularity_keystone_c_kA): "the enemy
	// takes 25% of your weapon damage for each metre it fell short, at most once a second."
	Player.Take({{TEXT("Singularity_basic_spine_000"), 1, 0},
				 {TEXT("Singularity_basic_c_a0"), 10, 0},
				 {TEXT("Singularity_keystone_c_kA"), 1, 0}});
	const float Weapon = FEffects::WeaponDamageOf(Player.System);
	TestTrue(TEXT("set-up: a weapon"), Weapon > 0.0f);
	ACataclysmEnemyCharacter* Pulled = SingularityCreatureAt(World, 9.0f, 0.0f);
	const float Full = SingularityHealthOf(Pulled);

	Player.SetFervour(0.0f);
	FEffects::ApplyPull(Player.Character, Pulled, 300.0f);
	SingularitySettle(World);
	TestEqual(TEXT("set-up: the first pull goes its 3 metres"), SingularityMetresFrom(Pulled, 6.0f), 0.0f, 0.02f);
	TestEqual(TEXT("control: a pull of its full distance pays the 2 for the move alone"), Player.Fervour(), 2.0f, 0.01f);
	TestEqual(TEXT("control: and deals nothing"), SingularityHealthOf(Pulled), Full);

	CataclysmTestWorld::RunClock(World, 1.1f);
	Player.SetFervour(0.0f);
	FEffects::ApplyPull(Player.Character, Pulled, 300.0f);
	SingularitySettle(World);
	TestEqual(TEXT("set-up: the second goes half as far"), SingularityMetresFrom(Pulled, 4.5f), 0.0f, 0.02f);
	TestEqual(TEXT("**Pulled Short at 10 points: 5 more**"), Player.Fervour(), 7.0f, 0.01f);
	const float AfterSecond = SingularityHealthOf(Pulled);
	TestEqual(TEXT("**Spent Distance: 37.5% of weapon damage for 1.5 metres**"), (Full - AfterSecond) / Weapon, 0.375f, 0.01f);

	FEffects::ApplyPull(Player.Character, Pulled, 100.0f);
	SingularitySettle(World);
	TestEqual(TEXT("in the same second a third pays nothing"), Player.Fervour(), 7.0f, 0.01f);
	TestEqual(TEXT("and deals nothing"), SingularityHealthOf(Pulled), AfterSecond);

	// TO THE PLAYER'S FEET THE FULL DISTANCE ENDS AGAINST THE PLAYER'S BODY, which nothing can stand inside.
	CataclysmTestWorld::RunClock(World, 1.1f);
	Player.SetFervour(0.0f);
	ACataclysmEnemyCharacter* ToTheFeet = SingularityCreatureAt(World, -4.0f, 0.0f);
	const float ItsFull = SingularityHealthOf(ToTheFeet);
	FEffects::ApplyPull(Player.Character, ToTheFeet, 0.0f);
	SingularitySettle(World);
	TestTrue(TEXT("set-up: it was brought to the feet"), SingularityMetresFrom(ToTheFeet, 0.0f) < 1.5f);
	TestEqual(TEXT("**an enemy brought to your feet has gone its full distance**"), Player.Fervour(), 2.0f, 0.01f);
	TestEqual(TEXT("and takes nothing"), SingularityHealthOf(ToTheFeet), ItsFull);

	// A WALL MAKES A PUSH FALL SHORT.
	CataclysmTestWorld::RunClock(World, 1.1f);
	ACataclysmEnemyCharacter* Walled = SingularityCreatureAt(World, 3.0f, 12.0f);
	SingularityWallFrom(World, 3.0f + Walled->GetSimpleCollisionRadius() / 100.0f + 1.0f, 12.0f);
	const float WalledFull = SingularityHealthOf(Walled);
	FEffects::ApplyKnockbackFrom(Player.Character, Walled, SingularityAtMetres(0.0f, 12.0f), 300.0f);
	SingularitySettle(World);
	TestEqual(TEXT("**a push of 3 metres that a wall stops after one deals 50%**"),
			  (WalledFull - SingularityHealthOf(Walled)) / Weapon, 0.5f, 0.02f);
	return true;
}

CATACLYSM_SINGULARITY_NODE_TEST(FCataclysmSingularityCrushedTest,
	"Cataclysm.SingularityTree.AMovedEnemyTakesDamageForEachEnemyBesideItAndASteadyPullHalf")
{
	SINGULARITY_MOVE_TEST_BEGINS();
	// CRUSHED TOGETHER (Singularity_keystone_a_kA): "takes 10% of your weapon damage for each other enemy within 2 metres of it
	// once all the enemies of that pull or push have stopped, up to 10 enemies, at most once a second. A steady pull deals half
	// as much, and another pull or push in the same second adds the other half."
	Player.Take({{TEXT("Singularity_keystone_a_kA"), 1, 0}});
	const float Weapon = FEffects::WeaponDamageOf(Player.System);
	ACataclysmEnemyCharacter* Moved = SingularityCreatureAt(World, 8.0f, 0.0f);
	SingularityCreatureAt(World, 5.0f, 1.5f);
	ACataclysmEnemyCharacter* Beside = SingularityCreatureAt(World, 5.0f, -1.5f);
	const float BesideFull = SingularityHealthOf(Beside);
	const auto TakenOver = [World, Moved, Weapon](TFunctionRef<void()> Move)
	{
		const float Before = SingularityHealthOf(Moved);
		Move();
		SingularitySettle(World);
		return (Before - SingularityHealthOf(Moved)) / Weapon;
	};
	TestEqual(TEXT("**20% of weapon damage with two enemies beside where it stopped**"),
			  TakenOver([&] { FEffects::ApplyPull(Player.Character, Moved, 300.0f); }), 0.2f, 0.005f);
	TestEqual(TEXT("control: an enemy that was not moved takes nothing"), SingularityHealthOf(Beside), BesideFull);
	TestEqual(TEXT("nothing more in the same second"),
			  TakenOver([&] { FEffects::ApplyPull(Player.Character, Moved, 20.0f); }), 0.0f, 0.001f);

	CataclysmTestWorld::RunClock(World, 1.1f);
	const auto Steady = [&] { FEffects::NoteSteadyMove(Player.Character, Moved, /*bPush=*/false, /*bAgainst=*/false); };
	TestEqual(TEXT("**a steady pull deals half, 10%**"), TakenOver(Steady), 0.1f, 0.005f);
	TestEqual(TEXT("and no more while it goes on"), TakenOver(Steady), 0.0f, 0.001f);
	TestEqual(TEXT("**a single pull in the same second adds the other half**"),
			  TakenOver([&] { FEffects::ApplyPull(Player.Character, Moved, 20.0f); }), 0.1f, 0.005f);

	// A CROWD OF ONE (Singularity_keystone_c_kB) COUNTS FOR IT: "counts as having at least 4 other enemies within 2 metres."
	ACataclysmEnemyCharacter* Lone = SingularityCreatureAt(World, 0.0f, 20.0f);
	const float LoneFull = SingularityHealthOf(Lone);
	FEffects::ApplyPull(Player.Character, Lone, 100.0f);
	SingularitySettle(World);
	TestEqual(TEXT("control: a lone enemy takes nothing"), SingularityHealthOf(Lone), LoneFull);
	Player.Take({{TEXT("Singularity_keystone_a_kA"), 1, 0}, {TEXT("Singularity_keystone_c_kB"), 1, 0}});
	FEffects::ApplyPull(Player.Character, Lone, 100.0f);
	SingularitySettle(World);
	TestEqual(TEXT("**and 40% with A Crowd of One**"), (LoneFull - SingularityHealthOf(Lone)) / Weapon, 0.4f, 0.01f);

	// WITHERED TOUCH ON THE PLAYER LOWERS IT, as it lowers a nova: the damage is a share of the player's own weapon.
	const FGameplayTag Withered = UCataclysmSkillShapes::StatusTagFor(TEXT("Withered Touch"));
	CataclysmTestWorld::RunClock(World, 1.1f);
	TestTrue(TEXT("set-up: the player carries the curse"),
			 FEffects::ApplyTagForDuration(Beside, Player.Character, Withered, 60.0f) && FEffects::HasTag(Player.Character, Withered));
	const float BeforeTheCursedOne = SingularityHealthOf(Lone);
	FEffects::ApplyPull(Player.Character, Lone, 100.0f);
	SingularitySettle(World);
	TestEqual(TEXT("**under Withered Touch 80% of that, 32%**"), (BeforeTheCursedOne - SingularityHealthOf(Lone)) / Weapon, 0.32f, 0.01f);
	return true;
}

CATACLYSM_SINGULARITY_NODE_TEST(FCataclysmSingularityHeavyLandingTest,
	"Cataclysm.SingularityTree.AnEnemyMovedThreeMetresIsKnockedDownAndABossTakesMoreDamage")
{
	SINGULARITY_MOVE_TEST_BEGINS();
	// HEAVY LANDING (Singularity_keystone_c_kC): "An enemy you pull or push 3 metres or more is knocked down for 1 second where
	// it stops. A Boss you pull or push any distance takes 10% increased damage from all sources for 3 seconds instead. A steady
	// pull does neither."
	const CataclysmTestWorld::FScopedCritRoll NoCritical(99.0f);
	Player.Take({{TEXT("Singularity_keystone_c_kC"), 1, 0}});
	ACataclysmEnemyCharacter* Far = SingularityCreatureAt(World, 9.0f, 0.0f);
	ACataclysmEnemyCharacter* Near = SingularityCreatureAt(World, 0.0f, 9.0f);
	ACataclysmEnemyCharacter* Boss = SingularityCreatureAt(World, -9.0f, 0.0f, /*RarityStep=*/4);
	ACataclysmEnemyCharacter* Drawn = SingularityCreatureAt(World, 0.0f, -9.0f);
	const float BossBefore = Player.Hit(Boss, SingularityMelee).DealtToHealth;
	FEffects::ApplyPull(Player.Character, Far, 300.0f);
	FEffects::ApplyKnockback(Player.Character, Near, 290.0f);
	FEffects::NoteSteadyMove(Player.Character, Drawn, false, false);
	FEffects::NoteSteadyMove(Player.Character, Boss, false, false);
	SingularitySettle(World);
	TestTrue(TEXT("**one pulled 3 metres is knocked down**"), FEffects::IsKnockedDown(Far));
	TestFalse(TEXT("control: one pushed 2.9 metres is not"), FEffects::IsKnockedDown(Near));
	TestFalse(TEXT("control: nor one drawn steadily"), FEffects::IsKnockedDown(Drawn));
	TestEqual(TEXT("control: a Boss drawn steadily takes no more"),
			  Player.Hit(Boss, SingularityMelee).DealtToHealth / BossBefore, 1.0f, 0.002f);
	CataclysmTestWorld::RunClock(World, 1.1f);
	TestFalse(TEXT("and it gets up after the second"), FEffects::IsKnockedDown(Far));

	FEffects::ApplyPull(Player.Character, Boss, 50.0f);
	SingularitySettle(World);
	TestFalse(TEXT("a Boss is not knocked down"), FEffects::IsKnockedDown(Boss));
	TestEqual(TEXT("**a Boss moved half a metre takes 10% more**"),
			  Player.Hit(Boss, SingularityMelee).DealtToHealth / BossBefore, 1.1f, 0.002f);
	CataclysmTestWorld::RunClock(World, 3.1f);
	TestEqual(TEXT("for 3 seconds"), Player.Hit(Boss, SingularityMelee).DealtToHealth / BossBefore, 1.0f, 0.002f);
	return true;
}

CATACLYSM_SINGULARITY_NODE_TEST(FCataclysmSingularityHitAndKillPullTest,
	"Cataclysm.SingularityTree.AHitPullsTheEnemiesNearItAndAKillPullsThemToWhereItFell")
{
	SINGULARITY_MOVE_TEST_BEGINS();
	// MUTUAL ATTRACTION (Singularity_keystone_spine_001): "When you hit an enemy, every other enemy within 4 metres of it is
	// pulled up to 2 metres toward it, at most once every 2 seconds. When you hit several at once, the pull goes toward the one
	// nearest the centre of the strike. Earlier pulls and pushes do not shorten this pull, and it does not shorten later ones."
	Player.Take({{TEXT("Singularity_keystone_spine_001"), 1, 0}});
	ACataclysmEnemyCharacter* Struck = SingularityCreatureAt(World, 10.0f, 0.0f);
	ACataclysmEnemyCharacter* Near = SingularityCreatureAt(World, 10.0f, 3.9f);
	ACataclysmEnemyCharacter* TooFar = SingularityCreatureAt(World, 10.0f, -4.2f);
	Player.Hit(Struck, SingularityMelee);
	SingularitySettle(World);
	TestEqual(TEXT("**an enemy 3.9 metres away is pulled 2 metres**"), SingularityMetresFrom(Near, 10.0f, 1.9f), 0.0f, 0.02f);
	TestEqual(TEXT("control: one 4.2 metres away is not"), SingularityMetresFrom(TooFar, 10.0f, -4.2f), 0.0f, 0.02f);
	TestEqual(TEXT("control: nor is the one hit"), SingularityMetresFrom(Struck, 10.0f), 0.0f, 0.02f);

	Near->SetActorLocation(SingularityAtMetres(10.0f, 3.9f));
	Player.Hit(Struck, SingularityMelee);
	SingularitySettle(World);
	TestEqual(TEXT("a hit within the 2 seconds pulls nobody"), SingularityMetresFrom(Near, 10.0f, 3.9f), 0.0f, 0.02f);
	FEffects::ApplyKnockbackFrom(Player.Character, Near, SingularityAtMetres(10.0f, 0.0f), 100.0f);
	TestEqual(TEXT("**and the pull did not shorten a later push**"), SingularityMetresFrom(Near, 10.0f, 4.9f), 0.0f, 0.02f);

	// TWO HIT AT ONCE BY ONE AREA: toward the one nearest its middle, whichever was struck first.
	CataclysmTestWorld::RunClock(World, 2.1f);
	Near->SetActorLocation(SingularityAtMetres(10.0f, 60.0f));
	TooFar->SetActorLocation(SingularityAtMetres(10.0f, -60.0f));
	ACataclysmEnemyCharacter* Middle = SingularityCreatureAt(World, 13.0f, 0.0f);
	FCataclysmHitDelivery Delivery;
	Delivery.StruckArea = FCataclysmStruckArea(SingularityAtMetres(13.5f), 500.0f);
	for (AActor* Each : {static_cast<AActor*>(Struck), static_cast<AActor*>(Middle)})
	{
		FEffects::ApplyHit(Player.Character, Each, 100.0f, UCataclysmSkillShapes::TagsFromCell(SingularityArea), Delivery);
	}
	SingularitySettle(World);
	TestEqual(TEXT("**the one nearest the middle stays**"), SingularityMetresFrom(Middle, 13.0f), 0.0f, 0.02f);
	TestEqual(TEXT("**and the other is pulled to it**"), SingularityMetresFrom(Struck, 12.0f), 0.0f, 0.02f);

	// INFALL (Singularity_keystone_b_kB): "When you kill an enemy, every enemy within 4 metres of it is pulled to where it fell."
	Player.Take({{TEXT("Singularity_keystone_b_kB"), 1, 0}});
	Struck->SetActorLocation(SingularityAtMetres(-10.0f, 3.8f));
	Middle->SetActorLocation(SingularityAtMetres(-10.0f, -4.5f));
	ACataclysmEnemyCharacter* Killed = SingularityCreatureAt(World, -10.0f, 0.0f, 0, /*Health=*/1.0f);
	Player.Hit(Killed, SingularityMelee);
	TestTrue(TEXT("set-up: the kill"), FEffects::IsDead(Killed));
	SingularitySettle(World);
	const float FromTheBody = SingularityMetresFrom(Struck, -10.0f);
	TestTrue(FString::Printf(TEXT("**an enemy 3.8 metres away is brought to the body (%.2f metres)**"), FromTheBody),
			 FromTheBody < 1.5f);
	TestEqual(TEXT("control: one 4.5 metres away is not"), SingularityMetresFrom(Middle, -10.0f, -4.5f), 0.0f, 0.02f);
	return true;
}

CATACLYSM_SINGULARITY_NODE_TEST(FCataclysmSingularityBasicAttackPullTest,
	"Cataclysm.SingularityTree.TheBasicAttackPullsEachEnemyItHitsAMetreCloserEveryTwoSeconds")
{
	SINGULARITY_MOVE_TEST_BEGINS();
	// FERVOUR (Singularity_basic_spine_000): "Your basic attack pulls each enemy it hits 1 metre toward you, at most once every
	// 2 seconds for each enemy." The owner, 2026-12-22: "Yes, pull".
	const TCHAR* const Swing = TEXT("Type.Strike, Type.Melee, Slot.Basic");
	const TCHAR* const Shot = TEXT("Type.Spell, Type.Projectile, Type.Ranged, Slot.Basic");
	ACataclysmEnemyCharacter* One = SingularityCreatureAt(World, 10.0f, 0.0f);
	ACataclysmEnemyCharacter* Boss = SingularityCreatureAt(World, 0.0f, 10.0f, /*RarityStep=*/4);
	const auto Back = [&]
	{
		One->SetActorLocation(SingularityAtMetres(10.0f, 0.0f));
		Boss->SetActorLocation(SingularityAtMetres(0.0f, 10.0f));
		SingularityUnstagger(One);
		SingularityUnstagger(Boss);
	};

	Player.Take({});
	Player.HitNamingItsTags(One, Swing);
	SingularitySettle(World);
	TestEqual(TEXT("control: without the node nobody is pulled"), SingularityMetresFrom(One, 10.0f), 0.0f, 0.02f);

	Player.Take({{TEXT("Singularity_basic_spine_000"), 1, 0}});
	Player.HitNamingItsTags(One, SingularityMelee);
	SingularitySettle(World);
	TestEqual(TEXT("control: nor by a hit of a skill"), SingularityMetresFrom(One, 10.0f), 0.0f, 0.02f);

	Player.HitNamingItsTags(One, Swing);
	Player.HitNamingItsTags(Boss, Swing);
	SingularitySettle(World);
	TestEqual(TEXT("**the basic attack pulls the enemy it hits 1 metre**"), SingularityMetresFrom(One, 9.0f), 0.0f, 0.02f);
	TestEqual(TEXT("**and a Boss it hits too**"), SingularityMetresFrom(Boss, 0.0f, 9.0f), 0.0f, 0.02f);
	TestTrue(TEXT("**both are staggered**"), FEffects::IsStaggered(One) && FEffects::IsStaggered(Boss));
	TestEqual(TEXT("**each paid 2 Fervour, and the hit on the Boss 1**"), Player.Fervour(), 5.0f, 0.001f);

	CataclysmTestWorld::RunClock(World, 1.5f);
	Player.HitNamingItsTags(One, Swing);
	SingularitySettle(World);
	TestEqual(TEXT("**a hit 1.6 seconds later pulls nobody**"), SingularityMetresFrom(One, 9.0f), 0.0f, 0.02f);
	ACataclysmEnemyCharacter* Another = SingularityCreatureAt(World, -10.0f, 0.0f);
	Player.HitNamingItsTags(Another, Shot);
	SingularitySettle(World);
	TestEqual(TEXT("**but another enemy has its own 2 seconds, and a shot pulls too**"), SingularityMetresFrom(Another, -9.0f),
			  0.0f, 0.02f);

	// OUTSIDE THE HALVING, both ways: three pulls of a metre inside 5 seconds are 3 metres, and a push after them is whole.
	CataclysmTestWorld::RunClock(World, 0.5f);
	Player.HitNamingItsTags(One, Swing);
	CataclysmTestWorld::RunClock(World, 2.1f);
	Player.HitNamingItsTags(One, Swing);
	SingularitySettle(World);
	TestEqual(TEXT("**earlier pulls do not shorten it**"), SingularityMetresFrom(One, 7.0f), 0.0f, 0.03f);
	FEffects::ApplyKnockbackFrom(Player.Character, One, FVector::ZeroVector, 100.0f);
	TestEqual(TEXT("**and it does not shorten a later push**"), SingularityMetresFrom(One, 8.0f), 0.0f, 0.03f);

	// INVERSION (Singularity_capstone_100, the first choice) turns it round.
	CataclysmTestWorld::RunClock(World, 6.0f);
	Back();
	Player.Take({{TEXT("Singularity_basic_spine_000"), 1, 0}, {TEXT("Singularity_capstone_100"), 1, 1}});
	Player.HitNamingItsTags(One, Swing);
	SingularitySettle(World);
	TestEqual(TEXT("**with Inversion it pushes 1 metre away**"), SingularityMetresFrom(One, 11.0f), 0.0f, 0.02f);

	// HEAVIEST BODY (Singularity_capstone_25, the second choice): toward the strongest enemy within 6 metres of the player.
	CataclysmTestWorld::RunClock(World, 6.0f);
	Another->SetActorLocation(SingularityAtMetres(-30.0f));
	One->SetActorLocation(SingularityAtMetres(4.0f, 0.0f));
	Boss->SetActorLocation(SingularityAtMetres(4.0f, 4.0f));
	Player.Take({{TEXT("Singularity_basic_spine_000"), 1, 0}, {TEXT("Singularity_capstone_25"), 1, 2}});
	Player.HitNamingItsTags(One, Swing);
	Player.HitNamingItsTags(Boss, Swing);
	SingularitySettle(World);
	TestEqual(TEXT("**with Heaviest Body it goes toward the Boss**"), SingularityMetresFrom(One, 4.0f, 1.0f), 0.0f, 0.02f);
	TestEqual(TEXT("**which stays**"), SingularityMetresFrom(Boss, 4.0f, 4.0f), 0.0f, 0.02f);
	return true;
}

CATACLYSM_SINGULARITY_NODE_TEST(FCataclysmSingularityLongHorizonTest,
	"Cataclysm.SingularityTree.AMovedEnemyWalksSlowerAndCannotMoveItselfAndABossKeepsItsMoves")
{
	SINGULARITY_MOVE_TEST_BEGINS();
	// LONG HORIZON (Singularity_keystone_spine_002): "Enemies you move have 40% reduced Movement Speed for 3 seconds, and cannot
	// charge, leap, dash or blink while that lasts. A Boss is slowed but keeps its own moves."
	ACataclysmEnemyCharacter* Moved = SingularityCreatureAt(World, 9.0f, 0.0f);
	ACataclysmEnemyCharacter* Boss = SingularityCreatureAt(World, 0.0f, 9.0f, /*RarityStep=*/4);
	const FVector Elsewhere = SingularityAtMetres(9.0f, 6.0f);
	Player.Take({});
	FEffects::ApplyPull(Player.Character, Moved, 100.0f);
	TestEqual(TEXT("control: without the keystone a moved enemy walks as fast"), Moved->WalkSpeedMultiplierWithSlows(), 1.0f,
			  0.001f);
	TestTrue(TEXT("control: and may move itself"), Moved->MayMoveItselfTo(Elsewhere));

	Player.Take({{TEXT("Singularity_keystone_spine_002"), 1, 0}});
	FEffects::ApplyPull(Player.Character, Moved, 100.0f);
	FEffects::ApplyPull(Player.Character, Boss, 100.0f);
	TestEqual(TEXT("**it walks 40% slower**"), Moved->WalkSpeedMultiplierWithSlows(), 0.6f, 0.001f);
	TestFalse(TEXT("**and may not blink**"), Moved->MayMoveItselfTo(Elsewhere));
	Moved->BeginCharge(Elsewhere, 1000.0f, /*HalfWidthCm=*/50.0f, /*DamagePercent=*/100.0f);
	TestFalse(TEXT("**nor charge**"), Moved->IsCharging());
	TestEqual(TEXT("**a Boss walks 40% slower**"), Boss->WalkSpeedMultiplierWithSlows(), 0.6f, 0.001f);
	TestTrue(TEXT("**and keeps its moves**"), Boss->MayMoveItselfTo(Elsewhere));

	CataclysmTestWorld::RunClock(World, 3.1f);
	TestEqual(TEXT("after 3 seconds it walks as before"), Moved->WalkSpeedMultiplierWithSlows(), 1.0f, 0.001f);
	Moved->BeginCharge(Elsewhere, 1000.0f, /*HalfWidthCm=*/50.0f, /*DamagePercent=*/100.0f);
	TestTrue(TEXT("and charges"), Moved->IsCharging());
	FEffects::ApplyPull(Player.Character, Moved, 100.0f);
	Moved->AdvanceCharge(0.05f);
	TestFalse(TEXT("**a charge already running is ended by a move**"), Moved->IsCharging());
	return true;
}

CATACLYSM_SINGULARITY_NODE_TEST(FCataclysmSingularityDenseMatterTest,
	"Cataclysm.SingularityTree.DenseMatterRefusesEveryMoveAndTakesLessForEachFiveFervour")
{
	SINGULARITY_MOVE_TEST_BEGINS();
	// DENSE MATTER (Singularity_keystone_d_kA): "You cannot be pulled, pushed or knocked down, and you take 1% less damage for
	// every 5 Fervour you hold, up to 25%."
	ACataclysmEnemyCharacter* Enemy = SingularityCreatureAt(World, 9.0f, 0.0f);
	const auto Taken = [&Player](float Fervour)
	{
		Player.SetFervour(Fervour);
		return Player.System->StatForSkill(FName(UCataclysmDamageCalculation::DamageTakenStat), FGameplayTagContainer(), 100.0f);
	};
	Player.Take({{TEXT("Singularity_basic_spine_000"), 1, 0}});
	TestTrue(TEXT("control: without it a pull moves the player"), FEffects::ApplyPull(Enemy, Player.Character, 50.0f));

	Player.Take({{TEXT("Singularity_basic_spine_000"), 1, 0}, {TEXT("Singularity_keystone_d_kA"), 1, 0}});
	const FVector Stood = Player.Character->GetActorLocation();
	TestFalse(TEXT("**a pull does not**"), FEffects::ApplyPull(Enemy, Player.Character, 200.0f));
	TestFalse(TEXT("**nor a push**"), FEffects::ApplyKnockback(Enemy, Player.Character, 200.0f));
	TestFalse(TEXT("**nor a steady pull**"), FEffects::DrawSteadily(Enemy, Player.Character, Enemy->GetActorLocation(), 50.0f));
	TestEqual(TEXT("it stands where it stood"), static_cast<float>(FVector::Dist2D(Stood, Player.Character->GetActorLocation())),
			  0.0f, 0.1f);
	TestFalse(TEXT("**nor is it knocked down**"),
			  FEffects::ApplyKnockdown(Enemy, Player.Character, 1.0f, 0.0f, /*bKnockdownIsDesigned=*/true));
	const float WithNone = Taken(0.0f);
	TestEqual(TEXT("**50 Fervour: 10% less damage taken**"), Taken(50.0f) / WithNone, 0.9f, 0.001f);
	TestEqual(TEXT("**54 Fervour: no more than 50, whole fives only**"), Taken(54.0f) / WithNone, 0.9f, 0.001f);
	return true;
}

CATACLYSM_SINGULARITY_NODE_TEST(FCataclysmSingularityInversionTest,
	"Cataclysm.SingularityTree.InversionPushesWhatItPulledAndHurtsWhatHitsAWallOrAnotherEnemy")
{
	SINGULARITY_MOVE_TEST_BEGINS();
	// INVERSION (Singularity_capstone_100, option 1): "Your pulls push enemies away instead, just as far, except when a skill
	// pulls before it strikes. An enemy you push into a wall or another enemy takes 150% of your weapon damage, at most once a
	// second. It is also stunned for 1 second, unless it is a Boss ... A steady push deals half as much and does not stun."
	Player.Take({{TEXT("Singularity_capstone_100"), 1, 1}});
	const float Weapon = FEffects::WeaponDamageOf(Player.System);
	ACataclysmEnemyCharacter* Free = SingularityCreatureAt(World, 4.0f, 0.0f);
	const float FreeFull = SingularityHealthOf(Free);
	FEffects::ApplyPull(Player.Character, Free, 200.0f);
	SingularitySettle(World);
	TestEqual(TEXT("**a pull of 2 metres pushes it 2 metres away**"), SingularityMetresFrom(Free, 6.0f), 0.0f, 0.02f);
	TestEqual(TEXT("control: against nothing it takes nothing"), SingularityHealthOf(Free), FreeFull);
	TestFalse(TEXT("control: and is not stunned"), FEffects::IsStunned(Free));
	FCataclysmPullRules BeforeAStrike;
	BeforeAStrike.bStaysAPull = true;
	FEffects::ApplyPullFrom(Player.Character, Free, FVector::ZeroVector, 200.0f, BeforeAStrike);
	TestEqual(TEXT("**the pull of a skill that pulls before it strikes stays a pull**"), SingularityMetresFrom(Free, 5.0f), 0.0f,
			  0.02f);

	// A WALL AND ANOTHER ENEMY, each half a metre behind the one pushed.
	const float Body = Free->GetSimpleCollisionRadius() / 100.0f;
	ACataclysmEnemyCharacter* Walled = SingularityCreatureAt(World, 4.0f, 15.0f);
	SingularityWallFrom(World, 4.0f + Body + 0.5f, 15.0f);
	ACataclysmEnemyCharacter* Front = SingularityCreatureAt(World, 4.0f, -15.0f);
	ACataclysmEnemyCharacter* Behind = SingularityCreatureAt(World, 4.0f + 2.0f * Body + 0.5f, -15.0f);
	const float WalledFull = SingularityHealthOf(Walled);
	const float FrontFull = SingularityHealthOf(Front);
	const float BehindFull = SingularityHealthOf(Behind);
	FEffects::ApplyPullFrom(Player.Character, Walled, SingularityAtMetres(0.0f, 15.0f), 200.0f);
	FEffects::ApplyPullFrom(Player.Character, Front, SingularityAtMetres(0.0f, -15.0f), 200.0f);
	SingularitySettle(World);
	TestEqual(TEXT("**pushed into a wall it takes 150%**"), (WalledFull - SingularityHealthOf(Walled)) / Weapon, 1.5f, 0.01f);
	TestTrue(TEXT("**and is stunned**"), FEffects::IsStunned(Walled));
	TestEqual(TEXT("**pushed into another enemy it takes 150%**"), (FrontFull - SingularityHealthOf(Front)) / Weapon, 1.5f,
			  0.01f);
	TestEqual(TEXT("control: the enemy it was pushed into takes nothing"), SingularityHealthOf(Behind), BehindFull);
	const float WalledOnce = SingularityHealthOf(Walled);
	FEffects::ApplyPullFrom(Player.Character, Walled, SingularityAtMetres(0.0f, 15.0f), 200.0f);
	SingularitySettle(World);
	TestEqual(TEXT("not twice in one second"), SingularityHealthOf(Walled), WalledOnce);

	// A STEADY PUSH: half, and no stun. Its two steps pay once.
	ACataclysmEnemyCharacter* Drawn = SingularityCreatureAt(World, -4.0f, 15.0f);
	const float DrawnFull = SingularityHealthOf(Drawn);
	FEffects::NoteSteadyMove(Player.Character, Drawn, /*bPush=*/true, /*bAgainstAWallOrAnEnemy=*/true);
	FEffects::NoteSteadyMove(Player.Character, Drawn, /*bPush=*/true, /*bAgainstAWallOrAnEnemy=*/true);
	SingularitySettle(World);
	TestEqual(TEXT("**a steady push deals 75%**"), (DrawnFull - SingularityHealthOf(Drawn)) / Weapon, 0.75f, 0.01f);
	TestFalse(TEXT("**and does not stun**"), FEffects::IsStunned(Drawn));

	// THE SKILLS THEMSELVES. Collapse's cells pull before they strike and still pull; a strike that states a distance drags
	// after its blow and pushes.
	ACataclysmEnemyCharacter* ByCollapse = SingularityCreatureAt(World, -5.0f, 0.0f);
	UCataclysmStrikeSkill* Collapse =
		SingularityStrike(Player, TEXT("Radius=6; Angle=360; ForcedMovement=Pull, Knockdown; ForcedMovementDuration=2"));
	UCataclysmStrikeSkill* Lash =
		SingularityStrike(Player, TEXT("Radius=6; Angle=360; ForcedMovement=Pull; ForcedMovementDistance=2"));
	if (!TestNotNull(TEXT("set-up: the first strike"), Collapse) || !TestNotNull(TEXT("set-up: the second"), Lash))
	{
		return false;
	}
	Collapse->SwingOnce();
	TestTrue(TEXT("**Collapse still brings its enemies to your feet**"), SingularityMetresFrom(ByCollapse, 0.0f) < 1.5f);
	CataclysmTestWorld::RunClock(World, 5.1f);
	ByCollapse->SetActorLocation(SingularityAtMetres(-3.0f));
	Lash->SwingOnce();
	TestEqual(TEXT("**a strike that drags 2 metres after its blow pushes them 2 metres**"),
			  SingularityMetresFrom(ByCollapse, -5.0f), 0.0f, 0.02f);
	return true;
}

CATACLYSM_SINGULARITY_NODE_TEST(FCataclysmSingularityHeaviestBodyTest,
	"Cataclysm.SingularityTree.HeaviestBodyPullsToTheStrongestAndACollapseStrikesThere")
{
	SINGULARITY_MOVE_TEST_BEGINS();
	// HEAVIEST BODY (Singularity_capstone_25, option 2): "Your pulls go toward the strongest enemy within 6 metres of their centre
	// instead, and an area skill that pulls before it strikes then strikes there. That enemy counts as pulled but stays where it
	// is; when a pull catches only that enemy, it moves as usual."
	ACataclysmEnemyCharacter* Elite = SingularityCreatureAt(World, 0.0f, 5.0f, /*RarityStep=*/1);
	ACataclysmEnemyCharacter* East = SingularityCreatureAt(World, 5.0f, 0.0f);
	ACataclysmEnemyCharacter* Beyond = SingularityCreatureAt(World, 0.0f, 12.0f);
	UCataclysmStrikeSkill* Collapse =
		SingularityStrike(Player, TEXT("Radius=10; Angle=360; ForcedMovement=Pull, Knockdown; ForcedMovementDuration=2"));
	if (!TestNotNull(TEXT("set-up: the strike"), Collapse))
	{
		return false;
	}
	const auto PutBack = [&]
	{
		CataclysmTestWorld::RunClock(World, 5.2f);
		Elite->SetActorLocation(SingularityAtMetres(0.0f, 5.0f));
		East->SetActorLocation(SingularityAtMetres(5.0f, 0.0f));
		Beyond->SetActorLocation(SingularityAtMetres(0.0f, 12.0f));
	};
	Player.Take({});
	const float BeyondFull = SingularityHealthOf(Beyond);
	Collapse->SwingOnce();
	TestTrue(TEXT("control: without the choice both come to your feet"),
			 SingularityMetresFrom(Elite, 0.0f) < 1.5f && SingularityMetresFrom(East, 0.0f) < 2.0f);
	TestEqual(TEXT("control: and one 12 metres away is not struck"), SingularityHealthOf(Beyond), BeyondFull);

	PutBack();
	Player.Take({{TEXT("Singularity_basic_spine_000"), 1, 0}, {TEXT("Singularity_capstone_25"), 1, 2}});
	const float EliteFull = SingularityHealthOf(Elite);
	Collapse->SwingOnce();
	TestEqual(TEXT("**the strongest stays where it is**"), SingularityMetresFrom(Elite, 0.0f, 5.0f), 0.0f, 0.02f);
	TestTrue(TEXT("**the other is brought to it**"), SingularityMetresFrom(East, 0.0f, 5.0f) < 1.5f);
	TestTrue(TEXT("**and the strike is made round it: one 12 metres from you is struck**"),
			 SingularityHealthOf(Beyond) < BeyondFull);
	TestTrue(TEXT("and so is the strongest"), SingularityHealthOf(Elite) < EliteFull);
	TestTrue(TEXT("**which counts as pulled and is staggered**"), FEffects::IsStaggered(Elite));
	// THE THIRD IS KNOCKED DOWN BY THE STRIKE, which is a move too, and each enemy pays once in the second.
	TestEqual(TEXT("**three enemies moved, the strongest among them: 6 Fervour**"), Player.Fervour(), 6.0f, 0.01f);

	// ALONE IN A PULL IT MOVES AS USUAL.
	PutBack();
	FEffects::ApplyPull(Player.Character, Elite, 200.0f);
	TestEqual(TEXT("**a pull that catches only the strongest moves it**"), SingularityMetresFrom(Elite, 0.0f, 3.0f), 0.0f, 0.02f);

	// AND A PULL OF ANOTHER ALONE GOES TO THE STRONGEST NEAR THE PULL'S CENTRE.
	PutBack();
	const float Before = SingularityMetresFrom(East, 0.0f, 5.0f);
	FEffects::ApplyPull(Player.Character, East, 200.0f);
	TestEqual(TEXT("**2 metres nearer to it**"), Before - SingularityMetresFrom(East, 0.0f, 5.0f), 2.0f, 0.02f);
	return true;
}

#undef SINGULARITY_MOVE_TEST_BEGINS

#endif // WITH_AUTOMATION_TESTS
