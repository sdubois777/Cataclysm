// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmDebuffs.h"
#include "AbilitySystem/CataclysmRecallMarker.h"
#include "AbilitySystem/CataclysmSkillShape.h"
#include "AbilitySystem/CataclysmSkillSlots.h"
#include "AbilitySystem/CataclysmSkillTemplates.h"
#include "AbilitySystem/CataclysmStatPipeline.h"
#include "AbilitySystem/CataclysmTargeting.h"
#include "AbilitySystem/CataclysmTeams.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "Character/CataclysmEnemyCharacter.h"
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

#endif // WITH_AUTOMATION_TESTS
