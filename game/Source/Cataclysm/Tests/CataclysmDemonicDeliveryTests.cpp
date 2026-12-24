// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmProjectile.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmSkillShape.h"
#include "AbilitySystem/CataclysmSkillSlots.h"
#include "AbilitySystem/CataclysmSkillTemplates.h"
#include "AbilitySystem/CataclysmStatPipeline.h"
#include "AbilitySystem/CataclysmTargeting.h"
#include "AbilitySystem/CataclysmTeams.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "Engine/TargetPoint.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Misc/ScopeExit.h"
#include "Tests/CataclysmTestWorld.h"

/**
 * The Demonic skill enchantments that change how a skill is delivered, accepted by the coordinating session on
 * 2026-12-14 (code only: no item rolls them until the design workbook's rows are written):
 *
 * - DEM-GAX-U-5, "Each turn of Pyroclasm carries you 1.5 meters toward the nearest enemy, so the spin travels through
 *   the pack". `strike_turns_carry_you_metres`.
 * - DEM-GS-P-6, "Unbroken leaps you to a point within 8 meters and plants you there". `buff_leaps_metres`.
 * - DEM-GAX-S-1, "Emberhurl carries you with the greataxe: you travel its 12 meters with it through the line and land
 *   where it turns, and it does not come back". `projectile_carries_you`.
 * - DEM-FST-U-4, "Living Pyre can be set on an enemy within 8 meters instead of you: it burns everything within 4
 *   meters of that enemy for 6 seconds and each hit it takes adds 8%, but you gain none of its immunities or healing".
 *   `aura_set_on_enemy_within_metres`.
 * - DEM-DAG-M-5, "Ashwalk becomes a 1 second flight as ash: you are untargetable, pass through enemies and roll 100%
 *   burn chance on each one you cross". `movement_blink_flies_seconds` and `burn_chance`.
 *
 * All under `Cataclysm.DemonicDelivery.`. EACH SKILL IS ITS WEAPON SKILLS CELL AND TAG CELL, VERBATIM, and each row is
 * scoped by the skill's three tags, as the workbook's row will be, so a row reaches the skill as the worn row will. EVERY
 * BODY IS A REAL CHARACTER, because a pass through bodies asks about capsules: the user on the players' side, the
 * enemies on the monsters' side. A skill used with no player controller is aimed along its user's facing, which is +X
 * here. The helpers are `CataclysmDeathDeliveryTests.cpp`'s, in a namespace of this file's own, since a unity build
 * joins .cpp files.
 */
namespace CataclysmDemonicDeliveryTest
{
	constexpr float M = 100.0f;
	constexpr float Health = 1000.0f;
	constexpr float LaneApart = 60.0f * M;

	/** Pyroclasm, the Demonic Greataxe's ultimate, verbatim, and its 150%. */
	constexpr const TCHAR* PyroclasmCell = TEXT("Radius=3.5; Angle=360; Duration=3; Interval=0.5; Burn=1; GroundRadius=5; "
												"GroundDuration=8; GroundPercent=12.5; FinalHitPercent=300");
	constexpr const TCHAR* PyroclasmTags = TEXT("Item.Weapon.Greataxe, Element.Demonic, Type.AOE.PointBlank, Type.Channel, "
												"Keyword.DoT.Burn, Type.AOE.Persistent, Type.Melee, Slot.Ultimate");
	constexpr const TCHAR* PyroclasmRowTags = TEXT("Item.Weapon.Greataxe, Element.Demonic, Slot.Ultimate");
	constexpr float PyroclasmPercent = 150.0f;

	/** Unbroken, the Demonic Greatsword's support, verbatim. */
	constexpr const TCHAR* UnbrokenCell =
		TEXT("Duration=10; MoreDamagePer=12.5; ScalingSource=Second; MostMoreDamage=50; MovingLosesMoreDamage=10; "
			 "Requires=Stationary; Immune=Displacement");
	constexpr const TCHAR* UnbrokenTags = TEXT("Item.Weapon.Greatsword, Element.Demonic, Type.Buff, Stat.Offense.Global, "
											   "Keyword.Stagger, Slot.Support");
	constexpr const TCHAR* UnbrokenRowTags = TEXT("Item.Weapon.Greatsword, Element.Demonic, Slot.Support");

	/** Ashwalk, the Demonic Dagger's movement, verbatim. */
	constexpr const TCHAR* AshwalkCell =
		TEXT("Mode=Blink; Range=9; Radius=2; Burn=1; GroundRadius=2; GroundDuration=3; GroundPercent=33.3");
	constexpr const TCHAR* AshwalkTags = TEXT("Item.Weapon.Dagger, Element.Demonic, Type.AOE.PointBlank, "
											  "Type.AOE.Persistent, Keyword.DoT.Burn, Type.Melee, Slot.Movement");
	constexpr const TCHAR* AshwalkRowTags = TEXT("Item.Weapon.Dagger, Element.Demonic, Slot.Movement");

	/** Emberhurl, the Demonic Greataxe's special, verbatim. */
	constexpr const TCHAR* EmberhurlCell = TEXT("Range=12; Radius=1.5; Pierce=99; Returns=1; Speed=1800; Burn=1; "
												"GroundRadius=1.5; GroundDuration=4; GroundPercent=25.0");
	constexpr const TCHAR* EmberhurlTags = TEXT("Item.Weapon.Greataxe, Element.Demonic, Type.Projectile, Keyword.DoT.Burn, "
												"Type.AOE.Persistent, Type.Ranged, Slot.Special");
	constexpr const TCHAR* EmberhurlRowTags = TEXT("Item.Weapon.Greataxe, Element.Demonic, Slot.Special");

	/** Living Pyre, the Demonic Fist's ultimate, verbatim. */
	constexpr const TCHAR* LivingPyreCell = TEXT("Radius=4; Duration=6; Interval=1; Burn=1; Immune=Stun, Slow, Displacement; "
												 "MoreDamagePer=8; ScalingSource=HitTaken; HealthFromHitTaken=25");
	constexpr const TCHAR* LivingPyreTags = TEXT("Item.Weapon.Fist, Element.Demonic, Type.AOE.Aura, Keyword.DoT.Burn, "
												 "Stat.Recovery.Leech, Trigger.OnHit, Slot.Ultimate");
	constexpr const TCHAR* LivingPyreRowTags = TEXT("Item.Weapon.Fist, Element.Demonic, Slot.Ultimate");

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
			// AN ULTIMATE COSTS 50 FERVOUR (`game/Data/SkillSlots.csv`), which these bodies have none of; the cost is not
			// what these tests are about. As `CataclysmWarEnchantC1Tests.cpp` grants.
			Granted->FervourCostOverride = 0.0f;
		}
		return Granted;
	}

	bool Use(const AActor* Who, const UGameplayAbility* Skill)
	{
		UCataclysmAbilitySystemComponent* System = SystemOf(Who);
		return System && Skill && System->TryActivateAbility(Skill->GetCurrentAbilitySpecHandle());
	}

	/**
	 * Use `Skill` aimed at `Point`. A test body has no player controller, and with none a skill aims at its user's own
	 * place (`UCataclysmSkillTemplate::AimPoint`), so the point is an `ATargetPoint` set as the skill's `ClickedTarget`,
	 * as `CataclysmDeathDeliveryTests.cpp` aims.
	 */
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

	bool Has(const AActor* Actor, const FGameplayTag& Tag)
	{
		const UAbilitySystemComponent* System = UCataclysmTargeting::AbilitySystemOf(Actor);
		return System && Tag.IsValid() && System->HasMatchingGameplayTag(Tag);
	}

	/**
	 * A FLIGHT, MOVED BY THE GAME'S OWN ROOT MOTION, as `CataclysmDeathDeliveryTests.cpp`'s `WalkUntilTheUseEnds` moves a
	 * walk: the test clock ticks timers only, so this ticks THE FLIER'S OWN MOVEMENT COMPONENT at sixty a second, which
	 * applies whatever force the game set and nothing else, and runs the clock each twentieth of a second. The test never
	 * steers the flier. `Halfway` is called once, the first time `HalfwaySeconds` have passed. Until the use ends or
	 * `Seconds` have passed.
	 */
	template <typename F>
	bool FlyUntilTheUseEnds(UWorld* World, ACharacter* Flier, UGameplayAbility* Skill, float Seconds,
							float HalfwaySeconds, F Halfway)
	{
		UCharacterMovementComponent* Moves = Flier ? Flier->GetCharacterMovement() : nullptr;
		if (!Moves)
		{
			return false;
		}
		const float Sixtieth = 1.0f / 60.0f;
		bool bCalled = false;
		for (float Spent = 0.0f; Spent < Seconds; Spent += 3.0f * Sixtieth)
		{
			if (!Skill->IsActive())
			{
				return true;
			}
			if (!bCalled && Spent >= HalfwaySeconds)
			{
				bCalled = true;
				Halfway();
			}
			for (int32 Tick = 0; Tick < 3; ++Tick)
			{
				Moves->TickComponent(Sixtieth, LEVELTICK_All, &Moves->PrimaryComponentTick);
			}
			CataclysmTestWorld::RunClock(World, 3.0f * Sixtieth, 3.0f * Sixtieth);
		}
		return !Skill->IsActive();
	}

	/**
	 * THE TEST CLOCK MOVES NO ACTOR, so a flying shot stands still under it. This steps whichever shot `Skill` has in the
	 * air at sixty steps a second, as its tick would, and runs the clock the same sixtieth, until `Done` answers true or
	 * `Seconds` have passed. `CataclysmDeathDeliveryTests.cpp`'s `FlyUntil`.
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
}

// ==========================================================================
// Pyroclasm: DEM-GAX-U-5
// ==========================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPyroclasmCarriesYouTowardTheNearestTest,
	"Cataclysm.DemonicDelivery.PyroclasmCarriesItsUserTowardTheNearestEnemyEachTurnAndStopsBesideIt",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * With the row: an enemy 6 m BEHIND the user (-X) and another 8 m ahead (+X), both outside the 3.5 m spin and its 5 m
 * faces +X, so the move follows the nearest enemy and not the aim. After the first swing the user has moved 1.5 m toward
 * the one behind and none toward the one ahead; by the end of the spin it stands beside the one behind, not inside it,
 * and that enemy has been struck. CONTROL, no row, in a second lane: the user does not move and strikes neither.
 */
bool FCataclysmPyroclasmCarriesYouTowardTheNearestTest::RunTest(const FString&)
{
	using namespace CataclysmDemonicDeliveryTest;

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
		ACataclysmEnemyCharacter* Behind = EnemyAt(World, Origin + FVector(-6.0f * M, 0.0f, 0.0f));
		ACataclysmEnemyCharacter* Ahead = EnemyAt(World, Origin + FVector(8.0f * M, 0.0f, 0.0f));
		if (!TestTrue(TEXT("set-up: a user and two enemies"), User && Behind && Ahead))
		{
			return false;
		}
		if (bRow)
		{
			Carry(User, {{UCataclysmStrikeSkill::StrikeTurnsCarryYouMetresStat, 1.5f, PyroclasmRowTags}});
		}
		UCataclysmStrikeSkill* Spin = Grant<UCataclysmStrikeSkill>(
			User, ECataclysmAbilitySlot::Ultimate, PyroclasmCell, PyroclasmTags, TEXT("Pyroclasm"), PyroclasmPercent);
		const FVector UserWas = User->GetActorLocation();
		const FVector BehindWas = Behind->GetActorLocation();
		if (!TestTrue(TEXT("set-up: Pyroclasm is used"), Use(User, Spin))
			|| !TestTrue(TEXT("set-up: its first swing is made"), RunUntil(World, [Spin]() { return Spin->SwingsMade > 0; })))
		{
			return false;
		}
		const float AfterFirstX = User->GetActorLocation().X - Origin.X;
		RunUntil(World, [Spin]() { return !Spin->IsActive(); }, 5.0f);
		AddInfo(FString::Printf(TEXT("PYROCLASM %s: after the first swing the user stood at %.1f cm along X; after %d "
									 "swings it had moved %.1f cm and stood %.1f cm from the enemy behind; that enemy "
									 "lost %.1f, the one ahead %.1f"),
								bRow ? TEXT("row") : TEXT("control"), AfterFirstX, Spin->SwingsMade,
								Apart(User, UserWas), Apart(User, Behind->GetActorLocation()), LostBy(Behind),
								LostBy(Ahead)));
		TestTrue(TEXT("set-up: the spin made more than one swing"), Spin->SwingsMade > 1);
		TestTrue(TEXT("neither enemy is moved"), Apart(Behind, BehindWas) < 5.0f);
		if (bRow)
		{
			TestEqual(TEXT("THE FIRST SWING CARRIES THE USER 1.5 M TOWARD THE NEAREST ENEMY, BEHIND IT"), AfterFirstX,
					  -150.0f, 10.0f);
			TestTrue(TEXT("BY THE END IT STANDS BESIDE THAT ENEMY"), Apart(User, Behind->GetActorLocation()) < 1.5f * M);
			TestTrue(TEXT("AND NOT INSIDE IT"), Apart(User, Behind->GetActorLocation()) > 50.0f);
			TestTrue(TEXT("AND THE SPIN STRUCK IT"), LostBy(Behind) > 0.0f);
			TestEqual(TEXT("and nothing it did struck the enemy ahead"), LostBy(Ahead), 0.0f, 0.01f);
		}
		else
		{
			TestTrue(TEXT("control: without the row the user does not move"), Apart(User, UserWas) < 5.0f);
			TestEqual(TEXT("control: and strikes neither enemy, both outside the spin"), LostBy(Behind) + LostBy(Ahead),
					  0.0f, 0.01f);
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPyroclasmNothingInReachDoesNotMoveTest,
	"Cataclysm.DemonicDelivery.PyroclasmMovesNobodyWithNoEnemyInReachOrForARowOnAnotherSkill",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * With the row and the only enemy 12 m away, beyond `CarriedTowardReachCm`, the user does not move. And with the row
 * scoped to the Demonic greataxe's special slot instead, an enemy 5 m away does not draw the user either.
 */
bool FCataclysmPyroclasmNothingInReachDoesNotMoveTest::RunTest(const FString&)
{
	using namespace CataclysmDemonicDeliveryTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	for (int32 Lane = 0; Lane < 2; ++Lane)
	{
		const bool bOutOfReach = Lane == 0;
		const FVector Origin(0.0f, LaneApart * Lane, 0.0f);
		ACataclysmEnemyCharacter* User = UserAt(World, Origin);
		ACataclysmEnemyCharacter* Enemy =
			EnemyAt(World, Origin + FVector((bOutOfReach ? 12.0f : 5.0f) * M, 0.0f, 0.0f));
		if (!TestTrue(TEXT("set-up: a user and an enemy"), User && Enemy))
		{
			return false;
		}
		Carry(User, {{UCataclysmStrikeSkill::StrikeTurnsCarryYouMetresStat, 1.5f,
					  bOutOfReach ? PyroclasmRowTags : TEXT("Item.Weapon.Greataxe, Element.Demonic, Slot.Special")}});
		UCataclysmStrikeSkill* Spin = Grant<UCataclysmStrikeSkill>(
			User, ECataclysmAbilitySlot::Ultimate, PyroclasmCell, PyroclasmTags, TEXT("Pyroclasm"), PyroclasmPercent);
		const FVector UserWas = User->GetActorLocation();
		if (!TestTrue(TEXT("set-up: Pyroclasm is used"), Use(User, Spin))
			|| !TestTrue(TEXT("set-up: it swings more than once"),
						 RunUntil(World, [Spin]() { return Spin->SwingsMade > 2; }, 3.0f)))
		{
			return false;
		}
		AddInfo(FString::Printf(TEXT("PYROCLASM %s: the user moved %.1f cm in %d swings"),
								bOutOfReach ? TEXT("enemy 12 m away") : TEXT("row on the special slot"),
								Apart(User, UserWas), Spin->SwingsMade));
		TestTrue(bOutOfReach ? TEXT("AN ENEMY BEYOND 10 M DOES NOT DRAW THE USER")
							 : TEXT("A ROW ON ANOTHER SLOT DOES NOT CARRY PYROCLASM'S USER"),
				 Apart(User, UserWas) < 5.0f);
	}
	return true;
}

// ==========================================================================
// Unbroken: DEM-GS-P-6
// ==========================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmUnbrokenLeapsThenPlantsTest,
	"Cataclysm.DemonicDelivery.UnbrokenLeapsEightMetresThroughAnEnemyAndStillCountsItsFirstSecond",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * With the row at 8 m, Unbroken aimed 20 m along +X with an enemy standing 4 m along on the line: the caster lands 8 m
 * along, past the enemy, through its body; the buff runs; and after 1.2 seconds standing there its tally holds 1, so
 * the leap did not count as a step. CONTROL, no row, in a second lane: the caster does not move, and its tally holds 1
 * as well.
 */
bool FCataclysmUnbrokenLeapsThenPlantsTest::RunTest(const FString&)
{
	using namespace CataclysmDemonicDeliveryTest;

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
		ACataclysmEnemyCharacter* OnTheLine = EnemyAt(World, Origin + FVector(4.0f * M, 0.0f, 0.0f));
		if (!TestTrue(TEXT("set-up: a user and an enemy on the line"), User && OnTheLine))
		{
			return false;
		}
		if (bRow)
		{
			Carry(User, {{UCataclysmSelfBuffSkill::BuffLeapsMetresStat, 8.0f, UnbrokenRowTags}});
		}
		UCataclysmSelfBuffSkill* Buff = Grant<UCataclysmSelfBuffSkill>(
			User, ECataclysmAbilitySlot::Support, UnbrokenCell, UnbrokenTags, TEXT("Unbroken"));
		const FVector UserWas = User->GetActorLocation();
		if (!TestTrue(TEXT("set-up: Unbroken is cast"),
					  UseAimedAt(User, Buff, Origin + FVector(20.0f * M, 0.0f, 0.0f))))
		{
			return false;
		}
		const float MovedCm = Apart(User, UserWas);
		const float AlongCm = static_cast<float>(User->GetActorLocation().X - Origin.X);
		CataclysmTestWorld::RunClock(World, 1.2f);
		AddInfo(FString::Printf(TEXT("UNBROKEN %s: the caster moved %.1f cm, to %.1f cm along X; the enemy stands at "
									 "%.1f; the buff is %s; after 1.2 s it grants %.2f%%"),
								bRow ? TEXT("row") : TEXT("control"), MovedCm, AlongCm,
								OnTheLine->GetActorLocation().X - Origin.X, Buff->IsActive() ? TEXT("running") : TEXT("over"),
								Buff->GrantedIncrease));
		TestTrue(TEXT("the buff runs"), Buff->IsActive());
		TestTrue(TEXT("STANDING STILL FOR A SECOND IS COUNTED, LEAP OR NO LEAP"), Buff->GrantedIncrease >= 12.5f);
		if (bRow)
		{
			TestEqual(TEXT("THE CASTER LEAPS 8 M TOWARD THE AIM, NO FARTHER"), AlongCm, 800.0f, 10.0f);
			TestEqual(TEXT("and the record of the leap says the same"),
					  static_cast<float>(FVector::Dist2D(Buff->LeaptFromThisCast, Buff->LeaptToThisCast)), 800.0f, 10.0f);
			TestTrue(TEXT("PAST THE ENEMY ON THE LINE, THROUGH ITS BODY"),
					 AlongCm > OnTheLine->GetActorLocation().X - Origin.X);
		}
		else
		{
			TestTrue(TEXT("control: without the row the caster does not move"), MovedCm < 5.0f);
		}
	}
	return true;
}

// ==========================================================================
// Ashwalk: DEM-DAG-M-5
// ==========================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmAshwalkFliesAndBurnsWhatItCrossesTest,
	"Cataclysm.DemonicDelivery.AshwalkFliesForASecondUntargetableAndTheRowsChanceBurnsEachEnemyItCrosses",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Ashwalk aimed 9 m along +X, with enemies standing on the line 3 m and 5.5 m along: outside the blink's own 2 m circles
 * at both ends, so only a crossing can strike them. THREE LANES.
 *
 * - FLIGHT AND THE ROW'S BURN CHANCE (`movement_blink_flies_seconds` 1 and `burn_chance` 100): half a second in, the
 *   caster is still flying, part of the way along and untargetable; when the flight ends it stands about 9 m along, and
 *   both enemies it crossed have been struck and are burning.
 * - FLIGHT ALONE: both are struck as they are crossed, and NEITHER BURNS. The crossing hit carries none of Ashwalk's own
 *   `Burn=1`, so the burn in the first lane is the row's chance and nothing else.
 * - CONTROL, NO ROW: the blink arrives at once, nothing flies, and neither enemy is struck.
 */
bool FCataclysmAshwalkFliesAndBurnsWhatItCrossesTest::RunTest(const FString&)
{
	using namespace CataclysmDemonicDeliveryTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);
	const TCHAR* LaneNames[] = {TEXT("flight and burn chance"), TEXT("flight alone"), TEXT("control")};

	for (int32 Lane = 0; Lane < 3; ++Lane)
	{
		const bool bFlies = Lane < 2;
		const bool bBurnChance = Lane == 0;
		const FVector Origin(0.0f, LaneApart * Lane, 0.0f);
		ACataclysmEnemyCharacter* User = UserAt(World, Origin);
		ACataclysmEnemyCharacter* First = EnemyAt(World, Origin + FVector(3.0f * M, 0.0f, 0.0f));
		ACataclysmEnemyCharacter* Second = EnemyAt(World, Origin + FVector(5.5f * M, 0.0f, 0.0f));
		if (!TestTrue(TEXT("set-up: a user and two enemies on the line"), User && First && Second))
		{
			return false;
		}
		if (bBurnChance)
		{
			Carry(User, {{UCataclysmMovementSkill::MovementBlinkFliesSecondsStat, 1.0f, AshwalkRowTags},
						 {TEXT("burn_chance"), 100.0f, AshwalkRowTags}});
		}
		else if (bFlies)
		{
			Carry(User, {{UCataclysmMovementSkill::MovementBlinkFliesSecondsStat, 1.0f, AshwalkRowTags}});
		}
		UCataclysmMovementSkill* Ash = Grant<UCataclysmMovementSkill>(
			User, ECataclysmAbilitySlot::Movement, AshwalkCell, AshwalkTags, TEXT("Ashwalk"));
		if (!TestTrue(TEXT("set-up: Ashwalk is used"), UseAimedAt(User, Ash, Origin + FVector(9.0f * M, 0.0f, 0.0f))))
		{
			return false;
		}
		const bool bFlyingAtOnce = Ash->bFlying;
		const float AlongAtOnce = static_cast<float>(User->GetActorLocation().X - Origin.X);
		bool bFlyingHalfway = false;
		bool bUntargetableHalfway = false;
		float AlongHalfway = -1.0f;
		const bool bEnded = FlyUntilTheUseEnds(World, User, Ash, 3.0f, 0.5f, [&]()
		{
			bFlyingHalfway = Ash->bFlying;
			bUntargetableHalfway = Has(User, UCataclysmSkillEffects::UntargetableTag());
			AlongHalfway = static_cast<float>(User->GetActorLocation().X - Origin.X);
		});
		const float AlongAtTheEnd = static_cast<float>(User->GetActorLocation().X - Origin.X);
		const bool bFirstBurns = Has(First, UCataclysmSkillEffects::BurnTag());
		const bool bSecondBurns = Has(Second, UCataclysmSkillEffects::BurnTag());
		AddInfo(FString::Printf(TEXT("ASHWALK %s: at the press flying %s at %.1f cm; half a second in flying %s, "
									 "untargetable %s, at %.1f cm; at the end %.1f cm along; the enemies crossed lost "
									 "%.1f and %.1f and are %s and %s"),
								LaneNames[Lane], bFlyingAtOnce ? TEXT("yes") : TEXT("no"), AlongAtOnce,
								bFlyingHalfway ? TEXT("yes") : TEXT("no"), bUntargetableHalfway ? TEXT("yes") : TEXT("no"),
								AlongHalfway, AlongAtTheEnd, LostBy(First), LostBy(Second),
								bFirstBurns ? TEXT("burning") : TEXT("not burning"),
								bSecondBurns ? TEXT("burning") : TEXT("not burning")));
		TestTrue(TEXT("the use ends"), bEnded);
		TestEqual(TEXT("the caster ends about 9 m along"), AlongAtTheEnd, 900.0f, 60.0f);
		if (bFlies)
		{
			TestTrue(TEXT("THE BLINK IS A FLIGHT: AT THE PRESS THE CASTER HAS NOT ARRIVED"), bFlyingAtOnce && AlongAtOnce < 50.0f);
			TestTrue(TEXT("HALF A SECOND IN IT IS STILL FLYING, PART OF THE WAY ALONG"),
					 bFlyingHalfway && AlongHalfway > 200.0f && AlongHalfway < 700.0f);
			TestTrue(TEXT("AND UNTARGETABLE"), bUntargetableHalfway);
			TestTrue(TEXT("BOTH ENEMIES IT CROSSED ARE STRUCK"), LostBy(First) > 0.0f && LostBy(Second) > 0.0f);
			if (bBurnChance)
			{
				TestTrue(TEXT("AND WITH THE ROW'S 100% BURN CHANCE BOTH BURN"), bFirstBurns && bSecondBurns);
			}
			else
			{
				TestTrue(TEXT("AND WITHOUT IT NEITHER BURNS: THE CROSSING CARRIES NONE OF THE SKILL'S OWN BURN"),
						 !bFirstBurns && !bSecondBurns);
			}
		}
		else
		{
			TestFalse(TEXT("control: the blink does not fly"), bFlyingAtOnce);
			TestEqual(TEXT("control: it arrives at once"), AlongAtOnce, 900.0f, 60.0f);
			TestEqual(TEXT("control: and strikes neither enemy on the line"), LostBy(First) + LostBy(Second), 0.0f, 0.01f);
		}
	}
	return true;
}

// ==========================================================================
// Emberhurl: DEM-GAX-S-1
// ==========================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEmberhurlCarriesItsThrowerTest,
	"Cataclysm.DemonicDelivery.EmberhurlCarriesItsThrowerTwelveMetresThroughTheLineAndDoesNotComeBack",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Emberhurl thrown along +X with enemies standing on the line 4 m and 8 m along. WITH THE ROW: a third of a second in,
 * the thrower has moved most of the way to 6 m with the axe; when the axe ends, it has flown one leg and not come back,
 * the thrower stands about 12 m along, past both enemies, through their bodies and outside them, and both were struck.
 * CONTROL, no row, in a second lane: the thrower does not move, and the axe flies out and back, two legs.
 */
bool FCataclysmEmberhurlCarriesItsThrowerTest::RunTest(const FString&)
{
	using namespace CataclysmDemonicDeliveryTest;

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
		ACataclysmEnemyCharacter* Near = EnemyAt(World, Origin + FVector(4.0f * M, 0.0f, 0.0f));
		ACataclysmEnemyCharacter* Far = EnemyAt(World, Origin + FVector(8.0f * M, 0.0f, 0.0f));
		if (!TestTrue(TEXT("set-up: a thrower and two enemies on the line"), User && Near && Far))
		{
			return false;
		}
		if (bRow)
		{
			Carry(User, {{UCataclysmProjectileSkill::ProjectileCarriesYouStat, 1.0f, EmberhurlRowTags}});
		}
		UCataclysmProjectileSkill* Hurl = Grant<UCataclysmProjectileSkill>(
			User, ECataclysmAbilitySlot::Special, EmberhurlCell, EmberhurlTags, TEXT("Emberhurl"));
		if (!TestTrue(TEXT("set-up: Emberhurl is thrown"), UseAimedAt(User, Hurl, Origin + FVector(20.0f * M, 0.0f, 0.0f))))
		{
			return false;
		}
		ACataclysmProjectile* Axe = Hurl->InFlight.Get();
		if (!TestNotNull(TEXT("set-up: the axe is in the air"), Axe))
		{
			return false;
		}
		const bool bCarryingAtOnce = Axe->IsCarryingItsFirer();
		// THE LEGS ARE READ WHEN IT FINISHES: a finished axe lingers only 0.01 s, less than one tick of the clock below,
		// so by the time the flight loop looks again it is gone. `Finish` tells `OnFinished` on every path.
		// Shared, so an axe that finished after this lane's scope cannot write to a dead local.
		const TSharedRef<int32> LegsHeard = MakeShared<int32>(-1);
		Axe->OnFinished.AddLambda([LegsHeard](ACataclysmProjectile* Done) { *LegsHeard = Done->LegsFlown(); });
		FlyUntil(World, Hurl, []() { return false; }, 1.0f / 3.0f);
		const float AlongAThird = static_cast<float>(User->GetActorLocation().X - Origin.X);
		FlyUntil(World, Hurl, [Axe]() { return !IsValid(Axe) || Axe->bFinished; }, 3.0f);
		const bool bEnded = !IsValid(Axe) || Axe->bFinished;
		const int32 Legs = *LegsHeard;
		const float AlongAtTheEnd = static_cast<float>(User->GetActorLocation().X - Origin.X);
		AddInfo(FString::Printf(TEXT("EMBERHURL %s: carrying at the throw %s; a third of a second in the thrower stood at "
									 "%.1f cm; when the axe ended (%s) after %d legs it stood at %.1f cm, %.1f cm from the "
									 "far enemy; the enemies lost %.1f and %.1f"),
								bRow ? TEXT("row") : TEXT("control"), bCarryingAtOnce ? TEXT("yes") : TEXT("no"),
								AlongAThird, bEnded ? TEXT("ended") : TEXT("still flying"), Legs, AlongAtTheEnd,
								Apart(User, Far->GetActorLocation()), LostBy(Near), LostBy(Far)));
		TestTrue(TEXT("the axe ends"), bEnded);
		TestTrue(TEXT("both enemies on the line are struck"), LostBy(Near) > 0.0f && LostBy(Far) > 0.0f);
		if (bRow)
		{
			TestTrue(TEXT("THE AXE CARRIES ITS THROWER FROM THE THROW"), bCarryingAtOnce);
			TestTrue(TEXT("A THIRD OF A SECOND IN, THE THROWER HAS TRAVELLED WITH IT"),
					 AlongAThird > 400.0f && AlongAThird < 800.0f);
			TestEqual(TEXT("IT LANDS WHERE THE AXE TURNS, ABOUT 12 M ALONG"), AlongAtTheEnd, 1200.0f, 100.0f);
			TestEqual(TEXT("AND THE AXE DOES NOT COME BACK: ONE LEG"), Legs, 1);
			TestTrue(TEXT("and the thrower ends outside the far enemy's body"), Apart(User, Far->GetActorLocation()) > 50.0f);
		}
		else
		{
			TestFalse(TEXT("control: the axe carries nobody"), bCarryingAtOnce);
			TestTrue(TEXT("control: the thrower does not move"), FMath::Abs(AlongAtTheEnd) < 5.0f);
			TestEqual(TEXT("control: the axe flies out and back, two legs"), Legs, 2);
		}
	}
	return true;
}

// ==========================================================================
// Living Pyre: DEM-FST-U-4
// ==========================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmLivingPyreSetOnAnEnemyTest,
	"Cataclysm.DemonicDelivery.LivingPyreSetOnAnEnemyBurnsAroundItCountsItsHitsAndGivesYouNothing",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Living Pyre used aimed at an enemy 6 m along +X, with a second enemy 3 m beyond it (inside the pyre's 4 m round that
 * enemy, 9 m from the user) and a third 2 m behind the user (inside 4 m of the user, 8 m from the enemy aimed at). The
 * pulses are driven by `Pulse` and the blows by the shared `UCataclysmSkillTemplate::NoteBlowTaken` the damage pipeline
 * calls, as `CataclysmSkillTemplateTests.cpp`'s Living Pyre tests drive them, so each figure is one pulse's. TWO LANES.
 *
 * - WITH THE ROW (`aura_set_on_enemy_within_metres` 8): the pyre is set on the enemy aimed at. A pulse strikes it and
 *   the one beyond it and not the one behind the user. A blow on the user counts nothing and gives back no health; a
 *   blow on the enemy it is set on counts one, and the next pulse is 8% hotter. The user is not immune to a stun. Then
 *   THE ENEMY DIES and its body is moved 20 m away: a blow on it counts nothing more, and the next pulse still strikes
 *   the enemy beyond it, at the same 8%, so the pyre stayed where that enemy died.
 * - CONTROL, NO ROW: the pyre is on the user. A pulse strikes the enemy behind the user and neither of the others; a
 *   blow on the user counts one and gives back health; the user is immune to a stun.
 */
bool FCataclysmLivingPyreSetOnAnEnemyTest::RunTest(const FString&)
{
	using namespace CataclysmDemonicDeliveryTest;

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
		ACataclysmEnemyCharacter* Aimed = EnemyAt(World, Origin + FVector(6.0f * M, 0.0f, 0.0f));
		ACataclysmEnemyCharacter* Beyond = EnemyAt(World, Origin + FVector(9.0f * M, 0.0f, 0.0f));
		ACataclysmEnemyCharacter* Behind = EnemyAt(World, Origin + FVector(-2.0f * M, 0.0f, 0.0f));
		UCataclysmAbilitySystemComponent* UserSystem = SystemOf(User);
		if (!TestTrue(TEXT("set-up: a user and three enemies"), User && Aimed && Beyond && Behind && UserSystem))
		{
			return false;
		}
		if (bRow)
		{
			Carry(User, {{UCataclysmAuraSkill::AuraSetOnEnemyWithinMetresStat, 8.0f, LivingPyreRowTags}});
		}
		UCataclysmAuraSkill* Pyre = Grant<UCataclysmAuraSkill>(
			User, ECataclysmAbilitySlot::Ultimate, LivingPyreCell, LivingPyreTags, TEXT("Living Pyre"));
		if (!TestTrue(TEXT("set-up: Living Pyre is used"), UseAimedAt(User, Pyre, Aimed->GetActorLocation())))
		{
			return false;
		}

		// ONE PULSE, measured on all three.
		const auto PulseOnce = [&](float& OnAimed, float& OnBeyond, float& OnBehind)
		{
			const float A = LostBy(Aimed), B = LostBy(Beyond), C = LostBy(Behind);
			Pyre->Pulse();
			OnAimed = LostBy(Aimed) - A;
			OnBeyond = LostBy(Beyond) - B;
			OnBehind = LostBy(Behind) - C;
		};
		float FirstAimed = 0.0f, FirstBeyond = 0.0f, FirstBehind = 0.0f;
		PulseOnce(FirstAimed, FirstBeyond, FirstBehind);
		const int32 CountedAfterThePulse = Pyre->BlowsTaken;

		// A BLOW ON THE USER, hurt to half first so health can come back.
		UserSystem->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetHealthAttribute(), Health / 2.0f);
		UCataclysmSkillTemplate::NoteBlowTaken(User, Behind, /*bWasMelee=*/true, /*bWasDamageOverTime=*/false, 200.0f);
		const int32 CountedAfterTheUsersBlow = Pyre->BlowsTaken;
		const float Returned = Pyre->HealthReturned;
		// AND A TICK OF DAMAGE OVER TIME ON THE USER, which is not a hit (ruled 2026-12-17).
		UCataclysmSkillTemplate::NoteBlowTaken(User, Behind, /*bWasMelee=*/false, /*bWasDamageOverTime=*/true, 200.0f);
		const int32 CountedAfterATickOnTheUser = Pyre->BlowsTaken;
		const float ReturnedAfterATick = Pyre->HealthReturned;
		const bool bImmuneToStun = UCataclysmSkillTemplate::IsImmuneTo(User, TEXT("Stun"));

		AddInfo(FString::Printf(TEXT("LIVING PYRE %s: set on an enemy %s; the first pulse took %.2f from the enemy aimed "
									 "at, %.2f from the one beyond it, %.2f from the one behind the user; a blow on the "
									 "user counted %d and gave back %.1f; the user is %s"),
								bRow ? TEXT("row") : TEXT("control"), Pyre->IsSetOnAnEnemy() ? TEXT("yes") : TEXT("no"),
								FirstAimed, FirstBeyond, FirstBehind, CountedAfterTheUsersBlow, Returned,
								bImmuneToStun ? TEXT("immune to a stun") : TEXT("not immune to a stun")));
		if (!bRow)
		{
			TestFalse(TEXT("control: the pyre is on the user"), Pyre->IsSetOnAnEnemy());
			TestTrue(TEXT("control: a pulse strikes the enemy behind the user and neither of the others"),
					 FirstBehind > 0.0f && FirstAimed == 0.0f && FirstBeyond == 0.0f);
			TestEqual(TEXT("control: a blow on the user counts one"), CountedAfterTheUsersBlow, 1);
			TestTrue(TEXT("control: and gives back health"), Returned > 0.0f);
			TestEqual(TEXT("CONTROL: A TICK OF DAMAGE OVER TIME ON THE USER IS NOT A HIT: IT COUNTS NOTHING"),
					  CountedAfterATickOnTheUser, 1);
			TestEqual(TEXT("CONTROL: AND GIVES NO HEALTH BACK"), ReturnedAfterATick, Returned, 0.001f);
			TestTrue(TEXT("control: the user is immune to a stun"), bImmuneToStun);
			continue;
		}

		TestTrue(TEXT("THE PYRE IS SET ON THE ENEMY AIMED AT"), Pyre->IsSetOnAnEnemy() && Pyre->Host.Get() == Aimed);
		TestTrue(TEXT("A PULSE STRIKES IT AND THE ONE BEYOND IT, AND NOT THE ONE BEHIND THE USER"),
				 FirstAimed > 0.0f && FirstBeyond > 0.0f && FirstBehind == 0.0f);
		TestEqual(TEXT("ITS OWN PULSE ON THE ENEMY IT IS SET ON COUNTS NOTHING"), CountedAfterThePulse, 0);
		TestEqual(TEXT("A BLOW ON THE USER COUNTS NOTHING"), CountedAfterTheUsersBlow, 0);
		TestEqual(TEXT("AND GIVES BACK NO HEALTH"), Returned, 0.0f, 0.001f);
		TestFalse(TEXT("AND THE USER IS NOT IMMUNE TO A STUN"), bImmuneToStun);

		// A BLOW ON THE ENEMY IT IS SET ON.
		UCataclysmSkillTemplate::NoteBlowTaken(Aimed, User, /*bWasMelee=*/true, /*bWasDamageOverTime=*/false, 50.0f);
		const int32 CountedAfterItsBlow = Pyre->BlowsTaken;
		// AND A TICK OF DAMAGE OVER TIME ON THAT ENEMY, which is not a hit (ruled 2026-12-17).
		UCataclysmSkillTemplate::NoteBlowTaken(Aimed, User, /*bWasMelee=*/false, /*bWasDamageOverTime=*/true, 50.0f);
		const int32 CountedAfterATickOnIt = Pyre->BlowsTaken;
		float SecondAimed = 0.0f, SecondBeyond = 0.0f, SecondBehind = 0.0f;
		PulseOnce(SecondAimed, SecondBeyond, SecondBehind);

		// THE ENEMY DIES, and its body is moved 20 m away.
		UCataclysmSkillEffects::MarkDead(Aimed);
		Aimed->SetActorLocation(Origin + FVector(6.0f * M, 20.0f * M, 0.0f));
		UCataclysmSkillTemplate::NoteBlowTaken(Aimed, User, /*bWasMelee=*/true, /*bWasDamageOverTime=*/false, 50.0f);
		const int32 CountedAfterItDied = Pyre->BlowsTaken;
		float ThirdAimed = 0.0f, ThirdBeyond = 0.0f, ThirdBehind = 0.0f;
		PulseOnce(ThirdAimed, ThirdBeyond, ThirdBehind);
		AddInfo(FString::Printf(TEXT("LIVING PYRE row: a blow on the enemy it is set on counted %d; the next pulse took "
									 "%.2f from the one beyond (first %.2f, %.3f times); once that enemy died and its body "
									 "was moved, a blow on it counted %d and the next pulse took %.2f from the one beyond "
									 "and %.2f from the one behind the user"),
								CountedAfterItsBlow, SecondBeyond, FirstBeyond,
								FirstBeyond > 0.0f ? SecondBeyond / FirstBeyond : 0.0f, CountedAfterItDied, ThirdBeyond,
								ThirdBehind));
		TestEqual(TEXT("A BLOW ON THE ENEMY IT IS SET ON COUNTS ONE"), CountedAfterItsBlow, 1);
		TestEqual(TEXT("A TICK OF DAMAGE OVER TIME ON IT IS NOT A HIT: IT COUNTS NOTHING"), CountedAfterATickOnIt, 1);
		TestEqual(TEXT("AND THE NEXT PULSE IS 8% HOTTER"), SecondBeyond, FirstBeyond * 1.08f, FirstBeyond * 0.01f);
		TestEqual(TEXT("ONCE THAT ENEMY IS DEAD, A BLOW ON IT COUNTS NOTHING MORE"), CountedAfterItDied, 1);
		TestEqual(TEXT("AND THE PYRE STAYS WHERE IT DIED, STILL 8% HOTTER: THE ONE BEYOND IS STRUCK"), ThirdBeyond,
				  FirstBeyond * 1.08f, FirstBeyond * 0.01f);
		TestEqual(TEXT("and the one behind the user still is not"), ThirdBehind, 0.0f, 0.001f);
	}
	return true;
}

#endif // WITH_AUTOMATION_TESTS
