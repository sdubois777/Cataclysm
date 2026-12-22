// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmAllResistanceAttributeSet.h"
#include "AbilitySystem/CataclysmClassResourceAttributeSet.h"
#include "AbilitySystem/CataclysmCombatAttributeSet.h"
#include "AbilitySystem/CataclysmCombatEvents.h"
#include "AbilitySystem/CataclysmFervour.h"
#include "AbilitySystem/CataclysmLeech.h"
#include "AbilitySystem/CataclysmNova.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmSkillShape.h"
#include "AbilitySystem/CataclysmTargeting.h"
#include "AbilitySystem/CataclysmTeams.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "Character/CataclysmPassiveTree.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "Data/CataclysmDataRows.h"
#include "Items/CataclysmEquipmentComponent.h"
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
		bool IsUsable() const { return State && Character && System && Equipment; }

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

		/** One hit of the player's whole attack damage on `Target`, with these tags. Answers what it took from health. */
		float Strike(AActor* Target, const FGameplayTagContainer& Tags = FGameplayTagContainer()) const
		{
			FCataclysmDamageResult Resolved;
			UCataclysmSkillEffects::ApplyHit(Character, Target, /*DamagePercent=*/100.0f, Tags, FCataclysmHitDelivery(),
											 &Resolved);
			return Resolved.DealtToHealth;
		}

		ACataclysmPlayerState* State = nullptr;
		ACataclysmPlayerCharacter* Character = nullptr;
		UCataclysmAbilitySystemComponent* System = nullptr;
		UCataclysmEquipmentComponent* Equipment = nullptr;
	};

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
						Blocked += Notice.bBlocked ? 1 : 0;
						Evaded += Notice.bEvaded ? 1 : 0;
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
		int32 Blocked = 0;
		int32 Evaded = 0;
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

#endif // WITH_AUTOMATION_TESTS
