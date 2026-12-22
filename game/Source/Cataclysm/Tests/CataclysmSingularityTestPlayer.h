// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmAllResistanceAttributeSet.h"
#include "AbilitySystem/CataclysmBasicAttack.h"
#include "AbilitySystem/CataclysmClassResourceAttributeSet.h"
#include "AbilitySystem/CataclysmCombatAttributeSet.h"
#include "AbilitySystem/CataclysmDamageCalculation.h"
#include "AbilitySystem/CataclysmFervour.h"
#include "AbilitySystem/CataclysmGroundZone.h"
#include "AbilitySystem/CataclysmProjectile.h"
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
#include "Tests/CataclysmTestSwings.h"
#include "Tests/CataclysmTestWorld.h"
#include "AbilitySystemComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "GameplayEffect.h"
#include "GameplayEffectComponents/TargetTagsGameplayEffectComponent.h"
#include "GameplayTagContainer.h"
#include "Misc/ScopeExit.h"

/** What the tests of the Singularity's passive tree share: a player who takes its nodes, and creatures to use them on. */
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
		 * condition are all that can change what is read from them. The next `Take` puts every line back. EVERY OTHER LINE GOES,
		 * a keystone's among them, but for `KeptWhole`.
		 */
		void KeepOnlyConditionalRowsOf(const TArray<FName>& Stats, float Base = 0.0f, const TArray<FName>& KeptWhole = {}) const
		{
			TMap<FName, FCataclysmStatInputs> Lines;
			for (const FName& Stat : KeptWhole)
			{
				if (const FCataclysmStatInputs* Held = System->GetStatInputs(Stat))
				{
					Lines.Add(Stat, *Held);
				}
			}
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

		/**
		 * The same hit, announced with its tags as a skill's own hit is. `Hit` names no skill, so what answers it is told no
		 * tags: a row scoped to the basic attack or to another slot then never acts.
		 */
		FCataclysmDamageResult HitNamingItsTags(AActor* Enemy, const TCHAR* Tags) const
		{
			const FGameplayTagContainer Named = UCataclysmSkillShapes::TagsFromCell(Tags);
			FCataclysmHitDelivery Delivery;
			Delivery.SkillTagsWithNoSkill = &Named;
			FCataclysmDamageResult Found;
			UCataclysmSkillEffects::ApplyHit(Character, Enemy, 100.0f, Named, Delivery, &Found);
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
	 * defence nor an attack of its own. ITS HEALTH is far more than a test takes, and small enough to be read to a hundredth: ten
	 * million could only be lost in whole numbers, too coarse for a line that deals 4% of a weapon's 29.
	 */
	inline ACataclysmEnemyCharacter* SingularityCreatureAt(UWorld* World, float X, float Y, int32 RarityStep = 0,
													float Health = 100000.0f)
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

	inline float SingularityHealthOf(const ACataclysmEnemyCharacter* Who)
	{
		return Who->GetAbilitySystemComponent()->GetNumericAttribute(NodeVital::GetHealthAttribute());
	}

	inline void SingularityPlaceAt(AActor* Who, float X) { Who->SetActorLocation(FVector(X * 100.0f, 0.0f, 0.0f)); }

	inline void SingularityUnstagger(AActor* Who)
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
	inline FSingularityDecays SingularityDecaysOf(const FSingularityPlayer& Player)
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
	inline TArray<FSingularityPick> SingularityFourFervoursAnd(const TArray<FSingularityPick>& Others)
	{
		TArray<FSingularityPick> Picks = {{TEXT("Ravager_basic_spine_000"), 1, 0},
										  {TEXT("Shadow_basic_spine_000"), 1, 0},
										  {TEXT("Berserker_trunk_000"), 1, 0},
										  {TEXT("Singularity_basic_spine_000"), 1, 0}};
		Picks.Append(Others);
		return Picks;
	}

	/** Put the movement slot on a cooldown of `Seconds`, as `UCataclysmGameplayAbility::ApplyCooldown` builds one. */
	inline void SingularityStartMovementCooldown(UCataclysmAbilitySystemComponent* System, float Seconds)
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
	inline float SingularityMovementCooldownOf(const UCataclysmAbilitySystemComponent* System)
	{
		float Most = 0.0f;
		for (const float Left : System->GetActiveEffectsTimeRemaining(FGameplayEffectQuery::MakeQuery_MatchAnyOwningTags(
				 FGameplayTagContainer(UCataclysmSkillSlots::CooldownTag(ECataclysmAbilitySlot::Movement)))))
		{
			Most = FMath::Max(Most, Left);
		}
		return Most;
	}

	/** A blow that falls where it is aimed, and a shot that flies there and bursts: the two ways an aimed area skill strikes. */
	inline const TCHAR* const SingularityFalls = TEXT("Range=20; Radius=4; Pierce=0; Speed=0");
	inline const TCHAR* const SingularityFlies = TEXT("Range=20; Radius=4; Pierce=0; Speed=1200; LandsAtAim=1");

	inline FVector SingularityAreaPlace(float X, float Y = 0.0f) { return FVector(X * 100.0f, Y * 100.0f, 0.0f); }

	inline float SingularityAreaMetres(const AActor* Who, float X, float Y = 0.0f)
	{
		return static_cast<float>(FVector::Dist2D(Who->GetActorLocation(), SingularityAreaPlace(X, Y))) / 100.0f;
	}

	template <typename T>
	T* SingularityAreaSkill(const FSingularityPlayer& Player, ECataclysmAbilitySlot Slot, const TCHAR* Cell, const TCHAR* Tags)
	{
		const FGameplayAbilitySpecHandle Handle =
			Player.System->GiveAbilityInSlot(T::StaticClass(), Slot, /*Level=*/100, Player.Character);
		FGameplayAbilitySpec* Spec = Handle.IsValid() ? Player.System->FindAbilitySpecFromHandle(Handle) : nullptr;
		T* Skill = Spec ? Cast<T>(Spec->GetPrimaryInstance()) : nullptr;
		if (Skill)
		{
			Skill->SkillName = TEXT("Test Area");
			Skill->Params = UCataclysmSkillShapes::ParseParams(Cell);
			Skill->SkillTags = UCataclysmSkillShapes::TagsFromCell(Tags);
			Skill->DamagePercentOverride = 100.0f;
		}
		return Skill;
	}

	/** The Singularity's own area of effect, 110% in `ClassStats.csv`: what holding any node of its tree gives. */
	constexpr float SingularityClassArea = 1.1f;

	/** An aimed skill that reaches the metres its cell states FOR A HOLDER OF A NODE. With no node taken it reaches 1.1 times less. */
	inline UCataclysmProjectileSkill* SingularityAimed(const FSingularityPlayer& Player, const TCHAR* Cell,
													   const TCHAR* Tags = TEXT("Type.Spell, Type.AOE.PointBlank"))
	{
		UCataclysmProjectileSkill* Skill =
			SingularityAreaSkill<UCataclysmProjectileSkill>(Player, ECataclysmAbilitySlot::Special, Cell, Tags);
		if (Skill)
		{
			Skill->Params.RadiusCm /= SingularityClassArea;
		}
		return Skill;
	}

	/** Use `Skill` at (X, Y) metres, paying its cost or not, let its swing connect, and fly its shots to their ends. */
	inline bool SingularityUseAt(const FSingularityPlayer& Player, UCataclysmSkillTemplate* Skill, float X, float Y = 0.0f,
								 bool bPays = true)
	{
		Skill->bFreeRepeat = true;
		Skill->bFreeRepeatPaysCost = bPays;
		Skill->FreeRepeatAim = SingularityAreaPlace(X, Y);
		Skill->FreeRepeatDamageShare = 1.0f;
		if (!Player.System->TryActivateAbility(Skill->GetCurrentAbilitySpecHandle(), /*bAllowRemoteActivation=*/false))
		{
			return false;
		}
		// THE BLOW WAITS FOR THE PLAYER'S SWING, on a timer. While it waits the skill is in use and cannot be used again.
		if (!CataclysmTestSwings::FinishTheSwingsOf(Player.Character->GetWorld(), Player.Character))
		{
			return false;
		}
		TArray<ACataclysmProjectile*> InTheAir;
		for (TActorIterator<ACataclysmProjectile> It(Player.Character->GetWorld()); It; ++It)
		{
			InTheAir.Add(*It);
		}
		for (ACataclysmProjectile* Shot : InTheAir)
		{
			for (int32 Frame = 0; Frame < 240 && IsValid(Shot) && !Shot->bFinished; ++Frame)
			{
				Shot->Step(1.0f / 60.0f);
			}
		}
		return true;
	}

	/** The grounds that draw enemies in. */
	inline TArray<ACataclysmGroundZone*> SingularityDrawingGrounds(UWorld* World)
	{
		TArray<ACataclysmGroundZone*> Found;
		for (TActorIterator<ACataclysmGroundZone> It(World); It; ++It)
		{
			if (IsValid(*It) && !It->IsActorBeingDestroyed() && It->PullsEnemiesCmPerSecond() > 0.0f)
			{
				Found.Add(*It);
			}
		}
		return Found;
	}
}

/** One test of these files: its class, its name, and its body after it. */
#define CATACLYSM_SINGULARITY_NODE_TEST(TestClass, TestName) \
	IMPLEMENT_SIMPLE_AUTOMATION_TEST(TestClass, TestName, \
		EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter) \
	bool TestClass::RunTest(const FString& Parameters)

#endif // WITH_AUTOMATION_TESTS
