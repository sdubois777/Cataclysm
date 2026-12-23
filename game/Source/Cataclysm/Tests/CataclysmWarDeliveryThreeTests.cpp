// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmClassResourceAttributeSet.h"
#include "AbilitySystem/CataclysmGroundZone.h"
#include "AbilitySystem/CataclysmMinion.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmSkillShape.h"
#include "AbilitySystem/CataclysmSkillSlots.h"
#include "AbilitySystem/CataclysmSkillTemplate.h"
#include "AbilitySystem/CataclysmSkillTemplates.h"
#include "AbilitySystem/CataclysmStatPipeline.h"
#include "AbilitySystem/CataclysmTargeting.h"
#include "AbilitySystem/CataclysmTeams.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "Engine/TargetPoint.h"
#include "Engine/World.h"
#include "GameFramework/Controller.h"
#include "GameFramework/PlayerController.h"
#include "Misc/ScopeExit.h"
#include "Player/CataclysmPlayerState.h"
#include "Tests/CataclysmTestWorld.h"

/**
 * The third batch of War skill enchantments that change how a skill is delivered, accepted by the coordinating session
 * on 2026-12-19 (code only: no item rolls them until the design workbook's rows are written):
 *
 * - WAR-DAG-M-6, "Your Vanishing Trap leaves a blade trap beside every enemy you passed, up to 4, not only at your
 *   start". `movement_traps_beside_passed_enemies`.
 * - WAR-SPR-U-6, "Pressing Iron Fortress again while it stands picks up its ballistas and sets them down where you
 *   stand, at full health; its traps stay where they are" (reworded 2026-12-19 to keep the owner's rule that traps never
 *   move). `deployable_press_again_recalls`.
 * - WAR-AXE-P-6, "Battle Rage can be used again while it runs: doing so ends it with one axe blow on the nearest enemy
 *   within 4 metres, dealing 25% weapon damage for each second the rage had left". `buff_press_again_blow_percent_per_second`.
 * - WAR-GAX-U-5, "Your Annihilator's final hit lands on every enemy the spin struck, wherever it is within 10 metres, not
 *   only those still beside you". `strike_final_hit_reaches_struck_metres`.
 * - WAR-XB-P-4, "Your Suppressing Fire sweeps forward 8 metres over its 4 seconds". `ground_sweeps_forward_metres`.
 *
 * All under `Cataclysm.WarDeliveryThree.`. EACH SKILL IS ITS WEAPON SKILLS CELL AND TAG CELL, VERBATIM, and each row is
 * scoped by the skill's weapon, element and slot, as the workbook's row will be. The helpers are
 * `CataclysmWarDeathDeliveryTwoTests.cpp`'s, in a namespace of this file's own, since a unity build joins .cpp files.
 */
namespace CataclysmWarDeliveryThreeTest
{
	constexpr float M = 100.0f;
	constexpr float Health = 100000.0f;
	constexpr float LaneApart = 80.0f * M;

	constexpr const TCHAR* VanishingTrapCell =
		TEXT("Mode=Blink; Range=12; LeavesTrapAtDeparture=1; DepartureTrapNeedsEnemyWithin=1.5; TrapBlastRadius=1; "
			 "TriggerRadius=1.5; ArmingSeconds=0; TrapLifeSeconds=4; TrapStrikesEach=1; TrapAilment=Bleed");
	constexpr const TCHAR* VanishingTrapTags =
		TEXT("Item.Weapon.Dagger, Element.War, Keyword.DoT.Bleed, Type.Trap, Slot.Movement");
	constexpr const TCHAR* VanishingTrapRowTags = TEXT("Item.Weapon.Dagger, Element.War, Slot.Movement");

	constexpr const TCHAR* IronFortressCell =
		TEXT("Minions=Ballista:2, SpikeTrap:3; RingRadius=2.5; FervourReserve=20; TrapFervourReserve=5; "
			 "HealthPercent=150");
	constexpr const TCHAR* IronFortressTags = TEXT("Item.Weapon.Spear, Element.War, Type.Deployable, Type.Minion, "
												   "Stat.Offense.Global, Keyword.CC, Type.Trap, Slot.Ultimate");
	constexpr const TCHAR* IronFortressRowTags = TEXT("Item.Weapon.Spear, Element.War, Slot.Ultimate");

	constexpr const TCHAR* BattleRageCell =
		TEXT("Duration=8; Grants=damage:increased:15,attack_speed:increased:20; KillRefreshesDuration=1");
	constexpr const TCHAR* BattleRageTags = TEXT("Item.Weapon.Axe, Element.War, Stat.Offense.Global, Stat.Offense.Speed, "
												 "Trigger.OnKill, Type.Buff, Slot.Support");
	constexpr const TCHAR* BattleRageRowTags = TEXT("Item.Weapon.Axe, Element.War, Slot.Support");

	constexpr const TCHAR* AnnihilatorCell =
		TEXT("Radius=3.5; Angle=360; Duration=3; Interval=0.5; Ailment=Bleed; FinalHitPercent=300; ArmourRemoved=5; "
			 "ArmourRemovedDuration=6; ArmourRemovedCap=0");
	constexpr const TCHAR* AnnihilatorTags = TEXT("Item.Weapon.Greataxe, Element.War, Type.AOE.PointBlank, Type.Channel, "
												  "Keyword.DoT.Bleed, Stat.Defense.Armor, Type.Melee, Slot.Ultimate");
	constexpr const TCHAR* AnnihilatorRowTags = TEXT("Item.Weapon.Greataxe, Element.War, Slot.Ultimate");

	constexpr const TCHAR* SuppressingFireCell = TEXT("Range=12; Radius=5; Speed=0; GroundRadius=5; GroundDuration=4; "
													  "GroundPercent=25; Effect=Cripple; EffectMagnitude=40");
	constexpr const TCHAR* SuppressingFireTags = TEXT("Item.Weapon.Crossbow, Element.War, Type.AOE.Persistent, Keyword.CC, "
													  "Stat.Offense.Global, Type.Ranged, Type.Projectile, Slot.Support");
	constexpr const TCHAR* SuppressingFireRowTags = TEXT("Item.Weapon.Crossbow, Element.War, Slot.Support");

	/** One flat stat line a body carries, scoped by a tag cell. */
	struct FRow
	{
		const TCHAR* Stat;
		float Value;
		const TCHAR* Tags;
	};

	UCataclysmAbilitySystemComponent* SystemOf(const AActor* Actor)
	{
		return Cast<UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(Actor));
	}

	/**
	 * A character on `Team`'s side at `Where`, facing +X, with `Health`, 100 attack damage for the user and a mana pool.
	 * THE USER'S OWN BRAIN STOPPED, as batch 2's tests found it must be: its brain would strike the enemy beside it while
	 * the clock runs (`ACataclysmEnemyController::OnUnPossess` clears its timer). Every enemy's brain is stopped too, so
	 * no blow lands that no skill dealt.
	 */
	ACataclysmEnemyCharacter* BodyAt(UWorld* World, const FVector& Where, ECataclysmTeam Team)
	{
		FActorSpawnParameters Spawn;
		Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		ACataclysmEnemyCharacter* Made = World->SpawnActor<ACataclysmEnemyCharacter>(
			ACataclysmEnemyCharacter::StaticClass(), Where, FRotator::ZeroRotator, Spawn);
		if (Made)
		{
			Made->SetGenericTeamId(UCataclysmTeams::IdFor(Team));
			Made->SetHealth(Health);
			Made->SetAttackDamage(Team == ECataclysmTeam::Players ? 100.0f : 0.0f);
			if (AController* Brain = Made->GetController())
			{
				Brain->UnPossess();
			}
			if (UAbilitySystemComponent* System = Made->GetAbilitySystemComponent())
			{
				System->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetMaxManaAttribute(), 1000.0f);
				System->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetManaAttribute(), 1000.0f);
			}
		}
		return Made;
	}

	ACataclysmEnemyCharacter* UserAt(UWorld* World, const FVector& Where)
	{
		return BodyAt(World, Where, ECataclysmTeam::Players);
	}

	ACataclysmEnemyCharacter* EnemyAt(UWorld* World, const FVector& Where)
	{
		return BodyAt(World, Where, ECataclysmTeam::Monsters);
	}

	/** What `Actor` has lost: its maximum health less its health. */
	float LostBy(const AActor* Actor)
	{
		const UAbilitySystemComponent* System = UCataclysmTargeting::AbilitySystemOf(Actor);
		return System ? System->GetNumericAttribute(UCataclysmVitalAttributeSet::GetMaxHealthAttribute())
				- System->GetNumericAttribute(UCataclysmVitalAttributeSet::GetHealthAttribute())
					  : -1.0f;
	}

	float HealthOf(const AActor* Actor)
	{
		const UAbilitySystemComponent* System = UCataclysmTargeting::AbilitySystemOf(Actor);
		return System ? System->GetNumericAttribute(UCataclysmVitalAttributeSet::GetHealthAttribute()) : -1.0f;
	}

	float MaxHealthOf(const AActor* Actor)
	{
		const UAbilitySystemComponent* System = UCataclysmTargeting::AbilitySystemOf(Actor);
		return System ? System->GetNumericAttribute(UCataclysmVitalAttributeSet::GetMaxHealthAttribute()) : -1.0f;
	}

	float Apart(const AActor* Actor, const FVector& Where)
	{
		return Actor ? static_cast<float>(FVector::Dist2D(Actor->GetActorLocation(), Where)) : -1.0f;
	}

	/** Every row in `Rows` on `Who`, at once, since setting the inputs replaces what was set before. No base. */
	void Carry(const AActor* Who, std::initializer_list<FRow> Rows)
	{
		UCataclysmAbilitySystemComponent* System = SystemOf(Who);
		if (!System)
		{
			return;
		}
		TMap<FName, FCataclysmStatInputs> Inputs;
		for (const FRow& Each : Rows)
		{
			FCataclysmStatModifier Row;
			Row.Bucket = ECataclysmStatBucket::Flat;
			Row.Source = ECataclysmModifierSource::Enchantment;
			Row.Value = Each.Value;
			Row.RequiredTags = UCataclysmSkillShapes::TagsFromCell(Each.Tags);
			FCataclysmStatInputs& Line = Inputs.FindOrAdd(FName(Each.Stat));
			Line.Base = 0.0f;
			Line.Modifiers.Add(Row);
		}
		System->SetStatInputs(MoveTemp(Inputs));
	}

	/** A skill of class `T` on `Who` in `Slot`, given this cell, these tags, this name and this percent, or null. */
	template <typename T>
	T* Grant(const AActor* Who, ECataclysmAbilitySlot Slot, const TCHAR* Cell, const TCHAR* Tags, const TCHAR* Name,
			 float DamagePercent = 100.0f)
	{
		UCataclysmAbilitySystemComponent* System = SystemOf(Who);
		if (!System)
		{
			return nullptr;
		}
		const FGameplayAbilitySpecHandle Handle =
			System->GiveAbilityInSlot(T::StaticClass(), Slot, /*Level=*/1, const_cast<AActor*>(Who));
		FGameplayAbilitySpec* Spec = Handle.IsValid() ? System->FindAbilitySpecFromHandle(Handle) : nullptr;
		T* Granted = Spec ? Cast<T>(Spec->GetPrimaryInstance()) : nullptr;
		if (Granted)
		{
			Granted->SkillName = Name;
			Granted->Params = UCataclysmSkillShapes::ParseParams(Cell);
			Granted->SkillTags = UCataclysmSkillShapes::TagsFromCell(Tags);
			Granted->DamagePercentOverride = DamagePercent;
			// AN ULTIMATE COSTS 50 FERVOUR, which these bodies have none of; the cost is not what these tests are about.
			Granted->FervourCostOverride = 0.0f;
		}
		return Granted;
	}

	bool Use(const AActor* Who, const UGameplayAbility* Skill)
	{
		UCataclysmAbilitySystemComponent* System = SystemOf(Who);
		return System && Skill && System->TryActivateAbility(Skill->GetCurrentAbilitySpecHandle());
	}

	/** Use `Skill` aimed at `Point`, through an `ATargetPoint` set as its `ClickedTarget`. */
	bool UseAimedAt(const AActor* Who, UCataclysmSkillTemplate* Skill, const FVector& Point)
	{
		UWorld* World = Who ? Who->GetWorld() : nullptr;
		ATargetPoint* There = World ? World->SpawnActor<ATargetPoint>(Point, FRotator::ZeroRotator) : nullptr;
		if (!Skill || !There)
		{
			return false;
		}
		Skill->ClickedTarget = There;
		return Use(Who, Skill);
	}

	/**
	 * The key let go and pressed again while `Skill` runs, the path a second key press takes
	 * (`CataclysmDeathDeliveryTests.cpp`'s `PressAgain`, and `Cataclysm.Skills.PressingAnAuraAgainSwitchesItOff`).
	 */
	void PressAgain(const AActor* Who, const UGameplayAbility* Skill)
	{
		UCataclysmAbilitySystemComponent* System = SystemOf(Who);
		FGameplayAbilitySpec* Spec =
			System && Skill ? System->FindAbilitySpecFromHandle(Skill->GetCurrentAbilitySpecHandle()) : nullptr;
		if (Spec)
		{
			System->AbilitySpecInputReleased(*Spec);
			System->AbilitySpecInputPressed(*Spec);
		}
	}

	/** The key pressed while `Skill` runs, NOT let go first: another frame of a held key. */
	void PressHeld(const AActor* Who, const UGameplayAbility* Skill)
	{
		UCataclysmAbilitySystemComponent* System = SystemOf(Who);
		FGameplayAbilitySpec* Spec =
			System && Skill ? System->FindAbilitySpecFromHandle(Skill->GetCurrentAbilitySpecHandle()) : nullptr;
		if (Spec)
		{
			System->AbilitySpecInputPressed(*Spec);
		}
	}

	/** The seconds left on the cooldown kept under `Slot`'s tag on `Who`, or nought for none. */
	float CooldownLeft(const AActor* Who, ECataclysmAbilitySlot Slot)
	{
		const UCataclysmAbilitySystemComponent* System = SystemOf(Who);
		const FGameplayTag Tag = UCataclysmSkillSlots::CooldownTag(Slot);
		if (!System || !Tag.IsValid())
		{
			return 0.0f;
		}
		float Longest = 0.0f;
		for (const TPair<float, float>& Wait : System->GetActiveEffectsTimeRemainingAndDuration(
				 FGameplayEffectQuery::MakeQuery_MatchAnyOwningTags(FGameplayTagContainer(Tag))))
		{
			Longest = FMath::Max(Longest, Wait.Key);
		}
		return Longest;
	}

	/** Run the clock in twentieths of a second until `Done` answers true, for at most `Seconds`. */
	template <typename F>
	bool RunUntil(UWorld* World, F Done, float Seconds = 2.0f)
	{
		for (float Spent = 0.0f; Spent < Seconds; Spent += 0.05f)
		{
			if (Done())
			{
				return true;
			}
			CataclysmTestWorld::RunClock(World, 0.05f);
		}
		return Done();
	}

	/**
	 * A possessed player character with a player state, a mana pool and a class resource pool of 200, at `Where`: what
	 * a War machine needs to be placed (`CataclysmWarVowsV5gTests.cpp`'s `FWarVowsV5gPlayer`).
	 */
	struct FPlayer
	{
		FPlayer(UWorld* World, const FVector& Where)
		{
			ACataclysmPlayerState* State = World->SpawnActor<ACataclysmPlayerState>();
			APlayerController* Controller = World->SpawnActor<APlayerController>();
			Character = World->SpawnActor<ACataclysmPlayerCharacter>(Where, FRotator::ZeroRotator);
			if (!State || !Controller || !Character)
			{
				return;
			}
			Controller->SetPlayerState(State);
			Controller->Possess(Character);
			System = State->GetCataclysmAbilitySystemComponent();
			if (System)
			{
				System->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetMaxManaAttribute(), 1000.0f);
				System->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetManaAttribute(), 1000.0f);
				System->SetNumericAttributeBase(UCataclysmClassResourceAttributeSet::GetMaxClassResourceAttribute(),
												200.0f);
				System->SetNumericAttributeBase(UCataclysmClassResourceAttributeSet::GetClassResourceAttribute(), 200.0f);
			}
		}

		bool IsUsable() const { return Character && System; }

		ACataclysmPlayerCharacter* Character = nullptr;
		UCataclysmAbilitySystemComponent* System = nullptr;
	};
}

// ==========================================================================
// Vanishing Trap: WAR-DAG-M-6
// ==========================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmVanishingTrapBesidePassedTest,
	"Cataclysm.WarDeliveryThree.VanishingTrapLeavesATrapBesideEachEnemyItPassedUpToFour",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Vanishing Trap aimed 10 m ahead. LANE 0, the row (4): three enemies within 1.5 m of the line, at 2, 5 and 8 m, and a
 * fourth 4 m off it. The trap at the start is left as ever, and one beside each of the three, nearest the start first,
 * each where its enemy stands; none beside the one off the line. Each trap, stepped, is set off by its enemy and strikes
 * it (the trap ruling of 2026-12-05: no record shared between traps set off one at a time), so each of the three loses
 * health and the one off the line loses none. LANE 1, the row and five enemies on the line, at 1.5 m apart from 2 m: four
 * traps beside, and the farthest enemy has none. LANE 2, CONTROL, no row, lane 0's bodies: the trap at the start only.
 */
bool FCataclysmVanishingTrapBesidePassedTest::RunTest(const FString&)
{
	using namespace CataclysmWarDeliveryThreeTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	TArray<UCataclysmMovementSkill*> Skills;
	TArray<TArray<ACataclysmEnemyCharacter*>> Passed;
	TArray<ACataclysmEnemyCharacter*> OffTheLine;
	for (int32 Lane = 0; Lane < 3; ++Lane)
	{
		const FVector Origin(0.0f, LaneApart * Lane, 0.0f);
		ACataclysmEnemyCharacter* User = UserAt(World, Origin);
		TArray<ACataclysmEnemyCharacter*> OnTheLine;
		if (Lane == 1)
		{
			for (int32 Index = 0; Index < 5; ++Index)
			{
				OnTheLine.Add(EnemyAt(World, Origin + FVector((2.0f + 1.5f * Index) * M, 0.5f * M, 0.0f)));
			}
		}
		else
		{
			OnTheLine.Add(EnemyAt(World, Origin + FVector(2.0f * M, 0.5f * M, 0.0f)));
			OnTheLine.Add(EnemyAt(World, Origin + FVector(5.0f * M, -1.0f * M, 0.0f)));
			OnTheLine.Add(EnemyAt(World, Origin + FVector(8.0f * M, 1.0f * M, 0.0f)));
		}
		ACataclysmEnemyCharacter* Off = EnemyAt(World, Origin + FVector(5.0f * M, 4.0f * M, 0.0f));
		if (!TestTrue(TEXT("set-up: a user and the enemies"), User && Off && !OnTheLine.Contains(nullptr)))
		{
			return false;
		}
		if (Lane != 2)
		{
			Carry(User, {{UCataclysmMovementSkill::MovementTrapsBesidePassedEnemiesStat, 4.0f, VanishingTrapRowTags}});
		}
		UCataclysmMovementSkill* Skill = Grant<UCataclysmMovementSkill>(
			User, ECataclysmAbilitySlot::Movement, VanishingTrapCell, VanishingTrapTags, TEXT("Vanishing Trap"));
		if (!TestNotNull(TEXT("set-up: Vanishing Trap"), Skill)
			|| !TestTrue(TEXT("set-up: it is used"), UseAimedAt(User, Skill, Origin + FVector(10.0f * M, 0.0f, 0.0f))))
		{
			return false;
		}
		TestNotNull(TEXT("the trap at the start is left, as ever"), Skill->DepartureTrapLeft.Get());
		Skills.Add(Skill);
		Passed.Add(OnTheLine);
		OffTheLine.Add(Off);
	}

	// LANE 0: ONE BESIDE EACH OF THE THREE, IN ORDER, WHERE EACH STANDS.
	TestEqual(TEXT("LANE 0: three traps beside the three enemies passed"), Skills[0]->TrapsLeftBesidePassed.Num(), 3);
	for (int32 Index = 0; Index < FMath::Min(3, Skills[0]->TrapsLeftBesidePassed.Num()); ++Index)
	{
		const ACataclysmMinion* Trap = Skills[0]->TrapsLeftBesidePassed[Index];
		TestTrue(FString::Printf(TEXT("LANE 0: trap %d stands where enemy %d stands, nearest the start first (%.1f cm)"),
								 Index, Index, Apart(Trap, Passed[0][Index]->GetActorLocation())),
				 Trap && Apart(Trap, Passed[0][Index]->GetActorLocation()) < 1.0f);
		TestTrue(TEXT("LANE 0: and none stands beside the enemy off the line"),
				 Trap && Apart(Trap, OffTheLine[0]->GetActorLocation()) > 3.0f * M);
	}
	// LANE 1: FOUR OF FIVE.
	TestEqual(TEXT("LANE 1: five passed, four traps beside them"), Skills[1]->TrapsLeftBesidePassed.Num(), 4);
	bool bFarthestHasOne = false;
	for (const TObjectPtr<ACataclysmMinion>& Trap : Skills[1]->TrapsLeftBesidePassed)
	{
		bFarthestHasOne |= Apart(Trap, Passed[1][4]->GetActorLocation()) < 1.0f;
	}
	TestFalse(TEXT("LANE 1: the farthest of the five has none"), bFarthestHasOne);
	// LANE 2: CONTROL.
	TestEqual(TEXT("LANE 2, CONTROL: no row, no trap beside any enemy"), Skills[2]->TrapsLeftBesidePassed.Num(), 0);

	// EACH TRAP AN ENEMY SETS OFF STRIKES IT. A trap looks for what sets it off in its own step, which a test world does
	// not run, so each is stepped by hand, as `Cataclysm.WarSkills.`'s trap tests do; the control's start trap too.
	for (const TObjectPtr<ACataclysmMinion>& Trap : Skills[0]->TrapsLeftBesidePassed)
	{
		if (IsValid(Trap))
		{
			Trap->StepSkillTrap();
		}
	}
	for (int32 Lane : {0, 2})
	{
		if (ACataclysmMinion* Start = Skills[Lane]->DepartureTrapLeft.Get())
		{
			Start->StepSkillTrap();
		}
	}
	for (int32 Index = 0; Index < 3; ++Index)
	{
		AddInfo(FString::Printf(TEXT("LANE 0: enemy %d lost %.1f; LANE 2 (control): %.1f"), Index,
								LostBy(Passed[0][Index]), LostBy(Passed[2][Index])));
		TestTrue(FString::Printf(TEXT("LANE 0: the trap beside enemy %d struck it"), Index),
				 LostBy(Passed[0][Index]) > 0.0f);
	}
	TestEqual(TEXT("LANE 0: the enemy off the line is struck by nothing"), LostBy(OffTheLine[0]), 0.0f, 0.001f);
	TestEqual(TEXT("LANE 2, CONTROL: the enemy at 5 m, beside no trap, is struck by nothing"), LostBy(Passed[2][1]),
			  0.0f, 0.001f);
	return true;
}

// ==========================================================================
// Iron Fortress: WAR-SPR-U-6
// ==========================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmIronFortressPressAgainTest,
	"Cataclysm.WarDeliveryThree.IronFortressPressedAgainSetsItsBallistasDownAtFullHealthAndLeavesItsTraps",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Iron Fortress placed round the player with a cooldown of 5 s, and the player then stands 10 m north. LANE 0, the
 * row: the use is still running; one ballista is brought to half its health; the key is let go and pressed: both
 * ballistas stand on a 1.5 m ring round the player at full health, the three spike traps stand where they were, the
 * same five things stand, and the cooldown left is what it was. Once the cooldown is ready the use ends. LANE 1, the
 * row, one ballista destroyed first: the press sets down the one left and replaces nothing: four things stand. LANE 2,
 * CONTROL, no row: the use ended as it placed, so a press reaches nothing and the ballistas stay. LANE 3, the row, the
 * key pressed without being let go (another frame of the press that placed them): nothing moves.
 */
bool FCataclysmIronFortressPressAgainTest::RunTest(const FString&)
{
	using namespace CataclysmWarDeliveryThreeTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	for (int32 Lane = 0; Lane < 4; ++Lane)
	{
		const bool bRow = Lane != 2;
		const FVector Origin(0.0f, LaneApart * Lane, 0.0f);
		FPlayer Player(World, Origin);
		if (!TestTrue(FString::Printf(TEXT("LANE %d set-up: a possessed player"), Lane), Player.IsUsable()))
		{
			return false;
		}
		if (bRow)
		{
			Carry(Player.Character, {{UCataclysmDeployableSkill::DeployablePressAgainRecallsStat, 1.0f,
									  IronFortressRowTags}});
		}
		UCataclysmDeployableSkill* Skill = Grant<UCataclysmDeployableSkill>(
			Player.Character, ECataclysmAbilitySlot::Ultimate, IronFortressCell, IronFortressTags, TEXT("Iron Fortress"));
		if (!TestNotNull(TEXT("set-up: Iron Fortress"), Skill))
		{
			return false;
		}
		Skill->CooldownOverride = 5.0f;
		if (!TestTrue(FString::Printf(TEXT("LANE %d set-up: it is used"), Lane), Use(Player.Character, Skill)))
		{
			return false;
		}
		TArray<ACataclysmMinion*> Ballistas;
		TArray<ACataclysmMinion*> Traps;
		for (const TObjectPtr<ACataclysmMinion>& Placed : Skill->Deployed)
		{
			(Placed && Placed->IsGadget() ? Ballistas : Traps).Add(Placed);
		}
		if (!TestEqual(FString::Printf(TEXT("LANE %d set-up: two ballistas"), Lane), Ballistas.Num(), 2)
			|| !TestEqual(FString::Printf(TEXT("LANE %d set-up: three spike traps"), Lane), Traps.Num(), 3))
		{
			return false;
		}
		TArray<FVector> TrapsStood;
		for (const ACataclysmMinion* Trap : Traps)
		{
			TrapsStood.Add(Trap->GetActorLocation());
		}
		const TArray<FVector> BallistasStood = {Ballistas[0]->GetActorLocation(), Ballistas[1]->GetActorLocation()};
		const FVector Stands = Origin + FVector(0.0f, 10.0f * M, 0.0f);
		Player.Character->SetActorLocation(Stands, /*bSweep=*/false, nullptr, ETeleportType::TeleportPhysics);
		if (UAbilitySystemComponent* Its = UCataclysmTargeting::AbilitySystemOf(Ballistas[0]))
		{
			Its->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetHealthAttribute(), MaxHealthOf(Ballistas[0]) / 2.0f);
		}
		if (Lane == 1)
		{
			Ballistas[1]->Destroy();
		}

		TestEqual(FString::Printf(TEXT("LANE %d: the use is %s"), Lane,
								  bRow ? TEXT("still running, so a press reaches it") : TEXT("ended as it placed")),
				  Skill->IsActive(), bRow);
		const float CooldownBefore = CooldownLeft(Player.Character, ECataclysmAbilitySlot::Ultimate);
		if (Lane == 3)
		{
			PressHeld(Player.Character, Skill);
		}
		else
		{
			PressAgain(Player.Character, Skill);
		}
		const float CooldownAfter = CooldownLeft(Player.Character, ECataclysmAbilitySlot::Ultimate);
		AddInfo(FString::Printf(TEXT("LANE %d: %d recalled; cooldown %.3f s before the press and %.3f s after; %d stand"),
								Lane, Skill->GadgetsRecalledByThePress, CooldownBefore, CooldownAfter,
								Skill->LivingDeployedCount()));
		TestTrue(FString::Printf(TEXT("LANE %d: a cooldown runs"), Lane), CooldownBefore > 4.0f);
		TestEqual(FString::Printf(TEXT("LANE %d: and the press leaves it as it was"), Lane), CooldownAfter,
				  CooldownBefore, 0.001f);
		for (int32 Index = 0; Index < Traps.Num(); ++Index)
		{
			TestTrue(FString::Printf(TEXT("LANE %d: spike trap %d stays where it stood"), Lane, Index),
					 IsValid(Traps[Index]) && Apart(Traps[Index], TrapsStood[Index]) < 1.0f);
		}

		if (Lane == 0)
		{
			TestEqual(TEXT("LANE 0: both ballistas are picked up"), Skill->GadgetsRecalledByThePress, 2);
			for (int32 Index = 0; Index < 2; ++Index)
			{
				TestEqual(FString::Printf(TEXT("LANE 0: ballista %d is set down 1.5 m from where the player stands"), Index),
						  Apart(Ballistas[Index], Stands), 150.0f, 1.0f);
				TestEqual(FString::Printf(TEXT("LANE 0: ballista %d is at full health"), Index), HealthOf(Ballistas[Index]),
						  MaxHealthOf(Ballistas[Index]), 0.01f);
			}
			TestEqual(TEXT("LANE 0: the same five things stand"), Skill->LivingDeployedCount(), 5);
			TestTrue(TEXT("LANE 0: the use goes on after the press"), Skill->IsActive());
			TestTrue(TEXT("LANE 0: and ends once the cooldown is ready"),
					 RunUntil(World, [Skill]() { return !Skill->IsActive(); }, 6.0f));
		}
		else if (Lane == 1)
		{
			TestEqual(TEXT("LANE 1: the one ballista left is picked up"), Skill->GadgetsRecalledByThePress, 1);
			TestEqual(TEXT("LANE 1: it is set down 1.5 m from the player"), Apart(Ballistas[0], Stands), 150.0f, 1.0f);
			TestEqual(TEXT("LANE 1: nothing destroyed is replaced: four things stand"), Skill->LivingDeployedCount(), 4);
		}
		else
		{
			TestEqual(FString::Printf(TEXT("LANE %d: nothing is picked up"), Lane), Skill->GadgetsRecalledByThePress, 0);
			for (int32 Index = 0; Index < 2; ++Index)
			{
				TestTrue(FString::Printf(TEXT("LANE %d: ballista %d stays where it stood"), Lane, Index),
						 Apart(Ballistas[Index], BallistasStood[Index]) < 1.0f);
			}
			TestTrue(FString::Printf(TEXT("LANE %d: the damaged ballista keeps its loss"), Lane),
					 HealthOf(Ballistas[0]) < MaxHealthOf(Ballistas[0]) - 1.0f);
		}
	}
	return true;
}

// ==========================================================================
// Battle Rage: WAR-AXE-P-6
// ==========================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmBattleRagePressAgainTest,
	"Cataclysm.WarDeliveryThree.BattleRagePressedAgainEndsWithABlowForEachSecondLeft",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Battle Rage (8 s, a cooldown of 24 s) used, and the clock run 3 s. LANE 0, the row (25): an enemy 3 m away and one
 * 6 m away; the key is let go and pressed: the near one is struck for 25% x 5 s left = 125% of weapon damage, under the
 * rage's own 15% increase, as every blow the rage covers is, so at most 143.75 of the user's 100, less any armour
 * (one clock step more, in a test world, whose timers start a step after they are set); the far one is
 * not struck; the rage has ended; the cooldown left is what it was. LANE 1, CONTROL, no row: the press does nothing and
 * the rage goes on. LANE 2, the row, no enemy within 4 m (one at 6 m): the press does nothing and the rage goes on
 * (ruled 2026-12-19). LANE 3, the row, the key pressed without being let go: nothing.
 */
bool FCataclysmBattleRagePressAgainTest::RunTest(const FString&)
{
	using namespace CataclysmWarDeliveryThreeTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	TArray<ACataclysmEnemyCharacter*> Users;
	TArray<UCataclysmSelfBuffSkill*> Skills;
	TArray<ACataclysmEnemyCharacter*> Near;
	TArray<ACataclysmEnemyCharacter*> Far;
	for (int32 Lane = 0; Lane < 4; ++Lane)
	{
		const FVector Origin(0.0f, LaneApart * Lane, 0.0f);
		ACataclysmEnemyCharacter* User = UserAt(World, Origin);
		ACataclysmEnemyCharacter* NearOne =
			Lane == 2 ? nullptr : EnemyAt(World, Origin + FVector(3.0f * M, 0.0f, 0.0f));
		ACataclysmEnemyCharacter* FarOne = EnemyAt(World, Origin + FVector(-6.0f * M, 0.0f, 0.0f));
		if (!TestTrue(TEXT("set-up: a user and the enemies"), User && FarOne && (Lane == 2 || NearOne)))
		{
			return false;
		}
		if (Lane != 1)
		{
			Carry(User, {{UCataclysmSelfBuffSkill::BuffPressAgainBlowPercentPerSecondStat, 25.0f, BattleRageRowTags}});
		}
		UCataclysmSelfBuffSkill* Skill = Grant<UCataclysmSelfBuffSkill>(
			User, ECataclysmAbilitySlot::Support, BattleRageCell, BattleRageTags, TEXT("Battle Rage"), -1.0f);
		if (!TestNotNull(TEXT("set-up: Battle Rage"), Skill))
		{
			return false;
		}
		Skill->CooldownOverride = 24.0f;
		if (!TestTrue(TEXT("set-up: it is used"), Use(User, Skill)))
		{
			return false;
		}
		Users.Add(User);
		Skills.Add(Skill);
		Near.Add(NearOne);
		Far.Add(FarOne);
	}

	CataclysmTestWorld::RunClock(World, 3.0f);
	for (int32 Lane = 0; Lane < 4; ++Lane)
	{
		if (!TestTrue(FString::Printf(TEXT("LANE %d set-up: the rage runs 3 s in"), Lane), Skills[Lane]->IsActive()))
		{
			return false;
		}
		const float CooldownBefore = CooldownLeft(Users[Lane], ECataclysmAbilitySlot::Support);
		if (Lane == 3)
		{
			PressHeld(Users[Lane], Skills[Lane]);
		}
		else
		{
			PressAgain(Users[Lane], Skills[Lane]);
		}
		const float CooldownAfter = CooldownLeft(Users[Lane], ECataclysmAbilitySlot::Support);
		AddInfo(FString::Printf(TEXT("LANE %d: blow %.2f%%; near lost %.2f, far lost %.2f; cooldown %.3f then %.3f"), Lane,
								Skills[Lane]->PressAgainBlowPercent, Near[Lane] ? LostBy(Near[Lane]) : -1.0f,
								LostBy(Far[Lane]), CooldownBefore, CooldownAfter));
		TestTrue(FString::Printf(TEXT("LANE %d: a cooldown runs"), Lane), CooldownBefore > 20.0f);
		TestEqual(FString::Printf(TEXT("LANE %d: and the press leaves it as it was"), Lane), CooldownAfter, CooldownBefore,
				  0.001f);
		TestEqual(FString::Printf(TEXT("LANE %d: the enemy 6 m away is not struck"), Lane), LostBy(Far[Lane]), 0.0f,
				  0.001f);
		if (Lane == 0)
		{
			TestEqual(TEXT("LANE 0: the blow is 25% for each of the 5 seconds left"), Skills[0]->PressAgainBlowPercent,
					  125.0f, 1.5f);
			// AT MOST THE BLOW'S OWN PERCENT UNDER THE RAGE'S 15% INCREASE, and more than half of it, so a share taken by
			// armour still leaves it apart from one second's 25%. Measured against the percent the press recorded, not
			// 125: the rage's timer starts one clock step after it is set, so 5.05 s are left at this press, not 5, and
			// the blow is 126.25% (the first window, 2026-12-19: 145.19 lost, 126.25 x 1.15).
			const float Blow = Skills[0]->PressAgainBlowPercent;
			TestTrue(FString::Printf(TEXT("LANE 0: the enemy 3 m away is struck for that, under the rage's 15%% increase "
										  "(%.2f lost of at most %.2f)"),
									 LostBy(Near[0]), Blow * 1.15f),
					 LostBy(Near[0]) > Blow * 0.5f && LostBy(Near[0]) <= Blow * 1.15f + 0.05f);
			TestEqual(TEXT("LANE 0: the struck one is the near one"), Skills[0]->PressAgainStruck.Get(),
					  static_cast<AActor*>(Near[0]));
			TestFalse(TEXT("LANE 0: and the rage has ended"), Skills[0]->IsActive());
		}
		else
		{
			TestTrue(FString::Printf(TEXT("LANE %d: the rage goes on"), Lane), Skills[Lane]->IsActive());
			TestEqual(FString::Printf(TEXT("LANE %d: no blow is struck"), Lane), Skills[Lane]->PressAgainBlowPercent, 0.0f,
					  0.001f);
			if (Near[Lane])
			{
				TestEqual(FString::Printf(TEXT("LANE %d: the near enemy is not struck"), Lane), LostBy(Near[Lane]), 0.0f,
						  0.001f);
			}
		}
	}
	return true;
}

// ==========================================================================
// Annihilator: WAR-GAX-U-5
// ==========================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmAnnihilatorFinalHitTest,
	"Cataclysm.WarDeliveryThree.AnnihilatorsFinalHitLandsOnEveryEnemyTheSpinStruckWithinTenMetres",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Annihilator used in two lanes at the same instant, so every bleed ticks alike in both. Its first swing strikes N, M
 * and F, each 2 m away; then M is moved 8 m away and F 12 m away, and X stands 8 m away from the start, never struck.
 * LANE 0, the row (10): the final hit lands on M, and on nothing else beyond its reach: M has lost 300 more than in the
 * control, at most, since armour may take a share of it, F and X nothing more. N, struck by every swing and inside the final hit's reach, is struck by the final hit
 * ONCE: it has lost what the control's N has. LANE 1, CONTROL, no row.
 */
bool FCataclysmAnnihilatorFinalHitTest::RunTest(const FString&)
{
	using namespace CataclysmWarDeliveryThreeTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	TArray<UCataclysmStrikeSkill*> Skills;
	TArray<TArray<ACataclysmEnemyCharacter*>> Bodies; // N, M, F, X
	for (int32 Lane = 0; Lane < 2; ++Lane)
	{
		const FVector Origin(0.0f, LaneApart * Lane, 0.0f);
		ACataclysmEnemyCharacter* User = UserAt(World, Origin);
		TArray<ACataclysmEnemyCharacter*> Four = {
			EnemyAt(World, Origin + FVector(2.0f * M, 0.0f, 0.0f)),
			EnemyAt(World, Origin + FVector(-2.0f * M, 0.0f, 0.0f)),
			EnemyAt(World, Origin + FVector(0.0f, 2.0f * M, 0.0f)),
			EnemyAt(World, Origin + FVector(0.0f, -8.0f * M, 0.0f))};
		if (!TestTrue(TEXT("set-up: a user and four enemies"), User && !Four.Contains(nullptr)))
		{
			return false;
		}
		if (Lane == 0)
		{
			Carry(User, {{UCataclysmStrikeSkill::StrikeFinalHitReachesStruckMetresStat, 10.0f, AnnihilatorRowTags}});
		}
		UCataclysmStrikeSkill* Skill = Grant<UCataclysmStrikeSkill>(
			User, ECataclysmAbilitySlot::Ultimate, AnnihilatorCell, AnnihilatorTags, TEXT("Annihilator"));
		if (!TestNotNull(TEXT("set-up: Annihilator"), Skill))
		{
			return false;
		}
		Skills.Add(Skill);
		Bodies.Add(Four);
	}
	// BOTH AT THE SAME INSTANT.
	for (int32 Lane = 0; Lane < 2; ++Lane)
	{
		if (!TestTrue(TEXT("set-up: it is used"), Use(Skills[Lane]->GetAvatarActorFromActorInfo(), Skills[Lane])))
		{
			return false;
		}
	}
	for (int32 Lane = 0; Lane < 2; ++Lane)
	{
		const FVector Origin(0.0f, LaneApart * Lane, 0.0f);
		TestTrue(FString::Printf(TEXT("LANE %d set-up: the first swing struck M and F"), Lane),
				 LostBy(Bodies[Lane][1]) > 0.0f && LostBy(Bodies[Lane][2]) > 0.0f);
		Bodies[Lane][1]->SetActorLocation(Origin + FVector(-8.0f * M, 0.0f, 0.0f));
		Bodies[Lane][2]->SetActorLocation(Origin + FVector(0.0f, 12.0f * M, 0.0f));
	}
	if (!TestTrue(TEXT("both spins end"),
				  RunUntil(World, [&Skills]() { return !Skills[0]->IsActive() && !Skills[1]->IsActive(); }, 5.0f)))
	{
		return false;
	}

	const TCHAR* Names[] = {TEXT("N"), TEXT("M"), TEXT("F"), TEXT("X")};
	for (int32 Index = 0; Index < 4; ++Index)
	{
		AddInfo(FString::Printf(TEXT("%s lost %.2f with the row and %.2f in the control"), Names[Index],
								LostBy(Bodies[0][Index]), LostBy(Bodies[1][Index])));
	}
	TestEqual(TEXT("LANE 0: the final hit reached one enemy beyond its reach"), Skills[0]->FinalHitReachedBeyondItsReach,
			  1);
	TestEqual(TEXT("LANE 1, CONTROL: it reached none"), Skills[1]->FinalHitReachedBeyondItsReach, 0);
	// NO MORE THAN 300: AN ENEMY'S ARMOUR MAY TAKE SOME OF IT, THE SAME IN BOTH LANES. More than half of it, 150, which no
	// blow of the control's lane deals and which tells a final hit from none.
	const float FinalOnM = LostBy(Bodies[0][1]) - LostBy(Bodies[1][1]);
	TestTrue(FString::Printf(TEXT("M, struck and moved 8 m away, takes the 300%% final hit, which the control's M does "
								  "not (%.2f more)"),
							 FinalOnM),
			 FinalOnM > 150.0f && FinalOnM <= 300.5f);
	TestEqual(TEXT("F, struck and moved 12 m away, takes no final hit"), LostBy(Bodies[0][2]), LostBy(Bodies[1][2]),
			  0.5f);
	TestEqual(TEXT("X, never struck, takes no final hit"), LostBy(Bodies[0][3]), 0.0f, 0.001f);
	TestEqual(TEXT("N, struck and still beside the user, takes the final hit once, as in the control"),
			  LostBy(Bodies[0][0]), LostBy(Bodies[1][0]), 0.5f);
	return true;
}

// ==========================================================================
// Suppressing Fire: WAR-XB-P-4
// ==========================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSuppressingFireSweepsTest,
	"Cataclysm.WarDeliveryThree.SuppressingFireSweepsEightMetresForwardOverItsFourSeconds",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Suppressing Fire aimed 6 m east. P stands 7 m past the landing, outside the volley's 5 m and the ground's 5 m. LANE 0,
 * the row (8): the ground travels east, away from the user, at 8 m over its 4 s, 200 cm a second; 2 s on, its centre is
 * 4 m past the landing; by then a sweep has struck P. The patch is moved by its own step, as `Cataclysm.GroundEffect`'s
 * travelling patches are, since a test world does not tick actors. LANE 1, CONTROL, no row: the ground stays and P is
 * never struck.
 */
bool FCataclysmSuppressingFireSweepsTest::RunTest(const FString&)
{
	using namespace CataclysmWarDeliveryThreeTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	TArray<UCataclysmProjectileSkill*> Skills;
	TArray<ACataclysmEnemyCharacter*> Past;
	TArray<FVector> Landings;
	for (int32 Lane = 0; Lane < 2; ++Lane)
	{
		const FVector Origin(0.0f, LaneApart * Lane, 0.0f);
		const FVector Landing = Origin + FVector(6.0f * M, 0.0f, 0.0f);
		ACataclysmEnemyCharacter* User = UserAt(World, Origin);
		ACataclysmEnemyCharacter* P = EnemyAt(World, Landing + FVector(7.0f * M, 0.0f, 0.0f));
		if (!TestTrue(TEXT("set-up: a user and an enemy"), User && P))
		{
			return false;
		}
		if (Lane == 0)
		{
			Carry(User, {{UCataclysmProjectileSkill::GroundSweepsForwardMetresStat, 8.0f, SuppressingFireRowTags}});
		}
		UCataclysmProjectileSkill* Skill = Grant<UCataclysmProjectileSkill>(
			User, ECataclysmAbilitySlot::Support, SuppressingFireCell, SuppressingFireTags, TEXT("Suppressing Fire"));
		if (!TestNotNull(TEXT("set-up: Suppressing Fire"), Skill)
			|| !TestTrue(TEXT("set-up: it is used"), UseAimedAt(User, Skill, Landing)))
		{
			return false;
		}
		TestEqual(FString::Printf(TEXT("LANE %d: the volley does not reach P"), Lane), LostBy(P), 0.0f, 0.001f);
		Skills.Add(Skill);
		Past.Add(P);
		Landings.Add(Landing);
	}

	ACataclysmGroundZone* Patch = Skills[0]->GroundSweptThisUse.Get();
	if (!TestNotNull(TEXT("LANE 0: the ground the volley left travels"), Patch))
	{
		return false;
	}
	TestNull(TEXT("LANE 1, CONTROL: no ground travels"), Skills[1]->GroundSweptThisUse.Get());
	TestEqual(TEXT("LANE 0: at 8 m over its 4 s, 200 cm a second"), Skills[0]->GroundSweepCmPerSecond, 200.0f, 0.5f);

	// TWO SECONDS, IN TENTHS, THE PATCH STEPPED WITH THE CLOCK.
	for (int32 Step = 0; Step < 20; ++Step)
	{
		CataclysmTestWorld::RunClock(World, 0.1f);
		if (IsValid(Patch))
		{
			Patch->TravelStep(0.1f);
		}
	}
	if (!TestTrue(TEXT("LANE 0: the patch lasts 2 s on"), IsValid(Patch)))
	{
		return false;
	}
	const FVector Expected = Landings[0] + FVector(4.0f * M, 0.0f, 0.0f);
	AddInfo(FString::Printf(TEXT("LANE 0: the patch stands %.1f cm from 4 m past the landing; P lost %.2f, the "
								 "control's P %.2f"),
							Apart(Patch, Expected), LostBy(Past[0]), LostBy(Past[1])));
	TestTrue(TEXT("LANE 0: 2 s on, its centre is 4 m past the landing, away from the user"), Apart(Patch, Expected) < 5.0f);
	CataclysmTestWorld::RunClock(World, 0.5f);
	TestTrue(TEXT("LANE 0: a sweep of the travelling ground has struck P"), LostBy(Past[0]) > 0.0f);
	TestEqual(TEXT("LANE 1, CONTROL: the ground stayed, and P is struck by nothing"), LostBy(Past[1]), 0.0f, 0.001f);
	return true;
}

#endif // WITH_AUTOMATION_TESTS
