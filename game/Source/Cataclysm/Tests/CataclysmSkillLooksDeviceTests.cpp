// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmMinion.h"
#include "AbilitySystem/CataclysmSkillVisuals.h"
#include "AbilitySystem/CataclysmStatPipeline.h"
#include "AbilitySystem/CataclysmTeams.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "AbilitySystem/CataclysmWeaponSkills.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Items/CataclysmWeaponSlotsComponent.h"
#include "Misc/ScopeExit.h"
#include "Player/CataclysmPlayerState.h"
#include "Tests/CataclysmTestWorld.h"

/**
 * WHAT A TRAP OR A GADGET CASTS IS DRAWN WHERE THE DEVICE STANDS, and nothing of it on the player's body, blade or hands. The owner asked on
 * 2026-12-23 for skills turned into traps and gadgets to be tried with the new effects. The player stands 6 m from the device, near enough
 * to be given a buff (8 m), and the enemy on the far side of it, so a thing drawn at the player's place is seen to be.
 */
namespace CataclysmDeviceLooksTest
{
	constexpr float M = 100.0f;
	const FVector DeviceAt(0.0f, 6.0f * M, 0.0f);
	const FVector EnemyIsAt(1.4f * M, 6.8f * M, 0.0f);

	struct FCaster
	{
		FCaster(UWorld* World, const TCHAR* Weapon)
		{
			ACataclysmPlayerState* State = World->SpawnActor<ACataclysmPlayerState>();
			APlayerController* Controller = World->SpawnActor<APlayerController>();
			Player = World->SpawnActor<ACataclysmPlayerCharacter>(FVector::ZeroVector, FRotator::ZeroRotator);
			if (!State || !Controller || !Player)
			{
				return;
			}
			Controller->SetPlayerState(State);
			Controller->Possess(Player);
			System = State->GetCataclysmAbilitySystemComponent();
			Slots = Player->FindComponentByClass<UCataclysmWeaponSlotsComponent>();
			if (!System || !Slots)
			{
				return;
			}
			Slots->SetDamageType(TEXT("Demonic"));
			Slots->EquipWeaponType(Weapon);
			for (const FGameplayAttribute& Pool : {UCataclysmVitalAttributeSet::GetMaxHealthAttribute(), UCataclysmVitalAttributeSet::GetHealthAttribute(),
												   UCataclysmVitalAttributeSet::GetMaxManaAttribute(), UCataclysmVitalAttributeSet::GetManaAttribute()})
			{
				System->SetNumericAttributeBase(Pool, 100000.0f);
			}
		}

		/** The row that makes a slot's skill a gadget's or a trap's, as the item would build it. */
		void Turns(ECataclysmAbilitySlot Slot, const TCHAR* Stat) const
		{
			FCataclysmStatModifier Row;
			Row.Bucket = ECataclysmStatBucket::Flat;
			Row.Source = ECataclysmModifierSource::Enchantment;
			Row.Value = 1.0f;
			Row.RequiredTags.AddTag(CataclysmAbilitySlots::Tag(Slot));
			TMap<FName, FCataclysmStatInputs> Stats;
			FCataclysmStatInputs& Line = Stats.FindOrAdd(FName(Stat));
			Line.Base = 0.0f;
			Line.Modifiers.Add(Row);
			System->SetStatInputs(MoveTemp(Stats));
		}

		ACataclysmPlayerCharacter* Player = nullptr;
		UCataclysmAbilitySystemComponent* System = nullptr;
		UCataclysmWeaponSlotsComponent* Slots = nullptr;
	};

	ACataclysmEnemyCharacter* EnemyAt(UWorld* World, const FVector& Where)
	{
		FActorSpawnParameters Spawn;
		Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		ACataclysmEnemyCharacter* Made = World->SpawnActor<ACataclysmEnemyCharacter>(Where, FRotator::ZeroRotator, Spawn);
		if (Made)
		{
			Made->AutoPossessAI = EAutoPossessAI::Disabled;
			Made->SetGenericTeamId(UCataclysmTeams::IdFor(ECataclysmTeam::Monsters));
			Made->SetHealth(10000000.0f);
			Made->SetAttackDamage(0.0f);
		}
		return Made;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmDeviceLooksTest,
								 "Cataclysm.SkillLooksDevice.WhatATrapOrAGadgetCastsIsDrawnWhereItStandsAndNotOnThePlayer",
								 EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmDeviceLooksTest::RunTest(const FString&)
{
	using namespace CataclysmDeviceLooksTest;
	int32 Casts = 0, Wounds = 0, Buffs = 0;
	for (const TCHAR* Weapon : {TEXT("Dagger"), TEXT("Warhammer"), TEXT("Greataxe")})
	{
		for (const ECataclysmAbilitySlot Slot : {ECataclysmAbilitySlot::BasicAttack, ECataclysmAbilitySlot::Heavy, ECataclysmAbilitySlot::Special,
												 ECataclysmAbilitySlot::Support, ECataclysmAbilitySlot::Ultimate})
		{
			for (const bool bTrap : {false, true})
			{
				UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
				ON_SCOPE_EXIT { World->DestroyWorld(false); };
				FCataclysmSkillVisuals::FScopedTestAnswer Answer(true);
				FCaster User(World, Weapon);
				if (!TestNotNull(TEXT("set-up: the player's weapon slots"), User.Slots))
				{
					return false;
				}
				const FCataclysmWeaponSkill* Skill = User.Slots->GetAvailableSkills().FindByPredicate(
					[Slot](const FCataclysmWeaponSkill& One) { return One.Slot == Slot; });
				if (!Skill || !ACataclysmMinion::SkillGadgetMayCast(*Skill))
				{
					continue;
				}
				const FName Looks = Skill->RowName.IsNone() ? Skill->LooksName : Skill->RowName;
				const FString What = FString::Printf(TEXT("%s from a %s"), *Looks.ToString(), bTrap ? TEXT("trap") : TEXT("gadget"));
				if (!FCataclysmSkillVisuals::HasOwn(Looks))
				{
					continue;
				}
				const bool bBuff = Skill->Shape == ECataclysmSkillShape::SelfBuff;
				User.Turns(Slot, bTrap ? UCataclysmAbilitySystemComponent::SkillSlotIsATrapStat : UCataclysmAbilitySystemComponent::SkillSlotIsAGadgetStat);
				ACataclysmMinion* Device = bTrap ? ACataclysmMinion::PlaceSkillTrap(User.Player, Slot, DeviceAt)
												 : ACataclysmMinion::PlaceSkillGadget(User.Player, Slot, DeviceAt);
				ACataclysmEnemyCharacter* Enemy = EnemyAt(World, EnemyIsAt);
				if (!TestTrue(*(What + TEXT(": set-up: it stands, and an enemy beside it")), Device && Enemy))
				{
					continue;
				}
				const int32 MovedBefore = User.Player->SkillMovementsMade();
				const FVector Stands = Device->GetActorLocation();
				Answer.Asked.Reset();
				TestTrue(*(What + TEXT(": it casts")), bTrap ? Device->TriggerSkillTrap(Enemy, /*bEvenForADeadPlayer=*/false, /*bEvenWhileItWaits=*/true)
															 : Device->CastPlayersSkillFromHere(/*bEvenForADeadPlayer=*/false, bBuff ? nullptr : Enemy));
				CataclysmTestWorld::RunClock(World, 1.5f);
				++Casts;
				TestEqual(*(What + TEXT(": THE PLAYER'S BODY MAKES NO MOVEMENT")), User.Player->SkillMovementsMade(), MovedBefore);

				bool bAtTheDevice = false;
				for (const FCataclysmSkillVisuals::FAsked& One : Answer.Asked)
				{
					const FString Each = FString::Printf(TEXT("%s: %s"), *What, One.Path);
					const float FromPlayer = FVector::Dist2D(One.At, User.Player->GetActorLocation());
					const float FromDevice = FVector::Dist2D(One.At, Stands);
					bAtTheDevice |= FromDevice < 0.8f * M;
					switch (One.Moment)
					{
					case ECataclysmVisualMoment::DeviceGiven:
						++Buffs;
						TestTrue(*(Each + TEXT(": A BUFF ARRIVES ON THE PLAYER")), bBuff && FromPlayer < 1.0f);
						break;
					case ECataclysmVisualMoment::DeviceGives:
						TestTrue(*(Each + TEXT(": IT RUNS FROM THE DEVICE TO THE PLAYER")),
								 bBuff && FromDevice < 1.0f && FVector::Dist2D(One.Toward, User.Player->GetActorLocation()) < 1.0f);
						break;
					case ECataclysmVisualMoment::Weapon:
					case ECataclysmVisualMoment::Shoulders:
					case ECataclysmVisualMoment::While:
						AddError(Each + TEXT(": DRAWN ON THE PLAYER'S BODY OR WEAPON"));
						break;
					default:
						TestTrue(*(Each + TEXT(": NOT DRAWN AT THE PLAYER")), FromPlayer > FromDevice);
						break;
					}
					if (One.Moment == ECataclysmVisualMoment::Wound)
					{
						++Wounds;
						// ON THE SIDE THE DEVICE STANDS. The player stands on another side of the enemy than the device.
						const FVector Side = (One.At - Enemy->GetActorLocation()).GetSafeNormal2D();
						const FVector ToDevice = (Stands - EnemyIsAt).GetSafeNormal2D();
						TestTrue(*(Each + TEXT(": THE WOUND IS ON THE SIDE OF THE DEVICE")), FVector::DotProduct(Side, ToDevice) > 0.95f);
					}
				}
				TestTrue(*(What + TEXT(": SOMETHING IS DRAWN AT THE DEVICE")), bAtTheDevice);
			}
		}
	}
	TestTrue(TEXT("control: casts were made"), Casts >= 18);
	TestTrue(TEXT("control: a wound was left"), Wounds >= 2);
	TestTrue(TEXT("control: a buff was given"), Buffs >= 4);
	return true;
}

#endif // WITH_AUTOMATION_TESTS
