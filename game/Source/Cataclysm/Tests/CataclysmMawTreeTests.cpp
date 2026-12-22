// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmDebuffs.h"
#include "AbilitySystem/CataclysmEating.h"
#include "Character/CataclysmClassStats.h"
#include "Character/CataclysmPlayerClassStats.h"
#include "GameplayTagsManager.h"
#include "Tests/CataclysmMawTestWorld.h"
#include "Tests/CataclysmSingularityTestPlayer.h"

/**
 * The Maw's passive tree, step 1 of 4 (2026-12-22): eating, the eating limit, the Fervour an enemy eaten pays, hunger, and
 * what each new pair of a stat and a condition does.
 *
 * ON THE TABLES' OWN ROWS, for a possessed level 100 player who took the node through `SetPassiveAllocation`, so a node whose
 * generated row is missing or wrong fails here and not only in a row check. The player and the creatures are those of the
 * Singularity's tests. Which rows the tree holds is `tools/tests/test_maw_tree_workbook_script.py`.
 */
namespace CataclysmMawTreeTest
{
	using namespace CataclysmSingularityNodeTest;

	const TCHAR* const MawFervour = TEXT("TheMaw_basic_spine_000");

	/** A creature two metres in front of the player with this share of its health left. A hit takes about 0.03% of it. */
	ACataclysmEnemyCharacter* MawPrey(UWorld* World, float HealthPercent, int32 Rung = 0, float Metres = 2.0f)
	{
		ACataclysmEnemyCharacter* Made = SingularityCreatureAt(World, Metres, 0.0f, Rung);
		Made->GetAbilitySystemComponent()->SetNumericAttributeBase(NodeVital::GetHealthAttribute(), 1000.0f * HealthPercent);
		return Made;
	}

	/** Whether one hit on such a creature eats it. The creature is taken away again. NO TIME PASSES. */
	bool MawEats(FAutomationTestBase& Test, UWorld* World, const FSingularityPlayer& Player, float HealthPercent, int32 Rung = 0,
				 float Metres = 2.0f)
	{
		ACataclysmEnemyCharacter* Prey = MawPrey(World, HealthPercent, Rung, Metres);
		Player.System->Eating.LastEatenAtSeconds = -1.0f;
		const FCataclysmDamageResult Landed = Player.Hit(Prey, SingularityMelee);
		Test.TestTrue(TEXT("set-up: the hit lands"), Landed.DealtToHealth > 0.0f);
		const bool bEaten = UCataclysmEating::SecondsSinceEaten(Player.System) == 0.0f;
		const bool bDead = UCataclysmSkillEffects::IsDead(Prey);
		Test.TestTrue(TEXT("what is eaten is dead"), bDead || !bEaten);
		Prey->Destroy();
		return bEaten;
	}

	float MawLimit(const FSingularityPlayer& Player) { return UCataclysmEating::LimitPercent(Player.System, nullptr); }
}

#define CATACLYSM_MAW_TEST(TestClass, TestName) \
	IMPLEMENT_SIMPLE_AUTOMATION_TEST(TestClass, TestName, \
		EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter) \
	bool TestClass::RunTest(const FString& Parameters)

/** A world, a player in it, and the end of the test when either is missing. */
#define CATACLYSM_MAW_PLAYER() \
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

// ---------------------------------------------------------------------------
// Eating
// ---------------------------------------------------------------------------

CATACLYSM_MAW_TEST(FCataclysmMawEatsTest, "Cataclysm.MawTree.AHitThatKillsOrLeavesBelowTheLimitWithinThreeMetresEats")
{
	using namespace CataclysmMawTreeTest;
	CATACLYSM_MAW_PLAYER();
	const int32 BossRung = ACataclysmEnemyCharacter::FirstBossRarityStep;

	Player.Take({});
	TestFalse(TEXT("control: without the node a creature left at 10% is not eaten"), MawEats(*this, World, Player, 10.0f));

	Player.Take({{MawFervour, 1, 0}});
	TestTrue(TEXT("**a creature left just below 15% is eaten**"), MawEats(*this, World, Player, 14.9f));
	TestFalse(TEXT("one left just above it is not"), MawEats(*this, World, Player, 15.3f));
	TestTrue(TEXT("**one the hit kills outright is**"), MawEats(*this, World, Player, 0.001f));

	// FROM THE CHARACTER, IN METRES.
	TestTrue(TEXT("at 2.95 metres"), MawEats(*this, World, Player, 10.0f, 0, 2.95f));
	TestFalse(TEXT("**not at 3.05 metres**"), MawEats(*this, World, Player, 10.0f, 0, 3.05f));
	TestFalse(TEXT("**nor one killed outright there**"), MawEats(*this, World, Player, 0.001f, 0, 3.05f));

	// WHO CANNOT BE EATEN.
	TestTrue(TEXT("a Herald can"), MawEats(*this, World, Player, 10.0f, 3));
	TestFalse(TEXT("**a Boss cannot**"), MawEats(*this, World, Player, 10.0f, BossRung));
	TestFalse(TEXT("**not even one the hit kills**"), MawEats(*this, World, Player, 0.001f, BossRung));
	ACataclysmEnemyCharacter* Unhurt = MawPrey(World, 5.0f);
	Unhurt->bCannotBeHurt = true;
	Player.System->Eating.LastEatenAtSeconds = -1.0f;
	Player.Hit(Unhurt, SingularityMelee);
	TestFalse(TEXT("**an enemy that takes no damage at that moment is not killed**"), UCataclysmSkillEffects::IsDead(Unhurt));
	TestTrue(TEXT("nor eaten"), UCataclysmEating::SecondsSinceEaten(Player.System) < 0.0f);
	Unhurt->Destroy();

	// AN ENERGY SHIELD THAT TAKES THE WHOLE HIT: what counts is what is left of the enemy's health.
	ACataclysmEnemyCharacter* Shielded = MawPrey(World, 10.0f);
	Shielded->GetAbilitySystemComponent()->SetNumericAttributeBase(NodeVital::GetMaxEnergyShieldAttribute(), 5000.0f);
	Shielded->GetAbilitySystemComponent()->SetNumericAttributeBase(NodeVital::GetEnergyShieldAttribute(), 5000.0f);
	const FCataclysmDamageResult OnTheShield = Player.Hit(Shielded, SingularityMelee);
	TestEqual(TEXT("set-up: the hit took nothing from its health"), OnTheShield.DealtToHealth, 0.0f, 0.001f);
	TestTrue(TEXT("**an enemy below the limit behind an energy shield is eaten**"), UCataclysmSkillEffects::IsDead(Shielded)
			 && UCataclysmEating::SecondsSinceEaten(Player.System) == 0.0f);
	return true;
}

CATACLYSM_MAW_TEST(FCataclysmMawNotAHitTest, "Cataclysm.MawTree.DamageOverTimeEatsNobody")
{
	using namespace CataclysmMawTreeTest;
	CATACLYSM_MAW_PLAYER();
	Player.Take({{MawFervour, 1, 0}});
	const FGameplayTag Burn = UGameplayTagsManager::Get().RequestGameplayTag(FName(TEXT("Status.DoT.Burn")), false);
	if (!TestTrue(TEXT("set-up: the burn's tag"), Burn.IsValid()))
	{
		return false;
	}

	ACataclysmEnemyCharacter* Low = MawPrey(World, 10.0f);
	ACataclysmEnemyCharacter* Dying = MawPrey(World, 0.001f);
	for (ACataclysmEnemyCharacter* Each : {Low, Dying})
	{
		TestTrue(TEXT("set-up: it burns"), UCataclysmSkillEffects::ApplyDamageOverTime(
			Player.Character, Each, 10.0f, 5.0f, Burn, /*bScalesWithInstigator=*/false));
	}
	CataclysmTestWorld::RunClock(World, 1.5f);
	TestTrue(TEXT("set-up: the burn took health from the first"), SingularityHealthOf(Low) < 10000.0f);
	TestFalse(TEXT("**which lives, below the limit as it is**"), UCataclysmSkillEffects::IsDead(Low));
	TestTrue(TEXT("set-up: and killed the second"), UCataclysmSkillEffects::IsDead(Dying));
	TestTrue(TEXT("**and nobody was eaten**"), UCataclysmEating::SecondsSinceEaten(Player.System) < 0.0f);
	TestEqual(TEXT("so no Fervour came"), Player.Fervour(), 0.0f, 0.001f);

	Player.Hit(Low, SingularityMelee);
	TestTrue(TEXT("control: a hit eats the first"), UCataclysmEating::SecondsSinceEaten(Player.System) == 0.0f);
	return true;
}

CATACLYSM_MAW_TEST(FCataclysmMawLimitTest, "Cataclysm.MawTree.EverythingAddsToOneLimitThatNeverPassesHalf")
{
	using namespace CataclysmMawTreeTest;
	CATACLYSM_MAW_PLAYER();

	Player.Take({});
	TestEqual(TEXT("control: no limit without the starting node"), MawLimit(Player), 0.0f, 0.001f);
	Player.Take({{MawFervour, 1, 0}});
	TestEqual(TEXT("15% with it"), MawLimit(Player), 15.0f, 0.001f);

	// BIGGER MOUTHFUL: "Your eating limit rises by 0.5% per point."
	Player.Take({{MawFervour, 1, 0}, {TEXT("TheMaw_basic_spine_007"), 8, 0}});
	TestEqual(TEXT("**Bigger Mouthful at 8 points: 4% more**"), MawLimit(Player), 19.0f, 0.001f);

	// BIGGER BITES: "Your eating limit rises by 1% for every 10 Fervour you hold, up to 10%."
	Player.Take({{MawFervour, 1, 0}, {TEXT("TheMaw_keystone_spine_001"), 1, 0}});
	Player.SetFervour(9.0f);
	TestEqual(TEXT("Bigger Bites: nothing at 9 Fervour"), MawLimit(Player), 15.0f, 0.001f);
	Player.SetFervour(35.0f);
	TestEqual(TEXT("**Bigger Bites: 3% at 35**"), MawLimit(Player), 18.0f, 0.001f);
	Player.Set(NodeResource::GetMaxClassResourceAttribute(), 200.0f);
	Player.SetFervour(200.0f);
	TestEqual(TEXT("**Bigger Bites: and 10% at 200, no more**"), MawLimit(Player), 25.0f, 0.001f);

	// SECOND HELPING: "Each enemy you eat raises your eating limit by 2%, up to 10%. This ends when you eat nothing for 3
	// seconds."
	Player.Take({{MawFervour, 1, 0}, {TEXT("TheMaw_keystone_a_kA"), 1, 0}});
	TestFalse(TEXT("Second Helping: 16% is too much at first"), MawEats(*this, World, Player, 16.0f));
	TestTrue(TEXT("set-up: one is eaten"), MawEats(*this, World, Player, 10.0f));
	TestEqual(TEXT("**Second Helping: 2% more after one**"), MawLimit(Player), 17.0f, 0.001f);
	TestTrue(TEXT("**so 16% is little enough now**"), MawEats(*this, World, Player, 16.0f));
	World->TimeSeconds += 2.9f;
	TestEqual(TEXT("4% more after two, 2.9 seconds later still"), MawLimit(Player), 19.0f, 0.001f);
	TestTrue(TEXT("set-up: a third is eaten"), MawEats(*this, World, Player, 10.0f));
	World->TimeSeconds += 2.9f;
	TestEqual(TEXT("**each one starts the 3 seconds again for all of it**"), MawLimit(Player), 21.0f, 0.001f);
	World->TimeSeconds += 0.2f;
	TestEqual(TEXT("**and it ends as a whole after 3 seconds without one**"), MawLimit(Player), 15.0f, 0.001f);
	for (int32 Index = 0; Index < 7; ++Index)
	{
		MawEats(*this, World, Player, 10.0f);
	}
	TestEqual(TEXT("**seven raise it by 10% and no more**"), MawLimit(Player), 25.0f, 0.001f);

	// STRETCHED NECK: "You can eat an enemy from 0.1 metres further away per point."
	Player.Take({{MawFervour, 1, 0}, {TEXT("TheMaw_basic_a_b0"), 8, 0}});
	TestTrue(TEXT("**Stretched Neck at 8 points: eaten at 3.75 metres**"), MawEats(*this, World, Player, 10.0f, 0, 3.75f));
	TestFalse(TEXT("and not at 3.85"), MawEats(*this, World, Player, 10.0f, 0, 3.85f));

	// THE VOID FIST'S APPETITE ADDS ITS 10% WHILE IT RUNS, and an enemy it kills is eaten.
	Player.Take({{MawFervour, 1, 0}});
	UCataclysmSelfBuffSkill* Appetite = SingularityAreaSkill<UCataclysmSelfBuffSkill>(
		Player, ECataclysmAbilitySlot::Support, TEXT("Duration=8; EveryBlow=1; KillsBelowPercent=10"), TEXT("Type.Buff"));
	if (!TestNotNull(TEXT("set-up: a buff that kills below a tenth"), Appetite)
		|| !TestTrue(TEXT("set-up: it runs"),
					 Player.System->TryActivateAbility(Appetite->GetCurrentAbilitySpecHandle(), false)))
	{
		return false;
	}
	TestEqual(TEXT("**Appetite: 25% while it runs**"), MawLimit(Player), 25.0f, 0.001f);
	TestTrue(TEXT("**so a creature left at 24% is eaten**"), MawEats(*this, World, Player, 24.0f));

	// AND THE WHOLE SUM STOPS AT 50%: 15, 4, 10 for the Fervour, 10 for the enemies eaten and 10 for Appetite are 49, so the
	// base is raised to pass it.
	TMap<FName, FCataclysmStatInputs> Lines;
	Lines.Add(FName(UCataclysmEating::LimitPercentStat)).Base = 45.0f;
	Player.System->SetStatInputs(MoveTemp(Lines));
	TestEqual(TEXT("**45% and Appetite's 10% are 50% together**"), MawLimit(Player), 50.0f, 0.001f);
	return true;
}

CATACLYSM_MAW_TEST(FCataclysmMawSkillKillsTest, "Cataclysm.MawTree.ASkillThatKillsWhatItLeavesLowEatsItWithinReach")
{
	using namespace CataclysmMawTreeTest;
	CATACLYSM_MAW_PLAYER();
	Player.Take({{MawFervour, 1, 0}});
	// AS THE VOID FIST'S SWALLOW, on a longer arm: "If the blow leaves it below 25% of its health, it dies".
	UCataclysmStrikeSkill* Swallow = SingularityAreaSkill<UCataclysmStrikeSkill>(
		Player, ECataclysmAbilitySlot::Ultimate, TEXT("Radius=6; Angle=60; MaxTargets=1; KillsBelowPercent=25"),
		TEXT("Type.Strike, Type.Melee"));
	if (!TestNotNull(TEXT("set-up: a blow that kills below a quarter"), Swallow))
	{
		return false;
	}
	ACataclysmEnemyCharacter* Near = MawPrey(World, 20.0f);
	Swallow->SwingOnce();
	TestTrue(TEXT("set-up: a creature left at 20% dies"), UCataclysmSkillEffects::IsDead(Near));
	TestTrue(TEXT("**and is eaten, though the eating limit is 15%**"),
			 UCataclysmEating::SecondsSinceEaten(Player.System) == 0.0f);
	TestEqual(TEXT("and pays its 4 Fervour"), Player.Fervour(), 4.0f, 0.001f);
	Near->Destroy();

	World->TimeSeconds += 10.0f;
	ACataclysmEnemyCharacter* Far = MawPrey(World, 20.0f, 0, 5.0f);
	Swallow->SwingOnce();
	TestTrue(TEXT("set-up: one at 5 metres dies too"), UCataclysmSkillEffects::IsDead(Far));
	TestTrue(TEXT("**and is not eaten**"), UCataclysmEating::SecondsSinceEaten(Player.System) > 9.0f);
	return true;
}

// ---------------------------------------------------------------------------
// Fervour
// ---------------------------------------------------------------------------

CATACLYSM_MAW_TEST(FCataclysmMawFervourTest, "Cataclysm.MawTree.AnEnemyEatenPaysByItsRarityAndAHitOnABossPaysThree")
{
	using namespace CataclysmMawTreeTest;
	CATACLYSM_MAW_PLAYER();
	Player.Set(NodeResource::GetMaxClassResourceAttribute(), 200.0f);

	/** What eating one of this rarity pays. */
	const auto Pays = [this, World, &Player](int32 Rung, float HealthPercent = 14.0f)
	{
		Player.SetFervour(0.0f);
		TestTrue(TEXT("set-up: it is eaten"), MawEats(*this, World, Player, HealthPercent, Rung));
		return Player.Fervour();
	};

	Player.Take({{MawFervour, 1, 0}});
	TestEqual(TEXT("**a Common enemy pays 4 Fervour**"), Pays(0), 4.0f, 0.001f);
	TestEqual(TEXT("**an Elite 8**"), Pays(1), 8.0f, 0.001f);
	TestEqual(TEXT("**a Legendary 12**"), Pays(2), 12.0f, 0.001f);
	TestEqual(TEXT("**a Herald 20**"), Pays(3), 20.0f, 0.001f);
	Player.SetFervour(0.0f);
	MawEats(*this, World, Player, 0.001f, 0, 5.0f);
	TestEqual(TEXT("control: one killed 5 metres away pays nothing"), Player.Fervour(), 0.0f, 0.001f);

	// "Your hits on a Boss generate 3 each, at most twice a second."
	World->TimeSeconds += 10.0f;
	ACataclysmEnemyCharacter* Boss = SingularityCreatureAt(World, 2.0f, 0.0f, ACataclysmEnemyCharacter::FirstBossRarityStep);
	Player.SetFervour(0.0f);
	Player.Hit(Boss, SingularityMelee);
	TestEqual(TEXT("**a hit on a Boss pays 3**"), Player.Fervour(), 3.0f, 0.001f);
	World->TimeSeconds += 0.4f;
	Player.Hit(Boss, SingularityMelee);
	TestEqual(TEXT("one 0.4 seconds later nothing"), Player.Fervour(), 3.0f, 0.001f);
	World->TimeSeconds += 0.2f;
	Player.Hit(Boss, SingularityMelee);
	TestEqual(TEXT("**one at 0.6 seconds 3 more**"), Player.Fervour(), 6.0f, 0.001f);
	Boss->Destroy();

	// WORTH THE TROUBLE: "Each Elite or stronger enemy you eat generates 1 more Fervour per point."
	Player.Take({{MawFervour, 1, 0}, {TEXT("TheMaw_basic_c_stem1"), 6, 0}});
	TestEqual(TEXT("Worth the Trouble: a Common enemy still pays 4"), Pays(0), 4.0f, 0.001f);
	TestEqual(TEXT("**Worth the Trouble at 6 points: an Elite pays 14**"), Pays(1), 14.0f, 0.001f);

	// THE SOUL COLLECTOR'S REAPER'S EDGE: "Your hits kill a non-Boss enemy below 15% health outright, and those kills give
	// double Fervour." An enemy it kills within reach is eaten, and what eating it pays is doubled with the rest.
	Player.Take({{MawFervour, 1, 0}, {TEXT("SoulCollector_capstone_100"), 1, 2}});
	World->TimeSeconds += 60.0f;
	TestEqual(TEXT("**Reaper's Edge: 8 for a Common enemy it kills**"), Pays(0), 8.0f, 0.001f);
	World->TimeSeconds += 60.0f;
	TestEqual(TEXT("control: 4 for one the hit itself killed"), Pays(0, 0.001f), 4.0f, 0.001f);
	return true;
}

CATACLYSM_MAW_TEST(FCataclysmMawHungerTest, "Cataclysm.MawTree.HungerTakesTwoFervourASecondInADungeonAndNowhereElse")
{
	using namespace CataclysmMawTreeTest;
	/** What a second of hunger takes from a player holding 50. */
	const auto HungerOf = [](const FSingularityPlayer& Who)
	{
		Who.SetFervour(50.0f);
		UCataclysmFervour::HungerStep(Who.System, 1.0f);
		return 50.0f - Who.Fervour();
	};
	{
		CATACLYSM_MAW_PLAYER();
		Player.Take({{MawFervour, 1, 0}});
		TestEqual(TEXT("**outside of a dungeon hunger takes nothing**"), HungerOf(Player), 0.0f, 0.001f);
	}

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	if (!TestTrue(TEXT("set-up: this one is a dungeon"), CataclysmMawTestWorld::MakeItADungeon(World)))
	{
		return false;
	}
	const FSingularityPlayer Player(World);
	if (!Player.IsReady(*this))
	{
		return false;
	}
	const auto Hunger = [&Player, HungerOf] { return HungerOf(Player); };
	Player.Take({{MawFervour, 1, 0}});
	TestEqual(TEXT("**in one it takes 2 a second**"), Hunger(), 2.0f, 0.001f);
	TestTrue(TEXT("set-up: an enemy is eaten"), MawEats(*this, World, Player, 10.0f));
	TestEqual(TEXT("and as much just after an enemy eaten"), Hunger(), 2.0f, 0.001f);
	Player.SetFervour(1.0f);
	UCataclysmFervour::HungerStep(Player.System, 1.0f);
	TestEqual(TEXT("never below nought"), Player.Fervour(), 0.0f, 0.001f);
	Player.Take({});
	TestEqual(TEXT("control: nothing without the starting node"), Hunger(), 0.0f, 0.001f);

	// USED TO HUNGER: "Hunger takes 0.1 less Fervour per second per point."
	Player.Take({{MawFervour, 1, 0}, {TEXT("TheMaw_basic_spine_009"), 6, 0}});
	TestEqual(TEXT("**Used to Hunger at 6 points: 1.4 a second**"), Hunger(), 1.4f, 0.001f);

	// "HUNGER IS A DECAY OF FERVOUR", so what other trees say of decay in general is said of it. STOKED (Ravager): "Your
	// Fervour starts to decay 1 second later per point", counted from the last enemy eaten.
	World->TimeSeconds += 60.0f;
	Player.Take({{MawFervour, 1, 0}, {TEXT("Ravager_basic_spine_009"), 6, 0}});
	TestTrue(TEXT("set-up: an enemy is eaten"), MawEats(*this, World, Player, 10.0f));
	World->TimeSeconds += 5.9f;
	TestEqual(TEXT("**Stoked at 6 points: nothing 5.9 seconds after an enemy eaten**"), Hunger(), 0.0f, 0.001f);
	World->TimeSeconds += 0.2f;
	TestEqual(TEXT("and 2 a second at 6.1"), Hunger(), 2.0f, 0.001f);

	// AND THE RAVAGER'S "your Fervour does not decay" while its condition holds is in the row check of
	// `test_apply_fervour_decay_rows.py`; BATTLE CRY's 0.2 less a point is the same subtraction as Used to Hunger's.
	Player.Take({{MawFervour, 1, 0}, {TEXT("Berserker_trunk_007"), 5, 0}});
	TestEqual(TEXT("**Battle Cry at 5 points: 1 a second less**"), Hunger(), 1.0f, 0.001f);
	return true;
}

// ---------------------------------------------------------------------------
// What an enemy eaten gives
// ---------------------------------------------------------------------------

CATACLYSM_MAW_TEST(FCataclysmMawGivesTest, "Cataclysm.MawTree.AnEnemyEatenGivesManaSpeedAndCooldownAsTheNodesSay")
{
	using namespace CataclysmMawTreeTest;
	CATACLYSM_MAW_PLAYER();

	// DRINK IT DOWN: "Each enemy you eat restores 0.5% of your maximum mana per point."
	Player.Take({{MawFervour, 1, 0}, {TEXT("TheMaw_basic_a_a2"), 8, 0}});
	const float MaxMana = Player.Get(NodeVital::GetMaxManaAttribute());
	Player.Set(NodeVital::GetManaAttribute(), MaxMana * 0.5f);
	TestFalse(TEXT("control: a kill out of reach"), MawEats(*this, World, Player, 0.001f, 0, 5.0f));
	TestEqual(TEXT("restores nothing"), Player.Get(NodeVital::GetManaAttribute()), MaxMana * 0.5f, 0.01f);
	TestTrue(TEXT("set-up: an enemy is eaten"), MawEats(*this, World, Player, 10.0f));
	TestEqual(TEXT("**Drink It Down at 8 points: 4% of maximum mana**"),
			  (Player.Get(NodeVital::GetManaAttribute()) - MaxMana * 0.5f) / MaxMana * 100.0f, 4.0f, 0.01f);

	// FLOOR SCRAPS: "Each enemy that dies within 5 metres of you restores 0.3% of your maximum health per point."
	Player.Take({{TEXT("TheMaw_basic_a_b2"), 8, 0}});
	Player.SetHealthShare(0.5f);
	const float HealthBefore = Player.Health();
	Player.Hit(MawPrey(World, 0.001f, 0, 6.0f), SingularityMelee);
	TestEqual(TEXT("control, Floor Scraps: nothing for a death 6 metres away"), Player.Health(), HealthBefore, 0.01f);
	Player.Hit(MawPrey(World, 0.001f, 0, 4.5f), SingularityMelee);
	TestEqual(TEXT("**Floor Scraps at 8 points: 2.4% of maximum health for one at 4.5**"),
			  (Player.Health() - HealthBefore) / Player.MaxHealth() * 100.0f, 2.4f, 0.01f);

	// EAGER HANDS: "Each enemy you eat takes 0.05 seconds per point off the remaining cooldown of your other skills."
	Player.Take({{MawFervour, 1, 0}, {TEXT("TheMaw_basic_a_c0"), 6, 0}});
	SingularityStartMovementCooldown(Player.System, 10.0f);
	Player.HitNamingItsTags(MawPrey(World, 10.0f), TEXT("Type.Melee, Slot.Heavy"));
	TestEqual(TEXT("**Eager Hands at 6 points: 0.3 seconds off the Movement skill for one the Heavy skill ate**"),
			  SingularityMovementCooldownOf(Player.System), 9.7f, 0.01f);
	Player.HitNamingItsTags(MawPrey(World, 10.0f), TEXT("Type.Melee, Slot.Movement"));
	TestEqual(TEXT("**and nothing for one the Movement skill itself ate**"), SingularityMovementCooldownOf(Player.System), 9.7f,
			  0.01f);

	// TOWARD THE NEXT: "+2% increased Movement Speed per point for 4 seconds after you eat an enemy." At once, with nobody
	// asking for it to be worked out again.
	World->TimeSeconds += 60.0f;
	Player.Take({{MawFervour, 1, 0}, {TEXT("TheMaw_basic_spine_002"), 6, 0}});
	Player.Character->RefreshMovementSpeed();
	const auto Walk = [&Player] { return Player.Character->GetCharacterMovement()->MaxWalkSpeed; };
	const float WalkBefore = Walk();
	TestTrue(TEXT("set-up: an enemy is eaten"), WalkBefore > 0.0f && MawEats(*this, World, Player, 10.0f));
	TestEqual(TEXT("**Toward the Next at 6 points: 12% faster**"), Walk() / WalkBefore, 1.12f, 0.001f);
	World->TimeSeconds += 4.1f;
	Player.Character->RefreshMovementSpeed();
	TestEqual(TEXT("and no more 4.1 seconds after it"), Walk() / WalkBefore, 1.0f, 0.001f);

	// QUICK JAWS: "+1% increased Attack Speed per point, and another +1% per point for 4 seconds after you eat an enemy."
	const auto AttackSpeed = [&Player]
	{
		return UCataclysmBasicAttack::AttackSpeedRatioFor(Player.System, FGameplayTagContainer(), Player.Character);
	};
	World->TimeSeconds += 60.0f;
	Player.Take({{MawFervour, 1, 0}});
	const float Without = AttackSpeed();
	Player.Take({{MawFervour, 1, 0}, {TEXT("TheMaw_basic_a_stem1"), 6, 0}});
	TestEqual(TEXT("**Quick Jaws at 6 points: 6% faster**"), AttackSpeed() - Without, 0.06f, 0.0005f);
	TestTrue(TEXT("set-up: an enemy is eaten"), MawEats(*this, World, Player, 10.0f));
	TestEqual(TEXT("**and 12% after an enemy eaten**"), AttackSpeed() - Without, 0.12f, 0.0005f);
	World->TimeSeconds += 4.1f;
	TestEqual(TEXT("and 6% again 4.1 seconds after it"), AttackSpeed() - Without, 0.06f, 0.0005f);
	return true;
}

// ---------------------------------------------------------------------------
// What the nodes add under a condition
// ---------------------------------------------------------------------------

CATACLYSM_MAW_TEST(FCataclysmMawConditionsTest, "Cataclysm.MawTree.EachNodeUnderAConditionAddsItsFigureThenAndOnlyThen")
{
	using namespace CataclysmMawTreeTest;
	CATACLYSM_MAW_PLAYER();
	const int32 BossRung = ACataclysmEnemyCharacter::FirstBossRarityStep;
	ACataclysmEnemyCharacter* Whole = MawPrey(World, 100.0f);
	ACataclysmEnemyCharacter* Low = MawPrey(World, 49.0f);
	ACataclysmEnemyCharacter* Elite = MawPrey(World, 100.0f, 1);
	ACataclysmEnemyCharacter* Boss = MawPrey(World, 100.0f, BossRung);
	ACataclysmEnemyCharacter* Held = MawPrey(World, 100.0f);
	TestTrue(TEXT("set-up: one is held in place"), UCataclysmSkillEffects::ApplyPin(Player.Character, Held, 1000.0f));

	/**
	 * What `Node` adds to a stat of 100, or to a flat one, against `Target` from `Metres` away. AN INCREASE OF 12% ON A HUNDRED
	 * AND A FLAT 12 READ THE SAME.
	 */
	const auto Adds = [&Player](const TCHAR* Stat, const AActor* Target, float Metres)
	{
		return Player.System->StatForSkill(FName(Stat), FGameplayTagContainer(), 0.0f, -1.0f, FCataclysmBlowContext(), -1.0f,
										   Metres, false, Target) - 100.0f;
	};
	const auto Hold = [&Player](const TCHAR* Node, int32 Points, const TCHAR* Stat)
	{
		Player.Take({{MawFervour, 1, 0}, {Node, Points, 0}});
		Player.KeepOnlyConditionalRowsOf({FName(Stat)}, /*Base=*/100.0f);
	};

	// AGAINST AN ENEMY: the figure against `On`, and nothing against `Off`.
	struct FAgainst
	{
		const TCHAR* Name;
		const TCHAR* Node;
		int32 Points;
		const TCHAR* Stat;
		float Figure;
		const AActor* On;
		const AActor* Off;
		float MetresOn = 2.0f;
		float MetresOff = 2.0f;
	};
	const TCHAR* const Attack = TEXT("attack_damage");
	const TCHAR* const Spell = TEXT("spell_damage");
	const TArray<FAgainst> Against = {
		{TEXT("Sharp Teeth"), TEXT("TheMaw_basic_spine_001"), 12, Attack, 12.0f, Low, Whole},
		{TEXT("Sharp Teeth, spells"), TEXT("TheMaw_basic_spine_001"), 12, Spell, 12.0f, Low, Whole},
		{TEXT("Smell of Blood"), TEXT("TheMaw_basic_a_stem0"), 8, Attack, 16.0f, Low, Whole},
		{TEXT("Smell of Blood, spells"), TEXT("TheMaw_basic_a_stem0"), 8, Spell, 16.0f, Low, Whole},
		{TEXT("Soft Spot"), TEXT("TheMaw_basic_a_a0"), 12, TEXT("crit_chance"), 18.0f, Low, Whole},
		{TEXT("Particular Taste"), TEXT("TheMaw_basic_spine_005"), 10, Attack, 10.0f, Elite, Whole},
		{TEXT("Particular Taste, spells"), TEXT("TheMaw_basic_spine_005"), 10, Spell, 10.0f, Elite, Whole},
		{TEXT("Bigger Prey"), TEXT("TheMaw_basic_c_stem0"), 6, Attack, 18.0f, Elite, Whole},
		{TEXT("Bigger Prey, spells"), TEXT("TheMaw_basic_c_stem0"), 6, Spell, 18.0f, Elite, Whole},
		{TEXT("Taste for Gold"), TEXT("TheMaw_basic_c_a0"), 10, TEXT("crit_chance"), 10.0f, Elite, Whole},
		{TEXT("Crack the Shell"), TEXT("TheMaw_basic_c_a1"), 8, TEXT("armor_penetration"), 24.0f, Elite, Whole},
		{TEXT("Never Too Big"), TEXT("TheMaw_basic_c_a2"), 8, Attack, 24.0f, Boss, Elite},
		{TEXT("Never Too Big, spells"), TEXT("TheMaw_basic_c_a2"), 8, Spell, 24.0f, Boss, Elite},
		{TEXT("Long Fight"), TEXT("TheMaw_basic_c_b1"), 8, TEXT("crit_multiplier"), 32.0f, Elite, Whole},
		{TEXT("Nowhere Quick"), TEXT("TheMaw_basic_c_c1"), 6, Attack, 18.0f, Held, Whole},
		{TEXT("Nowhere Quick, spells"), TEXT("TheMaw_basic_c_c1"), 6, Spell, 18.0f, Held, Whole},
		{TEXT("In Your Face"), TEXT("TheMaw_basic_a_b1"), 8, Attack, 16.0f, Whole, Whole, 2.9f, 3.1f},
		{TEXT("In Your Face, spells"), TEXT("TheMaw_basic_a_b1"), 8, Spell, 16.0f, Whole, Whole, 2.9f, 3.1f},
		{TEXT("Close Heat"), TEXT("TheMaw_basic_b_a2"), 8, Attack, 16.0f, Whole, Whole, 3.9f, 4.1f},
		{TEXT("Close Heat, spells"), TEXT("TheMaw_basic_b_a2"), 8, Spell, 16.0f, Whole, Whole, 3.9f, 4.1f},
	};
	for (const FAgainst& Each : Against)
	{
		Hold(Each.Node, Each.Points, Each.Stat);
		TestEqual(FString::Printf(TEXT("**%s adds %g under its condition**"), Each.Name, Each.Figure),
				  Adds(Each.Stat, Each.On, Each.MetresOn), Each.Figure, 0.01f);
		TestEqual(FString::Printf(TEXT("control, %s: nothing without it"), Each.Name),
				  Adds(Each.Stat, Each.Off, Each.MetresOff), 0.0f, 0.01f);
	}

	// "ENEMIES THAT CANNOT MOVE" are also those stunned and those knocked down.
	Hold(TEXT("TheMaw_basic_c_c1"), 6, Attack);
	ACataclysmEnemyCharacter* Stunned = MawPrey(World, 100.0f);
	ACataclysmEnemyCharacter* Down = MawPrey(World, 100.0f);
	TestTrue(TEXT("set-up: a stun"), UCataclysmSkillEffects::ApplyStun(Player.Character, Stunned, 5.0f, 0.0f, true));
	TestTrue(TEXT("set-up: a knockdown"), UCataclysmSkillEffects::ApplyKnockdown(Player.Character, Down, 5.0f, 0.0f, true));
	TestEqual(TEXT("**Nowhere Quick counts a stunned enemy**"), Adds(Attack, Stunned, 2.0f), 18.0f, 0.01f);
	TestEqual(TEXT("**and one on the ground**"), Adds(Attack, Down, 2.0f), 18.0f, 0.01f);

	// WHILE THE CHARACTER IS IN A STATE: nothing before `Begin`, the figure until just before the seconds are over, and
	// nothing after them.
	struct FAfter
	{
		const TCHAR* Name;
		const TCHAR* Node;
		int32 Points;
		const TCHAR* Stat;
		float Figure;
		TFunction<void()> Begin;
		float Seconds;
	};
	const auto Eat = [World, &Player](int32 Rung)
	{
		// BY THE CLOCK ITSELF: `KeepOnlyConditionalRowsOf` has taken the eating limit away.
		ACataclysmEnemyCharacter* Prey = MawPrey(World, 10.0f, Rung);
		UCataclysmEating::NoteEaten(Player.System, Prey);
		Prey->Destroy();
	};
	const auto Moved = [&Player] { Player.System->NoteMovementSkillUsed(); };
	const auto Struck = [&Player] { Player.System->NoteHitTaken(); };
	const TArray<FAfter> After = {
		{TEXT("Shaken Apart"), TEXT("TheMaw_basic_a_a1"), 10, TEXT("crit_multiplier"), 40.0f, [Eat] { Eat(0); }, 4.0f},
		{TEXT("Loud Eater"), TEXT("TheMaw_basic_c_c0"), 8, Attack, 16.0f, [Eat] { Eat(1); }, 6.0f},
		{TEXT("Loud Eater, spells"), TEXT("TheMaw_basic_c_c0"), 8, Spell, 16.0f, [Eat] { Eat(3); }, 6.0f},
		{TEXT("Landing Bite"), TEXT("TheMaw_basic_d_a1"), 8, Attack, 16.0f, Moved, 3.0f},
		{TEXT("Landing Bite, spells"), TEXT("TheMaw_basic_d_a1"), 8, Spell, 16.0f, Moved, 3.0f},
		{TEXT("Hard Landing"), TEXT("TheMaw_basic_d_a2"), 6, TEXT("damage_reduction"), 9.0f, Moved, 3.0f},
		{TEXT("Do Not Touch"), TEXT("TheMaw_basic_d_c0"), 6, Attack, 12.0f, Struck, 3.0f},
		{TEXT("Do Not Touch, spells"), TEXT("TheMaw_basic_d_c0"), 6, Spell, 12.0f, Struck, 3.0f},
		{TEXT("Locked Jaw"), TEXT("TheMaw_basic_c_b0"), 8, TEXT("attack_speed"), 8.0f,
		 [&Player] { Player.System->NoteStruckABoss(); }, 2.0f},
	};
	for (const FAfter& Each : After)
	{
		World->TimeSeconds += 60.0f;
		Hold(Each.Node, Each.Points, Each.Stat);
		TestEqual(FString::Printf(TEXT("control, %s: nothing before"), Each.Name), Adds(Each.Stat, nullptr, -1.0f), 0.0f, 0.01f);
		Each.Begin();
		World->TimeSeconds += Each.Seconds - 0.1f;
		TestEqual(FString::Printf(TEXT("**%s adds %g for its seconds**"), Each.Name, Each.Figure),
				  Adds(Each.Stat, nullptr, -1.0f), Each.Figure, 0.01f);
		World->TimeSeconds += 0.2f;
		TestEqual(FString::Printf(TEXT("control, %s: nothing after them"), Each.Name), Adds(Each.Stat, nullptr, -1.0f), 0.0f,
				  0.01f);
	}
	// AND LOUD EATER ONLY FOR AN ELITE OR STRONGER.
	World->TimeSeconds += 60.0f;
	Hold(TEXT("TheMaw_basic_c_c0"), 8, Attack);
	Eat(0);
	TestEqual(TEXT("**Loud Eater: nothing for a Common enemy eaten**"), Adds(Attack, nullptr, -1.0f), 0.0f, 0.01f);

	// GROWLING STOMACH: "+2% increased damage per point while you hold less than 30 Fervour."
	for (const TCHAR* Stat : {Attack, Spell})
	{
		Hold(TEXT("TheMaw_basic_d_stem2"), 8, Stat);
		Player.SetFervour(29.0f);
		TestEqual(TEXT("**Growling Stomach at 8 points: 16% at 29 Fervour**"), Adds(Stat, nullptr, -1.0f), 16.0f, 0.01f);
		Player.SetFervour(30.0f);
		TestEqual(TEXT("control: nothing at 30"), Adds(Stat, nullptr, -1.0f), 0.0f, 0.01f);
	}

	// RED TO THE WRISTS: "+0.5% Life Leech per point while an Elite or stronger enemy is within 15 metres of you."
	Hold(TEXT("TheMaw_basic_c_b2"), 8, TEXT("life_leech"));
	SingularityPlaceAt(Boss, 40.0f);
	SingularityPlaceAt(Elite, 14.0f);
	TestEqual(TEXT("**Red to the Wrists at 8 points: 4% with an Elite at 14 metres**"),
			  Adds(TEXT("life_leech"), nullptr, -1.0f), 4.0f, 0.01f);
	SingularityPlaceAt(Elite, 16.0f);
	TestEqual(TEXT("control: nothing with it at 16, and Common enemies near"), Adds(TEXT("life_leech"), nullptr, -1.0f), 0.0f,
			  0.01f);
	return true;
}

CATACLYSM_MAW_TEST(FCataclysmMawDefenceTest, "Cataclysm.MawTree.WhatAnEnemyDealsFallsByItsHealthItsRarityAndItsDistance")
{
	using namespace CataclysmMawTreeTest;
	CATACLYSM_MAW_PLAYER();
	ACataclysmEnemyCharacter* Whole = MawPrey(World, 51.0f);
	ACataclysmEnemyCharacter* Low = MawPrey(World, 49.0f);
	ACataclysmEnemyCharacter* Elite = MawPrey(World, 100.0f, 1);

	/** Hold one node with no other defence, so its rows under a condition are all that stands before the player's health. */
	const auto Hold = [&Player](const TCHAR* Node, int32 Points, const TCHAR* Stat)
	{
		Player.Take({{Node, Points, 0}});
		Player.KeepOnlyConditionalRowsOf({FName(Stat)});
		Player.Set(NodeCombat::GetArmorAttribute(), 0.0f);
		Player.Set(NodeCombat::GetEvasionAttribute(), 0.0f);
		Player.Set(NodeCombat::GetBlockChanceAttribute(), 0.0f);
		Player.Set(NodeCombat::GetDamageReductionAttribute(), 0.0f);
	};
	/** What a hit of 100 by `Attacker` takes from the player's health, as a share of 100. */
	const auto Taken = [&Player](AActor* Attacker)
	{
		Player.SetHealthShare(1.0f);
		FCataclysmHitDelivery Delivery;
		Delivery.bIsMelee = true;
		FCataclysmDamageResult Found;
		UCataclysmSkillEffects::ApplyDirectDamage(Attacker, Player.Character, 100.0f, Delivery, &Found);
		return Found.DealtToHealth / 100.0f;
	};

	// NO GETTING UP: "Enemies below 50% health deal 1.5% less damage to you per point."
	Player.Take({{TEXT("TheMaw_basic_a_stem2"), 6, 0}});
	Player.Set(NodeCombat::GetEvasionAttribute(), 0.0f);
	Player.Set(NodeCombat::GetBlockChanceAttribute(), 0.0f);
	const float FromWhole = Taken(Whole);
	TestTrue(TEXT("set-up: a hit lands"), FromWhole > 0.0f);
	TestEqual(TEXT("**No Getting Up at 6 points: an enemy at 49% deals 9% less than one at 51%**"), Taken(Low) / FromWhole,
			  0.91f, 0.001f);

	// WRESTLER: "+1% Damage Reduction per point against Elite and stronger enemies."
	Hold(TEXT("TheMaw_basic_c_stem2"), 6, TEXT("damage_reduction"));
	TestEqual(TEXT("control, Wrestler: a Common enemy"), Taken(Whole), 1.0f, 0.001f);
	TestEqual(TEXT("**Wrestler at 6 points: an Elite's hit takes 6% less**"), Taken(Elite), 0.94f, 0.001f);

	// COME CLOSER: "+1.5% Damage Reduction per point against enemies within 3 metres of you."
	Hold(TEXT("TheMaw_basic_d_c1"), 6, TEXT("damage_reduction"));
	SingularityPlaceAt(Whole, 3.2f);
	TestEqual(TEXT("control, Come Closer: an enemy 3.2 metres away"), Taken(Whole), 1.0f, 0.001f);
	SingularityPlaceAt(Whole, 2.8f);
	TestEqual(TEXT("**Come Closer at 6 points: one at 2.8 takes 9% less**"), Taken(Whole), 0.91f, 0.001f);

	// STRONG CONSTITUTION: "Harmful effects on you last 4% less long per point."
	Player.Take({});
	const float LastsWithout = UCataclysmDebuffs::DurationOn(Player.System, 10.0f);
	Player.Take({{TEXT("TheMaw_basic_b_c0"), 8, 0}});
	TestEqual(TEXT("**Strong Constitution at 8 points: 32% less long**"),
			  UCataclysmDebuffs::DurationOn(Player.System, 10.0f) / LastsWithout, 0.68f, 0.001f);
	return true;
}

// ---------------------------------------------------------------------------
// The class
// ---------------------------------------------------------------------------

CATACLYSM_MAW_TEST(FCataclysmMawClassTest, "Cataclysm.MawTree.TheClassStandsOnItsOwnFourStats")
{
	const UDataTable* Nodes = UCataclysmPassiveTree::LoadNodeTable();
	const UDataTable* Table = UCataclysmPlayerClassStats::LoadTable();
	if (!TestNotNull(TEXT("the passive node table loads"), Nodes)
		|| !TestNotNull(TEXT("the class stat table loads"), Table))
	{
		return false;
	}
	FCataclysmPassiveAllocation OnePoint;
	OnePoint.Add(FName(TEXT("TheMaw_basic_spine_000")), 1);
	const FString Class = UCataclysmPlayerClassStats::ClassFor(Nodes, OnePoint, FName(TEXT("Void")));
	TestEqual(TEXT("a point in its tree makes a character The Maw"), Class, FString(TEXT("The Maw")));

	struct FFigure
	{
		const TCHAR* Stat;
		float AtLevelOne;
		float AtLevelHundred;
	};
	for (const FFigure& Each : {FFigure{TEXT("max_health"), 125.0f, 1709.0f}, FFigure{TEXT("life_leech"), 1.0f, 2.98f},
								FFigure{TEXT("damage_reduction"), 2.0f, 4.97f}, FFigure{TEXT("movement_speed"), 4.3f, 4.3f}})
	{
		TestEqual(FString::Printf(TEXT("its %s at level 1"), Each.Stat),
				  UCataclysmClassStats::BaseFor(Table, Class, Each.Stat, 1), Each.AtLevelOne, 0.001f);
		TestEqual(FString::Printf(TEXT("its %s at level 100"), Each.Stat),
				  UCataclysmClassStats::BaseFor(Table, Class, Each.Stat, 100), Each.AtLevelHundred, 0.01f);
	}
	TestEqual(TEXT("control: its armor is the Default line's"), UCataclysmClassStats::BaseFor(Table, Class, TEXT("armor"), 100),
			  UCataclysmClassStats::BaseFor(Table, UCataclysmClassStats::DefaultClassName, TEXT("armor"), 100), 0.001f);
	return true;
}

#undef CATACLYSM_MAW_PLAYER
#undef CATACLYSM_MAW_TEST

#endif // WITH_AUTOMATION_TESTS
