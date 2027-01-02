// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"

#if !UE_BUILD_SHIPPING

#include "AbilitySystem/CataclysmGameplayAbility.h"

#include <initializer_list>

struct FCataclysmCharacterLook;

/** The scenes of the film of the skills, DEVELOPMENT ONLY: see CataclysmSkillFilm.cpp, which plays them. */
namespace CataclysmSkillFilm
{
	/** When most scenes press their first key. */
	inline constexpr float PressSeconds = 0.3f;
	/** How long a key stays down when a scene does not say. */
	inline constexpr float HeldSeconds = 0.1f;

	/** One thing the player does in a take. */
	struct FAct
	{
		float At = 0.0f;
		/** The key pressed, or `BasicAttack` for a swing at the nearest enemy, or `None` to walk to `Where`. */
		ECataclysmAbilitySlot Slot = ECataclysmAbilitySlot::None;
		/** Where the cursor points, or where the walk goes, in cm from the middle of the scene. A walk of no time moves only the cursor there. */
		FVector2D Where = FVector2D::ZeroVector;
		/** How long a walk lasts. */
		float WalkSeconds = 0.0f;
		/** How long the key stays down. */
		float KeySeconds = HeldSeconds;
	};

	/** One thing that is done to somebody in a take, for a skill that answers a kill, a blow or a wound. */
	struct FHappens
	{
		enum class EKind : uint8
		{
			/** This enemy has one point of health left, so that the next fire or blow kills it. */
			Weakened,
			/** This enemy strikes the player for this share of the player's health. */
			StrikesThePlayer,
			/** The player has this share of the health left. */
			PlayerHasLeft,
			/** The player dies: its health is written to nought, which is the game's own death by a write to health. The film fails when it is not dead after it. */
			PlayerIsKilled,
			/** The player's blows are critical this often, in percent. */
			StrikesCritically,
			/** This enemy burns. */
			Burns,
			/** This enemy has this share of its health left. */
			HasLeft,
			/** This enemy carries a curse of the player's, a lowered resistance. */
			IsCursed,
			/** This enemy shoots at the player. */
			Shoots,
			/** The player turns once round where it stands, in this many seconds. */
			TurnsOnce,
			/** The floor of the scene burns under this enemy, for this many seconds: 12 m to the right and left of it and 3 m deep, and the fire is an enemy's. */
			TheFloorBurns,
			/** The same as a circle of 2 m, and the fire is the player's own. */
			ThePlayersFloorBurns,
			/** A blow of 2.5 m round this enemy is announced for this many seconds. */
			IsAnnounced,
			/** Every skill of the player's can be used at once, and its Fervour is full. */
			EverythingIsReady,
			/** One of the floors that hurt without fire lies at `Where` for this many seconds: `Which` is an `ECataclysmFloorKind`, and the first enemy or the
			 *  player owns it, as each kind does in the game. Erase's is the whole 18 m, towards +Y. */
			AFloorHurts,
			/** The player takes what it holds out of its hands and holds `What` instead, a weapon type as `-CataclysmSkillFilmWeapon=` names it; null: nothing, and the game then gives it no basic attack. */
			WearsInstead,
			/** This enemy walks toward `Where` for this many seconds, 5 m in each: no enemy of a scene has a mind of its own. */
			WalksTo,
			/** The player takes the stairs: the next floor is built, the player stands at its entrance, and the rest of the scene and every scene after it play there. */
			TakesTheStairs,
		};
		float At = 0.0f;
		EKind Kind = EKind::Weakened;
		int32 Enemy = INDEX_NONE;
		float Much = 0.0f;
		FVector2D Where = FVector2D::ZeroVector;
		int32 Which = 0;
		const TCHAR* What = nullptr;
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
		/** It strikes the player every so many seconds, and each of its blows is blocked; or nought for one that does nothing. */
		float StrikesEvery = 0.0f;
		/** It walks this many cm the way it looks, from this moment of the scene on, or nought for one that stands: so that a trap has somebody to go off under. */
		float Walks = 0.0f;
		float WalksFrom = 0.0f;
		/** It has a floor boss's rank and so its size, and stands as much farther from the player as it is wider. */
		bool bFloorBoss = false;
		/** It keeps its own mind, which walks it and lets it strike. For a skill that steers it or sets it on another; then no two films of it are quite alike. */
		bool bHasItsMind = false;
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
		TArray<FHappens> Happens;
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
		/** A husk of the user's stands here as it begins, for a skill that a servant deals. */
		TOptional<FVector2D> HuskAt;
		/** How far away the camera stands, up to what the wheel allows, and how far beside the player it looks; nought is the game's own. For a line longer than the picture. */
		float CameraCm = 0.0f;
		FVector2D CameraBeside = FVector2D::ZeroVector;
		/** Which way the player faces as it begins. */
		float StartsYaw = 90.0f;
		/** Where in its range the enchantment worn rolled: nought is its first number and one its second. */
		float WearsRolled = 1.0f;
		/**
		 * Swings a second, for a scene that HOLDS a key, or nought for the player's own. The key is then pressed again on every frame it is down, as
		 * play does it, the mana stays full, and the throws of the first act's skill are counted: `CountTheThrows`.
		 */
		float HeldAtAttackSpeed = 0.0f;
		/** A second enchantment on that helm, beside `Wears`. */
		const TCHAR* AlsoWears = nullptr;
		/** THE FLOOR IS NOT LEVEL: 23 m square of it lean by so many degrees, higher toward +X; or what is beyond X = 200 is so many cm higher. One of the two, or none. */
		float FloorLeansDegrees = 0.0f;
		float FloorStepCm = 0.0f;
	};

	/** The same scene at 100, 150 and 200 percent area of effect, named `area_<what>_<percent>`, with the skill's reach as a ring. */
	void AddAtThreeSizes(TArray<FTake>& All, const TCHAR* What, FTake Take, std::initializer_list<FStand> Enemies,
						 std::initializer_list<FAct> Acts);

	/** The look that `-CataclysmSkillFilmLook=` names in nine words, which the test fight (CataclysmFrameBenchmark) takes as well. False when they are not nine. */
	bool LookAsked(const FString& Asked, FCataclysmCharacterLook& OutLook);

	/** Makes the scenes of this weapon, or none when it has none. */
	using FMakeTakes = TArray<FTake> (*)(const FString& Weapon);

	/** One of these in a .cpp gives the film the scenes of a damage type, named as in `WeaponSkills.csv`. */
	struct FTakesOf
	{
		FTakesOf(const TCHAR* DamageType, FMakeTakes Make);
	};
}

#endif // !UE_BUILD_SHIPPING
