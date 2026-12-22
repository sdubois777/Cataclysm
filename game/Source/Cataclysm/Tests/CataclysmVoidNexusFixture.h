// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmCombatAttributeSet.h"
#include "AbilitySystem/CataclysmProjectile.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmTelegraphMarker.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "AbilitySystemComponent.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "Character/CataclysmVoidNexusCharacter.h"
#include "Components/CapsuleComponent.h"
#include "Dungeon/CataclysmDungeonFloor.h"
#include "Dungeon/CataclysmDungeonGameMode.h"
#include "Dungeon/CataclysmFloorGenerator.h"
#include "Dungeon/CataclysmFloorPlan.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "Player/CataclysmPlayerState.h"
#include "Tests/CataclysmTestWorld.h"

/** The Void Nexus's room in a test world, and a player and a boss in it, for the tests of its room and of its fight. */
namespace CataclysmVoidNexusTest
{
	inline FCataclysmFloorPlan NexusPlan(int32 Seed, int32 FloorNumber,
										 ECataclysmFloorLayout Layout = ECataclysmFloorLayout::CataclysmNexusRoom)
	{
		FCataclysmFloorRequest Request;
		Request.DungeonSeed = Seed;
		Request.FloorNumber = FloorNumber;
		Request.Layout = Layout;
		return FCataclysmFloorGenerator::Generate(Request);
	}

	/** The room, built away from the origin in a world that has begun play. The world ends with it. */
	struct FNexusRoom
	{
		explicit FNexusRoom(FAutomationTestBase& Test)
		{
			World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
			ACataclysmDungeonFloor* Made =
				World ? World->SpawnActor<ACataclysmDungeonFloor>(FVector::ZeroVector, FRotator::ZeroRotator) : nullptr;
			if (!Test.TestNotNull(TEXT("set-up: a floor in a test world"), Made))
			{
				return;
			}
			Made->SetActorLocation(FVector(300.0, -700.0, 50.0));
			if (Test.TestTrue(TEXT("set-up: the room builds"), Made->Build(NexusPlan(1, 1))))
			{
				Floor = Made;
			}
		}

		~FNexusRoom()
		{
			if (World)
			{
				World->DestroyWorld(/*bInformEngineOfWorld=*/false);
			}
		}

		FNexusRoom(const FNexusRoom&) = delete;
		FNexusRoom& operator=(const FNexusRoom&) = delete;

		/** `Along` cm from the middle on a bearing in degrees, 0 along plus X, `Height` above the floor. */
		FVector At(double Bearing, double Along, double Height) const
		{
			const double Angle = FMath::DegreesToRadians(Bearing);
			return Floor->GetActorLocation() + FVector(FMath::Cos(Angle) * Along, FMath::Sin(Angle) * Along, Height);
		}

		UWorld* World = nullptr;
		ACataclysmDungeonFloor* Floor = nullptr;
	};

	/** A possessed player standing where the room's player arrives, and whichever boss is asked for in its middle. */
	struct FNexusFight
	{
		explicit FNexusFight(FAutomationTestBase& Test) : Room(Test)
		{
			if (!Room.Floor)
			{
				return;
			}
			CataclysmTestWorld::SilenceCriticalStrikes();
			State = Room.World->SpawnActor<ACataclysmPlayerState>();
			APlayerController* Controller = Room.World->SpawnActor<APlayerController>();
			Player = Room.World->SpawnActor<ACataclysmPlayerCharacter>(FVector(30000.0, 0.0, 0.0), FRotator::ZeroRotator);
			if (!State || !Controller || !Player)
			{
				Test.AddError(TEXT("set-up: no player could be made"));
				Player = nullptr;
				return;
			}
			Controller->SetPlayerState(State);
			Controller->Possess(Player);
			Player->SetActorLocation(Standing(*Player, Room.Floor->EntranceWorld()));
		}

		/** Where `Character` stands with its feet on `Ground`, clear of the floor by the 2 cm a walker keeps. */
		static FVector Standing(const ACharacter& Character, const FVector& Ground)
		{
			return Ground + FVector(0.0, 0.0, Character.GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + 2.0);
		}

		/** A boss of class `T` at the Cataclysm Boss rung in the middle of the room, facing AWAY from the player. */
		template <typename T>
		T* Stand()
		{
			FActorSpawnParameters Spawn;
			Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			T* Boss = Room.World->SpawnActor<T>(T::StaticClass(), FVector(30000.0, 30000.0, 0.0), FRotator::ZeroRotator,
												Spawn);
			if (Boss)
			{
				Boss->SetRarityStep(ACataclysmDungeonGameMode::CataclysmBossRung);
				Boss->bIsACataclysmArenaBoss = true;
				Boss->SetActorLocation(Standing(*Boss, Room.Floor->ExitWorld()));
			}
			return Boss;
		}

		/**
		 * Cuts every heal of the player to nothing. Not `HealthRegen` set to nought: regeneration asks the stat pipeline for
		 * its rate, which holds the class's own, and does not read that attribute.
		 *
		 * `LostTo` ASKS FOR IT AGAIN BEFORE EACH LOSS IT MEASURES, because every refresh of the player's stats writes the
		 * class's own figure over this one.
		 */
		void HealThePlayerNoMore() const
		{
			Player->GetAbilitySystemComponent()->SetNumericAttributeBase(
				UCataclysmVitalAttributeSet::GetHealingReceivedReductionAttribute(), 100.0f);
		}

		/**
		 * Gives the player `Most` health, all of it, no healing, and nothing that makes a blow miss or takes it first, so
		 * what a blow takes is what is missing.
		 */
		void GiveThePlayerHealth(float Most = 1.0e6f) const
		{
			using Vital = UCataclysmVitalAttributeSet;
			using Combat = UCataclysmCombatAttributeSet;
			UAbilitySystemComponent* System = Player->GetAbilitySystemComponent();
			System->SetNumericAttributeBase(Combat::GetEvasionAttribute(), 0.0f);
			System->SetNumericAttributeBase(Combat::GetBlockChanceAttribute(), 0.0f);
			System->SetNumericAttributeBase(Vital::GetEnergyShieldAttribute(), 0.0f);
			HealThePlayerNoMore();
			System->SetNumericAttributeBase(Vital::GetMaxHealthAttribute(), Most);
			System->SetNumericAttributeBase(Vital::GetHealthAttribute(), Most);
		}

		float PlayersHealth() const
		{
			return Player->GetAbilitySystemComponent()->GetNumericAttribute(
				UCataclysmVitalAttributeSet::GetHealthAttribute());
		}

		/** Stands the player `Along` cm from the middle on a bearing in degrees, 0 along plus X. */
		void PutThePlayer(double Bearing, double Along) const
		{
			Player->SetActorLocation(Standing(*Player, Room.At(Bearing, Along, 0.0)));
		}

		/** What a steady pull of `Cm` moves the player: their class's crowd control resistance shortens it. */
		double Pulled(double Cm) const
		{
			return UCataclysmSkillEffects::ShoveAfterCrowdControlResistance(Player, static_cast<float>(Cm));
		}

		/** How far the player is from the middle, along the floor. */
		double PlayersDistance() const
		{
			return FVector::Dist2D(Player->GetActorLocation(), Room.Floor->GetActorLocation());
		}

		/**
		 * `Seconds` of the fight, a twentieth of a second at a time: the world's clock and its timers, which make the
		 * boss's brain think and burning ground burn; the boss's own tick, which lands its attacks; and every shot's flight.
		 * `EachStep` is called after each.
		 */
		void Pass(ACataclysmEnemyCharacter* Boss, float Seconds, TFunctionRef<void()> EachStep = [] {}) const
		{
			constexpr float Step = 0.05f;
			for (int32 Left = FMath::RoundToInt(Seconds / Step); Left > 0; --Left)
			{
				CataclysmTestWorld::RunClock(Room.World, Step, Step);
				if (IsValid(Boss))
				{
					Boss->Tick(Step);
				}
				for (TActorIterator<ACataclysmProjectile> It(Room.World); It; ++It)
				{
					if (IsValid(*It))
					{
						It->Step(Step);
					}
				}
				EachStep();
			}
		}

		FNexusRoom Room;
		ACataclysmPlayerState* State = nullptr;
		ACataclysmPlayerCharacter* Player = nullptr;
	};

	/**
	 * The Nexus in its room, an ordinary hit of its worth 100 times what its rarity makes of it, with a player who can live
	 * through all of it, and its brain taken away unless asked for.
	 */
	inline ACataclysmVoidNexusCharacter* StandTheNexus(FAutomationTestBase& Test, FNexusFight& Fight, bool bWithItsBrain)
	{
		ACataclysmVoidNexusCharacter* Boss = Fight.Player ? Fight.Stand<ACataclysmVoidNexusCharacter>() : nullptr;
		if (!Test.TestNotNull(TEXT("set-up: the Nexus stands in its room"), Boss))
		{
			return nullptr;
		}
		Fight.GiveThePlayerHealth();
		// A CREATURE'S ATTACK DAMAGE IS 0 UNTIL IT IS GIVEN ONE, which the dungeon does in play: without it every hit here
		// takes nothing, and no error says so.
		Boss->SetAttackDamage(100.0f);
		if (!bWithItsBrain)
		{
			// SO THAT NOTHING IT CHOOSES ITSELF LANDS in the time a test measures.
			Boss->DetachFromControllerPendingDestroy();
		}
		return Boss;
	}

	/** `Boss`'s fight until its clock says `Seconds`. */
	inline void PassUntil(const FNexusFight& Fight, ACataclysmVoidNexusCharacter* Boss, float Seconds,
						  TFunctionRef<void()> EachStep = [] {})
	{
		for (int32 Steps = 0; Steps < 6000 && Boss->FightSeconds() < Seconds - 0.01f; ++Steps)
		{
			Fight.Pass(Boss, 0.05f, EachStep);
		}
	}

	/** What `Do` takes from the player's health, with nothing healing them meanwhile. */
	inline float LostTo(const FNexusFight& Fight, TFunctionRef<void()> Do)
	{
		Fight.HealThePlayerNoMore();
		const float Before = Fight.PlayersHealth();
		Do();
		return Before - Fight.PlayersHealth();
	}

	/** Whether two losses are the same, within a thousandth and the health's own rounding. */
	inline bool IsSameLoss(float One, float Other)
	{
		return FMath::Abs(One - Other) <= FMath::Max(0.2f, Other * 0.001f);
	}

	/** Every warning drawn on the floor now, which burning ground's drawing is not. */
	inline TArray<ACataclysmTelegraphMarker*> Warnings(const UWorld* World)
	{
		TArray<ACataclysmTelegraphMarker*> Found;
		for (TActorIterator<ACataclysmTelegraphMarker> It(World); It; ++It)
		{
			if (IsValid(*It) && !It->bIsGroundHazard)
			{
				Found.Add(*It);
			}
		}
		return Found;
	}

	/** Writes `Fraction` of `Boss`'s full health to it, which begins a phase when it crosses one's mark. */
	inline void WoundTo(ACataclysmEnemyCharacter* Boss, float Fraction)
	{
		using Vital = UCataclysmVitalAttributeSet;
		UAbilitySystemComponent* System = Boss->GetAbilitySystemComponent();
		System->SetNumericAttributeBase(Vital::GetHealthAttribute(),
										System->GetNumericAttribute(Vital::GetMaxHealthAttribute()) * Fraction);
		Boss->RefreshPhase();
	}

	/**
	 * A dungeon game mode in the fight's world whose floor is the room, so voidlings can be raised in it and cling: its beat
	 * is `Mode->Tick(ACataclysmDungeonGameMode::SecondsBetweenWaveChecks)`. It builds no floor of its own.
	 */
	inline ACataclysmDungeonGameMode* GiveTheRoomADungeon(FAutomationTestBase& Test, const FNexusFight& Fight)
	{
		ACataclysmDungeonGameMode* Mode = Fight.Room.World->SpawnActor<ACataclysmDungeonGameMode>();
		if (Test.TestNotNull(TEXT("set-up: a dungeon game mode"), Mode))
		{
			Mode->CurrentFloor = Fight.Room.Floor;
		}
		return Mode;
	}

	/** One blow no health survives. */
	inline void KillTheNexus(AActor* By, ACataclysmVoidNexusCharacter* Boss)
	{
		FCataclysmHitDelivery Delivery;
		Delivery.bCannotCriticallyStrike = true;
		Delivery.bCannotBeEvaded = true;
		Delivery.bCannotBeMitigated = true;
		UCataclysmSkillEffects::ApplyDirectDamage(By, Boss, 1.0e9f, Delivery);
	}
}

#endif // WITH_AUTOMATION_TESTS
