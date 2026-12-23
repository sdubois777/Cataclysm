// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmGroundZone.h"
#include "AbilitySystem/CataclysmSilence.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmSkillTemplates.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "Misc/ScopeExit.h"
#include "Player/CataclysmPlayerController.h"
#include "Player/CataclysmPlayerState.h"
#include "Tests/CataclysmTestWorld.h"
#include "Tests/CataclysmVoidSkillFixture.h"

/**
 * THE VOID'S FOURTH BATCH OF SKILL ENCHANTMENTS, PLAYED: what a skill leaves standing, and what it does with what already
 * stands. The owner approved the lines on 2026-12-23. As in `CataclysmVoidDragEnchantmentTests.cpp`, each test wears the row
 * of the game's own table on the skill of the game's own table, beside the same use without it 80 m away.
 */
namespace CataclysmVoidStandingEnchantmentTest
{
	using namespace CataclysmVoidLastSkillsTest;

	const FVector StandWithoutTheRow(0.0f, 80.0f * LastVoidMetre, 0.0f);

	FVector StandMetres(float East, float North) { return FVector(East * LastVoidMetre, North * LastVoidMetre, 0.0f); }

	/** Kill `Who` by `By`'s hand, with no skill. */
	void StandKill(const FLastVoidCreature& Who, const FLastVoidFighter& By)
	{
		UCataclysmSkillEffects::ApplyDirectDamage(By.Actor, Who.Actor, 1.0e7f);
	}

	bool StandIsHeld(const FLastVoidCreature& Who) { return UCataclysmSkillEffects::IsPinned(Who.Actor); }

	bool StandIsSlowed(const FLastVoidCreature& Who)
	{
		const FGameplayTag Cripple = UCataclysmSkillShapes::StatusTagFor(TEXT("Cripple"));
		return Cripple.IsValid() && Who.System->HasMatchingGameplayTag(Cripple);
	}

	/** Set `Who` down at `Where`, as if it had walked there. */
	void StandWalk(const FLastVoidCreature& Who, const FVector& Where)
	{
		Who.Actor->SetActorLocation(FVector(Where.X, Where.Y, Who.Actor->GetActorLocation().Z));
	}

	/**
	 * A player character with the game's own controller, whose cursor a test can point. THE PLAYER STATE IS OWNED BY THE
	 * CONTROLLER, or a skill finds no controller to ask for its aim (`CataclysmWhipAimTests.cpp`).
	 */
	struct FStandPlayer
	{
		explicit FStandPlayer(UWorld* World)
		{
			Controller = World->SpawnActor<ACataclysmPlayerController>();
			FActorSpawnParameters OwnedByTheController;
			OwnedByTheController.Owner = Controller;
			ACataclysmPlayerState* State = World->SpawnActor<ACataclysmPlayerState>(OwnedByTheController);
			Player = World->SpawnActor<ACataclysmPlayerCharacter>(FVector::ZeroVector, FRotator::ZeroRotator);
			if (State && Controller && Player)
			{
				Controller->SetPlayerState(State);
				Controller->Possess(Player);
				System = State->GetCataclysmAbilitySystemComponent();
			}
		}

		bool IsReady() const
		{
			return System && System->AbilityActorInfo.IsValid() && System->AbilityActorInfo->PlayerController.Get() == Controller;
		}

		/** The pools an Ultimate asks, and `Attack` weapon damage. EACH MAXIMUM FIRST. */
		void Fill(float Attack) const
		{
			System->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetMaxManaAttribute(), 1000.0f);
			System->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetManaAttribute(), 1000.0f);
			System->SetNumericAttributeBase(UCataclysmClassResourceAttributeSet::GetMaxClassResourceAttribute(), 150.0f);
			System->SetNumericAttributeBase(UCataclysmClassResourceAttributeSet::GetClassResourceAttribute(), 150.0f);
			System->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetAttackDamageAttribute(), Attack);
		}

		template <typename T>
		T* GrantRow(const TCHAR* RowName) const
		{
			FCataclysmWeaponSkill Row;
			if (!UCataclysmWeaponSkills::SkillOfRow(UCataclysmWeaponSkills::LoadGeneratedTable(), FName(RowName), Row))
			{
				return nullptr;
			}
			const FGameplayAbilitySpecHandle Handle =
				System->GiveAbilityInSlot(T::StaticClass(), UCataclysmWeaponSkills::DesignedSlotOf(Row), /*Level=*/1, Player);
			FGameplayAbilitySpec* Spec = System->FindAbilitySpecFromHandle(Handle);
			T* Skill = Spec ? Cast<T>(Spec->GetPrimaryInstance()) : nullptr;
			if (Skill)
			{
				UCataclysmWeaponSkills::StampOnto(*Skill, Row);
			}
			return Skill;
		}

		/** Press the key of `Skill` with the cursor on the floor at `Aim`. */
		bool UseAt(const UCataclysmSkillTemplate* Skill, const FVector& Aim) const
		{
			Controller->PointCursorForTest(nullptr, Aim);
			return System->TryActivateAbility(Skill->GetCurrentAbilitySpecHandle(), /*bAllowRemoteActivation=*/false);
		}

		/** The key let go and pressed again while `Skill` runs. */
		void PressAgain(const UCataclysmSkillTemplate* Skill) const
		{
			if (FGameplayAbilitySpec* Spec = System->FindAbilitySpecFromHandle(Skill->GetCurrentAbilitySpecHandle()))
			{
				System->AbilitySpecInputReleased(*Spec);
				System->AbilitySpecInputPressed(*Spec);
			}
		}

		/** A plain hit for all its weapon damage, and what `Who` lost by it. */
		float Hit(const FLastVoidCreature& Who) const
		{
			const float Before = Who.Lost();
			UCataclysmSkillEffects::ApplyHit(Player, Who.Actor, /*DamagePercent=*/100.0f);
			return Who.Lost() - Before;
		}

		ACataclysmPlayerController* Controller = nullptr;
		ACataclysmPlayerCharacter* Player = nullptr;
		UCataclysmAbilitySystemComponent* System = nullptr;
	};
}

// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmVoidCutStaysTest,
	"Cataclysm.VoidStandingEnchantment.ErasuresCutStaysForTwoSecondsAndTakesHalfTheSwingFromEachThatComesIntoItOnce",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * "Erasure's cut stays in the air for 2 seconds where you made it: each enemy that comes into it takes 50% of the swing's
 * damage, once". One that walks in loses half of what the swing took from the one it struck, and no more when it walks in
 * again. The one struck loses nothing more while it stands there, and half when it comes back. THE CONTROLS: one that walks
 * in after 2.2 seconds loses nothing, and nor does one without the row. All of it inside a second but the last, because the
 * swing's splinter takes its first share after one.
 */
bool FCataclysmVoidCutStaysTest::RunTest(const FString&)
{
	using namespace CataclysmVoidStandingEnchantmentTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	FLastVoidFighter User(World, FVector::ZeroVector);
	FLastVoidFighter Plain(World, StandWithoutTheRow);
	FLastVoidCreature Struck(World, StandMetres(2.5f, 0.0f));
	FLastVoidCreature Comer(World, StandMetres(9.0f, 0.0f));
	FLastVoidCreature Late(World, StandMetres(9.0f, 4.0f));
	FLastVoidCreature PlainStruck(World, StandWithoutTheRow + StandMetres(2.5f, 0.0f));
	FLastVoidCreature PlainComer(World, StandWithoutTheRow + StandMetres(9.0f, 0.0f));
	UCataclysmStrikeSkill* Skill = User.GrantRow<UCataclysmStrikeSkill>(TEXT("Void_Greatsword_Heavy"));
	UCataclysmStrikeSkill* PlainSkill = Plain.GrantRow<UCataclysmStrikeSkill>(TEXT("Void_Greatsword_Heavy"));
	if (!TestTrue(TEXT("set-up: the skill is granted twice"), Skill && PlainSkill)
		|| !TestEqual(TEXT("set-up: the row gives its lines"), WearVoidRow(User,
			TEXT("Positive_Erasure_s_cut_stays_in_the_air_for_2_seconds_whe")), 2))
	{
		return false;
	}

	TestTrue(TEXT("both swing"), User.UseAimedAt(Skill, StandMetres(3.0f, 0.0f))
		&& Plain.UseAimedAt(PlainSkill, StandWithoutTheRow + StandMetres(3.0f, 0.0f)));
	const float Whole = Struck.Lost();
	TestTrue(TEXT("set-up: the one ahead is struck"), Whole > 0.0f && PlainStruck.Lost() > 0.0f);
	CataclysmTestWorld::RunClock(World, 0.2f);
	TestEqual(TEXT("it loses nothing more while it stands there"), Struck.Lost(), Whole, 0.01f);

	StandWalk(Comer, StandMetres(2.5f, 1.5f));
	StandWalk(PlainComer, StandWithoutTheRow + StandMetres(2.5f, 1.5f));
	CataclysmTestWorld::RunClock(World, 0.15f);
	TestEqual(TEXT("one that walks in takes half of the swing"), Comer.Lost(), Whole * 0.5f, Whole * 0.01f);
	TestEqual(TEXT("control: without the row nothing"), PlainComer.Lost(), 0.0f, 0.01f);
	StandWalk(Comer, StandMetres(9.0f, 0.0f));
	StandWalk(Struck, StandMetres(9.0f, -4.0f));
	CataclysmTestWorld::RunClock(World, 0.1f);
	StandWalk(Comer, StandMetres(2.5f, 1.5f));
	StandWalk(Struck, StandMetres(2.5f, 0.0f));
	CataclysmTestWorld::RunClock(World, 0.15f);
	TestEqual(TEXT("and nothing more when it walks in again"), Comer.Lost(), Whole * 0.5f, Whole * 0.01f);
	TestEqual(TEXT("the one the swing struck takes half when it comes back"), Struck.Lost(), Whole * 1.5f, Whole * 0.01f);

	CataclysmTestWorld::RunClock(World, 1.6f);
	StandWalk(Late, StandMetres(2.5f, -1.5f));
	CataclysmTestWorld::RunClock(World, 0.3f);
	TestEqual(TEXT("control: 2.2 seconds after the swing the cut is gone"), Late.Lost(), 0.0f, 0.01f);
	return true;
}

// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmVoidLongDarkThrowsTest,
	"Cataclysm.VoidStandingEnchantment.WhileLongDarkLastsAHitThrowsAnEnemyWithinFiveMetresThreeMetresAndThenHalfAsFar",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * "While Long Dark lasts, each hit on an enemy within 5 meters throws it 3 meters away from you. Each throw within 5 seconds
 * of the last on the same enemy goes half as far". One struck at 2 m stands at 5 m, and at 6.5 m after the next. THE
 * CONTROLS: one struck at 7 m stays, and so does one struck at 2 m without the row, or once the 8 seconds are over.
 */
bool FCataclysmVoidLongDarkThrowsTest::RunTest(const FString&)
{
	using namespace CataclysmVoidStandingEnchantmentTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	FLastVoidFighter User(World, FVector::ZeroVector);
	FLastVoidFighter Plain(World, StandWithoutTheRow);
	FLastVoidCreature Near(World, StandMetres(2.0f, 0.0f));
	FLastVoidCreature Far(World, StandMetres(-7.0f, 0.0f));
	FLastVoidCreature After(World, StandMetres(0.0f, 20.0f));
	FLastVoidCreature PlainNear(World, StandWithoutTheRow + StandMetres(2.0f, 0.0f));
	UCataclysmSelfBuffSkill* Skill = User.GrantRow<UCataclysmSelfBuffSkill>(TEXT("Void_Spear_Support"));
	UCataclysmSelfBuffSkill* PlainSkill = Plain.GrantRow<UCataclysmSelfBuffSkill>(TEXT("Void_Spear_Support"));
	const TCHAR* const BlowCell = TEXT("Radius=9; Angle=40; MaxTargets=1");
	UCataclysmStrikeSkill* Blow =
		User.Grant<UCataclysmStrikeSkill>(ECataclysmAbilitySlot::BasicAttack, BlowCell, TEXT("A blow at one enemy"));
	UCataclysmStrikeSkill* PlainBlow =
		Plain.Grant<UCataclysmStrikeSkill>(ECataclysmAbilitySlot::BasicAttack, BlowCell, TEXT("A blow at one enemy"));
	if (!TestTrue(TEXT("set-up: the skills are granted"), Skill && PlainSkill && Blow && PlainBlow)
		|| !TestEqual(TEXT("set-up: the row gives its lines"), WearVoidRow(User,
			TEXT("Positive_While_Long_Dark_lasts_each_hit_on_an_enemy_with")), 2))
	{
		return false;
	}

	TestTrue(TEXT("both take the buff"), User.Use(Skill) && Plain.Use(PlainSkill));
	TestTrue(TEXT("one 2 m away is struck"), User.UseAimedAt(Blow, StandMetres(2.0f, 0.0f)) && Near.Lost() > 0.0f);
	TestEqual(TEXT("and thrown 3 m away"), Near.From(FVector::ZeroVector), 5.0f * LastVoidMetre, 5.0f);
	StandWalk(Near, StandMetres(4.9f, 0.0f));
	TestTrue(TEXT("it is struck again"), User.UseAimedAt(Blow, StandMetres(5.0f, 0.0f)));
	TestEqual(TEXT("and goes half as far"), Near.From(FVector::ZeroVector), 6.4f * LastVoidMetre, 5.0f);
	TestTrue(TEXT("one 7 m away is struck"), User.UseAimedAt(Blow, StandMetres(-7.0f, 0.0f)) && Far.Lost() > 0.0f);
	TestEqual(TEXT("control: and stays"), Far.From(FVector::ZeroVector), 7.0f * LastVoidMetre, 1.0f);
	TestTrue(TEXT("control: one is struck without the row"),
			 Plain.UseAimedAt(PlainBlow, StandWithoutTheRow + StandMetres(2.0f, 0.0f)) && PlainNear.Lost() > 0.0f);
	TestEqual(TEXT("control: and stays"), PlainNear.From(StandWithoutTheRow), 2.0f * LastVoidMetre, 1.0f);

	CataclysmTestWorld::RunClock(World, 8.3f);
	TestFalse(TEXT("set-up: the buff has ended"), Skill->IsActive());
	StandWalk(After, StandMetres(0.0f, 2.0f));
	TestTrue(TEXT("control: one is struck after it"), User.UseAimedAt(Blow, StandMetres(0.0f, 2.0f)) && After.Lost() > 0.0f);
	TestEqual(TEXT("control: and stays"), After.From(FVector::ZeroVector), 2.0f * LastVoidMetre, 1.0f);
	return true;
}

// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmVoidLanceFromTheAxisTest,
	"Cataclysm.VoidStandingEnchantment.WhileAnAxisStandsLanceOfNothingAlsoGoesOutFromItForHalfItsDamage",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * "While your Axis stands, each Lance of Nothing also goes out from it, in the direction you aim, for 50% of its damage".
 * An Axis stands 10 m to the north. A lance thrown east strikes the one 5 m ahead of its user, and the one 5 m east of the
 * Axis for half as much. THE CONTROLS: without the row that one loses nothing, and nor does it once the Axis is gone.
 */
bool FCataclysmVoidLanceFromTheAxisTest::RunTest(const FString&)
{
	using namespace CataclysmVoidStandingEnchantmentTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	struct FCase
	{
		FVector At;
		TUniquePtr<FLastVoidFighter> Who;
		TUniquePtr<FLastVoidCreature> Ahead;
		TUniquePtr<FLastVoidCreature> ByTheAxis;
		UCataclysmProjectileSkill* Lance = nullptr;
	};
	FCase Cases[2];
	for (int32 Index = 0; Index < 2; ++Index)
	{
		FCase& Each = Cases[Index];
		Each.At = StandWithoutTheRow * static_cast<float>(Index);
		Each.Who = MakeUnique<FLastVoidFighter>(World, Each.At);
		Each.Ahead = MakeUnique<FLastVoidCreature>(World, Each.At + StandMetres(5.0f, 0.0f));
		Each.ByTheAxis = MakeUnique<FLastVoidCreature>(World, Each.At + StandMetres(5.0f, 10.0f));
		Each.Lance = Each.Who->GrantRow<UCataclysmProjectileSkill>(TEXT("Void_Spear_Heavy"));
		UCataclysmProjectileSkill* Axis = Each.Who->GrantRow<UCataclysmProjectileSkill>(TEXT("Void_Spear_Ultimate"));
		if (!TestTrue(TEXT("set-up: both skills are granted"), Each.Lance && Axis)
			|| (Index == 0 && !TestEqual(TEXT("set-up: the row gives its line"), WearVoidRow(*Each.Who,
				TEXT("Positive_While_your_Axis_stands_each_Lance_of_Nothing_al")), 1))
			|| !TestTrue(TEXT("set-up: the Axis is thrown"), Each.Who->UseAimedAt(Axis, Each.At + StandMetres(0.0f, 10.0f)))
			|| !TestNotNull(TEXT("set-up: and stands"), LastVoidOnlyZoneOf(World, Each.Who->Actor)))
		{
			return false;
		}
	}
	const auto Throw = [&](const FCase& Each, float& OutAhead, float& OutByTheAxis)
	{
		const float Ahead = Each.Ahead->Lost();
		const float ByTheAxis = Each.ByTheAxis->Lost();
		const bool bUsed = Each.Who->UseAimedAt(Each.Lance, Each.At + StandMetres(14.0f, 0.0f));
		LastVoidFlyEveryShot(World);
		OutAhead = Each.Ahead->Lost() - Ahead;
		OutByTheAxis = Each.ByTheAxis->Lost() - ByTheAxis;
		return bUsed;
	};

	float Ahead = 0.0f;
	float ByTheAxis = 0.0f;
	TestTrue(TEXT("the lance is thrown"), Throw(Cases[0], Ahead, ByTheAxis));
	TestTrue(TEXT("it strikes the one ahead of its user"), Ahead > 0.0f);
	TestEqual(TEXT("and from the Axis the one there for half"), ByTheAxis, Ahead * 0.5f, Ahead * 0.01f);
	TestTrue(TEXT("control: it is thrown without the row"), Throw(Cases[1], Ahead, ByTheAxis));
	TestTrue(TEXT("control: and strikes the one ahead"), Ahead > 0.0f);
	TestEqual(TEXT("control: and nobody by the Axis"), ByTheAxis, 0.0f, 0.01f);

	CataclysmTestWorld::RunClock(World, 6.3f);
	TestNull(TEXT("set-up: the Axis is gone"), LastVoidOnlyZoneOf(World, Cases[0].Who->Actor));
	TestTrue(TEXT("control: the lance is thrown again"), Throw(Cases[0], Ahead, ByTheAxis));
	TestTrue(TEXT("control: and strikes the one ahead"), Ahead > 0.0f);
	TestEqual(TEXT("control: and nobody where the Axis stood"), ByTheAxis, 0.0f, 0.01f);
	return true;
}

// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmVoidAxisPulledBackTest,
	"Cataclysm.VoidStandingEnchantment.PressedAgainAxisComesBackDraggingEveryEnemyWithinEightMetresAndABossIsOnlyStruck",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * "Use Axis again while the spear stands to pull it back to your hand: every enemy within 8 meters of it is dragged along to
 * you and struck for 150% weapon damage, and the pull ends. A Boss is struck, not dragged". On a player character. The
 * second press brings a creature 5 m from the spear to the player's feet for half of what the throw took, takes the ground
 * away and costs nothing. A boss loses half as well and stays. THE CONTROLS: one 9 m from the spear is neither struck nor
 * moved, and without the row the second press does nothing.
 */
bool FCataclysmVoidAxisPulledBackTest::RunTest(const FString&)
{
	using namespace CataclysmVoidStandingEnchantmentTest;
	for (const bool bWithTheRow : {true, false})
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!TestNotNull(TEXT("a world"), World))
		{
			return false;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

		const FVector Spear = StandMetres(10.0f, 0.0f);
		FStandPlayer Who(World);
		FLastVoidCreature Near(World, Spear + StandMetres(0.0f, 5.0f));
		FLastVoidCreature Boss(World, Spear - StandMetres(0.0f, 5.0f), ACataclysmEnemyCharacter::FirstBossRarityStep);
		FLastVoidCreature TooFar(World, Spear + StandMetres(9.0f, 0.0f));
		if (!TestTrue(TEXT("set-up: a player whose skills find its cursor"), Who.IsReady()))
		{
			return false;
		}
		UCataclysmProjectileSkill* Skill = Who.GrantRow<UCataclysmProjectileSkill>(TEXT("Void_Spear_Ultimate"));
		if (!TestNotNull(TEXT("set-up: the skill is granted"), Skill)
			|| (bWithTheRow && !TestEqual(TEXT("set-up: the row gives its lines"), WearVoidRowOn(*Who.System,
				TEXT("Positive_Use_Axis_again_while_the_spear_stands_to_pull_it")), 2)))
		{
			return false;
		}
		Who.Fill(/*Attack=*/100.0f);
		TestTrue(TEXT("it is thrown"), Who.UseAt(Skill, Spear));
		const float Thrown = Near.Lost();
		const float ThrownAtBoss = Boss.Lost();
		TestTrue(TEXT("set-up: both near the spear are struck"), Thrown > 0.0f && ThrownAtBoss > 0.0f);
		TestNotNull(TEXT("set-up: its ground stands"), LastVoidOnlyZoneOf(World, Who.Player));
		TestEqual(TEXT("its use stays open while a second press can come"), Skill->IsActive(), bWithTheRow);

		const float Mana = Who.System->GetNumericAttribute(UCataclysmVitalAttributeSet::GetManaAttribute());
		Who.PressAgain(Skill);
		TestEqual(TEXT("control: the one 9 m from the spear is not struck"), TooFar.Lost(), 0.0f, 0.01f);
		TestEqual(TEXT("control: nor moved"), TooFar.From(Spear), 9.0f * LastVoidMetre, 1.0f);
		TestEqual(TEXT("the second press costs nothing"),
				  Who.System->GetNumericAttribute(UCataclysmVitalAttributeSet::GetManaAttribute()), Mana, 0.01f);
		TestEqual(TEXT("the boss stays"), Boss.From(Spear), 5.0f * LastVoidMetre, 1.0f);
		if (!bWithTheRow)
		{
			TestNotNull(TEXT("control: without the row its ground still stands"), LastVoidOnlyZoneOf(World, Who.Player));
			TestEqual(TEXT("control: and nobody is struck again"), Near.Lost(), Thrown, 0.01f);
			TestEqual(TEXT("control: nor moved"), Near.From(Spear), 5.0f * LastVoidMetre, 1.0f);
			continue;
		}
		TestTrue(FString::Printf(TEXT("the one 5 m from the spear is brought to the player (%.0f cm away)"),
								 Near.From(FVector::ZeroVector)),
				 Near.From(FVector::ZeroVector) < LastVoidHeapedCm);
		TestEqual(TEXT("and takes 150%, half of the throw's 300%"), Near.Lost() - Thrown, Thrown * 0.5f, Thrown * 0.01f);
		TestEqual(TEXT("and so does the boss"), Boss.Lost() - ThrownAtBoss, ThrownAtBoss * 0.5f, ThrownAtBoss * 0.01f);
		TestNull(TEXT("the pull is over"), LastVoidOnlyZoneOf(World, Who.Player));
		TestFalse(TEXT("and so is the use"), Skill->IsActive());
	}
	return true;
}

// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmVoidAxisUseEndsTest,
	"Cataclysm.VoidStandingEnchantment.AnAxisThatIsNotPulledBackEndsItsUseWithItsGround",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The use an Axis keeps open for the second press ends when its ground does, after 6 seconds, having dragged nobody. Meanwhile
 * another skill can be used: Lance of Nothing is thrown while the spear stands.
 */
bool FCataclysmVoidAxisUseEndsTest::RunTest(const FString&)
{
	using namespace CataclysmVoidStandingEnchantmentTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	const FVector Spear = StandMetres(10.0f, 0.0f);
	FStandPlayer Who(World);
	FLastVoidCreature Near(World, Spear + StandMetres(0.0f, 5.0f));
	if (!TestTrue(TEXT("set-up: a player whose skills find its cursor"), Who.IsReady()))
	{
		return false;
	}
	UCataclysmProjectileSkill* Skill = Who.GrantRow<UCataclysmProjectileSkill>(TEXT("Void_Spear_Ultimate"));
	UCataclysmProjectileSkill* Lance = Who.GrantRow<UCataclysmProjectileSkill>(TEXT("Void_Spear_Heavy"));
	if (!TestTrue(TEXT("set-up: both skills are granted"), Skill && Lance)
		|| !TestEqual(TEXT("set-up: the row gives its lines"), WearVoidRowOn(*Who.System,
			TEXT("Positive_Use_Axis_again_while_the_spear_stands_to_pull_it")), 2))
	{
		return false;
	}
	Who.Fill(/*Attack=*/100.0f);
	TestTrue(TEXT("it is thrown"), Who.UseAt(Skill, Spear));
	CataclysmTestWorld::RunClock(World, 5.5f);
	TestTrue(TEXT("5.5 seconds on its use is open"), Skill->IsActive());
	TestTrue(TEXT("and another skill is used"), Who.UseAt(Lance, StandMetres(-14.0f, 0.0f)));
	TestTrue(TEXT("which leaves it open"), Skill->IsActive());
	CataclysmTestWorld::RunClock(World, 0.8f);
	TestFalse(TEXT("6.3 seconds on it is over"), Skill->IsActive());
	TestNull(TEXT("and its ground is gone"), LastVoidOnlyZoneOf(World, Who.Player));
	TestEqual(TEXT("and nobody was brought to the player"), Near.From(Spear), 5.0f * LastVoidMetre, 1.0f);
	return true;
}

// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmVoidAnchorFliesOnTest,
	"Cataclysm.VoidStandingEnchantment.WhenTheHeldEnemyDiesAnchorHoldsTheNearestWithinEightMetresThreeTimesMore",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * "When the enemy Anchor holds dies, the spear flies on to the nearest enemy within 8 meters and holds it for 2 seconds, up to
 * 3 more times". Five creatures stand 7 m apart in a row. Each time the held one dies the next is held and loses nothing; the
 * fifth is not. The fourth is held for 1.8 seconds and not for 2.2. THE CONTROLS: without the row the second is not held, and
 * nor is it when the first dies after its two seconds.
 */
bool FCataclysmVoidAnchorFliesOnTest::RunTest(const FString&)
{
	using namespace CataclysmVoidStandingEnchantmentTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	const TCHAR* const Row = TEXT("Positive_When_the_enemy_Anchor_holds_dies_the_spear_flie");
	const FVector AfterAt = StandWithoutTheRow * -1.0f;
	FLastVoidFighter User(World, FVector::ZeroVector);
	FLastVoidFighter Plain(World, StandWithoutTheRow);
	FLastVoidFighter After(World, AfterAt);
	TArray<TUniquePtr<FLastVoidCreature>> InARow;
	for (int32 Index = 0; Index < 5; ++Index)
	{
		InARow.Add(MakeUnique<FLastVoidCreature>(World, StandMetres(8.0f, 7.0f * Index)));
	}
	FLastVoidCreature PlainFirst(World, StandWithoutTheRow + StandMetres(8.0f, 0.0f));
	FLastVoidCreature PlainNext(World, StandWithoutTheRow + StandMetres(8.0f, 7.0f));
	FLastVoidCreature AfterFirst(World, AfterAt + StandMetres(8.0f, 0.0f));
	FLastVoidCreature AfterNext(World, AfterAt + StandMetres(8.0f, 7.0f));
	for (const FLastVoidFighter* Who : {&User, &Plain, &After})
	{
		UCataclysmProjectileSkill* Skill = Who->GrantRow<UCataclysmProjectileSkill>(TEXT("Void_Spear_Special"));
		if (!TestNotNull(TEXT("set-up: Anchor is granted"), Skill)
			|| (Who != &Plain && !TestEqual(TEXT("set-up: the row gives its lines"), WearVoidRow(*Who, Row), 2))
			|| !TestTrue(TEXT("it is thrown"), Who->UseAimedAt(Skill, Who->Actor->GetActorLocation() + StandMetres(10.0f, 0.0f))))
		{
			return false;
		}
	}
	LastVoidFlyEveryShot(World);
	TestTrue(TEXT("set-up: each holds its first"), StandIsHeld(*InARow[0]) && StandIsHeld(PlainFirst) && StandIsHeld(AfterFirst));
	CataclysmTestWorld::RunClock(World, 0.3f);
	TestFalse(TEXT("while it lives the next is not held"), StandIsHeld(*InARow[1]));

	StandKill(PlainFirst, Plain);
	for (int32 Index = 0; Index < 3; ++Index)
	{
		StandKill(*InARow[Index], User);
		CataclysmTestWorld::RunClock(World, 0.1f);
		TestTrue(FString::Printf(TEXT("death %d: the next is held"), Index + 1), StandIsHeld(*InARow[Index + 1]));
		TestEqual(FString::Printf(TEXT("death %d: and not struck"), Index + 1), InARow[Index + 1]->Lost(), 0.0f, 0.01f);
	}
	TestFalse(TEXT("control: without the row the next is not held"), StandIsHeld(PlainNext));
	CataclysmTestWorld::RunClock(World, 1.7f);
	TestTrue(TEXT("the fourth is held for 1.8 seconds"), StandIsHeld(*InARow[3]));
	StandKill(AfterFirst, After);
	StandKill(*InARow[3], User);
	CataclysmTestWorld::RunClock(World, 0.3f);
	TestFalse(TEXT("and the spear flies on no fourth time"), StandIsHeld(*InARow[4]));
	TestFalse(TEXT("control: one that dies when its hold is over sends it nowhere"), StandIsHeld(AfterNext));
	return true;
}

// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmVoidAnchorThrowKillsTest,
	"Cataclysm.VoidStandingEnchantment.AnchorFliesOnFromAnEnemyThatItsThrowKillsAndHoldsTheNextForTwoSeconds",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * An enemy that the throw itself kills sends Anchor on as well. The next one, 7 m away, is held 1.8 seconds later and free
 * after 2.3. THE CONTROL: without the row it is never held.
 */
bool FCataclysmVoidAnchorThrowKillsTest::RunTest(const FString&)
{
	using namespace CataclysmVoidStandingEnchantmentTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	FLastVoidFighter User(World, FVector::ZeroVector);
	FLastVoidFighter Plain(World, StandWithoutTheRow);
	FLastVoidCreature First(World, StandMetres(8.0f, 0.0f));
	FLastVoidCreature Next(World, StandMetres(8.0f, 7.0f));
	FLastVoidCreature PlainFirst(World, StandWithoutTheRow + StandMetres(8.0f, 0.0f));
	FLastVoidCreature PlainNext(World, StandWithoutTheRow + StandMetres(8.0f, 7.0f));
	UCataclysmProjectileSkill* Skill = User.GrantRow<UCataclysmProjectileSkill>(TEXT("Void_Spear_Special"));
	UCataclysmProjectileSkill* PlainSkill = Plain.GrantRow<UCataclysmProjectileSkill>(TEXT("Void_Spear_Special"));
	if (!TestTrue(TEXT("set-up: Anchor is granted twice"), Skill && PlainSkill)
		|| !TestEqual(TEXT("set-up: the row gives its lines"), WearVoidRow(User,
			TEXT("Positive_When_the_enemy_Anchor_holds_dies_the_spear_flie")), 2))
	{
		return false;
	}
	First.Set(UCataclysmVitalAttributeSet::GetHealthAttribute(), 1.0f);
	PlainFirst.Set(UCataclysmVitalAttributeSet::GetHealthAttribute(), 1.0f);

	TestTrue(TEXT("both throw"), User.UseAimedAt(Skill, StandMetres(10.0f, 0.0f))
		&& Plain.UseAimedAt(PlainSkill, StandWithoutTheRow + StandMetres(10.0f, 0.0f)));
	LastVoidFlyEveryShot(World);
	TestTrue(TEXT("set-up: the throws kill"), First.IsDead() && PlainFirst.IsDead());
	CataclysmTestWorld::RunClock(World, 0.1f);
	TestTrue(TEXT("the next is held"), StandIsHeld(Next));
	TestFalse(TEXT("control: without the row it is not"), StandIsHeld(PlainNext));
	CataclysmTestWorld::RunClock(World, 1.7f);
	TestTrue(TEXT("1.8 seconds on it still is"), StandIsHeld(Next));
	CataclysmTestWorld::RunClock(World, 0.5f);
	TestFalse(TEXT("2.3 seconds on it is free"), StandIsHeld(Next));
	return true;
}

// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmVoidBeckonThrowsTest,
	"Cataclysm.VoidStandingEnchantment.BeckonThrowsAnEnemyWithinTwoMetresTowardTheAimAndWhomItLandsOnTakesHalf",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * "Used on an enemy within 2 meters of you, Beckon throws it 5 meters toward your aim instead. Each enemy it lands on takes 50%
 * of the hit and is knocked back as well". One 1.5 m ahead ends 6.5 m away. For a second fighter another stands 4 m ahead in
 * its way: it takes half of the hit and is knocked back. THE CONTROLS: one 4 m ahead is dragged 3 m closer as ever, and
 * without the row nobody 1.5 m ahead is thrown.
 */
bool FCataclysmVoidBeckonThrowsTest::RunTest(const FString&)
{
	using namespace CataclysmVoidStandingEnchantmentTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	const TCHAR* const Row = TEXT("Positive_Used_on_an_enemy_within_2_meters_of_you_Beckon");
	const FVector IntoAt = StandMetres(0.0f, 40.0f);
	const FVector FarAt = StandMetres(0.0f, -40.0f);
	FLastVoidFighter User(World, FVector::ZeroVector);
	FLastVoidFighter Into(World, IntoAt);
	FLastVoidFighter Far(World, FarAt);
	FLastVoidFighter Plain(World, StandWithoutTheRow);
	FLastVoidCreature Alone(World, StandMetres(1.5f, 0.0f));
	FLastVoidCreature Thrown(World, IntoAt + StandMetres(1.5f, 0.0f));
	FLastVoidCreature InTheWay(World, IntoAt + StandMetres(4.0f, 0.0f));
	FLastVoidCreature Dragged(World, FarAt + StandMetres(4.0f, 0.0f));
	FLastVoidCreature PlainNear(World, StandWithoutTheRow + StandMetres(1.5f, 0.0f));
	for (const FLastVoidFighter* Who : {&User, &Into, &Far, &Plain})
	{
		UCataclysmStrikeSkill* Skill = Who->GrantRow<UCataclysmStrikeSkill>(TEXT("Void_Fist_Heavy"));
		if (!TestNotNull(TEXT("set-up: Beckon is granted"), Skill)
			|| (Who != &Plain && !TestEqual(TEXT("set-up: the row gives its lines"), WearVoidRow(*Who, Row), 4))
			|| !TestTrue(TEXT("it is used"), Who->UseAimedAt(Skill, Who->Actor->GetActorLocation() + StandMetres(5.0f, 0.0f))))
		{
			return false;
		}
	}

	TestTrue(TEXT("one 1.5 m ahead is struck"), Alone.Lost() > 0.0f);
	TestEqual(TEXT("and thrown 5 m toward the aim"), Alone.From(StandMetres(6.5f, 0.0f)), 0.0f, 10.0f);
	TestTrue(FString::Printf(TEXT("one with another in its way is thrown too (%.0f cm away)"), Thrown.From(IntoAt)),
			 Thrown.From(IntoAt) > 2.5f * LastVoidMetre);
	TestEqual(TEXT("the one it lands on takes half of the hit"), InTheWay.Lost(), Thrown.Lost() * 0.5f, Thrown.Lost() * 0.01f);
	TestTrue(FString::Printf(TEXT("and is knocked back (%.0f cm away)"), InTheWay.From(IntoAt)),
			 InTheWay.From(IntoAt) > 5.0f * LastVoidMetre);
	TestTrue(TEXT("control: one 4 m ahead is struck"), Dragged.Lost() > 0.0f);
	TestEqual(TEXT("control: and dragged 3 m closer"), Dragged.From(FarAt), 1.0f * LastVoidMetre, 10.0f);
	TestTrue(TEXT("control: without the row one 1.5 m ahead is struck"), PlainNear.Lost() > 0.0f);
	TestTrue(TEXT("control: and not thrown"), PlainNear.From(StandWithoutTheRow) <= 1.6f * LastVoidMetre);
	return true;
}

// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmVoidTearTest,
	"Cataclysm.VoidStandingEnchantment.StepBetweenLeavesATearThatSilencesAndSplintersEachThatCrossesItOnceForThreeSeconds",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * "Step Between leaves a tear for 3 seconds between the place you left and the place you reached. Each enemy that crosses it
 * is silenced for 1.5 seconds and splintered, once". A blink of 10 m east. One halfway, out of reach of both ends, is
 * silenced and splintered at once. One that steps onto the line a second later is too, and two seconds after that, still
 * standing in it, is silenced no more. THE CONTROLS: one 3 m beside the line is not, nor one that steps onto it after 3.3
 * seconds, nor one halfway without the row.
 */
bool FCataclysmVoidTearTest::RunTest(const FString&)
{
	using namespace CataclysmVoidStandingEnchantmentTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	const auto Silenced = [](const FLastVoidCreature& Who) { return UCataclysmSilence::IsSilenced(Who.Actor); };
	FLastVoidFighter User(World, FVector::ZeroVector);
	FLastVoidFighter Plain(World, StandWithoutTheRow);
	FLastVoidCreature Halfway(World, StandMetres(5.0f, 0.0f));
	FLastVoidCreature Crosses(World, StandMetres(5.0f, 6.0f));
	FLastVoidCreature Beside(World, StandMetres(5.0f, -3.0f));
	FLastVoidCreature Late(World, StandMetres(4.0f, -8.0f));
	FLastVoidCreature PlainHalfway(World, StandWithoutTheRow + StandMetres(5.0f, 0.0f));
	UCataclysmMovementSkill* Skill = User.GrantRow<UCataclysmMovementSkill>(TEXT("Void_Wand_Movement"));
	UCataclysmMovementSkill* PlainSkill = Plain.GrantRow<UCataclysmMovementSkill>(TEXT("Void_Wand_Movement"));
	if (!TestTrue(TEXT("set-up: the skill is granted twice"), Skill && PlainSkill)
		|| !TestEqual(TEXT("set-up: the row gives its line"), WearVoidRow(User,
			TEXT("Positive_Step_Between_leaves_a_tear_for_3_seconds_between")), 1))
	{
		return false;
	}

	TestTrue(TEXT("both blink"), User.UseAimedAt(Skill, StandMetres(10.0f, 0.0f))
		&& Plain.UseAimedAt(PlainSkill, StandWithoutTheRow + StandMetres(10.0f, 0.0f)));
	TestTrue(TEXT("one halfway is silenced and splintered"), Silenced(Halfway) && Halfway.Carries(LastVoidSplinter));
	TestEqual(TEXT("and not struck"), Halfway.Lost(), 0.0f, 0.01f);
	TestFalse(TEXT("control: one 3 m beside the line is not"), Silenced(Beside) || Beside.Carries(LastVoidSplinter));
	TestFalse(TEXT("control: nor one halfway without the row"), Silenced(PlainHalfway) || PlainHalfway.Carries(LastVoidSplinter));

	CataclysmTestWorld::RunClock(World, 1.0f);
	TestFalse(TEXT("one that has not come is not silenced"), Silenced(Crosses));
	StandWalk(Crosses, StandMetres(5.0f, 0.6f));
	CataclysmTestWorld::RunClock(World, 0.1f);
	TestTrue(TEXT("and is once it steps onto the line"), Silenced(Crosses) && Crosses.Carries(LastVoidSplinter));
	CataclysmTestWorld::RunClock(World, 1.7f);
	TestFalse(TEXT("standing in it, it is not silenced a second time"), Silenced(Crosses));
	CataclysmTestWorld::RunClock(World, 0.5f);
	StandWalk(Late, StandMetres(3.5f, 0.0f));
	CataclysmTestWorld::RunClock(World, 0.2f);
	TestFalse(TEXT("control: 3.3 seconds on the tear is gone"), Silenced(Late) || Late.Carries(LastVoidSplinter));
	return true;
}

// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmVoidWellFollowsTheAimTest,
	"Cataclysm.VoidStandingEnchantment.GravityWellFollowsTheAimAtThreeMetresASecondAsFarAsTheSkillReaches",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * "Gravity Well follows your aim at 3 meters a second". On a player character. With the cursor 9 m beside the well it moves 3
 * m in a second and stands under the cursor after three. With the cursor 40 m away it stops 14 m from the player, the
 * skill's range. THE CONTROLS: with the cursor on nothing it stays, and without the row it stays.
 */
bool FCataclysmVoidWellFollowsTheAimTest::RunTest(const FString&)
{
	using namespace CataclysmVoidStandingEnchantmentTest;
	for (const bool bWithTheRow : {true, false})
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!TestNotNull(TEXT("a world"), World))
		{
			return false;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

		const FVector Opened = StandMetres(8.0f, 0.0f);
		FStandPlayer Who(World);
		if (!TestTrue(TEXT("set-up: a player whose skills find its cursor"), Who.IsReady()))
		{
			return false;
		}
		UCataclysmProjectileSkill* Skill = Who.GrantRow<UCataclysmProjectileSkill>(TEXT("Void_Staff_Support"));
		if (!TestNotNull(TEXT("set-up: the skill is granted"), Skill)
			|| (bWithTheRow && !TestEqual(TEXT("set-up: the row gives its line"), WearVoidRowOn(*Who.System,
				TEXT("Positive_Gravity_Well_follows_your_aim_at_3_meters_a_seco")), 1)))
		{
			return false;
		}
		Who.Fill(/*Attack=*/100.0f);
		TestTrue(TEXT("it is opened"), Who.UseAt(Skill, Opened));
		ACataclysmGroundZone* Well = LastVoidOnlyZoneOf(World, Who.Player);
		if (!TestNotNull(TEXT("set-up: its ground lies"), Well))
		{
			return false;
		}
		const auto WellFrom = [Well](const FVector& Point)
		{
			return static_cast<float>(FVector::Dist2D(Well->GetActorLocation(), Point));
		};
		TestEqual(TEXT("at the aim"), WellFrom(Opened), 0.0f, 1.0f);
		Who.Controller->PointCursorForTest(nullptr, StandMetres(8.0f, 9.0f));
		Well->FollowStep(1.0f);
		if (!bWithTheRow)
		{
			TestEqual(TEXT("control: without the row it stays"), WellFrom(Opened), 0.0f, 1.0f);
			continue;
		}
		TestEqual(TEXT("a second later it is 3 m nearer to the cursor"), WellFrom(StandMetres(8.0f, 3.0f)), 0.0f, 1.0f);
		Well->FollowStep(1.0f);
		Well->FollowStep(1.0f);
		Well->FollowStep(1.0f);
		TestEqual(TEXT("and then stands under it"), WellFrom(StandMetres(8.0f, 9.0f)), 0.0f, 1.0f);
		Who.Controller->PointCursorForTest(nullptr, StandMetres(40.0f, 0.0f));
		for (int32 Index = 0; Index < 6; ++Index)
		{
			Well->FollowStep(1.0f);
		}
		TestEqual(TEXT("it goes no farther than the skill reaches"), WellFrom(StandMetres(14.0f, 0.0f)), 0.0f, 1.0f);
		Who.Controller->ForgetCursorForTest();
		Well->FollowStep(1.0f);
		TestEqual(TEXT("control: with the cursor on nothing it stays"), WellFrom(StandMetres(14.0f, 0.0f)), 0.0f, 1.0f);
	}
	return true;
}

// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmVoidWellClosesTest,
	"Cataclysm.VoidStandingEnchantment.WhenGravityWellEndsItClosesOnWhoeverStandsWithinTwoMetresOfItsCentre",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * "When Gravity Well ends, it closes: every enemy within 2 meters of its center takes 150% weapon damage". One 1.2 m from the
 * center and one 4 m from it lose the same while the well stands. As it ends the first loses 150% of a hit more. OPENED TWICE
 * AT ONE PLACE it is one well, which closes once. THE CONTROL: without the row both lose the same to the end.
 */
bool FCataclysmVoidWellClosesTest::RunTest(const FString&)
{
	using namespace CataclysmVoidStandingEnchantmentTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	const FVector Center = StandMetres(8.0f, 0.0f);
	FLastVoidFighter User(World, FVector::ZeroVector);
	FLastVoidFighter Plain(World, StandWithoutTheRow);
	FLastVoidCreature Near(World, Center + StandMetres(0.0f, 1.2f));
	FLastVoidCreature Rim(World, Center + StandMetres(0.0f, 4.0f));
	FLastVoidCreature Measured(World, StandMetres(-30.0f, 0.0f));
	FLastVoidCreature PlainNear(World, StandWithoutTheRow + Center + StandMetres(0.0f, 1.2f));
	FLastVoidCreature PlainRim(World, StandWithoutTheRow + Center + StandMetres(0.0f, 4.0f));
	UCataclysmProjectileSkill* Skill = User.GrantRow<UCataclysmProjectileSkill>(TEXT("Void_Staff_Support"));
	UCataclysmProjectileSkill* PlainSkill = Plain.GrantRow<UCataclysmProjectileSkill>(TEXT("Void_Staff_Support"));
	if (!TestTrue(TEXT("set-up: the skill is granted twice"), Skill && PlainSkill)
		|| !TestEqual(TEXT("set-up: the row gives its lines"), WearVoidRow(User,
			TEXT("Positive_When_Gravity_Well_ends_it_closes_every_enemy_w")), 2))
	{
		return false;
	}
	UCataclysmSkillEffects::ApplyHit(User.Actor, Measured.Actor, /*DamagePercent=*/150.0f, Skill->SkillTags,
									 FCataclysmHitDelivery::Area());
	const float Closing = Measured.Lost();
	TestTrue(TEXT("set-up: a hit for 150% takes something"), Closing > 0.0f);

	TestTrue(TEXT("both open it"), User.UseAimedAt(Skill, Center) && Plain.UseAimedAt(PlainSkill, StandWithoutTheRow + Center));
	CataclysmTestWorld::RunClock(World, 1.5f);
	TestTrue(TEXT("one opens it again at the same place"), User.UseAimedAt(Skill, Center));
	TestNotNull(TEXT("set-up: which is still one well"), LastVoidOnlyZoneOf(World, User.Actor));
	TestEqual(TEXT("and closes nothing"), Near.Lost(), Rim.Lost(), 0.5f);
	CataclysmTestWorld::RunClock(World, 5.7f);
	TestNotNull(TEXT("set-up: 5.7 seconds later it stands"), LastVoidOnlyZoneOf(World, User.Actor));
	TestEqual(TEXT("and both have lost the same"), Near.Lost(), Rim.Lost(), 0.5f);
	CataclysmTestWorld::RunClock(World, 0.6f);
	TestNull(TEXT("set-up: then it is gone"), LastVoidOnlyZoneOf(World, User.Actor));
	TestEqual(TEXT("and the one near its center has lost 150% of a hit more"), Near.Lost() - Rim.Lost(), Closing,
			  Closing * 0.01f + 0.5f);
	TestNull(TEXT("set-up: the other well is gone too"), LastVoidOnlyZoneOf(World, Plain.Actor));
	TestEqual(TEXT("control: without the row both have lost the same"), PlainNear.Lost(), PlainRim.Lost(), 0.5f);
	return true;
}

// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmVoidCrushInTheWellTest,
	"Cataclysm.VoidStandingEnchantment.ACrushThatLandsInGravityWellStrikesAndKnocksDownEveryEnemyInTheWell",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * "A Crush that lands in your Gravity Well strikes every enemy in the well". The well stands 8 m ahead, 5 m wide each way.
 * Crush lands 3 m north of its center: one 4 m south of the center, 7 m from the blow, is struck and knocked down. THE
 * CONTROLS: one 7 m south of the center is not, and nor is anybody in the well when Crush lands outside it or without the row.
 */
bool FCataclysmVoidCrushInTheWellTest::RunTest(const FString&)
{
	using namespace CataclysmVoidStandingEnchantmentTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	const FVector Center = StandMetres(8.0f, 0.0f);
	const FVector OutsideAt = StandWithoutTheRow * -1.0f;
	const auto Crushes = [&](const FVector& UserAt, bool bWithTheRow, float NorthOfTheCenter, const TCHAR* What,
							 bool bStrikesTheWell)
	{
		FLastVoidFighter Who(World, UserAt);
		FLastVoidCreature InTheWell(World, UserAt + Center - StandMetres(0.0f, 4.0f));
		FLastVoidCreature BesideIt(World, UserAt + Center - StandMetres(0.0f, 7.0f));
		UCataclysmProjectileSkill* Well = Who.GrantRow<UCataclysmProjectileSkill>(TEXT("Void_Staff_Support"));
		UCataclysmProjectileSkill* Crush = Who.GrantRow<UCataclysmProjectileSkill>(TEXT("Void_Staff_Heavy"));
		if (!TestTrue(TEXT("set-up: both skills are granted"), Well && Crush)
			|| (bWithTheRow && !TestEqual(TEXT("set-up: the row gives its line"), WearVoidRow(Who,
				TEXT("Positive_A_Crush_that_lands_in_your_Gravity_Well_strikes")), 1))
			|| !TestTrue(TEXT("set-up: the well is opened"), Who.UseAimedAt(Well, UserAt + Center))
			|| !TestNotNull(TEXT("set-up: and stands"), LastVoidOnlyZoneOf(World, Who.Actor)))
		{
			return;
		}
		const float Before = InTheWell.Lost();
		TestTrue(FString::Printf(TEXT("%s: Crush is used"), What),
				 Who.UseAimedAt(Crush, UserAt + Center + StandMetres(0.0f, NorthOfTheCenter)));
		TestEqual(FString::Printf(TEXT("%s: whether the one in the well is struck"), What), InTheWell.Lost() > Before,
				  bStrikesTheWell);
		TestEqual(FString::Printf(TEXT("%s: and knocked down"), What), UCataclysmSkillEffects::IsKnockedDown(InTheWell.Actor),
				  bStrikesTheWell);
		TestEqual(FString::Printf(TEXT("%s: the one beside the well is not struck"), What), BesideIt.Lost(), 0.0f, 0.01f);
	};
	Crushes(FVector::ZeroVector, true, 3.0f, TEXT("into the well"), true);
	Crushes(OutsideAt, true, 6.0f, TEXT("control, beside the well"), false);
	Crushes(StandWithoutTheRow, false, 3.0f, TEXT("control, without the row"), false);
	return true;
}

// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmVoidArmsGrowTest,
	"Cataclysm.VoidStandingEnchantment.WhereEnemiesDieInGraspingDarkMoreArmsGrowInUpToFourPlacesUntilItEnds",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * "Where an enemy dies in Grasping Dark, more arms grow: they cripple and splinter every enemy within 3 meters of that place
 * until Grasping Dark ends, in up to 4 places". One dies 4.5 m away, and one 6.5 m away, out of the skill's own 5 m, is slowed
 * and splintered by the next pulse. It dies among the grown arms and more grow there. After six deaths there are four places,
 * and none when the 8 seconds are over. THE CONTROLS: one 9 m from its user and 4.5 m from the first place is not slowed,
 * a death outside grows nothing, and without the row the one 6.5 m away is not slowed.
 */
bool FCataclysmVoidArmsGrowTest::RunTest(const FString&)
{
	using namespace CataclysmVoidStandingEnchantmentTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	FLastVoidFighter User(World, FVector::ZeroVector);
	FLastVoidFighter Plain(World, StandWithoutTheRow);
	FLastVoidCreature Dies(World, StandMetres(4.5f, 0.0f));
	FLastVoidCreature Beyond(World, StandMetres(6.5f, 0.0f));
	FLastVoidCreature TooFar(World, StandMetres(9.0f, 0.0f));
	FLastVoidCreature Outside(World, StandMetres(0.0f, 12.0f));
	FLastVoidCreature PlainDies(World, StandWithoutTheRow + StandMetres(4.5f, 0.0f));
	FLastVoidCreature PlainBeyond(World, StandWithoutTheRow + StandMetres(6.5f, 0.0f));
	UCataclysmAuraSkill* Skill = User.GrantRow<UCataclysmAuraSkill>(TEXT("Void_Whip_Support"));
	UCataclysmAuraSkill* PlainSkill = Plain.GrantRow<UCataclysmAuraSkill>(TEXT("Void_Whip_Support"));
	if (!TestTrue(TEXT("set-up: the skill is granted twice"), Skill && PlainSkill)
		|| !TestEqual(TEXT("set-up: the row gives its lines"), WearVoidRow(User,
			TEXT("Positive_Where_an_enemy_dies_in_Grasping_Dark_more_arms")), 2))
	{
		return false;
	}

	TestTrue(TEXT("both use it"), User.Use(Skill) && Plain.Use(PlainSkill));
	CataclysmTestWorld::RunClock(World, 1.2f);
	TestFalse(TEXT("set-up: the one 6.5 m away is not slowed"), StandIsSlowed(Beyond) || StandIsSlowed(PlainBeyond));
	StandKill(Outside, User);
	TestEqual(TEXT("control: a death 12 m away grows nothing"), Skill->GrownAt.Num(), 0);
	StandKill(Dies, User);
	StandKill(PlainDies, Plain);
	TestEqual(TEXT("a death in it grows arms at one place"), Skill->GrownAt.Num(), 1);
	CataclysmTestWorld::RunClock(World, 1.1f);
	TestTrue(TEXT("the next pulse slows and splinters the one 6.5 m away"),
			 StandIsSlowed(Beyond) && Beyond.Carries(LastVoidSplinter));
	TestFalse(TEXT("control: not the one 4.5 m from that place"), StandIsSlowed(TooFar) || TooFar.Carries(LastVoidSplinter));
	TestFalse(TEXT("control: nor the one 6.5 m away without the row"),
			  StandIsSlowed(PlainBeyond) || PlainBeyond.Carries(LastVoidSplinter));

	StandKill(Beyond, User);
	TestEqual(TEXT("a death among them grows more"), Skill->GrownAt.Num(), 2);
	CataclysmTestWorld::RunClock(World, 1.1f);
	TestTrue(TEXT("which reach the one 9 m away"), StandIsSlowed(TooFar));
	for (int32 Index = 0; Index < 4; ++Index)
	{
		FLastVoidCreature More(World, StandMetres(-3.0f, -1.5f + Index));
		StandKill(More, User);
	}
	TestEqual(TEXT("six deaths grow four places"), Skill->GrownAt.Num(), 4);
	CataclysmTestWorld::RunClock(World, 5.2f);
	TestFalse(TEXT("8.6 seconds on it is over"), Skill->IsActive());
	TestEqual(TEXT("and the arms are gone"), Skill->GrownAt.Num(), 0);
	return true;
}

// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmVoidBoundTogetherTest,
	"Cataclysm.VoidStandingEnchantment.SixOfThoseCrackTogetherDragsTakeAFifthOfWhatYourHitsDealToTheOthersForThreeSeconds",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * "The enemies Crack Together drags to one place are bound for 3 seconds, up to 6 of them: each takes 20% of the damage your
 * hits deal to the others". On a player character, whose hits are announced as they are in play. Eight are struck. A hit on the
 * farthest takes a fifth of itself from five others. THE CONTROLS: the two left over and one never struck lose nothing, a hit
 * on that one passes nothing on, nothing passes on after 3.2 seconds, and nothing does without the row.
 */
bool FCataclysmVoidBoundTogetherTest::RunTest(const FString&)
{
	using namespace CataclysmVoidStandingEnchantmentTest;
	for (const bool bWithTheRow : {true, false})
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!TestNotNull(TEXT("a world"), World))
		{
			return false;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

		FStandPlayer Who(World);
		if (!TestTrue(TEXT("set-up: a player whose skills find its cursor"), Who.IsReady()))
		{
			return false;
		}
		const FVector Places[] = {StandMetres(4.8f, 0.0f), StandMetres(4.2f, 1.2f), StandMetres(4.2f, -1.2f),
			StandMetres(3.4f, 0.6f), StandMetres(3.4f, -0.6f), StandMetres(2.6f, 0.7f), StandMetres(2.6f, -0.7f),
			StandMetres(1.8f, 0.0f)};
		TArray<TUniquePtr<FLastVoidCreature>> Crowd;
		for (const FVector& Place : Places)
		{
			Crowd.Add(MakeUnique<FLastVoidCreature>(World, Place));
		}
		FLastVoidCreature Aside(World, StandMetres(-4.0f, 0.0f));
		UCataclysmStrikeSkill* Skill = Who.GrantRow<UCataclysmStrikeSkill>(TEXT("Void_Whip_Heavy"));
		if (!TestNotNull(TEXT("set-up: the skill is granted"), Skill)
			|| (bWithTheRow && !TestEqual(TEXT("set-up: the row gives its lines"), WearVoidRowOn(*Who.System,
				TEXT("Positive_The_enemies_Crack_Together_drags_to_one_place_ar")), 3)))
		{
			return false;
		}
		Who.Fill(/*Attack=*/100.0f);
		TestTrue(TEXT("it is used"), Who.UseAt(Skill, StandMetres(5.0f, 0.0f)));
		for (int32 Each = 0; Each < 50 && Skill->IsWaitingForTheSwingToConnect(); ++Each)
		{
			CataclysmTestWorld::RunClock(World, 0.05f);
		}
		int32 Struck = 0;
		for (const TUniquePtr<FLastVoidCreature>& Each : Crowd)
		{
			Struck += Each->Lost() > 0.0f ? 1 : 0;
		}
		TestEqual(TEXT("set-up: all eight are struck"), Struck, 8);
		Who.Fill(/*Attack=*/1000.0f);

		/** How many of the others lose a fifth of a hit on `At`, or -1 when one of them loses anything else. */
		const auto TakeAFifthOf = [&](const FLastVoidCreature& At)
		{
			TArray<float> Before;
			for (const TUniquePtr<FLastVoidCreature>& Each : Crowd)
			{
				Before.Add(Each->Lost());
			}
			const float AsideBefore = Aside.Lost();
			const float Whole = Who.Hit(At);
			TestTrue(TEXT("set-up: the hit takes something"), Whole > 100.0f);
			int32 Many = 0;
			for (int32 Index = 0; Index < Crowd.Num(); ++Index)
			{
				const float More = Crowd[Index]->Lost() - Before[Index];
				if (Crowd[Index].Get() == &At || FMath::IsNearlyZero(More, 0.01f))
				{
					continue;
				}
				if (!FMath::IsNearlyEqual(More, Whole * 0.2f, Whole * 0.005f))
				{
					AddError(FString::Printf(TEXT("creature %d loses %.1f of a hit of %.1f"), Index, More, Whole));
					return -1;
				}
				++Many;
			}
			if (&At != &Aside)
			{
				TestEqual(TEXT("control: the one never struck loses nothing"), Aside.Lost(), AsideBefore, 0.01f);
			}
			return Many;
		};
		TestEqual(TEXT("others that take a fifth of a hit on the farthest"), TakeAFifthOf(*Crowd[0]), bWithTheRow ? 5 : 0);
		TestEqual(TEXT("control: and of a hit on the one never struck"), TakeAFifthOf(Aside), 0);
		CataclysmTestWorld::RunClock(World, 3.2f);
		TestEqual(TEXT("control: 3.2 seconds on nobody does"), TakeAFifthOf(*Crowd[0]), 0);
	}
	return true;
}

// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmVoidDentWidensTest,
	"Cataclysm.VoidStandingEnchantment.DentUsedInItsOwnDentMakesItAMetreWiderUpToEightAndStartsItsFiveSecondsAgain",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * "Using Dent inside your own dent makes that dent 1 meter wider, up to 8 meters, and starts its 5 seconds again". Three
 * seconds after the first use the second leaves one dent of 5 m with five seconds left, and strikes one 4.8 m away, whom the
 * first did not reach. Five more uses leave it 8 m wide. THE CONTROLS: a use 20 m away leaves a dent of 4 m, and without the
 * row two uses in one place leave a narrower one than with it.
 */
bool FCataclysmVoidDentWidensTest::RunTest(const FString&)
{
	using namespace CataclysmVoidStandingEnchantmentTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	FLastVoidFighter User(World, FVector::ZeroVector);
	FLastVoidFighter Plain(World, StandWithoutTheRow);
	FLastVoidCreature Rim(World, StandMetres(4.9f, 0.0f));
	UCataclysmStrikeSkill* Skill = User.GrantRow<UCataclysmStrikeSkill>(TEXT("Void_Warhammer_Special"));
	UCataclysmStrikeSkill* PlainSkill = Plain.GrantRow<UCataclysmStrikeSkill>(TEXT("Void_Warhammer_Special"));
	if (!TestTrue(TEXT("set-up: Dent is granted twice"), Skill && PlainSkill)
		|| !TestEqual(TEXT("set-up: the row gives its lines"), WearVoidRow(User,
			TEXT("Positive_Using_Dent_inside_your_own_dent_makes_that_dent")), 2))
	{
		return false;
	}
	const auto WideAndLeft = [&](const FLastVoidFighter& Who, float& OutLeft)
	{
		const ACataclysmGroundZone* Zone = LastVoidOnlyZoneOf(World, Who.Actor);
		OutLeft = Zone ? Zone->GetLifeSpan() : 0.0f;
		return Zone ? Zone->RadiusCm : 0.0f;
	};

	float Left = 0.0f;
	TestTrue(TEXT("both use it"), User.UseAimedAt(Skill, StandMetres(3.0f, 0.0f))
		&& Plain.UseAimedAt(PlainSkill, StandWithoutTheRow + StandMetres(3.0f, 0.0f)));
	TestEqual(TEXT("the first dent is 4 m wide"), WideAndLeft(User, Left), 4.0f * LastVoidMetre, 1.0f);
	TestEqual(TEXT("set-up: one 4.9 m away is not struck"), Rim.Lost(), 0.0f, 0.01f);
	CataclysmTestWorld::RunClock(World, 3.0f);
	TestTrue(TEXT("both use it again"), User.UseAimedAt(Skill, StandMetres(3.0f, 0.0f))
		&& Plain.UseAimedAt(PlainSkill, StandWithoutTheRow + StandMetres(3.0f, 0.0f)));
	TestEqual(TEXT("it is one dent, 5 m wide"), WideAndLeft(User, Left), 5.0f * LastVoidMetre, 1.0f);
	TestEqual(TEXT("with five seconds left"), Left, 5.0f, 0.1f);
	TestTrue(TEXT("and the blow was as wide"), Rim.Lost() > 0.0f);
	float PlainLeft = 0.0f;
	const float PlainWide = WideAndLeft(Plain, PlainLeft);
	TestTrue(FString::Printf(TEXT("control: without the row it is narrower (%.0f cm)"), PlainWide),
			 PlainWide > 0.0f && PlainWide < 4.95f * LastVoidMetre);
	for (int32 Index = 0; Index < 5; ++Index)
	{
		CataclysmTestWorld::RunClock(World, 0.2f);
		User.UseAimedAt(Skill, StandMetres(3.0f, 0.0f));
	}
	TestEqual(TEXT("after seven uses it is 8 m wide and no wider"), WideAndLeft(User, Left), 8.0f * LastVoidMetre, 1.0f);

	CataclysmTestWorld::RunClock(World, 5.3f);
	TestNull(TEXT("set-up: then it ends"), LastVoidOnlyZoneOf(World, User.Actor));
	TestTrue(TEXT("control: it is used on clear ground"), User.UseAimedAt(Skill, StandMetres(3.0f, 0.0f)));
	User.Actor->SetActorLocation(StandMetres(-20.0f, 0.0f));
	TestTrue(TEXT("control: and 20 m away"), User.UseAimedAt(Skill, StandMetres(-17.0f, 0.0f)));
	int32 Dents = 0;
	for (TActorIterator<ACataclysmGroundZone> It(World); It; ++It)
	{
		if (It->GetOwner() == User.Actor && !It->IsActorBeingDestroyed())
		{
			++Dents;
			TestEqual(TEXT("control: each of the two is 4 m wide"), It->RadiusCm, 4.0f * LastVoidMetre, 1.0f);
		}
	}
	TestEqual(TEXT("control: two dents lie"), Dents, 2);
	return true;
}

#endif // WITH_AUTOMATION_TESTS
