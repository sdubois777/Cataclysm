// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmClassResourceAttributeSet.h"
#include "AbilitySystem/CataclysmCombatAttributeSet.h"
#include "AbilitySystem/CataclysmCommand.h"
#include "AbilitySystem/CataclysmDamageCalculation.h"
#include "AbilitySystem/CataclysmGroundZone.h"
#include "AbilitySystem/CataclysmMinion.h"
#include "AbilitySystem/CataclysmProjectile.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmSkillShape.h"
#include "AbilitySystem/CataclysmSkillSlots.h"
#include "AbilitySystem/CataclysmSkillTemplate.h"
#include "AbilitySystem/CataclysmSkillTemplates.h"
#include "AbilitySystem/CataclysmStatPipeline.h"
#include "AbilitySystem/CataclysmTargeting.h"
#include "AbilitySystem/CataclysmTeams.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "AbilitySystem/CataclysmWarFervour.h"
#include "AbilitySystem/CataclysmWeaponSkills.h"
#include "AbilitySystemComponent.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "Components/BoxComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "Items/CataclysmWeaponSlotsComponent.h"
#include "Player/CataclysmPlayerState.h"
#include "Save/CataclysmSaveApply.h"
#include "Save/CataclysmSaveGather.h"
#include "Save/CataclysmSaveRecords.h"
#include "Tests/CataclysmTestWorld.h"
#include "TimerManager.h"

/**
 * THE CHANGES TO THE SABOTEUR'S PASSIVE TREE THE OWNER APPROVED ON 2026-12-21 ("saboteur changes look good to me."),
 * numbered as the page they approved numbers them. `docs/DECISIONS.md` holds the page's sentences, the owner's answers and
 * every figure chosen here as a judgement.
 *
 * EVERY ROW IS WRITTEN BY HAND, as the tree or the item would hand it over, so a test reads the rule and not the table;
 * what the generated table hands over has its own tests. THE TRAPS ARE THE WAR WEAPONS' OWN, read from the generated
 * weapon-skills table (Gut Wire, Proximity Mine), and placed directly. NOTHING WAITS ON A TICK: the world's clock is moved
 * by hand, and a trap's quarter-second step is called as the regeneration timer calls it. Helper types and functions are
 * named after the subject, so no unity build meets two of one name.
 */
namespace CataclysmSaboteurTreeEditTest
{
	/** Centimetres in a metre. */
	constexpr float TreeEditMetre = 100.0f;

	/** The seconds between two steps of a trap or a gadget, as `ACataclysmMinion::GadgetStep` is called in play. */
	constexpr float TreeEditStepSeconds = 0.25f;

	/** The health every creature here starts with: far more than any test takes from it. */
	constexpr float TreeEditCreatureHealth = 1000000.0f;

	/** The rows of the War dagger's two trap skills in the generated weapon-skills table. */
	const TCHAR* const TreeEditGutWire = TEXT("War_Dagger_Heavy");
	const TCHAR* const TreeEditProximityMine = TEXT("War_Dagger_Special");

	/** And of the crossbow's two skills that leave a trap: Grapple, a Movement skill, and Artillery Barrage, an Ultimate. */
	const TCHAR* const TreeEditGrapple = TEXT("War_Crossbow_Movement");
	const TCHAR* const TreeEditArtilleryBarrage = TEXT("War_Crossbow_Ultimate");

	/** Iron Fortress's set and its reserves, 55 in all, as its row states them. */
	const TCHAR* const TreeEditFortress =
		TEXT("Duration=600; Minions=Ballista:2, SpikeTrap:3; FervourReserve=20; TrapFervourReserve=5");

	/** A world for one test, destroyed when the test ends. */
	struct FTreeEditWorld
	{
		FTreeEditWorld() : World(CataclysmTestWorld::MakeWorldThatHasBegunPlay()) {}
		~FTreeEditWorld()
		{
			if (World)
			{
				World->DestroyWorld(false);
			}
		}
		UWorld* World = nullptr;
	};

	/** One row of the player's, as `UCataclysmEquipmentComponent` would build it from the data. */
	struct FTreeEditRow
	{
		const TCHAR* Stat = nullptr;
		float Value = 0.0f;
		ECataclysmStatBucket Bucket = ECataclysmStatBucket::Flat;
		/** The row's one required tag, or null for none. */
		const TCHAR* RequiredTag = nullptr;
		ECataclysmStatCondition Condition = ECataclysmStatCondition::Always;
		float ConditionValue = 0.0f;
		/** What the value is paid for each of, `ScaleStep` of them at a time, or `Fixed` for once. */
		ECataclysmStatScale Scale = ECataclysmStatScale::Fixed;
		float ScaleStep = 0.0f;
	};

	/** A possessed player character with 100 attack damage, 10,000 health and a pool of 200 Fervour, holding no rows. */
	struct FTreeEditPlayer
	{
		FTreeEditPlayer(UWorld* World, const FVector& Where)
		{
			State = World->SpawnActor<ACataclysmPlayerState>();
			APlayerController* Controller = World->SpawnActor<APlayerController>();
			Character = World->SpawnActor<ACataclysmPlayerCharacter>(Where, FRotator::ZeroRotator);
			if (!State || !Controller || !Character)
			{
				return;
			}
			Controller->SetPlayerState(State);
			Controller->Possess(Character);
			System = State->GetCataclysmAbilitySystemComponent();
			Slots = Character->FindComponentByClass<UCataclysmWeaponSlotsComponent>();
			if (!System)
			{
				return;
			}
			Holds({});
			Set(UCataclysmCombatAttributeSet::GetAttackDamageAttribute(), 100.0f);
			Set(UCataclysmVitalAttributeSet::GetMaxHealthAttribute(), 10000.0f);
			Set(UCataclysmVitalAttributeSet::GetHealthAttribute(), 10000.0f);
			Set(UCataclysmVitalAttributeSet::GetMaxManaAttribute(), 1000.0f);
			Set(UCataclysmVitalAttributeSet::GetManaAttribute(), 1000.0f);
			Pool(200.0f, 0.0f);
		}

		bool IsUsable() const { return State && Character && System && Slots; }

		void Set(const FGameplayAttribute& Attribute, float Value) const
		{
			System->SetNumericAttributeBase(Attribute, Value);
		}

		/** A pool of `Maximum` Fervour, holding `Current`. */
		void Pool(float Maximum, float Current) const
		{
			Set(UCataclysmClassResourceAttributeSet::GetMaxClassResourceAttribute(), Maximum);
			Set(UCataclysmClassResourceAttributeSet::GetClassResourceAttribute(), Current);
		}

		/** What every trap and gadget of this player reserves now, extra reserves counted. */
		float Reserved() const { return UCataclysmCommand::ReservedFervourOf(Character); }

		/** The Fervour in the pool now. */
		float Fervour() const
		{
			return System->GetNumericAttribute(UCataclysmClassResourceAttributeSet::GetClassResourceAttribute());
		}

		/** REPLACES THE WHOLE STAT LINE with these rows. */
		void Holds(const TArray<FTreeEditRow>& Rows) const
		{
			TMap<FName, FCataclysmStatInputs> Stats;
			for (const FTreeEditRow& Each : Rows)
			{
				FCataclysmStatModifier Row;
				Row.Bucket = Each.Bucket;
				Row.Source = ECataclysmModifierSource::PassiveKeystone;
				Row.Value = Each.Value;
				Row.Condition = Each.Condition;
				Row.ConditionValue = Each.ConditionValue;
				Row.Scale = Each.Scale;
				Row.ScaleStep = Each.ScaleStep;
				if (Each.RequiredTag)
				{
					Row.RequiredTags.AddTag(
						FGameplayTag::RequestGameplayTag(FName(Each.RequiredTag), /*ErrorIfNotFound=*/false));
				}
				FCataclysmStatInputs& Line = Stats.FindOrAdd(FName(Each.Stat));
				// HOW WIDE A SKILL REACHES AND HOW LONG DAMAGE OVER TIME LASTS ARE PERCENTAGES OF THE SKILL'S OWN, so their line
				// starts at 100 as a real character's does. On nought no increase counts: nothing is reached, nothing lasts.
				const FString Stat(Each.Stat);
				Line.Base = Stat == TEXT("area_of_effect") || Stat == TEXT("dot_duration") ? 100.0f : 0.0f;
				Line.Modifiers.Add(Row);
			}
			System->SetStatInputs(MoveTemp(Stats));
		}

		/** REPLACES THE WHOLE LIST OF ROW ACTIONS with these. */
		void Acts(TArray<FCataclysmPoolAction> Actions) const { System->SetPoolActions(MoveTemp(Actions)); }

		ACataclysmPlayerState* State = nullptr;
		ACataclysmPlayerCharacter* Character = nullptr;
		UCataclysmAbilitySystemComponent* System = nullptr;
		UCataclysmWeaponSlotsComponent* Slots = nullptr;
	};

	/** Reinforced Housing's first row, the reserve of a trap it keeps, with a point's worth taken off by `Less`. */
	TArray<FTreeEditRow> TreeEditReinforcedHousing(float Less = 0.0f)
	{
		TArray<FTreeEditRow> Rows;
		Rows.Add({ACataclysmMinion::TrapReuseFervourCostStat, 15.0f});
		if (Less > 0.0f)
		{
			Rows.Add({ACataclysmMinion::TrapReuseFervourCostLessStat, Less});
		}
		return Rows;
	}

	/**
	 * A row that arms (`bArms`) or sets off the player's other traps within `Metres` when one of them goes off, every one or
	 * the nearest alone: the shockwave enchantment's and Chain Reaction's.
	 */
	FCataclysmPoolAction TreeEditTrapsNearby(bool bArms, float Metres, bool bNearestOnly)
	{
		FCataclysmPoolAction Row;
		Row.Event = FName(TEXT("trap_triggered"));
		Row.Pool = FName(bArms ? UCataclysmAbilitySystemComponent::ArmTrapsNearbyAction
							   : UCataclysmAbilitySystemComponent::TriggerTrapsNearbyAction);
		Row.TriggerKey = FName(*FString::Printf(TEXT("SaboteurTreeEditTest:%s"), *Row.Pool.ToString()));
		Row.Percent = Metres;
		Row.bArmTrapsNearby = bArms;
		Row.bSetOffTrapsNearby = !bArms;
		Row.bNearestTrapOnly = bNearestOnly;
		return Row;
	}

	/**
	 * The trap row of the skill `RowName` of the generated table: its own where it places a trap, and otherwise the blast of
	 * the trap it leaves. False with the reason reported.
	 */
	bool TreeEditTrapRow(FAutomationTestBase& Test, const TCHAR* RowName, FCataclysmWeaponSkill& Row)
	{
		if (UCataclysmWeaponSkills::SkillOfRow(UCataclysmWeaponSkills::LoadGeneratedTable(), FName(RowName), Row))
		{
			if (!Row.Params.bPlacesTrap && Row.Params.LeavesATrap())
			{
				Row = UCataclysmSkillTemplate::LeftTrapRowFrom(Row);
			}
			if (Row.Params.bPlacesTrap)
			{
				return true;
			}
		}
		Test.AddError(FString::Printf(TEXT("set-up: %s is no trap skill of DT_WeaponSkills. It may be older than "
										   "game/Data/WeaponSkills.csv: run tools/generate_datatable_assets.py"),
									  RowName));
		return false;
	}

	/** The trap of the trap skill `RowName` of the generated table, placed at `Where`, or null with the reason reported. */
	ACataclysmMinion* TreeEditTrap(FAutomationTestBase& Test, const FTreeEditPlayer& Player, const TCHAR* RowName,
								   const FVector& Where)
	{
		FCataclysmWeaponSkill Row;
		if (!TreeEditTrapRow(Test, RowName, Row))
		{
			return nullptr;
		}
		ACataclysmMinion* Made = ACataclysmMinion::PlaceRowTrap(Player.Character, Row, Where);
		if (!Made)
		{
			Test.AddError(FString::Printf(TEXT("set-up: no trap of %s was placed"), RowName));
		}
		return Made;
	}

	/** A creature of the monsters' side with no armour, evasion or block and an attack that deals nothing. */
	ACataclysmEnemyCharacter* TreeEditCreature(UWorld* World, const FVector& Where, bool bExactlyThere = false)
	{
		// EXACTLY THERE, or where the engine moves it to when its body would stand in another's.
		FActorSpawnParameters Spawn;
		if (bExactlyThere)
		{
			Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		}
		ACataclysmEnemyCharacter* Made =
			World->SpawnActor<ACataclysmEnemyCharacter>(Where, FRotator::ZeroRotator, Spawn);
		UAbilitySystemComponent* Its = Made ? Made->GetAbilitySystemComponent() : nullptr;
		if (!Its)
		{
			return nullptr;
		}
		Made->SetGenericTeamId(UCataclysmTeams::IdFor(ECataclysmTeam::Monsters));
		Made->SetAttackDamage(0.0f);
		Its->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetArmorAttribute(), 0.0f);
		Its->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetEvasionAttribute(), 0.0f);
		Its->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetBlockChanceAttribute(), 0.0f);
		Its->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetMaxHealthAttribute(), TreeEditCreatureHealth);
		Its->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetHealthAttribute(), TreeEditCreatureHealth);
		return Made;
	}

	/** Health `Creature` has lost since it was made. */
	float TreeEditTakenFrom(const ACataclysmEnemyCharacter* Creature)
	{
		const UAbilitySystemComponent* Its = Creature ? Creature->GetAbilitySystemComponent() : nullptr;
		return Its ? TreeEditCreatureHealth - Its->GetNumericAttribute(UCataclysmVitalAttributeSet::GetHealthAttribute())
				   : -1.0f;
	}

	/** Move the world's clock forward by hand. No timer fires and nobody thinks. */
	void TreeEditPass(UWorld* World, float Seconds) { World->TimeSeconds += Seconds; }

	/** Run a trap's or a gadget's quarter-second step, as the regeneration timer calls it. */
	void TreeEditStep(ACataclysmMinion* Device)
	{
		if (IsValid(Device))
		{
			ACataclysmMinion::GadgetStep(Device);
		}
	}

	/** A Bolt Turret of `Player`'s at `Where`, standing until something destroys it, or null. */
	ACataclysmMinion* TreeEditTurret(const FTreeEditPlayer& Player, const FVector& Where)
	{
		ACataclysmMinion* const Made =
			ACataclysmMinion::Spawn(Player.Character, Where, /*Lifetime=*/600.0f, /*bBurns=*/false, TEXT("BoltTurret"));
		if (Made)
		{
			// IT ACTS FROM THE FIRST MOMENT: how it rises or unfolds is no matter of these tests.
			Made->StandsReady();
		}
		return Made;
	}

	/** What `Turret`'s own blow takes from `Measure` now. */
	float TreeEditBlowOf(ACataclysmMinion* Turret, ACataclysmEnemyCharacter* Measure)
	{
		const float Before = TreeEditTakenFrom(Measure);
		Turret->AttackTarget(Measure);
		return TreeEditTakenFrom(Measure) - Before;
	}

	/** A skill placing machines, of these shape parameters, in the Special slot and free of its cooldown, or null. */
	UCataclysmDeployableSkill* TreeEditDeployable(const FTreeEditPlayer& Player, const TCHAR* ShapeParams)
	{
		const FGameplayTag Key = CataclysmAbilitySlots::Tag(ECataclysmAbilitySlot::Special);
		TArray<FGameplayAbilitySpecHandle> Held;
		for (const FGameplayAbilitySpec& Each : Player.System->GetActivatableAbilities())
		{
			if (Each.GetDynamicSpecSourceTags().HasTagExact(Key))
			{
				Held.Add(Each.Handle);
			}
		}
		for (const FGameplayAbilitySpecHandle& Each : Held)
		{
			Player.System->ClearAbility(Each);
		}
		const FGameplayAbilitySpecHandle Handle = Player.System->GiveAbilityInSlot(
			UCataclysmDeployableSkill::StaticClass(), ECataclysmAbilitySlot::Special, /*Level=*/1, Player.Character);
		FGameplayAbilitySpec* Spec = Handle.IsValid() ? Player.System->FindAbilitySpecFromHandle(Handle) : nullptr;
		UCataclysmDeployableSkill* Skill = Spec ? Cast<UCataclysmDeployableSkill>(Spec->GetPrimaryInstance()) : nullptr;
		if (Skill)
		{
			Skill->SkillName = TEXT("Bolt Turret");
			Skill->Params = UCataclysmSkillShapes::ParseParams(ShapeParams);
			Skill->SkillTags = UCataclysmSkillShapes::TagsFromCell(TEXT("Type.Deployable, Type.Minion"));
			Skill->CooldownOverride = 0.0f;
		}
		return Skill;
	}

	/**
	 * A skill of class `T` in `Slot`, stamped as a weapon's is with these shape parameters and tags, free of Fervour and
	 * with no cooldown, or null. Whatever the slot already holds stays: a test pressing its key clears the abilities first.
	 */
	template <typename T>
	T* TreeEditSkill(const FTreeEditPlayer& Player, ECataclysmAbilitySlot Slot, const TCHAR* ShapeParams, const TCHAR* Tags)
	{
		const FGameplayAbilitySpecHandle Handle =
			Player.System->GiveAbilityInSlot(T::StaticClass(), Slot, /*Level=*/100, Player.Character);
		FGameplayAbilitySpec* Spec = Handle.IsValid() ? Player.System->FindAbilitySpecFromHandle(Handle) : nullptr;
		T* Skill = Spec ? Cast<T>(Spec->GetPrimaryInstance()) : nullptr;
		if (Skill)
		{
			Skill->SkillName = FString::Printf(TEXT("the skill of %s"), *CataclysmAbilitySlots::Tag(Slot).ToString());
			Skill->Params = UCataclysmSkillShapes::ParseParams(ShapeParams);
			Skill->SkillTags = UCataclysmSkillShapes::TagsFromCell(Tags);
			Skill->CooldownOverride = 0.0f;
			Skill->FervourCostOverride = 0.0f;
		}
		return Skill;
	}

	/** The key of `Slot` goes down and comes up, a frame each, as the player's controller passes a tap on. */
	void TreeEditTap(const FTreeEditPlayer& Player, ECataclysmAbilitySlot Slot)
	{
		Player.System->AbilityInputTagPressed(CataclysmAbilitySlots::Tag(Slot));
		Player.System->ProcessAbilityInput();
		Player.System->AbilityInputTagReleased(CataclysmAbilitySlots::Tag(Slot));
		Player.System->ProcessAbilityInput();
	}

	/** A wall of the world's geometry centred at `Where`, 40 cm thick from west to east, 8 metres wide and 8 high, or null. */
	AActor* TreeEditWall(UWorld* World, const FVector& Where)
	{
		AActor* Wall = World->SpawnActor<AActor>(Where, FRotator::ZeroRotator);
		if (!Wall)
		{
			return nullptr;
		}
		UBoxComponent* Body = NewObject<UBoxComponent>(Wall);
		Body->InitBoxExtent(FVector(20.0f, 4.0f * TreeEditMetre, 4.0f * TreeEditMetre));
		Body->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
		Body->SetCollisionObjectType(ECC_WorldStatic);
		Body->SetCollisionResponseToAllChannels(ECR_Block);
		Wall->SetRootComponent(Body);
		Body->RegisterComponent();
		Wall->SetActorLocation(Where);
		return Wall;
	}

	/** Fly every projectile in the air out, a sixtieth of a second at a time; how many flew, and how many geometry stopped. */
	struct FTreeEditFlight
	{
		explicit FTreeEditFlight(UWorld* World)
		{
			TArray<ACataclysmProjectile*> Shots;
			for (TActorIterator<ACataclysmProjectile> It(World); It; ++It)
			{
				if (!It->bFinished)
				{
					Shots.Add(*It);
				}
			}
			for (ACataclysmProjectile* Shot : Shots)
			{
				for (int32 Frame = 0; Frame < 600 && !Shot->bFinished; ++Frame)
				{
					Shot->Step(1.0f / 60.0f);
				}
				++Flew;
				Stopped += Shot->bBlockedByGeometry ? 1 : 0;
			}
		}
		int32 Flew = 0;
		int32 Stopped = 0;
	};

	/** Seconds left of the Special slot's running cooldown, or nought with none running. */
	float TreeEditSpecialCooldownLeft(const FTreeEditPlayer& Player)
	{
		const FGameplayTagContainer Key(UCataclysmSkillSlots::CooldownTag(ECataclysmAbilitySlot::Special));
		float Longest = 0.0f;
		for (const float Left : Player.System->GetActiveEffectsTimeRemaining(
				 FGameplayEffectQuery::MakeQuery_MatchAnyOwningTags(Key)))
		{
			Longest = FMath::Max(Longest, Left);
		}
		return Longest;
	}

	/** Whether a trap or a gadget is gone: destroyed, or on its way out. */
	bool TreeEditGone(const TWeakObjectPtr<ACataclysmMinion>& Device)
	{
		return !Device.IsValid() || Device->IsActorBeingDestroyed();
	}

	/**
	 * The row Saturation, Trail of Wire and Where They Fall share: a copy of the last trap placed, for 4 seconds, on `Event`,
	 * no more than once in `Seconds`, near a device within `Metres` or, for nought, where the player stands.
	 */
	FCataclysmPoolAction TreeEditCopyRow(const TCHAR* Event, float Seconds, float Metres)
	{
		FCataclysmPoolAction Row;
		Row.Event = FName(Event);
		Row.TriggerKey = FName(*FString::Printf(TEXT("SaboteurTreeEditTest:copy on %s"), Event));
		Row.Percent = 4.0f;
		Row.EventValue = Metres;
		Row.TriggerCooldownSeconds = Seconds;
		Row.bCopyLastTrap = true;
		return Row;
	}

	/** Run what was put off to the next tick, as a copy of a trap is. */
	void TreeEditNextTick(UWorld* World)
	{
		++GFrameCounter;  // a hand-made tick in a new frame
		World->GetTimerManager().Tick(0.01f);
	}

	/** `Player`'s standing traps that are copies (`bCopies`) or that are none, the oldest first. */
	TArray<ACataclysmMinion*> TreeEditTraps(const FTreeEditPlayer& Player, bool bCopies)
	{
		return ACataclysmMinion::TrapsStandingOf(Player.Character).FilterByPredicate(
			[bCopies](const ACataclysmMinion* Each) { return Each->bIsATrapCopy == bCopies; });
	}

	/** Holds Scattershot's roll at one value for a test, and puts it back. */
	struct FTreeEditScattershotRoll
	{
		explicit FTreeEditScattershotRoll(float Roll)
			: Variable(IConsoleManager::Get().FindConsoleVariable(TEXT("Cataclysm.ScattershotRoll")))
		{
			Set(Roll);
		}
		~FTreeEditScattershotRoll() { Set(-1.0f); }
		void Set(float Roll) const
		{
			if (Variable)
			{
				Variable->Set(Roll, ECVF_SetByConsole);
			}
		}
		IConsoleVariable* Variable = nullptr;
	};

	/** What a blow of 10 of `Thrower`'s, direct or of area damage, takes from `Struck`. */
	float TreeEditTakenByABlow(AActor* Thrower, AActor* Struck, bool bArea = false)
	{
		const UAbilitySystemComponent* Its = UCataclysmTargeting::AbilitySystemOf(Struck);
		if (!Its)
		{
			return -1.0f;
		}
		const float Before = Its->GetNumericAttribute(UCataclysmVitalAttributeSet::GetHealthAttribute());
		FCataclysmHitDelivery Blow;
		Blow.bIsArea = bArea;
		UCataclysmSkillEffects::ApplyDirectDamage(Thrower, Struck, 10.0f, Blow);
		return Before - Its->GetNumericAttribute(UCataclysmVitalAttributeSet::GetHealthAttribute());
	}

	/** How many times one event is raised on a player while this is alive. */
	struct FTreeEditEventCount
	{
		FTreeEditEventCount(const FTreeEditPlayer& Player, const TCHAR* InEvent) : System(Player.System), Event(InEvent)
		{
			Handle = System->OnActionEvent.AddLambda([this](FName Raised) { Count += Raised == Event ? 1 : 0; });
		}
		~FTreeEditEventCount() { System->OnActionEvent.Remove(Handle); }
		UCataclysmAbilitySystemComponent* System = nullptr;
		FName Event;
		int32 Count = 0;
		FDelegateHandle Handle;
	};

	/** A row giving `Points` Fervour on `Event`. */
	FCataclysmPoolAction TreeEditFervourOn(const TCHAR* Event, float Points)
	{
		FCataclysmPoolAction Row;
		Row.Event = FName(Event);
		Row.Pool = FName(TEXT("class_resource"));
		Row.Base = ECataclysmPoolActionBase::Points;
		Row.Percent = Points;
		Row.TriggerKey = FName(*FString::Printf(TEXT("SaboteurTreeEditTest:class_resource:%s"), Event));
		return Row;
	}

	/** What `Trap`, set off by `Measure`, takes from it. */
	float TreeEditTrapBlowOf(ACataclysmMinion* Trap, ACataclysmEnemyCharacter* Measure)
	{
		const float Before = TreeEditTakenFrom(Measure);
		return Trap && Trap->TriggerSkillTrap(Measure) ? TreeEditTakenFrom(Measure) - Before : 0.0f;
	}
}

#define CATACLYSM_SABOTEUR_TREE_EDIT_TEST(TestClass, TestName) \
	IMPLEMENT_SIMPLE_AUTOMATION_TEST(TestClass, TestName, \
		EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter) \
	bool TestClass::RunTest(const FString& Parameters)

// ---------------------------------------------------------------------------
// Line 13. Reinforced Housing: "It can trigger again only after 3 seconds"
// ---------------------------------------------------------------------------

CATACLYSM_SABOTEUR_TREE_EDIT_TEST(FCataclysmSaboteurTreeEditKeptTrapWaitsTest,
	"Cataclysm.SaboteurTreeEdit.AKeptTrapWaitsThreeSecondsWhateverArmsItOrSetsItOff")
{
	using namespace CataclysmSaboteurTreeEditTest;
	// TWO PLAYERS 200 M APART: the first keeps its traps by Reinforced Housing, the second by the enchantment "Triggered
	// traps have a chance to reset and rearm after 3 seconds instead of being consumed" at 100. BOTH hold everything that
	// used to bring a kept trap back at once: ten times the arming speed, Chain Reaction (the nearest trap within 8 m goes
	// off too) and the
	// shockwave enchantment (a trap going off arms every trap within 15 m). Each has two Gut Wires 6 m apart, an enemy a
	// metre from each, and a Proximity Mine 12 m south of the first wire, out of the chain's reach, with no enemy near.
	// ONLY THE FIRST WIRE IS STEPPED AT THE START: the chain sets off the second and the shockwave arms the mine, which are
	// the CONTROLS that both rows work here on a trap that is not waiting. THEN every quarter second for 2.75 seconds both
	// wires are stepped with their enemies beside them, and at one second everything that arms a trap or sets one off is
	// asked directly. At 3 seconds they go off again, the second by the chain once more.
	FTreeEditWorld Scope;
	if (!TestNotNull(TEXT("a world"), Scope.World))
	{
		return false;
	}
	UWorld* World = Scope.World;
	const FTreeEditRow FastArming{ACataclysmMinion::TrapArmingSpeedStat, 900.0f, ECataclysmStatBucket::Increased,
								  TEXT("Type.Trap")};
	for (const bool bByTheTree : {true, false})
	{
		const TCHAR* const KeptBy = bByTheTree ? TEXT("Reinforced Housing") : TEXT("the rearm enchantment");
		const FVector Home(bByTheTree ? 0.0f : 200.0f * TreeEditMetre, 0.0f, 0.0f);
		const FTreeEditPlayer Player(World, Home);
		if (!TestTrue(TEXT("set-up: a possessed player with its parts"), Player.IsUsable()))
		{
			return false;
		}
		TArray<FTreeEditRow> Rows;
		if (bByTheTree)
		{
			Rows = TreeEditReinforcedHousing();
		}
		else
		{
			Rows.Add({ACataclysmMinion::TrapRearmChanceStat, 100.0f, ECataclysmStatBucket::Flat, TEXT("Type.Trap")});
		}
		Rows.Add(FastArming);
		Player.Holds(Rows);
		Player.Acts({TreeEditTrapsNearby(/*bArms=*/false, 8.0f, /*bNearestOnly=*/true),
					 TreeEditTrapsNearby(/*bArms=*/true, 15.0f, /*bNearestOnly=*/false)});

		const FVector FirstAt = Home + FVector(0.0f, 30.0f * TreeEditMetre, 0.0f);
		const FVector SecondAt = FirstAt + FVector(0.0f, 6.0f * TreeEditMetre, 0.0f);
		// ON THE WIRE, which lies along Y for a player facing +X (2026-12-23).
		const FVector Beside(0.0f, TreeEditMetre, 0.0f);
		ACataclysmMinion* First = TreeEditTrap(*this, Player, TreeEditGutWire, FirstAt);
		ACataclysmMinion* Second = TreeEditTrap(*this, Player, TreeEditGutWire, SecondAt);
		ACataclysmMinion* Mine = TreeEditTrap(*this, Player, TreeEditProximityMine,
											  FirstAt - FVector(0.0f, 12.0f * TreeEditMetre, 0.0f));
		ACataclysmEnemyCharacter* AtTheFirst = TreeEditCreature(World, FirstAt + Beside);
		if (!First || !Second || !Mine || !TestNotNull(TEXT("set-up: an enemy at the first wire"), AtTheFirst)
			|| !TestNotNull(TEXT("set-up: and one at the second"), TreeEditCreature(World, SecondAt + Beside))
			|| !TestTrue(TEXT("set-up: both wires are armed as they are placed"),
						 First->bSkillTrapArmed && Second->bSkillTrapArmed)
			|| !TestFalse(TEXT("set-up: and the mine is not"), Mine->bSkillTrapArmed))
		{
			return false;
		}
		const TWeakObjectPtr<ACataclysmMinion> FirstWatched(First);
		const TWeakObjectPtr<ACataclysmMinion> SecondWatched(Second);

		TreeEditStep(First);
		if (!TestFalse(*FString::Printf(TEXT("%s: the first wire stays after its trigger"), KeptBy),
					   TreeEditGone(FirstWatched))
			|| !TestFalse(*FString::Printf(TEXT("%s: and so does the second"), KeptBy), TreeEditGone(SecondWatched)))
		{
			return false;
		}
		TestEqual(*FString::Printf(TEXT("%s: the first wire went off"), KeptBy), First->SkillTrapTriggersMade, 1);
		TestEqual(*FString::Printf(TEXT("%s: control: Chain Reaction set off the second"), KeptBy),
				  Second->SkillTrapTriggersMade, 1);
		TestTrue(*FString::Printf(TEXT("%s: control: and the shockwave armed the mine"), KeptBy), Mine->bSkillTrapArmed);
		TestTrue(*FString::Printf(TEXT("%s: both wires wait"), KeptBy),
				 First->WaitsAfterATrigger() && Second->WaitsAfterATrigger());

		// 2.75 SECONDS OF STEPS, EACH WIRE WITH ITS ENEMY BESIDE IT.
		for (int32 Quarter = 1; Quarter <= 11; ++Quarter)
		{
			TreeEditPass(World, TreeEditStepSeconds);
			TreeEditStep(First);
			TreeEditStep(Second);
			if (Quarter != 4)
			{
				continue;
			}
			// AT ONE SECOND, WHAT ARMS A TRAP OR SETS ONE OFF, ASKED DIRECTLY.
			TestEqual(*FString::Printf(TEXT("%s: nothing that arms traps arms a waiting one"), KeptBy),
					  ACataclysmMinion::ArmSkillTrapsNear(Player.Character, FirstAt, 15.0f * TreeEditMetre,
														  /*bNearestOnly=*/false, /*Except=*/nullptr), 0);
			TestEqual(*FString::Printf(TEXT("%s: nothing that sets traps off, Cavalry Charge included, finds one"), KeptBy),
					  ACataclysmMinion::SetOffSkillTrapsNear(Player.Character, &FirstAt, 7.0f * TreeEditMetre,
															 /*bNearestOnly=*/false, /*Except=*/nullptr,
															 /*bEvenForADeadPlayer=*/false), 0);
			Player.System->QueueSkillTrapSetOff(First, /*bEvenForADeadPlayer=*/false);
			Player.System->DrainQueuedSkillTrapSetOffs();
			TestFalse(*FString::Printf(TEXT("%s: and a trigger asked of the wire itself is refused"), KeptBy),
					  First->TriggerSkillTrap(AtTheFirst));
		}
		TestEqual(*FString::Printf(TEXT("%s: 2.75 seconds after its trigger the first wire has gone off once"), KeptBy),
				  First->SkillTrapTriggersMade, 1);
		TestEqual(*FString::Printf(TEXT("%s: and the second once"), KeptBy), Second->SkillTrapTriggersMade, 1);

		// AND AT 3 SECONDS, THE FIRST BY ITS OWN STEP AND THE SECOND BY THE CHAIN.
		TreeEditPass(World, TreeEditStepSeconds);
		TreeEditStep(First);
		TestEqual(*FString::Printf(TEXT("%s: 3 seconds after its trigger the first wire goes off again"), KeptBy),
				  First->SkillTrapTriggersMade, 2);
		TestEqual(*FString::Printf(TEXT("%s: and sets off the second, whose wait is over too"), KeptBy),
				  Second->SkillTrapTriggersMade, 2);
	}
	return true;
}

CATACLYSM_SABOTEUR_TREE_EDIT_TEST(FCataclysmSaboteurTreeEditKeptTrapDamageTest,
	"Cataclysm.SaboteurTreeEdit.AKeptTrapGoesOffSevenTimesInTwentySecondsAndEachEarlierTriggerAddsAFifthUpToTwice")
{
	using namespace CataclysmSaboteurTreeEditTest;
	// "Each earlier trigger gives it 20% more damage, up to 100% more": one Gut Wire kept by Reinforced Housing at 8 points
	// (15 less 8, and the 20% row), an enemy standing in it, and its 20 seconds walked in quarter seconds. It goes off at 0,
	// 3, 6, 9, 12, 15 and 18 seconds. READ FROM THE BLOWS THEMSELVES, what each trigger took against what the first took:
	// 1, 1.2, 1.4, 1.6, 1.8, 2 and 2. A Strike's blow lands as its cast starts, so this also reads that a blow is priced as
	// the trigger that struck it and not as the one before. THE CONTROL: the same wire of a player without the 20% row, whose
	// second trigger takes what its first took.
	FTreeEditWorld Scope;
	if (!TestNotNull(TEXT("a world"), Scope.World))
	{
		return false;
	}
	UWorld* World = Scope.World;
	const CataclysmTestWorld::FScopedCritRoll NeverCritical(100.0f);
	if (!TestNotNull(TEXT("set-up: the critical strike roll is pinned at 100"), NeverCritical.Variable))
	{
		return false;
	}
	const FVector PlainHome(200.0f * TreeEditMetre, 0.0f, 0.0f);
	const FTreeEditPlayer Player(World, FVector::ZeroVector);
	const FTreeEditPlayer Plain(World, PlainHome);
	if (!TestTrue(TEXT("set-up: two possessed players"), Player.IsUsable() && Plain.IsUsable()))
	{
		return false;
	}
	TArray<FTreeEditRow> Rows = TreeEditReinforcedHousing(/*Less=*/8.0f);
	Plain.Holds(Rows);
	Rows.Add({ACataclysmMinion::TrapReuseMorePercentStat, 20.0f});
	Player.Holds(Rows);

	const FVector North(0.0f, 30.0f * TreeEditMetre, 0.0f);
	const FVector Beside(0.0f, TreeEditMetre, 0.0f);
	ACataclysmMinion* Wire = TreeEditTrap(*this, Player, TreeEditGutWire, North);
	ACataclysmMinion* PlainWire = TreeEditTrap(*this, Plain, TreeEditGutWire, PlainHome + North);
	const ACataclysmEnemyCharacter* Struck = TreeEditCreature(World, North + Beside);
	const ACataclysmEnemyCharacter* PlainStruck = TreeEditCreature(World, PlainHome + North + Beside);
	if (!Wire || !PlainWire || !TestTrue(TEXT("set-up: an enemy in each wire"), Struck && PlainStruck))
	{
		return false;
	}

	// WHAT EACH TRIGGER TOOK, from the health lost at each step.
	TArray<float> Took;
	TArray<float> PlainTook;
	float Before = 0.0f;
	float PlainBefore = 0.0f;
	for (int32 Quarter = 0; Quarter < 80; ++Quarter)
	{
		TreeEditStep(Wire);
		TreeEditStep(PlainWire);
		const float Now = TreeEditTakenFrom(Struck);
		if (Now > Before)
		{
			Took.Add(Now - Before);
			Before = Now;
		}
		const float PlainNow = TreeEditTakenFrom(PlainStruck);
		if (PlainNow > PlainBefore)
		{
			PlainTook.Add(PlainNow - PlainBefore);
			PlainBefore = PlainNow;
		}
		TreeEditPass(World, TreeEditStepSeconds);
	}
	TestEqual(TEXT("in its 20 seconds the wire goes off 7 times"), Wire->SkillTrapTriggersMade, 7);
	if (!TestEqual(TEXT("and strikes its enemy 7 times"), Took.Num(), 7)
		|| !TestEqual(TEXT("control: the plain wire strikes its own as often"), PlainTook.Num(), 7))
	{
		return false;
	}
	TestTrue(*FString::Printf(TEXT("set-up: the first trigger took something: %.2f"), Took[0]), Took[0] > 1.0f);
	TestEqual(TEXT("control: without the 20% row a second trigger takes what the first did"), PlainTook[1], PlainTook[0],
			  0.5f);
	TestEqual(TEXT("control: and both players' first triggers take the same"), Took[0], PlainTook[0], 0.5f);
	const float Expected[] = {1.0f, 1.2f, 1.4f, 1.6f, 1.8f, 2.0f, 2.0f};
	for (int32 Index = 0; Index < Took.Num(); ++Index)
	{
		TestEqual(*FString::Printf(TEXT("trigger %d takes %.1f times the first"), Index + 1, Expected[Index]),
				  Took[Index] / Took[0], Expected[Index], 0.005f);
	}
	return true;
}

CATACLYSM_SABOTEUR_TREE_EDIT_TEST(FCataclysmSaboteurTreeEditKeptTrapAmbushTest,
	"Cataclysm.SaboteurTreeEdit.TheSameEnemysSecondTriggerOfAKeptTrapIsNoLongerItsFirst")
{
	using namespace CataclysmSaboteurTreeEditTest;
	// AMBUSH, "against enemies that have not yet triggered one of your traps", here 50% increased so it is plain, on a Gut
	// Wire that stays: its first trigger's blow on the enemy that set it off takes the 50%, and its second trigger's, 3
	// seconds later, does not, because by then that enemy has triggered one of the player's traps (the ruling of
	// 2026-11-25). READ FROM THE BLOWS: the first took half as much again as the second. Until 2026-12-21 the second blow,
	// struck before its trigger was counted, was read as the first trigger's and took the 50% too.
	FTreeEditWorld Scope;
	if (!TestNotNull(TEXT("a world"), Scope.World))
	{
		return false;
	}
	UWorld* World = Scope.World;
	const CataclysmTestWorld::FScopedCritRoll NeverCritical(100.0f);
	if (!TestNotNull(TEXT("set-up: the critical strike roll is pinned at 100"), NeverCritical.Variable))
	{
		return false;
	}
	const FTreeEditPlayer Player(World, FVector::ZeroVector);
	if (!TestTrue(TEXT("set-up: a possessed player"), Player.IsUsable()))
	{
		return false;
	}
	TArray<FTreeEditRow> Rows = TreeEditReinforcedHousing();
	Rows.Add({TEXT("minion_damage"), 50.0f, ECataclysmStatBucket::Increased, TEXT("Type.Trap"),
			  ECataclysmStatCondition::TargetNotYetTriggeredYourTrap});
	Player.Holds(Rows);
	const FVector North(0.0f, 30.0f * TreeEditMetre, 0.0f);
	ACataclysmMinion* Wire = TreeEditTrap(*this, Player, TreeEditGutWire, North);
	const ACataclysmEnemyCharacter* Struck = TreeEditCreature(World, North + FVector(0.0f, TreeEditMetre, 0.0f));
	if (!Wire || !TestNotNull(TEXT("set-up: an enemy in the wire"), Struck))
	{
		return false;
	}
	TreeEditStep(Wire);
	const float First = TreeEditTakenFrom(Struck);
	TreeEditPass(World, ACataclysmMinion::SkillTrapKeptSeconds);
	TreeEditStep(Wire);
	const float Second = TreeEditTakenFrom(Struck) - First;
	TestEqual(TEXT("set-up: the wire went off twice"), Wire->SkillTrapTriggersMade, 2);
	if (!TestTrue(*FString::Printf(TEXT("set-up: both blows took something: %.2f and %.2f"), First, Second),
				  First > 1.0f && Second > 1.0f))
	{
		return false;
	}
	TestEqual(TEXT("the first took the 50% and the second did not"), First / Second, 1.5f, 0.005f);
	return true;
}

CATACLYSM_SABOTEUR_TREE_EDIT_TEST(FCataclysmSaboteurTreeEditRingEndTest,
	"Cataclysm.SaboteurTreeEdit.TheEndOfDeathByAThousandCutsSpendsAMineStillWaiting")
{
	using namespace CataclysmSaboteurTreeEditTest;
	// THE ONE EXCEPTION, "When the frenzy ends, any remaining mines detonate": a Proximity Mine kept by Reinforced Housing,
	// half a second into its 3 seconds. THE CONTROL: at that moment a trigger is refused. Then the ring's own call
	// (`GoOffWhereItStands`, which `UCataclysmSelfBuffSkill` makes for each mine left) sets it off and spends it.
	FTreeEditWorld Scope;
	if (!TestNotNull(TEXT("a world"), Scope.World))
	{
		return false;
	}
	const FTreeEditPlayer Player(Scope.World, FVector::ZeroVector);
	if (!TestTrue(TEXT("set-up: a possessed player"), Player.IsUsable()))
	{
		return false;
	}
	Player.Holds(TreeEditReinforcedHousing());
	ACataclysmMinion* Mine =
		TreeEditTrap(*this, Player, TreeEditProximityMine, FVector(0.0f, 30.0f * TreeEditMetre, 0.0f));
	if (!Mine || !TestTrue(TEXT("set-up: the mine goes off a first time"), Mine->TriggerSkillTrap(nullptr)))
	{
		return false;
	}
	const TWeakObjectPtr<ACataclysmMinion> Watched(Mine);
	if (!TestFalse(TEXT("set-up: and stays"), TreeEditGone(Watched)))
	{
		return false;
	}
	TestEqual(TEXT("set-up: reserving its 5 and 15 more"), Player.Reserved(), 20.0f, 0.001f);
	TreeEditPass(Scope.World, 0.5f);
	TestFalse(TEXT("control: half a second later a trigger is refused"), Mine->TriggerSkillTrap(nullptr));
	TestEqual(TEXT("control: it has gone off once"), Mine->SkillTrapTriggersMade, 1);
	TestTrue(TEXT("the ring's end sets it off all the same"), Mine->GoOffWhereItStands());
	TestTrue(TEXT("and spends it"), TreeEditGone(Watched));
	TestEqual(TEXT("so its player reserves nothing"), Player.Reserved(), 0.0f, 0.001f);
	return true;
}

CATACLYSM_SABOTEUR_TREE_EDIT_TEST(FCataclysmSaboteurTreeEditCounterfireTest,
	"Cataclysm.SaboteurTreeEdit.CounterfireIsAnsweredByTheNextNearestWhileTheNearestTrapWaits")
{
	using namespace CataclysmSaboteurTreeEditTest;
	// COUNTERFIRE, one answer for every 2 devices, the nearest the attacker first, no more than once a second: four Gut Wires
	// 5, 10, 15 and 20 metres north of an attacker, kept by Reinforced Housing, with nobody in them. THE NEAREST HAS JUST
	// GONE OFF: an evaded blow is answered by the two after it, and the four are still counted as four. THE CONTROL: 3.25
	// seconds later all have stood out their wait, and the nearest two answer.
	FTreeEditWorld Scope;
	if (!TestNotNull(TEXT("a world"), Scope.World))
	{
		return false;
	}
	UWorld* World = Scope.World;
	const FTreeEditPlayer Player(World, FVector(50.0f * TreeEditMetre, 0.0f, 0.0f));
	ACataclysmEnemyCharacter* Attacker = TreeEditCreature(World, FVector::ZeroVector);
	if (!TestTrue(TEXT("set-up: a possessed player and an attacker"), Player.IsUsable() && Attacker))
	{
		return false;
	}
	Player.Holds(TreeEditReinforcedHousing());
	FCataclysmPoolAction Counterfire;
	Counterfire.Event = FName(TEXT("dodge"));
	Counterfire.Percent = 100.0f;
	Counterfire.EventValue = 2.0f;
	Counterfire.TriggerCooldownSeconds = 1.0f;
	Counterfire.bCounterfire = true;
	Counterfire.TriggerKey = FName(TEXT("SaboteurTreeEditTest:counterfire"));
	Player.Acts({Counterfire});

	ACataclysmMinion* Wires[4] = {};
	for (int32 Index = 0; Index < 4; ++Index)
	{
		Wires[Index] = TreeEditTrap(*this, Player, TreeEditGutWire,
									FVector(0.0f, 5.0f * (Index + 1) * TreeEditMetre, 0.0f));
		if (!Wires[Index])
		{
			return false;
		}
	}
	if (!TestTrue(TEXT("set-up: the nearest wire goes off, and stays"),
				  Wires[0]->TriggerSkillTrap(nullptr) && !Wires[0]->IsActorBeingDestroyed()))
	{
		return false;
	}
	const auto Triggers = [&Wires]()
	{
		return FString::Printf(TEXT("%d %d %d %d"), Wires[0]->SkillTrapTriggersMade, Wires[1]->SkillTrapTriggersMade,
							   Wires[2]->SkillTrapTriggersMade, Wires[3]->SkillTrapTriggersMade);
	};
	Player.System->NoteEvaded(Attacker, /*bMelee=*/true);
	TestEqual(TEXT("the second and the third answer in place of the nearest, which waits"), Triggers(),
			  FString(TEXT("1 1 1 0")));
	TreeEditPass(World, ACataclysmMinion::SkillTrapKeptSeconds + 0.25f);
	Player.System->NoteEvaded(Attacker, /*bMelee=*/true);
	TestEqual(TEXT("control: with every wait over, the nearest two answer"), Triggers(), FString(TEXT("2 2 1 0")));
	return true;
}

CATACLYSM_SABOTEUR_TREE_EDIT_TEST(FCataclysmSaboteurTreeEditKeptTrapSaveTest,
	"Cataclysm.SaboteurTreeEdit.AKeptTrapComesBackFromASaveWithItsWaitItsTriggersAndItsOneReserve")
{
	using namespace CataclysmSaboteurTreeEditTest;
	// A GUT WIRE KEPT BY REINFORCED HOUSING, gone off once a second ago, saved and put back. It comes back waiting the 2
	// seconds it had left, so nothing arms it; it knows it has gone off once; and when it goes off again it reserves nothing
	// more, because its one reserve came back with it. THE CONTROL: a wire that has not gone off comes back armed, ready,
	// reserving its 5 alone.
	FTreeEditWorld Scope;
	if (!TestNotNull(TEXT("a world"), Scope.World))
	{
		return false;
	}
	UWorld* World = Scope.World;
	const FTreeEditPlayer Player(World, FVector::ZeroVector);
	if (!TestTrue(TEXT("set-up: a possessed player"), Player.IsUsable()))
	{
		return false;
	}
	Player.Holds(TreeEditReinforcedHousing());
	const FVector At(0.0f, 30.0f * TreeEditMetre, 0.0f);
	ACataclysmMinion* Wire = TreeEditTrap(*this, Player, TreeEditGutWire, At);
	ACataclysmMinion* Fresh = TreeEditTrap(*this, Player, TreeEditGutWire, -At);
	if (!Wire || !Fresh || !TestTrue(TEXT("set-up: the wire goes off"), Wire->TriggerSkillTrap(nullptr)))
	{
		return false;
	}
	TreeEditPass(World, 1.0f);
	Wire->SkillTrapFacing = FVector(0.0f, 1.0f, 0.0f);
	const FCataclysmSavedMinion Saved = FCataclysmSaveGather::MinionFrom(*Wire);
	const FCataclysmSavedMinion FreshSaved = FCataclysmSaveGather::MinionFrom(*Fresh);
	Wire->Destroy();
	Fresh->Destroy();
	TestEqual(TEXT("set-up: with both gone nothing is reserved"), Player.Reserved(), 0.0f, 0.001f);

	ACataclysmMinion* Back = FCataclysmSaveApply::MinionInto(*World, Saved, *Player.Character);
	ACataclysmMinion* FreshBack = FCataclysmSaveApply::MinionInto(*World, FreshSaved, *Player.Character);
	if (!TestNotNull(TEXT("the wire comes back"), Back) || !TestNotNull(TEXT("control: and the fresh one"), FreshBack))
	{
		return false;
	}
	TestTrue(TEXT("control: the wire that had not gone off is armed"), FreshBack->bSkillTrapArmed);
	TestEqual(TEXT("control: and has gone off no times"), FreshBack->SkillTrapTriggersMade, 0);
	TestEqual(TEXT("the other knows it has gone off once"), Back->SkillTrapTriggersMade, 1);
	TestEqual(TEXT("and lies as it lay, across the way its player aimed"), Back->SkillTrapFacing, FVector(0.0f, 1.0f, 0.0f));
	TestTrue(TEXT("and still waits"), Back->WaitsAfterATrigger());
	TestEqual(TEXT("for the 2 seconds it had left"),
			  Back->SkillTrapArmsAtAgeSeconds - Back->GetGameTimeSinceCreation(), 2.0f, 0.01f);
	TestEqual(TEXT("so nothing arms it"),
			  ACataclysmMinion::ArmSkillTrapsNear(Player.Character, At, 5.0f * TreeEditMetre, /*bNearestOnly=*/false,
												  /*Except=*/nullptr), 0);
	TestEqual(TEXT("the two reserve 5 each and the kept one 15 more"), Player.Reserved(), 25.0f, 0.001f);
	TreeEditPass(World, 2.0f);
	TestTrue(TEXT("its wait over, it goes off again"), Back->TriggerSkillTrap(nullptr));
	TestEqual(TEXT("a second time"), Back->SkillTrapTriggersMade, 2);
	TestEqual(TEXT("and reserves nothing more"), Player.Reserved(), 25.0f, 0.001f);
	return true;
}

// ---------------------------------------------------------------------------
// Line 5: sixteen nodes that reached only one sort of trap or gadget. The gadget half: a Bolt Turret.
// ---------------------------------------------------------------------------

CATACLYSM_SABOTEUR_TREE_EDIT_TEST(FCataclysmSaboteurTreeEditTurretsReadingsTest,
	"Cataclysm.SaboteurTreeEdit.OverchargeOverclockLastStandAndJuryRiggedReachABoltTurretsBlowAndItsFiringTime")
{
	using namespace CataclysmSaboteurTreeEditTest;
	// FOUR ROWS, ONE AT A TIME, each asking what is held on the gadget itself: 10% damage for each Fervour of Overcharge,
	// 10% attack speed for each Fervour of Overclock, and 100% of both for Last Stand Protocol's five seconds and for a Jury
	// Rigged gadget below full health. THE MEASURE is the turret's blow and its firing time with no row held. THE CONTROL
	// for each: the same row on a second turret that holds nothing.
	const FTreeEditWorld In;
	if (!TestNotNull(TEXT("a world"), In.World))
	{
		return false;
	}
	const CataclysmTestWorld::FScopedCritRoll NeverCritical(100.0f);
	const FTreeEditPlayer Player(In.World, FVector::ZeroVector);
	const FVector East(TreeEditMetre, 0.0f, 0.0f);
	ACataclysmEnemyCharacter* Measure = TreeEditCreature(In.World, East * 40.0f);
	ACataclysmMinion* Turret = Player.IsUsable() ? TreeEditTurret(Player, East * 5.0f) : nullptr;
	ACataclysmMinion* Plain = Player.IsUsable() ? TreeEditTurret(Player, East * 10.0f) : nullptr;
	if (!TestTrue(TEXT("set-up: a player, two Bolt Turrets and a creature"), Measure && Turret && Plain))
	{
		return false;
	}
	const float OneBlow = TreeEditBlowOf(Turret, Measure);
	const float OneInterval = UCataclysmCommand::AttackIntervalScaleFor(Turret, Measure);
	if (!TestTrue(*FString::Printf(TEXT("set-up: a blow of %.2f at %.2f of its interval"), OneBlow, OneInterval),
				  OneBlow > 0.0f && OneInterval > 0.0f))
	{
		return false;
	}
	const auto Damage = [](float Value, ECataclysmStatCondition Condition, float ConditionValue, ECataclysmStatScale Scale)
	{
		FTreeEditRow Row{TEXT("attack_damage"), Value, ECataclysmStatBucket::Increased, TEXT("Type.Gadget"), Condition,
						 ConditionValue};
		Row.Scale = Scale;
		Row.ScaleStep = Scale == ECataclysmStatScale::Fixed ? 0.0f : 1.0f;
		return Row;
	};
	const auto Speed = [&Damage](float Value, ECataclysmStatCondition Condition, float ConditionValue,
								 ECataclysmStatScale Scale)
	{
		FTreeEditRow Row = Damage(Value, Condition, ConditionValue, Scale);
		Row.Stat = TEXT("minion_attack_speed");
		return Row;
	};

	// OVERCHARGE: 4 Fervour on the turret, 40% more damage.
	Turret->EmpoweredFervour = 4.0f;
	Player.Holds({Damage(10.0f, ECataclysmStatCondition::Always, 0.0f, ECataclysmStatScale::PerFervourGadgetEmpowered)});
	TestEqual(TEXT("Overcharge: 4 Fervour at 10% each is 1.4 blows"), TreeEditBlowOf(Turret, Measure), 1.4f * OneBlow, 0.1f);
	TestEqual(TEXT("control: a turret holding none, one blow"), TreeEditBlowOf(Plain, Measure), OneBlow, 0.1f);

	// OVERCLOCK: 5 Fervour on the turret, 50% attack speed, so two thirds of the interval.
	Turret->OverclockFervourDrained = 5.0f;
	Player.Holds({Speed(10.0f, ECataclysmStatCondition::Always, 0.0f, ECataclysmStatScale::PerFervourGadgetOverclocked)});
	TestEqual(TEXT("Overclock: 5 Fervour at 10% each fires in two thirds of the time"),
			  UCataclysmCommand::AttackIntervalScaleFor(Turret, Measure), OneInterval / 1.5f, 0.001f);
	TestEqual(TEXT("control: a turret holding none, its own time"), UCataclysmCommand::AttackIntervalScaleFor(Plain, Measure),
			  OneInterval, 0.001f);

	// LAST STAND PROTOCOL: a turret fallen below a quarter a second ago, for five seconds.
	const ECataclysmStatCondition Fell = ECataclysmStatCondition::GadgetFellBelowQuarterWithinSeconds;
	Player.Holds({Damage(100.0f, Fell, 5.0f, ECataclysmStatScale::Fixed), Speed(100.0f, Fell, 5.0f, ECataclysmStatScale::Fixed)});
	Turret->FellBelowQuarterAtSeconds = In.World->GetTimeSeconds();
	TreeEditPass(In.World, 1.0f);
	TestEqual(TEXT("Last Stand Protocol: a second after the fall, two blows"), TreeEditBlowOf(Turret, Measure),
			  2.0f * OneBlow, 0.1f);
	TestEqual(TEXT("and half the time"), UCataclysmCommand::AttackIntervalScaleFor(Turret, Measure), OneInterval / 2.0f, 0.001f);
	TestEqual(TEXT("control: a turret that never fell, one blow"), TreeEditBlowOf(Plain, Measure), OneBlow, 0.1f);
	TreeEditPass(In.World, 5.0f);
	TestEqual(TEXT("control: six seconds after the fall, one blow"), TreeEditBlowOf(Turret, Measure), OneBlow, 0.1f);

	// JURY RIGGED: a turret kept from its destruction, while it is below full health.
	const ECataclysmStatCondition Kept = ECataclysmStatCondition::GadgetReprievedBelowFullHealth;
	Player.Holds({Damage(100.0f, Kept, 0.0f, ECataclysmStatScale::Fixed), Speed(100.0f, Kept, 0.0f, ECataclysmStatScale::Fixed)});
	Turret->bJuryRigged = true;
	UAbilitySystemComponent* Its = Turret->GetAbilitySystemComponent();
	const float Full = Its->GetNumericAttribute(UCataclysmVitalAttributeSet::GetMaxHealthAttribute());
	Its->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetHealthAttribute(), 1.0f);
	TestEqual(TEXT("Jury Rigged: at 1 health, two blows"), TreeEditBlowOf(Turret, Measure), 2.0f * OneBlow, 0.1f);
	TestEqual(TEXT("and half the time"), UCataclysmCommand::AttackIntervalScaleFor(Turret, Measure), OneInterval / 2.0f, 0.001f);
	Its->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetHealthAttribute(), Full);
	TestEqual(TEXT("control: at full health, one blow"), TreeEditBlowOf(Turret, Measure), OneBlow, 0.1f);
	return true;
}

CATACLYSM_SABOTEUR_TREE_EDIT_TEST(FCataclysmSaboteurTreeEditTurretsReserveTest,
	"Cataclysm.SaboteurTreeEdit.WhatLowersAGadgetsReserveLowersABoltTurretsAndLeavesASpikeTrapsAlone")
{
	using namespace CataclysmSaboteurTreeEditTest;
	// BAG OF TRICKS' TWO ROWS AND EFFICIENT DESIGN'S, on a skill placing two Ballistas that reserve 20 each and three spike
	// traps that reserve 5 each, Iron Fortress's set. Half off what a gadget reserves takes 10 off each Ballista; half off
	// what a trap reserves takes 2.5 off each spike trap; each leaves the other kind alone. And 10% for each other gadget
	// standing, with two of them, takes 4 off each Ballista.
	const FTreeEditWorld In;
	if (!TestNotNull(TEXT("a world"), In.World))
	{
		return false;
	}
	const FTreeEditPlayer Player(In.World, FVector::ZeroVector);
	const UCataclysmDeployableSkill* Fortress = Player.IsUsable()
		? TreeEditDeployable(Player, TEXT("Duration=600; Minions=Ballista:2, SpikeTrap:3; FervourReserve=20; TrapFervourReserve=5"))
		: nullptr;
	if (!TestNotNull(TEXT("set-up: a skill placing Ballistas and spike traps"), Fortress))
	{
		return false;
	}
	const auto Both = [&](const TCHAR* When, float Ballista, float Spike)
	{
		TestEqual(*FString::Printf(TEXT("%s: a Ballista reserves %.1f"), When, Ballista),
				  Fortress->FervourReserveOfKind(Player.Character, TEXT("Ballista")), Ballista, 0.01f);
		TestEqual(*FString::Printf(TEXT("%s: a spike trap reserves %.1f"), When, Spike),
				  Fortress->FervourReserveOfKind(Player.Character, TEXT("SpikeTrap")), Spike, 0.01f);
		TestEqual(*FString::Printf(TEXT("%s: the set of five reserves %.1f"), When, 2.0f * Ballista + 3.0f * Spike),
				  Fortress->FervourReserveOfSet(Player.Character), 2.0f * Ballista + 3.0f * Spike, 0.01f);
	};
	Both(TEXT("control: with no row held"), 20.0f, 5.0f);
	const TCHAR* const Less = UCataclysmCommand::MinionReservePercentLessStat;
	Player.Holds({{Less, 50.0f, ECataclysmStatBucket::Flat, TEXT("Type.Gadget")}});
	Both(TEXT("half off a gadget's"), 10.0f, 5.0f);
	Player.Holds({{Less, 50.0f, ECataclysmStatBucket::Flat, TEXT("Type.Trap")}});
	Both(TEXT("half off a trap's"), 20.0f, 2.5f);

	const FVector East(TreeEditMetre, 0.0f, 0.0f);
	if (!TestTrue(TEXT("set-up: two turrets standing"), TreeEditTurret(Player, East * 5.0f) && TreeEditTurret(Player, East * 10.0f)))
	{
		return false;
	}
	FTreeEditRow PerOther{Less, 10.0f, ECataclysmStatBucket::Flat, TEXT("Type.Gadget")};
	PerOther.Scale = ECataclysmStatScale::PerGadgetActive;
	PerOther.ScaleStep = 1.0f;
	Player.Holds({PerOther});
	Both(TEXT("10% for each of two gadgets standing"), 16.0f, 5.0f);
	return true;
}

CATACLYSM_SABOTEUR_TREE_EDIT_TEST(FCataclysmSaboteurTreeEditTurretsShotsTest,
	"Cataclysm.SaboteurTreeEdit.ABoltTurretFiresForSynchronizedAndCoordinatedStrikeAndAnEffigyIsPassedOver")
{
	using namespace CataclysmSaboteurTreeEditTest;
	// TWO BOLT TURRETS, 5 and 9 metres from a creature their 10 metres reach, 15 and 22 from the player, and an Effigy 1
	// metre from the player, which attacks nothing. SYNCHRONIZED'S
	// ROW, no more than once a second: a Proximity Mine set off by hand is answered by the nearest turret to the mine with
	// one blow at the creature that set it off; a second mine at once by none; one a second later by one again. THE CONTROL
	// is the mine's own blow, measured with no row held. COORDINATED STRIKE'S ROW at 24%, once every 3 seconds: a hit on a
	// creature is answered by the nearest turret with 1.24 blows, and with the row for every gadget by both.
	const FTreeEditWorld In;
	if (!TestNotNull(TEXT("a world"), In.World))
	{
		return false;
	}
	const CataclysmTestWorld::FScopedCritRoll NeverCritical(100.0f);
	const FTreeEditPlayer Player(In.World, FVector::ZeroVector);
	const FVector East(TreeEditMetre, 0.0f, 0.0f);
	const FVector North(0.0f, TreeEditMetre, 0.0f);
	ACataclysmEnemyCharacter* Creature = TreeEditCreature(In.World, North * 20.0f);
	ACataclysmMinion* Near = Player.IsUsable() ? TreeEditTurret(Player, North * 15.0f) : nullptr;
	ACataclysmMinion* Far = Player.IsUsable() ? TreeEditTurret(Player, North * 20.0f + East * 9.0f) : nullptr;
	ACataclysmMinion* Effigy = Player.IsUsable()
		? ACataclysmMinion::Spawn(Player.Character, East * -1.0f, /*Lifetime=*/600.0f, /*bBurns=*/false, TEXT("Effigy"))
		: nullptr;
	if (!TestTrue(TEXT("set-up: a player, a creature, two turrets and an Effigy"), Creature && Near && Far && Effigy))
	{
		return false;
	}
	TestTrue(TEXT("a Bolt Turret can fire a shot"), Near->CanFireAShot());
	TestFalse(TEXT("an Effigy, which has no blow, cannot"), Effigy->CanFireAShot());
	TestEqual(TEXT("so the nearest that can is the nearer turret"),
			  ACataclysmMinion::GadgetThatCanFireNearestTo(Player.Character, FVector::ZeroVector, 0.0f), Near);
	const float OneBlow = TreeEditBlowOf(Near, Creature);

	const auto MineSetOff = [&]()
	{
		ACataclysmMinion* Mine = TreeEditTrap(*this, Player, TreeEditProximityMine, North * 18.5f);
		const float Before = TreeEditTakenFrom(Creature);
		if (Mine)
		{
			Mine->TriggerSkillTrap(Creature);
		}
		return TreeEditTakenFrom(Creature) - Before;
	};
	const float MineAlone = MineSetOff();
	if (!TestTrue(*FString::Printf(TEXT("set-up: a turret's blow of %.2f and a mine's of %.2f"), OneBlow, MineAlone),
				  OneBlow > 0.0f && MineAlone > 0.0f))
	{
		return false;
	}

	FCataclysmPoolAction Synchronized;
	Synchronized.Event = FName(TEXT("trap_triggered"));
	Synchronized.TriggerKey = FName(TEXT("SaboteurTreeEditTest:synchronized"));
	Synchronized.Percent = 100.0f;
	Synchronized.TriggerCooldownSeconds = 1.0f;
	Synchronized.bGadgetFiresAtTrapEnemy = true;
	Player.Acts({Synchronized});
	TestEqual(TEXT("Synchronized: the mine and one turret's blow"), MineSetOff(), MineAlone + OneBlow, 0.1f);
	TestEqual(TEXT("a second mine at once: the mine alone"), MineSetOff(), MineAlone, 0.1f);
	TreeEditPass(In.World, 1.1f);
	TestEqual(TEXT("one a second later: one blow again"), MineSetOff(), MineAlone + OneBlow, 0.1f);

	FCataclysmPoolAction Coordinated;
	Coordinated.Event = FName(TEXT("hit_dealt"));
	Coordinated.TriggerKey = FName(TEXT("SaboteurTreeEditTest:coordinated"));
	Coordinated.Percent = 24.0f;
	Coordinated.TriggerCooldownSeconds = 3.0f;
	Coordinated.bGadgetsAttackHitEnemy = true;
	Player.Acts({Coordinated});
	const auto PlayerHits = [&]()
	{
		const float Before = TreeEditTakenFrom(Creature);
		const FGameplayTagContainer OwnBlow;
		Player.System->ActOnEvent(FName(TEXT("hit_dealt")), &OwnBlow, /*EventAmount=*/1.0f, /*bLanded=*/true, Creature);
		return TreeEditTakenFrom(Creature) - Before;
	};
	TestEqual(TEXT("Coordinated Strike: 1.24 blows of the nearest turret"), PlayerHits(), 1.24f * OneBlow, 0.1f);
	TreeEditPass(In.World, 2.0f);
	TestEqual(TEXT("a hit two seconds later: none"), PlayerHits(), 0.0f, 0.01f);
	TreeEditPass(In.World, 1.1f);
	Player.Holds({{ACataclysmMinion::CoordinatedStrikeAllGadgetsStat, 1.0f}});
	TestEqual(TEXT("three seconds after the first, for every gadget: 1.24 blows of each turret"), PlayerHits(),
			  2.0f * 1.24f * OneBlow, 0.2f);
	TestEqual(TEXT("control: a turret's own blow is what it was"), TreeEditBlowOf(Near, Creature), OneBlow, 0.1f);
	return true;
}

CATACLYSM_SABOTEUR_TREE_EDIT_TEST(FCataclysmSaboteurTreeEditTurretsPowerSurgeTest,
	"Cataclysm.SaboteurTreeEdit.PowerSurgeDischargesABoltTurretAtEveryEnemyInItsReachForTwoFifthsOfItsBlow")
{
	using namespace CataclysmSaboteurTreeEditTest;
	// A CHARGE EVERY 5 SECONDS AND A DISCHARGE AT THE FIFTH: a turret with two creatures within its 10 metres and one 30
	// metres away. After 24.75 seconds of steps nothing is discharged; at 25 each of the two loses two fifths of a blow and
	// the third nothing. THE CONTROL: the same steps with Power Surge not held.
	const FTreeEditWorld In;
	if (!TestNotNull(TEXT("a world"), In.World))
	{
		return false;
	}
	const CataclysmTestWorld::FScopedCritRoll NeverCritical(100.0f);
	const FTreeEditPlayer Player(In.World, FVector::ZeroVector);
	const FVector East(TreeEditMetre, 0.0f, 0.0f);
	const FVector North(0.0f, TreeEditMetre, 0.0f);
	ACataclysmMinion* Turret = Player.IsUsable() ? TreeEditTurret(Player, North * 20.0f) : nullptr;
	ACataclysmEnemyCharacter* First = TreeEditCreature(In.World, North * 20.0f + East * 4.0f);
	ACataclysmEnemyCharacter* Second = TreeEditCreature(In.World, North * 20.0f - East * 6.0f);
	ACataclysmEnemyCharacter* Outside = TreeEditCreature(In.World, North * 50.0f);
	if (!TestTrue(TEXT("set-up: a turret and three creatures"), Turret && First && Second && Outside))
	{
		return false;
	}
	const float OneBlow = TreeEditBlowOf(Turret, First);
	const auto Steps = [&](int32 Count)
	{
		for (int32 Index = 0; Index < Count; ++Index)
		{
			TreeEditPass(In.World, TreeEditStepSeconds);
			Turret->StepGadgetReadings(TreeEditStepSeconds);
		}
	};
	const float FirstBefore = TreeEditTakenFrom(First);
	Steps(100);
	TestEqual(TEXT("control: without Power Surge 25 seconds discharge nothing"), TreeEditTakenFrom(First), FirstBefore, 0.01f);

	Player.Holds({{ACataclysmMinion::GadgetPowerSurgeStat, 1.0f}});
	Steps(99);
	TestEqual(TEXT("24.75 seconds with it: nothing yet"), TreeEditTakenFrom(First), FirstBefore, 0.01f);
	Steps(1);
	TestEqual(TEXT("at 25 the first creature loses two fifths of a blow"), TreeEditTakenFrom(First) - FirstBefore,
			  0.4f * OneBlow, 0.1f);
	TestEqual(TEXT("and the second as much"), TreeEditTakenFrom(Second), 0.4f * OneBlow, 0.1f);
	TestEqual(TEXT("and one out of its reach nothing"), TreeEditTakenFrom(Outside), 0.0f, 0.01f);
	return true;
}

CATACLYSM_SABOTEUR_TREE_EDIT_TEST(FCataclysmSaboteurTreeEditTurretsMoveTest,
	"Cataclysm.SaboteurTreeEdit.ScrapAndRebuildBringsABoltTurretsMoveSoonerAndNotTheCooldownItsPlacingBegan")
{
	using namespace CataclysmSaboteurTreeEditTest;
	// A POOL OF 5 AND A TURRET RESERVING 5, with a 10-second cooldown. Placing it begins the cooldown, and 4 seconds of
	// Scrap and Rebuild are then held for the next move and take nothing off it (THE CONTROL). With that cooldown over, a
	// second use has no room and moves the turret: its cooldown is 6 seconds, the held 4 taken off, and nothing is held any
	// more. A gadget destroyed while it runs takes 4 more off it at once; a third time ends it.
	const FTreeEditWorld In;
	if (!TestNotNull(TEXT("a world"), In.World))
	{
		return false;
	}
	const FTreeEditPlayer Player(In.World, FVector::ZeroVector);
	UCataclysmDeployableSkill* Skill = Player.IsUsable()
		? TreeEditDeployable(Player, TEXT("Duration=600; Minions=BoltTurret:1; FervourReserve=5"))
		: nullptr;
	if (!TestNotNull(TEXT("set-up: a Bolt Turret's skill"), Skill))
	{
		return false;
	}
	Player.Pool(5.0f, 5.0f);
	Skill->CooldownOverride = 10.0f;
	const auto Uses = [&]() { return Player.System->TryActivateAbility(Skill->GetCurrentAbilitySpecHandle(), false); };
	Uses();
	const float Placing = TreeEditSpecialCooldownLeft(Player);
	if (!TestTrue(*FString::Printf(TEXT("set-up: placing it begins its cooldown: %.2f s"), Placing), Placing > 5.0f)
		|| !TestEqual(TEXT("set-up: by a placing and no move"), Skill->GadgetsMovedForWantOfRoom, 0))
	{
		return false;
	}
	Player.System->CutNextGadgetMoveCooldown(4.0f);
	TestEqual(TEXT("control: the cooldown its placing began is as it was"), TreeEditSpecialCooldownLeft(Player), Placing, 0.05f);
	TestEqual(TEXT("and the 4 seconds are held"), Player.System->PendingGadgetMoveCooldownCut, 4.0f, 0.001f);

	Player.System->RemoveActiveEffectsWithGrantedTags(
		FGameplayTagContainer(UCataclysmSkillSlots::CooldownTag(ECataclysmAbilitySlot::Special)));
	Player.Character->SetActorLocation(FVector(30.0f * TreeEditMetre, 0.0f, 0.0f), /*bSweep=*/false, nullptr,
									   ETeleportType::TeleportPhysics);
	Uses();
	TestEqual(TEXT("with no room the next use moves the turret"), Skill->GadgetsMovedForWantOfRoom, 1);
	TestEqual(TEXT("and its cooldown is the held 4 seconds shorter"), TreeEditSpecialCooldownLeft(Player), Placing - 4.0f, 0.05f);
	TestEqual(TEXT("with nothing held any more"), Player.System->PendingGadgetMoveCooldownCut, 0.0f, 0.001f);

	Player.System->CutNextGadgetMoveCooldown(4.0f);
	TestEqual(TEXT("a gadget destroyed while it runs takes 4 more off it"), TreeEditSpecialCooldownLeft(Player),
			  Placing - 8.0f, 0.05f);
	Player.System->CutNextGadgetMoveCooldown(4.0f);
	TestEqual(TEXT("and one more ends it"), TreeEditSpecialCooldownLeft(Player), 0.0f, 0.001f);
	TestEqual(TEXT("with nothing held for the next"), Player.System->PendingGadgetMoveCooldownCut, 0.0f, 0.001f);
	return true;
}

// ---------------------------------------------------------------------------
// Line 5, the trap half, with lines 1, 6, 7, 8, 9 and 2: a trap that a skill places or leaves
// ---------------------------------------------------------------------------

CATACLYSM_SABOTEUR_TREE_EDIT_TEST(FCataclysmSaboteurTreeEditSaturationTest,
	"Cataclysm.SaboteurTreeEdit.AnEvadedHitLeavesAnArmedCopyOfASkillsTrapAtThePlayersFeetNoMoreThanOnceASecond")
{
	using namespace CataclysmSaboteurTreeEditTest;
	// SATURATION'S ROW, and a Proximity Mine 30 metres north, which reserves 5 and arms in half a second. Evading a hit
	// leaves a copy of it where the player stands: armed, holding the mine's row, lasting 4 seconds, reserving 1. It was not
	// placed: no Fervour for it, and the last trap placed is still the mine. A second hit evaded at once leaves none. With
	// the pool full none appears, under Calculated Chaos either, and the second's wait does not begin, so with room for one
	// more the next evaded hit leaves it at once. THE CONTROL: before any trap was placed nothing appeared.
	const FTreeEditWorld In;
	if (!TestNotNull(TEXT("a world"), In.World))
	{
		return false;
	}
	const FTreeEditPlayer Player(In.World, FVector::ZeroVector);
	ACataclysmEnemyCharacter* Attacker = TreeEditCreature(In.World, FVector(TreeEditMetre, 0.0f, 0.0f));
	if (!TestTrue(TEXT("set-up: a possessed player and an attacker"), Player.IsUsable() && Attacker))
	{
		return false;
	}
	const FTreeEditRow ForPlacing{FCataclysmWarFervour::PerTrapPlacedStat, 1.0f};
	Player.Holds({ForPlacing});
	Player.Acts({TreeEditCopyRow(TEXT("dodge"), /*Seconds=*/1.0f, /*Metres=*/0.0f)});
	const auto Evades = [&]()
	{
		Player.System->NoteEvaded(Attacker, /*bMelee=*/true);
		TreeEditNextTick(In.World);
	};

	Evades();
	TestEqual(TEXT("control: before any trap was placed nothing appears"),
			  ACataclysmMinion::TrapsStandingOf(Player.Character).Num(), 0);
	const ACataclysmMinion* Mine =
		TreeEditTrap(*this, Player, TreeEditProximityMine, FVector(0.0f, 30.0f * TreeEditMetre, 0.0f));
	if (!Mine || !TestFalse(TEXT("set-up: the mine is not armed yet"), Mine->bSkillTrapArmed))
	{
		return false;
	}
	const float AfterPlacing = Player.Fervour();
	TestEqual(TEXT("control: placing the mine gave its Fervour"), AfterPlacing, 1.0f, 0.001f);

	Evades();
	const TArray<ACataclysmMinion*> Copies = TreeEditTraps(Player, /*bCopies=*/true);
	if (!TestEqual(TEXT("an evaded hit leaves one copy"), Copies.Num(), 1))
	{
		return false;
	}
	ACataclysmMinion* Copy = Copies[0];
	TestTrue(TEXT("at the player's feet"),
			 FVector::Dist2D(Copy->GetActorLocation(), Player.Character->GetActorLocation()) < 1.0f);
	TestTrue(TEXT("armed"), Copy->bSkillTrapArmed);
	TestEqual(TEXT("holding the mine's own row"), Copy->WhatItCasts().OwnRow.Name, Mine->WhatItCasts().OwnRow.Name);
	TestEqual(TEXT("lasting 4 seconds"), Copy->GetLifeSpan(), 4.0f, 0.05f);
	TestEqual(TEXT("reserving 1 beside the mine's 5"), Player.Reserved(), 6.0f, 0.001f);
	TestEqual(TEXT("it was not placed, so it gives no Fervour"), Player.Fervour(), AfterPlacing, 0.001f);
	TestTrue(TEXT("and its blast strikes the enemy that sets it off"), TreeEditTrapBlowOf(Copy, Attacker) > 1.0f);
	TestEqual(TEXT("after which it is used up"), TreeEditTraps(Player, /*bCopies=*/true).Num(), 0);

	Evades();
	TestEqual(TEXT("a second hit evaded at once leaves none"), TreeEditTraps(Player, /*bCopies=*/true).Num(), 0);
	TreeEditPass(In.World, 1.05f);
	Player.Pool(5.0f, 0.0f);
	Evades();
	TestEqual(TEXT("a second later, with the pool full, none"), TreeEditTraps(Player, /*bCopies=*/true).Num(), 0);
	Player.Holds({{ACataclysmMinion::TrapUnreservedDrainPerSecondStat, 5.0f}});
	Evades();
	TestEqual(TEXT("nor with Calculated Chaos, which places a trap without room"),
			  TreeEditTraps(Player, /*bCopies=*/true).Num(), 0);
	Player.Pool(6.0f, 0.0f);
	Evades();
	TestEqual(TEXT("and none of that began the second's wait: with room for one more it appears"),
			  TreeEditTraps(Player, /*bCopies=*/true).Num(), 1);
	return true;
}

CATACLYSM_SABOTEUR_TREE_EDIT_TEST(FCataclysmSaboteurTreeEditNotCopiedTest,
	"Cataclysm.SaboteurTreeEdit.TheTrapOfAnUltimateOrAMovementSkillIsNotCopiedAndTheOnePlacedBeforeItIs")
{
	using namespace CataclysmSaboteurTreeEditTest;
	// "Traps from Ultimates and Movement skills do not count." A Gut Wire, then the mine Grapple leaves, then one of
	// Artillery Barrage's, then Grapple's with the skill moved to the Special key: after each a movement leaves a copy, and
	// every copy is the Gut Wire's. THE CONTROL: a Proximity Mine placed after them is copied.
	const FTreeEditWorld In;
	if (!TestNotNull(TEXT("a world"), In.World))
	{
		return false;
	}
	const FTreeEditPlayer Player(In.World, FVector::ZeroVector);
	FCataclysmWeaponSkill Wire;
	FCataclysmWeaponSkill Grapple;
	FCataclysmWeaponSkill Barrage;
	FCataclysmWeaponSkill Mine;
	if (!TestTrue(TEXT("set-up: a possessed player"), Player.IsUsable()) || !TreeEditTrapRow(*this, TreeEditGutWire, Wire)
		|| !TreeEditTrapRow(*this, TreeEditGrapple, Grapple) || !TreeEditTrapRow(*this, TreeEditArtilleryBarrage, Barrage)
		|| !TreeEditTrapRow(*this, TreeEditProximityMine, Mine))
	{
		return false;
	}
	FCataclysmWeaponSkill Moved = Grapple;
	Moved.DesignedSlot = ECataclysmAbilitySlot::Movement;
	Moved.Slot = ECataclysmAbilitySlot::Special;
	Player.Acts({TreeEditCopyRow(TEXT("movement_skill"), /*Seconds=*/0.0f, /*Metres=*/0.0f)});
	const FVector North(0.0f, 30.0f * TreeEditMetre, 0.0f);
	const auto CopiedAfter = [&](const FCataclysmWeaponSkill& Row, bool bReserves) -> FString
	{
		if (!ACataclysmMinion::PlaceRowTrap(Player.Character, Row, North, bReserves))
		{
			return TEXT("no trap was placed");
		}
		Player.System->NoteMovementSkillUsed();
		TreeEditNextTick(In.World);
		const TArray<ACataclysmMinion*> Copies = TreeEditTraps(Player, /*bCopies=*/true);
		if (Copies.Num() != 1)
		{
			return FString::Printf(TEXT("%d copies"), Copies.Num());
		}
		const FString Name = Copies[0]->WhatItCasts().OwnRow.Name;
		Copies[0]->Destroy();
		return Name;
	};
	TestEqual(TEXT("a Gut Wire is copied"), CopiedAfter(Wire, /*bReserves=*/true), Wire.Name);
	TestEqual(TEXT("after the mine Grapple leaves, still the Gut Wire"), CopiedAfter(Grapple, /*bReserves=*/false), Wire.Name);
	TestEqual(TEXT("after one of Artillery Barrage's too"), CopiedAfter(Barrage, /*bReserves=*/false), Wire.Name);
	TestEqual(TEXT("and after Grapple's from another key"), CopiedAfter(Moved, /*bReserves=*/false), Wire.Name);
	TestEqual(TEXT("control: a Proximity Mine placed after them is copied"), CopiedAfter(Mine, /*bReserves=*/true), Mine.Name);
	return true;
}

CATACLYSM_SABOTEUR_TREE_EDIT_TEST(FCataclysmSaboteurTreeEditScattershotTest,
	"Cataclysm.SaboteurTreeEdit.ScattershotsSecondTrapIsPlacedAsTheFirstWasAndBringsNoThird")
{
	using namespace CataclysmSaboteurTreeEditTest;
	// SCATTERSHOT AT ONE POINT, 10%. With the roll at 0 a Gut Wire brings a second one between 1.5 and 3 metres away, which
	// is a placed trap in every way: it reserves its 5, gives its Fervour, and is the last trap placed. It brings no third,
	// though the roll would let it. The same for a trap of a converted slot. THE CONTROLS: a roll of 10 brings none; the
	// traps that Grapple and Artillery Barrage leave bring none, nor does a converted Ultimate slot's; with room for one
	// trap the second is not placed; and Precision Placement's limit brings none.
	const FTreeEditWorld In;
	if (!TestNotNull(TEXT("a world"), In.World))
	{
		return false;
	}
	const FTreeEditPlayer Player(In.World, FVector::ZeroVector);
	const FTreeEditScattershotRoll Roll(0.0f);
	FCataclysmWeaponSkill Wire;
	FCataclysmWeaponSkill Grapple;
	FCataclysmWeaponSkill Barrage;
	if (!TestTrue(TEXT("set-up: a possessed player"), Player.IsUsable())
		|| !TestNotNull(TEXT("set-up: Scattershot's roll can be held"), Roll.Variable)
		|| !TreeEditTrapRow(*this, TreeEditGutWire, Wire) || !TreeEditTrapRow(*this, TreeEditGrapple, Grapple)
		|| !TreeEditTrapRow(*this, TreeEditArtilleryBarrage, Barrage))
	{
		return false;
	}
	const FTreeEditRow Chance{ACataclysmMinion::TrapCopyOnPlaceChanceStat, 10.0f};
	const FTreeEditRow ForPlacing{FCataclysmWarFervour::PerTrapPlacedStat, 1.0f};
	const FVector North(0.0f, 30.0f * TreeEditMetre, 0.0f);
	// WHAT ONE PLACING LEAVES STANDING, and then the field is cleared.
	const auto Placed = [&](TFunctionRef<ACataclysmMinion*()> Place)
	{
		Place();
		const TArray<ACataclysmMinion*> Standing = ACataclysmMinion::TrapsStandingOf(Player.Character);
		for (ACataclysmMinion* Each : Standing)
		{
			Each->Destroy();
		}
		return Standing.Num();
	};
	const auto PlacedOf = [&](const FCataclysmWeaponSkill& Row, bool bReserves)
	{
		return Placed([&]() { return ACataclysmMinion::PlaceRowTrap(Player.Character, Row, North, bReserves); });
	};

	Player.Holds({Chance, ForPlacing});
	const ACataclysmMinion* First = ACataclysmMinion::PlaceRowTrap(Player.Character, Wire, North);
	const TArray<ACataclysmMinion*> Both = ACataclysmMinion::TrapsStandingOf(Player.Character);
	if (!TestNotNull(TEXT("set-up: a Gut Wire is placed"), First) || !TestEqual(TEXT("it brings a second"), Both.Num(), 2))
	{
		return false;
	}
	const ACataclysmMinion* Second = Both[1];
	const float Apart = static_cast<float>(FVector::Dist2D(First->GetActorLocation(), Second->GetActorLocation()));
	TestTrue(*FString::Printf(TEXT("between 1.5 and 3 metres away: %.0f cm"), Apart), Apart >= 149.0f && Apart <= 301.0f);
	TestEqual(TEXT("a Gut Wire too"), Second->WhatItCasts().OwnRow.Name, Wire.Name);
	TestTrue(TEXT("armed as the first is"), First->bSkillTrapArmed && Second->bSkillTrapArmed);
	TestFalse(TEXT("no copy"), Second->bIsATrapCopy);
	TestEqual(TEXT("each reserves 5"), Player.Reserved(), 10.0f, 0.001f);
	TestEqual(TEXT("and each gives the Fervour of a trap placed"), Player.Fervour(), 2.0f, 0.001f);
	for (ACataclysmMinion* Each : Both)
	{
		Each->Destroy();
	}

	TestEqual(TEXT("control: the trap Grapple leaves brings none"), PlacedOf(Grapple, /*bReserves=*/false), 1);
	TestEqual(TEXT("control: nor does Artillery Barrage's"), PlacedOf(Barrage, /*bReserves=*/false), 1);
	const auto OfTheSlot = [&](ECataclysmAbilitySlot Slot)
	{
		return Placed([&]() { return ACataclysmMinion::PlaceSkillTrap(Player.Character, Slot, North); });
	};
	TestEqual(TEXT("a converted Heavy slot's trap brings one"), OfTheSlot(ECataclysmAbilitySlot::Heavy), 2);
	TestEqual(TEXT("control: a converted Ultimate slot's brings none"), OfTheSlot(ECataclysmAbilitySlot::Ultimate), 1);
	Player.Pool(9.0f, 0.0f);
	TestEqual(TEXT("control: with room for one trap, one is placed"), PlacedOf(Wire, /*bReserves=*/true), 1);
	Player.Pool(200.0f, 0.0f);
	Roll.Set(10.0f);
	TestEqual(TEXT("control: a roll of 10 against 10% brings none"), PlacedOf(Wire, /*bReserves=*/true), 1);
	Roll.Set(0.0f);
	Player.Holds({Chance, {ACataclysmMinion::TrapMostActiveStat, 1.0f}});
	TestEqual(TEXT("control: nor does any trap under Precision Placement"), PlacedOf(Wire, /*bReserves=*/true), 1);
	return true;
}

CATACLYSM_SABOTEUR_TREE_EDIT_TEST(FCataclysmSaboteurTreeEditStandingWireTest,
	"Cataclysm.SaboteurTreeEdit.ASecondWireAndACopyOfOneThatIsNotUsedUpCutEachEnemyOnceToo")
{
	using namespace CataclysmSaboteurTreeEditTest;
	// GUT WIRE'S ENCHANTMENT, "Your Gut Wire is not used up: it cuts each enemy that crosses it, once each, for 5 seconds",
	// WITH ITS OTHER ONE, by which a cut strikes every enemy within 1 metre of the one crossing. The wire is placed with the
	// row the first gives it, as the skill's use places it. Scattershot brings a second, and a copy is laid. EACH OF THE
	// THREE cuts the enemy crossing it and the one beside, goes on standing, and does not go off again for either; and a save
	// says that it stands for each enemy once. Until 2026-12-22 only the first kept a record of the enemy beside, so the
	// second wire and the copy went off for that one again. THE CONTROL: a plain wire is used up by the first enemy.
	const FTreeEditWorld In;
	if (!TestNotNull(TEXT("a world"), In.World))
	{
		return false;
	}
	const FTreeEditPlayer Player(In.World, FVector::ZeroVector);
	const FTreeEditScattershotRoll Roll(0.0f);
	FCataclysmWeaponSkill Plain;
	if (!TestTrue(TEXT("set-up: a possessed player"), Player.IsUsable())
		|| !TestNotNull(TEXT("set-up: Scattershot's roll can be held"), Roll.Variable)
		|| !TreeEditTrapRow(*this, TreeEditGutWire, Plain))
	{
		return false;
	}
	FCataclysmWeaponSkill Standing = Plain;
	Standing.Params.TrapLifeSeconds = 5.0f;
	Standing.Params.bTrapStrikesEach = true;
	const FVector North(0.0f, 30.0f * TreeEditMetre, 0.0f);
	const FTreeEditRow EveryoneInReach{UCataclysmStrikeSkill::StrikeArcAtLeastDegreesStat, 360.0f};
	Player.Holds({{ACataclysmMinion::TrapCopyOnPlaceChanceStat, 10.0f}, EveryoneInReach});
	ACataclysmMinion* const First = ACataclysmMinion::PlaceRowTrap(Player.Character, Standing, North);
	const TArray<ACataclysmMinion*> Both = ACataclysmMinion::TrapsStandingOf(Player.Character);
	ACataclysmMinion* const Copy = ACataclysmMinion::PlaceSkillTrapCopy(
		Player.Character, Player.System->LastTrapPlaced(), -North, /*Reserve=*/1.0f, /*LifetimeSeconds=*/4.0f);
	if (!TestNotNull(TEXT("set-up: a Gut Wire is placed"), First)
		|| !TestEqual(TEXT("set-up: with Scattershot's second"), Both.Num(), 2)
		|| !TestNotNull(TEXT("set-up: and a copy"), Copy))
	{
		return false;
	}

	// ONE METRE FROM THE WIRE'S MIDDLE AND A TENTH OF ONE FROM IT, 0.9 METRES APART; both on the wire, which lies across the
	// way its player faces and reaches 1.25 metres to each side. EXACTLY THERE: two bodies of
	// 0.48 metres overlap at 0.9, and Scattershot's second wire stands at a random place 1.5 to 3 metres from the first, whose
	// body can be where a creature is asked for. The engine then moves the creature, and at more than a metre from the one
	// crossing, the cut rightly leaves it and the wire goes off again for it.
	const auto TwoAt = [&](const ACataclysmMinion* Wire)
	{
		const FVector Middle = Wire->GetActorLocation();
		return TArray<ACataclysmEnemyCharacter*>{
			TreeEditCreature(In.World, Middle + FVector(0.0f, TreeEditMetre, 0.0f), /*bExactlyThere=*/true),
			TreeEditCreature(In.World, Middle + FVector(0.0f, 0.1f * TreeEditMetre, 0.0f), /*bExactlyThere=*/true)};
	};
	struct FNamedWire
	{
		ACataclysmMinion* Trap = nullptr;
		const TCHAR* Value = nullptr;
	};
	const FNamedWire Wires[] = {
		{First, TEXT("the wire")}, {Both[1], TEXT("Scattershot's second")}, {Copy, TEXT("the copy")}};
	for (const FNamedWire& Each : Wires)
	{
		ACataclysmMinion* const Wire = Each.Trap;
		const TArray<ACataclysmEnemyCharacter*> Two = TwoAt(Wire);
		if (!TestFalse(TEXT("set-up: two creatures"), Two.Contains(nullptr))
			|| !TestEqual(*FString::Printf(TEXT("set-up: 0.9 metres apart at %s"), Each.Value),
						  static_cast<float>(FVector::Dist(Two[0]->GetActorLocation(), Two[1]->GetActorLocation())),
						  0.9f * TreeEditMetre, 0.1f)
			|| !TestTrue(*FString::Printf(TEXT("%s goes off for an enemy crossing it"), Each.Value), Wire->StepSkillTrap()))
		{
			return false;
		}
		TestTrue(*FString::Printf(TEXT("%s cuts that one"), Each.Value), TreeEditTakenFrom(Two[0]) > 0.0f);
		TestTrue(*FString::Printf(TEXT("%s cuts the one beside it"), Each.Value), TreeEditTakenFrom(Two[1]) > 0.0f);
		TestFalse(*FString::Printf(TEXT("%s is not used up"), Each.Value), TreeEditGone(Wire));
		TestFalse(*FString::Printf(TEXT("%s goes off again for neither"), Each.Value), Wire->StepSkillTrap());
		TestEqual(*FString::Printf(TEXT("%s has gone off once"), Each.Value), Wire->SkillTrapTriggersMade, 1);
		TestTrue(*FString::Printf(TEXT("a save says how %s stands"), Each.Value),
				 FCataclysmSaveGather::MinionFrom(*Wire).bSkillTrapStaysForEach);
		// GONE BEFORE THE NEXT, which may stand within reach of the same place.
		for (ACataclysmEnemyCharacter* Creature : Two)
		{
			Creature->Destroy();
		}
	}

	Player.Holds({EveryoneInReach});
	const TWeakObjectPtr<ACataclysmMinion> Used = ACataclysmMinion::PlaceRowTrap(Player.Character, Plain, North * 2.0f);
	if (!TestTrue(TEXT("set-up: a plain wire"), Used.IsValid()))
	{
		return false;
	}
	const TArray<ACataclysmEnemyCharacter*> Two = TwoAt(Used.Get());
	if (!TestFalse(TEXT("set-up: two more creatures"), Two.Contains(nullptr)))
	{
		return false;
	}
	TestTrue(TEXT("control: a plain wire goes off"), Used->StepSkillTrap());
	TestTrue(TEXT("control: and is used up"), TreeEditGone(Used));
	return true;
}

CATACLYSM_SABOTEUR_TREE_EDIT_TEST(FCataclysmSaboteurTreeEditScrapTrapTest,
	"Cataclysm.SaboteurTreeEdit.TheScrapTrapOfAGadgetThatCastsASkillTakesTheRowsThatNameTraps")
{
	using namespace CataclysmSaboteurTreeEditTest;
	// EARTHQUAKE, 6 METRES ALL ROUND, cast by a gadget of the Heavy slot. The trap Scrap Mines leaves of it casts it once. With
	// 100% more trap damage it takes twice as much, and with 100% more area for traps it reaches an enemy 7.5 metres away: what
	// Precision Placement gives. THE CONTROL: the gadget's own cast takes nothing from either row.
	const FTreeEditWorld In;
	if (!TestNotNull(TEXT("a world"), In.World))
	{
		return false;
	}
	const FTreeEditPlayer Player(In.World, FVector::ZeroVector);
	if (!TestTrue(TEXT("set-up: a possessed player"), Player.IsUsable()))
	{
		return false;
	}
	Player.Slots->SetDamageType(TEXT("War"));
	Player.Slots->EquipWeaponType(TEXT("Warhammer"));
	Player.Set(UCataclysmCombatAttributeSet::GetAttackDamageAttribute(), 100.0f);
	Player.Pool(200.0f, 0.0f);
	const FTreeEditRow IsAGadget{UCataclysmAbilitySystemComponent::SkillSlotIsAGadgetStat, 1.0f, ECataclysmStatBucket::Flat,
								 TEXT("Slot.Heavy")};
	const FTreeEditRow Damage{TEXT("minion_damage"), 100.0f, ECataclysmStatBucket::More, TEXT("Type.Trap")};
	const FTreeEditRow Area{TEXT("area_of_effect"), 100.0f, ECataclysmStatBucket::Increased, TEXT("Type.Trap")};
	const FVector North(0.0f, 30.0f * TreeEditMetre, 0.0f);
	// WHAT ONE CAST TAKES FROM AN ENEMY 2 METRES AWAY AND FROM ONE 7.5 METRES AWAY.
	const auto Taken = [&](const TArray<FTreeEditRow>& Rows, bool bScrap)
	{
		Player.Holds(Rows);
		TPair<float, float> Lost(-1.0f, -1.0f);
		ACataclysmMinion* const Gadget = ACataclysmMinion::PlaceSkillGadget(Player.Character, ECataclysmAbilitySlot::Heavy, North);
		ACataclysmMinion* const Casting =
			bScrap ? ACataclysmMinion::LeaveScrapTrapOf(Gadget, /*ShotMultiplier=*/2.0f, 3.0f * TreeEditMetre) : Gadget;
		ACataclysmEnemyCharacter* const Near = TreeEditCreature(In.World, North + FVector(2.0f * TreeEditMetre, 0.0f, 0.0f));
		ACataclysmEnemyCharacter* const Far = TreeEditCreature(In.World, North - FVector(7.5f * TreeEditMetre, 0.0f, 0.0f));
		if (TestTrue(TEXT("set-up: a gadget, what casts and two enemies"), Gadget && Casting && Near && Far)
			&& TestTrue(TEXT("set-up: it casts"),
						bScrap ? Casting->FireScrapTrapAt(Near) : Casting->CastPlayersSkillFromHere(false, Near)))
		{
			Lost = TPair<float, float>(TreeEditTakenFrom(Near), TreeEditTakenFrom(Far));
		}
		for (AActor* Each : TArray<AActor*>{Gadget, Near, Far})
		{
			if (IsValid(Each))
			{
				Each->Destroy();
			}
		}
		return Lost;
	};

	const TPair<float, float> Plain = Taken({IsAGadget}, /*bScrap=*/true);
	const TPair<float, float> Named = Taken({IsAGadget, Damage, Area}, /*bScrap=*/true);
	if (!TestTrue(TEXT("set-up: the scrap trap's cast takes something"), Plain.Key > 0.0f))
	{
		return false;
	}
	TestEqual(TEXT("without the rows it does not reach 7.5 metres"), Plain.Value, 0.0f);
	TestEqual(TEXT("with trap damage it takes twice as much"), Named.Key, 2.0f * Plain.Key, 0.01f * Plain.Key);
	TestTrue(TEXT("with area for traps it reaches 7.5 metres"), Named.Value > 0.0f);

	const TPair<float, float> Own = Taken({IsAGadget, Damage, Area}, /*bScrap=*/false);
	TestEqual(TEXT("control: the gadget's own cast takes half the scrap trap's, no trap damage in it"), Own.Key,
			  0.5f * Plain.Key, 0.01f * Plain.Key);
	TestEqual(TEXT("control: and does not reach 7.5 metres"), Own.Value, 0.0f);
	return true;
}

CATACLYSM_SABOTEUR_TREE_EDIT_TEST(FCataclysmSaboteurTreeEditPrecisionPlacementTest,
	"Cataclysm.SaboteurTreeEdit.UnderPrecisionPlacementOnePlacedTrapStandsWithItsCopiesAndASpikeTrapIsOneOfThem")
{
	using namespace CataclysmSaboteurTreeEditTest;
	// "Only one trap you placed can stand at a time; placing another removes it. That trap and any copies gain +10% damage
	// ... for every 4 traps your maximum Fervour could hold": 200 Fervour holds 40 traps of 5, ten times 10%, so every blow
	// is twice what it is without the node. A Gut Wire, a copy of it, and a second Gut Wire: the first goes and the copy
	// stays. Three spike traps of a skill placing machines, Iron Fortress's: the wire goes, and the last of the three
	// stands. WITH GADGETS HOLDING TOO MUCH, a new trap is refused and the one standing stays.
	const FTreeEditWorld In;
	if (!TestNotNull(TEXT("a world"), In.World))
	{
		return false;
	}
	const CataclysmTestWorld::FScopedCritRoll NeverCritical(100.0f);
	const FTreeEditPlayer Player(In.World, FVector::ZeroVector);
	const FVector North(0.0f, 30.0f * TreeEditMetre, 0.0f);
	const FVector East(TreeEditMetre, 0.0f, 0.0f);
	ACataclysmEnemyCharacter* Measure = TreeEditCreature(In.World, North + East);
	FCataclysmWeaponSkill WireRow;
	if (!TestTrue(TEXT("set-up: a player and a creature"), Player.IsUsable() && Measure)
		|| !TreeEditTrapRow(*this, TreeEditGutWire, WireRow))
	{
		return false;
	}

	// THE MEASURE: a Gut Wire's blow and a spike trap's, with no row held.
	const auto SpikeTraps = [&]() -> TArray<ACataclysmMinion*>
	{
		return ACataclysmMinion::TrapsStandingOf(Player.Character)
			.FilterByPredicate([](const ACataclysmMinion* Each) { return !Each->IsSkillTrap(); });
	};
	UCataclysmDeployableSkill* ThreeSpikes = TreeEditDeployable(
		Player, TEXT("Duration=600; Minions=SpikeTrap:3; FervourReserve=20; TrapFervourReserve=5"));
	const float OneWire = TreeEditTrapBlowOf(TreeEditTrap(*this, Player, TreeEditGutWire, North), Measure);
	if (!TestNotNull(TEXT("set-up: a skill placing three spike traps"), ThreeSpikes))
	{
		return false;
	}
	Player.System->TryActivateAbility(ThreeSpikes->GetCurrentAbilitySpecHandle(), false);
	TArray<ACataclysmMinion*> Spikes = SpikeTraps();
	if (!TestEqual(TEXT("control: without the node the three stand"), Spikes.Num(), 3))
	{
		return false;
	}
	const float OneSpike = TreeEditBlowOf(Spikes[0], Measure);
	for (ACataclysmMinion* Each : Spikes)
	{
		Each->Destroy();
	}
	if (!TestTrue(*FString::Printf(TEXT("set-up: a wire's blow of %.2f and a spike trap's of %.2f"), OneWire, OneSpike),
				  OneWire > 1.0f && OneSpike > 1.0f))
	{
		return false;
	}

	FTreeEditRow Bonus{TEXT("minion_damage"), 10.0f, ECataclysmStatBucket::Increased, TEXT("Type.Trap")};
	Bonus.Scale = ECataclysmStatScale::PerTrapMaximumFervourCouldHold;
	Bonus.ScaleStep = 4.0f;
	Player.Holds({{ACataclysmMinion::TrapMostActiveStat, 1.0f}, Bonus});
	const TWeakObjectPtr<ACataclysmMinion> First = TreeEditTrap(*this, Player, TreeEditGutWire, North);
	if (!First.IsValid())
	{
		return false;
	}
	const TWeakObjectPtr<ACataclysmMinion> Copy = ACataclysmMinion::PlaceSkillTrapCopy(
		Player.Character, First->WhatItCasts(), -North, /*Reserve=*/1.0f, /*LifetimeSeconds=*/4.0f);
	TestFalse(TEXT("a copy takes no trap away"), TreeEditGone(First));
	const TWeakObjectPtr<ACataclysmMinion> Second = TreeEditTrap(*this, Player, TreeEditGutWire, North);
	TestTrue(TEXT("placing a second wire takes the first away"), TreeEditGone(First));
	TestFalse(TEXT("and leaves the copy"), TreeEditGone(Copy));
	TestEqual(TEXT("so 6 are reserved"), Player.Reserved(), 6.0f, 0.001f);
	TestEqual(TEXT("the wire's blow is twice one without the node"), TreeEditTrapBlowOf(Second.Get(), Measure),
			  2.0f * OneWire, 0.5f);
	TestEqual(TEXT("and so is the copy's"), TreeEditTrapBlowOf(Copy.Get(), Measure), 2.0f * OneWire, 0.5f);

	const TWeakObjectPtr<ACataclysmMinion> Third = TreeEditTrap(*this, Player, TreeEditGutWire, North);
	Player.System->TryActivateAbility(ThreeSpikes->GetCurrentAbilitySpecHandle(), false);
	Spikes = SpikeTraps();
	TestTrue(TEXT("placing spike traps takes the wire away"), TreeEditGone(Third));
	if (!TestEqual(TEXT("and one spike trap is left of the three"), Spikes.Num(), 1))
	{
		return false;
	}
	TestEqual(TEXT("reserving its 5"), Player.Reserved(), 5.0f, 0.001f);
	TestEqual(TEXT("with twice the blow"), TreeEditBlowOf(Spikes[0], Measure), 2.0f * OneSpike, 0.5f);

	// REFUSED: the gadgets hold 8 of 12, and taking the spike trap's 5 away leaves 4 for a trap of 5.
	const TWeakObjectPtr<ACataclysmMinion> Spike(Spikes[0]);
	ACataclysmMinion* Turret = TreeEditTurret(Player, East * 10.0f);
	if (!TestNotNull(TEXT("set-up: a turret"), Turret))
	{
		return false;
	}
	UCataclysmCommand::HoldReserve(Player.Character, Turret, 8.0f);
	Player.Pool(12.0f, 0.0f);
	TestFalse(TEXT("with gadgets holding too much a wire's press is refused"),
			  ACataclysmMinion::RowTrapCanBePlaced(Player.Character, ECataclysmAbilitySlot::Heavy));
	TestNull(TEXT("no wire is placed"), ACataclysmMinion::PlaceRowTrap(Player.Character, WireRow, North));
	TestFalse(TEXT("and the spike trap still stands"), TreeEditGone(Spike));
	Player.Pool(13.0f, 0.0f);
	TestTrue(TEXT("control: with 1 more it is allowed"),
			 ACataclysmMinion::RowTrapCanBePlaced(Player.Character, ECataclysmAbilitySlot::Heavy));
	TestNotNull(TEXT("control: the wire is placed"), ACataclysmMinion::PlaceRowTrap(Player.Character, WireRow, North));
	TestTrue(TEXT("control: and takes the spike trap away"), TreeEditGone(Spike));
	return true;
}

CATACLYSM_SABOTEUR_TREE_EDIT_TEST(FCataclysmSaboteurTreeEditOldestMakeRoomTest,
	"Cataclysm.SaboteurTreeEdit.WithNoRoomTheOldestTrapsDisappearWithoutGoingOffAndTheNewOneDealsHalfAgain")
{
	using namespace CataclysmSaboteurTreeEditTest;
	// OVERWHELMING PRESENCE'S ROW AND A POOL OF 11, full: a Gut Wire, a copy of it reserving 1, a second Gut Wire. A third
	// needs 5: the oldest wire alone makes that room, so it disappears, without going off though an enemy stands in it, and
	// the third takes 1.5 times a wire's blow. A fourth finds the copy the oldest, whose 1 is not enough, so the second wire
	// goes too. WITH GADGETS HOLDING TOO MUCH no trap goes and none is placed. CALCULATED CHAOS BESIDE IT: the oldest goes
	// first, and only where the traps cannot make the room is one placed that reserves nothing, for no more damage. THE
	// CONTROL: with room nothing goes, and the new trap deals a wire's blow.
	const FTreeEditWorld In;
	if (!TestNotNull(TEXT("a world"), In.World))
	{
		return false;
	}
	const CataclysmTestWorld::FScopedCritRoll NeverCritical(100.0f);
	const FTreeEditPlayer Player(In.World, FVector::ZeroVector);
	const FVector North(0.0f, 30.0f * TreeEditMetre, 0.0f);
	const FVector East(TreeEditMetre, 0.0f, 0.0f);
	ACataclysmEnemyCharacter* Measure = TreeEditCreature(In.World, North + East);
	ACataclysmEnemyCharacter* InTheOldest = TreeEditCreature(In.World, FVector(0.0f, TreeEditMetre, 0.0f) - North);
	FCataclysmWeaponSkill WireRow;
	if (!TestTrue(TEXT("set-up: a player and two creatures"), Player.IsUsable() && Measure && InTheOldest)
		|| !TreeEditTrapRow(*this, TreeEditGutWire, WireRow))
	{
		return false;
	}
	const float OneWire = TreeEditTrapBlowOf(TreeEditTrap(*this, Player, TreeEditGutWire, North), Measure);
	if (!TestTrue(*FString::Printf(TEXT("set-up: a wire's blow of %.2f"), OneWire), OneWire > 1.0f))
	{
		return false;
	}
	const FTreeEditRow OldestGo{ACataclysmMinion::TrapReplacesOldestMorePercentStat, 50.0f};
	Player.Holds({OldestGo});

	const TWeakObjectPtr<ACataclysmMinion> Oldest = TreeEditTrap(*this, Player, TreeEditGutWire, -North);
	if (!Oldest.IsValid())
	{
		return false;
	}
	const TWeakObjectPtr<ACataclysmMinion> Copy = ACataclysmMinion::PlaceSkillTrapCopy(
		Player.Character, Oldest->WhatItCasts(), East * 20.0f, /*Reserve=*/1.0f, /*LifetimeSeconds=*/4.0f);
	const TWeakObjectPtr<ACataclysmMinion> Younger = TreeEditTrap(*this, Player, TreeEditGutWire, East * 25.0f);
	TestEqual(TEXT("control: with room nothing goes"), Player.Reserved(), 11.0f, 0.001f);
	TestEqual(TEXT("control: and the new trap deals no more"), Younger.IsValid() ? Younger->MadeRoomMorePercent : -1.0f, 0.0f);
	const int32 UsedUpBefore = Player.System->SpentSkillTraps.Num();
	Player.Pool(11.0f, 0.0f);

	TestTrue(TEXT("with the pool full a wire's press is allowed"),
			 ACataclysmMinion::RowTrapCanBePlaced(Player.Character, ECataclysmAbilitySlot::Heavy));
	ACataclysmMinion* Third = TreeEditTrap(*this, Player, TreeEditGutWire, North);
	if (!Third)
	{
		return false;
	}
	TestTrue(TEXT("the oldest trap is gone"), TreeEditGone(Oldest));
	TestTrue(TEXT("and no other"), !TreeEditGone(Copy) && !TreeEditGone(Younger));
	TestEqual(TEXT("the enemy standing in it lost nothing"), TreeEditTakenFrom(InTheOldest), 0.0f, 0.001f);
	TestEqual(TEXT("and it was not used up"), Player.System->SpentSkillTraps.Num(), UsedUpBefore);
	TestEqual(TEXT("so 11 are reserved again"), Player.Reserved(), 11.0f, 0.001f);
	const TWeakObjectPtr<AActor> ThirdWatched(Third);
	TestEqual(TEXT("the new trap takes half again"), TreeEditTrapBlowOf(Third, Measure), 1.5f * OneWire, 0.5f);
	UCataclysmAbilitySystemComponent::FSpentSkillTrap Spent;
	TestTrue(TEXT("used up, it is kept for its late blows"), Player.System->SpentSkillTrapNamed(ThirdWatched, Spent));
	TestEqual(TEXT("with its half again"), Spent.MadeRoomMorePercent, 50.0f, 0.001f);

	// THE COPY IS THE OLDEST NOW, 1 IS NOT ENOUGH, AND THE NEXT OLDEST GOES WITH IT.
	Player.Pool(6.0f, 0.0f);
	const TWeakObjectPtr<ACataclysmMinion> Fourth = TreeEditTrap(*this, Player, TreeEditGutWire, North);
	TestTrue(TEXT("a fourth wire takes the copy and the younger wire away"), TreeEditGone(Copy) && TreeEditGone(Younger));
	TestEqual(TEXT("and stands alone"), Player.Reserved(), 5.0f, 0.001f);

	// A SAVE KEEPS WHAT IT DEALS MORE, AND THAT A COPY IS ONE.
	if (!TestFalse(TEXT("set-up: the fourth wire stands"), TreeEditGone(Fourth)))
	{
		return false;
	}
	ACataclysmMinion* AnotherCopy = ACataclysmMinion::PlaceSkillTrapCopy(
		Player.Character, Fourth->WhatItCasts(), East * 20.0f, /*Reserve=*/1.0f, /*LifetimeSeconds=*/4.0f);
	if (!TestNotNull(TEXT("set-up: a copy of it"), AnotherCopy))
	{
		return false;
	}
	const FCataclysmSavedMinion Saved = FCataclysmSaveGather::MinionFrom(*Fourth);
	const FCataclysmSavedMinion SavedCopy = FCataclysmSaveGather::MinionFrom(*AnotherCopy);
	Fourth->Destroy();
	AnotherCopy->Destroy();
	const TWeakObjectPtr<ACataclysmMinion> Back = FCataclysmSaveApply::MinionInto(*In.World, Saved, *Player.Character);
	const TWeakObjectPtr<ACataclysmMinion> CopyBack =
		FCataclysmSaveApply::MinionInto(*In.World, SavedCopy, *Player.Character);
	if (!TestTrue(TEXT("both come back from a save"), Back.IsValid() && CopyBack.IsValid()))
	{
		return false;
	}
	TestEqual(TEXT("the wire with its half again"), Back->MadeRoomMorePercent, 50.0f, 0.001f);
	TestFalse(TEXT("and as a placed trap"), Back->bIsATrapCopy);
	TestTrue(TEXT("and the copy as a copy"), CopyBack->bIsATrapCopy);

	// THE GADGETS HOLD TOO MUCH: 8 of 12, and the two traps' 6 taken away leave 4 for a trap of 5.
	ACataclysmMinion* Turret = TreeEditTurret(Player, East * 10.0f);
	if (!TestNotNull(TEXT("set-up: a turret"), Turret))
	{
		return false;
	}
	UCataclysmCommand::HoldReserve(Player.Character, Turret, 8.0f);
	Player.Pool(12.0f, 0.0f);
	TestNull(TEXT("with gadgets holding too much no wire is placed"),
			 ACataclysmMinion::PlaceRowTrap(Player.Character, WireRow, North));
	TestTrue(TEXT("and no trap goes"), !TreeEditGone(Back) && !TreeEditGone(CopyBack));

	// AND WITH CALCULATED CHAOS: there, a trap reserving nothing and dealing no more; with room to be made, the oldest go.
	Player.Holds({OldestGo, {ACataclysmMinion::TrapUnreservedDrainPerSecondStat, 5.0f}});
	const ACataclysmMinion* Unreserved = ACataclysmMinion::PlaceRowTrap(Player.Character, WireRow, North);
	if (!TestNotNull(TEXT("with Calculated Chaos it is placed"), Unreserved))
	{
		return false;
	}
	TestTrue(TEXT("reserving nothing"), Unreserved->bSkillTrapUnreserved);
	TestEqual(TEXT("and dealing no more"), Unreserved->MadeRoomMorePercent, 0.0f);
	TestTrue(TEXT("and no trap went"), !TreeEditGone(Back) && !TreeEditGone(CopyBack));
	Player.Pool(14.0f, 0.0f);
	const ACataclysmMinion* Reserving = ACataclysmMinion::PlaceRowTrap(Player.Character, WireRow, North);
	if (!TestNotNull(TEXT("with 14 the traps can make the room, and one is placed"), Reserving))
	{
		return false;
	}
	TestTrue(TEXT("the oldest going for it"), TreeEditGone(Back));
	TestFalse(TEXT("so it reserves"), Reserving->bSkillTrapUnreserved);
	TestEqual(TEXT("and deals half again"), Reserving->MadeRoomMorePercent, 50.0f, 0.001f);
	return true;
}

CATACLYSM_SABOTEUR_TREE_EDIT_TEST(FCataclysmSaboteurTreeEditFortressMakesRoomTest,
	"Cataclysm.SaboteurTreeEdit.TheOldestTrapsMakeRoomForIronFortresssWholeSetAndOnlyThenDoItsGadgetsMove")
{
	using namespace CataclysmSaboteurTreeEditTest;
	// OVERWHELMING PRESENCE'S ROW, TWO GUT WIRES AND IRON FORTRESS'S SET OF 55. In a pool of 60 the older wire makes the
	// room for the whole set: the younger stays, two Ballistas and three spike traps are placed, and every spike trap's blow
	// is half again what it is without the row, while a Ballista's is its own. In a pool of 54 all the traps together
	// cannot make the room: the two Ballistas move instead and no trap goes.
	const FTreeEditWorld In;
	if (!TestNotNull(TEXT("a world"), In.World))
	{
		return false;
	}
	const CataclysmTestWorld::FScopedCritRoll NeverCritical(100.0f);
	const FTreeEditPlayer Player(In.World, FVector::ZeroVector);
	const FVector East(TreeEditMetre, 0.0f, 0.0f);
	ACataclysmEnemyCharacter* Measure = TreeEditCreature(In.World, East * 40.0f);
	UCataclysmDeployableSkill* Fortress = Player.IsUsable() ? TreeEditDeployable(Player, TreeEditFortress) : nullptr;
	if (!TestTrue(TEXT("set-up: a creature and Iron Fortress's set"), Measure && Fortress))
	{
		return false;
	}
	const auto Uses = [&]() { return Player.System->TryActivateAbility(Fortress->GetCurrentAbilitySpecHandle(), false); };
	const auto MachinesOf = [&](const TCHAR* Type)
	{
		return ACataclysmMinion::DevicesOf(Player.Character).FilterByPredicate(
			[Type](const ACataclysmMinion* Each) { return Each->TypeName == Type; });
	};
	Uses();
	TArray<ACataclysmMinion*> Spikes = MachinesOf(TEXT("SpikeTrap"));
	TArray<ACataclysmMinion*> Ballistas = MachinesOf(TEXT("Ballista"));
	if (!TestTrue(TEXT("set-up: with room the set stands"), Spikes.Num() == 3 && Ballistas.Num() == 2))
	{
		return false;
	}
	const float OneSpike = TreeEditBlowOf(Spikes[0], Measure);
	const float OneBallista = TreeEditBlowOf(Ballistas[0], Measure);
	for (ACataclysmMinion* Each : ACataclysmMinion::DevicesOf(Player.Character))
	{
		Each->Destroy();
	}
	if (!TestTrue(*FString::Printf(TEXT("set-up: a spike trap's blow of %.2f and a Ballista's of %.2f"), OneSpike,
								   OneBallista), OneSpike > 1.0f && OneBallista > 1.0f))
	{
		return false;
	}

	Player.Holds({{ACataclysmMinion::TrapReplacesOldestMorePercentStat, 50.0f}});
	const TWeakObjectPtr<ACataclysmMinion> Older = TreeEditTrap(*this, Player, TreeEditGutWire, East * -20.0f);
	const TWeakObjectPtr<ACataclysmMinion> Younger = TreeEditTrap(*this, Player, TreeEditGutWire, East * -25.0f);
	Player.Pool(60.0f, 0.0f);
	Uses();
	Spikes = MachinesOf(TEXT("SpikeTrap"));
	Ballistas = MachinesOf(TEXT("Ballista"));
	if (!TestTrue(*FString::Printf(TEXT("the set is placed: %d spike traps and %d Ballistas"), Spikes.Num(), Ballistas.Num()),
				  Spikes.Num() == 3 && Ballistas.Num() == 2))
	{
		return false;
	}
	TestTrue(TEXT("the older wire made the room"), TreeEditGone(Older));
	TestFalse(TEXT("and the younger stays"), TreeEditGone(Younger));
	TestEqual(TEXT("the pool is full"), Player.Reserved(), 60.0f, 0.001f);
	for (ACataclysmMinion* Each : Spikes)
	{
		TestEqual(TEXT("each spike trap's blow is half again"), TreeEditBlowOf(Each, Measure), 1.5f * OneSpike, 0.1f);
	}
	TestEqual(TEXT("a Ballista's is its own"), TreeEditBlowOf(Ballistas[0], Measure), OneBallista, 0.1f);

	Player.Pool(94.0f, 0.0f);
	Uses();
	TestEqual(TEXT("where the traps cannot make the room, the two Ballistas move"), Fortress->GadgetsMovedForWantOfRoom, 2);
	TestEqual(TEXT("and no trap goes"), ACataclysmMinion::TrapsStandingOf(Player.Character).Num(), 4);
	return true;
}

CATACLYSM_SABOTEUR_TREE_EDIT_TEST(FCataclysmSaboteurTreeEditTrapsGroundTest,
	"Cataclysm.SaboteurTreeEdit.TheGroundATrapLeavesDealsMoreForEachEarlierTriggerAndForTheTrapsThatMadeRoom")
{
	using namespace CataclysmSaboteurTreeEditTest;
	// A GUT WIRE THAT ALSO LEAVES GROUND (its row given 2 metres of it for 2 seconds at 10%), kept by Reinforced Housing with
	// its 20%: the ground of its second trigger deals 1.2 times what its first's does. And a wire for which old traps made
	// room, 50% more, leaves ground dealing 1.5 times. THE CONTROL is the first trigger's ground.
	const FTreeEditWorld In;
	if (!TestNotNull(TEXT("a world"), In.World))
	{
		return false;
	}
	const FTreeEditPlayer Player(In.World, FVector::ZeroVector);
	const FVector North(0.0f, 30.0f * TreeEditMetre, 0.0f);
	ACataclysmEnemyCharacter* Enemy = TreeEditCreature(In.World, North + FVector(TreeEditMetre, 0.0f, 0.0f));
	FCataclysmWeaponSkill Row;
	if (!TestTrue(TEXT("set-up: a player and a creature"), Player.IsUsable() && Enemy)
		|| !TreeEditTrapRow(*this, TreeEditGutWire, Row))
	{
		return false;
	}
	Row.Params.GroundRadiusCm = 2.0f * TreeEditMetre;
	Row.Params.GroundDuration = 2.0f;
	Row.Params.GroundPercent = 10.0f;
	TArray<FTreeEditRow> Rows = TreeEditReinforcedHousing();
	Rows.Add({ACataclysmMinion::TrapReuseMorePercentStat, 20.0f});
	Player.Holds(Rows);

	// WHAT ONE TRIGGER'S GROUND DEALS A SWEEP, and the ground is taken away, so the next is not merged into it.
	const auto GroundOf = [&](ACataclysmMinion* Trap)
	{
		float Tick = -1.0f;
		if (Trap && Trap->TriggerSkillTrap(Enemy))
		{
			for (TActorIterator<ACataclysmGroundZone> It(In.World); It; ++It)
			{
				if (IsValid(*It) && It->GetOwner() == Player.Character)
				{
					Tick = It->DamagePerTick;
					It->Destroy();
				}
			}
		}
		return Tick;
	};
	ACataclysmMinion* Wire = ACataclysmMinion::PlaceRowTrap(Player.Character, Row, North);
	const float First = GroundOf(Wire);
	if (!TestTrue(*FString::Printf(TEXT("control: the first trigger's ground deals %.2f a sweep"), First), First > 0.0f))
	{
		return false;
	}
	TreeEditPass(In.World, ACataclysmMinion::SkillTrapKeptSeconds);
	TestEqual(TEXT("the second trigger's deals 1.2 times that"), GroundOf(Wire), 1.2f * First, 0.01f * First);

	ACataclysmMinion* Roomy = ACataclysmMinion::PlaceRowTrap(Player.Character, Row, -North);
	if (!TestNotNull(TEXT("set-up: a second wire"), Roomy))
	{
		return false;
	}
	Roomy->MadeRoomMorePercent = 50.0f;
	TestEqual(TEXT("and that of a trap old traps made room for 1.5 times"), GroundOf(Roomy), 1.5f * First, 0.01f * First);
	return true;
}

// ---------------------------------------------------------------------------
// Line 3. Mechanical Familiar: "Your gadgets evade hits with your own evasion chance"
// ---------------------------------------------------------------------------

CATACLYSM_SABOTEUR_TREE_EDIT_TEST(FCataclysmSaboteurTreeEditFamiliarTest,
	"Cataclysm.SaboteurTreeEdit.AGadgetEvadesWithThePlayersEvasionAndItsEvadeIsThePlayersNoMoreThanOnceASecond")
{
	using namespace CataclysmSaboteurTreeEditTest;
	// TWO PLAYERS 200 M APART, each with 40% evasion and a Bolt Turret; the first has a second turret and Mechanical Familiar.
	// A creature throws blows of 10 at them with the evasion roll pinned to 30, which 40% evades and 20% does not. BOTH OF
	// THE FIRST PLAYER'S TURRETS EVADE at one moment and the player's `dodge` event is raised once; half a second later the
	// player evades a blow themselves, which is raised too; and half a second after that the second turret's evade is raised,
	// so the player's own did not start the turrets' second. THE CONTROLS: a blow of area damage, which no player evades
	// without a row of their own, lands on the turret; at 20% the direct one lands on it as well; the second player's turret
	// takes it at 40%; and a trap is no gadget.
	const FTreeEditWorld In;
	if (!TestNotNull(TEXT("a world"), In.World))
	{
		return false;
	}
	const CataclysmTestWorld::FScopedEvasionRoll Roll(30.0f);
	const FVector Away(200.0f * TreeEditMetre, 0.0f, 0.0f);
	const FVector North(0.0f, 5.0f * TreeEditMetre, 0.0f);
	const FTreeEditPlayer Player(In.World, FVector::ZeroVector);
	const FTreeEditPlayer Plain(In.World, Away);
	ACataclysmEnemyCharacter* Thrower = TreeEditCreature(In.World, FVector(3.0f * TreeEditMetre, 0.0f, 0.0f));
	if (!TestNotNull(TEXT("set-up: the evasion roll is pinned"), Roll.Variable)
		|| !TestTrue(TEXT("set-up: two players and a creature"), Player.IsUsable() && Plain.IsUsable() && Thrower))
	{
		return false;
	}
	Player.Holds({{ACataclysmMinion::GadgetsEvadeWithYourEvasionStat, 1.0f}});
	Player.Set(UCataclysmCombatAttributeSet::GetEvasionAttribute(), 40.0f);
	Plain.Set(UCataclysmCombatAttributeSet::GetEvasionAttribute(), 40.0f);
	ACataclysmMinion* First = TreeEditTurret(Player, North);
	ACataclysmMinion* Second = TreeEditTurret(Player, 2.0f * North);
	ACataclysmMinion* Plains = TreeEditTurret(Plain, Away + North);
	const ACataclysmMinion* Wire = TreeEditTrap(*this, Player, TreeEditGutWire, 3.0f * North);
	if (!TestTrue(TEXT("set-up: three turrets and a trap"), First && Second && Plains && Wire))
	{
		return false;
	}

	FTreeEditEventCount Evaded(Player, TEXT("dodge"));
	FTreeEditEventCount PlainEvaded(Plain, TEXT("dodge"));
	TestEqual(TEXT("a roll of 30 is evaded by a turret whose player has 40%"), TreeEditTakenByABlow(Thrower, First), 0.0f);
	TestEqual(TEXT("and the player evaded a hit"), Evaded.Count, 1);
	TestEqual(TEXT("the other turret evades at the same moment"), TreeEditTakenByABlow(Thrower, Second), 0.0f);
	TestEqual(TEXT("which is not counted within a second of the first"), Evaded.Count, 1);

	TreeEditPass(In.World, 0.5f);
	TestEqual(TEXT("half a second later the player evades a blow themselves"), TreeEditTakenByABlow(Thrower, Player.Character),
			  0.0f);
	TestEqual(TEXT("which is counted as ever"), Evaded.Count, 2);
	TreeEditPass(In.World, 0.5f);
	TestEqual(TEXT("and a second after the first turret's evade the other evades again"), TreeEditTakenByABlow(Thrower, Second),
			  0.0f);
	TestEqual(TEXT("which is counted"), Evaded.Count, 3);

	TestTrue(TEXT("control: area damage lands on the turret"), TreeEditTakenByABlow(Thrower, First, /*bArea=*/true) > 0.0f);
	Player.Set(UCataclysmCombatAttributeSet::GetEvasionAttribute(), 20.0f);
	TestTrue(TEXT("control: at 20% the direct blow lands on it"), TreeEditTakenByABlow(Thrower, First) > 0.0f);
	TestTrue(TEXT("control: without Mechanical Familiar it lands at 40%"), TreeEditTakenByABlow(Thrower, Plains) > 0.0f);
	TestTrue(TEXT("neither landed blow is an evade of either player's"), Evaded.Count == 3 && PlainEvaded.Count == 0);
	TestTrue(TEXT("a turret evades as its player, and a trap, which is no gadget, as nobody"),
			 First->PlayerItEvadesAs() == Player.System && Wire->PlayerItEvadesAs() == nullptr);
	return true;
}

// ---------------------------------------------------------------------------
// Line 4. The Army of One: "you also strike the enemy nearest to you ... for 25% of that hit's damage"
// ---------------------------------------------------------------------------

CATACLYSM_SABOTEUR_TREE_EDIT_TEST(FCataclysmSaboteurTreeEditArmyOfOneTest,
	"Cataclysm.SaboteurTreeEdit.AGadgetsHitBringsItsPlayersStrikeForAQuarterOfItOnceASecondForEachGadget")
{
	using namespace CataclysmSaboteurTreeEditTest;
	// A PLAYER WITH THE ARMY OF ONE, an enemy 5 m and one 8 m from them, and 40 m north two Bolt Turrets and a third enemy.
	// EVERYTHING THAT CAN BE A CRITICAL STRIKE IS ONE (a chance of 100 and a roll of 0), so a strike that rolled for one
	// would be more than a quarter. The player also holds a row paying 7 Fervour for a hit they deal and one for a kill, which
	// a strike must not fire. ONE TURRET'S HIT takes a quarter of itself from the nearest enemy and nothing from the next; its
	// second hit at that moment takes nothing; THE OTHER TURRET'S takes its own quarter; and a second later the first's does
	// again. A strike that kills pays nothing. With nobody within 10 m of the player nothing is struck and no wait begins. AND
	// AN ENCHANTMENT'S GADGET, which casts the player's skill, brings a strike as a machine does. THE CONTROLS: a trap going
	// off beside the third enemy brings none, and a blow of the player's own pays the 7.
	const FTreeEditWorld In;
	if (!TestNotNull(TEXT("a world"), In.World))
	{
		return false;
	}
	const CataclysmTestWorld::FScopedCritRoll AlwaysCritical(0.0f);
	const FTreeEditPlayer Player(In.World, FVector::ZeroVector);
	const FVector North(0.0f, 40.0f * TreeEditMetre, 0.0f);
	const FVector South(0.0f, -40.0f * TreeEditMetre, 0.0f);
	const FVector East(3.0f * TreeEditMetre, 0.0f, 0.0f);
	ACataclysmEnemyCharacter* Near = TreeEditCreature(In.World, FVector(5.0f * TreeEditMetre, 0.0f, 0.0f));
	ACataclysmEnemyCharacter* Next = TreeEditCreature(In.World, FVector(-8.0f * TreeEditMetre, 0.0f, 0.0f));
	ACataclysmEnemyCharacter* Theirs = TreeEditCreature(In.World, North + East);
	ACataclysmEnemyCharacter* Southern = TreeEditCreature(In.World, South + East);
	if (!TestTrue(TEXT("set-up: a player and four creatures"), Player.IsUsable() && Near && Next && Theirs && Southern))
	{
		return false;
	}
	// THE WHIP FIRST, whose Heavy skill the enchantment's gadget casts below: a weapon's figures would replace these.
	Player.Slots->SetDamageType(TEXT("Demonic"));
	Player.Slots->EquipWeaponType(TEXT("Whip"));
	Player.Set(UCataclysmCombatAttributeSet::GetAttackDamageAttribute(), 100.0f);
	Player.Set(UCataclysmCombatAttributeSet::GetCritChanceAttribute(), 100.0f);
	Player.Pool(200.0f, 0.0f);
	Player.Holds({{ACataclysmMinion::StrikeWithGadgetsPercentStat, 25.0f},
				  {UCataclysmAbilitySystemComponent::SkillSlotIsAGadgetStat, 1.0f, ECataclysmStatBucket::Flat,
				   TEXT("Slot.Heavy")}});
	Player.Acts({TreeEditFervourOn(TEXT("hit_dealt"), 7.0f), TreeEditFervourOn(TEXT("kill"), 7.0f)});
	ACataclysmMinion* First = TreeEditTurret(Player, North);
	ACataclysmMinion* Second = TreeEditTurret(Player, North - East);
	ACataclysmMinion* Wire = TreeEditTrap(*this, Player, TreeEditGutWire, North + East);
	if (!TestTrue(TEXT("set-up: two turrets and a trap"), First && Second && Wire))
	{
		return false;
	}

	const float Blow = TreeEditBlowOf(First, Theirs);
	if (!TestTrue(*FString::Printf(TEXT("set-up: the turret's hit takes %.2f"), Blow), Blow > 0.0f))
	{
		return false;
	}
	TestEqual(TEXT("the enemy nearest to the player loses a quarter of it"), TreeEditTakenFrom(Near), 0.25f * Blow,
			  0.001f * Blow);
	TestEqual(TEXT("and the next one nothing"), TreeEditTakenFrom(Next), 0.0f);
	TreeEditBlowOf(First, Theirs);
	TestEqual(TEXT("the same turret's next hit within the second brings nothing"), TreeEditTakenFrom(Near), 0.25f * Blow,
			  0.001f * Blow);
	TreeEditBlowOf(Second, Theirs);
	TestEqual(TEXT("and the other turret's brings its own quarter"), TreeEditTakenFrom(Near), 0.5f * Blow, 0.001f * Blow);
	TreeEditPass(In.World, ACataclysmMinion::StrikeWithGadgetsEverySeconds);
	TreeEditBlowOf(First, Theirs);
	TestEqual(TEXT("and a second later the first turret's does again"), TreeEditTakenFrom(Near), 0.75f * Blow,
			  0.001f * Blow);
	TestEqual(TEXT("no strike was a hit the player's rows answer"), Player.Fervour(), 0.0f);

	// A STRIKE THAT KILLS: the nearest enemy is left with less than a strike takes.
	Near->GetAbilitySystemComponent()->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetHealthAttribute(), 1.0f);
	TreeEditPass(In.World, ACataclysmMinion::StrikeWithGadgetsEverySeconds);
	TreeEditBlowOf(First, Theirs);
	TestTrue(TEXT("a strike may kill"), UCataclysmSkillEffects::IsDead(Near));
	TestEqual(TEXT("and the kill fires no row of the player's"), Player.Fervour(), 0.0f);

	// NOBODY WITHIN 10 METRES: nothing is struck, and the turret's next hit is answered at once when somebody is.
	Next->SetActorLocation(FVector(-15.0f * TreeEditMetre, 0.0f, 0.0f));
	TreeEditPass(In.World, ACataclysmMinion::StrikeWithGadgetsEverySeconds);
	TreeEditBlowOf(First, Theirs);
	TestEqual(TEXT("with nobody within 10 metres nothing is struck"), TreeEditTakenFrom(Next), 0.0f);
	Next->SetActorLocation(FVector(-8.0f * TreeEditMetre, 0.0f, 0.0f));
	TreeEditBlowOf(First, Theirs);
	TestEqual(TEXT("and no wait had begun"), TreeEditTakenFrom(Next), 0.25f * Blow, 0.001f * Blow);

	// CONTROL: A TRAP IS NO GADGET.
	TreeEditPass(In.World, ACataclysmMinion::StrikeWithGadgetsEverySeconds);
	const float ByStrikes = TreeEditTakenFrom(Next);
	TestTrue(TEXT("control: the trap's blow lands"), TreeEditTrapBlowOf(Wire, Theirs) > 0.0f);
	TestEqual(TEXT("control: and brings no strike"), TreeEditTakenFrom(Next), ByStrikes);

	// AND AN ENCHANTMENT'S GADGET, whose hits are blows of the player's skill cast from it.
	ACataclysmMinion* Casting = ACataclysmMinion::PlaceSkillGadget(Player.Character, ECataclysmAbilitySlot::Heavy, South);
	if (!TestNotNull(TEXT("set-up: a gadget casting the whip's Heavy skill"), Casting))
	{
		return false;
	}
	Player.Acts({});
	TreeEditStep(Casting);
	const float Cast = TreeEditTakenFrom(Southern);
	if (TestTrue(*FString::Printf(TEXT("set-up: its cast takes %.2f"), Cast), Cast > 0.0f))
	{
		// THE WHIP'S 10% MORE TO HEALTH IS NOT IN IT: a slashing weapon's bonus belongs to the blow that reaches the health,
		// and the player's strike carries no weapon's. A turret's hit above has none.
		const float Hit = Cast / (1.0f + UCataclysmDamageCalculation::SubtypeBonus / 100.0f);
		TestEqual(TEXT("a quarter of the hit is struck too"), TreeEditTakenFrom(Next) - ByStrikes, 0.25f * Hit, 0.001f * Hit);
	}

	// CONTROL: the row that no strike fired is fired by a blow of the player's own.
	Player.Acts({TreeEditFervourOn(TEXT("hit_dealt"), 7.0f)});
	const float Held = Player.Fervour();
	TreeEditTakenByABlow(Player.Character, Next);
	TestEqual(TEXT("control: a hit of the player's own pays the row"), Player.Fervour() - Held, 7.0f, 0.001f);
	return true;
}

// ---------------------------------------------------------------------------
// Line 22. Field Engineer: "You can use a skill that places a gadget while you are using another skill"
// ---------------------------------------------------------------------------

CATACLYSM_SABOTEUR_TREE_EDIT_TEST(FCataclysmSaboteurTreeEditGadgetDuringASkillTest,
	"Cataclysm.SaboteurTreeEdit.AFieldEngineerPlacesAGadgetDuringAnotherSkillAndItsOwnSwingStillKeepsItWaiting")
{
	using namespace CataclysmSaboteurTreeEditTest;
	// TWO PLAYERS 200 M APART AT TWO ATTACKS A SECOND, the second with the flag. Each holds three skills with no cooldown: a
	// strike on the Heavy key whose use takes four swings, 2 seconds, with its blow a second late; a Bolt Turret on the
	// Special key, whose use takes one, half a second; and a strike on the Ultimate key. THE HEAVY KEY IS TAPPED AND THEN
	// THE TURRET'S, inside the Heavy's swing. THEN, WITH THE FLAG: the Ultimate waits for the Heavy's swing, which the
	// turret's shorter one has neither replaced nor cut short; and the turret's key places a second turret once the first
	// one's swing is over, and none inside it. A THIRD PLAYER WITH THE FLAG places one during a channel, past its swing.
	const FTreeEditWorld In;
	if (!TestNotNull(TEXT("a world"), In.World))
	{
		return false;
	}
	const TCHAR* const AStrike = TEXT("Radius=2; Angle=90");
	const TCHAR* const ATurret = TEXT("Duration=600; Minions=BoltTurret:1");
	const TCHAR* const Placing = TEXT("Type.Deployable, Type.Minion");
	const FTreeEditRow Flag{UCataclysmAbilitySystemComponent::GadgetSkillsNeverWaitStat, 1.0f};
	const auto TurretsOf = [](const FTreeEditPlayer& Player)
	{ return UCataclysmCommand::ThingsCommandedBy(Player.Character).Num(); };
	for (const bool bHeld : {false, true})
	{
		const FTreeEditPlayer Player(In.World, FVector(bHeld ? 200.0f * TreeEditMetre : 0.0f, 0.0f, 0.0f));
		if (!TestTrue(TEXT("set-up: a possessed player with its parts"), Player.IsUsable()))
		{
			return false;
		}
		Player.System->ClearAllAbilities();
		Player.Set(UCataclysmCombatAttributeSet::GetAttackSpeedAttribute(), 2.0f);
		TArray<FTreeEditRow> Rows;
		Rows.Add({UCataclysmSkillTemplate::BlowDelaySecondsStat, 1.0f, ECataclysmStatBucket::Flat, TEXT("Type.Melee")});
		if (bHeld)
		{
			Rows.Add(Flag);
		}
		Player.Holds(Rows);
		UCataclysmStrikeSkill* Heavy =
			TreeEditSkill<UCataclysmStrikeSkill>(Player, ECataclysmAbilitySlot::Heavy, AStrike, TEXT("Type.Melee"));
		UCataclysmDeployableSkill* Turret =
			TreeEditSkill<UCataclysmDeployableSkill>(Player, ECataclysmAbilitySlot::Special, ATurret, Placing);
		UCataclysmStrikeSkill* Ultimate =
			TreeEditSkill<UCataclysmStrikeSkill>(Player, ECataclysmAbilitySlot::Ultimate, AStrike, TEXT("Type.Melee"));
		if (!TestTrue(TEXT("set-up: two strikes and a turret"), Heavy && Turret && Ultimate))
		{
			return false;
		}
		Heavy->UseTimeOverride = 4.0f;
		Turret->UseTimeOverride = 1.0f;
		if (!TestEqual(TEXT("set-up: the Heavy's use takes 2 seconds"), Heavy->SecondsOfTheWholeSwing(), 2.0f, 0.001f)
			|| !TestEqual(TEXT("set-up: and the turret's half a second"), Turret->SecondsOfTheWholeSwing(), 0.5f, 0.001f))
		{
			return false;
		}

		TreeEditTap(Player, ECataclysmAbilitySlot::Heavy);
		if (!TestTrue(TEXT("set-up: the strike is under way with its blow still to land"),
					  Heavy->IsActive() && Heavy->IsWaitingForTheSwingToConnect()))
		{
			return false;
		}
		TreeEditTap(Player, ECataclysmAbilitySlot::Special);
		TestTrue(TEXT("the strike goes on, with the flag and without it"),
				 Heavy->IsActive() && Heavy->IsWaitingForTheSwingToConnect());
		if (!bHeld)
		{
			TestEqual(TEXT("control: without the flag no turret is placed during the strike"), TurretsOf(Player), 0);
			TestTrue(TEXT("control: and its press is saved"),
					 Player.System->SavedPressHandle() == Turret->GetCurrentAbilitySpecHandle());
			continue;
		}
		TestEqual(TEXT("with it the turret is placed at once"), TurretsOf(Player), 1);
		TestFalse(TEXT("and no press is saved"), Player.System->HasASavedPress());

		TreeEditTap(Player, ECataclysmAbilitySlot::Ultimate);
		TestTrue(TEXT("a skill that places no gadget still waits"),
				 Player.System->SavedPressHandle() == Ultimate->GetCurrentAbilitySpecHandle());
		TreeEditPass(In.World, 1.0f);
		Player.System->ProcessAbilityInput();
		TestTrue(TEXT("and a second on, past the turret's own swing, it waits for the strike's 2 seconds"),
				 Player.System->SavedPressHandle() == Ultimate->GetCurrentAbilitySpecHandle());
		TreeEditTap(Player, ECataclysmAbilitySlot::Special);
		TestEqual(TEXT("the turret's key places a second one there"), TurretsOf(Player), 2);
		TreeEditTap(Player, ECataclysmAbilitySlot::Special);
		TestEqual(TEXT("and none inside its own swing, for this skill has no cooldown"), TurretsOf(Player), 2);
		TestTrue(TEXT("that press is saved instead"),
				 Player.System->SavedPressHandle() == Turret->GetCurrentAbilitySpecHandle());
	}

	const FTreeEditPlayer Spinner(In.World, FVector(0.0f, 200.0f * TreeEditMetre, 0.0f));
	if (!TestTrue(TEXT("set-up: a third player"), Spinner.IsUsable()))
	{
		return false;
	}
	Spinner.System->ClearAllAbilities();
	Spinner.Set(UCataclysmCombatAttributeSet::GetAttackSpeedAttribute(), 2.0f);
	Spinner.Holds({Flag});
	const UCataclysmStrikeSkill* Spin = TreeEditSkill<UCataclysmStrikeSkill>(
		Spinner, ECataclysmAbilitySlot::Heavy,
		TEXT("Radius=3.5; Angle=360; Duration=3; Interval=0.5; FinalHitPercent=300"), TEXT("Type.Melee, Type.Channel"));
	if (!TestTrue(TEXT("set-up: a channelled spin and a turret"),
				  Spin && TreeEditSkill<UCataclysmDeployableSkill>(Spinner, ECataclysmAbilitySlot::Special, ATurret, Placing)))
	{
		return false;
	}
	Spinner.System->AbilityInputTagPressed(CataclysmAbilitySlots::Tag(ECataclysmAbilitySlot::Heavy));
	Spinner.System->ProcessAbilityInput();
	TreeEditPass(In.World, 1.5f);
	if (!TestTrue(TEXT("set-up: the spin still runs, past its swing"), Spin->IsActive()))
	{
		return false;
	}
	TreeEditTap(Spinner, ECataclysmAbilitySlot::Special);
	TestEqual(TEXT("a turret is placed during a channel too"), TurretsOf(Spinner), 1);
	TestTrue(TEXT("and the channel goes on"), Spin->IsActive());
	return true;
}

CATACLYSM_SABOTEUR_TREE_EDIT_TEST(FCataclysmSaboteurTreeEditFortressDuringASkillTest,
	"Cataclysm.SaboteurTreeEdit.AFieldEngineerPlacesIronFortressDuringAnotherSkillAndAnybodyElsesWaits")
{
	using namespace CataclysmSaboteurTreeEditTest;
	// EVERY ULTIMATE WAITS FOR A RUNNING SKILL, AND A FIELD ENGINEER'S GADGETS WAIT FOR NONE: Iron Fortress is both, and the
	// node wins, by the coordinating session's ruling of 2026-12-22. TWO PLAYERS 200 M APART, the second with the flag, each
	// in the middle of a channel, press an Ultimate that places Iron Fortress's set. CONTROL: without the flag it waits.
	const FTreeEditWorld In;
	if (!TestNotNull(TEXT("a world"), In.World))
	{
		return false;
	}
	for (const bool bHeld : {false, true})
	{
		const FTreeEditPlayer Player(In.World, FVector(bHeld ? 200.0f * TreeEditMetre : 0.0f, 0.0f, 0.0f));
		if (!TestTrue(TEXT("set-up: a possessed player with its parts"), Player.IsUsable()))
		{
			return false;
		}
		Player.System->ClearAllAbilities();
		Player.Set(UCataclysmCombatAttributeSet::GetAttackSpeedAttribute(), 2.0f);
		if (bHeld)
		{
			Player.Holds({{UCataclysmAbilitySystemComponent::GadgetSkillsNeverWaitStat, 1.0f}});
		}
		const UCataclysmStrikeSkill* Spin = TreeEditSkill<UCataclysmStrikeSkill>(
			Player, ECataclysmAbilitySlot::Heavy,
			TEXT("Radius=3.5; Angle=360; Duration=3; Interval=0.5; FinalHitPercent=300"), TEXT("Type.Melee, Type.Channel"));
		const UCataclysmDeployableSkill* Fortress = TreeEditSkill<UCataclysmDeployableSkill>(
			Player, ECataclysmAbilitySlot::Ultimate, TreeEditFortress, TEXT("Type.Deployable, Type.Minion"));
		if (!TestTrue(TEXT("set-up: a channelled spin and Iron Fortress's set"), Spin && Fortress))
		{
			return false;
		}
		Player.System->AbilityInputTagPressed(CataclysmAbilitySlots::Tag(ECataclysmAbilitySlot::Heavy));
		Player.System->ProcessAbilityInput();
		TreeEditPass(In.World, 1.0f);
		if (!TestTrue(TEXT("set-up: the spin runs"), Spin->IsActive()))
		{
			return false;
		}
		TreeEditTap(Player, ECataclysmAbilitySlot::Ultimate);
		TestEqual(bHeld ? TEXT("A FIELD ENGINEER'S SET OF FIVE STANDS AT ONCE") : TEXT("control: anybody else's waits"),
				  ACataclysmMinion::DevicesOf(Player.Character).Num(), bHeld ? 5 : 0);
		TestTrue(TEXT("and the spin goes on"), Spin->IsActive());
	}
	return true;
}

// ---------------------------------------------------------------------------
// Line 23. Combat Engineer: "Your gadgets' shots pass through walls"
// ---------------------------------------------------------------------------

CATACLYSM_SABOTEUR_TREE_EDIT_TEST(FCataclysmSaboteurTreeEditShotsThroughWallsTest,
	"Cataclysm.SaboteurTreeEdit.EveryShotOfAGadgetPassesThroughWallsForACombatEngineerAndTheirOwnDoNot")
{
	using namespace CataclysmSaboteurTreeEditTest;
	// TWO PLAYERS 200 M APART HOLD A WAR CROSSBOW, whose Heavy skill is one bolt flying 14 metres, with that slot made a
	// gadget; the second holds Combat Engineer's flag as well. THREE LANES 20 M APART, EACH WITH A WALL 3 M EAST OF WHAT
	// SHOOTS AND AN ENEMY 6 M EAST OF IT: the player's own, a Bolt Turret's and the enchantment's gadget's. The turret fires
	// its own bolt and then one of its player's, as the Effigy's enchantment makes a machine do; the gadget casts the Heavy
	// skill. THE CONTROL IS THE PLAYER'S OWN SHOT OF THAT SKILL, which the wall stops with the flag too. Last, what one of
	// the turret's bolts would split into.
	const FTreeEditWorld In;
	if (!TestNotNull(TEXT("a world"), In.World))
	{
		return false;
	}
	const CataclysmTestWorld::FScopedCritRoll NeverCritical(100.0f);
	const FVector Lane(0.0f, 20.0f * TreeEditMetre, 0.0f);
	const FVector East(TreeEditMetre, 0.0f, 0.0f);
	for (const bool bHeld : {false, true})
	{
		const TCHAR* const Who = bHeld ? TEXT("with the flag") : TEXT("without it");
		const FVector Home(bHeld ? 200.0f * TreeEditMetre : 0.0f, 0.0f, 0.0f);
		const FTreeEditPlayer Player(In.World, Home);
		if (!TestTrue(TEXT("set-up: a possessed player with its parts"), Player.IsUsable()))
		{
			return false;
		}
		Player.Slots->SetDamageType(TEXT("War"));
		Player.Slots->EquipWeaponType(TEXT("Crossbow"));
		Player.Set(UCataclysmCombatAttributeSet::GetAttackDamageAttribute(), 100.0f);
		Player.Pool(200.0f, 0.0f);
		TArray<FTreeEditRow> Rows;
		Rows.Add({UCataclysmAbilitySystemComponent::SkillSlotIsAGadgetStat, 1.0f, ECataclysmStatBucket::Flat,
				  TEXT("Slot.Heavy")});
		if (bHeld)
		{
			Rows.Add({ACataclysmMinion::GadgetShotsPassThroughWallsStat, 1.0f, ECataclysmStatBucket::Flat,
					  TEXT("Type.Gadget")});
		}
		Player.Holds(Rows);

		ACataclysmEnemyCharacter* Behind[3] = {};
		for (int32 Index = 0; Index < 3; ++Index)
		{
			const FVector From = Home + Lane * Index;
			Behind[Index] = TreeEditCreature(In.World, From + East * 6.0f);
			if (!TestTrue(TEXT("set-up: a wall and an enemy behind it"),
						  Behind[Index] && TreeEditWall(In.World, From + East * 3.0f)))
			{
				return false;
			}
		}
		ACataclysmMinion* Turret = TreeEditTurret(Player, Home + Lane);
		ACataclysmMinion* Casting =
			ACataclysmMinion::PlaceSkillGadget(Player.Character, ECataclysmAbilitySlot::Heavy, Home + Lane * 2.0f);
		const UCataclysmSkillTemplate* Bolt = nullptr;
		for (const FGameplayAbilitySpec& Each : Player.System->GetActivatableAbilities())
		{
			if (Each.GetDynamicSpecSourceTags().HasTagExact(CataclysmAbilitySlots::Tag(ECataclysmAbilitySlot::Heavy)))
			{
				Bolt = Cast<UCataclysmSkillTemplate>(Each.GetPrimaryInstance());
			}
		}
		if (!TestTrue(TEXT("set-up: a turret, a gadget of the Heavy slot and the crossbow's Heavy skill"),
					  Turret && Casting && Bolt))
		{
			return false;
		}

		Turret->AttackChosenByItsBrain(Behind[1]);
		const FTreeEditFlight Own(In.World);
		TestEqual(*FString::Printf(TEXT("set-up: %s the turret fires one bolt"), Who), Own.Flew, 1);
		TestEqual(*FString::Printf(TEXT("%s, the turret's bolts a wall stops"), Who), Own.Stopped, bHeld ? 0 : 1);
		const float ByItsBolt = TreeEditTakenFrom(Behind[1]);
		TestEqual(*FString::Printf(TEXT("%s, whether the turret's bolt reaches the enemy"), Who), ByItsBolt > 0.0f, bHeld);

		TestNotNull(*FString::Printf(TEXT("set-up: %s the turret looses a bolt of its player's"), Who),
					Turret->LooseAWeaponBoltAt(Behind[1], 100.0f));
		const FTreeEditFlight Loosed(In.World);
		TestEqual(*FString::Printf(TEXT("%s, the player's bolts loosed by the turret that a wall stops"), Who),
				  Loosed.Stopped, bHeld ? 0 : 1);
		TestEqual(*FString::Printf(TEXT("%s, whether that bolt reaches the enemy"), Who),
				  TreeEditTakenFrom(Behind[1]) > ByItsBolt, bHeld);

		TreeEditStep(Casting);
		const FTreeEditFlight Cast(In.World);
		TestTrue(*FString::Printf(TEXT("set-up: %s the gadget casts, and its skill fires"), Who),
				 Casting->SkillGadgetCastsMade == 1 && Cast.Flew > 0);
		TestEqual(*FString::Printf(TEXT("%s, the bolts of the gadget's cast a wall stops"), Who), Cast.Stopped,
				  bHeld ? 0 : Cast.Flew);
		TestEqual(*FString::Printf(TEXT("%s, whether the gadget's cast reaches the enemy"), Who),
				  TreeEditTakenFrom(Behind[2]) > 0.0f, bHeld);

		const auto OwnShot = [&]()
		{
			return ACataclysmProjectile::Fire(Player.Character, Home, Home + East * 14.0f, 50.0f, 3000.0f, /*InPierce=*/0,
											  /*bInReturns=*/false, 100.0f, Bolt->SkillTags, /*bInBurns=*/false, nullptr,
											  0.0f, -1.0f, -1.0f, Bolt);
		};
		if (!TestNotNull(TEXT("set-up: the player's own shot of the same skill"), OwnShot()))
		{
			return false;
		}
		const FTreeEditFlight Players(In.World);
		TestEqual(*FString::Printf(TEXT("control: %s a wall stops the player's own shot"), Who), Players.Stopped, 1);
		TestEqual(*FString::Printf(TEXT("control: %s it does not reach the enemy"), Who), TreeEditTakenFrom(Behind[0]), 0.0f);

		// AND WHAT A GADGET'S SHOT SPLITS INTO PASSES AS IT DOES. Neither of these two is flown.
		ACataclysmProjectile* const Parent = Turret->LooseAWeaponBoltAt(Behind[1], 100.0f);
		ACataclysmProjectile* const Split = OwnShot();
		if (!TestTrue(TEXT("set-up: a bolt loosed by the turret and one to split from it"), Parent && Split))
		{
			return false;
		}
		Split->BeginsAsASplitOf(*Parent);
		TestEqual(*FString::Printf(TEXT("%s, whether a split of the turret's bolt passes through walls"), Who),
				  Split->bPassesThroughWalls, bHeld);
		Parent->Destroy();
		Split->Destroy();
	}
	return true;
}

// ---------------------------------------------------------------------------
// Line 24. Trapsmith: no skill that places or leaves a trap slows, and what counts as placing one
// ---------------------------------------------------------------------------

CATACLYSM_SABOTEUR_TREE_EDIT_TEST(FCataclysmSaboteurTreeEditTrapsDoNotSlowTest,
	"Cataclysm.SaboteurTreeEdit.NoSkillThatPlacesOrLeavesATrapSlowsItsUserAndEachWouldWithoutItsTrap")
{
	using namespace CataclysmSaboteurTreeEditTest;
	// EACH OF THE SIX THAT SLOWED UNTIL 2026-12-21, as the generated table states it: whether a use of it slows, and THE
	// CONTROL, the same skill with its trap taken off its row. THEN ONE USED: Gut Wire places its wire and the player is not
	// slowed, and a plain strike used after it does slow them.
	const FTreeEditWorld In;
	if (!TestNotNull(TEXT("a world"), In.World))
	{
		return false;
	}
	const FTreeEditPlayer Player(In.World, FVector::ZeroVector);
	if (!TestTrue(TEXT("set-up: a possessed player with its parts"), Player.IsUsable()))
	{
		return false;
	}
	const auto Granted = [&](const TCHAR* RowName) -> UCataclysmSkillTemplate*
	{
		Player.System->ClearAllAbilities();
		FCataclysmWeaponSkill Row;
		if (!UCataclysmWeaponSkills::SkillOfRow(UCataclysmWeaponSkills::LoadGeneratedTable(), FName(RowName), Row))
		{
			return nullptr;
		}
		const FGameplayAbilitySpecHandle Handle = Player.System->GiveAbilityInSlot(
			UCataclysmWeaponSkills::TemplateFor(Row.Shape), Row.Slot, /*Level=*/100, Player.Character);
		FGameplayAbilitySpec* Spec = Handle.IsValid() ? Player.System->FindAbilitySpecFromHandle(Handle) : nullptr;
		UCataclysmSkillTemplate* Skill = Spec ? Cast<UCataclysmSkillTemplate>(Spec->GetPrimaryInstance()) : nullptr;
		if (Skill)
		{
			UCataclysmWeaponSkills::StampOnto(*Skill, Row);
		}
		return Skill;
	};
	for (const TCHAR* const RowName : {TreeEditGutWire, TEXT("War_Spear_Heavy"), TEXT("War_2H_Crossbow_Special"),
									   TreeEditProximityMine, TEXT("War_Whip_Special"), TreeEditArtilleryBarrage})
	{
		UCataclysmSkillTemplate* Skill = Granted(RowName);
		if (!TestNotNull(*FString::Printf(TEXT("set-up: %s of the generated table"), RowName), Skill))
		{
			return false;
		}
		TestFalse(*FString::Printf(TEXT("%s does not slow its user"), RowName), Skill->SlowsWhileInUse());
		Skill->Params.bPlacesTrap = false;
		Skill->Params.bLeavesTrapAtDeparture = false;
		Skill->Params.bLeavesTrapWhereItLands = false;
		Skill->Params.LeavesTrapsInARing = 0;
		TestTrue(*FString::Printf(TEXT("control: %s without its trap does"), RowName), Skill->SlowsWhileInUse());
	}

	UCataclysmSkillTemplate* Wire = Granted(TreeEditGutWire);
	UCataclysmStrikeSkill* Strike = TreeEditSkill<UCataclysmStrikeSkill>(
		Player, ECataclysmAbilitySlot::Special, TEXT("Radius=2; Angle=90"), TEXT("Type.Melee"));
	if (!TestTrue(TEXT("set-up: Gut Wire and a plain strike"), Wire && Strike)
		|| !TestTrue(TEXT("set-up: Gut Wire is used"),
					 Player.System->TryActivateAbility(Wire->GetCurrentAbilitySpecHandle(), false))
		|| !TestEqual(TEXT("set-up: and its wire stands"), TreeEditTraps(Player, /*bCopies=*/false).Num(), 1))
	{
		return false;
	}
	TestFalse(TEXT("placing it does not slow the player"), Player.System->IsSlowedBySkillUse());
	Player.System->TryActivateAbility(Strike->GetCurrentAbilitySpecHandle(), false);
	TestTrue(TEXT("control: a plain strike does"), Player.System->IsSlowedBySkillUse());
	return true;
}

CATACLYSM_SABOTEUR_TREE_EDIT_TEST(FCataclysmSaboteurTreeEditSpikeTrapsPlacedTest,
	"Cataclysm.SaboteurTreeEdit.EachSpikeTrapOfIronFortressIsAPlacedTrapAndEachBallistaAPlacedGadget")
{
	using namespace CataclysmSaboteurTreeEditTest;
	// IRON FORTRESS'S SET, two Ballistas and three spike traps, placed once in a pool of 200. Each of the five raises the
	// event of a placed device; each spike trap that of a placed trap and each Ballista that of a placed gadget. A ROW
	// PAYING 1 FERVOUR ON A PLACED TRAP is paid three times.
	const FTreeEditWorld In;
	if (!TestNotNull(TEXT("a world"), In.World))
	{
		return false;
	}
	const FTreeEditPlayer Player(In.World, FVector::ZeroVector);
	UCataclysmDeployableSkill* Fortress = Player.IsUsable() ? TreeEditDeployable(Player, TreeEditFortress) : nullptr;
	if (!TestNotNull(TEXT("set-up: Iron Fortress's set"), Fortress))
	{
		return false;
	}
	Player.Acts({TreeEditFervourOn(TEXT("trap_placed"), 1.0f)});
	FTreeEditEventCount Traps(Player, TEXT("trap_placed"));
	FTreeEditEventCount Gadgets(Player, TEXT("gadget_placed"));
	FTreeEditEventCount Devices(Player, TEXT("device_placed"));
	if (!TestTrue(TEXT("set-up: it is used"),
				  Player.System->TryActivateAbility(Fortress->GetCurrentAbilitySpecHandle(), false)))
	{
		return false;
	}
	TestEqual(TEXT("three traps are placed"), Traps.Count, 3);
	TestEqual(TEXT("and two gadgets"), Gadgets.Count, 2);
	TestEqual(TEXT("five devices in all"), Devices.Count, 5);
	TestEqual(TEXT("a row on a placed trap is paid for each spike trap"), Player.Fervour(), 3.0f, 0.001f);
	return true;
}

// ---------------------------------------------------------------------------
// Lines 18 and 19. Volatile Mixture's burning patch, and Death Ground's longer damage over time on a trap's ground
// ---------------------------------------------------------------------------

CATACLYSM_SABOTEUR_TREE_EDIT_TEST(FCataclysmSaboteurTreeEditBurningPatchTest,
	"Cataclysm.SaboteurTreeEdit.EachTrapThatGoesOffLeavesABurningPatchAsWideAsItsStrikeAndASpikeTrapLeavesNone")
{
	using namespace CataclysmSaboteurTreeEditTest;
	// FOUR TRAPS, each set off by an enemy a metre from it, without the row (THE CONTROL: no ground) and with it: one patch
	// for 2 seconds, dealing a tenth of the trap's blow a second. PROXIMITY MINE'S is as wide as its blast, 3 metres, and
	// GUT WIRE'S, which strikes 1 metre, the 1.5 metres of every zone a row gives; both lie under the enemy. SNARE LINE hauls
	// its enemy to the trap, so its patch of 4 metres lies there. BOLT TRAP fires a bolt: 1.5 metres, under the enemy. THEN
	// what leaves none: Iron Fortress's spike trap, and a trap whose skill burns the ground itself keeps that ground alone.
	const FTreeEditWorld In;
	const CataclysmTestWorld::FScopedCritRoll NeverCritical(100.0f);
	if (!TestNotNull(TEXT("a world"), In.World)
		|| !TestNotNull(TEXT("set-up: the critical strike roll is pinned at 100"), NeverCritical.Variable))
	{
		return false;
	}
	const FTreeEditPlayer Player(In.World, FVector::ZeroVector);
	if (!TestTrue(TEXT("set-up: a possessed player with its parts"), Player.IsUsable()))
	{
		return false;
	}
	struct FPatch
	{
		int32 Zones = 0;
		FVector At = FVector::ZeroVector;
		float RadiusCm = 0.0f;
		float Seconds = 0.0f;
		float ASweep = 0.0f;
	};
	// WHAT GROUND OF THE PLAYER'S LIES THERE NOW, taken away once it is read, so the next is not merged into it.
	const auto Patches = [&]()
	{
		FPatch Read;
		for (TActorIterator<ACataclysmGroundZone> It(In.World); It; ++It)
		{
			if (IsValid(*It) && It->GetOwner() == Player.Character)
			{
				++Read.Zones;
				Read.At = It->GetActorLocation();
				Read.RadiusCm = It->RadiusCm;
				Read.Seconds = It->GetLifeSpan();
				Read.ASweep = It->DamagePerTick;
				It->Destroy();
			}
		}
		return Read;
	};
	const FTreeEditRow PatchRow{UCataclysmSkillTemplate::TrapBurningPatchSecondsStat, 2.0f};

	struct FCase
	{
		const TCHAR* RowName;
		float RadiusCm;
		bool bAtTheTrap;
		/** Whether its blow lands as it goes off, so it can be measured beside the patch. */
		bool bStrikesAtOnce;
	};
	const FCase Cases[] = {{TreeEditProximityMine, 300.0f, false, true},
						   {TreeEditGutWire, 150.0f, false, true},
						   {TEXT("War_Whip_Special"), 400.0f, true, true},
						   {TEXT("War_2H_Crossbow_Special"), 150.0f, false, false}};
	float EastOf = 0.0f;
	for (const FCase& Each : Cases)
	{
		EastOf += 40.0f * TreeEditMetre;
		const FVector TrapAt(EastOf, 0.0f, 0.0f);
		const FVector EnemyAt = TrapAt + FVector(TreeEditMetre, 0.0f, 0.0f);
		ACataclysmEnemyCharacter* Enemy = TreeEditCreature(In.World, EnemyAt);
		if (!TestNotNull(TEXT("set-up: a creature"), Enemy))
		{
			return false;
		}
		Player.Holds({});
		const float Blow = TreeEditTrapBlowOf(TreeEditTrap(*this, Player, Each.RowName, TrapAt), Enemy);
		TestEqual(*FString::Printf(TEXT("control: %s leaves no ground without the row"), Each.RowName), Patches().Zones, 0);
		if (Each.bStrikesAtOnce && !TestTrue(*FString::Printf(TEXT("set-up: %s takes %.2f"), Each.RowName, Blow), Blow > 1.0f))
		{
			return false;
		}
		Enemy->SetActorLocation(EnemyAt);

		Player.Holds({PatchRow});
		TreeEditTrapBlowOf(TreeEditTrap(*this, Player, Each.RowName, TrapAt), Enemy);
		const FPatch Left = Patches();
		if (!TestEqual(*FString::Printf(TEXT("%s leaves one patch"), Each.RowName), Left.Zones, 1))
		{
			continue;
		}
		TestEqual(*FString::Printf(TEXT("%s: how wide it is"), Each.RowName), Left.RadiusCm, Each.RadiusCm, 0.1f);
		TestEqual(*FString::Printf(TEXT("%s: how far from where it should lie"), Each.RowName),
				  static_cast<float>(FVector::Dist2D(Left.At, Each.bAtTheTrap ? TrapAt : EnemyAt)), 0.0f, 1.0f);
		TestEqual(*FString::Printf(TEXT("%s: how long it stays"), Each.RowName), Left.Seconds, 2.0f, 0.01f);
		if (Each.bStrikesAtOnce)
		{
			TestEqual(*FString::Printf(TEXT("%s: a tenth of its blow a second"), Each.RowName), Left.ASweep, 0.1f * Blow,
					  0.01f * Blow);
		}
	}

	// A SPIKE TRAP STRIKES BY A CLOCK AND IS NEVER SET OFF.
	const FVector Far(0.0f, 60.0f * TreeEditMetre, 0.0f);
	ACataclysmMinion* Spike = ACataclysmMinion::Spawn(Player.Character, Far, 600.0f, /*bBurns=*/false, TEXT("SpikeTrap"));
	ACataclysmEnemyCharacter* OnTheSpikes = TreeEditCreature(In.World, Far + FVector(TreeEditMetre, 0.0f, 0.0f));
	if (!TestTrue(TEXT("set-up: a spike trap and a creature"), Spike && OnTheSpikes)
		|| !TestTrue(TEXT("set-up: it strikes"), TreeEditBlowOf(Spike, OnTheSpikes) > 1.0f))
	{
		return false;
	}
	TestEqual(TEXT("a spike trap's blow leaves no patch"), Patches().Zones, 0);

	// AND A TRAP WHOSE SKILL BURNS THE GROUND ITSELF, 2 metres of it for 5 seconds: that ground and no second.
	FCataclysmWeaponSkill Burning;
	if (!TreeEditTrapRow(*this, TreeEditGutWire, Burning))
	{
		return false;
	}
	Burning.Params.GroundRadiusCm = 2.0f * TreeEditMetre;
	Burning.Params.GroundDuration = 5.0f;
	Burning.Params.GroundPercent = 20.0f;
	ACataclysmMinion* OwnGround = ACataclysmMinion::PlaceRowTrap(Player.Character, Burning, Far);
	if (!TestTrue(TEXT("set-up: it goes off"), OwnGround && OwnGround->TriggerSkillTrap(OnTheSpikes)))
	{
		return false;
	}
	const FPatch Own = Patches();
	TestEqual(TEXT("a trap whose skill burns the ground leaves one zone"), Own.Zones, 1);
	TestEqual(TEXT("which is the skill's own"), Own.RadiusCm, 200.0f, 0.1f);
	return true;
}

CATACLYSM_SABOTEUR_TREE_EDIT_TEST(FCataclysmSaboteurTreeEditDeathGroundTest,
	"Cataclysm.SaboteurTreeEdit.DeathGroundsHalfLongerReachesATrapsBleedAndItsGroundAndNoOtherRowDoes")
{
	using namespace CataclysmSaboteurTreeEditTest;
	// "DAMAGE OVER TIME FROM YOUR TRAPS LASTS 50% LONGER". PROXIMITY MINE'S BLEED, on one enemy with nothing held, on a second
	// with the node's row and on a third with THE CONTROL, the same increase naming damage over time from the player's own
	// Heavy skills. AND ITS BURNING PATCH of 2 seconds: 3 with the row, and still 2 with an increase that names no trap, which
	// reaches the bleed and no ground.
	const FTreeEditWorld In;
	if (!TestNotNull(TEXT("a world"), In.World))
	{
		return false;
	}
	const FTreeEditPlayer Player(In.World, FVector::ZeroVector);
	if (!TestTrue(TEXT("set-up: a possessed player with its parts"), Player.IsUsable()))
	{
		return false;
	}
	const FTreeEditRow PatchRow{UCataclysmSkillTemplate::TrapBurningPatchSecondsStat, 2.0f};
	const FGameplayTag Bleed = FGameplayTag::RequestGameplayTag(TEXT("Keyword.DoT.Bleed"), /*ErrorIfNotFound=*/false);
	float EastOf = 0.0f;
	const auto SetOff = [&](const TCHAR* RequiredTag, float Longer, float& BleedSeconds, float& PatchSeconds)
	{
		BleedSeconds = -1.0f;
		PatchSeconds = -1.0f;
		EastOf += 40.0f * TreeEditMetre;
		const FVector At(EastOf, 0.0f, 0.0f);
		TArray<FTreeEditRow> Rows = {PatchRow};
		if (Longer > 0.0f)
		{
			Rows.Add({TEXT("dot_duration"), Longer, ECataclysmStatBucket::Increased, RequiredTag});
		}
		Player.Holds(Rows);
		ACataclysmEnemyCharacter* Enemy = TreeEditCreature(In.World, At + FVector(TreeEditMetre, 0.0f, 0.0f));
		ACataclysmMinion* Mine = TreeEditTrap(*this, Player, TreeEditProximityMine, At);
		if (!Enemy || !Mine || !Mine->TriggerSkillTrap(Enemy))
		{
			return;
		}
		const UAbilitySystemComponent* Theirs = UCataclysmTargeting::AbilitySystemOf(Enemy);
		for (const FActiveGameplayEffectHandle& Handle :
			 Theirs->GetActiveEffects(FGameplayEffectQuery::MakeQuery_MatchAnyOwningTags(FGameplayTagContainer(Bleed))))
		{
			const FActiveGameplayEffect* Active = Theirs->GetActiveGameplayEffect(Handle);
			BleedSeconds = Active ? FMath::Max(BleedSeconds, Active->GetDuration()) : BleedSeconds;
		}
		for (TActorIterator<ACataclysmGroundZone> It(In.World); It; ++It)
		{
			if (IsValid(*It) && It->GetOwner() == Player.Character)
			{
				PatchSeconds = It->GetLifeSpan();
				It->Destroy();
			}
		}
	};
	float PlainBleed = 0.0f;
	float PlainPatch = 0.0f;
	SetOff(nullptr, 0.0f, PlainBleed, PlainPatch);
	if (!TestTrue(*FString::Printf(TEXT("set-up: the mine's bleed lasts %.2f seconds"), PlainBleed), PlainBleed > 0.5f)
		|| !TestEqual(TEXT("set-up: and its patch 2"), PlainPatch, 2.0f, 0.01f))
	{
		return false;
	}
	float BleedSeconds = 0.0f;
	float PatchSeconds = 0.0f;
	SetOff(TEXT("Type.Trap"), 50.0f, BleedSeconds, PatchSeconds);
	TestEqual(TEXT("with the node's row the bleed lasts half again"), BleedSeconds, 1.5f * PlainBleed, 0.01f);
	TestEqual(TEXT("and the patch 3 seconds"), PatchSeconds, 3.0f, 0.01f);
	SetOff(TEXT("Slot.Heavy"), 50.0f, BleedSeconds, PatchSeconds);
	TestEqual(TEXT("control: a row naming another kind of skill leaves the bleed"), BleedSeconds, PlainBleed, 0.01f);
	TestEqual(TEXT("control: and the patch"), PatchSeconds, 2.0f, 0.01f);
	SetOff(nullptr, 50.0f, BleedSeconds, PatchSeconds);
	TestEqual(TEXT("a row naming nothing reaches the bleed"), BleedSeconds, 1.5f * PlainBleed, 0.01f);
	TestEqual(TEXT("and no ground"), PatchSeconds, 2.0f, 0.01f);
	return true;
}

// ---------------------------------------------------------------------------
// Question 7. The Ritualist's count of minions leaves traps and gadgets out
// ---------------------------------------------------------------------------

CATACLYSM_SABOTEUR_TREE_EDIT_TEST(FCataclysmSaboteurTreeEditMinionsBesidesDevicesTest,
	"Cataclysm.SaboteurTreeEdit.TheRitualistsCountOfMinionsLeavesTrapsAndGadgetsOutAndTheOtherCountKeepsThem")
{
	using namespace CataclysmSaboteurTreeEditTest;
	// TWO IMPS, A BOLT TURRET, A SPIKE TRAP AND A GUT WIRE. A row worth 1 for each minion that is no trap and no gadget is
	// worth 2, and THE CONTROL, one worth 1 for each minion, 5. With the imps gone, 0 and 3.
	const FTreeEditWorld In;
	if (!TestNotNull(TEXT("a world"), In.World))
	{
		return false;
	}
	const FTreeEditPlayer Player(In.World, FVector::ZeroVector);
	if (!TestTrue(TEXT("set-up: a possessed player with its parts"), Player.IsUsable()))
	{
		return false;
	}
	const FVector East(TreeEditMetre, 0.0f, 0.0f);
	ACataclysmMinion* Imps[2] = {};
	for (int32 Index = 0; Index < 2; ++Index)
	{
		Imps[Index] = ACataclysmMinion::Spawn(Player.Character, East * (5.0f + 3.0f * Index), 600.0f, /*bBurns=*/false,
											  TEXT("Imp"));
	}
	const ACataclysmMinion* Turret = TreeEditTurret(Player, East * -5.0f);
	const ACataclysmMinion* Spike =
		ACataclysmMinion::Spawn(Player.Character, East * -10.0f, 600.0f, /*bBurns=*/false, TEXT("SpikeTrap"));
	const ACataclysmMinion* Wire = TreeEditTrap(*this, Player, TreeEditGutWire, East * -15.0f);
	if (!TestTrue(TEXT("set-up: two imps, a turret, a spike trap and a wire"), Imps[0] && Imps[1] && Turret && Spike && Wire))
	{
		return false;
	}
	const TCHAR* const Besides = TEXT("tree_edit_probe_besides_devices");
	const TCHAR* const All = TEXT("tree_edit_probe_all_minions");
	Player.Holds({{Besides, 1.0f, ECataclysmStatBucket::Flat, nullptr, ECataclysmStatCondition::Always, 0.0f,
				   ECataclysmStatScale::PerMinionHeldBesidesDevices, 1.0f},
				  {All, 1.0f, ECataclysmStatBucket::Flat, nullptr, ECataclysmStatCondition::Always, 0.0f,
				   ECataclysmStatScale::PerMinionHeld, 1.0f}});
	const auto Reads = [&](const TCHAR* Stat)
	{ return Player.System->StatForSkill(FName(Stat), FGameplayTagContainer(), 0.0f); };
	TestEqual(TEXT("the imps alone count"), Reads(Besides), 2.0f, 0.001f);
	TestEqual(TEXT("control: every minion counts for the other"), Reads(All), 5.0f, 0.001f);
	Imps[0]->Destroy();
	Imps[1]->Destroy();
	TestEqual(TEXT("with the imps gone it is worth nothing"), Reads(Besides), 0.0f, 0.001f);
	TestEqual(TEXT("control: and the other 3"), Reads(All), 3.0f, 0.001f);
	return true;
}

#undef CATACLYSM_SABOTEUR_TREE_EDIT_TEST

#endif // WITH_DEV_AUTOMATION_TESTS
