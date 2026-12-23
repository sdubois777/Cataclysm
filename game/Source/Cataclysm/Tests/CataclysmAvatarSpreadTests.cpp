// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "Tests/CataclysmAvatarTestPlayer.h"
#include "AbilitySystem/CataclysmRegeneration.h"
#include "AbilitySystem/CataclysmTaunt.h"

/**
 * Step 3 of the Avatar of Madness' tree (2026-12-22): madness that spreads, and madness that needs no roll. The nodes by their
 * numbers on the page the owner approved: Delirium (3), Contagious (7), Shared Nightmare (8), The Voices (11), Look Too Long
 * (14), First Glance (16), Steady Voice (17), Folie à Deux (19), Nobody Spared (25) and Laughing Last (26).
 */
namespace CataclysmAvatarSpreadTest
{
	using namespace CataclysmAvatarTest;

	const TCHAR* const TheFirstNode = TEXT("AvatarofMadness_basic_spine_000");
	const TCHAR* const BrokenMind = TEXT("AvatarofMadness_keystone_spine_001");
	const TCHAR* const Delirium = TEXT("AvatarofMadness_keystone_spine_003");
	const TCHAR* const Contagious = TEXT("AvatarofMadness_keystone_b_kA");
	const TCHAR* const SharedNightmare = TEXT("AvatarofMadness_keystone_b_kB");
	const TCHAR* const TheVoices = TEXT("AvatarofMadness_keystone_c_kB");
	const TCHAR* const LookTooLong = TEXT("AvatarofMadness_keystone_d_kB");
	const TCHAR* const At25 = TEXT("AvatarofMadness_capstone_25");
	const TCHAR* const At50 = TEXT("AvatarofMadness_capstone_50");
	const TCHAR* const At200 = TEXT("AvatarofMadness_capstone_200");
	constexpr int32 BossRung = ACataclysmEnemyCharacter::FirstBossRarityStep;

	bool IsMad(const AActor* Enemy) { return UCataclysmTeams::IsMaddened(Enemy); }
	int32 StacksOf(const AActor* Enemy) { return UCataclysmMadness::ReadingOf(Enemy).Stacks; }
	void Settle(const FAvatarScene& Scene) { CataclysmTestWorld::RunClock(Scene.World, 0.1f); }
}

CATACLYSM_AVATAR_TEST(FCataclysmAvatarSpreadsTest,
	"Cataclysm.AvatarTree.DeliriumContagiousAndNobodySparedCarryAMadnessToTheEnemiesNear")
{
	using namespace CataclysmAvatarSpreadTest;
	const FAvatarScene Scene(*this);
	if (!Scene.bReady)
	{
		return false;
	}
	const FSingularityPlayer& Player = Scene.Player;

	// DELIRIUM. The third stands within 4 metres of the first and of both others.
	{
		ACataclysmEnemyCharacter* First = SingularityCreatureAt(Scene.World, 5.0f, 0.0f);
		ACataclysmEnemyCharacter* One = SingularityCreatureAt(Scene.World, 5.0f, 1.0f);
		ACataclysmEnemyCharacter* Two = SingularityCreatureAt(Scene.World, 5.0f, 2.0f);
		ACataclysmEnemyCharacter* Three = SingularityCreatureAt(Scene.World, 5.0f, 3.0f);
		Player.Take({{Delirium, 1, 0}});
		const float Whole = Player.Get(NodeResource::GetMaxClassResourceAttribute());
		Player.SetFervour(Whole - 1.0f);
		Madden(Player, First);
		TestFalse(TEXT("control: one Fervour short of full a madness reaches nobody else"), IsMad(One) || IsMad(Two) || IsMad(Three));
		Calm(First);
		Player.SetFervour(Whole);
		Madden(Player, First);
		TestTrue(TEXT("**at full Fervour it reaches the two nearest**"), IsMad(One) && IsMad(Two));
		TestFalse(TEXT("**and does not pass on from them to a third**"), IsMad(Three));
		for (ACataclysmEnemyCharacter* Each : {First, One, Two, Three})
		{
			Calm(Each);
		}
		One->SetActorLocation(FVector(500.0f, 410.0f, 0.0f));
		Two->SetActorLocation(FVector(500.0f, -410.0f, 0.0f));
		Three->SetActorLocation(FVector(500.0f, -900.0f, 0.0f));
		Player.SetFervour(Whole);
		Madden(Player, First);
		TestFalse(TEXT("control: nobody at 4.1 metres"), IsMad(One) || IsMad(Two));
		for (ACataclysmEnemyCharacter* Each : {First, One, Two, Three})
		{
			Each->Destroy();
		}
	}

	// CONTAGIOUS.
	{
		Player.Take({{Contagious, 1, 0}});
		ACataclysmEnemyCharacter* Near = SingularityCreatureAt(Scene.World, 5.0f, 5.9f);
		const auto OneDies = [&](bool bMad)
		{
			ACataclysmEnemyCharacter* Dies = SingularityCreatureAt(Scene.World, 5.0f, 0.0f, 0, /*Health=*/1.0f);
			if (bMad)
			{
				Madden(Player, Dies);
			}
			Player.Hit(Dies, SingularityMelee);
			TestTrue(TEXT("set-up: it dies"), UCataclysmSkillEffects::IsDead(Dies));
		};
		OneDies(false);
		TestFalse(TEXT("control: the death of one that is not mad maddens nobody"), IsMad(Near));
		OneDies(true);
		TestTrue(TEXT("**the death of a mad one maddens the one 5.9 metres off**"), IsMad(Near));
		Calm(Near);
		Near->SetActorLocation(FVector(500.0f, 610.0f, 0.0f));
		OneDies(true);
		TestFalse(TEXT("control: not at 6.1 metres"), IsMad(Near));
		Near->Destroy();
	}

	// NOBODY SPARED: a row of enemies, each 3.9 metres from the one before, and the last 4.1.
	Player.Take({{At200, 1, 1}});
	ACataclysmEnemyCharacter* A = SingularityCreatureAt(Scene.World, 5.0f, 0.0f);
	ACataclysmEnemyCharacter* B = SingularityCreatureAt(Scene.World, 5.0f, 3.9f);
	ACataclysmEnemyCharacter* C = SingularityCreatureAt(Scene.World, 5.0f, 7.8f);
	ACataclysmEnemyCharacter* D = SingularityCreatureAt(Scene.World, 5.0f, 11.9f);
	Madden(Player, A);
	CataclysmTestWorld::RunClock(Scene.World, 0.9f);
	TestFalse(TEXT("control: after 0.9 seconds nothing has passed"), IsMad(B));
	CataclysmTestWorld::RunClock(Scene.World, 0.2f);
	TestTrue(TEXT("**after a second the madness passes to the one 3.9 metres off**"), IsMad(B));
	TestFalse(TEXT("control: not yet from that one"), IsMad(C));
	CataclysmTestWorld::RunClock(Scene.World, 1.1f);
	TestTrue(TEXT("**a second later it passes from that one to the next**"), IsMad(C));
	CataclysmTestWorld::RunClock(Scene.World, 1.5f);
	TestFalse(TEXT("control: never to one 4.1 metres from the last"), IsMad(D));
	return true;
}

CATACLYSM_AVATAR_TEST(FCataclysmAvatarSharedNightmareTest,
	"Cataclysm.AvatarTree.SharedNightmareHurtsEveryOtherMadEnemyNearOnceASecondAndIsNoHit")
{
	using namespace CataclysmAvatarSpreadTest;
	const FAvatarScene Scene(*this);
	if (!Scene.bReady)
	{
		return false;
	}
	const FSingularityPlayer& Player = Scene.Player;
	Player.Take({{SharedNightmare, 1, 0}});
	ACataclysmEnemyCharacter* Struck = SingularityCreatureAt(Scene.World, 5.0f, 0.0f);
	ACataclysmEnemyCharacter* Other = SingularityCreatureAt(Scene.World, 5.0f, 7.9f);
	ACataclysmEnemyCharacter* Far = SingularityCreatureAt(Scene.World, 5.0f, -8.1f);
	ACataclysmEnemyCharacter* Sane = SingularityCreatureAt(Scene.World, 5.0f, 2.0f);
	for (ACataclysmEnemyCharacter* Each : {Struck, Other, Far})
	{
		Madden(Player, Each);
	}
	float Hit = 0.0f;
	const auto HitIt = [&](ACataclysmEnemyCharacter* Enemy)
	{
		Hit = Player.Hit(Enemy, SingularityMelee).DealtToHealth;
		Settle(Scene);
	};
	float OnFar = 0.0f, OnSane = 0.0f;
	const float OnOther = TakenFrom(Other, [&]
	{
		OnFar = TakenFrom(Far, [&] { OnSane = TakenFrom(Sane, [&] { HitIt(Struck); }); });
	});
	TestEqual(TEXT("**another mad one 7.9 metres off takes half of the hit**"), OnOther, Hit * 0.5f, Hit * 0.002f);
	TestEqual(TEXT("control: one 8.1 metres off takes nothing"), OnFar, 0.0f, 0.001f);
	TestEqual(TEXT("control: nor does one that is not mad"), OnSane, 0.0f, 0.001f);
	TestEqual(TEXT("**a second hit in the same second adds nothing**"), TakenFrom(Other, [&] { HitIt(Struck); }), 0.0f, 0.001f);
	CataclysmTestWorld::RunClock(Scene.World, 1.0f);
	TestEqual(TEXT("control: one that is not mad passes nothing on"), TakenFrom(Other, [&] { HitIt(Sane); }), 0.0f, 0.001f);
	TestEqual(TEXT("**a second later it takes half again**"), TakenFrom(Other, [&] { HitIt(Struck); }), Hit * 0.5f, Hit * 0.002f);

	// "THIS IS NOT A HIT": the one that takes it passes nothing on, so the one struck loses the hit alone.
	CataclysmTestWorld::RunClock(Scene.World, 0.5f);
	for (ACataclysmEnemyCharacter* Each : {Struck, Other})
	{
		Calm(Each);
		Madden(Player, Each);
	}
	CataclysmTestWorld::RunClock(Scene.World, 0.6f);
	const float OnStruck = TakenFrom(Struck, [&] { HitIt(Struck); });
	TestEqual(TEXT("**and it is no hit: nothing comes back to the one struck**"), OnStruck, Hit, Hit * 0.001f);
	return true;
}

CATACLYSM_AVATAR_TEST(FCataclysmAvatarWithoutARollTest,
	"Cataclysm.AvatarTree.TheVoicesLookTooLongFirstGlanceAndSteadyVoiceMaddenWithoutARollAndABossFirst")
{
	using namespace CataclysmAvatarSpreadTest;
	const FAvatarScene Scene(*this);
	if (!Scene.bReady)
	{
		return false;
	}
	const FSingularityPlayer& Player = Scene.Player;
	ACataclysmEnemyCharacter* Common = StrikerAt(Scene.World, 2.0f, 0.0f);
	ACataclysmEnemyCharacter* Elite = StrikerAt(Scene.World, 9.9f, 0.0f, 1);
	ACataclysmEnemyCharacter* Boss = StrikerAt(Scene.World, 0.0f, 9.0f, BossRung);
	const auto CalmAll = [&]
	{
		for (ACataclysmEnemyCharacter* Each : {Common, Elite, Boss})
		{
			Calm(Each);
		}
	};
	const auto Step = [&] { UCataclysmRegeneration::ApplyStep(Player.Character, 0.1f, 100.0f); };

	// THE VOICES.
	Player.Take({{TheVoices, 1, 0}});
	Step();
	TestTrue(TEXT("**the strongest within 10 metres that can be maddened goes mad**"), IsMad(Elite) && !IsMad(Common));
	TestEqual(TEXT("control: without Broken Mind the Boss gains nothing"), StacksOf(Boss), 0);
	CalmAll();
	Scene.Wait(4.9f);
	Step();
	TestFalse(TEXT("control: not again after 4.9 seconds"), IsMad(Elite) || IsMad(Common));
	// THE 10 METRES REACH A BODY'S NEAR SIDE, as any area does, so its middle stands well outside.
	Elite->SetActorLocation(FVector(1150.0f, 0.0f, 0.0f));
	Scene.Wait(0.2f);
	Step();
	TestTrue(TEXT("**after 5 seconds again, and one 11.5 metres off is not chosen**"), IsMad(Common) && !IsMad(Elite));
	CalmAll();
	Player.Take({{TheVoices, 1, 0}, {BrokenMind, 1, 0}});
	Scene.Wait(5.1f);
	Step();
	TestEqual(TEXT("**with Broken Mind the Boss is chosen first and gains a stack**"), StacksOf(Boss), 1);
	TestFalse(TEXT("and nobody else"), IsMad(Common));

	// LOOK TOO LONG.
	CalmAll();
	Player.Take({{LookTooLong, 1, 0}});
	Strikes(Common, Player.Character);
	TestTrue(TEXT("**an enemy that hits you goes mad**"), IsMad(Common));
	Strikes(Elite, Player.Character);
	TestFalse(TEXT("**another within 3 seconds does not**"), IsMad(Elite));
	Scene.Wait(3.1f);
	Strikes(Elite, Player.Character);
	TestTrue(TEXT("one after them does"), IsMad(Elite));

	// FIRST GLANCE. One hit of a skill on three enemies, two of them never hit before.
	CalmAll();
	Player.Take({{At25, 1, 1}});
	ACataclysmEnemyCharacter* Weak = SingularityCreatureAt(Scene.World, 3.0f, 3.0f, 2, /*Health=*/1.0f);
	Player.Hit(Common, SingularityMelee);
	Player.Hit(Elite, SingularityMelee);
	Player.Hit(Weak, SingularityMelee);
	TestTrue(TEXT("set-up: the Legendary one dies"), UCataclysmSkillEffects::IsDead(Weak));
	Settle(Scene);
	TestTrue(TEXT("**the strongest that lives goes mad, though a stronger one died**"), IsMad(Elite) && !IsMad(Common));
	CalmAll();
	Player.Hit(Common, SingularityMelee);
	Player.Hit(Elite, SingularityMelee);
	Settle(Scene);
	TestFalse(TEXT("**hit once before, neither does**"), IsMad(Elite) || IsMad(Common));
	Player.Take({{At25, 1, 1}, {BrokenMind, 1, 0}});
	ACataclysmEnemyCharacter* NewOne = SingularityCreatureAt(Scene.World, 3.0f, 0.0f);
	Scene.Wait(1.1f);
	const int32 Held = StacksOf(Boss);
	Player.Hit(NewOne, SingularityMelee);
	Player.Hit(Boss, SingularityMelee);
	Settle(Scene);
	TestTrue(TEXT("**with Broken Mind a Boss among them is chosen first**"), StacksOf(Boss) == Held + 1 && !IsMad(NewOne));

	// STEADY VOICE, with the first node's 15% and a roll that always succeeds.
	{
		const CataclysmTestWorld::FScopedAilmentRoll AlwaysSucceeds(0.0f);
		CalmAll();
		Player.Take({{At25, 1, 2}, {TheFirstNode, 1, 0}});
		Player.Hit(Common, SingularityMelee);
		TestFalse(TEXT("**a hit maddens nobody by chance**"), IsMad(Common));
		Player.Hit(Elite, SingularityMelee);
		Settle(Scene);
		TestTrue(TEXT("**the strongest it strikes goes mad**"), IsMad(Elite) && !IsMad(Common));
		Player.Hit(Common, SingularityMelee);
		Settle(Scene);
		TestFalse(TEXT("**within 2 seconds no other hit maddens**"), IsMad(Common));
		CataclysmTestWorld::RunClock(Scene.World, 2.0f);
		Player.Hit(Common, SingularityMelee);
		Settle(Scene);
		TestTrue(TEXT("after them the next hit does"), IsMad(Common));
		CalmAll();
		Player.Take({{TheFirstNode, 1, 0}});
		Player.Hit(Common, SingularityMelee);
		TestTrue(TEXT("control: without the choice a hit maddens by chance"), IsMad(Common));
	}
	return true;
}

CATACLYSM_AVATAR_TEST(FCataclysmAvatarFolieTest,
	"Cataclysm.AvatarTree.FolieADeuxSetsTwoEnemiesOnEachOtherUntilOneDiesOrTenSecondsHavePassed")
{
	using namespace CataclysmAvatarSpreadTest;
	const FAvatarScene Scene(*this);
	if (!Scene.bReady)
	{
		return false;
	}
	const FSingularityPlayer& Player = Scene.Player;
	Player.Take({{At50, 1, 1}});
	// THE PLAYER IS NEARER TO BOTH THAN THEY ARE TO EACH OTHER.
	ACataclysmEnemyCharacter* First = StrikerAt(Scene.World, 3.0f, 0.0f);
	ACataclysmEnemyCharacter* Other = StrikerAt(Scene.World, 3.0f, 5.9f);
	ACataclysmEnemyCharacter* Third = SingularityCreatureAt(Scene.World, 3.0f, -7.0f);
	ACataclysmEnemyCharacter* Fourth = SingularityCreatureAt(Scene.World, 3.0f, -9.0f);
	Madden(Player, First);
	TestTrue(TEXT("**the nearest one within 6 metres goes mad with it**"), IsMad(Other) && !IsMad(Third));
	TestTrue(TEXT("**each attacks the other**"), ChoiceOf(First) == Other && ChoiceOf(Other) == First);
	UCataclysmTaunt::ApplyTaunt(Player.Character, First, 10.0f);
	TestTrue(TEXT("**and nobody else, not even one that taunts it**"), ChoiceOf(First) == Other);
	Madden(Player, Third);
	TestFalse(TEXT("**while the pair stands no second one is made**"), IsMad(Fourth));

	CataclysmTestWorld::RunClock(Scene.World, 9.5f);
	TestTrue(TEXT("**after 9.5 seconds they are still at it**"), ChoiceOf(First) == Other && ChoiceOf(Other) == First);
	TestFalse(TEXT("control: a madness outside the pair is over"), IsMad(Third));
	CataclysmTestWorld::RunClock(Scene.World, 1.0f);
	TestFalse(TEXT("**after 10 seconds both are themselves again**"), IsMad(First) || IsMad(Other));

	Calm(First);
	Calm(Other);
	Madden(Player, First);
	TestTrue(TEXT("a new pair can then be made"), IsMad(Other) && ChoiceOf(First) == Other);
	Other->GetAbilitySystemComponent()->SetNumericAttributeBase(NodeVital::GetHealthAttribute(), 1.0f);
	Strikes(First, Other);
	TestTrue(TEXT("set-up: one of them dies"), UCataclysmSkillEffects::IsDead(Other));
	TestFalse(TEXT("**and the other is itself again**"), IsMad(First));
	return true;
}

CATACLYSM_AVATAR_TEST(FCataclysmAvatarLaughingLastTest,
	"Cataclysm.AvatarTree.LaughingLastGivesEveryEnemyThatRefusesAMadnessStacksAndThreeAreEnough")
{
	using namespace CataclysmAvatarSpreadTest;
	const FAvatarScene Scene(*this);
	if (!Scene.bReady)
	{
		return false;
	}
	const FSingularityPlayer& Player = Scene.Player;
	ACataclysmEnemyCharacter* Common = StrikerAt(Scene.World, 5.0f, 0.0f);
	ACataclysmEnemyCharacter* Boss = StrikerAt(Scene.World, 5.0f, 6.0f, BossRung);
	const auto TakesFromItself = [](ACataclysmEnemyCharacter* Enemy)
	{
		return TakenFrom(Enemy, [Enemy] { UCataclysmMadness::NoteAttackConnects(Enemy, 100.0f); })
			/ Enemy->GetAbilitySystemComponent()->GetNumericAttribute(NodeVital::GetMaxHealthAttribute()) * 100.0f;
	};

	Player.Take({{BrokenMind, 1, 0}});
	Madden(Player, Common);
	Madden(Player, Common);
	TestEqual(TEXT("control: with Broken Mind alone an enemy that is no Boss gains none"), StacksOf(Common), 0);
	Calm(Common);

	Player.Take({{At200, 1, 2}});
	Common->SetAttackDamage(10000.0f);
	Boss->SetAttackDamage(10000.0f);
	Madden(Player, Common);
	TestEqual(TEXT("control: a madness that takes hold gives no stack"), StacksOf(Common), 0);
	Madden(Player, Common);
	Madden(Player, Boss);
	TestEqual(TEXT("**inside the 5 seconds an enemy gains one**"), StacksOf(Common), 1);
	TestEqual(TEXT("**and so does a Boss, without Broken Mind**"), StacksOf(Boss), 1);
	Scene.Wait(1.1f);
	Madden(Player, Common);
	Madden(Player, Boss);
	TestEqual(TEXT("two are not enough"), TakesFromItself(Common), 0.0f, 0.001f);
	Scene.Wait(1.1f);
	Madden(Player, Common);
	Madden(Player, Boss);
	TestTrue(TEXT("**the third uses them up**"), StacksOf(Common) == 0 && StacksOf(Boss) == 0);
	TestTrue(TEXT("**its next attack strikes itself, for more than 5% of its health**"), TakesFromItself(Common) > 5.5f);
	TestEqual(TEXT("**a Boss' for 5% at most**"), TakesFromItself(Boss), 5.0f, 0.01f);
	TestEqual(TEXT("control: the attack after it does not"), TakesFromItself(Common), 0.0f, 0.001f);
	return true;
}

#endif // WITH_AUTOMATION_TESTS
