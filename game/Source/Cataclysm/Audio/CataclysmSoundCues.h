// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"

/**
 * The six buses of `docs/Audio_Design_Plan.md` section 2, in its priority order, first to last. `Master` holds all six.
 * Each is one engine sound class, made by `FCataclysmSoundBuses`.
 */
enum class ECataclysmSoundBus : uint8
{
	Telegraph,
	PlayerState,
	Combat,
	Voice,
	World,
	Music,
	Count
};

/** One sound the game can ask for: a row of the table in CataclysmSoundCues.cpp. */
struct FCataclysmSoundCue
{
	/** What the game and `Cataclysm.PlaySound` call it. */
	const TCHAR* Name;

	ECataclysmSoundBus Bus;

	/** The start every file of this cue shares, folder included. */
	const TCHAR* Prefix;

	/** What each file has after the prefix, separated by spaces. One is picked at random each time. */
	const TCHAR* Files;

	/** The longest of the files, in seconds. Measured. ON `Telegraph`, how long it plays: the file is faded out over this
	 *  time, because its end is too quiet to hear and would go on lowering the other sounds. */
	float Seconds;

	/** The loudest tenth of a second in any of the files, in decibels below full scale. Measured. */
	float LoudestDb;

	/** Louder (above nought) or quieter (below) than the bus's own level, in decibels. THE FIGURE TO CHANGE when the
	 *  owner says that a sound is too loud or too quiet. */
	float AdjustDb;

	/** The least time between two starts of this cue, in seconds. */
	float GapSeconds;

	/** Every file's package path. */
	TArray<FString> PackagePaths() const;

	/**
	 * What to multiply the sound by, so that every cue of a bus is about as loud as the next whatever its files were
	 * recorded at: from `LoudestDb` to the bus's level (`FCataclysmSoundCues::BusLevelDb`), plus `AdjustDb`.
	 */
	float Volume() const;
};

/** THE ONE TABLE OF SOUNDS, and what is read from it. */
struct CATACLYSM_API FCataclysmSoundCues
{
	static const TCHAR* Hit;
	static const TCHAR* SwingLight;
	static const TCHAR* SwingHeavy;
	static const TCHAR* Shot;
	static const TCHAR* SpellCast;
	static const TCHAR* LowHealth;
	static const TCHAR* GroundMarker;
	static const TCHAR* QuickCast;

	static TConstArrayView<FCataclysmSoundCue> All();

	/** The cue of this name, whatever the case; null when there is none. */
	static const FCataclysmSoundCue* Find(FName Name);

	/** How loud the loudest tenth of a second of a cue on this bus is played, in decibels below full scale. */
	static float BusLevelDb(ECataclysmSoundBus Bus);

	static const TCHAR* BusName(ECataclysmSoundBus Bus);

	/**
	 * The voice of the creature whose body mesh has this path, or null. A VOICE BELONGS TO THE ART PACK THE BODY COMES
	 * FROM, so a creature that wears another body speaks with that body's voice, and one whose pack has no voice, or
	 * whose pack is missing and which therefore has no mesh, is silent. A body of our own comes from no pack: it speaks
	 * with the voice that a small table in the .cpp gives its folder, and without a row there it is silent.
	 */
	static const FCataclysmSoundCue* VoiceFor(const FString& BodyMeshPath, bool bDeath);

	/**
	 * What a skill of the player's sounds like as it is used, by the skill's own tags: a melee attack is a swing, heavy
	 * with a greatsword, a greataxe or a warhammer and light with anything else; a projectile that is no spell is a shot;
	 * and everything else is a cast. `HeldWeapon` is asked only for a skill whose tags name no weapon, which is the basic
	 * attack. BY THE WEAPON AND NOT BY THE SLOT: a dagger's Heavy skill is used three times a second.
	 */
	static const FCataclysmSoundCue* UseOf(const FGameplayTagContainer& SkillTags, const FString& HeldWeapon);

	/** Every package path in the table, each once. The cooker is given this list (CataclysmEditor.cpp). */
	static TArray<FString> AllPackagePaths();
};

/** Decides whether a cue may start now: how often one cue repeats, and how many of one bus sound at once. */
struct CATACLYSM_API FCataclysmSoundLimiter
{
	/** What came of a start that was allowed. */
	struct FStarted
	{
		/** Names this start, for the caller to keep beside what it plays. Never nought. */
		uint32 Id = 0;

		/** The start whose sound must be stopped to make room, or nought. */
		uint32 Stop = 0;
	};

	/** The most sounds of one bus at once. */
	static int32 MostAtOnce(ECataclysmSoundBus Bus);

	/**
	 * Whether the cue may start at `Now`, in seconds. Yes also records that it did.
	 *
	 * ON `Combat` A FULL BUS REFUSES NOTHING: the oldest sound of the same cue gives its place up, or the oldest of the bus
	 * when there is none, and `Out->Stop` names it. Until 2026-12-22 the new one was refused, and by a replay of
	 * the owner's log of that day 22% of the moments in which a blow landed had no sound. The other buses refuse, as before: a voice cut
	 * off in the middle is worse than one that is missing.
	 */
	bool TryStart(const FCataclysmSoundCue& Cue, double Now, FStarted* Out = nullptr);

	/** The cue was stopped at `Now`: its place is free, and it may start again after `Seconds` whatever its gap. */
	void Stopped(const FCataclysmSoundCue& Cue, double Now, double Seconds);

	void Reset();

private:
	struct FPlaying
	{
		const FCataclysmSoundCue* Cue;
		double EndsAt;
		uint32 Id;
	};

	TMap<const FCataclysmSoundCue*, double> LastStart;
	TArray<FPlaying> Playing;
	uint32 LastId = 0;
};
