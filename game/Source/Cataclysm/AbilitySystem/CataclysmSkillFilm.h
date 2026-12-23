// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"

#if !UE_BUILD_SHIPPING

#include "AbilitySystem/CataclysmGameplayAbility.h"

#include <initializer_list>

/** The scenes of the film of the skills, DEVELOPMENT ONLY: see CataclysmSkillFilm.cpp, which plays them. */
namespace CataclysmSkillFilm
{
	/** When most scenes press their first key. */
	inline constexpr float PressSeconds = 0.3f;

	/** One thing the player does in a take. */
	struct FAct
	{
		float At = 0.0f;
		/** The key pressed, or `BasicAttack` for a swing at the nearest enemy, or `None` to walk to `Where`. */
		ECataclysmAbilitySlot Slot = ECataclysmAbilitySlot::None;
		/** Where the cursor points, or where the walk goes, in cm from the middle of the scene. */
		FVector2D Where = FVector2D::ZeroVector;
		/** How long a walk lasts. */
		float WalkSeconds = 0.0f;
	};

	/** Where an enemy stands, and which way it looks. */
	struct FStand
	{
		FVector2D At = FVector2D::ZeroVector;
		float Yaw = 0.0f;
		/** What it can lose before it dies, or nought for one that does not die in this scene. */
		float Health = 0.0f;
		/** Which creature it is, or null for the Imp. */
		UClass* (*Kind)() = nullptr;
	};

	struct FTake
	{
		const TCHAR* Name = nullptr;
		float Seconds = 0.0f;
		FVector2D PlayerAt = FVector2D::ZeroVector;
		/** The middle of the warning drawn in the third mode. */
		FVector2D WarningAt = FVector2D::ZeroVector;
		TArray<FStand> Enemies;
		TArray<FAct> Acts;
		/** The enchantment the user wears in it, a row of `game/Data/EnchantmentsPositive.csv`, or null. */
		const TCHAR* Wears = nullptr;
		/** The drawback on that helm, a row of `game/Data/EnchantmentsNegative.csv`, or null. */
		const TCHAR* Suffers = nullptr;
		/** The passive node the user holds in it, with its first option when it has several, or null. */
		const TCHAR* Holds = nullptr;
		/** How many gems of 50% area of effect are in that helm. */
		int32 AreaGems = 0;
		/** The skill whose true reach is drawn as a thin ring on the floor round `RingAt`, or none. */
		ECataclysmAbilitySlot RingOf = ECataclysmAbilitySlot::None;
		FVector2D RingAt = FVector2D::ZeroVector;
		/** The user's servants and devices, and the remains, of the scene before are taken away as it begins. */
		bool bStartsEmpty = false;
	};

	/** The same scene at 100, 150 and 200 percent area of effect, named `area_<what>_<percent>`, with the skill's reach as a ring. */
	void AddAtThreeSizes(TArray<FTake>& All, const TCHAR* What, FTake Take, std::initializer_list<FStand> Enemies,
						 std::initializer_list<FAct> Acts);

	/** Makes the scenes of this weapon, or none when it has none. */
	using FMakeTakes = TArray<FTake> (*)(const FString& Weapon);

	/** One of these in a .cpp gives the film the scenes of a damage type, named as in `WeaponSkills.csv`. */
	struct FTakesOf
	{
		FTakesOf(const TCHAR* DamageType, FMakeTakes Make);
	};
}

#endif // !UE_BUILD_SHIPPING
