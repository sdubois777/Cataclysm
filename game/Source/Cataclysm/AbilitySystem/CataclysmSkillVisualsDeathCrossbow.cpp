// Copyright Stephen Dubois. All Rights Reserved.

#include "AbilitySystem/CataclysmDeathLookParts.h"
#include "AbilitySystem/CataclysmDebuffs.h"
#include "AbilitySystem/CataclysmSkillEffects.h"

#include "AbilitySystem/CataclysmCoffinNails.h"
#include "AbilitySystem/CataclysmDeathFar.h"
#include "AbilitySystem/CataclysmDeathFlock.h"
#include "AbilitySystem/CataclysmDeathSign.h"
#include "AbilitySystem/CataclysmMinion.h"
#include "AbilitySystem/CataclysmProjectile.h"
#include "AbilitySystem/CataclysmSkillBodies.h"
#include "AbilitySystem/CataclysmSkillVisualRows.h"
#include "Character/CataclysmBodySlide.h"
#include "Character/CataclysmPlayerFigure.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"

/** THE LOOKS OF DEATH'S CROSSBOW (`docs/Skill_Looks.md`, "Death"): black iron, grave candles and crows. As `CataclysmSkillVisualsDeathSpear.cpp`. */
namespace CataclysmSkillVisualsDeathCrossbowFile
{
	using EMoment = ECataclysmVisualMoment;
	using ESize = ECataclysmVisualSize;
	using ESign = ECataclysmDeathSign;
	using CataclysmSkillVisualRows::StruckAtOnce;
	using namespace CataclysmDeathLookParts;
	/** By its own name here: the engine has a class called FScene. */
	using FScene = FCataclysmDeathScene;

	constexpr const TCHAR* DeathBoltTail = TEXT("/Game/Effects/Systems/Skills/NS_Death_Bolt_Tail.NS_Death_Bolt_Tail");
	constexpr const TCHAR* DeathBoltStrikes = TEXT("/Game/Effects/Systems/Skills/NS_Death_Bolt_Strikes.NS_Death_Bolt_Strikes");
	constexpr const TCHAR* DeathBoltLine = TEXT("/Game/Effects/Systems/Skills/NS_Death_Bolt_Line.NS_Death_Bolt_Line");
	constexpr const TCHAR* DeathCandleGoes = TEXT("/Game/Effects/Systems/Skills/NS_Death_Candle_Goes.NS_Death_Candle_Goes");
	constexpr const TCHAR* DeathNailed = TEXT("/Game/Effects/Systems/Skills/NS_Death_Nailed.NS_Death_Nailed");
	constexpr const TCHAR* DeathFeathers = TEXT("/Game/Effects/Systems/Skills/NS_Death_Feathers.NS_Death_Feathers");
	constexpr const TCHAR* DeathWheel = TEXT("/Game/Effects/Systems/Skills/NS_Death_Wheel.NS_Death_Wheel");
	constexpr const TCHAR* DeathCrumble = TEXT("/Game/Effects/Systems/Skills/NS_Death_Crumble.NS_Death_Crumble");

	// HOW LARGE EACH IS AT SCALE ONE, as `tools/generate_death_effects.py` builds it.
	constexpr float BoltTailCm = 100.0f;
	constexpr float BoltLineCm = 600.0f;
	constexpr float WheelCm = 500.0f;

	/** The game asks for neither of these names of these skills: they are where this file keeps effects that it plays itself. */
	constexpr EMoment CandleSmokes = EMoment::Under;
	constexpr EMoment LineBehindIt = EMoment::Ploughed;
	/** As `CataclysmDeathFlock.cpp` plays it. */
	constexpr EMoment CrowStrikes = EMoment::Ploughed;

	constexpr float EachFrameSeconds = 1.0f / 60.0f;
	/** For what is shown once and says itself when it is over. */
	constexpr float UntilItEndsItself = 120.0f;

	void BoltFlies(const FScene& Scene)
	{
		if (USceneComponent* Shot = Scene.Shown.On())
		{
			Scene.Shown.Add(FCataclysmDeathFar::BoltOn(Scene.User, *Shot, /*bNail=*/false));
		}
	}

	// ---------------------------------------------------------------- Carrion Crows

	void CrowsCircle(const FScene& Scene)
	{
		FCataclysmDeathFlock::Circles(Scene.User, Scene.Shown);
	}

	void CrowDives(const FScene& Scene)
	{
		if (Scene.Place.Body)
		{
			FCataclysmDeathFlock::Dives(Scene.User, *Scene.Place.Body, Scene.SkillRow, Scene.Shown);
		}
	}

	void CrowsLeave(const FScene& Scene)
	{
		FCataclysmDeathFlock::Leaves(Scene.User, Scene.Shown);
	}

	/** 59: before they go the whole flock strikes everybody round the user. */
	void CrowsWheel(const FScene& Scene)
	{
		FCataclysmDeathFlock::Wheels(Scene.User, Scene.Place.RadiusCm, Scene.Shown);
	}

	/** None Spared, with the enchantment that gives every bolt of it Necrosis. ITS ROW ROTS NOBODY, so only one that does carry it is grey; said at the
	 *  hit and again as a row lays it, whichever comes later. */
	void RotsWhereABoltStruck(const FScene& Scene)
	{
		const ACharacter* const Enemy = EnemyOf(Scene);
		if (Enemy && UCataclysmSkillEffects::HasTag(Enemy, UCataclysmDebuffs::NecrosisTag()))
		{
			RotTheWound(Scene);
		}
	}

	// ---------------------------------------------------------------- Coffin Nail

	void NailFlies(const FScene& Scene)
	{
		if (USceneComponent* Shot = Scene.Shown.On())
		{
			Scene.Shown.Add(FCataclysmDeathFar::BoltOn(Scene.User, *Shot, /*bNail=*/true));
		}
	}

	/** One enemy's nails that are seen. */
	struct FNailed
	{
		TArray<TWeakObjectPtr<ACataclysmModelLook>> Nails;
	};
	/** AS LONG AS THE GAME. Those of enemies that are gone are dropped as the next nail comes. */
	TMap<TWeakObjectPtr<const AActor>, FNailed> AllNailed;

	/**
	 * A nail stays in for as long as the enemy carries any of the user's, so ALL OF THEM FALL OFF TOGETHER. AT MOST AS MANY ARE SEEN AS COUNT: another one that is driven in
	 * only renews them, and then the oldest is driven in anew.
	 */
	void NailStaysIn(const FScene& Scene)
	{
		constexpr float AsksEverySeconds = 0.1f;
		const AActor* Enemy = Scene.Place.Body;
		if (!Enemy)
		{
			return;
		}
		for (auto One = AllNailed.CreateIterator(); One; ++One)
		{
			One.Value().Nails.RemoveAll([](const TWeakObjectPtr<ACataclysmModelLook>& Its) { return !Its.IsValid() || Its->IsEnding(); });
			if (!One.Key().IsValid() || One.Value().Nails.IsEmpty())
			{
				One.RemoveCurrent();
			}
		}
		FNailed& Its = AllNailed.FindOrAdd(Enemy);
		const int32 Count = FMath::Max(1, UCataclysmCoffinNails::NailsIn(Enemy, &Scene.User));
		static int32 Driven = 0;
		while (Its.Nails.Num() >= Count)
		{
			Its.Nails[0]->Destroy();
			Its.Nails.RemoveAt(0);
		}
		ACataclysmModelLook* Nail = FCataclysmDeathFar::NailIn(Scene.User, *Enemy, Scene.Place.Toward, Driven++ % 4);
		if (!Nail)
		{
			return;
		}
		Its.Nails.Add(Nail);
		Scene.Shown.Add(Nail);
		Scene.Shown.Every(AsksEverySeconds, [Who = TWeakObjectPtr<const AActor>(Enemy), Whose = TWeakObjectPtr<const AActor>(&Scene.User)](ACataclysmDeathShown& Shown)
		{
			if (!Who.IsValid() || !Whose.IsValid() || UCataclysmCoffinNails::NailsIn(Who.Get(), Whose.Get()) <= 0)
			{
				Shown.End();
			}
		});
	}

	// ---------------------------------------------------------------- None Spared

	/** The candles round one user. */
	struct FLit
	{
		TWeakObjectPtr<ACataclysmModelLook> Candles;
		/** Those lit later, one for each bolt that a kill added. */
		TArray<TWeakObjectPtr<ACataclysmModelLook>> Later;
		TWeakObjectPtr<ACataclysmDeathShown> Shown;
		FVector Middle = FVector::ZeroVector;
		int32 HowMany = 0;
		int32 Out = 0;
		double LastAt = 0.0;
	};
	TMap<TWeakObjectPtr<const AActor>, FLit> AllLit;

	/**
	 * ONE CANDLE GOES OUT FOR EACH BOLT. They are lit with the first bolt of a use, stand where the user stood then, and turn with nobody. A KILL THAT GIVES ANOTHER BOLT
	 * LIGHTS ONE AGAIN. Those of a use that was broken off go out together.
	 */
	void CandleGoesOut(const FScene& Scene)
	{
		constexpr double AnotherUseAfterSeconds = 0.9;
		constexpr float StandDarkSeconds = 0.9f;
		constexpr double FlameCm = 33.0;
		if (Scene.Place.HowMany <= 0)
		{
			return;
		}
		const double Now = Scene.World.GetTimeSeconds();
		const int32 Many = FMath::Clamp(Scene.Place.HowMany, 1, FCataclysmDeathFar::MostCandles);
		for (auto One = AllLit.CreateIterator(); One; ++One)
		{
			if (!One.Key().IsValid() || !One.Value().Candles.IsValid())
			{
				One.RemoveCurrent();
			}
		}
		FLit* Its = AllLit.Find(&Scene.User);
		const int32 Out = FMath::Clamp(FMath::RoundToInt(Many * (1.0f - Scene.Place.Strength)), 0, Many);
		// ALL ITS CANDLES ARE OUT and another bolt goes: the next use has begun.
		if (Its && (Now - Its->LastAt > AnotherUseAfterSeconds || (Its->Out >= Its->HowMany && Out < Its->Out) || Its->Candles->IsEnding()))
		{
			if (Its->Shown.IsValid())
			{
				Its->Shown->End();
			}
			AllLit.Remove(&Scene.User);
			Its = nullptr;
		}
		if (!Its)
		{
			FLit New;
			// ROUND THE DEVICE for a trap's or a gadget's.
			New.Middle = Scene.Place.bFromADevice ? Scene.Place.At : FCataclysmBodySlide::SeenAt(Scene.User);
			New.HowMany = Many;
			New.Candles = FCataclysmDeathFar::CandlesRound(Scene.User, New.Middle, Many);
			New.Shown = &Scene.Shown;
			if (!New.Candles.IsValid())
			{
				return;
			}
			Scene.Shown.Add(New.Candles.Get());
			Scene.Shown.Every(0.1f, [Whose = TWeakObjectPtr<const AActor>(&Scene.User)](ACataclysmDeathShown& Shown)
			{
				const FLit* Mine = Whose.IsValid() ? AllLit.Find(Whose.Get()) : nullptr;
				if (!Mine || Mine->Shown.Get() != &Shown || Shown.GetWorld()->GetTimeSeconds() - Mine->LastAt > StandDarkSeconds)
				{
					Shown.End();
				}
			});
			Its = &AllLit.Add(&Scene.User, New);
		}
		else
		{
			// THE FIRST BOLT'S OWN LOOK HOLDS THE CANDLES, and this one nothing.
			Scene.Shown.Every(0.02f, [](ACataclysmDeathShown& Shown) { Shown.End(); });
		}
		Its->LastAt = Now;
		// A KILL ADDED A BOLT, and one more candle is lit for it.
		if (Many > Its->HowMany && Its->Shown.IsValid())
		{
			ACataclysmModelLook* const More = FCataclysmDeathFar::CandlesRound(Scene.User, Its->Middle, Many, /*From=*/Its->HowMany);
			Its->Shown->Add(More);
			Its->Later.Add(More);
			Its->HowMany = Many;
		}
		if (Out > Its->Out)
		{
			FCataclysmVisualPlace Smoke;
			Smoke.At = FCataclysmDeathFar::CandleStands(Its->Middle, Out - 1);
			Smoke.At.Z += FlameCm - Scene.User.GetSimpleCollisionHalfHeight();
			Smoke.Toward = Smoke.At + FVector::ForwardVector;
			FCataclysmSkillVisuals::Play(&Scene.User, Scene.SkillRow, CandleSmokes, Death, Smoke);
		}
		Its->Out = Out;
		FCataclysmDeathFar::CandlesOut(*Its->Candles, Out);
		for (const TWeakObjectPtr<ACataclysmModelLook>& One : Its->Later)
		{
			if (One.IsValid())
			{
				FCataclysmDeathFar::CandlesOut(*One, Out);
			}
		}
	}

	/** And its bolt, which leaves a long pale line behind it when an enchantment has it stop at nobody. */
	void BoltThatSparesNone(const FScene& Scene)
	{
		constexpr float AgainEverySeconds = 0.07f;
		BoltFlies(Scene);
		const USceneComponent* On = Scene.Shown.On();
		const ACataclysmProjectile* Shot = On ? Cast<ACataclysmProjectile>(On->GetOwner()) : nullptr;
		if (!Shot || !Shot->bPierces)
		{
			return;
		}
		Scene.Shown.Every(AgainEverySeconds, [Was = Shot->GetActorLocation(), Whose = TWeakObjectPtr<const AActor>(&Scene.User), Row = Scene.SkillRow](ACataclysmDeathShown& Shown) mutable
		{
			const USceneComponent* Its = Shown.On();
			if (!Its || !Whose.IsValid())
			{
				return;
			}
			FCataclysmVisualPlace Line;
			Line.At = Was;
			Line.Toward = Its->GetComponentLocation();
			Line.RadiusCm = static_cast<float>(FVector::Dist(Line.At, Line.Toward));
			Was = Line.Toward;
			FCataclysmSkillVisuals::Play(Whose.Get(), Row, LineBehindIt, Death, Line);
		});
	}

	// ---------------------------------------------------------------- Parting Shot

	/** A jagged seam of rime runs along the floor under the bolt, to the enemy it was loosed at. THE BOLT FLIES LOW. */
	void SeamUnderTheBolt(const FScene& Scene)
	{
		constexpr float SeamCm = 120.0f;
		constexpr float LiesSeconds = 3.0f;
		constexpr float FarthestCm = 1000.0f;
		BoltFlies(Scene);
		const USceneComponent* On = Scene.Shown.On();
		const ACataclysmProjectile* Shot = On ? Cast<ACataclysmProjectile>(On->GetOwner()) : nullptr;
		if (!Shot)
		{
			return;
		}
		const AActor* Target = Shot->StrikesOnly();
		const FVector From = Shot->GetActorLocation();
		const FVector To = Target ? FCataclysmBodySlide::SeenAt(*Target) : From + Shot->GetActorForwardVector() * FarthestCm;
		// NOT HELD BY THE BOLT'S LOOK: it lies there after the bolt has struck.
		FCataclysmDeathFar::SeamOf(Scene.User, From, To, SeamCm, LiesSeconds);
	}

	/** THE ROW STATES 30 of a hundred. */
	void RimeClimbsTheLegs(const FScene& Scene)
	{
		constexpr float SlowedByPercent = 30.0f;
		if (ACharacter* Enemy = EnemyOf(Scene))
		{
			RimeWhileSlowed(Scene, *Enemy, SlowedByPercent);
		}
	}

	// ---------------------------------------------------------------- Effigy

	/** It holds a copy of the user's own weapon, in the same hand. ITS BODY MAY COME LATER than it does, while its files are read. */
	void HoldsYourWeapon(const FScene& Scene)
	{
		// AND IT CRUMBLES WHERE IT STOOD, however it ends. ASKED FOR IN THE NAME OF WHO CALLED IT, because it is gone by then.
		if (const ACataclysmMinion* Stands = Cast<ACataclysmMinion>(&Scene.User))
		{
			Scene.Shown.AtTheEnd([Whose = TWeakObjectPtr<const AActor>(Stands->Summoner.Get()), Row = Scene.SkillRow, At = Stands->GetActorLocation()]
			{
				if (Whose.IsValid())
				{
					FCataclysmVisualPlace Crumbles;
					Crumbles.At = Crumbles.Toward = At;
					FCataclysmSkillVisuals::Play(Whose.Get(), Row, EMoment::Finish, Death, Crumbles);
				}
			});
		}
		Scene.Shown.Every(EachFrameSeconds, [On = TWeakObjectPtr<USceneComponent>(Scene.Shown.On()), bDone = false](ACataclysmDeathShown& Shown) mutable
		{
			const ACataclysmMinion* Effigy = On.IsValid() ? Cast<ACataclysmMinion>(On->GetOwner()) : nullptr;
			const ACharacter* User = Effigy ? Cast<ACharacter>(Effigy->Summoner) : nullptr;
			if (bDone || !Effigy || !User)
			{
				return;
			}
			const UStaticMeshComponent* Held = FCataclysmSkillBodies::WeaponInTheHand(*User);
			USkeletalMeshComponent* Body = Effigy->GetMesh();
			const FName Hand = Held ? Held->GetAttachSocketName() : NAME_None;
			if (!Held || !Held->GetStaticMesh() || !Body || !Body->GetSkeletalMeshAsset() || Hand.IsNone() || !Body->DoesSocketExist(Hand))
			{
				return;
			}
			bDone = true;
			UStaticMeshComponent* Copy = NewObject<UStaticMeshComponent>(&Shown);
			Copy->SetStaticMesh(Held->GetStaticMesh());
			CataclysmPlayerFigure::KeptLike(*Copy, *Held);
			for (int32 Slot = 0; Slot < Held->GetNumMaterials(); ++Slot)
			{
				Copy->SetMaterial(Slot, Held->GetMaterial(Slot));
			}
			Copy->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Copy->SetupAttachment(Body, Hand);
			Copy->SetRelativeTransform(Held->GetRelativeTransform());
			Copy->RegisterComponent();
		});
	}

	constexpr FCataclysmSkillVisual Effects[] = {
		// NOT BY THE SHOT'S OWN RADIUS: 40 cm made the tail less than half as long as it is meant.
		{TEXT("Death_Crossbow_Basic"), EMoment::Flight, DeathBoltTail, ESize::Body, BodyCm, 12},
		{TEXT("Death_Crossbow_Basic"), EMoment::Hit, DeathBoltStrikes, ESize::Body, BodyCm, StruckAtOnce},

		// Carrion Crows.
		{TEXT("Death_Crossbow_Support"), CrowStrikes, DeathFeathers, ESize::Body, BodyCm, 8},
		{TEXT("Death_Crossbow_Support"), EMoment::AllRound, DeathWheel, ESize::Radius, WheelCm, 2},
		{TEXT("Death_Crossbow_Support"), EMoment::Hit, DeathNick, ESize::Body, BodyCm, StruckAtOnce},

		// Coffin Nail.
		{TEXT("Death_Crossbow_Heavy"), EMoment::Flight, DeathBoltTail, ESize::Radius, BoltTailCm, 12},
		{TEXT("Death_Crossbow_Heavy"), EMoment::Hit, DeathNick, ESize::Body, BodyCm, StruckAtOnce},
		{TEXT("Death_Crossbow_Heavy"), EMoment::Nailed, DeathNailed, ESize::Body, BodyCm, StruckAtOnce},

		// None Spared.
		{TEXT("Death_Crossbow_Ultimate"), EMoment::Flight, DeathBoltTail, ESize::Body, BodyCm, 24},
		{TEXT("Death_Crossbow_Ultimate"), EMoment::Hit, DeathNick, ESize::Body, BodyCm, StruckAtOnce},
		{TEXT("Death_Crossbow_Ultimate"), CandleSmokes, DeathCandleGoes, ESize::Body, BodyCm, 12},
		{TEXT("Death_Crossbow_Ultimate"), LineBehindIt, DeathBoltLine, ESize::Length, BoltLineCm, 24},

		// Parting Shot.
		{TEXT("Death_Crossbow_Movement"), EMoment::Leave, DeathCrumbs, ESize::Body, BodyCm, 3},
		{TEXT("Death_Crossbow_Movement"), EMoment::Arrive, DeathCrumbs, ESize::Body, BodyCm, 3},
		{TEXT("Death_Crossbow_Movement"), EMoment::Flight, DeathBoltTail, ESize::Body, BodyCm, 8},
		{TEXT("Death_Crossbow_Movement"), EMoment::Hit, DeathNick, ESize::Body, BodyCm, StruckAtOnce},
		{TEXT("Death_Crossbow_Movement"), RimeCracksOff, DeathRimeOff, ESize::Body, BodyCm, StruckAtOnce},

		// Effigy.
		{TEXT("Death_Crossbow_Special"), EMoment::Rises, DeathEarth, ESize::Body, ServantCapsuleCm, 6},
		{TEXT("Death_Crossbow_Special"), EMoment::Finish, DeathCrumble, ESize::Body, BodyCm, 6},
	};

	const FCataclysmDeathLook Signs[] = {
		{TEXT("Death_Crossbow_Basic"), EMoment::Flight, &BoltFlies, ESign::Nail},
		{TEXT("Death_Crossbow_Support"), EMoment::While, &CrowsCircle, ESign::Crow},
		{TEXT("Death_Crossbow_Support"), EMoment::Ordered, &CrowDives, ESign::Crow, nullptr, nullptr, FCataclysmDeathFlock::DivesSeconds + FCataclysmDeathFlock::GoesSeconds},
		{TEXT("Death_Crossbow_Support"), EMoment::Finish, &CrowsLeave, ESign::Crow, nullptr, nullptr, FCataclysmDeathFlock::GoesSeconds},
		{TEXT("Death_Crossbow_Support"), EMoment::AllRound, &CrowsWheel, ESign::Crow, nullptr, nullptr, 0.55f + FCataclysmDeathFlock::GoesSeconds},
		{TEXT("Death_Crossbow_Heavy"), EMoment::Flight, &NailFlies, ESign::Nail},
		{TEXT("Death_Crossbow_Heavy"), EMoment::Nailed, &NailStaysIn, ESign::Nail, nullptr, nullptr, UntilItEndsItself},
		{TEXT("Death_Crossbow_Ultimate"), EMoment::Loosed, &CandleGoesOut, ESign::Candle, nullptr, nullptr, UntilItEndsItself},
		{TEXT("Death_Crossbow_Ultimate"), EMoment::Flight, &BoltThatSparesNone, ESign::Nail},
		{TEXT("Death_Crossbow_Ultimate"), EMoment::Hit, &RotsWhereABoltStruck, ESign::Count, FCataclysmDeathSigns::BodyMaterial, nullptr, 0.5f},
		{TEXT("Death_Crossbow_Ultimate"), EMoment::Wound, &RotsWhereABoltStruck, ESign::Count, FCataclysmDeathSigns::BodyMaterial},
		{TEXT("Death_Crossbow_Movement"), EMoment::Flight, &SeamUnderTheBolt, ESign::Nail, nullptr, nullptr, 2.0f, ESign::Frost},
		{TEXT("Death_Crossbow_Movement"), EMoment::Hit, &RimeClimbsTheLegs, ESign::Count, FCataclysmDeathSigns::BodyMaterial, nullptr, 0.5f},
		{TEXT("Death_Crossbow_Special"), EMoment::Rises, &BrokenGraveUnder, ESign::Earth, nullptr, nullptr, 3.2f},
		{TEXT("Death_Crossbow_Special"), EMoment::Stands, &HoldsYourWeapon},
	};
}

TConstArrayView<FCataclysmSkillVisual> CataclysmDeathLookParts::CrossbowEffects()
{
	return CataclysmSkillVisualsDeathCrossbowFile::Effects;
}

TConstArrayView<FCataclysmDeathLook> CataclysmDeathLookParts::CrossbowSigns()
{
	return CataclysmSkillVisualsDeathCrossbowFile::Signs;
}
