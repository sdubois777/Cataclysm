// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmClassResourceAttributeSet.h"
#include "AbilitySystem/CataclysmMinion.h"
#include "AbilitySystem/CataclysmNecromancerArmy.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmSkillShape.h"
#include "AbilitySystem/CataclysmSkillSlots.h"
#include "AbilitySystem/CataclysmSkillTemplate.h"
#include "AbilitySystem/CataclysmSkillTemplates.h"
#include "AbilitySystem/CataclysmStatPipeline.h"
#include "AbilitySystem/CataclysmTargeting.h"
#include "AbilitySystem/CataclysmTeams.h"
#include "AbilitySystem/CataclysmTether.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "Engine/TargetPoint.h"
#include "Engine/World.h"
#include "GameFramework/Controller.h"
#include "Items/CataclysmItem.h"
#include "Misc/ScopeExit.h"
#include "Tests/CataclysmTestWorld.h"

/**
 * The second batch of War and Death skill enchantments that change how a skill is delivered, accepted by the
 * coordinating session on 2026-12-19 (code only: no item rolls them until the design workbook's rows are written):
 *
 * - WAR-GAX-M-1, "After landing, your Savage Leap leaps again to the nearest enemy within 8 metres, up to 2 more times,
 *   each slam dealing 30% less damage". `movement_leap_chain_reach_metres` and `movement_leap_chain_leaps`.
 * - WAR-XB-M-1, "Aimed at an enemy, your Grapple pulls the enemy to you instead, and the trip mine is left where it
 *   stood". Reel's `movement_hauls_the_enemy_in`, on a row naming Grapple.
 * - WAR-SPR-M-3, "Your Cavalry Charge impales up to 3 enemies and carries them all". `shape_max_targets`, data only.
 * - DTH-ALL-A-4, "Your Pall of Ending stands around your nearest permanent minion instead of you, and is 30%-50% wider".
 *   `aura_stands_around_permanent_minion`; the width is `area_of_effect`, which every aura already reads.
 * - DTH-STF-U-4, "Your Bone Choir calls one mage at your feet and one where you aim, joined by a line of grave-cold that
 *   Cripples every enemy crossing it 40% for 2 seconds". `summon_joined_by_a_line_cripple_percent`.
 *
 * All under `Cataclysm.WarDeathDeliveryTwo.`. EACH SKILL IS ITS WEAPON SKILLS CELL AND TAG CELL, VERBATIM, and each row is
 * scoped by the skill's tags as the workbook's row will be. The user is on the players' side and the enemies on the
 * monsters'. The helpers are `CataclysmWarDeathDeliveryTests.cpp`'s, in a namespace of this file's own, since a unity
 * build joins .cpp files.
 */
namespace CataclysmWarDeathDeliveryTwoTest
{
	constexpr float M = 100.0f;
	constexpr float Health = 100000.0f;
	constexpr float LaneApart = 80.0f * M;

	/** Savage Leap, the War Greataxe's movement, verbatim. */
	constexpr const TCHAR* SavageLeapCell = TEXT("Mode=Leap; Range=10; Radius=5; Ailment=Bleed; Stagger=1");
	constexpr const TCHAR* SavageLeapTags = TEXT("Item.Weapon.Greataxe, Element.War, Type.AOE.PointBlank, "
												 "Keyword.DoT.Bleed, Keyword.CC, Type.Melee, Keyword.Stagger, "
												 "Slot.Movement");
	constexpr const TCHAR* SavageLeapRowTags = TEXT("Item.Weapon.Greataxe, Element.War, Slot.Movement");

	/** Grapple, the War Crossbow's movement, verbatim. */
	constexpr const TCHAR* GrappleCell = TEXT("Mode=Charge; Range=14; Radius=1.5; LeavesTrapAtDeparture=1; "
											  "TrapBlastRadius=3; PassesThroughEnemies=1");
	constexpr const TCHAR* GrappleTags = TEXT("Item.Weapon.Crossbow, Element.War, Keyword.CC, Type.Trap, Type.Melee, "
											  "Keyword.Charge, Slot.Movement");
	constexpr const TCHAR* GrappleRowTags = TEXT("Item.Weapon.Crossbow, Element.War, Slot.Movement");

	/** Cavalry Charge, the War Spear's movement, verbatim. */
	constexpr const TCHAR* CavalryChargeCell =
		TEXT("Mode=Charge; Range=8; Radius=1.5; MaxTargets=1; PassesThroughEnemies=1; ForcedMovement=Drag; "
			 "SetsOffTrapsWithin=3");
	constexpr const TCHAR* CavalryChargeTags = TEXT("Item.Weapon.Spear, Element.War, Type.Strike, Type.Melee, Keyword.CC, "
													"Type.Trap, Keyword.Charge, Slot.Movement");
	constexpr const TCHAR* CavalryChargeRowTags = TEXT("Item.Weapon.Spear, Element.War, Slot.Movement");

	/** Pall of Ending, Death's aura, verbatim. Every weapon's, so its row names no weapon. */
	constexpr const TCHAR* PallCell = TEXT("Radius=10; Interval=1; Effect=Weaken; EffectMagnitude=15; AllyMoreDamage=10");
	constexpr const TCHAR* PallTags =
		TEXT("Element.Death, Type.AOE.Aura, Type.Debuff, Stat.Offense.Global, Stat.Resource.Mana, Slot.Aura");
	constexpr const TCHAR* PallRowTags = TEXT("Element.Death, Slot.Aura");

	/** Bone Choir, the Death Staff's ultimate, verbatim, and its 300%. */
	constexpr const TCHAR* BoneChoirCell = TEXT("Range=12; Count=2; Radius=5; Minions=SkeletalMage:2; FervourReserve=10; "
												"Permanent=1; Effect=Cripple; EffectMagnitude=20; EffectDuration=2; "
												"MinionsLayEffect=1");
	constexpr const TCHAR* BoneChoirTags = TEXT("Item.Weapon.Staff, Element.Death, Type.Spell, Type.Minion, Type.Summon, "
												"Keyword.Summon, Type.AOE.PointBlank, Type.Debuff, "
												"Stat.Resource.ClassResource, Type.Ranged, Keyword.CC, Slot.Ultimate");
	constexpr const TCHAR* BoneChoirRowTags = TEXT("Item.Weapon.Staff, Element.Death, Slot.Ultimate");
	constexpr float BoneChoirPercent = 300.0f;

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
				// AND A CLASS RESOURCE POOL OF 150 FOR THE USER, so a summon has room to reserve.
				if (Team == ECataclysmTeam::Players)
				{
					// THE USER'S OWN BRAIN STOPPED: it is a creature's body, and its brain would attack the enemy beside
					// it while the clock runs, a blow no skill dealt. Unpossessing clears the brain's timer
					// (`ACataclysmEnemyController::OnUnPossess`).
					if (AController* Brain = Made->GetController())
					{
						Brain->UnPossess();
					}
					if (!System->GetSet<UCataclysmClassResourceAttributeSet>())
					{
						System->AddAttributeSetSubobject(NewObject<UCataclysmClassResourceAttributeSet>(Made));
					}
					System->SetNumericAttributeBase(UCataclysmClassResourceAttributeSet::GetMaxClassResourceAttribute(),
													150.0f);
					System->SetNumericAttributeBase(UCataclysmClassResourceAttributeSet::GetClassResourceAttribute(),
													150.0f);
				}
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

	/** Whether `Actor` carries the status named `Name` (`Cripple`, `Weaken`). */
	bool Carries(const AActor* Actor, const TCHAR* Name)
	{
		return UCataclysmSkillEffects::HasTag(Actor, UCataclysmSkillShapes::StatusTagFor(Name));
	}

	/** A permanent Barrow Guard of `Commander`'s at `Where`, owned by it, which makes it an ally. */
	ACataclysmMinion* PermanentMinionAt(AActor* Commander, const FVector& Where)
	{
		ACataclysmMinion* Minion =
			ACataclysmMinion::Spawn(Commander, Where, /*Lifetime=*/60.0f, /*bBurns=*/false, TEXT("BarrowGuard"));
		if (Minion)
		{
			Minion->SetOwner(Commander);
			UCataclysmNecromancerArmy::MakePermanent(Minion);
		}
		return Minion;
	}
}

// ==========================================================================
// Savage Leap: WAR-GAX-M-1
// ==========================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSavageLeapLeapsOnTest,
	"Cataclysm.WarDeathDeliveryTwo.SavageLeapLeapsOnToTheNearestUnstruckEnemyTwiceAtSeventyPercent",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Savage Leap aimed 6 m ahead. A at the landing; E 3 m to its side, inside the 5 m slam; B 7 m to the same side,
 * outside the slam and inside the 8 m reach; C 13 m to that side, 6 m or so past B; D 30 m away. LANE 0, the rows (8 m,
 * 2 leaps): the first slam strikes A and E; the leap goes on to B, not to E, which is nearer and struck, and slams it,
 * then to C and slams it, and stops: two leaps. B's and C's blows are each 70% of A's, so the share does not compound.
 * E, inside B's slam too, is struck once: it has lost what A has, A being outside every later slam and both bleeding
 * alike. D is untouched, and the user ends beside C. LANE 1, the rows and nothing but A within 8 m of the landing (B at 12 m):
 * no leap, the use ends at once and the user stands where it landed. LANE 2, CONTROL, no rows, lane 0's bodies: B and C
 * are untouched. LANE 3, the rows and `can_shotgun`, A at the landing and B 7 m from it and nothing else in reach: the
 * leap never goes to the enemy just slammed, which it stands at (overruled 2026-12-19), so it goes A, B, A: B takes 70%
 * once and A 70% more on top of the first slam, and never A, A, which would be 100% + 70% + 70% on A.
 */
bool FCataclysmSavageLeapLeapsOnTest::RunTest(const FString&)
{
	using namespace CataclysmWarDeathDeliveryTwoTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	for (int32 Lane = 0; Lane < 4; ++Lane)
	{
		const bool bRows = Lane != 2;
		const bool bShotgun = Lane == 3;
		const FVector Origin(0.0f, LaneApart * Lane, 0.0f);
		const FVector Landing = Origin + FVector(6.0f * M, 0.0f, 0.0f);
		ACataclysmEnemyCharacter* User = UserAt(World, Origin);
		ACataclysmEnemyCharacter* A = EnemyAt(World, Landing);
		const bool bOnlyAAndB = Lane == 1 || Lane == 3;
		ACataclysmEnemyCharacter* E =
			bOnlyAAndB ? nullptr : EnemyAt(World, Landing + FVector(0.0f, 3.0f * M, 0.0f));
		ACataclysmEnemyCharacter* B =
			EnemyAt(World, Landing + FVector(0.0f, (Lane == 1 ? 12.0f : 7.0f) * M, 0.0f));
		ACataclysmEnemyCharacter* C =
			bOnlyAAndB ? nullptr : EnemyAt(World, Landing + FVector(0.0f, 13.0f * M, 0.0f));
		ACataclysmEnemyCharacter* D = EnemyAt(World, Landing + FVector(30.0f * M, 0.0f, 0.0f));
		if (!TestTrue(TEXT("set-up: a user and the enemies"), User && A && B && D && (bOnlyAAndB || (E && C))))
		{
			return false;
		}
		if (bShotgun)
		{
			Carry(User, {{UCataclysmMovementSkill::MovementLeapChainReachMetresStat, 8.0f, SavageLeapRowTags},
						 {UCataclysmMovementSkill::MovementLeapChainLeapsStat, 2.0f, SavageLeapRowTags},
						 {UCataclysmSkillTemplate::CanShotgunStat, 1.0f, SavageLeapRowTags}});
		}
		else if (bRows)
		{
			Carry(User, {{UCataclysmMovementSkill::MovementLeapChainReachMetresStat, 8.0f, SavageLeapRowTags},
						 {UCataclysmMovementSkill::MovementLeapChainLeapsStat, 2.0f, SavageLeapRowTags}});
		}
		UCataclysmMovementSkill* Leap = Grant<UCataclysmMovementSkill>(
			User, ECataclysmAbilitySlot::Movement, SavageLeapCell, SavageLeapTags, TEXT("Savage Leap"));
		if (!TestTrue(TEXT("set-up: Savage Leap is used at the landing"), UseAimedAt(User, Leap, Landing)))
		{
			return false;
		}
		// EACH BLOW READ IN THE FRAME IT LANDS, before a Bleed has ticked.
		const float FirstSlam = LostBy(A);
		const float FirstOnE = E ? LostBy(E) : 0.0f;
		const FVector LandedAt = User->GetActorLocation();
		const bool bActiveAfterTheLanding = Leap->IsActive();
		RunUntil(World, [Leap]() { return Leap->LeapsChained >= 1 || !Leap->IsActive(); }, 2.0f);
		const float OnB = LostBy(B);
		const float AOnFirstLeap = LostBy(A);
		RunUntil(World, [Leap]() { return Leap->LeapsChained >= 2 || !Leap->IsActive(); }, 2.0f);
		const float OnC = C ? LostBy(C) : 0.0f;
		const float AOnSecondLeap = LostBy(A);
		const float EAfter = E ? LostBy(E) : 0.0f;
		RunUntil(World, [Leap]() { return !Leap->IsActive(); }, 2.0f);

		AddInfo(FString::Printf(TEXT("SAVAGE LEAP lane %d: %d leaps chained; A %.1f then %.1f then %.1f; E %.1f then "
									 "%.1f; B %.1f; C %.1f; D %.1f; the user ends %.0f cm from C and %.0f cm from "
									 "the landing"),
								Lane, Leap->LeapsChained, FirstSlam, AOnFirstLeap, AOnSecondLeap, FirstOnE, EAfter, OnB,
								OnC, LostBy(D), C ? Apart(User, C->GetActorLocation()) : -1.0f,
								Apart(User, LandedAt)));
		TestTrue(TEXT("the first slam strikes the enemy at the landing"), FirstSlam > 0.0f);
		TestFalse(TEXT("the use has ended"), Leap->IsActive());
		TestEqual(TEXT("the enemy 30 m away is never struck"), LostBy(D), 0.0f, 0.01f);
		if (Lane == 0)
		{
			TestEqual(TEXT("TWO LEAPS ARE CHAINED"), Leap->LeapsChained, 2);
			TestTrue(TEXT("THE FIRST GOES ON TO B, 7 M FROM THE LANDING, AT 70% OF THE FIRST SLAM"),
					 FMath::IsNearlyEqual(OnB, 0.7f * FirstSlam, 0.02f * FirstSlam));
			TestTrue(TEXT("THE SECOND TO C, ALSO AT 70% OF THE FIRST: THE SHARE DOES NOT COMPOUND"),
					 FMath::IsNearlyEqual(OnC, 0.7f * FirstSlam, 0.02f * FirstSlam));
			TestTrue(TEXT("E IS STRUCK BY THE FIRST SLAM"), FirstOnE > 0.0f);
			// A AND E WERE STRUCK ALIKE BY THE FIRST SLAM AND BLEED ALIKE; A IS OUTSIDE EVERY LATER SLAM. A second blow on E
			// would put it 70% of a slam ahead of A.
			TestTrue(TEXT("AND NOT AGAIN BY B'S SLAM, WHICH REACHES IT: EACH ENEMY ONCE A USE"),
					 FMath::Abs(EAfter - AOnSecondLeap) < 0.1f * FirstSlam);
			TestTrue(TEXT("THE USER ENDS BESIDE C, within 2 m"), Apart(User, C->GetActorLocation()) < 2.0f * M);
		}
		else if (Lane == 1)
		{
			TestFalse(TEXT("WITH NO OTHER ENEMY WITHIN 8 M THE USE ENDS AS THE LANDING ENDS"), bActiveAfterTheLanding);
			TestEqual(TEXT("no leap is chained"), Leap->LeapsChained, 0);
			TestEqual(TEXT("the enemy 12 m away is untouched"), OnB, 0.0f, 0.01f);
			TestTrue(TEXT("and the user stands where it landed"), Apart(User, LandedAt) < 5.0f);
		}
		else if (Lane == 2)
		{
			TestEqual(TEXT("control: without the rows no leap is chained"), Leap->LeapsChained, 0);
			TestEqual(TEXT("control: and B and C are untouched"), OnB + OnC, 0.0f, 0.01f);
		}
		else
		{
			TestEqual(TEXT("with can_shotgun two leaps are chained"), Leap->LeapsChained, 2);
			TestTrue(TEXT("THE FIRST GOES TO B, NOT TO A, WHICH IT STANDS AT: B TAKES 70% OF THE FIRST SLAM"),
					 FMath::IsNearlyEqual(OnB, 0.7f * FirstSlam, 0.02f * FirstSlam));
			TestTrue(TEXT("and A is not struck by that leap"), FMath::IsNearlyEqual(AOnFirstLeap, FirstSlam,
																					  0.05f * FirstSlam + 1.0f));
			TestTrue(TEXT("THE SECOND GOES BACK TO A, WHICH AN EARLIER SLAM STRUCK: A TAKES 70% MORE"),
					 FMath::IsNearlyEqual(AOnSecondLeap - AOnFirstLeap, 0.7f * FirstSlam, 0.05f * FirstSlam));
			TestTrue(TEXT("and the user ends beside A"), Apart(User, A->GetActorLocation()) < 2.0f * M);
		}
	}
	return true;
}

// ==========================================================================
// Grapple: WAR-XB-M-1
// ==========================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmGrappleHaulsTest,
	"Cataclysm.WarDeathDeliveryTwo.GrapplePullsTheAimedEnemyToYouAndLeavesTheMineWhereItStood",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Grapple aimed 10 m ahead. LANE 0, Reel's haul row on a row naming Grapple and an enemy at the aim, the path clear:
 * the user stays where it stood; the aimed enemy is pulled more than 7 m, to within 3 m of the user; the trip mine is
 * left within half a metre of where the aimed enemy stood. LANE 3, the row, the enemy at the aim and one between, 5 m
 * ahead on the line: the one between is struck and stays where it stood, since Grapple drags nothing, and the aimed
 * enemy is pulled until it meets that body, as every pull stops at a body in its way, ending within 1.5 m of it.
 * LANE 1, the row and no enemy at the aim: an ordinary Grapple, the user moves and the mine is left where it stood.
 * LANE 2, CONTROL, no row, lane 3's enemies: the user moves, and the mine is left where it stood.
 */
bool FCataclysmGrappleHaulsTest::RunTest(const FString&)
{
	using namespace CataclysmWarDeathDeliveryTwoTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	for (int32 Lane = 0; Lane < 4; ++Lane)
	{
		const bool bRow = Lane != 2;
		const bool bEnemyAimedAt = Lane != 1;
		const bool bOneBetween = Lane == 2 || Lane == 3;
		const FVector Origin(0.0f, LaneApart * Lane, 0.0f);
		const FVector Aim = Origin + FVector(10.0f * M, 0.0f, 0.0f);
		ACataclysmEnemyCharacter* User = UserAt(World, Origin);
		ACataclysmEnemyCharacter* Aimed = bEnemyAimedAt ? EnemyAt(World, Aim) : nullptr;
		ACataclysmEnemyCharacter* Between = bOneBetween ? EnemyAt(World, Origin + FVector(5.0f * M, 0.0f, 0.0f))
														: nullptr;
		if (!TestTrue(TEXT("set-up: a user and the enemies"),
					  User && (!bEnemyAimedAt || Aimed) && (!bOneBetween || Between)))
		{
			return false;
		}
		if (bRow)
		{
			Carry(User, {{UCataclysmMovementSkill::MovementHaulsTheEnemyInStat, 1.0f, GrappleRowTags}});
		}
		UCataclysmMovementSkill* Grapple = Grant<UCataclysmMovementSkill>(
			User, ECataclysmAbilitySlot::Movement, GrappleCell, GrappleTags, TEXT("Grapple"));
		const FVector UserWas = User->GetActorLocation();
		const FVector AimedWas = Aimed ? Aimed->GetActorLocation() : FVector::ZeroVector;
		const FVector BetweenWas = Between ? Between->GetActorLocation() : FVector::ZeroVector;
		if (!TestTrue(TEXT("set-up: Grapple is used"), UseAimedAt(User, Grapple, Aim)))
		{
			return false;
		}
		RunUntil(World, [Grapple]() { return !Grapple->IsActive(); }, 2.0f);
		const FVector UserIs = User->GetActorLocation();
		const ACataclysmMinion* Mine = Grapple->DepartureTrapLeft;
		const FVector MineAt = Mine ? Mine->GetActorLocation() : FVector(1.0e9f);
		AddInfo(FString::Printf(TEXT("GRAPPLE lane %d: the user moved %.1f cm; the aimed enemy moved %.1f cm and stands "
									 "%.1f cm from the user, lost %.1f; the one between moved %.1f cm and lost %.1f; "
									 "the mine stands %.1f cm from where the aimed enemy stood and %.1f cm from where the "
									 "user stood"),
								Lane, Apart(User, UserWas), Aimed ? Apart(Aimed, AimedWas) : -1.0f,
								Aimed ? Apart(Aimed, UserIs) : -1.0f, Aimed ? LostBy(Aimed) : -1.0f,
								Between ? Apart(Between, BetweenWas) : -1.0f, Between ? LostBy(Between) : -1.0f,
								static_cast<float>(FVector::Dist2D(MineAt, AimedWas)),
								static_cast<float>(FVector::Dist2D(MineAt, UserWas))));
		TestNotNull(TEXT("a trip mine is left"), Mine);
		if (Lane == 0 || Lane == 3)
		{
			TestTrue(TEXT("THE USER STAYS WHERE IT STOOD"), Apart(User, UserWas) < 10.0f);
			TestTrue(TEXT("THE AIMED ENEMY IS STRUCK"), LostBy(Aimed) > 0.0f);
			TestTrue(TEXT("THE MINE IS LEFT WHERE THE AIMED ENEMY STOOD"), FVector::Dist2D(MineAt, AimedWas) < 50.0f);
		}
		if (Lane == 0)
		{
			TestTrue(TEXT("THE AIMED ENEMY IS PULLED MORE THAN 7 M"), Apart(Aimed, AimedWas) > 7.0f * M);
			TestTrue(TEXT("TO WITHIN 3 M OF THE USER"), Apart(Aimed, UserIs) < 3.0f * M);
		}
		else if (Lane == 3)
		{
			TestTrue(TEXT("THE ENEMY BETWEEN IS STRUCK"), LostBy(Between) > 0.0f);
			TestTrue(TEXT("AND STAYS WHERE IT STOOD: GRAPPLE DRAGS NOTHING"), Apart(Between, BetweenWas) < 10.0f);
			TestTrue(TEXT("THE AIMED ENEMY IS PULLED MORE THAN 3 M"), Apart(Aimed, AimedWas) > 3.0f * M);
			TestTrue(TEXT("UNTIL IT MEETS THE BODY BETWEEN: WITHIN 1.5 M OF IT"),
					 Apart(Aimed, Between->GetActorLocation()) < 1.5f * M);
		}
		else
		{
			TestTrue(bRow ? TEXT("with no enemy aimed at, the user grapples as Grapple does")
						  : TEXT("control: without the row the user grapples toward the aim"),
					 Apart(User, UserWas) > 5.0f * M);
			TestTrue(TEXT("and the mine is left where the user stood"), FVector::Dist2D(MineAt, UserWas) < 50.0f);
		}
	}
	return true;
}

// ==========================================================================
// Cavalry Charge: WAR-SPR-M-3
// ==========================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmCavalryChargeCarriesThreeTest,
	"Cataclysm.WarDeathDeliveryTwo.CavalryChargeWithTwoMoreTargetsImpalesThreeAndCarriesThemAll",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * THE ROW IS DATA ONLY: `shape_max_targets` plus 2 on a row naming Cavalry Charge, which the shape rows already apply to
 * a movement skill's `MaxTargets`. Cavalry Charge aimed 8 m ahead, enemies on its line at 2, 3.5 and 5 m and a fourth
 * at 6.5 m. LANE 0, the row: the first three are struck and each is carried to within 3 m of where the user stopped; the
 * fourth is not struck. LANE 1, CONTROL, no row: only the first is struck, and the second and third stay where they stood.
 */
bool FCataclysmCavalryChargeCarriesThreeTest::RunTest(const FString&)
{
	using namespace CataclysmWarDeathDeliveryTwoTest;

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
		TArray<ACataclysmEnemyCharacter*> OnTheLine;
		TArray<FVector> StoodAt;
		for (const float Metres : {2.0f, 3.5f, 5.0f, 6.5f})
		{
			StoodAt.Add(Origin + FVector(Metres * M, 0.0f, 0.0f));
			OnTheLine.Add(EnemyAt(World, StoodAt.Last()));
		}
		if (!TestTrue(TEXT("set-up: a user and four enemies"), User && !OnTheLine.Contains(nullptr)))
		{
			return false;
		}
		if (bRow)
		{
			Carry(User, {{TEXT("shape_max_targets"), 2.0f, CavalryChargeRowTags}});
		}
		UCataclysmMovementSkill* Charge = Grant<UCataclysmMovementSkill>(
			User, ECataclysmAbilitySlot::Movement, CavalryChargeCell, CavalryChargeTags, TEXT("Cavalry Charge"));
		if (!TestTrue(TEXT("set-up: Cavalry Charge is used"),
					  UseAimedAt(User, Charge, Origin + FVector(8.0f * M, 0.0f, 0.0f))))
		{
			return false;
		}
		RunUntil(World, [Charge]() { return !Charge->IsActive(); }, 2.0f);
		const FVector UserIs = User->GetActorLocation();
		AddInfo(FString::Printf(TEXT("CAVALRY CHARGE lane %d: the user moved %.1f cm; lost %.1f, %.1f, %.1f, %.1f; "
									 "standing %.1f, %.1f, %.1f, %.1f cm from the user"),
								Lane, Apart(User, Origin), LostBy(OnTheLine[0]), LostBy(OnTheLine[1]),
								LostBy(OnTheLine[2]), LostBy(OnTheLine[3]), Apart(OnTheLine[0], UserIs),
								Apart(OnTheLine[1], UserIs), Apart(OnTheLine[2], UserIs), Apart(OnTheLine[3], UserIs)));
		TestTrue(TEXT("the first enemy on the line is struck"), LostBy(OnTheLine[0]) > 0.0f);
		TestEqual(TEXT("the fourth is not"), LostBy(OnTheLine[3]), 0.0f, 0.01f);
		if (bRow)
		{
			for (int32 Index = 0; Index < 3; ++Index)
			{
				TestTrue(FString::Printf(TEXT("ENEMY %d IS IMPALED: STRUCK"), Index + 1), LostBy(OnTheLine[Index]) > 0.0f);
				TestTrue(FString::Printf(TEXT("AND ENEMY %d IS CARRIED: AHEAD OF WHERE THE USER STOPPED, WITHIN THE BLOW'S 1.5 M"), Index + 1),
						 Apart(OnTheLine[Index], UserIs) < 1.6f * M && OnTheLine[Index]->GetActorLocation().X > UserIs.X);
				for (int32 Other = 0; Other < Index; ++Other)
				{
					TestTrue(TEXT("SIDE BY SIDE, none in another"),
							 Apart(OnTheLine[Index], OnTheLine[Other]->GetActorLocation())
								 > OnTheLine[Index]->GetSimpleCollisionRadius() + OnTheLine[Other]->GetSimpleCollisionRadius() - 1.0f);
				}
			}
		}
		else
		{
			TestEqual(TEXT("control: the second and third are not struck"),
					  LostBy(OnTheLine[1]) + LostBy(OnTheLine[2]), 0.0f, 0.01f);
			TestTrue(TEXT("control: and stay where they stood"),
					 Apart(OnTheLine[1], StoodAt[1]) < 10.0f && Apart(OnTheLine[2], StoodAt[2]) < 10.0f);
		}
	}
	return true;
}

// ==========================================================================
// Pall of Ending: DTH-ALL-A-4
// ==========================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPallStandsAroundAMinionTest,
	"Cataclysm.WarDeathDeliveryTwo.PallOfEndingStandsAroundTheNearestPermanentMinionAndMovesWhenItDies",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The user at the origin; its permanent minions M1 20 m away and M2 40 m away; enemy E1 3 m from M1, E2 3 m from M2 and
 * E0 3 m from the user. LANE 0, the row: the first pulse weakens E1 and neither of the others; M1 carries the ring's
 * More and the user, 20 m from it, does not. M1 is destroyed: the next pulse stands around M2 and weakens E2. M2 is
 * destroyed: the next stands around the user, weakens E0, and the user carries the More. LANE 1, the row and no
 * permanent minion: the ring stands around the user. LANE 2, CONTROL, no row, minions as lane 0: the ring stands around
 * the user, and E1 is not weakened.
 */
bool FCataclysmPallStandsAroundAMinionTest::RunTest(const FString&)
{
	using namespace CataclysmWarDeathDeliveryTwoTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	for (int32 Lane = 0; Lane < 3; ++Lane)
	{
		const bool bRow = Lane != 2;
		const bool bMinions = Lane != 1;
		const FVector Origin(0.0f, LaneApart * Lane, 0.0f);
		ACataclysmEnemyCharacter* User = UserAt(World, Origin);
		ACataclysmMinion* M1 = bMinions ? PermanentMinionAt(User, Origin + FVector(20.0f * M, 0.0f, 0.0f)) : nullptr;
		ACataclysmMinion* M2 = bMinions ? PermanentMinionAt(User, Origin + FVector(-40.0f * M, 0.0f, 0.0f)) : nullptr;
		ACataclysmEnemyCharacter* E0 = EnemyAt(World, Origin + FVector(0.0f, 3.0f * M, 0.0f));
		ACataclysmEnemyCharacter* E1 = EnemyAt(World, Origin + FVector(20.0f * M, 3.0f * M, 0.0f));
		ACataclysmEnemyCharacter* E2 = EnemyAt(World, Origin + FVector(-40.0f * M, 3.0f * M, 0.0f));
		if (!TestTrue(TEXT("set-up: a user, the enemies and the minions"),
					  User && E0 && E1 && E2 && (!bMinions || (M1 && M2))))
		{
			return false;
		}
		if (bMinions && !TestTrue(TEXT("set-up: both minions are permanent"),
								  UCataclysmNecromancerArmy::IsPermanentMinion(M1)
									  && UCataclysmNecromancerArmy::IsPermanentMinion(M2)))
		{
			return false;
		}
		if (bRow)
		{
			Carry(User, {{UCataclysmAuraSkill::AuraStandsAroundPermanentMinionStat, 1.0f, PallRowTags}});
		}
		UCataclysmAuraSkill* Pall = Grant<UCataclysmAuraSkill>(User, ECataclysmAbilitySlot::Aura, PallCell, PallTags,
															   TEXT("Pall of Ending"), -1.0f);
		if (!TestTrue(TEXT("set-up: Pall of Ending goes up"), Use(User, Pall)))
		{
			return false;
		}
		Pall->Pulse();
		AddInfo(FString::Printf(TEXT("PALL lane %d, first pulse: stands around %s; weakened E0 %d, E1 %d, E2 %d; helps "
									 "the user %d, M1 %d"),
								Lane, *GetNameSafe(Pall->MinionHost.Get()), Carries(E0, TEXT("Weaken")),
								Carries(E1, TEXT("Weaken")), Carries(E2, TEXT("Weaken")), Pall->IsHelping(User),
								M1 ? Pall->IsHelping(M1) : 0));
		if (Lane == 0)
		{
			TestTrue(TEXT("THE RING STANDS AROUND M1, THE NEAREST PERMANENT MINION"), Pall->MinionHost.Get() == M1);
			TestTrue(TEXT("IT WEAKENS THE ENEMY BESIDE M1"), Carries(E1, TEXT("Weaken")));
			TestFalse(TEXT("AND NOT THE ONE BESIDE THE USER"), Carries(E0, TEXT("Weaken")));
			TestFalse(TEXT("nor the one beside M2"), Carries(E2, TEXT("Weaken")));
			TestTrue(TEXT("M1 CARRIES THE RING'S MORE"), Pall->IsHelping(M1));
			TestFalse(TEXT("THE USER, 20 M AWAY, DOES NOT"), Pall->IsHelping(User));

			M1->Destroy();
			Pall->Pulse();
			AddInfo(FString::Printf(TEXT("PALL lane 0, M1 gone: stands around %s; weakened E2 %d"),
									*GetNameSafe(Pall->MinionHost.Get()), Carries(E2, TEXT("Weaken"))));
			TestTrue(TEXT("WITH M1 DEAD IT MOVES TO M2, THE NEXT NEAREST"), Pall->MinionHost.Get() == M2);
			TestTrue(TEXT("AND WEAKENS THE ENEMY BESIDE M2"), Carries(E2, TEXT("Weaken")));

			M2->Destroy();
			Pall->Pulse();
			AddInfo(FString::Printf(TEXT("PALL lane 0, M2 gone: stands around %s; weakened E0 %d; helps the user %d"),
									*GetNameSafe(Pall->MinionHost.Get()), Carries(E0, TEXT("Weaken")),
									Pall->IsHelping(User)));
			TestFalse(TEXT("WITH NO PERMANENT MINION LEFT IT STANDS AROUND THE USER"), Pall->MinionHost.IsValid());
			TestTrue(TEXT("AND WEAKENS THE ENEMY BESIDE THE USER"), Carries(E0, TEXT("Weaken")));
			TestTrue(TEXT("and the user carries the More again"), Pall->IsHelping(User));
		}
		else
		{
			TestFalse(Lane == 1 ? TEXT("with no permanent minion the ring stands around the user")
								: TEXT("control: without the row the ring stands around the user"),
					  Pall->MinionHost.IsValid());
			TestTrue(TEXT("and weakens the enemy beside the user"), Carries(E0, TEXT("Weaken")));
			TestFalse(TEXT("and not the one 20 m away"), Carries(E1, TEXT("Weaken")));
			TestTrue(TEXT("and the user carries the More"), Pall->IsHelping(User));
		}
		if (UCataclysmAbilitySystemComponent* System = SystemOf(User))
		{
			System->CancelAbilityHandle(Pall->GetCurrentAbilitySpecHandle());
		}
	}
	return true;
}

// ==========================================================================
// Pall of Ending's width: DTH-ALL-A-4, the row's second effect
// ==========================================================================

namespace CataclysmWarDeathDeliveryTwoTest
{
	/**
	 * Pall of Ending's row as an item gives it: `aura_stands_around_permanent_minion` 1 when `bStands`, and
	 * `area_of_effect` increased by `AreaIncrease` when that is above nought, both scoped as the row is (`PallRowTags`).
	 * Area of effect is a percentage whose baseline is 100, so its line has a base of 100, as
	 * `Cataclysm.Skills.AScopedAreaOfEffectBonusWidensOnlyTheSkillsItNames` gives it. Both lines at once, since setting
	 * the inputs replaces what was set before.
	 */
	void CarryPallRows(const AActor* Who, bool bStands, float AreaIncrease)
	{
		UCataclysmAbilitySystemComponent* System = SystemOf(Who);
		if (!System)
		{
			return;
		}
		const FGameplayTagContainer Scope = UCataclysmSkillShapes::TagsFromCell(PallRowTags);
		TMap<FName, FCataclysmStatInputs> Inputs;
		if (bStands)
		{
			FCataclysmStatModifier Row;
			Row.Bucket = ECataclysmStatBucket::Flat;
			Row.Source = ECataclysmModifierSource::Enchantment;
			Row.Value = 1.0f;
			Row.RequiredTags = Scope;
			FCataclysmStatInputs& Line = Inputs.FindOrAdd(FName(UCataclysmAuraSkill::AuraStandsAroundPermanentMinionStat));
			Line.Base = 0.0f;
			Line.Modifiers.Add(Row);
		}
		if (AreaIncrease > 0.0f)
		{
			FCataclysmStatModifier Row;
			Row.Bucket = ECataclysmStatBucket::Increased;
			Row.Source = ECataclysmModifierSource::Enchantment;
			Row.Value = AreaIncrease;
			Row.RequiredTags = Scope;
			FCataclysmStatInputs& Line = Inputs.FindOrAdd(FName(UCataclysmItemModifiers::AreaOfEffectStat));
			Line.Base = 100.0f;
			Line.Modifiers.Add(Row);
		}
		System->SetStatInputs(MoveTemp(Inputs));
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPallWidthTest,
	"Cataclysm.WarDeathDeliveryTwo.PallOfEndingsWidthRowWidensItsRingByHalfAroundYouAndAroundItsMinion",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The row's second effect, `area_of_effect` increased 30-50, at the top of its roll, 50: the 10 m ring is 15 m. Bodies
 * 12 m from the ring's centre are inside it only with the row, and bodies 18 m away are outside it either way. LANE 0,
 * the width alone: the ring stands around the user and is 15 m; the enemy 12 m from the user is weakened and the one
 * 18 m away is not; a permanent minion 12 m from the user carries the ring's More. LANE 1, both halves of the row: the
 * ring stands around M, the user's permanent minion 12 m away, and is 15 m; the enemy 12 m from M is weakened and the
 * one 18 m from M is not; M2, a second permanent minion 12 m from M, carries the More, and so does the user, 12 m from
 * M. LANE 2, CONTROL, the minion half alone, laid out as lane 1: around M and 10 m; nobody 12 m from M is weakened or
 * carries the More, the user neither. LANE 3, CONTROL, no row, laid out as lane 0: 10 m; neither the enemy nor the minion
 * 12 m away.
 *
 * THREE READINGS OF THE RADIUS, AND LANE 1 REACHES ALL THREE: the weakening is `Pulse`'s sphere around `PulseCentre`;
 * the More is `HelpAlliesInside`'s sphere around `RingCentre`; and the user's More, with the ring around a minion, is
 * the user's distance from `RingCentre` against the same radius.
 */
bool FCataclysmPallWidthTest::RunTest(const FString&)
{
	using namespace CataclysmWarDeathDeliveryTwoTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	constexpr float Increase = 50.0f;
	constexpr float Inside = 12.0f * M;
	constexpr float Outside = 18.0f * M;
	for (int32 Lane = 0; Lane < 4; ++Lane)
	{
		const bool bWidth = Lane < 2;
		const bool bStands = Lane == 1 || Lane == 2;
		const FVector Origin(0.0f, LaneApart * Lane, 0.0f);
		// THE RING'S CENTRE: M with the minion half of the row, the user without it. M stands 12 m from the user in
		// every lane, so lanes 0 and 3 have a permanent minion 12 m from their ring's centre too.
		const FVector MAt = Origin + FVector(Inside, 0.0f, 0.0f);
		const FVector Centre = bStands ? MAt : Origin;
		ACataclysmEnemyCharacter* User = UserAt(World, Origin);
		ACataclysmMinion* Host = PermanentMinionAt(User, MAt);
		ACataclysmMinion* M2 = bStands ? PermanentMinionAt(User, MAt + FVector(Inside, 0.0f, 0.0f)) : nullptr;
		ACataclysmEnemyCharacter* Near = EnemyAt(World, Centre + FVector(0.0f, Inside, 0.0f));
		ACataclysmEnemyCharacter* Far = EnemyAt(World, Centre + FVector(0.0f, -Outside, 0.0f));
		if (!TestTrue(TEXT("set-up: a user, two enemies and the minions"), User && Host && Near && Far && (!bStands || M2)))
		{
			return false;
		}
		CarryPallRows(User, bStands, bWidth ? Increase : 0.0f);
		UCataclysmAuraSkill* Pall = Grant<UCataclysmAuraSkill>(User, ECataclysmAbilitySlot::Aura, PallCell, PallTags,
															   TEXT("Pall of Ending"), -1.0f);
		if (!TestTrue(TEXT("set-up: Pall of Ending goes up"), Use(User, Pall)))
		{
			return false;
		}
		Pall->Pulse();
		const float RadiusCm = Pall->ScaledRadiusCm();
		AddInfo(FString::Printf(TEXT("PALL WIDTH lane %d: radius %.1f cm; stands around %s; weakened near %d, far %d; "
									 "helps the user %d, the minion 12 m from the centre %d"),
								Lane, RadiusCm, *GetNameSafe(Pall->MinionHost.Get()), Carries(Near, TEXT("Weaken")),
								Carries(Far, TEXT("Weaken")), Pall->IsHelping(User),
								Pall->IsHelping(bStands ? static_cast<AActor*>(M2) : Host)));

		TestTrue(bStands ? TEXT("the ring stands around M") : TEXT("the ring stands around the user"),
				 bStands ? Pall->MinionHost.Get() == Host : !Pall->MinionHost.IsValid());
		TestFalse(TEXT("the enemy 18 m from the centre is outside the ring either way"), Carries(Far, TEXT("Weaken")));
		if (bWidth)
		{
			TestEqual(TEXT("THE RING IS 15 M: THE ROW'S 50% INCREASE ON ITS 10"), RadiusCm, 1500.0f, 1.0f);
			TestTrue(bStands ? TEXT("IT WEAKENS THE ENEMY 12 M FROM M") : TEXT("IT WEAKENS THE ENEMY 12 M FROM THE USER"),
					 Carries(Near, TEXT("Weaken")));
			TestTrue(bStands ? TEXT("M2, 12 M FROM M, CARRIES THE MORE")
							 : TEXT("THE PERMANENT MINION 12 M FROM THE USER CARRIES THE MORE"),
					 Pall->IsHelping(bStands ? static_cast<AActor*>(M2) : Host));
			if (bStands)
			{
				TestTrue(TEXT("AND SO DOES THE USER, 12 M FROM M"), Pall->IsHelping(User));
			}
		}
		else
		{
			TestEqual(TEXT("control: without the width the ring is 10 m"), RadiusCm, 1000.0f, 1.0f);
			TestFalse(TEXT("control: the enemy 12 m from the centre is not weakened"), Carries(Near, TEXT("Weaken")));
			TestFalse(TEXT("control: nor does the minion 12 m from the centre carry the More"),
					  Pall->IsHelping(bStands ? static_cast<AActor*>(M2) : Host));
			if (bStands)
			{
				TestFalse(TEXT("control: nor the user, 12 m from M"), Pall->IsHelping(User));
			}
		}
		if (UCataclysmAbilitySystemComponent* System = SystemOf(User))
		{
			System->CancelAbilityHandle(Pall->GetCurrentAbilitySpecHandle());
		}
	}
	return true;
}

// ==========================================================================
// Bone Choir: DTH-STF-U-4
// ==========================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmBoneChoirLineTest,
	"Cataclysm.WarDeathDeliveryTwo.BoneChoirRaisesAMageAtYourFeetAndOneWhereYouAimJoinedByACripplingLine",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Bone Choir aimed 8 m ahead. F 2 m behind the user, inside the burst at the feet only; P 2 m past the point, inside the
 * burst at the point only; O 4 m ahead and 1 m aside, inside both. LANE 0, the row: a mage rises within 1.5 m of the
 * user's feet, first, and one within 1.5 m of the point; one line joins them. F, P and O are each struck once: O's loss
 * equals F's. An enemy put on the line afterwards, 4 m ahead and half a metre aside, is Crippled by the line's check, and
 * still is after 3 seconds on it; moved 10 m off the line it is Crippled no more 2.5 seconds later. An enemy 3 m off the
 * line is not Crippled by it. LANE 1, the row and `can_shotgun`: O is struck by both bursts, twice F's loss. LANE 2, the
 * row and a count of three: three mages, the first at the feet and the other two where the use aimed, as without the
 * row; one line joins the first to the second, and none the second to the third, which rose at the same point (ruled
 * 2026-12-19: a line of no length catches nothing). LANE 3,
 * CONTROL, no row: both mages rise at the point, no line joins them, F is not struck and O is struck once.
 */
bool FCataclysmBoneChoirLineTest::RunTest(const FString&)
{
	using namespace CataclysmWarDeathDeliveryTwoTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	const float Near = 1.5f * M;
	for (int32 Lane = 0; Lane < 4; ++Lane)
	{
		const bool bRow = Lane != 3;
		const FVector Origin(0.0f, LaneApart * Lane, 0.0f);
		const FVector Point = Origin + FVector(8.0f * M, 0.0f, 0.0f);
		ACataclysmEnemyCharacter* User = UserAt(World, Origin);
		ACataclysmEnemyCharacter* F = EnemyAt(World, Origin + FVector(-2.0f * M, 0.0f, 0.0f));
		ACataclysmEnemyCharacter* P = EnemyAt(World, Point + FVector(2.0f * M, 0.0f, 0.0f));
		ACataclysmEnemyCharacter* O = EnemyAt(World, Origin + FVector(4.0f * M, 1.0f * M, 0.0f));
		if (!TestTrue(TEXT("set-up: a user and three enemies"), User && F && P && O))
		{
			return false;
		}
		if (Lane == 1)
		{
			Carry(User, {{UCataclysmSummonSkill::SummonJoinedByALineCripplePercentStat, 40.0f, BoneChoirRowTags},
						 {UCataclysmSkillTemplate::CanShotgunStat, 1.0f, BoneChoirRowTags}});
		}
		else if (bRow)
		{
			Carry(User, {{UCataclysmSummonSkill::SummonJoinedByALineCripplePercentStat, 40.0f, BoneChoirRowTags}});
		}
		UCataclysmSummonSkill* Choir = Grant<UCataclysmSummonSkill>(User, ECataclysmAbilitySlot::Ultimate, BoneChoirCell,
																	 BoneChoirTags, TEXT("Bone Choir"), BoneChoirPercent);
		if (!TestNotNull(TEXT("set-up: Bone Choir is granted"), Choir))
		{
			return false;
		}
		if (Lane == 2)
		{
			Choir->Params.Count = 3;
		}
		if (!TestTrue(TEXT("set-up: Bone Choir is used at the point"), UseAimedAt(User, Choir, Point)))
		{
			return false;
		}
		const int32 Rose = Choir->RoseLastUse.Num();
		const ACataclysmMinion* First = Rose > 0 ? Choir->RoseLastUse[0].Get() : nullptr;
		AddInfo(FString::Printf(TEXT("BONE CHOIR lane %d: %d mages stand, %d recorded, %d lines; %d within 1.5 m of the "
									 "user, %d of the point; first %.0f cm from the user; lost F %.1f, P %.1f, O %.1f"),
								Lane, Choir->LivingMinionCount(), Rose, Choir->LinesLastUse.Num(),
								[&]() { int32 N = 0; for (const ACataclysmMinion* Each : Choir->Minions) { N += IsValid(Each) && FVector::Dist2D(Each->GetActorLocation(), Origin) <= Near ? 1 : 0; } return N; }(),
								[&]() { int32 N = 0; for (const ACataclysmMinion* Each : Choir->Minions) { N += IsValid(Each) && FVector::Dist2D(Each->GetActorLocation(), Point) <= Near ? 1 : 0; } return N; }(),
								First ? Apart(First, Origin) : -1.0f, LostBy(F), LostBy(P), LostBy(O)));
		TestTrue(TEXT("P, beside the point, is struck by the burst there"), LostBy(P) > 0.0f);
		if (Lane == 0 || Lane == 1)
		{
			TestEqual(TEXT("TWO MAGES ROSE"), Rose, 2);
			TestTrue(TEXT("THE FIRST AT THE USER'S FEET"), First && Apart(First, Origin) < Near);
			const ACataclysmMinion* Second = Rose > 1 ? Choir->RoseLastUse[1].Get() : nullptr;
			TestTrue(TEXT("THE SECOND WHERE THE USER AIMED"), Second && Apart(Second, Point) < Near);
			TestEqual(TEXT("ONE LINE JOINS THEM"), Choir->LinesLastUse.Num(), 1);
			TestTrue(TEXT("F, BEHIND THE USER, IS STRUCK BY THE BURST AT THE FEET"), LostBy(F) > 0.0f);
		}
		if (Lane == 0)
		{
			TestTrue(TEXT("O, INSIDE BOTH BURSTS, IS STRUCK ONCE: ITS LOSS IS F'S"),
					 FMath::IsNearlyEqual(LostBy(O), LostBy(F), 0.02f * LostBy(F)));

			ACataclysmTether* Line = Choir->LinesLastUse.Num() > 0 ? Choir->LinesLastUse[0].Get() : nullptr;
			ACataclysmEnemyCharacter* OnIt = EnemyAt(World, Origin + FVector(4.0f * M, -0.5f * M, 0.0f));
			ACataclysmEnemyCharacter* OffIt = EnemyAt(World, Origin + FVector(4.0f * M, -3.0f * M, 0.0f));
			if (!TestTrue(TEXT("set-up: the line and two more enemies"), Line && OnIt && OffIt))
			{
				return false;
			}
			Line->Check();
			TestTrue(TEXT("AN ENEMY ON THE LINE IS CRIPPLED BY IT"), Carries(OnIt, TEXT("Cripple")));
			// O, 1 m off the line, is on it too, so the count is at least one and not exactly one.
			TestTrue(TEXT("the check counts it"), Line->LastCheckCrippled >= 1);
			TestFalse(TEXT("ONE 3 M OFF THE LINE IS NOT"), Carries(OffIt, TEXT("Cripple")));
			// THE MAGES' BRAINS STOPPED BEFORE THE CLOCK RUNS: their attacks lay Bone Choir's own Cripple
			// (`MinionsLayEffect=1`), so a mage attacking would keep the enemy Crippled without the line.
			// Unpossessing clears the brain's timer (`ACataclysmEnemyController::OnUnPossess`).
			for (const TObjectPtr<ACataclysmMinion>& Mage : Choir->Minions)
			{
				if (IsValid(Mage))
				{
					if (AController* Brain = Mage->GetController())
					{
						Brain->UnPossess();
					}
				}
			}
			CataclysmTestWorld::RunClock(World, 3.0f);
			TestTrue(TEXT("STILL ON IT 3 SECONDS LATER, PAST THE 2 SECOND CRIPPLE, IT IS STILL CRIPPLED: EACH CHECK "
						  "CRIPPLES AGAIN"),
					 Carries(OnIt, TEXT("Cripple")));
			OnIt->SetActorLocation(OnIt->GetActorLocation() + FVector(0.0f, -10.0f * M, 0.0f));
			CataclysmTestWorld::RunClock(World, 2.5f);
			TestFalse(TEXT("MOVED OFF IT, THE CRIPPLE RUNS OUT"), Carries(OnIt, TEXT("Cripple")));
		}
		else if (Lane == 1)
		{
			TestTrue(TEXT("WITH CAN_SHOTGUN O IS STRUCK BY BOTH BURSTS: TWICE F'S LOSS"),
					 FMath::IsNearlyEqual(LostBy(O), 2.0f * LostBy(F), 0.04f * LostBy(F)));
		}
		else if (Lane == 2)
		{
			TestEqual(TEXT("THREE MAGES ROSE"), Rose, 3);
			TestTrue(TEXT("the first at the user's feet"), First && Apart(First, Origin) < Near);
			const ACataclysmMinion* Third = Rose > 2 ? Choir->RoseLastUse[2].Get() : nullptr;
			TestTrue(TEXT("THE THIRD RISES WHERE IT WOULD WITHOUT THE ROW, AT THE POINT"), Third && Apart(Third, Point) < Near);
			TestEqual(TEXT("ONE LINE: THE SECOND AND THIRD ROSE AT ONE POINT AND ARE NOT JOINED"),
					  Choir->LinesLastUse.Num(), 1);
			const ACataclysmTether* Only = Choir->LinesLastUse.Num() > 0 ? Choir->LinesLastUse[0].Get() : nullptr;
			TestTrue(TEXT("IN THE ORDER THEY ROSE: IT JOINS THE FIRST MAGE TO THE SECOND"),
					 Only && Rose == 3 && Only->First.Get() == Choir->RoseLastUse[0].Get()
						 && Only->Second.Get() == Choir->RoseLastUse[1].Get());
		}
		else
		{
			TestEqual(TEXT("control: no line"), Choir->LinesLastUse.Num(), 0);
			TestEqual(TEXT("control: F, 10 m from the point, is not struck"), LostBy(F), 0.0f, 0.01f);
			TestTrue(TEXT("control: O, 4.1 m from the point, is struck"), LostBy(O) > 0.0f);
			int32 AtThePoint = 0;
			for (const ACataclysmMinion* Each : Choir->Minions)
			{
				AtThePoint += IsValid(Each) && FVector::Dist2D(Each->GetActorLocation(), Point) <= Near ? 1 : 0;
			}
			TestEqual(TEXT("control: both mages rise at the point"), AtThePoint, 2);
		}
	}
	return true;
}

#endif // WITH_AUTOMATION_TESTS
