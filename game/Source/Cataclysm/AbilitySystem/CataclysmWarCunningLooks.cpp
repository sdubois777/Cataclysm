// Copyright Stephen Dubois. All Rights Reserved.

#include "AbilitySystem/CataclysmWarCunningLooks.h"

#include "AbilitySystem/CataclysmMinionBodies.h"
#include "AbilitySystem/CataclysmMinionBodyComponent.h"
#include "AbilitySystem/CataclysmModelLook.h"
#include "AbilitySystem/CataclysmWarPaint.h"
#include "AbilitySystem/CataclysmWarSign.h"
#include "AbilitySystem/CataclysmWarWorn.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"

namespace CataclysmWarCunningLooksFile
{
	using EMoment = ECataclysmVisualMoment;
	using ESign = ECataclysmWarSign;
	using EPart = FCataclysmWarSigns::EPart;

	constexpr const TCHAR* SmokeBomb = TEXT("War_Dagger_Support");
	constexpr const TCHAR* Entangle = TEXT("War_Whip_Support");
	constexpr const TCHAR* Whirlwind = TEXT("War_Whip_Ultimate");
	constexpr const TCHAR* WhipSwing = TEXT("War_Whip_Movement");

	/** How long each still needs once it is told to go. ITS MATERIAL HOLDS THE SAME NUMBER (`CLOSING` in `tools/war_cunning_moves.py`; a test compares them). */
	struct FGear
	{
		const TCHAR* SkillRow;
		EMoment Moment;
		const TCHAR* Model;
		const TCHAR* Material;
		float ClosingSeconds;
	};

#define MODEL_OF(Name) TEXT("/Game/Effects/Meshes/SM_War_" Name ".SM_War_" Name)
#define LOOK_OF(Name) TEXT("/Game/Effects/Materials/M_War_" Name ".M_War_" Name)

	constexpr FGear Pot{SmokeBomb, EMoment::LeftBehind, MODEL_OF("ClayPot"), LOOK_OF("Pot"), 0.05f};
	constexpr FGear Smoke{SmokeBomb, EMoment::LeftBehind, MODEL_OF("LyingSmoke"), LOOK_OF("Smoke"), 0.6f};
	constexpr FGear WoundLash{Entangle, EMoment::Cursed, MODEL_OF("WoundLash"), LOOK_OF("LashWound"), 0.9f};
	constexpr FGear Blades{Whirlwind, EMoment::While, MODEL_OF("BladedLash"), LOOK_OF("LashBlades"), 0.35f};
	constexpr FGear HookOnLash{WhipSwing, EMoment::Swung, MODEL_OF("Hook"), LOOK_OF("LashHook"), 0.2f};

#undef MODEL_OF
#undef LOOK_OF

	constexpr const FGear* Gear[] = {&Pot, &Smoke, &WoundLash, &Blades, &HookOnLash};

	struct FSignRow
	{
		const TCHAR* SkillRow;
		EMoment Moment;
		ESign Sign;
		int32 Steps;
		/** For a sign that is no state of the enemy's and is over by itself. */
		float Seconds = 0.0f;
	};

	constexpr FSignRow Signs[] = {
		// ANKLE HIGH IN THE SMOKE, up to the hips under the lash: the deeper the slow, the higher the earth.
		{TEXT("War_Dagger_Support"), EMoment::Cursed, ESign::Earth, 2},
		{TEXT("War_Whip_Support"), EMoment::Cursed, ESign::Earth, 3},
		{TEXT("War_Dagger_Heavy"), EMoment::Wound, ESign::OpenCut, 3},
		{TEXT("War_Dagger_Ultimate"), EMoment::Wound, ESign::OpenCut, 1},
		{TEXT("War_Dagger_Movement"), EMoment::Wound, ESign::OpenCut, 1},
		{TEXT("War_Dagger_Special"), EMoment::Wound, ESign::OpenCut, 2},
		{TEXT("War_Whip_Heavy"), EMoment::Wound, ESign::OpenCut, 3},
		{TEXT("War_Whip_Heavy"), EMoment::Wound, ESign::LeatherEnds, 1, 2.0f},
		{TEXT("War_Whip_Ultimate"), EMoment::Wound, ESign::OpenCut, 1},
		{TEXT("War_Whip_Ultimate"), EMoment::Wound, ESign::Earth, 2},
		{TEXT("War_Whip_Special"), EMoment::Wound, ESign::OpenCut, 1},
		{TEXT("War_Whip_Special"), EMoment::Pinned, ESign::Spike, 1},
	};

	/** Entangle's stripe where the caller does not say how long the curse is. `game/Data/WeaponSkills.csv`, `EffectDuration`. */
	constexpr float StripeSeconds = 5.0f;
	/** Its lash cuts in deeper with every second, as the damage it does comes. */
	constexpr float TighterEverySeconds = 1.0f;
	constexpr float CalmWind = 0.35f;
	/** From the elbow to the middle of a closed hand. */
	constexpr float HandAlongTheArmCm = 27.0f;
	constexpr float StormReachesCm = 700.0f;
	constexpr float TurnSeconds = 0.5f;
	/** As high as the top of the rammed handle (`whip_post` in `tools/models/war_machines_more.py`). */
	constexpr float PostHighCm = 58.0f;

	/** What a `Begin` has shown, by the actor its caller holds. */
	struct FShown
	{
		TWeakObjectPtr<const AActor> User;
		FName SkillRow;
		FVector At = FVector::ZeroVector;
		float RadiusCm = 0.0f;
		/** The smoke's pot breaks then: before that there is nothing to tear. */
		double OutAt = 0.0;
		double TornAt = -1.0;
		TArray<TWeakObjectPtr<ACataclysmModelLook>> Looks;
	};

	TMap<TWeakObjectPtr<AActor>, FShown>& AllShown()
	{
		static TMap<TWeakObjectPtr<AActor>, FShown> Now;
		return Now;
	}

	bool Has(FName SkillRow, TOptional<EMoment> Moment)
	{
		const auto Is = [&](const auto& Row) { return SkillRow == FName(Row.SkillRow) && (!Moment || *Moment == Row.Moment); };
		for (const FGear* const Row : Gear)
		{
			if (Is(*Row))
			{
				return true;
			}
		}
		for (const FSignRow& Row : Signs)
		{
			if (Is(Row))
			{
				return true;
			}
		}
		return false;
	}

	TArray<FString> FilesOf(FName SkillRow)
	{
		TArray<ESign> Its;
		for (const FSignRow& Row : Signs)
		{
			if (SkillRow == FName(Row.SkillRow))
			{
				Its.AddUnique(Row.Sign);
			}
		}
		TArray<FString> Files = FCataclysmWarSigns::FilesOf(Its);
		for (const FGear* const Row : Gear)
		{
			if (SkillRow == FName(Row->SkillRow))
			{
				Files.AddUnique(Row->Model);
				Files.AddUnique(Row->Material);
			}
		}
		if (SkillRow == FName(Entangle))
		{
			Files.AddUnique(FCataclysmWarPaint::StripeFile());
		}
		if (const FCataclysmMinionBody* const Post = SkillRow == FName(Whirlwind)
				? FCataclysmMinionBodies::Find(SkillRow, FCataclysmMinionBodies::WhipPost, NAME_None) : nullptr)
		{
			for (const FString& File : FCataclysmMinionBodies::FilesOf(*Post))
			{
				Files.AddUnique(File);
			}
		}
		return Files;
	}

	/** The three numbers of shape mean for each what `tools/war_cunning_moves.py` says above its words. */
	struct FShape
	{
		float First = 0.0f;
		float Second = 0.0f;
		float Third = 0.0f;
		float LateSeconds = 0.0f;
		/** Nought until it is told to go. */
		float Seconds = 0.0f;
		TOptional<float> Own;
	};

	ACataclysmModelLook* Show(const FGear& Row, const AActor& User, const FTransform& Stands, const FCataclysmModelHold& On, const FShape& Shape,
							  TOptional<float> OverTheFloorCm = {})
	{
		FCataclysmModelPiece Piece;
		Piece.Model = Row.Model;
		Piece.Material = Row.Material;
		Piece.Stands = Stands;
		Piece.OverTheFloorCm = OverTheFloorCm;
		Piece.LengthCm = Shape.First;
		Piece.SizeCm = Shape.Second;
		Piece.Bend = Shape.Third;
		Piece.LateSeconds = Shape.LateSeconds;
		Piece.Seconds = Shape.Seconds;
		Piece.Own = Shape.Own;
		FCataclysmModelHold Holds = On;
		Holds.ClosingSeconds = Row.ClosingSeconds;
		return ACataclysmModelLook::Show(User, MakeArrayView(&Piece, 1), Holds);
	}

	/** A HOLE'S WAY AS THE CLOUD'S WORDS ARE TOLD IT: a share of a whole turn from 0 to 1. Without one, less than nought. */
	constexpr float NoHole = -1.0f;

	ACataclysmModelLook* ShowTheSmoke(const AActor& User, const FVector& At, float RadiusCm, float LateSeconds, const FVector2D& Hole, float HolesWay)
	{
		FShape Shape;
		Shape.First = RadiusCm;
		Shape.Second = static_cast<float>(Hole.X);
		Shape.Third = static_cast<float>(Hole.Y);
		Shape.LateSeconds = LateSeconds;
		Shape.Own = HolesWay;
		return Show(Smoke, User, FTransform(At), {}, Shape, 0.0f);
	}

	/** WHAT ENDS BY ITSELF: the hook, which lets go as the boots land. */
	void Play(const AActor& User, FName SkillRow, EMoment Moment, FName, const FCataclysmVisualPlace& Place)
	{
		if (Moment != EMoment::Swung || SkillRow != FName(WhipSwing))
		{
			return;
		}
		// ITS ZERO IS THE HOOK'S POINT and +x leads back to where the user set off. The way bows to the user's side, which is seen from the hook the other way.
		const FVector Back = (Place.At - Place.Toward).GetSafeNormal2D();
		if (Back.IsNearlyZero() || Place.Seconds <= 0.0f)
		{
			return;
		}
		FShape Shape;
		Shape.First = static_cast<float>(FVector::Dist2D(Place.At, Place.Toward));
		Shape.Second = Place.bFromTheLeft ? Place.RadiusCm : -Place.RadiusCm;
		Shape.Third = Place.Seconds;
		Shape.Seconds = Place.Seconds + HookOnLash.ClosingSeconds;
		Show(HookOnLash, User, FTransform(Back.Rotation(), Place.Toward), {}, Shape);
	}

	void PutSignsOn(const AActor& User, AActor& Body, FName SkillRow, EMoment Moment, const FCataclysmVisualPlace& Place, FShown& Its)
	{
		for (const FSignRow& Row : Signs)
		{
			if (Row.Moment != Moment || SkillRow != FName(Row.SkillRow))
			{
				continue;
			}
			FCataclysmWarSignAsk Ask;
			Ask.Sign = Row.Sign;
			Ask.Steps = Row.Steps;
			Ask.Seconds = Row.Seconds;
			if (!Place.Toward.Equals(Place.At))
			{
				Ask.From = Body.GetActorLocation() + (Place.Toward - Place.At).GetSafeNormal() * 300.0;
			}
			if (FCataclysmWarWorn::Follows(Row.Sign))
			{
				FCataclysmWarWorn::PutOn(Body, Ask, Place.LaidSeconds);
				continue;
			}
			for (ACataclysmModelLook* const Look : FCataclysmWarSigns::Show(User, Body, Ask))
			{
				Its.Looks.Add(Look);
			}
		}
	}

	AActor* Begin(const AActor& User, FName SkillRow, EMoment Moment, FName, const FCataclysmVisualPlace& Place, USceneComponent* On)
	{
		AActor* const Body = On ? On->GetOwner() : nullptr;
		FShown Its;
		Its.User = &User;
		Its.SkillRow = SkillRow;
		Its.At = Place.At;
		Its.RadiusCm = Place.RadiusCm;
		if (Body)
		{
			PutSignsOn(User, *Body, SkillRow, Moment, Place, Its);
		}
		if (Moment == EMoment::LeftBehind && SkillRow == FName(SmokeBomb))
		{
			// THE POT IS IN THE HAND UNTIL IT BREAKS, and the smoke rolls out then. `Seconds` says when; nought for a cloud that comes from no hand.
			Its.OutAt = (User.GetWorld() ? User.GetWorld()->GetTimeSeconds() : 0.0) + Place.Seconds;
			Its.Looks.Add(ShowTheSmoke(User, Place.At, Place.RadiusCm, Place.Seconds, FVector2D::ZeroVector, NoHole));
			if (Place.Seconds > 0.0f)
			{
				const FCataclysmWarSigns::FPlace Arm = FCataclysmWarSigns::PlaceOf(User, EPart::LeftForearm);
				FCataclysmModelHold Holds;
				Holds.On = Arm.On;
				Holds.Bone = Arm.Bone;
				FShape Held;
				Held.First = HandAlongTheArmCm;
				Held.Seconds = Place.Seconds + Pot.ClosingSeconds;
				Its.Looks.Add(Show(Pot, User, Arm.Stands, Holds, Held));
			}
		}
		else if (Moment == EMoment::Cursed && SkillRow == FName(Entangle) && Body)
		{
			const FCataclysmWarSigns::FPlace Feet = FCataclysmWarSigns::PlaceOf(*Body, EPart::Feet);
			FCataclysmModelHold Holds;
			Holds.On = Feet.On;
			Holds.Bone = Feet.Bone;
			Holds.bStaysWhereItEnds = true;
			Its.Looks.Add(Show(WoundLash, User, Feet.Stands, Holds, {TighterEverySeconds, 0.0f, CalmWind}, 0.0f));
			FCataclysmWarPaint::Stripe(*Body, Place.LaidSeconds > 0.0f ? Place.LaidSeconds : StripeSeconds);
		}
		else if (Moment == EMoment::While && SkillRow == FName(Whirlwind))
		{
			// AT WHICH PART OF A TURN IT BEGINS: as `Toward` lies, or as the user faces. It turns from the right over the front to the left, which is less and less.
			const FVector Way = Place.Toward - Place.At;
			const double Yaw = Way.IsNearlyZero(1.0) ? User.GetActorRotation().Yaw : Way.Rotation().Yaw;
			FShape Shape;
			Shape.First = Place.Seconds > 0.0f ? Place.Seconds : TurnSeconds;
			Shape.Second = Place.RadiusCm > 0.0f ? Place.RadiusCm : StormReachesCm;
			Shape.Third = static_cast<float>(FMath::Frac(-Yaw / 360.0));
			FCataclysmModelHold Holds;
			Holds.On = On;
			Holds.bKeepsItsDirection = true;
			ACataclysmModelLook* const Lash = Show(Blades, User, FTransform(Place.At), Holds, Shape, On ? TOptional<float>() : TOptional<float>(PostHighCm));
			Its.Looks.Add(Lash);
			if (Lash && !On && !Place.bFromADevice && !Place.bFromACopy)
			{
				// LEFT STANDING, it turns round its own handle, which goes when the lash does.
				UCataclysmMinionBodyComponent::GiveTo(*Lash, SkillRow, FCataclysmMinionBodies::WhipPost, Lash->GetActorLocation() - FVector(0.0, 0.0, PostHighCm),
													  static_cast<float>(Yaw), /*InsteadOf=*/nullptr);
			}
		}
		Its.Looks.RemoveAll([](const TWeakObjectPtr<ACataclysmModelLook>& One) { return !One.IsValid(); });
		if (Its.Looks.IsEmpty())
		{
			return nullptr;
		}
		for (auto It = AllShown().CreateIterator(); It; ++It)
		{
			if (!It.Key().IsValid())
			{
				It.RemoveCurrent();
			}
		}
		AActor* const First = Its.Looks[0].Get();
		AllShown().Add(First, MoveTemp(Its));
		return First;
	}

	bool End(AActor& Shown)
	{
		FShown Its;
		if (!AllShown().RemoveAndCopyValue(&Shown, Its))
		{
			return false;
		}
		for (const TWeakObjectPtr<ACataclysmModelLook>& One : Its.Looks)
		{
			if (One.IsValid() && !One->IsEnding())
			{
				One->Close();
			}
		}
		return true;
	}
}

const FCataclysmOtherLook& FCataclysmWarCunningLooks::Look()
{
	using namespace CataclysmWarCunningLooksFile;
	static constexpr FCataclysmOtherLook Its{&Has, &FilesOf, &Play, &Begin, &End};
	return Its;
}

float FCataclysmWarCunningLooks::PotBreaksIn(const AActor& User)
{
	// ASKED OF THE CLIP THAT HAS JUST BEGUN, which runs faster for one that attacks faster. Without one, as it was made.
	const ACharacter* const Body = Cast<ACharacter>(&User);
	const UAnimInstance* const Plays = Body && Body->GetMesh() ? Body->GetMesh()->GetAnimInstance() : nullptr;
	const FAnimMontageInstance* const Now = Plays ? Plays->GetActiveMontageInstance() : nullptr;
	const float Rate = Now && Now->Montage ? Now->GetPlayRate() * Now->Montage->RateScale : 1.0f;
	return PotBreaksAtSeconds / FMath::Clamp(Rate, 0.5f, 4.0f);
}

bool FCataclysmWarCunningLooks::TearTheSmoke(const AActor& User, const AActor& Attacker)
{
	using namespace CataclysmWarCunningLooksFile;
	const UWorld* const World = User.GetWorld();
	const FVector Stands = User.GetActorLocation();
	const FVector Way = (Attacker.GetActorLocation() - Stands).GetSafeNormal2D();
	if (!World || Way.IsNearlyZero())
	{
		return false;
	}
	const double Now = World->GetTimeSeconds();
	bool bTorn = false;
	for (auto& Each : AllShown())
	{
		FShown& Its = Each.Value;
		ACataclysmModelLook* const Whole = Cast<ACataclysmModelLook>(Each.Key.Get());
		if (!Whole || Whole->IsEnding() || Its.User != &User || Its.SkillRow != FName(SmokeBomb) || FVector::Dist2D(Its.At, Stands) > Its.RadiusCm
			|| Now < Its.OutAt || (Its.TornAt >= 0.0 && Now - Its.TornAt < HoleEverySeconds))
		{
			continue;
		}
		const FVector2D Hole(Stands.X - Its.At.X, Stands.Y - Its.At.Y);
		ACataclysmModelLook* const Torn =
			ShowTheSmoke(User, Its.At, Its.RadiusCm, /*LateSeconds=*/0.0f, Hole, static_cast<float>(FMath::Frac(Way.Rotation().Yaw / 360.0)));
		if (!Torn)
		{
			continue;
		}
		// THE TORN ONE IN PLACE OF THE WHOLE ONE, whom the caller holds and which therefore stays, unseen. One torn before goes.
		Whole->SetActorHiddenInGame(true);
		for (int32 Index = Its.Looks.Num() - 1; Index > 0; --Index)
		{
			if (Its.Looks[Index].IsValid())
			{
				Its.Looks[Index]->Destroy();
			}
			Its.Looks.RemoveAt(Index);
		}
		Its.Looks.Add(Torn);
		Its.TornAt = Now;
		bTorn = true;
	}
	return bTorn;
}
