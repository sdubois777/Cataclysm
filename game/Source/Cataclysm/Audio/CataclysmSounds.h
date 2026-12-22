// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Audio/CataclysmSoundCues.h"
#include "Subsystems/WorldSubsystem.h"
#include "Templates/Function.h"
#include "CataclysmSounds.generated.h"

class UAudioComponent;
class UCataclysmGameUserSettings;
class USoundAttenuation;
class USoundBase;
class USoundClass;
class USoundMix;
struct FCataclysmDeathNotice;
struct FCataclysmHitNotice;
struct FCataclysmSkillUsedNotice;
struct FCataclysmWarningNotice;
struct FStreamableHandle;

/**
 * The buses as the engine's own sound classes: Master, and the six of `ECataclysmSoundBus` under it, so the engine
 * multiplies each one's volume by Master's. MADE IN C++, WITH NO ASSET, as the pause screen is: they hold seven volumes.
 * Made once, on first use, and kept until the program ends.
 *
 * WHILE A TELEGRAPH SOUNDS, EVERY OTHER BUS IS TURNED DOWN to `DuckedTo` (`docs/Audio_Design_Plan.md` section 2), by the
 * engine's own passive sound mix on the Telegraph class.
 */
struct CATACLYSM_API FCataclysmSoundBuses
{
	static USoundClass* Master();
	static USoundClass* ClassOf(ECataclysmSoundBus Bus);

	/** What the other buses are multiplied by while a telegraph sounds: half, which is 6 dB down. A judgement. */
	static constexpr float DuckedTo = 0.5f;

	/** The mix that turns them down. */
	static USoundMix* Ducking();

	/** Tells every audio device about the classes. A device that has not been told plays them all at full volume. */
	static void Register();

	/**
	 * Sets the volumes from the pause screen's three rows. TELEGRAPH AND PLAYERSTATE FOLLOW MASTER ALONE: they are the
	 * warnings, and a player who turns the fight down must still hear them.
	 */
	static void ApplyVolumes(const UCataclysmGameUserSettings& Settings);
};

/**
 * THE ONE CLASS THAT LISTENS TO THE GAME AND PLAYS ITS SOUNDS. Issue #2817; `docs/Audio_Design_Plan.md`. It hears hits,
 * deaths and abilities from `UCataclysmCombatEvents`, and looks at the player's health ten times a second. No ability and
 * no creature knows that it exists.
 *
 * WHAT IT COSTS A FRAME. Nothing is loaded while a fight runs: every file in the table is asked for in the background
 * when the level begins, and a sound whose file is not there yet is skipped. The start of each file's sound data is kept in
 * memory too, so the first play of a file does not wait for the disk. `FCataclysmSoundLimiter` allows only a few sounds of
 * one bus at once, so a fight's size does not change how many are played.
 *
 * IT DOES NOT START BY ITSELF WHILE AUTOMATION TESTS RUN (`ShouldListen`), so no other test's world gains a listener. A
 * test of it calls `StartListening`.
 */
UCLASS()
class CATACLYSM_API UCataclysmSounds : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	/** How often the player's health is looked at, in seconds. */
	static constexpr float HealthCheckSeconds = 0.1f;

	/** Full volume up to this far from the listener, which is the camera, 8 m from the player; silent `FalloffCm` past it. */
	static constexpr float FullVolumeCm = 1400.0f;
	static constexpr float FalloffCm = 2600.0f;

	/** A sound further from the player than this is not asked for, so it takes no place from one that can be heard. */
	static constexpr float EarshotCm = 3500.0f;

	/** How much a combat or voice cue's pitch varies, either way, so that a repeated file is not the same sound. */
	static constexpr float PitchVariation = 0.06f;

	/** How long a combat sound takes to fade when a newer one takes its place, in seconds: long enough not to click. */
	static constexpr float MakeRoomFadeSeconds = 0.03f;

	/** How long the low-health warning takes to fade when health is back over the line, in seconds. */
	static constexpr float WarningFadeSeconds = 0.3f;

	/** After it has been stopped, how soon it may begin again: health that hovers at the line does not restart it over
	 *  and over, and a second fall soon after a potion is still warned of. In seconds. */
	static constexpr float WarningRestartSeconds = 1.0f;

	static UCataclysmSounds* In(const UWorld* World);

	/** Whether a world's sounds start by themselves: in a game world that has an audio device, and not in tests. */
	static bool ShouldListen(bool bGameWorld, bool bHasAudioDevice, bool bAutomationTesting);

	/** Listens to the world's combat events and to the player's health. A second call does nothing. */
	void StartListening();
	bool IsListening() const { return bListening; }

	/**
	 * Asks for a cue at a place, or flat when `Where` is null. False, and nothing played, when the place is out of
	 * earshot or `FCataclysmSoundLimiter` refuses.
	 */
	bool Ask(const FCataclysmSoundCue& Cue, const FVector* Where);

	/**
	 * Plays one of the cue's files now, whatever the limiter would say. `FileIndex` counts from 0; below 0 picks one at
	 * random. Null when the file is not loaded, is not on this machine, or there is no audio device. `bByHand` is the
	 * console command's: the file is loaded now if it must be, and is heard while the game is paused.
	 */
	UAudioComponent* Play(const FCataclysmSoundCue& Cue, const FVector* Where, int32 FileIndex = INDEX_NONE,
						  bool bByHand = false);

	/** Starts, repeats or stops the low-health warning for this much health. What the tick calls. */
	void NoteHealth(float Health, float MaxHealth);

	/** Called instead of playing when set, with every cue that was asked for and allowed. For tests. */
	TFunction<void(const FCataclysmSoundCue& Cue, const FVector* Where)> PlayHookForTests;

	//~ UWorldSubsystem
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;
	virtual void Deinitialize() override;
	//~ FTickableGameObject
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;
	virtual bool IsTickable() const override { return bListening; }

private:
	void OnHit(const FCataclysmHitNotice& Notice);
	void OnDeath(const FCataclysmDeathNotice& Notice);
	void OnSkillUsed(const FCataclysmSkillUsedNotice& Notice);

	void OnWarning(const FCataclysmWarningNotice& Notice);
	void OnCreatureBeginsAttack(const AActor* Creature);

	/** Asks for the voice of this creature, if its body has one. */
	void AskForVoice(const AActor* Creature, const FVector& Where, bool bDeath);

	/** Asks for every file in the table that is on this machine, in the background. */
	void LoadInTheBackground();

	/** They are here: keeps the start of each one's sound data in memory, so that its first play is no later than others. */
	void KeepTheirFirstMoments();

	/** The body the player at this machine controls, or null. */
	const AActor* PlayersBody() const;

	FCataclysmSoundLimiter Limiter;
	bool bListening = false;
	float SinceHealthCheck = 0.0f;

	/** Keeps the loaded files in memory for as long as the level runs. */
	TSharedPtr<FStreamableHandle> Loaded;

	UPROPERTY(Transient)
	TObjectPtr<USoundAttenuation> Attenuation = nullptr;

	/** The combat sounds now playing, by the limiter's number for each, so that the oldest can make room. */
	TMap<uint32, TWeakObjectPtr<UAudioComponent>> CombatPlaying;

	/** Whether the player has been warned and has been low ever since. */
	bool bWarned = false;

	/** The low-health warning now playing, so that it can be stopped. */
	TWeakObjectPtr<UAudioComponent> Warning;
};
