// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmDebuffs.h"
#include "AbilitySystem/CataclysmFear.h"
#include "AbilitySystem/CataclysmFreefall.h"
#include "AbilitySystem/CataclysmNeighbourHits.h"
#include "AbilitySystem/CataclysmNova.h"
#include "AbilitySystem/CataclysmOrbit.h"
#include "AbilitySystem/CataclysmSilence.h"
#include "AbilitySystem/CataclysmTargeting.h"
#include "HAL/IConsoleManager.h"
#include "Tests/CataclysmSingularityTestPlayer.h"

/**
 * The Singularity's tree, stage 3 (2026-12-22): what the enemies near a struck one take, and its three lines about where shots
 * and the player go. On the tables' own rows. A figure is a share of the blow that caused it, so none states a skill's damage.
 */
namespace CataclysmSingularityCrowdTest
{
	using namespace CataclysmSingularityNodeTest;

	/** What `Who` has lost of the health its creature is made with. */
	inline float SingularityLost(const ACataclysmEnemyCharacter* Who) { return 100000.0f - SingularityHealthOf(Who); }

	/** One hit at the whole weapon damage, of the use with this number, announced with its tags as a skill's own hit is. */
	inline void SingularityHitOfUse(const FSingularityPlayer& Player, AActor* Enemy, int32 Use, bool bRepeats = false,
									ECataclysmAbilitySlot Slot = ECataclysmAbilitySlot::Heavy)
	{
		FCataclysmHitDelivery Delivery;
		Delivery.UseNumber = Use;
		Delivery.bOnlyRepeatsAHit = bRepeats;
		FGameplayTagContainer Tags = UCataclysmSkillShapes::TagsFromCell(SingularityMelee);
		Tags.AddTag(CataclysmAbilitySlots::Tag(Slot));
		Delivery.SkillTagsWithNoSkill = &Tags;
		UCataclysmSkillEffects::ApplyHit(Player.Character, Enemy, 100.0f, Tags, Delivery);
	}

	/** Pins the roll of Pressed Too Close while it lives. */
	struct FSingularityStrayRoll
	{
		explicit FSingularityStrayRoll(float Roll)
			: Variable(IConsoleManager::Get().FindConsoleVariable(TEXT("Cataclysm.PressedTooCloseRoll")))
		{
			Set(Roll);
		}
		~FSingularityStrayRoll() { Set(-1.0f); }
		void Set(float Roll) const
		{
			if (Variable)
			{
				Variable->Set(Roll, ECVF_SetByConsole);
			}
		}
		IConsoleVariable* Variable;
	};
}

#define SINGULARITY_CROWD_TEST_BEGINS() \
	using namespace CataclysmSingularityCrowdTest; \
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

CATACLYSM_SINGULARITY_NODE_TEST(FCataclysmSingularityOneBodyTest,
	"Cataclysm.SingularityTree.AHitAlsoStrikesEveryEnemyNearAndPassesOnFromEach")
{
	SINGULARITY_CROWD_TEST_BEGINS();
	// ONE BODY (Singularity_capstone_200, option 3): "A hit on an enemy also strikes every other enemy within 2 metres of it for
	// the same damage, without the skill's other effects, and passes on from each. One use of a skill or of your basic attack
	// strikes no enemy twice this way, and none it struck itself. A hit that only repeats an earlier one ... does not pass on."
	ACataclysmEnemyCharacter* First = SingularityCreatureAt(World, 5.0f, 0.0f);
	ACataclysmEnemyCharacter* Second = SingularityCreatureAt(World, 5.0f, 1.5f);
	ACataclysmEnemyCharacter* Third = SingularityCreatureAt(World, 5.0f, 3.0f);
	ACataclysmEnemyCharacter* Apart = SingularityCreatureAt(World, 5.0f, 5.5f);

	Player.Take({});
	SingularityHitOfUse(Player, First, 1);
	CataclysmTestWorld::RunClock(World, 0.5f);
	const float Plain = SingularityLost(First);
	TestTrue(TEXT("set-up: the hit deals damage"), Plain > 0.0f);
	TestEqual(TEXT("control: without the choice nobody else is struck"), SingularityLost(Second), 0.0f);

	Player.Take({{TEXT("Singularity_capstone_200"), 1, 3}});
	SingularityHitOfUse(Player, First, 2);
	CataclysmTestWorld::RunClock(World, 0.5f);
	TestEqual(TEXT("the enemy it hit is struck once more and no further time"), SingularityLost(First) / Plain, 2.0f, 0.01f);
	TestEqual(TEXT("**the one 1.5 metres from it takes the same damage, once**"), SingularityLost(Second) / Plain, 1.0f, 0.01f);
	TestEqual(TEXT("**and the one 1.5 metres from that one, once**"), SingularityLost(Third) / Plain, 1.0f, 0.01f);
	TestEqual(TEXT("control: one 2.5 metres from the last is not struck"), SingularityLost(Apart), 0.0f);

	// A USE THAT STRIKES TWO OF THEM ITSELF.
	SingularityHitOfUse(Player, First, 3);
	SingularityHitOfUse(Player, Second, 3);
	CataclysmTestWorld::RunClock(World, 0.5f);
	TestEqual(TEXT("**a use that strikes two of them itself strikes each once**"), SingularityLost(First) / Plain, 3.0f, 0.01f);
	TestEqual(TEXT("the second as well"), SingularityLost(Second) / Plain, 2.0f, 0.01f);
	TestEqual(TEXT("and the third once from them both"), SingularityLost(Third) / Plain, 2.0f, 0.01f);

	SingularityHitOfUse(Player, First, 4, /*bRepeats=*/true);
	CataclysmTestWorld::RunClock(World, 0.5f);
	TestEqual(TEXT("set-up: a hit that only repeats one lands"), SingularityLost(First) / Plain, 4.0f, 0.01f);
	TestEqual(TEXT("**and does not pass on**"), SingularityLost(Second) / Plain, 2.0f, 0.01f);
	return true;
}

CATACLYSM_SINGULARITY_NODE_TEST(FCataclysmSingularityUseOfSeveralFramesTest,
	"Cataclysm.SingularityTree.AUseThatStrikesOverSeveralFramesPassesOnAndSharesOnlyAfterItsLastBlow")
{
	SINGULARITY_CROWD_TEST_BEGINS();
	// AN AURA'S BEAT DEALS ITS BLOWS OVER SEVERAL FRAMES (issue #3032) and says so: `NoteUseStillStriking`. Two enemies 1.5
	// metres apart, the second struck 0.1 s after the first by the same use.
	ACataclysmEnemyCharacter* First = SingularityCreatureAt(World, 5.0f, 0.0f);
	ACataclysmEnemyCharacter* Second = SingularityCreatureAt(World, 5.0f, 1.5f);
	Player.Take({});
	SingularityHitOfUse(Player, First, 1);
	const float Plain = SingularityLost(First);
	TestTrue(TEXT("set-up: the hit deals damage"), Plain > 0.0f);
	const auto StrikeBoth = [&](int32 Use, bool bSaysSo)
	{
		const float FirstBefore = SingularityLost(First);
		const float SecondBefore = SingularityLost(Second);
		Player.System->NoteUseStillStriking(Use, bSaysSo);
		SingularityHitOfUse(Player, First, Use);
		CataclysmTestWorld::RunClock(World, 0.1f);
		SingularityHitOfUse(Player, Second, Use);
		Player.System->NoteUseStillStriking(Use, false);
		CataclysmTestWorld::RunClock(World, 0.5f);
		return FVector2D((SingularityLost(First) - FirstBefore) / Plain, (SingularityLost(Second) - SecondBefore) / Plain);
	};

	Player.Take({{TEXT("Singularity_capstone_200"), 1, 3}});
	FVector2D Took = StrikeBoth(2, /*bSaysSo=*/false);
	TestEqual(TEXT("control: One Body strikes the second before the use does, so it is struck twice"), Took.Y, 2.0, 0.01);
	Took = StrikeBoth(3, /*bSaysSo=*/true);
	TestEqual(TEXT("**One Body waits for the last blow: the first is struck once**"), Took.X, 1.0, 0.01);
	TestEqual(TEXT("**and the second once**"), Took.Y, 1.0, 0.01);

	Player.Take({{TEXT("Singularity_keystone_a_kB"), 1, 0}});
	Took = StrikeBoth(4, /*bSaysSo=*/false);
	TestEqual(TEXT("control: Shared Burden takes each blow for one that strikes one enemy"), Took.Y, 1.5, 0.01);
	Took = StrikeBoth(5, /*bSaysSo=*/true);
	TestEqual(TEXT("**Shared Burden waits too, and shares nothing: the first**"), Took.X, 1.0, 0.01);
	TestEqual(TEXT("**nor with the second**"), Took.Y, 1.0, 0.01);
	return true;
}

CATACLYSM_SINGULARITY_NODE_TEST(FCataclysmSingularitySharedBurdenTest,
	"Cataclysm.SingularityTree.AHitThatStrikesOneEnemyDealsHalfItsDamageToEveryEnemyNearIt")
{
	SINGULARITY_CROWD_TEST_BEGINS();
	// SHARED BURDEN (Singularity_keystone_a_kB): "When a hit of yours strikes only one enemy, every other enemy within 2 metres of
	// it takes 50% of that hit's damage. This is not a hit. With One Body this does nothing: the hit already strikes them."
	ACataclysmEnemyCharacter* Struck = SingularityCreatureAt(World, 5.0f, 0.0f);
	ACataclysmEnemyCharacter* Near = SingularityCreatureAt(World, 5.0f, 1.5f);
	ACataclysmEnemyCharacter* Apart = SingularityCreatureAt(World, 5.0f, 3.0f);
	Player.Take({{TEXT("Singularity_keystone_a_kB"), 1, 0}});
	SingularityHitOfUse(Player, Struck, 1);
	CataclysmTestWorld::RunClock(World, 0.5f);
	const float Plain = SingularityLost(Struck);
	TestTrue(TEXT("set-up: the hit deals damage"), Plain > 0.0f);
	TestEqual(TEXT("**an enemy 1.5 metres away takes half of it**"), SingularityLost(Near) / Plain, 0.5f, 0.01f);
	TestEqual(TEXT("**and it goes no further: one 3 metres away takes nothing**"), SingularityLost(Apart), 0.0f);

	SingularityHitOfUse(Player, Struck, 2);
	SingularityHitOfUse(Player, Near, 2);
	CataclysmTestWorld::RunClock(World, 0.5f);
	TestEqual(TEXT("**a use that strikes two shares nothing**"), SingularityLost(Struck) / Plain, 2.0f, 0.01f);
	TestEqual(TEXT("with the second either"), SingularityLost(Near) / Plain, 1.5f, 0.01f);

	Player.Take({{TEXT("Singularity_keystone_a_kB"), 1, 0}, {TEXT("Singularity_capstone_200"), 1, 3}});
	SingularityHitOfUse(Player, Struck, 3);
	CataclysmTestWorld::RunClock(World, 0.5f);
	TestEqual(TEXT("**with One Body it adds nothing to the hit that strikes them**"), SingularityLost(Near) / Plain, 2.5f, 0.01f);

	// WITH A BLUNT WEAPON, whose hits may stun. The share is no hit, so it stuns nobody, though the roll would allow it.
	FCataclysmItem Hammer;
	Hammer.Base = FName(TEXT("Weapon_Warhammer"));
	Hammer.GearLevel = 0;
	Hammer.DamageTypes = {FName(TEXT("Void"))};
	FCataclysmItem Removed;
	FCataclysmItem AlsoRemoved;
	Player.Equipment->EquipInto(Hammer, ECataclysmGearSlot::Weapon1, Removed, AlsoRemoved);
	Player.Take({{TEXT("Singularity_keystone_a_kB"), 1, 0}});
	// SO LITTLE HEALTH THAT THE SHARE TAKES THE TENTH A WEAPON'S STUN ASKS FOR.
	ACataclysmEnemyCharacter* Stunned = SingularityCreatureAt(World, -5.0f, 0.0f, /*RarityStep=*/0, /*Health=*/200.0f);
	ACataclysmEnemyCharacter* Beside = SingularityCreatureAt(World, -5.0f, 1.5f, /*RarityStep=*/0, /*Health=*/200.0f);
	const CataclysmTestWorld::FScopedAilmentRoll Lowest(0.0f);
	SingularityHitOfUse(Player, Stunned, 4);
	CataclysmTestWorld::RunClock(World, 0.1f);
	TestTrue(TEXT("set-up: the Warhammer's hit stuns"), UCataclysmSkillEffects::IsStunned(Stunned));
	TestTrue(TEXT("set-up: the share takes a tenth of its neighbour's health"), SingularityHealthOf(Beside) <= 180.0f);
	TestFalse(TEXT("**the share does not stun**"), UCataclysmSkillEffects::IsStunned(Beside));
	return true;
}

CATACLYSM_SINGULARITY_NODE_TEST(FCataclysmSingularityCommonFateTest,
	"Cataclysm.SingularityTree.AControlOnAnEnemyIsSufferedByEveryEnemyNearIt")
{
	SINGULARITY_CROWD_TEST_BEGINS();
	// COMMON FATE (Singularity_keystone_a_kC): "When you slow, hold, silence, stun, frighten or knock down an enemy, every other
	// enemy within 2 metres of it suffers the same. This does not pass on again."
	struct FControl
	{
		const TCHAR* Name;
		TFunction<bool(AActor*)> LayOn;
		TFunction<bool(const AActor*)> Suffers;
	};
	AActor* Self = Player.Character;
	const FControl Controls[] = {
		{TEXT("a slow"),
		 [Self](AActor* On) { return UCataclysmSkillEffects::ApplyNamedEffect(Self, On, UCataclysmDebuffs::CrippleTag(), 3.0f, 30.0f); },
		 [](const AActor* Who)
		 {
			 const UAbilitySystemComponent* Its = UCataclysmTargeting::AbilitySystemOf(Who);
			 return Its && Its->HasMatchingGameplayTag(UCataclysmDebuffs::CrippleTag());
		 }},
		{TEXT("a hold"), [Self](AActor* On) { return UCataclysmSkillEffects::ApplyPin(Self, On, 3.0f); },
		 &UCataclysmSkillEffects::IsPinned},
		{TEXT("a silence"), [Self](AActor* On) { return UCataclysmSilence::ApplySilence(Self, On, 3.0f); },
		 &UCataclysmSilence::IsSilenced},
		{TEXT("a stun"),
		 [Self](AActor* On) { return UCataclysmSkillEffects::ApplyStun(Self, On, 3.0f, 0.0f, /*bStunIsDesigned=*/true); },
		 &UCataclysmSkillEffects::IsStunned},
		{TEXT("a fear"), [Self](AActor* On) { return UCataclysmFear::ApplyFear(Self, On, 3.0f, FVector::ZeroVector); },
		 &UCataclysmFear::IsFeared},
		{TEXT("a knockdown"),
		 [Self](AActor* On) { return UCataclysmSkillEffects::ApplyKnockdown(Self, On, 3.0f, 0.0f, /*bKnockdownIsDesigned=*/true); },
		 &UCataclysmSkillEffects::IsKnockedDown},
	};
	for (const bool bHeld : {false, true})
	{
		Player.Take(bHeld ? TArray<FSingularityPick>({{TEXT("Singularity_keystone_a_kC"), 1, 0}}) : TArray<FSingularityPick>());
		for (const FControl& Each : Controls)
		{
			ACataclysmEnemyCharacter* First = SingularityCreatureAt(World, 5.0f, 0.0f);
			ACataclysmEnemyCharacter* Near = SingularityCreatureAt(World, 5.0f, 1.5f);
			ACataclysmEnemyCharacter* Further = SingularityCreatureAt(World, 5.0f, 3.0f);
			TestTrue(FString::Printf(TEXT("set-up: %s lands"), Each.Name), Each.LayOn(First) && Each.Suffers(First));
			TestEqual(bHeld ? FString::Printf(TEXT("**%s is suffered by the enemy beside it**"), Each.Name)
							: FString::Printf(TEXT("control: %s stays on its enemy without the keystone"), Each.Name),
					  Each.Suffers(Near), bHeld);
			TestFalse(FString::Printf(TEXT("**%s does not pass on again to one 3 metres away**"), Each.Name),
					  Each.Suffers(Further));
			for (ACataclysmEnemyCharacter* Done : {First, Near, Further})
			{
				Done->Destroy();
			}
		}
	}
	return true;
}

CATACLYSM_SINGULARITY_NODE_TEST(FCataclysmSingularitySlowCrushTest,
	"Cataclysm.SingularityTree.AHitCrushesAnEnemyEachSecondForEachEnemyNearIt")
{
	SINGULARITY_CROWD_TEST_BEGINS();
	// SLOW CRUSH (Singularity_capstone_100, option 3): "An enemy you hit is crushed for 3 seconds: each second it takes 4% of that
	// hit's damage for each other enemy within 2 metres of it at that moment, up to 10 enemies. Only a larger hit replaces it."
	Player.Take({{TEXT("Singularity_capstone_100"), 1, 3}});
	ACataclysmEnemyCharacter* Struck = SingularityCreatureAt(World, 5.0f, 0.0f);
	ACataclysmEnemyCharacter* Near = SingularityCreatureAt(World, 5.0f, 1.5f);
	ACataclysmEnemyCharacter* Other = SingularityCreatureAt(World, 5.0f, -1.5f);
	SingularityHitOfUse(Player, Struck, 1);
	const float Plain = SingularityLost(Struck);
	TestTrue(TEXT("set-up: the hit deals damage"), Plain > 0.0f);
	CataclysmTestWorld::RunClock(World, 1.2f);
	TestEqual(TEXT("**8% of the hit after a second beside two others**"), SingularityLost(Struck) / Plain, 1.08f, 0.002f);
	// ONE OF THE TWO WALKS AWAY, and the next second counts who is there.
	Other->SetActorLocation(SingularityAreaPlace(5.0f, -8.0f));
	CataclysmTestWorld::RunClock(World, 1.0f);
	TestEqual(TEXT("**4% for the next, with one left**"), SingularityLost(Struck) / Plain, 1.12f, 0.002f);
	CataclysmTestWorld::RunClock(World, 3.0f);
	TestEqual(TEXT("**and it ends after the third second**"), SingularityLost(Struck) / Plain, 1.16f, 0.002f);
	TestEqual(TEXT("control: the enemy beside it takes nothing"), SingularityLost(Near), 0.0f);

	// AN EQUAL HIT DOES NOT REPLACE IT.
	SingularityHitOfUse(Player, Struck, 2);
	CataclysmTestWorld::RunClock(World, 1.5f);
	SingularityHitOfUse(Player, Struck, 3);
	CataclysmTestWorld::RunClock(World, 5.0f);
	TestEqual(TEXT("**an equal hit makes it last no longer: three seconds in all**"), SingularityLost(Struck) / Plain, 3.28f, 0.004f);
	return true;
}

CATACLYSM_SINGULARITY_NODE_TEST(FCataclysmSingularityQuickInThePressTest,
	"Cataclysm.SingularityTree.ASkillThatHitsACrowdShortensTheOtherSkillsCooldownsOncePerUse")
{
	SINGULARITY_CROWD_TEST_BEGINS();
	// QUICK IN THE PRESS (Singularity_capstone_50, option 3): "A skill that hits takes 2% off the remaining cooldown of your other
	// skills for each other enemy within 2 metres of the most crowded enemy it hit, up to 10 enemies. This happens once for each
	// use of the skill, and not for your basic attack."
	Player.Take({{TEXT("Singularity_capstone_50"), 1, 3}});
	ACataclysmEnemyCharacter* Alone = SingularityCreatureAt(World, 5.0f, 9.0f);
	ACataclysmEnemyCharacter* Crowded = SingularityCreatureAt(World, 5.0f, 0.0f);
	for (int32 Index = 0; Index < 5; ++Index)
	{
		SingularityCreatureAt(World, 6.0f, -0.8f + 0.4f * Index);
	}
	const auto LeftAfter = [&](TFunctionRef<void()> Do)
	{
		SingularityStartMovementCooldown(Player.System, 100.0f);
		const float Before = SingularityMovementCooldownOf(Player.System);
		Do();
		CataclysmTestWorld::RunClock(World, 0.1f);
		const float Left = SingularityMovementCooldownOf(Player.System) / Before;
		Player.System->RemoveActiveEffectsWithGrantedTags(
			FGameplayTagContainer(UCataclysmSkillSlots::CooldownTag(ECataclysmAbilitySlot::Movement)));
		return Left;
	};
	TestEqual(TEXT("control: a hit on an enemy alone takes nothing off"),
			  LeftAfter([&] { SingularityHitOfUse(Player, Alone, 1); }), 1.0f, 0.005f);
	TestEqual(TEXT("**10% off beside five others, by the most crowded enemy it hit**"), LeftAfter([&]
	{
		SingularityHitOfUse(Player, Alone, 2);
		SingularityHitOfUse(Player, Crowded, 2);
	}), 0.9f, 0.005f);
	TestEqual(TEXT("**nothing more for the same use**"), LeftAfter([&] { SingularityHitOfUse(Player, Crowded, 2); }), 1.0f, 0.005f);
	TestEqual(TEXT("**and nothing for the basic attack**"), LeftAfter([&]
	{
		SingularityHitOfUse(Player, Crowded, 3, /*bRepeats=*/false, ECataclysmAbilitySlot::BasicAttack);
	}), 1.0f, 0.005f);
	TestEqual(TEXT("**nor off the skill's own cooldown**"), LeftAfter([&]
	{
		SingularityHitOfUse(Player, Crowded, 4, /*bRepeats=*/false, ECataclysmAbilitySlot::Movement);
	}), 1.0f, 0.005f);
	return true;
}

CATACLYSM_SINGULARITY_NODE_TEST(FCataclysmSingularityPressedTooCloseTest,
	"Cataclysm.SingularityTree.AnEnemyYouHitMayStrikeAnotherEnemyInsteadOfYou")
{
	SINGULARITY_CROWD_TEST_BEGINS();
	// PRESSED TOO CLOSE (Singularity_capstone_25, option 3): "For 3 seconds after you hit an enemy, each of its hits on you has a 3%
	// chance for each other enemy within 2 metres of it, up to 10 enemies, to strike one of them instead."
	const CataclysmTestWorld::FScopedEvasionRoll NeverEvaded(99.0f);
	Player.Take({{TEXT("Singularity_capstone_25"), 1, 3}});
	Player.Set(NodeCombat::GetBlockChanceAttribute(), 0.0f);
	ACataclysmEnemyCharacter* Attacker = SingularityCreatureAt(World, 2.0f, 0.0f);
	ACataclysmEnemyCharacter* Near = SingularityCreatureAt(World, 2.0f, 1.5f);
	const auto StruckInstead = [&]
	{
		Player.SetHealthShare(1.0f);
		const float Before = SingularityLost(Near);
		UCataclysmSkillEffects::ApplyDirectDamage(Attacker, Player.Character, 40.0f, FCataclysmHitDelivery());
		const bool bOther = SingularityLost(Near) > Before;
		TestEqual(TEXT("one of the two takes the hit and the other does not"), Player.Health() < Player.MaxHealth(), !bOther);
		return bOther;
	};
	const FSingularityStrayRoll Roll(0.0f);
	TestFalse(TEXT("control: an enemy not hit yet strikes the player"), StruckInstead());
	SingularityHitOfUse(Player, Attacker, 1);
	TestTrue(TEXT("**once hit, its hit strikes the enemy beside it instead**"), StruckInstead());
	Roll.Set(3.1f);
	TestFalse(TEXT("**at a chance of 3% with one enemy near: not at 3.1**"), StruckInstead());
	Roll.Set(2.9f);
	TestTrue(TEXT("and at 2.9"), StruckInstead());
	CataclysmTestWorld::RunClock(World, 3.2f);
	Roll.Set(0.0f);
	TestFalse(TEXT("**and no longer after 3 seconds**"), StruckInstead());
	return true;
}

CATACLYSM_SINGULARITY_NODE_TEST(FCataclysmSingularityFreefallTest,
	"Cataclysm.SingularityTree.AMeleeAttackWithNoEnemyInReachFirstMovesYouToTheNearest")
{
	SINGULARITY_CROWD_TEST_BEGINS();
	// FREEFALL (Singularity_capstone_50, option 2): "When you use a melee attack with no enemy in its reach, you first move at once
	// to the nearest enemy within 8 metres, at most once every 3 seconds."
	UCataclysmStrikeSkill* Swing = SingularityAreaSkill<UCataclysmStrikeSkill>(
		Player, ECataclysmAbilitySlot::Heavy, TEXT("Radius=2; Angle=90"), TEXT("Type.Melee, Type.Strike"));
	if (!TestNotNull(TEXT("set-up: a melee attack"), Swing))
	{
		return false;
	}
	ACataclysmEnemyCharacter* Nearest = SingularityCreatureAt(World, 0.0f, 6.0f);
	ACataclysmEnemyCharacter* Further = SingularityCreatureAt(World, -7.5f, 0.0f);
	// HOW FAR THE PLAYER WENT when it is used from the origin.
	const auto Went = [&]
	{
		Player.Character->SetActorLocation(FVector::ZeroVector);
		Player.Set(NodeVital::GetManaAttribute(), Player.Get(NodeVital::GetMaxManaAttribute()));
		TestTrue(TEXT("set-up: it is used"),
				 Player.System->TryActivateAbility(Swing->GetCurrentAbilitySpecHandle(), /*bAllowRemoteActivation=*/false));
		const float Metres = SingularityAreaMetres(Player.Character, 0.0f);
		// LONGER THAN ONE ATTACK, and shorter than the 3 seconds.
		CataclysmTestWorld::RunClock(World, 1.5f);
		Player.System->CancelAllAbilities();
		return Metres;
	};
	Player.Take({});
	TestEqual(TEXT("control: without the choice the player stays"), Went(), 0.0f, 0.02f);
	Player.Take({{TEXT("Singularity_capstone_50"), 1, 2}});
	TestTrue(TEXT("**the player is moved**"), Went() > 3.0f);
	TestTrue(TEXT("**to the nearest enemy**"), SingularityAreaMetres(Player.Character, 0.0f, 6.0f) < 2.0f);
	TestEqual(TEXT("**not again within 3 seconds**"), Went(), 0.0f, 0.02f);
	CataclysmTestWorld::RunClock(World, 3.0f);
	TestTrue(TEXT("and again after them"), Went() > 3.0f);
	CataclysmTestWorld::RunClock(World, 3.1f);
	ACataclysmEnemyCharacter* Behind = SingularityCreatureAt(World, -1.5f, 0.0f);
	TestEqual(TEXT("**an enemy in reach, on any side, keeps the player there**"), Went(), 0.0f, 0.02f);
	Behind->Destroy();
	Swing->SkillTags = UCataclysmSkillShapes::TagsFromCell(TEXT("Type.Spell"));
	TestEqual(TEXT("control: a spell moves nobody"), Went(), 0.0f, 0.02f);
	Swing->SkillTags = UCataclysmSkillShapes::TagsFromCell(TEXT("Type.Melee, Type.Strike"));
	Nearest->SetActorLocation(SingularityAreaPlace(0.0f, 9.5f));
	Further->SetActorLocation(SingularityAreaPlace(-9.5f, 0.0f));
	TestEqual(TEXT("**nor is anyone gone to beyond 8 metres**"), Went(), 0.0f, 0.02f);
	return true;
}

CATACLYSM_SINGULARITY_NODE_TEST(FCataclysmSingularityOrbitTest,
	"Cataclysm.SingularityTree.AnEnemyProjectileIsCaughtCirclesYouAndDamagesTheFirstEnemyNear")
{
	SINGULARITY_CROWD_TEST_BEGINS();
	// ORBIT (Singularity_keystone_d_kB): "An enemy projectile that comes within 2 metres of you is caught and circles you, at most one
	// every 2 seconds and 3 at once. Each deals 100% of your weapon damage to the first enemy within 3 metres of you."
	const CataclysmTestWorld::FScopedEvasionRoll NeverEvaded(99.0f);
	ACataclysmEnemyCharacter* Archer = SingularityCreatureAt(World, 9.0f, 0.0f);
	Archer->SetAttackDamage(50.0f);
	const auto Fires = [&]
	{
		Player.SetHealthShare(1.0f);
		Player.Set(NodeCombat::GetBlockChanceAttribute(), 0.0f);
		ACataclysmProjectile* Shot = ACataclysmProjectile::Fire(
			Archer, SingularityAreaPlace(8.0f), SingularityAreaPlace(-2.0f), 30.0f, 2000.0f, /*InPierce=*/0, /*bInReturns=*/false,
			/*InDamagePercent=*/100.0f, UCataclysmSkillShapes::TagsFromCell(TEXT("Type.Projectile")), /*bInBurns=*/false);
		for (int32 Frame = 0; Frame < 60 && IsValid(Shot) && !Shot->bFinished; ++Frame)
		{
			Shot->Step(1.0f / 60.0f);
		}
		return Player.Health() < Player.MaxHealth();
	};
	const TArray<TWeakObjectPtr<ACataclysmProjectile>>& Circling = Player.System->Orbit.Circling;
	Player.Take({});
	UCataclysmOrbit::Step(Player.Character);
	TestTrue(TEXT("control: without the keystone the shot strikes the player"), Fires());

	Player.Take({{TEXT("Singularity_keystone_d_kB"), 1, 0}});
	UCataclysmOrbit::Step(Player.Character);
	TestFalse(TEXT("**the shot is caught before it strikes**"), Fires());
	TestEqual(TEXT("**and circles the player**"), Circling.Num(), 1);
	TestTrue(TEXT("seen"), Circling.Num() == 1 && Circling[0].IsValid() && Circling[0]->IsOnlySeen());
	TestTrue(TEXT("**the next one within 2 seconds strikes**"), Fires());
	for (int32 More = 2; More <= 3; ++More)
	{
		CataclysmTestWorld::RunClock(World, 2.1f);
		TestFalse(TEXT("after them it is caught"), Fires());
	}
	CataclysmTestWorld::RunClock(World, 2.1f);
	TestTrue(TEXT("**a fourth is not caught while three circle**"), Fires());
	TestEqual(TEXT("three circle"), Circling.Num(), 3);

	ACataclysmEnemyCharacter* Far = SingularityCreatureAt(World, 0.0f, 4.0f);
	UCataclysmOrbit::Step(Player.Character);
	TestEqual(TEXT("control: an enemy 4 metres away takes nothing"), SingularityLost(Far), 0.0f);
	Far->SetActorLocation(SingularityAreaPlace(0.0f, 2.5f));
	UCataclysmOrbit::Step(Player.Character);
	const float Weapon = UCataclysmNova::AmountFromWeaponDamage(100.0f, UCataclysmSkillEffects::WeaponDamageOf(Player.System));
	TestTrue(TEXT("set-up: a weapon with damage"), Weapon > 0.0f);
	TestEqual(TEXT("**one 2.5 metres away takes 100% of the weapon damage from each**"), SingularityLost(Far) / Weapon, 3.0f, 0.02f);
	TestEqual(TEXT("and none circles any more"), Circling.Num(), 0);

	// WITHERED TOUCH ON THE PLAYER LOWERS IT, as it lowers a nova: the damage is a share of the player's own weapon.
	const FGameplayTag Withered = UCataclysmSkillShapes::StatusTagFor(TEXT("Withered Touch"));
	Far->SetActorLocation(SingularityAreaPlace(0.0f, 4.0f));
	CataclysmTestWorld::RunClock(World, 2.1f);
	TestFalse(TEXT("set-up: another shot is caught"), Fires());
	TestTrue(TEXT("set-up: the player carries the curse"),
			 UCataclysmSkillEffects::ApplyTagForDuration(Archer, Player.Character, Withered, 60.0f)
				 && UCataclysmSkillEffects::HasTag(Player.Character, Withered));
	const float BeforeTheCursedOne = SingularityLost(Far);
	Far->SetActorLocation(SingularityAreaPlace(0.0f, 2.5f));
	UCataclysmOrbit::Step(Player.Character);
	TestEqual(TEXT("**under Withered Touch it deals 80% of that**"), (SingularityLost(Far) - BeforeTheCursedOne) / Weapon, 0.8f, 0.01f);
	return true;
}

CATACLYSM_SINGULARITY_NODE_TEST(FCataclysmSingularityLensTest,
	"Cataclysm.SingularityTree.ProjectilesTurnTowardTheMostCrowdedEnemyAheadAndPassThroughStaggeredOnes")
{
	SINGULARITY_CROWD_TEST_BEGINS();
	// LENS (Singularity_keystone_b_kC): "Until they first hit, your projectiles turn toward the enemy ahead of them, within 5 metres,
	// that has the most other enemies within 2 metres of it. They pass through staggered enemies."
	ACataclysmEnemyCharacter* Alone = SingularityCreatureAt(World, 3.0f, -2.0f);
	ACataclysmEnemyCharacter* Crowded = SingularityCreatureAt(World, 4.5f, 2.0f);
	SingularityCreatureAt(World, 4.5f, 3.8f);
	SingularityCreatureAt(World, 6.2f, 2.0f);
	const auto Shoots = [&](const FVector& To)
	{
		ACataclysmProjectile* Shot = ACataclysmProjectile::Fire(
			Player.Character, FVector::ZeroVector, To, 30.0f, 1000.0f, /*InPierce=*/0, /*bInReturns=*/false,
			/*InDamagePercent=*/100.0f, UCataclysmSkillShapes::TagsFromCell(TEXT("Type.Projectile, Type.Spell")), /*bInBurns=*/false);
		return Shot;
	};
	const auto Flies = [](ACataclysmProjectile* Shot)
	{
		for (int32 Frame = 0; Frame < 120 && IsValid(Shot) && !Shot->bFinished; ++Frame)
		{
			Shot->Step(1.0f / 60.0f);
		}
	};
	const FVector StraightAhead = SingularityAreaPlace(12.0f);
	Player.Take({});
	Flies(Shoots(StraightAhead));
	TestEqual(TEXT("control: without the keystone it flies past them"), SingularityLost(Crowded) + SingularityLost(Alone), 0.0f);

	Player.Take({{TEXT("Singularity_keystone_b_kC"), 1, 0}});
	ACataclysmProjectile* Shot = Shoots(StraightAhead);
	if (!TestNotNull(TEXT("set-up: a shot"), Shot))
	{
		return false;
	}
	Shot->Step(1.0f / 60.0f);
	TestTrue(TEXT("**it turns toward the most crowded enemy and not the nearer one alone**"), Shot->SoughtEnemy() == Crowded);
	Flies(Shot);
	TestTrue(TEXT("**and strikes it**"), SingularityLost(Crowded) > 0.0f);
	TestEqual(TEXT("the one alone is not struck"), SingularityLost(Alone), 0.0f);

	// PAST A STAGGERED ENEMY, away from the others.
	ACataclysmEnemyCharacter* Front = SingularityCreatureAt(World, -3.0f, 0.0f);
	ACataclysmEnemyCharacter* Back = SingularityCreatureAt(World, -6.0f, 0.0f);
	Flies(Shoots(SingularityAreaPlace(-12.0f)));
	const float Plain = SingularityLost(Front);
	TestTrue(TEXT("control: one that is not staggered stops it"), Plain > 0.0f && SingularityLost(Back) == 0.0f);
	SingularityUnstagger(Front);
	TestTrue(TEXT("set-up: staggered"), UCataclysmSkillEffects::ApplyStagger(Player.Character, Front));
	Flies(Shoots(SingularityAreaPlace(-12.0f)));
	TestEqual(TEXT("**a staggered one is struck, once**"), SingularityLost(Front) / Plain, 2.0f, 0.01f);
	TestTrue(TEXT("**and passed through: the one behind it is struck too**"), SingularityLost(Back) > 0.0f);
	return true;
}

#endif // WITH_AUTOMATION_TESTS
