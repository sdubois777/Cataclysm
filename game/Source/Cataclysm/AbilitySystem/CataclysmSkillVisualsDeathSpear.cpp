// Copyright Stephen Dubois. All Rights Reserved.

#include "AbilitySystem/CataclysmDeathLookParts.h"

#include "AbilitySystem/CataclysmDeathFar.h"
#include "AbilitySystem/CataclysmDeathGrips.h"
#include "AbilitySystem/CataclysmDeathSign.h"
#include "AbilitySystem/CataclysmProjectile.h"
#include "AbilitySystem/CataclysmReadyAssets.h"
#include "AbilitySystem/CataclysmSkillBodies.h"
#include "AbilitySystem/CataclysmSkillVisualRows.h"
#include "Character/CataclysmBodySlide.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/Character.h"
#include "Items/CataclysmWeaponMeshes.h"

/** THE LOOKS OF DEATH'S SPEAR (`docs/Skill_Looks.md`, "Death"): it strikes from far. As `CataclysmSkillVisualsDeathWhip.cpp`. THE SIZES AND SECONDS ARE FIRST FIGURES
 *  (2026-12-26), to be judged in pictures at the game's own camera. */
namespace CataclysmSkillVisualsDeathSpearFile
{
	using EMoment = ECataclysmVisualMoment;
	using ESize = ECataclysmVisualSize;
	using ESign = ECataclysmDeathSign;
	using CataclysmSkillVisualRows::StruckAtOnce;
	using namespace CataclysmDeathLookParts;
	/** By its own name here: the engine has a class called FScene. */
	using FScene = FCataclysmDeathScene;

	constexpr const TCHAR* DeathStab = TEXT("/Game/Effects/Systems/Skills/NS_Death_Stab.NS_Death_Stab");
	constexpr const TCHAR* DeathButt = TEXT("/Game/Effects/Systems/Skills/NS_Death_Butt.NS_Death_Butt");
	constexpr const TCHAR* DeathReap = TEXT("/Game/Effects/Systems/Skills/NS_Death_Reap.NS_Death_Reap");
	constexpr const TCHAR* DeathLanceDust = TEXT("/Game/Effects/Systems/Skills/NS_Death_Lance_Dust.NS_Death_Lance_Dust");
	constexpr const TCHAR* DeathRunsOff = TEXT("/Game/Effects/Systems/Skills/NS_Death_Runs_Off.NS_Death_Runs_Off");
	constexpr const TCHAR* DeathSweepRound = TEXT("/Game/Effects/Systems/Skills/NS_Death_Sweep_Round.NS_Death_Sweep_Round");
	constexpr const TCHAR* DeathSweepHalf = TEXT("/Game/Effects/Systems/Skills/NS_Death_Sweep_Half.NS_Death_Sweep_Half");
	constexpr const TCHAR* DeathRidgeLine = TEXT("/Game/Effects/Systems/Skills/NS_Death_Ridge_Line.NS_Death_Ridge_Line");
	constexpr const TCHAR* DeathSplinters = TEXT("/Game/Effects/Systems/Skills/NS_Death_Splinters.NS_Death_Splinters");
	constexpr const TCHAR* DeathSheds = TEXT("/Game/Effects/Systems/Skills/NS_Death_Sheds.NS_Death_Sheds");

	// HOW LARGE EACH IS AT SCALE ONE, as `tools/generate_death_effects.py` builds it.
	constexpr float StabCm = 300.0f;
	constexpr float ButtCm = 200.0f;
	constexpr float ReapCm = 700.0f;
	constexpr float LanceDustCm = 100.0f;
	/** What a flying lance leaves behind it, and how much of its way each piece covers. */
	constexpr const TCHAR* DeathLanceFalls = TEXT("/Game/Effects/Systems/Skills/NS_Death_Lance_Falls.NS_Death_Lance_Falls");
	constexpr float LanceFallsCm = 200.0f;
	constexpr EMoment FallsBehindIt = EMoment::Ploughed;
	constexpr float SweepCm = 250.0f;
	constexpr float RidgeLineCm = 500.0f;
	constexpr float SplintersCm = 100.0f;

	/** The game asks for this name of none of these skills: it is where this file keeps the dust along a crack that it plays itself. */
	constexpr EMoment DustOutOfTheCrack = EMoment::Ploughed;

	UStaticMeshComponent* SpearOf(const FScene& Scene)
	{
		const ACharacter* User = Cast<ACharacter>(&Scene.User);
		return User ? FCataclysmSkillBodies::WeaponInTheHand(*User, Scene.SkillRow) : nullptr;
	}

	void RimeFor(const FScene& Scene, float SlowedByPercent)
	{
		if (ACharacter* Enemy = EnemyOf(Scene))
		{
			RimeWhileSlowed(Scene, *Enemy, SlowedByPercent);
		}
	}

	/** Grim Reach and Pale Vault. THEIR ROWS STATE 30 of a hundred. */
	void RimeOnTheLegs(const FScene& Scene)
	{
		RimeFor(Scene, 30.0f);
	}

	/** The enemy it vaulted over: grey runs out from the wound in its back, over a third of its height. PALE VAULT ROTS NOBODY, so it goes by itself. */
	void WoundInTheBack(const FScene& Scene)
	{
		const ACharacter* Enemy = EnemyOf(Scene);
		if (USkeletalMeshComponent* Body = Enemy ? Enemy->GetMesh() : nullptr)
		{
			FCataclysmDeathSigns::Rot(*Body, Scene.Place.At, static_cast<float>(HeightOf(Enemy)) * 0.34f, 2.0f);
		}
	}

	/** Pale Rider. ITS ROW STATES 50: the rime climbs to the hips. */
	void RimeToTheHips(const FScene& Scene)
	{
		RimeFor(Scene, 50.0f);
	}

	// ---------------------------------------------------------------- Grim Reach

	/** The vertebrae come out of the end of the spear. THE ROW STATES three metres. */
	void BonesPushItForward(const FScene& Scene)
	{
		constexpr float FartherCm = 300.0f;
		if (UStaticMeshComponent* Spear = Cast<UStaticMeshComponent>(Scene.Shown.On()))
		{
			Scene.Shown.Add(FCataclysmDeathFar::ReachOutOf(Scene.User, *Spear, FartherCm));
		}
	}

	/** Its enchantment: they have slid back, and only their stump sits round the head while the spear is held short. */
	void StumpRoundTheHead(const FScene& Scene)
	{
		constexpr float StumpCm = 2.0f;
		if (UStaticMeshComponent* Spear = SpearOf(Scene))
		{
			Scene.Shown.Add(FCataclysmDeathFar::ReachOutOf(Scene.User, *Spear, StumpCm));
			// NOT ON THE NEXT WEAPON: taking the spear off ends the buff, which begins the short grip, and the hand's component stays when its model
			// changes. What the short grip DOES goes on for its seconds.
			constexpr float AskEverySeconds = 0.1f;
			Scene.Shown.Every(AskEverySeconds, [Hand = TWeakObjectPtr<const UStaticMeshComponent>(Spear), Was = TWeakObjectPtr<const UStaticMesh>(Spear->GetStaticMesh())](ACataclysmDeathShown& Shown)
			{
				if (!Hand.IsValid() || !Was.IsValid() || Hand->GetStaticMesh() != Was.Get())
				{
					Shown.End();
				}
			});
		}
	}

	// ---------------------------------------------------------------- Reaping Arc

	void Mows(const FScene& Scene, float ReachCm, float HalfDegrees)
	{
		Scene.Shown.Add(FCataclysmDeathFar::ReaperMows(Scene.User, Scene.Place.At, Scene.Place.Toward, ReachCm, HalfDegrees));
	}

	/** THE ROW STATES 120 degrees. The place says how far. */
	void BladeMows(const FScene& Scene)
	{
		Mows(Scene, static_cast<float>(FVector::Dist2D(Scene.Place.At, Scene.Place.Toward)), 60.0f);
	}

	/** Its enchantments, whose places are a round of a radius. */
	void BladeMowsHalfRound(const FScene& Scene)
	{
		Mows(Scene, Scene.Place.RadiusCm, 90.0f);
	}

	void BladeMowsAllRound(const FScene& Scene)
	{
		Mows(Scene, Scene.Place.RadiusCm, 180.0f);
	}

	void RotsWhereItMowed(const FScene& Scene)
	{
		RotTheWound(Scene);
	}

	/** Dust and crumbs along both sides of a crack, one place after another as it runs. */
	void DustRunsAlong(const FScene& Scene, const FVector& From, const FVector& To, float ToEachSideCm)
	{
		constexpr double EachCm = 260.0;
		constexpr float AgainEverySeconds = 0.05f;
		const FVector Way = To - From;
		const int32 Many = FMath::Clamp(FMath::CeilToInt(Way.Size2D() / EachCm), 1, 8);
		Scene.Shown.Every(AgainEverySeconds, [From, Way, Many, ToEachSideCm, Row = Scene.SkillRow, bDevice = Scene.Place.bFromADevice, Whose = TWeakObjectPtr<const AActor>(&Scene.User),
											  Done = 0](ACataclysmDeathShown&) mutable
		{
			if (Done >= Many || !Whose.IsValid())
			{
				return;
			}
			FCataclysmVisualPlace Place;
			Place.At = From + Way * ((Done + 0.5) / Many);
			Place.Toward = Place.At + Way.GetSafeNormal2D() * 100.0;
			Place.RadiusCm = ToEachSideCm;
			Place.bFromADevice = bDevice;
			++Done;
			FCataclysmSkillVisuals::Play(Whose.Get(), Row, DustOutOfTheCrack, Death, Place);
		});
	}

	/** 31: the ground breaks open in a line, and a spine of old bone comes up out of it with splinters. THE ROW'S LINE is two metres wide. */
	void SpineBreaksAlongTheLine(const FScene& Scene)
	{
		constexpr float LiesSeconds = 1.5f;
		constexpr double EachCm = 430.0;
		constexpr double RunsCmPerSecond = 5200.0;
		constexpr float ToEachSideCm = 100.0f;
		const FVector From = Scene.Place.At;
		const FVector Way = (Scene.Place.Toward - From).GetSafeNormal2D(UE_SMALL_NUMBER, Scene.User.GetActorForwardVector());
		const double Long = FMath::Max<double>(Scene.Place.RadiusCm, FVector::Dist2D(From, Scene.Place.Toward));
		const FVector Side = FVector::CrossProduct(FVector::UpVector, Way);
		const int32 Many = FMath::Clamp(FMath::CeilToInt(Long / EachCm), 1, 6);
		TArray<FCataclysmDeathSignAsk> Asks;
		for (int32 Index = 0; Index < Many; ++Index)
		{
			// CROOKED: each length starts to the other side of the line.
			const double Aside = (Index % 2 == 0 ? 1.0 : -1.0) * 34.0;
			FCataclysmDeathSignAsk& Bones = Asks.AddDefaulted_GetRef();
			Bones.Sign = ESign::Bones;
			Bones.At = From + Way * (Long * Index / Many) + Side * Aside;
			Bones.Toward = From + Way * (Long * (Index + 1) / Many) - Side * Aside;
			Bones.SizeCm = 17.0f;
			Bones.HighCm = Index + 1 == Many ? 95.0f : 26.0f;
			Bones.Seconds = LiesSeconds;
			Bones.LateSeconds = static_cast<float>(Long * Index / Many / RunsCmPerSecond);
		}
		Scene.Shown.Add(FCataclysmDeathSigns::Show(Scene.User, Asks));
		Scene.Shown.Add(FCataclysmDeathGrips::SplintersFrom(Scene.User, From + Way * Long * 0.5, 240.0f));
		DustRunsAlong(Scene, From, From + Way * Long, ToEachSideCm);
	}

	// ---------------------------------------------------------------- Pale Rider

	void HorseUnderTheUser(const FScene& Scene)
	{
		// IT BREAKS OUT OF THE FLOOR. No charge says that it leaves, so that is played with the horse.
		FCataclysmVisualPlace Breaks;
		Breaks.At = Scene.User.GetActorLocation();
		Breaks.Toward = Breaks.At + Scene.User.GetActorForwardVector() * 100.0;
		Breaks.Body = &Scene.User;
		FCataclysmSkillVisuals::Play(&Scene.User, Scene.SkillRow, EMoment::Leave, Death, Breaks);
		Scene.Shown.Add(FCataclysmDeathFar::SteedUnder(Scene.User));
	}

	/** OUT OF A TRAP OR A GADGET it runs without a rider: once for all whom that struck, from there toward the first of them and as far as the row says. */
	void HorseWithoutARider(const FScene& Scene)
	{
		constexpr double FarthestCm = 1400.0;
		static uint64 LastFrame = 0;
		if (!Scene.Place.bFromADevice || LastFrame == GFrameCounter)
		{
			return;
		}
		LastFrame = GFrameCounter;
		const FVector From = Scene.Place.Toward;
		const FVector Way = (Scene.Place.At - From).GetSafeNormal2D(UE_SMALL_NUMBER, Scene.User.GetActorForwardVector());
		Scene.Shown.Add(FCataclysmDeathFar::SteedRuns(Scene.User, From, From + Way * FarthestCm));
	}

	// ---------------------------------------------------------------- Pale Vault

	/** THE STREAKS ARE AS WIDE AS IT STRIKES. They lie for as long as the row slows, and hurt nobody. */
	void FrostWhereItLands(const FScene& Scene)
	{
		constexpr float LiesSeconds = 4.0f;
		Scene.Shown.Add(FCataclysmDeathFar::FrostFrom(Scene.User, Scene.Place.At, Scene.Place.RadiusCm, LiesSeconds));
	}

	/** 35: the crack runs on, and ribs snap up along both its sides. */
	void RibsSnapUp(const FScene& Scene)
	{
		constexpr float StandSeconds = 1.6f;
		constexpr float ToEachSideCm = 90.0f;
		Scene.Shown.Add(FCataclysmDeathFar::SeamOf(Scene.User, Scene.Place.At, Scene.Place.Toward, ToEachSideCm * 1.5f, StandSeconds + 1.0f));
		Scene.Shown.Add(FCataclysmDeathFar::RibsAlong(Scene.User, Scene.Place.At, Scene.Place.Toward, ToEachSideCm, StandSeconds));
		DustRunsAlong(Scene, Scene.Place.At, Scene.Place.Toward, ToEachSideCm);
	}

	// ---------------------------------------------------------------- Soul Lance

	/** THE HAND STAYS EMPTY until every spear it threw is through or back, or until its user moves in another skill, which has the weapon. */
	void HandStaysEmpty(const FScene& Scene, UStaticMeshComponent& Held)
	{
		static TMap<TWeakObjectPtr<UStaticMeshComponent>, int32> Thrown;
		const ACataclysmPlayerCharacter* User = Cast<ACataclysmPlayerCharacter>(&Scene.User);
		if (!User || Scene.Place.bFromACopy)
		{
			return;
		}
		const TWeakObjectPtr<UStaticMeshComponent> Hand(&Held);
		++Thrown.FindOrAdd(Hand);
		Held.SetHiddenInGame(true, /*bPropagateToChildren=*/true);
		const TSharedRef<bool> bOut = MakeShared<bool>(true);
		const auto Back = [Hand, bOut]
		{
			int32* Many = *bOut ? Thrown.Find(Hand) : nullptr;
			*bOut = false;
			if (Many && --*Many <= 0)
			{
				Thrown.Remove(Hand);
				if (Hand.IsValid())
				{
					Hand->SetHiddenInGame(false, /*bPropagateToChildren=*/true);
				}
			}
		};
		Scene.Shown.Every(1.0f / 60.0f, [Back, Whose = TWeakObjectPtr<const ACataclysmPlayerCharacter>(User), Threw = User->LastMovementBegun()](ACataclysmDeathShown&)
		{
			if (!Whose.IsValid() || Whose->LastMovementBegun() != Threw)
			{
				Back();
			}
		});
		Scene.Shown.AtTheEnd(Back);
	}

	/** A STRAIGHT LINE OF DUST FALLS WHERE IT FLEW, and goes on falling once the lance is gone. */
	void DustFallsBehind(const FScene& Scene)
	{
		const USceneComponent* On = Scene.Shown.On();
		if (!On)
		{
			return;
		}
		struct FWay
		{
			FVector Was;
			FVector Is;
		};
		const TSharedRef<FWay> Way = MakeShared<FWay>(FWay{On->GetComponentLocation(), On->GetComponentLocation()});
		const auto Leave = [Way, Whose = TWeakObjectPtr<const AActor>(&Scene.User), Row = Scene.SkillRow, bDevice = Scene.Place.bFromADevice](double AtLeastCm)
		{
			const double Flown = FVector::Dist(Way->Was, Way->Is);
			if (Flown < AtLeastCm || !Whose.IsValid())
			{
				return;
			}
			FCataclysmVisualPlace Line;
			Line.At = Way->Was;
			Line.Toward = Way->Is;
			Line.RadiusCm = static_cast<float>(Flown);
			Line.bFromADevice = bDevice;
			Way->Was = Way->Is;
			FCataclysmSkillVisuals::Play(Whose.Get(), Row, FallsBehindIt, Death, Line);
		};
		Scene.Shown.Every(1.0f / 60.0f, [Way, Leave](ACataclysmDeathShown& Shown)
		{
			if (const USceneComponent* Its = Shown.On())
			{
				Way->Is = Its->GetComponentLocation();
				Leave(LanceFallsCm);
			}
		});
		// THE LAST PIECE, up to where it was seen last.
		Scene.Shown.AtTheEnd([Leave] { Leave(40.0); });
	}

	/** PALE BONE AND A THIRD THICKER than in the hand while it flies, or nobody sees it. */
	void FliesAsBone(const FScene& Scene, UStaticMesh& Spear, const FVector& Scale, bool bPointsUp, USceneComponent& Shot, bool bButtAhead)
	{
		constexpr double Thicker = 4.0 / 3.0;
		UStaticMeshComponent* Flies = FCataclysmDeathFar::SpearOn(Scene.Shown, Spear, Scale * FVector(Thicker, Thicker, 1.0), bPointsUp, Shot, bButtAhead);
		UMaterialInterface* Bone = FCataclysmReadyAssets::Get<UMaterialInterface>(FCataclysmDeathSigns::FlownMaterial);
		for (int32 Slot = 0; Flies && Bone && Slot < Flies->GetNumMaterials(); ++Slot)
		{
			Flies->SetMaterial(Slot, Bone);
		}
	}

	/** OUT OF A TRAP IT IS THE SPEAR OF THE TABLE, because its owner may hold another weapon by then. */
	void SpearFlies(const FScene& Scene, bool bButtAhead)
	{
		DustFallsBehind(Scene);
		USceneComponent* Shot = Scene.Shown.On();
		if (!Shot)
		{
			return;
		}
		if (Scene.Place.bFromADevice)
		{
			// ONE THAT DID NOT LOAD IS NOT ASKED FOR AGAIN IN THIS RUN: `MeshFor` warns each time.
			static bool bNotHere = false;
			const FName Base(TEXT("Weapon_Spear"));
			const UDataTable* Table = UCataclysmWeaponMeshes::LoadTable();
			float Scale = 1.0f;
			UStaticMesh* Spear = bNotHere ? nullptr : UCataclysmWeaponMeshes::MeshFor(Table, Base, Scale);
			bNotHere = !Spear;
			if (Spear)
			{
				const bool bPointsUp = UCataclysmWeaponMeshes::StrikingPart(Table, Base, Spear->GetBounds()).Z >= 0.0;
				FliesAsBone(Scene, *Spear, FVector(Scale), bPointsUp, *Shot, bButtAhead);
				return;
			}
		}
		if (UStaticMeshComponent* Held = SpearOf(Scene); Held && Held->GetStaticMesh())
		{
			HandStaysEmpty(Scene, *Held);
			FliesAsBone(Scene, *Held->GetStaticMesh(), Held->GetComponentScale(), FCataclysmSkillBodies::StrikingEndCm(*Held) >= 0.0f, *Shot, bButtAhead);
		}
	}

	/** The hand has let it go. CALLED BACK OUT OF THE FLOOR IT IS A SHOT OF ITS OWN, and that one flies butt first. */
	void LanceFlies(const FScene& Scene)
	{
		const USceneComponent* On = Scene.Shown.On();
		const ACataclysmProjectile* Shot = On ? Cast<ACataclysmProjectile>(On->GetOwner()) : nullptr;
		SpearFlies(Scene, /*bButtAhead=*/Shot && Shot->DoesFlyHandleFirst());
	}

	/** 36: it stands where it came to rest until it is called back. */
	void StandsWhereItStopped(const FScene& Scene)
	{
		if (const UStaticMeshComponent* Spear = SpearOf(Scene))
		{
			FCataclysmDeathFar::SpearStandsIn(Scene.Shown, *Spear, Scene.Place.At, Scene.Place.Toward);
		}
	}

	constexpr FCataclysmSkillVisual Effects[] = {
		{TEXT("Death_Spear_Basic"), EMoment::Way, DeathStab, ESize::Length, StabCm, 4},
		{TEXT("Death_Spear_Basic"), EMoment::Hit, DeathNick, ESize::Body, BodyCm, StruckAtOnce},

		// Grim Reach.
		{TEXT("Death_Spear_Support"), EMoment::Weapon, DeathRunsOff, ESize::Body, BodyCm, 3},
		{TEXT("Death_Spear_Support"), RimeCracksOff, DeathRimeOff, ESize::Body, BodyCm, StruckAtOnce},

		// Reaping Arc.
		{TEXT("Death_Spear_Heavy"), EMoment::Way, DeathReap, ESize::Length, ReapCm, 3},
		{TEXT("Death_Spear_Heavy"), EMoment::HalfRound, DeathSweepHalf, ESize::Radius, SweepCm, 3},
		{TEXT("Death_Spear_Heavy"), EMoment::AllRound, DeathSweepRound, ESize::Radius, SweepCm, 3},
		{TEXT("Death_Spear_Heavy"), EMoment::Hit, DeathReaped, ESize::Body, BodyCm, StruckAtOnce},
		{TEXT("Death_Spear_Heavy"), EMoment::Behind, DeathButt, ESize::Length, ButtCm, 3},
		{TEXT("Death_Spear_Heavy"), DustOutOfTheCrack, DeathRidgeLine, ESize::Radius, RidgeLineCm, 16},

		// Pale Rider.
		{TEXT("Death_Spear_Ultimate"), EMoment::Leave, DeathEarth, ESize::Body, BodyCm, 2},
		{TEXT("Death_Spear_Ultimate"), EMoment::Carried, DeathSheds, ESize::Body, BodyCm, 2},
		// AT THE BLOW AND NOT AS IT PASSES (`Crossed`): only a leap asks for that, and a ride is a charge.
		{TEXT("Death_Spear_Ultimate"), EMoment::Hit, DeathNick, ESize::Body, BodyCm, StruckAtOnce},
		{TEXT("Death_Spear_Ultimate"), EMoment::Arrive, DeathSplinters, ESize::Radius, SplintersCm, 2},
		{TEXT("Death_Spear_Ultimate"), BreathToTheUser, DeathBreath, ESize::Length, BreathCm, 6},

		// Pale Vault.
		{TEXT("Death_Spear_Movement"), EMoment::Leave, DeathCrumbs, ESize::Body, BodyCm, 3},
		{TEXT("Death_Spear_Movement"), EMoment::Arrive, DeathCrumbs, ESize::Body, BodyCm, 3},
		{TEXT("Death_Spear_Movement"), EMoment::Hit, DeathNick, ESize::Body, BodyCm, StruckAtOnce},
		{TEXT("Death_Spear_Movement"), EMoment::Crossed, DeathReaped, ESize::Body, BodyCm, 2},
		{TEXT("Death_Spear_Movement"), DustOutOfTheCrack, DeathRidgeLine, ESize::Radius, RidgeLineCm, 12},
		{TEXT("Death_Spear_Movement"), RimeCracksOff, DeathRimeOff, ESize::Body, BodyCm, StruckAtOnce},

		// Soul Lance.
		{TEXT("Death_Spear_Special"), EMoment::Flight, DeathLanceDust, ESize::Radius, LanceDustCm, 6},
		{TEXT("Death_Spear_Special"), FallsBehindIt, DeathLanceFalls, ESize::Length, LanceFallsCm, 24},
		{TEXT("Death_Spear_Special"), EMoment::HoldsAPlace, DeathRunsOff, ESize::Body, BodyCm, 3},
		{TEXT("Death_Spear_Special"), EMoment::Hit, DeathNick, ESize::Body, BodyCm, StruckAtOnce},
		{TEXT("Death_Spear_Special"), EMoment::PaysFervour, DeathBreath, ESize::Length, BreathCm, 6},
	};

	const FCataclysmDeathLook Signs[] = {
		{TEXT("Death_Spear_Support"), EMoment::Weapon, &BonesPushItForward, ESign::Reach},
		{TEXT("Death_Spear_Support"), EMoment::ShortGrip, &StumpRoundTheHead, ESign::Reach},
		{TEXT("Death_Spear_Support"), EMoment::Wound, &RimeOnTheLegs, ESign::Count, FCataclysmDeathSigns::BodyMaterial},
		{TEXT("Death_Spear_Heavy"), EMoment::Way, &BladeMows, ESign::Reaper, nullptr, nullptr, 1.4f},
		{TEXT("Death_Spear_Heavy"), EMoment::HalfRound, &BladeMowsHalfRound, ESign::Reaper, nullptr, nullptr, 1.4f},
		{TEXT("Death_Spear_Heavy"), EMoment::AllRound, &BladeMowsAllRound, ESign::Reaper, nullptr, nullptr, 1.4f},
		{TEXT("Death_Spear_Heavy"), EMoment::Wound, &RotsWhereItMowed, ESign::Count, FCataclysmDeathSigns::BodyMaterial},
		{TEXT("Death_Spear_Heavy"), EMoment::LineAhead, &SpineBreaksAlongTheLine, ESign::Bones, nullptr, nullptr, 2.4f, ESign::Splinter},
		{TEXT("Death_Spear_Ultimate"), EMoment::Hit, &RimeToTheHips, ESign::Count, FCataclysmDeathSigns::BodyMaterial, nullptr, 0.5f},
		{TEXT("Death_Spear_Ultimate"), EMoment::Carried, &HorseUnderTheUser, ESign::Steed},
		{TEXT("Death_Spear_Ultimate"), EMoment::Hit, &HorseWithoutARider, ESign::Steed, nullptr, nullptr, 2.4f},
		{TEXT("Death_Spear_Ultimate"), EMoment::Hit, &BreathOfTheKilled, ESign::Count, nullptr, nullptr, 0.5f},
		{TEXT("Death_Spear_Movement"), EMoment::Arrive, &FrostWhereItLands, ESign::Frost, nullptr, nullptr, 5.0f},
		{TEXT("Death_Spear_Movement"), EMoment::Hit, &RimeOnTheLegs, ESign::Count, FCataclysmDeathSigns::BodyMaterial, nullptr, 0.5f},
		{TEXT("Death_Spear_Movement"), EMoment::Crossed, &WoundInTheBack, ESign::Count, FCataclysmDeathSigns::BodyMaterial, nullptr, 0.5f},
		{TEXT("Death_Spear_Movement"), EMoment::LineAhead, &RibsSnapUp, ESign::Coffin, nullptr, nullptr, 3.2f, ESign::Frost},
		{TEXT("Death_Spear_Special"), EMoment::Flight, &LanceFlies, ESign::Count, FCataclysmDeathSigns::FlownMaterial},
		{TEXT("Death_Spear_Special"), EMoment::HoldsAPlace, &StandsWhereItStopped},
	};
}

TConstArrayView<FCataclysmSkillVisual> CataclysmDeathLookParts::SpearEffects()
{
	return CataclysmSkillVisualsDeathSpearFile::Effects;
}

TConstArrayView<FCataclysmDeathLook> CataclysmDeathLookParts::SpearSigns()
{
	return CataclysmSkillVisualsDeathSpearFile::Signs;
}
