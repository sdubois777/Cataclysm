// Copyright Stephen Dubois. All Rights Reserved.

#include "AbilitySystem/CataclysmEnemyVisualRows.h"
#include "Character/CataclysmAbominationLooks.h"

#define CATACLYSM_ENEMY_EFFECT(Name) TEXT("/Game/Effects/Systems/Enemies/" Name "." Name)

// WHAT GOES ON, which its looks begin and end themselves: no blow of one moment draws them.
const TCHAR* const FCataclysmAbominationLooks::Thread = CATACLYSM_ENEMY_EFFECT("NS_Abomination_Thread");
const TCHAR* const FCataclysmAbominationLooks::Pulls = CATACLYSM_ENEMY_EFFECT("NS_Abomination_Pulls");
const TCHAR* const FCataclysmAbominationLooks::Runs = CATACLYSM_ENEMY_EFFECT("NS_Abomination_Runs");
const TCHAR* const FCataclysmAbominationLooks::Flies = CATACLYSM_ENEMY_EFFECT("NS_Abomination_Flies");

/**
 * What Death's boss shows, as `docs/Enemy_Looks.md` says. The effects are made by `tools/generate_enemy_effects.py`.
 *
 * ITS ROWS STAND UNDER A NAME OF ITS OWN, because by its row in the creature table it is a Gatekeeper, and that one's attacks look as they did. All are
 * `Strike`: each is drawn once, where its looks say (`FCataclysmAbominationLooks`).
 */
namespace CataclysmEnemyVisualRows
{
	namespace DeathFile
	{
		using EMoment = ECataclysmEnemyMoment;
		using EPlace = ECataclysmBodyPlace;
		using ESize = ECataclysmEnemyVisualSize;
		using Looks = FCataclysmAbominationLooks;

		/** As high as it was made for. */
		constexpr float BodyCm = 540.0f;

		const FCataclysmEnemyVisual Rows[] = {
			{Looks::Owner, Looks::Sweep, EMoment::Strike, CATACLYSM_ENEMY_EFFECT("NS_Abomination_Sweep"), EPlace::Middle, ESize::Radius, 400.0f, 2},
			{Looks::Owner, Looks::SweepLeft, EMoment::Strike, CATACLYSM_ENEMY_EFFECT("NS_Abomination_Sweep_Left"), EPlace::Middle, ESize::Radius, 400.0f, 2},
			{Looks::Owner, Looks::Fall, EMoment::Strike, CATACLYSM_ENEMY_EFFECT("NS_Abomination_Fall"), EPlace::Middle, ESize::Radius, 550.0f, 2},
			{Looks::Owner, Looks::Harvest, EMoment::Strike, CATACLYSM_ENEMY_EFFECT("NS_Abomination_Harvest"), EPlace::Middle, ESize::Radius, 1000.0f, 1},
			{Looks::Owner, Looks::Eaten, EMoment::Strike, CATACLYSM_ENEMY_EFFECT("NS_Abomination_Eaten"), EPlace::Middle, ESize::Made, 0.0f, 5},
			{Looks::Owner, Looks::Tear, EMoment::Strike, CATACLYSM_ENEMY_EFFECT("NS_Abomination_Tear"), EPlace::Middle, ESize::Radius, BodyCm, 2},
			{Looks::Owner, Looks::Burst, EMoment::Strike, CATACLYSM_ENEMY_EFFECT("NS_Abomination_Burst"), EPlace::Middle, ESize::Radius, 250.0f, 6},
			{Looks::Owner, Looks::ArmIn, EMoment::Strike, CATACLYSM_ENEMY_EFFECT("NS_Abomination_ArmIn"), EPlace::Middle, ESize::Radius, 150.0f, 2},
			{Looks::Owner, Looks::Sheds, EMoment::Strike, CATACLYSM_ENEMY_EFFECT("NS_Abomination_Sheds"), EPlace::Middle, ESize::Radius, BodyCm, 2},
			{Looks::Owner, Looks::Roars, EMoment::Strike, CATACLYSM_ENEMY_EFFECT("NS_Abomination_Roars"), EPlace::Middle, ESize::Radius, BodyCm, 1},
			{Looks::Owner, Looks::Steps, EMoment::Strike, CATACLYSM_ENEMY_EFFECT("NS_Abomination_Steps"), EPlace::Middle, ESize::Radius, 300.0f, 2},
			{Looks::Owner, Looks::Dies, EMoment::Strike, CATACLYSM_ENEMY_EFFECT("NS_Abomination_Dies"), EPlace::Middle, ESize::Radius, BodyCm, 2},
		};
	}

	TConstArrayView<FCataclysmEnemyVisual> Death()
	{
		return DeathFile::Rows;
	}
}

#undef CATACLYSM_ENEMY_EFFECT
