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
#include "AbilitySystem/CataclysmTriggeredSkill.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "AbilitySystem/CataclysmWeaponSkills.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "Engine/TargetPoint.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Controller.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Misc/ScopeExit.h"
#include "Tests/CataclysmTestWorld.h"
#include "TimerManager.h"

/**
 * The first batch of skill enchantments for skills that had none an item could roll (2026-12-21):
 *
 * - DEM-DAG-P-2, "While Slipstream lasts, every hit you land in the 1 second after a movement skill counts as from
 *   behind". `buff_rear_hits_after_moving_seconds`.
 * - DEM-STF-M-6, "Vesselstep's burning ground follows the creature you traded with for its 4 seconds".
 *   `swap_ground_follows_partner`.
 * - DEM-WHP-U-2, "The Gathering gathers the heap at the aimed point up to 12 meters away instead of at your feet".
 *   `gathers_at_aim_within_metres`.
 * - DEM-WND-S-1, "Madness spreads: every 2 seconds it passes from a mad enemy to one more enemy within 4 meters, up to
 *   3". `debuff_passes_to_more_enemies`.
 * - WAR-SPR-P-1, "Your Phalanx Stance makes every gadget within 10 meters fire at every enemy in its range at once".
 *   `buff_gadgets_volley_metres`.
 * - DTH-SPR-U-2, "Each enemy your Pale Rider kills adds 2 meters to the charge, up to 28 meters".
 *   `charge_extends_per_kill_metres`.
 *
 * All under `Cataclysm.FirstSkillEnchantment.`. EACH SKILL IS ITS WEAPON SKILLS CELL AND TAG CELL, VERBATIM, and each row
 * is scoped by the skill's three tags, as the workbook's row is. EVERY BODY IS A REAL CHARACTER: the user on the players'
 * side, the enemies on the monsters' side. A skill used with no player controller is aimed along its user's facing, which
 * is +X here. The helpers are `CataclysmWarDeathDeliveryTests.cpp`'s, in a namespace of this file's own, since a unity
 * build joins .cpp files.
 */
namespace CataclysmFirstSkillEnchantmentTest
{
	constexpr float M = 100.0f;
	constexpr float Health = 100000.0f;
	constexpr float LaneApart = 80.0f * M;

	/** Slipstream, the Demonic Dagger's support, verbatim. */
	constexpr const TCHAR* SlipstreamCell = TEXT("Duration=8; Requires=RearHit; RefundsCooldown=Movement");
	constexpr const TCHAR* SlipstreamTags =
		TEXT("Item.Weapon.Dagger, Element.Demonic, Type.Buff, Trigger.OnHit, Cooldown.Movement, Slot.Support");
	constexpr const TCHAR* SlipstreamRowTags = TEXT("Item.Weapon.Dagger, Element.Demonic, Slot.Support");

	/** Vesselstep, the Demonic Staff's movement, verbatim. */
	constexpr const TCHAR* VesselstepCell =
		TEXT("Mode=Swap; Range=14; Radius=3; Burn=1; GroundRadius=3; GroundDuration=4; GroundPercent=25.0");
	constexpr const TCHAR* VesselstepTags = TEXT("Item.Weapon.Staff, Element.Demonic, Type.Spell, Keyword.Summon, "
												 "Keyword.DoT.Burn, Type.AOE.PointBlank, Type.AOE.Persistent, Slot.Movement");
	constexpr const TCHAR* VesselstepRowTags = TEXT("Item.Weapon.Staff, Element.Demonic, Slot.Movement");

	/** The Gathering, the Demonic Whip's ultimate, verbatim, and its 350%. */
	constexpr const TCHAR* GatheringCell =
		TEXT("Radius=14; Angle=360; Burn=1; ForcedMovement=Pull, Knockdown; ForcedMovementDuration=2");
	constexpr const TCHAR* GatheringTags = TEXT("Item.Weapon.Whip, Element.Demonic, Type.AOE.PointBlank, Keyword.CC, "
												"Keyword.Stagger, Stat.Offense.Range, Keyword.DoT.Burn, Type.Melee, Slot.Ultimate");
	constexpr const TCHAR* GatheringRowTags = TEXT("Item.Weapon.Whip, Element.Demonic, Slot.Ultimate");

	/** Whisper of Madness, the Demonic Wand's special, verbatim. */
	constexpr const TCHAR* WhisperCell = TEXT("Range=15; MaxTargets=1; EffectDuration=6; Effect=Madness");
	constexpr const TCHAR* WhisperTags = TEXT("Item.Weapon.Wand, Element.Demonic, Type.Spell, Type.Debuff, Keyword.CC, "
											  "Keyword.DoT.Burn, Type.Ranged, Slot.Special");
	constexpr const TCHAR* WhisperRowTags = TEXT("Item.Weapon.Wand, Element.Demonic, Slot.Special");

	/** Phalanx Stance, the War Spear's support, verbatim. */
	constexpr const TCHAR* PhalanxCell = TEXT("Duration=8; Grants=damage_taken:more:-25:when=hit_is_melee_attack; "
											  "AllyRadius=10; AllyGadgetsOnly=1; AllyIncreasedDamage=15; GadgetHealthPercent=20");
	constexpr const TCHAR* PhalanxTags = TEXT("Item.Weapon.Spear, Element.War, Stat.Defense.Melee, Stat.Offense.Global, "
											  "Type.Buff, Slot.Support");
	constexpr const TCHAR* PhalanxRowTags = TEXT("Item.Weapon.Spear, Element.War, Slot.Support");

	/** Pale Rider, the Death Spear's ultimate, verbatim. This file uses it at 300%, its figure until 2026-12-22. */
	constexpr const TCHAR* PaleRiderCell = TEXT("Mode=Charge; Range=14; Duration=1.5; Radius=2.5; Immune=CrowdControl; "
												"Effect=Cripple; EffectMagnitude=50; EffectDuration=4; KillFervour=5");
	constexpr const TCHAR* PaleRiderTags =
		TEXT("Item.Weapon.Spear, Element.Death, Type.Strike, Type.Melee, Keyword.Charge, Type.Debuff, "
			 "Stat.Resource.ClassResource, Trigger.OnKill, Keyword.CC, Slot.Ultimate");
	constexpr const TCHAR* PaleRiderRowTags = TEXT("Item.Weapon.Spear, Element.Death, Slot.Ultimate");

	UCataclysmAbilitySystemComponent* SystemOf(const AActor* Actor)
	{
		return Cast<UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(Actor));
	}

	/**
	 * A character on `Team`'s side at `Where`, facing +X, with this health, 100 attack damage for a user, and mana. ITS
	 * BRAIN'S TIMER STOPPED: a user's brain would strike the enemy beside it while the clock runs, so a blow no skill
	 * dealt would be counted. Not unpossessed, as `CataclysmWarDeliveryThreeTests.cpp` stops one, because Pale Rider's
	 * walk is moved by a movement component, which moves no character without a controller.
	 */
	ACataclysmEnemyCharacter* BodyAt(UWorld* World, const FVector& Where, ECataclysmTeam Team, float HealthOfIt = Health)
	{
		FActorSpawnParameters Spawn;
		Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		ACataclysmEnemyCharacter* Made = World->SpawnActor<ACataclysmEnemyCharacter>(
			ACataclysmEnemyCharacter::StaticClass(), Where, FRotator::ZeroRotator, Spawn);
		if (Made)
		{
			Made->SetGenericTeamId(UCataclysmTeams::IdFor(Team));
			Made->SetHealth(HealthOfIt);
			Made->SetAttackDamage(Team == ECataclysmTeam::Players ? 100.0f : 0.0f);
			if (const AController* Brain = Made->GetController())
			{
				World->GetTimerManager().ClearAllTimersForObject(Brain);
			}
			UAbilitySystemComponent* System = Made->GetAbilitySystemComponent();
			if (System && Team == ECataclysmTeam::Players)
			{
				System->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetMaxManaAttribute(), 1000.0f);
				System->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetManaAttribute(), 1000.0f);
				if (!System->GetSet<UCataclysmClassResourceAttributeSet>())
				{
					System->AddAttributeSetSubobject(NewObject<UCataclysmClassResourceAttributeSet>(Made));
				}
				System->SetNumericAttributeBase(UCataclysmClassResourceAttributeSet::GetMaxClassResourceAttribute(), 150.0f);
				System->SetNumericAttributeBase(UCataclysmClassResourceAttributeSet::GetClassResourceAttribute(), 150.0f);
			}
		}
		return Made;
	}

	ACataclysmEnemyCharacter* UserAt(UWorld* World, const FVector& Where)
	{
		return BodyAt(World, Where, ECataclysmTeam::Players);
	}

	ACataclysmEnemyCharacter* EnemyAt(UWorld* World, const FVector& Where, float HealthOfIt = Health)
	{
		return BodyAt(World, Where, ECataclysmTeam::Monsters, HealthOfIt);
	}

	/** What `Actor` has lost: its maximum health less its health. */
	float LostBy(const AActor* Actor)
	{
		const UAbilitySystemComponent* System = UCataclysmTargeting::AbilitySystemOf(Actor);
		return System ? System->GetNumericAttribute(UCataclysmVitalAttributeSet::GetMaxHealthAttribute())
				- System->GetNumericAttribute(UCataclysmVitalAttributeSet::GetHealthAttribute())
					  : -1.0f;
	}

	float Apart(const AActor* Actor, const FVector& Where)
	{
		return Actor ? static_cast<float>(FVector::Dist2D(Actor->GetActorLocation(), Where)) : -1.0f;
	}

	/** One flat row of `Stat` on `Who`, scoped by a skill's three tags, as a worn enchantment gives it. */
	void Wear(const AActor* Who, const TCHAR* Stat, float Value, const TCHAR* Tags)
	{
		if (UCataclysmAbilitySystemComponent* System = SystemOf(Who))
		{
			FCataclysmStatModifier Row;
			Row.Bucket = ECataclysmStatBucket::Flat;
			Row.Source = ECataclysmModifierSource::Enchantment;
			Row.Value = Value;
			Row.RequiredTags = UCataclysmSkillShapes::TagsFromCell(Tags);
			TMap<FName, FCataclysmStatInputs> Inputs;
			FCataclysmStatInputs& Line = Inputs.FindOrAdd(FName(Stat));
			Line.Base = 0.0f;
			Line.Modifiers.Add(Row);
			System->SetStatInputs(MoveTemp(Inputs));
		}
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
			// AN ULTIMATE COSTS 50 FERVOUR (`game/Data/SkillSlots.csv`); the cost is not what these tests are about.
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

	/** Whether `Actor` carries Madness. */
	bool Mad(const AActor* Actor)
	{
		return UCataclysmSkillEffects::HasTag(Actor, UCataclysmSkillShapes::StatusTagFor(TEXT("Madness")));
	}

	/** The one zone `Owner` left whose middle is within a metre of `Where` along the ground, or null. */
	ACataclysmGroundZone* ZoneNear(UWorld* World, const AActor* Owner, const FVector& Where)
	{
		for (TActorIterator<ACataclysmGroundZone> Zone(World); Zone; ++Zone)
		{
			if (Zone->GetOwner() == Owner && FVector::Dist2D(Zone->GetActorLocation(), Where) < 1.0f * M)
			{
				return *Zone;
			}
		}
		return nullptr;
	}

	/** Run the clock in twentieths of a second until `Struck` has lost health, for at most half a second. */
	bool UntilItIsStruck(UWorld* World, const AActor* Struck)
	{
		for (int32 Beat = 0; Beat < 10 && LostBy(Struck) <= 0.0f; ++Beat)
		{
			CataclysmTestWorld::RunClock(World, 0.05f);
		}
		return LostBy(Struck) > 0.0f;
	}

	/**
	 * A WALKED CHARGE, MOVED BY THE GAME'S OWN ROOT MOTION: the walker's movement component ticked at sixty a second and
	 * the clock run each twentieth, until the use ends or `Seconds` have passed.
	 */
	bool WalkUntilTheUseEnds(UWorld* World, ACharacter* User, const UGameplayAbility* Skill, float Seconds)
	{
		UCharacterMovementComponent* Moves = User ? User->GetCharacterMovement() : nullptr;
		if (!Moves)
		{
			return false;
		}
		const float Sixtieth = 1.0f / 60.0f;
		for (float Spent = 0.0f; Spent < Seconds && Skill->IsActive(); Spent += 3.0f * Sixtieth)
		{
			for (int32 Tick = 0; Tick < 3; ++Tick)
			{
				Moves->TickComponent(Sixtieth, LEVELTICK_All, &Moves->PrimaryComponentTick);
			}
			CataclysmTestWorld::RunClock(World, 3.0f * Sixtieth, 3.0f * Sixtieth);
		}
		return !Skill->IsActive();
	}
}

// ==========================================================================
// Slipstream: DEM-DAG-P-2
// ==========================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSlipstreamAfterAMoveTest,
	"Cataclysm.FirstSkillEnchantment.WhileSlipstreamLastsAHitWithinASecondOfAMoveCountsAsFromBehind",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * An enemy 2 m along +X, turned to face its attacker, so a blow lands on its front. The user raises Slipstream, blinks on
 * the spot in the Movement slot and stabs. LANE 0, with the row: the stab counts as from behind, so Slipstream gives the
 * movement skill back once; 1.1 seconds after the move a hit no longer counts, and within a second of a move with
 * Slipstream ended it does not either. LANE 1, CONTROL, no row: the same stab gives nothing back.
 */
bool FCataclysmSlipstreamAfterAMoveTest::RunTest(const FString&)
{
	using namespace CataclysmFirstSkillEnchantmentTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	for (int32 Lane = 0; Lane < 2; ++Lane)
	{
		const bool bRow = Lane == 0;
		const FVector Origin(0.0f, LaneApart * Lane, 0.0f);
		ACataclysmEnemyCharacter* User = UserAt(World, Origin);
		ACataclysmEnemyCharacter* Facing = EnemyAt(World, Origin + FVector(2.0f * M, 0.0f, 0.0f));
		if (!TestTrue(TEXT("set-up: a user and an enemy"), User && Facing))
		{
			return false;
		}
		Facing->SetActorRotation(FRotator(0.0f, 180.0f, 0.0f));
		if (bRow)
		{
			Wear(User, UCataclysmSelfBuffSkill::BuffRearHitsAfterMovingSecondsStat, 1.0f, SlipstreamRowTags);
		}
		UCataclysmMovementSkill* Step = Grant<UCataclysmMovementSkill>(
			User, ECataclysmAbilitySlot::Movement, TEXT("Mode=Blink; Range=0"), TEXT("Slot.Movement"), TEXT("A step"));
		UCataclysmSelfBuffSkill* Slipstream = Grant<UCataclysmSelfBuffSkill>(
			User, ECataclysmAbilitySlot::Support, SlipstreamCell, SlipstreamTags, TEXT("Slipstream"));
		UCataclysmStrikeSkill* Stab = Grant<UCataclysmStrikeSkill>(
			User, ECataclysmAbilitySlot::Heavy, TEXT("Radius=3; Angle=60; MaxTargets=1"), TEXT("Type.Melee, Slot.Heavy"),
			TEXT("A stab"));
		if (!TestTrue(TEXT("set-up: Slipstream goes up"), Use(User, Slipstream)))
		{
			return false;
		}
		TestFalse(TEXT("set-up: before any move the enemy is not struck from behind"),
				  UCataclysmSkillEffects::IsBehind(User, Facing));
		if (!TestTrue(TEXT("set-up: the move is made"), Use(User, Step))
			|| !TestTrue(TEXT("set-up: and the stab"), Use(User, Stab))
			|| !TestTrue(TEXT("set-up: the stab lands within half a second"), UntilItIsStruck(World, Facing)))
		{
			return false;
		}
		TestEqual(bRow ? TEXT("A HIT ON ITS FACE JUST AFTER A MOVE GIVES THE MOVEMENT SKILL BACK")
					   : TEXT("control: without the row a hit on its face gives nothing back"),
				  Slipstream->CooldownsReturned, bRow ? 1 : 0);
		TestEqual(TEXT("and every question of who struck from behind has the same answer"),
				  UCataclysmSkillEffects::IsBehind(User, Facing), bRow);
		CataclysmTestWorld::RunClock(World, 0.9f - SystemOf(User)->SecondsSinceMovementSkillEnded());
		TestEqual(TEXT("still so 0.9 seconds after the move"), UCataclysmSkillEffects::IsBehind(User, Facing), bRow);
		CataclysmTestWorld::RunClock(World, 0.2f);
		TestTrue(TEXT("set-up: Slipstream still runs"), Slipstream->IsActive());
		TestFalse(TEXT("AND NOT 1.1 SECONDS AFTER IT"), UCataclysmSkillEffects::IsBehind(User, Facing));

		// AND ONLY WHILE SLIPSTREAM LASTS: a fresh move with it ended.
		if (bRow)
		{
			SystemOf(User)->NoteMovementSkillEnded();
			TestTrue(TEXT("set-up: a fresh move, Slipstream running, counts"),
					 UCataclysmSkillEffects::IsBehind(User, Facing));
			SystemOf(User)->CancelAbilityHandle(Slipstream->GetCurrentAbilitySpecHandle());
			TestFalse(TEXT("set-up: Slipstream has ended"), Slipstream->IsActive());
			TestFalse(TEXT("AND NOT ONCE SLIPSTREAM HAS ENDED"), UCataclysmSkillEffects::IsBehind(User, Facing));
		}
	}
	return true;
}

// ==========================================================================
// Vesselstep: DEM-STF-M-6
// ==========================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmVesselstepGroundFollowsTest,
	"Cataclysm.FirstSkillEnchantment.VesselstepsGroundFollowsTheCreatureTradedWithAndBurnsWhereItGoes",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The user trades places with its Imp 8 m along +X. Two patches burn: one where the user stood, where the Imp now is, and
 * one where the user arrived. The Imp is then moved 6 m along +Y, to where an enemy stands, and both patches take one
 * step. LANE 0, with the row: the first patch is under the Imp again and its sweep finds that enemy and hurts it; the
 * second has not moved. When the Imp is gone the patch stays where it last was, even for a user whose persistent areas
 * follow them. LANE 1, CONTROL, no row: neither patch moves and the enemy is not hurt.
 *
 * THEN A TRADE WITH AN IMP 2 M AWAY, inside each other's 3 m patches, where two casts' patches of one skill merge. With the
 * row both patches are there after the trade and the one that follows the Imp goes with it; CONTROL, without the row the
 * two are one patch, as they were before, and it follows nobody.
 */
bool FCataclysmVesselstepGroundFollowsTest::RunTest(const FString&)
{
	using namespace CataclysmFirstSkillEnchantmentTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	for (int32 Lane = 0; Lane < 2; ++Lane)
	{
		const bool bRow = Lane == 0;
		const FVector Origin(0.0f, LaneApart * Lane, 0.0f);
		const FVector Goes = Origin + FVector(0.0f, 6.0f * M, 0.0f);
		ACataclysmEnemyCharacter* User = UserAt(World, Origin);
		if (!TestNotNull(TEXT("set-up: a user"), User))
		{
			return false;
		}
		ACataclysmMinion* Imp = ACataclysmMinion::Spawn(User, Origin + FVector(8.0f * M, 0.0f, 0.0f), /*Lifetime=*/60.0f,
														/*bBurns=*/false);
		ACataclysmEnemyCharacter* There = EnemyAt(World, Goes + FVector(1.0f * M, 0.0f, 0.0f));
		if (!TestTrue(TEXT("set-up: an Imp and an enemy"), Imp && There))
		{
			return false;
		}
		if (bRow)
		{
			Wear(User, UCataclysmMovementSkill::SwapGroundFollowsPartnerStat, 1.0f, VesselstepRowTags);
		}
		UCataclysmMovementSkill* Trade = Grant<UCataclysmMovementSkill>(
			User, ECataclysmAbilitySlot::Movement, VesselstepCell, VesselstepTags, TEXT("Vesselstep"), -1.0f);
		if (!TestTrue(TEXT("set-up: the trade is made"), Use(User, Trade))
			|| !TestTrue(TEXT("set-up: with the Imp"), Trade->SwappedWith == Imp)
			|| !TestTrue(TEXT("set-up: which stands where the user stood"), Apart(Imp, Origin) < 0.5f * M))
		{
			return false;
		}
		ACataclysmGroundZone* Left = ZoneNear(World, User, Origin);
		ACataclysmGroundZone* Arrived = ZoneNear(World, User, User->GetActorLocation());
		if (!TestTrue(TEXT("set-up: a patch burns at both ends of the trade"), Left && Arrived && Left != Arrived))
		{
			return false;
		}
		const FVector ArrivedWas = Arrived->GetActorLocation();
		const float LostBefore = LostBy(There);

		Imp->SetActorLocation(FVector(Goes.X, Goes.Y, Imp->GetActorLocation().Z));
		// `FollowStep` IS WHAT A PATCH'S OWN TICK CALLS, and is public where the tick is not.
		Left->FollowStep(0.05f);
		Arrived->FollowStep(0.05f);
		Left->Sweep();
		AddInfo(FString::Printf(TEXT("VESSELSTEP lane %d: the left patch is %.1f cm from the Imp; its sweep found %d; the "
									 "enemy there lost %.1f"),
								Lane, Apart(Left, Imp->GetActorLocation()), Left->LastSweepCount,
								LostBy(There) - LostBefore));
		TestTrue(TEXT("the patch at the user's arrival does not move"), Apart(Arrived, ArrivedWas) < 1.0f);
		if (bRow)
		{
			TestTrue(TEXT("THE PATCH IT STANDS ON GOES WITH THE CREATURE"), Apart(Left, Goes) < 1.0f);
			TestEqual(TEXT("AND BURNS WHOEVER IS THERE"), Left->LastSweepCount, 1);
			TestTrue(TEXT("who is hurt"), LostBy(There) > LostBefore);
			TestTrue(TEXT("it ticks by itself in play"), Left->IsActorTickEnabled());

			// GONE FROM THE WORLD, and the user's persistent areas follow them ("Your persistent AOE zones follow you as you
			// move at 50% of your movement speed"): a whole second's step would take the patch metres toward the user.
			Imp->Destroy();
			Left->FollowItsOwnerAt(50.0f);
			TestTrue(TEXT("set-up: the user walks, so a patch drawn to them would move"),
					 ACataclysmGroundZone::WalkSpeedOf(User) > 100.0f);
			Left->FollowStep(1.0f);
			TestTrue(TEXT("AND STAYS WHERE IT WAS ONCE THE CREATURE IS GONE"), Apart(Left, Goes) < 1.0f);
		}
		else
		{
			TestTrue(TEXT("control: without the row the patch stays where the user stood"), Apart(Left, Origin) < 1.0f);
			TestEqual(TEXT("control: and finds nobody"), Left->LastSweepCount, 0);
			TestEqual(TEXT("control: the enemy is not hurt"), LostBy(There), LostBefore, 0.01f);
		}
	}

	// A TRADE WITH AN IMP 2 M AWAY.
	for (int32 Lane = 2; Lane < 4; ++Lane)
	{
		const bool bRow = Lane == 2;
		const FVector Origin(0.0f, LaneApart * Lane, 0.0f);
		ACataclysmEnemyCharacter* User = UserAt(World, Origin);
		ACataclysmMinion* Imp = User ? ACataclysmMinion::Spawn(User, Origin + FVector(2.0f * M, 0.0f, 0.0f),
															   /*Lifetime=*/60.0f, /*bBurns=*/false)
									 : nullptr;
		if (!TestTrue(TEXT("set-up: a user and an Imp 2 m away"), User && Imp))
		{
			return false;
		}
		if (bRow)
		{
			Wear(User, UCataclysmMovementSkill::SwapGroundFollowsPartnerStat, 1.0f, VesselstepRowTags);
		}
		UCataclysmMovementSkill* Trade = Grant<UCataclysmMovementSkill>(
			User, ECataclysmAbilitySlot::Movement, VesselstepCell, VesselstepTags, TEXT("Vesselstep"), -1.0f);
		if (!TestTrue(TEXT("set-up: the near trade is made, with the Imp"),
					  Use(User, Trade) && Trade->SwappedWith == Imp))
		{
			return false;
		}
		int32 Patches = 0;
		ACataclysmGroundZone* Following = nullptr;
		for (TActorIterator<ACataclysmGroundZone> Zone(World); Zone; ++Zone)
		{
			if (IsValid(*Zone) && Zone->GetOwner() == User)
			{
				++Patches;
				Following = Zone->FollowsCreature.Get() == Imp ? *Zone : Following;
			}
		}
		AddInfo(FString::Printf(TEXT("VESSELSTEP lane %d, the Imp 2 m away: %d patches burn, %s follows it"), Lane, Patches,
								Following ? TEXT("one") : TEXT("none")));
		if (bRow)
		{
			TestEqual(TEXT("A NEAR TRADE LEAVES BOTH ENDS BURNING"), Patches, 2);
			if (TestNotNull(TEXT("AND ONE OF THE TWO FOLLOWS THE CREATURE"), Following))
			{
				const FVector Goes = Origin + FVector(0.0f, 6.0f * M, 0.0f);
				Imp->SetActorLocation(FVector(Goes.X, Goes.Y, Imp->GetActorLocation().Z));
				Following->FollowStep(0.05f);
				TestTrue(TEXT("AND GOES WITH IT"), Apart(Following, Goes) < 1.0f);
			}
		}
		else
		{
			TestEqual(TEXT("control: without the row the two are one patch"), Patches, 1);
			TestNull(TEXT("control: which follows nobody"), Following);
		}
	}
	return true;
}

// ==========================================================================
// The Gathering: DEM-WHP-U-2
// ==========================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmGatheringAtTheAimTest,
	"Cataclysm.FirstSkillEnchantment.TheGatheringGathersAtTheAimedPointAndNoFurtherThanTwelveMetres",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The Gathering, cast with an enemy 6 m along +X. LANE 0, with the row, aimed 8 m along +Y: the enemy ends there. LANE 1,
 * with the row, aimed 20 m along +Y: it ends 12 m along +Y and not at the aim. LANE 2, CONTROL, no row, aimed 8 m along
 * +Y: it ends at the user's feet. In all three it is struck and knocked down.
 */
bool FCataclysmGatheringAtTheAimTest::RunTest(const FString&)
{
	using namespace CataclysmFirstSkillEnchantmentTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	for (int32 Lane = 0; Lane < 3; ++Lane)
	{
		const bool bRow = Lane != 2;
		const FVector Origin(0.0f, LaneApart * Lane, 0.0f);
		ACataclysmEnemyCharacter* User = UserAt(World, Origin);
		ACataclysmEnemyCharacter* Caught = EnemyAt(World, Origin + FVector(6.0f * M, 0.0f, 0.0f));
		if (!TestTrue(TEXT("set-up: a user and an enemy"), User && Caught))
		{
			return false;
		}
		if (bRow)
		{
			Wear(User, UCataclysmSkillTemplate::GathersAtAimWithinMetresStat, 12.0f, GatheringRowTags);
		}
		UCataclysmStrikeSkill* Gathering = Grant<UCataclysmStrikeSkill>(
			User, ECataclysmAbilitySlot::Ultimate, GatheringCell, GatheringTags, TEXT("The Gathering"), 350.0f);
		if (!TestTrue(TEXT("set-up: The Gathering is cast"),
					  UseAimedAt(User, Gathering, Origin + FVector(0.0f, (Lane == 1 ? 20.0f : 8.0f) * M, 0.0f))))
		{
			return false;
		}
		UntilItIsStruck(World, Caught);
		const FVector Ended = Caught->GetActorLocation() - Origin;
		AddInfo(FString::Printf(TEXT("THE GATHERING lane %d: the enemy ended at (%.1f, %.1f)"), Lane, Ended.X, Ended.Y));
		TestTrue(TEXT("the enemy is struck"), LostBy(Caught) > 0.0f);
		TestTrue(TEXT("and knocked down"), UCataclysmSkillEffects::IsKnockedDown(Caught));
		if (Lane == 0)
		{
			TestTrue(TEXT("THE HEAP IS AT THE AIMED POINT"), Apart(Caught, Origin + FVector(0.0f, 8.0f * M, 0.0f)) < 0.5f * M);
		}
		else if (Lane == 1)
		{
			TestTrue(TEXT("AND NO FURTHER THAN 12 METRES FROM THE USER"),
					 Apart(Caught, Origin + FVector(0.0f, 12.0f * M, 0.0f)) < 0.5f * M);
		}
		else
		{
			// 1.5 M AND NOT 1: both are bodies 48 cm in radius, so the haul stops a little over 96 cm from the user's middle.
			TestTrue(TEXT("control: without the row it is at the user's feet"), Apart(Caught, Origin) < 1.5f * M);
		}
	}
	return true;
}

// ==========================================================================
// Whisper of Madness: DEM-WND-S-1
// ==========================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmWhisperPassesOnTest,
	"Cataclysm.FirstSkillEnchantment.WhisperOfMadnessPassesToOneMoreEnemyEveryTwoSecondsUpToThree",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Five enemies in a line, 3 m apart from 5 m along +X, and one 5 m to the side of the first, further than 4 m from every
 * other. The whisper is put in the first one's ear. LANE 0, with the row: the second is mad after 2 seconds and the first
 * still is, the third after 4, the fourth after 6, and the fifth never; nor is the one to the side. LANE 1, CONTROL, no
 * row: only the first is ever mad.
 */
bool FCataclysmWhisperPassesOnTest::RunTest(const FString&)
{
	using namespace CataclysmFirstSkillEnchantmentTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	for (int32 Lane = 0; Lane < 2; ++Lane)
	{
		const bool bRow = Lane == 0;
		const FVector Origin(0.0f, LaneApart * Lane, 0.0f);
		ACataclysmEnemyCharacter* User = UserAt(World, Origin);
		TArray<ACataclysmEnemyCharacter*> Pack;
		for (int32 Index = 0; Index < 5; ++Index)
		{
			Pack.Add(EnemyAt(World, Origin + FVector((5.0f + 3.0f * Index) * M, 0.0f, 0.0f)));
		}
		ACataclysmEnemyCharacter* Aside = EnemyAt(World, Origin + FVector(5.0f * M, -5.0f * M, 0.0f));
		if (!TestTrue(TEXT("set-up: a user and six enemies"), User && Aside && !Pack.Contains(nullptr)))
		{
			return false;
		}
		if (bRow)
		{
			Wear(User, UCataclysmDebuffSkill::DebuffPassesToMoreEnemiesStat, 3.0f, WhisperRowTags);
		}
		UCataclysmDebuffSkill* Whisper = Grant<UCataclysmDebuffSkill>(
			User, ECataclysmAbilitySlot::Special, WhisperCell, WhisperTags, TEXT("Whisper of Madness"), -1.0f);
		if (!TestTrue(TEXT("set-up: the whisper is put in the first one's ear"),
					  UseAimedAt(User, Whisper, Pack[0]->GetActorLocation()))
			|| !TestTrue(TEXT("set-up: which is mad"), Mad(Pack[0])))
		{
			return false;
		}
		const auto MadNow = [&Pack]()
		{
			FString Said;
			for (const ACataclysmEnemyCharacter* One : Pack)
			{
				Said += Mad(One) ? TEXT("1") : TEXT("0");
			}
			return Said;
		};
		CataclysmTestWorld::RunClock(World, 1.8f);
		TestEqual(TEXT("before 2 seconds only the first is mad"), MadNow(), FString(TEXT("10000")));
		CataclysmTestWorld::RunClock(World, 0.4f);
		TestEqual(bRow ? TEXT("AFTER 2 SECONDS IT HAS PASSED TO THE NEXT, AND THE FIRST KEEPS IT")
					   : TEXT("control: after 2 seconds still only the first"),
				  MadNow(), FString(bRow ? TEXT("11000") : TEXT("10000")));
		CataclysmTestWorld::RunClock(World, 2.0f);
		TestEqual(bRow ? TEXT("AFTER 4 TO ONE MORE") : TEXT("control: after 4 still only the first"), MadNow(),
				  FString(bRow ? TEXT("11100") : TEXT("10000")));
		CataclysmTestWorld::RunClock(World, 2.0f);
		TestEqual(bRow ? TEXT("AFTER 6 TO THE THIRD OF THE THREE, the first one's 6 seconds being over")
					   : TEXT("control: after 6 seconds nobody is mad"),
				  MadNow(), FString(bRow ? TEXT("01110") : TEXT("00000")));
		CataclysmTestWorld::RunClock(World, 2.0f);
		TestFalse(TEXT("AND NEVER TO A FOURTH"), Mad(Pack[4]));
		TestFalse(TEXT("nor to one more than 4 metres from every mad enemy"), Mad(Aside));
		TestEqual(TEXT("how many it passed to"), Whisper->PassedOnTo.Num(), bRow ? 3 : 0);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmWhisperOutlivesItsSkillTest,
	"Cataclysm.FirstSkillEnchantment.WhisperOfMadnessPassesOnAlsoWhenAGadgetOrAFreeRepeatHasCastIt",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * A gadget's cast and a free repeat are made by a skill given for that one use, which is taken away as the use ends, two
 * seconds before the Madness first passes on. Two enemies stand 3 m apart, 5 m and 8 m ahead of the user. LANE 0: a Bolt
 * Turret of the user's, 2 m from the first, casts the whisper at it. LANE 1: the user starts it free. LANES 2 and 3,
 * CONTROLS: the same two with no row. In each the first enemy is mad and the skill is gone at once; with the row the second is
 * mad two seconds later, and without it never.
 */
bool FCataclysmWhisperOutlivesItsSkillTest::RunTest(const FString&)
{
	using namespace CataclysmFirstSkillEnchantmentTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	FCataclysmWeaponSkill Whisper;
	if (!TestTrue(TEXT("set-up: Whisper of Madness is found by its row's key"),
				  UCataclysmTriggeredSkill::FindSkillRowNamed(FName(TEXT("Demonic_Wand_Special")), TEXT("Demonic"), Whisper)))
	{
		return false;
	}

	for (int32 Lane = 0; Lane < 4; ++Lane)
	{
		const bool bRow = Lane < 2;
		const bool bGadget = Lane % 2 == 0;
		const auto Say = [bRow, bGadget](const TCHAR* What)
		{
			return FString::Printf(TEXT("%s, %s: %s"), bGadget ? TEXT("a gadget's cast") : TEXT("a free repeat"),
								   bRow ? TEXT("with the row") : TEXT("CONTROL without it"), What);
		};
		const FVector Origin(0.0f, LaneApart * Lane, 0.0f);
		ACataclysmEnemyCharacter* User = UserAt(World, Origin);
		ACataclysmEnemyCharacter* First = EnemyAt(World, Origin + FVector(5.0f * M, 0.0f, 0.0f));
		ACataclysmEnemyCharacter* Second = EnemyAt(World, Origin + FVector(8.0f * M, 0.0f, 0.0f));
		ACataclysmMinion* Turret = User && bGadget
			? ACataclysmMinion::Spawn(User, Origin + FVector(3.0f * M, 0.0f, 0.0f), /*Lifetime=*/20.0f, /*bBurns=*/false,
									  TEXT("BoltTurret"))
			: nullptr;
		if (!TestTrue(Say(TEXT("set-up: a user, two enemies, and the turret when it casts")),
					  User && First && Second && (Turret || !bGadget)))
		{
			return false;
		}
		// ITS OWN SHOTS ARE NOT THIS TEST'S: it casts when it is told to.
		if (const AController* Brain = Turret ? Turret->GetController() : nullptr)
		{
			World->GetTimerManager().ClearAllTimersForObject(Brain);
		}
		if (bRow)
		{
			Wear(User, UCataclysmDebuffSkill::DebuffPassesToMoreEnemiesStat, 3.0f, WhisperRowTags);
		}
		const int32 HeldBefore = SystemOf(User)->GetActivatableAbilities().Num();
		const bool bCast = bGadget ? Turret->CastSkillCopy(Whisper)
								   : UCataclysmTriggeredSkill::Trigger(User, Whisper, First->GetActorLocation());
		if (!TestTrue(Say(TEXT("set-up: the whisper is cast")), bCast)
			|| !TestTrue(Say(TEXT("set-up: the first enemy is mad")), Mad(First))
			|| !TestEqual(Say(TEXT("set-up: and the skill that cast it has been taken away")),
						  SystemOf(User)->GetActivatableAbilities().Num(), HeldBefore))
		{
			return false;
		}
		CataclysmTestWorld::RunClock(World, 1.8f);
		TestFalse(Say(TEXT("before 2 seconds the second enemy is not mad")), Mad(Second));
		CataclysmTestWorld::RunClock(World, 0.4f);
		TestEqual(Say(TEXT("WHETHER THE MADNESS HAS PASSED TO THE SECOND AFTER 2 SECONDS")), Mad(Second), bRow);
		TestTrue(Say(TEXT("and the first keeps it")), Mad(First));
	}
	return true;
}

// ==========================================================================
// Phalanx Stance: WAR-SPR-P-1
// ==========================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPhalanxVolleyTest,
	"Cataclysm.FirstSkillEnchantment.PhalanxStanceHasEveryGadgetWithinTenMetresFireAtEveryEnemyInItsReach",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Two Bolt Turrets 5 m from the user, ahead and behind, a third 14 m ahead and an Imp 3 m to the side. Three enemies
 * stand 3 m from the first turret, one of them within reach of the third as well, and one 3 m from the second. LANE 0,
 * with the row: at the cast each near turret attacks each enemy within its own reach once, and the far turret and the Imp
 * attack nobody. LANE 1, CONTROL, no row: nothing attacks at the cast.
 */
bool FCataclysmPhalanxVolleyTest::RunTest(const FString&)
{
	using namespace CataclysmFirstSkillEnchantmentTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	for (int32 Lane = 0; Lane < 2; ++Lane)
	{
		const bool bRow = Lane == 0;
		const FVector Origin(0.0f, LaneApart * Lane, 0.0f);
		ACataclysmEnemyCharacter* User = UserAt(World, Origin);
		if (!TestNotNull(TEXT("set-up: a user"), User))
		{
			return false;
		}
		const auto Summon = [User, &Origin](const TCHAR* Type, float X, float Y)
		{
			return ACataclysmMinion::Spawn(User, Origin + FVector(X * M, Y * M, 0.0f), /*Lifetime=*/600.0f,
										   /*bBurns=*/false, Type);
		};
		ACataclysmMinion* First = Summon(TEXT("BoltTurret"), 5.0f, 0.0f);
		ACataclysmMinion* Second = Summon(TEXT("BoltTurret"), -5.0f, 0.0f);
		ACataclysmMinion* Far = Summon(TEXT("BoltTurret"), 14.0f, 0.0f);
		ACataclysmMinion* Imp = Summon(TEXT("Imp"), 0.0f, 3.0f);
		ACataclysmEnemyCharacter* A = EnemyAt(World, Origin + FVector(8.0f * M, 0.0f, 0.0f));
		ACataclysmEnemyCharacter* B = EnemyAt(World, Origin + FVector(5.0f * M, 3.0f * M, 0.0f));
		ACataclysmEnemyCharacter* C = EnemyAt(World, Origin + FVector(5.0f * M, -3.0f * M, 0.0f));
		ACataclysmEnemyCharacter* D = EnemyAt(World, Origin + FVector(-8.0f * M, 0.0f, 0.0f));
		if (!TestTrue(TEXT("set-up: three turrets, an Imp and four enemies"),
					  First && Second && Far && Imp && A && B && C && D))
		{
			return false;
		}
		const int32 FirstReaches = First->HostilesWithinReach().Num();
		const int32 SecondReaches = Second->HostilesWithinReach().Num();
		if (!TestEqual(TEXT("set-up: the first turret has all three in reach"), FirstReaches, 3)
			|| !TestTrue(TEXT("set-up: the second has somebody"), SecondReaches > 0)
			|| !TestTrue(TEXT("set-up: and so does the far one"), Far->HostilesWithinReach().Num() > 0)
			|| !TestEqual(TEXT("set-up: nothing has attacked"),
						  First->AttacksMade + Second->AttacksMade + Far->AttacksMade + Imp->AttacksMade, 0))
		{
			return false;
		}
		if (bRow)
		{
			Wear(User, UCataclysmSelfBuffSkill::BuffGadgetsVolleyMetresStat, 10.0f, PhalanxRowTags);
		}
		UCataclysmSelfBuffSkill* Phalanx = Grant<UCataclysmSelfBuffSkill>(
			User, ECataclysmAbilitySlot::Support, PhalanxCell, PhalanxTags, TEXT("Phalanx Stance"));
		if (!TestTrue(TEXT("set-up: Phalanx Stance is cast"), Use(User, Phalanx)))
		{
			return false;
		}
		AddInfo(FString::Printf(TEXT("PHALANX lane %d: attacks %d of %d, %d of %d, far %d, Imp %d"), Lane, First->AttacksMade,
								FirstReaches, Second->AttacksMade, SecondReaches, Far->AttacksMade, Imp->AttacksMade));
		TestEqual(TEXT("two gadgets stand within the stance"), Phalanx->AlliesHelpedAtCast, 2);
		if (bRow)
		{
			TestEqual(TEXT("BOTH NEAR GADGETS FIRE AT THE CAST"), Phalanx->GadgetsFiredAtCast, 2);
			TestEqual(TEXT("THE FIRST AT EVERY ENEMY IN ITS REACH"), First->AttacksMade, FirstReaches);
			TestEqual(TEXT("AND THE SECOND AT EVERY ONE IN ITS OWN"), Second->AttacksMade, SecondReaches);
			TestEqual(TEXT("one blow for each"), Phalanx->GadgetVolleyBlows, FirstReaches + SecondReaches);
		}
		else
		{
			TestEqual(TEXT("control: without the row no gadget fires at the cast"), First->AttacksMade + Second->AttacksMade,
					  0);
		}
		TestEqual(TEXT("the gadget 14 metres away does not fire"), Far->AttacksMade, 0);
		TestEqual(TEXT("and the Imp, which is no gadget, does not attack"), Imp->AttacksMade, 0);
	}
	return true;
}

// ==========================================================================
// Pale Rider: DTH-SPR-U-2
// ==========================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPaleRiderRunsOnTest,
	"Cataclysm.FirstSkillEnchantment.EachEnemyPaleRiderKillsAddsTwoMetresToTheChargeUpToTwentyEight",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Pale Rider along +X, its enemies 1.8 m to the side of its line, inside its 2.5 m. LANE 0, with the row, two enemies it
 * kills at 4 and 8 m: it runs 18 m. LANE 1, with the row, eight it kills between 3 and 10 m, which would add 16: it runs
 * 28 m. LANE 2, with the row, two it strikes and does not kill: it runs its own 14 m. LANE 3, CONTROL, no row and two it
 * kills: its own 14 m.
 */
bool FCataclysmPaleRiderRunsOnTest::RunTest(const FString&)
{
	using namespace CataclysmFirstSkillEnchantmentTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	struct FLane
	{
		bool bRow;
		int32 Enemies;
		bool bTheyDie;
		float RunsMetres;
	};
	const FLane Lanes[] = {{true, 2, true, 18.0f}, {true, 8, true, 28.0f}, {true, 2, false, 14.0f}, {false, 2, true, 14.0f}};
	for (int32 Lane = 0; Lane < UE_ARRAY_COUNT(Lanes); ++Lane)
	{
		const FLane& Now = Lanes[Lane];
		const FVector Origin(0.0f, LaneApart * Lane, 0.0f);
		ACataclysmEnemyCharacter* User = UserAt(World, Origin);
		if (!TestNotNull(TEXT("set-up: a user"), User))
		{
			return false;
		}
		TArray<TWeakObjectPtr<ACataclysmEnemyCharacter>> Pack;
		for (int32 Index = 0; Index < Now.Enemies; ++Index)
		{
			const float Along = Now.Enemies == 2 ? 4.0f + 4.0f * Index : 3.0f + 1.0f * Index;
			Pack.Add(EnemyAt(World, Origin + FVector(Along * M, (Index % 2 == 0 ? 1.8f : -1.8f) * M, 0.0f),
							 Now.bTheyDie ? 50.0f : Health));
		}
		if (Now.bRow)
		{
			Wear(User, UCataclysmMovementSkill::ChargeExtendsPerKillMetresStat, 2.0f, PaleRiderRowTags);
		}
		UCataclysmMovementSkill* Rider = Grant<UCataclysmMovementSkill>(
			User, ECataclysmAbilitySlot::Ultimate, PaleRiderCell, PaleRiderTags, TEXT("Pale Rider"), 300.0f);
		if (!TestTrue(TEXT("set-up: Pale Rider is used along +X"),
					  UseAimedAt(User, Rider, Origin + FVector(13.0f * M, 0.0f, 0.0f)))
			|| !TestTrue(TEXT("the charge ends"), WalkUntilTheUseEnds(World, User, Rider, 6.0f)))
		{
			return false;
		}
		int32 Dead = 0;
		for (const TWeakObjectPtr<ACataclysmEnemyCharacter>& One : Pack)
		{
			Dead += !One.IsValid() || UCataclysmSkillEffects::IsDead(One.Get()) ? 1 : 0;
		}
		AddInfo(FString::Printf(TEXT("PALE RIDER lane %d: struck %d, killed %d, lengthened %.0f cm, ended %.1f cm along"),
								Lane, Rider->EnemiesHit, Dead, Rider->ExtendedCm, Apart(User, Origin)));
		TestEqual(TEXT("set-up: every one of them is struck"), Rider->EnemiesHit, Now.Enemies);
		TestEqual(TEXT("set-up: and killed, or not"), Dead, Now.bTheyDie ? Now.Enemies : 0);
		TestEqual(TEXT("how far its kills lengthened it"), Rider->ExtendedCm, (Now.RunsMetres - 14.0f) * M, 0.1f);
		TestEqual(FString::Printf(TEXT("LANE %d: HOW FAR IT RAN"), Lane), Apart(User, Origin), Now.RunsMetres * M, 0.7f * M);
	}
	return true;
}

#endif // WITH_AUTOMATION_TESTS
