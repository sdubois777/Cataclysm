// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmAllResistanceAttributeSet.h"
#include "AbilitySystem/CataclysmChanceRolls.h"
#include "AbilitySystem/CataclysmClassResourceAttributeSet.h"
#include "AbilitySystem/CataclysmCombatAttributeSet.h"
#include "AbilitySystem/CataclysmCombatEvents.h"
#include "AbilitySystem/CataclysmContagion.h"
#include "AbilitySystem/CataclysmDebuffs.h"
#include "AbilitySystem/CataclysmFervour.h"
#include "AbilitySystem/CataclysmGameplayAbility.h"
#include "AbilitySystem/CataclysmHealthDebt.h"
#include "AbilitySystem/CataclysmLeech.h"
#include "AbilitySystem/CataclysmNova.h"
#include "AbilitySystem/CataclysmRegeneration.h"
#include "AbilitySystem/CataclysmRetaliation.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmSkillShape.h"
#include "AbilitySystem/CataclysmSkillSlots.h"
#include "AbilitySystem/CataclysmSkillTemplates.h"
#include "AbilitySystem/CataclysmStacks.h"
#include "AbilitySystem/CataclysmStatPipeline.h"
#include "AbilitySystem/CataclysmTargeting.h"
#include "AbilitySystem/CataclysmTeams.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "Character/CataclysmEnemyModifiers.h"
#include "Character/CataclysmPassiveTree.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "Data/CataclysmDataRows.h"
#include "Interface/CataclysmCombatOverlay.h"
#include "Items/CataclysmEquipmentComponent.h"
#include "Items/CataclysmItem.h"
#include "Player/CataclysmPlayerState.h"
#include "Tests/CataclysmTestWorld.h"
#include "AbilitySystemComponent.h"
#include "Engine/DataTable.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "GameplayTagContainer.h"
#include "HAL/IConsoleManager.h"
#include "Misc/ScopeExit.h"
#include "UObject/StrongObjectPtr.h"

/**
 * The owner's Masochist tree edit of 2026-12-21: what each changed node does, on a possessed level 100 Masochist who took
 * it through `SetPassiveAllocation`, with a control beside each.
 */
namespace CataclysmMasochistTreeEditTest
{
	using Vital = UCataclysmVitalAttributeSet;
	using Combat = UCataclysmCombatAttributeSet;
	using Resource = UCataclysmClassResourceAttributeSet;

	/** One metre, in the centimetres Unreal measures in. */
	constexpr float MasochistEditMetre = 100.0f;

	/** The attack damage every player here is given, so a share of weapon damage reads off as a round figure. */
	constexpr float MasochistEditWeaponDamage = 1000.0f;

	/** One node to take: its points, and the option chosen for a capstone or 0. */
	struct FMasochistEditPick
	{
		const TCHAR* Node;
		int32 Points;
		int32 Option;
	};

	/** Pins a console variable by name for as long as it is in scope, at the console's own priority. */
	struct FMasochistEditPin
	{
		FMasochistEditPin(const TCHAR* Name, float Value)
		{
			Variable = IConsoleManager::Get().FindConsoleVariable(Name);
			if (Variable)
			{
				Previous = Variable->GetFloat();
				Variable->Set(Value, ECVF_SetByConsole);
			}
		}
		~FMasochistEditPin()
		{
			if (Variable)
			{
				Variable->Set(Previous, ECVF_SetByConsole);
			}
		}
		FMasochistEditPin(const FMasochistEditPin&) = delete;
		FMasochistEditPin& operator=(const FMasochistEditPin&) = delete;

		IConsoleVariable* Variable = nullptr;
		float Previous = -1.0f;
	};

	/**
	 * THE EDIT'S OWN ROWS, until the design workbook holds them: a copy of the generated table without the rows the edit
	 * replaces and with the rows it adds, set for as long as this is in scope. It goes with the workbook's save.
	 */
	struct FMasochistEditRows
	{
		FMasochistEditRows()
		{
			const UDataTable* Loaded = UCataclysmPassiveTree::LoadEffectTable();
			Table.Reset(Loaded ? DuplicateObject<UDataTable>(Loaded, GetTransientPackage()) : nullptr);
			UDataTable* Added = NewObject<UDataTable>();
			Added->RowStruct = FCataclysmPassiveEffectRow::StaticStruct();
			const TArray<FString> Problems = Added->CreateTableFromCSVString(TEXT(
				"Name,Node,Stat,ValueKind,ValuePerPoint,RequiredTags,Condition,ConditionValue,Scale,ScaleStep,Option,ReachMetres,MinPoints,ScaleMaxSteps\r\n"
				// 8, Deficit.
				"MasochistEdit#1,Masochist_capstone_100,deferred_health_cost_share,flat,50,,,0,,0,1,-1,0,0\r\n"
				"MasochistEdit#2,Masochist_capstone_100,health_owed_counts_as_missing,flat,1,,,0,,0,1,-1,0,0\r\n"
				// 10, Doctrine Made Flesh.
				"MasochistEdit#3,Masochist_capstone_100,debuffs_copied_seconds,flat,2,,,0,,0,3,-1,0,0\r\n"
				// 1, 4 and 16, Communion of Pain, Doctrine of Pain and Wounds That Feed.
				"MasochistEdit#4,Masochist_keystone_spine_001,overflow_nova_damage_per_fervour,flat,5,,,0,,0,0,-1,0,0\r\n"
				"MasochistEdit#5,Masochist_keystone_fl_kB,aura_damage_per_shared_debuff,flat,15,,,0,,0,0,-1,0,0\r\n"
				"MasochistEdit#6,Masochist_keystone_fc_kB,leech_restored_harms_enemies_near,flat,1,,,0,,0,0,-1,0,0\r\n"
				// 5 and 6, Exsanguinate and Blood Tithe.
				"MasochistEdit#7,Masochist_keystone_bt_kB,health_cost_strike_damage_per_percent,flat,15,,,0,,0,0,-1,0,0\r\n"
				"MasochistEdit#8,Masochist_keystone_bt_kC,health_cost_takes_off_cooldowns_seconds,flat,1,,,0,,0,0,-1,0,0\r\n"
				// 3, Flesh Craver, and 7, Stigmatic.
				"MasochistEdit#9,Masochist_keystone_fc_kC,melee_hits_return_damage_taken_percent,flat,25,,,0,,0,0,-1,0,0\r\n"
				"MasochistEdit#10,Masochist_capstone_25,debuff_spent_on_a_big_hit,flat,1,,,0,,0,3,-1,0,0\r\n"
				// 9, Glutton; 12, what Deferred Payment says of a debt still owed; and 18, Low Life.
				"MasochistEdit#11,Masochist_capstone_100,healing_overflow_barrier_cap_percent,flat,1,,,0,class_resource_held,5,2,-1,0,0\r\n"
				"MasochistEdit#12,Masochist_basic_bt_a0,damage_reduction,flat,0.1,,,0,health_owed,5,0,-1,0,0\r\n"
				"MasochistEdit#13,Masochist_keystone_ll_kC,fervour_held_counts_twice_up_to,flat,100,,health_at_or_below,35,,0,0,-1,0,0\r\n"
				// 17, Flagellant.
				"MasochistEdit#14,Masochist_keystone_fl_kC,damage_over_time_dealt_at_once_when_it_would_kill,flat,1,,,0,,0,0,-1,0,0\r\n"
				// 15, Sanguine Ledger.
				"MasochistEdit#15,Masochist_keystone_spine_002,ultimate_fervour_shortfall_paid_from_health,flat,1,,,0,,0,0,-1,0,0\r\n"
				// 2, Reciprocity.
				"MasochistEdit#16,Masochist_keystone_spine_003,retaliation_strikes_as_your_own_hits,flat,1,,,0,,0,0,-1,0,0\r\n"));
			if (!Table.IsValid() || Problems.Num() > 0)
			{
				Table.Reset();
				return;
			}
			// The rows the edit takes out, by node and option.
			const TArray<TPair<FString, int32>> Replaced = {
				{TEXT("Masochist_capstone_100"), 1},
				{TEXT("Masochist_capstone_100"), 3},
				{TEXT("Masochist_keystone_spine_001"), 0},
				{TEXT("Masochist_keystone_fl_kB"), 0},
				{TEXT("Masochist_keystone_fl_kC"), 0},
				{TEXT("Masochist_keystone_fc_kB"), 0},
				{TEXT("Masochist_keystone_bt_kB"), 0},
				{TEXT("Masochist_keystone_bt_kC"), 0},
				{TEXT("Masochist_keystone_fc_kC"), 0},
				{TEXT("Masochist_capstone_25"), 3},
				{TEXT("Masochist_capstone_100"), 2},
				{TEXT("Masochist_keystone_ll_kC"), 0},
				{TEXT("Masochist_keystone_spine_002"), 0},
				{TEXT("Masochist_keystone_spine_003"), 0},
			};
			TArray<FName> Gone;
			Table->ForeachRow<FCataclysmPassiveEffectRow>(TEXT("MasochistEditRows"),
				[&Replaced, &Gone](const FName& Key, const FCataclysmPassiveEffectRow& Row)
				{
					if (Replaced.Contains(TPair<FString, int32>(Row.Node, Row.Option)))
					{
						Gone.Add(Key);
					}
				});
			for (const FName& Key : Gone)
			{
				Table->RemoveRow(Key);
			}
			Added->ForeachRow<FCataclysmPassiveEffectRow>(TEXT("MasochistEditRows"),
				[this](const FName& Key, const FCataclysmPassiveEffectRow& Row) { Table->AddRow(Key, Row); });
			UCataclysmPassiveTree::SetEffectTableForTests(Table.Get());
		}
		~FMasochistEditRows() { UCataclysmPassiveTree::SetEffectTableForTests(nullptr); }
		FMasochistEditRows(const FMasochistEditRows&) = delete;
		FMasochistEditRows& operator=(const FMasochistEditRows&) = delete;

		TStrongObjectPtr<UDataTable> Table;
	};

	/**
	 * A possessed level 100 Masochist at the origin, holding the greataxe its creation choice gives it, whose 5% critical
	 * strike chance the pinned roll of nought always beats.
	 */
	struct FMasochistEditPlayer
	{
		explicit FMasochistEditPlayer(UWorld* World)
		{
			State = World->SpawnActor<ACataclysmPlayerState>();
			APlayerController* Controller = World->SpawnActor<APlayerController>();
			Character = World->SpawnActor<ACataclysmPlayerCharacter>(FVector::ZeroVector, FRotator::ZeroRotator);
			if (!State || !Controller || !Character)
			{
				return;
			}
			Controller->SetPlayerState(State);
			Controller->Possess(Character);
			State->SetCreationChoice(FName(TEXT("Greataxe")), FName(TEXT("Demonic")));
			State->SetLevelAndExperience(100, 0);
			System = State->GetCataclysmAbilitySystemComponent();
			Equipment = Character->GetEquipment();
		}
		bool IsUsable() const { return State && Character && System && Equipment && Rows.Table.IsValid(); }

		/**
		 * Hold exactly these nodes, then stand at full health with no Fervour, no defence of its own against a blow, no
		 * regeneration and an attack damage of `MasochistEditWeaponDamage`.
		 */
		void Take(const TArray<FMasochistEditPick>& Picks) const
		{
			FCataclysmPassiveAllocation Allocation;
			for (const FMasochistEditPick& Each : Picks)
			{
				Allocation.Add(FName(Each.Node), Each.Points);
				if (Each.Option > 0)
				{
					Allocation.SetChosenOption(FName(Each.Node), Each.Option);
				}
			}
			State->SetPassiveAllocation(Allocation, TArray<FName>());
			Equipment->RefreshAttributes(System);
			Set(Combat::GetAttackDamageAttribute(), MasochistEditWeaponDamage);
			Set(Combat::GetArmorAttribute(), 0.0f);
			Set(Combat::GetEvasionAttribute(), 0.0f);
			Set(Combat::GetBlockChanceAttribute(), 0.0f);
			Set(Vital::GetHealthRegenAttribute(), 0.0f);
			Set(Vital::GetMaxEnergyShieldAttribute(), 0.0f);
			Set(Vital::GetEnergyShieldAttribute(), 0.0f);
			Set(Vital::GetMaxManaAttribute(), 100000.0f);
			Set(Vital::GetManaAttribute(), 100000.0f);
			SetOwedShare(0.0f);
			System->ClearHealthDebtDue();
			SetFervour(0.0f);
			SetHealthShare(1.0f);
		}

		void Set(const FGameplayAttribute& Attribute, float Value) const
		{
			System->SetNumericAttributeBase(Attribute, Value);
		}
		float MaxHealth() const { return System->GetNumericAttribute(Vital::GetMaxHealthAttribute()); }
		float Health() const { return System->GetNumericAttribute(Vital::GetHealthAttribute()); }
		void SetHealthShare(float Share) const { Set(Vital::GetHealthAttribute(), MaxHealth() * Share); }
		float Fervour() const { return System->GetNumericAttribute(Resource::GetClassResourceAttribute()); }
		void SetFervour(float Held) const { Set(Resource::GetClassResourceAttribute(), Held); }

		/** What it owes, as a share of its maximum health. */
		float OwedShare() const { return System->GetNumericAttribute(Resource::GetHealthOwedAttribute()) / MaxHealth(); }
		void SetOwedShare(float Share) const { Set(Resource::GetHealthOwedAttribute(), MaxHealth() * Share); }
		float HealthShare() const { return Health() / MaxHealth(); }

		/** What one of its stats comes to now, with no tags. */
		float Stat(const TCHAR* Name) const { return System->StatForSkill(FName(Name), FGameplayTagContainer(), 0.0f); }

		/** What its mana pool holds. */
		float Mana() const { return System->GetNumericAttribute(Vital::GetManaAttribute()); }

		/** A skill of the test's own in this slot, granted and not used. Null if it was not. */
		template <typename T>
		T* GiveASkill(ECataclysmAbilitySlot Slot, const TCHAR* Cell) const
		{
			const FGameplayAbilitySpecHandle Handle =
				System->GiveAbilityInSlot(T::StaticClass(), Slot, /*Level=*/100, Character);
			FGameplayAbilitySpec* Spec = Handle.IsValid() ? System->FindAbilitySpecFromHandle(Handle) : nullptr;
			T* Skill = Spec ? Cast<T>(Spec->GetPrimaryInstance()) : nullptr;
			if (Skill)
			{
				Skill->SkillName = TEXT("A skill of the test's own");
				Skill->Params = UCataclysmSkillShapes::ParseParams(Cell);
			}
			return Skill;
		}

		/** Uses it, once. False if refused. */
		bool Use(const UCataclysmSkillTemplate* Skill) const
		{
			return Skill
				&& System->TryActivateAbility(Skill->GetCurrentAbilitySpecHandle(), /*bAllowRemoteActivation=*/false);
		}

		/**
		 * Uses a skill of the test's own in this slot, once, costing this percentage of current health. False if refused.
		 * It waits this many seconds before it can be used again, or its slot's.
		 */
		bool UseASkill(ECataclysmAbilitySlot Slot, float HealthCostPercent, float CooldownSeconds = -1.0f) const
		{
			UCataclysmProjectileSkill* Skill = GiveASkill<UCataclysmProjectileSkill>(Slot, TEXT("Radius=3; Speed=0"));
			if (!Skill)
			{
				return false;
			}
			Skill->Params.HealthCostPercent = HealthCostPercent;
			Skill->CooldownOverride = CooldownSeconds;
			return Use(Skill);
		}

		/** The same with no cooldown, asking this much mana and this much Fervour in place of its slot's. */
		bool UseASkillAsking(ECataclysmAbilitySlot Slot, float ManaAsked, float FervourAsked = 0.0f,
							 float HealthCostPercent = 0.0f) const
		{
			UCataclysmProjectileSkill* Skill = GiveASkill<UCataclysmProjectileSkill>(Slot, TEXT("Radius=3; Speed=0"));
			if (!Skill)
			{
				return false;
			}
			Skill->Params.HealthCostPercent = HealthCostPercent;
			Skill->ManaCostOverride = ManaAsked;
			Skill->FervourCostOverride = FervourAsked;
			Skill->CooldownOverride = 0.0f;
			return Use(Skill);
		}

		/** Wears a helm with these enchantments' good halves, each beside `Bad`. `Take` after it, which counts what is worn. */
		bool Wear(const TArray<const TCHAR*>& Good, const TCHAR* Bad) const
		{
			FCataclysmItem Helm;
			Helm.Base = FName(TEXT("Head_Helm"));
			for (const TCHAR* Each : Good)
			{
				FCataclysmRolledEnchantment Rolled;
				Rolled.Positive = FName(Each);
				Rolled.Negative = FName(Bad);
				Helm.Enchantments.Add(Rolled);
			}
			Helm.EnchantmentCount = Helm.Enchantments.Num();
			FCataclysmItem Removed;
			FCataclysmItem AlsoRemoved;
			ECataclysmGearSlot Into = ECataclysmGearSlot::Count;
			const ECataclysmEquipResult Worn = Equipment->Equip(Helm, Removed, AlsoRemoved, Into);
			return Worn == ECataclysmEquipResult::Equipped || Worn == ECataclysmEquipResult::Swapped;
		}

		/** One hit of the player's whole attack damage on `Target`, with these tags. Answers what it took from health. */
		float Strike(AActor* Target, const FGameplayTagContainer& Tags = FGameplayTagContainer()) const
		{
			FCataclysmDamageResult Resolved;
			UCataclysmSkillEffects::ApplyHit(Character, Target, /*DamagePercent=*/100.0f, Tags, FCataclysmHitDelivery(),
											 &Resolved);
			return Resolved.DealtToHealth;
		}

		FMasochistEditRows Rows;
		ACataclysmPlayerState* State = nullptr;
		ACataclysmPlayerCharacter* Character = nullptr;
		UCataclysmAbilitySystemComponent* System = nullptr;
		UCataclysmEquipmentComponent* Equipment = nullptr;
	};

	/**
	 * Move the world's clock on and run nothing, so that a test drives one step itself and no other: the regeneration
	 * step would add the class's own health a second to every figure.
	 */
	void MasochistEditPass(UWorld* World, float Seconds)
	{
		World->TimeSeconds += Seconds;
	}

	/** A creature on the monsters' side this many metres along X and Y, with `Health`, no defences and no attack. */
	ACataclysmEnemyCharacter* MasochistEditCreatureAt(UWorld* World, float X, float Y, float Health = 100000.0f)
	{
		FActorSpawnParameters Spawn;
		Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		ACataclysmEnemyCharacter* Made = World->SpawnActor<ACataclysmEnemyCharacter>(
			FVector(X * MasochistEditMetre, Y * MasochistEditMetre, 0.0f), FRotator::ZeroRotator, Spawn);
		if (Made)
		{
			Made->SetGenericTeamId(UCataclysmTeams::IdFor(ECataclysmTeam::Monsters));
			Made->SetHealth(Health);
			Made->SetArmour(0.0f);
			Made->SetAttackDamage(0.0f);
			UAbilitySystemComponent* Its = Made->GetAbilitySystemComponent();
			Its->SetNumericAttributeBase(Combat::GetArmorAttribute(), 0.0f);
			Its->SetNumericAttributeBase(Combat::GetEvasionAttribute(), 0.0f);
			Its->SetNumericAttributeBase(Combat::GetBlockChanceAttribute(), 0.0f);
			Its->SetNumericAttributeBase(UCataclysmAllResistanceAttributeSet::GetAllResistanceAttribute(), 0.0f);
		}
		return Made;
	}

	float MasochistEditHealthOf(const AActor* Actor)
	{
		const UAbilitySystemComponent* Its = IsValid(Actor) ? UCataclysmTargeting::AbilitySystemOf(Actor) : nullptr;
		return Its ? Its->GetNumericAttribute(Vital::GetHealthAttribute()) : 0.0f;
	}

	/** One of a creature's figures now. */
	float MasochistEditRead(const AActor* Actor, const FGameplayAttribute& Attribute)
	{
		const UAbilitySystemComponent* Its = IsValid(Actor) ? UCataclysmTargeting::AbilitySystemOf(Actor) : nullptr;
		return Its ? Its->GetNumericAttribute(Attribute) : 0.0f;
	}

	/** How long the debuff of this name still runs on `Actor`, or 0 when it carries none. */
	float MasochistEditSecondsLeft(const AActor* Actor, const FGameplayTag& Debuff)
	{
		const UAbilitySystemComponent* Its = IsValid(Actor) ? UCataclysmTargeting::AbilitySystemOf(Actor) : nullptr;
		float Longest = 0.0f;
		if (Its)
		{
			for (const float Seconds : Its->GetActiveEffectsTimeRemaining(
					 FGameplayEffectQuery::MakeQuery_MatchAnyOwningTags(FGameplayTagContainer(Debuff))))
			{
				Longest = FMath::Max(Longest, Seconds);
			}
		}
		return Longest;
	}

	/** A blow of `Damage` that is neither evaded nor critical, and the health it took. */
	float MasochistEditBlowTook(AActor* From, AActor* Struck, float Damage)
	{
		const float Before = MasochistEditHealthOf(Struck);
		FCataclysmHitDelivery Delivery;
		Delivery.bCannotBeEvaded = true;
		Delivery.bCannotCriticallyStrike = true;
		UCataclysmSkillEffects::ApplyDirectDamage(From, Struck, Damage, Delivery);
		return Before - MasochistEditHealthOf(Struck);
	}

	/** A stack granted each time `Event` is heard, so the count of stacks is the count of events. */
	FCataclysmPoolAction MasochistEditCountOn(const TCHAR* Event)
	{
		FCataclysmPoolAction Grant;
		Grant.Event = FName(Event);
		Grant.StackKey = FName(*FString::Printf(TEXT("Test:%s"), Event));
		Grant.StackSeconds = 60.0f;
		Grant.StackCap = 50;
		Grant.TriggerKey = Grant.StackKey;
		return Grant;
	}

	/** How many times the player heard `Event` since `MasochistEditCountOn` was set for it. */
	int32 MasochistEditHeard(const FMasochistEditPlayer& Player, const TCHAR* Event)
	{
		return Player.System->OwnStacksHeld(FName(*FString::Printf(TEXT("Test:%s"), Event)));
	}

	/** How many times this ability system raises `Event` while this is in scope. It takes the place of no worn row's action. */
	struct FMasochistEditEvents
	{
		FMasochistEditEvents(UCataclysmAbilitySystemComponent* InSystem, const TCHAR* Event)
			: System(InSystem), Counted(Event)
		{
			Listening = System->OnActionEvent.AddLambda([this](FName Raised) { Count += Raised == Counted ? 1 : 0; });
		}
		~FMasochistEditEvents() { System->OnActionEvent.Remove(Listening); }
		FMasochistEditEvents(const FMasochistEditEvents&) = delete;
		FMasochistEditEvents& operator=(const FMasochistEditEvents&) = delete;

		UCataclysmAbilitySystemComponent* System = nullptr;
		FName Counted;
		FDelegateHandle Listening;
		int32 Count = 0;
	};

	/** Every blow one attacker lands while this is in scope: how many, how many marked not a hit, and what they took. */
	struct FMasochistEditBlows
	{
		FMasochistEditBlows(UWorld* World, const AActor* Attacker) : Events(UCataclysmCombatEvents::In(World))
		{
			if (Events)
			{
				Listening = Events->OnHit.AddLambda([this, Attacker](const FCataclysmHitNotice& Notice)
				{
					if (Notice.Attacker == Attacker)
					{
						++Blows;
						NotAHit += Notice.bNotAHit ? 1 : 0;
						Critical += Notice.bCritical ? 1 : 0;
						CritMultiplier = Notice.bCritical ? Notice.CritMultiplier : CritMultiplier;
						Blocked += Notice.bBlocked ? 1 : 0;
						Evaded += Notice.bEvaded ? 1 : 0;
						Melee += Notice.bIsMelee ? 1 : 0;
					}
				});
			}
		}
		~FMasochistEditBlows()
		{
			if (Events)
			{
				Events->OnHit.Remove(Listening);
			}
		}
		FMasochistEditBlows(const FMasochistEditBlows&) = delete;
		FMasochistEditBlows& operator=(const FMasochistEditBlows&) = delete;

		UCataclysmCombatEvents* Events = nullptr;
		FDelegateHandle Listening;
		int32 Blows = 0;
		int32 NotAHit = 0;
		int32 Critical = 0;
		/** What the last critical one of them was multiplied by, in per cent. */
		float CritMultiplier = 0.0f;
		int32 Blocked = 0;
		int32 Evaded = 0;
		int32 Melee = 0;
	};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmMasochistEditUnstableAuraTest,
	"Cataclysm.MasochistTreeEdit.UnstableAurasNovaIsNotAHit",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * "It is not a hit: it cannot critically strike, leech, apply ailments or provoke retaliation."
 *
 * A Masochist holding all eight points stands at two fifths of its health beside an enemy that blocks and evades every blow
 * that can be blocked or evaded, with the critical strike roll pinned so that every blow that may be one is. THE CONTROL IS
 * A REAL HIT ON THE SAME ENEMY AFTERWARDS: it raises each of the three events the nova did not, the first hit's included,
 * so the nova was not that enemy's first hit.
 */
bool FCataclysmMasochistEditUnstableAuraTest::RunTest(const FString&)
{
	using namespace CataclysmMasochistTreeEditTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	// PINNED AFTER THE WORLD IS MADE, which sets the critical strike roll to 100 itself.
	const CataclysmTestWorld::FScopedCritRoll EveryBlowThatMay(0.0f);
	FMasochistEditPlayer Player(World);
	ACataclysmEnemyCharacter* Enemy = MasochistEditCreatureAt(World, 3.0f, 0.0f);
	if (!TestTrue(TEXT("set-up: a possessed player and an enemy"), Player.IsUsable() && Enemy != nullptr))
	{
		return false;
	}
	// AND 8 POINTS OF THE SPINE'S LIFE LEECH, so a blow that may leech does.
	Player.Take({{TEXT("Masochist_basic_ll_b2"), 8, 0}, {TEXT("Masochist_basic_spine_004"), 8, 0}});
	Player.SetHealthShare(0.4f);
	Player.System->SetPoolActions({MasochistEditCountOn(TEXT("hit_dealt")), MasochistEditCountOn(TEXT("first_hit_dealt")),
								   MasochistEditCountOn(TEXT("critical_strike"))});

	{
		const CataclysmTestWorld::FScopedEvasionRoll EvadesWhatItMay(0.0f);
		const FMasochistEditPin BlocksWhatItMay(TEXT("Cataclysm.BlockRoll"), 0.0f);
		UAbilitySystemComponent* Its = Enemy->GetAbilitySystemComponent();
		Its->SetNumericAttributeBase(Combat::GetEvasionAttribute(), 60.0f);
		Its->SetNumericAttributeBase(Combat::GetBlockChanceAttribute(), 100.0f);

		const FMasochistEditBlows Heard(World, Player.Character);
		const float Before = MasochistEditHealthOf(Enemy);
		TestEqual(TEXT("the nova is 80% of the 1,000 weapon damage"), UCataclysmNova::Step(Player.Character), 800.0f, 0.1f);
		TestEqual(TEXT("and the enemy loses all of it: neither evaded, nor blocked, nor doubled by a critical strike"),
				  Before - MasochistEditHealthOf(Enemy), 800.0f, 0.1f);
		TestEqual(TEXT("one blow is announced"), Heard.Blows, 1);
		TestEqual(TEXT("and it is marked as not a hit"), Heard.NotAHit, 1);
		TestEqual(TEXT("it is not a critical strike"), Heard.Critical, 0);
		TestEqual(TEXT("it owes the player no leech"), Player.System->GetLeechPayments().Num(), 0);
		TestEqual(TEXT("it raises no hit_dealt"), MasochistEditHeard(Player, TEXT("hit_dealt")), 0);
		TestEqual(TEXT("no first_hit_dealt"), MasochistEditHeard(Player, TEXT("first_hit_dealt")), 0);
		TestEqual(TEXT("and no critical_strike"), MasochistEditHeard(Player, TEXT("critical_strike")), 0);
		Its->SetNumericAttributeBase(Combat::GetEvasionAttribute(), 0.0f);
		Its->SetNumericAttributeBase(Combat::GetBlockChanceAttribute(), 0.0f);
	}

	TestTrue(TEXT("control: a real hit lands on the same enemy"), Player.Strike(Enemy) > 0.0f);
	TestEqual(TEXT("control: it raises hit_dealt"), MasochistEditHeard(Player, TEXT("hit_dealt")), 1);
	TestEqual(TEXT("control: and first_hit_dealt, so the nova was not the enemy's first hit"),
			  MasochistEditHeard(Player, TEXT("first_hit_dealt")), 1);
	TestEqual(TEXT("control: and critical_strike"), MasochistEditHeard(Player, TEXT("critical_strike")), 1);
	TestTrue(TEXT("control: and it owes the player leech"), Player.System->GetLeechPayments().Num() > 0);
	return true;
}

// ---------------------------------------------------------------------------
// 8, Deficit: "Half of every health cost is owed instead of taken at once, added to Deferred Payment's share, up to the
// whole cost. ... Health you owe counts as missing for everything that asks how low your health is."
// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmMasochistEditDeficitCostTest,
	"Cataclysm.MasochistTreeEdit.DeficitOwesHalfOfAHealthCostAndDeferredPaymentsShareOnTop",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** One real skill costing a fifth of current health, used at full health by a new player each time. */
bool FCataclysmMasochistEditDeficitCostTest::RunTest(const FString&)
{
	using namespace CataclysmMasochistTreeEditTest;

	struct FCase
	{
		const TCHAR* What;
		TArray<FMasochistEditPick> Picks;
		float Owed;
	};
	const FMasochistEditPick Deficit{TEXT("Masochist_capstone_100"), 1, 1};
	const TArray<FCase> Cases = {
		{TEXT("Deficit alone owes half"), {Deficit}, 0.10f},
		{TEXT("with Deferred Payment's 30% it owes 80%"), {Deficit, {TEXT("Masochist_basic_bt_a0"), 3, 0}}, 0.16f},
		{TEXT("with Deferred Payment's 80% it owes the whole cost and no more"),
		 {Deficit, {TEXT("Masochist_basic_bt_a0"), 8, 0}}, 0.20f},
		{TEXT("control: with neither nothing is owed"), {}, 0.0f},
	};
	for (const FCase& Each : Cases)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!TestNotNull(TEXT("a world"), World))
		{
			return false;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		const FMasochistEditPlayer Player(World);
		if (!TestTrue(TEXT("set-up: a possessed player"), Player.IsUsable()))
		{
			return false;
		}
		Player.Take(Each.Picks);
		if (!TestTrue(TEXT("set-up: the skill is used"), Player.UseASkill(ECataclysmAbilitySlot::Special, 20.0f)))
		{
			return false;
		}
		TestEqual(Each.What, Player.OwedShare(), Each.Owed, 0.001f);
		TestEqual(FString::Printf(TEXT("%s, and the rest is taken at once"), Each.What), 1.0f - Player.HealthShare(),
				  0.20f - Each.Owed, 0.001f);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmMasochistEditDeficitLevelTest,
	"Cataclysm.MasochistTreeEdit.HealthOwedUnderDeficitCountsAsMissingForEveryLowHealthRule",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * A player at 70% health who owes a quarter counts as being at 45%: a bonus for low health is on, a bonus for high health
 * is off, an enemy with Grave Touch hits half again as hard, and the health bar says so. THE CONTROL IS THE SAME PLAYER
 * WITH THE CAPSTONE'S SECOND OPTION, for whom the debt changes none of it.
 */
bool FCataclysmMasochistEditDeficitLevelTest::RunTest(const FString&)
{
	using namespace CataclysmMasochistTreeEditTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const FMasochistEditPlayer Player(World);
	ACataclysmEnemyCharacter* Graver = MasochistEditCreatureAt(World, 3.0f, 0.0f);
	if (!TestTrue(TEXT("set-up: a possessed player and an enemy"), Player.IsUsable() && Graver != nullptr))
	{
		return false;
	}
	Graver->ModifierRows.Add(FName(UCataclysmEnemyModifiers::GraveTouchRow));

	for (const int32 Option : {1, 2})
	{
		const bool bDeficit = Option == 1;
		const TCHAR* Who = bDeficit ? TEXT("with Deficit") : TEXT("control, without it");
		// UNSTABLE AURA'S STAT STANDS AT OR BELOW HALF HEALTH, and Ceaseless Penance's above it.
		Player.Take({{TEXT("Masochist_capstone_100"), 1, Option}, {TEXT("Masochist_basic_ll_b2"), 8, 0},
					 {TEXT("Masochist_capstone_50"), 1, 3}});
		Player.SetHealthShare(0.7f);
		const float BlowOwingNothing = MasochistEditBlowTook(Graver, Player.Character, 100.0f);
		Player.SetHealthShare(0.7f);
		TestEqual(FString::Printf(TEXT("%s, owing nothing, 70%% health counts as 70%%"), Who),
				  UCataclysmHealthDebt::HealthCountedPercent(Player.System), 70.0f, 0.01f);

		Player.SetOwedShare(0.25f);
		TestEqual(FString::Printf(TEXT("%s, owing a quarter, it counts as"), Who),
				  UCataclysmHealthDebt::HealthCountedPercent(Player.System), bDeficit ? 45.0f : 70.0f, 0.01f);
		TestEqual(FString::Printf(TEXT("%s, a row that stands at or below half health gives"), Who),
				  Player.Stat(TEXT("nova_damage_of_weapon_damage")), bDeficit ? 80.0f : 0.0f, 0.01f);
		TestEqual(FString::Printf(TEXT("%s, a row that stands above half health gives"), Who),
				  Player.Stat(TEXT("debuffs_do_not_expire")), bDeficit ? 0.0f : 1.0f, 0.01f);
		TestEqual(FString::Printf(TEXT("%s, the health bar counts"), Who),
				  UCataclysmCombatOverlay::HealthCountedOf(Player.Character) / Player.MaxHealth(),
				  bDeficit ? 0.45f : 0.7f, 0.001f);
		const float BlowOwingAQuarter = MasochistEditBlowTook(Graver, Player.Character, 100.0f);
		if (TestTrue(FString::Printf(TEXT("set-up: %s, the blow takes health"), Who), BlowOwingNothing > 1.0f))
		{
			TestEqual(FString::Printf(TEXT("%s, Grave Touch's blow is this much larger"), Who),
					  BlowOwingAQuarter / BlowOwingNothing, bDeficit ? 1.5f : 1.0f, 0.01f);
		}
	}

	TestEqual(TEXT("the bar's words name the health counted when it is less"),
			  UCataclysmCombatOverlay::CountsAsTextFor(350.0f, 225.0f), FString(TEXT(", counts as 225")));
	TestTrue(TEXT("and only then"), UCataclysmCombatOverlay::CountsAsTextFor(350.0f, 350.0f).IsEmpty());
	TestEqual(TEXT("a debt of more than all of it counts as nought"),
			  UCataclysmCombatOverlay::CountsAsTextFor(350.0f, 0.0f), FString(TEXT(", counts as 0")));
	TestTrue(TEXT("a bar whose counted health cannot be read says nothing more"),
			 UCataclysmCombatOverlay::CountsAsTextFor(350.0f, -1.0f).IsEmpty());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmMasochistEditDeficitCrossingTest,
	"Cataclysm.MasochistTreeEdit.OwingMoreUnderDeficitCanDropYouBelowRockBottomsLine",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Rock Bottom beside Deficit: a player at 30% health who begins to owe 15% counts as being at 15%, which is a fall below
 * a fifth, so the whole debt is cleared, 50 Fervour comes and the next debt waits its own three seconds. THE CONTROL is
 * the same debt without Deficit, which crosses nothing.
 */
bool FCataclysmMasochistEditDeficitCrossingTest::RunTest(const FString&)
{
	using namespace CataclysmMasochistTreeEditTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const FMasochistEditPlayer Player(World);
	if (!TestTrue(TEXT("set-up: a possessed player"), Player.IsUsable()))
	{
		return false;
	}

	Player.Take({{TEXT("Masochist_capstone_50"), 1, 1}, {TEXT("Masochist_capstone_100"), 1, 2}});
	Player.SetHealthShare(0.3f);
	UCataclysmHealthDebt::Defer(Player.System, Player.MaxHealth() * 0.15f);
	TestEqual(TEXT("control: without Deficit the debt stands"), Player.OwedShare(), 0.15f, 0.001f);
	TestEqual(TEXT("control: and no Fervour comes"), Player.Fervour(), 0.0f, 0.01f);

	Player.Take({{TEXT("Masochist_capstone_50"), 1, 1}, {TEXT("Masochist_capstone_100"), 1, 1}});
	Player.SetHealthShare(0.3f);
	UCataclysmHealthDebt::Defer(Player.System, Player.MaxHealth() * 0.15f);
	TestEqual(TEXT("with Deficit the debt itself crosses the line and is cleared"), Player.OwedShare(), 0.0f, 0.0001f);
	TestEqual(TEXT("and the 50 Fervour comes"), Player.Fervour(), 50.0f, 0.01f);
	TestEqual(TEXT("no health was taken"), Player.HealthShare(), 0.3f, 0.001f);
	TestTrue(TEXT("nothing is left to fall due"), Player.System->HealthDebtDueAt() < 0.0f);

	MasochistEditPass(World, 2.0f);
	UCataclysmHealthDebt::Defer(Player.System, Player.MaxHealth() * 0.05f);
	TestEqual(TEXT("a debt begun two seconds later falls due three seconds after that"),
			  Player.System->HealthDebtDueAt() - static_cast<float>(World->GetTimeSeconds()),
			  UCataclysmHealthDebt::DelaySeconds, 0.01f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmMasochistEditClearedWhileDrainingTest,
	"Cataclysm.MasochistTreeEdit.ADebtRockBottomClearsWhileItDrainsStaysCleared",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The fault this change found in `DrainIfDue`: the step's own write of health crosses Rock Bottom's line, the debt is
 * cleared inside that write, and the next line wrote the rest of it back. Without Deficit, so the line is crossed by the
 * drain alone: 20.5% health, a debt of 30%, and one quarter-second step of a five-second drain, which takes 1.5%.
 */
bool FCataclysmMasochistEditClearedWhileDrainingTest::RunTest(const FString&)
{
	using namespace CataclysmMasochistTreeEditTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const FMasochistEditPlayer Player(World);
	if (!TestTrue(TEXT("set-up: a possessed player"), Player.IsUsable()))
	{
		return false;
	}
	Player.Take({{TEXT("Masochist_capstone_50"), 1, 1}});
	Player.SetHealthShare(0.205f);
	UCataclysmHealthDebt::Defer(Player.System, Player.MaxHealth() * 0.3f);
	MasochistEditPass(World, UCataclysmHealthDebt::DelaySeconds);
	if (!TestTrue(TEXT("set-up: the debt is due"), Player.System->IsHealthDebtDue()))
	{
		return false;
	}
	const float Taken = UCataclysmHealthDebt::DrainIfDue(Player.Character, 0.25f);
	TestEqual(TEXT("the step takes a twentieth of the debt"), Taken / Player.MaxHealth(), 0.015f, 0.0005f);
	TestEqual(TEXT("which leaves 19% health, below the line"), Player.HealthShare(), 0.19f, 0.001f);
	TestEqual(TEXT("so the 50 Fervour comes"), Player.Fervour(), 50.0f, 0.01f);
	TestEqual(TEXT("and the rest of the debt is gone"), Player.OwedShare(), 0.0f, 0.0001f);
	TestEqual(TEXT("so the next step takes nothing"), UCataclysmHealthDebt::DrainIfDue(Player.Character, 0.25f), 0.0f, 0.001f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmMasochistEditPayingCrossesNothingTest,
	"Cataclysm.MasochistTreeEdit.PayingADebtUnderDeficitCrossesNoLineOfHealth",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Health and debt fall by the same amount, so the level health counts at stands still while a debt is paid: 60% health
 * owing 15% counts as 45% before, during and after. Health falls in one write and the debt in the next, so a rule on a
 * line at 44.5% would hear each of the twenty steps cross it if the first write were judged alone. THE CONTROL is a real
 * loss afterwards, which that rule does hear.
 */
bool FCataclysmMasochistEditPayingCrossesNothingTest::RunTest(const FString&)
{
	using namespace CataclysmMasochistTreeEditTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const FMasochistEditPlayer Player(World);
	if (!TestTrue(TEXT("set-up: a possessed player"), Player.IsUsable()))
	{
		return false;
	}
	Player.Take({{TEXT("Masochist_capstone_100"), 1, 1}});
	Player.SetHealthShare(0.6f);
	UCataclysmHealthDebt::Defer(Player.System, Player.MaxHealth() * 0.15f);
	FCataclysmPoolAction BelowTheLine = MasochistEditCountOn(TEXT("health_falls_below"));
	BelowTheLine.EventValue = 44.5f;
	Player.System->SetPoolActions({BelowTheLine});

	MasochistEditPass(World, UCataclysmHealthDebt::DelaySeconds);
	for (int32 Step = 0; Step < 24; ++Step)
	{
		UCataclysmHealthDebt::DrainIfDue(Player.Character, 0.25f);
		MasochistEditPass(World, 0.25f);
	}
	TestEqual(TEXT("the whole debt is paid"), Player.OwedShare(), 0.0f, 0.0001f);
	TestEqual(TEXT("out of health"), Player.HealthShare(), 0.45f, 0.001f);
	TestEqual(TEXT("health still counts as 45%"), UCataclysmHealthDebt::HealthCountedPercent(Player.System), 45.0f, 0.1f);
	TestEqual(TEXT("and the line at 44.5% was never crossed"), MasochistEditHeard(Player, TEXT("health_falls_below")), 0);
	Player.SetHealthShare(0.4f);
	TestEqual(TEXT("control: a real loss crosses it"), MasochistEditHeard(Player, TEXT("health_falls_below")), 1);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmMasochistEditCopyStrengthTest,
	"Cataclysm.MasochistTreeEdit.ACopiedDebuffDoesToAnEnemyWhatItsTextSays",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * "A copy is as strong as the debuff's own text says." Each debuff is copied onto a creature of its own, which has 100 attack
 * damage, 40 resistance and 60,000 of its 100,000 health. THE CONTROL IS THE SAME FIGURE READ BEFORE THE COPY. A debuff
 * written for a player moves nothing on a creature and is carried all the same, for as long as the game lays it.
 */
bool FCataclysmMasochistEditCopyStrengthTest::RunTest(const FString&)
{
	using namespace CataclysmMasochistTreeEditTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const FMasochistEditPlayer Player(World);
	if (!TestTrue(TEXT("set-up: a possessed player"), Player.IsUsable()))
	{
		return false;
	}
	Player.Take({});

	const FGameplayAttribute Attack = Combat::GetAttackDamageAttribute();
	const FGameplayAttribute Resistance = UCataclysmAllResistanceAttributeSet::GetAllResistanceAttribute();
	const FGameplayAttribute LessHealing = Vital::GetHealingReceivedReductionAttribute();
	int32 Row = 0;
	const auto Fresh = [World, &Row, &Attack, &Resistance]()
	{
		ACataclysmEnemyCharacter* Made = MasochistEditCreatureAt(World, 4.0f, 4.0f * ++Row);
		if (Made)
		{
			Made->GetAbilitySystemComponent()->SetNumericAttributeBase(Attack, 100.0f);
			Made->GetAbilitySystemComponent()->SetNumericAttributeBase(Resistance, 40.0f);
			Made->GetAbilitySystemComponent()->SetNumericAttributeBase(Vital::GetHealthAttribute(), 60000.0f);
		}
		return Made;
	};

	struct FCopied
	{
		const TCHAR* Debuff;
		FGameplayAttribute Moves;
		float Before;
		float After;
		float Seconds;
	};
	const FCopied Moving[] = {
		{TEXT("Weaken"), Attack, 100.0f, 80.0f, 5.0f},
		{TEXT("Shred"), Resistance, 40.0f, 30.0f, 6.0f},
		{TEXT("Abyssal Aura"), Resistance, 40.0f, 15.0f, 2.0f},
		{TEXT("Battle Cry"), Resistance, 40.0f, 15.0f, 5.0f},
		{TEXT("Haunting"), Resistance, 40.0f, 15.0f, 5.0f},
		{TEXT("Starving Aura"), LessHealing, 0.0f, 50.0f, 2.0f},
		{TEXT("Lingering Decay"), LessHealing, 0.0f, 50.0f, 2.0f},
	};
	for (const FCopied& Each : Moving)
	{
		ACataclysmEnemyCharacter* Creature = Fresh();
		const FGameplayTag Debuff = UCataclysmSkillShapes::StatusTagFor(Each.Debuff);
		if (!TestTrue(FString::Printf(TEXT("set-up: a creature for %s"), Each.Debuff), Creature && Debuff.IsValid()))
		{
			return false;
		}
		TestEqual(FString::Printf(TEXT("%s: before the copy"), Each.Debuff), MasochistEditRead(Creature, Each.Moves),
				  Each.Before, 0.01f);
		TestTrue(FString::Printf(TEXT("%s: the copy lands"), Each.Debuff),
				 UCataclysmContagion::SpreadOne(Player.Character, Creature, Debuff));
		TestEqual(FString::Printf(TEXT("%s: and does what its text says"), Each.Debuff),
				  MasochistEditRead(Creature, Each.Moves), Each.After, 0.01f);
		TestTrue(FString::Printf(TEXT("%s: the creature carries it"), Each.Debuff),
				 UCataclysmSkillEffects::HasTag(Creature, Debuff));
		TestEqual(FString::Printf(TEXT("%s: for its own seconds"), Each.Debuff), MasochistEditSecondsLeft(Creature, Debuff),
				  Each.Seconds, 0.01f);
	}

	// A SLOW IS READ OFF THE NAME, by its row's strength.
	ACataclysmEnemyCharacter* Slowed = Fresh();
	UCataclysmContagion::SpreadOne(Player.Character, Slowed, UCataclysmSkillShapes::StatusTagFor(TEXT("Cripple")));
	TestEqual(TEXT("Cripple: 30% slower"), UCataclysmSkillEffects::CrippleMultiplierOn(Slowed), 0.7f, 0.001f);
	ACataclysmEnemyCharacter* Withered = Fresh();
	UCataclysmContagion::SpreadOne(Player.Character, Withered, UCataclysmSkillShapes::StatusTagFor(TEXT("Wither")));
	TestEqual(TEXT("Wither: 30% slower"), UCataclysmSkillEffects::WitherMultiplierOn(Withered), 0.7f, 0.001f);

	// MORTAL REMINDER HOLDS HEALING TO THE HEALTH THE CREATURE HAS NOW.
	ACataclysmEnemyCharacter* Reminded = Fresh();
	TestEqual(TEXT("Mortal Reminder: no ceiling before the copy"),
			  UCataclysmEnemyModifiers::RecoveryCeilingOn(*Reminded->GetAbilitySystemComponent()), -1.0f, 0.01f);
	TestTrue(TEXT("Mortal Reminder: the copy lands"),
			 UCataclysmContagion::SpreadOne(Player.Character, Reminded,
											UCataclysmSkillShapes::StatusTagFor(TEXT("Mortal Reminder"))));
	TestEqual(TEXT("Mortal Reminder: and holds its healing to the health it has"),
			  UCataclysmEnemyModifiers::RecoveryCeilingOn(*Reminded->GetAbilitySystemComponent()), 60000.0f, 0.5f);

	// WRITTEN FOR A PLAYER: the name alone, and it counts.
	const TPair<const TCHAR*, float> NamesOnly[] = {
		{TEXT("Infernal Brand"), 8.0f}, {TEXT("Withering"), 8.0f}, {TEXT("Touch of Nothing"), 8.0f},
		{TEXT("Final Curse"), 5.0f}, {TEXT("Soul Tether"), 4.0f}, {TEXT("Beguiling"), 2.0f},
	};
	for (const TPair<const TCHAR*, float>& Each : NamesOnly)
	{
		ACataclysmEnemyCharacter* Creature = Fresh();
		const FGameplayTag Debuff = UCataclysmSkillShapes::StatusTagFor(Each.Key);
		TestTrue(FString::Printf(TEXT("%s: the copy lands"), Each.Key),
				 UCataclysmContagion::SpreadOne(Player.Character, Creature, Debuff));
		TestEqual(FString::Printf(TEXT("%s: for as long as the game lays it"), Each.Key),
				  MasochistEditSecondsLeft(Creature, Debuff), Each.Value, 0.01f);
		TestEqual(FString::Printf(TEXT("%s: and it is one debuff on the creature"), Each.Key),
				  UCataclysmDebuffs::CountOn(Creature->GetAbilitySystemComponent()), 1);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmMasochistEditDoctrineMadeFleshTest,
	"Cataclysm.MasochistTreeEdit.DoctrineMadeFleshGivesEveryDebuffButAStunAndMadnessToEnemiesNearYou",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * "Every second, every debuff on you except a stun or Madness is also put on each enemy within 6 metres, for 2 seconds."
 *
 * The player carries a Weaken, an Infernal Brand, a stun and a Madness for half a minute; one creature stands five metres
 * off and one eight. The clock runs, so the player's own step does the copying. Then the player walks away and the copies
 * end. THE CONTROL IS THE SAME PLAYER WITHOUT THE OPTION, in a world of its own.
 */
bool FCataclysmMasochistEditDoctrineMadeFleshTest::RunTest(const FString&)
{
	using namespace CataclysmMasochistTreeEditTest;

	const FGameplayTag Weaken = UCataclysmSkillShapes::StatusTagFor(TEXT("Weaken"));
	const FGameplayTag Brand = UCataclysmSkillShapes::StatusTagFor(TEXT("Infernal Brand"));
	const FGameplayTag Stunned = UCataclysmSkillEffects::StunnedTag();
	const FGameplayTag Madness = UCataclysmTeams::MadnessTag();
	if (!TestTrue(TEXT("set-up: the four names"),
				  Weaken.IsValid() && Brand.IsValid() && Stunned.IsValid() && Madness.IsValid()))
	{
		return false;
	}

	for (const bool bHeld : {false, true})
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!TestNotNull(TEXT("a world"), World))
		{
			return false;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		const FMasochistEditPlayer Player(World);
		ACataclysmEnemyCharacter* Near = MasochistEditCreatureAt(World, 5.0f, 0.0f);
		ACataclysmEnemyCharacter* Far = MasochistEditCreatureAt(World, -8.0f, 0.0f);
		if (!TestTrue(TEXT("set-up: a possessed player and two creatures"), Player.IsUsable() && Near && Far))
		{
			return false;
		}
		Near->GetAbilitySystemComponent()->SetNumericAttributeBase(Combat::GetAttackDamageAttribute(), 100.0f);
		TArray<FMasochistEditPick> Picks;
		if (bHeld)
		{
			Picks.Add({TEXT("Masochist_capstone_100"), 1, 3});
		}
		Player.Take(Picks);
		for (const FGameplayTag& Each : {Weaken, Brand, Stunned, Madness})
		{
			if (!TestTrue(FString::Printf(TEXT("set-up: the player carries %s"), *Each.ToString()),
						  UCataclysmSkillEffects::ApplyTagForDuration(Far, Player.Character, Each, 30.0f)))
			{
				return false;
			}
		}

		CataclysmTestWorld::RunClock(World, 1.1f);
		if (!bHeld)
		{
			TestEqual(TEXT("control: without the option the creature near you carries nothing"),
					  UCataclysmDebuffs::CountOn(Near->GetAbilitySystemComponent()), 0);
			continue;
		}

		TestTrue(TEXT("after a second the creature near you carries your Weaken"),
				 UCataclysmSkillEffects::HasTag(Near, Weaken));
		TestEqual(TEXT("and deals a fifth less for it"), MasochistEditRead(Near, Combat::GetAttackDamageAttribute()), 80.0f,
				  0.01f);
		TestTrue(TEXT("and carries your Infernal Brand"), UCataclysmSkillEffects::HasTag(Near, Brand));
		TestTrue(TEXT("for 2 seconds, of which some have passed"), MasochistEditSecondsLeft(Near, Weaken) > 1.0f
																	   && MasochistEditSecondsLeft(Near, Weaken) <= 2.0f);
		TestFalse(TEXT("it is not stunned"), UCataclysmSkillEffects::HasTag(Near, Stunned));
		TestFalse(TEXT("nor maddened"), UCataclysmSkillEffects::HasTag(Near, Madness));
		TestEqual(TEXT("the creature eight metres off carries nothing"),
				  UCataclysmDebuffs::CountOn(Far->GetAbilitySystemComponent()), 0);

		CataclysmTestWorld::RunClock(World, 3.0f);
		TestTrue(TEXT("three seconds later it still carries it, for it stands near you"),
				 UCataclysmSkillEffects::HasTag(Near, Weaken));

		Player.Character->SetActorLocation(FVector(0.0f, 40.0f * MasochistEditMetre, 0.0f));
		CataclysmTestWorld::RunClock(World, 2.2f);
		TestEqual(TEXT("two seconds after you left it carries nothing"),
				  UCataclysmDebuffs::CountOn(Near->GetAbilitySystemComponent()), 0);
		TestEqual(TEXT("and deals its whole damage again"), MasochistEditRead(Near, Combat::GetAttackDamageAttribute()),
				  100.0f, 0.01f);

		// THE SAME TWO EXCEPTIONS FOR BEACON OF DESPAIR AND CONTAGIOUS TORMENT, which choose from the same list; a
		// dying enemy's Madness may still pass.
		TestTrue(TEXT("a dying carrier may pass a Madness on"),
				 UCataclysmContagion::EverySpreadable(Player.System).Contains(Madness));
		TestFalse(TEXT("and you may not"), UCataclysmContagion::EveryGivable(Player.System).Contains(Madness));
		TestFalse(TEXT("nor a stun"), UCataclysmContagion::EveryGivable(Player.System).Contains(Stunned));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmMasochistEditStunEndsTest,
	"Cataclysm.MasochistTreeEdit.CeaselessPenanceHoldsEveryDebuffButAStun",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * "Debuffs on you, except a stun, no longer expire while you are above 50% health." A stun and a Weaken of two seconds
 * each on a player at full health, and three seconds of the clock. THE CONTROL IS BELOW HALF HEALTH, where the Weaken ends.
 */
bool FCataclysmMasochistEditStunEndsTest::RunTest(const FString&)
{
	using namespace CataclysmMasochistTreeEditTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const FMasochistEditPlayer Player(World);
	ACataclysmEnemyCharacter* Enemy = MasochistEditCreatureAt(World, 20.0f, 0.0f);
	const FGameplayTag Weaken = UCataclysmSkillShapes::StatusTagFor(TEXT("Weaken"));
	const FGameplayTag Stunned = UCataclysmSkillEffects::StunnedTag();
	if (!TestTrue(TEXT("set-up: a possessed player and an enemy"), Player.IsUsable() && Enemy != nullptr))
	{
		return false;
	}
	Player.Take({{TEXT("Masochist_capstone_50"), 1, 3}});
	TestTrue(TEXT("set-up: the player is stunned"),
			 UCataclysmSkillEffects::ApplyStun(Enemy, Player.Character, 2.0f, /*DamageDealt=*/0.0f, /*bStunIsDesigned=*/true));
	TestTrue(TEXT("set-up: and weakened"),
			 UCataclysmSkillEffects::ApplyTagForDuration(Enemy, Player.Character, Weaken, 2.0f));
	TestTrue(TEXT("set-up: it carries both"), UCataclysmSkillEffects::HasTag(Player.Character, Stunned)
												  && UCataclysmSkillEffects::HasTag(Player.Character, Weaken));

	CataclysmTestWorld::RunClock(World, 3.0f);
	TestFalse(TEXT("above half health the stun has ended"), UCataclysmSkillEffects::HasTag(Player.Character, Stunned));
	TestTrue(TEXT("and the Weaken has not"), UCataclysmSkillEffects::HasTag(Player.Character, Weaken));

	Player.SetHealthShare(0.3f);
	CataclysmTestWorld::RunClock(World, 2.3f);
	TestFalse(TEXT("control: below half health the Weaken ends too"), UCataclysmSkillEffects::HasTag(Player.Character, Weaken));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmMasochistEditCommunionTest,
	"Cataclysm.MasochistTreeEdit.CommunionOfPainTurnsASecondsOverflowingFervourIntoANova",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * "Every second, Fervour gained above your maximum becomes a nova that deals 5% of your weapon damage for each Fervour, up to
 * 100%, to enemies within 6 metres. The rest is lost. It is not a hit."
 *
 * Fervour is gained through `UCataclysmFervour::RaisePool`, which every gain goes through, and the clock runs, so the
 * player's own step releases the nova. One creature stands five metres off and one seven. THE CONTROLS are the gain that
 * fits, which releases nothing, and the same gains without the keystone.
 */
bool FCataclysmMasochistEditCommunionTest::RunTest(const FString&)
{
	using namespace CataclysmMasochistTreeEditTest;

	for (const bool bHeld : {false, true})
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!TestNotNull(TEXT("a world"), World))
		{
			return false;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		const CataclysmTestWorld::FScopedCritRoll EveryBlowThatMay(0.0f);
		const FMasochistEditPlayer Player(World);
		ACataclysmEnemyCharacter* Near = MasochistEditCreatureAt(World, 5.0f, 0.0f);
		ACataclysmEnemyCharacter* Far = MasochistEditCreatureAt(World, -7.0f, 0.0f);
		if (!TestTrue(TEXT("set-up: a possessed player and two creatures"), Player.IsUsable() && Near && Far))
		{
			return false;
		}
		TArray<FMasochistEditPick> Picks;
		if (bHeld)
		{
			Picks.Add({TEXT("Masochist_keystone_spine_001"), 1, 0});
		}
		Player.Take(Picks);
		const FMasochistEditBlows Heard(World, Player.Character);
		const auto TookInASecond = [World, &Player](ACataclysmEnemyCharacter* Creature, float Gained)
		{
			const float Before = MasochistEditHealthOf(Creature);
			UCataclysmFervour::RaisePool(Player.System, Gained);
			CataclysmTestWorld::RunClock(World, 1.0f);
			return Before - MasochistEditHealthOf(Creature);
		};

		// THE CLOCK IS MOVED FIRST TO JUST PAST A STEP, so that each second below holds one whole second's steps.
		CataclysmTestWorld::RunClock(World, 0.1f);
		Player.SetFervour(80.0f);
		TestEqual(TEXT("control: twenty Fervour that fit release nothing"), TookInASecond(Near, 20.0f), 0.0f, 0.1f);
		TestEqual(TEXT("ten above the maximum deal half of the 1,000 weapon damage, with the keystone alone"),
				  TookInASecond(Near, 10.0f), bHeld ? 500.0f : 0.0f, 0.5f);
		TestEqual(TEXT("sixty above it deal all of it and no more"), TookInASecond(Near, 60.0f), bHeld ? 1000.0f : 0.0f, 0.5f);
		TestEqual(TEXT("and a second without a gain deals nothing: the rest is lost"), TookInASecond(Near, 0.0f), 0.0f, 0.1f);
		TestEqual(TEXT("the pool stands at its maximum"), Player.Fervour(), 100.0f, 0.01f);
		TestEqual(TEXT("the creature seven metres off loses nothing"), MasochistEditHealthOf(Far), 100000.0f, 0.1f);
		TestEqual(TEXT("two novas, one blow each"), Heard.Blows, bHeld ? 2 : 0);
		TestEqual(TEXT("none of them a hit"), Heard.NotAHit, Heard.Blows);
		TestEqual(TEXT("and none a critical strike, whatever the roll"), Heard.Critical, 0);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmMasochistEditDoctrineOfPainTest,
	"Cataclysm.MasochistTreeEdit.DoctrineOfPainHurtsEachEnemyForEveryDebuffItSharesWithYou",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * "Every second, each enemy within 6 metres takes 15% of your weapon damage for each debuff on you that it also carries, up
 * to 100%."
 *
 * The player carries four debuffs that lower no figure of its own. Four creatures: one carries one of them, one all four,
 * one a debuff the player does not carry, and one all four but seven metres off. Then the same second with Vessel of
 * Plagues, under which each debuff on the player counts twice: eight, which the 100% stops.
 */
bool FCataclysmMasochistEditDoctrineOfPainTest::RunTest(const FString&)
{
	using namespace CataclysmMasochistTreeEditTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const CataclysmTestWorld::FScopedCritRoll EveryBlowThatMay(0.0f);
	const FMasochistEditPlayer Player(World);
	ACataclysmEnemyCharacter* One = MasochistEditCreatureAt(World, 5.0f, 0.0f);
	ACataclysmEnemyCharacter* Four = MasochistEditCreatureAt(World, 0.0f, 5.0f);
	ACataclysmEnemyCharacter* Other = MasochistEditCreatureAt(World, 0.0f, -5.0f);
	ACataclysmEnemyCharacter* Far = MasochistEditCreatureAt(World, -7.0f, 0.0f);
	if (!TestTrue(TEXT("set-up: a possessed player and four creatures"), Player.IsUsable() && One && Four && Other && Far))
	{
		return false;
	}
	const TCHAR* const Names[] = {TEXT("Infernal Brand"), TEXT("Withering"), TEXT("Beguiling"), TEXT("Soul Tether")};
	const auto Lay = [this](AActor* From, AActor* On, const TCHAR* Name)
	{
		TestTrue(FString::Printf(TEXT("set-up: %s is laid"), Name),
				 UCataclysmSkillEffects::ApplyTagForDuration(From, On, UCataclysmSkillShapes::StatusTagFor(Name), 600.0f));
	};
	for (const TCHAR* Name : Names)
	{
		Lay(Far, Player.Character, Name);
		Lay(Player.Character, Four, Name);
		Lay(Player.Character, Far, Name);
	}
	Lay(Player.Character, One, TEXT("Beguiling"));
	Lay(Player.Character, Other, TEXT("Cripple"));

	const auto Taken = [&Player](ACataclysmEnemyCharacter* Creature)
	{
		const float Before = MasochistEditHealthOf(Creature);
		UCataclysmNova::EachSecond(Player.Character);
		return Before - MasochistEditHealthOf(Creature);
	};
	Player.Take({});
	TestEqual(TEXT("control: without the keystone sharing debuffs deals nothing"), Taken(Four), 0.0f, 0.1f);

	Player.Take({{TEXT("Masochist_keystone_fl_kB"), 1, 0}});
	{
		const FMasochistEditBlows Heard(World, Player.Character);
		TestEqual(TEXT("one shared debuff deals 15% of the 1,000 weapon damage"), Taken(One), 150.0f, 0.1f);
		TestEqual(TEXT("two enemies near share one, so two blows"), Heard.Blows, 2);
		TestEqual(TEXT("and neither is a hit"), Heard.NotAHit, 2);
		TestEqual(TEXT("nor a critical strike, whatever the roll"), Heard.Critical, 0);
	}
	TestEqual(TEXT("four deal 60%"), Taken(Four), 600.0f, 0.1f);
	TestEqual(TEXT("control: a debuff you do not carry deals nothing"), MasochistEditHealthOf(Other), 100000.0f, 0.1f);
	TestEqual(TEXT("control: nor does any at seven metres"), MasochistEditHealthOf(Far), 100000.0f, 0.1f);

	Player.Take({{TEXT("Masochist_keystone_fl_kB"), 1, 0}, {TEXT("Masochist_keystone_fl_kA"), 1, 0}});
	TestEqual(TEXT("under Vessel of Plagues one counts twice, 30%"), Taken(One), 300.0f, 0.1f);
	TestEqual(TEXT("and four count eight, which stop at 100%"), Taken(Four), 1000.0f, 0.1f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmMasochistEditWoundsThatFeedTest,
	"Cataclysm.MasochistTreeEdit.WoundsThatFeedDealsWhatYourLifeLeechRestoredInTheSecond",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * "Every second, each enemy within 4 metres takes damage equal to the health your Life Leech restored in that second, up to
 * 100% of your weapon damage."
 *
 * A payment of leech is paid out by the player's own step while the clock runs. One creature stands three metres off and one
 * five. THE CONTROLS are the same payment without the keystone and a payment to a player at full health, which restores
 * nothing. The player's own regeneration heals it all the while and adds nothing to the figure.
 */
bool FCataclysmMasochistEditWoundsThatFeedTest::RunTest(const FString&)
{
	using namespace CataclysmMasochistTreeEditTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const CataclysmTestWorld::FScopedCritRoll EveryBlowThatMay(0.0f);
	const FMasochistEditPlayer Player(World);
	ACataclysmEnemyCharacter* Near = MasochistEditCreatureAt(World, 3.0f, 0.0f);
	ACataclysmEnemyCharacter* Far = MasochistEditCreatureAt(World, -5.0f, 0.0f);
	if (!TestTrue(TEXT("set-up: a possessed player and two creatures"), Player.IsUsable() && Near && Far))
	{
		return false;
	}
	const auto TookFrom = [World, &Player, Near](float Leech, float HealthShare)
	{
		Player.SetHealthShare(HealthShare);
		FCataclysmLeechPayment Payment;
		Payment.Pool = ECataclysmLeechPool::Health;
		Payment.Remaining = Leech;
		Payment.SecondsLeft = 0.5f;
		Player.System->AddLeechPayment(Payment);
		const float Before = MasochistEditHealthOf(Near);
		CataclysmTestWorld::RunClock(World, 1.0f);
		return Before - MasochistEditHealthOf(Near);
	};

	Player.Take({});
	CataclysmTestWorld::RunClock(World, 0.1f);
	TestEqual(TEXT("control: without the keystone leech harms nobody"), TookFrom(300.0f, 0.5f), 0.0f, 0.1f);

	Player.Take({{TEXT("Masochist_keystone_fc_kB"), 1, 0}});
	{
		const FMasochistEditBlows Heard(World, Player.Character);
		TestEqual(TEXT("300 health leeched back is 300 damage to the enemy near"), TookFrom(300.0f, 0.5f), 300.0f, 0.5f);
		TestEqual(TEXT("in one blow"), Heard.Blows, 1);
		TestEqual(TEXT("which is not a hit"), Heard.NotAHit, 1);
		TestEqual(TEXT("nor a critical strike, whatever the roll"), Heard.Critical, 0);
	}
	TestTrue(TEXT("set-up: the next payment restores more than the 1,000 weapon damage"), Player.MaxHealth() * 0.9f > 1100.0f);
	TestEqual(TEXT("more than your weapon damage stops at it"), TookFrom(1100.0f, 0.1f), 1000.0f, 0.5f);
	TestEqual(TEXT("control: leech with no room restores nothing and harms nobody"), TookFrom(300.0f, 1.0f), 0.0f, 0.1f);
	TestEqual(TEXT("the creature five metres off loses nothing"), MasochistEditHealthOf(Far), 100000.0f, 0.1f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmMasochistEditExsanguinateTest,
	"Cataclysm.MasochistTreeEdit.ExsanguinateStrikesTheThreeNearestEnemiesForWhatASkillCost",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * "When a skill costs health, paid or owed, it also strikes the three enemies nearest to you within 8 metres, each for 15% of
 * your weapon damage for every 1% of your maximum health it cost, up to 100%. These are hits, but not melee hits."
 *
 * Five creatures stand 2, 4, 6, 7 and 9 metres off. The skill used is a test's own, whose projectile does not move while no
 * actor ticks, so what the creatures lose is the strikes'. What a whole hit of the player's deals is measured first and the
 * strikes are compared with it. THE CONTROL is the same skill without the keystone.
 */
bool FCataclysmMasochistEditExsanguinateTest::RunTest(const FString&)
{
	using namespace CataclysmMasochistTreeEditTest;

	for (const bool bHeld : {false, true})
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!TestNotNull(TEXT("a world"), World))
		{
			return false;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		const CataclysmTestWorld::FScopedEvasionRoll EvadesWhatItMay(0.0f);
		const FMasochistEditPlayer Player(World);
		ACataclysmEnemyCharacter* const Creatures[] = {
			MasochistEditCreatureAt(World, 0.0f, 2.0f), MasochistEditCreatureAt(World, 0.0f, -4.0f),
			MasochistEditCreatureAt(World, -6.0f, 0.0f), MasochistEditCreatureAt(World, 0.0f, 7.0f),
			MasochistEditCreatureAt(World, 0.0f, -9.0f)};
		for (ACataclysmEnemyCharacter* Each : Creatures)
		{
			if (!TestTrue(TEXT("set-up: a possessed player and five creatures"), Player.IsUsable() && Each != nullptr))
			{
				return false;
			}
		}
		// ALL TEN POINTS OF DEFERRED PAYMENT, so the whole cost is owed: "paid or owed".
		TArray<FMasochistEditPick> Picks = {{TEXT("Masochist_basic_bt_a0"), 10, 0}};
		if (bHeld)
		{
			Picks.Add({TEXT("Masochist_keystone_bt_kB"), 1, 0});
		}
		Player.Take(Picks);
		const float WholeHit = Player.Strike(Creatures[0]);
		TestTrue(TEXT("set-up: a whole hit of the player's takes health"), WholeHit > 0.0f);

		const auto LostToASkill = [&](float CostPercent, ECataclysmAbilitySlot Slot, TArray<float>& Lost)
		{
			TArray<float> Before;
			for (ACataclysmEnemyCharacter* Each : Creatures)
			{
				Each->GetAbilitySystemComponent()->SetNumericAttributeBase(Combat::GetEvasionAttribute(), 60.0f);
				Before.Add(MasochistEditHealthOf(Each));
			}
			TestTrue(TEXT("set-up: the skill is used"), Player.UseASkill(Slot, CostPercent));
			Lost.Reset();
			for (int32 Index = 0; Index < Before.Num(); ++Index)
			{
				Lost.Add(Before[Index] - MasochistEditHealthOf(Creatures[Index]));
			}
		};
		TArray<float> Lost;
		const FMasochistEditBlows Heard(World, Player.Character);
		LostToASkill(4.0f, ECataclysmAbilitySlot::Special, Lost);
		TestEqual(TEXT("set-up: all of the cost is owed"), Player.OwedShare(), 0.04f, 0.0005f);
		for (int32 Index = 0; Index < 5; ++Index)
		{
			TestEqual(FString::Printf(TEXT("creature %d: 4%% of maximum health strikes the three nearest for 60%%"), Index + 1),
					  Lost[Index], bHeld && Index < 3 ? WholeHit * 0.6f : 0.0f, WholeHit * 0.002f);
		}
		TestEqual(TEXT("three hits"), Heard.Blows, bHeld ? 3 : 0);
		TestEqual(TEXT("which are hits"), Heard.NotAHit, 0);
		TestEqual(TEXT("but not melee hits"), Heard.Melee, 0);
		TestEqual(TEXT("and are not evaded"), Heard.Evaded, 0);

		LostToASkill(20.0f, ECataclysmAbilitySlot::Heavy, Lost);
		TestEqual(TEXT("20% of maximum health stops at a whole hit"), Lost[0], bHeld ? WholeHit : 0.0f, WholeHit * 0.002f);
		LostToASkill(0.0f, ECataclysmAbilitySlot::Movement, Lost);
		TestEqual(TEXT("control: a skill that costs no health strikes nobody"), Lost[0], 0.0f, 0.1f);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmMasochistEditBloodTitheTest,
	"Cataclysm.MasochistTreeEdit.BloodTitheTakesASecondOffEveryOtherCooldownForEachTenthOfHealthSkillsCost",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * "Each time your skills have cost 10% of your maximum health in total, paid or owed, 1 second is taken off the cooldown of
 * every skill except the one you just used."
 *
 * The Heavy and the Ultimate wait 30 seconds. Three skills are used that wait 20 seconds each: one costing 6% of maximum
 * health, one 6% again, which reaches 12, and one 29%, which with the 2 left over reaches 31. THE CONTROL is the same
 * without the keystone.
 */
bool FCataclysmMasochistEditBloodTitheTest::RunTest(const FString&)
{
	using namespace CataclysmMasochistTreeEditTest;

	for (const bool bHeld : {false, true})
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!TestNotNull(TEXT("a world"), World))
		{
			return false;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		const FMasochistEditPlayer Player(World);
		if (!TestTrue(TEXT("set-up: a possessed player"), Player.IsUsable()))
		{
			return false;
		}
		TArray<FMasochistEditPick> Picks = {{TEXT("Masochist_basic_bt_a0"), 5, 0}};
		if (bHeld)
		{
			Picks.Add({TEXT("Masochist_keystone_bt_kC"), 1, 0});
		}
		Player.Take(Picks);
		using ESlot = ECataclysmAbilitySlot;
		for (const ESlot Waiting : {ESlot::Heavy, ESlot::Ultimate})
		{
			UCataclysmGameplayAbility::ApplyCooldownEffect(Player.System, UCataclysmSkillSlots::CooldownTag(Waiting), 30.0f);
		}
		const auto Waits = [&Player](ESlot Slot)
		{ return MasochistEditSecondsLeft(Player.Character, UCataclysmSkillSlots::CooldownTag(Slot)); };
		/** Uses a skill of this slot that costs this share of maximum health, half of it owed, and waits 20 seconds. */
		const auto Use = [this, &Player](ESlot Slot, float CostPercent)
		{
			Player.SetHealthShare(1.0f);
			TestTrue(TEXT("set-up: the skill is used"), Player.UseASkill(Slot, CostPercent, /*CooldownSeconds=*/20.0f));
		};

		Use(ESlot::Special, 6.0f);
		const float ItsOwn = Waits(ESlot::Special);
		TestTrue(TEXT("set-up: the skill used waits for its own cooldown"), ItsOwn > 5.0f);
		TestEqual(TEXT("6% is not a tenth yet"), Waits(ESlot::Heavy), 30.0f, 0.01f);

		Use(ESlot::Movement, 6.0f);
		const float TheSecondOnes = Waits(ESlot::Movement);
		TestEqual(TEXT("12% in all takes a second off the Heavy"), Waits(ESlot::Heavy), bHeld ? 29.0f : 30.0f, 0.01f);
		TestEqual(TEXT("off the Ultimate"), Waits(ESlot::Ultimate), bHeld ? 29.0f : 30.0f, 0.01f);
		TestEqual(TEXT("and off the skill used before"), Waits(ESlot::Special), ItsOwn - (bHeld ? 1.0f : 0.0f), 0.01f);
		TestEqual(TEXT("but not off the one just used"), TheSecondOnes, ItsOwn, 0.01f);

		Use(ESlot::Support, 29.0f);
		TestEqual(TEXT("the 2 left over and 29 more take off three"), Waits(ESlot::Heavy), bHeld ? 26.0f : 30.0f, 0.01f);
		TestEqual(TEXT("off the one used before as well"), Waits(ESlot::Movement), ItsOwn - (bHeld ? 3.0f : 0.0f), 0.01f);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmMasochistEditFleshCraverTest,
	"Cataclysm.MasochistTreeEdit.FleshCraverGivesBackAQuarterOfTheHealthEnemyHitsTook",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * "Your melee hits give back, as Life Leech, a quarter of the health enemy hits took from you since your last melee hit,
 * counting only the last 5 seconds."
 *
 * Every blow on the player and by it is a real one. What is owed is read from the player's leech payments. THE CONTROLS are
 * the same without the keystone, a hit that is not melee, and a blow the player's own barrier took whole.
 */
bool FCataclysmMasochistEditFleshCraverTest::RunTest(const FString&)
{
	using namespace CataclysmMasochistTreeEditTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const FMasochistEditPlayer Player(World);
	ACataclysmEnemyCharacter* Enemy = MasochistEditCreatureAt(World, 1.0f, 0.0f);
	const FGameplayTag Melee = UCataclysmDamageCalculation::MeleeTag();
	if (!TestTrue(TEXT("set-up: a possessed player, an enemy and the melee tag"),
				  Player.IsUsable() && Enemy && Melee.IsValid()))
	{
		return false;
	}
	/** What one hit of the player's adds to the leech it is owed. */
	const auto OwedByAHit = [&Player, Enemy](const FGameplayTagContainer& Tags)
	{
		const auto Owed = [&Player]()
		{
			float Sum = 0.0f;
			for (const FCataclysmLeechPayment& Each : Player.System->GetLeechPayments())
			{
				Sum += Each.Pool == ECataclysmLeechPool::Health ? Each.Remaining : 0.0f;
			}
			return Sum;
		};
		const float Before = Owed();
		Player.Strike(Enemy, Tags);
		return Owed() - Before;
	};
	const FGameplayTagContainer AMeleeHit(Melee);

	Player.Take({});
	TestEqual(TEXT("set-up: an enemy's hit takes 400 health"), MasochistEditBlowTook(Enemy, Player.Character, 400.0f), 400.0f, 0.1f);
	TestEqual(TEXT("control: without the keystone a melee hit gives nothing back"), OwedByAHit(AMeleeHit), 0.0f, 0.01f);

	Player.Take({{TEXT("Masochist_keystone_fc_kC"), 1, 0}});
	TestEqual(TEXT("what was taken before the last melee hit is not counted"), OwedByAHit(AMeleeHit), 0.0f, 0.01f);
	MasochistEditBlowTook(Enemy, Player.Character, 400.0f);
	TestEqual(TEXT("control: a hit that is not melee gives nothing back"), OwedByAHit(FGameplayTagContainer()), 0.0f, 0.01f);
	TestEqual(TEXT("a melee hit gives back a quarter"), OwedByAHit(AMeleeHit), 100.0f, 0.1f);
	TestEqual(TEXT("and the next one nothing"), OwedByAHit(AMeleeHit), 0.0f, 0.01f);

	MasochistEditBlowTook(Enemy, Player.Character, 400.0f);
	MasochistEditPass(World, 3.0f);
	MasochistEditBlowTook(Enemy, Player.Character, 200.0f);
	MasochistEditPass(World, 3.0f);
	TestEqual(TEXT("of two hits three seconds apart only the one of the last five seconds counts"), OwedByAHit(AMeleeHit),
			  50.0f, 0.1f);

	Player.System->GrantTemporaryAbsorb(5000.0f);
	TestEqual(TEXT("set-up: a barrier takes the next hit whole"), MasochistEditBlowTook(Enemy, Player.Character, 400.0f), 0.0f, 0.1f);
	TestEqual(TEXT("control: a hit that took no health gives nothing back"), OwedByAHit(AMeleeHit), 0.0f, 0.01f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmMasochistEditStigmaticTest,
	"Cataclysm.MasochistTreeEdit.StigmaticGivesTheOldestDebuffForAThirdOfABigHit",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * "While you carry a debuff that a cleanse can remove, a hit that would take more than 10% of your maximum health removes the
 * oldest one and deals a third less damage, at most once every 5 seconds. The Breaking Point's Bleeding is never removed."
 *
 * The player carries an Infernal Brand, a second later a Soul Tether and a Beguiling after that. THE CONTROLS are the same
 * hit without the option, a hit of 8%, a second big hit within the 5 seconds, and one with no debuff left.
 */
bool FCataclysmMasochistEditStigmaticTest::RunTest(const FString&)
{
	using namespace CataclysmMasochistTreeEditTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const FMasochistEditPlayer Player(World);
	ACataclysmEnemyCharacter* Enemy = MasochistEditCreatureAt(World, 1.0f, 0.0f);
	if (!TestTrue(TEXT("set-up: a possessed player and an enemy"), Player.IsUsable() && Enemy != nullptr))
	{
		return false;
	}
	const TCHAR* const Names[] = {TEXT("Infernal Brand"), TEXT("Soul Tether"), TEXT("Beguiling")};
	for (const TCHAR* Name : Names)
	{
		TestTrue(FString::Printf(TEXT("set-up: %s is laid"), Name),
				 UCataclysmSkillEffects::ApplyTagForDuration(Enemy, Player.Character, UCataclysmSkillShapes::StatusTagFor(Name),
															 600.0f));
		MasochistEditPass(World, 1.0f);
	}
	const auto Carried = [&Player, &Names]()
	{
		FString Held;
		for (const TCHAR* Name : Names)
		{
			Held += Player.System->HasMatchingGameplayTag(UCataclysmSkillShapes::StatusTagFor(Name)) ? TEXT("1") : TEXT("0");
		}
		return Held;
	};
	/** What a hit worth this share of maximum health takes from a player at full health, as a share of it. */
	const auto Takes = [&Player, Enemy](float Share)
	{
		Player.SetHealthShare(1.0f);
		return MasochistEditBlowTook(Enemy, Player.Character, Player.MaxHealth() * Share) / Player.MaxHealth();
	};

	Player.Take({});
	TestEqual(TEXT("control: without the option a hit of 30% takes 30%"), Takes(0.3f), 0.3f, 0.001f);
	TestEqual(TEXT("and removes nothing"), Carried(), FString(TEXT("111")));

	Player.Take({{TEXT("Masochist_capstone_25"), 1, 3}});
	TestEqual(TEXT("control: a hit of 8% takes 8%"), Takes(0.08f), 0.08f, 0.001f);
	TestEqual(TEXT("and removes nothing"), Carried(), FString(TEXT("111")));
	TestEqual(TEXT("a hit of 30% takes 20%"), Takes(0.3f), 0.2f, 0.001f);
	TestEqual(TEXT("and removes the oldest debuff"), Carried(), FString(TEXT("011")));
	TestEqual(TEXT("the next within five seconds takes all of its 30%"), Takes(0.3f), 0.3f, 0.001f);
	TestEqual(TEXT("and removes nothing"), Carried(), FString(TEXT("011")));

	// AN ENERGY SHIELD OF A TENTH OF MAXIMUM HEALTH TAKES ITS SHARE FIRST, and the third less is of the whole hit.
	MasochistEditPass(World, 5.1f);
	Player.Set(Vital::GetMaxEnergyShieldAttribute(), Player.MaxHealth() * 0.1f);
	Player.Set(Vital::GetEnergyShieldAttribute(), Player.MaxHealth() * 0.1f);
	TestEqual(TEXT("five seconds later the next takes 10% from the shield and 10% from health"), Takes(0.3f), 0.1f, 0.001f);
	TestEqual(TEXT("the shield is empty"), Player.System->GetNumericAttribute(Vital::GetEnergyShieldAttribute()), 0.0f, 0.1f);
	TestEqual(TEXT("and the next oldest is gone"), Carried(), FString(TEXT("001")));

	MasochistEditPass(World, 5.1f);
	TestEqual(TEXT("the last debuff goes the same way"), Takes(0.3f), 0.2f, 0.001f);
	TestEqual(TEXT("and none is left"), Carried(), FString(TEXT("000")));
	MasochistEditPass(World, 5.1f);
	TestEqual(TEXT("control: with no debuff a hit of 30% takes 30%"), Takes(0.3f), 0.3f, 0.001f);

	// THE BREAKING POINT'S BLEEDING, laid by its own conversion: a hit to below half opens it, the next becomes Bleeding.
	Player.Take({{TEXT("Masochist_capstone_25"), 1, 3}, {TEXT("Masochist_basic_ll_b1"), 1, 0}});
	MasochistEditBlowTook(Enemy, Player.Character, Player.MaxHealth() * 0.55f);
	MasochistEditBlowTook(Enemy, Player.Character, Player.MaxHealth() * 0.05f);
	const FGameplayTag Bleed = UCataclysmDebuffs::BleedTag();
	TestTrue(TEXT("set-up: the player bleeds by The Breaking Point"), Player.System->HasMatchingGameplayTag(Bleed));
	MasochistEditPass(World, 4.0f);
	TestEqual(TEXT("with only that Bleeding a hit of 30% takes 30%"), Takes(0.3f), 0.3f, 0.001f);
	TestTrue(TEXT("and the Bleeding stays"), Player.System->HasMatchingGameplayTag(Bleed));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmMasochistEditBarrierFervourTest,
	"Cataclysm.MasochistTreeEdit.DamageABarrierTakesGivesFervourAsHealthLostDoes",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * "Damage to your energy shield or barrier counts as health lost."
 *
 * With the tree's first node, a hit of 30% of maximum health on a barrier that takes all of it, one that a barrier and
 * health share, and THE CONTROL, one that health takes alone, each give 30 Fervour.
 */
bool FCataclysmMasochistEditBarrierFervourTest::RunTest(const FString&)
{
	using namespace CataclysmMasochistTreeEditTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const FMasochistEditPlayer Player(World);
	ACataclysmEnemyCharacter* Enemy = MasochistEditCreatureAt(World, 1.0f, 0.0f);
	if (!TestTrue(TEXT("set-up: a possessed player and an enemy"), Player.IsUsable() && Enemy != nullptr))
	{
		return false;
	}
	Player.Take({{TEXT("Masochist_basic_spine_000"), 1, 0}});
	const auto GainedBehind = [&Player, Enemy](float BarrierShare)
	{
		Player.SetHealthShare(1.0f);
		Player.SetFervour(0.0f);
		Player.System->GrantTemporaryAbsorb(Player.MaxHealth() * BarrierShare);
		MasochistEditBlowTook(Enemy, Player.Character, Player.MaxHealth() * 0.3f);
		return Player.Fervour();
	};
	TestEqual(TEXT("control: 30% of maximum health lost gives 30"), GainedBehind(0.0f), 30.0f, 0.05f);
	TestEqual(TEXT("a barrier that takes all of it gives 30"), GainedBehind(0.3f), 30.0f, 0.05f);
	TestEqual(TEXT("set-up: and health lost none"), Player.HealthShare(), 1.0f, 0.001f);
	TestEqual(TEXT("a barrier that takes a third of it gives 30 with the health"), GainedBehind(0.1f), 30.0f, 0.05f);
	TestEqual(TEXT("set-up: and health lost the rest"), Player.HealthShare(), 0.8f, 0.001f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmMasochistEditGluttonTest,
	"Cataclysm.MasochistTreeEdit.GluttonKeepsHealingWithoutRoomInABarrierWhoseLimitFollowsYourFervour",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * "Healing you have no room for, except health regeneration, fills a barrier of up to 1% of your maximum health for every 5
 * Fervour you hold; the limit falls with your Fervour. It takes damage before your health and is lost 4 seconds after such
 * healing stops." Every heal here is offered at full health, so there is room for none of it. THE CONTROL is another option
 * of the same capstone, which keeps nothing.
 */
bool FCataclysmMasochistEditGluttonTest::RunTest(const FString&)
{
	using namespace CataclysmMasochistTreeEditTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const FMasochistEditPlayer Player(World);
	ACataclysmEnemyCharacter* Enemy = MasochistEditCreatureAt(World, 3.0f, 0.0f);
	if (!TestTrue(TEXT("set-up: a possessed player and an enemy"), Player.IsUsable() && Enemy != nullptr))
	{
		return false;
	}

	const auto HealAtFullHealth = [&Player](float Share, const FGameplayTag& Kind = FGameplayTag())
	{
		Player.SetHealthShare(1.0f);
		FGameplayTagContainer Tags;
		if (Kind.IsValid())
		{
			Tags.AddTag(Kind);
		}
		UCataclysmRegeneration::TopUp(*Player.System, Vital::GetHealthAttribute(), Vital::GetMaxHealthAttribute(),
									  Player.MaxHealth() * Share, Tags);
	};
	const auto Barrier = [&Player]() { return Player.System->LeechAbsorbHeld() / Player.MaxHealth(); };
	const auto Step = [&Player]() { Player.System->DecayLeechAbsorb(0.25f); };

	Player.Take({{TEXT("Masochist_capstone_100"), 1, 2}});
	Player.SetFervour(100.0f);
	HealAtFullHealth(0.3f, UCataclysmFervour::RegenerationTag());
	TestEqual(TEXT("health regeneration fills nothing"), Barrier(), 0.0f, 0.0001f);
	HealAtFullHealth(0.3f);
	TestEqual(TEXT("a heal of 30% fills it to the 20% that 100 Fervour allows"), Barrier(), 0.2f, 0.001f);
	TestEqual(TEXT("a blow of a twentieth takes no health"),
			  MasochistEditBlowTook(Enemy, Player.Character, Player.MaxHealth() * 0.05f), 0.0f, 0.01f);
	TestTrue(TEXT("but takes from the barrier"), Barrier() > 0.0f && Barrier() < 0.19f);

	Player.SetFervour(50.0f);
	Step();
	TestEqual(TEXT("at 50 Fervour the next step leaves 10%"), Barrier(), 0.1f, 0.001f);
	MasochistEditPass(World, 3.9f);
	Step();
	TestEqual(TEXT("3.9 seconds after the heal it still stands"), Barrier(), 0.1f, 0.001f);
	MasochistEditPass(World, 0.2f);
	Step();
	TestEqual(TEXT("and 4.1 seconds after it all of it is lost"), Barrier(), 0.0f, 0.0001f);

	HealAtFullHealth(0.05f, UCataclysmFervour::LeechTag());
	TestEqual(TEXT("life leech without room fills it too, once"), Barrier(), 0.05f, 0.001f);

	Player.Take({{TEXT("Masochist_capstone_100"), 1, 3}});
	Player.SetFervour(100.0f);
	Step();
	TestEqual(TEXT("control: without the option the barrier goes at the next step"), Barrier(), 0.0f, 0.0001f);
	HealAtFullHealth(0.3f);
	TestEqual(TEXT("control: and healing without room keeps nothing"), Barrier(), 0.0f, 0.0001f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmMasochistEditDeferredPaymentTest,
	"Cataclysm.MasochistTreeEdit.DeferredPaymentLowersTheDamageYouTakeForTheHealthYouOwe",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * "+0.1% Damage Reduction per point for every 5% of your maximum health you owe." Ten points and a debt of a quarter are
 * five steps of 1%, so a blow takes 5% less than it takes from the same player owing nothing. THE CONTROL owes the same
 * without the node.
 */
bool FCataclysmMasochistEditDeferredPaymentTest::RunTest(const FString&)
{
	using namespace CataclysmMasochistTreeEditTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const FMasochistEditPlayer Player(World);
	ACataclysmEnemyCharacter* Enemy = MasochistEditCreatureAt(World, 3.0f, 0.0f);
	if (!TestTrue(TEXT("set-up: a possessed player and an enemy"), Player.IsUsable() && Enemy != nullptr))
	{
		return false;
	}

	for (const bool bHeld : {true, false})
	{
		const TCHAR* Who = bHeld ? TEXT("with ten points") : TEXT("control, without the node");
		if (bHeld)
		{
			Player.Take({{TEXT("Masochist_basic_bt_a0"), 10, 0}});
		}
		else
		{
			Player.Take({});
		}
		const float ReductionBefore = Player.Stat(TEXT("damage_reduction"));
		const float OwingNothing = MasochistEditBlowTook(Enemy, Player.Character, 100.0f);
		Player.SetHealthShare(1.0f);
		Player.SetOwedShare(0.26f);
		TestEqual(FString::Printf(TEXT("%s, owing a quarter adds this much Damage Reduction"), Who),
				  Player.Stat(TEXT("damage_reduction")) - ReductionBefore, bHeld ? 5.0f : 0.0f, 0.01f);
		const float OwingAQuarter = MasochistEditBlowTook(Enemy, Player.Character, 100.0f);
		if (TestTrue(FString::Printf(TEXT("set-up: %s, the blow takes health"), Who), OwingNothing > 1.0f))
		{
			TestEqual(FString::Printf(TEXT("%s, and a blow takes this share of what it took"), Who),
					  OwingAQuarter / OwingNothing, bHeld ? 0.95f : 1.0f, 0.003f);
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmMasochistEditRollingDebtTest,
	"Cataclysm.MasochistTreeEdit.RollingDebtDelaysTheBleedingOfTheReckoning",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * "With The Reckoning, you begin to bleed out 0.5 seconds later per point." Six points are three seconds, counted from the
 * moment the debt comes to exceed health and anew each time it does. THE CONTROL holds The Reckoning alone and bleeds at
 * the first step.
 */
bool FCataclysmMasochistEditRollingDebtTest::RunTest(const FString&)
{
	using namespace CataclysmMasochistTreeEditTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const FMasochistEditPlayer Player(World);
	if (!TestTrue(TEXT("set-up: a possessed player"), Player.IsUsable()))
	{
		return false;
	}
	const auto Bleed = [&Player]() { return UCataclysmHealthDebt::DrainWhileDebtExceedsHealth(Player.Character, 0.25f); };

	Player.Take({{TEXT("Masochist_keystone_bt_kA"), 1, 0}});
	Player.SetHealthShare(0.3f);
	Player.SetOwedShare(0.5f);
	TestTrue(TEXT("control: with The Reckoning alone the first step bleeds"), Bleed() > 0.0f);

	Player.Take({{TEXT("Masochist_keystone_bt_kA"), 1, 0}, {TEXT("Masochist_basic_bt_a2"), 6, 0}});
	Player.SetHealthShare(0.3f);
	Player.SetOwedShare(0.5f);
	TestEqual(TEXT("with six points the first step takes nothing"), Bleed(), 0.0f, 0.001f);
	MasochistEditPass(World, 2.9f);
	TestEqual(TEXT("nor does one 2.9 seconds later"), Bleed(), 0.0f, 0.001f);
	MasochistEditPass(World, 0.2f);
	TestTrue(TEXT("one 3.1 seconds later does"), Bleed() > 0.0f);

	Player.SetHealthShare(0.6f);
	TestEqual(TEXT("health above the debt stops it"), Bleed(), 0.0f, 0.001f);
	Player.SetHealthShare(0.3f);
	TestEqual(TEXT("once the debt exceeds health again the wait begins anew"), Bleed(), 0.0f, 0.001f);
	MasochistEditPass(World, 3.1f);
	TestTrue(TEXT("for the same three seconds"), Bleed() > 0.0f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmMasochistEditLowLifeTest,
	"Cataclysm.MasochistTreeEdit.LowLifeCountsTheFirstHundredFervourTwiceAtLowHealth",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * "While you are at or below 35% health, the first 100 Fervour you hold count twice for everything that counts the Fervour
 * you hold. What you can spend, and when your Fervour is full, do not change." Scar Tissue lets the player hold 140. THE
 * CONTROL IS EVERY RULE READ AT HALF HEALTH FIRST: Carnage's more than 75 for a stack at a kill, the share of a full bar
 * Colossus's cast deals, a buff that grows with the Fervour held, and what the Fervour bar says.
 */
bool FCataclysmMasochistEditLowLifeTest::RunTest(const FString&)
{
	using namespace CataclysmMasochistTreeEditTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const FMasochistEditPlayer Player(World);
	if (!TestTrue(TEXT("set-up: a possessed player"), Player.IsUsable()))
	{
		return false;
	}
	Player.Take({{TEXT("Masochist_keystone_ll_kC"), 1, 0}, {TEXT("Masochist_basic_spine_008"), 8, 0}});
	const float Most = Player.System->GetNumericAttribute(Resource::GetMaxClassResourceAttribute());
	if (!TestEqual(TEXT("set-up: the player can hold 140 Fervour"), Most, 140.0f, 0.01f))
	{
		return false;
	}

	const FGameplayAbilitySpecHandle Handle = Player.System->GiveAbilityInSlot(
		UCataclysmSelfBuffSkill::StaticClass(), ECataclysmAbilitySlot::Support, /*Level=*/100, Player.Character);
	FGameplayAbilitySpec* Spec = Handle.IsValid() ? Player.System->FindAbilitySpecFromHandle(Handle) : nullptr;
	UCataclysmSelfBuffSkill* Buff = Spec ? Cast<UCataclysmSelfBuffSkill>(Spec->GetPrimaryInstance()) : nullptr;
	if (!TestNotNull(TEXT("set-up: a buff that counts the Fervour held"), Buff))
	{
		return false;
	}
	Buff->SkillName = TEXT("A buff of the test's own");
	Buff->Params = UCataclysmSkillShapes::ParseParams(TEXT("Duration=6; MoreDamagePer=0.25; ScalingSource=Fervour"));
	Player.SetHealthShare(0.5f);
	Player.SetFervour(40.0f);
	if (!TestTrue(TEXT("set-up: the buff goes up"),
				  Player.System->TryActivateAbility(Handle, /*bAllowRemoteActivation=*/false)))
	{
		return false;
	}

	for (const bool bLow : {false, true})
	{
		const TCHAR* Where = bLow ? TEXT("at 34% health") : TEXT("control, at half health");
		const float Counted = bLow ? 80.0f : 40.0f;
		Player.SetHealthShare(bLow ? 0.34f : 0.5f);
		TestEqual(FString::Printf(TEXT("%s, the pool holds"), Where), Player.Fervour(), 40.0f, 0.01f);
		TestEqual(FString::Printf(TEXT("%s, it counts as"), Where), Player.System->FervourCountedAsHeld(), Counted, 0.01f);
		TestEqual(FString::Printf(TEXT("%s, the Fervour bar counts"), Where),
				  UCataclysmCombatOverlay::FervourCountedOf(Player.Character), Counted, 0.01f);
		TestEqual(FString::Printf(TEXT("%s, a kill gives a stack of Carnage"), Where),
				  UCataclysmStacks::NoteEnemyKilled(Player.Character), bLow);
		TestEqual(FString::Printf(TEXT("%s, Colossus's cast deals this share"), Where), Player.System->ColossusShare(25.0f),
				  0.25f + 0.75f * Counted / Most, 0.001f);
		// THE REGENERATION STEP COUNTS IT AGAIN, because health moved and the pool did not.
		UCataclysmSkillTemplate::RecountFervourHeld(Player.Character);
		TestEqual(FString::Printf(TEXT("%s, a buff of 0.25%% for each Fervour held gives"), Where), Buff->GrantedIncrease,
				  Counted * 0.25f, 0.01f);
	}

	Player.SetFervour(120.0f);
	TestEqual(TEXT("only the first 100 count twice"), Player.System->FervourCountedAsHeld(), 220.0f, 0.01f);
	TestFalse(TEXT("120 of 140 is not a full bar, whatever it counts as"), Player.System->FervourBarIsFull());
	Player.SetFervour(Most);
	TestTrue(TEXT("control: 140 of 140 is"), Player.System->FervourBarIsFull());

	TestEqual(TEXT("the bar's words name the Fervour counted when it is more"),
			  UCataclysmCombatOverlay::CountsAsTextFor(40.0f, 80.0f), FString(TEXT(", counts as 80")));
	TestTrue(TEXT("and say nothing when both read the same"),
			 UCataclysmCombatOverlay::CountsAsTextFor(40.2f, 40.4f).IsEmpty());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmMasochistEditFlagellantTest,
	"Cataclysm.MasochistTreeEdit.FlagellantDealsTheRestOfYourDamageOverTimeAtOnceWhenItIsEnoughToKill",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * "When an enemy carries a debuff you also carry and your damage over time on it is enough to kill it, all that damage is
 * dealt at once. It deals no more than your damage over time had left to deal." WHAT IS ENOUGH IS MEASURED AND NOT WORKED
 * OUT: the same damage over time is paid at once to an enemy that survives it, and the enemies asked about hold a little
 * more health than that, or a little less.
 */
bool FCataclysmMasochistEditFlagellantTest::RunTest(const FString&)
{
	using namespace CataclysmMasochistTreeEditTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const FMasochistEditPlayer Player(World);
	const FGameplayTag Burn = UCataclysmSkillEffects::BurnTag();
	const FGameplayTag Poison = FGameplayTag::RequestGameplayTag(FName(TEXT("Keyword.DoT.Poison")), /*ErrorIfNotFound=*/false);
	if (!TestTrue(TEXT("set-up: a possessed player and both ailments"), Player.IsUsable() && Burn.IsValid() && Poison.IsValid()))
	{
		return false;
	}
	Player.Take({{TEXT("Masochist_keystone_fl_kC"), 1, 0}});

	// ONE ENEMY MORE, four ticks of 100 of each ailment on it, all the player's.
	float Metres = 0.0f;
	const auto Suffering = [World, &Player, &Metres](float Health, const TArray<FGameplayTag>& Ailments,
													 float Resistance = 0.0f, float Shield = 0.0f)
	{
		Metres += 8.0f;
		ACataclysmEnemyCharacter* Made = MasochistEditCreatureAt(World, Metres, 0.0f, Health);
		if (Made)
		{
			UAbilitySystemComponent* Its = Made->GetAbilitySystemComponent();
			Its->SetNumericAttributeBase(UCataclysmAllResistanceAttributeSet::GetAllResistanceAttribute(), Resistance);
			Its->SetNumericAttributeBase(Vital::GetMaxEnergyShieldAttribute(), Shield);
			Its->SetNumericAttributeBase(Vital::GetEnergyShieldAttribute(), Shield);
			for (const FGameplayTag& Each : Ailments)
			{
				UCataclysmSkillEffects::ApplyDamageOverTime(Player.Character, Made, /*DamagePerTick=*/100.0f,
															/*DurationSeconds=*/4.0f, Each, /*bScalesWithInstigator=*/false);
			}
		}
		return Made;
	};
	UCataclysmSkillEffects::ApplyDamageOverTime(Player.Character, Player.Character, 100.0f, 60.0f, Burn,
												/*bScalesWithInstigator=*/false);

	struct FFlagellantCase
	{
		const TCHAR* Name;
		TArray<FGameplayTag> Ailments;
		float Resistance;
		float Shield;
	};
	float BurnAlone = 0.0f;
	for (const FFlagellantCase& Each : {FFlagellantCase{TEXT("a burn"), {Burn}, 0.0f, 0.0f},
										FFlagellantCase{TEXT("a burn under half resistance"), {Burn}, 50.0f, 0.0f},
										FFlagellantCase{TEXT("a burn and a poison"), {Burn, Poison}, 0.0f, 0.0f},
										FFlagellantCase{TEXT("the two through an energy shield"), {Burn, Poison}, 0.0f, 150.0f}})
	{
		ACataclysmEnemyCharacter* Survivor = Suffering(100000.0f, Each.Ailments, Each.Resistance, Each.Shield);
		const float Before = MasochistEditHealthOf(Survivor);
		UCataclysmSkillEffects::DealRemainingDamageOverTime(Player.Character, Survivor, 100.0f, FGameplayTag(), /*bEndEach=*/true);
		const float Whole = Before - MasochistEditHealthOf(Survivor);
		if (!TestTrue(FString::Printf(TEXT("set-up: %s takes something at once"), Each.Name), Whole > 50.0f))
		{
			return false;
		}
		BurnAlone = BurnAlone > 0.0f ? BurnAlone : Whole;

		ACataclysmEnemyCharacter* Strong = Suffering(Whole * 1.05f, Each.Ailments, Each.Resistance, Each.Shield);
		ACataclysmEnemyCharacter* Weak = Suffering(Whole * 0.95f, Each.Ailments, Each.Resistance, Each.Shield);
		TestEqual(FString::Printf(TEXT("%s is not dealt at once to an enemy it would not kill"), Each.Name),
				  UCataclysmSkillEffects::DealAtOnceWhatWouldKill(Strong), 0);
		TestEqual(FString::Printf(TEXT("%s: and asking took nothing from it"), Each.Name), MasochistEditHealthOf(Strong),
				  Whole * 1.05f, 0.1f);
		TestTrue(FString::Printf(TEXT("%s: nor ended anything"), Each.Name), MasochistEditSecondsLeft(Strong, Burn) > 0.0f);
		TestEqual(FString::Printf(TEXT("%s is dealt at once to one it would kill"), Each.Name),
				  UCataclysmSkillEffects::DealAtOnceWhatWouldKill(Weak), Each.Ailments.Num());
		TestEqual(FString::Printf(TEXT("%s: which dies"), Each.Name), MasochistEditHealthOf(Weak), 0.0f, 0.001f);
	}

	ACataclysmEnemyCharacter* OnlyPoisoned = Suffering(BurnAlone * 0.5f, {Poison});
	TestEqual(TEXT("an enemy that carries no debuff the player carries is left alone"),
			  UCataclysmSkillEffects::DealAtOnceWhatWouldKill(OnlyPoisoned), 0);

	ACataclysmEnemyCharacter* Unhurt = Suffering(BurnAlone * 0.5f, {Burn});
	Unhurt->bCannotBeHurt = true;
	TestEqual(TEXT("so is one that no damage reaches"), UCataclysmSkillEffects::DealAtOnceWhatWouldKill(Unhurt), 0);
	TestTrue(TEXT("and it keeps its burn"), MasochistEditSecondsLeft(Unhurt, Burn) > 0.0f);

	Player.Set(Vital::GetHealthAttribute(), 50.0f);
	TestEqual(TEXT("the player's own burn on the player, which would kill, is not dealt at once"),
			  UCataclysmSkillEffects::DealAtOnceWhatWouldKill(Player.Character), 0);
	Player.SetHealthShare(1.0f);

	ACataclysmEnemyCharacter* OnItsStep = Suffering(BurnAlone * 0.5f, {Burn});
	CataclysmTestWorld::RunClock(World, 0.5f);
	TestEqual(TEXT("an enemy asks on its own regeneration step, before the burn's first tick"),
			  MasochistEditHealthOf(OnItsStep), 0.0f, 0.001f);

	Player.Take({});
	ACataclysmEnemyCharacter* Without = Suffering(BurnAlone * 0.5f, {Burn});
	TestTrue(TEXT("control: the player still burns"), MasochistEditSecondsLeft(Player.Character, Burn) > 0.0f);
	TestEqual(TEXT("control: without the keystone nothing is dealt at once"),
			  UCataclysmSkillEffects::DealAtOnceWhatWouldKill(Without), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmMasochistEditWaterToBloodTest,
	"Cataclysm.MasochistTreeEdit.WaterToBloodsCostIsAHealthCostLikeAnyOther",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * "All maximum mana is converted into added maximum health, and every ability costs health instead of mana. This is a health
 * cost like any other".
 *
 * A skill asks two fifths of maximum health in mana. What it takes gives Fervour through the tree's first node, is heard once
 * as a health cost, is taken before a share of current health, and is owed where Deferred Payment owes a cost. THE CONTROL IS
 * THE SAME SKILL WITHOUT THE OPTION: it takes mana, no health, and gives no Fervour.
 */
bool FCataclysmMasochistEditWaterToBloodTest::RunTest(const FString&)
{
	using namespace CataclysmMasochistTreeEditTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const FMasochistEditPlayer Player(World);
	if (!TestTrue(TEXT("set-up: a possessed player"), Player.IsUsable()))
	{
		return false;
	}
	FMasochistEditEvents Costs(Player.System, TEXT("health_cost"));
	const FMasochistEditPick First = {TEXT("Masochist_basic_spine_000"), 1, 0};
	const FMasochistEditPick Vow = {TEXT("Masochist_capstone_25"), 1, 1};

	/** One use from full health, and what it came to, in shares of maximum health. */
	const auto UseOne = [this, &Player, &Costs](const TCHAR* When, float HealthCostPercent, bool bFromHealth, float Taken,
												float Owed)
	{
		const float Asked = Player.MaxHealth() * 0.4f;
		const float ManaBefore = Player.Mana();
		const int32 HeardBefore = Costs.Count;
		if (!TestTrue(FString::Printf(TEXT("%s: the skill is used"), When),
					  Player.UseASkillAsking(ECataclysmAbilitySlot::Heavy, Asked, /*FervourAsked=*/0.0f, HealthCostPercent)))
		{
			return;
		}
		TestEqual(FString::Printf(TEXT("%s: the mana it takes"), When), ManaBefore - Player.Mana(),
				  bFromHealth ? 0.0f : Asked, 0.5f);
		TestEqual(FString::Printf(TEXT("%s: the health it takes at once"), When), 1.0f - Player.HealthShare(), Taken, 0.001f);
		TestEqual(FString::Printf(TEXT("%s: the health it owes"), When), Player.OwedShare(), Owed, 0.001f);
		TestEqual(FString::Printf(TEXT("%s: the Fervour it gives, for what is paid or owed"), When), Player.Fervour(),
				  (Taken + Owed) * 100.0f, 0.1f);
		TestEqual(FString::Printf(TEXT("%s: how often a health cost is heard"), When), Costs.Count - HeardBefore,
				  Taken + Owed > 0.0f ? 1 : 0);
	};

	Player.Take({First});
	UseOne(TEXT("control, without the option"), 0.0f, /*bFromHealth=*/false, 0.0f, 0.0f);
	Player.Take({First, Vow});
	UseOne(TEXT("with the option"), 0.0f, /*bFromHealth=*/true, 0.4f, 0.0f);
	// 5% OF THE 60% IT LEAVES, WHICH IS 3, AND NOT 5% OF THE WHOLE.
	Player.Take({First, Vow});
	UseOne(TEXT("costing a twentieth of current health beside"), 5.0f, /*bFromHealth=*/true, 0.43f, 0.0f);
	// HALF OF THE 40 IS OWED, SO 80 IS LEFT AND A TWENTIETH OF IT IS 4: 44 in all, half of it owed.
	Player.Take({First, Vow, {TEXT("Masochist_basic_bt_a0"), 5, 0}});
	UseOne(TEXT("owing half of every cost"), 5.0f, /*bFromHealth=*/true, 0.22f, 0.22f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmMasochistEditWaterToBloodLimitsTest,
	"Cataclysm.MasochistTreeEdit.WaterToBloodRefusesACostThatTakesYourLastHealthOrIsAboveYourMaximum",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * "...with two limits: a skill cannot be used when this cost would take your last health at once, or when it is higher than
 * your maximum health."
 *
 * WHAT IS OWED IS NOT TAKEN AT ONCE, so owing half of a cost halves what the first limit asks, and owing all of it leaves the
 * second alone. ROCK BOTTOM turns what cannot be paid into debt and lifts the first. THE LAST DROP makes the cost nothing
 * below 20% health and lifts both. AND A COST THAT WAS ALLOWED LEAVES A LAST HEALTH, though Death's Final Curse takes its 5%
 * between the check and the payment.
 */
bool FCataclysmMasochistEditWaterToBloodLimitsTest::RunTest(const FString&)
{
	using namespace CataclysmMasochistTreeEditTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const FMasochistEditPlayer Player(World);
	if (!TestTrue(TEXT("set-up: a possessed player"), Player.IsUsable()))
	{
		return false;
	}
	const FMasochistEditPick Vow = {TEXT("Masochist_capstone_25"), 1, 1};
	const TCHAR* const DeferredPayment = TEXT("Masochist_basic_bt_a0");

	const auto Refuses = [this, &Player](const TCHAR* When, float Held, float Asked)
	{
		Player.Set(Vital::GetHealthAttribute(), Held);
		TestFalse(FString::Printf(TEXT("%s: refused"), When),
				  Player.UseASkillAsking(ECataclysmAbilitySlot::Heavy, Asked));
		TestEqual(FString::Printf(TEXT("%s: and nothing is taken"), When), Player.Health(), Held, 0.01f);
	};
	const auto Allows = [this, &Player](const TCHAR* When, float Held, float Asked, float Left, float Owed)
	{
		Player.Set(Vital::GetHealthAttribute(), Held);
		TestTrue(FString::Printf(TEXT("%s: used"), When), Player.UseASkillAsking(ECataclysmAbilitySlot::Heavy, Asked));
		TestEqual(FString::Printf(TEXT("%s: the health it leaves"), When), Player.Health(), Left, 0.5f);
		TestEqual(FString::Printf(TEXT("%s: the health owed"), When), Player.OwedShare() * Player.MaxHealth(), Owed, 0.5f);
	};

	Player.Take({Vow});
	const float Most = Player.MaxHealth();
	const float Asks = Most * 0.4f;
	Refuses(TEXT("with one health less than it costs"), Asks - 1.0f, Asks);
	Allows(TEXT("with one health more than it costs"), Asks + 1.0f, Asks, 1.0f, 0.0f);

	Player.Take({Vow, {DeferredPayment, 5, 0}});
	Refuses(TEXT("owing half, with one health less than the other half"), Asks * 0.5f - 1.0f, Asks);
	Allows(TEXT("owing half, with one health more than the other half"), Asks * 0.5f + 1.0f, Asks, 1.0f, Asks * 0.5f);

	Player.Take({Vow, {DeferredPayment, 10, 0}});
	Allows(TEXT("owing all of it, at a tenth of maximum health"), Most * 0.1f, Most - 1.0f, Most * 0.1f, Most - 1.0f);
	Player.Take({Vow, {DeferredPayment, 10, 0}});
	Refuses(TEXT("owing all of it, above maximum health"), Most, Most + 1.0f);

	// ROCK BOTTOM, from a health already below the line it clears debt at, so only this cost's own debt is read.
	Player.Take({Vow, {TEXT("Masochist_capstone_50"), 1, 1}});
	Player.SetHealthShare(0.15f);
	Allows(TEXT("with Rock Bottom, at 15% health"), Most * 0.15f, Asks, 1.0f, Asks - (Most * 0.15f - 1.0f));
	Refuses(TEXT("with Rock Bottom, above maximum health"), Most * 0.15f, Most + 1.0f);

	Player.Take({Vow, {TEXT("Masochist_capstone_200"), 1, 1}});
	Refuses(TEXT("with The Last Drop, at 30% health"), Most * 0.3f, Asks);
	Allows(TEXT("with The Last Drop, at 15% health and above maximum health"), Most * 0.15f, Most * 2.0f, Most * 0.15f, 0.0f);

	// FINAL CURSE. Without the cut, the cost would be taken whole from what the curse left and the player would die of it.
	Player.Take({Vow});
	const FGameplayTag Curse = UCataclysmSkillShapes::StatusTagFor(TEXT("Final Curse"));
	if (TestTrue(TEXT("set-up: the player carries a Final Curse"),
				 Curse.IsValid()
					 && UCataclysmSkillEffects::ApplyTagForDuration(Player.Character, Player.Character, Curse, 30.0f)))
	{
		Allows(TEXT("under a Final Curse"), Asks + Most * 0.005f, Asks, 1.0f, 0.0f);
		TestFalse(TEXT("and the player lives"), UCataclysmSkillEffects::IsDead(Player.Character));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmMasochistEditManaCostsFromHealthTest,
	"Cataclysm.MasochistTreeEdit.EachEnchantmentThatMovesAManaCostOntoHealthMakesItAHealthCost",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The owner's answer to question 4: a mana cost paid from health counts as a health cost for the three enchantments as well.
 *
 * EACH IS WORN AS ITS REAL ROW, by a player holding the tree's first node, so what it pays reads off as Fervour. THE CONTROL
 * IS THE SAME HELM WHERE ITS ROW DOES NOT ACT: at 60% health, or with mana enough. AND THE RESULT THE PAGE NAMES: a skill of
 * 40 mana paid with 120 health at 3:1, worn beside "Skills that cost HP restore that amount as mana", restores 120 mana.
 */
bool FCataclysmMasochistEditManaCostsFromHealthTest::RunTest(const FString&)
{
	using namespace CataclysmMasochistTreeEditTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const FMasochistEditPlayer Player(World);
	if (!TestTrue(TEXT("set-up: a possessed player"), Player.IsUsable()))
	{
		return false;
	}
	FMasochistEditEvents Costs(Player.System, TEXT("health_cost"));
	const FMasochistEditPick First = {TEXT("Masochist_basic_spine_000"), 1, 0};
	const TCHAR* const RestoresIt = TEXT("Positive_Skills_that_cost_HP_restore_that_amount_as_mana");
	const TCHAR* const Harmless = TEXT("Negative_Can_t_use_a_basic_attack");

	const auto UseOne = [this, &Player, &Costs](const TCHAR* When, float HealthShare, float ManaHeld, float Asked,
												float HealthPaid, float ManaAfter)
	{
		Player.SetHealthShare(HealthShare);
		Player.Set(Vital::GetManaAttribute(), ManaHeld);
		Player.SetFervour(0.0f);
		const float Before = Player.Health();
		const int32 HeardBefore = Costs.Count;
		if (!TestTrue(FString::Printf(TEXT("%s: the skill is used"), When),
					  Player.UseASkillAsking(ECataclysmAbilitySlot::Heavy, Asked)))
		{
			return;
		}
		TestEqual(FString::Printf(TEXT("%s: the health it takes"), When), Before - Player.Health(), HealthPaid, 0.05f);
		TestEqual(FString::Printf(TEXT("%s: the mana held after it"), When), Player.Mana(), ManaAfter, 0.05f);
		TestEqual(FString::Printf(TEXT("%s: the Fervour it gives"), When), Player.Fervour(),
				  HealthPaid / Player.MaxHealth() * 100.0f, 0.05f);
		TestEqual(FString::Printf(TEXT("%s: how often a health cost is heard"), When), Costs.Count - HeardBefore,
				  HealthPaid > 0.0f ? 1 : 0);
	};

	if (TestTrue(TEXT("set-up: a helm whose bad half moves every mana cost onto health"),
				 Player.Wear({RestoresIt}, TEXT("Negative_Your_skills_cost_health_instead_of_mana"))))
	{
		Player.Take({First});
		UseOne(TEXT("skills cost health instead of mana"), 1.0f, 1000.0f, 400.0f, 400.0f, 1400.0f);
	}
	if (TestTrue(TEXT("set-up: a helm that does so below half health, for half the cost"),
				 Player.Wear({TEXT("Positive_While_below_50_HP_all_skills_cost_HP_instead_o")}, Harmless)))
	{
		Player.Take({First});
		UseOne(TEXT("control, above half health"), 0.6f, 1000.0f, 400.0f, 0.0f, 600.0f);
		UseOne(TEXT("below half health"), 0.4f, 1000.0f, 400.0f, 200.0f, 1000.0f);
	}
	if (TestTrue(TEXT("set-up: a helm that pays 3 health for each mana when mana is short"),
				 Player.Wear({TEXT("Positive_Skills_can_spend_HP_instead_of_mana_at_a_3_1_rat"), RestoresIt}, Harmless)))
	{
		Player.Take({First});
		UseOne(TEXT("control, with mana enough"), 1.0f, 50.0f, 40.0f, 0.0f, 10.0f);
		UseOne(TEXT("with too little mana"), 1.0f, 10.0f, 40.0f, 120.0f, 130.0f);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmMasochistEditFreeStartPaysTest,
	"Cataclysm.MasochistTreeEdit.AFreeStartThatPaysTakesWhatHealthPaysForItsManaAndNoOtherHealthCost",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * A skill that a row starts for its mana cost, as Spellblade's Will does, pays that cost out of health under Water to Blood,
 * and it is a health cost. THE SKILL'S OWN HEALTH COST IS NOT PAID, as before: a free start is no use of the skill. THE CONTROL
 * IS A FREE START THAT PAYS NOTHING.
 */
bool FCataclysmMasochistEditFreeStartPaysTest::RunTest(const FString&)
{
	using namespace CataclysmMasochistTreeEditTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const FMasochistEditPlayer Player(World);
	if (!TestTrue(TEXT("set-up: a possessed player"), Player.IsUsable()))
	{
		return false;
	}
	for (const bool bPays : {false, true})
	{
		const TCHAR* const Which = bPays ? TEXT("a free start that pays") : TEXT("control, a free start that pays nothing");
		Player.Take({{TEXT("Masochist_basic_spine_000"), 1, 0}, {TEXT("Masochist_capstone_25"), 1, 1}});
		FMasochistEditEvents Costs(Player.System, TEXT("health_cost"));
		UCataclysmProjectileSkill* Skill =
			Player.GiveASkill<UCataclysmProjectileSkill>(ECataclysmAbilitySlot::Heavy, TEXT("Radius=3; Speed=0"));
		if (!TestNotNull(TEXT("set-up: a skill"), Skill))
		{
			return false;
		}
		Skill->ManaCostOverride = Player.MaxHealth() * 0.4f;
		Skill->Params.HealthCostPercent = 5.0f;
		Skill->bFreeRepeat = true;
		Skill->bFreeRepeatPaysCost = bPays;
		TestTrue(FString::Printf(TEXT("%s: it starts"), Which), Player.Use(Skill));
		TestEqual(FString::Printf(TEXT("%s: the health left"), Which), Player.HealthShare(), bPays ? 0.6f : 1.0f, 0.001f);
		TestEqual(FString::Printf(TEXT("%s: the Fervour it gives"), Which), Player.Fervour(), bPays ? 40.0f : 0.0f, 0.1f);
		TestEqual(FString::Printf(TEXT("%s: how often a health cost is heard"), Which), Costs.Count, bPays ? 1 : 0);
		if (bPays)
		{
			TestEqual(TEXT("and its blows say what it cost, in per cent of maximum health"),
					  Skill->LastHealthCostPercentOfMaximum, 40.0f, 0.1f);
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmMasochistEditSanguineLedgerTest,
	"Cataclysm.MasochistTreeEdit.SanguineLedgerPaysForMissingFervourWithHealthOnceEveryTwentySeconds",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * "When you have too little Fervour for your Ultimate, you can still use it, once every 20 seconds. Each Fervour you are short
 * costs 1% of your current health, a health cost like any other."
 *
 * An Ultimate asks 50 Fervour of a player holding 20. THE CONTROL IS THE SAME PLAYER WITHOUT THE KEYSTONE, whom it refuses.
 */
bool FCataclysmMasochistEditSanguineLedgerTest::RunTest(const FString&)
{
	using namespace CataclysmMasochistTreeEditTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const FMasochistEditPlayer Player(World);
	if (!TestTrue(TEXT("set-up: a possessed player"), Player.IsUsable()))
	{
		return false;
	}
	FMasochistEditEvents Costs(Player.System, TEXT("health_cost"));
	const FMasochistEditPick First = {TEXT("Masochist_basic_spine_000"), 1, 0};
	const FMasochistEditPick Ledger = {TEXT("Masochist_keystone_spine_002"), 1, 0};
	const auto Presses = [&Player](ECataclysmAbilitySlot Slot, float FervourHeld)
	{
		Player.SetFervour(FervourHeld);
		return Player.UseASkillAsking(Slot, /*ManaAsked=*/0.0f, /*FervourAsked=*/50.0f);
	};

	Player.Take({First});
	TestFalse(TEXT("control: without the keystone 20 Fervour do not pay for an Ultimate that asks 50"),
			  Presses(ECataclysmAbilitySlot::Ultimate, 20.0f));

	// WITH FERVOUR ENOUGH NO HEALTH IS TAKEN AND NO WAIT BEGINS, or the short use after it would be refused.
	Player.Take({First, Ledger});
	TestTrue(TEXT("with 50 Fervour the Ultimate is used"), Presses(ECataclysmAbilitySlot::Ultimate, 50.0f));
	TestEqual(TEXT("for Fervour alone"), Player.HealthShare(), 1.0f, 0.0001f);
	TestEqual(TEXT("and all of it"), Player.Fervour(), 0.0f, 0.01f);

	Player.SetHealthShare(0.8f);
	TestFalse(TEXT("a Heavy skill that asks as much Fervour is not helped"), Presses(ECataclysmAbilitySlot::Heavy, 20.0f));
	TestTrue(TEXT("with 20 Fervour the Ultimate is used"), Presses(ECataclysmAbilitySlot::Ultimate, 20.0f));
	TestEqual(TEXT("it takes 30% of current health, 1% for each Fervour missing"), Player.HealthShare(), 0.56f, 0.001f);
	TestEqual(TEXT("it spends the 20 held, and its health cost of 24% of maximum health gives 24"), Player.Fervour(), 24.0f,
			  0.1f);
	TestEqual(TEXT("and is heard as one health cost"), Costs.Count, 1);

	TestFalse(TEXT("used again at once it is refused"), Presses(ECataclysmAbilitySlot::Ultimate, 20.0f));
	MasochistEditPass(World, 19.0f);
	TestFalse(TEXT("and after 19 seconds"), Presses(ECataclysmAbilitySlot::Ultimate, 20.0f));
	TestEqual(TEXT("a refused use takes no health"), Player.HealthShare(), 0.56f, 0.001f);
	MasochistEditPass(World, 2.0f);
	TestTrue(TEXT("after 21 seconds it is used"), Presses(ECataclysmAbilitySlot::Ultimate, 20.0f));
	TestEqual(TEXT("for 30% of what was left"), Player.HealthShare(), 0.392f, 0.001f);

	MasochistEditPass(World, 21.0f);
	Player.Set(Vital::GetHealthAttribute(), 1.0f);
	TestTrue(TEXT("at 1 health it is used"), Presses(ECataclysmAbilitySlot::Ultimate, 0.0f));
	TestEqual(TEXT("and leaves that 1"), Player.Health(), 1.0f, 0.001f);

	// WITH THE LAST DROP, BELOW 20% HEALTH: "your skills cost no health, and every skill you cast grants 10 Fervour".
	MasochistEditPass(World, 21.0f);
	Player.Take({First, Ledger, {TEXT("Masochist_capstone_200"), 1, 1}});
	Player.SetHealthShare(0.15f);
	TestTrue(TEXT("with The Last Drop, at 15% health, it is used"), Presses(ECataclysmAbilitySlot::Ultimate, 0.0f));
	TestEqual(TEXT("for no health"), Player.HealthShare(), 0.15f, 0.0001f);
	TestEqual(TEXT("and gives that option's 10 Fervour"), Player.Fervour(), 10.0f, 0.01f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmMasochistEditSpendsAllFervourTest,
	"Cataclysm.MasochistTreeEdit.AnUltimateThatSpendsAllFervourCountsNoneThatHealthPaidFor",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Requiem strikes harder for each Fervour its use spent. With Sanguine Ledger a use that asks 50 of a player holding 20 spends
 * 20 and pays the rest with health, so it counts 20. THE CONTROL HOLDS 80 AND COUNTS ALL OF IT, its cost of 50 among it.
 */
bool FCataclysmMasochistEditSpendsAllFervourTest::RunTest(const FString&)
{
	using namespace CataclysmMasochistTreeEditTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const FMasochistEditPlayer Player(World);
	if (!TestTrue(TEXT("set-up: a possessed player"), Player.IsUsable()))
	{
		return false;
	}
	for (const float Held : {80.0f, 20.0f})
	{
		Player.Take({{TEXT("Masochist_keystone_spine_002"), 1, 0}});
		Player.SetFervour(Held);
		UCataclysmStrikeSkill* Wave = Player.GiveASkill<UCataclysmStrikeSkill>(
			ECataclysmAbilitySlot::Ultimate,
			TEXT("Radius=3; Angle=360; SpendsAllFervour=1; MoreDamagePer=1; ScalingSource=FervourSpent; MaxDamagePercent=600"));
		if (!TestNotNull(TEXT("set-up: an Ultimate that spends all Fervour"), Wave))
		{
			return false;
		}
		Wave->DamagePercentOverride = 250.0f;
		Wave->ManaCostOverride = 0.0f;
		Wave->FervourCostOverride = 50.0f;
		Wave->CooldownOverride = 0.0f;
		TestTrue(FString::Printf(TEXT("holding %.0f Fervour: it is used"), Held), Player.Use(Wave));
		TestEqual(FString::Printf(TEXT("holding %.0f Fervour: the Fervour it counts as spent"), Held),
				  Wave->FervourSpentThisUse, Held, 0.01f);
		TestEqual(FString::Printf(TEXT("holding %.0f Fervour: none is left"), Held), Player.Fervour(), 0.0f, 0.01f);
		TestEqual(FString::Printf(TEXT("holding %.0f Fervour: the health left"), Held), Player.HealthShare(),
				  Held < 50.0f ? 0.7f : 1.0f, 0.001f);
	}
	return true;
}

// ---------------------------------------------------------------------------
// 2, Reciprocity: "Your retaliation can critically strike and applies your ailments, as your own hits do."
// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmMasochistEditReciprocityTest,
	"Cataclysm.MasochistTreeEdit.ReciprocityLetsYourRetaliationStrikeCriticallyAndApplyYourAilments",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * A player whose hits always bleed pays for a blow of 10,000 and then sends a retaliation pulse at two enemies. THE CONTROL
 * IS THE SAME PLAYER WITHOUT THE KEYSTONE, with the critical strike roll pinned so that every blow that may be one is: its
 * retaliation is never critical and lays nothing. With the keystone the roll is pinned both ways: a blow that is not critical
 * still bleeds. NONE OF IT OWES LEECH, though the player leeches from its hits: Feeding Wound alone gives that.
 */
bool FCataclysmMasochistEditReciprocityTest::RunTest(const FString&)
{
	using namespace CataclysmMasochistTreeEditTest;

	struct FCase
	{
		const TCHAR* Who;
		bool bHeld;
		float CritRoll;
	};
	const TArray<FCase> Cases = {
		{TEXT("control, without Reciprocity"), false, 0.0f},
		{TEXT("with it, the roll never critical"), true, 100.0f},
		{TEXT("with it"), true, 0.0f},
	};
	float Plain = 0.0f;
	for (const FCase& Each : Cases)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!TestNotNull(TEXT("a world"), World))
		{
			return false;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		// PINNED AFTER THE WORLD IS MADE, which sets the critical strike roll to 100 itself.
		const CataclysmTestWorld::FScopedCritRoll Pinned(Each.CritRoll);
		const FMasochistEditPlayer Player(World);
		ACataclysmEnemyCharacter* Striker = MasochistEditCreatureAt(World, 3.0f, 0.0f);
		ACataclysmEnemyCharacter* Beside = MasochistEditCreatureAt(World, 0.0f, 3.0f);
		if (!TestTrue(TEXT("set-up: a possessed player and two enemies"), Player.IsUsable() && Striker && Beside))
		{
			return false;
		}
		TArray<FMasochistEditPick> Picks = {{TEXT("Masochist_basic_spine_004"), 8, 0}};
		if (Each.bHeld)
		{
			Picks.Add({TEXT("Masochist_keystone_spine_003"), 1, 0});
		}
		Player.Take(Picks);
		Player.Set(Combat::GetBleedChanceAttribute(), 100.0f);
		FMasochistEditEvents Criticals(Player.System, TEXT("critical_strike"));
		const FMasochistEditBlows Heard(World, Player.Character);
		const bool bCritical = Each.bHeld && Each.CritRoll <= 0.0f;
		const auto Bleeds = [](const AActor* Struck)
		{
			return MasochistEditSecondsLeft(Struck, UCataclysmDebuffs::BleedTag()) > 0.0f;
		};

		const float Took = UCataclysmRetaliation::Pay(Player.System, Player.Character, Striker, /*DamageTaken=*/10000.0f);
		if (!Each.bHeld)
		{
			Plain = Took;
			TestTrue(*FString::Printf(TEXT("set-up: the payment takes health (%.1f)"), Plain), Plain > 100.0f);
		}
		TestEqual(FString::Printf(TEXT("%s: critical strikes among a payment's one blow"), Each.Who), Heard.Critical,
				  bCritical ? 1 : 0);
		TestEqual(FString::Printf(TEXT("%s: what the payment takes"), Each.Who), Took,
				  bCritical ? Plain * Heard.CritMultiplier / 100.0f : Plain, 0.5f);
		TestEqual(FString::Printf(TEXT("%s: critical_strike is raised"), Each.Who), Criticals.Count, bCritical ? 1 : 0);
		TestEqual(FString::Printf(TEXT("%s: the striker bleeds"), Each.Who), Bleeds(Striker), Each.bHeld);

		UCataclysmRetaliation::PayPulseFor(Player.System, Player.Character, /*RadiusMetres=*/4.0f, /*BlowWorth=*/10000.0f,
										   /*PercentOfPayment=*/100.0f, /*bApplyBleed=*/false);
		TestEqual(FString::Printf(TEXT("%s: blows in all, the pulse's two among them"), Each.Who), Heard.Blows, 3);
		TestEqual(FString::Printf(TEXT("%s: critical strikes among them"), Each.Who), Heard.Critical, bCritical ? 3 : 0);
		TestEqual(FString::Printf(TEXT("%s: the enemy only the pulse struck bleeds"), Each.Who), Bleeds(Beside), Each.bHeld);
		TestEqual(FString::Printf(TEXT("%s: none of it owes the player leech"), Each.Who),
				  Player.System->GetLeechPayments().Num(), 0);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmMasochistEditReciprocityDrawbacksTest,
	"Cataclysm.MasochistTreeEdit.TheDrawbacksOnYourHitsReachTheRetaliationReciprocityMakesLikeThem",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * "As your own hits do" holds for the two drawbacks on the chance rolls of your hits. "Non-critical hits cannot inflict
 * ailments": a payment that is not critical bleeds nobody and a row that answers it cripples nobody; a critical one does both.
 * "Chance rolls on your hits are made twice and the worse result kept": drawn 10 and 90 against a chance of 50 it is not
 * critical. THE CONTROL HOLDS THE FIRST DRAWBACK WITHOUT RECIPROCITY: its retaliation is no hit of its own, so the row acts on
 * it, as ruled on 2026-12-18.
 *
 * GIVEN BY HAND, in place of every line the player's refresh recorded, because no row in the game states either drawback yet.
 */
bool FCataclysmMasochistEditReciprocityDrawbacksTest::RunTest(const FString&)
{
	using namespace CataclysmMasochistTreeEditTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const FMasochistEditPlayer Player(World);
	if (!TestTrue(TEXT("set-up: a possessed player"), Player.IsUsable()))
	{
		return false;
	}
	Player.Take({});
	Player.Set(Combat::GetRetaliationAttribute(), 20.0f);
	Player.Set(Combat::GetBleedChanceAttribute(), 100.0f);
	Player.Set(Combat::GetCritChanceAttribute(), 50.0f);
	FCataclysmPoolAction Cripples;
	Cripples.Event = FName(TEXT("hit_dealt"));
	Cripples.Pool = FName(UCataclysmAbilitySystemComponent::ApplyStatusAction);
	Cripples.Percent = 100.0f;
	Cripples.ApplyStatus = ECataclysmApplyStatus::Chance;
	Cripples.StatusName = TEXT("Cripple");
	Cripples.TriggerKey = FName(TEXT("Test:Cripples"));
	Player.System->SetPoolActions({Cripples});

	struct FPaid
	{
		bool bCritical = false;
		bool bBled = false;
		bool bCrippled = false;
	};
	const auto PaysHolding = [World, &Player](const TArray<const TCHAR*>& Held, float CritRoll)
	{
		TMap<FName, FCataclysmStatInputs> Lines;
		for (const TCHAR* Stat : Held)
		{
			FCataclysmStatModifier Flat;
			Flat.Bucket = ECataclysmStatBucket::Flat;
			Flat.Source = ECataclysmModifierSource::PassiveKeystone;
			Flat.Value = 1.0f;
			Lines.FindOrAdd(FName(Stat)).Modifiers = {Flat};
		}
		Player.System->SetStatInputs(MoveTemp(Lines));
		FPaid Paid;
		if (ACataclysmEnemyCharacter* Struck = MasochistEditCreatureAt(World, 3.0f, 0.0f))
		{
			const CataclysmTestWorld::FScopedCritRoll Pinned(CritRoll);
			const FMasochistEditBlows Heard(World, Player.Character);
			UCataclysmRetaliation::Pay(Player.System, Player.Character, Struck, /*DamageTaken=*/10000.0f);
			Paid.bCritical = Heard.Critical > 0;
			Paid.bBled = MasochistEditSecondsLeft(Struck, UCataclysmDebuffs::BleedTag()) > 0.0f;
			Paid.bCrippled = MasochistEditSecondsLeft(Struck, UCataclysmDebuffs::CrippleTag()) > 0.0f;
			Struck->Destroy();
		}
		return Paid;
	};
	const TCHAR* const OnlyCriticalHits = CataclysmChanceRolls::NonCriticalHitsInflictNoAilmentsStat;
	const TCHAR* const Reciprocity = UCataclysmRetaliation::StrikesAsYourOwnHitsStat;

	const FPaid Returned = PaysHolding({OnlyCriticalHits}, 100.0f);
	TestFalse(TEXT("control: without Reciprocity a payment bleeds nobody"), Returned.bBled);
	TestTrue(TEXT("control: and is no hit of the player's, so the row cripples on it"), Returned.bCrippled);
	const FPaid NotCritical = PaysHolding({OnlyCriticalHits, Reciprocity}, 100.0f);
	TestFalse(TEXT("with Reciprocity a payment that is not critical bleeds nobody"), NotCritical.bBled);
	TestFalse(TEXT("and the row cripples nobody"), NotCritical.bCrippled);
	const FPaid Critical = PaysHolding({OnlyCriticalHits, Reciprocity}, 0.0f);
	TestTrue(TEXT("one that is critical bleeds"), Critical.bCritical && Critical.bBled);
	TestTrue(TEXT("and the row cripples"), Critical.bCrippled);

	const FMasochistEditPin SecondDraw(TEXT("Cataclysm.SecondRoll"), 90.0f);
	TestTrue(TEXT("control: drawn 10 against a chance of 50 a payment is critical"),
			 PaysHolding({Reciprocity}, 10.0f).bCritical);
	TestFalse(TEXT("drawn again at 90 for the second drawback it is not"),
			  PaysHolding({CataclysmChanceRolls::HitChanceRollsTwiceWorseKeptStat, Reciprocity}, 10.0f).bCritical);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmMasochistEditReciprocityLeechTest,
	"Cataclysm.MasochistTreeEdit.CrimsonPactLetsFeedingWoundLeechFromCriticalRetaliationOnly",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Feeding Wound: "Your life leech applies to your retaliation damage". The Berserker's Crimson Pact: "Only your critical
 * strikes leech life, and they leech twice as much." With both, retaliation leeches nothing until Reciprocity lets it strike
 * critically. The leech is 4%, and every blow that may be critical is.
 */
bool FCataclysmMasochistEditReciprocityLeechTest::RunTest(const FString&)
{
	using namespace CataclysmMasochistTreeEditTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const CataclysmTestWorld::FScopedCritRoll EveryBlowThatMay(0.0f);
	const FMasochistEditPlayer Player(World);
	ACataclysmEnemyCharacter* Enemy = MasochistEditCreatureAt(World, 3.0f, 0.0f);
	if (!TestTrue(TEXT("set-up: a possessed player and an enemy"), Player.IsUsable() && Enemy != nullptr))
	{
		return false;
	}
	const FMasochistEditPick Leech = {TEXT("Masochist_basic_spine_004"), 8, 0};
	const FMasochistEditPick Feeding = {TEXT("Masochist_capstone_50"), 1, 2};
	const FMasochistEditPick Pact = {TEXT("Berserker_capstone_100"), 1, 3};
	const FMasochistEditPick Reciprocity = {TEXT("Masochist_keystone_spine_003"), 1, 0};
	/** The life one payment owes, in per cent of what it took. */
	const auto LeechOf = [&Player, Enemy](const TArray<FMasochistEditPick>& Picks)
	{
		Player.Take(Picks);
		Player.System->SetLeechPayments(TArray<FCataclysmLeechPayment>());
		const float Took = UCataclysmRetaliation::Pay(Player.System, Player.Character, Enemy, /*DamageTaken=*/10000.0f);
		float Owed = 0.0f;
		for (const FCataclysmLeechPayment& Each : Player.System->GetLeechPayments())
		{
			Owed += Each.Pool == ECataclysmLeechPool::Health ? Each.Remaining : 0.0f;
		}
		return Took > 0.0f ? 100.0f * Owed / Took : -1.0f;
	};

	TestEqual(TEXT("control: with Feeding Wound retaliation leeches the 4%"), LeechOf({Leech, Feeding}), 4.0f, 0.01f);
	TestEqual(TEXT("control: with Crimson Pact too it leeches nothing"), LeechOf({Leech, Feeding, Pact}), 0.0f, 0.001f);
	TestEqual(TEXT("with Feeding Wound and Reciprocity a critical payment leeches 4%"), LeechOf({Leech, Feeding, Reciprocity}),
			  4.0f, 0.01f);
	TestEqual(TEXT("and with all three twice that"), LeechOf({Leech, Feeding, Pact, Reciprocity}), 8.0f, 0.01f);
	return true;
}

#endif // WITH_AUTOMATION_TESTS
