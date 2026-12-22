// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmAllResistanceAttributeSet.h"
#include "AbilitySystem/CataclysmBasicAttack.h"
#include "AbilitySystem/CataclysmClassResourceAttributeSet.h"
#include "AbilitySystem/CataclysmCombatAttributeSet.h"
#include "AbilitySystem/CataclysmDamageCalculation.h"
#include "AbilitySystem/CataclysmFervour.h"
#include "AbilitySystem/CataclysmRegeneration.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmSkillShape.h"
#include "AbilitySystem/CataclysmSkillSlots.h"
#include "AbilitySystem/CataclysmSkillTemplates.h"
#include "AbilitySystem/CataclysmStatPipeline.h"
#include "AbilitySystem/CataclysmTeams.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "AbilitySystem/CataclysmWarFervour.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "Character/CataclysmPassiveTree.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "Items/CataclysmEquipmentComponent.h"
#include "Items/CataclysmItem.h"
#include "Player/CataclysmPlayerState.h"
#include "Tests/CataclysmTestWorld.h"
#include "AbilitySystemComponent.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "GameplayEffect.h"
#include "GameplayEffectComponents/TargetTagsGameplayEffectComponent.h"
#include "GameplayTagContainer.h"
#include "Misc/ScopeExit.h"

/**
 * The Singularity's passive tree of 2026-12-21, on the tables' own rows: what each new kind of row does for a possessed
 * level 100 player who took the node through `SetPassiveAllocation`, with a control beside each.
 *
 * NO NODE'S ROW HERE IS WRITTEN BY HAND, so a node whose generated row is missing or wrong fails in play and not only in a
 * row check. `CataclysmSingularityTreeTests.cpp` holds the cases about the code under the nodes.
 *
 * THESE ARE THE PAIRS OF STAT AND CONDITION THIS TREE IS THE FIRST TO USE. A node whose pair another tree used before is
 * covered by the row checks in Python and by that tree's own tests.
 */
namespace CataclysmSingularityNodeTest
{
	using NodeVital = UCataclysmVitalAttributeSet;
	using NodeResource = UCataclysmClassResourceAttributeSet;
	using NodeCombat = UCataclysmCombatAttributeSet;

	/** The tags of a plain melee attack, of a plain spell and of an area attack. */
	const TCHAR* const SingularityMelee = TEXT("Type.Melee");
	const TCHAR* const SingularitySpell = TEXT("Type.Spell");
	// AS A REAL AREA SKILL IS TAGGED. No skill carries the bare `Type.AOE`: every one names which kind of area it is, and a
	// blow is area damage for the point-blank and the aura tag only (`UCataclysmSkillEffects::IsAreaDamage`). The critical
	// roll asks its rows with what the blow is, so a row for area skills reads that answer.
	const TCHAR* const SingularityArea = TEXT("Type.AOE.PointBlank");

	/** One node to take: its points, and the option chosen for a capstone or 0. */
	struct FSingularityPick
	{
		const TCHAR* Node;
		int32 Points;
		int32 Option;
	};

	/** A possessed level 100 player at the origin, its equipment and its ability system. */
	struct FSingularityPlayer
	{
		explicit FSingularityPlayer(UWorld* World)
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

		/** Whether it can be used, with a Greataxe on that carries the damage types of the four Fervours that decay. */
		bool IsReady(FAutomationTestBase& Test) const
		{
			if (!Test.TestTrue(TEXT("set-up: a possessed player"), State && Character && System && Equipment))
			{
				return false;
			}
			FCataclysmItem Item;
			Item.Base = FName(TEXT("Weapon_Greataxe"));
			Item.GearLevel = 0;
			Item.DamageTypes = {FName(TEXT("Demonic")), FName(TEXT("Death")), FName(TEXT("War")), FName(TEXT("Void"))};
			FCataclysmItem Removed;
			FCataclysmItem AlsoRemoved;
			const ECataclysmEquipResult Result =
				Equipment->EquipInto(Item, ECataclysmGearSlot::Weapon1, Removed, AlsoRemoved);
			return Test.TestTrue(TEXT("set-up: the Greataxe goes on"),
								 Result == ECataclysmEquipResult::Equipped || Result == ECataclysmEquipResult::Swapped);
		}

		/** Hold exactly these nodes, at full health and full mana, with no Fervour and no energy shield. */
		void Take(const TArray<FSingularityPick>& Picks) const
		{
			FCataclysmPassiveAllocation Allocation;
			for (const FSingularityPick& Each : Picks)
			{
				Allocation.Add(FName(Each.Node), Each.Points);
				if (Each.Option > 0)
				{
					Allocation.SetChosenOption(FName(Each.Node), Each.Option);
				}
			}
			State->SetPassiveAllocation(Allocation, TArray<FName>());
			Equipment->RefreshAttributes(System);
			Set(NodeVital::GetMaxEnergyShieldAttribute(), 0.0f);
			Set(NodeVital::GetEnergyShieldAttribute(), 0.0f);
			Set(NodeVital::GetManaAttribute(), Get(NodeVital::GetMaxManaAttribute()));
			SetFervour(0.0f);
			SetHealthShare(1.0f);
		}

		/**
		 * Leave only these stat lines, on this base and without the rows that always stand, so that the rows under a
		 * condition are all that can change what is read from them. The next `Take` puts every line back.
		 */
		void KeepOnlyConditionalRowsOf(const TArray<FName>& Stats, float Base = 0.0f) const
		{
			TMap<FName, FCataclysmStatInputs> Lines;
			for (const FName& Stat : Stats)
			{
				FCataclysmStatInputs& Line = Lines.Add(Stat);
				Line.Base = Base;
				if (const FCataclysmStatInputs* Held = System->GetStatInputs(Stat))
				{
					for (const FCataclysmStatModifier& Row : Held->Modifiers)
					{
						if (Row.Condition != ECataclysmStatCondition::Always || Row.Scale != ECataclysmStatScale::Fixed)
						{
							Line.Modifiers.Add(Row);
						}
					}
				}
			}
			System->SetStatInputs(MoveTemp(Lines));
		}

		/** One hit at the whole weapon damage on `Enemy`, by a skill with these tags. */
		FCataclysmDamageResult Hit(AActor* Enemy, const TCHAR* Tags) const
		{
			FCataclysmDamageResult Found;
			UCataclysmSkillEffects::ApplyHit(Character, Enemy, 100.0f, UCataclysmSkillShapes::TagsFromCell(Tags),
											 FCataclysmHitDelivery(), &Found);
			return Found;
		}

		/** Pull `Enemy` a metre nearer, which is one move of it. */
		bool Pull(AActor* Enemy) const { return UCataclysmSkillEffects::ApplyPull(Character, Enemy, 100.0f); }

		void Set(const FGameplayAttribute& Attribute, float Value) const
		{
			System->SetNumericAttributeBase(Attribute, Value);
		}
		float Get(const FGameplayAttribute& Attribute) const { return System->GetNumericAttribute(Attribute); }

		float MaxHealth() const { return Get(NodeVital::GetMaxHealthAttribute()); }
		float Health() const { return Get(NodeVital::GetHealthAttribute()); }
		void SetHealthShare(float Share) const { Set(NodeVital::GetHealthAttribute(), MaxHealth() * Share); }
		float Fervour() const { return Get(NodeResource::GetClassResourceAttribute()); }
		void SetFervour(float Held) const { Set(NodeResource::GetClassResourceAttribute(), Held); }

		ACataclysmPlayerState* State = nullptr;
		ACataclysmPlayerCharacter* Character = nullptr;
		UCataclysmAbilitySystemComponent* System = nullptr;
		UCataclysmEquipmentComponent* Equipment = nullptr;
	};

	/**
	 * A creature on the monsters' side at (X, Y) metres, `RarityStep` above Common, that stands still and has neither a
	 * defence nor an attack of its own.
	 */
	ACataclysmEnemyCharacter* SingularityCreatureAt(UWorld* World, float X, float Y, int32 RarityStep = 0,
													float Health = 10000000.0f)
	{
		FActorSpawnParameters Spawn;
		Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		ACataclysmEnemyCharacter* Made = World->SpawnActor<ACataclysmEnemyCharacter>(
			FVector(X * 100.0f, Y * 100.0f, 0.0f), FRotator::ZeroRotator, Spawn);
		check(Made);
		Made->SetGenericTeamId(UCataclysmTeams::IdFor(ECataclysmTeam::Monsters));
		Made->SetRarityStep(RarityStep);
		Made->SetHealth(Health);
		Made->SetArmour(0.0f);
		Made->SetAttackDamage(0.0f);
		UAbilitySystemComponent* Its = Made->GetAbilitySystemComponent();
		check(Its);
		Its->SetNumericAttributeBase(NodeCombat::GetArmorAttribute(), 0.0f);
		Its->SetNumericAttributeBase(NodeCombat::GetEvasionAttribute(), 0.0f);
		Its->SetNumericAttributeBase(NodeCombat::GetBlockChanceAttribute(), 0.0f);
		Its->SetNumericAttributeBase(NodeCombat::GetCrowdControlResistanceAttribute(), 0.0f);
		Its->SetNumericAttributeBase(UCataclysmAllResistanceAttributeSet::GetAllResistanceAttribute(), 0.0f);
		// ITS BRAIN TAKEN AWAY, or it would walk and swing while a test runs the clock.
		Made->DetachFromControllerPendingDestroy();
		return Made;
	}

	float SingularityHealthOf(const ACataclysmEnemyCharacter* Who)
	{
		return Who->GetAbilitySystemComponent()->GetNumericAttribute(NodeVital::GetHealthAttribute());
	}

	void SingularityPlaceAt(AActor* Who, float X) { Who->SetActorLocation(FVector(X * 100.0f, 0.0f, 0.0f)); }

	void SingularityUnstagger(AActor* Who)
	{
		UCataclysmSkillEffects::RemoveEffectsGranting(Who, UCataclysmSkillEffects::StaggeredTag());
	}

	/** What one second of each kind of Fervour decay takes from a player holding 50. */
	struct FSingularityDecays
	{
		float Contact = 0.0f; // The Ravager's, out of contact with every enemy.
		float Kill = 0.0f;    // The Shadow's, after a kill.
		float Combat = 0.0f;  // The Berserker's, out of combat.
		float Move = 0.0f;    // The Singularity's, after a move of an enemy or a hit on a Boss.
		float Sum() const { return Contact + Kill + Combat + Move; }
	};
	FSingularityDecays SingularityDecaysOf(const FSingularityPlayer& Player)
	{
		const auto Taken = [&Player](TFunctionRef<void()> Step)
		{
			Player.SetFervour(50.0f);
			Step();
			return 50.0f - Player.Fervour();
		};
		FSingularityDecays Found;
		Found.Contact = Taken([&Player] { UCataclysmFervour::DecayStep(Player.Character, 1.0f); });
		Found.Kill = Taken([&Player] { UCataclysmFervour::KillDecayStep(Player.System, 1.0f); });
		Found.Combat = Taken([&Player] { FCataclysmWarFervour::OutOfCombatDecayStep(Player.Character, 1.0f); });
		Found.Move = Taken([&Player] { UCataclysmFervour::MoveDecayStep(Player.System, 1.0f); });
		return Found;
	}

	/** The four starting nodes whose Fervour decays, and `Others`. */
	TArray<FSingularityPick> SingularityFourFervoursAnd(const TArray<FSingularityPick>& Others)
	{
		TArray<FSingularityPick> Picks = {{TEXT("Ravager_basic_spine_000"), 1, 0},
										  {TEXT("Shadow_basic_spine_000"), 1, 0},
										  {TEXT("Berserker_trunk_000"), 1, 0},
										  {TEXT("Singularity_basic_spine_000"), 1, 0}};
		Picks.Append(Others);
		return Picks;
	}

	/** Put the movement slot on a cooldown of `Seconds`, as `UCataclysmGameplayAbility::ApplyCooldown` builds one. */
	void SingularityStartMovementCooldown(UCataclysmAbilitySystemComponent* System, float Seconds)
	{
		UGameplayEffect* Effect = NewObject<UGameplayEffect>(
			GetTransientPackage(), MakeUniqueObjectName(GetTransientPackage(), UGameplayEffect::StaticClass(),
														FName(TEXT("SingularityNodeTestCooldown"))));
		Effect->DurationPolicy = EGameplayEffectDurationType::HasDuration;
		Effect->DurationMagnitude = FGameplayEffectModifierMagnitude(FScalableFloat(Seconds));
		FInheritedTagContainer Granted;
		Granted.Added.AddTag(UCataclysmSkillSlots::CooldownTag(ECataclysmAbilitySlot::Movement));
		Effect->FindOrAddComponent<UTargetTagsGameplayEffectComponent>().SetAndApplyTargetTagChanges(Granted);
		System->ApplyGameplayEffectToSelf(Effect, 1.0f, System->MakeEffectContext());
	}

	/** The seconds left on the movement slot's cooldown, or nought. */
	float SingularityMovementCooldownOf(const UCataclysmAbilitySystemComponent* System)
	{
		float Most = 0.0f;
		for (const float Left : System->GetActiveEffectsTimeRemaining(FGameplayEffectQuery::MakeQuery_MatchAnyOwningTags(
				 FGameplayTagContainer(UCataclysmSkillSlots::CooldownTag(ECataclysmAbilitySlot::Movement)))))
		{
			Most = FMath::Max(Most, Left);
		}
		return Most;
	}
}

/** One test of this file: its class, its name, and its body after it. */
#define CATACLYSM_SINGULARITY_NODE_TEST(TestClass, TestName) \
	IMPLEMENT_SIMPLE_AUTOMATION_TEST(TestClass, TestName, \
		EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter) \
	bool TestClass::RunTest(const FString& Parameters)

// ---------------------------------------------------------------------------
// Fervour, and what a move or a kill pays
// ---------------------------------------------------------------------------

CATACLYSM_SINGULARITY_NODE_TEST(FCataclysmSingularityPaymentsTest,
	"Cataclysm.SingularityTree.AMoveAKillAndAHitOnABossPayWhatTheNodesSay")
{
	using namespace CataclysmSingularityNodeTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const FSingularityPlayer Player(World);
	if (!Player.IsReady(*this))
	{
		return false;
	}
	ACataclysmEnemyCharacter* Common = SingularityCreatureAt(World, 10.0f, 0.0f);
	ACataclysmEnemyCharacter* Elite = SingularityCreatureAt(World, 0.0f, 10.0f, 1);
	ACataclysmEnemyCharacter* Boss =
		SingularityCreatureAt(World, 0.0f, -10.0f, ACataclysmEnemyCharacter::FirstBossRarityStep);

	/** What `Act` adds to the Fervour the player holds. */
	const auto Gained = [&Player](TFunctionRef<void()> Act)
	{
		const float Before = Player.Fervour();
		Act();
		return Player.Fervour() - Before;
	};

	// FERVOUR (Singularity_basic_spine_000): "Each enemy you move (pull, push or knock down, steady pulls included) generates
	// 2 Fervour, at most once a second for each enemy. Your hits on a Boss generate 1 each. While you have this, Fervour
	// decays at 5 per second after 4 seconds without either."
	Player.Take({});
	TestEqual(TEXT("control: without the node a pulled enemy pays nothing"), Gained([&] { Player.Pull(Common); }), 0.0f,
			  0.001f);
	World->TimeSeconds += 10.0f;
	Player.Take({{TEXT("Singularity_basic_spine_000"), 1, 0}});
	TestEqual(TEXT("**a pulled enemy pays 2 Fervour**"), Gained([&] { Player.Pull(Common); }), 2.0f, 0.001f);
	TestEqual(TEXT("and nothing for a second pull in the same second"), Gained([&] { Player.Pull(Common); }), 0.0f, 0.001f);
	TestEqual(TEXT("an Elite pays 2 as well"), Gained([&] { Player.Pull(Elite); }), 2.0f, 0.001f);
	World->TimeSeconds += 1.1f;
	TestEqual(TEXT("1.1 seconds later the first pays 2 again"), Gained([&] { Player.Pull(Common); }), 2.0f, 0.001f);

	TestEqual(TEXT("a hit on a Common enemy pays nothing"), Gained([&] { Player.Hit(Common, SingularityMelee); }), 0.0f,
			  0.001f);
	World->TimeSeconds += 3.0f;
	TestEqual(TEXT("**a hit on a Boss pays 1**"), Gained([&] { Player.Hit(Boss, SingularityMelee); }), 1.0f, 0.001f);
	World->TimeSeconds += 3.9f;
	TestEqual(TEXT("3.9 seconds after it nothing has decayed"), SingularityDecaysOf(Player).Move, 0.0f, 0.001f);
	World->TimeSeconds += 0.2f;
	TestEqual(TEXT("**at 4.1 seconds the decay takes 5 a second**"), SingularityDecaysOf(Player).Move, 5.0f, 0.001f);

	// GREATER MASS (Singularity_basic_spine_008): "Each Elite or stronger enemy you move generates 0.5 more Fervour per
	// point, at most once a second for each enemy." 4 more at 8 points.
	World->TimeSeconds += 10.0f;
	Player.Take({{TEXT("Singularity_basic_spine_000"), 1, 0}, {TEXT("Singularity_basic_spine_008"), 8, 0}});
	TestEqual(TEXT("Greater Mass: a Common enemy still pays 2"), Gained([&] { Player.Pull(Common); }), 2.0f, 0.001f);
	TestEqual(TEXT("**Greater Mass: an Elite pays 6**"), Gained([&] { Player.Pull(Elite); }), 6.0f, 0.001f);
	TestEqual(TEXT("**Greater Mass: and so does a Boss**"), Gained([&] { Player.Pull(Boss); }), 6.0f, 0.001f);

	// EVERYTHING FEEDS IT (Singularity_basic_a_c1): "Each enemy you move restores 0.05% of your maximum health per point, at
	// most once a second for each enemy." 0.3% at 6 points.
	World->TimeSeconds += 10.0f;
	Player.Take({{TEXT("Singularity_basic_a_c1"), 6, 0}});
	Player.SetHealthShare(0.5f);
	const float HealthBefore = Player.Health();
	Player.Pull(Common);
	TestEqual(TEXT("**Everything Feeds It: a pulled enemy restores 0.3% of maximum health**"),
			  (Player.Health() - HealthBefore) / Player.MaxHealth() * 100.0f, 0.3f, 0.005f);

	// SLINGSHOT (Singularity_keystone_d_kC): "Each enemy you move takes 0.3 seconds off the remaining cooldown of your
	// Movement skill, at most once a second for each enemy and for at most 5 enemies a second."
	World->TimeSeconds += 10.0f;
	Player.Take({{TEXT("Singularity_keystone_d_kC"), 1, 0}});
	SingularityStartMovementCooldown(Player.System, 10.0f);
	const float CooldownBefore = SingularityMovementCooldownOf(Player.System);
	TestEqual(TEXT("set-up: the movement skill has 10 seconds left"), CooldownBefore, 10.0f, 0.01f);
	Player.Pull(Common);
	Player.Pull(Elite);
	TestEqual(TEXT("**Slingshot: two pulled enemies take 0.6 seconds off**"),
			  CooldownBefore - SingularityMovementCooldownOf(Player.System), 0.6f, 0.01f);

	// WHAT THEY WEIGHED (Singularity_basic_b_b0): "Each enemy you kill generates 0.5 Fervour per point." WHAT IS LEFT
	// (Singularity_basic_b_b1): "Each enemy you kill restores 0.5% of your maximum mana per point." 4 Fervour and 4% at 8.
	World->TimeSeconds += 10.0f;
	Player.Take({{TEXT("Singularity_basic_b_b0"), 8, 0}, {TEXT("Singularity_basic_b_b1"), 8, 0}});
	const float MaxMana = Player.Get(NodeVital::GetMaxManaAttribute());
	Player.Set(NodeVital::GetManaAttribute(), MaxMana * 0.5f);
	const float FromAHit = Gained([&] { Player.Hit(Common, SingularityMelee); });
	TestEqual(TEXT("control: a hit that does not kill pays no Fervour"), FromAHit, 0.0f, 0.001f);
	TestEqual(TEXT("control: and no mana"), Player.Get(NodeVital::GetManaAttribute()), MaxMana * 0.5f, 0.01f);
	ACataclysmEnemyCharacter* Weak = SingularityCreatureAt(World, 3.0f, 3.0f, 0, /*Health=*/1.0f);
	TestEqual(TEXT("**What They Weighed: a kill pays 4 Fervour**"), Gained([&] { Player.Hit(Weak, SingularityMelee); }), 4.0f,
			  0.001f);
	TestEqual(TEXT("**What Is Left: and restores 4% of maximum mana**"),
			  (Player.Get(NodeVital::GetManaAttribute()) - MaxMana * 0.5f) / MaxMana * 100.0f, 4.0f, 0.01f);
	return true;
}

CATACLYSM_SINGULARITY_NODE_TEST(FCataclysmSingularityWarmCoreTest,
	"Cataclysm.SingularityTree.WarmCoreHealsOutsideOfCombatTooFromFiftyFervour")
{
	using namespace CataclysmSingularityNodeTest;
	// WARM CORE (Singularity_basic_d_a2): "You regenerate 0.25% of your maximum health each second per point while you hold 50
	// or more Fervour." 1.5% at 6 points. The sentence names no combat, so it works outside of one. It counts each whole 100
	// of maximum health, as the enchantment that says "of your maximum HP per second" does.
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const FSingularityPlayer Player(World);
	if (!Player.IsReady(*this))
	{
		return false;
	}

	/** What one second of regeneration restores to the player at half health, holding `Fervour`. */
	const auto RestoredAt = [&Player](float Fervour)
	{
		Player.SetFervour(Fervour);
		Player.SetHealthShare(0.5f);
		const float Before = Player.Health();
		UCataclysmRegeneration::ApplyStep(Player.Character, 1.0f, /*SecondsSinceLastDamage=*/100.0f);
		return Player.Health() - Before;
	};

	Player.Take({});
	const float Own = RestoredAt(50.0f);
	Player.Take({{TEXT("Singularity_basic_d_a2"), 6, 0}});
	const float Expected = 1.5f * FMath::FloorToFloat(Player.MaxHealth() / 100.0f);
	TestTrue(TEXT("set-up: the player has a hundred of maximum health and more"), Expected > 0.0f);
	TestTrue(TEXT("set-up: the player is out of combat"), Player.System->SecondsInCombat() < 0.0f);
	TestEqual(TEXT("**at 50 Fervour, outside of combat, it restores 1.5 for each whole 100 of maximum health**"),
			  RestoredAt(50.0f) - Own, Expected, 0.01f);
	TestEqual(TEXT("**at 49 Fervour it restores nothing**"), RestoredAt(49.0f) - Own, 0.0f, 0.01f);
	Player.System->NoteHitDealt();
	TestTrue(TEXT("set-up: a blow begins combat"), Player.System->SecondsInCombat() >= 0.0f);
	TestEqual(TEXT("in combat it restores the same"), RestoredAt(50.0f) - Own, Expected, 0.01f);
	return true;
}

// ---------------------------------------------------------------------------
// One sentence about the decay of Fervour means the same for every class
// ---------------------------------------------------------------------------

CATACLYSM_SINGULARITY_NODE_TEST(FCataclysmSingularityEveryDecayTest,
	"Cataclysm.SingularityTree.WhatStopsSlowsOrDelaysFervourDecayReachesTheSingularitysToo")
{
	using namespace CataclysmSingularityNodeTest;
	// A PLAYER HOLDS THE STARTING NODES OF THE FOUR CLASSES WHOSE FERVOUR DECAYS, so each sentence is asked of all four
	// decays at once. This one has met, killed, fought and moved nobody for ten seconds. Ruled by the coordinating session
	// on 2026-12-21, under the owner's rule that a player must not have to find an exception by testing.
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const FSingularityPlayer Player(World);
	if (!Player.IsReady(*this))
	{
		return false;
	}
	World->TimeSeconds += 10.0f;

	const auto Expect = [this, &Player](const FString& Case, float Contact, float Kill, float Combat, float Move)
	{
		const FSingularityDecays Found = SingularityDecaysOf(Player);
		TestEqual(*(Case + TEXT(": the Ravager's decay, out of contact")), Found.Contact, Contact, 0.001f);
		TestEqual(*(Case + TEXT(": the Shadow's, after a kill")), Found.Kill, Kill, 0.001f);
		TestEqual(*(Case + TEXT(": the Berserker's, out of combat")), Found.Combat, Combat, 0.001f);
		TestEqual(*(Case + TEXT(": the Singularity's, after a move")), Found.Move, Move, 0.001f);
	};

	Player.Take(SingularityFourFervoursAnd({}));
	Expect(TEXT("control, the starting nodes alone"), 5.0f, 10.0f, 10.0f, 5.0f);

	// NO GROUND GIVEN (Ravager_keystone_d_kC): "Your Fervour does not decay."
	Player.Take(SingularityFourFervoursAnd({{TEXT("Ravager_keystone_d_kC"), 1, 0}}));
	Expect(TEXT("**No Ground Given**"), 0.0f, 0.0f, 0.0f, 0.0f);

	// BATTLE CRY (Berserker_trunk_007) takes 0.2 a second a point off every decay, and gives a decay to nobody without one.
	Player.Take(SingularityFourFervoursAnd({{TEXT("Berserker_trunk_007"), 5, 0}}));
	Expect(TEXT("**Battle Cry at 5 points**"), 4.0f, 9.0f, 9.0f, 4.0f);
	Player.Take({{TEXT("Berserker_trunk_000"), 1, 0}, {TEXT("Berserker_trunk_007"), 5, 0}});
	Expect(TEXT("control, Battle Cry with the Berserker's decay alone"), 0.0f, 0.0f, 9.0f, 0.0f);

	// SIEGE OF ONE (Shadow_basic_b_c1): "While you have hit a Boss in the last 2 seconds, Fervour decays 8% slower per point."
	Player.Take(SingularityFourFervoursAnd({{TEXT("Shadow_basic_b_c1"), 5, 0}}));
	Player.System->NoteStruckABoss();
	Expect(TEXT("**Siege of One at 5 points, a Boss just struck**"), 3.0f, 6.0f, 6.0f, 3.0f);
	World->TimeSeconds += 2.5f;
	Expect(TEXT("control, Siege of One 2.5 seconds after that hit"), 5.0f, 10.0f, 10.0f, 5.0f);

	// REAPER'S DUE (SoulCollector_capstone_25, option 2): "Fervour does not decay while a Boss is within 15 metres."
	Player.Take(SingularityFourFervoursAnd({{TEXT("SoulCollector_capstone_25"), 1, 2}}));
	ACataclysmEnemyCharacter* Common = SingularityCreatureAt(World, 10.0f, 0.0f);
	Expect(TEXT("control, Reaper's Due with a Common enemy at 10 metres"), 5.0f, 10.0f, 10.0f, 5.0f);
	Common->Destroy();
	ACataclysmEnemyCharacter* Boss =
		SingularityCreatureAt(World, 16.0f, 0.0f, ACataclysmEnemyCharacter::FirstBossRarityStep);
	Expect(TEXT("control, Reaper's Due with a Boss at 16 metres"), 5.0f, 10.0f, 10.0f, 5.0f);
	SingularityPlaceAt(Boss, 10.0f);
	Expect(TEXT("**Reaper's Due with a Boss at 10 metres**"), 0.0f, 0.0f, 0.0f, 0.0f);
	Boss->Destroy();

	// NOWHERE TO RUN (Ravager_capstone_200, option 1): "Your Fervour does not decay while any enemy is held this way", within
	// 8 metres. At 9 metres the Ravager's own decay counts its 3 seconds from the contact it has just lost.
	Player.Take(SingularityFourFervoursAnd({{TEXT("Ravager_capstone_200"), 1, 1}}));
	Expect(TEXT("control, Nowhere to Run with nobody there"), 5.0f, 10.0f, 10.0f, 5.0f);
	ACataclysmEnemyCharacter* Held = SingularityCreatureAt(World, 6.0f, 0.0f);
	Expect(TEXT("**Nowhere to Run with an enemy at 6 metres**"), 0.0f, 0.0f, 0.0f, 0.0f);
	SingularityPlaceAt(Held, 9.0f);
	Expect(TEXT("control, Nowhere to Run with it at 9 metres"), 0.0f, 10.0f, 10.0f, 5.0f);

	// STOKED (Ravager_basic_spine_009) and AFTERGLOW (Singularity_basic_spine_009): "Your Fervour starts to decay 1 second
	// later per point." The Ravager's and the Berserker's decays wait 3 seconds with no point, the Shadow's and the
	// Singularity's 4.
	SingularityPlaceAt(Held, 20.0f);
	struct FDelay
	{
		const TCHAR* Case;
		int32 Stoked;
		int32 Afterglow;
	};
	const FDelay Delays[] = {{TEXT("control, neither"), 0, 0},
							 {TEXT("**3 points of Stoked**"), 3, 0},
							 {TEXT("**3 points of Afterglow**"), 0, 3},
							 {TEXT("**3 points of each**"), 3, 3}};
	for (const FDelay& Each : Delays)
	{
		TArray<FSingularityPick> Others;
		if (Each.Stoked > 0)
		{
			Others.Add({TEXT("Ravager_basic_spine_009"), Each.Stoked, 0});
		}
		if (Each.Afterglow > 0)
		{
			Others.Add({TEXT("Singularity_basic_spine_009"), Each.Afterglow, 0});
		}
		Player.Take(SingularityFourFervoursAnd(Others));
		// A KILL, A BLOW, AN ENEMY IN REACH AND A MOVE, ALL NOW. The slain creature is not named, so its grace is the plain 4.
		World->TimeSeconds += 60.0f;
		UCataclysmFervour::NoteOwnKill(Player.System, nullptr);
		Player.System->NoteHitDealt();
		Player.System->NoteEnemyInReach();
		TestTrue(TEXT("set-up: the pull takes hold"), Player.Pull(Held));

		const FString Case(Each.Case);
		World->TimeSeconds += 2.9f + static_cast<float>(Each.Stoked + Each.Afterglow);
		Expect(Case + TEXT(", 2.9 seconds and a second a point later"), 0.0f, 0.0f, 0.0f, 0.0f);
		World->TimeSeconds += 0.3f;
		Expect(Case + TEXT(", 3.2 seconds and a second a point later"), 5.0f, 0.0f, 10.0f, 0.0f);
		World->TimeSeconds += 0.7f;
		Expect(Case + TEXT(", 3.9 seconds and a second a point later"), 5.0f, 0.0f, 10.0f, 0.0f);
		World->TimeSeconds += 0.3f;
		Expect(Case + TEXT(", 4.2 seconds and a second a point later"), 5.0f, 10.0f, 10.0f, 5.0f);
	}
	return true;
}

CATACLYSM_SINGULARITY_NODE_TEST(FCataclysmSingularityLostFervourTest,
	"Cataclysm.SingularityTree.FervourLostToAnyDecayPaysGravePatienceAndUnquietSouls")
{
	using namespace CataclysmSingularityNodeTest;
	// GRAVE PATIENCE (SoulCollector_basic_spine_004): "Every 5 Fervour you lose to decay restores 0.2% of your maximum health
	// per point", so 1% at 5 points. UNQUIET SOULS (SoulCollector_keystone_spine_002): "Every 5 Fervour you lose to decay
	// strikes the strongest enemy within 10 metres". Neither names a class, so each class's decay pays both.
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const FSingularityPlayer Player(World);
	if (!Player.IsReady(*this))
	{
		return false;
	}
	ACataclysmEnemyCharacter* Near = SingularityCreatureAt(World, 8.0f, 0.0f);

	struct FDecaying
	{
		const TCHAR* Class;
		const TCHAR* Start;
		float Lost;
	};
	const FDecaying Classes[] = {{TEXT("the Ravager's decay"), TEXT("Ravager_basic_spine_000"), 5.0f},
								 {TEXT("the Shadow's decay"), TEXT("Shadow_basic_spine_000"), 10.0f},
								 {TEXT("the Berserker's decay"), TEXT("Berserker_trunk_000"), 10.0f},
								 {TEXT("the Singularity's decay"), TEXT("Singularity_basic_spine_000"), 5.0f}};
	for (const FDecaying& Each : Classes)
	{
		World->TimeSeconds += 10.0f;
		Player.Take({{Each.Start, 1, 0}, {TEXT("SoulCollector_basic_spine_004"), 5, 0}});
		Player.SetHealthShare(0.5f);
		const float HealthBefore = Player.Health();
		const float NearBefore = SingularityHealthOf(Near);
		TestEqual(*FString::Printf(TEXT("set-up: what %s takes in a second"), Each.Class), SingularityDecaysOf(Player).Sum(),
				  Each.Lost, 0.001f);
		TestEqual(*FString::Printf(TEXT("**%s restores 1%% of maximum health for each 5 lost**"), Each.Class),
				  (Player.Health() - HealthBefore) / Player.MaxHealth() * 100.0f, Each.Lost / 5.0f, 0.01f);
		TestEqual(*FString::Printf(TEXT("control: with Grave Patience alone %s strikes nobody"), Each.Class),
				  SingularityHealthOf(Near), NearBefore, 0.001f);

		Player.Take({{Each.Start, 1, 0}, {TEXT("SoulCollector_keystone_spine_002"), 1, 0}});
		SingularityDecaysOf(Player);
		TestTrue(*FString::Printf(TEXT("**with Unquiet Souls %s strikes an enemy at 8 metres**"), Each.Class),
				 SingularityHealthOf(Near) < NearBefore);
	}
	return true;
}

CATACLYSM_SINGULARITY_NODE_TEST(FCataclysmSingularityOverreachTest,
	"Cataclysm.SingularityTree.AnEnemyOverreachFindsAlreadyNearCountsAsMoved")
{
	using namespace CataclysmSingularityNodeTest;
	// OVERREACH (Ravager_keystone_b_kC): "Your melee attacks reach 2 metres further and pull each enemy they hit to within 2
	// metres of you." An enemy already that near is where the pull would put it, so it is neither moved nor staggered; it
	// counts as moved, as one that stands at the end of any other pull does.
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const FSingularityPlayer Player(World);
	if (!Player.IsReady(*this))
	{
		return false;
	}

	/** One melee strike of 3 metres all round at a new creature `Metres` ahead. */
	struct FStruck
	{
		float Fervour = 0.0f;
		float Metres = 0.0f;
		bool bStaggered = false;
	};
	const auto StrikeAt = [this, World, &Player](float Metres)
	{
		FStruck Found;
		const FGameplayAbilitySpecHandle Handle = Player.System->GiveAbilityInSlot(
			UCataclysmStrikeSkill::StaticClass(), ECataclysmAbilitySlot::Heavy, /*Level=*/100, Player.Character);
		FGameplayAbilitySpec* Spec = Handle.IsValid() ? Player.System->FindAbilitySpecFromHandle(Handle) : nullptr;
		UCataclysmStrikeSkill* Swing = Spec ? Cast<UCataclysmStrikeSkill>(Spec->GetPrimaryInstance()) : nullptr;
		if (!TestNotNull(TEXT("set-up: a swing"), Swing))
		{
			return Found;
		}
		Swing->SkillName = TEXT("Test Swing");
		Swing->Params = UCataclysmSkillShapes::ParseParams(TEXT("Radius=3; Angle=360"));
		Swing->SkillTags = UCataclysmSkillShapes::TagsFromCell(TEXT("Type.Melee, Type.Strike"));
		Swing->DamagePercentOverride = 100.0f;

		ACataclysmEnemyCharacter* Enemy = SingularityCreatureAt(World, Metres, 0.0f);
		const float Full = SingularityHealthOf(Enemy);
		Player.SetFervour(0.0f);
		Swing->SwingOnce();
		TestTrue(*FString::Printf(TEXT("set-up: the creature at %.1f metres is hit"), Metres),
				 SingularityHealthOf(Enemy) < Full);
		Found.Fervour = Player.Fervour();
		Found.Metres = static_cast<float>(Enemy->GetActorLocation().Size2D()) / 100.0f;
		Found.bStaggered = UCataclysmSkillEffects::IsStaggered(Enemy);
		Enemy->Destroy();
		Player.System->ClearAbility(Handle);
		return Found;
	};

	Player.Take({{TEXT("Singularity_basic_spine_000"), 1, 0}});
	TestEqual(TEXT("control: without Overreach a melee hit at 1.5 metres pays no Fervour"), StrikeAt(1.5f).Fervour, 0.0f,
			  0.001f);

	Player.Take({{TEXT("Singularity_basic_spine_000"), 1, 0}, {TEXT("Ravager_keystone_b_kC"), 1, 0}});
	const FStruck Pulled = StrikeAt(4.5f);
	TestEqual(TEXT("an enemy at 4.5 metres is pulled to 2"), Pulled.Metres, 2.0f, 0.02f);
	TestEqual(TEXT("**and pays 2 Fervour**"), Pulled.Fervour, 2.0f, 0.001f);
	const FStruck Near = StrikeAt(1.5f);
	TestEqual(TEXT("an enemy at 1.5 metres stays there"), Near.Metres, 1.5f, 0.02f);
	TestFalse(TEXT("and is not staggered"), Near.bStaggered);
	TestEqual(TEXT("**and pays 2 Fervour as well**"), Near.Fervour, 2.0f, 0.001f);
	return true;
}

// ---------------------------------------------------------------------------
// What the player's own hits gain
// ---------------------------------------------------------------------------

CATACLYSM_SINGULARITY_NODE_TEST(FCataclysmSingularityDamageRowsTest,
	"Cataclysm.SingularityTree.FarLightStrainAndWeightBehindItRaiseAttacksAndSpellsUnderTheirConditionOnly")
{
	using namespace CataclysmSingularityNodeTest;
	// AN ATTACK deals the weapon's damage times one plus the increases. A SPELL adds damage of its own to the weapon's, which
	// the node raises, and the node then raises the whole, as every pair of an attack row and a spell row does.
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const FSingularityPlayer Player(World);
	if (!Player.IsReady(*this))
	{
		return false;
	}

	/** What an attack and a spell take from one enemy. */
	struct FBoth
	{
		float Attack = 0.0f;
		float Spell = 0.0f;
	};
	const auto HitBoth = [&Player](AActor* Enemy)
	{
		FBoth Found;
		Found.Attack = Player.Hit(Enemy, SingularityMelee).DealtToHealth;
		Found.Spell = Player.Hit(Enemy, SingularitySpell).DealtToHealth;
		return Found;
	};
	/** `On` is `Off` raised by `Share`, for the attack and for the spell. */
	const auto Expect = [this](const TCHAR* Case, const FBoth& Off, const FBoth& On, float Share)
	{
		const float Added = Off.Spell - Off.Attack;
		if (!TestTrue(*FString::Printf(TEXT("set-up, %s: both hits land and the spell adds damage"), Case),
					  Off.Attack > 0.0f && Added > 0.0f))
		{
			return;
		}
		TestEqual(*FString::Printf(TEXT("%s: an attack"), Case), On.Attack / Off.Attack, 1.0f + Share, 0.002f);
		TestEqual(*FString::Printf(TEXT("%s: a spell"), Case), On.Spell / Off.Spell,
				  (Off.Attack + Added * (1.0f + Share)) * (1.0f + Share) / Off.Spell, 0.002f);
	};
	const auto TakeForDamage = [&Player](const TCHAR* Node, int32 Points)
	{
		Player.Take({{Node, Points, 0}});
		Player.KeepOnlyConditionalRowsOf({FName(TEXT("attack_damage")), FName(TEXT("spell_damage"))}, /*Base=*/100.0f);
	};

	ACataclysmEnemyCharacter* Common = SingularityCreatureAt(World, 5.0f, 0.0f);
	ACataclysmEnemyCharacter* Elite = SingularityCreatureAt(World, 0.0f, 5.0f, 1);

	// FAR LIGHT (Singularity_basic_d_b2): "+3% increased damage per point against enemies more than 6 metres from you."
	TakeForDamage(TEXT("Singularity_basic_d_b2"), 6);
	FBoth Off = HitBoth(Common);
	SingularityPlaceAt(Common, 7.0f);
	Expect(TEXT("**Far Light at 6 points, from 5 metres to 7**"), Off, HitBoth(Common), 0.18f);
	SingularityPlaceAt(Common, 5.0f);

	// STRAIN (Singularity_basic_c_stem1): "+3% increased damage per point against Elite and stronger enemies while they are
	// staggered."
	TakeForDamage(TEXT("Singularity_basic_c_stem1"), 6);
	Off = HitBoth(Elite);
	UCataclysmSkillEffects::ApplyStagger(Player.Character, Elite, 5.0f);
	Expect(TEXT("**Strain at 6 points, an Elite staggered**"), Off, HitBoth(Elite), 0.18f);
	Off = HitBoth(Common);
	UCataclysmSkillEffects::ApplyStagger(Player.Character, Common, 5.0f);
	Expect(TEXT("control, Strain and a Common enemy staggered"), Off, HitBoth(Common), 0.0f);
	SingularityUnstagger(Common);
	SingularityUnstagger(Elite);

	// WEIGHT BEHIND IT (Singularity_basic_spine_003): "+2% increased damage per point for 4 seconds after you move an enemy."
	TakeForDamage(TEXT("Singularity_basic_spine_003"), 12);
	Off = HitBoth(Common);
	TestTrue(TEXT("set-up: the Elite is pulled"), Player.Pull(Elite));
	World->TimeSeconds += 3.9f;
	Expect(TEXT("**Weight Behind It at 12 points, 3.9 seconds after a move**"), Off, HitBoth(Common), 0.24f);
	World->TimeSeconds += 0.2f;
	Expect(TEXT("control, Weight Behind It 4.1 seconds after the move"), Off, HitBoth(Common), 0.0f);
	return true;
}

CATACLYSM_SINGULARITY_NODE_TEST(FCataclysmSingularityStaggeredTargetTest,
	"Cataclysm.SingularityTree.StressFracturesDeadCentreAndBrokenGuardAskForAStaggeredEnemy")
{
	using namespace CataclysmSingularityNodeTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const FSingularityPlayer Player(World);
	if (!Player.IsReady(*this))
	{
		return false;
	}
	ACataclysmEnemyCharacter* Enemy = SingularityCreatureAt(World, 3.0f, 0.0f);

	/** Whether a hit with these tags is a critical strike when the roll comes out at `Roll`, the enemy staggered or not. */
	const auto Crits = [&Player, Enemy](const TCHAR* Tags, float Roll, bool bStaggered)
	{
		SingularityUnstagger(Enemy);
		if (bStaggered)
		{
			UCataclysmSkillEffects::ApplyStagger(Player.Character, Enemy, 5.0f);
		}
		const CataclysmTestWorld::FScopedCritRoll Pinned(Roll);
		return Player.Hit(Enemy, Tags).bWasCritical;
	};

	// STRESS FRACTURES (Singularity_basic_spine_007): "+1% Critical Strike Chance per point, and another +1% per point against
	// staggered enemies." 8% more at 8 points; the 8% that always stand are taken away here.
	Player.Take({{TEXT("Singularity_basic_spine_007"), 8, 0}});
	Player.KeepOnlyConditionalRowsOf({FName(TEXT("crit_chance"))});
	TestTrue(TEXT("**Stress Fractures: a staggered enemy is struck critically on a roll of 7.5**"),
			 Crits(SingularityMelee, 7.5f, true));
	TestFalse(TEXT("control: and not on one of 8.5"), Crits(SingularityMelee, 8.5f, true));
	TestFalse(TEXT("control: nor an enemy that is not staggered on 7.5"), Crits(SingularityMelee, 7.5f, false));

	// DEAD CENTRE (Singularity_basic_b_a2): "+2% Critical Strike Chance per point for area skills against staggered enemies."
	Player.Take({{TEXT("Singularity_basic_b_a2"), 8, 0}});
	Player.KeepOnlyConditionalRowsOf({FName(TEXT("crit_chance"))});
	TestTrue(TEXT("**Dead Centre: an area skill strikes a staggered enemy critically on a roll of 15.5**"),
			 Crits(SingularityArea, 15.5f, true));
	TestFalse(TEXT("control: and not on one of 16.5"), Crits(SingularityArea, 16.5f, true));
	TestFalse(TEXT("control: nor an enemy that is not staggered"), Crits(SingularityArea, 15.5f, false));
	TestFalse(TEXT("control: nor does a skill that is no area skill"), Crits(SingularityMelee, 15.5f, true));

	// BROKEN GUARD (Singularity_basic_c_stem2): "Your hits ignore 3% of a staggered enemy's Armor per point." 18% at 6 points,
	// so 1000 armour on a staggered enemy stops what 820 stops on another.
	Player.Take({{TEXT("Singularity_basic_c_stem2"), 6, 0}});
	Player.KeepOnlyConditionalRowsOf({FName(TEXT("armor_penetration"))});
	const auto DealtAt = [&Player, Enemy](float Armour, bool bStaggered)
	{
		SingularityUnstagger(Enemy);
		if (bStaggered)
		{
			UCataclysmSkillEffects::ApplyStagger(Player.Character, Enemy, 5.0f);
		}
		Enemy->GetAbilitySystemComponent()->SetNumericAttributeBase(NodeCombat::GetArmorAttribute(), Armour);
		return Player.Hit(Enemy, SingularityMelee).DealtToHealth;
	};
	const float Whole = DealtAt(1000.0f, false);
	const float Broken = DealtAt(1000.0f, true);
	TestTrue(TEXT("**Broken Guard: a hit takes more from a staggered enemy of 1000 armour**"), Broken > Whole * 1.01f);
	TestEqual(TEXT("**as much as from one of 820 that is not staggered**"), Broken / DealtAt(820.0f, false), 1.0f, 0.001f);
	return true;
}

// ---------------------------------------------------------------------------
// What the player's own defences gain
// ---------------------------------------------------------------------------

CATACLYSM_SINGULARITY_NODE_TEST(FCataclysmSingularityDefenceRowsTest,
	"Cataclysm.SingularityTree.EachDamageReductionAndEvasionRowAnswersItsOwnBlowsOnly")
{
	using namespace CataclysmSingularityNodeTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const FSingularityPlayer Player(World);
	if (!Player.IsReady(*this))
	{
		return false;
	}
	ACataclysmEnemyCharacter* Common = SingularityCreatureAt(World, 3.0f, 0.0f);
	ACataclysmEnemyCharacter* Elite = SingularityCreatureAt(World, 0.0f, 3.0f, 1);

	/** Hold one node, with no other defence: its rows under a condition are all that stands before the player's health. */
	const auto TakeForDefence = [&Player](const TCHAR* Node, int32 Points, const TCHAR* Stat)
	{
		Player.Take({{Node, Points, 0}});
		Player.KeepOnlyConditionalRowsOf({FName(Stat)});
		Player.Set(NodeCombat::GetArmorAttribute(), 0.0f);
		Player.Set(NodeCombat::GetEvasionAttribute(), 0.0f);
		Player.Set(NodeCombat::GetBlockChanceAttribute(), 0.0f);
		Player.Set(NodeCombat::GetDamageReductionAttribute(), 0.0f);
	};
	/** What a hit of 100 by `Attacker` takes from the player's health, as a share of 100. */
	const auto Taken = [&Player](AActor* Attacker, bool bRanged = false, bool bSpell = false)
	{
		Player.SetHealthShare(1.0f);
		FCataclysmHitDelivery Delivery;
		Delivery.bIsMelee = !bRanged && !bSpell;
		Delivery.bIsRanged = bRanged;
		Delivery.bIsSpell = bSpell;
		FCataclysmDamageResult Found;
		UCataclysmSkillEffects::ApplyDirectDamage(Attacker, Player.Character, 100.0f, Delivery, &Found);
		return Found.DealtToHealth / 100.0f;
	};

	// NO ROOM TO SWING (Singularity_basic_a_stem2): "+1.5% Damage Reduction per point against staggered enemies."
	TakeForDefence(TEXT("Singularity_basic_a_stem2"), 6, TEXT("damage_reduction"));
	TestEqual(TEXT("control, No Room to Swing: an enemy that is not staggered"), Taken(Common), 1.0f, 0.001f);
	UCataclysmSkillEffects::ApplyStagger(Player.Character, Common, 5.0f);
	TestEqual(TEXT("**No Room to Swing at 6 points: a staggered enemy's hit takes 9% less**"), Taken(Common), 0.91f, 0.001f);
	SingularityUnstagger(Common);

	// ONE TO FACE (Singularity_basic_c_a2): "+1% Damage Reduction per point against Elite and stronger enemies."
	TakeForDefence(TEXT("Singularity_basic_c_a2"), 8, TEXT("damage_reduction"));
	TestEqual(TEXT("control, One to Face: a Common enemy"), Taken(Common), 1.0f, 0.001f);
	TestEqual(TEXT("**One to Face at 8 points: an Elite's hit takes 8% less**"), Taken(Elite), 0.92f, 0.001f);

	// BENT LIGHT (Singularity_basic_d_b0): "+1.5% Damage Reduction per point against ranged attacks and spells." A spell that
	// flies is met once.
	TakeForDefence(TEXT("Singularity_basic_d_b0"), 8, TEXT("damage_reduction"));
	TestEqual(TEXT("control, Bent Light: a melee attack"), Taken(Common), 1.0f, 0.001f);
	TestEqual(TEXT("**Bent Light at 8 points: a ranged attack takes 12% less**"), Taken(Common, true, false), 0.88f, 0.001f);
	TestEqual(TEXT("**a spell too**"), Taken(Common, false, true), 0.88f, 0.001f);
	TestEqual(TEXT("**and a ranged spell once, not twice**"), Taken(Common, true, true), 0.88f, 0.001f);

	// BRACED FOR LANDING (Singularity_basic_d_c1): "+1.5% Damage Reduction per point for 3 seconds after you use your Movement
	// skill."
	TakeForDefence(TEXT("Singularity_basic_d_c1"), 6, TEXT("damage_reduction"));
	TestEqual(TEXT("control, Braced for Landing: no Movement skill used"), Taken(Common), 1.0f, 0.001f);
	Player.System->NoteMovementSkillUsed();
	World->TimeSeconds += 2.9f;
	TestEqual(TEXT("**Braced for Landing at 6 points: 9% less 2.9 seconds after it**"), Taken(Common), 0.91f, 0.001f);
	World->TimeSeconds += 0.2f;
	TestEqual(TEXT("control: and nothing at 3.1 seconds"), Taken(Common), 1.0f, 0.001f);

	// HELD WEIGHT (Singularity_basic_d_stem2): "+1% Damage Reduction per point while you hold 50 or more Fervour."
	TakeForDefence(TEXT("Singularity_basic_d_stem2"), 8, TEXT("damage_reduction"));
	Player.SetFervour(49.0f);
	TestEqual(TEXT("control, Held Weight: 49 Fervour"), Taken(Common), 1.0f, 0.001f);
	Player.SetFervour(50.0f);
	TestEqual(TEXT("**Held Weight at 8 points: 8% less at 50 Fervour**"), Taken(Common), 0.92f, 0.001f);

	// TURNED ASIDE (Singularity_basic_d_b1): "+1.5% evasion chance per point against enemies more than 6 metres from you."
	TakeForDefence(TEXT("Singularity_basic_d_b1"), 6, TEXT("evasion"));
	const auto EvadesFrom = [&Player, Common](float Metres, float Roll)
	{
		SingularityPlaceAt(Common, Metres);
		Player.SetHealthShare(1.0f);
		const CataclysmTestWorld::FScopedEvasionRoll Pinned(Roll);
		FCataclysmDamageResult Found;
		UCataclysmSkillEffects::ApplyDirectDamage(Common, Player.Character, 100.0f, FCataclysmHitDelivery(), &Found);
		return Found.bEvaded;
	};
	TestTrue(TEXT("**Turned Aside at 6 points: a hit from 7 metres is evaded on a roll of 8.5**"), EvadesFrom(7.0f, 8.5f));
	TestFalse(TEXT("control: and not on one of 9.5"), EvadesFrom(7.0f, 9.5f));
	TestFalse(TEXT("control: nor one from 5 metres on 8.5"), EvadesFrom(5.0f, 8.5f));
	return true;
}

// ---------------------------------------------------------------------------
// How fast the player attacks and walks
// ---------------------------------------------------------------------------

CATACLYSM_SINGULARITY_NODE_TEST(FCataclysmSingularitySpeedRowsTest,
	"Cataclysm.SingularityTree.InTheThickWithoutRestAndCarriedAlongAnswerTheirStateOnly")
{
	using namespace CataclysmSingularityNodeTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const FSingularityPlayer Player(World);
	if (!Player.IsReady(*this))
	{
		return false;
	}
	SingularityCreatureAt(World, 0.0f, 3.0f);
	ACataclysmEnemyCharacter* Elite = SingularityCreatureAt(World, 0.0f, 5.0f, 1);
	ACataclysmEnemyCharacter* Third = SingularityCreatureAt(World, 9.0f, 0.0f);

	/** How much faster than its weapon the player attacks. Increases add up, so the difference of two is a node's own. */
	const auto AttackSpeed = [&Player]
	{
		return UCataclysmBasicAttack::AttackSpeedRatioFor(Player.System, FGameplayTagContainer(), Player.Character);
	};

	// IN THE THICK (Singularity_basic_a_b1): "+1% increased Attack Speed per point while three or more enemies are within 8
	// metres of you."
	Player.Take({{TEXT("Singularity_basic_a_b1"), 8, 0}});
	const float WithTwo = AttackSpeed();
	SingularityPlaceAt(Third, 7.0f);
	TestEqual(TEXT("**In the Thick at 8 points: 8% faster when the third enemy comes within 8 metres**"),
			  AttackSpeed() - WithTwo, 0.08f, 0.0005f);
	SingularityPlaceAt(Third, 9.0f);
	TestEqual(TEXT("control: and no more when it leaves"), AttackSpeed() - WithTwo, 0.0f, 0.0005f);

	// WITHOUT REST (Singularity_basic_c_b2): "+1% increased Attack Speed per point for 2 seconds after you hit a Boss."
	ACataclysmEnemyCharacter* Boss =
		SingularityCreatureAt(World, 0.0f, -5.0f, ACataclysmEnemyCharacter::FirstBossRarityStep);
	Player.Take({{TEXT("Singularity_basic_c_b2"), 8, 0}});
	const float Rested = AttackSpeed();
	Player.Hit(Elite, SingularityMelee);
	TestEqual(TEXT("control, Without Rest: a hit on an Elite"), AttackSpeed() - Rested, 0.0f, 0.0005f);
	Player.Hit(Boss, SingularityMelee);
	World->TimeSeconds += 1.9f;
	TestEqual(TEXT("**Without Rest at 8 points: 8% faster 1.9 seconds after a hit on a Boss**"), AttackSpeed() - Rested, 0.08f,
			  0.0005f);
	World->TimeSeconds += 0.2f;
	TestEqual(TEXT("control: and no more at 2.1 seconds"), AttackSpeed() - Rested, 0.0f, 0.0005f);

	// CARRIED ALONG (Singularity_basic_spine_002): "+2% increased Movement Speed per point for 4 seconds after you move an
	// enemy." Read off the movement component, which is what the character walks at. AT ONCE, with nobody asking for it to be
	// worked out again: a move is an event, and every event works it out.
	Player.Take({{TEXT("Singularity_basic_spine_002"), 6, 0}});
	const auto Walk = [&Player] { return Player.Character->GetCharacterMovement()->MaxWalkSpeed; };
	Player.Character->RefreshMovementSpeed();
	const float Before = Walk();
	if (!TestTrue(TEXT("set-up: the player walks at a speed"), Before > 0.0f))
	{
		return false;
	}
	TestTrue(TEXT("set-up: an enemy is pulled"), Player.Pull(Third));
	TestEqual(TEXT("**Carried Along at 6 points: 12% faster after a move**"), Walk() / Before, 1.12f, 0.001f);
	World->TimeSeconds += 4.1f;
	Player.Character->RefreshMovementSpeed();
	TestEqual(TEXT("control: and no more 4.1 seconds after it"), Walk() / Before, 1.0f, 0.001f);
	return true;
}

#undef CATACLYSM_SINGULARITY_NODE_TEST

#endif // WITH_AUTOMATION_TESTS
