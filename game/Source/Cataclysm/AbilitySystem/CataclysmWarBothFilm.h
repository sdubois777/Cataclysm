// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "AbilitySystem/CataclysmSkillFilm.h"

#if !UE_BUILD_SHIPPING

#include "Character/CataclysmAbyssalWardenBossCharacter.h"
#include "Character/CataclysmBruteCharacter.h"
#include "Character/CataclysmLegionaryCharacter.h"

/**
 * What the films of War's Greatsword and Spear share. RIGHT IN THE PICTURE IS +Y. Every skill, and every enchantment that changes how one looks, is seen twice:
 * once with the user standing, and once, as `<name>_running`, with the user running in a curve, because what lies on the floor must not turn with whoever made it.
 */
namespace CataclysmWarBothFilm
{
	using namespace CataclysmSkillFilm;
	using ESlot = ECataclysmAbilitySlot;
	using EHappens = FHappens::EKind;
	using FAt = FVector2D;

	inline FStand Pale(double X, double Y, float Yaw)
	{
		return FStand{FAt(X, Y), Yaw};
	}
	inline FStand Dark(double X, double Y, float Yaw)
	{
		return FStand{FAt(X, Y), Yaw, 0.0f, []() -> UClass* { return ACataclysmLegionaryCharacter::StaticClass(); }};
	}
	inline FStand Brute(double X, double Y, float Yaw)
	{
		return FStand{FAt(X, Y), Yaw, 0.0f, []() -> UClass* { return ACataclysmBruteCharacter::StaticClass(); }};
	}
	inline FStand Boss(double X, double Y, float Yaw)
	{
		return FStand{FAt(X, Y), Yaw, 0.0f, []() -> UClass* { return ACataclysmAbyssalWardenBossCharacter::StaticClass(); }};
	}

	struct FScene
	{
		const TCHAR* Name;
		const TCHAR* Running;
		float Seconds;
		FAt PlayerAt;
		TArray<FStand> Enemies;
		TArray<FAct> Acts;
		TArray<FHappens> Happens;
		const TCHAR* Wears = nullptr;
		/** Who stands in the running take, when that is others than in the standing one: there the user is elsewhere, and so is what it puts down. */
		TArray<FStand> RunningEnemies = {};
	};

	inline void AddBoth(TArray<FTake>& To, const FScene& Scene)
	{
		FTake Take;
		Take.Name = Scene.Name;
		Take.Seconds = Scene.Seconds;
		Take.PlayerAt = Scene.PlayerAt;
		Take.WarningAt = FAt(250.0, 200.0);
		Take.Enemies = Scene.Enemies;
		Take.Acts = Scene.Acts;
		Take.Happens = Scene.Happens;
		Take.Wears = Scene.Wears;
		Take.bStartsEmpty = true;
		To.Add(Take);

		// ROUND THE MIDDLE OF THE SCENE, a point 50 degrees ahead on the circle each time, so that a skill that slows the run does not carry it out of the
		// picture. The skill goes where it went, from wherever the run is by then.
		constexpr float RunsFrom = 0.1f, StepSeconds = 0.1f, StepDegrees = 9.0f, RoundCm = 330.0f;
		Take.Name = Scene.Running;
		Take.PlayerAt = FAt(0.0, -RoundCm);
		if (!Scene.RunningEnemies.IsEmpty())
		{
			Take.Enemies = Scene.RunningEnemies;
		}
		for (int32 Step = 0; RunsFrom + StepSeconds * Step < Scene.Seconds - 0.3f; ++Step)
		{
			const float Ahead = FMath::DegreesToRadians(-90.0f + 50.0f + StepDegrees * Step);
			Take.Acts.Add(FAct{RunsFrom + StepSeconds * Step, ESlot::None, FAt(FMath::Cos(Ahead), FMath::Sin(Ahead)) * RoundCm, StepSeconds});
		}
		To.Add(Take);
	}
}

#endif // !UE_BUILD_SHIPPING
