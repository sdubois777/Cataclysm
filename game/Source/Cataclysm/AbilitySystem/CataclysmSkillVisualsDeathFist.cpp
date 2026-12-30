// Copyright Stephen Dubois. All Rights Reserved.

#include "AbilitySystem/CataclysmDeathLookParts.h"

#include "AbilitySystem/CataclysmDeathGrips.h"
#include "AbilitySystem/CataclysmDeathSign.h"
#include "AbilitySystem/CataclysmModelLook.h"
#include "AbilitySystem/CataclysmProjectile.h"
#include "AbilitySystem/CataclysmSkillTemplates.h"
#include "AbilitySystem/CataclysmSkillVisualRows.h"
#include "AbilitySystem/CataclysmTargeting.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "AbilitySystemComponent.h"
#include "Character/CataclysmBodySlide.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"

/** THE LOOKS OF DEATH'S FIST (`docs/Skill_Looks.md`, "Death"): poison and open wounds, laid on by hand. As `CataclysmSkillVisualsDeathSword.cpp`. THE SIZES AND
 *  SECONDS ARE FIRST FIGURES (2026-12-25), to be judged in pictures at the game's own camera. */
namespace CataclysmSkillVisualsDeathFistFile
{
	using EMoment = ECataclysmVisualMoment;
	using ESize = ECataclysmVisualSize;
	using ESign = ECataclysmDeathSign;
	using CataclysmSkillVisualRows::StruckAtOnce;
	using namespace CataclysmDeathLookParts;
	/** By its own name here: the engine has a class called FScene. */
	using FScene = FCataclysmDeathScene;
	using FLooks = TArray<TWeakObjectPtr<UObject>>;

	constexpr const TCHAR* DeathKnuckles = TEXT("/Game/Effects/Systems/Skills/NS_Death_Knuckles.NS_Death_Knuckles");
	constexpr const TCHAR* DeathStalkCrumbs = TEXT("/Game/Effects/Systems/Skills/NS_Death_Stalk_Crumbs.NS_Death_Stalk_Crumbs");
	constexpr const TCHAR* DeathDrips = TEXT("/Game/Effects/Systems/Skills/NS_Death_Drips.NS_Death_Drips");
	constexpr const TCHAR* DeathPoison = TEXT("/Game/Effects/Systems/Skills/NS_Death_Poison.NS_Death_Poison");
	constexpr const TCHAR* DeathBlood = TEXT("/Game/Effects/Systems/Skills/NS_Death_Blood.NS_Death_Blood");
	constexpr const TCHAR* DeathHemlockGoes = TEXT("/Game/Effects/Systems/Skills/NS_Death_Hemlock_Goes.NS_Death_Hemlock_Goes");
	constexpr const TCHAR* DeathSplinters = TEXT("/Game/Effects/Systems/Skills/NS_Death_Splinters.NS_Death_Splinters");
	constexpr const TCHAR* DeathCloses = TEXT("/Game/Effects/Systems/Skills/NS_Death_Closes.NS_Death_Closes");
	constexpr const TCHAR* DeathDustRuns = TEXT("/Game/Effects/Systems/Skills/NS_Death_Dust_Runs.NS_Death_Dust_Runs");
	constexpr const TCHAR* DeathEdges = TEXT("/Game/Effects/Systems/Skills/NS_Death_Edges.NS_Death_Edges");
	constexpr const TCHAR* DeathJuice = TEXT("/Game/Effects/Systems/Skills/NS_Death_Juice.NS_Death_Juice");

	// HOW LARGE EACH IS AT SCALE ONE, as `tools/generate_death_effects.py` builds it.
	constexpr float HemlockGoesCm = 400.0f;
	constexpr float SplintersCm = 100.0f;
	constexpr float DustRunsCm = 400.0f;
	/** To each side. */
	constexpr float EdgesCm = 200.0f;
	constexpr float JuiceCm = 100.0f;

	constexpr const TCHAR* WhileItIsPoisoned = TEXT("Keyword.DoT.Poison");

	// The game asks for none of these names of these skills: they are where this file keeps effects that it plays itself.
	constexpr EMoment OutOfTheSkin = EMoment::Fester;
	constexpr EMoment OffTheFists = EMoment::Under;
	constexpr EMoment BleedsAsItWalks = EMoment::Fester;
	constexpr EMoment EdgeAsItPasses = EMoment::Fester;
	constexpr EMoment BleedsAfterTheRush = EMoment::Under;

	// ---------------------------------------------------------------- Hemlock

	/** Dead stalks round both fists, until the buff is over. THEY CRUMBLE WHERE AN ARM MOVES FAST, and once as they grow. */
	void StalksRoundBothFists(const FScene& Scene)
	{
		constexpr float AsksEverySeconds = 0.05f;
		/** No oftener than this for one fist. */
		constexpr double CrumblesNoSoonerThanSeconds = 0.16;
		/** Past the body: faster than an arm swings in a run, slower than a blow. */
		constexpr double FastCmPerSecond = 260.0;
		const ACharacter* User = Cast<ACharacter>(&Scene.User);
		if (!User)
		{
			return;
		}
		for (const bool bLeft : {false, true})
		{
			ACataclysmModelLook* Look = FCataclysmDeathGrips::StalksRoundTheFist(Scene.User, *User, bLeft);
			if (!Look)
			{
				continue;
			}
			Scene.Shown.Add(Look);
			Scene.Shown.Every(AsksEverySeconds, [Its = TWeakObjectPtr<const ACataclysmModelLook>(Look), Whose = TWeakObjectPtr<const AActor>(&Scene.User), Row = Scene.SkillRow,
												 Was = Look->GetActorLocation() - Scene.User.GetActorLocation(), LastAt = Scene.World.GetTimeSeconds(), CrumbledAt = -1.0](ACataclysmDeathShown&) mutable
			{
				if (!Its.IsValid() || !Whose.IsValid())
				{
					return;
				}
				const double Now = Its->GetWorld()->GetTimeSeconds();
				const double Passed = Now - LastAt;
				if (Passed <= 0.0)
				{
					return;
				}
				const FVector Fist = Its->GetActorLocation();
				const FVector Is = Fist - Whose->GetActorLocation();
				const FVector Went = Is - Was;
				Was = Is;
				LastAt = Now;
				const bool bFirst = CrumbledAt < 0.0;
				if (!bFirst && (Went.Size() < FastCmPerSecond * Passed || Now - CrumbledAt < CrumblesNoSoonerThanSeconds))
				{
					return;
				}
				CrumbledAt = Now;
				FCataclysmVisualPlace Place;
				Place.At = Fist;
				Place.Toward = Fist + Went.GetSafeNormal(UE_SMALL_NUMBER, Whose->GetActorForwardVector()) * 100.0;
				Place.Body = Whose.Get();
				FCataclysmSkillVisuals::Play(Whose.Get(), Row, OffTheFists, Death, Place);
			});
		}
	}

	/** Bits of stalk and dark drops out of an enemy's chest, toward `From`. */
	void ThrowsOutDrops(const AActor& User, FName SkillRow, const AActor& Enemy, const FVector& From, bool bDevice)
	{
		const FVector Out = (From - Enemy.GetActorLocation()).GetSafeNormal2D(UE_KINDA_SMALL_NUMBER, Enemy.GetActorForwardVector());
		FCataclysmVisualPlace Chest;
		Chest.At = FCataclysmBodySlide::ChestSeenAt(Enemy) + Out * Enemy.GetSimpleCollisionRadius() * 0.7;
		Chest.Toward = Chest.At + Out * 100.0;
		Chest.Body = &Enemy;
		Chest.bFromADevice = bDevice;
		FCataclysmSkillVisuals::Play(&User, SkillRow, OutOfTheSkin, Death, Chest);
	}

	/** Stalks break out of the skin on the side the blow came from. THE LOOK LASTS AS LONG AS THE POISON, and they wither with it. */
	void StalksBreakOut(const FScene& Scene)
	{
		if (const ACharacter* Enemy = EnemyOf(Scene))
		{
			const FVector From = FCataclysmBodySlide::SeenAt(*Enemy) + (Scene.Place.Toward - Scene.Place.At).GetSafeNormal2D() * 200.0;
			Scene.Shown.Add(FCataclysmDeathGrips::StalksOutOf(Scene.User, *Enemy, From));
			ThrowsOutDrops(Scene.User, Scene.SkillRow, *Enemy, From, Scene.Place.bFromADevice);
		}
	}

	float HealthOf(const AActor& Enemy)
	{
		const UAbilitySystemComponent* Its = UCataclysmTargeting::AbilitySystemOf(&Enemy);
		return Its ? Its->GetNumericAttribute(UCataclysmVitalAttributeSet::GetHealthAttribute()) : 0.0f;
	}

	/** Its enchantment: the hemlock winds round one enemy, and drips whenever that one loses health. */
	void StalksWindRoundIt(const FScene& Scene)
	{
		constexpr float AsksEverySeconds = 0.05f;
		/** No oftener than this, or many small blows are one cloud. */
		constexpr double DripsNoSoonerThanSeconds = 0.3;
		const AActor* Enemy = Scene.Shown.On() ? Scene.Shown.On()->GetOwner() : nullptr;
		if (!Enemy)
		{
			return;
		}
		Scene.Shown.Add(FCataclysmDeathGrips::StalksRound(Scene.User, *Enemy));
		Scene.Shown.Every(AsksEverySeconds, [Whose = TWeakObjectPtr<const AActor>(&Scene.User), Row = Scene.SkillRow, bDevice = Scene.Place.bFromADevice, Was = HealthOf(*Enemy),
											 DrippedAt = -1.0, Turn = 0](ACataclysmDeathShown& Shown) mutable
		{
			const AActor* Its = Shown.On() ? Shown.On()->GetOwner() : nullptr;
			if (!Its || !Whose.IsValid())
			{
				return;
			}
			const float Now = HealthOf(*Its);
			const double Seconds = Its->GetWorld()->GetTimeSeconds();
			if (Now < Was && Seconds - DrippedAt >= DripsNoSoonerThanSeconds)
			{
				DrippedAt = Seconds;
				// ALL ROUND IT by turns, because the stalks are.
				ThrowsOutDrops(*Whose, Row, *Its, Its->GetActorLocation() + FRotator(0.0, 137.0 * ++Turn, 0.0).Vector() * 100.0, bDevice);
			}
			Was = Now;
		});
	}

	// ---------------------------------------------------------------- Gravetouch and Severing Rush

	/** BLACK DROPS WHERE IT WALKS, and none while it stands: a Bleed takes twice as much from one that moves. */
	void DropsAsItWalks(const FScene& Scene, EMoment Drips)
	{
		constexpr float AsksEverySeconds = 0.1f;
		/** Slower than this it counts as standing. */
		constexpr double WalksCmPerSecond = 40.0;
		const ACharacter* Enemy = EnemyOf(Scene);
		if (!Enemy)
		{
			return;
		}
		const TSharedRef<FLooks> Drops = MakeShared<FLooks>();
		Scene.Shown.Every(AsksEverySeconds, [Drops, Drips, Its = TWeakObjectPtr<const ACharacter>(Enemy), Row = Scene.SkillRow, Was = Enemy->GetActorLocation(), LastAt = Scene.World.GetTimeSeconds(),
											 bDrops = false](ACataclysmDeathShown&) mutable
		{
			if (!Its.IsValid())
			{
				return;
			}
			const double Now = Its->GetWorld()->GetTimeSeconds();
			const double Passed = Now - LastAt;
			if (Passed <= 0.0)
			{
				return;
			}
			const FVector Is = Its->GetActorLocation();
			const bool bWalks = FVector::Dist2D(Is, Was) > WalksCmPerSecond * Passed;
			Was = Is;
			LastAt = Now;
			if (bWalks == bDrops)
			{
				return;
			}
			bDrops = bWalks;
			FCataclysmSkillVisuals::EndLasting(*Drops);
			if (bWalks)
			{
				// AS LARGE AS THE ENEMY, who is therefore named as its user.
				*Drops = FCataclysmSkillVisuals::BeginLasting(const_cast<ACharacter*>(Its.Get()), Row, Death, Drips, FCataclysmBodySlide::HangsOn(*Its));
			}
		});
		Scene.Shown.AtTheEnd([Drops] { FCataclysmSkillVisuals::EndLasting(*Drops); });
	}

	/** The print of a hand sinks into the chest, and stays as long as the wound bleeds. */
	void HandSinksIn(const FScene& Scene)
	{
		if (const ACharacter* Enemy = EnemyOf(Scene))
		{
			const FVector From = FCataclysmBodySlide::SeenAt(*Enemy) + (Scene.Place.Toward - Scene.Place.At).GetSafeNormal2D() * 200.0;
			Scene.Shown.Add(FCataclysmDeathGrips::PrintOn(Scene.User, *Enemy, From));
			DropsAsItWalks(Scene, BleedsAsItWalks);
		}
	}

	void BleedsFromTheRush(const FScene& Scene)
	{
		DropsAsItWalks(Scene, BleedsAfterTheRush);
	}

	/** A blade of grey dust off each hip, AS FAR AS THE RUSH STRIKES, that runs with the body, and the line each cuts into the dust of the floor as it passes. */
	void EdgeAlongTheWay(const FScene& Scene)
	{
		constexpr float AgainEverySeconds = 0.02f;
		constexpr double RushIsSeenSeconds = UCataclysmMovementSkill::LeapSeconds;
		constexpr double EachCm = 90.0;
		const FVector From = Scene.Place.At;
		const FVector Way = Scene.Place.Toward - From;
		const double Long = Way.Size2D();
		if (Long < 1.0 || Scene.Place.RadiusCm <= 0.0f)
		{
			return;
		}
		// AT THE HIP of the body, which is what `At` has the middle of.
		constexpr double HipCm = 12.0;
		ACataclysmModelLook* Wings = FCataclysmDeathGrips::WingsOf(Scene.User, From + FVector(0.0, 0.0, HipCm), Way, Scene.Place.RadiusCm);
		if (Wings)
		{
			Scene.Shown.Add(Wings);
		}
		Scene.Shown.Every(AgainEverySeconds, [Its = TWeakObjectPtr<ACataclysmModelLook>(Wings), bOwn = IsTheUsersOwnSwing(Scene), bFlew = false, Share = 0.0, From, Long, Along = Way / Long, Radius = Scene.Place.RadiusCm, Whose = TWeakObjectPtr<const AActor>(&Scene.User), Row = Scene.SkillRow,
											  bDevice = Scene.Place.bFromADevice, Began = Scene.World.GetTimeSeconds(), Laid = 0.0](ACataclysmDeathShown& Shown) mutable
		{
			if (!Whose.IsValid())
			{
				return;
			}
			// WHERE THE BODY IS SEEN NOW, which attacks that are faster make sooner; by the clock for what a trap or a gadget does.
			const ACataclysmPlayerCharacter* Runner = bOwn ? Cast<ACataclysmPlayerCharacter>(Whose.Get()) : nullptr;
			double Now = (Shown.GetWorld()->GetTimeSeconds() - Began) / RushIsSeenSeconds;
			if (Runner && Runner->IsTheBodyFlying() && Share < 1.0)
			{
				bFlew = true;
				Now = FVector::DotProduct(Runner->GetMesh()->GetComponentLocation() - From, Along) / Long;
			}
			else if (bFlew)
			{
				Now = 1.0;
			}
			Share = FMath::Clamp(Now, Share, 1.0);
			if (Its.IsValid() && !Its->IsEnding())
			{
				Its->MoveTo(From + FVector(0.0, 0.0, HipCm) + Along * Long * Share);
				if (Share >= 0.98)
				{
					Its->Close();
				}
			}
			const double Passed = Share * Long;
			for (; Laid <= Passed; Laid += EachCm)
			{
				FCataclysmVisualPlace Edge;
				Edge.At = From + Along * Laid;
				Edge.Toward = Edge.At + Along * 100.0;
				Edge.RadiusCm = Radius;
				Edge.bFromADevice = bDevice;
				FCataclysmSkillVisuals::Play(Whose.Get(), Row, EdgeAsItPasses, Death, Edge);
			}
		});
	}

	/** Its burst: solid splinters of bone, as far as it strikes. */
	void SplintersFly(const FScene& Scene)
	{
		Scene.Shown.Add(FCataclysmDeathGrips::SplintersFrom(Scene.User, Scene.Place.At, Scene.Place.RadiusCm));
	}

	// ---------------------------------------------------------------- Nightshade

	/** The juice runs out over the floor, as far as it strikes, and dries. */
	void JuiceRunsOut(const FScene& Scene)
	{
		constexpr float LiesSeconds = 2.4f;
		Scene.Shown.Add(FCataclysmDeathGrips::Spill(Scene.User, Scene.Place.At, Scene.Place.RadiusCm, LiesSeconds));
	}

	/** The vial turns over in the air. ITS ENCHANTMENT: what hops on from where it broke is its broken neck. */
	void VialFlies(const FScene& Scene)
	{
		constexpr float NextFrameSeconds = 0.01f;
		// A FRAME LATER, because a shot is told that it is a bounce only after its look has begun.
		Scene.Shown.Every(NextFrameSeconds, [Whose = TWeakObjectPtr<const AActor>(&Scene.User), bThere = false](ACataclysmDeathShown& Shown) mutable
		{
			USceneComponent* On = Shown.On();
			if (bThere || !On || !Whose.IsValid())
			{
				return;
			}
			bThere = true;
			const ACataclysmProjectile* Shot = Cast<ACataclysmProjectile>(On->GetOwner());
			Shown.Add(FCataclysmDeathGrips::VialOn(*Whose, *On, Shot && Shot->BounceNumber > 0));
		});
	}

	void RimeAtTheFeet(const FScene& Scene)
	{
		/** THE ROW STATES 20 of a hundred. */
		constexpr float SlowedByPercent = 20.0f;
		if (ACharacter* Enemy = EnemyOf(Scene))
		{
			RimeWhileSlowed(Scene, *Enemy, SlowedByPercent);
		}
	}

	constexpr FCataclysmSkillVisual Effects[] = {
		{TEXT("Death_Fist_Basic"), EMoment::Hit, DeathKnuckles, ESize::Body, BodyCm, StruckAtOnce},

		// Hemlock.
		{TEXT("Death_Fist_Support"), OffTheFists, DeathStalkCrumbs, ESize::Body, BodyCm, 6},
		{TEXT("Death_Fist_Support"), OutOfTheSkin, DeathDrips, ESize::Body, BodyCm, StruckAtOnce},
		{TEXT("Death_Fist_Support"), EMoment::Wound, DeathPoison, ESize::Body, BodyCm, StruckAtOnce, WhileItIsPoisoned},
		{TEXT("Death_Fist_Support"), EMoment::HandedOn, DeathHemlockGoes, ESize::Length, HemlockGoesCm, 3},

		// Gravetouch.
		{TEXT("Death_Fist_Heavy"), EMoment::Hit, DeathKnuckles, ESize::Body, BodyCm * 0.8f, StruckAtOnce},
		{TEXT("Death_Fist_Heavy"), BleedsAsItWalks, DeathBlood, ESize::Body, BodyCm, StruckAtOnce},
		{TEXT("Death_Fist_Heavy"), EMoment::Rupture, DeathSplinters, ESize::Radius, SplintersCm, 6},

		// Quietus.
		{TEXT("Death_Fist_Ultimate"), EMoment::Hit, DeathCloses, ESize::Body, BodyCm * 0.8f, StruckAtOnce},
		{TEXT("Death_Fist_Ultimate"), EMoment::FireTaken, DeathCloses, ESize::Body, BodyCm, StruckAtOnce},
		{TEXT("Death_Fist_Ultimate"), EMoment::FireLeaps, DeathDustRuns, ESize::Length, DustRunsCm, StruckAtOnce},

		// Severing Rush.
		{TEXT("Death_Fist_Movement"), EdgeAsItPasses, DeathEdges, ESize::Radius, EdgesCm, 48},
		{TEXT("Death_Fist_Movement"), EMoment::Hit, DeathNick, ESize::Body, BodyCm, StruckAtOnce},
		{TEXT("Death_Fist_Movement"), BleedsAfterTheRush, DeathBlood, ESize::Body, BodyCm, StruckAtOnce},

		// Nightshade.
		{TEXT("Death_Fist_Special"), EMoment::Arrive, DeathJuice, ESize::Radius, JuiceCm, 6},
		{TEXT("Death_Fist_Special"), RimeCracksOff, DeathRimeOff, ESize::Body, BodyCm, StruckAtOnce},
	};

	const FCataclysmDeathLook Signs[] = {
		{TEXT("Death_Fist_Support"), EMoment::While, &StalksRoundBothFists, ESign::Stalks},
		{TEXT("Death_Fist_Support"), EMoment::Wound, &StalksBreakOut, ESign::Stalks},
		{TEXT("Death_Fist_Support"), EMoment::Cursed, &StalksWindRoundIt, ESign::Stalks},
		{TEXT("Death_Fist_Heavy"), EMoment::Wound, &HandSinksIn, ESign::Print},
		{TEXT("Death_Fist_Movement"), EMoment::Leave, &EdgeAlongTheWay, ESign::Wing, nullptr, nullptr, 0.5f},
		{TEXT("Death_Fist_Heavy"), EMoment::Rupture, &SplintersFly, ESign::Splinter, nullptr, nullptr, 1.8f},
		{TEXT("Death_Fist_Special"), EMoment::Arrive, &JuiceRunsOut, ESign::Spill, nullptr, nullptr, 2.5f},
		{TEXT("Death_Fist_Movement"), EMoment::Wound, &BleedsFromTheRush, ESign::Count},
		{TEXT("Death_Fist_Special"), EMoment::Flight, &VialFlies, ESign::Vial},
		{TEXT("Death_Fist_Special"), EMoment::Hit, &RimeAtTheFeet, ESign::Count, FCataclysmDeathSigns::BodyMaterial, nullptr, 0.5f},
	};
}

TConstArrayView<FCataclysmSkillVisual> CataclysmDeathLookParts::FistEffects()
{
	return CataclysmSkillVisualsDeathFistFile::Effects;
}

TConstArrayView<FCataclysmDeathLook> CataclysmDeathLookParts::FistSigns()
{
	return CataclysmSkillVisualsDeathFistFile::Signs;
}
