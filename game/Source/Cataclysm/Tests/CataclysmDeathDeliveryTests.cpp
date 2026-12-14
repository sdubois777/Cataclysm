// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmClassResourceAttributeSet.h"
#include "AbilitySystem/CataclysmDebuffs.h"
#include "AbilitySystem/CataclysmProjectile.h"
#include "AbilitySystem/CataclysmRecallMarker.h"
#include "AbilitySystem/CataclysmSkillShape.h"
#include "AbilitySystem/CataclysmSkillSlots.h"
#include "AbilitySystem/CataclysmSkillTemplates.h"
#include "AbilitySystem/CataclysmStatPipeline.h"
#include "AbilitySystem/CataclysmTargeting.h"
#include "AbilitySystem/CataclysmTeams.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "Engine/TargetPoint.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/RootMotionSource.h"
#include "Engine/World.h"
#include "Misc/ScopeExit.h"
#include "Tests/CataclysmTestWorld.h"

/**
 * The first batch of Death skill enchantments that change how a skill is delivered, accepted by the coordinating
 * session on 2026-12-14 (session B, code only: no item rolls them until the design workbook's rows are written):
 *
 * - DTH-WND-M-3, "Returning leaves a new shade where you were, so you may return again within 8 seconds".
 *   `movement_return_leaves_a_mark`.
 * - DTH-WND-M-6, "When you return to your Grave Return's shade, every enemy within 4 meters of where you left is
 *   dragged with you and dropped around the shade, inside its arrival burst". `movement_return_carries_metres`.
 * - DTH-SW-M-5, "Your Pale Stride swaps places with its target, cutting and Crippling it where you stood" (reworded
 *   2026-12-14). `movement_swaps_with_target`.
 * - DTH-WHP-H-2, "Your Soul Lash drags you to the farthest enemy it struck instead of dragging them to you".
 *   `strike_pulls_you_to_farthest`.
 * - DTH-WND-U-2, "Your Requiem rolls out as a ring that travels 20 meters over 1 second, striking each enemy once as it
 *   passes". `strike_rolls_out_as_a_ring`.
 *
 * The second batch, accepted 2026-12-14:
 *
 * - DTH-WHP-M-1, "Your Soul Herd drags every enemy within 6 meters of where you leave along with you to where you land".
 *   `movement_leap_carries_metres`.
 * - DTH-STF-M-5, "Your Wraithwalk drifts back to where it began once it stops, passing through everything again".
 *   `movement_drifts_back`.
 * - DTH-SPR-M-4, "Aim your Pale Vault at an enemy within 10 meters and you vault over it, landing 3 meters beyond and
 *   striking it from behind for 50% more damage". `movement_vaults_over_metres`.
 * - DTH-DAG-S-2, "Casting Wraith Knife again while it is out takes you to the knife". `projectile_recast_goes_to_it`.
 * - DTH-SPR-S-1, "Your Soul Lance stays in the ground where it stops for 6 seconds; using Soul Lance again pulls it
 *   back to you, striking everything between". `projectile_stays_seconds`.
 *
 * All under `Cataclysm.DeathDelivery.`. EACH SKILL IS ITS WEAPON SKILLS CELL AND TAG CELL, VERBATIM, and each row is
 * scoped by the skill's three tags, as the workbook's row will be, so a row reaches the skill as the worn row will. EVERY
 * BODY IS A REAL CHARACTER, because a swap's fit, a carry's free spot and a pass through bodies all ask about capsules:
 * the user on the players' side, the enemies on the monsters' side. A skill used with no player controller is aimed
 * along its user's facing, which is +X here.
 */
namespace CataclysmDeathDeliveryTest
{
	constexpr float M = 100.0f;
	constexpr float Health = 1000.0f;
	constexpr float LaneApart = 60.0f * M;

	/** Grave Return, the Death Wand's movement, verbatim. */
	constexpr const TCHAR* GraveReturnCell =
		TEXT("Mode=Recall; Range=14; Radius=3; EffectDuration=8; Knockback=3; Detonates=1");
	constexpr const TCHAR* GraveReturnTags = TEXT("Item.Weapon.Wand, Element.Death, Type.Spell, Type.AOE.PointBlank, "
												  "Keyword.Summon, Keyword.CC, Slot.Movement");
	constexpr const TCHAR* GraveReturnRowTags = TEXT("Item.Weapon.Wand, Element.Death, Slot.Movement");

	/** Pale Stride, the Death Sword's movement, verbatim. */
	constexpr const TCHAR* PaleStrideCell =
		TEXT("Mode=Charge; Range=12; Radius=1.5; MaxTargets=1; Requires=Target; RefundsCooldown=Self; Effect=Cripple; "
			 "EffectMagnitude=30; EffectDuration=3");
	constexpr const TCHAR* PaleStrideTags = TEXT("Item.Weapon.Sword, Element.Death, Type.Strike, Type.Melee, "
												 "Keyword.Charge, Type.Debuff, Trigger.OnKill, Keyword.CC, "
												 "Slot.Movement");
	constexpr const TCHAR* PaleStrideRowTags = TEXT("Item.Weapon.Sword, Element.Death, Slot.Movement");

	/** Soul Lash, the Death Whip's heavy, verbatim, and its 233%. */
	constexpr const TCHAR* SoulLashCell =
		TEXT("Radius=5; Angle=45; Ailment=Necrosis; ForcedMovement=Pull; ForcedMovementDistance=2");
	constexpr const TCHAR* SoulLashTags = TEXT("Item.Weapon.Whip, Element.Death, Type.Strike, Type.Melee, "
											   "Keyword.DoT.Necrosis, Keyword.CC, Slot.Heavy");
	constexpr const TCHAR* SoulLashRowTags = TEXT("Item.Weapon.Whip, Element.Death, Slot.Heavy");
	constexpr float SoulLashPercent = 233.0f;

	/** Requiem, the Death Wand's ultimate, verbatim, and its 250%. */
	constexpr const TCHAR* RequiemCell =
		TEXT("Radius=14; Angle=360; Effect=Cripple; EffectMagnitude=40; EffectDuration=6; SpendsAllFervour=1; "
			 "MoreDamagePer=1; ScalingSource=FervourSpent; MaxDamagePercent=700");
	constexpr const TCHAR* RequiemTags = TEXT("Item.Weapon.Wand, Element.Death, Type.Spell, Type.AOE.PointBlank, "
											  "Type.Debuff, Stat.Offense.Global, Stat.Resource.ClassResource, "
											  "Keyword.CC, Slot.Ultimate");
	constexpr const TCHAR* RequiemRowTags = TEXT("Item.Weapon.Wand, Element.Death, Slot.Ultimate");
	constexpr float RequiemPercent = 250.0f;

	/** Soul Herd, the Death Whip's movement, verbatim. */
	constexpr const TCHAR* SoulHerdCell = TEXT("Mode=Leap; Range=12; Radius=6; ForcedMovement=Pull; ForcedMovementDistance=3");
	constexpr const TCHAR* SoulHerdTags = TEXT("Item.Weapon.Whip, Element.Death, Type.AOE.PointBlank, Keyword.CC, "
											   "Type.Melee, Slot.Movement");
	constexpr const TCHAR* SoulHerdRowTags = TEXT("Item.Weapon.Whip, Element.Death, Slot.Movement");

	/** Wraithwalk, the Death Staff's movement, verbatim. */
	constexpr const TCHAR* WraithwalkCell =
		TEXT("Mode=Charge; Range=12; Duration=1; Radius=1.5; Untargetable=1; PassesThroughEnemies=1; Effect=Cripple; "
			 "EffectMagnitude=30; EffectDuration=3");
	constexpr const TCHAR* WraithwalkTags = TEXT("Item.Weapon.Staff, Element.Death, Type.Spell, Keyword.Charge, "
												 "Type.Debuff, Stat.Defense.Evasion, Keyword.CC, Slot.Movement");
	constexpr const TCHAR* WraithwalkRowTags = TEXT("Item.Weapon.Staff, Element.Death, Slot.Movement");

	/** Pale Vault, the Death Spear's movement, verbatim, and its 150%. */
	constexpr const TCHAR* PaleVaultCell =
		TEXT("Mode=Leap; Range=10; Radius=3; Effect=Cripple; EffectMagnitude=30; EffectDuration=4");
	constexpr const TCHAR* PaleVaultTags = TEXT("Item.Weapon.Spear, Element.Death, Type.AOE.PointBlank, Type.Debuff, "
												"Type.Melee, Keyword.CC, Slot.Movement");
	constexpr const TCHAR* PaleVaultRowTags = TEXT("Item.Weapon.Spear, Element.Death, Slot.Movement");
	constexpr float PaleVaultPercent = 150.0f;

	/** Wraith Knife, the Death Dagger's special, verbatim. */
	constexpr const TCHAR* WraithKnifeCell =
		TEXT("Range=12; Radius=1; Pierce=99; Returns=1; Speed=2400; Effect=Shred; EffectMagnitude=20");
	constexpr const TCHAR* WraithKnifeTags = TEXT("Item.Weapon.Dagger, Element.Death, Type.Projectile, Type.Debuff, "
												  "Stat.Defense.Resist, Type.Ranged, Slot.Special");
	constexpr const TCHAR* WraithKnifeRowTags = TEXT("Item.Weapon.Dagger, Element.Death, Slot.Special");

	/** Soul Lance, the Death Spear's special, verbatim. */
	constexpr const TCHAR* SoulLanceCell =
		TEXT("Range=14; Radius=1; Pierce=99; Speed=2400; HitFervour=1; HitFervourPerCast=4");
	constexpr const TCHAR* SoulLanceTags = TEXT("Item.Weapon.Spear, Element.Death, Type.Projectile, "
												"Stat.Resource.ClassResource, Trigger.OnHit, Type.Ranged, "
												"Slot.Special");
	constexpr const TCHAR* SoulLanceRowTags = TEXT("Item.Weapon.Spear, Element.Death, Slot.Special");

	/** One flat stat line a body carries, scoped by a tag cell (empty for every skill). */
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

	/** A character on `Team`'s side at `Where`, facing +X, with `Health`, 100 attack damage and a mana pool. */
	ACataclysmEnemyCharacter* BodyAt(UWorld* World, const FVector& Where, ECataclysmTeam Team, int32 Rung = 0)
	{
		FActorSpawnParameters Spawn;
		Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		ACataclysmEnemyCharacter* Made = World->SpawnActor<ACataclysmEnemyCharacter>(
			ACataclysmEnemyCharacter::StaticClass(), Where, FRotator::ZeroRotator, Spawn);
		if (Made)
		{
			Made->SetGenericTeamId(UCataclysmTeams::IdFor(Team));
			if (Rung > 0)
			{
				Made->SetRarityStep(Rung);
			}
			Made->SetHealth(Health);
			Made->SetAttackDamage(Team == ECataclysmTeam::Players ? 100.0f : 0.0f);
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

	ACataclysmEnemyCharacter* EnemyAt(UWorld* World, const FVector& Where, int32 Rung = 0)
	{
		return BodyAt(World, Where, ECataclysmTeam::Monsters, Rung);
	}

	/**
	 * What `Actor` has lost: its maximum health less its health, NOT `Health` less its health, because a rarity step
	 * multiplies the health `SetHealth` gives (a Boss starts far above 1000).
	 */
	float LostBy(const AActor* Actor)
	{
		const UAbilitySystemComponent* System = UCataclysmTargeting::AbilitySystemOf(Actor);
		return System ? System->GetNumericAttribute(UCataclysmVitalAttributeSet::GetMaxHealthAttribute())
				- System->GetNumericAttribute(UCataclysmVitalAttributeSet::GetHealthAttribute())
					  : -1.0f;
	}

	bool IsCrippled(const AActor* Actor)
	{
		const UAbilitySystemComponent* System = UCataclysmTargeting::AbilitySystemOf(Actor);
		return System && System->HasMatchingGameplayTag(UCataclysmDebuffs::CrippleTag());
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
		}
		return Granted;
	}

	bool Use(const AActor* Who, const UGameplayAbility* Skill)
	{
		UCataclysmAbilitySystemComponent* System = SystemOf(Who);
		return System && Skill && System->TryActivateAbility(Skill->GetCurrentAbilitySpecHandle());
	}

	/**
	 * Use `Skill` aimed 20 m along +X from where `Who` stands. A test body has no player controller, and with none a
	 * skill aims at its user's own place (`UCataclysmSkillTemplate::AimPoint`), so a throw or a walked charge used
	 * unaimed goes nowhere. The point is a `ATargetPoint` set as the skill's `ClickedTarget`, as the blink tests aim.
	 */
	bool UseAimedAhead(const AActor* Who, UCataclysmSkillTemplate* Skill)
	{
		UWorld* World = Who ? Who->GetWorld() : nullptr;
		ATargetPoint* Ahead = World
			? World->SpawnActor<ATargetPoint>(Who->GetActorLocation() + FVector(20.0f * M, 0.0f, 0.0f),
											  FRotator::ZeroRotator)
			: nullptr;
		if (!Skill || !Ahead)
		{
			return false;
		}
		Skill->ClickedTarget = Ahead;
		return Use(Who, Skill);
	}

	/**
	 * THE TEST CLOCK MOVES NO ACTOR. `CataclysmTestWorld::RunClock` ticks timers only, so a flying shot, which moves in
	 * its own tick, stands still under it, as `CataclysmDeathSkillsTests.cpp` found (`DeathSkillFlyToTheEnd`). This steps
	 * whichever shot `Skill` has in the air at sixty steps a second, as its tick would, and runs the clock the same
	 * sixtieth, until `Done` answers true or `Seconds` have passed.
	 */
	template <typename F>
	bool FlyUntil(UWorld* World, UCataclysmProjectileSkill* Skill, F Done, float Seconds)
	{
		const float Sixtieth = 1.0f / 60.0f;
		for (float Spent = 0.0f; Spent < Seconds; Spent += Sixtieth)
		{
			if (Done())
			{
				return true;
			}
			ACataclysmProjectile* Shot = Skill ? Skill->InFlight.Get() : nullptr;
			if (IsValid(Shot) && !Shot->bFinished)
			{
				Shot->Step(Sixtieth);
			}
			CataclysmTestWorld::RunClock(World, Sixtieth, Sixtieth);
		}
		return Done();
	}

	/** `FlyUntil` for a stated time and no condition. */
	void Fly(UWorld* World, UCataclysmProjectileSkill* Skill, float Seconds)
	{
		FlyUntil(World, Skill, []() { return false; }, Seconds);
	}

	/** What `WalkUntilTheUseEnds` saw of the force the game put on the walker for its way back. */
	struct FWayBackSeen
	{
		/** True once the skill said it drifts back and a movement tick had run since. */
		bool bLooked = false;
		/** The root motion source named "CataclysmAdvance" was on the walker's movement component then. */
		bool bFound = false;
		/** Its force, centimetres a second along the ground. */
		FVector Force = FVector::ZeroVector;
		/** Where the way back was to end, the skill's `WalkStart`, and where the walker stood when it looked. */
		FVector Start = FVector::ZeroVector;
		FVector From = FVector::ZeroVector;
	};

	/**
	 * A WALKED CHARGE, MOVED BY THE GAME'S OWN ROOT MOTION. The skill puts a constant force named "CataclysmAdvance" on
	 * the walker's character movement component (`UCataclysmMovementSkill::BeginAdvance`, and `BeginDriftBack` for the
	 * way back), which moves it in that component's tick. The test clock ticks timers only, and ticking the whole world
	 * does not suit this test world: it has no floor, so every body without a root motion falls, and every body's AI
	 * controller runs. So this ticks the WALKER'S OWN MOVEMENT COMPONENT at sixty a second, which applies whatever force
	 * the game set and nothing else, and runs the clock each twentieth of a second, so the skill's step and stop timers
	 * fire as in play. The test never steers the walker. The first time the skill says it drifts back, after a movement
	 * tick has run, the force on the component is recorded in `Seen`. Until the use ends or `Seconds` have passed.
	 */
	bool WalkUntilTheUseEnds(UWorld* World, ACharacter* User, UCataclysmMovementSkill* Skill, float Seconds,
							 FWayBackSeen& Seen)
	{
		UCharacterMovementComponent* Moves = User ? User->GetCharacterMovement() : nullptr;
		if (!Moves)
		{
			return false;
		}
		const float Sixtieth = 1.0f / 60.0f;
		for (float Spent = 0.0f; Spent < Seconds; Spent += 3.0f * Sixtieth)
		{
			if (!Skill->IsActive())
			{
				return true;
			}
			for (int32 Tick = 0; Tick < 3; ++Tick)
			{
				Moves->TickComponent(Sixtieth, LEVELTICK_All, &Moves->PrimaryComponentTick);
			}
			if (Skill->bDriftingBack && !Seen.bLooked)
			{
				Seen.bLooked = true;
				Seen.Start = Skill->WalkStart;
				Seen.From = User->GetActorLocation();
				const TSharedPtr<FRootMotionSource> Source = Moves->GetRootMotionSource(FName(TEXT("CataclysmAdvance")));
				if (Source.IsValid() && Source->GetScriptStruct() == FRootMotionSource_ConstantForce::StaticStruct())
				{
					Seen.bFound = true;
					Seen.Force = static_cast<const FRootMotionSource_ConstantForce*>(Source.Get())->Force;
				}
			}
			CataclysmTestWorld::RunClock(World, 3.0f * Sixtieth, 3.0f * Sixtieth);
		}
		return !Skill->IsActive();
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

	/** Grave Return on `User`, its first press made where `User` stands. Null if it was not granted or not pressed. */
	UCataclysmMovementSkill* MarkGraveReturn(FAutomationTestBase& Test, AActor* User)
	{
		UCataclysmMovementSkill* Skill = Grant<UCataclysmMovementSkill>(
			User, ECataclysmAbilitySlot::Movement, GraveReturnCell, GraveReturnTags, TEXT("Grave Return"));
		if (!Test.TestTrue(TEXT("set-up: Grave Return's first press is made"), Use(User, Skill))
			|| !Test.TestTrue(TEXT("set-up: it holds a mark"), Skill->HasMark()))
		{
			return nullptr;
		}
		return Skill;
	}

	/**
	 * The key let go and pressed again while `Skill` runs, the path a second key press takes
	 * (`Cataclysm.Skills.PressingAnAuraAgainSwitchesItOff` drives it the same way).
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

	float ManaOf(const AActor* Actor)
	{
		const UAbilitySystemComponent* System = UCataclysmTargeting::AbilitySystemOf(Actor);
		return System ? System->GetNumericAttribute(UCataclysmVitalAttributeSet::GetManaAttribute()) : -1.0f;
	}

	/** Put `Who` at `Where` at once, as a test moves a body between presses. */
	void PutAt(AActor* Who, const FVector& Where)
	{
		Who->SetActorLocation(Where, /*bSweep=*/false, nullptr, ETeleportType::TeleportPhysics);
	}
}

// ==========================================================================
// Grave Return: DTH-WND-M-3 and DTH-WND-M-6
// ==========================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmGraveReturnLeavesAFreshMarkTest,
	"Cataclysm.DeathDelivery.GraveReturnLeavesAFreshMarkWhereItReturnedFromAndGoesBackToIt",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * With the row: the first press marks the origin; the user is put 10 m along +X and returns to the origin. A fresh mark
 * now stands where it returned from, 10 m along, drawn there. Once the cooldown has passed, a second return takes the
 * user back to that point, and leaves a mark at the origin in its turn.
 */
bool FCataclysmGraveReturnLeavesAFreshMarkTest::RunTest(const FString&)
{
	using namespace CataclysmDeathDeliveryTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	ACataclysmEnemyCharacter* User = UserAt(World, FVector::ZeroVector);
	if (!TestNotNull(TEXT("set-up: a user"), User))
	{
		return false;
	}
	Carry(User, {{UCataclysmMovementSkill::MovementReturnLeavesAMarkStat, 1.0f, GraveReturnRowTags}});
	UCataclysmMovementSkill* Skill = MarkGraveReturn(*this, User);
	if (!Skill)
	{
		return false;
	}
	const FVector Origin = User->GetActorLocation();
	const FVector Away = Origin + FVector(10.0f * M, 0.0f, 0.0f);
	PutAt(User, Away);

	if (!TestTrue(TEXT("set-up: the return is made"), Use(User, Skill)))
	{
		return false;
	}
	TestTrue(TEXT("set-up: the user is back at the origin"), Apart(User, Origin) < 10.0f);
	TestTrue(TEXT("A MARK IS HELD AFTER THE RETURN"), Skill->HasMark());
	TestTrue(TEXT("AT THE POINT THE USER RETURNED FROM"),
			 static_cast<float>(FVector::Dist2D(Skill->MarkedAt, Away)) < 1.0f);
	ACataclysmRecallMarker* Drawn = Skill->DrawnMark();
	if (TestNotNull(TEXT("AND IT IS DRAWN"), Drawn))
	{
		TestTrue(TEXT("there"), FVector::Dist2D(Drawn->GetActorLocation(), Away) < 1.0f);
	}

	// PAST GRAVE RETURN'S 4.8 SECOND COOLDOWN AND INSIDE THE MARK'S 8 SECOND WINDOW.
	CataclysmTestWorld::RunClock(World, 5.5f);
	TestTrue(TEXT("the mark is still held at 5.5 seconds"), Skill->HasMark());
	if (!TestTrue(TEXT("set-up: the second return is made"), Use(User, Skill)))
	{
		return false;
	}
	AddInfo(FString::Printf(TEXT("after the second return the user stood %.1f cm from the point it returned from"),
							Apart(User, Away)));
	TestTrue(TEXT("THE SECOND RETURN TAKES THE USER BACK TO THAT POINT"), Apart(User, Away) < 10.0f);
	TestTrue(TEXT("and leaves a mark at the origin in its turn"),
			 Skill->HasMark() && FVector::Dist2D(Skill->MarkedAt, Origin) < 1.0f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmGraveReturnLeavesNoMarkWithoutTheRowTest,
	"Cataclysm.DeathDelivery.GraveReturnLeavesNoMarkWithoutTheRowOrWithARowForAnotherSkill",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * CONTROL: with no row, and with the same row scoped to the Death Wand's special slot instead, a return spends its mark
 * and holds none afterwards, and no marker is drawn.
 */
bool FCataclysmGraveReturnLeavesNoMarkWithoutTheRowTest::RunTest(const FString&)
{
	using namespace CataclysmDeathDeliveryTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	for (int32 Lane = 0; Lane < 2; ++Lane)
	{
		const FVector Origin(0.0f, LaneApart * Lane, 0.0f);
		ACataclysmEnemyCharacter* User = UserAt(World, Origin);
		if (!TestNotNull(TEXT("set-up: a user"), User))
		{
			return false;
		}
		const TCHAR* Which = Lane == 0 ? TEXT("with no row") : TEXT("with the row on the special slot");
		if (Lane == 1)
		{
			Carry(User, {{UCataclysmMovementSkill::MovementReturnLeavesAMarkStat, 1.0f,
						  TEXT("Item.Weapon.Wand, Element.Death, Slot.Special")}});
		}
		UCataclysmMovementSkill* Skill = MarkGraveReturn(*this, User);
		if (!Skill)
		{
			return false;
		}
		PutAt(User, Origin + FVector(10.0f * M, 0.0f, 0.0f));
		if (!TestTrue(FString::Printf(TEXT("set-up: the return is made, %s"), Which), Use(User, Skill)))
		{
			return false;
		}
		TestFalse(FString::Printf(TEXT("control: %s no mark is held after the return"), Which), Skill->HasMark());
		TestNull(FString::Printf(TEXT("control: %s no marker is drawn"), Which), Skill->DrawnMark());
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmGraveReturnCarriesTheEnemiesNearWhereItLeftTest,
	"Cataclysm.DeathDelivery.GraveReturnCarriesTheEnemiesWithinFourMetresOfWhereItLeftIntoItsBurst",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * With the row at 4 m: the first press marks the origin and the user is put 10 m along +X. Around that point stand an
 * enemy 3 m to one side (carried), one 6 m to the other side (too far), a Boss 3 m behind (refused), and an enemy 3 m
 * ahead that is immune to crowd control and so to displacement (refused). The return carries the first alone: it ends
 * within 6 m of the mark, having been put 2 m from it and then thrown by the arrival's 3 m burst, so further than 2 m.
 * The other three have not moved. CONTROL, no row, in a second lane: the enemy 3 m away stays where it stood.
 */
bool FCataclysmGraveReturnCarriesTheEnemiesNearWhereItLeftTest::RunTest(const FString&)
{
	using namespace CataclysmDeathDeliveryTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	// THE ROW.
	{
		ACataclysmEnemyCharacter* User = UserAt(World, FVector::ZeroVector);
		if (!TestNotNull(TEXT("set-up: a user"), User))
		{
			return false;
		}
		Carry(User, {{UCataclysmMovementSkill::MovementReturnCarriesMetresStat, 4.0f, GraveReturnRowTags}});
		UCataclysmMovementSkill* Skill = MarkGraveReturn(*this, User);
		if (!Skill)
		{
			return false;
		}
		const FVector Mark = Skill->MarkedAt;
		const FVector Left = FVector(10.0f * M, 0.0f, Mark.Z);
		PutAt(User, Left);

		ACataclysmEnemyCharacter* Near = EnemyAt(World, Left + FVector(0.0f, 3.0f * M, 0.0f));
		ACataclysmEnemyCharacter* Far = EnemyAt(World, Left + FVector(0.0f, -6.0f * M, 0.0f));
		ACataclysmEnemyCharacter* Boss =
			EnemyAt(World, Left + FVector(-3.0f * M, 0.5f * M, 0.0f), ACataclysmEnemyCharacter::FirstBossRarityStep);
		ACataclysmEnemyCharacter* Immune = EnemyAt(World, Left + FVector(3.0f * M, 0.0f, 0.0f));
		if (!TestTrue(TEXT("set-up: four enemies"), Near && Far && Boss && Immune)
			|| !TestTrue(TEXT("set-up: the Boss is a Boss"), Boss->IsBoss()))
		{
			return false;
		}
		Carry(Immune, {{TEXT("immune_to_crowd_control"), 1.0f, TEXT("")}});
		const FVector FarWas = Far->GetActorLocation();
		const FVector BossWas = Boss->GetActorLocation();
		const FVector ImmuneWas = Immune->GetActorLocation();

		if (!TestTrue(TEXT("set-up: the return is made"), Use(User, Skill)))
		{
			return false;
		}
		AddInfo(FString::Printf(TEXT("the user stood %.1f cm from the mark; the carried enemy %.1f cm from it"),
								Apart(User, Mark), Apart(Near, Mark)));
		TestTrue(TEXT("set-up: the user is at the mark"), Apart(User, Mark) < 10.0f);
		TestTrue(TEXT("THE ENEMY 3 M FROM WHERE THE USER LEFT IS CARRIED"),
				 Skill->EnemiesCarried.Num() == 1 && Skill->EnemiesCarried[0].Get() == Near);
		TestTrue(TEXT("AND ENDS WITHIN 6 M OF THE MARK"), Apart(Near, Mark) < 6.0f * M);
		TestTrue(TEXT("AND FURTHER THAN THE 2 M IT WAS PUT DOWN AT, SO THE ARRIVAL'S BURST THREW IT"),
				 Apart(Near, Mark) > UCataclysmMovementSkill::CarriedDropCm + 50.0f);
		TestTrue(TEXT("control: the enemy 6 m away has not moved"), Apart(Far, FarWas) < 5.0f);
		TestTrue(TEXT("THE BOSS 3 M AWAY IS NOT CARRIED"), Apart(Boss, BossWas) < 5.0f);
		TestTrue(TEXT("THE ENEMY IMMUNE TO DISPLACEMENT IS NOT CARRIED"), Apart(Immune, ImmuneWas) < 5.0f);
	}

	// CONTROL: NO ROW.
	{
		const FVector Origin(0.0f, LaneApart, 0.0f);
		ACataclysmEnemyCharacter* User = UserAt(World, Origin);
		if (!TestNotNull(TEXT("set-up: the control's user"), User))
		{
			return false;
		}
		UCataclysmMovementSkill* Skill = MarkGraveReturn(*this, User);
		if (!Skill)
		{
			return false;
		}
		const FVector Left = Origin + FVector(10.0f * M, 0.0f, 0.0f);
		PutAt(User, Left);
		ACataclysmEnemyCharacter* Near = EnemyAt(World, Left + FVector(0.0f, 3.0f * M, 0.0f));
		if (!TestNotNull(TEXT("set-up: the control's enemy"), Near))
		{
			return false;
		}
		const FVector NearWas = Near->GetActorLocation();
		if (!TestTrue(TEXT("set-up: the control's return is made"), Use(User, Skill)))
		{
			return false;
		}
		TestTrue(TEXT("control: without the row the enemy 3 m away stays where it stood"), Apart(Near, NearWas) < 5.0f);
		TestEqual(TEXT("control: and nothing is carried"), Skill->EnemiesCarried.Num(), 0);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmGraveReturnRowsCombineTest,
	"Cataclysm.DeathDelivery.GraveReturnBothRowsEachReturnCarriesFromItsOwnStartAndLeavesItsOwnMark",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Both Grave Return rows worn together (the owner's rule of 2026-12-05: enchantments combine; asked for by the
 * coordinating session 2026-12-14). The first press marks the origin; from 10 m along +X the first return carries the
 * enemy 3 m from there to the origin, and leaves a mark 10 m along. After the cooldown, an enemy stands 3 m from the
 * origin on the far side; the second return carries THAT enemy to the point 10 m along, from its own start, and leaves
 * its own mark at the origin.
 */
bool FCataclysmGraveReturnRowsCombineTest::RunTest(const FString&)
{
	using namespace CataclysmDeathDeliveryTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	ACataclysmEnemyCharacter* User = UserAt(World, FVector::ZeroVector);
	if (!TestNotNull(TEXT("set-up: a user"), User))
	{
		return false;
	}
	Carry(User, {{UCataclysmMovementSkill::MovementReturnLeavesAMarkStat, 1.0f, GraveReturnRowTags},
				 {UCataclysmMovementSkill::MovementReturnCarriesMetresStat, 4.0f, GraveReturnRowTags}});
	UCataclysmMovementSkill* Skill = MarkGraveReturn(*this, User);
	if (!Skill)
	{
		return false;
	}
	const FVector Origin = Skill->MarkedAt;
	const FVector Away = Origin + FVector(10.0f * M, 0.0f, 0.0f);
	PutAt(User, Away);
	ACataclysmEnemyCharacter* First = EnemyAt(World, Away + FVector(0.0f, 3.0f * M, 0.0f));
	if (!TestNotNull(TEXT("set-up: the first enemy"), First) || !TestTrue(TEXT("set-up: the first return"), Use(User, Skill)))
	{
		return false;
	}
	TestTrue(TEXT("THE FIRST RETURN CARRIES THE ENEMY NEAR ITS START"),
			 Skill->EnemiesCarried.Num() == 1 && Skill->EnemiesCarried[0].Get() == First);
	TestTrue(TEXT("to within 6 m of the origin"), Apart(First, Origin) < 6.0f * M);
	TestTrue(TEXT("AND LEAVES A MARK WHERE IT STARTED"),
			 Skill->HasMark() && FVector::Dist2D(Skill->MarkedAt, Away) < 1.0f);

	CataclysmTestWorld::RunClock(World, 5.5f);
	ACataclysmEnemyCharacter* Second = EnemyAt(World, Origin + FVector(0.0f, -3.0f * M, 0.0f));
	if (!TestNotNull(TEXT("set-up: the second enemy"), Second)
		|| !TestTrue(TEXT("set-up: the second return"), Use(User, Skill)))
	{
		return false;
	}
	AddInfo(FString::Printf(TEXT("the second enemy ended %.1f cm from the second mark"), Apart(Second, Away)));
	TestTrue(TEXT("THE SECOND RETURN CARRIES THE ENEMY NEAR ITS OWN START"),
			 Skill->EnemiesCarried.ContainsByPredicate([Second](const TWeakObjectPtr<AActor>& Each)
			 {
				 return Each.Get() == Second;
			 }));
	TestTrue(TEXT("to within 6 m of the point it returned to"), Apart(Second, Away) < 6.0f * M);
	TestTrue(TEXT("AND LEAVES ITS OWN MARK AT THE ORIGIN"),
			 Skill->HasMark() && FVector::Dist2D(Skill->MarkedAt, Origin) < 1.0f);
	return true;
}

// ==========================================================================
// Pale Stride: DTH-SW-M-5
// ==========================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPaleStrideSwapsWithItsTargetTest,
	"Cataclysm.DeathDelivery.PaleStrideTradesPlacesWithItsTargetAndCutsAndCripplesItWhereTheUserStood",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * With the row: an enemy 6 m along +X; Pale Stride puts the user where the enemy stood and the enemy where the user
 * stood, each within 50 cm, and the stride's cut strikes the enemy and Cripples it. CONTROL, no row, in a second lane:
 * the stride lunges, so the enemy is not moved, and is still cut.
 */
bool FCataclysmPaleStrideSwapsWithItsTargetTest::RunTest(const FString&)
{
	using namespace CataclysmDeathDeliveryTest;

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
		ACataclysmEnemyCharacter* Target = EnemyAt(World, Origin + FVector(6.0f * M, 0.0f, 0.0f));
		if (!TestTrue(TEXT("set-up: a user and an enemy"), User && Target))
		{
			return false;
		}
		if (bRow)
		{
			Carry(User, {{UCataclysmMovementSkill::MovementSwapsWithTargetStat, 1.0f, PaleStrideRowTags}});
		}
		UCataclysmMovementSkill* Skill = Grant<UCataclysmMovementSkill>(
			User, ECataclysmAbilitySlot::Movement, PaleStrideCell, PaleStrideTags, TEXT("Pale Stride"));
		const FVector UserWas = User->GetActorLocation();
		const FVector TargetWas = Target->GetActorLocation();
		if (!TestTrue(TEXT("set-up: Pale Stride is used"), Use(User, Skill)))
		{
			return false;
		}
		AddInfo(FString::Printf(TEXT("%s: the user ended %.1f cm from where the enemy stood; the enemy %.1f cm from "
									 "where the user stood"),
								bRow ? TEXT("row") : TEXT("control"), Apart(User, TargetWas), Apart(Target, UserWas)));
		if (bRow)
		{
			TestTrue(TEXT("THE USER STANDS WHERE THE ENEMY STOOD"), Apart(User, TargetWas) < 50.0f);
			TestTrue(TEXT("AND THE ENEMY WHERE THE USER STOOD"), Apart(Target, UserWas) < 50.0f);
			TestTrue(TEXT("and the skill says it swapped with that enemy"), Skill->StrideSwappedWith.Get() == Target);
			TestTrue(TEXT("THE ENEMY IS CUT"), LostBy(Target) > 0.0f);
			TestTrue(TEXT("AND CRIPPLED"), IsCrippled(Target));
		}
		else
		{
			TestTrue(TEXT("control: without the row the enemy is not moved"), Apart(Target, TargetWas) < 5.0f);
			TestTrue(TEXT("control: and it is still cut"), LostBy(Target) > 0.0f);
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPaleStrideDoesNotSwapABossOrAnImmuneEnemyTest,
	"Cataclysm.DeathDelivery.PaleStrideDoesNotSwapABossAnEnemyImmuneToDisplacementOrForARowOnAnotherSkill",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * With the row, three lanes: the target is a Boss; the target is immune to crowd control and so to displacement; and
 * the row is scoped to the Death Sword's special slot instead of its movement. In each the target is not moved, and the
 * stride still lunges and cuts it.
 */
bool FCataclysmPaleStrideDoesNotSwapABossOrAnImmuneEnemyTest::RunTest(const FString&)
{
	using namespace CataclysmDeathDeliveryTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	for (int32 Lane = 0; Lane < 3; ++Lane)
	{
		const TCHAR* Which = Lane == 0 ? TEXT("a Boss") : Lane == 1 ? TEXT("an immune enemy")
																	: TEXT("a row on another skill");
		const FVector Origin(0.0f, LaneApart * Lane, 0.0f);
		ACataclysmEnemyCharacter* User = UserAt(World, Origin);
		ACataclysmEnemyCharacter* Target = EnemyAt(World, Origin + FVector(6.0f * M, 0.0f, 0.0f),
												   Lane == 0 ? ACataclysmEnemyCharacter::FirstBossRarityStep : 0);
		if (!TestTrue(TEXT("set-up: a user and an enemy"), User && Target))
		{
			return false;
		}
		if (Lane == 0 && !TestTrue(TEXT("set-up: the Boss is a Boss"), Target->IsBoss()))
		{
			return false;
		}
		if (Lane == 1)
		{
			Carry(Target, {{TEXT("immune_to_crowd_control"), 1.0f, TEXT("")}});
		}
		Carry(User, {{UCataclysmMovementSkill::MovementSwapsWithTargetStat, 1.0f,
					  Lane == 2 ? TEXT("Item.Weapon.Sword, Element.Death, Slot.Special") : PaleStrideRowTags}});
		UCataclysmMovementSkill* Skill = Grant<UCataclysmMovementSkill>(
			User, ECataclysmAbilitySlot::Movement, PaleStrideCell, PaleStrideTags, TEXT("Pale Stride"));
		const FVector TargetWas = Target->GetActorLocation();
		if (!TestTrue(FString::Printf(TEXT("set-up: Pale Stride is used at %s"), Which), Use(User, Skill)))
		{
			return false;
		}
		TestTrue(FString::Printf(TEXT("%s IS NOT SWAPPED: it has not moved"), Which), Apart(Target, TargetWas) < 5.0f);
		TestNull(FString::Printf(TEXT("and the skill swapped with nothing, for %s"), Which),
				 Skill->StrideSwappedWith.Get());
		TestTrue(FString::Printf(TEXT("and %s is still cut"), Which), LostBy(Target) > 0.0f);
	}
	return true;
}

// ==========================================================================
// Soul Lash: DTH-WHP-H-2
// ==========================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSoulLashTakesYouToTheFarthestTest,
	"Cataclysm.DeathDelivery.SoulLashTakesTheUserToTheFarthestEnemyStruckThroughTheOneOnTheLine",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * With the row: enemies 2 m and 4.5 m along +X, the near one on the line between the user and the far one. Soul Lash
 * strikes both and moves neither; the user passes through the near one's body and ends within 2 m of the far one.
 * CONTROL, no row, in a second lane: both are pulled toward the user and the user does not move.
 */
bool FCataclysmSoulLashTakesYouToTheFarthestTest::RunTest(const FString&)
{
	using namespace CataclysmDeathDeliveryTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	for (int32 Lane = 0; Lane < 2; ++Lane)
	{
		const bool bRow = Lane == 0;
		const FVector Origin(0.0f, LaneApart * Lane, 0.0f);
		ACataclysmEnemyCharacter* User = UserAt(World, Origin);
		ACataclysmEnemyCharacter* Near = EnemyAt(World, Origin + FVector(2.0f * M, 0.0f, 0.0f));
		ACataclysmEnemyCharacter* Far = EnemyAt(World, Origin + FVector(4.5f * M, 0.0f, 0.0f));
		if (!TestTrue(TEXT("set-up: a user and two enemies"), User && Near && Far))
		{
			return false;
		}
		if (bRow)
		{
			Carry(User, {{UCataclysmStrikeSkill::StrikePullsYouToFarthestStat, 1.0f, SoulLashRowTags}});
		}
		UCataclysmStrikeSkill* Lash = Grant<UCataclysmStrikeSkill>(
			User, ECataclysmAbilitySlot::Heavy, SoulLashCell, SoulLashTags, TEXT("Soul Lash"), SoulLashPercent);
		const FVector UserWas = User->GetActorLocation();
		const FVector NearWas = Near->GetActorLocation();
		const FVector FarWas = Far->GetActorLocation();
		if (!TestTrue(TEXT("set-up: Soul Lash is used"), Use(User, Lash))
			|| !TestTrue(TEXT("set-up: its swing lands"), RunUntil(World, [Lash]() { return Lash->SwingsMade > 0; })))
		{
			return false;
		}
		AddInfo(FString::Printf(TEXT("%s: the user moved %.1f cm and ended %.1f cm from the far enemy; the near enemy "
									 "moved %.1f cm, the far one %.1f cm"),
								bRow ? TEXT("row") : TEXT("control"), Apart(User, UserWas), Apart(User, Far->GetActorLocation()),
								Apart(Near, NearWas), Apart(Far, FarWas)));
		TestTrue(TEXT("both enemies are struck"), LostBy(Near) > 0.0f && LostBy(Far) > 0.0f);
		if (bRow)
		{
			TestTrue(TEXT("THE USER ENDS WITHIN 2 M OF THE FAR ENEMY"), Apart(User, Far->GetActorLocation()) < 2.0f * M);
			TestTrue(TEXT("PAST THE NEAR ONE, THROUGH ITS BODY"),
					 User->GetActorLocation().X - Origin.X > Near->GetActorLocation().X - Origin.X);
			TestTrue(TEXT("AND NEITHER ENEMY IS MOVED"), Apart(Near, NearWas) < 5.0f && Apart(Far, FarWas) < 5.0f);
		}
		else
		{
			TestTrue(TEXT("control: without the row the far enemy is pulled toward the user"),
					 Far->GetActorLocation().X < FarWas.X - 50.0f);
			TestTrue(TEXT("control: and the user does not move"), Apart(User, UserWas) < 5.0f);
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSoulLashStrikingNothingDoesNotMoveTest,
	"Cataclysm.DeathDelivery.SoulLashMovesNobodyWhenItStrikesNothingOrForARowOnAnotherSkill",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * With the row and no enemy in reach, Soul Lash does not move its user. And with the row scoped to the Death Whip's
 * special slot instead, an enemy 4.5 m along is pulled toward the user as it always was and the user does not move.
 */
bool FCataclysmSoulLashStrikingNothingDoesNotMoveTest::RunTest(const FString&)
{
	using namespace CataclysmDeathDeliveryTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	// NOTHING IN REACH: one enemy 8 m along, beyond the 5 m lash.
	{
		ACataclysmEnemyCharacter* User = UserAt(World, FVector::ZeroVector);
		ACataclysmEnemyCharacter* Beyond = EnemyAt(World, FVector(8.0f * M, 0.0f, 0.0f));
		if (!TestTrue(TEXT("set-up: a user and an enemy out of reach"), User && Beyond))
		{
			return false;
		}
		Carry(User, {{UCataclysmStrikeSkill::StrikePullsYouToFarthestStat, 1.0f, SoulLashRowTags}});
		UCataclysmStrikeSkill* Lash = Grant<UCataclysmStrikeSkill>(
			User, ECataclysmAbilitySlot::Heavy, SoulLashCell, SoulLashTags, TEXT("Soul Lash"), SoulLashPercent);
		const FVector UserWas = User->GetActorLocation();
		if (!TestTrue(TEXT("set-up: Soul Lash is used"), Use(User, Lash))
			|| !TestTrue(TEXT("set-up: its swing is made"), RunUntil(World, [Lash]() { return Lash->SwingsMade > 0; })))
		{
			return false;
		}
		TestEqual(TEXT("set-up: nothing is struck"), LostBy(Beyond), 0.0f, 0.01f);
		TestTrue(TEXT("STRIKING NOTHING, THE USER DOES NOT MOVE"), Apart(User, UserWas) < 5.0f);
	}

	// A ROW FOR ANOTHER SKILL.
	{
		const FVector Origin(0.0f, LaneApart, 0.0f);
		ACataclysmEnemyCharacter* User = UserAt(World, Origin);
		ACataclysmEnemyCharacter* Far = EnemyAt(World, Origin + FVector(4.5f * M, 0.0f, 0.0f));
		if (!TestTrue(TEXT("set-up: a user and an enemy"), User && Far))
		{
			return false;
		}
		Carry(User, {{UCataclysmStrikeSkill::StrikePullsYouToFarthestStat, 1.0f,
					  TEXT("Item.Weapon.Whip, Element.Death, Slot.Special")}});
		UCataclysmStrikeSkill* Lash = Grant<UCataclysmStrikeSkill>(
			User, ECataclysmAbilitySlot::Heavy, SoulLashCell, SoulLashTags, TEXT("Soul Lash"), SoulLashPercent);
		const FVector UserWas = User->GetActorLocation();
		const FVector FarWas = Far->GetActorLocation();
		if (!TestTrue(TEXT("set-up: Soul Lash is used"), Use(User, Lash))
			|| !TestTrue(TEXT("set-up: its swing lands"), RunUntil(World, [Lash]() { return Lash->SwingsMade > 0; })))
		{
			return false;
		}
		TestTrue(TEXT("control: a row on the special slot leaves the pull: the enemy is pulled"),
				 Far->GetActorLocation().X < FarWas.X - 50.0f);
		TestTrue(TEXT("control: and the user does not move"), Apart(User, UserWas) < 5.0f);
	}
	return true;
}

// ==========================================================================
// Requiem: DTH-WND-U-2
// ==========================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmRequiemRollsOutAsARingTest,
	"Cataclysm.DeathDelivery.RequiemRollsOutAsARingThatStrikesNearBeforeFarAndReachesTwentyMetres",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * With the row: enemies 3 m, 17 m and 18 m from the user, on three bearings. Once the ring is out, at 0.3 seconds its
 * edge has passed 3 m and not 17 m: the near enemy is struck and Crippled, and the two far ones are not. At the end of
 * its second, it has struck all three, the 18 m one beyond Requiem's own 14 m among them, each Crippled, and the use has
 * ended. CONTROL, no row, in a second lane: Requiem strikes its 14 m at once, so the 3 m enemy is struck in the frame it
 * connects and the 18 m one never is.
 */
bool FCataclysmRequiemRollsOutAsARingTest::RunTest(const FString&)
{
	using namespace CataclysmDeathDeliveryTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	// THE ROW.
	{
		ACataclysmEnemyCharacter* User = UserAt(World, FVector::ZeroVector);
		ACataclysmEnemyCharacter* Three = EnemyAt(World, FVector(3.0f * M, 0.0f, 0.0f));
		ACataclysmEnemyCharacter* Seventeen = EnemyAt(World, FVector(0.0f, 17.0f * M, 0.0f));
		ACataclysmEnemyCharacter* Eighteen = EnemyAt(World, FVector(-18.0f * M, 0.0f, 0.0f));
		if (!TestTrue(TEXT("set-up: a user and three enemies"), User && Three && Seventeen && Eighteen))
		{
			return false;
		}
		Carry(User, {{UCataclysmStrikeSkill::StrikeRollsOutAsARingStat, 1.0f, RequiemRowTags}});
		UCataclysmStrikeSkill* Requiem = Grant<UCataclysmStrikeSkill>(
			User, ECataclysmAbilitySlot::Heavy, RequiemCell, RequiemTags, TEXT("Requiem"), RequiemPercent);
		if (!TestTrue(TEXT("set-up: Requiem is used"), Use(User, Requiem))
			|| !TestTrue(TEXT("set-up: its ring goes out"),
						 RunUntil(World, [Requiem]() { return Requiem->IsRingTravelling(); })))
		{
			return false;
		}
		TestEqual(TEXT("NOTHING IS STRUCK AS THE RING SETS OUT"), LostBy(Three) + LostBy(Seventeen) + LostBy(Eighteen),
				  0.0f, 0.01f);

		CataclysmTestWorld::RunClock(World, 0.3f);
		AddInfo(FString::Printf(TEXT("at 0.3 s: lost %.1f, %.1f and %.1f"), LostBy(Three), LostBy(Seventeen),
								LostBy(Eighteen)));
		TestTrue(TEXT("AT 0.3 SECONDS THE ENEMY 3 M AWAY IS STRUCK"), LostBy(Three) > 0.0f);
		TestTrue(TEXT("and Crippled"), IsCrippled(Three));
		TestEqual(TEXT("AND THE ONE 17 M AWAY IS NOT YET"), LostBy(Seventeen), 0.0f, 0.01f);
		TestEqual(TEXT("nor the one 18 m away"), LostBy(Eighteen), 0.0f, 0.01f);

		CataclysmTestWorld::RunClock(World, 1.0f);
		TestTrue(TEXT("BY ITS END THE RING HAS STRUCK THE ENEMY 17 M AWAY"), LostBy(Seventeen) > 0.0f);
		TestTrue(TEXT("AND THE ONE 18 M AWAY, BEYOND REQUIEM'S OWN 14 M"), LostBy(Eighteen) > 0.0f);
		TestTrue(TEXT("each Crippled"), IsCrippled(Seventeen) && IsCrippled(Eighteen));
		TestFalse(TEXT("the ring is no longer travelling"), Requiem->IsRingTravelling());
		TestFalse(TEXT("and the use has ended"), Requiem->IsActive());
	}

	// CONTROL: NO ROW.
	{
		const FVector Origin(0.0f, 2.0f * LaneApart, 0.0f);
		ACataclysmEnemyCharacter* User = UserAt(World, Origin);
		ACataclysmEnemyCharacter* Three = EnemyAt(World, Origin + FVector(3.0f * M, 0.0f, 0.0f));
		ACataclysmEnemyCharacter* Eighteen = EnemyAt(World, Origin + FVector(-18.0f * M, 0.0f, 0.0f));
		if (!TestTrue(TEXT("set-up: the control's user and two enemies"), User && Three && Eighteen))
		{
			return false;
		}
		UCataclysmStrikeSkill* Requiem = Grant<UCataclysmStrikeSkill>(
			User, ECataclysmAbilitySlot::Heavy, RequiemCell, RequiemTags, TEXT("Requiem"), RequiemPercent);
		if (!TestTrue(TEXT("set-up: the control's Requiem is used"), Use(User, Requiem))
			|| !TestTrue(TEXT("set-up: its swing lands"), RunUntil(World, [Requiem]() { return Requiem->SwingsMade > 0; })))
		{
			return false;
		}
		TestTrue(TEXT("control: without the row the enemy 3 m away is struck in the frame the swing lands"),
				 LostBy(Three) > 0.0f);
		TestFalse(TEXT("control: and no ring travels"), Requiem->IsRingTravelling());
		CataclysmTestWorld::RunClock(World, 1.5f);
		TestEqual(TEXT("control: the enemy 18 m away is never struck"), LostBy(Eighteen), 0.0f, 0.01f);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmRequiemRingStrikesEachOnceTest,
	"Cataclysm.DeathDelivery.RequiemRingStrikesEachEnemyOnceEvenOneThatMovesOutAheadOfIt",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * With the row: an enemy 5 m away is struck as the edge passes it, then put 15 m out, ahead of the edge, which passes it
 * again; an enemy standing 15 m away from the start is struck once. The two lose the same: the moved one was struck
 * once. And a row scoped to the Death Wand's movement slot instead leaves Requiem a 14 m blast at once.
 */
bool FCataclysmRequiemRingStrikesEachOnceTest::RunTest(const FString&)
{
	using namespace CataclysmDeathDeliveryTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	// THE ROW.
	{
		ACataclysmEnemyCharacter* User = UserAt(World, FVector::ZeroVector);
		ACataclysmEnemyCharacter* Walker = EnemyAt(World, FVector(5.0f * M, 0.0f, 0.0f));
		ACataclysmEnemyCharacter* Stander = EnemyAt(World, FVector(0.0f, 15.0f * M, 0.0f));
		if (!TestTrue(TEXT("set-up: a user and two enemies"), User && Walker && Stander))
		{
			return false;
		}
		Carry(User, {{UCataclysmStrikeSkill::StrikeRollsOutAsARingStat, 1.0f, RequiemRowTags}});
		UCataclysmStrikeSkill* Requiem = Grant<UCataclysmStrikeSkill>(
			User, ECataclysmAbilitySlot::Heavy, RequiemCell, RequiemTags, TEXT("Requiem"), RequiemPercent);
		if (!TestTrue(TEXT("set-up: Requiem is used"), Use(User, Requiem))
			|| !TestTrue(TEXT("set-up: its ring goes out"),
						 RunUntil(World, [Requiem]() { return Requiem->IsRingTravelling(); })))
		{
			return false;
		}
		if (!TestTrue(TEXT("set-up: the enemy 5 m away is struck as the edge passes"),
					  RunUntil(World, [Walker]() { return LostBy(Walker) > 0.0f; }, 1.0f)))
		{
			return false;
		}
		const float FirstBlow = LostBy(Walker);
		PutAt(Walker, FVector(-15.0f * M, 0.0f, Walker->GetActorLocation().Z));
		CataclysmTestWorld::RunClock(World, 1.0f);
		AddInfo(FString::Printf(TEXT("the moved enemy lost %.1f (%.1f at the first blow); the standing one %.1f"),
								LostBy(Walker), FirstBlow, LostBy(Stander)));
		TestTrue(TEXT("set-up: the enemy standing 15 m away is struck"), LostBy(Stander) > 0.0f);
		TestEqual(TEXT("THE ENEMY THAT MOVED OUT AHEAD OF THE EDGE IS NOT STRUCK AGAIN"), LostBy(Walker), FirstBlow,
				  0.01f);
		TestEqual(TEXT("and it lost what the standing one lost, one blow"), LostBy(Walker), LostBy(Stander), 0.5f);
	}

	// A ROW FOR ANOTHER SKILL.
	{
		const FVector Origin(0.0f, 2.0f * LaneApart, 0.0f);
		ACataclysmEnemyCharacter* User = UserAt(World, Origin);
		ACataclysmEnemyCharacter* Three = EnemyAt(World, Origin + FVector(3.0f * M, 0.0f, 0.0f));
		ACataclysmEnemyCharacter* Seventeen = EnemyAt(World, Origin + FVector(-17.0f * M, 0.0f, 0.0f));
		if (!TestTrue(TEXT("set-up: a user and two enemies"), User && Three && Seventeen))
		{
			return false;
		}
		Carry(User, {{UCataclysmStrikeSkill::StrikeRollsOutAsARingStat, 1.0f,
					  TEXT("Item.Weapon.Wand, Element.Death, Slot.Movement")}});
		UCataclysmStrikeSkill* Requiem = Grant<UCataclysmStrikeSkill>(
			User, ECataclysmAbilitySlot::Heavy, RequiemCell, RequiemTags, TEXT("Requiem"), RequiemPercent);
		if (!TestTrue(TEXT("set-up: Requiem is used"), Use(User, Requiem))
			|| !TestTrue(TEXT("set-up: its swing lands"), RunUntil(World, [Requiem]() { return Requiem->SwingsMade > 0; })))
		{
			return false;
		}
		TestTrue(TEXT("control: a row on the movement slot leaves Requiem a blast: the 3 m enemy is struck at once"),
				 LostBy(Three) > 0.0f);
		TestFalse(TEXT("control: and no ring travels"), Requiem->IsRingTravelling());
		CataclysmTestWorld::RunClock(World, 1.5f);
		TestEqual(TEXT("control: the enemy 17 m away, beyond 14 m, is never struck"), LostBy(Seventeen), 0.0f, 0.01f);
	}
	return true;
}

// ==========================================================================
// Soul Herd: DTH-WHP-M-1
// ==========================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSoulHerdCarriesThePackTest,
	"Cataclysm.DeathDelivery.SoulHerdCarriesTheEnemiesNearWhereItLeapedToTwoMetresFromWhereItLands",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * With the row at 6 m, the leap going 12 m along +X: an enemy 3 m to the side of where the user leaps from is carried,
 * and ENDS 2 M FROM THE LANDING, NOT PULLED AGAIN by the landing's own 3 m pull (which would leave it against the user).
 * An enemy 8 m away (too far), a Boss (refused) and an enemy immune to crowd control and so to displacement (refused)
 * have not moved.
 *
 * AND THE ROW CHANGES NOTHING FOR AN ENEMY IT DID NOT CARRY: an enemy 4 m to the side of the landing, off the line the
 * carried enemy is set down on, ends where the same enemy ends in a CONTROL lane laid out the same with no row, within
 * 10 cm; and the landing's pull moved it at all, at least 50 cm (a threshold). Off that line because a carried enemy is
 * set down 2 m past the landing along the leap: an enemy 4 m past the landing ON the line was pulled from 400 cm to
 * 297.3 cm and stopped against the carried enemy's body (measured 2026-12-14), which no row of this batch decides.
 */
bool FCataclysmSoulHerdCarriesThePackTest::RunTest(const FString&)
{
	using namespace CataclysmDeathDeliveryTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	// Where the enemy the leap does not carry ends, from the landing, in each lane: [0] with the row, [1] the control.
	float WaitingEndsCm[2] = {-1.0f, -1.0f};
	for (int32 Lane = 0; Lane < 2; ++Lane)
	{
		const bool bRow = Lane == 0;
		const TCHAR* Which = bRow ? TEXT("with the row") : TEXT("control, no row");
		const FVector Origin(0.0f, LaneApart * Lane, 0.0f);
		ACataclysmEnemyCharacter* User = UserAt(World, Origin);
		ACataclysmEnemyCharacter* Carried = EnemyAt(World, Origin + FVector(0.0f, 3.0f * M, 0.0f));
		ACataclysmEnemyCharacter* Far = EnemyAt(World, Origin + FVector(0.0f, -8.0f * M, 0.0f));
		ACataclysmEnemyCharacter* Boss = EnemyAt(World, Origin + FVector(-3.0f * M, 0.5f * M, 0.0f),
												 ACataclysmEnemyCharacter::FirstBossRarityStep);
		ACataclysmEnemyCharacter* Immune = EnemyAt(World, Origin + FVector(2.0f * M, -2.0f * M, 0.0f));
		ACataclysmEnemyCharacter* Waiting = EnemyAt(World, Origin + FVector(12.0f * M, 4.0f * M, 0.0f));
		if (!TestTrue(FString::Printf(TEXT("set-up: a user and five enemies, %s"), Which),
					  User && Carried && Far && Boss && Immune && Waiting)
			|| !TestTrue(TEXT("set-up: the Boss is a Boss"), Boss->IsBoss()))
		{
			return false;
		}
		if (bRow)
		{
			Carry(User, {{UCataclysmMovementSkill::MovementLeapCarriesMetresStat, 6.0f, SoulHerdRowTags}});
		}
		Carry(Immune, {{TEXT("immune_to_crowd_control"), 1.0f, TEXT("")}});
		UCataclysmMovementSkill* Skill = Grant<UCataclysmMovementSkill>(
			User, ECataclysmAbilitySlot::Movement, SoulHerdCell, SoulHerdTags, TEXT("Soul Herd"));
		const FVector CarriedWas = Carried->GetActorLocation();
		const FVector FarWas = Far->GetActorLocation();
		const FVector BossWas = Boss->GetActorLocation();
		const FVector ImmuneWas = Immune->GetActorLocation();
		const FVector WaitingWas = Waiting->GetActorLocation();

		if (!TestTrue(FString::Printf(TEXT("set-up: Soul Herd is used, %s"), Which), Use(User, Skill)))
		{
			return false;
		}
		const FVector Landing = User->GetActorLocation();
		WaitingEndsCm[Lane] = Apart(Waiting, Landing);
		AddInfo(FString::Printf(TEXT("%s: the user landed %.1f cm along; the enemy 3 m from the start stood %.1f cm from "
									 "the landing; the enemy 4 m beside the landing ended %.1f cm from it, from %.1f"),
								Which, Landing.X - Origin.X, Apart(Carried, Landing), WaitingEndsCm[Lane],
								static_cast<float>(FVector::Dist2D(WaitingWas, Landing))));
		TestTrue(FString::Printf(TEXT("set-up: the leap went 12 m along +X, %s"), Which),
				 Apart(User, Origin + FVector(12.0f * M, 0.0f, 0.0f)) < 50.0f);
		TestTrue(FString::Printf(TEXT("%s: the landing's pull moved the enemy beside it at least 50 cm (a threshold)"),
								 Which),
				 WaitingEndsCm[Lane] < static_cast<float>(FVector::Dist2D(WaitingWas, Landing)) - 50.0f);
		TestTrue(FString::Printf(TEXT("%s: the enemy 8 m away is not carried"), Which), Apart(Far, FarWas) < 5.0f);
		TestTrue(FString::Printf(TEXT("%s: a Boss is not carried"), Which), Apart(Boss, BossWas) < 5.0f);
		TestTrue(FString::Printf(TEXT("%s: an enemy immune to displacement is not carried"), Which),
				 Apart(Immune, ImmuneWas) < 5.0f);
		if (bRow)
		{
			TestTrue(TEXT("THE ENEMY 3 M FROM WHERE THE USER LEAPED FROM IS CARRIED"),
					 Skill->EnemiesCarried.Num() == 1 && Skill->EnemiesCarried[0].Get() == Carried);
			TestTrue(TEXT("AND IT ENDS 2 M FROM THE LANDING, NOT PULLED A SECOND TIME"),
					 Apart(Carried, Landing) > 150.0f && Apart(Carried, Landing) < 250.0f);
		}
		else
		{
			TestEqual(TEXT("control: nothing is carried"), Skill->EnemiesCarried.Num(), 0);
			TestTrue(TEXT("control: the enemy 3 m from the start stays where it stood"),
					 Apart(Carried, CarriedWas) < 5.0f);
		}
	}
	AddInfo(FString::Printf(TEXT("the enemy beside the landing ended %.1f cm from it with the row, %.1f with none"),
							WaitingEndsCm[0], WaitingEndsCm[1]));
	TestEqual(TEXT("AND THE ROW CHANGES NOTHING FOR AN ENEMY IT DID NOT CARRY: it ends where the control's does"),
			  WaitingEndsCm[0], WaitingEndsCm[1], 10.0f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSoulHerdCarriesNothingWithoutTheRowTest,
	"Cataclysm.DeathDelivery.SoulHerdCarriesNothingWithoutTheRowOrWithARowForAnotherSkill",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** CONTROL: with no row, and with the row scoped to the Death Whip's special slot, the enemy 3 m away stays put. */
bool FCataclysmSoulHerdCarriesNothingWithoutTheRowTest::RunTest(const FString&)
{
	using namespace CataclysmDeathDeliveryTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	for (int32 Lane = 0; Lane < 2; ++Lane)
	{
		const FVector Origin(0.0f, LaneApart * Lane, 0.0f);
		ACataclysmEnemyCharacter* User = UserAt(World, Origin);
		ACataclysmEnemyCharacter* Near = EnemyAt(World, Origin + FVector(0.0f, 3.0f * M, 0.0f));
		if (!TestTrue(TEXT("set-up: a user and an enemy"), User && Near))
		{
			return false;
		}
		const TCHAR* Which = Lane == 0 ? TEXT("with no row") : TEXT("with the row on the special slot");
		if (Lane == 1)
		{
			Carry(User, {{UCataclysmMovementSkill::MovementLeapCarriesMetresStat, 6.0f,
						  TEXT("Item.Weapon.Whip, Element.Death, Slot.Special")}});
		}
		UCataclysmMovementSkill* Skill = Grant<UCataclysmMovementSkill>(
			User, ECataclysmAbilitySlot::Movement, SoulHerdCell, SoulHerdTags, TEXT("Soul Herd"));
		const FVector NearWas = Near->GetActorLocation();
		if (!TestTrue(FString::Printf(TEXT("set-up: Soul Herd is used, %s"), Which), Use(User, Skill)))
		{
			return false;
		}
		TestTrue(FString::Printf(TEXT("set-up: the leap went 12 m, %s"), Which),
				 Apart(User, Origin + FVector(12.0f * M, 0.0f, 0.0f)) < 50.0f);
		TestTrue(FString::Printf(TEXT("control: %s the enemy is not carried"), Which), Apart(Near, NearWas) < 5.0f);
		TestEqual(FString::Printf(TEXT("control: %s the skill carried nothing"), Which), Skill->EnemiesCarried.Num(), 0);
	}
	return true;
}

// ==========================================================================
// Wraithwalk: DTH-STF-M-5
// ==========================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmWraithwalkDriftsBackTest,
	"Cataclysm.DeathDelivery.WraithwalkDriftsBackToWhereItBeganStrikingEachEnemyOnEachPass",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * An enemy 5 m along +X, on the drift's line. With the row: the drift goes 12 m out, then back to where it began,
 * passing through the enemy both ways, and the walk struck it twice, once on each pass. CONTROL, with no row and with
 * the row on the Death Staff's special slot: the drift ends 12 m out and struck it once.
 */
bool FCataclysmWraithwalkDriftsBackTest::RunTest(const FString&)
{
	using namespace CataclysmDeathDeliveryTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	for (int32 Lane = 0; Lane < 3; ++Lane)
	{
		const bool bRow = Lane == 0;
		const FVector Origin(0.0f, LaneApart * Lane, 0.0f);
		ACataclysmEnemyCharacter* User = UserAt(World, Origin);
		ACataclysmEnemyCharacter* OnTheLine = EnemyAt(World, Origin + FVector(5.0f * M, 0.0f, 0.0f));
		if (!TestTrue(TEXT("set-up: a user and an enemy"), User && OnTheLine))
		{
			return false;
		}
		const TCHAR* Which = Lane == 0 ? TEXT("with the row")
			: Lane == 1				   ? TEXT("with no row")
									   : TEXT("with the row on the special slot");
		if (Lane == 0)
		{
			Carry(User, {{UCataclysmMovementSkill::MovementDriftsBackStat, 1.0f, WraithwalkRowTags}});
		}
		else if (Lane == 2)
		{
			Carry(User, {{UCataclysmMovementSkill::MovementDriftsBackStat, 1.0f,
						  TEXT("Item.Weapon.Staff, Element.Death, Slot.Special")}});
		}
		UCataclysmMovementSkill* Skill = Grant<UCataclysmMovementSkill>(
			User, ECataclysmAbilitySlot::Movement, WraithwalkCell, WraithwalkTags, TEXT("Wraithwalk"));
		FWayBackSeen Seen;
		if (!TestTrue(FString::Printf(TEXT("set-up: Wraithwalk is used, %s"), Which), UseAimedAhead(User, Skill))
			|| !TestTrue(FString::Printf(TEXT("set-up: the drift ends, %s"), Which),
						 WalkUntilTheUseEnds(World, User, Skill, 4.0f, Seen)))
		{
			return false;
		}
		AddInfo(FString::Printf(TEXT("%s: the user ended %.1f cm from where it began; the walk struck %d"), Which,
								Apart(User, Origin), Skill->EnemiesHit));
		TestTrue(FString::Printf(TEXT("%s: the enemy on the line is Crippled"), Which), IsCrippled(OnTheLine));
		if (bRow)
		{
			TestTrue(TEXT("THE DRIFT ENDS BACK WHERE IT BEGAN"), Apart(User, Origin) < 100.0f);
			TestTrue(TEXT("by its way back"), Skill->bDriftingBack);
			// THE GAME'S OWN FORCE TOOK IT BACK: the root motion on the walker's movement component pointed from where
			// the way back began toward where the walk began, at the walk's own speed, 12 m over its 1 second.
			AddInfo(FString::Printf(TEXT("the way back: force found %d, (%.1f, %.1f) cm/s, from %.1f cm along"),
									Seen.bFound ? 1 : 0, Seen.Force.X, Seen.Force.Y, Seen.From.X - Origin.X));
			FVector Back = Seen.Start - Seen.From;
			Back.Z = 0.0f;
			TestTrue(TEXT("THE GAME PUT A FORCE ON THE WALKER FOR ITS WAY BACK"), Seen.bFound);
			TestTrue(TEXT("pointing back toward where the walk began"),
					 Seen.bFound && FVector::DotProduct(Seen.Force.GetSafeNormal2D(), Back.GetSafeNormal()) > 0.99f);
			TestEqual(TEXT("at the walk's own speed"), static_cast<float>(Seen.Force.Size2D()), 12.0f * M, 1.0f);
			TestEqual(TEXT("AND THE ENEMY IT PASSED WAS STRUCK ONCE ON EACH PASS"), Skill->EnemiesHit, 2);
		}
		else
		{
			TestTrue(FString::Printf(TEXT("control: %s the drift ends 12 m out"), Which),
					 Apart(User, Origin + FVector(12.0f * M, 0.0f, 0.0f)) < 100.0f);
			TestFalse(FString::Printf(TEXT("control: %s there is no way back"), Which), Skill->bDriftingBack);
			TestEqual(FString::Printf(TEXT("control: %s the enemy was struck once"), Which), Skill->EnemiesHit, 1);
		}
	}
	return true;
}

// ==========================================================================
// Pale Vault: DTH-SPR-M-4
// ==========================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPaleVaultVaultsOverTest,
	"Cataclysm.DeathDelivery.PaleVaultVaultsOverTheEnemyAimedAtAndStrikesItForHalfAgain",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * With the row at 3 m, aimed at an enemy 6 m along +X: the user lands 3 m past it, 9 m along. The enemy vaulted takes
 * half as much again as an enemy 2 m from the landing takes from the same landing; both are Crippled; the enemy vaulted
 * has not moved. A SECOND LANE VAULTS A BOSS, which the coordinating session allowed on 2026-12-14: the user lands past
 * it and it has not moved.
 */
bool FCataclysmPaleVaultVaultsOverTest::RunTest(const FString&)
{
	using namespace CataclysmDeathDeliveryTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	for (int32 Lane = 0; Lane < 2; ++Lane)
	{
		const bool bBoss = Lane == 1;
		const FVector Origin(0.0f, LaneApart * Lane, 0.0f);
		ACataclysmEnemyCharacter* User = UserAt(World, Origin);
		ACataclysmEnemyCharacter* Aimed = EnemyAt(World, Origin + FVector(6.0f * M, 0.0f, 0.0f),
												  bBoss ? ACataclysmEnemyCharacter::FirstBossRarityStep : 0);
		ACataclysmEnemyCharacter* Beside = EnemyAt(World, Origin + FVector(9.0f * M, 2.0f * M, 0.0f));
		if (!TestTrue(TEXT("set-up: a user and two enemies"), User && Aimed && Beside))
		{
			return false;
		}
		const TCHAR* Which = bBoss ? TEXT("over a Boss") : TEXT("over an enemy");
		Carry(User, {{UCataclysmMovementSkill::MovementVaultsOverMetresStat, 3.0f, PaleVaultRowTags}});
		UCataclysmMovementSkill* Skill = Grant<UCataclysmMovementSkill>(
			User, ECataclysmAbilitySlot::Movement, PaleVaultCell, PaleVaultTags, TEXT("Pale Vault"), PaleVaultPercent);
		if (!Skill)
		{
			return false;
		}
		Skill->ClickedTarget = Aimed;
		const FVector AimedWas = Aimed->GetActorLocation();
		if (!TestTrue(FString::Printf(TEXT("set-up: Pale Vault is used, %s"), Which), Use(User, Skill)))
		{
			return false;
		}
		AddInfo(FString::Printf(TEXT("%s: the user landed %.1f cm along; the enemy vaulted lost %.1f, the one beside the "
									 "landing %.1f"),
								Which, User->GetActorLocation().X - Origin.X, LostBy(Aimed), LostBy(Beside)));
		TestTrue(FString::Printf(TEXT("%s: THE VAULT GOES OVER THE ENEMY AIMED AT"), Which),
				 Skill->VaultedOver.Get() == Aimed);
		TestTrue(FString::Printf(TEXT("%s: AND LANDS 3 M PAST IT"), Which),
				 Apart(User, Origin + FVector(9.0f * M, 0.0f, 0.0f)) < 60.0f);
		TestTrue(FString::Printf(TEXT("%s: the enemy vaulted has not moved"), Which), Apart(Aimed, AimedWas) < 5.0f);
		TestTrue(FString::Printf(TEXT("%s: both are Crippled"), Which), IsCrippled(Aimed) && IsCrippled(Beside));
		if (!bBoss && TestTrue(TEXT("set-up: the enemy beside the landing was struck"), LostBy(Beside) > 0.0f))
		{
			TestEqual(TEXT("THE ENEMY VAULTED TAKES 50% MORE THAN THE LANDING'S OWN BLOW"),
					  LostBy(Aimed) / LostBy(Beside), 1.5f, 0.02f);
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPaleVaultLeapsAsBeforeTest,
	"Cataclysm.DeathDelivery.PaleVaultLeapsAsBeforeWithoutTheRowOrWithARowForAnotherSkill",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * CONTROL: with no row, and with the row on the Death Spear's special slot, aimed at the same enemy 6 m along +X, the
 * user lands at that enemy rather than past it, vaults over nothing, and the enemy aimed at takes what an enemy beside
 * it takes from the same landing.
 */
bool FCataclysmPaleVaultLeapsAsBeforeTest::RunTest(const FString&)
{
	using namespace CataclysmDeathDeliveryTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	for (int32 Lane = 0; Lane < 2; ++Lane)
	{
		const FVector Origin(0.0f, LaneApart * Lane, 0.0f);
		ACataclysmEnemyCharacter* User = UserAt(World, Origin);
		ACataclysmEnemyCharacter* Aimed = EnemyAt(World, Origin + FVector(6.0f * M, 0.0f, 0.0f));
		ACataclysmEnemyCharacter* Beside = EnemyAt(World, Origin + FVector(6.5f * M, 2.0f * M, 0.0f));
		if (!TestTrue(TEXT("set-up: a user and two enemies"), User && Aimed && Beside))
		{
			return false;
		}
		const TCHAR* Which = Lane == 0 ? TEXT("with no row") : TEXT("with the row on the special slot");
		if (Lane == 1)
		{
			Carry(User, {{UCataclysmMovementSkill::MovementVaultsOverMetresStat, 3.0f,
						  TEXT("Item.Weapon.Spear, Element.Death, Slot.Special")}});
		}
		UCataclysmMovementSkill* Skill = Grant<UCataclysmMovementSkill>(
			User, ECataclysmAbilitySlot::Movement, PaleVaultCell, PaleVaultTags, TEXT("Pale Vault"), PaleVaultPercent);
		if (!Skill)
		{
			return false;
		}
		Skill->ClickedTarget = Aimed;
		if (!TestTrue(FString::Printf(TEXT("set-up: Pale Vault is used, %s"), Which), Use(User, Skill)))
		{
			return false;
		}
		TestNull(FString::Printf(TEXT("control: %s the leap vaults over nothing"), Which), Skill->VaultedOver.Get());
		TestTrue(FString::Printf(TEXT("control: %s the user does not land past the enemy"), Which),
				 User->GetActorLocation().X - Origin.X < 8.0f * M);
		if (TestTrue(TEXT("set-up: both enemies were struck"), LostBy(Aimed) > 0.0f && LostBy(Beside) > 0.0f))
		{
			TestEqual(FString::Printf(TEXT("control: %s the enemy aimed at takes the landing's own blow"), Which),
					  LostBy(Aimed) / LostBy(Beside), 1.0f, 0.02f);
		}
	}
	return true;
}

// ==========================================================================
// Wraith Knife: DTH-DAG-S-2
// ==========================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmWraithKnifeGoesToTheKnifeTest,
	"Cataclysm.DeathDelivery.WraithKnifeSecondPressTakesTheThrowerToTheKnifeAndCatchesIt",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * With the row: the knife is thrown along +X; a quarter of a second later, about 6 m out, the key is let go and pressed
 * again. The thrower is put where the knife was, the knife is caught (the use ends), and the press cost no mana.
 */
bool FCataclysmWraithKnifeGoesToTheKnifeTest::RunTest(const FString&)
{
	using namespace CataclysmDeathDeliveryTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	ACataclysmEnemyCharacter* User = UserAt(World, FVector::ZeroVector);
	if (!TestNotNull(TEXT("set-up: a user"), User))
	{
		return false;
	}
	Carry(User, {{UCataclysmProjectileSkill::ProjectileRecastGoesToItStat, 1.0f, WraithKnifeRowTags}});
	UCataclysmProjectileSkill* Skill = Grant<UCataclysmProjectileSkill>(
		User, ECataclysmAbilitySlot::Special, WraithKnifeCell, WraithKnifeTags, TEXT("Wraith Knife"));
	if (!TestTrue(TEXT("set-up: Wraith Knife is thrown"), UseAimedAhead(User, Skill)))
	{
		return false;
	}
	Fly(World, Skill, 0.25f);
	ACataclysmProjectile* Knife = Skill->InFlight.Get();
	if (!TestNotNull(TEXT("set-up: the knife is out"), Knife))
	{
		return false;
	}
	const FVector KnifeAt = Knife->GetActorLocation();
	const float ManaBefore = ManaOf(User);
	TestTrue(TEXT("set-up: the knife is a few metres out"), FVector::Dist2D(KnifeAt, FVector::ZeroVector) > 3.0f * M);

	PressAgain(User, Skill);
	AddInfo(FString::Printf(TEXT("the knife was %.1f cm out; the thrower ended %.1f cm from it"),
							FVector::Dist2D(KnifeAt, FVector::ZeroVector), Apart(User, KnifeAt)));
	TestTrue(TEXT("THE SECOND PRESS WENT TO THE KNIFE"), Skill->bWentToTheShot);
	TestTrue(TEXT("AND THE THROWER STANDS WHERE THE KNIFE WAS"), Apart(User, KnifeAt) < 60.0f);
	TestFalse(TEXT("AND THE KNIFE IS CAUGHT: the use has ended"), Skill->IsActive());
	TestEqual(TEXT("AND THE PRESS COST NOTHING"), ManaOf(User), ManaBefore, 0.01f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmWraithKnifePressAsBeforeTest,
	"Cataclysm.DeathDelivery.WraithKnifePressBehavesAsBeforeWithoutTheRowOrOnceTheKnifeIsCaught",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * CONTROL, the coordinating session's two lanes of 2026-12-14. Without the row, a press during the flight moves nobody,
 * the knife flies on, and a fresh use is refused. With the row, a press once the knife has come back and the cooldown
 * has passed is an ordinary throw: the thrower stays where it is and a new knife is out.
 */
bool FCataclysmWraithKnifePressAsBeforeTest::RunTest(const FString&)
{
	using namespace CataclysmDeathDeliveryTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	// WITHOUT THE ROW.
	{
		ACataclysmEnemyCharacter* User = UserAt(World, FVector::ZeroVector);
		if (!TestNotNull(TEXT("set-up: a user"), User))
		{
			return false;
		}
		UCataclysmProjectileSkill* Skill = Grant<UCataclysmProjectileSkill>(
			User, ECataclysmAbilitySlot::Special, WraithKnifeCell, WraithKnifeTags, TEXT("Wraith Knife"));
		if (!TestTrue(TEXT("set-up: Wraith Knife is thrown"), UseAimedAhead(User, Skill)))
		{
			return false;
		}
		Fly(World, Skill, 0.25f);
		ACataclysmProjectile* Knife = Skill->InFlight.Get();
		if (!TestNotNull(TEXT("set-up: the knife is out"), Knife))
		{
			return false;
		}
		PressAgain(User, Skill);
		TestTrue(TEXT("control: without the row a press during the flight moves nobody"),
				 Apart(User, FVector::ZeroVector) < 5.0f);
		TestFalse(TEXT("control: and goes to nothing"), Skill->bWentToTheShot);
		TestTrue(TEXT("control: and the knife flies on"), Skill->InFlight.Get() == Knife);
		TestFalse(TEXT("control: and a fresh use is refused"), Use(User, Skill));
	}

	// WITH THE ROW, A PRESS AFTER THE CATCH.
	{
		const FVector Origin(0.0f, LaneApart, 0.0f);
		ACataclysmEnemyCharacter* User = UserAt(World, Origin);
		if (!TestNotNull(TEXT("set-up: a second user"), User))
		{
			return false;
		}
		Carry(User, {{UCataclysmProjectileSkill::ProjectileRecastGoesToItStat, 1.0f, WraithKnifeRowTags}});
		UCataclysmProjectileSkill* Skill = Grant<UCataclysmProjectileSkill>(
			User, ECataclysmAbilitySlot::Special, WraithKnifeCell, WraithKnifeTags, TEXT("Wraith Knife"));
		if (!TestTrue(TEXT("set-up: Wraith Knife is thrown"), UseAimedAhead(User, Skill))
			|| !TestTrue(TEXT("set-up: the knife comes back to the hand"),
						 FlyUntil(World, Skill, [Skill]() { return !Skill->IsActive(); }, 3.0f)))
		{
			return false;
		}
		// PAST THE SKILL'S OWN COOLDOWN, read from it: this grant takes the Special slot's 5 seconds, not the 1.5 the
		// shipped Wraith Knife row states, and 1.6 seconds after the catch was 2.6 after the throw.
		CataclysmTestWorld::RunClock(World, Skill->GetBaseCooldown() + 0.1f);
		if (!TestTrue(TEXT("control: with the row, a press after the catch is a use"), UseAimedAhead(User, Skill)))
		{
			return false;
		}
		TestNotNull(TEXT("control: an ordinary throw: a new knife is out"), Skill->InFlight.Get());
		TestTrue(TEXT("control: and the thrower has not moved"), Apart(User, Origin) < 5.0f);
		TestFalse(TEXT("control: and the press went to nothing"), Skill->bWentToTheShot);
	}
	return true;
}

// ==========================================================================
// Soul Lance: DTH-SPR-S-1
// ==========================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSoulLanceRecalledTest,
	"Cataclysm.DeathDelivery.SoulLanceStaysWhereItStopsAndASecondPressRecallsItThroughWhatIsBetween",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * With the row at 6 s: the lance is thrown 14 m along +X and stops; the use runs on, the lance stands there and is drawn.
 * An enemy is then put 7 m along, between the lance and the thrower, so only the recall can strike it. A second press
 * recalls the lance: the marker goes, the recall strikes that enemy, and the use ends when the lance arrives.
 *
 * FERVOUR, a second lane 30 m off along +Y: a user given a Fervour pool throws through five enemies 2 to 10 m along and
 * is paid 4, Soul Lance's cap a throw; the recall back through the same five pays 4 more, 8 in all, because the recall
 * counts as a throw of its own for the cap (accepted by the coordinating session, 2026-12-14). Were the recall counted
 * in the throw's cap it would pay nothing, and the pool would hold 4.
 */
bool FCataclysmSoulLanceRecalledTest::RunTest(const FString&)
{
	using namespace CataclysmDeathDeliveryTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	ACataclysmEnemyCharacter* User = UserAt(World, FVector::ZeroVector);
	if (!TestNotNull(TEXT("set-up: a user"), User))
	{
		return false;
	}
	Carry(User, {{UCataclysmProjectileSkill::ProjectileStaysSecondsStat, 6.0f, SoulLanceRowTags}});
	UCataclysmProjectileSkill* Skill = Grant<UCataclysmProjectileSkill>(
		User, ECataclysmAbilitySlot::Special, SoulLanceCell, SoulLanceTags, TEXT("Soul Lance"));
	if (!TestTrue(TEXT("set-up: Soul Lance is thrown"), UseAimedAhead(User, Skill))
		|| !TestTrue(TEXT("THE LANCE STANDS WHERE IT STOPPED"),
					 FlyUntil(World, Skill, [Skill]() { return Skill->bLanceStands; }, 2.0f)))
	{
		return false;
	}
	AddInfo(FString::Printf(TEXT("the lance stands %.1f cm along"), Skill->LanceStandsAt.X));
	TestTrue(TEXT("about 14 m along"), FVector::Dist2D(Skill->LanceStandsAt, FVector(14.0f * M, 0.0f, 0.0f)) < 150.0f);
	TestTrue(TEXT("AND THE USE RUNS ON"), Skill->IsActive());
	TestNotNull(TEXT("AND THE LANCE IS DRAWN THERE"), Skill->DrawnLance.Get());

	ACataclysmEnemyCharacter* Between = EnemyAt(World, FVector(7.0f * M, 0.0f, 0.0f));
	if (!TestNotNull(TEXT("set-up: an enemy between"), Between))
	{
		return false;
	}
	CataclysmTestWorld::RunClock(World, 0.5f);
	TestEqual(TEXT("set-up: nothing has struck it yet"), LostBy(Between), 0.0f, 0.01f);

	PressAgain(User, Skill);
	TestEqual(TEXT("THE SECOND PRESS RECALLS THE LANCE"), Skill->Recalls, 1);
	TestFalse(TEXT("it no longer stands"), Skill->bLanceStands);
	TestNull(TEXT("and its marker is gone"), Skill->DrawnLance.Get());
	if (!TestTrue(TEXT("AND THE USE ENDS WHEN THE LANCE ARRIVES"),
				  FlyUntil(World, Skill, [Skill]() { return !Skill->IsActive(); }, 2.0f)))
	{
		return false;
	}
	AddInfo(FString::Printf(TEXT("the enemy between lost %.1f"), LostBy(Between)));
	TestTrue(TEXT("AND THE RECALL STRUCK THE ENEMY BETWEEN"), LostBy(Between) > 0.0f);

	// FERVOUR: THE RECALL PAYS TO ITS OWN CAP.
	{
		const FVector Lane(0.0f, 30.0f * M, 0.0f);
		ACataclysmEnemyCharacter* Fervent = UserAt(World, Lane);
		UAbilitySystemComponent* Pool = Fervent ? UCataclysmTargeting::AbilitySystemOf(Fervent) : nullptr;
		if (!TestNotNull(TEXT("set-up: a second user, with an ability system"), Pool))
		{
			return false;
		}
		Pool->AddAttributeSetSubobject(NewObject<UCataclysmClassResourceAttributeSet>(Fervent));
		Pool->SetNumericAttributeBase(UCataclysmClassResourceAttributeSet::GetMaxClassResourceAttribute(), 150.0f);
		Pool->SetNumericAttributeBase(UCataclysmClassResourceAttributeSet::GetClassResourceAttribute(), 0.0f);
		const auto FervourOf = [Pool]()
		{ return Pool->GetNumericAttribute(UCataclysmClassResourceAttributeSet::GetClassResourceAttribute()); };
		for (int32 Index = 1; Index <= 5; ++Index)
		{
			if (!TestNotNull(TEXT("set-up: an enemy in the line"),
							 EnemyAt(World, Lane + FVector(2.0f * Index * M, 0.0f, 0.0f))))
			{
				return false;
			}
		}
		Carry(Fervent, {{UCataclysmProjectileSkill::ProjectileStaysSecondsStat, 6.0f, SoulLanceRowTags}});
		UCataclysmProjectileSkill* Thrown = Grant<UCataclysmProjectileSkill>(
			Fervent, ECataclysmAbilitySlot::Special, SoulLanceCell, SoulLanceTags, TEXT("Soul Lance"));
		if (!TestTrue(TEXT("set-up: the second lance is thrown"), UseAimedAhead(Fervent, Thrown))
			|| !TestTrue(TEXT("set-up: and stands"),
						 FlyUntil(World, Thrown, [Thrown]() { return Thrown->bLanceStands; }, 2.0f)))
		{
			return false;
		}
		AddInfo(FString::Printf(TEXT("Fervour after the throw: %.2f"), FervourOf()));
		TestEqual(TEXT("THE THROW THROUGH FIVE PAID 4, ITS CAP"), FervourOf(), 4.0f, 0.01f);
		PressAgain(Fervent, Thrown);
		if (!TestTrue(TEXT("set-up: the recall arrives"),
					  FlyUntil(World, Thrown, [Thrown]() { return !Thrown->IsActive(); }, 2.0f)))
		{
			return false;
		}
		AddInfo(FString::Printf(TEXT("Fervour after the recall: %.2f"), FervourOf()));
		TestEqual(TEXT("THE RECALL THROUGH THE SAME FIVE PAID 4 MORE, A CAP OF ITS OWN"), FervourOf(), 8.0f, 0.01f);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSoulLanceStaysItsSecondsTest,
	"Cataclysm.DeathDelivery.SoulLanceGoesAfterSixSecondsThenAPressIsAThrowAndWithoutTheRowNothingStays",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * With the row and no second press: the lance stands, and once its 6 seconds are up it goes and the use ends; a press
 * after that is an ordinary throw (the coordinating session's R2, 2026-12-14). CONTROL, no row: nothing stands, and the
 * use ends when the lance stops.
 */
bool FCataclysmSoulLanceStaysItsSecondsTest::RunTest(const FString&)
{
	using namespace CataclysmDeathDeliveryTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	// WITH THE ROW AND NO SECOND PRESS.
	{
		ACataclysmEnemyCharacter* User = UserAt(World, FVector::ZeroVector);
		if (!TestNotNull(TEXT("set-up: a user"), User))
		{
			return false;
		}
		Carry(User, {{UCataclysmProjectileSkill::ProjectileStaysSecondsStat, 6.0f, SoulLanceRowTags}});
		UCataclysmProjectileSkill* Skill = Grant<UCataclysmProjectileSkill>(
			User, ECataclysmAbilitySlot::Special, SoulLanceCell, SoulLanceTags, TEXT("Soul Lance"));
		if (!TestTrue(TEXT("set-up: Soul Lance is thrown"), UseAimedAhead(User, Skill))
			|| !TestTrue(TEXT("set-up: the lance stands"),
						 FlyUntil(World, Skill, [Skill]() { return Skill->bLanceStands; }, 2.0f)))
		{
			return false;
		}
		CataclysmTestWorld::RunClock(World, 5.0f);
		TestTrue(TEXT("it still stands at 5 seconds"), Skill->bLanceStands && Skill->IsActive());
		CataclysmTestWorld::RunClock(World, 1.2f);
		TestFalse(TEXT("ONCE ITS 6 SECONDS ARE UP IT GOES"), Skill->bLanceStands);
		TestNull(TEXT("with its marker"), Skill->DrawnLance.Get());
		TestFalse(TEXT("AND THE USE HAS ENDED"), Skill->IsActive());
		if (!TestTrue(TEXT("A PRESS AFTER THAT IS A USE"), UseAimedAhead(User, Skill)))
		{
			return false;
		}
		TestNotNull(TEXT("an ordinary throw: a new lance is out"), Skill->InFlight.Get());
		TestEqual(TEXT("and nothing was recalled"), Skill->Recalls, 0);
	}

	// CONTROL, NO ROW.
	{
		ACataclysmEnemyCharacter* User = UserAt(World, FVector(0.0f, LaneApart, 0.0f));
		if (!TestNotNull(TEXT("set-up: a second user"), User))
		{
			return false;
		}
		UCataclysmProjectileSkill* Skill = Grant<UCataclysmProjectileSkill>(
			User, ECataclysmAbilitySlot::Special, SoulLanceCell, SoulLanceTags, TEXT("Soul Lance"));
		if (!TestTrue(TEXT("set-up: Soul Lance is thrown"), UseAimedAhead(User, Skill))
			|| !TestTrue(TEXT("control: without the row the use ends when the lance stops"),
						 FlyUntil(World, Skill, [Skill]() { return !Skill->IsActive(); }, 2.0f)))
		{
			return false;
		}
		TestFalse(TEXT("control: and nothing stands"), Skill->bLanceStands);
		TestNull(TEXT("control: and nothing is drawn"), Skill->DrawnLance.Get());
	}
	return true;
}

#endif // WITH_AUTOMATION_TESTS
