// Copyright Stephen Dubois. All Rights Reserved.

#include "AbilitySystem/CataclysmEnemyVisualRows.h"

/** What War's creatures show, as `docs/Enemy_Looks.md` says. The effects are made by `tools/generate_enemy_effects.py`. */
namespace CataclysmEnemyVisualRows
{
	namespace WarFile
	{
		using EMoment = ECataclysmEnemyMoment;
		using EPlace = ECataclysmBodyPlace;
		using ESize = ECataclysmEnemyVisualSize;

#define CATACLYSM_ENEMY_EFFECT(Name) TEXT("/Game/Effects/Systems/Enemies/" Name "." Name)

		constexpr const TCHAR* Commander = TEXT("Siege_Commander");
		constexpr const TCHAR* Pistol = TEXT("Pistol");
		constexpr const TCHAR* Shell = TEXT("Shell");
		constexpr const TCHAR* Signal = TEXT("Signal");
		constexpr const TCHAR* Line = TEXT("Line");

		constexpr float PistolStrikesCm = 50.0f;
		constexpr float ShellStrikesCm = 300.0f;
		constexpr float KickStrikesCm = 300.0f;
		/** Four shells of one signal and four of the next. */
		constexpr int32 ShellsAtOnce = 8;
		/** A strip is four pieces, and three strips follow one another. */
		constexpr int32 StripPiecesAtOnce = 12;
		constexpr int32 PolesAtOnce = 15;

		const FCataclysmEnemyVisual Rows[] = {
			{Commander, TEXT("Signal Shot"), EMoment::LetGo, CATACLYSM_ENEMY_EFFECT("NS_Commander_Signal_Fire"), EPlace::Muzzle, ESize::Made, 0.0f, 2},
			{Commander, Signal, EMoment::Flight, CATACLYSM_ENEMY_EFFECT("NS_Commander_Signal_Flight"), EPlace::Muzzle, ESize::Made, 0.0f, 2},
			{Commander, Signal, EMoment::Strike, CATACLYSM_ENEMY_EFFECT("NS_Commander_Signal_Opens"), EPlace::Middle, ESize::Made, 0.0f, 2},
			{Commander, Shell, EMoment::Flight, CATACLYSM_ENEMY_EFFECT("NS_Commander_Shell_Falls"), EPlace::Middle, ESize::Made, 0.0f, ShellsAtOnce},
			{Commander, Shell, EMoment::Strike, CATACLYSM_ENEMY_EFFECT("NS_Commander_Shell_Strike"), EPlace::Middle, ESize::Radius, ShellStrikesCm, ShellsAtOnce},

			{Commander, Line, EMoment::Flight, CATACLYSM_ENEMY_EFFECT("NS_Commander_Line"), EPlace::Middle, ESize::Made, 0.0f, 1},
			{Commander, Line, EMoment::Strike, CATACLYSM_ENEMY_EFFECT("NS_Commander_Line_Hits"), EPlace::Middle, ESize::Made, 0.0f, 4},

			{Commander, Pistol, EMoment::LetGo, CATACLYSM_ENEMY_EFFECT("NS_Commander_Pistol_Fire"), EPlace::Muzzle, ESize::Made, 0.0f, 2},
			{Commander, Pistol, EMoment::Flight, CATACLYSM_ENEMY_EFFECT("NS_Commander_Pistol_Flight"), EPlace::Muzzle, ESize::Made, 0.0f, 4},
			{Commander, Pistol, EMoment::Strike, CATACLYSM_ENEMY_EFFECT("NS_Commander_Pistol_Strike"), EPlace::Middle, ESize::Radius, PistolStrikesCm, 4},

			{Commander, TEXT("Kick"), EMoment::Strike, CATACLYSM_ENEMY_EFFECT("NS_Commander_Kick"), EPlace::Middle, ESize::Radius, KickStrikesCm, 2},
			{Commander, TEXT("Map"), EMoment::LetGo, CATACLYSM_ENEMY_EFFECT("NS_Commander_Map_Torn"), EPlace::LeftPalm, ESize::Made, 0.0f, 1},

			{Commander, TEXT("Weapon"), EMoment::LetGo, CATACLYSM_ENEMY_EFFECT("NS_Commander_Weapon_Fires"), EPlace::Middle, ESize::Made, 0.0f, 3},
			{Commander, TEXT("Strip"), EMoment::Strike, CATACLYSM_ENEMY_EFFECT("NS_Commander_Strip_Struck"), EPlace::Middle, ESize::Made, 0.0f, StripPiecesAtOnce},
			{Commander, TEXT("Cloths"), EMoment::Strike, CATACLYSM_ENEMY_EFFECT("NS_Commander_Cloths_Rise"), EPlace::Middle, ESize::Made, 0.0f, PolesAtOnce},
		};
	}

	TConstArrayView<FCataclysmEnemyVisual> War()
	{
		return WarFile::Rows;
	}
}

#undef CATACLYSM_ENEMY_EFFECT
