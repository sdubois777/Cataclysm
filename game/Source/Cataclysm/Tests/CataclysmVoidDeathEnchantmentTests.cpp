// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmDebuffs.h"
#include "AbilitySystem/CataclysmEating.h"
#include "AbilitySystem/CataclysmFear.h"
#include "AbilitySystem/CataclysmGroundZone.h"
#include "AbilitySystem/CataclysmMadnessFear.h"
#include "AbilitySystem/CataclysmProjectile.h"
#include "AbilitySystem/CataclysmSilence.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmSkillTemplates.h"
#include "Character/CataclysmEnemyController.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "GameFramework/PlayerController.h"
#include "Misc/ScopeExit.h"
#include "Player/CataclysmPlayerState.h"
#include "Tests/CataclysmTestWorld.h"
#include "Tests/CataclysmVoidSkillFixture.h"

/**
 * THE VOID'S THIRD BATCH OF SKILL ENCHANTMENTS, PLAYED: what a skill does with those it kills, wounds, frightens and silences.
 * The owner approved the lines on 2026-12-23. As in `CataclysmVoidDragEnchantmentTests.cpp`, each test wears the row of the
 * game's own table on the skill of the game's own table, beside the same use without it 80 m away.
 */
namespace CataclysmVoidDeathEnchantmentTest
{
	using namespace CataclysmVoidLastSkillsTest;

	const FVector DeathWithoutTheRow(0.0f, 80.0f * LastVoidMetre, 0.0f);

	/** A plain swing of `Cell` for the player `Who`, in the basic attack's slot. */
	UCataclysmStrikeSkill* GrantDeathSwing(const FStandPlayer& Who, const FString& Cell)
	{
		const FGameplayAbilitySpecHandle Handle = Who.System->GiveAbilityInSlot(
			UCataclysmStrikeSkill::StaticClass(), ECataclysmAbilitySlot::BasicAttack, /*Level=*/1, Who.Player);
		FGameplayAbilitySpec* Spec = Who.System->FindAbilitySpecFromHandle(Handle);
		UCataclysmStrikeSkill* Swing = Spec ? Cast<UCataclysmStrikeSkill>(Spec->GetPrimaryInstance()) : nullptr;
		if (Swing)
		{
			Swing->SkillName = TEXT("Swing");
			Swing->Params = UCataclysmSkillShapes::ParseParams(Cell);
		}
		return Swing;
	}

	FVector DeathMetres(float East, float North) { return FVector(East * LastVoidMetre, North * LastVoidMetre, 0.0f); }

	/** Kill `Who` by `By`'s hand, with no skill. */
	void DeathOf(const FLastVoidCreature& Who, const FLastVoidFighter& By)
	{
		UCataclysmSkillEffects::ApplyDirectDamage(By.Actor, Who.Actor, 1.0e7f);
	}

	/** A plain hit of `By`'s for all its weapon damage, and what it took. */
	float DeathPlainHit(const FLastVoidFighter& By, const FLastVoidCreature& Who)
	{
		const float Before = Who.Lost();
		UCataclysmSkillEffects::ApplyHit(By.Actor, Who.Actor, /*DamagePercent=*/100.0f);
		return Who.Lost() - Before;
	}

	/** A shot of `Archer`'s from `From` toward `At`, which stands still while a test runs the clock alone. */
	TWeakObjectPtr<ACataclysmProjectile> DeathShot(const FLastVoidCreature& Archer, const FVector& From, const FVector& At)
	{
		return ACataclysmProjectile::Fire(
			Archer.Actor, From, At, /*InRadiusCm=*/30.0f, /*InSpeed=*/1800.0f, /*InPierce=*/0, /*bInReturns=*/false,
			/*InDamagePercent=*/100.0f, UCataclysmSkillShapes::TagsFromCell(TEXT("Type.Projectile, Type.Ranged")),
			/*bInBurns=*/false, /*InBodyMesh=*/nullptr, /*InFlightSeconds=*/0.0f, /*InCritChancePercent=*/-1.0f,
			/*InSkillHealthCostPercent=*/-1.0f, /*InFiringSkill=*/nullptr, /*bInQuickCast=*/true);
	}

	bool DeathShotFlies(const TWeakObjectPtr<ACataclysmProjectile>& Shot) { return Shot.IsValid() && !Shot->bFinished; }
}

// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmVoidStoreBurstsTest,
	"Cataclysm.VoidDeathEnchantment.WhatIsLeftInSwallowedLightsStoreBurstsOutToSixMetresAsItEnds",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * "When Swallowed Light ends, what is left in its store bursts out: every enemy within 6 meters takes that much damage".
 * With 150 in the store, two creatures 5 m away lose 150 each as the 8 seconds end, and nothing before. THE CONTROLS:
 * one 7 m away loses nothing, and nor does one 5 m away without the row.
 */
bool FCataclysmVoidStoreBurstsTest::RunTest(const FString&)
{
	using namespace CataclysmVoidDeathEnchantmentTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	FLastVoidFighter User(World, FVector::ZeroVector);
	FLastVoidFighter Plain(World, DeathWithoutTheRow);
	FLastVoidCreature Near(World, DeathMetres(5.0f, 0.0f));
	FLastVoidCreature AlsoNear(World, DeathMetres(0.0f, -5.0f));
	FLastVoidCreature TooFar(World, DeathMetres(-7.0f, 0.0f));
	FLastVoidCreature PlainNear(World, DeathWithoutTheRow + DeathMetres(5.0f, 0.0f));
	UCataclysmSelfBuffSkill* Skill = User.GrantRow<UCataclysmSelfBuffSkill>(TEXT("Void_Greatsword_Support"));
	UCataclysmSelfBuffSkill* PlainSkill = Plain.GrantRow<UCataclysmSelfBuffSkill>(TEXT("Void_Greatsword_Support"));
	if (!TestTrue(TEXT("set-up: the skill is granted twice"), Skill && PlainSkill)
		|| !TestEqual(TEXT("set-up: the row gives its lines"), WearVoidRow(User,
			TEXT("Positive_When_Swallowed_Light_ends_what_is_left_in_its_s")), 1))
	{
		return false;
	}

	TestTrue(TEXT("both take the buff"), User.Use(Skill) && Plain.Use(PlainSkill));
	Skill->Stored = 150.0f;
	PlainSkill->Stored = 150.0f;
	CataclysmTestWorld::RunClock(World, 7.5f);
	TestEqual(TEXT("while it lasts nobody is hurt"), Near.Lost(), 0.0f, 0.01f);
	CataclysmTestWorld::RunClock(World, 0.8f);
	TestFalse(TEXT("set-up: it has ended"), Skill->IsActive() || PlainSkill->IsActive());
	TestEqual(TEXT("one 5 m away takes the whole store"), Near.Lost(), 150.0f, 0.5f);
	TestEqual(TEXT("and so does the other"), AlsoNear.Lost(), 150.0f, 0.5f);
	TestEqual(TEXT("the store is empty"), Skill->Stored, 0.0f, 0.01f);
	TestEqual(TEXT("control: one 7 m away takes nothing"), TooFar.Lost(), 0.0f, 0.01f);
	TestEqual(TEXT("control: without the row nobody takes anything"), PlainNear.Lost(), 0.0f, 0.01f);
	return true;
}

// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmVoidSwallowsShotsTest,
	"Cataclysm.VoidDeathEnchantment.SwallowedLightTakesOneEnemyShotASecondWithinThreeMetresAndStoresFourTenthsOfIt",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * "While Swallowed Light lasts, it also swallows an enemy projectile that comes within 3 meters of you, at most one each
 * second". A shot of 100 damage 2.5 m away is gone and the store holds 40. A second one half a second later is still
 * there, and gone a second after the first; the store then holds 80. THE CONTROLS: a shot 5 m away stays, and so does
 * one 2.5 m away from a holder without the row. The shots stand still, because the test's clock moves no actor.
 */
bool FCataclysmVoidSwallowsShotsTest::RunTest(const FString&)
{
	using namespace CataclysmVoidDeathEnchantmentTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	FLastVoidFighter User(World, FVector::ZeroVector);
	FLastVoidFighter Plain(World, DeathWithoutTheRow);
	FLastVoidCreature Archer(World, DeathMetres(20.0f, 0.0f));
	Archer.Set(UCataclysmCombatAttributeSet::GetAttackDamageAttribute(), 100.0f);
	UCataclysmSelfBuffSkill* Skill = User.GrantRow<UCataclysmSelfBuffSkill>(TEXT("Void_Greatsword_Support"));
	UCataclysmSelfBuffSkill* PlainSkill = Plain.GrantRow<UCataclysmSelfBuffSkill>(TEXT("Void_Greatsword_Support"));
	if (!TestTrue(TEXT("set-up: the skill is granted twice"), Skill && PlainSkill)
		|| !TestEqual(TEXT("set-up: the row gives its lines"), WearVoidRow(User,
			TEXT("Positive_While_Swallowed_Light_lasts_it_also_swallows_an")), 2))
	{
		return false;
	}
	const auto ShotFrom = [&Archer](const FVector& From, const FVector& At) { return DeathShot(Archer, From, At); };
	const auto Flies = [](const TWeakObjectPtr<ACataclysmProjectile>& Shot) { return DeathShotFlies(Shot); };

	TestTrue(TEXT("both take the buff"), User.Use(Skill) && Plain.Use(PlainSkill));
	const auto First = ShotFrom(DeathMetres(2.5f, 0.0f), FVector::ZeroVector);
	const auto Far = ShotFrom(DeathMetres(5.0f, 0.0f), FVector::ZeroVector);
	const auto AtPlain = ShotFrom(DeathWithoutTheRow + DeathMetres(2.5f, 0.0f), DeathWithoutTheRow);
	TestTrue(TEXT("set-up: three shots fly"), Flies(First) && Flies(Far) && Flies(AtPlain));
	CataclysmTestWorld::RunClock(World, 0.5f);
	TestFalse(TEXT("the near one is swallowed"), Flies(First));
	TestEqual(TEXT("and the store holds 40% of its damage"), Skill->Stored, 40.0f, 0.5f);
	TestTrue(TEXT("control: one 5 m away flies on"), Flies(Far));
	TestTrue(TEXT("control: without the row it flies on"), Flies(AtPlain));

	const auto Second = ShotFrom(DeathMetres(0.0f, 2.5f), FVector::ZeroVector);
	CataclysmTestWorld::RunClock(World, 0.2f);
	TestTrue(TEXT("a second within the same second flies on"), Flies(Second));
	CataclysmTestWorld::RunClock(World, 0.8f);
	TestFalse(TEXT("and is swallowed after it"), Flies(Second));
	TestEqual(TEXT("two were swallowed"), Skill->ShotsSwallowed, 2);
	TestEqual(TEXT("and the store holds both"), Skill->Stored, 80.0f, 1.0f);
	return true;
}

// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmVoidFallInwardAgainTest,
	"Cataclysm.VoidDeathEnchantment.FallInwardIsReadyAgainForFourDraggedTwiceInARowAndWaitsAfterTheThird",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * "If Fall Inward drags at least 4 enemies, it is ready again at once, at most twice in a row". Pressed three times, 12
 * m on each time, with four creatures round each landing: ready after the first and the second, waiting after the third.
 * THE CONTROLS: with three creatures it waits, and without the row it waits after four. Pressed and not started free,
 * because a free use has no cooldown to give back.
 */
bool FCataclysmVoidFallInwardAgainTest::RunTest(const FString&)
{
	using namespace CataclysmVoidDeathEnchantmentTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	FLastVoidFighter User(World, FVector::ZeroVector);
	FLastVoidFighter Plain(World, DeathWithoutTheRow);
	FLastVoidFighter Three(World, DeathWithoutTheRow * -1.0f);
	TArray<TUniquePtr<FLastVoidCreature>> Crowd;
	const auto Around = [World, &Crowd](const FVector& Landing, int32 Count)
	{
		const FVector Places[] = {DeathMetres(0.0f, 4.0f), DeathMetres(0.0f, -4.0f), DeathMetres(3.0f, 3.0f),
			DeathMetres(3.0f, -3.0f)};
		for (int32 Index = 0; Index < Count; ++Index)
		{
			Crowd.Add(MakeUnique<FLastVoidCreature>(World, Landing + Places[Index]));
		}
	};
	Around(DeathMetres(12.0f, 0.0f), 4);
	Around(DeathMetres(24.0f, 0.0f), 4);
	Around(DeathMetres(36.0f, 0.0f), 4);
	Around(DeathWithoutTheRow + DeathMetres(12.0f, 0.0f), 4);
	Around(DeathWithoutTheRow * -1.0f + DeathMetres(12.0f, 0.0f), 3);
	UCataclysmMovementSkill* Skill = User.GrantRow<UCataclysmMovementSkill>(TEXT("Void_Greatsword_Movement"));
	UCataclysmMovementSkill* PlainSkill = Plain.GrantRow<UCataclysmMovementSkill>(TEXT("Void_Greatsword_Movement"));
	if (!TestTrue(TEXT("set-up: the skill is granted twice"), Skill && PlainSkill)
		|| !TestEqual(TEXT("set-up: the row gives its lines"), WearVoidRow(User,
			TEXT("Positive_If_Fall_Inward_drags_at_least_4_enemies_it_is_r")), 2))
	{
		return false;
	}
	UCataclysmMovementSkill* ThreeSkill = Three.GrantRow<UCataclysmMovementSkill>(TEXT("Void_Greatsword_Movement"));
	if (!TestNotNull(TEXT("set-up: and a third time"), ThreeSkill)
		|| !TestEqual(TEXT("set-up: with the row"), WearVoidRow(Three,
			TEXT("Positive_If_Fall_Inward_drags_at_least_4_enemies_it_is_r")), 2))
	{
		return false;
	}

	TestTrue(TEXT("it is used"), User.Use(Skill));
	TestEqual(TEXT("set-up: and lands 12 m on"), static_cast<float>(User.Actor->GetActorLocation().X),
		12.0f * LastVoidMetre, 20.0f);
	TestFalse(TEXT("four dragged: ready again"), User.WaitsFor(ECataclysmAbilitySlot::Movement));
	TestTrue(TEXT("it is used again"), User.Use(Skill));
	TestFalse(TEXT("four dragged: ready a second time"), User.WaitsFor(ECataclysmAbilitySlot::Movement));
	TestTrue(TEXT("and a third time"), User.Use(Skill));
	TestTrue(TEXT("and now it waits"), User.WaitsFor(ECataclysmAbilitySlot::Movement));
	TestEqual(TEXT("and its count starts again"), Skill->ReadyAgainInARow, 0);

	TestTrue(TEXT("control: it is used where three stand"), Three.Use(ThreeSkill));
	TestEqual(TEXT("control: and strikes three"), ThreeSkill->EnemiesHit, 3);
	TestTrue(TEXT("control: and waits"), Three.WaitsFor(ECataclysmAbilitySlot::Movement));
	TestTrue(TEXT("control: it is used without the row"), Plain.Use(PlainSkill));
	TestTrue(TEXT("control: and waits after four"), Plain.WaitsFor(ECataclysmAbilitySlot::Movement));
	return true;
}

// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmVoidHollowEdgePassesOnTest,
	"Cataclysm.VoidDeathEnchantment.HollowEdgesSecondHitLandsOnTheNearestWithinSixMetresWhenItsEnemyHasDied",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * "If an enemy dies before Hollow Edge's second hit reaches it, that hit lands on the nearest enemy within 6 meters
 * instead". On a player character, whose hits are announced as they are in play. A hit kills its creature; 1.7 seconds
 * later the one 3 m from where it stood has lost three tenths of a hit, and the one 5.5 m from there nothing. THE CONTROL:
 * the same kill first without the row, after which neither has lost anything.
 */
bool FCataclysmVoidHollowEdgePassesOnTest::RunTest(const FString&)
{
	using namespace CataclysmVoidDeathEnchantmentTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	ACataclysmPlayerState* State = World->SpawnActor<ACataclysmPlayerState>();
	APlayerController* Controller = World->SpawnActor<APlayerController>();
	ACataclysmPlayerCharacter* Player =
		World->SpawnActor<ACataclysmPlayerCharacter>(FVector::ZeroVector, FRotator::ZeroRotator);
	if (!TestTrue(TEXT("set-up: a player"), State && Controller && Player))
	{
		return false;
	}
	Controller->SetPlayerState(State);
	Controller->Possess(Player);
	UCataclysmAbilitySystemComponent* System = State->GetCataclysmAbilitySystemComponent();
	FLastVoidCreature PlainVictim(World, DeathMetres(3.0f, 0.0f));
	FLastVoidCreature Victim(World, DeathMetres(3.0f, 1.0f));
	FLastVoidCreature Next(World, DeathMetres(3.0f, 4.0f));
	FLastVoidCreature Farther(World, DeathMetres(3.0f, -4.5f));
	FCataclysmWeaponSkill Row;
	if (!TestTrue(TEXT("set-up: the row is in the table"),
				  System && UCataclysmWeaponSkills::SkillOfRow(UCataclysmWeaponSkills::LoadGeneratedTable(),
															   FName(TEXT("Void_Dagger_Support")), Row)))
	{
		return false;
	}
	System->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetMaxManaAttribute(), 1000.0f);
	System->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetManaAttribute(), 1000.0f);
	const FGameplayAbilitySpecHandle Handle = System->GiveAbilityInSlot(
		UCataclysmSelfBuffSkill::StaticClass(), ECataclysmAbilitySlot::Support, /*Level=*/1, Player);
	FGameplayAbilitySpec* Spec = System->FindAbilitySpecFromHandle(Handle);
	UCataclysmSelfBuffSkill* Skill = Spec ? Cast<UCataclysmSelfBuffSkill>(Spec->GetPrimaryInstance()) : nullptr;
	if (!TestNotNull(TEXT("set-up: the skill is granted"), Skill))
	{
		return false;
	}
	UCataclysmWeaponSkills::StampOnto(*Skill, Row);
	const auto Hit = [System, Player](const FLastVoidCreature& Who)
	{
		System->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetAttackDamageAttribute(), 1000.0f);
		const float Before = Who.Lost();
		UCataclysmSkillEffects::ApplyHit(Player, Who.Actor, /*DamagePercent=*/100.0f);
		return Who.Lost() - Before;
	};

	const float Whole = Hit(Next);
	TestTrue(TEXT("set-up: a hit takes something"), Whole > 100.0f);
	TestTrue(TEXT("it is used"), System->TryActivateAbility(Handle, /*bAllowRemoteActivation=*/false));
	const float Before = Next.Lost();
	PlainVictim.LeaveAt(0.1f);
	Hit(PlainVictim);
	TestTrue(TEXT("set-up: the hit kills"), PlainVictim.IsDead());
	CataclysmTestWorld::RunClock(World, 2.0f);
	TestEqual(TEXT("control: without the row the second hit is lost"), Next.Lost(), Before, 0.5f);

	TestEqual(TEXT("set-up: the row gives one line"), WearVoidRowOn(*System,
		TEXT("Positive_If_an_enemy_dies_before_Hollow_Edge_s_second_hit")), 1);
	Victim.LeaveAt(0.1f);
	Hit(Victim);
	TestTrue(TEXT("set-up: the hit kills"), Victim.IsDead());
	System->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetAttackDamageAttribute(), 1000.0f);
	CataclysmTestWorld::RunClock(World, 1.3f);
	TestEqual(TEXT("1.3 seconds on, nobody else is hurt"), Next.Lost(), Before, 0.5f);
	CataclysmTestWorld::RunClock(World, 0.4f);
	TestEqual(TEXT("1.7 seconds on, the nearest has taken 30% of a hit"), Next.Lost() - Before, Whole * 0.3f,
		Whole * 0.01f);
	CataclysmTestWorld::RunClock(World, 2.0f);
	TestEqual(TEXT("once"), Next.Lost() - Before, Whole * 0.3f, Whole * 0.01f);
	TestEqual(TEXT("control: the farther one is not hurt"), Farther.Lost(), 0.0f, 0.01f);
	return true;
}

// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmVoidAbsentCutCutsTest,
	"Cataclysm.VoidDeathEnchantment.AbsentCutAlsoCutsTheSplinteredWithinSixMetresForFourTenthsAndEightAtMost",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * "Absent Cut also cuts up to 8 splintered enemies within 6 meters of you, for 40% of its damage each. The bonus from
 * behind counts only for the stab". Absent Cut
 * strikes the creature 2 m ahead. Of nine splintered ones, eight at 5 m lose 40% of 230% of weapon damage, 92, and the
 * ninth at 5.8 m nothing. THE CONTROLS: one without a splinter 5 m away and a splintered one 7 m away lose nothing, and
 * without the row a splintered one 5 m away loses nothing.
 */
bool FCataclysmVoidAbsentCutCutsTest::RunTest(const FString&)
{
	using namespace CataclysmVoidDeathEnchantmentTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	FLastVoidFighter User(World, FVector::ZeroVector);
	FLastVoidFighter Plain(World, DeathWithoutTheRow);
	FLastVoidCreature Struck(World, DeathMetres(2.0f, 0.0f));
	TArray<TUniquePtr<FLastVoidCreature>> Splintered;
	for (int32 Index = 0; Index < 8; ++Index)
	{
		Splintered.Add(MakeUnique<FLastVoidCreature>(World, FRotator(0.0f, 50.0f + 30.0f * Index,
			0.0f).RotateVector(DeathMetres(5.0f, 0.0f))));
	}
	FLastVoidCreature Ninth(World, FRotator(0.0f, -45.0f, 0.0f).RotateVector(DeathMetres(5.8f, 0.0f)));
	FLastVoidCreature Clean(World, DeathMetres(5.0f, 0.0f));
	FLastVoidCreature TooFar(World, DeathMetres(-7.0f, 0.0f));
	FLastVoidCreature PlainStruck(World, DeathWithoutTheRow + DeathMetres(2.0f, 0.0f));
	FLastVoidCreature PlainSplintered(World, DeathWithoutTheRow + DeathMetres(-5.0f, 0.0f));
	const auto Splinter = [](const FLastVoidCreature& Who)
	{
		Who.System->AddLooseGameplayTag(UCataclysmDebuffs::VoidSplinterTag());
	};
	for (const TUniquePtr<FLastVoidCreature>& Each : Splintered)
	{
		Splinter(*Each);
	}
	Splinter(Ninth);
	Splinter(TooFar);
	Splinter(PlainSplintered);
	UCataclysmStrikeSkill* Skill = User.GrantRow<UCataclysmStrikeSkill>(TEXT("Void_Dagger_Heavy"));
	UCataclysmStrikeSkill* PlainSkill = Plain.GrantRow<UCataclysmStrikeSkill>(TEXT("Void_Dagger_Heavy"));
	if (!TestTrue(TEXT("set-up: the skill is granted twice"), Skill && PlainSkill)
		|| !TestEqual(TEXT("set-up: the row gives its lines"), WearVoidRow(User,
			TEXT("Positive_Absent_Cut_also_cuts_up_to_8_splintered_enemies")), 3))
	{
		return false;
	}

	TestTrue(TEXT("it is used"), User.UseAimedAt(Skill, DeathMetres(2.0f, 0.0f)));
	TestTrue(TEXT("the one ahead is stabbed"), Struck.Lost() > 0.0f);
	for (const TUniquePtr<FLastVoidCreature>& Each : Splintered)
	{
		TestEqual(TEXT("each of the eight nearest is cut for 40% of the stab"), Each->Lost(), 92.0f, 1.0f);
	}
	TestEqual(TEXT("control: the ninth is not"), Ninth.Lost(), 0.0f, 0.01f);
	TestEqual(TEXT("control: one without a splinter is not"), Clean.Lost(), 0.0f, 0.01f);
	TestEqual(TEXT("control: one 7 m away is not"), TooFar.Lost(), 0.0f, 0.01f);

	TestTrue(TEXT("control: it is used without the row"), Plain.UseAimedAt(PlainSkill,
		DeathWithoutTheRow + DeathMetres(2.0f, 0.0f)));
	TestTrue(TEXT("control: and stabs"), PlainStruck.Lost() > 0.0f);
	TestEqual(TEXT("control: and cuts nobody else"), PlainSplintered.Lost(), 0.0f, 0.01f);
	return true;
}

// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmVoidAppetitePassesTest,
	"Cataclysm.VoidDeathEnchantment.AppetitesKillDealsTheHealthLeftToTheNearestOtherWithinFourMetresAndGoesNoFurther",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * "When Appetite kills an enemy, the health it still had is dealt as damage to the nearest other enemy within 4 meters".
 * A swing leaves a creature of 100,000 health with 5% less what the swing took, and Appetite kills it: the one 3 m away
 * loses just that. That one is left below 10% by it and does not die, because the damage is no hit. THE CONTROLS: one
 * 3.8 m away on the other side loses nothing, and without the row nobody but the killed one is hurt.
 */
bool FCataclysmVoidAppetitePassesTest::RunTest(const FString&)
{
	using namespace CataclysmVoidDeathEnchantmentTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	FLastVoidFighter User(World, FVector::ZeroVector);
	FLastVoidFighter Plain(World, DeathWithoutTheRow);
	FLastVoidCreature Eaten(World, DeathMetres(2.0f, 0.0f));
	FLastVoidCreature Next(World, DeathMetres(5.0f, 0.0f));
	FLastVoidCreature Farther(World, DeathMetres(2.0f, 3.8f));
	FLastVoidCreature PlainEaten(World, DeathWithoutTheRow + DeathMetres(2.0f, 0.0f));
	FLastVoidCreature PlainNext(World, DeathWithoutTheRow + DeathMetres(5.0f, 0.0f));
	const FString Swings(TEXT("Radius=3; Angle=90; MaxTargets=1"));
	UCataclysmStrikeSkill* Swing = User.Grant<UCataclysmStrikeSkill>(ECataclysmAbilitySlot::BasicAttack, Swings,
		TEXT("Swing"));
	UCataclysmStrikeSkill* PlainSwing =
		Plain.Grant<UCataclysmStrikeSkill>(ECataclysmAbilitySlot::BasicAttack, Swings, TEXT("Swing"));
	UCataclysmSelfBuffSkill* Skill = User.GrantRow<UCataclysmSelfBuffSkill>(TEXT("Void_Fist_Support"));
	UCataclysmSelfBuffSkill* PlainSkill = Plain.GrantRow<UCataclysmSelfBuffSkill>(TEXT("Void_Fist_Support"));
	if (!TestTrue(TEXT("set-up: the skill is granted twice"), Skill && PlainSkill)
		|| !TestEqual(TEXT("set-up: the row gives its lines"), WearVoidRow(User,
			TEXT("Positive_When_Appetite_kills_an_enemy_the_health_it_stil")), 1))
	{
		return false;
	}
	if (!TestTrue(TEXT("set-up: and a swing twice"), Swing && PlainSwing))
	{
		return false;
	}

	TestTrue(TEXT("both take the buff"), User.Use(Skill) && Plain.Use(PlainSkill));
	Swing->SwingOnce();
	const float Took = Eaten.Lost();
	TestTrue(TEXT("set-up: a swing takes something and kills nobody"), Took > 0.0f && !Eaten.IsDead());
	Eaten.LeaveAt(5.0f);
	Next.LeaveAt(14.0f);
	Swing->SwingOnce();
	TestTrue(TEXT("Appetite kills it"), Eaten.IsDead());
	TestEqual(TEXT("the nearest other takes the health it still had"), Next.Lost(), 5000.0f - Took, 1.0f);
	TestFalse(TEXT("and lives, though below 10%"), Next.IsDead());
	TestEqual(TEXT("control: the farther one takes nothing"), Farther.Lost(), 0.0f, 0.01f);

	PlainEaten.LeaveAt(5.0f);
	PlainSwing->SwingOnce();
	TestTrue(TEXT("control: without the row it kills too"), PlainEaten.IsDead());
	TestEqual(TEXT("control: and nobody else is hurt"), PlainNext.Lost(), 0.0f, 0.01f);
	return true;
}

// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmVoidSwallowFrightensTest,
	"Cataclysm.VoidDeathEnchantment.SwallowsKillSendsEveryOtherEnemyWithinEightMetresRunningForTwoSecondsAndNoBoss",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * "When Swallow kills, every other enemy within 8 meters runs from you for 2 seconds. A Boss does not
 * run". The blow kills a creature left at
 * 20%: one 7 m behind runs, and no longer 2.2 seconds later. THE CONTROLS: one 9 m away and a boss 6 m away do not run,
 * and without the row nobody does.
 */
bool FCataclysmVoidSwallowFrightensTest::RunTest(const FString&)
{
	using namespace CataclysmVoidDeathEnchantmentTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	FLastVoidFighter User(World, FVector::ZeroVector);
	FLastVoidFighter Plain(World, DeathWithoutTheRow);
	FLastVoidCreature Eaten(World, DeathMetres(2.0f, 0.0f));
	FLastVoidCreature Runs(World, DeathMetres(-7.0f, 0.0f));
	FLastVoidCreature TooFar(World, DeathMetres(0.0f, 9.0f));
	FLastVoidCreature Boss(World, DeathMetres(0.0f, -6.0f), /*RarityStep=*/4);
	FLastVoidCreature PlainEaten(World, DeathWithoutTheRow + DeathMetres(2.0f, 0.0f));
	FLastVoidCreature PlainOther(World, DeathWithoutTheRow + DeathMetres(-7.0f, 0.0f));
	UCataclysmStrikeSkill* Skill = User.GrantRow<UCataclysmStrikeSkill>(TEXT("Void_Fist_Ultimate"));
	UCataclysmStrikeSkill* PlainSkill = Plain.GrantRow<UCataclysmStrikeSkill>(TEXT("Void_Fist_Ultimate"));
	if (!TestTrue(TEXT("set-up: the skill is granted twice"), Skill && PlainSkill)
		|| !TestEqual(TEXT("set-up: the row gives its lines"), WearVoidRow(User,
			TEXT("Positive_When_Swallow_kills_every_other_enemy_within_8_m")), 2))
	{
		return false;
	}

	Eaten.LeaveAt(20.0f);
	PlainEaten.LeaveAt(20.0f);
	TestTrue(TEXT("it is used"), User.UseAimedAt(Skill, DeathMetres(2.0f, 0.0f)));
	TestTrue(TEXT("set-up: and kills"), Eaten.IsDead());
	TestTrue(TEXT("one 7 m away runs"), UCataclysmFear::IsFeared(Runs.Actor));
	TestTrue(TEXT("away from the user"), UCataclysmFear::FleeDirectionFor(Runs.Actor).X < -0.9f);
	TestFalse(TEXT("control: one 9 m away does not"), UCataclysmFear::IsFeared(TooFar.Actor));
	TestFalse(TEXT("control: a boss does not"), UCataclysmFear::IsFeared(Boss.Actor));
	CataclysmTestWorld::RunClock(World, 1.8f);
	TestTrue(TEXT("1.8 seconds on it still runs"), UCataclysmFear::IsFeared(Runs.Actor));
	CataclysmTestWorld::RunClock(World, 0.4f);
	TestFalse(TEXT("2.2 seconds on it does not"), UCataclysmFear::IsFeared(Runs.Actor));

	TestTrue(TEXT("control: it is used without the row"), Plain.UseAimedAt(PlainSkill,
		DeathWithoutTheRow + DeathMetres(2.0f, 0.0f)));
	TestTrue(TEXT("control: and kills"), PlainEaten.IsDead());
	TestFalse(TEXT("control: and nobody runs"), UCataclysmFear::IsFeared(PlainOther.Actor));
	return true;
}

// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmVoidUnmakingPassesTest,
	"Cataclysm.VoidDeathEnchantment.UnmakingPassesFromADyingEnemyToTheNearestWithoutItForEightSecondsAndOnAgain",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * "When an enemy cursed by Unmaking dies, the curse passes to the nearest enemy within 6 meters that does not carry it,
 * for 8 seconds". Two creatures 3 m apart are cursed. One dies: the third, 5 m from it, is Weakened and takes 15% more,
 * although the second cursed one stands nearer. The third dies: the fourth, 5 m further, carries it, and 8.2 seconds
 * later no longer. THE CONTROL: without the row it passes to nobody.
 */
bool FCataclysmVoidUnmakingPassesTest::RunTest(const FString&)
{
	using namespace CataclysmVoidDeathEnchantmentTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	FLastVoidFighter User(World, FVector::ZeroVector);
	FLastVoidFighter Plain(World, DeathWithoutTheRow);
	FLastVoidCreature First(World, DeathMetres(6.0f, 0.0f));
	FLastVoidCreature AlsoCursed(World, DeathMetres(6.0f, -3.0f));
	FLastVoidCreature Third(World, DeathMetres(6.0f, 5.0f));
	FLastVoidCreature Fourth(World, DeathMetres(6.0f, 10.0f));
	FLastVoidCreature PlainFirst(World, DeathWithoutTheRow + DeathMetres(6.0f, 0.0f));
	FLastVoidCreature PlainThird(World, DeathWithoutTheRow + DeathMetres(6.0f, 5.0f));
	UCataclysmDebuffSkill* Skill = User.GrantRow<UCataclysmDebuffSkill>(TEXT("Void_Wand_Support"));
	UCataclysmDebuffSkill* PlainSkill = Plain.GrantRow<UCataclysmDebuffSkill>(TEXT("Void_Wand_Support"));
	if (!TestTrue(TEXT("set-up: the skill is granted twice"), Skill && PlainSkill)
		|| !TestEqual(TEXT("set-up: the row gives its lines"), WearVoidRow(User,
			TEXT("Positive_When_an_enemy_cursed_by_Unmaking_dies_the_curse")), 2))
	{
		return false;
	}
	const auto Cursed = [](const FLastVoidCreature& Who)
	{
		return Who.System->HasMatchingGameplayTag(UCataclysmDebuffs::WeakenTag());
	};
	const float Whole = DeathPlainHit(User, Fourth);
	TestTrue(TEXT("set-up: a hit takes something"), Whole > 0.0f);

	TestTrue(TEXT("it is used"), User.UseAimedAt(Skill, DeathMetres(6.0f, 0.0f)));
	TestTrue(TEXT("set-up: it curses the two together"), Cursed(First) && Cursed(AlsoCursed));
	TestFalse(TEXT("set-up: and not the third"), Cursed(Third));
	DeathOf(First, User);
	TestTrue(TEXT("the first dies: the third carries it"), Cursed(Third));
	TestEqual(TEXT("and takes 15% more"), DeathPlainHit(User, Third), Whole * 1.15f, Whole * 0.01f);
	TestFalse(TEXT("and the fourth does not carry it"), Cursed(Fourth));
	DeathOf(Third, User);
	TestTrue(TEXT("the third dies: the fourth carries it"), Cursed(Fourth));
	TestEqual(TEXT("and takes 15% more"), DeathPlainHit(User, Fourth), Whole * 1.15f, Whole * 0.01f);
	CataclysmTestWorld::RunClock(World, 7.7f);
	TestTrue(TEXT("for 7.7 seconds"), Cursed(Fourth));
	CataclysmTestWorld::RunClock(World, 0.5f);
	TestFalse(TEXT("and not for 8.2"), Cursed(Fourth));
	TestEqual(TEXT("and takes what it took before"), DeathPlainHit(User, Fourth), Whole, Whole * 0.01f);

	TestTrue(TEXT("control: it is used without the row"), Plain.UseAimedAt(PlainSkill,
		DeathWithoutTheRow + DeathMetres(6.0f, 0.0f)));
	TestTrue(TEXT("control: and curses"), Cursed(PlainFirst));
	DeathOf(PlainFirst, Plain);
	TestFalse(TEXT("control: and passes to nobody"), Cursed(PlainThird));
	return true;
}

// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmVoidNullBoltTurnsTest,
	"Cataclysm.VoidDeathEnchantment.NullBoltTurnsTowardTheNearestAheadWithoutASplinterAndNotTowardASplinteredOne",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * "Null Bolt turns toward the nearest enemy ahead of it that carries no Void Splinter". Fired east through a creature 4
 * m ahead, the bolt turns to the one 10 m east and 3 m north. THE CONTROLS: a splintered one 7 m east and 3 m south,
 * which stands nearer, is not struck, and without the row the one to the north is not struck.
 */
bool FCataclysmVoidNullBoltTurnsTest::RunTest(const FString&)
{
	using namespace CataclysmVoidDeathEnchantmentTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	FLastVoidFighter User(World, FVector::ZeroVector);
	FLastVoidFighter Plain(World, DeathWithoutTheRow);
	FLastVoidCreature Ahead(World, DeathMetres(4.0f, 0.0f));
	FLastVoidCreature Clean(World, DeathMetres(10.0f, 3.0f));
	FLastVoidCreature Splintered(World, DeathMetres(7.0f, -3.0f));
	FLastVoidCreature PlainAhead(World, DeathWithoutTheRow + DeathMetres(4.0f, 0.0f));
	FLastVoidCreature PlainClean(World, DeathWithoutTheRow + DeathMetres(10.0f, 3.0f));
	Splintered.System->AddLooseGameplayTag(UCataclysmDebuffs::VoidSplinterTag());
	UCataclysmProjectileSkill* Skill = User.GrantRow<UCataclysmProjectileSkill>(TEXT("Void_Wand_Heavy"));
	UCataclysmProjectileSkill* PlainSkill = Plain.GrantRow<UCataclysmProjectileSkill>(TEXT("Void_Wand_Heavy"));
	if (!TestTrue(TEXT("set-up: the skill is granted twice"), Skill && PlainSkill)
		|| !TestEqual(TEXT("set-up: the row gives its lines"), WearVoidRow(User,
			TEXT("Positive_Null_Bolt_turns_toward_the_nearest_enemy_ahead_o")), 1))
	{
		return false;
	}

	TestTrue(TEXT("it is used"), User.UseAimedAt(Skill, DeathMetres(14.0f, 0.0f)));
	LastVoidFlyEveryShot(World);
	TestTrue(TEXT("the one ahead is struck"), Ahead.Lost() > 0.0f);
	TestTrue(TEXT("and then the one to the side"), Clean.Lost() > 0.0f);
	TestEqual(TEXT("control: the splintered one is not"), Splintered.Lost(), 0.0f, 0.01f);

	TestTrue(TEXT("control: it is used without the row"), Plain.UseAimedAt(PlainSkill,
		DeathWithoutTheRow + DeathMetres(14.0f, 0.0f)));
	LastVoidFlyEveryShot(World);
	TestTrue(TEXT("control: and strikes the one ahead"), PlainAhead.Lost() > 0.0f);
	TestEqual(TEXT("control: and not the one to the side"), PlainClean.Lost(), 0.0f, 0.01f);
	return true;
}

// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmVoidSilenceScreamsTest,
	"Cataclysm.VoidDeathEnchantment.SilencesEndMakesEachEnemyScreamForSixTenthsAndNobodyTakesMoreThanThree",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * "When Silence ends on an enemy, or it dies before that, it screams: every other enemy within 3 meters takes 60% weapon
 * damage. An enemy takes at most 3 screams from one use". Five creatures stand within 3 m of each other. One dies at
 * once: the other four lose 60 each. The silence ends on those four: each hears three more and takes two, 180 in all.
 * THE CONTROLS: a silenced one alone 7 m away loses nothing more than the blow, and without the row two together do not.
 */
bool FCataclysmVoidSilenceScreamsTest::RunTest(const FString&)
{
	using namespace CataclysmVoidDeathEnchantmentTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	FLastVoidFighter User(World, FVector::ZeroVector);
	FLastVoidFighter Plain(World, DeathWithoutTheRow);
	FLastVoidCreature Dies(World, DeathMetres(5.0f, 0.0f));
	TArray<TUniquePtr<FLastVoidCreature>> Clump;
	for (const FVector& Place : {DeathMetres(6.0f, 0.0f), DeathMetres(5.0f, 1.0f), DeathMetres(6.0f, 1.0f),
		DeathMetres(5.5f, 2.0f)})
	{
		Clump.Add(MakeUnique<FLastVoidCreature>(World, Place));
	}
	FLastVoidCreature Alone(World, DeathMetres(-7.0f, 0.0f));
	FLastVoidCreature PlainOne(World, DeathWithoutTheRow + DeathMetres(5.0f, 0.0f));
	FLastVoidCreature PlainTwo(World, DeathWithoutTheRow + DeathMetres(6.0f, 0.0f));
	UCataclysmStrikeSkill* Skill = User.GrantRow<UCataclysmStrikeSkill>(TEXT("Void_Wand_Ultimate"));
	UCataclysmStrikeSkill* PlainSkill = Plain.GrantRow<UCataclysmStrikeSkill>(TEXT("Void_Wand_Ultimate"));
	if (!TestTrue(TEXT("set-up: the skill is granted twice"), Skill && PlainSkill)
		|| !TestEqual(TEXT("set-up: the row gives its lines"), WearVoidRow(User,
			TEXT("Positive_When_Silence_ends_on_an_enemy_or_it_dies_before")), 3))
	{
		return false;
	}

	TestTrue(TEXT("both are used"), User.UseAimedAt(Skill, DeathMetres(5.0f, 0.0f))
										&& Plain.UseAimedAt(PlainSkill, DeathWithoutTheRow + DeathMetres(5.0f, 0.0f)));
	const float Blow = Alone.Lost();
	TestTrue(TEXT("set-up: it strikes and silences"), Blow > 0.0f && UCataclysmSilence::IsSilenced(Alone.Actor)
														 && UCataclysmSilence::IsSilenced(Clump[0]->Actor));
	DeathOf(Dies, User);
	CataclysmTestWorld::RunClock(World, 0.3f);
	for (const TUniquePtr<FLastVoidCreature>& Each : Clump)
	{
		TestEqual(TEXT("one dies: each beside it takes 60% weapon damage"), Each->Lost() - Blow, 60.0f, 1.0f);
	}
	CataclysmTestWorld::RunClock(World, 3.2f);
	TestEqual(TEXT("while the silence lasts nothing more"), Clump[0]->Lost() - Blow, 60.0f, 1.0f);
	CataclysmTestWorld::RunClock(World, 1.0f);
	TestFalse(TEXT("set-up: it has ended"), UCataclysmSilence::IsSilenced(Clump[0]->Actor));
	for (const TUniquePtr<FLastVoidCreature>& Each : Clump)
	{
		TestEqual(TEXT("it ends: each has taken three screams, not four"), Each->Lost() - Blow, 180.0f, 2.0f);
	}
	CataclysmTestWorld::RunClock(World, 1.0f);
	TestEqual(TEXT("and each screams once"), Clump[0]->Lost() - Blow, 180.0f, 2.0f);
	TestEqual(TEXT("control: the one alone took the blow only"), Alone.Lost(), Blow, 0.5f);
	TestEqual(TEXT("control: without the row there is no scream"), PlainOne.Lost(), Blow, 0.5f);
	return true;
}

// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmVoidDreadWhisperDrawsTest,
	"Cataclysm.VoidDeathEnchantment.DreadWhisperTurnsTheFearRoundSoTheEnemyWalksToItsUserWhereverTheyGo",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * "Enemies struck by Dread Whisper come to you instead of running away: for 3 seconds they walk toward you and do not
 * attack". The creature struck is feared, so it attacks nobody, and its way leads to the user, also after the user has
 * moved; within 1.5 m it stands. After 3 seconds the fear is over. THE CONTROL: without the row its way leads away.
 */
bool FCataclysmVoidDreadWhisperDrawsTest::RunTest(const FString&)
{
	using namespace CataclysmVoidDeathEnchantmentTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	FLastVoidFighter User(World, FVector::ZeroVector);
	FLastVoidFighter Plain(World, DeathWithoutTheRow);
	FLastVoidCreature Struck(World, DeathMetres(8.0f, 0.0f));
	FLastVoidCreature PlainStruck(World, DeathWithoutTheRow + DeathMetres(8.0f, 0.0f));
	UCataclysmDebuffSkill* Skill = User.GrantRow<UCataclysmDebuffSkill>(TEXT("Void_Wand_Special"));
	UCataclysmDebuffSkill* PlainSkill = Plain.GrantRow<UCataclysmDebuffSkill>(TEXT("Void_Wand_Special"));
	if (!TestTrue(TEXT("set-up: the skill is granted twice"), Skill && PlainSkill)
		|| !TestEqual(TEXT("set-up: the row gives its lines"), WearVoidRow(User,
			TEXT("Positive_Enemies_struck_by_Dread_Whisper_come_to_you_inst")), 1))
	{
		return false;
	}

	TestTrue(TEXT("both are used"), User.UseAimedAt(Skill, DeathMetres(8.0f, 0.0f))
										&& Plain.UseAimedAt(PlainSkill, DeathWithoutTheRow + DeathMetres(8.0f, 0.0f)));
	TestTrue(TEXT("it is struck and feared"), Struck.Lost() > 0.0f && UCataclysmFear::IsFeared(Struck.Actor));
	FVector From;
	TestTrue(TEXT("and moves by its fear"), UCataclysmFear::FleeSourceOf(Struck.Actor, From));
	TestTrue(TEXT("toward the user"), UCataclysmFear::FleeDirectionFor(Struck.Actor).X < -0.9f);
	TestTrue(TEXT("whose place is where it goes"),
			 FVector::Dist2D(UCataclysmFear::FleeGoalFor(Struck.Actor, From), User.Actor->GetActorLocation()) < 1.0f);
	User.Actor->SetActorLocation(DeathMetres(8.0f, 8.0f));
	TestTrue(TEXT("and still is after the user has moved"), UCataclysmFear::FleeDirectionFor(Struck.Actor).Y > 0.9f);
	User.Actor->SetActorLocation(DeathMetres(8.0f, 1.2f));
	TestTrue(TEXT("beside the user it stands"), UCataclysmFear::FleeDirectionFor(Struck.Actor).IsNearlyZero());
	// AND ITS BRAIN WALKS IT THERE: on one that keeps its brain, struck by another fighter with the row. IT STANDS IN THE MIDDLE OF
	// THE WORLD, as in `Cataclysm.Fear.`: with no navigation in a test world the engine takes every goal for that middle, and
	// refuses the walk of one that stands anywhere else.
	FLastVoidFighter Caller(World, DeathMetres(0.0f, -8.0f));
	FLastVoidCreature Walks(World, FVector::ZeroVector, /*RarityStep=*/0, /*bKeepsItsBrain=*/true);
	UCataclysmDebuffSkill* CallerSkill = Caller.GrantRow<UCataclysmDebuffSkill>(TEXT("Void_Wand_Special"));
	ACataclysmEnemyController* Brain = Cast<ACataclysmEnemyController>(Walks.Actor->GetController());
	if (!TestTrue(TEXT("set-up: a third use, on one with a brain"), CallerSkill && Brain)
		|| !TestEqual(TEXT("set-up: with the row"), WearVoidRow(Caller,
			TEXT("Positive_Enemies_struck_by_Dread_Whisper_come_to_you_inst")), 1))
	{
		return false;
	}
	TestTrue(TEXT("it is used"), Caller.UseAimedAt(CallerSkill, Walks.Actor->GetActorLocation()));
	TestTrue(TEXT("its brain moves it by its fear and attacks nobody"), Brain->Think() == ECataclysmBrainAction::Fleeing);
	TestTrue(TEXT("toward the user's place"),
			 FVector::Dist2D(Brain->LastFleeGoal, Caller.Actor->GetActorLocation()) < 1.0f);
	TestTrue(TEXT("control: without the row it is feared"), UCataclysmFear::IsFeared(PlainStruck.Actor));
	TestTrue(TEXT("control: and goes away"), UCataclysmFear::FleeDirectionFor(PlainStruck.Actor).X > 0.9f);
	CataclysmTestWorld::RunClock(World, 3.2f);
	TestFalse(TEXT("3.2 seconds on it is over"), UCataclysmFear::IsFeared(Struck.Actor));
	return true;
}

// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmVoidShardFliesOnTest,
	"Cataclysm.VoidDeathEnchantment.AShardThatKillsFliesOnToTheNearestWithinSixMetresAndOneThatDoesNotStops",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * "A shard that kills an enemy flies on to the nearest enemy within 6 meters". The first shard of Shard Rain kills a
 * weak creature 6 m ahead and strikes the one 5 m beyond it for 25% weapon damage, once; that one lives, so the shard
 * stops, and the one 5 m beyond that is not struck. THE CONTROL: without the row the first shard strikes the weak one
 * alone.
 */
bool FCataclysmVoidShardFliesOnTest::RunTest(const FString&)
{
	using namespace CataclysmVoidDeathEnchantmentTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	FLastVoidFighter User(World, FVector::ZeroVector);
	FLastVoidFighter Plain(World, DeathWithoutTheRow);
	FLastVoidCreature Weak(World, DeathMetres(6.0f, 0.0f));
	FLastVoidCreature Next(World, DeathMetres(11.0f, 0.0f));
	FLastVoidCreature Beyond(World, DeathMetres(16.0f, 0.0f));
	FLastVoidCreature PlainWeak(World, DeathWithoutTheRow + DeathMetres(6.0f, 0.0f));
	FLastVoidCreature PlainNext(World, DeathWithoutTheRow + DeathMetres(11.0f, 0.0f));
	Weak.LeaveAt(0.01f);
	PlainWeak.LeaveAt(0.01f);
	UCataclysmProjectileSkill* Skill = User.GrantRow<UCataclysmProjectileSkill>(TEXT("Void_Staff_Special"));
	UCataclysmProjectileSkill* PlainSkill = Plain.GrantRow<UCataclysmProjectileSkill>(TEXT("Void_Staff_Special"));
	if (!TestTrue(TEXT("set-up: the skill is granted twice"), Skill && PlainSkill)
		|| !TestEqual(TEXT("set-up: the row gives its lines"), WearVoidRow(User,
			TEXT("Positive_A_shard_that_kills_an_enemy_flies_on_to_the_near")), 1))
	{
		return false;
	}

	// THE FIRST SHARD ALONE: the clock is not run, so no other is loosed.
	TestTrue(TEXT("both are used"), User.UseAimedAt(Skill, DeathMetres(6.0f, 0.0f))
										&& Plain.UseAimedAt(PlainSkill, DeathWithoutTheRow + DeathMetres(6.0f, 0.0f)));
	TestEqual(TEXT("set-up: one shard each"), Skill->ThrowsMade + PlainSkill->ThrowsMade, 2);
	LastVoidFlyEveryShot(World);
	TestTrue(TEXT("the weak one dies"), Weak.IsDead());
	TestEqual(TEXT("and the next takes one shard"), Next.Lost(), 25.0f, 0.5f);
	TestEqual(TEXT("which stops there"), Beyond.Lost(), 0.0f, 0.01f);
	TestTrue(TEXT("control: without the row the weak one dies"), PlainWeak.IsDead());
	TestEqual(TEXT("control: and the shard stops there"), PlainNext.Lost(), 0.0f, 0.01f);
	return true;
}

// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmVoidManyArmsLashesTest,
	"Cataclysm.VoidDeathEnchantment.EachDeathInManyArmsAddsALashAndHalfASecondUpToSix",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * "Each enemy that dies in Many Arms adds one lash to it, up to 6 lashes more". Two creatures die within 8 m
 * in the first second: 11 lashes instead of 9, and it runs for 5 seconds instead of 4. THE CONTROLS: a death 10 m away
 * adds nothing, eight deaths add six, and without the row there are 9 lashes in 4 seconds.
 */
bool FCataclysmVoidManyArmsLashesTest::RunTest(const FString&)
{
	using namespace CataclysmVoidDeathEnchantmentTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	FLastVoidFighter User(World, FVector::ZeroVector);
	FLastVoidFighter Plain(World, DeathWithoutTheRow);
	FLastVoidFighter Many(World, DeathWithoutTheRow * -1.0f);
	FLastVoidCreature One(World, DeathMetres(5.0f, 0.0f));
	FLastVoidCreature Two(World, DeathMetres(0.0f, 5.0f));
	FLastVoidCreature Far(World, DeathMetres(-10.0f, 0.0f));
	FLastVoidCreature PlainOne(World, DeathWithoutTheRow + DeathMetres(5.0f, 0.0f));
	TArray<TUniquePtr<FLastVoidCreature>> Eight;
	for (int32 Index = 0; Index < 8; ++Index)
	{
		Eight.Add(MakeUnique<FLastVoidCreature>(
			World, DeathWithoutTheRow * -1.0f + FRotator(0.0f, 45.0f * Index, 0.0f).RotateVector(DeathMetres(5.0f,
				0.0f))));
	}
	UCataclysmStrikeSkill* Skill = User.GrantRow<UCataclysmStrikeSkill>(TEXT("Void_Whip_Ultimate"));
	UCataclysmStrikeSkill* PlainSkill = Plain.GrantRow<UCataclysmStrikeSkill>(TEXT("Void_Whip_Ultimate"));
	if (!TestTrue(TEXT("set-up: the skill is granted twice"), Skill && PlainSkill)
		|| !TestEqual(TEXT("set-up: the row gives its lines"), WearVoidRow(User,
			TEXT("Positive_Each_enemy_that_dies_in_Many_Arms_adds_one_lash")), 1))
	{
		return false;
	}
	UCataclysmStrikeSkill* ManySkill = Many.GrantRow<UCataclysmStrikeSkill>(TEXT("Void_Whip_Ultimate"));
	if (!TestNotNull(TEXT("set-up: and a third time"), ManySkill)
		|| !TestEqual(TEXT("set-up: with the row"), WearVoidRow(Many,
			TEXT("Positive_Each_enemy_that_dies_in_Many_Arms_adds_one_lash")), 1))
	{
		return false;
	}

	TestTrue(TEXT("all three are used"), User.UseAimedAt(Skill, DeathMetres(5.0f, 0.0f))
											 && Plain.UseAimedAt(PlainSkill, DeathWithoutTheRow + DeathMetres(5.0f,
												0.0f))
											 && Many.UseAimedAt(ManySkill,
												DeathWithoutTheRow * -1.0f + DeathMetres(5.0f, 0.0f)));
	CataclysmTestWorld::RunClock(World, 0.7f);
	DeathOf(One, User);
	DeathOf(Two, User);
	DeathOf(Far, User);
	DeathOf(PlainOne, Plain);
	for (const TUniquePtr<FLastVoidCreature>& Each : Eight)
	{
		DeathOf(*Each, Many);
	}
	TestEqual(TEXT("two deaths near add two lashes, and the far one none"), Skill->LashesAddedByDeaths, 2);
	TestEqual(TEXT("control: eight add six"), ManySkill->LashesAddedByDeaths, 6);
	CataclysmTestWorld::RunClock(World, 3.6f);
	TestFalse(TEXT("control: 4.3 seconds on it has ended without the row"), PlainSkill->IsActive());
	TestEqual(TEXT("control: after 9 lashes"), PlainSkill->SwingsMade, 9);
	TestTrue(TEXT("with two deaths it goes on"), Skill->IsActive());
	CataclysmTestWorld::RunClock(World, 0.9f);
	TestFalse(TEXT("5.2 seconds on it has ended"), Skill->IsActive());
	TestEqual(TEXT("after 11"), Skill->SwingsMade, 11);
	TestTrue(TEXT("with eight it goes on"), ManySkill->IsActive());
	CataclysmTestWorld::RunClock(World, 2.0f);
	TestFalse(TEXT("7.2 seconds on it has ended"), ManySkill->IsActive());
	TestEqual(TEXT("after 15"), ManySkill->SwingsMade, 15);
	return true;
}

// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmVoidFeedingDarkWoundsTest,
	"Cataclysm.VoidDeathEnchantment.FeedingDarkPaysHalfADeathTheFirstTimeAnEnemyWithinFallsBelowHalf",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * "The first time an enemy within Feeding Dark falls below half of its health, you get half of what its death gives. A
 * Boss pays as before". A creature left at 45% within the aura gives 1% of maximum health at the next pulse; healed and
 * wounded again, nothing; its death then 2%. One killed from full health gives both, 3%. THE CONTROLS: one wounded 12 m
 * away gives nothing, a boss wounded to 45% counts by its own steps alone, and without the row a wound gives nothing.
 */
bool FCataclysmVoidFeedingDarkWoundsTest::RunTest(const FString&)
{
	using namespace CataclysmVoidDeathEnchantmentTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	FLastVoidFighter User(World, FVector::ZeroVector);
	FLastVoidFighter Plain(World, DeathWithoutTheRow);
	FLastVoidCreature Wounded(World, DeathMetres(5.0f, 0.0f));
	FLastVoidCreature Whole(World, DeathMetres(0.0f, 5.0f));
	FLastVoidCreature Outside(World, DeathMetres(-12.0f, 0.0f));
	FLastVoidCreature PlainWounded(World, DeathWithoutTheRow + DeathMetres(5.0f, 0.0f));
	User.Set(UCataclysmVitalAttributeSet::GetHealthAttribute(), 50000.0f);
	Plain.Set(UCataclysmVitalAttributeSet::GetHealthAttribute(), 50000.0f);
	UCataclysmAuraSkill* Skill = User.GrantRow<UCataclysmAuraSkill>(TEXT("Void_All_Aura"));
	UCataclysmAuraSkill* PlainSkill = Plain.GrantRow<UCataclysmAuraSkill>(TEXT("Void_All_Aura"));
	if (!TestTrue(TEXT("set-up: the skill is granted twice"), Skill && PlainSkill)
		|| !TestEqual(TEXT("set-up: the row gives its lines"), WearVoidRow(User,
			TEXT("Positive_The_first_time_an_enemy_within_Feeding_Dark_fall")), 1))
	{
		return false;
	}
	const auto Recovered = [](const FLastVoidFighter& Who) { return Who.Health() - 50000.0f; };

	TestTrue(TEXT("both switch it on"), User.Use(Skill) && Plain.Use(PlainSkill));
	Wounded.LeaveAt(45.0f);
	Outside.LeaveAt(45.0f);
	PlainWounded.LeaveAt(45.0f);
	CataclysmTestWorld::RunClock(World, 1.1f);
	TestEqual(TEXT("one wounded within gives half of 2%"), Recovered(User), 1000.0f, 1.0f);
	TestEqual(TEXT("once"), Skill->TimesFedByWounds, 1);
	TestEqual(TEXT("control: without the row a wound gives nothing"), Recovered(Plain), 0.0f, 0.01f);
	Wounded.LeaveAt(100.0f);
	CataclysmTestWorld::RunClock(World, 1.1f);
	Wounded.LeaveAt(45.0f);
	CataclysmTestWorld::RunClock(World, 1.1f);
	TestEqual(TEXT("healed and wounded again it gives nothing"), Recovered(User), 1000.0f, 1.0f);
	DeathOf(Wounded, User);
	TestEqual(TEXT("its death gives 2%"), Recovered(User), 3000.0f, 1.0f);
	DeathOf(Whole, User);
	TestEqual(TEXT("one killed from full health gives 3%"), Recovered(User), 6000.0f, 1.0f);

	FLastVoidCreature Boss(World, DeathMetres(5.0f, 5.0f), /*RarityStep=*/4);
	CataclysmTestWorld::RunClock(World, 1.1f);
	Boss.LeaveAt(45.0f);
	CataclysmTestWorld::RunClock(World, 1.1f);
	TestEqual(TEXT("control: a boss is not counted among the wounded"), Skill->TimesFedByWounds, 2);
	DeathOf(PlainWounded, Plain);
	TestEqual(TEXT("control: without the row a death gives 2%"), Recovered(Plain), 2000.0f, 1.0f);
	return true;
}

// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmVoidFeedingDarkLengthensTest,
	"Cataclysm.VoidDeathEnchantment.ADeathInFeedingDarkLengthensARunningSupportSkillByASecondUpToEightForEachUse",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * "Each death within Feeding Dark also makes your running Support skill last 1 second longer, up to 8 seconds for each
 * use". Appetite, 8 seconds, with ten deaths within the aura lasts 16. Gravity Well's ground, the use of which is over
 * at once, gains a second for one death. THE CONTROLS: a death 12 m away adds nothing, and without the row Appetite ends
 * after 8 seconds although one died.
 */
bool FCataclysmVoidFeedingDarkLengthensTest::RunTest(const FString&)
{
	using namespace CataclysmVoidDeathEnchantmentTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	FLastVoidFighter User(World, FVector::ZeroVector);
	FLastVoidFighter Plain(World, DeathWithoutTheRow);
	FLastVoidFighter OnGround(World, DeathWithoutTheRow * -1.0f);
	TArray<TUniquePtr<FLastVoidCreature>> Ten;
	for (int32 Index = 0; Index < 10; ++Index)
	{
		Ten.Add(MakeUnique<FLastVoidCreature>(World, FRotator(0.0f, 36.0f * Index, 0.0f).RotateVector(DeathMetres(6.0f,
			0.0f))));
	}
	FLastVoidCreature PlainOne(World, DeathWithoutTheRow + DeathMetres(5.0f, 0.0f));
	FLastVoidCreature GroundOne(World, DeathWithoutTheRow * -1.0f + DeathMetres(0.0f, 5.0f));
	FLastVoidCreature GroundFar(World, DeathWithoutTheRow * -1.0f + DeathMetres(0.0f, 12.0f));
	UCataclysmAuraSkill* Skill = User.GrantRow<UCataclysmAuraSkill>(TEXT("Void_All_Aura"));
	UCataclysmAuraSkill* PlainSkill = Plain.GrantRow<UCataclysmAuraSkill>(TEXT("Void_All_Aura"));
	if (!TestTrue(TEXT("set-up: the skill is granted twice"), Skill && PlainSkill)
		|| !TestEqual(TEXT("set-up: the row gives its lines"), WearVoidRow(User,
			TEXT("Positive_Each_death_within_Feeding_Dark_also_makes_your_r")), 2))
	{
		return false;
	}
	UCataclysmAuraSkill* GroundAura = OnGround.GrantRow<UCataclysmAuraSkill>(TEXT("Void_All_Aura"));
	UCataclysmProjectileSkill* Well = OnGround.GrantRow<UCataclysmProjectileSkill>(TEXT("Void_Staff_Support"));
	UCataclysmSelfBuffSkill* Buff = User.GrantRow<UCataclysmSelfBuffSkill>(TEXT("Void_Fist_Support"));
	UCataclysmSelfBuffSkill* PlainBuff = Plain.GrantRow<UCataclysmSelfBuffSkill>(TEXT("Void_Fist_Support"));
	if (!TestTrue(TEXT("set-up: the other skills are granted"), GroundAura && Well && Buff && PlainBuff)
		|| !TestEqual(TEXT("set-up: with the row"), WearVoidRow(OnGround,
			TEXT("Positive_Each_death_within_Feeding_Dark_also_makes_your_r")), 2))
	{
		return false;
	}

	TestTrue(TEXT("the auras are switched on"), User.Use(Skill) && Plain.Use(PlainSkill) && OnGround.Use(GroundAura));
	TestTrue(TEXT("and the buffs taken"), User.Use(Buff) && Plain.Use(PlainBuff));
	TestTrue(TEXT("and the well opened"), OnGround.UseAimedAt(Well, DeathWithoutTheRow * -1.0f + DeathMetres(5.0f,
		0.0f)));
	LastVoidFlyEveryShot(World);
	ACataclysmGroundZone* Zone = LastVoidOnlyZoneOf(World, OnGround.Actor);
	if (!TestNotNull(TEXT("set-up: its ground lies"), Zone))
	{
		return false;
	}
	const float Left = Zone->GetLifeSpan();
	DeathOf(GroundFar, OnGround);
	TestEqual(TEXT("control: a death 12 m away adds nothing"), Zone->GetLifeSpan(), Left, 0.01f);
	DeathOf(GroundOne, OnGround);
	TestEqual(TEXT("one within adds a second to the ground"), Zone->GetLifeSpan(), Left + 1.0f, 0.01f);
	TArray<TUniquePtr<FLastVoidCreature>> EightMore;
	for (int32 Index = 0; Index < 8; ++Index)
	{
		EightMore.Add(MakeUnique<FLastVoidCreature>(World,
			DeathWithoutTheRow * -1.0f + FRotator(0.0f, 45.0f * Index, 0.0f).RotateVector(DeathMetres(6.0f, 0.0f))));
	}
	for (const TUniquePtr<FLastVoidCreature>& Each : EightMore)
	{
		DeathOf(*Each, OnGround);
	}
	TestEqual(TEXT("nine within add eight"), Zone->GetLifeSpan(), Left + 8.0f, 0.01f);

	for (const TUniquePtr<FLastVoidCreature>& Each : Ten)
	{
		DeathOf(*Each, User);
	}
	DeathOf(PlainOne, Plain);
	CataclysmTestWorld::RunClock(World, 7.7f);
	TestTrue(TEXT("7.7 seconds on both buffs run"), Buff->IsActive() && PlainBuff->IsActive());
	CataclysmTestWorld::RunClock(World, 0.6f);
	TestFalse(TEXT("control: 8.3 seconds on the one without the row has ended"), PlainBuff->IsActive());
	CataclysmTestWorld::RunClock(World, 7.4f);
	TestTrue(TEXT("15.7 seconds on the other runs"), Buff->IsActive());
	CataclysmTestWorld::RunClock(World, 0.6f);
	TestFalse(TEXT("and 16.3 seconds on it has ended"), Buff->IsActive());

	// AND ANOTHER USE COUNTS FROM NOUGHT.
	FLastVoidCreature Later(World, DeathMetres(6.0f, 0.0f));
	TestTrue(TEXT("it is taken a second time"), User.UseAimedAt(Buff, FVector::ZeroVector));
	DeathOf(Later, User);
	CataclysmTestWorld::RunClock(World, 8.7f);
	TestTrue(TEXT("one death: 8.7 seconds on it runs"), Buff->IsActive());
	CataclysmTestWorld::RunClock(World, 0.6f);
	TestFalse(TEXT("and 9.3 seconds on it has ended"), Buff->IsActive());
	return true;
}

// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmVoidSwallowsShotsFromAnOriginTest,
	"Cataclysm.VoidDeathEnchantment.SwallowedLightCastFromAnotherPlaceStillSwallowsShotsRoundItsHolder",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * A copy of Swallowed Light that is cast from another place, as a trap casts it, swallows the shots round whoever holds it.
 * A shot 2.5 m from the holder is gone. THE CONTROL: one 2.5 m from the place it was cast from, 20 m away, flies on.
 */
bool FCataclysmVoidSwallowsShotsFromAnOriginTest::RunTest(const FString&)
{
	using namespace CataclysmVoidDeathEnchantmentTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	FLastVoidFighter User(World, FVector::ZeroVector);
	FLastVoidCreature Archer(World, DeathMetres(40.0f, 0.0f));
	Archer.Set(UCataclysmCombatAttributeSet::GetAttackDamageAttribute(), 100.0f);
	UCataclysmSelfBuffSkill* Skill = User.GrantRow<UCataclysmSelfBuffSkill>(TEXT("Void_Greatsword_Support"));
	if (!TestNotNull(TEXT("set-up: the skill is granted"), Skill)
		|| !TestEqual(TEXT("set-up: the row gives its lines"), WearVoidRow(User,
			TEXT("Positive_While_Swallowed_Light_lasts_it_also_swallows_an")), 2))
	{
		return false;
	}
	const FVector Origin = DeathMetres(20.0f, 0.0f);
	Skill->bFreeRepeatHasOrigin = true;
	Skill->FreeRepeatOrigin = Origin;
	TestTrue(TEXT("it is used"), User.UseAimedAt(Skill, Origin));
	const auto AtHolder = DeathShot(Archer, DeathMetres(2.5f, 0.0f), FVector::ZeroVector);
	const auto AtOrigin = DeathShot(Archer, Origin + DeathMetres(2.5f, 0.0f), Origin);
	TestTrue(TEXT("set-up: both shots fly, and it is cast from elsewhere"),
			 DeathShotFlies(AtHolder) && DeathShotFlies(AtOrigin) && Skill->bFreeRepeatHasOrigin);
	CataclysmTestWorld::RunClock(World, 0.5f);
	TestFalse(TEXT("the one near the holder is swallowed"), DeathShotFlies(AtHolder));
	TestTrue(TEXT("control: the one near the place it was cast from flies on"), DeathShotFlies(AtOrigin));
	return true;
}

// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmVoidFallInwardRowEndsTest,
	"Cataclysm.VoidDeathEnchantment.FallInwardsRowOfReturnsEndsOnceItsOwnCooldownHasPassed",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * "At most twice in a row". Fall Inward has made itself ready once; 5 seconds later, when its own cooldown of 4.4 would have run
 * out, a use that drags four counts as the first of a new row. THE CONTROL: used after 4 seconds, it counts as the second.
 */
bool FCataclysmVoidFallInwardRowEndsTest::RunTest(const FString&)
{
	using namespace CataclysmVoidDeathEnchantmentTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	FLastVoidFighter Waits(World, FVector::ZeroVector);
	FLastVoidFighter Sooner(World, DeathWithoutTheRow);
	TArray<TUniquePtr<FLastVoidCreature>> Crowd;
	for (const FVector& Lane : {FVector::ZeroVector, DeathWithoutTheRow})
	{
		for (const float Landing : {12.0f, 24.0f})
		{
			for (const FVector& Place : {DeathMetres(0.0f, 4.0f), DeathMetres(0.0f, -4.0f), DeathMetres(3.0f, 3.0f),
				DeathMetres(3.0f, -3.0f)})
			{
				Crowd.Add(MakeUnique<FLastVoidCreature>(World, Lane + DeathMetres(Landing, 0.0f) + Place));
			}
		}
	}
	UCataclysmMovementSkill* Skill = Waits.GrantRow<UCataclysmMovementSkill>(TEXT("Void_Greatsword_Movement"));
	UCataclysmMovementSkill* OtherSkill = Sooner.GrantRow<UCataclysmMovementSkill>(TEXT("Void_Greatsword_Movement"));
	const TCHAR* const Row = TEXT("Positive_If_Fall_Inward_drags_at_least_4_enemies_it_is_r");
	if (!TestTrue(TEXT("set-up: the skill is granted twice"), Skill && OtherSkill)
		|| !TestEqual(TEXT("set-up: the row gives its lines"), WearVoidRow(Waits, Row) + WearVoidRow(Sooner, Row), 4))
	{
		return false;
	}
	TestTrue(TEXT("both are used"), Waits.Use(Skill) && Sooner.Use(OtherSkill));
	TestTrue(TEXT("set-up: each is ready once"), Skill->ReadyAgainInARow == 1 && OtherSkill->ReadyAgainInARow == 1);
	CataclysmTestWorld::RunClock(World, 4.0f);
	TestTrue(TEXT("control: used after 4 seconds"), Sooner.Use(OtherSkill));
	TestEqual(TEXT("control: that is the second in a row"), OtherSkill->ReadyAgainInARow, 2);
	CataclysmTestWorld::RunClock(World, 1.0f);
	TestTrue(TEXT("used after 5 seconds"), Waits.Use(Skill));
	TestEqual(TEXT("that is the first of a new row"), Skill->ReadyAgainInARow, 1);
	TestFalse(TEXT("and it is ready"), Waits.WaitsFor(ECataclysmAbilitySlot::Movement));
	return true;
}

// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmVoidAbsentCutSpendsTest,
	"Cataclysm.VoidDeathEnchantment.AbsentCutsCutsKeepWhatTheUseSpentAndNotTheBonusFromBehind",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * What a use of Absent Cut spends counts for its cuts as for its stab: with a held 50% for the next skill a splintered creature
 * loses 138 and not 92. "The bonus from behind counts only for the stab": the one cut has its back to the user.
 */
bool FCataclysmVoidAbsentCutSpendsTest::RunTest(const FString&)
{
	using namespace CataclysmVoidDeathEnchantmentTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	FLastVoidFighter User(World, FVector::ZeroVector);
	FLastVoidCreature Struck(World, DeathMetres(2.0f, 0.0f));
	FLastVoidCreature Cut(World, DeathMetres(0.0f, 5.0f));
	// ITS BACK TO THE USER, who stands south of it.
	Cut.Actor->SetActorRotation(FRotator(0.0f, 90.0f, 0.0f));
	Cut.System->AddLooseGameplayTag(UCataclysmDebuffs::VoidSplinterTag());
	UCataclysmStrikeSkill* Skill = User.GrantRow<UCataclysmStrikeSkill>(TEXT("Void_Dagger_Heavy"));
	if (!TestNotNull(TEXT("set-up: the skill is granted"), Skill)
		|| !TestEqual(TEXT("set-up: the row gives its lines"), WearVoidRow(User,
			TEXT("Positive_Absent_Cut_also_cuts_up_to_8_splintered_enemies")), 3))
	{
		return false;
	}
	User.System->GrantNextUseCharge(FName(TEXT("TestCharge")), /*bAttack=*/false, /*Percent=*/50.0f, /*Cap=*/1);
	TestTrue(TEXT("it is used"), User.Use(Skill));
	TestEqual(TEXT("set-up: the charge is spent"), Skill->LastNextUseIncreasePercent, 50.0f, 0.01f);
	TestTrue(TEXT("set-up: and it stabs"), Struck.Lost() > 0.0f);
	TestEqual(TEXT("the cut deals 92 and half as much again"), Cut.Lost(), 138.0f, 1.0f);
	return true;
}

// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmVoidAppetiteMawTest,
	"Cataclysm.VoidDeathEnchantment.AnEnemyTheMawEatsWhileAppetiteRunsPassesItsHealthOnAsAppetitesKill",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * For The Maw an enemy eaten while Appetite runs counts as killed by it. A swing eats a creature left at 5%: the one 3 m from it
 * loses the health it still had, once. THE CONTROL: eaten without Appetite, nobody else is hurt.
 */
bool FCataclysmVoidAppetiteMawTest::RunTest(const FString&)
{
	using namespace CataclysmVoidDeathEnchantmentTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	// PLAYER CHARACTERS: only a player's hit asks whether what it struck is eaten.
	FStandPlayer User(World);
	FStandPlayer Plain(World);
	if (!TestTrue(TEXT("set-up: two players whose skills find their cursor"), User.IsReady() && Plain.IsReady()))
	{
		return false;
	}
	Plain.Player->SetActorLocation(DeathWithoutTheRow);
	FLastVoidCreature Eaten(World, DeathMetres(2.0f, 0.0f));
	FLastVoidCreature Next(World, DeathMetres(5.0f, 0.0f));
	FLastVoidCreature PlainEaten(World, DeathWithoutTheRow + DeathMetres(2.0f, 0.0f));
	FLastVoidCreature PlainNext(World, DeathWithoutTheRow + DeathMetres(5.0f, 0.0f));
	const FString Swings(TEXT("Radius=3; Angle=90; MaxTargets=1"));
	UCataclysmStrikeSkill* Swing = GrantDeathSwing(User, Swings);
	UCataclysmStrikeSkill* PlainSwing = GrantDeathSwing(Plain, Swings);
	UCataclysmSelfBuffSkill* Skill = User.GrantRow<UCataclysmSelfBuffSkill>(TEXT("Void_Fist_Support"));
	const TArray<const TCHAR*> Row = {TEXT("Positive_When_Appetite_kills_an_enemy_the_health_it_stil")};
	const TMap<FName, float> TheMaw = {{FName(UCataclysmEating::LimitPercentStat), 15.0f},
									   {FName(UCataclysmEating::ReachMetresStat), 3.0f}};
	if (!TestTrue(TEXT("set-up: the skills are granted"), Swing && PlainSwing && Skill)
		|| !TestEqual(TEXT("set-up: the row gives its lines"),
					  WearVoidRowsOn(*User.System, Row, TheMaw) + WearVoidRowsOn(*Plain.System, Row, TheMaw), 2))
	{
		return false;
	}
	User.Fill(/*Attack=*/100.0f);
	Plain.Fill(/*Attack=*/100.0f);
	TestTrue(TEXT("it takes the buff"), User.UseAimedAt(Skill, DeathMetres(2.0f, 0.0f)));
	Swing->SwingOnce();
	const float Took = Eaten.Lost();
	TestTrue(TEXT("set-up: a swing takes something and kills nobody"), Took > 0.0f && !Eaten.IsDead());
	Eaten.LeaveAt(5.0f);
	PlainEaten.LeaveAt(5.0f);
	Swing->SwingOnce();
	PlainSwing->SwingOnce();
	TestTrue(TEXT("it dies"), Eaten.IsDead());
	TestEqual(TEXT("set-up: by being eaten"), UCataclysmEating::SecondsSinceEaten(User.System), 0.0f, 0.001f);
	TestEqual(TEXT("the nearest other takes the health it still had, once"), Next.Lost(), 5000.0f - Took, 1.0f);
	TestTrue(TEXT("control: without Appetite it is eaten too"),
			 PlainEaten.IsDead() && UCataclysmEating::SecondsSinceEaten(Plain.System) == 0.0f);
	TestEqual(TEXT("control: and nobody else is hurt"), PlainNext.Lost(), 0.0f, 0.01f);
	return true;
}

// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmVoidNullBoltLensTest,
	"Cataclysm.VoidDeathEnchantment.WithNobodyUnsplinteredAheadNullBoltTurnsAsLensSays",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Null Bolt turns to one without a splinter; with nobody such ahead it turns as its user's other shots do. For a user with the
 * Singularity's Lens a splintered creature 10 m east and 3 m north is struck. THE CONTROLS: without Lens it is not, and with one
 * without a splinter as far to the south, the bolt goes to that one.
 */
bool FCataclysmVoidNullBoltLensTest::RunTest(const FString&)
{
	using namespace CataclysmVoidDeathEnchantmentTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	const FVector LensLane = FVector::ZeroVector;
	const FVector PlainLane = DeathWithoutTheRow;
	const FVector CleanLane = DeathWithoutTheRow * -1.0f;
	FLastVoidFighter Lens(World, LensLane);
	FLastVoidFighter Plain(World, PlainLane);
	FLastVoidFighter Both(World, CleanLane);
	FLastVoidCreature LensNorth(World, LensLane + DeathMetres(10.0f, 3.0f));
	FLastVoidCreature PlainNorth(World, PlainLane + DeathMetres(10.0f, 3.0f));
	FLastVoidCreature BothNorth(World, CleanLane + DeathMetres(10.0f, 3.0f));
	FLastVoidCreature BothSouth(World, CleanLane + DeathMetres(10.0f, -3.0f));
	for (const FLastVoidCreature* Each : {&LensNorth, &PlainNorth, &BothNorth})
	{
		Each->System->AddLooseGameplayTag(UCataclysmDebuffs::VoidSplinterTag());
	}
	const TArray<const TCHAR*> Row = {TEXT("Positive_Null_Bolt_turns_toward_the_nearest_enemy_ahead_o")};
	const TMap<FName, float> LensStat = {{FName(ACataclysmProjectile::SeeksTheCrowdMetresStat), 14.0f}};
	UCataclysmProjectileSkill* LensSkill = Lens.GrantRow<UCataclysmProjectileSkill>(TEXT("Void_Wand_Heavy"));
	UCataclysmProjectileSkill* PlainSkill = Plain.GrantRow<UCataclysmProjectileSkill>(TEXT("Void_Wand_Heavy"));
	UCataclysmProjectileSkill* BothSkill = Both.GrantRow<UCataclysmProjectileSkill>(TEXT("Void_Wand_Heavy"));
	if (!TestTrue(TEXT("set-up: the skill is granted three times"), LensSkill && PlainSkill && BothSkill)
		|| !TestEqual(TEXT("set-up: the row gives its line to each"),
					  WearVoidRowsOn(*Lens.System, Row, LensStat) + WearVoidRowsOn(*Plain.System, Row)
						  + WearVoidRowsOn(*Both.System, Row, LensStat), 3))
	{
		return false;
	}
	TestTrue(TEXT("all three are used"), Lens.UseAimedAt(LensSkill, LensLane + DeathMetres(14.0f, 0.0f))
											 && Plain.UseAimedAt(PlainSkill, PlainLane + DeathMetres(14.0f, 0.0f))
											 && Both.UseAimedAt(BothSkill, CleanLane + DeathMetres(14.0f, 0.0f)));
	LastVoidFlyEveryShot(World);
	TestTrue(TEXT("with Lens the splintered one is struck"), LensNorth.Lost() > 0.0f);
	TestEqual(TEXT("control: without Lens it is not"), PlainNorth.Lost(), 0.0f, 0.01f);
	TestTrue(TEXT("control: one without a splinter is struck before it"), BothSouth.Lost() > 0.0f);
	TestEqual(TEXT("control: and the splintered one is not"), BothNorth.Lost(), 0.0f, 0.01f);
	return true;
}

// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmVoidDreadWhisperParanoiaTest,
	"Cataclysm.VoidDeathEnchantment.ParanoiaPassesDreadWhispersTurnedFearOnAsOneThatDrawsIn",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The Avatar of Madness's Paranoia passes a fear on to those near the frightened. A fear of Dread Whisper's that draws to its
 * user is passed on as one: a creature 5 m from the one struck, which the whisper did not reach, comes to the user too.
 */
bool FCataclysmVoidDreadWhisperParanoiaTest::RunTest(const FString&)
{
	using namespace CataclysmVoidDeathEnchantmentTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	// A PLAYER CHARACTER: who stands round whom is asked for a character alone.
	FStandPlayer User(World);
	if (!TestTrue(TEXT("set-up: a player whose skills find its cursor"), User.IsReady()))
	{
		return false;
	}
	FLastVoidCreature Struck(World, DeathMetres(8.0f, 0.0f));
	FLastVoidCreature Near(World, DeathMetres(8.0f, 5.0f));
	UCataclysmDebuffSkill* Skill = User.GrantRow<UCataclysmDebuffSkill>(TEXT("Void_Wand_Special"));
	if (!TestNotNull(TEXT("set-up: the skill is granted"), Skill)
		|| !TestEqual(TEXT("set-up: the row gives its line"),
					  WearVoidRowsOn(*User.System, {TEXT("Positive_Enemies_struck_by_Dread_Whisper_come_to_you_inst")},
									 {{FName(UCataclysmMadnessFear::ParanoiaMetresStat), 6.0f}}), 1))
	{
		return false;
	}
	User.Fill(/*Attack=*/100.0f);
	TestTrue(TEXT("it is used"), User.UseAimedAt(Skill, DeathMetres(8.0f, 0.0f)));
	TestTrue(TEXT("set-up: it frightens the one and not the other"),
			 UCataclysmFear::IsFeared(Struck.Actor) && !UCataclysmFear::IsFeared(Near.Actor));
	UCataclysmMadnessFear::Step(User.Player);
	TestTrue(TEXT("Paranoia passes it on"), UCataclysmFear::IsFeared(Near.Actor));
	const FVector ToTheUser = (User.Player->GetActorLocation() - Near.Actor->GetActorLocation()).GetSafeNormal2D();
	TestTrue(TEXT("and it leads to the user"),
			 FVector::DotProduct(UCataclysmFear::FleeDirectionFor(Near.Actor), ToTheUser) > 0.9f);
	return true;
}

// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmVoidShardChainTest,
	"Cataclysm.VoidDeathEnchantment.AShardThatKillsTwiceFliesOnTwiceAndOneThatPiercesTurnsWhereItKills",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * "A shard that kills an enemy flies on to the nearest enemy within 6 meters". One shard kills two weak creatures one after the
 * other and strikes the third, 5 m north of the second. AND WITH "Spells pierce through all enemies in their path" both hold:
 * the shard goes through a healthy creature, kills a weak one behind it and turns to the one 5 m north of that; the one 5.5 m
 * further along its first way is not struck.
 */
bool FCataclysmVoidShardChainTest::RunTest(const FString&)
{
	using namespace CataclysmVoidDeathEnchantmentTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	FLastVoidFighter User(World, FVector::ZeroVector);
	FLastVoidFighter Pierces(World, DeathWithoutTheRow);
	FLastVoidCreature Weak(World, DeathMetres(6.0f, 0.0f));
	FLastVoidCreature AlsoWeak(World, DeathMetres(11.0f, 0.0f));
	FLastVoidCreature Third(World, DeathMetres(11.0f, 5.0f));
	FLastVoidCreature Through(World, DeathWithoutTheRow + DeathMetres(3.0f, 0.0f));
	FLastVoidCreature Killed(World, DeathWithoutTheRow + DeathMetres(6.0f, 0.0f));
	FLastVoidCreature TurnedTo(World, DeathWithoutTheRow + DeathMetres(6.0f, 5.0f));
	FLastVoidCreature StraightOn(World, DeathWithoutTheRow + DeathMetres(11.5f, 0.0f));
	Weak.LeaveAt(0.01f);
	AlsoWeak.LeaveAt(0.01f);
	Killed.LeaveAt(0.01f);
	UCataclysmProjectileSkill* Skill = User.GrantRow<UCataclysmProjectileSkill>(TEXT("Void_Staff_Special"));
	UCataclysmProjectileSkill* PierceSkill = Pierces.GrantRow<UCataclysmProjectileSkill>(TEXT("Void_Staff_Special"));
	const TCHAR* const FliesOn = TEXT("Positive_A_shard_that_kills_an_enemy_flies_on_to_the_near");
	if (!TestTrue(TEXT("set-up: the skill is granted twice"), Skill && PierceSkill)
		|| !TestEqual(TEXT("set-up: the row gives its line"), WearVoidRow(User, FliesOn), 1)
		|| !TestEqual(TEXT("set-up: and both rows give theirs"),
					  WearVoidRowsOn(*Pierces.System,
									 {FliesOn, TEXT("Positive_Spells_pierce_through_all_enemies_in_their_path")}), 2))
	{
		return false;
	}
	// THE FIRST SHARD ALONE: the clock is not run, so no other is loosed.
	TestTrue(TEXT("both are used"),
			 User.UseAimedAt(Skill, DeathMetres(6.0f, 0.0f))
				 && Pierces.UseAimedAt(PierceSkill, DeathWithoutTheRow + DeathMetres(6.0f, 0.0f)));
	TestEqual(TEXT("set-up: one shard each"), Skill->ThrowsMade + PierceSkill->ThrowsMade, 2);
	LastVoidFlyEveryShot(World);
	TestTrue(TEXT("one shard kills two"), Weak.IsDead() && AlsoWeak.IsDead());
	TestEqual(TEXT("and strikes the third"), Third.Lost(), 25.0f, 0.5f);
	TestEqual(TEXT("one that pierces goes through the first"), Through.Lost(), 25.0f, 0.5f);
	TestTrue(TEXT("and kills the second"), Killed.IsDead());
	TestEqual(TEXT("and turns there to the nearest"), TurnedTo.Lost(), 25.0f, 0.5f);
	TestEqual(TEXT("and does not fly straight on"), StraightOn.Lost(), 0.0f, 0.01f);
	return true;
}

// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmVoidFeedingDarkPaysAsBeforeTest,
	"Cataclysm.VoidDeathEnchantment.AWoundInFeedingDarkShortensCooldownsByAQuarterSecondAndABossPaysAsBefore",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * "You get half of what its death gives": a wound takes 0.25 seconds from a running cooldown, where a death takes 0.5. "A Boss
 * pays as before": a boss wounded from 60% to 45% gives its user as much health with the row as another gets without it.
 */
bool FCataclysmVoidFeedingDarkPaysAsBeforeTest::RunTest(const FString&)
{
	using namespace CataclysmVoidDeathEnchantmentTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	FLastVoidFighter User(World, FVector::ZeroVector);
	FLastVoidFighter Plain(World, DeathWithoutTheRow);
	FLastVoidCreature Wounded(World, DeathMetres(5.0f, 0.0f));
	FLastVoidCreature PlainWounded(World, DeathWithoutTheRow + DeathMetres(5.0f, 0.0f));
	FLastVoidCreature Boss(World, DeathMetres(-5.0f, 5.0f), /*RarityStep=*/4);
	FLastVoidCreature PlainBoss(World, DeathWithoutTheRow + DeathMetres(-5.0f, 5.0f), /*RarityStep=*/4);
	UCataclysmAuraSkill* Skill = User.GrantRow<UCataclysmAuraSkill>(TEXT("Void_All_Aura"));
	UCataclysmAuraSkill* PlainSkill = Plain.GrantRow<UCataclysmAuraSkill>(TEXT("Void_All_Aura"));
	UCataclysmSelfBuffSkill* Buff = User.GrantRow<UCataclysmSelfBuffSkill>(TEXT("Void_Fist_Support"));
	UCataclysmSelfBuffSkill* PlainBuff = Plain.GrantRow<UCataclysmSelfBuffSkill>(TEXT("Void_Fist_Support"));
	if (!TestTrue(TEXT("set-up: the skills are granted"), Skill && PlainSkill && Buff && PlainBuff)
		|| !TestEqual(TEXT("set-up: the row gives its line"), WearVoidRow(User,
			TEXT("Positive_The_first_time_an_enemy_within_Feeding_Dark_fall")), 1))
	{
		return false;
	}
	const auto CooldownLeft = [](const FLastVoidFighter& Who)
	{
		float Left = 0.0f;
		for (const float Each : Who.System->GetActiveEffectsTimeRemaining(FGameplayEffectQuery::MakeQuery_MatchAnyOwningTags(
				 FGameplayTagContainer(UCataclysmSkillSlots::CooldownTag(ECataclysmAbilitySlot::Support)))))
		{
			Left = FMath::Max(Left, Each);
		}
		return Left;
	};
	TestTrue(TEXT("both switch it on"), User.Use(Skill) && Plain.Use(PlainSkill));
	TestTrue(TEXT("and use a skill that then waits"), User.Use(Buff) && Plain.Use(PlainBuff));
	TestTrue(TEXT("set-up: it waits"), CooldownLeft(User) > 5.0f);
	Wounded.LeaveAt(45.0f);
	PlainWounded.LeaveAt(45.0f);
	CataclysmTestWorld::RunClock(World, 1.1f);
	TestEqual(TEXT("a wound takes a quarter of a second"), CooldownLeft(Plain) - CooldownLeft(User), 0.25f, 0.01f);

	Boss.LeaveAt(60.0f);
	PlainBoss.LeaveAt(60.0f);
	CataclysmTestWorld::RunClock(World, 1.1f);
	User.Set(UCataclysmVitalAttributeSet::GetHealthAttribute(), 1000.0f);
	Plain.Set(UCataclysmVitalAttributeSet::GetHealthAttribute(), 1000.0f);
	Boss.LeaveAt(45.0f);
	PlainBoss.LeaveAt(45.0f);
	CataclysmTestWorld::RunClock(World, 1.1f);
	TestTrue(TEXT("a boss's wounds pay"), Plain.Health() > 5000.0f);
	TestEqual(TEXT("and as much with the row as without it"), User.Health(), Plain.Health(), 0.5f);
	return true;
}

// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmVoidFeedingDarkLengthensOthersTest,
	"Cataclysm.VoidDeathEnchantment.ADeathInFeedingDarkLengthensGraspingDarkAcrossItsPulsesAndUnmakingWithAllItsParts",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Two more kinds of Support skill that a death within Feeding Dark makes last a second longer, at most eight for each use.
 * GRASPING DARK, an aura of 8 seconds: ten deaths spread over its pulses, and it ends after 16 seconds with 16 pulses.
 * UNMAKING, a curse of 8 seconds whose use is over at once: with ten deaths it lies for 16 seconds with both its parts. Worn with
 * the row that passes it on, it still passes on 12 seconds after it was laid; for its own 8 seconds there, because the eight
 * are used up.
 */
bool FCataclysmVoidFeedingDarkLengthensOthersTest::RunTest(const FString&)
{
	using namespace CataclysmVoidDeathEnchantmentTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	const TCHAR* const Longer = TEXT("Positive_Each_death_within_Feeding_Dark_also_makes_your_r");
	const FVector WhipLane = DeathWithoutTheRow;
	FLastVoidFighter Whip(World, WhipLane);
	FLastVoidFighter Wand(World, FVector::ZeroVector);
	const auto Victims = [World](const FVector& Lane, int32 Count)
	{
		TArray<TUniquePtr<FLastVoidCreature>> Made;
		for (int32 Index = 0; Index < Count; ++Index)
		{
			// BEHIND THE USER, out of the curse's 4 m round the place it is laid at.
			Made.Add(MakeUnique<FLastVoidCreature>(World,
				Lane + FRotator(0.0f, 120.0f + 12.0f * Index, 0.0f).RotateVector(DeathMetres(8.0f, 0.0f))));
		}
		return Made;
	};
	const TArray<TUniquePtr<FLastVoidCreature>> WhipVictims = Victims(WhipLane, 10);
	const TArray<TUniquePtr<FLastVoidCreature>> WandVictims = Victims(FVector::ZeroVector, 11);
	FLastVoidCreature First(World, DeathMetres(6.0f, 0.0f));
	FLastVoidCreature Stays(World, DeathMetres(8.0f, 0.0f));
	FLastVoidCreature Third(World, DeathMetres(6.0f, 5.5f));
	FLastVoidCreature Uncursed(World, DeathMetres(0.0f, -15.0f));
	UCataclysmAuraSkill* WhipAura = Whip.GrantRow<UCataclysmAuraSkill>(TEXT("Void_All_Aura"));
	UCataclysmAuraSkill* WandAura = Wand.GrantRow<UCataclysmAuraSkill>(TEXT("Void_All_Aura"));
	UCataclysmAuraSkill* Arms = Whip.GrantRow<UCataclysmAuraSkill>(TEXT("Void_Whip_Support"));
	UCataclysmDebuffSkill* Curse = Wand.GrantRow<UCataclysmDebuffSkill>(TEXT("Void_Wand_Support"));
	if (!TestTrue(TEXT("set-up: the skills are granted"), WhipAura && WandAura && Arms && Curse)
		|| !TestEqual(TEXT("set-up: the row gives its lines"), WearVoidRow(Whip, Longer), 2)
		|| !TestEqual(TEXT("set-up: and both rows theirs"),
					  WearVoidRowsOn(*Wand.System,
									 {Longer, TEXT("Positive_When_an_enemy_cursed_by_Unmaking_dies_the_curse")}), 4))
	{
		return false;
	}
	const auto Cursed = [](const FLastVoidCreature& Who)
	{
		return Who.System->HasMatchingGameplayTag(UCataclysmDebuffs::WeakenTag());
	};
	const float Whole = DeathPlainHit(Wand, Uncursed);

	TestTrue(TEXT("the auras are switched on"), Whip.Use(WhipAura) && Wand.Use(WandAura));
	TestTrue(TEXT("and both skills used"), Whip.Use(Arms) && Wand.UseAimedAt(Curse, DeathMetres(6.0f, 0.0f)));
	TestTrue(TEXT("set-up: the curse lies on two and not on the third"), Cursed(First) && Cursed(Stays) && !Cursed(Third));
	for (int32 Index = 0; Index < 10; ++Index)
	{
		DeathOf(*WandVictims[Index], Wand);
	}
	for (int32 Index = 0; Index < 5; ++Index)
	{
		DeathOf(*WhipVictims[Index], Whip);
	}
	CataclysmTestWorld::RunClock(World, 3.5f);
	for (int32 Index = 5; Index < 10; ++Index)
	{
		DeathOf(*WhipVictims[Index], Whip);
	}
	CataclysmTestWorld::RunClock(World, 8.5f);
	TestTrue(TEXT("12 seconds on the curse lies"), Cursed(First) && Cursed(Stays));
	DeathOf(First, Wand);
	TestTrue(TEXT("and passes on"), Cursed(Third));
	TestEqual(TEXT("with the damage taken"), DeathPlainHit(Wand, Third), Whole * 1.15f, Whole * 0.01f);
	DeathOf(*WandVictims[10], Wand);
	CataclysmTestWorld::RunClock(World, 3.7f);
	TestTrue(TEXT("15.7 seconds on the arms are out"), Arms->IsActive());
	TestTrue(TEXT("and the curse lies"), Cursed(Stays));
	TestEqual(TEXT("with the damage taken"), DeathPlainHit(Wand, Stays), Whole * 1.15f, Whole * 0.01f);
	CataclysmTestWorld::RunClock(World, 0.6f);
	TestFalse(TEXT("16.3 seconds on the arms are gone"), Arms->IsActive());
	TestEqual(TEXT("after 16 pulses"), Arms->PulsesMade, 16);
	TestFalse(TEXT("and so is the curse"), Cursed(Stays));
	TestEqual(TEXT("and its damage taken"), DeathPlainHit(Wand, Stays), Whole, Whole * 0.01f);
	CataclysmTestWorld::RunClock(World, 3.4f);
	TestTrue(TEXT("the one passed on lies for 7.7 seconds"), Cursed(Third));
	CataclysmTestWorld::RunClock(World, 0.5f);
	TestFalse(TEXT("and not for 8.2, though one more died"), Cursed(Third));
	return true;
}

#endif // WITH_AUTOMATION_TESTS
