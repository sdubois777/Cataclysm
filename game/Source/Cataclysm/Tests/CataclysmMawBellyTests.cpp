// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmBelly.h"
#include "AbilitySystem/CataclysmEating.h"
#include "AbilitySystem/CataclysmFervour.h"
#include "AbilitySystem/CataclysmNova.h"
#include "Character/CataclysmOneOnOneArena.h"
#include "Tests/CataclysmMawTestPlayer.h"
#include "Tests/CataclysmMawTestWorld.h"

/**
 * The Maw's passive tree, step 2 of 4 (2026-12-22): the belly. How many meals an enemy eaten becomes and how long they stay, what
 * a meal digested pays, what the meals held add, and the seven choices that count, digest, spit or go without them.
 *
 * On the tables' own rows, as `CataclysmMawTreeTests.cpp` says of itself.
 */
namespace CataclysmMawBellyTest
{
	using namespace CataclysmMawTestPlayer;

	/** Put this many meals in the belly, the same as each other, with ten seconds left. */
	void MawFill(const FSingularityPlayer& Player, int32 Meals, bool bOfAnElite = false)
	{
		FCataclysmMeal Meal;
		Meal.SecondsLeft = 10.0f;
		Meal.bOfAnElite = bOfAnElite;
		Player.System->Belly.Meals.Init(Meal, Meals);
	}

	int32 MawMeals(const FSingularityPlayer& Player) { return UCataclysmBelly::MealsHeld(Player.System); }
	bool MawJustDigested(const FSingularityPlayer& Player) { return UCataclysmBelly::SecondsSinceDigested(Player.System) == 0.0f; }

	/** The player's weapon damage, as an attack that is not a hit deals it. */
	float MawWeapon(const FSingularityPlayer& Player)
	{
		return UCataclysmNova::AmountFromWeaponDamage(100.0f, UCataclysmSkillEffects::WeaponDamageOf(Player.System));
	}

	/** A skill of this slot begins, as `ACataclysmPlayerCharacter::OnSkillWasUsed` announces it. */
	void MawUses(const FSingularityPlayer& Player, const TCHAR* Slot)
	{
		const FGameplayTagContainer Tags = UCataclysmSkillShapes::TagsFromCell(Slot);
		Player.System->ActOnSkillUse(FName(TEXT("Test Skill")), &Tags, FVector::ZeroVector, /*bBasicAttack=*/false,
									 /*bHasCooldown=*/true);
	}

	/** The share of the player's weapon damage `Do` takes from `Who`. */
	template <typename TDo>
	float MawTakes(const FSingularityPlayer& Player, const ACataclysmEnemyCharacter* Who, TDo&& Do)
	{
		const float Before = SingularityHealthOf(Who);
		Do();
		return (Before - SingularityHealthOf(Who)) / MawWeapon(Player);
	}
}

// ---------------------------------------------------------------------------
// The meals
// ---------------------------------------------------------------------------

CATACLYSM_MAW_TEST(FCataclysmMawBellyMealsTest, "Cataclysm.MawBelly.AnEnemyEatenIsAMealForTenSecondsAndTheOldestOfElevenGoes")
{
	using namespace CataclysmMawBellyTest;
	CATACLYSM_MAW_PLAYER();
	const auto Pass = [&Player](float Seconds) { return UCataclysmBelly::Step(Player.System, Seconds); };

	Player.Take({});
	TestEqual(TEXT("control: a character without the starting node shows no belly"), UCataclysmBelly::DisplayLine(Player.System),
			  FString());
	Player.Take({{MawFervour, 1, 0}});
	TestEqual(TEXT("an empty one is shown as empty"), UCataclysmBelly::DisplayLine(Player.System), FString(TEXT("Belly: 0 of 10")));

	TestTrue(TEXT("set-up: an enemy is eaten"), MawEats(*this, World, Player, 10.0f));
	TestEqual(TEXT("**an enemy eaten is one meal**"), MawMeals(Player), 1);
	MawEats(*this, World, Player, 0.001f, 0, 5.0f);
	TestEqual(TEXT("control: one killed out of reach is none"), MawMeals(Player), 1);
	Pass(4.0f);
	TestTrue(TEXT("set-up: and another four seconds later"), MawEats(*this, World, Player, 10.0f));
	TestEqual(TEXT("**the line on screen counts them and says when the next is digested**"),
			  UCataclysmBelly::DisplayLine(Player.System), FString(TEXT("Belly: 2 of 10, next digested in 6.0 s")));
	TestEqual(TEXT("nothing is digested after 9.75 seconds"), Pass(5.75f), 0);
	TestEqual(TEXT("**the first is digested after ten**"), Pass(0.25f), 1);
	TestEqual(TEXT("**and the second stays, with a time of its own**"), MawMeals(Player), 1);
	TestEqual(TEXT("until its own ten are over"), Pass(4.0f), 1);
	TestEqual(TEXT("and the belly is empty"), MawMeals(Player), 0);

	// "THERE IS ROOM FOR 10 MEALS. When there is no room, the oldest is digested at once."
	World->TimeSeconds += 60.0f;
	for (int32 Index = 0; Index < 10; ++Index)
	{
		MawEats(*this, World, Player, 10.0f);
	}
	TestEqual(TEXT("ten find room"), MawMeals(Player), 10);
	TestFalse(TEXT("and nothing was digested for them"), MawJustDigested(Player));
	Player.System->Belly.Meals[0].SecondsLeft = 1.0f;
	MawEats(*this, World, Player, 10.0f);
	TestEqual(TEXT("**an eleventh leaves ten**"), MawMeals(Player), 10);
	TestTrue(TEXT("**for the oldest was digested at once**"),
			 MawJustDigested(Player) && Player.System->Belly.Meals[0].SecondsLeft > 9.0f);

	// THE GAME'S OWN CLOCK DOES IT, and not only a call from a test.
	Player.System->Belly.Meals.Reset();
	MawEats(*this, World, Player, 10.0f);
	CataclysmTestWorld::RunClock(World, 9.0f);
	TestEqual(TEXT("in play a meal is there after nine seconds"), MawMeals(Player), 1);
	CataclysmTestWorld::RunClock(World, 1.5f);
	TestEqual(TEXT("**and gone after ten and a half**"), MawMeals(Player), 0);

	// DYING EMPTIES IT, and digests nothing.
	World->TimeSeconds += 60.0f;
	MawFill(Player, 3);
	Player.System->ClearWhatDeathEnds();
	TestEqual(TEXT("**death takes the meals**"), MawMeals(Player), 0);
	TestTrue(TEXT("and digests none of them"), UCataclysmBelly::SecondsSinceDigested(Player.System) < 0.0f);
	return true;
}

CATACLYSM_MAW_TEST(FCataclysmMawBellyNodesTest, "Cataclysm.MawBelly.RichMeatLyingHeavyFastStomachAndSlowStomachChangeTheMeals")
{
	using namespace CataclysmMawBellyTest;
	CATACLYSM_MAW_PLAYER();
	/** How many meals one of this rarity becomes. */
	const auto Becomes = [this, World, &Player](int32 Rung)
	{
		Player.System->Belly.Meals.Reset();
		TestTrue(TEXT("set-up: it is eaten"), MawEats(*this, World, Player, 10.0f, Rung));
		return MawMeals(Player);
	};
	const auto Seconds = [Becomes, &Player] { return Becomes(0) == 1 ? Player.System->Belly.Meals[0].SecondsLeft : -1.0f; };

	Player.Take({{MawFervour, 1, 0}});
	TestEqual(TEXT("control: a Herald is one meal"), Becomes(3), 1);
	TestEqual(TEXT("and lasts ten seconds"), Player.System->Belly.Meals[0].SecondsLeft, 10.0f, 0.001f);

	// RICH MEAT: "An Elite you eat becomes 2 separate meals in your belly, a Legendary 3 and a Herald 5."
	Player.Take({{MawFervour, 1, 0}, {TEXT("TheMaw_keystone_spine_002"), 1, 0}});
	TestEqual(TEXT("Rich Meat: a Common enemy is still 1"), Becomes(0), 1);
	TestEqual(TEXT("**Rich Meat: an Elite is 2**"), Becomes(1), 2);
	TestEqual(TEXT("**Rich Meat: a Legendary 3**"), Becomes(2), 3);
	TestEqual(TEXT("**Rich Meat: a Herald 5**"), Becomes(3), 5);

	// LYING HEAVY: "Meals stay in your belly 0.5 seconds longer per point."
	Player.Take({{MawFervour, 1, 0}, {TEXT("TheMaw_basic_b_b1"), 8, 0}});
	TestEqual(TEXT("**Lying Heavy at 8 points: 14 seconds**"), Seconds(), 14.0f, 0.001f);

	// FAST STOMACH: "Meals last 3 seconds instead of 10". With Lying Heavy its 4 come on top.
	Player.Take({{MawFervour, 1, 0}, {TEXT("TheMaw_capstone_50"), 1, 3}});
	TestEqual(TEXT("**Fast Stomach: 3 seconds**"), Seconds(), 3.0f, 0.001f);
	Player.Take({{MawFervour, 1, 0}, {TEXT("TheMaw_capstone_50"), 1, 3}, {TEXT("TheMaw_basic_b_b1"), 8, 0}});
	TestEqual(TEXT("Fast Stomach and Lying Heavy: 7"), Seconds(), 7.0f, 0.001f);

	// SLOW STOMACH: "The time of your meals runs only while an enemy is within 10 metres of you."
	Player.Take({{MawFervour, 1, 0}, {TEXT("TheMaw_keystone_b_kB"), 1, 0}});
	MawFill(Player, 1);
	ACataclysmEnemyCharacter* Near = SingularityCreatureAt(World, 10.5f, 0.0f);
	UCataclysmBelly::Step(Player.System, 60.0f);
	TestEqual(TEXT("**Slow Stomach: a minute with nobody within 10 metres takes nothing**"),
			  MawMeals(Player) == 1 ? Player.System->Belly.Meals[0].SecondsLeft : -1.0f, 10.0f, 0.001f);
	SingularityPlaceAt(Near, 9.5f);
	UCataclysmBelly::Step(Player.System, 4.0f);
	TestEqual(TEXT("**and with one at 9.5 metres the time runs**"),
			  MawMeals(Player) == 1 ? Player.System->Belly.Meals[0].SecondsLeft : -1.0f, 6.0f, 0.001f);
	return true;
}

// ---------------------------------------------------------------------------
// What a meal digested pays
// ---------------------------------------------------------------------------

CATACLYSM_MAW_TEST(FCataclysmMawBellyDigestTest, "Cataclysm.MawBelly.EachMealDigestedPaysHealthFervourAndDamageAsTheNodesSay")
{
	using namespace CataclysmMawBellyTest;
	CATACLYSM_MAW_PLAYER();
	const CataclysmTestWorld::FScopedCritRoll NoCritical(99.0f);
	const auto Digests = [&Player](int32 Meals)
	{
		MawFill(Player, Meals);
		UCataclysmBelly::DigestOldest(Player.System, Meals);
	};

	// WARM MEAL: "Each meal you digest restores 0.25% of your maximum health per point."
	Player.Take({{MawFervour, 1, 0}, {TEXT("TheMaw_basic_spine_008"), 8, 0}});
	Player.SetHealthShare(0.5f);
	Digests(3);
	TestEqual(TEXT("**Warm Meal at 8 points: 6% of maximum health for three meals**"), Player.Health() / Player.MaxHealth(), 0.56f,
			  0.0005f);

	// DOWN TO THE BONE: "Each meal you digest generates 0.25 Fervour per point."
	Player.Take({{MawFervour, 1, 0}, {TEXT("TheMaw_basic_b_a1"), 8, 0}});
	Digests(3);
	TestEqual(TEXT("**Down to the Bone at 8 points: 6 Fervour for three meals**"), Player.Fervour(), 6.0f, 0.001f);

	// A MEAL TAKEN OUT IS NOT DIGESTED.
	Player.SetFervour(0.0f);
	MawFill(Player, 1);
	FCataclysmMeal Out;
	TestTrue(TEXT("set-up: the newest meal is taken out"), UCataclysmBelly::TakeNewest(Player.System, Out));
	TestEqual(TEXT("**which pays nothing**"), Player.Fervour(), 0.0f, 0.001f);

	// BILE: "Each meal you digest deals 50% of your weapon damage to every enemy within 4 metres of you. This is not a hit."
	Player.Take({{MawFervour, 1, 0}, {TEXT("TheMaw_keystone_b_kA"), 1, 0}});
	ACataclysmEnemyCharacter* Near = SingularityCreatureAt(World, 3.5f, 0.0f);
	ACataclysmEnemyCharacter* Far = SingularityCreatureAt(World, 0.0f, 4.5f);
	const float FarBefore = SingularityHealthOf(Far);
	TestEqual(TEXT("**Bile: 100% of weapon damage for two meals**"), MawTakes(Player, Near, [&] { Digests(2); }), 1.0f, 0.02f);
	TestEqual(TEXT("and nothing at 4.5 metres"), SingularityHealthOf(Far), FarBefore);
	{
		const FMawWithered Cursed(Player);
		TestEqual(TEXT("**80% of that under Withered Touch**"), MawTakes(Player, Near, [&] { Digests(2); }), 0.8f, 0.02f);
	}
	ACataclysmEnemyCharacter* Dying = MawPrey(World, 0.001f);
	Player.System->Belly.Meals.Reset();
	Digests(1);
	TestTrue(TEXT("set-up: it kills one with little left"), UCataclysmSkillEffects::IsDead(Dying));
	TestTrue(TEXT("**and what it kills is not eaten**"),
			 UCataclysmEating::SecondsSinceEaten(Player.System) < 0.0f && MawMeals(Player) == 0);

	// FAST STOMACH: "everything that happens when you digest a meal happens twice."
	Player.Take({{MawFervour, 1, 0},
				 {TEXT("TheMaw_capstone_50"), 1, 3},
				 {TEXT("TheMaw_keystone_b_kA"), 1, 0},
				 {TEXT("TheMaw_basic_b_a1"), 8, 0}});
	TestEqual(TEXT("**Fast Stomach: Bile deals 100% for one meal**"), MawTakes(Player, Near, [&] { Digests(1); }), 1.0f, 0.02f);
	TestEqual(TEXT("**and Down to the Bone generates 4**"), Player.Fervour(), 4.0f, 0.001f);
	return true;
}

// ---------------------------------------------------------------------------
// What the meals held add
// ---------------------------------------------------------------------------

CATACLYSM_MAW_TEST(FCataclysmMawBellyHeldTest, "Cataclysm.MawBelly.EachNodeAddsItsFigureForTheMealsHeldTheMealDigestedOrTheEmptyBelly")
{
	using namespace CataclysmMawBellyTest;
	CATACLYSM_MAW_PLAYER();
	struct FHeld
	{
		const TCHAR* Name;
		const TCHAR* Node;
		int32 Points;
		const TCHAR* Stat;
		/** With no meal, with two, with three and with ten. */
		float Figures[4];
	};
	const TCHAR* const Attack = TEXT("attack_damage");
	const TCHAR* const Spell = TEXT("spell_damage");
	const TArray<FHeld> Nodes = {
		{TEXT("Full Weight"), TEXT("TheMaw_basic_spine_004"), 10, Attack, {0.0f, 6.0f, 9.0f, 30.0f}},
		{TEXT("Full Weight, spells"), TEXT("TheMaw_basic_spine_004"), 10, Spell, {0.0f, 6.0f, 9.0f, 30.0f}},
		{TEXT("Layer of Fat"), TEXT("TheMaw_basic_spine_010"), 6, TEXT("damage_reduction"), {0.0f, 1.8f, 2.7f, 9.0f}},
		{TEXT("Hard to Budge"), TEXT("TheMaw_basic_b_stem1"), 6, TEXT("damage_reduction"), {0.0f, 0.0f, 6.0f, 6.0f}},
		{TEXT("Padding"), TEXT("TheMaw_basic_b_b0"), 8, TEXT("armor"), {0.0f, 8.0f, 12.0f, 40.0f}},
		{TEXT("Steady Supply"), TEXT("TheMaw_basic_b_b2"), 8, TEXT("life_leech"), {0.0f, 0.8f, 1.2f, 4.0f}},
		{TEXT("Nothing to Carry"), TEXT("TheMaw_basic_d_b0"), 8, TEXT("movement_speed"), {16.0f, 0.0f, 0.0f, 0.0f}},
		{TEXT("Thin as a Rail"), TEXT("TheMaw_basic_d_b1"), 6, TEXT("evasion"), {12.0f, 0.0f, 0.0f, 0.0f}},
		{TEXT("Hollow"), TEXT("TheMaw_basic_d_b2"), 6, Attack, {18.0f, 0.0f, 0.0f, 0.0f}},
		{TEXT("Hollow, spells"), TEXT("TheMaw_basic_d_b2"), 6, Spell, {18.0f, 0.0f, 0.0f, 0.0f}},
		// JAWS OF THE ABYSS: "The limit rises by 1% for each meal in your belly."
		{TEXT("Jaws of the Abyss"), TEXT("TheMaw_capstone_200"), 1, UCataclysmEating::LimitPercentStat, {0.0f, 2.0f, 3.0f, 10.0f}},
	};
	const int32 Meals[] = {0, 2, 3, 10};
	const auto Adds = [&Player](const TCHAR* Stat)
	{ return Player.System->StatForSkill(FName(Stat), FGameplayTagContainer(), 0.0f) - 100.0f; };
	const auto Hold = [&Player](const TCHAR* Node, int32 Points, const TCHAR* Stat)
	{
		Player.Take({{MawFervour, 1, 0}, {Node, Points, FCString::Strstr(Node, TEXT("capstone")) ? 1 : 0}});
		Player.KeepOnlyConditionalRowsOf({FName(Stat)}, /*Base=*/100.0f);
	};
	for (const FHeld& Each : Nodes)
	{
		Hold(Each.Node, Each.Points, Each.Stat);
		for (int32 Index = 0; Index < 4; ++Index)
		{
			MawFill(Player, Meals[Index]);
			TestEqual(FString::Printf(TEXT("**%s with %d meals: %g**"), Each.Name, Meals[Index], Each.Figures[Index]),
					  Adds(Each.Stat), Each.Figures[Index], 0.01f);
		}
	}

	// ACID: "+3% increased damage per point for 4 seconds after you digest a meal."
	for (const TCHAR* Stat : {Attack, Spell})
	{
		World->TimeSeconds += 60.0f;
		Hold(TEXT("TheMaw_basic_b_a0"), 8, Stat);
		TestEqual(TEXT("Acid: nothing a minute after the last meal"), Adds(Stat), 0.0f, 0.01f);
		MawFill(Player, 1);
		UCataclysmBelly::DigestOldest(Player.System, 1);
		World->TimeSeconds += 3.9f;
		TestEqual(TEXT("**Acid at 8 points: 24% until 3.9 seconds after one**"), Adds(Stat), 24.0f, 0.01f);
		World->TimeSeconds += 0.2f;
		TestEqual(TEXT("and nothing at 4.1"), Adds(Stat), 0.0f, 0.01f);
	}

	// AND THE WALKING SPEED FOLLOWS THE BELLY WITH NOBODY ASKING FOR IT: Nothing to Carry, at the next step of the game's clock.
	Player.Take({{MawFervour, 1, 0}, {TEXT("TheMaw_basic_d_b0"), 8, 0}});
	const auto Walk = [&Player] { return Player.Character->GetCharacterMovement()->MaxWalkSpeed; };
	Player.System->Belly.Meals.Reset();
	CataclysmTestWorld::RunClock(World, 0.5f);
	const float Empty = Walk();
	MawFill(Player, 1);
	CataclysmTestWorld::RunClock(World, 0.5f);
	TestEqual(TEXT("**Nothing to Carry: with a meal the player walks at 100/116 of the speed without one**"), Walk() / Empty,
			  1.0f / 1.16f, 0.002f);
	return true;
}

// ---------------------------------------------------------------------------
// The choices
// ---------------------------------------------------------------------------

CATACLYSM_MAW_TEST(FCataclysmMawBellyDrawTest, "Cataclysm.MawBelly.DrawnBreathDrawsPreyByHalfAMetreASecondForEachMeal")
{
	using namespace CataclysmMawBellyTest;
	CATACLYSM_MAW_PLAYER();
	// "Enemies below your eating limit within 8 metres are drawn toward you, at 0.5 metres per second for each meal."
	Player.Take({{MawFervour, 1, 0}, {TEXT("TheMaw_capstone_25"), 1, 1}});
	ACataclysmEnemyCharacter* Prey = MawPrey(World, 10.0f, 0, 7.5f);
	ACataclysmEnemyCharacter* Whole = SingularityCreatureAt(World, 0.0f, 7.5f);
	ACataclysmEnemyCharacter* Far = MawPrey(World, 10.0f, 0, -8.5f);
	ACataclysmEnemyCharacter* Boss = SingularityCreatureAt(World, 0.0f, -7.5f, ACataclysmEnemyCharacter::FirstBossRarityStep);
	Boss->GetAbilitySystemComponent()->SetNumericAttributeBase(NodeVital::GetHealthAttribute(), 5000.0f);
	const auto Metres = [&Player](const AActor* Who)
	{ return static_cast<float>(FVector::Dist2D(Who->GetActorLocation(), Player.Character->GetActorLocation())) / 100.0f; };

	UCataclysmBelly::DrawPrey(Player.System, 1.0f);
	TestEqual(TEXT("with an empty belly nobody comes"), Metres(Prey), 7.5f, 0.01f);
	MawFill(Player, 4);
	TestEqual(TEXT("one is drawn"), UCataclysmBelly::DrawPrey(Player.System, 0.1f), 1);
	TestEqual(TEXT("**four meals draw it by 0.2 metres in a tenth of a second**"), Metres(Prey), 7.3f, 0.01f);
	MawFill(Player, 10);
	UCataclysmBelly::DrawPrey(Player.System, 0.1f);
	TestEqual(TEXT("**and ten by 0.5**"), Metres(Prey), 6.8f, 0.01f);
	TestEqual(TEXT("an enemy above the limit stays"), Metres(Whole), 7.5f, 0.01f);
	TestEqual(TEXT("and one 8.5 metres away"), Metres(Far), 8.5f, 0.01f);
	TestEqual(TEXT("and a Boss, which cannot be eaten"), Metres(Boss), 7.5f, 0.01f);
	return true;
}

CATACLYSM_MAW_TEST(FCataclysmMawBellySpitTest, "Cataclysm.MawBelly.SpitItOutThrowsTheNewestMealWhenTheHeavySkillIsUsed")
{
	using namespace CataclysmMawBellyTest;
	CATACLYSM_MAW_PLAYER();
	const CataclysmTestWorld::FScopedCritRoll NoCritical(99.0f);
	// "Each use of your Heavy skill spits your newest meal at the nearest enemy within 10 metres. It deals 150% of your weapon
	// damage to every enemy within 2 metres of it, or 300% when the meal was an Elite or stronger. This is not a hit."
	Player.Take({{MawFervour, 1, 0}, {TEXT("TheMaw_capstone_25"), 1, 2}});
	const auto Heavy = [&Player] { MawUses(Player, TEXT("Type.Melee, Slot.Heavy")); };

	MawFill(Player, 1);
	ACataclysmEnemyCharacter* Nearest = SingularityCreatureAt(World, 10.5f, 0.0f);
	Heavy();
	TestEqual(TEXT("with nobody within 10 metres the meal stays"), MawMeals(Player), 1);
	SingularityPlaceAt(Nearest, 6.0f);
	ACataclysmEnemyCharacter* Beside = SingularityCreatureAt(World, 6.0f, 1.8f);
	ACataclysmEnemyCharacter* Apart = SingularityCreatureAt(World, 6.0f, 2.5f);
	MawUses(Player, TEXT("Type.Melee, Slot.Movement"));
	TestEqual(TEXT("another skill spits nothing"), MawMeals(Player), 1);

	const float ApartBefore = SingularityHealthOf(Apart);
	const float BesideBefore = SingularityHealthOf(Beside);
	TestEqual(TEXT("**the nearest enemy takes 150% of weapon damage**"), MawTakes(Player, Nearest, Heavy), 1.5f, 0.02f);
	TestEqual(TEXT("**and so does one 1.8 metres beside it**"), (BesideBefore - SingularityHealthOf(Beside)) / MawWeapon(Player), 1.5f,
			  0.02f);
	TestEqual(TEXT("one 2.5 metres beside it takes nothing"), SingularityHealthOf(Apart), ApartBefore);
	TestEqual(TEXT("**the meal is gone**"), MawMeals(Player), 0);
	TestTrue(TEXT("**and was not digested**"), UCataclysmBelly::SecondsSinceDigested(Player.System) < 0.0f);
	TestEqual(TEXT("with an empty belly nothing is spat"), MawTakes(Player, Nearest, Heavy), 0.0f, 0.001f);

	// THE NEWEST ONE, AND WHAT IT WAS.
	MawFill(Player, 1);
	MawEats(*this, World, Player, 10.0f, 1);
	TestEqual(TEXT("**300% when the newest meal was an Elite**"), MawTakes(Player, Nearest, Heavy), 3.0f, 0.04f);
	TestEqual(TEXT("and 150% for the older one after it"), MawTakes(Player, Nearest, Heavy), 1.5f, 0.02f);

	// WHAT IT KILLS IS NOT EATEN.
	World->TimeSeconds += 10.0f;
	MawFill(Player, 1);
	ACataclysmEnemyCharacter* Dying = MawPrey(World, 0.001f);
	Heavy();
	TestTrue(TEXT("set-up: it kills one two metres away"), UCataclysmSkillEffects::IsDead(Dying));
	TestTrue(TEXT("**which is not eaten**"), UCataclysmEating::SecondsSinceEaten(Player.System) > 9.0f && MawMeals(Player) == 0);

	// ONE BEHIND A WALL IS PASSED OVER, and Withered Touch cuts what is spat.
	Dying->Destroy();
	Beside->Destroy();
	Apart->Destroy();
	AActor* Wall = MawWallAt(World, 2.0f, 0.0f);
	ACataclysmEnemyCharacter* Hidden = SingularityCreatureAt(World, 4.0f, 0.0f);
	Nearest->SetActorLocation(SingularityAreaPlace(0.0f, 6.0f));
	const float HiddenBefore = SingularityHealthOf(Hidden);
	MawFill(Player, 1);
	TestEqual(TEXT("**with a nearer enemy behind a wall the one in sight takes the meal**"), MawTakes(Player, Nearest, Heavy), 1.5f,
			  0.02f);
	TestEqual(TEXT("**and the one behind the wall nothing**"), SingularityHealthOf(Hidden), HiddenBefore);
	Nearest->SetActorLocation(SingularityAreaPlace(0.0f, 20.0f));
	MawFill(Player, 1);
	Heavy();
	TestEqual(TEXT("**with nobody else near the meal stays**"), MawMeals(Player), 1);
	Wall->Destroy();
	const FMawWithered Cursed(Player);
	TestEqual(TEXT("**and without the wall it goes there: 120% under Withered Touch**"), MawTakes(Player, Hidden, Heavy), 1.2f, 0.02f);
	return true;
}

CATACLYSM_MAW_TEST(FCataclysmMawBellyFirstBiteTest, "Cataclysm.MawBelly.FirstBiteEatsFromTwelveMetresOnAnEmptyBellyAndGoesThere")
{
	using namespace CataclysmMawBellyTest;
	CATACLYSM_MAW_PLAYER();
	// "While your belly is empty, you can eat an enemy from up to 12 metres away, and when you do, you move to it at once."
	Player.Take({{MawFervour, 1, 0}});
	TestFalse(TEXT("control: without the choice nobody is eaten at 11.5 metres"), MawEats(*this, World, Player, 10.0f, 0, 11.5f));

	Player.Take({{MawFervour, 1, 0}, {TEXT("TheMaw_capstone_25"), 1, 3}});
	TestFalse(TEXT("nor with it at 12.5"), MawEats(*this, World, Player, 10.0f, 0, 12.5f));
	TestEqual(TEXT("and the player stays"), SingularityAreaMetres(Player.Character, 0.0f), 0.0f, 0.02f);
	TestTrue(TEXT("**one at 11.5 metres is eaten**"), MawEats(*this, World, Player, 10.0f, 0, 11.5f));
	TestTrue(TEXT("**and the player stands where it was, or as near as there is room**"),
			 SingularityAreaMetres(Player.Character, 11.5f) < 1.5f);

	// WITH A MEAL IN THE BELLY THE REACH IS THE ORDINARY ONE, and nobody is moved.
	SingularityPlaceAt(Player.Character, 0.0f);
	TestEqual(TEXT("set-up: that enemy is a meal"), MawMeals(Player), 1);
	TestFalse(TEXT("**with a meal nobody is eaten at 11.5**"), MawEats(*this, World, Player, 10.0f, 0, 11.5f));
	TestTrue(TEXT("one at 2 metres is"), MawEats(*this, World, Player, 10.0f));
	TestEqual(TEXT("**and the player stays**"), SingularityAreaMetres(Player.Character, 0.0f), 0.0f, 0.02f);

	// HOWEVER IT WAS EATEN, BUT NOT FROM FURTHER AWAY: a pull and a mouth in the ground eat without a hit, at any distance.
	const auto EatsWithoutAHit = [&](float Metres)
	{
		SingularityPlaceAt(Player.Character, 0.0f);
		Player.System->Belly.Meals.Reset();
		ACataclysmEnemyCharacter* Low = MawPrey(World, 10.0f, 0, Metres);
		TestTrue(TEXT("set-up: it is eaten where it stands"), UCataclysmEating::EatOutright(Player.System, Low));
		Low->Destroy();
		return static_cast<float>(SingularityAreaMetres(Player.Character, 0.0f));
	};
	TestTrue(TEXT("**one eaten without a hit at 8 metres moves the player too**"), EatsWithoutAHit(8.0f) > 6.0f);
	TestEqual(TEXT("**one eaten at 14 metres moves nobody**"), EatsWithoutAHit(14.0f), 0.0f, 0.02f);

	// NOT THROUGH A WALL, AND NOT OUT OF THE RING OF A 1 ON 1.
	AActor* Wall = MawWallAt(World, 5.0f, 0.0f);
	TestEqual(TEXT("**nor one behind a wall, which is eaten all the same**"), EatsWithoutAHit(8.0f), 0.0f, 0.02f);
	Wall->Destroy();
	ACataclysmEnemyCharacter* Carrier = SingularityCreatureAt(World, 0.0f, 3.0f);
	if (TestNotNull(TEXT("set-up: a ring of 6 metres round the player"),
					ACataclysmOneOnOneArena::Raise(Carrier, Player.Character, FVector::ZeroVector, 600.0f)))
	{
		TestEqual(TEXT("**nor one outside the ring**"), EatsWithoutAHit(9.0f), 0.0f, 0.02f);
	}
	return true;
}

CATACLYSM_MAW_TEST(FCataclysmMawBellyUltimateTest, "Cataclysm.MawBelly.EverythingAtOnceDigestsEveryMealBeforeTheUltimateStrikes")
{
	using namespace CataclysmMawBellyTest;
	CATACLYSM_MAW_PLAYER();
	const CataclysmTestWorld::FScopedCritRoll NoCritical(99.0f);
	// "Your Ultimate first digests every meal in your belly at once, and deals 10% more damage for each of them."
	Player.Take({{MawFervour, 1, 0}, {TEXT("TheMaw_capstone_100"), 1, 1}});
	UCataclysmStrikeSkill* Blow = SingularityAreaSkill<UCataclysmStrikeSkill>(
		Player, ECataclysmAbilitySlot::Ultimate, TEXT("Radius=4; Angle=60; MaxTargets=1"),
		TEXT("Type.Strike, Type.Melee, Slot.Ultimate"));
	if (!TestNotNull(TEXT("set-up: an Ultimate"), Blow))
	{
		return false;
	}
	ACataclysmEnemyCharacter* Struck = SingularityCreatureAt(World, 2.0f, 0.0f);
	const float Plain = MawTakes(Player, Struck, [Blow] { Blow->SwingOnce(); });
	TestTrue(TEXT("set-up: a blow with nothing digested"), Plain > 0.0f);

	MawFill(Player, 10);
	Player.SetFervour(100.0f);
	bool bUsed = false;
	const float Full = MawTakes(Player, Struck, [&]
	{
		bUsed = Player.System->TryActivateAbility(Blow->GetCurrentAbilitySpecHandle(), /*bAllowRemoteActivation=*/false)
			&& CataclysmTestSwings::FinishTheSwingsOf(World, Player.Character);
	});
	TestTrue(TEXT("set-up: the Ultimate is used"), bUsed);
	TestEqual(TEXT("**every meal is digested**"), MawMeals(Player), 0);
	TestTrue(TEXT("and counts as digested"), UCataclysmBelly::SecondsSinceDigested(Player.System) >= 0.0f);
	TestEqual(TEXT("**and with ten the same use deals twice as much**"), Full / Plain, 2.0f, 0.02f);

	// ONLY THE ULTIMATE, AND ONLY UNTIL THE NEXT ONE.
	const auto Damage = [&Player](const TCHAR* Tags)
	{ return Player.System->StatForSkill(FName(TEXT("attack_damage")), UCataclysmSkillShapes::TagsFromCell(Tags), 100.0f); };
	const float Ultimate = Damage(TEXT("Type.Melee, Slot.Ultimate"));
	const float Heavy = Damage(TEXT("Type.Melee, Slot.Heavy"));
	MawFill(Player, 3);
	MawUses(Player, TEXT("Type.Melee, Slot.Heavy"));
	TestEqual(TEXT("control: the Heavy skill digests nothing"), MawMeals(Player), 3);
	MawUses(Player, TEXT("Type.Melee, Slot.Ultimate"));
	TestEqual(TEXT("**an Ultimate after three meals deals 1.3 times**"), Damage(TEXT("Type.Melee, Slot.Ultimate")) / Ultimate,
			  1.3f / 2.0f, 0.001f);
	TestEqual(TEXT("and the other skills what they dealt"), Damage(TEXT("Type.Melee, Slot.Heavy")), Heavy, 0.001f);
	MawUses(Player, TEXT("Type.Melee, Slot.Ultimate"));
	TestEqual(TEXT("**and one with an empty belly the plain damage**"), Damage(TEXT("Type.Melee, Slot.Ultimate")) / Ultimate, 0.5f,
			  0.001f);
	return true;
}

CATACLYSM_MAW_TEST(FCataclysmMawBellyJawsTest, "Cataclysm.MawBelly.JawsOfTheAbyssEatsWhatIsWeakWithinFiveMetresEachSecond")
{
	using namespace CataclysmMawBellyTest;
	CATACLYSM_MAW_PLAYER();
	// "Each second you eat every enemy below your eating limit within 5 metres, without a hit."
	Player.Take({{MawFervour, 1, 0}, {TEXT("TheMaw_capstone_200"), 1, 1}});
	ACataclysmEnemyCharacter* Low = MawPrey(World, 14.0f, 0, 4.5f);
	ACataclysmEnemyCharacter* Whole = MawPrey(World, 30.0f, 0, 3.0f);
	ACataclysmEnemyCharacter* Far = MawPrey(World, 14.0f, 0, 5.5f);
	ACataclysmEnemyCharacter* Boss = MawPrey(World, 5.0f, ACataclysmEnemyCharacter::FirstBossRarityStep, -3.0f);
	const auto Act = [&Player](float Seconds) { UCataclysmBelly::ActStep(Player.System, Seconds); };

	Act(0.75f);
	TestFalse(TEXT("nothing before the second is over"), UCataclysmSkillEffects::IsDead(Low));
	Act(0.25f);
	TestTrue(TEXT("**after a second one at 14% and 4.5 metres is dead**"), UCataclysmSkillEffects::IsDead(Low));
	TestEqual(TEXT("**and in the belly**"), MawMeals(Player), 1);
	TestEqual(TEXT("**and paid its 4 Fervour**"), Player.Fervour(), 4.0f, 0.001f);
	TestFalse(TEXT("one above the limit lives"), UCataclysmSkillEffects::IsDead(Whole));
	TestFalse(TEXT("and one 5.5 metres away"), UCataclysmSkillEffects::IsDead(Far));
	TestFalse(TEXT("and a Boss"), UCataclysmSkillEffects::IsDead(Boss));
	TestNull(TEXT("and nobody is written down as having struck them"), Cast<UCataclysmAbilitySystemComponent>(
				 Whole->GetAbilitySystemComponent())->GetLastBlow().Attacker.Get());
	TestEqual(TEXT("**one meal raises the limit to 16%**"), MawLimit(Player), 16.0f, 0.001f);

	// THE GAME'S OWN CLOCK DOES IT.
	SingularityPlaceAt(Far, 4.0f);
	CataclysmTestWorld::RunClock(World, 1.5f);
	TestTrue(TEXT("**in play the other one is eaten when it comes near**"), UCataclysmSkillEffects::IsDead(Far));

	// AND WITHOUT THE CHOICE NOTHING.
	Player.Take({{MawFervour, 1, 0}});
	ACataclysmEnemyCharacter* Safe = MawPrey(World, 5.0f);
	Act(1.0f);
	TestFalse(TEXT("control: without the choice nobody dies of standing near"), UCataclysmSkillEffects::IsDead(Safe));
	return true;
}

CATACLYSM_MAW_TEST(FCataclysmMawBellyAllOfItTest, "Cataclysm.MawBelly.AllOfItSpitsTenMealsAtOnceAndNoEnemyIsHitByMoreThanThree")
{
	using namespace CataclysmMawBellyTest;
	CATACLYSM_MAW_PLAYER();
	const CataclysmTestWorld::FScopedCritRoll NoCritical(99.0f);
	// "When there are 10 meals in your belly and an enemy is within 12 metres, you spit all of them out at once. Each deals 300%
	// of your weapon damage to every enemy within 2 metres of where it lands. No enemy is hit by more than three."
	Player.Take({{MawFervour, 1, 0}, {TEXT("TheMaw_capstone_200"), 1, 2}});
	const auto Act = [&Player] { UCataclysmBelly::ActStep(Player.System, 0.25f); };
	ACataclysmEnemyCharacter* First = SingularityCreatureAt(World, 12.5f, 0.0f);
	MawFill(Player, 10);
	Act();
	TestEqual(TEXT("with nobody within 12 metres the meals stay"), MawMeals(Player), 10);
	SingularityPlaceAt(First, 11.5f);
	MawFill(Player, 9);
	TestEqual(TEXT("nine meals are not spat"), MawTakes(Player, First, Act), 0.0f, 0.001f);
	MawFill(Player, 10);
	TestEqual(TEXT("**one enemy alone takes three of the ten: 900%**"), MawTakes(Player, First, Act), 9.0f, 0.1f);
	TestEqual(TEXT("**and the belly is empty**"), MawMeals(Player), 0);
	TestTrue(TEXT("**nothing of it digested**"), UCataclysmBelly::SecondsSinceDigested(Player.System) < 0.0f);

	// SEVERAL APART FROM EACH OTHER: one meal for each of the nearest in turn, and round again.
	ACataclysmEnemyCharacter* Others[] = {SingularityCreatureAt(World, 0.0f, 5.0f), SingularityCreatureAt(World, 0.0f, -6.0f),
										  SingularityCreatureAt(World, -7.0f, 0.0f)};
	MawFill(Player, 10);
	const float Before[] = {SingularityHealthOf(Others[0]), SingularityHealthOf(Others[1]), SingularityHealthOf(Others[2])};
	TestEqual(TEXT("**of four enemies the farthest takes two: 600%**"), MawTakes(Player, First, Act), 6.0f, 0.1f);
	const float Taken[] = {9.0f, 9.0f, 6.0f};
	for (int32 Index = 0; Index < 3; ++Index)
	{
		TestEqual(FString::Printf(TEXT("**and number %d from the player %g%%**"), Index + 1, Taken[Index] * 100.0f),
				  (Before[Index] - SingularityHealthOf(Others[Index])) / MawWeapon(Player), Taken[Index], 0.1f);
		Others[Index]->Destroy();
	}

	// AN ENEMY BEHIND A WALL EMPTIES NO BELLY, and Withered Touch cuts what is spat.
	SingularityPlaceAt(First, 4.0f);
	AActor* Wall = MawWallAt(World, 2.0f, 0.0f);
	MawFill(Player, 10);
	TestEqual(TEXT("**one behind a wall takes nothing**"), MawTakes(Player, First, Act), 0.0f, 0.001f);
	TestEqual(TEXT("**and the ten meals stay**"), MawMeals(Player), 10);
	Wall->Destroy();
	const FMawWithered Cursed(Player);
	TestEqual(TEXT("**without the wall it takes them: 720% under Withered Touch**"), MawTakes(Player, First, Act), 7.2f, 0.1f);
	return true;
}

CATACLYSM_MAW_TEST(FCataclysmMawBellyOuroborosTest, "Cataclysm.MawBelly.OuroborosTakesHealthInsteadOfFervourAndDigestsEachSecond")
{
	using namespace CataclysmMawBellyTest;
	// "Hunger takes 2% of your maximum health per second instead of Fervour, and each second counts as digesting a meal. Hunger
	// cannot kill you."
	const auto Lost = [](const FSingularityPlayer& Player, float Share)
	{
		Player.SetHealthShare(Share);
		Player.SetFervour(50.0f);
		for (int32 Quarter = 0; Quarter < 4; ++Quarter)
		{
			UCataclysmFervour::HungerStep(Player.System, 0.25f);
		}
		return Share - Player.Health() / Player.MaxHealth();
	};
	const TArray<FSingularityPick> Picks = {{MawFervour, 1, 0}, {TEXT("TheMaw_capstone_200"), 1, 3}};
	{
		CATACLYSM_MAW_PLAYER();
		Player.Take(Picks);
		TestEqual(TEXT("outside of a dungeon it takes nothing"), Lost(Player, 0.5f), 0.0f, 0.0001f);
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
	Player.Take(Picks);
	TestEqual(TEXT("**in one, a second takes 2% of maximum health**"), Lost(Player, 0.5f), 0.02f, 0.0002f);
	TestEqual(TEXT("**and no Fervour**"), Player.Fervour(), 50.0f, 0.001f);
	TestTrue(TEXT("**and counts as a meal digested, with an empty belly**"), MawJustDigested(Player));
	Lost(Player, 0.001f);
	TestEqual(TEXT("**it stops at 1 health**"), Player.Health(), 1.0f, 0.001f);
	TestFalse(TEXT("and kills nobody"), UCataclysmSkillEffects::IsDead(Player.Character));

	// WHAT SLOWS OR STOPS A DECAY CHANGES NOTHING: Used to Hunger, and enough of Battle Cry to end the 2 a second.
	Player.Take({{MawFervour, 1, 0},
				 {TEXT("TheMaw_capstone_200"), 1, 3},
				 {TEXT("TheMaw_basic_spine_009"), 6, 0},
				 {TEXT("Berserker_trunk_007"), 10, 0}});
	TestTrue(TEXT("set-up: together they leave no decay"),
			 Player.System->StatForSkill(FName(UCataclysmFervour::HungerDecayPerSecondStat), FGameplayTagContainer(), 0.0f) <= 0.0f);
	TestEqual(TEXT("**and the 2% stay**"), Lost(Player, 0.5f), 0.02f, 0.0002f);

	// EACH SECOND PAYS WHAT A MEAL DIGESTED PAYS: Down to the Bone's 2 Fervour.
	Player.Take({{MawFervour, 1, 0}, {TEXT("TheMaw_capstone_200"), 1, 3}, {TEXT("TheMaw_basic_b_a1"), 8, 0}});
	Lost(Player, 0.5f);
	TestEqual(TEXT("**so Down to the Bone generates its 2 Fervour**"), Player.Fervour(), 52.0f, 0.001f);
	return true;
}

#endif // WITH_AUTOMATION_TESTS
