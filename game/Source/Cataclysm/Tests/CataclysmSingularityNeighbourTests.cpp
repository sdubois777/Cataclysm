// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmNeighbours.h"
#include "Tests/CataclysmSingularityTestPlayer.h"

/**
 * The Singularity's tree, stage 2 (2026-12-22): the nodes that ask who else stands near the enemy struck, and the one that
 * asks where in the struck area it stands. On the tables' own rows, as `CataclysmSingularityNodeTests.cpp` has them.
 */

CATACLYSM_SINGULARITY_NODE_TEST(FCataclysmSingularityNeighbourRowsTest,
	"Cataclysm.SingularityTree.TheEnemiesNearTheOneYouHitRaiseTheHit")
{
	using namespace CataclysmSingularityNodeTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const FSingularityPlayer Player(World);
	if (!Player.IsReady(*this))
	{
		return false;
	}
	ACataclysmEnemyCharacter* Struck = SingularityCreatureAt(World, 5.0f, 0.0f);
	TArray<ACataclysmEnemyCharacter*> Others;
	for (int32 Index = 0; Index < 5; ++Index)
	{
		Others.Add(SingularityCreatureAt(World, 5.0f, 50.0f + 10.0f * Index));
	}
	/** Stand the first `Count` of the others `Metres` from the struck one, and the rest far away from everybody. */
	const auto StandNear = [&Others](int32 Count, float Metres)
	{
		for (int32 Index = 0; Index < Others.Num(); ++Index)
		{
			const float Angle = 2.0f * PI * static_cast<float>(Index) / static_cast<float>(Others.Num());
			Others[Index]->SetActorLocation(
				Index < Count
					? FVector(500.0f + FMath::Cos(Angle) * Metres * 100.0f, FMath::Sin(Angle) * Metres * 100.0f, 0.0f)
					: FVector(500.0f, 5000.0f + 1000.0f * Index, 0.0f));
		}
	};
	const auto TakeForDamage = [&Player](const TArray<FSingularityPick>& Picks)
	{
		Player.Take(Picks);
		Player.KeepOnlyConditionalRowsOf({FName(TEXT("attack_damage")), FName(TEXT("spell_damage"))}, /*Base=*/100.0f);
	};
	const auto Dealt = [&Player, Struck] { return Player.Hit(Struck, SingularityMelee).DealtToHealth; };

	// SHOULDER TO SHOULDER (Singularity_basic_a_stem0): "+2% increased damage per point against an enemy that has another
	// enemy within 2 metres of it."
	TakeForDamage({{TEXT("Singularity_basic_a_stem0"), 8, 0}});
	StandNear(1, 2.1f);
	const float Lone = Dealt();
	TestTrue(TEXT("set-up: the hit lands"), Lone > 0.0f);
	StandNear(1, 1.9f);
	TestEqual(TEXT("**Shoulder to Shoulder at 8 points: 16% more with one enemy at 1.9 metres**"), Dealt() / Lone, 1.16f,
			  0.002f);
	StandNear(3, 1.9f);
	TestEqual(TEXT("and no more with three"), Dealt() / Lone, 1.16f, 0.002f);
	Others[0]->SetHealth(1.0f);
	Player.Hit(Others[0], SingularityMelee);
	StandNear(1, 1.9f);
	TestTrue(TEXT("set-up: the first of the others is dead"), UCataclysmSkillEffects::IsDead(Others[0]));
	TestEqual(TEXT("control: a dead enemy near it does not count"), Dealt() / Lone, 1.0f, 0.002f);
	Others.RemoveAt(0);

	// PACKED TIGHT (Singularity_basic_a_a0): "+1% increased damage per point for each other enemy within 2 metres of the enemy
	// you hit, up to 4."
	Others.Add(SingularityCreatureAt(World, 5.0f, 90.0f));
	TakeForDamage({{TEXT("Singularity_basic_a_a0"), 12, 0}});
	StandNear(0, 1.9f);
	const float WithNone = Dealt();
	StandNear(3, 1.9f);
	TestEqual(TEXT("**Packed Tight at 12 points: 36% more with three enemies near**"), Dealt() / WithNone, 1.36f, 0.002f);
	StandNear(5, 1.9f);
	TestEqual(TEXT("**48% more with five, which count as four**"), Dealt() / WithNone, 1.48f, 0.002f);

	// CUT OFF (Singularity_basic_c_stem0): "+2% increased damage per point against an enemy with no other enemy within 4
	// metres of it."
	TakeForDamage({{TEXT("Singularity_basic_c_stem0"), 6, 0}});
	StandNear(1, 3.9f);
	const float NotAlone = Dealt();
	StandNear(1, 4.1f);
	TestEqual(TEXT("**Cut Off at 6 points: 12% more when the nearest other enemy is 4.1 metres away**"), Dealt() / NotAlone,
			  1.12f, 0.002f);

	// NO ROOM TO DODGE (Singularity_basic_a_a1): "+1.5% Critical Strike Chance per point against an enemy that has two or more
	// other enemies within 2 metres of it."
	Player.Take({{TEXT("Singularity_basic_a_a1"), 10, 0}});
	Player.KeepOnlyConditionalRowsOf({FName(TEXT("crit_chance"))});
	const auto Crits = [&Player, Struck](float Roll)
	{
		const CataclysmTestWorld::FScopedCritRoll Pinned(Roll);
		return Player.Hit(Struck, SingularityMelee).bWasCritical;
	};
	StandNear(2, 1.9f);
	TestTrue(TEXT("**No Room to Dodge at 10 points: critical on a roll of 14.5 with two enemies near**"), Crits(14.5f));
	TestFalse(TEXT("control: and not on one of 15.5"), Crits(15.5f));
	StandNear(1, 1.9f);
	TestFalse(TEXT("control: nor with one enemy near"), Crits(14.5f));

	// BONE ON BONE (Singularity_basic_a_a2): "+1% Critical Strike Multiplier per point for each other enemy within 2 metres of
	// the enemy you hit, up to 4", and NOTHING TO HOLD (Singularity_basic_c_b0): "+4% Critical Strike Multiplier per point
	// against an enemy with no other enemy within 4 metres of it." READ AS THE HIT READS IT, with the enemy as the target.
	const auto Multiplier = [&Player, Struck]
	{
		return Player.System->StatForSkill(FName(TEXT("crit_multiplier")), FGameplayTagContainer(), 0.0f,
										   /*SkillHealthCostPercent=*/-1.0f, FCataclysmBlowContext(),
										   /*MetresMovedBeforeBlow=*/-1.0f, /*TargetDistanceMetres=*/-1.0f,
										   /*bTargetIsStaggered=*/false, /*Target=*/Struck);
	};
	Player.Take({{TEXT("Singularity_basic_a_a2"), 8, 0}});
	StandNear(0, 1.9f);
	const float Plain = Multiplier();
	StandNear(3, 1.9f);
	TestEqual(TEXT("**Bone on Bone at 8 points: 24% more with three enemies near**"), Multiplier() - Plain, 24.0f, 0.01f);
	StandNear(5, 1.9f);
	TestEqual(TEXT("**32% more with five**"), Multiplier() - Plain, 32.0f, 0.01f);
	Player.Take({{TEXT("Singularity_basic_c_b0"), 8, 0}});
	StandNear(1, 3.9f);
	const float Beside = Multiplier();
	StandNear(1, 4.1f);
	TestEqual(TEXT("**Nothing to Hold at 8 points: 32% more against an enemy on its own**"), Multiplier() - Beside, 32.0f,
			  0.01f);
	return true;
}

CATACLYSM_SINGULARITY_NODE_TEST(FCataclysmSingularityCrowdOfOneTest,
	"Cataclysm.SingularityTree.ACrowdOfOneCountsABossAndALoneEnemyAsFourNeighbours")
{
	using namespace CataclysmSingularityNodeTest;
	// A CROWD OF ONE (Singularity_keystone_c_kB): "A Boss, and any enemy with no other enemy within 4 metres of it, counts as
	// having at least 4 other enemies within 2 metres of it. Lens, Binary, Pressed Too Close, Cut Off and Nothing to Hold
	// count real enemies only."
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const FSingularityPlayer Player(World);
	if (!Player.IsReady(*this))
	{
		return false;
	}
	ACataclysmEnemyCharacter* Lone = SingularityCreatureAt(World, 5.0f, 0.0f);
	ACataclysmEnemyCharacter* Boss =
		SingularityCreatureAt(World, 0.0f, 20.0f, ACataclysmEnemyCharacter::FirstBossRarityStep);
	SingularityCreatureAt(World, 1.5f, 20.0f);
	SingularityCreatureAt(World, 5.0f, 40.0f);
	ACataclysmEnemyCharacter* Paired = SingularityCreatureAt(World, 5.0f, 43.0f);
	const auto CountOf = [&Player](const AActor* Enemy) { return UCataclysmNeighbours::Count(Player.System, Enemy); };

	Player.Take({});
	TestEqual(TEXT("control: a lone enemy has no neighbour"), CountOf(Lone), 0);
	TestEqual(TEXT("control: the Boss has its one"), CountOf(Boss), 1);

	Player.Take({{TEXT("Singularity_keystone_c_kB"), 1, 0}});
	TestEqual(TEXT("**with A Crowd of One a lone enemy counts as having four**"), CountOf(Lone), 4);
	TestEqual(TEXT("**and so does a Boss with one other enemy beside it**"), CountOf(Boss), 4);
	TestEqual(TEXT("control: an enemy with another 3 metres away counts none"), CountOf(Paired), 0);
	TestEqual(TEXT("the real count of the lone enemy stays none"),
			  UCataclysmNeighbours::RealCount(Player.Character, Lone), 0);
	for (int32 Index = 0; Index < 5; ++Index)
	{
		SingularityCreatureAt(World, -1.0f + 0.4f * Index, 21.0f);
	}
	TestEqual(TEXT("**a Boss with six others beside it counts six: at least four, not at most**"), CountOf(Boss), 6);

	// THE NODES THAT TAKE THE RAISED COUNT, AND THE ONE THAT DOES NOT.
	const auto DealtWith = [&Player, Lone](const TArray<FSingularityPick>& Picks)
	{
		Player.Take(Picks);
		Player.KeepOnlyConditionalRowsOf({FName(TEXT("attack_damage")), FName(TEXT("spell_damage"))}, /*Base=*/100.0f,
										 /*KeptWhole=*/{FName(TEXT("lone_enemy_counts_as_a_crowd"))});
		return Player.Hit(Lone, SingularityMelee).DealtToHealth;
	};
	const float Plain = DealtWith({});
	TestTrue(TEXT("set-up: the hit lands"), Plain > 0.0f);
	TestEqual(TEXT("**Packed Tight at 12 points with A Crowd of One: 48% more against a lone enemy**"),
			  DealtWith({{TEXT("Singularity_keystone_c_kB"), 1, 0}, {TEXT("Singularity_basic_a_a0"), 12, 0}}) / Plain, 1.48f,
			  0.002f);
	TestEqual(TEXT("**and Cut Off still counts it as alone**"),
			  DealtWith({{TEXT("Singularity_keystone_c_kB"), 1, 0}, {TEXT("Singularity_basic_c_stem0"), 6, 0}}) / Plain, 1.12f,
			  0.002f);
	return true;
}

CATACLYSM_SINGULARITY_NODE_TEST(FCataclysmSingularityInnerHalfTest,
	"Cataclysm.SingularityTree.TowardTheMiddlePaysInTheInnerHalfOfTheStruckArea")
{
	using namespace CataclysmSingularityNodeTest;
	// TOWARD THE MIDDLE (Singularity_basic_b_a0): "+3% increased damage per point to enemies in the inner half of an area you
	// strike." The middle of a sweep is the player; the middle of a placed area is where it lands.
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const FSingularityPlayer Player(World);
	if (!Player.IsReady(*this))
	{
		return false;
	}
	Player.Take({{TEXT("Singularity_basic_b_a0"), 8, 0}});
	Player.KeepOnlyConditionalRowsOf({FName(TEXT("attack_damage")), FName(TEXT("spell_damage"))}, /*Base=*/100.0f);

	const FGameplayAbilitySpecHandle Handle = Player.System->GiveAbilityInSlot(
		UCataclysmStrikeSkill::StaticClass(), ECataclysmAbilitySlot::Heavy, /*Level=*/100, Player.Character);
	FGameplayAbilitySpec* Spec = Handle.IsValid() ? Player.System->FindAbilitySpecFromHandle(Handle) : nullptr;
	UCataclysmStrikeSkill* Swing = Spec ? Cast<UCataclysmStrikeSkill>(Spec->GetPrimaryInstance()) : nullptr;
	if (!TestNotNull(TEXT("set-up: a swing"), Swing))
	{
		return false;
	}
	Swing->SkillName = TEXT("Test Swing");
	Swing->Params = UCataclysmSkillShapes::ParseParams(TEXT("Radius=6; Angle=360"));
	Swing->SkillTags = UCataclysmSkillShapes::TagsFromCell(TEXT("Type.Melee, Type.Strike"));
	Swing->DamagePercentOverride = 100.0f;

	ACataclysmEnemyCharacter* Inside = SingularityCreatureAt(World, 2.9f, 0.0f);
	ACataclysmEnemyCharacter* Outside = SingularityCreatureAt(World, 0.0f, 3.1f);
	const float InsideFull = SingularityHealthOf(Inside);
	const float OutsideFull = SingularityHealthOf(Outside);
	Swing->SwingOnce();
	const float InsideTook = InsideFull - SingularityHealthOf(Inside);
	const float OutsideTook = OutsideFull - SingularityHealthOf(Outside);
	TestTrue(TEXT("set-up: the swing of 6 metres strikes both"), InsideTook > 0.0f && OutsideTook > 0.0f);
	TestEqual(TEXT("**at 8 points the enemy at 2.9 metres takes 24% more than the one at 3.1**"), InsideTook / OutsideTook,
			  1.24f, 0.002f);

	// A BLOW THAT STRIKES NO AREA PAYS NOTHING, wherever its target stands.
	TestEqual(TEXT("control: a single blow on the nearer enemy deals no more than one on the other"),
			  Player.Hit(Inside, SingularityMelee).DealtToHealth / Player.Hit(Outside, SingularityMelee).DealtToHealth, 1.0f,
			  0.002f);

	// AND A PLACED AREA IS MEASURED FROM ITS OWN MIDDLE, by the delivery every placed strike and every shot's burst builds.
	const auto DealtIn = [&Player](AActor* Enemy, const FCataclysmStruckArea& Area)
	{
		FCataclysmHitDelivery Delivery;
		Delivery.StruckArea = Area;
		FCataclysmDamageResult Found;
		UCataclysmSkillEffects::ApplyHit(Player.Character, Enemy, 100.0f,
										 UCataclysmSkillShapes::TagsFromCell(SingularityMelee), Delivery, &Found);
		return Found.DealtToHealth;
	};
	const FVector FarSide(0.0f, 500.0f, 0.0f);
	TestEqual(TEXT("**round a point 5 metres away the other enemy is the one in the inner half**"),
			  DealtIn(Outside, FCataclysmStruckArea(FarSide, 400.0f)) / DealtIn(Inside, FCataclysmStruckArea(FarSide, 400.0f)),
			  1.24f, 0.002f);
	TestEqual(TEXT("**and of two middles the nearer counts, as at both ends of a blink**"),
			  DealtIn(Inside, FCataclysmStruckArea(FarSide, FVector(290.0f, 0.0f, 0.0f), 400.0f))
				  / DealtIn(Inside, FCataclysmStruckArea(FarSide, 400.0f)),
			  1.24f, 0.002f);
	return true;
}

#endif // WITH_AUTOMATION_TESTS
