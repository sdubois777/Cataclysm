// Copyright Stephen Dubois. All Rights Reserved.

#include "AbilitySystem/CataclysmDeathLookParts.h"

#include "AbilitySystem/CataclysmClassResourceAttributeSet.h"
#include "AbilitySystem/CataclysmDeathBelow.h"
#include "AbilitySystem/CataclysmDeathBones.h"
#include "AbilitySystem/CataclysmDeathGraves.h"
#include "AbilitySystem/CataclysmDeathSign.h"
#include "AbilitySystem/CataclysmDebuffs.h"
#include "AbilitySystem/CataclysmReadyAssets.h"
#include "AbilitySystem/CataclysmSkillBodies.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmSkillVisualRows.h"
#include "AbilitySystem/CataclysmTargeting.h"
#include "AbilitySystemComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"

/** THE LOOKS OF DEATH'S SWORD (`docs/Skill_Looks.md`, "Death"): one enemy at a time, without haste. As `CataclysmSkillVisualsDeath.cpp`, which joins these rows to
 *  its own. THE SIZES AND SECONDS ARE FIRST FIGURES (2026-12-24), to be judged in pictures at the game's own camera. */
namespace CataclysmSkillVisualsDeathSwordFile
{
	using EMoment = ECataclysmVisualMoment;
	using ESize = ECataclysmVisualSize;
	using ESign = ECataclysmDeathSign;
	using CataclysmSkillVisualRows::StruckAtOnce;
	using namespace CataclysmDeathLookParts;
	/** By its own name here: the engine has a class called FScene. */
	using FScene = FCataclysmDeathScene;
	using FLooks = TArray<TWeakObjectPtr<UObject>>;

	constexpr const TCHAR* DeathSwordCut = TEXT("/Game/Effects/Systems/Skills/NS_Death_Sword_Cut.NS_Death_Sword_Cut");
	constexpr const TCHAR* DeathCreeps = TEXT("/Game/Effects/Systems/Skills/NS_Death_Creeps.NS_Death_Creeps");
	constexpr const TCHAR* DeathBloodRuns = TEXT("/Game/Effects/Systems/Skills/NS_Death_Blood_Runs.NS_Death_Blood_Runs");
	constexpr const TCHAR* DeathLine = TEXT("/Game/Effects/Systems/Skills/NS_Death_Line.NS_Death_Line");
	constexpr const TCHAR* DeathMercy = TEXT("/Game/Effects/Systems/Skills/NS_Death_Mercy.NS_Death_Mercy");
	constexpr const TCHAR* DeathWhirls = TEXT("/Game/Effects/Systems/Skills/NS_Death_Whirls.NS_Death_Whirls");
	constexpr const TCHAR* DeathCutUp = TEXT("/Game/Effects/Systems/Skills/NS_Death_Cut_Up.NS_Death_Cut_Up");
	constexpr const TCHAR* DeathScratch = TEXT("/Game/Effects/Systems/Skills/NS_Death_Scratch.NS_Death_Scratch");
	constexpr const TCHAR* DeathFollows = TEXT("/Game/Effects/Systems/Skills/NS_Death_Follows.NS_Death_Follows");

	// HOW LARGE EACH IS AT SCALE ONE, as `tools/generate_death_effects.py` builds it.
	constexpr float SwordCutCm = 220.0f;
	constexpr float BloodRunsCm = 400.0f;
	constexpr float MercyCm = 250.0f;

	// The game asks for none of these names of these skills: they are where this file keeps effects that it plays itself.
	constexpr EMoment CreepsUpTheBlade = EMoment::Fester;
	constexpr EMoment LineAcrossIt = EMoment::Fester;
	constexpr EMoment AtItsHeels = EMoment::Fester;

	/** Begins an effect of the skill's own on a body and turns it as asked, once: it goes along and turns with that from there.
	 *  AS LARGE AS THE ONE IT HANGS ON, who is therefore named as its user: a tall enemy's is not sized by the player. */
	TSharedRef<FLooks> BeginTurned(const FScene& Scene, EMoment Moment, USceneComponent& On, const FVector& At, const FQuat& Turned, bool bTurnsWithIt)
	{
		AActor* Holder = On.GetOwner() ? On.GetOwner() : const_cast<AActor*>(&Scene.User);
		const TSharedRef<FLooks> Begun = MakeShared<FLooks>(FCataclysmSkillVisuals::BeginLasting(
			Holder, Scene.SkillRow, Death, Moment, &On, NAME_None, On.GetComponentTransform().InverseTransformPosition(At)));
		for (const TWeakObjectPtr<UObject>& One : *Begun)
		{
			if (USceneComponent* Drawn = Cast<USceneComponent>(One.Get()))
			{
				Drawn->SetUsingAbsoluteRotation(!bTurnsWithIt);
				Drawn->SetWorldRotation(Turned);
			}
		}
		Scene.Shown.AtTheEnd([Begun] { FCataclysmSkillVisuals::EndLasting(*Begun); });
		return Begun;
	}

	/** A black cloth close round a body, which opens from under it. */
	void ClothOpens(const FScene& Scene, const FVector& At, const FVector& Toward, const AActor* Body, float Seconds)
	{
		FCataclysmDeathSignAsk Cloth;
		Cloth.Sign = ESign::Cloth;
		Cloth.bRises = true;
		Cloth.At = At;
		Cloth.Toward = Toward;
		Cloth.LengthCm = 130.0f;
		Cloth.SizeCm = static_cast<float>(HeightOf(Body));
		Cloth.Seconds = Seconds;
		ShowSign(Scene, Cloth);
	}

	// ---------------------------------------------------------------- Cold Blood

	/** What hangs on the blade of each user whose blood runs cold. */
	struct FHangs
	{
		TWeakObjectPtr<ACataclysmModelLook> Row;
		int32 More = 0;
		float NewestAt = -100.0f;
	};
	TMap<TWeakObjectPtr<const AActor>, FHangs>& Hanging()
	{
		static TMap<TWeakObjectPtr<const AActor>, FHangs> All;
		return All;
	}

	/** A third as long without Fervour, whole with all of it. */
	float LongPercentFor(const AActor& User)
	{
		constexpr float ShortestPercent = 35.0f;
		const UAbilitySystemComponent* Mine = UCataclysmTargeting::AbilitySystemOf(&User);
		const float Most = Mine ? Mine->GetNumericAttribute(UCataclysmClassResourceAttributeSet::GetMaxClassResourceAttribute()) : 0.0f;
		const float Now = Mine ? Mine->GetNumericAttribute(UCataclysmClassResourceAttributeSet::GetClassResourceAttribute()) : 0.0f;
		return Most > 0.0f ? FMath::Lerp(ShortestPercent, 100.0f, FMath::Clamp(Now / Most, 0.0f, 1.0f)) : ShortestPercent;
	}

	void HangThem(const AActor& User)
	{
		const FHangs* Its = Hanging().Find(&User);
		if (ACataclysmModelLook* Row = Its ? Its->Row.Get() : nullptr)
		{
			FCataclysmDeathBelow::HangIcicles(*Row, Its->More, Its->NewestAt, LongPercentFor(User));
		}
	}

	/** The blood creeps up the blade; behind it the icicles freeze, and they grow and shrink with the Fervour. */
	void BloodFreezesOnTheBlade(const FScene& Scene)
	{
		constexpr float AsksEverySeconds = 0.2f;
		const ACharacter* User = Cast<ACharacter>(&Scene.User);
		UStaticMeshComponent* Blade = Cast<UStaticMeshComponent>(Scene.Shown.On());
		if (!User || !Blade || !Blade->GetStaticMesh())
		{
			return;
		}
		const FTransform& In = Blade->GetComponentTransform();
		const FVector Whole = Blade->GetStaticMesh()->GetBoundingBox().GetCenter();
		const double Hand = Blade->GetRelativeTransform().InverseTransformPosition(FVector::ZeroVector).Z;
		const FVector Grip = In.TransformPosition(FVector(Whole.X, Whole.Y, Hand));
		const FVector Point = In.TransformPosition(FVector(Whole.X, Whole.Y, Hand + FCataclysmSkillBodies::StrikingEndCm(*Blade)));
		BeginTurned(Scene, CreepsUpTheBlade, *Blade, Grip, (Point - Grip).ToOrientationQuat(), /*bTurnsWithIt=*/true);

		ACataclysmModelLook* Row = FCataclysmDeathBelow::IciclesOn(*User, *Blade);
		if (!Row)
		{
			return;
		}
		Scene.Shown.Add(Row);
		Hanging().Add(&Scene.User, {Row});
		HangThem(Scene.User);
		Scene.Shown.Every(AsksEverySeconds, [Whose = TWeakObjectPtr<const AActor>(&Scene.User)](ACataclysmDeathShown&)
		{
			if (Whose.IsValid())
			{
				HangThem(*Whose);
			}
		});
		Scene.Shown.AtTheEnd([Whose = TWeakObjectPtr<const AActor>(&Scene.User), Mine = TWeakObjectPtr<ACataclysmModelLook>(Row)]
		{
			// NOT THE ONES OF A LATER USE.
			if (const FHangs* Its = Hanging().Find(Whose); Its && Its->Row == Mine)
			{
				Hanging().Remove(Whose);
			}
		});
	}

	/** Its enchantment: the dead enemy's blood has reached the blade, and one more freezes there. */
	void OneMoreIcicle(const FScene& Scene)
	{
		/** `NS_Death_Blood_Runs` arrives after so long. */
		constexpr float ArrivesSeconds = 0.5f;
		FHangs* Its = Hanging().Find(&Scene.User);
		if (Its && Its->Row.IsValid() && Its->More < FCataclysmDeathBelow::MostMoreIcicles)
		{
			++Its->More;
			Its->NewestAt = static_cast<float>(Scene.World.GetTimeSeconds()) + ArrivesSeconds;
			HangThem(Scene.User);
		}
	}

	// ---------------------------------------------------------------- Mercy Stroke

	/** The line lies on the enemy where the blade will fall, from its shoulder to its hip, until it falls. */
	void LineFromShoulderToHip(const FScene& Scene)
	{
		const ACharacter* Enemy = EnemyOf(Scene);
		USceneComponent* Root = Enemy ? Enemy->GetRootComponent() : nullptr;
		if (!Root)
		{
			return;
		}
		// ON THE SIDE FROM WHICH THE BLOW COMES, which is a minion's when one deals it.
		const FVector From = (Scene.Place.Toward - Scene.Place.At).GetSafeNormal2D();
		const FVector ToTheUser = (Scene.User.GetActorLocation() - Enemy->GetActorLocation()).GetSafeNormal2D(UE_SMALL_NUMBER, Enemy->GetActorForwardVector());
		const FVector Out = Scene.Place.Toward.Equals(Enemy->GetActorLocation(), 1.0) && !From.IsNearlyZero() ? -From : ToTheUser;
		const FVector Chest = Enemy->GetActorLocation() + FVector(0.0, 0.0, HeightOf(Enemy) * 0.16) + Out * (Enemy->GetSimpleCollisionRadius() * 0.9 + 6.0);
		BeginTurned(Scene, LineAcrossIt, *Root, Chest, Out.ToOrientationQuat(), /*bTurnsWithIt=*/false);
	}

	// ---------------------------------------------------------------- Danse Macabre

	USkeletalMesh* BareBones()
	{
		return FCataclysmReadyAssets::Get<USkeletalMesh>(FCataclysmDeathBones::Model);
	}

	/** A tall, bare skeleton whirls the user by the hand, from the first arrival to the end. */
	void SkeletonLeads(const FScene& Scene)
	{
		if (ACharacter* User = Cast<ACharacter>(const_cast<AActor*>(&Scene.User)))
		{
			FCataclysmDeathBones::Leads(*User, BareBones(), Scene.Shown);
		}
	}

	/** OUT OF A TRAP OR A GADGET it dances without the user: at each blow it stands behind the one that is struck, and cuts. */
	void SkeletonDancesAlone(const FScene& Scene)
	{
		constexpr double BetweenThemCm = 62.0;
		const ACharacter* User = Cast<ACharacter>(&Scene.User);
		const AActor* Struck = Scene.Place.Body;
		if (!Scene.Place.bFromADevice || !User || !Struck)
		{
			return;
		}
		const FVector Middle = Struck->GetActorLocation();
		FVector Feet = Middle - Struck->GetActorForwardVector().GetSafeNormal2D() * (Struck->GetSimpleCollisionRadius() + BetweenThemCm);
		ClothOpens(Scene, Feet, Middle, User, 0.7f);
		Feet.Z = Middle.Z - Struck->GetSimpleCollisionHalfHeight();
		// ONE WAY AND THEN THE OTHER, as the user does.
		static bool bFromTheLeft = false;
		bFromTheLeft = !bFromTheLeft;
		FCataclysmDeathBones::DancesAlone(*User, BareBones(), Feet, Middle, bFromTheLeft, Scene.Shown);
	}

	void ClothAtTheArrival(const FScene& Scene)
	{
		// A COPY'S CLOTH opens where the skeleton stands, and nobody arrives.
		if (Scene.Place.bFromADevice)
		{
			return;
		}
		ClothOpens(Scene, Scene.Place.At, Scene.Place.Toward, &Scene.User, 0.7f);
	}

	/** Its enchantment: the minion steps out of the cloth where it now stands. */
	void MinionOutOfTheCloth(const FScene& Scene)
	{
		// A TRAP THROWN AWAY FROM THE USER asks this moment too, for nobody.
		if (!Scene.Place.Body)
		{
			return;
		}
		ClothOpens(Scene, Scene.Place.Toward, Scene.Place.Toward + Scene.Place.Body->GetActorForwardVector(), Scene.Place.Body, 0.9f);
	}

	// ---------------------------------------------------------------- Pale Stride

	/** In mid-stride the user is bare bones, for as long as the stride is in the air. */
	void BaresTheBones(const FScene& Scene)
	{
		if (ACharacter* User = Cast<ACharacter>(const_cast<AActor*>(&Scene.User)))
		{
			FCataclysmDeathBones::InPlaceOf(*User, BareBones(), Scene.Shown);
		}
	}

	void RimeOfTheStride(const FScene& Scene)
	{
		/** THE ROW STATES 30 of a hundred. */
		constexpr float SlowedByPercent = 30.0f;
		if (ACharacter* Enemy = EnemyOf(Scene))
		{
			RimeWhileSlowed(Scene, *Enemy, SlowedByPercent);
		}
	}

	/** Ready again. FOR AS LONG AS THE STRIDE WOULD STILL WAIT without the kill, or until the next one. */
	void EdgeStaysPale(const FScene& Scene)
	{
		const ACharacter* User = Cast<ACharacter>(&Scene.User);
		if (User && !Scene.Place.bFromADevice && Scene.Place.Seconds > 0.0f)
		{
			FCataclysmDeathSigns::PaleEdge(*User, Scene.Place.Seconds);
		}
	}

	void EdgeIsUsed(const FScene& Scene)
	{
		const ACharacter* User = Cast<ACharacter>(&Scene.User);
		if (User && !Scene.Place.bFromADevice)
		{
			FCataclysmDeathSigns::EndPaleEdge(*User);
		}
	}

	/** Its enchantment: a cloth opens at both places, over the user where the enemy stood and over the enemy where the user stood. */
	void ClothsOverBoth(const FScene& Scene)
	{
		// AS ABOVE: nobody changed places when a trap was thrown.
		if (!Scene.Place.Body)
		{
			return;
		}
		ClothOpens(Scene, Scene.Place.At, Scene.Place.Toward, &Scene.User, 0.9f);
		ClothOpens(Scene, Scene.Place.Toward, Scene.Place.At, Scene.Place.Body, 0.9f);
	}

	// ---------------------------------------------------------------- Death Warrant

	/** At the heels of a body of `BodyCm`, and larger with a taller one, as the earth that crumbles into it is. */
	constexpr float GraveLongCm = 150.0f;
	constexpr float GraveWideCm = 46.0f;

	/** How much of the way to where it should be it goes in this time. THE SAME WAY IN THE SAME TIME, in however many steps. */
	double EasesBy(double Seconds, double HowFast)
	{
		return 1.0 - FMath::Exp(-Seconds * HowFast);
	}

	/** A narrow grave follows at the enemy's heels, and lies ready under it as it dies. IT LAGS AND NEVER JUMPS: its place and its way are eased. */
	void GraveAtItsHeels(const FScene& Scene)
	{
		constexpr float EachFrameSeconds = 1.0f / 60.0f;
		/** Its middle lies so far behind the enemy, which stands at its front edge. */
		constexpr double BehindCm = GraveLongCm * 0.5 + 6.0;
		constexpr double PlaceEases = 9.0;
		constexpr double TurnEases = 4.0;
		/** Slower than this it counts as standing. */
		constexpr double WalksCmPerSecond = 30.0;
		USceneComponent* On = Scene.Shown.On();
		const AActor* Holder = On ? On->GetOwner() : nullptr;
		if (!Holder)
		{
			return;
		}
		const float Began = static_cast<float>(Holder->GetActorRotation().Yaw);
		const float Larger = static_cast<float>(HeightOf(Holder)) / BodyCm;
		const auto Behind = [Larger](const FVector& Is, float Yaw) { return Is - FRotator(0.0f, Yaw, 0.0f).Vector() * BehindCm * Larger; };
		const FVector First = Behind(Holder->GetActorLocation(), Began);
		const TWeakObjectPtr<ACataclysmModelLook> Grave =
			FCataclysmDeathGraves::Earth(Scene.User, First, First + Holder->GetActorForwardVector(), GraveLongCm * Larger, GraveWideCm * Larger, /*bFrozen=*/false, 0.0f);
		const TSharedRef<FLooks> Crumbles = BeginTurned(Scene, AtItsHeels, *On, Holder->GetActorLocation(), FRotator(0.0f, Began, 0.0f).Quaternion(), /*bTurnsWithIt=*/false);
		Scene.Shown.Add(Grave.Get());
		Scene.Shown.Every(EachFrameSeconds, [Grave, Crumbles, Behind, Began, Lies = First, Yaw = Began, Was = Holder->GetActorLocation(),
												  LastRan = Scene.World.GetTimeSeconds()](ACataclysmDeathShown& Shown) mutable
		{
			const AActor* Its = Shown.On() ? Shown.On()->GetOwner() : nullptr;
			if (!Its)
			{
				return;
			}
			// BY THE WORLD'S CLOCK and not by the length of a frame: this may run once in several frames, or several times in one.
			const double Now = Its->GetWorld()->GetTimeSeconds();
			const double Passed = Now - LastRan;
			if (Passed <= 0.0)
			{
				return;
			}
			LastRan = Now;
			const FVector Is = Its->GetActorLocation();
			const FVector Went = Is - Was;
			Was = Is;
			// THE WAY IT GOES, and the last one while it stands.
			if (Went.Size2D() > WalksCmPerSecond * Passed)
			{
				const double Turns = FRotator::NormalizeAxis(Went.Rotation().Yaw - Yaw);
				Yaw = static_cast<float>(FRotator::NormalizeAxis(Yaw + Turns * EasesBy(Passed, TurnEases)));
			}
			Lies = FMath::Lerp(Lies, Behind(Is, Yaw), EasesBy(Passed, PlaceEases));
			if (Grave.IsValid())
			{
				Grave->MoveTo(Lies);
				Grave->SetActorRotation(FRotator(0.0f, Yaw - Began, 0.0f));
			}
			for (const TWeakObjectPtr<UObject>& One : *Crumbles)
			{
				if (USceneComponent* Drawn = Cast<USceneComponent>(One.Get()))
				{
					Drawn->SetWorldRotation(FRotator(0.0f, Yaw, 0.0f));
				}
			}
		});
		// AND IT DIES INTO IT: the narrow one shuts, a whole one is open where it falls.
		Scene.Shown.AtTheEnd([Its = TWeakObjectPtr<const AActor>(Holder), Whose = TWeakObjectPtr<const AActor>(&Scene.User)]
		{
			constexpr float LiesOpenSeconds = 2.6f;
			if (Its.IsValid() && Whose.IsValid() && UCataclysmSkillEffects::IsDead(Its.Get()))
			{
				const float High = static_cast<float>(HeightOf(Its.Get()));
				FCataclysmDeathGraves::Earth(*Whose, Its->GetActorLocation(), Its->GetActorLocation() + Its->GetActorForwardVector(), High * 1.25f, High * 0.62f, /*bFrozen=*/false,
											 LiesOpenSeconds);
			}
		});
	}

	/** The next one is followed: small graves run to it. */
	void GravesRunOn(const FScene& Scene)
	{
		constexpr float OverSeconds = 0.4f;
		Scene.Shown.Add(FCataclysmDeathBelow::GravesRun(Scene.User, Scene.Place.At, Scene.Place.Toward, OverSeconds));
	}

	constexpr FCataclysmSkillVisual Effects[] = {
		{TEXT("Death_Sword_Basic"), EMoment::Way, DeathSwordCut, ESize::Length, SwordCutCm, 4},
		{TEXT("Death_Sword_Basic"), EMoment::Hit, DeathNick, ESize::Body, BodyCm, StruckAtOnce},

		// Cold Blood.
		{TEXT("Death_Sword_Support"), CreepsUpTheBlade, DeathCreeps, ESize::Body, BodyCm, 3},
		{TEXT("Death_Sword_Support"), EMoment::Eaten, DeathBloodRuns, ESize::Length, BloodRunsCm, 6},

		// Mercy Stroke.
		{TEXT("Death_Sword_Heavy"), LineAcrossIt, DeathLine, ESize::Body, BodyCm, 3},
		{TEXT("Death_Sword_Heavy"), EMoment::Way, DeathMercy, ESize::Length, MercyCm, 3},
		{TEXT("Death_Sword_Heavy"), EMoment::Hit, DeathReaped, ESize::Body, BodyCm, StruckAtOnce},
		{TEXT("Death_Sword_Heavy"), BreathToTheUser, DeathBreath, ESize::Length, BreathCm, 3},

		// Danse Macabre.
		{TEXT("Death_Sword_Ultimate"), EMoment::Carried, DeathWhirls, ESize::Body, BodyCm, 2},
		{TEXT("Death_Sword_Ultimate"), EMoment::Way, DeathSwordCut, ESize::Body, BodyCm, 6},
		{TEXT("Death_Sword_Ultimate"), EMoment::Hit, DeathNick, ESize::Body, BodyCm, StruckAtOnce},
		{TEXT("Death_Sword_Ultimate"), BreathToTheUser, DeathBreath, ESize::Length, BreathCm, 6},

		// Pale Stride.
		{TEXT("Death_Sword_Movement"), EMoment::Arrive, DeathCutUp, ESize::Body, BodyCm, 3},
		{TEXT("Death_Sword_Movement"), EMoment::Hit, DeathNick, ESize::Body, BodyCm, StruckAtOnce},
		{TEXT("Death_Sword_Movement"), RimeCracksOff, DeathRimeOff, ESize::Body, BodyCm, StruckAtOnce},

		// Death Warrant.
		{TEXT("Death_Sword_Special"), EMoment::Cast, DeathScratch, ESize::Body, BodyCm, 3},
		{TEXT("Death_Sword_Special"), AtItsHeels, DeathFollows, ESize::Body, BodyCm, StruckAtOnce},
	};

	const FCataclysmDeathLook Signs[] = {
		{TEXT("Death_Sword_Support"), EMoment::Weapon, &BloodFreezesOnTheBlade, ESign::Icicles},
		{TEXT("Death_Sword_Support"), EMoment::Eaten, &OneMoreIcicle, ESign::Count, nullptr, nullptr, 0.5f},
		// THE SECONDS ARE A TRAP'S OR A GADGET'S, whose blow falls at once. The line of the user's own swing goes with its blow.
		{TEXT("Death_Sword_Heavy"), EMoment::Cast, &LineFromShoulderToHip, ESign::Count, nullptr, nullptr, 0.25f},
		{TEXT("Death_Sword_Heavy"), EMoment::Hit, &BreathOfTheKilled, ESign::Count, nullptr, nullptr, 0.5f},
		{TEXT("Death_Sword_Ultimate"), EMoment::Carried, &SkeletonLeads, ESign::Count, FCataclysmDeathBones::Model, FCataclysmDeathBones::LeadsClip},
		// AS LONG AS ITS CUT. The next blow is 0.33 seconds later.
		{TEXT("Death_Sword_Ultimate"), EMoment::Hit, &SkeletonDancesAlone, ESign::Cloth, FCataclysmDeathBones::Model, nullptr, FCataclysmDeathBones::EachCutSeconds},
		{TEXT("Death_Sword_Ultimate"), EMoment::Way, &ClothAtTheArrival, ESign::Cloth, nullptr, nullptr, 0.8f},
		{TEXT("Death_Sword_Ultimate"), EMoment::Hit, &BreathOfTheKilled, ESign::Count, nullptr, nullptr, 0.5f},
		{TEXT("Death_Sword_Ultimate"), EMoment::Step, &MinionOutOfTheCloth, ESign::Cloth, nullptr, nullptr, 1.0f},
		{TEXT("Death_Sword_Movement"), EMoment::Leave, &EdgeIsUsed, ESign::Count, nullptr, nullptr, 0.1f},
		{TEXT("Death_Sword_Movement"), EMoment::Carried, &BaresTheBones, ESign::Count, FCataclysmDeathBones::Model},
		{TEXT("Death_Sword_Movement"), EMoment::Hit, &RimeOfTheStride, ESign::Count, FCataclysmDeathSigns::BodyMaterial, nullptr, 0.5f},
		{TEXT("Death_Sword_Movement"), EMoment::Eaten, &EdgeStaysPale, ESign::Count, FCataclysmDeathSigns::EdgeMaterial, nullptr, 0.1f},
		{TEXT("Death_Sword_Movement"), EMoment::Step, &ClothsOverBoth, ESign::Cloth, nullptr, nullptr, 1.0f},
		{TEXT("Death_Sword_Special"), EMoment::Cursed, &GraveAtItsHeels, ESign::Earth},
		{TEXT("Death_Sword_Special"), EMoment::HandedOn, &GravesRunOn, ESign::Earth, nullptr, nullptr, 1.3f},
	};
}

TConstArrayView<FCataclysmSkillVisual> CataclysmDeathLookParts::SwordEffects()
{
	return CataclysmSkillVisualsDeathSwordFile::Effects;
}

TConstArrayView<FCataclysmDeathLook> CataclysmDeathLookParts::SwordSigns()
{
	return CataclysmSkillVisualsDeathSwordFile::Signs;
}
