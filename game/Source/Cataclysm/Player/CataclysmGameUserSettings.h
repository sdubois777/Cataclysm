// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameUserSettings.h"
#include "CataclysmGameUserSettings.generated.h"

/** The three volumes the pause screen sets. Which sounds each one turns down: `FCataclysmSoundBuses::ApplyVolumes`. */
enum class ECataclysmVolume : uint8
{
	Master,
	Combat,
	Voices
};

/**
 * The game's settings for this machine, in `GameUserSettings.ini` beside the engine's own (resolution, window mode).
 * PER MACHINE AND NOT PER CHARACTER: an interface size suits a screen, and every character is played on the same one.
 * The engine makes this class through `[/Script/Engine.Engine] GameUserSettingsClassName` in `DefaultEngine.ini`.
 *
 * IT HOLDS THE THREE SOUND VOLUMES (`ECataclysmVolume`, 2026-12-21), 0% to 100% in steps of 10, default 100%, AND THE
 * INTERFACE SIZE: how much larger or smaller than the resolution rule the whole interface is
 * drawn, the canvas HUD and every screen. Six steps, 80% to 150%, default 100%. The steps are a judgement: Last Epoch
 * offers presets rather than a free slider, and a pause-screen row of two buttons is the smallest interface that
 * works. 150% is there because the owner's screen is 2560x1080, wide enough for a larger bar, and the resolution rule
 * gives it exactly 1.0. Ruled by the coordinating session, 2026-12-16; `docs/DECISIONS.md`.
 */
UCLASS()
class CATACLYSM_API UCataclysmGameUserSettings : public UGameUserSettings
{
	GENERATED_BODY()

public:
	/** The Interface size steps, in percent, smallest first. */
	static TConstArrayView<int32> InterfaceSizeSteps();

	static constexpr int32 DefaultInterfaceSizePercent = 100;

	/** The engine's settings object, when it is this class; null when the engine was given another one. */
	static UCataclysmGameUserSettings* Get();

	int32 GetInterfaceSizePercent() const { return InterfaceSizePercent; }

	/** Sets the Interface size to the step nearest `Percent`, the smaller one on a tie. Returns the step set. */
	int32 SetInterfaceSizePercent(int32 Percent);

	/**
	 * Moves the Interface size one step: up for a positive `Direction`, down for a negative one. STOPS AT EACH END
	 * rather than wrapping, so pressing Larger at 150% leaves it at 150%. Returns the step it is at afterwards.
	 */
	int32 StepInterfaceSize(int32 Direction);

	/** Hands the Interface size to the engine's interface scale (`UCataclysmHudScale::SetPlayerScale`). */
	void ApplyInterfaceSize() const;

	/** Writes the settings to `GameUserSettings.ini`, or calls `SaveHookForTests` when it is set. */
	void SaveInterfaceSize();

	/** A volume in percent, 0 to 100. */
	int32 GetVolumePercent(ECataclysmVolume Volume) const;

	/** Moves a volume one step of 10: up for a positive `Direction`, down for a negative one, stopping at 0 and 100.
	 *  Returns the percent it is at afterwards. */
	int32 StepVolume(ECataclysmVolume Volume, int32 Direction);

	/** Writes the settings to the file, as `SaveInterfaceSize` does: they are one file. */
	void SaveVolumes() { SaveInterfaceSize(); }

	/** Called instead of writing the file when set: a test must not write the editor's own settings. */
	static TFunction<void()> SaveHookForTests;

	//~ UGameUserSettings
	virtual void SetToDefaults() override;
	//~ End UGameUserSettings

private:
	/** The Interface size in percent; one of `InterfaceSizeSteps`. */
	UPROPERTY(config)
	int32 InterfaceSizePercent = DefaultInterfaceSizePercent;

	/** The volumes in percent. Read through `GetVolumePercent`, which holds a hand-edited figure to 0 to 100. */
	UPROPERTY(config)
	int32 MasterVolumePercent = 100;
	UPROPERTY(config)
	int32 CombatVolumePercent = 100;
	UPROPERTY(config)
	int32 VoicesVolumePercent = 100;
};
