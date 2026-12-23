// Copyright Stephen Dubois. All Rights Reserved.

#include "AbilitySystem/CataclysmEnemyVisualRows.h"

/** What Demonic's creatures show, as `docs/Enemy_Looks.md` says. The effects are made by `tools/generate_enemy_effects.py`. */
namespace CataclysmEnemyVisualRows
{
	namespace DemonicFile
	{
		using EMoment = ECataclysmEnemyMoment;
		using EPlace = ECataclysmBodyPlace;
		using ESize = ECataclysmEnemyVisualSize;

		/** A SHOT IN THE AIR IS NEVER ENDED FOR ANOTHER, so this is more than are ever fired at once. */
		constexpr int32 ShotsAtOnce = 24;
		constexpr int32 HandsAtOnce = 8;
		constexpr int32 StrikesAtOnce = 8;

#define CATACLYSM_ENEMY_EFFECT(Name) TEXT("/Game/Effects/Systems/Enemies/" Name "." Name)

		constexpr const TCHAR* Succubus = TEXT("Succubus");
		constexpr const TCHAR* Soulfire = TEXT("Soulfire");
		constexpr const TCHAR* Sentinel = TEXT("Corrupted_Sentinel");
		constexpr const TCHAR* SiegeBolt = TEXT("Siege Bolt");

		/** Both shots strike everything within this of where they stop. */
		constexpr float ShotStrikesCm = 50.0f;

		const FCataclysmEnemyVisual Rows[] = {
			{Succubus, Soulfire, EMoment::WindUp, CATACLYSM_ENEMY_EFFECT("NS_Soulfire_Gather"), EPlace::LeftPalm, ESize::Made, 0.0f, HandsAtOnce},
			{Succubus, Soulfire, EMoment::Flight, CATACLYSM_ENEMY_EFFECT("NS_Soulfire_Flight"), EPlace::LeftPalm, ESize::Made, 0.0f, ShotsAtOnce},
			{Succubus, Soulfire, EMoment::Strike, CATACLYSM_ENEMY_EFFECT("NS_Soulfire_Strike"), EPlace::Middle, ESize::Radius, ShotStrikesCm, StrikesAtOnce},

			{Sentinel, SiegeBolt, EMoment::WindUp, CATACLYSM_ENEMY_EFFECT("NS_SiegeBolt_Glow"), EPlace::Muzzle, ESize::Made, 0.0f, HandsAtOnce},
			{Sentinel, SiegeBolt, EMoment::LetGo, CATACLYSM_ENEMY_EFFECT("NS_SiegeBolt_Fire"), EPlace::Muzzle, ESize::Made, 0.0f, HandsAtOnce},
			{Sentinel, SiegeBolt, EMoment::Flight, CATACLYSM_ENEMY_EFFECT("NS_SiegeBolt_Flight"), EPlace::Muzzle, ESize::Made, 0.0f, ShotsAtOnce},
			{Sentinel, SiegeBolt, EMoment::Strike, CATACLYSM_ENEMY_EFFECT("NS_SiegeBolt_Strike"), EPlace::Middle, ESize::Radius, ShotStrikesCm, StrikesAtOnce},
		};
	}

	TConstArrayView<FCataclysmEnemyVisual> Demonic()
	{
		return DemonicFile::Rows;
	}
}

#undef CATACLYSM_ENEMY_EFFECT
