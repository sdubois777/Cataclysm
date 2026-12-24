// Copyright Stephen Dubois. All Rights Reserved.

#include "AbilitySystem/CataclysmDeathLookParts.h"

#include "AbilitySystem/CataclysmDeathBelow.h"
#include "AbilitySystem/CataclysmDeathGraves.h"
#include "AbilitySystem/CataclysmDeathSign.h"
#include "AbilitySystem/CataclysmDeathStones.h"
#include "AbilitySystem/CataclysmDebuffs.h"
#include "AbilitySystem/CataclysmMinion.h"
#include "AbilitySystem/CataclysmGroundLook.h"
#include "AbilitySystem/CataclysmProjectile.h"
#include "AbilitySystem/CataclysmReadyAssets.h"
#include "AbilitySystem/CataclysmSkillBodies.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmSkillVisualRows.h"
#include "AbilitySystem/CataclysmTargeting.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/Character.h"
#include "NiagaraSystem.h"

/** THE LOOKS OF DEATH'S STAFF (`docs/Skill_Looks.md`, "Death"). As `CataclysmSkillVisualsDeath.cpp`, which joins these rows to its own. THE SIZES AND
 *  SECONDS ARE FIRST FIGURES (2026-12-23), to be judged in pictures at the game's own camera. */
namespace CataclysmSkillVisualsDeathStaffFile
{
	using EMoment = ECataclysmVisualMoment;
	using ESize = ECataclysmVisualSize;
	using ESign = ECataclysmDeathSign;
	using CataclysmSkillVisualRows::StruckAtOnce;
	using namespace CataclysmDeathLookParts;
	/** By its own name here: the engine has a class called FScene. */
	using FScene = FCataclysmDeathScene;

	constexpr const TCHAR* DeathSungBone = TEXT("/Game/Effects/Systems/Skills/NS_Death_Sung_Bone.NS_Death_Sung_Bone");
	constexpr const TCHAR* DeathSplinterBreaks = TEXT("/Game/Effects/Systems/Skills/NS_Death_Splinter_Breaks.NS_Death_Splinter_Breaks");
	constexpr const TCHAR* DeathChoir = TEXT("/Game/Effects/Systems/Skills/NS_Death_Choir.NS_Death_Choir");
	constexpr const TCHAR* DeathRimeOn = TEXT("/Game/Effects/Systems/Skills/NS_Death_Rime_On.NS_Death_Rime_On");
	constexpr const TCHAR* DeathColdStrip = TEXT("/Game/Effects/Systems/Skills/NS_Death_Cold_Strip.NS_Death_Cold_Strip");

	constexpr const TCHAR* DeathDustBall = TEXT("/Game/Effects/Systems/Skills/NS_Death_Dust_Ball.NS_Death_Dust_Ball");
	constexpr const TCHAR* DeathBallFalls = TEXT("/Game/Effects/Systems/Skills/NS_Death_Ball_Falls.NS_Death_Ball_Falls");
	constexpr const TCHAR* DeathHandsOut = TEXT("/Game/Effects/Systems/Skills/NS_Death_Hands_Out.NS_Death_Hands_Out");
	constexpr const TCHAR* DeathMarrow = TEXT("/Game/Effects/Systems/Skills/NS_Death_Marrow.NS_Death_Marrow");
	constexpr const TCHAR* DeathWraith = TEXT("/Game/Effects/Systems/Skills/NS_Death_Wraith.NS_Death_Wraith");
	constexpr const TCHAR* DeathOpens = TEXT("/Game/Effects/Systems/Skills/NS_Death_Opens.NS_Death_Opens");
	constexpr const TCHAR* DeathMouthEdge = TEXT("/Game/Effects/Systems/Skills/NS_Death_Mouth_Edge.NS_Death_Mouth_Edge");
	constexpr const TCHAR* DeathWisp = TEXT("/Game/Effects/Systems/Skills/NS_Death_Wisp.NS_Death_Wisp");

	// HOW LARGE EACH IS AT SCALE ONE, as `tools/generate_death_effects.py` builds it.
	constexpr float HandsOutCm = 300.0f;
	constexpr float OpensCm = 300.0f;
	constexpr float MouthEdgeCm = 200.0f;
	constexpr float MarrowCm = 120.0f;
	constexpr float ChoirCm = 500.0f;
	constexpr float ColdStripCm = 600.0f;

	const FName BoneChoir(TEXT("Death_Staff_Ultimate"));
	/** Where this file keeps what a mage's bolt does as it strikes: the game asks for no such moment of this skill. */
	constexpr EMoment BoltBreaks = EMoment::Finish;

	// ---------------------------------------------------------------- Grasping Dead

	/** THE ROW STATES 2 SECONDS. The arms stand for as long as anybody can be held, and the hands round the legs for as long as that one is. */
	void ArmsOfTheDead(const FScene& Scene)
	{
		constexpr float HoldsSeconds = 2.0f;
		constexpr float GoesSeconds = 0.45f;
		TArray<FVector> Legs;
		for (const AActor* Enemy : UCataclysmTargeting::FindEnemiesInSphere(&Scene.World, &Scene.User, Scene.Place.At, Scene.Place.RadiusCm))
		{
			Legs.Add(Enemy->GetActorLocation());
		}
		Scene.Shown.Add(FCataclysmDeathBelow::ArmsReach(Scene.User, Scene.Place.At, Scene.Place.RadiusCm, HoldsSeconds + GoesSeconds, Legs));
	}

	void HeldByTheLegs(const FScene& Scene)
	{
		const USceneComponent* On = Scene.Shown.On();
		if (const ACharacter* Enemy = On ? Cast<ACharacter>(On->GetOwner()) : nullptr)
		{
			Scene.Shown.Add(FCataclysmDeathBelow::HandsRoundTheLegs(Scene.User, *Enemy));
		}
	}

	/** Its enchantment: hand after hand passes the enemy inward. The body itself travels by what every dragged enemy travels by, as long as this. */
	void PassedInward(const FScene& Scene)
	{
		const float Metres = static_cast<float>(FVector::Dist2D(Scene.Place.At, Scene.Place.Toward)) / 100.0f;
		Scene.Shown.Add(FCataclysmDeathBelow::ArmsPassOn(Scene.User, Scene.Place.At, Scene.Place.Toward, FMath::Min(0.3f, 0.1f + 0.025f * Metres)));
	}

	// ---------------------------------------------------------------- Marrow Lance

	/**
	 * The lance grows with the shot that strikes, one length after another, each as the shot comes to it: so it is as long as that flies, stops where that stops
	 * and turns where that turns. A shard of its enchantment is a thin row of splinters; a lance out of a bursting minion is that one's own ribs.
	 */
	void LanceGrows(const FScene& Scene)
	{
		constexpr double LengthCm = 230.0;
		constexpr double ShortestCm = 40.0;
		constexpr float StandsSeconds = 1.05f;
		constexpr float EachFrameSeconds = 1.0f / 60.0f;
		const auto Grow = [Whose = TWeakObjectPtr<const AActor>(&Scene.User), Next = 0.0, Flew = 0.0, Was = TOptional<FVector>()](ACataclysmDeathShown& Shown) mutable
		{
			const USceneComponent* On = Shown.On();
			const ACataclysmProjectile* Shot = On ? Cast<ACataclysmProjectile>(On->GetOwner()) : nullptr;
			if (!Shot || !Whose.IsValid())
			{
				return;
			}
			const FVector Is = Shot->GetActorLocation();
			Flew += FVector::Dist2D(Was.Get(Shot->StartedAt), Is);
			Was = Is;
			const FVector Way = Shot->TravelDirection().GetSafeNormal2D();
			// WHAT IT CAN STILL FLY is where the last length ends.
			const double Long = FMath::Min(LengthCm, static_cast<double>(Shot->RemainingRangeCm) + Flew - Next);
			if (Flew < Next || Long < ShortestCm || Way.IsNearlyZero())
			{
				return;
			}
			const float Share = Shot->IsASplitSword() ? 0.42f : Shot->bDetonatesNoMinions ? 0.65f : 1.0f;
			const FVector Begins = Is - Way * (Flew - Next);
			// IT IS NOT HELD BY THIS LOOK, which ends as the shot does: every length stands and crumbles by itself.
			FCataclysmDeathBelow::LengthOfLance(*Whose, Begins, Begins + Way * Long, Shot->RadiusCm, FMath::Clamp(Shot->RadiusCm * 0.2f, 14.0f, 60.0f) * Share, StandsSeconds);
			Next += Long;
		};
		Scene.Shown.Every(EachFrameSeconds, Grow);
	}

	void RotsWhereItPassed(const FScene& Scene)
	{
		RotTheWound(Scene);
	}

	// ---------------------------------------------------------------- Wraithwalk

	/** The body drops through the floor like a coat that nobody wears. */
	void EmptyCoat(const FScene& Scene)
	{
		const ACharacter* User = Cast<ACharacter>(&Scene.User);
		if (User && !Scene.Place.bFromADevice)
		{
			FCataclysmSkillBodies::SinkAway(*User, Scene.Place.At);
		}
	}

	/** With its enchantment it lies there until its user is back in it. */
	void EmptyBodyLies(const FScene& Scene)
	{
		if (const ACharacter* User = Cast<ACharacter>(&Scene.User))
		{
			FCataclysmDeathStones::EmptyBodyOf(*User, Scene.Place.At, static_cast<float>(User->GetActorRotation().Yaw), Scene.Shown);
		}
	}

	/** It hangs in the air for as long as the walk lasts, there and back, and falls empty where that ends. */
	void HeadlessCloth(const FScene& Scene)
	{
		if (USceneComponent* On = Scene.User.GetRootComponent())
		{
			Scene.Shown.Add(FCataclysmDeathBelow::WraithOn(Scene.User, *On, static_cast<float>(HeightOf(&Scene.User)) * 0.98f, 1.0f));
		}
	}

	/** THE ROW STATES 30 of a hundred. */
	void RimeOfTheWraith(const FScene& Scene)
	{
		constexpr float SlowedByPercent = 30.0f;
		if (ACharacter* Enemy = EnemyOf(Scene))
		{
			RimeWhileSlowed(Scene, *Enemy, SlowedByPercent);
		}
	}

	// ---------------------------------------------------------------- Grave Mouth

	void GraveTearsOpen(const FScene& Scene)
	{
		const FVector Floor = Scene.Place.At - FVector(0.0, 0.0, Scene.User.GetSimpleCollisionHalfHeight());
		const TWeakObjectPtr<ACataclysmGroundLook> Pit =
			ACataclysmGroundLook::Open(const_cast<AActor&>(Scene.User), Scene.SkillRow, Floor, Scene.Place.RadiusCm, Death);
		const float WideCm = Scene.Place.RadiusCm * 2.0f;
		Scene.Shown.Add(FCataclysmDeathGraves::BrokenRim(Scene.User, Floor, Floor + FVector::ForwardVector, WideCm, WideCm, 0.0f));
		Scene.Shown.AtTheEnd([Pit]
		{
			if (Pit.IsValid())
			{
				Pit->Close();
			}
		});
	}

	/** Its enchantment: no hole in the floor. The head of the staff gapes, on both its sides, for as long as what the user strikes lets a light out. */
	void StaffGapes(const FScene& Scene)
	{
		constexpr float LongCm = 30.0f;
		constexpr double OffTheWoodCm = 5.0;
		USceneComponent* Staff = Scene.Shown.On();
		if (!Staff)
		{
			return;
		}
		const FVector Along = Staff->GetComponentTransform().TransformVectorNoScale(FVector::UpVector);
		const FVector Side = Staff->GetComponentTransform().TransformVectorNoScale(FVector::ForwardVector);
		for (const double Turned : {1.0, -1.0})
		{
			Scene.Shown.Add(FCataclysmDeathBelow::MouthOn(Scene.User, *Staff, Scene.Place.At + Side * Turned * OffTheWoodCm, Along, Side * Turned, LongCm));
		}
	}

	/** A small cold light in the place of a wisp's plain body, once there is a light to be seen. */
	void NothingButTheLight(const FScene& Scene)
	{
		const USceneComponent* On = Scene.Shown.On();
		const ACataclysmMinion* Wisp = On ? Cast<ACataclysmMinion>(On->GetOwner()) : nullptr;
		if (Wisp && Wisp->PlaceholderBody && FCataclysmReadyAssets::Get<UNiagaraSystem>(DeathWisp))
		{
			Wisp->PlaceholderBody->SetVisibility(false);
		}
	}

	// ---------------------------------------------------------------- Bone Choir

	/** Rime on whoever it slowed, by so much of a hundred, and on nobody it did not. */
	void RimeIfSlowed(const FScene& Scene, float SlowedByPercent)
	{
		ACharacter* Enemy = EnemyOf(Scene);
		if (Enemy && !UCataclysmSkillEffects::IsDead(Enemy) && UCataclysmSkillEffects::HasTag(Enemy, UCataclysmDebuffs::CrippleTag()))
		{
			RimeWhileSlowed(Scene, *Enemy, SlowedByPercent);
		}
	}

	/** The burst. The curse is laid AFTER its blow is drawn, so it is not asked for here. */
	void RimeOfTheChoir(const FScene& Scene)
	{
		constexpr float SlowedByPercent = 20.0f;
		if (ACharacter* Enemy = EnemyOf(Scene))
		{
			RimeWhileSlowed(Scene, *Enemy, SlowedByPercent);
		}
	}

	void RimeOfTheBolt(const FScene& Scene)
	{
		RimeIfSlowed(Scene, 20.0f);
	}

	/** Its enchantment's line. */
	void RimeOfTheStrip(const FScene& Scene)
	{
		RimeIfSlowed(Scene, 40.0f);
	}

	constexpr FCataclysmSkillVisual Effects[] = {
		{TEXT("Death_Staff_Basic"), EMoment::Flight, DeathDustBall, ESize::Body, BodyCm, 8},
		{TEXT("Death_Staff_Basic"), EMoment::Hit, DeathBallFalls, ESize::Body, BodyCm, StruckAtOnce},
		{TEXT("Death_Staff_Basic"), EMoment::Arrive, DeathBallFalls, ESize::Body, BodyCm, 8},

		// Grasping Dead.
		{TEXT("Death_Staff_Support"), EMoment::Arrive, DeathHandsOut, ESize::Radius, HandsOutCm, 4},

		// Marrow Lance. THE LANCE ITSELF IS OF MODELS; what flies tears the floor open ahead of it.
		{TEXT("Death_Staff_Heavy"), EMoment::Flight, DeathMarrow, ESize::Radius, MarrowCm, 12},
		{TEXT("Death_Staff_Heavy"), EMoment::Hit, DeathSplinterBreaks, ESize::Body, BodyCm, StruckAtOnce},

		// Wraithwalk.
		{TEXT("Death_Staff_Movement"), EMoment::Carried, DeathWraith, ESize::Body, BodyCm, 3},
		// ON WHOM IT PASSES THROUGH: a walked charge asks for `Hit` once for each of them. `Crossed` is a flight's.
		{TEXT("Death_Staff_Movement"), EMoment::Hit, DeathRimeOn, ESize::Body, BodyCm, StruckAtOnce},
		{TEXT("Death_Staff_Movement"), RimeCracksOff, DeathRimeOff, ESize::Body, BodyCm, StruckAtOnce},

		// Grave Mouth. As it closes each of its lights bursts as every one of the user's own dead does.
		{TEXT("Death_Staff_Special"), EMoment::Open, DeathOpens, ESize::Radius, OpensCm, 3},
		{TEXT("Death_Staff_Special"), EMoment::Open, DeathMouthEdge, ESize::Radius, MouthEdgeCm, 3},
		{TEXT("Death_Staff_Special"), EMoment::Finish, DeathEarth, ESize::Body, BodyCm, 3},
		{TEXT("Death_Staff_Special"), EMoment::Rises, DeathLoose, ESize::Body, BodyCm, 6},
		{TEXT("Death_Staff_Special"), EMoment::Stands, DeathWisp, ESize::Body, BodyCm, 24},
		{TEXT("Death_Staff_Special"), EMoment::Weapon, DeathWisp, ESize::Body, BodyCm, 3},

		// Bone Choir. The mages' own bodies are `CataclysmMinionBodiesDeath.cpp`'s.
		{TEXT("Death_Staff_Ultimate"), EMoment::Arrive, DeathChoir, ESize::Radius, ChoirCm, 4},
		{TEXT("Death_Staff_Ultimate"), EMoment::Rises, DeathEarth, ESize::Body, ServantCapsuleCm, 6},
		{TEXT("Death_Staff_Ultimate"), EMoment::Hit, DeathRimeOn, ESize::Body, BodyCm, StruckAtOnce},
		{TEXT("Death_Staff_Ultimate"), RimeCracksOff, DeathRimeOff, ESize::Body, BodyCm, StruckAtOnce},
		// What the mages throw for as long as they stand.
		{TEXT("Death_Staff_Ultimate"), EMoment::Flight, DeathSungBone, ESize::Body, BodyCm, 24},
		{TEXT("Death_Staff_Ultimate"), BoltBreaks, DeathSplinterBreaks, ESize::Body, BodyCm, StruckAtOnce},
		// And its enchantment: the strip between two of them, and whoever steps into it.
		{TEXT("Death_Staff_Ultimate"), EMoment::Between, DeathColdStrip, ESize::Length, ColdStripCm, 6},
		{TEXT("Death_Staff_Ultimate"), EMoment::Crossed, DeathRimeOn, ESize::Body, BodyCm, StruckAtOnce},
	};

	const FCataclysmDeathLook Signs[] = {
		{TEXT("Death_Staff_Support"), EMoment::Arrive, &ArmsOfTheDead, ESign::DeadArm, nullptr, nullptr, 2.7f, ESign::DeadHand},
		{TEXT("Death_Staff_Support"), EMoment::Pinned, &HeldByTheLegs, ESign::DeadHand},
		{TEXT("Death_Staff_Support"), EMoment::Dragged, &PassedInward, ESign::DeadArm, nullptr, nullptr, 1.2f},
		{TEXT("Death_Staff_Heavy"), EMoment::Flight, &LanceGrows, ESign::Bones},
		{TEXT("Death_Staff_Heavy"), EMoment::Wound, &RotsWhereItPassed, ESign::Count, FCataclysmDeathSigns::BodyMaterial},
		{TEXT("Death_Staff_Movement"), EMoment::Leave, &EmptyCoat},
		{TEXT("Death_Staff_Movement"), EMoment::Mark, &EmptyBodyLies},
		{TEXT("Death_Staff_Movement"), EMoment::Carried, &HeadlessCloth, ESign::Wraith},
		{TEXT("Death_Staff_Movement"), EMoment::Hit, &RimeOfTheWraith, ESign::Count, FCataclysmDeathSigns::BodyMaterial, nullptr, 0.5f},
		{TEXT("Death_Staff_Special"), EMoment::Open, &GraveTearsOpen},
		{TEXT("Death_Staff_Special"), EMoment::Weapon, &StaffGapes, ESign::Earth},
		{TEXT("Death_Staff_Special"), EMoment::Stands, &NothingButTheLight},
		{TEXT("Death_Staff_Ultimate"), EMoment::Rises, &GraveUnder, ESign::Earth, nullptr, nullptr, 3.2f},
		{TEXT("Death_Staff_Ultimate"), EMoment::Hit, &RimeOfTheChoir, ESign::Count, FCataclysmDeathSigns::BodyMaterial, nullptr, 0.5f},
		{TEXT("Death_Staff_Ultimate"), BoltBreaks, &RimeOfTheBolt, ESign::Count, FCataclysmDeathSigns::BodyMaterial, nullptr, 0.5f},
		{TEXT("Death_Staff_Ultimate"), EMoment::Crossed, &RimeOfTheStrip, ESign::Count, FCataclysmDeathSigns::BodyMaterial, nullptr, 0.5f},
	};

	bool IsAMage(const ACataclysmMinion& Minion)
	{
		return Minion.TypeName.Equals(TEXT("SkeletalMage"), ESearchCase::IgnoreCase);
	}
}

TConstArrayView<FCataclysmSkillVisual> CataclysmDeathLookParts::StaffEffects()
{
	return CataclysmSkillVisualsDeathStaffFile::Effects;
}

TConstArrayView<FCataclysmDeathLook> CataclysmDeathLookParts::StaffSigns()
{
	return CataclysmSkillVisualsDeathStaffFile::Signs;
}

void FCataclysmDeathLooks::DressABolt(ACataclysmMinion& Thrower, ACataclysmProjectile& Bolt)
{
	using namespace CataclysmSkillVisualsDeathStaffFile;
	if (IsAMage(Thrower))
	{
		FCataclysmSkillVisuals::BeginFlight(&Thrower, Bolt, BoneChoir, Death);
	}
}

bool FCataclysmDeathLooks::BreaksABolt(const ACataclysmMinion& Thrower)
{
	using namespace CataclysmSkillVisualsDeathStaffFile;
	return IsAMage(Thrower) && FCataclysmSkillVisuals::HasFor(BoneChoir, BoltBreaks);
}

void FCataclysmDeathLooks::ShowABoltBreak(const ACataclysmMinion& Thrower, const AActor& Struck, const FVector& Flew)
{
	using namespace CataclysmSkillVisualsDeathStaffFile;
	if (IsAMage(Thrower))
	{
		FCataclysmVisualPlace Place;
		Place.At = Struck.GetActorLocation();
		Place.Toward = Place.At + Flew.GetSafeNormal2D() * 100.0;
		Place.Body = &Struck;
		FCataclysmSkillVisuals::Play(&Thrower, BoneChoir, BoltBreaks, Death, Place);
	}
}
