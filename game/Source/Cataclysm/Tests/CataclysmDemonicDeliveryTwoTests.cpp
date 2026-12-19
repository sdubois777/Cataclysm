// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmGroundZone.h"
#include "AbilitySystem/CataclysmMinion.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmSkillShape.h"
#include "AbilitySystem/CataclysmSkillSlots.h"
#include "AbilitySystem/CataclysmSkillTemplates.h"
#include "AbilitySystem/CataclysmStatPipeline.h"
#include "AbilitySystem/CataclysmTargeting.h"
#include "AbilitySystem/CataclysmTeams.h"
#include "AbilitySystem/CataclysmTerrain.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "AbilitySystem/CataclysmWeaponSkills.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "Data/CataclysmDataRows.h"
#include "Engine/DataTable.h"
#include "Engine/TargetPoint.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Misc/ScopeExit.h"
#include "Tests/CataclysmTestWorld.h"

/**
 * Demonic's second batch of skill enchantments that change how a skill is delivered, approved by the coordinating
 * session on 2026-12-18 (code only: no item rolls them until the design workbook's rows are written):
 *
 * - DEM-GS-S-2, "Pulling Buried Fire free throws the greatsword back to your hand through every enemy between, at the
 *   eruption's damage". `planted_weapon_recall_strikes_the_line`.
 * - DEM-WHP-M-1, "Reel can be thrown at an enemy: you stay put and haul it to you, dragging everything between".
 *   `movement_hauls_the_enemy_in`.
 * - DEM-STF-H-6, "Compel can be cast through a creature you command: the lance starts from the one nearest your aim and
 *   reaches 14 meters from where it stands". `projectile_cast_through_commanded`.
 * - DEM-SPR-U-5, "Thicket rises as a 30 meter long, 4 meter wide wall of spears in the direction you face".
 *   `terrain_thicket_line_metres`.
 * - DEM-GAX-H-1, "Molten Cleave throws its slag forward as an 8 meter line of burning ground in the direction you
 *   swing". `ground_forward_line_metres`. And Molten Cleave's own sentence, "The arc drags a line of molten slag across
 *   the ground behind it", which the coordinating session ruled the skill must do (`GroundAcrossArc=1`).
 *
 * All under `Cataclysm.DemonicDeliveryTwo.`. EACH SKILL IS ITS WEAPON SKILLS CELL AND TAG CELL, VERBATIM, except where a
 * test says it adds the proposed `GroundAcrossArc` to Molten Cleave's, and each row is scoped by the skill's three tags,
 * as the workbook's row will be. The helpers are `CataclysmDemonicDeliveryTests.cpp`'s, in a namespace of this file's
 * own, since a unity build joins .cpp files. A test body has no player controller, so a skill is aimed with a
 * `ClickedTarget`; with none it aims along its user's facing, which is +X here.
 */
namespace CataclysmDemonicDeliveryTwoTest
{
	constexpr float M = 100.0f;
	constexpr float Health = 1000.0f;
	constexpr float LaneApart = 60.0f * M;

	/** Buried Fire, the Demonic Greatsword's special, verbatim. */
	constexpr const TCHAR* BuriedFireCell = TEXT("Radius=4; Angle=360; Burn=1; GroundRadius=4; GroundDuration=10; "
												 "GroundPercent=10.0; MoreDamagePer=12; ScalingSource=Second; "
												 "DisarmsUntilRecalled=1");
	constexpr const TCHAR* BuriedFireTags = TEXT("Item.Weapon.Greatsword, Element.Demonic, Type.AOE.Persistent, "
												 "Type.AOE.PointBlank, Keyword.DoT.Burn, Stat.Offense.Global, "
												 "Type.Melee, Slot.Special");
	constexpr const TCHAR* BuriedFireRowTags = TEXT("Item.Weapon.Greatsword, Element.Demonic, Slot.Special");

	/** Reel, the Demonic Whip's movement, verbatim. */
	constexpr const TCHAR* ReelCell =
		TEXT("Mode=Charge; Range=12; Radius=1.5; Burn=1; ForcedMovement=Drag; PassesThroughEnemies=1");
	constexpr const TCHAR* ReelTags = TEXT("Item.Weapon.Whip, Element.Demonic, Type.Strike, Type.Melee, Keyword.Charge, "
										   "Keyword.CC, Keyword.DoT.Burn, Slot.Movement");
	constexpr const TCHAR* ReelRowTags = TEXT("Item.Weapon.Whip, Element.Demonic, Slot.Movement");

	/** Compel, the Demonic Staff's heavy, verbatim, and its 195%. */
	constexpr const TCHAR* CompelCell = TEXT("Range=14; Radius=1.5; Pierce=0; Speed=0; Burn=1; CommandStrike=1");
	constexpr const TCHAR* CompelTags = TEXT("Item.Weapon.Staff, Element.Demonic, Type.Spell, Type.Projectile, "
											 "Keyword.Summon, Keyword.DoT.Burn, Stat.Offense.Global, Type.Ranged, "
											 "Slot.Heavy");
	constexpr const TCHAR* CompelRowTags = TEXT("Item.Weapon.Staff, Element.Demonic, Slot.Heavy");

	/** Thicket, the Demonic Spear's ultimate, verbatim, and its 400%. */
	constexpr const TCHAR* ThicketCell = TEXT("Radius=12; Angle=360; Burn=1; ForcedMovement=Pin; "
											  "ForcedMovementDuration=6; Terrain=Thicket; TerrainSize=12; "
											  "TerrainDuration=12");
	constexpr const TCHAR* ThicketTags = TEXT("Item.Weapon.Spear, Element.Demonic, Type.AOE.PointBlank, "
											  "Type.AOE.Persistent, Keyword.CC, Keyword.DoT.Burn, Type.Melee, "
											  "Slot.Ultimate");
	constexpr const TCHAR* ThicketRowTags = TEXT("Item.Weapon.Spear, Element.Demonic, Slot.Ultimate");

	/**
	 * MOLTEN CLEAVE'S CELL BEFORE 2026-12-18, verbatim, and its 186%: a round 4 m patch. The control lane's. Since
	 * `fix/molten-cleave-line-across-arc` the row itself is read from `DT_WeaponSkills` (`MoltenCleaveRowName`), not
	 * written here, so the width the forward line depends on is the workbook's (the coordinating session's ruling of
	 * 2026-12-18: "Its test must use the workbook's GroundRadius rather than a value given by hand").
	 */
	constexpr const TCHAR* MoltenCleaveFormerCell =
		TEXT("Radius=4; Angle=120; Burn=1; GroundRadius=4; GroundDuration=6; GroundPercent=16.7");
	constexpr const TCHAR* MoltenCleaveRowName = TEXT("Demonic_Greataxe_Heavy");
	constexpr const TCHAR* MoltenCleaveTags = TEXT("Item.Weapon.Greataxe, Element.Demonic, Type.AOE.PointBlank, "
												   "Type.Strike, Type.Melee, Keyword.DoT.Burn, Type.AOE.Persistent, "
												   "Slot.Heavy");
	constexpr const TCHAR* MoltenCleaveRowTags = TEXT("Item.Weapon.Greataxe, Element.Demonic, Slot.Heavy");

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

	bool Has(const AActor* Actor, const FGameplayTag& Tag)
	{
		const UAbilitySystemComponent* System = UCataclysmTargeting::AbilitySystemOf(Actor);
		return System && Tag.IsValid() && System->HasMatchingGameplayTag(Tag);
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

	/** Every actor of class `T` in `World` that `Owner` left, as the game spawns terrain and ground with an owner. */
	template <typename T>
	TArray<T*> LeftBy(UWorld* World, const AActor* Owner)
	{
		TArray<T*> Found;
		for (TActorIterator<T> It(World); It; ++It)
		{
			if (IsValid(*It) && It->GetOwner() == Owner)
			{
				Found.Add(*It);
			}
		}
		return Found;
	}
}

// ==========================================================================
// Buried Fire: DEM-GS-S-2
// ==========================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmBuriedFireRecallStrikesTheLineTest,
	"Cataclysm.DemonicDeliveryTwo.BuriedFiresRecallStrikesEachEnemyBetweenTheSwordAndItsUserOnceAtTheEruptionsFigure",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The sword is planted at the user's feet and the user walks 30 m away along +X. Four enemies: one in the 4 m ring and
 * off the line (2 m to the side of the sword), one in the ring AND on the line (2 m along it), one on the line only
 * (15 m along it), and one 5 m to the side of the line (15 m along). Measured across the pull alone.
 *
 * WITH THE ROW: the eruption catches three; the one on the line loses what the one in the ring loses, and burns; the one
 * in both loses the same and not twice; the one beside the line loses nothing. CONTROL, no row, in a second lane: the
 * eruption catches two and the one on the line loses nothing.
 */
bool FCataclysmBuriedFireRecallStrikesTheLineTest::RunTest(const FString&)
{
	using namespace CataclysmDemonicDeliveryTwoTest;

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
		ACataclysmEnemyCharacter* RingOnly = EnemyAt(World, Origin + FVector(0.0f, 2.0f * M, 0.0f));
		ACataclysmEnemyCharacter* RingAndLine = EnemyAt(World, Origin + FVector(2.0f * M, 0.0f, 0.0f));
		ACataclysmEnemyCharacter* LineOnly = EnemyAt(World, Origin + FVector(15.0f * M, 0.0f, 0.0f));
		ACataclysmEnemyCharacter* Beside = EnemyAt(World, Origin + FVector(15.0f * M, 5.0f * M, 0.0f));
		if (!TestTrue(TEXT("set-up: a user and four enemies"), User && RingOnly && RingAndLine && LineOnly && Beside))
		{
			return false;
		}
		if (bRow)
		{
			Carry(User, {{UCataclysmStrikeSkill::PlantedWeaponRecallStrikesTheLineStat, 1.0f, BuriedFireRowTags}});
		}
		UCataclysmStrikeSkill* Plant = Grant<UCataclysmStrikeSkill>(
			User, ECataclysmAbilitySlot::Special, BuriedFireCell, BuriedFireTags, TEXT("Buried Fire"));
		if (!TestTrue(TEXT("set-up: Buried Fire is used and plants the sword"), Use(User, Plant)))
		{
			return false;
		}

		// THE USER WALKS AWAY ALONG +X, leaving the sword at the lane's origin.
		User->SetActorLocation(Origin + FVector(30.0f * M, 0.0f, 0.0f));
		const float RingOnlyBefore = LostBy(RingOnly);
		const float RingAndLineBefore = LostBy(RingAndLine);
		const float LineOnlyBefore = LostBy(LineOnly);
		const float BesideBefore = LostBy(Beside);
		const int32 Caught = Plant->PullTheWeaponFree();
		const float RingOnlyLost = LostBy(RingOnly) - RingOnlyBefore;
		const float RingAndLineLost = LostBy(RingAndLine) - RingAndLineBefore;
		const float LineOnlyLost = LostBy(LineOnly) - LineOnlyBefore;
		const float BesideLost = LostBy(Beside) - BesideBefore;
		AddInfo(FString::Printf(TEXT("BURIED FIRE %s: caught %d; lost across the pull: ring only %.2f, ring and line %.2f, "
									 "line only %.2f, beside the line %.2f"),
								bRow ? TEXT("row") : TEXT("control"), Caught, RingOnlyLost, RingAndLineLost,
								LineOnlyLost, BesideLost));

		TestTrue(TEXT("set-up: the eruption struck the enemy in the ring"), RingOnlyLost > 0.0f);
		TestEqual(TEXT("the enemy beside the line is never struck"), BesideLost, 0.0f, 0.01f);
		TestEqual(TEXT("THE ENEMY IN THE RING AND ON THE LINE IS STRUCK ONCE, as the ring alone strikes"),
				  RingAndLineLost, RingOnlyLost, FMath::Max(0.5f, RingOnlyLost * 0.01f));
		if (bRow)
		{
			TestEqual(TEXT("WITH THE ROW THE ERUPTION CATCHES THREE: the ring's two and the one between"), Caught, 3);
			TestEqual(TEXT("THE ENEMY BETWEEN LOSES THE ERUPTION'S FIGURE"), LineOnlyLost, RingOnlyLost,
					  FMath::Max(0.5f, RingOnlyLost * 0.01f));
			TestTrue(TEXT("and burns, as the eruption burns"),
					 UCataclysmSkillEffects::HasTag(LineOnly, UCataclysmSkillEffects::BurnTag()));
		}
		else
		{
			TestEqual(TEXT("control: without the row the eruption catches the ring's two"), Caught, 2);
			TestEqual(TEXT("control: and the enemy between loses nothing"), LineOnlyLost, 0.0f, 0.01f);
		}
	}
	return true;
}

// ==========================================================================
// Reel: DEM-WHP-M-1
// ==========================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmReelHaulsTheEnemyInTest,
	"Cataclysm.DemonicDeliveryTwo.ReelThrownAtAnEnemyLeavesItsUserWhereItStoodAndHaulsTheEnemyAndTheLineBetweenToIt",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Reel aimed at an enemy 8 m ahead, with another enemy 4 m ahead on the line and a third 4 m ahead and 5 m to the side.
 *
 * WITH THE ROW: the user does not move; the aimed enemy and the one between are hauled to within 3 m of it, struck and
 * set alight; the one to the side does not move. CONTROL, no row, in a second lane: the user charges to the enemy.
 * And WITH THE ROW AND NO ENEMY AIMED AT, in a third lane aimed at empty floor 8 m ahead: the user charges, as Reel does.
 */
bool FCataclysmReelHaulsTheEnemyInTest::RunTest(const FString&)
{
	using namespace CataclysmDemonicDeliveryTwoTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	for (int32 Lane = 0; Lane < 3; ++Lane)
	{
		const bool bRow = Lane != 1;
		const bool bEnemyAimedAt = Lane != 2;
		const FVector Origin(0.0f, LaneApart * Lane, 0.0f);
		ACataclysmEnemyCharacter* User = UserAt(World, Origin);
		ACataclysmEnemyCharacter* Aimed =
			bEnemyAimedAt ? EnemyAt(World, Origin + FVector(8.0f * M, 0.0f, 0.0f)) : nullptr;
		ACataclysmEnemyCharacter* Between = EnemyAt(World, Origin + FVector(4.0f * M, 0.0f, 0.0f));
		ACataclysmEnemyCharacter* Aside = EnemyAt(World, Origin + FVector(4.0f * M, 5.0f * M, 0.0f));
		if (!TestTrue(TEXT("set-up: a user and its enemies"), User && Between && Aside && (Aimed || !bEnemyAimedAt)))
		{
			return false;
		}
		if (bRow)
		{
			Carry(User, {{UCataclysmMovementSkill::MovementHaulsTheEnemyInStat, 1.0f, ReelRowTags}});
		}
		UCataclysmMovementSkill* Reel =
			Grant<UCataclysmMovementSkill>(User, ECataclysmAbilitySlot::Movement, ReelCell, ReelTags, TEXT("Reel"));
		const FVector UserWas = User->GetActorLocation();
		const FVector AimedWas = Aimed ? Aimed->GetActorLocation() : FVector::ZeroVector;
		const FVector AsideWas = Aside->GetActorLocation();
		if (!TestTrue(TEXT("set-up: Reel is used"),
					  UseAimedAt(User, Reel, Origin + FVector(8.0f * M, 0.0f, 0.0f))))
		{
			return false;
		}
		RunUntil(World, [Reel]() { return !Reel->IsActive(); }, 2.0f);
		const FVector UserIs = User->GetActorLocation();
		AddInfo(FString::Printf(TEXT("REEL lane %d: the user moved %.1f cm; the aimed enemy moved %.1f cm and stands %.1f "
									 "cm from the user; the one between stands %.1f cm from the user and lost %.1f; the "
									 "one aside moved %.1f cm"),
								Lane, Apart(User, UserWas), Aimed ? Apart(Aimed, AimedWas) : -1.0f,
								Aimed ? Apart(Aimed, UserIs) : -1.0f, Apart(Between, UserIs), LostBy(Between),
								Apart(Aside, AsideWas)));

		TestTrue(TEXT("the enemy to the side of the line never moves"), Apart(Aside, AsideWas) < 5.0f);
		if (bRow && bEnemyAimedAt)
		{
			TestTrue(TEXT("THE USER STAYS WHERE IT STOOD"), Apart(User, UserWas) < 10.0f);
			TestTrue(TEXT("THE AIMED ENEMY IS HAULED TO IT, more than 4 m"), Apart(Aimed, AimedWas) > 4.0f * M);
			TestTrue(TEXT("and ends within 3 m of the user"), Apart(Aimed, UserIs) < 3.0f * M);
			TestTrue(TEXT("THE ENEMY BETWEEN IS DRAGGED TO IT TOO"), Apart(Between, UserIs) < 3.0f * M);
			TestTrue(TEXT("both are struck"), LostBy(Aimed) > 0.0f && LostBy(Between) > 0.0f);
			TestTrue(TEXT("and set alight, as Reel's Burn=1 sets them"),
					 UCataclysmSkillEffects::HasTag(Aimed, UCataclysmSkillEffects::BurnTag())
						 && UCataclysmSkillEffects::HasTag(Between, UCataclysmSkillEffects::BurnTag()));
		}
		else
		{
			TestTrue(bRow ? TEXT("with the row and no enemy aimed at, the user charges as Reel does")
						  : TEXT("control: without the row the user charges toward the aim"),
					 Apart(User, UserWas) > 5.0f * M);
		}
	}
	return true;
}

// ==========================================================================
// Compel: DEM-STF-H-6
// ==========================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmCompelCastThroughCommandedTest,
	"Cataclysm.DemonicDeliveryTwo.CompelsLanceStartsFromTheCommandedCreatureNearestTheAimAndReaches14MetresFromIt",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * An enemy 32 m ahead, aimed at: beyond Compel's 14 m from the user. Two commanded creatures: one 20 m ahead, 12 m from
 * the enemy and nearest the aim, and one 2 m ahead and 3 m to the side, nearest the user and 30 m from the enemy.
 *
 * WITH THE ROW: the enemy is struck and set alight, so the lance started within 14 m of it, which only the creature
 * nearest the aim is. CONTROL, no row, in a second lane: the lance stops 14 m from the user and the enemy loses
 * nothing. And WITH THE ROW AND NOTHING COMMANDED, in a third lane with the enemy 10 m ahead: the lance starts from the
 * user and strikes it, as Compel does.
 */
bool FCataclysmCompelCastThroughCommandedTest::RunTest(const FString&)
{
	using namespace CataclysmDemonicDeliveryTwoTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	for (int32 Lane = 0; Lane < 3; ++Lane)
	{
		const bool bRow = Lane != 1;
		const bool bCommands = Lane != 2;
		const FVector Origin(0.0f, LaneApart * Lane, 0.0f);
		ACataclysmEnemyCharacter* User = UserAt(World, Origin);
		const FVector EnemyAtPoint = Origin + FVector((bCommands ? 32.0f : 10.0f) * M, 0.0f, 0.0f);
		ACataclysmEnemyCharacter* Enemy = EnemyAt(World, EnemyAtPoint);
		if (!TestTrue(TEXT("set-up: a user and an enemy"), User && Enemy))
		{
			return false;
		}
		if (bCommands)
		{
			ACataclysmMinion* NearTheAim = ACataclysmMinion::Spawn(
				User, Origin + FVector(20.0f * M, 0.0f, 0.0f), /*Lifetime=*/20.0f, /*bBurns=*/false);
			ACataclysmMinion* NearTheUser = ACataclysmMinion::Spawn(
				User, Origin + FVector(2.0f * M, 3.0f * M, 0.0f), /*Lifetime=*/20.0f, /*bBurns=*/false);
			if (!TestTrue(TEXT("set-up: two commanded creatures"), NearTheAim && NearTheUser))
			{
				return false;
			}
		}
		if (bRow)
		{
			Carry(User, {{UCataclysmProjectileSkill::ProjectileCastThroughCommandedStat, 1.0f, CompelRowTags}});
		}
		UCataclysmProjectileSkill* Compel = Grant<UCataclysmProjectileSkill>(
			User, ECataclysmAbilitySlot::Heavy, CompelCell, CompelTags, TEXT("Compel"), 195.0f);
		if (!TestTrue(TEXT("set-up: Compel is used, aimed at the enemy"), UseAimedAt(User, Compel, EnemyAtPoint)))
		{
			return false;
		}
		RunUntil(World, [Compel]() { return !Compel->IsActive(); }, 3.0f);
		AddInfo(FString::Printf(TEXT("COMPEL lane %d: the enemy %.1f m away lost %.1f and %s burning"), Lane,
								Apart(Enemy, Origin) / M, LostBy(Enemy),
								UCataclysmSkillEffects::HasTag(Enemy, UCataclysmSkillEffects::BurnTag()) ? TEXT("is")
																										 : TEXT("is not")));

		if (bRow)
		{
			TestTrue(bCommands ? TEXT("THE LANCE FROM THE CREATURE NEAREST THE AIM STRIKES THE ENEMY 32 M AWAY")
							   : TEXT("with nothing commanded the lance starts from the user and strikes the enemy"),
					 LostBy(Enemy) > 0.0f);
			TestTrue(TEXT("and sets it alight"),
					 UCataclysmSkillEffects::HasTag(Enemy, UCataclysmSkillEffects::BurnTag()));
		}
		else
		{
			TestEqual(TEXT("control: without the row the lance stops 14 m from the user and the enemy loses nothing"),
					  LostBy(Enemy), 0.0f, 0.01f);
		}
	}
	return true;
}

// ==========================================================================
// Thicket: DEM-SPR-U-5
// ==========================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmThicketRisesAsALineTest,
	"Cataclysm.DemonicDeliveryTwo.ThicketRisesAsA30MetreLine4MetresWideTheWayItsUserFacesAndPinsWhatStandsInIt",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Thicket used facing +X, with an enemy 20 m ahead, outside the strike's own 12 m.
 *
 * WITH THE ROW (30): one thicket, 2 m either side of a line running +X whose rounded ends make it 30 m from end to end,
 * and the enemy 20 m ahead is pinned by it. CONTROL, no row, in a second lane: one round thicket of 12 m at the user's
 * feet, and the enemy 20 m ahead is never pinned.
 */
bool FCataclysmThicketRisesAsALineTest::RunTest(const FString&)
{
	using namespace CataclysmDemonicDeliveryTwoTest;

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
		ACataclysmEnemyCharacter* Far = EnemyAt(World, Origin + FVector(20.0f * M, 0.0f, 0.0f));
		if (!TestTrue(TEXT("set-up: a user and an enemy"), User && Far))
		{
			return false;
		}
		if (bRow)
		{
			Carry(User, {{UCataclysmStrikeSkill::TerrainThicketLineMetresStat, 30.0f, ThicketRowTags}});
		}
		UCataclysmStrikeSkill* Thicket = Grant<UCataclysmStrikeSkill>(
			User, ECataclysmAbilitySlot::Ultimate, ThicketCell, ThicketTags, TEXT("Thicket"), 400.0f);
		if (!TestTrue(TEXT("set-up: Thicket is used"), Use(User, Thicket))
			|| !TestTrue(TEXT("set-up: it leaves its terrain"),
						 RunUntil(World, [World, User]() { return LeftBy<ACataclysmTerrain>(World, User).Num() > 0; })))
		{
			return false;
		}
		const TArray<ACataclysmTerrain*> Left = LeftBy<ACataclysmTerrain>(World, User);
		const ACataclysmTerrain* Terrain = Left[0];
		const FVector Near = Terrain->GetActorLocation();
		const FVector Along = Terrain->FarEnd - Near;
		const bool bPinned = RunUntil(World, [Far]() { return Has(Far, UCataclysmSkillEffects::PinnedTag()); }, 2.0f);
		AddInfo(FString::Printf(TEXT("THICKET %s: %d terrain; radius %.1f cm; far end %.1f cm along X and %.1f along Y "
									 "from its near end; the enemy 20 m ahead %s pinned"),
								bRow ? TEXT("row") : TEXT("control"), Left.Num(), Terrain->RadiusCm, Along.X, Along.Y,
								bPinned ? TEXT("was") : TEXT("was not")));

		TestEqual(TEXT("one terrain is left"), Left.Num(), 1);
		TestTrue(TEXT("and it is a thicket"), Terrain->Kind == ECataclysmTerrainKind::Thicket);
		if (bRow)
		{
			TestEqual(TEXT("IT IS 2 M EITHER SIDE OF ITS LINE, 4 M WIDE"), Terrain->RadiusCm, 200.0f, 1.0f);
			TestEqual(TEXT("ITS LINE RUNS 26 M THE WAY THE USER FACES, so with its rounded ends it is 30 m long"),
					  Along.X, 2600.0, 1.0);
			TestEqual(TEXT("and not to either side"), Along.Y, 0.0, 1.0);
			TestTrue(TEXT("ITS NEAR END IS AT THE USER'S FEET"), Apart(User, Near) < 1.0f);
			TestTrue(TEXT("AND IT PINS THE ENEMY 20 M AHEAD, outside the strike's own 12 m"), bPinned);
		}
		else
		{
			TestEqual(TEXT("control: without the row it is round, 12 m"), Terrain->RadiusCm, 1200.0f, 1.0f);
			TestTrue(TEXT("control: both its ends are at the user's feet"), Along.Size() < 1.0f);
			TestFalse(TEXT("control: and the enemy 20 m ahead is never pinned"), bPinned);
		}
	}
	return true;
}

// ==========================================================================
// Molten Cleave: its own sentence, and DEM-GAX-H-1
// ==========================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmMoltenCleaveSlagLinesTest,
	"Cataclysm.DemonicDeliveryTwo.MoltenCleavesSlagLiesAcrossItsArcAndARowThrowsItForwardAsAn8MetreLine",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Molten Cleave swung facing +X, in three lanes; each leaves one patch of burning ground, asked which points it covers.
 *
 * - ITS CELL BEFORE 2026-12-18 (control): a 4 m patch round the user's feet. It covers the feet.
 * - ITS ROW AS `DT_WeaponSkills` HOLDS IT, read here and not written by hand: `GroundAcrossArc=1` and `GroundRadius=1.5`
 *   since `fix/molten-cleave-line-across-arc`. A line from one end of the 120 degree arc to the other at its 4 m reach,
 *   so through (2, -3.46) and (2, 3.46) m. It covers (2, 0) and (2, 3) m, and not the feet, 2 m behind its line.
 * - THAT ROW WITH `ground_forward_line_metres` 8: a line from the feet 8 m along +X, the row's `GroundRadius` either
 *   side. It covers (7, 0) m and not (8.5, 0) m, nor (2, 3) m, so it replaced the line across the arc. 8 m less a
 *   rounded end of `GroundRadius` at each end must leave the line a length; at the former 4 m it left none.
 */
bool FCataclysmMoltenCleaveSlagLinesTest::RunTest(const FString&)
{
	using namespace CataclysmDemonicDeliveryTwoTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	// THE ROW, FROM THE GENERATED TABLE, which `tools/generate_datatables.py` makes from the workbook.
	const UDataTable* Skills = UCataclysmWeaponSkills::LoadGeneratedTable();
	const FCataclysmWeaponSkillRow* Row =
		Skills ? Skills->FindRow<FCataclysmWeaponSkillRow>(FName(MoltenCleaveRowName), TEXT("MoltenCleave")) : nullptr;
	if (!TestNotNull(TEXT("set-up: DT_WeaponSkills holds Molten Cleave's row"), Row))
	{
		return false;
	}
	const FCataclysmSkillShapeParams RowParams = UCataclysmSkillShapes::ParseParams(Row->ShapeParams);
	AddInfo(FString::Printf(TEXT("MOLTEN CLEAVE'S ROW: \"%s\", %.0f%%; GroundRadius %.2f m"), *Row->ShapeParams,
							Row->DamagePercent, RowParams.GroundRadiusCm / 100.0f));
	TestTrue(TEXT("ITS ROW LAYS ITS SLAG ACROSS ITS ARC (GroundAcrossArc=1)"), RowParams.bGroundAcrossArc);
	TestTrue(TEXT("AND AT ITS OWN WIDTH THE 8 M FORWARD LINE HAS A LENGTH: 8 m is more than a rounded end of GroundRadius "
				  "at each end"),
			 800.0f > 2.0f * RowParams.GroundRadiusCm);

	for (int32 Lane = 0; Lane < 3; ++Lane)
	{
		const FVector Origin(0.0f, LaneApart * Lane, 0.0f);
		ACataclysmEnemyCharacter* User = UserAt(World, Origin);
		if (!TestNotNull(TEXT("set-up: a user"), User))
		{
			return false;
		}
		if (Lane == 2)
		{
			Carry(User, {{UCataclysmStrikeSkill::GroundForwardLineMetresStat, 8.0f, MoltenCleaveRowTags}});
		}
		UCataclysmStrikeSkill* Cleave = Grant<UCataclysmStrikeSkill>(
			User, ECataclysmAbilitySlot::Heavy, Lane == 0 ? MoltenCleaveFormerCell : *Row->ShapeParams,
			Lane == 0 ? MoltenCleaveTags : *Row->Tags, TEXT("Molten Cleave"), Lane == 0 ? 186.0f : Row->DamagePercent);
		if (!TestTrue(TEXT("set-up: Molten Cleave is used"), Use(User, Cleave))
			|| !TestTrue(TEXT("set-up: it leaves its ground"),
						 RunUntil(World, [World, User]() { return LeftBy<ACataclysmGroundZone>(World, User).Num() > 0; })))
		{
			return false;
		}
		const TArray<ACataclysmGroundZone*> Left = LeftBy<ACataclysmGroundZone>(World, User);
		const ACataclysmGroundZone* Ground = Left[0];
		const auto Covers = [Ground, &Origin](float XMetres, float YMetres)
		{
			return Ground->Covers(Origin + FVector(XMetres * M, YMetres * M, 0.0f));
		};
		AddInfo(FString::Printf(TEXT("MOLTEN CLEAVE lane %d: %d ground; radius %.1f cm; near end (%.1f, %.1f), far end "
									 "(%.1f, %.1f) cm from the feet; covers feet %d, (2,0) %d, (2,3) %d, (7,0) %d, "
									 "(8.5,0) %d"),
								Lane, Left.Num(), Ground->RadiusCm, Ground->GetActorLocation().X - Origin.X,
								Ground->GetActorLocation().Y - Origin.Y, Ground->FarEnd.X - Origin.X,
								Ground->FarEnd.Y - Origin.Y, Covers(0, 0), Covers(2, 0), Covers(2, 3), Covers(7, 0),
								Covers(8.5f, 0)));

		TestEqual(TEXT("one patch of ground is left"), Left.Num(), 1);
		if (Lane == 0)
		{
			TestTrue(TEXT("control: its cell before 2026-12-18 leaves its patch round the user's feet"), Covers(0, 0));
		}
		else if (Lane == 1)
		{
			TestTrue(TEXT("THE SLAG LIES ACROSS THE ARC, through its middle at 2 m"), Covers(2, 0));
			TestTrue(TEXT("AND TOWARD ITS END, 3 m to the side"), Covers(2, 3));
			TestFalse(TEXT("AND NOT UNDER THE USER'S FEET, 2 m behind its line"), Covers(0, 0));
		}
		else
		{
			TestTrue(TEXT("THE ROW THROWS IT FORWARD: it covers 7 m ahead"), Covers(7, 0));
			TestFalse(TEXT("AND IS 8 M LONG: not 8.5 m ahead"), Covers(8.5f, 0));
			// THE BASE LINE IS NOT LAID WITH THE ENCHANTMENT HELD: no ground this user left covers either end of the arc.
			bool bAnyCoversTheArc = false;
			for (const ACataclysmGroundZone* Each : Left)
			{
				bAnyCoversTheArc = bAnyCoversTheArc || Each->Covers(Origin + FVector(2.0f * M, 3.0f * M, 0.0f))
					|| Each->Covers(Origin + FVector(2.0f * M, -3.0f * M, 0.0f));
			}
			TestFalse(TEXT("AND THE LINE ACROSS THE ARC IS NOT LAID: no ground covers either end of the arc"),
					  bAnyCoversTheArc);
		}
	}
	return true;
}

#endif // WITH_AUTOMATION_TESTS
