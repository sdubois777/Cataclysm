// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmClassResourceAttributeSet.h"
#include "AbilitySystem/CataclysmCombatAttributeSet.h"
#include "AbilitySystem/CataclysmDamageCalculation.h"
#include "AbilitySystem/CataclysmDebuffs.h"
#include "AbilitySystem/CataclysmMinion.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmSkillShape.h"
#include "AbilitySystem/CataclysmSkillSlots.h"
#include "AbilitySystem/CataclysmSkillTemplates.h"
#include "AbilitySystem/CataclysmTargeting.h"
#include "AbilitySystem/CataclysmTeams.h"
#include "AbilitySystem/CataclysmTriggeredSkill.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "AbilitySystem/CataclysmWeaponSkills.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "Components/BoxComponent.h"
#include "Engine/TargetPoint.h"
#include "Engine/World.h"
#include "GameFramework/Controller.h"
#include "GameFramework/PlayerController.h"
#include "Misc/ScopeExit.h"
#include "Player/CataclysmPlayerState.h"
#include "Save/CataclysmSaveApply.h"
#include "Save/CataclysmSaveGather.h"
#include "Save/CataclysmSaveRecords.h"
#include "Tests/CataclysmTestWorld.h"

/**
 * SIX SKILLS OF WAR DO WHAT THEIR SENTENCES SAY, 2026-12-23. Each promised something the game did not do:
 *
 * - Shield Bash: "If you have blocked an attack in the last 3 seconds, the bash also deals bonus damage equal to the
 *   largest amount you blocked in that time." Nothing gave it. `BlockedDamageWithin`.
 * - Ballista: "pinning struck enemies in place for 1 second". Its bolts pinned nobody. `ForcedMovement=Pin`.
 * - Shockwave Leap: "stunning enemies directly beneath you". Everyone within 5 metres was stunned. `StunRadius`.
 * - Whip Swing stuns the enemy it hooked, and nobody when it hooked the ground or a wall. Everyone within 1.5 metres of both
 *   its ends was. `StunRadius`, `StunTargets`.
 * - Iron Fortress: "arranged around your position". All five stood on one point. `RingRadius`.
 * - Gut Wire: "a razor-thin wire trap across the ground directly in front of you". It was a circle at the user's feet.
 *   `LaidAsWire`, `LaidAhead`.
 *
 * EACH SKILL IS ITS WEAPON SKILLS CELL, VERBATIM, and each test's control is the same cell without the key it is about.
 * The helpers are `CataclysmWarDeliveryThreeTests.cpp`'s, in a namespace of this file's own.
 */
namespace CataclysmWarFollowsItsTextTest
{
	constexpr float M = 100.0f;
	constexpr float Health = 100000.0f;
	constexpr float LaneApart = 80.0f * M;

	constexpr const TCHAR* BashCell =
		TEXT("Radius=2.5; Angle=60; MaxTargets=1; Effect=Stun; StunSeconds=1.5; BlockedDamageWithin=3");
	constexpr const TCHAR* BashCellBefore = TEXT("Radius=2.5; Angle=60; MaxTargets=1; Effect=Stun; StunSeconds=1.5");
	constexpr const TCHAR* BashTags =
		TEXT("Item.Weapon.Shield, Element.War, Type.Strike, Type.Melee, Keyword.CC, Stat.Defense.Block, Slot.Heavy");

	constexpr const TCHAR* BallistaCell =
		TEXT("Count=1; Minions=Ballista:1; FervourReserve=20; ForcedMovement=Pin; ForcedMovementDuration=1");
	constexpr const TCHAR* BallistaTags =
		TEXT("Item.Weapon.Spear, Element.War, Type.Deployable, Type.Minion, Keyword.CC, Stat.Offense.Global, "
			 "Type.Projectile, Type.Ranged, Slot.Special");

	constexpr const TCHAR* FortressCell = TEXT("Minions=Ballista:2, SpikeTrap:3; RingRadius=2.5; FervourReserve=20; "
											   "TrapFervourReserve=5; HealthPercent=150");
	constexpr const TCHAR* FortressTags = TEXT("Item.Weapon.Spear, Element.War, Type.Deployable, Type.Minion, "
											   "Stat.Offense.Global, Keyword.CC, Type.Trap, Slot.Ultimate");

	constexpr const TCHAR* LeapCell =
		TEXT("Mode=Leap; Range=9; Radius=5; Knockback=3; Effect=Stun; StunSeconds=1; StunRadius=1.5");
	constexpr const TCHAR* LeapCellBefore = TEXT("Mode=Leap; Range=9; Radius=5; Knockback=3; Effect=Stun; StunSeconds=1");
	constexpr const TCHAR* LeapTags = TEXT("Item.Weapon.Warhammer, Element.War, Type.AOE.PointBlank, Keyword.CC, "
										   "Type.Melee, Slot.Movement");

	constexpr const TCHAR* SwingCell =
		TEXT("Mode=Blink; Range=10; Radius=1.5; Effect=Stun; StunSeconds=0.75; StunRadius=1.5; StunTargets=1");
	constexpr const TCHAR* SwingCellBefore = TEXT("Mode=Blink; Range=10; Radius=1.5; Effect=Stun; StunSeconds=0.75");
	constexpr const TCHAR* SwingTags = TEXT("Item.Weapon.Whip, Element.War, Keyword.CC, Type.Melee, Slot.Movement");

	constexpr const TCHAR* WireCell =
		TEXT("PlacesTrap=1; ArmingSeconds=0; LaidAsWire=1; LaidAhead=1; TriggerRadius=1.25; Radius=1; Angle=360; "
			 "MaxTargets=1; Ailment=Bleed; AilmentMagnitude=2");
	constexpr const TCHAR* WireTags =
		TEXT("Item.Weapon.Dagger, Element.War, Type.Strike, Type.Melee, Keyword.DoT.Bleed, Stat.Offense.Global, Type.Trap, "
			 "Slot.Heavy");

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

	float Apart(const AActor* Actor, const FVector& Where)
	{
		return Actor ? static_cast<float>(FVector::Dist2D(Actor->GetActorLocation(), Where)) : -1.0f;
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

	/** A block of stone on the walls' channel, `Half` its half size, standing at `Where`. */
	AActor* WallAt(UWorld* World, const FVector& Where, const FVector& Half)
	{
		AActor* Wall = World->SpawnActor<AActor>(Where, FRotator::ZeroRotator);
		UBoxComponent* Box = Wall ? NewObject<UBoxComponent>(Wall) : nullptr;
		if (Box)
		{
			Box->InitBoxExtent(Half);
			Box->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
			Box->SetCollisionObjectType(ECC_WorldStatic);
			Box->SetCollisionResponseToAllChannels(ECR_Block);
			Wall->SetRootComponent(Box);
			Box->RegisterComponent();
			Wall->SetActorLocation(Where);
		}
		return Wall;
	}
}

#define CATACLYSM_WAR_TEXT_TEST(TestClass, TestName) \
	IMPLEMENT_SIMPLE_AUTOMATION_TEST(TestClass, TestName, \
		EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter) \
	bool TestClass::RunTest(const FString& Parameters)

CATACLYSM_WAR_TEXT_TEST(FCataclysmWarTextKeysTest,
	"Cataclysm.WarFollowsItsText.ItsKeysAreReadAndOneThatNothingWouldReadIsRefused")
{
	using namespace CataclysmWarFollowsItsTextTest;
	FString Why;
	const auto Reads = [&](const TCHAR* Cell)
	{
		const FCataclysmSkillShapeParams Read = UCataclysmSkillShapes::ParseParams(Cell, &Why);
		TestTrue(FString::Printf(TEXT("'%s' reads (it said '%s')"), Cell, *Why), Read.bValid && Why.IsEmpty());
		return Read;
	};
	TestEqual(TEXT("Shield Bash's 3 seconds"), Reads(BashCell).BlockedDamageWithinSeconds, 3.0f);
	TestEqual(TEXT("Ballista's pin of 1 second"), Reads(BallistaCell).ForcedMovementDuration, 1.0f);
	TestEqual(TEXT("Iron Fortress's ring of 2.5 m"), Reads(FortressCell).RingRadiusCm, 250.0f);
	TestEqual(TEXT("Shockwave Leap's stun within 1.5 m"), Reads(LeapCell).StunRadiusCm, 150.0f);
	const FCataclysmSkillShapeParams Swing = Reads(SwingCell);
	TestEqual(TEXT("Whip Swing's within 1.5 m"), Swing.StunRadiusCm, 150.0f);
	TestEqual(TEXT("of one enemy"), Swing.StunTargets, 1);
	const FCataclysmSkillShapeParams Wire = Reads(WireCell);
	TestTrue(TEXT("Gut Wire is a wire"), Wire.bTrapIsAWire);
	TestEqual(TEXT("one metre ahead"), Wire.TrapLaidAheadCm, 100.0f);
	TestEqual(TEXT("reaching 1.25 m to each side"), Wire.TrapTriggerRadiusCm, 125.0f);

	for (const TCHAR* Cell : {TEXT("Radius=1; Angle=360; BlockedDamageWithin=0"), TEXT("Mode=Leap; Range=9; StunRadius=1.5"),
							  TEXT("Mode=Leap; Range=9; StunSeconds=1; StunRadius=0"),
							  TEXT("Mode=Leap; Range=9; StunSeconds=1; StunTargets=1"),
							  TEXT("Mode=Leap; Range=9; StunSeconds=1; StunRadius=1; StunTargets=1.5"),
							  TEXT("Radius=1; Angle=360; LaidAsWire=1"), TEXT("Radius=1; Angle=360; LaidAhead=1"),
							  TEXT("PlacesTrap=1; Radius=1; Angle=360; LaidAsWire=1"),
							  TEXT("PlacesTrap=1; TriggerRadius=1; Radius=1; Angle=360; LaidAsWire=2"),
							  TEXT("PlacesTrap=1; Radius=1; Angle=360; LaidAhead=0"), TEXT("Duration=5; RingRadius=2.5")})
	{
		TestFalse(FString::Printf(TEXT("'%s' is refused"), Cell), UCataclysmSkillShapes::ParseParams(Cell, &Why).bValid);
	}
	return true;
}

CATACLYSM_WAR_TEXT_TEST(FCataclysmWarTextShieldBashTest,
	"Cataclysm.WarFollowsItsText.ShieldBashAddsWhatItsUserBlockedInTheLastThreeSeconds")
{
	using namespace CataclysmWarFollowsItsTextTest;
	// ELEVEN USERS, each bashing an enemy of its own. What the blow took over what one with no block took: nothing with no
	// block; 500 for a block of 500 a moment ago; 500 still at 2.9 seconds; nothing at 3.1. THE LARGEST, not the last and
	// not the sum: 500 and then 20 gives 500, 20 and then 500 gives 500, and once the 500 is older than 3 seconds the
	// younger 20. FORTY BLOCKS, each smaller than the one before, are more than are kept: the first and largest still counts,
	// and once it is too old the newest does. A second bash has the bonus too. THE CONTROL, the cell without the key: nothing.
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	struct FCase
	{
		const TCHAR* Said;
		const TCHAR* Cell;
		TArray<float> Blocks;
		/** Seconds let pass after each block but the last. */
		float Between;
		/** And after the last, before the bash. */
		float Seconds;
		float More;
		int32 Bashes = 1;
	};
	TArray<float> Forty;
	for (int32 Block = 0; Block < 40; ++Block)
	{
		Forty.Add(500.0f - 10.0f * Block);
	}
	TArray<float> FortyAndOne = Forty;
	FortyAndOne.Add(20.0f);
	const FCase Cases[] = {{TEXT("no block"), BashCell, {}, 0.0f, 0.0f, 0.0f},
						   {TEXT("a block of 500 just now"), BashCell, {500.0f}, 0.0f, 0.0f, 500.0f},
						   {TEXT("a block of 500, 2.9 s ago"), BashCell, {500.0f}, 0.0f, 2.9f, 500.0f},
						   {TEXT("a block of 500, 3.1 s ago"), BashCell, {500.0f}, 0.0f, 3.1f, 0.0f},
						   {TEXT("500 and then 20"), BashCell, {500.0f, 20.0f}, 1.0f, 0.0f, 500.0f},
						   {TEXT("20 and then 500"), BashCell, {20.0f, 500.0f}, 1.0f, 0.0f, 500.0f},
						   {TEXT("500, and 20 two seconds later, 3.1 s after the 500"), BashCell, {500.0f, 20.0f}, 2.0f, 1.1f, 20.0f},
						   {TEXT("forty blocks from 500 down to 110 within a second"), BashCell, Forty, 0.02f, 0.0f, 500.0f},
						   {TEXT("those and a 41st of 20, 0.1 s apart, the last alone young enough"), BashCell, FortyAndOne, 0.1f,
							2.95f, 20.0f},
						   {TEXT("a second bash after one block"), BashCell, {500.0f}, 0.0f, 0.0f, 500.0f, 2},
						   {TEXT("CONTROL, no such key"), BashCellBefore, {500.0f}, 0.0f, 0.0f, 0.0f}};
	float Plain = 0.0f;
	for (int32 Index = 0; Index < UE_ARRAY_COUNT(Cases); ++Index)
	{
		const FCase& Each = Cases[Index];
		const FVector Origin(0.0f, LaneApart * Index, 0.0f);
		ACataclysmEnemyCharacter* User = UserAt(World, Origin);
		ACataclysmEnemyCharacter* Enemy = EnemyAt(World, Origin + FVector(1.5f * M, 0.0f, 0.0f));
		UCataclysmStrikeSkill* Bash =
			User ? Grant<UCataclysmStrikeSkill>(User, ECataclysmAbilitySlot::Heavy, Each.Cell, BashTags, TEXT("Shield Bash"))
				 : nullptr;
		if (!TestTrue(FString::Printf(TEXT("%s: set-up"), Each.Said), User && Enemy && Bash && SystemOf(User)))
		{
			return false;
		}
		for (int32 Block = 0; Block < Each.Blocks.Num(); ++Block)
		{
			SystemOf(User)->NoteBlocked(Enemy, Each.Blocks[Block]);
			World->TimeSeconds += Block + 1 < Each.Blocks.Num() ? Each.Between : Each.Seconds;
		}
		float Took = 0.0f;
		for (int32 Time = 0; Time < Each.Bashes; ++Time)
		{
			// THE HEAVY'S OWN WAIT IS NOT WHAT THIS IS ABOUT, so the second bash starts with none left.
			UCataclysmSkillEffects::RemoveEffectsGranting(User, UCataclysmSkillSlots::CooldownTag(ECataclysmAbilitySlot::Heavy));
			const float Before = LostBy(Enemy);
			if (!TestTrue(FString::Printf(TEXT("%s: the bash is used"), Each.Said), Use(User, Bash)))
			{
				return false;
			}
			Took = LostBy(Enemy) - Before;
		}
		if (Index == 0)
		{
			Plain = Took;
			TestTrue(TEXT("set-up: a bash takes something"), Plain > 1.0f);
		}
		TestEqual(FString::Printf(TEXT("%s: what it took over a bash with no block"), Each.Said), Took - Plain, Each.More,
				  0.5f);
	}
	return true;
}

CATACLYSM_WAR_TEXT_TEST(FCataclysmWarTextShieldBashCriticalTest,
	"Cataclysm.WarFollowsItsText.NoCriticalStrikeRaisesWhatShieldBashAddsAndNoRowForOtherStrikesCutsIt")
{
	using namespace CataclysmWarFollowsItsTextTest;
	// EACH BASH AFTER A BLOCK OF 500 takes 500 more than the same bash with no block: an ordinary one, a critical strike at
	// twice the damage, and one that is not critical under "Non-critical strikes deal 35% less damage". THE CONTROLS: without
	// a block the critical one takes twice the ordinary one's damage and the last 65% of it.
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	struct FCase
	{
		const TCHAR* Said;
		float CritRoll;
		bool bLessWhenNotCritical;
		float OfTheOrdinary;
	};
	const FCase Cases[] = {{TEXT("an ordinary bash"), 100.0f, false, 1.0f},
						   {TEXT("a critical bash"), 0.0f, false, 2.0f},
						   {TEXT("a bash that deals less for being no critical"), 100.0f, true, 0.65f}};
	float Ordinary = 0.0f;
	for (int32 Index = 0; Index < UE_ARRAY_COUNT(Cases); ++Index)
	{
		const FCase& Each = Cases[Index];
		const CataclysmTestWorld::FScopedCritRoll Pinned(Each.CritRoll);
		float Took[2] = {};
		for (int32 Blocked = 0; Blocked < 2; ++Blocked)
		{
			const FVector Origin(0.0f, LaneApart * (2 * Index + Blocked), 0.0f);
			ACataclysmEnemyCharacter* User = UserAt(World, Origin);
			ACataclysmEnemyCharacter* Enemy = EnemyAt(World, Origin + FVector(1.5f * M, 0.0f, 0.0f));
			UCataclysmStrikeSkill* Bash =
				User ? Grant<UCataclysmStrikeSkill>(User, ECataclysmAbilitySlot::Heavy, BashCell, BashTags, TEXT("Shield Bash"))
					 : nullptr;
			if (!TestTrue(FString::Printf(TEXT("%s: set-up"), Each.Said), Enemy && Bash && SystemOf(User)))
			{
				return false;
			}
			SystemOf(User)->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetCritChanceAttribute(), 50.0f);
			SystemOf(User)->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetCritMultiplierAttribute(), 200.0f);
			if (Each.bLessWhenNotCritical)
			{
				FCataclysmStatModifier Less;
				Less.Bucket = ECataclysmStatBucket::More;
				Less.Source = ECataclysmModifierSource::Enchantment;
				Less.Value = -35.0f;
				TMap<FName, FCataclysmStatInputs> Inputs;
				FCataclysmStatInputs& Line = Inputs.FindOrAdd(FName(UCataclysmDamageCalculation::NonCriticalDamageStat));
				Line.Base = UCataclysmDamageCalculation::NormalNonCriticalDamage;
				Line.Modifiers = {Less};
				SystemOf(User)->SetStatInputs(MoveTemp(Inputs));
			}
			if (Blocked == 1)
			{
				SystemOf(User)->NoteBlocked(Enemy, 500.0f);
			}
			if (!TestTrue(FString::Printf(TEXT("%s: the bash is used"), Each.Said), Use(User, Bash)))
			{
				return false;
			}
			Took[Blocked] = LostBy(Enemy);
		}
		Ordinary = Index == 0 ? Took[0] : Ordinary;
		TestTrue(TEXT("set-up: a bash takes something"), Took[0] > 1.0f);
		TestEqual(FString::Printf(TEXT("CONTROL, %s with no block, of the ordinary one's damage"), Each.Said),
				  Took[0] / FMath::Max(1.0f, Ordinary), Each.OfTheOrdinary, 0.01f);
		TestEqual(FString::Printf(TEXT("%s: WHAT THE BLOCK OF 500 ADDED"), Each.Said), Took[1] - Took[0], 500.0f, 0.5f);
	}
	return true;
}

CATACLYSM_WAR_TEXT_TEST(FCataclysmWarTextShieldBashByAnotherTest,
	"Cataclysm.WarFollowsItsText.ABashCastForItsUserAddsWhatTheUserBlockedAtTheShareThatCastDeals")
{
	using namespace CataclysmWarFollowsItsTextTest;
	// A GADGET, A TRAP, AN AFTERIMAGE AND A FOLLOWER all cast the user's skill in one way: `UCataclysmTriggeredSkill::Trigger`,
	// from their own place and named as its caster. At the whole damage such a bash adds the whole 500 the user blocked, at
	// 40% two fifths of it. Each is measured over the same cast with no block.
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	FCataclysmWeaponSkill Skill;
	Skill.Slot = ECataclysmAbilitySlot::Heavy;
	Skill.Name = TEXT("Shield Bash");
	Skill.Shape = ECataclysmSkillShape::Strike;
	Skill.Params = UCataclysmSkillShapes::ParseParams(BashCell);
	Skill.Tags = UCataclysmSkillShapes::TagsFromCell(BashTags);
	Skill.DamagePercent = 100.0f;
	int32 Lane = 0;
	for (const float Share : {1.0f, 0.4f})
	{
		float Took[2] = {};
		for (int32 Blocked = 0; Blocked < 2; ++Blocked)
		{
			const FVector Origin(0.0f, LaneApart * Lane++, 0.0f);
			ACataclysmEnemyCharacter* User = UserAt(World, Origin);
			ACataclysmEnemyCharacter* Caster = UserAt(World, Origin + FVector(10.0f * M, 0.0f, 0.0f));
			ACataclysmEnemyCharacter* Enemy = EnemyAt(World, Origin + FVector(11.5f * M, 0.0f, 0.0f));
			if (!TestTrue(TEXT("set-up: a user, a caster and an enemy"), User && Caster && Enemy && SystemOf(User)))
			{
				return false;
			}
			if (Blocked == 1)
			{
				SystemOf(User)->NoteBlocked(Enemy, 500.0f);
			}
			const FVector From = Caster->GetActorLocation();
			if (!TestTrue(FString::Printf(TEXT("the bash is cast at %.1f of its damage"), Share),
						  UCataclysmTriggeredSkill::Trigger(User, Skill, Enemy->GetActorLocation(), Share, /*bPaysCost=*/false,
															&From, /*CastBy=*/Caster)))
			{
				return false;
			}
			Took[Blocked] = LostBy(Enemy);
		}
		TestTrue(TEXT("set-up: that bash takes something"), Took[0] > 1.0f);
		TestEqual(FString::Printf(TEXT("AT %.1f OF ITS DAMAGE A BLOCK OF 500 ADDS"), Share), Took[1] - Took[0], 500.0f * Share,
				  0.5f);
	}
	return true;
}

CATACLYSM_WAR_TEXT_TEST(FCataclysmWarTextBallistaTest,
	"Cataclysm.WarFollowsItsText.BallistasBoltPinsWhatItStrikesAndIronFortresssDoesNot")
{
	using namespace CataclysmWarFollowsItsTextTest;
	// THE MACHINE BALLISTA PLACES pins the enemy its blow lands on, and still does after a save and a load, and after a load of
	// a file written before the pin was saved, which has none: it is taken from Ballista's row. THE CONTROL: Iron Fortress's
	// ballista strikes for its damage and pins nobody, and nor does one of its row from such a file.
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	for (const bool bFortress : {false, true})
	{
		const FVector Origin(0.0f, bFortress ? LaneApart : 0.0f, 0.0f);
		const TCHAR* const Said = bFortress ? TEXT("CONTROL, Iron Fortress") : TEXT("Ballista");
		FPlayer Player(World, Origin);
		if (!TestTrue(FString::Printf(TEXT("%s: a possessed player"), Said), Player.IsUsable()))
		{
			return false;
		}
		UCataclysmDeployableSkill* Skill = Grant<UCataclysmDeployableSkill>(
			Player.Character, bFortress ? ECataclysmAbilitySlot::Ultimate : ECataclysmAbilitySlot::Special,
			bFortress ? FortressCell : BallistaCell, bFortress ? FortressTags : BallistaTags, Said);
		if (!TestTrue(FString::Printf(TEXT("%s: it is used"), Said), Use(Player.Character, Skill))
			|| !TestTrue(FString::Printf(TEXT("%s: it placed a machine"), Said), Skill->Deployed.Num() > 0 && Skill->Deployed[0]))
		{
			return false;
		}
		ACataclysmMinion* Machine = Skill->Deployed[0];
		ACataclysmEnemyCharacter* Enemy = EnemyAt(World, Origin + FVector(9.0f * M, 0.0f, 0.0f));
		if (!TestNotNull(TEXT("set-up: an enemy"), Enemy))
		{
			return false;
		}
		Machine->AttackTarget(Enemy);
		TestTrue(FString::Printf(TEXT("%s: its blow lands"), Said), LostBy(Enemy) > 0.0f);
		TestEqual(FString::Printf(TEXT("%s: and the enemy is %s"), Said, bFortress ? TEXT("not pinned") : TEXT("PINNED")),
				  UCataclysmSkillEffects::IsPinned(Enemy), !bFortress);
		const FCataclysmSavedMinion Saved = FCataclysmSaveGather::MinionFrom(*Machine);
		Machine->Destroy();
		FCataclysmSavedMinion Older = Saved;
		Older.PinSecondsItsBlowsLay = 0.0f;
		Older.SummoningSkillRow = FName(bFortress ? TEXT("War_Spear_Ultimate") : TEXT("War_Spear_Special"));
		for (const bool bOlder : {false, true})
		{
			const FString Which = FString::Printf(TEXT("%s, loaded%s"), Said, bOlder ? TEXT(" from an older file") : TEXT(""));
			ACataclysmMinion* Back = FCataclysmSaveApply::MinionInto(*World, bOlder ? Older : Saved, *Player.Character);
			ACataclysmEnemyCharacter* Next = EnemyAt(World, Origin + FVector(9.0f * M, bOlder ? 6.0f * M : -6.0f * M, 0.0f));
			if (!TestTrue(Which + TEXT(": it came back, and an enemy stands there"), Back && Next))
			{
				return false;
			}
			TestEqual(Which + TEXT(": the seconds it pins for"), Back->PinSecondsItsBlowsLay, bFortress ? 0.0f : 1.0f);
			Back->AttackTarget(Next);
			TestTrue(Which + TEXT(": its blow lands"), LostBy(Next) > 0.0f);
			TestEqual(Which + (bFortress ? TEXT(": and pins nobody") : TEXT(": AND PINS")), UCataclysmSkillEffects::IsPinned(Next),
					  !bFortress);
			Back->Destroy();
		}
	}
	return true;
}

CATACLYSM_WAR_TEXT_TEST(FCataclysmWarTextBoltedPinTest,
	"Cataclysm.WarFollowsItsText.ABoltedAttackPinsOrBleedsAsTheGadgetItCameFromDoes")
{
	using namespace CataclysmWarFollowsItsTextTest;
	// BOLTED TOGETHER FIRES "ALL THEIR ATTACKS", each as its own gadget made it: Ballista's attack pins and makes nobody bleed,
	// Bolt Turret's makes its target bleed and pins nobody, whichever of the two is bolted onto the other, and after a save and
	// a load too. The attack of the gadget that stays does what it did. Each attack is fired alone, at an enemy of its own.
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);
	const FGameplayTag Bleed = UCataclysmDebuffs::BleedTag();
	const auto Bleeds = [&Bleed](const ACataclysmEnemyCharacter* Enemy)
	{
		const UAbilitySystemComponent* System = Enemy->GetAbilitySystemComponent();
		return System
			&& System->GetActiveEffects(FGameplayEffectQuery::MakeQuery_MatchAnyOwningTags(FGameplayTagContainer(Bleed))).Num() > 0;
	};

	for (const bool bBallistaStays : {false, true})
	{
		const FVector Origin(0.0f, bBallistaStays ? LaneApart : 0.0f, 0.0f);
		const FString Said = bBallistaStays ? TEXT("a turret bolted onto a Ballista") : TEXT("a Ballista bolted onto a turret");
		FPlayer Player(World, Origin);
		if (!TestTrue(Said + TEXT(": a possessed player"), Player.IsUsable()))
		{
			return false;
		}
		const auto Machine = [&](const TCHAR* Type, float North)
		{
			ACataclysmMinion* Made = ACataclysmMinion::Spawn(Player.Character, Origin + FVector(0.0f, North * M, 0.0f),
															 /*Lifetime=*/600.0f, /*bBurns=*/false, Type);
			if (Made)
			{
				Made->OwnDamagePerHit = 50.0f;
			}
			return Made;
		};
		// EACH TAUGHT WHAT ITS SKILL'S ROW TEACHES IT.
		ACataclysmMinion* Ballista = Machine(TEXT("Ballista"), 2.0f);
		ACataclysmMinion* Turret = Machine(TEXT("BoltTurret"), -2.0f);
		if (!TestTrue(Said + TEXT(": two machines"), Ballista && Turret) || !TestTrue(TEXT("set-up: the tag Bleed"), Bleed.IsValid()))
		{
			return false;
		}
		Ballista->PinSecondsItsBlowsLay = 1.0f;
		Turret->DamageOverTimeTagsItsBlowsLay = {Bleed};

		float North = 0.0f;
		const auto Strikes = [&](const TCHAR* Which, bool bBallistasAttack, TFunctionRef<void(AActor*)> Attack)
		{
			ACataclysmEnemyCharacter* Enemy = EnemyAt(World, Origin + FVector(8.0f * M, North, 0.0f));
			North += 4.0f * M;
			const FString Here = FString::Printf(TEXT("%s, %s"), *Said, Which);
			if (!TestNotNull(Here + TEXT(": an enemy"), Enemy))
			{
				return;
			}
			Attack(Enemy);
			TestTrue(Here + TEXT(": it lands"), LostBy(Enemy) > 0.0f);
			TestEqual(Here + (bBallistasAttack ? TEXT(": PINS") : TEXT(": PINS NOBODY")), UCataclysmSkillEffects::IsPinned(Enemy),
					  bBallistasAttack);
			TestEqual(Here + (bBallistasAttack ? TEXT(": MAKES NOBODY BLEED") : TEXT(": MAKES IT BLEED")), Bleeds(Enemy),
					  !bBallistasAttack);
		};

		ACataclysmMinion* Stays = bBallistaStays ? Ballista : Turret;
		Stays->AbsorbGadget(bBallistaStays ? Turret : Ballista);
		Strikes(TEXT("the bolted attack"), !bBallistaStays, [&](AActor* Enemy)
		{
			TestEqual(Said + TEXT(": one bolted attack is fired"), Stays->FireBoltedAttacksAt(Enemy), 1);
		});
		const FCataclysmSavedMinion Saved = FCataclysmSaveGather::MinionFrom(*Stays);
		// ITS OWN BLOW WITHOUT THE HELD ONE, which `AttackTarget` would fire at the same enemy.
		Stays->BoltedAttacks.Reset();
		Strikes(TEXT("the attack of the one that stays"), bBallistaStays, [&](AActor* Enemy) { Stays->AttackTarget(Enemy); });
		Stays->Destroy();

		ACataclysmMinion* Back = FCataclysmSaveApply::MinionInto(*World, Saved, *Player.Character);
		if (!TestNotNull(Said + TEXT(": it came back"), Back))
		{
			return false;
		}
		Strikes(TEXT("the bolted attack after a load"), !bBallistaStays, [&](AActor* Enemy)
		{
			TestEqual(Said + TEXT(": one bolted attack is fired after a load"), Back->FireBoltedAttacksAt(Enemy), 1);
		});
	}
	return true;
}

CATACLYSM_WAR_TEXT_TEST(FCataclysmWarTextStunReachTest,
	"Cataclysm.WarFollowsItsText.ShockwaveLeapStunsOnlyWhoIsBeneathItAndWhipSwingOnlyTheEnemyItHooked")
{
	using namespace CataclysmWarFollowsItsTextTest;
	// SHOCKWAVE LEAP lands 9 m ahead. The enemy 1 m from there is struck and stunned; the one 3 m from there is struck and
	// not stunned. WHIP SWING aimed at an enemy 10 m ahead stuns that one; the one 1.2 m from it and the one a metre from where
	// it began are struck and not stunned. AIMED AT THE GROUND half a metre beside an enemy it strikes that enemy and stuns
	// nobody, and nor does it when a wall stops it a metre from one. THE CONTROLS are the cells without the keys, with which
	// every enemy struck is stunned.
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	struct FStands
	{
		FVector At;
		bool bStunned;
	};
	struct FCase
	{
		const TCHAR* Said;
		const TCHAR* Cell;
		const TCHAR* Tags;
		/** How far ahead it is aimed, its whole range. */
		float Metres;
		TArray<FStands> Enemies;
		/** A wall across its way, its near side 4.5 m ahead. */
		bool bWall = false;
	};
	const FCase Cases[] = {
		{TEXT("Shockwave Leap"), LeapCell, LeapTags, 9.0f,
		 {{FVector(9.0f * M, 1.0f * M, 0.0f), true}, {FVector(9.0f * M, -3.0f * M, 0.0f), false}}},
		{TEXT("CONTROL, Shockwave Leap without the key"), LeapCellBefore, LeapTags, 9.0f,
		 {{FVector(9.0f * M, 1.0f * M, 0.0f), true}, {FVector(9.0f * M, -3.0f * M, 0.0f), true}}},
		{TEXT("Whip Swing"), SwingCell, SwingTags, 10.0f,
		 {{FVector(10.0f * M, 0.0f, 0.0f), true}, {FVector(10.0f * M, -1.2f * M, 0.0f), false},
		  {FVector(0.0f, 1.0f * M, 0.0f), false}}},
		{TEXT("Whip Swing at the ground beside an enemy"), SwingCell, SwingTags, 10.0f,
		 {{FVector(10.0f * M, 0.55f * M, 0.0f), false}}},
		{TEXT("Whip Swing stopped by a wall beside an enemy"), SwingCell, SwingTags, 10.0f,
		 {{FVector(3.9f * M, 1.1f * M, 0.0f), false}}, /*bWall=*/true},
		{TEXT("CONTROL, Whip Swing without the keys"), SwingCellBefore, SwingTags, 10.0f,
		 {{FVector(10.0f * M, 0.5f * M, 0.0f), true}, {FVector(10.0f * M, -1.2f * M, 0.0f), true},
		  {FVector(0.0f, 1.0f * M, 0.0f), true}}}};
	for (int32 Index = 0; Index < UE_ARRAY_COUNT(Cases); ++Index)
	{
		const FCase& Each = Cases[Index];
		const FVector Origin(0.0f, LaneApart * Index, 0.0f);
		ACataclysmEnemyCharacter* User = UserAt(World, Origin);
		TArray<ACataclysmEnemyCharacter*> Enemies;
		for (const FStands& One : Each.Enemies)
		{
			Enemies.Add(EnemyAt(World, Origin + One.At));
		}
		if (Each.bWall)
		{
			WallAt(World, Origin + FVector(5.0f * M, 0.0f, 0.0f), FVector(50.0f, 1000.0f, 300.0f));
		}
		UCataclysmMovementSkill* Move =
			User ? Grant<UCataclysmMovementSkill>(User, ECataclysmAbilitySlot::Movement, Each.Cell, Each.Tags, Each.Said)
				 : nullptr;
		if (!TestTrue(FString::Printf(TEXT("%s: it is used"), Each.Said), Move && !Enemies.Contains(nullptr)
				&& UseAimedAt(User, Move, Origin + FVector(Each.Metres * M, 0.0f, 0.0f))))
		{
			return false;
		}
		for (int32 One = 0; One < Enemies.Num(); ++One)
		{
			TestTrue(FString::Printf(TEXT("%s: enemy %d is struck"), Each.Said, One), LostBy(Enemies[One]) > 0.0f);
			TestEqual(FString::Printf(TEXT("%s: enemy %d is %s"), Each.Said, One,
									  Each.Enemies[One].bStunned ? TEXT("stunned") : TEXT("not stunned")),
					  UCataclysmSkillEffects::IsStunned(Enemies[One]), Each.Enemies[One].bStunned);
		}
	}
	return true;
}

CATACLYSM_WAR_TEXT_TEST(FCataclysmWarTextFortressTest,
	"Cataclysm.WarFollowsItsText.IronFortressStandsAroundItsUserAndNothingOfItInAWall")
{
	using namespace CataclysmWarFollowsItsTextTest;
	// A PLAYER AIMING ALONG +X. The five stand 2.5 m from the player, 72 degrees apart: the two ballistas in front, at 36
	// degrees to each side, within the 4 m Bolted Together joins them at. WITH A WALL 1.5 m behind the player, nothing
	// stands in it or beyond it and the ones in front stand where they did. THE CONTROL: the cell without the ring, all five
	// within a metre of the player's place.
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const TCHAR* const NoRing =
		TEXT("Minions=Ballista:2, SpikeTrap:3; FervourReserve=20; TrapFervourReserve=5; HealthPercent=150");

	for (int32 Lane = 0; Lane < 3; ++Lane)
	{
		const FVector Origin(0.0f, LaneApart * Lane, 0.0f);
		const FString Said = FString::Printf(TEXT("LANE %d"), Lane);
		FPlayer Player(World, Origin);
		if (!TestTrue(Said + TEXT(": a possessed player"), Player.IsUsable()))
		{
			return false;
		}
		if (Lane == 1)
		{
			WallAt(World, Origin - FVector(2.5f * M, 0.0f, 0.0f), FVector(100.0f, 1000.0f, 300.0f));
		}
		UCataclysmDeployableSkill* Skill = Grant<UCataclysmDeployableSkill>(
			Player.Character, ECataclysmAbilitySlot::Ultimate, Lane == 2 ? NoRing : FortressCell, FortressTags,
			TEXT("Iron Fortress"));
		if (!TestTrue(Said + TEXT(": it is used"), Use(Player.Character, Skill))
			|| !TestEqual(Said + TEXT(": five are placed"), Skill->Deployed.Num(), 5) || Skill->Deployed.Contains(nullptr))
		{
			return false;
		}
		for (int32 Index = 0; Index < 5; ++Index)
		{
			const ACataclysmMinion* Machine = Skill->Deployed[Index];
			const FVector At = Machine->GetActorLocation() - Origin;
			AddInfo(FString::Printf(TEXT("%s: number %d stands at (%.0f, %.0f)"), *Said, Index, At.X, At.Y));
			if (Lane == 2)
			{
				TestTrue(FString::Printf(TEXT("%s, CONTROL: number %d stands at the player's place"), *Said, Index),
						 At.Size2D() < 1.0f * M);
				continue;
			}
			TestEqual(FString::Printf(TEXT("%s: number %d is a ballista only when it is of the first two"), *Said, Index),
					  Machine->IsGadget(), Index < 2);
			if (Lane == 0 || Index < 2)
			{
				const float Degrees = -36.0f + 72.0f * Index;
				const FVector Place = FVector(2.5f * M, 0.0f, 0.0f).RotateAngleAxis(Degrees, FVector::UpVector);
				TestEqual(FString::Printf(TEXT("%s: number %d stands on the ring at %.0f degrees"), *Said, Index, Degrees),
						  static_cast<float>(FVector::Dist2D(At, Place)), 0.0f, 5.0f);
			}
			else
			{
				TestTrue(FString::Printf(TEXT("%s: number %d stands on the player's side of the wall"), *Said, Index),
						 At.X > -1.5f * M);
			}
		}
	}
	return true;
}

CATACLYSM_WAR_TEXT_TEST(FCataclysmWarTextGutWireTest,
	"Cataclysm.WarFollowsItsText.GutWireLiesAcrossTheAimAMetreAheadAndIsSetOffByWhoCrossesIt")
{
	using namespace CataclysmWarFollowsItsTextTest;
	// A USER FACING +X lays the wire a metre ahead, along Y, 1.25 m to each side. A test world runs no trap's step, so each
	// is stepped by hand. NOTHING SETS IT OFF standing 1 m before or behind it, though the trap of before went off within 1.5
	// m, nor 1 m past its end. STANDING ON ITS END sets it off, though that is 1.2 m from its middle. A RUNNER seen 2 m before
	// it at one step and 2 m behind it at the next has crossed it and is cut; one that ran past its end has not. A runner last
	// seen a second ago is not judged by where it was.
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	struct FCase
	{
		const TCHAR* Said;
		FVector First;
		FVector Then;
		float SecondsBetween;
		bool bSetsItOff;
	};
	const float Quarter = ACataclysmMinion::DeviceStepSeconds;
	const FCase Cases[] = {
		{TEXT("behind it by a metre"), FVector(2.0f * M, 0.0f, 0.0f), FVector(2.0f * M, 0.0f, 0.0f), Quarter, false},
		{TEXT("before it by a metre"), FVector(0.0f, 0.9f * M, 0.0f), FVector(0.0f, 0.9f * M, 0.0f), Quarter, false},
		{TEXT("a metre past its end"), FVector(1.0f * M, 2.25f * M, 0.0f), FVector(1.0f * M, 2.25f * M, 0.0f), Quarter, false},
		{TEXT("ON ITS END"), FVector(4.0f * M, 1.2f * M, 0.0f), FVector(1.0f * M, 1.2f * M, 0.0f), Quarter, true},
		{TEXT("OVER IT BETWEEN TWO STEPS"), FVector(3.0f * M, 0.0f, 0.0f), FVector(-1.0f * M, 0.5f * M, 0.0f), Quarter, true},
		{TEXT("past its end between two steps"), FVector(3.0f * M, 2.5f * M, 0.0f), FVector(-1.0f * M, 2.5f * M, 0.0f), Quarter,
		 false},
		{TEXT("over it, seen a second ago"), FVector(3.0f * M, 0.0f, 0.0f), FVector(-1.0f * M, 0.5f * M, 0.0f), 1.0f, false}};
	for (int32 Index = 0; Index < UE_ARRAY_COUNT(Cases); ++Index)
	{
		const FCase& Each = Cases[Index];
		const FVector Origin(0.0f, LaneApart * Index, 0.0f);
		ACataclysmEnemyCharacter* User = UserAt(World, Origin);
		// WITH A FERVOUR POOL, which the wire reserves part of and these bodies have none of.
		if (UCataclysmAbilitySystemComponent* System = SystemOf(User))
		{
			if (!System->GetSet<UCataclysmClassResourceAttributeSet>())
			{
				System->AddAttributeSetSubobject(NewObject<UCataclysmClassResourceAttributeSet>(User));
			}
			System->SetNumericAttributeBase(UCataclysmClassResourceAttributeSet::GetMaxClassResourceAttribute(), 150.0f);
			System->SetNumericAttributeBase(UCataclysmClassResourceAttributeSet::GetClassResourceAttribute(), 150.0f);
		}
		UCataclysmStrikeSkill* Skill =
			User ? Grant<UCataclysmStrikeSkill>(User, ECataclysmAbilitySlot::Heavy, WireCell, WireTags, TEXT("Gut Wire"))
				 : nullptr;
		if (!TestTrue(FString::Printf(TEXT("%s: the wire is laid"), Each.Said), Skill && Use(User, Skill)))
		{
			return false;
		}
		const TArray<ACataclysmMinion*> Laid = ACataclysmMinion::SkillTrapsOf(User);
		if (!TestEqual(FString::Printf(TEXT("%s: one wire"), Each.Said), Laid.Num(), 1))
		{
			return false;
		}
		ACataclysmMinion* const Wire = Laid[0];
		if (Index == 0)
		{
			TestEqual(TEXT("IT LIES A METRE AHEAD OF ITS USER"), Apart(Wire, Origin + FVector(1.0f * M, 0.0f, 0.0f)), 0.0f,
					  1.0f);
			FVector From;
			FVector To;
			Wire->WireEnds(125.0f, From, To);
			TestEqual(TEXT("one end 1.25 m to one side"),
					  static_cast<float>(FVector::Dist2D(From, Origin + FVector(1.0f * M, -1.25f * M, 0.0f))), 0.0f, 1.0f);
			TestEqual(TEXT("and the other 1.25 m to the other"),
					  static_cast<float>(FVector::Dist2D(To, Origin + FVector(1.0f * M, 1.25f * M, 0.0f))), 0.0f, 1.0f);
		}
		ACataclysmEnemyCharacter* Enemy = EnemyAt(World, Origin + Each.First);
		if (!TestNotNull(TEXT("set-up: an enemy"), Enemy)
			|| !TestFalse(FString::Printf(TEXT("%s: where it is seen first it sets nothing off"), Each.Said),
						  Wire->StepSkillTrap()))
		{
			return false;
		}
		World->TimeSeconds += Each.SecondsBetween;
		Enemy->SetActorLocation(Origin + Each.Then, /*bSweep=*/false, nullptr, ETeleportType::TeleportPhysics);
		TestEqual(FString::Printf(TEXT("%s: the wire goes off"), Each.Said), Wire->StepSkillTrap(), Each.bSetsItOff);
		TestEqual(FString::Printf(TEXT("%s: and cuts it"), Each.Said), LostBy(Enemy) > 0.0f, Each.bSetsItOff);
	}
	return true;
}

#endif  // WITH_AUTOMATION_TESTS
