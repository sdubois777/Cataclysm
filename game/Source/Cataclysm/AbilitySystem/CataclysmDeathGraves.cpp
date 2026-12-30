// Copyright Stephen Dubois. All Rights Reserved.

#include "AbilitySystem/CataclysmDeathGraves.h"

#include "AbilitySystem/CataclysmEffectPlacement.h"
#include "AbilitySystem/CataclysmReadyAssets.h"
#include "Character/CataclysmBodyBones.h"
#include "Character/CataclysmBodySlide.h"
#include "Components/DecalComponent.h"
#include "Components/SceneComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/Character.h"
#include "Items/CataclysmWeaponMeshes.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"

const FName FCataclysmDeathGraves::Mown(TEXT("Mown"));

namespace CataclysmDeathGravesFile
{
	using ESign = ECataclysmDeathSign;

	FCataclysmModelPiece PieceOf(ESign Sign, float Seconds, int32 Which = 0)
	{
		FCataclysmModelPiece Piece;
		Piece.Model = FCataclysmDeathSigns::ModelOf(Sign, Which);
		Piece.Material = FCataclysmDeathSigns::MaterialOf(Sign);
		Piece.Seconds = Seconds;
		return Piece;
	}

	FVector LevelWay(const FVector& From, const FVector& To)
	{
		return (To - From).GetSafeNormal2D(UE_SMALL_NUMBER, FVector::ForwardVector);
	}

	/** On the floor under this place. ASKED ONCE FOR A WHOLE FIELD, because each question is a search in the world. */
	FVector OnTheFloor(const AActor& User, FVector At)
	{
		float FloorZ = 0.0f;
		if (CataclysmEffectPlacement::FloorSurfaceUnder(User.GetWorld(), At, FloorZ))
		{
			At.Z = FloorZ;
		}
		return At;
	}

	/** Tufts spread evenly over a part of a circle, `HalfDegrees` to each side of `Ahead`. The mowing runs from the right to the left. */
	TArray<FCataclysmModelPiece> Field(const FVector& Middle, const FVector& Ahead, float FromCm, float ReachCm, float HalfDegrees, float TallCm, float Seconds)
	{
		// NO TUFT REACHES FARTHER THAN THE BLOW: half of one is about so wide.
		constexpr double HalfATuftCm = 14.0;
		constexpr double GoldenShare = 0.6180339887;
		const double Last = FMath::Max<double>(ReachCm - HalfATuftCm, FromCm + 1.0);
		const double SquareMetres = UE_DOUBLE_PI * (FMath::Square(Last) - FMath::Square(FromCm)) / 10000.0 * HalfDegrees / 180.0;
		const int32 Many = FCataclysmDeathGraves::TuftsFor(SquareMetres);
		// WHERE THEY STAND FARTHER APART each is wider.
		const float Wide = static_cast<float>(FMath::Clamp(100.0 * FMath::Sqrt(SquareMetres / Many / 0.16), 90.0, 175.0));
		TArray<FCataclysmModelPiece> Tufts;
		Tufts.Reserve(Many);
		for (int32 Index = 0; Index < Many; ++Index)
		{
			const double Share = (Index + 0.5) / Many;
			const double Side = FMath::Frac(Index * GoldenShare);
			const double Far = FMath::Sqrt(FMath::Lerp(FMath::Square<double>(FromCm), FMath::Square(Last), Share));
			FCataclysmModelPiece& Tuft = Tufts.Add_GetRef(PieceOf(ESign::Grass, Seconds, Index));
			const FVector Out = Ahead.RotateAngleAxis(FMath::Lerp(HalfDegrees, -HalfDegrees, Side), FVector::UpVector);
			Tuft.Stands = FTransform(FRotator(0.0, FMath::FRandRange(0.0, 360.0), 0.0), Middle + Out * Far);
			Tuft.LengthCm = TallCm;
			Tuft.SizeCm = Wide;
			Tuft.LateSeconds = static_cast<float>(0.07 * Far / Last);
			Tuft.Bend = static_cast<float>(Side * FCataclysmDeathGraves::MowsInSeconds);
		}
		return Tufts;
	}
}

int32 FCataclysmDeathGraves::TuftsFor(double SquareMetres)
{
	/** So near to each other that no floor is seen between them at the game's camera, for a swing of 4 metres. */
	constexpr double EachSquareMetre = 6.5;
	return FMath::Clamp(FMath::RoundToInt32(SquareMetres * EachSquareMetre), 6, MostTufts);
}

ACataclysmModelLook* FCataclysmDeathGraves::StringRound(const AActor& User, const AActor& Wearer, float Seconds, const FVector* PulledTo)
{
	using namespace CataclysmDeathGravesFile;
	const double High = FMath::Max(80.0, 2.0 * static_cast<double>(Wearer.GetSimpleCollisionHalfHeight()));
	const ACharacter* Character = Cast<ACharacter>(&Wearer);
	USkeletalMeshComponent* Body = Character ? Character->GetMesh() : nullptr;
	const FName Neck = FCataclysmBodyBones::Find(Body, ECataclysmBodyPart::Neck);
	const bool bNeck = !Neck.IsNone();
	FCataclysmModelPiece Bones = PieceOf(ESign::String, Seconds);
	// A BODY WITHOUT A NECK wears it as high as a man's shoulders are.
	const FVector At = bNeck ? Body->GetBoneLocation(Neck) : FCataclysmBodySlide::SeenAt(Wearer) + FVector(0.0, 0.0, High * 0.28);
	const FVector Ahead = PulledTo ? LevelWay(At, *PulledTo) : Wearer.GetActorForwardVector().GetSafeNormal2D();
	Bones.Stands = FTransform(Ahead.ToOrientationQuat(), At);
	Bones.LengthCm = static_cast<float>(FMath::Clamp(High * (bNeck ? 0.27 : 0.38), 26.0, 220.0));
	Bones.SizeCm = static_cast<float>(FMath::Clamp(High / 1.8, 55.0, 260.0));
	Bones.Bend = PulledTo ? 1.0f : 0.0f;
	const FName Head = FCataclysmBodyBones::Find(Body, ECataclysmBodyPart::Head);
	if (const TOptional<FCataclysmBodyTrunk> Trunk = FCataclysmBodyTrunk::Of(Wearer); Trunk && Trunk->bLevel && bNeck && !Head.IsNone())
	{
		// AS A COLLAR on one that goes on four legs, round a neck that runs ahead: it drops over the head from there. A level ring lay beside that neck in the
		// air. ITS BODY IS LOWER than the shape it collides with, so it is as large as the trunk says.
		const double AsHigh = FMath::Min(High, 1.75 * Trunk->LongCm);
		const FVector Way = (Body->GetBoneLocation(Head) - At).GetSafeNormal(UE_SMALL_NUMBER, Trunk->Along);
		Bones.Stands = FTransform(FRotationMatrix::MakeFromZX(Way, PulledTo ? Ahead : FVector::DownVector).ToQuat(),
								  FMath::Lerp(At, Body->GetBoneLocation(Head), 0.35));
		Bones.LengthCm = static_cast<float>(FMath::Clamp(AsHigh * 0.27, 26.0, 220.0));
		Bones.SizeCm = static_cast<float>(FMath::Clamp(AsHigh / 1.8, 55.0, 260.0));
	}
	FCataclysmModelHold Holds;
	Holds.On = bNeck ? static_cast<USceneComponent*>(Body) : FCataclysmBodySlide::HangsOn(Wearer);
	Holds.Bone = bNeck ? Neck : NAME_None;
	Holds.bStaysWhereItEnds = true;
	return ACataclysmModelLook::Show(User, MakeArrayView(&Bones, 1), Holds);
}

ACataclysmModelLook* FCataclysmDeathGraves::GrassBefore(const AActor& User, const FVector& At, const FVector& Toward, float ReachCm, float HalfDegrees, float TallCm, float Seconds,
														bool bStandsAlready)
{
	using namespace CataclysmDeathGravesFile;
	/** Not between the user's own feet. */
	constexpr float FromCm = 55.0f;
	/** Longer than the farthest tuft takes to stand. */
	constexpr float StoodSeconds = 0.35f;
	TArray<FCataclysmModelPiece> Tufts = Field(OnTheFloor(User, At), LevelWay(At, Toward), FromCm, ReachCm, HalfDegrees, TallCm, Seconds);
	if (bStandsAlready)
	{
		for (FCataclysmModelPiece& Tuft : Tufts)
		{
			Tuft.LateSeconds -= StoodSeconds;
			Tuft.Seconds += Seconds > 0.0f ? StoodSeconds : 0.0f;
		}
	}
	return ACataclysmModelLook::Show(User, Tufts);
}

ACataclysmModelLook* FCataclysmDeathGraves::GrassOn(const AActor& User, const FVector& At, float RadiusCm, float TallCm, float Seconds, const FCataclysmModelHold& Holds)
{
	using namespace CataclysmDeathGravesFile;
	return ACataclysmModelLook::Show(User, Field(OnTheFloor(User, At), FVector::ForwardVector, 0.0f, RadiusCm, 180.0f, TallCm, Seconds), Holds);
}

void FCataclysmDeathGraves::Mow(ACataclysmModelLook& Grass)
{
	if (const UWorld* World = Grass.GetWorld())
	{
		Grass.Paint(Mown, FLinearColor(static_cast<float>(World->GetTimeSeconds()), StubbleCm, 0.0f));
	}
}

namespace CataclysmDeathGravesFile
{
	/** Chain or rope from one place to another. With a hook at its beginning, or with one piece more behind that comes out of the grave. */
	ACataclysmModelLook* Line(const AActor& User, const FVector& From, const FVector& Hand, float Seconds, bool bRope, bool bHook)
	{
		constexpr double PieceCm = 100.0;
		/** The order in which `FCataclysmDeathSigns::ModelOf` has them. */
		constexpr int32 Rope = 1;
		constexpr int32 Hook = 2;
		/** From the hook's ring to its bend. */
		constexpr double HookCm = 28.0;
		const FVector Way = Hand - From;
		const double Long = Way.Size();
		if (Long < PieceCm * 0.5)
		{
			return nullptr;
		}
		TArray<FCataclysmModelPiece> Pieces;
		if (bHook)
		{
			// ITS RING IS TOWARD THE HAND and its bend in the body.
			FCataclysmModelPiece& Piece = Pieces.Add_GetRef(PieceOf(ESign::Chain, Seconds, Hook));
			Piece.Stands = FTransform((-Way).ToOrientationQuat(), From + Way / Long * HookCm);
			Piece.LengthCm = -static_cast<float>(PieceCm);
			Piece.SizeCm = static_cast<float>(Long);
			Piece.Bend = static_cast<float>(HookCm);
		}
		for (double Begins = bHook ? HookCm : -PieceCm; Begins < Long; Begins += PieceCm)
		{
			FCataclysmModelPiece& Piece = Pieces.Add_GetRef(PieceOf(ESign::Chain, Seconds, bRope ? Rope : 0));
			Piece.Stands = FTransform(Way.ToOrientationQuat(), From + Way / Long * Begins);
			Piece.LengthCm = static_cast<float>(PieceCm);
			Piece.SizeCm = static_cast<float>(Long);
			Piece.Bend = static_cast<float>(Begins);
		}
		return ACataclysmModelLook::Show(User, Pieces);
	}
}

ACataclysmModelLook* FCataclysmDeathGraves::ChainFrom(const AActor& User, const FVector& Grave, const FVector& Hand, float Seconds)
{
	using namespace CataclysmDeathGravesFile;
	return Line(User, OnTheFloor(User, Grave), Hand, Seconds, /*bRope=*/false, /*bHook=*/false);
}

ACataclysmModelLook* FCataclysmDeathGraves::HookedOn(const AActor& User, const FVector& Body, const FVector& Hand, float Seconds, bool bRope)
{
	return CataclysmDeathGravesFile::Line(User, Body, Hand, Seconds, bRope, /*bHook=*/true);
}

ACataclysmModelLook* FCataclysmDeathGraves::CoffinsRound(const AActor& User, const FVector& Middle, float RadiusCm, float Seconds, const FCataclysmModelHold& Holds)
{
	using namespace CataclysmDeathGravesFile;
	const FVector Floor = OnTheFloor(User, Middle);
	/** Whole, broken open, its end alone, and the two lids: the order in which `FCataclysmDeathSigns::ModelOf` has them. */
	struct FStands
	{
		int32 Which;
		double Degrees;
		double Out;
		double LeansDegrees;
	};
	// NOT EVENLY ROUND, and the most on the far side, where the camera sees the wall they stick out of.
	constexpr FStands All[] = {{0, 14.0, 0.86, 34.0}, {1, 78.0, 0.84, 24.0}, {2, 128.0, 0.88, 42.0}, {2, 201.0, 0.86, 18.0}, {1, 262.0, 0.85, 38.0},
							   {0, 318.0, 0.87, 27.0}, {3, 46.0, 0.92, 0.0}, {4, 232.0, 0.93, 0.0}};
	const float Hundredths = FMath::Clamp(RadiusCm / 5.0f, 45.0f, 130.0f);
	const double Turned = FMath::FRandRange(0.0, 360.0);
	TArray<FCataclysmModelPiece> Pieces;
	for (int32 Index = 0; Index < UE_ARRAY_COUNT(All); ++Index)
	{
		const FStands& One = All[Index];
		const bool bLid = One.Which >= 3;
		const FVector Out = FVector::ForwardVector.RotateAngleAxis(One.Degrees + Turned, FVector::UpVector);
		FCataclysmModelPiece& Piece = Pieces.Add_GetRef(PieceOf(ESign::Coffin, Seconds, One.Which));
		// ITS LID LOOKS TO THE MIDDLE, and its upper end leans over the pit.
		const FQuat Leans(FVector::CrossProduct(FVector::UpVector, -Out).GetSafeNormal(), FMath::DegreesToRadians(One.LeansDegrees));
		const FQuat Faces = (bLid ? Out.RotateAngleAxis(65.0, FVector::UpVector) : -Out).ToOrientationQuat();
		Piece.Stands = FTransform(Leans * Faces, Floor + Out * RadiusCm * One.Out);
		Piece.LengthCm = bLid ? 20.0f : 1.5f * Hundredths;
		Piece.SizeCm = Hundredths;
		Piece.LateSeconds = 0.10f + 0.03f * Index;
		Piece.bCastsShadow = !bLid;
	}
	return ACataclysmModelLook::Show(User, Pieces, Holds);
}

ACataclysmModelLook* FCataclysmDeathGraves::BellOn(const AActor& User, USkeletalMeshComponent& Body, float Seconds)
{
	using namespace CataclysmDeathGravesFile;
	const FName Neck = FCataclysmBodyBones::Find(&Body, ECataclysmBodyPart::Neck);
	if (Neck.IsNone())
	{
		return nullptr;
	}
	const AActor* Wearer = Body.GetOwner();
	const double High = Wearer ? FMath::Max(80.0, 2.0 * static_cast<double>(Wearer->GetSimpleCollisionHalfHeight())) : 165.0;
	const FVector Ahead = Wearer ? Wearer->GetActorForwardVector() : FVector::ForwardVector;
	FCataclysmModelPiece Bell = PieceOf(ESign::Bell, Seconds);
	Bell.Stands = FTransform(Ahead.GetSafeNormal2D().ToOrientationQuat(), Body.GetBoneLocation(Neck) + Ahead * High * 0.075 - FVector(0.0, 0.0, High * 0.02));
	Bell.SizeCm = static_cast<float>(High / 1.65);
	FCataclysmModelHold Holds;
	Holds.On = &Body;
	Holds.Bone = Neck;
	Holds.bStaysWhereItEnds = true;
	return ACataclysmModelLook::Show(User, MakeArrayView(&Bell, 1), Holds);
}

ACataclysmModelLook* FCataclysmDeathGraves::Earth(const AActor& User, const FVector& At, const FVector& Toward, float LongCm, float WideCm, bool bFrozen, float Seconds,
												  const FCataclysmModelHold& Holds, bool bBrokeOpen)
{
	using namespace CataclysmDeathGravesFile;
	FCataclysmModelPiece Torn = PieceOf(ESign::Earth, Seconds);
	Torn.Stands = FTransform(LevelWay(At, Toward).ToOrientationQuat(), At);
	Torn.OverTheFloorCm = 0.0f;
	Torn.LengthCm = LongCm;
	Torn.SizeCm = WideCm;
	/** The kinds of ground its material draws (`EARTH_SKIN` in `tools/generate_death_signs.py`). */
	constexpr float BrokeOpen = 7.0f;
	Torn.Bend = bBrokeOpen ? BrokeOpen : bFrozen ? 1.0f : 0.0f;
	return ACataclysmModelLook::Show(User, MakeArrayView(&Torn, 1), Holds);
}

ACataclysmModelLook* FCataclysmDeathGraves::DeadEarth(const AActor& User, const FVector& At, float WideCm, float Seconds, bool bWide)
{
	using namespace CataclysmDeathGravesFile;
	/** The kind of ground its material draws (`EARTH_SKIN` in `tools/generate_death_signs.py`). */
	constexpr float HasALightInItsCracks = 4.0f;
	constexpr float AndIsWide = 6.0f;
	FCataclysmModelPiece Dead = PieceOf(ESign::Earth, Seconds);
	Dead.Stands = FTransform(At);
	Dead.OverTheFloorCm = 0.0f;
	Dead.LengthCm = Dead.SizeCm = WideCm;
	Dead.Bend = bWide ? AndIsWide : HasALightInItsCracks;
	return ACataclysmModelLook::Show(User, MakeArrayView(&Dead, 1));
}

ACataclysmModelLook* FCataclysmDeathGraves::BrokenRim(const AActor& User, const FVector& At, const FVector& Toward, float LongCm, float WideCm, float Seconds,
													  const FCataclysmModelHold& Holds)
{
	using namespace CataclysmDeathGravesFile;
	/** The kind of ground its material draws (`EARTH_SKIN` in `tools/generate_death_signs.py`). */
	constexpr float IsTheRimAlone = 5.0f;
	FCataclysmModelPiece Rim = PieceOf(ESign::Earth, Seconds);
	Rim.Stands = FTransform(LevelWay(At, Toward).ToOrientationQuat(), At);
	Rim.OverTheFloorCm = 0.0f;
	Rim.LengthCm = LongCm;
	Rim.SizeCm = WideCm;
	Rim.Bend = IsTheRimAlone;
	return ACataclysmModelLook::Show(User, MakeArrayView(&Rim, 1), Holds);
}

ACataclysmModelLook* FCataclysmDeathGraves::Heap(const AActor& User, const FVector& At, float WideCm, float Seconds, const FCataclysmModelHold& Holds)
{
	using namespace CataclysmDeathGravesFile;
	/** What its material raises in the middle (`EARTH` in `tools/generate_death_signs.py`). */
	constexpr float IsAHeap = 2.0f;
	FCataclysmModelPiece Raised = PieceOf(ESign::Earth, Seconds);
	Raised.Stands = FTransform(At);
	Raised.OverTheFloorCm = 0.0f;
	Raised.LengthCm = Raised.SizeCm = WideCm;
	Raised.Bend = IsAHeap;
	return ACataclysmModelLook::Show(User, MakeArrayView(&Raised, 1), Holds);
}

ACataclysmModelLook* FCataclysmDeathGraves::BannerOn(const AActor& User, const AActor& Carrier, float Seconds)
{
	using namespace CataclysmDeathGravesFile;
	const double High = FMath::Max(80.0, 2.0 * static_cast<double>(Carrier.GetSimpleCollisionHalfHeight()));
	const double Behind = FMath::Max(14.0, static_cast<double>(Carrier.GetSimpleCollisionRadius())) * 0.75;
	const FVector Ahead = Carrier.GetActorForwardVector().GetSafeNormal2D(UE_SMALL_NUMBER, FVector::ForwardVector);
	const FVector Side = FVector::CrossProduct(FVector::UpVector, Ahead);
	const FVector Back = FCataclysmBodySlide::SeenAt(Carrier) - Ahead * Behind;
	/** From the hips to well over the head, so that it is seen over a crowd. */
	const double TopCm = High * 0.98;
	const double LowestCm = -High * 0.12;
	const double BarCm = High * 0.90;

	TArray<FCataclysmModelPiece> Pieces;
	FString SpearPath;
	float Unused = 1.0f;
	if (const UStaticMesh* Spear = UCataclysmWeaponMeshes::MeshFor(UCataclysmWeaponMeshes::LoadTable(), FName(TEXT("Weapon_Spear")), Unused))
	{
		SpearPath = Spear->GetPathName();
		const FBox Whole = Spear->GetBoundingBox();
		const double Long = FMath::Max(1.0, Whole.GetSize().Z);
		const auto Shaft = [&](const FVector& Middle, const FQuat& Turned, double LongCm)
		{
			FCataclysmModelPiece& One = Pieces.AddDefaulted_GetRef();
			One.Model = *SpearPath;
			One.Material = FCataclysmDeathSigns::PoleMaterial;
			One.Seconds = Seconds;
			One.Stands = FTransform(Turned, Middle);
			One.SizeCm = static_cast<float>(Whole.GetCenter().Z);
			One.Bend = static_cast<float>(LongCm / Long);
		};
		Shaft(Back + FVector(0.0, 0.0, (TopCm + LowestCm) * 0.5), Ahead.ToOrientationQuat(), TopCm - LowestCm);
		// THE BAR, along the shoulders.
		Shaft(Back + FVector(0.0, 0.0, BarCm), FQuat::FindBetweenNormals(FVector::UpVector, Side), High * 0.42);
	}
	FCataclysmModelPiece& Cloth = Pieces.Add_GetRef(PieceOf(ESign::Banner, Seconds));
	Cloth.Stands = FTransform(Side.ToOrientationQuat(), Back + FVector(0.0, 0.0, BarCm) - Ahead * 3.0);
	Cloth.LengthCm = static_cast<float>(High * 0.62);
	Cloth.SizeCm = static_cast<float>(High * 0.12);
	FCataclysmModelHold Holds;
	// UPRIGHT, so on the body as a whole and not on a bone.
	Holds.On = FCataclysmBodySlide::HangsOn(Carrier);
	Holds.bStaysWhereItEnds = true;
	return ACataclysmModelLook::Show(User, Pieces, Holds);
}

UDecalComponent* FCataclysmDeathGraves::GreyFloor(UWorld& World, USceneComponent* Under, const FVector& At, float RadiusCm)
{
	/** It goes over a low step and leaves the feet that stand on it as they are. */
	constexpr float HalfThicknessCm = 12.0f;
	/** Under every other mark on the floor, a warning above all. */
	constexpr int32 UnderAllOthers = -10;
	UMaterialInterface* Material = FCataclysmReadyAssets::Get<UMaterialInterface>(FCataclysmDeathSigns::PallMaterial);
	if (!Material || RadiusCm <= 0.0f)
	{
		return nullptr;
	}
	const AActor* Whose = Under ? Under->GetOwner() : nullptr;
	const FVector Size(HalfThicknessCm, RadiusCm * FloorReach, RadiusCm * FloorReach);
	const FRotator Down(-90.0, 0.0, 0.0);
	FVector Floor = Whose ? Whose->GetActorLocation() - FVector(0.0, 0.0, Whose->GetSimpleCollisionHalfHeight()) : At;
	float FloorZ = 0.0f;
	if (!Whose && CataclysmEffectPlacement::FloorSurfaceUnder(&World, At, FloorZ))
	{
		Floor.Z = FloorZ;
	}
	UDecalComponent* Made = Under ? UGameplayStatics::SpawnDecalAttached(Material, Size, Under, NAME_None, Floor, Down, EAttachLocation::KeepWorldPosition)
								  : UGameplayStatics::SpawnDecalAtLocation(&World, Material, Size, Floor, Down);
	if (Made)
	{
		Made->SortOrder = UnderAllOthers;
		// IT TURNS NO WAY, also when the body does.
		Made->SetUsingAbsoluteRotation(true);
		Made->SetWorldRotation(Down);
		if (UMaterialInstanceDynamic* Paint = Made->CreateDynamicMaterialInstance())
		{
			Paint->SetScalarParameterValue(ACataclysmModelLook::BornAt, static_cast<float>(World.GetTimeSeconds()));
			Paint->SetScalarParameterValue(TEXT("Reach"), FloorReach);
		}
		Made->MarkRenderStateDirty();
	}
	return Made;
}

void FCataclysmDeathGraves::LetTheFloorBe(UDecalComponent& Floor)
{
	/** A little longer than the material takes. */
	constexpr float GoesSeconds = 0.45f;
	UMaterialInstanceDynamic* Paint = Cast<UMaterialInstanceDynamic>(Floor.GetDecalMaterial());
	if (Paint && Floor.GetWorld())
	{
		Paint->SetScalarParameterValue(ACataclysmModelLook::ClosesAt, static_cast<float>(Floor.GetWorld()->GetTimeSeconds()));
	}
	Floor.SetLifeSpan(GoesSeconds);
}
