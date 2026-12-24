// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "Tests/CataclysmVoidNexusFixture.h"

/** One of the six creatures agreed to on 2026-12-24, in the Void Nexus's round room, 18 m to its wall. */
namespace CataclysmSixCreaturesTest
{
	using CataclysmVoidNexusTest::FNexusFight;

	/** One of `T` on a bearing, looking along plus X, and the player who lives through all of it. */
	template <typename T>
	T* StandOne(FAutomationTestBase& Test, const FNexusFight& Fight, double Bearing, double Along, bool bWithItsBrain)
	{
		FActorSpawnParameters Spawn;
		Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		T* One = Fight.Player
			? Fight.Room.World->SpawnActor<T>(T::StaticClass(), FVector(30000.0, 30000.0, 0.0), FRotator::ZeroRotator, Spawn)
			: nullptr;
		if (!Test.TestNotNull(TEXT("set-up: one of them in the room"), One))
		{
			return nullptr;
		}
		One->SetActorLocation(FNexusFight::Standing(*One, Fight.Room.At(Bearing, Along, 0.0)));
		One->SetHealth(100000.0f);
		One->SetAttackDamage(100.0f);
		Fight.GiveThePlayerHealth();
		if (!bWithItsBrain)
		{
			One->DetachFromControllerPendingDestroy();
		}
		return One;
	}

	/** What a plain blow of 100 by the player takes from `One`. */
	inline float Takes(const FNexusFight& Fight, ACataclysmEnemyCharacter* One)
	{
		FCataclysmHitDelivery Delivery;
		Delivery.bCannotCriticallyStrike = true;
		Delivery.bCannotBeEvaded = true;
		const auto Health = [One]
		{
			using Vital = UCataclysmVitalAttributeSet;
			return One->GetAbilitySystemComponent()->GetNumericAttribute(Vital::GetHealthAttribute())
				+ One->GetAbilitySystemComponent()->GetNumericAttribute(Vital::GetEnergyShieldAttribute());
		};
		const float Before = Health();
		UCataclysmSkillEffects::ApplyDirectDamage(Fight.Player, One, 100.0f, Delivery);
		return Before - Health();
	}
}

#endif // WITH_AUTOMATION_TESTS
