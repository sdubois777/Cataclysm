// Copyright Stephen Dubois. All Rights Reserved.

#include "Audio/CataclysmSoundCues.h"
#include "AbilitySystem/CataclysmDamageCalculation.h"

const TCHAR* FCataclysmSoundCues::Hit = TEXT("Combat_Hit");
const TCHAR* FCataclysmSoundCues::SwingLight = TEXT("Combat_SwingLight");
const TCHAR* FCataclysmSoundCues::SwingHeavy = TEXT("Combat_SwingHeavy");
const TCHAR* FCataclysmSoundCues::Shot = TEXT("Combat_Shot");
const TCHAR* FCataclysmSoundCues::SpellCast = TEXT("Combat_Cast");
const TCHAR* FCataclysmSoundCues::LowHealth = TEXT("Player_LowHealth");
const TCHAR* FCataclysmSoundCues::GroundMarker = TEXT("Telegraph_GroundMarker");
const TCHAR* FCataclysmSoundCues::QuickCast = TEXT("Telegraph_QuickCast");

/**
 * THE TABLE. To change a sound, change its row: nothing else names a file. NOBODY HAS LISTENED TO THESE; they were
 * chosen by name, length and loudness, and the owner judges them with `Cataclysm.PlaySound <name>`.
 *
 * WRITTEN SO THAT tools/package_game.py CAN READ IT: name, bus, prefix, files, in that order, each written out here and
 * not as a constant. Every file named here is put in the package by CataclysmEditor.cpp, so a new row needs no line in
 * DefaultGame.ini.
 *
 * Columns: name, bus, prefix, files, seconds, loudest dB, adjust dB, gap seconds. See `FCataclysmSoundCue`.
 */
static const FCataclysmSoundCue GCataclysmSoundTable[] = {
	// A blow of the player's lands. Loudest within 0.01 s of its start. Blows less than 0.05 s apart are one moment.
	// THIS, THE SWINGS, THE SHOT AND THE CAST ARE THIS PROJECT'S OWN: tools/generate_sounds.py makes them.
	{TEXT("Combat_Hit"), ECataclysmSoundBus::Combat,
	 TEXT("/Game/Sounds/SFX_Hit_"), TEXT("01 02 03 04"),
	 0.22f, -16.1f, 0.0f, 0.05f},

	// The player uses a skill, whether it hits anything or not. Each at once, and with no least time between two, so that
	// every use is heard. 8 dB under the blow that follows, which comes within 0.16 s. Which one: `FCataclysmSoundCues::UseOf`.
	{TEXT("Combat_SwingLight"), ECataclysmSoundBus::Combat,
	 TEXT("/Game/Sounds/SFX_SwingLight_"), TEXT("01 02 03 04"),
	 0.24f, -13.9f, -8.0f, 0.0f},
	{TEXT("Combat_SwingHeavy"), ECataclysmSoundBus::Combat,
	 TEXT("/Game/Sounds/SFX_SwingHeavy_"), TEXT("01 02 03 04"),
	 0.44f, -12.8f, -8.0f, 0.0f},
	{TEXT("Combat_Shot"), ECataclysmSoundBus::Combat,
	 TEXT("/Game/Sounds/SFX_Shot_"), TEXT("01 02 03 04"),
	 0.20f, -15.2f, -8.0f, 0.0f},
	{TEXT("Combat_Cast"), ECataclysmSoundBus::Combat,
	 TEXT("/Game/Sounds/SFX_Cast_"), TEXT("01 02 03 04"),
	 0.36f, -12.1f, -8.0f, 0.0f},

	// The player is below a fifth of health: a hero's own low-health breathing, played again while it lasts.
	{TEXT("Player_LowHealth"), ECataclysmSoundBus::PlayerState,
	 TEXT("/Game/ParagonKwang/Characters/Heroes/Kwang/Sounds/SoundWaves/Kwang_Effort_BreathingLowHealth_"), TEXT("01"),
	 7.47f, -19.2f, 0.0f, 8.0f},

	// An enemy's attack is marked on the ground, as the marker appears. Every marked attack, whatever its damage type.
	{TEXT("Telegraph_GroundMarker"), ECataclysmSoundBus::Telegraph,
	 TEXT("/Game/Vefects/Zap_VFX/Audio/SFX_Vefects_Zap_Medium_"), TEXT("01"),
	 1.2f, -8.9f, 0.0f, 0.4f},

	// An enemy winds up an attack that marked nothing on the ground as it began: a bolt, the Archer's and the Gunner's
	// shots.
	{TEXT("Telegraph_QuickCast"), ECataclysmSoundBus::Telegraph,
	 TEXT("/Game/Vefects/Zap_VFX/Audio/SFX_Vefects_Zap_Small_"), TEXT("01"),
	 1.0f, -9.9f, -4.0f, 0.3f},

	// The creatures' voices: what each hero's pack calls its attack effort and its death.
	{TEXT("Voice_Brute_Attack"), ECataclysmSoundBus::Voice,
	 TEXT("/Game/ParagonRampage/Characters/Heroes/Rampage/Sounds/SoundWaves/Rampage_Effort_Attack_"), TEXT("01 03 04"),
	 1.36f, -13.8f, 0.0f, 1.2f},
	{TEXT("Voice_Brute_Death"), ECataclysmSoundBus::Voice,
	 TEXT("/Game/ParagonRampage/Characters/Heroes/Rampage/Sounds/SoundWaves/Rampage_Effort_Death_"), TEXT("06 07 18"),
	 2.50f, -9.6f, 0.0f, 0.25f},
	{TEXT("Voice_AbyssalWarden_Attack"), ECataclysmSoundBus::Voice,
	 TEXT("/Game/ParagonGrux/Characters/Heroes/Grux/Sounds/SoundWaves/Grux_Effort_Attack_"), TEXT("01 02 03"),
	 1.96f, -14.8f, 0.0f, 1.2f},
	{TEXT("Voice_AbyssalWarden_Death"), ECataclysmSoundBus::Voice,
	 TEXT("/Game/ParagonGrux/Characters/Heroes/Grux/Sounds/SoundWaves/Grux_Effort_Death_"), TEXT("01 02 03"),
	 2.88f, -16.6f, 0.0f, 0.25f},
	{TEXT("Voice_Gatekeeper_Attack"), ECataclysmSoundBus::Voice,
	 TEXT("/Game/ParagonSevarog/Characters/Heroes/Sevarog/Sounds/SoundWaves/Sevarog_Effort_Attack_"), TEXT("01 02 03"),
	 2.51f, -15.6f, 0.0f, 1.2f},
	{TEXT("Voice_Gatekeeper_Death"), ECataclysmSoundBus::Voice,
	 TEXT("/Game/ParagonSevarog/Characters/Heroes/Sevarog/Sounds/SoundWaves/Sevarog_Effort_Death_"), TEXT("01 02 03"),
	 5.16f, -15.9f, 0.0f, 0.25f},
	{TEXT("Voice_Succubus_Attack"), ECataclysmSoundBus::Voice,
	 TEXT("/Game/ParagonCountess/Characters/Heroes/Countess/Sounds/SoundWaves/Countess_Effort_Attack_"),
	 TEXT("01 02 03"), 1.20f, -10.2f, 0.0f, 1.2f},
	{TEXT("Voice_Succubus_Death"), ECataclysmSoundBus::Voice,
	 TEXT("/Game/ParagonCountess/Characters/Heroes/Countess/Sounds/SoundWaves/Countess_Effort_Death_"),
	 TEXT("01 02 03"), 3.20f, -11.3f, 0.0f, 0.25f},
	{TEXT("Voice_Hellhound_Attack"), ECataclysmSoundBus::Voice,
	 TEXT("/Game/ParagonIggyScorch/Audio/Wavs/IggyScorch_Effort_Attack_"), TEXT("010 011 012 013 014"),
	 2.08f, -19.2f, 0.0f, 1.2f},
	{TEXT("Voice_Hellhound_Death"), ECataclysmSoundBus::Voice,
	 TEXT("/Game/ParagonIggyScorch/Audio/Wavs/IggyScorch_Effort_Death_"), TEXT("010 011 012 013 014"),
	 2.52f, -23.5f, 0.0f, 0.25f},
	{TEXT("Voice_Shieldbearer_Attack"), ECataclysmSoundBus::Voice,
	 TEXT("/Game/ParagonTerra/Audio/Wavs/Terra_Effort_Attack_"), TEXT("010 011 012 013 014"),
	 1.93f, -16.9f, 0.0f, 1.2f},
	{TEXT("Voice_Shieldbearer_Death"), ECataclysmSoundBus::Voice,
	 TEXT("/Game/ParagonTerra/Audio/Wavs/Terra_Effort_Death_"), TEXT("010 011 012 013 014"),
	 5.00f, -16.0f, 0.0f, 0.25f},
	{TEXT("Voice_Archer_Attack"), ECataclysmSoundBus::Voice,
	 TEXT("/Game/ParagonSparrow/Audio/Wavs/Sparrow_Effort_Attack_"), TEXT("010 011 012 013 014"),
	 1.66f, -14.3f, 0.0f, 1.2f},
	// Not 013 and 014: they are 4.8 and 7.4 seconds long.
	{TEXT("Voice_Archer_Death"), ECataclysmSoundBus::Voice,
	 TEXT("/Game/ParagonSparrow/Audio/Wavs/Sparrow_Effort_Death_"), TEXT("010 011 012"),
	 3.72f, -17.1f, 0.0f, 0.25f},
	{TEXT("Voice_Legionary_Attack"), ECataclysmSoundBus::Voice,
	 TEXT("/Game/ParagonFengMao/Characters/Heroes/FengMao/Sounds/SoundWaves/FengMao_Effort_Attack_"), TEXT("01 02 03"),
	 1.13f, -15.9f, 0.0f, 1.2f},
	{TEXT("Voice_Legionary_Death"), ECataclysmSoundBus::Voice,
	 TEXT("/Game/ParagonFengMao/Characters/Heroes/FengMao/Sounds/SoundWaves/FengMao_Effort_Death_"),
	 TEXT("01 02 03 04"), 2.85f, -13.4f, 0.0f, 0.25f},
	{TEXT("Voice_Gunner_Attack"), ECataclysmSoundBus::Voice,
	 TEXT("/Game/ParagonMurdock/Characters/Heroes/Murdock/Sounds/SoundWaves/Murdock_Effort_Attack_"),
	 TEXT("01 02 03 04 05 06 07"), 1.38f, -16.6f, 0.0f, 1.2f},
	{TEXT("Voice_Gunner_Death"), ECataclysmSoundBus::Voice,
	 TEXT("/Game/ParagonMurdock/Characters/Heroes/Murdock/Sounds/SoundWaves/Murdock_Effort_Death_"),
	 TEXT("01 02 03 04"), 3.25f, -19.1f, 0.0f, 0.25f},
	{TEXT("Voice_Diver_Attack"), ECataclysmSoundBus::Voice,
	 TEXT("/Game/ParagonSerath/Characters/Heroes/Serath/Sounds/SoundWaves/Serath_Effort_Attack_"), TEXT("01 02 03"),
	 1.68f, -13.0f, 0.0f, 1.2f},
	{TEXT("Voice_Diver_Death"), ECataclysmSoundBus::Voice,
	 TEXT("/Game/ParagonSerath/Characters/Heroes/Serath/Sounds/SoundWaves/Serath_Effort_Death_"), TEXT("01 02 03"),
	 1.89f, -12.7f, 0.0f, 0.25f},
	{TEXT("Voice_Centurion_Attack"), ECataclysmSoundBus::Voice,
	 TEXT("/Game/ParagonKwang/Characters/Heroes/Kwang/Sounds/SoundWaves/Kwang_Effort_Attack_"), TEXT("01 02 03"),
	 1.32f, -13.4f, 0.0f, 1.2f},
	{TEXT("Voice_Centurion_Death"), ECataclysmSoundBus::Voice,
	 TEXT("/Game/ParagonKwang/Characters/Heroes/Kwang/Sounds/SoundWaves/Kwang_Effort_Death_"), TEXT("01 02 03"),
	 3.19f, -12.1f, 0.0f, 0.25f},
	{TEXT("Voice_Warlord_Attack"), ECataclysmSoundBus::Voice,
	 TEXT("/Game/ParagonGreystone/Audio/Wavs/Greystone_Effort_Attack_"), TEXT("010 011 012 013 014"),
	 2.16f, -18.4f, 0.0f, 1.2f},
	{TEXT("Voice_Warlord_Death"), ECataclysmSoundBus::Voice,
	 TEXT("/Game/ParagonGreystone/Audio/Wavs/Greystone_Effort_Death_"), TEXT("010 011 012 013"),
	 4.27f, -17.6f, 0.0f, 0.25f},
};

TArray<FString> FCataclysmSoundCue::PackagePaths() const
{
	TArray<FString> Endings;
	FString(Files).ParseIntoArrayWS(Endings);
	TArray<FString> Paths;
	for (const FString& Ending : Endings)
	{
		Paths.Add(FString(Prefix) + Ending);
	}
	return Paths;
}

float FCataclysmSoundCue::Volume() const
{
	return FMath::Pow(10.0f, (FCataclysmSoundCues::BusLevelDb(Bus) + AdjustDb - LoudestDb) / 20.0f);
}

TConstArrayView<FCataclysmSoundCue> FCataclysmSoundCues::All()
{
	return GCataclysmSoundTable;
}

const FCataclysmSoundCue* FCataclysmSoundCues::Find(const FName Name)
{
	return All().FindByPredicate([Name](const FCataclysmSoundCue& Cue) { return Name == FName(Cue.Name); });
}

float FCataclysmSoundCues::BusLevelDb(const ECataclysmSoundBus Bus)
{
	// A LOOK, AND A JUDGEMENT: the two buses the player must hear are 4 dB over the rest.
	return Bus == ECataclysmSoundBus::Telegraph || Bus == ECataclysmSoundBus::PlayerState ? -16.0f : -20.0f;
}

const TCHAR* FCataclysmSoundCues::BusName(const ECataclysmSoundBus Bus)
{
	switch (Bus)
	{
	case ECataclysmSoundBus::Telegraph: return TEXT("Telegraph");
	case ECataclysmSoundBus::PlayerState: return TEXT("PlayerState");
	case ECataclysmSoundBus::Combat: return TEXT("Combat");
	case ECataclysmSoundBus::Voice: return TEXT("Voice");
	case ECataclysmSoundBus::World: return TEXT("World");
	case ECataclysmSoundBus::Music: return TEXT("Music");
	default: return TEXT("None");
	}
}

namespace
{
	/** A folder of bodies of our own, and whose two voices of the table above those bodies speak with. */
	struct FCataclysmOwnBodyVoice
	{
		const TCHAR* Folder;
		const TCHAR* Speaker;
	};

	/** A BODY OF OUR OWN COMES FROM NO PACK, so which voice it has is written here: one row for each folder. */
	constexpr FCataclysmOwnBodyVoice GOwnBodyVoices[] = {
		{TEXT("/Game/Models/Hellhound/"), TEXT("Hellhound")},
	};
}

const FCataclysmSoundCue* FCataclysmSoundCues::VoiceFor(const FString& BodyMeshPath, const bool bDeath)
{
	for (const FCataclysmOwnBodyVoice& Own : GOwnBodyVoices)
	{
		if (BodyMeshPath.StartsWith(Own.Folder))
		{
			return Find(FName(FString::Printf(TEXT("Voice_%s_%s"), Own.Speaker, bDeath ? TEXT("Death") : TEXT("Attack"))));
		}
	}
	// "/Game/<pack>/": the first two parts of the path.
	int32 End = INDEX_NONE;
	int32 Slashes = 0;
	for (int32 At = 0; At < BodyMeshPath.Len() && End == INDEX_NONE; ++At)
	{
		if (BodyMeshPath[At] == TEXT('/') && ++Slashes == 3)
		{
			End = At + 1;
		}
	}
	if (End == INDEX_NONE)
	{
		return nullptr;
	}
	const FString Pack = BodyMeshPath.Left(End);
	const TCHAR* Ending = bDeath ? TEXT("_Death") : TEXT("_Attack");
	return All().FindByPredicate(
		[&Pack, Ending](const FCataclysmSoundCue& Cue)
		{
			return Cue.Bus == ECataclysmSoundBus::Voice && FString(Cue.Name).EndsWith(Ending)
				&& FString(Cue.Prefix).StartsWith(Pack);
		});
}

const FCataclysmSoundCue* FCataclysmSoundCues::UseOf(const FGameplayTagContainer& SkillTags, const FString& HeldWeapon)
{
	// TWO HANDS ON THE WEAPON, by the last word of its tag. A two-handed crossbow and a staff shoot or cast.
	static const FString Heavy[] = {TEXT("Greatsword"), TEXT("Greataxe"), TEXT("Warhammer")};
	const TCHAR* Name = SpellCast;
	if (SkillTags.HasTag(UCataclysmDamageCalculation::MeleeTag()))
	{
		static const FString WeaponTag = TEXT("Item.Weapon.");
		FString Weapon = HeldWeapon;
		for (const FGameplayTag& Tag : SkillTags)
		{
			if (Tag.ToString().StartsWith(WeaponTag))
			{
				Weapon = Tag.ToString().RightChop(WeaponTag.Len());
			}
		}
		Name = MakeArrayView(Heavy).Contains(Weapon) ? SwingHeavy : SwingLight;
	}
	else if (SkillTags.HasTag(UCataclysmDamageCalculation::ProjectileTag())
		&& !SkillTags.HasTag(FGameplayTag::RequestGameplayTag(TEXT("Type.Spell"), /*ErrorIfNotFound=*/false)))
	{
		Name = Shot;
	}
	return Find(FName(Name));
}

TArray<FString> FCataclysmSoundCues::AllPackagePaths()
{
	TArray<FString> Paths;
	for (const FCataclysmSoundCue& Cue : All())
	{
		for (const FString& Path : Cue.PackagePaths())
		{
			Paths.AddUnique(Path);
		}
	}
	return Paths;
}

int32 FCataclysmSoundLimiter::MostAtOnce(const ECataclysmSoundBus Bus)
{
	switch (Bus)
	{
	case ECataclysmSoundBus::PlayerState:
	case ECataclysmSoundBus::Music:
		return 1;
	case ECataclysmSoundBus::Telegraph:
		// ENOUGH THAT NO WARNING IS EVER REFUSED FOR WANT OF A PLACE: only its own gap holds one back.
		return 8;
	case ECataclysmSoundBus::Combat:
		// SIX: a swing beside a burst of blows. A full bus stops its oldest sound here and refuses none.
		return 6;
	default:
		return 4;
	}
}

bool FCataclysmSoundLimiter::TryStart(const FCataclysmSoundCue& Cue, const double Now, FStarted* Out)
{
	if (const double* Last = LastStart.Find(&Cue); Last && Now - *Last < Cue.GapSeconds)
	{
		return false;
	}
	Playing.RemoveAllSwap([Now](const FPlaying& Sound) { return Sound.EndsAt <= Now; });
	int32 OnThisBus = 0;
	uint32 OldestOfTheBus = 0;
	uint32 OldestOfTheCue = 0;
	for (const FPlaying& Sound : Playing)
	{
		if (Sound.Cue->Bus == Cue.Bus)
		{
			++OnThisBus;
			// A SMALLER NUMBER BEGAN EARLIER.
			OldestOfTheBus = OldestOfTheBus == 0 ? Sound.Id : FMath::Min(OldestOfTheBus, Sound.Id);
			if (Sound.Cue == &Cue)
			{
				OldestOfTheCue = OldestOfTheCue == 0 ? Sound.Id : FMath::Min(OldestOfTheCue, Sound.Id);
			}
		}
	}
	uint32 Stop = 0;
	if (OnThisBus >= MostAtOnce(Cue.Bus))
	{
		if (Cue.Bus != ECataclysmSoundBus::Combat)
		{
			return false;
		}
		Stop = OldestOfTheCue != 0 ? OldestOfTheCue : OldestOfTheBus;
		Playing.RemoveAllSwap([Stop](const FPlaying& Sound) { return Sound.Id == Stop; });
	}
	LastStart.Add(&Cue, Now);
	Playing.Add({&Cue, Now + Cue.Seconds, ++LastId});
	if (Out)
	{
		*Out = {LastId, Stop};
	}
	return true;
}

void FCataclysmSoundLimiter::Stopped(const FCataclysmSoundCue& Cue, const double Now, const double Seconds)
{
	Playing.RemoveAllSwap([&Cue](const FPlaying& Sound) { return Sound.Cue == &Cue; });
	LastStart.Add(&Cue, Now + Seconds - Cue.GapSeconds);
}

void FCataclysmSoundLimiter::Reset()
{
	LastStart.Reset();
	Playing.Reset();
}
