// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmClassResourceAttributeSet.h"
#include "AbilitySystem/CataclysmCombatAttributeSet.h"
#include "AbilitySystem/CataclysmGameplayAbility.h"
#include "AbilitySystem/CataclysmProjectile.h"
#include "AbilitySystem/CataclysmSkillShape.h"
#include "AbilitySystem/CataclysmSkillSlots.h"
#include "AbilitySystem/CataclysmSkillTemplate.h"
#include "AbilitySystem/CataclysmStatPipeline.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Player/CataclysmPlayerController.h"
#include "Player/CataclysmPlayerState.h"
#include "Tests/CataclysmRealKeys.h"
#include "Tests/CataclysmTestWorld.h"

/**
 * A PLAYER WHOSE KEYS A TEST PRESSES: the game's controller with a local player (`CataclysmRealKeys.h`), so a key that goes
 * down stays down until it comes up and the game's own binding calls the press on every frame between, as in play. The skills
 * are only what a test grants.
 */
namespace CataclysmKeyedPlayer
{
	constexpr float KeyedMetre = 100.0f;
	constexpr float KeyedFrameSeconds = 1.0f / 60.0f;

	struct FKeyedPlayer
	{
		explicit FKeyedPlayer(const TCHAR* GameOption = TEXT("game=/Script/Engine.GameModeBase"))
		{
			World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
			if (!World)
			{
				return;
			}
			World->SetGameInstance(NewObject<UGameInstance>(GEngine));
			FURL WithTheGameMode;
			WithTheGameMode.AddOption(GameOption);
			World->SetGameMode(WithTheGameMode);

			// THE STATE OWNED BY THE CONTROLLER, or a skill finds no controller to ask for its aim.
			Controller = World->SpawnActor<ACataclysmPlayerController>();
			FActorSpawnParameters Owned;
			Owned.Owner = Controller;
			ACataclysmPlayerState* State = World->SpawnActor<ACataclysmPlayerState>(Owned);
			Player = World->SpawnActor<ACataclysmPlayerCharacter>(FVector::ZeroVector, FRotator::ZeroRotator);
			if (!State || !Controller || !Player)
			{
				return;
			}
			Controller->SetPlayerState(State);
			Input = MakeUnique<CataclysmRealKeys::FLocalInput>(World, Controller);
			Controller->SetAsLocalPlayerController();
			Controller->Possess(Player);
			Controller->SetSkillBoxUnderCursorForTest(ECataclysmAbilitySlot::None);
			Controller->PointCursorForTest(nullptr, FVector(6.0f * KeyedMetre, 0.0f, 0.0f));
			System = State->GetCataclysmAbilitySystemComponent();
			if (!System)
			{
				return;
			}
			// WITHOUT WHAT THE STARTING WEAPON GRANTED. After possession, which equips it.
			System->ClearAllAbilities();
			Set(UCataclysmCombatAttributeSet::GetAttackSpeedAttribute(), 2.0f);
			Set(UCataclysmCombatAttributeSet::GetAttackDamageAttribute(), 10.0f);
			Fill();
			Started = System->AbilityActivatedCallbacks.AddLambda([this](UGameplayAbility* Ability) { ++Starts.FindOrAdd(Ability); });
		}

		~FKeyedPlayer()
		{
			if (System)
			{
				System->AbilityActivatedCallbacks.Remove(Started);
			}
			Input.Reset();
			if (World)
			{
				World->DestroyWorld(/*bInformEngineOfWorld=*/false);
			}
		}

		FKeyedPlayer(const FKeyedPlayer&) = delete;
		FKeyedPlayer& operator=(const FKeyedPlayer&) = delete;

		/** Whether a key pressed here can reach a skill, and else why not. */
		bool IsUsable() const { return System && Input && Input->IsUsable(); }
		FString Describe() const { return Input ? Input->Describe() : FString(TEXT("no player")); }

		void Set(const FGameplayAttribute& Attribute, float Value) const { System->SetNumericAttributeBase(Attribute, Value); }

		/** Every pool full. EACH MAXIMUM FIRST. */
		void Fill() const
		{
			Set(UCataclysmVitalAttributeSet::GetMaxHealthAttribute(), 100000.0f);
			Set(UCataclysmVitalAttributeSet::GetHealthAttribute(), 100000.0f);
			Set(UCataclysmVitalAttributeSet::GetMaxManaAttribute(), 10000.0f);
			Set(UCataclysmVitalAttributeSet::GetManaAttribute(), 10000.0f);
			Set(UCataclysmClassResourceAttributeSet::GetMaxClassResourceAttribute(), 150.0f);
			Set(UCataclysmClassResourceAttributeSet::GetClassResourceAttribute(), 150.0f);
		}

		/** One flat line of a stat, and no other line. */
		void Wears(const TCHAR* Stat, float Value) const
		{
			TMap<FName, FCataclysmStatInputs> Inputs;
			FCataclysmStatModifier Row;
			Row.Bucket = ECataclysmStatBucket::Flat;
			Row.Source = ECataclysmModifierSource::Enchantment;
			Row.Value = Value;
			Inputs.FindOrAdd(FName(Stat)).Modifiers.Add(Row);
			System->SetStatInputs(MoveTemp(Inputs));
		}

		/** A skill made of `Cell` in `Slot`, with no cooldown and no Fervour cost. */
		template <typename T>
		T* Grant(ECataclysmAbilitySlot Slot, const TCHAR* Cell) const
		{
			const FGameplayAbilitySpecHandle Handle = System->GiveAbilityInSlot(T::StaticClass(), Slot, /*Level=*/100, Player);
			FGameplayAbilitySpec* Spec = Handle.IsValid() ? System->FindAbilitySpecFromHandle(Handle) : nullptr;
			T* Made = Spec ? Cast<T>(Spec->GetPrimaryInstance()) : nullptr;
			if (Made)
			{
				Made->SkillName = TEXT("A Skill Of A Key");
				Made->Params = UCataclysmSkillShapes::ParseParams(Cell);
				Made->CooldownOverride = 0.0f;
				Made->FervourCostOverride = 0.0f;
			}
			return Made;
		}

		FKey KeyOf(ECataclysmAbilitySlot Slot) const { return Controller->KeyForAbilitySlot(CataclysmAbilitySlots::Tag(Slot)); }

		/** The key of `Slot` goes down, or comes up. Nothing answers it before the next `Frames`. */
		void Down(ECataclysmAbilitySlot Slot) const
		{
			Controller->InputKey(FInputKeyEventArgs::CreateSimulated(KeyOf(Slot), IE_Pressed, 1.0f));
		}
		void Up(ECataclysmAbilitySlot Slot) const
		{
			Controller->InputKey(FInputKeyEventArgs::CreateSimulated(KeyOf(Slot), IE_Released, 0.0f));
		}

		/** Frames of play: the clock and its timers, every shot in the air, and the controller. A paused one moves only the last. */
		void Frames(int32 Count) const
		{
			for (int32 Frame = 0; Frame < Count; ++Frame)
			{
				const bool bPaused = World->IsPaused();
				if (!bPaused)
				{
					CataclysmTestWorld::RunClock(World, KeyedFrameSeconds, KeyedFrameSeconds);
					for (TActorIterator<ACataclysmProjectile> Shot(World); Shot; ++Shot)
					{
						Shot->Step(KeyedFrameSeconds);
					}
				}
				Controller->TickActor(KeyedFrameSeconds, bPaused ? LEVELTICK_PauseTick : LEVELTICK_All, Controller->PrimaryActorTick);
			}
		}
		void Seconds(float Long) const { Frames(FMath::CeilToInt(Long / KeyedFrameSeconds)); }

		/** The key down for `Count` frames, and then up for as many. */
		void Press(ECataclysmAbilitySlot Slot, int32 Count) const
		{
			Down(Slot);
			Frames(Count);
			Up(Slot);
			Frames(Count);
		}

		/** How many times `Skill` has been started. */
		int32 StartsOf(const UGameplayAbility* Skill) const { return Starts.FindRef(Skill); }

		UWorld* World = nullptr;
		ACataclysmPlayerController* Controller = nullptr;
		ACataclysmPlayerCharacter* Player = nullptr;
		UCataclysmAbilitySystemComponent* System = nullptr;
		TUniquePtr<CataclysmRealKeys::FLocalInput> Input;

	private:
		FDelegateHandle Started;
		mutable TMap<const UGameplayAbility*, int32> Starts;
	};
}

#endif // WITH_AUTOMATION_TESTS
