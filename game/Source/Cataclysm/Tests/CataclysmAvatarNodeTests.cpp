// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "Tests/CataclysmAvatarStatCases.h"

/**
 * The small nodes of the Avatar of Madness (2026-12-22), on the tables' own rows: each stat and each condition this tree is the
 * first to use, at a node's most points. A node whose pair of stat and condition another tree used before is covered by the
 * row checks in Python and by that tree's own tests.
 */

CATACLYSM_AVATAR_TEST(FCataclysmAvatarStatsTest,
	"Cataclysm.AvatarTree.EachStatOfItsOwnDoesWhatItsNodeSays")
{
	using namespace CataclysmAvatarStatTest;
	TArray<const TCHAR*> Stats = UCataclysmMadness::Stats();
	Stats.Append(UCataclysmMadnessSpread::Stats());
	Stats.Append(UCataclysmMadnessFear::Stats());
	TestEqual(TEXT("every stat has a case"), StatCases().Num(), Stats.Num());
	for (const TCHAR* Stat : Stats)
	{
		ProbeStat(*this, Stat);
	}
	return true;
}

CATACLYSM_AVATAR_TEST(FCataclysmAvatarDamageRowsTest,
	"Cataclysm.AvatarTree.EachDamageRowAnswersItsOwnEnemiesOnly")
{
	using namespace CataclysmAvatarTest;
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
	World->TimeSeconds += 10.0f;
	const CataclysmTestWorld::FScopedCritRoll NeverCritical(100.0f);
	const CataclysmTestWorld::FScopedEvasionRoll NeverEvaded(100.0f);
	// NO HIT MADDENS BY CHANCE. The node held for the first hits is Loud Thoughts, 1% chance to madden: about once in a hundred
	// runs the first of them drove the enemy mad, and the control below read 1.12 (2026-12-30).
	const CataclysmTestWorld::FScopedAilmentRoll NeverByChance(100.0f);
	const TCHAR* const Projectile = TEXT("Type.Melee, Type.Projectile");

	ACataclysmEnemyCharacter* Enemy = StrikerAt(World, 5.0f, 0.0f);
	ACataclysmEnemyCharacter* Other = StrikerAt(World, 5.0f, 2.0f);
	ACataclysmEnemyCharacter* Boss = StrikerAt(World, 0.0f, 8.0f, ACataclysmEnemyCharacter::FirstBossRarityStep);
	/** Hold one node, so that only its rows under a condition or a scale raise an attack's damage. */
	const auto TakeForDamage = [&Player](const TCHAR* Node, int32 Points)
	{
		Player.Take({{Node, Points, 0}});
		Player.KeepOnlyConditionalRowsOf({FName(TEXT("attack_damage"))}, /*Base=*/100.0f);
	};
	/** An attack's damage over that of the same attack with nothing taken. */
	const auto Share = [&](ACataclysmEnemyCharacter* Whom, const TCHAR* Tags = nullptr)
	{
		return Player.Hit(Whom, Tags ? Tags : SingularityMelee).DealtToHealth;
	};
	TakeForDamage(TEXT("AvatarofMadness_basic_spine_003"), 1);
	{
		const CataclysmTestWorld::FScopedAilmentRoll Certain(0.0f);
		ACataclysmEnemyCharacter* Struck = StrikerAt(World, 5.0f, -8.0f);
		Share(Struck);
		TestTrue(TEXT("CONTROL: with the lowest roll this very hit maddens"), UCataclysmMadness::IsMadOrFrightened(Struck));
		Struck->Destroy();
	}
	const float Plain = Share(Enemy);
	TestFalse(TEXT("set-up: the first hit left it as it was"), UCataclysmMadness::IsMadOrFrightened(Enemy));
	const float PlainOfBoss = Share(Boss);
	if (!TestTrue(TEXT("set-up: both hits land"), Plain > 0.0f && PlainOfBoss > 0.0f))
	{
		return false;
	}

	// UNEASE: "another +1% per point against mad and frightened enemies." BACKS TURNED: "+3% ... against frightened enemies."
	TakeForDamage(TEXT("AvatarofMadness_basic_spine_001"), 12);
	TestEqual(TEXT("control, Unease: an enemy that is neither"), Share(Enemy) / Plain, 1.0f, 0.002f);
	Madden(Player, Enemy);
	TestEqual(TEXT("**Unease at 12 points: 12% against a mad enemy**"), Share(Enemy) / Plain, 1.12f, 0.002f);
	TakeForDamage(TEXT("AvatarofMadness_basic_c_stem0"), 6);
	TestEqual(TEXT("control, Backs Turned: a mad enemy is not frightened"), Share(Enemy) / Plain, 1.0f, 0.002f);
	Calm(Enemy);
	Frighten(Player, Enemy);
	TestEqual(TEXT("**Backs Turned at 6 points: 18% against a frightened enemy**"), Share(Enemy) / Plain, 1.18f, 0.002f);
	TakeForDamage(TEXT("AvatarofMadness_basic_spine_001"), 12);
	TestEqual(TEXT("**Unease: 12% against a frightened one**"), Share(Enemy) / Plain, 1.12f, 0.002f);

	// BLIND SIDE: "for projectile skills against mad and frightened enemies."
	TakeForDamage(TEXT("AvatarofMadness_basic_b_c1"), 6);
	TestEqual(TEXT("control, Blind Side: an attack without a projectile"), Share(Enemy) / Plain, 1.0f, 0.002f);
	TestEqual(TEXT("**Blind Side at 6 points: 24% for a projectile**"), Share(Enemy, Projectile) / Plain, 1.24f, 0.002f);
	Calm(Enemy);
	TestEqual(TEXT("control: not against an enemy that is neither"), Share(Enemy, Projectile) / Plain, 1.0f, 0.002f);

	// NOT QUITE BACK: "against an enemy whose madness or fear ended in the last 4 seconds." `Calm` ended a fear just now.
	TakeForDamage(TEXT("AvatarofMadness_basic_c_c0"), 8);
	World->TimeSeconds += 3.9f;
	TestEqual(TEXT("**Not Quite Back at 8 points: 16% 3.9 seconds after a fear ended**"), Share(Enemy) / Plain, 1.16f, 0.002f);
	World->TimeSeconds += 0.2f;
	TestEqual(TEXT("control: and nothing at 4.1 seconds"), Share(Enemy) / Plain, 1.0f, 0.002f);

	// KNIFE IN THE BACK: "against an enemy that took a blow between enemies in the last 3 seconds."
	TakeForDamage(TEXT("AvatarofMadness_basic_a_stem1"), 6);
	Strikes(Other, Enemy);
	TestEqual(TEXT("control, Knife in the Back: a blow while neither is mad"), Share(Enemy) / Plain, 1.0f, 0.002f);
	Madden(Player, Other);
	Strikes(Other, Enemy);
	World->TimeSeconds += 2.9f;
	TestEqual(TEXT("**Knife in the Back at 6 points: 18% 2.9 seconds after such a blow**"), Share(Enemy) / Plain, 1.18f, 0.002f);
	World->TimeSeconds += 0.2f;
	TestEqual(TEXT("control: and nothing at 3.1 seconds"), Share(Enemy) / Plain, 1.0f, 0.002f);

	// ALL TALKING AT ONCE: "for each mad enemy within 10 metres of you, up to 4." `Other` is mad already.
	TakeForDamage(TEXT("AvatarofMadness_basic_b_b1"), 8);
	TestEqual(TEXT("**All Talking at Once at 8 points: 8% for one mad enemy**"), Share(Enemy) / Plain, 1.08f, 0.002f);
	Madden(Player, SingularityCreatureAt(World, 11.0f, 0.0f));
	TestEqual(TEXT("control: one 11 metres away does not count"), Share(Enemy) / Plain, 1.08f, 0.002f);
	for (int32 More = 0; More < 4; ++More)
	{
		Madden(Player, SingularityCreatureAt(World, -5.0f, static_cast<float>(More) * 2.0f));
	}
	TestEqual(TEXT("**and 32% for five, which count as four**"), Share(Enemy) / Plain, 1.32f, 0.002f);

	// ANOTHER ONE: "for 4 seconds after you madden or frighten an enemy."
	TakeForDamage(TEXT("AvatarofMadness_basic_b_a2"), 8);
	World->TimeSeconds += 3.9f;
	TestEqual(TEXT("**Another One at 8 points: 16% 3.9 seconds after the last madness**"), Share(Enemy) / Plain, 1.16f, 0.002f);
	World->TimeSeconds += 0.2f;
	TestEqual(TEXT("control: and nothing at 4.1 seconds"), Share(Enemy) / Plain, 1.0f, 0.002f);

	// HAIRLINE: "against a Boss for each stack it has."
	Player.Take({{TEXT("AvatarofMadness_basic_c_b0"), 8, 0}, {TEXT("AvatarofMadness_keystone_spine_001"), 1, 0}});
	Madden(Player, Boss);
	World->TimeSeconds += 1.1f;
	Madden(Player, Boss);
	TestEqual(TEXT("set-up: the Boss holds two stacks"), UCataclysmMadness::ReadingOf(Boss).Stacks, 2);
	Player.KeepOnlyConditionalRowsOf({FName(TEXT("attack_damage"))}, /*Base=*/100.0f);
	TestEqual(TEXT("**Hairline at 8 points: 16% against a Boss with two stacks**"), Share(Boss) / PlainOfBoss, 1.16f, 0.002f);
	TestEqual(TEXT("control: nothing against another enemy"), Share(Enemy) / Plain, 1.0f, 0.002f);
	return true;
}

CATACLYSM_AVATAR_TEST(FCataclysmAvatarCriticalRowsTest,
	"Cataclysm.AvatarTree.CriticalStrikesArmourAndTheChanceToMaddenAnswerTheEnemyStruck")
{
	using namespace CataclysmAvatarTest;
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
	World->TimeSeconds += 10.0f;
	const CataclysmTestWorld::FScopedEvasionRoll NeverEvaded(100.0f);
	ACataclysmEnemyCharacter* Enemy = StrikerAt(World, 5.0f, 0.0f);
	ACataclysmEnemyCharacter* Other = StrikerAt(World, 5.0f, 2.0f);
	const auto Crits = [&](float Roll)
	{
		const CataclysmTestWorld::FScopedCritRoll Pinned(Roll);
		return Player.Hit(Enemy, SingularityMelee).bWasCritical;
	};

	// WEAK MOMENT: "another +1% per point against mad and frightened enemies." ALREADY BLEEDING: "+1.5% ... against an enemy
	// that took a blow between enemies in the last 3 seconds."
	Player.Take({{TEXT("AvatarofMadness_basic_spine_007"), 8, 0}});
	Player.KeepOnlyConditionalRowsOf({FName(TEXT("crit_chance"))});
	TestFalse(TEXT("control, Weak Moment: an enemy that is neither, on a roll of 7.5"), Crits(7.5f));
	Madden(Player, Enemy);
	TestTrue(TEXT("**Weak Moment at 8 points: a mad enemy is struck critically on a roll of 7.5**"), Crits(7.5f));
	TestFalse(TEXT("control: and not on one of 8.5"), Crits(8.5f));
	Player.Take({{TEXT("AvatarofMadness_basic_a_a1"), 10, 0}});
	Player.KeepOnlyConditionalRowsOf({FName(TEXT("crit_chance"))});
	TestFalse(TEXT("control, Already Bleeding: before a blow between enemies, on a roll of 14.5"), Crits(14.5f));
	Strikes(Other, Enemy);
	TestTrue(TEXT("**Already Bleeding at 10 points: after one, on a roll of 14.5**"), Crits(14.5f));
	TestFalse(TEXT("control: and not on one of 15.5"), Crits(15.5f));
	Calm(Enemy);

	// RUN DOWN: "+4% Critical Strike Multiplier per point against frightened enemies." FINISH THE QUARREL: "+3%" after such a blow.
	const auto Critical = [&]
	{
		const CataclysmTestWorld::FScopedCritRoll Always(0.0f);
		return Player.Hit(Enemy, SingularityMelee).DealtToHealth;
	};
	const auto Uncritical = [&]
	{
		const CataclysmTestWorld::FScopedCritRoll Never(100.0f);
		return Player.Hit(Enemy, SingularityMelee).DealtToHealth;
	};
	World->TimeSeconds += 10.0f;
	Player.Take({{TEXT("AvatarofMadness_basic_c_stem2"), 6, 0}});
	const float Before = Critical() / Uncritical();
	Frighten(Player, Enemy);
	TestEqual(TEXT("**Run Down at 6 points: 24% of critical strike multiplier against a frightened enemy**"),
			  Critical() / Uncritical() - Before, 0.24f, 0.005f);
	Calm(Enemy);
	Player.Take({{TEXT("AvatarofMadness_basic_a_a2"), 8, 0}});
	TestEqual(TEXT("control, Finish the Quarrel: before a blow between enemies"), Critical() / Uncritical() - Before, 0.0f,
			  0.005f);
	Madden(Player, Enemy);
	Strikes(Other, Enemy);
	TestEqual(TEXT("**Finish the Quarrel at 8 points: 24% after one**"), Critical() / Uncritical() - Before, 0.24f, 0.005f);

	// DROPPED SHIELD: "Your hits ignore 3% of the Armor of a mad or frightened enemy per point." 18%, so 1000 stops what 820 does.
	Player.Take({{TEXT("AvatarofMadness_basic_c_stem1"), 6, 0}});
	Player.KeepOnlyConditionalRowsOf({FName(TEXT("armor_penetration"))});
	const auto DealtAt = [&](float Armour)
	{
		Enemy->GetAbilitySystemComponent()->SetNumericAttributeBase(NodeCombat::GetArmorAttribute(), Armour);
		return Uncritical();
	};
	const float OfAMadOne = DealtAt(1000.0f);
	Calm(Enemy);
	TestEqual(TEXT("**Dropped Shield at 6 points: a mad enemy's 1000 armour stops what 820 does**"),
			  OfAMadOne / DealtAt(820.0f), 1.0f, 0.001f);
	TestTrue(TEXT("control: 1000 stops more of a hit on an enemy that is neither"), DealtAt(1000.0f) < OfAMadOne * 0.99f);
	DealtAt(0.0f);

	// BAD COMPANY: "+1% chance to madden per point against an enemy that has another enemy within 3 metres of it." WEAR IT DOWN:
	// "+1% ... against Bosses."
	const auto ChanceAgainst = [&Player](const AActor* Whom)
	{
		return UCataclysmAilments::ChancesFor(Player.System, FGameplayTagContainer(), -1.0f, Whom)
			.FindRef(FName(UCataclysmAilments::KindNamed(TEXT("Madness"))->DataName));
	};
	Player.Take({{TEXT("AvatarofMadness_basic_b_stem2"), 6, 0}});
	TestEqual(TEXT("**Bad Company at 6 points: 6% against an enemy with another 2 metres away**"), ChanceAgainst(Enemy), 6.0f,
			  0.001f);
	Other->SetActorLocation(FVector(500.0f, 310.0f, 0.0f));
	TestEqual(TEXT("control: and nothing with the other 3.1 metres away"), ChanceAgainst(Enemy), 0.0f, 0.001f);
	ACataclysmEnemyCharacter* Boss =
		SingularityCreatureAt(World, 0.0f, 9.0f, ACataclysmEnemyCharacter::FirstBossRarityStep);
	Player.Take({{TEXT("AvatarofMadness_basic_c_b2"), 8, 0}});
	TestEqual(TEXT("**Wear It Down at 8 points: 8% against a Boss**"), ChanceAgainst(Boss), 8.0f, 0.001f);
	TestEqual(TEXT("control: and nothing against another enemy"), ChanceAgainst(Enemy), 0.0f, 0.001f);

	// TASTE OF FEAR: "Each enemy you frighten generates 0.5 more Fervour per point."
	World->TimeSeconds += 10.0f;
	Calm(Enemy);
	Player.Take({{TEXT("AvatarofMadness_basic_c_a0"), 10, 0}});
	TestEqual(TEXT("control, Taste of Fear: a madness"), Gained(Player, [&] { Madden(Player, Enemy); }), 0.0f, 0.001f);
	Calm(Enemy);
	TestEqual(TEXT("**Taste of Fear at 10 points: 5 for a fear**"), Gained(Player, [&] { Frighten(Player, Enemy); }), 5.0f,
			  0.001f);
	return true;
}

CATACLYSM_AVATAR_TEST(FCataclysmAvatarDefenceRowsTest,
	"Cataclysm.AvatarTree.EachDefenceAndSpeedRowAnswersItsStateOnly")
{
	using namespace CataclysmAvatarTest;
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
	World->TimeSeconds += 10.0f;
	ACataclysmEnemyCharacter* Enemy = StrikerAt(World, 3.0f, 0.0f);
	ACataclysmEnemyCharacter* Other = StrikerAt(World, 3.0f, 2.0f);
	const auto TakeForDefence = [&Player](const TCHAR* Node, int32 Points, const TCHAR* Stat)
	{
		Player.Take({{Node, Points, 0}});
		Player.KeepOnlyConditionalRowsOf({FName(Stat)});
		Player.Set(NodeCombat::GetArmorAttribute(), 0.0f);
		Player.Set(NodeCombat::GetEvasionAttribute(), 0.0f);
		Player.Set(NodeCombat::GetBlockChanceAttribute(), 0.0f);
		Player.Set(NodeCombat::GetDamageReductionAttribute(), 0.0f);
	};
	/** What a hit of 100 by `Attacker` takes from the player's health, as a share of 100, or nought when it is evaded. */
	const auto Taken = [&Player](AActor* Attacker, float EvasionRoll = 100.0f)
	{
		Player.SetHealthShare(1.0f);
		const CataclysmTestWorld::FScopedEvasionRoll Pinned(EvasionRoll);
		const CataclysmTestWorld::FScopedCritRoll NeverCritical(100.0f);
		FCataclysmHitDelivery Delivery;
		Delivery.bIsMelee = true;
		FCataclysmDamageResult Found;
		UCataclysmSkillEffects::ApplyDirectDamage(Attacker, Player.Character, 100.0f, Delivery, &Found);
		return Found.DealtToHealth / 100.0f;
	};

	// WILD SWINGS: "against mad enemies." LOST IN THE CROWD: "while a mad enemy is within 10 metres of you." NOT WHERE YOU STOOD:
	// evasion, the same.
	TakeForDefence(TEXT("AvatarofMadness_basic_d_a1"), 8, TEXT("damage_reduction"));
	Madden(Player, Other);
	TestEqual(TEXT("control, Wild Swings: an enemy that is not mad"), Taken(Enemy), 1.0f, 0.001f);
	TestEqual(TEXT("**Wild Swings at 8 points: a mad enemy's hit takes 12% less**"), Taken(Other), 0.88f, 0.001f);
	TakeForDefence(TEXT("AvatarofMadness_basic_b_b2"), 8, TEXT("damage_reduction"));
	TestEqual(TEXT("**Lost in the Crowd at 8 points: any hit takes 8% less while a mad enemy is near**"), Taken(Enemy), 0.92f,
			  0.001f);
	TakeForDefence(TEXT("AvatarofMadness_basic_d_b1"), 6, TEXT("evasion"));
	TestEqual(TEXT("**Not Where You Stood at 6 points: a hit is evaded on a roll of 8.5**"), Taken(Enemy, 8.5f), 0.0f, 0.001f);
	TestEqual(TEXT("control: and not on one of 9.5"), Taken(Enemy, 9.5f), 1.0f, 0.001f);
	Other->SetActorLocation(FVector(1100.0f, 0.0f, 0.0f));
	TestEqual(TEXT("control: nor on 8.5 with the mad enemy 11 metres away"), Taken(Enemy, 8.5f), 1.0f, 0.001f);
	TakeForDefence(TEXT("AvatarofMadness_basic_b_b2"), 8, TEXT("damage_reduction"));
	TestEqual(TEXT("control, Lost in the Crowd: the same"), Taken(Enemy), 1.0f, 0.001f);

	// OTHER WORRIES: "against an enemy that took a blow between enemies in the last 3 seconds."
	TakeForDefence(TEXT("AvatarofMadness_basic_a_stem2"), 6, TEXT("damage_reduction"));
	TestEqual(TEXT("control, Other Worries: an enemy that took none"), Taken(Enemy), 1.0f, 0.001f);
	Strikes(Other, Enemy);
	World->TimeSeconds += 2.9f;
	TestEqual(TEXT("**Other Worries at 6 points: 9% less 2.9 seconds after one**"), Taken(Enemy), 0.91f, 0.001f);
	World->TimeSeconds += 0.2f;
	TestEqual(TEXT("control: and nothing at 3.1 seconds"), Taken(Enemy), 1.0f, 0.001f);

	// CARRIED BY THE DIN: "+0.5% increased Attack Speed per point for each mad enemy within 10 metres of you, up to 4." RACING
	// MIND: "another +1% per point for 4 seconds after you madden or frighten an enemy."
	const auto AttackSpeed = [&Player]
	{
		return UCataclysmBasicAttack::AttackSpeedRatioFor(Player.System, FGameplayTagContainer(), Player.Character);
	};
	Player.Take({{TEXT("AvatarofMadness_basic_b_b0"), 8, 0}});
	const float WithNone = AttackSpeed();
	SingularityPlaceAt(Other, 9.0f);
	TestEqual(TEXT("**Carried by the Din at 8 points: 4% faster for one mad enemy**"), AttackSpeed() - WithNone, 0.04f, 0.0005f);
	Calm(Other);
	World->TimeSeconds += 10.0f;
	Player.Take({{TEXT("AvatarofMadness_basic_spine_005"), 10, 0}, {TEXT("AvatarofMadness_basic_spine_002"), 6, 0}});
	const float Rested = AttackSpeed();
	const auto Walk = [&Player] { return Player.Character->GetCharacterMovement()->MaxWalkSpeed; };
	Player.Character->RefreshMovementSpeed();
	const float Slow = Walk();
	Frighten(Player, Other);
	// SKITTISH: "+2% increased Movement Speed per point for 4 seconds". AT ONCE, with nobody asking for it to be worked out.
	TestEqual(TEXT("**Skittish at 6 points: 12% faster on foot at once**"), Slow > 0.0f ? Walk() / Slow : 0.0f, 1.12f, 0.001f);
	World->TimeSeconds += 3.9f;
	TestEqual(TEXT("**Racing Mind at 10 points: 10% faster 3.9 seconds after a fear**"), AttackSpeed() - Rested, 0.10f, 0.0005f);
	World->TimeSeconds += 0.2f;
	TestEqual(TEXT("control: and no more at 4.1 seconds"), AttackSpeed() - Rested, 0.0f, 0.0005f);

	// QUIET CORNER: "You regenerate 0.25% of your maximum health each second per point while no enemy has hit you in the last 3
	// seconds." It counts each whole 100 of maximum health.
	const auto Restored = [&Player]
	{
		Player.SetHealthShare(0.5f);
		const float Before = Player.Health();
		UCataclysmRegeneration::ApplyStep(Player.Character, 1.0f, /*SecondsSinceLastDamage=*/100.0f);
		return Player.Health() - Before;
	};
	Player.Take({});
	const float Own = Restored();
	Player.Take({{TEXT("AvatarofMadness_basic_d_a2"), 6, 0}});
	Strikes(Enemy, Player.Character);
	World->TimeSeconds += 2.9f;
	TestEqual(TEXT("control, Quiet Corner: 2.9 seconds after a hit"), Restored() - Own, 0.0f, 0.01f);
	World->TimeSeconds += 0.2f;
	TestEqual(TEXT("**Quiet Corner at 6 points: 1.5 a second for each whole 100 of maximum health at 3.1 seconds**"),
			  Restored() - Own, 1.5f * FMath::FloorToFloat(Player.MaxHealth() / 100.0f), 0.01f);
	return true;
}

#endif // WITH_AUTOMATION_TESTS
