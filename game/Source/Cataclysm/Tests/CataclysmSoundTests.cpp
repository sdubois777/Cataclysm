// Copyright Stephen Dubois. All Rights Reserved.

#include "Audio/CataclysmSounds.h"
#include "AbilitySystem/CataclysmCombatEvents.h"
#include "AbilitySystem/CataclysmDamageCalculation.h"
#include "AbilitySystem/CataclysmLowHealthRelief.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmTeams.h"
#include "AbilitySystem/CataclysmTelegraphMarker.h"
#include "Blueprint/WidgetTree.h"
#include "Character/CataclysmBruteCharacter.h"
#include "Character/CataclysmCorruptedSentinelCharacter.h"
#include "Character/CataclysmDiverCharacter.h"
#include "Character/CataclysmEnemyController.h"
#include "Character/CataclysmGunnerCharacter.h"
#include "Character/CataclysmHellhoundBodies.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "Character/CataclysmPsykerCharacter.h"
#include "Character/CataclysmSuccubusCharacter.h"
#include "Components/AudioComponent.h"
#include "Components/PanelWidget.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/TextBlock.h"
#include "Engine/SkeletalMesh.h"
#include "EngineUtils.h"
#include "Interface/CataclysmPauseScreenWidget.h"
#include "Items/CataclysmEquipmentComponent.h"
#include "Misc/AutomationTest.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/PackageName.h"
#include "Misc/Paths.h"
#include "Misc/ScopeExit.h"
#include "Player/CataclysmGameUserSettings.h"
#include "Player/CataclysmPlayerController.h"
#include "Player/CataclysmPlayerState.h"
#include "Sound/SoundClass.h"
#include "Sound/SoundMix.h"
#include "Tests/CataclysmTestSkip.h"
#include "Tests/CataclysmTestWorld.h"

#if WITH_AUTOMATION_TESTS

/**
 * WHICH SOUND IS ASKED FOR, WHEN AND HOW OFTEN. NO TEST HERE HEARS ANYTHING: the listener's `PlayHookForTests` takes the
 * cue instead of the audio device, and a test run has no audio device. Whether a sound suits what it is for is the
 * project owner's to judge, with `Cataclysm.PlaySound`. `docs/Audio_Design_Plan.md`.
 *
 * A NAMED NAMESPACE: the module is a unity build, and two anonymous namespaces holding one name collide.
 */
namespace CataclysmSoundTest
{
	/** A running world with a possessed player, and a listener whose requests are written down. */
	struct FListening
	{
		FListening()
		{
			World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
			if (!World)
			{
				return;
			}
			ACataclysmPlayerState* PlayerState = World->SpawnActor<ACataclysmPlayerState>();
			ACataclysmPlayerController* Controller = World->SpawnActor<ACataclysmPlayerController>();
			Player = World->SpawnActor<ACataclysmPlayerCharacter>(FVector::ZeroVector, FRotator::ZeroRotator);
			Sounds = UCataclysmSounds::In(World);
			if (!PlayerState || !Controller || !Player || !Sounds)
			{
				return;
			}
			Controller->SetPlayerState(PlayerState);
			Controller->Possess(Player);
			bStartedByItself = Sounds->IsListening();
			Sounds->PlayHookForTests = [this](const FCataclysmSoundCue& Cue, const FVector* Where)
			{
				Asked.Add(Cue.Name);
				bLastHadAPlace = Where != nullptr;
				LastPlace = Where ? *Where : FVector::ZeroVector;
			};
			Sounds->StartListening();
		}

		~FListening()
		{
			if (World)
			{
				World->DestroyWorld(false);
			}
		}

		bool IsUsable() const { return World && Player && Sounds && Sounds->IsListening(); }

		ACataclysmBruteCharacter* AddBrute(const FVector& Where) const
		{
			return World->SpawnActor<ACataclysmBruteCharacter>(Where, FRotator::ZeroRotator);
		}

		int32 Times(const TCHAR* Name) const
		{
			return Asked.FilterByPredicate([Name](const FString& One) { return One == Name; }).Num();
		}

		UWorld* World = nullptr;
		ACataclysmPlayerCharacter* Player = nullptr;
		UCataclysmSounds* Sounds = nullptr;
		TArray<FString> Asked;
		bool bLastHadAPlace = false;
		FVector LastPlace = FVector::ZeroVector;
		bool bStartedByItself = false;
	};

	/** A blow that got through, as the combat events hand one out. */
	FCataclysmHitNotice Blow(AActor* Attacker, AActor* Target, const float Landed)
	{
		FCataclysmHitNotice Notice;
		Notice.Attacker = Attacker;
		Notice.DealtBy = Attacker;
		Notice.Target = Target;
		Notice.Landed = Landed;
		Notice.Location = Target->GetActorLocation();
		return Notice;
	}
}

/**
 * Each row of the table is usable: its name is its own, it names files, its volume is above nought and at most 4 (12 dB
 * up, past which quiet files bring their noise with them). Where a row's pack is on this machine, each of its files is.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSoundTableTest, "Cataclysm.Sound.EveryRowOfTheTableIsUsable",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmSoundTableTest::RunTest(const FString&)
{
	TSet<FString> Names;
	int32 Checked = 0;
	int32 Files = 0;
	for (const FCataclysmSoundCue& Cue : FCataclysmSoundCues::All())
	{
		TestFalse(FString::Printf(TEXT("%s is named once"), Cue.Name), Names.Contains(Cue.Name));
		Names.Add(Cue.Name);
		const TArray<FString> Packages = Cue.PackagePaths();
		Files += Packages.Num();
		TestTrue(FString::Printf(TEXT("%s names a file"), Cue.Name), Packages.Num() > 0);
		TestTrue(FString::Printf(TEXT("%s has a volume between 0 and 4, not %.2f"), Cue.Name, Cue.Volume()),
				 Cue.Volume() > 0.0f && Cue.Volume() <= 4.0f);
		TestTrue(FString::Printf(TEXT("%s is found by its name"), Cue.Name),
				 FCataclysmSoundCues::Find(FName(Cue.Name)) == &Cue);

		// "/Game/<pack>/...": the pack's folder says whether the pack is here.
		TArray<FString> Parts;
		FString(Cue.Prefix).ParseIntoArray(Parts, TEXT("/"));
		if (Parts.Num() < 2 || !FPaths::DirectoryExists(FPaths::ProjectContentDir() / Parts[1]))
		{
			continue;
		}
		for (const FString& Package : Packages)
		{
			++Checked;
			TestTrue(FString::Printf(TEXT("%s is on the disk"), *Package), FPackageName::DoesPackageExist(Package));
		}
	}
	AddInfo(FString::Printf(TEXT("SOUND TABLE: %d sounds, %d files, %d of them looked for on the disk"), Names.Num(),
							Files, Checked));
	TestNotNull(TEXT("the hit sound"), FCataclysmSoundCues::Find(FCataclysmSoundCues::Hit));
	TestNotNull(TEXT("the low-health warning"), FCataclysmSoundCues::Find(FCataclysmSoundCues::LowHealth));
	TestNull(TEXT("control: no sound has a name that is not in the table"),
			 FCataclysmSoundCues::Find(FName(TEXT("Not_A_Sound"))));
	if (Checked < Files)
	{
		CataclysmTestSkip::ReportSkippedHalf(*this, TEXT("not every bought pack is here, so not every sound file was looked for"));
	}
	return true;
}

/** The player's blow that gets through asks for the hit sound where it landed. Nothing else about a blow does. */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSoundHitTest, "Cataclysm.Sound.OnlyThePlayersOwnBlowAsksForTheHitSound",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmSoundHitTest::RunTest(const FString&)
{
	using namespace CataclysmSoundTest;
	FListening Room;
	ACataclysmBruteCharacter* Brute = Room.IsUsable() ? Room.AddBrute(FVector(300.0f, 0.0f, 0.0f)) : nullptr;
	ACataclysmBruteCharacter* Other = Room.IsUsable() ? Room.AddBrute(FVector(-300.0f, 0.0f, 0.0f)) : nullptr;
	if (!TestNotNull(TEXT("set-up: a player, a listener and a Brute"), Brute) || !TestNotNull(TEXT("set-up: another"), Other))
	{
		return false;
	}
	UCataclysmCombatEvents* Events = UCataclysmCombatEvents::In(Room.World);

	Events->OnHit.Broadcast(Blow(Brute, Room.Player, 10.0f));
	Events->OnHit.Broadcast(Blow(Brute, Other, 10.0f));
	Events->OnHit.Broadcast(Blow(Room.Player, Brute, 0.0f));
	FCataclysmHitNotice Tick = Blow(Room.Player, Brute, 10.0f);
	Tick.bDamageOverTime = true;
	Events->OnHit.Broadcast(Tick);
	FCataclysmHitNotice Returned = Blow(Room.Player, Brute, 10.0f);
	Returned.bRetaliation = true;
	Events->OnHit.Broadcast(Returned);
	FCataclysmHitNotice Explosion = Blow(Room.Player, Brute, 10.0f);
	Explosion.bConsequenceOfADeath = true;
	Events->OnHit.Broadcast(Explosion);
	TestEqual(TEXT("a creature's blow on anybody, a blow stopped whole, a tick, a returned blow and a death's explosion ask for none"),
			  Room.Times(FCataclysmSoundCues::Hit), 0);

	Events->OnHit.Broadcast(Blow(Room.Player, Brute, 10.0f));
	TestEqual(TEXT("the player's blow asks for it once"), Room.Times(FCataclysmSoundCues::Hit), 1);
	TestTrue(TEXT("at a place in the world"), Room.bLastHadAPlace);
	return true;
}

/** The whole chain, from a real blow to the request, so the test above cannot pass on a notice nobody sends. */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSoundRealHitTest, "Cataclysm.Sound.ARealBlowReachesTheHitSound",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmSoundRealHitTest::RunTest(const FString&)
{
	using namespace CataclysmSoundTest;
	const CataclysmTestWorld::FScopedEvasionRoll NeverEvaded(100.0f);
	FListening Room;
	ACataclysmBruteCharacter* Brute = Room.IsUsable() ? Room.AddBrute(FVector(300.0f, 0.0f, 0.0f)) : nullptr;
	if (!TestNotNull(TEXT("set-up: a player, a listener and a Brute"), Brute))
	{
		return false;
	}
	const float Landed = UCataclysmSkillEffects::ApplyHit(Room.Player, Brute, 100.0f);
	AddInfo(FString::Printf(TEXT("SOUND HIT: %.2f landed, %d hit sounds"), Landed, Room.Times(FCataclysmSoundCues::Hit)));
	TestTrue(TEXT("set-up: the blow landed"), Landed > 0.0f);
	TestEqual(TEXT("and asked for one hit sound"), Room.Times(FCataclysmSoundCues::Hit), 1);
	return true;
}

/**
 * A crowd costs no more than a few: thirty blows in one frame ask for one hit sound, blows spread over a second are held
 * to the cue's gap, and the voices never have more than four sounds at once.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSoundCrowdTest, "Cataclysm.Sound.ACrowdOfBlowsIsHeldToAFewSounds",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmSoundCrowdTest::RunTest(const FString&)
{
	const FCataclysmSoundCue* Hit = FCataclysmSoundCues::Find(FCataclysmSoundCues::Hit);
	if (!TestNotNull(TEXT("set-up: the hit sound"), Hit))
	{
		return false;
	}
	FCataclysmSoundLimiter Limiter;
	int32 InOneFrame = 0;
	for (int32 Index = 0; Index < 30; ++Index)
	{
		InOneFrame += Limiter.TryStart(*Hit, 10.0) ? 1 : 0;
	}
	TestEqual(TEXT("thirty blows in one frame start one sound"), InOneFrame, 1);
	TestFalse(TEXT("none starts inside the gap"), Limiter.TryStart(*Hit, 10.0 + Hit->GapSeconds * 0.5));
	TestTrue(TEXT("one starts after it"), Limiter.TryStart(*Hit, 10.0 + Hit->GapSeconds * 1.5));

	// SIX DIFFERENT VOICES AT ONCE: the gap is each cue's own, so the bus's limit is what holds these.
	Limiter.Reset();
	int32 Voices = 0;
	int32 Tried = 0;
	double Longest = 0.0;
	for (const FCataclysmSoundCue& Cue : FCataclysmSoundCues::All())
	{
		if (Cue.Bus == ECataclysmSoundBus::Voice && Tried < 6)
		{
			++Tried;
			Voices += Limiter.TryStart(Cue, 20.0) ? 1 : 0;
			Longest = FMath::Max(Longest, static_cast<double>(Cue.Seconds));
		}
	}
	TestEqual(TEXT("set-up: six voices were tried"), Tried, 6);
	TestEqual(TEXT("four of them start"), Voices, FCataclysmSoundLimiter::MostAtOnce(ECataclysmSoundBus::Voice));
	TestTrue(TEXT("a full voice bus does not stop a hit"), Limiter.TryStart(*Hit, 20.0));
	const FCataclysmSoundCue* Late = FCataclysmSoundCues::Find(FName(TEXT("Voice_Warlord_Attack")));
	TestTrue(TEXT("and a voice starts again when those have ended"),
			 Late && !Limiter.TryStart(*Late, 20.01) && Limiter.TryStart(*Late, 20.1 + Longest));
	return true;
}

/**
 * THE RHYTHM OF A REAL FIGHT, from the owner's log of 2026-12-22: bursts of six blows in 0.3 s, with a skill used every
 * 0.35 s beside them. EVERY MOMENT HAS ITS SOUND, a blow within 0.05 s of the last is part of the same moment, and what
 * makes room is the oldest sound of the same kind, so that no more than the bus's number ever sound at once.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSoundRhythmTest, "Cataclysm.SoundOnTime.EveryMomentOfAFightHasItsSound",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmSoundRhythmTest::RunTest(const FString&)
{
	const FCataclysmSoundCue* Hit = FCataclysmSoundCues::Find(FCataclysmSoundCues::Hit);
	const FCataclysmSoundCue* Swing = FCataclysmSoundCues::Find(FCataclysmSoundCues::SwingLight);
	if (!TestNotNull(TEXT("set-up: the hit sound"), Hit) || !TestNotNull(TEXT("set-up: the light swing"), Swing))
	{
		return false;
	}
	FCataclysmSoundLimiter Limiter;
	int32 Moments = 0;
	int32 Heard = 0;
	int32 SameMoment = 0;
	int32 Swings = 0;
	int32 SwingsHeard = 0;
	double NextSwing = 0.0;
	for (int32 Burst = 0; Burst < 20; ++Burst)
	{
		for (int32 Blow = 0; Blow < 6; ++Blow)
		{
			const double Now = Burst * 0.5 + Blow * 0.06;
			if (Now >= NextSwing)
			{
				++Swings;
				SwingsHeard += Limiter.TryStart(*Swing, Now) ? 1 : 0;
				NextSwing = Now + 0.35;
			}
			++Moments;
			Heard += Limiter.TryStart(*Hit, Now) ? 1 : 0;
			SameMoment += Limiter.TryStart(*Hit, Now + 0.02) ? 1 : 0;
		}
	}
	TestEqual(TEXT("every moment in which a blow lands has its sound"), Heard, Moments);
	TestEqual(TEXT("and every skill used"), SwingsHeard, Swings);
	TestEqual(TEXT("a blow 0.02 s after another adds none"), SameMoment, 0);

	// A FULL BUS: the oldest blow makes room, and not the older swing. The blows here are as close as they may be, so that
	// none has ended.
	Limiter.Reset();
	const int32 Most = FCataclysmSoundLimiter::MostAtOnce(ECataclysmSoundBus::Combat);
	FCataclysmSoundCue Long = *Hit;
	Long.Seconds = 5.0f;
	FCataclysmSoundCue LongSwing = *Swing;
	LongSwing.Seconds = 5.0f;
	FCataclysmSoundLimiter::FStarted Started;
	TestTrue(TEXT("a swing begins first"), Limiter.TryStart(LongSwing, 100.0, &Started));
	const uint32 TheSwing = Started.Id;
	TArray<uint32> Blows;
	for (int32 Blow = 1; Blow < Most; ++Blow)
	{
		TestTrue(TEXT("a blow finds a place"), Limiter.TryStart(Long, 100.0 + Blow * 0.06, &Started));
		TestEqual(TEXT("and stops nothing while there is one"), static_cast<int32>(Started.Stop), 0);
		Blows.Add(Started.Id);
	}
	TestTrue(TEXT("the bus is full, and a blow still begins"), Limiter.TryStart(Long, 101.0, &Started));
	TestEqual(TEXT("the oldest blow makes room"), static_cast<int32>(Started.Stop), static_cast<int32>(Blows[0]));
	TestTrue(TEXT("and again"), Limiter.TryStart(Long, 102.0, &Started));
	TestEqual(TEXT("the next oldest"), static_cast<int32>(Started.Stop), static_cast<int32>(Blows[1]));
	const FCataclysmSoundCue* Spell = FCataclysmSoundCues::Find(FCataclysmSoundCues::SpellCast);
	TestTrue(TEXT("a sound with none of its own kind playing begins too"), Spell && Limiter.TryStart(*Spell, 103.0, &Started));
	TestEqual(TEXT("and takes the place of the oldest of all"), static_cast<int32>(Started.Stop), static_cast<int32>(TheSwing));
	return true;
}

/**
 * The player's skill is heard as it is used, though nothing is hit, and each time however soon after the last. WHICH
 * SOUND: by the skill's tags and its weapon. A creature's ability makes none of these.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSoundUseTest, "Cataclysm.SoundOnTime.ThePlayersSkillIsHeardAsItIsUsedHitOrMiss",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmSoundUseTest::RunTest(const FString&)
{
	using namespace CataclysmSoundTest;
	FListening Room;
	ACataclysmBruteCharacter* Brute = Room.IsUsable() ? Room.AddBrute(FVector(300.0f, 0.0f, 0.0f)) : nullptr;
	if (!TestNotNull(TEXT("set-up: a player, a listener and a Brute"), Brute))
	{
		return false;
	}
	struct FCase
	{
		const TCHAR* What;
		TArray<const TCHAR*> Tags;
		const TCHAR* Held;
		const TCHAR* Expected;
	};
	const FCase Cases[] = {
		{TEXT("a dagger's strike"), {TEXT("Item.Weapon.Dagger"), TEXT("Type.Melee")}, TEXT("Greatsword"), FCataclysmSoundCues::SwingLight},
		{TEXT("a warhammer's strike"), {TEXT("Item.Weapon.Warhammer"), TEXT("Type.Melee")}, TEXT("Dagger"), FCataclysmSoundCues::SwingHeavy},
		{TEXT("a basic attack with a greataxe"), {TEXT("Type.Melee")}, TEXT("Greataxe"), FCataclysmSoundCues::SwingHeavy},
		{TEXT("a basic attack with a sword"), {TEXT("Type.Melee")}, TEXT("Sword"), FCataclysmSoundCues::SwingLight},
		{TEXT("a crossbow's bolt"), {TEXT("Item.Weapon.Crossbow"), TEXT("Type.Projectile"), TEXT("Type.Ranged")}, TEXT("Crossbow"), FCataclysmSoundCues::Shot},
		{TEXT("a wand's spell that flies"), {TEXT("Item.Weapon.Wand"), TEXT("Type.Spell"), TEXT("Type.Projectile")}, TEXT("Wand"), FCataclysmSoundCues::SpellCast},
		{TEXT("a buff"), {TEXT("Item.Weapon.Greatsword"), TEXT("Type.Buff")}, TEXT("Greatsword"), FCataclysmSoundCues::SpellCast},
	};
	for (const FCase& Case : Cases)
	{
		FGameplayTagContainer Tags;
		for (const TCHAR* Tag : Case.Tags)
		{
			const FGameplayTag Found = FGameplayTag::RequestGameplayTag(FName(Tag), /*ErrorIfNotFound=*/false);
			TestTrue(FString::Printf(TEXT("set-up: %s is a tag"), Tag), Found.IsValid());
			Tags.AddTag(Found);
		}
		const FCataclysmSoundCue* Cue = FCataclysmSoundCues::UseOf(Tags, Case.Held);
		TestEqual(Case.What, Cue ? FString(Cue->Name) : FString(TEXT("none")), FString(Case.Expected));
	}

	// A NEW CHARACTER HOLDS A GREATAXE, and these uses name no weapon, as a basic attack names none: the heavy swing.
	TestEqual(TEXT("set-up: the player holds a Greataxe"), Room.Player->GetEquipment()->EquippedWeaponType(),
			  FString(TEXT("Greataxe")));
	FGameplayTagContainer Melee;
	Melee.AddTag(UCataclysmDamageCalculation::MeleeTag());
	UCataclysmCombatEvents::NoteSkillUsed(Room.Player, TEXT("A miss"), Melee, ECataclysmAbilitySlot::BasicAttack);
	TestEqual(TEXT("one use, nothing hit: one swing"), Room.Times(FCataclysmSoundCues::SwingHeavy), 1);
	TestTrue(TEXT("at a place in the world"), Room.bLastHadAPlace);
	for (int32 Use = 0; Use < 9; ++Use)
	{
		UCataclysmCombatEvents::NoteSkillUsed(Room.Player, TEXT("A miss"), Melee, ECataclysmAbilitySlot::BasicAttack);
	}
	TestEqual(TEXT("ten uses at once: ten swings"), Room.Times(FCataclysmSoundCues::SwingHeavy), 10);
	TestEqual(TEXT("and no hit sound"), Room.Times(FCataclysmSoundCues::Hit), 0);

	UCataclysmCombatEvents::NoteSkillUsed(Brute, TEXT("Not the player's"), Melee, ECataclysmAbilitySlot::None);
	TestEqual(TEXT("control: no swing for anybody else"), Room.Times(FCataclysmSoundCues::SwingHeavy), 10);
	TestEqual(TEXT("control: and nothing else was asked for"), Room.Asked.Num(), 10);
	return true;
}

/**
 * A creature's attack is announced as it BEGINS. The Gunner's long shot: at the first moment of its wind-up, once, and
 * before the announcement of the shot itself. The Succubus' curse, which has no wind-up: as it is cast.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSoundAttackBeginsTest, "Cataclysm.SoundOnTime.ACreaturesAttackIsAnnouncedAsItBegins",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmSoundAttackBeginsTest::RunTest(const FString&)
{
	const auto Try = [this](TSubclassOf<ACataclysmEnemyCharacter> Kind, const float Ahead, const bool bWindsUp)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!TestNotNull(TEXT("set-up: a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		ACataclysmEnemyCharacter* Creature =
			World->SpawnActor<ACataclysmEnemyCharacter>(Kind, FVector::ZeroVector, FRotator::ZeroRotator, Params);
		ACataclysmEnemyCharacter* Target =
			World->SpawnActor<ACataclysmEnemyCharacter>(FVector(Ahead, 0.0f, 0.0f), FRotator::ZeroRotator, Params);
		ACataclysmEnemyController* Brain = Creature ? Cast<ACataclysmEnemyController>(Creature->GetController()) : nullptr;
		UCataclysmCombatEvents* Events = UCataclysmCombatEvents::In(World);
		if (!TestTrue(TEXT("set-up: a creature with a brain, a target and the events"), Brain && Target && Events))
		{
			return;
		}
		Target->SetGenericTeamId(UCataclysmTeams::IdFor(ECataclysmTeam::Players));
		Target->SetHealth(100000.0f);
		Target->SetAttackDamage(0.0f);

		TArray<FString> Heard;
		Events->OnCreatureBeginsAttack.AddLambda([&Heard, Creature](const AActor* Who)
		{
			Heard.Add(Who == Creature ? TEXT("begins") : TEXT("somebody else"));
		});
		Events->OnSkillUsed.AddLambda([&Heard, Creature](const FCataclysmSkillUsedNotice& Notice)
		{
			Heard.Add(Notice.User == Creature ? TEXT("lands") : TEXT("somebody else"));
		});

		const FString Name = Kind->GetName();
		Brain->Think();
		TestEqual(FString::Printf(TEXT("set-up: %s winds up or not"), *Name), Brain->WindingUpAbility != INDEX_NONE, bWindsUp);
		TestEqual(FString::Printf(TEXT("%s: what was announced in its first thought"), *Name), FString::Join(Heard, TEXT(", ")),
				  FString(bWindsUp ? TEXT("begins") : TEXT("begins, lands")));
		for (int32 Step = 0; bWindsUp && Step < 400 && !Brain->LandWindUpIfDue(); ++Step)
		{
			World->TimeSeconds += 0.01;
		}
		TestEqual(FString::Printf(TEXT("%s: and by the time it landed"), *Name), FString::Join(Heard, TEXT(", ")),
				  FString(TEXT("begins, lands")));
		Events->OnCreatureBeginsAttack.Clear();
		Events->OnSkillUsed.Clear();
	};
	Try(ACataclysmGunnerCharacter::StaticClass(), 1200.0f, /*bWindsUp=*/true);
	Try(ACataclysmSuccubusCharacter::StaticClass(), 600.0f, /*bWindsUp=*/false);
	return true;
}

/** A creature speaks with the voice of the pack its body came from. */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSoundVoiceTest, "Cataclysm.Sound.AVoiceBelongsToTheBodysArtPack",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmSoundVoiceTest::RunTest(const FString&)
{
	const TPair<const TCHAR*, const TCHAR*> Bodies[] = {
		{TEXT("ParagonRampage"), TEXT("Brute")},	   {TEXT("ParagonGrux"), TEXT("AbyssalWarden")},
		{TEXT("ParagonSevarog"), TEXT("Gatekeeper")},  {TEXT("ParagonCountess"), TEXT("Succubus")},
		{TEXT("ParagonIggyScorch"), TEXT("Hellhound")}, {TEXT("ParagonTerra"), TEXT("Shieldbearer")},
		{TEXT("ParagonSparrow"), TEXT("Archer")},	   {TEXT("ParagonFengMao"), TEXT("Legionary")},
		{TEXT("ParagonMurdock"), TEXT("Gunner")},	   {TEXT("ParagonSerath"), TEXT("Diver")},
		{TEXT("ParagonKwang"), TEXT("Centurion")},	   {TEXT("ParagonGreystone"), TEXT("Warlord")},
	};
	int32 Voices = 0;
	for (const TPair<const TCHAR*, const TCHAR*>& Body : Bodies)
	{
		const FString Mesh = FString::Printf(TEXT("/Game/%s/Characters/Any/Body.Body"), Body.Key);
		for (const bool bDeath : {false, true})
		{
			const FCataclysmSoundCue* Cue = FCataclysmSoundCues::VoiceFor(Mesh, bDeath);
			const FString Expected =
				FString::Printf(TEXT("Voice_%s_%s"), Body.Value, bDeath ? TEXT("Death") : TEXT("Attack"));
			TestEqual(*Mesh, Cue ? FString(Cue->Name) : FString(TEXT("none")), Expected);
			Voices += Cue ? 1 : 0;
		}
	}
	int32 InTheTable = 0;
	for (const FCataclysmSoundCue& Cue : FCataclysmSoundCues::All())
	{
		InTheTable += Cue.Bus == ECataclysmSoundBus::Voice ? 1 : 0;
	}
	TestEqual(TEXT("every voice in the table belongs to one of these bodies"), Voices, InTheTable);
	// A BODY OF OUR OWN COMES FROM NO PACK. Every one that is to speak is asked for by the path it is worn from.
	for (int32 Hound = 0; Hound < FCataclysmHellhoundBodies::Count; ++Hound)
	{
		const FString Mesh = FCataclysmHellhoundBodies::MeshPath(Hound);
		for (const bool bDeath : {false, true})
		{
			const FCataclysmSoundCue* const Cue = FCataclysmSoundCues::VoiceFor(Mesh, bDeath);
			TestEqual(FString::Printf(TEXT("**THE HOUND'S OWN BODIES KEEP ITS VOICE**: %s"), *Mesh), Cue ? FString(Cue->Name) : FString(TEXT("none")),
					  FString(bDeath ? TEXT("Voice_Hellhound_Death") : TEXT("Voice_Hellhound_Attack")));
		}
	}
	for (const TCHAR* Silent : {TEXT("/Game/Models/Imp/SK_Imp_1.SK_Imp_1"), TEXT("/Game/Wraith/Mesh/SK_Wraith.SK_Wraith"), TEXT("/Game/ParagonGru/Body.Body"), TEXT("")})
	{
		TestNull(*FString::Printf(TEXT("control: no voice for '%s'"), Silent), FCataclysmSoundCues::VoiceFor(Silent, true));
	}
	return true;
}

/** A real creature's ability and its death each ask for its voice, and one out of earshot asks for none. */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSoundBruteTest, "Cataclysm.Sound.ABruteSpeaksWhenItStrikesAndWhenItDies",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmSoundBruteTest::RunTest(const FString&)
{
	using namespace CataclysmSoundTest;
	FListening Room;
	ACataclysmBruteCharacter* Near = Room.IsUsable() ? Room.AddBrute(FVector(300.0f, 0.0f, 0.0f)) : nullptr;
	ACataclysmBruteCharacter* Far =
		Room.IsUsable() ? Room.AddBrute(FVector(UCataclysmSounds::EarshotCm + 500.0f, 0.0f, 0.0f)) : nullptr;
	if (!TestNotNull(TEXT("set-up: a near Brute"), Near) || !TestNotNull(TEXT("set-up: a far Brute"), Far))
	{
		return false;
	}
	if (!Near->GetMesh()->GetSkeletalMeshAsset())
	{
		UCataclysmCombatEvents::NoteCreatureBeginsAttack(Near);
		TestEqual(TEXT("a Brute with no body is silent"), Room.Asked.Num(), 0);
		CataclysmTestSkip::ReportSkippedHalf(*this, TEXT("the Paragon Rampage pack is absent, so the Brute has no body and no voice"));
		return true;
	}
	UCataclysmCombatEvents::NoteCreatureBeginsAttack(Far);
	TestEqual(TEXT("a Brute out of earshot asks for nothing"), Room.Asked.Num(), 0);
	UCataclysmCombatEvents::NoteCreatureBeginsAttack(Near);
	TestEqual(TEXT("the start of its attack asks for the attack voice"), Room.Times(TEXT("Voice_Brute_Attack")), 1);
	UCataclysmCombatEvents::NoteCreatureAbility(Near, 0);
	UCataclysmCombatEvents::NoteDeath(Near);
	TestEqual(TEXT("its death asks for the death voice"), Room.Times(TEXT("Voice_Brute_Death")), 1);
	TestEqual(TEXT("and nothing else was asked for"), Room.Asked.Num(), 2);
	return true;
}

/**
 * The low-health warning begins the moment health is under a fifth, is flat rather than at a place, comes again after its
 * gap while health stays there, and is not asked for at a fifth, above it, or by a dead player. A player who heals and
 * falls again soon after is warned again.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSoundLowHealthTest, "Cataclysm.Sound.LowHealthWarnsBelowAFifthAndRepeats",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmSoundLowHealthTest::RunTest(const FString&)
{
	using namespace CataclysmSoundTest;
	FListening Room;
	const FCataclysmSoundCue* Cue = FCataclysmSoundCues::Find(FCataclysmSoundCues::LowHealth);
	if (!TestTrue(TEXT("set-up: a player and a listener"), Room.IsUsable()) || !TestNotNull(TEXT("set-up: the cue"), Cue))
	{
		return false;
	}
	constexpr float Max = 1000.0f;
	const float Line = Max * UCataclysmLowHealthRelief::HealthShare;
	auto Warnings = [&Room]() { return Room.Times(FCataclysmSoundCues::LowHealth); };

	Room.Sounds->NoteHealth(Max, Max);
	Room.Sounds->NoteHealth(Line, Max);
	Room.Sounds->NoteHealth(0.0f, Max);
	Room.Sounds->NoteHealth(0.0f, 0.0f);
	TestEqual(TEXT("full, exactly a fifth, dead and no health at all: no warning"), Warnings(), 0);

	Room.Sounds->NoteHealth(Line - 1.0f, Max);
	TestEqual(TEXT("just under a fifth warns at once"), Warnings(), 1);
	TestFalse(TEXT("and at no place in the world"), Room.bLastHadAPlace);
	Room.Sounds->NoteHealth(Line - 1.0f, Max);
	TestEqual(TEXT("and does not warn again at once"), Warnings(), 1);

	Room.World->TimeSeconds += Cue->GapSeconds + 0.1;
	Room.Sounds->NoteHealth(Line - 1.0f, Max);
	TestEqual(TEXT("still low after the gap: a second warning"), Warnings(), 2);

	Room.Sounds->NoteHealth(Max, Max);
	Room.Sounds->NoteHealth(Line - 1.0f, Max);
	TestEqual(TEXT("healed and low again in the same moment: not yet"), Warnings(), 2);
	Room.World->TimeSeconds += UCataclysmSounds::WarningRestartSeconds + 0.1;
	Room.Sounds->NoteHealth(Line - 1.0f, Max);
	TestEqual(TEXT("and a second later: a third warning, though the gap has not passed"), Warnings(), 3);
	return true;
}

/** No world's sounds begin by themselves in a test run, and in the game they begin only where one can be heard. */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSoundStartTest, "Cataclysm.Sound.NothingListensByItselfInATest",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmSoundStartTest::RunTest(const FString&)
{
	CataclysmSoundTest::FListening Room;
	if (!TestTrue(TEXT("set-up: a world with a listener"), Room.IsUsable()))
	{
		return false;
	}
	TestFalse(TEXT("the listener had not started by itself"), Room.bStartedByItself);
	TestTrue(TEXT("a game world with a sound device listens"), UCataclysmSounds::ShouldListen(true, true, false));
	TestFalse(TEXT("not in a test run"), UCataclysmSounds::ShouldListen(true, true, true));
	TestFalse(TEXT("not without a sound device"), UCataclysmSounds::ShouldListen(true, false, false));
	TestFalse(TEXT("not in an editor world"), UCataclysmSounds::ShouldListen(false, true, false));

	// CALLED FOR REAL, WITH NO HOOK: with no device, or no file, the answer is nothing, and no crash.
	Room.Sounds->PlayHookForTests = nullptr;
	const FCataclysmSoundCue Gone{TEXT("Gone"), ECataclysmSoundBus::Combat, TEXT("/Game/NoSuchPack/NoSuchSound_"),
								  TEXT("01"), 1.0f, -20.0f, 0.0f, 0.0f};
	TestNull(TEXT("a file that is not there plays nothing"), Room.Sounds->Play(Gone, nullptr));
	return true;
}

/**
 * A marker an enemy draws on the ground asks for the warning sound, whichever of the four shapes it is. An aura's ring,
 * ground that already hurts, a marker too small to be drawn, the player's own and that of a creature on the player's side
 * ask for none.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSoundMarkerTest, "Cataclysm.Sound.AnEnemysMarkerOnTheGroundWarns",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmSoundMarkerTest::RunTest(const FString&)
{
	using namespace CataclysmSoundTest;
	using FMarker = ACataclysmTelegraphMarker;
	FListening Room;
	ACataclysmBruteCharacter* Brute = Room.IsUsable() ? Room.AddBrute(FVector(300.0f, 0.0f, 0.0f)) : nullptr;
	ACataclysmBruteCharacter* Friend = Room.IsUsable() ? Room.AddBrute(FVector(-300.0f, 0.0f, 0.0f)) : nullptr;
	if (!TestNotNull(TEXT("set-up: a Brute"), Brute) || !TestNotNull(TEXT("set-up: another"), Friend))
	{
		return false;
	}
	Friend->SetGenericTeamId(UCataclysmTeams::IdFor(ECataclysmTeam::Players));
	const FVector At(300.0f, 0.0f, 0.0f);
	const FVector Far(900.0f, 0.0f, 0.0f);

	FMarker::ShowAuraRing(Brute, At, 400.0f, TEXT("#FF0000"));
	FMarker::ShowGroundHazard(Brute, At, At, 200.0f, FLinearColor::Red);
	FMarker::ShowCircle(Brute, At, 1.0f, 1.0f);
	FMarker::ShowCircle(Room.Player, At, 200.0f, 1.0f);
	FMarker::ShowCircle(Friend, At, 200.0f, 1.0f);
	TestEqual(TEXT("a ring, burning ground, a speck, the player's marker and a friend's warn of nothing"),
			  Room.Asked.Num(), 0);

	TArray<float> Reach;
	Reach.Init(300.0f, 16);
	const TFunction<const FMarker*()> Shapes[] = {
		[&]() { return FMarker::ShowCircle(Brute, At, 200.0f, 1.0f); },
		[&]() { return FMarker::ShowLine(Brute, At, Far, 100.0f, 1.0f); },
		[&]() { return FMarker::ShowCone(Brute, At, FVector::ForwardVector, 300.0f, 90.0f, 1.0f); },
		[&]() { return FMarker::ShowReach(Brute, At, Reach, 1.0f); },
	};
	int32 Drawn = 0;
	for (const TFunction<const FMarker*()>& Show : Shapes)
	{
		TestNotNull(TEXT("set-up: the shape is drawn"), Show());
		++Drawn;
		TestEqual(FString::Printf(TEXT("shape %d warns once"), Drawn), Room.Times(FCataclysmSoundCues::GroundMarker), Drawn);
		TestTrue(TEXT("at a place in the world"), Room.bLastHadAPlace);
		Room.World->TimeSeconds += 1.0;
	}
	TestEqual(TEXT("and nothing else was asked for"), Room.Asked.Num(), Drawn);
	return true;
}

/** A real quick cast, begun by a Corrupted Sentinel's own brain, asks for the cast sound and not for the marker's. */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSoundQuickCastTest, "Cataclysm.Sound.ABoltBeingCastAsksForTheCastSound",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmSoundQuickCastTest::RunTest(const FString&)
{
	using namespace CataclysmSoundTest;
	FListening Room;
	if (!TestTrue(TEXT("set-up: a player and a listener"), Room.IsUsable()))
	{
		return false;
	}
	FActorSpawnParameters Anywhere;
	Anywhere.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	ACataclysmCorruptedSentinelCharacter* Sentinel = Room.World->SpawnActor<ACataclysmCorruptedSentinelCharacter>(
		FVector(1000.0f, 0.0f, 0.0f), FRotator::ZeroRotator, Anywhere);
	// SOMETHING ON THE PLAYER'S SIDE 3 M FROM IT, which is where it casts its bolt.
	ACataclysmBruteCharacter* Target = Room.AddBrute(FVector(20000.0f, 20000.0f, 0.0f));
	ACataclysmEnemyController* Brain = Sentinel ? Cast<ACataclysmEnemyController>(Sentinel->GetController()) : nullptr;
	if (!TestNotNull(TEXT("set-up: a Sentinel's brain"), Brain) || !TestNotNull(TEXT("set-up: a target"), Target))
	{
		return false;
	}
	Target->SetGenericTeamId(UCataclysmTeams::IdFor(ECataclysmTeam::Players));
	Target->SetActorLocation(FVector(1300.0f, 0.0f, Target->GetActorLocation().Z));

	TestEqual(TEXT("set-up: it winds up"), static_cast<int32>(Brain->Think()),
			  static_cast<int32>(ECataclysmBrainAction::WindingUp));
	TestEqual(TEXT("set-up: its bolt"), Brain->WindingUpAbility,
			  static_cast<int32>(ACataclysmCorruptedSentinelCharacter::SiegeBoltAbility));
	TestEqual(TEXT("one cast sound as it begins"), Room.Times(FCataclysmSoundCues::QuickCast), 1);
	TestEqual(TEXT("and no marker sound"), Room.Times(FCataclysmSoundCues::GroundMarker), 0);
	return true;
}

/** A Diver marks its own landing as its dive begins: one warning sound, the marker's, and no cast sound beside it. */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSoundOwnMarkerTest, "Cataclysm.Sound.AnAttackThatMarksItsOwnGroundWarnsOnce",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmSoundOwnMarkerTest::RunTest(const FString&)
{
	using namespace CataclysmSoundTest;
	FListening Room;
	if (!TestTrue(TEXT("set-up: a player and a listener"), Room.IsUsable()))
	{
		return false;
	}
	FActorSpawnParameters Anywhere;
	Anywhere.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	ACataclysmDiverCharacter* Diver = Room.World->SpawnActor<ACataclysmDiverCharacter>(
		FVector(1500.0f, 0.0f, 0.0f), FRotator::ZeroRotator, Anywhere);
	// SOMETHING ON THE PLAYER'S SIDE 7 M FROM IT, which is inside the dive's range; the player is outside it.
	ACataclysmBruteCharacter* Target = Room.AddBrute(FVector(20000.0f, 20000.0f, 0.0f));
	ACataclysmEnemyController* Brain = Diver ? Cast<ACataclysmEnemyController>(Diver->GetController()) : nullptr;
	if (!TestNotNull(TEXT("set-up: a Diver's brain"), Brain) || !TestNotNull(TEXT("set-up: a target"), Target))
	{
		return false;
	}
	Target->SetGenericTeamId(UCataclysmTeams::IdFor(ECataclysmTeam::Players));
	Target->SetActorLocation(FVector(2200.0f, 0.0f, Target->GetActorLocation().Z));

	TestEqual(TEXT("set-up: it winds up"), static_cast<int32>(Brain->Think()),
			  static_cast<int32>(ECataclysmBrainAction::WindingUp));
	TestEqual(TEXT("set-up: its dive"), Brain->WindingUpAbility, static_cast<int32>(ACataclysmDiverCharacter::DiveAbility));
	TestEqual(TEXT("set-up: it drew its own circle"), Diver->OwnMarkers.Num(), 1);
	TestEqual(TEXT("one marker sound"), Room.Times(FCataclysmSoundCues::GroundMarker), 1);
	TestEqual(TEXT("and no cast sound"), Room.Times(FCataclysmSoundCues::QuickCast), 0);
	return true;
}

/** An enemy out of earshot that marks the ground under the player is heard, from its own side and not from far away. */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSoundFarWarningTest, "Cataclysm.Sound.AWarningIsHeardHoweverFarAwayTheEnemyStands",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmSoundFarWarningTest::RunTest(const FString&)
{
	using namespace CataclysmSoundTest;
	FListening Room;
	ACataclysmBruteCharacter* Near = Room.IsUsable() ? Room.AddBrute(FVector(0.0f, 300.0f, 0.0f)) : nullptr;
	ACataclysmBruteCharacter* Far =
		Room.IsUsable() ? Room.AddBrute(FVector(UCataclysmSounds::EarshotCm + 500.0f, 0.0f, 0.0f)) : nullptr;
	if (!TestNotNull(TEXT("set-up: a near Brute"), Near) || !TestNotNull(TEXT("set-up: a far Brute"), Far))
	{
		return false;
	}
	const FVector Player = Room.Player->GetActorLocation();

	ACataclysmTelegraphMarker::ShowCircle(Far, Player, 200.0f, 1.0f);
	TestEqual(TEXT("the far one's marker is heard"), Room.Times(FCataclysmSoundCues::GroundMarker), 1);
	TestEqual(TEXT("from as far as a sound is at full volume"), FVector::Dist(Room.LastPlace, Player),
			  static_cast<double>(UCataclysmSounds::FullVolumeCm), 1.0);
	const FVector Heard = (Room.LastPlace - Player).GetSafeNormal();
	const FVector Stands = (Far->GetActorLocation() - Player).GetSafeNormal();
	TestTrue(TEXT("and from the side it stands on"), Heard.Equals(Stands, 0.001));

	Room.World->TimeSeconds += 1.0;
	ACataclysmTelegraphMarker::ShowCircle(Near, Player, 200.0f, 1.0f);
	TestEqual(TEXT("the near one's is heard"), Room.Times(FCataclysmSoundCues::GroundMarker), 2);
	TestTrue(TEXT("from where it stands"), Room.LastPlace.Equals(Near->GetActorLocation(), 1.0));
	return true;
}

/** The ring round the fallen Psyker and Mirror Split's landing marks warn of no attack: they are drawn, and silent. */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSoundNoAttackTest, "Cataclysm.Sound.AMarkThatWarnsOfNoAttackIsSilent",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmSoundNoAttackTest::RunTest(const FString&)
{
	using namespace CataclysmSoundTest;
	FListening Room;
	if (!TestTrue(TEXT("set-up: a player and a listener"), Room.IsUsable()))
	{
		return false;
	}
	FActorSpawnParameters Anywhere;
	Anywhere.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	ACataclysmPsykerCharacter* Boss = Room.World->SpawnActor<ACataclysmPsykerCharacter>(
		FVector(1000.0f, 0.0f, 0.0f), FRotator::ZeroRotator, Anywhere);
	if (!TestNotNull(TEXT("set-up: the Psyker"), Boss))
	{
		return false;
	}
	Boss->SetHealth(100000.0f);
	const auto Marks = [&Room]()
	{
		int32 Count = 0;
		for (TActorIterator<ACataclysmTelegraphMarker> It(Room.World); It; ++It)
		{
			++Count;
		}
		return Count;
	};

	const int32 BeforeTheFall = Marks();
	TestTrue(TEXT("set-up: it rises"), Boss->Ascend());
	TestTrue(TEXT("set-up: it falls"), Boss->BeginTheFall());
	TestEqual(TEXT("set-up: the ring is drawn"), Marks() - BeforeTheFall, 1);
	TestEqual(TEXT("and is silent"), Room.Times(FCataclysmSoundCues::GroundMarker), 0);

	const int32 BeforeTheSplit = Marks();
	TestTrue(TEXT("set-up: it splits"), Boss->BeginMirrorSplit());
	TestEqual(TEXT("set-up: a ring and a line for each body"), Marks() - BeforeTheSplit,
			  2 * ACataclysmPsykerCharacter::MirrorSplitBodyCount);
	TestEqual(TEXT("and they are silent"), Room.Times(FCataclysmSoundCues::GroundMarker), 0);

	// CONTROL: a circle of the same boss that does warn is heard.
	ACataclysmTelegraphMarker::ShowCircle(Boss, FVector(500.0f, 0.0f, 0.0f), 200.0f, 1.0f);
	TestEqual(TEXT("control: its attack's circle is heard"), Room.Times(FCataclysmSoundCues::GroundMarker), 1);
	return true;
}

/**
 * A warning is never held back because other warnings are playing: with both kinds asked for as often as their gaps
 * allow, for ten seconds, each one starts. And while one plays, the other five buses are turned down.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSoundTelegraphTest, "Cataclysm.Sound.AWarningAlwaysHasAPlaceAndTheRestIsTurnedDown",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmSoundTelegraphTest::RunTest(const FString&)
{
	FCataclysmSoundLimiter Limiter;
	int32 Kinds = 0;
	int32 Refused = 0;
	TMap<const FCataclysmSoundCue*, double> Next;
	for (double Now = 0.0; Now < 10.0; Now += 0.01)
	{
		for (const FCataclysmSoundCue& Cue : FCataclysmSoundCues::All())
		{
			if (Cue.Bus == ECataclysmSoundBus::Telegraph && Now >= Next.FindRef(&Cue))
			{
				Refused += Limiter.TryStart(Cue, Now) ? 0 : 1;
				// A hundredth over the gap, so that rounding does not decide it.
				Next.Add(&Cue, Now + Cue.GapSeconds + 0.01);
			}
		}
	}
	for (const FCataclysmSoundCue& Cue : FCataclysmSoundCues::All())
	{
		Kinds += Cue.Bus == ECataclysmSoundBus::Telegraph ? 1 : 0;
	}
	TestEqual(TEXT("set-up: two kinds of warning"), Kinds, 2);
	TestEqual(TEXT("none was refused"), Refused, 0);

	const USoundMix* Mix = FCataclysmSoundBuses::Ducking();
	TestEqual(TEXT("five buses are turned down"), Mix->SoundClassEffects.Num(), static_cast<int32>(ECataclysmSoundBus::Count) - 1);
	for (const FSoundClassAdjuster& Each : Mix->SoundClassEffects)
	{
		TestTrue(TEXT("not the warnings' own"),
				 Each.SoundClassObject != FCataclysmSoundBuses::ClassOf(ECataclysmSoundBus::Telegraph));
		TestEqual(TEXT("to the figure"), Each.VolumeAdjuster, FCataclysmSoundBuses::DuckedTo);
	}
	return true;
}

/** Six sound classes under one master, and the three volumes reach the classes they are named for. */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSoundBusesTest, "Cataclysm.Sound.TheThreeVolumesReachTheirBuses",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmSoundBusesTest::RunTest(const FString&)
{
	constexpr int32 Buses = static_cast<int32>(ECataclysmSoundBus::Count);
	USoundClass* Master = FCataclysmSoundBuses::Master();
	if (!TestNotNull(TEXT("the master class"), Master))
	{
		return false;
	}
	TestEqual(TEXT("six under the master"), Master->ChildClasses.Num(), Buses);
	for (int32 Index = 0; Index < Buses; ++Index)
	{
		const USoundClass* Class = FCataclysmSoundBuses::ClassOf(static_cast<ECataclysmSoundBus>(Index));
		TestTrue(TEXT("each bus's parent is the master"), Class && Class->ParentClass == Master);
	}

	UCataclysmGameUserSettings* Settings = NewObject<UCataclysmGameUserSettings>();
	Settings->SetToDefaults();
	ON_SCOPE_EXIT
	{
		Settings->SetToDefaults();
		FCataclysmSoundBuses::ApplyVolumes(*Settings);
	};
	Settings->StepVolume(ECataclysmVolume::Master, -1);
	for (int32 Press = 0; Press < 3; ++Press)
	{
		Settings->StepVolume(ECataclysmVolume::Combat, -1);
	}
	for (int32 Press = 0; Press < 12; ++Press)
	{
		Settings->StepVolume(ECataclysmVolume::Voices, -1);
	}
	FCataclysmSoundBuses::ApplyVolumes(*Settings);
	auto VolumeOf = [](const ECataclysmSoundBus Bus) { return FCataclysmSoundBuses::ClassOf(Bus)->Properties.Volume; };
	TestEqual(TEXT("Master one step down is 0.9"), Master->Properties.Volume, 0.9f, 0.001f);
	TestEqual(TEXT("Combat three steps down is 0.7"), VolumeOf(ECataclysmSoundBus::Combat), 0.7f, 0.001f);
	TestEqual(TEXT("Voices twelve steps down stops at 0"), VolumeOf(ECataclysmSoundBus::Voice), 0.0f, 0.001f);
	TestEqual(TEXT("the player's own warnings follow Master alone"), VolumeOf(ECataclysmSoundBus::PlayerState), 1.0f, 0.001f);
	TestEqual(TEXT("and so do an attack's"), VolumeOf(ECataclysmSoundBus::Telegraph), 1.0f, 0.001f);
	return true;
}

/**
 * The pause screen has three volume rows under the Interface size row, in the order Master, Combat, Voices. A press moves
 * its own volume by 10, writes its line, applies it and saves; Louder at 100% stays there.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSoundPauseRowsTest, "Cataclysm.Sound.ThePauseScreensVolumeRowsStepAndSave",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmSoundPauseRowsTest::RunTest(const FString&)
{
	using FScreen = UCataclysmPauseScreenWidget;
	int32 Saves = 0;
	UCataclysmGameUserSettings::SaveHookForTests = [&Saves]() { ++Saves; };
	UCataclysmGameUserSettings* Settings = NewObject<UCataclysmGameUserSettings>();
	Settings->SetToDefaults();
	ON_SCOPE_EXIT
	{
		UCataclysmGameUserSettings::SaveHookForTests = nullptr;
		Settings->SetToDefaults();
		FCataclysmSoundBuses::ApplyVolumes(*Settings);
	};
	FScreen* Screen = NewObject<FScreen>();
	if (!TestNotNull(TEXT("set-up: a pause screen"), Screen) || !TestTrue(TEXT("set-up: it initialises"), Screen->Initialize()))
	{
		return false;
	}
	Screen->SetInterfaceSettings(Settings);
	Screen->BuildTreeIfNeeded();

	const UWidget* SizeLine = Screen->WidgetTree->FindWidget(FScreen::InterfaceSizeLineName);
	const UPanelWidget* Column = SizeLine ? SizeLine->GetParent()->GetParent() : nullptr;
	if (!TestNotNull(TEXT("set-up: the column the rows are in"), Column))
	{
		return false;
	}
	int32 Expected = Column->GetChildIndex(SizeLine->GetParent());
	const TPair<ECataclysmVolume, FString> Rows[] = {
		{ECataclysmVolume::Master, TEXT("Master volume")},
		{ECataclysmVolume::Combat, TEXT("Combat volume")},
		{ECataclysmVolume::Voices, TEXT("Voices volume")},
	};
	for (const TPair<ECataclysmVolume, FString>& Row : Rows)
	{
		++Expected;
		const UWidget* Quieter = Screen->WidgetTree->FindWidget(FScreen::VolumeRowName(Row.Key, TEXT("Quieter")));
		const UWidget* Louder = Screen->WidgetTree->FindWidget(FScreen::VolumeRowName(Row.Key, TEXT("Louder")));
		const UTextBlock* Line =
			Cast<UTextBlock>(Screen->WidgetTree->FindWidget(FScreen::VolumeRowName(Row.Key, TEXT("Line"))));
		if (!TestTrue(*(Row.Value + TEXT(": two buttons and a line")), Quieter && Louder && Line))
		{
			return false;
		}
		const UPanelWidget* Box = Line->GetParent();
		TestTrue(*(Row.Value + TEXT(": Quieter, the line, Louder, in one row")),
				 Box->GetChildIndex(Quieter) == 0 && Box->GetChildIndex(Line) == 1 && Box->GetChildIndex(Louder) == 2);
		TestEqual(*(Row.Value + TEXT(": its place in the column")), Column->GetChildIndex(Box), Expected);

		const int32 SavesBefore = Saves;
		TestEqual(*(Row.Value + TEXT(": Louder at 100% stays")), Screen->PressVolume(Row.Key, 1), 100);
		TestEqual(*(Row.Value + TEXT(": Quieter gives 90%")), Screen->PressVolume(Row.Key, -1), 90);
		TestEqual(*(Row.Value + TEXT(": the line says so")), Line->GetText().ToString(), Row.Value + TEXT(" 90%"));
		TestEqual(*(Row.Value + TEXT(": each press saved")), Saves - SavesBefore, 2);
	}
	TestEqual(TEXT("each press moved its own volume only"), Settings->GetVolumePercent(ECataclysmVolume::Master)
		+ Settings->GetVolumePercent(ECataclysmVolume::Combat) + Settings->GetVolumePercent(ECataclysmVolume::Voices), 270);
	TestEqual(TEXT("the press reached the sound class"), FCataclysmSoundBuses::Master()->Properties.Volume, 0.9f, 0.001f);
	return true;
}

/** The three volumes are written to the settings file and read back, in a temporary config cache that reaches no disk. */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSoundSavedTest, "Cataclysm.Sound.TheVolumesAreSavedAndReadBack",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmSoundSavedTest::RunTest(const FString&)
{
	const FString File = TEXT("CataclysmSoundTest.ini");
	FConfigCacheIni Cache(EConfigCacheType::Temporary);
	Cache.Add(File, FConfigFile());

	const ECataclysmVolume Volumes[] = {ECataclysmVolume::Master, ECataclysmVolume::Combat, ECataclysmVolume::Voices};
	UCataclysmGameUserSettings* Saver = NewObject<UCataclysmGameUserSettings>();
	Saver->SetToDefaults();
	for (int32 Index = 0; Index < 3; ++Index)
	{
		for (int32 Press = 0; Press <= Index; ++Press)
		{
			Saver->StepVolume(Volumes[Index], -1);
		}
	}
	Saver->SaveConfig(CPF_Config, *File, &Cache, /*bAllowCopyToDefaultObject=*/false);

	UCataclysmGameUserSettings* Reader = NewObject<UCataclysmGameUserSettings>();
	Reader->SetToDefaults();
	TestEqual(TEXT("control: the reader starts at 100"), Reader->GetVolumePercent(ECataclysmVolume::Voices), 100);
	UObject::FLoadConfigParams Params;
	Params.ConfigSystem = &Cache;
	Params.Filename = File;
	Reader->LoadConfig(Params);
	TestEqual(TEXT("Master is read back"), Reader->GetVolumePercent(ECataclysmVolume::Master), 90);
	TestEqual(TEXT("Combat is read back"), Reader->GetVolumePercent(ECataclysmVolume::Combat), 80);
	TestEqual(TEXT("Voices is read back"), Reader->GetVolumePercent(ECataclysmVolume::Voices), 70);
	return true;
}

#endif // WITH_AUTOMATION_TESTS
