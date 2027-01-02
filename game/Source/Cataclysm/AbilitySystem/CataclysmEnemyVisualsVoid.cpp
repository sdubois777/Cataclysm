// Copyright Stephen Dubois. All Rights Reserved.

#include "AbilitySystem/CataclysmEnemyVisualRows.h"
#include "Character/CataclysmVoidNexusLooks.h"

#define CATACLYSM_ENEMY_EFFECT(Name) TEXT("/Game/Effects/Systems/Enemies/" Name "." Name)

// WHAT GOES ON, which its looks begin and end themselves: no blow of one moment draws it.
const TCHAR* const FCataclysmVoidNexusLooks::Chews = CATACLYSM_ENEMY_EFFECT("NS_VoidNexus_Chews");

/**
 * What the Void's last boss shows, as "The Void Nexus" in `docs/Enemy_Looks.md` says. The effects are made by `tools/generate_enemy_effects.py`.
 *
 * ITS ROWS STAND UNDER A NAME OF ITS OWN (`ACataclysmVoidNexusCharacter::EffectsRow`), because by its row in the creature table it is a Gatekeeper.
 * THE BLACK SHOT'S TWO ARE UNDER THE ATTACK'S OWN NAME, so the ball is drawn while it flies and bursts where it stops, as every shot's look is. All
 * others are `Strike` under names no attack has: each is drawn once, where its looks say (`FCataclysmVoidNexusLooks`).
 */
namespace CataclysmEnemyVisualRows
{
	namespace VoidFile
	{
		using EMoment = ECataclysmEnemyMoment;
		using EPlace = ECataclysmBodyPlace;
		using ESize = ECataclysmEnemyVisualSize;
		using Looks = FCataclysmVoidNexusLooks;

		/** As high as it was made, how far its Smash reaches, and how far its room does from its middle. */
		constexpr float BodyCm = 720.0f;
		constexpr float SmashCm = 600.0f;
		constexpr float RoomCm = 1800.0f;

		const FCataclysmEnemyVisual Rows[] = {
			{Looks::Owner, Looks::Snap, EMoment::Strike, CATACLYSM_ENEMY_EFFECT("NS_VoidNexus_Snap"), EPlace::Middle, ESize::Made, 0.0f, 2},
			{Looks::Owner, Looks::SmashWedge, EMoment::Strike, CATACLYSM_ENEMY_EFFECT("NS_VoidNexus_Smash"), EPlace::Middle, ESize::Radius, SmashCm, 2},
			{Looks::Owner, Looks::SmashRound, EMoment::Strike, CATACLYSM_ENEMY_EFFECT("NS_VoidNexus_Round"), EPlace::Middle, ESize::Radius, SmashCm, 2},
			{Looks::Owner, Looks::BlackShot, EMoment::Flight, CATACLYSM_ENEMY_EFFECT("NS_VoidNexus_Shot"), EPlace::Middle, ESize::Made, 0.0f, 2},
			{Looks::Owner, Looks::BlackShot, EMoment::Strike, CATACLYSM_ENEMY_EFFECT("NS_VoidNexus_Bursts"), EPlace::Middle, ESize::Made, 0.0f, 2},
			{Looks::Owner, Looks::Peels, EMoment::Strike, CATACLYSM_ENEMY_EFFECT("NS_VoidNexus_Peels"), EPlace::Middle, ESize::Radius, RoomCm, 3},
			{Looks::Owner, Looks::Flows, EMoment::Strike, CATACLYSM_ENEMY_EFFECT("NS_VoidNexus_Flows"), EPlace::Middle, ESize::Radius, RoomCm, 1},
			{Looks::Owner, Looks::Sinks, EMoment::Strike, CATACLYSM_ENEMY_EFFECT("NS_VoidNexus_Sinks"), EPlace::Middle, ESize::Radius, RoomCm, 1},
			{Looks::Owner, Looks::Roars, EMoment::Strike, CATACLYSM_ENEMY_EFFECT("NS_VoidNexus_Roars"), EPlace::Middle, ESize::Radius, BodyCm, 1},
			{Looks::Owner, Looks::Dies, EMoment::Strike, CATACLYSM_ENEMY_EFFECT("NS_VoidNexus_Dies"), EPlace::Middle, ESize::Radius, BodyCm, 1},
		};
	}

	TConstArrayView<FCataclysmEnemyVisual> Void()
	{
		return VoidFile::Rows;
	}
}

#undef CATACLYSM_ENEMY_EFFECT
