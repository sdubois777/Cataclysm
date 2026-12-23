// Copyright Stephen Dubois. All Rights Reserved.

#include "AbilitySystem/CataclysmDeathLooks.h"
#include "AbilitySystem/CataclysmDebuffs.h"
#include "AbilitySystem/CataclysmLodgedWeapon.h"
#include "AbilitySystem/CataclysmSkillBodies.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmSkillVisualRows.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "NiagaraComponent.h"
#include "NiagaraSystem.h"

/**
 * THE LOOKS OF DEATH'S SKILLS (`docs/Skill_Looks.md`, "Death"; the owner's approved page of 2026-12-23): effects of dust, earth and cold edges
 * (`tools/generate_death_effects.py`), and the twelve signs. WHAT IS DRAWN IS AS LARGE AS WHAT IS STRUCK: the sizes come from the place's own
 * figures, which a larger area enlarges.
 *
 * THE SIZES AND SECONDS ARE FIRST FIGURES (2026-12-23), to be judged in pictures at the game's own camera.
 */
namespace CataclysmSkillVisualsDeathFile
{
	using EMoment = ECataclysmVisualMoment;
	using ESize = ECataclysmVisualSize;
	using ESign = ECataclysmDeathSign;
	using FScene = FCataclysmDeathScene;
	using CataclysmSkillVisualRows::StruckAtOnce;

	constexpr const TCHAR* DeathCut = TEXT("/Game/Effects/Systems/Skills/NS_Death_Cut.NS_Death_Cut");
	constexpr const TCHAR* DeathNick = TEXT("/Game/Effects/Systems/Skills/NS_Death_Nick.NS_Death_Nick");
	constexpr const TCHAR* DeathThrust = TEXT("/Game/Effects/Systems/Skills/NS_Death_Thrust.NS_Death_Thrust");
	constexpr const TCHAR* DeathThrough = TEXT("/Game/Effects/Systems/Skills/NS_Death_Through.NS_Death_Through");
	constexpr const TCHAR* DeathGrave = TEXT("/Game/Effects/Systems/Skills/NS_Death_Grave.NS_Death_Grave");
	constexpr const TCHAR* DeathGraveBeside = TEXT("/Game/Effects/Systems/Skills/NS_Death_Grave_Beside.NS_Death_Grave_Beside");
	constexpr const TCHAR* DeathFlies = TEXT("/Game/Effects/Systems/Skills/NS_Death_Flies.NS_Death_Flies");
	constexpr const TCHAR* DeathHem = TEXT("/Game/Effects/Systems/Skills/NS_Death_Hem.NS_Death_Hem");
	constexpr const TCHAR* DeathHourEdge = TEXT("/Game/Effects/Systems/Skills/NS_Death_Hour_Edge.NS_Death_Hour_Edge");
	constexpr const TCHAR* DeathReaped = TEXT("/Game/Effects/Systems/Skills/NS_Death_Reaped.NS_Death_Reaped");
	constexpr const TCHAR* DeathHemline = TEXT("/Game/Effects/Systems/Skills/NS_Death_Hemline.NS_Death_Hemline");
	constexpr const TCHAR* DeathWake = TEXT("/Game/Effects/Systems/Skills/NS_Death_Wake.NS_Death_Wake");
	constexpr const TCHAR* DeathLoose = TEXT("/Game/Effects/Systems/Skills/NS_Death_Loose.NS_Death_Loose");
	constexpr const TCHAR* DeathSweepHalf = TEXT("/Game/Effects/Systems/Skills/NS_Death_Sweep_Half.NS_Death_Sweep_Half");
	constexpr const TCHAR* DeathSweepRound = TEXT("/Game/Effects/Systems/Skills/NS_Death_Sweep_Round.NS_Death_Sweep_Round");
	constexpr const TCHAR* DeathDeviceStrike = TEXT("/Game/Effects/Systems/Skills/NS_Death_Device_Strike.NS_Death_Device_Strike");
	constexpr const TCHAR* DeathDeviceFlare = TEXT("/Game/Effects/Systems/Skills/NS_Death_Device_Flare.NS_Death_Device_Flare");
	constexpr const TCHAR* DeathDevicePull = TEXT("/Game/Effects/Systems/Skills/NS_Death_Device_Pull.NS_Death_Device_Pull");
	constexpr const TCHAR* DeathDeviceWave = TEXT("/Game/Effects/Systems/Skills/NS_Death_Device_Wave.NS_Death_Device_Wave");
	constexpr const TCHAR* DeathDeviceGift = TEXT("/Game/Effects/Systems/Skills/NS_Death_Device_Gift.NS_Death_Device_Gift");
	constexpr const TCHAR* DeathDeviceGiven = TEXT("/Game/Effects/Systems/Skills/NS_Death_Device_Given.NS_Death_Device_Given");
	constexpr const TCHAR* DeathBurst = TEXT("/Game/Effects/Systems/Skills/NS_Death_Burst.NS_Death_Burst");

	// HOW LARGE EACH IS AT SCALE ONE, as `tools/generate_death_effects.py` builds it.
	constexpr float BodyCm = 180.0f;
	constexpr float CutCm = 150.0f;
	constexpr float FliesCm = 400.0f;
	constexpr float HemCm = 400.0f;
	constexpr float HourCm = 800.0f;
	constexpr float HemlineCm = 200.0f;
	constexpr float WakeCm = 100.0f;
	constexpr float SweepCm = 250.0f;
	constexpr float PullCm = 500.0f;
	constexpr float WaveCm = 1500.0f;
	constexpr float BurstCm = 100.0f;

	/** The game asks for none of these names itself: they are where this file keeps effects that it plays when a look calls for them. */
	constexpr EMoment OutOfTheChest = EMoment::Finish;
	constexpr EMoment SecondWound = EMoment::Fester;
	constexpr EMoment WeaponFliesBack = EMoment::Step;
	constexpr EMoment DustFromTheHem = EMoment::Round;

	const FName Death(TEXT("Death"));

	double HeightOf(const AActor* Body)
	{
		return Body ? FMath::Max(80.0, 2.0 * Body->GetSimpleCollisionHalfHeight()) : 180.0;
	}

	ACharacter* EnemyOf(const FScene& Scene)
	{
		return const_cast<ACharacter*>(Cast<ACharacter>(Scene.Place.Body));
	}

	/** One sign by itself, held by this look. */
	void ShowSign(const FScene& Scene, const FCataclysmDeathSignAsk& Ask, const FCataclysmModelHold& Holds = {})
	{
		Scene.Shown.Add(FCataclysmDeathSigns::Show(Scene.User, MakeArrayView(&Ask, 1), Holds));
	}

	// ---------------------------------------------------------------- what several skills show

	/** Grey rot round the wound for as long as this look lasts. A quarter of the body, so that a large one shows it as well as a small one. */
	void RotTheWound(const FScene& Scene, float Share = 0.24f)
	{
		ACharacter* Enemy = EnemyOf(Scene);
		USkeletalMeshComponent* Body = Enemy ? Enemy->GetMesh() : nullptr;
		if (!Body)
		{
			return;
		}
		FCataclysmDeathSigns::Rot(*Body, Scene.Place.At, static_cast<float>(HeightOf(Enemy)) * Share, 0.0f);
		Scene.Shown.AtTheEnd([Rots = TWeakObjectPtr<USkeletalMeshComponent>(Body)]
		{
			if (Rots.IsValid())
			{
				FCataclysmDeathSigns::EndRot(*Rots);
			}
		});
	}

	/** Linen on the arms until this enemy is no longer weakened. ASKED BY ITSELF, because the rot of the same blow lasts longer. */
	void LinenWhileWeakened(const FScene& Scene)
	{
		ACharacter* Enemy = EnemyOf(Scene);
		if (!Enemy)
		{
			return;
		}
		TArray<TWeakObjectPtr<ACataclysmModelLook>> Linen;
		for (ACataclysmModelLook* One : FCataclysmDeathSigns::LinenOnTheArmsOf(Scene.User, *Enemy, 0.0f))
		{
			Scene.Shown.Add(One);
			Linen.Add(One);
		}
		Scene.Shown.Every(0.2f, [Linen, Who = TWeakObjectPtr<AActor>(Enemy)](ACataclysmDeathShown&)
		{
			if (Who.IsValid() && UCataclysmSkillEffects::HasTag(Who.Get(), UCataclysmDebuffs::WeakenTag()))
			{
				return;
			}
			for (const TWeakObjectPtr<ACataclysmModelLook>& One : Linen)
			{
				if (One.IsValid())
				{
					One->Close();
				}
			}
		});
	}

	/** A trap or a gadget strikes with a bony arm and a copy of the user's weapon. WHAT IT GIVES THE USER is no blow, so no arm comes out for it. */
	void ArmOutOfADevice(const FScene& Scene)
	{
		constexpr double AtTheUserCm = 60.0;
		if (FVector::Dist2D(Scene.Place.Toward, Scene.User.GetActorLocation()) < AtTheUserCm)
		{
			return;
		}
		const ACharacter* Body = Cast<ACharacter>(&Scene.User);
		Scene.Shown.Add(FCataclysmDeathSigns::ArmOutOf(Scene.User, Scene.Place.At, Scene.Place.Toward,
													   Body ? FCataclysmSkillBodies::WeaponInTheHand(*Body, Scene.SkillRow) : nullptr));
	}

	// ---------------------------------------------------------------- the Dagger

	/** Grave Shroud: linen round the wearer, dust from its hem each second, and a pale edge for the five seconds in which every hit is from behind. */
	void Shroud(const FScene& Scene)
	{
		constexpr float PulsesEverySeconds = 1.0f;
		constexpr float PaleSeconds = 5.0f;
		const USceneComponent* On = Scene.Shown.On();
		const AActor* Wearer = On ? On->GetOwner() : nullptr;
		if (!Wearer)
		{
			return;
		}
		Scene.Shown.Add(FCataclysmDeathSigns::LinenRound(Scene.User, *Wearer));
		if (const ACharacter* Body = Wearer == &Scene.User ? Cast<ACharacter>(&Scene.User) : nullptr)
		{
			FCataclysmDeathSigns::PaleEdge(*Body, PaleSeconds);
			Scene.Shown.AtTheEnd([Its = TWeakObjectPtr<const ACharacter>(Body)]
			{
				if (Its.IsValid())
				{
					FCataclysmDeathSigns::EndPaleEdge(*Its);
				}
			});
		}
		Scene.Shown.Every(PulsesEverySeconds, [Whose = TWeakObjectPtr<const AActor>(&Scene.User), Row = Scene.SkillRow, Radius = Scene.Place.RadiusCm](ACataclysmDeathShown& Shown)
		{
			const AActor* Its = Whose.Get();
			if (const USceneComponent* Now = Its ? Shown.On() : nullptr)
			{
				FCataclysmVisualPlace Puffs;
				Puffs.At = Puffs.Toward = Now->GetComponentLocation();
				Puffs.RadiusCm = Radius;
				FCataclysmSkillVisuals::Play(Its, Row, DustFromTheHem, Death, Puffs);
			}
		});
	}

	void ShroudedRot(const FScene& Scene)
	{
		RotTheWound(Scene);
	}

	/** Where each enemy was wounded last, so that a second stab of one use is seen beside the first. */
	TMap<TWeakObjectPtr<const AActor>, double>& StabbedAt()
	{
		static TMap<TWeakObjectPtr<const AActor>, double> Last;
		return Last;
	}

	/** Gravepoint: rot, earth out of the chest when it came from behind, and what an enchantment adds. */
	void Gravepoint(const FScene& Scene)
	{
		/** Longer than two stabs of one use are apart, and far shorter than the skill's own wait of 8 seconds. */
		constexpr double OneUseSeconds = 1.6;
		ACharacter* Enemy = EnemyOf(Scene);
		if (!Enemy)
		{
			return;
		}
		RotTheWound(Scene);
		// `Toward` IS THE SIDE THE BLOW CAME FROM, also for one that a trap or a gadget made.
		const FVector From = Enemy->GetActorLocation() + (Scene.Place.Toward - Scene.Place.At).GetSafeNormal2D() * 200.0;
		if (UCataclysmSkillEffects::IsBehindFrom(From, Enemy))
		{
			FCataclysmVisualPlace Chest;
			Chest.At = Enemy->GetActorLocation();
			Chest.Toward = Chest.At + (Chest.At - From);
			Chest.Body = Enemy;
			Chest.bFromADevice = Scene.Place.bFromADevice;
			FCataclysmSkillVisuals::Play(&Scene.User, Scene.SkillRow, OutOfTheChest, Death, Chest);
		}
		// STRUCK TWICE BY ONE USE (its enchantment): a second wound beside the first.
		TMap<TWeakObjectPtr<const AActor>, double>& Last = StabbedAt();
		for (auto It = Last.CreateIterator(); It; ++It)
		{
			if (!It.Key().IsValid())
			{
				It.RemoveCurrent();
			}
		}
		const double Now = Scene.World.GetTimeSeconds();
		const double* Before = Last.Find(Enemy);
		if (Before && Now >= *Before && Now - *Before < OneUseSeconds)
		{
			FCataclysmSkillVisuals::BeginWound(Scene.User, *Enemy, Scene.SkillRow, Death, From, {UCataclysmDebuffs::NecrosisTag()}, SecondWound);
		}
		Last.Add(Enemy, Now);
		// THROWN (its other enchantment): the dagger stands in the wound for its seconds, and then it tears out and flies back.
		Scene.Shown.Every(0.1f, [Who = TWeakObjectPtr<AActor>(Enemy), Whose = TWeakObjectPtr<const AActor>(&Scene.User), Row = Scene.SkillRow,
								 bStood = false](ACataclysmDeathShown&) mutable
		{
			const AActor* Its = Whose.Get();
			if (!Who.IsValid() || !Its)
			{
				return;
			}
			const bool bStands = UCataclysmLodgedWeapon::In(Who.Get()) != nullptr;
			if (bStood && !bStands)
			{
				FCataclysmVisualPlace Way;
				Way.At = Who->GetActorLocation() + FVector(0.0, 0.0, 20.0);
				Way.Toward = Its->GetActorLocation() + FVector(0.0, 0.0, 20.0);
				FCataclysmSkillVisuals::Play(Its, Row, WeaponFliesBack, Death, Way);
			}
			bStood = bStands;
		});
	}

	/** Reaping Hour, on each enemy as the blow lands: its shadow cuts it. As long as the enemy is tall, and never so long that it hides another. */
	void ShadowCuts(const FScene& Scene)
	{
		const ACharacter* Enemy = EnemyOf(Scene);
		if (!Enemy)
		{
			return;
		}
		FCataclysmDeathSignAsk Shadow;
		Shadow.Sign = ESign::Hour;
		Shadow.At = Enemy->GetActorLocation();
		Shadow.Toward = Scene.Place.Toward != Scene.Place.At ? Scene.Place.Toward : Scene.User.GetActorLocation();
		Shadow.LengthCm = static_cast<float>(FMath::Clamp(HeightOf(Enemy) * 1.05, 120.0, 320.0));
		Shadow.SizeCm = static_cast<float>(FMath::Clamp(Enemy->GetSimpleCollisionRadius() * 2.0, 50.0, 160.0));
		Shadow.Seconds = 0.7f;
		ShowSign(Scene, Shadow);
	}

	void ReapedWound(const FScene& Scene)
	{
		RotTheWound(Scene);
		LinenWhileWeakened(Scene);
	}

	/** Veilstep's two cloths. THE HEM REACHES AS FAR AS IT CUTS. */
	void ClothOver(const FScene& Scene, bool bRises)
	{
		FCataclysmDeathSignAsk Cloth;
		Cloth.Sign = ESign::Cloth;
		Cloth.bRises = bRises;
		Cloth.At = Scene.Place.At;
		Cloth.Toward = Scene.Place.At + Scene.User.GetActorForwardVector();
		Cloth.LengthCm = FMath::Max(60.0f, Scene.Place.RadiusCm);
		Cloth.SizeCm = static_cast<float>(HeightOf(&Scene.User));
		Cloth.Seconds = bRises ? 1.1f : 1.25f;
		ShowSign(Scene, Cloth);
	}

	void ClothDrops(const FScene& Scene)
	{
		ClothOver(Scene, false);
	}

	void ClothRises(const FScene& Scene)
	{
		ClothOver(Scene, true);
	}

	/** A step from enemy to enemy (its enchantment): the cloth folds where the user stood and opens where the user stands. */
	void ClothOnTheWay(const FScene& Scene)
	{
		// ONLY FOR THE STEPS: a single Veilstep draws both of its own at `Leave` and `Arrive`, and its line ends short of the body.
		if (Scene.Place.Body)
		{
			return;
		}
		FCataclysmDeathSignAsk Cloth;
		Cloth.Sign = ESign::Cloth;
		Cloth.bRises = true;
		Cloth.At = Scene.Place.At;
		Cloth.Toward = Scene.Place.Toward;
		// CLOSE ROUND THE BODY: such a step strikes the one enemy it comes out behind.
		Cloth.LengthCm = 130.0f;
		Cloth.SizeCm = static_cast<float>(HeightOf(&Scene.User));
		Cloth.Seconds = 0.8f;
		ShowSign(Scene, Cloth);
	}

	/** The Wraith Knife. HILT FIRST ON ITS WAY BACK: it keeps pointing the way it was thrown, while its shot turns round. */
	void KnifeFlies(const FScene& Scene)
	{
		USceneComponent* Shot = Scene.Shown.On();
		if (!Shot)
		{
			return;
		}
		FCataclysmDeathSignAsk Knife;
		Knife.Sign = ESign::Knife;
		Knife.At = Shot->GetComponentLocation();
		Knife.Toward = Knife.At + Shot->GetForwardVector();
		Knife.LengthCm = 78.0f;
		ACataclysmModelLook* Made = FCataclysmDeathSigns::Show(Scene.User, MakeArrayView(&Knife, 1), {Shot});
		if (Made && Made->GetRootComponent())
		{
			const FRotator Thrown = Made->GetActorRotation();
			Made->GetRootComponent()->SetUsingAbsoluteRotation(true);
			Made->SetActorRotation(Thrown);
		}
		Scene.Shown.Add(Made);
		// ITS WAKE STREAMS BACK FROM IT BOTH WAYS, so that turns with the shot. Everything a shot wears is set upright as it is put on.
		TArray<USceneComponent*> Worn;
		Shot->GetChildrenComponents(/*bIncludeAllDescendants=*/false, Worn);
		for (USceneComponent* One : Worn)
		{
			UNiagaraComponent* Effect = Cast<UNiagaraComponent>(One);
			if (Effect && Effect->GetAsset() && Effect->GetAsset()->GetPathName() == DeathWake)
			{
				Effect->SetUsingAbsoluteRotation(false);
				Effect->SetRelativeRotation(FRotator::ZeroRotator);
			}
		}
	}

	/** Every enemy the knife passed: its soul hangs half out, away from where the knife came from. */
	void SoulOut(const FScene& Scene)
	{
		ACharacter* Enemy = EnemyOf(Scene);
		USkeletalMeshComponent* Soul = Enemy ? FCataclysmDeathSigns::SoulOutOf(*Enemy, Scene.Place.At - Scene.Place.Toward) : nullptr;
		if (Soul)
		{
			Scene.Shown.AtTheEnd([Its = TWeakObjectPtr<USkeletalMeshComponent>(Soul)]
			{
				if (Its.IsValid())
				{
					FCataclysmDeathSigns::PutTheSoulBack(*Its);
				}
			});
		}
	}

	constexpr FCataclysmSkillVisual Effects[] = {
		{TEXT("Death_Dagger_Basic"), EMoment::Way, DeathCut, ESize::Length, CutCm, 6},
		{TEXT("Death_Dagger_Basic"), EMoment::Hit, DeathNick, ESize::Body, BodyCm, StruckAtOnce},

		// Grave Shroud. ITS RADIUS IS DRAWN EACH SECOND, as the rot is given.
		{TEXT("Death_Dagger_Support"), DustFromTheHem, DeathHem, ESize::Radius, HemCm, 4},

		// Gravepoint. A thin line and earth back out of the wound; the trickle until the rot ends.
		{TEXT("Death_Dagger_Heavy"), EMoment::Hit, DeathThrust, ESize::Body, BodyCm, StruckAtOnce},
		{TEXT("Death_Dagger_Heavy"), EMoment::Wound, DeathGrave, ESize::Body, BodyCm, StruckAtOnce},
		{TEXT("Death_Dagger_Heavy"), OutOfTheChest, DeathThrough, ESize::Body, BodyCm, StruckAtOnce},
		{TEXT("Death_Dagger_Heavy"), SecondWound, DeathGraveBeside, ESize::Body, BodyCm, StruckAtOnce},
		{TEXT("Death_Dagger_Heavy"), WeaponFliesBack, DeathFlies, ESize::Length, FliesCm, 4},

		// Reaping Hour.
		{TEXT("Death_Dagger_Ultimate"), EMoment::Way, DeathHourEdge, ESize::Radius, HourCm, 3},
		{TEXT("Death_Dagger_Ultimate"), EMoment::Hit, DeathReaped, ESize::Body, BodyCm, StruckAtOnce},

		// Veilstep.
		{TEXT("Death_Dagger_Movement"), EMoment::Leave, DeathHemline, ESize::Radius, HemlineCm, 4},
		{TEXT("Death_Dagger_Movement"), EMoment::Arrive, DeathHemline, ESize::Radius, HemlineCm, 4},
		{TEXT("Death_Dagger_Movement"), EMoment::Hit, DeathNick, ESize::Body, BodyCm, StruckAtOnce},

		// Wraith Knife.
		{TEXT("Death_Dagger_Special"), EMoment::Flight, DeathWake, ESize::Radius, WakeCm, 8},
		{TEXT("Death_Dagger_Special"), EMoment::Hit, DeathLoose, ESize::Body, BodyCm, StruckAtOnce},

		// WHAT ANY TRAP OR GADGET SHOWS that casts a skill of Death's, and any strike that was widened.
		{TEXT("Death_Device"), EMoment::DeviceStrikes, DeathDeviceStrike, ESize::Body, BodyCm, StruckAtOnce},
		{TEXT("Death_Device"), EMoment::DeviceFlares, DeathDeviceFlare, ESize::Body, BodyCm, 6},
		{TEXT("Death_Device"), EMoment::DevicePulls, DeathDevicePull, ESize::Radius, PullCm, 6},
		{TEXT("Death_Device"), EMoment::DeviceWave, DeathDeviceWave, ESize::Radius, WaveCm, 4},
		{TEXT("Death_Device"), EMoment::DeviceBursts, DeathBurst, ESize::Radius, BurstCm, 6},
		{TEXT("Death_Device"), EMoment::DeviceGives, DeathDeviceGift, ESize::Length, FliesCm, 4},
		{TEXT("Death_Device"), EMoment::DeviceGiven, DeathDeviceGiven, ESize::Body, BodyCm, 3},
		{TEXT("Death_AnyStrike"), EMoment::HalfRound, DeathSweepHalf, ESize::Radius, SweepCm, 6},
		{TEXT("Death_AnyStrike"), EMoment::AllRound, DeathSweepRound, ESize::Radius, SweepCm, 6},
	};

	// FOUR OF THESE WAIT FOR A CALL in the shared code (2026-12-23): an aura's `Cursed`, a shot's `Hit` and `Wound`, and `Leave` and `Arrive` of the
	// step to the knife.
	const FCataclysmDeathLook Signs[] = {
		{TEXT("Death_Dagger_Support"), EMoment::While, &Shroud, ESign::Linen, FCataclysmDeathSigns::EdgeMaterial},
		{TEXT("Death_Dagger_Support"), EMoment::Cursed, &ShroudedRot, ESign::Count, FCataclysmDeathSigns::BodyMaterial},
		{TEXT("Death_Dagger_Heavy"), EMoment::Wound, &Gravepoint, ESign::Count, FCataclysmDeathSigns::BodyMaterial},
		{TEXT("Death_Dagger_Ultimate"), EMoment::Hit, &ShadowCuts, ESign::Hour},
		{TEXT("Death_Dagger_Ultimate"), EMoment::Wound, &ReapedWound, ESign::Linen, FCataclysmDeathSigns::BodyMaterial},
		{TEXT("Death_Dagger_Movement"), EMoment::Leave, &ClothDrops, ESign::Cloth},
		{TEXT("Death_Dagger_Movement"), EMoment::Arrive, &ClothRises, ESign::Cloth},
		{TEXT("Death_Dagger_Movement"), EMoment::Way, &ClothOnTheWay, ESign::Cloth},
		{TEXT("Death_Dagger_Special"), EMoment::Flight, &KnifeFlies, ESign::Knife},
		// ITS ENCHANTMENT TAKES THE USER TO THE KNIFE: out of one cloth and into another.
		{TEXT("Death_Dagger_Special"), EMoment::Leave, &ClothDrops, ESign::Cloth},
		{TEXT("Death_Dagger_Special"), EMoment::Arrive, &ClothRises, ESign::Cloth},
		{TEXT("Death_Dagger_Special"), EMoment::Wound, &SoulOut, ESign::Count, FCataclysmDeathSigns::SoulMaterial},
		{TEXT("Death_Device"), EMoment::DeviceStrikes, &ArmOutOfADevice, ESign::Arm, FCataclysmDeathSigns::CopyMaterial},
	};
}

TConstArrayView<FCataclysmSkillVisual> CataclysmSkillVisualRows::Death()
{
	return CataclysmSkillVisualsDeathFile::Effects;
}

TConstArrayView<FCataclysmDeathLook> CataclysmSkillVisualRows::DeathSigns()
{
	return CataclysmSkillVisualsDeathFile::Signs;
}
