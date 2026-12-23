// Copyright Stephen Dubois. All Rights Reserved.

#include "AbilitySystem/CataclysmClassResourceAttributeSet.h"
#include "AbilitySystem/CataclysmCommand.h"
#include "AbilitySystem/CataclysmDeathGraves.h"
#include "AbilitySystem/CataclysmDeathLooks.h"
#include "AbilitySystem/CataclysmDebuffs.h"
#include "AbilitySystem/CataclysmLodgedWeapon.h"
#include "AbilitySystem/CataclysmSilence.h"
#include "AbilitySystem/CataclysmSkillBodies.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmSkillVisualRows.h"
#include "AbilitySystem/CataclysmTargeting.h"
#include "AbilitySystem/CataclysmTerrain.h"
#include "AbilitySystemComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/DecalComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "TimerManager.h"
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
	constexpr const TCHAR* DeathPall = TEXT("/Game/Effects/Systems/Skills/NS_Death_Pall.NS_Death_Pall");
	constexpr const TCHAR* DeathHew = TEXT("/Game/Effects/Systems/Skills/NS_Death_Hew.NS_Death_Hew");
	constexpr const TCHAR* DeathRattle = TEXT("/Game/Effects/Systems/Skills/NS_Death_Rattle.NS_Death_Rattle");
	constexpr const TCHAR* DeathDrag = TEXT("/Game/Effects/Systems/Skills/NS_Death_Drag.NS_Death_Drag");
	constexpr const TCHAR* DeathCrumble = TEXT("/Game/Effects/Systems/Skills/NS_Death_Crumble.NS_Death_Crumble");
	constexpr const TCHAR* DeathSwath = TEXT("/Game/Effects/Systems/Skills/NS_Death_Swath.NS_Death_Swath");
	constexpr const TCHAR* DeathSplit = TEXT("/Game/Effects/Systems/Skills/NS_Death_Split.NS_Death_Split");
	constexpr const TCHAR* DeathCollapse = TEXT("/Game/Effects/Systems/Skills/NS_Death_Collapse.NS_Death_Collapse");
	constexpr const TCHAR* DeathCrumbs = TEXT("/Game/Effects/Systems/Skills/NS_Death_Crumbs.NS_Death_Crumbs");
	constexpr const TCHAR* DeathMouth = TEXT("/Game/Effects/Systems/Skills/NS_Death_Mouth.NS_Death_Mouth");
	constexpr const TCHAR* DeathEarth = TEXT("/Game/Effects/Systems/Skills/NS_Death_Earth.NS_Death_Earth");
	constexpr const TCHAR* DeathBreath = TEXT("/Game/Effects/Systems/Skills/NS_Death_Breath.NS_Death_Breath");
	constexpr const TCHAR* DeathRimeOff = TEXT("/Game/Effects/Systems/Skills/NS_Death_Rime_Off.NS_Death_Rime_Off");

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
	constexpr float PallCm = 1000.0f;
	constexpr float HewCm = 240.0f;
	constexpr float RattleCm = 500.0f;
	constexpr float DragCm = 200.0f;
	constexpr float SwathCm = 400.0f;
	constexpr float SplitCm = 400.0f;
	constexpr float CollapseCm = 500.0f;
	constexpr float BreathCm = 400.0f;

	/** The game asks for none of these names itself: they are where this file keeps effects that it plays when a look calls for them. */
	constexpr EMoment OutOfTheChest = EMoment::Finish;
	constexpr EMoment SecondWound = EMoment::Fester;
	constexpr EMoment WeaponFliesBack = EMoment::Step;
	constexpr EMoment DustFromTheHem = EMoment::Round;
	constexpr EMoment RimeOnTheFloor = EMoment::Round;
	constexpr EMoment RimeCracksOff = EMoment::Rupture;
	constexpr EMoment BreathToTheUser = EMoment::Rupture;
	constexpr EMoment EarthInTheMouth = EMoment::Fester;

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

	/** Which linen each enemy wears. ONE SET FOR EACH, however many skills have weakened it. */
	TMap<TWeakObjectPtr<const AActor>, TArray<TWeakObjectPtr<ACataclysmModelLook>>>& Wearing()
	{
		static TMap<TWeakObjectPtr<const AActor>, TArray<TWeakObjectPtr<ACataclysmModelLook>>> All;
		return All;
	}

	bool WearsLinen(const AActor& Enemy)
	{
		const TArray<TWeakObjectPtr<ACataclysmModelLook>>* Its = Wearing().Find(&Enemy);
		return Its && Its->ContainsByPredicate([](const TWeakObjectPtr<ACataclysmModelLook>& One) { return One.IsValid() && !One->IsEnding(); });
	}

	void PutLinenOn(const AActor& User, const ACharacter& Enemy, ACataclysmDeathShown& Shown)
	{
		if (WearsLinen(Enemy))
		{
			return;
		}
		for (auto It = Wearing().CreateIterator(); It; ++It)
		{
			if (!It.Key().IsValid())
			{
				It.RemoveCurrent();
			}
		}
		TArray<TWeakObjectPtr<ACataclysmModelLook>>& Its = Wearing().FindOrAdd(&Enemy);
		Its.Reset();
		for (ACataclysmModelLook* One : FCataclysmDeathSigns::LinenOnTheArmsOf(User, Enemy, 0.0f))
		{
			Shown.Add(One);
			Its.Add(One);
		}
	}

	/** TWO BODIES A FRAME and the others a moment later: linen for twelve at once took 3 ms of one frame, measured 2026-12-23. */
	float LinenWaits()
	{
		static uint64 Frame = 0;
		static int32 Bodies = 0;
		if (Frame != GFrameCounter)
		{
			Frame = GFrameCounter;
			Bodies = 0;
		}
		return static_cast<float>(Bodies++ / 2) / 30.0f;
	}

	/**
	 * Linen on the arms until this enemy is no longer weakened. ASKED BY ITSELF, because the rot of the same blow lasts longer; and put on again
	 * when the look of another skill took its own away and this one's still weakens.
	 */
	void LinenWhileWeakened(const FScene& Scene)
	{
		ACharacter* Enemy = EnemyOf(Scene);
		if (!Enemy)
		{
			return;
		}
		if (const float Waits = LinenWaits(); Waits <= 0.0f)
		{
			PutLinenOn(Scene.User, *Enemy, Scene.Shown);
		}
		else
		{
			FTimerHandle Then;
			Scene.World.GetTimerManager().SetTimer(Then, FTimerDelegate::CreateWeakLambda(&Scene.Shown,
				[Shown = &Scene.Shown, Who = TWeakObjectPtr<ACharacter>(Enemy), Whose = TWeakObjectPtr<const AActor>(&Scene.User)]
				{
					if (!Shown->IsEnding() && Who.IsValid() && Whose.IsValid() && UCataclysmSkillEffects::HasTag(Who.Get(), UCataclysmDebuffs::WeakenTag()))
					{
						PutLinenOn(*Whose, *Who, *Shown);
					}
				}), Waits, /*bLoop=*/false);
		}
		Scene.Shown.Every(0.2f, [Who = TWeakObjectPtr<ACharacter>(Enemy), Whose = TWeakObjectPtr<const AActor>(&Scene.User)](ACataclysmDeathShown& Shown)
		{
			if (!Who.IsValid())
			{
				return;
			}
			if (UCataclysmSkillEffects::HasTag(Who.Get(), UCataclysmDebuffs::WeakenTag()))
			{
				if (Whose.IsValid())
				{
					PutLinenOn(*Whose, *Who, Shown);
				}
				return;
			}
			if (const TArray<TWeakObjectPtr<ACataclysmModelLook>>* Its = Wearing().Find(Who.Get()))
			{
				for (const TWeakObjectPtr<ACataclysmModelLook>& One : *Its)
				{
					if (One.IsValid())
					{
						One->Close();
					}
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

	// ---------------------------------------------------------------- the Greataxe

	/** The rusted bell round the neck of one of the user's own dead. ITS BODY MAY COME LATER than the minion does, while its files are read. */
	void BellAtTheThroat(const FScene& Scene)
	{
		const auto Hang = [](const AActor& Wearer, ACataclysmDeathShown& Shown)
		{
			const ACharacter* Its = Cast<ACharacter>(&Wearer);
			USkeletalMeshComponent* Body = Its ? Its->GetMesh() : nullptr;
			if (Body && Body->GetSkeletalMeshAsset() && Shown.Signs() == 0)
			{
				Shown.Add(FCataclysmDeathGraves::BellOn(Wearer, *Body, 0.0f));
			}
		};
		const USceneComponent* On = Scene.Shown.On();
		if (!On || !On->GetOwner())
		{
			return;
		}
		Hang(*On->GetOwner(), Scene.Shown);
		if (Scene.Shown.Signs() == 0)
		{
			Scene.Shown.Every(0.25f, [Hang](ACataclysmDeathShown& Shown)
			{
				const USceneComponent* Now = Shown.On();
				if (Now && Now->GetOwner())
				{
					Hang(*Now->GetOwner(), Shown);
				}
			});
		}
	}

	/** Rime over the floor as wide as the rattle reaches. `At` IS THE FIRST ENEMY IT TOOK, round which the skill counts its radius. */
	void RimeOver(const FScene& Scene, const FVector& At)
	{
		FCataclysmVisualPlace Floor;
		Floor.At = Floor.Toward = At;
		Floor.RadiusCm = Scene.Place.RadiusCm;
		Floor.bFromADevice = Scene.Place.bFromADevice;
		FCataclysmSkillVisuals::Play(&Scene.User, Scene.SkillRow, RimeOnTheFloor, Death, Floor);
	}

	void Rattles(const FScene& Scene)
	{
		RimeOver(Scene, Scene.Place.Toward);
	}

	/** CAST BY A TRAP OR A GADGET THE SHAKING OF THE AXE IS NOT ASKED FOR, so the rime comes with the first enemy it takes in a frame. */
	void RattlesFromADevice(const FScene& Scene)
	{
		static uint64 LastFrame = 0;
		if (Scene.Place.bFromADevice && Scene.Place.Body && LastFrame != GFrameCounter)
		{
			LastFrame = GFrameCounter;
			RimeOver(Scene, Scene.Place.Body->GetActorLocation());
		}
	}

	/** The string of bones round its neck and rime at its feet, for as long as it carries the curse. */
	void Rattled(const FScene& Scene)
	{
		/** What the skill's own row states (`game/Data/WeaponSkills.csv`). */
		constexpr float SlowedByPercent = 20.0f;
		ACharacter* Enemy = EnemyOf(Scene);
		if (!Enemy)
		{
			return;
		}
		Scene.Shown.Add(FCataclysmDeathGraves::StringRound(Scene.User, *Enemy, 0.0f));
		USkeletalMeshComponent* Body = Enemy->GetMesh();
		if (!Body)
		{
			return;
		}
		FCataclysmDeathSigns::Rime(*Body, FCataclysmDeathSigns::RimeFor(SlowedByPercent), 0.0f);
		Scene.Shown.AtTheEnd([Its = TWeakObjectPtr<USkeletalMeshComponent>(Body), Whose = TWeakObjectPtr<const AActor>(&Scene.User), Row = Scene.SkillRow]
		{
			const AActor* Wearer = Its.IsValid() ? Its->GetOwner() : nullptr;
			if (!Wearer)
			{
				return;
			}
			FCataclysmDeathSigns::EndRime(*Its);
			if (Whose.IsValid() && !UCataclysmSkillEffects::IsDead(Wearer))
			{
				FCataclysmVisualPlace Legs;
				Legs.At = Legs.Toward = Wearer->GetActorLocation();
				Legs.Body = Wearer;
				FCataclysmSkillVisuals::Play(Whose.Get(), Row, RimeCracksOff, Death, Legs);
			}
		});
	}

	/** Its enchantment: the strings pull tight and drag their wearers. */
	void DraggedByTheNeck(const FScene& Scene)
	{
		if (const ACharacter* Enemy = EnemyOf(Scene))
		{
			const FVector To = Enemy->GetActorLocation() + (Scene.Place.Toward - Scene.Place.At);
			Scene.Shown.Add(FCataclysmDeathGraves::StringRound(Scene.User, *Enemy, 0.55f, &To));
		}
	}

	/** The grass that stands before a user until the axe comes. */
	TMap<TWeakObjectPtr<const AActor>, TWeakObjectPtr<ACataclysmModelLook>>& Standing()
	{
		static TMap<TWeakObjectPtr<const AActor>, TWeakObjectPtr<ACataclysmModelLook>> All;
		return All;
	}

	/** Half of the 160 degrees Grim Swath states. */
	constexpr float SwathHalfDegrees = 80.0f;

	/** TALLER THE MORE FERVOUR THE USER HOLDS, because each makes the blow stronger: from the shin to the hip. */
	float GrassFor(const AActor& User)
	{
		constexpr float LowCm = 38.0f;
		constexpr float HighCm = 98.0f;
		float Share = 0.0f;
		if (const UAbilitySystemComponent* Its = UCataclysmTargeting::AbilitySystemOf(const_cast<AActor*>(&User)))
		{
			const float Most = Its->GetNumericAttribute(UCataclysmClassResourceAttributeSet::GetMaxClassResourceAttribute());
			Share = Most > 0.0f ? Its->GetNumericAttribute(UCataclysmClassResourceAttributeSet::GetClassResourceAttribute()) / Most : 0.0f;
		}
		return FMath::Lerp(LowCm, HighCm, FMath::Clamp(Share, 0.0f, 1.0f));
	}

	/**
	 * As the swing begins, dead grass shoots up as far as it will reach. THIS LOOK IS ENDED AS THE BLOW FALLS, a moment before the blow is drawn, so the
	 * grass is not held by it: it goes by itself when no blow has mown it shortly after, because the swing was given up. A TRAP OR A GADGET swings
	 * at once, and its grass comes with its blow.
	 */
	void GrassStands(const FScene& Scene)
	{
		constexpr float WaitsForTheBlowSeconds = 0.15f;
		if (Scene.Place.bFromADevice)
		{
			return;
		}
		TMap<TWeakObjectPtr<const AActor>, TWeakObjectPtr<ACataclysmModelLook>>& All = Standing();
		for (auto It = All.CreateIterator(); It; ++It)
		{
			if (!It.Key().IsValid() || !It.Value().IsValid())
			{
				It.RemoveCurrent();
			}
		}
		// THE PLACE IT IS TOLD IS THE MIDDLE of the strike to come, half way from the user's feet to its far end.
		const FVector Feet = Scene.Place.At * 2.0 - Scene.Place.Toward;
		ACataclysmModelLook* Grass = FCataclysmDeathGraves::GrassBefore(Scene.User, Feet, Scene.Place.Toward, Scene.Place.RadiusCm, SwathHalfDegrees,
																		GrassFor(Scene.User), 0.0f);
		if (!Grass)
		{
			return;
		}
		All.Add(&Scene.User, Grass);
		Scene.Shown.AtTheEnd([Its = TWeakObjectPtr<ACataclysmModelLook>(Grass), Whose = TWeakObjectPtr<const AActor>(&Scene.User)]
		{
			UWorld* World = Its.IsValid() ? Its->GetWorld() : nullptr;
			if (!World)
			{
				return;
			}
			FTimerHandle Then;
			World->GetTimerManager().SetTimer(Then, FTimerDelegate::CreateWeakLambda(Its.Get(), [Its, Whose]
			{
				const TWeakObjectPtr<ACataclysmModelLook>* Still = Standing().Find(Whose);
				if (Still && *Still == Its)
				{
					Standing().Remove(Whose);
					Its->Close();
				}
			}), WaitsForTheBlowSeconds, /*bLoop=*/false);
		});
	}

	/** And as it lands, the axe goes through that. WHAT NOBODY SAW GROW stands there already: a trap's, a copy's, and every one while the swing's
	 *  beginning is not asked for. */
	void GrassIsMown(const FScene& Scene)
	{
		constexpr float StubbleStandsSeconds = 1.1f;
		ACataclysmModelLook* Grass = nullptr;
		if (!Scene.Place.bFromADevice)
		{
			TWeakObjectPtr<ACataclysmModelLook> Before;
			Standing().RemoveAndCopyValue(&Scene.User, Before);
			Grass = Before.IsValid() && !Before->IsEnding() ? Before.Get() : nullptr;
		}
		if (!Grass)
		{
			const float Reach = static_cast<float>(FVector::Dist2D(Scene.Place.At, Scene.Place.Toward));
			Grass = FCataclysmDeathGraves::GrassBefore(Scene.User, Scene.Place.At, Scene.Place.Toward, Reach, SwathHalfDegrees, GrassFor(Scene.User), StubbleStandsSeconds,
													   /*bStandsAlready=*/true);
		}
		if (Grass)
		{
			FCataclysmDeathGraves::Mow(*Grass);
			Scene.Shown.Add(Grass);
		}
	}

	/** Who dies of it gives its breath to the user: "Every enemy it kills gives you 2 more Fervour". */
	void BreathOfTheKilled(const FScene& Scene)
	{
		const ACharacter* Enemy = EnemyOf(Scene);
		if (!Enemy)
		{
			return;
		}
		const auto Breathe = [Row = Scene.SkillRow, bDevice = Scene.Place.bFromADevice](const AActor& User, const FVector& From)
		{
			FCataclysmVisualPlace Way;
			Way.At = From;
			Way.Toward = User.GetActorLocation();
			Way.bFromADevice = bDevice;
			FCataclysmSkillVisuals::Play(&User, Row, BreathToTheUser, Death, Way);
		};
		const FVector From = Enemy->GetActorLocation() + FVector(0.0, 0.0, 30.0);
		if (UCataclysmSkillEffects::IsDead(Enemy))
		{
			Breathe(Scene.User, From);
			return;
		}
		// THE DEATH MAY BE COUNTED A MOMENT AFTER THE BLOW IS DRAWN.
		Scene.Shown.Every(0.05f, [Breathe, From, Who = TWeakObjectPtr<const AActor>(Enemy), Whose = TWeakObjectPtr<const AActor>(&Scene.User), bDone = false](
									 ACataclysmDeathShown&) mutable
		{
			if (!bDone && Whose.IsValid() && (!Who.IsValid() || UCataclysmSkillEffects::IsDead(Who.Get())))
			{
				bDone = true;
				Breathe(*Whose, From);
			}
		});
	}

	/** Its enchantment: ground frozen black with short grey stubble, as wide as it burns those who stand on it. */
	void FrozenGround(const FScene& Scene)
	{
		constexpr float StubbleCm = 15.0f;
		const float Wide = Scene.Place.RadiusCm;
		Scene.Shown.Add(FCataclysmDeathGraves::Earth(Scene.User, Scene.Place.At, Scene.Place.At + FVector::ForwardVector, Wide * 2.0f, Wide * 2.0f, /*bFrozen=*/true, 0.0f));
		Scene.Shown.Add(FCataclysmDeathGraves::GrassOn(Scene.User, Scene.Place.At, Wide, StubbleCm, 0.0f));
	}

	/** Where one of the user's own dead climbs out: a grave as long as its body, its foot toward the user. NOT DEEP, like all but three of Death's. */
	void GraveUnder(const FScene& Scene)
	{
		constexpr double LongShare = 1.12;
		constexpr double WideShare = 0.48;
		constexpr float OpenSeconds = 2.8f;
		const double High = HeightOf(Scene.Place.Body);
		const FVector Toward = Scene.User.GetActorLocation();
		Scene.Shown.Add(FCataclysmDeathGraves::Earth(Scene.User, Scene.Place.At, FVector::Dist2D(Toward, Scene.Place.At) > 20.0 ? Toward : Scene.Place.At + FVector::ForwardVector,
													 static_cast<float>(High * LongShare), static_cast<float>(High * WideShare), /*bFrozen=*/false, OpenSeconds));
	}

	/** Exhume: the user hauls it up on a chain. NOT FROM A TRAP OR A GADGET: the user's hands do nothing then. */
	void HauledUpOnAChain(const FScene& Scene)
	{
		constexpr float HaulsSeconds = 1.25f;
		const ACharacter* User = Cast<ACharacter>(&Scene.User);
		const USkeletalMeshComponent* Body = User ? User->GetMesh() : nullptr;
		if (!Body || Scene.Place.bFromADevice)
		{
			return;
		}
		const FName Hand(TEXT("hand_l"));
		const FVector At = Body->GetBoneIndex(Hand) != INDEX_NONE ? Body->GetBoneLocation(Hand) : User->GetActorLocation() + User->GetActorForwardVector() * 35.0;
		Scene.Shown.Add(FCataclysmDeathGraves::ChainFrom(Scene.User, Scene.Place.At, At, HaulsSeconds));
	}

	/** Open Grave: coffins lean out of its walls until it fills. THEY GO WITH THE PIT, however long that stays. */
	void CoffinsInTheWalls(const FScene& Scene)
	{
		/** For one that no terrain keeps open: what `ACataclysmGroundLook::OpenForAWhile` gives it. */
		constexpr float ForAWhileSeconds = 1.6f;
		constexpr double SamePlaceCm = 120.0;
		ACataclysmTerrain* Pit = nullptr;
		double Nearest = SamePlaceCm;
		for (TActorIterator<ACataclysmTerrain> It(&Scene.World); It; ++It)
		{
			const double Far = FVector::Dist2D(It->GetActorLocation(), Scene.Place.At);
			if (IsValid(*It) && Far < Nearest)
			{
				Nearest = Far;
				Pit = *It;
			}
		}
		FCataclysmModelHold Holds;
		Holds.On = Pit ? Pit->GetRootComponent() : nullptr;
		// NOT HELD BY THIS LOOK, which ends after its own two seconds.
		FCataclysmDeathGraves::CoffinsRound(Scene.User, Scene.Place.At, Scene.Place.RadiusCm, Pit ? 0.0f : ForAWhileSeconds, Holds);
	}

	/** Its enchantment: dry earth fills the mouth of whoever is silenced, and trickles out until it may speak again. */
	void MouthFullOfEarth(const FScene& Scene)
	{
		ACharacter* Enemy = EnemyOf(Scene);
		if (!Enemy)
		{
			return;
		}
		// THE SILENCE MAY BE LAID AFTER THE BLOW IS DRAWN.
		Scene.Shown.Every(0.05f, [Who = TWeakObjectPtr<AActor>(Enemy), Whose = TWeakObjectPtr<const AActor>(&Scene.User), Row = Scene.SkillRow, bDone = false](
									 ACataclysmDeathShown&) mutable
		{
			if (!bDone && Who.IsValid() && Whose.IsValid() && UCataclysmSkillEffects::HasTag(Who.Get(), UCataclysmSilence::SilencedTag()))
			{
				bDone = true;
				FCataclysmSkillVisuals::BeginWound(*Whose, *Who, Row, Death, Whose->GetActorLocation(), {UCataclysmSilence::SilencedTag()}, EarthInTheMouth);
			}
		});
	}

	// ---------------------------------------------------------------- every weapon's aura

	/**
	 * Pall of Ending: a floor without colour that goes with whoever carries it, dull weapons on the user's side, and linen on the enemies that it
	 * weakens. WHO IS INSIDE IS ASKED HERE, four times a second. A MINION THAT CARRIES IT has a banner, and nothing of it is at the user then.
	 */
	void Pall(const FScene& Scene)
	{
		constexpr float AskEverySeconds = 0.25f;
		USceneComponent* On = Scene.Shown.On();
		AActor* Carrier = On ? On->GetOwner() : nullptr;
		const AActor* Commander = Carrier ? UCataclysmCommand::CommanderOf(Carrier) : nullptr;
		const TWeakObjectPtr<const AActor> Leader = Commander ? Commander : &Scene.User;
		if (Commander)
		{
			Scene.Shown.Add(FCataclysmDeathGraves::BannerOn(Scene.User, *Carrier, 0.0f));
		}
		const TWeakObjectPtr<UDecalComponent> Floor = FCataclysmDeathGraves::GreyFloor(Scene.World, On, Scene.Place.At, Scene.Place.RadiusCm);

		const TSharedRef<TSet<TWeakObjectPtr<ACharacter>>> Dulled = MakeShared<TSet<TWeakObjectPtr<ACharacter>>>();
		const auto Ask = [Dulled, Leader, Row = Scene.SkillRow, Radius = Scene.Place.RadiusCm, At = Scene.Place.At](ACataclysmDeathShown& Shown)
		{
			const AActor* Its = Leader.Get();
			if (!Its)
			{
				return;
			}
			const USceneComponent* Now = Shown.On();
			const FVector Middle = Now ? Now->GetComponentLocation() : At;
			TArray<AActor*> Side = UCataclysmCommand::ThingsCommandedBy(Its);
			Side.Insert(const_cast<AActor*>(Its), 0);
			TSet<TWeakObjectPtr<ACharacter>> Inside;
			for (AActor* One : Side)
			{
				ACharacter* Friend = Cast<ACharacter>(One);
				if (Friend && Inside.Num() < ACataclysmModelLook::MostEnemies && FVector::Dist2D(Friend->GetActorLocation(), Middle) <= Radius)
				{
					Inside.Add(Friend);
					if (FCataclysmDeathSigns::Dull(*Friend))
					{
						Dulled->Add(Friend);
					}
				}
			}
			for (auto It = Dulled->CreateIterator(); It; ++It)
			{
				if (!It->IsValid() || !Inside.Contains(*It))
				{
					if (It->IsValid())
					{
						FCataclysmDeathSigns::EndDull(**It);
					}
					It.RemoveCurrent();
				}
			}
			// THE LINEN IS NO PART OF THIS LOOK: it hangs there until five seconds after the enemy left, or after the aura ended.
			TArray<AActor*> Enemies = UCataclysmTargeting::FindEnemiesInSphere(Its->GetWorld(), const_cast<AActor*>(Its), Middle, Radius);
			int32 Dressed = 0;
			for (AActor* Enemy : Enemies)
			{
				if (!IsValid(Enemy) || !UCataclysmSkillEffects::HasTag(Enemy, UCataclysmDebuffs::WeakenTag()))
				{
					continue;
				}
				if (++Dressed > ACataclysmModelLook::MostEnemies)
				{
					break;
				}
				if (!WearsLinen(*Enemy))
				{
					FCataclysmSkillVisuals::BeginWound(*Its, *Enemy, Row, Death, Middle, {UCataclysmDebuffs::WeakenTag()});
				}
			}
		};
		Ask(Scene.Shown);
		Scene.Shown.Every(AskEverySeconds, Ask);
		Scene.Shown.AtTheEnd([Dulled, Floor]
		{
			for (const TWeakObjectPtr<ACharacter>& One : *Dulled)
			{
				if (One.IsValid())
				{
					FCataclysmDeathSigns::EndDull(*One);
				}
			}
			if (Floor.IsValid())
			{
				FCataclysmDeathGraves::LetTheFloorBe(*Floor);
			}
		});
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

		{TEXT("Death_Greataxe_Basic"), EMoment::Way, DeathHew, ESize::Length, HewCm, 4},
		{TEXT("Death_Greataxe_Basic"), EMoment::Hit, DeathNick, ESize::Body, BodyCm, StruckAtOnce},

		// Death Rattle.
		{TEXT("Death_Greataxe_Support"), RimeOnTheFloor, DeathRattle, ESize::Radius, RattleCm, 3},
		{TEXT("Death_Greataxe_Support"), EMoment::Dragged, DeathDrag, ESize::Length, DragCm, StruckAtOnce},
		{TEXT("Death_Greataxe_Support"), EMoment::Rises, DeathCrumble, ESize::Body, BodyCm, StruckAtOnce},
		{TEXT("Death_Greataxe_Support"), RimeCracksOff, DeathRimeOff, ESize::Body, BodyCm, StruckAtOnce},

		// Grim Swath.
		{TEXT("Death_Greataxe_Heavy"), EMoment::Way, DeathSwath, ESize::Length, SwathCm, 4},
		{TEXT("Death_Greataxe_Heavy"), EMoment::Hit, DeathNick, ESize::Body, BodyCm, StruckAtOnce},
		{TEXT("Death_Greataxe_Heavy"), BreathToTheUser, DeathBreath, ESize::Length, BreathCm, StruckAtOnce},

		// Exhume. The cut comes down through the enemy and runs on into the floor.
		{TEXT("Death_Greataxe_Ultimate"), EMoment::Way, DeathSplit, ESize::Length, SplitCm, 3},
		{TEXT("Death_Greataxe_Ultimate"), EMoment::Hit, DeathReaped, ESize::Body, BodyCm, StruckAtOnce},
		{TEXT("Death_Greataxe_Ultimate"), EMoment::Rises, DeathEarth, ESize::Body, BodyCm, 4},

		// Open Grave.
		{TEXT("Death_Greataxe_Movement"), EMoment::Leave, DeathCrumbs, ESize::Body, BodyCm, 3},
		{TEXT("Death_Greataxe_Movement"), EMoment::Ground, DeathCollapse, ESize::Radius, CollapseCm, 3},
		{TEXT("Death_Greataxe_Movement"), EMoment::Hit, DeathNick, ESize::Body, BodyCm, StruckAtOnce},
		{TEXT("Death_Greataxe_Movement"), EarthInTheMouth, DeathMouth, ESize::Body, BodyCm, StruckAtOnce},

		// Shallow Graves.
		{TEXT("Death_Greataxe_Special"), EMoment::Cast, DeathCrumbs, ESize::Body, BodyCm, 3},
		{TEXT("Death_Greataxe_Special"), EMoment::Rises, DeathEarth, ESize::Body, BodyCm, 8},

		// Pall of Ending. Dust breathes out over the floor to its edge, each second as it weakens.
		{TEXT("Death_All_Aura"), EMoment::While, DeathPall, ESize::Radius, PallCm, 8},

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

	// SIX OF THESE WAIT FOR A CALL in the shared code (2026-12-23): an aura's `Cursed`, a shot's `Hit` and `Wound`, `Leave` and `Arrive` of the
	// step to the knife, `Cast` as a strike's swing begins, and `Open` for the ground an enchantment leaves.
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
		{TEXT("Death_Greataxe_Support"), EMoment::Cast, &Rattles},
		{TEXT("Death_Greataxe_Support"), EMoment::Hit, &RattlesFromADevice},
		{TEXT("Death_Greataxe_Support"), EMoment::Cursed, &Rattled, ESign::String, FCataclysmDeathSigns::BodyMaterial},
		{TEXT("Death_Greataxe_Support"), EMoment::Dragged, &DraggedByTheNeck, ESign::String},
		{TEXT("Death_Greataxe_Support"), EMoment::Stands, &BellAtTheThroat, ESign::Bell},
		{TEXT("Death_Greataxe_Heavy"), EMoment::Cast, &GrassStands, ESign::Grass},
		{TEXT("Death_Greataxe_Heavy"), EMoment::Way, &GrassIsMown, ESign::Grass},
		{TEXT("Death_Greataxe_Heavy"), EMoment::Hit, &BreathOfTheKilled, ESign::Count, nullptr, nullptr, 0.5f},
		{TEXT("Death_Greataxe_Heavy"), EMoment::Open, &FrozenGround, ESign::Earth, nullptr, nullptr, 0.0f, ESign::Grass},
		{TEXT("Death_Greataxe_Ultimate"), EMoment::Rises, &GraveUnder, ESign::Earth, nullptr, nullptr, 3.2f},
		{TEXT("Death_Greataxe_Ultimate"), EMoment::Rises, &HauledUpOnAChain, ESign::Chain},
		{TEXT("Death_Greataxe_Movement"), EMoment::Ground, &CoffinsInTheWalls, ESign::Coffin},
		{TEXT("Death_Greataxe_Movement"), EMoment::Hit, &MouthFullOfEarth, ESign::Count, nullptr, nullptr, 0.5f},
		{TEXT("Death_Greataxe_Special"), EMoment::Rises, &GraveUnder, ESign::Earth, nullptr, nullptr, 3.2f},
		{TEXT("Death_Greataxe_Special"), EMoment::Stands, &BellAtTheThroat, ESign::Bell},
		{TEXT("Death_All_Aura"), EMoment::While, &Pall, ESign::Banner, FCataclysmDeathSigns::PallMaterial, FCataclysmDeathSigns::DullMaterial},
		{TEXT("Death_All_Aura"), EMoment::Wound, &LinenWhileWeakened, ESign::Linen, FCataclysmDeathSigns::PoleMaterial},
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
