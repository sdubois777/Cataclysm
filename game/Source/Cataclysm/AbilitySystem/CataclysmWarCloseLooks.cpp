// Copyright Stephen Dubois. All Rights Reserved.

#include "AbilitySystem/CataclysmWarCloseLooks.h"

#include "AbilitySystem/CataclysmModelLook.h"
#include "AbilitySystem/CataclysmWarSign.h"
#include "AbilitySystem/CataclysmWarWorn.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"

namespace CataclysmWarCloseLooksFile
{
	using EMoment = ECataclysmVisualMoment;
	using ESign = ECataclysmWarSign;
	using EPart = FCataclysmWarSigns::EPart;

	constexpr const TCHAR* Rage = TEXT("War_Axe_Support");
	constexpr const TCHAR* IronSkin = TEXT("War_Fist_Support");
	constexpr const TCHAR* Fury = TEXT("War_Fist_Ultimate");
	constexpr const TCHAR* Bolas = TEXT("War_Fist_Special");

	/** How long each still needs once it is told to go. ITS MATERIAL HOLDS THE SAME NUMBER (`CLOSING` in `tools/war_close_moves.py`; a test compares them). */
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

	constexpr FGear Strip{Rage, EMoment::While, MODEL_OF("ArmStrip"), LOOK_OF("Strip"), 0.7f};
	constexpr FGear Bands{IronSkin, EMoment::While, MODEL_OF("IronBands"), LOOK_OF("Bands"), 1.4f};
	constexpr FGear ChainChest{Fury, EMoment::While, MODEL_OF("ChainChest"), LOOK_OF("Chain"), 1.5f};
	constexpr FGear ChainArm{Fury, EMoment::While, MODEL_OF("ChainArm"), LOOK_OF("Chain"), 1.5f};
	constexpr FGear LooseChain{Fury, EMoment::While, MODEL_OF("LooseChain"), LOOK_OF("Loose"), 0.7f};
	constexpr FGear BolasFly{Bolas, EMoment::Flight, MODEL_OF("BolasFly"), LOOK_OF("BolasFly"), 0.3f};
	constexpr FGear BolasWound{Bolas, EMoment::Pinned, MODEL_OF("BolasWound"), LOOK_OF("BolasWound"), 1.0f};

#undef MODEL_OF
#undef LOOK_OF

	constexpr const FGear* Gear[] = {&Strip, &Bands, &ChainChest, &ChainArm, &LooseChain, &BolasFly, &BolasWound};

	struct FSignRow
	{
		const TCHAR* SkillRow;
		EMoment Moment;
		ESign Sign;
		int32 Steps;
	};

	constexpr FSignRow Signs[] = {
		{TEXT("War_Axe_Heavy"), EMoment::Wound, ESign::OnePlate, 1},
		{TEXT("War_Axe_Heavy"), EMoment::Wound, ESign::OpenCut, 1},
		// LONG AND DEEP, for as strong a bleed as this one's.
		{TEXT("War_Axe_Ultimate"), EMoment::Wound, ESign::OpenCut, 3},
		{TEXT("War_Axe_Movement"), EMoment::Wound, ESign::OpenCut, 1},
		{TEXT("War_Axe_Special"), EMoment::Wound, ESign::OpenCut, 1},
		{TEXT("War_Fist_Ultimate"), EMoment::Wound, ESign::OpenCut, 1},
		{TEXT("War_Fist_Special"), EMoment::Wound, ESign::OpenCut, 1},
	};

	constexpr float CalmWind = 0.35f;
	constexpr float WildWind = 1.0f;
	constexpr float BolasTurnsASecond = 3.5f;
	/** From how far away the balls run in round two legs, and from how high one drops. */
	constexpr float BallsComeFromCm = 70.0f;
	constexpr float BallDropsFromCm = 260.0f;

	/** What a `Begin` has shown, by the actor its caller holds. */
	struct FShown
	{
		TWeakObjectPtr<const AActor> On;
		FName SkillRow;
		EMoment Moment = EMoment::While;
		bool bStruck = false;
		uint64 EndedInFrame = 0;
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
		return Files;
	}

	void Play(const AActor&, FName, EMoment, FName, const FCataclysmVisualPlace&)
	{
	}

	/** The three numbers of shape mean for each what `tools/war_close_moves.py` says above its words. */
	struct FShape
	{
		float First = 0.0f;
		float Second = 0.0f;
		float Third = 0.0f;
		float LateSeconds = 0.0f;
		/** Nought until it is told to go. */
		float Seconds = 0.0f;
	};

	void Show(const FGear& Row, const AActor& User, const FTransform& Stands, const FCataclysmModelHold& On, const FShape& Shape, FShown& Its,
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
		FCataclysmModelHold Holds = On;
		Holds.ClosingSeconds = Row.ClosingSeconds;
		if (ACataclysmModelLook* const Look = ACataclysmModelLook::Show(User, MakeArrayView(&Piece, 1), Holds))
		{
			Its.Looks.Add(Look);
		}
	}

	/** Worn on a part of a body: it falls and lies where it fell. How high it is over the floor is every such model's second number. */
	void Wear(const FGear& Row, const AActor& User, const AActor& Body, EPart Part, FShape Shape, FShown& Its)
	{
		const FCataclysmWarSigns::FPlace Place = FCataclysmWarSigns::PlaceOf(Body, Part);
		FCataclysmModelHold Holds;
		Holds.On = Place.On;
		Holds.Bone = Place.Bone;
		Holds.bStaysWhereItEnds = true;
		Shape.Second = Place.HighCm;
		Show(Row, User, Place.Stands, Holds, Shape, Its);
	}

	/** BEGUN AGAIN BY THE SAME SKILL, whose caller has just ended the one before in this same frame: that goes unseen, and does not fall beside the new
	 *  one. Answers whether there was one. */
	bool TakesThePlaceOfTheOneBefore(const AActor& Body, FName SkillRow, EMoment Moment)
	{
		bool bWas = false;
		for (auto It = AllShown().CreateIterator(); It; ++It)
		{
			const FShown& Before = It.Value();
			if (!It.Key().IsValid())
			{
				It.RemoveCurrent();
				continue;
			}
			if (Before.On == &Body && Before.SkillRow == SkillRow && Before.Moment == Moment && Before.EndedInFrame == GFrameCounter)
			{
				for (const TWeakObjectPtr<ACataclysmModelLook>& One : Before.Looks)
				{
					if (One.IsValid())
					{
						One->Destroy();
					}
				}
				bWas = true;
				It.RemoveCurrent();
			}
		}
		return bWas;
	}

	AActor* Begin(const AActor& User, FName SkillRow, EMoment Moment, FName, const FCataclysmVisualPlace& Place, USceneComponent* On)
	{
		if (!On || !On->GetOwner())
		{
			return nullptr;
		}
		AActor& Body = *On->GetOwner();
		FShown Its;
		Its.On = &Body;
		Its.SkillRow = SkillRow;
		Its.Moment = Moment;
		const bool bAnew = TakesThePlaceOfTheOneBefore(Body, SkillRow, Moment);
		for (const FSignRow& Row : Signs)
		{
			if (Row.Moment != Moment || SkillRow != FName(Row.SkillRow))
			{
				continue;
			}
			FCataclysmWarSignAsk Ask;
			Ask.Sign = Row.Sign;
			Ask.Steps = Row.Steps;
			if (!Place.Toward.Equals(Place.At))
			{
				Ask.From = Body.GetActorLocation() + (Place.Toward - Place.At).GetSafeNormal() * 300.0;
			}
			// EVERY SIGN OF THESE TWO WEAPONS FOLLOWS THE ENEMY'S STATE, which keeps it and ends it.
			FCataclysmWarWorn::PutOn(Body, Ask, Place.LaidSeconds);
		}
		if (Moment == EMoment::While && SkillRow == FName(Rage))
		{
			// A KILL SHOWS IT ANEW: it jerks tight again, for the whole time again.
			Wear(Strip, User, Body, EPart::RightForearm, {Place.Seconds, 0.0f, CalmWind}, Its);
		}
		else if (Moment == EMoment::While && SkillRow == FName(IronSkin))
		{
			// STRUCK, THEY ARE THERE ALREADY AND RING; else they clap shut one after another.
			Its.bStruck = bAnew;
			Wear(Bands, User, Body, EPart::Chest, {bAnew ? 1.0f : 0.0f}, Its);
		}
		else if (Moment == EMoment::While && SkillRow == FName(Fury))
		{
			const float Bursts = FCataclysmWarCloseLooks::ChainBurstsIn(Body);
			FShape Whole;
			Whole.Seconds = Bursts + ChainChest.ClosingSeconds;
			FShape Loose;
			Loose.Third = WildWind;
			Loose.LateSeconds = Bursts;
			// THE LOOSE ENDS FIRST, because they last: what the caller holds must be there until it ends it.
			for (const EPart Arm : {EPart::RightForearm, EPart::LeftForearm})
			{
				Wear(LooseChain, User, Body, Arm, Loose, Its);
			}
			Wear(ChainChest, User, Body, EPart::Chest, Whole, Its);
			for (const EPart Arm : {EPart::RightForearm, EPart::LeftForearm})
			{
				Wear(ChainArm, User, Body, Arm, Whole, Its);
			}
		}
		else if (Moment == EMoment::Flight && SkillRow == FName(Bolas))
		{
			FCataclysmModelHold Holds;
			Holds.On = On;
			Show(BolasFly, User, FTransform(FRotator::ZeroRotator, Place.At), Holds, {BolasTurnsASecond}, Its);
			if (!Its.Looks.IsEmpty())
			{
				// IN PLACE OF WHATEVER ELSE the shot is drawn as.
				for (UStaticMeshComponent* const Usual : TInlineComponentArray<UStaticMeshComponent*>(&Body))
				{
					if (Usual != On)
					{
						Usual->SetVisibility(false);
					}
				}
			}
		}
		else if (Moment == EMoment::Pinned && SkillRow == FName(Bolas))
		{
			const FCataclysmWarSigns::FPlace Feet = FCataclysmWarSigns::PlaceOf(Body, EPart::Feet);
			FCataclysmModelHold Holds;
			Holds.On = Feet.On;
			Holds.Bone = Feet.Bone;
			Holds.bStaysWhereItEnds = true;
			const int32 Balls = FCataclysmWarCloseLooks::BallsFor(Place.Strength);
			const bool bFromAbove = Balls < FCataclysmWarCloseLooks::AllBalls;
			Show(BolasWound, User, Feet.Stands, Holds,
				 {static_cast<float>(Balls), bFromAbove ? 0.0f : BallsComeFromCm, bFromAbove ? BallDropsFromCm : 0.0f}, Its, 0.0f);
		}
		if (Its.Looks.IsEmpty())
		{
			return nullptr;
		}
		AActor* const First = Its.Looks[0].Get();
		AllShown().Add(First, MoveTemp(Its));
		return First;
	}

	bool End(AActor& Shown)
	{
		FShown* const Its = AllShown().Find(&Shown);
		if (!Its)
		{
			return false;
		}
		Its->EndedInFrame = GFrameCounter;
		for (const TWeakObjectPtr<ACataclysmModelLook>& One : Its->Looks)
		{
			// NOT ONE THAT FALLS ALREADY: a chain that has burst goes on lying.
			if (One.IsValid() && !One->IsEnding())
			{
				One->Close();
			}
		}
		return true;
	}
}

const FCataclysmOtherLook& FCataclysmWarCloseLooks::Look()
{
	using namespace CataclysmWarCloseLooksFile;
	static constexpr FCataclysmOtherLook Its{&Has, &FilesOf, &Play, &Begin, &End};
	return Its;
}

float FCataclysmWarCloseLooks::ChainBurstsIn(const AActor& User)
{
	// ASKED OF THE CLIP THAT HAS JUST BEGUN, which runs faster for one that attacks faster. Without one, as it was made.
	const ACharacter* const Body = Cast<ACharacter>(&User);
	const UAnimInstance* const Plays = Body && Body->GetMesh() ? Body->GetMesh()->GetAnimInstance() : nullptr;
	const FAnimMontageInstance* const Now = Plays ? Plays->GetActiveMontageInstance() : nullptr;
	const float Rate = Now && Now->Montage ? Now->GetPlayRate() * Now->Montage->RateScale : 1.0f;
	return ChainBurstsAtSeconds / FMath::Clamp(Rate, 0.5f, 4.0f);
}

int32 FCataclysmWarCloseLooks::BallsFor(float Strength)
{
	return FMath::Clamp(FMath::RoundToInt32(Strength * AllBalls), 1, AllBalls);
}

bool FCataclysmWarCloseLooks::BandsWereStruck(const AActor& User)
{
	for (const auto& Each : CataclysmWarCloseLooksFile::AllShown())
	{
		if (Each.Key.IsValid() && Each.Value.On == &User && Each.Value.bStruck && Each.Value.EndedInFrame == 0)
		{
			return true;
		}
	}
	return false;
}
