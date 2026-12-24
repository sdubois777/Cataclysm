// Copyright Stephen Dubois. All Rights Reserved.

#include "AbilitySystem/CataclysmDeathLookParts.h"

#include "AbilitySystem/CataclysmDeathGraves.h"
#include "AbilitySystem/CataclysmDeathStones.h"
#include "AbilitySystem/CataclysmDebuffs.h"
#include "AbilitySystem/CataclysmEffectPlacement.h"
#include "AbilitySystem/CataclysmMinion.h"
#include "AbilitySystem/CataclysmProjectile.h"
#include "AbilitySystem/CataclysmSkillVisualRows.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "Items/CataclysmWeaponMeshes.h"
#include "NiagaraComponent.h"
#include "TimerManager.h"

/** THE LOOKS OF DEATH'S GREATSWORD (`docs/Skill_Looks.md`, "Death"). As `CataclysmSkillVisualsDeath.cpp`, which joins these rows to its own. THE SIZES AND
 *  SECONDS ARE FIRST FIGURES (2026-12-23), to be judged in pictures at the game's own camera. */
namespace CataclysmSkillVisualsDeathGreatswordFile
{
	using EMoment = ECataclysmVisualMoment;
	using ESize = ECataclysmVisualSize;
	using ESign = ECataclysmDeathSign;
	using CataclysmSkillVisualRows::StruckAtOnce;
	using namespace CataclysmDeathLookParts;
	/** By its own name here: the engine has a class called FScene. */
	using FScene = FCataclysmDeathScene;

	constexpr const TCHAR* DeathArc = TEXT("/Game/Effects/Systems/Skills/NS_Death_Arc.NS_Death_Arc");
	constexpr const TCHAR* DeathMist = TEXT("/Game/Effects/Systems/Skills/NS_Death_Mist.NS_Death_Mist");
	constexpr const TCHAR* DeathMistOut = TEXT("/Game/Effects/Systems/Skills/NS_Death_Mist_Out.NS_Death_Mist_Out");
	constexpr const TCHAR* DeathFlare = TEXT("/Game/Effects/Systems/Skills/NS_Death_Flare.NS_Death_Flare");
	constexpr const TCHAR* DeathRust = TEXT("/Game/Effects/Systems/Skills/NS_Death_Rust.NS_Death_Rust");
	constexpr const TCHAR* DeathFlakes = TEXT("/Game/Effects/Systems/Skills/NS_Death_Flakes.NS_Death_Flakes");
	constexpr const TCHAR* DeathBarrow = TEXT("/Game/Effects/Systems/Skills/NS_Death_Barrow.NS_Death_Barrow");
	constexpr const TCHAR* DeathSheds = TEXT("/Game/Effects/Systems/Skills/NS_Death_Sheds.NS_Death_Sheds");
	constexpr const TCHAR* DeathSlab = TEXT("/Game/Effects/Systems/Skills/NS_Death_Slab.NS_Death_Slab");

	// HOW LARGE EACH IS AT SCALE ONE, as `tools/generate_death_effects.py` builds it.
	constexpr float ArcCm = 300.0f;
	constexpr float MistCm = 800.0f;
	constexpr float RustCm = 450.0f;
	constexpr float BarrowCm = 500.0f;
	constexpr float SlabCm = 400.0f;

	/** Where this file keeps the light in a minion's eyes: the game asks for no such moment of this skill. */
	constexpr EMoment EyesFlare = EMoment::Finish;

	// ---------------------------------------------------------------- Grave Muster

	/** One place at the edge of the mist, and the stone that stands there now. */
	struct FStoneByTheEdge
	{
		TWeakObjectPtr<ACataclysmModelLook> Look;
		FVector At = FVector::ZeroVector;
		double SankAt = -100.0;
	};

	/** Whether a stone may come up there: floor under it, as high as at the user's feet, and no wall between. */
	bool HasRoomForAStone(const AActor& Wearer, const FVector& At)
	{
		constexpr double StepCm = 60.0;
		const UWorld* World = Wearer.GetWorld();
		const FVector Eyes = Wearer.GetActorLocation();
		const double Feet = Eyes.Z - Wearer.GetSimpleCollisionHalfHeight();
		float FloorZ = 0.0f;
		if (!World || !CataclysmEffectPlacement::FloorSurfaceUnder(World, FVector(At.X, At.Y, Eyes.Z), FloorZ) || FMath::Abs(FloorZ - Feet) > StepCm)
		{
			return false;
		}
		FCollisionQueryParams Asks(SCENE_QUERY_STAT(CataclysmGraveMusterStone), /*bTraceComplex=*/false, &Wearer);
		return !World->LineTraceTestByObjectType(Eyes, FVector(At.X, At.Y, Eyes.Z), FCollisionObjectQueryParams(ECC_WorldStatic), Asks);
	}

	/**
	 * Gravestones round the edge of the mist. THEY STAND WHERE THEY CAME UP: as the user walks, those the mist has left behind sink, and others rise ahead. None
	 * comes nearer than seven eighths of the radius, so that none hides a fight, and none is higher than a hip.
	 */
	void StonesAtTheEdge(const FScene& Scene)
	{
		constexpr int32 Stones = 14;
		constexpr float AskEverySeconds = 0.2f;
		constexpr double StandsAt = 0.95;
		constexpr double NearestShare = 0.875;
		constexpr double FarthestShare = 1.12;
		constexpr double RestsSeconds = 0.8;
		constexpr double WalksCmPerSecond = 50.0;
		/** One right ahead of a walking user would be run into the circle at once, and one right behind would be left at once. */
		constexpr double AcrossTheWay = 0.55;
		static constexpr float KneeToHipPercent[] = {100.0f, 78.0f, 90.0f, 70.0f, 96.0f};
		const float RadiusCm = Scene.Place.RadiusCm;
		if (!Scene.Shown.On() || RadiusCm <= 0.0f)
		{
			return;
		}
		const float Smaller = FMath::Min(1.0f, RadiusCm / MistCm);
		// HELD HERE and not by the look, which would remember every stone of a long walk.
		const TSharedRef<TArray<FStoneByTheEdge>> Held = MakeShared<TArray<FStoneByTheEdge>>();
		Held->SetNum(Stones);
		Scene.Shown.AtTheEnd([Held]
		{
			for (const FStoneByTheEdge& One : *Held)
			{
				if (One.Look.IsValid())
				{
					One.Look->Close();
				}
			}
		});
		const auto Ask = [RadiusCm, Smaller, Held](ACataclysmDeathShown& Shown)
		{
			const USceneComponent* On = Shown.On();
			const AActor* Wearer = On ? On->GetOwner() : nullptr;
			const UWorld* World = Shown.GetWorld();
			if (!Wearer || !World)
			{
				return;
			}
			TArray<FStoneByTheEdge>& All = *Held;
			const double Now = World->GetTimeSeconds();
			const FVector Middle = Wearer->GetActorLocation();
			const FVector Walks = Wearer->GetVelocity();
			const bool bWalks = Walks.Size2D() > WalksCmPerSecond;
			for (int32 Index = 0; Index < Stones; ++Index)
			{
				FStoneByTheEdge& One = All[Index];
				if (One.Look.IsValid() && !One.Look->IsEnding())
				{
					const double Far = FVector::Dist2D(One.At, Middle) / RadiusCm;
					if (Far < NearestShare || Far > FarthestShare)
					{
						One.Look->Close();
						One.SankAt = Now;
					}
					continue;
				}
				if (Now - One.SankAt < RestsSeconds)
				{
					continue;
				}
				const FVector Out = FVector::ForwardVector.RotateAngleAxis(360.0 * (Index + FMath::FRandRange(-0.28, 0.28)) / Stones, FVector::UpVector);
				if (bWalks && FMath::Abs(FVector::DotProduct(Out, Walks.GetSafeNormal2D())) > AcrossTheWay)
				{
					continue;
				}
				One.At = Middle + Out * RadiusCm * StandsAt;
				if (HasRoomForAStone(*Wearer, One.At))
				{
					One.Look = FCataclysmDeathStones::StoneAt(*Wearer, One.At, Middle, KneeToHipPercent[Index % UE_ARRAY_COUNT(KneeToHipPercent)] * Smaller, Index % 3, 0.0f);
				}
				One.SankAt = Now;
			}
		};
		Scene.Shown.Every(AskEverySeconds, Ask);
	}

	/** Rime at the feet of whoever it slows: by 20 of a hundred while the mist lies, and by 40 for the seconds of its enchantment's one call, which alone says how
	 *  long that is. */
	void MusteredSlow(const FScene& Scene)
	{
		constexpr float InTheMistPercent = 20.0f;
		constexpr float ByTheCallPercent = 40.0f;
		if (ACharacter* Enemy = EnemyOf(Scene))
		{
			RimeWhileSlowed(Scene, *Enemy, Scene.Place.Seconds > 0.0f ? ByTheCallPercent : InTheMistPercent);
		}
	}

	/** The eyes of one of the user's own dead flare up. ITS BODY MAY COME LATER than the minion does. Nothing on the user, whom the aura helps as well. */
	void EyesOfTheDead(const FScene& Scene)
	{
		constexpr float AskEverySeconds = 0.25f;
		constexpr int32 AsksForABody = 3;
		const USceneComponent* On = Scene.Shown.On();
		if (!On || !Cast<ACataclysmMinion>(On->GetOwner()))
		{
			return;
		}
		using FLit = TArray<TWeakObjectPtr<UObject>>;
		const TSharedRef<FLit> Lit = MakeShared<FLit>();
		Scene.Shown.AtTheEnd([Lit] { FCataclysmSkillVisuals::EndLasting(*Lit); });
		const auto Light = [Lit, Row = Scene.SkillRow, Asks = 0, bDone = false](ACataclysmDeathShown& Shown) mutable
		{
			const FName Head(TEXT("head"));
			const USceneComponent* Now = Shown.On();
			ACataclysmMinion* Its = Now ? Cast<ACataclysmMinion>(Now->GetOwner()) : nullptr;
			if (bDone || !Its)
			{
				return;
			}
			USkeletalMeshComponent* Body = Its->GetMesh();
			const bool bHead = Body && Body->GetSkeletalMeshAsset() && Body->GetBoneIndex(Head) != INDEX_NONE;
			if (!bHead && ++Asks < AsksForABody)
			{
				return;
			}
			bDone = true;
			const double High = HeightOf(Its);
			const FVector Eyes = bHead ? Body->GetBoneLocation(Head) + FVector(0.0, 0.0, High * 0.045) : Its->GetActorLocation() + FVector(0.0, 0.0, High * 0.2);
			USceneComponent* Holds = bHead ? static_cast<USceneComponent*>(Body) : Its->GetRootComponent();
			const FVector Offset = Holds->GetSocketTransform(bHead ? Head : NAME_None).InverseTransformPosition(Eyes);
			*Lit = FCataclysmSkillVisuals::BeginLasting(Its, Row, Death, EyesFlare, Holds, bHead ? Head : NAME_None, Offset);
			for (const TWeakObjectPtr<UObject>& One : *Lit)
			{
				// WITH THE HEAD, wherever that turns.
				if (USceneComponent* Shines = Cast<USceneComponent>(One.Get()))
				{
					Shines->SetUsingAbsoluteRotation(false);
					Shines->SetWorldRotation(Its->GetActorForwardVector().ToOrientationQuat());
				}
			}
		};
		Scene.Shown.Every(AskEverySeconds, Light);
	}

	// ---------------------------------------------------------------- Gravebell

	/** The bell that hangs beside a user until the blow falls. */
	TMap<TWeakObjectPtr<const AActor>, TWeakObjectPtr<ACataclysmModelLook>>& Hanging()
	{
		static TMap<TWeakObjectPtr<const AActor>, TWeakObjectPtr<ACataclysmModelLook>> All;
		return All;
	}

	/** As the swing begins the bell sways back. THIS LOOK IS ENDED A MOMENT BEFORE THE BLOW IS DRAWN, so it does not hold the bell: a bell that no blow has taken
	 *  shortly after goes, because the swing was given up. */
	void BellSwaysBack(const FScene& Scene)
	{
		constexpr float WaitsForTheBlowSeconds = 0.15f;
		if (Scene.Place.bFromADevice || Scene.Place.bFromACopy)
		{
			return;
		}
		TMap<TWeakObjectPtr<const AActor>, TWeakObjectPtr<ACataclysmModelLook>>& All = Hanging();
		for (auto It = All.CreateIterator(); It; ++It)
		{
			if (!It.Key().IsValid() || !It.Value().IsValid())
			{
				It.RemoveCurrent();
			}
		}
		// THE PLACE IT IS TOLD IS THE MIDDLE of the strike to come, or the feet for one on every side (as `GrassStands`).
		const bool bOnEverySide = FVector::Dist2D(Scene.Place.At, Scene.Place.Toward) > Scene.Place.RadiusCm * 0.75;
		const FVector Feet = bOnEverySide ? Scene.Place.At : Scene.Place.At * 2.0 - Scene.Place.Toward;
		ACataclysmModelLook* Bell = FCataclysmDeathStones::BellBeside(Scene.User, Feet, Scene.Place.Toward, Scene.Place.RadiusCm, 0.0f);
		if (!Bell)
		{
			return;
		}
		All.Add(&Scene.User, Bell);
		Scene.Shown.AtTheEnd([Its = TWeakObjectPtr<ACataclysmModelLook>(Bell), Whose = TWeakObjectPtr<const AActor>(&Scene.User)]
		{
			UWorld* World = Its.IsValid() ? Its->GetWorld() : nullptr;
			if (!World)
			{
				return;
			}
			FTimerHandle Then;
			World->GetTimerManager().SetTimer(Then, FTimerDelegate::CreateWeakLambda(Its.Get(), [Its, Whose]
			{
				const TWeakObjectPtr<ACataclysmModelLook>* Still = Hanging().Find(Whose);
				if (Still && *Still == Its)
				{
					Hanging().Remove(Whose);
					Its->Close();
				}
			}), WaitsForTheBlowSeconds, /*bLoop=*/false);
		});
	}

	/** And as the blow falls it swings through the arc behind the blade. A trap's, a gadget's or a copy's comes with its blow. */
	void BellTolls(const FScene& Scene)
	{
		ACataclysmModelLook* Bell = nullptr;
		if (!Scene.Place.bFromADevice && !Scene.Place.bFromACopy)
		{
			TWeakObjectPtr<ACataclysmModelLook> Before;
			Hanging().RemoveAndCopyValue(&Scene.User, Before);
			Bell = Before.IsValid() && !Before->IsEnding() ? Before.Get() : nullptr;
		}
		if (!Bell)
		{
			Bell = FCataclysmDeathStones::BellBeside(Scene.User, Scene.Place.At, Scene.Place.Toward, static_cast<float>(FVector::Dist2D(Scene.Place.At, Scene.Place.Toward)), 0.0f);
		}
		if (Bell)
		{
			FCataclysmDeathStones::Toll(*Bell);
			Scene.Shown.Add(Bell);
		}
	}

	void RotsGrey(const FScene& Scene)
	{
		RotTheWound(Scene);
	}

	/** Its enchantment: a round patch frozen black, with a pale light deep in its cracks. NO RIME, because it slows nobody. */
	void DeadGround(const FScene& Scene)
	{
		Scene.Shown.Add(FCataclysmDeathGraves::DeadEarth(Scene.User, Scene.Place.At, Scene.Place.RadiusCm * 2.0f, 0.0f));
	}

	/** Its other enchantment, thrown: the greatsword hangs point down in the air and swings as a bell does, out through the line and back. */
	void SwordHangsAndSwings(const FScene& Scene)
	{
		constexpr float EachFrameSeconds = 1.0f / 60.0f;
		constexpr double SwingsDegrees = 38.0;
		constexpr double ThereAndBackSeconds = 0.55;
		/** Its point is so far under the line it flies along, and what it hangs from so far over it. */
		const FVector Point(0.0, 0.0, -62.0);
		const FVector HangsFrom(0.0, 0.0, 95.0);
		const USceneComponent* On = Scene.Shown.On();
		ACataclysmProjectile* Shot = On ? Cast<ACataclysmProjectile>(On->GetOwner()) : nullptr;
		UStaticMeshComponent* Sword = Shot ? Shot->PlaceholderBody.Get() : nullptr;
		float Scale = 1.0f;
		const FName Base(TEXT("Weapon_Greatsword"));
		const UDataTable* Table = UCataclysmWeaponMeshes::LoadTable();
		UStaticMesh* Mesh = Sword ? UCataclysmWeaponMeshes::MeshFor(Table, Base, Scale) : nullptr;
		if (!Mesh || Sword->GetStaticMesh() != Mesh)
		{
			return;
		}
		const FTransform Hangs = UCataclysmWeaponMeshes::LodgedFor(Table, Base, Mesh->GetBounds(), Scale, Point, FVector::ForwardVector);
		// IT DOES NOT TURN AS A THROWN WEAPON DOES.
		Shot->SpinsAsThrown(0.0f);
		Sword->SetRelativeTransform(Hangs);
		Scene.Shown.Every(EachFrameSeconds, [Its = TWeakObjectPtr<UStaticMeshComponent>(Sword), Hangs, HangsFrom, Began = Scene.World.GetTimeSeconds()](ACataclysmDeathShown& Shown)
		{
			if (Its.IsValid())
			{
				const double Turned = SwingsDegrees * FMath::Sin((Shown.GetWorld()->GetTimeSeconds() - Began) / ThereAndBackSeconds * 2.0 * UE_DOUBLE_PI);
				const FQuat Swings(FVector::RightVector, FMath::DegreesToRadians(Turned));
				Its->SetRelativeTransform(Hangs * FTransform(-HangsFrom) * FTransform(Swings) * FTransform(HangsFrom));
			}
		});
	}

	// ---------------------------------------------------------------- Barrow Guard and Barrow Leap

	/** Rime on whoever the blow slowed. BOTH ROWS STATE 30 of a hundred. */
	void RimeFromTheGrave(const FScene& Scene)
	{
		constexpr float SlowedByPercent = 30.0f;
		if (ACharacter* Enemy = EnemyOf(Scene))
		{
			RimeWhileSlowed(Scene, *Enemy, SlowedByPercent);
		}
	}

	/** Under which user a slab closed, and when it was gone again. */
	TMap<TWeakObjectPtr<const AActor>, double>& CameOutAt()
	{
		static TMap<TWeakObjectPtr<const AActor>, double> All;
		return All;
	}

	/** As long as a grave is, and a little longer for a wider blow. */
	float SlabLongFor(float RadiusCm)
	{
		return 200.0f * FMath::Clamp(RadiusCm / SlabCm, 0.6f, 1.5f);
	}

	/** Barrow Leap's enchantment: a grave slab closes over the user and trembles until they burst out. */
	void SlabCloses(const FScene& Scene)
	{
		/** The most it holds (`leap_held_sink_seconds` in `game/Data/EnchantmentEffects.csv`). */
		constexpr float HoldsSeconds = 2.0f;
		Scene.Shown.Add(FCataclysmDeathStones::SlabOver(Scene.User, Scene.Place.At, Scene.Place.At + Scene.User.GetActorForwardVector(), SlabLongFor(Scene.Place.RadiusCm), HoldsSeconds));
		Scene.Shown.AtTheEnd([Whose = TWeakObjectPtr<const AActor>(&Scene.User)]
		{
			if (Whose.IsValid() && Whose->GetWorld())
			{
				CameOutAt().Add(Whose, Whose->GetWorld()->GetTimeSeconds());
			}
		});
	}

	/** Where the leap lands a slab comes up and cracks under the heels; after a sink the one that closed breaks open from below. */
	void SlabCracks(const FScene& Scene)
	{
		constexpr float LiesSeconds = 1.7f;
		constexpr double SameMomentSeconds = 0.1;
		double CameOut = -100.0;
		CameOutAt().RemoveAndCopyValue(&Scene.User, CameOut);
		const double Since = Scene.World.GetTimeSeconds() - CameOut;
		const bool bFromBelow = Since >= 0.0 && Since < SameMomentSeconds;
		Scene.Shown.Add(FCataclysmDeathStones::SlabBreaks(Scene.User, Scene.Place.At, Scene.Place.At + Scene.User.GetActorForwardVector(), SlabLongFor(Scene.Place.RadiusCm), bFromBelow, LiesSeconds));
	}

	constexpr FCataclysmSkillVisual Effects[] = {
		{TEXT("Death_Greatsword_Basic"), EMoment::Way, DeathArc, ESize::Length, ArcCm, 4},
		{TEXT("Death_Greatsword_Basic"), EMoment::Hit, DeathNick, ESize::Body, BodyCm, StruckAtOnce},

		// Grave Muster. Its mist for as long as it is carried; with its enchantment one ring of it.
		{TEXT("Death_Greatsword_Support"), EMoment::While, DeathMist, ESize::Radius, MistCm, 6},
		{TEXT("Death_Greatsword_Support"), EMoment::Wave, DeathMistOut, ESize::Radius, MistCm, 3},
		{TEXT("Death_Greatsword_Support"), EyesFlare, DeathFlare, ESize::Body, BodyCm, StruckAtOnce},
		{TEXT("Death_Greatsword_Support"), RimeCracksOff, DeathRimeOff, ESize::Body, BodyCm, StruckAtOnce},

		// Gravebell.
		{TEXT("Death_Greatsword_Heavy"), EMoment::Way, DeathRust, ESize::Length, RustCm, 4},
		{TEXT("Death_Greatsword_Heavy"), EMoment::Flight, DeathFlakes, ESize::Body, BodyCm, 4},
		{TEXT("Death_Greatsword_Heavy"), EMoment::Hit, DeathReaped, ESize::Body, BodyCm, StruckAtOnce},

		// Barrow Guard.
		{TEXT("Death_Greatsword_Ultimate"), EMoment::Arrive, DeathBarrow, ESize::Radius, BarrowCm, 3},
		{TEXT("Death_Greatsword_Ultimate"), EMoment::Rises, DeathEarth, ESize::Body, BodyCm, 6},
		{TEXT("Death_Greatsword_Ultimate"), EMoment::Hit, DeathNick, ESize::Body, BodyCm, StruckAtOnce},
		{TEXT("Death_Greatsword_Ultimate"), EMoment::Carried, DeathSheds, ESize::Body, BodyCm, 6},
		{TEXT("Death_Greatsword_Ultimate"), EMoment::Crossed, DeathNick, ESize::Body, BodyCm, StruckAtOnce},
		{TEXT("Death_Greatsword_Ultimate"), RimeCracksOff, DeathRimeOff, ESize::Body, BodyCm, StruckAtOnce},

		// Barrow Leap.
		{TEXT("Death_Greatsword_Movement"), EMoment::Leave, DeathCrumbs, ESize::Body, BodyCm, 3},
		{TEXT("Death_Greatsword_Movement"), EMoment::Arrive, DeathSlab, ESize::Radius, SlabCm, 4},
		{TEXT("Death_Greatsword_Movement"), EMoment::Hit, DeathNick, ESize::Body, BodyCm, StruckAtOnce},
		{TEXT("Death_Greatsword_Movement"), RimeCracksOff, DeathRimeOff, ESize::Body, BodyCm, StruckAtOnce},

		// Wailing Host. Each face is the minion's own body (`CataclysmMinionBodiesDeath.cpp`); with its enchantment it goes in at the chest and out at the back.
		{TEXT("Death_Greatsword_Special"), EMoment::Cast, DeathCrumbs, ESize::Body, BodyCm, 3},
		{TEXT("Death_Greatsword_Special"), EMoment::Rises, DeathEarth, ESize::Body, BodyCm, StruckAtOnce},
		{TEXT("Death_Greatsword_Special"), EMoment::Crossed, DeathLoose, ESize::Body, BodyCm, StruckAtOnce},
	};

	const FCataclysmDeathLook Signs[] = {
		{TEXT("Death_Greatsword_Support"), EMoment::While, &StonesAtTheEdge, ESign::Stone},
		{TEXT("Death_Greatsword_Support"), EMoment::Cursed, &MusteredSlow, ESign::Count, FCataclysmDeathSigns::BodyMaterial, nullptr, 2.0f, ESign::Earth},
		{TEXT("Death_Greatsword_Support"), EMoment::Sheltered, &EyesOfTheDead},
		{TEXT("Death_Greatsword_Heavy"), EMoment::Cast, &BellSwaysBack, ESign::Toll},
		{TEXT("Death_Greatsword_Heavy"), EMoment::Way, &BellTolls, ESign::Toll, nullptr, nullptr, 0.75f},
		{TEXT("Death_Greatsword_Heavy"), EMoment::Wound, &RotsGrey, ESign::Count, FCataclysmDeathSigns::BodyMaterial},
		{TEXT("Death_Greatsword_Heavy"), EMoment::LeftBehind, &DeadGround, ESign::Earth},
		{TEXT("Death_Greatsword_Heavy"), EMoment::Flight, &SwordHangsAndSwings},
		{TEXT("Death_Greatsword_Ultimate"), EMoment::Rises, &GraveUnder, ESign::Earth, nullptr, nullptr, 3.2f},
		{TEXT("Death_Greatsword_Ultimate"), EMoment::Hit, &RimeFromTheGrave, ESign::Count, FCataclysmDeathSigns::BodyMaterial, nullptr, 0.5f, ESign::Earth},
		{TEXT("Death_Greatsword_Movement"), EMoment::Open, &SlabCloses, ESign::Slab},
		{TEXT("Death_Greatsword_Movement"), EMoment::Arrive, &SlabCracks, ESign::SlabBroken},
		{TEXT("Death_Greatsword_Movement"), EMoment::Hit, &RimeFromTheGrave, ESign::Count, FCataclysmDeathSigns::BodyMaterial, nullptr, 0.5f, ESign::Earth},
		{TEXT("Death_Greatsword_Special"), EMoment::Rises, &GraveUnder, ESign::Earth, nullptr, nullptr, 3.2f},
	};
}

TConstArrayView<FCataclysmSkillVisual> CataclysmDeathLookParts::GreatswordEffects()
{
	return CataclysmSkillVisualsDeathGreatswordFile::Effects;
}

TConstArrayView<FCataclysmDeathLook> CataclysmDeathLookParts::GreatswordSigns()
{
	return CataclysmSkillVisualsDeathGreatswordFile::Signs;
}
