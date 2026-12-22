// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmProjectile.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "AbilitySystemComponent.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "Character/CataclysmPlayerCharacter.h"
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

		/** Gives the player `Most` health, all of it, and no healing, so what a blow takes is what is missing. */
		void GiveThePlayerHealth(float Most = 1.0e6f) const
		{
			using Vital = UCataclysmVitalAttributeSet;
			UAbilitySystemComponent* System = Player->GetAbilitySystemComponent();
			System->SetNumericAttributeBase(Vital::GetHealthRegenAttribute(), 0.0f);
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
}

#endif // WITH_AUTOMATION_TESTS
