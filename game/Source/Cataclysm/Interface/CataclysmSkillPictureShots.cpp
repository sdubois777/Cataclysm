// Copyright Stephen Dubois. All Rights Reserved.

#include "CoreMinimal.h"

#if !UE_BUILD_SHIPPING

#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmReadyAssets.h"
#include "AbilitySystem/CataclysmSkillSlots.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "AbilitySystem/CataclysmWeaponSkills.h"
#include "AbilitySystemGlobals.h"
#include "Cataclysm.h"
#include "Character/CataclysmPlayerCharacter.h"
// Real-time steps, which run while the skills page pauses the game.
#include "Containers/Ticker.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformMisc.h"
#include "Interface/CataclysmChoiceButton.h"
#include "Interface/CataclysmSkillBar.h"
#include "Items/CataclysmItem.h"
#include "Misc/OutputDevice.h"
#include "Misc/Paths.h"
#include "ProfilingDebugging/CsvProfiler.h"
#include "Player/CataclysmGameUserSettings.h"
#include "Player/CataclysmPlayerController.h"
#include "Player/CataclysmPlayerState.h"
#include "UObject/UObjectIterator.h"
#include "UnrealClient.h"

/**
 * `Cataclysm.SkillPictureShots <folder> <damage type>_<weapon type>`: DEVELOPMENT ONLY, never in a shipped build. 2026-12-24:
 * photographs the skill bar and the skills page with nobody at the keyboard, and quits the game. It puts that weapon into the
 * hand, then captures the whole screen at the interface sizes 100% and 150%: the bar with every skill ready, the same with the
 * weapon's aura switched on, the skills page, the bar without mana, and the bar with every skill locked. The files are
 * `<what>_<size>.png` in the folder, and beside the first two `<what>_<size>.csv`, what 100 frames of each cost.
 *
 * EACH CAPTURE WRITES A "SKILL PICTURE SHOT" LINE with what the bar's own reading said in that frame: how many boxes hold a
 * skill, how many of their pictures are there, how many are locked, how many cannot be paid and how many auras are on. So a capture can be checked
 * against what the code says it shows. It has no automated test: it is a camera, and its captures are its check. IT CHANGES
 * THE CHARACTER, so use it in `L_Sandbox`, which saves nothing. The interface size is not written to the settings file.
 */
namespace CataclysmSkillPictureShots
{
	/** Real seconds: until the first capture, for the weapon's files and the shaders; between two; from a change to its capture. */
	constexpr float Before = 20.0f;
	constexpr float Between = 6.0f;
	constexpr float Settling = 2.5f;

	enum class EWhat : uint8
	{
		Ready,
		AuraOn,
		Page,
		NoMana,
		Locked
	};

	const TCHAR* Name(EWhat What)
	{
		switch (What)
		{
		case EWhat::Ready: return TEXT("bar_ready");
		case EWhat::AuraOn: return TEXT("bar_aura_on");
		case EWhat::Page: return TEXT("page");
		case EWhat::NoMana: return TEXT("bar_no_mana");
		default: return TEXT("bar_locked");
		}
	}

	void After(float Seconds, TFunction<void()> Step)
	{
		FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([Step](float)
		{
			Step();
			return false;
		}), Seconds);
	}

	ACataclysmPlayerController* ControllerIn(const TWeakObjectPtr<UWorld>& World)
	{
		return World.IsValid() ? Cast<ACataclysmPlayerController>(World->GetFirstPlayerController()) : nullptr;
	}

	UCataclysmAbilitySystemComponent* AbilitiesIn(const TWeakObjectPtr<UWorld>& World)
	{
		const ACataclysmPlayerController* Controller = ControllerIn(World);
		return Cast<UCataclysmAbilitySystemComponent>(
			UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Controller ? Controller->GetPawn() : nullptr));
	}

	/** One lock on every skill, as a drawback's or a dungeon rule's. It replaces every other stat, so it comes last. */
	void LockEverySkill(UCataclysmAbilitySystemComponent& Abilities)
	{
		FCataclysmStatModifier Lock;
		Lock.Bucket = ECataclysmStatBucket::Flat;
		Lock.Source = ECataclysmModifierSource::Enchantment;
		Lock.Value = 1.0f;
		FCataclysmStatInputs Inputs;
		Inputs.Base = 0.0f;
		Inputs.Modifiers.Add(Lock);
		TMap<FName, FCataclysmStatInputs> Stats;
		Stats.Add(FName(UCataclysmSkillSlots::LockedStat), Inputs);
		Abilities.SetStatInputs(MoveTemp(Stats));
	}

	/** A press of the Aura key, as the key makes it. */
	void PressTheAura(UCataclysmAbilitySystemComponent& Abilities)
	{
		const FGameplayTag Key = CataclysmAbilitySlots::Tag(ECataclysmAbilitySlot::Aura);
		Abilities.AbilityInputTagPressed(Key);
		Abilities.ProcessAbilityInput();
		Abilities.AbilityInputTagReleased(Key);
	}

	void SetSize(int32 Percent)
	{
		if (UCataclysmGameUserSettings* Settings = UCataclysmGameUserSettings::Get())
		{
			Settings->SetInterfaceSizePercent(Percent);
			Settings->ApplyInterfaceSize();
		}
	}

	bool IsHere(const FString& Path)
	{
		return !Path.IsEmpty() && FCataclysmReadyAssets::Get<UTexture2D>(*Path) != nullptr;
	}

	void Capture(const TWeakObjectPtr<UWorld>& World, const FString& Folder, EWhat What, int32 Percent)
	{
		ACataclysmPlayerController* Controller = ControllerIn(World);
		UCataclysmAbilitySystemComponent* Abilities = AbilitiesIn(World);
		if (!Controller || !Abilities)
		{
			UE_LOG(LogCataclysm, Error, TEXT("SKILL PICTURE SHOT %s %d: there is no player"), Name(What), Percent);
			return;
		}
		// IN THE FRAME OF THE CAPTURE, because mana comes back by itself.
		Abilities->SetNumericAttributeBase(
			UCataclysmVitalAttributeSet::GetManaAttribute(),
			What == EWhat::NoMana ? 0.0f
								  : Abilities->GetNumericAttribute(UCataclysmVitalAttributeSet::GetMaxManaAttribute()));

		int32 Skills = 0;
		int32 Pictures = 0;
		int32 Locked = 0;
		int32 Unpaid = 0;
		int32 AurasOn = 0;
		for (const FCataclysmSkillBarSlot& Box : UCataclysmSkillBar::Read(Controller->GetPawn(), /*bWithThePopupsFacts=*/false))
		{
			Skills += Box.bFilled ? 1 : 0;
			Pictures += IsHere(Box.PicturePath) ? 1 : 0;
			Locked += Box.bLocked ? 1 : 0;
			Unpaid += Box.bFilled && !Box.bAffordable ? 1 : 0;
			AurasOn += Box.bAuraOn ? 1 : 0;
		}
		int32 Buttons = 0;
		int32 ButtonPictures = 0;
		for (TObjectIterator<UCataclysmChoiceButton> It; It; ++It)
		{
			if (It->GetWorld() == World.Get() && !It->GetPicture().IsEmpty())
			{
				++Buttons;
				ButtonPictures += IsHere(It->GetPicture()) ? 1 : 0;
			}
		}
		FScreenshotRequest::RequestScreenshot(Folder / FString::Printf(TEXT("%s_%d.png"), Name(What), Percent),
											  /*bInShowUI=*/true, /*bAddFilenameSuffix=*/false);
		UE_LOG(LogCataclysm, Log,
			   TEXT("SKILL PICTURE SHOT %s %d: %d skills on the bar, %d with their picture, %d locked, %d not to be paid; "
					"%d buttons that ask for a picture, %d have it; %d auras on"),
			   Name(What), Percent, Skills, Pictures, Locked, Unpaid, Buttons, ButtonPictures, AurasOn);
#if CSV_PROFILER
		// WHAT THE BAR COSTS WITH AND WITHOUT AN AURA'S BORDER, half a second later, when the picture is written.
		if (What == EWhat::Ready || What == EWhat::AuraOn)
		{
			const FString File = FString::Printf(TEXT("%s_%d.csv"), Name(What), Percent);
			After(0.5f, [Folder, File]() { FCsvProfiler::Get()->BeginCapture(/*InNumFramesToCapture=*/100, Folder, File); });
		}
#endif
	}

	/** Puts the weapon into the hand. False, with a line in the log, when it cannot. */
	bool TakeWeapon(const TWeakObjectPtr<UWorld>& World, const FString& Damage, const FString& Weapon)
	{
		const ACataclysmPlayerController* Controller = ControllerIn(World);
		ACataclysmPlayerState* State = Controller ? Controller->GetPlayerState<ACataclysmPlayerState>() : nullptr;
		ACataclysmPlayerCharacter* Player = Controller ? Cast<ACataclysmPlayerCharacter>(Controller->GetPawn()) : nullptr;
		FString Refused = TEXT("there is no player character");
		if (State && Player
			&& State->ChooseAtCreation(UCataclysmWeaponSkills::LoadGeneratedTable(), UCataclysmItemModifiers::LoadBaseTable(),
									   FName(*Weapon), FName(*Damage), Refused)
			&& Player->ApplyCreationChoice())
		{
			return true;
		}
		UE_LOG(LogCataclysm, Error, TEXT("SKILL PICTURE SHOTS: %s %s was refused: %s"), *Damage, *Weapon, *Refused);
		return false;
	}

	void Begin(const TArray<FString>& Args, UWorld* InWorld, FOutputDevice& Ar)
	{
		const TWeakObjectPtr<UWorld> World(InWorld);
		FString Damage;
		FString Weapon;
		if (!InWorld || Args.Num() != 2 || !Args[1].Split(TEXT("_"), &Damage, &Weapon))
		{
			Ar.Log(TEXT("Cataclysm.SkillPictureShots <folder> <damage type>_<weapon type>. Nothing was set."));
			return;
		}
		// TWO SECONDS LATER, because the command line's commands run before the level's first frames.
		After(2.0f, [World, Damage, Weapon]()
		{
			if (!TakeWeapon(World, Damage, Weapon))
			{
				FPlatformMisc::RequestExit(/*Force=*/false);
			}
		});

		const FString Folder = Args[0];
		float At = Before;
		for (const EWhat What : { EWhat::Ready, EWhat::AuraOn, EWhat::Page, EWhat::NoMana, EWhat::Locked })
		{
			for (const int32 Percent : { 100, 150 })
			{
				After(At, [World, What, Percent]()
				{
					SetSize(Percent);
					ACataclysmPlayerController* Controller = ControllerIn(World);
					// THE PAGE OPENS BEFORE ITS FIRST CAPTURE AND CLOSES BEFORE THE ONE AFTER ITS LAST.
					if (Controller && Percent == 100 && (What == EWhat::Page || What == EWhat::NoMana))
					{
						Controller->ToggleSkillAssignment();
					}
					UCataclysmAbilitySystemComponent* Abilities = AbilitiesIn(World);
					// ON BEFORE ITS FIRST CAPTURE AND OFF AGAIN AFTER ITS LAST.
					if (Abilities && Percent == 100 && (What == EWhat::AuraOn || What == EWhat::Page))
					{
						PressTheAura(*Abilities);
					}
					if (Abilities && What == EWhat::Locked)
					{
						LockEverySkill(*Abilities);
					}
				});
				After(At + Settling, [World, Folder, What, Percent]() { Capture(World, Folder, What, Percent); });
				At += Between;
			}
		}
		After(At, []()
		{
			UE_LOG(LogCataclysm, Log, TEXT("SKILL PICTURE SHOTS: done"));
			FPlatformMisc::RequestExit(/*Force=*/false);
		});
	}
}

static FAutoConsoleCommandWithWorldArgsAndOutputDevice GCataclysmSkillPictureShotsCommand(
	TEXT("Cataclysm.SkillPictureShots"),
	TEXT("DEVELOPMENT ONLY. Capture the skill bar (ready, with an aura on, without mana, locked) and the skills page at the interface sizes "
		 "100% and 150%, then quit: Cataclysm.SkillPictureShots <folder> Demonic_Dagger."),
	FConsoleCommandWithWorldArgsAndOutputDeviceDelegate::CreateStatic(&CataclysmSkillPictureShots::Begin));

#endif // !UE_BUILD_SHIPPING
