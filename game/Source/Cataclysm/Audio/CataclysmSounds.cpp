// Copyright Stephen Dubois. All Rights Reserved.

#include "Audio/CataclysmSounds.h"
#include "Cataclysm.h"
#include "AbilitySystem/CataclysmCombatEvents.h"
#include "AbilitySystem/CataclysmHealthDebt.h"
#include "AbilitySystem/CataclysmLowHealthRelief.h"
#include "AbilitySystem/CataclysmTeams.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "AbilitySystemComponent.h"
#include "AudioDevice.h"
#include "AudioDeviceManager.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "Components/AudioComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/AssetManager.h"
#include "Engine/Engine.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StreamableManager.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Items/CataclysmEquipmentComponent.h"
#include "HAL/IConsoleManager.h"
#include "Misc/OutputDevice.h"
#include "Misc/PackageName.h"
#include "Player/CataclysmGameUserSettings.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundBase.h"
#include "Sound/SoundClass.h"
#include "Sound/SoundMix.h"
#include "Sound/SoundWave.h"

namespace CataclysmSoundsDetail
{
	/** Master first, then one class a bus in the enum's order. Rooted, so the collector never takes them. */
	static TConstArrayView<USoundClass*> Classes()
	{
		static TArray<USoundClass*> Made;
		if (Made.IsEmpty())
		{
			auto Make = [](const TCHAR* Name)
			{
				USoundClass* Class = NewObject<USoundClass>(
					GetTransientPackage(), FName(FString(TEXT("SC_Cataclysm")) + Name), RF_Transient);
				Class->AddToRoot();
				return Class;
			};
			USoundClass* Root = Make(TEXT("Master"));
			Made.Add(Root);
			for (int32 Index = 0; Index < static_cast<int32>(ECataclysmSoundBus::Count); ++Index)
			{
				USoundClass* Child = Make(FCataclysmSoundCues::BusName(static_cast<ECataclysmSoundBus>(Index)));
				Child->ParentClass = Root;
				Root->ChildClasses.Add(Child);
				Made.Add(Child);
			}
		}
		return Made;
	}

	static FSoftObjectPath AssetPath(const FString& Package)
	{
		return FSoftObjectPath(Package + TEXT(".") + FPackageName::GetShortName(Package));
	}
}

USoundClass* FCataclysmSoundBuses::Master()
{
	return CataclysmSoundsDetail::Classes()[0];
}

USoundClass* FCataclysmSoundBuses::ClassOf(const ECataclysmSoundBus Bus)
{
	return CataclysmSoundsDetail::Classes()[1 + static_cast<int32>(Bus)];
}

USoundMix* FCataclysmSoundBuses::Ducking()
{
	static USoundMix* Made = nullptr;
	if (!Made)
	{
		Made = NewObject<USoundMix>(GetTransientPackage(), TEXT("SM_CataclysmTelegraphDucking"), RF_Transient);
		Made->AddToRoot();
		Made->InitialDelay = 0.0f;
		Made->FadeInTime = 0.05f;
		// BELOW NOUGHT: for as long as a telegraph sounds.
		Made->Duration = -1.0f;
		Made->FadeOutTime = 0.3f;
		for (int32 Index = 0; Index < static_cast<int32>(ECataclysmSoundBus::Count); ++Index)
		{
			const ECataclysmSoundBus Bus = static_cast<ECataclysmSoundBus>(Index);
			if (Bus != ECataclysmSoundBus::Telegraph)
			{
				FSoundClassAdjuster& Each = Made->SoundClassEffects.AddDefaulted_GetRef();
				Each.SoundClassObject = ClassOf(Bus);
				Each.VolumeAdjuster = DuckedTo;
			}
		}
	}
	return Made;
}

void FCataclysmSoundBuses::Register()
{
	USoundClass* Telegraph = ClassOf(ECataclysmSoundBus::Telegraph);
	if (Telegraph->PassiveSoundMixModifiers.IsEmpty())
	{
		Telegraph->PassiveSoundMixModifiers.AddDefaulted_GetRef().SoundMix = Ducking();
		// NEVER THE ONE THE ENGINE DROPS when it has too many sounds to play.
		Telegraph->Properties.bAlwaysPlay = true;
		ClassOf(ECataclysmSoundBus::PlayerState)->Properties.bAlwaysPlay = true;
	}
	if (FAudioDeviceManager* Devices = GEngine ? GEngine->GetAudioDeviceManager() : nullptr)
	{
		for (USoundClass* Class : CataclysmSoundsDetail::Classes())
		{
			Devices->RegisterSoundClass(Class);
		}
	}
}

void FCataclysmSoundBuses::ApplyVolumes(const UCataclysmGameUserSettings& Settings)
{
	Master()->Properties.Volume = Settings.GetVolumePercent(ECataclysmVolume::Master) / 100.0f;
	ClassOf(ECataclysmSoundBus::Combat)->Properties.Volume = Settings.GetVolumePercent(ECataclysmVolume::Combat) / 100.0f;
	ClassOf(ECataclysmSoundBus::Voice)->Properties.Volume = Settings.GetVolumePercent(ECataclysmVolume::Voices) / 100.0f;
}

UCataclysmSounds* UCataclysmSounds::In(const UWorld* World)
{
	return World ? World->GetSubsystem<UCataclysmSounds>() : nullptr;
}

bool UCataclysmSounds::ShouldListen(const bool bGameWorld, const bool bHasAudioDevice, const bool bAutomationTesting)
{
	return bGameWorld && bHasAudioDevice && !bAutomationTesting;
}

void UCataclysmSounds::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);
	if (!ShouldListen(InWorld.IsGameWorld(), InWorld.GetAudioDeviceRaw() != nullptr, GIsAutomationTesting))
	{
		return;
	}
	FCataclysmSoundBuses::Register();
	if (const UCataclysmGameUserSettings* Settings = UCataclysmGameUserSettings::Get())
	{
		FCataclysmSoundBuses::ApplyVolumes(*Settings);
	}
	LoadInTheBackground();
	StartListening();
}

void UCataclysmSounds::Deinitialize()
{
	if (UCataclysmCombatEvents* Events = bListening ? UCataclysmCombatEvents::In(GetWorld()) : nullptr)
	{
		Events->OnHit.RemoveAll(this);
		Events->OnDeath.RemoveAll(this);
		Events->OnSkillUsed.RemoveAll(this);
		Events->OnWarning.RemoveAll(this);
		Events->OnCreatureBeginsAttack.RemoveAll(this);
	}
	bListening = false;
	Loaded.Reset();
	Super::Deinitialize();
}

void UCataclysmSounds::StartListening()
{
	UCataclysmCombatEvents* Events = UCataclysmCombatEvents::In(GetWorld());
	if (bListening || !Events)
	{
		return;
	}
	Events->OnHit.AddUObject(this, &UCataclysmSounds::OnHit);
	Events->OnDeath.AddUObject(this, &UCataclysmSounds::OnDeath);
	Events->OnSkillUsed.AddUObject(this, &UCataclysmSounds::OnSkillUsed);
	Events->OnWarning.AddUObject(this, &UCataclysmSounds::OnWarning);
	Events->OnCreatureBeginsAttack.AddUObject(this, &UCataclysmSounds::OnCreatureBeginsAttack);
	bListening = true;
}

void UCataclysmSounds::LoadInTheBackground()
{
	const TArray<FString> Packages = FCataclysmSoundCues::AllPackagePaths();
	TArray<FSoftObjectPath> Here;
	for (const FString& Package : Packages)
	{
		// ASKED FIRST, because a load of a file that is not there writes a warning, and a checkout without the bought
		// packs has none of them.
		if (FPackageName::DoesPackageExist(Package))
		{
			Here.Add(CataclysmSoundsDetail::AssetPath(Package));
		}
	}
	UE_LOG(LogCataclysm, Log, TEXT("SOUNDS: %d of the table's %d files are here; the rest are silent."), Here.Num(),
		   Packages.Num());
	if (!Here.IsEmpty())
	{
		Loaded = UAssetManager::GetStreamableManager().RequestAsyncLoad(
			Here, FStreamableDelegate::CreateUObject(this, &UCataclysmSounds::KeepTheirFirstMoments));
	}
}

void UCataclysmSounds::KeepTheirFirstMoments()
{
	// A LOADED SOUND WAVE IS NOT YET A SOUND. The engine reads its data from the disk when it is first played, so the
	// first play of each file came later than the rest.
	int32 Kept = 0;
	for (const FString& Package : FCataclysmSoundCues::AllPackagePaths())
	{
		if (USoundWave* Wave = Cast<USoundWave>(CataclysmSoundsDetail::AssetPath(Package).ResolveObject()))
		{
			Wave->RetainCompressedAudio();
			++Kept;
		}
	}
	UE_LOG(LogCataclysm, Log, TEXT("SOUNDS: the start of %d files is kept in memory."), Kept);
}

const AActor* UCataclysmSounds::PlayersBody() const
{
	const UWorld* World = GetWorld();
	const APlayerController* Controller = World ? World->GetFirstPlayerController() : nullptr;
	return Controller ? Controller->GetPawn() : nullptr;
}

bool UCataclysmSounds::Ask(const FCataclysmSoundCue& Cue, const FVector* Where)
{
	const AActor* Body = PlayersBody();
	if (Where && Body && FVector::DistSquared(*Where, Body->GetActorLocation()) > FMath::Square(EarshotCm))
	{
		return false;
	}
	const UWorld* World = GetWorld();
	FCataclysmSoundLimiter::FStarted Started;
	if (!World || !Limiter.TryStart(Cue, World->GetTimeSeconds(), &Started))
	{
		return false;
	}
	TWeakObjectPtr<UAudioComponent> Oldest;
	if (Started.Stop != 0 && CombatPlaying.RemoveAndCopyValue(Started.Stop, Oldest) && Oldest.IsValid())
	{
		Oldest->FadeOut(MakeRoomFadeSeconds, 0.0f);
	}
	if (PlayHookForTests)
	{
		PlayHookForTests(Cue, Where);
		return true;
	}
	UAudioComponent* Playing = Play(Cue, Where);
	if (Cue.Bus == ECataclysmSoundBus::PlayerState)
	{
		Warning = Playing;
	}
	if (Cue.Bus == ECataclysmSoundBus::Combat && Playing)
	{
		for (auto It = CombatPlaying.CreateIterator(); It; ++It)
		{
			if (!It.Value().IsValid())
			{
				It.RemoveCurrent();
			}
		}
		CombatPlaying.Add(Started.Id, Playing);
	}
	return true;
}

UAudioComponent* UCataclysmSounds::Play(const FCataclysmSoundCue& Cue, const FVector* Where, const int32 FileIndex,
										const bool bByHand)
{
	UWorld* World = GetWorld();
	const TArray<FString> Packages = Cue.PackagePaths();
	const int32 Index = FileIndex >= 0 ? FileIndex : FMath::RandHelper(Packages.Num());
	if (!World || !World->GetAudioDeviceRaw() || !Packages.IsValidIndex(Index))
	{
		return nullptr;
	}
	const FSoftObjectPath Path = CataclysmSoundsDetail::AssetPath(Packages[Index]);
	USoundBase* Sound = Cast<USoundBase>(Path.ResolveObject());
	if (!Sound && bByHand && FPackageName::DoesPackageExist(Packages[Index]))
	{
		Sound = Cast<USoundBase>(Path.TryLoad());
	}
	if (!Sound)
	{
		return nullptr;
	}

	FAudioDevice::FCreateComponentParams Params(World);
	Params.bPlay = false;
	Params.bAutoDestroy = true;
	if (Where)
	{
		if (!Attenuation)
		{
			Attenuation = NewObject<USoundAttenuation>(this);
			Attenuation->Attenuation.AttenuationShapeExtents = FVector(FullVolumeCm, 0.0f, 0.0f);
			Attenuation->Attenuation.FalloffDistance = FalloffCm;
		}
		Params.AttenuationSettings = Attenuation;
		Params.SetLocation(*Where);
	}
	UAudioComponent* Component = FAudioDevice::CreateComponent(Sound, Params);
	if (!Component)
	{
		return nullptr;
	}
	Component->bAllowSpatialization = Where != nullptr;
	Component->bIsUISound = bByHand;
	Component->SoundClassOverride = FCataclysmSoundBuses::ClassOf(Cue.Bus);
	Component->SetVolumeMultiplier(Cue.Volume());
	if (Cue.Bus == ECataclysmSoundBus::Combat || Cue.Bus == ECataclysmSoundBus::Voice)
	{
		Component->SetPitchMultiplier(FMath::FRandRange(1.0f - PitchVariation, 1.0f + PitchVariation));
	}
	Component->Play();
	if (Cue.Bus == ECataclysmSoundBus::Telegraph)
	{
		Component->FadeOut(Cue.Seconds, 0.0f);
	}
	return Component;
}

void UCataclysmSounds::OnHit(const FCataclysmHitNotice& Notice)
{
	// THE PLAYER'S OWN BLOWS THAT GOT THROUGH, and not what follows from one: a tick, a blow returned, the explosion of
	// a death or of an ailment's end, or damage that is not a hit. `Attacker` is the player for a follower's blow too when Conduit credits it to them.
	const AActor* Body = PlayersBody();
	if (!Body || Notice.Attacker != Body || Notice.Target == Body || Notice.Landed <= 0.0f || Notice.bDamageOverTime
		|| Notice.bRetaliation || Notice.bConsequenceOfADeath || Notice.bExplosionAtAnAilmentsEnd || Notice.bNotAHit)
	{
		return;
	}
	if (const FCataclysmSoundCue* Cue = FCataclysmSoundCues::Find(FCataclysmSoundCues::Hit))
	{
		Ask(*Cue, &Notice.Location);
	}
}

void UCataclysmSounds::OnDeath(const FCataclysmDeathNotice& Notice)
{
	AskForVoice(Notice.Victim, Notice.Location, /*bDeath=*/true);
}

void UCataclysmSounds::OnSkillUsed(const FCataclysmSkillUsedNotice& Notice)
{
	// THE PLAYER'S OWN SKILL, AS IT IS PAID FOR and before anything lands: the button is answered at once, hit or miss.
	// NOBODY ELSE'S: a creature is heard as its attack begins, in `OnCreatureBeginsAttack`.
	if (Notice.User && Notice.User == PlayersBody())
	{
		const UCataclysmEquipmentComponent* Worn = Notice.User->FindComponentByClass<UCataclysmEquipmentComponent>();
		if (const FCataclysmSoundCue* Cue = FCataclysmSoundCues::UseOf(
				Notice.SkillTags ? *Notice.SkillTags : FGameplayTagContainer(),
				Worn ? Worn->EquippedWeaponType() : FString()))
		{
			Ask(*Cue, &Notice.Location);
		}
	}
}

void UCataclysmSounds::OnCreatureBeginsAttack(const AActor* Creature)
{
	if (Creature)
	{
		AskForVoice(Creature, Creature->GetActorLocation(), /*bDeath=*/false);
	}
}

void UCataclysmSounds::OnWarning(const FCataclysmWarningNotice& Notice)
{
	// AN ENEMY'S ATTACK ONLY.
	const AActor* Body = PlayersBody();
	if (!Notice.Source || !Notice.Source->IsA<ACataclysmEnemyCharacter>()
		|| UCataclysmTeams::AttitudeBetween(Notice.Source, Body) == ETeamAttitude::Friendly)
	{
		return;
	}
	// FROM THE ENEMY'S SIDE AND NEVER OUT OF EARSHOT: a boss can mark the ground under the player from across its arena.
	// An enemy further away than `FullVolumeCm` is heard as though it stood that far away, in the same direction.
	FVector Where = Notice.Source->GetActorLocation();
	if (Body)
	{
		Where = Body->GetActorLocation() + (Where - Body->GetActorLocation()).GetClampedToMaxSize(FullVolumeCm);
	}
	const TCHAR* Name = Notice.bOnTheGround ? FCataclysmSoundCues::GroundMarker : FCataclysmSoundCues::QuickCast;
	if (const FCataclysmSoundCue* Cue = FCataclysmSoundCues::Find(Name))
	{
		Ask(*Cue, &Where);
	}
}

void UCataclysmSounds::AskForVoice(const AActor* Creature, const FVector& Where, const bool bDeath)
{
	const ACataclysmEnemyCharacter* Enemy = Cast<ACataclysmEnemyCharacter>(Creature);
	const USkeletalMeshComponent* Body = Enemy ? Enemy->GetMesh() : nullptr;
	const USkeletalMesh* Mesh = Body ? Body->GetSkeletalMeshAsset() : nullptr;
	if (const FCataclysmSoundCue* Cue = Mesh ? FCataclysmSoundCues::VoiceFor(Mesh->GetPathName(), bDeath) : nullptr)
	{
		Ask(*Cue, &Where);
	}
}

void UCataclysmSounds::NoteHealth(const float Health, const float MaxHealth)
{
	// A FIFTH, the share the game already calls low health. A dead player is not warned.
	const bool bLow = Health > 0.0f && MaxHealth > 0.0f && Health < MaxHealth * UCataclysmLowHealthRelief::HealthShare;
	const FCataclysmSoundCue* Cue = FCataclysmSoundCues::Find(FCataclysmSoundCues::LowHealth);
	const UWorld* World = GetWorld();
	if (!Cue || !World)
	{
		return;
	}
	if (bLow)
	{
		// ASKED EVERY TIME; the cue's own gap is what makes it begin at once and then repeat.
		bWarned |= Ask(*Cue, nullptr);
		return;
	}
	if (bWarned)
	{
		bWarned = false;
		Limiter.Stopped(*Cue, World->GetTimeSeconds(), WarningRestartSeconds);
		if (UAudioComponent* Playing = Warning.Get())
		{
			Playing->FadeOut(WarningFadeSeconds, 0.0f);
		}
		Warning = nullptr;
	}
}

void UCataclysmSounds::Tick(const float DeltaTime)
{
	Super::Tick(DeltaTime);
	SinceHealthCheck += DeltaTime;
	if (SinceHealthCheck < HealthCheckSeconds)
	{
		return;
	}
	SinceHealthCheck = 0.0f;
	const ACataclysmCharacterBase* Body = Cast<ACataclysmCharacterBase>(PlayersBody());
	if (const UAbilitySystemComponent* System = Body ? Body->GetAbilitySystemComponent() : nullptr)
	{
		// THE HEALTH THE CHARACTER COUNTS AS HAVING, as the health bar shows it (Deficit, 2026-12-21). Kept above
		// nought while it lives, because nought tells `NoteHealth` that it is dead.
		const float Held = System->GetNumericAttribute(UCataclysmVitalAttributeSet::GetHealthAttribute());
		NoteHealth(Held > 0.0f ? FMath::Max(UCataclysmHealthDebt::HealthCounted(System), UE_KINDA_SMALL_NUMBER) : 0.0f,
				   System->GetNumericAttribute(UCataclysmVitalAttributeSet::GetMaxHealthAttribute()));
	}
}

TStatId UCataclysmSounds::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UCataclysmSounds, STATGROUP_Tickables);
}

// ---------------------------------------------------------------------------
// Cataclysm.PlaySound: lists every sound, or plays one by its name. The owner judges the sounds by ear with it; no
// session can listen. 2026-12-21.
// ---------------------------------------------------------------------------

static FAutoConsoleCommandWithWorldArgsAndOutputDevice GCataclysmPlaySound(
	TEXT("Cataclysm.PlaySound"),
	TEXT("With no words after it, lists every sound in the game by name. With a name, plays that sound: "
		 "Cataclysm.PlaySound Combat_Hit. A number after the name picks one of its files, from 1; without it one is "
		 "picked at random."),
	FConsoleCommandWithWorldArgsAndOutputDeviceDelegate::CreateStatic(
		[](const TArray<FString>& Args, UWorld* World, FOutputDevice& Ar)
		{
			if (Args.IsEmpty())
			{
				for (const FCataclysmSoundCue& Cue : FCataclysmSoundCues::All())
				{
					const TArray<FString> Packages = Cue.PackagePaths();
					int32 Here = 0;
					for (const FString& Package : Packages)
					{
						Here += FPackageName::DoesPackageExist(Package) ? 1 : 0;
					}
					Ar.Logf(TEXT("%s: bus %s, %d files, %d of them on this machine"), Cue.Name,
							FCataclysmSoundCues::BusName(Cue.Bus), Packages.Num(), Here);
				}
				return;
			}
			const FCataclysmSoundCue* Cue = FCataclysmSoundCues::Find(FName(*Args[0]));
			UCataclysmSounds* Sounds = UCataclysmSounds::In(World);
			if (!Cue || !Sounds)
			{
				Ar.Logf(TEXT("%s"), Cue ? TEXT("There is no running level to play a sound in.")
										: *FString::Printf(TEXT("There is no sound named %s."), *Args[0]));
				return;
			}
			const int32 Files = Cue->PackagePaths().Num();
			const int32 File = Args.Num() > 1 ? FCString::Atoi(*Args[1]) - 1 : FMath::RandHelper(Files);
			if (File < 0 || File >= Files)
			{
				Ar.Logf(TEXT("%s has files 1 to %d."), Cue->Name, Files);
				return;
			}
			Ar.Logf(TEXT("%s, file %d of %d: %s"), Cue->Name, File + 1, Files,
					Sounds->Play(*Cue, nullptr, File, /*bByHand=*/true)
						? TEXT("playing")
						: TEXT("not played; its file is not on this machine, or there is no sound device"));
		}));
