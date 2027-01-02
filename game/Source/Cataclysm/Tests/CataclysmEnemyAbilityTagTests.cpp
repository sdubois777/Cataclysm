// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmCombatAttributeSet.h"
// For the shots an enemy fires carrying their tags into the air. Issue #666.
#include "AbilitySystem/CataclysmProjectile.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmSkillShape.h"
#include "AbilitySystem/CataclysmStatPipeline.h"
#include "AbilitySystem/CataclysmTeams.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "Character/CataclysmAbyssalWardenBossCharacter.h"
#include "Character/CataclysmAbyssalWardenCharacter.h"
#include "Character/CataclysmArcherCharacter.h"
#include "Character/CataclysmBruteCharacter.h"
#include "Character/CataclysmCenturionCharacter.h"
#include "Character/CataclysmCorruptedSentinelCharacter.h"
#include "Character/CataclysmDiverCharacter.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "Character/CataclysmGatekeeperCharacter.h"
#include "Character/CataclysmGraveGatekeeperCharacter.h"
#include "Character/CataclysmAbominationCharacter.h"
#include "Character/CataclysmGunnerCharacter.h"
#include "Character/CataclysmLichCharacter.h"
#include "Character/CataclysmPsykerCharacter.h"
#include "Character/CataclysmRiftDuelistCharacter.h"
#include "Character/CataclysmShieldbearerCharacter.h"
#include "Character/CataclysmSuccubusCharacter.h"
#include "Character/CataclysmAnglerCharacter.h"
#include "Character/CataclysmGorgeCharacter.h"
#include "Character/CataclysmSplintererCharacter.h"
#include "Character/CataclysmNailerCharacter.h"
#include "Character/CataclysmPallbearerCharacter.h"
#include "Character/CataclysmUnburiedCharacter.h"
#include "Character/CataclysmDroppedEyeCharacter.h"
#include "Character/CataclysmVoidNexusCharacter.h"
#include "Character/CataclysmWatcherCharacter.h"
#include "Character/CataclysmWarlordCharacter.h"
#include "Character/CataclysmWalkingGraveCharacter.h"
#include "Character/CataclysmWraithCharacter.h"
#include "Engine/World.h"
#include "GameplayTagsManager.h"
#include "Misc/ScopeExit.h"
#include "Tests/CataclysmTestWorld.h"

/**
 * Tests for enemy abilities carrying gameplay tags. Issue #519.
 *
 * WHAT WAS MISSING. A player's skill carries a tag list from the Tags column of
 * the weapon skill matrix, and an enemy's ability carried none, so nothing could
 * ask what an enemy attack is. The project owner asked for it on 2026-08-12.
 *
 * WHAT IT ALREADY COST. Whether a hit is area damage is read off the skill's own
 * tags, and the two enemy abilities that sweep a volume could not say so, so each
 * said it a second way at its call site by passing an area delivery. Those second
 * routes are gone and the tags are now the only answer, which is what makes the
 * evasion tests below load-bearing rather than decoration.
 */

namespace CataclysmEnemyTagTest
{
	using FShapes = UCataclysmSkillShapes;

	/** Every ability tag list in the game, with a name for the failure text. */
	struct FAbilityTags
	{
		const TCHAR* What;
		const TCHAR* Cell;
	};

	static const FAbilityTags EveryAbility[] = {
		{ TEXT("an enemy's basic attack"),
		  ACataclysmEnemyCharacter::BasicAttackTags },
		{ TEXT("a charge"), ACataclysmEnemyCharacter::ChargeTags },
		{ TEXT("the Brute's stomp"), ACataclysmBruteCharacter::StompTags },
		{ TEXT("the Brute's thrown rock"),
		  ACataclysmBruteCharacter::RockThrowTags },
		{ TEXT("the Abyssal Warden's molten roar"),
		  ACataclysmAbyssalWardenCharacter::MoltenRoarTags },
		{ TEXT("the Abyssal Warden's Split the Floor, as a boss"),
		  ACataclysmAbyssalWardenBossCharacter::SplitTags },
		// THE GATEKEEPER'S TWO WERE MISSING FROM THIS LIST, which is why the
		// audit for issue #1012 had to read the source rather than trust it. A
		// list calling itself "every ability tag list in the game" that is not
		// every one is worse than no list, because it reads as complete.
		{ TEXT("the Gatekeeper's Dread Cleave"),
		  ACataclysmGatekeeperCharacter::CleaveTags },
		{ TEXT("the Gatekeeper's Soul Harvest"),
		  ACataclysmGatekeeperCharacter::SoulHarvestTags },
		// THE THREE SHOTS, ADDED BY ISSUE #666, which gave them tags at all.
		// Until then each was fired with an empty list, so none could be here.
		{ TEXT("the Corrupted Sentinel's Siege Bolt"),
		  ACataclysmCorruptedSentinelCharacter::SiegeBoltTags },
		{ TEXT("the Corrupted Sentinel's Brimstone Mortar"),
		  ACataclysmCorruptedSentinelCharacter::BrimstoneMortarTags },
		{ TEXT("the Succubus's Soulfire"),
		  ACataclysmSuccubusCharacter::SoulfireTags },
		{ TEXT("the Gatekeeper's Soulfall"),
		  ACataclysmGatekeeperCharacter::SoulfallTags },
		// THE SIXTEEN ADDED ON 2026-12-10 (and the Reaping's, 2026-12-11), after the Archer, the Shieldbearer, the Lich,
		// the Psyker and the Death boss each gave their abilities tag lists without
		// being listed here. tools/tests/test_every_enemy_ability_tag_list_is_in_the_vocabulary_check.py
		// now fails when a header declares a tag list this array does not name.
		{ TEXT("the Archer's arrow"),
		  ACataclysmArcherCharacter::ArrowTags },
		{ TEXT("the Shieldbearer's Wide Swing"),
		  ACataclysmShieldbearerCharacter::WideSwingTags },
		{ TEXT("the Lich's Grave Bolt"),
		  ACataclysmLichCharacter::GraveBoltTags },
		{ TEXT("the Lich's Grave Burst"),
		  ACataclysmLichCharacter::GraveBurstTags },
		{ TEXT("the Psyker's Psychic Bolt"),
		  ACataclysmPsykerCharacter::PsychicBoltTags },
		{ TEXT("the Psyker's Psychic Pressure"),
		  ACataclysmPsykerCharacter::PsychicPressureTags },
		{ TEXT("the Psyker's pillar shot"),
		  ACataclysmPsykerCharacter::PillarShotTags },
		{ TEXT("the Psyker's Mind Lash"),
		  ACataclysmPsykerCharacter::MindLashTags },
		{ TEXT("the Psyker's Hurled Ruin"),
		  ACataclysmPsykerCharacter::HurledRuinTags },
		{ TEXT("the Psyker's Psychic Echo"),
		  ACataclysmPsykerCharacter::PsychicEchoTags },
		{ TEXT("the Psyker's Mind Rain"),
		  ACataclysmPsykerCharacter::MindRainTags },
		{ TEXT("the Psyker's Psychic Collapse"),
		  ACataclysmPsykerCharacter::PsychicCollapseTags },
		{ TEXT("the Psyker's Psychic Nova"),
		  ACataclysmPsykerCharacter::PsychicNovaTags },
		{ TEXT("the Death boss's Grave Grasp"),
		  ACataclysmGraveGatekeeperCharacter::GraveGraspTags },
		{ TEXT("the Death boss's Soul Siphon"),
		  ACataclysmGraveGatekeeperCharacter::SoulSiphonTags },
		{ TEXT("the Death boss's Throw"),
		  ACataclysmGraveGatekeeperCharacter::DeathSoulfallTags },
		{ TEXT("the Death boss's Reaping"),
		  ACataclysmGraveGatekeeperCharacter::ReapingTags },
		// THE CURSED ABOMINATION'S IN ITS LAIR, 2027-01-01. Its Sweep and its Fall carry the Gatekeeper's two lists.
		{ TEXT("the Cursed Abomination's Throw"),
		  ACataclysmAbominationCharacter::ThrowTags },
		// WAR'S SLICE 1b, 2026-12-11: the Gunner's, the Diver's and the Centurion's six.
		{ TEXT("the Gunner's Spread Shot"),
		  ACataclysmGunnerCharacter::SpreadShotTags },
		{ TEXT("the Gunner's The Eleven"),
		  ACataclysmGunnerCharacter::TheElevenTags },
		{ TEXT("the Diver's Dive"),
		  ACataclysmDiverCharacter::DiveTags },
		{ TEXT("the Diver's Wing Flap"),
		  ACataclysmDiverCharacter::WingFlapTags },
		{ TEXT("the Centurion's Sword Throw"),
		  ACataclysmCenturionCharacter::ThrowTags },
		{ TEXT("the Centurion's Return to the Sword"),
		  ACataclysmCenturionCharacter::ReturnTags },
		// THE WAR BOSS'S SLICE L2, 2026-12-12: the Warlord's Volley, arrows from his stands on two quarters.
		{ TEXT("the Warlord's Volley"),
		  ACataclysmWarlordCharacter::VolleyTags },
		// THE WRAITH'S SOUL GRAB, 2026-12-20: a ring at its own feet, melee, and Keyword.CC for its pull.
		{ TEXT("the Wraith's Soul Grab"),
		  ACataclysmWraithCharacter::SoulGrabTags },
		// THE RIFT DUELIST'S TWIN CUT, 2026-12-21: two cuts of a circle round where its target stood, melee.
		{ TEXT("the Rift Duelist's Twin Cut"),
		  ACataclysmRiftDuelistCharacter::TwinCutTags },
		// THE VOID'S BOSS, 2026-12-21: the Void Nexus's Devour, over its whole room.
		{ TEXT("the Void Nexus's Devour"),
		  ACataclysmVoidNexusCharacter::DevourTags },
		// AND ITS FLOOR BOSS AND ITS CASTER, 2026-12-23.
		{ TEXT("the Watcher's Stare"),
		  ACataclysmWatcherCharacter::StareTags },
		{ TEXT("a dropped eye's lane"),
		  ACataclysmDroppedEyeCharacter::LaneTags },
		{ TEXT("the Angler's Pull"),
		  ACataclysmAnglerCharacter::PullTags },
		{ TEXT("the Angler's Bolt"),
		  ACataclysmAnglerCharacter::BoltTags },
		{ TEXT("the Gorge's Bite"),
		  ACataclysmGorgeCharacter::BiteTags },
		{ TEXT("the Splinterer's Shard"),
		  ACataclysmSplintererCharacter::ShardTags },
		{ TEXT("the Unburied's burst"),
		  ACataclysmUnburiedCharacter::ComesUpTags },
		{ TEXT("the Pallbearer's coffin"),
		  ACataclysmPallbearerCharacter::CoffinTags },
		{ TEXT("the Nailer's nail"),
		  ACataclysmNailerCharacter::NailTags },
		{ TEXT("the Nailer's chains"),
		  ACataclysmNailerCharacter::ChainsTags },
		{ TEXT("the Walking Grave's fall"),
		  ACataclysmWalkingGraveCharacter::FallTags },
		{ TEXT("the Walking Grave's open grave"),
		  ACataclysmWalkingGraveCharacter::GraveTags },
	};

	/**
	 * Which enemy abilities count as melee. Issue #1012.
	 *
	 * THE RULE IS THE ONE ISSUE #999 SETTLED FOR THE PLAYER'S SKILLS, applied to
	 * the enemy's: an ability carrying `Type.Strike` carries `Type.Melee`. The
	 * project owner answered the two arguable cases on 2026-08-26.
	 *
	 *   is a charge melee?             yes -- it is a body making contact
	 *   is a point-blank boss attack?  yes -- otherwise a melee-scoped defence
	 *                                  stops ordinary swings and NOTHING a boss
	 *                                  does, because every boss attack is one
	 *
	 * THE THROWN ROCK IS THE ONE THAT IS NOT, and it is what makes a melee scope
	 * worth having. If everything were melee, a defence scoped to melee would be
	 * a defence scoped to nothing.
	 *
	 * WHY THIS IS PINNED PER ABILITY RATHER THAN DERIVED FROM THE STRIKE TAG.
	 * Deriving it would assert that the code agrees with itself. What is worth
	 * guarding is the DECISION -- that these six are melee and the five shots are not --
	 * so a creature added later has to be listed here on purpose.
	 */
	struct FMeleeExpectation
	{
		const TCHAR* What;
		const TCHAR* Cell;
		bool bIsMelee;
	};

	static const FMeleeExpectation MeleeByAbility[] = {
		{ TEXT("an enemy's basic attack"),
		  ACataclysmEnemyCharacter::BasicAttackTags, true },
		{ TEXT("a charge"), ACataclysmEnemyCharacter::ChargeTags, true },
		{ TEXT("the Brute's stomp"),
		  ACataclysmBruteCharacter::StompTags, true },
		{ TEXT("the Abyssal Warden's molten roar"),
		  ACataclysmAbyssalWardenCharacter::MoltenRoarTags, true },
		{ TEXT("the Gatekeeper's Dread Cleave"),
		  ACataclysmGatekeeperCharacter::CleaveTags, true },
		{ TEXT("the Gatekeeper's Soul Harvest"),
		  ACataclysmGatekeeperCharacter::SoulHarvestTags, true },
		{ TEXT("the Brute's thrown rock"),
		  ACataclysmBruteCharacter::RockThrowTags, false },
		// AND THE THREE SHOTS ISSUE #666 GAVE TAGS TO. None of them is melee.
		{ TEXT("the Corrupted Sentinel's Siege Bolt"),
		  ACataclysmCorruptedSentinelCharacter::SiegeBoltTags, false },
		{ TEXT("the Corrupted Sentinel's Brimstone Mortar"),
		  ACataclysmCorruptedSentinelCharacter::BrimstoneMortarTags, false },
		{ TEXT("the Succubus's Soulfire"),
		  ACataclysmSuccubusCharacter::SoulfireTags, false },
		{ TEXT("the Gatekeeper's Soulfall"),
		  ACataclysmGatekeeperCharacter::SoulfallTags, false },
		// AND THE WRAITH'S SOUL GRAB, a ring at its own feet as the stomp is: melee (2026-12-20).
		{ TEXT("the Wraith's Soul Grab"),
		  ACataclysmWraithCharacter::SoulGrabTags, true },
		// AND THE RIFT DUELIST'S TWIN CUT, which its two swords deal: melee (2026-12-21).
		{ TEXT("the Rift Duelist's Twin Cut"),
		  ACataclysmRiftDuelistCharacter::TwinCutTags, true },
	};

	/** How many names a cell lists, counted without asking the tag manager. */
	static int32 NamesIn(const TCHAR* Cell)
	{
		TArray<FString> Names;
		FString(Cell).ParseIntoArray(Names, TEXT(","), /*InCullEmpty=*/true);
		return Names.Num();
	}
}

#define CATACLYSM_TEST(TestClass, TestName) \
	IMPLEMENT_SIMPLE_AUTOMATION_TEST(TestClass, TestName, \
		EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter) \
	bool TestClass::RunTest(const FString& Parameters)

CATACLYSM_TEST(FCataclysmEnemyAbilityTagsExistTest,
	"Cataclysm.EnemyTags.EveryEnemyAbilityStatesTagsTheVocabularyKnows")
{
	using namespace CataclysmEnemyTagTest;

	// A MISSPELLED TAG IS DROPPED SILENTLY AND SCOPES NOTHING.
	// UCataclysmSkillShapes::TagsFromCell asks the tag manager for each name with
	// ErrorIfNotFound false, warns, and leaves it out. So a typo would compile,
	// run, and quietly make the Brute's stomp evadable. Counting the names in the
	// cell against the tags that came back is what catches it.
	for (const FAbilityTags& Ability : EveryAbility)
	{
		const int32 Stated = NamesIn(Ability.Cell);
		const FGameplayTagContainer Parsed = FShapes::TagsFromCell(Ability.Cell);

		TestTrue(FString::Printf(TEXT("%s states some tags"), Ability.What),
			Stated > 0);
		TestEqual(FString::Printf(
			TEXT("%s: every one of its %d tags is in the vocabulary (%s)"),
			Ability.What, Stated, Ability.Cell),
			Parsed.Num(), Stated);
	}

	return true;
}

CATACLYSM_TEST(FCataclysmEnemyAreaAbilitiesSaySoTest,
	"Cataclysm.EnemyTags.AnEnemysAreaAbilitiesSaySoInTheirOwnTags")
{
	using namespace CataclysmEnemyTagTest;

	// THE TAGS ARE THE ONLY ANSWER NOW. Both of these used to pass an area
	// delivery at the call site as well, which is the second route issue #519 was
	// opened to remove.
	TestTrue(TEXT("the Brute's stomp is area damage"),
		UCataclysmSkillEffects::IsAreaDamage(
			FShapes::TagsFromCell(ACataclysmBruteCharacter::StompTags)));
	TestTrue(TEXT("and so is the Abyssal Warden's molten roar"),
		UCataclysmSkillEffects::IsAreaDamage(FShapes::TagsFromCell(
			ACataclysmAbyssalWardenCharacter::MoltenRoarTags)));

	// AND THE ONES THAT TOUCH ONE TARGET ARE NOT, which is what makes the two
	// above a statement about those abilities rather than about every enemy hit.
	TestFalse(TEXT("an enemy's basic attack is not area damage"),
		UCataclysmSkillEffects::IsAreaDamage(
			FShapes::TagsFromCell(ACataclysmEnemyCharacter::BasicAttackTags)));
	TestFalse(TEXT("nor is a charge"),
		UCataclysmSkillEffects::IsAreaDamage(
			FShapes::TagsFromCell(ACataclysmEnemyCharacter::ChargeTags)));
	TestFalse(TEXT("nor is the Brute's thrown rock"),
		UCataclysmSkillEffects::IsAreaDamage(
			FShapes::TagsFromCell(ACataclysmBruteCharacter::RockThrowTags)));

	return true;
}

CATACLYSM_TEST(FCataclysmPsykerAreaAttacksAreAreaDamageTest,
	"Cataclysm.EnemyTags.ThePsykersEchoRainAndNovaAreAreaDamage")
{
	using namespace CataclysmEnemyTagTest;

	// THE OWNER'S RULE OF 2026-12-10: "if they're aoes then no", so an area is not
	// evaded. These three hit everything inside a radius, and until that day each
	// carried `Type.AOE` alone, which IsAreaDamage does not count, so a player with
	// evasion could evade them. The Grave Grasp was found the same way that day.
	TestTrue(TEXT("the Psyker's Psychic Echo is area damage"),
		UCataclysmSkillEffects::IsAreaDamage(
			FShapes::TagsFromCell(ACataclysmPsykerCharacter::PsychicEchoTags)));
	TestTrue(TEXT("and so is its Mind Rain"),
		UCataclysmSkillEffects::IsAreaDamage(
			FShapes::TagsFromCell(ACataclysmPsykerCharacter::MindRainTags)));
	TestTrue(TEXT("and so is its Psychic Nova"),
		UCataclysmSkillEffects::IsAreaDamage(
			FShapes::TagsFromCell(ACataclysmPsykerCharacter::PsychicNovaTags)));

	return true;
}

CATACLYSM_TEST(FCataclysmStompCannotBeEvadedTest,
	"Cataclysm.EnemyTags.ABrutesStompCannotBeEvadedBecauseOfItsTags")
{
	// THE GUARD FOR WHAT WAS REMOVED. The stomp's call site no longer says "this
	// is area damage"; its tags do. If they stopped reaching the hit, the stomp
	// would quietly become evadable and nothing else in the suite would notice --
	// no test anywhere covered this before issue #519.
	//
	// A DEFENDER AT 100% EVASION IS DECIDED RATHER THAN LIKELY. The roll is a
	// random number in [0, 100) compared with strictly less than, so at 100 it
	// always evades and no roll has to be pinned.
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	ACataclysmBruteCharacter* Brute = World->SpawnActor<ACataclysmBruteCharacter>(
		FVector::ZeroVector, FRotator::ZeroRotator);
	ACataclysmEnemyCharacter* Caught =
		World->SpawnActor<ACataclysmEnemyCharacter>(
			FVector(10000.0f, 0.0f, 0.0f), FRotator::ZeroRotator);
	if (!TestNotNull(TEXT("a Brute"), Brute)
		|| !TestNotNull(TEXT("something to catch"), Caught))
	{
		return false;
	}

	// On the player's side, so the Brute's sweep finds it as an enemy.
	Caught->SetGenericTeamId(UCataclysmTeams::IdFor(ECataclysmTeam::Players));
	Caught->SetHealth(100000.0f);

	// Moved rather than spawned close, because two capsules created at contact
	// distance push each other apart.
	Caught->SetActorLocation(FVector(ACataclysmBruteCharacter::StompRadiusCm * 0.4f,
									 0.0f, Caught->GetActorLocation().Z));

	UAbilitySystemComponent* Defence = Caught->GetAbilitySystemComponent();
	if (!TestNotNull(TEXT("the defender's ability system"), Defence))
	{
		return false;
	}
	// THE BRUTE NEEDS DAMAGE TO DEAL. A creature spawned without its archetype
	// row carries no attack damage, and a hit worth nothing is indistinguishable
	// from a hit that was evaded -- which is what the first run of this test
	// read as a failure.
	if (UAbilitySystemComponent* Offence = Brute->GetAbilitySystemComponent())
	{
		Offence->SetNumericAttributeBase(
			UCataclysmCombatAttributeSet::GetAttackDamageAttribute(), 1000.0f);
	}

	Defence->SetNumericAttributeBase(
		UCataclysmCombatAttributeSet::GetEvasionAttribute(), 100.0f);

	const auto HealthOf = [](const UAbilitySystemComponent* System)
	{
		return System->GetNumericAttribute(
			UCataclysmVitalAttributeSet::GetHealthAttribute());
	};

	const float Before = HealthOf(Defence);
	Brute->UseEnemyAbility(ACataclysmBruteCharacter::StompAbility, Caught,
						   FVector::ZeroVector);

	TestTrue(FString::Printf(
		TEXT("a stomp lands on a defender that evades everything (%.0f dealt)"),
		Before - HealthOf(Defence)),
		HealthOf(Defence) < Before);

	return true;
}

CATACLYSM_TEST(FCataclysmBasicAttackCanBeEvadedTest,
	"Cataclysm.EnemyTags.AnEnemysBasicAttackCanStillBeEvaded")
{
	// THE OTHER HALF, and without it the test above proves only that damage
	// happened. An ordinary swing is one blow at one target, so a defender that
	// evades everything takes nothing from it.
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	ACataclysmEnemyCharacter* Attacker =
		World->SpawnActor<ACataclysmEnemyCharacter>(
			FVector::ZeroVector, FRotator::ZeroRotator);
	ACataclysmEnemyCharacter* Defender =
		World->SpawnActor<ACataclysmEnemyCharacter>(
			FVector(200.0f, 0.0f, 0.0f), FRotator::ZeroRotator);
	if (!TestNotNull(TEXT("an attacker"), Attacker)
		|| !TestNotNull(TEXT("a defender"), Defender))
	{
		return false;
	}

	Defender->SetGenericTeamId(UCataclysmTeams::IdFor(ECataclysmTeam::Players));
	Defender->SetHealth(100000.0f);

	UAbilitySystemComponent* Offence = Attacker->GetAbilitySystemComponent();
	UAbilitySystemComponent* Defence = Defender->GetAbilitySystemComponent();
	if (!TestNotNull(TEXT("the attacker's ability system"), Offence)
		|| !TestNotNull(TEXT("the defender's ability system"), Defence))
	{
		return false;
	}

	// Enough damage that landing would be unmistakable.
	Offence->SetNumericAttributeBase(
		UCataclysmCombatAttributeSet::GetAttackDamageAttribute(), 1000.0f);
	Defence->SetNumericAttributeBase(
		UCataclysmCombatAttributeSet::GetEvasionAttribute(), 100.0f);
	// EVASION IS CAPPED AT 60 SINCE 2026-12-16, so high evasion alone no longer makes an evade certain: the roll is pinned at 0.
	const CataclysmTestWorld::FScopedEvasionRoll EvadesWhatItCan(0.0f);

	const float Before = Defence->GetNumericAttribute(
		UCataclysmVitalAttributeSet::GetHealthAttribute());
	Attacker->AttackTarget(Defender);

	TestEqual(TEXT("an ordinary swing is evaded entirely"),
		Defence->GetNumericAttribute(
			UCataclysmVitalAttributeSet::GetHealthAttribute()), Before);

	return true;
}

CATACLYSM_TEST(FCataclysmScopedModifierReachesAnEnemyAbilityTest,
	"Cataclysm.EnemyTags.AModifierScopedToOneKindOfEnemyAttackReachesOnlyThat")
{
	// THE CAPABILITY ISSUE #519 WAS OPENED FOR, asked directly. Its own words:
	// "Scoped stat modifiers. UCataclysmStatPipeline decides which modifiers
	// reach a hit from its tags. A modifier that should apply to one kind of
	// enemy attack and not another has nothing to match on."
	//
	// It has something to match on now. Nothing in the shipped game gives an
	// enemy a stat modifier yet, so this builds two and checks which arrive.
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	ACataclysmEnemyCharacter* Attacker =
		World->SpawnActor<ACataclysmEnemyCharacter>(
			FVector::ZeroVector, FRotator::ZeroRotator);
	ACataclysmEnemyCharacter* Defender =
		World->SpawnActor<ACataclysmEnemyCharacter>(
			FVector(200.0f, 0.0f, 0.0f), FRotator::ZeroRotator);
	if (!TestNotNull(TEXT("an attacker"), Attacker)
		|| !TestNotNull(TEXT("a defender"), Defender))
	{
		return false;
	}

	Defender->SetGenericTeamId(UCataclysmTeams::IdFor(ECataclysmTeam::Players));
	Defender->SetHealth(1000000.0f);

	UCataclysmAbilitySystemComponent* Offence =
		Cast<UCataclysmAbilitySystemComponent>(
			Attacker->GetAbilitySystemComponent());
	UAbilitySystemComponent* Defence = Defender->GetAbilitySystemComponent();
	if (!TestNotNull(TEXT("the attacker's ability system"), Offence)
		|| !TestNotNull(TEXT("the defender's ability system"), Defence))
	{
		return false;
	}

	Offence->SetNumericAttributeBase(
		UCataclysmCombatAttributeSet::GetAttackDamageAttribute(), 1000.0f);

	const auto HealthOf = [Defence]()
	{
		return Defence->GetNumericAttribute(
			UCataclysmVitalAttributeSet::GetHealthAttribute());
	};

	const auto SwingFor = [&]()
	{
		const float Before = HealthOf();
		Attacker->AttackTarget(Defender);
		return Before - HealthOf();
	};

	// What one swing is worth before anything scopes to it.
	const float Plain = SwingFor();
	if (!TestTrue(TEXT("an ordinary swing deals something to measure against"),
		Plain > 0.0f))
	{
		return false;
	}

	const auto Scoped = [](const TCHAR* TagName)
	{
		FCataclysmStatModifier Modifier;
		Modifier.Bucket = ECataclysmStatBucket::Increased;
		Modifier.Source = ECataclysmModifierSource::GearAffix;
		Modifier.Value = 100.0f;
		Modifier.RequiredTags.AddTag(
			UGameplayTagsManager::Get().RequestGameplayTag(
				FName(TagName), /*ErrorIfNotFound=*/false));
		return Modifier;
	};

	// A TAG THE BASIC ATTACK DOES NOT CARRY. It is Type.Strike and Type.Melee;
	// a projectile it is not.
	Offence->AddStatModifier(Scoped(TEXT("Type.Projectile")));
	TestEqual(TEXT("a modifier scoped to a tag the swing lacks does nothing"),
		SwingFor(), Plain, 1.0f);

	// AND ONE IT DOES CARRY DOUBLES IT.
	Offence->AddStatModifier(Scoped(TEXT("Type.Melee")));
	TestEqual(TEXT("and one scoped to a tag it carries doubles the swing"),
		SwingFor(), Plain * 2.0f, 1.0f);

	return true;
}

/**
 * Which enemy abilities count as melee, and which one does not.
 *
 * WHY THIS EXISTS. Issue #1012. The project owner decided on 2026-08-26 that a
 * melee-scoped bonus should reach every enemy ability carrying `Type.Strike`,
 * which is the rule issue #999 settled for the player's own skills. Before that
 * decision only ONE of the seven carried `Type.Melee` -- the basic attack -- so
 * a defence scoped to melee would have stopped an ordinary swing and nothing
 * any boss in the game does.
 *
 * THE FAILURE THIS CATCHES IS SILENT AND IS NOT A CRASH. A modifier scoped to a
 * tag no ability carries is built, applied and simply never matched. Nothing at
 * run time reports it, and the character is quietly worse.
 */
CATACLYSM_TEST(FCataclysmEnemyMeleeAbilitiesSaySoTest,
	"Cataclysm.EnemyTags.EveryEnemyStrikeSaysItIsMeleeAndTheThrownRockDoesNot")
{
	using namespace CataclysmEnemyTagTest;

	for (const FMeleeExpectation& Ability : MeleeByAbility)
	{
		const FGameplayTagContainer Tags = FShapes::TagsFromCell(Ability.Cell);
		const bool bSaysMelee = Tags.HasTag(
			FGameplayTag::RequestGameplayTag(FName(TEXT("Type.Melee")),
											 /*ErrorIfNotFound=*/false));

		TestEqual(*FString::Printf(
				TEXT("%s %s melee"), Ability.What,
				Ability.bIsMelee ? TEXT("is") : TEXT("is not")),
			bSaysMelee, Ability.bIsMelee);
	}

	// AND THE STRIKE TAG IS WHAT DECIDES IT, which is the rule rather than the
	// list. Stated separately so a creature added later fails HERE, with a
	// message naming the rule, rather than only in the list above.
	for (const FAbilityTags& Ability : EveryAbility)
	{
		const FGameplayTagContainer Tags = FShapes::TagsFromCell(Ability.Cell);
		const bool bStrikes = Tags.HasTag(
			FGameplayTag::RequestGameplayTag(FName(TEXT("Type.Strike")),
											 /*ErrorIfNotFound=*/false));
		const bool bMelee = Tags.HasTag(
			FGameplayTag::RequestGameplayTag(FName(TEXT("Type.Melee")),
											 /*ErrorIfNotFound=*/false));

		TestEqual(*FString::Printf(
				TEXT("%s carries Type.Melee exactly when it carries Type.Strike"),
				Ability.What),
			bMelee, bStrikes);
	}

	return true;
}

CATACLYSM_TEST(FCataclysmEnemyShotsAreRangedTest,
	"Cataclysm.EnemyTags.EveryEnemyAbilityHasARulingOnWhetherItIsRangedAndWhetherItIsASpell")
{
	using namespace CataclysmEnemyTagTest;

	// WHICH ENEMY ABILITIES STRIKE FROM RANGE, AND WHICH ARE SPELLS. Issue #666.
	// Pinned per ability for the reason the melee list is: what is worth guarding
	// is the decision, so a creature added later has to be listed here on
	// purpose. That Soulfire is the one spell follows the project owner's answer
	// of 2026-09-11 that every Succubus ability is a spell: it is her only hit.
	//
	// RENAMED ON 2026-12-10 from AnEnemysShotsAreRangedAndOnlySoulfireIsASpell, when
	// the sixteen lists missing from EveryAbility were added: the Lich's Grave Bolt
	// and Grave Burst carry Type.Spell, so Soulfire is no longer the only spell. The
	// sixteen answers below were READ FROM EACH LIST AS ITS CREATURE SHIPPED, not
	// ruled again; the coordinating session's GO of that day.
	struct FSourceExpectation
	{
		const TCHAR* What;
		const TCHAR* Cell;
		bool bIsRanged;
		bool bIsSpell;
	};
	static const FSourceExpectation Expectations[] = {
		{ TEXT("an enemy's basic attack"),
		  ACataclysmEnemyCharacter::BasicAttackTags, false, false },
		{ TEXT("a charge"), ACataclysmEnemyCharacter::ChargeTags, false, false },
		{ TEXT("the Brute's stomp"), ACataclysmBruteCharacter::StompTags, false, false },
		{ TEXT("the Brute's thrown rock"),
		  ACataclysmBruteCharacter::RockThrowTags, true, false },
		{ TEXT("the Abyssal Warden's molten roar"),
		  ACataclysmAbyssalWardenCharacter::MoltenRoarTags, false, false },
		{ TEXT("the Abyssal Warden's Split the Floor, as a boss"),
		  ACataclysmAbyssalWardenBossCharacter::SplitTags, false, false },
		{ TEXT("the Gatekeeper's Dread Cleave"),
		  ACataclysmGatekeeperCharacter::CleaveTags, false, false },
		{ TEXT("the Gatekeeper's Soul Harvest"),
		  ACataclysmGatekeeperCharacter::SoulHarvestTags, false, false },
		{ TEXT("the Gatekeeper's Soulfall"),
		  ACataclysmGatekeeperCharacter::SoulfallTags, true, false },
		{ TEXT("the Corrupted Sentinel's Siege Bolt"),
		  ACataclysmCorruptedSentinelCharacter::SiegeBoltTags, true, false },
		{ TEXT("the Corrupted Sentinel's Brimstone Mortar"),
		  ACataclysmCorruptedSentinelCharacter::BrimstoneMortarTags, true, false },
		{ TEXT("the Succubus's Soulfire"),
		  ACataclysmSuccubusCharacter::SoulfireTags, true, true },
		// THE SIXTEEN ADDED ON 2026-12-10, read from their lists (see above).
		{ TEXT("the Archer's arrow"),
		  ACataclysmArcherCharacter::ArrowTags, true, false },
		{ TEXT("the Shieldbearer's Wide Swing"),
		  ACataclysmShieldbearerCharacter::WideSwingTags, false, false },
		{ TEXT("the Lich's Grave Bolt"),
		  ACataclysmLichCharacter::GraveBoltTags, true, true },
		{ TEXT("the Lich's Grave Burst"),
		  ACataclysmLichCharacter::GraveBurstTags, false, true },
		{ TEXT("the Psyker's Psychic Bolt"),
		  ACataclysmPsykerCharacter::PsychicBoltTags, true, false },
		{ TEXT("the Psyker's Psychic Pressure"),
		  ACataclysmPsykerCharacter::PsychicPressureTags, false, false },
		{ TEXT("the Psyker's pillar shot"),
		  ACataclysmPsykerCharacter::PillarShotTags, true, false },
		{ TEXT("the Psyker's Mind Lash"),
		  ACataclysmPsykerCharacter::MindLashTags, false, false },
		{ TEXT("the Psyker's Hurled Ruin"),
		  ACataclysmPsykerCharacter::HurledRuinTags, true, false },
		{ TEXT("the Psyker's Psychic Echo"),
		  ACataclysmPsykerCharacter::PsychicEchoTags, true, false },
		{ TEXT("the Psyker's Mind Rain"),
		  ACataclysmPsykerCharacter::MindRainTags, true, false },
		{ TEXT("the Psyker's Psychic Collapse"),
		  ACataclysmPsykerCharacter::PsychicCollapseTags, false, false },
		{ TEXT("the Psyker's Psychic Nova"),
		  ACataclysmPsykerCharacter::PsychicNovaTags, true, false },
		{ TEXT("the Death boss's Grave Grasp"),
		  ACataclysmGraveGatekeeperCharacter::GraveGraspTags, true, false },
		{ TEXT("the Death boss's Soul Siphon"),
		  ACataclysmGraveGatekeeperCharacter::SoulSiphonTags, true, false },
		{ TEXT("the Death boss's Throw"),
		  ACataclysmGraveGatekeeperCharacter::DeathSoulfallTags, true, false },
		{ TEXT("the Death boss's Reaping"),
		  ACataclysmGraveGatekeeperCharacter::ReapingTags, true, false },
		{ TEXT("the Cursed Abomination's Throw"),
		  ACataclysmAbominationCharacter::ThrowTags, true, false },
		// WAR'S SLICE 1b, read from each list as it was built: a projectile or Type.Ranged is ranged; none is a spell.
		{ TEXT("the Gunner's Spread Shot"),
		  ACataclysmGunnerCharacter::SpreadShotTags, true, false },
		{ TEXT("the Gunner's The Eleven"),
		  ACataclysmGunnerCharacter::TheElevenTags, true, false },
		{ TEXT("the Diver's Dive"),
		  ACataclysmDiverCharacter::DiveTags, false, false },
		{ TEXT("the Diver's Wing Flap"),
		  ACataclysmDiverCharacter::WingFlapTags, false, false },
		{ TEXT("the Centurion's Sword Throw"),
		  ACataclysmCenturionCharacter::ThrowTags, true, false },
		{ TEXT("the Centurion's Return to the Sword"),
		  ACataclysmCenturionCharacter::ReturnTags, false, false },
		// THE WAR BOSS'S SLICE L2: Type.Ranged makes it ranged, as Mind Rain's; arrows are no spell.
		{ TEXT("the Warlord's Volley"),
		  ACataclysmWarlordCharacter::VolleyTags, true, false },
		// THE WRAITH'S SOUL GRAB, 2026-12-20: a ring at its own feet, neither ranged nor a spell.
		{ TEXT("the Wraith's Soul Grab"),
		  ACataclysmWraithCharacter::SoulGrabTags, false, false },
		// THE RIFT DUELIST'S TWIN CUT, 2026-12-21: two swords, neither ranged nor a spell.
		{ TEXT("the Rift Duelist's Twin Cut"),
		  ACataclysmRiftDuelistCharacter::TwinCutTags, false, false },
		// THE VOID NEXUS'S DEVOUR: Type.Ranged makes it ranged, as the Death boss's Throw, and it is no spell.
		{ TEXT("the Void Nexus's Devour"),
		  ACataclysmVoidNexusCharacter::DevourTags, true, false },
		{ TEXT("the Watcher's Stare"),
		  ACataclysmWatcherCharacter::StareTags, true, false },
		{ TEXT("a dropped eye's lane"),
		  ACataclysmDroppedEyeCharacter::LaneTags, true, false },
		{ TEXT("the Angler's Pull"),
		  ACataclysmAnglerCharacter::PullTags, true, false },
		{ TEXT("the Angler's Bolt"),
		  ACataclysmAnglerCharacter::BoltTags, true, true },
		{ TEXT("the Gorge's Bite"),
		  ACataclysmGorgeCharacter::BiteTags, false, false },
		{ TEXT("the Splinterer's Shard"),
		  ACataclysmSplintererCharacter::ShardTags, true, false },
		{ TEXT("the Unburied's burst"),
		  ACataclysmUnburiedCharacter::ComesUpTags, false, false },
		{ TEXT("the Pallbearer's coffin"),
		  ACataclysmPallbearerCharacter::CoffinTags, false, false },
		{ TEXT("the Nailer's nail"),
		  ACataclysmNailerCharacter::NailTags, true, false },
		// OF ITS NAILS IN THE FLOOR, up to 14 m from it: from range, as the Angler's Pull and the Death boss's Grave Grasp.
		{ TEXT("the Nailer's chains"),
		  ACataclysmNailerCharacter::ChainsTags, true, false },
		{ TEXT("the Walking Grave's fall"),
		  ACataclysmWalkingGraveCharacter::FallTags, false, false },
		{ TEXT("the Walking Grave's open grave"),
		  ACataclysmWalkingGraveCharacter::GraveTags, true, false },
	};

	// EVERY LIST IN THE GAME HAS AN ANSWER HERE, or one added to the list at the
	// top of this file without a decision would pass unnoticed.
	TestEqual(TEXT("every ability tag list in the game has an expectation here"),
		static_cast<int32>(UE_ARRAY_COUNT(Expectations)),
		static_cast<int32>(UE_ARRAY_COUNT(EveryAbility)));

	for (const FSourceExpectation& Expect : Expectations)
	{
		const FGameplayTagContainer Tags = FShapes::TagsFromCell(Expect.Cell);
		TestEqual(*FString::Printf(TEXT("%s strikes from range"), Expect.What),
			UCataclysmSkillEffects::IsRanged(Tags), Expect.bIsRanged);
		TestEqual(*FString::Printf(TEXT("%s is a spell"), Expect.What),
			UCataclysmSkillEffects::IsSpell(Tags), Expect.bIsSpell);
	}

	return true;
}

CATACLYSM_TEST(FCataclysmEnemyShotsCarryTheirTagsTest,
	"Cataclysm.EnemyTags.AnEnemysShotsCarryTheirTagsIntoTheAir")
{
	// THE LISTS ARE ONLY WORDS UNTIL A SHOT CARRIES THEM. Every shot below was
	// fired with an empty list until issue #666, and a creature that went back
	// to one would still pass every test above. What a projectile carries is
	// what `UCataclysmSkillEffects::ApplyHit` reads when it lands.
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride =
		ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	ACataclysmEnemyCharacter* Target = World->SpawnActor<ACataclysmEnemyCharacter>(
		FVector(800.0f, 0.0f, 0.0f), FRotator::ZeroRotator, Params);
	ACataclysmCorruptedSentinelCharacter* Sentinel =
		World->SpawnActor<ACataclysmCorruptedSentinelCharacter>(
			FVector::ZeroVector, FRotator::ZeroRotator, Params);
	ACataclysmSuccubusCharacter* Succubus =
		World->SpawnActor<ACataclysmSuccubusCharacter>(
			FVector(0.0f, 3000.0f, 0.0f), FRotator::ZeroRotator, Params);
	ACataclysmGatekeeperCharacter* Gatekeeper =
		World->SpawnActor<ACataclysmGatekeeperCharacter>(
			FVector(0.0f, -3000.0f, 0.0f), FRotator::ZeroRotator, Params);
	if (!TestNotNull(TEXT("a target"), Target)
		|| !TestNotNull(TEXT("a Corrupted Sentinel"), Sentinel)
		|| !TestNotNull(TEXT("a Succubus"), Succubus)
		|| !TestNotNull(TEXT("a Gatekeeper"), Gatekeeper))
	{
		return false;
	}
	Target->SetGenericTeamId(UCataclysmTeams::IdFor(ECataclysmTeam::Players));

	const auto Carries = [this](const ACataclysmProjectile* Shot, const TCHAR* What,
								const TCHAR* Cell)
	{
		if (!TestNotNull(*FString::Printf(TEXT("%s fired a projectile"), What), Shot))
		{
			return;
		}
		TestTrue(*FString::Printf(TEXT("%s carries its own tags (%s)"), What, Cell),
			Shot->FiringSkillTags().HasAllExact(UCataclysmSkillShapes::TagsFromCell(Cell)));
	};

	const FVector Aim = Target->GetActorLocation();

	Sentinel->UseEnemyAbility(ACataclysmCorruptedSentinelCharacter::SiegeBoltAbility,
							  Target, Aim);
	Carries(Sentinel->LastShotFired.Get(), TEXT("the Siege Bolt"),
		ACataclysmCorruptedSentinelCharacter::SiegeBoltTags);

	Sentinel->UseEnemyAbility(
		ACataclysmCorruptedSentinelCharacter::BrimstoneMortarAbility, Target, Aim);
	Carries(Sentinel->LastShotFired.Get(), TEXT("the Brimstone Mortar"),
		ACataclysmCorruptedSentinelCharacter::BrimstoneMortarTags);

	Succubus->UseEnemyAbility(ACataclysmSuccubusCharacter::SoulfireAbility, Target, Aim);
	Carries(Succubus->LastShotFired.Get(), TEXT("Soulfire"),
		ACataclysmSuccubusCharacter::SoulfireTags);

	Gatekeeper->UseEnemyAbility(ACataclysmGatekeeperCharacter::SoulfallAbility,
								Target, Aim);
	Carries(Gatekeeper->LastGoutLobbed.Get(), TEXT("Soulfall"),
		ACataclysmGatekeeperCharacter::SoulfallTags);

	return true;
}

#endif // WITH_AUTOMATION_TESTS
