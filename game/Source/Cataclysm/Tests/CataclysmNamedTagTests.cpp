// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmCommand.h"
#include "AbilitySystem/CataclysmDamageCalculation.h"
#include "AbilitySystem/CataclysmDebuffs.h"
#include "AbilitySystem/CataclysmFear.h"
#include "AbilitySystem/CataclysmFervour.h"
#include "AbilitySystem/CataclysmNamedTag.h"
#include "AbilitySystem/CataclysmNecromancerArmy.h"
#include "AbilitySystem/CataclysmRemains.h"
#include "AbilitySystem/CataclysmSilence.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmSkillTemplate.h"
#include "AbilitySystem/CataclysmTeams.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "Engine/World.h"
#include "GameplayTagContainer.h"
#include "GameplayTagsManager.h"
#include "Interface/CataclysmCombatOverlay.h"
#include "Misc/ScopeExit.h"
#include "Tests/CataclysmTestWorld.h"

/**
 * Issue #3032: a tag that is asked for by its name is searched for in the tag list until it is found, and then kept
 * (`FCataclysmNamedTag`). What these tests cannot see is a search the game makes directly from the engine's tag list;
 * `tools/tests/test_a_fixed_tag_is_searched_for_once.py` reads the source for those.
 */
namespace CataclysmNamedTagTest
{
	/** A function that answers with one fixed tag, and the tag's name as the design lists it. */
	struct FFixedAnswer
	{
		const TCHAR* Function;
		FGameplayTag (*Ask)();
		const TCHAR* Tag;
	};

	/** Every such function a test can call. The three in `CataclysmMinion.cpp` are private to that file. */
	const FFixedAnswer FixedAnswers[] = {
		{TEXT("SkillEffects::SpellTag"), &UCataclysmSkillEffects::SpellTag, TEXT("Type.Spell")},
		{TEXT("SkillEffects::BurnTag"), &UCataclysmSkillEffects::BurnTag, TEXT("Keyword.DoT.Burn")},
		{TEXT("SkillEffects::StunnedTag"), &UCataclysmSkillEffects::StunnedTag, TEXT("State.Stunned")},
		{TEXT("SkillEffects::StunImmuneTag"), &UCataclysmSkillEffects::StunImmuneTag, TEXT("State.StunImmune")},
		{TEXT("SkillEffects::KnockedDownTag"), &UCataclysmSkillEffects::KnockedDownTag, TEXT("State.KnockedDown")},
		{TEXT("SkillEffects::PinnedTag"), &UCataclysmSkillEffects::PinnedTag, TEXT("State.Pinned")},
		{TEXT("SkillEffects::StaggeredTag"), &UCataclysmSkillEffects::StaggeredTag, TEXT("State.Staggered")},
		{TEXT("SkillEffects::UntargetableTag"), &UCataclysmSkillEffects::UntargetableTag, TEXT("State.Untargetable")},
		{TEXT("SkillEffects::DeadTag"), &UCataclysmSkillEffects::DeadTag, TEXT("State.Dead")},
		{TEXT("Debuffs::BleedTag"), &UCataclysmDebuffs::BleedTag, TEXT("Keyword.DoT.Bleed")},
		{TEXT("Debuffs::NecrosisTag"), &UCataclysmDebuffs::NecrosisTag, TEXT("Keyword.DoT.Necrosis")},
		{TEXT("Debuffs::CrippleTag"), &UCataclysmDebuffs::CrippleTag, TEXT("Status.Debuff.Cripple")},
		{TEXT("Debuffs::WeakenTag"), &UCataclysmDebuffs::WeakenTag, TEXT("Status.Debuff.Weaken")},
		{TEXT("Debuffs::DamageOverTimeTag"), &UCataclysmDebuffs::DamageOverTimeTag, TEXT("Keyword.DoT")},
		{TEXT("Debuffs::VoidSplinterTag"), &UCataclysmDebuffs::VoidSplinterTag, TEXT("Keyword.DoT.VoidSplinter")},
		{TEXT("Fear::FearedTag"), &UCataclysmFear::FearedTag, TEXT("State.Feared")},
		{TEXT("Fear::FearImmuneTag"), &UCataclysmFear::FearImmuneTag, TEXT("State.FearImmune")},
		{TEXT("Silence::SilencedTag"), &UCataclysmSilence::SilencedTag, TEXT("State.Silenced")},
		{TEXT("Teams::MadnessTag"), &UCataclysmTeams::MadnessTag, TEXT("Status.Debuff.Madness")},
		{TEXT("Command::QuarryTag"), &UCataclysmCommand::QuarryTag, TEXT("Status.Debuff.Quarry")},
		{TEXT("NecromancerArmy::PermanentTag"), &UCataclysmNecromancerArmy::PermanentTag, TEXT("Minion.Permanent")},
		{TEXT("Remains::RaisedOnRemainsTag"), &UCataclysmRemains::RaisedOnRemainsTag, TEXT("Minion.RaisedOnRemains")},
		{TEXT("SkillTemplate::SpentFervourTag"), &UCataclysmSkillTemplate::SpentFervourTag, TEXT("Use.SpentFervour")},
		{TEXT("Fervour::LeechTag"), &UCataclysmFervour::LeechTag, TEXT("Keyword.Leech")},
		{TEXT("Fervour::RegenerationTag"), &UCataclysmFervour::RegenerationTag, TEXT("Keyword.Regeneration")},
		{TEXT("DamageCalculation::AreaDamageTag"), &UCataclysmDamageCalculation::AreaDamageTag, TEXT("Type.AOE")},
		{TEXT("DamageCalculation::DamageOverTimeTag"), &UCataclysmDamageCalculation::DamageOverTimeTag,
			TEXT("Keyword.DoT")},
		{TEXT("DamageCalculation::MeleeTag"), &UCataclysmDamageCalculation::MeleeTag, TEXT("Type.Melee")},
		{TEXT("DamageCalculation::RangedTag"), &UCataclysmDamageCalculation::RangedTag, TEXT("Type.Ranged")},
		{TEXT("DamageCalculation::ProjectileTag"), &UCataclysmDamageCalculation::ProjectileTag, TEXT("Type.Projectile")},
		{TEXT("DamageCalculation::NoCriticalStrikeTag"), &UCataclysmDamageCalculation::NoCriticalStrikeTag,
			TEXT("Keyword.NoCrit")},
		{TEXT("DamageCalculation::NoPenetrationTag"), &UCataclysmDamageCalculation::NoPenetrationTag,
			TEXT("Keyword.NoPenetration")},
		{TEXT("DamageCalculation::NoWeaponSubTypeTag"), &UCataclysmDamageCalculation::NoWeaponSubTypeTag,
			TEXT("Keyword.NoWeaponSubType")},
		{TEXT("DamageCalculation::NoLeechTag"), &UCataclysmDamageCalculation::NoLeechTag, TEXT("Keyword.NoLeech")},
		{TEXT("DamageCalculation::NoRetaliationTag"), &UCataclysmDamageCalculation::NoRetaliationTag,
			TEXT("Keyword.NoRetaliation")},
		{TEXT("DamageCalculation::ElementIsForColourOnlyTag"), &UCataclysmDamageCalculation::ElementIsForColourOnlyTag,
			TEXT("Data.ElementIsForColourOnly")},
		{TEXT("DamageCalculation::SkillCritChanceDataTag"), &UCataclysmDamageCalculation::SkillCritChanceDataTag,
			TEXT("Data.SkillCritChance")},
	};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmNamedTagIsKeptOnceFoundTest,
	"Cataclysm.NamedTag.ATagIsSearchedForUntilItIsFoundAndThenKept",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmNamedTagIsKeptOnceFoundTest::RunTest(const FString&)
{
	const FGameplayTag Listed =
		UGameplayTagsManager::Get().RequestGameplayTag(FName(TEXT("State.Stunned")), /*ErrorIfNotFound=*/false);
	if (!TestTrue(TEXT("set-up: State.Stunned is in the tag list"), Listed.IsValid()))
	{
		return false;
	}

	// A NEW ONE HAS SEARCHED FOR NOTHING YET. Its first question searches, and no later one does.
	const FCataclysmNamedTag Stunned(TEXT("State.Stunned"));
	const int32 BeforeTheFirst = FCataclysmNamedTag::SearchesForTests();
	TestEqual(TEXT("The first question answers with the tag of that name"), Stunned.Get().ToString(),
		Listed.ToString());
	TestEqual(TEXT("and searches the tag list once"), FCataclysmNamedTag::SearchesForTests() - BeforeTheFirst, 1);
	for (int32 Ask = 0; Ask < 3; ++Ask)
	{
		TestEqual(TEXT("A later question answers with the same tag"), Stunned.Get().ToString(), Listed.ToString());
	}
	TestEqual(TEXT("and three later ones search no more"), FCataclysmNamedTag::SearchesForTests() - BeforeTheFirst, 1);

	// A NAME THE LIST DOES NOT HAVE IS SEARCHED FOR EACH TIME, so a tag that is added later is found.
	const FCataclysmNamedTag Unlisted(TEXT("State.NoSuchStateIsListed"));
	const int32 BeforeTheUnlisted = FCataclysmNamedTag::SearchesForTests();
	for (int32 Ask = 0; Ask < 3; ++Ask)
	{
		TestFalse(TEXT("A name that the tag list does not have answers with no tag"), Unlisted.Get().IsValid());
	}
	TestEqual(TEXT("and is searched for at each of the three questions"),
		FCataclysmNamedTag::SearchesForTests() - BeforeTheUnlisted, 3);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmNamedTagEveryFixedAnswerIsKeptTest,
	"Cataclysm.NamedTag.EveryFunctionThatAnswersWithOneTagKeepsIt",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmNamedTagEveryFixedAnswerIsKeptTest::RunTest(const FString&)
{
	using namespace CataclysmNamedTagTest;

	// ASKED ONCE FIRST, so that each has found its tag from here on, whatever an earlier test in this editor asked for.
	for (const FFixedAnswer& Each : FixedAnswers)
	{
		TestEqual(FString::Printf(TEXT("%s answers with its tag"), Each.Function), Each.Ask().ToString(),
			FString(Each.Tag));
	}
	const FGameplayTagContainer Roots = UCataclysmDebuffs::DebuffRoots();
	TestEqual(TEXT("Every root of the debuffs is in the tag list"), Roots.Num(), UCataclysmDebuffs::DebuffRootCount);
	const FGameplayTagContainer Thrall = UCataclysmCommand::ThrallMinionTags();
	TestEqual(TEXT("A thrall stands in for a minion with two tags"), Thrall.Num(), 2);

	const int32 Before = FCataclysmNamedTag::SearchesForTests();
	for (const FFixedAnswer& Each : FixedAnswers)
	{
		TestEqual(FString::Printf(TEXT("%s answers with the same tag when it is asked again"), Each.Function),
			Each.Ask().ToString(), FString(Each.Tag));
	}
	TestTrue(TEXT("The roots of the debuffs are the same when they are asked for again"),
		UCataclysmDebuffs::DebuffRoots() == Roots);
	TestTrue(TEXT("So are a thrall's two tags"), UCataclysmCommand::ThrallMinionTags() == Thrall);
	TestEqual(TEXT("Asking all of them again searches the tag list no more"),
		FCataclysmNamedTag::SearchesForTests() - Before, 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmNamedTagLineOverACreatureTest,
	"Cataclysm.NamedTag.TheLineOverACreatureSearchesForNoTagTwice",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmNamedTagLineOverACreatureTest::RunTest(const FString&)
{
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("set-up: a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	FActorSpawnParameters Always;
	Always.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	ACataclysmEnemyCharacter* Creature = World->SpawnActor<ACataclysmEnemyCharacter>(
		ACataclysmEnemyCharacter::StaticClass(), FVector(30000.0f, 30000.0f, 0.0f), FRotator::ZeroRotator, Always);
	if (!TestNotNull(TEXT("set-up: a creature"), Creature))
	{
		return false;
	}
	Creature->SetHealth(1000.0f);

	// THE FIRST LINE MAY SEARCH for every tag it asks about, when no earlier test in this editor has asked for them. The
	// interface builds the line again in every frame, and those must search for none.
	const FString First = UCataclysmCombatOverlay::StatusLineFor(Creature);
	const int32 Before = FCataclysmNamedTag::SearchesForTests();
	const FString Second = UCataclysmCombatOverlay::StatusLineFor(Creature);
	TestEqual(TEXT("The line over a creature reads the same when it is built again"), Second, First);
	TestEqual(TEXT("and building it again searches the tag list for no name"),
		FCataclysmNamedTag::SearchesForTests() - Before, 0);
	return true;
}

#endif // WITH_AUTOMATION_TESTS
