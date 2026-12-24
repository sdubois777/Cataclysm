// Copyright Stephen Dubois. All Rights Reserved.

#include "AbilitySystem/CataclysmDeathLookParts.h"

#include "AbilitySystem/CataclysmDeathSign.h"
#include "AbilitySystem/CataclysmDebuffs.h"
#include "AbilitySystem/CataclysmMinion.h"
#include "AbilitySystem/CataclysmProjectile.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmSkillVisualRows.h"
#include "GameFramework/Character.h"

/** THE LOOKS OF DEATH'S STAFF (`docs/Skill_Looks.md`, "Death"). As `CataclysmSkillVisualsDeath.cpp`, which joins these rows to its own. THE SIZES AND
 *  SECONDS ARE FIRST FIGURES (2026-12-23), to be judged in pictures at the game's own camera. */
namespace CataclysmSkillVisualsDeathStaffFile
{
	using EMoment = ECataclysmVisualMoment;
	using ESize = ECataclysmVisualSize;
	using ESign = ECataclysmDeathSign;
	using CataclysmSkillVisualRows::StruckAtOnce;
	using namespace CataclysmDeathLookParts;
	/** By its own name here: the engine has a class called FScene. */
	using FScene = FCataclysmDeathScene;

	constexpr const TCHAR* DeathSungBone = TEXT("/Game/Effects/Systems/Skills/NS_Death_Sung_Bone.NS_Death_Sung_Bone");
	constexpr const TCHAR* DeathSplinterBreaks = TEXT("/Game/Effects/Systems/Skills/NS_Death_Splinter_Breaks.NS_Death_Splinter_Breaks");
	constexpr const TCHAR* DeathChoir = TEXT("/Game/Effects/Systems/Skills/NS_Death_Choir.NS_Death_Choir");
	constexpr const TCHAR* DeathRimeOn = TEXT("/Game/Effects/Systems/Skills/NS_Death_Rime_On.NS_Death_Rime_On");
	constexpr const TCHAR* DeathColdStrip = TEXT("/Game/Effects/Systems/Skills/NS_Death_Cold_Strip.NS_Death_Cold_Strip");

	// HOW LARGE EACH IS AT SCALE ONE, as `tools/generate_death_effects.py` builds it.
	constexpr float ChoirCm = 500.0f;
	constexpr float ColdStripCm = 600.0f;

	const FName BoneChoir(TEXT("Death_Staff_Ultimate"));
	/** Where this file keeps what a mage's bolt does as it strikes: the game asks for no such moment of this skill. */
	constexpr EMoment BoltBreaks = EMoment::Finish;

	/** Rime on whoever it slowed, by so much of a hundred, and on nobody it did not. */
	void RimeIfSlowed(const FScene& Scene, float SlowedByPercent)
	{
		ACharacter* Enemy = EnemyOf(Scene);
		if (Enemy && !UCataclysmSkillEffects::IsDead(Enemy) && UCataclysmSkillEffects::HasTag(Enemy, UCataclysmDebuffs::CrippleTag()))
		{
			RimeWhileSlowed(Scene, *Enemy, SlowedByPercent);
		}
	}

	/** The burst. The curse is laid AFTER its blow is drawn, so it is not asked for here. */
	void RimeOfTheChoir(const FScene& Scene)
	{
		constexpr float SlowedByPercent = 20.0f;
		if (ACharacter* Enemy = EnemyOf(Scene))
		{
			RimeWhileSlowed(Scene, *Enemy, SlowedByPercent);
		}
	}

	void RimeOfTheBolt(const FScene& Scene)
	{
		RimeIfSlowed(Scene, 20.0f);
	}

	/** Its enchantment's line. */
	void RimeOfTheStrip(const FScene& Scene)
	{
		RimeIfSlowed(Scene, 40.0f);
	}

	constexpr FCataclysmSkillVisual Effects[] = {
		// Bone Choir. The mages' own bodies are `CataclysmMinionBodiesDeath.cpp`'s.
		{TEXT("Death_Staff_Ultimate"), EMoment::Arrive, DeathChoir, ESize::Radius, ChoirCm, 4},
		{TEXT("Death_Staff_Ultimate"), EMoment::Rises, DeathEarth, ESize::Body, BodyCm, 6},
		{TEXT("Death_Staff_Ultimate"), EMoment::Hit, DeathRimeOn, ESize::Body, BodyCm, StruckAtOnce},
		{TEXT("Death_Staff_Ultimate"), RimeCracksOff, DeathRimeOff, ESize::Body, BodyCm, StruckAtOnce},
		// What the mages throw for as long as they stand.
		{TEXT("Death_Staff_Ultimate"), EMoment::Flight, DeathSungBone, ESize::Body, BodyCm, 12},
		{TEXT("Death_Staff_Ultimate"), BoltBreaks, DeathSplinterBreaks, ESize::Body, BodyCm, StruckAtOnce},
		// And its enchantment: the strip between two of them, and whoever steps into it.
		{TEXT("Death_Staff_Ultimate"), EMoment::Between, DeathColdStrip, ESize::Length, ColdStripCm, 6},
		{TEXT("Death_Staff_Ultimate"), EMoment::Crossed, DeathRimeOn, ESize::Body, BodyCm, StruckAtOnce},
	};

	const FCataclysmDeathLook Signs[] = {
		{TEXT("Death_Staff_Ultimate"), EMoment::Rises, &GraveUnder, ESign::Earth, nullptr, nullptr, 3.2f},
		{TEXT("Death_Staff_Ultimate"), EMoment::Hit, &RimeOfTheChoir, ESign::Count, FCataclysmDeathSigns::BodyMaterial, nullptr, 0.5f},
		{TEXT("Death_Staff_Ultimate"), BoltBreaks, &RimeOfTheBolt, ESign::Count, FCataclysmDeathSigns::BodyMaterial, nullptr, 0.5f},
		{TEXT("Death_Staff_Ultimate"), EMoment::Crossed, &RimeOfTheStrip, ESign::Count, FCataclysmDeathSigns::BodyMaterial, nullptr, 0.5f},
	};

	bool IsAMage(const ACataclysmMinion& Minion)
	{
		return Minion.TypeName.Equals(TEXT("SkeletalMage"), ESearchCase::IgnoreCase);
	}
}

TConstArrayView<FCataclysmSkillVisual> CataclysmDeathLookParts::StaffEffects()
{
	return CataclysmSkillVisualsDeathStaffFile::Effects;
}

TConstArrayView<FCataclysmDeathLook> CataclysmDeathLookParts::StaffSigns()
{
	return CataclysmSkillVisualsDeathStaffFile::Signs;
}

void FCataclysmDeathLooks::DressABolt(ACataclysmMinion& Thrower, ACataclysmProjectile& Bolt)
{
	using namespace CataclysmSkillVisualsDeathStaffFile;
	if (IsAMage(Thrower))
	{
		FCataclysmSkillVisuals::BeginFlight(&Thrower, Bolt, BoneChoir, Death);
	}
}

bool FCataclysmDeathLooks::BreaksABolt(const ACataclysmMinion& Thrower)
{
	using namespace CataclysmSkillVisualsDeathStaffFile;
	return IsAMage(Thrower) && FCataclysmSkillVisuals::HasFor(BoneChoir, BoltBreaks);
}

void FCataclysmDeathLooks::ShowABoltBreak(const ACataclysmMinion& Thrower, const AActor& Struck, const FVector& Flew)
{
	using namespace CataclysmSkillVisualsDeathStaffFile;
	if (IsAMage(Thrower))
	{
		FCataclysmVisualPlace Place;
		Place.At = Struck.GetActorLocation();
		Place.Toward = Place.At + Flew.GetSafeNormal2D() * 100.0;
		Place.Body = &Struck;
		FCataclysmSkillVisuals::Play(&Thrower, BoneChoir, BoltBreaks, Death, Place);
	}
}
