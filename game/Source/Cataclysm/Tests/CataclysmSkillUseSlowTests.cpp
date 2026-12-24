// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmBasicAttack.h"
#include "AbilitySystem/CataclysmCombatAttributeSet.h"
#include "AbilitySystem/CataclysmCommand.h"
#include "AbilitySystem/CataclysmGameplayAbility.h"
#include "AbilitySystem/CataclysmMinion.h"
#include "AbilitySystem/CataclysmSkillShape.h"
#include "AbilitySystem/CataclysmSkillSlots.h"
#include "AbilitySystem/CataclysmSkillTemplate.h"
#include "AbilitySystem/CataclysmSkillTemplates.h"
#include "AbilitySystem/CataclysmStatPipeline.h"
#include "AbilitySystem/CataclysmTargeting.h"
#include "AbilitySystem/CataclysmTeams.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "AbilitySystem/CataclysmWeaponSkills.h"
#include "Character/CataclysmCharacterBase.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Misc/ScopeExit.h"
#include "Player/CataclysmPlayerState.h"
#include "Tests/CataclysmTestWorld.h"

/**
 * The skill-use slow. The owner's ruling of 2026-12-06: 30% less movement speed while a skill is in use, "Also,
 * let's adjust the movespeed penalty while attacking to a 30% penalty instead of 50"; 50% less until then
 * (`ACataclysmPlayerCharacter::SkillUseMovementSpeedShare`, 0.7), applied last, after every increase.
 *
 *   - Every press on the basic attack, Heavy, Special and Ultimate slots slows for as long as the use lasts: for a
 *     strike, the whole swing, which attack speed shortens; for a rack, until its last throw.
 *   - Auras, supports, movement skills and minions do not slow, and a buff slows for its press only.
 *   - Pressing a movement skill ends the slow and the use goes on.
 *   - The Ravager keystone Unstoppable removes it while an enemy is within 4 m; an immunity to Slow does not.
 *   - What keeps pace with the player reads its speed without the slow.
 *
 * WHERE THE ACTORS STAND is said in each test. TIME is moved with `CataclysmTestWorld::RunClock`, and no reading is
 * taken at the moment a timer falls due: a swing of 0.5 s is read at 0.4 s and at 0.6 s.
 */
namespace CataclysmSkillUseSlowTest
{
	/** Centimetres in a metre, so a case can place a body in metres. */
	constexpr float M = 100.0f;

	/** The walking speed the player is given, in metres per second. */
	constexpr float MetresPerSecond = 6.0f;

	/** Attacks a second: a whole swing of half a second (`UCataclysmBasicAttack::SecondsBetweenSwingsFor`). */
	constexpr float TwoAttacksASecond = 2.0f;

	/** A plain strike with no burn and no ground, so nothing but its blow is in the world. */
	const TCHAR* const StrikeParams = TEXT("Radius=2; Angle=90");

	/** A channelled spin of 3 seconds, the shape `Cataclysm.Channelling.` uses: a use that lasts. */
	const TCHAR* const SpinParams = TEXT("Radius=3.5; Angle=360; Duration=3; Interval=0.5; FinalHitPercent=300");

	/** A player character with its own player state and ability system, standing at the origin. */
	struct FSlowedPlayer
	{
		ACataclysmPlayerState* State = nullptr;
		UCataclysmAbilitySystemComponent* System = nullptr;
		ACataclysmPlayerCharacter* Character = nullptr;
		const UCharacterMovementComponent* Movement = nullptr;

		/**
		 * Made with `MetresPerSecond` and the stat lines given, written before the pawn exists as
		 * `Cataclysm.Player.MovementSpeedFollowsABonusThatDependsOnHealth` writes its own. A `movement_speed` line is
		 * added with that base when the lines carry none.
		 */
		FSlowedPlayer(UWorld* World, TMap<FName, FCataclysmStatInputs> Lines = {})
		{
			State = World->SpawnActor<ACataclysmPlayerState>();
			System = State ? State->GetCataclysmAbilitySystemComponent() : nullptr;
			if (!System)
			{
				return;
			}
			System->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetMovementSpeedAttribute(), MetresPerSecond);
			System->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetAttackSpeedAttribute(), TwoAttacksASecond);
			if (!Lines.Contains(FName(TEXT("movement_speed"))))
			{
				FCataclysmStatInputs Speed;
				Speed.Base = MetresPerSecond;
				Lines.Add(FName(TEXT("movement_speed")), Speed);
			}
			System->SetStatInputs(MoveTemp(Lines));

			Character = World->SpawnActor<ACataclysmPlayerCharacter>(FVector::ZeroVector, FRotator::ZeroRotator);
			Movement = Character ? Character->GetCharacterMovement() : nullptr;
			if (!Movement)
			{
				return;
			}
			Character->SetPlayerState(State);
			Character->OnRep_PlayerState();
			// AGAIN, AFTER THE PAWN HAS TAKEN ITS STATE. Taking it equips the default Greataxe ("Weapon change:
			// Greataxe" in the log), which writes the weapon's own attack speed over the one written above; the
			// window of 2026-12-06 measured a swing far longer than 0.5 s until this was written here.
			System->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetAttackSpeedAttribute(), TwoAttacksASecond);
			Refill();
		}

		bool IsReady() const
		{
			return System && Character && Movement;
		}

		/** Mana enough for any use here, given again before each use. */
		void Refill() const
		{
			System->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetMaxManaAttribute(), 1000.0f);
			System->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetManaAttribute(), 1000.0f);
		}

		/** The walking speed now, in centimetres per second. */
		float Walk() const
		{
			return Movement->MaxWalkSpeed;
		}

		/** Press a granted skill, as the slot's key does. */
		bool Use(const UGameplayAbility* Skill) const
		{
			Refill();
			return Skill && System->TryActivateAbility(Skill->GetCurrentAbilitySpecHandle(),
													   /*bAllowRemoteActivation=*/false);
		}
	};

	/**
	 * A skill granted on an ability system, stamped as `GrantSkill` stamps one, with no cooldown so one test can use it
	 * more than once. The same steps as `CataclysmChannellingTest::GrantSkillOn`, which is file-local there.
	 */
	template <typename T>
	T* GrantSlowTestSkill(UCataclysmAbilitySystemComponent* System, UObject* Source, ECataclysmAbilitySlot Slot,
						  const FString& ParamText, const FString& Name, const FString& TagCell)
	{
		const FGameplayAbilitySpecHandle Handle = System->GiveAbilityInSlot(T::StaticClass(), Slot, /*Level=*/100, Source);
		FGameplayAbilitySpec* Spec = Handle.IsValid() ? System->FindAbilitySpecFromHandle(Handle) : nullptr;
		T* Instance = Spec ? Cast<T>(Spec->GetPrimaryInstance()) : nullptr;
		if (Instance)
		{
			Instance->SkillName = Name;
			Instance->Params = UCataclysmSkillShapes::ParseParams(ParamText);
			Instance->SkillTags = UCataclysmSkillShapes::TagsFromCell(TagCell);
			Instance->CooldownOverride = 0.0f;
		}
		return Instance;
	}

	/** A hostile body that cannot die here and deals nothing, for a skill to throw at or a row to count. */
	ACataclysmEnemyCharacter* SpawnSlowTestHostile(UWorld* World, const FVector& Where)
	{
		ACataclysmEnemyCharacter* Made = World->SpawnActor<ACataclysmEnemyCharacter>(Where, FRotator::ZeroRotator);
		if (Made)
		{
			Made->SetGenericTeamId(UCataclysmTeams::IdFor(ECataclysmTeam::Monsters));
			Made->SetHealth(1'000'000.0f);
			Made->SetAttackDamage(0.0f);
		}
		return Made;
	}

	/** One stat row with every field stated, as `CataclysmPlayerMovementTest::Row` writes one. */
	FCataclysmStatModifier SlowTestRow(ECataclysmStatBucket Bucket, float Value, ECataclysmStatCondition Condition,
									   float ConditionValue, float ReachMetres)
	{
		FCataclysmStatModifier Made;
		Made.Bucket = Bucket;
		Made.Source = ECataclysmModifierSource::PassiveKeystone;
		Made.Value = Value;
		Made.Condition = Condition;
		Made.ConditionValue = ConditionValue;
		Made.Scale = ECataclysmStatScale::Fixed;
		Made.ScaleStep = 0.0f;
		Made.ReachMetres = ReachMetres;
		return Made;
	}

	/** A row that applies always. */
	FCataclysmStatModifier SlowTestAlways(ECataclysmStatBucket Bucket, float Value)
	{
		return SlowTestRow(Bucket, Value, ECataclysmStatCondition::Always, 0.0f, /*ReachMetres=*/-1.0f);
	}

	/** The handles of every ability granted on the BasicAttack slot, by the slot's tag, as the basic attack finds one. */
	TArray<FGameplayAbilitySpecHandle> BasicAttackSpecsOf(const UCataclysmAbilitySystemComponent* System)
	{
		TArray<FGameplayAbilitySpecHandle> Found;
		const FGameplayTag BasicTag = CataclysmAbilitySlots::Tag(ECataclysmAbilitySlot::BasicAttack);
		for (const FGameplayAbilitySpec& Spec : System->GetActivatableAbilities())
		{
			if (Spec.Ability && Spec.GetDynamicSpecSourceTags().HasTagExact(BasicTag))
			{
				Found.Add(Spec.Handle);
			}
		}
		return Found;
	}
}

// --------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSkillUseSlowInstantUseTest,
	"Cataclysm.SkillUseSlow.AnInstantUseSlowsForItsWholeSwingThenEnds",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * A strike on the Heavy slot slows the walking speed the moment it is pressed, keeps it slowed for its whole swing,
 * and gives it back once the swing and the grace (`UCataclysmSkillTemplate::SkillUseSlowGraceSeconds`) are over. Its
 * blow lands after the player's attack clip has wound up, which is inside the swing (`UCataclysmSwingTiming` holds it
 * to 0.9 of it), and the skill ends there. At two attacks a second the swing is 0.5 s and the slow's timer 0.55 s:
 * slowed at 0.4 s, STILL SLOWED AT 0.54 s, INSIDE THE GRACE, and whole with the strike ended at 0.7 s. At four attacks
 * a second the swing is 0.25 s, so attack speed shortens it: whole again 0.4 s after that press.
 *
 * THE READS OF THE WHOLE SPEED ARE PLACED BY MEASUREMENT, NOT BY THE NOMINAL TIME. In a test world the slow's timer
 * fires after its nominal time, never before it: measured on 2026-12-06 with log lines on the timer, a 0.550 s timer
 * set at the first press in a fresh world fired at 0.650 s (Restless Spirits, stepping 0.05 s), and a 0.300 s timer
 * fired 0.350 s after it was set (this test's second half). The latest firing observed was 0.100 s after nominal. A
 * timer set before the clock's first step is pending until that step, and float rounding on the boundary can cost one
 * step more. So the first "whole" read is at 0.7 s, 0.150 s after the nominal 0.55 s, one 0.05 s step clear of the
 * latest firing measured, and the second at 0.4 s, 0.100 s after its nominal 0.3 s, which is where the measured
 * firing was 0.350 s. In play a press is handled before the timer manager ticks in that frame, so there the lateness
 * is at most one frame.
 *
 * THE READ INSIDE THE GRACE GUARDS IT, and the lateness can only keep it passing: a timer that fires late keeps the
 * speed slowed. The first part steps 0.01 s, so a timer of 0.5 s, which is what the swing alone would give, fires by
 * 0.52 s at the latest (one step pending, one step of rounding) and the read at 0.54 s would find the speed whole.
 * STANDING: the player at the origin and nobody else.
 */
bool FCataclysmSkillUseSlowInstantUseTest::RunTest(const FString&)
{
	using namespace CataclysmSkillUseSlowTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("set-up: a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	FSlowedPlayer Player(World);
	if (!TestTrue(TEXT("set-up: a player character with an ability system and a movement component"), Player.IsReady()))
	{
		return false;
	}
	UCataclysmStrikeSkill* Strike = GrantSlowTestSkill<UCataclysmStrikeSkill>(
		Player.System, Player.Character, ECataclysmAbilitySlot::Heavy, StrikeParams, TEXT("Cleave"),
		TEXT("Element.Demonic, Type.Melee"));
	// A USE OF ONE SWING, which is what this test times. A Heavy's use takes its slot's 1.5 swings since 2026-12-16
	// unless it states its own, and this one states 1, so the 0.5 s swing below is the whole use.
	if (Strike)
	{
		Strike->UseTimeOverride = 1.0f;
	}
	const float Before = Player.Walk();
	if (!TestNotNull(TEXT("set-up: the strike is granted"), Strike)
		|| !TestEqual(TEXT("set-up: the player walks at 6 m/s before any skill is used"), Before,
					  MetresPerSecond * ACataclysmPlayerCharacter::CentimetresPerMetre, 0.01f)
		|| !TestEqual(TEXT("set-up: at two attacks a second a swing is 0.5 s"),
					  UCataclysmBasicAttack::SecondsBetweenSwingsFor(Player.System), 0.5f, 0.001f))
	{
		return false;
	}

	if (!TestTrue(TEXT("set-up: the strike is used"), Player.Use(Strike)))
	{
		return false;
	}
	TestEqual(TEXT("**the moment it is pressed, the walking speed is slowed**"), Player.Walk(),
			  Before * ACataclysmPlayerCharacter::SkillUseMovementSpeedShare, 0.01f);

	constexpr float FineStep = 0.01f;
	CataclysmTestWorld::RunClock(World, 0.4f, FineStep);
	TestEqual(TEXT("**0.4 s on, inside its 0.5 s swing, it is still slowed**"), Player.Walk(),
			  Before * ACataclysmPlayerCharacter::SkillUseMovementSpeedShare, 0.01f);

	CataclysmTestWorld::RunClock(World, 0.14f, FineStep);
	TestEqual(TEXT("**0.54 s on, past the 0.5 s swing but inside the 0.05 s grace, it is still slowed**"), Player.Walk(),
			  Before * ACataclysmPlayerCharacter::SkillUseMovementSpeedShare, 0.01f);

	CataclysmTestWorld::RunClock(World, 0.16f, FineStep);
	TestFalse(TEXT("set-up: 0.7 s on, the strike has landed its blow and ended"), Strike->IsActive());
	TestEqual(TEXT("**0.7 s on, past the swing and the grace, the walking speed is whole again**"), Player.Walk(), Before,
			  0.01f);
	TestFalse(TEXT("and nothing is counted as slowing the player"), Player.System->IsSlowedBySkillUse());

	// ATTACK SPEED SHORTENS IT: four attacks a second is a swing of 0.25 s.
	Player.System->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetAttackSpeedAttribute(),
										   2.0f * TwoAttacksASecond);
	TestTrue(TEXT("set-up: the strike is used again at four attacks a second"), Player.Use(Strike));
	TestEqual(TEXT("slowed again at its press"), Player.Walk(),
			  Before * ACataclysmPlayerCharacter::SkillUseMovementSpeedShare, 0.01f);
	CataclysmTestWorld::RunClock(World, 0.4f);
	TestEqual(TEXT("**0.4 s on, past its 0.25 s swing and the grace, it is whole: attack speed shortened the slow**"),
			  Player.Walk(), Before, 0.01f);
	return true;
}

// --------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSkillUseSlowRestlessSpiritsTest,
	"Cataclysm.SkillUseSlow.RestlessSpiritsSlowsUntilItsLastThrowAndARackCutShortEndsItEarly",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The Death Wand's Restless Spirits, its generated row: six spirits, one every 0.33 s, within a 2 s ceiling. The slow
 * follows the throws, the coordinating session's ruling of 2026-12-06: the rack ends at its sixth spirit, 1.65 s after
 * its first, and the slow ends with it. The first spirit waits for the player's attack clip to wind up, so the rack is
 * followed a step of 0.05 s at a time rather than read at fixed times: slowed at every step while it throws, whole at
 * the step it ends, which is with its sixth spirit, five throws and a step after its first, not at its ceiling. A
 * SECOND USE CUT SHORT past its swing and the grace, so only the rack still holds the slow, gives the speed back at
 * once. STANDING: the player at the origin, a creature that cannot die 6 m east for the spirits to fly at.
 */
bool FCataclysmSkillUseSlowRestlessSpiritsTest::RunTest(const FString&)
{
	using namespace CataclysmSkillUseSlowTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("set-up: a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	FCataclysmWeaponSkill Row;
	for (const FCataclysmWeaponSkill& Skill :
		 UCataclysmWeaponSkills::SkillsFor(UCataclysmWeaponSkills::LoadGeneratedTable(), TEXT("Wand"), TEXT("Death")))
	{
		if (UCataclysmWeaponSkills::DesignedSlotOf(Skill) == ECataclysmAbilitySlot::Special)
		{
			Row = Skill;
		}
	}
	if (!TestEqual(TEXT("set-up: the Death Wand's Special row is Restless Spirits. If empty, DT_WeaponSkills is older "
						"than the CSV"), Row.Name, FString(TEXT("Restless Spirits"))))
	{
		return false;
	}

	FSlowedPlayer Player(World);
	if (!TestTrue(TEXT("set-up: a player character with an ability system and a movement component"), Player.IsReady())
		|| !TestNotNull(TEXT("set-up: a creature 6 m east"), SpawnSlowTestHostile(World, FVector(6.0f * M, 0.0f, 0.0f))))
	{
		return false;
	}
	const FGameplayAbilitySpecHandle Handle = Player.System->GiveAbilityInSlot(
		UCataclysmProjectileSkill::StaticClass(), ECataclysmAbilitySlot::Special, /*Level=*/100, Player.Character);
	FGameplayAbilitySpec* Spec = Handle.IsValid() ? Player.System->FindAbilitySpecFromHandle(Handle) : nullptr;
	UCataclysmProjectileSkill* Spirits = Spec ? Cast<UCataclysmProjectileSkill>(Spec->GetPrimaryInstance()) : nullptr;
	if (!TestNotNull(TEXT("set-up: Restless Spirits is granted"), Spirits))
	{
		return false;
	}
	UCataclysmWeaponSkills::StampOnto(*Spirits, Row);
	Spirits->CooldownOverride = 0.0f;
	const float Before = Player.Walk();

	if (!TestTrue(TEXT("set-up: Restless Spirits is used"), Player.Use(Spirits)))
	{
		return false;
	}
	TestEqual(TEXT("slowed at its press"), Player.Walk(), Before * ACataclysmPlayerCharacter::SkillUseMovementSpeedShare,
			  0.01f);

	const float Slowed = Before * ACataclysmPlayerCharacter::SkillUseMovementSpeedShare;
	const float PastTheSwing = Spirits->SecondsOfTheWholeSwing() + UCataclysmSkillTemplate::SkillUseSlowGraceSeconds;
	constexpr float Step = 0.05f;
	// FIVE THROWS AFTER THE FIRST, at the rack's own interval, which is the row's 0.33 s unless the row scales it with
	// attack speed. The ceiling is timed from the first spirit too (`BeginEmptyingTheRack`).
	const float SixthAfterFirst = 5.0f * Spirits->SecondsBetweenThrows();
	float Clock = 0.0f;
	float FirstSpiritAt = -1.0f;
	int32 WholeWhileThrowing = 0;
	while (Spirits->IsActive() && Clock < 4.0f)
	{
		CataclysmTestWorld::RunClock(World, Step, Step);
		Clock += Step;
		if (FirstSpiritAt < 0.0f && Spirits->ThrowsMade > 0)
		{
			FirstSpiritAt = Clock;
		}
		if (Spirits->IsActive() && !FMath::IsNearlyEqual(Player.Walk(), Slowed, 0.01f))
		{
			++WholeWhileThrowing;
		}
	}
	if (!TestFalse(TEXT("set-up: the rack ended inside 4 s"), Spirits->IsActive())
		|| !TestTrue(TEXT("set-up: a first spirit was thrown"), FirstSpiritAt >= 0.0f))
	{
		return false;
	}
	TestEqual(TEXT("set-up: six were thrown"), Spirits->ThrowsMade, 6);
	TestTrue(FString::Printf(TEXT("the rack ended with its sixth spirit (at %.2f s, the first at %.2f s), not at its "
								  "ceiling"), Clock, FirstSpiritAt),
			 Clock <= FirstSpiritAt + SixthAfterFirst + Step + 0.01f);
	TestEqual(TEXT("**at every step while the rack threw, past its swing as well, the walking speed was slowed**"),
			  WholeWhileThrowing, 0);
	TestEqual(TEXT("**at the step the rack ended, the walking speed is whole: the slow followed the throws**"),
			  Player.Walk(), Before, 0.01f);

	// A RACK CUT SHORT.
	if (!TestTrue(TEXT("set-up: Restless Spirits is used again"), Player.Use(Spirits)))
	{
		return false;
	}
	CataclysmTestWorld::RunClock(World, PastTheSwing + 0.1f, Step);
	TestTrue(TEXT("set-up: past its swing and the grace, the second rack is still throwing"), Spirits->IsActive());
	TestEqual(TEXT("past its swing and the grace, the rack alone holds it slowed"), Player.Walk(), Slowed, 0.01f);
	Player.System->CancelAbilityHandle(Spirits->GetCurrentAbilitySpecHandle());
	TestFalse(TEXT("set-up: the rack is cut short"), Spirits->IsActive());
	TestEqual(TEXT("**a rack cut short gives the walking speed back at once**"), Player.Walk(), Before, 0.01f);
	return true;
}

// --------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSkillUseSlowMovementPressTest,
	"Cataclysm.SkillUseSlow.AMovementSkillPressedMidUseEndsTheSlowAndTheUseGoesOn",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The owner's choice: "Pressing a dash/leap ends the slow; the lasting skill keeps running." A channelled spin of 3 s on
 * the Heavy slot is pressed and slows the speed; 1 s on a blink is pressed: the speed is whole and the spin still runs.
 * THE SPIN'S OWN END, at 3 s, takes nothing more away and slows nothing again. A NEW PRESS after it slows again.
 * STANDING: the player at the origin and nobody else.
 */
bool FCataclysmSkillUseSlowMovementPressTest::RunTest(const FString&)
{
	using namespace CataclysmSkillUseSlowTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("set-up: a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	FSlowedPlayer Player(World);
	if (!TestTrue(TEXT("set-up: a player character with an ability system and a movement component"), Player.IsReady()))
	{
		return false;
	}
	UCataclysmStrikeSkill* Spin = GrantSlowTestSkill<UCataclysmStrikeSkill>(
		Player.System, Player.Character, ECataclysmAbilitySlot::Heavy, SpinParams, TEXT("Spin"),
		TEXT("Element.Demonic, Type.Melee, Type.Channel"));
	UCataclysmMovementSkill* Blink = GrantSlowTestSkill<UCataclysmMovementSkill>(
		Player.System, Player.Character, ECataclysmAbilitySlot::Movement, TEXT("Mode=Blink; Range=6"), TEXT("Blink"),
		TEXT("Element.Death, Slot.Movement"));
	const float Before = Player.Walk();
	if (!TestNotNull(TEXT("set-up: the spin is granted"), Spin) || !TestNotNull(TEXT("set-up: the blink"), Blink))
	{
		return false;
	}

	if (!TestTrue(TEXT("set-up: the spin is used"), Player.Use(Spin)))
	{
		return false;
	}
	TestEqual(TEXT("the spin slows the walking speed"), Player.Walk(),
			  Before * ACataclysmPlayerCharacter::SkillUseMovementSpeedShare, 0.01f);
	CataclysmTestWorld::RunClock(World, 1.0f);
	TestEqual(TEXT("1 s on, past its swing, the spin still running holds it slowed"), Player.Walk(),
			  Before * ACataclysmPlayerCharacter::SkillUseMovementSpeedShare, 0.01f);

	Player.Use(Blink);
	TestEqual(TEXT("**the blink's press gives the walking speed back**"), Player.Walk(), Before, 0.01f);
	TestTrue(TEXT("**and the spin goes on running**"), Spin->IsActive());

	CataclysmTestWorld::RunClock(World, 2.5f);
	TestFalse(TEXT("set-up: 3.5 s on, the spin has ended by its own timer"), Spin->IsActive());
	TestEqual(TEXT("its end slows nothing again"), Player.Walk(), Before, 0.01f);
	TestFalse(TEXT("and nothing is counted as slowing the player"), Player.System->IsSlowedBySkillUse());

	TestTrue(TEXT("set-up: the spin is used again"), Player.Use(Spin));
	TestEqual(TEXT("**a use pressed after the blink slows again**"), Player.Walk(),
			  Before * ACataclysmPlayerCharacter::SkillUseMovementSpeedShare, 0.01f);
	return true;
}

// --------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSkillUseSlowExemptTest,
	"Cataclysm.SkillUseSlow.AnAuraASupportAMinionAndABuffDoNotSlow",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * What does not slow. An aura on the Aura slot, and a timed aura on the Ultimate slot (Living Pyre's shape): the speed
 * is whole. A strike on the Support slot: whole. A minion of the player's using a strike: the player's speed is whole
 * and nothing is counted on the player, while THE MINION'S OWN SYSTEM COUNTS ITS USE, which shows it acted. A self buff
 * of 5 s on the Special slot: whole at its press, with nothing counted on the player, and whole at 0.7 s while the buff
 * still runs. The owner's answer on issue #3197, 2026-12-06, "Yes, none of them slow (Recommended)": a self buff, a summon
 * and a gadget never slow. Until then a buff's press slowed for its swing. STANDING: the player at the origin, its imp
 * 3 m north.
 */
bool FCataclysmSkillUseSlowExemptTest::RunTest(const FString&)
{
	using namespace CataclysmSkillUseSlowTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("set-up: a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	FSlowedPlayer Player(World);
	if (!TestTrue(TEXT("set-up: a player character with an ability system and a movement component"), Player.IsReady()))
	{
		return false;
	}
	UCataclysmAuraSkill* Aura = GrantSlowTestSkill<UCataclysmAuraSkill>(
		Player.System, Player.Character, ECataclysmAbilitySlot::Aura, TEXT("Radius=6"), TEXT("Aura"),
		TEXT("Element.Demonic, Type.AOE.Aura"));
	UCataclysmAuraSkill* TimedAura = GrantSlowTestSkill<UCataclysmAuraSkill>(
		Player.System, Player.Character, ECataclysmAbilitySlot::Ultimate, TEXT("Radius=6; Duration=6"),
		TEXT("Timed aura"), TEXT("Element.Demonic, Type.AOE.Aura"));
	if (TimedAura)
	{
		// AN ULTIMATE COSTS ITS SLOT'S 50 FERVOUR, and this player holds none: the window of 2026-12-06 measured the
		// press refused. Nought here, so the press is made and what is measured is whether it slows.
		TimedAura->FervourCostOverride = 0.0f;
	}
	UCataclysmStrikeSkill* Support = GrantSlowTestSkill<UCataclysmStrikeSkill>(
		Player.System, Player.Character, ECataclysmAbilitySlot::Support, StrikeParams, TEXT("Support strike"),
		TEXT("Element.Demonic, Type.Melee"));
	UCataclysmSelfBuffSkill* Buff = GrantSlowTestSkill<UCataclysmSelfBuffSkill>(
		Player.System, Player.Character, ECataclysmAbilitySlot::Special, TEXT("Duration=5"), TEXT("Buff"),
		TEXT("Element.Demonic, Type.Buff"));
	const float Before = Player.Walk();
	if (!TestNotNull(TEXT("set-up: the aura is granted"), Aura) || !TestNotNull(TEXT("set-up: the timed aura"), TimedAura)
		|| !TestNotNull(TEXT("set-up: the support strike"), Support) || !TestNotNull(TEXT("set-up: the buff"), Buff))
	{
		return false;
	}

	TestTrue(TEXT("set-up: the aura is switched on"), Player.Use(Aura));
	TestEqual(TEXT("**an aura's press does not slow**"), Player.Walk(), Before, 0.01f);
	TestTrue(TEXT("set-up: the timed aura on the Ultimate slot is used"), Player.Use(TimedAura));
	TestEqual(TEXT("**nor does an aura on the Ultimate slot**"), Player.Walk(), Before, 0.01f);
	TestTrue(TEXT("set-up: the support strike is used"), Player.Use(Support));
	TestEqual(TEXT("**nor does a skill on the Support slot**"), Player.Walk(), Before, 0.01f);

	// A MINION ACTING, with a spin that lasts, so its use is still running when the player is read. The imp's own
	// ability system counts it, which is the control that it acted; nothing is counted on the player's.
	ACataclysmMinion* Imp = ACataclysmMinion::Spawn(Player.Character, FVector(0.0f, 3.0f * M, 0.0f), /*Lifetime=*/60.0f,
													/*bBurns=*/false);
	UCataclysmAbilitySystemComponent* ImpSystem =
		Imp ? Cast<UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(Imp)) : nullptr;
	UCataclysmStrikeSkill* ImpStrike = ImpSystem
		? GrantSlowTestSkill<UCataclysmStrikeSkill>(ImpSystem, Imp, ECataclysmAbilitySlot::Heavy, SpinParams,
													TEXT("Imp spin"), TEXT("Element.Demonic, Type.Melee"))
		: nullptr;
	if (!TestNotNull(TEXT("set-up: the player's imp with a spin"), ImpStrike))
	{
		return false;
	}
	TestTrue(TEXT("set-up: the imp uses its spin"),
			 ImpSystem->TryActivateAbility(ImpStrike->GetCurrentAbilitySpecHandle(), /*bAllowRemoteActivation=*/false));
	TestTrue(TEXT("CONTROL: the imp's own system counts its use, so it acted"), ImpSystem->IsSlowedBySkillUse());
	TestFalse(TEXT("**nothing is counted on the player for a minion acting**"), Player.System->IsSlowedBySkillUse());
	TestEqual(TEXT("**and the player's walking speed is whole**"), Player.Walk(), Before, 0.01f);

	// A BUFF: NOT EVEN ITS PRESS.
	TestTrue(TEXT("set-up: the buff is used"), Player.Use(Buff));
	TestEqual(TEXT("**a buff's press does not slow, though it is on the Special slot**"), Player.Walk(), Before, 0.01f);
	TestFalse(TEXT("**and nothing is counted on the player for it**"), Player.System->IsSlowedBySkillUse());
	CataclysmTestWorld::RunClock(World, 0.7f);
	TestTrue(TEXT("set-up: 0.7 s on, the buff still runs"), Buff->IsActive());
	TestEqual(TEXT("**0.7 s on, the buff still running does not slow**"), Player.Walk(), Before, 0.01f);
	return true;
}

// --------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSkillUseSlowNoSlowForGadgetsTest,
	"Cataclysm.SkillUseSlow.AGadgetASummonAndASelfBuffNeverSlow",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The owner's answer on issue #3197, 2026-12-06: "Yes, none of them slow (Recommended)". A gadget (a deployable), a
 * summon and a self buff never slow the player, not even for their swing; only an attack, a curse and a projectile
 * skill do. A Bolt Turret on the Special slot, an imp summoned on the Heavy slot and a self buff of 5 s on the Ultimate
 * slot are pressed in turn, each on a slot whose strike would slow, and each press is read AT ONCE, inside the swing
 * the old rule slowed for: the walking speed is whole and nothing is counted on the player.
 *
 * CONTROLS THAT EACH PRESS HAPPENED: after them the player commands two things, the turret and the imp, and the buff is
 * active. THE CONTROL THAT THE SLOW STILL WORKS: a strike on the basic attack slot, pressed last, slows the player to
 * the share. STANDING: the player at the origin and nobody else.
 */
bool FCataclysmSkillUseSlowNoSlowForGadgetsTest::RunTest(const FString&)
{
	using namespace CataclysmSkillUseSlowTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("set-up: a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	FSlowedPlayer Player(World);
	if (!TestTrue(TEXT("set-up: a player character with an ability system and a movement component"), Player.IsReady()))
	{
		return false;
	}
	UCataclysmDeployableSkill* Gadget = GrantSlowTestSkill<UCataclysmDeployableSkill>(
		Player.System, Player.Character, ECataclysmAbilitySlot::Special,
		TEXT("Count=1; Duration=20; Minions=BoltTurret:1"), TEXT("Bolt Turret"), TEXT("Element.Demonic, Type.Deployable"));
	UCataclysmSummonSkill* Summon = GrantSlowTestSkill<UCataclysmSummonSkill>(
		Player.System, Player.Character, ECataclysmAbilitySlot::Heavy, TEXT("Minions=Imp:1; Duration=20"),
		TEXT("Summon Imp"), TEXT("Element.Demonic, Type.Minion"));
	UCataclysmSelfBuffSkill* Buff = GrantSlowTestSkill<UCataclysmSelfBuffSkill>(
		Player.System, Player.Character, ECataclysmAbilitySlot::Ultimate, TEXT("Duration=5"), TEXT("Buff"),
		TEXT("Element.Demonic, Type.Buff"));
	UCataclysmStrikeSkill* Strike = GrantSlowTestSkill<UCataclysmStrikeSkill>(
		Player.System, Player.Character, ECataclysmAbilitySlot::BasicAttack, StrikeParams, TEXT("Cleave"),
		TEXT("Element.Demonic, Type.Melee"));
	if (Buff)
	{
		// AN ULTIMATE COSTS ITS SLOT'S 50 FERVOUR, and this player holds none. Nought here, so the press is made and what
		// is measured is whether it slows, as `AnAuraASupportAMinionAndABuffDoNotSlow` does for its timed aura.
		Buff->FervourCostOverride = 0.0f;
	}
	const float Before = Player.Walk();
	if (!TestNotNull(TEXT("set-up: the gadget is granted"), Gadget) || !TestNotNull(TEXT("set-up: the summon"), Summon)
		|| !TestNotNull(TEXT("set-up: the buff"), Buff) || !TestNotNull(TEXT("set-up: the strike"), Strike)
		|| !TestEqual(TEXT("set-up: the player walks at 6 m/s before any skill is used"), Before,
					  MetresPerSecond * ACataclysmPlayerCharacter::CentimetresPerMetre, 0.01f))
	{
		return false;
	}

	TestTrue(TEXT("set-up: the gadget is placed"), Player.Use(Gadget));
	TestEqual(TEXT("**placing a gadget does not slow, not even for its swing**"), Player.Walk(), Before, 0.01f);
	TestFalse(TEXT("**and nothing is counted on the player for it**"), Player.System->IsSlowedBySkillUse());

	TestTrue(TEXT("set-up: the imp is summoned"), Player.Use(Summon));
	TestEqual(TEXT("**summoning does not slow**"), Player.Walk(), Before, 0.01f);
	TestFalse(TEXT("**and nothing is counted on the player for it**"), Player.System->IsSlowedBySkillUse());

	TestTrue(TEXT("set-up: the buff is used"), Player.Use(Buff));
	TestEqual(TEXT("**a self buff's press does not slow**"), Player.Walk(), Before, 0.01f);
	TestFalse(TEXT("**and nothing is counted on the player for it**"), Player.System->IsSlowedBySkillUse());

	// THE IMP RISES AS THE USER'S BODY STRIKES.
	CataclysmTestWorld::RunClock(World, 2.0f);
	TestEqual(TEXT("CONTROL: the presses happened, so the player commands the turret and the imp"),
			  UCataclysmCommand::ThingsCommandedBy(Player.Character).Num(), 2);
	TestTrue(TEXT("CONTROL: and the buff is active"), Buff->IsActive());

	TestTrue(TEXT("set-up: the strike is used"), Player.Use(Strike));
	TestEqual(TEXT("CONTROL: a strike's press still slows to the share"), Player.Walk(),
			  Before * ACataclysmPlayerCharacter::SkillUseMovementSpeedShare, 0.01f);
	return true;
}

// --------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSkillUseSlowIncreasesTest,
	"Cataclysm.SkillUseSlow.MovementSpeedIncreasesStillApplyUnderTheSlowWhichIsMultipliedLast",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * A final multiplier, after movement speed increases, as ruled. The player's line: 6 m/s base, 50% increased and 20%
 * less. Whole it walks at 6 x 1.5 x 0.8 = 7.2 m/s; under the slow at 70% of that, 5.04 m/s, and not at the 4.2 m/s of a
 * player with no increase. STANDING: the player at the origin and nobody else.
 */
bool FCataclysmSkillUseSlowIncreasesTest::RunTest(const FString&)
{
	using namespace CataclysmSkillUseSlowTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("set-up: a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	FCataclysmStatInputs Speed;
	Speed.Base = MetresPerSecond;
	Speed.Modifiers.Add(SlowTestAlways(ECataclysmStatBucket::Increased, 50.0f));
	Speed.Modifiers.Add(SlowTestAlways(ECataclysmStatBucket::More, -20.0f));
	TMap<FName, FCataclysmStatInputs> Lines;
	Lines.Add(FName(TEXT("movement_speed")), Speed);
	FSlowedPlayer Player(World, MoveTemp(Lines));
	if (!TestTrue(TEXT("set-up: a player character with an ability system and a movement component"), Player.IsReady()))
	{
		return false;
	}
	UCataclysmStrikeSkill* Strike = GrantSlowTestSkill<UCataclysmStrikeSkill>(
		Player.System, Player.Character, ECataclysmAbilitySlot::Heavy, StrikeParams, TEXT("Cleave"),
		TEXT("Element.Demonic, Type.Melee"));
	const float Whole = MetresPerSecond * 1.5f * 0.8f * ACataclysmPlayerCharacter::CentimetresPerMetre;
	if (!TestNotNull(TEXT("set-up: the strike is granted"), Strike)
		|| !TestEqual(TEXT("set-up: whole, the player walks at 7.2 m/s"), Player.Walk(), Whole, 0.01f))
	{
		return false;
	}

	TestTrue(TEXT("set-up: the strike is used"), Player.Use(Strike));
	TestEqual(TEXT("**under the slow it walks at 70% of 7.2, 5.04 m/s: the increase still applies**"), Player.Walk(),
			  Whole * ACataclysmPlayerCharacter::SkillUseMovementSpeedShare, 0.01f);
	TestNotEqual(TEXT("CONTROL: not the 4.2 m/s of the base alone slowed"), Player.Walk(),
				 MetresPerSecond * ACataclysmPlayerCharacter::SkillUseMovementSpeedShare
					 * ACataclysmPlayerCharacter::CentimetresPerMetre);
	return true;
}

// --------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSkillUseSlowUnstoppableTest,
	"Cataclysm.SkillUseSlow.UnstoppableRemovesTheSlowOnlyWhileAnEnemyIsWithinFourMetres",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The owner's "Yes, it removes the slow": the Ravager keystone Unstoppable's row, `movement_speed_reduction_suppressed`
 * granted only while an enemy is within 4 m. A strike is used at a quarter of an attack a second, a swing of 4 s, so
 * the slow stands through the readings with no time passing. Alone: slowed. A creature 10 m off, THE CONTROL: still
 * slowed. A creature 2 m off: whole. STANDING: the player at the origin; the creatures where said.
 */
bool FCataclysmSkillUseSlowUnstoppableTest::RunTest(const FString&)
{
	using namespace CataclysmSkillUseSlowTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("set-up: a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	FCataclysmStatInputs Flag;
	Flag.Base = 0.0f;
	Flag.Modifiers.Add(SlowTestRow(ECataclysmStatBucket::Flat, 1.0f, ECataclysmStatCondition::EnemiesInReachAtLeast,
								   1.0f, /*ReachMetres=*/4.0f));
	TMap<FName, FCataclysmStatInputs> Lines;
	Lines.Add(FName(ACataclysmPlayerCharacter::MovementSpeedReductionSuppressedStat), Flag);
	FSlowedPlayer Player(World, MoveTemp(Lines));
	if (!TestTrue(TEXT("set-up: a player character with an ability system and a movement component"), Player.IsReady()))
	{
		return false;
	}
	Player.System->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetAttackSpeedAttribute(), 0.25f);
	UCataclysmStrikeSkill* Strike = GrantSlowTestSkill<UCataclysmStrikeSkill>(
		Player.System, Player.Character, ECataclysmAbilitySlot::Heavy, StrikeParams, TEXT("Cleave"),
		TEXT("Element.Demonic, Type.Melee"));
	const float Before = Player.Walk();
	if (!TestNotNull(TEXT("set-up: the strike is granted"), Strike)
		|| !TestTrue(TEXT("set-up: the strike is used"), Player.Use(Strike)))
	{
		return false;
	}

	TestEqual(TEXT("alone, the row grants nothing and the slow slows the speed"), Player.Walk(),
			  Before * ACataclysmPlayerCharacter::SkillUseMovementSpeedShare, 0.01f);

	SpawnSlowTestHostile(World, FVector(10.0f * M, 0.0f, 0.0f));
	Player.Character->RefreshMovementSpeed();
	TestEqual(TEXT("**CONTROL: a creature 10 m off is not within 4 m, so the slow stands**"), Player.Walk(),
			  Before * ACataclysmPlayerCharacter::SkillUseMovementSpeedShare, 0.01f);

	SpawnSlowTestHostile(World, FVector(0.0f, 2.0f * M, 0.0f));
	Player.Character->RefreshMovementSpeed();
	TestEqual(TEXT("**a creature 2 m off is within 4 m, and Unstoppable removes the slow**"), Player.Walk(), Before,
			  0.01f);
	TestTrue(TEXT("while the use is still counted"), Player.System->IsSlowedBySkillUse());
	return true;
}

// --------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSkillUseSlowImmunityTest,
	"Cataclysm.SkillUseSlow.AnImmunityToSlowDoesNotRemoveIt",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The coordinating session's ruling of 2026-12-06: an immunity to Slow is about the debuff, and this is the cost of
 * acting. The player holds `immune_to_crowd_control`, which `UCataclysmSkillTemplate::IsImmuneTo` answers as immune to
 * Slow, and a strike still slows its speed. STANDING: the player at the origin and nobody else.
 */
bool FCataclysmSkillUseSlowImmunityTest::RunTest(const FString&)
{
	using namespace CataclysmSkillUseSlowTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("set-up: a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	FCataclysmStatInputs Immune;
	Immune.Base = 0.0f;
	Immune.Modifiers.Add(SlowTestAlways(ECataclysmStatBucket::Flat, 1.0f));
	TMap<FName, FCataclysmStatInputs> Lines;
	Lines.Add(FName(TEXT("immune_to_crowd_control")), Immune);
	FSlowedPlayer Player(World, MoveTemp(Lines));
	if (!TestTrue(TEXT("set-up: a player character with an ability system and a movement component"), Player.IsReady())
		|| !TestTrue(TEXT("set-up: the player is immune to Slow"),
					 UCataclysmSkillTemplate::IsImmuneTo(Player.Character, TEXT("Slow"))))
	{
		return false;
	}
	UCataclysmStrikeSkill* Strike = GrantSlowTestSkill<UCataclysmStrikeSkill>(
		Player.System, Player.Character, ECataclysmAbilitySlot::Heavy, StrikeParams, TEXT("Cleave"),
		TEXT("Element.Demonic, Type.Melee"));
	const float Before = Player.Walk();
	if (!TestNotNull(TEXT("set-up: the strike is granted"), Strike)
		|| !TestTrue(TEXT("set-up: the strike is used"), Player.Use(Strike)))
	{
		return false;
	}
	TestEqual(TEXT("**immune to Slow, the player is still slowed while the strike is in use**"), Player.Walk(),
			  Before * ACataclysmPlayerCharacter::SkillUseMovementSpeedShare, 0.01f);
	return true;
}

// --------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSkillUseSlowPaceTest,
	"Cataclysm.SkillUseSlow.WhatKeepsPaceWithThePlayerReadsItsSpeedWithoutTheSlow",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The coordinating session's ruling of 2026-12-06: what keeps pace with the player reads its speed without the slow.
 * Under a strike's slow the movement component holds the slowed speed; `WalkSpeedToKeepPaceWithCm` answers the whole,
 * and so does the static for any actor. The player's imp is given the same walking speed before and during the slow
 * (`UCataclysmCommand::CommandedWalkSpeedCmPerSecond`). STANDING: the player at the origin, its imp 3 m north.
 */
bool FCataclysmSkillUseSlowPaceTest::RunTest(const FString&)
{
	using namespace CataclysmSkillUseSlowTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("set-up: a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	FSlowedPlayer Player(World);
	if (!TestTrue(TEXT("set-up: a player character with an ability system and a movement component"), Player.IsReady()))
	{
		return false;
	}
	UCataclysmStrikeSkill* Strike = GrantSlowTestSkill<UCataclysmStrikeSkill>(
		Player.System, Player.Character, ECataclysmAbilitySlot::Heavy, StrikeParams, TEXT("Cleave"),
		TEXT("Element.Demonic, Type.Melee"));
	ACataclysmMinion* Imp = ACataclysmMinion::Spawn(Player.Character, FVector(0.0f, 3.0f * M, 0.0f), /*Lifetime=*/60.0f,
													/*bBurns=*/false);
	const float Before = Player.Walk();
	const float ImpBefore = UCataclysmCommand::CommandedWalkSpeedCmPerSecond(Imp);
	if (!TestNotNull(TEXT("set-up: the strike is granted"), Strike) || !TestNotNull(TEXT("set-up: the imp"), Imp)
		|| !TestTrue(TEXT("set-up: the imp is given a walking speed"), ImpBefore > 1.0f)
		|| !TestEqual(TEXT("set-up: with no slow, the pace is the speed itself"),
					  Player.Character->WalkSpeedToKeepPaceWithCm(), Before, 0.01f))
	{
		return false;
	}

	TestTrue(TEXT("set-up: the strike is used"), Player.Use(Strike));
	TestEqual(TEXT("set-up: the movement component holds the slowed speed"), Player.Walk(),
			  Before * ACataclysmPlayerCharacter::SkillUseMovementSpeedShare, 0.01f);
	TestEqual(TEXT("**the pace answers the whole speed under the slow**"), Player.Character->WalkSpeedToKeepPaceWithCm(),
			  Before, 0.01f);
	TestEqual(TEXT("and so does the static for any actor"),
			  ACataclysmCharacterBase::WalkSpeedToKeepPaceWithCmOf(Player.Character), Before, 0.01f);
	TestEqual(TEXT("**the imp is given the same walking speed as before the slow**"),
			  UCataclysmCommand::CommandedWalkSpeedCmPerSecond(Imp), ImpBefore, 0.01f);
	return true;
}

// --------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSkillUseSlowHeldBasicAttackTest,
	"Cataclysm.SkillUseSlow.AHeldBasicAttackNeverReadsWholeSpeedBetweenSwings",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The coordinating session's ruling of 2026-12-06: a held basic attack never reads the whole walking speed between two
 * swings, and once the hold ends the speed is whole again after the last swing and the grace
 * (`UCataclysmSkillTemplate::SkillUseSlowGraceSeconds`). A strike on the BasicAttack slot is held for four swings at 2.1
 * attacks a second, a swing every 0.476 s, then let go. THAT RATE IS CHOSEN SO THE SWING'S TIME IS NOT A WHOLE NUMBER OF
 * FRAMES: at two a second, 0.5 s is thirty frames exactly, and whether a timer or a swing falls on that boundary first
 * would be decided by rounding in two clocks, not by the code.
 *
 * FRAME BY FRAME, IN THE ENGINE'S ORDER (`UWorld::Tick` in LevelTick.cpp): the world's clock moves on, the controller
 * decides whether to swing in the pre-physics group exactly as `ACataclysmPlayerController` does
 * (`UCataclysmBasicAttack::IntervalHasPassed`, then `UCataclysmBasicAttack::Swing`), and the timer manager ticks after
 * the post-physics group. The speed is read after the swing and again after the timers, which is what the rest of the
 * frame sees. Frames are 1/60 s, and at 2.1 a second the next swing is allowed on the 29th frame after a swing.
 *
 * WHEN THE SWING'S TIMER FIRES, MEASURED ON 2026-12-06 with log lines on the timer: a 0.526 s timer (the 0.476 s
 * swing and the grace) set by a swing at 1.467 s fired at 2.000 s, on the 32nd frame after the swing. So the timer
 * counts from the end of the frame the swing was made in, and with the grace it falls due after the next swing has
 * started it again. This test is not the guard on the grace: the swing is made before the timers tick in the same
 * frame, so whether a timer without the grace would fall due before the next swing is not settled by reading this
 * test. `AnInstantUseSlowsForItsWholeSwingThenEnds` reads inside the grace and is that guard. STANDING: the player at
 * the origin and nobody else.
 */
bool FCataclysmSkillUseSlowHeldBasicAttackTest::RunTest(const FString&)
{
	using namespace CataclysmSkillUseSlowTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("set-up: a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	FSlowedPlayer Player(World);
	if (!TestTrue(TEXT("set-up: a player character with an ability system and a movement component"), Player.IsReady()))
	{
		return false;
	}
	UCataclysmStrikeSkill* Basic = GrantSlowTestSkill<UCataclysmStrikeSkill>(
		Player.System, Player.Character, ECataclysmAbilitySlot::BasicAttack, StrikeParams, TEXT("Basic Attack"),
		TEXT("Element.Demonic, Type.Melee"));
	constexpr float AttacksASecond = 2.1f;
	Player.System->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetAttackSpeedAttribute(), AttacksASecond);
	// THE GRANTED STRIKE IS MADE THE ONLY BASIC ATTACK. The player equips its default Greataxe when it takes its state,
	// which grants the Greataxe's own basic attack, and `UCataclysmBasicAttack::Swing` uses the first ability on the
	// slot it finds. Every other one is taken away, so every swing below is the strike this test granted.
	if (!TestNotNull(TEXT("set-up: the basic attack is granted"), Basic))
	{
		return false;
	}
	for (const FGameplayAbilitySpecHandle& Other : BasicAttackSpecsOf(Player.System))
	{
		if (Other != Basic->GetCurrentAbilitySpecHandle())
		{
			Player.System->ClearAbility(Other);
		}
	}
	const TArray<FGameplayAbilitySpecHandle> OnTheSlot = BasicAttackSpecsOf(Player.System);
	if (!TestEqual(TEXT("set-up: one ability is left on the BasicAttack slot"), OnTheSlot.Num(), 1)
		|| !TestTrue(TEXT("set-up: and it is the strike this test granted"),
					 OnTheSlot[0] == Basic->GetCurrentAbilitySpecHandle()))
	{
		return false;
	}

	const float Before = Player.Walk();
	const float Slowed = Before * ACataclysmPlayerCharacter::SkillUseMovementSpeedShare;
	const float Interval = UCataclysmBasicAttack::SecondsBetweenSwingsFor(Player.System);
	if (!TestNotNull(TEXT("set-up: the basic attack is still granted"), Basic)
		|| !TestEqual(TEXT("set-up: at 2.1 attacks a second the basic attack swings every 0.476 s"), Interval,
					  1.0f / AttacksASecond, 0.001f))
	{
		return false;
	}

	constexpr float Frame = 1.0f / 60.0f;
	constexpr int32 SwingsHeld = 4;
	const float Grace = UCataclysmSkillTemplate::SkillUseSlowGraceSeconds;
	float LastSwing = -1'000.0f;
	int32 Swings = 0;
	int32 WholeFramesWhileHeld = 0;
	float FirstWholeWhileHeld = -1.0f;

	// ONE FRAME: the clock, the controller's swing while held, a reading, the timers, a second reading.
	auto StepFrame = [&](bool bHeld, TArray<float>& Readings)
	{
		++GFrameCounter;
		World->TimeSeconds += Frame;
		const float Now = World->GetTimeSeconds();
		if (bHeld && UCataclysmBasicAttack::IntervalHasPassed(LastSwing, Now, Interval))
		{
			Player.Refill();
			if (UCataclysmBasicAttack::Swing(Player.System))
			{
				LastSwing = Now;
				++Swings;
			}
		}
		Readings.Add(Player.Walk());
		World->GetTimerManager().Tick(Frame);
		Readings.Add(Player.Walk());
		return Now;
	};

	// HELD, until the fourth swing has started: the three gaps between four swings are read. The fourth swing's own
	// time is read after the hold ends, below.
	TArray<float> Readings;
	while (Swings < SwingsHeld)
	{
		Readings.Reset();
		const float Now = StepFrame(/*bHeld=*/true, Readings);
		if (Swings == 0)
		{
			continue;
		}
		for (const float Read : Readings)
		{
			if (!FMath::IsNearlyEqual(Read, Slowed, 0.01f))
			{
				++WholeFramesWhileHeld;
				if (FirstWholeWhileHeld < 0.0f)
				{
					FirstWholeWhileHeld = Now;
				}
			}
		}
		if (Now > 10.0f)
		{
			break; // A hold that never reaches four swings is reported by the set-up check below, not run for ever.
		}
	}
	TestEqual(TEXT("set-up: the hold swung four times"), Swings, SwingsHeld);
	TestEqual(FString::Printf(TEXT("**while held, no reading of the walking speed is whole between swings** (the "
								   "first whole one at %.3f s)"), FirstWholeWhileHeld),
			  WholeFramesWhileHeld, 0);

	// LET GO. Slowed through the last swing's time and the grace, less a frame and a half either way for the frame on
	// which the timer falls due; whole from a frame and a half past the grace onward.
	const float SlowedUntil = LastSwing + Interval + Grace - 1.5f * Frame;
	const float WholeFrom = LastSwing + Interval + Grace + 1.5f * Frame;
	int32 WholeTooEarly = 0;
	int32 SlowedTooLate = 0;
	while (World->GetTimeSeconds() < LastSwing + Interval + Grace + 0.2f)
	{
		Readings.Reset();
		const float Now = StepFrame(/*bHeld=*/false, Readings);
		for (const float Read : Readings)
		{
			if (Now <= SlowedUntil && !FMath::IsNearlyEqual(Read, Slowed, 0.01f))
			{
				++WholeTooEarly;
			}
			if (Now >= WholeFrom && !FMath::IsNearlyEqual(Read, Before, 0.01f))
			{
				++SlowedTooLate;
			}
		}
	}
	TestEqual(TEXT("**let go, the speed stays slowed through the last swing's time and the grace**"), WholeTooEarly,
			  0);
	TestEqual(TEXT("**and is whole once the last swing and the grace are over**"), SlowedTooLate, 0);
	TestEqual(TEXT("set-up: no swing was made after the hold ended"), Swings, SwingsHeld);
	TestEqual(TEXT("set-up: the granted strike was still the only basic attack at the end"),
			  BasicAttackSpecsOf(Player.System).Num(), 1);
	TestFalse(TEXT("and nothing is counted as slowing the player"), Player.System->IsSlowedBySkillUse());
	return true;
}

#endif // WITH_AUTOMATION_TESTS
