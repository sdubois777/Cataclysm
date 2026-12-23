// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmBelly.h"
#include "AbilitySystem/CataclysmDebuffs.h"
#include "AbilitySystem/CataclysmDelayedDamage.h"
#include "AbilitySystem/CataclysmEating.h"
#include "AbilitySystem/CataclysmFear.h"
#include "AbilitySystem/CataclysmGameplayAbility.h"
#include "AbilitySystem/CataclysmMawPrey.h"
#include "AbilitySystem/CataclysmNova.h"
#include "AbilitySystem/CataclysmSkillTemplates.h"
#include "AbilitySystem/CataclysmTether.h"
#include "Character/CataclysmPsykerCharacter.h"
#include "Tests/CataclysmMawTestPlayer.h"

/**
 * The Maw's passive tree, step 3 of 4 (2026-12-22): the other keystones and choices. Large prey, movement and defence, and the
 * ways of eating that need no hit.
 *
 * On the tables' own rows, as `CataclysmMawTreeTests.cpp` says of itself.
 */
namespace CataclysmMawPreyTest
{
	using namespace CataclysmMawTestPlayer;

	constexpr int32 MawBossRung = ACataclysmEnemyCharacter::FirstBossRarityStep;

	int32 MawPreyMeals(const FSingularityPlayer& Player) { return UCataclysmBelly::MealsHeld(Player.System); }
	bool MawIsDead(const AActor* Who) { return UCataclysmSkillEffects::IsDead(Who); }

	void MawPreyFill(const FSingularityPlayer& Player, int32 Meals)
	{
		FCataclysmMeal Meal;
		Meal.SecondsLeft = 10.0f;
		Player.System->Belly.Meals.Init(Meal, Meals);
	}

	/** Exactly this much damage from one to the other, whole and never critical: a hit, or a moment of damage over time. */
	void MawBlow(AActor* From, AActor* To, float Damage, bool bTick = false)
	{
		FCataclysmHitDelivery Delivery;
		Delivery.bCannotBeMitigated = true;
		Delivery.bCannotBeEvaded = true;
		Delivery.bCannotCriticallyStrike = true;
		Delivery.bCannotBeRetaliatedAgainst = true;
		Delivery.bCarriesNoWeaponSubType = true;
		Delivery.bIsDamageOverTime = bTick;
		UCataclysmSkillEffects::ApplyDirectDamage(From, To, Damage, Delivery);
	}

	/** The share of the player's maximum health, in per cent, that a blow of `Percent` of it takes. */
	float MawLoses(const FSingularityPlayer& Player, AActor* From, float Percent, bool bTick = false)
	{
		Player.SetHealthShare(1.0f);
		MawBlow(From, Player.Character, Player.MaxHealth() * Percent / 100.0f, bTick);
		return 100.0f - 100.0f * Player.Health() / Player.MaxHealth();
	}

	float MawPreyWeapon(const FSingularityPlayer& Player)
	{
		return UCataclysmNova::AmountFromWeaponDamage(100.0f, UCataclysmSkillEffects::WeaponDamageOf(Player.System));
	}

	/** One step of the character's own clock, a quarter of a second later. */
	void MawStep(UWorld* World, const FSingularityPlayer& Player)
	{
		World->TimeSeconds += 0.25f;
		UCataclysmMawPrey::Step(Player.System);
	}
}

// ---------------------------------------------------------------------------
// Eating without a hit
// ---------------------------------------------------------------------------

CATACLYSM_MAW_TEST(FCataclysmMawPreyLongTongueTest, "Cataclysm.MawPrey.LongTongueEatsWhatASkillPullsAtAnyDistance")
{
	using namespace CataclysmMawPreyTest;
	CATACLYSM_MAW_PLAYER();
	// "An enemy that one of your skills is pulling is eaten as soon as it is below your eating limit, at any distance and without
	// a hit. A single pull counts for 1 second."
	Player.Take({{MawFervour, 1, 0}});
	ACataclysmEnemyCharacter* Control = MawPrey(World, 10.0f, 0, 15.0f);
	Player.Pull(Control);
	MawStep(World, Player);
	TestFalse(TEXT("control: without the keystone a pull eats nobody"), MawIsDead(Control));
	World->TimeSeconds += 60.0f;

	Player.Take({{MawFervour, 1, 0}, {TEXT("TheMaw_keystone_spine_003"), 1, 0}});
	UCataclysmSkillEffects::ApplyKnockback(Player.Character, Control, 100.0f);
	MawStep(World, Player);
	TestFalse(TEXT("control: nor does a push with it"), MawIsDead(Control));
	ACataclysmEnemyCharacter* Low = MawPrey(World, 14.0f, 0, 15.0f);
	TestTrue(TEXT("set-up: one 15 metres away is pulled"), Player.Pull(Low));
	CataclysmTestWorld::RunClock(World, 0.5f);
	TestTrue(TEXT("**one below the limit is eaten there, in play**"), MawIsDead(Low));
	TestEqual(TEXT("**and is a meal**"), MawPreyMeals(Player), 1);
	TestEqual(TEXT("**and pays its 4 Fervour**"), Player.Fervour(), 4.0f, 0.001f);

	// AS SOON AS IT IS BELOW THE LIMIT, WITHIN THE SECOND.
	ACataclysmEnemyCharacter* Whole = MawPrey(World, 50.0f, 0, -15.0f);
	const auto Leave = [](const ACataclysmEnemyCharacter* Who, float Percent)
	{ Who->GetAbilitySystemComponent()->SetNumericAttributeBase(NodeVital::GetHealthAttribute(), 1000.0f * Percent); };
	Player.Pull(Whole);
	MawStep(World, Player);
	TestFalse(TEXT("one above the limit lives"), MawIsDead(Whole));
	World->TimeSeconds += 0.9f;
	Leave(Whole, 10.0f);
	MawStep(World, Player);
	TestFalse(TEXT("**and more than a second after the pull it is not eaten**"), MawIsDead(Whole));
	Leave(Whole, 50.0f);
	Player.Pull(Whole);
	World->TimeSeconds += 0.5f;
	Leave(Whole, 10.0f);
	MawStep(World, Player);
	TestTrue(TEXT("**within it, it is, as soon as it is weak enough**"), MawIsDead(Whole));

	// GROUND THAT DRAWS ENEMIES IN PULLS THEM TOO.
	ACataclysmGroundZone* Well = ACataclysmGroundZone::SpawnPull(Player.Character, SingularityAreaPlace(0.0f, 20.0f), 500.0f, 5.0f,
																 100.0f, /*bSeen=*/false);
	ACataclysmEnemyCharacter* Drawn = SingularityCreatureAt(World, 3.0f, 20.0f);
	Leave(Drawn, 10.0f);
	if (TestNotNull(TEXT("set-up: a well"), Well))
	{
		Well->PullStep(0.1f);
		MawStep(World, Player);
		TestTrue(TEXT("**one that a well draws in is eaten**"), MawIsDead(Drawn));
	}
	// AND SO DOES THE LINE OF A TETHER WHILE IT DRAGS.
	ACataclysmEnemyCharacter* Tied = SingularityCreatureAt(World, 0.0f, -20.0f);
	ACataclysmEnemyCharacter* Other = SingularityCreatureAt(World, 0.0f, -23.0f);
	ACataclysmTether* Line = ACataclysmTether::Bind(Player.Character, {Tied, Other}, /*MaxSeparationCm=*/500.0f,
													/*DurationSeconds=*/8.0f, /*LineHalfWidthCm=*/50.0f);
	if (TestNotNull(TEXT("set-up: a line between two"), Line))
	{
		Leave(Tied, 10.0f);
		Line->Check();
		MawStep(World, Player);
		TestFalse(TEXT("one held by a line that drags nobody lives"), MawIsDead(Tied));
		Other->SetActorLocation(SingularityAreaPlace(0.0f, -35.0f));
		Line->Check();
		MawStep(World, Player);
		TestTrue(TEXT("**one that the line drags is eaten**"), MawIsDead(Tied));
	}
	// AND A BOSS NEVER.
	ACataclysmEnemyCharacter* Boss = MawPrey(World, 5.0f, MawBossRung, 6.0f);
	Player.Pull(Boss);
	MawStep(World, Player);
	TestFalse(TEXT("a Boss is not"), MawIsDead(Boss));
	return true;
}

CATACLYSM_MAW_TEST(FCataclysmMawPreyCarrionTest, "Cataclysm.MawPrey.CarrionEatsEveryDeathWithinFiveMetresButABoss")
{
	using namespace CataclysmMawPreyTest;
	CATACLYSM_MAW_PLAYER();
	// "You also eat every enemy that dies within 5 metres of you, whatever killed it. A Boss is never eaten."
	ACataclysmEnemyCharacter* Friend = SingularityCreatureAt(World, 0.0f, 20.0f);
	Friend->SetGenericTeamId(UCataclysmTeams::IdFor(ECataclysmTeam::Players));
	/** How many meals the death of one of this rarity, this far away and by this hand, leaves in the belly. */
	const auto Meals = [&](AActor* By, float Metres, int32 Rung = 0)
	{
		Player.System->Belly.Meals.Reset();
		ACataclysmEnemyCharacter* Dying = MawPrey(World, 0.001f, Rung, Metres);
		MawBlow(By, Dying, 1000.0f, /*bTick=*/true);
		TestTrue(TEXT("set-up: it dies"), MawIsDead(Dying));
		Dying->Destroy();
		return MawPreyMeals(Player);
	};
	Player.Take({{MawFervour, 1, 0}});
	TestEqual(TEXT("control: without the keystone nobody eats what damage over time killed"), Meals(Player.Character, 4.5f), 0);
	TestEqual(TEXT("control: nor what somebody else killed"), Meals(Friend, 4.5f), 0);

	Player.Take({{MawFervour, 1, 0}, {TEXT("TheMaw_keystone_a_kB"), 1, 0}});
	TestEqual(TEXT("**what the player's damage over time killed at 4.5 metres is eaten**"), Meals(Player.Character, 4.5f), 1);
	TestEqual(TEXT("and pays its Fervour once"), Player.Fervour(), 4.0f, 0.001f);
	TestEqual(TEXT("**and what somebody else killed there**"), Meals(Friend, 4.5f), 1);
	TestEqual(TEXT("not at 5.5 metres"), Meals(Player.Character, 5.5f), 0);
	TestEqual(TEXT("nor somebody else's"), Meals(Friend, 5.5f), 0);
	TestEqual(TEXT("**a Boss is not**"), Meals(Friend, 4.5f, MawBossRung), 0);
	Player.System->Belly.Meals.Reset();
	TestTrue(TEXT("set-up: a hit eats one"), MawEats(*this, World, Player, 0.001f));
	TestEqual(TEXT("**and it is one meal and not two**"), MawPreyMeals(Player), 1);
	return true;
}

CATACLYSM_MAW_TEST(FCataclysmMawPreyJawsFirstTest, "Cataclysm.MawPrey.JawsFirstEatsWhereTheMovementSkillEndsAtALimitFifteenHigher")
{
	using namespace CataclysmMawPreyTest;
	CATACLYSM_MAW_PLAYER();
	// "Where your Movement skill ends, you eat every enemy within 3 metres that is below your eating limit, without a hit. The
	// limit is 15% higher for this."
	ACataclysmEnemyCharacter* Low = MawPrey(World, 29.0f, 0, 2.5f);
	ACataclysmEnemyCharacter* AlsoLow = MawPrey(World, 5.0f, 3, -2.5f);
	ACataclysmEnemyCharacter* Above = SingularityCreatureAt(World, 0.0f, 2.5f);
	Above->GetAbilitySystemComponent()->SetNumericAttributeBase(NodeVital::GetHealthAttribute(), 31000.0f);
	ACataclysmEnemyCharacter* Far = MawPrey(World, 5.0f, 0, 3.5f);
	Player.Take({{MawFervour, 1, 0}});
	Player.System->NoteMovementSkillEnded();
	TestFalse(TEXT("control: without the keystone a Movement skill eats nobody"), MawIsDead(Low) || MawIsDead(AlsoLow));

	Player.Take({{MawFervour, 1, 0}, {TEXT("TheMaw_keystone_d_kA"), 1, 0}});
	Player.System->NoteMovementSkillEnded();
	TestTrue(TEXT("**one at 29% within 3 metres is eaten**"), MawIsDead(Low));
	TestTrue(TEXT("**and every other one**"), MawIsDead(AlsoLow));
	TestEqual(TEXT("two meals"), MawPreyMeals(Player), 2);
	TestFalse(TEXT("one at 31% is not"), MawIsDead(Above));
	TestFalse(TEXT("nor one at 3.5 metres"), MawIsDead(Far));
	TestEqual(TEXT("**and the limit of a hit is still 15%**"), MawLimit(Player), 15.0f, 0.001f);

	// NEVER ABOVE 50%, as every limit.
	TMap<FName, FCataclysmStatInputs> Lines;
	Lines.Add(FName(UCataclysmEating::LimitPercentStat)).Base = 45.0f;
	Lines.Add(FName(UCataclysmMawPrey::EatsWhereAMoveEndsStat)).Base = 3.0f;
	Player.System->SetStatInputs(MoveTemp(Lines));
	ACataclysmEnemyCharacter* AtHalf = MawPrey(World, 49.0f, 0, 2.5f);
	ACataclysmEnemyCharacter* AboveHalf = MawPrey(World, 51.0f, 0, -2.5f);
	Player.System->NoteMovementSkillEnded();
	TestTrue(TEXT("with a limit of 45% one at 49% is eaten"), MawIsDead(AtHalf));
	TestFalse(TEXT("**and one at 51% is not**"), MawIsDead(AboveHalf));
	return true;
}

CATACLYSM_MAW_TEST(FCataclysmMawPreyMouthTest, "Cataclysm.MawPrey.MouthInTheGroundEatsForTwoSecondsWhereAnAreaSkillStruck")
{
	using namespace CataclysmMawPreyTest;
	CATACLYSM_MAW_PLAYER();
	// "Where your area skills strike, a mouth opens for 2 seconds. You eat every enemy below your eating limit within 2 metres of
	// its centre, without a hit."
	const auto Strikes = [&](float Metres)
	{
		UCataclysmProjectileSkill* Skill = SingularityAimed(Player, SingularityFalls);
		return Skill && SingularityUseAt(Player, Skill, Metres);
	};
	Player.Take({{MawFervour, 1, 0}});
	ACataclysmEnemyCharacter* Low = MawPrey(World, 14.0f, 0, 11.5f);
	ACataclysmEnemyCharacter* Whole = MawPrey(World, 30.0f, 0, 9.0f);
	ACataclysmEnemyCharacter* Beside = MawPrey(World, 14.0f, 0, 12.8f);
	TestTrue(TEXT("set-up: an area skill strikes 10 metres away"), Strikes(10.0f));
	CataclysmTestWorld::RunClock(World, 0.5f);
	TestFalse(TEXT("control: without the choice it eats nobody so far away"), MawIsDead(Low));

	Player.Take({{MawFervour, 1, 0}, {TEXT("TheMaw_capstone_50"), 1, 2}});
	TestTrue(TEXT("set-up: and again with it"), Strikes(10.0f));
	CataclysmTestWorld::RunClock(World, 0.5f);
	TestTrue(TEXT("**one below the limit 1.5 metres from the centre is eaten**"), MawIsDead(Low));
	TestEqual(TEXT("and is a meal"), MawPreyMeals(Player), 1);
	TestFalse(TEXT("one above it is not"), MawIsDead(Whole));
	TestFalse(TEXT("nor one 2.8 metres from the centre, struck as it was"), MawIsDead(Beside));
	SingularityPlaceAt(Beside, 11.0f);
	CataclysmTestWorld::RunClock(World, 0.5f);
	TestTrue(TEXT("**and one that comes there later is**"), MawIsDead(Beside));
	CataclysmTestWorld::RunClock(World, 1.5f);
	ACataclysmEnemyCharacter* Late = MawPrey(World, 5.0f, 0, 10.5f);
	CataclysmTestWorld::RunClock(World, 0.5f);
	TestFalse(TEXT("**but not after two seconds**"), MawIsDead(Late));
	return true;
}

// ---------------------------------------------------------------------------
// What eating does besides
// ---------------------------------------------------------------------------

CATACLYSM_MAW_TEST(FCataclysmMawPreyFiveCoursesTest, "Cataclysm.MawPrey.FiveCoursesMakesEverySkillButTheUltimateReady")
{
	using namespace CataclysmMawPreyTest;
	CATACLYSM_MAW_PLAYER();
	// "Every fifth enemy you eat makes all your skills ready again, except your Ultimate."
	const FGameplayTag Movement = UCataclysmSkillSlots::CooldownTag(ECataclysmAbilitySlot::Movement);
	const FGameplayTag Heavy = UCataclysmSkillSlots::CooldownTag(ECataclysmAbilitySlot::Heavy);
	const FGameplayTag Ultimate = UCataclysmSkillSlots::CooldownTag(ECataclysmAbilitySlot::Ultimate);
	const auto Waits = [&Player](const FGameplayTag& Key) { return Player.System->HasMatchingGameplayTag(Key); };
	const auto Start = [&]
	{
		for (const FGameplayTag& Key : {Movement, Heavy, Ultimate})
		{
			UCataclysmGameplayAbility::ApplyCooldownEffect(Player.System, Key, 60.0f);
		}
	};
	const auto Eat = [&](int32 Enemies)
	{
		for (int32 Each = 0; Each < Enemies; ++Each)
		{
			TestTrue(TEXT("set-up: one is eaten"), MawEats(*this, World, Player, 10.0f));
		}
	};
	Player.Take({{MawFervour, 1, 0}});
	Start();
	Eat(5);
	TestTrue(TEXT("control: without the keystone five make nothing ready"), Waits(Movement) && Waits(Heavy));

	Player.Take({{MawFervour, 1, 0}, {TEXT("TheMaw_keystone_a_kC"), 1, 0}});
	Eat(4);
	TestTrue(TEXT("nor do four with it"), Waits(Movement) && Waits(Heavy));
	Eat(1);
	TestFalse(TEXT("**the fifth makes every skill ready**"), Waits(Movement) || Waits(Heavy));
	TestTrue(TEXT("**except the Ultimate**"), Waits(Ultimate));
	Start();
	Eat(4);
	TestTrue(TEXT("and the count begins again"), Waits(Movement));
	Eat(1);
	TestFalse(TEXT("**at the tenth they are ready again**"), Waits(Movement) || Waits(Heavy));
	return true;
}

CATACLYSM_MAW_TEST(FCataclysmMawPreyIronStomachTest, "Cataclysm.MawPrey.IronStomachRefusesForFiveSecondsTheEffectThatEatingRemoved")
{
	using namespace CataclysmMawPreyTest;
	using FEffects = UCataclysmSkillEffects;
	CATACLYSM_MAW_PLAYER();
	// "Each enemy you eat removes the harmful effect that has been on you longest, and you cannot suffer that effect again for 5
	// seconds."
	ACataclysmEnemyCharacter* Enemy = SingularityCreatureAt(World, 0.0f, 9.0f);
	const FGameplayTag Burn = FEffects::BurnTag();
	const FGameplayTag Cripple = UCataclysmDebuffs::CrippleTag();
	const auto Has = [&Player](const FGameplayTag& Effect) { return Player.System->HasMatchingGameplayTag(Effect); };
	const auto Burns = [&] { return FEffects::ApplyDamageOverTime(Enemy, Player.Character, 0.1f, 60.0f, Burn) && Has(Burn); };
	const auto Cripples = [&] { return FEffects::ApplyNamedEffect(Enemy, Player.Character, Cripple, 60.0f, 20.0f) && Has(Cripple); };
	const auto Both = [&]
	{
		const bool bBurns = Burns();
		World->TimeSeconds += 1.0f;
		return TestTrue(TEXT("set-up: a burn, and a second later a cripple"), bBurns && Cripples());
	};
	const auto Eat = [&] { TestTrue(TEXT("set-up: one is eaten"), MawEats(*this, World, Player, 10.0f)); };

	Player.Take({{MawFervour, 1, 0}});
	Both();
	Eat();
	TestTrue(TEXT("control: without the keystone both stay"), Has(Burn) && Has(Cripple));

	Player.Take({{MawFervour, 1, 0}, {TEXT("TheMaw_keystone_b_kC"), 1, 0}});
	Eat();
	TestFalse(TEXT("**eating removes the burn, which was there first**"), Has(Burn));
	TestTrue(TEXT("and leaves the cripple"), Has(Cripple));
	World->TimeSeconds += 4.5f;
	TestFalse(TEXT("**4.5 seconds later it cannot be laid again**"), Burns());
	World->TimeSeconds += 0.6f;
	TestTrue(TEXT("**and after 5 it can**"), Burns());

	// AND A FEAR, which every other rule here counts apart from the debuffs.
	FEffects::RemoveEffectsGranting(Player.Character, Burn);
	FEffects::RemoveEffectsGranting(Player.Character, Cripple);
	World->TimeSeconds += 60.0f;
	TestTrue(TEXT("set-up: the player is afraid"),
			 UCataclysmFear::ApplyFear(Enemy, Player.Character, 5.0f, Enemy->GetActorLocation()));
	TestFalse(TEXT("set-up: and can be frightened"), UCataclysmSkillTemplate::IsImmuneTo(Player.Character, TEXT("Fear")));
	Eat();
	TestFalse(TEXT("**eating ends the fear**"), UCataclysmFear::IsFeared(Player.Character));
	TestTrue(TEXT("**and another is refused**"), UCataclysmSkillTemplate::IsImmuneTo(Player.Character, TEXT("Fear")));
	World->TimeSeconds += 5.1f;
	TestFalse(TEXT("for 5 seconds"), UCataclysmSkillTemplate::IsImmuneTo(Player.Character, TEXT("Fear")));
	return true;
}

CATACLYSM_MAW_TEST(FCataclysmMawPreyTheyWatchedTest, "Cataclysm.MawPrey.TheyWatchedHoldsTheOthersForTwoSecondsWhenAnEliteIsEaten")
{
	using namespace CataclysmMawPreyTest;
	CATACLYSM_MAW_PLAYER();
	// "When you eat an Elite or stronger enemy, every other enemy within 8 metres is held for 2 seconds. A Boss is not."
	ACataclysmEnemyCharacter* Near = SingularityCreatureAt(World, 0.0f, 7.5f);
	ACataclysmEnemyCharacter* Far = SingularityCreatureAt(World, 0.0f, -8.5f);
	ACataclysmEnemyCharacter* Boss = SingularityCreatureAt(World, -5.0f, 0.0f, MawBossRung);
	const auto Held = [](const AActor* Who) { return UCataclysmSkillEffects::IsPinned(Who); };
	Player.Take({{MawFervour, 1, 0}});
	MawEats(*this, World, Player, 10.0f, 1);
	TestFalse(TEXT("control: without the keystone nobody is held"), Held(Near));

	Player.Take({{MawFervour, 1, 0}, {TEXT("TheMaw_keystone_c_kC"), 1, 0}});
	TestTrue(TEXT("set-up: a Common enemy is eaten"), MawEats(*this, World, Player, 10.0f));
	TestFalse(TEXT("which holds nobody"), Held(Near));
	TestTrue(TEXT("set-up: an Elite is eaten"), MawEats(*this, World, Player, 10.0f, 1));
	TestTrue(TEXT("**one 7.5 metres away is held**"), Held(Near));
	TestFalse(TEXT("one 8.5 metres away is not"), Held(Far));
	TestFalse(TEXT("**nor a Boss**"), Held(Boss));
	CataclysmTestWorld::RunClock(World, 1.8f);
	TestTrue(TEXT("it is held after 1.8 seconds"), Held(Near));
	CataclysmTestWorld::RunClock(World, 0.4f);
	TestFalse(TEXT("**and free after 2.2**"), Held(Near));
	return true;
}

// ---------------------------------------------------------------------------
// Large prey
// ---------------------------------------------------------------------------

CATACLYSM_MAW_TEST(FCataclysmMawPreyBiteThroughTest, "Cataclysm.MawPrey.BiteThroughCountsEachFivePercentOfABossAsAnEliteEaten")
{
	using namespace CataclysmMawPreyTest;
	CATACLYSM_MAW_PLAYER();
	// "Each time you have taken 5% of a Boss's maximum health, you bite a piece off it. That counts as eating an Elite."
	ACataclysmEnemyCharacter* Boss = SingularityCreatureAt(World, 6.0f, 0.0f, MawBossRung);
	const float Whole = Boss->GetAbilitySystemComponent()->GetNumericAttribute(NodeVital::GetMaxHealthAttribute());
	/** Take this per cent of the Boss's maximum health by damage over time, and answer the Fervour that came. */
	const auto Fervour = [&](AActor* From, float Percent)
	{
		Player.SetFervour(0.0f);
		Boss->GetAbilitySystemComponent()->SetNumericAttributeBase(NodeVital::GetHealthAttribute(), Whole);
		MawBlow(From, Boss, Whole * Percent / 100.0f, /*bTick=*/true);
		TestEqual(TEXT("set-up: it took that much"), 100.0f - 100.0f * SingularityHealthOf(Boss) / Whole, Percent, 0.01f);
		return Player.Fervour();
	};
	Player.Take({{MawFervour, 1, 0}});
	TestEqual(TEXT("control: without the keystone 5% of a Boss pays nothing"), Fervour(Player.Character, 5.0f), 0.0f, 0.001f);

	Player.Take({{MawFervour, 1, 0}, {TEXT("TheMaw_keystone_c_kA"), 1, 0}, {TEXT("TheMaw_keystone_spine_002"), 1, 0}});
	TestEqual(TEXT("4% pays nothing yet"), Fervour(Player.Character, 4.0f), 0.0f, 0.001f);
	TestEqual(TEXT("**and 1.1% more pays an Elite's 8 Fervour**"), Fervour(Player.Character, 1.1f), 8.0f, 0.001f);
	TestEqual(TEXT("**and is, as an Elite is with Rich Meat, two meals**"), MawPreyMeals(Player), 2);
	TestTrue(TEXT("**and the enemy counts as eaten**"), UCataclysmEating::SecondsSinceEaten(Player.System) == 0.0f);
	TestFalse(TEXT("while the Boss lives"), MawIsDead(Boss));
	TestEqual(TEXT("**15% at once are three pieces**"), Fervour(Player.Character, 15.0f), 24.0f, 0.001f);

	ACataclysmEnemyCharacter* Friend = SingularityCreatureAt(World, 0.0f, 20.0f);
	Friend->SetGenericTeamId(UCataclysmTeams::IdFor(ECataclysmTeam::Players));
	TestEqual(TEXT("what somebody else takes pays nothing"), Fervour(Friend, 20.0f), 0.0f, 0.001f);

	// AN ELITE IS NOT A BOSS, AND ONE BOSS HAS TWENTY PIECES.
	ACataclysmEnemyCharacter* Elite = SingularityCreatureAt(World, -6.0f, 0.0f, 1);
	Player.SetFervour(0.0f);
	MawBlow(Player.Character, Elite, 50000.0f, /*bTick=*/true);
	TestEqual(TEXT("half an Elite pays nothing"), Player.Fervour(), 0.0f, 0.001f);
	Fervour(Player.Character, 50.0f);
	TestEqual(TEXT("**of 100% together the last 30% pay six pieces**"), Fervour(Player.Character, 29.9f), 48.0f, 0.001f);
	TestEqual(TEXT("**and a Boss that has healed pays no more**"), Fervour(Player.Character, 50.0f), 0.0f, 0.001f);

	// HEALTH THAT IS NOT TAKEN PAYS NOTHING: the Psyker is held at 31% until it falls.
	FActorSpawnParameters Spawn;
	Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	ACataclysmPsykerCharacter* Psyker = World->SpawnActor<ACataclysmPsykerCharacter>(
		ACataclysmPsykerCharacter::StaticClass(), SingularityAreaPlace(0.0f, 8.0f), FRotator::ZeroRotator, Spawn);
	if (!TestNotNull(TEXT("set-up: the Psyker"), Psyker))
	{
		return false;
	}
	Psyker->SetGenericTeamId(UCataclysmTeams::IdFor(ECataclysmTeam::Monsters));
	Psyker->SetRarityStep(MawBossRung);
	Psyker->SetHealth(100000.0f);
	// ITS RARITY MULTIPLIES THE HEALTH IT IS GIVEN, so every figure is a share of what it has.
	const float Its = Psyker->GetAbilitySystemComponent()->GetNumericAttribute(NodeVital::GetMaxHealthAttribute());
	Player.SetFervour(0.0f);
	MawBlow(Player.Character, Psyker, Its * 0.051f, /*bTick=*/true);
	TestEqual(TEXT("control: 5.1% of the Psyker is a piece"), Player.Fervour(), 8.0f, 0.001f);
	Psyker->GetAbilitySystemComponent()->SetNumericAttributeBase(NodeVital::GetHealthAttribute(), Its * 0.31f);
	TestEqual(TEXT("set-up: at 31% it is held there"), Psyker->HealthItCannotFallBelow(), Its * 0.31f, Its * 0.0001f);
	Player.SetFervour(0.0f);
	MawBlow(Player.Character, Psyker, Its * 0.2f, /*bTick=*/true);
	TestEqual(TEXT("set-up: and loses nothing"), SingularityHealthOf(Psyker), Its * 0.31f, Its * 0.0001f);
	TestEqual(TEXT("**so no piece is bitten off it**"), Player.Fervour(), 0.0f, 0.001f);

	// A PIECE BITTEN OFF INSIDE A HIT LEAVES THE HIT'S RESULT AS IT WAS, though a full belly digests for it and Bile strikes too.
	Player.Take({{MawFervour, 1, 0}, {TEXT("TheMaw_keystone_c_kA"), 1, 0}, {TEXT("TheMaw_keystone_b_kA"), 1, 0}});
	const CataclysmTestWorld::FScopedCritRoll Critical(0.0f);
	ACataclysmEnemyCharacter* Close = SingularityCreatureAt(World, 0.0f, -3.0f, MawBossRung, /*Health=*/10000.0f);
	MawBlow(Player.Character, Close,
			Close->GetAbilitySystemComponent()->GetNumericAttribute(NodeVital::GetMaxHealthAttribute()) * 0.0499f, /*bTick=*/true);
	World->TimeSeconds += 1.0f;
	MawPreyFill(Player, UCataclysmBelly::MostMeals);
	const float Before = SingularityHealthOf(Close);
	const FCataclysmDamageResult OfTheHit = Player.Hit(Close, SingularityMelee);
	TestTrue(TEXT("set-up: the hit bites a piece off, and the meal it pushes out is digested"),
			 UCataclysmBelly::SecondsSinceDigested(Player.System) == 0.0f);
	TestTrue(TEXT("**the hit is still a critical strike to whoever dealt it**"), OfTheHit.bWasCritical);
	TestEqual(TEXT("**and Bile's half of weapon damage is beside its figure and not in its place**"),
			  Before - SingularityHealthOf(Close) - OfTheHit.DealtToHealth, MawPreyWeapon(Player) * 0.5f, MawPreyWeapon(Player) * 0.02f);
	return true;
}

CATACLYSM_MAW_TEST(FCataclysmMawPreyGnawTest, "Cataclysm.MawPrey.GnawTakesThreePercentOfLargePreyOnceASecond")
{
	using namespace CataclysmMawPreyTest;
	CATACLYSM_MAW_PLAYER();
	const CataclysmTestWorld::FScopedCritRoll NoCritical(99.0f);
	// "Your hits on an Elite or stronger enemy within 3 metres also take 3% of its maximum health, up to 100% of your weapon
	// damage, at most once a second."
	const float Weapon = MawPreyWeapon(Player);
	/** What one hit takes, with nothing of the keystone waiting. */
	const auto Takes = [&](ACataclysmEnemyCharacter* Who)
	{
		World->TimeSeconds += 1.1f;
		const float Before = SingularityHealthOf(Who);
		Player.Hit(Who, SingularityMelee);
		return Before - SingularityHealthOf(Who);
	};
	ACataclysmEnemyCharacter* Elite = SingularityCreatureAt(World, 2.0f, 0.0f, 1);
	ACataclysmEnemyCharacter* Small = SingularityCreatureAt(World, 0.0f, 2.0f, 1, /*Health=*/Weapon * 8.0f);
	ACataclysmEnemyCharacter* Boss = SingularityCreatureAt(World, 0.0f, -2.0f, MawBossRung);
	ACataclysmEnemyCharacter* Common = SingularityCreatureAt(World, -2.0f, 0.0f);
	ACataclysmEnemyCharacter* Far = SingularityCreatureAt(World, 3.2f, 0.0f, 1);
	Player.Take({{MawFervour, 1, 0}});
	const float Plain = Takes(Elite);
	const float PlainOnABoss = Takes(Boss);
	TestTrue(TEXT("set-up: a hit takes health"), Plain > 0.0f && PlainOnABoss > 0.0f);

	Player.Take({{MawFervour, 1, 0}, {TEXT("TheMaw_keystone_c_kB"), 1, 0}});
	TestEqual(TEXT("**an Elite with much health loses the whole weapon damage more**"), Takes(Elite) - Plain, Weapon, Weapon * 0.02f);
	TestEqual(TEXT("**one with less loses 3% of its maximum health more**"), Takes(Small) - Plain,
			  Small->GetAbilitySystemComponent()->GetNumericAttribute(NodeVital::GetMaxHealthAttribute()) * 0.03f, Weapon * 0.02f);
	TestEqual(TEXT("**and a Boss as an Elite**"), Takes(Boss) - PlainOnABoss, Weapon, Weapon * 0.02f);
	TestEqual(TEXT("a Common enemy nothing more"), Takes(Common), Plain, Weapon * 0.02f);
	TestEqual(TEXT("nor one 3.2 metres away"), Takes(Far), Plain, Weapon * 0.02f);
	World->TimeSeconds += 1.1f;
	TestEqual(TEXT("**and the hit's own result is the hit's, not this damage's**"), Player.Hit(Elite, SingularityMelee).DealtToHealth,
			  Plain, Weapon * 0.02f);
	Takes(Elite);
	World->TimeSeconds -= 1.0f;
	const float Again = Takes(Elite);
	TestEqual(TEXT("**a second hit within the second takes nothing more**"), Again, Plain, Weapon * 0.02f);
	{
		// THE HIT ITSELF IS CUT AS WELL, so both together are 80% of what both were.
		const FMawWithered Cursed(Player);
		TestEqual(TEXT("**80% under Withered Touch**"), Takes(Elite), (Plain + Weapon) * 0.8f, Weapon * 0.02f);
	}

	// ONE THAT THE HIT EATS IS EATEN AND NOT KILLED BY THIS.
	World->TimeSeconds += 5.0f;
	TestTrue(TEXT("**an Elite with 0.01% left is eaten**"), MawEats(*this, World, Player, 0.01f, 1));
	return true;
}

CATACLYSM_MAW_TEST(FCataclysmMawPreyBiteOffMoreTest, "Cataclysm.MawPrey.BiteOffMoreSpendsAFullBarAndEatsAnEliteWhateverItsHealth")
{
	using namespace CataclysmMawPreyTest;
	CATACLYSM_MAW_PLAYER();
	const CataclysmTestWorld::FScopedCritRoll NoCritical(99.0f);
	// "At full Fervour your next hit on an Elite or stronger enemy within 3 metres spends all your Fervour and eats that enemy,
	// whatever its health. A Boss takes 1,000% of your weapon damage instead."
	const float Full = Player.Get(NodeResource::GetMaxClassResourceAttribute());
	Player.Take({{MawFervour, 1, 0}});
	Player.SetFervour(Full);
	TestFalse(TEXT("control: without the choice a full bar eats no healthy Elite"), MawEats(*this, World, Player, 90.0f, 1));

	Player.Take({{MawFervour, 1, 0}, {TEXT("TheMaw_capstone_100"), 1, 2}});
	Player.SetFervour(Full - 1.0f);
	TestFalse(TEXT("nor with it below a full bar"), MawEats(*this, World, Player, 90.0f, 1));
	TestEqual(TEXT("which spends nothing"), Player.Fervour(), Full - 1.0f, 0.001f);
	Player.SetFervour(Full);
	TestEqual(TEXT("**the screen says that the bite is ready**"), UCataclysmMawPrey::DisplayLine(Player.System),
			  FString(TEXT("Bite ready")));
	TestFalse(TEXT("a Common enemy is not eaten"), MawEats(*this, World, Player, 90.0f));
	TestFalse(TEXT("nor an Elite 3.2 metres away"), MawEats(*this, World, Player, 90.0f, 1, 3.2f));
	TestEqual(TEXT("**and neither takes the bar**"), Player.Fervour(), Full, 0.001f);
	TestTrue(TEXT("**an Elite at 90% is eaten**"), MawEats(*this, World, Player, 90.0f, 1));
	TestEqual(TEXT("**and the whole bar is spent, before the 8 of the Elite come**"), Player.Fervour(), 8.0f, 0.001f);
	TestFalse(TEXT("**the next one is not eaten**"), MawEats(*this, World, Player, 90.0f, 1));

	// HUNGER TAKES FROM A FULL BAR AT ONCE, so it stays ready until a hit uses it.
	Player.SetFervour(Full);
	Player.SetFervour(Full - 5.0f);
	TestTrue(TEXT("**a bar that was full and lost a little since is enough**"), MawEats(*this, World, Player, 90.0f, 3));

	// A BOSS.
	ACataclysmEnemyCharacter* Boss = SingularityCreatureAt(World, 0.0f, 2.0f, MawBossRung);
	const auto Takes = [&]
	{
		World->TimeSeconds += 1.0f;
		const float Before = SingularityHealthOf(Boss);
		Player.Hit(Boss, SingularityMelee);
		return (Before - SingularityHealthOf(Boss)) / MawPreyWeapon(Player);
	};
	Player.SetFervour(0.0f);
	const float Plain = Takes();
	Player.SetFervour(Full);
	TestEqual(TEXT("**a Boss takes 1,000% of weapon damage more**"), Takes() - Plain, 10.0f, 0.2f);
	TestTrue(TEXT("**and the bar is spent, but for the 3 of striking a Boss**"), Player.Fervour() <= 3.001f);
	TestEqual(TEXT("and the next hit takes what a hit takes"), Takes(), Plain, 0.02f);
	{
		const FMawWithered Cursed(Player);
		Player.SetFervour(Full);
		TestEqual(TEXT("**80% of all of it under Withered Touch**"), Takes(), (Plain + 10.0f) * 0.8f, 0.2f);
	}

	// BERSERKING SPENDS THE SAME BAR, FOR ONE ATTACK: the bite is paid for in that attack, and not in one after it.
	Boss->Destroy();
	Player.Take({{MawFervour, 1, 0}, {TEXT("TheMaw_capstone_100"), 1, 2}, {TEXT("Berserker_trunk_009"), 1, 0}});
	UCataclysmStrikeSkill* Swing = SingularityAreaSkill<UCataclysmStrikeSkill>(
		Player, ECataclysmAbilitySlot::Heavy, TEXT("Radius=4; Angle=60; MaxTargets=1"), TEXT("Type.Strike, Type.Melee, Slot.Heavy"));
	if (!TestNotNull(TEXT("set-up: a melee attack"), Swing))
	{
		return false;
	}
	const auto Swings = [&](int32 Rung)
	{
		ACataclysmEnemyCharacter* Struck = SingularityCreatureAt(World, 2.0f, 0.0f, Rung);
		Player.SetFervour(Full);
		Player.System->SetBerserkingArmed(true);
		Swing->SwingOnce();
		TestFalse(TEXT("set-up: Berserking spent the bar"), Player.System->IsBerserkingArmed());
		const bool bDied = MawIsDead(Struck);
		Struck->Destroy();
		return bDied;
	};
	TestTrue(TEXT("**an attack that spends the bar on Berserking eats the Elite it strikes**"), Swings(1));
	TestFalse(TEXT("set-up: one that strikes a Common enemy eats nobody"), Swings(0));
	TestTrue(TEXT("**after it the screen says nothing of a bite**"), UCataclysmMawPrey::DisplayLine(Player.System).IsEmpty());
	TestFalse(TEXT("**and the next hit on an Elite eats nobody**"), MawEats(*this, World, Player, 90.0f, 1));
	return true;
}

// ---------------------------------------------------------------------------
// Movement and defence
// ---------------------------------------------------------------------------

CATACLYSM_MAW_TEST(FCataclysmMawPreyLeanTest, "Cataclysm.MawPrey.LeanWalksThroughEnemiesAndIsNotSlowedWhileTheBellyIsEmpty")
{
	using namespace CataclysmMawPreyTest;
	CATACLYSM_MAW_PLAYER();
	// "While your belly is empty you pass through enemies, and nothing can lower your Movement Speed."
	ACataclysmPlayerCharacter* Who = Player.Character;
	const auto Pass = [World] { CataclysmTestWorld::RunClock(World, 0.5f); };
	const auto Walk = [Who] { return Who->GetCharacterMovement()->MaxWalkSpeed; };
	Player.Take({{MawFervour, 1, 0}});
	Pass();
	TestFalse(TEXT("control: without the keystone enemies are in the way"), Who->MovesThroughHostiles());

	Player.Take({{MawFervour, 1, 0}, {TEXT("TheMaw_keystone_d_kB"), 1, 0}});
	Pass();
	const float Free = Walk();
	TestTrue(TEXT("**with an empty belly the player walks through them**"), Who->MovesThroughHostiles());
	Who->SetMovesThroughHostiles(true);
	Who->SetMovesThroughHostiles(false);
	TestTrue(TEXT("**and still does after a Movement skill that does so too**"), Who->MovesThroughHostiles());
	ACataclysmEnemyCharacter* Enemy = SingularityCreatureAt(World, 0.0f, 9.0f);
	TestTrue(TEXT("set-up: the player is crippled"), UCataclysmSkillEffects::ApplyNamedEffect(
				 Enemy, Who, UCataclysmDebuffs::CrippleTag(), 60.0f, 30.0f));
	Pass();
	TestEqual(TEXT("**which does not slow it**"), Walk(), Free, 0.01f);

	// WITH A MEAL IT ENDS, but not in the middle of an enemy.
	MawPreyFill(Player, 1);
	SingularityPlaceAt(Enemy, 0.0f);
	Pass();
	TestTrue(TEXT("**with a meal, and an enemy where the player stands, it walks out first**"), Who->MovesThroughHostiles());
	TestTrue(TEXT("**and is slowed**"), Walk() < Free * 0.95f);
	SingularityPlaceAt(Enemy, 5.0f);
	Pass();
	TestFalse(TEXT("**and then enemies are in the way again**"), Who->MovesThroughHostiles());
	Player.System->Belly.Meals.Reset();
	Pass();
	TestTrue(TEXT("and with an empty belly not"), Who->MovesThroughHostiles());
	Player.System->ClearWhatDeathEnds();
	TestFalse(TEXT("death ends it"), Who->MovesThroughHostiles());
	return true;
}

CATACLYSM_MAW_TEST(FCataclysmMawPreyEatTheHandTest, "Cataclysm.MawPrey.EatTheHandEatsWhoHitsItAndTheHitDoesNothing")
{
	using namespace CataclysmMawPreyTest;
	CATACLYSM_MAW_PLAYER();
	// "When an enemy below your eating limit hits you from within 3 metres, the hit does nothing and you eat that enemy."
	ACataclysmEnemyCharacter* Low = MawPrey(World, 14.0f, 0, 2.5f);
	Player.Take({{MawFervour, 1, 0}});
	TestEqual(TEXT("control: without the keystone the hit takes its 5%"), MawLoses(Player, Low, 5.0f), 5.0f, 0.05f);
	TestFalse(TEXT("and whoever struck lives"), MawIsDead(Low));

	Player.Take({{MawFervour, 1, 0}, {TEXT("TheMaw_keystone_d_kC"), 1, 0}});
	TestEqual(TEXT("a moment of its damage over time takes its 5%"), MawLoses(Player, Low, 5.0f, /*bTick=*/true), 5.0f, 0.05f);
	TestFalse(TEXT("and eats nobody"), MawIsDead(Low));
	SingularityPlaceAt(Low, 3.3f);
	TestEqual(TEXT("so does a hit from 3.3 metres"), MawLoses(Player, Low, 5.0f), 5.0f, 0.05f);
	SingularityPlaceAt(Low, 2.5f);
	ACataclysmEnemyCharacter* Whole = MawPrey(World, 30.0f, 0, -2.5f);
	TestEqual(TEXT("and a hit by one above the limit"), MawLoses(Player, Whole, 5.0f), 5.0f, 0.05f);
	TestEqual(TEXT("**a hit by one below it within 3 metres takes nothing**"), MawLoses(Player, Low, 5.0f), 0.0f, 0.001f);
	TestTrue(TEXT("**and that enemy is eaten**"), MawIsDead(Low) && MawPreyMeals(Player) == 1);

	// NOR DOES ANYTHING ELSE THAT HIT LAYS, which a creature's attack lays after its damage and in the same moment.
	TestFalse(TEXT("**its stun does nothing**"),
			  UCataclysmSkillEffects::ApplyStun(Low, Player.Character, 1.0f, /*DamageDealt=*/0.0f, /*bStunIsDesigned=*/true));
	TestFalse(TEXT("**nor its knockdown**"),
			  UCataclysmSkillEffects::ApplyKnockdown(Low, Player.Character, 1.0f, 0.0f, /*bKnockdownIsDesigned=*/true));
	TestFalse(TEXT("**nor its shove**"), UCataclysmSkillEffects::ApplyKnockback(Low, Player.Character, 300.0f));
	TestFalse(TEXT("**nor its Weaken**"),
			  UCataclysmSkillEffects::ApplyTagForDuration(Low, Player.Character, UCataclysmDebuffs::WeakenTag(), 3.0f));
	TestTrue(TEXT("control: another enemy's Weaken in the same moment is laid"),
			 UCataclysmSkillEffects::ApplyTagForDuration(Whole, Player.Character, UCataclysmDebuffs::WeakenTag(), 3.0f));
	return true;
}

CATACLYSM_MAW_TEST(FCataclysmMawPreySomethingInTheWayTest, "Cataclysm.MawPrey.SomethingInTheWayLosesAMealInsteadOfALargeHit")
{
	using namespace CataclysmMawPreyTest;
	CATACLYSM_MAW_PLAYER();
	// "A hit that would take more than 10% of your maximum health destroys your newest meal instead and does nothing to you, at
	// most once every 4 seconds."
	ACataclysmEnemyCharacter* Enemy = SingularityCreatureAt(World, 2.0f, 0.0f);
	Player.Take({{MawFervour, 1, 0}});
	MawPreyFill(Player, 2);
	TestEqual(TEXT("control: without the choice a hit of 20% takes 20%"), MawLoses(Player, Enemy, 20.0f), 20.0f, 0.05f);

	Player.Take({{MawFervour, 1, 0}, {TEXT("TheMaw_capstone_50"), 1, 1}});
	Player.System->Belly.Meals.Reset();
	TestEqual(TEXT("with an empty belly too"), MawLoses(Player, Enemy, 20.0f), 20.0f, 0.05f);
	MawPreyFill(Player, 3);
	Player.System->Belly.Meals[2].SecondsLeft = 9.5f;
	TestEqual(TEXT("a hit of 9% takes 9%"), MawLoses(Player, Enemy, 9.0f), 9.0f, 0.05f);
	TestEqual(TEXT("and no meal"), MawPreyMeals(Player), 3);
	TestEqual(TEXT("**a hit of 20% does nothing**"), MawLoses(Player, Enemy, 20.0f), 0.0f, 0.001f);
	TestTrue(TEXT("**and costs the newest meal**"), MawPreyMeals(Player) == 2 && Player.System->Belly.Meals[1].SecondsLeft == 10.0f);
	TestTrue(TEXT("which is not digested"), UCataclysmBelly::SecondsSinceDigested(Player.System) < 0.0f);
	World->TimeSeconds += 3.9f;
	TestEqual(TEXT("**within 4 seconds another takes its 20%**"), MawLoses(Player, Enemy, 20.0f), 20.0f, 0.05f);
	World->TimeSeconds += 0.2f;
	TestEqual(TEXT("**and after them nothing**"), MawLoses(Player, Enemy, 20.0f), 0.0f, 0.001f);
	TestEqual(TEXT("for the next meal"), MawPreyMeals(Player), 1);
	TestFalse(TEXT("**and its shove does nothing to the player either**"),
			  UCataclysmSkillEffects::ApplyKnockback(Enemy, Player.Character, 300.0f));
	World->TimeSeconds += 0.1f;
	TestTrue(TEXT("control: a shove of a later moment does"), UCataclysmSkillEffects::ApplyKnockback(Enemy, Player.Character, 300.0f));
	return true;
}

CATACLYSM_MAW_TEST(FCataclysmMawPreySwallowedPainTest, "Cataclysm.MawPrey.SwallowedPainTakesHalfOfAHitOverFourSecondsUntilAnEnemyIsEaten")
{
	using namespace CataclysmMawPreyTest;
	CATACLYSM_MAW_PLAYER();
	// "Half of the damage of each hit you take is taken from your health over 4 seconds instead of at once. Each enemy you eat
	// removes what is left of it."
	ACataclysmEnemyCharacter* Enemy = SingularityCreatureAt(World, 5.0f, 0.0f);
	const auto Owed = [&Player] { return 100.0f * Player.System->DelayedDamageOwed() / Player.MaxHealth(); };
	const auto LostOver = [&](int32 Quarters)
	{
		const float Before = Player.Health();
		for (int32 Each = 0; Each < Quarters; ++Each)
		{
			World->TimeSeconds += 0.25f;
			UCataclysmDelayedDamage::DrainStep(Player.Character);
		}
		return 100.0f * (Before - Player.Health()) / Player.MaxHealth();
	};
	Player.Take({{MawFervour, 1, 0}});
	TestEqual(TEXT("control: without the choice a hit of 20% takes 20% at once"), MawLoses(Player, Enemy, 20.0f), 20.0f, 0.05f);

	Player.Take({{MawFervour, 1, 0}, {TEXT("TheMaw_capstone_100"), 1, 3}});
	TestEqual(TEXT("a moment of damage over time too"), MawLoses(Player, Enemy, 20.0f, /*bTick=*/true), 20.0f, 0.05f);
	TestEqual(TEXT("**a hit of 20% takes 10% at once**"), MawLoses(Player, Enemy, 20.0f), 10.0f, 0.05f);
	TestEqual(TEXT("**and owes 10%**"), Owed(), 10.0f, 0.05f);
	TestEqual(TEXT("**half of that is taken in 2 seconds**"), LostOver(8), 5.0f, 0.05f);
	TestEqual(TEXT("**and all of it in 4**"), LostOver(8), 5.0f, 0.05f);
	TestEqual(TEXT("and then nothing"), LostOver(4), 0.0f, 0.001f);

	MawLoses(Player, Enemy, 20.0f);
	Player.System->HoldDelayedDamage(Player.MaxHealth() * 0.03f, 4.0f);
	TestTrue(TEXT("set-up: an enemy is eaten"), MawEats(*this, World, Player, 10.0f));
	TestEqual(TEXT("**eating removes what is left of it, and not what another rule put off**"), Owed(), 3.0f, 0.05f);
	return true;
}

#endif // WITH_AUTOMATION_TESTS
