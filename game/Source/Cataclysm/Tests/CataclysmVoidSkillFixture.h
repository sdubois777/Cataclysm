// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmClassResourceAttributeSet.h"
#include "AbilitySystem/CataclysmCombatAttributeSet.h"
#include "AbilitySystem/CataclysmGroundZone.h"
#include "AbilitySystem/CataclysmProjectile.h"
#include "AbilitySystem/CataclysmResistanceAttributeSet.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmSkillShape.h"
#include "AbilitySystem/CataclysmSkillSlots.h"
#include "AbilitySystem/CataclysmSkillTemplate.h"
#include "AbilitySystem/CataclysmTeams.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "AbilitySystem/CataclysmWeaponSkills.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "Components/BoxComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/SphereComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "AbilitySystem/CataclysmStatPipeline.h"
#include "GameplayTagContainer.h"
#include "Items/CataclysmDropRoll.h"
#include "Items/CataclysmItem.h"
#include "Items/CataclysmEquipmentComponent.h"
#include "Player/CataclysmPlayerController.h"
#include "Player/CataclysmPlayerState.h"

/**
 * THE FIGHTER, THE CREATURE AND THE WALL of the Void weapon skills' tests: `CataclysmVoidLastSkillsTests.cpp`, where they
 * were written, and `CataclysmVoidSkillEnchantmentTests.cpp`. In a header since 2026-12-23, so both use the same ones.
 */
namespace CataclysmVoidLastSkillsTest
{
	constexpr float LastVoidMetre = 100.0f;

	/** How near a place a body has to end to count as brought to it: two bodies brought there stand side by side. */
	constexpr float LastVoidHeapedCm = 200.0f;

	/**
	 * Somebody who can use a skill and whom an overlap finds: the rig of `CataclysmVoidSkillCodeTests.cpp`'s
	 * `FVoidFighter`, under its own name so the files can share a unity build, with a full Fervour pool for an
	 * Ultimate. On no team, which is hostile to all.
	 */
	struct FLastVoidFighter
	{
		FLastVoidFighter(UWorld* World, const FVector& Where)
		{
			Actor = World->SpawnActor<AActor>(Where, FRotator::ZeroRotator);
			check(Actor);
			USphereComponent* Sphere = NewObject<USphereComponent>(Actor);
			Sphere->InitSphereRadius(34.0f);
			Sphere->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
			Sphere->SetCollisionObjectType(ECC_Pawn);
			Sphere->SetCollisionResponseToAllChannels(ECR_Overlap);
			Actor->SetRootComponent(Sphere);
			Sphere->RegisterComponent();
			Actor->SetActorLocation(Where);

			System = NewObject<UCataclysmAbilitySystemComponent>(Actor);
			System->RegisterComponent();
			System->AddAttributeSetSubobject(NewObject<UCataclysmVitalAttributeSet>(Actor));
			System->AddAttributeSetSubobject(NewObject<UCataclysmCombatAttributeSet>(Actor));
			System->AddAttributeSetSubobject(NewObject<UCataclysmClassResourceAttributeSet>(Actor));
			System->AddAttributeSetSubobject(NewObject<UCataclysmResistanceAttributeSet>(Actor));
			System->InitAbilityActorInfo(Actor, Actor);

			// EACH MAXIMUM FIRST, which its pool is held to.
			Set(UCataclysmVitalAttributeSet::GetMaxHealthAttribute(), 100000.0f);
			Set(UCataclysmVitalAttributeSet::GetHealthAttribute(), 100000.0f);
			Set(UCataclysmVitalAttributeSet::GetMaxManaAttribute(), 1000.0f);
			Set(UCataclysmVitalAttributeSet::GetManaAttribute(), 1000.0f);
			Set(UCataclysmClassResourceAttributeSet::GetMaxClassResourceAttribute(), 150.0f);
			Set(UCataclysmClassResourceAttributeSet::GetClassResourceAttribute(), 150.0f);
			Set(UCataclysmCombatAttributeSet::GetAttackDamageAttribute(), 100.0f);
		}

		~FLastVoidFighter()
		{
			if (IsValid(Actor))
			{
				Actor->Destroy();
			}
		}

		void Set(const FGameplayAttribute& Attribute, float Value) const
		{
			System->SetNumericAttributeBase(Attribute, Value);
		}

		float Health() const { return System->GetNumericAttribute(UCataclysmVitalAttributeSet::GetHealthAttribute()); }

		/**
		 * Give it the component gear is worn on, wearing nothing, which writes its stat line as it writes a player's. A
		 * buff's line on any stat but damage (`damage_taken`) reaches a character through that component alone. EACH
		 * LINE LAID OR LIFTED WRITES THE WHOLE STAT LINE AGAIN, weapon damage and maximum health included, so a test
		 * sets the figures it needs before each blow.
		 */
		void AddEquipment() const
		{
			UCataclysmEquipmentComponent* Equipment = NewObject<UCataclysmEquipmentComponent>(Actor);
			Equipment->RegisterComponent();
			Equipment->RefreshAttributes(System);
		}

		/** Give it a body a creature cannot walk through, as a player's is. */
		void BlockBodies() const
		{
			if (USphereComponent* Sphere = Cast<USphereComponent>(Actor->GetRootComponent()))
			{
				Sphere->SetCollisionResponseToChannel(ECC_Pawn, ECR_Block);
			}
		}

		/** Give it a body a wall stops, as a player's is: with the overlap-only one there is room for it inside a wall. */
		void StopAtWalls() const
		{
			if (USphereComponent* Sphere = Cast<USphereComponent>(Actor->GetRootComponent()))
			{
				Sphere->SetCollisionResponseToChannel(ECC_WorldStatic, ECR_Block);
			}
		}

		/** Grant `T` reading `Cell` into `Slot` and return its live instance. */
		template <typename T>
		T* Grant(ECataclysmAbilitySlot Slot, const FString& Cell, const FString& Name) const
		{
			const FGameplayAbilitySpecHandle Handle =
				System->GiveAbilityInSlot(T::StaticClass(), Slot, /*Level=*/1, Actor);
			FGameplayAbilitySpec* Spec = Handle.IsValid() ? System->FindAbilitySpecFromHandle(Handle) : nullptr;
			T* Instance = Spec ? Cast<T>(Spec->GetPrimaryInstance()) : nullptr;
			if (Instance)
			{
				Instance->SkillName = Name;
				Instance->Params = UCataclysmSkillShapes::ParseParams(Cell);
			}
			return Instance;
		}

		/** The row `RowName` of the game's own table, granted in the slot it is written for, or null. */
		template <typename T>
		T* GrantRow(const TCHAR* RowName) const
		{
			FCataclysmWeaponSkill Row;
			if (!UCataclysmWeaponSkills::SkillOfRow(UCataclysmWeaponSkills::LoadGeneratedTable(), FName(RowName), Row))
			{
				return nullptr;
			}
			T* Skill = Grant<T>(UCataclysmWeaponSkills::DesignedSlotOf(Row), FString(), Row.Name);
			if (Skill)
			{
				UCataclysmWeaponSkills::StampOnto(*Skill, Row);
			}
			return Skill;
		}

		/** Press `Ability`: it pays, it waits out its cooldown, and with no cursor it aims where its user faces, +X. */
		bool Use(UGameplayAbility* Ability) const
		{
			return Ability
				&& System->TryActivateAbility(Ability->GetCurrentAbilitySpecHandle(), /*bAllowRemoteActivation=*/false);
		}

		/** Use `Skill` aimed at `Aim`, as a free start aims, since a test has no cursor. It pays nothing, waits not. */
		bool UseAimedAt(UCataclysmSkillTemplate* Skill, const FVector& Aim) const
		{
			if (!Skill)
			{
				return false;
			}
			Skill->bFreeRepeat = true;
			Skill->FreeRepeatAim = Aim;
			Skill->FreeRepeatDamageShare = 1.0f;
			return Use(Skill);
		}

		/** Whether the skill in `Slot` is waiting out its cooldown. */
		bool WaitsFor(ECataclysmAbilitySlot Slot) const
		{
			return System->HasMatchingGameplayTag(UCataclysmSkillSlots::CooldownTag(Slot));
		}

		AActor* Actor = nullptr;
		UCataclysmAbilitySystemComponent* System = nullptr;
	};

	/** A creature on the monsters' side that stands still, with health to spare and no defences. */
	struct FLastVoidCreature
	{
		FLastVoidCreature(UWorld* World, const FVector& Where, int32 RarityStep = 0, bool bKeepsItsBrain = false)
		{
			Actor = World->SpawnActor<ACataclysmEnemyCharacter>(Where, FRotator::ZeroRotator);
			check(Actor);
			Actor->SetGenericTeamId(UCataclysmTeams::IdFor(ECataclysmTeam::Monsters));
			if (RarityStep > 0)
			{
				Actor->SetRarityStep(RarityStep);
			}
			Actor->SetHealth(100000.0f);
			Actor->SetArmour(0.0f);
			System = Cast<UCataclysmAbilitySystemComponent>(Actor->GetAbilitySystemComponent());
			check(System);
			Set(UCataclysmCombatAttributeSet::GetEvasionAttribute(), 0.0f);
			Set(UCataclysmCombatAttributeSet::GetBlockChanceAttribute(), 0.0f);
			Set(UCataclysmCombatAttributeSet::GetCrowdControlResistanceAttribute(), 0.0f);
			Began = Health();
			// ITS BRAIN TAKEN AWAY, or it would walk and swing while a test runs the clock. Kept for a test that asks it.
			if (!bKeepsItsBrain)
			{
				Actor->DetachFromControllerPendingDestroy();
			}
		}

		~FLastVoidCreature()
		{
			if (IsValid(Actor))
			{
				Actor->Destroy();
			}
		}

		void Set(const FGameplayAttribute& Attribute, float Value) const
		{
			System->SetNumericAttributeBase(Attribute, Value);
		}

		float Health() const { return System->GetNumericAttribute(UCataclysmVitalAttributeSet::GetHealthAttribute()); }

		/** Leave it `Percent` of its greatest health, and count what it loses from there. */
		void LeaveAt(float Percent)
		{
			Set(UCataclysmVitalAttributeSet::GetHealthAttribute(),
				System->GetNumericAttribute(UCataclysmVitalAttributeSet::GetMaxHealthAttribute()) * Percent / 100.0f);
			Began = Health();
		}

		/** What it has lost of what it began with, which for a boss is not 100,000: its rarity multiplies its health. */
		float Lost() const { return Began - Health(); }

		bool IsDead() const { return Health() <= 0.0f || UCataclysmSkillEffects::IsDead(Actor); }

		/** How far from `Point` it stands, along the floor. */
		float From(const FVector& Point) const
		{
			return static_cast<float>(FVector::Dist2D(Actor->GetActorLocation(), Point));
		}

		/** Whether it carries the tag a skill's cell calls `TagName`. */
		bool Carries(const TCHAR* TagName) const
		{
			const FGameplayTagContainer Tags = UCataclysmSkillShapes::TagsFromCell(TagName);
			return !Tags.IsEmpty() && System->HasAllMatchingGameplayTags(Tags);
		}

		/** Its health once it was made, or once it was last left at a share of it. */
		float Began = 0.0f;

		ACataclysmEnemyCharacter* Actor = nullptr;
		UCataclysmAbilitySystemComponent* System = nullptr;
	};

	/**
	 * A player character with the game's own controller, whose cursor a test can point. THE PLAYER STATE IS OWNED BY THE
	 * CONTROLLER, or a skill finds no controller to ask for its aim (`CataclysmWhipAimTests.cpp`).
	 *
	 * ITS CONTROLLER COUNTS AS THE LOCAL ONE, as the game's does. A test world's does not by itself, and then the engine starts each
	 * use twice, as it does for a player who is not at this machine: it is paid twice and one of the two never ends. AND ITS BODY
	 * PLAYS NO CLIPS, as a player's in the other tests of skills: a blow then lands in the frame of its press.
	 */
	struct FStandPlayer
	{
		explicit FStandPlayer(UWorld* World)
		{
			Controller = World->SpawnActor<ACataclysmPlayerController>();
			FActorSpawnParameters OwnedByTheController;
			OwnedByTheController.Owner = Controller;
			ACataclysmPlayerState* State = World->SpawnActor<ACataclysmPlayerState>(OwnedByTheController);
			Player = World->SpawnActor<ACataclysmPlayerCharacter>(FVector::ZeroVector, FRotator::ZeroRotator);
			if (State && Controller && Player)
			{
				Controller->SetPlayerState(State);
				Controller->Possess(Player);
				System = State->GetCataclysmAbilitySystemComponent();
				if (Player->GetMesh())
				{
					Player->GetMesh()->SetAnimInstanceClass(nullptr);
				}
				Controller->SetAsLocalPlayerController();
			}
		}

		bool IsReady() const
		{
			return System && System->AbilityActorInfo.IsValid() && System->AbilityActorInfo->PlayerController.Get() == Controller;
		}

		/** The pools an Ultimate asks, and `Attack` weapon damage. EACH MAXIMUM FIRST. */
		void Fill(float Attack) const
		{
			System->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetMaxManaAttribute(), 1000.0f);
			System->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetManaAttribute(), 1000.0f);
			System->SetNumericAttributeBase(UCataclysmClassResourceAttributeSet::GetMaxClassResourceAttribute(), 150.0f);
			System->SetNumericAttributeBase(UCataclysmClassResourceAttributeSet::GetClassResourceAttribute(), 150.0f);
			System->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetAttackDamageAttribute(), Attack);
		}

		template <typename T>
		T* GrantRow(const TCHAR* RowName) const
		{
			FCataclysmWeaponSkill Row;
			if (!UCataclysmWeaponSkills::SkillOfRow(UCataclysmWeaponSkills::LoadGeneratedTable(), FName(RowName), Row))
			{
				return nullptr;
			}
			const FGameplayAbilitySpecHandle Handle =
				System->GiveAbilityInSlot(T::StaticClass(), UCataclysmWeaponSkills::DesignedSlotOf(Row), /*Level=*/1, Player);
			FGameplayAbilitySpec* Spec = System->FindAbilitySpecFromHandle(Handle);
			T* Skill = Spec ? Cast<T>(Spec->GetPrimaryInstance()) : nullptr;
			if (Skill)
			{
				UCataclysmWeaponSkills::StampOnto(*Skill, Row);
			}
			return Skill;
		}

		/** Use `Skill` as a free start aimed at `Aim`, as `FLastVoidFighter::UseAimedAt` does. It pays nothing, waits not. */
		bool UseAimedAt(UCataclysmSkillTemplate* Skill, const FVector& Aim) const
		{
			if (!Skill)
			{
				return false;
			}
			Skill->bFreeRepeat = true;
			Skill->FreeRepeatAim = Aim;
			Skill->FreeRepeatDamageShare = 1.0f;
			return System->TryActivateAbility(Skill->GetCurrentAbilitySpecHandle(), /*bAllowRemoteActivation=*/false);
		}

		/** Press the key of `Skill` with the cursor on the floor at `Aim`. */
		bool UseAt(const UCataclysmSkillTemplate* Skill, const FVector& Aim) const
		{
			Controller->PointCursorForTest(nullptr, Aim);
			return System->TryActivateAbility(Skill->GetCurrentAbilitySpecHandle(), /*bAllowRemoteActivation=*/false);
		}

		/** The key let go and pressed again while `Skill` runs. */
		void PressAgain(const UCataclysmSkillTemplate* Skill) const
		{
			if (FGameplayAbilitySpec* Spec = System->FindAbilitySpecFromHandle(Skill->GetCurrentAbilitySpecHandle()))
			{
				System->AbilitySpecInputReleased(*Spec);
				System->AbilitySpecInputPressed(*Spec);
			}
		}

		/** A plain hit for all its weapon damage, and what `Who` lost by it. */
		float Hit(const FLastVoidCreature& Who) const
		{
			const float Before = Who.Lost();
			UCataclysmSkillEffects::ApplyHit(Player, Who.Actor, /*DamagePercent=*/100.0f);
			return Who.Lost() - Before;
		}

		ACataclysmPlayerController* Controller = nullptr;
		ACataclysmPlayerCharacter* Player = nullptr;
		UCataclysmAbilitySystemComponent* System = nullptr;
	};

	/** Give `System`'s holder the lines the benefits `Rows` of the generated table give, and each stat of `AlsoFlat` with its
	 *  figure, and no other. How many lines the rows gave. */
	inline int32 WearVoidRowsOn(UCataclysmAbilitySystemComponent& System, const TArray<const TCHAR*>& Rows,
								const TMap<FName, float>& AlsoFlat = {})
	{
		FCataclysmItem Item;
		Item.Base = FName(TEXT("Head_Helm"));
		for (const TCHAR* Row : Rows)
		{
			FCataclysmRolledEnchantment& Rolled = Item.Enchantments.AddDefaulted_GetRef();
			Rolled.Positive = FName(Row);
		}
		Item.EnchantmentCount = Item.Enchantments.Num();

		TMap<FName, TArray<FCataclysmStatModifier>> Totals;
		const int32 Added = UCataclysmItemModifiers::AccumulateEnchantmentsInto(
			Totals, {Item}, UCataclysmItemModifiers::LoadEnchantmentEffectTable(),
			UCataclysmDropRoll::LoadPositiveEnchantmentTable(), UCataclysmDropRoll::LoadNegativeEnchantmentTable());
		TMap<FName, FCataclysmStatInputs> Inputs;
		for (const TPair<FName, TArray<FCataclysmStatModifier>>& Each : Totals)
		{
			Inputs.FindOrAdd(Each.Key).Modifiers = Each.Value;
		}
		for (const TPair<FName, float>& Each : AlsoFlat)
		{
			Inputs.FindOrAdd(Each.Key).Base = Each.Value;
		}
		System.SetStatInputs(MoveTemp(Inputs));
		return Added;
	}

	/** The same for one row and nothing beside it. */
	inline int32 WearVoidRowOn(UCataclysmAbilitySystemComponent& System, const TCHAR* Row)
	{
		return WearVoidRowsOn(System, {Row});
	}

	inline int32 WearVoidRow(const FLastVoidFighter& Who, const TCHAR* Row) { return WearVoidRowOn(*Who.System, Row); }

	const TCHAR* const LastVoidSplinter = TEXT("Keyword.DoT.VoidSplinter");

	/** The one ground zone `Owner` has standing, or null when it has none or more than one. */
	inline ACataclysmGroundZone* LastVoidOnlyZoneOf(UWorld* World, const AActor* Owner)
	{
		ACataclysmGroundZone* Found = nullptr;
		for (TActorIterator<ACataclysmGroundZone> It(World); It; ++It)
		{
			if (It->GetOwner() == Owner && !It->IsActorBeingDestroyed())
			{
				if (Found)
				{
					return nullptr;
				}
				Found = *It;
			}
		}
		return Found;
	}

	/** Fly every projectile in `World` to its end, at 60 steps a second. */
	inline void LastVoidFlyEveryShot(UWorld* World)
	{
		TArray<ACataclysmProjectile*> InTheAir;
		for (TActorIterator<ACataclysmProjectile> It(World); It; ++It)
		{
			if (!It->IsActorBeingDestroyed())
			{
				InTheAir.Add(*It);
			}
		}
		for (ACataclysmProjectile* Shot : InTheAir)
		{
			for (int32 Frame = 0; Frame < 120 && IsValid(Shot) && !Shot->bFinished; ++Frame)
			{
				Shot->Step(1.0f / 60.0f);
			}
		}
	}

	/** A block of the world's static geometry centred at `At`, blocking everything, as a dungeon wall does. */
	inline void LastVoidWall(UWorld* World, const FVector& At, const FVector& HalfExtent)
	{
		AActor* Wall = World->SpawnActor<AActor>(At, FRotator::ZeroRotator);
		check(Wall);
		UBoxComponent* Solid = NewObject<UBoxComponent>(Wall);
		Solid->InitBoxExtent(HalfExtent);
		Solid->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
		Solid->SetCollisionObjectType(ECC_WorldStatic);
		Solid->SetCollisionResponseToAllChannels(ECR_Block);
		Wall->SetRootComponent(Solid);
		Solid->RegisterComponent();
		Wall->SetActorLocation(At);
	}
}

#endif // WITH_AUTOMATION_TESTS
