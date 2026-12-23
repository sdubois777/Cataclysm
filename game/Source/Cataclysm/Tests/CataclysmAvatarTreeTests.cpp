// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "Tests/CataclysmAvatarTestPlayer.h"
#include "Character/CataclysmWraithCharacter.h"
#include "Interface/CataclysmCombatOverlay.h"

/**
 * The Avatar of Madness' passive tree of 2026-12-22, step 1: its first node, the blows between enemies, and its two keystones
 * Broken Mind and Whose Kill, on the tables' own rows. `CataclysmAvatarNodeTests.cpp` holds the small nodes.
 */

CATACLYSM_AVATAR_TEST(FCataclysmAvatarFirstNodeTest,
	"Cataclysm.AvatarTree.AMadnessAFearABlowBetweenEnemiesAndAHitOnABossPayAndAnEnemysHitTakes")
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
	const TArray<FSingularityPick> First = {{TEXT("AvatarofMadness_basic_spine_000"), 1, 0}};
	ACataclysmEnemyCharacter* Mad = StrikerAt(World, 5.0f, 0.0f);
	ACataclysmEnemyCharacter* Sane = StrikerAt(World, 5.0f, 2.0f);
	ACataclysmEnemyCharacter* Boss = StrikerAt(World, 0.0f, 9.0f, ACataclysmEnemyCharacter::FirstBossRarityStep);

	Player.Take({});
	TestEqual(TEXT("control: without the node a maddened enemy pays nothing"),
			  Gained(Player, [&] { TestTrue(TEXT("set-up: it goes mad"), Madden(Player, Mad)); }), 0.0f, 0.001f);
	TestEqual(TEXT("control: nor does a blow between enemies"), Gained(Player, [&] { Strikes(Mad, Sane); }), 0.0f, 0.001f);
	TestEqual(TEXT("control: and an enemy's hit takes none"), Gained(Player, [&] { Strikes(Sane, Player.Character); }), 0.0f,
			  0.001f);

	Player.Take(First);
	Calm(Mad);
	TestEqual(TEXT("**an enemy you madden pays 5 Fervour**"), Gained(Player, [&] { Madden(Player, Mad); }), 5.0f, 0.001f);
	TestEqual(TEXT("control: a madness it refuses pays nothing"), Gained(Player, [&] { Madden(Player, Mad); }), 0.0f, 0.001f);
	TestEqual(TEXT("**an enemy you frighten pays 5**"), Gained(Player, [&] { Frighten(Player, Sane); }), 5.0f, 0.001f);
	Calm(Sane);

	// "EACH BLOW ENEMIES LAND ON EACH OTHER WHILE ONE OF THEM IS MAD BECAUSE OF YOU GENERATES 1, AT MOST ONCE A SECOND FOR EACH
	// ENEMY THAT STRIKES."
	World->TimeSeconds += 5.0f;
	TestEqual(TEXT("**a mad enemy that strikes another pays 1**"), Gained(Player, [&] { Strikes(Mad, Sane); }), 1.0f, 0.001f);
	TestEqual(TEXT("and nothing for a second blow in the same second"), Gained(Player, [&] { Strikes(Mad, Sane); }), 0.0f,
			  0.001f);
	TestEqual(TEXT("**the other that strikes the mad one pays 1 in that second**"),
			  Gained(Player, [&] { Strikes(Sane, Mad); }), 1.0f, 0.001f);
	World->TimeSeconds += 1.1f;
	TestEqual(TEXT("1.1 seconds later the first pays 1 again"), Gained(Player, [&] { Strikes(Mad, Sane); }), 1.0f, 0.001f);
	World->TimeSeconds += 1.1f;
	Calm(Mad);
	TestEqual(TEXT("control: a blow while neither is mad pays nothing"), Gained(Player, [&] { Strikes(Mad, Sane); }), 0.0f,
			  0.001f);
	UCataclysmAilments::Apply(Boss, Mad, *UCataclysmAilments::KindNamed(TEXT("Madness")), 1.0f);
	TestTrue(TEXT("set-up: another enemy maddened it"), UCataclysmTeams::IsMaddened(Mad));
	TestEqual(TEXT("control: nor does one while it is mad because of somebody else"),
			  Gained(Player, [&] { Strikes(Mad, Sane); }), 0.0f, 0.001f);
	Calm(Mad);

	TestEqual(TEXT("**a hit on a Boss pays 1**"), Gained(Player, [&] { Player.Hit(Boss, SingularityMelee); }), 1.0f, 0.001f);
	TestEqual(TEXT("**and so does the next, at once**"), Gained(Player, [&] { Player.Hit(Boss, SingularityMelee); }), 1.0f,
			  0.001f);

	TestEqual(TEXT("**an enemy's hit takes 5**"), Gained(Player, [&] { Strikes(Sane, Player.Character); }), -5.0f, 0.001f);
	TestEqual(TEXT("and nothing in the same second"), Gained(Player, [&] { Strikes(Boss, Player.Character); }), 0.0f, 0.001f);
	World->TimeSeconds += 1.1f;
	TestEqual(TEXT("**1.1 seconds later it takes 5 again**"), Gained(Player, [&] { Strikes(Sane, Player.Character); }), -5.0f,
			  0.001f);
	return true;
}

CATACLYSM_AVATAR_TEST(FCataclysmAvatarChanceTest,
	"Cataclysm.AvatarTree.HitsMaddenOnFifteenPercentAndAKillingOneMaddensTheNearestThatCanBe")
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
	const CataclysmTestWorld::FScopedCritRoll NeverCritical(100.0f);
	const CataclysmTestWorld::FScopedEvasionRoll NeverEvaded(100.0f);
	Player.Take({{TEXT("AvatarofMadness_basic_spine_000"), 1, 0}});
	ACataclysmEnemyCharacter* Enemy = SingularityCreatureAt(World, 30.0f, 0.0f);
	const auto MaddensOn = [&](float Roll)
	{
		Calm(Enemy);
		const CataclysmTestWorld::FScopedAilmentRoll Pinned(Roll);
		Player.Hit(Enemy, SingularityMelee);
		return UCataclysmTeams::IsMaddened(Enemy);
	};
	TestTrue(TEXT("**a hit maddens on a roll of 14.5**"), MaddensOn(14.5f));
	TestFalse(TEXT("control: and not on one of 15.5"), MaddensOn(15.5f));

	// "IF SUCH A HIT KILLS IT, THE NEAREST ENEMY WITHIN 6 METRES THAT CAN BE MADDENED GOES MAD INSTEAD." The Boss is nearest and
	// cannot be; the one at 5 metres is, and the one at 4 metres is nearer.
	ACataclysmEnemyCharacter* Boss = SingularityCreatureAt(World, 1.0f, 0.0f, ACataclysmEnemyCharacter::FirstBossRarityStep);
	ACataclysmEnemyCharacter* AtFour = SingularityCreatureAt(World, 0.0f, 4.0f);
	ACataclysmEnemyCharacter* AtFive = SingularityCreatureAt(World, 0.0f, -5.0f);
	const auto Kill = [&](float Roll)
	{
		ACataclysmEnemyCharacter* Weak = SingularityCreatureAt(World, 0.0f, 0.0f, 0, /*Health=*/1.0f);
		const CataclysmTestWorld::FScopedAilmentRoll Pinned(Roll);
		Player.Hit(Weak, SingularityMelee);
		TestTrue(TEXT("set-up: the hit kills it"), UCataclysmSkillEffects::IsDead(Weak));
	};
	Kill(15.5f);
	TestFalse(TEXT("control: a killing hit that rolls 15.5 maddens nobody"),
			  UCataclysmTeams::IsMaddened(AtFour) || UCataclysmTeams::IsMaddened(AtFive));
	TestEqual(TEXT("**a killing hit that rolls 14.5 pays 5 for the enemy it maddens instead**"),
			  Gained(Player, [&] { Kill(14.5f); }), 5.0f, 0.001f);
	TestTrue(TEXT("**the enemy at 4 metres goes mad**"), UCataclysmTeams::IsMaddened(AtFour));
	TestFalse(TEXT("control: not the one at 5"), UCataclysmTeams::IsMaddened(AtFive));
	TestFalse(TEXT("control: and not the Boss at 1"), UCataclysmTeams::IsMaddened(Boss));
	Kill(14.5f);
	TestTrue(TEXT("**while that one refuses another madness, the one at 5 metres is the nearest that can be**"),
			 UCataclysmTeams::IsMaddened(AtFive));
	Calm(AtFour);
	Calm(AtFive);
	AtFour->SetActorLocation(FVector(0.0f, 610.0f, 0.0f));
	AtFive->SetActorLocation(FVector(0.0f, -610.0f, 0.0f));
	Kill(14.5f);
	TestFalse(TEXT("control: at 6.1 metres neither does"),
			  UCataclysmTeams::IsMaddened(AtFour) || UCataclysmTeams::IsMaddened(AtFive));
	return true;
}

CATACLYSM_AVATAR_TEST(FCataclysmAvatarMadnessLastsTest,
	"Cataclysm.AvatarTree.AMadnessLastsThreeSecondsHoweverHighTheChanceAndTheReaperHasNone")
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
	Player.Take({{TEXT("AvatarofMadness_basic_spine_000"), 1, 0}});
	const auto SecondsOf = [](AActor* Enemy)
	{
		float Most = 0.0f;
		for (const float Left : UCataclysmTargeting::AbilitySystemOf(Enemy)->GetActiveEffectsTimeRemaining(
				 FGameplayEffectQuery::MakeQuery_MatchAnyOwningTags(FGameplayTagContainer(UCataclysmTeams::MadnessTag()))))
		{
			Most = FMath::Max(Most, Left);
		}
		return Most;
	};
	ACataclysmEnemyCharacter* Enemy = SingularityCreatureAt(World, 5.0f, 0.0f);
	// THREE TIMES THE CHANCE A CERTAIN MADNESS NEEDS, which until 2026-12-22 made it last 9 seconds.
	TestTrue(TEXT("set-up: it goes mad"), Madden(Player, Enemy, /*Magnitude=*/3.0f));
	TestEqual(TEXT("**a madness from a chance of 300% lasts 3 seconds**"), SecondsOf(Enemy), 3.0f, 0.01f);
	Calm(Enemy);
	// ITS STAT LINE, WHICH A HIT READS, AND NOT THE ATTRIBUTE BESIDE IT.
	TMap<FName, FCataclysmStatInputs> Lines;
	Lines.Add(FName(TEXT("madness_chance"))).Base = 300.0f;
	Player.System->SetStatInputs(MoveTemp(Lines));
	Player.Hit(Enemy, SingularityMelee);
	TestEqual(TEXT("**and so does a hit's**"), SecondsOf(Enemy), 3.0f, 0.01f);
	Player.Take({{TEXT("AvatarofMadness_basic_spine_000"), 1, 0}});

	FActorSpawnParameters Spawn;
	Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	ACataclysmWraithCharacter* Reaper =
		World->SpawnActor<ACataclysmWraithCharacter>(FVector(0.0f, 500.0f, 0.0f), FRotator::ZeroRotator, Spawn);
	if (!TestNotNull(TEXT("set-up: a Wraith"), Reaper))
	{
		return false;
	}
	Reaper->SetGenericTeamId(UCataclysmTeams::IdFor(ECataclysmTeam::Monsters));
	TestTrue(TEXT("control: a Wraith goes mad"), Madden(Player, Reaper));
	Calm(Reaper);
	Reaper->BecomeTheReaper();
	TestEqual(TEXT("**the Reaper pays nothing**"), Gained(Player, [&] { Madden(Player, Reaper); }), 0.0f, 0.001f);
	TestFalse(TEXT("**because it does not go mad**"), UCataclysmTeams::IsMaddened(Reaper));
	return true;
}

CATACLYSM_AVATAR_TEST(FCataclysmAvatarBrokenMindTest,
	"Cataclysm.AvatarTree.BrokenMindGivesABossStacksAndAtFiveItsNextAttackStrikesItself")
{
	using namespace CataclysmAvatarTest;
	// BROKEN MIND (AvatarofMadness_keystone_spine_001): a Boss gains one stack where another enemy would go mad, at most one a
	// second. At 5 they are used up, and its next attack also strikes itself for three times that attack's damage, whether or
	// not it hits anybody, for at most 5% of its maximum health.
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
	const CataclysmTestWorld::FScopedCritRoll NeverCritical(100.0f);
	const CataclysmTestWorld::FScopedEvasionRoll NeverEvaded(100.0f);
	ACataclysmEnemyCharacter* Boss = StrikerAt(World, 5.0f, 0.0f, ACataclysmEnemyCharacter::FirstBossRarityStep);
	const auto Stacks = [Boss] { return UCataclysmMadness::ReadingOf(Boss).Stacks; };

	Player.Take({{TEXT("AvatarofMadness_basic_spine_000"), 1, 0}});
	Madden(Player, Boss);
	TestEqual(TEXT("control: without the keystone a Boss gains no stack"), Stacks(), 0);

	Player.Take({{TEXT("AvatarofMadness_basic_spine_000"), 1, 0}, {TEXT("AvatarofMadness_keystone_spine_001"), 1, 0}});
	TestEqual(TEXT("**a stack pays the 5 Fervour a madness pays**"), Gained(Player, [&] { Madden(Player, Boss); }), 5.0f,
			  0.001f);
	TestEqual(TEXT("**the Boss holds one stack**"), Stacks(), 1);
	TestFalse(TEXT("and is not mad"), UCataclysmTeams::IsMaddened(Boss));
	TestEqual(TEXT("a second in the same second pays nothing"), Gained(Player, [&] { Madden(Player, Boss); }), 0.0f, 0.001f);
	TestEqual(TEXT("and is no stack"), Stacks(), 1);
	for (int32 Next = 2; Next <= 4; ++Next)
	{
		World->TimeSeconds += 1.1f;
		Madden(Player, Boss);
		TestEqual(*FString::Printf(TEXT("stack %d"), Next), Stacks(), Next);
	}
	const float Full = SingularityHealthOf(Boss);
	UCataclysmMadness::NoteAttackConnects(Boss, 100.0f);
	TestEqual(TEXT("control: at 4 stacks its attack does not strike it"), SingularityHealthOf(Boss), Full, 0.01f);
	World->TimeSeconds += 1.1f;
	Madden(Player, Boss);
	TestEqual(TEXT("**the fifth uses all of them up**"), Stacks(), 0);

	UCataclysmMadness::NoteAttackConnects(Boss, 0.0f);
	TestEqual(TEXT("control: an ability that deals no damage is no attack and strikes nobody"), SingularityHealthOf(Boss), Full,
			  0.01f);
	// WHAT ONE BLOW OF THE SAME ATTACK DEALS TO ANOTHER WITHOUT A DEFENCE. Its damage carries the Boss' own multiplier.
	ACataclysmEnemyCharacter* Beside = SingularityCreatureAt(World, 5.0f, 2.0f);
	const float OneBlow = Strikes(Boss, Beside).DealtToHealth;
	TestTrue(TEXT("set-up: the Boss' attack deals damage"), OneBlow > 0.0f);
	World->TimeSeconds += 1.1f;
	TestEqual(TEXT("**its next attack strikes itself, which is a blow between enemies and pays 1**"),
			  Gained(Player, [&] { UCataclysmMadness::NoteAttackConnects(Boss, 100.0f); }), 1.0f, 0.001f);
	TestEqual(TEXT("**for three times the attack's damage**"), (Full - SingularityHealthOf(Boss)) / OneBlow, 3.0f, 0.02f);
	const float After = SingularityHealthOf(Boss);
	UCataclysmMadness::NoteAttackConnects(Boss, 100.0f);
	TestEqual(TEXT("control: the attack after it does not"), SingularityHealthOf(Boss), After, 0.01f);

	for (int32 Again = 0; Again < 5; ++Again)
	{
		World->TimeSeconds += 1.1f;
		Madden(Player, Boss);
	}
	Boss->SetAttackDamage(1000000.0f);
	const float Before = SingularityHealthOf(Boss);
	UCataclysmMadness::NoteAttackConnects(Boss, 100.0f);
	const float MaxHealth = Boss->GetAbilitySystemComponent()->GetNumericAttribute(NodeVital::GetMaxHealthAttribute());
	TestEqual(TEXT("**and for at most 5% of its maximum health**"), (Before - SingularityHealthOf(Boss)) / MaxHealth * 100.0f,
			  5.0f, 0.01f);

	TestEqual(TEXT("**the stacks stand above its health bar**"),
			  UCataclysmCombatOverlay::WordsAboveTheBar(TEXT("Boss"), 3), FString(TEXT("Boss  Madness 3")));
	TestEqual(TEXT("and without any its rarity alone"), UCataclysmCombatOverlay::WordsAboveTheBar(TEXT("Boss"), 0),
			  FString(TEXT("Boss")));
	return true;
}

CATACLYSM_AVATAR_TEST(FCataclysmAvatarWhoseKillTest,
	"Cataclysm.AvatarTree.WhoseKillMakesADeathByAnEnemysBlowYoursAndTheMaddeningSkillLearnsFromIt")
{
	using namespace CataclysmAvatarTest;
	// WHOSE KILL (AvatarofMadness_keystone_spine_002). What They Weighed of the Singularity (4 Fervour for each kill at 8
	// points) says whose kill it was; One Fewer (AvatarofMadness_basic_a_b2) asks for no kill of yours: 4 Fervour at 8 points for
	// each enemy that dies from a blow between enemies.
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
	ACataclysmEnemyCharacter* Mad = StrikerAt(World, 5.0f, 0.0f);
	const auto AWeakOneDies = [&](bool bByAMadOne)
	{
		Calm(Mad);
		if (bByAMadOne)
		{
			Madden(Player, Mad);
		}
		ACataclysmEnemyCharacter* Weak = SingularityCreatureAt(World, 5.0f, 2.0f, 0, /*Health=*/1.0f);
		return Gained(Player, [&]
					  {
						  Strikes(Mad, Weak);
						  TestTrue(TEXT("set-up: the blow kills it"), UCataclysmSkillEffects::IsDead(Weak));
					  });
	};
	Player.Take({{TEXT("Singularity_basic_b_b0"), 8, 0}});
	TestEqual(TEXT("control: without the keystone it is no kill of yours"), AWeakOneDies(true), 0.0f, 0.001f);
	Player.Take({{TEXT("Singularity_basic_b_b0"), 8, 0}, {TEXT("AvatarofMadness_keystone_spine_002"), 1, 0}});
	TestEqual(TEXT("**with it, it is**"), AWeakOneDies(true), 4.0f, 0.001f);
	TestEqual(TEXT("control: a blow while neither is mad is no kill of yours"), AWeakOneDies(false), 0.0f, 0.001f);
	Player.Take({{TEXT("AvatarofMadness_basic_a_b2"), 8, 0}});
	TestEqual(TEXT("**One Fewer: each enemy that dies from such a blow pays 4**"), AWeakOneDies(true), 4.0f, 0.001f);
	TestEqual(TEXT("control: and none from another blow"), AWeakOneDies(false), 0.0f, 0.001f);

	// THE OWNER'S ANSWER OF 2026-12-22: what an enemy loses to such a blow counts for the skill whose hit caused the madness.
	const FName Skill(TEXT("AvatarTestSkill"));
	Player.Take({{TEXT("AvatarofMadness_basic_spine_000"), 1, 0}});
	Calm(Mad);
	{
		const CataclysmTestWorld::FScopedAilmentRoll Certain(0.0f);
		FCataclysmHitDelivery Delivery;
		Delivery.SkillRowWithNoSkill = Skill;
		UCataclysmSkillEffects::ApplyHit(Player.Character, Mad, 100.0f, UCataclysmSkillShapes::TagsFromCell(SingularityMelee),
										 Delivery);
	}
	TestTrue(TEXT("set-up: the skill's hit maddens it"), UCataclysmTeams::IsMaddened(Mad));
	ACataclysmEnemyCharacter* Struck = SingularityCreatureAt(World, 5.0f, -2.0f);
	const float Took = Strikes(Mad, Struck).DealtToHealth;
	TestTrue(TEXT("set-up: the blow takes health"), Took > 0.0f);
	TestEqual(TEXT("**the skill that maddened is credited with what the blow took**"),
			  Struck->GetHealthRemovedBySkill().FindRef(Skill), Took, 0.01f);
	return true;
}

#endif // WITH_AUTOMATION_TESTS
