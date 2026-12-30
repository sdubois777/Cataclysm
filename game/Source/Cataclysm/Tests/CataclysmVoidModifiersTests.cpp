// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystemComponent.h"
#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmAilments.h"
#include "AbilitySystem/CataclysmCombatAttributeSet.h"
#include "AbilitySystem/CataclysmCombatEvents.h"
#include "AbilitySystem/CataclysmCommand.h"
#include "AbilitySystem/CataclysmGroundZone.h"
#include "AbilitySystem/CataclysmHurtingFloor.h"
#include "AbilitySystem/CataclysmMinion.h"
#include "AbilitySystem/CataclysmResistanceAttributeSet.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmSkillShape.h"
#include "AbilitySystem/CataclysmSkillTemplates.h"
#include "AbilitySystem/CataclysmStatPipeline.h"
#include "AbilitySystem/CataclysmTargeting.h"
#include "AbilitySystem/CataclysmTeams.h"
#include "AbilitySystem/CataclysmTelegraphMarker.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "Character/CataclysmAbyssalWardenBossCharacter.h"
#include "Character/CataclysmChampionCharacter.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "Character/CataclysmEnemyModifiers.h"
#include "Character/CataclysmEventHorizon.h"
#include "Character/CataclysmGatekeeperCharacter.h"
#include "Character/CataclysmImpCharacter.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "Character/CataclysmVoidModifiers.h"
#include "Dungeon/CataclysmDungeonGameMode.h"
#include "Dungeon/CataclysmDungeonStairs.h"
#include "Dungeon/CataclysmFloorContents.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "Interface/CataclysmCombatOverlay.h"
#include "Interface/CataclysmPlayerEffects.h"
#include "Interface/CataclysmSkillBar.h"
#include "Items/CataclysmDroppedItem.h"
#include "Misc/ScopeExit.h"
#include "Player/CataclysmPlayerState.h"
#include "Tests/CataclysmTestWorld.h"

/**
 * The Void's eight enemy modifiers of 2026-12-22, each with a control where the modifier is absent. The rows are
 * `game/Data/EnemyModifiers.csv`; every figure is in `FCataclysmVoidModifiers` and `docs/DECISIONS.md`.
 *
 * THE RIG IS THE WAR MODIFIER TESTS': a possessed player with 1000 health and nothing that could turn a blow aside, and
 * creatures a few metres off with 1000 health and hits of 20. Void Twin and Event Horizon use a built floor, because
 * only the dungeon can place a creature and only a floor has stairs.
 *
 * NOTHING TICKS A TEST WORLD, so a test takes the quarter-second steps itself.
 */
namespace CataclysmVoidModifiersTest
{
	using Vital = UCataclysmVitalAttributeSet;
	using Void = FCataclysmVoidModifiers;

	constexpr float VoidModifiersMostHealth = 1000.0f;
	constexpr float VoidModifiersHit = 20.0f;

	/** A player the game finds as "the player": a player state, a controller possessing a pawn. */
	struct FVoidModifiersPlayer
	{
		explicit FVoidModifiersPlayer(UWorld* World)
		{
			State = World->SpawnActor<ACataclysmPlayerState>();
			Controller = World->SpawnActor<APlayerController>(APlayerController::StaticClass());
			Character = World->SpawnActor<ACataclysmPlayerCharacter>(FVector::ZeroVector, FRotator::ZeroRotator);
			if (!State || !Controller || !Character)
			{
				return;
			}
			Controller->SetPlayerState(State);
			Controller->Possess(Character);
			System = Cast<UCataclysmAbilitySystemComponent>(Character->GetAbilitySystemComponent());
			Expose();
		}

		/** 1000 health of 1000, no regeneration, and nothing that turns a blow aside or shrinks it. */
		void Expose() const
		{
			if (!System)
			{
				return;
			}
			System->SetStatInputs(TMap<FName, FCataclysmStatInputs>());
			System->SetNumericAttributeBase(Vital::GetMaxHealthAttribute(), VoidModifiersMostHealth);
			System->SetNumericAttributeBase(Vital::GetHealthAttribute(), VoidModifiersMostHealth);
			System->SetNumericAttributeBase(Vital::GetMaxEnergyShieldAttribute(), 0.0f);
			System->SetNumericAttributeBase(Vital::GetEnergyShieldAttribute(), 0.0f);
			System->SetNumericAttributeBase(Vital::GetHealthRegenAttribute(), 0.0f);
			System->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetArmorAttribute(), 0.0f);
			System->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetEvasionAttribute(), 0.0f);
			System->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetBlockChanceAttribute(), 0.0f);
			System->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetDamageReductionAttribute(), 0.0f);
			System->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetAttackDamageAttribute(), 100.0f);
			System->SetNumericAttributeBase(UCataclysmResistanceAttributeSet::GetVoidResistanceAttribute(), 0.0f);
		}

		bool IsUsable() const { return Character && System; }
		float Health() const { return System->GetNumericAttribute(Vital::GetHealthAttribute()); }

		ACataclysmPlayerState* State = nullptr;
		APlayerController* Controller = nullptr;
		ACataclysmPlayerCharacter* Character = nullptr;
		UCataclysmAbilitySystemComponent* System = nullptr;
	};

	/** A plain creature of the monsters' side with 1000 health and hits of 20 that cannot dodge, carrying `Row`. */
	ACataclysmEnemyCharacter* VoidCreatureAt(UWorld* World, const FVector& Where, const TCHAR* Row)
	{
		FActorSpawnParameters Spawn;
		Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;
		ACataclysmEnemyCharacter* Creature = World->SpawnActor<ACataclysmEnemyCharacter>(
			ACataclysmEnemyCharacter::StaticClass(), Where, FRotator::ZeroRotator, Spawn);
		if (!Creature)
		{
			return nullptr;
		}
		if (Row)
		{
			Creature->ModifierRows.Add(FName(Row));
		}
		Creature->SetHealth(VoidModifiersMostHealth);
		Creature->SetAttackDamage(VoidModifiersHit);
		if (UAbilitySystemComponent* System = Creature->GetAbilitySystemComponent())
		{
			System->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetEvasionAttribute(), 0.0f);
		}
		return Creature;
	}

	/** Every one of the eight on one creature. */
	void VoidCarryAll(ACataclysmEnemyCharacter* Creature)
	{
		for (const TCHAR* Row : {Void::VoidTwinRow, Void::VoidRiftRow, Void::NullificationFieldRow,
								 Void::CrawlingInsanityRow, Void::EchoesOfTheVoidRow, Void::AllConsumingRow,
								 Void::CorruptedRow, Void::EventHorizonRow})
		{
			Creature->ModifierRows.AddUnique(FName(Row));
		}
	}

	float VoidHealthOf(const AActor* Who)
	{
		const UAbilitySystemComponent* System = UCataclysmTargeting::AbilitySystemOf(Who);
		return System ? System->GetNumericAttribute(Vital::GetHealthAttribute()) : -1.0f;
	}

	/** A blow that can be neither evaded nor critical, and what it took from `Struck`'s health. */
	float VoidBlowTook(AActor* From, AActor* Struck, float Damage)
	{
		const float Before = VoidHealthOf(Struck);
		FCataclysmHitDelivery Delivery;
		Delivery.bCannotBeEvaded = true;
		Delivery.bCannotCriticallyStrike = true;
		UCataclysmSkillEffects::ApplyDirectDamage(From, Struck, Damage, Delivery);
		return Before - VoidHealthOf(Struck);
	}

	/** Quarter-second steps of one character. */
	void VoidSteps(AActor* Character, int32 Steps)
	{
		for (int32 Step = 0; Step < Steps; ++Step)
		{
			UCataclysmEnemyModifiers::TimedStep(Character, 0.25f);
		}
	}

	constexpr int32 VoidStepsIn(float Seconds) { return static_cast<int32>(Seconds * 4.0f + 0.5f); }

	/** The patches of this kind lying in the world. */
	TArray<ACataclysmGroundZone*> VoidGroundIn(UWorld* World, ECataclysmVoidGround Kind)
	{
		TArray<ACataclysmGroundZone*> Found;
		for (TActorIterator<ACataclysmGroundZone> It(World); It; ++It)
		{
			if (IsValid(*It) && It->VoidGround == Kind)
			{
				Found.Add(*It);
			}
		}
		return Found;
	}

	int32 VoidHolesIn(UWorld* World)
	{
		int32 Found = 0;
		for (TActorIterator<ACataclysmEventHorizon> It(World); It; ++It)
		{
			Found += IsValid(*It) ? 1 : 0;
		}
		return Found;
	}

	/** The player's debuffs in words, as the interface lists them. */
	FString VoidPlayerWords(const FVoidModifiersPlayer& Player)
	{
		TArray<FString> Words;
		for (const FCataclysmPlayerEffect& Entry : UCataclysmPlayerEffects::EntriesFor(Player.Character))
		{
			Words.Add(UCataclysmPlayerEffects::TextFor(Entry));
		}
		return FString::Join(Words, TEXT(", "));
	}

	/** The lock on the player now, as a number a test can compare. */
	int32 VoidLockOn(const FVoidModifiersPlayer& Player) { return static_cast<int32>(Void::LockOn(Player.Character)); }

	/** A strike granted to the player on `Slot`, with no cooldown and no cost. */
	UCataclysmStrikeSkill* VoidGrantStrike(const FVoidModifiersPlayer& Player, ECataclysmAbilitySlot Slot)
	{
		const FGameplayAbilitySpecHandle Handle = Player.System->GiveAbilityInSlot(
			UCataclysmStrikeSkill::StaticClass(), Slot, /*Level=*/100, Player.Character);
		FGameplayAbilitySpec* Spec = Handle.IsValid() ? Player.System->FindAbilitySpecFromHandle(Handle) : nullptr;
		UCataclysmStrikeSkill* Granted = Spec ? Cast<UCataclysmStrikeSkill>(Spec->GetPrimaryInstance()) : nullptr;
		if (Granted)
		{
			Granted->SkillName = TEXT("Test Skill");
			Granted->Params = UCataclysmSkillShapes::ParseParams(TEXT("Radius=3; Angle=360"));
			Granted->CooldownOverride = 0.0f;
			Granted->ManaCostOverride = 0.0f;
		}
		return Granted;
	}

	/** Whether the player may use `Skill` now, asked as a key press asks it. */
	bool VoidMayUse(const FVoidModifiersPlayer& Player, const UCataclysmSkillTemplate* Skill)
	{
		return Skill
			&& Skill->CanActivateAbility(Skill->GetCurrentAbilitySpecHandle(), Player.System->AbilityActorInfo.Get());
	}

	/** Whether the skill bar draws the skill on `Slot` as locked. */
	bool VoidBarLocks(const FVoidModifiersPlayer& Player, ECataclysmAbilitySlot Slot)
	{
		for (const FCataclysmSkillBarSlot& Box : UCataclysmSkillBar::Read(Player.Character))
		{
			if (Box.Slot == Slot)
			{
				return Box.bLocked;
			}
		}
		return false;
	}

	/** An empty built floor with the player laid bare, as the Death modifier tests make one. */
	ACataclysmDungeonGameMode* VoidFloor(FAutomationTestBase& Test, UWorld* World, const FVoidModifiersPlayer& Player)
	{
		ACataclysmDungeonGameMode* Mode = World->SpawnActor<ACataclysmDungeonGameMode>();
		if (!Test.TestNotNull(TEXT("the dungeon game mode spawned"), Mode)
			|| !Test.TestTrue(TEXT("a possessed player with an ability system"), Player.IsUsable()))
		{
			return nullptr;
		}
		Mode->StartPlay();
		Mode->DungeonModifiers.Reset();
		Mode->FloorNumber = 1;
		Mode->ImpRarityStep = 0;
		if (!Test.TestNotNull(TEXT("the world announces deaths"), UCataclysmCombatEvents::In(World))
			|| !Test.TestNotNull(TEXT("the floor was built"), Mode->BuildFloor()))
		{
			return nullptr;
		}
		Mode->ClearFloorEnemies();
		Player.Expose();
		return Mode;
	}

	/** An Elite Imp with `Health` of `Health` that cannot dodge, on the floor's list, carrying `Row`. */
	ACataclysmEnemyCharacter* VoidEliteImp(UWorld* World, ACataclysmDungeonGameMode* Mode, const FVector& Where,
										   float Health, const TCHAR* Row)
	{
		FActorSpawnParameters Spawn;
		Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;
		ACataclysmEnemyCharacter* Imp = World->SpawnActor<ACataclysmImpCharacter>(
			ACataclysmImpCharacter::StaticClass(), Where, FRotator::ZeroRotator, Spawn);
		if (!Imp)
		{
			return nullptr;
		}
		Imp->SetAttackDamage(VoidModifiersHit);
		Imp->SetRarityStep(1);
		if (UAbilitySystemComponent* System = Imp->GetAbilitySystemComponent())
		{
			System->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetEvasionAttribute(), 0.0f);
			System->SetNumericAttributeBase(Vital::GetMaxHealthAttribute(), Health);
			System->SetNumericAttributeBase(Vital::GetHealthAttribute(), Health);
			System->SetNumericAttributeBase(Vital::GetEnergyShieldAttribute(), 0.0f);
		}
		if (Row)
		{
			Imp->ModifierRows.Add(FName(Row));
		}
		Mode->FloorEnemies.Add(Imp);
		return Imp;
	}

	/** The second halves on the floor's list. */
	TArray<ACataclysmEnemyCharacter*> VoidHalvesOn(const ACataclysmDungeonGameMode* Mode)
	{
		TArray<ACataclysmEnemyCharacter*> Found;
		for (ACataclysmEnemyCharacter* Creature : Mode->FloorEnemies)
		{
			if (IsValid(Creature) && Creature->VoidModifierState.bIsASplitHalf)
			{
				Found.Add(Creature);
			}
		}
		return Found;
	}
}

#define CATACLYSM_VOID_MODIFIER_TEST(TestClass, TestName) \
	IMPLEMENT_SIMPLE_AUTOMATION_TEST(TestClass, TestName, \
		EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter) \
	bool TestClass::RunTest(const FString& Parameters)

/** A world that has begun play, destroyed at the end of the test. */
#define CATACLYSM_VOID_MODIFIER_WORLD() \
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay(); \
	if (!TestNotNull(TEXT("a world"), World)) \
	{ \
		return false; \
	} \
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); }

CATACLYSM_VOID_MODIFIER_TEST(FCataclysmVoidModifierVoidTwinTest,
	"Cataclysm.VoidModifiers.VoidTwinSplitsOnceIntoTwoHalvesAtTheFirstHitAboveATenth")
{
	using namespace CataclysmVoidModifiersTest;
	CATACLYSM_VOID_MODIFIER_WORLD();

	const FVoidModifiersPlayer Player(World);
	ACataclysmDungeonGameMode* Mode = VoidFloor(*this, World, Player);
	if (!Mode)
	{
		return false;
	}
	ACataclysmEnemyCharacter* Plain = VoidEliteImp(World, Mode, FVector(-400.0f, 0.0f, 0.0f), 1000.0f, nullptr);
	ACataclysmEnemyCharacter* Splitter =
		VoidEliteImp(World, Mode, FVector(400.0f, 0.0f, 0.0f), 1000.0f, Void::VoidTwinRow);
	if (!TestNotNull(TEXT("set-up: a plain Elite"), Plain) || !TestNotNull(TEXT("set-up: a Void Twin Elite"), Splitter))
	{
		return false;
	}

	// THE CONTROL: the same heavy hit splits nothing without the row.
	TestTrue(TEXT("set-up: a heavy hit on the plain one"), VoidBlowTook(Player.Character, Plain, 400.0f) > 100.0f);
	VoidSteps(Plain, 1);
	TestEqual(TEXT("a creature without the row does not split"), VoidHalvesOn(Mode).Num(), 0);

	// A HIT OF A TENTH OR LESS DOES NOTHING, AND NEITHER DOES A TICK, HOWEVER LARGE.
	const float Light = VoidBlowTook(Player.Character, Splitter, 60.0f);
	TestTrue(*FString::Printf(TEXT("set-up: a light hit took %.1f"), Light), Light > 0.0f && Light <= 100.0f);
	Void::OnHealthLost(Splitter, Player.Character, 500.0f, /*bAHit=*/false);
	VoidSteps(Splitter, 1);
	TestEqual(TEXT("neither a light hit nor a tick splits it"), VoidHalvesOn(Mode).Num(), 0);

	// THE HEAVY HIT.
	const float Heavy = VoidBlowTook(Player.Character, Splitter, 200.0f);
	const float Left = VoidHealthOf(Splitter);
	if (!TestTrue(*FString::Printf(TEXT("set-up: a heavy hit took %.1f and left %.1f"), Heavy, Left),
				  Heavy > 100.0f && Left > 100.0f))
	{
		return false;
	}
	VoidSteps(Splitter, 1);
	const TArray<ACataclysmEnemyCharacter*> Halves = VoidHalvesOn(Mode);
	if (!TestEqual(TEXT("it splits once"), Halves.Num(), 1))
	{
		return false;
	}
	ACataclysmEnemyCharacter* Half = Halves[0];
	TestEqual(TEXT("the creature keeps half of what was left"), VoidHealthOf(Splitter), Left * 0.5f, 0.5f);
	TestEqual(TEXT("and the second half has as much, though a Common's own maximum is lower"), VoidHealthOf(Half),
			  Left * 0.5f, 0.5f);
	TestEqual(TEXT("the second half is a Common"), Half->RarityStep, 0);
	TestTrue(TEXT("of the same kind"), Half->GetClass() == Splitter->GetClass());
	TestFalse(TEXT("its death pays nothing"), Half->PaysForItsDeath());
	TestTrue(TEXT("and the creature's own still pays"), Splitter->PaysForItsDeath());
	TestTrue(TEXT("the second half says Split under its bar"),
			 UCataclysmCombatOverlay::StatusLineFor(Half).Contains(TEXT("Split")));

	// ONCE IN ITS LIFE, AND A SECOND HALF NEVER, even if it carried the row.
	Half->ModifierRows.AddUnique(FName(Void::VoidTwinRow));
	const float Again = VoidBlowTook(Player.Character, Splitter, 200.0f);
	const float OnTheHalf = VoidBlowTook(Player.Character, Half, 200.0f);
	TestTrue(*FString::Printf(TEXT("set-up: both are hit hard again: %.1f and %.1f"), Again, OnTheHalf),
			 Again > 100.0f && OnTheHalf > 100.0f);
	VoidSteps(Splitter, 1);
	VoidSteps(Half, 1);
	TestEqual(TEXT("nothing splits again"), VoidHalvesOn(Mode).Num(), 1);
	return true;
}

CATACLYSM_VOID_MODIFIER_TEST(FCataclysmVoidModifierVoidRiftTest,
	"Cataclysm.VoidModifiers.VoidRiftWarnsASecondAtThePlayersFeetAndThenHurtsForHalfAHitASecond")
{
	using namespace CataclysmVoidModifiersTest;
	CATACLYSM_VOID_MODIFIER_WORLD();

	const FVoidModifiersPlayer Player(World);
	ACataclysmEnemyCharacter* Plain = VoidCreatureAt(World, FVector(-500.0f, 0.0f, 0.0f), nullptr);
	ACataclysmEnemyCharacter* Far = VoidCreatureAt(World, FVector(0.0f, 2600.0f, 0.0f), Void::VoidRiftRow);
	ACataclysmEnemyCharacter* Rifter = VoidCreatureAt(World, FVector(500.0f, 0.0f, 0.0f), Void::VoidRiftRow);
	if (!TestTrue(TEXT("set-up: a player"), Player.IsUsable()) || !TestNotNull(TEXT("set-up: a plain creature"), Plain)
		|| !TestNotNull(TEXT("set-up: one out of reach"), Far) || !TestNotNull(TEXT("set-up: a Void Rift"), Rifter))
	{
		return false;
	}

	// THE TWO CONTROLS: no row, and nobody within twenty metres.
	VoidSteps(Plain, VoidStepsIn(8.0f));
	VoidSteps(Far, VoidStepsIn(8.0f));
	TestEqual(TEXT("neither opens a rift"), VoidGroundIn(World, ECataclysmVoidGround::Rift).Num(), 0);
	TestFalse(TEXT("nor draws a circle"),
			  Plain->VoidModifierState.RiftMarker.IsValid() || Far->VoidModifierState.RiftMarker.IsValid());

	VoidSteps(Rifter, VoidStepsIn(6.0f) - 1);
	TestFalse(TEXT("nothing is drawn before six seconds"), Rifter->VoidModifierState.RiftMarker.IsValid());
	VoidSteps(Rifter, 1);
	TestTrue(TEXT("a circle is drawn at six seconds"), Rifter->VoidModifierState.RiftMarker.IsValid());
	TestTrue(TEXT("at the player's feet"),
			 FVector::Dist2D(Rifter->VoidModifierState.RiftAt, Player.Character->GetActorLocation()) < 1.0);
	VoidSteps(Rifter, VoidStepsIn(1.0f) - 1);
	TestEqual(TEXT("and no rift for the rest of the second"), VoidGroundIn(World, ECataclysmVoidGround::Rift).Num(), 0);
	VoidSteps(Rifter, 1);
	const TArray<ACataclysmGroundZone*> Rifts = VoidGroundIn(World, ECataclysmVoidGround::Rift);
	if (!TestEqual(TEXT("then one rift"), Rifts.Num(), 1))
	{
		return false;
	}
	TestFalse(TEXT("and the circle is gone"), Rifter->VoidModifierState.RiftMarker.IsValid());
	TestTrue(TEXT("IT IS A TEAR IN THE FLOOR WITH TEETH"), Rifts[0]->GetHurtingFloor() && Rifts[0]->GetHurtingFloor()->GetKind() == ECataclysmFloorKind::Rift);
	TestTrue(TEXT("two metres wide each way"),
			 Rifts[0]->Covers(Player.Character->GetActorLocation() + FVector(190.0f, 0.0f, 0.0f))
				 && !Rifts[0]->Covers(Player.Character->GetActorLocation() + FVector(210.0f, 0.0f, 0.0f)));

	const float Before = Player.Health();
	Rifts[0]->Sweep();
	TestEqual(TEXT("a second in it takes half of one of its hits"), Before - Player.Health(), VoidModifiersHit * 0.5f,
			  0.05f);
	VoidSteps(Player.Character, 1);
	TestTrue(TEXT("the player's list names it"), VoidPlayerWords(Player).Contains(TEXT("Void Rift")));
	TestEqual(TEXT("a rift locks no skill"), VoidLockOn(Player), static_cast<int32>(ECataclysmVoidLock::None));

	// THE NEXT CIRCLE IS SIX SECONDS AFTER THE FIRST, not after the rift.
	VoidSteps(Rifter, VoidStepsIn(5.0f) - 1);
	TestFalse(TEXT("no second circle before twelve seconds"), Rifter->VoidModifierState.RiftMarker.IsValid());
	VoidSteps(Rifter, 1);
	TestTrue(TEXT("and one at twelve"), Rifter->VoidModifierState.RiftMarker.IsValid());
	return true;
}

CATACLYSM_VOID_MODIFIER_TEST(FCataclysmVoidModifierNullificationFieldTest,
	"Cataclysm.VoidModifiers.NullificationFieldStandsFourSecondsInEightAndLeavesOnlyTheBasicAttackInside")
{
	using namespace CataclysmVoidModifiersTest;
	CATACLYSM_VOID_MODIFIER_WORLD();

	const FVoidModifiersPlayer Player(World);
	ACataclysmEnemyCharacter* Creature = VoidCreatureAt(World, FVector(300.0f, 0.0f, 0.0f), nullptr);
	if (!TestTrue(TEXT("set-up: a player"), Player.IsUsable()) || !TestNotNull(TEXT("set-up: a creature"), Creature))
	{
		return false;
	}
	const UCataclysmStrikeSkill* Basic = VoidGrantStrike(Player, ECataclysmAbilitySlot::BasicAttack);
	const UCataclysmStrikeSkill* Heavy = VoidGrantStrike(Player, ECataclysmAbilitySlot::Heavy);
	if (!TestTrue(TEXT("set-up: both skills can be used"), VoidMayUse(Player, Basic) && VoidMayUse(Player, Heavy)))
	{
		return false;
	}

	// THE CONTROL: five seconds beside a creature without the row lock nothing.
	VoidSteps(Creature, VoidStepsIn(5.0f));
	VoidSteps(Player.Character, 1);
	TestTrue(TEXT("beside a plain creature the heavy skill works"), VoidMayUse(Player, Heavy));

	Creature->ModifierRows.Add(FName(Void::NullificationFieldRow));
	VoidSteps(Creature, VoidStepsIn(4.0f) - 1);
	VoidSteps(Player.Character, 1);
	TestTrue(TEXT("for its first four seconds there is no field"),
			 !Creature->VoidModifierState.bFieldStands && VoidMayUse(Player, Heavy));

	VoidSteps(Creature, 1);
	VoidSteps(Player.Character, 1);
	TestTrue(TEXT("then a field stands, with a ring"),
			 Creature->VoidModifierState.bFieldStands && Creature->VoidModifierState.FieldRing.IsValid());
	TestTrue(TEXT("and the creature's line names it"),
			 UCataclysmCombatOverlay::StatusLineFor(Creature).Contains(TEXT("Nullification Field")));
	TestFalse(TEXT("inside it the heavy skill is refused"), VoidMayUse(Player, Heavy));
	TestTrue(TEXT("and the basic attack is not"), VoidMayUse(Player, Basic));
	TestTrue(TEXT("the skill bar locks the heavy skill's box"), VoidBarLocks(Player, ECataclysmAbilitySlot::Heavy));
	TestFalse(TEXT("and not the basic attack's"), VoidBarLocks(Player, ECataclysmAbilitySlot::BasicAttack));
	TestTrue(TEXT("and the player's list says why"),
			 VoidPlayerWords(Player).Contains(TEXT("Nullification Field: basic attack only")));

	// FOUR METRES, NOT FIVE.
	Creature->SetActorLocation(Player.Character->GetActorLocation() + FVector(450.0f, 0.0f, 0.0f));
	VoidSteps(Player.Character, 1);
	TestTrue(TEXT("four and a half metres off the heavy skill works"), VoidMayUse(Player, Heavy));
	Creature->SetActorLocation(Player.Character->GetActorLocation() + FVector(300.0f, 0.0f, 0.0f));
	VoidSteps(Player.Character, 1);
	TestFalse(TEXT("and at three it is refused again"), VoidMayUse(Player, Heavy));

	VoidSteps(Creature, VoidStepsIn(4.0f) - 1);
	TestTrue(TEXT("the field stands for four seconds"), Creature->VoidModifierState.bFieldStands);
	VoidSteps(Creature, 1);
	VoidSteps(Player.Character, 1);
	TestTrue(TEXT("then it is gone, its ring too, and the heavy skill works"),
			 !Creature->VoidModifierState.bFieldStands && !Creature->VoidModifierState.FieldRing.IsValid()
				 && VoidMayUse(Player, Heavy));
	return true;
}

CATACLYSM_VOID_MODIFIER_TEST(FCataclysmVoidModifierCrawlingInsanityTest,
	"Cataclysm.VoidModifiers.CrawlingInsanityMaddensForThreeSecondsAndLocksAPlayerWithNoMinion")
{
	using namespace CataclysmVoidModifiersTest;
	CATACLYSM_VOID_MODIFIER_WORLD();

	const FVoidModifiersPlayer Player(World);
	ACataclysmEnemyCharacter* Plain = VoidCreatureAt(World, FVector(-300.0f, 0.0f, 0.0f), nullptr);
	ACataclysmEnemyCharacter* Crawler = VoidCreatureAt(World, FVector(300.0f, 0.0f, 0.0f), Void::CrawlingInsanityRow);
	if (!TestTrue(TEXT("set-up: a player"), Player.IsUsable()) || !TestNotNull(TEXT("set-up: a plain creature"), Plain)
		|| !TestNotNull(TEXT("set-up: a Crawling Insanity"), Crawler))
	{
		return false;
	}
	const UCataclysmStrikeSkill* Basic = VoidGrantStrike(Player, ECataclysmAbilitySlot::BasicAttack);
	const UCataclysmStrikeSkill* Heavy = VoidGrantStrike(Player, ECataclysmAbilitySlot::Heavy);

	TestTrue(TEXT("set-up: a plain hit takes health"), VoidBlowTook(Plain, Player.Character, 20.0f) > 0.0f);
	TestFalse(TEXT("and maddens nobody"), UCataclysmTeams::IsMaddened(Player.Character));

	TestTrue(TEXT("set-up: its hit takes health"), VoidBlowTook(Crawler, Player.Character, 20.0f) > 0.0f);
	if (!TestTrue(TEXT("its hit maddens the player"), UCataclysmTeams::IsMaddened(Player.Character)))
	{
		return false;
	}
	float Longest = 0.0f;
	for (const float Seconds : Player.System->GetActiveEffectsTimeRemaining(
			 FGameplayEffectQuery::MakeQuery_MatchAnyOwningTags(FGameplayTagContainer(UCataclysmTeams::MadnessTag()))))
	{
		Longest = FMath::Max(Longest, Seconds);
	}
	TestEqual(TEXT("for three seconds"), Longest, 3.0f, 0.05f);

	// WITH NO MINION, ONLY THE BASIC ATTACK.
	TestEqual(TEXT("with no minion the player is locked by madness"), VoidLockOn(Player),
			  static_cast<int32>(ECataclysmVoidLock::Madness));
	TestFalse(TEXT("so the heavy skill is refused"), VoidMayUse(Player, Heavy));
	TestTrue(TEXT("and the basic attack is not"), VoidMayUse(Player, Basic));
	TestTrue(TEXT("and the player's list says why"),
			 VoidPlayerWords(Player).Contains(TEXT("No minion to turn on you: basic attack only")));

	// WITH ONE, THE MINION IS WHAT MADNESS TURNS, and the skills work.
	const ACataclysmMinion* Minion = ACataclysmMinion::Spawn(
		Player.Character, FVector(0.0f, 300.0f, 0.0f), /*Lifetime=*/30.0f, /*bBurns=*/false);
	if (TestNotNull(TEXT("set-up: a minion"), Minion))
	{
		TestEqual(TEXT("with a minion nothing is locked"), VoidLockOn(Player),
				  static_cast<int32>(ECataclysmVoidLock::None));
		TestTrue(TEXT("and the heavy skill works"), VoidMayUse(Player, Heavy));
	}
	return true;
}

CATACLYSM_VOID_MODIFIER_TEST(FCataclysmVoidModifierEchoesTest,
	"Cataclysm.VoidModifiers.EchoesOfTheVoidDealsAQuarterBackAfterThreeSecondsAndCannotKill")
{
	using namespace CataclysmVoidModifiersTest;
	CATACLYSM_VOID_MODIFIER_WORLD();

	const FVoidModifiersPlayer Player(World);
	ACataclysmEnemyCharacter* Plain = VoidCreatureAt(World, FVector(-300.0f, 0.0f, 0.0f), nullptr);
	ACataclysmEnemyCharacter* Echoing = VoidCreatureAt(World, FVector(300.0f, 0.0f, 0.0f), Void::EchoesOfTheVoidRow);
	if (!TestTrue(TEXT("set-up: a player"), Player.IsUsable()) || !TestNotNull(TEXT("set-up: a plain creature"), Plain)
		|| !TestNotNull(TEXT("set-up: an Echoes of the Void"), Echoing))
	{
		return false;
	}

	TestTrue(TEXT("set-up: a hit on the plain one"), VoidBlowTook(Player.Character, Plain, 200.0f) > 0.0f);
	VoidSteps(Player.Character, VoidStepsIn(4.0f));
	TestEqual(TEXT("nothing comes back from a creature without the row"), Player.Health(), VoidModifiersMostHealth, 0.01f);

	const float Took = VoidBlowTook(Player.Character, Echoing, 200.0f);
	TestTrue(*FString::Printf(TEXT("set-up: a hit took %.2f"), Took), Took > 100.0f);
	TestTrue(TEXT("the player's list names the echo and its size"),
			 VoidPlayerWords(Player).Contains(
				 FString::Printf(TEXT("Echoes of the Void %d"), FMath::RoundToInt(Took * 0.25f))));
	VoidSteps(Player.Character, VoidStepsIn(3.0f) - 1);
	TestEqual(TEXT("nothing before three seconds"), Player.Health(), VoidModifiersMostHealth, 0.01f);
	VoidSteps(Player.Character, 1);
	TestEqual(TEXT("then a quarter of what was taken"), VoidModifiersMostHealth - Player.Health(), Took * 0.25f, 0.05f);
	VoidSteps(Player.Character, VoidStepsIn(4.0f));
	TestEqual(TEXT("once"), VoidModifiersMostHealth - Player.Health(), Took * 0.25f, 0.05f);

	// A TICK'S LOSS COMES BACK TOO, and the defences reduce an echo as they do any blow.
	Player.Expose();
	Player.System->SetNumericAttributeBase(UCataclysmResistanceAttributeSet::GetVoidResistanceAttribute(), 50.0f);
	Void::OnHealthLost(Echoing, Player.Character, 100.0f, /*bAHit=*/false);
	VoidSteps(Player.Character, VoidStepsIn(3.0f));
	const float Reduced = VoidModifiersMostHealth - Player.Health();
	TestTrue(*FString::Printf(TEXT("a tick of 100 comes back, less than 25 at 50 Void resistance: %.2f"), Reduced),
			 Reduced > 1.0f && Reduced < 24.0f);

	// IT CANNOT KILL. THE CONTROL is the creature's own hit of the same size, which does.
	Player.Expose();
	Player.System->SetNumericAttributeBase(Vital::GetHealthAttribute(), 5.0f);
	Void::OnHealthLost(Echoing, Player.Character, 400.0f, /*bAHit=*/true);
	VoidSteps(Player.Character, VoidStepsIn(3.0f));
	TestFalse(TEXT("an echo of 100 does not kill a player with 5 health"), UCataclysmSkillEffects::IsDead(Player.Character));
	TestTrue(*FString::Printf(TEXT("and it did land: %.2f health is left"), Player.Health()), Player.Health() < 5.0f);
	VoidBlowTook(Echoing, Player.Character, 100.0f);
	TestTrue(TEXT("the creature's own hit of 100 does"), UCataclysmSkillEffects::IsDead(Player.Character));
	return true;
}

CATACLYSM_VOID_MODIFIER_TEST(FCataclysmVoidModifierAllConsumingTest,
	"Cataclysm.VoidModifiers.AllConsumingLaysVoidSplinterAtTwoPercentForFourSeconds")
{
	using namespace CataclysmVoidModifiersTest;
	CATACLYSM_VOID_MODIFIER_WORLD();

	const FVoidModifiersPlayer Player(World);
	ACataclysmEnemyCharacter* Plain = VoidCreatureAt(World, FVector(-300.0f, 0.0f, 0.0f), nullptr);
	ACataclysmEnemyCharacter* Consumer = VoidCreatureAt(World, FVector(300.0f, 0.0f, 0.0f), Void::AllConsumingRow);
	const FCataclysmAilmentKind* Splinter = UCataclysmAilments::KindNamed(TEXT("Void Splinter"));
	if (!TestTrue(TEXT("set-up: a player"), Player.IsUsable()) || !TestNotNull(TEXT("set-up: a plain creature"), Plain)
		|| !TestNotNull(TEXT("set-up: an All Consuming"), Consumer) || !TestNotNull(TEXT("set-up: the ailment"), Splinter))
	{
		return false;
	}
	const FGameplayTag Tag = FGameplayTag::RequestGameplayTag(FName(Splinter->TagName), /*ErrorIfNotFound=*/false);
	if (!TestTrue(TEXT("set-up: the ailment's tag"), Tag.IsValid()))
	{
		return false;
	}

	VoidBlowTook(Plain, Player.Character, 20.0f);
	TestFalse(TEXT("a plain hit lays none"), UCataclysmSkillEffects::HasTag(Player.Character, Tag));

	// TWO HITS, so "refreshed" and not added up.
	VoidBlowTook(Consumer, Player.Character, 20.0f);
	VoidBlowTook(Consumer, Player.Character, 20.0f);
	const FGameplayEffectQuery Query = FGameplayEffectQuery::MakeQuery_MatchAnyOwningTags(FGameplayTagContainer(Tag));
	float Share = -1.0f;
	for (const FActiveGameplayEffectHandle& Handle : Player.System->GetActiveEffects(Query))
	{
		if (const FActiveGameplayEffect* Active = Player.System->GetActiveGameplayEffect(Handle))
		{
			Share = FMath::Max(Share, Active->Spec.GetSetByCallerMagnitude(
				FName(UCataclysmSkillEffects::ShareOfCurrentHealthDataName), /*WarnIfNotFound=*/false, -1.0f));
		}
	}
	float Longest = 0.0f;
	for (const float Seconds : Player.System->GetActiveEffectsTimeRemaining(Query))
	{
		Longest = FMath::Max(Longest, Seconds);
	}
	TestEqual(TEXT("its hits lay one splinter"), Player.System->GetActiveEffects(Query).Num(), 1);
	TestEqual(TEXT("of 2% of current health a second"), Share, 0.02f, 0.0001f);
	TestEqual(TEXT("for four seconds"), Longest, 4.0f, 0.05f);
	return true;
}

CATACLYSM_VOID_MODIFIER_TEST(FCataclysmVoidModifierCorruptedTest,
	"Cataclysm.VoidModifiers.CorruptedLeavesPatchesThatHurtALittleAndLeaveOnlyTheBasicAttack")
{
	using namespace CataclysmVoidModifiersTest;
	CATACLYSM_VOID_MODIFIER_WORLD();

	const FVoidModifiersPlayer Player(World);
	ACataclysmEnemyCharacter* Plain = VoidCreatureAt(World, FVector(-200.0f, 0.0f, 0.0f), nullptr);
	ACataclysmEnemyCharacter* Far = VoidCreatureAt(World, FVector(0.0f, 2600.0f, 0.0f), Void::CorruptedRow);
	ACataclysmEnemyCharacter* Corrupter = VoidCreatureAt(World, FVector(200.0f, 0.0f, 0.0f), Void::CorruptedRow);
	if (!TestTrue(TEXT("set-up: a player"), Player.IsUsable()) || !TestNotNull(TEXT("set-up: a plain creature"), Plain)
		|| !TestNotNull(TEXT("set-up: one out of reach"), Far) || !TestNotNull(TEXT("set-up: a Corrupted"), Corrupter))
	{
		return false;
	}
	const UCataclysmStrikeSkill* Basic = VoidGrantStrike(Player, ECataclysmAbilitySlot::BasicAttack);
	const UCataclysmStrikeSkill* Heavy = VoidGrantStrike(Player, ECataclysmAbilitySlot::Heavy);

	VoidSteps(Plain, VoidStepsIn(6.0f));
	VoidSteps(Far, VoidStepsIn(6.0f));
	VoidSteps(Corrupter, VoidStepsIn(5.0f) - 1);
	TestEqual(TEXT("no patch without the row, without a player near, or before five seconds"),
			  VoidGroundIn(World, ECataclysmVoidGround::Corrupted).Num(), 0);
	VoidSteps(Player.Character, 1);
	TestTrue(TEXT("set-up: both skills can be used"), VoidMayUse(Player, Basic) && VoidMayUse(Player, Heavy));

	VoidSteps(Corrupter, 1);
	const TArray<ACataclysmGroundZone*> Patches = VoidGroundIn(World, ECataclysmVoidGround::Corrupted);
	if (!TestEqual(TEXT("one patch at five seconds"), Patches.Num(), 1))
	{
		return false;
	}
	const FVector Middle = Corrupter->GetActorLocation();
	TestTrue(TEXT("IT IS SLIME ON THE FLOOR"), Patches[0]->GetHurtingFloor() && Patches[0]->GetHurtingFloor()->GetKind() == ECataclysmFloorKind::Slime);
	TestTrue(TEXT("at its feet, three metres each way"),
			 Patches[0]->Covers(Middle + FVector(0.0f, 290.0f, 0.0f)) && !Patches[0]->Covers(Middle + FVector(0.0f, 310.0f, 0.0f)));

	const float Before = Player.Health();
	Patches[0]->Sweep();
	TestEqual(TEXT("a second in it takes a tenth of one of its hits"), Before - Player.Health(), VoidModifiersHit * 0.1f,
			  0.02f);
	VoidSteps(Player.Character, 1);
	TestFalse(TEXT("in it the heavy skill is refused"), VoidMayUse(Player, Heavy));
	TestTrue(TEXT("and the basic attack is not"), VoidMayUse(Player, Basic));
	TestTrue(TEXT("and the player's list says why"),
			 VoidPlayerWords(Player).Contains(TEXT("Corrupted ground: basic attack only")));
	Player.Character->SetActorLocation(Middle + FVector(-600.0f, 0.0f, 0.0f));
	VoidSteps(Player.Character, 1);
	TestTrue(TEXT("out of it the heavy skill works"), VoidMayUse(Player, Heavy));

	VoidSteps(Corrupter, VoidStepsIn(5.0f));
	TestEqual(TEXT("and there are two at ten seconds"), VoidGroundIn(World, ECataclysmVoidGround::Corrupted).Num(), 2);
	return true;
}

CATACLYSM_VOID_MODIFIER_TEST(FCataclysmVoidModifierEventHorizonTest,
	"Cataclysm.VoidModifiers.EventHorizonDestroysWhatLiesWithinSixMetresAndNothingThePlayerNeedsToGoOn")
{
	using namespace CataclysmVoidModifiersTest;
	CATACLYSM_VOID_MODIFIER_WORLD();

	const FVoidModifiersPlayer Player(World);
	ACataclysmDungeonGameMode* Mode = VoidFloor(*this, World, Player);
	if (!Mode)
	{
		return false;
	}

	// THE CONTROL: a plain creature's death opens nothing.
	ACataclysmEnemyCharacter* Plain = VoidEliteImp(World, Mode, FVector(-400.0f, 0.0f, 0.0f), 100.0f, nullptr);
	ACataclysmEnemyCharacter* Carrier =
		VoidEliteImp(World, Mode, FVector(400.0f, 0.0f, 0.0f), 100.0f, Void::EventHorizonRow);
	if (!TestNotNull(TEXT("set-up: a plain Elite"), Plain) || !TestNotNull(TEXT("set-up: an Event Horizon"), Carrier))
	{
		return false;
	}
	VoidBlowTook(Player.Character, Plain, 100000.0f);
	TestTrue(TEXT("set-up: the plain one is dead"), UCataclysmSkillEffects::IsDead(Plain));
	TestEqual(TEXT("and leaves no hole"), VoidHolesIn(World), 0);

	const FVector At = Carrier->GetActorLocation();
	const auto GoldAt = [World, &At](float Metres)
	{
		return UCataclysmDropSpawner::PutOnTheFloor(World, At + FVector(0.0f, Metres * 100.0f, 0.0f), FCataclysmItem(),
													NAME_None, 0, 100);
	};
	const TWeakObjectPtr<ACataclysmDroppedItem> Near = GoldAt(3.0f);
	const TWeakObjectPtr<ACataclysmDroppedItem> Bosses = GoldAt(-4.0f);
	const TWeakObjectPtr<ACataclysmDroppedItem> PickedUp = GoldAt(2.0f);
	const TWeakObjectPtr<ACataclysmDroppedItem> Outside = GoldAt(8.0f);
	ACataclysmDungeonStairs* Stairs = Mode->PlaceStairs();
	if (!TestTrue(TEXT("set-up: four piles"), Near.IsValid() && Bosses.IsValid() && PickedUp.IsValid() && Outside.IsValid())
		|| !TestNotNull(TEXT("set-up: the way out"), Stairs))
	{
		return false;
	}
	Bosses->bAPlacedBossesGuaranteedItem = true;
	Stairs->SetActorLocation(At + FVector(100.0f, 0.0f, 0.0f));
	const FVector StairsAt = Stairs->GetActorLocation();
	const double NearBefore = FVector::Dist2D(Near->GetActorLocation(), At);
	const FVector OutsideAt = Outside->GetActorLocation();

	VoidBlowTook(Player.Character, Carrier, 100000.0f);
	TestTrue(TEXT("set-up: the carrier is dead"), UCataclysmSkillEffects::IsDead(Carrier));
	ACataclysmEventHorizon* Hole = nullptr;
	for (TActorIterator<ACataclysmEventHorizon> It(World); It; ++It)
	{
		Hole = *It;
	}
	if (!TestEqual(TEXT("one hole opens"), VoidHolesIn(World), 1) || !TestNotNull(TEXT("and is found"), Hole))
	{
		return false;
	}

	TestTrue(TEXT("it stands at two and a half seconds"), Hole->Step(2.5f));
	TestTrue(TEXT("it took at least the three piles within six metres"), Hole->DropsTaken() >= 3);
	if (TestTrue(TEXT("nothing is destroyed yet"), Near.IsValid() && Bosses.IsValid() && PickedUp.IsValid()))
	{
		TestEqual(TEXT("and a pile has been drawn half of the way"), FVector::Dist2D(Near->GetActorLocation(), At),
				  NearBefore * 0.5, 2.0);
		// THE PLAYER TAKES ONE, which removes it from the floor.
		PickedUp->Destroy();
	}
	const int32 Taken = Hole->DropsTaken();
	TestFalse(TEXT("it closes at five seconds"), Hole->Step(2.5f));
	TestEqual(TEXT("destroying everything it took but the one picked up"), Hole->DropsDestroyed(), Taken - 1);
	TestFalse(TEXT("the pile within six metres is gone"), Near.IsValid());
	TestFalse(TEXT("and so is the piece a boss always drops"), Bosses.IsValid());
	TestTrue(TEXT("the pile eight metres off lies where it lay"),
			 Outside.IsValid() && Outside->GetActorLocation().Equals(OutsideAt, 0.1));
	TestTrue(TEXT("and the way out stands where it stood, a metre from the middle"),
			 IsValid(Stairs) && Stairs->GetActorLocation().Equals(StairsAt, 0.1));
	TestEqual(TEXT("and the hole is gone"), VoidHolesIn(World), 0);
	return true;
}

CATACLYSM_VOID_MODIFIER_TEST(FCataclysmVoidModifierNoHostileActionTest,
	"Cataclysm.VoidModifiers.ACreatureThatTakesNoHostileActionDoesNoneOfTheEight")
{
	using namespace CataclysmVoidModifiersTest;

	// THE SAME CREATURE AND THE SAME EVENTS TWICE: first one that fights, which is the control, then a medic.
	for (const bool bMedic : {false, true})
	{
		CATACLYSM_VOID_MODIFIER_WORLD();
		const FVoidModifiersPlayer Player(World);
		ACataclysmEnemyCharacter* Creature = VoidCreatureAt(World, FVector(300.0f, 0.0f, 0.0f), nullptr);
		if (!TestTrue(TEXT("set-up: a player"), Player.IsUsable()) || !TestNotNull(TEXT("set-up: a creature"), Creature))
		{
			return false;
		}
		VoidCarryAll(Creature);
		Creature->bHealsAlliesForTheFloorRule = bMedic;
		const TCHAR* const Who = bMedic ? TEXT("a medic") : TEXT("one that fights");
		const FCataclysmAilmentKind* Splinter = UCataclysmAilments::KindNamed(TEXT("Void Splinter"));
		const FGameplayTag SplinterTag = Splinter
			? FGameplayTag::RequestGameplayTag(FName(Splinter->TagName), /*ErrorIfNotFound=*/false) : FGameplayTag();
		if (!TestTrue(TEXT("set-up: the ailment's tag"), SplinterTag.IsValid()))
		{
			return false;
		}

		VoidBlowTook(Creature, Player.Character, 20.0f);
		VoidBlowTook(Player.Character, Creature, 300.0f);
		TestEqual(*FString::Printf(TEXT("%s: a split is asked for"), Who), Creature->VoidModifierState.bSplitWaits, !bMedic);
		TestEqual(*FString::Printf(TEXT("%s: an echo waits"), Who),
				  !Player.Character->VoidEffectsOnIt.Echoes.IsEmpty(), !bMedic);
		TestEqual(*FString::Printf(TEXT("%s: its hit maddens"), Who), UCataclysmTeams::IsMaddened(Player.Character), !bMedic);
		TestEqual(*FString::Printf(TEXT("%s: its hit lays void splinter"), Who),
				  UCataclysmSkillEffects::HasTag(Player.Character, SplinterTag), !bMedic);

		VoidSteps(Creature, VoidStepsIn(7.0f));
		TestEqual(*FString::Printf(TEXT("%s: a field stands at seven seconds"), Who),
				  Creature->VoidModifierState.bFieldStands, !bMedic);
		TestEqual(*FString::Printf(TEXT("%s: rifts opened"), Who),
				  VoidGroundIn(World, ECataclysmVoidGround::Rift).Num(), bMedic ? 0 : 1);
		TestEqual(*FString::Printf(TEXT("%s: patches left"), Who),
				  VoidGroundIn(World, ECataclysmVoidGround::Corrupted).Num(), bMedic ? 0 : 1);

		VoidBlowTook(Player.Character, Creature, 100000.0f);
		TestTrue(*FString::Printf(TEXT("%s: set-up: it is dead"), Who), UCataclysmSkillEffects::IsDead(Creature));
		TestEqual(*FString::Printf(TEXT("%s: holes opened"), Who), VoidHolesIn(World), bMedic ? 0 : 1);
	}
	return true;
}

CATACLYSM_VOID_MODIFIER_TEST(FCataclysmVoidModifierEndsWithItsCreatureTest,
	"Cataclysm.VoidModifiers.TheGroundACreatureLeftStaysWhenItDiesOrIsTakenAndTheRestEnds")
{
	using namespace CataclysmVoidModifiersTest;

	for (const bool bTaken : {false, true})
	{
		CATACLYSM_VOID_MODIFIER_WORLD();
		const FVoidModifiersPlayer Player(World);
		ACataclysmEnemyCharacter* Creature = VoidCreatureAt(World, FVector(300.0f, 0.0f, 0.0f), nullptr);
		if (!TestTrue(TEXT("set-up: a player"), Player.IsUsable()) || !TestNotNull(TEXT("set-up: a creature"), Creature))
		{
			return false;
		}
		VoidCarryAll(Creature);
		const TCHAR* const How = bTaken ? TEXT("taken") : TEXT("dead");

		// SEVEN SECONDS: the field has stood for three, the rift has just opened and the patch is two seconds old.
		VoidSteps(Creature, VoidStepsIn(7.0f));
		const float Took = VoidBlowTook(Player.Character, Creature, 300.0f);
		const TWeakObjectPtr<ACataclysmTelegraphMarker> Ring = Creature->VoidModifierState.FieldRing;
		if (!TestTrue(*FString::Printf(TEXT("%s: set-up: field, rift, patch and echo are all there"), How),
					  Ring.IsValid() && VoidGroundIn(World, ECataclysmVoidGround::Rift).Num() == 1
						  && VoidGroundIn(World, ECataclysmVoidGround::Corrupted).Num() == 1 && Took > 0.0f
						  && Player.Character->VoidEffectsOnIt.Echoes.Num() == 1))
		{
			return false;
		}
		const float Health = Player.Health();

		if (bTaken)
		{
			if (!TestTrue(TEXT("set-up: the player takes it"), UCataclysmCommand::Subjugate(Player.Character, Creature)))
			{
				return false;
			}
		}
		else
		{
			VoidBlowTook(Player.Character, Creature, 100000.0f);
			TestTrue(TEXT("set-up: it is dead"), UCataclysmSkillEffects::IsDead(Creature));
		}
		TestFalse(*FString::Printf(TEXT("%s: the field's ring is gone"), How), Ring.IsValid());
		TestFalse(*FString::Printf(TEXT("%s: and the field"), How), Creature->VoidModifierState.bFieldStands);
		VoidSteps(Player.Character, VoidStepsIn(4.0f));
		TestEqual(*FString::Printf(TEXT("%s: and the echo never lands"), How), Player.Health(), Health, 0.01f);

		if (bTaken)
		{
			// AND A THRALL PUTS NOTHING DOWN AGAIN.
			VoidSteps(Creature, VoidStepsIn(8.0f));
			TestFalse(TEXT("a thrall raises no field"), Creature->VoidModifierState.bFieldStands);
		}
		else
		{
			// AND ITS BODY GOES, as the game removes one. A zone whose owner is gone deals nothing.
			Creature->Destroy();
		}

		// THE GROUND STAYS AND DOES WHAT IT DID, with the figures the rift's and the patch's own tests measure.
		const TArray<ACataclysmGroundZone*> Rifts = VoidGroundIn(World, ECataclysmVoidGround::Rift);
		const TArray<ACataclysmGroundZone*> Patches = VoidGroundIn(World, ECataclysmVoidGround::Corrupted);
		if (!TestEqual(*FString::Printf(TEXT("%s: the rift stays, and no other opens"), How), Rifts.Num(), 1)
			|| !TestEqual(*FString::Printf(TEXT("%s: the patch stays, and no other is left"), How), Patches.Num(), 1))
		{
			return false;
		}
		Player.Expose();
		Rifts[0]->Sweep();
		TestEqual(*FString::Printf(TEXT("%s: a second in the rift still takes half of a hit"), How),
				  VoidModifiersMostHealth - Player.Health(), VoidModifiersHit * 0.5f, 0.05f);
		Player.Expose();
		Player.Character->SetActorLocation(FVector(300.0f, 0.0f, 0.0f));
		Patches[0]->Sweep();
		TestEqual(*FString::Printf(TEXT("%s: a second in the patch still takes a tenth of a hit"), How),
				  VoidModifiersMostHealth - Player.Health(), VoidModifiersHit * 0.1f, 0.02f);
		VoidSteps(Player.Character, 1);
		TestEqual(*FString::Printf(TEXT("%s: and it still leaves only the basic attack"), How), VoidLockOn(Player),
				  static_cast<int32>(ECataclysmVoidLock::CorruptedGround));
	}
	return true;
}

CATACLYSM_VOID_MODIFIER_TEST(FCataclysmVoidModifierNoSecondBossTest,
	"Cataclysm.VoidModifiers.AGatekeeperNeverDrawsVoidTwinSoNoBossStandsTwice")
{
	using namespace CataclysmVoidModifiersTest;
	CATACLYSM_VOID_MODIFIER_WORLD();

	// AT ONE RUNG AND ON THE SAME SEEDS, a Gatekeeper, the Abyssal Warden and the Champion as bosses, and a plain creature of the Void's draw their modifiers. THE CONTROL
	// is the plain one, which draws Void Twin on some of them. Prints "VOID TWIN DRAWN".
	constexpr int32 Seeds = 60;
	constexpr int32 LegendaryRung = 2;
	int32 ByABoss = 0;
	int32 ByAPlainOne = 0;
	int32 BossesThatDrewTheirCount = 0;
	const int32 Count = UCataclysmEnemyModifiers::CountForRarityStep(LegendaryRung);
	for (int32 Seed = 1; Seed <= Seeds; ++Seed)
	{
		for (UClass* Class : {ACataclysmGatekeeperCharacter::StaticClass(), ACataclysmAbyssalWardenBossCharacter::StaticClass(),
							  ACataclysmChampionCharacter::StaticClass(), ACataclysmEnemyCharacter::StaticClass()})
		{
			const bool bBoss = Class != ACataclysmEnemyCharacter::StaticClass();
			FActorSpawnParameters Spawn;
			Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			ACataclysmEnemyCharacter* Creature = World->SpawnActor<ACataclysmEnemyCharacter>(
				Class, FVector::ZeroVector, FRotator::ZeroRotator, Spawn);
			if (!TestNotNull(TEXT("set-up: a creature"), Creature))
			{
				return false;
			}
			Creature->DamageType = Void::VoidType;
			Creature->SetModifierSeedForTests(Seed);
			Creature->SetRarityStep(LegendaryRung);
			Creature->DrawModifiersForRarity();
			const bool bDrew = Creature->ModifierRows.Contains(FName(Void::VoidTwinRow));
			(bBoss ? ByABoss : ByAPlainOne) += bDrew ? 1 : 0;
			BossesThatDrewTheirCount += bBoss && Creature->ModifierRows.Num() == Count ? 1 : 0;
			Creature->Destroy();
		}
	}
	AddInfo(FString::Printf(TEXT("VOID TWIN DRAWN: %d of %d bosses, %d of %d plain creatures"), ByABoss, 3 * Seeds,
							ByAPlainOne, Seeds));
	TestEqual(TEXT("no Gatekeeper, no Warden as boss and no Champion draws Void Twin"), ByABoss, 0);
	TestEqual(TEXT("and each still draws its rung's count"), BossesThatDrewTheirCount, 3 * Seeds);
	TestTrue(TEXT("CONTROL: a plain creature on the same seeds does"), ByAPlainOne > 0);
	return true;
}

CATACLYSM_VOID_MODIFIER_TEST(FCataclysmVoidModifierFloorChangeTest,
	"Cataclysm.VoidModifiers.AFloorChangeTakesTheEventHorizonAway")
{
	using namespace CataclysmVoidModifiersTest;
	CATACLYSM_VOID_MODIFIER_WORLD();

	ACataclysmEventHorizon* Hole = ACataclysmEventHorizon::Open(World, FVector::ZeroVector);
	if (!TestNotNull(TEXT("set-up: a hole"), Hole))
	{
		return false;
	}
	TestTrue(TEXT("set-up: it stands after a second"), Hole->Step(1.0f));
	UCataclysmFloorContents::ClearTheFloor(*World, /*bCarryFollowers=*/true);
	TestEqual(TEXT("no hole stands on the next floor"), VoidHolesIn(World), 0);
	return true;
}

#endif // WITH_AUTOMATION_TESTS
