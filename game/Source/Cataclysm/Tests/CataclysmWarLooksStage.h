// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmClassResourceAttributeSet.h"
#include "AbilitySystem/CataclysmProjectile.h"
#include "AbilitySystem/CataclysmSkillTemplate.h"
#include "AbilitySystem/CataclysmSkillVisuals.h"
#include "AbilitySystem/CataclysmTeams.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "AbilitySystem/CataclysmWeaponSkills.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/CollisionProfile.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/TargetPoint.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "Items/CataclysmEquipmentComponent.h"
#include "Items/CataclysmItem.h"
#include "Items/CataclysmWeaponSlotsComponent.h"
#include "Player/CataclysmPlayerState.h"
#include "Tests/CataclysmTestWorld.h"

/** WHERE THE TESTS OF WAR'S LOOKS USE ITS SKILLS AS THE GAME DOES: `CataclysmWarHeavyLooksTests.cpp`, `...WarClose...` and `...WarCunning...`. */
namespace CataclysmWarLooksStage
{
	using EMoment = ECataclysmVisualMoment;
	constexpr float M = 100.0f;

	/** A world and a player with a weapon, one of War's unless another damage type is named. What is asked for is noted; nothing is made, unless a look is given in place. */
	struct FStage
	{
		explicit FStage(const TCHAR* Weapon, const TCHAR* DamageType = TEXT("War"))
			: Answer(true), World(CataclysmTestWorld::MakeWorldThatHasBegunPlay()), WeaponType(Weapon), ItsDamageType(DamageType)
		{
			ACataclysmPlayerState* const State = World->SpawnActor<ACataclysmPlayerState>();
			APlayerController* const Controller = World->SpawnActor<APlayerController>();
			Player = World->SpawnActor<ACataclysmPlayerCharacter>(FVector::ZeroVector, FRotator::ZeroRotator);
			UCataclysmEquipmentComponent* const Equipment = Player ? Player->GetEquipment() : nullptr;
			if (!State || !Controller || !Equipment)
			{
				return;
			}
			Controller->SetPlayerState(State);
			Controller->Possess(Player);
			State->SetCreationChoice(FName(Weapon), FName(DamageType));
			State->SetLevelAndExperience(100, 0);
			System = State->GetCataclysmAbilitySystemComponent();
			if (!System)
			{
				return;
			}
			FCataclysmItem Held;
			Held.Base = FName(*(FString(TEXT("Weapon_")) + Weapon));
			Held.DamageTypes = {FName(DamageType)};
			FCataclysmItem Off, AlsoOff;
			Equipment->EquipInto(Held, ECataclysmGearSlot::Weapon1, Off, AlsoOff);
			Equipment->RefreshAttributes(System);
			Fill();
		}
		~FStage() { World->DestroyWorld(false); }

		/** More mana and class resource than any test spends. */
		void Fill() const
		{
			for (const FGameplayAttribute& Pool : {UCataclysmVitalAttributeSet::GetMaxManaAttribute(), UCataclysmVitalAttributeSet::GetManaAttribute(),
												   UCataclysmClassResourceAttributeSet::GetMaxClassResourceAttribute(),
												   UCataclysmClassResourceAttributeSet::GetClassResourceAttribute()})
			{
				System->SetNumericAttributeBase(Pool, 100000.0f);
			}
		}

		/**
		 * A flat row for each of these stats, for every skill, beside the weapon; a second call takes off what the first laid. AS LINES THE GEAR'S
		 * REFRESH GATHERS (`AddSkillBuffStatLine`): a buff that grants something refreshes the whole stat line as it begins, and rows laid by
		 * `SetStatInputs` were gone before the skill read them.
		 */
		void Wears(const TArray<TPair<const TCHAR*, float>>& Rows) const
		{
			for (const int32 Handle : Laid)
			{
				System->RemoveSkillBuffStatLine(Handle);
			}
			Laid.Reset();
			for (const TPair<const TCHAR*, float>& Row : Rows)
			{
				FCataclysmStatModifier Worn;
				Worn.Bucket = ECataclysmStatBucket::Flat;
				Worn.Source = ECataclysmModifierSource::Enchantment;
				Worn.Value = Row.Value;
				Laid.Add(System->AddSkillBuffStatLine(FName(Row.Key), Worn));
			}
			// THE REFRESH HAS SET THE POOLS to what the character has.
			Fill();
		}

		/** A floor twenty metres across, whose surface is at the player's height. What breaks out of a floor asks for one, and the others need none. */
		bool LaysAFloor() const
		{
			AStaticMeshActor* const Floor = World->SpawnActor<AStaticMeshActor>(FVector(0.0, 0.0, -50.0), FRotator::ZeroRotator);
			UStaticMesh* const Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
			if (!Floor || !Cube)
			{
				return false;
			}
			Floor->GetStaticMeshComponent()->SetMobility(EComponentMobility::Movable);
			Floor->GetStaticMeshComponent()->SetStaticMesh(Cube);
			Floor->SetActorScale3D(FVector(20.0, 20.0, 1.0));
			Floor->GetStaticMeshComponent()->SetCollisionProfileName(UCollisionProfile::BlockAll_ProfileName);
			return true;
		}

		/** The skill of this row, as a weapon grants it. */
		template <typename T = UCataclysmSkillTemplate>
		T* Learn(const TCHAR* SkillRow) const
		{
			FCataclysmWeaponSkill Row;
			if (!System || !UCataclysmWeaponSkills::SkillOfRow(UCataclysmWeaponSkills::LoadGeneratedTable(), FName(SkillRow), Row))
			{
				return nullptr;
			}
			return Granted<T>(Row);
		}

		/**
		 * The basic attack its weapon supplies, as the game makes it (`UCataclysmWeaponSlotsComponent::BasicAttackCarrying`). IT HAS NO ROW, so `Learn`
		 * finds none under `War_Spear_Basic`: that is only the name its looks stand under. Until 2026-12-30 two tests asked `Learn` for one, and
		 * their set-up failed.
		 */
		UCataclysmSkillTemplate* LearnTheBasicAttack() const
		{
			const FCataclysmWeaponSkill Basic = UCataclysmWeaponSlotsComponent::BasicAttackCarrying(UCataclysmItemModifiers::LoadBaseTable(), WeaponType, ItsDamageType);
			return System && Basic.Slot != ECataclysmAbilitySlot::None ? Granted<UCataclysmSkillTemplate>(Basic) : nullptr;
		}

		bool Uses(UCataclysmSkillTemplate* Skill, const FVector& At) const
		{
			if (!Skill)
			{
				return false;
			}
			Skill->ClickedTarget = World->SpawnActor<ATargetPoint>(At, FRotator::ZeroRotator);
			return System->TryActivateAbility(Skill->GetCurrentAbilitySpecHandle());
		}

		ACataclysmEnemyCharacter* EnemyAt(const FVector& Where) const
		{
			FActorSpawnParameters Spawn;
			Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			ACataclysmEnemyCharacter* const Made = World->SpawnActor<ACataclysmEnemyCharacter>(Where, FRotator::ZeroRotator, Spawn);
			if (Made)
			{
				Made->AutoPossessAI = EAutoPossessAI::Disabled;
				Made->SetGenericTeamId(UCataclysmTeams::IdFor(ECataclysmTeam::Monsters));
				Made->SetHealth(10000000.0f);
				Made->SetAttackDamage(0.0f);
			}
			return Made;
		}

		void Wait(float Seconds) const { CataclysmTestWorld::RunClock(World, Seconds); }

		/** Lets every shot in the air fly for so long: the test world's clock moves timers and no actor. */
		void Fly(float Seconds) const
		{
			for (float Flown = 0.0f; Flown < Seconds; Flown += 0.02f)
			{
				for (TActorIterator<ACataclysmProjectile> It(World); It; ++It)
				{
					It->Step(0.02f);
				}
			}
		}

		ACataclysmProjectile* ShotInTheAir() const
		{
			for (TActorIterator<ACataclysmProjectile> It(World); It; ++It)
			{
				if (IsValid(*It) && !It->bFinished)
				{
					return *It;
				}
			}
			return nullptr;
		}

		/** The effects of one skill at one moment, without the models that are noted beside them. */
		TArray<FCataclysmSkillVisuals::FAsked> At(const TCHAR* SkillRow, EMoment Moment) const
		{
			return Answer.Asked.FilterByPredicate([SkillRow, Moment](const FCataclysmSkillVisuals::FAsked& One)
			{
				return One.Path && One.Moment == Moment && One.SkillRow == FName(SkillRow);
			});
		}

		FCataclysmSkillVisuals::FScopedTestAnswer Answer;
		UWorld* World = nullptr;
		ACataclysmPlayerCharacter* Player = nullptr;
		UCataclysmAbilitySystemComponent* System = nullptr;

	private:
		template <typename T>
		T* Granted(const FCataclysmWeaponSkill& Row) const
		{
			const FGameplayAbilitySpecHandle Handle = System->GiveAbilityInSlot(UCataclysmWeaponSkills::TemplateFor(Row.Shape),
																			  UCataclysmWeaponSkills::DesignedSlotOf(Row), /*Level=*/100, Player);
			const FGameplayAbilitySpec* const Spec = Handle.IsValid() ? System->FindAbilitySpecFromHandle(Handle) : nullptr;
			T* const Skill = Spec ? Cast<T>(Spec->GetPrimaryInstance()) : nullptr;
			if (Skill)
			{
				UCataclysmWeaponSkills::StampOnto(*Skill, Row);
			}
			return Skill;
		}

		mutable TArray<int32> Laid;
		FString WeaponType;
		FString ItsDamageType;
	};
}

#endif // WITH_AUTOMATION_TESTS
