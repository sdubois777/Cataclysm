// Copyright Stephen Dubois. All Rights Reserved.

#include "AbilitySystem/CataclysmWarHeavyLooks.h"

#include "AbilitySystem/CataclysmEffectPlacement.h"
#include "AbilitySystem/CataclysmGroundLook.h"
#include "AbilitySystem/CataclysmModelLook.h"
#include "AbilitySystem/CataclysmSkillBodies.h"
#include "AbilitySystem/CataclysmWarSign.h"
#include "AbilitySystem/CataclysmWarWorn.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"

namespace CataclysmWarHeavyLooksFile
{
	using EMoment = ECataclysmVisualMoment;
	using ESign = ECataclysmWarSign;
	using EBreaks = FCataclysmWarHeavyLooks::EBreaks;

	struct FBreaksRow
	{
		const TCHAR* SkillRow;
		EMoment Moment;
		EBreaks Breaks;
		/** Whose ground is laid, where that is another skill's of this weapon. */
		const TCHAR* GroundOf = nullptr;
	};

	constexpr const TCHAR* Earthquake = TEXT("War_Warhammer_Heavy");
	constexpr const TCHAR* Worldbreaker = TEXT("War_Warhammer_Ultimate");
	constexpr const TCHAR* Frenzy = TEXT("War_Greataxe_Support");

	constexpr FBreaksRow Breaks[] = {
		{Earthquake, EMoment::Way, EBreaks::Wave},
		{Worldbreaker, EMoment::Arrive, EBreaks::Wave},
		{TEXT("War_Warhammer_Special"), EMoment::Readies, EBreaks::PriedOut},
		{TEXT("War_Warhammer_Special"), EMoment::Arrive, EBreaks::Pieces},
		{TEXT("War_Warhammer_Special"), EMoment::LeftBehind, EBreaks::Heap},
		{TEXT("War_Warhammer_Movement"), EMoment::Arrive, EBreaks::Ruts},
		{TEXT("War_Warhammer_Movement"), EMoment::Ploughed, EBreaks::Trench},
		// THE CROWDED SLABS OF EARTHQUAKE'S MIDDLE.
		{TEXT("War_Warhammer_Movement"), EMoment::LeftBehind, EBreaks::Slabs, Earthquake},
	};

	struct FSignRow
	{
		const TCHAR* SkillRow;
		EMoment Moment;
		ESign Sign;
		/** How strong, and how a cut runs. HOW MANY PLATES hang, the enemy's state says (`FCataclysmWarWorn::PlatesSaid`). */
		int32 Steps;
	};

	constexpr FSignRow Signs[] = {
		{TEXT("War_Warhammer_Heavy"), EMoment::Wound, ESign::Plates, 1},
		{TEXT("War_Warhammer_Special"), EMoment::Wound, ESign::Plates, 1},
		// IT TAKES ALL THE ARMOR: whatever plates hang drop off.
		{TEXT("War_Warhammer_Ultimate"), EMoment::Wound, ESign::Plates, 1},
		{TEXT("War_Warhammer_Support"), EMoment::While, ESign::BannerCloth, 1},
		{TEXT("War_Greataxe_Heavy"), EMoment::Wound, ESign::OpenCut, FCataclysmWarSigns::LevelCut},
		{TEXT("War_Greataxe_Movement"), EMoment::Wound, ESign::OpenCut, 2},
		{TEXT("War_Greataxe_Special"), EMoment::Wound, ESign::OpenCut, FCataclysmWarSigns::CrossedCuts},
		{Frenzy, EMoment::Wound, ESign::OpenCut, 2},
		{TEXT("War_Greataxe_Ultimate"), EMoment::Wound, ESign::OpenCut, 1},
		{TEXT("War_Greataxe_Ultimate"), EMoment::Wound, ESign::Plates, 1},
	};

	/** BLOOD FRENZY'S CLOTH: War's banner, dry for the one that says it is up, and soaked dark for each enemy that bleeds. */
	constexpr const TCHAR* Strips = TEXT("/Game/Effects/Meshes/SM_War_BannerStrips.SM_War_BannerStrips");
	constexpr const TCHAR* Dry = TEXT("/Game/Effects/Materials/M_War_Cloth.M_War_Cloth");
	constexpr const TCHAR* Soaked = TEXT("/Game/Effects/Materials/M_War_Soaked.M_War_Soaked");

	/** The hammer's head stands so far ahead of the user as it pries. */
	constexpr float PriesAheadCm = 95.0f;
	constexpr float HoleRadiusCm = 110.0f;
	constexpr float BoulderLongCm = 95.0f;
	constexpr float BoulderJumpsCm = 120.0f;
	/** From when it breaks loose to when it is struck away. */
	constexpr float BoulderUpSeconds = 0.24f;
	constexpr int32 PiecesOfTheBoulder = 34;
	constexpr float PiecesLieSeconds = 1.6f;
	constexpr float RutsStaySeconds = 2.5f;
	constexpr float TrenchStaysSeconds = 3.0f;

	/** What a `Begin` has shown, by the actor its caller holds. */
	struct FShown
	{
		/** The stone that is pried out, which goes with the shot and not before. */
		double LeavesAt = 0.0;
		bool bStone = false;
		/** Everything else that ends with it. */
		TArray<TWeakObjectPtr<ACataclysmModelLook>> Looks;
		TWeakObjectPtr<const ACharacter> Axe;
		TArray<TWeakObjectPtr<ACataclysmModelLook>> OnTheAxe;
	};

	TMap<TWeakObjectPtr<AActor>, FShown>& AllShown()
	{
		static TMap<TWeakObjectPtr<AActor>, FShown> Now;
		return Now;
	}

	const FBreaksRow* RowAt(FName SkillRow, EMoment Moment)
	{
		for (const FBreaksRow& Row : Breaks)
		{
			if (Row.Moment == Moment && SkillRow == FName(Row.SkillRow))
			{
				return &Row;
			}
		}
		return nullptr;
	}

	bool Has(FName SkillRow, TOptional<EMoment> Moment)
	{
		const auto Is = [&](const auto& Row) { return SkillRow == FName(Row.SkillRow) && (!Moment || *Moment == Row.Moment); };
		for (const FBreaksRow& Row : Breaks)
		{
			if (Is(Row))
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
		return SkillRow == FName(Frenzy) && (!Moment || *Moment == EMoment::While);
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
		// A SKILL'S OWN GROUND IS READ IN WITH IT ALREADY (`FCataclysmSkillVisuals::HasOwn`), another's is not.
		for (const FBreaksRow& Row : Breaks)
		{
			if (Row.GroundOf && SkillRow == FName(Row.SkillRow))
			{
				for (const FString& One : ACataclysmGroundLook::FilesOf(FName(Row.GroundOf)))
				{
					Files.AddUnique(One);
				}
			}
		}
		if (SkillRow == FName(Frenzy))
		{
			for (const TCHAR* One : {Strips, Dry, Soaked})
			{
				Files.AddUnique(One);
			}
		}
		return Files;
	}

	/** What needs nobody to end it. */
	void Play(const AActor& User, FName SkillRow, EMoment Moment, FName DamageType, const FCataclysmVisualPlace& Place)
	{
		// THE LOOKS ARE HUNG ON THE USER, whom they do not change otherwise.
		AActor& By = const_cast<AActor&>(User);
		switch (FCataclysmWarHeavyLooks::BreaksAt(SkillRow, Moment))
		{
		case EBreaks::Wave:
			ACataclysmGroundLook::RunAWave(By, SkillRow, Place.At, FCataclysmWarHeavyLooks::WaveOf(SkillRow, Place.RadiusCm, Place.bLaterBlow), DamageType);
			break;
		case EBreaks::Pieces:
			ACataclysmGroundLook::ScatterPieces(By, SkillRow, Place.At, Place.RadiusCm, PiecesOfTheBoulder, PiecesLieSeconds, DamageType);
			break;
		case EBreaks::Ruts:
			ACataclysmGroundLook::OpenForAWhile(By, SkillRow, Place.At, Place.RadiusCm, DamageType, RutsStaySeconds);
			break;
		case EBreaks::Trench:
			ACataclysmGroundLook::OpenALine(By, SkillRow, Place.At, Place.Toward, Place.RadiusCm, DamageType, TrenchStaysSeconds);
			break;
		case EBreaks::PriedOut:
			// OUT OF A TRAP OR A GADGET THE STONE FLIES AT ONCE: only the hole is left.
			ACataclysmGroundLook::OpenForAWhile(By, SkillRow, Place.At, HoleRadiusCm, DamageType);
			break;
		default:
			break;
		}
	}

	void ForgetWhatIsGone()
	{
		for (auto It = AllShown().CreateIterator(); It; ++It)
		{
			if (!It.Key().IsValid())
			{
				It.RemoveCurrent();
			}
		}
	}

	/** One bundle on the axe's shaft, the first under its head and each other one a hand's width nearer to the hand. */
	ACataclysmModelLook* TieOn(const ACharacter& User, int32 Index, bool bSoaked)
	{
		UStaticMeshComponent* const Axe = FCataclysmSkillBodies::WeaponInTheHand(User, FName(Frenzy));
		if (!Axe || !Axe->GetStaticMesh())
		{
			return nullptr;
		}
		const double Hand = Axe->GetRelativeTransform().InverseTransformPosition(FVector::ZeroVector).Z;
		const double End = FCataclysmSkillBodies::StrikingEndCm(*Axe);
		const FTransform& Its = Axe->GetComponentTransform();
		const FVector At = Its.TransformPosition(FVector(0.0, 0.0, Hand + End * (0.74 - 0.075 * Index)));
		const FVector Along = (Its.TransformPosition(FVector(0.0, 0.0, Hand + End)) - Its.TransformPosition(FVector(0.0, 0.0, Hand))).GetSafeNormal(UE_SMALL_NUMBER, FVector::UpVector);
		constexpr double Scale = 0.62;
		FCataclysmModelPiece Piece;
		Piece.Model = Strips;
		Piece.Material = bSoaked ? Soaked : Dry;
		// EVERY OTHER ONE TURNED HALF ROUND, so that they do not hang as a comb.
		Piece.Stands = FTransform(FRotationMatrix::MakeFromXZ(Along, FVector::UpVector * (Index % 2 ? -1.0 : 1.0) + 0.3 * User.GetActorForwardVector()).ToQuat(), At, FVector(Scale));
		Piece.LateSeconds = 0.04f * Index;
		// THE CLOTH'S THREE NUMBERS OF SHAPE (`tools/war_sign_moves.py`): how long, how high the shaft is over the floor, and the wind.
		Piece.LengthCm = 0.8f - 0.05f * (Index % 3);
		float FloorZ = static_cast<float>(User.GetActorLocation().Z - User.GetSimpleCollisionHalfHeight());
		CataclysmEffectPlacement::FloorSurfaceUnder(User.GetWorld(), At, FloorZ);
		Piece.SizeCm = static_cast<float>(FMath::Max(At.Z - FloorZ, 0.0) / Scale);
		Piece.Bend = 0.35f;
		FCataclysmModelHold Holds;
		Holds.On = Axe;
		Holds.ClosingSeconds = 0.6f;
		return ACataclysmModelLook::Show(User, MakeArrayView(&Piece, 1), Holds);
	}

	AActor* Begin(const AActor& User, FName SkillRow, EMoment Moment, FName DamageType, const FCataclysmVisualPlace& Place, USceneComponent* On)
	{
		ForgetWhatIsGone();
		AActor& By = const_cast<AActor&>(User);
		const FBreaksRow* const Row = RowAt(SkillRow, Moment);
		switch (Row ? Row->Breaks : EBreaks::Nothing)
		{
		case EBreaks::PriedOut:
		{
			const FVector At = Place.At + (Place.Toward - Place.At).GetSafeNormal2D(UE_SMALL_NUMBER, User.GetActorForwardVector()) * PriesAheadCm;
			ACataclysmGroundLook::OpenForAWhile(By, SkillRow, At, HoleRadiusCm, DamageType);
			ACataclysmGroundLook* const Boulder =
				ACataclysmGroundLook::PryOut(By, SkillRow, At, BoulderLongCm, BoulderJumpsCm, FMath::Max(0.0f, Place.Seconds - BoulderUpSeconds), DamageType);
			if (Boulder)
			{
				FShown& Its = AllShown().Add(Boulder);
				Its.bStone = true;
				Its.LeavesAt = User.GetWorld()->GetTimeSeconds() + Place.Seconds;
			}
			return Boulder;
		}
		case EBreaks::Slabs:
		case EBreaks::Heap:
		{
			FVector At = Place.At;
			float FloorZ = static_cast<float>(At.Z);
			CataclysmEffectPlacement::FloorSurfaceUnder(User.GetWorld(), At, FloorZ);
			At.Z = FloorZ;
			ACataclysmGroundLook* const Ground = Row->Breaks == EBreaks::Heap
				? ACataclysmGroundLook::HeapUp(By, SkillRow, At, Place.RadiusCm, DamageType)
				: ACataclysmGroundLook::Open(By, FName(Row->GroundOf), At, Place.RadiusCm, DamageType);
			if (Ground)
			{
				AllShown().Add(Ground);
			}
			return Ground;
		}
		default:
			break;
		}
		if (!On || !On->GetOwner())
		{
			return nullptr;
		}
		AActor& Body = *On->GetOwner();
		if (SkillRow == FName(Frenzy) && Moment == EMoment::While)
		{
			const ACharacter* const Bearer = Cast<ACharacter>(&Body);
			ACataclysmModelLook* const First = Bearer ? TieOn(*Bearer, 0, /*bSoaked=*/false) : nullptr;
			if (First)
			{
				FShown& Its = AllShown().Add(First);
				Its.Looks.Add(First);
				Its.Axe = Bearer;
			}
			return First;
		}
		FShown Worn;
		for (const FSignRow& Sign : Signs)
		{
			if (Sign.Moment != Moment || SkillRow != FName(Sign.SkillRow))
			{
				continue;
			}
			FCataclysmWarSignAsk Ask;
			Ask.Sign = Sign.Sign;
			Ask.Steps = Sign.Steps;
			if (!Place.Toward.Equals(Place.At))
			{
				Ask.From = Body.GetActorLocation() + (Place.Toward - Place.At).GetSafeNormal() * 300.0;
			}
			if (FCataclysmWarWorn::Follows(Ask.Sign))
			{
				// ITS STATE KEEPS IT AND ENDS IT.
				FCataclysmWarWorn::PutOn(Body, Ask, Place.LaidSeconds);
				continue;
			}
			for (ACataclysmModelLook* const Look : FCataclysmWarSigns::Show(User, Body, Ask))
			{
				Worn.Looks.Add(Look);
			}
		}
		if (Worn.Looks.IsEmpty())
		{
			return nullptr;
		}
		AActor* const First = Worn.Looks[0].Get();
		AllShown().Add(First, MoveTemp(Worn));
		return First;
	}

	bool End(AActor& Shown)
	{
		FShown* const Its = AllShown().Find(&Shown);
		if (!Its)
		{
			return false;
		}
		if (Its->bStone)
		{
			// THE SHOT TAKES ITS PLACE. A use given up before that leaves it alone: it jumps and falls back, or never comes.
			constexpr double AboutThen = 0.1;
			if (Shown.GetWorld() && Shown.GetWorld()->GetTimeSeconds() > Its->LeavesAt - AboutThen)
			{
				Shown.Destroy();
			}
			else if (Shown.GetWorld() && Shown.GetWorld()->GetTimeSeconds() < Its->LeavesAt - BoulderUpSeconds)
			{
				Shown.Destroy();
			}
			Its->bStone = false;
			return true;
		}
		if (ACataclysmGroundLook* const Ground = Cast<ACataclysmGroundLook>(&Shown))
		{
			Ground->Close();
			return true;
		}
		for (const TArray<TWeakObjectPtr<ACataclysmModelLook>>& Each : {Its->Looks, Its->OnTheAxe})
		{
			for (const TWeakObjectPtr<ACataclysmModelLook>& One : Each)
			{
				if (One.IsValid())
				{
					One->Close();
				}
			}
		}
		return true;
	}

	void SetStrength(AActor& Shown, float Strength)
	{
		FShown* const Its = AllShown().Find(&Shown);
		const ACharacter* const Bearer = Its ? Its->Axe.Get() : nullptr;
		if (!Bearer)
		{
			return;
		}
		Its->OnTheAxe.RemoveAll([](const TWeakObjectPtr<ACataclysmModelLook>& One) { return !One.IsValid() || One->IsEnding(); });
		const int32 Wanted = FCataclysmWarHeavyLooks::StripsFor(Strength);
		while (Its->OnTheAxe.Num() > Wanted)
		{
			Its->OnTheAxe.Pop()->Close();
		}
		while (Its->OnTheAxe.Num() < Wanted)
		{
			ACataclysmModelLook* const One = TieOn(*Bearer, Its->OnTheAxe.Num() + 1, /*bSoaked=*/true);
			if (!One)
			{
				break;
			}
			Its->OnTheAxe.Add(One);
		}
	}
}

const FCataclysmOtherLook& FCataclysmWarHeavyLooks::Look()
{
	using namespace CataclysmWarHeavyLooksFile;
	static constexpr FCataclysmOtherLook Its{&Has, &FilesOf, &Play, &Begin, &End, &SetStrength};
	return Its;
}

FCataclysmWarHeavyLooks::EBreaks FCataclysmWarHeavyLooks::BreaksAt(FName SkillRow, ECataclysmVisualMoment Moment)
{
	const CataclysmWarHeavyLooksFile::FBreaksRow* const Row = CataclysmWarHeavyLooksFile::RowAt(SkillRow, Moment);
	return Row ? Row->Breaks : EBreaks::Nothing;
}

FCataclysmPlateWave FCataclysmWarHeavyLooks::WaveOf(FName SkillRow, float RadiusCm, bool bLaterBlow)
{
	FCataclysmPlateWave Wave;
	Wave.RadiusCm = RadiusCm;
	if (SkillRow == FName(CataclysmWarHeavyLooksFile::Worldbreaker))
	{
		// THE WHOLE FLOOR SLAMS UP: larger plates, as high as a hip, and almost at once.
		Wave.HighCm = 85.0f;
		Wave.LongCm = 135.0f;
		Wave.RunsSeconds = 0.22f;
	}
	if (bLaterBlow)
	{
		Wave.HighCm *= 0.5f;
	}
	return Wave;
}

int32 FCataclysmWarHeavyLooks::StripsFor(float Strength)
{
	return FMath::Clamp(FMath::RoundToInt32(Strength * MostStrips), 0, MostStrips);
}

int32 FCataclysmWarHeavyLooks::StripsOn(const AActor& User)
{
	for (const auto& Each : CataclysmWarHeavyLooksFile::AllShown())
	{
		if (Each.Key.IsValid() && Each.Value.Axe == &User)
		{
			return Each.Value.OnTheAxe.Num();
		}
	}
	return 0;
}
