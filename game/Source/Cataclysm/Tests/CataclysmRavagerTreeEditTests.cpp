// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmAllResistanceAttributeSet.h"
#include "AbilitySystem/CataclysmClassResourceAttributeSet.h"
#include "AbilitySystem/CataclysmCombatAttributeSet.h"
#include "AbilitySystem/CataclysmCombatEvents.h"
#include "AbilitySystem/CataclysmDamageCalculation.h"
#include "AbilitySystem/CataclysmDebuffs.h"
#include "AbilitySystem/CataclysmFear.h"
#include "AbilitySystem/CataclysmFervour.h"
#include "AbilitySystem/CataclysmFollowThrough.h"
#include "AbilitySystem/CataclysmSilence.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmSkillTemplates.h"
#include "AbilitySystem/CataclysmTargeting.h"
#include "AbilitySystem/CataclysmTaunt.h"
#include "AbilitySystem/CataclysmTeams.h"
#include "AbilitySystem/CataclysmTriggeredSkill.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "AbilitySystem/CataclysmWadeIn.h"
#include "AbilitySystem/CataclysmWarFervour.h"
#include "AbilitySystem/CataclysmWeaponSkills.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "Character/CataclysmPassiveTree.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "Dungeon/CataclysmFloorHazardSource.h"
#include "Items/CataclysmEquipmentComponent.h"
#include "Items/CataclysmItem.h"
#include "Items/CataclysmWeaponSlotsComponent.h"
#include "Player/CataclysmPlayerState.h"
#include "Tests/CataclysmTestWorld.h"
#include "AbilitySystemComponent.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "Misc/ScopeExit.h"

/**
 * The owner's Ravager tree edit of 2026-12-21: what each changed node does, on a possessed level 100 Demonic player who
 * took it through `SetPassiveAllocation`, with a control beside each.
 *
 * NO NODE'S ROW HERE IS WRITTEN BY HAND, so a node whose generated row is missing or wrong fails in play and not only in a
 * row check.
 */
namespace CataclysmRavagerTreeEditTest
{
	using Vital = UCataclysmVitalAttributeSet;
	using Resource = UCataclysmClassResourceAttributeSet;

	/** One node to take: its points, and the option chosen for a capstone or 0. */
	struct FRavagerEditPick
	{
		const TCHAR* Node;
		int32 Points;
		int32 Option;
	};

	/** A possessed level 100 Demonic player at the origin, its equipment and its ability system. */
	struct FRavagerEditPlayer
	{
		explicit FRavagerEditPlayer(UWorld* World)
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

		/** Put a Greataxe carrying these damage types in the first hand, so the trees of each are within reach. */
		bool WearGreataxeOf(FAutomationTestBase& Test, const TArray<FName>& DamageTypes) const
		{
			FCataclysmItem Item;
			Item.Base = FName(TEXT("Weapon_Greataxe"));
			Item.GearLevel = 0;
			Item.DamageTypes = DamageTypes;
			FCataclysmItem Removed;
			FCataclysmItem AlsoRemoved;
			const ECataclysmEquipResult Result =
				Equipment->EquipInto(Item, ECataclysmGearSlot::Weapon1, Removed, AlsoRemoved);
			return Test.TestTrue(TEXT("set-up: the Greataxe goes on"),
								 Result == ECataclysmEquipResult::Equipped || Result == ECataclysmEquipResult::Swapped);
		}

		/** Put on boots carrying this benefit, and this drawback at its worst roll. */
		bool WearBootsWith(FAutomationTestBase& Test, const TCHAR* Drawback,
						   const TCHAR* Benefit = TEXT("Positive_Ultimate_has_1_3_additional_charges")) const
		{
			FCataclysmItem Item;
			Item.Base = FName(TEXT("Boots_Sabatons"));
			FCataclysmRolledEnchantment Rolled;
			Rolled.Positive = FName(Benefit);
			Rolled.Negative = FName(Drawback);
			Rolled.NegativeRoll = 1.0f;
			Item.Enchantments.Add(Rolled);
			Item.EnchantmentCount = 1;
			FCataclysmItem Removed;
			FCataclysmItem AlsoRemoved;
			const ECataclysmEquipResult Result =
				Equipment->EquipInto(Item, ECataclysmGearSlot::Boots, Removed, AlsoRemoved);
			return Test.TestTrue(TEXT("set-up: the boots go on"),
								 Result == ECataclysmEquipResult::Equipped || Result == ECataclysmEquipResult::Swapped);
		}

		/** Every hold off, the 5 second window of a stun with them, and back to the origin. */
		void Release() const
		{
			using Effects = UCataclysmSkillEffects;
			const TArray<FGameplayTag> Held = {Effects::StunnedTag(), Effects::KnockedDownTag(), Effects::StaggeredTag(),
											   Effects::PinnedTag(), UCataclysmFear::FearedTag(), Effects::StunImmuneTag()};
			for (const FGameplayTag& Each : Held)
			{
				Effects::RemoveEffectsGranting(Character, Each);
			}
			Character->SetActorLocation(FVector::ZeroVector);
		}

		/**
		 * Hold exactly these nodes, at full health and no Fervour, with no energy shield.
		 *
		 * ITS ARMOUR AND ITS DAMAGE REDUCTION STAND. The game reads a player's from the stat line its equipment records and
		 * not from the attributes, so a test that measures what a hit takes sends one that cannot be mitigated.
		 */
		void Take(const TArray<FRavagerEditPick>& Picks) const
		{
			FCataclysmPassiveAllocation Allocation;
			for (const FRavagerEditPick& Each : Picks)
			{
				Allocation.Add(FName(Each.Node), Each.Points);
				if (Each.Option > 0)
				{
					Allocation.SetChosenOption(FName(Each.Node), Each.Option);
				}
			}
			State->SetPassiveAllocation(Allocation, TArray<FName>());
			Equipment->RefreshAttributes(System);
			System->SetNumericAttributeBase(Vital::GetMaxEnergyShieldAttribute(), 0.0f);
			System->SetNumericAttributeBase(Vital::GetEnergyShieldAttribute(), 0.0f);
			SetFervour(0.0f);
			SetHealthShare(1.0f);
		}

		/** The weapon skill table's own row `Row`, granted as a weapon grants it. Null when its skill is not `Name`. */
		UCataclysmSkillTemplate* GrantRow(FAutomationTestBase& Test, const TCHAR* Row, const TCHAR* Name,
										  FGameplayAbilitySpecHandle& OutHandle) const
		{
			FCataclysmWeaponSkill Skill;
			if (!Test.TestTrue(*FString::Printf(TEXT("set-up: the row %s exists"), Row),
							   UCataclysmWeaponSkills::SkillOfRow(UCataclysmWeaponSkills::LoadGeneratedTable(),
																  FName(Row), Skill))
				|| !Test.TestEqual(*FString::Printf(TEXT("set-up: the skill of the row %s"), Row), Skill.Name,
								   FString(Name)))
			{
				return nullptr;
			}
			OutHandle = System->GiveAbilityInSlot(UCataclysmWeaponSkills::TemplateFor(Skill.Shape), Skill.Slot,
												  /*Level=*/100, Character);
			FGameplayAbilitySpec* Spec = OutHandle.IsValid() ? System->FindAbilitySpecFromHandle(OutHandle) : nullptr;
			UCataclysmSkillTemplate* Held = Spec ? Cast<UCataclysmSkillTemplate>(Spec->GetPrimaryInstance()) : nullptr;
			if (Test.TestNotNull(*FString::Printf(TEXT("set-up: %s is granted"), Name), Held))
			{
				UCataclysmWeaponSkills::StampOnto(*Held, Skill);
			}
			return Held;
		}

		/** A strike in the Heavy slot at the character's whole weapon damage, with these cells and these tags. */
		UCataclysmStrikeSkill* GrantSwing(const TCHAR* Cells, const TCHAR* Tags, FGameplayAbilitySpecHandle& OutHandle) const
		{
			OutHandle = System->GiveAbilityInSlot(UCataclysmStrikeSkill::StaticClass(), ECataclysmAbilitySlot::Heavy,
												  /*Level=*/100, Character);
			FGameplayAbilitySpec* Spec = OutHandle.IsValid() ? System->FindAbilitySpecFromHandle(OutHandle) : nullptr;
			UCataclysmStrikeSkill* Swing = Spec ? Cast<UCataclysmStrikeSkill>(Spec->GetPrimaryInstance()) : nullptr;
			if (Swing)
			{
				Swing->SkillName = TEXT("Test Swing");
				Swing->Params = UCataclysmSkillShapes::ParseParams(Cells);
				Swing->SkillTags = UCataclysmSkillShapes::TagsFromCell(Tags);
				Swing->DamagePercentOverride = 100.0f;
			}
			return Swing;
		}

		float MaxHealth() const { return System->GetNumericAttribute(Vital::GetMaxHealthAttribute()); }
		float Health() const { return System->GetNumericAttribute(Vital::GetHealthAttribute()); }
		void SetHealthShare(float Share) const
		{
			System->SetNumericAttributeBase(Vital::GetHealthAttribute(), MaxHealth() * Share);
		}
		float Fervour() const { return System->GetNumericAttribute(Resource::GetClassResourceAttribute()); }
		void SetFervour(float Held) const
		{
			System->SetNumericAttributeBase(Resource::GetClassResourceAttribute(), Held);
		}

		ACataclysmPlayerState* State = nullptr;
		ACataclysmPlayerCharacter* Character = nullptr;
		UCataclysmAbilitySystemComponent* System = nullptr;
		UCataclysmEquipmentComponent* Equipment = nullptr;
	};

	/** A creature on the monsters' side at (X, Y) metres holding `Health`, with no defences and no attack. */
	ACataclysmEnemyCharacter* RavagerEditCreatureAt(UWorld* World, float X, float Y, float Health)
	{
		FActorSpawnParameters Spawn;
		Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		ACataclysmEnemyCharacter* Made = World->SpawnActor<ACataclysmEnemyCharacter>(
			FVector(X * 100.0f, Y * 100.0f, 0.0f), FRotator::ZeroRotator, Spawn);
		if (Made)
		{
			Made->SetGenericTeamId(UCataclysmTeams::IdFor(ECataclysmTeam::Monsters));
			Made->SetHealth(Health);
			Made->SetArmour(0.0f);
			Made->SetAttackDamage(0.0f);
			UAbilitySystemComponent* Its = Made->GetAbilitySystemComponent();
			Its->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetArmorAttribute(), 0.0f);
			Its->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetEvasionAttribute(), 0.0f);
			Its->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetBlockChanceAttribute(), 0.0f);
			Its->SetNumericAttributeBase(UCataclysmAllResistanceAttributeSet::GetAllResistanceAttribute(), 0.0f);
		}
		return Made;
	}

	/** One kind of crowd control: its name, and whether `By` applying it to `To` took hold. */
	struct FRavagerEditHold
	{
		const TCHAR* Kind;
		TFunction<bool(AActor* By, AActor* To)> TakesHold;
	};
	/** The kinds an attack applies. Each is the call the skills and the creatures make. */
	TArray<FRavagerEditHold> RavagerEditHolds()
	{
		using Effects = UCataclysmSkillEffects;
		return {
			{TEXT("a stun"), [](AActor* By, AActor* To)
			 { return Effects::ApplyStun(By, To, 2.0f, /*DamageDealt=*/0.0f, /*bStunIsDesigned=*/true); }},
			{TEXT("a knockdown"), [](AActor* By, AActor* To)
			 { return Effects::ApplyKnockdown(By, To, 2.0f, /*DamageDealt=*/0.0f, /*bKnockdownIsDesigned=*/true); }},
			{TEXT("a stagger"), [](AActor* By, AActor* To) { return Effects::ApplyStagger(By, To); }},
			{TEXT("a knockback"), [](AActor* By, AActor* To) { return Effects::ApplyKnockback(By, To, 200.0f); }},
			{TEXT("a push aside"), [](AActor* By, AActor* To)
			 { return Effects::ApplyPushAside(By, To, FVector(0.0f, 1.0f, 0.0f), 200.0f); }},
			{TEXT("a pull"), [](AActor* By, AActor* To) { return Effects::ApplyPull(By, To, 100.0f); }},
			{TEXT("a launch"), [](AActor* By, AActor* To) { return Effects::ApplyLaunch(By, To, 100.0f); }},
			{TEXT("a pin"), [](AActor* By, AActor* To) { return Effects::ApplyPin(By, To, 2.0f); }},
			{TEXT("a fear"), [](AActor* By, AActor* To)
			 { return UCataclysmFear::ApplyFear(By, To, 2.0f, By->GetActorLocation()); }},
			{TEXT("a taunt"), [](AActor* By, AActor* To) { return UCataclysmTaunt::ApplyTaunt(By, To, 2.0f); }}};
	}

	/** The seconds of stun left on `Who`, or nought. */
	float RavagerEditStunLeftOn(const AActor* Who)
	{
		const UAbilitySystemComponent* Its = UCataclysmTargeting::AbilitySystemOf(Who);
		float Longest = 0.0f;
		if (Its)
		{
			for (const float Left : Its->GetActiveEffectsTimeRemaining(FGameplayEffectQuery::MakeQuery_MatchAnyOwningTags(
					 FGameplayTagContainer(UCataclysmSkillEffects::StunnedTag()))))
			{
				Longest = FMath::Max(Longest, Left);
			}
		}
		return Longest;
	}

	/** What one second of each class's Fervour decay takes from a player holding 50. */
	struct FRavagerEditDecays
	{
		float OutOfContact = 0.0f; // The Ravager's, 5 a second.
		float AfterAKill = 0.0f;   // The Shadow's, 10 a second.
		float OutOfCombat = 0.0f;  // The Berserker's, 10 a second.
	};
	FRavagerEditDecays RavagerEditDecaysOf(const FRavagerEditPlayer& Player)
	{
		const auto Taken = [&Player](TFunctionRef<void()> Step)
		{
			Player.SetFervour(50.0f);
			Step();
			return 50.0f - Player.Fervour();
		};
		FRavagerEditDecays Found;
		Found.OutOfContact = Taken([&Player] { UCataclysmFervour::DecayStep(Player.Character, 1.0f); });
		Found.AfterAKill = Taken([&Player] { UCataclysmFervour::KillDecayStep(Player.System, 1.0f); });
		Found.OutOfCombat = Taken([&Player] { FCataclysmWarFervour::OutOfCombatDecayStep(Player.Character, 1.0f); });
		return Found;
	}

	/** The three starting nodes whose Fervour decays, and `Others`. Their trees need Demonic, Death and War. */
	TArray<FRavagerEditPick> RavagerEditStartingNodesAnd(const TArray<FRavagerEditPick>& Others)
	{
		TArray<FRavagerEditPick> Picks = {{TEXT("Ravager_basic_spine_000"), 1, 0},
										  {TEXT("Shadow_basic_spine_000"), 1, 0},
										  {TEXT("Berserker_trunk_000"), 1, 0}};
		Picks.Append(Others);
		return Picks;
	}
	const TArray<FName> RavagerEditThreeTypes = {FName(TEXT("Demonic")), FName(TEXT("Death")), FName(TEXT("War"))};
}

#define CATACLYSM_RAVAGER_EDIT_TEST(TestClass, TestName) \
	IMPLEMENT_SIMPLE_AUTOMATION_TEST(TestClass, TestName, \
		EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter) \
	bool TestClass::RunTest(const FString& Parameters)

// ---------------------------------------------------------------------------
// Follow Through
// ---------------------------------------------------------------------------

CATACLYSM_RAVAGER_EDIT_TEST(FCataclysmRavagerFollowThroughTest,
	"Cataclysm.RavagerTreeEdit.FollowThroughRepeatsNoMovementSkillAndNoAttackThatHoldsYouInPlace")
{
	using namespace CataclysmRavagerTreeEditTest;
	// FOLLOW THROUGH (Ravager_keystone_b_kB): "Killing an enemy with a melee attack immediately repeats that attack at no
	// cost, no more than once every 3 seconds. Kills by a minion, a Movement skill or an attack that holds you in place
	// repeat nothing." Each skill is the weapon skill table's own row, granted as a weapon grants it. THE CONTROLS: a
	// swing of the Axe, and Pyroclasm's spin, which its user walks through.
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const FRavagerEditPlayer Player(World);
	if (!TestTrue(TEXT("set-up: a possessed player"), Player.IsUsable()))
	{
		return false;
	}
	Player.Take({{TEXT("Ravager_keystone_b_kB"), 1, 0}});

	const auto KillRepeats = [this, &Player](const TCHAR* Row, const TCHAR* Name) -> bool
	{
		FGameplayAbilitySpecHandle Handle;
		if (!Player.GrantRow(*this, Row, Name, Handle))
		{
			return false;
		}
		const bool bEarned = UCataclysmFollowThrough::NoteMeleeKill(Player.Character, FName(Name));
		TestEqual(*FString::Printf(TEXT("%s: a repeat waits exactly when one was earned"), Name),
				  Player.System->PendingFollowThrough().IsValid(), bEarned);
		Player.System->ClearPendingFollowThrough();
		Player.System->ClearAbility(Handle);
		return bEarned;
	};

	TestTrue(TEXT("control: Cleaving Blow's kill repeats it"), KillRepeats(TEXT("War_Axe_Heavy"), TEXT("Cleaving Blow")));
	TestTrue(TEXT("control: and Pyroclasm's, whose user walks while it spins"),
			 KillRepeats(TEXT("Demonic_Greataxe_Ultimate"), TEXT("Pyroclasm")));

	TestFalse(TEXT("**Everywhere at Once moves you, so its kill repeats nothing**"),
			  KillRepeats(TEXT("Demonic_Dagger_Ultimate"), TEXT("Everywhere at Once")));
	TestFalse(TEXT("**nor does Danse Macabre's**"),
			  KillRepeats(TEXT("Death_Sword_Ultimate"), TEXT("Danse Macabre")));
	TestFalse(TEXT("**nor Pale Rider's**"), KillRepeats(TEXT("Death_Spear_Ultimate"), TEXT("Pale Rider")));

	TestFalse(TEXT("**Backswing holds you in place, so its kill repeats nothing**"),
			  KillRepeats(TEXT("Demonic_Greatsword_Heavy"), TEXT("Backswing")));
	TestFalse(TEXT("**nor does The Whole Weight's**"),
			  KillRepeats(TEXT("Demonic_Greatsword_Ultimate"), TEXT("The Whole Weight")));
	TestFalse(TEXT("**nor Warlord's Decree's**"),
			  KillRepeats(TEXT("War_Greatsword_Ultimate"), TEXT("Warlord's Decree")));
	TestFalse(TEXT("**nor Skull Splitter's**"), KillRepeats(TEXT("War_Axe_Ultimate"), TEXT("Skull Splitter")));

	TestTrue(TEXT("none of them spent the 3 seconds"), Player.System->MayFollowThrough());
	return true;
}

// ---------------------------------------------------------------------------
// Unstoppable
// ---------------------------------------------------------------------------

CATACLYSM_RAVAGER_EDIT_TEST(FCataclysmRavagerUnstoppableTest,
	"Cataclysm.RavagerTreeEdit.UnstoppableStopsEveryCrowdControlWithAnEnemyNearWhateverLengthensIt")
{
	using namespace CataclysmRavagerTreeEditTest;
	// UNSTOPPABLE (Ravager_keystone_spine_003): "While an enemy is within 4 metres of you, nothing lowers your Movement
	// Speed and no crowd control can be applied to you." The player wears boots with "CC effects applied to you last
	// 40%-70% longer" at 70, which is 70 crowd control resistance less: with the 100 resistance this node gave until
	// 2026-12-21 a stun landed. THE CONTROLS: the same enemy without the node, and with it at 9 metres. The movement half is
	// measured by `Cataclysm.PartialClauses.UnstoppableDropsARealRavagersWornSlowOnlyWithAnEnemyNear`.
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const FRavagerEditPlayer Player(World);
	ACataclysmEnemyCharacter* Enemy = RavagerEditCreatureAt(World, 3.0f, 0.0f, 100000.0f);
	if (!TestTrue(TEXT("set-up: a possessed player"), Player.IsUsable()) || !TestNotNull(TEXT("set-up: an enemy"), Enemy)
		|| !Player.WearBootsWith(*this, TEXT("Negative_CC_effects_applied_to_you_last_40_70_longer")))
	{
		return false;
	}

	const auto Expect = [this, &Player, Enemy](const TCHAR* Case, float Metres, bool bTakesHold)
	{
		for (const FRavagerEditHold& Each : RavagerEditHolds())
		{
			Player.Release();
			Enemy->SetActorLocation(FVector(Metres * 100.0f, 0.0f, 0.0f));
			TestEqual(*FString::Printf(TEXT("%s: whether %s takes hold"), Case, Each.Kind),
					  Each.TakesHold(Enemy, Player.Character), bTakesHold);
		}
		Player.Release();
		UCataclysmTaunt::EndTauntsBy(Enemy);
	};

	Player.Take({});
	Expect(TEXT("control, without the node and the enemy at 3 metres"), 3.0f, true);

	Player.Take({{TEXT("Ravager_keystone_spine_003"), 1, 0}});
	TestTrue(TEXT("set-up: the boots make a second of crowd control longer than a second"),
			 UCataclysmSkillEffects::AfterCrowdControlResistance(Player.Character, 1.0f) > 1.0f);
	Expect(TEXT("**Unstoppable, the enemy at 3 metres**"), 3.0f, false);
	Expect(TEXT("control, Unstoppable, the enemy at 9 metres"), 9.0f, true);
	return true;
}

// ---------------------------------------------------------------------------
// Unbreaking
// ---------------------------------------------------------------------------

CATACLYSM_RAVAGER_EDIT_TEST(FCataclysmRavagerUnbreakingTest,
	"Cataclysm.RavagerTreeEdit.UnbreakingLimitsAHitToAQuarterOfMaximumHealthWithThreeEnemiesNear")
{
	using namespace CataclysmRavagerTreeEditTest;
	// UNBREAKING (Ravager_keystone_a_kA): "While three or more enemies are within 4 metres of you, no single hit can take
	// more than a quarter of your maximum health. A Boss's hits are not limited." One of three creatures strikes a player
	// at full health for 60% of its maximum. THE CONTROLS: the same hit without the node, with two creatures near, from a
	// Boss and as damage over time, each taking the whole 60%, and a hit of 20%, which the limit does not touch.
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const FRavagerEditPlayer Player(World);
	ACataclysmEnemyCharacter* Striker = RavagerEditCreatureAt(World, 2.0f, 0.0f, 100000.0f);
	ACataclysmEnemyCharacter* Second = RavagerEditCreatureAt(World, 0.0f, 2.0f, 100000.0f);
	ACataclysmEnemyCharacter* Third = RavagerEditCreatureAt(World, 0.0f, 9.0f, 100000.0f);
	if (!TestTrue(TEXT("set-up: a possessed player"), Player.IsUsable())
		|| !TestTrue(TEXT("set-up: three creatures"), Striker && Second && Third)
		|| !Player.WearGreataxeOf(*this, RavagerEditThreeTypes))
	{
		return false;
	}
	const auto LostTo = [&Player, Striker](float ShareOfMaximum, bool bDamageOverTime = false)
	{
		Player.SetHealthShare(1.0f);
		FCataclysmHitDelivery Delivery;
		Delivery.bIsDamageOverTime = bDamageOverTime;
		// A BLOW THAT THE PLAYER'S ARMOUR, DAMAGE REDUCTION AND EVASION DO NOT LOWER, so the whole of it reaches the limit
		// measured here. The limit comes after those steps and does not read this mark.
		Delivery.bCannotBeMitigated = true;
		UCataclysmSkillEffects::ApplyDirectDamage(Striker, Player.Character, Player.MaxHealth() * ShareOfMaximum, Delivery);
		return 1.0f - Player.Health() / Player.MaxHealth();
	};
	const FVector Near(0.0f, -200.0f, 0.0f);

	Player.Take({});
	Third->SetActorLocation(Near);
	TestEqual(TEXT("control: without the node and three near, the hit takes 60%"), LostTo(0.6f), 0.6f, 0.001f);

	Player.Take({{TEXT("Ravager_keystone_a_kA"), 1, 0}});
	Third->SetActorLocation(FVector(0.0f, 900.0f, 0.0f));
	TestEqual(TEXT("control: with it and two near, 60%"), LostTo(0.6f), 0.6f, 0.001f);
	Third->SetActorLocation(Near);
	TestEqual(TEXT("**with it and three near, a quarter**"), LostTo(0.6f), 0.25f, 0.001f);
	TestEqual(TEXT("a hit of 20% still takes 20%"), LostTo(0.2f), 0.2f, 0.001f);
	TestEqual(TEXT("damage over time is not a hit and takes 60%"), LostTo(0.6f, /*bDamageOverTime=*/true), 0.6f, 0.001f);
	Striker->RarityStep = ACataclysmEnemyCharacter::FirstBossRarityStep;
	TestEqual(TEXT("**and a Boss's hit takes 60%**"), LostTo(0.6f), 0.6f, 0.001f);
	Striker->RarityStep = 0;

	// WITH THE BULWARK'S UNBROKEN TOO, the limit comes first: 15% of the quarter is paid by Fervour, not of the 60%.
	Player.Take({{TEXT("Ravager_keystone_a_kA"), 1, 0}, {TEXT("Bulwark_keystone_trunk_001"), 1, 0}});
	Player.SetFervour(80.0f);
	TestEqual(TEXT("with Unbroken above 50 Fervour, 85% of the quarter"), LostTo(0.6f), 0.2125f, 0.001f);
	return true;
}

// ---------------------------------------------------------------------------
// Overreach
// ---------------------------------------------------------------------------

CATACLYSM_RAVAGER_EDIT_TEST(FCataclysmRavagerOverreachTest,
	"Cataclysm.RavagerTreeEdit.OverreachPullsEachEnemyAMeleeAttackHitsUnlessTheAttackMovesItAlready")
{
	using namespace CataclysmRavagerTreeEditTest;
	// OVERREACH (Ravager_keystone_b_kC): "Your melee attacks reach 2 metres further and pull each enemy they hit to within
	// 2 metres of you. Attacks that already move enemies get only the reach, and Movement skills get neither." One strike
	// all round at a creature in front of the player, a new creature each time. THE CONTROLS: the same strikes without the
	// node, and a strike that is no melee attack.
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const FRavagerEditPlayer Player(World);
	if (!TestTrue(TEXT("set-up: a possessed player"), Player.IsUsable())
		|| !Player.WearGreataxeOf(*this, {FName(TEXT("Demonic"))}))
	{
		return false;
	}

	/** One strike at a creature `Metres` ahead: whether it was hit, where it ends in metres, and what holds it. */
	struct FStruck
	{
		bool bHit = false;
		float Metres = 0.0f;
		bool bStaggered = false;
		bool bPinned = false;
	};
	const auto StrikeAt = [this, World, &Player](float Metres, const TCHAR* Cells, const TCHAR* Tags) -> FStruck
	{
		constexpr float Health = 1000000.0f;
		FGameplayAbilitySpecHandle Handle;
		UCataclysmStrikeSkill* Swing = Player.GrantSwing(Cells, Tags, Handle);
		ACataclysmEnemyCharacter* Enemy = RavagerEditCreatureAt(World, Metres, 0.0f, Health);
		FStruck Found;
		if (TestTrue(TEXT("set-up: a swing and a creature"), Swing && Enemy))
		{
			Swing->SwingOnce();
			const UAbilitySystemComponent* Its = Enemy->GetAbilitySystemComponent();
			Found.bHit = Its->GetNumericAttribute(Vital::GetHealthAttribute()) < Health;
			Found.Metres = static_cast<float>(Enemy->GetActorLocation().Size2D()) / 100.0f;
			Found.bStaggered = Its->HasMatchingGameplayTag(UCataclysmSkillEffects::StaggeredTag());
			Found.bPinned = Its->HasMatchingGameplayTag(UCataclysmSkillEffects::PinnedTag());
			Enemy->Destroy();
		}
		Player.System->ClearAbility(Handle);
		return Found;
	};
	const TCHAR* Melee = TEXT("Type.Melee, Type.Strike");

	Player.Take({});
	TestFalse(TEXT("control: without the node a strike of 3 metres does not reach a creature at 4.5"),
			  StrikeAt(4.5f, TEXT("Radius=3; Angle=360"), Melee).bHit);
	const FStruck Plain = StrikeAt(4.5f, TEXT("Radius=5; Angle=360"), Melee);
	TestTrue(TEXT("control: one of 5 metres does"), Plain.bHit);
	TestEqual(TEXT("control: and leaves it at 4.5 metres"), Plain.Metres, 4.5f, 0.02f);

	Player.Take({{TEXT("Ravager_keystone_b_kC"), 1, 0}});
	const FStruck Pulled = StrikeAt(4.5f, TEXT("Radius=3; Angle=360"), Melee);
	TestTrue(TEXT("**with it the strike of 3 metres reaches the creature at 4.5**"), Pulled.bHit);
	TestEqual(TEXT("**and pulls it to 2 metres**"), Pulled.Metres, 2.0f, 0.02f);
	TestTrue(TEXT("a pull staggers, as every pull does"), Pulled.bStaggered);

	const FStruck AlreadyNear = StrikeAt(1.5f, TEXT("Radius=3; Angle=360"), Melee);
	TestTrue(TEXT("a creature at 1.5 metres is hit"), AlreadyNear.bHit);
	TestEqual(TEXT("and stays there"), AlreadyNear.Metres, 1.5f, 0.02f);
	TestFalse(TEXT("and is not staggered, because nothing pulled it"), AlreadyNear.bStaggered);

	const FStruck Pinned = StrikeAt(4.5f, TEXT("Radius=3; Angle=360; ForcedMovement=Pin; ForcedMovementDuration=2"), Melee);
	TestEqual(TEXT("an attack that pins pulls first"), Pinned.Metres, 2.0f, 0.02f);
	TestTrue(TEXT("and pins the creature there"), Pinned.bPinned);

	const FStruck Knocked = StrikeAt(4.5f, TEXT("Radius=3; Angle=360; Knockback=1"), Melee);
	TestTrue(TEXT("**an attack that knocks back gets the reach**"), Knocked.bHit);
	TestEqual(TEXT("**and only knocks back**"), Knocked.Metres, 5.5f, 0.02f);

	const FStruck NoMelee = StrikeAt(4.5f, TEXT("Radius=5; Angle=360"), TEXT("Type.Strike"));
	TestTrue(TEXT("control: a strike that is no melee attack hits"), NoMelee.bHit);
	TestEqual(TEXT("control: and moves nobody"), NoMelee.Metres, 4.5f, 0.02f);

	// THE GAME'S OWN LIMIT ON EVERY DISPLACEMENT: a second one within 5 seconds moves a target half as far.
	FGameplayAbilitySpecHandle Handle;
	UCataclysmStrikeSkill* Swing = Player.GrantSwing(TEXT("Radius=3; Angle=360"), Melee, Handle);
	ACataclysmEnemyCharacter* Again = RavagerEditCreatureAt(World, 4.5f, 0.0f, 1000000.0f);
	if (!TestTrue(TEXT("set-up: a swing and a creature"), Swing && Again))
	{
		return false;
	}
	Swing->SwingOnce();
	Again->SetActorLocation(FVector(400.0f, 0.0f, 0.0f));
	Swing->SwingOnce();
	TestEqual(TEXT("a second pull within 5 seconds, from 4 metres, goes half the way"),
			  static_cast<float>(Again->GetActorLocation().Size2D()) / 100.0f, 3.0f, 0.02f);
	Player.System->ClearAbility(Handle);

	// AND WHAT THE WEAPONS' OWN SKILLS GET, by the table's rows.
	const auto Expect = [this, &Player](const TCHAR* Row, const TCHAR* Name, float ReachCm, float PullCm)
	{
		FGameplayAbilitySpecHandle Granted;
		if (const UCataclysmSkillTemplate* Skill = Player.GrantRow(*this, Row, Name, Granted))
		{
			TestEqual(*FString::Printf(TEXT("%s: the reach it gains"), Name), Skill->MeleeReachBonusCm(), ReachCm, 0.01f);
			TestEqual(*FString::Printf(TEXT("%s: how near it pulls"), Name), Skill->MeleePullToWithinCm(), PullCm, 0.01f);
			Player.System->ClearAbility(Granted);
		}
	};
	Expect(TEXT("War_Axe_Heavy"), TEXT("Cleaving Blow"), 200.0f, 200.0f);
	Expect(TEXT("Demonic_Spear_Heavy"), TEXT("Impale"), 200.0f, 200.0f);
	Expect(TEXT("War_Fist_Heavy"), TEXT("Haymaker"), 200.0f, 0.0f);
	Expect(TEXT("Void_Fist_Heavy"), TEXT("Beckon"), 200.0f, 0.0f);
	Expect(TEXT("Demonic_Warhammer_Special"), TEXT("Upthrust"), 200.0f, 0.0f);
	Expect(TEXT("War_Greataxe_Movement"), TEXT("Savage Leap"), 0.0f, 0.0f);
	Expect(TEXT("Demonic_Dagger_Ultimate"), TEXT("Everywhere at Once"), 0.0f, 0.0f);
	return true;
}

// ---------------------------------------------------------------------------
// Ground Down
// ---------------------------------------------------------------------------

CATACLYSM_RAVAGER_EDIT_TEST(FCataclysmRavagerGroundDownTest,
	"Cataclysm.RavagerTreeEdit.GroundDownSlowsAnEnemyMoreEachSecondItStaysAndLetsItRecover")
{
	using namespace CataclysmRavagerTreeEditTest;
	// GROUND DOWN (Ravager_capstone_100, option 1): "Each second an enemy stays within 4 metres of you, it moves and attacks
	// 3% slower, up to 30%. It recovers when it leaves." The player's step runs every quarter of a second, as the game
	// runs it. THE CONTROLS: the same three seconds without the option, and an enemy 5 metres away throughout.
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const FRavagerEditPlayer Player(World);
	ACataclysmEnemyCharacter* Near = RavagerEditCreatureAt(World, 3.0f, 0.0f, 100000.0f);
	ACataclysmEnemyCharacter* Far = RavagerEditCreatureAt(World, 0.0f, 5.0f, 100000.0f);
	if (!TestTrue(TEXT("set-up: a possessed player"), Player.IsUsable())
		|| !TestTrue(TEXT("set-up: two creatures"), Near && Far))
	{
		return false;
	}
	const auto StepFor = [World, &Player](float Seconds)
	{
		constexpr float Step = 0.25f;
		for (int32 Left = FMath::RoundToInt(Seconds / Step); Left > 0; --Left)
		{
			World->TimeSeconds += Step;
			UCataclysmDebuffs::GroundDownStep(Player.Character, Step);
		}
	};

	Player.Take({});
	StepFor(3.0f);
	TestEqual(TEXT("control: without the option the enemy is not slowed"), Near->SpeedMultiplier(), 1.0f, 0.0001f);

	// THE FIRST STEP FINDS IT NEAR, AND THE SECONDS COUNT FROM THERE.
	Player.Take({{TEXT("Ravager_capstone_100"), 1, 1}});
	StepFor(0.25f);
	StepFor(0.75f);
	TestEqual(TEXT("within the first second it is not slowed"), Near->SpeedMultiplier(), 1.0f, 0.0001f);
	StepFor(0.25f);
	TestEqual(TEXT("**after one second it is 3% slower**"), Near->SpeedMultiplier(), 0.97f, 0.0001f);
	StepFor(3.0f);
	TestEqual(TEXT("**after four, 12%**"), Near->SpeedMultiplier(), 0.88f, 0.0001f);
	StepFor(20.0f);
	TestEqual(TEXT("**and never more than 30%**"), Near->SpeedMultiplier(), 0.7f, 0.0001f);
	TestEqual(TEXT("control: the enemy 5 metres away is not slowed"), Far->SpeedMultiplier(), 1.0f, 0.0001f);

	Near->SetActorLocation(FVector(500.0f, 0.0f, 0.0f));
	StepFor(1.0f);
	TestEqual(TEXT("**a second after it leaves it has recovered**"), Near->SpeedMultiplier(), 1.0f, 0.0001f);
	Near->SetActorLocation(FVector(300.0f, 0.0f, 0.0f));
	StepFor(0.25f);
	StepFor(1.0f);
	TestEqual(TEXT("and when it comes back it starts again at 3%"), Near->SpeedMultiplier(), 0.97f, 0.0001f);
	return true;
}

// ---------------------------------------------------------------------------
// Wade In
// ---------------------------------------------------------------------------

CATACLYSM_RAVAGER_EDIT_TEST(FCataclysmRavagerWadeInTest,
	"Cataclysm.RavagerTreeEdit.WadeInDamagesEveryEnemyNearOnceASecondForEachEnemyNear")
{
	using namespace CataclysmRavagerTreeEditTest;
	// WADE IN (Ravager_capstone_25, option 1): "Every second, each enemy within 4 metres of you takes 5% of your weapon
	// damage for each enemy within 4 metres, up to 50%. This is damage over time, not a hit." A player of 1000 weapon
	// damage, whose step runs every quarter of a second as the game runs it, beside creatures with no defences. THE
	// CONTROLS: two seconds without the option, and an enemy 4.3 metres away throughout, whose edge is within 4.
	//
	// EVERY FIGURE HAS A TENTH ON TOP, because the Greataxe this player starts with is a Slashing weapon: "10% more damage
	// vs. HP". It is no rule of Wade In: whatever damage over time a character's own weapon prices takes it, a tick of a
	// burn and a sweep of a patch of ground included.
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const FRavagerEditPlayer Player(World);
	ACataclysmEnemyCharacter* Near = RavagerEditCreatureAt(World, 3.0f, 0.0f, 100000.0f);
	ACataclysmEnemyCharacter* Far = RavagerEditCreatureAt(World, 0.0f, 4.3f, 100000.0f);
	UCataclysmCombatEvents* Events = UCataclysmCombatEvents::In(World);
	if (!TestTrue(TEXT("set-up: a possessed player"), Player.IsUsable())
		|| !TestTrue(TEXT("set-up: two creatures"), Near && Far) || !TestNotNull(TEXT("set-up: the hit notices"), Events)
		|| !TestEqual(TEXT("set-up: the player holds a Slashing weapon"),
					  UCataclysmWeaponSlotsComponent::SubTypeOf(Player.Character), FString(TEXT("Slashing"))))
	{
		return false;
	}
	constexpr float Slashing = 1.0f + UCataclysmDamageCalculation::SubtypeBonus / 100.0f;
	int32 Ticks = 0;
	int32 Hits = 0;
	const FDelegateHandle Listening = Events->OnHit.AddLambda([&Ticks, &Hits](const FCataclysmHitNotice& Notice)
	{
		++(Notice.bDamageOverTime ? Ticks : Hits);
	});
	ON_SCOPE_EXIT { Events->OnHit.Remove(Listening); };

	const auto TakeAt1000 = [&Player](const TArray<FRavagerEditPick>& Picks)
	{
		Player.Take(Picks);
		Player.System->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetAttackDamageAttribute(), 1000.0f);
	};
	const auto HealthOf = [](const ACataclysmEnemyCharacter* Enemy)
	{
		return Enemy->GetAbilitySystemComponent()->GetNumericAttribute(Vital::GetHealthAttribute());
	};
	const auto LosesIn = [World, &Player, &HealthOf](const ACataclysmEnemyCharacter* Enemy, float Seconds)
	{
		constexpr float Step = 0.25f;
		const float Before = HealthOf(Enemy);
		for (int32 Left = FMath::RoundToInt(Seconds / Step); Left > 0; --Left)
		{
			World->TimeSeconds += Step;
			FCataclysmWadeIn::Step(Player.Character, Step);
		}
		return Before - HealthOf(Enemy);
	};

	TakeAt1000({});
	TestEqual(TEXT("control: without the option an enemy near takes nothing"), LosesIn(Near, 2.0f), 0.0f, 0.01f);

	const FRavagerEditPick WadeIn = {TEXT("Ravager_capstone_25"), 1, 1};
	TakeAt1000({WadeIn});
	TestEqual(TEXT("within the first second it takes nothing"), LosesIn(Near, 0.75f), 0.0f, 0.01f);
	TestEqual(TEXT("**at the end of the second, 5% of the weapon damage: one enemy is near**"), LosesIn(Near, 0.25f),
			  50.0f * Slashing, 0.05f);
	TestEqual(TEXT("**and as much again each second**"), LosesIn(Near, 3.0f), 150.0f * Slashing, 0.05f);
	TestEqual(TEXT("each time as damage over time"), Ticks, 4);

	// STIGMATA'S "+3% increased damage over time per point", from the Masochist's tree, at six points.
	TakeAt1000({WadeIn, {TEXT("Masochist_basic_fl_stem0"), 6, 0}});
	TestEqual(TEXT("**18% increased damage over time raises it by 18%**"), LosesIn(Near, 1.0f), 59.0f * Slashing, 0.05f);

	TakeAt1000({WadeIn});
	ACataclysmEnemyCharacter* Third = nullptr;
	for (int32 Index = 0; Index < 2; ++Index)
	{
		Third = RavagerEditCreatureAt(World, Index == 0 ? -3.0f : 0.0f, Index == 0 ? 0.0f : -3.0f, 100000.0f);
	}
	if (!TestNotNull(TEXT("set-up: a third creature near"), Third))
	{
		return false;
	}
	TestEqual(TEXT("**with three near, 15%**"), LosesIn(Near, 1.0f), 150.0f * Slashing, 0.05f);
	TestEqual(TEXT("**for each of the three**"), 100000.0f - HealthOf(Third), 150.0f * Slashing, 0.05f);

	for (int32 Index = 0; Index < 9; ++Index)
	{
		RavagerEditCreatureAt(World, 2.0f * FMath::Cos(0.6f * Index), 2.0f * FMath::Sin(0.6f * Index), 100000.0f);
	}
	TestEqual(TEXT("**with twelve near, 50% and no more**"), LosesIn(Near, 1.0f), 500.0f * Slashing, 0.05f);
	TestEqual(TEXT("and the screen says so"), FCataclysmWadeIn::DisplayLine(Player.System),
			  FString(TEXT("Wade In: 12 within 4 m, 50% a second")));

	TestEqual(TEXT("control: the enemy 4.3 metres away took nothing"), HealthOf(Far), 100000.0f, 0.01f);
	TestEqual(TEXT("**and none of it was a hit**"), Hits, 0);
	const UCataclysmAbilitySystemComponent* Its =
		Cast<UCataclysmAbilitySystemComponent>(Near->GetAbilitySystemComponent());
	TestTrue(TEXT("**nor the player's first blow on the enemy, which its first hit still is**"),
			 Its && !Its->WasStruckBy(Player.System));
	return true;
}

// ---------------------------------------------------------------------------
// In Among Them
// ---------------------------------------------------------------------------

CATACLYSM_RAVAGER_EDIT_TEST(FCataclysmRavagerInAmongThemTest,
	"Cataclysm.RavagerTreeEdit.InAmongThemMayRepeatAMeleeBasicOrHeavySkillMoreOftenForEachEnemyNear")
{
	using namespace CataclysmRavagerTreeEditTest;
	// IN AMONG THEM (Ravager_keystone_d_kB): "Each enemy within 4 metres of you gives your melee basic attack and melee
	// Heavy skills a 4% chance to repeat at once at no cost, up to 40%. A repeat gives no further chance. Heavy skills that
	// hold you in place never repeat." Each use is announced as a paid use is, with the roll held just under the chance and
	// then at it. THE CONTROLS: the same uses with the only enemy 4.5 metres away and without the node, a ranged Heavy
	// skill, a melee Special and a ranged basic attack.
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const FRavagerEditPlayer Player(World);
	UCataclysmCombatEvents* Events = UCataclysmCombatEvents::In(World);
	IConsoleVariable* Roll = IConsoleManager::Get().FindConsoleVariable(TEXT("Cataclysm.RepeatSkillRoll"));
	if (!TestTrue(TEXT("set-up: a possessed player"), Player.IsUsable()) || !TestNotNull(TEXT("set-up: the notices"), Events)
		|| !TestNotNull(TEXT("set-up: the roll can be held"), Roll)
		|| !Player.WearGreataxeOf(*this, {FName(TEXT("Demonic"))}))
	{
		return false;
	}
	ON_SCOPE_EXIT { Roll->Set(TEXT("-1"), ECVF_SetByConsole); };

	/** Whether a paid use of this skill asks for its repeat when the roll lands on `Rolled`. */
	const auto Repeats = [&Player, Roll](const FCataclysmWeaponSkill& Skill, float Rolled)
	{
		Roll->Set(*FString::Printf(TEXT("%.2f"), Rolled), ECVF_SetByConsole);
		const FVector Aim(200.0f, 0.0f, 0.0f);
		UCataclysmCombatEvents::NoteSkillUsed(Player.Character, Skill.Name, Skill.Tags, Skill.Slot, &Aim);
		return Player.System->PendingRepeatSkill() == FName(*Skill.Name);
	};
	const auto SkillOfRow = [this](const TCHAR* Row, const TCHAR* Name)
	{
		FCataclysmWeaponSkill Skill;
		const bool bFound =
			UCataclysmWeaponSkills::SkillOfRow(UCataclysmWeaponSkills::LoadGeneratedTable(), FName(Row), Skill);
		TestTrue(*FString::Printf(TEXT("set-up: the row %s is %s"), Row, Name), bFound && Skill.Name == Name);
		return Skill;
	};
	const auto HeldBasic = [this, &Player](const TCHAR* Weapon)
	{
		const FCataclysmWeaponSkill* Held = UCataclysmTriggeredSkill::HeldBasicAttack(Player.Character);
		TestNotNull(*FString::Printf(TEXT("set-up: the basic attack of a %s"), Weapon), Held);
		return Held ? *Held : FCataclysmWeaponSkill();
	};
	const FCataclysmWeaponSkill Basic = HeldBasic(TEXT("Greataxe"));
	const FCataclysmWeaponSkill Cleave = SkillOfRow(TEXT("Demonic_Greataxe_Heavy"), TEXT("Molten Cleave"));

	const auto ChanceIs = [this, &Repeats, &Basic, &Cleave](const TCHAR* Case, float Percent)
	{
		for (const FCataclysmWeaponSkill* Each : {&Basic, &Cleave})
		{
			if (Percent > 0.0f)
			{
				TestTrue(*FString::Printf(TEXT("%s, %s: a roll just under %g repeats it"), Case, *Each->Name, Percent),
						 Repeats(*Each, Percent - 0.1f));
			}
			TestFalse(*FString::Printf(TEXT("%s, %s: a roll of %g does not"), Case, *Each->Name, Percent),
					  Repeats(*Each, Percent));
		}
	};
	int32 Near = 0;
	const auto HaveNear = [World, &Near](int32 Wanted)
	{
		for (; Near < Wanted; ++Near)
		{
			RavagerEditCreatureAt(World, 3.0f * FMath::Cos(0.45f * Near), 3.0f * FMath::Sin(0.45f * Near), 100000.0f);
		}
	};

	const FRavagerEditPick InAmongThem = {TEXT("Ravager_keystone_d_kB"), 1, 0};
	RavagerEditCreatureAt(World, 0.0f, -4.5f, 100000.0f);
	Player.Take({InAmongThem});
	ChanceIs(TEXT("control, the only enemy 4.5 metres away"), 0.0f);
	HaveNear(1);
	ChanceIs(TEXT("**one enemy near**"), 4.0f);
	Player.Take({});
	ChanceIs(TEXT("control, one near without the node"), 0.0f);
	Player.Take({InAmongThem});
	HaveNear(3);
	ChanceIs(TEXT("**three near**"), 12.0f);
	HaveNear(10);
	ChanceIs(TEXT("**ten near**"), 40.0f);
	HaveNear(13);
	ChanceIs(TEXT("**thirteen near, 40% and no more**"), 40.0f);

	TestFalse(TEXT("control: a ranged Heavy skill never repeats"),
			  Repeats(SkillOfRow(TEXT("Demonic_Axe_Heavy"), TEXT("Carom")), 0.0f));
	TestFalse(TEXT("control: nor does a melee Special"),
			  Repeats(SkillOfRow(TEXT("Demonic_Greatsword_Special"), TEXT("Buried Fire")), 0.0f));

	// THE REPEAT ITSELF, which the game starts a tick after the use. AT FULL MANA: a swing lands at once where no
	// animation is loaded, and a basic attack that hits gives mana, so only a full pool shows a cost and no gain.
	Player.System->SetNumericAttributeBase(Vital::GetManaAttribute(),
										   Player.System->GetNumericAttribute(Vital::GetMaxManaAttribute()));
	for (const FCataclysmWeaponSkill* Each : {&Basic, &Cleave})
	{
		TestTrue(*FString::Printf(TEXT("set-up: %s asks for its repeat"), *Each->Name), Repeats(*Each, 0.0f));
		const float Mana = Player.System->GetNumericAttribute(Vital::GetManaAttribute());
		const uint32 Uses = Events->SkillUsesSent();
		TestTrue(*FString::Printf(TEXT("**%s is repeated**"), *Each->Name),
				 UCataclysmTriggeredSkill::MakePendingRepeat(Player.Character));
		TestEqual(*FString::Printf(TEXT("**%s: at no cost**"), *Each->Name),
				  Player.System->GetNumericAttribute(Vital::GetManaAttribute()), Mana, 0.001f);
		TestEqual(*FString::Printf(TEXT("**%s: and the repeat is no use of its own, so it gives no further chance**"),
								   *Each->Name), Events->SkillUsesSent(), Uses);
	}
	TestTrue(TEXT("set-up: Backswing is a melee Heavy skill, so its use asks too"),
			 Repeats(SkillOfRow(TEXT("Demonic_Greatsword_Heavy"), TEXT("Backswing")), 0.0f));
	TestFalse(TEXT("**but it holds you in place, so it is not repeated**"),
			  UCataclysmTriggeredSkill::MakePendingRepeat(Player.Character));

	UCataclysmWeaponSlotsComponent* Slots = Player.Character->FindComponentByClass<UCataclysmWeaponSlotsComponent>();
	if (!TestNotNull(TEXT("set-up: the weapon slots"), Slots))
	{
		return false;
	}
	Slots->EquipWeaponType(TEXT("Crossbow"));
	TestFalse(TEXT("control: a ranged basic attack never repeats"), Repeats(HeldBasic(TEXT("Crossbow")), 0.0f));
	return true;
}

// ---------------------------------------------------------------------------
// Nothing Moves You
// ---------------------------------------------------------------------------

CATACLYSM_RAVAGER_EDIT_TEST(FCataclysmRavagerNothingMovesYouTest,
	"Cataclysm.RavagerTreeEdit.NothingMovesYouStunsAnEnemyWhoseCrowdControlAnImmunityOfYoursStops")
{
	using namespace CataclysmRavagerTreeEditTest;
	using Effects = UCataclysmSkillEffects;
	// NOTHING MOVES YOU (Ravager_keystone_a_kB): "At 50 or more Fervour, nothing lowers your Movement Speed and no crowd
	// control can be applied to you. At any Fervour, when any immunity of yours stops an enemy's crowd control, that enemy
	// is stunned for 1 second, unless it is a Boss." An enemy 3 metres away applies each kind to a player. THE CONTROLS:
	// without the node, with it at 49 Fervour, and beside every immunity below a kind that immunity does not stop. A
	// silence and Madness stopped by the immunity itself are measured in the Necromancer's tree edit.
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const FRavagerEditPlayer Player(World);
	ACataclysmEnemyCharacter* Enemy = RavagerEditCreatureAt(World, 3.0f, 0.0f, 100000.0f);
	ACataclysmFloorHazardSource* FloorSource = ACataclysmFloorHazardSource::ForFloor(World);
	if (!TestTrue(TEXT("set-up: a possessed player"), Player.IsUsable()) || !TestNotNull(TEXT("set-up: an enemy"), Enemy)
		|| !TestNotNull(TEXT("set-up: the source of a floor's own crowd control"), FloorSource)
		|| !Player.WearBootsWith(*this, TEXT("Negative_Can_t_use_a_basic_attack"),
								 TEXT("Positive_While_below_30_HP_you_are_immune_to_crowd_contr")))
	{
		return false;
	}
	const auto StartAgain = [&Player, Enemy]
	{
		Player.Release();
		Effects::RemoveEffectsGranting(Player.Character, UCataclysmSilence::SilencedTag());
		Effects::RemoveEffectsGranting(Enemy, Effects::StunnedTag());
		Effects::RemoveEffectsGranting(Enemy, Effects::StunImmuneTag());
		Effects::RemoveEffectsGranting(Enemy, Effects::StaggeredTag());
		Enemy->SetActorLocation(FVector(300.0f, 0.0f, 0.0f));
		UCataclysmTaunt::EndTauntsBy(Enemy);
	};
	// EVERY KIND, AND THE KINDS `Stopped` NAMES ARE REFUSED AND ANSWERED BY A STUN OF `Answer` SECONDS ON THE ENEMY.
	TArray<FRavagerEditHold> Kinds = RavagerEditHolds();
	TArray<FString> AllKinds;
	for (const FRavagerEditHold& Each : Kinds)
	{
		AllKinds.Add(Each.Kind);
	}
	const auto Expect = [this, &Player, Enemy, &Kinds, &StartAgain](const TCHAR* Case, const TArray<FString>& Stopped,
																	float Answer)
	{
		for (const FRavagerEditHold& Each : Kinds)
		{
			StartAgain();
			const bool bStopped = Stopped.Contains(Each.Kind);
			TestEqual(*FString::Printf(TEXT("%s: whether %s takes hold"), Case, Each.Kind),
					  Each.TakesHold(Enemy, Player.Character), !bStopped);
			TestEqual(*FString::Printf(TEXT("%s: the seconds the enemy is stunned for %s"), Case, Each.Kind),
					  RavagerEditStunLeftOn(Enemy), bStopped ? Answer : 0.0f, 0.01f);
		}
		StartAgain();
	};
	const auto WalksAt = [&Player]
	{
		Player.Character->RefreshMovementSpeed();
		return Player.Character->GetCharacterMovement()->MaxWalkSpeed;
	};
	const FRavagerEditPick Node = {TEXT("Ravager_keystone_a_kB"), 1, 0};

	// AT 50 FERVOUR.
	Player.Take({});
	Player.SetFervour(50.0f);
	Expect(TEXT("control, without the node at 50 Fervour"), {}, 0.0f);
	Player.Take({Node});
	Player.SetFervour(49.0f);
	Expect(TEXT("control, with it at 49 Fervour"), {}, 0.0f);
	const float Unslowed = WalksAt();
	Player.System->HoldAuraShare(ECataclysmAuraShareKind::MovementReduced, Enemy, 20.0f, 60.0f);
	TestEqual(TEXT("control: at 49 Fervour a reduction of 20% lowers the walking speed"), WalksAt(), Unslowed * 0.8f, 0.5f);
	Player.SetFervour(50.0f);
	TestEqual(TEXT("**at 50 it lowers nothing**"), WalksAt(), Unslowed, 0.5f);
	Player.System->ReleaseAuraSharesFrom(Enemy);
	Expect(TEXT("**at 50 Fervour**"), AllKinds, 1.0f);

	// INSIDE THE 5 SECONDS A STUN, A KNOCKDOWN AND A FEAR SHARE, the player's own and the enemy's.
	for (const FRavagerEditHold& Each : Kinds)
	{
		const FString Kind = Each.Kind;
		if (Kind != TEXT("a stun") && Kind != TEXT("a knockdown") && Kind != TEXT("a fear"))
		{
			continue;
		}
		StartAgain();
		Player.SetFervour(49.0f);
		TestTrue(TEXT("set-up: a stun lands at 49 Fervour and opens the player's 5 seconds"),
				 Effects::ApplyStun(Enemy, Player.Character, 1.0f, 0.0f, /*bStunIsDesigned=*/true));
		Player.SetFervour(50.0f);
		TestFalse(*FString::Printf(TEXT("%s inside them does not take hold at 50"), Each.Kind),
				  Each.TakesHold(Enemy, Player.Character));
		TestEqual(*FString::Printf(TEXT("**and the enemy is still stunned for %s**"), Each.Kind),
				  RavagerEditStunLeftOn(Enemy), 1.0f, 0.01f);
		Effects::RemoveEffectsGranting(Enemy, Effects::StunnedTag());
		Each.TakesHold(Enemy, Player.Character);
		TestEqual(*FString::Printf(TEXT("but not a second time inside its own 5 seconds, for %s"), Each.Kind),
				  RavagerEditStunLeftOn(Enemy), 0.0f, 0.01f);
	}

	// A BOSS IS REFUSED AND NOT STUNNED.
	Enemy->RarityStep = ACataclysmEnemyCharacter::FirstBossRarityStep;
	Expect(TEXT("**a Boss, at 50 Fervour**"), AllKinds, 0.0f);
	Enemy->RarityStep = 0;

	// A FLOOR'S OWN STUN COMES FROM NO ENEMY, so it is stopped and nothing is stunned for it.
	TestFalse(TEXT("a dungeon rule's stun does not take hold at 50 Fervour"),
			  Effects::ApplyStun(FloorSource, Player.Character, 2.0f, 0.0f, /*bStunIsDesigned=*/true));
	TestEqual(TEXT("**and its source, which is no enemy, is not stunned**"), RavagerEditStunLeftOn(FloorSource), 0.0f, 0.01f);

	// AT NO FERVOUR, SET STANCE (Ravager_basic_spine_006, 4 points) STOPS A KNOCKBACK AND A PUSH.
	Player.Take({Node, {TEXT("Ravager_basic_spine_006"), 4, 0}});
	Expect(TEXT("**no Fervour, with Set Stance**"), {TEXT("a knockback"), TEXT("a push aside")}, 1.0f);
	TestFalse(TEXT("a knockback the player gives itself is stopped too"),
			  Effects::ApplyKnockbackFrom(Player.Character, Player.Character, FVector(100.0f, 0.0f, 0.0f), 200.0f));
	TestEqual(TEXT("**and does not stun the player, who is no enemy**"), RavagerEditStunLeftOn(Player.Character), 0.0f, 0.01f);

	// AND THE BOOTS' "WHILE BELOW 30% HP YOU ARE IMMUNE TO CROWD CONTROL", which stops every kind. Until 2026-12-23 it was a
	// crowd control resistance of 100, which a stagger and a slow are not shortened by.
	Kinds.Add({TEXT("a silence"), [](AActor* By, AActor* To) { return UCataclysmSilence::ApplySilence(By, To, 2.0f); }});
	Player.Take({Node});
	Expect(TEXT("control, no Fervour, the boots at full health"), {}, 0.0f);
	Player.SetHealthShare(0.2f);
	TArray<FString> ByTheBoots = AllKinds;
	ByTheBoots.Add(TEXT("a silence"));
	Expect(TEXT("**no Fervour, the boots at 20% health**"), ByTheBoots, 1.0f);
	for (const TCHAR* Each : {TEXT("Madness"), TEXT("Stagger"), TEXT("Slow")})
	{
		TestTrue(*FString::Printf(TEXT("the boots are an immunity to %s"), Each),
				 UCataclysmSkillTemplate::IsImmuneTo(Player.Character, Each));
	}

	// AND A CROWD CONTROL RESISTANCE OF 100, from no row, IS NONE TO A STAGGER NOR TO A SLOW.
	Player.SetHealthShare(1.0f);
	Player.System->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetCrowdControlResistanceAttribute(), 100.0f);
	TestTrue(TEXT("a resistance of 100 is an immunity to Madness"),
			 UCataclysmSkillTemplate::IsImmuneTo(Player.Character, TEXT("Madness")));
	TestFalse(TEXT("and none to a stagger"), UCataclysmSkillTemplate::IsImmuneTo(Player.Character, TEXT("Stagger")));
	TestFalse(TEXT("nor to a slow"), UCataclysmSkillTemplate::IsImmuneTo(Player.Character, TEXT("Slow")));
	return true;
}

// ---------------------------------------------------------------------------
// What stops or slows the decay of every class's Fervour
// ---------------------------------------------------------------------------

CATACLYSM_RAVAGER_EDIT_TEST(FCataclysmRavagerNoGroundGivenTest,
	"Cataclysm.RavagerTreeEdit.NoGroundGivenAndNowhereToRunStopTheDecayOfEveryClass")
{
	using namespace CataclysmRavagerTreeEditTest;
	// NO GROUND GIVEN (Ravager_keystone_d_kC): "Your Fervour does not decay." NOWHERE TO RUN (Ravager_capstone_200, option
	// 1): "Your Fervour does not decay while any enemy is held this way", within 8 metres. A player with a Demonic, Death
	// and War weapon holds three starting nodes whose Fervour decays: the Ravager's out of contact, the Shadow's after a
	// kill and the Berserker's out of combat. This one has met, killed and fought nobody for ten seconds. THE CONTROLS:
	// without either node all three take their rate, and with the enemy at 9 metres they do again.
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const FRavagerEditPlayer Player(World);
	if (!TestTrue(TEXT("set-up: a possessed player"), Player.IsUsable())
		|| !Player.WearGreataxeOf(*this, RavagerEditThreeTypes))
	{
		return false;
	}
	World->TimeSeconds += 10.0f;

	const auto Expect = [this, &Player](const TCHAR* Case, float Contact, float Kill, float Combat)
	{
		const FRavagerEditDecays Found = RavagerEditDecaysOf(Player);
		TestEqual(*FString::Printf(TEXT("%s: the Ravager's decay, out of contact"), Case), Found.OutOfContact, Contact,
				  0.001f);
		TestEqual(*FString::Printf(TEXT("%s: the Shadow's, after a kill"), Case), Found.AfterAKill, Kill, 0.001f);
		TestEqual(*FString::Printf(TEXT("%s: the Berserker's, out of combat"), Case), Found.OutOfCombat, Combat, 0.001f);
	};

	Player.Take(RavagerEditStartingNodesAnd({}));
	Expect(TEXT("control, the starting nodes alone"), 5.0f, 10.0f, 10.0f);

	Player.Take(RavagerEditStartingNodesAnd({{TEXT("Ravager_keystone_d_kC"), 1, 0}}));
	Expect(TEXT("**No Ground Given**"), 0.0f, 0.0f, 0.0f);

	Player.Take(RavagerEditStartingNodesAnd({{TEXT("Ravager_capstone_200"), 1, 1}}));
	Expect(TEXT("control, Nowhere to Run with nobody there"), 5.0f, 10.0f, 10.0f);
	ACataclysmEnemyCharacter* Enemy = RavagerEditCreatureAt(World, 6.0f, 0.0f, 100000.0f);
	if (!TestNotNull(TEXT("set-up: an enemy"), Enemy))
	{
		return false;
	}
	Expect(TEXT("**Nowhere to Run with an enemy at 6 metres**"), 0.0f, 0.0f, 0.0f);

	// AT 9 METRES IT IS HELD NO MORE. The Shadow's and the Berserker's decays go on at once, from the last kill and the last
	// blow; the Ravager's own counts its 3 seconds from the contact it has just lost.
	Enemy->SetActorLocation(FVector(900.0f, 0.0f, 0.0f));
	Expect(TEXT("with it at 9 metres"), 0.0f, 10.0f, 10.0f);
	World->TimeSeconds += 3.5f;
	Expect(TEXT("and 3.5 seconds later"), 5.0f, 10.0f, 10.0f);
	return true;
}

CATACLYSM_RAVAGER_EDIT_TEST(FCataclysmRavagerStokedTest,
	"Cataclysm.RavagerTreeEdit.StokedDelaysTheDecayOfEveryClass")
{
	using namespace CataclysmRavagerTreeEditTest;
	// STOKED (Ravager_basic_spine_009): "Your Fervour starts to decay 1 second later per point." At 3 points the Shadow's
	// decay starts 7 seconds after a kill and not 4, the Berserker's 6 seconds after the last blow and not 3, and the
	// Ravager's own 6 seconds after contact is lost and not 3. THE CONTROL: the same moments without Stoked.
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const FRavagerEditPlayer Player(World);
	if (!TestTrue(TEXT("set-up: a possessed player"), Player.IsUsable())
		|| !Player.WearGreataxeOf(*this, RavagerEditThreeTypes))
	{
		return false;
	}

	for (const int32 Points : {0, 3})
	{
		TArray<FRavagerEditPick> Others;
		if (Points > 0)
		{
			Others.Add({TEXT("Ravager_basic_spine_009"), Points, 0});
		}
		Player.Take(RavagerEditStartingNodesAnd(Others));
		// A KILL, A BLOW AND AN ENEMY IN REACH, ALL NOW. The slain creature is not named, so the grace is the plain 4.
		World->TimeSeconds += 60.0f;
		UCataclysmFervour::NoteOwnKill(Player.System, nullptr);
		Player.System->NoteHitDealt();
		Player.System->NoteEnemyInReach();

		const FString Case = FString::Printf(TEXT("%d points of Stoked"), Points);
		const float Later = static_cast<float>(Points);
		World->TimeSeconds += 2.9f + Later;
		FRavagerEditDecays Found = RavagerEditDecaysOf(Player);
		TestEqual(*(Case + TEXT(": 2.9 seconds and a second a point, the Ravager's has not begun")), Found.OutOfContact, 0.0f,
				  0.001f);
		TestEqual(*(Case + TEXT(": nor the Berserker's")), Found.OutOfCombat, 0.0f, 0.001f);
		World->TimeSeconds += 0.3f;
		Found = RavagerEditDecaysOf(Player);
		TestEqual(*(Case + TEXT(": 3.2 seconds and a second a point, the Ravager's takes 5")), Found.OutOfContact, 5.0f,
				  0.001f);
		TestEqual(*(Case + TEXT(": and the Berserker's 10")), Found.OutOfCombat, 10.0f, 0.001f);
		World->TimeSeconds += 0.7f;
		Found = RavagerEditDecaysOf(Player);
		TestEqual(*(Case + TEXT(": 3.9 seconds and a second a point, the Shadow's has not begun")), Found.AfterAKill, 0.0f,
				  0.001f);
		World->TimeSeconds += 0.3f;
		Found = RavagerEditDecaysOf(Player);
		TestEqual(*(Case + TEXT(": 4.2 seconds and a second a point, the Shadow's takes 10")), Found.AfterAKill, 10.0f,
				  0.001f);
	}
	return true;
}

CATACLYSM_RAVAGER_EDIT_TEST(FCataclysmRavagerSiegeOfOneTest,
	"Cataclysm.RavagerTreeEdit.SiegeOfOneSlowsTheRavagersDecayToo")
{
	using namespace CataclysmRavagerTreeEditTest;
	// SIEGE OF ONE (Shadow_basic_b_c1): "While you have hit a Boss in the last 2 seconds, Fervour decays 8% slower per
	// point." Five points make the Shadow's 10 a second 6 and the Ravager's 5 a second 3. The Berserker's cannot run then: a
	// hit begins combat. THE CONTROL: 2.5 seconds after the hit both take their whole rate.
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const FRavagerEditPlayer Player(World);
	if (!TestTrue(TEXT("set-up: a possessed player"), Player.IsUsable())
		|| !Player.WearGreataxeOf(*this, RavagerEditThreeTypes))
	{
		return false;
	}
	World->TimeSeconds += 10.0f;
	Player.Take(RavagerEditStartingNodesAnd({{TEXT("Shadow_basic_b_c1"), 5, 0}}));

	Player.System->NoteStruckABoss();
	FRavagerEditDecays Found = RavagerEditDecaysOf(Player);
	TestEqual(TEXT("the Shadow's takes 6 a second, 40% slower"), Found.AfterAKill, 6.0f, 0.001f);
	TestEqual(TEXT("**and the Ravager's 3**"), Found.OutOfContact, 3.0f, 0.001f);
	World->TimeSeconds += 2.5f;
	Found = RavagerEditDecaysOf(Player);
	TestEqual(TEXT("control: 2.5 seconds after the hit the Shadow's takes 10"), Found.AfterAKill, 10.0f, 0.001f);
	TestEqual(TEXT("control: and the Ravager's 5"), Found.OutOfContact, 5.0f, 0.001f);
	return true;
}

#endif // WITH_AUTOMATION_TESTS
