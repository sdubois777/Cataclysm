// Copyright Stephen Dubois. All Rights Reserved.

#include "AbilitySystem/CataclysmDeathFar.h"

#include "AbilitySystem/CataclysmDeathGrips.h"
#include "AbilitySystem/CataclysmDeathLookParts.h"
#include "AbilitySystem/CataclysmSkillBodies.h"
#include "Character/CataclysmBodySlide.h"
#include "Character/CataclysmPlayerFigure.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"

const FName FCataclysmDeathFar::Out(TEXT("Out"));

namespace CataclysmDeathFarFile
{
	using ESign = ECataclysmDeathSign;

	constexpr double ManCm = 180.0;

	FCataclysmModelPiece PartOf(ESign Sign, float Seconds, int32 Which = 0)
	{
		FCataclysmModelPiece Piece;
		Piece.Model = FCataclysmDeathSigns::ModelOf(Sign, Which);
		Piece.Material = FCataclysmDeathSigns::MaterialOf(Sign);
		Piece.Seconds = Seconds;
		return Piece;
	}

	/** An uneven share from 0 to 1, always the same for one number. */
	double Uneven(int32 Index, double Step)
	{
		return FMath::Frac(0.37 + Index * Step);
	}
}

ACataclysmModelLook* FCataclysmDeathFar::ReachOutOf(const AActor& User, UStaticMeshComponent& Spear, float LongCm)
{
	using namespace CataclysmDeathFarFile;
	/** They begin so far behind the spear's own point, and hide its head. */
	constexpr float BeginsBeforeCm = 34.0f;
	constexpr float ThickPercent = 100.0f;
	if (!Spear.GetStaticMesh())
	{
		return nullptr;
	}
	const FTransform& In = Spear.GetComponentTransform();
	const FVector Whole = Spear.GetStaticMesh()->GetBoundingBox().GetCenter();
	const double Hand = Spear.GetRelativeTransform().InverseTransformPosition(FVector::ZeroVector).Z;
	const FVector Grip = In.TransformPosition(FVector(Whole.X, Whole.Y, Hand));
	const FVector Point = In.TransformPosition(FVector(Whole.X, Whole.Y, Hand + FCataclysmSkillBodies::StrikingEndCm(Spear)));
	const FVector Along = (Point - Grip).GetSafeNormal(UE_SMALL_NUMBER, User.GetActorForwardVector());
	FCataclysmModelPiece Bones = PartOf(ESign::Reach, 0.0f);
	Bones.Stands = FTransform(Along.ToOrientationQuat(), Point - Along * BeginsBeforeCm);
	Bones.LengthCm = LongCm + BeginsBeforeCm;
	Bones.SizeCm = ThickPercent;
	FCataclysmModelHold Holds;
	Holds.On = &Spear;
	return ACataclysmModelLook::Show(User, MakeArrayView(&Bones, 1), Holds);
}

ACataclysmModelLook* FCataclysmDeathFar::ReaperMows(const AActor& User, const FVector& At, const FVector& Toward, float ReachCm, float HalfDegrees)
{
	using namespace CataclysmDeathFarFile;
	FCataclysmModelPiece Blade = PartOf(ESign::Reaper, ReaperSeconds);
	Blade.Stands = FTransform((Toward - At).GetSafeNormal2D(UE_SMALL_NUMBER, User.GetActorForwardVector()).ToOrientationQuat(), At);
	Blade.LengthCm = ReachCm;
	// AS THICK AS IT IS MADE at the seven metres of its row, and no thinner than two thirds.
	Blade.SizeCm = 100.0f * FMath::Clamp(ReachCm / 700.0f, 0.66f, 1.6f);
	Blade.Bend = FMath::DegreesToRadians(HalfDegrees);
	Blade.bCastsShadow = true;
	return ACataclysmModelLook::Show(User, MakeArrayView(&Blade, 1));
}

ACataclysmModelLook* FCataclysmDeathFar::NailIn(const AActor& User, const AActor& Enemy, const FVector& From, int32 Which)
{
	using namespace CataclysmDeathFarFile;
	constexpr float ComesFromCm = 90.0f;
	/** How far of its length sticks out. */
	constexpr double OutCm = 20.0;
	const FVector Level = (From - FCataclysmBodySlide::SeenAt(Enemy)).GetSafeNormal2D(UE_SMALL_NUMBER, Enemy.GetActorForwardVector());
	const float Large = 100.0f * static_cast<float>(FMath::Clamp(CataclysmDeathLookParts::HeightOf(&Enemy) / ManCm, 0.7, 2.0));
	// EACH IN ANOTHER PLACE of the trunk: to the right and the left of the last, higher and lower.
	const double Aside = (Which % 2 == 0 ? 1.0 : -1.0) * (10.0 + 20.0 * Uneven(Which, 0.618034));
	const double Up = -6.0 + 34.0 * Uneven(Which, 0.754878);
	const FVector Outward = (FRotator(0.0, Aside * 1.3, 0.0).RotateVector(Level) + FVector(0.0, 0.0, Up / 60.0)).GetSafeNormal();
	FVector At;
	FCataclysmModelHold Holds = FCataclysmDeathGrips::OnTheSkin(Enemy, Outward, At);
	Holds.ClosingSeconds = 0.45f;
	const FQuat In = FRotationMatrix::MakeFromXZ(-Outward, FVector::UpVector).ToQuat();
	const auto Stand = [&](FCataclysmModelPiece& Piece, double Farther, double RollDegrees)
	{
		Piece.Stands = FTransform(In * FQuat(FVector::ForwardVector, FMath::DegreesToRadians(RollDegrees)), At + Outward * Farther * Large / 100.0);
		Piece.LengthCm = ComesFromCm;
		Piece.SizeCm = Large;
		Piece.Bend = static_cast<float>(FMath::Max(40.0, CataclysmDeathLookParts::HeightOf(&Enemy) * 0.62));
		Piece.Own = static_cast<float>(Which);
	};
	TArray<FCataclysmModelPiece> Pieces;
	Stand(Pieces.Add_GetRef(PartOf(ESign::Nail, 0.0f)), OutCm, 57.0 * Which);
	if (Which % 2 == 0)
	{
		/** Under the nail's head, against the skin. */
		constexpr double AgainstCm = 3.0;
		Stand(Pieces.Add_GetRef(PartOf(ESign::Nail, 0.0f, 1 + (Which / 2) % 2)), AgainstCm, 14.0 - 50.0 * Uneven(Which, 0.569840));
	}
	return ACataclysmModelLook::Show(User, Pieces, Holds);
}

ACataclysmModelLook* FCataclysmDeathFar::BoltOn(const AActor& User, USceneComponent& Shot, bool bNail)
{
	using namespace CataclysmDeathFarFile;
	constexpr int32 IsTheBolt = 3;
	/** LARGER THAN A REAL ONE, or the game's camera does not show it: a bolt of 60 cm, a nail of 62. */
	constexpr float LargerPercent = 125.0f;
	FCataclysmModelPiece Flies = PartOf(ESign::Nail, 0.0f, bNail ? 0 : IsTheBolt);
	Flies.Stands = FTransform(Shot.GetForwardVector().ToOrientationQuat(), Shot.GetComponentLocation());
	Flies.LengthCm = 0.0f;
	Flies.SizeCm = LargerPercent;
	// BELOW ZERO SAYS TO THE MATERIAL (`DRIVEN` in `tools/generate_death_signs.py`) THAT IT IS A BOLT IN FLIGHT: twice as thick. Black iron as a coffin nail; what is pale is its tail.
	Flies.Bend = bNail ? 0.0f : -1.0f;
	FCataclysmModelHold Holds;
	Holds.On = &Shot;
	Holds.ClosingSeconds = 0.05f;
	return ACataclysmModelLook::Show(User, MakeArrayView(&Flies, 1), Holds);
}

FVector FCataclysmDeathFar::CandleStands(const FVector& Middle, int32 Which)
{
	using namespace CataclysmDeathFarFile;
	struct FGroup
	{
		double Degrees, FarCm;
	};
	// FOUR GROUPS OF UNEQUAL SIZE WITH GAPS BETWEEN THEM, none straight ahead of or behind the camera's way over the user. NO RING.
	constexpr FGroup Groups[] = {{38.0, 150.0}, {112.0, 205.0}, {196.0, 128.0}, {301.0, 218.0}};
	constexpr int32 Belongs[] = {0, 1, 0, 2, 1, 3, 0, 2, 0, 1, 3, 0};
	const FGroup& Its = Groups[Belongs[Which % UE_ARRAY_COUNT(Belongs)]];
	const double Turn = FMath::DegreesToRadians(Its.Degrees), Round = UE_DOUBLE_TWO_PI * Uneven(Which, 0.618034);
	// NEXT TO EACH OTHER and not in each other: a candle is 7 cm thick. THOSE AFTER THE FIRST TWELVE stand farther out.
	const double Off = 9.0 + (Which >= UE_ARRAY_COUNT(Belongs) ? 48.0 : 34.0) * Uneven(Which, 0.754878);
	return Middle + FVector(FMath::Cos(Turn) * Its.FarCm + FMath::Cos(Round) * Off, FMath::Sin(Turn) * Its.FarCm + FMath::Sin(Round) * Off, 0.0);
}

ACataclysmModelLook* FCataclysmDeathFar::CandlesRound(const AActor& User, const FVector& Middle, int32 HowMany, int32 From)
{
	using namespace CataclysmDeathFarFile;
	constexpr float ComesFromUnderCm = 34.0f;
	const int32 Many = FMath::Clamp(HowMany, 1, MostCandles);
	TArray<FCataclysmModelPiece> Pieces;
	Pieces.Reserve(Many);
	for (int32 Index = From; Index < Many; ++Index)
	{
		FCataclysmModelPiece& One = Pieces.Add_GetRef(PartOf(ESign::Candle, 0.0f));
		One.Stands = FTransform(FRotator(0.0, 360.0 * Uneven(Index, 0.618034), 0.0), CandleStands(Middle, Index));
		One.OverTheFloorCm = 0.0f;
		One.LengthCm = ComesFromUnderCm;
		// THE TALLEST OF THE THREE MODELS ONLY; how far each is burnt down is the material's (`CANDLES` in `tools/generate_death_signs.py`).
		One.SizeCm = 100.0f * static_cast<float>(1.02 + 0.10 * Uneven(Index, 0.438579));
		One.Own = static_cast<float>(Index);
	}
	return ACataclysmModelLook::Show(User, Pieces);
}

void FCataclysmDeathFar::CandlesOut(ACataclysmModelLook& Candles, int32 HowMany)
{
	const UWorld* World = Candles.GetWorld();
	Candles.Paint(Out, FLinearColor(static_cast<float>(HowMany), World ? static_cast<float>(World->GetTimeSeconds()) : 0.0f, 0.0f));
}

ACataclysmModelLook* FCataclysmDeathFar::FrostFrom(const AActor& User, const FVector& Middle, float RadiusCm, float Seconds)
{
	using namespace CataclysmDeathFarFile;
	FCataclysmModelPiece Frost = PartOf(ESign::Frost, Seconds);
	Frost.Stands = FTransform(FRotator(0.0, FMath::FRand() * 360.0, 0.0), Middle);
	Frost.OverTheFloorCm = 0.0f;
	Frost.LengthCm = Frost.SizeCm = RadiusCm * 2.0f;
	Frost.Bend = 0.0f;
	Frost.Own = FMath::FRand();
	return ACataclysmModelLook::Show(User, MakeArrayView(&Frost, 1));
}

namespace CataclysmDeathFarFile
{
	/** `Which` is one of the kinds of `FROST_SKIN` in `tools/generate_death_signs.py`. */
	ACataclysmModelLook* LiesAlong(const AActor& User, const FVector& From, const FVector& To, float WideCm, float Seconds, float Which)
	{
		FCataclysmModelPiece Seam = PartOf(ESign::Frost, Seconds);
		Seam.Stands = FTransform((To - From).GetSafeNormal2D(UE_SMALL_NUMBER, User.GetActorForwardVector()).ToOrientationQuat(), (From + To) * 0.5);
		Seam.OverTheFloorCm = 0.0f;
		Seam.LengthCm = FMath::Max(60.0f, static_cast<float>(FVector::Dist2D(From, To)));
		Seam.SizeCm = WideCm;
		Seam.Bend = Which;
		Seam.Own = FMath::FRand();
		return ACataclysmModelLook::Show(User, MakeArrayView(&Seam, 1));
	}
}

ACataclysmModelLook* FCataclysmDeathFar::SeamOf(const AActor& User, const FVector& From, const FVector& To, float WideCm, float Seconds)
{
	constexpr float IsASeam = 1.0f;
	return CataclysmDeathFarFile::LiesAlong(User, From, To, WideCm, Seconds, IsASeam);
}

ACataclysmModelLook* FCataclysmDeathFar::FurrowOf(const AActor& User, const FVector& From, const FVector& To, float WideCm, float Seconds)
{
	constexpr float IsAFurrow = 3.0f;
	return CataclysmDeathFarFile::LiesAlong(User, From, To, WideCm, Seconds, IsAFurrow);
}

ACataclysmModelLook* FCataclysmDeathFar::SplintersIn(const AActor& User, const FVector& From, const FVector& To, float WideCm, float Seconds)
{
	using namespace CataclysmDeathFarFile;
	constexpr double ApartCm = 72.0;
	/** As fast as the furrow tears on: `FROST_SKIN` has it at the end after 0.33 seconds. */
	constexpr double RunsSeconds = 0.33;
	constexpr int32 Most = 36;
	/** How long each of the three is as it is made. */
	constexpr double MadeCm[] = {26.0, 20.0, 15.0};
	constexpr int32 Kinds = UE_ARRAY_COUNT(MadeCm);
	const FVector Way = (To - From).GetSafeNormal2D(UE_SMALL_NUMBER, User.GetActorForwardVector());
	const FVector Side = FVector::CrossProduct(FVector::UpVector, Way);
	const double Long = FVector::Dist2D(From, To);
	const int32 Many = FMath::Clamp(FMath::FloorToInt(Long / ApartCm), 3, Most);
	TArray<FCataclysmModelPiece> Pieces;
	Pieces.Reserve(Many);
	for (int32 Index = 0; Index < Many; ++Index)
	{
		// UNEVEN: some stand close together, some far apart, tall ones between short ones, and each leans its own way, by 25 to 50 degrees.
		const double Share = (Index + 0.10 + 0.90 * Uneven(Index, 0.618034)) / Many;
		const FVector At = From + Way * (Long * Share) + Side * (WideCm * 0.5 * (Uneven(Index, 0.754878) - 0.5));
		const FVector Leans = FRotator(0.0, 360.0 * Uneven(Index, 0.438579), 0.0).Vector() * (0.45 + 0.75 * Uneven(Index, 0.569840));
		const FVector Up = (FVector::UpVector + Leans).GetSafeNormal();
		FCataclysmModelPiece& Bone = Pieces.Add_GetRef(PartOf(ESign::Shard, Seconds, Index % Kinds));
		// THE MODELS LIE ALONG THEIR X, with their middle at nought, and are flat. THE BROAD SIDE LOOKS UP: that is the lit one, and turned at random two of three were black
		// against the black earth (the film of 2026-12-30).
		Bone.Stands = FTransform(FRotationMatrix::MakeFromXZ(Up, FVector::UpVector).ToQuat(), At);
		Bone.LateSeconds = static_cast<float>(RunsSeconds * Share);
		Bone.LengthCm = 150.0f;
		// 85 TO 145 cm LONG, and three quarters of that over the floor.
		const double Tall = Uneven(Index, 0.819173), SizedCm = 85.0 + 60.0 * Tall * Tall;
		Bone.OverTheFloorCm = static_cast<float>(0.25 * SizedCm * Up.Z);
		Bone.SizeCm = static_cast<float>(100.0 * SizedCm / MadeCm[Index % Kinds]);
		Bone.Own = static_cast<float>(Uneven(Index, 0.618034));
	}
	return ACataclysmModelLook::Show(User, Pieces);
}

ACataclysmModelLook* FCataclysmDeathFar::RibsAlong(const AActor& User, const FVector& From, const FVector& To, float ToEachSideCm, float Seconds)
{
	using namespace CataclysmDeathFarFile;
	constexpr int32 IsTheRib = 3;
	constexpr double ApartCm = 46.0;
	constexpr double RunsCmPerSecond = 3600.0;
	constexpr int32 Most = 40;
	const FVector Way = (To - From).GetSafeNormal2D(UE_SMALL_NUMBER, User.GetActorForwardVector());
	const FVector Side = FVector::CrossProduct(FVector::UpVector, Way);
	const double Long = FVector::Dist2D(From, To);
	const int32 Many = FMath::Clamp(FMath::FloorToInt(Long / ApartCm), 2, Most);
	TArray<FCataclysmModelPiece> Pieces;
	Pieces.Reserve(Many);
	for (int32 Index = 0; Index < Many; ++Index)
	{
		const double Along = Long * (Index + 0.35 + 0.5 * Uneven(Index, 0.618034)) / Many;
		const double Aside = (Index % 2 == 0 ? 1.0 : -1.0) * ToEachSideCm * (0.30 + 0.50 * Uneven(Index, 0.754878));
		FCataclysmModelPiece& Rib = Pieces.Add_GetRef(PartOf(ESign::Shard, Seconds, IsTheRib));
		// THEY LEAN OUTWARD over the crack, and a little on along it.
		Rib.Stands = FTransform((Side * (Aside > 0.0 ? 1.0 : -1.0) + Way * (0.8 * Uneven(Index, 0.569840) - 0.3)).ToOrientationQuat(), From + Way * Along + Side * Aside);
		Rib.OverTheFloorCm = 0.0f;
		Rib.LateSeconds = static_cast<float>(Along / RunsCmPerSecond);
		// ALL SINK AT ONE MOMENT, however late each came.
		Rib.Seconds = Seconds - Rib.LateSeconds;
		Rib.LengthCm = 130.0f;
		// 18 cm TALL AS IT IS MADE: nobody saw it at that size (the films of 2026-12-26). Now 70 to 115.
		Rib.SizeCm = 100.0f * static_cast<float>(3.9 + 2.5 * Uneven(Index, 0.438579));
		Rib.Own = static_cast<float>(Uneven(Index, 0.618034));
	}
	return ACataclysmModelLook::Show(User, Pieces);
}

namespace CataclysmDeathFarFile
{
	/** `STEEDS` in `tools/generate_death_signs.py` holds the same number. */
	constexpr float SteedFallsSeconds = 0.70f;

	FCataclysmModelPiece Steed(const FVector& Middle, const FVector& Way, float Seconds, float RunsCm)
	{
		FCataclysmModelPiece Horse = PartOf(ESign::Steed, Seconds);
		Horse.Stands = FTransform(Way.ToOrientationQuat(), Middle);
		Horse.OverTheFloorCm = 0.0f;
		Horse.LengthCm = RunsCm;
		Horse.SizeCm = FCataclysmDeathFar::SteedPercent;
		Horse.Bend = FCataclysmDeathFar::SteedCmPerSecond;
		Horse.Own = 0.0f;
		Horse.bCastsShadow = true;
		return Horse;
	}
}

ACataclysmModelLook* FCataclysmDeathFar::SteedUnder(const AActor& User)
{
	using namespace CataclysmDeathFarFile;
	const FCataclysmModelPiece Horse = Steed(FCataclysmBodySlide::SeenAt(User), User.GetActorForwardVector().GetSafeNormal2D(UE_SMALL_NUMBER, FVector::ForwardVector), 0.0f, 0.0f);
	FCataclysmModelHold Holds;
	Holds.On = FCataclysmBodySlide::HangsOn(User);
	Holds.ClosingSeconds = SteedFallsSeconds;
	Holds.bStaysWhereItEnds = true;
	return ACataclysmModelLook::Show(User, MakeArrayView(&Horse, 1), Holds);
}

ACataclysmModelLook* FCataclysmDeathFar::SteedRuns(const AActor& User, const FVector& From, const FVector& To)
{
	using namespace CataclysmDeathFarFile;
	const float RunsCm = FMath::Max(1.0f, static_cast<float>(FVector::Dist2D(From, To)));
	const FCataclysmModelPiece Horse = Steed((From + To) * 0.5, (To - From).GetSafeNormal2D(UE_SMALL_NUMBER, FVector::ForwardVector), RunsCm / SteedCmPerSecond + SteedFallsSeconds, RunsCm);
	return ACataclysmModelLook::Show(User, MakeArrayView(&Horse, 1));
}

UStaticMeshComponent* FCataclysmDeathFar::SpearOn(ACataclysmDeathShown& Shown, UStaticMesh& Spear, const FVector& Scale, bool bPointsUp, USceneComponent& Shot, bool bButtAhead)
{
	AActor* Carries = Shot.GetOwner();
	if (!Carries)
	{
		return nullptr;
	}
	const FBox Whole = Spear.GetBoundingBox();
	// THE END THAT GOES AHEAD IS AT THE SHOT'S MIDDLE, as a thrown weapon's is: that is where it strikes.
	const bool bUpAhead = bPointsUp != bButtAhead;
	const FQuat Turned = FQuat::FindBetweenNormals(FVector::UpVector * (bUpAhead ? 1.0 : -1.0), FVector::ForwardVector);
	const FVector Ahead(Whole.GetCenter().X, Whole.GetCenter().Y, bUpAhead ? Whole.Max.Z : Whole.Min.Z);
	// ON THE SHOT AND NOT ON WHAT SHOWS IT, so that it goes in the same picture as the shot.
	UStaticMeshComponent* Copy = NewObject<UStaticMeshComponent>(Carries);
	Copy->SetStaticMesh(&Spear);
	Copy->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Copy->SetupAttachment(&Shot);
	Copy->SetUsingAbsoluteScale(true);
	Copy->SetRelativeTransform(FTransform(Turned, -Turned.RotateVector(Ahead * Scale), Scale));
	Copy->RegisterComponent();
	Shown.AtTheEnd([Flies = TWeakObjectPtr<UStaticMeshComponent>(Copy)]
	{
		if (Flies.IsValid())
		{
			Flies->DestroyComponent();
		}
	});
	return Copy;
}

UStaticMeshComponent* FCataclysmDeathFar::SpearStandsIn(ACataclysmDeathShown& Shown, const UStaticMeshComponent& Held, const FVector& At, const FVector& Back)
{
	/** So deep it is in the floor, and so far from upright it stands. */
	constexpr double DeepCm = 28.0;
	constexpr double SlantDegrees = 27.0;
	UStaticMesh* Mesh = Held.GetStaticMesh();
	if (!Mesh)
	{
		return nullptr;
	}
	const FBox Whole = Mesh->GetBoundingBox();
	const FVector Scale = Held.GetComponentScale();
	const double End = FCataclysmSkillBodies::StrikingEndCm(Held) >= 0.0f ? 1.0 : -1.0;
	const FVector Toward = (Back - At).GetSafeNormal2D(UE_SMALL_NUMBER, FVector::ForwardVector);
	const FVector Down = (-FVector::UpVector * FMath::Cos(FMath::DegreesToRadians(SlantDegrees)) - Toward * FMath::Sin(FMath::DegreesToRadians(SlantDegrees))).GetSafeNormal();
	const FQuat Turned = FQuat::FindBetweenNormals(FVector::UpVector * End, Down);
	const FVector Point(Whole.GetCenter().X, Whole.GetCenter().Y, End > 0.0 ? Whole.Max.Z : Whole.Min.Z);
	UStaticMeshComponent* Copy = NewObject<UStaticMeshComponent>(&Shown);
	Copy->SetStaticMesh(Mesh);
	CataclysmPlayerFigure::KeptLike(*Copy, Held);
	for (int32 Slot = 0; Slot < Held.GetNumMaterials(); ++Slot)
	{
		Copy->SetMaterial(Slot, Held.GetMaterial(Slot));
	}
	Copy->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Copy->SetWorldTransform(FTransform(Turned, At + Down * DeepCm - Turned.RotateVector(Point * Scale), Scale));
	Copy->RegisterComponent();
	return Copy;
}
